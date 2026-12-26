#include "editor/foundation/Problems.hpp"

#include <algorithm>

namespace editor {

std::string Problem::Message(const Words& words, const Language language) const {
    if (const auto* sentence = std::get_if<LocalText>(&message)) return sentence->In(language);
    return words.Text(std::get<Phrase>(message), language);
}

bool HasErrorIn(const Problems& problems, const std::string_view path) {
    return std::ranges::any_of(problems, [&](const Problem& problem) {
        return problem.severity == Severity::Error && problem.path == path;
    });
}

} // namespace editor
