// Cleared Shroud stays gone. Included inside main.cpp's namespace, before server.h.
//
// Destroying a Shroud Root clears its own patch of Shroud: the game puts the patch's id into a set ("removed ids") that
// the world and every player's game each keep, and takes it out again when the destroyed root's entity goes away (the
// area unloads, the root grows back, the world is loaded again). See re/atlas/shroud-removal.md. With the setting on:
//   - where the world runs, every id a destroyed root clears is remembered for that world (cleared_shroud.ini, by the
//     world's own id from its save file). Puzzles that switch Shroud on and off use another path and are not touched;
//   - once a frame, right before the game works its set into the Shroud, remembered ids that are missing are put back,
//     with the game's own function. So a patch never comes back in between, and the timer, fast travel, the fog and
//     enemies' Shroud checks all see what they see right after a root is destroyed;
//   - a joined player's game asks the server for its list (server.h) and does the same with it;
//   - building there is allowed (the game itself refuses it in cleared Shroud, because it comes back).
// Roots are remembered with the setting off too, so switching it on later still knows them. Switching it off takes out
// only the ids that this put in.
//
// Earlier roots: whoever runs the world can also have the roots count that its players destroyed before the mod was there.
// The game keeps that with each character (the knowledge entry of the root's skill point), whatever world it was in, so it
// is a choice made once per world and off to begin with. Those roots are a list of their own (EarlierRoots): switched off,
// it is emptied and nothing else changes.
namespace cleared {

constexpr int kMax = 256; // (the game's own limit of Shroud kinds; 79 patches in the overworld)
constexpr size_t kCounter = 0x58; // the mapping's change counter (layout_table.cpp checks it in the code)

struct List {
    uint32_t id[kMax];
    int count;
    bool Has(uint32_t v) const {
        for (int i = 0; i < count; ++i)
            if (id[i] == v) return true;
        return false;
    }
    bool Add(uint32_t v) {
        if (!v || count >= kMax || Has(v)) return false;
        id[count++] = v;
        return true;
    }
    void Remove(uint32_t v) {
        for (int i = 0; i < count; ++i)
            if (id[i] == v) { id[i] = id[--count]; return; }
    }
};
struct Side {
    void* map;        // this side's FogVoxelMapping
    List ours;        // ids in its set that only this mod keeps there
    uint32_t counter; // as last seen
    unsigned version;
    bool want, seen;
};
struct Kept { // host->keep: the next generation goes on with the same world
    Side world, client;
    List ids;         // the running world's destroyed roots
    List guest;       // a joined server's
    uint8_t guid[16]; // the running world's id
    bool known;
    void* fresh[4];   // mappings created and not yet seen in a frame
    struct { void* map; uint32_t id; } early[32];
    int earlyCount;
    // the world's id: the first world save read after its mapping was made (the menu reads every world before that), or,
    // for a new world that has none yet, the first one written while it runs
    uint8_t read[16], wrote[16];
    unsigned reads, readsAtStart;
    bool written;
    ULONGLONG frame;  // the world last ran
};
struct Earlier { // host->keep: roots the players destroyed before (for the same world as Kept)
    List ids;
    bool on;
};
Kept* kept = nullptr;
Earlier* earlier = nullptr;
std::atomic<bool> earlierOn{false}, earlierWant{false}; // set for the running world; and Shroud Root Progress is on
SRWLOCK lock = SRWLOCK_INIT;
std::atomic<unsigned> version{1}; // a list changed
std::atomic<bool> want{false}, unsaved{false};
std::wstring file;
bool ready = false;
std::atomic<ULONGLONG> worldFrame{0}; // a world last ran a frame in this process

using SetFn = void (*)(void* map, uint32_t id, uint8_t shroudOn);
using UpdateFn = void (*)(void* map);
using ReadFn = uint8_t* (*)(void* bytes);
using WriteFn = void* (*)(void* out, void* writer, const uint16_t* key, const uint8_t* id, void* name, uint64_t steam);
constexpr uint16_t kWorldFile = 4; // the first number of a save's key: 2 = settings and lists, 3 = character, 4 = world
SetFn nextSet[2]{};
UpdateFn nextWorld = nullptr, nextClient = nullptr, nextCreated = nullptr;
ReadFn nextRead = nullptr;
WriteFn nextWrite = nullptr;

bool Joined();  // server.h: this player is on someone else's world
bool Allowed(); // server.h: ... which keeps cleared Shroud too
bool AreasAllowed(); // server.h: ... and clears whole areas

std::wstring Section(const uint8_t (&guid)[16]) {
    wchar_t text[48] = L"World_";
    for (int i = 0; i < 16; ++i) swprintf_s(text + 6 + i * 2, 48 - 6 - i * 2, L"%02X", guid[i]);
    return text;
}
void Load() { // (the lock is held) adds what the file has to what this session saw
    if (!kept->known || file.empty()) return;
    const std::wstring section = Section(kept->guid);
    auto read = [&](const wchar_t* key, List& list) {
        std::wstring text(kMax * 9 + 16, L'\0');
        const DWORD n = GetPrivateProfileStringW(section.c_str(), key, L"", text.data(), DWORD(text.size()), file.c_str());
        text.resize(n);
        for (const wchar_t* p = text.c_str(); *p;) {
            wchar_t* end = nullptr;
            const uint32_t id = uint32_t(wcstoul(p, &end, 16));
            if (end == p) break;
            list.Add(id);
            for (p = end; *p == L',' || *p == L' ';) ++p;
        }
    };
    read(L"Roots", kept->ids);
    if (!earlier) return;
    if (earlier->on) read(L"EarlierRoots", earlier->ids);
    else { // switched off while no world ran: the list it left goes too, or it would be back with the next "on"
        List left{};
        read(L"EarlierRoots", left);
        if (left.count) unsaved = true;
    }
    earlierOn = earlier->on;
}
// The watcher thread (and the last thing before a reload): a slow disk must not stall a frame.
void Save() {
    if (!kept || !unsaved.exchange(false)) return;
    AcquireSRWLockShared(&lock);
    const bool known = kept->known;
    const std::wstring section = Section(kept->guid);
    const List ids = kept->ids, before = earlier ? earlier->ids : List{};
    const bool on = earlier && earlier->on;
    ReleaseSRWLockShared(&lock);
    if (!known || file.empty()) return;
    auto write = [&](const wchar_t* key, const wchar_t* value) { // (null: the line is taken out)
        if (!WritePrivateProfileStringW(section.c_str(), key, value, file.c_str()) && value) Log("could not write cleared_shroud.ini (error %lu)", GetLastError());
    };
    auto text = [](const List& list) {
        std::wstring out;
        wchar_t one[16];
        for (int i = 0; i < list.count; ++i) swprintf_s(one, i ? L",%08X" : L"%08X", list.id[i]), out += one;
        return out;
    };
    write(L"Roots", text(ids).c_str());
    write(L"EarlierRoots", on && before.count ? text(before).c_str() : nullptr);
}
// All roots that count in the running world. (the lock is held for writing)
const List& Counted() {
    static List all;
    static unsigned at = 0;
    static bool with = false;
    const bool add = earlier && earlier->on && earlierWant.load(std::memory_order_relaxed);
    if (at == version.load() && with == add) return all;
    at = version.load(), with = add;
    all = kept->ids;
    for (int i = 0; add && i < earlier->ids.count; ++i) all.Add(earlier->ids.id[i]);
    return all;
}
// The setting, for the worlds that run here. (asked each frame)
void CountEarlier(bool on) {
    if (!kept || !earlier || !ready || !R.earlier || earlierOn.load(std::memory_order_relaxed) == on) return;
    AcquireSRWLockExclusive(&lock);
    if (earlier->on != on) {
        earlier->on = on;
        if (!on) earlier->ids.count = 0; // (switched on again, it looks at the players once more)
        earlierOn = on;
        ++version;
        unsaved = true;
        Log("Shroud Roots destroyed before %s in this world", on ? "count" : "no longer count");
    }
    ReleaseSRWLockExclusive(&lock);
}
// The players' knowledge, on the thread and in the system that the game gives it to (server.h, CursorHook): which roots each
// of them ever destroyed. Asked with the game's own function, once a second while it is wanted.
bool PlayerHas(void* registry, uint32_t id, int player) {
    struct { uint32_t id; uint8_t type, pad[3]; uint32_t bit; } knowledge{id, 0, {}, 0}; // (type 0: yes or no)
    __try {
        return R.playerHas(registry, &knowledge, player);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void LookEarlier(void* iter) {
    static ULONGLONG next = 0;
    if (!kept || !earlier || !R.earlier || !earlierOn.load(std::memory_order_relaxed) || !earlierWant.load(std::memory_order_relaxed)) return;
    if (GetTickCount64() < next) return;
    next = GetTickCount64() + 1000;
    uint8_t *state = nullptr, *list = nullptr, *knowledge = nullptr, *registry = nullptr;
    uint8_t reads = 0, single = 1;
    uint64_t players = 0;
#ifdef DESHROUDED_DEV
    { // what is found on the way, now and then
        static ULONGLONG say = 0;
        if (GetTickCount64() >= say) {
            say = GetTickCount64() + 20000;
            uint8_t *s = nullptr, *l = nullptr, *k = nullptr, *r = nullptr, *slots = nullptr, flags[4]{};
            uint64_t n = 0;
            SafeCopy(iter, &s, 8), SafeCopy(s + 0xc0, &l, 8), SafeCopy(l + 0x400, flags, 1), SafeCopy(l + 8 * size_t(R.knowledgeIndex), &k, 8), SafeCopy(k + 8, &r, 8);
            SafeCopy(r + 0xd2, flags + 1, 1), SafeCopy(r + 0xa0, &n, 8), SafeCopy(r + 0x98, &slots, 8);
            Log("dev: earlier: state %p reads %u (expected %d, knowledge %d), knowledge %p, registry %p, single %u, players %llu", s, flags[0], R.knowledgeCount, R.knowledgeIndex, k, r, flags[1], n);
            for (int i = 0; i < 16 && i < int(n); ++i) {
                uint8_t valid = 0;
                uint32_t entries = 0;
                SafeCopy(slots + i * 0x90 + 0x8a, &valid, 1), SafeCopy(slots + i * 0x90 + 0x54, &entries, 4);
                if (valid || entries) Log("dev: earlier: player %d: valid %u, %u entries", i + 1, valid, entries);
            }
        }
    }
#endif
    if (!SafeCopy(iter, &state, 8) || !state || !SafeCopy(state + 0xc0, &list, 8) || !list || !SafeCopy(list + 0x400, &reads, 1) || reads != R.knowledgeCount) return;
    if (!SafeCopy(list + 8 * size_t(R.knowledgeIndex), &knowledge, 8) || !knowledge || !SafeCopy(knowledge + 8, &registry, 8) || !registry) return;
    // (a world's own: a place for each player, not the one place a player's game has)
    if (!SafeCopy(registry + 0xd2, &single, 1) || single || !SafeCopy(registry + 0xa0, &players, 8) || !players || players > 64) return;
    List found{};
    int with = 0;
    for (int player = 1; player <= int(players); ++player) {
        int here = 0;
        for (int i = 0; i < area_data::kRoots; ++i)
            if (area_data::kKnowledge[i] && PlayerHas(registry, area_data::kKnowledge[i], player)) found.Add(area_data::kRoot[i].id), ++here;
        with += here != 0;
    }
    AcquireSRWLockExclusive(&lock);
    int added = 0;
    if (earlier->on && kept->frame && GetTickCount64() - kept->frame < 1000)
        for (int i = 0; i < found.count; ++i) added += earlier->ids.Add(found.id[i]);
    if (added) {
        ++version, unsaved = true;
        Log("%d Shroud Roots that %d players here destroyed before count now, %d in all", added, with, earlier->ids.count);
    }
    ReleaseSRWLockExclusive(&lock);
}

void SafeSet(void* map, uint32_t id, uint8_t shroudOn) {
    __try {
        R.fogSet(map, id, shroudOn);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}
uint32_t Counter(void* map) {
    uint32_t v = 0;
    SafeCopy(static_cast<uint8_t*>(map) + kCounter, &v, 4);
    return v;
}

// The destroyed roots, and the shared areas (kAreaId: the mod's own ids) whose roots are all among them.
List WithShared(const List& roots) {
    List all = roots;
    for (int i = 0; i < area_data::kRoots; ++i) {
        const uint32_t id = area_data::kAreaId[i];
        if (id == area_data::kRoot[i].id || all.Has(id)) continue;
        bool every = true;
        for (int r = 0; r < area_data::kRoots; ++r) every &= area_data::kAreaId[r] != id || roots.Has(area_data::kRoot[r].id);
        if (every) all.Add(id);
    }
    return all;
}
// One side's set brought to what it should be. (the lock is held; on the thread that owns the set)
void Apply(Side& side, const List& roots, bool on) {
    const uint32_t before = Counter(side.map);
    const unsigned now = version.load();
    if (side.seen && side.counter == before && side.version == now && side.want == on) return;
    const List ids = WithShared(roots);
    int put = 0, took = 0;
    if (on) {
        for (int i = 0; i < ids.count; ++i) {
            const uint32_t was = Counter(side.map);
            SafeSet(side.map, ids.id[i], 0);
            if (Counter(side.map) != was) side.ours.Add(ids.id[i]), ++put;
        }
    }
    for (int i = side.ours.count - 1; i >= 0; --i) { // no longer wanted (switched off, or another server's list)
        const uint32_t id = side.ours.id[i];
        if (on && ids.Has(id)) continue;
        SafeSet(side.map, id, 1);
        side.ours.Remove(id), ++took;
    }
    side.counter = Counter(side.map), side.version = now, side.want = on, side.seen = true;
    if (put || took) Log("cleared Shroud, %s: %d patches kept clear, %d given back", &side == &kept->world ? "the world" : "this player", put, took);
}
// The first frame of a new world on this side.
bool Fresh(Side& side, void* map) {
    bool fresh = false;
    for (void*& f : kept->fresh)
        if (f == map) f = nullptr, fresh = true;
    if (side.map == map && !fresh) return false;
    side = {};
    side.map = map;
    return true;
}
void Remember(uint32_t id) { // (the lock is held)
    if (!kept->ids.Add(id)) return;
    ++version;
    if (kept->known) unsaved = true;
    Log("a Shroud Root was destroyed: its Shroud (%08X) is remembered%s, %d in this world", id, kept->known ? "" : " until the world is left (its save has no id yet)", kept->ids.count);
}

// A destroyed root's entity appeared (the world's system and the player's; the mapping tells which).
void Destroyed(void* map, uint32_t id) {
    greeneye::Lease lease;
    if (!lease || !kept || !id) return;
#ifdef DESHROUDED_DEV
    Log("dev: a destroyed root clears %08X in %p", id, map);
#endif
    AcquireSRWLockExclusive(&lock);
    bool fresh = false;
    for (void* f : kept->fresh) fresh |= f == map;
    if (fresh) {
        if (kept->earlyCount < int(std::size(kept->early))) kept->early[kept->earlyCount++] = {map, id};
    } else if (map == kept->world.map) {
        kept->world.ours.Remove(id); // (the game keeps it now)
        Remember(id);
    } else if (map == kept->client.map) {
        kept->client.ours.Remove(id);
        if (kept->guest.Add(id)) ++version; // (used only on someone else's world)
    }
    ReleaseSRWLockExclusive(&lock);
}
template <int I> void SetAt(void* map, uint32_t id, uint8_t shroudOn) {
    if (!shroudOn) Destroyed(map, id);
    nextSet[I](map, id, shroudOn);
}

#ifdef DESHROUDED_DEV
// The patches the game itself takes for cleared now, after its update (level +0x60, cleared bits +0x560, by Shroud kind).
void DevState(const char* who, void* map, uint32_t& last) {
    const uint32_t now = Counter(map) + 1;
    if (now == last) return;
    last = now;
    uint64_t bits[4]{};
    uint8_t level[kMax]{};
    SafeCopy(static_cast<uint8_t*>(map) + 0x560, bits, sizeof(bits));
    SafeCopy(static_cast<uint8_t*>(map) + 0x60, level, sizeof(level));
    char text[300]{};
    int n = 0, count = 0;
    for (int i = 0; i < kMax; ++i)
        if (bits[i / 64] >> (i % 64) & 1) {
            ++count;
            if (n < 260) n += sprintf_s(text + n, sizeof(text) - n, " %d(level %d)", i, level[i]);
        }
    Log("dev: %s: change %u, the game has %d patches cleared:%s", who, now - 1, count, text);
}
// forget.request (id): out of this world's list again, as if that root was never destroyed.
// clear.request / drop.request (a patch's id in hex): what a destroyed root's entity does when it appears / goes away.
void DevRequests(void* map) {
    static ULONGLONG next = 0;
    if (GetTickCount64() < next || kiln_controls::saves.empty()) return;
    next = GetTickCount64() + 500;
    for (int drop = 0; drop < 3; ++drop) {
        const std::wstring path = kiln_controls::saves + (drop == 2 ? L"forget.request" : drop ? L"drop.request" : L"clear.request");
        FILE* f = nullptr;
        if (_wfopen_s(&f, path.c_str(), L"rb")) continue;
        char text[32]{};
        fread(text, 1, 31, f);
        fclose(f);
        DeleteFileW(path.c_str());
        const uint32_t id = strtoul(text, nullptr, 16);
        if (drop == 2) {
            AcquireSRWLockExclusive(&lock);
            kept->ids.Remove(id);
            ++version, unsaved = kept->known;
            ReleaseSRWLockExclusive(&lock);
            Log("dev: %08X forgotten, %d remembered", id, kept->ids.count);
            continue;
        }
        Log("dev: %s %08X", drop ? "the root's entity goes away:" : "a root is destroyed:", id);
        if (drop) SafeSet(map, id, 1);
        else SetAt<0>(map, id, 0);
    }
}
#endif

// The running world's id, once it is known. (the lock is held)
void Bind() {
    const bool wrote = kept->written, read = kept->reads != kept->readsAtStart;
    const uint8_t* guid = wrote ? kept->wrote : read ? kept->read : nullptr; // (what is written is surely this world)
    if (!guid || (kept->known && (!wrote || !memcmp(kept->guid, guid, 16)))) return;
    if (kept->known) { // (it was another world's)
        kept->ids.count = 0;
        if (earlier) earlier->ids.count = 0, earlier->on = g_server && earlier->on;
    }
    const int seen = kept->ids.count;
    memcpy(kept->guid, guid, 16);
    kept->known = true;
    Load();
    if (seen || (earlier && earlier->on)) unsaved = true;
    ++version;
    Log("cleared Shroud: world %ls, %d destroyed Shroud Roots remembered", Section(kept->guid).c_str() + 6, kept->ids.count);
}

void WorldHook(void* map) {
    {
        greeneye::Lease lease;
#ifdef DESHROUDED_DEV
        if (lease && kept && map) DevRequests(map);
#endif
        if (lease && kept && map) {
            AcquireSRWLockExclusive(&lock);
            if (Fresh(kept->world, map)) {
                kept->known = kept->written = false;
                kept->ids.count = 0;
                if (earlier) earlier->ids.count = 0;
                ++version;
                for (int i = 0; i < kept->earlyCount; ++i)
                    if (kept->early[i].map == map) Remember(kept->early[i].id);
                kept->earlyCount = 0;
            }
            kept->frame = GetTickCount64();
            worldFrame.store(kept->frame, std::memory_order_relaxed);
            Bind();
            Apply(kept->world, Counted(), want.load(std::memory_order_relaxed) && !g_off.load(std::memory_order_relaxed));
            ReleaseSRWLockExclusive(&lock);
            if (!g_off.load(std::memory_order_relaxed)) areas::Before(map, false, areas::want.load(std::memory_order_relaxed));
        }
    }
    nextWorld(map);
#ifdef DESHROUDED_DEV
    static uint32_t last = 0;
    DevState("the world", map, last);
#endif
}
void ClientHook(void* map) {
    {
        greeneye::Lease lease;
        if (lease && kept && map) {
            const bool joined = Joined(), on = want.load(std::memory_order_relaxed) && !g_off.load(std::memory_order_relaxed);
            AcquireSRWLockExclusive(&lock);
            if (Fresh(kept->client, map)) kept->guest.count = 0;
            const List& roots = joined ? kept->guest : Counted();
            Apply(kept->client, roots, on && (!joined || Allowed()));
            uint64_t down[2]{};
            for (int i = 0; i < area_data::kRoots; ++i)
                if (roots.Has(area_data::kRoot[i].id)) down[i >> 6] |= uint64_t(1) << (i & 63);
            ReleaseSRWLockExclusive(&lock);
            const bool whole = areas::want.load(std::memory_order_relaxed) && (!joined || AreasAllowed());
            if (!g_off.load(std::memory_order_relaxed)) areas::Before(map, false, whole), area_map::Down(down), area_map::ProgressOn(whole && area_draw::ready);
        }
    }
    nextClient(map);
    if (greeneye::Lease lease; lease && map && !g_off.load(std::memory_order_relaxed)) area_draw::Cleared(map);
#ifdef DESHROUDED_DEV
    static uint32_t last = 0;
    DevState("this player", map, last);
#endif
}
void CreatedHook(void* map) { // a mapping was made: a world starts, or is joined
    {
        greeneye::Lease lease;
        if (lease && kept && map) {
            AcquireSRWLockExclusive(&lock);
            bool placed = false;
            for (void*& f : kept->fresh)
                if (f == map) placed = true;
            for (void*& f : kept->fresh)
                if (!placed && !f) f = map, placed = true;
            if (!placed) kept->fresh[0] = map;
            kept->readsAtStart = kept->reads;
            ReleaseSRWLockExclusive(&lock);
            // (whose world it is shows in its first frame)
            if (!g_off.load(std::memory_order_relaxed) && areas::want.load(std::memory_order_relaxed)) areas::Before(map, true, true);
#ifdef DESHROUDED_DEV
            Log("dev: Shroud mapping %p created", map);
#endif
        }
    }
    nextCreated(map);
}
// Every save file the game reads passes one check of its header. A world's says which world: the id in the header.
uint8_t* ReadHook(void* bytes) {
    uint8_t* header = nextRead(bytes);
    greeneye::Lease lease;
    if (!lease || !kept || !header) return header;
    uint32_t size = 0, table = 0;
    uint8_t guid[16];
    if (!SafeCopy(header + 8, &size, 4) || !SafeCopy(header + 0x28, &table, 4) || !SafeCopy(header + 0xc, guid, 16) || table + 0x28 >= size) return header;
    // the names of its parts are at the end, after the table
    char names[8192];
    const size_t n = (std::min)(size_t(size) - table - 0x28, sizeof(names));
    if (!SafeCopy(header + 0x28 + table, names, n)) return header;
    const std::string_view text(names, n);
    if (text.find("world_metadata") == std::string_view::npos) return header; // (a character, the settings)
    AcquireSRWLockExclusive(&lock);
    memcpy(kept->read, guid, 16);
    ++kept->reads;
    ReleaseSRWLockExclusive(&lock);
#ifdef DESHROUDED_DEV
    Log("dev: a world's save was read: %ls (%u bytes, thread %lu)", Section(guid).c_str(), size, GetCurrentThreadId());
#endif
    return header;
}

// The start of every save file the game writes.
void* WriteHook(void* out, void* writer, const uint16_t* key, const uint8_t* id, void* name, uint64_t steam) {
    {
        greeneye::Lease lease;
        uint16_t kind = 0;
        uint8_t guid[16];
        if (lease && kept && SafeCopy(key, &kind, 2) && SafeCopy(id, guid, 16)) {
#ifdef DESHROUDED_DEV
            Log("dev: a save is written: kind %u, %ls", kind, Section(guid).c_str());
#endif
            AcquireSRWLockExclusive(&lock);
            if (kind == kWorldFile && GetTickCount64() - kept->frame < 5000) memcpy(kept->wrote, guid, 16), kept->written = true;
            ReleaseSRWLockExclusive(&lock);
        }
    }
    return nextWrite(out, writer, key, id, name, steam);
}

// A spot is clear when no Shroud but a destroyed root's is there: weight of each Shroud level, 0 = none (the game's own
// check takes the cleared part off the "none").
bool ClearSpot(const void* sample) {
    float w[17];
    if (!SafeCopy(sample, w, sizeof(w))) return false;
    for (int i = 1; i < 17; ++i)
        if (!(w[i] < w[0])) return false;
    return true;
}

// ---- the list for joined players (server.h: DSH1 C / DSH1 R) ----
int Answer(int from, char* out, size_t capacity) {
    AcquireSRWLockExclusive(&lock);
    const List none{};
    const List& ids = kept ? Counted() : none;
    int n = sprintf_s(out, capacity, "DSH1 R %d %d", from, ids.count);
    for (int i = from; i >= 0 && i < ids.count && i < from + 14; ++i) n += sprintf_s(out + n, capacity - n, " %x", ids.id[i]);
    ReleaseSRWLockExclusive(&lock);
    return n;
}
// Returns the next index to ask for, or -1 when the list is complete. It is asked for again now and then (server.h), as the
// host may count earlier roots by now, or no longer; the whole list then takes the place of the one before.
int Take(const char* text) {
    int from = 0, total = 0, at = 0;
    if (sscanf_s(text, "%d %d%n", &from, &total, &at) != 2 || from < 0 || total < 0 || total > kMax) return -1;
    int got = 0;
    static List coming; // (the lock is held)
    AcquireSRWLockExclusive(&lock);
    if (from == 0) coming.count = 0;
    for (const char* p = text + at; kept && *p == ' ';) {
        char* end = nullptr;
        const uint32_t id = strtoul(p + 1, &end, 16);
        if (end == p + 1) break;
        coming.Add(id), ++got;
        p = end;
    }
    const bool more = got && from + got < total;
    if (kept && !more && coming.count == total) {
        bool same = kept->guest.count == total;
        for (int i = 0; i < total; ++i) same &= kept->guest.Has(coming.id[i]);
        if (!same) kept->guest = coming, ++version;
    }
    ReleaseSRWLockExclusive(&lock);
    return more ? from + got : -1;
}

void Init(const GreeneyeHost* host) {
    kept = static_cast<Kept*>(host->keep("deshrouded.cleared.2", sizeof(Kept)));
    earlier = static_cast<Earlier*>(host->keep("deshrouded.earlier.1", sizeof(Earlier)));
    if (earlier && kept && !kept->known) earlier->on = g_settings.earlier && R.earlier; // (before a world is read, or its list of them would be dropped)
    if (earlier) earlierOn = earlier->on;
    if (!R.keepCleared || !kept || !host->redirectCall) return;
    if (!kiln_controls::saves.empty()) file = kiln_controls::saves + L"cleared_shroud.ini";
    kept->world.seen = kept->client.seen = false; // (looked at again by this generation)
    nextRead = reinterpret_cast<ReadFn>(host->hook(R.saveCheck, reinterpret_cast<void*>(&ReadHook), 16, nullptr, 0));
    nextWrite = reinterpret_cast<WriteFn>(host->hook(R.saveStart, reinterpret_cast<void*>(&WriteHook), 19, nullptr, 0));
    nextCreated = reinterpret_cast<UpdateFn>(host->redirectCall(R.fogCreated, reinterpret_cast<void*>(&CreatedHook)));
    nextSet[0] = reinterpret_cast<SetFn>(host->redirectCall(R.fogDestroyed[0], reinterpret_cast<void*>(&SetAt<0>)));
    if (R.fogDestroyed[1]) nextSet[1] = reinterpret_cast<SetFn>(host->redirectCall(R.fogDestroyed[1], reinterpret_cast<void*>(&SetAt<1>)));
    nextWorld = reinterpret_cast<UpdateFn>(host->redirectCall(R.fogWorld, reinterpret_cast<void*>(&WorldHook)));
    if (R.fogClient) nextClient = reinterpret_cast<UpdateFn>(host->redirectCall(R.fogClient, reinterpret_cast<void*>(&ClientHook)));
    ready = nextRead && nextWrite && nextCreated && nextSet[0] && nextWorld && (!R.fogDestroyed[1] || nextSet[1]) && (!R.fogClient || nextClient);
    if (!ready) Log("could not reach all of the game's Shroud Root code; cleared Shroud comes back as in the game");
}

} // namespace cleared
