#include "editor/foundation/gui/Icons.hpp"

#include "editor/foundation/gui/Look.hpp"
#include "IconsFont.hpp"

#include "plugins/imgui/ImguiFont.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <span>
#include <utility>

namespace editor::gui {
namespace {

constexpr float kInLine = 16;
constexpr float kOnTile = 22;
constexpr ImVec2 kAroundTile{3, 8};
constexpr float kBetweenTiles = 5;
constexpr float kOverName = 4;
constexpr std::size_t kMostLines = 2;

// Dear ImGui's font of the icons, added when the first is drawn. Not merged into the text's: some of its characters are
// also Chinese ones. Found by its name: Dear ImGui copies the bytes, and another context has a font of its own.
ImFont& Font() {
    constexpr std::string_view kName = "icons";
    ImFontAtlas& atlas = *ImGui::GetIO().Fonts;
    const auto known = std::ranges::find(atlas.Fonts, kName, [](const ImFont* one) { return std::string_view(one->Sources[0]->Name); });
    if (known != atlas.Fonts.end()) return **known;
    ImFont& font = *GYO::Plugins::Imgui::AddFontFromBytes(atlas, std::as_bytes(std::span(detail::IconsFont())), kInLine);
    std::ranges::copy(kName, font.Sources[0]->Name);
    return font;
}

// The name in lines of that width, and whether no word of letters is cut.
std::pair<std::vector<std::string>, bool> InLines(const std::string& name, const float width) {
    const auto isLetter = [](const char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; };
    std::vector<std::string> lines;
    bool isWhole = true;
    const char* const end = name.data() + name.size();
    for (const char* at = name.data(); at < end;) {
        const char* const to = ImGui::GetFont()->CalcWordWrapPosition(ImGui::GetFontSize(), at, end, width);
        isWhole &= to == end || !isLetter(to[-1]) || !isLetter(*to);
        lines.emplace_back(at, to);
        while (lines.back().ends_with(' ')) lines.back().pop_back();
        at = std::find_if(to, end, [](const char c) { return c != ' '; });
    }
    return {std::move(lines), isWhole};
}

} // namespace

void DrawIcon(const std::string_view name, const ImVec2 at, const float size, const ImU32 color) {
    const auto named = [](const std::string_view one) { return std::ranges::find(kIcons, one, &NamedIcon::name); };
    const NamedIcon& icon = named(name) != std::end(kIcons) ? *named(name) : *named("unknown");
    ImFont& font = Font();
    // As fine as the text on this screen; Dear ImGui tells it only to a font that text is written in.
    font.CurrentRasterizerDensity = ImGui::GetFont()->CurrentRasterizerDensity;
    // The foot of a character is that of its square, but Dear ImGui rounds it up, for some sizes by a whole pixel.
    const float down = size - font.GetFontBaked(size)->Ascent;
    font.RenderChar(ImGui::GetWindowDrawList(), size, {at.x, at.y + down}, color, icon.codepoint);
    // Into ImGui's log, as its own widgets' text goes.
    ImGui::LogText("<%s>", std::string(icon.name).c_str());
}

void Icon(const std::string_view name, const float height) {
    ImGui::Dummy({kInLine, height});
    const ImVec2 low = ImGui::GetItemRectMin();
    DrawIcon(name, {low.x, low.y + (height - kInLine) / 2}, kInLine, ImGui::GetColorU32(ImGuiCol_Text));
}

bool IconButton(const std::string_view icon, const std::string& does, const std::string& id) {
    const float side = ImGui::GetFrameHeight();
    const bool pressed = ImGui::Button(id.c_str(), {side, side});
    const ImVec2 low = ImGui::GetItemRectMin();
    DrawIcon(icon, {low.x + (side - kInLine) / 2, low.y + (side - kInLine) / 2}, kInLine, ImGui::GetColorU32(ImGuiCol_Text));
    ImGui::SetItemTooltip("%s", does.c_str());
    return pressed;
}

bool IconTextButton(const std::string_view icon, const std::string& textAndId) {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float text = ImGui::CalcTextSize(textAndId.c_str(), nullptr, true).x;
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, {1, 0.5F});
    const bool pressed = ImGui::Button(textAndId.c_str(), {kInLine + style.ItemInnerSpacing.x + text + 2 * style.FramePadding.x, 0});
    ImGui::PopStyleVar();
    const ImVec2 low = ImGui::GetItemRectMin();
    DrawIcon(icon, {low.x + style.FramePadding.x, (low.y + ImGui::GetItemRectMax().y - kInLine) / 2}, kInLine, ImGui::GetColorU32(ImGuiCol_Text));
    return pressed;
}

Tiles::Tiles(const std::vector<std::string>& names) {
    const float room = ImGui::GetContentRegionAvail().x;
    std::size_t most = 0;
    ImGui::PushFont(nullptr, kSmallSize);
    for (;; --columns_) {
        size_.x = (room - kBetweenTiles * static_cast<float>(columns_ - 1)) / static_cast<float>(columns_);
        lines_.clear();
        most = 0;
        bool isWhole = true;
        for (const std::string& name : names) {
            auto [lines, whole] = InLines(name, size_.x - 2 * kAroundTile.x);
            isWhole &= whole;
            most = std::max(most, lines.size());
            lines_.push_back(std::move(lines));
        }
        if ((isWhole && most <= kMostLines) || columns_ == 1) break;
    }
    // Lines of about one length: not a last one of a single letter.
    for (std::size_t i = 0; i < names.size(); ++i) {
        for (float width = size_.x - 2 * kAroundTile.x - 1; lines_[i].size() > 1 && width > ImGui::GetFontSize(); --width) {
            auto [lines, whole] = InLines(names[i], width);
            if (!whole || lines.size() > lines_[i].size()) break;
            lines_[i] = std::move(lines);
        }
    }
    size_.y = 2 * kAroundTile.y + kOnTile + kOverName + static_cast<float>(most) * ImGui::GetTextLineHeight();
    ImGui::PopFont();
}

void Tiles::Draw(const std::string_view icon, const std::string& id) {
    if (next_ % columns_ != 0) ImGui::SameLine(0, kBetweenTiles);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {kBetweenTiles, kBetweenTiles});
    ImGui::Button(id.c_str(), size_);
    ImGui::PopStyleVar();
    const ImVec2 low = ImGui::GetItemRectMin();
    const ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
    DrawIcon(icon, {low.x + (size_.x - kOnTile) / 2, low.y + kAroundTile.y}, kOnTile, color);
    ImGui::PushFont(nullptr, kSmallSize);
    float down = low.y + kAroundTile.y + kOnTile + kOverName;
    for (const std::string& line : lines_[next_]) {
        ImGui::GetWindowDrawList()->AddText({low.x + (size_.x - ImGui::CalcTextSize(line.c_str()).x) / 2, down}, color, line.c_str());
        ImGui::LogText("[ %s ]", line.c_str());
        down += ImGui::GetTextLineHeight();
    }
    ImGui::PopFont();
    ++next_;
}

} // namespace editor::gui
