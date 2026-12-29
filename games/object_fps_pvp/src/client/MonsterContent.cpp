#include "object_fps_pvp/client/MonsterContent.hpp"

#include <algorithm>

namespace object_fps_pvp::client {

std::vector<std::string> LeftOutMonsterLines(const character::CharacterTable& characters, const present::UiLines& lines) {
    std::vector<std::string> names;
    for (const character::CharacterDefinition& kind : characters.kinds) {
        if (kind.healthBar == character::HealthBar::Screen) names.push_back(kind.name);
    }
    return present::LeftOutMonsters(lines, names);
}

std::vector<std::string> MonsterSoundProblems(const character::CharacterTable& characters, const present::SoundSettings& settings) {
    std::vector<std::string> problems;
    for (const auto& [name, monster] : settings.monsters) {
        const auto kind = std::find_if(characters.kinds.begin(), characters.kinds.end(), [&](const auto& one) { return one.name == name; });
        if (kind == characters.kinds.end()) {
            problems.push_back("has the sounds of the character " + name + ", which the game has not");
            continue;
        }
        for (const auto& [attackName, attack] : monster.attacks) {
            if (std::none_of(kind->attacks.begin(), kind->attacks.end(), [&](const sim::MeleeAttack& one) { return one.name == attackName; })) {
                problems.push_back("has the sounds of the attack " + attackName + ", which the character " + name + " has not");
            }
        }
    }
    return problems;
}

} // namespace object_fps_pvp::client
