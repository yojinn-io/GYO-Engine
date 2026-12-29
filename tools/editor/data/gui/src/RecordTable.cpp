#include "editor/data/gui/RecordTable.hpp"

#include "engine/json/Document.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <numeric>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>

namespace editor::data::gui {

namespace Gui = editor::gui;
namespace Json = GYO::Engine::Json;
namespace color = editor::gui::color;

namespace {

constexpr float kAroundCell = 3;
constexpr float kNarrowest = 60; // a column
constexpr float kWidestLine = 76; // of a column's name, which goes on in the next line
constexpr float kArrow = 14; // that says how it is sorted
constexpr float kBesideName = 10;
constexpr float kInCell = 6; // from a column's right end to its numbers, as Gui::DrawCell has it

void AddColumns(const std::vector<Field>& fields, const std::string& within, std::vector<RecordTable::Column>& columns) {
    for (const Field& field : fields) {
        const std::string member = within + field.name;
        switch (field.type) {
        case FieldType::Number:
        case FieldType::Integer:
        case FieldType::Angle:
        case FieldType::Boolean: columns.push_back({member, &field}); break;
        case FieldType::Group: AddColumns(field.fields, member + ".", columns); break;
        default: break;
        }
    }
}

std::optional<double> NumberOf(const Entry& entry, const std::string& member) {
    const auto value = entry.content ? FindValue(entry.content->Root(), member) : std::nullopt;
    if (!value) return std::nullopt;
    if (const auto yes = value->AsBool()) return *yes ? 1 : 0;
    const auto number = value->AsDouble();
    return number ? std::optional(*number) : std::nullopt;
}

std::string LabelOf(const Gui::Speech& speech, const Field& field) {
    const std::string unit = field.type == FieldType::Angle ? "°" : field.unit;
    return speech(field.label) + (unit.empty() ? "" : " " + unit);
}

std::vector<std::string> LinesOf(const std::string& text) {
    std::vector<std::string> lines;
    const char* const end = text.data() + text.size();
    for (const char* at = text.data(); at < end;) {
        const char* to = ImGui::GetFont()->CalcWordWrapPosition(ImGui::GetFontSize(), at, end, kWidestLine);
        // A long vowel does not begin a line: what is before it goes with it.
        if (std::string_view(to, end).starts_with("ー")) to = ImTextFindPreviousUtf8Codepoint(at, to);
        if (to == at) to = end;
        lines.emplace_back(at, to);
        at = std::find_if(to, end, [](const char one) { return one != ' '; });
    }
    return lines;
}

// What tells records apart, without what all of their files end with ("nailer/weapon.json").
std::map<std::string, std::string, std::less<>> NamesOf(const std::vector<Entry>& entries) {
    const auto endOf = [](const Entry& entry) { return entry.id.empty() ? std::string_view(entry.name).substr(std::min(entry.name.rfind('/'), entry.name.size())) : std::string_view(); };
    const bool isShared = std::ranges::all_of(entries, [&](const Entry& entry) { return endOf(entry) == endOf(entries.front()); });
    std::map<std::string, std::string, std::less<>> names;
    for (const Entry& entry : entries) names[entry.path] = IdOf(entry).substr(0, IdOf(entry).size() - (isShared ? endOf(entry).size() : 0));
    return names;
}

float WidthOf(const std::vector<std::string>& lines) {
    float widest = 0;
    for (const std::string& line : lines) widest = std::max(widest, ImGui::CalcTextSize(line.c_str()).x);
    return widest;
}

// The name of a column at its right end, as its numbers are; ImGui's own is at the left and in one line.
void Header(const std::vector<std::string>& lines, const bool isName) {
    const ImVec2 at = ImGui::GetCursorPos();
    const float room = ImGui::GetContentRegionAvail().x;
    const bool isSorted = (ImGui::TableGetColumnFlags() & ImGuiTableColumnFlags_IsSorted) != 0;
    ImGui::TableHeader("###header");
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const float aside = isName ? 0 : room - (isSorted ? kArrow : kInCell) - ImGui::CalcTextSize(lines[i].c_str()).x;
        ImGui::SetCursorPos({at.x + aside, at.y + static_cast<float>(i) * ImGui::GetTextLineHeight()});
        Gui::Colored(color::kMuted, lines[i]);
    }
}

} // namespace

std::vector<RecordTable::Column> RecordTable::ColumnsOf(const RecordKind& kind) {
    std::vector<Column> columns;
    AddColumns(kind.fields, "", columns);
    return columns;
}

void RecordTable::Sort(const Shown& shown, const std::vector<Column>& columns) {
    const std::vector<Entry>& entries = *shown.now.Of(shown.kind.name);
    order_.clear();
    for (const Entry& entry : entries) order_.push_back(entry.path);
    const ImGuiTableSortSpecs* const specs = ImGui::TableGetSortSpecs();
    if (specs == nullptr || specs->SpecsCount == 0) return; // as the index has them
    const auto column = static_cast<std::size_t>(specs->Specs->ColumnIndex);
    const bool isDown = specs->Specs->SortDirection == ImGuiSortDirection_Descending;
    // Those without the value are the last in either direction.
    using Key = std::tuple<bool, double, std::string>;
    std::vector<std::pair<Key, std::string>> keys;
    for (const Entry& entry : entries) {
        const auto number = column > 0 ? NumberOf(entry, columns[column - 1].member) : std::nullopt;
        keys.emplace_back(Key{column > 0 && !number, number ? (isDown ? -*number : *number) : 0, column > 0 ? "" : shown.now.TitleOf(entry)}, entry.path);
    }
    std::ranges::stable_sort(keys, {}, &std::pair<Key, std::string>::first);
    if (column == 0 && isDown) std::ranges::reverse(keys);
    std::ranges::transform(keys, order_.begin(), &std::pair<Key, std::string>::second);
}

RecordTable::Asked RecordTable::Draw(const Gui::Speech& speech, const Shown& shown) {
    Asked asked;
    const auto* const entries = shown.now.Of(shown.kind.name);
    if (entries == nullptr) return asked;
    const std::vector<Column> columns = ColumnsOf(shown.kind);
    std::vector<std::vector<std::string>> names{{speech("data.name")}};
    for (const Column& column : columns) names.push_back(LinesOf(LabelOf(speech, *column.field)));
    std::size_t lines = 1;
    for (const auto& name : names) lines = std::max(lines, name.size());

    const auto ids = NamesOf(*entries);
    const auto titleOf = [&](const Entry& entry) {
        const std::string title = shown.now.TitleOf(entry);
        return title == IdOf(entry) ? ids.at(entry.path) : title;
    };
    float widestTitle = 100;
    for (const Entry& entry : *entries) {
        // With room for what is said once it is changed: the columns stay where they are.
        ImGui::PushFont(nullptr, Gui::kSmallSize);
        const float state = std::max(ImGui::CalcTextSize(speech("window.unsaved").c_str()).x, ImGui::CalcTextSize(speech("data.draft").c_str()).x);
        const float below = ImGui::CalcTextSize(ids.at(entry.path).c_str()).x + ImGui::GetStyle().ItemSpacing.x + state;
        ImGui::PopFont();
        widestTitle = std::max({widestTitle, ImGui::CalcTextSize(titleOf(entry).c_str()).x, below});
    }
    std::vector<float> widths{std::min(widestTitle + kBesideName, 260.0F)};
    for (std::size_t i = 1; i < names.size(); ++i) widths.push_back(std::max(WidthOf(names[i]) + kBesideName, kNarrowest));
    const float wide = std::accumulate(widths.begin(), widths.end(), 2 * kAroundCell * static_cast<float>(widths.size()));
    const float headerHigh = static_cast<float>(lines) * ImGui::GetTextLineHeight() + 2 * kAroundCell;
    // Every row has room for what a value was: the others do not move when one is changed.
    const float rowHigh = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y + Gui::kSmallSize + 3 * kAroundCell;
    const float all = headerHigh + rowHigh * static_cast<float>(entries->size()) + (wide > ImGui::GetContentRegionAvail().x ? ImGui::GetStyle().ScrollbarSize : 0);
    const float room = ImGui::GetContentRegionAvail().y - 2 * ImGui::GetTextLineHeightWithSpacing(); // for what is said under it

    bool isMissing = false;
    constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_Sortable | ImGuiTableFlags_SortTristate | ImGuiTableFlags_Hideable | ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY |
                                       ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_BordersOuterH | ImGuiTableFlags_SizingFixedFit;
    ImGui::PushID(shown.kind.name.c_str());
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, {kAroundCell, kAroundCell});
    ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, color::kSoft);
    if (ImGui::BeginTable("records", static_cast<int>(names.size()), kFlags, {0, std::min(all, std::max(room, headerHigh + 2 * rowHigh))})) {
        ImGui::TableSetupScrollFreeze(1, 1);
        // What ImGui's menu of the columns calls them is in one line.
        ImGui::TableSetupColumn(names.front().front().c_str(), ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoHide, widths.front());
        for (std::size_t i = 0; i < columns.size(); ++i) {
            ImGui::TableSetupColumn((LabelOf(speech, *columns[i].field) + "###" + columns[i].member).c_str(), ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_PreferSortDescending, widths[i + 1]);
        }
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers, headerHigh);
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (!ImGui::TableNextColumn()) continue;
            ImGui::PushID(i > 0 ? columns[i - 1].member.c_str() : "");
            Header(names[i], i == 0);
            ImGui::PopID();
        }
        if (!shown.isEdited) Sort(shown, columns);
        for (const std::string& path : order_) {
            const Entry* const entry = shown.now.EntryAt(path);
            if (entry == nullptr) continue;
            const Entry* const saved = shown.saved.EntryAt(path);
            Problems own;
            std::ranges::copy_if(shown.problems, std::back_inserter(own), [&](const Problem& one) { return one.path == path; });
            ImGui::TableNextRow(ImGuiTableRowFlags_None, rowHigh);
            ImGui::PushID(path.c_str());
            ImGui::TableNextColumn();
            const std::string title = titleOf(*entry);
            ImGui::AlignTextToFramePadding();
            if (ImGui::Selectable((title + "###go").c_str())) asked.goesTo = path;
            ImGui::PushFont(nullptr, Gui::kSmallSize);
            Gui::Colored(color::kMuted, ids.at(path) != title ? ids.at(path) : std::string());
            if (const std::string state = shown.stateOf(path); !state.empty()) {
                ImGui::SameLine();
                Gui::Colored(color::kWarning, state);
            }
            ImGui::PopFont();
            for (const Column& column : columns) {
                if (!ImGui::TableNextColumn() || !entry->content) continue;
                ImGui::PushID(column.member.c_str());
                const auto before = saved != nullptr && saved->content ? std::optional(saved->content->Root()) : std::nullopt;
                Gui::FieldEdits edits = Gui::DrawCell(speech, {.field = *column.field, .member = column.member, .thing = {entry->content->Root(), before}, .problems = own});
                isMissing |= !FindValue(entry->content->Root(), column.member);
                ImGui::PopID();
                if (!edits.made.empty() || edits.goesOn || edits.hasEnded || edits.isGivenUp) asked.edits.emplace_back(*entry, std::move(edits));
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    ImGui::PopID();
    std::ranges::stable_partition(asked.edits, [](const auto& one) { return !one.second.goesOn; });
    if (isMissing) Gui::ColoredWrapped(color::kMuted, speech("data.not_there"));
    return asked;
}

} // namespace editor::data::gui
