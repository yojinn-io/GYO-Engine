#pragma once

#include <initializer_list>
#include <string>
#include <utility>

namespace object_fps_pvp::test {

// The version of character.json these tests write. One place, so that a new version is not a change of every test that
// writes a character; the ones about an older version say its number themselves.
inline std::string CharacterVersion() { return "20"; }
// How a character.json of that version begins: the caller writes the other members and the closing brace.
inline std::string CharacterHead() { return R"({"version": )" + CharacterVersion() + ","; }
// The same of hitbox.json.
inline std::string HitboxVersion() { return "3"; }
inline std::string HitboxHead() { return R"({"version": )" + HitboxVersion() + ","; }
// The members that say which character it is, and that its hit shapes are next to it.
inline std::string CharacterNames(const std::string& id) { return R"("id": ")" + id + R"(", "hitbox": ")" + id + R"(/hitbox.json", )"; }

// A character.json of the members given ("" : none; a comma between two) and the least of those that every one has and
// these leave out: for a test of one member, whatever else a file must say. It has a model, so its parts have no color.
inline std::string CharacterWith(const std::string& members, const bool player = false, const std::string& without = {}) {
    std::string text = CharacterHead() + CharacterNames("beast") +
                       R"("model_asset_id": "m", "animation_profile_asset_id": "p", "bone_masks_asset_id": "b")";
    const auto add = [&](const std::initializer_list<std::pair<const char*, const char*>> all) {
        for (const auto& [name, value] : all) {
            if (name != without && members.find("\"" + std::string(name) + "\": ") == std::string::npos) text += ", \"" + std::string(name) + "\": " + value;
        }
    };
    add({{"body", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6})"}, {"health", R"({"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000}]})"}});
    if (player) {
        add({{"movement", R"({"mode": "walk", "movement_speed": 3})"}, {"equipment_slots", "[]"}, {"default_weapon", R"("fists/weapon.json")"}});
    } else {
        add({{"remains_seconds", "1"}});
    }
    return text + (members.empty() ? "" : ", ") + members + "}";
}

// The same without one of the least there is.
inline std::string CharacterWithout(const std::string& member, const bool player = false) { return CharacterWith({}, player, member); }

} // namespace object_fps_pvp::test
