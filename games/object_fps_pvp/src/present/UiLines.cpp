#include "object_fps_pvp/present/UiLines.hpp"

#include "data/JsonFields.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace {

// A line the game knows: its id and the placeholders its text may use.
struct LineKind final {
    std::string_view id;
    std::vector<std::string_view> placeholders;
};

const std::array<LineKind, kUiLines>& Kinds() {
    static const std::array<LineKind, kUiLines> kinds{{
        {"prompt.door.open", {"key"}},
        {"prompt.door.close", {"key"}},
        {"prompt.pickup", {"key"}},
        {"prompt.pickup.full", {}},
        {"prompt.merchant", {"key"}},
        {"prompt.stash", {"key"}},
        {"prompt.deploy", {"key"}},
        {"prompt.deploy.together", {"key", "ready", "needed"}},
        {"item.count", {"name", "count"}},
        {"item.rounds", {"name", "rounds"}},
    }};
    return kinds;
}

const LineKind& KindOf(const UiLine line) { return Kinds()[static_cast<std::size_t>(line)]; }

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
            const auto known = std::find_if(Kinds().begin(), Kinds().end(), [&](const LineKind& kind) { return kind.id == id; });
            if (known == Kinds().end()) throw std::runtime_error(at + ": the line '" + id + "' is not one the game knows");
            std::optional<std::string>& slot = read.texts[static_cast<std::size_t>(known - Kinds().begin())];
            if (slot) throw std::runtime_error(at + ": the line '" + id + "' is written twice");
            std::string words = data::String(data::Member(object, "text"), at + ".text");
            if (words.empty() || words.size() > kMaxUiTextBytes) throw std::runtime_error(at + ".text is 1 to 256 bytes");
            ForEachPlaceholder(words, at + ".text", [&](std::size_t, std::size_t, const std::string_view name) {
                if (std::find(known->placeholders.begin(), known->placeholders.end(), name) == known->placeholders.end()) {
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

std::optional<std::string> Say(const UiLines& lines, const UiLine line, const std::initializer_list<Filled> values) {
    const std::optional<std::string>& text = lines.texts[static_cast<std::size_t>(line)];
    if (!text) return std::nullopt;
    std::string said;
    std::size_t copied = 0;
    ForEachPlaceholder(*text, std::string(LineId(line)), [&](const std::size_t open, const std::size_t close, const std::string_view name) {
        const auto value = std::find_if(values.begin(), values.end(), [&](const Filled& filled) { return filled.placeholder == name; });
        GYO_ASSERT(value != values.end() && "every placeholder a line has is given");
        said.append(*text, copied, open - copied);
        said += value->value;
        copied = close + 1;
    });
    said.append(*text, copied);
    return said;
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
