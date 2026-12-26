#pragma once

#include "editor/foundation/Error.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The text people see. The editor's own is in words.json, one word a line with both languages beside each other, and the
// code names a word; the game's comes in both languages from the game. Which language is shown is chosen when the text
// is drawn, so switching it changes no document.
namespace editor {

enum class Language : std::uint8_t { Japanese = 1, English };

struct LocalText final {
    std::string ja;
    std::string en;

    // The other language's when this one has none.
    [[nodiscard]] const std::string& In(Language language) const noexcept;
    [[nodiscard]] bool Empty() const noexcept { return ja.empty() && en.empty(); }

    [[nodiscard]] friend bool operator==(const LocalText&, const LocalText&) = default;
};

// A word and what goes in its {name} places.
struct Phrase final {
    std::string word;
    std::vector<std::pair<std::string, std::string>> values;

    [[nodiscard]] friend bool operator==(const Phrase&, const Phrase&) = default;
};

class Words final {
public:
    // {"schema": "gyo.editor_words", "version": 1, "words": [{"word": …, "ja": …, "en": …}]}. InvalidFormat, naming the word, for one without both
    // languages or written twice.
    [[nodiscard]] static Result<Words> Parse(std::string_view text);
    // The foundation's own (foundation/words.json).
    [[nodiscard]] static const Words& Foundation();

    // The words of both. InvalidFormat, naming the word, when both have it.
    [[nodiscard]] Result<Words> With(const Words& other) const;

    [[nodiscard]] bool Has(std::string_view word) const { return words_.contains(word); }
    // The word itself when there is none: what is missing shows on the screen.
    [[nodiscard]] std::string Text(std::string_view word, Language language) const;
    [[nodiscard]] std::string Text(const Phrase& phrase, Language language) const;

private:
    std::map<std::string, LocalText, std::less<>> words_;
};

} // namespace editor
