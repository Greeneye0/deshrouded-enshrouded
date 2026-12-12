#pragma once
// Deshrouded's own replay (a private copy of tools/patchsim/replay): run with PATCHSIM_REPLAY pointing at build\replay.exe.
#include "../../src/layout_table.h"
struct ReplayMod {
    const char* id;
    void (*resolve)(layout::Table&);
};
inline const ReplayMod kMods[] = {
    {"deshrouded", desh_layout::Resolve},
    {"deshrouded-server", desh_layout::ResolveServer},
};
