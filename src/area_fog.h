#pragma once
// The fog the game draws, without the areas of destroyed Shroud Roots: pure data code, shared with the offline check
// (tools/areas/check.cpp).
//
// Drawing does not use the Shroud's voxels (area_tiles.h). Each Shroud level has one finished fog model for the whole
// overworld (keen::VolumetricFog3ModelResource): 16 m voxels in tiles of 16 x 16 x 16 (neighbors share their border, so a
// tile every 15), as BC5 blocks: the first 8 bytes of a block are the fog's density (BC4, 0 = none) of 4 x 4 voxels (x, height) in a slice (z).
#include "area_tiles.h"

namespace area_fog {

constexpr int kSide = area_data::kSide / 2, kTile = 4096;
struct Model { uint32_t tiles, size[3]; int32_t origin[3]; const uint16_t* grid; size_t cells; }; // grid: 0x8000 + tile, or 0
struct Roots { // which roots' areas are gone, for one Shroud level
    uint64_t bits[2];
    bool Has(uint8_t root) const { return root < area_data::kRoots && bits[root >> 6] >> (root & 63) & 1; }
    bool operator==(const Roots& o) const { return bits[0] == o.bits[0] && bits[1] == o.bits[1]; }
    explicit operator bool() const { return bits[0] | bits[1]; }
};

// cleared: a bit per Shroud kind, as the game has them.
// Whose area is cleared, by the kinds that are an area's own. A small part of an area may go with a neighbor's kind
// (area_data::kShare): with that neighbor destroyed the area itself still stands.
inline Roots Areas(const area_tiles::Maps& m, const uint64_t (&cleared)[4]) {
    const auto gone = [&](int kind) { return kind && cleared[kind >> 6] >> (kind & 63) & 1; };
    Roots r{}, own{};
    for (int i = 0; i < area_data::kKinds; ++i) {
        const int root = area_data::kKind[i].root;
        own.bits[root >> 6] |= uint64_t(1) << (root & 63);
        if (gone(area_data::kGameKinds + 1 + i)) r.bits[root >> 6] |= uint64_t(1) << (root & 63);
    }
    for (int root = 0; root < area_data::kRoots; ++root) // (all of it goes with neighbors)
        for (int k = 1; !(own.bits[root >> 6] >> (root & 63) & 1) && k <= 16; ++k)
            if (gone(m.kind[root][k])) r.bits[root >> 6] |= uint64_t(1) << (root & 63);
    return r;
}
// The roots whose share of this level is cleared.
inline Roots Cleared(const area_tiles::Maps& m, const uint64_t (&cleared)[4], int level) {
    const auto gone = [&](int kind) { return kind && cleared[kind >> 6] >> (kind & 63) & 1; };
    const Roots whole = Areas(m, cleared);
    Roots r{};
    for (int root = 0; root < area_data::kRoots; ++root) {
        bool any = gone(m.kind[root][level]);
        // (this root has no Shroud of this level, but the model's soft edges reach into its area: with the rest of it)
        if (!m.kind[root][level]) any = whole.bits[root >> 6] >> (root & 63) & 1;
        if (any) r.bits[root >> 6] |= uint64_t(1) << (root & 63);
    }
    return r;
}

// The root of each 16 m column, a little wider than the Shroud itself for the models' soft edges.
struct Owners { uint8_t at[kSide * kSide]; };
inline void Build(Owners& o, const area_tiles::Maps& m) {
    for (int z = 0; z < kSide; ++z)
        for (int x = 0; x < kSide; ++x) o.at[z * kSide + x] = area_tiles::Owner(m, area_tiles::kBaseLevel - 1, x, z);
    constexpr int kNear[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    static uint8_t was[kSide * kSide];
    for (int pass = 0; pass < 3; ++pass) {
        memcpy(was, o.at, sizeof(was));
        for (int z = 1; z < kSide - 1; ++z)
            for (int x = 1; x < kSide - 1; ++x)
                for (int n = 0; was[z * kSide + x] == area_tiles::kNone && n < 8; ++n)
                    if (const uint8_t v = was[(z + kNear[n][1]) * kSide + x + kNear[n][0]]; v != area_tiles::kNone) {
                        o.at[z * kSide + x] = v;
                        break;
                    }
    }
}

inline void Decode(const uint8_t (&b)[8], uint8_t (&v)[16]) {
    int p[8] = {b[0], b[1]};
    for (int i = 1; i < 7; ++i) p[i + 1] = b[0] > b[1] ? ((7 - i) * b[0] + i * b[1] + 3) / 7 : i < 5 ? ((5 - i) * b[0] + i * b[1] + 2) / 5 : i == 5 ? 0 : 255;
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) bits |= uint64_t(b[2 + i]) << (8 * i);
    for (int i = 0; i < 16; ++i) v[i] = uint8_t(p[bits >> (3 * i) & 7]);
}
inline void Encode(const uint8_t (&v)[16], uint8_t (&b)[8]) { // from the highest value down to 0
    int top = 0;
    for (const uint8_t x : v) top = x > top ? x : top;
    memset(b, 0, 8);
    if (!top) return;
    b[0] = uint8_t(top);
    uint64_t bits = 0;
    for (int i = 0; i < 16; ++i) {
        const int step = ((top - v[i]) * 14 + top) / (2 * top); // 0: the top .. 7: none
        bits |= uint64_t(step == 0 ? 0 : step == 7 ? 1 : step + 1) << (3 * i);
    }
    for (int i = 0; i < 6; ++i) b[2 + i] = uint8_t(bits >> (8 * i));
}

// The cleared part of a grid column: for each slice (z) a bit for each x.
inline bool Rows(const Model& m, const Owners& owners, const Roots& gone, uint32_t tx, uint32_t tz, uint16_t (&row)[16]) {
    bool any = false;
    for (int s = 0; s < 16; ++s) {
        row[s] = 0;
        for (int i = 0; i < 16; ++i) {
            const int x = m.origin[0] + int(tx) * 15 + i, z = m.origin[2] + int(tz) * 15 + s;
            if (x >= 0 && z >= 0 && x < kSide && z < kSide && gone.Has(owners.at[z * kSide + x])) row[s] |= uint16_t(1 << i), any = true;
        }
    }
    return any;
}

// The roots whose area this model has tiles in: the others don't concern it.
inline Roots Touched(const Model& m, const Owners& owners) {
    Roots r{};
    for (uint32_t tz = 0; tz < m.size[2]; ++tz)
        for (uint32_t tx = 0; tx < m.size[0]; ++tx) {
            bool any = false;
            for (uint32_t ty = 0; ty < m.size[1]; ++ty) any |= m.grid[(size_t(tz) * m.size[1] + ty) * m.size[0] + tx] >= 0x8000;
            for (int i = 0; any && i < 256; ++i) {
                const int x = m.origin[0] + int(tx) * 15 + (i & 15), z = m.origin[2] + int(tz) * 15 + (i >> 4);
                if (x < 0 || z < 0 || x >= kSide || z >= kSide) continue;
                if (const uint8_t o = owners.at[z * kSide + x]; o < area_data::kRoots) r.bits[o >> 6] |= uint64_t(1) << (o & 63);
            }
        }
    return r;
}

// Takes the cleared roots' fog out of a model's tiles. Returns the tiles changed. (data may be memory that is slow to read:
// only blocks on an area's border are read) uses: a byte for each tile. A few tiles stand in several places, most of them in
// the sea around the map: such a tile is changed only when all its places are cleared the same way.
inline int Cut(uint8_t* data, const Model& m, const Owners& owners, const Roots& gone, uint8_t* uses) {
    memset(uses, 0, m.tiles);
    for (size_t i = 0; i < m.cells; ++i)
        if (const uint32_t t = m.grid[i] & 0x7FFF; m.grid[i] >= 0x8000 && t < m.tiles && uses[t] < 2) ++uses[t];
    const auto alike = [&](uint32_t tile, const uint16_t (&row)[16]) {
        for (size_t i = 0; i < m.cells; ++i) {
            if (m.grid[i] != (0x8000 | tile)) continue;
            uint16_t other[16];
            Rows(m, owners, gone, uint32_t(i % m.size[0]), uint32_t(i / (size_t(m.size[0]) * m.size[1])), other);
            if (memcmp(row, other, sizeof(row))) return false;
        }
        return true;
    };
    int changed = 0;
    for (uint32_t tz = 0; tz < m.size[2]; ++tz)
        for (uint32_t tx = 0; tx < m.size[0]; ++tx) {
            uint16_t row[16];
            if (!Rows(m, owners, gone, tx, tz, row)) continue;
            for (uint32_t ty = 0; ty < m.size[1]; ++ty) {
                const uint16_t cell = m.grid[(size_t(tz) * m.size[1] + ty) * m.size[0] + tx];
                const uint32_t t = cell & 0x7FFF;
                if (cell < 0x8000 || t >= m.tiles || !uses[t]) continue;
                if (uses[t] > 1 && !alike(t, row)) continue;
                uses[t] = 0; // (done)
                uint8_t* tile = data + size_t(t) * kTile;
                for (int s = 0; s < 16; ++s)
                    for (int bx = 0; bx < 4; ++bx) {
                        const int four = row[s] >> (bx * 4) & 15;
                        for (int by = 0; four && by < 4; ++by) {
                            uint8_t* block = tile + s * 256 + by * 64 + bx * 16;
                            uint8_t b[8]{};
                            if (four != 15) {
                                uint8_t v[16];
                                memcpy(b, block, 8);
                                Decode(b, v);
                                for (int i = 0; i < 16; ++i)
                                    if (four >> (i & 3) & 1) v[i] = 0;
                                Encode(v, b);
                            }
                            memcpy(block, b, 8);
                        }
                    }
                ++changed;
            }
        }
    return changed;
}

} // namespace area_fog
