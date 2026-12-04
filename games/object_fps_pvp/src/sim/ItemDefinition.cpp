#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include "object_fps_pvp/sim/WeaponRules.hpp"

#include "EquipmentSlotsJson.hpp"

#include "data/JsonFields.hpp"

#include <algorithm>
#include <stdexcept>

namespace object_fps_pvp::sim {

std::vector<EquipmentSlot> ReadEquipmentSlots(const GYO::Engine::Json::Value& list, const std::string_view what) {
    const std::string prefix(what);
    const auto array = list.AsArray();
    if (!array) throw std::runtime_error(prefix + " is not an array");
    std::vector<EquipmentSlot> slots;
    for (const auto item : array.value()) {
        const auto slot = data::AsObject(item, prefix + ": an equipment slot");
        data::OnlyMembers(slot, {"name", "kind"}, prefix + ": an equipment slot");
        EquipmentSlot read{data::String(data::Member(slot, "name"), "an equipment slot's name"),
                           data::String(data::Member(slot, "kind"), "an equipment slot's kind")};
        for (const std::string* text : {&read.name, &read.kind}) {
            if (text->empty() || text->size() > kMaxSlotBytes) throw std::runtime_error(prefix + ": an equipment slot's name or kind is not 1 to 32 bytes");
        }
        for (const EquipmentSlot& other : slots) {
            if (other.name == read.name) throw std::runtime_error(prefix + ": two equipment slots are named '" + read.name + "'");
        }
        slots.push_back(std::move(read));
    }
    return slots;
}

std::optional<std::vector<std::string>> ParseItemList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the item table");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        const auto items = data::Member(json, "items").AsArray();
        if (!items) throw std::runtime_error("items is not an array");
        std::vector<std::string> paths;
        for (const auto item : items.value()) {
            std::string path = data::ContentPath(item, "an item file");
            if (std::find(paths.begin(), paths.end(), path) != paths.end()) throw std::runtime_error("the table names '" + path + "' twice");
            paths.push_back(std::move(path));
        }
        if (paths.empty()) throw std::runtime_error("the table names no item");
        return paths;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<ItemDefinition> ParseItem(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the item");
        const std::int64_t version = data::Integer(data::Member(json, "version"), "version");
        if (version != 2 && version != 3) throw std::runtime_error("unsupported version");
        ItemDefinition item;
        item.id = data::String(data::Member(json, "id"), "id");
        if (item.id.empty() || item.id.size() > kMaxItemIdBytes) throw std::runtime_error("id is 1 to 64 bytes");
        const auto slots = data::Member(json, "slots").AsArray();
        if (!slots) throw std::runtime_error("slots is not an array");
        for (const auto slot : slots.value()) {
            std::string kind = data::String(slot, "a slot kind");
            if (kind.empty() || kind.size() > kMaxSlotBytes) throw std::runtime_error("a slot kind is 1 to 32 bytes");
            item.slots.push_back(std::move(kind));
        }
        if (item.slots.empty()) throw std::runtime_error("slots names no kind");
        if (data::HasMember(json, "weapon")) item.weaponPath = data::ContentPath(data::Member(json, "weapon"), "weapon");
        if (data::HasMember(json, "stack")) {
            const std::uint64_t stack = data::Unsigned(data::Member(json, "stack"), "stack");
            if (stack < 1 || stack > 4'294'967'295ULL) throw std::runtime_error("stack is not a whole number from 1 to 2^32 - 1");
            item.stack = static_cast<std::uint32_t>(stack);
        }
        if (data::HasMember(json, "ammo")) {
            const auto ammo = data::AsObject(data::Member(json, "ammo"), "ammo");
            std::string caliber = data::String(data::Member(ammo, "caliber"), "ammo.caliber");
            if (caliber.empty() || caliber.size() > kMaxCaliberBytes) throw std::runtime_error("ammo.caliber is 1 to 32 bytes");
            item.ammoCaliber = std::move(caliber);
        }
        if (item.ammoCaliber && !item.stack) throw std::runtime_error("ammo without stack: ammunition stacks");
        if (item.weaponPath && item.stack) throw std::runtime_error("weapon with stack: a weapon does not stack");
        if (data::HasMember(json, "container")) {
            if (version < 3) throw std::runtime_error("container in version 2: containers came with version 3");
            item.container = ReadEquipmentSlots(data::Member(json, "container"), "container");
            if (item.container.empty()) throw std::runtime_error("container names no slot");
            if (item.stack) throw std::runtime_error("container with stack: a stack holds nothing");
        }
        const auto ground = data::AsObject(data::Member(json, "ground"), "ground");
        data::OnlyMembers(ground, {"size", "color"}, "ground");
        item.ground.size = data::Vector3(data::Member(ground, "size"), "ground.size");
        if (!(item.ground.size.x > 0.0F && item.ground.size.y > 0.0F && item.ground.size.z > 0.0F)) {
            throw std::runtime_error("ground.size is not three positive numbers");
        }
        if (data::HasMember(ground, "color")) item.ground.color = data::Vector3(data::Member(ground, "color"), "ground.color");
        for (const float channel : {item.ground.color.x, item.ground.color.y, item.ground.color.z}) {
            if (!(channel >= 0.0F && channel <= 1.0F)) throw std::runtime_error("a ground.color channel is not 0 to 1");
        }
        return item;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
