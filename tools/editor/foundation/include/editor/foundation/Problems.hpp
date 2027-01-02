#pragma once

#include "editor/foundation/Words.hpp"

#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// What is wrong with a document, from the editor's own checks and from the game's.
namespace editor {

enum class Severity : std::uint8_t {
    Error = 1, // the game cannot read it, or it names what is not there: it stays a draft
    Warning,   // the author should know
};

struct Problem final {
    Severity severity = Severity::Error;
    // The content file; empty when it is not known.
    std::string path{};
    // The object of the scene, by its id.
    std::optional<std::uint64_t> object{};
    // The field, '.' into a group; may be one the description does not have.
    std::string member{};
    // The editor's words, or the game's own sentence.
    std::variant<Phrase, LocalText> message{};
    // For looking into it: the game's English message.
    std::string detail{};

    [[nodiscard]] std::string Message(const Words& words, Language language) const;
};

using Problems = std::vector<Problem>;

// A line each, in English, for a command line.
void Print(std::ostream& out, const Problems& problems, const Words& words);

// The editor's own, then the game's: what the editor says itself is not said again.
[[nodiscard]] Problems Together(const Problems& own, const Problems& games);

// Files in one line, for a sentence.
[[nodiscard]] std::string Listed(const std::vector<std::string>& files);

[[nodiscard]] bool HasErrorIn(const Problems& problems, std::string_view path);

} // namespace editor
