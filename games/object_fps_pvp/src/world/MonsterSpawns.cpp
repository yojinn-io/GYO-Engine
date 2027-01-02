#include "object_fps_pvp/world/MonsterSpawns.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/Loot.hpp"
#include "world/ContentLists.hpp"
#include "world/ContentReading.hpp"
#include "world/Records.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::world {

namespace {

// What a spawn's file may name; before: the spawns listed before it.
struct SpawnFileTables final {
    const character::CharacterTable& characters;
    std::span<const sim::Brain> brains;
    std::span<const LootTable> loot;
    std::span<const UnreadRecord> unreadLoot;
    std::span<const MonsterSpawn> before;
};
template <typename Fields>
using Table = data::FieldTable<Fields, SpawnFileTables>;

struct LootFields final {
    std::uint32_t table = 0;
    std::optional<LootPlace> to{};
    std::optional<double> seconds{};
};
struct SpawnFields final {
    std::string id;
    std::uint8_t character = 0;
    std::optional<std::uint32_t> brain{};
    std::optional<LootFields> loot{};
};

std::uint8_t ReadCharacter(const data::Json::Value& value, const std::string& at, const SpawnFileTables& tables) {
    const std::vector<character::CharacterDefinition>& kinds = tables.characters.kinds;
    const std::string name = data::String(value, at);
    const std::string called = at + " '" + name + "'";
    const auto kind = std::ranges::find(kinds, name, &character::CharacterDefinition::name);
    if (kind == kinds.end()) throw std::runtime_error(called + " is not in characters/characters.json");
    const auto place = static_cast<std::uint8_t>(kind - kinds.begin());
    if (place == tables.characters.player) {
        throw data::FieldRefused(at, called + " is the players'",
                                 data::Words{"プレイヤーのキャラクターは、モンスターに使えません", "The players' character cannot be a monster"});
    }
    if (kind->rig) {
        throw data::FieldRefused(at, called + " has a model made as the players': a monster's is its file's model",
                                 data::Words{"プレイヤーの形式のモデルのキャラクターは、モンスターに使えません", "A character with a model made as the players' cannot be a monster"});
    }
    return place;
}

std::uint32_t ReadBrain(const std::string& id, const std::string& at, const SpawnFileTables& tables) {
    const auto brain = std::ranges::find(tables.brains, id, &sim::Brain::id);
    if (brain == tables.brains.end()) throw std::runtime_error(at + " '" + id + "' is not in brains/brains.json");
    return static_cast<std::uint32_t>(brain - tables.brains.begin());
}

const Table<SpawnFields>& FileFields() {
    static const Table<SpawnFields> table = [] {
        const auto loot = Table<LootFields>()
                              .Reference("table", &LootFields::table, {"ドロップ表", "Loot table"}, LootTableList(),
                                         [](const std::string& id, const std::string& at, const SpawnFileTables& tables) {
                                             return LootTableNamed(tables.loot, tables.unreadLoot, id, at + " '" + id + "' is not in loot/loot.json");
                                         })
                              .Help({"倒したとき、この表を引いて、出る物を決めます", "Rolled as it dies, for what it leaves"})
                              .Choice("to", &LootFields::to, {"落とす場所", "Where"},
                                      {{"corpse", LootPlace::Corpse, {"死体", "Its corpse"}}, {"ground", LootPlace::Ground, {"足もとの地面", "The ground"}}})
                              .Help({"未入力なら、死体に残します", "If empty, in its corpse"})
                              .Number("seconds", &LootFields::seconds, {"消えるまでの時間", "Goes after"},
                                      {.range = {.above = 0.0}, .initial = 60.0, .unit = "s", .refusal = "is not a finite positive number"})
                              .Help({"未入力なら、対戦が終わるまで残ります。再出現するモンスターには必要です",
                                     "If empty, it stays until the match ends. A monster that comes again needs it"});
        return Table<SpawnFields>()
            .Version(3)
            .Id("id", &SpawnFields::id, {"ID", "Id"}, sim::kMaxContentIdBytes)
            .Raw("character", &SpawnFields::character, {"キャラクター", "Character"}, &ReadCharacter)
            .Help({"まだここでは変えられません。同じキャラクターのモンスターからコピーしてください",
                   "Not changed here yet: copy a monster of the character you want"})
            .Reference("brain", &SpawnFields::brain, {"行動", "Behaviour"}, sim::BrainFiles(), &ReadBrain)
            .Help({"未入力なら、立っているだけで何もしません", "If empty, it stands there and does nothing"})
            .Group("loot", &SpawnFields::loot, {"落とす物", "Leaves"}, loot)
            .Help({"未入力なら、何も残しません", "If empty, it leaves nothing"})
            .Rule("id", {"同じIDのモンスターがいます", "Another monster has this id"}, [](const SpawnFields& read, const SpawnFileTables& tables) {
                return std::ranges::find(tables.before, read.id, &MonsterSpawn::id) == tables.before.end()
                           ? std::nullopt
                           : std::optional("another spawn has the id '" + read.id + "'");
            });
    }();
    return table;
}

// What the character cannot do that the brain wants of it.
void CheckBrain(const sim::Brain& brain, const character::CharacterDefinition& kind) {
    const std::string called = "brain '" + brain.id + "'";
    if (sim::Moves(brain) && !kind.movementAbility) {
        throw data::FieldRefused("brain", called + " goes and turns, and character '" + kind.name + "' has no movement",
                                 data::Words{"このキャラクターは動けないので、この行動は使えません。別の行動を選んでください", "This character cannot move, so it cannot behave like this: take another behaviour"});
    }
    for (const std::string& attack : sim::AttacksOf(brain)) {
        if (std::ranges::find(kind.attacks, attack, &sim::MeleeAttack::name) != kind.attacks.end()) continue;
        throw data::FieldRefused("brain", called + " names the attack '" + attack + "', and character '" + kind.name + "' has none of that name",
                                 data::Words{"この行動は攻撃「" + attack + "」を使いますが、このキャラクターにはありません。別の行動を選んでください",
                                             "This behaviour uses the attack '" + attack + "', which this character does not have: take another behaviour"});
    }
    for (const std::string& mood : sim::MoodsOf(brain)) {
        if (sim::MoodNumber(kind.moods, mood) != 0) continue;
        throw data::FieldRefused("brain", called + " names the mood '" + mood + "', and character '" + kind.name + "' has none of that name",
                                 data::Words{"この行動は気分「" + mood + "」を使いますが、このキャラクターにはありません。別の行動を選んでください",
                                             "This behaviour uses the mood '" + mood + "', which this character does not have: take another behaviour"});
    }
}

// A corpse has room for all the table may give.
void CheckCorpse(const LootTable& table, const character::CharacterDefinition& kind) {
    if (kind.corpseSlots == 0) {
        throw data::FieldRefused("loot", "loot goes to a corpse, and character '" + kind.name + "' has no corpse_slots",
                                 data::Words{"このキャラクターの死体には物が入りません。「落とす場所」を「足もとの地面」にしてください",
                                             "Nothing goes into this character's corpse: let it leave them on the ground"});
    }
    if (table.maxItems <= kind.corpseSlots) return;
    const std::string most = std::to_string(table.maxItems);
    const std::string slots = std::to_string(kind.corpseSlots);
    throw data::FieldRefused("loot.table",
                             "loot.table '" + table.id + "' can give " + most + " items, the corpse of character '" + kind.name + "' has " + slots + " slots",
                             data::Words{"このドロップ表は一度に" + most + "個出ることがありますが、死体の枠は" + slots +
                                             "個です。別のドロップ表にするか、「落とす場所」を「足もとの地面」にしてください",
                                         "This table can give " + most + " items at once, and the corpse has " + slots +
                                             " slots: take another table, or let it leave them on the ground"});
}

std::optional<MonsterSpawn> ParseSpawn(const std::string_view text, const SpawnFileTables& named, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        const SpawnFields read = FileFields().Read(data::AsObject(document.Root(), "the spawn"), named, "the spawn");
        const character::CharacterDefinition& kind = named.characters.kinds[read.character];
        MonsterSpawn spawn{.id = read.id, .character = read.character, .brain = read.brain};
        if (read.loot) {
            spawn.loot = MonsterLoot{.table = read.loot->table, .seconds = read.loot->seconds};
            if (read.loot->to) spawn.loot->to = *read.loot->to;
        }
        if (spawn.brain) CheckBrain(named.brains[*spawn.brain], kind);
        if (spawn.loot && spawn.loot->to == LootPlace::Corpse) CheckCorpse(named.loot[spawn.loot->table], kind);
        return spawn;
    });
}

std::optional<std::vector<std::string>> ParseSpawnList(const std::string_view text, std::string& error) {
    data::Refusal refusal;
    auto files = data::ReadOrRefuse(refusal, [&] { return data::ParseFileList(text, "spawns", "spawn", "a spawn file"); });
    error = std::move(refusal.detail);
    return files;
}

} // namespace

data::RecordNote MonsterSpawnRecord() {
    return {.files = MonsterSpawnList(),
            .added = data::RecordNote::New{.file = "spawns/{id}.json", .type = "text", .id = "object_fps_pvp.spawn.{id}"},
            .id = "id",
            .fields = FileFields().Notes()};
}

std::optional<MonsterSpawn> ParseMonsterSpawn(const std::string_view text, const character::CharacterTable& characters,
                                              const std::span<const sim::Brain> brains, const std::span<const LootTable> loot, std::string& error) {
    data::Refusal refusal;
    auto spawn = ParseSpawn(text, {characters, brains, loot, {}, {}}, refusal);
    error = std::move(refusal.detail);
    return spawn;
}

MonsterSpawnsRead ReadMonsterSpawns(ContentReading& reading, const character::CharacterTable& characters, const std::span<const sim::Brain> brains,
                                    const std::span<const LootTable> loot, const std::span<const UnreadRecord> unreadLoot) {
    MonsterSpawnsRead read;
    const auto parse = [&](const std::string_view text, data::Refusal& refusal) {
        return ParseSpawn(text, {characters, brains, loot, unreadLoot, read.spawns}, refusal);
    };
    ReadEach(reading, MonsterSpawnList(), ParseSpawnList, parse, read.spawns, read.unread);
    return read;
}

} // namespace object_fps_pvp::world
