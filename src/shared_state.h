#pragma once
// Deshrouded's state for other mods in the same game process (the map mod's HD world map leaves its Shroud off while
// Deshrouded is on). A named shared memory block, read only by others:
//     name    Local\GreeneyeDeshrouded-<process id, decimal>
//     layout  DeshroudedShared below (little endian, 16 bytes); magic "DSH1"
// "on" is 1 while Deshrouded is on (F7 / the menu's first row), 0 while off or while the mod is not running (the block
// is zeroed before it closes). Readers open it now and then (OpenFileMappingW + MapViewOfFile, FILE_MAP_READ) and treat
// no block as "off".
#include <cstdint>

struct DeshroudedShared {
    uint32_t magic;     // 'DSH1' (0x31485344)
    uint8_t on;         // Deshrouded is on
    uint8_t fogPercent; // the Shroud fog slider, 0..100 (100 = the game's own)
    uint8_t unlimited;  // the Shroud timer is kept full
    uint8_t deadlyToo;  // ... in deadly Shroud too
    uint32_t sequence;  // goes up with every change
    uint32_t reserved;
};
static_assert(sizeof(DeshroudedShared) == 16);
