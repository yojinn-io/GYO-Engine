#pragma once

#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Saving.hpp"
#include "editor/foundation/Words.hpp"

#include <imgui.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

// How the editor looks and in which language it speaks: every workspace's window uses these.
namespace editor::gui {

namespace color {
inline constexpr ImU32 kInk = IM_COL32(27, 37, 51, 255);
inline constexpr ImU32 kMuted = IM_COL32(98, 115, 137, 255);
inline constexpr ImU32 kLine = IM_COL32(211, 220, 230, 255);
inline constexpr ImU32 kPanel = IM_COL32(255, 255, 255, 255);
inline constexpr ImU32 kSoft = IM_COL32(238, 242, 247, 255);
inline constexpr ImU32 kGreen = IM_COL32(47, 125, 87, 255);
inline constexpr ImU32 kGreenSoft = IM_COL32(225, 236, 230, 255);
inline constexpr ImU32 kBlue = IM_COL32(41, 98, 184, 255);
inline constexpr ImU32 kBlueSoft = IM_COL32(231, 238, 249, 255);
inline constexpr ImU32 kOrange = IM_COL32(178, 84, 6, 255);
inline constexpr ImU32 kChosen = IM_COL32(255, 138, 31, 255);
inline constexpr ImU32 kError = IM_COL32(198, 40, 40, 255);
inline constexpr ImU32 kWarning = IM_COL32(166, 98, 14, 255);
inline constexpr ImU32 kLabel = IM_COL32(30, 42, 56, 225);
} // namespace color

inline constexpr float kTitleSize = 21.0F;
inline constexpr float kSmallSize = 14.0F;
// As the hints name it; a keyboard has one of the two.
inline constexpr const char* kCommandKey = "Ctrl (⌘)";

// The colours, spacing and text size of the design, in the current Dear ImGui context.
void ApplyLook();

// Turns a word into the text of the language that is shown.
struct Speech final {
    const Words& words;
    Language language;

    [[nodiscard]] std::string operator()(const std::string_view word) const { return words.Text(word, language); }
    [[nodiscard]] std::string operator()(std::string word, std::vector<std::pair<std::string, std::string>> values) const {
        return words.Text(Phrase{std::move(word), std::move(values)}, language);
    }
    [[nodiscard]] const std::string& operator()(const LocalText& text) const { return text.In(language); }
};

// Without minding capital letters; every text has an empty part.
[[nodiscard]] bool Contains(std::string_view text, std::string_view part);
// A length in metres, to four digits.
[[nodiscard]] std::string Metres(double number);
[[nodiscard]] ImU32 ColorOf(Severity severity) noexcept;
void Colored(ImU32 color, std::string_view text);
void ColoredWrapped(ImU32 color, std::string_view text);
// Shortened to the width.
void Title(std::string_view text, float width = FLT_MAX);
// The files a save did not put into the game's, each with why.
void DrawLeftOut(const Speech& speech, const PendingSave::Outcomes& outcomes);
[[nodiscard]] float ButtonWidth(const std::string& text);
// As much of a text as there is room for, and "…" where that is not all of it.
[[nodiscard]] std::string Shortened(const std::string& text, float width);
// A button of that text is next: beside the last item where there is room for all of it, or else below.
void BesideIfRoom(const std::string& text);
// A popup of the button that was just drawn, which stays in sight; where there is no room it is moved.
[[nodiscard]] bool BeginPopupUnder(const char* name);
// One of several to choose from: the chosen one is in that colour, the others are muted.
[[nodiscard]] bool ChoiceButton(const std::string& label, bool isChosen, ImU32 color);
// A line to click whose text goes on below when it is too long, as a path is.
[[nodiscard]] bool WrappedChoice(const std::string& text);

// White text on a dark plate, the middle of its foot at a point of the screen.
struct Plate final {
    ImVec2 low;
    ImVec2 high;
    std::string text;

    Plate(ImVec2 foot, std::string text);
    [[nodiscard]] bool Covers(const Plate& other) const noexcept;
    void Draw(ImU32 color = color::kLabel) const;
};
// What can be done now: the key or the button, then what it does.
struct Hint final {
    std::string key;
    std::string does;
};
// Each hint is whole: one there is no room for beside the last begins a line.
[[nodiscard]] std::size_t HintLines(const std::vector<Hint>& hints, float width);
// From the cursor down, as wide as there is room.
void DrawHints(const std::vector<Hint>& hints);

} // namespace editor::gui
