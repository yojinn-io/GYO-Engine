#pragma once

// A character.json (version 21) as it is written, read by the one table of its fields (tools-data-characters declaration
// 3.3). Whoever wants a part of it takes it from the whole: character::ParseCharacter what the play reads,
// present::ParseMonsterCues what it sounds like. So what this table refuses, both refuse; what each checks beyond it (the
// parts' names, the groups of the sounds) is its own.

#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/sim/BodySize.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/MovementAbility.hpp"

#include "data/FieldTable.hpp"
#include "sim/AttackFields.hpp"
#include "sim/CueFields.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

struct BodyFields final {
    float height = 0.0F;
    float radius = 0.0F;
    float eyeHeight = 0.0F;
    // Both or neither: a body that does not crouch.
    std::optional<float> crouchHeight, crouchEyeHeight;
    // Only with them: not written, it walks crouched with its eye where it is still.
    std::optional<float> crouchWalkEyeHeight;
};
enum class MovementMode : std::uint8_t { Walk };
// What is not written it cannot do.
struct MovementFields final {
    MovementMode mode = MovementMode::Walk;
    float movementSpeed = 0.0F;
    std::optional<float> crouchSpeedScale, jumpSpeed, sprintSpeedScale, stepHeight, turnDegreesPerSecond;
};
struct PartFields final {
    std::string name;
    std::uint32_t permille = 0;
    std::optional<std::uint32_t> rank;
    std::optional<bool> blocks, critical;
    std::optional<std::uint32_t> maximumHp;
    std::optional<bool> lethal;
    // What its shapes are drawn in, of a character without a model.
    std::optional<GYO::Engine::Math::Vec3> color;
};
struct HealthFields final {
    std::uint32_t maximumHp = 0;
    std::vector<PartFields> parts;
};
struct EnterFields final {
    CueFields cue;
    std::optional<double> quietSeconds;
};
struct AgainFields final {
    CueFields cue;
    double seconds = 0.0;
    std::optional<double> toSeconds;
};
struct MoodFields final {
    std::string name;
    std::optional<EnterFields> enter;
    std::optional<AgainFields> again;
};
struct FootstepFields final {
    CueFields cue;
    float strideMetres = 0.0F;
};
struct SoundFields final {
    std::optional<FootstepFields> footsteps;
    std::optional<CueFields> falls;
};
// A member that is only seen to be there: what it says is character::LoadCharacterRig's.
struct OfTheRig final {};

struct CharacterFile final {
    std::string id;
    std::optional<ItemLine> name;
    std::string hitbox;
    std::optional<OfTheRig> model, animationProfile, boneMasks;
    BodyFields body;
    std::optional<MovementFields> movement;
    HealthFields health;
    std::optional<std::string> defaultWeapon;
    std::optional<std::vector<EquipmentSlot>> equipmentSlots;
    std::optional<std::vector<AttackFields>> attacks;
    std::optional<std::vector<MoodFields>> moods;
    std::optional<SoundFields> sounds;
    std::optional<double> remainsSeconds;
    std::optional<std::uint32_t> corpseSlots;
    std::optional<ItemLine> corpseName;
    std::optional<std::string> solidPart;
    // Whether its health shows on the screen, not over its head.
    std::optional<bool> healthOnScreen;
};

// Throws data::FieldRefused of the first member that is wrong whosever character it is; what the players' character and
// another may not say is character::ParseCharacter's.
[[nodiscard]] CharacterFile ReadCharacterFile(std::string_view text);

[[nodiscard]] BodySize BodyOf(const BodyFields& read);
[[nodiscard]] MovementAbility AbilityOf(const MovementFields& read);
[[nodiscard]] BodyParts PartsOf(const std::vector<PartFields>& read);

} // namespace object_fps_pvp::sim
