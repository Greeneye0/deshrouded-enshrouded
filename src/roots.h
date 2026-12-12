#pragma once
// The Shroud Root's purple cloud: an effect (VFX) of its own, effect id 87469d56-a98c-064d-ace8-5b1ee4a52134 (one fog
// particle and one glow; found 2026-12-11 by stopping it in game). Its loaded resource's draw distance
// (keen::VfxResource cullingDistanceMin/Max, 200 / 250 m) is shrunk to a few centimetres while the fog slider is at 50% or
// lower, so the game stops drawing every root's cloud; the game's own values go back when the slider goes up, Deshrouded
// is switched off, or the mod reloads. Nothing of the game's effect instances is touched (killing a root still works as
// in the game). Uses the effect table the way Radiance does (layout_table.cpp).
namespace roots {

// The clouds, by effect GUID: the Shroud Root's purple cloud, and the blue haze of the small Shroud growths (found the
// same way, 2026-12-11).
constexpr int kClouds = 2;
constexpr uint8_t kCloud[kClouds][16] = {
    {0x87, 0x46, 0x9d, 0x56, 0xa9, 0x8c, 0x06, 0x4d, 0xac, 0xe8, 0x5b, 0x1e, 0xe4, 0xa5, 0x21, 0x34},
    {0x17, 0x9a, 0x01, 0xb3, 0xdc, 0x9f, 0x04, 0x43, 0xa6, 0x44, 0x18, 0xa6, 0xe1, 0x94, 0x73, 0xba},
};
constexpr float kHidden[2] = {0.01f, 0.02f};

struct Cloud {
    float* cull;          // the resource's cullingDistanceMin/Max
    float game[2];        // the game's values
    bool written;
};
struct Kept {             // host->keep: the next generation finds what this one wrote
    Cloud cloud[kClouds];
};
Kept* kept = nullptr;
using StageFn = void (*)(void*);
StageFn next = nullptr;
std::atomic<bool> want{false};
ULONGLONG nextLook = 0;

template <class T> bool Peek(const void* at, T& out) { return SafeCopy(at, &out, sizeof(T)); }

bool WritePair(float* at, const float v[2]) {
    DWORD old = 0;
    if (!VirtualProtect(at, 8, PAGE_READWRITE, &old)) return false;
    bool ok = true;
    __try {
        at[0] = v[0], at[1] = v[1];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    VirtualProtect(at, 8, old, &old);
    return ok;
}

bool GameLike(const float v[2]) { return v[0] >= 1.0f && v[1] >= v[0] && v[1] < 100000.0f; }

// The cloud's resource in the loaded-effect table (scanned: a GUID that is not loaded must never reach the game's lookup).
float* Find(void* renderer, const uint8_t (&guid)[16]) {
    uint8_t *manager = nullptr, *system = nullptr;
    if (!Peek(static_cast<uint8_t*>(renderer) + R.fxManager, manager) || !manager || !Peek(manager + R.fxSystem, system) || !system)
        return nullptr;
    uint64_t cap = 0;
    uint64_t* used = nullptr;
    uint8_t *keys = nullptr, *records = nullptr;
    uint32_t* values = nullptr;
    if (!Peek(system + R.fxCapacity, cap) || !Peek(system + R.fxBitmap, used) || !Peek(system + R.fxKeys, keys) ||
        !Peek(system + R.fxValues, values) || !Peek(system + R.fxRecords, records) || !used || !keys || !values || !records ||
        cap > 65536)
        return nullptr;
    for (uint64_t i = 0; i < cap; ++i) {
        uint64_t word = 0;
        uint8_t key[16];
        uint32_t index = 0;
        if (!Peek(used + i / 64, word) || !(word >> (i % 64) & 1) || !Peek(keys + i * 16, key) || memcmp(key, guid, 16) != 0) continue;
        uint8_t* blob = nullptr;
        if (!Peek(values + i, index) || index >= 65536 || !Peek(records + index * R.fxRecordSize + R.fxRecordResource, blob) || !blob)
            return nullptr;
        return reinterpret_cast<float*>(blob);
    }
    return nullptr; // (not loaded yet: no Shroud near)
}

void Restore() {
    if (!kept) return;
    for (Cloud& c : kept->cloud) {
        if (!c.written) continue;
        float now[2];
        if (c.cull && Peek(c.cull, now) && now[0] == kHidden[0] && now[1] == kHidden[1]) WritePair(c.cull, c.game);
        c.written = false;
    }
}

void TickOne(void* renderer, int which) {
    Cloud& c = kept->cloud[which];
    float* cull = Find(renderer, kCloud[which]);
    if (!cull) return;
    float v[2];
    if (!Peek(cull, v)) return;
    if (c.written && (cull != c.cull || v[0] != kHidden[0] || v[1] != kHidden[1])) c.written = false; // (reloaded)
    if (!want.load(std::memory_order_relaxed)) {
        if (c.written) {
            if (v[0] == kHidden[0] && v[1] == kHidden[1]) WritePair(cull, c.game);
            c.written = false;
        }
        return;
    }
    if (c.written) return;
    if (!GameLike(v)) {
        if (v[0] != kHidden[0] || v[1] != kHidden[1]) return; // (unknown values: leave them)
        if (!GameLike(c.game)) c.game[0] = which == 0 ? 200.0f : 100.0f, c.game[1] = which == 0 ? 250.0f : 110.0f; // (left by a gone build)
    } else {
        c.game[0] = v[0], c.game[1] = v[1];
    }
    c.cull = cull;
    if (WritePair(cull, kHidden)) {
        c.written = true;
        Log("%s hidden (draw distance %g-%g m -> none)", which == 0 ? "Shroud Root clouds" : "Shroud growth haze", c.game[0], c.game[1]);
    }
}

void Tick(void* renderer) {
    const ULONGLONG now = GetTickCount64();
    if (now < nextLook) return;
    nextLook = now + 500;
    for (int i = 0; i < kClouds; ++i) TickOne(renderer, i);
}

void SafeTick(void* renderer) {
    __try {
        Tick(renderer);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void Stage(void* renderer) {
    {
        greeneye::Lease lease;
        if (lease && renderer && kept) SafeTick(renderer);
    }
    next(renderer);
}

void Init(const GreeneyeHost* host) {
    kept = static_cast<Kept*>(host->keep("deshrouded.roots.2", sizeof(Kept)));
    if (!R.roots || !kept || !host->redirectCall) return;
    next = reinterpret_cast<StageFn>(host->redirectCall(R.stage + 3, reinterpret_cast<void*>(&Stage)));
    if (!next) Log("could not reach the frame's staging call; Shroud Root clouds stay");
}

} // namespace roots
