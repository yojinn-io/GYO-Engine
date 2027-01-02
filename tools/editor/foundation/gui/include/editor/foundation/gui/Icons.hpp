#pragma once

#include <imgui.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// The editor's icons: those of Bootstrap Icons 1.13.2 (foundation/icons), a font, so sharp at every size and in the
// color of the text.
namespace editor::gui {

struct NamedIcon final {
    std::string_view name; // the editor's own, which a game's description says
    ImWchar codepoint;     // the font's; what it is called at icons.getbootstrap.com is beside it
};

inline constexpr NamedIcon kIcons[]{
    // things to place
    {"chest", 0xF10D}, // archive
    {"door", 0xF306}, // door-closed
    {"switch", 0xF5D6}, // toggle-on
    {"condition", 0xF2EC}, // diagram-2
    {"monster", 0xF1DC}, // bug
    {"pickup", 0xF30A}, // download
    {"extract", 0xF1C3}, // box-arrow-right
    {"spawn", 0xF4E1}, // person
    {"prop", 0xF454}, // lamp
    {"target", 0xF1DE}, // bullseye
    {"merchant", 0xF543}, // shop
    {"stash", 0xF653}, // safe2
    {"sound", 0xF611}, // volume-up
    {"sound_area", 0xF57C}, // soundwave
    {"deploy", 0xF549}, // signpost-split
    {"quest_board", 0xF28B}, // clipboard-check
    {"unknown", 0xF1C8}, // box
    // the window
    {"play", 0xF4F4}, // play-fill
    {"near_end", 0xF41F}, // hourglass-split
    {"stop", 0xF592}, // stop-fill
    {"search", 0xF52A}, // search
    {"back", 0xF12F}, // arrow-left
    {"forward", 0xF138}, // arrow-right
    {"check", 0xF633}, // check-lg
    {"reset", 0xF117}, // arrow-counterclockwise
    {"key_option", 0xF4AD}, // option
    {"key_delete", 0xF159}, // backspace
    {"collapsed", 0xF231}, // caret-right-fill
    {"expanded", 0xF229}, // caret-down-fill
    {"close", 0xF659}, // x-lg
    {"grip", 0xF3FE}, // grip-vertical
};

// The upper left corner is at a point of the screen. A name there is no icon of is drawn as "unknown".
void DrawIcon(std::string_view name, ImVec2 at, float size, ImU32 color);

// As the next widget of the line, in the middle of so much height.
void Icon(std::string_view name, float height);
// As high as a field; what it does is said under the mouse.
[[nodiscard]] bool IconButton(std::string_view icon, const std::string& does, const std::string& id);
[[nodiscard]] bool IconTextButton(std::string_view icon, const std::string& textAndId);

// Buttons of one size, each an icon over its name: three in a line, or fewer when three leave some name too little
// room for two lines or cut a word of letters.
class Tiles final {
public:
    explicit Tiles(const std::vector<std::string>& names);

    // The next of them; it is ImGui's last item after this.
    void Draw(std::string_view icon, const std::string& id);

    [[nodiscard]] std::size_t Columns() const noexcept { return columns_; }
    [[nodiscard]] ImVec2 Size() const noexcept { return size_; }
    [[nodiscard]] const std::vector<std::string>& LinesOf(const std::size_t index) const { return lines_[index]; }

private:
    std::size_t columns_ = 3;
    std::size_t next_ = 0;
    ImVec2 size_;
    std::vector<std::vector<std::string>> lines_; // of each name
};

} // namespace editor::gui
