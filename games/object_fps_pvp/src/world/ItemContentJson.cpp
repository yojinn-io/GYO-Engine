#include "world/ItemContentJson.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"

#include <optional>
#include <stdexcept>

namespace object_fps_pvp::world {

std::uint32_t ReadItemNamed(const GYO::Engine::Json::ObjectView& what, const ItemTables& tables, const std::string& at) {
    const std::string id = data::String(data::Member(what, "item"), at + ".item");
    const std::optional<std::uint32_t> definition = FindItem(tables, id);
    if (!definition) throw std::runtime_error(at + ".item '" + id + "' is no item's id");
    const sim::WeaponRules* weapon = BaseWeaponRules(tables, Item{*definition});
    const bool magazine = weapon != nullptr && weapon->magazine.has_value();
    const bool stacks = tables.items[*definition].stack.has_value();
    if (magazine && !data::HasMember(what, "rounds")) throw std::runtime_error(at + ".rounds is missing for a weapon with a magazine");
    if (!magazine && data::HasMember(what, "rounds")) throw std::runtime_error(at + ": rounds for an item without a magazine");
    if (stacks && !data::HasMember(what, "count")) throw std::runtime_error(at + ".count is missing for an item that stacks");
    if (!stacks && data::HasMember(what, "count")) throw std::runtime_error(at + ": count for an item that does not stack");
    return *definition;
}

} // namespace object_fps_pvp::world
