// "No Shroud at all" and who decides it. Included inside main.cpp's namespace, after the settings and Log.
//
// The fog, the clouds and the map are this player's own view. The timer, fast travel and building in the Shroud are
// decided where the world runs: here when playing alone or hosting, else on the server (or the hosting player's game).
// Building there without it is refused by the server, and a hidden timer that still runs would kill. So this game
//   - knows its own world by the server_cursor_no_prediction system, which runs only where the world runs;
//   - asks any other host, in a line of hidden chat (hidden_chat.h), and takes no answer for a no:
//         DSH1 Q            what do you allow?
//         DSH1 A <bits>     unlimited time 1, in deadly Shroud too 2, fast travel 4, building 8, cleared Shroud stays gone 16, whole areas 32, earlier roots 64
//         DSH1 C <from>     which patches of Shroud are cleared for good? (from that place in the list on)
//         DSH1 R <from> <total> <id> ...   at most 14 ids, in hex
// Players without a mod that hides such lines may see one as an empty chat message, so it is asked only while "No Shroud
// at all" is on: twice at most in a world (3 and 9 s after entering), and again when the player switches it on.
namespace server {

enum Allows : unsigned { Time = 1, Deadly = 2, Travel = 4, Build = 8, Keep = 16, Areas = 32, Earlier = 64 };
enum class State { Here, Asking, Answered, Silent };

std::atomic<ULONGLONG> worldTick{0};       // the server part of a world last ran in this process
std::atomic<void*> gameClient{nullptr};
std::atomic<int> answer{-1};               // the server's bits, -1: none yet
std::atomic<State> state{State::Asking};
std::atomic<int> listNext{0};              // the next place of the server's cleared patches to ask for, -1: all here
bool installed = false;                    // the question can be asked

// What this game allows as a host, or this dedicated server.
unsigned Mine() {
    AcquireSRWLockShared(&g_settingsLock);
    const Settings s = Effective(g_settings);
    ReleaseSRWLockShared(&g_settingsLock);
    if (!InWorld(s) || g_off.load()) return 0;
    return (s.unlimited && R.timer ? Time : 0u) | (s.unlimited && s.deadly && R.timerDeadly ? Deadly : 0u) |
           (s.travel && g_nextGate ? Travel : 0u) | (s.noShroud && g_nextFogClear ? Build : 0u) |
           (s.keepCleared && cleared::ready ? Keep : 0u) | (s.wholeArea && areas::ready ? Areas : 0u) |
           (s.wholeArea && areas::ready && cleared::earlierOn.load() ? Earlier : 0u);
}

// Every hidden line (network or UI thread, under a lease, guarded).
int OnLine(void* store, std::string_view line, uint32_t sender, uint64_t, char* out, size_t capacity) {
    if (line.size() < 6 || line.size() > hiddenchat::kMaxLine || memcmp(line.data(), "DSH1 ", 5) != 0) return 0;
    void* client = gameClient.load();
    if (client && hiddenchat::IsClientStore(client, store)) {
        // this player's own chat: the answer to its own question (the host stamps the asker's handle on it)
        if (line[5] == 'A' && sender && sender == hiddenchat::OwnHandle(client)) {
            char text[40]{};
            memcpy(text, line.data(), line.size());
            unsigned bits = 0;
            if (sscanf_s(text + 6, "%u", &bits) == 1) answer = int(bits & 127);
        }
        if (line[5] == 'R' && sender && sender == hiddenchat::OwnHandle(client)) {
            char text[hiddenchat::kMaxLine + 1]{};
            memcpy(text, line.data(), line.size());
            listNext = cleared::Take(text + 6);
        }
        return 2;
    }
    if (line == "DSH1 Q") {
        // a joined player's game has no say (its own store is told apart above; this is for the moment before it is known)
        if (!g_server && GetTickCount64() - worldTick.load() > 5000) return 0;
        return sprintf_s(out, capacity, "DSH1 A %u", Mine()) > 0 ? 1 : 2;
    }
    if (line.size() > 7 && line.size() < 16 && line[5] == 'C') {
        if (!g_server && GetTickCount64() - worldTick.load() > 5000) return 0;
        char text[20]{};
        memcpy(text, line.data(), line.size());
        return cleared::Answer(atoi(text + 7), out, capacity) > 0 ? 1 : 2;
    }
    return 2; // (an answer a player made up is not relayed)
}

// The world's own systems ran here.
using CursorFn = uint64_t (*)(void*, void*, void*, void*);
CursorFn nextCursor = nullptr;
uint64_t CursorHook(void* a, void* b, void* c, void* d) {
    {
        greeneye::Lease lease;
        if (lease) worldTick.store(GetTickCount64(), std::memory_order_relaxed), cleared::LookEarlier(a);
    }
    return nextCursor(a, b, c, d);
}

// Once a frame on the game thread, in play.
void Tick(void* uiClient, const Settings& s) {
    static void* world = nullptr;
    static ULONGLONG entered = 0, lastTick = 0, nextAsk = 0;
    static int asked = 0;
    static bool wanted = false, mine = false;
    const ULONGLONG now = GetTickCount64();
    void* client = uiClient && R.uiClient ? static_cast<uint8_t*>(uiClient) - R.uiClient : nullptr;
    gameClient = client;
    const bool want = s.enabled && (s.noShroud || (s.keepCleared && !s.mapOnly));
    if (client != world || now - lastTick > 10000) { // another world (or a long time away from play)
        world = client, entered = now, mine = false;
        asked = 0, nextAsk = now + 3000;
        answer = -1;
        listNext = 0;
        state = State::Asking;
    }
    lastTick = now;
#ifdef DESHROUDED_DEV
    {
        static ULONGLONG nextLog = 0;
        static unsigned last = 0;
        const unsigned sum = g_devClear + g_devLifted + g_devRefused + g_devTimerRuns + g_devTimerHidden + g_devTimerFull + unsigned(state.load()) * 7919;
        if (now >= nextLog && sum != last) {
            nextLog = now + 5000, last = sum;
            Log("dev counts: build samples clear %u, Shroud lifted %u, Shroud refused %u; timer hidden %u, full %u, running %u; world %s", g_devClear.load(),
                g_devLifted.load(), g_devRefused.load(), g_devTimerHidden.load(), g_devTimerFull.load(), g_devTimerRuns.load(),
                state == State::Here ? "here" : state == State::Asking ? "unknown yet" : state == State::Answered ? "answered" : "silent");
        }
    }
#endif
    if (!client) return;
    if (!mine && worldTick.load() > entered) mine = true; // (once seen it stays: a paused world runs no systems)
    if (mine) {
        state = State::Here;
        wanted = want;
        return;
    }
    if (want && !wanted && state.load() != State::Asking) { // switched on again: the server's ini may have changed
        asked = 0, nextAsk = now + 500;
        answer = -1;
        state = State::Asking;
    }
    wanted = want;
    if (answer.load() >= 0) {
        if (state.load() != State::Answered) Log("this server runs Deshrouded: unlimited time %s, deadly Shroud %s, fast travel %s, building in the Shroud %s, cleared Shroud stays gone %s, whole areas %s",
            answer & Time ? "on" : "off", answer & Deadly ? "on" : "off", answer & Travel ? "on" : "off", answer & Build ? "on" : "off", answer & Keep ? "on" : "off", answer & Areas ? "on" : "off");
        state = State::Answered;
        // the cleared patches, a line at a time (each place asked for twice at most)
        // and all over again each minute: the host may have changed which roots count, or another player brought some
        static int lastPlace = -1, tries = 0;
        static ULONGLONG listFrom = 0;
        if (listNext.load() != 0 || lastPlace != 0) {
            if (now - listFrom > 60000) listNext = 0, lastPlace = -1;
        } else if (tries >= 2 && now - listFrom > 60000) lastPlace = -1;
        const int place = listNext.load();
        if (place != lastPlace) {
            if (!place) listFrom = now;
            lastPlace = place, tries = 0, nextAsk = now;
        }
        if (place >= 0 && tries < 2 && now >= nextAsk && (answer & Keep) && s.keepCleared && !s.mapOnly && installed) {
            ++tries, nextAsk = now + 6000;
            char line[24];
            sprintf_s(line, "DSH1 C %d", place);
            hiddenchat::Send(client, line);
        }
        return;
    }
    if (!want || state.load() == State::Silent || now < nextAsk) return;
    if (installed && asked < 2) {
        ++asked;
        nextAsk = now + 6000;
        hiddenchat::Send(client, "DSH1 Q");
        return;
    }
    state = State::Silent;
    Log("this server did not say that it runs Deshrouded: what the world decides stays as it is there");
}

// The world allows all of these (Allows bits).
bool Has(unsigned bits) {
    const State now = state.load();
    if (now == State::Here) return (Mine() & bits) == bits;
    return now == State::Answered && (unsigned(answer.load()) & bits) == bits;
}

// The server is known not to allow these (false while nothing is known).
bool Refuses(unsigned bits) {
    const State now = state.load();
    return now == State::Silent || (now == State::Answered && !Has(bits));
}

void Init(const GreeneyeHost* host) {
    if (R.hosting) {
        // 17 bytes: push rbp / push r12 / lea rbp, [rsp - x] / mov eax, size
        nextCursor = reinterpret_cast<CursorFn>(host->hook(R.serverCursor, reinterpret_cast<void*>(&CursorHook), 17, nullptr, 0));
        if (!nextCursor) Log("could not hook the world's cursor system; your own world is taken for a server");
    }
    if (!R.answer) return;
    std::string why;
    hiddenchat::g_sendChat = uint8_t(R.sendChat);
    hiddenchat::g_textLength = size_t(R.chatTextLength);
    hiddenchat::g_clientStore = size_t(R.clientStore);
    hiddenchat::g_clientHandleAt = size_t(R.clientHandle);
    hiddenchat::g_allowedAt = R.askAll ? uint32_t(R.chatAllowed) : 0;
    bool allowed = false;
    if (!hiddenchat::InstallAppend(host, &OnLine, why)) Log("players cannot be told what this world allows: %s", why.c_str());
    else if (!g_server && (!R.ask || !hiddenchat::InstallSend(host, allowed, why))) Log("servers cannot be asked what they allow %s", why.c_str());
    else installed = !g_server;
}

} // namespace server
// (the world running here counts at once: State is Asking for a moment after entering, and that would drop them for a frame)
bool cleared::Joined() { return server::state.load() != server::State::Here && GetTickCount64() - cleared::worldFrame.load() > 5000; }
bool cleared::Allowed() { return server::Has(server::Keep); }
bool cleared::AreasAllowed() { return server::Has(server::Keep | server::Areas); }
