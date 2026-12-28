#include "editor/foundation/gui/Icons.hpp"

#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/gui/Look.hpp"
#include "IconsText.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <utility>

namespace editor::gui {
namespace {

constexpr float kInLine = 16;
constexpr float kOnTile = 22;
constexpr ImVec2 kAroundTile{3, 8};
constexpr float kBetweenTiles = 5;
constexpr float kOverName = 4;
constexpr std::size_t kMostLines = 2;

struct Shape final {
    struct Line final {
        bool isClosed = false;
        std::vector<ImVec2> points;
    };
    bool isFilled = false;
    std::vector<Line> lines;
};

struct Icons final {
    float grid = 0;
    float stroke = 0;
    std::map<std::string, Shape, std::less<>> shapes;
};

// The file is part of the program: a broken one is a Programmer Error (the tests draw every icon).
Icons Read() {
    const auto document = detail::ReadFormat(detail::IconsText(), "gyo.editor_icons", "icons");
    GYO_ASSERT(document.has_value());
    const auto root = *document->Root().AsObject();
    const auto number = [](const std::optional<detail::Json::Value>& value) { return static_cast<float>(value->AsDouble().value()); };
    Icons icons{number(root.Find("grid")), number(root.Find("stroke")), {}};
    for (const detail::Json::Member& icon : *root.Find("icons")->AsObject()) {
        const auto object = *icon.value.AsObject();
        Shape& shape = icons.shapes[std::string(icon.key)];
        shape.isFilled = object.Find("filled")->AsBool().value();
        for (const detail::Json::Value one : *object.Find("lines")->AsArray()) {
            Shape::Line& line = shape.lines.emplace_back();
            line.isClosed = one.AsObject()->Find("closed")->AsBool().value();
            for (const detail::Json::Value point : *one.AsObject()->Find("points")->AsArray()) {
                auto part = point.AsArray()->begin();
                const float x = number(*part);
                line.points.push_back({x, number(*++part)});
            }
        }
    }
    return icons;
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
    static const Icons icons = Read();
    auto icon = icons.shapes.find(name);
    if (icon == icons.shapes.end()) icon = icons.shapes.find("unknown");
    const float scale = size / icons.grid;
    const float wide = icons.stroke * scale;
    ImDrawList& list = *ImGui::GetWindowDrawList();
    for (const Shape::Line& line : icon->second.lines) {
        std::vector<ImVec2> points;
        for (const ImVec2 point : line.points) points.push_back({at.x + point.x * scale, at.y + point.y * scale});
        const int count = static_cast<int>(points.size());
        if (icon->second.isFilled) {
            list.AddConvexPolyFilled(points.data(), count, color);
            continue;
        }
        list.AddPolyline(points.data(), count, color, line.isClosed ? ImDrawFlags_Closed : ImDrawFlags_None, wide);
        if (line.isClosed) continue;
        // ImGui ends a line flat; a point is a very short one.
        for (const ImVec2 last : {points.front(), points.back()}) list.AddCircleFilled(last, wide / 2, color);
    }
    // Into ImGui's log, as its own widgets' text goes.
    ImGui::LogText("<%s>", icon->first.c_str());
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
