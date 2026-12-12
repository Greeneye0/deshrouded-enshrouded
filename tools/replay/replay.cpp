// Offline replay (patch simulator tier 1/2): map a stored game exe as the loader would see it, run every mod's layout
// table against it and print one JSON line per mod. tools/patchsim/run.py compares the lines with truth/<mod>.json.
//
//   replay.exe <game exe> [mod ...]
#include "mods.h" // the mods' layout tables (each includes its copy of layout.h): { "id", Resolve }
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>


namespace {

uint8_t* g_base = nullptr;

uint8_t* Find(const char* pattern) { return layout::ScanUnique(g_base, pattern); }
void Read(const void* p, void* out, size_t n) { memcpy(out, p, n); }
void Log(const char* line) { fprintf(stderr, "  %s\n", line); }

// The exe file laid out at its section addresses, with base relocations applied for where it landed.
uint8_t* Map(const char* path, size_t& size)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return nullptr;
    std::vector<char> file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(file.data());
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(file.data() + dos->e_lfanew);
    size = nt->OptionalHeader.SizeOfImage;
    auto* base = static_cast<uint8_t*>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!base) return nullptr;
    memcpy(base, file.data(), nt->OptionalHeader.SizeOfHeaders);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++sec)
        if (sec->SizeOfRawData)
            memcpy(base + sec->VirtualAddress, file.data() + sec->PointerToRawData,
                   (std::min)(sec->SizeOfRawData, (std::max)(sec->Misc.VirtualSize, sec->SizeOfRawData)));
    const int64_t delta = int64_t(base) - int64_t(nt->OptionalHeader.ImageBase);
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    for (uint32_t off = 0; dir.Size && off < dir.Size;) {
        auto* block = reinterpret_cast<IMAGE_BASE_RELOCATION*>(base + dir.VirtualAddress + off);
        if (!block->SizeOfBlock) break;
        auto* entries = reinterpret_cast<uint16_t*>(block + 1);
        const size_t n = (block->SizeOfBlock - sizeof(*block)) / 2;
        for (size_t i = 0; i < n; ++i)
            if ((entries[i] >> 12) == IMAGE_REL_BASED_DIR64)
                *reinterpret_cast<int64_t*>(base + block->VirtualAddress + (entries[i] & 0xfff)) += delta;
        off += block->SizeOfBlock;
    }
    return base;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: replay <game exe> [mod ...]\n");
        return 2;
    }
    size_t size = 0;
    g_base = Map(argv[1], size);
    if (!g_base) {
        fprintf(stderr, "can't map %s\n", argv[1]);
        return 1;
    }
    layout::Source src;
    src.base = g_base;
    src.size = size;
    src.find = Find;
    src.read = Read;
    src.log = Log;
    for (const auto& m : kMods) {
        bool want = argc == 2;
        for (int i = 2; i < argc; ++i) want |= strcmp(argv[i], m.id) == 0;
        if (!want) continue;
        fprintf(stderr, "%s:\n", m.id);
        layout::Table t(src, m.id);
        m.resolve(t);
        t.Report();
        printf("%s\n", t.Json().c_str());
    }
    return 0;
}
