#include "object_fps_pvp/client/ActionFace.hpp"

#include "client/FixtureView.hpp"
#include "client/GroundView.hpp"
#include "client/InteractionView.hpp"
#include "client/WorldReads.hpp"
#include "object_fps_pvp/world/Bindings.hpp"
#include "object_fps_pvp/world/Containers.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <utility>

namespace object_fps_pvp::client {

namespace {

// Anything that stands there and holds items: a chest, a corpse, whatever has a Container. While it is searched too: the key
// opens the inventory again; where a search may not be done it does nothing. No info line: what a corpse's would say is not
// decided (inventory-i4-corpse-search declaration 4.5).
std::optional<ActionFace> ContainerFace(K::World& world, const K::EntityId id, std::uint32_t) {
    if (FindComponent<PW::Container>(world, id) == nullptr) return std::nullopt;
    if (!MayDo(world, PW::PlayerAction::Search, nullptr)) return ActionFace{};
    return ActionFace{.line = present::UiLine::Search, .opens = OpensContainer{id}};
}

// The first that answers is what is said, so the order matters where a thing is of two kinds: what lies on the ground
// comes before what holds items, or a holder lying there could be searched and never picked up.
constexpr std::array kFaces{&DoorFace, &GroundFace, &ContainerFace, &MerchantFace, &StashFace, &QuestBoardFace, &DeployFace, &ExtractFace, &SwitchFace};

std::optional<ActionFace> FaceOfAct(K::World& world, const PW::BoundAct& act) {
    for (const auto face : kFaces) {
        if (std::optional<ActionFace> said = face(world, act.target, act.action)) return said;
    }
    return std::nullopt;
}

} // namespace

std::optional<ActionFace> FaceOf(K::World& world, const K::EntityId id) {
    std::optional<ActionFace> first;
    for (const PW::BoundAct& act : PW::ActsOf(FindComponent<PW::Bindings>(world, id), id, PW::kUsedEvent)) {
        std::optional<ActionFace> said = FaceOfAct(world, act);
        if (!said) continue;
        if (!std::holds_alternative<OpensNothing>(said->opens)) return said;
        if (!first || (!first->line && said->line)) first = std::move(said);
    }
    return first;
}

ActionFace DeployAction(const world::DeployState* sent, const sim::DepartureRules& departure, const bool alone) {
    ActionFace face{.opens = OpensWayOut{}};
    if (sent == nullptr) return face;
    if (alone) {
        face.line = present::UiLine::DeployAlone;
    } else if (!departure.together) {
        face.line = present::UiLine::Deploy;
    } else {
        face.line = present::UiLine::DeployTogether;
        face.values = {{"ready", std::to_string(sent->ready)}, {"needed", std::to_string(sent->needed)}};
    }
    return face;
}

} // namespace object_fps_pvp::client
