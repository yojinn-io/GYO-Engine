#pragma once

// Reading a list of equipment slots from JSON, shared by the character's equipment_slots (character.json) and an item's
// container (item.json): one shape, one reading.

#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include "engine/json/Document.hpp"

#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

// The slots of list, in its order. Throws std::runtime_error, its text starting with what: list not an array; a slot not
// an object of name, kind and optionally wield and wear (false without them); a name or kind not of 1 to 32 bytes; wield
// or wear not a boolean; two slots of one name.
[[nodiscard]] std::vector<EquipmentSlot> ReadEquipmentSlots(const GYO::Engine::Json::Value& list, std::string_view what);

} // namespace object_fps_pvp::sim
