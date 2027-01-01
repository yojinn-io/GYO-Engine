#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/character/MonsterModel.hpp"
#include "object_fps_pvp/world/Bindings.hpp"
#include "object_fps_pvp/world/BodyHistory.hpp"
#include "object_fps_pvp/world/BodyHits.hpp"
#include "object_fps_pvp/world/Effects.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/Flights.hpp"
#include "object_fps_pvp/world/FixtureShape.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/NetChannels.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/MonsterLoot.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterPose.hpp"
#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Pickups.hpp"
#include "object_fps_pvp/world/Props.hpp"
#include "object_fps_pvp/world/Player.hpp"
#include "object_fps_pvp/world/LootChests.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"
#include "object_fps_pvp/world/RoundReport.hpp"
#include "object_fps_pvp/world/Search.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "object_fps_pvp/world/UseItems.hpp"
#include "object_fps_pvp/world/WalkBody.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"
#include "object_fps_pvp/world/ContentRead.hpp"
#include "character/Records.hpp"
#include "sim/Records.hpp"
#include "world/ContentReading.hpp"
#include "world/ContentText.hpp"
#include "world/Corpses.hpp"
#include "world/DespawnHeld.hpp"
#include "world/Hurting.hpp"
#include "world/ItemStates.hpp"
#include "world/NavCheck.hpp"
#include "world/RouteCheck.hpp"
#include "world/Wielding.hpp"

#include "object_fps_pvp/match/AdmissionToken.hpp"
#include "object_fps_pvp/data/Utf8.hpp"
#include "object_fps_pvp/sim/PlanarMovement.hpp"
#include "object_fps_pvp/sim/ViewLimits.hpp"

#include "object_fps_pvp/data/ArenaMap.hpp"

#include "engine/asset/AssetStore.hpp"
#include "engine/authority/AuthorityStrategy.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Fnv1a.hpp"
#include "engine/base/Log.hpp"
#include "engine/authority/Registrations.hpp"
#include "engine/authority/ServerAuthorityStrategy.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllText.hpp"
#include "engine/kernel/Conditions.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/math/scalar/Scalar.hpp"
#include "engine/navigation/NavMeshLoaders.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/orchestration/WorldGeneration.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/MoveAndSlide.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/physics_3d/SpatialQuery.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/rollback/RollbackStrategy.hpp"
#include "engine/rollback/StateRollbackStrategy.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/voxel_map/VoxelMapLoaders.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace R = GYO::Engine::Rollback;
namespace P = GYO::Engine::Physics3d;
namespace PT = GYO::Engine::Portal;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;
namespace E = GYO::Engine::EntityIds;
namespace Base = GYO::Engine::Base;
namespace AS = GYO::Engine::Asset;
namespace Nav = GYO::Engine::Navigation;
namespace VM = GYO::Engine::VoxelMap;
namespace WA = GYO::Engine::WorldAsset;

// ---- Hashing (the digest and the consistency of decision data)

void HashValue(K::Hasher& h, const CharacterKindId& v) { HashValue(h, v.value); }
void HashValue(K::Hasher& h, const PlayerBody& v) {
    HashValue(h, v.feet.x);
    HashValue(h, v.feet.y);
    HashValue(h, v.feet.z);
    HashValue(h, v.verticalVelocity);
    HashValue(h, v.yaw);
    HashValue(h, v.pitch);
    HashValue(h, v.grounded);
    HashValue(h, v.crouched);
    HashValue(h, v.viewBasis);
    HashValue(h, v.crossings);
}
void HashValue(K::Hasher& h, const PlayerCombat& v) {
    HashValue(h, v.hp);
    HashValue(h, static_cast<std::uint8_t>(v.life));
    HashValue(h, v.lives);
    HashValue(h, v.lifeTick);
    HashValue(h, v.respawnTick);
    HashValue(h, v.lastShotTick);
    HashValue(h, v.shots);
    HashValue(h, v.lastDryTick);
    HashValue(h, v.hurtTick);
}
void HashValue(K::Hasher& h, const BodyEffects& v) {
    HashValue(h, static_cast<std::uint64_t>(v.list.size()));
    for (const BodyEffect& on : v.list) {
        HashValue(h, on.effect);
        HashValue(h, on.startTick);
        HashValue(h, on.endTick);
    }
}
void HashValue(K::Hasher& h, const ShotRecord& v) {
    HashValue(h, v.tick);
    HashValue(h, static_cast<std::uint8_t>(v.kind));
    HashValue(h, v.target);
    HashValue(h, static_cast<std::uint8_t>(v.part));
    HashValue(h, v.damage);
    HashValue(h, v.distance);
}
void HashValue(K::Hasher& h, const HitLog& v) {
    HashValue(h, static_cast<std::uint64_t>(v.hits.size()));
    for (const Hit& hit : v.hits) {
        HashValue(h, hit.tick);
        HashValue(h, hit.attacker);
        HashValue(h, static_cast<std::uint8_t>(hit.part));
    }
}

void HashValue(K::Hasher& h, const PartHealth& v) { HashValue(h, v.hp); }

bool HitLog::ApplyDiff(HitLog& log, const Diff& diff) {
    switch (diff.op) {
    case Diff::Op::Add:
        log.hits.push_back(diff.hit);
        return true;
    case Diff::Op::Clear:
        log.hits.clear();
        return true;
    }
    return false;
}
void HashValue(K::Hasher& h, const PickupRecord& v) { HashValue(h, v.tick); }
void HashValue(K::Hasher& h, const DepartureRecord& v) { HashValue(h, v.gate); }
void HashValue(K::Hasher& h, const Owner& v) { HashValue(h, v.userId); }
void HashValue(K::Hasher& h, const PlayerName& v) { HashValue(h, v.text); }
void HashValue(K::Hasher& h, const PlayerInput& v) {
    HashValue(h, v.forward);
    HashValue(h, v.right);
    HashValue(h, v.yaw);
    HashValue(h, v.pitch);
    HashValue(h, v.present);
    HashValue(h, v.presses);
    HashValue(h, v.holds);
    HashValue(h, v.select);
}
void HashValue(K::Hasher& h, const Item& v) { HashValue(h, v.definition); }
void HashValue(K::Hasher& h, const Magazine& v) { HashValue(h, v.rounds); }
void HashValue(K::Hasher& h, const WeaponTiming& v) {
    HashValue(h, v.nextShotTick);
    HashValue(h, v.reloadEndTick);
}
void HashValue(K::Hasher& h, const Stack& v) { HashValue(h, v.count); }
void HashValue(K::Hasher& h, const ItemIn& v) {
    HashValue(h, v.holder);
    HashValue(h, v.slot);
}
void HashValue(K::Hasher& h, const ActiveItem& v) {
    HashValue(h, v.slot);
    HashValue(h, v.target);
    HashValue(h, v.since);
    HashValue(h, v.readyTick);
}
void HashValue(K::Hasher& h, const OnGround& v) {
    for (const float value : {v.position.x, v.position.y, v.position.z, v.yaw}) HashValue(h, value);
}
void HashValue(K::Hasher& h, const LocalSpawn& v) {
    HashValue(h, static_cast<std::uint64_t>(v.index));
    if (!v.start) return;
    for (const float value : {v.start->position.x, v.start->position.y, v.start->position.z, v.start->yaw}) HashValue(h, value);
}
void HashValue(K::Hasher& h, const MatchStart& v) {
    for (const std::uint64_t user : v.expect) HashValue(h, user);
    HashValue(h, v.firstTick.value_or(0));
    HashValue(h, static_cast<std::uint64_t>(v.deadlineSeconds));
    HashValue(h, v.over);
}
void HashValue(K::Hasher& h, const LegEnd& v) {
    HashValue(h, static_cast<std::uint8_t>(v.ended ? 1 : 0));
}

void HashValue(K::Hasher& h, const LocalDeaths& v) {
    HashValue(h, v.count);
    HashValue(h, v.respawnSeen);
}

bool CountDeath(const PlayerCombat& combat, std::uint64_t& respawnSeen) noexcept {
    if (combat.life != sim::LifeState::Dead || combat.respawnTick <= respawnSeen) return false;
    respawnSeen = combat.respawnTick;
    return true;
}

namespace {

// ---- Codecs (field by field, no byte copy)

N::Codec<PlayerBody> BodyCodec() {
    return {[](N::NetWriter& w, const PlayerBody& v) {
                w.Value(v.feet.x);
                w.Value(v.feet.y);
                w.Value(v.feet.z);
                w.Value(v.verticalVelocity);
                w.Value(v.yaw);
                w.Value(v.pitch);
                w.Value(v.grounded);
                w.Value(v.crouched);
                w.Value(v.viewBasis);
                w.Value(v.crossings);
            },
            [](N::NetReader& r, PlayerBody& v) {
                return r.Value(v.feet.x) && r.Value(v.feet.y) && r.Value(v.feet.z) && r.Value(v.verticalVelocity) &&
                       r.Value(v.yaw) && r.Value(v.pitch) && r.Value(v.grounded) && r.Value(v.crouched) &&
                       r.Value(v.viewBasis) && r.Value(v.crossings);
            },
            // 2: viewBasis and crossings.
            2};
}
N::Codec<PlayerCombat> CombatCodec() {
    return {[](N::NetWriter& w, const PlayerCombat& v) {
                w.Value(v.hp);
                w.Value(v.life);
                w.Value(v.lives);
                w.Value(v.lifeTick);
                w.Value(v.respawnTick);
                w.Value(v.lastShotTick);
                w.Value(v.shots);
                w.Value(v.lastDryTick);
                w.Value(v.hurtTick);
            },
            [](N::NetReader& r, PlayerCombat& v) {
                return r.Value(v.hp) && r.Value(v.life) && r.Value(v.lives) && r.Value(v.lifeTick) && r.Value(v.respawnTick) &&
                       r.Value(v.lastShotTick) && r.Value(v.shots) && r.Value(v.lastDryTick) && r.Value(v.hurtTick);
            },
            // 3: the weapon's magazine and timing moved to the weapon (Magazine, WeaponTiming). 4: lastDryTick. 5: hurtTick.
            5};
}
N::Codec<BodyEffects> BodyEffectsCodec() {
    return {[](N::NetWriter& w, const BodyEffects& v) {
                w.Value(static_cast<std::uint8_t>(v.list.size()));  // at most BodyEffects::kMost
                for (const BodyEffect& on : v.list) {
                    w.Value(on.effect);
                    w.Value(on.startTick);
                    w.Value(on.endTick);
                }
            },
            [](N::NetReader& r, BodyEffects& v) {
                std::uint8_t count = 0;
                if (!r.Value(count) || count > BodyEffects::kMost) return false;
                v.list.resize(count);
                return std::all_of(v.list.begin(), v.list.end(),
                                   [&r](BodyEffect& on) { return r.Value(on.effect) && r.Value(on.startTick) && r.Value(on.endTick); });
            },
            1};
}
N::Codec<Item> ItemCodec() {
    return {[](N::NetWriter& w, const Item& v) { w.Value(v.definition); }, [](N::NetReader& r, Item& v) { return r.Value(v.definition); }, 1};
}
N::Codec<ItemIn> ItemInCodec() {
    return {[](N::NetWriter& w, const ItemIn& v) {
                w.Value(v.holder);
                w.Value(v.slot);
            },
            [](N::NetReader& r, ItemIn& v) { return r.Value(v.holder) && r.Value(v.slot); }, 1};
}
N::Codec<ActiveItem> ActiveItemCodec() {
    return {[](N::NetWriter& w, const ActiveItem& v) {
                w.Value(v.slot);
                w.Value(v.target);
                w.Value(v.since);
                w.Value(v.readyTick);
            },
            [](N::NetReader& r, ActiveItem& v) { return r.Value(v.slot) && r.Value(v.target) && r.Value(v.since) && r.Value(v.readyTick); },
            3};
}
N::Codec<Magazine> MagazineCodec() {
    return {[](N::NetWriter& w, const Magazine& v) { w.Value(v.rounds); }, [](N::NetReader& r, Magazine& v) { return r.Value(v.rounds); }, 1};
}
N::Codec<WeaponTiming> TimingCodec() {
    return {[](N::NetWriter& w, const WeaponTiming& v) {
                w.Value(v.nextShotTick);
                w.Value(v.reloadEndTick);
            },
            [](N::NetReader& r, WeaponTiming& v) { return r.Value(v.nextShotTick) && r.Value(v.reloadEndTick); }, 1};
}
N::Codec<OnGround> OnGroundCodec() {
    return {[](N::NetWriter& w, const OnGround& v) {
                w.Value(v.position.x);
                w.Value(v.position.y);
                w.Value(v.position.z);
                w.Value(v.yaw);
            },
            [](N::NetReader& r, OnGround& v) { return r.Value(v.position.x) && r.Value(v.position.y) && r.Value(v.position.z) && r.Value(v.yaw); }, 1};
}

N::Codec<Stack> StackCodec() {
    return {[](N::NetWriter& w, const Stack& v) { w.Value(v.count); }, [](N::NetReader& r, Stack& v) { return r.Value(v.count); }, 1};
}
N::Codec<ShotRecord> ShotCodec() {
    return {[](N::NetWriter& w, const ShotRecord& v) {
                w.Value(v.tick);
                w.Value(v.kind);
                w.Value(v.target);
                w.Value(v.part);
                w.Value(v.damage);
                w.Value(v.distance);
            },
            [](N::NetReader& r, ShotRecord& v) {
                return r.Value(v.tick) && r.Value(v.kind) && r.Value(v.target) && r.Value(v.part) && r.Value(v.damage) &&
                       r.Value(v.distance);
            },
            // 2: a World hit names the Shootable it met in target (overhead-ui declaration 3.5); 3: part is a number of the
            // target's kind's parts, no fixed head, body and leg (limb-damage-data declaration 7); the bytes are as in 1.
            3};
}
N::Codec<PartHealth> PartHealthCodec() {
    return {[](N::NetWriter& w, const PartHealth& v) {
                w.Value(static_cast<std::uint8_t>(v.hp.size()));  // at most sim::kMaxBodyParts
                for (const std::uint32_t hp : v.hp) w.Value(hp);
            },
            [](N::NetReader& r, PartHealth& v) {
                std::uint8_t count = 0;
                if (!r.Value(count)) return false;
                v.hp.resize(count);
                return std::all_of(v.hp.begin(), v.hp.end(), [&r](std::uint32_t& hp) { return r.Value(hp); });
            },
            1};
}
N::Codec<CharacterKindId> CharacterKindCodec() {
    return {[](N::NetWriter& w, const CharacterKindId& v) { w.Value(v.value); }, [](N::NetReader& r, CharacterKindId& v) { return r.Value(v.value); }, 1};
}
N::Codec<PickupRecord> PickupCodec() {
    return {[](N::NetWriter& w, const PickupRecord& v) { w.Value(v.tick); }, [](N::NetReader& r, PickupRecord& v) { return r.Value(v.tick); },
            1};
}
N::Codec<DepartureRecord> DepartureCodec() {
    return {[](N::NetWriter& w, const DepartureRecord& v) { w.Value(v.gate); }, [](N::NetReader& r, DepartureRecord& v) { return r.Value(v.gate); },
            1};
}
N::Codec<Owner> OwnerCodec() {
    return {[](N::NetWriter& w, const Owner& v) { w.Value(v.userId); }, [](N::NetReader& r, Owner& v) { return r.Value(v.userId); }, 1};
}
N::InputOptions<PlayerInput> InputOptions() {
    N::InputOptions<PlayerInput> options;
    options.codec = {[](N::NetWriter& w, const PlayerInput& v) {
                         w.Value(v.forward);
                         w.Value(v.right);
                         w.Value(v.yaw);
                         w.Value(v.pitch);
                         w.Value(v.present);
                         w.Value(v.presses);
                         w.Value(v.holds);
                         w.Value(v.select);
                     },
                     [](N::NetReader& r, PlayerInput& v) {
                         // The bytes are whatever a Client sends. A number that is not finite would become the body's
                         // step or its view, and a ray along that view is a program error to the physics: one Client would
                         // end the match.
                         const auto number = [&r](float& value) { return r.Value(value) && std::isfinite(value); };
                         return number(v.forward) && number(v.right) && number(v.yaw) && number(v.pitch) &&
                                r.Value(v.present) && r.Value(v.presses) && r.Value(v.holds) && r.Value(v.select);
                     },
                     // 6: presses says QuickUse too.
                     6};
    // A held input is the last one with its presses and its change of weapons taken out: each acts once (C-IN3); its
    // holds are kept.
    options.held = [](PlayerInput& v) { v.ClearPresses(); };
    return options;
}
// Text on the wire: its length as a Length, then its bytes; a reader refuses one longer than maxBytes.
template <class Length>
void WriteText(N::NetWriter& w, const std::string& text) {
    w.Value(static_cast<Length>(text.size()));
    w.Bytes(std::as_bytes(std::span(text.data(), text.size())));
}
template <class Length>
bool ReadText(N::NetReader& r, std::string& text, const std::size_t maxBytes) {
    Length size = 0;
    std::span<const std::byte> bytes;
    if (!r.Value(size) || size > maxBytes || !r.Bytes(size, bytes)) return false;
    text.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return true;
}
// A content id of at most 64 bytes.
void WriteId(N::NetWriter& w, const std::string& id) { WriteText<std::uint16_t>(w, id); }
bool ReadId(N::NetReader& r, std::string& id) { return ReadText<std::uint16_t>(r, id, sim::kMaxContentIdBytes); }

// A player's name: at most PlayerName::kMaxBytes, so one byte holds its length.
static_assert(PlayerName::kMaxBytes <= 0xFF);
N::Codec<PlayerName> PlayerNameCodec() {
    return {[](N::NetWriter& w, const PlayerName& v) { WriteText<std::uint8_t>(w, v.text); },
            [](N::NetReader& r, PlayerName& v) { return ReadText<std::uint8_t>(r, v.text, PlayerName::kMaxBytes); }, 1};
}

N::Codec<MatchInfo> MatchInfoCodec() {
    return {[](N::NetWriter& w, const MatchInfo& v) {
                w.Value(v.wallsDigest);
                w.Value(v.rulesDigest);
                w.Value(v.characterDigest);
                w.Value(v.arenaDigest);
                w.Value(v.sceneDigest);
                w.Value(static_cast<std::uint8_t>(v.phase));
                w.Value(v.startTick);
                w.Value(v.matchId);
                w.Value(v.connected);
                w.Value(v.settled);
            },
            [](N::NetReader& r, MatchInfo& v) {
                std::uint8_t phase = 0;
                if (!r.Value(v.wallsDigest) || !r.Value(v.rulesDigest) || !r.Value(v.characterDigest) || !r.Value(v.arenaDigest) ||
                    !r.Value(v.sceneDigest) || !r.Value(phase) || phase > 1 || !r.Value(v.startTick) || !r.Value(v.matchId) ||
                    !r.Value(v.connected) || !r.Value(v.settled)) {
                    return false;
                }
                v.phase = static_cast<MatchPhase>(phase);
                return true;
            },
            13};
}

N::Codec<WorldLeg> WorldLegCodec() {
    return {[](N::NetWriter& w, const WorldLeg& v) {
                WriteId(w, v.arenaId);
                WriteId(w, v.teamRulesId);
                WriteId(w, v.stageId);
            },
            [](N::NetReader& r, WorldLeg& v) { return ReadId(r, v.arenaId) && ReadId(r, v.teamRulesId) && ReadId(r, v.stageId); }, 1};
}

// ---- The body's queries against the walls

// A body fits where it overlaps no wall deeper than kTouch: standing on a wall's top or against its side is room
// (a spawn on a wall top touches it; the physics' touching counts as a contact).
constexpr float kTouch = 1.0e-4F;

Base::Result<bool, P::Physics3dError> Fits(const Walls& walls, const Math::Vec3& feet, const WalkShape& shape) {
    bool blocked = false;
    auto visited = P::ForEachContact(walls, ShapeOf(shape), PoseAt(feet, shape), 0.0F, P::AcceptAll{},
                                     [&blocked](K::EntityId, std::uint32_t, const P::Contact& contact) {
                                         if (contact.distance < -kTouch) blocked = true;
                                         return !blocked;
                                     });
    if (!visited) return Base::Err(std::move(visited).error());
    return !blocked;
}

// A body whose middle went through a doorway in this step comes out of the other one: by its middle, as its feet are on the
// doorway's edge, and after the walls have stopped it, so what goes through is where the step really ended. One that stands
// stands on the other side too: on a collider the feet are the physics' skin above it, on the arena's floor plane they
// are on it, and that difference would be a fall of a step or two (a landing's sound, no jump).
//
// After the walk has said what the body stands on, not before: a fall that ends in this step ended on this side, so the
// body stands and the landing hurts as anywhere. Where the ground beyond is lower, the next step finds that out; where it
// is higher, the body lands one step later, that much faster.
void GoThrough(const GameRules& rules, const Math::Vec3 start, const float height, PlayerBody& body) {
    const Math::Vec3 middle{0.0F, 0.5F * height, 0.0F};
    const PT::Passage* way = rules.portalRooms.WalkedThrough(start + middle, body.feet + middle);
    if (way == nullptr) return;
    body.feet = way->Emerge(body.feet);
    const std::optional<float>& floor = rules.arena.floor;
    if (body.grounded != 0 && floor && body.feet.y <= *floor + StandingGap()) body.feet.y = *floor;
    body.viewBasis = Math::WrapRadians(body.viewBasis + way->Yaw());
    body.yaw = Math::WrapRadians(body.yaw + way->Yaw());
    ++body.crossings;
}

// One movement step of a living body of that size with input (present) in the arena, moving with movement
// (FinalMovement): the view, the stance and the jump, then the walk (WalkBody) and the doorway it goes through; a body
// without input keeps its view and stance and only falls. A character without a crouch speed does not crouch, one without a
// jump speed does not jump. Gives the downward speed it landed at in this step (0: it did not land).
Base::Result<float, P::Physics3dError> StepBody(const Walls& walls, const GameRules& rules, const sim::BodySize& size,
                                               const sim::Movement& movement, PlayerBody& body, const PlayerInput& input, const bool alive,
                                               const double seconds) {
    const bool steering = alive && input.present != 0;
    if (steering) {
        body.yaw = FacingOf(body, input.yaw);
        body.pitch = std::clamp(input.pitch, -sim::MaximumPitchRadians, sim::MaximumPitchRadians);
    }
    bool crouched = body.crouched != 0;
    if (steering) {
        const bool jumpFromGround = input.Pressed(kPressJump) && movement.jumpSpeed > 0.0F && body.grounded != 0;
        if (input.Held(kHoldCrouch) && movement.crouchSpeedScale > 0.0F && !jumpFromGround) {
            crouched = true;
        } else if (crouched) {
            // Standing up needs room for the standing body where the feet are.
            auto room = Fits(walls, body.feet, {size.height, size.radius});
            if (!room) return Base::Err(std::move(room).error());
            if (*room) crouched = false;
        }
    }
    body.crouched = crouched ? 1 : 0;
    const float speed = sim::MoveSpeed(movement, crouched);
    Walk walk{.gravity = movement.gravity, .stepHeight = movement.stepHeight};
    if (steering) {
        walk.displacement = sim::ComputePlanarDisplacement(std::clamp(input.forward, -1.0F, 1.0F), std::clamp(input.right, -1.0F, 1.0F), body.yaw,
                                                           speed, static_cast<float>(seconds));
        if (input.Pressed(kPressJump) && !crouched) walk.jumpSpeed = movement.jumpSpeed;
    }
    Walker walker{.feet = body.feet, .verticalVelocity = body.verticalVelocity, .grounded = body.grounded != 0};
    const Math::Vec3 start = body.feet;
    const float height = sim::BodyHeight(size, crouched);
    auto landed = WalkBody(walls, {rules.arena, rules.portalRooms}, {height, size.radius}, walker, walk, seconds);
    if (!landed) return landed;
    body.feet = walker.feet;
    body.verticalVelocity = walker.verticalVelocity;
    body.grounded = walker.grounded ? 1 : 0;
    GoThrough(rules, start, height, body);
    return landed;
}

double StepSeconds(const WT::ActiveTime& time) { return static_cast<double>(time.delta) / 1e9; }
std::uint64_t StepNanos(const WT::ActiveTime& time) { return static_cast<std::uint64_t>(time.delta); }

// ---- Items: what a player holds (inventory-i1 declaration 3.5)

// The reload of the weapon a player holds (none: no reload to show).
HeldReload ReloadOf(const std::optional<Wielded>& wielded, const WeaponTiming* timing) {
    if (!wielded || timing == nullptr || !wielded->rules.magazine) return {};
    return HeldReload{timing->reloadEndTick, wielded->rules.magazine->reloadSeconds};
}

// The change of weapons a player is making (HeldChangeOf), with the weapon in its hand (none: no ActiveItem, no change).
HeldChange ChangeOf(ActiveQuery& active, const K::EntityId player, const std::optional<Wielded>& wielded) {
    const ActiveItem* item = active.Get<ActiveItem>(player);
    if (item == nullptr) return {};
    return HeldChangeOf(*item, *active.Get<ItemUse>(player), wielded ? std::optional<sim::WeaponRules>(wielded->rules) : std::nullopt);
}

// The weapon table's index of the weapon in a player's hand (none: it holds none).
std::optional<std::uint32_t> WeaponIndexOf(const std::optional<Wielded>& wielded) {
    return wielded ? std::optional<std::uint32_t>(wielded->weapon) : std::nullopt;
}

// What a player's pose reads of the weapon in its hand.
struct HeldNow final {
    HeldReload reload;
    HeldChange change;
    std::uint32_t holding = 0;
};
template <typename TimingQuery>
HeldNow HeldNowOf(ActiveQuery& active, TimingQuery& timings, const K::EntityId player, const std::optional<Wielded>& wielded) {
    return {ReloadOf(wielded, wielded ? timings.template Get<WeaponTiming>(wielded->state) : nullptr), ChangeOf(active, player, wielded), HoldingOf(WeaponIndexOf(wielded))};
}

// ---- The Systems of the fixed step

// The tick a change of weapons that began at since puts the weapon in hand away: its hideSeconds later (none in hand:
// at once). SwitchWeapons acts on it and the first person's clips are timed by it.
std::uint64_t PutAwayTick(const std::uint64_t since, const std::optional<double> hideSeconds, const std::uint64_t stepNanos) {
    return since + (hideSeconds ? sim::TicksFor(*hideSeconds, stepNanos) : 0);
}

// Whether a landing hurts its player: where the stage hurts the players (sim::HarmRules).
bool LandingHurts(const RuleTables& tables) { return tables.harm.playersTakeDamage; }

// Whether a player's shot hurts another player: where the stage hurts the players and the team rule lets one player
// hurt another (sim::TeammateRules: the players of a match are one team).
bool ShotHurtsPlayers(const RuleTables& tables) { return tables.harm.playersTakeDamage && tables.teammates.friendlyFire; }

// Both ends (the Client predicts its own player): the body moves (StepBody); a living body that lands from higher than
// the damage rules' safe height loses HP (sim::LandingDamage) where the stage hurts the players (sim::HarmRules), and
// one whose feet are below the kill height dies (wherever it is: that is the map's outside).
K::SystemResult MovePlayers(K::Query<K::Read<PlayerInput>, K::Read<CharacterKindId>, K::Write<PlayerCombat>, K::Write<PlayerBody>> players,
                            K::Query<K::Read<BodyEffects>> effects, ActiveQuery active, HeldQuery held, ItemQuery items,
                            K::Query<K::Write<WeaponTiming>> timings, Walls walls, K::Res<GameRules> rules, K::Res<MatchInfo> info,
                            K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time) {
    std::optional<P::Physics3dError> failure;
    const double seconds = StepSeconds(*time);
    if (!(seconds > 0.0)) return {};
    const std::uint64_t now = tick->value;
    const StatView view = ViewOf(*rules, items);
    players.ForEach([&](const K::EntityId id, const PlayerInput& input, const CharacterKindId& kind, K::Mut<PlayerCombat> combat, K::Mut<PlayerBody> body) {
        if (failure) return;
        PlayerBody next = body.Read();
        const bool alive = combat.Read().life == sim::LifeState::Alive;
        const sim::Movement movement = FinalMovement(view, id, kind, effects.Get<BodyEffects>(id), active.Get<ItemUse>(id));
        auto stepped = StepBody(walls, *rules, KindOf(*rules, kind).bodySize, movement, next, Playable(input, *info, now), alive, seconds);
        if (!stepped) {
            failure = std::move(stepped).error();
            return;
        }
        if (!(next == body.Read())) body.Get() = next;
        if (!alive) return;
        const std::uint32_t damage = LandingHurts(rules->tables) ? sim::LandingDamage(movement.gravity, rules->tables.damage, *stepped) : 0;
        const bool fellOut = sim::BelowKillHeight(rules->arena, next.feet.y);
        if (damage == 0 && !fellOut) return;
        PlayerCombat after = combat.Read();
        // The landing meets no part: it takes from the whole.
        StruckTo(after, fellOut ? 0 : sim::Hurt({.hp = after.hp}, nullptr, damage).left.hp, now);
        if (after.hp == 0) Die(after, WieldedBy(*rules, active, held, items, id), timings, rules->tables.death, now, StepNanos(*time));
        combat.Get() = after;
    });
    if (failure) return PhysicsFailed(*failure);
    return {};
}

// A shot of the weapon a player holds at this tick: its cooldown starts, the player's shot is counted.
void Fire(WeaponTiming& timing, PlayerCombat& combat, const sim::WeaponRules& weapon, const std::uint64_t now, const std::uint64_t step) {
    timing.nextShotTick = now + sim::TicksFor(weapon.cooldownSeconds, step);
    combat.lastShotTick = now;
    ++combat.shots;
}

// Both ends (the Client predicts its own player): a living player changes weapons (weapon-switch declaration 4.2). A
// change begins when the player is not putting a weapon away (taking one out may be cut short: the user's decision,
// v8-arch-gyo2-weapon-switch-draw-interrupt), and the step's select names another slot that holds a weapon, or the default weapon (kSelectDefaultWeapon, slot 0) when another is in hand (an empty slot, a slot holding no weapon, the slot in hand or one the character does not have: no
// change); the weapon in hand stops its reload (the magazine and the carried rounds untouched). The weapon in hand is
// put away over its hideSeconds (none in hand: at once); at that step the slot changes and the new weapon is taken out
// over its drawSeconds (ActiveItem::readyTick). A dead player's change waits; its respawn starts it over (RespawnPlayers).
// A change ends a use under way (ItemUse), nothing used up: the weapon in hand was put away as the use began, so it is put
// away since then. SwitchWeapons is the one writer of a change (item-funnel-refactor declaration 4.3; the starting
// values at a spawn, a respawn and PutCarried aside, and UseItems, which takes the weapon in hand out again), so what
// the items' moves do to the hand follows from the state it reads:
//   - a weapon picked up or put in a slot empty-handed (WeaponTaken, the step before): while the player is still
//     empty-handed and the weapon is in one of its own slots that can wield it (not in a pocket or a container), a
//     change to that slot begins as of the step it was taken; one put in the place of the weapon in hand is taken out
//     over its draw. (A weapon moved from one weapon slot to another: MoveItems has the hand follow, FollowWeapons);
//   - (a) no change under way and the slot in hand (not 0) holds no weapon any more: a change to the default weapon
//     begins (nothing to put away: it ends at once, over the default weapon's draw);
//   - (b) the weapon put away and the slot it goes to holds no weapon: the change ends where it began; when that slot
//     holds none either, it goes to the default weapon from now.
// At a Client a weapon new to it may be here with its timing alone: net writes what rolls back of an entity before the
// rest, and the steps are run again in between (arriving). A slot without a weapon may be that one's then: neither
// (a) nor (b) is concluded until it is known.
K::SystemResult SwitchWeapons(K::Query<K::Read<PlayerInput>, K::Read<PlayerCombat>, K::Write<ActiveItem>, K::Write<ItemUse>> players, HeldQuery held,
                              ItemQuery items, K::Query<K::Write<WeaponTiming>> timings,
                              K::Query<K::With<WeaponTiming>, K::Without<Item>, K::Without<ActiveItem>> arriving, K::MessageReader<WeaponTaken> taken,
                              K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const std::uint64_t step = StepNanos(*time);
    std::map<K::EntityId, std::vector<const WeaponTaken*>> picked;
    for (const WeaponTaken* message : taken.Read()) picked[message->actor].push_back(message);
    players.ForEach([&](const K::EntityId id, const PlayerInput& given, const PlayerCombat& combat, K::Mut<ActiveItem> cell, K::Mut<ItemUse> use) {
        if (combat.life != sim::LifeState::Alive) return;
        const PlayerInput& input = Playable(given, *info, now);
        ActiveItem active = cell.Read();
        const auto change = [&](const std::uint32_t to, const std::uint64_t since, const K::EntityId putAway) {
            BeginChange(active, to, use.Read().Using() ? use.Read().startTick : since, putAway, timings);
            EndUse(use);
        };
        if (const auto found = picked.find(id); found != picked.end()) {
            for (const WeaponTaken* weapon : found->second) {
                const ItemIn* in = items.Get<ItemIn>(weapon->item);
                if (active.slot != 0 && in != nullptr && in->holder == id && in->slot == active.slot) {
                    // Its draw, a change under way or not: a change that ends where it began leaves this weapon in hand.
                    const std::optional<Wielded> drawn = WeaponInSlot(*rules, held, items, id, active.slot);
                    if (drawn) active.readyTick = weapon->tick + sim::TicksFor(drawn->rules.drawSeconds, step);
                    EndUse(use);
                    continue;
                }
                if (active.slot != 0 || active.Changing() || in == nullptr || in->holder != id || !CanWield(*rules, in->slot)) continue;
                // The default weapon in hand keeps its state on the player.
                change(in->slot, weapon->tick, id);
            }
        }
        const std::optional<Wielded> inHand = WeaponInSlot(*rules, held, items, id, active.slot);
        if (!active.Changing() && active.slot != 0 && !inHand && arriving.Count() == 0) change(0, now, 0);
        const std::uint32_t wanted = input.select == kSelectDefaultWeapon ? 0U : input.select;
        if (!active.Changing() && input.present != 0 && input.select != 0 && wanted != active.slot &&
            WeaponInSlot(*rules, held, items, id, wanted)) {
            change(wanted, now, inHand ? inHand->state : 0);
        }
        if (active.Changing()) {
            const auto hide = inHand ? std::optional<double>{inHand->rules.hideSeconds} : std::nullopt;
            if (now >= PutAwayTick(active.since, hide, step)) {
                if (const std::optional<Wielded> next = WeaponInSlot(*rules, held, items, id, active.target)) {
                    TakeOut(active, active.target, *next, now, step);
                } else if (arriving.Count() != 0) {
                    // It may be the slot's: the change waits for it.
                } else if (active.slot == 0 || inHand) {
                    // The slot it goes to no longer holds a weapon: the change ends where it began.
                    active.target = active.slot;
                } else {
                    // Neither end holds a weapon: the default weapon is taken out, a change from now.
                    TakeOut(active, 0, *WeaponInSlot(*rules, held, items, id, 0), now, step);
                    active.since = now;
                }
            }
        }
        if (!(active == cell.Read())) cell.Get() = active;
    });
    return {};
}

// Both ends: the weapon a player holds (ActiveItem; 0: its default weapon, whose timing the player keeps) reloads and
// fires, once it is ready (not while the player changes
// weapons: SwitchWeapons; nor while it uses an item: UseItems). A reload starts when the magazine is not full and the
// player carries a round of its caliber, and when it ends takes what the magazine lacks from those stacks, in slot
// order (as many as there are). The trigger is the press of Fire, or for an automatic weapon Fire held too (it keeps
// firing on the cooldown); a press on an empty magazine, when it could fire, is a click (PlayerCombat::lastDryTick).
// A weapon without a magazine fires on its cooldown alone and does not reload. Whether the player may fire or begin a
// reload is JudgeAction's: before the start it may not.
K::SystemResult UseWeapons(K::Query<K::Read<PlayerInput>, K::Write<PlayerCombat>> players, ActiveQuery active, HeldQuery held,
                           ItemQuery items, K::Query<K::Write<Magazine>> magazines, K::Query<K::Write<WeaponTiming>> timings,
                           K::Query<K::Write<Stack>> stacks, K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick,
                           K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const std::uint64_t step = StepNanos(*time);
    const bool playing = IsPlaying(*info, now);
    players.ForEach([&](const K::EntityId id, const PlayerInput& input, K::Mut<PlayerCombat> cell) {
        // Not even a reload under way ends for the dead.
        if (cell.Read().life != sim::LifeState::Alive) return;
        const std::optional<Wielded> wielded = WieldedBy(*rules, active, held, items, id);
        if (!wielded) return;
        auto timingCell = timings.GetMut<WeaponTiming>(wielded->state);
        if (!timingCell) return;
        WeaponTiming timing = timingCell.Read();
        PlayerCombat combat = cell.Read();
        const ActiveItem* hand = active.Get<ActiveItem>(id);
        const bool steering = input.present != 0 && hand != nullptr && HandsFree(*hand, *active.Get<ItemUse>(id), now);
        const bool trigger = input.Pressed(kPressFire) || (wielded->rules.automatic && input.Held(kHoldFire));
        const auto may = [&](const PlayerAction action) {
            return !JudgeAction({.action = action, .rules = *rules, .playing = playing, .alive = true,
                                 .item = items.Get<Item>(wielded->state), .weapon = &wielded->rules});
        };
        if (!wielded->rules.magazine) {
            if (steering && trigger && now >= timing.nextShotTick && may(PlayerAction::Fire)) Fire(timing, combat, wielded->rules, now, step);
        } else if (auto magazineCell = magazines.GetMut<Magazine>(wielded->state)) {
            const sim::MagazineRules& magazine = *wielded->rules.magazine;
            std::uint32_t rounds = magazineCell.Read().rounds;
            const auto carried = [&] { return RoundStacks(*rules, held, items, stacks, id, magazine.caliber); };
            // The reload that ends now takes what the magazine lacks, stack by stack.
            if (timing.reloadEndTick != 0 && now >= timing.reloadEndTick) {
                std::uint32_t lacking = magazine.capacity > rounds ? magazine.capacity - rounds : 0;
                for (const K::EntityId stackId : carried()) {
                    if (lacking == 0) break;
                    auto stack = stacks.GetMut<Stack>(stackId);
                    const std::uint32_t taken = std::min(lacking, stack.Read().count);
                    if (taken == 0) continue;
                    stack->count -= taken;
                    rounds += taken;
                    lacking -= taken;
                }
                timing.reloadEndTick = 0;
            }
            if (steering && timing.reloadEndTick == 0) {
                const auto startsReload = [&] {
                    if (!input.Pressed(kPressReload) || rounds >= magazine.capacity || !may(PlayerAction::Reload)) return false;
                    const auto stacksOf = carried();
                    return std::any_of(stacksOf.begin(), stacksOf.end(),
                                       [&](const K::EntityId found) { return stacks.Get<Stack>(found)->count > 0; });
                };
                if (startsReload()) {
                    timing.reloadEndTick = now + sim::TicksFor(magazine.reloadSeconds, step);
                } else if (trigger && now >= timing.nextShotTick && may(PlayerAction::Fire)) {
                    if (rounds > 0) {
                        --rounds;
                        Fire(timing, combat, wielded->rules, now, step);
                    } else if (input.Pressed(kPressFire)) {
                        // The trigger pulled on an empty magazine: a click, once a press (held, an automatic does not
                        // click again); nothing else moves (sound-fill declaration 2.1).
                        combat.lastDryTick = now;
                    }
                }
            }
            if (rounds != magazineCell.Read().rounds) magazineCell->rounds = rounds;
        }
        if (!(timing == timingCell.Read())) timingCell.Get() = timing;
        if (!(combat == cell.Read())) cell.Get() = combat;
    });
    return {};
}

// Both ends (the Client predicts its own player): the effects on a living body give and take HP on their beats
// (HpAfterBeats; none taken where the stage does not hurt the players), kill as anything that takes the last of it does,
// and go once their time is over; the dead have none. The one place they end, but for a cure and for
// the one too many (GiveEffect). After all that gives an effect in the step's own phase, so that one given and one ending
// at a tick are seen the same way everywhere.
K::SystemResult ApplyEffects(K::Query<K::Read<CharacterKindId>, K::Write<PlayerCombat>, K::Write<BodyEffects>> players, ActiveQuery active,
                             HeldQuery held, ItemQuery items, K::Query<K::Write<WeaponTiming>> timings, K::Res<GameRules> rules,
                             K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const std::uint64_t step = StepNanos(*time);
    const StatView view = ViewOf(*rules, items);
    players.ForEach([&](const K::EntityId id, const CharacterKindId& kind, K::Mut<PlayerCombat> combat, K::Mut<BodyEffects> body) {
        if (body.Read().list.empty()) return;
        if (combat.Read().life == sim::LifeState::Alive) {
            const std::uint32_t hp = HpAfterBeats(rules->effects, body.Read(),
                                                  {.hp = combat.Read().hp, .maximumHp = FinalCharacterStats(view, id, kind).maximumHp,
                                                   .harms = rules->tables.harm.playersTakeDamage},
                                                  now, step);
            if (hp != combat.Read().hp) {
                PlayerCombat after = combat.Read();
                after.hp = hp;
                if (hp == 0) Die(after, WieldedBy(*rules, active, held, items, id), timings, rules->tables.death, now, step);
                combat.Get() = after;
            }
        }
        if (combat.Read().life != sim::LifeState::Alive) {
            body->list.clear();
            return;
        }
        const auto over = [now](const BodyEffect& on) { return now >= on.Until(); };
        if (std::any_of(body.Read().list.begin(), body.Read().list.end(), over)) std::erase_if(body->list, over);
    });
    return {};
}

// The Match (and a Local World): a stack a reload or a use emptied is removed in the same step (a Client's prediction
// keeps it at 0 until the Match's removal reaches it), and told of (StackUsedUp).
K::SystemResult RemoveEmptyStacks(K::Query<K::Read<Stack>> stacks, ItemQuery items, K::Despawn despawn, K::MessageWriter<StackUsedUp> usedUp) {
    stacks.ForEach([&](const K::EntityId id, const Stack& stack) {
        if (stack.count != 0) return;
        if (const ItemIn* in = items.Get<ItemIn>(id)) usedUp.Send(StackUsedUp{in->holder, in->slot, items.Get<Item>(id)->definition});
        despawn.Entity(id);
    });
    return {};
}

// The players JudgeShots shoots with and at.
struct JudgedPlayers final {
    using Bodies = K::Query<K::Read<PlayerBody>, K::Read<CharacterKindId>, K::Write<PlayerCombat>, K::Write<ShotRecord>, K::Write<HitLog>>;
    using Motions = K::Query<K::Read<PlayerMotion>, K::Read<Owner>>;
    using ParamFields = K::TypeList<Bodies, Motions>;
    Bodies bodies;
    Motions motions;
};
struct JudgedMonsters final {
    using Bodies = K::Query<K::Read<MonsterBody>, K::Read<CharacterKindId>, K::Write<MonsterHealth>>;
    using Acts = K::Query<K::Read<MonsterAct>>;
    using ParamFields = K::TypeList<Bodies, Acts, K::Local<character::MonsterPoser>>;
    Bodies bodies;
    Acts acts;
    K::Local<character::MonsterPoser> poser;
    // (One without a brain has none, and never attacks.)
    [[nodiscard]] MonsterAct ActOf(const K::EntityId monster) const {
        const MonsterAct* act = acts.Get<MonsterAct>(monster);
        return act != nullptr ? *act : MonsterAct{};
    }
};

// What a body is posed with, kept from one to the next.
struct Posing final {
    using ParamFields = K::TypeList<K::Local<character::KeptPoser>, K::Local<GYO::Engine::Animation::LayerFades>>;
    K::Local<character::KeptPoser> kept;
    K::Local<GYO::Engine::Animation::LayerFades> fades;
};

// A step: its tick and how long it is.
struct StepAt final {
    std::uint64_t tick = 0;
    std::uint64_t nanos = 0;
};

// One straight of a shot's way: the first from the eye along the view, the second from the doorway the first went into;
// range, as far as the weapon reaches or the doorway; wall, how far the world's nearest hit is.
struct ShotPath final {
    Math::Ray ray;
    float range = 0.0F;
    std::optional<float> wall{};
};

// What a player's hit shapes are placed from: its own state, and what it holds.
struct PosedPlayer final {
    const Owner& owner;
    const PlayerBody& body;
    const PlayerCombat& combat;
    const HitLog& hits;
    const PlayerMotion& motion;
    HeldNow held;
};

// A player's hit shapes: its kind's, on its bones in this step's pose (port inventory PV2) when it has any.
std::vector<character::HitShape> PlaceShapes(const character::CharacterDefinition& kind, const PosedPlayer& player, Posing& posing, const StepAt& step) {
    std::vector<Math::Matrix4> modelSpace;
    if (kind.rig) {
        const sim::AnimationInput input = AnimationInputOf(player.owner, player.body, player.combat, player.hits, player.held.reload, step.tick,
                                                           step.nanos, player.held.change, player.held.holding);
        character::BodyPoser& poser = character::PoserFor(*posing.kept, kind.rig);
        // The fades as AnimatePlayers left them, on a copy: a shot judged on the pose moves nothing.
        *posing.fades = player.motion.fades;
        character::ResolveBody(*kind.rig, player.motion.locomotion, input, *posing.fades, poser);
        character::PoseBody(*kind.rig, poser, modelSpace);
    }
    return character::PlaceHitShapes(kind, modelSpace, player.body.feet, player.body.yaw);
}

// The bodies a shot is judged on when it is not this step's: those its shooter saw.
struct SeenBodies final {
    const BodyHistory* history = nullptr;
    double time = 0.0;
    [[nodiscard]] std::optional<BodySample> Of(const K::EntityId id) const { return history->At(id, time); }
};

// Where a shot strikes a player: on its shapes now, or (seen) on those its shooter saw. Who can be struck is of now
// either way: a dead one is struck by nothing, nor one SeatPlayers has not seated: it is not in the match. Of a life
// before this one nothing is struck: that player is dead.
std::optional<BodyHit> StrikePlayer(const GameRules& rules, JudgedPlayers& players, WeaponsInHand& weapons, Posing& posing,
                                    const K::EntityId target, const ShotPath& shot, const StepAt& step, const std::optional<SeenBodies>& seen) {
    const PlayerCombat& combat = *players.bodies.Get<PlayerCombat>(target);
    const PlayerMotion* motion = players.motions.Get<PlayerMotion>(target);
    if (combat.life != sim::LifeState::Alive || motion == nullptr) return std::nullopt;
    const character::CharacterDefinition& kind = KindOf(rules, *players.bodies.Get<CharacterKindId>(target));
    std::vector<character::HitShape> shapes;
    if (seen) {
        std::optional<BodySample> body = seen->Of(target);
        if (!body || body->lifeTick != combat.lifeTick) return std::nullopt;
        shapes = std::move(body->shapes);
    } else {
        const std::optional<Wielded> weapon = weapons.Of(rules, target);
        shapes = PlaceShapes(kind,
                             {*players.motions.Get<Owner>(target), *players.bodies.Get<PlayerBody>(target), combat, *players.bodies.Get<HitLog>(target),
                              *motion, HeldNowOf(weapons.active, weapons.timings, target, weapon)},
                             posing, step);
    }
    return StrikeBody(shapes, kind.parts, shot.ray, shot.range, shot.wall);
}

// A living monster as a shot meets it: as it is now, or (seen) as its shooter saw it. What the parts of its blocks do (moved,
// covered, exposed) is the step's own either way: a Client draws that at the step its own player is predicted at, the step the
// shot is judged in, not at the time it shows the monster's body at (pvp-boss declaration 6.1; ActsInOwnStep says when a
// model's attack is so). nullopt: its shooter saw none.
std::optional<SeenMonster> SeenBy(const JudgedMonsters& monsters, const K::EntityId target, const StepAt& step, const std::optional<SeenBodies>& seen) {
    const MonsterHealth& health = *monsters.bodies.Get<MonsterHealth>(target);
    const MonsterAct act = monsters.ActOf(target);
    SeenMonster monster{.id = target, .time = static_cast<double>(step.tick), .body = *monsters.bodies.Get<MonsterBody>(target), .act = act,
                        .hurtTick = health.hurtTick, .now = MomentOf(act, health, step.tick, step.nanos)};
    if (!seen) return monster;
    const std::optional<BodySample> was = seen->Of(target);
    if (!was) return std::nullopt;
    monster.time = seen->time;
    monster.body = MonsterBody{was->feet, was->yaw, was->gait};
    monster.act = was->act;
    monster.hurtTick = was->hurtTick;
    return monster;
}

// The row of the part a shot struck: how much the target's body takes there (its final values).
sim::BodyPart StruckPart(const StatView& view, const K::EntityId target, const CharacterKindId kind, const sim::HitPart struck) {
    std::optional<sim::BodyPart> part = FinalBodyPart(view, target, kind, struck);
    GYO_ASSERT(part && "the struck part is one of its kind's (StrikeBody)");
    return std::move(*part);
}

// Each shot of the step, by its shooter's ascending id: what it meets first, and what that takes. Shot after shot, not
// all placed first: one that dies or is hurt by a shot is so for the next. With the lag compensation rules (history) the
// bodies are where its shooter saw them; the walls and the doors, the shooter's own eye and who is alive are of now.
K::SystemResult JudgeShots(JudgedPlayers players, JudgedMonsters monsters, Harm harm, Posing posing, Sightlines walls,
                           K::Query<K::Read<Shootable>> shootable, K::Res<BodyHistory> history, K::Res<GameRules> rules,
                           K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time) {
    const StepAt step{tick->value, StepNanos(*time)};
    const StatView view = ViewOf(*rules, harm.weapons.items);
    for (const K::EntityId shooter : players.bodies.Entities()) {
        const PlayerCombat* fired = players.bodies.Get<PlayerCombat>(shooter);
        if (fired == nullptr || fired->lastShotTick != step.tick || fired->life != sim::LifeState::Alive) continue;
        // The weapon it fired with (the shot's tick is this step's: UseWeapons fired it).
        const std::optional<Wielded> weapon = harm.weapons.Of(*rules, shooter);
        if (!weapon) continue;
        std::optional<SeenBodies> seen;
        if (const auto at = history.Present() ? history->SeenBy(shooter) : std::nullopt) seen = SeenBodies{&*history, *at};
        const auto firstMet = [&](ShotPath shot) -> Base::Result<sim::ShotOutcome, P::Physics3dError> {
            // The world's nearest: the floor (nothing to name) or the first collider; a Shootable one is named.
            std::optional<sim::WorldHitCandidate> world;
            if (const std::optional<float> floor = FloorAlong(*rules, shot.ray)) world = sim::WorldHitCandidate{*floor, 0};
            auto wall = P::CastRay(walls, shot.ray, shot.range);
            if (!wall) return Base::Err(std::move(wall).error());
            if (*wall && (!world || (*wall)->hit.t < world->distance)) {
                world = sim::WorldHitCandidate{(*wall)->hit.t, shootable.Contains((*wall)->entity) ? (*wall)->entity : K::EntityId{0}};
            }
            if (world) shot.wall = world->distance;
            // monster: nullopt of a player, before whom there is nothing to try: it is asked first.
            struct Target final {
                K::EntityId id = 0;
                std::optional<SeenMonster> monster;
            };
            std::vector<BodyAhead<Target>> ahead;
            for (const K::EntityId target : players.bodies.Entities()) {
                if (target != shooter) ahead.push_back({Target{target, std::nullopt}});
            }
            const auto kindOf = [&](const K::EntityId monster) -> const character::CharacterDefinition& {
                return KindOf(*rules, *monsters.bodies.Get<CharacterKindId>(monster));
            };
            for (const K::EntityId target : monsters.bodies.Entities()) {
                if (!monsters.bodies.Get<MonsterHealth>(target)->Alive()) continue;
                std::optional<SeenMonster> monster = SeenBy(monsters, target, step, seen);
                const std::optional<float> from = monster ? MetFrom(kindOf(target), *monster, shot.ray, shot.range) : std::nullopt;
                if (from) ahead.push_back({Target{target, std::move(monster)}, *from});
            }
            const auto strike = [&](const Target& target) -> std::optional<sim::BodyHitCandidate> {
                std::optional<BodyHit> met;
                if (!target.monster) {
                    met = StrikePlayer(*rules, players, harm.weapons, posing, target.id, shot, step, seen);
                } else {
                    const character::CharacterDefinition& kind = kindOf(target.id);
                    met = StrikeBody(StruckShapes(kind, *target.monster, *monsters.poser), kind.parts, shot.ray, shot.range, shot.wall);
                }
                if (!met) return std::nullopt;
                return sim::BodyHitCandidate{target.id, met->distance, met->part};
            };
            return sim::ChooseShotOutcome(world, StrikeNearest(std::move(ahead), shot.wall, strike), shot.range);
        };
        const float reach = weapon->rules.shotRange;
        const Math::Ray sight = ViewRay(KindOf(*rules, *players.bodies.Get<CharacterKindId>(shooter)).bodySize, *players.bodies.Get<PlayerBody>(shooter));
        const std::optional<DoorwayAhead> doorway = rules->portalRooms.Ahead(sight, reach);
        auto met = firstMet({.ray = sight, .range = doorway ? doorway->distance : reach});
        if (!met) return PhysicsFailed(met.error());
        // Nothing before the doorway: the shot goes on from the other one with what is left of its range. Once only: a second
        // doorway on its way stops nothing and leads nowhere.
        float before = 0.0F;
        if (doorway && met->kind == sim::ShotHitKind::Miss) {
            before = doorway->distance;
            const PT::Passage& way = *doorway->way;
            met = firstMet({.ray = {way.Emerge(sight.origin + sight.direction * before), way.Vector(sight.direction)}, .range = reach - before});
            if (!met) return PhysicsFailed(met.error());
        }
        const sim::ShotOutcome outcome = *met;
        ShotRecord record;
        record.tick = step.tick;
        record.kind = outcome.kind;
        record.target = static_cast<K::EntityId>(outcome.target);
        record.part = outcome.part;
        record.distance = before + outcome.distance;
        const K::EntityId target = record.target;
        if (outcome.kind == sim::ShotHitKind::Body && monsters.bodies.Contains(target)) {
            // A monster is hurt whatever the stage and the team rule say: they are about the players.
            auto health = monsters.bodies.GetMut<MonsterHealth>(target);
            const CharacterKindId kind = *monsters.bodies.Get<CharacterKindId>(target);
            const sim::BodyPart part = StruckPart(view, target, kind, outcome.part);
            const sim::Hurting hurt = HurtPart(harm.partHealths, target, outcome.part, part, health.Read().hp, sim::ShotDamage(weapon->rules, part));
            record.damage = hurt.damage;
            if (hurt.left.hp != health.Read().hp) {
                if (hurt.left.hp != 0 && Flinches(KindOf(*rules, kind), monsters.ActOf(target), health.Read(), step.tick, step.nanos)) health->hurtTick = step.tick;
                health->hp = hurt.left.hp;
            }
            if (hurt.left.hp == 0) {
                health->deathTick = step.tick;
                health->killer = shooter;
            }
        } else if (outcome.kind == sim::ShotHitKind::Body && ShotHurtsPlayers(rules->tables)) {
            // (A shot that meets a player where one player's shot does not hurt another takes nothing: the shooter's
            // record says the hit, the target's knows of none.)
            const sim::BodyPart part = StruckPart(view, target, *players.bodies.Get<CharacterKindId>(target), outcome.part);
            record.damage = TakeHit(harm, *rules, {target, players.bodies.GetMut<PlayerCombat>(target), players.bodies.GetMut<HitLog>(target)},
                                    Hit{step.tick, shooter, outcome.part}, part, sim::ShotDamage(weapon->rules, part), step.nanos);
        }
        *players.bodies.GetMut<ShotRecord>(shooter) = record;
    }
    return {};
}

// Match: each player's animation moves to this step (its gait and jump, the profile's fades), for the hit shapes the
// next shots meet.
K::SystemResult AnimatePlayers(K::Query<K::Read<Owner>, K::Read<CharacterKindId>, K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<HitLog>,
                                        K::Write<PlayerMotion>> players,
                               ActiveQuery active, HeldQuery held, ItemQuery items, K::Query<K::Read<WeaponTiming>> timings,
                               K::Res<GameRules> rules, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time,
                               K::Local<character::KeptPoser> kept) {
    const std::uint64_t step = StepNanos(*time);
    players.ForEach([&](const K::EntityId id, const Owner& owner, const CharacterKindId& kind, const PlayerBody& body, const PlayerCombat& combat,
                        const HitLog& hits, K::Mut<PlayerMotion> motion) {
        const std::shared_ptr<const character::CharacterRig>& rig = KindOf(*rules, kind).rig;
        if (!rig) return;
        const std::optional<Wielded> weapon = WieldedBy(*rules, active, held, items, id);
        const HeldNow now = HeldNowOf(active, timings, id, weapon);
        const sim::AnimationInput input = AnimationInputOf(owner, body, combat, hits, now.reload, tick->value, step, now.change, now.holding);
        character::AnimateBody(*rig, motion->locomotion, motion->fades, input, character::PoserFor(*kept, rig));
    });
    return {};
}

// Match, with the lag compensation rules: the bodies of this step for the shots of this and the next steps (a dead one is
// not kept: it is struck by nothing), and the time each player's shots of this step are judged at: what it saw as it gave
// the step's input (a step whose input did not come has the last one's).
K::SystemResult RecordBodies(K::Query<K::Read<Owner>, K::Read<CharacterKindId>, K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<HitLog>,
                                      K::Read<PlayerMotion>> players,
                             K::Query<K::Read<MonsterBody>, K::Read<MonsterHealth>> monsters, K::Query<K::Read<MonsterAct>> acts,
                             K::Query<K::Read<N::PeerControls>, K::Read<N::PeerInput<PlayerInput>>> peers, ActiveQuery active, HeldQuery held,
                             ItemQuery items, K::Query<K::Read<WeaponTiming>> timings, Posing posing, K::ResMut<BodyHistory> history,
                             K::Res<GameRules> rules, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time) {
    const StepAt step{tick->value, StepNanos(*time)};
    BodyHistory& kept = history.Get();
    kept.Begin(step.tick);
    players.ForEach([&](const K::EntityId id, const Owner& owner, const CharacterKindId& kind, const PlayerBody& body, const PlayerCombat& combat,
                        const HitLog& hits, const PlayerMotion& motion) {
        if (combat.life != sim::LifeState::Alive) return;
        const std::optional<Wielded> weapon = WieldedBy(*rules, active, held, items, id);
        const HeldNow now = HeldNowOf(active, timings, id, weapon);
        kept.Add({.id = id, .lifeTick = combat.lifeTick, .crossings = body.crossings, .feet = body.feet, .yaw = body.yaw,
                  .shapes = PlaceShapes(KindOf(*rules, kind), {owner, body, combat, hits, motion, now}, posing, step)});
    });
    monsters.ForEach([&](const K::EntityId id, const MonsterBody& body, const MonsterHealth& health) {
        if (!health.Alive()) return;
        const MonsterAct* act = acts.Get<MonsterAct>(id);
        kept.Add({.id = id, .feet = body.feet, .yaw = body.yaw, .gait = body.gait, .act = act != nullptr ? *act : MonsterAct{}, .hurtTick = health.hurtTick});
    });
    peers.ForEach([&](K::EntityId, const N::PeerControls& controls, const N::PeerInput<PlayerInput>& input) {
        if (const auto at = RewoundTo(input.lastView, step.tick, kept.Limit())) kept.Saw(controls.entity, *at);
    });
    return {};
}

// What a player (re)appears between, beside the other players: the walls and the monsters.
struct SpawnSurroundings final {
    using Monsters = K::Query<K::Read<MonsterBody>, K::Read<MonsterHealth>, K::Read<CharacterKindId>>;
    using ParamFields = K::TypeList<Walls, Monsters>;
    Walls walls;
    Monsters monsters;
};
// The living bodies a player (re)appears away from: every monster's, and every player's but its own (except; 0: every one).
template <class Players>
std::vector<sim::UprightBody> LivingBodies(const GameRules& rules, SpawnSurroundings::Monsters& monsters, Players& players, const K::EntityId except = 0) {
    std::vector<sim::UprightBody> living;
    monsters.ForEach([&](K::EntityId, const MonsterBody& body, const MonsterHealth& health, const CharacterKindId& kind) {
        if (health.Alive()) living.push_back(UprightOf(KindOf(rules, kind), body));
    });
    for (const K::EntityId id : players.Entities()) {
        if (id == except || players.template Get<PlayerCombat>(id)->life != sim::LifeState::Alive) continue;
        living.push_back(UprightOf(rules.characters.Player(), *players.template Get<PlayerBody>(id)));
    }
    return living;
}

// Whether a standing body fits at a spawn: free of the walls and of every living body.
Base::Result<bool, P::Physics3dError> SpawnFree(const Walls& walls, const GameRules& rules, const sim::SpawnPoint& spawn,
                                                const std::vector<sim::UprightBody>& living) {
    const sim::BodySize& size = rules.characters.Player().bodySize;
    auto fits = Fits(walls, spawn.position, {size.height, size.radius});
    if (!fits || !*fits) return fits;
    const P::Capsule mine = BodyCapsule(sim::UprightBody{spawn.position, sim::BodyHeight(size, false), size.radius});
    for (const sim::UprightBody& other : living) {
        auto contact = P::FindContact(P::Shape{mine}, P::Pose{}, P::Shape{BodyCapsule(other)}, P::Pose{}, 0.0F);
        if (!contact) return Base::Err(std::move(contact).error());
        if (contact->has_value()) return false;
    }
    return true;
}

// The spawn a player (re)appears at, or nullopt when none is free (tried again on a later step).
Base::Result<std::optional<std::size_t>, P::Physics3dError> PickSpawn(const Walls& walls, const GameRules& rules,
                                                                       const std::vector<sim::UprightBody>& living) {
    std::vector<Math::Vec3> enemies;
    for (const sim::UprightBody& body : living) enemies.push_back(body.feet);
    std::optional<P::Physics3dError> failure;
    const auto chosen = sim::ChooseSpawn(rules.arena.spawns, enemies, [&](const sim::SpawnPoint& spawn) {
        if (failure) return false;
        auto free = SpawnFree(walls, rules, spawn, living);
        if (!free) {
            failure = std::move(free).error();
            return false;
        }
        return *free;
    });
    if (failure) return Base::Err(std::move(*failure));
    return chosen;
}

PlayerBody BodyAt(const sim::SpawnPoint& spawn) {
    PlayerBody body;
    body.feet = spawn.position;
    body.yaw = Math::WrapRadians(spawn.yaw);
    return body;
}

PlayerCombat FreshCombat(const sim::CharacterStats& stats, const std::uint32_t lives) {
    PlayerCombat combat;
    combat.hp = stats.maximumHp;
    combat.lives = lives;
    return combat;
}

// The Match (and a Local World), where the death rules respawn the dead (else JudgeRounds ends their round): a dead
// player reappears after the rules' time at the farthest free spawn, with its items: each weapon's magazine full where
// those rules say so (refill_magazines; no rounds taken from its stacks), its timing cleared (its default weapon's too,
// on the player), and ActiveItem on the first slot that holds a weapon (0: none, its default weapon).
K::SystemResult RespawnPlayers(K::Query<K::Write<PlayerBody>, K::Write<PlayerCombat>, K::Write<HitLog>, K::Read<CharacterKindId>> players,
                               K::Query<K::Write<N::DiffHistory<HitLog>>> hitHistories, K::Query<K::Write<PartHealth>> partHealths,
                               K::Query<K::Write<ActiveItem>> active, HeldQuery held, ItemQuery items,
                               K::Query<K::Write<Magazine>> magazines, K::Query<K::Write<WeaponTiming>> timings, SpawnSurroundings around,
                               K::Res<GameRules> rules, K::Res<WT::Tick> tick) {
    if (rules->tables.death.after != sim::AfterDeath::Respawn) return {};
    const std::uint64_t now = tick->value;
    const StatView view = ViewOf(*rules, items);
    // Ascending EntityId: a later respawn sees the bodies placed by earlier ones.
    for (const K::EntityId id : players.Entities()) {
        const PlayerCombat& combat = *players.Get<PlayerCombat>(id);
        if (combat.life != sim::LifeState::Dead || now < combat.respawnTick) continue;
        auto spawn = PickSpawn(around.walls, *rules, LivingBodies(*rules, around.monsters, players, id));
        if (!spawn) return PhysicsFailed(spawn.error());
        if (!*spawn) continue;
        const std::uint32_t lives = combat.lives + 1;
        const std::uint64_t lastShot = combat.lastShotTick;
        const std::uint32_t shots = combat.shots;
        const std::uint64_t lastDry = combat.lastDryTick;
        const std::uint64_t hurt = combat.hurtTick;
        *players.GetMut<PlayerBody>(id) = BodyAt(rules->arena.spawns[**spawn]);
        const CharacterKindId kind = *players.Get<CharacterKindId>(id);
        PlayerCombat fresh = FreshCombat(FinalCharacterStats(view, id, kind), lives);
        fresh.lifeTick = now;
        fresh.lastShotTick = lastShot;
        fresh.shots = shots;
        fresh.lastDryTick = lastDry;
        fresh.hurtTick = hurt;
        *players.GetMut<PlayerCombat>(id) = fresh;
        if (auto parts = partHealths.GetMut<PartHealth>(id)) {
            if (std::optional<PartHealth> whole = WholePartHealth(view, id, kind)) parts.Get() = std::move(*whole);
        }
        (void)N::ApplyDiff(players.GetMut<HitLog>(id), hitHistories.GetMut<N::DiffHistory<HitLog>>(id), HitLog::Diff{HitLog::Diff::Op::Clear, Hit{}});
        if (auto own = timings.GetMut<WeaponTiming>(id); own && !(own.Read() == WeaponTiming{})) own.Get() = WeaponTiming{};
        std::vector<std::pair<std::uint32_t, Item>> holding;
        if (const HeldItems* list = held.Get<HeldItems>(id)) {
            for (const K::EntityId item : *list) {
                const Item* definition = items.Get<Item>(item);
                const ItemIn* in = items.Get<ItemIn>(item);
                if (definition == nullptr || in == nullptr) continue;
                holding.emplace_back(in->slot, *definition);
                const std::optional<sim::WeaponRules> weapon = FinalWeaponRules(view, item, id);
                if (!weapon) continue;
                if (auto timing = timings.GetMut<WeaponTiming>(item); timing && !(timing.Read() == WeaponTiming{})) timing.Get() = WeaponTiming{};
                auto magazine = magazines.GetMut<Magazine>(item);
                if (rules->tables.death.refillMagazines && weapon->magazine && magazine && magazine.Read().rounds != weapon->magazine->capacity) magazine->rounds = weapon->magazine->capacity;
            }
        }
        const ActiveItem first = ActiveItem::Holding(FirstWeaponSlot(*rules, holding));
        if (auto slot = active.GetMut<ActiveItem>(id); slot && !(slot.Read() == first)) slot.Get() = first;
    }
    return {};
}

// ---- The Systems of the frame

// A player's components: world/Player.hpp.
using PlayerSpawn = K::Spawn<PlayerBundle>;

// Spawns a player of the players' kind from what it starts from, with an id from the World's allotter.
Base::Result<K::EntityId, K::KernelError> SpawnPlayer(PlayerSpawn& spawn, const GameRules& rules, const PlayerStart& start) {
    return std::apply([&](auto&&... parts) { return spawn.New(std::move(parts)...); }, PlayerParts(start, PlayerKind(rules)));
}

// The parts' own HP of a character of a kind just spawned, in the same System (no step sees one without the other).
template <class Commands>
void InsertPartHealth(const GameRules& rules, const K::EntityId id, const CharacterKindId kind, Commands& commands) {
    if (std::optional<PartHealth> whole = WholePartHealth(rules, id, kind)) commands.Insert(id, std::move(*whole));
}

using ItemSpawn = K::Spawn<K::Bundle<Item, ItemIn>>;

// The entry (integration declaration S7): the items of a user's plan (TakeCarried), spawned in the new player's slots
// with their state, in the same System as the player (no step sees one without the other).
template <class Commands>
K::SystemResult SpawnCarried(const std::optional<CarriedPlan>& plan, const K::EntityId player, ItemSpawn& spawn, Commands& commands) {
    if (!plan) return {};
    return MakeCarried(*plan, player, [&](const Item& item, const ItemIn& in) { return spawn.New(item, in); },
                       [&](const K::EntityId id, auto component) { commands.Insert(id, std::move(component)); });
}

// The Match closes a connection (the hand-in protocol's refusals and the wait's end), saying why in its log.
void CloseConnection(N::NetWorldLink& link, const N::Peer& peer, const std::string& why) {
    Base::Log(Base::LogLevel::Info, "object_fps_pvp", "user " + std::to_string(peer.userId) + ": the connection is closed (" + why + ")");
    if (link.service != nullptr && link.service->Server() != nullptr) link.service->Server()->Close(peer.connectionId);
}

// The two lines the seat rules' hold is measured by (disconnect-keep-seat declaration 9.4): a seat vacated (its
// connection ended, nobody took the player over) and a vacant seat taken over by a newer connection of its user -- the
// user, the World's tick and the monotonic clock's seconds (the gap the hold must cover: the second's minus the first's).
void LogSeat(const std::string_view what, const std::uint64_t user, const std::uint64_t tick) {
    const double seconds = static_cast<double>(GYO::Engine::Time::NowNs()) / 1e9;
    Base::Log(Base::LogLevel::Info, "object_fps_pvp",
              "seat " + std::string(what) + ": user " + std::to_string(user) + ", tick " + std::to_string(tick) + ", monotonic " + std::to_string(seconds));
}

// What a plan refused, as a receipt says it.
std::vector<RefusedEntry> ReceiptRefusals(const CarriedPlan& plan) {
    std::vector<RefusedEntry> refused;
    refused.reserve(plan.refused.size());
    for (const CarriedRefusal& refusal : plan.refused) refused.push_back(RefusedEntry{refusal.index, refusal.reason});
    return refused;
}

// A player departs (disconnect-keep-seat declaration 4.4; the user's decision Q4 A): the items it holds are removed,
// with what is inside them, then the player, in the System that decides it (ItemIn stays Detach: what becomes of the
// items is this one place). The paths that share it: the hold ran out (ExpireVacantSeats), the user was away when its
// game was settled (SettleRounds), and a player that leaves as dead where the death rules keep the items on it
// (LeaveAsDead: it is not respawned, so what it keeps leaves with it).
void Depart(const K::EntityId player, const HeldQuery& held, K::Despawn& despawn) {
    DespawnHeld(player, held, despawn);
    despawn.Entity(player);
}

// The user left the match (disconnect-keep-seat declaration 4.5, Q2 A): a connection of theirs is refused from now on.
// Only where a connection is seated on its hand-in (waitForHandIn: the stage takes the carried items): without, a user
// who comes again is seated as before.
void NoteLeft(const SeatedPlayers& state, const MatchSeats& seats, const std::uint64_t user) {
    if (state.waitForHandIn && seats.seats) seats.seats->Leave(user);
}

// Whether the user left the match (NoteLeft).
bool HasLeft(const MatchSeats& seats, const std::uint64_t user) { return seats.seats && seats.seats->Left(user); }

// A player whose user left the match by itself -- it asked to leave (LeaveOnRequest) or refused to come back (a
// hand-in with another request: HandInDesk::Answer) --, or whose round failed (SettleRounds), dies as a death does
// (inventory-i4-death declaration 4.8): noted
// for LeaveAsDead, later in this frame, once (two hand-ins of the user in one frame may both find the player there: its
// removal applies at the stage's end).
void LeaveAsDeadLater(SeatedPlayers& state, const K::EntityId player) {
    if (std::find(state.leavingAsDead.begin(), state.leavingAsDead.end(), player) == state.leavingAsDead.end()) {
        state.leavingAsDead.push_back(player);
    }
}

// The user's seat is vacant no more: it is not held for them either.
void EndVacancy(SeatedPlayers& state, const MatchSeats& seats, const std::uint64_t user) {
    if (state.vacant.erase(user) != 0 && seats.seats) seats.seats->Unhold(user);
}

// A vacant seat's player departs: its seat is no longer held, and its user has left the match. One whose round failed
// leaves as dead (LeaveAsDead: what it holds stays as the death rules say).
void DepartVacant(SeatedPlayers& state, const MatchSeats& seats, const std::uint64_t user, const RoundResult result, const HeldQuery& held,
                  K::Despawn& despawn) {
    const auto vacant = state.vacant.find(user);
    if (vacant == state.vacant.end()) return;
    if (result == RoundResult::Failed) {
        LeaveAsDeadLater(state, vacant->second.player);
    } else {
        Depart(vacant->second.player, held, despawn);
    }
    EndVacancy(state, seats, user);
    NoteLeft(state, seats, user);
}

// Whether nobody is seated yet: the World generates, or the players that came along are not made (SeatCarriedOn).
bool NotSeatingYet(const O::WorldGeneration& generation, const SeatedPlayers& state) { return generation.Generating() || !state.carriedOn.empty(); }

// How many steps a vacant seat's user has been away (nullopt: its time does not run yet). One that came along to this leg
// has been away since the match started here: its Client loads until then.
std::optional<std::uint64_t> AwayTicks(const VacantSeat& seat, const MatchInfo& info, const std::uint64_t tick) {
    if (!seat.broughtOn) return tick - seat.sinceTick;
    if (info.phase != MatchPhase::Playing) return std::nullopt;
    return tick - std::max(seat.sinceTick, info.startTick);
}

// The connection that controls a player (0: none).
K::EntityId ControllerOf(const SeatedPlayers& state, const K::EntityId player) {
    for (const auto& [peer, controlled] : state.byPeer) {
        if (controlled == player) return peer;
    }
    return 0;
}

// What a seat's hand-in answers need of the System that answers (TakeHandIns, SeatHandedIn).
template <class Commands>
struct HandInDesk final {
    SeatedPlayers& state;
    const MatchSeats& seats;
    N::NetWorldLink& link;
    const K::Query<K::Read<N::Peer>>& peers;
    Commands& controls;
    K::MessageWriter<CarriedReceived>& receipts;
    std::uint64_t tick = 0;

    // Another connection of the user that controls the player gives it up and is closed (a user's newer connection
    // replaces the older one: v8-arch-gyo2-direct-connect-and-kick-old).
    void TakeFromOther(const K::EntityId peer, const K::EntityId player, const std::string& why) {
        const K::EntityId other = ControllerOf(state, player);
        if (other == 0 || other == peer) return;
        state.byPeer.erase(other);
        controls.template Remove<N::PeerControls>(other);
        if (const N::Peer* connection = peers.template Get<N::Peer>(other)) CloseConnection(link, *connection, why);
    }

    // A hand-in (peer, its connection, user, request) of a user whose entry's player is in the World, by the table of
    // save-loadout declaration 6.3 (revision 10; disconnect-keep-seat declaration 4.5):
    //   - the request is the entry's: the connection takes the player over (from its vacant seat, the hold given back,
    //     or from another connection of the user, which is closed) and gets the entry's receipt, intact;
    //   - another request: the user refused to come back (gave the game up, or plays on another machine: the Match does
    //     not tell them apart): the player leaves as dead (LeaveAsDead; inventory-i4-death declaration 4.8, which changes
    //     the departure of revision 10), its vacant seat no longer held, the user has left the match, and the connection
    //     is closed (as is another connection of the user that controlled the player).
    void Answer(const K::EntityId peer, const N::Peer& connection, const std::uint64_t user, const std::uint64_t request,
                const HandInEntry& entry) {
        const K::EntityId player = entry.player;
        state.waiting.erase(peer);
        state.pending.erase(peer);
        if (request == entry.request) {
            if (const auto vacant = state.vacant.find(user); vacant != state.vacant.end() && vacant->second.player == player) {
                EndVacancy(state, seats, user);
                LogSeat("taken over", user, tick);
            }
            TakeFromOther(peer, player, "a newer connection of the user took the player over");
            if (!state.byPeer.contains(peer)) {
                state.byPeer[peer] = player;
                controls.Insert(peer, N::PeerControls{player});
            }
            receipts.Send(CarriedReceived{peer, request, true, entry.refused});
            return;
        }
        TakeFromOther(peer, player, "left the match");
        if (state.byPeer.erase(peer) != 0) controls.template Remove<N::PeerControls>(peer);
        if (const auto vacant = state.vacant.find(user); vacant != state.vacant.end() && vacant->second.player == player) {
            EndVacancy(state, seats, user);
        }
        LeaveAsDeadLater(state, player);
        NoteLeft(state, seats, user);
        CloseConnection(link, connection, "left the match");
    }
};

// Match, Main/Update before TakeHandIns, SeatPlayers and SettleRounds: each LeaveMatch a Client sent (disconnect-keep-seat
// declaration 4.11), from Peer P of user U:
//   - P controls a player: P controls it no more and the player leaves as dead in this frame (LeaveAsDead;
//     inventory-i4-death declaration 4.8; never a vacant seat: a connection that ends in the same frame finds no
//     player); U has left the match; LeftMatch goes to P;
//   - U's game was settled: nothing (its CarriedOut is the answer);
//   - U has left already (a LeaveMatch sent again): LeftMatch only;
//   - else (P not seated yet): P's hand-in is dropped and P waits no more (a later hand-in seats nothing); U has left
//     the match, and U's player, if one waits in a vacant seat, leaves as dead; LeftMatch goes to P.
// A LeaveMatch of a frame that also ends U's game (EndRound) comes first: SettleRounds finds no player.
K::SystemResult LeaveOnRequest(K::MessageReader<N::FromPeer<LeaveMatch>> leaves, K::ResMut<SeatedPlayers> seated, K::Res<MatchSeats> seats,
                               K::Res<O::WorldGeneration> generation, K::CommandsFor<K::Inserts<>, K::Removes<N::PeerControls>> controls,
                               K::MessageWriter<LeftMatch> replies) {
    // Read with the hand-ins, once the players are seated (TakeHandIns).
    if (NotSeatingYet(*generation, *seated)) return {};
    for (const N::FromPeer<LeaveMatch>* leave : leaves.Read()) {
        SeatedPlayers& state = seated.Get();
        const std::uint64_t user = leave->userId;
        if (const auto seat = state.byPeer.find(leave->peer); seat != state.byPeer.end()) {
            const K::EntityId player = seat->second;
            state.byPeer.erase(seat);
            controls.Remove<N::PeerControls>(leave->peer);
            LeaveAsDeadLater(state, player);
            NoteLeft(state, *seats, user);
            replies.Send(LeftMatch{leave->peer});
            continue;
        }
        if (state.settled.contains(user)) continue;
        if (!HasLeft(*seats, user)) {
            state.pending.erase(leave->peer);
            state.waiting.erase(leave->peer);
            if (const auto vacant = state.vacant.find(user); vacant != state.vacant.end()) {
                LeaveAsDeadLater(state, vacant->second.player);
                EndVacancy(state, *seats, user);
            }
            NoteLeft(state, *seats, user);
        }
        replies.Send(LeftMatch{leave->peer});
    }
    return {};
}

// Match, Main/Update before SeatPlayers: each hand-in a Client sent (save-loadout declaration 6.3, revision 10), from
// Peer P of user U with request R:
//   - R is the request U's last round in an earlier World of the match settled (settledBefore): the settlement is sent
//     again, on any stage: the connection may have ended before it came (pvp-extraction-loop declaration 2.5 (b)). On a
//     stage that takes the carried items U goes on here with another request where the leg before took them too
//     (cameCarrying: pvp-save-next-leg declaration 4.2; CarriedOut::goesOn, where the team stays together). One that
//     left the match since (Seats::LeaveAllBut), and any after a leg that took nothing, is told with it that it may
//     leave (LeftMatch): it came for that only;
//   - R is a request of U's already settled: the settlement is sent again (CarriedOut). The connection is not closed
//     here: a Close now drops the reply queued this frame (net's Connection::Close sends only the Disconnect); it is
//     never seated, so the wait closes it (waitForHandIn), and the Client leaves on the CarriedOut;
//   - U has left the match (a connection admitted before): the connection is closed ("left the match");
//   - U's entry's player is in the World: HandInDesk::Answer (R the entry's: P takes the player over; another R: the
//     player leaves as dead, U has left, P is closed);
//   - U's game was settled (another R): U has left, P is closed (a settled user comes back only for its CarriedOut);
//   - else the hand-in is kept for P's seat (SeatHandedIn; a later one of P replaces it).
// Without waitForHandIn (the stage takes nothing) a player is seated without one, and any other hand-in is neither taken
// nor answered.
K::SystemResult TakeHandIns(K::MessageReader<N::FromPeer<HandInCarried>> handIns, K::Query<K::Read<Owner>> players,
                            K::Query<K::Read<N::Peer>> peers, K::ResMut<SeatedPlayers> seated, K::Res<MatchSeats> seats,
                            K::ResMut<N::NetWorldLink> link, K::Res<O::WorldGeneration> generation, K::Res<WT::Tick> tick,
                            K::CommandsFor<K::Inserts<N::PeerControls>, K::Removes<N::PeerControls>> controls,
                            K::MessageWriter<CarriedReceived> receipts, K::MessageWriter<CarriedOut> settlements, K::MessageWriter<LeftMatch> lefts) {
    // The hand-ins wait, unread, with the connections SeatPlayers holds until the players can be seated.
    if (NotSeatingYet(*generation, *seated)) return {};
    for (const N::FromPeer<HandInCarried>* handIn : handIns.Read()) {
        const N::Peer* peer = peers.Get<N::Peer>(handIn->peer);
        if (peer == nullptr) continue;  // the connection is gone
        SeatedPlayers& state = seated.Get();
        const std::uint64_t user = handIn->userId;
        const std::uint64_t request = handIn->message.request;
        if (const auto before = state.settledBefore.find(user); before != state.settledBefore.end()) {
            if (before->second.request == request) {
                CarriedOut again = before->second;
                again.peer = handIn->peer;
                const bool mayPlay = state.waitForHandIn && state.cameCarrying && !HasLeft(*seats, user);
                again.goesOn = mayPlay && state.waitsForTeam;
                settlements.Send(std::move(again));
                if (state.waitForHandIn && !mayPlay) lefts.Send(LeftMatch{handIn->peer});
                continue;
            }
            // Its user has that settlement written, or it would hand the same request in.
            if (state.waitForHandIn) state.settledBefore.erase(before);
        }
        if (!state.waitForHandIn) continue;  // the stage takes nothing: the hand-in is not taken, nor answered
        const auto done = state.settled.find(user);
        if (done != state.settled.end()) {
            if (const auto out = done->second.find(request); out != done->second.end()) {
                CarriedOut again = out->second;
                again.peer = handIn->peer;
                settlements.Send(std::move(again));
                continue;
            }
        }
        if (HasLeft(*seats, user)) {
            CloseConnection(*link, *peer, "left the match");
            continue;
        }
        const auto entry = state.entries.find(user);
        if (entry != state.entries.end() && players.Get<Owner>(entry->second.player) != nullptr) {
            HandInDesk<decltype(controls)> desk{state, *seats, link.Get(), peers, controls, receipts, tick->value};
            desk.Answer(handIn->peer, *peer, user, request, entry->second);
            continue;
        }
        if (done != state.settled.end()) {
            NoteLeft(state, *seats, user);
            CloseConnection(*link, *peer, "left the match");
            continue;
        }
        state.pending[handIn->peer] = PendingHandIn{user, request, handIn->message.items};
    }
    return {};
}

// A new player at the farthest free spawn from the living (no free spawn now: the first one; a spawn is never inside a
// wall, and bodies may overlap until they move), made from plan (none: empty-handed) with its items in the same
// System; nobody controls it yet.
template <class Commands>
Base::Result<K::EntityId, K::KernelError> SpawnEntering(const std::uint64_t user, const std::optional<CarriedPlan>& plan,
                                                        std::vector<sim::UprightBody>& living, const Walls& walls, const GameRules& rules,
                                                        const std::uint64_t tick, PlayerSpawn& spawn, ItemSpawn& spawnItem, Commands& commands) {
    auto chosen = PickSpawn(walls, rules, living);
    if (!chosen) return Base::Err(std::move(PhysicsFailed(chosen.error())).error());
    const PlayerBody body = BodyAt(rules.arena.spawns[chosen->value_or(0)]);
    // As it enters it has no items: its final values are the character's base values.
    PlayerCombat combat = FreshCombat(rules.characters.Player().stats, 1);
    combat.lifeTick = tick;
    auto id = SpawnPlayer(spawn, rules, {.body = body, .combat = combat, .user = user, .active = plan ? plan->active : ActiveItem::Holding(0)});
    if (!id) return Base::Err(std::move(id).error());
    InsertPartHealth(rules, *id, PlayerKind(rules), commands);
    if (auto items = SpawnCarried(plan, *id, spawnItem, commands); !items) return Base::Err(std::move(items).error());
    living.push_back(UprightOf(rules.characters.Player(), body));
    return *id;
}

// The same, controlled by peer.
template <class Commands>
Base::Result<K::EntityId, K::KernelError> SpawnSeated(const K::EntityId peer, const std::uint64_t user, const std::optional<CarriedPlan>& plan,
                                                      std::vector<sim::UprightBody>& living, const Walls& walls, const GameRules& rules,
                                                      const std::uint64_t tick, PlayerSpawn& spawn, ItemSpawn& spawnItem, Commands& controls) {
    auto id = SpawnEntering(user, plan, living, walls, rules, tick, spawn, spawnItem, controls);
    if (id) controls.Insert(peer, N::PeerControls{*id});
    return id;
}

// Match: a player for each user that connects (at the farthest free spawn). A user's newer connection takes their
// player over (the user's decision of 2026-11-25, v8-arch-gyo2-direct-connect-and-kick-old), from three places:
//   - from another endpoint, while the older connection is open: the older one is closed here (its PeerDisconnected
//     comes later and removes nothing);
//   - from the same endpoint (a newer handshake: the server ends the older connection and accepts the newer one in the
//     same frame): the player the ended connection leaves is held until the joins of this frame are seen;
//   - from the user's vacant seat (disconnect-keep-seat declaration 4.2, 4.5).
// With waitForHandIn the newer connection does not control the player yet: the player is put in (or stays in) its
// vacant seat, and the connection waits for its hand-in (TakeHandIns answers it: the request decides); a connection
// with no player to take over waits for its hand-in too (SeatHandedIn seats it). Without, the newer connection takes
// the player over at once, and one with no player is seated at once with its user's list of CarriedAtEntry (used once).
// A connection that ends leaves its player in a vacant seat (its input cleared, its seat held), unless a newer
// connection of the user takes it in that frame; the seat rules' hold decides how long (ExpireVacantSeats).
K::SystemResult SeatPlayers(K::MessageReader<N::PeerConnected> connected, K::MessageReader<N::PeerDisconnected> disconnected,
                            K::Query<K::Read<Owner>, K::Read<PlayerBody>, K::Read<PlayerCombat>> players,
                            K::Query<K::Read<N::Peer>> peers, SpawnSurroundings around, K::Res<GameRules> rules,
                            K::Res<MatchSeats> seats, K::ResMut<N::NetWorldLink> link, K::ResMut<SeatedPlayers> seated,
                            K::Res<WT::Tick> tick, K::Res<O::WorldGeneration> generation, K::ResMut<CarriedAtEntry> carried,
                            PlayerSpawn spawn, ItemSpawn spawnItem, K::Query<K::Write<PlayerInput>> inputs,
                            K::CommandsFor<K::Inserts<N::PeerControls, WeaponTiming, Magazine, Stack, PartHealth>, K::Removes<N::PeerControls>> controls) {
    // No walls yet, or the players that came along are not made: the connections wait, unread. This System runs every frame,
    // so its readers' cursors exist from the first frame and hold the records (a reader that has never run holds none: a
    // mount condition would lose them).
    if (NotSeatingYet(*generation, *seated)) return {};
    SeatedPlayers& state = seated.Get();
    std::map<K::EntityId, K::EntityId>& byPeer = state.byPeer;
    // A player nobody controls: its vacant seat, held, from now (and nothing of its last input goes on).
    const auto vacate = [&](const std::uint64_t user, const K::EntityId player) {
        state.vacant[user] = VacantSeat{player, tick->value};
        LogSeat("vacated", user, tick->value);
        if (seats->seats) seats->seats->Hold(user);
        if (auto input = inputs.GetMut<PlayerInput>(player); input && !(input.Read() == PlayerInput{})) input.Get() = PlayerInput{};
    };
    // The players of the connections that ended this frame, by user, until the joins of this frame are seen.
    std::map<std::uint64_t, K::EntityId> released;
    for (const N::PeerDisconnected* gone : disconnected.Read()) {
        if (const auto found = byPeer.find(gone->peer); found != byPeer.end()) {
            released[gone->userId] = found->second;
            byPeer.erase(found);
        }
        // Cut off again before its hand-in: where the team waits, its time to come back runs anew (MoveOnTogether).
        const auto back = state.vacant.find(gone->userId);
        if (state.waitsForTeam && state.waiting.contains(gone->peer) && back != state.vacant.end()) back->second.sinceTick = tick->value;
        state.waiting.erase(gone->peer);
        state.pending.erase(gone->peer);
        // Also a connection that ended before its Peer was made (peer 0): its admission took a seat too.
        if (seats->seats) seats->seats->Release(gone->userId);
        if (seats->seats && gone->reason == N::DisconnectReason::ClosedByRemote) seats->seats->Quit(gone->userId);
    }
    std::vector<sim::UprightBody> living = LivingBodies(*rules, around.monsters, players);
    for (const N::PeerConnected* joined : connected.Read()) {
        // A connection that ended since it came (read late, after the World generated): nothing to seat.
        if (peers.Get<N::Peer>(joined->peer) == nullptr) continue;
        // The user's player, if another connection has it: one that ended this frame, or one still open.
        std::optional<K::EntityId> player;
        if (const auto held = released.find(joined->userId); held != released.end()) {
            player = held->second;
            released.erase(held);
        } else {
            std::optional<std::pair<K::EntityId, std::uint32_t>> older;
            peers.ForEach([&](const K::EntityId id, const N::Peer& peer) {
                if (id != joined->peer && peer.userId == joined->userId && byPeer.contains(id)) older = {id, peer.connectionId};
            });
            if (older) {
                player = byPeer.at(older->first);
                byPeer.erase(older->first);
                controls.Remove<N::PeerControls>(older->first);
                if (link->service != nullptr && link->service->Server() != nullptr) link->service->Server()->Close(older->second);
            }
        }
        if (state.waitForHandIn) {
            if (player) vacate(joined->userId, *player);
            state.waiting[joined->peer] = tick->value;
            continue;
        }
        if (!player) {
            if (const auto vacant = state.vacant.find(joined->userId); vacant != state.vacant.end()) {
                player = vacant->second.player;
                EndVacancy(state, *seats, joined->userId);
                LogSeat("taken over", joined->userId, tick->value);
            }
        }
        if (player) {
            byPeer[joined->peer] = *player;
            controls.Insert(joined->peer, N::PeerControls{*player});
            continue;
        }
        auto id = SpawnSeated(joined->peer, joined->userId, TakeCarried(*rules, carried.Get(), joined->userId), living, around.walls, *rules, tick->value,
                              spawn, spawnItem, controls);
        if (!id) return Base::Err(std::move(id).error());
        byPeer[joined->peer] = *id;
    }
    // Nobody took them over: the players wait in their vacant seats.
    for (const auto& [user, player] : released) vacate(user, player);
    return {};
}

// Match, Main/Update after SeatPlayers (disconnect-keep-seat declaration 4.2): each vacant seat held for the seat rules'
// hold_seconds (in the World's steps; 0: not held, its player departs in the frame its connection ended) is given up:
// its player departs (Depart) and its user has left the match. Rules without hold_seconds give up none: the seat is
// kept until the game ends (SettleRounds makes a player still away depart).
K::SystemResult ExpireVacantSeats(K::ResMut<SeatedPlayers> seated, K::Res<MatchSeats> seats, K::Res<GameRules> rules, K::Res<MatchInfo> info,
                                  K::Res<WT::Tick> tick, K::Res<WT::FixedTime> fixed, HeldQuery held, K::Despawn despawn) {
    const std::optional<double>& hold = rules->tables.seat.holdSeconds;
    if (seated.Read().vacant.empty() || !hold) return {};
    const std::uint64_t limit = *hold > 0 ? sim::TicksFor(*hold, static_cast<std::uint64_t>(fixed->accumulator.Step())) : 0;
    SeatedPlayers& state = seated.Get();
    std::vector<std::uint64_t> expired;
    for (const auto& [user, seat] : state.vacant) {
        if (const auto away = AwayTicks(seat, *info, tick->value); away && *away >= limit) expired.push_back(user);
    }
    for (const std::uint64_t user : expired) DepartVacant(state, *seats, user, RoundResult::Extracted, held, despawn);
    return {};
}

// Match, Main/Update after SeatPlayers, with waitForHandIn (save-loadout declaration 6.3): each waiting connection whose
// hand-in is there is seated with a player made from that list (planned: its refusals join CarriedAtEntry's; the list
// is used once), the user's entry noted (the request, the refusals, the player), and its receipt sent to that
// connection (intact). One whose hand-in did not come within the wait's seconds is closed (Unity's approval timeout:
// NetworkStreamConnectionComponent.cs:121; the connection is made as before, it is the seat that waits). A hand-in of a
// user whose player is there already (two connections of the user waited, and the other one was seated first) is
// answered as TakeHandIns answers it (HandInDesk::Answer).
K::SystemResult SeatHandedIn(K::Query<K::Read<Owner>, K::Read<PlayerBody>, K::Read<PlayerCombat>> players,
                             K::Query<K::Read<N::Peer>> peers, SpawnSurroundings around, K::Res<GameRules> rules, K::ResMut<N::NetWorldLink> link,
                             K::ResMut<SeatedPlayers> seated, K::Res<MatchSeats> seats, K::Res<WT::Tick> tick, K::Res<WT::FixedTime> fixed,
                             K::ResMut<CarriedAtEntry> carried, K::MessageWriter<CarriedReceived> receipts, PlayerSpawn spawn,
                             ItemSpawn spawnItem,
                             K::CommandsFor<K::Inserts<N::PeerControls, WeaponTiming, Magazine, Stack, PartHealth>, K::Removes<N::PeerControls>> controls) {
    if (seated.Read().waiting.empty()) return {};
    SeatedPlayers& state = seated.Get();
    std::vector<sim::UprightBody> living = LivingBodies(*rules, around.monsters, players);
    const std::uint64_t limit = sim::TicksFor(state.handInTimeoutSeconds, static_cast<std::uint64_t>(fixed->accumulator.Step()));
    // The users seated in this frame (their players are not in the Query yet).
    std::set<std::uint64_t> seatedNow;
    const std::vector<std::pair<K::EntityId, std::uint64_t>> waiting(state.waiting.begin(), state.waiting.end());
    for (const auto& [peer, since] : waiting) {
        const N::Peer* connection = peers.Get<N::Peer>(peer);
        if (connection == nullptr) {
            state.waiting.erase(peer);
            continue;
        }
        const auto handedIn = state.pending.find(peer);
        if (handedIn == state.pending.end()) {
            // One back to wait for the others: its round is settled, it has nothing to hand in.
            const bool waits = state.waitsForTeam && state.settled.contains(connection->userId);
            if (!waits && tick->value - since >= limit) {
                CloseConnection(*link, *connection, "no hand-in within " + std::to_string(state.handInTimeoutSeconds) + " s");
                state.waiting.erase(peer);
            }
            continue;
        }
        const PendingHandIn handIn = std::move(handedIn->second);
        state.pending.erase(handedIn);
        // Another connection of the user was seated first (in this frame or before): answered by the table.
        if (const auto entry = state.entries.find(handIn.userId);
            entry != state.entries.end() && (seatedNow.contains(handIn.userId) || players.Get<Owner>(entry->second.player) != nullptr)) {
            HandInDesk<decltype(controls)> desk{state, *seats, link.Get(), peers, controls, receipts, tick->value};
            desk.Answer(peer, *connection, handIn.userId, handIn.request, entry->second);
            continue;
        }
        const CarriedPlan plan = PlanCarried(*rules, handIn.userId, handIn.items);
        carried->refused.insert(carried->refused.end(), plan.refused.begin(), plan.refused.end());
        auto id = SpawnSeated(peer, handIn.userId, plan, living, around.walls, *rules, tick->value, spawn, spawnItem, controls);
        if (!id) return Base::Err(std::move(id).error());
        state.byPeer[peer] = *id;
        HandInEntry& entry = state.entries[handIn.userId] = HandInEntry{handIn.request, ReceiptRefusals(plan), *id};
        receipts.Send(CarriedReceived{peer, handIn.request, true, entry.refused});
        state.waiting.erase(peer);
        seatedNow.insert(handIn.userId);
    }
    return {};
}

// Match, Main/Update after SeatHandedIn, once: the players that came along from the leg before (SeatedPlayers::carriedOn;
// pvp-save-next-leg declaration 4.1), each made from what it held there, in a vacant seat of its user with the entry it
// had: from here on it is a player whose user is away, which the user's connection takes over by handing the same
// request in (HandInDesk::Answer), be it one that only loads this leg or one that was cut off as the others set off.
// The connections and hand-ins are read from the next frame on (NotSeatingYet), when these players are in the Queries.
K::SystemResult SeatCarriedOn(K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>> players, SpawnSurroundings around, K::Res<GameRules> rules,
                              K::Res<O::WorldGeneration> generation, K::Res<WT::Tick> tick,
                              K::Res<MatchSeats> seats, K::ResMut<SeatedPlayers> seated, PlayerSpawn spawn, ItemSpawn spawnItem,
                              K::CommandsFor<K::Inserts<WeaponTiming, Magazine, Stack, PartHealth>, K::Removes<>> commands) {
    if (generation->Generating() || seated.Read().carriedOn.empty()) return {};
    SeatedPlayers& state = seated.Get();
    std::vector<sim::UprightBody> living = LivingBodies(*rules, around.monsters, players);
    for (auto& [user, came] : std::exchange(state.carriedOn, {})) {
        const CarriedPlan plan = PlanCarried(*rules, user, came.items);
        GYO_ASSERT(plan.refused.empty() && "what a player held on one leg it can hold on the next: the content is the same");
        auto id = SpawnEntering(user, plan, living, around.walls, *rules, tick->value, spawn, spawnItem, commands);
        if (!id) return Base::Err(std::move(id).error());
        state.entries[user] = HandInEntry{came.request, std::move(came.refused), *id};
        state.vacant[user] = VacantSeat{*id, tick->value, true};
        if (seats->seats) seats->seats->Hold(user);
    }
    return {};
}

// Match, Main/Update before SettleRounds (safehouse-phase1 declaration S1-J6; cutscene product-deploy-shot revision 3,
// sections 8.4 and 8.5): the sync point after a departure. A player that has set off (DepartureRecord) goes once it is
// ready to go -- its Client holds kHoldReadyToGo: what comes next has loaded and its cutscene is over; the Match never
// learns how long a cutscene is -- or once it is in a vacant seat (only the connected are waited for, as the gates count
// only them). Each: every such player goes on its own. Together: they go in one step, once every one of them is ready.
// Once the leg has ended, a player there without a record (seated after the leg ended) goes at once. Going is an
// EndRound for its user, in ascending id (one in a vacant seat too: SettleRounds makes it depart). SettleRounds takes a
// player away in the step it settles it, so each step finds only those not settled yet. A player without a record has
// not set off: it failed.
// A player whose round is over (RoundOver: JudgeRounds, in this frame's steps) goes at once with its result, whatever
// the leg does.
// With a next leg (NextLeg::exists; safehouse-phase2 declaration E2-J3, Q-E2-1 A): nobody's game ends. Once the leg has
// ended and every player that set off goes, in either departure rule, the next leg is due (once): the users of the
// connected players are those it waits for, and an EndRound for each user in a vacant seat makes its player depart (its
// seat is no longer held, E2-J4). A player seated after the leg ended is not waited for: it comes along.
// Where the players wait after their rounds (SeatedPlayers::waitsForTeam) neither holds: a leg that takes the carried items ends each
// player's round, and MoveOnTogether finds the next leg due.
// Where this leg and the next one take the carried items (NextLeg::carries) nobody that set off is settled, and a player in a
// vacant seat does not depart: they come along with what they hold (MoveOnToNextLeg). Only a round that is over is settled.
// Where the rules wait, whoever is not connected when a gate's leg is over does not come in the middle of the next one
// (Seats::LeaveAllBut), but for a settlement that did not come to it.
K::SystemResult EndLeg(K::Res<LegEnd> leg, K::Res<GameRules> rules, K::Res<SeatedPlayers> seated, K::Res<MatchSeats> seats,
                       K::Query<K::Read<Owner>, K::Read<PlayerBody>> players, K::Query<K::Read<DepartureRecord>> departed,
                       K::Query<K::Read<RoundOver>> over, K::Query<K::Read<PlayerInput>> inputs, K::ResMut<NextLeg> next,
                       K::MessageWriter<EndRound> ends) {
    // Each user whose game ends in this frame, and how.
    std::map<std::uint64_t, RoundResult> users;
    players.ForEach([&](const K::EntityId id, const Owner& owner, const PlayerBody&) {
        if (const RoundOver* round = over.Get<RoundOver>(id)) users.emplace(owner.userId, round->result);
    });
    const auto endRounds = [&] {
        for (const auto& [user, result] : users) ends.Send(EndRound{user, result});
    };
    const auto goes = [&](const K::EntityId id, const Owner& owner) {
        if (seated->vacant.contains(owner.userId)) return true;
        const PlayerInput* input = inputs.Get<PlayerInput>(id);
        return input != nullptr && input->Held(kHoldReadyToGo);
    };
    const bool together = rules->tables.departure.together;
    // The players that have set off, and of them those that go.
    std::size_t setOff = 0;
    std::size_t going = 0;
    players.ForEach([&](const K::EntityId id, const Owner& owner, const PlayerBody&) {
        if (!departed.Contains(id)) return;
        ++setOff;
        if (goes(id, owner)) ++going;
    });
    const bool everyone = going == setOff;
    if (next.Read().exists && !seated->waitsForTeam) {
        if (!next.Read().due && leg->ended && everyone) {
            NextLeg& moving = next.Get();
            moving.due = true;
            std::set<std::uint64_t> connected;
            players.ForEach([&](K::EntityId, const Owner& owner, const PlayerBody&) {
                // Whoever's game ends in this frame does not come along.
                if (!seated->vacant.contains(owner.userId) && !users.contains(owner.userId)) connected.insert(owner.userId);
            });
            moving.expect.assign(connected.begin(), connected.end());
            if (!moving.carries) {
                for (const auto& [user, seat] : seated->vacant) users.emplace(user, RoundResult::Extracted);
            }
            if (rules->tables.afterExtract.Waits() && seats->seats) {
                std::set<std::uint64_t> settled;
                for (const auto& [user, out] : seated->settledBefore) settled.insert(user);
                seats->seats->LeaveAllBut(moving.expect, std::move(settled));
            }
        }
        endRounds();
        return {};
    }
    if (next.Read().carries) {
        endRounds();
        return {};
    }
    players.ForEach([&](const K::EntityId id, const Owner& owner, const PlayerBody&) {
        if (departed.Contains(id)) {
            if (together ? everyone : goes(id, owner)) users.emplace(owner.userId, RoundResult::Extracted);
        } else if (leg->ended) {
            users.emplace(owner.userId, RoundResult::Failed);
        }
    });
    endRounds();
    return {};
}

// Match, Main/Update after EndLeg and before SettleRounds, where the players wait after their rounds (waitsForTeam;
// pvp-extraction-loop declaration 2.5): says how many of the users connected are settled (MatchInfo), and finds the next
// leg due (once) when a round was settled and no connected user is still in one. One that is connected and not seated
// yet is still in one. One that is away (a vacant seat) is waited for until the rules' away_seconds since its connection
// ended are over -- long over already, it is not waited for anew -- and has failed then. The next leg waits for the users
// connected. It is the one after this leg when a round here was extracted (its player may be gone since), and those that failed
// go on with the others; when all failed, the one the expedition says (NextLeg::afterFailure). With none the match goes
// nowhere: every connection is let go instead (LeftMatch, once for each Client World: also one that comes back later for its
// settlement, once it can hear it: net's PeerReady).
// Once the leg has ended at a gate and its players come along (NextLeg::carries), one that set off and is ready to go is not
// waited for either, nor is one that is away: it comes along in its vacant seat. The match goes on with those connected
// and those that come along (Seats::LeaveAllBut). With nobody to come along (each round was over before its player was
// ready) the leg is over as any other.
K::SystemResult MoveOnTogether(K::Res<GameRules> rules, K::Res<WT::Tick> tick, K::Res<WT::FixedTime> fixed, K::Res<LegEnd> leg,
                               K::Res<SeatedPlayers> seated, K::Res<MatchSeats> seats, K::Query<K::Read<N::Peer>> peers,
                               K::Query<K::Read<Owner>, K::Read<PlayerInput>> players, K::Query<K::Read<DepartureRecord>> departed,
                               K::Query<K::Read<RoundOver>> over,
                               K::ResMut<MatchInfo> info, K::ResMut<NextLeg> next, K::MessageWriter<EndRound> ends,
                               K::MessageReader<N::PeerReady> ready, K::MessageWriter<LeftMatch> lefts) {
    if (!seated->waitsForTeam) return {};
    for (const N::PeerReady* peer : ready.Read()) next->hearing.insert(peer->peer);
    std::set<std::uint64_t> connected;
    peers.ForEach([&](K::EntityId, const N::Peer& peer) {
        if (!HasLeft(*seats, peer.userId)) connected.insert(peer.userId);
    });
    const auto settled = static_cast<std::uint32_t>(
        std::count_if(connected.begin(), connected.end(), [&](const std::uint64_t user) { return seated->settled.contains(user); }));
    if (info.Read().connected != connected.size() || info.Read().settled != settled) {
        info->connected = static_cast<std::uint32_t>(connected.size());
        info->settled = settled;
    }
    if (next.Read().due) return {};
    if (next.Read().carries && leg->ended) {
        std::set<std::uint64_t> going;
        players.ForEach([&](const K::EntityId id, const Owner& owner, const PlayerInput& input) {
            // One seated after the leg ended has no record: it comes along at once.
            const bool goes = !departed.Contains(id) || input.Held(kHoldReadyToGo);
            if (goes && !seated->vacant.contains(owner.userId) && !over.Contains(id)) going.insert(owner.userId);
        });
        if (!std::all_of(connected.begin(), connected.end(),
                         [&](const std::uint64_t user) { return going.contains(user) || seated->settled.contains(user); })) {
            return {};
        }
        if (!going.empty() || !seated->vacant.empty()) {
            next->due = true;
            next->expect.assign(connected.begin(), connected.end());
            if (seats->seats) {
                std::vector<std::uint64_t> along = next.Read().expect;
                for (const auto& [user, seat] : seated->vacant) along.push_back(user);
                std::set<std::uint64_t> out;
                // Settled in the leg before and not back yet: the team went on without waiting for it, and it still may come,
                // unless it went by itself.
                for (const auto& [user, settlement] : seated->settledBefore) {
                    out.insert(user);
                    if (!seats->seats->HasQuit(user)) along.push_back(user);
                }
                for (const auto& [user, settlements] : seated->settled) out.insert(user);
                seats->seats->LeaveAllBut(along, std::move(out));
            }
            return {};
        }
    }
    if (seated->settled.empty() || settled != connected.size()) return {};
    const std::uint64_t limit = sim::TicksFor(rules->tables.afterExtract.awaySeconds, static_cast<std::uint64_t>(fixed->accumulator.Step()));
    bool awaited = false;
    for (const auto& [user, seat] : seated->vacant) {
        if (const auto away = AwayTicks(seat, *info, tick->value); !away || *away < limit) {
            awaited = true;
        } else {
            ends.Send(EndRound{user, RoundResult::Failed});
        }
    }
    if (awaited) return {};
    const bool extracted = std::ranges::any_of(seated->settled, [](const auto& user) {
        return std::ranges::any_of(user.second, [](const auto& settlement) { return settlement.second.result == RoundResult::Extracted; });
    });
    if (!extracted) {
        if (!next.Read().afterFailure) {
            peers.ForEach([&](const K::EntityId id, const N::Peer& peer) {
                if (HasLeft(*seats, peer.userId) || !next.Read().hearing.contains(id)) return;
                next->hearing.erase(id);
                lefts.Send(LeftMatch{id});
            });
            return {};
        }
        next->to = next.Read().afterFailure;
    }
    next->due = true;
    next->expect.assign(connected.begin(), connected.end());
    return {};
}

// Match, Main/Update (world-generation-gate declaration revision 2, 3): each Peer that connects to this Match World is
// told its leg (WorldLeg, connection-scoped: it reaches the Client whichever World it runs).
K::SystemResult TellWorldLeg(K::MessageReader<N::PeerConnected> connected, K::Res<ThisLeg> leg, K::MessageWriter<WorldLeg> tell) {
    for (const N::PeerConnected* peer : connected.Read()) {
        WorldLeg told = leg->leg;
        told.peer = peer->peer;
        tell.Send(std::move(told));
    }
    return {};
}

// Client, Main/Update: follows the Match from one World to the next (world-generation-gate declaration revision 2, 3;
// net's NetJoin::Manual). The legs the connection was told (WorldLeg) are kept by Match World generation, across Client
// Worlds. A World that mirrors a Match World moves on once it was told that World was replaced and knows the leg of the
// replacing one (in either order). A World that mirrors none joins the newest Match World it knows when that one plays
// its own leg; else it moves on to that one's leg (the Client's program builds the game again on it).
K::SystemResult FollowWorldLeg(K::MessageReader<N::FromServerWorld<WorldLeg>> legs, K::MessageReader<N::ServerWorldReplaced> replaced,
                               K::Res<N::NetReplicaState> replica, K::Res<ThisLeg> own, K::ResMut<KnownLegs> known,
                               K::ResMut<LegFollow> follow, K::MessageWriter<N::JoinServerWorld> join) {
    const auto told = legs.Read();
    if (!told.empty()) {
        for (const N::FromServerWorld<WorldLeg>* leg : told) known->byGeneration[leg->generation] = leg->message;
        while (known.Read().byGeneration.size() > kKnownLegs) known->byGeneration.erase(known->byGeneration.begin());
    }
    for (const N::ServerWorldReplaced* notice : replaced.Read()) {
        if (notice->generation > follow.Read().replaced) follow->replaced = notice->generation;
    }
    if (follow.Read().moveTo) return {};
    const auto& byGeneration = known.Read().byGeneration;
    if (const std::optional<std::uint32_t> mirrored = replica->generation) {
        const std::uint32_t to = follow.Read().replaced;
        if (to <= *mirrored) return {};
        if (const auto found = byGeneration.find(to); found != byGeneration.end()) follow->moveTo = found->second;
        return {};
    }
    if (byGeneration.empty()) return {};
    const auto& [generation, leg] = *byGeneration.rbegin();
    if (!leg.SameLeg(own->leg)) {
        follow->moveTo = leg;
        return {};
    }
    if (follow.Read().joined == generation) return {};
    follow->joined = generation;
    join.Send(N::JoinServerWorld{generation});
    return {};
}

// Match, Main/Update after LeaveOnRequest, TakeHandIns, SeatHandedIn and SettleRounds: each player whose user left the
// match by itself or whose round failed (SeatedPlayers::leavingAsDead, in the order noted) dies as a death does (inventory-i4-death
// declaration 4.8; the user's decision, revision 6): where the death rules leave the items on a corpse (items.on_death),
// what it holds goes to a corpse under its feet at this tick (LeaveOnCorpse, as LeaveCorpses does; the weapon's reload
// dropped, as a death drops it) and the player alone is removed; else (the rules keep the items on the player, who is
// not respawned, or it holds nothing) the player and its items are removed (Depart). In Main, where the decision is
// made: the player is not kept for a fixed step (none may run in a frame), and its commands apply with the decision's,
// at the stage's end. A player seated in this very frame (SeatHandedIn answered another connection of its user after
// seating it) is not in the Queries yet: it waits in the list for the next frame, when it and its items are.
K::SystemResult LeaveAsDead(K::ResMut<SeatedPlayers> seated, K::Query<K::Read<Owner>, K::Read<PlayerBody>, K::Read<CharacterKindId>> players, HeldQuery held,
                            ItemQuery items, K::Query<K::Write<WeaponTiming>> timings, Walls walls, K::Res<GameRules> rules,
                            K::Res<WT::Tick> tick, CorpseSpawn spawn, K::Despawn despawn, CorpseCommands commands) {
    if (seated.Read().leavingAsDead.empty()) return {};
    std::vector<K::EntityId> later;
    for (const K::EntityId player : std::exchange(seated->leavingAsDead, {})) {
        const Owner* owner = players.Get<Owner>(player);
        const PlayerBody* body = players.Get<PlayerBody>(player);
        if (owner == nullptr || body == nullptr) {
            later.push_back(player);
            continue;
        }
        if (rules->tables.death.onDeath == sim::ItemsOnDeath::Corpse) {
            if (const HeldItems* list = held.Get<HeldItems>(player)) {
                for (const K::EntityId item : *list) StopReload(timings, item);
            }
            auto left = LeaveOnCorpse(player, *players.Get<CharacterKindId>(player), *body, owner->userId, tick->value, walls, *rules, held, items, spawn, commands);
            if (!left) return Base::Err(std::move(left).error());
            if (*left) {
                despawn.Entity(player);
                continue;
            }
        }
        Depart(player, held, despawn);
    }
    seated->leavingAsDead = std::move(later);
    return {};
}

// The match's time as a round ends, one parameter of SettleRounds (a System takes 16 at most).
struct MatchTime final {
    using ParamFields = K::TypeList<K::Res<MatchInfo>, K::Res<WT::Tick>, K::Res<WT::FixedTime>>;
    K::Res<MatchInfo> info;
    K::Res<WT::Tick> tick;
    K::Res<WT::FixedTime> fixed;
};

// Match, Main/Update after SeatPlayers: each EndRound (save-loadout declaration 6.5): the user's player's items
// (CarriedOf, in the slots' order; none when its round failed) go to its connection as CarriedOut, with the entry's request and refusals, and are
// kept for that request (a later hand-in of it gets them again); then the player and its items are gone in this System
// (no step sees the items once their values are sent), its connection controls nothing (its end removes nothing) and
// the request is settled (a hand-in of it seats nothing again). A user whose player is in a vacant seat (away when its
// game ends: disconnect-keep-seat declaration 4.4, P5) departs instead, and nothing is sent -- but one that extracted
// itself (RoundOver) in the frame its connection ended is settled as if connected, its CarriedOut kept for the hand-in its
// user comes back with: what it took out is not lost to when the line dropped. A player whose round failed
// leaves as dead (LeaveAsDead, later in this frame): what it holds stays as the death rules say. A user without a player
// here: nothing.
K::SystemResult SettleRounds(K::MessageReader<EndRound> ends, K::Query<K::Read<Owner>, K::Read<PlayerCombat>, K::Read<RoundTally>> players,
                             HeldQuery held, ItemQuery items,
                             K::Query<K::Read<Magazine>> magazines, K::Query<K::Read<Stack>> stacks, K::Res<GameRules> rules,
                             K::Query<K::Read<RoundOver>> over, MatchTime time, K::Res<N::NetWorldLink> link,
                             K::ResMut<SeatedPlayers> seated, K::Res<MatchSeats> seats, K::MessageWriter<CarriedOut> settlements,
                             K::Despawn despawn,
                             K::CommandsFor<K::Inserts<>, K::Removes<N::PeerControls>> controls) {
    const ItemStates states{magazines, stacks};
    for (const EndRound* end : ends.Read()) {
        SeatedPlayers& state = seated.Get();
        std::optional<std::pair<K::EntityId, K::EntityId>> found;  // its connection, its player
        for (const auto& [peer, player] : state.byPeer) {
            const Owner* owner = players.Get<Owner>(player);
            if (owner != nullptr && owner->userId == end->userId) found = {peer, player};
        }
        const bool failed = end->result == RoundResult::Failed;
        if (const auto away = state.vacant.find(end->userId);
            !found && !failed && away != state.vacant.end() && over.Contains(away->second.player)) {
            found = {0, away->second.player};
            EndVacancy(state, *seats, end->userId);
        }
        if (!found) {
            DepartVacant(state, *seats, end->userId, end->result, held, despawn);
            continue;
        }
        const auto [peer, player] = *found;
        CarriedOut out{.peer = peer, .result = end->result, .world = link->generation, .counted = CountsInRecord(rules->tables)};
        std::vector<CarriedItem> carried = CarriedOf(*rules, held, items, states, player);
        if (!failed) out.items = carried;
        out.report = ReportRound(end->result, over.Get<RoundOver>(player), *players.Get<PlayerCombat>(player), *players.Get<RoundTally>(player),
                                 std::move(carried), *time.info, time.tick->value, static_cast<std::uint64_t>(time.fixed->accumulator.Step()));
        const auto entry = state.entries.find(end->userId);
        if (entry != state.entries.end()) {
            out.request = entry->second.request;
            out.refused = entry->second.refused;
            state.settled[end->userId][out.request] = out;
            state.entries.erase(entry);
        }
        if (peer != 0) settlements.Send(std::move(out));
        if (failed) {
            LeaveAsDeadLater(state, player);
        } else {
            Depart(player, held, despawn);
        }
        if (peer == 0) continue;
        state.byPeer.erase(peer);
        controls.Remove<N::PeerControls>(peer);
    }
    return {};
}

// The Match: each player its name (display-name declaration 5.1), the one the room's roster gives its user (none:
// empty; longer than the wire carries: cut), once: a player SeatPlayers made that has no PlayerName yet. Its own System, apart from SeatPlayers, which
// writes decision data: the names stay out of what both ends compare (the consistency fingerprint). Main/Update,
// after SeatPlayers.
K::SystemResult NamePlayers(K::Query<K::Read<Owner>, K::Without<PlayerName>> players, K::Res<PlayerNames> names,
                            K::CommandsFor<K::Inserts<PlayerName>, K::Removes<>> commands) {
    players.ForEach([&](const K::EntityId id, const Owner& owner) {
        const auto found = names->byUser.find(owner.userId);
        const std::string_view name = found != names->byUser.end() ? std::string_view(found->second) : std::string_view();
        commands.Insert(id, PlayerName{std::string(data::Utf8Prefix(name, PlayerName::kMaxBytes))});
    });
    return {};
}

// The authority (the Match, a Local World): the match starts when every expected user's player says it is ready
// (PlayerInput::ready: the Client has loaded and drawn the game), or once the deadline after the first player came has
// passed (one who does not come does not hold the others). One that came along from the leg before has come once its
// user's connection took it over -- or once nobody is connected at all: the match then starts without them, so that its
// time limit runs out. FixedUpdate/Update, before MovePlayers.
K::SystemResult StartMatch(K::Query<K::Read<Owner>, K::Read<PlayerInput>> players, K::Res<SeatedPlayers> seated, K::Res<MatchSeats> seats,
                           K::ResMut<MatchStart> start,
                           K::ResMut<MatchInfo> info, K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time) {
    if (info.Read().phase == MatchPhase::Playing) return {};
    const MatchStart& waiting = start.Read();
    // The expected users whose player says ready (each once: a user's players are counted by the user).
    std::vector<std::uint64_t> ready;
    bool anyone = false;
    const bool nobodyConnected = seats->seats && !seats->seats->AnyConnected();
    players.ForEach([&](K::EntityId, const Owner& owner, const PlayerInput& input) {
        const auto vacant = seated->vacant.find(owner.userId);
        if (vacant == seated->vacant.end() || !vacant->second.broughtOn || nobodyConnected) anyone = true;
        if (input.Held(kHoldReady) && std::find(waiting.expect.begin(), waiting.expect.end(), owner.userId) != waiting.expect.end() &&
            std::find(ready.begin(), ready.end(), owner.userId) == ready.end()) {
            ready.push_back(owner.userId);
        }
    });
    if (anyone && !waiting.firstTick) start->firstTick = tick->value;
    const std::uint64_t step = StepNanos(*time);
    const bool late = waiting.firstTick && waiting.deadlineSeconds > 0 && step > 0 &&
                      tick->value - *waiting.firstTick >= sim::TicksFor(static_cast<float>(waiting.deadlineSeconds), step);
    if (ready.size() >= waiting.expect.size() || late) {
        info->phase = MatchPhase::Playing;
        info->startTick = tick->value - waiting.over;
    }
    return {};
}

// The Match: before the start a connection sees only the player it controls and what both ends placed (the scene's
// objects: furnishing is not hidden) (it is the only rule of relevance so far, which another rule -- distance, teams --
// would have to join) (net's PeerVisibility: the others' places are not sent, so no Client can show them); from the
// start it sees everything. An item follows its holder (ItemIn's registration), so a hidden player's items are hidden
// with it. What is inside a container a player carries (an item whose holder is an item) is seen only by that player's
// connection: hidden from every other (inventory-i4-move declaration 4.6; net N1 hides an item, and what follows it, under
// a holder that is seen). An item whose outermost holder is no player -- a container on the ground, a corpse, whatever
// holds items next -- is seen only by the connections whose player it has been revealed to under that holder (Revealed;
// inventory-i4-search declaration 4.6), with its stack's count; the holder itself is seen. It is asked this way round
// (is the holder a player, not which kind it is) so that a new kind of holder, forgotten here, shows too little and never
// what nobody has found (loot-tables declaration 2.5). A connection sees the private data (Magazine, Stack) of every item
// of its player's tree, before the start and after, its player's search (Searching; not Revealed: inventory-i4-ui Q4) and its
// effects (BodyEffects).
// Main/Update, after SeatPlayers.
K::SystemResult ShowPlayers(K::Query<K::Read<N::PeerControls>> controlling, K::Query<K::Read<N::PeerVisibility>> visibility,
                            K::Query<K::Read<N::Peer>> peers, K::Query<K::Read<N::Placed>> placed, HeldQuery held, ItemQuery items,
                            K::Query<K::Read<OnGround>> ground, K::Query<K::Read<Revealed>> revealed, K::Res<MatchInfo> info,
                            K::CommandsFor<K::Inserts<N::PeerVisibility>, K::Removes<N::PeerVisibility>> commands) {
    const bool playing = info->phase == MatchPhase::Playing;
    // Every player has a Revealed and nothing else has one.
    const auto isPlayer = [&](const K::EntityId holder) { return revealed.Contains(holder); };
    // Each item inside a container, and each that no player holds, with its tree's outermost holder, by id.
    std::vector<std::pair<K::EntityId, K::EntityId>> contained;
    for (const K::EntityId id : items.Entities()) {
        const K::EntityId holder = items.Get<ItemIn>(id)->holder;
        const K::EntityId root = ItemTree::RootOf(items, holder);
        // items has the held ones: a holder among them is a container in someone's tree.
        if (items.Contains(holder) || !isPlayer(root)) contained.emplace_back(id, root);
    }
    std::sort(contained.begin(), contained.end());
    peers.ForEach([&](const K::EntityId peer, const N::Peer&) {
        const N::PeerVisibility* now = visibility.Get<N::PeerVisibility>(peer);
        N::PeerVisibility own;
        own.everything = playing;
        const N::PeerControls* controls = controlling.Get<N::PeerControls>(peer);
        if (!playing) {
            if (controls != nullptr) own.Show(controls->entity);
            for (const K::EntityId furnishing : placed.Entities()) own.Show(furnishing);
            // What lies on the ground is not hidden either (inventory-i2 declaration 4.7).
            for (const K::EntityId lying : ground.Entities()) own.Show(lying);
        }
        // A stack on the ground is no one's: every connection sees how many it holds (a weapon's magazine on the ground
        // stays unseen until it is picked up).
        for (const K::EntityId lying : ground.Entities()) own.ShowPrivate<Stack>(lying);
        const K::EntityId player = controls != nullptr ? controls->entity : 0;
        const Revealed* found = player != 0 ? revealed.Get<Revealed>(player) : nullptr;
        for (const auto& [item, root] : contained) {
            // A player's tree: its own connection's. Any other: the connections it was revealed to.
            if (isPlayer(root)) {
                if (root != player) own.Hide(item);
            } else if (found != nullptr && found->Has(root, item)) {
                own.ShowPrivate<Stack>(item);
            } else {
                own.Hide(item);
            }
        }
        if (player != 0) {
            own.ShowPrivate<Searching>(player);
            own.ShowPrivate<BodyEffects>(player);
            std::vector<K::EntityId> mine;
            for (std::vector<K::EntityId> level{player}; !level.empty();) {
                std::vector<K::EntityId> inner;
                for (const K::EntityId at : level) {
                    if (const HeldItems* list = held.Get<HeldItems>(at)) inner.insert(inner.end(), list->begin(), list->end());
                }
                mine.insert(mine.end(), inner.begin(), inner.end());
                level = std::move(inner);
            }
            std::sort(mine.begin(), mine.end());
            for (const K::EntityId item : mine) {
                own.ShowPrivate<Magazine>(item);
                own.ShowPrivate<Stack>(item);
            }
        }
        if (now == nullptr || now->everything != own.everything || now->entities != own.entities || now->hidden != own.hidden ||
            now->privateComponents != own.privateComponents) {
            commands.Insert(peer, std::move(own));
        }
    });
    return {};
}

// Whether a standing body has room where a Local World was asked to begin: inside the arena's bounds (outside them are
// the portals' rooms, which are no place of the map), not under its floor, above its kill height and free of the walls.
// In the air is room: it falls.
Base::Result<bool, P::Physics3dError> RoomToStart(const Walls& walls, const GameRules& rules, const Math::Vec3& feet) {
    const sim::BodySize& size = rules.characters.Player().bodySize;
    if (!sim::SpawnInBounds(rules.arena, {feet}, size.radius)) return false;
    if ((rules.arena.floor && feet.y < *rules.arena.floor - kTouch) || !(feet.y > rules.arena.killHeight)) return false;
    return Fits(walls, feet, {size.height, size.radius});
}

// Local (a game without a Match): the local user's player, once, where LocalSpawn::start asks if it has room there, else
// at the spawn LocalSpawn chose (a random one: single player's randomness is not decision data two ends must agree on).
// It holds a PlayerInput the World writes itself.
K::SystemResult SpawnLocalPlayer(K::Query<K::Read<Owner>> players, K::Res<LocalUser> user, K::Res<LocalSpawn> chosen,
                                 K::Res<GameRules> rules, K::Res<WT::Tick> tick, Walls walls, K::ResMut<LocalStart> start, K::ResMut<CarriedAtEntry> carried,
                                 PlayerSpawn spawn, ItemSpawn spawnItem,
                                 K::CommandsFor<K::Inserts<WeaponTiming, Magazine, Stack, PartHealth>, K::Removes<>> commands) {
    bool there = false;
    players.ForEach([&](K::EntityId, const Owner& owner) { there = there || owner.userId == user->userId; });
    if (there) return {};
    bool asked = false;
    if (chosen->start) {
        const auto room = RoomToStart(walls, *rules, chosen->start->position);
        if (!room) return PhysicsFailed(room.error());
        asked = *room;
    }
    const sim::SpawnPoint& point = asked ? *chosen->start : rules->arena.spawns[chosen->index % rules->arena.spawns.size()];
    // As it enters it has no items: its final values are the character's base values.
    PlayerCombat combat = FreshCombat(rules->characters.Player().stats, 1);
    combat.lifeTick = tick->value;
    const std::optional<CarriedPlan> plan = TakeCarried(*rules, carried.Get(), user->userId);
    auto id = SpawnPlayer(spawn, *rules, {.body = BodyAt(point), .combat = combat, .user = user->userId,
                                  .active = plan ? plan->active : ActiveItem::Holding(0)});
    if (!id) return Base::Err(std::move(id).error());
    start.Get() = LocalStart{point.position, chosen->start && !asked};
    InsertPartHealth(*rules, *id, PlayerKind(*rules), commands);
    return SpawnCarried(plan, *id, spawnItem, commands);
}

// Local: the deaths of its player (CountDeath; Frame/Last, after the steps of the frame).
K::SystemResult CountLocalDeaths(K::Query<K::Read<Owner>, K::Read<PlayerCombat>> players, K::Res<LocalUser> user,
                                 K::ResMut<LocalDeaths> deaths) {
    players.ForEach([&](K::EntityId, const Owner& owner, const PlayerCombat& combat) {
        if (owner.userId != user->userId) return;
        std::uint64_t seen = deaths.Read().respawnSeen;
        if (CountDeath(combat, seen)) {
            deaths->respawnSeen = seen;
            ++deaths->count;
        }
    });
    return {};
}

// Client: the player it owns gets the Peer's PeerControls and a PlayerInput (the net Module writes the input into it).
K::SystemResult ControlOwnPlayer(K::Query<K::Read<N::Peer>, K::Without<N::PeerControls>> peers,
                                 K::Query<K::Read<Owner>, K::Without<PlayerInput>> players, K::Res<LocalUser> user,
                                 K::CommandsFor<K::Inserts<N::PeerControls, PlayerInput>, K::Removes<>> commands) {
    for (const K::EntityId peer : peers.Entities()) {
        players.ForEach([&](const K::EntityId id, const Owner& owner) {
            if (owner.userId != user->userId) return;
            commands.Insert(peer, N::PeerControls{id});
            commands.Insert(id, PlayerInput{});
        });
    }
    return {};
}

// Client: whether it plays the Match's leg with the same content (MatchInfo), once the Match has said its walls (their
// digest is not 0). The leg itself (arena, team rule, stage) is the same: a Client World joins only a Match World of its
// own leg (FollowWorldLeg; world-generation-gate declaration revision 2, 3), so the reason names this World's (ThisLeg).
// Other rules, another character or the same arena with other data, furnishing or walls is a content mismatch
// (ContentMismatch): the program leaves (big-map declaration 15.3; map-is-map declaration 2.3). The rules and the
// character are known at once (this World need not read its own map first); the arena's walls are compared once this
// World has built its own.
K::SystemResult FollowMatchContent(K::Res<MatchInfo> info, K::Res<GameRules> rules, K::Res<ActiveRules> active, K::Res<ThisLeg> thisLeg,
                                   K::Res<MapLoad> load, K::ResMut<ContentMismatch> mismatch) {
    const MatchInfo& match = *info;
    if (match.wallsDigest == 0 || mismatch.Read().kind != MismatchKind::None || mismatch.Read().same) return {};
    const GameRules& own = *rules;
    const WorldLeg& leg = thisLeg->leg;
    MismatchKind kind = MismatchKind::None;
    std::string reason;
    if (match.rulesDigest != active->rulesDigest) {
        kind = MismatchKind::Rules;
        reason = "team rule '" + leg.teamRulesId + "' on stage '" + leg.stageId + "' differs from the Match's (rules digest)";
    } else if (match.characterDigest != own.characterDigest) {
        kind = MismatchKind::Character;
        // The Match says only its digest: of what each carries, this end knows its own.
        reason = "the character differs from the Match's (character digest: skeleton, clips, hit shapes); this end has " +
                 character::Describe(own.privateAssets);
    } else if (match.arenaDigest != own.arenaDigest) {
        kind = MismatchKind::ArenaData;
        reason = "arena '" + leg.arenaId + "' differs from the Match's (arena digest: map, bounds, floor, kill height, spawns)";
    } else if (match.sceneDigest != own.sceneDigest) {
        kind = MismatchKind::Scene;
        reason = "arena '" + leg.arenaId + "' is furnished otherwise than the Match's (scene digest)";
    } else if (load->stage == MapStage::Done && match.wallsDigest != own.wallsDigest) {
        kind = MismatchKind::Walls;
        reason = "arena '" + leg.arenaId + "' differs from the Match's (walls digest)";
    }
    if (kind == MismatchKind::None) {
        if (load->stage == MapStage::Done) mismatch->same = true;
        return {};
    }
    ContentMismatch& found = mismatch.Get();
    found.kind = kind;
    found.matchArena = leg.arenaId;
    found.matchTeamRules = leg.teamRulesId;
    found.reason = std::move(reason);
    return {};
}

// A baked surface as it was read, copied for the worker that builds it.
struct SurfaceDocuments final {
    // Its asset id.
    std::string id;
    Nav::NavMeshDocument index;
    std::vector<Nav::NavTileDocument> tiles;
};

// What a World makes of its map, on a worker: the walls the map's boxes build (BoxSet::Build: S0 measured seconds for a
// million boxes) and the surfaces its monsters walk on.
struct ArenaBuilt final {
    P::BoxSet walls;
    std::vector<Nav::NavMesh> surfaces;
    // Why it cannot be made (empty: it is).
    std::string failure;
};

ArenaBuilt BuildArena(const data::ArenaMap& map, const std::vector<SurfaceDocuments>& surfaces) {
    ArenaBuilt built;
    auto walls = P::BoxSet::Build(data::MapColliders(map));
    if (!walls) {
        built.failure = "the walls do not build: " + Base::Describe(walls.error());
        return built;
    }
    built.walls = std::move(walls).value();
    for (const SurfaceDocuments& surface : surfaces) {
        std::vector<const Nav::NavTileDocument*> tiles;
        for (const Nav::NavTileDocument& tile : surface.tiles) tiles.push_back(&tile);
        auto mesh = Nav::NavMesh::Build(surface.index, tiles);
        if (!mesh) {
            built.failure = surface.id + " does not build: " + Base::Describe(mesh.error());
            return built;
        }
        built.surfaces.push_back(std::move(mesh).value());
    }
    return built;
}

// A World's map while it is read: LoadArena's state. Nothing of it is decision data (the World generates until it is
// done; only the walls it ends with count, and they are in GameRules::wallsDigest).
struct ArenaLoading final {
    static constexpr bool kInSummary = false;
    // The map's asset id (ArenaContent::map).
    std::string map{};
    // The authority (the Match, a Local World): MatchInfo says its walls.
    bool announce = false;
    AS::AssetExecutor* jobs = nullptr;
    AS::Handle<VM::VoxelMapAsset> handle{};
    // The surfaces' asset ids (sim::ArenaNav::surfaces; the authority's alone) and what they are read by, in that order.
    std::vector<std::string> surfaces{};
    std::vector<AS::Handle<Nav::NavMeshAsset>> surfaceHandles{};
    WorkerTask<ArenaBuilt> building{};
};

// The arena's surfaces, copied once every one is read (complete), or why one will not do.
struct SurfacesRead final {
    bool complete = false;
    std::vector<SurfaceDocuments> surfaces;
    std::string failure;
};
SurfacesRead ReadSurfaces(const WA::AssetView& view, const ArenaLoading& arena, const std::string& mapSha256) {
    SurfacesRead read;
    std::vector<SurfaceReading> readings;
    for (std::size_t i = 0; i < arena.surfaces.size(); ++i) {
        SurfaceReading reading = ReadSurface(view, arena.surfaceHandles[i]);
        // Another map's walls: a way on it goes through some of these.
        if (reading.complete && reading.index->mapSha256 != mapSha256) reading.failure = "baked from another map than " + arena.map;
        if (!reading.failure.empty()) {
            read.failure = arena.surfaces[i] + ": " + reading.failure;
            return read;
        }
        readings.push_back(std::move(reading));
    }
    read.complete = std::ranges::all_of(readings, &SurfaceReading::complete);
    if (!read.complete) return read;
    for (std::size_t i = 0; i < readings.size(); ++i) {
        SurfaceDocuments& surface = read.surfaces.emplace_back(SurfaceDocuments{arena.surfaces[i], *readings[i].index, {}});
        for (const Nav::NavTileDocument* tile : readings[i].tiles) surface.tiles.push_back(*tile);
    }
    return read;
}

// Why a spawn of the arena is inside its walls, or nothing (whether bodies overlap is decided when they spawn).
std::optional<std::string> SpawnInWall(const sim::ArenaContent& arena, const sim::BodySize& size, const P::BoxSet& walls) {
    const WalkShape body{size.height, size.radius};
    for (std::size_t index = 0; index < arena.spawns.size(); ++index) {
        const sim::SpawnPoint& spawn = arena.spawns[index];
        const auto found = P::FindBoxContacts(ShapeOf(body), PoseAt(spawn.position, body), walls, P::Pose{}, 0.0F);
        bool inside = !found;
        if (found) {
            for (const P::BoxContact& contact : *found) inside = inside || contact.contact.distance < -kTouch;
        }
        if (inside) return "spawn " + std::to_string(index) + " of arena '" + arena.id + "' is inside a wall";
    }
    return std::nullopt;
}

// Every end, Main/Update while the World generates (world/ArenaLoad.hpp): the arena's map from the asset store, then
// its walls, built from its boxes on the worker, into kArenaEntity's Collider; with them the authority's surfaces, into
// WalkableGround. The World generates until they are in; a map or a surface that fails keeps it generating, and MapLoad
// says why. Only the boxes and the surfaces reach the worker and the handles go once they are copied: the World never
// keeps the map's faces.
K::SystemResult LoadArena(K::Res<WA::AssetRequests> requests, K::Res<WA::AssetView> view, K::ResMut<ArenaLoading> loading,
                          K::ResMut<MapLoad> load, K::ResMut<GameRules> rules, K::ResMut<MatchInfo> info,
                          K::ResMut<O::WorldGeneration> generation, K::ResMut<WalkableGround> ground,
                          K::CommandsFor<K::Inserts<P::Collider>, K::Removes<>> walls) {
    const MapStage stage = load.Read().stage;
    if (stage == MapStage::Done) return {};
    // Every frame but the one the map is done in holds the generation.
    const auto hold = [&generation] {
        generation->Hold();
        return K::SystemResult{};
    };
    if (stage == MapStage::Failed) return hold();
    ArenaLoading& arena = loading.Get();
    const auto fail = [&](std::string why) {
        arena.handle = {};
        arena.surfaceHandles.clear();
        MapLoad& now = load.Get();
        now.stage = MapStage::Failed;
        now.failure = std::move(why);
    };
    if (stage == MapStage::Reading) {
        if (arena.handle.Id().Empty()) {
            arena.handle = requests->Load<VM::VoxelMapAsset>(AS::AssetId(arena.map));
            for (const std::string& id : arena.surfaces) arena.surfaceHandles.push_back(requests->Load<Nav::NavMeshAsset>(AS::AssetId(id)));
        }
        const MapReading reading = ReadMap(*view, arena.handle);
        if (!reading.failure.empty()) {
            fail(arena.map + ": " + reading.failure);
            return hold();
        }
        if (load.Read().done != reading.done || load.Read().total != reading.total) {
            load->done = reading.done;
            load->total = reading.total;
        }
        if (!reading.complete) return hold();
        SurfacesRead surfaces = ReadSurfaces(*view, arena, reading.index->textSha256);
        if (!surfaces.failure.empty()) {
            fail(std::move(surfaces.failure));
            return hold();
        }
        if (!surfaces.complete) return hold();
        data::ArenaMap boxes = data::CopyMapPart(*reading.index, reading.regions, data::MapPart::Walls);
        arena.handle = {};
        arena.surfaceHandles.clear();
        arena.building = WorkerTask<ArenaBuilt>::Start(
            arena.jobs, [boxes = std::move(boxes), documents = std::move(surfaces.surfaces)] { return BuildArena(boxes, documents); });
        load->stage = MapStage::Building;
        return hold();
    }
    std::optional<ArenaBuilt> built = arena.building.Take();
    if (!built) return hold();
    if (!built->failure.empty()) {
        fail(arena.map + ": " + built->failure);
        return hold();
    }
    P::BoxSet boxes = std::move(built->walls);
    if (auto inside = SpawnInWall(rules.Read().arena, rules.Read().characters.Player().bodySize, boxes)) {
        fail(std::move(*inside));
        return hold();
    }
    const std::uint64_t digest = boxes.Digest();
    rules->wallsDigest = digest;
    if (arena.announce) info->wallsDigest = digest;
    walls.Insert(kArenaEntity, P::Collider{P::Shape{std::move(boxes)}});
    ground->surfaces = std::move(built->surfaces);
    load->stage = MapStage::Done;
    return {};
}


// The weapon table (weapons/weapons.json) and every file it lists. False: the reading stopped at the first problem, for
// what follows names weapons.
bool ReadWeapons(ContentReading& reading, GameContent& content) {
    const auto files = reading.List(sim::WeaponFiles(), sim::ParseWeaponList);
    if (reading.Wrong()) return reading.Stop();
    for (const ContentReading::File& file : *files) {
        data::Refusal refusal;
        auto weapon = sim::ParseWeapon(*file.text, refusal);
        if (!weapon) {
            reading.Refuse(file.path, std::move(refusal));
            return reading.Stop();
        }
        weapon->path = file.name;
        content.weapons.push_back(std::move(*weapon));
    }
    for (const ContentReading::File& file : *files) reading.Read(file.path);
    return true;
}

// An effect a member of a file names, resolved to its index in the effect table. What is wrong if it is not there.
std::optional<data::Refusal> FindEffect(const std::vector<sim::EffectDefinition>& effects, sim::NamedEffect& named, std::string member) {
    const auto found = std::ranges::find(effects, named.id, &sim::EffectDefinition::id);
    if (found == effects.end()) {
        return data::Refusal{.member = std::move(member),
                             .message = data::Words{"効果の一覧にありません", "Not in the list of effects"},
                             .detail = "its effect '" + named.id + "' is not in effects/effects.json"};
    }
    named.effect = static_cast<std::uint16_t>(found - effects.begin());
    return std::nullopt;
}
// ... each of those a member gives. What is wrong with the first that is not there, if any.
std::optional<data::Refusal> FindGiven(const std::vector<sim::EffectDefinition>& effects, std::vector<sim::GivenEffect>& gives, const std::string& member) {
    for (std::size_t index = 0; index < gives.size(); ++index) {
        if (auto wrong = FindEffect(effects, gives[index].effect, member + "[" + std::to_string(index) + "].effect")) return wrong;
    }
    return std::nullopt;
}
// ... each an item gives or cures.
std::optional<data::Refusal> FindEffects(const std::vector<sim::EffectDefinition>& effects, sim::ItemTake& take) {
    if (auto wrong = FindGiven(effects, take.gives, "use.take.gives")) return wrong;
    for (std::size_t index = 0; index < take.cures.size(); ++index) {
        if (auto wrong = FindEffect(effects, take.cures[index], "use.take.cures[" + std::to_string(index) + "]")) return wrong;
    }
    return std::nullopt;
}

// ... each a character's attack gives: the characters are read before the effects. False: the reading stopped.
bool FindAttackEffects(ContentReading& reading, GameContent& content) {
    for (character::CharacterDefinition& kind : content.characters.kinds) {
        for (std::size_t index = 0; index < kind.attacks.size(); ++index) {
            if (auto wrong = FindGiven(content.effects, kind.attacks[index].gives, "attacks[" + std::to_string(index) + "].gives")) {
                reading.Refuse("characters/" + kind.name + "/character.json", std::move(*wrong));
                return reading.Stop();
            }
        }
    }
    return true;
}

// What is wrong with an item among those read before it, which it joins; its weapon and effects resolved to their
// indexes in their tables.
std::optional<data::Refusal> JoinItems(sim::ItemDefinition item, GameContent& content, sim::LineTexts& lines) {
    if (std::ranges::find(content.items, item.id, &sim::ItemDefinition::id) != content.items.end()) {
        return data::Refusal{.member = "id",
                             .message = data::Words{"同じIDのアイテムがあります", "Another item has this id"},
                             .detail = "another item has the id '" + item.id + "'"};
    }
    if (item.weaponPath) {
        const auto found = std::ranges::find(content.weapons, *item.weaponPath, &sim::WeaponDefinition::path);
        if (found == content.weapons.end()) {
            return data::Refusal{.member = "weapon",
                                 .message = data::Words{"武器の一覧にありません", "Not in the list of weapons"},
                                 .detail = "its weapon '" + *item.weaponPath + "' is not in weapons/weapons.json"};
        }
        item.weapon = static_cast<std::uint32_t>(found - content.weapons.begin());
    }
    if (item.take) {
        if (auto unknown = FindEffects(content.effects, *item.take)) return unknown;
    }
    auto wrong = lines.Add(item);
    content.items.push_back(std::move(item));
    return wrong;
}

// The item table (items/items.json) and every file it lists, its slots checked against the character's and the
// containers'. False: as ReadWeapons.
bool ReadItems(ContentReading& reading, const character::CharacterDefinition& character, GameContent& content, sim::LineTexts& lines) {
    const auto files = reading.List(sim::ItemFiles(), sim::ParseItemList);
    if (reading.Wrong()) return reading.Stop();
    const auto stop = [&](const ContentReading::File& file, data::Refusal refusal) {
        reading.Refuse(file.path, std::move(refusal));
        return reading.Stop();
    };
    for (const ContentReading::File& file : *files) {
        data::Refusal refusal;
        auto item = sim::ParseItem(*file.text, refusal);
        if (!item) return stop(file, std::move(refusal));
        if (auto wrong = JoinItems(std::move(*item), content, lines)) return stop(file, std::move(*wrong));
    }
    // Each kind an item names has a slot to go in: the character's, or one inside any item (inventory-i4-data
    // declaration 4.1). After the whole table: a container may come after the items that go in it.
    std::set<std::string> kinds;
    for (const sim::EquipmentSlot& slot : character.equipmentSlots) kinds.insert(slot.kind);
    for (const sim::ItemDefinition& item : content.items) {
        for (const sim::EquipmentSlot& slot : item.container) kinds.insert(slot.kind);
    }
    for (std::size_t index = 0; index < content.items.size(); ++index) {
        const std::vector<std::string>& slots = content.items[index].slots;
        const auto none = std::ranges::find_if(slots, [&](const std::string& kind) { return !kinds.contains(kind); });
        if (none == slots.end()) continue;
        return stop((*files)[index], {.member = "slots[" + std::to_string(none - slots.begin()) + "]",
                                      .message = data::Words{"この種類の枠がどこにもありません", "Nothing has a slot of this kind"},
                                      .detail = "the character has no equipment slot of the kind '" + *none + "', nor does any item's container"});
    }
    for (const ContentReading::File& file : *files) reading.Read(file.path);
    return true;
}

} // namespace

bool Blocked(const P::BoxSet& walls, const Math::Vec3& a, const Math::Vec3& b) {
    const float length = Math::Distance(a, b);
    // Two points this close are not apart: nothing stands between them.
    constexpr float kApart = 1.0e-3F;
    if (!(length > kApart)) return false;
    const Math::Ray ray{a, (b - a) * (1.0F / length)};
    // A wall the segment only touches at its far end (a source against a wall) does not stand between.
    const std::optional<P::RayHit> hit = P::CastRay(P::Shape{walls}, P::Pose{}, ray, length);
    return hit.has_value() && hit->t < length - kApart;
}

const sim::ArenaContent* GameContent::Find(const std::string& id) const {
    for (const sim::ArenaContent& arena : arenas) {
        if (arena.id == id) return &arena;
    }
    return nullptr;
}

namespace {

// The index of the one with this id.
template <class T>
std::optional<std::size_t> IndexOf(const std::vector<T>& all, const std::string_view id) {
    const auto found = std::find_if(all.begin(), all.end(), [&](const T& one) { return one.id == id; });
    if (found == all.end()) return std::nullopt;
    return static_cast<std::size_t>(found - all.begin());
}

} // namespace

std::optional<std::size_t> GameContent::FindArena(const std::string_view id) const { return IndexOf(arenas, id); }

std::optional<std::size_t> GameContent::FindExpedition(const std::string_view id) const { return IndexOf(expeditions, id); }

std::optional<std::size_t> GameContent::FindTeamRules(const std::string_view id) const { return IndexOf(rules.teamRules, id); }

std::optional<std::size_t> GameContent::FindStage(const std::string_view id) const { return IndexOf(rules.stages, id); }

namespace {

// The end whose rules a World of this end plays: a Local World the solo end's, the Match and a Client the multiplayer
// end's.
PlayEnd PlayOf(const WorldEnd end) noexcept { return end == WorldEnd::Local ? PlayEnd::Solo : PlayEnd::Multi; }

} // namespace

PlayedRules GameContent::RulesOf(const WorldEnd end, const std::size_t roomTeamRules, const std::size_t stage) const {
    const PlayEnd play = PlayOf(end);
    PlayedRules played;
    played.teamRules = play == PlayEnd::Solo ? rules.solo : roomTeamRules;
    played.stage = stage;
    played.tables = ComposeRules(rules, play, played.teamRules, stage);
    played.digest = RulesDigest(played.tables, weapons, items, loot, effects);
    return played;
}

GameRules GameRulesOf(const GameContent& content, const RuleTables& tables, const std::size_t arena) {
    GameRules rules;
    rules.arena = content.arenas[arena];
    rules.tables = tables;
    rules.weapons = content.weapons;
    rules.items = content.items;
    rules.loot = content.loot;
    rules.effects = content.effects;
    rules.characters = content.characters;
    rules.privateAssets = content.privateAssets;
    rules.monsterSpawns = content.monsterSpawns;
    rules.brains = content.brains;
    rules.flights = FlightKindsOf(content.characters);
    rules.characterDigest = content.characterDigest;
    rules.defaultWeapon = content.defaultWeapon;
    rules.arenaDigest = ArenaDigest(content.arenas[arena]);
    rules.sceneDigest = SceneDigest(content.scenes[arena]);
    rules.portalRooms = content.scenes[arena].portalRooms;
    rules.propGroups = content.scenes[arena].propGroups;
    return rules;
}

namespace {

// The arenas (list: their files), but for what they owe the characters: they are read to their end there. False: the
// reading stopped.
bool ReadArenas(ContentReading& reading, std::vector<std::string>& list, GameContent& content) {
    const auto files = reading.List(sim::ArenaFiles(), sim::ParseArenaList);
    if (reading.Wrong()) return reading.Stop();
    for (const ContentReading::File& file : *files) list.push_back(file.name);
    for (const ContentReading::File& file : *files) {
        data::Refusal refusal;
        auto arena = sim::ParseArena(*file.text, refusal);
        if (arena && content.FindArena(arena->id)) {
            refusal = {.member = "id",
                       .message = data::Words{"同じIDのマップがあります", "Another map has this id"},
                       .detail = "another installed arena has the id '" + arena->id + "'"};
            arena.reset();
        }
        if (!arena) {
            reading.Refuse(file.path, std::move(refusal));
            return reading.Stop();
        }
        content.arenas.push_back(std::move(*arena));
    }
    return true;
}

// monster_models/monster_models.json and the files it lists. nullopt: one of them does not read. None is read to its end
// yet: what they name is, with the characters (not what a private one names in a build without the pack).
std::optional<std::vector<character::MonsterModelFile>> ReadMonsterModels(ContentReading& reading) {
    const auto list = [](const std::string_view text, std::string& error) {
        data::Refusal refusal;
        // None is a game whose monsters are all blocks.
        auto files = data::ReadOrRefuse(refusal, [&] {
            return data::ParseFileList(text, "monster_models", "monster model", "a monster model file", data::EmptyList::Taken);
        });
        error = std::move(refusal.detail);
        return files;
    };
    const auto files = reading.List(character::MonsterModelList(), list);
    if (!files || reading.Wrong()) return std::nullopt;
    std::vector<character::MonsterModelFile> models;
    for (const ContentReading::File& file : *files) {
        data::Refusal refusal;
        auto model = character::ParseMonsterModel(*file.text, refusal);
        if (!model) {
            reading.Refuse(file.path, std::move(refusal));
            return std::nullopt;
        }
        model->path = file.path;
        models.push_back(std::move(*model));
    }
    return models;
}

// The characters, and what the arenas and the weapons owe them. False: the reading stopped.
bool ReadCharacters(ContentReading& reading, const std::vector<std::string>& list, GameContent& content, sim::LineTexts& lines) {
    const std::string& root = reading.Root();
    data::FileRefusal refusal;
    if (!character::ReadPrivateAssets(root, content.privateAssets, refusal)) {
        reading.Refuse(refusal.path, std::move(refusal.what));
        return reading.Stop();
    }
    const std::optional<std::vector<character::MonsterModelFile>> models = ReadMonsterModels(reading);
    if (!models) return reading.Stop();
    auto characters = character::LoadCharacters(root, content.weapons, {*models, content.privateAssets.has_value()}, refusal);
    if (!characters) {
        reading.Refuse(refusal.path, std::move(refusal.what));
        return reading.Stop();
    }
    content.characters = std::move(*characters);
    for (const character::MonsterModelFile& model : *models) reading.Read(model.path);
    for (const character::CharacterDefinition& kind : content.characters.kinds) {
        if (auto wrong = character::AddLines(lines, kind)) {
            reading.Refuse("characters/" + kind.name + "/character.json", std::move(*wrong));
            return reading.Stop();
        }
    }
    // Every spawn leaves room for the players' body to the arena's bounds.
    for (std::size_t a = 0; a < content.arenas.size(); ++a) {
        const sim::ArenaContent& arena = content.arenas[a];
        for (std::size_t s = 0; s < arena.spawns.size(); ++s) {
            if (!sim::SpawnInBounds(arena, arena.spawns[s], content.characters.Player().bodySize.radius)) {
                reading.Refuse("maps/" + list[a], {.member = "spawns[" + std::to_string(s) + "]",
                                                   .detail = "spawn " + std::to_string(s) + " of arena '" + arena.id +
                                                             "' is outside the bounds for the character's radius"});
                return reading.Stop();
            }
        }
    }
    for (const std::string& name : list) reading.Read("maps/" + name);
    // Each default weapon: a weapon of the table without a magazine (it is no item: nothing keeps its rounds).
    for (std::size_t kind = 0; kind < content.characters.kinds.size(); ++kind) {
        const character::CharacterDefinition& character = content.characters.kinds[kind];
        if (character.defaultWeapon.empty()) continue;
        const auto fallback = std::find_if(content.weapons.begin(), content.weapons.end(),
                                           [&](const sim::WeaponDefinition& weapon) { return weapon.path == character.defaultWeapon; });
        const std::string named = root + "/characters/" + character.name + "/character.json: its default_weapon '" + character.defaultWeapon + "'";
        if (fallback == content.weapons.end()) return reading.Stop(named + " is not in weapons/weapons.json");
        if (fallback->rules.magazine) return reading.Stop(named + " has a magazine");
        if (kind == content.characters.player) content.defaultWeapon = static_cast<std::uint32_t>(fallback - content.weapons.begin());
    }
    content.characterDigest = CharacterDigest(content.characters);
    return true;
}

// Each arena's scene, read with the kinds' table (each object's kind reads its data) once the tables its objects may name
// are read. Two arenas of one scene have its problems once.
void ReadScenes(ContentReading& reading, const std::vector<std::string>& list, const std::vector<UnreadRecord>& unreadLoot,
                const std::vector<UnreadRecord>& unreadSpawns, GameContent& content) {
    ContentRead& read = reading.Result();
    const SceneTables tables{ItemTables{content.weapons, content.items}, content.loot, content.monsterSpawns, unreadLoot, unreadSpawns, content.characters.kinds,
                             content.brains, PropModelsUnder(reading.Root())};
    std::set<std::string> met;
    for (std::size_t a = 0; a < content.arenas.size(); ++a) {
        SceneContent& scene = content.scenes.emplace_back();
        const std::optional<std::string>& relative = content.arenas[a].scene;
        if (!relative) continue;
        const std::string path = reading.Root() + "/" + *relative;
        const std::string its = reading.Root() + "/maps/" + list[a] + ": its scene";
        const auto refuse = [&](SceneProblem problem) {
            if (problem.because) {
                read.unread.push_back({.path = *relative, .object = problem.object, .because = std::move(*problem.because)});
                return;
            }
            std::string said = its + " " + path + ": " + problem.detail;
            read.problems.push_back({.path = *relative, .what = std::move(problem), .error = std::move(said)});
        };
        const bool first = met.insert(*relative).second;
        std::string why;
        const auto text = reading.Text(*relative, why);
        if (!text) {
            if (first) {
                std::string said = its + ": " + path + ": " + why;
                read.problems.push_back({.path = *relative, .what = {.detail = std::move(why)}, .error = std::move(said)});
            }
            continue;
        }
        SceneRead parsed = ReadScene(*text, content.kinds, tables);
        if (first) {
            if (std::ranges::none_of(parsed.problems, [](const SceneProblem& problem) { return problem.because.has_value(); })) reading.Read(*relative);
            for (SceneProblem& problem : parsed.problems) refuse(std::move(problem));
        }
        scene = std::move(parsed.scene);
        // Over the whole file, once every object of it reads. Another arena of the same scene may have a fault of its own;
        // an object is said once.
        if (!parsed.problems.empty()) continue;
        auto fault = LinkScene(scene, content.kinds, SceneSite{content.arenas[a], content.characters.Player().bodySize});
        if (fault && std::ranges::none_of(read.problems, [&](const ContentProblem& known) {
                return known.path == *relative && known.what.object == fault->object;
            })) {
            refuse(std::move(*fault));
        }
    }
}

// Everything a World is made with. withClientContent: the merchants and the quests too, which the Client alone reads.
// False: the reading stopped.
bool ReadAll(ContentReading& reading, const bool withClientContent, std::vector<std::string>& list, std::vector<std::string>& expeditionPaths,
             GameContent& content) {
    // The arenas first: they name the scenes. The weapons before the characters: each weapon's third_person names an
    // equipment of the players' profile.
    sim::LineTexts lines;
    if (!ReadArenas(reading, list, content) || !ReadWeapons(reading, content) || !ReadCharacters(reading, list, content, lines) ||
        !ReadEffects(reading, content.effects, lines) || !FindAttackEffects(reading, content) ||
        !ReadItems(reading, content.characters.Player(), content, lines)) {
        return false;
    }
    const std::string& root = reading.Root();
    const ItemTables items{content.weapons, content.items};
    LootTablesRead loot = ReadLootTables(reading, items);
    content.loot = std::move(loot.tables);
    if (withClientContent) {
        (void)ReadMerchants(reading, items, lines);
        (void)ReadQuests(reading, items, lines);
    }
    if (!ReadBrains(reading, content.brains)) return false;
    MonsterSpawnsRead spawns = ReadMonsterSpawns(reading, content.characters, content.brains, content.loot, loot.unread);
    content.monsterSpawns = std::move(spawns.spawns);
    ReadScenes(reading, list, loot.unread, spawns.unread, content);
    std::string error;
    auto rules = LoadRules(root, error);
    if (!rules) return reading.Stop(error);
    content.rules = std::move(*rules);
    ExpeditionsRead expeditions = ReadExpeditions(reading, content.arenas, content.rules.stages);
    content.expeditions = std::move(expeditions.expeditions);
    expeditionPaths = std::move(expeditions.paths);
    return true;
}

ContentRead ReadContent(ContentReading&& reading, const std::vector<SceneKind>& kinds, const bool withClientContent) {
    GameContent content;
    content.kinds = kinds;
    std::vector<std::string> list;
    std::vector<std::string> expeditionPaths;
    (void)ReadAll(reading, withClientContent, list, expeditionPaths, content);
    if (withClientContent) ReadClientSettings(reading);
    std::optional<std::set<std::string>> scenes;
    if (!list.empty() && content.arenas.size() == list.size()) {
        scenes.emplace();
        for (const sim::ArenaContent& arena : content.arenas) {
            if (arena.scene) scenes->insert(*arena.scene);
        }
    }
    reading.Finish(scenes);
    ContentRead read = std::move(reading.Result());
    if (read.problems.empty()) {
        read.warnings = ExpeditionWarnings(reading.Root(), expeditionPaths, content);
        read.content = std::move(content);
    }
    return read;
}

// Of the monsters' models, those whose legs are in one step as they walk and in another as they run: between the two
// they would cross.
std::vector<ContentProblem> GaitWarnings(const std::string& root, const GameContent& content) {
    // (Tried on no eye yet.)
    constexpr float kMostApart = 0.125F;
    std::vector<ContentProblem> warnings;
    for (const std::shared_ptr<const character::MonsterModel>& model : content.characters.models) {
        const float apart = character::RunOffWalk(*model);
        if (apart <= kMostApart) continue;
        const std::string percent = std::to_string(std::lround(apart * 100.0F));
        SceneProblem what{.member = "run",
                          .message = data::Words{"「走る」と「歩く」で、足を出す時が 1 周の " + percent + "% ずれています。速さが変わるときに足が乱れます",
                                                 "The run and the walk put the same foot forward " + percent + "% of a round apart: the legs will tangle as the speed changes"},
                          .detail = "run: its first foot is foremost " + percent + "% of a round from where the walk has it"};
        std::string said = root + "/" + model->path + ": " + what.detail;
        warnings.push_back({.path = model->path, .what = std::move(what), .error = std::move(said)});
    }
    return warnings;
}

} // namespace

ContentRead CheckGameContent(const std::string& root, const std::vector<SceneKind>& kinds, const std::vector<ReplacedFile>& replaced) {
    ContentRead read = ReadContent(ContentReading(root, replaced), kinds, true);
    if (read.content) {
        ContentReading reading(root, replaced);
        for (ContentProblem& nav : NavWarnings(reading, *read.content)) read.warnings.push_back(std::move(nav));
        for (ContentProblem& route : RouteWarnings(ContentReading(root, replaced), *read.content)) read.warnings.push_back(std::move(route));
        std::ranges::move(GaitWarnings(root, *read.content), std::back_inserter(read.warnings));
    }
    return read;
}

std::optional<GameContent> LoadGameContent(const std::string& root, std::string& error, const std::vector<SceneKind>& kinds) {
    error.clear();
    ContentRead read = ReadContent(ContentReading(root), kinds, false);
    if (!read.problems.empty()) error = read.problems.front().error;
    return std::move(read.content);
}

void ConfigureGame(O::ProductSetup& setup) {
    auto* registry = setup.Buffer().Find<AS::AssetLoaderRegistry>();
    if (registry == nullptr) {
        setup.Report("NoAssetStore", "the asset store is not there (world_asset is not carried): the maps cannot be read");
        return;
    }
    // The first that is refused ends it.
    const auto add = [&]<class Loader>(std::type_identity<Loader>) {
        auto added = registry->template Register<Loader>();
        if (!added) setup.Report("LoaderRefused", "the " + std::string(Loader::kTypeName) + " loader was refused: " + Base::Describe(added.error()));
        return static_cast<bool>(added);
    };
    static_cast<void>(add(std::type_identity<VM::VoxelMapLoader>{}) && add(std::type_identity<VM::VoxelRegionLoader>{}) &&
                      add(std::type_identity<Nav::NavMeshLoader>{}) && add(std::type_identity<Nav::NavTileLoader>{}));
}

std::uint32_t Seats::Count() const {
    auto taken = static_cast<std::uint32_t>(held_.size());
    for (const auto& [user, connections] : connections_) taken += held_.contains(user) ? 0 : 1;
    return taken;
}

std::optional<match::AdmissionRefusal> Seats::Take(const std::uint64_t userId) {
    const std::lock_guard lock(mutex_);
    // One that only stayed behind may still connect for its settlement.
    if (HasLeft(userId) && (left_.contains(userId) || !settled_.contains(userId))) return match::AdmissionRefusal::LeftMatch;
    const bool seated = connections_.contains(userId) || held_.contains(userId);
    if (!seated && Count() >= capacity_) return match::AdmissionRefusal::MatchFull;
    ++connections_[userId];
    quit_.erase(userId);
    return std::nullopt;
}

void Seats::Quit(const std::uint64_t userId) {
    const std::lock_guard lock(mutex_);
    if (!connections_.contains(userId)) quit_.insert(userId);
}

bool Seats::HasQuit(const std::uint64_t userId) const {
    const std::lock_guard lock(mutex_);
    return quit_.contains(userId);
}

void Seats::Release(const std::uint64_t userId) {
    const std::lock_guard lock(mutex_);
    const auto seated = connections_.find(userId);
    if (seated == connections_.end()) return;
    if (--seated->second == 0) connections_.erase(seated);
}

void Seats::Hold(const std::uint64_t userId) {
    const std::lock_guard lock(mutex_);
    held_.insert(userId);
}

void Seats::Unhold(const std::uint64_t userId) {
    const std::lock_guard lock(mutex_);
    held_.erase(userId);
}

void Seats::Leave(const std::uint64_t userId) {
    const std::lock_guard lock(mutex_);
    left_.insert(userId);
}

void Seats::LeaveAllBut(const std::vector<std::uint64_t>& users, std::set<std::uint64_t> settled) {
    const std::lock_guard lock(mutex_);
    stayed_.emplace(users.begin(), users.end());
    settled_ = std::move(settled);
}

bool Seats::HasLeft(const std::uint64_t userId) const { return left_.contains(userId) || (stayed_ && !stayed_->contains(userId)); }

bool Seats::Left(const std::uint64_t userId) const {
    const std::lock_guard lock(mutex_);
    return HasLeft(userId);
}

std::uint32_t Seats::Taken() const {
    const std::lock_guard lock(mutex_);
    return Count();
}

bool Seats::AnyConnected() const {
    const std::lock_guard lock(mutex_);
    return !connections_.empty();
}

namespace {

// The core's Systems that others in this file order against.
struct StartMatchSystem final {
    static constexpr std::string_view kName = "StartMatch";
};
struct SwitchWeaponsSystem final {
    static constexpr std::string_view kName = "SwitchWeapons";
};
struct ApplyEffectsSystem final {
    static constexpr std::string_view kName = "ApplyEffects";
};
struct AnimatePlayersSystem final {
    static constexpr std::string_view kName = "AnimatePlayers";
};
struct TakeHandInsSystem final {
    static constexpr std::string_view kName = "TakeHandIns";
};
struct SeatPlayersSystem final {
    static constexpr std::string_view kName = "SeatPlayers";
};
struct SettleRoundsSystem final {
    static constexpr std::string_view kName = "SettleRounds";
};
struct LeaveOnRequestSystem final {
    static constexpr std::string_view kName = "LeaveOnRequest";
};
struct SeatHandedInSystem final {
    static constexpr std::string_view kName = "SeatHandedIn";
};

// An admission's refusal as net carries it: Refused, its detail the refusal's code and name.
N::NetResult<void> RefuseAdmission(const match::AdmissionRefusal refusal) {
    return Base::Err(N::NetFailure::Make(N::NetFailureCode::MessageRejected, match::EncodeAdmissionRefusal(refusal)));
}

} // namespace

N::ServerHost::Admission SeatAdmission(std::shared_ptr<Seats> seats) {
    return [seats = std::move(seats)](const N::ConnectRequest& request, N::Endpoint) -> N::NetResult<void> {
        if (const auto refused = seats->Take(request.userId)) return RefuseAdmission(*refused);
        return {};
    };
}

N::ServerHost::Admission MatchAdmission(std::shared_ptr<Seats> seats, AdmissionCheck check) {
    return [seats = std::move(seats), check = std::move(check)](const N::ConnectRequest& request, N::Endpoint) -> N::NetResult<void> {
        if (const auto refused = match::VerifyAdmission(check.key, request.token, check.nowUnixSeconds(), check.matchId, request.userId)) {
            return RefuseAdmission(*refused);
        }
        if (const auto refused = seats->Take(request.userId)) return RefuseAdmission(*refused);
        return {};
    };
}

void BuildWorld(O::WorldSetup& setup, const WorldOptions& options, const WorldEnd end) {
    GYO_ASSERT(options.content && options.arena < options.content->arenas.size() &&
               (end == WorldEnd::Local || options.teamRules < options.content->rules.teamRules.size()));
    K::Registrar& r = setup.Registrar();
    A::AuthorityEntry authority(setup);
    authority.Component<PlayerBody>("PlayerBody");
    authority.Component<PlayerCombat>("PlayerCombat");
    authority.Component<ShotRecord>("ShotRecord");
    authority.Component<HitLog>("HitLog");
    authority.Component<PlayerInput>("PlayerInput", {.input = true});
    // The items (inventory-i1 declaration 3.3): Item and ItemIn change only at the Match (no rollback); the weapon's
    // state and the stacks a Client predicts roll back. ItemIn is a relationship: the kernel keeps HeldItems on the
    // holder (not decision data: its order is each end's own).
    authority.Component<ActiveItem>("ActiveItem");
    authority.Component<Item>("Item", {.rollback = A::RollbackChoice::NoRollback});
    authority.Component<Magazine>("Magazine");
    authority.Component<WeaponTiming>("WeaponTiming");
    authority.Component<Stack>("Stack");
    authority.Component<ItemIn>("ItemIn", {.rollback = A::RollbackChoice::NoRollback});
    // An item on the ground (inventory-i2 declaration 4.3): changed only by the authority, never rolled back. Registered
    // after the core's other decision data, so their places in the digest do not move.
    authority.Component<OnGround>("OnGround", {.rollback = A::RollbackChoice::NoRollback});
    // When a player last picked something up (sound-fill declaration 2.2): written only by the authority's pickup, never
    // rolled back; after the others, as OnGround.
    authority.Component<PickupRecord>("PickupRecord", {.rollback = A::RollbackChoice::NoRollback});
    // When a player set off (cutscene product-deploy-shot J18): written only by the authority's deploy gates, never
    // rolled back; after the others, as PickupRecord.
    authority.Component<DepartureRecord>("DepartureRecord", {.rollback = A::RollbackChoice::NoRollback});
    r.Component<Owner>({.name = "Owner"});
    r.Component<PlayerMotion>({.name = "PlayerMotion"});
    r.Component<Shootable>({.name = "Shootable"});
    r.Component<Sensor>({.name = "Sensor"});
    r.Component<MonsterSolid>({.name = "MonsterSolid"});
    r.Resource<GameRules>({.name = "GameRules"});
    r.Resource<MatchInfo>({.name = "MatchInfo"});
    r.Resource<LocalUser>({.name = "LocalUser"});
    r.Resource<MatchSeats>({.name = "MatchSeats"});
    r.Resource<SeatedPlayers>({.name = "SeatedPlayers"});
    r.Resource<MapLoad>({.name = "MapLoad"});
    r.Resource<ArenaLoading>({.name = "ArenaLoading"});
    r.Resource<WalkableGround>({.name = "WalkableGround"});
    r.Resource<ContentMismatch>({.name = "ContentMismatch"});
    r.Resource<LocalSpawn>({.name = "LocalSpawn"});
    r.Resource<LocalStart>({.name = "LocalStart"});
    r.Resource<LocalDeaths>({.name = "LocalDeaths"});
    r.Resource<MatchStart>({.name = "MatchStart"});
    r.Resource<ActiveRules>({.name = "ActiveRules"});
    r.Resource<CarriedAtEntry>({.name = "CarriedAtEntry"});
    r.Resource<LootSeed>({.name = "LootSeed"});
    r.Resource<LegEnd>({.name = "LegEnd"});
    r.Resource<BodyHistory>({.name = "BodyHistory"});
    const bool networked = Networked(setup);
    {
        K::SystemOptions load;
        load.name = "LoadArena";
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::update);
        mount.conditions.push_back(O::WhileGenerating());
        load.mounts.push_back(std::move(mount));
        r.AddSystem<&LoadArena>(std::move(load));
    }

    if (networked) {
        N::NetEntry net(setup);
        net.Replicate<PlayerBody>("PlayerBody", BodyCodec());
        net.Replicate<PlayerCombat>("PlayerCombat", CombatCodec());
        net.Replicate<ShotRecord>("ShotRecord", ShotCodec());
        // The hits of a life go as their changes (net-sync-diff declaration 5).
        net.ReplicateDiff<HitLog>("HitLog");
        net.Replicate<Owner>("Owner", OwnerCodec());
        net.Replicate<Item>("Item", ItemCodec());
        // An item is seen with its holder; while its holder is not at a client, the whole item is not either.
        net.Replicate<ItemIn>("ItemIn", ItemInCodec(),
                              {.visibility = N::RelationshipVisibility::FollowTarget, .whenTargetAbsent = N::WhenTargetAbsent::WithholdEntity});
        net.Replicate<ActiveItem>("ActiveItem", ActiveItemCodec());
        // The weapon's timing is seen by everyone (the third person's reload is drawn from it, as the Match poses the hit
        // shapes from it); its magazine and the stacks only by the holder's own connection (ShowPlayers).
        net.Replicate<WeaponTiming>("WeaponTiming", TimingCodec());
        net.Replicate<Magazine>("Magazine", MagazineCodec(), {.privateComponent = true});
        net.Replicate<Stack>("Stack", StackCodec(), {.privateComponent = true});
        net.Replicate<OnGround>("OnGround", OnGroundCodec());
        net.Replicate<PickupRecord>("PickupRecord", PickupCodec());
        net.Replicate<DepartureRecord>("DepartureRecord", DepartureCodec());
        N::NetEntry::ResourceOptions<MatchInfo> info;
        info.codec = MatchInfoCodec();
        net.ReplicateResource<MatchInfo>("MatchInfo", std::move(info));
        net.Input<PlayerInput>(InputOptions());
        // The Match's limit on newly sent entities a tick (inventory-i4-search declaration 4.7); a Client sends none.
        net.SpawnBytesPerTick(options.spawnBytesPerTick);
        R::RollbackEntry(setup).StepSchedule();
    } else {
        // A World without the net Module: the hits' history is declared (JudgeShots and RespawnPlayers write through
        // Net::ApplyDiff) and never made, so ApplyDiff only applies.
        N::RegisterDiffHistory<HitLog>(r, "HitLog");
    }

    const std::string update = std::string(O::DefaultSchedules::update);
    const std::string postUpdate = std::string(O::DefaultSchedules::postUpdate);
    // The Client takes the phase from the Match; the authority decides it.
    if (end != WorldEnd::Client) r.AddSystem<&StartMatch>(FixedSystem(std::string(StartMatchSystem::kName), update, {}, false));
    r.AddSystem<&MovePlayers>(FixedSystem(std::string(MovePlayersSystem::kName), update, end != WorldEnd::Client ? std::vector<K::OrderTarget>{StartMatchSystem{}} : std::vector<K::OrderTarget>{}, false));
    r.AddSystem<&SwitchWeapons>(FixedSystem(std::string(SwitchWeaponsSystem::kName), update, {MovePlayersSystem{}}, false));
    r.AddSystem<&UseWeapons>(FixedSystem(std::string(UseWeaponsSystem::kName), update, {SwitchWeaponsSystem{}}, false));
    r.AddSystem<&ApplyEffects>(FixedSystem(std::string(ApplyEffectsSystem::kName), update, {UseItemsSystem{}}, false));
    // It writes a decision message, which does not roll back (as JudgeShots below).
    K::SystemOptions removeEmpty = FixedSystem("RemoveEmptyStacks", update, {ApplyEffectsSystem{}}, networked);
    R::RollbackEntry(setup).SkipDuringResimulation(removeEmpty);
    r.AddSystem<&RemoveEmptyStacks>(std::move(removeEmpty));
    r.AddSystem<&AnimatePlayers>(FixedSystem(std::string(AnimatePlayersSystem::kName), postUpdate, {}, networked));
    // Both write decision data that does not roll back (PartHealth, MonsterHealth): never resimulated.
    K::SystemOptions judge = FixedSystem(std::string(JudgeShotsSystem::kName), postUpdate, {AnimatePlayersSystem{}}, networked);
    R::RollbackEntry(setup).SkipDuringResimulation(judge);
    r.AddSystem<&JudgeShots>(std::move(judge));
    if (end == WorldEnd::Match) {
        K::SystemOptions record = FixedSystem("RecordBodies", postUpdate, {AnimatePlayersSystem{}}, true);
        record.mounts.front().before = {JudgeShotsSystem{}};
        record.mounts.front().conditions.push_back(K::ResourceExists<BodyHistory>("BodyHistory"));
        r.AddSystem<&RecordBodies>(std::move(record));
    }
    K::SystemOptions respawn = FixedSystem(std::string(RespawnPlayersSystem::kName), postUpdate, {JudgeShotsSystem{}}, networked);
    R::RollbackEntry(setup).SkipDuringResimulation(respawn);
    r.AddSystem<&RespawnPlayers>(std::move(respawn));
    if (networked) {
        // The hand-in and the leave (save-loadout declaration 6.3, 6.5, 17.2, 17.6): their messages, then the Systems
        // around SeatPlayers.
        RegisterCarriedWire(setup);
        K::SystemOptions leave = FrameSystem(std::string(LeaveOnRequestSystem::kName), update, N::OnServer());
        leave.mounts.front().before = {TakeHandInsSystem{}, SeatPlayersSystem{}, SettleRoundsSystem{}};
        r.AddSystem<&LeaveOnRequest>(std::move(leave));
        K::SystemOptions take = FrameSystem(std::string(TakeHandInsSystem::kName), update, N::OnServer());
        take.mounts.front().before = {SeatPlayersSystem{}};
        r.AddSystem<&TakeHandIns>(std::move(take));
        r.AddSystem<&SeatPlayers>(FrameSystem(std::string(SeatPlayersSystem::kName), update, N::OnServer()));
        K::SystemOptions handedIn = FrameSystem(std::string(SeatHandedInSystem::kName), update, N::OnServer());
        handedIn.mounts.front().after = {SeatPlayersSystem{}};
        r.AddSystem<&SeatHandedIn>(std::move(handedIn));
        K::SystemOptions carriedOn = FrameSystem("SeatCarriedOn", update, N::OnServer());
        carriedOn.mounts.front().after = {LeaveOnRequestSystem{}, TakeHandInsSystem{}, SeatPlayersSystem{}, SeatHandedInSystem{}, SettleRoundsSystem{}};
        r.AddSystem<&SeatCarriedOn>(std::move(carriedOn));
        K::SystemOptions asDead = FrameSystem("LeaveAsDead", update, N::OnServer());
        asDead.mounts.front().after = {LeaveOnRequestSystem{}, TakeHandInsSystem{}, SeatHandedInSystem{}, SettleRoundsSystem{}};
        r.AddSystem<&LeaveAsDead>(std::move(asDead));
        K::SystemOptions expire = FrameSystem("ExpireVacantSeats", update, N::OnServer());
        // After the settlement: a seat not held at all would else be given up before what its player took out is settled.
        expire.mounts.front().after = {SeatPlayersSystem{}, SettleRoundsSystem{}};
        r.AddSystem<&ExpireVacantSeats>(std::move(expire));
        K::SystemOptions endLeg = FrameSystem(std::string(EndLegSystem::kName), update, N::OnServer());
        endLeg.mounts.front().before = {SettleRoundsSystem{}};
        r.AddSystem<&EndLeg>(std::move(endLeg));
        K::SystemOptions together = FrameSystem("MoveOnTogether", update, N::OnServer());
        together.mounts.front().after = {EndLegSystem{}, SeatPlayersSystem{}};
        together.mounts.front().before = {SettleRoundsSystem{}};
        r.AddSystem<&MoveOnTogether>(std::move(together));
        K::SystemOptions settle = FrameSystem(std::string(SettleRoundsSystem::kName), update, N::OnServer());
        settle.mounts.front().after = {SeatPlayersSystem{}};
        r.AddSystem<&SettleRounds>(std::move(settle));
        K::SystemOptions show = FrameSystem("ShowPlayers", update, N::OnServer());
        show.mounts.front().after = {SeatPlayersSystem{}};
        r.AddSystem<&ShowPlayers>(std::move(show));
        r.AddSystem<&ControlOwnPlayer>(FrameSystem("ControlOwnPlayer", update, N::OnClient()));
        r.AddSystem<&FollowMatchContent>(FrameSystem("FollowMatchContent", std::string(O::DefaultSchedules::preUpdate), N::OnClient()));
    } else {
        K::SystemOptions local;
        local.name = "SpawnLocalPlayer";
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = update;
        mount.conditions.push_back(O::AfterGenerating());
        local.mounts.push_back(std::move(mount));
        r.AddSystem<&SpawnLocalPlayer>(std::move(local));
        K::SystemOptions deaths;
        deaths.name = "CountLocalDeaths";
        K::Mount last;
        last.schedule = std::string(O::DefaultSchedules::frame);
        last.stage = std::string(O::DefaultSchedules::last);
        deaths.mounts.push_back(std::move(last));
        r.AddSystem<&CountLocalDeaths>(std::move(deaths));
    }

    // The interaction, the items on the ground and the scene kinds, after every registration of the core (the core's
    // authority numbers and wire ids stay), in every World with no condition (map-is-map declaration 3.3).
    RegisterInteraction(setup);
    RegisterGroundItems(setup);
    for (const SceneKind& kind : options.content->kinds) kind.build(setup);

    // The players' names, after the scene kinds too: every wire id before them stays (display-name declaration 5.2).
    // The Match alone gives them.
    if (networked) {
        r.Component<PlayerName>({.name = "PlayerName"});
        N::NetEntry(setup).Replicate<PlayerName>("PlayerName", PlayerNameCodec());
    }
    // The next leg (E2-J2), after the names: EndLeg (every networked end, run at the Match) reads it.
    r.Resource<NextLeg>({.name = "NextLeg"});
    // What the standing holders say of themselves (no authority number, no wire id).
    RegisterContainers(setup);
    // A scene fixture's box, whatever it is: the Client's picture asks every World for it (no authority number, no wire id).
    r.Component<FixtureShape>({.name = "FixtureShape"});
    // The corpses (inventory-i4-death declaration 4.2), after the names and the next leg: every authority number and wire
    // id before them stays.
    RegisterCorpses(setup);
    if (end == WorldEnd::Match) {
        r.Resource<PlayerNames>({.name = "PlayerNames"});
        K::SystemOptions name = FrameSystem("NamePlayers", update, N::OnServer());
        name.mounts.front().after = {SeatPlayersSystem{}};
        r.AddSystem<&NamePlayers>(std::move(name));
    }
    // The search, after the players' names: every wire id and authority number before it stays.
    RegisterSearch(setup);
    // A weapon picked up (item-funnel-refactor declaration 4.3; written by the authority's MoveItems, read by
    // SwitchWeapons at both ends: a Client reads none), after the search: every authority number before it stays.
    A::AuthorityEntry(setup).Message<WeaponTaken>("WeaponTaken");
    // What a step took off the ground (written by the authority's MoveItems, read by its SearchItems), after the weapon
    // picked up: every authority number before it stays.
    A::AuthorityEntry(setup).Message<TakenOffGround>("TakenOffGround");
    // The leg of each Match World (world-generation-gate declaration revision 2, 3). WorldLeg itself is the
    // Product's (SetGameNet): the net Module registers it in every networked World.
    if (networked) r.Resource<ThisLeg>({.name = "ThisLeg"});
    // How a round ends, after all of the above: every authority number before it stays.
    RegisterRoundEnd(setup);
    RegisterRoundReport(setup);
    if (end == WorldEnd::Match) r.AddSystem<&TellWorldLeg>(FrameSystem("TellWorldLeg", update, N::OnServer()));
    if (end == WorldEnd::Client) {
        r.Resource<KnownLegs>({.name = "KnownLegs"});
        r.Resource<LegFollow>({.name = "LegFollow"});
        setup.CarryOver<KnownLegs>("KnownLegs");
        r.AddSystem<&FollowWorldLeg>(FrameSystem("FollowWorldLeg", update, N::OnClient()));
    }
    // The parts' own HP (limb-damage-data declaration 4.3): written only at the authority, by the Systems that write the
    // ShotRecord and the HitLog; no Client predicts it, so there is nothing to roll back. After every other registration,
    // so their authority numbers and wire ids stay.
    A::AuthorityEntry(setup).Component<PartHealth>("PartHealth", {.rollback = A::RollbackChoice::NoRollback});
    if (networked) N::NetEntry(setup).Replicate<PartHealth>("PartHealth", PartHealthCodec());
    // Which kind each character is, after every other registration, as the parts' own HP: written once, at its spawn, so
    // there is nothing to roll back.
    A::AuthorityEntry(setup).Component<CharacterKindId>("CharacterKindId", {.rollback = A::RollbackChoice::NoRollback});
    if (networked) N::NetEntry(setup).Replicate<CharacterKindId>("CharacterKindId", CharacterKindCodec());
    // The loot chests, after all of the above: every authority number before them stays.
    RegisterLootChests(setup);
    // What a held E asks (written by JudgeInteractions, read by MoveItems), after the chests: as they are.
    A::AuthorityEntry(setup).Message<PickUpAsked>("PickUpAsked");
    // The monsters, after every other registration (monster-body declaration 4.2).
    RegisterMonsters(setup);
    RegisterMonsterStrikes(setup);
    RegisterMonsterMinds(setup);
    RegisterMonsterLoot(setup);
    // What the scene's things are bound to and what is on or off, after every other registration.
    RegisterBindings(setup);
    RegisterOnOff(setup);
    // The effects on the bodies (pvp-effects-round1 declaration 4.1), after all of the above: every authority number and
    // wire id before them stays. A Client predicts its own player's, so they roll back.
    A::AuthorityEntry(setup).Component<BodyEffects>("BodyEffects");
    if (networked) N::NetEntry(setup).Replicate<BodyEffects>("BodyEffects", BodyEffectsCodec(), {.privateComponent = true});
    // Using an item, after the effects its items give.
    RegisterUseItems(setup);
    // A stack used up (written by the authority's RemoveEmptyStacks, read by its MoveItems), after the use of items: every
    // authority number before it stays.
    A::AuthorityEntry(setup).Message<StackUsedUp>("StackUsedUp");
    // The monsters' ways, after all of the above: every authority number before them stays.
    RegisterMonsterRoutes(setup);
    // Their moods, after those: every authority number and wire id before them stays.
    RegisterMonsterMoods(setup);
    // Their patrols, for the same reason.
    RegisterMonsterPatrols(setup);
    // What they throw, last, for the same reason.
    RegisterFlights(setup);

    setup.Prepare([options, end](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        const sim::ArenaContent& arena = options.content->arenas[options.arena];
        const PlayedRules played = options.content->RulesOf(end, options.teamRules, options.stage);
        GameRules rules = GameRulesOf(*options.content, played.tables, options.arena);
        const std::uint64_t arenaDigest = rules.arenaDigest;
        const std::uint64_t sceneDigest = rules.sceneDigest;
        world.SetResource(std::move(rules));
        if (const auto& most = played.tables.lagCompensation.maxRewindMs; most && end == WorldEnd::Match) {
            constexpr double kNanosPerMs = 1e6;
            const auto stepNanos = static_cast<double>(world.Resource<WT::FixedTime>()->accumulator.Step());
            world.SetResource(BodyHistory(*most * kNanosPerMs / stepNanos));
        }
        world.SetResource(LocalUser{options.localUser});
        world.SetResource(MatchSeats{options.seats});
        SeatedPlayers seated;
        // The Match seats a connection once its hand-in came when the stage takes the carried items.
        seated.waitForHandIn = end == WorldEnd::Match && played.tables.entry.Takes();
        seated.waitsForTeam = seated.waitForHandIn && options.movesOn && played.tables.afterExtract.Waits();
        seated.handInTimeoutSeconds = options.handInTimeoutSeconds;
        if (options.expedition) {
            seated.settledBefore = options.expedition->settled;
            seated.carriedOn = options.expedition->carriedOn;
            seated.cameCarrying = options.expedition->cameCarrying;
        }
        world.SetResource(std::move(seated));
        if (options.expedition) world.SetResource(options.expedition->requests);
        world.SetResource(MapLoad{});
        const bool authority = end != WorldEnd::Client;
        world.SetResource(ArenaLoading{.map = arena.map,
                                       .announce = authority,
                                       .jobs = options.jobs,
                                       .surfaces = authority && arena.nav ? arena.nav->surfaces : std::vector<std::string>{}});
        world.SetResource(WalkableGround{});
        world.SetResource(ContentMismatch{});
        world.SetResource(LocalSpawn{options.spawn, options.start});
        world.SetResource(LocalStart{});
        world.SetResource(LocalDeaths{});
        world.SetResource(LegEnd{});
        world.SetResource(CarriedAtEntry{options.carried, {}});
        const std::uint64_t moves = options.expedition ? options.expedition->moves : 0;
        world.SetResource(LootSeed{end == WorldEnd::Client ? 0 : LootSeedOf(options.lootSeed, moves)});
        if (end == WorldEnd::Match) world.SetResource(PlayerNames{options.playerNames});
        NextLeg next;
        next.exists = end == WorldEnd::Match && options.movesOn;
        next.carries = end == WorldEnd::Match && options.carriesOn;
        if (options.expedition) {
            const ExpeditionContent& expedition = options.content->expeditions[options.expedition->expedition];
            next.to = LegAfter(expedition, options.expedition->leg);
            next.afterFailure = expedition.afterFailure;
        }
        world.SetResource(std::move(next));
        if (end != WorldEnd::Local) {
            world.SetResource(ThisLeg{WorldLeg{0, arena.id, options.content->rules.teamRules[options.teamRules].id,
                                               options.content->rules.stages[options.stage].id}});
        }
        if (end == WorldEnd::Client) {
            // The legs known come over from the Client World before (CarryOver, put before every prepare function).
            if (world.Resource<KnownLegs>() == nullptr) world.SetResource(KnownLegs{});
            world.SetResource(LegFollow{});
        }
        world.SetResource(ActiveRules{options.content->rules.teamRules[played.teamRules].id, options.content->rules.stages[played.stage].id, played.digest});
        // The arena's furnishing: every object of its scene, at every end with the same ids -- with a net, placed at
        // both ends (net's Placed: the Match attaches them, it never spawns them).
        for (const K::EntityId placed : PutScene(options.content->scenes[options.arena], world)) {
            if (end != WorldEnd::Local) world.Insert(placed, N::Placed{});
        }
        // Who the start waits for: the Match's expected users (none: it is played from the first step, a Match
        // started by hand), a Local World's own player.
        MatchStart start;
        start.expect = end == WorldEnd::Local ? std::vector<std::uint64_t>{options.localUser} : options.expectUsers;
        std::sort(start.expect.begin(), start.expect.end());
        start.expect.erase(std::unique(start.expect.begin(), start.expect.end()), start.expect.end());
        start.deadlineSeconds = end == WorldEnd::Local ? 0 : options.startDeadlineSeconds;
        if (const auto& limit = played.tables.timeLimit.seconds; end == WorldEnd::Local && options.timeLeft && limit) {
            const auto step = static_cast<std::uint64_t>(world.Resource<WT::FixedTime>()->accumulator.Step());
            start.over = sim::TicksFor(*limit, step) - sim::TicksFor(std::min(*limit, *options.timeLeft), step);
            // A tick has no sign: the World's first is already that late, so that the start can be that much before it.
            // Only the tick: nothing here reads the steps' elapsed time. (world_time's own prepare function ran before.)
            world.SetResource(WT::Tick{start.over});
        }
        world.SetResource(std::move(start));
        // The Match (and a Local World) says its walls once they are built (LoadArena); a Client's MatchInfo comes from
        // the Match.
        MatchInfo info;
        if (end != WorldEnd::Client) {
            info.rulesDigest = played.digest;
            info.arenaDigest = arenaDigest;
            info.sceneDigest = sceneDigest;
            info.characterDigest = options.content->characterDigest;
            info.matchId = options.matchId;
        }
        if (end == WorldEnd::Match && options.expectUsers.empty()) info.phase = MatchPhase::Playing;
        world.SetResource(std::move(info));
        world.Insert(kArenaEntity, T::Transform{});
        return {};
    });
}

namespace {

// The fixed steps wait for the World to generate (its walls): before that nothing is played.
WT::WorldTimeOptions StepsAfterGenerating() {
    WT::WorldTimeOptions time;
    time.fixedStepConditions.push_back(O::AfterGenerating());
    return time;
}

// The options the Match's World is built with: with an expedition's progress, its leg, the users its start waits for
// and whether the Match moves on from it (WorldOptions::expedition).
WorldOptions OnProgressLeg(WorldOptions options) {
    if (!options.expedition) return options;
    const ExpeditionProgress& progress = *options.expedition;
    const ExpeditionContent& expedition = options.content->expeditions[progress.expedition];
    const ExpeditionContent::Leg& leg = expedition.legs[progress.leg];
    options.arena = leg.arena;
    options.stage = leg.stage;
    options.expectUsers = progress.expectUsers;
    const auto rulesOn = [&](const std::size_t stage) { return options.content->RulesOf(WorldEnd::Match, options.teamRules, stage).tables; };
    const RuleTables tables = rulesOn(leg.stage);
    const std::optional<std::size_t> after = LegAfter(expedition, progress.leg);
    options.carriesOn = after && tables.entry.Takes() && rulesOn(expedition.legs[*after].stage).entry.Takes();
    options.movesOn = after && (!tables.entry.Takes() || tables.afterExtract.Waits() || options.carriesOn);
    return options;
}

O::WorldDescription Describe(WorldOptions options, const N::NetRole role) {
    O::WorldDescription world;
    world.name = "Game";
    // The units the game needs, named so a Product that carries more (the Client's render units) does not put them
    // here (an empty list is every unit the Product carries).
    world.units = {"entity_ids", "world_time", "world_asset", "rollback", "authority", "net", "transform", "physics_3d"};
    world.options.Set(StepsAfterGenerating());
    // A Client World joins the Match World that plays its own leg (FollowWorldLeg).
    world.options.Set(N::NetWorldOptions{role, std::nullopt, role == N::NetRole::Client ? N::NetJoin::Manual : N::NetJoin::Automatic});
    world.options.Set(role == N::NetRole::Server ? kMatchIds : kClientIds);
    world.options.Set(A::AuthorityOptions{std::make_shared<A::ServerAuthorityStrategy>()});
    world.dynamicInsert = false;
    if (role == N::NetRole::Client) {
        R::RollbackOptions rollback;
        rollback.strategy = std::make_shared<R::StateRollbackStrategy>();
        world.options.Set(std::move(rollback));
    }
    world.build = [options = std::move(options), role](O::WorldSetup& setup) {
        if (role == N::NetRole::Server) {
            BuildWorld(setup, OnProgressLeg(options), WorldEnd::Match);
        } else {
            BuildWorld(setup, options, WorldEnd::Client);
        }
    };
    return world;
}

} // namespace

O::WorldDescription MatchWorld(WorldOptions options) { return Describe(std::move(options), N::NetRole::Server); }

Base::Result<bool, O::OrchestrationError> MoveOnToNextLeg(O::Product& product, ExpeditionProgress& progress) {
    K::World& played = product.World("Game").GetWorld();
    const K::World& world = std::as_const(played);
    const NextLeg* next = world.Resource<NextLeg>();
    if (next == nullptr || !next->due) return false;
    // What the World still holds would be lost with it: a settlement sent in a frame without a step, for one.
    if (const auto* outbox = world.Resource<N::NetOutbox>(); outbox != nullptr && !outbox->messages.empty()) return false;
    GYO_ASSERT(next->to.has_value() && "NextLeg is due only with a leg to go to");
    // The description reads progress as it builds the World: moved on first, put back when it cannot be built.
    ExpeditionProgress before = progress;
    progress.leg = *next->to;
    ++progress.moves;
    progress.expectUsers = next->expect;
    const SeatedPlayers& seated = *world.Resource<SeatedPlayers>();
    progress.settled = seated.settledBefore;
    for (const auto& [user, settlements] : seated.settled) {
        for (const auto& [request, out] : settlements) progress.settled.insert_or_assign(user, out);
    }
    progress.carriedOn.clear();
    progress.cameCarrying = seated.waitForHandIn;
    progress.requests = *world.Resource<ItemRequestRecord>();
    if (next->carries) {
        // Every player still there: one whose round is over, or that left, is gone.
        for (const auto& [user, entry] : seated.entries) {
            if (world.Get<Owner>(entry.player) == nullptr) continue;
            progress.carriedOn[user] = CarriedOn{entry.request, entry.refused, CarriedOf(played, entry.player)};
        }
    }
    if (auto replaced = product.ReplaceWorld("Game", {}); !replaced) {
        progress = std::move(before);
        return Base::Err(std::move(replaced).error());
    }
    return true;
}
O::WorldDescription ClientWorld(WorldOptions options) { return Describe(std::move(options), N::NetRole::Client); }

O::WorldDescription LocalWorld(WorldOptions options) {
    O::WorldDescription world;
    world.name = "Game";
    // No net, and the rollback Module without a strategy (authority needs it there; nothing is predicted): the World is
    // the authority.
    world.units = {"entity_ids", "world_time", "world_asset", "rollback", "authority", "transform", "physics_3d"};
    world.options.Set(StepsAfterGenerating());
    world.options.Set(kMatchIds);
    world.options.Set(A::AuthorityOptions{std::make_shared<A::ServerAuthorityStrategy>()});
    world.dynamicInsert = false;
    world.build = [options = std::move(options)](O::WorldSetup& setup) { BuildWorld(setup, options, WorldEnd::Local); };
    return world;
}

HeldChange HeldChangeOf(const ActiveItem& active, const ItemUse& use, const std::optional<sim::WeaponRules>& inHand) {
    return HeldChange{active.Changing(), active.since, inHand ? inHand->hideSeconds : 0.0, active.readyTick,
                      inHand ? inHand->drawSeconds : 0.0, use.Using() ? use.startTick : 0};
}

std::uint32_t HoldingOf(const std::optional<std::uint32_t> weapon) { return weapon ? *weapon + 1 : 0; }

std::uint32_t ShotClipOf(const Owner& owner, const PlayerCombat& combat) {
    K::Hasher h;
    HashValue(h, owner.userId);
    HashValue(h, combat.shots);
    return static_cast<std::uint32_t>(Digest64(h));
}

sim::AnimationInput AnimationInputOf(const Owner& owner, const PlayerBody& body, const PlayerCombat& combat, const HitLog& hits,
                                     const HeldReload& reload, const std::uint64_t tick, const std::uint64_t stepNanoseconds,
                                     const HeldChange& change, const std::uint32_t holding) {
    const double stepSeconds = static_cast<double>(stepNanoseconds) / 1e9;
    sim::AnimationInput input;
    const auto at = [stepSeconds](const std::uint64_t t) { return static_cast<double>(t) * stepSeconds; };
    input.seconds = at(tick);
    input.feet = body.feet;
    input.yaw = body.yaw;
    input.pitch = body.pitch;
    input.grounded = body.grounded != 0;
    input.crouched = body.crouched != 0;
    input.dead = combat.life == sim::LifeState::Dead;
    input.lifeSeconds = at(combat.lifeTick);
    if (combat.lastShotTick != 0) input.shotSeconds = at(combat.lastShotTick);
    if (reload.reloadEndTick != 0) {
        input.reloadEnd = at(reload.reloadEndTick);
        input.reloadStart = *input.reloadEnd - static_cast<double>(sim::TicksFor(reload.reloadSeconds, stepNanoseconds)) * stepSeconds;
    }
    if (const Hit* last = hits.Last()) {
        input.hitSeconds = at(last->tick);
        input.hitPart = last->part;
    }
    // The steps SwitchWeapons counts (sim::TicksFor of the seconds).
    const auto span = [&](const double seconds) { return static_cast<double>(sim::TicksFor(seconds, stepNanoseconds)) * stepSeconds; };
    if (change.changing || change.usingSince != 0) {
        const std::uint64_t since = change.changing ? change.since : change.usingSince;
        input.hideStart = at(since);
        input.hideEnd = at(PutAwayTick(since, change.hideSeconds, stepNanoseconds));
        input.keptDown = !change.changing;
    }
    if (change.readyTick != 0) {
        input.drawEnd = at(change.readyTick);
        input.drawStart = *input.drawEnd - span(change.drawSeconds);
    }
    input.holding = holding;
    input.shotClip = ShotClipOf(owner, combat);
    return input;
}

K::EntityId ItemInSlot(K::World& world, const K::EntityId holder, const std::uint32_t slot) { return ItemTree::InSlot(world, world, holder, slot); }

std::optional<Wielded> WieldedOf(K::World& world, const K::EntityId player) {
    const GameRules* rules = world.Resource<GameRules>();
    if (rules == nullptr) return std::nullopt;
    return WieldedBy(*rules, world, world, world, player);
}

K::EntityId HeldWeapon(K::World& world, const K::EntityId player) {
    const std::optional<Wielded> wielded = WieldedOf(world, player);
    return wielded ? wielded->item : 0;
}

std::uint32_t CarriedRounds(K::World& world, const K::EntityId player, const std::string& caliber) {
    const GameRules* rules = world.Resource<GameRules>();
    if (rules == nullptr) return 0;
    std::uint32_t rounds = 0;
    for (const K::EntityId stack : RoundStacks(*rules, world, world, world, player, caliber)) rounds += world.Get<Stack>(stack)->count;
    return rounds;
}

K::EntityId OwnPlayer(K::World& world) {
    const LocalUser* user = world.Resource<LocalUser>();
    if (user == nullptr) return 0;
    for (const K::EntityId id : world.Entities()) {
        const Owner* owner = world.Get<Owner>(id);
        if (owner != nullptr && owner->userId == user->userId && world.Get<PlayerInput>(id) != nullptr) return id;
    }
    return 0;
}

void SetGameNet(N::NetProductOptions& options) {
    options.channels = NetChannels();
    N::AddConnectionMessage<WorldLeg>(options, "WorldLeg", std::string(kMatchFlowChannel), WorldLegCodec(),
                                      [](const WorldLeg& m) -> std::optional<K::EntityId> { return m.peer; });
}

} // namespace object_fps_pvp::world
