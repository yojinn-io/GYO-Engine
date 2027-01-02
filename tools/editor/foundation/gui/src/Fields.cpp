#include "editor/foundation/gui/Fields.hpp"

#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/gui/Icons.hpp"

#include "engine/json/Writer.hpp"

#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <numbers>
#include <string_view>
#include <utility>

namespace editor::gui {
namespace {

namespace Json = GYO::Engine::Json;

// Where the values begin, in parts of the pane's width: beside the longest label, but no nearer and no farther than this.
constexpr float kValuesAt = 0.38F;
constexpr float kValuesAtMost = 0.55F;
constexpr float kGroupIndent = 16;
constexpr float kNumberWide = 58; // of one in a line with others
constexpr float kInCell = 6; // from a cell's edge to what it says
// Of a row, however wide the window is: a value is not far from its label.
constexpr float kWidest = 640;
// How small a side is dragged, in metres.
constexpr double kSmallest = 0.01;
// What a pixel of dragging changes.
constexpr float kMetresPerPixel = 0.05F;
constexpr float kDegreesPerPixel = 1;
constexpr float kWholePerPixel = 0.1F;
// A space that a line does not end at: a number is never on another line than its letter or its unit.
constexpr const char* kKeptTogether = "\xC2\xA0";
// Ten digits: enough for any length or angle, and 2.35 does not come out as 2.3500000000000001.
constexpr const char* kNumber = "%.10g";
// A right angle, written to seven digits in radians, is 90 in degrees.
constexpr const char* kDegrees = "%.7g";

std::string Digits(const double number, const char* format = kNumber) {
    std::array<char, 32> text{};
    static_cast<void>(std::snprintf(text.data(), text.size(), format, number));
    return text.data();
}

std::string Quoted(const std::string_view words) {
    std::string text;
    Json::Writer writer(text);
    writer.String(words);
    return writer.Finish() ? text : "\"\"";
}

// To so many decimals, without those that say nothing.
std::string Decimals(const double number, const int decimals) {
    std::array<char, 340> text{};
    static_cast<void>(std::snprintf(text.data(), text.size(), "%.*f", decimals, number));
    std::string digits = text.data();
    if (decimals > 0) digits.erase(digits.find_last_not_of('0') + 1);
    if (digits.ends_with('.')) digits.pop_back();
    return digits == "-0" ? "0" : digits;
}

// In a table: to three decimals, but one that is not 0 does not look like it.
std::string Short(const double number) {
    return number != 0 && std::abs(number) < 0.0005 ? Digits(number, "%.1g") : Decimals(number, 3);
}

double ScaleOf(const Field& field) { return field.type == FieldType::Angle ? 180 / std::numbers::pi : 1; }

// Whether its steps lead round: past the last is the first again.
bool GoesRound(const Field& field) { return field.type == FieldType::Angle && field.step && !field.min && !field.max && !field.above; }

// An angle as it is read. One that goes round is said from 0 to 360, however its file writes it.
std::string Degrees(const Field& field, const double number) {
    const std::string text = Digits(number * ScaleOf(field), kDegrees);
    if (!GoesRound(field)) return text;
    const double rest = std::fmod(std::strtod(text.c_str(), nullptr), 360);
    const std::string round = Digits(rest < 0 ? rest + 360 : rest + 0.0, kDegrees);
    return round == "360" ? "0" : round;
}

// The multiple of the field's step that is next to the number, upwards or downwards.
double Stepped(const Field& field, const double number, const bool isUp) {
    // As near as seven digits write one, it is that multiple.
    constexpr double kNear = 1e-4;
    // An angle's as it divides a turn, not as it is written.
    const double perTurn = field.type == FieldType::Angle ? std::round(2 * std::numbers::pi / *field.step) : 0;
    const double step = perTurn > 0 ? 2 * std::numbers::pi / perTurn : *field.step;
    const double at = number / step;
    double to = isUp ? std::floor(at + kNear) + 1 : std::ceil(at - kNear) - 1;
    // Written from half a turn back to half a turn on, as an angle that is typed mostly is; half a turn is one number.
    if (GoesRound(field)) {
        to = std::remainder(to, perTurn);
        if (2 * to == -perTurn) to = -to;
    }
    return to * step + 0.0;
}

// Of a chance, without its sign: to a tenth of a hundredth, and one near 0 or 100 to two digits more than that is away.
std::string Percent(const double chance) {
    const double away = std::min(chance, 1 - chance) * 100;
    int decimals = 1;
    for (double step = 1; away > 0 && away < step && decimals < 7; step /= 10) ++decimals;
    return Decimals(chance * 100, decimals);
}

// As far as it is said, or as near as whole weights bring a chance back (data::ChanceError).
bool LooksSame(const double chance, const double was) {
    return Percent(chance) == Percent(was) || std::abs(chance - was) <= std::min(0.0005, was / 20);
}

// Over the text that was just drawn in the middle of the last widget. There is no bold font here.
void Embolden(const std::string& text) {
    constexpr float kAside = 1; // text is drawn at a whole pixel
    const ImVec2 low = ImGui::GetItemRectMin();
    const ImVec2 high = ImGui::GetItemRectMax();
    ImGui::RenderTextClippedEx(ImGui::GetWindowDrawList(), {low.x + kAside, low.y}, {high.x + kAside, high.y}, text.c_str(), nullptr, nullptr, {0.5F, 0.5F});
}

// As it is written behind its number.
std::string Behind(const std::string_view unit) { return unit.empty() ? std::string() : (unit == "°" ? "" : kKeptTogether) + std::string(unit); }

// The number between what is said before and after it, for Dear ImGui's format.
std::string Format(const std::string_view before, const char* number, const std::string_view after) {
    std::string text;
    const auto add = [&](const std::string_view words) {
        for (const char c : words) text.append(c == '%' ? 2 : 1, c);
    };
    if (!before.empty()) add(std::string(before) + kKeptTogether);
    text += number;
    add(Behind(after));
    return text;
}

void Label(const ImU32 color, const std::string_view label, const std::string& help) {
    ImGui::AlignTextToFramePadding();
    ColoredWrapped(color, label);
    if (!help.empty()) ImGui::SetItemTooltip("%s", help.c_str());
}

float Wide() { return std::min(ImGui::GetWindowWidth(), kWidest); }
// Where a row ends, from the window's left.
float RightEnd() { return std::min(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x, kWidest); }

// The value goes beside its label, or under one that is too long for that.
void ToValue(const float part) {
    const float at = Wide() * part;
    if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x <= ImGui::GetWindowPos().x + at) ImGui::SameLine(at);
    else ImGui::SetCursorPosX(at);
}

void Unknown(const Speech& speech, const std::string_view name, const std::string& value, const float valuesAt) {
    Label(color::kMuted, name, speech("field.unknown"));
    ToValue(valuesAt);
    ColoredWrapped(color::kMuted, value);
}

// The sign before what has rows of its own, with the room to its label.
float FoldWide() { return ImGui::GetFontSize() + ImGui::GetStyle().ItemInnerSpacing.x; }

// How far the labels go that have their value beside them.
float LabelsTo(const Speech& speech, const std::vector<Field>& fields) {
    float widest = 0;
    for (const Field& field : fields) {
        const bool isBeside = field.type != FieldType::Group && field.type != FieldType::List && field.type != FieldType::Position && field.type != FieldType::Size;
        const float before = field.type == FieldType::OneOf ? FoldWide() : 0;
        if (isBeside) widest = std::max(widest, before + ImGui::CalcTextSize(speech(field.label).c_str()).x);
        widest = std::max(widest, kGroupIndent + LabelsTo(speech, field.fields));
        for (const Case& one : field.cases) widest = std::max(widest, kGroupIndent + LabelsTo(speech, one.fields));
    }
    return widest;
}

float ValuesAt(const Speech& speech, const std::vector<Field>& fields) {
    const float at = ImGui::GetCursorPosX() + LabelsTo(speech, fields) + ImGui::GetStyle().ItemSpacing.x + 1;
    return std::clamp(at / Wide(), kValuesAt, kValuesAtMost);
}

using Value = std::optional<Json::Value>;

// A value written, or what the game takes in its place.
Value AsTaken(const Field& field, const Value& value) {
    static const Json::Document kYes = *Json::Parse("true");
    static const Json::Document kNo = *Json::Parse("false");
    if (value || !field.unwritten) return value;
    return (*field.unwritten ? kYes : kNo).Root();
}

std::string TextOf(const Value& value) { return value ? detail::TextOf(*value) : "null"; }

// A number of another writing is no other number.
bool IsSame(const Value& one, const Value& other) {
    if (TextOf(one) == TextOf(other)) return true;
    if (!one || !other) return false;
    if (one->AsDouble() && other->AsDouble()) return *one->AsDouble() == *other->AsDouble();
    const auto three = detail::ThreeNumbers(*one);
    return three && three == detail::ThreeNumbers(*other);
}

// The rows of a list; none for what is none.
std::vector<Json::Value> RowsOf(const Value& value) {
    std::vector<Json::Value> rows;
    if (!value) return rows;
    if (const auto list = value->AsArray()) {
        for (const Json::Value row : *list) rows.push_back(row);
    }
    return rows;
}

// The one it is; none when it is several of them, or none.
const Case* CaseOf(const Field& field, const Value& value) {
    if (!value) return nullptr;
    const auto object = value->AsObject();
    const Case* is = nullptr;
    for (const Case& one : field.cases) {
        if (!object || !object->Find(one.by)) continue;
        if (is != nullptr) return nullptr;
        is = &one;
    }
    return is;
}

// Which one each row is: that is said by the member no two of them share, by the case and what that names, or by all of it.
std::vector<std::string> NamesOf(const Field& list, const Value& value) {
    std::vector<std::string> all;
    for (const Json::Value& row : RowsOf(value)) {
        const Case* const is = CaseOf(list.fields.front(), row);
        const std::string by = is != nullptr && list.unique.empty() ? is->by : list.unique;
        const auto own = row.AsObject() ? row.AsObject()->Find(by) : std::nullopt;
        all.push_back(own ? by + TextOf(own) : TextOf(row));
    }
    return all;
}

// Whether each row is where it was, so that a row and the one in the file are the same one. One that is new at its place still
// is that place's; one that was at a place where another is now has moved.
bool IsInPlace(const Field& list, const Value& now, const Value& saved) {
    const std::vector<std::string> here = NamesOf(list, now);
    const std::vector<std::string> there = NamesOf(list, saved);
    if (here.size() != there.size()) return false;
    for (std::size_t i = 0; i < here.size(); ++i) {
        for (std::size_t other = 0; other < here.size(); ++other) {
            if (here[i] != there[i] && here[other] != there[other] && here[i] == there[other]) return false;
        }
    }
    return true;
}

// Whether a place is that one, or in it.
bool IsWithin(const std::string_view member, const std::string_view path) {
    return member.starts_with(path) && (member.size() == path.size() || member[path.size()] == '.' || member[path.size()] == '[');
}

// Where each of these is there, wherever it is by now; of those with one name the first is the first.
std::vector<std::optional<std::size_t>> PlacesIn(std::vector<std::string> there, const std::vector<std::string>& these) {
    std::vector<std::optional<std::size_t>> places;
    for (const std::string& one : these) {
        const auto found = std::ranges::find(there, one);
        places.push_back(found != there.end() ? std::optional(static_cast<std::size_t>(found - there.begin())) : std::nullopt);
        if (found != there.end()) *found = "\n"; // no name
    }
    return places;
}

class Fields final {
public:
    // What one thing has where a row is.
    struct Cell final {
        Value now;
        Value saved;
        bool isInFile = false;
    };

    // of: each thing's object, whose fields they are. What only another case of a one_of has is foreign.
    struct Rows final {
        std::vector<const Field*> own;
        std::vector<const Field*> foreign{};
        bool showsForeign = true; // to be taken out
        std::vector<const Field*> unsaid{}; // those that are said already
    };

    Fields(const Speech& speech, const FieldsShown& shown)
        : speech_(speech), shown_(shown), several_(speech("field.several")), valuesAt_(ValuesAt(speech, shown.fields)), isSaid_(shown.problems.size()) {}

    static std::vector<const Field*> All(const std::vector<Field>& fields) {
        std::vector<const Field*> all;
        for (const Field& field : fields) all.push_back(&field);
        return all;
    }

    [[nodiscard]] bool IsApart() const { return shown_.apart.has_value(); }

    void Draw(const Rows& rows, const std::vector<Cell>& of, const std::string& within) {
        const auto in = [&](const std::string_view name) {
            const auto find = [&](const Value& group) { return group && group->AsObject() ? group->AsObject()->Find(name) : std::nullopt; };
            std::vector<Cell> cells;
            for (const Cell& one : of) cells.push_back({find(one.now), find(one.saved), one.isInFile});
            return cells;
        };
        const auto draw = [&](const Field& field, const bool isForeign) {
            const auto mayBeIn = [&](const Cell& one) { return MayBeIn(field, *one.now->AsObject(), shown_.referred.at); };
            const bool belongs = !isForeign && std::ranges::any_of(of, mayBeIn);
            const std::vector<Cell> cells = in(field.name);
            if (!belongs && std::ranges::none_of(cells, [](const Cell& one) { return one.now.has_value(); })) return;
            const std::string path = detail::Join(within, field.name);
            const std::size_t before = edits.made.size();
            ImGui::PushID(field.name.c_str());
            Row(field, cells, path, {.label = speech_(field.label), .canGo = field.optional || !belongs});
            ImGui::PopID();
            // One of several may not have it at all: it is given nothing.
            for (std::size_t one = 0; one < of.size(); ++one) {
                if (cells[one].now || (!isForeign && mayBeIn(of[one]))) continue;
                for (std::size_t i = before; i < edits.made.size(); ++i) edits.made[i].values[one].reset();
            }
            for (std::size_t i = before, end = edits.made.size(); i < end; ++i) {
                if (edits.made[i].member == path) Follow(rows.own, of, within, field.name, edits.made[i].values);
            }
        };
        for (const Field* const field : rows.own) {
            if (std::ranges::find(rows.unsaid, field) == rows.unsaid.end()) draw(*field, false);
        }
        for (const Field* const field : rows.showsForeign ? rows.foreign : std::vector<const Field*>{}) draw(*field, true);
        if (IsApart()) return;
        std::vector<std::string_view> unknown;
        const auto isKnown = [&](const std::string_view name) {
            const auto isIt = [&](const Field* const field) { return field->name == name; };
            return std::ranges::any_of(rows.own, isIt) || std::ranges::any_of(rows.foreign, isIt);
        };
        for (const Cell& one : of) {
            for (const Json::Member& member : *one.now->AsObject()) {
                if (isKnown(member.key) || std::ranges::find(unknown, member.key) != unknown.end()) continue;
                unknown.push_back(member.key);
                Unknown(speech_, member.key, IsMixed(in(member.key)) ? several_ : detail::TextOf(member.value), valuesAt_);
            }
        }
    }

    // Those that no row had a place for.
    void SayTheRest() {
        for (std::size_t i = 0; i < isSaid_.size(); ++i) {
            const Problem& problem = shown_.problems[i];
            if (!isSaid_[i] && !problem.member.empty()) Say(problem, NameOfPlace(speech_, shown_.fields, shown_.things.front().data, problem.member) + "  ");
        }
    }

    void InCell(const Field& field, const Value& now, const Value& saved, const std::string& member) {
        const auto problem = std::ranges::find(shown_.problems, member, &Problem::member);
        const bool isWrong = problem != shown_.problems.end();
        ImGui::PushStyleColor(ImGuiCol_Text, isWrong ? ColorOf(problem->severity) : now ? color::kInk : color::kMuted);
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        const auto textOf = [&](const Value& value) {
            if (!value) return std::string("\xE2\x80\x94");
            if (!Holds(field, value)) return detail::TextOf(*value);
            if (field.type == FieldType::Boolean) return speech_(*value->AsBool() ? "field.yes" : "field.no");
            return Short(*value->AsDouble() * ScaleOf(field));
        };
        const std::string text = textOf(now);
        ImGui::PushStyleVarX(ImGuiStyleVar_FramePadding, kInCell);
        if (!Holds(field, now)) {
            ImGui::AlignTextToFramePadding();
            ImGui::SetCursorPosX(right - kInCell - ImGui::CalcTextSize(text.c_str()).x);
            ImGui::TextUnformatted(text.c_str());
        } else {
            EditInCell(field, *now, member, text, right);
        }
        if (isWrong) ImGui::SetItemTooltip("%s", problem->Message(speech_.words, speech_.language).c_str());
        const bool isChanged = shown_.things.front().saved && !IsSame(now, saved);
        if (isChanged && Holds(field, now) && !ImGui::TempInputIsActive(ImGui::GetItemID())) Embolden(text);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
        if (!isChanged) return;
        const std::string was = speech_("field.was", {{"value", textOf(saved)}});
        ImGui::PushFont(nullptr, kSmallSize);
        ImGui::SetCursorPosX(right - kInCell - ImGui::CalcTextSize(was.c_str()).x);
        Colored(color::kMuted, was);
        ImGui::PopFont();
    }

    FieldEdits edits;

private:
    struct Head final {
        std::string label;
        bool canGo = false;
        bool isRow = false; // of a list
    };
    // A button at the right end of a row, and what it makes of the value.
    struct Button final {
        const char* word;
        const char* icon;
        std::vector<std::optional<std::string>> to;
        FieldEdits::Act act = FieldEdits::Act::Set;
    };

    static bool IsMixed(const std::vector<Cell>& cells) {
        return std::ranges::any_of(cells, [&](const Cell& one) { return !IsSame(one.now, cells.front().now); });
    }

    std::vector<std::optional<std::string>> Everyones(const std::string& value) const { return std::vector(shown_.things.size(), std::optional(value)); }
    void Change(const std::string& path, const std::string& value) { edits.made.push_back({path, Everyones(value)}); }

    // The other fields of the objects one member of which gets these values.
    void Follow(const std::vector<const Field*>& fields, const std::vector<Cell>& of, const std::string& within, const std::string& member,
                const std::vector<std::optional<std::string>> values) {
        for (const Field* const field : fields) {
            FieldEdits::Edit edit{detail::Join(within, field->name), {}};
            for (std::size_t i = 0; i < of.size(); ++i) {
                auto& value = edit.values.emplace_back();
                const auto with = values[i] ? detail::WithMember(detail::TextOf(*of[i].now), member, *values[i] == "null" ? std::nullopt : std::optional<std::string_view>(*values[i]))
                                            : Result<std::string>(std::string("{}"));
                const auto object = Json::Parse(with ? *with : "{}");
                const Json::ObjectView now = *object->Root().AsObject();
                if (!values[i]) continue;
                value = Following(*field, now, member, shown_.lists, shown_.referred.at);
                // As it is in the file again, it has what it had there.
                if (field->when.empty() || field->when.front().member != member || now.Find(field->name) || !MayBeIn(*field, now, shown_.referred.at)) continue;
                const auto there = [&](const std::string_view name) { return of[i].saved && of[i].saved->AsObject() ? of[i].saved->AsObject()->Find(name) : std::nullopt; };
                if (there(field->name) && IsSame(now.Find(member), there(member))) value = TextOf(there(field->name));
            }
            if (std::ranges::any_of(edit.values, [](const auto& value) { return value.has_value(); })) edits.made.push_back(std::move(edit));
        }
    }

    void Say(const Problem& problem, const std::string& where = {}) {
        ColoredWrapped(ColorOf(problem.severity), where + problem.Message(speech_.words, speech_.language));
        if (!problem.detail.empty()) ImGui::SetItemTooltip("%s", problem.detail.c_str());
    }

    [[nodiscard]] bool HasChances(const Field& list) const { return shown_.chances && !list.chances.empty() && list.fields.front().type == FieldType::OneOf; }
    // Whether every row can go back by itself.
    [[nodiscard]] bool HasSameRows(const Field& list, const Cell& cell) const {
        return HasChances(list) ? NamesOf(list, cell.now) == NamesOf(list, cell.saved) : IsInPlace(list, cell.now, cell.saved);
    }

    void Row(const Field& field, const std::vector<Cell>& cells, const std::string& path, const Head& head) {
        std::vector<Cell> taken = cells;
        for (Cell& one : taken) one.now = AsTaken(field, one.now);
        const auto holds = [&](const Cell& one) { return Holds(field, one.now); };
        // What there is to go on from, whichever of them has it.
        const auto usable = std::ranges::find_if(taken, holds);
        const bool isUsable = usable != taken.end();
        const Value& value = isUsable ? usable->now : cells.front().now;
        mixed_ = IsMixed(taken);
        // What is in it has rows of its own.
        const bool isGroup = field.type == FieldType::Group;
        const bool isList = field.type == FieldType::List;
        const bool isOneOf = field.type == FieldType::OneOf;
        const bool isOpen = std::ranges::all_of(cells, holds) && (isGroup || isOneOf || (isList && !mixed_));
        const auto isChanged = [](const Cell& one) { return one.isInFile && !IsSame(one.now, one.saved); };
        const auto isChangedHere = [&](const Cell& one) {
            const bool isInside = isOpen && (isGroup || (isList ? HasSameRows(field, one) : CaseOf(field, one.now) == CaseOf(field, one.saved)));
            return isChanged(one) && !isInside;
        };
        const bool isFixed = path == shown_.idField;
        const float right = RightEnd();
        const bool isUnfolded = isOpen && Unfolded(path);
        Label(std::ranges::any_of(cells, isChanged) ? color::kInk : color::kMuted, head.label, speech_(field.help));
        std::vector<Button> buttons;
        if (std::ranges::any_of(cells, isChangedHere) && !isFixed) {
            Button back{"field.back", "reset", {}};
            bool can = true;
            for (const Cell& one : cells) {
                back.to.push_back(isChanged(one) ? std::optional(TextOf(one.saved)) : std::nullopt);
                can &= !isChanged(one) || one.saved || !head.canGo; // else it is taken out
            }
            if (can) buttons.push_back(std::move(back));
        }
        const bool isThere = std::ranges::any_of(cells, [](const Cell& one) { return one.now.has_value(); });
        if (head.isRow) buttons.push_back({"field.remove", "close", Everyones("null"), FieldEdits::Act::RemoveRow});
        else if (head.canGo && field.type != FieldType::Raw && isThere) buttons.push_back({"field.take_out", "close", Everyones("null")});
        const bool names = field.type == FieldType::Reference && isUsable && !mixed_ && IsListed(field, *value->AsString());
        const bool goes = names && Goes(field) && !field.listen;
        const bool isSound = names && shown_.notHeard && field.listen;
        const float each = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
        const float wide = each * static_cast<float>(buttons.size() + (goes || isSound ? 1 : 0));
        // A step's buttons stay where they are when the one that takes them back comes: the next click is where the last was.
        const float kept = field.step ? std::max(wide, each * (head.canGo || head.isRow ? 2.0F : 1.0F)) : wide;
        if (isOpen ? shown_.reveal == path : IsWithin(shown_.reveal, path)) ImGui::SetScrollHereY();
        const auto drawButtons = [&] {
            float at = right - wide + ImGui::GetStyle().ItemInnerSpacing.x;
            if (goes) {
                ImGui::SameLine(at);
                if (IconButton("forward", speech_("field.go"), "###field.go")) edits.goesTo = FieldEdits::Reference{field.list, field.byFile, std::string(*value->AsString())};
                at += each;
            }
            if (isSound) {
                const std::string why = shown_.notHeard(path, field);
                ImGui::SameLine(at);
                ImGui::BeginDisabled(!why.empty());
                if (IconButton("play", speech_(why.empty() ? "field.listen" : why), "###field.listen")) edits.listensTo = path;
                ImGui::EndDisabled();
                at += each;
            }
            for (const Button& button : buttons) {
                ImGui::SameLine(at);
                if (IconButton(button.icon, speech_(button.word), "###" + std::string(button.word))) edits.made.push_back({path, button.to, button.act});
                at += each;
            }
        };
        const auto toValue = [&] {
            ToValue(valuesAt_);
            ImGui::SetNextItemWidth(right - ImGui::GetCursorPosX() - kept);
        };
        const auto sayProblems = [&] {
            for (std::size_t i = 0; i < isSaid_.size(); ++i) {
                const std::string& member = shown_.problems[i].member;
                if (isOpen ? member != path : !IsWithin(member, path)) continue;
                Say(shown_.problems[i]);
                isSaid_[i] = true;
            }
        };
        if (isOpen && !isUnfolded) {
            toValue();
            ImGui::PushTextWrapPos(right - wide);
            Colored(color::kMuted, mixed_ ? several_ : InShort(field, *value));
            ImGui::PopTextWrapPos();
            drawButtons();
            sayProblems();
            return;
        }
        if (isOpen) {
            if (isOneOf) {
                toValue();
                Cases(field, cells, path);
            }
            drawButtons();
            sayProblems();
            ImGui::Indent(kGroupIndent);
            if (isList && HasChances(field)) ChanceList(field, cells.front(), path);
            else if (isList) List(field, cells, path);
            else Draw(isOneOf ? RowsOfCase(field, cells) : Rows{All(field.fields)}, cells, path);
            ImGui::Unindent(kGroupIndent);
            return;
        }
        if (isUsable && (field.type == FieldType::Position || field.type == FieldType::Size)) {
            drawButtons();
            Three_(field, *value, cells, path);
        } else {
            toValue();
            // Two numbers, or a line with its id, are not given to several that differ.
            const bool isWhole = field.type == FieldType::Span || field.type == FieldType::Line;
            const bool isShown = isGroup || isList || isOneOf || field.type == FieldType::Mark || isFixed;
            const bool isEdited = isUsable && !isShown && !(isWhole && mixed_);
            if (isEdited) Edit(field, *value, path, isThere);
            else AsWritten(field, cells, path, right - wide, drawButtons);
            // That it is not written goes beside it, or under it where a long name and the buttons leave no room.
            const std::string unwritten = isEdited && field.type == FieldType::Boolean && !isThere ? speech_("field.unwritten") : std::string();
            const float to = ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + ImGui::CalcTextSize(unwritten.c_str()).x;
            const bool isBeside = to <= ImGui::GetWindowPos().x + right - wide;
            if (!unwritten.empty() && isBeside) {
                ImGui::SameLine();
                Colored(color::kMuted, unwritten);
            }
            if (isEdited) drawButtons();
            if (!unwritten.empty() && !isBeside) {
                ImGui::SetCursorPosX(Wide() * valuesAt_);
                Colored(color::kMuted, unwritten);
            }
        }
        sayProblems();
    }

    // The sign that puts away the rows of what is at this place, and brings them back; whether they are shown. What is wrong
    // in one of them, or is looked for, is never put away.
    bool Unfolded(const std::string& path) {
        const auto isInside = [&](const std::string& member) { return member != path && IsWithin(member, path); };
        const bool isNeeded = isInside(shown_.reveal) || std::ranges::any_of(shown_.problems, isInside, &Problem::member);
        // A name is another with each letter that is typed: until it is written, what it names is as it was at its place.
        ImGuiStorage& kept = *ImGui::GetStateStorage();
        const ImGuiID byName = ImHashStr(Named(path).c_str(), 0, folds_);
        const ImGuiID byPlace = ImHashStr(path.c_str(), 0, foldsDrawn_);
        bool isFolded = kept.GetBool(ImGui::GetIO().WantTextInput ? byPlace : byName) && !isNeeded;
        const ImVec2 at = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("###field.fold", {ImGui::GetFontSize(), ImGui::GetFrameHeight()})) isFolded = !isFolded && !isNeeded;
        ImGui::SetItemTooltip("%s", speech_(isFolded ? "field.unfold" : "field.fold").c_str());
        ImGui::RenderArrow(ImGui::GetWindowDrawList(), {at.x, at.y + ImGui::GetStyle().FramePadding.y}, ImGui::IsItemHovered() ? color::kBlue : color::kMuted,
                           isFolded ? ImGuiDir_Right : ImGuiDir_Down, 0.8F);
        ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
        for (const ImGuiID key : {byName, byPlace}) kept.SetBool(key, isFolded);
        return !isFolded;
    }

    // A place by the names of the rows it is in, where no two have one: it stays when another row goes.
    [[nodiscard]] std::string Named(const std::string& path) const { return row_.named + path.substr(row_.place.size()); }

    // What is said of a value whose rows are put away: its first name or what it first names, or else its first two numbers;
    // which case it is; of a list, that of each of the first.
    [[nodiscard]] std::string InShort(const Field& field, const Json::Value& value) const {
        constexpr std::size_t kNumbers = 2;
        constexpr std::size_t kRows = 4;
        std::string said;
        const auto say = [&](const std::string& more, const char* const between) { said += (said.empty() || more.empty() ? "" : between) + more; };
        if (field.type == FieldType::List) {
            const std::vector<Json::Value> rows = RowsOf(value);
            for (std::size_t i = 0; i < std::min(rows.size(), kRows); ++i) say(InShort(field.fields.front(), rows[i]), ", ");
            return rows.size() > kRows ? said + " \xE2\x80\xA6" : said;
        }
        const auto object = value.AsObject();
        if (!object) return value.AsString() ? std::string(*value.AsString()) : detail::TextOf(value);
        const Case* const is = CaseOf(field, value);
        std::vector<const Field*> fields = All(field.fields);
        if (is != nullptr) std::ranges::copy(All(is->fields), std::back_inserter(fields));
        std::string numbers;
        std::size_t count = 0;
        for (const Field* const one : fields) {
            const auto its = object->Find(one->name);
            if (!Holds(*one, its)) continue;
            if (one->type == FieldType::Reference) said = TitleOf(*one, std::string(*its->AsString()));
            if (one->type == FieldType::Text || one->type == FieldType::Id) said = std::string(*its->AsString());
            if (one->type == FieldType::Line) said = detail::StringOr(*its->AsObject(), "text");
            if (!said.empty()) break;
            const bool isNumber = one->type == FieldType::Number || one->type == FieldType::Integer || one->type == FieldType::Angle;
            if (!isNumber || count++ >= kNumbers) continue;
            numbers += (numbers.empty() ? "" : ", ") + Short(*its->AsDouble() * ScaleOf(*one)) + Behind(one->type == FieldType::Angle ? "°" : one->unit);
        }
        if (said.empty()) said = numbers;
        if (is != nullptr) say(speech_(is->label), " \xC2\xB7 ");
        return said;
    }

    void List(const Field& field, const std::vector<Cell>& cells, const std::string& path) {
        const Field& of = field.fields.front();
        const std::size_t size = RowsOf(cells.front().now).size();
        std::vector<std::vector<Cell>> rows(size); // each with every thing's
        for (const Cell& one : cells) {
            const std::vector<Json::Value> now = RowsOf(one.now);
            const std::vector<Json::Value> saved = RowsOf(one.saved);
            const bool isInFile = one.isInFile && IsInPlace(field, one.now, one.saved);
            for (std::size_t i = 0; i < size; ++i) rows[i].push_back({now[i], isInFile ? Value(saved[i]) : std::nullopt, isInFile});
        }
        const std::vector<std::string> names = field.unique.empty() ? std::vector<std::string>{} : NamesOf(field, cells.front().now);
        for (std::size_t i = 0; i < size; ++i) {
            const std::string place = detail::JoinPlace(path, i);
            // While two have one name, neither is known by it.
            const bool isKnown = !names.empty() && std::ranges::count(names, names[i]) == 1;
            const RowIn outside = std::exchange(row_, RowIn{place, isKnown ? Named(path) + "[" + names[i] + "]" : Named(place)});
            ImGui::PushID(std::to_string(i).c_str());
            Row(of, rows[i], place, {.label = speech_(of.label) + " " + std::to_string(i + 1), .isRow = true});
            ImGui::PopID();
            row_ = outside;
        }
        const auto start = StartRow(field, cells.front().now, StartOf(of));
        ImGui::BeginDisabled(!start || (field.max && static_cast<double>(size) >= *field.max));
        if (ImGui::Button(AddsOne(of).c_str())) {
            edits.made.push_back({detail::JoinPlace(path, size), Everyones(*start), FieldEdits::Act::AddRow});
        }
        ImGui::EndDisabled();
    }

    [[nodiscard]] std::string AddsOne(const Field& of) const { return speech_("field.add", {{"name", speech_(of.label)}}) + "###field.add"; }

    // Of each row; none when a weight is not one.
    static std::optional<std::vector<double>> ChancesOf(const Field& list, const Value& value) {
        const Field& weight = WeightOf(list);
        std::vector<double> chances;
        double sum = 0;
        for (const Json::Value& row : RowsOf(value)) {
            const auto one = row.AsObject() ? row.AsObject()->Find(list.chances) : std::nullopt;
            if (!Holds(weight, one) || *one->AsInt64() < 1 || *one->AsDouble() > *weight.max) return std::nullopt;
            chances.push_back(*one->AsDouble());
            sum += chances.back();
        }
        for (double& chance : chances) chance /= sum;
        return chances;
    }
    // Among those every case has, or the description is not read.
    static const Field& WeightOf(const Field& list) { return *std::ranges::find(list.fields.front().fields, list.chances, &Field::name); }

    // Where the parts of such a list's rows begin, from the window's left, and how wide they are.
    struct Columns final {
        float left = 0;
        float name = 0; // wide
        float beside = 0;
        float besideWide = 0; // 0: there is no room for it
        float chance = 0;
        float bar = 0;
        float barWide = 0; // 0: there is no room for it
        float was = 0;
        float right = 0;
    };

    // The rows the file has.
    struct Before final {
        std::vector<Json::Value> rows;
        std::vector<std::string> names;
    };

    // What a row says beside its chance and what it gives.
    struct Beside final {
        std::vector<const Field*> all;
        bool isPlain = true; // at most one, and it is as it should be: it goes into the row's line
    };

    // How many, how full: as the chances are, a row each of what may come out.
    void ChanceList(const Field& field, const Cell& cell, const std::string& path) {
        const Field& of = field.fields.front();
        const std::vector<Json::Value> rows = RowsOf(cell.now);
        const auto now = ChancesOf(field, cell.now);
        if (!now) ColoredWrapped(color::kError, speech_("field.bad_weights"));
        const auto isRow = [&](const Json::Value& row) { return CaseOf(of, row) != nullptr && Holds(WeightOf(field), row.AsObject()->Find(field.chances)); };
        if (!std::ranges::all_of(rows, isRow)) return List(field, {cell}, path);

        const auto was = cell.isInFile ? ChancesOf(field, cell.saved) : std::nullopt;
        const Before before = cell.isInFile ? Before{RowsOf(cell.saved), NamesOf(field, cell.saved)} : Before{};
        const std::vector<std::string> names = NamesOf(field, cell.now);
        const auto places = PlacesIn(before.names, names);
        std::vector<Beside> beside;
        for (const Json::Value& row : rows) beside.push_back(BesideOf(field, row));
        const Columns columns = ColumnsOf(of, rows, beside);

        bool& showsWeights = *ImGui::GetStateStorage()->GetBoolRef(ImGui::GetID("weights"), false);
        // They stay when none is wrong any more: the one that was is still being typed.
        if (!now) showsWeights = true;
        const std::string weights = speech_("field.weights");
        const std::string heading = showsWeights ? speech_(WeightOf(field).label) : speech_("field.chance");
        const float switchAt = columns.right - ButtonWidth(weights) - ImGui::GetFrameHeight();
        const bool isRoom = columns.chance + ImGui::CalcTextSize(heading.c_str()).x + ImGui::GetStyle().ItemSpacing.x <= switchAt;
        const auto drawSwitch = [&] {
            ImGui::BeginDisabled(!now);
            ImGui::Checkbox((weights + "###weights").c_str(), &showsWeights);
            ImGui::EndDisabled();
        };
        if (!isRoom) drawSwitch(); // above it
        ImGui::AlignTextToFramePadding();
        ImGui::SetCursorPosX(columns.chance);
        Colored(color::kMuted, heading);
        if (isRoom) {
            ImGui::SameLine(switchAt);
            drawSwitch();
        }

        bool isMoved = false;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const std::string place = detail::JoinPlace(path, i);
            const Value itsRow = places[i] ? Value(before.rows[*places[i]]) : std::nullopt;
            const auto its = was && places[i] ? std::optional((*was)[*places[i]]) : std::nullopt;
            isMoved |= now && its && !LooksSame((*now)[i], *its);
            ImGui::PushID(std::to_string(i).c_str());
            ImGui::Separator();
            WhatItGives(field, rows[i], names, before, columns, place, cell.isInFile && !places[i]);
            if (beside[i].isPlain && columns.besideWide > 0 && !beside[i].all.empty()) InLine(*beside[i].all.front(), rows[i], itsRow, columns, place);
            if (showsWeights) Weight(field, rows[i], itsRow, columns, place);
            else Chance((*now)[i], its, rows.size(), columns, place);
            if (now) Bar((*now)[i], its, columns, IsLast(path, i));
            ImGui::SameLine(columns.right - ImGui::GetFrameHeight());
            if (IconButton("close", speech_("field.remove"), "###field.remove")) edits.made.push_back({place, Everyones("null"), FieldEdits::Act::RemoveRow});
            if (IsWithin(shown_.reveal, place)) ImGui::SetScrollHereY();
            if (!beside[i].isPlain || (columns.besideWide == 0 && !beside[i].all.empty())) {
                const Cell row{rows[i], itsRow, places[i].has_value()};
                Rows under = RowsOfCase(of, {row});
                under.unsaid = {&WeightOf(field), NamedBy(of, rows[i])};
                ImGui::Indent(kGroupIndent);
                Draw(under, {row}, place);
                ImGui::Unindent(kGroupIndent);
            }
            if (shown_.chances->refused && shown_.chances->refused->row == place) {
                const double asked = shown_.chances->refused->chance;
                ColoredWrapped(color::kError, speech_(asked <= 0 ? "field.chance_none" : asked >= 1 ? "field.chance_all" : "field.chance_too_fine"));
            }
            for (std::size_t one = 0; one < isSaid_.size(); ++one) {
                if (isSaid_[one] || !IsWithin(shown_.problems[one].member, place)) continue;
                Say(shown_.problems[one]);
                isSaid_[one] = true;
            }
            ImGui::PopID();
        }
        ImGui::Separator();
        const auto start = StartOf(of);
        ImGui::BeginDisabled(!start || !now); // a wrong weight can make no room
        if (ImGui::Button(AddsOne(of).c_str())) ImGui::OpenPopup("add");
        ImGui::EndDisabled();
        if (const auto row = start ? Chosen("add", field, *start, names, before) : std::nullopt) {
            edits.made.push_back({detail::JoinPlace(path, rows.size()), Everyones(*row), FieldEdits::Act::AddRow});
        }
        if (isMoved && !showsWeights) {
            const std::string line = speech_("field.black_line");
            BesideIfRoom(line);
            ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), columns.right - ImGui::CalcTextSize(line.c_str()).x));
            Colored(color::kMuted, line);
        }
        if (now) WhoGave(of, rows, *now, columns, path);
    }

    [[nodiscard]] bool IsLast(const std::string& path, const std::size_t row) const {
        return shown_.chances->last && shown_.chances->last->list == path && shown_.chances->last->row == row;
    }

    // The field that says what a row gives.
    static const Field* NamedBy(const Field& of, const Json::Value& row) {
        const Case& is = *CaseOf(of, row);
        return &*std::ranges::find(is.fields, is.by, &Field::name);
    }
    [[nodiscard]] std::string NameOfWhat(const Field& of, const Json::Value& row) const {
        const Field& by = *NamedBy(of, row);
        const auto named = row.AsObject()->Find(by.name);
        if (by.type == FieldType::Mark) return speech_(CaseOf(of, row)->label);
        return by.type == FieldType::Reference && Holds(by, named) ? TitleOf(by, std::string(*named->AsString())) : detail::TextOf(*named);
    }

    [[nodiscard]] Beside BesideOf(const Field& list, const Json::Value& row) const {
        const Field& of = list.fields.front();
        const Json::ObjectView object = *row.AsObject();
        const Field* const by = NamedBy(of, row);
        const Rows rows = RowsOfCase(of, {Cell{row, std::nullopt}});
        Beside beside;
        std::size_t known = 2; // the weight, and what it gives
        for (const Field* const field : rows.own) {
            if (field == by || field == &WeightOf(list)) continue;
            const auto value = object.Find(field->name);
            const bool belongs = MayBeIn(*field, object, shown_.referred.at);
            if (!value && !belongs) continue;
            known += value ? 1 : 0;
            beside.all.push_back(field);
            const bool isShort = field->type == FieldType::Span || field->type == FieldType::Integer || field->type == FieldType::Number;
            beside.isPlain &= belongs && isShort && Holds(*field, value);
        }
        // What is there and should not be is said under it.
        beside.isPlain &= beside.all.size() <= 1 && known == object.Size() && Holds(*by, object.Find(by->name));
        return beside;
    }

    [[nodiscard]] Columns ColumnsOf(const Field& of, const std::vector<Json::Value>& rows, const std::vector<Beside>& beside) const {
        constexpr float kWidestName = 280;
        constexpr float kNarrowestBar = 40;
        constexpr float kWidestBar = 230;
        constexpr float kChance = 86;
        const float side = ImGui::GetFrameHeight();
        const float gap = 2 * ImGui::GetStyle().ItemSpacing.x;
        const float inner = ImGui::GetStyle().ItemInnerSpacing.x;
        Columns columns;
        columns.left = ImGui::GetCursorPosX();
        const float room = ImGui::GetContentRegionAvail().x;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const bool goes = Goes(*NamedBy(of, rows[i]));
            const float wide = ImGui::CalcTextSize(NameOfWhat(of, rows[i]).c_str()).x + inner + ImGui::CalcTextSize(speech_("field.new").c_str()).x + (goes ? inner + side : 0);
            columns.name = std::min(std::max(columns.name, wide), kWidestName);
            if (!beside[i].all.empty()) columns.besideWide = std::max(columns.besideWide, ImGui::CalcTextSize(speech_(beside[i].all.front()->label).c_str()).x + inner + 2 * kNumberWide + 2 * inner + ImGui::CalcTextSize("~").x);
        }
        const float was = ImGui::CalcTextSize(speech_("field.was", {{"value", "00.0%"}}).c_str()).x;
        const auto rest = [&] { return room - columns.name - gap - columns.besideWide - gap - kChance - inner - side - gap - was - gap - side; };
        if (rest() < 0) columns.besideWide = 0;
        columns.beside = columns.left + columns.name + gap;
        columns.chance = columns.beside + columns.besideWide + (columns.besideWide > 0 ? gap : 0);
        columns.bar = columns.chance + kChance + inner + side + gap;
        columns.barWide = std::min(rest() - gap, kWidestBar);
        if (columns.barWide < kNarrowestBar) columns.barWide = 0;
        columns.was = columns.bar + (columns.barWide > 0 ? columns.barWide + gap : 0);
        columns.right = columns.was + was + gap + side;
        return columns;
    }

    void WhatItGives(const Field& list, const Json::Value& row, const std::vector<std::string>& names, const Before& before, const Columns& columns, const std::string& place,
                     const bool isNew) {
        const Field& of = list.fields.front();
        const Field& by = *NamedBy(of, row);
        const float inner = ImGui::GetStyle().ItemInnerSpacing.x;
        const auto named = row.AsObject()->Find(by.name);
        const bool goes = Goes(by) && Holds(by, named) && IsListed(by, *named->AsString());
        const std::string name = NameOfWhat(of, row);
        const std::string isNewSaid = isNew ? speech_("field.new") : std::string();
        const float after = (isNew ? inner + ImGui::CalcTextSize(isNewSaid.c_str()).x : 0) + (goes ? inner + ImGui::GetFrameHeight() : 0);
        const float wide = std::min(ImGui::CalcTextSize(name.c_str()).x, columns.name - after);
        ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, {0, 0.5F});
        if (ImGui::Selectable((name + "###what").c_str(), false, ImGuiSelectableFlags_None, {wide, ImGui::GetFrameHeight()})) ImGui::OpenPopup("another");
        ImGui::PopStyleVar();
        ImGui::SetItemTooltip("%s", speech_("field.give_another").c_str());
        if (const auto another = Chosen("another", list, detail::TextOf(row), names, before)) Change(place, *another);
        if (isNew) {
            ImGui::SameLine(0, inner);
            Colored(color::kWarning, isNewSaid);
        }
        if (!goes) return;
        ImGui::SameLine(0, inner);
        if (IconButton("forward", speech_("field.go"), "###field.go")) edits.goesTo = FieldEdits::Reference{by.list, by.byFile, std::string(*named->AsString())};
    }

    void InLine(const Field& field, const Json::Value& row, const Value& saved, const Columns& columns, const std::string& place) {
        const Json::Value value = *row.AsObject()->Find(field.name);
        const auto was = saved ? saved->AsObject()->Find(field.name) : std::nullopt;
        const std::string label = speech_(field.label);
        ImGui::SameLine(columns.beside);
        Label(was && !IsSame(value, was) ? color::kInk : color::kMuted, label, speech_(field.help));
        const float inner = ImGui::GetStyle().ItemInnerSpacing.x;
        const float at = columns.beside + ImGui::CalcTextSize(label.c_str()).x + inner;
        ImGui::SameLine(at);
        ImGui::SetNextItemWidth(field.type == FieldType::Span ? columns.beside + columns.besideWide - at : kNumberWide);
        ImGui::PushID(field.name.c_str());
        mixed_ = false;
        Edit(field, value, detail::Join(place, field.name));
        ImGui::PopID();
    }

    // What follows the value: back to the file's, and what that is.
    [[nodiscard]] bool GoesBack(const std::string& was, const bool can, const Columns& columns) {
        ImGui::SameLine(columns.was);
        Colored(color::kMuted, speech_("field.was", {{"value", was}}));
        if (!can) return false;
        ImGui::SameLine(columns.bar - 2 * ImGui::GetStyle().ItemSpacing.x - ImGui::GetFrameHeight());
        return IconButton("reset", speech_("field.back"), "###field.back");
    }
    void ToChance(const Columns& columns) const {
        ImGui::SameLine(columns.chance);
        ImGui::SetNextItemWidth(columns.bar - 2 * ImGui::GetStyle().ItemSpacing.x - ImGui::GetFrameHeight() - ImGui::GetStyle().ItemInnerSpacing.x - columns.chance);
    }

    void Chance(const double chance, const std::optional<double> was, const std::size_t size, const Columns& columns, const std::string& place) {
        constexpr double kLeast = 0.1;
        constexpr double kMost = 99.9;
        constexpr float kPerPixel = 0.1F;
        const auto give = [&](const double to) { edits.made.push_back({place, Everyones(Digits(to, "%.17g")), FieldEdits::Act::SetChance}); };
        const std::string says = Percent(chance);
        double shown = std::strtod(says.c_str(), nullptr);
        ToChance(columns);
        ImGui::BeginDisabled(size == 1); // it has all of it
        const bool moved = ImGui::DragScalar("##chance", ImGuiDataType_Double, &shown, kPerPixel, &kLeast, &kMost, "%.10g%%");
        const bool isTyped = ImGui::TempInputIsActive(ImGui::GetItemID());
        Followed();
        ImGui::EndDisabled();
        if (moved && std::isfinite(shown)) give((ImGui::IsMouseDown(ImGuiMouseButton_Left) ? std::round(shown * 10) / 10 : shown) / 100);
        if (!was || LooksSame(chance, *was)) return;
        if (!isTyped) Embolden(says + "%");
        if (GoesBack(Percent(*was) + "%", size > 1 && *was < 1, columns)) give(*was);
    }

    void Weight(const Field& list, const Json::Value& row, const Value& saved, const Columns& columns, const std::string& place) {
        std::int64_t weight = *row.AsObject()->Find(list.chances)->AsInt64();
        const std::string path = detail::Join(place, list.chances);
        ToChance(columns);
        if (Whole("##weight", weight, WeightOf(list), {})) Change(path, std::to_string(weight));
        const auto was = saved ? saved->AsObject()->Find(list.chances) : std::nullopt;
        if (was && !IsSame(was, row.AsObject()->Find(list.chances)) && GoesBack(TextOf(was), true, columns)) Change(path, TextOf(was));
    }

    // As wide as the chance, with a line where it was.
    static void Bar(const double chance, const std::optional<double> was, const Columns& columns, const bool isLast) {
        if (columns.barWide <= 0) return;
        constexpr float kHigh = 11;
        constexpr ImU32 kFull = IM_COL32(157, 184, 223, 255);
        ImGui::SameLine(columns.bar);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float middle = at.y + ImGui::GetFrameHeight() / 2;
        ImDrawList& list = *ImGui::GetWindowDrawList();
        const auto fill = [&](const double part, const ImU32 color) {
            list.AddRectFilled({at.x, middle - kHigh / 2}, {at.x + columns.barWide * static_cast<float>(part), middle + kHigh / 2}, color, 3);
        };
        fill(1, color::kSoft);
        fill(chance, isLast ? color::kBlue : kFull);
        if (was && !LooksSame(chance, *was)) {
            const float line = at.x + columns.barWide * static_cast<float>(*was);
            list.AddRectFilled({line - 1.5F, middle - kHigh}, {line + 1.5F, middle + kHigh}, color::kInk);
        }
        ImGui::Dummy({columns.barWide, ImGui::GetFrameHeight()});
    }

    // What became of the others with the last change, and a button that has one alone, that gives nothing, pay for it.
    void WhoGave(const Field& of, const std::vector<Json::Value>& rows, const std::vector<double>& now, const Columns& columns, const std::string& path) {
        const auto& last = shown_.chances->last;
        if (!last || last->list != path || last->before.size() != now.size() || last->row >= now.size()) return;
        const double change = now[last->row] - last->before[last->row];
        if (LooksSame(now[last->row], last->before[last->row])) return;
        const bool isTaken = change > 0;
        const auto isNothing = [&](const Json::Value& row) { return NamedBy(of, row)->type == FieldType::Mark; };
        const auto payer = static_cast<std::size_t>(std::ranges::find_if(rows, isNothing) - rows.begin());
        ImGui::PushStyleColor(ImGuiCol_ChildBg, color::kBlueSoft);
        ImGui::BeginChild("gave", {columns.right - columns.left, 0}, ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::AlignTextToFramePadding();
        ColoredWrapped(color::kBlue, speech_(isTaken ? "field.others_less" : "field.others_more", {{"count", std::to_string(now.size() - 1)}, {"change", Percent(std::abs(change)) + "%"}}));
        if (payer < rows.size() && payer != last->row) {
            const std::string name = NameOfWhat(of, rows[payer]);
            const bool isShort = last->before[payer] <= change * (1 + 1e-9);
            const std::string only = speech_(isTaken ? "field.only_less" : "field.only_more", {{"name", name}});
            if (isShort) ColoredWrapped(color::kMuted, speech_("field.payer_short", {{"name", name}, {"chance", Percent(last->before[payer]) + "%"}}));
            BesideIfRoom(only);
            ImGui::BeginDisabled(isShort);
            if (ImGui::Button((only + "###payer").c_str())) {
                edits.made.push_back({detail::JoinPlace(path, last->row), Everyones(Digits(now[last->row], "%.17g")), FieldEdits::Act::SetChance, payer});
            }
            ImGui::EndDisabled();
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }

    // What a row may give, of all cases, but not what one gives already: that row, made from this one, once it is chosen.
    std::optional<std::string> Chosen(const char* const popup, const Field& list, const std::string& from, const std::vector<std::string>& taken, const Before& before) {
        const Field& of = list.fields.front();
        ImGui::SetNextWindowSizeConstraints({320, 0}, {420, 380});
        if (!ImGui::BeginPopup(popup)) return std::nullopt;
        const bool isEntered = PartTyped();
        std::optional<std::string> chosen;
        for (const Case& one : of.cases) {
            const Field& by = *std::ranges::find(one.fields, one.by, &Field::name);
            const bool isMark = by.type == FieldType::Mark;
            bool isHeaded = isMark;
            for (const std::string& value : isMark ? std::vector<std::string>{"true"} : Listed(by)) {
                const std::string json = isMark ? value : Quoted(value);
                const std::string title = isMark ? speech_(one.label) : TitleOf(by, value);
                if (std::ranges::find(taken, one.by + json) != taken.end() || !(Contains(title, part_) || Contains(value, part_))) continue;
                if (!std::exchange(isHeaded, true)) Colored(color::kMuted, speech_(one.label));
                const bool isIt = ImGui::Selectable((title + "###" + one.by + value).c_str()) || (isEntered && !chosen);
                if (title != value && !isMark) {
                    ImGui::SameLine();
                    Colored(color::kMuted, value);
                }
                if (isIt) chosen = RowAs(list, from, one, json, before);
            }
        }
        if (chosen) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return chosen;
    }

    // A row that gives this in place of what it gave, with what goes with that.
    [[nodiscard]] std::optional<std::string> RowAs(const Field& list, const std::string& from, const Case& to, const std::string& value, const Before& before) const {
        const Field& of = list.fields.front();
        const auto row = Json::Parse(from);
        // As it is in the file again, it has what it had there, but for its chance.
        if (const auto there = std::ranges::find(before.names, to.by + value); there != before.names.end()) {
            const auto weight = row->Root().AsObject()->Find(list.chances);
            return *detail::WithMember(TextOf(before.rows[static_cast<std::size_t>(there - before.names.begin())]), list.chances,
                                       weight ? std::optional<std::string>(TextOf(weight)) : std::nullopt);
        }
        auto text = CaseOf(of, row->Root()) == &to ? std::optional(from) : AsCase(of, row->Root(), to, shown_.lists, shown_.referred.at);
        if (!text) return std::nullopt;
        const auto change = [&](const std::string& member, const std::string& is) {
            text = *detail::WithMember(*text, member, is == "null" ? std::nullopt : std::optional<std::string_view>(is));
        };
        change(to.by, value);
        for (const Field& field : to.fields) {
            const auto now = Json::Parse(*text);
            if (const auto follows = Following(field, *now->Root().AsObject(), to.by, shown_.lists, shown_.referred.at)) change(field.name, *follows);
        }
        return text;
    }

    // The field to type a part of a name into, on top of what is chosen from; whether Enter ended it.
    bool PartTyped() {
        if (ImGui::IsWindowAppearing()) {
            part_.clear();
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(-1);
        return ImGui::InputText("##part", &part_, ImGuiInputTextFlags_EnterReturnsTrue) && !part_.empty();
    }

    // Of several of different cases, only what all of them share.
    static Rows RowsOfCase(const Field& field, const std::vector<Cell>& cells) {
        Rows rows{All(field.fields)};
        const Case* const is = CaseOf(field, cells.front().now);
        const bool isMixed = std::ranges::any_of(cells, [&](const Cell& one) { return CaseOf(field, one.now) != is; });
        rows.showsForeign = !isMixed;
        const auto isIn = [](const std::vector<const Field*>& all, const std::string& name) {
            return std::ranges::any_of(all, [&](const Field* const one) { return one->name == name; });
        };
        if (is != nullptr && !isMixed) {
            for (const Field& own : is->fields) {
                rows.own.push_back(&own);
                if (own.name == is->by && own.type == FieldType::Mark && std::ranges::all_of(cells, [&](const Cell& one) { return Holds(own, one.now->AsObject()->Find(own.name)); })) {
                    rows.unsaid.push_back(&own);
                }
            }
        }
        for (const Case& other : field.cases) {
            for (const Field& one : other.fields) {
                if (!isIn(rows.own, one.name) && !isIn(rows.foreign, one.name)) rows.foreign.push_back(&one);
            }
        }
        return rows;
    }

    void Cases(const Field& field, const std::vector<Cell>& cells, const std::string& path) {
        const Case* const is = CaseOf(field, cells.front().now);
        const bool isMixed = std::ranges::any_of(cells, [&](const Cell& one) { return CaseOf(field, one.now) != is; });
        if (!ImGui::BeginCombo("##case", (isMixed ? several_ : is != nullptr ? speech_(is->label) : speech_("field.none")).c_str())) return;
        for (const Case& one : field.cases) {
            const bool isIt = !isMixed && is == &one;
            FieldEdits::Edit edit{path, {}};
            for (const Cell& cell : cells) edit.values.push_back(CaseOf(field, cell.now) == &one ? std::nullopt : AsCase(field, *cell.now, one, shown_.lists, shown_.referred.at));
            const bool can = isIt || std::ranges::any_of(edit.values, [](const auto& value) { return value.has_value(); });
            const bool isChosen = ImGui::Selectable((speech_(one.label) + "###" + one.by).c_str(), isIt, can ? ImGuiSelectableFlags_None : ImGuiSelectableFlags_Disabled);
            if (isChosen && !isIt) edits.made.push_back(std::move(edit));
        }
        ImGui::EndCombo();
    }

    // As StartValue, and a line of a record.
    std::optional<std::string> StartOf(const Field& field) const {
        if (field.type != FieldType::Line || field.line.empty() || shown_.id.empty()) return StartValue(field, shown_.lists, shown_.referred.at);
        return R"({"line": )" + Quoted(WithId(field.line, shown_.id)) + R"(, "text": ""})";
    }

    [[nodiscard]] bool Goes(const Field& field) const { return shown_.goes && field.type == FieldType::Reference && shown_.goes(field.list); }
    [[nodiscard]] std::vector<std::string> Listed(const Field& reference) const {
        const auto list = shown_.lists.find(ListKey(reference.list, reference.byFile));
        return list != shown_.lists.end() ? list->second : std::vector<std::string>{};
    }
    [[nodiscard]] bool IsListed(const Field& reference, const std::string_view id) const {
        const std::vector<std::string> all = Listed(reference);
        return std::ranges::find(all, id) != all.end();
    }
    // What it names is called; its id when that is not known.
    [[nodiscard]] std::string TitleOf(const Field& reference, const std::string& id) const {
        const std::string title = shown_.referred.titleOf ? shown_.referred.titleOf(reference.list, reference.byFile, id) : std::string();
        return title.empty() ? id : title;
    }

    // Whether it is a value of the field's type.
    static bool Holds(const Field& field, const Value& value) {
        if (!value) return false;
        switch (field.type) {
        case FieldType::Number:
        case FieldType::Angle: return value->AsDouble().has_value();
        case FieldType::Integer: return value->IsIntegerLiteral() && value->AsInt64();
        case FieldType::Boolean: return value->AsBool().has_value();
        case FieldType::Text:
        case FieldType::Id:
        case FieldType::Choice:
        case FieldType::Reference: return value->AsString().has_value();
        case FieldType::Color:
        case FieldType::Position:
        case FieldType::Size: return detail::ThreeNumbers(*value).has_value();
        case FieldType::Group:
        case FieldType::OneOf: return value->AsObject().has_value();
        case FieldType::List: return value->AsArray().has_value();
        case FieldType::Span: {
            const std::vector<Json::Value> both = RowsOf(value);
            return both.size() == 2 && std::ranges::all_of(both, [](const Json::Value& one) { return one.IsIntegerLiteral() && one.AsInt64(); });
        }
        case FieldType::Line: {
            const auto text = value->AsObject() ? value->AsObject()->Find("text") : std::nullopt;
            return text && text->AsString();
        }
        case FieldType::Mark: return value->AsBool() && *value->AsBool();
        case FieldType::Raw: break;
        }
        return false;
    }

    // Empty, what the field cannot be, or what is only shown; and what those that are can go on from. What drawBack draws
    // begins at right.
    void AsWritten(const Field& field, const std::vector<Cell>& cells, const std::string& path, const float right, const std::function<void()>& drawBack) {
        const Value& value = cells.front().now;
        const float at = ImGui::GetCursorPosX();
        ImGui::PushTextWrapPos(right);
        const bool hasOwn = IsApart() && shown_.apart->unset; // words for having none
        const std::string none = hasOwn ? *shown_.apart->unset : speech_("field.none");
        Colored(value || hasOwn ? color::kInk : color::kMuted, mixed_ ? several_ : !value ? none : field.type == FieldType::Mark && Holds(field, value) ? speech_("field.yes") : Holds(field, value) && value->AsString() ? std::string(*value->AsString()) : detail::TextOf(*value));
        ImGui::PopTextWrapPos();
        const auto start = std::ranges::all_of(cells, [&](const Cell& one) { return Holds(field, one.now); }) ? std::nullopt : StartOf(field);
        if (!start || (IsApart() && !value && !shown_.apart->canBeGiven)) return drawBack();
        const std::string fill = speech_("field.fill");
        // Under what is too long for it to go beside, and then under all of the row: there may be no room between either.
        const bool isBeside = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + ImGui::GetStyle().ItemSpacing.x + ButtonWidth(fill) <= right;
        if (isBeside) {
            ImGui::SameLine();
        } else {
            drawBack();
            ImGui::SetCursorPosX(at);
        }
        if (ImGui::Button((fill + "###field.fill").c_str())) {
            FieldEdits::Edit edit{path, {}};
            for (const Cell& one : cells) edit.values.push_back(Holds(field, one.now) ? std::nullopt : start);
            edits.made.push_back(std::move(edit));
        }
        if (isBeside) drawBack();
    }

    // The widget before this: whether it goes on being used. What it gives back at Escape is the text it began with, which
    // may not be the value there was.
    void Followed() {
        const bool isLeft = ImGui::IsItemDeactivated();
        const bool isEscape = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
        edits.goesOn |= ImGui::IsItemActive();
        edits.hasEnded |= isLeft && !isEscape;
        edits.isGivenUp |= isLeft && isEscape;
    }

    // Where several differ there is no number to begin at, so one is only typed; the field goes on as this until that ends.
    enum Typing : int { kNotTyped, kTyped, kGiven };
    int& TypingOf(const char* id) { return *ImGui::GetStateStorage()->GetIntRef(ImGui::GetID(id), kNotTyped); }

    std::string Typed(const char* id, const ImGuiInputTextFlags flags) {
        std::string text;
        ImGui::InputTextWithHint(id, several_.c_str(), &text, flags);
        Followed();
        int& typing = TypingOf(id);
        if (!ImGui::IsItemActive()) {
            typing = kNotTyped;
        } else if (typing == kNotTyped || (typing == kGiven && text.empty())) {
            edits.isGivenUp |= typing == kGiven; // emptied: several again
            typing = kTyped;
        }
        return text;
    }
    void Given(const char* id) {
        if (int& typing = TypingOf(id); typing == kTyped) typing = kGiven;
    }

    // Without a frame, and as wide as what it says, until it is used: then it has all of its column.
    void EditInCell(const Field& field, const Json::Value& value, const std::string& member, const std::string& text, const float right) {
        constexpr const char* kId = "##value";
        const ImGuiContext& context = *ImGui::GetCurrentContext();
        const ImGuiID id = ImGui::GetID(kId);
        // Also in the very frame it begins: what is typed into is what it says then.
        const bool isUsed = context.ActiveId == id || context.NavActivateId == id || (context.HoveredIdPreviousFrame == id && ImGui::IsMouseClicked(ImGuiMouseButton_Left));
        const float wide = ImGui::CalcTextSize(text.c_str()).x + 2 * kInCell;
        const float all = ImGui::GetContentRegionAvail().x;
        ImGui::SetCursorPosX(right - (isUsed ? all : std::min(wide, all)));
        ImGui::SetNextItemWidth(isUsed ? all : std::min(wide, all));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, isUsed ? 1.0F : 0.0F);
        ImGui::PushStyleColor(ImGuiCol_Border, color::kBlue);
        for (const ImGuiCol which : {ImGuiCol_FrameBg, ImGuiCol_Button}) ImGui::PushStyleColor(which, IM_COL32_BLACK_TRANS);
        if (field.type == FieldType::Boolean) {
            if (ImGui::Button((text + "###value").c_str())) Change(member, *value.AsBool() ? "false" : "true");
        } else if (field.type == FieldType::Integer) {
            std::int64_t whole = *value.AsInt64();
            if (Whole(kId, whole, field, {})) Change(member, std::to_string(whole));
        } else {
            const bool isAngle = field.type == FieldType::Angle;
            const char* const digits = isAngle ? kDegrees : kNumber;
            if (const auto to = Number(kId, *value.AsDouble(), field, digits, isUsed ? digits : text, isAngle ? kDegreesPerPixel : kMetresPerPixel, ScaleOf(field))) {
                Change(member, NumberText(field, *to));
            }
        }
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar();
    }

    // An angle to the digits the files have.
    static std::string NumberText(const Field& field, const double number) {
        return field.type == FieldType::Angle ? Digits(std::round(number * 1e7) / 1e7 + 0.0) : Digits(number);
    }

    std::optional<double> Number(const char* id, double number, const Field& field, const char* digits, const std::string& format, const float speed, const double scale) {
        if (mixed_ || TypingOf(id) != kNotTyped) {
            const std::string text = Typed(id, ImGuiInputTextFlags_CharsDecimal);
            char* end = nullptr;
            const double typed = std::strtod(text.c_str(), &end);
            if (end == text.c_str() || !std::isfinite(typed)) return std::nullopt;
            Given(id);
            return typed / scale;
        }
        double shown = std::strtod(Digits(number * scale, digits).c_str(), nullptr);
        const auto bound = [&](const std::optional<double>& one) { return one.value_or(0) * scale; };
        const double least = bound(field.min);
        const double most = bound(field.max);
        // A bound is for dragging; a number that is typed is taken and what is wrong with it said.
        const bool moved = ImGui::DragScalar(id, ImGuiDataType_Double, &shown, speed, field.min ? &least : nullptr, field.max ? &most : nullptr, format.c_str());
        Followed();
        if (!moved || !std::isfinite(shown)) return std::nullopt;
        // Dragged, to a tenth of a millimetre; typed, as it is.
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) shown = std::round(shown * 1e4) / 1e4 + 0.0;
        return shown / scale;
    }

    // A number between two buttons, each to the next step while it is held. Where several differ they go on from the first
    // of them: what is given is every one's, as it is of any field.
    void Steps(const Field& field, const double number, const std::string& path) {
        const float side = ImGui::GetFrameHeight();
        const float wide = std::max(ImGui::CalcItemWidth(), 2 * side);
        const auto button = [&](const char* id, const bool isUp) {
            // As it is written, which is what a bound is of. What is past a bound can still come back.
            const std::string text = NumberText(field, Stepped(field, number, isUp));
            const double to = std::strtod(text.c_str(), nullptr);
            const bool isPast = isUp ? field.max && to > *field.max : (field.min && to < *field.min) || (field.above && to <= *field.above);
            ImGui::BeginDisabled(isPast);
            // Held it goes on, also where a message that comes moves it from under the mouse.
            const bool isPressed = ImGui::ButtonEx(id, {side, 0}, ImGuiButtonFlags_PressedOnClick);
            const bool isHeld = ImGui::IsItemActive() && !ImGui::IsItemActivated() && ImGui::IsMouseClicked(ImGuiMouseButton_Left, true);
            Followed();
            ImGui::EndDisabled();
            if ((isPressed || isHeld) && !isPast) Change(path, text);
        };
        const bool isAngle = field.type == FieldType::Angle;
        const std::string unit = isAngle ? "°" : field.unit.empty() ? "" : kKeptTogether + field.unit;
        const std::string text = mixed_ ? several_ : (isAngle ? Degrees(field, number) : Digits(number)) + unit;
        button("<###less", false);
        ImGui::SameLine(0, 0);
        const ImVec2 low = ImGui::GetCursorScreenPos();
        const ImVec2 high{low.x + wide - 2 * side, low.y + side};
        ImGui::Dummy({high.x - low.x, side});
        ImGui::RenderFrame(low, high, ImGui::GetColorU32(ImGuiCol_FrameBg), true, 0);
        ImGui::RenderTextClipped(low, high, text.c_str(), nullptr, nullptr, {0.5F, 0.5F});
        ImGui::SameLine(0, 0);
        button(">###more", true);
    }

    void Three_(const Field& field, const Json::Value& value, const std::vector<Cell>& cells, const std::string& path) {
        const bool isPlace = field.type == FieldType::Position;
        const std::array<double, 3> three = *detail::ThreeNumbers(value);
        // What is not changed stays as it is written, each thing's own. One without three numbers has none of its own for
        // the other two: it keeps what it has.
        std::vector<std::vector<std::string>> written;
        for (const Cell& cell : cells) {
            auto& parts = written.emplace_back();
            if (!Holds(field, cell.now)) continue;
            for (const Json::Value one : *cell.now->AsArray()) parts.push_back(detail::TextOf(one));
        }
        Field bounds;
        if (!isPlace) bounds.min = kSmallest;
        const std::array names{std::string(isPlace ? "X" : speech_("field.wide")), speech_("field.high"), std::string(isPlace ? "Z" : speech_("field.deep"))};
        const float between = ImGui::GetStyle().ItemInnerSpacing.x;
        const float width = (RightEnd() - ImGui::GetCursorPosX() - 2 * between) / 3;
        bool changed = false;
        for (std::size_t i = 0; i < three.size(); ++i) {
            if (i > 0) ImGui::SameLine(0, between);
            ImGui::SetNextItemWidth(width);
            mixed_ = std::ranges::any_of(cells, [&](const Cell& one) {
                const auto its = one.now ? detail::ThreeNumbers(*one.now) : std::nullopt;
                return !its || (*its)[i] != three[i];
            });
            const auto number = Number(("##" + std::to_string(i)).c_str(), three[i], bounds, kNumber, Format(names[i], mixed_ ? several_.c_str() : kNumber, {}), kMetresPerPixel, 1);
            if (mixed_) ImGui::SetItemTooltip("%s", names[i].c_str()); // no room beside what it says
            if (!number) continue;
            for (auto& parts : written) {
                if (!parts.empty()) parts[i] = Digits(*number);
            }
            changed = true;
        }
        if (!changed) return;
        FieldEdits::Edit edit{path, {}};
        for (const auto& parts : written) {
            if (parts.empty()) edit.values.push_back(std::nullopt);
            else edit.values.push_back("[" + parts[0] + "," + parts[1] + "," + parts[2] + "]");
        }
        edits.made.push_back(std::move(edit));
    }

    // nameOf: what is shown for a value.
    void Choices(const std::string& now, const std::string& path, const std::vector<std::string>& choices, const std::function<std::string(const std::string&)>& nameOf,
                 const bool isFiltered) {
        if (!ImGui::BeginCombo("##value", (mixed_ ? several_ : nameOf(now)).c_str(), ImGuiComboFlags_HeightLarge)) return;
        bool isEntered = isFiltered && PartTyped();
        for (const std::string& value : choices) {
            const std::string name = nameOf(value);
            if (isFiltered && !Contains(name, part_)) continue;
            const bool isTaken = ImGui::Selectable((name + "###" + value).c_str(), !mixed_ && value == now) || std::exchange(isEntered, false);
            if (!isTaken) continue;
            if (mixed_ || value != now) Change(path, Quoted(value));
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndCombo();
    }

    bool Whole(const char* id, std::int64_t& whole, const Field& field, const std::string& unit) {
        const auto bound = [](const std::optional<double>& one) { return static_cast<std::int64_t>(one.value_or(0)); };
        const std::int64_t least = bound(field.min);
        const std::int64_t most = bound(field.max);
        const bool isChanged = ImGui::DragScalar(id, ImGuiDataType_S64, &whole, kWholePerPixel, field.min ? &least : nullptr, field.max ? &most : nullptr, Format({}, "%lld", unit).c_str());
        Followed();
        return isChanged;
    }

    // A value it Holds. isWritten: else it is what the field is without one.
    void Edit(const Field& field, const Json::Value& value, const std::string& path, const bool isWritten = true) {
        switch (field.type) {
        case FieldType::Number:
        case FieldType::Angle: {
            if (field.step) return Steps(field, *value.AsDouble(), path);
            const bool isAngle = field.type == FieldType::Angle;
            const char* digits = isAngle ? kDegrees : kNumber;
            const auto to = Number("##value", *value.AsDouble(), field, digits, mixed_ ? several_ : Format({}, digits, isAngle ? "°" : field.unit),
                                   isAngle ? kDegreesPerPixel : kMetresPerPixel, ScaleOf(field));
            if (to) Change(path, NumberText(field, *to));
            return;
        }
        case FieldType::Integer: {
            if (mixed_ || TypingOf("##value") != kNotTyped) {
                const auto to = Number("##value", 0, field, kNumber, several_, kWholePerPixel, 1);
                if (to && std::abs(*to) < 1e15) Change(path, std::to_string(std::llround(*to)));
                return;
            }
            std::int64_t whole = *value.AsInt64();
            if (Whole("##value", whole, field, field.unit)) Change(path, std::to_string(whole));
            return;
        }
        case FieldType::Span: {
            const std::vector<Json::Value> both = RowsOf(value);
            std::int64_t least = *both[0].AsInt64();
            std::int64_t most = *both[1].AsInt64();
            const float between = ImGui::GetStyle().ItemInnerSpacing.x;
            const float width = (ImGui::CalcItemWidth() - 2 * between - ImGui::CalcTextSize("~").x) / 2;
            ImGui::SetNextItemWidth(width);
            bool isGiven = Whole("##least", least, field, {});
            ImGui::SameLine(0, between);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("~");
            ImGui::SameLine(0, between);
            ImGui::SetNextItemWidth(width);
            isGiven |= Whole("##most", most, field, field.unit);
            if (isGiven) Change(path, "[" + std::to_string(least) + ", " + std::to_string(most) + "]");
            return;
        }
        case FieldType::Line: {
            std::string text = detail::StringOr(*value.AsObject(), "text");
            const bool isGiven = ImGui::InputText("##value", &text);
            Followed();
            ImGui::SetItemTooltip("%s", detail::StringOr(*value.AsObject(), "line").c_str());
            if (isGiven) Change(detail::Join(path, "text"), Quoted(text));
            return;
        }
        case FieldType::Boolean: {
            bool yes = *value.AsBool() && !mixed_; // the first click is a yes
            const std::string says = mixed_ ? several_ : speech_(yes ? "field.yes" : "field.no");
            if (!isWritten) {
                for (const ImGuiCol which : {ImGuiCol_Text, ImGuiCol_CheckMark}) ImGui::PushStyleColor(which, color::kMuted);
            }
            if (ImGui::Checkbox((says + "###value").c_str(), &yes)) Change(path, yes ? "true" : "false");
            if (!isWritten) ImGui::PopStyleColor(2);
            return;
        }
        case FieldType::Text:
        case FieldType::Id: {
            if (mixed_ || TypingOf("##value") != kNotTyped) {
                const std::string typed = Typed("##value", ImGuiInputTextFlags_None);
                if (typed.empty()) return;
                Given("##value");
                Change(path, Quoted(typed));
                return;
            }
            std::string text(*value.AsString());
            const bool isGiven = ImGui::InputText("##value", &text);
            Followed();
            if (isGiven) Change(path, Quoted(text));
            return;
        }
        case FieldType::Choice:
        case FieldType::Reference: {
            const bool isReference = field.type == FieldType::Reference;
            std::vector<std::string> choices = isReference ? Listed(field) : std::vector<std::string>{};
            for (const Choice& choice : field.choices) choices.push_back(choice.value);
            const auto nameOf = [&](const std::string& one) {
                if (isReference) return TitleOf(field, one) == one ? one : TitleOf(field, one) + "  " + one;
                const auto choice = std::ranges::find(field.choices, one, &Choice::value);
                return choice != field.choices.end() ? speech_(choice->label) : one;
            };
            if (isReference) ImGui::PushStyleColor(ImGuiCol_FrameBg, color::kBlueSoft);
            Choices(std::string(*value.AsString()), path, choices, nameOf, isReference);
            if (isReference) ImGui::PopStyleColor();
            return;
        }
        case FieldType::Color: {
            const std::array<double, 3> rgb = *detail::ThreeNumbers(value);
            std::array<float, 3> parts{};
            std::ranges::transform(rgb, parts.begin(), [](const double part) { return static_cast<float>(part); });
            if (ImGui::ColorEdit3("##value", parts.data(), ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_Float | ImGuiColorEditFlags_NoLabel)) {
                const auto part = [&](const std::size_t i) { return Digits(static_cast<double>(parts[i]), "%.3g"); };
                Change(path, "[" + part(0) + "," + part(1) + "," + part(2) + "]");
            }
            Followed();
            if (mixed_) {
                ImGui::SameLine();
                Colored(color::kMuted, several_);
            }
            return;
        }
        case FieldType::Position:
        case FieldType::Size:
        case FieldType::Group:
        case FieldType::List:
        case FieldType::OneOf:
        case FieldType::Mark:
        case FieldType::Raw: break;
        }
    }

    const Speech& speech_;
    const FieldsShown& shown_;
    const std::string several_;
    const float valuesAt_;
    bool mixed_ = false; // the row's, or the number's
    // The row of a list that is drawn, and its place as Named has it.
    struct RowIn final {
        std::string place;
        std::string named;
    };
    RowIn row_{};
    const ImGuiID folds_ = ImGui::GetID("folds");
    const ImGuiID foldsDrawn_ = ImGui::GetID("folds drawn");
    std::vector<bool> isSaid_; // each problem
    static inline std::string part_; // typed to find one among many; one is open at a time
};

} // namespace

std::string ValueText(const Speech& speech, const Field& field, const std::optional<Json::Value>& value) {
    if (!value) return speech("field.none");
    if (const auto is = value->AsBool()) return speech(*is ? "field.yes" : "field.no");
    if (const auto text = value->AsString()) {
        const auto choice = std::ranges::find(field.choices, *text, &Choice::value);
        return choice != field.choices.end() ? speech(choice->label) : std::string(*text);
    }
    if (const auto number = value->AsDouble(); number && field.type == FieldType::Angle) return Degrees(field, *number) + "°";
    return detail::TextOf(*value) + (field.unit.empty() ? "" : kKeptTogether + field.unit);
}

FieldEdits DrawFields(const Speech& speech, const FieldsShown& shown) {
    Fields fields(speech, shown);
    std::vector<Fields::Cell> cells;
    for (const FieldsShown::Thing& thing : shown.things) cells.push_back({thing.data, thing.saved, thing.saved.has_value()});
    Fields::Rows rows{Fields::All(shown.fields)};
    std::ranges::copy_if(rows.own, std::back_inserter(rows.unsaid), [&](const Field* const field) {
        return shown.apart ? field->name != shown.apart->field : std::ranges::find(shown.elsewhere, field->name) != shown.elsewhere.end();
    });
    fields.Draw(rows, cells, {});
    fields.SayTheRest();
    return std::move(fields.edits);
}

FieldEdits DrawCell(const Speech& speech, const CellShown& shown) {
    const std::vector<Field> noFields;
    const ListIds noLists;
    const Referred nobody;
    const FieldsShown alone{.fields = noFields, .things = {shown.thing}, .problems = shown.problems, .lists = noLists, .referred = nobody};
    Fields fields(speech, alone);
    fields.InCell(shown.field, FindValue(shown.thing.data, shown.member), shown.thing.saved ? FindValue(*shown.thing.saved, shown.member) : std::nullopt, shown.member);
    return std::move(fields.edits);
}

std::string NameOfPlace(const Speech& speech, const std::vector<Field>& fields, const Json::Value& data, const std::string_view member) {
    const auto steps = detail::StepsOf(member);
    if (!steps) return std::string(member);
    std::string path;
    std::vector<std::string> names;
    const Field* last = nullptr;
    for (const detail::PathStep& step : *steps) {
        if (const auto* const row = std::get_if<std::size_t>(&step)) {
            path = detail::JoinPlace(path, *row);
            const std::string list = std::exchange(names.back(), {});
            names.back() = (last != nullptr && last->type == FieldType::List ? speech(last->fields.front().label) : list) + " " + std::to_string(*row + 1);
            continue;
        }
        const std::string_view key = std::get<std::string_view>(step);
        path = detail::Join(path, key);
        const Field* const field = FindField(fields, data, path);
        if (field != nullptr && field == last) continue; // a line's text
        names.push_back(field != nullptr ? speech(field->label) : std::string(key));
        last = field;
    }
    std::string name;
    for (const std::string& one : names) name += (name.empty() ? "" : " / ") + one;
    return name;
}

void DrawUnknown(const Speech& speech, const std::string_view name, const std::string& value) {
    Unknown(speech, name, value, kValuesAt);
}

} // namespace editor::gui
