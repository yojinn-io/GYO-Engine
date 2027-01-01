#include "object_fps_pvp/present/SegmentSound.hpp"

#include "data/JsonFields.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <vector>

namespace object_fps_pvp::present {

namespace {

// As loud as a cue may be written (audio/sfx.json).
constexpr float kLoudest = 4.0F;

std::vector<std::string> WordsOf(const std::string_view text) {
    std::vector<std::string> words;
    std::size_t at = 0;
    while ((at = text.find_first_not_of(' ', at)) != std::string_view::npos) {
        const std::size_t end = std::min(text.find(' ', at), text.size());
        words.emplace_back(text.substr(at, end - at));
        at = end;
    }
    return words;
}

// A number as the content's files write it.
float NumberOf(const std::string& written, const std::string& name) {
    const auto document = data::ParseDocument(written);
    return data::NonNegative(document.Root(), name);
}

} // namespace

std::optional<SegmentSound> ParseSegmentSound(const std::string_view payload, const SoundSettings& settings, std::string& error) {
    error.clear();
    try {
        const std::vector<std::string> words = WordsOf(payload);
        if (words.empty()) throw std::runtime_error("no sound group is written");
        const std::optional<std::size_t> group = FindGroup(settings, words.front());
        if (!group) throw std::runtime_error("the sound settings have no group '" + words.front() + "'");
        SegmentSound sound;
        sound.group = *group;
        std::set<std::string> written;
        for (std::size_t i = 1; i < words.size(); ++i) {
            const std::size_t sign = words[i].find('=');
            const std::string name = words[i].substr(0, sign);
            if (sign == std::string::npos || (name != "volume" && name != "in" && name != "out")) {
                throw std::runtime_error("'" + words[i] + "' is not volume=, in= or out=");
            }
            if (!written.insert(name).second) throw std::runtime_error(name + " is written twice");
            const float value = NumberOf(words[i].substr(sign + 1), name);
            if (name == "volume" && value > kLoudest) throw std::runtime_error("volume is over 4");
            if (name == "volume") sound.volume = value;
            if (name == "in") sound.fadeIn = value;
            if (name == "out") sound.fadeOut = value;
        }
        return sound;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::present
