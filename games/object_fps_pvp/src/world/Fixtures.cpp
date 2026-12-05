#include "object_fps_pvp/world/Fixtures.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"  // sim::TicksFor: the game's one rule from seconds to steps
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;
namespace N = GYO::Engine::Net;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const FixtureShape& v) {
    for (const float value : {v.at.x, v.at.y, v.at.z, v.yaw, v.size.x, v.size.y, v.size.z}) HashValue(h, value);
}
void HashValue(K::Hasher& h, const MerchantStand& v) {
    HashValue(h, v.shape);
    HashValue(h, v.merchant);
}
void HashValue(K::Hasher& h, const StashChest& v) { HashValue(h, v.shape); }
void HashValue(K::Hasher& h, const DeployGate& v) {
    HashValue(h, v.shape);
    HashValue(h, v.cutscene);
    HashValue(h, v.cutsceneSeconds);
}
void HashValue(K::Hasher& h, const DeployState& v) {
    HashValue(h, v.ready);
    HashValue(h, v.needed);
}
void HashValue(K::Hasher& h, const Departures& v) {
    HashValue(h, static_cast<std::uint64_t>(v.users.size()));
    for (const std::uint64_t user : v.users) HashValue(h, user);
}

P::Cuboid FixtureBox(const FixtureShape& shape) { return P::Cuboid{shape.size * 0.5F}; }

T::Transform FixturePose(const FixtureShape& shape) {
    T::Transform pose;
    pose.translation = shape.at + Math::Vec3{0.0F, 0.5F * shape.size.y, 0.0F};
    // A turn about +Y by the yaw takes +Z to the facing (sim::ViewDirection), as a target's.
    pose.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, shape.yaw);
    return pose;
}

namespace {

N::Codec<DeployState> DeployStateCodec() {
    return {[](N::NetWriter& w, const DeployState& v) {
                w.Value(v.ready);
                w.Value(v.needed);
            },
            [](N::NetReader& r, DeployState& v) { return r.Value(v.ready) && r.Value(v.needed) && v.ready <= v.needed; }, 1};
}

// What every fixture's data has: at, yaw, size, color and an optional reach (metres from the eye; none: the interaction
// rules'). Whether the data has other members is the kind's reader's to say.
struct FixtureData final {
    FixtureShape shape;
    std::optional<InteractionReach> reach;
};

FixtureData ReadFixture(const Json::ObjectView& data) {
    FixtureData read;
    read.shape.at = data::Vector3(data::Member(data, "at"), "at");
    read.shape.yaw = data::Finite(data::Member(data, "yaw"), "yaw");
    const Math::Vec3 size = data::Vector3(data::Member(data, "size"), "size");
    if (!(size.x > 0.0F && size.y > 0.0F && size.z > 0.0F)) throw std::runtime_error("size is not three positive numbers");
    read.shape.size = size;
    read.shape.color = data::Vector3(data::Member(data, "color"), "color");
    for (const float channel : {read.shape.color.x, read.shape.color.y, read.shape.color.z}) {
        if (channel < 0.0F || channel > 1.0F) throw std::runtime_error("a color channel is not 0 to 1");
    }
    if (data::HasMember(data, "reach")) read.reach = InteractionReach{data::Positive(data::Member(data, "reach"), "reach")};
    return read;
}

// The object of a fixture: the digest of what its reader read (its kind's tag, its component's values -- its box, not
// its color -- and its reach after a mark when it has one), and its entity: the kind's component, Interactable, the
// collider and its pose.
template <typename Own>
SceneData FixtureObject(const std::string& tag, const FixtureData& read, Own own) {
    K::Hasher h;
    HashValue(h, tag);
    HashValue(h, own);
    if (read.reach) {
        HashValue(h, std::string("reach"));
        HashValue(h, *read.reach);
    }
    return SceneData{Digest64(h), [read, own](K::World& world, const K::EntityId entity) {
                         if (read.reach) world.Insert(entity, *read.reach);
                         world.Insert(entity, own);
                         world.Insert(entity, Interactable{});
                         world.Insert(entity, P::Collider{P::Shape{FixtureBox(read.shape)}});
                         world.Insert(entity, FixturePose(read.shape));
                     }};
}

template <typename Read>
std::optional<SceneData> Guarded(std::string& error, Read&& read) {
    try {
        return read();
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
}

// A merchant's data: the fixture's and merchant (its id, 1 to kMaxMerchantIdBytes bytes).
std::optional<SceneData> ReadMerchant(const Json::ObjectView& data, const SceneTables&, std::string& error) {
    return Guarded(error, [&] {
        data::OnlyMembers(data, {"at", "yaw", "size", "color", "reach", "merchant"}, "a merchant");
        const FixtureData read = ReadFixture(data);
        MerchantStand stand{read.shape, data::String(data::Member(data, "merchant"), "merchant")};
        if (stand.merchant.empty() || stand.merchant.size() > kMaxMerchantIdBytes) {
            throw std::runtime_error("merchant is not 1 to " + std::to_string(kMaxMerchantIdBytes) + " bytes");
        }
        return FixtureObject("gyo.object_fps_pvp.merchant/1", read, stand);
    });
}

// A stash chest's data: the fixture's.
std::optional<SceneData> ReadStash(const Json::ObjectView& data, const SceneTables&, std::string& error) {
    return Guarded(error, [&] {
        data::OnlyMembers(data, {"at", "yaw", "size", "color", "reach"}, "a stash chest");
        const FixtureData read = ReadFixture(data);
        return FixtureObject("gyo.object_fps_pvp.stash/1", read, StashChest{read.shape});
    });
}

// A deploy gate's data: the fixture's and an optional cutscene (a timeline of the content, by its asset id: its length is
// read with it, and both are in the digest). It counts nobody until the authority's first step.
std::optional<SceneData> ReadDeploy(const Json::ObjectView& data, const SceneTables& tables, std::string& error) {
    return Guarded(error, [&] {
        data::OnlyMembers(data, {"at", "yaw", "size", "color", "reach", "cutscene"}, "a deploy gate");
        const FixtureData read = ReadFixture(data);
        DeployGate gate{read.shape};
        if (data::HasMember(data, "cutscene")) {
            gate.cutscene = data::String(data::Member(data, "cutscene"), "cutscene");
            std::string why = "the content has no timeline '" + gate.cutscene + "'";
            const std::optional<float> seconds = tables.timelineSeconds ? tables.timelineSeconds(gate.cutscene, why) : std::nullopt;
            if (!seconds) throw std::runtime_error("cutscene: " + why);
            gate.cutsceneSeconds = *seconds;
        }
        SceneData scene = FixtureObject("gyo.object_fps_pvp.deploy/3", read, gate);
        scene.put = [put = std::move(scene.put)](K::World& world, const K::EntityId entity) {
            put(world, entity);
            world.Insert(entity, DeployState{});
        };
        if (!gate.cutscene.empty()) scene.timelines.push_back(gate.cutscene);
        return scene;
    });
}

// The authority, FixedUpdate/PostUpdate after JudgeInteractions: each Interacted whose target is a gate sets its
// player's user off (once; kept while the leg lasts, through a vacant seat and back). The players counted are the
// connected ones (a player in a vacant seat is not: its user is away and does not hold the others). Every gate says how
// many of them have set off; when one at least is counted and all of them have, the leg ends (LegEnd, once).
// Who is given a DepartureRecord, and when, is the team rule's departure rule (cutscene product-deploy-shot J22): each,
// the player that used the gate, at that step; together, every player there (one in a vacant seat too), at the step the
// leg ends, with the gate used last (none used in that step -- the last one waited for went away -- : the first gate).
// The record's cutsceneTicks: its gate's cutscene in this World's steps. Each: a user who set off and whose player is gone
// (settled) is no longer set off, so coming again he sets off anew (a player in a vacant seat is still there).
K::SystemResult CountDepartures(K::MessageReader<Interacted> interacted, K::Query<K::Read<DeployGate>, K::Write<DeployState>> gates,
                                K::Query<K::Read<Owner>, K::Read<PlayerBody>> players, K::Res<SeatedPlayers> seated,
                                K::ResMut<Departures> departures, K::ResMut<LegEnd> leg, K::Res<GameRules> rules, K::Res<WT::Tick> tick,
                                K::Res<WT::FixedTime> fixed, K::CommandsFor<K::Inserts<DepartureRecord>, K::Removes<>> records) {
    const auto step = static_cast<std::uint64_t>(fixed->accumulator.Step());
    // No cutscene: no wait (TicksFor takes a step at least).
    const auto departure = [&](const K::EntityId gate) {
        const float seconds = gates.Get<DeployGate>(gate)->cutsceneSeconds;
        return DepartureRecord{tick->value, gate, seconds > 0.0F ? sim::TicksFor(seconds, step) : 0};
    };
    std::optional<K::EntityId> usedGate;
    const bool together = rules->tables.departure.together;
    if (!together) {
        std::set<std::uint64_t> there;
        players.ForEach([&](K::EntityId, const Owner& owner, const PlayerBody&) { there.insert(owner.userId); });
        for (const std::uint64_t user : std::set(departures.Read().users)) {
            if (!there.contains(user)) departures->users.erase(user);
        }
    }
    for (const Interacted* used : interacted.Read()) {
        if (!gates.Contains(used->target)) continue;
        usedGate = used->target;
        const Owner* owner = players.Get<Owner>(used->actor);
        if (owner != nullptr && !departures.Read().users.contains(owner->userId)) {
            departures->users.insert(owner->userId);
            if (!together) records.Insert(used->actor, departure(used->target));
        }
    }
    std::size_t needed = 0;
    std::size_t ready = 0;
    players.ForEach([&](K::EntityId, const Owner& owner, const PlayerBody&) {
        if (seated->vacant.contains(owner.userId)) return;
        ++needed;
        if (departures.Read().users.contains(owner.userId)) ++ready;
    });
    constexpr std::size_t most = std::numeric_limits<std::uint8_t>::max();
    const DeployState state{static_cast<std::uint8_t>(std::min(ready, most)), static_cast<std::uint8_t>(std::min(needed, most))};
    gates.ForEach([&](K::EntityId, const DeployGate&, K::Mut<DeployState> shown) {
        if (!(shown.Read() == state)) shown.Get() = state;
    });
    if (!leg.Read().ended && needed > 0 && ready == needed) {
        leg->ended = true;
        const K::EntityId gate = usedGate.value_or(gates.Entities().front());
        if (together) players.ForEach([&](const K::EntityId id, const Owner&, const PlayerBody&) { records.Insert(id, departure(gate)); });
    }
    return {};
}

} // namespace

SceneKind MerchantsKind() {
    SceneKind kind;
    kind.name = kMerchantsKind;
    kind.build = [](O::WorldSetup& setup) {
        setup.Registrar().Component<MerchantStand>({.name = "MerchantStand"});
    };
    kind.readScene = &ReadMerchant;
    return kind;
}

SceneKind StashKind() {
    SceneKind kind;
    kind.name = kStashKind;
    kind.build = [](O::WorldSetup& setup) {
        setup.Registrar().Component<StashChest>({.name = "StashChest"});
    };
    kind.readScene = &ReadStash;
    return kind;
}

SceneKind DeployKind() {
    SceneKind kind;
    kind.name = kDeployKind;
    kind.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Component<DeployGate>({.name = "DeployGate"});
        r.Resource<Departures>({.name = "Departures"});
        A::AuthorityEntry(setup).Component<DeployState>("DeployState");
        if (Networked(setup)) N::NetEntry(setup).Replicate<DeployState>("DeployState", DeployStateCodec());
        // It writes DepartureRecord, decision data that does not roll back: like the pickup (world/GroundItems.cpp) it is
        // truly never resimulated (the Match does not roll back, a Client does not run it), and says so for AU-E6.
        K::SystemOptions count =
            FixedSystem("CountDepartures", std::string(O::DefaultSchedules::postUpdate), {JudgeInteractionsSystem{}}, Networked(setup));
        RB::RollbackEntry(setup).SkipDuringResimulation(count);
        r.AddSystem<&CountDepartures>(std::move(count));
        setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            world.SetResource(Departures{});
            return {};
        });
    };
    kind.readScene = &ReadDeploy;
    return kind;
}

} // namespace object_fps_pvp::world
