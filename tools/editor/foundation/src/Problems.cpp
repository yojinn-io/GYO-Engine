#include "editor/foundation/Problems.hpp"

#include <algorithm>
#include <ostream>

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

void Print(std::ostream& out, const Problems& problems, const Words& words) {
    for (const Problem& problem : problems) {
        out << (problem.severity == Severity::Error ? "error" : "warning");
        if (!problem.path.empty()) out << ' ' << problem.path;
        if (problem.object) out << ' ' << *problem.object;
        if (!problem.member.empty()) out << ' ' << problem.member;
        out << ": " << problem.Message(words, Language::English);
        if (!problem.detail.empty()) out << " (" << problem.detail << ')';
        out << '\n';
    }
}

} // namespace editor
