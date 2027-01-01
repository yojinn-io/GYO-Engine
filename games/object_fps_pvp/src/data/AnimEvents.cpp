#include "data/AnimEvents.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::data {

std::vector<ClipEvents> ParseAnimEvents(const std::string_view text, const std::string& what) {
    constexpr int kVersion = 2;
    try {
        const auto document = ParseDocument(text);
        const auto file = AsObject(document.Root(), "the animation events");
        if (Integer(Member(file, "version"), "version") != kVersion) throw std::runtime_error("unsupported version");
        const auto clips = Member(file, "clips").AsArray();
        if (!clips) throw std::runtime_error("clips is not an array");
        std::vector<ClipEvents> read;
        for (const auto item : *clips) {
            const auto entry = AsObject(item, "a clip's events");
            ClipEvents& clip = read.emplace_back(ClipEvents{String(Member(entry, "model_asset_id"), "model_asset_id"), String(Member(entry, "clip"), "clip"), {}});
            const auto events = Member(entry, "events").AsArray();
            if (!events) throw std::runtime_error("the events of the clip '" + clip.clip + "' are not an array");
            for (const auto one : *events) {
                const auto fields = AsObject(one, "an event");
                clip.events.push_back({String(Member(fields, "event"), "event"), static_cast<float>(Number(Member(fields, "seconds"), "seconds"))});
            }
        }
        return read;
    } catch (const std::runtime_error& failure) {
        throw std::runtime_error(what + ": " + failure.what());
    }
}

std::vector<float> EventSeconds(const std::string_view text, const std::string& what, const std::string_view model, const std::string_view clip,
                                const std::string_view event) {
    std::vector<float> seconds;
    for (const ClipEvents& of : ParseAnimEvents(text, what)) {
        if (of.model != model || of.clip != clip) continue;
        for (const ClipEvents::Event& one : of.events) {
            if (one.event == event) seconds.push_back(one.seconds);
        }
    }
    return seconds;
}

} // namespace object_fps_pvp::data
