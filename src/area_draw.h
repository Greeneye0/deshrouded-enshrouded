// The drawn fog of cleared areas. Included inside main.cpp's namespace, after areas.h.
//
// The game draws the Shroud from finished fog models, not from its voxels (area_fog.h): one per Shroud level for the whole
// overworld, always there, and one per root's patch, which goes when the root falls. So with a whole area cleared (areas.h)
// its haze would stay. This cuts the areas out of the level models:
//   - a model's data goes to the graphics card once, when it is loaded. Right before that copy the cleared areas are taken out;
//   - when the cleared areas change, the models concerned are loaded again, into the same place. The game goes on drawing the
//     old data until the new one is there, then draws the fog anew.
// A record of a loaded model: +0x10 the model resource, +0x48 its state (0 no place yet, 1 to be read, 2 reading, 3 read,
// 4 being copied, 5 there), +0xa0 the data on its way to the graphics card {address, size}.
namespace area_draw {

constexpr int kModels = int(std::size(area_data::kFog));
enum : uint8_t { kToRead = 1, kRead = 3, kThere = 5 };
struct Kept { // the models as they are on the graphics card
    struct Model { void* manager; uint32_t handle; area_fog::Roots cut; bool loading, known; } model[kModels];
};
Kept* kept = nullptr;
bool ready = false;
area_fog::Owners* owners = nullptr;
SRWLOCK lock = SRWLOCK_INIT;
uint64_t cleared[4]{};           // by Shroud kind, as this player's game has them
area_fog::Roots gone[kModels]{}; // the roots to cut, from it
using LoadFn = void (*)(uint8_t* manager, const uint32_t* handle);
using UpdateFn = void (*)(void** scene, const uint32_t* level);
LoadFn nextLoad = nullptr;
UpdateFn nextUpdate = nullptr;

// This player's mapping, after the game's update of it. (cleared.h)
void Cleared(void* map) {
    uint64_t now[4]{};
    if (!ready || !SafeCopy(static_cast<uint8_t*>(map) + 0x560, now, sizeof(now)) || !memcmp(now, cleared, sizeof(now))) return;
    area_fog::Roots roots[kModels];
    for (int i = 0; i < kModels; ++i) roots[i] = area_fog::Cleared(*areas::maps, now, area_data::kFog[i].kind);
    AcquireSRWLockExclusive(&lock);
    memcpy(cleared, now, sizeof(now));
    memcpy(gone, roots, sizeof(gone));
    ReleaseSRWLockExclusive(&lock);
    const area_fog::Roots any = area_fog::Areas(*areas::maps, now);
    area_map::Publish(*owners, any);
    map_draw::Changed(any);
}

uint8_t* Record(uint8_t* manager, uint32_t handle) { // (as the game finds it)
    struct { uint8_t* pages; uint64_t count; } pool{};
    uint64_t shift = 0, mask = 0;
    if (!handle || !SafeCopy(manager + 0x168, &pool, 16) || !SafeCopy(manager + 0x190, &shift, 8) || !SafeCopy(manager + 0x1a0, &mask, 8)) return nullptr;
    const uint64_t page = (handle & 0xFFFF) >> (shift & 63), item = handle & 0xFFFF & mask;
    struct { uint8_t* items; uint64_t count; } list{};
    if (page >= pool.count || !SafeCopy(pool.pages + page * 0x40 + 8, &list, 16) || item >= list.count) return nullptr;
    uint32_t used = 0;
    if (!SafeCopy(list.items + item * 0xc0, &used, 4) || (used & 0x7FFFFFFF) != handle >> 16) return nullptr;
    return list.items + item * 0xc0 + 8;
}
int Which(const uint8_t* resource) { // the level model this is, or -1
    struct { uint32_t tiles, pad, content[4]; } head;
    if (!SafeCopy(resource, &head, sizeof(head))) return -1;
    for (int i = 0; i < kModels; ++i)
        if (area_data::kFog[i].tiles == head.tiles && !memcmp(area_data::kFog[i].content, head.content, 16)) return i;
    return -1;
}
bool ReadModel(const uint8_t* resource, area_fog::Model& m) {
    int32_t at;
    uint32_t count;
    memcpy(&m.tiles, resource, 4), memcpy(m.size, resource + 48, 12), memcpy(m.origin, resource + 92, 12);
    memcpy(&at, resource + 60, 4), memcpy(&count, resource + 64, 4);
    m.grid = reinterpret_cast<const uint16_t*>(resource + 60 + at), m.cells = count;
    return m.tiles <= 0x8000 && uint64_t(m.size[0]) * m.size[1] * m.size[2] == count;
}
int GuardedCut(uint8_t* data, uint64_t size, const uint8_t* resource, const area_fog::Roots& roots) {
    static uint8_t uses[0x8000]; // (one thread: the game's scene update)
    __try {
        area_fog::Model m;
        if (!ReadModel(resource, m) || size < uint64_t(m.tiles) * area_fog::kTile) return -1;
        return area_fog::Cut(data, m, *owners, roots, uses);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
struct { area_fog::Roots roots; bool known; } touched[kModels]{};
const area_fog::Roots& Touched(int which, const uint8_t* resource) {
    auto& t = touched[which];
    if (!t.known) {
        t.known = true;
        __try {
            area_fog::Model m;
            if (ReadModel(resource, m)) t.roots = area_fog::Touched(m, *owners);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            t.roots = {};
        }
    }
    return t.roots;
}

void LoadHook(uint8_t* manager, const uint32_t* handle) { // each loaded fog model, each frame
    {
        greeneye::Lease lease;
        uint8_t* record = lease && ready && !g_off.load(std::memory_order_relaxed) ? Record(manager, *handle) : nullptr;
        uint8_t* resource = nullptr;
        int which = -1;
        if (record && SafeCopy(record + 0x10, &resource, 8) && resource && (which = Which(resource)) >= 0) {
            Kept::Model& m = kept->model[which];
            const uint8_t state = record[0x48];
            if (m.manager != manager || m.handle != *handle) m = {manager, *handle, {}, false, false};
            AcquireSRWLockShared(&lock);
            area_fog::Roots want = gone[which];
            ReleaseSRWLockShared(&lock);
            const area_fog::Roots& its = Touched(which, resource);
            want.bits[0] &= its.bits[0], want.bits[1] &= its.bits[1];
            if (state == kRead) {
                struct { uint8_t* data; uint64_t size; } to{};
                int tiles = 0;
                LARGE_INTEGER t0, t1, second;
                QueryPerformanceCounter(&t0);
                if (want && SafeCopy(record + 0xa0, &to, 16) && to.data) tiles = GuardedCut(to.data, to.size, resource, want);
                QueryPerformanceCounter(&t1), QueryPerformanceFrequency(&second);
                if (tiles < 0) {
                    ready = false;
                    Log("the Shroud's drawn fog is not as expected; cleared areas keep their haze");
                } else if (tiles || m.cut) {
                    Log("the drawn fog of Shroud level %d: %d of %u blocks changed in %.1f ms", area_data::kFog[which].kind - 1, tiles, area_data::kFog[which].tiles,
                        double(t1.QuadPart - t0.QuadPart) * 1000 / double(second.QuadPart));
                }
                m.cut = want, m.known = true;
            } else if (state == kThere) {
                if (m.loading && m.known) { // the new data is there: have the fog drawn from it (both kinds: normal and deadly)
                    InterlockedOr(reinterpret_cast<volatile LONG*>(manager + 0xc8), 6);
                    m.loading = false;
                }
                if (!m.loading && !(m.cut == want)) record[0x48] = kToRead, m.loading = true, m.known = false;
            }
        }
    }
    nextLoad(manager, handle);
}

// The game takes a model that is not "there" out of the drawn fog. One that is only loaded again still has its old data in
// place, so while the game looks, it is.
void UpdateHook(void** scene, const uint32_t* level) {
    greeneye::Lease lease;
    struct { uint8_t* state; uint8_t was; } hidden[kModels];
    int count = 0;
    if (lease && kept) {
        uint8_t* manager = nullptr;
        SafeCopy(scene + 1, &manager, 8);
        for (Kept::Model& m : kept->model) {
            if (!m.loading || !manager || m.manager != manager) continue;
            uint8_t* record = Record(manager, m.handle);
            if (record && record[0x48] >= kToRead && record[0x48] < kThere) hidden[count++] = {record + 0x48, record[0x48]}, record[0x48] = kThere;
        }
    }
    nextUpdate(scene, level);
    for (int i = 0; i < count; ++i) *hidden[i].state = hidden[i].was;
}

void Init(const GreeneyeHost* host) {
    if (!R.areaFog || !areas::ready || !host->redirectCall) return;
    kept = static_cast<Kept*>(host->keep("deshrouded.areadraw.1", sizeof(Kept)));
    owners = new (std::nothrow) area_fog::Owners;
    if (!kept || !owners) return;
    area_fog::Build(*owners, *areas::maps);
    nextLoad = reinterpret_cast<LoadFn>(host->redirectCall(R.fogModelLoad, reinterpret_cast<void*>(&LoadHook)));
    nextUpdate = reinterpret_cast<UpdateFn>(host->redirectCall(R.fogModelUpdate, reinterpret_cast<void*>(&UpdateHook)));
    ready = nextLoad && nextUpdate;
    if (!ready) Log("could not reach the game's fog models; cleared areas keep their haze");
}

} // namespace area_draw
