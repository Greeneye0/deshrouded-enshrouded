// Where Shroud Roots cleared their whole area, for the map. Included inside main.cpp's namespace, before area_draw.h, which
// calls Publish when the cleared areas change.
//
// A named shared memory block, read only by others (The Worst Map Mod and the HD Map leave their Shroud out there):
//     name    Local\GreeneyeDeshroudedAreas-<process id, decimal>
//     layout  Block below; magic "DSA1"
// A bit per square of 16 m, x from the west, z from the south (row z * side + x, lowest bit first): 1 = no Shroud there.
// sequence goes up by two with every change and is odd while the bits are written.
//
// A second block tells which Shroud belongs to which root, for the map's "Shroud Root Progress" (green where the root is
// destroyed, red where it still stands; the user, 2026-12-26):
//     name    Local\GreeneyeDeshroudedRootAreas-<process id, decimal>
//     layout  RootBlock below; magic "DSR2"; sequence as above
namespace area_map {

constexpr uint32_t kMagic = 0x31415344;
struct Block {
    uint32_t magic, sequence, side, metres;
    uint8_t bits[area_fog::kSide * area_fog::kSide / 8];
};
struct RootBlock {
    uint32_t magic, sequence;
    uint32_t on;              // Shroud Root Progress is in effect in this player's world
    uint32_t roots, side, metres;
    uint64_t down[2];         // a bit per root: destroyed
    uint64_t cleared[2];      // a bit per area: its Shroud is gone (all of its roots are destroyed)
    uint8_t area[128];        // root -> the area it belongs to: its own number, another root's for a shared one, 255 none
    float place[128][2];      // where it stands: x, z in metres
    uint8_t owner[area_data::kSide * area_data::kSide]; // [z * side + x]: the area whose Shroud the map shows there, 255 none
};
constexpr uint32_t kRootMagic = 0x32525344;
HANDLE file = nullptr, rootFile = nullptr;
Block* block = nullptr;
RootBlock* rootBlock = nullptr;
SRWLOCK lock = SRWLOCK_INIT;

template <class Change> void Write(RootBlock* b, Change change) { // (the lock is held)
    volatile LONG* sequence = reinterpret_cast<volatile LONG*>(&b->sequence);
    InterlockedExchange(sequence, *sequence | 1);
    change(*b);
    InterlockedIncrement(sequence);
}
void OpenRoots() { // (once the areas are known)
    static_assert(area_data::kRoots <= 128);
    if (rootBlock || !areas::maps) return;
    wchar_t name[64];
    swprintf_s(name, L"Local\\GreeneyeDeshroudedRootAreas-%lu", GetCurrentProcessId());
    rootFile = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(RootBlock), name);
    if (rootFile) rootBlock = static_cast<RootBlock*>(MapViewOfFile(rootFile, FILE_MAP_WRITE, 0, 0, sizeof(RootBlock)));
    if (!rootBlock) {
        if (rootFile) CloseHandle(rootFile), rootFile = nullptr;
        return;
    }
    Write(rootBlock, [](RootBlock& b) {
        b.on = 0, b.roots = area_data::kRoots, b.side = area_data::kSide, b.metres = 8;
        b.down[0] = b.down[1] = b.cleared[0] = b.cleared[1] = 0;
        memset(b.area, 255, sizeof(b.area)), memcpy(b.area, area_data::kArea, sizeof(area_data::kArea));
        for (int i = 0; i < area_data::kRoots; ++i) b.place[i][0] = area_data::kPlace[i][0], b.place[i][1] = area_data::kPlace[i][2];
        size_t at = 0; // (only the Shroud the World Map shows: a root's columns reach much farther, deep below the ground)
        bool shown = false;
        for (uint16_t run : area_data::kSurface) {
            for (; run && at < sizeof(b.owner); --run, ++at) b.owner[at] = shown ? areas::maps->owner[at] : 255;
            shown = !shown;
        }
        b.magic = kRootMagic;
    });
}
void ProgressOn(bool on) { // each time the game updates this player's Shroud
    if (!rootBlock || rootBlock->on == uint32_t(on)) return;
    AcquireSRWLockExclusive(&lock);
    if (rootBlock) Write(rootBlock, [&](RootBlock& b) { b.on = on; });
    ReleaseSRWLockExclusive(&lock);
}
void Down(const uint64_t (&down)[2]) { // (the same: which roots are destroyed)
    if (!rootBlock || (rootBlock->down[0] == down[0] && rootBlock->down[1] == down[1])) return;
    AcquireSRWLockExclusive(&lock);
    if (rootBlock) Write(rootBlock, [&](RootBlock& b) { b.down[0] = down[0], b.down[1] = down[1]; });
    ReleaseSRWLockExclusive(&lock);
}
void Open() {
    if (block) return;
    wchar_t name[64];
    swprintf_s(name, L"Local\\GreeneyeDeshroudedAreas-%lu", GetCurrentProcessId());
    file = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Block), name);
    if (file) block = static_cast<Block*>(MapViewOfFile(file, FILE_MAP_WRITE, 0, 0, sizeof(Block)));
    if (!block && file) CloseHandle(file), file = nullptr;
}
void Publish(const area_fog::Owners& owners, const area_fog::Roots& gone) {
    AcquireSRWLockExclusive(&lock);
    if (block) {
        volatile LONG* sequence = reinterpret_cast<volatile LONG*>(&block->sequence);
        InterlockedExchange(sequence, *sequence | 1); // (the block may outlive a reload: the count goes on)
        block->side = area_fog::kSide, block->metres = 16;
        memset(block->bits, 0, sizeof(block->bits));
        if (gone)
            for (int i = 0; i < area_fog::kSide * area_fog::kSide; ++i)
                if (gone.Has(owners.at[i])) block->bits[i >> 3] |= uint8_t(1 << (i & 7));
        block->magic = kMagic;
        InterlockedIncrement(sequence);
    }
    if (rootBlock) Write(rootBlock, [&](RootBlock& b) { b.cleared[0] = gone.bits[0], b.cleared[1] = gone.bits[1]; });
    ReleaseSRWLockExclusive(&lock);
}
void Close() { // (a map that still has it open sees no cleared areas)
    AcquireSRWLockExclusive(&lock);
    if (block) {
        volatile LONG* sequence = reinterpret_cast<volatile LONG*>(&block->sequence);
        InterlockedExchange(sequence, *sequence | 1);
        memset(block->bits, 0, sizeof(block->bits));
        InterlockedIncrement(sequence);
        UnmapViewOfFile(block), block = nullptr;
    }
    if (rootBlock) {
        Write(rootBlock, [](RootBlock& b) { b.on = 0, b.down[0] = b.down[1] = b.cleared[0] = b.cleared[1] = 0; });
        UnmapViewOfFile(rootBlock), rootBlock = nullptr;
    }
    if (rootFile) CloseHandle(rootFile), rootFile = nullptr;
    if (file) CloseHandle(file), file = nullptr;
    ReleaseSRWLockExclusive(&lock);
}

} // namespace area_map
