#include "object_fps_pvp/world/Containers.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "world/Overloaded.hpp"

#include "engine/base/Assert.hpp"

#include <vector>

namespace object_fps_pvp::world {

void HashValue(K::Hasher& h, const Container& v) {
    HashValue(h, static_cast<std::uint32_t>(v.slots.index()));
    HashValue(h, std::visit(Overloaded{[](const NumberedSlots& slots) { return slots.count; },
                                       [](const BodySlots& slots) { return slots.character; }},
                            v.slots));
}
void HashValue(K::Hasher& h, const DisplayName& v) { HashValue(h, v.id); }

std::span<const sim::EquipmentSlot> SlotsOf(const GameRules& rules, const Container& container) {
    static const std::vector<sim::EquipmentSlot> numbered = [] {
        std::vector<sim::EquipmentSlot> slots;
        for (std::uint32_t i = 1; i <= kMaxNumberedSlots; ++i) slots.push_back({.name = "slot_" + std::to_string(i), .kind = "numbered", .any = true});
        return slots;
    }();
    return std::visit(Overloaded{[](const NumberedSlots& slots) {
                                     GYO_ASSERT(slots.count <= numbered.size() && "a holder has at most kMaxNumberedSlots slots (ReadChest)");
                                     return std::span(numbered).first(slots.count);
                                 },
                                 [&](const BodySlots& slots) { return std::span(rules.characters.Of(slots.character).equipmentSlots); }},
                      container.slots);
}

bool LeavesCorpse(const character::CharacterDefinition& kind) { return !kind.equipmentSlots.empty() || kind.corpseSlots != 0; }
std::string CorpseNameId(const character::CharacterDefinition& kind) { return "corpse_" + kind.name; }

void RegisterContainers(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<Container>({.name = "Container"});
    r.Component<DisplayName>({.name = "DisplayName"});
}

} // namespace object_fps_pvp::world
