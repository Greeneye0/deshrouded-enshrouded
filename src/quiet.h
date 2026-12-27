// The sounds of being in the Shroud, silent with No Shroud at all. Included inside main.cpp's namespace, after g_hideTimer.
//
// Three sounds, all this player's own (client only):
//   - the sizzle: a loop that plays all the time the player is in deadly Shroud. The player_fog_update system notes the
//     Shroud's kind for the local player and, apart, "it is deadly" (cmp cl, 3 / mov [kind], cl / sete cl / mov [deadly],
//     cl). Only local_player_state_indicator reads that second note, and all it does with it is start and stop this loop
//     (re/atlas/hud.md). So the 3 is rewritten to 0x7F, a kind there is not: the note is never set, and a loop already
//     playing is faded out by the game itself. One byte, so running code sees the old compare or the new one.
//   - the sound of entering deadly Shroud and the one of entering normal Shroud, played by one HUD function: its two calls
//     are redirected and skipped.
// Only while the timer is hidden, that is where the world keeps it full: on a server without the mod deadly Shroud still
// kills, and the sounds are its warning.
namespace quiet {

constexpr uint8_t kDeadly = 0x03, kNever = 0x7F;
SRWLOCK lock = SRWLOCK_INIT;
uint8_t* kind = nullptr; // the compare's number
bool on = false;         // rewritten now
#ifdef DESHROUDED_DEV
std::atomic<unsigned> devEnterSkipped{0}, devEnterPlayed{0}, devLoops{0};
#endif

void Set(bool want) {
    AcquireSRWLockExclusive(&lock);
    if (kind && on != want) {
        const char from = char(want ? kDeadly : kNever), to = char(want ? kNever : kDeadly);
        DWORD old = 0, ignored = 0;
        bool ok = false;
        if (VirtualProtect(kind, 1, PAGE_EXECUTE_READWRITE, &old)) {
            const char was = _InterlockedCompareExchange8(reinterpret_cast<volatile char*>(kind), to, from);
            ok = was == from || was == to;
            VirtualProtect(kind, 1, old, &ignored);
            FlushInstructionCache(GetCurrentProcess(), kind, 1);
        }
        if (ok) {
            on = want;
            Log("the sizzle of deadly Shroud: %s", want ? "silent" : "as in the game");
        } else {
            Log("could not %s the sizzle of deadly Shroud (the code there is not as expected); left as it is", want ? "silence" : "restore");
            kind = nullptr; // never again in this generation
        }
    }
    ReleaseSRWLockExclusive(&lock);
}

bool Skip() {
    const bool skip = !g_off.load(std::memory_order_relaxed) && g_hideTimer.load(std::memory_order_relaxed);
#ifdef DESHROUDED_DEV
    ++(skip ? devEnterSkipped : devEnterPlayed);
#endif
    return skip;
}
using PlayFn = uint64_t (*)(void* ui, void* sound);                       // entering deadly Shroud
using PlayPausedFn = uint64_t (*)(void* last, void* sound, int64_t wait); // entering normal Shroud: not again for a while
PlayFn nextDeadly = nullptr;
PlayPausedFn nextNormal = nullptr;
uint64_t DeadlyHook(void* ui, void* sound) {
    {
        greeneye::Lease lease;
        if (lease && Skip()) return 0;
    }
    return nextDeadly(ui, sound);
}
uint64_t NormalHook(void* last, void* sound, int64_t wait) {
    {
        greeneye::Lease lease;
        if (lease && Skip()) return 0;
    }
    return nextNormal(last, sound, wait);
}

#ifdef DESHROUDED_DEV
// the test's ears: every start of the loop
using LoopFn = uint32_t (*)(void*, uint32_t, void*, uint64_t, void*, void*);
LoopFn nextLoop = nullptr;
uint32_t LoopHook(void* a, uint32_t b, void* c, uint64_t d, void* e, void* f) {
    const uint32_t handle = nextLoop(a, b, c, d, e, f);
    ++devLoops;
    return handle;
}
void DevTick() {
    static unsigned last = 0;
    const unsigned sum = devEnterSkipped + devEnterPlayed + devLoops;
    if (sum == last) return;
    last = sum;
    Log("dev counts: Shroud entry sounds skipped %u, played %u; sizzle loops started %u", devEnterSkipped.load(), devEnterPlayed.load(), devLoops.load());
}
#endif

void Init(const GreeneyeHost* host) {
    if (R.quietLoop) {
        uint8_t now = 0;
        if (SafeCopy(R.deadlyKind, &now, 1) && (now == kDeadly || now == kNever)) kind = R.deadlyKind, on = now == kNever; // (a generation before may have left it)
        if (!kind) Log("the deadly Shroud's sizzle is not as expected; it stays");
    }
    if (R.quietEnter && host->redirectCall) {
        nextDeadly = reinterpret_cast<PlayFn>(host->redirectCall(R.enterDeadlyCall, reinterpret_cast<void*>(&DeadlyHook)));
        nextNormal = reinterpret_cast<PlayPausedFn>(host->redirectCall(R.enterNormalCall, reinterpret_cast<void*>(&NormalHook)));
        if (!nextDeadly || !nextNormal) Log("could not redirect the sounds of entering the Shroud; they stay");
    }
#ifdef DESHROUDED_DEV
    // the loop's start in local_player_state_indicator: mov rcx, r12 / call / mov [rdi + 0x24], eax
    if (uint8_t* site = host->redirectCall ? host->find("49 8B CC E8 ?? ?? ?? ?? 89 47 24", nullptr) : nullptr)
        nextLoop = reinterpret_cast<LoopFn>(host->redirectCall(site + 3, reinterpret_cast<void*>(&LoopHook)));
    if (!nextLoop) Log("dev: the loop's start was not found; its starts are not counted");
#endif
}

} // namespace quiet
