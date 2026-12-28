#include "client/InteractionView.hpp"

#include "client/BoxModel.hpp"
#include "client/SceneLight.hpp"
#include "object_fps_pvp/present/DoorPicture.hpp"
#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/Interaction.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/Result.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace N = GYO::Engine::Net;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;
namespace PW = object_fps_pvp::world;
namespace sim = object_fps_pvp::sim;

namespace {

// Sim (or Solo) World, Main/Update: what the own living player's view would use, by the Match's rule.
K::SystemResult FocusInteraction(PW::Colliders colliders, K::Query<K::Read<PW::Interactable>> targets, PW::Reaches reaches, K::Res<PW::GameRules> rules,
                                 K::Res<PW::LocalUser> user,
                                 K::Query<K::Read<PW::Owner>, K::Read<PW::CharacterKindId>, K::Read<PW::PlayerBody>, K::Read<PW::PlayerCombat>> players,
                                 K::ResMut<InteractionFocus> focus) {
    std::optional<K::EntityId> found;
    std::optional<PW::PlayerBody> own;
    PW::CharacterKindId kind;
    players.ForEach([&](K::EntityId, const PW::Owner& owner, const PW::CharacterKindId& its, const PW::PlayerBody& body, const PW::PlayerCombat& combat) {
        if (owner.userId != user->userId || combat.life != sim::LifeState::Alive) return;
        own = body;
        kind = its;
    });
    if (own) {
        auto target = PW::FindInteraction(colliders, targets, reaches, *rules, kind, *own);
        if (!target) {
            return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: the focus's ray failed: " + target.error().message));
        }
        found = *target;
    }
    if (focus.Read().target != found) focus->target = found;
    return {};
}

// Sim (or Solo) World, Main/Update: the colliders FindInteraction's ray meets, the Interactable ones of them, however far.
K::SystemResult GatherInteractables(PW::Colliders colliders, K::Query<K::Read<PW::Interactable>> targets, K::ResMut<GatheredInteractables> gathered) {
    if (!gathered.Read().wanted) {
        if (gathered.Read().things) gathered->things.reset();
        return {};
    }
    if (!gathered.Read().things) gathered->things.emplace();
    std::vector<InteractableSnapshot>& things = *gathered->things;
    things.clear();
    colliders.ForEach([&](const K::EntityId id, const GYO::Engine::Physics3d::Collider& collider, const T::Transform& at) {
        if (targets.Contains(id)) things.push_back(InteractableSnapshot{id, collider.shape, GYO::Engine::Physics3d::Pose{at.translation, at.rotation}});
    });
    return {};
}

// Frame World, Main/Update: each door's picture (a box of its leaf, its origin at the hinge) swings toward the state
// the Sim World has for it; a door the Sim World has no state for stands as it was.
K::SystemResult ShowDoors(K::Res<WT::RealTime> real, K::ResMut<ClientDoors> doors, K::Query<K::Write<T::Transform>> placed, K::Res<SceneLight> light,
                          K::Spawn<K::Bundle<T::Transform, R::Mesh3d, R::MeshMaterial3d>> spawn) {
    if (doors.Read().doors.empty()) return {};
    ClientDoors& shown = doors.Get();
    const double seconds = static_cast<double>(real->delta) / 1e9;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    for (auto& [id, door] : shown.doors) {
        if (door.state) door.turned = present::SwingToward(door.turned, door.state->open != 0, seconds, shown.settings);
        const T::Transform pose{door.shape.hinge, PW::DoorTurn(door.shape, door.turned)};
        if (door.picture == 0) {
            const GYO::Engine::Physics3d::Cuboid leaf = PW::DoorLeaf(door.shape);
            R::Mesh3d mesh;
            mesh.model = BoxModel(leaf.halfExtents * 2.0F, Math::Vec3{0.0F, 0.0F, 0.5F});
            mesh.color = R::Color8{byte(door.shape.color.x), byte(door.shape.color.y), byte(door.shape.color.z), 255};
            R::MeshMaterial3d material = MaterialOf(*light, mesh);
            auto made = spawn.New(pose, std::move(mesh), std::move(material));
            if (!made) return Base::Err(std::move(made).error());
            door.picture = *made;
            continue;
        }
        if (auto transform = placed.GetMut<T::Transform>(door.picture); transform && !(transform.Read() == pose)) transform.Get() = pose;
    }
    return {};
}

// Frame World, Main/Update, in FocusPromptSet: when the focus is a door, what the interaction key does to it (opens or
// shuts it; nothing while the Match is not sending that door).
K::SystemResult PromptDoors(K::Res<ClientDoors> doors, K::Res<InterfaceLines> lines, K::ResMut<FocusCard> card) {
    if (!card.Read().target) return {};
    const auto found = doors->doors.find(*card.Read().target);
    if (found == doors->doors.end()) return {};
    const ShownDoor& door = found->second;
    std::optional<std::string> action;
    if (door.state && door.receiving) {
        action = present::Say(lines->lines, door.state->open != 0 ? present::UiLine::DoorClose : present::UiLine::DoorOpen,
                              {{"key", std::string(kInteractKey.name)}});
    }
    WriteCard(card, action.value_or(std::string()), {});
    return {};
}

K::SystemOptions InFrameUpdate(std::string name) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(O::DefaultSchedules::update);
    options.mounts.push_back(std::move(mount));
    return options;
}

} // namespace

void BuildInteractionFocus(O::WorldSetup& setup) {
    setup.Registrar().Resource<InteractionFocus>({.name = "object_fps_pvp.InteractionFocus"});
    setup.Registrar().Resource<GatheredInteractables>({.name = "object_fps_pvp.GatheredInteractables"});
    setup.Registrar().AddSystem<&FocusInteraction>(InFrameUpdate("object_fps_pvp.FocusInteraction"));
    setup.Registrar().AddSystem<&GatherInteractables>(InFrameUpdate("object_fps_pvp.GatherInteractables"));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(InteractionFocus{});
        world.SetResource(GatheredInteractables{});
        return {};
    });
}

std::vector<DoorSnapshot> DoorsOf(K::World& world) {
    std::vector<DoorSnapshot> doors;
    if (!world.Types().ComponentIdOf<PW::DoorShape>()) return doors;
    // A World with net is told by the Match what it is not sending (net's NotReceiving); one without (Solo) has it all.
    const bool net = world.Types().ResourceIdOf<N::NetWorldLink>() && world.Resource<N::NetWorldLink>() != nullptr;
    for (const K::EntityId id : world.Keys<PW::DoorShape>()) {
        DoorSnapshot door;
        door.id = id;
        door.shape = *world.Get<PW::DoorShape>(id);
        if (const PW::DoorState* state = world.Get<PW::DoorState>(id)) door.state = *state;
        door.receiving = !net || world.Get<N::NotReceiving>(id) == nullptr;
        doors.push_back(door);
    }
    std::sort(doors.begin(), doors.end(), [](const DoorSnapshot& a, const DoorSnapshot& b) { return a.id < b.id; });
    return doors;
}

std::optional<K::EntityId> FocusOf(const K::World& world) {
    if (!world.Types().ResourceIdOf<InteractionFocus>()) return std::nullopt;
    const InteractionFocus* focus = world.Resource<InteractionFocus>();
    return focus != nullptr ? focus->target : std::nullopt;
}

void RegisterDoorViewTypes(O::WorldSetup& setup) {
    setup.Registrar().Resource<ClientDoors>({.name = "object_fps_pvp.ClientDoors"});
    setup.Registrar().Resource<FocusCard>({.name = "object_fps_pvp.FocusCard"});
    setup.Registrar().Resource<InterfaceLines>({.name = "object_fps_pvp.InterfaceLines"});
}

void WriteCard(K::ResMut<FocusCard>& card, std::string action, std::vector<std::string> info) {
    GYO_ASSERT(info.size() <= present::kFocusCardInfoLines && "a focus card has at most two info lines");
    if (card.Read().action != action) card->action = std::move(action);
    if (card.Read().info != info) card->info = std::move(info);
}

K::SystemOptions FocusPrompt(std::string name) {
    K::SystemOptions options = InFrameUpdate(std::move(name));
    options.mounts.front().sets.push_back(FocusPromptSet{});
    return options;
}

void BuildDoorView(O::WorldSetup& setup) {
    setup.Registrar().Set({.name = std::string(FocusPromptSet::kName), .schedule = std::string(O::DefaultSchedules::frame)});
    setup.Registrar().AddSystem<&ShowDoors>(InFrameUpdate(std::string(ShowDoorsSystem::kName)));
    setup.Registrar().AddSystem<&PromptDoors>(FocusPrompt("object_fps_pvp.PromptDoors"));
}

void ApplyDoors(K::World& world, const WorldSnapshot& snapshot, std::vector<PlacedCue>& cues) {
    // The focus: another target's card is not this one's.
    FocusCard& card = *world.ResourceMut<FocusCard>();
    if (card.target != snapshot.focus) {
        card.target = snapshot.focus;
        card.action.clear();
        card.info.clear();
    }
    ClientDoors& doors = *world.ResourceMut<ClientDoors>();
    std::set<K::EntityId> pictured;
    for (const DoorSnapshot& door : snapshot.doors) {
        pictured.insert(door.id);
        const auto [found, fresh] = doors.doors.try_emplace(door.id);
        ShownDoor& shown = found->second;
        shown.shape = door.shape;
        shown.receiving = door.receiving;
        // No state in this picture (the Match hides the door): the last one stays, the picture stands.
        if (!door.state) continue;
        if (fresh || !shown.state) {
            shown.turned = door.state->open != 0 ? 1.0F : 0.0F;
        } else if (door.state->open != shown.state->open) {
            const bool open = door.state->open != 0;
            cues.emplace_back(open ? present::SoundCue::DoorOpen : present::SoundCue::DoorClose, PW::DoorPose(door.shape, open).translation);
        }
        shown.state = door.state;
    }
    for (auto it = doors.doors.begin(); it != doors.doors.end();) {
        if (pictured.contains(it->first)) {
            ++it;
            continue;
        }
        if (it->second.picture != 0 && world.Alive(it->second.picture)) world.Despawn(it->second.picture);
        it = doors.doors.erase(it);
    }
}

} // namespace object_fps_pvp::client
