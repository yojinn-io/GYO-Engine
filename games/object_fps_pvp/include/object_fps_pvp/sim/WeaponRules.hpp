#pragma once

// The weapons (inventory-i1 declaration 2): the game's weapon table, weapons/weapons.json (version 1: the weapon files,
// paths relative to weapons/, in order), and each weapon's file, weapons/<w>/weapon.json (version 3):
//
//   { "version": 3,
//     "rules": { "shot_damage": 25, "maximum_shot_damage": 50, "shot_range": 100, "noise_metres": 15,
//                "cooldown_seconds": 0.1666..., "hide_seconds": 0.367, "draw_seconds": 0.833, "automatic": false,
//                "magazine": { "capacity": 12, "reload_seconds": 1.5, "caliber": "nail" } },
//     "third_person": { "hold": "pistol", "rules": "<catalog id>", "shot_seconds": 0.1666667 },
//     "viewmodel": "viewmodel/....json", "world": "world/character.json" }
//
// rules holds what every weapon has (noise_metres: how far a shot is heard, walls or not; hide_seconds and draw_seconds:
// how long putting it away and taking it out take when the player changes weapons; automatic: whether holding the
// trigger keeps firing on its cooldown); its magazine, what a weapon that uses a magazine has (none: the weapon uses no
// ammunition and cannot reload, as fists). Every value is a base value: the rules act with the final values
// (world/FinalStats.hpp). third_person (optional) is how the character's body holds it (ThirdPersonHold); both ends read
// it, since the body's pose places the hit shapes. viewmodel and world are the first- and third-person definitions,
// relative to the weapon's folder (world optional: none, nothing is drawn in the third person's hand); only a Client
// reads them.

#include "object_fps_pvp/data/Refusal.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

// A weapon's magazine: how many rounds, how long a reload takes, and the ammunition it takes (an item's ammo caliber).
struct MagazineRules final {
    std::uint32_t capacity = 0;
    double reloadSeconds = 0.0;
    std::string caliber;
    friend bool operator==(const MagazineRules&, const MagazineRules&) = default;
};

// A weapon's rules. Damage in milli-points; durations in seconds (sim::TicksFor turns them into steps).
struct WeaponRules final {
    std::uint32_t shotDamage = 0;
    std::uint32_t maximumShotDamage = 0;
    float shotRange = 0.0F;
    // How far a shot of it is heard (0: by nobody). Who hears it is the listener's own (sim::Brain::hearing).
    float noiseMetres = 0.0F;
    double cooldownSeconds = 0.0;
    // Changing weapons (weapon-switch declaration 4.2): this one is put away over hideSeconds, the next taken out
    // over its drawSeconds.
    double hideSeconds = 0.0;
    double drawSeconds = 0.0;
    // Held fire keeps firing on the cooldown (else one shot per press).
    bool automatic = false;
    // None: it uses no ammunition and cannot reload.
    std::optional<MagazineRules> magazine;
    friend bool operator==(const WeaponRules&, const WeaponRules&) = default;
};

// How the character's body holds a weapon (weapon.json's third_person): its hold, a value of the character's profile's
// equipment dimension, whose rules play it (character/CharacterRig.hpp); its own rules, the catalog id of an animation
// rules document the character joins for this weapon alone (none: the hold's rules only); and its shot's span (none:
// the presentation's shot_seconds).
struct ThirdPersonHold final {
    std::string hold;
    std::optional<std::string> rules;
    std::optional<double> shotSeconds;
    friend bool operator==(const ThirdPersonHold&, const ThirdPersonHold&) = default;
};

// One installed weapon: its file (relative to weapons/, the table's entry), its rules, and its first- and third-person
// definitions (relative to its folder).
struct WeaponDefinition final {
    std::string path;
    WeaponRules rules;
    std::optional<ThirdPersonHold> thirdPerson;
    std::string viewmodel;
    std::optional<std::string> world;
    friend bool operator==(const WeaponDefinition&, const WeaponDefinition&) = default;
};

// The longest caliber, in bytes.
inline constexpr std::size_t kMaxCaliberBytes = 32;

// Reads weapons/weapons.json. nullopt with error: not version 1, an entry that is not a path inside the content, an
// entry twice, or no weapon.
[[nodiscard]] std::optional<std::vector<std::string>> ParseWeaponList(std::string_view text, std::string& error);

// Reads a weapon file (path left empty: the table's entry is the caller's). What each member may be is its fields' table's
// (WeaponRules.cpp), which the level editor is told of; which holds there are is the character's
// (character/CharacterRig.hpp). nullopt with error: the first member that is not that. One no weapon has is
// passed by, but in third_person.
[[nodiscard]] std::optional<WeaponDefinition> ParseWeapon(std::string_view text, std::string& error);
// ... with refusal saying which member.
[[nodiscard]] std::optional<WeaponDefinition> ParseWeapon(std::string_view text, data::Refusal& refusal);

} // namespace object_fps_pvp::sim
