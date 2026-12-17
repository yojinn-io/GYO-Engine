#pragma once

#include "../Converter.hpp"

namespace asset_builder::detail {

// gyo.item_db version 1 (the item editor's item database) to object_fps_pvp's item table and item files.
[[nodiscard]] const Converter& ItemDbConverter();

} // namespace asset_builder::detail
