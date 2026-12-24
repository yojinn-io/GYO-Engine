#include "sim/EquipmentSlotsJson.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>
#include <string>

namespace object_fps_pvp::sim {

std::vector<EquipmentSlot> ReadEquipmentSlots(const GYO::Engine::Json::Value& list, const std::string_view what) {
    const std::string prefix(what);
    const auto array = list.AsArray();
    if (!array) throw std::runtime_error(prefix + " is not an array");
    std::vector<EquipmentSlot> slots;
    for (const auto item : array.value()) {
        const std::string label = prefix + ": an equipment slot";
        const auto slot = data::AsObject(item, label);
        data::OnlyMembers(slot, {"name", "kind", "wield", "wear"}, label);
        EquipmentSlot read{data::String(data::Member(slot, "name"), label + "'s name"), data::String(data::Member(slot, "kind"), label + "'s kind")};
        for (const std::string* text : {&read.name, &read.kind}) {
            if (text->empty() || text->size() > kMaxSlotBytes) {
                throw std::runtime_error(label + "'s name or kind is not 1 to " + std::to_string(kMaxSlotBytes) + " bytes");
            }
        }
        if (data::HasMember(slot, "wield")) read.wield = data::Boolean(data::Member(slot, "wield"), label + "'s wield");
        if (data::HasMember(slot, "wear")) read.wear = data::Boolean(data::Member(slot, "wear"), label + "'s wear");
        for (const EquipmentSlot& other : slots) {
            if (other.name == read.name) throw std::runtime_error(prefix + ": two equipment slots are named '" + read.name + "'");
        }
        slots.push_back(std::move(read));
    }
    return slots;
}

} // namespace object_fps_pvp::sim
