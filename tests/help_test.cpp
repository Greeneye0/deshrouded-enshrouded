// The descriptions beside the settings, in all 15 languages: every switch explains Off and On, once and in that order; %s is there
// where something is filled in and nowhere else; and all of it fits in the pane, also with the line for a setting that is locked.
#include <algorithm>
#include <cstdio>
#include "../src/help.h"

static int checks = 0, failed = 0;
static void Check(bool ok, const char* language, const char* row, const char* what, float got = 0) {
    ++checks;
    if (!ok) ++failed, printf("FAILED: %s %s: %s (%.0f)\n", language, row, what, got);
}

int main() {
    namespace text = deshrouded::text;
    const char* rows[help::RowCount] = {"Deshrouded", "No Shroud at all", "Only on the map", "Shroud fog", "Shroud on the map", "Unlimited time",
                                        "Also in deadly", "Fast Travel", "Cleared stays gone", "Root Progress", "Earlier roots"};
    const text::Id names[help::RowCount] = {text::Deshrouded, text::NoShroud, text::MapOnly, text::ShroudFog, text::MapShroud,
                                            text::Unlimited, text::AlsoDeadly, text::FastTravel, text::KeepCleared, text::WholeArea, text::CountEarlier};
    constexpr float width = help::kPaneWidth - 2 * help::kPad, room = help::kPaneHeight - help::kFoot - 20 - 10;
    float tallest = 0;
    for (size_t l = 0; l < size_t(text::Lang::count); ++l) {
        const char* code = text::kCodes[l];
        std::string words[text::IdCount];
        for (int id = 0; id < text::IdCount; ++id) {
            const char* word = text::Get(text::Lang(l), text::Id(id));
            Check(word && *word, code, "texts", "missing", float(id));
            words[id] = word ? word : "";
            const bool filled = id == text::ToggleTip || id == text::SetBy || id == text::HelpDeadly || id == text::HelpEarlier;
            Check((words[id].find("%s") != std::string::npos) == filled, code, "texts", "%s", float(id));
            Check(words[id].find('<') == std::string::npos, code, "texts", "markup", float(id));
        }
        for (int row = 0; row < help::RowCount; ++row)
            for (const bool locked : {false, true}) {
                if (locked && (row <= help::NoShroud || row == help::Area)) continue; // (menu.h, Locked: these never are)
                std::string marks;
                bool ordered = true, remark = false;
                float tall = help::kTop + choices::kEach * wrap::Lines(words[names[row]], width, [](const std::string&) {}) + 12 + 22 - choices::kGap;
                help::ForEach(row, locked, locked, words, "LS+Y", [&](const choices::Part& p) {
                    if (p.mark) marks += p.mark, ordered &= !remark;
                    else if (!locked) remark = true;
                    Check(!p.text.empty(), code, rows[row], "an empty line");
                    Check(p.text.find("%s") == std::string::npos, code, rows[row], "%s left");
                    tall += choices::kGap + choices::Tall(p, width);
                    wrap::Lines(p.text, width - (p.mark ? choices::kIndent : 0), [&](const std::string& line) {
                        Check(wrap::Width(line) <= width, code, rows[row], line.c_str(), wrap::Width(line));
                    });
                });
                const bool slider = row == help::Fog || row == help::MapShroud;
                Check(marks == (slider ? "" : "-+"), code, rows[row], "not Off and On");
                Check(ordered, code, rows[row], "the remarks come last");
                Check(tall <= room, code, rows[row], locked ? "too long when locked, by" : "too long by", tall - room);
                tallest = (std::max)(tallest, tall);
            }
        for (int id : {int(text::Current), int(text::Default)}) Check(wrap::Width(words[id]) <= width * 0.6f, code, "values", words[id].c_str(), wrap::Width(words[id]));
        float label = 0;
        for (text::Id id : names)
            label = (std::max)(label, wrap::Width((id == text::AlsoDeadly || id == text::CountEarlier ? help::kSub : "") + words[id]));
        Check(label <= 356, code, "names", "too long for one line of its row (measured in game 2026-12-26)", label);
    }
    printf("help: %d checks, %d failed (the longest takes %.0f of %.0f)\n", checks, failed, tallest, room);
    return failed != 0;
}
