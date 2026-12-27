// The pane beside the settings: the name of the one pointed at, what each of its choices does with the one that is set marked,
// its value now and the usual one. As in Auto Loot, Radiance and Air Time. Included inside menu.h's namespace, before DrawPanel.

// Where the panel and the pane are, in UI units: together they end where The Worst Map Mod's Map Key begins (1426), as the menu
// opens over the World Map too.
constexpr float kPanelX = 40, kPanelWidth = 884, kExplainX = kPanelX + kPanelWidth + 12;
constexpr float kRowsTop = 102, kRowStep = 69;
constexpr float PanelHeight() { return kRowsTop + float(RowCount) * kRowStep + 150; }
static_assert(kExplainX + help::kPaneWidth <= 1426 && PanelHeight() == help::kPaneHeight);
float PanelTop() { return Clamp(screenHeight - PanelHeight() - 24, 8, 230); } // below the game's status list where there is room
// The pane's width; 0: no room for it.
float ExplainWidth() {
    const float w = Clamp(screenWidth - kExplainX - 8, 0, help::kPaneWidth);
    return w < 400 ? 0 : w;
}

// How much fog there is, in the world or on the map, is looked at there, and the window would cover it: while a slider is held,
// and for a moment after a step with the controller, only its row stays, where it was. Decided once a frame.
void Changed(int which) {
    if (!IsSwitch(which) && !Locked(g_settings, which)) justChanged = which, aloneUntil = GetTickCount64() + 1500;
}
void BeginRows(const Pointer& pointer) {
    if (!pointer.down) dragging = -1;
    if (!firstPass) return;
    if (GetTickCount64() >= aloneUntil) justChanged = -1;
    alone = dragging >= 0 ? dragging : justChanged;
}
void PointedAt(int which, bool hover) { // the pane follows the mouse, or the controller's mark
    if (dragging >= 0 ? which == dragging : padShown ? which == row : hover) explained = which;
}

std::string Shown(Settings s, int which) { // a row's value in words
    if (IsSwitch(which)) return words[SwitchOf(s, which) ? text::On : text::Off];
    char number[32];
    ShowValue(number, sizeof(number), which, *SliderOf(s, which).value);
    return number;
}

void Explain(uint8_t* bundle, const Settings& s, float x, float y, float w, float h) {
    constexpr uint32_t kBody = 0xffe1d8cfu, kRule = 0x907ab4d4u;
    const int which = explained;
    const bool locked = Locked(s, which);
    Settings now = locked ? Effective(s) : s;
    const char set = !IsSwitch(which) ? 0 : SwitchOf(now, which) ? '+' : '-';
    // the on/off key as it is bound: the controller's while the controller is in use
    std::string key;
    if (which == RowEnabled) {
        inp::Binding b = keys.toggle; // one key, or one button with what is held to it
        const bool pad = b.padCount && (padShown || !b.keyCount);
        b.keyCount = pad ? 0 : (std::min)(b.keyCount, 1), b.padCount = pad ? 1 : 0;
        if (!b.Unbound()) key = inp::BindingToText(b);
        if (const size_t at = key.find("Pad:"); at != std::string::npos) key = key.substr(at + 4);
        key = key.substr(0, key.find(',')); // (", NoPad")
    }
    const float left = x + help::kPad, width = w - 2 * help::kPad;
    float at = y + help::kTop;
    auto paragraph = [&](const std::string& value, uint32_t colour, float indent = 0) {
        int line = 0;
        at += choices::kEach * float(wrap::Lines(value, width - indent, [&](const std::string& part) {
            LineAt(left + indent, at + choices::kEach * float(line++), width - indent, 28, part, bundle, colour);
        }));
    };
    paragraph(words[kRowNames[which]], kAccent);
    at += 12;
    Rect(left, at, width, 1, kRule);
    at += 22 - choices::kGap;
    const float foot = y + h - help::kFoot;
    help::ForEach(which, locked, Joined(), words, key, [&](const choices::Part& p) {
        if (at + choices::kGap + choices::Tall(p, width) > foot - 20 - 10) return; // no room left
        at += choices::kGap;
        if (!p.mark) return paragraph(p.text, kBody);
        const float top = at;
        const bool is = p.mark == set;
        paragraph(words[p.mark == '+' ? text::On : text::Off], is ? kAccent : kWhite, choices::kIndent);
        paragraph(p.text, kBody, choices::kIndent);
        if (is) Rect(left, top + 2, 3, at - top - 8, kAccent);
    });
    Rect(left, foot - 20, width, 1, kRule);
    LineAt(left, foot, width * 0.6f, 28, words[text::Current], bundle, kBody);
    LineAt(left, foot + 42, width * 0.6f, 28, words[text::Default], bundle, kBody);
    LineAt(left + width * 0.5f, foot, width * 0.5f, 28, Shown(now, which), bundle, kWhite, true);
    LineAt(left + width * 0.5f, foot + 42, width * 0.5f, 28, Shown(Settings{}, which), bundle, kWhite, true);
}
