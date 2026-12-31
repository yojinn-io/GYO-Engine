#pragma once

// The kinds of character (monster-body declaration 3.1, 3.2): what each is by its files, a character.json
// and the hitbox.json it names, and the table of them (characters/characters.json). What every kind has is here, with no model needed;
// the model and its animation are the rig's (character/CharacterRig.hpp), which a kind may go without.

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
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::character {

namespace Math = GYO::Engine::Math;

struct CharacterRig;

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
    // The shape the name over the head hangs from (nullopt: a kind without a name).
    std::optional<std::size_t> label;
};

// Reads a hitbox.json (version 2) for a kind of these parts: { shapes: [...], label_part? }. A shape: { part, kind } and
// for a "sphere" { offset, radius, bone? }, for a "capsule" { from, to, offset?, offset_to?, radius } on bones (an offset
// in its bone's space; left out: at the bone) or { offset, offset_to, radius } on the entity, for a "box" { offset, half }
// on the entity. label_part: the part whose first shape the name hangs from. node: the node of a bone's name (nullopt:
// none of that name, as every name for a kind without a skeleton).
// nullopt with error: another version; a member missing or unknown; a part not in parts, or a part no shape is of (a
// shot could never strike it); a bone node does not find; a radius or a half extent not positive.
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
    // Its id: what every other file calls it.
    std::string name;
    // Its character.json, under characters/ ("hooded_spirit/character.json").
    std::string file;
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
    // Without a model: the color of each part's shapes, in the parts' order. Empty: it has one.
    std::vector<Math::Vec3> blocks;
    std::vector<HitShapeDefinition> hitShapes;
    // Around the hit shapes (EnclosingCapsule). nullopt: a kind with a model, whose pose moves them.
    std::optional<UprightCapsule> enclosing;
    // The hit shape the name over its head hangs from (HitShapes::label).
    std::optional<std::size_t> labelShape;
    // Its model and what animates it (nullptr: a kind without a model, whose shapes all hang on the entity).
    std::shared_ptr<const CharacterRig> rig;
};

// The lines its file says, to those of the content. What is wrong: one has another text already.
[[nodiscard]] std::optional<data::Refusal> AddLines(sim::LineTexts& lines, const CharacterDefinition& kind);

// The shape of its solid part (nullptr: none).
[[nodiscard]] const HitShapeDefinition* SolidShape(const CharacterDefinition& kind) noexcept;

// The folder of its file, under the content's root ("characters/hooded_spirit/"): what else it has is there.
[[nodiscard]] std::string FolderOf(const CharacterDefinition& kind);

// Reads a character.json (version 18): all of a CharacterDefinition save its file, its hit shapes and its rig. Its fields are
// in one table (sim/CharacterFile.cpp), which says what each may be. player: whether it is the kind the players play.
// nullopt with refusal: what the table does not take, and besides: some of the members of a model (model_asset_id,
// animation_profile_asset_id, bone_masks_asset_id, animation_binding) without the others; a part's color with a model, or a
// part without one and no model; for the players' kind, no model, movement, equipment slots or default weapon, a step height
// or a turn, attacks, moods, sounds, remains_seconds or a health_bar; for another, no remains_seconds, or a movement without
// its turn; corpse_slots of a kind with equipment slots (which are its corpse's); no corpse_name for a kind whose corpse has
// slots, no name for one whose health shows on the screen; an attack that names a part the character has not; a solid_part of
// a kind that moves or has a model, that is none of its parts, or that an attack moves.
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

// A file's text, by its path from the content's root; nullopt with why there is none.
using FileText = std::function<std::optional<std::string>(const std::string& path, std::string& why)>;
// Reads every kind of the list (its file, and what that says of its hit shapes, from text), with how a kind with a model
// holds each of the weapons (LoadCharacterRig, from root, the game's asset directory). nullopt with refusal: of the list,
// none of the id the players play; of a weapon, that it does not go with the players' kind; of a kind's folder, a rig not
// read; of a hitbox.json, that it does not read; of a character.json, what ParseCharacter refuses, the id of one before it,
// a part no shape is of or a shape of no part of it, a shape that is not a box of a kind without a model (only boxes are
// drawn), or a solid_part that is not one shape.
[[nodiscard]] std::optional<CharacterTable> LoadCharacters(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons,
                                                           const FileText& text, data::FileRefusal& refusal);
// ... with the files as they are under root; error: the refusal's path under root, and its detail.
[[nodiscard]] std::optional<CharacterTable> LoadCharacters(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons,
                                                           std::string& error);

} // namespace object_fps_pvp::character
