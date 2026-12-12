// The Shroud timer, kept full. Included inside main.cpp's namespace, after Log.
//
// The game's fog_resistance_update system counts each player's time in the Shroud down every frame: by the frame's
// seconds in normal Shroud, by 100 times that in deadly Shroud; at 0 normal Shroud hurts and deadly Shroud kills
// (re/atlas/decomp/fogres/02d5cd0_Sys_fog_resistance_update.c). Each drain computes the amount in xmm6 and takes it off.
// The first 12 bytes of each drain are rewritten to
//     xorps xmm6, xmm6 / subss xmm6, xmm9 (100.0, the function's own constant) / cvtss2sd xmm0, xmm6
// so the game's next instructions (cvtpd2ps xmm1, xmm0 / maxss xmm6, xmm1) leave xmm6 at -100: the time goes up by 100
// seconds a frame instead of down, and the game's attribute update right after caps it at the maximum. So with the option
// on the time is always full, and it is still full when the option goes off. The sites are in the layout table.
//
// It runs where the world runs: in the game when you play alone or host (then for every player in your world), in the
// dedicated server when you join one (the server needs this mod too; a client alone cannot change a server's timer).
//
// The write: 12 bytes inside one 16-byte line (offset 1 in every build), swapped in one locked 16-byte compare-exchange,
// so a thread running that code sees the old instructions or the new ones, never a mix. The original bytes are constants
// (never read back from live code, which a hot reload would see already rewritten).
namespace timer {

constexpr uint8_t kGame[12] = {0x0F, 0x57, 0xF6, 0xF2, 0x48, 0x0F, 0x2A, 0x00, 0xF2, 0x0F, 0x59, 0xC7};
constexpr uint8_t kFill[12] = {0x0F, 0x57, 0xF6, 0xF3, 0x41, 0x0F, 0x5C, 0xF1, 0xF3, 0x0F, 0x5A, 0xC6};
constexpr size_t kLen = sizeof(kGame);
SRWLOCK lock = SRWLOCK_INIT;
uint8_t* sites[2] = {}; // normal, deadly
bool on[2] = {};         // patched now

bool Swap(uint8_t* at, const uint8_t (&from)[kLen], const uint8_t (&to)[kLen]) {
    const uintptr_t address = reinterpret_cast<uintptr_t>(at), block = address & ~uintptr_t(15);
    const size_t inside = size_t(address - block);
    if (inside + kLen > 16) return false; // (the bytes cross a 16-byte line; not so in any build seen)
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(block), 16, PAGE_EXECUTE_READWRITE, &old)) return false;
    bool ok = false;
    __try {
        for (int tries = 0; tries < 16 && !ok; ++tries) {
            alignas(16) int64_t now[2];
            std::memcpy(now, reinterpret_cast<void*>(block), 16);
            uint8_t* bytes = reinterpret_cast<uint8_t*>(now);
            if (!std::memcmp(bytes + inside, to, kLen)) { ok = true; break; } // already so
            if (std::memcmp(bytes + inside, from, kLen) != 0) break;          // something else is there: leave it
            alignas(16) int64_t want[2];
            std::memcpy(want, now, 16);
            std::memcpy(reinterpret_cast<uint8_t*>(want) + inside, to, kLen);
            ok = InterlockedCompareExchange128(reinterpret_cast<volatile LONG64*>(block), want[1], want[0], now) != 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(block), 16, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(block), 16);
    return ok;
}

// The two drains as wanted (normal, deadly). Logs each change.
void Set(bool normal, bool deadly) {
    static const char* const kNames[2] = {"normal", "deadly"};
    const bool want[2] = {normal, deadly};
    AcquireSRWLockExclusive(&lock);
    for (int i = 0; i < 2; ++i) {
        if (!sites[i] || on[i] == want[i]) continue;
        if (Swap(sites[i], want[i] ? kGame : kFill, want[i] ? kFill : kGame)) {
            on[i] = want[i];
            Log("Shroud timer in %s Shroud: %s", kNames[i], want[i] ? "kept full" : "runs as in the game");
        } else {
            Log("could not %s the Shroud timer in %s Shroud (the code there is not as expected); left as it is", want[i] ? "stop" : "restart",
                kNames[i]);
            sites[i] = nullptr; // never again in this generation
        }
    }
    ReleaseSRWLockExclusive(&lock);
}

// At start: the sites, and what they hold now (a generation before this one may have left them patched).
void Init(uint8_t* normal, uint8_t* deadly) {
    sites[0] = normal, sites[1] = deadly;
    for (int i = 0; i < 2; ++i) {
        uint8_t now[kLen]{};
        on[i] = sites[i] && SafeCopy(sites[i], now, kLen) && !std::memcmp(now, kFill, kLen);
    }
}

} // namespace timer
