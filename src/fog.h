// The Shroud's fog cloud, thinned. Included inside main.cpp's namespace, after Log and SafeCopy.
//
// The fog system keeps a parameter block made from keen::VolumetricFog3Resource; every frame it reads the block's
// "camera fade out" pair (block + 0xc8, + 0xcc; the game's own 0.002655, 0.05) into its ray march: density factor =
// saturate(distance * A + B) ^ power. Both scaled by the same factor thin the cloud evenly: 1 is the game's own Shroud,
// 0 no cloud at all (sky, water and light stay). A data write, no hook, read every frame by the game, so a change shows
// at once and putting the two numbers back undoes it. Worked out for the map mod's HD world map capture (2026-12-10:
// evidence/hd-world-map/fogfade.py, the map mod's live view "shroud" op), where it was used live for hours.
//
// The block is found by its dangerous-Shroud material's colour (8bc4e2ff at block + 0x44, with a fade power and the
// cloud colours as further checks; its extinction and density only need to be sane, see BlockAt) in the game's writable memory, on a thread of its own, once
// a world is loaded. Not the Fog render feature: switching that off crashed the game (2026-12-10).
namespace fog {

constexpr size_t kMaterialAt = 0x40, kFadeAt = 0xc8, kPowerAt = 0xd0;
// The barrier fog: the white wall where the Shroud starts. Two keen::VolumetricFog3BarrierMaterial (0x18 bytes each:
// extinction, albedo, scatter boost, emissive, ...) after the barrier thickness, dangerous then deadly; their extinction
// scaled by the same factor thins the wall (0 = none). Read from the live block, 12-09 build: 0.35 and 0.5.
constexpr size_t kBarrierAt[2] = {0xe0, 0xf8};
constexpr float kGameBarrier[2] = {0.35f, 0.5f}; // the game's own (12-09 build), used when the block is found thinned
constexpr float kGameFade[2] = {0.0026552691f, 0.05f}; // the game's own values (12-09 build), used until the block is read

// Kept across hot reloads (host->keep): the block, the game's own pair, and what was written last.
struct Kept {
    float* fade;       // block + 0xc8, null when not found yet
    float vanilla[2];  // the game's own A, B
    float wrote[2];    // what this mod wrote last
    bool written;      // the pair is ours now (else the game's)
    float barrier[2];  // the game's own barrier extinctions (dangerous, deadly); 0 when not read
    float barrierWrote[2];
    bool barrierWritten;
};
Kept* kept = nullptr;

// A block the fog system reads, or the resource it was made from: the same bytes, but the resource's fade pair is other
// numbers (5, 0.025), where the system's own is tiny (0.002655, 0.05; a share of it when this mod left it thinned). While
// a world loads a copy of the resource can lie in the heap, below the real block: the scan took that one, thinned it, and
// the Shroud stayed at full fog although the log said 0% (seen and reproduced 2026-12-17).
std::atomic<int> scanState{0}; // 0 idle, 1 running, 2 found (in scanFound), 3 not found
std::atomic<int> scanSkipped{0}; // resource copies passed over by the running scan
bool SystemFade(const float v[2]) { return v[0] >= 0.0f && v[0] < 0.1f && v[1] >= 0.0f && v[1] <= 1.0f; }

bool BlockAt(const uint8_t* material) {
    // The dangerous Shroud's colour (8bc4e2ff at material + 4), its fade power and the deadly and cloud colours. Not its
    // extinction and density: Kiln's fog registry lets mods and data packs change those (0.35 and 1.0 in the game), and an
    // exact match then found no block at all, so the fog never thinned (FWSWBN, 2026-12-12, after a Kiln update).
    __try {
        if (material[4] != 0x8b || material[5] != 0xc4 || material[6] != 0xe2 || material[7] != 0xff) return false;
        float extinction, density, power, fade[2];
        std::memcpy(&extinction, material, 4);
        std::memcpy(&density, material + 8, 4);
        std::memcpy(&power, material - kMaterialAt + kPowerAt, 4);
        std::memcpy(fade, material - kMaterialAt + kFadeAt, 8);
        if (!(extinction >= 0.0f && extinction < 50.0f && density >= 0.0f && density < 50.0f && power > 0.05f && power < 8.0f &&
              material[-0x40 + 0x54] == 0xcd && material[-0x40 + 0x64] == 0xff)) return false; // (deadly, cloud colours)
        if (SystemFade(fade)) return true;
        if (scanState.load() == 1) ++scanSkipped;
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool FadeValid(float* fade) { return fade && BlockAt(reinterpret_cast<uint8_t*>(fade) - kFadeAt + kMaterialAt); }

const uint8_t* ScanRegion(const uint8_t* base, size_t size) {
    __try {
        for (size_t i = kMaterialAt; i + 0x120 <= size; i += 4)
            if (base[i + 4] == 0x8b && base[i + 5] == 0xc4 && base[i + 6] == 0xe2 && BlockAt(base + i)) return base + i;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return nullptr;
}

std::atomic<float*> scanFound{nullptr};
std::atomic<bool> stopScan{false};
void Scan() {
    const ULONGLONG t0 = GetTickCount64();
    scanSkipped = 0;
    MEMORY_BASIC_INFORMATION m{};
    size_t looked = 0;
    for (uint8_t* a = reinterpret_cast<uint8_t*>(0x10000); !stopScan.load() && VirtualQuery(a, &m, sizeof(m)) == sizeof(m);
         a = static_cast<uint8_t*>(m.BaseAddress) + m.RegionSize) {
        if (m.State != MEM_COMMIT || m.Protect != PAGE_READWRITE || m.Type != MEM_PRIVATE) continue;
        looked += m.RegionSize;
        if (const uint8_t* hit = ScanRegion(static_cast<const uint8_t*>(m.BaseAddress), m.RegionSize)) {
            scanFound.store(reinterpret_cast<float*>(const_cast<uint8_t*>(hit) - kMaterialAt + kFadeAt));
            scanState.store(2);
            float ext = 0, dens = 0;
            std::memcpy(&ext, hit, 4), std::memcpy(&dens, hit + 8, 4);
            Log("Shroud fog block found at %p (%zu MB looked through, %llu ms; Shroud extinction %g, density %g%s; %d resource copies passed over)", hit - kMaterialAt,
                looked >> 20, GetTickCount64() - t0, ext, dens, ext == 0.35f && dens == 1.0f ? "" : ": changed by another mod", scanSkipped.load());
            return;
        }
    }
    scanState.store(3);
    Log("Shroud fog block not found yet (%zu MB looked through, %llu ms); looking again in a while", looked >> 20, GetTickCount64() - t0);
}

bool Read(float* fade, float out[2]) { return SafeCopy(fade, out, 8); }
bool Write(float* fade, const float value[2]) {
    __try {
        if (!FadeValid(fade)) return false;
        fade[0] = value[0], fade[1] = value[1];
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
float* Barrier(float* fade, int i) { return reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(fade) - kFadeAt + kBarrierAt[i]); }
bool BarrierPlausible(float v) { return v > 0.0f && v < 20.0f; }
constexpr float kBarrierFloor[2] = {0.175f, 0.25f}; // half the known values: below is a share this mod left
// The barriers as wanted: amount 1 = the game's own.
void WriteBarriers(float amount) {
    if (!kept || !FadeValid(kept->fade)) return;
    __try {
        for (int i = 0; i < 2; ++i) {
            float* at = Barrier(kept->fade, i);
            const float now = *at;
            const bool game = BarrierPlausible(now) && now >= kBarrierFloor[i];
            if (kept->barrierWritten && now != kept->barrierWrote[i] && game) kept->barrier[i] = now; // (the game set its own again)
            if (!kept->barrierWritten && game) kept->barrier[i] = now;
            if (!BarrierPlausible(kept->barrier[i])) kept->barrier[i] = kGameBarrier[i];
            const float target = amount >= 0.999f ? kept->barrier[i] : kept->barrier[i] * amount;
            if (now != target) *at = target;
            kept->barrierWrote[i] = target;
        }
        kept->barrierWritten = amount < 0.999f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}
bool Plausible(const float v[2]) { return v[0] > 0.0f && v[0] < 0.1f && v[1] >= 0.0f && v[1] <= 1.0f; }
// The game's own values, not a share this mod left: at least half the known ones (a share is never taken for the game's,
// which would thin it again)
bool GameLike(const float v[2]) { return Plausible(v) && v[0] >= 0.5f * kGameFade[0]; }

// Puts the game's own pair back (the mod turned off, a hot reload).
void Restore() {
    if (!kept) return;
    WriteBarriers(1.0f); // (always: barriers this mod left thinned go back even when it lost track of them)
    float now[2];
    const bool thinned = kept->fade && Read(kept->fade, now) && !GameLike(now); // (left thinned, whoever we thought had it)
    if (!kept->written && !thinned) return;
    if (FadeValid(kept->fade) && GameLike(kept->vanilla)) Write(kept->fade, kept->vanilla);
    kept->written = false;
}

// A few times a second from the game's thread. amount: the share of the game's fog to show (1 = the game's own).
ULONGLONG nextScan = 0;
bool reported = false;
void Tick(bool inWorld, float amount) {
    if (!kept) return;
    amount = amount < 0.0f ? 0.0f : amount > 1.0f ? 1.0f : amount;
    const bool want = amount < 0.999f;
    if (kept->fade && !FadeValid(kept->fade)) kept->fade = nullptr; // (the world went, or its bytes changed: look again)
    if (!kept->fade) {
        // looked for in every world, also at 100%: a block this mod left thinned (a crash, a hot reload, a world reload)
        // must get the game's values back
        if (!inWorld) return;
        const int state = scanState.load();
        if (state == 2) {
            kept->fade = scanFound.exchange(nullptr);
            scanState.store(0);
            float now[2];
            if (kept->fade && Read(kept->fade, now)) {
                if (GameLike(now)) {
                    kept->vanilla[0] = now[0], kept->vanilla[1] = now[1];
                    kept->written = false;
                } else {
                    // thinned already (0 or a share): by this mod; the game's own values from before, else the known ones
                    if (!Plausible(kept->vanilla)) std::memcpy(kept->vanilla, kGameFade, sizeof(kGameFade));
                    kept->wrote[0] = now[0], kept->wrote[1] = now[1];
                    kept->written = true;
                }
            }
            kept->barrierWritten = true; // (WriteBarriers sorts out whose they are)
        } else if (state != 1 && GetTickCount64() >= nextScan) {
            nextScan = GetTickCount64() + 20000;
            scanState.store(1);
            std::thread(Scan).detach();
        }
        if (!kept->fade) return;
    }
    float now[2];
    if (!Read(kept->fade, now)) return;
    if (kept->written && (now[0] != kept->wrote[0] || now[1] != kept->wrote[1]) && GameLike(now)) {
        // the game set its own values again (a new world, a settings change): they are the game's now
        kept->vanilla[0] = now[0], kept->vanilla[1] = now[1];
        kept->written = false;
    }
    if (!kept->written && GameLike(now)) kept->vanilla[0] = now[0], kept->vanilla[1] = now[1];
    if (!want) return Restore();
    WriteBarriers(amount);
    const float target[2] = {kept->vanilla[0] * amount, kept->vanilla[1] * amount};
    if (now[0] == target[0] && now[1] == target[1] && kept->written) return;
    if (Write(kept->fade, target)) {
        kept->wrote[0] = target[0], kept->wrote[1] = target[1];
        kept->written = true;
        if (!reported) reported = true, Log("Shroud fog at %.0f%% of the game's (fade %g, %g -> %g, %g)", amount * 100.0f, kept->vanilla[0], kept->vanilla[1], target[0], target[1]);
    }
}

} // namespace fog
