#include "editor/foundation/Problems.hpp"

#include <algorithm>
#include <ostream>

namespace editor {

std::string Problem::Message(const Words& words, const Language language) const {
    if (const auto* sentence = std::get_if<LocalText>(&message)) return sentence->In(language);
    return words.Text(std::get<Phrase>(message), language);
}

Problems Together(const Problems& own, const Problems& games) {
    Problems all = own;
    std::ranges::copy_if(games, std::back_inserter(all), [&](const Problem& game) {
        return std::ranges::none_of(own, [&](const Problem& one) {
            return one.severity == Severity::Error && one.object == game.object && one.member == game.member && one.path == game.path;
        });
    });
    return all;
}

std::string Listed(const std::vector<std::string>& files) {
    std::string all;
    for (const std::string& file : files) all += (all.empty() ? "" : ", ") + file;
    return all;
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
