// The Deshrouded menu drawn with the game's own Settings pieces. Included inside menu.h's namespace, after DrawPanel.
//
// The rows are the game's own settings widgets, the ones its Settings screen uses (Auto Loot's panel calls the same
// two): doSettingOptionWidget<bool> for a "< On >" row and doSettingSlider for a slider row (label, track, knob), with
// the value printed the way the Settings screen prints it. Around them: the game's fancy box (background shape and
// frame), its menu heading style, a separator line, its highlight gradient for the hovered or marked row and its
// small menu button for Close. Every asset is found by name in the UI bundle (reflect.h), the two widget functions by
// signature.
//
// The game's own mouse never reaches these widgets (the panel keeps the camera still by taking the raw mouse), so the
// widgets only draw: what the panel's cursor or the D-pad does is worked out here, and each widget is handed the
// value to show. The option and slider settings structs are not in the game's reflection; their layout is Auto
// Loot's, checked against build 26320373 and later. If either function is missing the panel falls back to
// DrawPanel above.
namespace native {

using SliderFn = uint64_t (*)(void* config, float* value, int* state);
using OptionFn = bool (*)(void* desc, uint8_t* value);
using NineSliceFn = void (*)(void* widget, const float* rect, const void* ref, const float* borders, uint64_t colour);
using UiCtxFn = void* (*)();
using ImageFn = uint32_t* (*)(void* ctx, void* tmp, const void* ref);
using FancyBoxFn = void (*)(void* widget, const void* params);
using ButtonFn = bool (*)(void* button, const void* label);

SliderFn slider{};
OptionFn option{};
NineSliceFn nineSlice{};
UiCtxFn uiCtx{};
ImageFn image{};
FancyBoxFn fancyBox{}; // the framed box the game's dialogs sit in (Find's search dialog is one)
ButtonFn doButton{};     // the dialogs' stone button (doButton)
bool ready = false;

// UI bundle fields, by name
struct Assets {
    int64_t boxBackground = -1, boxFrame = -1, boxFrameColour = -1, boxBackgroundColour = -1;
    int64_t heading = -1, buttonBackground = -1, buttonGlow = -1, buttonOrnament = -1, buttonOrnamentTint = -1, buttonLabel = -1;
    int64_t highlightColour = -1, gradient = -1, separator = -1, nineSliceBorder = -1;
    int64_t rowBackground = -1, rowColour = -1, outline = -1;
} at;

// Settings structs of the two widgets (Auto Loot's panel.cpp has the full field notes).
constexpr size_t kSliderLabel = 0x00, kSliderMin = 0x30, kSliderMax = 0x34, kSliderInteractive = 0x38, kSliderFlag = 0x3d,
                 kSliderSteps = 0x40, kSliderWidth = 0x44, kSliderValueFormat = 0x4c, kSliderValueText = 0x58;
constexpr size_t kOptionChoice = 0x30, kOptionChoiceLabel = 0x08, kOptionCount = 0xc00, kOptionLabel = 0xc08, kOptionArrows = 0xc3a,
                 kOptionInteractive = 0xc3c, kOptionTakeFocus = 0xc3d;

// The settings rows' key-hint list (*(G + 0xd0) + list, its count byte 16 entries on: 0x480, 0x500 since 2026-12-01): a hovered settings row adds an
// entry there that only menu screens empty; with no hint bar on the play screen it would fill up (16) and stop the
// game, so the panel takes its rows' entries out again. The panel writes that count byte, so both places are read
// from the game's code (0x32e30 / 0x332b0 on 2026-11-04, 0x18 lower in October) and must agree, or the game's
// rows are not used.
size_t kHintList = 0, kHintCount = 0; // from the layout table (both read from the game's code and checked against each other)
uint8_t* HintCount() {
    uint8_t* ui = nullptr;
    void* first = nullptr;
    if (!kHintList || !root || !*root || !Peek(*root, R.rootOwner, ui) || !ui || !Peek(ui, 0, first) || !first) return nullptr;
    uint8_t count = 0;
    return Peek(ui, kHintList + kHintCount, count) && count <= 16 ? ui + kHintList + kHintCount : nullptr;
}

alignas(16) uint8_t switchRows[RowCount][0xd00];
alignas(16) uint8_t sliderRows[RowCount][0x100];

uint64_t Colour(uint32_t rgba, float brightness = 1.0f) {
    struct {
        uint32_t rgba;
        float brightness;
    } c{rgba, brightness};
    uint64_t packed;
    memcpy(&packed, &c, 8);
    return packed;
}
uint64_t UiColour(const uint8_t* bundle, int64_t field, float alpha = 1.0f) {
    uint32_t rgba = 0xffffffffu;
    float intensity = 1.0f;
    if (field >= 0) memcpy(&rgba, bundle + field, 4), memcpy(&intensity, bundle + field + 4, 4);
    if (alpha < 1.0f) rgba = (rgba & 0x00ffffffu) | uint32_t((rgba >> 24) * Clamp(alpha, 0, 1) + 0.5f) << 24;
    return Colour(rgba, intensity);
}
const float* RectOf(Box& box) { return static_cast<const float*>(static_cast<void*>(static_cast<uint8_t*>(box.widget.handle()) + 0x114)); }

void Slice(float x, float y, float w, float h, const uint8_t* bundle, int64_t texture, uint64_t colour, float scale = 1.0f) {
    if (texture < 0) return;
    Box box(kSlice, x, y, w, h);
    float borders[4];
    memcpy(borders, bundle + texture + at.nineSliceBorder, sizeof(borders));
    for (float& b : borders) b = Clamp(b * scale, 0, (w < h ? w : h) * 0.5f);
    nineSlice(box.widget.raw, RectOf(box), bundle + texture, borders, colour);
}
void Picture(float x, float y, float w, float h, const uint8_t* bundle, int64_t texture, uint64_t colour) {
    if (texture < 0) return;
    Box box(kPicture, x, y, w, h);
    alignas(16) uint8_t tmp[16];
    drawImage(box.widget.raw, RectOf(box), image(uiCtx(), tmp, bundle + texture), &colour);
}
// Text in one of the game's styles, in that style's colour; centred inside the box with centre.
enum Align : uint16_t { Left = 0x0201, Centre = 0x0202, Right = 0x0203 };
void Styled(float x, float y, float w, float h, const std::string& value, uint8_t* bundle, int64_t style, Align align = Left,
            float alpha = 1.0f) {
    Box box(kText, x, y, w, h);
    const Text t = MakeText(value.c_str());
    alignas(16) uint8_t buffer[0x400]{};
    beginLabel(buffer, &t, bundle + style, 0); // the style is only pointed at, never copied
    if (align != Left)
        if (auto* handle = Field<uint8_t*>(buffer, 8)) Field<uint16_t>(handle, 0x6c) = align, Field<uint64_t>(handle, 0x90) = Pack(1.0f, 0.0f);
    buffer[0x3d] = 1;
    uint32_t rgba = 0xffffffffu;
    memcpy(&rgba, bundle + style + R.styleColour, 4); // UiCharacterStyle.color
    Field<uint32_t>(buffer, 0xb0) = rgba;
    Field<float>(buffer, 0xb4) = alpha;
    endLabel(buffer);
}
// A slider's value as the Settings screen prints it (bold, right aligned in its column).
void Value(float x, float y, float w, float h, const char* utf8, uint8_t* bundle) {
    Box box(kText, x, y, w, h);
    const Text t = MakeText(utf8);
    alignas(16) uint8_t label[0x400]{};
    beginLabel(label, &t, bundle + styleAt, 3);
    if (uint8_t* handle = Field<uint8_t*>(label, 8)) Field<uint16_t>(handle, 0x6c) = 0x0203, Field<uint64_t>(handle, 0x90) = Pack(1.0f, 0.0f);
    label[0x3d] = 1;
    Field<uint16_t>(label, 0x38) = 0x203;
    Field<uint16_t>(label, 0x90) |= 0x42;
    Field<uint16_t>(label, 0x92) = 0;
    label[0x96] |= 1;
    Field<uint64_t>(label, 0xb0) = 0;
    label[0xd4] |= 1;
    endLabel(label);
}

void SetText(uint8_t* where, const std::string& value) {
    const Text t = MakeText(value.c_str());
    memcpy(where, &t, sizeof(t));
}
// An option row with two choices (a bool row): first at value 0, second at 1.

void OptionRow(uint8_t* desc, const std::string& label, const std::string& first, const std::string& second) {
    memset(desc, 0, 0xd00);
    *reinterpret_cast<uint32_t*>(desc + 0) = 0;
    SetText(desc + kOptionChoiceLabel, first);
    *reinterpret_cast<uint32_t*>(desc + kOptionChoice) = 1;
    SetText(desc + kOptionChoice + kOptionChoiceLabel, second);
    desc[kOptionCount] = 2;
    SetText(desc + kOptionLabel, label);
    desc[kOptionArrows] = 1;
    desc[kOptionInteractive] = 1;
}

// The panel's geometry, as Auto Loot's: rows 600 wide, the Settings screen's slider track from the selectors'
// arrows (half way) to 0.84 of the row, the value in the column after it. doSettingSlider's track starts 1.3 units
// into its box and stops 51.5 short of the row's end (measured in game).
// (where the panel is and how tall: explain.h, with the pane beside it)
// The game's rows are 67 tall whatever box they get (measured in game, 2026-12-23): closer together they lie over each other.
constexpr float kWidth = kPanelWidth, kRowX = 52, kRowW = kWidth - 2 * kRowX, kRow = kRowStep - 2, kGap = 2, kTitle = kRowsTop;
constexpr float kTextDown = 8, kTextH = 50; // what is printed into a row, level with the row's name
// With a value to print (format 2: the text at +0x58) the slider keeps a 110 unit value column inside its track
// widget, before the widget's 51.5 unit end gap, all in the row's one band (measured in game). The track widget is the
// row's width times the factor, at the row's right end. The column is reserved with a blank and the number printed
// into it here (the slider's own value label drew a leading 3 as a box).
constexpr float kStartInset = 1.3f, kValueCol = 110.0f, kEndGap = 51.5f, kTrackStart = 0.45f;
constexpr float kSliderW = kRowW;
const float kSliderFactor = 1.0f - (kTrackStart * kRowW - kStartInset) / kRowW;

// The slider's "print the text at +0x58" value format: 2 up to the 11-04 build, 1 since the 2026-12-01 patch (it dropped
// format 1, an image, and every format after it moved down one; 2 is now "the value rounded", which printed 3, 155 and 2
// next to the panel's own 300%, 155 m and 1.5 m). Read from doSettingSlider's switch on +0x4c at Init: the case that
// loads the text (movups xmm0, [r14+0x58]) right after the switch's jmp rcx; its number is its table index plus the
// bias the switch takes off first (add eax, -2 / dec eax).
uint32_t textFormat = 0; // from the layout table (the slider's own switch)

void SliderRow(uint8_t* config, const std::string& label, float low, float high, const char* value) {
    memset(config, 0, 0x100);
    SetText(config + kSliderLabel, label);
    *reinterpret_cast<float*>(config + kSliderMin) = low;
    *reinterpret_cast<float*>(config + kSliderMax) = high;
    config[kSliderInteractive] = 1;
    config[kSliderFlag] = 1;
    *reinterpret_cast<uint32_t*>(config + kSliderSteps) = 1; // one step: smooth (even steps keep at most 16 marks)
    *reinterpret_cast<float*>(config + kSliderWidth) = kSliderFactor;
    *reinterpret_cast<uint32_t*>(config + kSliderValueFormat) = textFormat;
    SetText(config + kSliderValueText, ""); // empty: the column stays, its label draws nothing (a blank drew a box)
    (void)value;
}

// The frame the game's dialogs use (style 8 of its fancy box: the full frame with its corner rings over the patterned
// background), drawn by the game's own function as the text dialog does.
void Framed(float x, float y, float w, float h, uint8_t* bundle) {
    if (!fancyBox) {
        Slice(x, y, w, h, bundle, at.boxBackground, UiColour(bundle, at.boxBackgroundColour));
        Slice(x, y, w, h, bundle, at.boxFrame, UiColour(bundle, at.boxFrameColour));
        return;
    }
    Box box(kFrame, x, y, w, h);
    alignas(16) uint8_t params[0xc0]{};
    *reinterpret_cast<uint32_t*>(params) = 8;
    *reinterpret_cast<float*>(params + 4) = 1.0f;
    fancyBox(box.widget.raw, params);
}

// Draws the panel and takes the mouse's part in it. Sets close when Close was clicked.
void DrawPanel(uint8_t* bundle, Settings& s, const Pointer& pointer, bool& close) {
    const float height = PanelHeight();
    const float x = kPanelX, y = PanelTop();
    BeginRows(pointer);
    {
        // The game keeps a focus of its own and lights the row that has it, whatever the panel's cursor is on; it also moves
        // with the arrow keys, and stays (two rows lit at once, 2026-12-26). So an empty row that can't light takes it in every
        // pass, before the real rows look at it: only the panel's own hover and pad mark show. The frame covers it; with one
        // row left on the screen it lies under that one.
        static alignas(16) uint8_t sink[0xd00];
        OptionRow(sink, std::string(), std::string(), std::string());
        sink[kOptionArrows] = 0, sink[kOptionInteractive] = 0, sink[kOptionTakeFocus] = 1;
        uint8_t value = 0;
        Box box(kWidget, x + (alone < 0 ? 40 : kRowX + 100), y + (alone < 0 ? 40 : kTitle + float(alone) * (kRow + kGap)) + 0.5f, 4, 4);
        option(sink, &value);
    }
    if (alone < 0) {
        Framed(x, y, kWidth, height, bundle);
        Styled(x + 32, y + 46, kWidth - 64, 40, "DESHROUDED", bundle, at.heading, Centre);
    }
    uint8_t* hints = HintCount();
    if (hints && *hints >= 8) *hints = 0; // left over (any source): dropped once half full
    const uint8_t hintsBefore = hints ? *hints : 0;
    char number[32];
    int clickedValue = -1; // a slider's value clicked: its typed field opens
    for (int i = 0; i < RowCount; ++i) {
        if (alone >= 0 && i != alone) continue;
        const float top = y + kTitle + i * (kRow + kGap), rowX = x + kRowX;
        // (each row's hover and click reach half way across the gaps around it: in the gap no row lit, and the light
        // blinked off and on crossing rows over the map, 2026-12-13)
        const bool locked = Locked(s, i); // (No Shroud at all decides it: shown as it makes it, not changed)
        Settings fixed = Effective(s);
        Settings& v = locked ? fixed : s;
        const bool over = pointer.In(rowX, top - kGap * 0.5f, kRowW, kRow + kGap), hover = !locked && over;
        PointedAt(i, over); // (also a row that can't be changed now: the pane says why)
        // The highlight is drawn on every row, clear where nothing is lit: the game places the panel's pieces by their
        // order, and one appearing or going (the light moving between rows) shifted every piece after it for a frame, the
        // rows a slot down, Close in a corner, the sliders as bare numbers (the flicker and the mark in the screen's top
        // left corner, 2026-12-13). The same for every other piece shown only at times.
        const bool lit = (padShown && i == row) || hover || dragging == i;
        Picture(rowX, top, kRowW, kRow, bundle, at.gradient,
                UiColour(bundle, at.highlightColour, !lit ? 0.0f : padShown && i == row ? 0.9f : 0.6f));
        const bool clickValue = hover && pointer.pressed && pointer.In(rowX + kRowW * 0.47f, top - kGap * 0.5f, kRowW * 0.53f, kRow + kGap);
        if (IsSwitch(i)) {
            bool& on = SwitchOf(v, i);
            uint8_t* desc = switchRows[i];
            // the game's own order, Off then On, with the one in use chosen: its arrow then points at the other (Off ›, ‹ On)
            OptionRow(desc, RowName(i), words[text::Off], words[text::On]);
            desc[kOptionInteractive] = locked ? 0 : 1;
            if (clickValue) on = !on;
            uint8_t value = on ? 1 : 0;
            Box box(kWidget, rowX, top, kRowW, kRow);
            option(desc, &value);
        } else {
            const SliderSpec spec = SliderOf(v, i);
            const float low = spec.low, high = spec.high;
            float& value = *spec.value;
            const float left = rowX + kRowW * (1.0f - kSliderFactor) + kStartInset, right = rowX + kRowW - kEndGap - kValueCol - 3.0f;
            const float column = rowX + kRowW - kEndGap - kValueCol; // the value's column (click it to type a value)
            if (hover && pointer.pressed && pointer.In(left - 10, top, right - left + 16, kRow)) dragging = i;
            if (hover && pointer.pressed && pointer.In(right + 6, top, rowX + kRowW - right - 6, kRow)) clickedValue = i;
            if (dragging == i && pointer.have && right > left)
                value = Clamp(ValueOf(i, Clamp((pointer.x - left) / (right - left), 0, 1)), low, high);
            uint8_t* config = sliderRows[i];
            ShowValue(number, sizeof(number), i, value);
            // the game's slider gets the bar position (0..1): the fog row's bar is on BarOf's square-root scale
            SliderRow(config, RowName(i), 0.0f, 1.0f, number);
            config[kSliderInteractive] = locked ? 0 : 1;
            float shown = Clamp(BarOf(i, value), 0, 1);
            int state = 0;
            {
                Box box(kWidget, rowX, top, kSliderW, kRow);
                slider(config, &shown, &state);
            }
            { // the field: a dark box with a light line under it, as a text box (the highlight was too bright); clear when not typing
                const bool field = editRow.load() == i;
                Rect(column - 8, top + 7, kValueCol + 16, kRow - 14, field ? 0xf00c0907u : 0x000c0907u);
                Rect(column - 8, top + kRow - 9, kValueCol + 16, 2, field ? 0xffd8d0c0u : 0x00d8d0c0u);
            }
            Styled(column, top + kTextDown, kValueCol, kTextH, ValueText(i, number), bundle, styleAt, Right);
            // locked: dimmed by a veil in the panel's colour (the label keeps its style's colour whatever it is given,
            // seen 2026-12-16); always drawn, clear when not locked
            Rect(column - 8, top + 7, kValueCol + 16, kRow - 14, locked ? 0xa0402a28u : 0x00402a28u);
        }
    }
    EditClicks(s, pointer.pressed, clickedValue);
    if (hints) *hints = hintsBefore;
    // what this server leaves out (an empty line otherwise: the same pieces are always drawn, see above)
    if (alone < 0) {
        Styled(x + kRowX, y + kTitle + float(RowCount) * (kRow + kGap) + 2, kRowW, 30, ServerNote(s), bundle, styleAt, Centre);
        // Close: the dialogs' stone button, centred under the rows (as Find's Cancel); Esc or B close as well
        const float bw = 220, bh = 52, bx = x + (kWidth - bw) * 0.5f, by = y + height - bh - 64;
        const bool over = pointer.In(bx, by, bw, bh);
        if (doButton) {
            alignas(16) uint8_t b[0x100]{};
            const Text label = MakeText(words[text::Close].c_str());
            *reinterpret_cast<uint32_t*>(b + 0x04) = 0x10202;
            *reinterpret_cast<uint16_t*>(b + 0x08) = 0x100;
            b[0x0b] = over ? 1 : 0; // shown highlighted: the game's own hover sees only its own cursor (World Map)
            *reinterpret_cast<uint32_t*>(b + 0x10) = 3;
            *reinterpret_cast<float*>(b + 0x4c) = 10.0f;
            *reinterpret_cast<float*>(b + 0x50) = 5.0f;
            *reinterpret_cast<float*>(b + 0x54) = 1.0f;
            b[0x58] = 1;
            memcpy(b + 0x78, &label, sizeof(label));
            // (the light stays where it was put, also after the pointer has left: the lit button is a piece of its own)
            Box box(over ? kStoneLit : kStone, bx, by, bw, bh);
            doButton(b, b + 0x78);
        } else {
            Picture(bx, by, bw, bh, bundle, at.gradient, UiColour(bundle, at.highlightColour, over ? 0.6f : 0.0f));
            Styled(bx, by + 10, bw, bh - 20, words[text::Close], bundle, styleAt, Centre);
        }
        if (over && pointer.pressed) close = true;
        if (const float side = ExplainWidth()) {
            Framed(kExplainX, y, side, height, bundle);
            Explain(bundle, s, kExplainX, y, side, height);
        }
    }
}

// All from the layout table; ready only when every part the panel uses was found.
bool Init() {
    slider = reinterpret_cast<SliderFn>(R.slider);
    option = reinterpret_cast<OptionFn>(R.option);
    nineSlice = reinterpret_cast<NineSliceFn>(R.nineSlice);
    uiCtx = reinterpret_cast<UiCtxFn>(R.uiCtx);
    image = reinterpret_cast<ImageFn>(R.image);
    fancyBox = R.frame ? reinterpret_cast<FancyBoxFn>(R.fancyBox) : nullptr;
    doButton = R.button ? reinterpret_cast<ButtonFn>(R.doButton) : nullptr;
    at = {int64_t(R.boxBackground), int64_t(R.boxFrame), int64_t(R.boxFrameColour), int64_t(R.boxBackgroundColour), int64_t(R.heading),
          int64_t(R.buttonBackground), int64_t(R.buttonGlow), int64_t(R.buttonOrnament), int64_t(R.buttonOrnamentTint), int64_t(R.buttonLabel),
          int64_t(R.highlightColour), int64_t(R.gradient), int64_t(R.separator), int64_t(R.nineSliceBorder), int64_t(R.rowBackground),
          int64_t(R.rowColour), int64_t(R.outline)};
    kHintList = R.hintList, kHintCount = R.hintCount;
    textFormat = R.textFormat;
    ready = R.native;
    Log("menu: %s (slider %p, text format %u, option %p, dialog frame %p, button %p)",
        ready ? "the game's own Settings widgets" : "own drawing (the game's widgets were not all found)", slider, textFormat, option, fancyBox, doButton);
    return ready;
}

} // namespace native
