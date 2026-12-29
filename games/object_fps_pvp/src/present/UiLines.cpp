#include "object_fps_pvp/present/UiLines.hpp"

#include "data/JsonFields.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace {

// A line the game knows: its id and the placeholders its text may use (and the game gives each time it says it).
struct LineKind final {
    std::string_view id;
    std::array<std::string_view, 3> placeholders{};
    std::size_t placeholderCount = 0;

    [[nodiscard]] constexpr bool Has(const std::string_view name) const {
        for (std::size_t i = 0; i < placeholderCount; ++i) {
            if (placeholders[i] == name) return true;
        }
        return false;
    }
};

// In UiLine's order.
constexpr std::array<LineKind, kUiLines> kKinds{{
    {"prompt.door.open", {}, 0},
    {"prompt.door.close", {}, 0},
    {"prompt.switch.on", {}, 0},
    {"prompt.switch.off", {}, 0},
    {"prompt.pickup", {}, 0},
    {"prompt.pickup.full", {}, 0},
    {"prompt.pickup.hold", {}, 0},
    {"prompt.search", {}, 0},
    {"prompt.hold.stopped", {}, 0},
    {"prompt.hold.failed", {}, 0},
    {"prompt.reload", {}, 0},
    {"prompt.no_rounds", {}, 0},
    {"prompt.merchant", {}, 0},
    {"prompt.stash", {}, 0},
    {"prompt.deploy", {}, 0},
    {"prompt.deploy.together", {"ready", "needed"}, 2},
    {"prompt.deploy.alone", {}, 0},
    {"prompt.extract", {}, 0},
    {"item.count", {"name", "count"}, 2},
    {"item.rounds", {"name", "rounds"}, 2},
    {"item.left", {"count"}, 1},
    {"item.missed", {}, 0},
    {"item.drop", {}, 0},
    {"item.wear", {"item"}, 1},
    {"item.wear.taken", {"item"}, 1},
    {"item.not_here", {"item"}, 1},
    {"item.worn_first", {"item"}, 1},
    {"item.holds", {}, 0},
    {"item.window", {"item", "place"}, 2},
    {"item.place_of", {"holder", "slot"}, 2},
    {"item.put_away", {}, 0},
    {"refusal.item.no_player", {}, 0},
    {"refusal.item.not_playing", {}, 0},
    {"refusal.item.not_alive", {}, 0},
    {"refusal.item.gone", {}, 0},
    {"refusal.item.out_of_reach", {}, 0},
    {"refusal.item.no_such_slot", {}, 0},
    {"refusal.item.wrong_kind", {}, 0},
    {"refusal.item.cycle", {}, 0},
    {"refusal.item.too_deep", {}, 0},
    {"refusal.item.slot_taken", {}, 0},
    {"refusal.item.bad_count", {}, 0},
    {"refusal.item.not_revealed", {}, 0},
    {"refusal.item.worn_from_save", {}, 0},
    {"refusal.item.not_empty", {}, 0},
    {"refusal.item.not_allowed_here", {}, 0},
    {"refusal.stash.no_entry", {}, 0},
    {"refusal.stash.unknown_item", {"item"}, 1},
    {"refusal.stash.bad_state", {"item", "reason"}, 2},
    {"refusal.stash.no_slot", {}, 0},
    {"refusal.stash.no_room", {}, 0},
    {"refusal.stash.carried_stage", {}, 0},
    {"refusal.stash.unsettled", {}, 0},
    {"stash.put_away", {"item"}, 1},
    {"stash.moved", {"item", "slot"}, 2},
    {"stash.count", {"count"}, 1},
    {"team.wait", {"settled", "connected"}, 2},
    {"team.leave", {}, 0},
    {"console.no_hit_shapes", {}, 0},
    {"console.no_usables", {}, 0},
    {"settings.developer.on", {"folder"}, 1},
}};

// The lines named by the game's data: <prefix><name>, the name data::IsLineName, no placeholder.
struct NamedLines final {
    std::string_view prefix;
    // What the name is of, as an error says it.
    std::string_view of;
    std::map<std::string, std::string, std::less<>> UiLines::*texts;
};
constexpr NamedLines kSlots{"slot.", "slot", &UiLines::slots};
constexpr NamedLines kHolders{"holder.", "holder", &UiLines::holders};
constexpr NamedLines kMonsters{"monster.", "monster", &UiLines::monsters};
constexpr std::array kNamed{kSlots, kHolders, kMonsters};

constexpr bool EveryLineHasAnId() {
    for (const LineKind& kind : kKinds) {
        if (kind.id.empty()) return false;
    }
    return true;
}
static_assert(EveryLineHasAnId(), "each UiLine has its row in kKinds");

constexpr bool NoLineReadsAsNamed() {
    for (const LineKind& kind : kKinds) {
        for (const NamedLines& named : kNamed) {
            if (kind.id.starts_with(named.prefix)) return false;
        }
    }
    return true;
}
static_assert(NoLineReadsAsNamed(), "a line named as those the game's data names would be read as one of them");

const std::array<LineKind, kUiLines>& Kinds() { return kKinds; }

const LineKind& KindOf(const UiLine line) { return kKinds[static_cast<std::size_t>(line)]; }

// Each placeholder of a text in order ({name}: name), calling each for it; an unmatched brace is an error.
template <typename Each>
void ForEachPlaceholder(const std::string_view text, const std::string& what, Each each) {
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t open = text.find_first_of("{}", at);
        if (open == std::string_view::npos) return;
        if (text[open] == '}') throw std::runtime_error(what + " has a } that closes no placeholder");
        const std::size_t close = text.find_first_of("{}", open + 1);
        if (close == std::string_view::npos || text[close] == '{') throw std::runtime_error(what + " has a { that opens no placeholder");
        each(open, close, text.substr(open + 1, close - open - 1));
        at = close + 1;
    }
}

std::vector<std::string> LeftOutNamed(const UiLines& lines, const NamedLines& named, const std::span<const std::string> names) {
    std::vector<std::string> left;
    for (const std::string& name : names) {
        if ((lines.*named.texts).contains(name)) continue;
        left.push_back("the line " + std::string(named.prefix) + name + " (the " + std::string(named.of) + "'s name does not show)");
    }
    return left;
}

std::optional<std::string> LabelOf(const UiLines& lines, const NamedLines& named, const std::string_view name) {
    const auto found = (lines.*named.texts).find(name);
    if (found == (lines.*named.texts).end()) return std::nullopt;
    return found->second;
}

} // namespace

std::string_view LineId(const UiLine line) noexcept { return KindOf(line).id; }

std::optional<UiLines> ParseUiLines(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the lines");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        const auto lines = data::Member(json, "lines").AsArray();
        if (!lines) throw std::runtime_error("lines is not an array");
        UiLines read;
        std::size_t index = 0;
        for (const auto entry : *lines) {
            const std::string at = "lines[" + std::to_string(index++) + "]";
            const auto object = data::AsObject(entry, at);
            data::OnlyMembers(object, {"line", "text"}, at);
            const std::string id = data::String(data::Member(object, "line"), at + ".line");
            std::string words = data::String(data::Member(object, "text"), at + ".text");
            if (words.empty() || words.size() > kMaxUiTextBytes) throw std::runtime_error(at + ".text is 1 to 256 bytes");
            const auto named = std::find_if(kNamed.begin(), kNamed.end(), [&](const NamedLines& lines) { return id.starts_with(lines.prefix); });
            if (named != kNamed.end()) {
                const std::string name = id.substr(named->prefix.size());
                if (!data::IsLineName(name)) throw std::runtime_error(at + ": the line '" + id + "' names no " + std::string(named->of) + " (a to z, 0 to 9 and _)");
                ForEachPlaceholder(words, at + ".text", [&](std::size_t, std::size_t, const std::string_view placeholder) {
                    throw std::runtime_error(at + ".text: the line '" + id + "' has no placeholder {" + std::string(placeholder) + "}");
                });
                if (!(read.*named->texts).emplace(name, std::move(words)).second) throw std::runtime_error(at + ": the line '" + id + "' is written twice");
                continue;
            }
            const auto known = std::find_if(Kinds().begin(), Kinds().end(), [&](const LineKind& kind) { return kind.id == id; });
            if (known == Kinds().end()) throw std::runtime_error(at + ": the line '" + id + "' is not one the game knows");
            std::optional<std::string>& slot = read.texts[static_cast<std::size_t>(known - Kinds().begin())];
            if (slot) throw std::runtime_error(at + ": the line '" + id + "' is written twice");
            ForEachPlaceholder(words, at + ".text", [&](std::size_t, std::size_t, const std::string_view name) {
                if (!known->Has(name)) {
                    throw std::runtime_error(at + ".text: the line '" + id + "' has no placeholder {" + std::string(name) + "}");
                }
            });
            slot = std::move(words);
        }
        return read;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::vector<std::string> LeftOut(const UiLines& lines) {
    std::vector<std::string> left;
    for (std::size_t i = 0; i < kUiLines; ++i) {
        if (!lines.texts[i]) left.push_back("the line " + std::string(Kinds()[i].id) + " (what it says does not show)");
    }
    return left;
}

std::vector<std::string> LeftOutSlots(const UiLines& lines, const std::span<const std::string> slots) { return LeftOutNamed(lines, kSlots, slots); }

std::vector<std::string> LeftOutHolders(const UiLines& lines, const std::span<const std::string> names) { return LeftOutNamed(lines, kHolders, names); }

std::vector<std::string> LeftOutMonsters(const UiLines& lines, const std::span<const std::string> names) { return LeftOutNamed(lines, kMonsters, names); }

std::optional<std::string> SlotLabel(const UiLines& lines, const std::string_view slot) { return LabelOf(lines, kSlots, slot); }

std::optional<std::string> HolderLabel(const UiLines& lines, const std::string_view name) { return LabelOf(lines, kHolders, name); }

std::optional<std::string> MonsterLabel(const UiLines& lines, const std::string_view character) { return LabelOf(lines, kMonsters, character); }

std::optional<std::string> Say(const UiLines& lines, const UiLine line, const std::span<const Filled> values) {
    // The game gives what the line has, whatever the file's text uses (a program's error otherwise).
    GYO_ASSERT(values.size() == KindOf(line).placeholderCount && "every placeholder of the line is given, once");
    for (const Filled& filled : values) GYO_ASSERT(KindOf(line).Has(filled.placeholder) && "only placeholders the line has are given");
    const std::optional<std::string>& text = lines.texts[static_cast<std::size_t>(line)];
    if (!text) return std::nullopt;
    std::string said;
    std::size_t copied = 0;
    ForEachPlaceholder(*text, std::string(LineId(line)), [&](const std::size_t open, const std::size_t close, const std::string_view name) {
        const auto value = std::find_if(values.begin(), values.end(), [&](const Filled& filled) { return filled.placeholder == name; });
        GYO_ASSERT(value != values.end() && "the file's placeholders are the line's (ParseUiLines)");
        said.append(*text, copied, open - copied);
        said += value->value;
        copied = close + 1;
    });
    said.append(*text, copied);
    return said;
}

std::optional<std::string> Say(const UiLines& lines, const UiLine line, const std::initializer_list<Filled> values) {
    return Say(lines, line, std::span<const Filled>(values.begin(), values.size()));
}


std::string ItemLabel(const UiLines& lines, const std::string_view name, const std::uint32_t rounds, const std::uint32_t count) {
    std::optional<std::string> said;
    if (count != 0) {
        said = Say(lines, UiLine::ItemCount, {{"name", std::string(name)}, {"count", std::to_string(count)}});
    } else if (rounds != 0) {
        said = Say(lines, UiLine::ItemRounds, {{"name", std::string(name)}, {"rounds", std::to_string(rounds)}});
    }
    return said ? std::move(*said) : std::string(name);
}

std::string ItemName(const std::vector<sim::ItemDefinition>& items, const std::string_view id) {
    const auto found = std::find_if(items.begin(), items.end(), [&](const sim::ItemDefinition& item) { return item.id == id; });
    return found != items.end() ? found->name.text : std::string(id);
}

} // namespace object_fps_pvp::present
