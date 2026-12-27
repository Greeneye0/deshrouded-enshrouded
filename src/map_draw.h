// Cleared areas on the game's own World Map (and the minimap drawn from it). Included inside main.cpp's namespace, after
// area_draw.h, which calls Changed.
//
// The game loads a map tile's Shroud picture when the tile is first shown and keeps it. Its pictures are read by a loading
// job, which then copies the finished ones to the graphics card: right before that the cleared areas are taken out
// (map_fog.h). When they change later, a tile's picture is dropped the way the game drops one for want of room, once no
// frame uses it any more, and the game loads it again.
//   - a picture in the loader's list: +0x08 the image, +0x20 the last frame it was used in, +0x28 kept for good, +0x30 its
//     resource (which starts with the content's size and hash), +0x4c reads under way;
//   - a read in the job's list: +0x08 the content's size and hash, +0x30 1 for a picture, +0x68 where its data is in the
//     job's memory (+0xe0) and +0x6c the room for it, +0x84 its state (3: read, not copied yet).
namespace map_draw {

constexpr int kCount = map_fog::kTiles * map_fog::kTiles;
struct Kept { area_fog::Roots cut[kCount]; }; // as the pictures on the graphics card are
Kept* kept = nullptr;
bool ready = false;
SRWLOCK lock = SRWLOCK_INIT; // gone and kept->cut
area_fog::Roots gone{}, touched[kCount]{};
map_fog::Work* work = nullptr; // (one thread at a time: the loading job)
struct { uint32_t entry; int waited; area_fog::Roots want; } tiles[kCount]{}; // (the interface's thread)
struct Key { uint8_t guid[16]; uint32_t type, index; uint64_t zero; };
using CopyFn = void (*)(uint8_t* job);
using ImageFn = uint32_t* (*)(uint8_t* ui, uint32_t* image, const Key* key);
using DropFn = void (*)(uint8_t* loader, uint8_t* entry);
CopyFn nextCopy = nullptr;
ImageFn nextImage = nullptr;

void Changed(const area_fog::Roots& now) {
    AcquireSRWLockExclusive(&lock);
    gone = now;
    ReleaseSRWLockExclusive(&lock);
}
area_fog::Roots Want(int tile) { return {{gone.bits[0] & touched[tile].bits[0], gone.bits[1] & touched[tile].bits[1]}}; } // (lock is held)

int Tile(const uint32_t (&content)[4]) {
    if (content[0] != map_fog::kBytes) return -1;
    for (int i = 0; i < kCount; ++i)
        if (area_data::kMapTile[i][0] && !memcmp(area_data::kMapTile[i], content + 1, 12)) return i;
    return -1;
}

int cutFailed = 0;
void CutRead(uint8_t* job) { // (guarded)
    uint8_t** list = *reinterpret_cast<uint8_t***>(job + 0x90);
    const uint64_t count = *reinterpret_cast<uint64_t*>(job + 0x98);
    uint8_t* memory = *reinterpret_cast<uint8_t**>(job + 0xe0);
    for (uint64_t i = 0; list && memory && i < count && i < 0x1000; ++i) {
        uint8_t* read = list[i];
        if (!read || read[0x84] != 3 || read[0x30] != 1) continue;
        uint32_t content[4];
        memcpy(content, read + 8, 16);
        const int tile = Tile(content);
        if (tile < 0) continue;
        AcquireSRWLockExclusive(&lock);
        const area_fog::Roots want = Want(tile);
        const bool had = bool(kept->cut[tile]);
        kept->cut[tile] = want;
        ReleaseSRWLockExclusive(&lock);
        const uint32_t from = *reinterpret_cast<uint32_t*>(read + 0x28) % *reinterpret_cast<uint32_t*>(job + R.mapAlign); // (the file is read from a round place)
        if (*reinterpret_cast<uint32_t*>(read + 0x6c) < from + map_fog::kBytes) continue;
        const int blocks = want ? map_fog::Cut(memory + *reinterpret_cast<uint32_t*>(read + 0x68) + from, *area_draw::owners, want, tile, *work) : 0;
        if (blocks || had) Log("the World Map's tile %d: the Shroud of %d squares of 4 m changed", tile, blocks);
    }
}
void GuardedCutRead(uint8_t* job) {
    __try {
        CutRead(job);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (++cutFailed >= 3) ready = false;
    }
}
void CopyHook(uint8_t* job) {
    if (greeneye::Lease lease; lease && ready && job) GuardedCutRead(job);
    nextCopy(job);
}

// The tile's picture in the loader's list, or null. (guarded)
uint8_t* Entry(uint8_t* loader, int tile) {
    uint8_t* entries = *reinterpret_cast<uint8_t**>(loader + R.mapEntries);
    const uint64_t count = *reinterpret_cast<uint64_t*>(loader + R.mapEntries + 8);
    if (!entries || count > 0x20000) return nullptr;
    const auto is = [&](uint64_t i) {
        const uint32_t* resource = i < count ? *reinterpret_cast<uint32_t**>(entries + i * 0x50 + 0x30) : nullptr;
        return resource && resource[0] == uint32_t(map_fog::kBytes) && !memcmp(resource + 1, area_data::kMapTile[tile], 12);
    };
    if (is(tiles[tile].entry)) return entries + size_t(tiles[tile].entry) * 0x50;
    for (uint64_t i = 0; i < count; ++i)
        if (is(i)) return tiles[tile].entry = uint32_t(i), entries + i * 0x50;
    return nullptr;
}
// Whether the tile goes without its picture in this frame, so that it can be loaded anew.
bool Reload(uint8_t* ui, int tile) { // (guarded)
    auto& t = tiles[tile];
    AcquireSRWLockShared(&lock);
    const area_fog::Roots want = Want(tile), cut = kept->cut[tile];
    ReleaseSRWLockShared(&lock);
    if (want == cut) return false;
    if (!(t.want == want)) t.want = want, t.waited = 0;
    if (t.waited > 400) return false; // (something keeps it in use: it stays as it is)
    uint8_t* a = *reinterpret_cast<uint8_t**>(ui + 0x10);
    uint8_t* b = a ? *reinterpret_cast<uint8_t**>(a + 0x58) : nullptr;
    uint8_t* loader = b ? *reinterpret_cast<uint8_t**>(b + R.mapLoader) : nullptr;
    uint8_t* entry = loader ? Entry(loader, tile) : nullptr;
    if (!entry || !*reinterpret_cast<uint64_t*>(entry + 8) || entry[0x4c]) return false; // not there yet: it is cut when it comes
    ++t.waited;
    if (entry[0x28]) return false;
    const uint64_t used = *reinterpret_cast<uint64_t*>(entry + 0x20), done = R.mapFrameDone(*reinterpret_cast<void**>(loader + 8));
    if (!used) return false;
    if (used > done) return true; // a frame on its way still shows it
    R.mapDrop(loader, entry);
    t.waited = 0;
    return false;
}
int reloadFailed = 0;
bool GuardedReload(uint8_t* ui, int tile) {
    __try {
        return Reload(ui, tile);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (++reloadFailed >= 3) ready = false;
        return false;
    }
}
uint32_t* ImageHook(uint8_t* ui, uint32_t* image, const Key* key) {
    greeneye::Lease lease;
    if (lease && ready && ui && key && key->index >= 8 && !(key->index & 1) && key->index < 8 + 2 * kCount && area_data::kMapTile[(key->index - 8) / 2][0] &&
        GuardedReload(ui, int(key->index - 8) / 2)) {
        *image = 0;
        return image;
    }
    return nextImage(ui, image, key);
}

#ifdef DESHROUDED_DEV
// map-view.request (x z [zoom]) in the mod's folder: the open World Map moves there, without focus. Only on the exe of
// 2026-12-15, for tests; the canvas' units are metres, its y from the north edge.
using CanvasFn = void (*)(void* widget, uint8_t* view);
CanvasFn nextCanvas = nullptr;
void CanvasHook(void* widget, uint8_t* view) {
    static ULONGLONG next = 0;
    if (greeneye::Lease lease; lease && view && GetTickCount64() >= next) {
        next = GetTickCount64() + 300;
        const std::wstring path = g_ini.substr(0, g_ini.rfind(L'\\') + 1) + L"map-view.request";
        float x = 0, z = 0, zoom = 0;
        if (FILE* f = _wfopen(path.c_str(), L"r")) {
            const int n = fscanf_s(f, "%f %f %f", &x, &z, &zoom);
            fclose(f);
            DeleteFileW(path.c_str());
            if (n >= 2) {
                const float was = *reinterpret_cast<float*>(view + 0x10), spot[2] = {x, 10240.0f - z};
                *reinterpret_cast<uint64_t*>(view + 0x188) = 0;
                reinterpret_cast<void (*)(void*, const float*, uint8_t)>(reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)) + 0xdab410)(view, spot, 1);
                *reinterpret_cast<float*>(view + 0x10) = *reinterpret_cast<float*>(view + 0x210) = n > 2 ? zoom : was;
                Log("dev: the map is at %.0f %.0f, zoom %.3f (was %.3f)", x, z, n > 2 ? zoom : was, was);
            }
        }
    }
    nextCanvas(widget, view);
}
void DevInit(const GreeneyeHost* host) {
    auto* exe = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    if (R.mapImageCall != exe + 0xd96dea + 42 || exe[0xc43fc0] != 0xe8) return; // (another exe)
    nextCanvas = reinterpret_cast<CanvasFn>(host->redirectCall(exe + 0xc43fc0, reinterpret_cast<void*>(&CanvasHook)));
    Log("dev: map-view.request %s", nextCanvas ? "works" : "does not work");
}
#endif

void Init(const GreeneyeHost* host) {
    if (!R.areaMap || !area_draw::ready) return;
    kept = static_cast<Kept*>(host->keep("deshrouded.mapdraw.1", sizeof(Kept)));
    work = new (std::nothrow) map_fog::Work;
    if (!kept || !work) return;
    for (int i = 0; i < kCount; ++i) touched[i] = area_data::kMapTile[i][0] ? map_fog::Touched(*area_draw::owners, i) : area_fog::Roots{};
    nextCopy = reinterpret_cast<CopyFn>(host->redirectCall(R.mapCopyCall, reinterpret_cast<void*>(&CopyHook)));
    nextImage = reinterpret_cast<ImageFn>(host->redirectCall(R.mapImageCall, reinterpret_cast<void*>(&ImageHook)));
    ready = nextCopy && nextImage;
#ifdef DESHROUDED_DEV
    DevInit(host);
#endif
    if (!ready) Log("could not reach the World Map's pictures; it still shows the Shroud of cleared areas");
}

} // namespace map_draw
