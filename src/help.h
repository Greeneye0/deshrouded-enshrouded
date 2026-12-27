#pragma once
// What the pane beside the settings says about each row, put together from strings.h. No game code in here (tests/help_test.cpp
// checks that all of it fits in all 15 languages).
#include <string>
#include "choices.h"
#include "strings.h"

namespace help {

namespace text = deshrouded::text;

enum Row { Enabled, NoShroud, MapOnly, Fog, MapShroud, Unlimited, Deadly, Travel, Keep, Area, Earlier, RowCount };

inline const std::string kSub = "    "; // before the name of a setting that belongs to the one above it
constexpr float kPaneWidth = 490, kPaneHeight = 1011, kPad = 56; // UI units; clear of the frame's corners
constexpr float kTop = 68, kFoot = 62 + 2 * 42;                  // the first line; the two values at the bottom

inline std::string With(std::string line, const std::string& name) {
    if (const size_t at = line.find("%s"); at != std::string::npos) line.replace(at, 2, name);
    return line;
}

// joined: on someone else's world. each(choices::Part) for everything said about a row: why it can't be changed now, its choices, then what holds for both.
template <class Words, class Each>
void ForEach(int row, bool locked, bool joined, const Words& words, const std::string& key, Each each) {
    static constexpr text::Id kHelp[RowCount] = {text::HelpEnabled, text::HelpNoShroud, text::HelpMapOnly, text::HelpFog, text::HelpMapShroud,
                                                 text::HelpUnlimited, text::HelpDeadly, text::HelpTravel, text::HelpKeep, text::HelpArea, text::HelpEarlier};
    if (row == Earlier) {
        if (joined) each(choices::Part{0, words[text::HostOnly]}); // (else it is locked by what its help ends with: "Needs %s")
    } else if (locked) each(choices::Part{0, With(words[text::SetBy], words[row == Keep ? text::WholeArea : text::NoShroud])});
    choices::ForEach(std::string(words[kHelp[row]]).c_str(), [&](const choices::Part& p) {
        each(choices::Part{p.mark, With(p.text, words[row == Earlier ? text::WholeArea : text::Unlimited])});
    });
    if (row == Enabled && !key.empty()) each(choices::Part{0, With(words[text::ToggleTip], key)});
    if ((row == Fog || row == MapShroud) && !locked) each(choices::Part{0, words[text::ClickTip]});
    if (!locked && (row == NoShroud || row >= Unlimited)) each(choices::Part{0, words[text::ServerToo]});
}

} // namespace help
