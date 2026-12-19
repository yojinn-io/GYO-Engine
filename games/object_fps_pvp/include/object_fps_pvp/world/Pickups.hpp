#pragma once

// The pickup points (inventory-i2 declaration section 4): a scene kind (where, what, whether it comes back). The
// authority makes each point's item an entity of its own (Item and OnGround, its state as the point gives it), as it
// makes any item (only the authority makes or removes items: the Client is sent them); it lies on the ground and is
// picked up as any item is (world/GroundItems.hpp).
//
//   FixedUpdate/Update     SpawnPickups     the authority: a point whose item is gone makes its next one when due

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/transform/Transform.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// What a point places: one item of a definition (an index into GameRules::items) with its state (a weapon's magazine,
// a stack's count). The fixed content; a later kind (a loot table's roll) is another way to write it, made into an
// item the same way (ResolvePickupContent).
struct PickupContent final {
    std::uint32_t definition = 0;
    std::uint32_t rounds = 0;
    std::uint32_t count = 0;
    friend bool operator==(const PickupContent&, const PickupContent&) = default;
};

// An item and its state as content writes them ({item: its id, rounds: a weapon with a magazine names it (an empty one
// 0), count: an item that stacks names it; neither names the other's, not even as 0}), checked by PlanInstance: a
// point's content, a merchant's offered item. Throws std::runtime_error naming the member under `name`.
[[nodiscard]] PickupContent ReadItemContent(const GYO::Engine::Json::ObjectView& what, const ItemTables& tables, std::string_view name);

// When a point's item is gone, how long until it places the next one (none: it places one a match).
struct PickupRespawn final {
    double seconds = 0.0;
    friend bool operator==(const PickupRespawn&, const PickupRespawn&) = default;
};

// A pickup point as the scene says (on its scene entity at every end): where its item lies (the centre of the box's
// bottom), which way it faces, what it places and whether it places again. Not decision data: both ends read it from
// the same scene (the scene digest).
struct PickupPoint final {
    Math::Vec3 at{};
    float yaw = 0.0F;
    PickupContent content;
    std::optional<PickupRespawn> respawn;
};
void HashValue(K::Hasher&, const PickupPoint&);

// What a point has placed and when it places next (the authority's; a Client's stays as put): its item while that is
// on the ground (0: none), and the step it may place one (none yet: 0, so the first step places it).
struct PickupSlot final {
    K::EntityId item = 0;
    std::uint64_t readyTick = 0;
    friend bool operator==(const PickupSlot&, const PickupSlot&) = default;
};
void HashValue(K::Hasher&, const PickupSlot&);

// The item a point's content makes, checked against the rules (PlanInstance). nullopt with the reason: the content
// names no item, or its state does not fit the item.
[[nodiscard]] std::optional<ItemInstance> ResolvePickupContent(const GameRules& rules, const PickupContent& content, std::string& reason);

// The pickup points: PickupPoint, PickupSlot and SpawnPickups.
inline constexpr const char* kPickupsKind = "pickups";
[[nodiscard]] SceneKind PickupsKind();

} // namespace object_fps_pvp::world
