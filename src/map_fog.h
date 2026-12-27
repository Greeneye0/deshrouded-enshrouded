#pragma once
// The Shroud on the game's own World Map, without the areas of destroyed Shroud Roots: pure data code, shared with the
// offline check (tools/areas/check.cpp).
//
// The map is 10 x 10 tiles of 1024 m, row by row from the south. Each has a "fog zone" picture (area_data::kMapTile):
// 1024 x 1024, BC5, rows from north to south. Red (the first 8 bytes of a block) is the depth into the Shroud, 0 outside
// and about 13 more per metre up to 255; green is the Flame level the Shroud needs. The map draws nothing where the depth is 0.
#include "area_fog.h"

namespace map_fog {

constexpr int kTiles = 10, kBlocks = 256, kBytes = kBlocks * kBlocks * 16;
constexpr int kPerMetre = 13, kReach = 5, kSquare = 4; // the depth goes back up over 5 blocks; an area's square is 4 blocks (16 m)

// The roots whose area is in a tile, or near enough to change it.
inline area_fog::Roots Touched(const area_fog::Owners& owners, int tile) {
    area_fog::Roots r{};
    const int x0 = tile % kTiles * 64, z0 = tile / kTiles * 64;
    for (int z = z0 - 3; z < z0 + 67; ++z)
        for (int x = x0 - 3; x < x0 + 67; ++x)
            if (x >= 0 && z >= 0 && x < area_fog::kSide && z < area_fog::kSide)
                if (const uint8_t o = owners.at[z * area_fog::kSide + x]; o < area_data::kRoots) r.bits[o >> 6] |= uint64_t(1) << (o & 63);
    return r;
}

inline void Encode(const uint8_t (&v)[16], uint8_t (&b)[8]) { // between the block's lowest and highest value
    int low = 255, high = 0;
    for (const int x : v) low = x < low ? x : low, high = x > high ? x : high;
    memset(b, 0, 8);
    b[0] = uint8_t(high), b[1] = uint8_t(low);
    if (low == high) return;
    uint64_t bits = 0;
    for (int i = 0; i < 16; ++i) {
        const int step = ((high - v[i]) * 14 + high - low) / (2 * (high - low)); // 0: the highest .. 7: the lowest
        bits |= uint64_t(step == 0 ? 0 : step == 7 ? 1 : step + 1) << (3 * i);
    }
    for (int i = 0; i < 6; ++i) b[2 + i] = uint8_t(bits >> (8 * i));
}

// Takes the cleared areas out of a tile. Returns the blocks changed. (data may be slow to read: only blocks near an edge are)
struct Work { uint16_t away[kBlocks + 2 * kReach + 2][kBlocks + 2 * kReach + 2]; };
inline int Cut(uint8_t* data, const area_fog::Owners& owners, const area_fog::Roots& gone, int tile, Work& w) {
    constexpr int kSide = kBlocks + 2 * kReach + 2, kFar = kReach * 3 + 3;
    const int x0 = tile % kTiles * kBlocks - kReach - 1, z0 = tile / kTiles * kBlocks - kReach - 1; // in blocks, from the south-west
    const auto square = [&](int x, int z) {
        x = x < 0 ? 0 : x >= area_fog::kSide ? area_fog::kSide - 1 : x, z = z < 0 ? 0 : z >= area_fog::kSide ? area_fog::kSide - 1 : z;
        return int(gone.Has(owners.at[z * area_fog::kSide + x]));
    };
    // how far each block is from a cleared one, in thirds of a block. Cleared: where the squares around are, by distance (a
    // slanting edge instead of steps)
    bool any = false;
    for (int z = 0; z < kSide; ++z) {
        const int bz = z0 + z - 2 + 4096, r = bz / kSquare - 1024, fz = (bz % kSquare) * 2 + 1;
        for (int x = 0; x < kSide; ++x) {
            const int bx = x0 + x - 2 + 4096, c = bx / kSquare - 1024, fx = (bx % kSquare) * 2 + 1;
            const int share = (square(c, r) * (8 - fx) + square(c + 1, r) * fx) * (8 - fz) + (square(c, r + 1) * (8 - fx) + square(c + 1, r + 1) * fx) * fz;
            w.away[z][x] = share >= 32 ? 0 : kFar;
            any |= share >= 32;
        }
    }
    if (!any) return 0;
    const auto nearer = [&](int z, int x, int dz, int dx, int step) {
        const int a = z + dz, b = x + dx;
        if (a >= 0 && b >= 0 && a < kSide && b < kSide && w.away[a][b] + step < w.away[z][x]) w.away[z][x] = uint16_t(w.away[a][b] + step);
    };
    for (int z = 0; z < kSide; ++z)
        for (int x = 0; x < kSide; ++x) nearer(z, x, 0, -1, 3), nearer(z, x, -1, 0, 3), nearer(z, x, -1, -1, 4), nearer(z, x, -1, 1, 4);
    for (int z = kSide - 1; z >= 0; --z)
        for (int x = kSide - 1; x >= 0; --x) nearer(z, x, 0, 1, 3), nearer(z, x, 1, 0, 3), nearer(z, x, 1, 1, 4), nearer(z, x, 1, -1, 4);
    int changed = 0;
    for (int row = 0; row < kBlocks; ++row) // (from the north)
        for (int col = 0; col < kBlocks; ++col) {
            const int z = kBlocks - 1 - row + kReach + 1, x = col + kReach + 1;
            if (w.away[z][x] >= kFar) continue;
            uint8_t* block = data + (size_t(row) * kBlocks + col) * 16;
            uint8_t b[8]{};
            if (w.away[z][x]) {
                uint8_t v[16];
                memcpy(b, block, 8);
                area_fog::Decode(b, v);
                for (int i = 0; i < 16; ++i) { // the distance at each metre, between the blocks' centers
                    const int px = (i & 3) * 2 - 3, pz = 3 - (i >> 2) * 2; // eighths of a block from the center
                    const int sx = px < 0 ? -1 : 1, sz = pz < 0 ? -1 : 1, fx = px * sx, fz = pz * sz;
                    const int d = (w.away[z][x] * (8 - fx) + w.away[z][x + sx] * fx) * (8 - fz) + (w.away[z + sz][x] * (8 - fx) + w.away[z + sz][x + sx] * fx) * fz;
                    const int most = d * 4 * kPerMetre / (64 * 3);
                    if (v[i] > most) v[i] = uint8_t(most);
                }
                Encode(v, b);
            }
            memcpy(block, b, 8);
            ++changed;
        }
    return changed;
}

} // namespace map_fog
