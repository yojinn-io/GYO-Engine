#pragma once

#include <imgui.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// The editor's icons (foundation/icons/icons.json), drawn as lines: sharp at every size, in the color of the text.
namespace editor::gui {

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
