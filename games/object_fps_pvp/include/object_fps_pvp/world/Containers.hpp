#pragma once

// What a thing standing in the World says of itself, whatever it is (container-on-object declaration 2.1): the slots it
// holds items in and what it is called. The search, the moves and the Client's page ask these alone, never what kind of
// thing it is: another kind that puts them on its entity is searched, moved into and titled as the others. Both ends put
// them on their own, from what they both have (a scene's object, a corpse's kind), so they are not replicated.

#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <variant>

namespace object_fps_pvp::world {

namespace O = GYO::Engine::Orchestration;

// count slots numbered from 1 (at most kMaxNumberedSlots), any item in each.
struct NumberedSlots final {
    std::uint32_t count = 0;
};
// The equipment slots of a kind of character (as Corpse::character numbers it; one not in the table has none): a body's.
struct BodySlots final {
    std::uint32_t character = 0;
};

// The slots of a holder that stands where it is and is searched there, never picked up.
struct Container final {
    std::variant<NumberedSlots, BodySlots> slots;
};
void HashValue(K::Hasher&, const Container&);

using sim::kMaxNumberedSlots;
// A container's slot list. The numbered ones are the first slots of a list that is never gone; a body's are the rules'.
[[nodiscard]] std::span<const sim::EquipmentSlot> SlotsOf(const GameRules& rules, const Container& container);

// What a thing is called: a name's id, whose text is the Client's (ui/lines.json holder.<id>). The picture's: no rule
// reads it, so it is not in the scene digest.
struct DisplayName final {
    std::string id;
};
void HashValue(K::Hasher&, const DisplayName&);

inline constexpr std::size_t kMaxDisplayNameBytes = 32;
// Whether one of the kind can leave a corpse: a kind without a slot of either sort leaves none.
[[nodiscard]] bool LeavesCorpse(const character::CharacterDefinition& kind);
// What a corpse of the kind is called: corpse_<the kind's folder>. A folder with another letter than a line's id may have
// (data::IsLineName) has a corpse no line can name: it shows no title, and the Client tells so as it starts.
[[nodiscard]] std::string CorpseNameId(const character::CharacterDefinition& kind);

// Registers both, in every World: a World with nothing that has them is asked for them as well.
void RegisterContainers(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
