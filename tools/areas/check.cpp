// Offline check of src/area_tiles.h on every tile of the game's Shroud (tools/areas/check.py feeds it).
#include "../../src/area_tiles.h"
#include <cstdint>
static area_tiles::Maps maps;
extern "C" __declspec(dllexport) void init() { area_tiles::Build(maps); }
extern "C" __declspec(dllexport) int owner(int l, int x, int z) { return area_tiles::Owner(maps, l, x, z); }
extern "C" __declspec(dllexport) int newkind(int r, int k) { return maps.kind[r][k]; }
extern "C" __declspec(dllexport) int patch(uint8_t* t, size_t n, int l, int x, int z) { return area_tiles::Patch(t, n, maps, l, x, z); }
// the whole decode of one tile: per chunk column, voxels per kind; and what its densities are. High = the rule for kinds over 127.
struct B { const uint8_t* d; size_t n, p; int o() { size_t q = p++; return q >> 3 < n ? d[q >> 3] >> (q & 7) & 1 : 0; } unsigned g() { unsigned v = 1; while (o()) v = v * 2 | o(); return v; } };
extern "C" __declspec(dllexport) int decode(const uint8_t* t, size_t size, uint32_t* count /*[groups][256]*/, uint64_t* dens /*literals, bad, 0, 255, other, chunks*/) {
    int gx = t[0], gz = t[1], ng = gx * gz; size_t base = 2 + 3 * size_t(ng);
    for (int i = 0; i < ng; ++i) {
        auto off = [&](int n) { return t[2 + n * 3] | size_t(t[3 + n * 3]) << 8 | size_t(t[4 + n * 3]) << 16; };
        size_t a = off(i), b = i + 1 < ng ? off(i + 1) : size - base; if (b <= a) continue;
        const uint8_t* g = t + base + a; uint32_t n = g[0] | g[1] << 8, h = g[2] | g[3] << 8; B hb{g + 4, h, 0}; const uint8_t* d = g + 4 + h; size_t at = 0; uint8_t mat = 0;
        for (uint32_t y = 0; y < n;) {
            unsigned r = hb.g();
            if (!hb.o()) { if (hb.o()) { mat = d[at++]; if (hb.o()) { ++dens[6]; ++at; } } unsigned e = y + r > n ? n - y : r; count[i * 256 + mat] += e * 512; y += r; continue; }
            for (unsigned c = 0; c < r && y < n; ++c, ++y) {
                unsigned s = 0; for (int k = 0; k < 10; ++k) s |= hb.o() << k;
                B x{d + at, s, 0}; size_t back = s; uint8_t m[512], p2 = 0, p1 = 0;
                for (unsigned v = 0; v < 512;) { uint8_t val = x.o() ? d[at + --back] : p2; unsigned q = x.g(); if (v + q > 512) return -1; memset(m + v, val, q); v += q; p2 = p1; p1 = val; }
                for (int v = 0; v < 512; ++v) ++count[i * 256 + m[v]];
                ++dens[5]; uint8_t last = 0;
                for (unsigned v = 0; v < 512;) {
                    uint8_t k = m[v], w; unsigned q;
                    if (!x.o()) w = k ? k > 127 ? last : 255 : 0, q = x.g();
                    else { if (!back) { ++dens[1]; break; } ++dens[0]; w = d[at + --back]; if (k > 127) last = w; q = w == 0 || w == 255 || k > 127 ? x.g() : 1; }
                    if (v + q > 512) { ++dens[1]; break; }
                    dens[w == 0 ? 2 : w == 255 ? 3 : 4] += q; v += q;
                }
                if (((x.p + 7) >> 3) != back) ++dens[7];
                at += s;
            }
        }
    }
    return ng;
}
// the drawn fog (src/area_fog.h)
#include "../../src/area_fog.h"
static area_fog::Owners fogOwners;
extern "C" __declspec(dllexport) void fog_init() { area_fog::Build(fogOwners, maps); }
extern "C" __declspec(dllexport) int fog_owner(int x, int z) { return fogOwners.at[z * area_fog::kSide + x]; }
extern "C" __declspec(dllexport) void fog_cleared(const uint64_t* bits, int kind, uint64_t* out) {
    uint64_t c[4]; memcpy(c, bits, 32); const area_fog::Roots r = area_fog::Cleared(maps, c, kind); out[0] = r.bits[0], out[1] = r.bits[1];
}
extern "C" __declspec(dllexport) int fog_cut(uint8_t* data, const uint8_t* resource, const uint64_t* roots) {
    area_fog::Model m; memcpy(&m.tiles, resource, 4); memcpy(m.size, resource + 48, 12); memcpy(m.origin, resource + 92, 12);
    int32_t at; memcpy(&at, resource + 60, 4); m.grid = reinterpret_cast<const uint16_t*>(resource + 60 + at); uint32_t n; memcpy(&n, resource + 64, 4); m.cells = n;
    static uint8_t uses[0x8000]; return area_fog::Cut(data, m, fogOwners, {{roots[0], roots[1]}}, uses);
}
// the World Map's Shroud pictures (src/map_fog.h)
#include "../../src/map_fog.h"
extern "C" __declspec(dllexport) int map_cut(uint8_t* data, const uint64_t* roots, int tile) { static map_fog::Work w; return map_fog::Cut(data, fogOwners, {{roots[0], roots[1]}}, tile, w); }
extern "C" __declspec(dllexport) void map_touched(int tile, uint64_t* out) { const area_fog::Roots r = map_fog::Touched(fogOwners, tile); out[0] = r.bits[0], out[1] = r.bits[1]; }
extern "C" __declspec(dllexport) void fog_areas(const uint64_t* bits, uint64_t* out) { // the areas that are cleared with these kinds
    uint64_t c[4]; memcpy(c, bits, 32); const area_fog::Roots r = area_fog::Areas(maps, c); out[0] = r.bits[0], out[1] = r.bits[1];
}
