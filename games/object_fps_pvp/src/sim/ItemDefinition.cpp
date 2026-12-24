#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include "object_fps_pvp/sim/WeaponRules.hpp"

#include "sim/EquipmentSlotsJson.hpp"

#include "data/JsonFields.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>

namespace object_fps_pvp::sim {

namespace Json = GYO::Engine::Json;

namespace {

// The item.json version read (focus-card declaration 3.1: name came in it, and the colour went from ground to look).
constexpr std::int64_t kItemVersion = 4;

// The file's version and id (what both its definition and its look begin with), the file saying nothing else than an
// item file of its version says (each reader reads its part of the one schema).
std::string ReadVersionAndId(const Json::ObjectView& json) {
    if (data::Integer(data::Member(json, "version"), "version") != kItemVersion) throw std::runtime_error("unsupported version");
    data::OnlyMembers(json, {"version", "id", "name", "description", "slots", "weapon", "stack", "ammo", "container", "ground", "look"}, "the item");
    std::string id = data::String(data::Member(json, "id"), "id");
    if (id.empty() || id.size() > kMaxItemIdBytes) throw std::runtime_error("id is 1 to 64 bytes");
    return id;
}

// A string of 1 to limit bytes.
std::string ReadBounded(const Json::ObjectView& object, const std::string_view key, const std::string& what, const std::size_t limit) {
    std::string value = data::String(data::Member(object, key), what);
    if (value.empty() || value.size() > limit) throw std::runtime_error(what + " is 1 to " + std::to_string(limit) + " bytes");
    return value;
}

// A text the player reads: { line, text }.
ItemLine ReadLine(const Json::Value& value, const std::string& what, const std::size_t textLimit) {
    const auto object = data::AsObject(value, what);
    data::OnlyMembers(object, {"line", "text"}, what);
    return ItemLine{ReadBounded(object, "line", what + ".line", kMaxLineBytes), ReadBounded(object, "text", what + ".text", textLimit)};
}

} // namespace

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
        ItemDefinition item;
        item.id = ReadVersionAndId(json);
        item.name = ReadLine(data::Member(json, "name"), "name", kMaxItemNameBytes);
        if (data::HasMember(json, "description")) item.description = ReadLine(data::Member(json, "description"), "description", kMaxItemDescriptionBytes);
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
            item.container = ReadEquipmentSlots(data::Member(json, "container"), "container");
            if (item.container.empty()) throw std::runtime_error("container names no slot");
            if (item.stack) throw std::runtime_error("container with stack: a stack holds nothing");
            for (const EquipmentSlot& slot : item.container) {
                if (slot.wield) throw std::runtime_error("container: slot '" + slot.name + "' has wield: what is inside an item is not in hand");
                if (slot.wear) throw std::runtime_error("container: slot '" + slot.name + "' has wear: what is inside an item is not worn");
            }
        }
        const auto ground = data::AsObject(data::Member(json, "ground"), "ground");
        data::OnlyMembers(ground, {"size"}, "ground");
        item.ground.size = data::Vector3(data::Member(ground, "size"), "ground.size");
        if (!(item.ground.size.x > 0.0F && item.ground.size.y > 0.0F && item.ground.size.z > 0.0F)) {
            throw std::runtime_error("ground.size is not three positive numbers");
        }
        return item;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<ItemLook> ParseItemLook(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the item");
        ItemLook look;
        look.id = ReadVersionAndId(json);
        if (!data::HasMember(json, "look")) return look;
        const auto object = data::AsObject(data::Member(json, "look"), "look");
        data::OnlyMembers(object, {"color"}, "look");
        if (data::HasMember(object, "color")) look.color = data::Vector3(data::Member(object, "color"), "look.color");
        for (const float channel : {look.color.x, look.color.y, look.color.z}) {
            if (!(channel >= 0.0F && channel <= 1.0F)) throw std::runtime_error("a look.color channel is not 0 to 1");
        }
        return look;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<std::string> LineWithTwoTexts(const std::vector<ItemDefinition>& items) {
    std::map<std::string, std::string> texts;
    // A line id met before with another text.
    const auto conflicts = [&](const ItemLine& line) {
        const auto [found, fresh] = texts.try_emplace(line.line, line.text);
        return !fresh && found->second != line.text;
    };
    for (const ItemDefinition& item : items) {
        if (conflicts(item.name)) return item.name.line;
        if (item.description && conflicts(*item.description)) return item.description->line;
    }
    return std::nullopt;
}

} // namespace object_fps_pvp::sim
