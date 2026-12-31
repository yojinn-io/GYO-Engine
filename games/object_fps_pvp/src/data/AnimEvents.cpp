#include "data/AnimEvents.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::data {

std::vector<float> EventSeconds(const std::string_view text, const std::string& what, const std::string_view model, const std::string_view clip,
                                const std::string_view event) {
    constexpr int kVersion = 2;
    try {
        const auto document = ParseDocument(text);
        const auto file = AsObject(document.Root(), "the animation events");
        if (Integer(Member(file, "version"), "version") != kVersion) throw std::runtime_error("unsupported version");
        const auto clips = Member(file, "clips").AsArray();
        if (!clips) throw std::runtime_error("clips is not an array");
        std::vector<float> seconds;
        for (const auto item : *clips) {
            const auto entry = AsObject(item, "a clip's events");
            if (String(Member(entry, "model_asset_id"), "model_asset_id") != model || String(Member(entry, "clip"), "clip") != clip) continue;
            const auto events = Member(entry, "events").AsArray();
            if (!events) throw std::runtime_error("the events of the clip '" + std::string(clip) + "' are not an array");
            for (const auto one : *events) {
                const auto fields = AsObject(one, "an event");
                if (String(Member(fields, "event"), "event") == event) seconds.push_back(static_cast<float>(Number(Member(fields, "seconds"), "seconds")));
            }
        }
        return seconds;
    } catch (const std::runtime_error& failure) {
        throw std::runtime_error(what + ": " + failure.what());
    }
}

} // namespace object_fps_pvp::data
