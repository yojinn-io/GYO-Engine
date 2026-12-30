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

std::vector<std::string> MonsterSoundProblems(const character::CharacterTable& characters, const PresentationContent& presentation) {
    std::vector<std::string> problems;
    for (const character::CharacterDefinition& kind : characters.kinds) {
        const auto cues = presentation.monsterCues.find(kind.name);
        if (cues == presentation.monsterCues.end()) continue;
        for (const auto& [name, attack] : cues->second.attacks) {
            if (std::none_of(kind.attacks.begin(), kind.attacks.end(), [&](const sim::MeleeAttack& one) { return one.name == name; })) {
                problems.push_back("characters/" + kind.name + "/character.json has the sounds of the attack " + name + ", which it has not");
            }
        }
        for (const auto& [name, mood] : cues->second.moods) {
            if (sim::MoodNumber(kind.moods, name) == 0) {
                problems.push_back("characters/" + kind.name + "/character.json has the sounds of the mood " + name + ", which it has not");
            }
        }
    }
    return problems;
}

} // namespace object_fps_pvp::client
