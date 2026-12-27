// Deshrouded: less Shroud. Greeneye Loader mod (API 2), client and dedicated server.
//
//   - Shroud fog: the Shroud's fog cloud thinned to a share of the game's own (fog.h). Client only, purely a look.
//   - Unlimited time in the Shroud: the Shroud timer never runs down (timer.h), optionally in deadly Shroud too. It works
//     where the world runs: alone or hosting (then for everyone in your world), and on a dedicated server that has the
//     mod (the server's deshrouded.ini decides there).
//   - No Shroud at all: one switch for everything: no fog, unlimited time (deadly too), no timer on the screen, fast
//     travel, and building in the Shroud. What the world decides needs the mod there too (server.h).
//   - F7 turns all of it on or off, Alt+F7 opens the menu (the game's own Settings widgets, as Radiance's).
//
// Everything in the game's code is found by signature at start (layout_table.cpp); nothing is a fixed address. A value
// it cannot find is missing, never a stale number: the features that need it switch off and the loader's log says which.
#include "layout_table.h"
#include "default_ini.h"
#include "greeneye.h"
#include "hidden_chat.h"
#include "input_binds.h"
#include "window_chain.h"
#include "strings.h"
#include "help.h"
#include "shared_state.h"
#include "kiln_controls.h"
#include "near_alloc.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr char kVersion[] = "1.1.0";

// ---- settings -------------------------------------------------------------------------------------------------
struct Settings {
    bool enabled = true;    // F7: everything below, or the game as it is
    float fog = 30.0f;      // the Shroud's fog cloud, percent of the game's own (100 = unchanged, 0 = none)
    float mapShroud = 50.0f; // the Shroud on the HD map and minimap while on, percent of the game's own (0 = none; 50 since 2026-12-19)
    bool unlimited = true;  // the Shroud timer never runs down
    bool deadly = false;    // ... in deadly Shroud too (needs unlimited)
    bool travel = true;     // fast travel works in the Shroud (and the map's "not possible" banner is gone)
    bool noShroud = false;  // everything at once, and building in the Shroud; the settings below it keep their values
    bool keepCleared = false; // the Shroud a destroyed Shroud Root cleared never comes back (cleared.h)
    bool wholeArea = false; // ... and with it goes all the Shroud nearer to that root than to another (areas.h)
    bool earlier = false; // ... also for roots the players destroyed before (cleared.h)
    bool mapOnly = false;   // only the map (The Worst Map Mod's HD Map) loses the Shroud; the world stays as in the game
};
// Shroud Fog: tenths under 2%, whole percents above (see menu.h's ShowValue for why)
float FogRound(float v) { return v < 1.95f ? floorf(v * 10.0f + 0.5f) / 10.0f : floorf(v + 0.5f); }

// Deshrouded acts in the world (fog, clouds, timer, fast travel): on, and not set to the map only.
inline bool InWorld(const Settings& s) { return s.enabled && !s.mapOnly; }

// The settings as used: with No Shroud at all on, the others are as it needs them (their own values stay in the ini).
inline Settings Effective(Settings s) {
    if (s.wholeArea) s.keepCleared = true; // (an area would come back as soon as its root is far away)
    if (s.noShroud) s.fog = 0.0f, s.mapShroud = 0.0f, s.unlimited = s.deadly = s.travel = true, s.mapOnly = false;
    return s;
}

bool g_noFun = false; // [Deshrouded] NoFun: jokes and surprises off
SRWLOCK g_settingsLock = SRWLOCK_INIT;
Settings g_settings;
std::wstring g_ini;
bool g_server = false;

void Log(const char* format, ...) {
    char line[512];
    int n = snprintf(line, sizeof(line), "Deshrouded: ");
    va_list args;
    va_start(args, format);
    vsnprintf(line + n, sizeof(line) - n, format, args);
    va_end(args);
    if (auto* host = greeneye::Host()) host->log(line);
}

using desh_layout::R;

bool SafeCopy(const void* from, void* to, size_t size) {
    __try {
        std::memcpy(to, from, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
template <class T> bool Peek(const void* base, size_t offset, T& out) {
    return SafeCopy(static_cast<const uint8_t*>(base) + offset, &out, sizeof(T));
}

bool ParseSwitch(const wchar_t* text, bool fallback) {
    while (*text == L' ' || *text == L'\t') ++text;
    if (!_wcsnicmp(text, L"true", 4) || !_wcsnicmp(text, L"on", 2) || !_wcsnicmp(text, L"yes", 3) || *text == L'1') return true;
    if (!_wcsnicmp(text, L"false", 5) || !_wcsnicmp(text, L"off", 3) || !_wcsnicmp(text, L"no", 2) || *text == L'0') return false;
    return fallback;
}
bool ReadSwitch(const wchar_t* key, bool fallback) {
    wchar_t text[32]{};
    GetPrivateProfileStringW(L"Deshrouded", key, L"", text, 32, g_ini.c_str());
    return ParseSwitch(text, fallback);
}
float ReadFloat(const wchar_t* key, float fallback, float low, float high) {
    wchar_t text[64]{};
    GetPrivateProfileStringW(L"Deshrouded", key, L"", text, 64, g_ini.c_str());
    wchar_t* end = nullptr;
    const double value = wcstod(text, &end);
    if (end == text || !std::isfinite(value)) return fallback;
    return static_cast<float>(value < low ? low : value > high ? high : value);
}

void ApplyTimer(const Settings& s);
void ReadSettings() {
    Settings s;
    s.enabled = ReadSwitch(L"Enabled", s.enabled);
    g_noFun = ReadSwitch(L"NoFun", false);
    s.fog = FogRound(ReadFloat(L"ShroudFog", s.fog, 0.0f, 100.0f)); // (tenths under 2%)
    s.unlimited = ReadSwitch(L"UnlimitedTime", s.unlimited);
    s.deadly = ReadSwitch(L"AlsoInDeadlyShroud", s.deadly);
    s.travel = ReadSwitch(L"FastTravelInShroud", s.travel);
    s.mapOnly = ReadSwitch(L"MapOnly", s.mapOnly);
    s.noShroud = ReadSwitch(L"NoShroud", s.noShroud);
    s.keepCleared = ReadSwitch(L"KeepClearedShroud", s.keepCleared);
    s.wholeArea = ReadSwitch(L"ShroudRootProgress", s.wholeArea);
    s.earlier = ReadSwitch(L"CountEarlierRoots", s.earlier);
    s.mapShroud = ReadFloat(L"MapShroud", s.mapShroud, 0.0f, 100.0f);
    AcquireSRWLockExclusive(&g_settingsLock);
    g_settings = s;
    ReleaseSRWLockExclusive(&g_settingsLock);
    if (g_server) ApplyTimer(s); // (the client applies it from its frame)
}

// A change made in game (the menu, the on/off key): used at once, written to the ini by the watcher thread.
std::atomic<bool> g_unsaved{false}, g_keysChanged{false};
std::atomic<ULONGLONG> g_unsavedAt{0};
void SaveSettings(const Settings& s) {
    AcquireSRWLockExclusive(&g_settingsLock);
    g_settings = s;
    ReleaseSRWLockExclusive(&g_settingsLock);
    g_unsavedAt = GetTickCount64();
    g_unsaved = true;
}
void WriteSettings() {
    AcquireSRWLockShared(&g_settingsLock);
    const Settings s = g_settings;
    ReleaseSRWLockShared(&g_settingsLock);
    wchar_t text[64];
    auto put = [&](const wchar_t* key) { WritePrivateProfileStringW(L"Deshrouded", key, text, g_ini.c_str()); };
    wcscpy_s(text, s.enabled ? L"true" : L"false"), put(L"Enabled");
    const float fog = FogRound(s.fog);
    if (fog != floorf(fog)) swprintf_s(text, L"%.1f", fog);
    else swprintf_s(text, L"%.0f", fog);
    put(L"ShroudFog");
    wcscpy_s(text, s.unlimited ? L"true" : L"false"), put(L"UnlimitedTime");
    wcscpy_s(text, s.deadly ? L"true" : L"false"), put(L"AlsoInDeadlyShroud");
    wcscpy_s(text, s.travel ? L"true" : L"false"), put(L"FastTravelInShroud");
    wcscpy_s(text, s.mapOnly ? L"true" : L"false"), put(L"MapOnly");
    swprintf_s(text, L"%.0f", s.mapShroud), put(L"MapShroud");
    wcscpy_s(text, s.noShroud ? L"true" : L"false"), put(L"NoShroud");
    wcscpy_s(text, s.keepCleared ? L"true" : L"false"), put(L"KeepClearedShroud");
    wcscpy_s(text, s.wholeArea ? L"true" : L"false"), put(L"ShroudRootProgress");
    wcscpy_s(text, s.earlier ? L"true" : L"false"), put(L"CountEarlierRoots");
}

// The ini is watched on a thread of its own (a slow disk must not stall a frame): a saved change shows within a second.
HANDLE g_watchStop = nullptr, g_watchThread = nullptr;
SRWLOCK g_watchLock = SRWLOCK_INIT;
std::atomic<bool> g_off{false}; // a hot reload is coming: the game as it is, no new thread
namespace cleared { void Save(); }
DWORD WINAPI Watch(void*) {
    FILETIME last{};
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (GetFileAttributesExW(g_ini.c_str(), GetFileExInfoStandard, &data)) last = data.ftLastWriteTime;
    while (WaitForSingleObject(g_watchStop, 250) == WAIT_TIMEOUT) {
        cleared::Save();
        if (g_unsaved.load()) {
            // once the player has left the value alone for a moment; our own write is not a change to read back
            if (GetTickCount64() - g_unsavedAt.load() < 600) continue;
            g_unsaved = false;
            WriteSettings();
            if (GetFileAttributesExW(g_ini.c_str(), GetFileExInfoStandard, &data)) last = data.ftLastWriteTime;
            continue;
        }
        if (GetFileAttributesExW(g_ini.c_str(), GetFileExInfoStandard, &data) && CompareFileTime(&data.ftLastWriteTime, &last)) {
            last = data.ftLastWriteTime;
            ReadSettings();
            g_keysChanged = true;
        }
    }
    return 0;
}
void StartWatch() {
    if (g_watchThread || g_ini.empty()) return;
    AcquireSRWLockExclusive(&g_watchLock);
    if (!g_watchThread && !g_off.load()) {
        g_watchStop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (g_watchStop) g_watchThread = CreateThread(nullptr, 0, Watch, nullptr, 0, nullptr);
    }
    ReleaseSRWLockExclusive(&g_watchLock);
}
void StopWatch() {
    AcquireSRWLockExclusive(&g_watchLock);
    if (g_watchThread) {
        SetEvent(g_watchStop);
        WaitForSingleObject(g_watchThread, 3000);
        CloseHandle(g_watchThread);
        CloseHandle(g_watchStop);
        g_watchThread = g_watchStop = nullptr;
    }
    ReleaseSRWLockExclusive(&g_watchLock);
}

#include "fog.h"
#include "song.h"
#include "timer.h"
#include "roots.h"

// ---- fast travel in the Shroud -----------------------------------------------------------------------------------
// The game's travel gate (one small function: the player system's check on whoever runs the world, and the map's
// banner and buttons) answers why travel is refused: bit 1 = in the Shroud (the player's fog level 2 or higher), 2 =
// falling, 4 = under water. With the setting on, bit 1 is cleared after the game's own answer; the rest stay.
std::atomic<bool> g_travelFree{false};
using GateFn = uint8_t* (*)(uint8_t* out, char fogLevel, uint64_t state);
GateFn g_nextGate = nullptr; // set once every call is redirected
// The gate is too short for a hook of its own (12 bytes, with a jump inside): each call of it is redirected instead.
// Every call reaches the same function, so one "next" serves them all (another mod's redirect of a call, Town Portals'
// in the player system, chains behind ours through the loader and still ends in the game's gate).
GateFn g_nextGates[12]{};
template <int I> uint8_t* GateAt(uint8_t* out, char fogLevel, uint64_t state) {
    uint8_t* result = g_nextGates[I](out, fogLevel, state);
    greeneye::Lease lease;
    if (lease && result && g_travelFree.load(std::memory_order_relaxed)) *result &= static_cast<uint8_t>(~1u);
    return result;
}
constexpr GateFn kGates[12] = {&GateAt<0>, &GateAt<1>, &GateAt<2>, &GateAt<3>, &GateAt<4>,  &GateAt<5>,
                               &GateAt<6>, &GateAt<7>, &GateAt<8>, &GateAt<9>, &GateAt<10>, &GateAt<11>};
void HookGate(const GreeneyeHost* host) {
    if (!R.travel || !host->redirectCall) return;
    int done = 0;
    for (int i = 0; i < R.gateCallCount; ++i) {
        g_nextGates[i] = reinterpret_cast<GateFn>(host->redirectCall(R.gateCalls[i], reinterpret_cast<void*>(kGates[i])));
        if (g_nextGates[i]) ++done;
    }
    g_nextGate = done == R.gateCallCount ? g_nextGates[0] : nullptr; // (all or the setting does nothing)
    if (!g_nextGate) Log("could not redirect the travel check; fast travel in the Shroud is off");
}

// ---- building in the Shroud ----------------------------------------------------------------------------------------
// The build cursor refuses a spot whose Shroud sample is not clear ("Cannot build in Shroud"). One call in the game and
// one in the server, used by nothing else (re/atlas/building-and-give.md), redirected: with the option on the sample is
// clear. No-build zones, the altar limit and enemies nearby are other checks and stay.
std::atomic<bool> g_buildFree{false};
std::atomic<bool> g_buildCleared{false}; // ... in Shroud a destroyed root cleared for good
#include "area_tiles.h"
#include "area_fog.h"
#include "areas.h"
#include "area_map.h"
#include "map_fog.h"
namespace map_draw { void Changed(const area_fog::Roots& now); }
#include "area_draw.h"
#include "map_draw.h"
#include "cleared.h"
#ifdef DESHROUDED_DEV
std::atomic<unsigned> g_devClear{0}, g_devLifted{0}, g_devRefused{0}, g_devTimerHidden{0}, g_devTimerFull{0}, g_devTimerRuns{0}; // (server.h logs them)
#endif
using FogClearFn = uint64_t (*)(const void* sample);
FogClearFn g_nextFogClear = nullptr;
uint64_t FogClearHook(const void* sample) {
    const uint64_t clear = g_nextFogClear(sample);
    greeneye::Lease lease;
    const bool lift = lease && !uint8_t(clear) &&
                      (g_buildFree.load(std::memory_order_relaxed) || (g_buildCleared.load(std::memory_order_relaxed) && cleared::ClearSpot(sample)));
#ifdef DESHROUDED_DEV
    ++(uint8_t(clear) ? g_devClear : lift ? g_devLifted : g_devRefused);
#endif
    return lift ? 1 : clear;
}
void HookBuild(const GreeneyeHost* host) {
    if (!R.build || !host->redirectCall) return;
    g_nextFogClear = reinterpret_cast<FogClearFn>(host->redirectCall(R.buildFogCall, reinterpret_cast<void*>(&FogClearHook)));
    if (!g_nextFogClear) Log("could not redirect the Shroud check of building; building in the Shroud is off");
}

#include "server.h"

void ApplyTimer(const Settings& saved) {
    const Settings s = Effective(saved);
    // (a dedicated server decides for itself; the game lifts it only where the world does too, or a spot shown as free
    // would be refused)
    g_buildFree.store(InWorld(s) && s.noShroud && g_nextFogClear && !g_off.load() && (g_server || server::Has(server::Build)),
                      std::memory_order_relaxed);
    const bool keep = InWorld(s) && s.keepCleared && cleared::ready && !g_off.load();
    cleared::want.store(keep, std::memory_order_relaxed);
    areas::want.store(keep && s.wholeArea && areas::ready, std::memory_order_relaxed);
    cleared::earlierWant.store(keep && s.wholeArea && areas::ready, std::memory_order_relaxed);
    cleared::CountEarlier(saved.earlier);
    g_buildCleared.store(keep && g_nextFogClear && (g_server || server::Has(server::Keep)), std::memory_order_relaxed);
    const bool on = InWorld(s) && s.unlimited && !g_off.load();
    timer::Set(on, on && s.deadly);
    g_travelFree.store(InWorld(s) && s.travel && !g_off.load() && g_nextGate, std::memory_order_relaxed);
}

// Once a frame from the in-game UI pass (menu.h), on the game's thread: the timer as set, the fog a few times a second.
// The state for other mods (shared_state.h): created at start on the client, zeroed and closed on a hot reload.
HANDLE g_sharedFile = nullptr;
DeshroudedShared* g_shared = nullptr;
uint8_t g_mapAskSeen = 0;
void OpenShared() {
    if (g_shared) return;
    wchar_t name[64];
    swprintf_s(name, L"Local\\GreeneyeDeshrouded-%lu", GetCurrentProcessId());
    g_sharedFile = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(DeshroudedShared), name);
    if (g_sharedFile) g_shared = static_cast<DeshroudedShared*>(MapViewOfFile(g_sharedFile, FILE_MAP_WRITE, 0, 0, sizeof(DeshroudedShared)));
    if (!g_shared && g_sharedFile) CloseHandle(g_sharedFile), g_sharedFile = nullptr;
    g_mapAskSeen = g_shared ? g_shared->mapAskCount : 0; // (the map may keep the block alive across a reload: no old request)
}
// The map mod's Settings row "Shroud on the Map" moves this mod's slider while it is on (shared_state.h mapAsk): taken
// into the settings and the ini like a change in the menu.
void TakeMapRequest() {
    if (!g_shared || g_shared->mapAskCount == g_mapAskSeen) return;
    g_mapAskSeen = g_shared->mapAskCount;
    const float want = float(g_shared->mapAsk > 100 ? 100 : g_shared->mapAsk);
    AcquireSRWLockShared(&g_settingsLock);
    Settings s = g_settings;
    ReleaseSRWLockShared(&g_settingsLock);
    if (s.mapShroud == want) return;
    s.mapShroud = want;
    SaveSettings(s);
    Log("the map's Settings set Shroud on the map to %.0f%%", want);
}
void PublishShared(const Settings& s) {
    if (!g_shared) return;
    const uint8_t on = s.enabled ? 1 : 0, fog = uint8_t(s.fog > 0.0f && s.fog < 1.0f ? 1 : s.fog + 0.5f), unlimited = InWorld(s) && s.unlimited, deadly = InWorld(s) && s.unlimited && s.deadly;
    const uint8_t mapShroud = uint8_t(s.mapShroud + 0.5f);
    if (g_shared->magic == 0x31485344 && g_shared->on == on && g_shared->fogPercent == fog && g_shared->unlimited == unlimited && g_shared->deadlyToo == deadly &&
        g_shared->mapShroud == mapShroud)
        return;
    g_shared->on = on, g_shared->fogPercent = fog, g_shared->unlimited = unlimited, g_shared->deadlyToo = deadly, g_shared->mapShroud = mapShroud;
    ++g_shared->sequence;
    g_shared->magic = 0x31485344;
}
void CloseShared() {
    if (g_shared) std::memset(g_shared, 0, sizeof(*g_shared)), UnmapViewOfFile(g_shared), g_shared = nullptr;
    if (g_sharedFile) CloseHandle(g_sharedFile), g_sharedFile = nullptr;
}

std::atomic<bool> g_showInfinity{false}; // the Shroud timer is kept full: its HUD label says "∞" (menu.h LabelHook)
std::atomic<bool> g_hideTimer{false};    // No Shroud at all, where the world keeps the timer full: not drawn

// Hud_SurvivalMeters draws the Shroud timer and the oxygen timer with one function, the Shroud's first; only that first
// call is redirected. Its parameters: +0x28 the time left (ns), +0x30 the full time (s), +0x48 the share of it taken away
// by an effect. While that time is really running down (a server without the mod), the timer is always shown as it is.
thread_local bool t_fullFogTimer = false; // inside that call, with the time full
using FogTimerFn = void (*)(void* parameters);
FogTimerFn g_nextFogTimer = nullptr;
bool FogTimeFull(const void* parameters) {
    int64_t left = 0;
    float full = 0, taken = 0;
    if (!Peek(parameters, 0x28, left) || !Peek(parameters, 0x30, full) || !Peek(parameters, 0x48, taken) || !(full > 0)) return false;
    if (!(taken >= 0 && taken <= 1)) taken = 0;
    return double(left) / 1e9 >= double(full) * (1.0 - double(taken)) - 1.5;
}
// The red tar in the Shroud takes some time off a few times a second and this mod fills it again a frame later, which made
// the label jump between "∞" and the time. What is shown changes only once the time has been the other way for a
// moment without a break: 0.2 s to show a running time (deadly Shroud takes 100 s a second), 0.5 s back to "∞".
bool SteadyFull(bool full) { // (UI thread)
    static bool shown = false;
    static ULONGLONG drawn = 0, since = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - drawn > 1000) shown = full; // (the timer just appeared)
    drawn = now;
    if (full == shown) since = now;
    else if (now - since >= (shown ? 200u : 500u)) shown = full, since = now;
    return shown;
}
void FogTimerHook(void* parameters) {
    int64_t* filled = nullptr;
    int64_t left = 0;
    {
        greeneye::Lease lease;
        const bool isFull = lease && !g_off.load(std::memory_order_relaxed) && FogTimeFull(parameters);
        const bool full = lease && !g_off.load(std::memory_order_relaxed) && SteadyFull(isFull);
        float all = 0, taken = 0;
        if (full && !isFull && Peek(parameters, 0x28, left) && Peek(parameters, 0x30, all) && Peek(parameters, 0x48, taken) && all > 0) {
            if (!(taken >= 0 && taken <= 1)) taken = 0;
            filled = reinterpret_cast<int64_t*>(static_cast<uint8_t*>(parameters) + 0x28); // (the bar stays full with it)
            *filled = static_cast<int64_t>(double(all) * (1.0 - double(taken)) * 1e9);
        }
#ifdef DESHROUDED_DEV
        ++(!full ? g_devTimerRuns : g_hideTimer.load() ? g_devTimerHidden : g_devTimerFull);
#endif
        if (full && g_hideTimer.load(std::memory_order_relaxed)) return;
        t_fullFogTimer = full;
    }
    g_nextFogTimer(parameters);
    if (filled) *filled = left;
    t_fullFogTimer = false;
}
// The text under the timer ("In Shroud", "In deadly Shroud", the warnings that it is near): gone with the timer.
using FogWarningFn = void (*)(void* state, void* animation);
FogWarningFn g_nextFogWarning = nullptr;
void FogWarningHook(void* state, void* animation) {
    {
        greeneye::Lease lease;
        if (lease && !g_off.load(std::memory_order_relaxed) && g_hideTimer.load(std::memory_order_relaxed)) return;
    }
    g_nextFogWarning(state, animation);
}
#include "quiet.h"
void* UiClientForTick();
void ModTick() {
    StartWatch();
    TakeMapRequest();
    AcquireSRWLockShared(&g_settingsLock);
    const Settings s = Effective(g_settings);
    ReleaseSRWLockShared(&g_settingsLock);
    server::Tick(UiClientForTick(), s);
    ApplyTimer(s);
    g_showInfinity.store(InWorld(s) && s.unlimited && R.timer && !server::Refuses(server::Time), std::memory_order_relaxed);
    g_hideTimer.store(InWorld(s) && s.noShroud && server::Has(server::Time | server::Deadly), std::memory_order_relaxed);
    quiet::Set(g_hideTimer.load(std::memory_order_relaxed) && !g_off.load());
#ifdef DESHROUDED_DEV
    quiet::DevTick();
#endif
    PublishShared(s);
    roots::want.store(InWorld(s) && s.fog <= 50.0f && !g_off.load(), std::memory_order_relaxed); // (the cloud goes at half fog or less)
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 200;
    fog::Tick(UiClientForTick() != nullptr, InWorld(s) ? s.fog / 100.0f : 1.0f);
}

#include "menu.h"
#ifdef DESHROUDED_DEV
#include "fxdump.h"
#endif
void* UiClientForTick() { return menu::UiClient(); }

bool Prepare() {
    g_off.store(true);
    menu::Shutdown();
    if (g_unsaved.exchange(false)) WriteSettings();
    StopWatch();
    fog::stopScan.store(true);
    fog::Restore();
    timer::Set(false, false);
    roots::want.store(false);
    roots::Restore();
    g_travelFree.store(false); // (the game's own answer while the next generation loads)
    g_buildFree.store(false);
    g_buildCleared.store(false);
    cleared::Save();
    g_hideTimer.store(false);
    quiet::Set(false);
    CloseShared();
    area_map::Close();
    return true;
}
bool Ready() { return fog::scanState.load() != 1; } // (a scan thread of this generation still running)
void Resume() {
    g_off.store(false);
    fog::stopScan.store(false);
    if (g_server) StartWatch(); // (the client's starts from its frame)
    // the reload was called off: this generation goes on, the timer as set again at once
    AcquireSRWLockShared(&g_settingsLock);
    const Settings s = g_settings;
    ReleaseSRWLockShared(&g_settingsLock);
    ApplyTimer(s);
}

} // namespace

GREENEYE_MOD_START {
    if (!greeneye::HostHasHooks(host) || !host->find || !host->read || !host->keep) return false;
    greeneye::UseHost(host);
    g_server = host->side != kGreeneyeClient;
    if (!greeneye::ClaimProcess(L"Deshrouded", host)) return false;

    {
        layout::Table table(layout::GameSource(host, [](const char* line) { Log("%s", line); }), "Deshrouded");
        if (g_server) desh_layout::ResolveServer(table);
        else desh_layout::Resolve(table);
        table.Report();
    }
    timer::Init(R.timer ? R.drainNormal : nullptr, R.timerDeadly ? R.drainDeadly : nullptr);

    if (host->modDir) {
        kiln_controls::Storage(host->modDir,"deshrouded");
        kiln_controls::Import(L"deshrouded.ini");
        g_ini = kiln_controls::saves + L"deshrouded.ini";
        if (default_ini::WriteIfMissing(g_ini)) Log("deshrouded.ini was missing; wrote the defaults");
        ReadSettings();
    }
    HookGate(host);
    HookBuild(host);
    cleared::Init(host);
    area_map::Open();
    if (cleared::ready) areas::Init(host), area_map::OpenRoots(), area_draw::Init(host), map_draw::Init(host);
    server::Init(host);

    if (g_server) {
        if (!R.timer && !g_nextGate && !g_nextFogClear && !cleared::ready) {
            Log("none of the Shroud timer's code, the travel check and the building check was found in this server version; Deshrouded does nothing here until it is updated");
            return false;
        }
        StartWatch(); // (the server has no frame of ours: the watcher applies the ini)
        AcquireSRWLockShared(&g_settingsLock);
        const Settings s = Effective(g_settings);
        ReleaseSRWLockShared(&g_settingsLock);
        ApplyTimer(s);
        Log("%s started on the server: unlimited time in the Shroud %s%s, fast travel in the Shroud %s, building in the Shroud %s", kVersion,
            InWorld(s) && s.unlimited ? "on" : "off", InWorld(s) && s.unlimited && s.deadly ? ", deadly Shroud too" : "",
            InWorld(s) && s.travel && g_nextGate ? "on" : "off", g_buildFree.load() ? "on" : "off");
        return true;
    }

#ifdef DESHROUDED_DEV
    fxdump::Init(host);
#endif
    roots::Init(host);
    OpenShared();
    if (R.hideTimer) {
        g_nextFogTimer = reinterpret_cast<FogTimerFn>(host->redirectCall(R.fogTimerCall, reinterpret_cast<void*>(&FogTimerHook)));
        if (!g_nextFogTimer) Log("could not redirect the Shroud timer's drawing; it stays on the screen");
    }
    if (R.hideWarning) {
        g_nextFogWarning = reinterpret_cast<FogWarningFn>(host->redirectCall(R.fogWarningCall, reinterpret_cast<void*>(&FogWarningHook)));
        if (!g_nextFogWarning) Log("could not redirect the Shroud text under the compass; it stays");
    }
    quiet::Init(host);
    fog::kept = static_cast<fog::Kept*>(host->keep("deshrouded.fog.2", sizeof(fog::Kept)));
    if (!menu::Init(host)) {
        Log("without the in-game UI pass there are no hotkeys and nothing to apply the settings from; Deshrouded is off until it is updated");
        timer::Set(false, false);
        return false;
    }
    {
        // the timer as set at once, not at the first UI frame (after a hot reload that can be many seconds, and deadly
        // Shroud kills in a few)
        AcquireSRWLockShared(&g_settingsLock);
        const Settings s = g_settings;
        ReleaseSRWLockShared(&g_settingsLock);
        ApplyTimer(s);
    }
    Log("%s started (timer %s, deadly %s, travel check %s, building check %s)", kVersion, R.timer ? "found" : "missing", R.timerDeadly ? "found" : "missing",
        g_nextGate ? "hooked" : "missing", g_nextFogClear ? "hooked" : "missing");
    return true;
}
GREENEYE_MOD_HOT {
    static const GreeneyeHot api{sizeof(GreeneyeHot), Prepare, Ready, Resume};
    return &api;
}
