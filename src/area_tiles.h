#pragma once
// The Shroud's voxels relabeled by area: pure data code, shared with the offline check (tools/areas/check.cpp).
//
// A tile of the Shroud's voxel world (KFC content): byte gx, byte gz, gx*gz u24 offsets, then a group per 8-voxel column:
// u16 chunks, u16 header bytes, the header's bits (runs: gamma count, coded bit, then a uniform chunk's material and
// density bytes or 10-bit sizes), the data. A coded chunk is a forward bit stream plus literal bytes from its end: 512
// materials in runs, then densities. A whole column belongs to one root, so its materials (Shroud kinds) are changed in
// place, byte by byte, and nothing moves. Kinds this mod added are never changed again, so doing it twice is harmless.
#include "root_knowledge.h"
#include "root_places.h"
#include "root_surface.h"
#include <cstddef>
#include <cstring>

namespace area_tiles {

constexpr uint8_t kNone = 255;
constexpr int kLevels = 7, kBaseLevel = 5; // level 5: 1 m voxels, 8 m columns; every level below doubles that

struct Maps {
    uint8_t owner[area_data::kSide * area_data::kSide]; // [z * side + x]
    uint8_t coarse[(640 * 640) + (320 * 320) + (160 * 160) + (80 * 80) + (40 * 40)]; // levels 4..0, one after the other
    uint8_t kind[area_data::kRoots][17];                // the new kind for a level's own, 0: stays
};

inline int Side(int level) { return level >= kBaseLevel ? area_data::kSide << (level - kBaseLevel) : area_data::kSide >> (kBaseLevel - level); }
inline uint8_t Owner(const Maps& m, int level, int x, int z) {
    if (x < 0 || z < 0 || x >= Side(level) || z >= Side(level)) return kNone;
    if (level >= kBaseLevel) return m.owner[size_t(z >> (level - kBaseLevel)) * area_data::kSide + (x >> (level - kBaseLevel))];
    size_t at = 0;
    for (int l = kBaseLevel - 1; l > level; --l) at += size_t(Side(l)) * Side(l);
    return m.coarse[at + size_t(z) * Side(level) + x];
}

inline void Build(Maps& m) {
    memset(m.owner, kNone, sizeof(m.owner));
    for (int z = 0; z < area_data::kSide; ++z)
        for (int i = area_data::kRowStart[z]; i < area_data::kRowStart[z + 1]; ++i)
            memset(m.owner + size_t(z) * area_data::kSide + area_data::kRun[i].x, area_data::kRun[i].root, area_data::kRun[i].length);
    // coarser columns: the root most of their ground belongs to
    size_t at = 0;
    for (int level = kBaseLevel - 1; level >= 0; --level) {
        const int side = Side(level), step = 1 << (kBaseLevel - level);
        for (int z = 0; z < side; ++z)
            for (int x = 0; x < side; ++x) {
                uint16_t count[area_data::kRoots]{};
                int best = -1;
                for (int a = 0; a < step; ++a)
                    for (int b = 0; b < step; ++b) {
                        const uint8_t o = m.owner[size_t(z * step + a) * area_data::kSide + x * step + b];
                        if (o != kNone && (++count[o], best < 0 || count[o] > count[best])) best = o;
                    }
                m.coarse[at++] = best < 0 ? kNone : uint8_t(best);
            }
    }
    memset(m.kind, 0, sizeof(m.kind));
    for (int i = 0; i < area_data::kKinds; ++i) m.kind[area_data::kKind[i].root][area_data::kKind[i].kind] = uint8_t(area_data::kGameKinds + 1 + i);
    for (const auto& s : area_data::kShare) m.kind[s.root][s.kind] = uint8_t(area_data::kGameKinds + 1 + s.index);
}

struct Bits { // (a 64-bit window: a tile has a million bits to go through)
    const uint8_t* data;
    size_t size, at = 0; // the next byte to take in
    uint64_t window = 0;
    int have = 0;
    void Fill() {
        while (have <= 56) window |= uint64_t(at < size ? data[at] : 0) << have, ++at, have += 8;
    }
    uint32_t Take(int bits) {
        if (have < bits) Fill();
        const uint32_t v = uint32_t(window & ((uint64_t(1) << bits) - 1));
        window >>= bits, have -= bits;
        return v;
    }
    uint32_t One() { return Take(1); }
    uint32_t Count() {
        uint32_t v = 1;
        while (One()) {
            v = v * 2 | One();
            if (v > 0x10000) return v; // (not a real count)
        }
        return v;
    }
};

inline void Relabel(uint8_t& kind, const uint8_t (&to)[17]) {
    if (kind < 17 && to[kind]) kind = to[kind];
}

// Returns the columns changed, or -1 when the data is not as expected (then nothing more is touched).
inline int Patch(uint8_t* tile, size_t size, const Maps& m, int level, int firstX, int firstZ) {
    if (!tile || size < 2) return 0;
    const int gx = tile[0], gz = tile[1], groups = gx * gz;
    const size_t base = 2 + 3 * size_t(groups);
    if (base > size) return -1;
    int changed = 0;
    for (int i = 0; i < groups; ++i) {
        const uint8_t owner = Owner(m, level, firstX + i % gx, firstZ + i / gx);
        if (owner == kNone) continue;
        const auto offset = [&](int n) { return tile[2 + n * 3] | size_t(tile[3 + n * 3]) << 8 | size_t(tile[4 + n * 3]) << 16; };
        const size_t from = offset(i), to = i + 1 < groups ? offset(i + 1) : size - base;
        if (to <= from) continue;
        if (base + to > size || to - from < 4) return -1;
        uint8_t* g = tile + base + from;
        const uint32_t chunks = g[0] | g[1] << 8, header = g[2] | g[3] << 8;
        if (4 + header > to - from) return -1;
        Bits head{g + 4, header};
        uint8_t* data = g + 4 + header;
        const size_t length = to - from - 4 - header;
        size_t at = 0;
        for (uint32_t y = 0; y < chunks;) {
            const uint32_t run = head.Count();
            if (!head.One()) {
                if (head.One()) { // a new uniform material, maybe with a density of its own
                    if (at >= length) return -1;
                    Relabel(data[at++], m.kind[owner]);
                    if (head.One()) ++at;
                }
                y += run;
                continue;
            }
            for (uint32_t n = 0; n < run && y < chunks; ++n, ++y) {
                const uint32_t bytes = head.Take(10);
                if (at + bytes > length) return -1;
                Bits code{data + at, bytes};
                size_t back = bytes;
                for (uint32_t v = 0; v < 512;) {
                    if (code.One()) {
                        if (!back) return -1;
                        Relabel(data[at + --back], m.kind[owner]);
                    }
                    v += code.Count();
                    if (v > 512) return -1;
                }
                at += bytes;
            }
        }
        ++changed;
    }
    return changed;
}

} // namespace area_tiles
