#include "object_fps_pvp/world/MonsterSpawns.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/Loot.hpp"
#include "world/ContentText.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::world {

namespace {

MonsterLoot ReadLoot(const GYO::Engine::Json::Value& value, const character::CharacterDefinition& kind, const std::span<const LootTable> tables) {
    const auto json = data::AsObject(value, "loot");
    data::OnlyMembers(json, {"table", "to", "seconds"}, "loot");
    MonsterLoot loot;
    const std::string id = data::String(data::Member(json, "table"), "loot.table");
    const auto table = FindLootTable(tables, id);
    if (!table) throw std::runtime_error("loot.table '" + id + "' is not in loot/loot.json");
    loot.table = *table;
    if (data::HasMember(json, "to")) {
        const std::string to = data::String(data::Member(json, "to"), "loot.to");
        if (to != "corpse" && to != "ground") throw std::runtime_error("loot.to '" + to + "' is neither corpse nor ground");
        loot.to = to == "corpse" ? LootPlace::Corpse : LootPlace::Ground;
    }
    if (data::HasMember(json, "seconds")) loot.seconds = data::PositiveSeconds(data::Member(json, "seconds"), "loot.seconds");
    if (loot.to == LootPlace::Corpse) {
        if (kind.corpseSlots == 0) throw std::runtime_error("loot goes to a corpse, and character '" + kind.name + "' has no corpse_slots");
        if (const std::uint32_t most = tables[loot.table].maxItems; most > kind.corpseSlots) {
            throw std::runtime_error("loot.table '" + id + "' can give " + std::to_string(most) + " items, the corpse of character '" + kind.name +
                                     "' has " + std::to_string(kind.corpseSlots) + " slots");
        }
    }
    return loot;
}

} // namespace

std::optional<MonsterSpawn> ParseMonsterSpawn(const std::string_view text, const character::CharacterTable& characters,
                                              const std::span<const sim::Brain> brains, const std::span<const LootTable> loot, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the spawn");
        data::OnlyMembers(json, {"version", "id", "character", "brain", "loot"}, "the spawn");
        if (data::Integer(data::Member(json, "version"), "version") != 3) throw std::runtime_error("unsupported version");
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
        if (data::HasMember(json, "brain")) {
            const std::string id = data::String(data::Member(json, "brain"), "brain");
            const auto brain = std::find_if(brains.begin(), brains.end(), [&](const sim::Brain& one) { return one.id == id; });
            if (brain == brains.end()) throw std::runtime_error("brain '" + id + "' is not in brains/brains.json");
            if (sim::Moves(*brain) && !kind->movementAbility) {
                throw std::runtime_error("brain '" + id + "' goes and turns, and character '" + name + "' has no movement");
            }
            for (const std::string& attack : sim::AttacksOf(*brain)) {
                if (std::none_of(kind->attacks.begin(), kind->attacks.end(), [&](const sim::MeleeAttack& one) { return one.name == attack; })) {
                    throw std::runtime_error("brain '" + id + "' names the attack '" + attack + "', and character '" + name + "' has none of that name");
                }
            }
            spawn.brain = static_cast<std::uint32_t>(brain - brains.begin());
        }
        if (data::HasMember(json, "loot")) spawn.loot = ReadLoot(data::Member(json, "loot"), *kind, loot);
        return spawn;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<std::vector<MonsterSpawn>> LoadMonsterSpawns(const std::string& root, const character::CharacterTable& characters,
                                                           const std::span<const sim::Brain> brains, const std::span<const LootTable> loot,
                                                           std::string& error) {
    std::vector<MonsterSpawn> spawns;
    const auto take = [&](const std::string_view text, std::string& wrong) {
        auto spawn = ParseMonsterSpawn(text, characters, brains, loot, wrong);
        if (!spawn) return false;
        if (std::any_of(spawns.begin(), spawns.end(), [&](const MonsterSpawn& before) { return before.id == spawn->id; })) {
            wrong = "another spawn has the id '" + spawn->id + "'";
            return false;
        }
        spawns.push_back(std::move(*spawn));
        return true;
    };
    if (!ReadListed({root + "/spawns/", "spawns.json", "spawns", "spawn", "a spawn file"}, take, error)) return std::nullopt;
    return spawns;
}

} // namespace object_fps_pvp::world
