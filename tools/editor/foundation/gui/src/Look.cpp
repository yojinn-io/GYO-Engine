#include "editor/foundation/gui/Look.hpp"

#include <array>
#include <cstdio>

namespace editor::gui {
namespace {

constexpr float kTextSize = 16.0F;
constexpr ImVec2 kAroundPlate{8, 4};

const char* End(const std::string_view text) { return text.data() + text.size(); }

} // namespace

void ApplyLook() {
    ImGui::StyleColorsLight();
    ImGuiStyle& style = ImGui::GetStyle();
    style.FontSizeBase = kTextSize;
    style.WindowPadding = {14, 12};
    style.FramePadding = {10, 6};
    style.CellPadding = {0, 0};
    style.ItemSpacing = {8, 9};
    style.IndentSpacing = 44; // past the name of the kind the things are under
    style.WindowBorderSize = 0;
    style.ChildBorderSize = 0;
    style.FrameBorderSize = 1;
    style.FrameRounding = 6;
    style.PopupRounding = 8;
    style.GrabRounding = 6;
    style.ScrollbarSize = 12;
    const auto set = [&](const ImGuiCol which, const ImU32 color) { style.Colors[which] = ImGui::ColorConvertU32ToFloat4(color); };
    set(ImGuiCol_Text, color::kInk);
    set(ImGuiCol_TextDisabled, color::kMuted);
    for (const ImGuiCol which : {ImGuiCol_WindowBg, ImGuiCol_ChildBg, ImGuiCol_PopupBg, ImGuiCol_FrameBg}) set(which, color::kPanel);
    for (const ImGuiCol which : {ImGuiCol_Border, ImGuiCol_Separator, ImGuiCol_TableBorderLight, ImGuiCol_TableBorderStrong}) {
        set(which, color::kLine);
    }
    for (const ImGuiCol which : {ImGuiCol_Button, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive, ImGuiCol_ScrollbarBg}) set(which, color::kSoft);
    for (const ImGuiCol which : {ImGuiCol_ButtonHovered, ImGuiCol_ButtonActive, ImGuiCol_Header, ImGuiCol_HeaderHovered, ImGuiCol_HeaderActive}) {
        set(which, color::kGreenSoft);
    }
    for (const ImGuiCol which : {ImGuiCol_SliderGrab, ImGuiCol_SliderGrabActive, ImGuiCol_CheckMark}) set(which, color::kGreen);
}

void Colored(const ImU32 color, const std::string_view text) {
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::TextUnformatted(text.data(), End(text));
    ImGui::PopStyleColor();
}

void ColoredWrapped(const ImU32 color, const std::string_view text) {
    ImGui::PushTextWrapPos(0);
    Colored(color, text);
    ImGui::PopTextWrapPos();
}

std::string Metres(const double number) {
    std::array<char, 32> text{};
    static_cast<void>(std::snprintf(text.data(), text.size(), "%.4g m", number));
    return text.data();
}

ImU32 ColorOf(const Severity severity) noexcept { return severity == Severity::Error ? color::kError : color::kWarning; }

void Title(const std::string_view text) {
    ImGui::PushFont(nullptr, kTitleSize);
    ImGui::TextUnformatted(text.data(), End(text));
    ImGui::PopFont();
}

bool WrappedChoice(const std::string& text) {
    const float width = ImGui::GetContentRegionAvail().x;
    const ImVec2 at = ImGui::GetCursorPos();
    const bool chosen = ImGui::Selectable(("##" + text).c_str(), false, 0, {width, ImGui::CalcTextSize(text.c_str(), nullptr, false, width).y});
    const ImVec2 next = ImGui::GetCursorPos();
    ImGui::SetCursorPos(at);
    ColoredWrapped(color::kInk, text);
    ImGui::SetCursorPos(next);
    return chosen;
}

Plate::Plate(const ImVec2 foot, std::string words) : text(std::move(words)) {
    const ImVec2 size = ImGui::CalcTextSize(text.c_str());
    low = {foot.x - size.x / 2 - kAroundPlate.x, foot.y - size.y - 2 * kAroundPlate.y};
    high = {foot.x + size.x / 2 + kAroundPlate.x, foot.y};
}

bool Plate::Covers(const Plate& other) const noexcept {
    return low.x < other.high.x && other.low.x < high.x && low.y < other.high.y && other.low.y < high.y;
}

void Plate::Draw(const ImU32 color) const {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    list.AddRectFilled(low, high, color, 5);
    list.AddText({low.x + kAroundPlate.x, low.y + kAroundPlate.y}, IM_COL32_WHITE, text.c_str());
    // Into ImGui's log, as its own widgets' text goes.
    ImGui::LogText("{ %s }", text.c_str());
}

void KeyHint(const std::string_view key, const std::string_view does) {
    constexpr float kApart = 22;
    constexpr float kBetween = 6;
    // In a narrow window the last ones are left out, not cut.
    const float wide = kApart + ImGui::CalcTextSize(key.data(), End(key)).x + kBetween + ImGui::CalcTextSize(does.data(), End(does)).x;
    if (ImGui::GetItemRectMax().x + wide > ImGui::GetWindowPos().x + ImGui::GetWindowWidth()) return;
    ImGui::SameLine(0, kApart);
    ImGui::TextUnformatted(key.data(), End(key));
    ImGui::SameLine(0, kBetween);
    Colored(color::kMuted, does);
}

} // namespace editor::gui
