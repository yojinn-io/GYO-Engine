#pragma once

#include "../Converter.hpp"

namespace asset_builder::detail {

// gyo.model_events version 1 to object_fps_pvp's gyo.anim_events version 2 and gyo.event_sounds version 2.
[[nodiscard]] const Converter& ModelEventsConverter();

} // namespace asset_builder::detail
