#include "editor/foundation/Problems.hpp"

namespace editor {

std::string Problem::Message(const Words& words, const Language language) const {
    if (const auto* sentence = std::get_if<LocalText>(&message)) return sentence->In(language);
    return words.Text(std::get<Phrase>(message), language);
}

} // namespace editor
