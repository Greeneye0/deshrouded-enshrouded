// Deshrouded's game layout (see layout_table.h). No game state is touched here: only the exe's code and data are read.
#include "layout_table.h"
#include <vector>
#include <cstring>

namespace desh_layout {

Layout R{};

namespace {

// ---- the Shroud timer ----
// The game's fog_resistance_update system (re/atlas/decomp/fogres) counts a player's time in the Shroud down, per frame:
// in normal Shroud by the frame's seconds, in deadly Shroud by 100 times that; at 0 it hurts (normal) or kills (deadly).
// Both drains start the same way: xorps xmm6, xmm6 / cvtsi2sd xmm0, [rax] / mulsd xmm0, xmm7 (the frame time) /
// cvtpd2ps xmm1, xmm0 / (deadly: mulss xmm1, xmm9) / maxss xmm6, xmm1, and the time goes down by xmm6. timer.h rewrites
// the first 12 bytes so xmm6 ends at -100 (the time goes UP, capped at its maximum by the game's attribute update). The
// site is the start of those 12 bytes, found in either form (a hot reload or a crash leaves it rewritten). Unique in every
// client build from 2026-10-20 to 2026-12-09 and in both server builds (tools/findsig.py); at offset 1 of a 16-byte line
// in all of them.
#define DESH_TAIL_NORMAL " 66 0F 5A C8 ?? ?? ?? ?? 48 85 C9 74"
#define DESH_TAIL_DEADLY " 66 0F 5A C8 F3 41 0F 59 C9 ?? ?? ?? ?? 48 85 C9 74"
#define DESH_GAME "0F 57 F6 F2 48 0F 2A 00 F2 0F 59 C7"
#define DESH_FILL "0F 57 F6 F3 41 0F 5C F1 F3 0F 5A C6"
constexpr uint8_t kGame12[12] = {0x0F, 0x57, 0xF6, 0xF2, 0x48, 0x0F, 0x2A, 0x00, 0xF2, 0x0F, 0x59, 0xC7};
constexpr uint8_t kFill12[12] = {0x0F, 0x57, 0xF6, 0xF3, 0x41, 0x0F, 0x5C, 0xF1, 0xF3, 0x0F, 0x5A, 0xC6};
// the system goes on to the Shroud-time attribute (its hash 0x6951df16) a little after each drain
constexpr char kAttribute[] = "BA 16 DF 51 69";

uint8_t* DrainSite(layout::Table& t, const char* name, const char* feature, std::initializer_list<const char*> patterns)
{
    uint8_t* site = t.FunctionAny(name, feature, patterns, 0);
    bool ok = false;
    if (site) {
        uint8_t now[12]{};
        t.Src().read(site, now, 12);
        ok = (!memcmp(now, kGame12, 12) || !memcmp(now, kFill12, 12)) && t.CountIn(site, 0x180, kAttribute) >= 1 &&
             (reinterpret_cast<uintptr_t>(site) & 15) <= 4;
    }
    t.Check(name, !site || ok, "the code there is not the drain, it crosses a 16-byte line, or the Shroud-time attribute is not next to it");
    return ok ? site : nullptr;
}

// ---- the UI ----
constexpr char kPlay[] = "4C 8B DC 55 49 8D AB E8 FD FF FF 48 81 EC 10 03 00 00"; // doPlayStateUi
constexpr char kSlider[] = "40 55 53 56 57 41 55 41 56 48 8D AC 24 ?? FA FF FF 48 81 EC ?? 06 00 00";
// doSettingOptionWidget<bool>: its prologue is shared by every copy, so it is found through a Settings screen's call
// of it (the flag stores after the call tell that one from the others), as Auto Loot finds it.
constexpr char kOptionCall[] = "48 8D 8D ?? ?? 00 00 E8 ?? ?? ?? ?? 0F B6 8D ?? ?? 00 00 44 0A ?? 8B C1 80 E1 01 D1 E8 24 01 41 88 4E 15";
constexpr char kImage[] =
    "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 60 41 0F 10 10 33 C0 C7 44 24 30 97 69 E8 F9 48 89 44 24 34 48 8B D9 49 8B 48 08 "
    "48 8B FA 89 44 24 3C 66 48 0F 7E D0 48 0B C8 0F 10 44 24 30 0F 11 54 24 40 0F 11 44 24 50 75 ?? 48 83 C3 10 EB ?? 48 8B 43 "
    "10 48 8D 54 24 40 48 83 C3 10 45 33 C0";
constexpr char kButtonOld[] = "48 8B C4 48 89 58 18 55 56 57 48 8D A8 08 FD FF FF 48 81 EC E0 03 00 00";
constexpr char kButtonNew[] = "48 8B C4 55 53 48 8D A8 ?? ?? FF FF 48 81 EC ?? ?? 00 00 48 89 70 18 48 8B D9 48 89 78 20 48 8B F2";

// The UI root: every "mov rax, [rip+disp]; mov rcx, [rax+0xd0]" in the game loads the same pointer (two at least).
void** FindRoot(const std::vector<uint8_t>& code, uint8_t* text)
{
    static const uint8_t kTail[] = {0x48, 0x8B, 0x88, 0xD0, 0x00, 0x00, 0x00};
    uint8_t* found = nullptr;
    int matches = 0;
    for (size_t i = 0; i + 14 <= code.size(); ++i) {
        if (code[i] != 0x48 || code[i + 1] != 0x8B || code[i + 2] != 0x05 || memcmp(&code[i + 7], kTail, sizeof(kTail)) != 0) continue;
        int32_t disp;
        memcpy(&disp, &code[i + 3], 4);
        uint8_t* target = text + i + 7 + disp;
        if (found && target != found) return nullptr;
        found = target;
        ++matches;
    }
    return matches >= 2 ? reinterpret_cast<void**>(found) : nullptr;
}

// The slider's "print the text at +0x58" value format (2 up to 11-04, 1 since 12-01): from doSettingSlider's switch
// on +0x4c, the case that loads the text (movups xmm0, [r14+0x58]) right after the switch's jmp rcx; its number is its
// table index plus the bias the switch takes off first (add eax, -2 / dec eax). 0 when not found.
uint32_t ReadTextFormat(const layout::Table& t, uint8_t* fn)
{
    const auto& s = t.Src();
    if (!fn) return 0;
    std::vector<uint8_t> code(0x2400);
    s.read(fn, code.data(), code.size());
    static const uint8_t site[] = {0xFF, 0xE1, 0x41, 0x0F, 0x10, 0x46, 0x58}; // jmp rcx; movups xmm0, [r14+0x58]
    size_t siteAt = 0;
    int found = 0;
    for (size_t i = 48; i + sizeof(site) <= code.size(); ++i)
        if (!memcmp(&code[i], site, sizeof(site))) siteAt = i, ++found;
    if (found != 1) return 0;
    int bias = -1;
    int32_t table = 0;
    for (size_t i = siteAt - 48; i < siteAt; ++i) {
        if (code[i] == 0x83 && code[i + 1] == 0xC0) bias = -static_cast<int8_t>(code[i + 2]); // add eax, -n
        if (code[i] == 0xFF && code[i + 1] == 0xC8) bias = 1;                                  // dec eax
        if (code[i] == 0x8B && code[i + 1] == 0x8C && code[i + 2] == 0x82) memcpy(&table, &code[i + 3], 4);
    }
    if (bias < 0 || bias > 4 || table <= 0 || uint64_t(table) + 32 > s.size) return 0;
    const uint8_t* target = fn + siteAt + 2; // the movups
    for (int k = 0; k < 8; ++k) {
        int32_t entry = 0;
        s.read(s.base + table + 4 * k, &entry, 4);
        if (s.base + entry == target) return static_cast<uint32_t>(k + bias);
    }
    return 0;
}

// fn still holds every pattern in its first span bytes (a widget's settings struct is not reflected: a build that
// changes one changes these instructions too, and the panel is then drawn without that widget).
bool Uses(const layout::Table& t, uint8_t* fn, std::initializer_list<const char*> patterns, const char*& missing, size_t span = 0x2000)
{
    for (const char* p : patterns)
        if (!fn || t.CountIn(fn, span, p) < 1) return missing = p, false;
    return true;
}


// ---- the effect system (the same signatures as Radiance, Auto Loot and Town Portals) ----
constexpr char kFxCreate[] = "48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 20 48 8B 6A 08 48 8B FA 48 8B 52 28 49 8B "
                             "F1 4D 8B D8 4C 8B F1";
constexpr char kFxDestroy[] = "85 D2 0F 84 ?? ?? ?? ?? 48 8B C4 56 57 48 81 EC E8 00 00 00 48 8B 71 08 48 8B F9 0F B7 CA 48 3B 4F 58 "
                              "0F 83 ?? ?? ?? ?? 48 89 58 08";
constexpr char kFxLookup[] = "40 57 48 83 EC 20 4C 8B 5A 08 48 8B FA 4C 8B 12 49 8B C3 49 0B C2 4C 8B C9 0F 84 ?? ?? ?? ?? 83 B9 ?? ?? "
                             "00 00 00 48 89 5C 24 30 48 8B 99 ?? ?? 00 00";
constexpr char kStage[] = "49 8B CC E8 ?? ?? ?? ?? 49 83 BC 24 38 0A 00 00 00 74";

// The renderer's own "stop this effect": mov rcx, [reg + disp32]; mov edx, reg; call destroy. Every caller agrees.
int64_t ManagerOffset(const std::vector<uint8_t>& code, uint8_t* text, const uint8_t* destroy)
{
    int64_t found = -1;
    for (size_t i = 9; i + 5 <= code.size(); ++i) {
        if (code[i] != 0xE8) continue;
        int32_t d;
        memcpy(&d, &code[i + 1], 4);
        if (text + i + 5 + d != destroy) continue;
        const uint8_t* p = &code[i - 9];
        if ((p[0] & 0xFB) != 0x48 || p[1] != 0x8B || (p[2] & 0xF8) != 0x88 || p[7] != 0x8B) continue;
        uint32_t disp;
        memcpy(&disp, p + 3, 4);
        if (found >= 0 && found != int64_t(disp)) return -1;
        found = disp;
    }
    return found > 0 && found < 0x10000 ? found : -1;
}

// ---- building in the Shroud, whose world, the server question, the HUD's timer (checked 2026-12-16: one match each in the
// 11-04 and the installed game and server) ----
// BuildCursor_ZoneFlags: exemption found -> bl = 1, else 0; lea rcx, [the Shroud sample]; call Fog_IsClear; test al, al; ...
constexpr char kBuildFogCall[] = "74 04 B3 01 EB 02 32 DB 48 8D 4D ?? E8 ?? ?? ?? ?? 84 C0 75 ?? 84 DB 75";
constexpr char kFogIsClear[] = "F3 0F 10 09 B8 01 00 00 00 F3 0F 5C 49 44";
constexpr char kServerCursor[] = "40 55 41 54 48 8D AC 24 ?? ?? FF FF B8 ?? ?? 00 00 E8 ?? ?? ?? ?? 48 2B E0 41 B8 ?? ?? 00 00 48 8D 95 ?? ?? ?? ?? "
                                 "4C 8B E1 E8";
// Hud_SurvivalMeters: the Shroud's parameters copied, call Hud_FogTimer, then the oxygen's are copied for the second call
constexpr char kFogTimerCall[] = "0F 29 45 40 F2 0F 11 4D 50 E8 ?? ?? ?? ?? 0F 28 44 24 60 48 8D 4D 60";
constexpr char kTimerBox[] = "DF AE F7 0E 26 79 DD 61"; // the hash of "timerBox", in Hud_FogTimer
// Hud_SurvivalMeters: a Shroud text is set and visible: call its drawing (state, animation)
constexpr char kFogWarningCall[] = "83 7B 24 00 74 ?? 0F 28 CF 48 8D 8D ?? ?? 00 00 E8 ?? ?? ?? ?? 49 8B D4 48 8B CB E8";
constexpr char kWarningRoot[] = "28 52 DA 5D 17 C5 8D 1D"; // the hash of "fogWarningMessageRoot", in that drawing
// player_fog_update: cmp cl, 3 (0x7F while quiet.h has it) / mov [play data + kind], cl / sete cl / mov [play data + deadly], cl
constexpr char kDeadlyNote[] = "80 F9 ?? 88 88 ?? ?? 00 00 0F 94 C1 48 8B 44 24 ?? 88 88 ?? ?? 00 00";
// the HUD's Shroud state: [deadly] = 1, playUiSound(enterDangerousFog); [deadly] = 0, playUiSound(enterFog, enterFogTimeout)
constexpr char kEnterDeadly[] = "C6 47 28 01 48 8B CB 48 8B 83 C8 00 00 00 0F 10 80 ?? ?? 01 00 0F 29 44 24 20 E8 ?? ?? ?? ?? 49 8B 07 48 89 47 30";
constexpr char kEnterNormal[] = "C6 47 28 00 4C 8B 83 C8 00 00 00 49 8D 90 ?? ?? 01 00 4D 8B 80 ?? ?? 01 00 E8";
// hidden chat (Radiance's and Embervale Teleport's sites)
constexpr char kAppend[] = "40 55 56 41 54 41 55 41 57 48 83 EC 30 49 8B 41 08 33 ED";
constexpr char kSend[] = "4C 8B DC 55 56 57 49 8D AB ?? ?? FF FF 48 81 EC ?? ?? 00 00 0F B6 02 48 8B F2 FF";
constexpr char kChatAllowed[] = "80 BF ?? ?? ?? ?? 00 75 ?? 80 7A 01 04";
constexpr char kStoreSite[] = "48 8B 97 ?? ?? ?? ?? 89 4C 24 20 48 8D 8D ?? ?? ?? ?? E8 ?? ?? ?? ??";
constexpr char kChatPush[] = "C6 06 ?? 8D 87 ?? ?? ?? ?? 89 45 40 48 8B 55 10 48 FF C2 48 89 54 24 50";
constexpr char kChatTail[] = "48 8D 4E 02 44 88 7E 01 49 8B D4 E8 ?? ?? ?? ?? 8B 44 24 70 89 86 ?? ?? ?? ?? B0 01 89 9E ?? ?? ?? ??";

} // namespace

// Where resource is among what a system reads (its definition in .rdata: name at +0, the function at +0x10, the list of
// names at +0x98 with its count at +0xa0); -1: not there, or more than one such system.
int ReadIndex(layout::Table& t, const char* system, const char* resource, int& count)
{
    uint8_t *data = nullptr, *base = t.Src().base;
    size_t size = 0;
    if (!t.Section(".rdata", data, size)) return -1;
    struct Name { const char* text; uint64_t length; };
    auto inside = [&](const void* p, size_t n) {
        const auto at = reinterpret_cast<uintptr_t>(p), from = reinterpret_cast<uintptr_t>(base);
        return at >= from && n <= t.Src().size && at - from <= t.Src().size - n;
    };
    auto is = [&](const Name& name, const char* want) {
        const size_t n = strlen(want);
        return name.length == n && inside(name.text, n) && !memcmp(name.text, want, n);
    };
    int found = -1, hits = 0;
    for (size_t i = 0; i + 0xa8 <= size; i += 8) {
        Name name, list;
        memcpy(&name, data + i, sizeof(name));
        if (!is(name, system)) continue;
        memcpy(&list, data + i + 0x98, sizeof(list)); // (text: the names, length: how many)
        if (!list.length || list.length > 64 || !inside(list.text, list.length * sizeof(Name))) continue;
        for (int k = 0; k < int(list.length); ++k) {
            Name one;
            memcpy(&one, list.text + k * sizeof(Name), sizeof(one));
            if (is(one, resource)) { found = k, count = int(list.length), ++hits; break; }
        }
    }
    return hits == 1 ? found : -1;
}

void ResolveServer(layout::Table& t)
{
    t.Declare("timer", "the Shroud timer stop");
    t.Declare("timerDeadly", "the Shroud timer stop in deadly Shroud");
    R.drainNormal = DrainSite(t, "fog.drain.normal", "timer", {DESH_GAME DESH_TAIL_NORMAL, DESH_FILL DESH_TAIL_NORMAL});
    R.drainDeadly = DrainSite(t, "fog.drain.deadly", "timerDeadly", {DESH_GAME DESH_TAIL_DEADLY, DESH_FILL DESH_TAIL_DEADLY});
    t.Check("fog.drain.deadly", !R.drainDeadly || !R.drainNormal || R.drainDeadly < R.drainNormal + 0x400 && R.drainNormal < R.drainDeadly + 0x400,
            "the two drains are not in one function");
    R.timer = t.On("timer");
    R.timerDeadly = t.On("timerDeadly");
    // the travel gate: out = 0; bt state, 14; ... fog level 0 or 1 passes, else bit 1; bt state, 0x2c (under water) ...
    // (the same function Town Portals and Embervale Teleport find; one in the client, one in the server)
    t.Declare("travel", "fast travel in the Shroud");
    R.travelGate = t.Function("travel.gate", "travel",
                              "C6 01 00 49 0F BA E0 0E 72 ?? 32 C0 84 D2 74 ?? 80 FA 01 74 ?? C6 01 01 B0 01 49 0F BA E0 2C");
    // its calls: every "call rel32" in the code that lands on it (the client has the player system's and the map's)
    R.gateCallCount = 0;
    uint8_t* text = nullptr;
    size_t textSize = 0;
    if (R.travelGate && t.Section(".text", text, textSize)) {
        std::vector<uint8_t> code(textSize);
        t.Src().read(text, code.data(), textSize);
        for (size_t i = 0; i + 5 <= textSize; ++i) {
            if (code[i] != 0xE8) continue;
            int32_t rel;
            memcpy(&rel, &code[i + 1], 4);
            if (text + i + 5 + rel != R.travelGate) continue;
            if (R.gateCallCount == int(sizeof(R.gateCalls) / sizeof(R.gateCalls[0]))) { R.gateCallCount = -1; break; }
            R.gateCalls[R.gateCallCount++] = text + i;
        }
    }
    t.Derived("travel.gate.calls", "travel", R.gateCallCount > 0 ? R.gateCallCount : -1,
              R.gateCallCount < 0 ? "more calls than expected" : "no calls");
    R.travel = t.On("travel");
    t.Declare("build", "building in the Shroud");
    uint8_t* site = t.Function("build.fogCall", "build", kBuildFogCall);
    uint8_t* clear = t.Function("build.fogIsClear", "build", kFogIsClear);
    R.buildFogCall = site ? site + 12 : nullptr;
    t.Check("build.fogCall", !site || (clear && t.CallTarget(site + 12) == clear), "the call there is not the Shroud check");
    R.build = t.On("build");
    // cleared Shroud stays gone
    t.Declare("keepCleared", "keeping the Shroud of destroyed roots gone");
    uint8_t* set = t.Function("fog.set", "keepCleared",
                              "48 89 5C 24 08 48 89 74 24 20 89 54 24 10 57 41 56 41 57 48 83 EC 20 83 79 50 00 41 0F B6 F0 4C 8B 59 28");
    uint8_t* update = t.Function("fog.update", "keepCleared",
                                 "4C 8B DC 53 41 55 48 81 EC ?? 00 00 00 4C 8B 69 08 33 C0 49 89 73 ?? 0F 57 C0 49 89 7B");
    R.saveCheck = t.Function("save.check", "keepCleared",
                             "40 55 41 57 48 8D 6C 24 ?? 48 81 EC ?? 00 00 00 48 8B 51 08 4C 8B F9 48 83 C1 08 48 83 FA 30 73");
    R.saveStart = t.Function("save.start", "keepCleared",
                             "4C 8B DC 49 89 5B 08 49 89 6B 10 49 89 73 18 49 89 7B 20 41 56 48 83 EC 40 4C 8B 54 24 70 48 8B FA 49 8B D8");
    t.Check("save.start", !R.saveStart || t.CountIn(R.saveStart, 0xe0, "53 56 32 43") == 1, "it does not write a save file's header");
    R.fogSet = reinterpret_cast<decltype(R.fogSet)>(set);
    R.fogDestroyed[0] = R.fogDestroyed[1] = R.fogWorld = R.fogClient = R.fogCreated = nullptr;
    t.Check("fog.set", !set || t.CountIn(set, 0x1f0, "41 FF 47 58") == 1, "the change counter is not at +0x58");
    {
        const bool game = t.Src().find && t.Src().find(kStoreSite); // (the client's chat code: this is the game, not the server)
        std::vector<uint8_t> code;
        uint8_t* at = nullptr;
        size_t size = 0;
        if (set && update && t.Section(".text", at, size)) code.resize(size), t.Src().read(at, code.data(), size);
        int destroyed = 0, world = 0, client = 0, created = 0;
        // the systems server_remove_fog_init and client_remove_fog_init: id from the entity, 0 = cleared, mapping, call set
        constexpr uint8_t kInit[] = {0x48, 0x8B, 0x54, 0x24, 0x28, 0x45, 0x33, 0xC0, 0x48, 0x8B, 0x4C, 0x24, 0x30, 0x8B, 0x12};
        for (size_t i = 16; i + 5 <= code.size(); ++i) {
            if (code[i] != 0xE8) continue;
            int32_t rel;
            memcpy(&rel, &code[i + 1], 4);
            uint8_t* to = at + i + 5 + rel;
            if (to == set && !memcmp(&code[i - sizeof(kInit)], kInit, sizeof(kInit))) {
                if (destroyed < 2) R.fogDestroyed[destroyed] = at + i;
                ++destroyed;
            } else if (to == update) {
                const uint8_t* b = &code[i];
                if (b[-5] == 0x48 && b[-4] == 0x85 && b[-3] == 0xC9 && b[-2] == 0x74 && b[-1] == 0x05) R.fogClient = at + i, ++client; // test rcx, rcx / je
                else if (b[-7] == 0x48 && b[-6] == 0x8B && (b[-5] & 0xF8) == 0x88 && !b[-2] && !b[-1]) R.fogWorld = at + i, ++world; // mov rcx, [server + x]
                else if (b[-3] == 0x48 && b[-2] == 0x8B && (b[-1] & 0xF8) == 0xC8) R.fogCreated = at + i, ++created; // mov rcx, the new mapping
                else world = 99;
            }
        }
        t.Derived("fog.destroyed.calls", "keepCleared", destroyed == (game ? 2 : 1) ? destroyed : -1, "not the expected calls of the Shroud's set");
        t.Derived("fog.update.calls", "keepCleared", world == 1 && created == 1 && client == (game ? 1 : 0) ? 2 + client : -1, "not the expected calls of the mapping's update");
    }
    R.keepCleared = t.On("keepCleared");
    // whole areas
    t.Declare("areas", "Shroud Roots clearing their whole area");
    uint8_t* poll[2] = {t.Function("tiles.poll1", "areas", "49 8B 97 20 01 00 00 48 8D 4D ?? E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 66 0F 1F 44 00 00 48 8B 75 ?? 48 8D 7E 44 F0 81 07 00 00 01 00"),
                        t.Function("tiles.poll2", "areas", "49 8B 97 20 01 00 00 48 8D 4D ?? E8 ?? ?? ?? ?? 84 C0 0F 85 ?? FF FF FF")};
    R.voxelsUpdate = t.Function("voxels.update", "areas",
                                "48 8B C4 55 53 56 57 41 55 48 8D A8 ?? ?? FF FF 48 81 EC ?? ?? 00 00 48 8B B9 68 01 00 00 33 D2 8B 99 70 01 00 00");
    for (int i = 0; i < 2; ++i) R.tilePoll[i] = poll[i] ? poll[i] + 11 : nullptr;
    t.Check("tiles.poll2", !poll[0] || !poll[1] || (poll[1] > poll[0] && poll[1] - poll[0] < 0x400 && t.CallTarget(poll[0] + 11) == t.CallTarget(poll[1] + 11)),
            "the two calls are not of one function");
    // the mapping's update: "mov edx, eax / call release / mov r8d, edi / lea rcx, [rsp + x] / mov rdx, r13 / call get"
    R.resourceGet = nullptr, R.resourceRelease = nullptr;
    if (update) {
        uint8_t* pair = nullptr;
        if (t.CountIn(update, 0x100, "8B D0 E8 ?? ?? ?? ?? 44 8B C7 48 8D 4C 24 ?? 49 8B D5 E8 ?? ?? ?? ?? 0F 10 08", &pair) != 1) pair = nullptr;
        R.resourceRelease = reinterpret_cast<decltype(R.resourceRelease)>(pair ? t.CallTarget(pair + 2) : nullptr);
        R.resourceGet = reinterpret_cast<decltype(R.resourceGet)>(pair ? t.CallTarget(pair + 18) : nullptr);
    }
    t.Check("voxels.update", !update || (R.resourceGet && R.resourceRelease), "the Shroud's table is not held the expected way");
    t.Check("voxels.update", !update || t.CountIn(update, 0x200, "48 8B 84 D6 60 05 00 00") == 2, "the cleared marks are not at +0x560");
    R.areas = t.On("areas") && t.On("keepCleared") && R.resourceGet;
    t.Declare("answer", "telling players what this server allows");
    R.chatAppend = t.Function("chat.append", "answer", kAppend);
    R.answer = t.On("answer");
    // whose world this is (server.h)
    t.Declare("hosting", "telling your own world from a joined one");
    R.serverCursor = t.Function("ecs.serverCursor", "hosting", kServerCursor);
    R.hosting = t.On("hosting");
    // what each player has done so far (their knowledge), read where the world runs: re/atlas/knowledge-and-recipes.md
    t.Declare("earlier", "counting Shroud Roots destroyed before the mod");
    t.Requires("earlier", "hosting, keepCleared, areas");
    uint8_t* has = t.Function("knowledge.playerHas", "earlier",
                              "40 57 48 83 EC 20 41 FF C8 48 8B FA 41 81 F8 FE 03 00 00 76 11 80 B9 D2 00 00 00 00 75 08 32 C0 48 83 C4 20 5F C3 "
                              "80 B9 D2 00 00 00 00 48 89 5C 24 30 48 8B 99 98 00 00 00");
    t.Check("knowledge.playerHas.slots", !has || (t.CountIn(has, 0xe0, "4B 8D 0C C0 48 C1 E1 04") == 1 && t.CountIn(has, 0xe0, "80 BB 8A 00 00 00 00") >= 1 &&
                                                  t.CountIn(has, 0xe0, "85 D2 0F 95 C2") == 1),
            "a player's knowledge is not kept as expected");
    R.playerHas = reinterpret_cast<bool (*)(void*, const void*, int)>(has);
    int thunks = 0; // the game's own way there from the knowledge a system is given: mov rcx, [rcx + 8] / jmp playerHas
    uint8_t* exe = nullptr;
    size_t exeSize = 0;
    if (has && t.Section(".text", exe, exeSize)) {
        std::vector<uint8_t> bytes(exeSize);
        t.Src().read(exe, bytes.data(), exeSize);
        for (size_t i = 0; i + 9 <= exeSize; ++i) {
            if (bytes[i] != 0x48 || bytes[i + 1] != 0x8B || bytes[i + 2] != 0x49 || bytes[i + 3] != 0x08 || bytes[i + 4] != 0xE9) continue;
            int32_t rel;
            memcpy(&rel, &bytes[i + 5], 4);
            thunks += exe + i + 9 + rel == has;
        }
    }
    t.Derived("knowledge.registry", "earlier", thunks ? 8 : -1, "the knowledge is not reached as expected");
    // the system's state: +0xc0 -> the resources it reads, in the order of its definition, and at +0x400 there their number
    uint8_t* view = nullptr;
    if (R.serverCursor) {
        const size_t at = layout::Table::PatternLength(kServerCursor);
        uint8_t raw[4];
        t.Src().read(R.serverCursor + at, raw, 4);
        int32_t rel;
        memcpy(&rel, raw, 4);
        view = R.serverCursor + at + 4 + rel;
    }
    t.Derived("ecs.reads", "earlier", view && t.CountIn(view, 0x100, "49 8B 81 C0 00 00 00 48 C1 E6 04 0F B6 88 00 04 00 00") == 1 && t.CountIn(view, 0x200, "48 8B 92 C0 00 00 00 E8") == 1 ? 0xc0 : -1,
              "a system's state is not as expected");
    const int index = ReadIndex(t, "server_cursor_no_prediction", "G38Knowledge", R.knowledgeCount);
    R.knowledgeIndex = int(t.Derived("ecs.serverCursor.knowledge", "earlier", index >= 0 ? index + 1 : -1, "the system does not read the knowledge")) - 1;
    R.earlier = t.On("earlier") && R.areas && R.keepCleared;
}

void Resolve(layout::Table& t)
{
    ResolveServer(t);
    // the drawn fog of whole areas (area_draw.h)
    t.Declare("areaFog", "the drawn fog of a destroyed root's area");
    uint8_t* load = t.Function("fogModel.load", "areaFog",
                               "48 89 54 24 10 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ?? ?? FF FF 48 81 EC ?? ?? 00 00 8B 02 33 FF 0F 29 B4 24");
    uint8_t* refresh = t.Function("fogModel.update", "areaFog",
                                  "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ?? 48 81 EC ?? 00 00 00 4C 8B 71 08 45 33 E4 8B 02 0F 57 C0 8B 59 78");
    t.Check("fogModel.load", !load || (t.CountIn(load, 0x640, "48 8B 89 90 01 00 00") == 1 && t.CountIn(load, 0x640, "48 8B 8E A0 01 00 00") == 1 &&
                                       t.CountIn(load, 0x640, "48 C1 E2 06 48 3B 4C 02 10") == 1 && t.CountIn(load, 0x640, "48 8D 0C 49 48 C1 E1 06") == 1),
            "the list of loaded models is not as expected");
    t.Check("fogModel.load", !load || (t.CountIn(load, 0x640, "4C 8B 7B 10 45 8B 0F") == 1 && t.CountIn(load, 0x640, "44 0F 11 83 A0 00 00 00") == 1 &&
                                       t.CountIn(load, 0x640, "C6 43 48 04") == 1 && t.CountIn(load, 0x640, "C6 43 48 05") == 1),
            "a loaded model is not as expected");
    t.Check("fogModel.update", !refresh || t.CountIn(refresh, 0x700, "45 89 A6 C8 00 00 00") == 1, "the marks for drawing fog anew are not at +0xc8");
    R.fogModelLoad = R.fogModelUpdate = nullptr;
    if (uint8_t* at = nullptr; load && refresh) {
        size_t size = 0;
        std::vector<uint8_t> code;
        if (t.Section(".text", at, size)) code.resize(size), t.Src().read(at, code.data(), size);
        int loads = 0, updates = 0;
        for (size_t i = 0; i + 5 <= code.size(); ++i) {
            if (code[i] != 0xE8) continue;
            int32_t rel;
            memcpy(&rel, &code[i + 1], 4);
            if (at + i + 5 + rel == load) R.fogModelLoad = at + i, ++loads;
            if (at + i + 5 + rel == refresh) R.fogModelUpdate = at + i, ++updates;
        }
        t.Derived("fogModel.calls", "areaFog", loads == 1 && updates == 1 ? 2 : -1, "not the expected calls of the fog models' steps");
    }
    R.areaFog = t.On("areaFog") && R.fogModelLoad && R.fogModelUpdate;
    R.areas = R.areas && R.areaFog; // (an area that still looks full of Shroud would be worse than none)
    // the World Map's Shroud pictures (map_draw.h)
    t.Declare("areaMap", "a destroyed root's area on the World Map");
    uint8_t* reads = t.Function("mapPicture.copyCall", "areaMap", "48 8B CE E8 ?? ?? ?? ?? 48 8B CE E8 ?? ?? ?? ?? 49 8B CD E8 ?? ?? ?? ?? 84 C0 0F 84");
    uint8_t* tile = t.Function("mapPicture.tileCall", "areaMap",
                               "8D 43 08 0F 10 44 24 30 89 44 24 44 33 C0 48 89 44 24 48 C7 44 24 40 97 69 E8 F9 0F 10 4C 24 40 0F 11 44 24 58 0F 11 4C 24 68 E8");
    uint8_t* room = t.Function("mapPicture.makeRoom", "areaMap", "40 53 48 83 EC 20 48 8B D9 48 8B 49 08 E8 ?? ?? ?? ?? 83 BB ?? ?? ?? ?? 00 4C 8B C0 74 ?? 8B 83");
    R.mapCopyCall = reads ? reads + 11 : nullptr, R.mapImageCall = tile ? tile + 42 : nullptr;
    R.mapEntries = t.Imm("mapPicture.entries", "areaMap", "48 39 B7 ?? ?? ?? ?? 76 ?? 8B C5", 3, 4, 0x1000, 0x10000) - 8;
    R.mapAlign = t.Imm("mapPicture.align", "areaMap", "41 F7 B6 ?? ?? ?? ?? 0F B6 43 30 89 54 24 50 84 C0", 3, 4, 0x100, 0x2000);
    uint8_t* copy = reads ? t.CallTarget(reads + 11) : nullptr;
    uint8_t* start = reads ? t.CallTarget(reads + 3) : nullptr;
    uint8_t* image = tile ? t.CallTarget(tile + 42) : nullptr;
    uint8_t *done = room ? t.CallTarget(room + 13) : nullptr, *drop = room ? t.CallTarget(room + 0x46) : nullptr, *loaderAt = nullptr;
    t.Check("mapPicture.copyCall", !reads || (copy && start && t.CountIn(copy, 0x700, "80 BB 84 00 00 00 03") == 2 && t.CountIn(copy, 0x700, "49 8B 86 90 00 00 00") == 2 &&
                                              t.CountIn(copy, 0x700, "8B 7B 68") == 1 && t.CountIn(start, 0x200, "8B 57 68 48 03 96 E0 00 00 00 44 8B 47 6C") == 1 &&
                                              t.CountIn(start, 0x200, "0F 10 47 08") == 1),
            "the job that reads pictures is not as expected");
    t.Check("mapPicture.tileCall", !tile || (image && t.CountIn(image, 0x30, "48 8B 41 10") == 1 && t.CountIn(image, 0x30, "48 8B 48 58 48 8B 89 ?? ?? 00 00", &loaderAt) == 1),
            "the way to the loader of pictures is not as expected");
    uint32_t loader = 0;
    if (loaderAt) t.Src().read(loaderAt + 7, &loader, 4);
    R.mapLoader = t.Derived("mapPicture.loader", "areaMap", loader ? int64_t(loader) : -1, "no loader of pictures");
    t.Check("mapPicture.makeRoom", !room || (done && drop && t.CountIn(done, 8, "48 8B 81 ?? ?? 00 00 C3") == 1 && t.CountIn(room, 0x46, "48 39 42 20") + t.CountIn(room, 0x46, "4C 39 42 20") == 1 &&
                                             t.CountIn(drop, 0x160, "44 38 77 28") == 1 && t.CountIn(drop, 0x160, "48 8D 57 08") == 1 && t.CountIn(drop, 0x160, "4C 39 77 30") == 1 &&
                                             t.CountIn(drop, 0x160, "44 39 77 2C") == 1 && t.CountIn(drop, 0x160, "44 39 77 48") == 1),
            "dropping a picture is not as expected");
    R.mapDrop = reinterpret_cast<void (*)(uint8_t*, uint8_t*)>(drop);
    R.mapFrameDone = reinterpret_cast<uint64_t (*)(void*)>(done);
    R.areaMap = t.On("areaMap") && R.areaFog && R.mapDrop && R.mapFrameDone;
    // the question to a server (server.h)
    t.Declare("ask", "asking the server what it allows");
    t.Declare("askAll", "asking servers with text chat off");
    t.Function("chat.send", "ask", kSend);
    R.sendChat = t.Imm("chat.command.id", "ask", kChatPush, 2, 1, 1, 0xff);
    const uint64_t tail = t.Imm("chat.command.tail", "ask", kChatTail, 30, 4, 0x100, 0x1000);
    R.chatTextLength = t.Derived("chat.command.textLength", "ask", tail ? int64_t(tail) - 2 : -1, "no command tail");
    R.chatAllowed = t.Code1("chat.allowed", "askAll", kChatAllowed, 2, 4, 1, 0x800000);
    R.clientStore = t.Code1("chat.clientStore", "ask", kStoreSite, 3, 4, 1, 0xffff);
    {
        uint8_t* store = t.Src().find ? t.Src().find(kStoreSite) : nullptr;
        uint8_t* check = t.Src().find ? t.Src().find(kChatAllowed) : nullptr;
        t.Check("chat.clientStore", store && check && store > check && store - check < 0x100, "the store read is not next to the chat check");
    }
    R.clientHandle = t.Code("client.playerHandle", "ask", "39 BF ?? ?? ?? ?? 75 ?? 4C 39 7C 24 58", 2, "8D 9E ?? ?? ?? ?? E9 ?? ?? ?? ?? FF C9", 2,
                            0x10000, 0x1000000);
    R.uiClient = t.Fixed("client.uiClient", "ask", 0x1f0, "game client + 0x1f0 = the UI client; no code site found yet");
    t.Requires("ask", "answer");
    R.ask = t.On("ask");
    R.askAll = t.On("askAll");
    // the HUD's Shroud timer
    t.Declare("hideTimer", "hiding the Shroud timer");
    uint8_t* timerSite = t.Function("hud.fogTimerCall", "hideTimer", kFogTimerCall);
    R.fogTimerCall = timerSite ? timerSite + 9 : nullptr;
    t.Check("hud.fogTimerCall", !timerSite || t.CountIn(t.CallTarget(timerSite + 9), 0x600, kTimerBox) == 1, "the call there is not the HUD's timer");
    R.hideTimer = t.On("hideTimer");
    t.Declare("hideWarning", "hiding the Shroud text under the compass");
    uint8_t* warningSite = t.Function("hud.fogWarningCall", "hideWarning", kFogWarningCall);
    R.fogWarningCall = warningSite ? warningSite + 27 : nullptr;
    t.Check("hud.fogWarningCall", !warningSite || t.CountIn(t.CallTarget(warningSite + 27), 0x100, kWarningRoot) == 1, "the call there is not the Shroud text's");
    R.hideWarning = t.On("hideWarning");
    // the sounds of the Shroud
    t.Declare("quietLoop", "silencing the sizzle of deadly Shroud");
    uint8_t* note = t.Function("fog.deadlyNote", "quietLoop", kDeadlyNote);
    uint8_t kind = 0;
    if (note) t.Src().read(note + 2, &kind, 1);
    t.Check("fog.deadlyNote", !note || kind == 0x03 || kind == 0x7F, "the number there is not deadly Shroud's");
    R.deadlyKind = note ? note + 2 : nullptr;
    R.quietLoop = t.On("quietLoop");
    t.Declare("quietEnter", "silencing the sounds of entering the Shroud");
    uint8_t* deadlySite = t.Function("hud.enterDeadlyCall", "quietEnter", kEnterDeadly);
    uint8_t* normalSite = t.Function("hud.enterNormalCall", "quietEnter", kEnterNormal);
    R.enterDeadlyCall = deadlySite ? deadlySite + 26 : nullptr;
    R.enterNormalCall = normalSite ? normalSite + 25 : nullptr;
    // they play the game's own enterDangerousFog and enterFog
    const uint64_t dangerous = t.FieldIn("bundle.enterDangerousFog", "quietEnter", "keen::FbUiBundle", "keen::FbUiSoundsHud", "enterDangerousFog");
    const uint64_t enter = t.FieldIn("bundle.enterFog", "quietEnter", "keen::FbUiBundle", "keen::FbUiSoundsHud", "enterFog");
    uint32_t read[2]{};
    if (deadlySite) t.Src().read(deadlySite + 17, &read[0], 4);
    if (normalSite) t.Src().read(normalSite + 14, &read[1], 4);
    t.Check("hud.enterDeadlyCall", !deadlySite || read[0] == dangerous, "the sound there is not enterDangerousFog");
    t.Check("hud.enterNormalCall", !normalSite || read[1] == enter, "the sound there is not enterFog");
    R.quietEnter = t.On("quietEnter");
    // the Shroud Root's cloud
    t.Declare("roots", "no cloud around Shroud Roots");
    R.stage = t.Function("frame.stage", "roots", kStage);
    uint8_t* create = t.Function("fx.create", "roots", kFxCreate);
    uint8_t* destroy = t.Function("fx.destroy", "roots", kFxDestroy);
    uint8_t* lookup = t.Function("fx.lookup", "roots", kFxLookup);
    R.fxSystem = t.Imm("fx.manager.system", "roots", kFxCreate, 24, 1, 1, 0xff);
    R.fxCapacity = t.At("fx.table.capacity", "roots", lookup, 0x2B, "48 8B 99", 3, 4, 1, 0xffff);
    R.fxBitmap = t.At("fx.table.bitmap", "roots", lookup, 0x42, "4C 8B B1", 3, 4, 1, 0xffff);
    R.fxKeys = t.At("fx.table.keys", "roots", lookup, 0x6E, "49 8B B1", 3, 4, 1, 0xffff);
    R.fxValues = t.At("fx.table.values", "roots", lookup, 0xCF, "49 8B 81", 3, 4, 1, 0xffff);
    R.fxRecords = t.At("fx.table.records", "roots", lookup, 0xE5, "49 8B B9", 3, 4, 1, 0xffff);
    const uint64_t recordShift = t.At("fx.record.shift", "roots", lookup, 0xEC, "48 8D 0C 5B 48 C1 E1", 7, 1, 4, 8);
    R.fxRecordSize = t.Derived("fx.record.size", "roots", recordShift ? int64_t(3) << recordShift : -1, "no record stride");
    R.fxRecordResource = t.At("fx.record.resource", "roots", create, 0x127, "48 8B 54 01", 4, 1, 1, 0xff);
    {
        uint8_t* text = nullptr;
        size_t textSize = 0;
        std::vector<uint8_t> code;
        if (t.Section(".text", text, textSize)) code.resize(textSize), t.Src().read(text, code.data(), textSize);
        R.fxManager = t.Derived("fx.renderer.manager", "roots", destroy && !code.empty() ? ManagerOffset(code, text, destroy) : -1,
                                "the renderer's calls of destroy disagree or were not found");
    }
    R.roots = t.On("roots");
    t.Declare("keys", "the hotkeys");
    t.Declare("typing", "hotkeys pause while typing");
    t.Declare("maptab", "the hotkeys on the map tab of the tabbed menu");
    t.Declare("menu", "the menu");
    t.Declare("frames", "the menu's input read once a frame");
    t.Declare("words", "the game's own words in the menu");
    t.Declare("native", "the game's Settings widgets in the menu");
    t.Declare("frame", "the dialog frame in the menu");
    t.Declare("button", "the stone Close button");
    t.Declare("infinity", "the infinity sign on the Shroud timer");
    const auto& s = t.Src();
    uint8_t* text = nullptr;
    size_t textSize = 0;
    std::vector<uint8_t> code;
    if (t.Section(".text", text, textSize)) {
        code.resize(textSize);
        s.read(text, code.data(), textSize);
    }

    // ---- the in-game UI pass, the root, the HUD screen ----
    R.play = t.Function("ui.play", "keys,menu", kPlay);
    R.root = code.empty() ? nullptr : FindRoot(code, text);
    t.Derived("ui.root", "keys,menu", R.root ? int64_t(reinterpret_cast<uint8_t*>(R.root) - s.base) : -1,
              "the UI root's loads disagree or were not found");
    R.rootOwner = R.root ? 0xd0 : 0; // part of the root scan's pattern (another number: the root is not found)
    t.Derived("ui.root.owner", "keys,menu", R.root ? 0xd0 : -1, "pinned by the root scan");
    R.ownerClient = t.Fixed("ui.owner.client", "keys,menu", 0x38, "*(UI owner) + 0x38 = the UI client; no code site found yet");
    R.uiScreen = t.Code("ui.client.screen", "keys", "80 BB ?? ?? ?? ?? 30 74 ?? 45 32 F6", 2, "80 BF ?? ?? ?? ?? 01 75 ?? 4D 85 C0", 2);
    const uint64_t playing = t.Enum("ui.hudScreen.InGame", "keys", "keen::HudScreenType", "InGame");
    R.screenPlaying = int(playing);
    t.Check("ui.hudScreen.InGame", playing > 0 && playing <= 64, "InGame out of range");
    const uint64_t map = t.Enum("ui.hudScreen.Map", "keys", "keen::HudScreenType", "Map");
    R.screenMap = map > 0 && map <= 64 ? int(map) : -1;
    // the tabbed menu (I, M, J, B, N, or the controller's menu) keeps the screen it was opened on while showing another
    // tab: the map opened from there is not screen Map. Its tab byte in the UI owner tells (the switch Find reads; 2 =
    // Journal, 6 = Skills)
    auto screen = [&](const char* id, const char* member) {
        const uint64_t v = t.Enum(id, "maptab", "keen::HudScreenType", member);
        return v > 0 && v <= 64 ? int(v) : -1;
    };
    R.screenMenu = screen("ui.hudScreen.InGameMenu", "InGameMenu");
    R.screenJournal = screen("ui.hudScreen.Journal", "Journal");
    R.screenCharacter = screen("ui.hudScreen.Character", "Character");
    R.screenBackpack = screen("ui.hudScreen.Backpack", "Backpack");
    R.menuTab = t.Code1("ui.owner.menuTab", "maptab",
                        "48 C7 85 ?? ?? ?? ?? 04 00 00 00 49 8D ?? ?? ?? ?? ?? B9 ?? ?? ?? ?? 48 0F 45 C8 0F B6 01 83 F8 06 0F 87", 14, 4, 1,
                        0x100000);
    // the game's text editor sets this byte of the UI owner while a field has the keyboard (0x2fe70 up to 11-04)
    R.textInput = t.Code("ui.owner.textInput", "typing", "8D 83 ?? ?? ?? ?? 0F 10 81 ?? ?? ?? ??", 2, "8D 81 ?? ?? ?? ?? 48 0F 45 D0 40 38 32", 2);
    R.rootBundle = t.Fixed("ui.root.bundle", "menu", 0xc8, "G + 0xc8 = keen::FbUiBundle; no code site found yet");

    // ---- the panel: own drawing ----
    R.uiBegin = t.Function("ui.begin", "menu", "40 53 48 83 EC 20 48 8B 05 ?? ?? ?? ?? 48 8B D9 45 33 C0");
    // the UI pass (ui_frame.h): uiBegin loads the context from the root; drawing an image does nothing unless the context is in
    // the drawing pass
    R.uiContext = t.Code1("ui.root.context", "frames", "40 53 48 83 EC 20 48 8B 05 ?? ?? ?? ?? 48 8B D9 45 33 C0 48 8B 48 ??", 22, 1, 8, 0x7f);
    R.uiEnd = t.Function("ui.end", "menu", "48 89 5C 24 18 48 89 74 24 20 57 48 83 EC 60 80 79 20 00");
    R.uiSetSize = t.Function("ui.setSize", "menu", "48 89 54 24 08 0F 57 C0 F3 0F 10 54 24 08");
    R.uiBeginLayer = t.Function("ui.beginLayer", "menu",
                                "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 50 48 8B 05 ?? ?? ?? ?? 45 8B D9 44 8B 8C 24 80 00 00 00 41 0F B6 D8");
    R.uiEndLayer = t.Function("ui.endLayer", "menu",
                              "40 53 48 83 EC 20 48 89 74 24 38 48 8B D9 48 8B 35 ?? ?? ?? ?? 48 89 7C 24 40 48 8B 79 10 48 8B 09 E8");
    R.uiNamed = t.Function("ui.named", "menu",
                           "48 89 5C 24 08 57 48 83 EC 20 48 8B 05 ?? ?? ?? ?? 48 8B F9 48 8B DA 45 33 C0 48 8B 52 10 48 8B 48 18 48 89 0F 48 C7 47");
    R.uiOpaque = t.Function("ui.opaque", "menu",
                            "40 53 48 83 EC 20 F3 0F 10 0D ?? ?? ?? ?? 48 8B D9 48 8B 49 08 0F 28 C1 0F 14 C1 66 48 0F 7E C2 E8");
    R.uiBeginLabel = t.Function("ui.beginLabel", "menu", "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 41 56 48 83 EC 50 48 8B DA 41 0F B6 F9");
    R.uiEndLabel = t.Function("ui.endLabel", "menu", "40 55 56 57 48 8D 6C 24 B9 48 81 EC F0 00 00 00 0F 29 BC 24 B0 00 00 00");
    R.uiDraw = t.Function("ui.drawImage", "menu", "4D 8B 09 45 8B 00 E9 ?? ?? ?? ?? CC");
    uint8_t* drawTarget = nullptr;
    if (R.uiDraw) {
        int32_t rel = 0;
        s.read(R.uiDraw + 7, &rel, 4);
        drawTarget = R.uiDraw + 11 + rel;
        if (drawTarget < s.base || drawTarget + 0x40 > s.base + s.size) drawTarget = nullptr;
    }
    constexpr char kDraws[] = "48 8B 41 08 48 8B 48 50 48 8B 49 18 48 85 C9 74 ?? 83 79 ?? ?? 75 ??";
    R.uiPass = t.At("ui.context.pass", "frames", drawTarget, 0, kDraws, 19, 1, 1, 0x7f);
    R.uiDrawPass = t.At("ui.pass.draw", "frames", drawTarget, 0, kDraws, 20, 1, 1, 16);
    const char* B = "keen::FbUiBundle";
    R.styleDefault = t.FieldIn("bundle.defaultStyle", "menu", B, "keen::FbUiCharacterStyles", "defaultStyle");
    t.Fixed("ui.widget.position", "menu", 0x70, "widget handle + 0x70: packed x, y (written); not in the game's types");
    t.Fixed("ui.widget.rect", "menu", 0x114, "widget handle + 0x114: screen rect; not in the game's types");
    t.Fixed("ui.label.frame", "menu", 0x3d, "label frame +0x3d, +0xb0 colour, +0xb4 alpha (our stack buffer); not in the game's types");
    t.Fixed("ui.label.align", "menu", 0x6c, "label handle +0x6c alignment, +0x90 anchor (written); not in the game's types");
    R.styleColour = t.Field("ui.style.color", "menu", "keen::UiCharacterStyle", "color");
    // the Shroud timer under the compass (Hud_FogTimer) labels its time in this style; with the timer kept full it says "∞"
    R.styleFogTimer = t.FieldIn("bundle.compassFogTimer", "infinity", B, "keen::FbUiHudCharacterStyles", "compassFogTimer");
    // the game's own words (optional)
    R.uiLoca = t.Function("ui.loca", "words", "48 89 5C 24 10 48 89 74 24 18 55 57 41 55 41 56 41 57 48 8D AC 24 F0 F8 FF FF");
    R.wordLegendary = t.FieldIn("bundle.rarityLegendary", "words", B, "keen::FbUiLocaRpgTerms", "rarityLegendary");
    R.wordOn = t.FieldIn("bundle.settingOn", "words", B, "keen::FbUiLocaMenuSettings", "settingOn");
    R.wordOff = t.FieldIn("bundle.settingOff", "words", B, "keen::FbUiLocaMenuSettings", "settingOff");
    R.wordBrightness = t.FieldIn("bundle.brightness", "words", B, "keen::FbUiLocaMenuSettings", "brightness");
    R.wordClose = t.FieldIn("bundle.close", "words", B, "keen::FbUiLocaUiActionLabels", "close");

    // ---- the panel: the game's Settings widgets ----
    R.slider = t.Function("ui.slider", "native", kSlider);
    uint8_t* optionCall = s.find ? s.find(kOptionCall) : nullptr;
    R.option = optionCall ? t.CallTarget(optionCall + 7) : nullptr;
    t.Derived("ui.option", "native", R.option ? int64_t(R.option - s.base) : -1, "the Settings screen's call was not found");
    R.nineSlice = t.Function("ui.nineSlice", "native", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 20 57 48 83 EC 30 48 8B F2");
    R.uiCtx = t.Function("ui.ctx", "native", "48 8B 05 ?? ?? ?? ?? C3 CC CC CC CC CC CC CC CC 4C 8B 41 28");
    R.image = t.Function("ui.image", "native", kImage);
    R.boxBackground = t.FieldIn("bundle.box.background", "native", B, "keen::FbUiFancyBox", "backgroundShape");
    R.boxFrame = t.FieldIn("bundle.box.frame", "native", B, "keen::FbUiFancyBox", "frame");
    R.boxFrameColour = t.FieldIn("bundle.box.frameColor", "native", B, "keen::FbUiFancyBox", "frameColor");
    R.boxBackgroundColour = t.FieldIn("bundle.box.backgroundColor", "native", B, "keen::FbUiFancyBox", "backgroundColor");
    R.heading = t.FieldIn("bundle.header1", "native", B, "keen::FbUiMenuCharacterStyles", "header1");
    const uint64_t button = t.FieldIn("bundle.button", "native", B, "keen::FbUiMenuButton", "standaloneSmall");
    const char* BT = "keen::FbUiMenuButtonTextures";
    const uint64_t bg = t.FieldIn("bundle.button.background", "native", BT, BT, "background");
    const uint64_t glow = t.FieldIn("bundle.button.backGlow", "native", BT, BT, "backGlow");
    const uint64_t ornament = t.FieldIn("bundle.button.ornament", "native", BT, BT, "ornament");
    R.buttonBackground = button + bg, R.buttonGlow = button + glow, R.buttonOrnament = button + ornament;
    R.buttonOrnamentTint = t.FieldIn("bundle.button.ornamentTint", "native", B, "keen::FbUiMenuButton", "ornamentTint");
    R.buttonLabel = t.FieldIn("bundle.button.labelStyle", "native", B, "keen::FbUiMenuButton", "labelStyle");
    R.highlightColour = t.FieldIn("bundle.highlight", "native", B, "keen::FbUiMenu", "basicWidgetColorHighlighted");
    R.gradient = t.FieldIn("bundle.gradient", "native", B, "keen::FbUiGradients", "alphaToLeftRight");
    R.separator = t.FieldIn("bundle.separator", "native", B, "keen::FbUiPrimitives", "separatorLineHorizontal");
    R.nineSliceBorder = t.FieldIn("ui.nineSlice.border", "native", "keen::UiNineSliceTexture", "keen::UiNineSliceTexture", "border");
    R.rowBackground = t.FieldIn("bundle.row.background", "native", B, "keen::FbUiMenu", "basicWidgetBackground");
    R.rowColour = t.FieldIn("bundle.row.color", "native", B, "keen::FbUiMenu", "basicWidgetColor");
    R.outline = t.FieldIn("bundle.row.outline", "native", B, "keen::FbUiMenu", "basicWidgetHighlightOutline");
    const char* miss = "";
    t.Derived("ui.slider.fields", "native",
              Uses(t, R.slider, {"F3 41 0F 10 4E 34", "41 0F B6 4E 38", "41 38 7E 3D", "41 8B 46 40", "F3 41 0F 59 4E 44", "41 38 4E 48",
                                 "41 8B 46 4C", "41 0F 10 46 58"}, miss) ? 1 : -1, "doSettingSlider no longer reads a field we fill");
    t.Derived("ui.option.fields", "native", Uses(t, R.option, {"44 0F B6 ?? 00 0C 00 00", "80 BF 3C 0C 00 00 00", "80 BF 3D 0C 00 00 00"}, miss) ? 1 : -1,
              "doSettingOptionWidget no longer reads a field we fill");
    t.Fixed("ui.slider.min", "native", 0x30, "slider settings: label +0x00, min +0x30 (our stack buffer); not read by a checked instruction");
    t.Fixed("ui.option.choices", "native", 0x30, "option settings: choice stride 0x30, label +0x08, row label +0xc08, arrows +0xc3a; unchecked");
    R.textFormat = ReadTextFormat(t, R.slider);
    t.Derived("ui.slider.textFormat", "native", R.textFormat ? int64_t(R.textFormat) : -1, "the slider's switch was not decoded");
    // the settings rows' key-hint list in the UI owner (16 entries; its count byte after them)
    const uint64_t entry = t.Code1("ui.hint.entry", "native", "48 FF C6 49 83 C6 ?? 49 3B 74 24 08", 6, 1, 0x40, 0x80);
    R.hintList = t.Code1("ui.hint.list", "native", "8D ?? ?? ?? ?? ?? 48 05 ?? ?? 01 00 4C 89", 2);
    const uint64_t count = t.Code("ui.hint.count", "native", "8D 86 ?? ?? ?? ?? 4D 85 FF 48 0F 45 C8", 2, "8D 81 ?? ?? ?? ?? 48 0F 45 D0 44 88 2A", 2);
    t.Check("ui.hint.count", count == R.hintList + 16 * entry, "the count byte is not after 16 entries");
    R.hintCount = count - R.hintList;
    // optional: the dialog frame and the stone button
    R.fancyBox = t.Function("ui.fancyBox", "frame", "48 8B C4 55 41 56 48 8D A8 B8 FE FF FF 48 81 EC 38 02 00 00 48 89 58 20");
    t.Derived("ui.fancyBox.fields", "frame", Uses(t, R.fancyBox, {"F3 0F 10 46 04", "80 7E 60 00", "40 38 BE 98 00 00 00", "40 38 BE B4 00 00 00"},
                                                 miss) ? 1 : -1, "the dialog frame no longer reads its parameters");
    t.Fixed("ui.fancyBox.style", "frame", 8, "fancy box parameters +0 = 8 (full frame); no code site found yet");
    R.oldButton = s.find && s.find(kButtonOld);
    R.doButton = t.FunctionAny("ui.doButton", "button", {kButtonOld, kButtonNew});
    t.Derived("ui.doButton.fields", "button",
              (R.oldButton ? Uses(t, R.doButton, {"80 7B 09 00", "80 7B 0A 00", "80 7B 0B 00", "8B 4B 0C", "48 8D 53 1C"}, miss)
                           : Uses(t, R.doButton, {"40 38 7B 09", "40 38 7B 0A", "40 38 7B 0B", "40 38 7B 0C", "48 8D 53 1C", "8B 4B 10"}, miss))
                  ? 1 : -1, "the button no longer reads its settings");
    t.Fixed("ui.doButton.layout", "button", 0x78, "button settings +0x04..+0x58, label +0x78 (our stack buffer); partly checked");

    R.hotkeys = t.On("keys");
    R.typing = t.On("typing");
    t.Requires("maptab", "keys");
    R.maptab = t.On("maptab");
    t.Requires("menu", "keys");
    R.menu = t.On("menu");
    t.Requires("frames", "menu");
    R.frames = t.On("frames");
    R.words = t.On("words");
    t.Requires("native", "menu");
    R.native = t.On("native");
    R.frame = t.On("frame");
    t.Requires("infinity", "keys");
    t.Requires("infinity", "timer");
    R.infinity = t.On("infinity");
    R.button = t.On("button");
}

} // namespace desh_layout
