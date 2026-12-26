#include "editor/foundation/Words.hpp"

#include "JsonRead.hpp"
#include "WordsText.hpp"

#include "engine/base/Assert.hpp"

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;

} // namespace

const std::string& LocalText::In(const Language language) const noexcept {
    const std::string& asked = language == Language::Japanese ? ja : en;
    const std::string& other = language == Language::Japanese ? en : ja;
    return asked.empty() ? other : asked;
}

Result<Words> Words::Parse(const std::string_view text) {
    auto document = detail::ReadFormat(text, "gyo.editor_words", "words");
    if (!document) return Base::Err(std::move(document).error());
    const auto list = detail::RequireArray(*document->Root().AsObject(), "words", "");
    if (!list) return Base::Err(list.error());
    Words words;
    for (const detail::Json::Value value : *list) {
        const auto object = value.AsObject();
        if (!object) return Base::Err(detail::Invalid("a word is not an object", "words"));
        auto word = detail::RequireString(*object, "word", "words");
        if (!word) return Base::Err(std::move(word).error());
        LocalText both = detail::LocalTextOf(value);
        if (both.ja.empty() || both.en.empty()) {
            return Base::Err(detail::Invalid(both.ja.empty() ? "a word has no ja" : "a word has no en", *word));
        }
        if (!words.words_.emplace(*word, std::move(both)).second) {
            return Base::Err(detail::Invalid("a word is written twice", *word));
        }
    }
    return words;
}

const Words& Words::Foundation() {
    static const Words words = [] {
        auto parsed = Parse(detail::FoundationWordsText());
        // The file is part of the program: a broken one is a Programmer Error (the tests read it).
        GYO_ASSERT(parsed.has_value());
        return std::move(*parsed);
    }();
    return words;
}

Result<Words> Words::With(const Words& other) const {
    Words both = *this;
    for (const auto& [word, text] : other.words_) {
        if (!both.words_.emplace(word, text).second) return Base::Err(detail::Invalid("a word is written twice", word));
    }
    return both;
}

std::string Words::Text(const std::string_view word, const Language language) const {
    const auto found = words_.find(word);
    return found == words_.end() ? std::string(word) : found->second.In(language);
}

std::string Words::Text(const Phrase& phrase, const Language language) const {
    std::string text = Text(phrase.word, language);
    for (const auto& [name, value] : phrase.values) {
        const std::string place = "{" + name + "}";
        // From after what was put in, so a value holding a place is not filled again.
        for (std::size_t at = text.find(place); at != std::string::npos; at = text.find(place, at + value.size())) {
            text.replace(at, place.size(), value);
        }
    }
    return text;
}

} // namespace editor
