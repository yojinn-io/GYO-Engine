#include "object_fps_pvp/world/ContentHash.hpp"

#include "engine/base/Fnv1a.hpp"

#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

void HashValue(GYO::Kernel::Hasher& h, const MovementRules& v) {
    HashValue(h, v.gravity);
    HashValue(h, v.holdJump);
}

void HashValue(GYO::Kernel::Hasher& h, const MovementAbility& v) {
    for (const MovementField& field : kMovementFields) HashValue(h, v.*field.value);
}

void HashValue(GYO::Kernel::Hasher& h, const FallDamage& v) {
    HashValue(h, v.safeHeight);
    HashValue(h, v.milliPointsPerMetre);
}

void HashValue(GYO::Kernel::Hasher& h, const DamageRules& v) { HashValue(h, v.fall); }

void HashValue(GYO::Kernel::Hasher& h, const BodySize& v) {
    HashValue(h, v.height);
    HashValue(h, v.radius);
    HashValue(h, v.eyeHeight);
    HashValue(h, v.crouchHeight);
    HashValue(h, v.crouchEyeHeight);
}

void HashValue(GYO::Kernel::Hasher& h, const SpawnPoint& v) {
    HashValue(h, v.position.x);
    HashValue(h, v.position.y);
    HashValue(h, v.position.z);
    HashValue(h, v.yaw);
}

void HashValue(GYO::Kernel::Hasher& h, const ArenaContent& v) {
    HashValue(h, v.map);
    HashValue(h, v.width);
    HashValue(h, v.depth);
    HashValue(h, v.floor);
    HashValue(h, v.killHeight);
    HashValue(h, v.spawns);
}

void HashValue(GYO::Kernel::Hasher& h, const WeaponRules& v) {
    HashValue(h, v.shotDamage);
    HashValue(h, v.maximumShotDamage);
    HashValue(h, v.shotRange);
    HashValue(h, v.noiseMetres);
    HashValue(h, v.cooldownSeconds);
    HashValue(h, v.hideSeconds);
    HashValue(h, v.drawSeconds);
    HashValue(h, static_cast<std::uint8_t>(v.automatic ? 1 : 0));
    HashValue(h, static_cast<std::uint8_t>(v.magazine.has_value() ? 1 : 0));
    if (v.magazine) {
        HashValue(h, v.magazine->capacity);
        HashValue(h, v.magazine->reloadSeconds);
        HashValue(h, v.magazine->caliber);
    }
}

void HashValue(GYO::Kernel::Hasher& h, const ItemLine& v) {
    HashValue(h, v.line);
    HashValue(h, v.text);
}

// By its id: its index is not known yet when a character is hashed.
void HashValue(GYO::Kernel::Hasher& h, const GivenEffect& v) {
    HashValue(h, v.effect.id);
    HashValue(h, v.seconds.value_or(0.0));  // more than 0 when it says any
}

void HashValue(GYO::Kernel::Hasher& h, const ItemTake& v) {
    HashValue(h, v.seconds);
    HashValue(h, v.walk);
    HashValue(h, v.hp.value_or(0));  // one that gives some gives 1 or more
    HashValue(h, v.gives);
    HashValue(h, static_cast<std::uint64_t>(v.cures.size()));
    for (const NamedEffect& cured : v.cures) HashValue(h, cured.id);
}

void HashValue(GYO::Kernel::Hasher& h, const ItemDefinition& v) {
    HashValue(h, v.id);
    HashValue(h, v.name);
    HashValue(h, static_cast<std::uint8_t>(v.description.has_value() ? 1 : 0));
    if (v.description) HashValue(h, *v.description);
    HashValue(h, static_cast<std::uint64_t>(v.slots.size()));
    for (const std::string& kind : v.slots) HashValue(h, kind);
    HashValue(h, static_cast<std::uint8_t>(v.weapon.has_value() ? 1 : 0));
    HashValue(h, v.weapon.value_or(0));
    HashValue(h, v.stack.value_or(0));
    HashValue(h, static_cast<std::uint8_t>(v.ammoCaliber.has_value() ? 1 : 0));
    HashValue(h, v.ammoCaliber.value_or(std::string()));
    HashValue(h, static_cast<std::uint64_t>(v.container.size()));
    for (const EquipmentSlot& slot : v.container) HashValue(h, slot);
    HashValue(h, static_cast<std::uint8_t>(v.take.has_value() ? 1 : 0));
    if (v.take) HashValue(h, *v.take);
    // Its box on the ground (who reaches it).
    for (const float value : {v.ground.size.x, v.ground.size.y, v.ground.size.z}) HashValue(h, value);
}

void HashValue(GYO::Kernel::Hasher& h, const EffectDefinition& v) {
    HashValue(h, v.id);
    HashValue(h, v.name);
    HashValue(h, static_cast<std::uint8_t>(v.good ? 1 : 0));
    HashValue(h, static_cast<std::uint8_t>(v.every.has_value() ? 1 : 0));
    if (v.every) {
        HashValue(h, v.every->seconds);
        HashValue(h, v.every->hp);
        HashValue(h, static_cast<std::uint8_t>(v.every->stopsAt.has_value() ? 1 : 0));
        HashValue(h, v.every->stopsAt.value_or(0));
    }
    HashValue(h, static_cast<std::uint8_t>(v.changes.has_value() ? 1 : 0));
    if (v.changes) HashValue(h, v.changes->movementSpeed);
}

void HashValue(GYO::Kernel::Hasher& h, const DeathRules& v) {
    HashValue(h, static_cast<std::uint8_t>(v.after));
    HashValue(h, v.afterSeconds);
    HashValue(h, static_cast<std::uint8_t>(v.refillMagazines ? 1 : 0));
    HashValue(h, static_cast<std::uint8_t>(v.onDeath));
}

void HashValue(GYO::Kernel::Hasher& h, const InteractionRules& v) { HashValue(h, v.reach); }

void HashValue(GYO::Kernel::Hasher& h, const GroundItemRules& v) {
    HashValue(h, v.reach);
    HashValue(h, v.dropDistance);
}

void HashValue(GYO::Kernel::Hasher& h, const SearchRules& v) {
    HashValue(h, v.seconds);
    HashValue(h, static_cast<std::uint8_t>(v.order));
}

void HashValue(GYO::Kernel::Hasher& h, const EntryRules& v) { HashValue(h, static_cast<std::uint8_t>(v.carried)); }

void HashValue(GYO::Kernel::Hasher& h, const HarmRules& v) { HashValue(h, static_cast<std::uint8_t>(v.playersTakeDamage ? 1 : 0)); }

void HashValue(GYO::Kernel::Hasher& h, const PlayerActionRules& v) {
    HashValue(h, static_cast<std::uint8_t>(v.dropAndTakeItems ? 1 : 0));
    HashValue(h, static_cast<std::uint8_t>(v.fireGuns ? 1 : 0));
    HashValue(h, static_cast<std::uint8_t>(v.useItems ? 1 : 0));
}

void HashValue(GYO::Kernel::Hasher& h, const RecordRules& v) { HashValue(h, static_cast<std::uint8_t>(v.counted.value_or(true) ? 1 : 0)); }

void HashValue(GYO::Kernel::Hasher& h, const TeammateRules& v) { HashValue(h, static_cast<std::uint8_t>(v.friendlyFire ? 1 : 0)); }

void HashValue(GYO::Kernel::Hasher& h, const DepartureRules& v) { HashValue(h, static_cast<std::uint8_t>(v.together ? 1 : 0)); }

void HashValue(GYO::Kernel::Hasher& h, const TimeLimitRules& v) {
    HashValue(h, static_cast<std::uint8_t>(v.seconds.has_value() ? 1 : 0));
    if (v.seconds) HashValue(h, *v.seconds);
}

void HashValue(GYO::Kernel::Hasher& h, const AfterExtractRules& v) {
    HashValue(h, static_cast<std::uint8_t>(v.after));
    HashValue(h, v.awaySeconds);
}

void HashValue(GYO::Kernel::Hasher& h, const LagCompensationRules& v) {
    HashValue(h, static_cast<std::uint8_t>(v.maxRewindMs.has_value() ? 1 : 0));
    if (v.maxRewindMs) HashValue(h, *v.maxRewindMs);
}

void HashValue(GYO::Kernel::Hasher& h, const SeatRules& v) {
    HashValue(h, static_cast<std::uint8_t>(v.holdSeconds.has_value() ? 1 : 0));
    if (v.holdSeconds) HashValue(h, *v.holdSeconds);
}

void HashValue(GYO::Kernel::Hasher& h, const CharacterStats& v) {
    HashValue(h, v.maximumHp);
}

void HashValue(GYO::Kernel::Hasher& h, const BodyPart& v) {
    HashValue(h, v.name);
    HashValue(h, v.permille);
    HashValue(h, v.rank);
    HashValue(h, static_cast<std::uint8_t>(v.blocks ? 1 : 0));
    HashValue(h, static_cast<std::uint8_t>(v.critical ? 1 : 0));
    HashValue(h, static_cast<std::uint8_t>(v.maximumHp.has_value() ? 1 : 0));
    HashValue(h, v.maximumHp.value_or(0));
    HashValue(h, static_cast<std::uint8_t>(v.lethal ? 1 : 0));
}

void HashValue(GYO::Kernel::Hasher& h, const EquipmentSlot& v) {
    HashValue(h, v.name);
    HashValue(h, v.kind);
    HashValue(h, static_cast<std::uint8_t>(v.wield ? 1 : 0));
    HashValue(h, static_cast<std::uint8_t>(v.wear ? 1 : 0));
}

void HashValue(GYO::Kernel::Hasher& h, const MeleeAttack& v) {
    HashValue(h, v.name);
    HashValue(h, v.damage);
    HashValue(h, v.reachMetres);
    HashValue(h, v.arcDegrees);
    HashValue(h, v.windupSeconds);
    HashValue(h, v.recoverySeconds);
    HashValue(h, v.cooldownSeconds);
    HashValue(h, static_cast<std::uint8_t>(v.shape));
    HashValue(h, v.radiusMetres);
    HashValue(h, v.widthMetres);
    HashValue(h, v.heightMetres);
    HashValue(h, static_cast<std::uint8_t>(v.aim));
    HashValue(h, v.landings);
    HashValue(h, static_cast<std::uint64_t>(v.moves.size()));
    for (const PartMove& move : v.moves) {
        HashValue(h, static_cast<std::uint8_t>(move.part));
        HashValue(h, move.landing);
        for (const float value : {move.offset.x, move.offset.y, move.offset.z, move.aboveMetres}) HashValue(h, value);
        HashValue(h, move.dropSeconds);
        HashValue(h, move.returnSeconds);
    }
    HashValue(h, static_cast<std::uint8_t>(v.exposes.has_value()));
    if (v.exposes) {
        HashValue(h, static_cast<std::uint8_t>(v.exposes->part));
        HashValue(h, v.exposes->seconds);
    }
    HashValue(h, static_cast<std::uint8_t>(v.facingDegrees.has_value()));
    if (v.facingDegrees) HashValue(h, *v.facingDegrees);
    HashValue(h, static_cast<std::uint8_t>(v.bolt.has_value()));
    if (v.bolt) {
        HashValue(h, v.bolt->lockSeconds);
        HashValue(h, v.bolt->lead);
        const Flies& flies = v.bolt->flies;
        for (const float value : {flies.metres, flies.metresPerSecond, flies.radiusMetres, flies.fromHeightMetres}) HashValue(h, value);
    }
    HashValue(h, v.gives);
}

void HashValue(GYO::Kernel::Hasher& h, const AnimationRules& v) {
    HashValue(h, v.referenceSpeed);
    HashValue(h, v.walkNativeSpeed);
    HashValue(h, v.jogNativeSpeed);
    HashValue(h, v.walkCycleDistance);
    HashValue(h, v.jogCycleDistance);
    HashValue(h, v.transitionSeconds);
    HashValue(h, v.maxFrameDeltaSeconds);
    HashValue(h, v.shotSeconds);
    HashValue(h, v.shotSecondsByHolding);
    HashValue(h, v.jumpStartSeconds);
    HashValue(h, v.jumpLandSeconds);
    HashValue(h, v.hitSeconds);
    HashValue(h, v.aimUpRadians);
    HashValue(h, v.aimDownRadians);
}

} // namespace object_fps_pvp::sim

namespace object_fps_pvp::character {

namespace {
void HashVec3(GYO::Kernel::Hasher& h, const GYO::Engine::Math::Vec3& v) {
    HashValue(h, v.x);
    HashValue(h, v.y);
    HashValue(h, v.z);
}
} // namespace

void HashValue(GYO::Kernel::Hasher& h, const HitShapeDefinition& v) {
    HashValue(h, v.part);
    HashValue(h, v.kind);
    HashValue(h, static_cast<std::uint8_t>(v.bones.has_value() ? 1 : 0));
    HashValue(h, v.bones ? v.bones->from : 0U);
    HashValue(h, v.bones ? v.bones->to : 0U);
    HashVec3(h, v.offset);
    HashVec3(h, v.offsetTo);
    HashVec3(h, v.half);
    HashValue(h, v.radius);
}

} // namespace object_fps_pvp::character

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace Model = GYO::Engine::Model;
namespace Math = GYO::Engine::Math;

std::uint64_t Digest64(const K::Hasher& hasher) {
    const auto bytes = hasher.Data();
    return GYO::Engine::Base::Fnv1a64(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
}

namespace {

// The model's values the digest takes (the Engine's types; the hashing is the game's).
void HashVec3(K::Hasher& h, const Math::Vec3& v) {
    HashValue(h, v.x);
    HashValue(h, v.y);
    HashValue(h, v.z);
}

void HashQuaternion(K::Hasher& h, const Math::Quaternion& q) {
    HashValue(h, q.x);
    HashValue(h, q.y);
    HashValue(h, q.z);
    HashValue(h, q.w);
}

// A node of the skeleton: its name, parent and rest pose.
void HashNode(K::Hasher& h, const Model::Node& node) {
    HashValue(h, node.name);
    HashValue(h, node.parent);
    HashVec3(h, node.rest.translation);
    HashQuaternion(h, node.rest.rotation);
    HashVec3(h, node.rest.scale);
}

template <class T, class Each>
void HashKeys(K::Hasher& h, const Model::Keys<T>& keys, Each each) {
    HashValue(h, keys.times);
    HashValue(h, static_cast<std::uint64_t>(keys.values.size()));
    for (const T& value : keys.values) each(h, value);
}

// A clip: its name, length, node count and every key of every track.
void HashClip(K::Hasher& h, const Model::AnimationClip& clip) {
    HashValue(h, clip.name);
    HashValue(h, clip.duration);
    HashValue(h, clip.nodeCount);
    HashValue(h, static_cast<std::uint64_t>(clip.tracks.size()));
    for (const Model::Track& track : clip.tracks) {
        HashValue(h, track.node);
        HashKeys(h, track.translation, HashVec3);
        HashKeys(h, track.rotation, HashQuaternion);
        HashKeys(h, track.scale, HashVec3);
    }
}

void HashBody(K::Hasher& h, const character::BodyModel& model) {
    HashValue(h, model.bodyAssetId);
    HashValue(h, static_cast<std::uint64_t>(model.body->nodes.size()));
    for (const Model::Node& node : model.body->nodes) HashNode(h, node);
    HashValue(h, static_cast<std::uint64_t>(model.clips.size()));
    for (const Model::AnimationClip& clip : model.clips) HashClip(h, clip);
}

// The model of a kind and what animates it.
void HashRig(K::Hasher& h, const character::CharacterRig& rig) {
    HashBody(h, rig);
    // What picks the clips and how they go onto the body: the compiled profile (the weapons' rules joined), each of its
    // clips' index in the pool and each of its masks' weights per node, and the equipment's and the weapon's values by what
    // a player holds.
    HashValue(h, GYO::Engine::Animation::CanonicalBytes(rig.profile));
    HashValue(h, rig.binding.clips);
    HashValue(h, rig.binding.masks);
    HashValue(h, rig.slots.equipment.values);
    HashValue(h, rig.slots.weapon.values);
    HashValue(h, rig.rules);
}

// A monster on its model: all its pose and what is struck are made of. What was worked out from the clips (its strides, what
// is around it) is not: the same content may give another last bit of it on another machine, and only a Match uses it.
void HashMonster(K::Hasher& h, const character::MonsterRig& rig) {
    const character::MonsterModel& model = *rig.model;
    HashBody(h, model);
    HashValue(h, model.fadeSeconds);
    HashValue(h, model.stand);
    const std::optional<std::uint32_t> run = model.run ? std::optional(model.run->clip) : std::nullopt;
    for (const std::optional<std::uint32_t>& move : {model.walk, run, model.hurt, model.fall}) {
        HashValue(h, static_cast<std::uint8_t>(move.has_value()));
        HashValue(h, move.value_or(0));
    }
    HashValue(h, model.feet);
    // Its attacks in the kind's order, for that is how one is told of.
    HashValue(h, static_cast<std::uint64_t>(rig.attacks.size()));
    for (const std::optional<std::size_t>& attack : rig.attacks) {
        HashValue(h, static_cast<std::uint8_t>(attack.has_value()));
        if (!attack) continue;
        HashValue(h, model.attacks[*attack].clip);
        HashValue(h, static_cast<std::uint8_t>(model.attacks[*attack].strike.has_value()));
        HashValue(h, model.attacks[*attack].strike.value_or(0.0F));
    }
    HashValue(h, rig.shapes);
}

// One kind: what the play reads of it. Its blocks' colors (as a door's), its names and where its health shows are the
// picture's.
void HashKind(K::Hasher& h, const character::CharacterDefinition& kind) {
    HashValue(h, kind.name);
    HashValue(h, kind.bodySize);
    HashValue(h, static_cast<std::uint8_t>(kind.movementAbility.has_value()));
    if (kind.movementAbility) HashValue(h, *kind.movementAbility);
    HashValue(h, kind.stats);
    HashValue(h, static_cast<std::uint64_t>(kind.parts.list.size()));
    for (const sim::BodyPart& part : kind.parts.list) HashValue(h, part);
    HashValue(h, static_cast<std::uint64_t>(kind.equipmentSlots.size()));
    for (const sim::EquipmentSlot& slot : kind.equipmentSlots) HashValue(h, slot);
    HashValue(h, static_cast<std::uint64_t>(kind.attacks.size()));
    for (const sim::MeleeAttack& attack : kind.attacks) HashValue(h, attack);
    // In their order: a Client is told the place of one (world::MonsterMood).
    HashValue(h, static_cast<std::uint64_t>(kind.moods.size()));
    for (const std::string& mood : kind.moods) HashValue(h, mood);
    HashValue(h, kind.defaultWeapon);
    HashValue(h, static_cast<std::uint8_t>(kind.remainsSeconds.has_value()));
    if (kind.remainsSeconds) HashValue(h, *kind.remainsSeconds);
    HashValue(h, kind.corpseSlots);
    HashValue(h, static_cast<std::uint64_t>(kind.solidPart));
    HashValue(h, kind.hitShapes);
    HashValue(h, static_cast<std::uint64_t>(kind.labelShape ? *kind.labelShape + 1 : 0));
    HashValue(h, static_cast<std::uint8_t>(kind.rig != nullptr));
    if (kind.rig) HashRig(h, *kind.rig);
    HashValue(h, static_cast<std::uint8_t>(kind.monster != nullptr));
    if (kind.monster) HashMonster(h, *kind.monster);
}

} // namespace

std::uint64_t CharacterDigest(const character::CharacterTable& characters) {
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.characters/10"));
    HashValue(h, characters.player);
    HashValue(h, static_cast<std::uint64_t>(characters.kinds.size()));
    for (const character::CharacterDefinition& kind : characters.kinds) HashKind(h, kind);
    return Digest64(h);
}

std::uint64_t ArenaDigest(const sim::ArenaContent& arena) {
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.arena/1"));
    HashValue(h, arena);
    return Digest64(h);
}

std::uint64_t ItemDigest(const sim::ItemDefinition& item) {
    static constexpr std::string_view kItemDigestTag = "gyo.object_fps_pvp.item/1";
    K::Hasher h;
    HashValue(h, std::string(kItemDigestTag));
    HashValue(h, item);
    return Digest64(h);
}

} // namespace object_fps_pvp::world
