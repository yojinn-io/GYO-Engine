#include "editor/foundation/gui/Look.hpp"

#include <algorithm>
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

void DrawLeftOut(const Speech& speech, const PendingSave::Outcomes& outcomes) {
    for (const auto& [path, outcome] : outcomes) {
        if (outcome && outcome->state == SaveState::Saved) continue;
        ColoredWrapped(outcome ? color::kWarning : color::kError, path + "\n" + (outcome ? speech(outcome->why.word, outcome->why.values) : speech("save.failed")));
        if (!outcome) ColoredWrapped(color::kMuted, GYO::Engine::Base::Describe(outcome.error()));
    }
}

float ButtonWidth(const std::string& text) { return ImGui::CalcTextSize(text.c_str()).x + 2 * ImGui::GetStyle().FramePadding.x; }

std::string Shortened(const std::string& text, const float width) {
    constexpr const char* kMore = "…";
    if (ImGui::CalcTextSize(text.c_str()).x <= width) return text;
    const char* rest = nullptr;
    const float room = std::max(width - ImGui::CalcTextSize(kMore).x, 0.0F);
    ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(), room, 0, text.data(), text.data() + text.size(), &rest);
    return std::string(text.data(), rest) + kMore;
}

void BesideIfRoom(const std::string& text) {
    const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + ButtonWidth(text) <= right) ImGui::SameLine();
}

bool Contains(const std::string_view text, const std::string_view part) {
    const auto lower = [](const char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    return part.empty() || !std::ranges::search(text, part, {}, lower, lower).empty();
}

std::string Metres(const double number) {
    std::array<char, 32> text{};
    static_cast<void>(std::snprintf(text.data(), text.size(), "%.4g m", number));
    return text.data();
}

ImU32 ColorOf(const Severity severity) noexcept { return severity == Severity::Error ? color::kError : color::kWarning; }

void Title(const std::string_view text, const float width) {
    ImGui::PushFont(nullptr, kTitleSize);
    ImGui::TextUnformatted(Shortened(std::string(text), width).c_str());
    ImGui::PopFont();
}

bool BeginPopupUnder(const char* const name) {
    ImGui::SetNextWindowPos({ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + ImGui::GetStyle().ItemSpacing.y}, ImGuiCond_Appearing);
    return ImGui::BeginPopup(name);
}

bool ChoiceButton(const std::string& label, const bool isChosen, const ImU32 color) {
    ImGui::PushStyleColor(ImGuiCol_Text, isChosen ? color : color::kMuted);
    const bool pressed = ImGui::Button(label.c_str());
    ImGui::PopStyleColor();
    return pressed;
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

namespace {

constexpr float kHintsApart = 22; // and from the edges
constexpr float kInHint = 6;

// Where each begins, across, and in which line.
std::vector<std::pair<float, std::size_t>> PlacesOf(const std::vector<Hint>& hints, const float width) {
    std::vector<std::pair<float, std::size_t>> places;
    float at = kHintsApart;
    std::size_t line = 0;
    for (const Hint& hint : hints) {
        const float wide = ImGui::CalcTextSize(hint.key.c_str()).x + kInHint + ImGui::CalcTextSize(hint.does.c_str()).x;
        if (at > kHintsApart && at + wide > width - kHintsApart) {
            at = kHintsApart;
            ++line;
        }
        places.emplace_back(at, line);
        at += wide + kHintsApart;
    }
    return places;
}

} // namespace

std::size_t HintLines(const std::vector<Hint>& hints, const float width) { return hints.empty() ? 0 : PlacesOf(hints, width).back().second + 1; }

void DrawHints(const std::vector<Hint>& hints) {
    const ImVec2 from = ImGui::GetCursorPos();
    const auto places = PlacesOf(hints, ImGui::GetContentRegionAvail().x);
    for (std::size_t i = 0; i < hints.size(); ++i) {
        const auto& [at, line] = places[i];
        ImGui::SetCursorPos({from.x + at, from.y + static_cast<float>(line) * ImGui::GetTextLineHeightWithSpacing()});
        ImGui::TextUnformatted(hints[i].key.c_str());
        ImGui::SameLine(0, kInHint);
        Colored(color::kMuted, hints[i].does);
    }
}

} // namespace editor::gui
