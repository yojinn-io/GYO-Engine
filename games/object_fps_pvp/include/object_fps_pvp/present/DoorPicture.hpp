#pragma once

// How the Client shows a door (interact-door declaration section 8): the Match turns a door at once (its state is
// open or shut, the walls change in one step); the picture swings to it over a while. Content, so it is edited
// without code: ui/doors.json.

#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::present {

// ui/doors.json (version 1): how long a swing from shut to open (or back) takes on screen (none: the picture does not
// swing, it is at the door's state at once).
struct DoorPictureSettings final {
    std::optional<float> swingSeconds;
};

// A member it does not know is an error.
[[nodiscard]] std::optional<DoorPictureSettings> ParseDoorPictureSettings(const std::string& text, std::string& error);

// What the settings do not write, one line each: the member and what so does not show.
[[nodiscard]] std::vector<std::string> LeftOut(const DoorPictureSettings& settings);

// How far a door's picture is turned (0: shut, 1: open) after `seconds` more toward its state: at the settings' pace,
// never past it.
[[nodiscard]] float SwingToward(float turned, bool open, double seconds, const DoorPictureSettings& settings) noexcept;

} // namespace object_fps_pvp::present
