#pragma once

// The kinds of character (monster-body declaration 3.1, 3.2): what each is by its files, characters/<name>/character.json
// and hitbox.json, and the table of them (characters/characters.json). What every kind has is here, with no model needed;
// the model and its animation are the rig's (character/CharacterRig.hpp), which a kind may go without.

#include "object_fps_pvp/character/MonsterModelFile.hpp"
#include "object_fps_pvp/data/Refusal.hpp"
#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/sim/BodySize.hpp"
#include "object_fps_pvp/sim/CharacterStats.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/MeleeAttack.hpp"
#include "object_fps_pvp/sim/Moods.hpp"
#include "object_fps_pvp/sim/MovementAbility.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace object_fps_pvp::character {

namespace Math = GYO::Engine::Math;

struct CharacterRig;
struct MonsterRig;

// A hit shape of a kind of character (hitbox.json): the part it is of, and where it hangs. radius and half are in world
// units.
struct HitShapeDefinition final {
    // On the bones: a ball on one node (from), or a capsule between two, or along one (from and to the same).
    struct Bones final {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
    };
    enum class Kind : std::uint8_t { Ball, Capsule, Box };

    sim::HitPart part = sim::HitPart::None;
    Kind kind = Kind::Ball;
    // nullopt: on the entity itself, its offsets in world units from where it stands, turned with it.
    std::optional<Bones> bones;
    // A ball's or a box's middle; a capsule's two ends. On the bones: in the space of from, and offsetTo of to.
    Math::Vec3 offset{};
    Math::Vec3 offsetTo{};
    Math::Vec3 half{};
    float radius = 0.0F;
};

// An upright capsule on the entity's own axis, in world units from where it stands: a turn of the entity leaves it as it
// is.
struct UprightCapsule final {
    // The ends of its middle line.
    float bottom = 0.0F;
    float top = 0.0F;
    float radius = 0.0F;
};

// One around all of the shapes, boxes on the entity (at least one), wherever the entity stands and faces: a ray that
// misses it meets none of them (monster-body declaration 4.3). A little wider than they are, so that no rounding of a
// placed shape reaches past it.
[[nodiscard]] UprightCapsule EnclosingCapsule(const std::vector<HitShapeDefinition>& boxes);

// A kind's hit shapes as hitbox.json gives them.
struct HitShapes final {
    std::vector<HitShapeDefinition> shapes;
    // For its model (model_shapes; nullopt: not written). Balls and capsules.
    std::optional<std::vector<HitShapeDefinition>> modelShapes;
    // The shape the name over the head hangs from (nullopt: a kind without a name).
    std::optional<std::size_t> label;
};

// Reads a hitbox.json (version 4) for a kind of these parts: { shapes: [...], model_shapes?: [...], label_part? }, the second
// list what a monster is struck on when it has its model, the first when it is blocks. A shape: { part, kind } and
// for a "sphere" { offset, radius, bone? }, for a "capsule" { from, to, offset?, offset_to?, radius } on bones (an offset
// in its bone's space; left out: at the bone) or { offset, offset_to, radius } on the entity, for a "box" { offset, half }
// on the entity. label_part: the part whose first shape the name hangs from. node: the node of a bone's name (nullopt:
// none of that name, as every name for a kind without a skeleton).
// nullopt with error: another version; a member missing or unknown; a part not in parts, or a part no shape of a list is of
// (a shot could never strike it); a bone node does not find; a radius or a half extent not positive; a box in model_shapes.
[[nodiscard]] std::optional<HitShapes> ParseHitShapes(std::string_view text, const sim::BodyParts& parts,
                                                      const std::function<std::optional<std::uint32_t>(std::string_view)>& node,
                                                      std::string& error);

// Where the health of a monster of a kind shows (character.json's health_bar).
enum class HealthBar : std::uint8_t {
    // Over its head, while somebody is engaged with it.
    Overhead,
    // On the screen, with its name, to those in its area (world::Area).
    Screen,
};

struct CharacterDefinition final {
    // Its folder under characters/.
    std::string name;
    // The body it plays with (character.json's body): collision, shots, the camera, and its model's scale.
    sim::BodySize bodySize;
    // What its legs can do (character.json's movement): the speeds, the jump and the step, under the world's gravity. nullopt: it
    // does not move.
    std::optional<sim::MovementAbility> movementAbility;
    // Its base values and its parts (character.json's health) and its equipment slots, in order (character.json's
    // equipment_slots).
    sim::CharacterStats stats;
    sim::BodyParts parts;
    std::vector<sim::EquipmentSlot> equipmentSlots;
    // The blows it deals with its own body (character.json's attacks; none: it deals none).
    std::vector<sim::MeleeAttack> attacks;
    // The moods its brain may say it is in, by name (character.json's moods; sim/Moods.hpp).
    std::vector<std::string> moods;
    // The weapon it fights with when its hand holds no item (character.json's default_weapon: a weapon file, relative
    // to weapons/ as the weapon table names it; the table resolves it, world::LoadGameContent; empty: none). It is no
    // item: no entity, no slot.
    std::string defaultWeapon;
    // How long its body stays once it is dead (character.json's remains_seconds; nullopt: the players' kind, whose dead
    // wait for their respawn).
    std::optional<double> remainsSeconds;
    // The part whose box stands in the way of bodies and of hands that reach, not of shots (character.json's solid_part;
    // None: it stops nobody). It has one shape, and the kind does not move.
    sim::HitPart solidPart = sim::HitPart::None;
    HealthBar healthBar = HealthBar::Overhead;
    // What it is called where its health shows on the screen (character.json's name; nullopt: none written). The picture's.
    std::optional<sim::ItemLine> shownName;
    // How many numbered slots its corpse has (character.json's corpse_slots; 0: none, its corpse's are its equipment
    // slots). Of the kind, not of what a monster drops: a Client is told the kind of a corpse and nothing more of it.
    std::uint32_t corpseSlots = 0;
    // What its corpse is called (character.json's corpse_name; nullopt: none written). The picture's: no rule reads it.
    std::optional<sim::ItemLine> corpseName;
    // Without a model: the color of each part's shapes, in the parts' order (sim::ParseBlockColors). Empty: it has one.
    std::vector<Math::Vec3> blocks;
    std::vector<HitShapeDefinition> hitShapes;
    // Around the hit shapes (EnclosingCapsule). nullopt: a kind with a model, whose pose moves them.
    std::optional<UprightCapsule> enclosing;
    // The hit shape the name over its head hangs from (HitShapes::label).
    std::optional<std::size_t> labelShape;
    // The players' kind: its model and what animates it (nullptr: a monster's, whose hitShapes all hang on the entity).
    std::shared_ptr<const CharacterRig> rig;
    // A monster's: the model its file names (character.json's model; nullopt: none), and the kind on it. nullptr: it is drawn
    // and struck as blocks, for its file names none or its clips are private and this build has none of those.
    std::optional<std::string> model;
    std::shared_ptr<const MonsterRig> monster;
};

// The lines its file says, to those of the content. What is wrong: one has another text already.
[[nodiscard]] std::optional<data::Refusal> AddLines(sim::LineTexts& lines, const CharacterDefinition& kind);

// The shape of its solid part (nullptr: none).
[[nodiscard]] const HitShapeDefinition* SolidShape(const CharacterDefinition& kind) noexcept;

// How soon a dead body may be gone: a Client marks a kill by the dead one's state, which it must have seen
// (monster-body declaration 4.4).
inline constexpr double kLeastRemainsSeconds = 0.5;

// Reads a character.json (version 19) but for its model and its sounds (present::ParseMonsterCues'): all of a
// CharacterDefinition save its name, its hit shapes and its rig. player: whether it is the kind the players play. nullopt with refusal: another version; the body, the movement
// (absent: it does not move), the attacks (absent: it has none) or the health not read (sim::ParseBodySize,
// ParseMovementAbility, ParseAttacks, ParseHealth), nor its moods (sim::ParseMoods); some of the members of a model (model_asset_id,
// animation_profile_asset_id, bone_masks_asset_id) without the others; blocks with a model, or neither
// (sim::ParseBlockColors); for the players' kind, blocks, remains_seconds, attacks or moods, no equipment slots or no default
// weapon; for another, no remains_seconds or one under kLeastRemainsSeconds; corpse_slots not of 1 to
// sim::kMaxNumberedSlots, or of a kind with equipment slots (which are its corpse's); a corpse_name that is no line and
// text (as an item's name), or none for a kind whose corpse has slots; a solid_part of a kind that moves or has a model,
// that is none of its parts, or that an attack moves; a health_bar of the players' kind, or neither overhead nor screen;
// a name that is no line and text, or none for a kind whose health shows on the screen; sounds of the players' kind; a
// model of the players' kind, or with a solid_part or an attack that moves or exposes a part (a pose moves the parts).
[[nodiscard]] std::optional<CharacterDefinition> ParseCharacter(std::string_view text, bool player, data::Refusal& refusal);
// ... with error: the refusal's detail.
[[nodiscard]] std::optional<CharacterDefinition> ParseCharacter(std::string_view text, bool player, std::string& error);

// The kinds of character of the game (characters/characters.json, sim::ParseCharacterList), each by its place in the list.
struct CharacterTable final {
    std::vector<CharacterDefinition> kinds;
    // Which of them the players play.
    std::uint8_t player = 0;

    // The kind of a number. One the table does not have -- a Client meets it before it leaves a Match of other content --
    // is a kind of no parts and no shapes.
    [[nodiscard]] const CharacterDefinition& Of(std::size_t kind) const;
    [[nodiscard]] const CharacterDefinition& Player() const { return Of(player); }
};

// The models a monster's file may name, read (ParseMonsterModel), and what becomes of those whose clips are private.
struct MonsterModels final {
    // Their clips are not there, and their kinds are blocks: they are not read,
    struct Skipped final {};
    // or as far as they can be without them, for who asks whether the content is right (LoadMonsterBody).
    struct WithoutClips final {};
    // Read as the others. pack: the private animations' own content root, where a build has not put them in the content.
    struct Whole final {
        std::optional<std::string> pack{};
    };
    std::span<const MonsterModelFile> files{};
    std::variant<Skipped, WithoutClips, Whole> privates{};
};
// Reads every kind of the list under root (the game's asset directory), with how a kind with a model holds each of the
// weapons (LoadCharacterRig), and every model of monsters, whether or not one has it (LoadMonsterModel). nullopt with refusal, of a model (two of one id, or an attack that no kind with it has, when any has it), of the content's catalog (an id the pack has too), of the list, a weapon or a kind's folder: a character.json
// (ParseCharacter), a rig or a hitbox.json not read, a kind without a model with a shape that is not a box (only boxes are
// drawn), or a solid_part that is not one shape.
[[nodiscard]] std::optional<CharacterTable> LoadCharacters(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons,
                                                           const MonsterModels& models, data::FileRefusal& refusal);
// ... with error: the refusal's path under root, and its detail.
[[nodiscard]] std::optional<CharacterTable> LoadCharacters(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons,
                                                           std::string& error, const MonsterModels& models = {});

} // namespace object_fps_pvp::character
