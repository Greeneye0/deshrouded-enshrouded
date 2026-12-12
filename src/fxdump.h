#pragma once
// dev only (DESHROUDED_DEV): every effect instance the world renderer runs, with its position and its effect, read-only.
// Trigger: create greeneye\deshrouded\fxdump while in a world; the result is greeneye\deshrouded\fxdump.txt.
// Layout as Radiance resolves it (Radiance/src/layout_table.cpp, re/atlas/lights.md): manager = renderer + 0x950;
// instances manager+0x50 / count +0x58, 0xC0 each (handle +8, WorldTransform +0x18, effect index +0x70, 64 parameter
// bytes +0x74); system = manager+8 with the loaded-effect table (offsets read from the lookup function's own code).
namespace fxdump {

constexpr char kStage[] = "49 8B CC E8 ?? ?? ?? ?? 49 83 BC 24 38 0A 00 00 00 74";
constexpr char kFxLookup[] = "40 57 48 83 EC 20 4C 8B 5A 08 48 8B FA 4C 8B 12 49 8B C3 49 0B C2 4C 8B C9 0F 84 ?? ?? ?? ?? 83 B9 ?? ?? "
                             "00 00 00 48 89 5C 24 30 48 8B 99 ?? ?? 00 00";
constexpr char kFxMove[] = "48 83 EC 28 4D 8B C8 4C 8B D1 85 D2 0F 84 ?? ?? ?? ?? 44 0F B7 C2 4C 3B 41 58 0F 83 ?? ?? ?? ?? 4B 8D 0C "
                           "40 4D 8B 42 50 48 C1 E1 06";
constexpr char kFxCreate[] = "48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 20 48 8B 6A 08 48 8B FA 48 8B 52 28 49 8B "
                             "F1 4D 8B D8 4C 8B F1";
constexpr char kFxDestroy[] = "85 D2 0F 84 ?? ?? ?? ?? 48 8B C4 56 57 48 81 EC E8 00 00 00 48 8B 71 08 48 8B F9 0F B7 CA 48 3B 4F 58 "
                              "0F 83 ?? ?? ?? ?? 48 89 58 08";
using CreateFn = void (*)(uint32_t* out, void* manager, const uint8_t* guid, const void* transform, const void* settings);
using DestroyFn = void (*)(void* manager, uint32_t handle);
CreateFn create = nullptr;
DestroyFn destroy = nullptr;
std::wstring killRequest, reviveRequest;
struct Killed { uint8_t guid[16]; uint8_t transform[56]; uint8_t params[64]; uint32_t revived; };
Killed killed[8];
int killedCount = 0;
using StageFn = void (*)(void*);
using MoveFn = void (*)(void* manager, uint32_t handle, const void* transform);
MoveFn move = nullptr;
std::wstring hideRequest, showRequest, flagRequest;
struct Moved { uint32_t slot, handle; uint8_t transform[56]; };
Moved moved[32];
int movedCount = 0;
StageFn next = nullptr;
std::wstring request, output;
uint32_t tCapacity, tBitmap, tKeys, tValues, tRecords;

template <class T> bool Peek(const void* at, T& out) { return SafeCopy(at, &out, sizeof(T)); }

// disp32 at fn+at after the guard bytes, or 0
uint32_t Disp(const GreeneyeHost* host, uint8_t* fn, size_t at, const uint8_t* guard, size_t n) {
    uint8_t b[8]{};
    host->read(fn + at, b, n + 4);
    if (memcmp(b, guard, n) != 0) return 0;
    uint32_t d;
    memcpy(&d, b + n, 4);
    return d < 0x10000 ? d : 0;
}

const uint8_t* BlobArray(const uint8_t* at, uint32_t& count) {
    int32_t rel = 0;
    count = 0;
    if (!Peek(at, rel) || !Peek(at + 4, count) || !rel) return nullptr;
    return at + rel;
}

void Resource(FILE* f, const uint8_t* blob) {
    uint32_t n = 0;
    float cullMin = 0, cullMax = 0;
    Peek(blob, cullMin), Peek(blob + 4, cullMax);
    fprintf(f, " cull %.0f-%.0f particles[", cullMin, cullMax);
    if (const uint8_t* particles = BlobArray(blob + 20, n)) {
        for (uint32_t i = 0; i < n && i < 16; ++i) {
            const uint8_t* p = particles + i * 104;
            uint32_t length = 0, maxCount = 0;
            char name[64]{};
            if (const uint8_t* text = BlobArray(p, length)) SafeCopy(text, name, length < 63 ? length : 63);
            Peek(p + 20, maxCount);
            for (char& c : name)
                if (c && (c < 32 || c > 126)) c = '?';
            fprintf(f, "%s%s:%u", i ? " " : "", name, maxCount);
        }
    }
    fprintf(f, "] params[");
    if (const uint8_t* fields = BlobArray(blob + 108, n)) {
        for (uint32_t i = 0; i < n && i < 32; ++i) {
            uint32_t hash = 0, type = 0;
            uint8_t range[2]{};
            Peek(fields + i * 12, hash), Peek(fields + i * 12 + 4, type), Peek(fields + i * 12 + 8, range);
            fprintf(f, "%s%08x:%08x@%u", i ? " " : "", hash, type, range[0]);
        }
    }
    fprintf(f, "]");
}

void Run(void* renderer) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, output.c_str(), L"w") || !f) return;
    uint8_t *manager = nullptr, *system = nullptr;
    Peek(static_cast<uint8_t*>(renderer) + 0x950, manager);
    if (manager) Peek(manager + 8, system);
    fprintf(f, "renderer %p manager %p system %p table %x %x %x %x %x\n", renderer, manager, system, tCapacity, tBitmap, tKeys,
            tValues, tRecords);
    uint64_t cap = 0;
    uint64_t* used = nullptr;
    uint8_t *keys = nullptr, *records = nullptr;
    uint32_t* values = nullptr;
    if (system && tCapacity)
        Peek(system + tCapacity, cap), Peek(system + tBitmap, used), Peek(system + tKeys, keys), Peek(system + tValues, values),
            Peek(system + tRecords, records);
    static uint32_t keyOf[65536];
    std::memset(keyOf, 0xff, sizeof(keyOf));
    if (used && keys && values && cap <= 65536)
        for (uint64_t i = 0; i < cap; ++i) {
            uint64_t word = 0;
            uint32_t value = 0;
            if (!Peek(used + i / 64, word) || !(word >> (i % 64) & 1) || !Peek(values + i, value) || value >= 65536) continue;
            keyOf[value] = static_cast<uint32_t>(i);
        }
    uint8_t* instances = nullptr;
    uint64_t count = 0;
    if (manager) Peek(manager + 0x50, instances), Peek(manager + 0x58, count);
    fprintf(f, "instances %llu\n", count);
    for (uint64_t i = 0; instances && i < count && i < 65536; ++i) {
        uint8_t record[0xc0];
        if (!Peek(instances + i * 0xc0, record)) continue;
        uint32_t handle, index;
        int64_t pos[3];
        float scale[3];
        memcpy(&handle, record + 8, 4), memcpy(&index, record + 0x70, 4), memcpy(pos, record + 0x18, 24), memcpy(scale, record + 0x18 + 40, 12);
        if (!handle) continue;
        fprintf(f, "inst %llu h %08x pos %.2f %.2f %.2f scale %.2f flags %08x res %u guid ", i, handle, pos[0] / 4294967296.0,
                pos[1] / 4294967296.0, pos[2] / 4294967296.0, scale[0], *reinterpret_cast<uint32_t*>(record + 0x68), index);
        uint8_t guid[16]{};
        if (index < 65536 && keyOf[index] != 0xffffffffu && keys) Peek(keys + keyOf[index] * 16ull, guid);
        for (uint8_t b : guid) fprintf(f, "%02x", b);
        fprintf(f, " params ");
        for (int k = 0; k < 64; ++k) fprintf(f, "%02x", record[0x74 + k]);
        uint8_t* blob = nullptr;
        if (records) Peek(records + index * 0xc0ull + 0x10, blob);
        if (blob) Resource(f, blob);
        fprintf(f, "\n");
    }
    fclose(f);
}

// dev test: fxhide holds slot numbers; those effects go 2 km down (the game's own move), fxshow puts them back
void HideShow(void* renderer) {
    uint8_t* manager = nullptr;
    uint8_t* instances = nullptr;
    if (!move || !Peek(static_cast<uint8_t*>(renderer) + 0x950, manager) || !manager || !Peek(manager + 0x50, instances) || !instances) return;
    FILE* f = nullptr;
    if (!_wfopen_s(&f, hideRequest.c_str(), L"r") && f) {
        unsigned long long want = 0;
        if (fscanf_s(f, "%llx", &want) != 1 || want != reinterpret_cast<uintptr_t>(renderer)) { fclose(f); return; }
        unsigned slot;
        while (movedCount < 32 && fscanf_s(f, "%u", &slot) == 1) {
            Moved& m = moved[movedCount];
            uint8_t* entry = instances + slot * 0xc0ull;
            if (!Peek(entry + 8, m.handle) || !m.handle || !SafeCopy(entry + 0x18, m.transform, 56)) continue;
            m.slot = slot;
            uint8_t down[56];
            memcpy(down, m.transform, 56);
            int64_t y;
            memcpy(&y, down + 8, 8);
            y -= int64_t(2000) << 32;
            memcpy(down + 8, &y, 8);
            move(manager, m.handle, down);
            ++movedCount;
            Log("fx slot %u (handle %08x) moved down", slot, m.handle);
        }
        fclose(f);
        DeleteFileW(hideRequest.c_str());
    }
    // fxflag: "<renderer hex> <slot> <flags hex>": the instance's flags (+0x68; VfxBaseEffectParametersFlag 1 IsActive,
    // 2 IsHidden), then a nudge through move so the change is uploaded
    if (!_wfopen_s(&f, flagRequest.c_str(), L"r") && f) {
        unsigned long long want = 0;
        unsigned slot = 0, flags = 0;
        const bool ok = fscanf_s(f, "%llx %u %x", &want, &slot, &flags) == 3 && want == reinterpret_cast<uintptr_t>(renderer);
        fclose(f);
        if (ok) {
            DeleteFileW(flagRequest.c_str());
            uint8_t* entry = instances + slot * 0xc0ull;
            uint32_t handle = 0, before = 0;
            uint8_t at[56];
            if (Peek(entry + 8, handle) && handle && Peek(entry + 0x68, before) && SafeCopy(entry + 0x18, at, 56)) {
                *reinterpret_cast<volatile uint32_t*>(entry + 0x68) = flags;
                uint8_t nudged[56];
                memcpy(nudged, at, 56);
                nudged[0] ^= 1; // (1/4G of a metre)
                move(manager, handle, nudged);
                move(manager, handle, at);
                Log("fx slot %u flags %08x -> %08x", slot, before, flags);
            }
        }
    }
    // fxkill: "<renderer hex> slot..." stops those effects with the game's destroy (their GUID, place and parameters
    // kept); fxrevive starts them again with the game's create
    if (!_wfopen_s(&f, killRequest.c_str(), L"r") && f) {
        unsigned long long want = 0;
        const bool mine = fscanf_s(f, "%llx", &want) == 1 && want == reinterpret_cast<uintptr_t>(renderer);
        unsigned slot;
        uint8_t* system = nullptr;
        uint8_t* keys = nullptr;
        uint32_t* values = nullptr;
        uint64_t* used = nullptr;
        uint64_t cap = 0;
        Peek(manager + 8, system);
        if (system) Peek(system + tCapacity, cap), Peek(system + tBitmap, used), Peek(system + tKeys, keys), Peek(system + tValues, values);
        while (mine && destroy && killedCount < 8 && fscanf_s(f, "%u", &slot) == 1) {
            uint8_t* entry = instances + slot * 0xc0ull;
            uint32_t handle = 0, index = 0;
            Killed& k = killed[killedCount];
            if (!Peek(entry + 8, handle) || !handle || !Peek(entry + 0x70, index) || !SafeCopy(entry + 0x18, k.transform, 56) ||
                !SafeCopy(entry + 0x74, k.params, 64))
                continue;
            bool found = false;
            for (uint64_t i = 0; used && keys && values && i < cap && !found; ++i) {
                uint64_t word = 0;
                uint32_t value = 0;
                if (Peek(used + i / 64, word) && (word >> (i % 64) & 1) && Peek(values + i, value) && value == index)
                    found = SafeCopy(keys + i * 16, k.guid, 16);
            }
            if (!found) continue;
            destroy(manager, handle);
            k.revived = 0;
            ++killedCount;
            Log("fx slot %u (handle %08x) stopped", slot, handle);
        }
        fclose(f);
        if (mine) DeleteFileW(killRequest.c_str());
    }
    if (create && DeleteFileW(reviveRequest.c_str())) {
        for (int i = 0; i < killedCount; ++i) {
            uint8_t settings[0x48]{};
            memcpy(settings, killed[i].params, 64);
            settings[0x40] = 1;
            uint32_t out = 0;
            create(&out, manager, killed[i].guid, killed[i].transform, settings);
            Log("fx started again: handle %08x", out);
        }
        killedCount = 0;
    }
    if (DeleteFileW(showRequest.c_str())) {
        for (int i = 0; i < movedCount; ++i) {
            uint32_t handle = 0;
            if (Peek(instances + moved[i].slot * 0xc0ull + 8, handle) && handle == moved[i].handle) move(manager, handle, moved[i].transform);
        }
        Log("fx: %d moved back", movedCount);
        movedCount = 0;
    }
}

void Stage(void* renderer) {
    {
        greeneye::Lease lease;
        if (lease && renderer) HideShow(renderer);
        static ULONGLONG until = 0;
        static void* done[4];
        if (lease && renderer) {
            const ULONGLONG now = GetTickCount64();
            if (DeleteFileW(request.c_str())) until = now + 1000, memset(done, 0, sizeof(done));
            bool seen = false;
            for (void* d : done) seen |= d == renderer;
            if (now < until && !seen) {
                for (void*& d : done)
                    if (!d) { d = renderer; break; }
                wchar_t name[32];
                swprintf_s(name, L"-%llx.txt", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(renderer)));
                const std::wstring keep = output;
                output = output.substr(0, output.size() - 4) + name;
                Run(renderer);
                output = keep;
                Log("fxdump written for renderer %p", renderer);
            }
        }
    }
    next(renderer);
}

void Init(const GreeneyeHost* host) {
    if (!host->modDir || !host->redirectCall) return;
    request = std::wstring(host->modDir) + L"fxdump";
    output = std::wstring(host->modDir) + L"fxdump.txt";
    hideRequest = std::wstring(host->modDir) + L"fxhide";
    showRequest = std::wstring(host->modDir) + L"fxshow";
    flagRequest = std::wstring(host->modDir) + L"fxflag";
    killRequest = std::wstring(host->modDir) + L"fxkill";
    reviveRequest = std::wstring(host->modDir) + L"fxrevive";
    create = reinterpret_cast<CreateFn>(host->find(kFxCreate, nullptr));
    destroy = reinterpret_cast<DestroyFn>(host->find(kFxDestroy, nullptr));
    move = reinterpret_cast<MoveFn>(host->find(kFxMove, nullptr));
    if (uint8_t* lookup = host->find(kFxLookup, nullptr)) {
        tCapacity = Disp(host, lookup, 0x2B, (const uint8_t*)"\x48\x8B\x99", 3);
        tBitmap = Disp(host, lookup, 0x42, (const uint8_t*)"\x4C\x8B\xB1", 3);
        tKeys = Disp(host, lookup, 0x6E, (const uint8_t*)"\x49\x8B\xB1", 3);
        tValues = Disp(host, lookup, 0xCF, (const uint8_t*)"\x49\x8B\x81", 3);
        tRecords = Disp(host, lookup, 0xE5, (const uint8_t*)"\x49\x8B\xB9", 3);
    }
    if (uint8_t* stage = host->find(kStage, nullptr))
        next = reinterpret_cast<StageFn>(host->redirectCall(stage + 3, reinterpret_cast<void*>(&Stage)));
    Log("fxdump ready (stage %s, table %x %x %x %x %x)", next ? "found" : "missing", tCapacity, tBitmap, tKeys, tValues, tRecords);
}

} // namespace fxdump
