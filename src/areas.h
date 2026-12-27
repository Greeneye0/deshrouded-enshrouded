// Shroud Root Progress. Included inside main.cpp's namespace, before cleared.h, whose hooks call Before.
//
// In the game a destroyed Shroud Root clears one round patch: voxels of a Shroud kind of their own, listed in the
// FogVoxelMapping resource with an id. All other Shroud has one of the 16 general kinds (its level) and no id. This gives
// all the Shroud of the overworld to the 79 roots (area_data.h; made by tools/areas) and leaves the rest to the game:
//   - the resource's table gets a new entry per root and level: the level, the root's own id, the box of the area. The game
//     then does with a whole area what it does with a patch, on every side: the timer, plants, light, building, saves (what is
//     drawn of the fog is in area_draw.h);
//   - the voxels are relabeled with the new kinds as a tile finishes loading, before anything reads it (area_tiles.h).
// Off, the new entries have no id and act like the general kinds, so the switch works at once, both ways. A game started
// with the setting off keeps the table and the voxels as they are until it is switched on.
// Every Shroud Root counts: the 56 outside and the 23 in Elixir Wells (Vorgoth's patch goes after his fight).
// If a game update changes the Shroud's table, the check in Extend fails and all this stays off.
namespace areas {

struct Entry { // one Shroud kind in the resource
    uint8_t decorative, level, pad[2];
    uint32_t id;
    uint32_t pad2[2];
    float low[4], high[4];
};
static_assert(sizeof(Entry) == 0x30);
struct Table { // the resource: where its entries are, from its own address
    int32_t at;
    uint32_t count;
};
constexpr size_t kCounter = 0x58; // the mapping's change counter (layout_table.cpp checks it in the code)
struct Kept {
    Entry* entries; // the longer table, near the resource; never freed (the game reads it from then on)
    bool wanted;      // the new entries have their roots' ids
    unsigned version; // the ids in it changed
};
Kept* kept = nullptr;
bool ready = false;
std::atomic<bool> want{false};     // the setting
std::atomic<bool> extended{false}; // the game's table knows the new kinds: tiles may be relabeled
std::atomic<unsigned> relabel{1};  // tiles already loaded are to be gone through again ...
std::atomic<unsigned> settled{0};  // ... and were, in every Shroud world that runs, for this one
SRWLOCK tableLock = SRWLOCK_INIT, tileLock = SRWLOCK_INIT;
area_tiles::Maps* maps = nullptr;

constexpr int kAll = area_data::kGameKinds + area_data::kKinds;
static_assert(kAll < 256);

struct Found { // a resource the game has loaded, held until Release
    uint8_t* data;
    uint64_t unused, handle;
};
Found Lookup(void* registry, uint32_t handle) {
    Found f{};
    __try {
        R.resourceGet(&f, registry, handle);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        f = {};
    }
    return f;
}
void Release(void* registry, const Found& f) {
    __try {
        if (registry && f.data) R.resourceRelease(registry, uint32_t(f.handle));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

bool Reaches(const void* from, const void* to) {
    const intptr_t d = reinterpret_cast<intptr_t>(to) - reinterpret_cast<intptr_t>(from);
    return d > -0x7FFF0000 && d < 0x7FFF0000;
}

// The game's table, made longer. (tableLock is held) False: another table than the one this was made for.
bool Extend(Table* t) {
    if (kept->entries && t->count == kAll && reinterpret_cast<uint8_t*>(t) + t->at == reinterpret_cast<uint8_t*>(kept->entries)) return true;
    if (t->count != area_data::kGameKinds || !t->at) return false;
    const Entry* own = reinterpret_cast<const Entry*>(reinterpret_cast<uint8_t*>(t) + t->at);
    for (const auto& r : area_data::kRoot)
        if (own[r.kind - 1].id != r.id) return false;
    for (int i = 0; i < 16; ++i)
        if (own[i].id || own[i].decorative || own[i].level != i) return false;
    Entry* to = kept->entries && Reaches(t, kept->entries) ? kept->entries : static_cast<Entry*>(near_alloc::Get(t, sizeof(Entry) * kAll));
    if (!to) {
        Log("no room near the game's Shroud table; Shroud Roots clear their own patch only");
        return false;
    }
    memcpy(to, own, sizeof(Entry) * area_data::kGameKinds);
    for (int i = 0; i < area_data::kKinds; ++i) {
        const auto& k = area_data::kKind[i];
        Entry e = own[k.kind - 1];
        e.id = kept->wanted ? area_data::kAreaId[k.root] : 0;
        for (int a = 0; a < 3; ++a) e.low[a] = float(k.low[a]), e.high[a] = float(k.high[a]);
        to[area_data::kGameKinds + i] = e;
    }
    DWORD old = 0;
    if (!VirtualProtect(t, sizeof(Table), PAGE_READWRITE, &old)) return false;
    Table now;
    now.at = int32_t(reinterpret_cast<uint8_t*>(to) - reinterpret_cast<uint8_t*>(t));
    now.count = kAll;
    int64_t both;
    memcpy(&both, &now, 8);
    InterlockedExchange64(reinterpret_cast<volatile LONG64*>(t), both); // (both at once: another thread may read it)
    if (!(old & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE))) VirtualProtect(t, sizeof(Table), old, &old);
    kept->entries = to;
    Log("the Shroud's table has %d areas of %d Shroud Roots now", area_data::kKinds, area_data::kRoots);
    return true;
}
bool GuardedExtend(Table* t) {
    __try {
        return Extend(t);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Right before the game works a mapping's table into its Shroud (each frame, each side, and once when it is made).
// The order matters: the game draws an area again when the state of its kind changes, from the voxels as they are then. So
// first the table knows the new kinds, then the loaded tiles are relabeled (VoxelsHook), and only then the ids go in.
struct Side { void* map; unsigned version; uint32_t generation; };
Side sides[4]{};
void Before(void* map, bool fresh, bool on) {
    if (!ready || !map || (!on && !extended.load(std::memory_order_relaxed))) return;
    AcquireSRWLockExclusive(&tableLock);
    static bool wasOn = false;
    if (on && !wasOn && !kept->wanted) ++relabel; // (tiles loaded while it was off)
    wasOn = on;
    Side* side = nullptr;
    for (Side& s : sides)
        if (s.map == map) side = &s;
    if (!side) {
        for (int i = 3; i > 0; --i) sides[i] = sides[i - 1]; // (the oldest goes)
        side = &sides[0];
        *side = {map, 0, 0};
        fresh = true;
    }
    const bool ids = on && (kept->wanted || settled.load() == relabel.load());
    if (ids != kept->wanted) {
        kept->wanted = ids;
        ++kept->version;
        for (int i = 0; kept->entries && i < area_data::kKinds; ++i)
            kept->entries[area_data::kGameKinds + i].id = ids ? area_data::kAreaId[area_data::kKind[i].root] : 0;
        Log("Shroud Root Progress: %s", ids ? "on" : "off");
    }
    uint32_t generation = 0; // the resource as the game last used it: another one was loaded, so its table is the game's own
    SafeCopy(static_cast<uint8_t*>(map) + 0x14, &generation, 4);
    if (fresh || side->version != kept->version || side->generation != generation) {
        void* registry = nullptr;
        uint32_t handle = 0;
        SafeCopy(static_cast<uint8_t*>(map) + 8, &registry, 8);
        SafeCopy(static_cast<uint8_t*>(map) + 0x10, &handle, 4);
        const Found f = registry ? Lookup(registry, handle) : Found{};
        const bool ours = f.data && GuardedExtend(reinterpret_cast<Table*>(f.data));
        Release(registry, f);
        if (ours) {
            extended = true;
            // the game looks at its table again only when its change counter moved
            InterlockedIncrement(reinterpret_cast<volatile LONG*>(static_cast<uint8_t*>(map) + kCounter));
        }
        if (f.data) side->version = kept->version, side->generation = generation;
    }
    ReleaseSRWLockExclusive(&tableLock);
}

// ---- the voxels ----
struct Place { uint64_t hash; uint32_t size; uint8_t level; uint16_t x, z; bool ours; uint8_t root; }; // its first column; has Shroud of an area; all of one root's
std::vector<Place> places; // every tile with Shroud of an area, by its content's hash
struct At { uint64_t page, item; }; // a place in a store's list of tiles
struct World { void* world; uint32_t generation; void* store; unsigned walked, walking; At at; ULONGLONG seen; }; // walked: the last relabel gone through; walking: the one under way
World worlds[4]{};
struct Other { void* world; uint32_t generation; } others[8]{};
std::atomic<unsigned> relabeled{0};
#ifdef DESHROUDED_DEV
std::atomic<unsigned> devTiles{0}, devBad{0}, devWorst{0}, devPolls{0}, devFrame{0}; // (devFrame: polls on a world's own frame thread)
thread_local bool t_frame = false;
#endif

struct Content { uint32_t size, a, b, c; }; // KFC content id
uint64_t Hash(const Content& c) { return uint64_t(c.b) << 32 | c.a ^ uint64_t(c.c) * 0x9E3779B97F4A7C15ull; }

int GuardedPatch(uint8_t* data, size_t size, const Place& p) {
    __try {
        return area_tiles::Patch(data, size, *maps, p.level, p.x, p.z);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
void Tile(const uint8_t* item) { // a loaded tile: +0x10 its content id, +0x30 data, +0x38 size
    Content id;
    uint8_t* data = nullptr;
    uint64_t size = 0;
    if (!SafeCopy(item + 0x10, &id, 16) || !SafeCopy(item + 0x30, &data, 8) || !SafeCopy(item + 0x38, &size, 8) || !data || size != id.size) return;
    const uint64_t hash = Hash(id);
    AcquireSRWLockShared(&tileLock);
    const auto at = std::lower_bound(places.begin(), places.end(), hash, [](const Place& p, uint64_t h) { return p.hash < h; });
    const bool ours = at != places.end() && at->hash == hash && at->size == id.size;
    const Place place = ours ? *at : Place{};
    ReleaseSRWLockShared(&tileLock);
    if (!ours) return;
#ifdef DESHROUDED_DEV
    LARGE_INTEGER t0, t1, f;
    QueryPerformanceCounter(&t0);
#endif
    const int n = GuardedPatch(data, size_t(size), place);
    if (n > 0) relabeled += unsigned(n);
#ifdef DESHROUDED_DEV
    QueryPerformanceCounter(&t1), QueryPerformanceFrequency(&f);
    const unsigned us = unsigned((t1.QuadPart - t0.QuadPart) * 1000000 / f.QuadPart);
    if (us > devWorst) devWorst = us;
    ++(n < 0 ? devBad : devTiles);
#endif
}

// The places of the overworld's Shroud tiles, from its resource: 7 levels {cells x, z; tiles x, z; where, count} at +0x1040.
bool ReadPlaces(const uint8_t* r) {
    std::vector<Place> found;
    for (int level = 0; level < area_tiles::kLevels; ++level) {
        const uint8_t* l = r + 0x1040 + level * 24;
        uint32_t v[6];
        if (!SafeCopy(l, v, sizeof(v)) || !v[5]) continue;
        if (v[2] * v[3] != v[5] || v[5] > 10000 || (v[0] & 7) || int(v[0] / 8 * v[2]) < area_tiles::Side(level)) return false;
        const uint8_t* tiles = l + 16 + int32_t(v[4]);
        for (uint32_t i = 0; i < v[5]; ++i) {
            Content id;
            if (!SafeCopy(tiles + size_t(i) * 32, &id, 16)) return false;
            const int across = int(v[0] / 8), x = int(i % v[2]) * across, z = int(i / v[2]) * across;
            const uint8_t one = area_tiles::Owner(*maps, level, x, z);
            bool any = false, same = true;
            for (int b = 0; b < across; ++b)
                for (int a = 0; a < across; ++a) {
                    const uint8_t o = area_tiles::Owner(*maps, level, x + a, z + b);
                    any |= o != area_tiles::kNone, same &= o == one;
                }
            if (id.size) found.push_back({Hash(id), id.size, uint8_t(level), uint16_t(x), uint16_t(z), any, same ? one : area_tiles::kNone});
        }
    }
    std::sort(found.begin(), found.end(), [](const Place& a, const Place& b) { return a.hash < b.hash; });
    // one content in several places: only when all of them are wholly one root's (even Shroud; the rest is empty ground)
    std::vector<Place> once;
    for (size_t i = 0, end; i < found.size(); i = end) {
        bool any = false, one = true;
        for (end = i; end < found.size() && found[end].hash == found[i].hash; ++end)
            any |= found[end].ours, one &= found[end].root == found[i].root && found[end].root != area_tiles::kNone;
        if (any && (end == i + 1 || one)) once.push_back(found[i]);
    }
    AcquireSRWLockExclusive(&tileLock);
    places.swap(once);
    ReleaseSRWLockExclusive(&tileLock);
    Log("Shroud areas: %zu blocks of the overworld's Shroud belong to a root", places.size());
    return !places.empty();
}

// Tiles that were loaded before: the store's list of them, under its own lock (nothing is unloaded meanwhile; who reads a
// tile at this moment sees the old kinds or the new ones, and both mean the same until an area is cleared). A few ms a
// frame: at = where to go on. A tile that comes in meanwhile is relabeled as it loads, wherever it lands in the list.
bool WalkLocked(uint8_t* store, At& at) { // true: to the end
    uint8_t* pages = nullptr;
    uint64_t count = 0;
    if (!SafeCopy(store + 0x190, &pages, 8) || !SafeCopy(store + 0x198, &count, 8) || count > 4096) return true;
    LARGE_INTEGER start, now, second;
    QueryPerformanceFrequency(&second), QueryPerformanceCounter(&start);
    for (; at.page < count; ++at.page, at.item = 0) {
        uint8_t* items = nullptr;
        uint64_t n = 0;
        if (!SafeCopy(pages + at.page * 0x40 + 8, &items, 8) || !SafeCopy(pages + at.page * 0x40 + 0x10, &n, 8) || n > 1 << 20) return true;
        for (; at.item < n; ++at.item) {
            QueryPerformanceCounter(&now);
            if ((now.QuadPart - start.QuadPart) * 1000 > second.QuadPart * 3) return false;
            const uint8_t* record = items + at.item * 0x50;
            int32_t used = -1, state = 0;
            if (SafeCopy(record, &used, 4) && used >= 0 && SafeCopy(record + 8 + 0x40, &state, 4) && state == 2) Tile(record + 8);
        }
    }
    return true;
}
bool Walk(uint8_t* store, At& at) {
    CRITICAL_SECTION* section = reinterpret_cast<CRITICAL_SECTION*>(store + 0x200);
    EnterCriticalSection(section);
    const bool done = WalkLocked(store, at);
    LeaveCriticalSection(section);
    return done;
}

using WorldFn = void (*)(void* world);
WorldFn nextVoxels = nullptr;
void VoxelsHook(void* world) { // each voxel world, each frame
#ifdef DESHROUDED_DEV
    t_frame = true;
#endif
    nextVoxels(world);
    greeneye::Lease lease;
    if (!lease || !ready || !world || !want.load(std::memory_order_relaxed) || g_off.load(std::memory_order_relaxed)) return;
    static SRWLOCK lock = SRWLOCK_INIT;
    uint32_t generation = 0;
    if (!SafeCopy(static_cast<uint8_t*>(world) + 0x14, &generation, 4)) return;
    AcquireSRWLockExclusive(&lock);
    World* ours = nullptr;
    bool other = false;
    for (World& w : worlds)
        if (w.world == world && w.generation == generation) ours = &w;
    for (const Other& o : others) other |= o.world == world && o.generation == generation;
    if (!ours && !other && generation) {
        void *registry = nullptr, *store = nullptr;
        uint32_t handle = 0;
        SafeCopy(static_cast<uint8_t*>(world) + 0x168, &registry, 8);
        SafeCopy(static_cast<uint8_t*>(world) + 0x170, &handle, 4);
        SafeCopy(static_cast<uint8_t*>(world) + 0x160, &store, 8);
        const Found f = registry ? Lookup(registry, handle) : Found{};
        uint32_t head[4]{};
        const bool shroud = f.data && store && SafeCopy(f.data, head, sizeof(head)) && (head[0] & 0xFF) == 1 && // (keen::VoxelWorldResourceType)
                            head[1] == uint32_t(area_data::kSide * 8) && head[3] == uint32_t(area_data::kSide * 8) && ReadPlaces(f.data);
        Release(registry, f);
        if (shroud) {
            static int next = 0;
            for (World& w : worlds)
                if (w.world == world) ours = &w;
            if (!ours) ours = &worlds[next++ % 4];
            *ours = {world, generation, store, 0, 0, {}, 0};
        } else if (f.data) {
            static int next = 0;
            others[next++ % 8] = {world, generation};
        }
    }
    const unsigned now = relabel.load();
    if (ours && extended.load() && ours->walked != now) {
        if (ours->walking != now) ours->walking = now, ours->at = {};
        if (Walk(static_cast<uint8_t*>(ours->store), ours->at)) {
            ours->walked = now;
            Log("Shroud areas: the blocks already loaded have their roots (%u columns so far)", relabeled.load());
        }
    }
#ifdef DESHROUDED_DEV
    {
        static ULONGLONG nextLog = 0;
        static unsigned last = 0;
        const unsigned tiles = devTiles + devBad;
        if (GetTickCount64() >= nextLog && tiles != last) {
            nextLog = GetTickCount64() + 3000, last = tiles;
            Log("dev: areas: %u blocks gone through (%u not as expected), %u columns relabeled, slowest %u us; %u as they loaded, %u of them on a frame's thread", devTiles.load(), devBad.load(), relabeled.load(), devWorst.load(), devPolls.load(), devFrame.load());
        }
    }
#endif
    if (ours) {
        ours->seen = GetTickCount64();
        bool all = ours->walked == now;
        for (const World& w : worlds) all &= !w.world || ours->seen - w.seen > 2000 || w.walked == now; // (one that no longer runs doesn't count)
        if (all) settled = now;
    }
    ReleaseSRWLockExclusive(&lock);
}

struct Done { uint8_t status, pad[7]; uint8_t* item; }; // a finished read
using PollFn = bool (*)(Done* out, void* queue);
PollFn nextPoll[2]{};
template <int I> bool PollHook(Done* out, void* queue) {
    const bool any = nextPoll[I](out, queue);
    if (!any) return any;
    greeneye::Lease lease;
    if (lease && ready && want.load(std::memory_order_relaxed) && extended.load(std::memory_order_relaxed) && !g_off.load(std::memory_order_relaxed) &&
        !out->status && out->item)
    {
        Tile(out->item);
#ifdef DESHROUDED_DEV
        ++devPolls, devFrame += t_frame;
#endif
    }
    return any;
}

void Init(const GreeneyeHost* host) {
    kept = static_cast<Kept*>(host->keep("deshrouded.areas.1", sizeof(Kept)));
    if (!R.areas || !kept || !host->redirectCall ) return;
    maps = new (std::nothrow) area_tiles::Maps;
    if (!maps) return;
    area_tiles::Build(*maps);
    extended = kept->entries != nullptr; // (a generation before this one)
    nextVoxels = reinterpret_cast<WorldFn>(host->hook(R.voxelsUpdate, reinterpret_cast<void*>(&VoxelsHook), 16, nullptr, 0));
    nextPoll[0] = reinterpret_cast<PollFn>(host->redirectCall(R.tilePoll[0], reinterpret_cast<void*>(&PollHook<0>)));
    nextPoll[1] = reinterpret_cast<PollFn>(host->redirectCall(R.tilePoll[1], reinterpret_cast<void*>(&PollHook<1>)));
    ready = nextVoxels && nextPoll[0] && nextPoll[1];
    if (!ready) Log("could not reach the game's Shroud blocks; Shroud Roots clear their own patch only");
}

} // namespace areas
