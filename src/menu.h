// The Deshrouded menu and hotkeys. Included inside main.cpp's namespace, after the settings and Peek.
//
// Radiance's menu (the same code, its rows changed): a panel at the left of the screen, drawn with the game's own UI
// calls inside the in-game UI pass; beside it a second frame says what the setting pointed at does (explain.h).
// It is used with the mouse: click a switch, drag Shroud fog, click Close (or press
// Esc). A controller moves through it with the D-pad. Every change is applied at once and written to deshrouded.ini.
//
// The mouse and Esc: while the panel is open, a window procedure in front of the game's takes the raw mouse (so the
// camera gets none of it) and moves the panel's own cursor with it; the mouse buttons and Esc are kept from the game
// (a click is no attack, Esc closes the panel and does not open the game's menu). The game stays on its play screen
// and the keyboard still moves the character. (Auto Loot's way, an empty HUD screen, turns the camera to face the
// character and lets the mouse orbit it in the 2026-11-04 build.)
//
// Found by signature (the same ones Auto Loot, the map mod and Embervale Teleport use); the UI bundle's fields (text
// style, the game's words) and the play screen's number by name through the game's reflection tables (reflect.h). If any
// of it is missing, the menu stays off and the on/off key still works.
namespace menu {

namespace inp = greeneye::input;
namespace text = deshrouded::text;

struct Text {
    const char* bytes;
    size_t length;
    uint64_t hash;
};
inline Text MakeText(const char* s) {
    Text t{s, strlen(s), 0xcbf29ce484222325ull};
    for (size_t i = 0; i < t.length; ++i) t.hash = (t.hash ^ uint8_t(s[i])) * 0x100000001b3ull;
    return t;
}

using BeginFn = void (*)(void*, uint64_t);
using EndFn = void (*)(void*);
using SizeFn = void (*)(void*, uint64_t);
using LayerFn = void* (*)(void*, const Text*, uint8_t, uint32_t, int32_t, uint32_t);
using NamedFn = void* (*)(void*, const Text*);
using OpaqueFn = void* (*)(void*);
using LabelFn = void (*)(uint8_t*, const Text*, const uint8_t*, uint8_t);
using DrawFn = void (*)(void*, const float*, const uint32_t*, const uint64_t*);
using LocaFn = Text* (*)(Text*, uint32_t);
using PlayFn = void (*)(void*);

BeginFn begin{};
EndFn end{}, endLayer{}, endLabel{};
SizeFn setSize{};
LayerFn beginLayer{};
NamedFn named{};
OpaqueFn opaque{};
LabelFn beginLabel{};
LabelFn nextLabel{};                    // the game's label call, past the hook below
std::atomic<uint8_t*> hudBundle{nullptr}; // the UI bundle, set each frame (Frame)

// The game's label call: the Shroud timer under the compass labels its time (12:00) in the HUD style compassFogTimer.
// With the timer kept full that label says "∞" instead; every other label goes through untouched, also the oxygen timer's,
// which has the same style (t_fullFogTimer: only inside the Shroud timer's call, and only while its time is full).
void LabelHook(uint8_t* label, const Text* words, const uint8_t* style, uint8_t flags) {
    static const Text kInfinity = MakeText("\xE2\x88\x9E");
    const Text* shown = words;
    {
        greeneye::Lease lease; // (an older generation after a hot reload only calls on)
        uint8_t* bundle = hudBundle.load(std::memory_order_relaxed);
        if (lease && bundle && style == bundle + R.styleFogTimer && (t_fullFogTimer || !g_nextFogTimer) && g_showInfinity.load(std::memory_order_relaxed) && !g_off.load(std::memory_order_relaxed))
            shown = &kInfinity;
    }
    nextLabel(label, shown, style, flags);
}
DrawFn drawImage{};
LocaFn loca{};
PlayFn nextPlay{};
void** root = nullptr; // the UI root (G); its + kBundle is the UI bundle (keen::FbUiBundle)
size_t kBundle = 0;    // from the layout table
bool ready = false;                       // the panel can be drawn and can have the mouse
std::atomic<bool> faulted{false};         // a fault while drawing: the panel stays closed
int64_t styleAt = -1, legendaryAt = -1;   // fields of the bundle, by name
int64_t gameTextAt[text::IdCount];        // the game's own word for an id (a loca key in the bundle), or -1
int screenPlaying = -1; // keen::HudScreenType InGame, by name

// The UI root's client (as the mods' ui::Client): *(**(G + 0xd0) + 0x38), null outside a world (layout table values).
uint8_t* UiClient() {
    uint8_t* client = nullptr;
    if (root && *root) {
        uint8_t** ui = nullptr;
        uint8_t* inner = nullptr;
        if (Peek(*root, R.rootOwner, ui) && ui && Peek(ui, 0, inner) && inner) Peek(inner, R.ownerClient, client);
    }
    return client;
}
// The HUD screen shown (keen::HudScreenType), -1 when unreadable. The byte's place in the UI client is the one Auto
// Loot and Quick Deposit read. It only decides when the panel may open and when it closes by itself; a value that
// makes no sense is taken as "playing".
size_t kUiScreen = 0; // read from the game's code by the layout table (the pair Find reads)
int Screen() {
    uint8_t* client = UiClient();
    uint8_t screen = 0;
    return client && kUiScreen && Peek(client, kUiScreen, screen) ? screen : -1;
}
// The tabbed menu's tab byte in the UI owner, *(G + 0xd0) + R.menuTab (the switch Find reads: 2 Journal, 6 Skills), -1
// when unreadable. The tabbed menu keeps the screen it was opened on (InGameMenu from the controller's menu button,
// Backpack from B, ...) while it shows another tab, so the map shown there is not screen Map.
constexpr uint8_t kMapTab = 1;
int MenuTab() {
    void* owner = nullptr;
    uint8_t tab = 0;
    return R.maptab && R.menuTab && R.menuTab < 0x100000 && root && *root && Peek(*root, R.rootOwner, owner) && owner &&
                   Peek(owner, size_t(R.menuTab), tab)
               ? tab
               : -1;
}
// The world map is shown: F7 and the menu work there too (with the HD map add-on it shows the map with or without the
// Shroud). Up to 1.0.1 only once the add-on's hdworld.pak was found on disk; 1.0.2 only on screen Map, which missed the
// map opened from the controller's menu (Nexus bug reports, 2026-12-12).
bool OnMap() {
    const int shown = Screen();
    if (shown <= 0) return false;
    if (shown == R.screenMap) return true;
    const bool tabbed = shown == R.screenMenu || shown == R.screenJournal || shown == R.screenCharacter || shown == R.screenBackpack;
    return tabbed && MenuTab() == kMapTab;
}

bool Playing() {
    const int shown = Screen();
    return shown == screenPlaying || shown <= 0 || shown > 64 || screenPlaying <= 0;
}

// One of the game's own text fields is being typed in (the chat, a name): its text editor sets a byte of the UI owner,
// *(G + 0xd0), while it has the keyboard (the byte the map mod reads, PlayKeysFree; 0x2fe70 up to 11-04, 0x303c8 since
// 12-01, read from the game's code by the layout table; 0 when not found: then only a mod's box counts). Or a mod's
// text box has the keyboard (inp::SomeoneTyping). The hotkeys are off meanwhile: F7 typed in the chat is no toggle.
size_t kTextInputFlag = 0;
bool GameTextInput() {
    void* owner = nullptr;
    void* vtable = nullptr;
    uint8_t flag = 0;
    return kTextInputFlag && root && *root && Peek(*root, R.rootOwner, owner) && owner && Peek(owner, 0, vtable) && vtable &&
           Peek(owner, kTextInputFlag, flag) && flag;
}
bool Typing() { return GameTextInput() || inp::SomeoneTyping(); }

// ---- keys ------------------------------------------------------------------------------------------------------
// The owner's rule (2026-11-29): a key of the mod acts only where it belongs, and is kept from the game only where it
// acts. ToggleDeshrouded acts while playing (the panel open or not), OpenMenu while playing with the menu available, the
// Menu* keys in the panel; none while something is typed. Frame says where the keys act, the pad filter and the window
// procedure (other threads) keep a key from the game only then: LB + D-pad Left is the game's in the backpack, on the
// map, in crafting and the pause menu.
struct Keys {
    inp::Binding toggle, open, up, down, left, right, close;
} keys;
inp::SharedBinding openPad, togglePad;
inp::SharedBinding panelKeys[5];          // the Menu* bindings, for the window procedure
std::atomic<ULONGLONG> padPanelUntil{0};  // the panel has the pad: the game sees it idle
std::atomic<ULONGLONG> toggleKeysUntil{0}; // ToggleDeshrouded acts (playing, nothing typed)
std::atomic<ULONGLONG> openKeysUntil{0};   // OpenMenu acts (that, and the menu can be drawn)
std::atomic<ULONGLONG> panelKeysUntil{0};  // the Menu* keys act (the panel is open, nothing typed)

// Alt+F7, as Radiance's Alt+F8: Alt is not the game's, so F7 is the on/off key and Alt+F7 only the menu. On a controller
// hold the left stick in and press Y (on/off) or B (the menu): the left thumb holds the stick, the right one presses the
// button, and a stick press is sprint at most. Up to 1.0.1 the menu was LB + Right (The Worst Map Mod's Toggle Minimap in
// play; every LB + face/D-pad chord is another Greeneye mod's). 1.0.2 had LT + Y / LT + X, but LT is the game's aim and
// LT + X shoots a bow in its Preset A (a Nexus report, 2026-12-12): any LT + face chord takes a combat button. LS + Y and
// LS + B are no Greeneye mod's (Find's LS + X is on the World Map only). A file that still holds an old default exactly is
// moved to the new one; any other value is the player's own and stays.
constexpr char kOpenMenuDefault[] = "Alt+F7, Pad:LS+B";
constexpr char kToggleDefault[] = "F7, Pad:LS+Y";
constexpr const char* kOpenMenuOldDefaults[] = {"Alt+F7, Pad:LB+Right", "Alt+F7, Pad:LT+X"};
constexpr const char* kToggleOldDefaults[] = {"F7, NoPad", "F7, Pad:LT+Y"};

inp::Binding fileToggle, fileOpen;
void LoadKeys() {
    if (g_ini.empty()) return;
    char ini[MAX_PATH * 3]{};
    WideCharToMultiByte(CP_ACP, 0, g_ini.c_str(), -1, ini, sizeof(ini), nullptr, nullptr);
    static void (*const log)(const char*) = [](const char* line) { Log("%s", line); };
    auto upgrade = [&](const char* name, const char* old, const char* now) {
        char was[128]{};
        GetPrivateProfileStringA("Keys", name, "", was, sizeof(was), ini);
        if (inp::Same(inp::Trim(was), old) && WritePrivateProfileStringA("Keys", name, now, ini))
            Log("[Keys] %s: the old default %s is now %s (controller buttons neither the game's aim nor another Greeneye mod uses)", name, old, now);
    };
    for (const char* old : kToggleOldDefaults) upgrade("ToggleDeshrouded", old, kToggleDefault);
    for (const char* old : kOpenMenuOldDefaults) upgrade("OpenMenu", old, kOpenMenuDefault);
    keys.toggle = inp::ReadIniBinding(ini, "Keys", "ToggleDeshrouded", kToggleDefault, log);
    keys.open = inp::ReadIniBinding(ini, "Keys", "OpenMenu", kOpenMenuDefault, log);
    keys.up = inp::ReadIniBinding(ini, "Keys", "MenuUp", "NoKeys, Pad:Up", log);
    keys.down = inp::ReadIniBinding(ini, "Keys", "MenuDown", "NoKeys, Pad:Down", log);
    keys.left = inp::ReadIniBinding(ini, "Keys", "MenuLeft", "NoKeys, Pad:Left", log);
    keys.right = inp::ReadIniBinding(ini, "Keys", "MenuRight", "NoKeys, Pad:Right", log);
    keys.close = inp::ReadIniBinding(ini, "Keys", "MenuClose", "NoKeys, Pad:B", log); // (Esc always closes too)
    fileToggle=keys.toggle;
    fileOpen=keys.open;
    kiln_controls::link.next=0;
    openPad.Set(keys.open);
    togglePad.Set(keys.toggle);
    const inp::Binding* panel[] = {&keys.up, &keys.down, &keys.left, &keys.right, &keys.close};
    for (int i = 0; i < 5; ++i) panelKeys[i].Set(*panel[i]);
}

// What the game reads from a pad: nothing while the panel has it; else a chord's own buttons are kept from it while
// the chord acts (playing, nothing typed), and only then.
void PadFilter(XINPUT_GAMEPAD& pad, DWORD user) {
    static inp::PadHide hide;
    const ULONGLONG now = GetTickCount64();
    if (now < padPanelUntil.load()) {
        pad.wButtons = hide.Apply(pad.wButtons, user, 0xFFFF);
        pad.bLeftTrigger = pad.bRightTrigger = 0;
        pad.sThumbLX = pad.sThumbLY = pad.sThumbRX = pad.sThumbRY = 0;
        return;
    }
    const inp::PadState state{pad.wButtons, pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD,
                              pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD};
    uint16_t mask = 0;
    if (now < openKeysUntil.load()) mask |= inp::PadHideMask(openPad.Get(), state);
    if (now < toggleKeysUntil.load()) mask |= inp::PadHideMask(togglePad.Get(), state);
    pad.wButtons = hide.Apply(pad.wButtons, user, mask); // (a button already kept stays kept until it is let go)
}

// How a key chord matches what is held. The game holds Shift to sprint and Ctrl to dodge, so a chord still matches
// with those held besides it (F8 while sprinting is F8); the game does not use Alt, so a chord without Alt does not
// match with Alt held. The score is the number of modifiers the chord names (-1: no match): when chords of two actions
// match one press, the one naming more of what is held wins (Alt+F7 opens the menu and does not toggle).
int ChordScore(const inp::KeyChord& c, bool shift, bool ctrl, bool alt) {
    if (c.Empty() || (c.shift && !shift) || (c.ctrl && !ctrl) || c.alt != alt) return -1;
    return int(c.shift) + int(c.ctrl) + int(c.alt);
}
int Mods() { return (inp::KeyDown(VK_SHIFT) ? 1 : 0) | (inp::KeyDown(VK_CONTROL) ? 2 : 0) | (inp::KeyDown(VK_MENU) ? 4 : 0); }
int ChordScore(const inp::KeyChord& c, int mods) { return ChordScore(c, (mods & 1) != 0, (mods & 2) != 0, (mods & 4) != 0); }
// A key chord of b held now, by the rule above.
bool KeysHeldLoose(const inp::Binding& b) {
    const int mods = Mods();
    for (int i = 0; i < b.keyCount; ++i) {
        const inp::KeyChord& c = b.keys[i];
        if ((!c.vk || inp::KeyDown(c.vk)) && (c.vk ? ChordScore(c, mods) >= 0 : (mods == ((c.shift ? 1 : 0) | (c.ctrl ? 2 : 0) | (c.alt ? 4 : 0)))))
            return true;
    }
    return false;
}

// Key presses for the hotkeys, read once a frame. A chord fires when its key goes down with its modifiers held, never
// when a modifier changes under a held key: Shift+F8, then Shift let go with F8 still down, is one press, not a menu
// and a toggle. (A chord of modifiers alone fires when they come to be held exactly.)
struct KeyPresses {
    bool was[256]{}, now[256]{};
    int mods = 0, modsWas = 0;
    void Update(const inp::Binding* const* list, int count, bool focused) {
        memcpy(was, now, sizeof(now));
        modsWas = mods;
        memset(now, 0, sizeof(now));
        mods = focused ? Mods() : 0;
        if (!focused) return;
        for (int a = 0; a < count; ++a)
            for (int i = 0; i < list[a]->keyCount; ++i)
                if (const int vk = list[a]->keys[i].vk) now[vk] = inp::KeyDown(vk);
    }
    // The action of list pressed this frame (its index), or -1.
    int Pressed(const inp::Binding* const* list, int count) const {
        int best = -1, bestScore = -1;
        for (int a = 0; a < count; ++a)
            for (int i = 0; i < list[a]->keyCount; ++i) {
                const inp::KeyChord& c = list[a]->keys[i];
                int score = -1;
                if (c.vk) {
                    if (now[c.vk] && !was[c.vk]) score = ChordScore(c, mods);
                } else if (mods != modsWas && mods == ((c.shift ? 1 : 0) | (c.ctrl ? 2 : 0) | (c.alt ? 4 : 0))) {
                    score = ChordScore(c, mods);
                }
                if (score > bestScore) best = a, bestScore = score;
            }
        return best;
    }
} presses;

// The window procedure's question: a Menu* key rebound to the keyboard (MenuUp=W) going down now, in the panel. Its
// press is the panel's, not the game's (W would walk the character too).
bool PanelKeyGoingDown(int vk) {
    if (vk <= 0 || vk > 255 || GetTickCount64() >= panelKeysUntil.load()) return false;
    const int mods = Mods();
    for (inp::SharedBinding& shared : panelKeys) {
        const inp::Binding b = shared.Get();
        for (int i = 0; i < b.keyCount; ++i)
            if (b.keys[i].vk == vk && ChordScore(b.keys[i], mods) >= 0) return true;
    }
    return false;
}

// A press, repeating while held (for moving through the rows and changing a value).
struct Repeat {
    bool was = false;
    ULONGLONG at = 0;
    bool Update(bool down, ULONGLONG now) {
        bool fire = false;
        if (down && !was) fire = true, at = now + 380;
        else if (down && now >= at) fire = true, at = now + 90;
        was = down;
        return fire;
    }
};

// ---- the mouse and Esc -----------------------------------------------------------------------------------------
// While the panel is open a window procedure in front of the game's takes the mouse: raw mouse input (what turns the
// camera) never reaches the game and moves the panel's own cursor instead, and the mouse buttons and the wheel are
// dropped, so a click on the panel is no attack. Esc is taken too and closes the panel (it reaches the game as raw
// input as well as key messages; a press taken here is held to its release, so the game never sees half of one). The
// rest of the keyboard goes on to the game: the player can keep walking. Nothing of the game's is changed, so there
// is nothing to put back but the window procedure.
HWND filteredWindow = nullptr;
LRESULT CALLBACK PanelWindowProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp);
greeneye::WindowChain windowChain{&PanelWindowProc}; // (kept while another mod's procedure is in front of ours)
greeneye::OneMenu oneMenu; // opening this menu closes another mod's, and the other way round
std::atomic<bool> capture{false};       // the panel is open: the mouse and Esc are ours
std::atomic<bool> escapeHeld{false};    // an Esc press we took is still down
std::atomic<bool> escapePressed{false}; // Esc went down while the panel was open
std::atomic<ULONGLONG> escapeHeldSince{0};
std::atomic<long> mouseDx{0}, mouseDy{0}; // raw movement since the last frame
std::atomic<bool> mouseDown{false};       // the left button, from raw input
// Mouse buttons that were down when the panel opened: the game saw them go down, so it gets their release (else it
// would hold a bow drawn or a swing until the next click). Bits: left, right, middle, X1, X2; one set for raw input,
// one for the window messages, as the game hears both.
std::atomic<uint32_t> rawUpOwed{0}, messageUpOwed{0};

// When the in-game UI pass last ran. If it stops (the game left play: a disconnect, the main menu) while the panel is
// open, nothing would close the panel, so the window procedure lets everything through again after a second.
std::atomic<ULONGLONG> lastFrame{0};

// Typing a value (FWSWBN, 2026-12-12: the slider is fiddly at the low end): a click on a slider's percentage makes it a
// field. While it is open the keyboard is the field's, so the character stands still: the window procedure drops key
// presses (raw input and key messages) and hands the panel digits, '.', Backspace, Delete, Enter and Esc. Releases go
// on, as for the Menu* keys. Enter or a click elsewhere sets the value, Esc leaves it as it was.
std::atomic<int> editRow{-1}; // the slider row being typed into, -1 none
SRWLOCK typedLock = SRWLOCK_INIT;
std::string typedKeys; // from the window procedure, taken once a frame
char TypedChar(const RAWKEYBOARD& k) {
    if (!(k.Flags & RI_KEY_E0) && k.MakeCode >= 0x47 && k.MakeCode <= 0x53) {
        // the number pad by its scan codes (NumLock on or off): 7 8 9 - 4 5 6 + 1 2 3 0 .
        static const char pad[] = "789-456+1230.";
        const char c = pad[k.MakeCode - 0x47];
        return c == '-' || c == '+' ? 0 : c;
    }
    const USHORT vk = k.VKey;
    if (vk >= '0' && vk <= '9') return char(vk);
    if (vk == VK_OEM_PERIOD || vk == VK_OEM_COMMA || vk == VK_DECIMAL) return '.'; // (a comma is a decimal point too)
    if (vk == VK_BACK) return '\b';
    if (vk == VK_DELETE) return 127;
    if (vk == VK_RETURN) return '\r';
    if (vk == VK_ESCAPE) return 27;
    return 0;
}

// Keys whose press the field took: their release is kept from the game as well (Enter's release alone opened the chat,
// which closed the panel). One set for raw input, one for the key messages, as the game hears both.
std::atomic<uint64_t> takenRaw[4], takenMessage[4];
void Take(std::atomic<uint64_t>* set, unsigned vk) { if (vk < 256) set[vk >> 6] |= 1ull << (vk & 63); }
bool Release(std::atomic<uint64_t>* set, unsigned vk) { // (true: it was taken, and is not any more)
    return vk < 256 && (set[vk >> 6].fetch_and(~(1ull << (vk & 63))) & (1ull << (vk & 63))) != 0;
}
bool AnyTaken() {
    for (int i = 0; i < 4; ++i) if (takenRaw[i].load() | takenMessage[i].load()) return true;
    return false;
}

std::atomic<int> rawMice{0}, absoluteMoves{0}; // (dev diagnostics)
// The panel is up over the World Map: the game is told the cursor is off its window, so neither its own hover (a
// second lit row, IsaacOscar's photo and the user's videos, 2026-12-13) nor the map under the panel (pins' names
// showing through it) sees the cursor. The glove still shows: it is the Windows pointer, which the panel reads.
std::atomic<bool> overMap{false};
std::atomic<int> panelLeft{0}, panelTop{0}, panelRight{0}, panelBottom{0}; // the panel, in window pixels
std::atomic<LPARAM> parkedAt{0}; // where the game is told the cursor is meanwhile: the panel's heading, in window pixels
constexpr wchar_t kPanelOverMapProp[] = L"Greeneye.PanelOverMap"; // (on the game's window: The Worst Map Mod reads it)
LRESULT CALLBACK PanelMessages(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    const bool panel = capture.load(std::memory_order_relaxed) && GetTickCount64() - lastFrame.load(std::memory_order_relaxed) < 1000;
    // (every move is given to it as a move to the panel's heading, where nothing lights: a spot off the window, or "the
    // mouse left", it took as the corner now and then, a white mark flashing at the top left, 2026-12-13)
    // (only while the mouse is on the panel: everywhere, the map mod's Map Key and its cog lost the mouse to it and
    // flickered, clicked only by luck, 2026-12-13)
    const auto inPanel = [&] {
        const int mx = short(LOWORD(lp)), my = short(HIWORD(lp));
        return mx >= panelLeft.load(std::memory_order_relaxed) && mx < panelRight.load(std::memory_order_relaxed) &&
               my >= panelTop.load(std::memory_order_relaxed) && my < panelBottom.load(std::memory_order_relaxed);
    };
    if (panel && overMap.load(std::memory_order_relaxed) && message == WM_MOUSEMOVE && inPanel())
        return CallWindowProcW(windowChain.Next(), hwnd, message, wp, parkedAt.load(std::memory_order_relaxed));
    const bool editing = panel && editRow.load(std::memory_order_relaxed) >= 0;
    if (editing && (message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_CHAR || message == WM_SYSCHAR)) return 0;
    if ((message == WM_KEYUP || message == WM_SYSKEYUP) && wp != VK_ESCAPE && Release(takenMessage, unsigned(wp))) return 0;
    if (panel || escapeHeld.load(std::memory_order_relaxed) || AnyTaken()) {
        if (message == WM_INPUT) {
            RAWINPUT input{};
            UINT bytes = sizeof(input);
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &input, &bytes, sizeof(RAWINPUTHEADER)) != UINT(-1)) {
                if (input.header.dwType == RIM_TYPEKEYBOARD && (input.data.keyboard.Flags & RI_KEY_BREAK) &&
                    input.data.keyboard.VKey != VK_ESCAPE && Release(takenRaw, input.data.keyboard.VKey))
                    return DefWindowProcW(hwnd, message, wp, lp); // the release of a press the field took
                if (editing && input.header.dwType == RIM_TYPEKEYBOARD && !(input.data.keyboard.Flags & RI_KEY_BREAK)) {
                    if (input.data.keyboard.VKey != VK_ESCAPE) Take(takenRaw, input.data.keyboard.VKey), Take(takenMessage, input.data.keyboard.VKey);
                    if (const char c = TypedChar(input.data.keyboard)) {
                        AcquireSRWLockExclusive(&typedLock);
                        if (typedKeys.size() < 64) typedKeys += c;
                        ReleaseSRWLockExclusive(&typedLock);
                    }
                    // an Esc that ends the typing is held to its release (below), as one that closes the panel
                    if (input.data.keyboard.VKey == VK_ESCAPE) escapeHeld = true, escapeHeldSince = GetTickCount64();
                    return DefWindowProcW(hwnd, message, wp, lp);
                }
                if (panel && input.header.dwType == RIM_TYPEMOUSE) {
                    const RAWMOUSE& mouse = input.data.mouse;
                    if (!(mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) mouseDx += mouse.lLastX, mouseDy += mouse.lLastY;
                    else ++absoluteMoves;
                    ++rawMice;
                    if (mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) mouseDown = true;
                    if (mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_UP) mouseDown = false;
                    static constexpr USHORT kUp[] = {RI_MOUSE_LEFT_BUTTON_UP, RI_MOUSE_RIGHT_BUTTON_UP, RI_MOUSE_MIDDLE_BUTTON_UP,
                                                     RI_MOUSE_BUTTON_4_UP, RI_MOUSE_BUTTON_5_UP};
                    uint32_t give = 0;
                    for (uint32_t i = 0; i < 5; ++i)
                        if ((mouse.usButtonFlags & kUp[i]) && (rawUpOwed.load() & (1u << i))) give |= 1u << i;
                    if (give) {
                        rawUpOwed &= ~give;
                        return CallWindowProcW(windowChain.Next(), hwnd, message, wp, lp); // a release the game is owed
                    }
                    return DefWindowProcW(hwnd, message, wp, lp); // (raw input must still be cleaned up)
                }
                // a Menu* key on the keyboard: its press is the panel's (the release goes on, so no key stays down)
                if (panel && input.header.dwType == RIM_TYPEKEYBOARD && !(input.data.keyboard.Flags & RI_KEY_BREAK) &&
                    input.data.keyboard.VKey != VK_ESCAPE && PanelKeyGoingDown(input.data.keyboard.VKey))
                    return DefWindowProcW(hwnd, message, wp, lp);
                if (input.header.dwType == RIM_TYPEKEYBOARD && input.data.keyboard.VKey == VK_ESCAPE) {
                    const bool down = (input.data.keyboard.Flags & RI_KEY_BREAK) == 0;
                    if (down && !panel) return CallWindowProcW(windowChain.Next(), hwnd, message, wp, lp); // a new press after closing
                    if (down) escapePressed = true, escapeHeldSince = GetTickCount64();
                    escapeHeld = down;
                    return DefWindowProcW(hwnd, message, wp, lp);
                }
            }
        }
        if ((message == WM_KEYDOWN || message == WM_KEYUP || message == WM_SYSKEYDOWN || message == WM_SYSKEYUP) && wp == VK_ESCAPE) {
            const bool down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
            if (down && !panel) return CallWindowProcW(windowChain.Next(), hwnd, message, wp, lp);
            if (down) escapePressed = true, escapeHeldSince = GetTickCount64();
            escapeHeld = down;
            return 0;
        }
    }
    if (panel) {
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && PanelKeyGoingDown(int(wp))) return 0;
        uint32_t owed = 0;
        if (message == WM_LBUTTONUP) owed = 1;
        else if (message == WM_RBUTTONUP) owed = 2;
        else if (message == WM_MBUTTONUP) owed = 4;
        else if (message == WM_XBUTTONUP) owed = GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? 8 : 16;
        if (message == WM_LBUTTONUP) mouseDown = false;
        if (owed && (messageUpOwed.load() & owed)) {
            messageUpOwed &= ~owed;
            return CallWindowProcW(windowChain.Next(), hwnd, message, wp, lp);
        }
        switch (message) {
        case WM_LBUTTONDOWN: mouseDown = true; return 0;
        case WM_LBUTTONUP: mouseDown = false; return 0;
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
        case WM_XBUTTONDOWN: case WM_XBUTTONUP: case WM_XBUTTONDBLCLK:
        case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
            return 0;
        }
    }
    return CallWindowProcW(windowChain.Next(), hwnd, message, wp, lp);
}

LRESULT CALLBACK PanelWindowProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    return windowChain.Handle(hwnd, message, wp, lp, &PanelMessages);
}

HWND GameWindow() {
    struct Find {
        DWORD pid;
        HWND best;
        LONG area;
    } f{GetCurrentProcessId(), nullptr, 0};
    EnumWindows(
        [](HWND w, LPARAM p) -> BOOL {
            auto* f = reinterpret_cast<Find*>(p);
            DWORD pid = 0;
            GetWindowThreadProcessId(w, &pid);
            RECT r;
            if (pid == f->pid && IsWindowVisible(w) && GetClientRect(w, &r) && (r.right - r.left) * (r.bottom - r.top) > f->area) {
                f->area = (r.right - r.left) * (r.bottom - r.top);
                f->best = w;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&f));
    return f.best;
}

void RestoreWindowProc() {
    if (filteredWindow) RemovePropW(filteredWindow, kPanelOverMapProp);
    overMap = false;
    windowChain.Leave(); // (behind another mod's it stays, and Frame tries again)
    filteredWindow = windowChain.Window();
    escapeHeld = false;
}

// True when the mouse is the panel's.
bool TakeMouse(bool take) {
    if (take) {
        if (capture.load()) return true;
        HWND hwnd = GameWindow();
        if (!hwnd) return false;
        if (!windowChain.Join(hwnd)) return false;
        filteredWindow = hwnd;
        mouseDx = 0, mouseDy = 0;
        mouseDown = false;
        uint32_t held = 0;
        const int buttons[] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
        for (uint32_t i = 0; i < 5; ++i)
            if (GetAsyncKeyState(buttons[i]) & 0x8000) held |= 1u << i;
        rawUpOwed = held, messageUpOwed = held;
        escapePressed = false;
        capture = true;
        return true;
    }
    capture = false;
    if (!escapeHeld.load()) RestoreWindowProc(); // (else once the key is up: Frame)
    return false;
}

// While the panel is open its window procedure must stay in the chain. Another mod can take it away: the map mod's
// minimap hooks the window while Alt is held and, when Alt comes up (Alt+F7 opens this menu), puts the game's own back
// without looking whether it is still on top, which drops ours with it (no mouse, no Esc). Then ours goes back in.
void KeepMouse() {
    if (!windowChain.Keep()) return;
    static int told = 0;
    if (told++ < 3) Log("the menu's mouse and Esc were taken from it by another mod's window hook; taken back");
}

#ifdef DESHROUDED_DEV
// dev: a cursor without the mouse ("x y", UI units, in the file greeneye\deshrouded\cursor)
std::atomic<int> testCursorX{-1}, testCursorY{-1};
std::atomic<ULONGLONG> testCursorUntil{0};
std::atomic<int> testPress{0}; // frames it is pressed
#endif

// ---- words -----------------------------------------------------------------------------------------------------
std::atomic<int> forcedLanguage{-1}, detectedLanguage{-1};
ULONGLONG nextWords = 0;
std::string words[text::IdCount], subNames[2]; // (the game reads them while it draws: only written when one changes)

uint32_t Fnv1a32(const uint8_t* p, size_t n) {
    uint32_t h = 0x811c9dc5u;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 0x1000193u;
    return h;
}

// The game's text for a loca key in the bundle ("" when it has none).
std::string GameText(const uint8_t* bundle, int64_t at) {
    if (!loca || at < 0) return {};
    Text result = MakeText("");
    loca(&result, Fnv1a32(bundle + at, 16));
    if (!result.bytes || !result.length || result.length > 96) return {};
    return std::string(result.bytes, result.length);
}

void Set(std::string& word, const std::string& now) {
    if (word != now) word = now;
}
// Once a second: the game's language (it can change while the game runs) and the words in it.
void RefreshWords(const uint8_t* bundle) {
    const ULONGLONG now = GetTickCount64();
    if (now < nextWords) return;
    nextWords = now + 1000;
    text::Lang lang;
    if (text::Detect(GameText(bundle, legendaryAt), lang)) detectedLanguage = int(lang);
    const int forced = forcedLanguage.load();
    const int use = forced >= 0 ? forced : detectedLanguage.load() >= 0 ? detectedLanguage.load() : 0;
    for (int id = 0; id < text::IdCount; ++id) {
        std::string word;
        // the game's own word, unless the ini asks for another language than the game's
        if (forced < 0 || forced == detectedLanguage.load()) word = GameText(bundle, gameTextAt[id]);
        Set(words[id], word.empty() ? text::Get(text::Lang(use), text::Id(id)) : word);
    }
    Set(subNames[0], help::kSub + words[text::AlsoDeadly]), Set(subNames[1], help::kSub + words[text::CountEarlier]);
}

// ---- drawing ---------------------------------------------------------------------------------------------------
template <class T> T& Field(void* p, size_t n) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + n); }
uint64_t Pack(float x, float y) {
    float xy[] = {x, y};
    uint64_t value;
    memcpy(&value, xy, 8);
    return value;
}
struct Widget {
    alignas(16) uint8_t raw[0x80]{};
    void* handle() { return Field<void*>(raw, 8); }
};
#include "ui_frame.h"
// A positioned child of the current widget; its key says which piece it is in every pass (ui_frame.h).
struct Box {
    Widget widget;
    Box(uint64_t key, float x, float y, float w, float h) {
        begin(widget.raw, key);
        setSize(widget.handle(), Pack(w, h));
        Field<uint64_t>(widget.handle(), 0x70) = Pack(x, y);
#ifdef DESHROUDED_DEV
        CheckPlace(static_cast<float*>(static_cast<void*>(static_cast<uint8_t*>(widget.handle()) + 0x114)), x, y, w, h);
#endif
    }
    Box(Piece piece, float x, float y, float w, float h) : Box(Key(piece, x, y, w, h), x, y, w, h) {}
    ~Box() { end(widget.raw); }
};
// colour: 0xAABBGGRR
void Fill(Box& box, uint32_t colour) {
    uint32_t image = 0;
    struct Colour {
        uint32_t rgba;
        float brightness;
    } c{colour, 1};
    uint64_t packed;
    memcpy(&packed, &c, 8);
    drawImage(box.widget.raw, static_cast<float*>(static_cast<void*>(static_cast<uint8_t*>(box.widget.handle()) + 0x114)), &image, &packed);
}
void Rect(float x, float y, float w, float h, uint32_t colour) {
    Box box(kRect, x, y, w, h);
    Fill(box, colour);
}
// (the label reads "<" as markup: text between < > draws nothing)
void Line(const std::string& value, uint8_t* bundle, uint32_t colour, bool right = false) {
    const Text t = MakeText(value.c_str());
    alignas(16) uint8_t buffer[0x400]{};
    beginLabel(buffer, &t, bundle + styleAt, 0); // the style is only pointed at, never copied
    if (right)
        if (auto* handle = Field<uint8_t*>(buffer, 8)) Field<uint16_t>(handle, 0x6c) = 0x0203, Field<uint64_t>(handle, 0x90) = Pack(1.0f, 0.0f);
    buffer[0x3d] = 1;
    if (right) Field<uint16_t>(buffer, 0x38) = 0x0203, buffer[0x96] |= 1; // as the number beside the game's sliders
    Field<uint32_t>(buffer, 0xb0) = colour;
    Field<float>(buffer, 0xb4) = 1;
    buffer[0xd4] |= 1; // the color is set (without it the text comes in the style's own)
    Field<uint16_t>(buffer, 0x90) |= 0x40;
    Field<uint16_t>(buffer, 0x92) = 0;
    endLabel(buffer);
}
void LineAt(float x, float y, float w, float h, const std::string& value, uint8_t* bundle, uint32_t colour, bool right = false) {
    Box box(kText, x, y, w, h);
    Line(value, bundle, colour, right);
}

// ---- the rows ----------------------------------------------------------------------------------------------------
enum Row { RowEnabled, RowNoShroud, RowMapOnly, RowFog, RowMapShroud, RowUnlimited, RowDeadly, RowTravel, RowKeep, RowArea, RowEarlier, RowCount };
static_assert(int(help::RowCount) == int(RowCount) && int(help::Keep) == int(RowKeep) && int(help::Unlimited) == int(RowUnlimited));
constexpr text::Id kRowNames[RowCount] = {text::Deshrouded, text::NoShroud, text::MapOnly, text::ShroudFog, text::MapShroud, text::Unlimited, text::AlsoDeadly, text::FastTravel, text::KeepCleared, text::WholeArea, text::CountEarlier};
bool IsSwitch(int which) { return which != RowFog && which != RowMapShroud; }
bool& SwitchOf(Settings& s, int which) {
    return which == RowEnabled ? s.enabled : which == RowNoShroud ? s.noShroud : which == RowMapOnly ? s.mapOnly : which == RowUnlimited ? s.unlimited : which == RowTravel ? s.travel : which == RowKeep ? s.keepCleared : which == RowArea ? s.wholeArea : which == RowEarlier ? s.earlier : s.deadly;
}

// A setting that belongs to the one above it stands a little to the right.
const std::string& RowName(int which) { return which == RowDeadly ? subNames[0] : which == RowEarlier ? subNames[1] : words[kRowNames[which]]; }

// No Shroud at all sets the rows under it: they show what it makes of them and cannot be changed while it is on.
// Whole areas need the cleared Shroud kept, the same way. Which roots count belongs to Shroud Root Progress, and on someone
// else's world it is their choice.
bool Joined() { return server::state.load() != server::State::Here; }
bool Locked(const Settings& s, int which) {
    if (which == RowEarlier) return !s.wholeArea || Joined();
    return which == RowKeep ? s.wholeArea : s.noShroud && which > RowNoShroud && which != RowArea;
}
// The line under the rows: what this server leaves out of No Shroud at all (empty: nothing).
std::string ServerNote(const Settings& s) {
    if (!s.enabled || !s.noShroud || !R.hosting) return {};
    auto state = server::state.load();
#ifdef DESHROUDED_DEV
    { // note-silent.request in the mod's folder shows the note in any world (its look, without a server)
        static ULONGLONG next = 0;
        static bool show = false;
        if (GetTickCount64() >= next) {
            next = GetTickCount64() + 1000;
            char exe[MAX_PATH]{};
            GetModuleFileNameA(nullptr, exe, MAX_PATH);
            std::string path = exe;
            path = path.substr(0, path.find_last_of('\\') + 1) + "greeneye\\deshrouded\\note-silent.request";
            show = GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
        }
        if (show) state = server::State::Silent;
    }
#endif
    if (state == server::State::Silent) return words[text::ServerMissing];
    if (state == server::State::Answered && !server::Has(server::Time | server::Deadly | server::Travel | server::Build)) return words[text::ServerOff];
    return {};
}

// A slider row: its range, the setting it moves, the step a drag rounds to, and the value as shown.
struct SliderSpec {
    float low, high, round;
    float* value;
};
SliderSpec SliderOf(Settings& s, int which) { return {0.0f, 100.0f, 1.0f, which == RowMapShroud ? &s.mapShroud : &s.fog}; }
// Shroud Fog under 2% in tenths: fog thickens with distance, so 1% still hazes a long view (about half of 200 m seen
// through) and most of what can be seen changes between 0 and 1% (FWSWBN asked for 0.5%, 2026-12-12)
// (FogRound is in main.cpp, before the settings are read)
void ShowValue(char* out, size_t size, int, float value) {
    const float r = FogRound(value);
    if (r != floorf(r)) sprintf_s(out, size, "%.1f%%", r);
    else sprintf_s(out, size, "%.0f%%", r);
}
// The Shroud Fog bar is drawn on a square-root scale, so its low end (where the change shows) gets room: 1% at a tenth of
// the bar, 0.5% at 7%, 30% at 55%. The map's row stays straight.
float BarOf(int which, float value) { return which == RowMapShroud ? value / 100.0f : sqrtf(value < 0 ? 0 : value / 100.0f); }
float ValueOf(int which, float bar) { return which == RowMapShroud ? FogRound(bar * 100.0f) : FogRound(bar * bar * 100.0f); }

bool open = false;
bool devHold = false;       // dev: opened by menu-open.request, kept up without focus
ULONGLONG devRequestAt = 0; // dev: next look for the request files
int row = 0;           // the controller's marked row
bool padShown = false; // the controller is in use: its row is marked
int dragging = -1;     // the slider row the mouse holds
int explained = 0;     // the row the pane beside the rows is about: the last one pointed at
int alone = -1;        // the row whose change is to be seen in the world or on the map: only it is drawn, the rest would cover that
int justChanged = -1;  // set until aloneUntil by a controller's step
ULONGLONG aloneUntil = 0;
float screenWidth = 1920, screenHeight = 1080; // UI units
bool placeCursor = false;
bool mouseWas = false;
float cursorX = 0, cursorY = 0; // the panel's own cursor, UI units
Repeat repeatUp, repeatDown, repeatLeft, repeatRight;
bool toggleWas = false, openWas = false, closeWas = false, acceptWas = false;

float Clamp(float v, float low, float high) { return v < low ? low : v > high ? high : v; }
float RoundTo(float v, float step) { return floorf(v / step + 0.5f) * step; }

bool Same(const Settings& a, const Settings& b) {
    return a.enabled == b.enabled && a.fog == b.fog && a.unlimited == b.unlimited && a.deadly == b.deadly && a.travel == b.travel &&
           a.noShroud == b.noShroud && a.keepCleared == b.keepCleared && a.wholeArea == b.wholeArea && a.earlier == b.earlier && a.mapOnly == b.mapOnly && a.mapShroud == b.mapShroud;
}

// One controller step on a row.
void Step(Settings& s, int which, int direction) {
    if (Locked(s, which)) return;
    if (IsSwitch(which)) SwitchOf(s, which) = !SwitchOf(s, which);
    else {
        float& value = *SliderOf(s, which).value;
        if (which != RowMapShroud && (value < 1.0f - 0.05f || (value < 1.05f && direction < 0)))
            value = Clamp(FogRound(value + 0.1f * direction), 0.0f, 100.0f); // tenths under 1%
        else if (which != RowMapShroud && (value < 5.0f - 0.05f || (value < 5.05f && direction < 0)))
            value = Clamp(FogRound(value) + 1.0f * direction, 0.0f, 100.0f); // whole steps to 5%
        else
            value = Clamp(RoundTo(value, 5.0f) + 5.0f * direction, 0.0f, 100.0f);
    }
}

// The typed value field (see editRow): what has been typed, on the game thread.
std::string editText;
void EndEdit(Settings& s, bool set) {
    const int which = editRow.exchange(-1);
    if (set && which >= 0 && !IsSwitch(which) && !editText.empty() && editText != ".") {
        const float typed = Clamp(strtof(editText.c_str(), nullptr), 0.0f, 100.0f);
        *SliderOf(s, which).value = which == RowMapShroud ? floorf(typed + 0.5f) : FogRound(typed);
    }
    editText.clear();
}
// The window procedure's keys for the field, once a frame.
void TakeTyped(Settings& s) {
    std::string keysNow;
    AcquireSRWLockExclusive(&typedLock);
    keysNow.swap(typedKeys);
    ReleaseSRWLockExclusive(&typedLock);
    for (const char c : keysNow) {
        if (editRow.load() < 0) break;
        if (c == 27) EndEdit(s, false);
        else if (c == '\r') EndEdit(s, true);
        else if (c == '\b') { if (!editText.empty()) editText.pop_back(); }
        else if (c == 127) editText.clear();
        else if (editText.size() < 5 && (c != '.' || editText.find('.') == std::string::npos)) editText += c;
    }
    if (editRow.load() >= 0) inp::NoteTyping(); // every mod's keyboard hotkeys rest while the field has the keyboard
}
// After a panel's rows: a click on a slider's value (clicked, -1 for none) opens its field; any other click sets the
// open one.
void EditClicks(Settings& s, const bool pressed, const int clicked) {
    if (!pressed || (clicked >= 0 && clicked == editRow.load())) return;
    if (editRow.load() >= 0) EndEdit(s, true);
    if (clicked >= 0) editRow = clicked, dragging = -1;
}
// What a slider's value column shows: the typed text and a caret while it is the field.
std::string ValueText(int which, const char* number) {
    return which == editRow.load() ? editText + "_" : std::string(number);
}

constexpr uint32_t kBackground = 0xf0201711u, kAccent = 0xff68cce8u, kWhite = 0xffffffffu, kMuted = 0xffb0b0b0u, kTrack = 0xff40342cu,
                   kMark = 0x38ffffffu, kHover = 0x20ffffffu, kButton = 0xff40342cu, kButtonHover = 0xff5a4a3eu;

struct Pointer {
    bool have = false, down = false, pressed = false;
    bool gameCursor = false; // the game's own cursor is on screen (World Map): the game lights what it is over itself
    float x = -1, y = -1;
    bool In(float left, float top, float w, float h) const { return have && x >= left && x < left + w && y >= top && y < top + h; }
};

#include "explain.h"

// Draws the panel and takes the mouse's part in it. Sets close when Close was clicked.
void DrawPanel(uint8_t* bundle, Settings& s, const Pointer& pointer, bool& close) {
    constexpr float kWidth = kPanelWidth, kRowHeight = 50, kPad = 24, kValueX = 450, kBar = 200;
    const float height = PanelHeight();
    const float x = kPanelX, y = PanelTop();
    BeginRows(pointer);
    if (alone < 0) {
        Rect(x, y, kWidth, height, kBackground);
        Rect(x, y, kWidth, 3, kAccent);
        LineAt(x + kPad, y + 18, kWidth - 2 * kPad, 34, "DESHROUDED", bundle, kAccent);
    }
    char number[32];
    int clickedValue = -1; // a slider's value clicked: its typed field opens
    for (int i = 0; i < RowCount; ++i) {
        if (alone >= 0 && i != alone) continue;
        const float top = y + 62 + i * kRowHeight;
        const bool locked = Locked(s, i);
        PointedAt(i, pointer.In(x + 8, top, kWidth - 16, kRowHeight - 4));
        if (alone == i) Rect(x, top - 4, kWidth, kRowHeight + 4, kBackground);
        Settings fixed = Effective(s);
        Settings& v = locked ? fixed : s;
        const bool hover = !locked && pointer.In(x + 8, top, kWidth - 16, kRowHeight - 4);
        if (padShown && i == row) Rect(x + 8, top, kWidth - 16, kRowHeight - 4, kMark);
        else if (hover || dragging == i) Rect(x + 8, top, kWidth - 16, kRowHeight - 4, kHover);
        const bool lit = hover || dragging == i || (padShown && i == row);
        LineAt(x + kPad, top + 10, kValueX - kPad - 8, kRowHeight - 14, RowName(i), bundle, lit ? kWhite : kMuted);
        const float valueX = x + kValueX;
        if (IsSwitch(i)) {
            // a switch: its knob at the right when on
            bool& on = SwitchOf(v, i);
            const float w = 64, h = 26, sy = top + 10;
            Rect(valueX, sy, w, h, on ? kAccent : kTrack);
            Rect(on ? valueX + w - h + 3 : valueX + 3, sy + 3, h - 6, h - 6, kWhite);
            LineAt(valueX + w + 16, top + 10, 200, kRowHeight - 14, words[on ? text::On : text::Off], bundle, lit ? kWhite : kMuted);
            if (hover && pointer.pressed) on = !on;
        } else {
            const SliderSpec spec = SliderOf(v, i);
            const float low = spec.low, high = spec.high;
            float& value = *spec.value;
            if (hover && pointer.pressed && pointer.In(valueX - 10, top, kBar + 16, kRowHeight - 4)) dragging = i;
            if (hover && pointer.pressed && pointer.In(valueX + kBar + 6, top, kWidth - kValueX - kBar - 14, kRowHeight - 4)) clickedValue = i;
            if (dragging == i && pointer.have)
                value = Clamp(ValueOf(i, Clamp((pointer.x - valueX) / kBar, 0, 1)), low, high);
            const float fraction = Clamp(BarOf(i, value), 0, 1);
            Rect(valueX, top + 19, kBar, 8, kTrack);
            if (fraction > 0.004f) Rect(valueX, top + 19, kBar * fraction, 8, kAccent);
            Rect(valueX + kBar * fraction - 4, top + 12, 8, 22, lit ? kWhite : kMuted);
            ShowValue(number, sizeof(number), i, value);
            LineAt(valueX + kBar + 18, top + 10, kWidth - kValueX - kBar - kPad - 18, kRowHeight - 14, ValueText(i, number).c_str(), bundle,
                   lit || editRow.load() == i ? kWhite : kMuted);
        }
    }
    EditClicks(s, pointer.pressed, clickedValue);
    if (alone < 0) {
        LineAt(x + kPad, y + height - 94, kWidth - 2 * kPad, 30, ServerNote(s), bundle, kAccent);
        // Close, with the key that also closes
        const float bw = 190, bh = 40, bx = x + kWidth - kPad - bw, by = y + height - 56;
        const bool over = pointer.In(bx, by, bw, bh);
        Rect(bx, by, bw, bh, over ? kButtonHover : kButton);
        LineAt(bx + 18, by + 7, bw - 24, bh - 10, words[text::Close], bundle, over ? kWhite : kMuted);
        LineAt(x + kPad, by + 7, kWidth - bw - 3 * kPad, bh - 10, "Esc", bundle, kMuted);
        if (over && pointer.pressed) close = true;
        if (const float side = ExplainWidth()) {
            Rect(kExplainX, y, side, height, kBackground);
            Rect(kExplainX, y, side, 3, kAccent);
            Explain(bundle, s, kExplainX, y, side, height);
        }
    }
}

#include "native_panel.h"

// The layer and the parent widget close in their destructors, so a fault while drawing (caught by SafeDraw) never
// leaves them open: an open layer stops the game a few frames later.
struct Layer {
    alignas(16) uint8_t frame[0x400]{};
    explicit Layer(const Text* name, uint32_t order = 0x16) { beginLayer(frame, name, 1, order, -1, 0); }
    ~Layer() { endLayer(frame); }
};
struct Parent {
    Widget widget;
    explicit Parent(const Text* name) {
        named(widget.raw, name);
        opaque(widget.raw);
    }
    ~Parent() { end(widget.raw); }
};

// The panel's cursor, once a frame, and whether the mouse is down on it.
void MovePointer(Pointer& pointer, const float* screen) {
    RECT client{};
    const float scale = filteredWindow && GetClientRect(filteredWindow, &client) && client.right > 0 ? screen[2] / float(client.right) : 1.0f;
    const long dx = mouseDx.exchange(0), dy = mouseDy.exchange(0);
#ifdef DESHROUDED_DEV
    {
        static ULONGLONG nextMouseLog = 0;
        static long sumX = 0, sumY = 0;
        sumX += dx, sumY += dy;
        if (GetTickCount64() >= nextMouseLog) {
            nextMouseLog = GetTickCount64() + 1000;
            const auto current = filteredWindow ? reinterpret_cast<WNDPROC>(GetWindowLongPtrW(filteredWindow, GWLP_WNDPROC)) : nullptr;
            const bool ours = current == &PanelWindowProc;
            char owner[MAX_PATH] = "?";
            HMODULE module = nullptr;
            if (current && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                              reinterpret_cast<LPCSTR>(current), &module))
                GetModuleFileNameA(module, owner, MAX_PATH);
            if (!ours) Log("dev mouse: the window procedure is %p in %s (ours %p, previous %p)", reinterpret_cast<void*>(current), owner,
                           reinterpret_cast<void*>(&PanelWindowProc), reinterpret_cast<void*>(windowChain.Next()));
            Log("dev mouse: raw %d (absolute %d), moved %ld,%ld, cursor %.0f,%.0f, screen %.0f,%.0f %.0fx%.0f, scale %.3f, capture %d, hook ours %d, window %p",
                rawMice.exchange(0), absoluteMoves.exchange(0), sumX, sumY, cursorX, cursorY, screen[0], screen[1], screen[2], screen[3],
                scale, int(capture.load()), int(ours), static_cast<void*>(filteredWindow));
            sumX = sumY = 0;
        }
    }
#endif
    // Over the World Map the game draws its own cursor (the glove), which follows the Windows pointer and lights
    // what it is on: the panel then goes by that pointer and draws no arrow of its own, or the two drift apart
    // and the clicks land where the glove isn't (IsaacOscar, 1.0.3).
    // On the map, held 400 ms past the last frame that said so: with the map mod's Map Key open the screen check
    // flipped frame by frame, and each flip took the mark off the game's window and moved the game's cursor
    // between the panel and the mouse (both menus lit and fought, 2026-12-13)
    static uint64_t onMapTick = 0;
    static int flips = 0;
    const bool onMapNow = OnMap();
    if (onMapNow) onMapTick = GetTickCount64();
    const bool gameCursor = onMapNow || (onMapTick && GetTickCount64() - onMapTick < 400);
    static bool lastNow = false;
    if (onMapNow != lastNow) ++flips, lastNow = onMapNow;
#ifdef DESHROUDED_DEV
    static uint64_t flipLogT = 0;
    if (flips && GetTickCount64() - flipLogT > 2000) {
        flipLogT = GetTickCount64();
        Log("dev on-map check flipped %d times (screen %d tab %d)", flips, Screen(), MenuTab());
        flips = 0;
    }
#endif
    if (screen[2] > 4 && screen[3] > 4) { // (0 x 0 on the panel's first frame: no clamp then, or the cursor sticks at 0,0)
        POINT pt{};
        if (gameCursor && filteredWindow && client.right > 0 && client.bottom > 0 && GetCursorPos(&pt) && ScreenToClient(filteredWindow, &pt)) {
            cursorX = Clamp(screen[0] + float(pt.x) * screen[2] / float(client.right), screen[0], screen[0] + screen[2] - 4);
            cursorY = Clamp(screen[1] + float(pt.y) * screen[3] / float(client.bottom), screen[1], screen[1] + screen[3] - 4);
        } else {
            cursorX = Clamp(cursorX + float(dx) * scale, screen[0], screen[0] + screen[2] - 4);
            cursorY = Clamp(cursorY + float(dy) * scale, screen[1], screen[1] + screen[3] - 4);
        }
    }
    pointer.have = true;
    pointer.gameCursor = gameCursor;
    if (gameCursor && client.right > 0 && client.bottom > 0 && screen[2] > 4 && screen[3] > 4) {
        const float hx = kPanelX + kPanelWidth * 0.5f, hy = PanelTop() + 30.0f; // (the heading)
        parkedAt = MAKELPARAM(int((hx - screen[0]) * client.right / screen[2]), int((hy - screen[1]) * client.bottom / screen[3]));
        const float sx = client.right / screen[2], sy = client.bottom / screen[3];
        panelLeft = int((kPanelX - screen[0]) * sx), panelRight = int((kExplainX + ExplainWidth() - screen[0]) * sx); // (with the pane)
        panelTop = int((PanelTop() - screen[1]) * sy), panelBottom = int((PanelTop() + PanelHeight() - screen[1]) * sy);
    }
    // (the time it was last drawn there: a panel gone without taking it off doesn't hold the map)
    if (gameCursor && filteredWindow) SetPropW(filteredWindow, kPanelOverMapProp, reinterpret_cast<HANDLE>(uintptr_t(GetTickCount64() | 1)));
    if (gameCursor != overMap.load()) {
        overMap = gameCursor;
        if (filteredWindow) {
            if (!gameCursor) RemovePropW(filteredWindow, kPanelOverMapProp);
            // the game's last cursor spot moved off its window at once (not at the next move)
            POINT at{};
            if (gameCursor) PostMessageW(filteredWindow, WM_MOUSEMOVE, 0, parkedAt.load());
            else if (GetCursorPos(&at) && ScreenToClient(filteredWindow, &at))
                PostMessageW(filteredWindow, WM_MOUSEMOVE, 0, MAKELPARAM(at.x, at.y));
        }
    }
    pointer.x = cursorX, pointer.y = cursorY;
    pointer.down = mouseDown.load();
#ifdef DESHROUDED_DEV
    if (GetTickCount64() < testCursorUntil.load()) {
        cursorX = pointer.x = float(testCursorX.load()), cursorY = pointer.y = float(testCursorY.load());
        pointer.down = testPress.load() > 0; // (from the file only: the player's own clicks are for other windows)
        if (pointer.down) --testPress;
    }
    if (testSweep) { // a mouse that never rests; it presses nothing
        LARGE_INTEGER at, each;
        QueryPerformanceCounter(&at), QueryPerformanceFrequency(&each);
        const double t = double(at.QuadPart) / double(each.QuadPart);
        cursorX = pointer.x = float(480 + 420 * sin(t * 2.3)), cursorY = pointer.y = float(650 + 420 * sin(t * 3.7));
        pointer.down = false;
    }
#endif
    static float wasX = -1, wasY = -1;
    if (fabsf(cursorX - wasX) + fabsf(cursorY - wasY) > 3) padShown = false; // the mouse is in use again
    wasX = cursorX, wasY = cursorY;
    pointer.pressed = pointer.down && !mouseWas;
    mouseWas = pointer.down;
    if (pointer.pressed) padShown = false;
}

void Draw(Settings& s, bool& close) {
    auto* bundle = Field<uint8_t*>(*root, kBundle);
    if (!bundle) return;
    if (firstPass) RefreshWords(bundle);
    NewPage();
    static const Text name = MakeText("deshroudedMenu");
    Layer layer(&name);
    {
        Parent top(&name);
        Widget& parent = top.widget;
        if (parent.handle()) {
            const auto* screen = static_cast<const float*>(static_cast<void*>(static_cast<uint8_t*>(parent.handle()) + 0x114));
            if (screen[2] > 4 && screen[3] > 4) screenWidth = screen[2], screenHeight = screen[3];
            if (placeCursor && screen[3] > 4) cursorY = PanelTop() + 40, placeCursor = false; // (the size may only be known now)
#ifdef DESHROUDED_DEV
            testOriginX = screen[0], testOriginY = screen[1];
#endif
            // the panel's own cursor: the raw mouse moves it (one count = one pixel of the game's window)
            // (moved in a frame's first pass only, and a click is that pass's alone: ui_frame.h)
            static Pointer pointer;
            pointer.pressed = false;
            if (firstPass) MovePointer(pointer, screen);
#ifdef DESHROUDED_DEV
            if (testOwnDrawing) DrawPanel(bundle, s, pointer, close);
            else
#endif
            if (native::ready) native::DrawPanel(bundle, s, pointer, close);
            else DrawPanel(bundle, s, pointer, close);
            // the cursor, on top: a white arrow head with a dark edge
            if (!pointer.gameCursor) {
                // (its lines keep their keys while it moves)
                auto line = [](int i, float x, float y, float w, float h, uint32_t colour) {
                    Box box(Key(kCursor, float(i), 0, 0, 0), x, y, w, h);
                    Fill(box, colour);
                };
                for (int i = 0; i < 9; ++i) line(i, cursorX - 1, cursorY + i * 2.0f - 1, 4 + i * 1.6f + 2, 3, 0xff000000u);
                for (int i = 0; i < 9; ++i) line(9 + i, cursorX, cursorY + i * 2.0f, 4 + i * 1.6f, 2, kWhite);
            }
        }
    }
}

bool SafeDraw(Settings& s, bool& close) {
    __try {
        Draw(s, close);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// ---- the on/off message ------------------------------------------------------------------------------------------
// The key's answer on the screen, for three seconds: one centred line in a small box, in the colours and at the place
// of Embervale Teleport's notice (its popup.cpp). A new press replaces it. Only drawn: it takes no mouse, keys or focus.
namespace notice {
constexpr ULONGLONG kShowMs = 3000;
ULONGLONG until = 0;
bool turnedOn = false;
bool faulted = false;

void Show(bool on) {
    turnedOn = on;
    until = GetTickCount64() + kShowMs;
}

// About the line's width in the menu's style: Chinese, Japanese and Korean letters count two, Thai marks above or below
// a letter none. (The text is centred, so what this is off by is only margin.)
float WidthOf(const std::string& value) {
    int columns = 0;
    for (size_t i = 0; i < value.size();) {
        const uint8_t lead = uint8_t(value[i]);
        const size_t n = lead < 0x80 ? 1 : lead >= 0xf0 ? 4 : lead >= 0xe0 ? 3 : 2;
        uint32_t c = n == 1 ? lead : lead & (0x7f >> n);
        for (size_t k = 1; k < n && i + k < value.size(); ++k) c = (c << 6) | (uint8_t(value[i + k]) & 0x3f);
        const bool mark = c == 0x0e31 || (c >= 0x0e34 && c <= 0x0e3a) || (c >= 0x0e47 && c <= 0x0e4e);
        columns += mark ? 0 : c >= 0x1100 ? 2 : 1;
        i += n;
    }
    return float(columns) * 12.0f;
}

void Draw() {
    auto* bundle = Field<uint8_t*>(*root, kBundle);
    if (!bundle) return;
    if (firstPass) RefreshWords(bundle);
    if (!open) NewPage(); // (with the menu open its page goes on)
    const std::string& message = words[turnedOn ? text::TurnedOn : text::TurnedOff];
    static const Text name = MakeText("deshroudedNotice");
    Layer layer(&name, 0x19); // over the map mod's overlay and cards (0x16, 0x18): the key works on the World Map too
    Parent top(&name);
    if (!top.widget.handle()) return;
    const auto* screen = static_cast<const float*>(static_cast<void*>(static_cast<uint8_t*>(top.widget.handle()) + 0x114));
    // (one size for both messages: the longer one's)
    const float width = (std::max)(WidthOf(words[text::TurnedOn]), WidthOf(words[text::TurnedOff])) + 64.0f, left = (screen[2] - width) * 0.5f;
    if (left <= 0) return; // (no size yet on the first frame)
    Rect(left, 90, width, 60, 0xf0201711u);
    Rect(left, 90, width, 3, 0xff68cce8u);
    Box box(kText, left, 106, width, 30);
    const Text t = MakeText(message.c_str());
    alignas(16) uint8_t buffer[0x400]{};
    beginLabel(buffer, &t, bundle + styleAt, 0); // the style is only pointed at, never copied
    if (auto* handle = Field<uint8_t*>(buffer, 8)) Field<uint16_t>(handle, 0x6c) = native::Centre, Field<uint64_t>(handle, 0x90) = Pack(1.0f, 0.0f);
    buffer[0x3d] = 1;
    Field<uint32_t>(buffer, 0xb0) = 0xffffffffu;
    Field<float>(buffer, 0xb4) = 1;
    endLabel(buffer);
}

bool SafeDraw() {
    __try {
        Draw();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void Tick() {
    if (faulted || GetTickCount64() >= until || SafeDraw()) return;
    faulted = true;
    Log("the on/off message stopped after a fault while drawing; the on/off key goes on");
}
} // namespace notice

void Close() {
    open = false;
    dragging = -1;
    editRow = -1, editText.clear(); // (a typed value not yet set is dropped)
    padPanelUntil = 0;
    panelKeysUntil = 0;
    TakeMouse(false);
}

void Open() {
    // only from normal play or over the World Map (1.0.2 checked play only, so Alt+F7 did nothing on the map): any other
    // screen has the mouse and the keys itself
    if (!Playing() && !OnMap()) return;
    if (!TakeMouse(true)) {
        Log("the menu could not take the mouse (the game's window was not found)");
        return;
    }
    oneMenu.Opened(filteredWindow); // (The Worst Map Mod closes its own Settings once for it)
    open = true;
    mouseWas = true; // a button held now is not a click on the panel
    padShown = false;
    explained = RowEnabled, justChanged = -1;
    cursorX = kPanelX + 300, cursorY = PanelTop() + 40, placeCursor = true; // on the panel
    // the keys and buttons held right now are not presses for the panel
    repeatUp.was = repeatDown.was = repeatLeft.was = repeatRight.was = closeWas = acceptWas = true;
}

void DrawOrStop(Settings& s, bool& close) {
    if (SafeDraw(s, close)) return;
    faulted = true;
    close = true;
    Log("the menu stopped after a fault while drawing; the settings and the on/off key go on");
}

// In every in-game UI pass: a frame's first one takes the hotkeys and the panel's input, the others show the same again.
void Frame() {
    const ULONGLONG now = GetTickCount64();
    if (open && now - lastFrame.load() > 1000) Close(); // the UI pass was away (the game left play): not open any more
    lastFrame = now;
    static Settings s; // as of the frame's first pass, with what the panel changed
    if (!NextPass()) { // the frame's other passes show the same again (ui_frame.h)
        ModTick();
        bool close = false;
        if (open) DrawOrStop(s, close);
        if (close) Close();
        if (ready && !faulted.load() && root && *root) notice::Tick();
        return;
    }
    if (g_keysChanged.exchange(false)) LoadKeys();
    auto& controls=kiln_controls::link;
    if(controls.Poll("deshrouded")) {
        AcquireSRWLockShared(&g_settingsLock);
        Settings current=g_settings;
        ReleaseSRWLockShared(&g_settingsLock);
        bool dirty=false;
        dirty |= controls.Field(1,current.enabled);
        dirty |= controls.Field(2,current.unlimited);
        dirty |= controls.Field(3,current.deadly);
        dirty |= controls.Field(4,current.travel);
        dirty |= controls.Field(5,current.mapOnly);
        dirty |= controls.Field(6,current.fog,0,1000,10);
        dirty |= controls.Field(7,current.mapShroud,0,100);
        dirty |= controls.Field(8,current.noShroud);
        dirty |= controls.Field(9,current.keepCleared);
        dirty |= controls.Field(10,current.wholeArea);
        dirty |= controls.Field(11,current.earlier);
        current.fog=FogRound(current.fog);
        if(dirty) SaveSettings(current);
        controls.Key(0,fileToggle,keys.toggle);
        controls.Key(1,fileOpen,keys.open);
        openPad.Set(keys.open);
        togglePad.Set(keys.toggle);
        controls.Done();
    }
 // the ini was saved: its [Keys] may have changed
    if (root && *root) {
        uint8_t* bundle = nullptr;
        Peek(*root, kBundle, bundle);
        hudBundle.store(bundle, std::memory_order_relaxed);
    }
    ModTick(); // the settings into the game (main.cpp)
#ifdef DESHROUDED_DEV
    {
        // dev: "x y" (UI units) in greeneye\\deshrouded\\cursor is the cursor for the next three seconds
        static ULONGLONG nextLook = 0;
        if (now >= nextLook && !g_ini.empty()) {
            nextLook = now + 100;
            const std::wstring path = g_ini.substr(0, g_ini.rfind(L'\\') + 1) + L"cursor";
            FILE* f = nullptr;
            if (!_wfopen_s(&f, path.c_str(), L"r") && f) {
                int cx = -1, cy = -1, press = 0; // ("x y n": pressed for n frames)
                if (fscanf_s(f, "%d %d %d", &cx, &cy, &press) >= 2) testCursorX = cx, testCursorY = cy, testPress = press, testCursorUntil = now + 3000;
                fclose(f);
                DeleteFileW(path.c_str());
            }
            // dev: a language code in ui-lang, to look at the menu in it; auto: back
            const std::wstring say = g_ini.substr(0, g_ini.rfind(L'\\') + 1) + L"ui-lang";
            if (!_wfopen_s(&f, say.c_str(), L"r") && f) {
                char code[16]{};
                fscanf_s(f, "%15s", code, unsigned(sizeof(code)));
                fclose(f);
                DeleteFileW(say.c_str());
                forcedLanguage = text::ParseCode(code), nextWords = 0;
            }
            // dev: "every numbered sweep own" in ui-test (ui_frame.h); logs what was counted since the last one
            const std::wstring test = g_ini.substr(0, g_ini.rfind(L'\\') + 1) + L"ui-test";
            if (!_wfopen_s(&f, test.c_str(), L"r") && f) {
                int every = 0, numbered = 0, sweep = 0, own = 0;
                const bool four = fscanf_s(f, "%d %d %d %d", &every, &numbered, &sweep, &own) == 4;
                fclose(f);
                DeleteFileW(test.c_str());
                if (four) {
                    Log("dev: ui-test %d %d %d %d: passes %u, frames %u, pieces %u, misplaced %u in %u frames; open %d", testEveryPass, testNumbered,
                        testSweep, testOwnDrawing, testPasses, testFrames, testPieces, testWrong, testWrongFrames, open);
                    testEveryPass = every != 0, testNumbered = numbered != 0, testSweep = sweep != 0, testOwnDrawing = own != 0;
                    testPasses = testFrames = testPieces = testWrong = testWrongFrames = testWrongNow = 0;
                }
            }
        }
    }
#endif
    const bool focused = inp::GameHasFocus();
    // the game's chat or a text field, or a mod's text box, or the panel's own typed value
    const bool typing = Typing() || (open && editRow.load() >= 0);
    const inp::PadState pad = focused ? inp::ReadPad() : inp::PadState{};
    // (nothing while typing: F8 or a rebound Menu* letter typed in the chat is a letter)
    auto held = [&](const inp::Binding& b) { return focused && !typing && (KeysHeldLoose(b) || inp::PadHeld(b, pad)); };
    AcquireSRWLockShared(&g_settingsLock);
    s = g_settings;
    ReleaseSRWLockShared(&g_settingsLock);
    const bool earlier = s.earlier, joined = Joined();
    if (joined) s.earlier = server::Has(server::Earlier); // (as the host has it; this player's own setting stays)
    const Settings before = s;

    // an Esc press taken for the panel is given back to the game's window once it is up (or stuck: a missed release)
    if (!open && filteredWindow && (!escapeHeld.load() || now - escapeHeldSince.load() > 3000)) RestoreWindowProc();

    const bool playing = Playing();
    const bool canDraw = ready && !faulted.load() && root && *root;
    // Where the keys act: ToggleDeshrouded while playing (the panel is only ever open while playing), OpenMenu while playing
    // with the menu available, the Menu* keys in the panel; never while typing. The pad filter and the window procedure
    // keep a key from the game only there (the 250 ms lapse: the UI pass stopped, the game left play).
    const bool onMap = OnMap(); // (the menu opens over the World Map too: the map Shroud slider can be set while looking)
#ifdef DESHROUDED_DEV
    {
        static int lastScreen = -2, lastTab = -2;
        const int sc = Screen(), tb = MenuTab();
        if (sc != lastScreen || tb != lastTab) Log("dev: screen %d, menu tab %d, on the map %s", sc, tb, onMap ? "yes" : "no");
        lastScreen = sc, lastTab = tb;
    }
#endif
    const bool toggleHere = (playing || onMap) && !typing, openHere = (playing || onMap) && !typing && canDraw;
    toggleKeysUntil = toggleHere ? now + 250 : 0;
    openKeysUntil = openHere ? now + 250 : 0;
    // the keyboard: one action per key press, the most exact chord's (F7 toggles, Alt+F7 opens, F7 while sprinting toggles)
    const inp::Binding* actions[] = {&keys.toggle, &keys.open};
    presses.Update(actions, 2, focused);
    const int keyAction = typing ? -1 : presses.Pressed(actions, 2);
    // the controller: a chord's edge
    const bool togglePadDown = focused && inp::PadHeld(keys.toggle, pad), openPadDown = focused && inp::PadHeld(keys.open, pad);
    bool togglePressed = keyAction == 0 || (togglePadDown && !toggleWas);
#ifdef DESHROUDED_DEV
    {
        // dev: toggle.request in the mod's folder is a press of the on/off key, without focus
        static ULONGLONG nextToggleLook = 0;
        if (now >= nextToggleLook && !g_ini.empty()) {
            nextToggleLook = now + 250;
            if (DeleteFileW((g_ini.substr(0, g_ini.rfind(L'\\') + 1) + L"toggle.request").c_str())) togglePressed = true;
        }
    }
#endif
    const bool openPressed = keyAction == 1 || (openPadDown && !openWas);
    toggleWas = togglePadDown;
    openWas = openPadDown;
    const bool openDown = held(keys.open); // (below: while the opening chord is held, its buttons are not the panel's)
    if (togglePressed && toggleHere) {
        s.enabled = !s.enabled;
        notice::Show(s.enabled);
        song::Toggled(kiln_controls::assets);
    }
    if (openPressed && openHere) {
        if (open) Close();
        else Open();
    }
#ifdef DESHROUDED_DEV
    // dev: menu-open.request / menu-close.request in the mod's folder open and close the panel without keys or
    // focus (the MCP's screenshots), and a panel opened so stays up while the game is in the background
    if (now >= devRequestAt) {
        devRequestAt = now + 250;
        const std::wstring dir = g_ini.substr(0, g_ini.rfind(L'\\') + 1); // the mod's folder, as the dev cursor file
        if (!g_ini.empty() && DeleteFileW((dir + L"song-test.request").c_str())) song::Sing(dir); // (dev: plays the song now)
        if (!g_ini.empty() && GetFileAttributesW((dir + L"menu-open.request").c_str()) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileW((dir + L"menu-open.request").c_str());
            if (canDraw && (playing || onMap) && !open) {
                devHold = true;
                open = true; // (Open() takes the mouse, which needs focus)
                oneMenu.Opened(GameWindow());
                padShown = true;
                repeatUp.was = repeatDown.was = repeatLeft.was = repeatRight.was = closeWas = acceptWas = true;
                Log("dev: menu-open.request taken");
            }
        }
        if (!g_ini.empty() && GetFileAttributesW((dir + L"menu-close.request").c_str()) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileW((dir + L"menu-close.request").c_str());
            if (open) { devHold = false; open = false; Log("dev: menu-close.request taken"); }
        }
    }
    if (devHold && !open) devHold = false;
#endif
    // the game opened a screen of its own (the backpack, the map, a dialog): the panel gives way
    // (not on focus loss: Alt-Tab away and back finds the panel as it was; meanwhile it takes no input, see focused)
    // another mod's settings opened: this menu gives way
    if (open && oneMenu.OtherOpened()) {
        Log("the menu closed: another mod's settings opened");
        Close();
    }
    if (open && (!canDraw || !(playing || onMap))) Close();

    if (open && capture.load()) KeepMouse();
    panelKeysUntil = open && !typing ? now + 250 : 0; // (the window procedure keeps a Menu* key from the game only then)
    if (open) {
        padPanelUntil = now + 250;
        const bool chord = openDown; // while the opening chord is still held, its buttons are not the panel's
        const bool closeDown = held(keys.close);
        bool close = (closeDown && !closeWas) || escapePressed.exchange(false);
        closeWas = closeDown;
        const bool up = repeatUp.Update(!chord && held(keys.up), now), down = repeatDown.Update(!chord && held(keys.down), now);
        const bool left = repeatLeft.Update(!chord && held(keys.left), now), right = repeatRight.Update(!chord && held(keys.right), now);
        const bool acceptDown = focused && (pad.buttons & inp::kPadA) != 0; // A flips the switch
        const bool accept = acceptDown && !acceptWas;
        acceptWas = acceptDown;
#ifdef DESHROUDED_DEV
        if (up || down || left || right || accept)
            Log("dev: pad nav up %d down %d left %d right %d accept %d (shown %d, row %d, buttons %04x)", up, down, left, right, accept, padShown, row, pad.buttons);
#endif
        if (up || down || left || right || accept) {
            if (!padShown) padShown = true; // the first press only shows where the mark is
            else {
                if (up) row = (row + RowCount - 1) % RowCount;
                if (down) row = (row + 1) % RowCount;
                if (left) Step(s, row, -1);
                if (right) Step(s, row, +1);
                if (left || right) Changed(row);
                if (up || down) justChanged = -1; // (on to another row: all of them again)
                if (accept && IsSwitch(row)) Step(s, row, +1);
            }
        }
        TakeTyped(s); // the typed value field's keys
        DrawOrStop(s, close);
        if (close) Close();
    }
    if (canDraw) notice::Tick();
    if (!Same(before, s)) {
        Settings mine = s;
        if (joined) mine.earlier = earlier;
        SaveSettings(mine);
    }
}

std::atomic<bool> frameFaulted{false};
bool SafeFrame() {
    __try {
        Frame();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void PlayHook(void* self) {
    nextPlay(self);
    greeneye::Lease lease; // an older generation after a hot reload only calls on
    if (lease && !g_off.load(std::memory_order_relaxed) && !frameFaulted.load(std::memory_order_relaxed) && !SafeFrame()) {
        frameFaulted = true;
        TakeMouse(false);
        Log("the hotkeys and the menu stopped after a fault; the settings stay as the ini says");
    }
}

// Hot reload: the window procedure is this generation's code, so the game's window gets its own back now.
void Shutdown() {
    Close();
    capture = false;
    RestoreWindowProc();
}

template <class T> void Take(T& out, uint8_t* at) { out = reinterpret_cast<T>(at); }

// The hotkeys always; the panel when everything it draws with is found (all from the layout table).
bool Init(const GreeneyeHost* host) {
    uint8_t* play = R.hotkeys ? R.play : nullptr; // doPlayStateUi
    if (!play) {
        Log("the in-game UI pass, the UI root or the HUD screen was not found in this game version; no hotkeys and no menu (the ini still works)");
        return false;
    }
    kUiScreen = R.uiScreen;
    kTextInputFlag = R.typing ? R.textInput : 0;
    kBundle = R.rootBundle;
    const bool ok = R.menu;
    Take(begin, R.uiBegin), Take(end, R.uiEnd), Take(setSize, R.uiSetSize), Take(beginLayer, R.uiBeginLayer), Take(endLayer, R.uiEndLayer);
    Take(named, R.uiNamed), Take(opaque, R.uiOpaque), Take(beginLabel, R.uiBeginLabel), Take(endLabel, R.uiEndLabel), Take(drawImage, R.uiDraw);
    root = R.root;
    styleAt = ok ? int64_t(R.styleDefault) : -1;
    screenPlaying = R.screenPlaying;
    // Optional: the game's own words. Without them the menu uses its own table (English until the ini says otherwise).
    for (int64_t& at : gameTextAt) at = -1;
    if (R.words) {
        Take(loca, R.uiLoca);
        legendaryAt = int64_t(R.wordLegendary);
        gameTextAt[text::On] = int64_t(R.wordOn);
        gameTextAt[text::Off] = int64_t(R.wordOff);
        gameTextAt[text::Close] = int64_t(R.wordClose);
    }
    if (!g_ini.empty()) {
        wchar_t value[32]{};
        GetPrivateProfileStringW(L"Menu", L"Language", L"auto", value, 32, g_ini.c_str());
        std::string code8;
        for (const wchar_t* c = value; *c; ++c) code8 += *c < 128 ? char(*c) : '?';
        forcedLanguage = text::ParseCode(code8);
    }
    for (int id = 0; id < text::IdCount; ++id) words[id] = text::Get(text::Lang::en, text::Id(id));
    LoadKeys();
    if (ok) native::Init(); // optional: without it the panel draws itself
    ready = ok;
    if (!ok)
        Log("the menu's parts were not all found in this game build (root %p, style %lld); the on/off key still works", root, styleAt);
    nextPlay = reinterpret_cast<PlayFn>(host->hook(play, reinterpret_cast<void*>(&PlayHook), 18, nullptr, 0));
    if (!nextPlay) {
        Log("could not hook the in-game UI pass; no hotkeys and no menu (the ini still works)");
        return false;
    }
    if (R.infinity && R.uiBeginLabel) {
        // 17 bytes: mov [rsp+8], rbx / mov [rsp+0x10], rsi / mov [rsp+0x18], rdi / push r14
        nextLabel = reinterpret_cast<LabelFn>(host->hook(R.uiBeginLabel, reinterpret_cast<void*>(&LabelHook), 17, nullptr, 0));
        if (!nextLabel) Log("could not hook the game's label call; the Shroud timer shows its time as usual");
    }
    if (!inp::InstallPadFilter(host, &PadFilter)) Log("XInput is not as expected; the game also sees the controller's Deshrouded buttons");
    Log("%s turns Deshrouded on or off, %s opens the menu%s (style +0x%llx, play screen %d, map screen %d, menu tab at +0x%llx, game words %s)",
        inp::BindingToText(keys.toggle).c_str(), inp::BindingToText(keys.open).c_str(), ok ? "" : " (menu unavailable)", styleAt,
        screenPlaying, R.screenMap, R.maptab ? (unsigned long long)R.menuTab : 0ull, loca ? "yes" : "no");
    return true;
}

} // namespace menu
