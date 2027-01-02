#pragma once

// A gyo.anim_events file (version 2): what happens at which second of the clips of the clip files it names.

#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::data {

struct ClipEvents final {
    struct Event final {
        std::string event;
        float seconds = 0.0F;
    };
    // The model's catalog id, and the name of its clip.
    std::string model;
    std::string clip;
    std::vector<Event> events;
};
// Each in the file's order. Throws std::runtime_error naming the file (what) for one that does not read.
[[nodiscard]] std::vector<ClipEvents> ParseAnimEvents(std::string_view text, const std::string& what);

// When the event happens in the clip of the model (its catalog id), in the file's order; the file need not name the clip.
// Throws std::runtime_error naming the file (what) for one that does not read.
[[nodiscard]] std::vector<float> EventSeconds(std::string_view text, const std::string& what, std::string_view model, std::string_view clip,
                                              std::string_view event);

} // namespace object_fps_pvp::data
