// Offline check of timer.h's code swap: on executable memory, both ways, already-patched and foreign bytes, line offsets.
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstdarg>
static int logs = 0;
void Log(const char* f, ...) { ++logs; va_list a; va_start(a, f); vprintf(f, a); va_end(a); printf("\n"); }
bool SafeCopy(const void* from, void* to, size_t n) { __try { memcpy(to, from, n); return true; } __except (1) { return false; } }
#include "../../src/timer.h"
int main() {
    int fails = 0;
    uint8_t* page = (uint8_t*)VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READ);
    DWORD old;
    for (int off = 0; off < 16; ++off) {
        VirtualProtect(page, 4096, PAGE_READWRITE, &old);
        memset(page, 0xCC, 64);
        memcpy(page + 16 + off, timer::kGame, timer::kLen);
        memcpy(page + 65, timer::kGame, timer::kLen);
        VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &old);
        timer::Init(page + 16 + off, page + 65);
        timer::Set(true, false);
        bool crosses = off > 4;
        bool a = crosses ? !memcmp(page + 16 + off, timer::kGame, timer::kLen) && timer::sites[0] == nullptr : !memcmp(page + 16 + off, timer::kFill, timer::kLen);
        bool b = !memcmp(page + 65, timer::kGame, timer::kLen);
        timer::Set(false, false);
        bool c = crosses || !memcmp(page + 16 + off, timer::kGame, timer::kLen);
        // neighbors untouched
        bool d = page[15 + off] == 0xCC && page[28 + off] == 0xCC;
        if (!(a && b && c && d)) { printf("FAIL off %d: %d %d %d %d\n", off, a, b, c, d); ++fails; }
    }
    // already patched (a hot reload): Init sees it on, Set(false) restores
    VirtualProtect(page, 4096, PAGE_READWRITE, &old);
    memcpy(page + 16, timer::kFill, timer::kLen);
    memcpy(page + 65, timer::kFill, timer::kLen);
    VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &old);
    timer::Init(page + 16, page + 65);
    if (!timer::on[0] || !timer::on[1]) { printf("FAIL Init missed the patched state\n"); ++fails; }
    timer::Set(false, false);
    if (memcmp(page + 16, timer::kGame, timer::kLen) || memcmp(page + 65, timer::kGame, timer::kLen)) { printf("FAIL restore\n"); ++fails; }
    // foreign bytes: left alone
    VirtualProtect(page, 4096, PAGE_READWRITE, &old);
    page[17] = 0xE9;
    VirtualProtect(page, 4096, PAGE_EXECUTE_READ, &old);
    timer::Init(page + 16, page + 65);
    timer::Set(true, true);
    if (page[17] != 0xE9 || memcmp(page + 65, timer::kFill, timer::kLen)) { printf("FAIL foreign\n"); ++fails; }
    // protection restored
    MEMORY_BASIC_INFORMATION m; VirtualQuery(page, &m, sizeof m);
    if (m.Protect != PAGE_EXECUTE_READ) { printf("FAIL protection %lx\n", m.Protect); ++fails; }
    printf("%s (%d fails)\n", fails ? "FAILED" : "ALL PASS", fails);
    return fails;
}
