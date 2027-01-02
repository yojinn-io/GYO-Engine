#pragma once

// The file of a monster's model (monster_models/<id>.json; pvp-monster-model declaration 3.1).

#include "object_fps_pvp/data/Refusal.hpp"
#include "object_fps_pvp/sim/ClipTable.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::character {

// The file, as it is written; its models, clips and events by their catalog ids and names.
struct MonsterModelFile final {
    struct Attack final {
        // The attack's name in the character.json of the monsters.
        std::string attack;
        std::string model;
        std::string clip;
    };
    std::string id;
    std::string model;
    // A gyo.anim_events file: the "hit" of an attack's clip is when it strikes.
    std::optional<std::string> events;
    // Whether its clips are private animations: a build without those has none of this model (its monsters are blocks).
    std::optional<bool> isPrivate;
    // The two bones that touch the ground. nullopt: it has no feet, and walks at its clip's own speed.
    std::optional<std::vector<std::string>> feet;
    // How long one of its moves turns into another.
    float fadeSeconds = 0.0F;
    sim::ClipRef stand;
    std::optional<sim::ClipRef> walk;
    // With a walk and feet only. nullopt: it walks however fast it goes.
    std::optional<sim::ClipRef> run;
    std::optional<sim::ClipRef> hurt;
    std::optional<sim::ClipRef> fall;
    std::optional<std::vector<Attack>> attacks;
    // Where it is, from the content's root (its reader's to say).
    std::string path;
};
[[nodiscard]] std::optional<MonsterModelFile> ParseMonsterModel(std::string_view text, data::Refusal& refusal);

} // namespace object_fps_pvp::character
