#pragma once
// Memory within a 32-bit distance of a place. The system finds it (VirtualAlloc2, Windows 10 1803 and Wine); older ones
// are searched upwards, a region at a time. Never downwards from a place inside a region: VirtualQuery answers from the
// page asked for, so that goes page by page, and took 46 s in the game (2026-12-25).
#include <windows.h>
#include <cstdint>

namespace near_alloc {

constexpr uintptr_t kReach = 0x70000000;

inline void* Search(uintptr_t low, uintptr_t high, size_t size) {
    MEMORY_BASIC_INFORMATION info;
    for (uintptr_t p = low; p < high && VirtualQuery(reinterpret_cast<void*>(p), &info, sizeof(info));) {
        const uintptr_t base = reinterpret_cast<uintptr_t>(info.BaseAddress), end = base + info.RegionSize;
        const uintptr_t start = ((p > base ? p : base) + 0xFFFF) & ~uintptr_t(0xFFFF);
        if (info.State == MEM_FREE && start + size <= end && start + size <= high)
            if (void* got = VirtualAlloc(reinterpret_cast<void*>(start), size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)) return got;
        if (end <= p) break;
        p = end;
    }
    return nullptr;
}

inline void* Get(const void* place, size_t size) {
    const uintptr_t at = reinterpret_cast<uintptr_t>(place);
    const uintptr_t low = (at > kReach + 0x100000 ? at - kReach : 0x100000) & ~uintptr_t(0xFFFF), high = (at + kReach) & ~uintptr_t(0xFFFF);
    struct Limits { void *lowest, *highest; size_t alignment; } limits{reinterpret_cast<void*>(low), reinterpret_cast<void*>(high - 1), 0};
    struct Parameter { uint64_t type; void* pointer; } parameter{1 /* MemExtendedParameterAddressRequirements */, &limits};
    using Alloc2 = void*(WINAPI*)(HANDLE, void*, SIZE_T, ULONG, ULONG, void*, ULONG);
    const HMODULE base = GetModuleHandleW(L"kernelbase.dll");
    if (const auto alloc = base ? reinterpret_cast<Alloc2>(GetProcAddress(base, "VirtualAlloc2")) : nullptr)
        if (void* got = alloc(GetCurrentProcess(), nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE, &parameter, 1)) return got;
    return Search(low, high, size);
}

} // namespace near_alloc
