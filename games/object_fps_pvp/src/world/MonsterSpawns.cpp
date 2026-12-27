#include "object_fps_pvp/world/MonsterSpawns.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "world/ContentText.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::world {

std::optional<MonsterSpawn> ParseMonsterSpawn(const std::string_view text, const character::CharacterTable& characters, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the spawn");
        data::OnlyMembers(json, {"version", "id", "character"}, "the spawn");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        MonsterSpawn spawn;
        spawn.id = data::String(data::Member(json, "id"), "id");
        if (spawn.id.empty() || spawn.id.size() > sim::kMaxContentIdBytes) {
            throw std::runtime_error("id is not of 1 to " + std::to_string(sim::kMaxContentIdBytes) + " bytes");
        }
        const std::string name = data::String(data::Member(json, "character"), "character");
        const auto kind = std::find_if(characters.kinds.begin(), characters.kinds.end(), [&](const auto& one) { return one.name == name; });
        if (kind == characters.kinds.end()) throw std::runtime_error("character '" + name + "' is not in characters/characters.json");
        spawn.character = static_cast<std::uint8_t>(kind - characters.kinds.begin());
        if (spawn.character == characters.player) throw std::runtime_error("character '" + name + "' is the players'");
        if (kind->rig) throw std::runtime_error("character '" + name + "' has a model: a monster is not posed yet, only one drawn as blocks comes");
        if (kind->movementAbility) throw std::runtime_error("character '" + name + "' has a movement: nothing moves a monster yet");
        return spawn;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<std::vector<MonsterSpawn>> LoadMonsterSpawns(const std::string& root, const character::CharacterTable& characters, std::string& error) {
    GYO::Engine::IO::FS::NativeFileSystem fs;
    const std::string folder = root + "/spawns/";
    const auto list = ReadContentText(fs, folder + "spawns.json", error);
    if (!list) return std::nullopt;
    std::vector<std::string> files;
    try {
        files = data::ParseFileList(*list, "spawns", "spawn", "a spawn file");
    } catch (const std::exception& exception) {
        error = folder + "spawns.json: " + exception.what();
        return std::nullopt;
    }
    std::vector<MonsterSpawn> spawns;
    for (const std::string& file : files) {
        const auto text = ReadContentText(fs, folder + file, error);
        if (!text) return std::nullopt;
        auto spawn = ParseMonsterSpawn(*text, characters, error);
        if (!spawn) {
            error = folder + file + ": " + error;
            return std::nullopt;
        }
        if (std::any_of(spawns.begin(), spawns.end(), [&](const MonsterSpawn& before) { return before.id == spawn->id; })) {
            error = folder + file + ": another spawn has the id '" + spawn->id + "'";
            return std::nullopt;
        }
        spawns.push_back(std::move(*spawn));
    }
    return spawns;
}

} // namespace object_fps_pvp::world
