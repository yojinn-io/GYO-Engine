#pragma once

// One reading of the content: its files as they are on the disk or as they are given instead, what was found wrong in
// which, and at its end what became of each file given (world/ContentRead.hpp).

#include "data/ContentList.hpp"
#include "object_fps_pvp/data/Refusal.hpp"
#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/sim/EffectDefinition.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/world/ContentRead.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/LootTables.hpp"
#include "object_fps_pvp/world/Merchants.hpp"
#include "object_fps_pvp/world/MonsterSpawns.hpp"
#include "object_fps_pvp/world/Quests.hpp"
#include "world/AssetKinds.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"

#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

class ContentReading final {
public:
    // A file an index lists. text: none when it is not there (then the index is what is wrong).
    struct File final {
        std::string name;
        // From the content's root.
        std::string path;
        std::optional<std::string> text;
    };
    using ParseList = std::optional<std::vector<std::string>> (*)(std::string_view text, std::string& error);

    explicit ContentReading(std::string root, std::span<const ReplacedFile> replaced = {}) : root_(std::move(root)), replaced_(replaced), given_(replaced) {}

    [[nodiscard]] const std::string& Root() const noexcept { return root_; }
    [[nodiscard]] ContentRead& Result() noexcept { return read_; }
    // A file's text; nullopt with why.
    [[nodiscard]] std::optional<std::string> Text(const std::string& path, std::string& why);
    // Every file of the list, whether or not all are there; nullopt: its index does not read. What is wrong is noted.
    [[nodiscard]] std::optional<std::vector<File>> List(const data::ContentList& list, ParseList parse);

    // The file was read to its end.
    void Read(const std::string& path);
    // The replaced files, for a reader that finds its own (character::LoadCharacters, PropModelsUnder).
    [[nodiscard]] data::GivenFiles& Given() noexcept { return given_; }
    // Those it took since the last call were read to their end, but for the refused: they wait for by, the file that names
    // them, where the refusal is said.
    void ReadGiven(const std::string& by = {});
    // No other will be read with these. unsure: one of them that is wrong before all it names was read ("": none); what
    // nothing was found to name waits for it.
    void EndGiven(CheckedWith with, std::string unsure = {});
    // The file is wrong, or was not read to its end because of another. A file has one problem: the first.
    void Refuse(const std::string& path, data::Refusal refusal);
    [[nodiscard]] bool Wrong() const noexcept { return !read_.problems.empty(); }
    // Nothing more can be read, for the last problem; error: one more, as LoadGameContent says it. False, for the caller to
    // return.
    bool Stop();
    bool Stop(const std::string& error);

    // Says of each file given that was neither read nor waited for: it is on no list, or its list or what stopped the
    // reading kept it from being read. scenes: the maps', when the maps were read.
    void Finish(const std::optional<std::set<std::string>>& scenes);

private:
    // The type of each path in the catalog; none when it does not read.
    [[nodiscard]] std::map<std::string, std::string> Registered();

    std::string root_;
    std::span<const ReplacedFile> replaced_;
    data::GivenFiles given_;
    std::set<std::string> accounted_;
    // With what is unsure of each.
    std::map<CheckedWith, std::string> ended_;
    GYO::Engine::IO::FS::NativeFileSystem files_;
    ContentRead read_;
    // By the index: what it lists; nullopt: it does not read.
    std::map<std::string, std::optional<std::set<std::string>>> lists_;
    std::string stoppedAt_;
};

[[nodiscard]] const std::string& IndexOf(const data::ContentList& list);
// The files of a list that has each in a folder of its own ("outfitter/merchant.json"), as ContentReading::List takes
// them: member is its array, noun what one of them is ("merchant"). A list of none is wrong: the editor makes a new one
// only of another.
[[nodiscard]] std::optional<std::vector<std::string>> ParseFolders(std::string_view text, const std::string& member, const std::string& noun, std::string& error);

// lines, of each of these: the lines of the content read before, which its own are held against and join.

// The lines of the game's content, for what the Client reads on its own: they were found right among themselves.
[[nodiscard]] sim::LineTexts LinesOf(const GameContent& game);

// The sounds' and the controls' settings, which only a Client reads as it starts and nothing else names: wherever the
// reading of the others stopped.
void ReadClientSettings(ContentReading& reading);

// effects/effects.json and the effects it lists. False: the reading stopped, for the first that is wrong.
[[nodiscard]] bool ReadEffects(ContentReading& reading, std::vector<sim::EffectDefinition>& effects, sim::LineTexts& lines);

// brains/brains.json and the brains it lists. False: as ReadEffects.
[[nodiscard]] bool ReadBrains(ContentReading& reading, std::vector<sim::Brain>& brains);

struct LootTablesRead final {
    std::vector<LootTable> tables;
    std::vector<UnreadRecord> unread;
};
// loot/loot.json and the tables it lists: each of them, whatever the others are.
[[nodiscard]] LootTablesRead ReadLootTables(ContentReading& reading, const ItemTables& items);
// The id of a file that does not read (nullopt: it has none, or no id).
[[nodiscard]] std::optional<std::string> IdOf(std::string_view text);
// The files of a list, each read whatever the others are: into records, or into unread with what keeps it from being
// read. parse (its text, the refusal) gives the record; it may look at both as they are so far.
template <typename Record, typename Parse>
void ReadEach(ContentReading& reading, const data::ContentList& list, const ContentReading::ParseList parseList, const Parse& parse,
              std::vector<Record>& records, std::vector<UnreadRecord>& unread) {
    const std::string& index = IndexOf(list);
    const auto files = reading.List(list, parseList);
    if (!files) {
        unread.push_back({.id = {}, .because = index});
        return;
    }
    for (const ContentReading::File& file : *files) {
        if (!file.text) {
            unread.push_back({.id = {}, .because = index});
            continue;
        }
        data::Refusal refusal;
        if (std::optional<Record> record = parse(*file.text, refusal)) {
            records.push_back(std::move(*record));
            reading.Read(file.path);
        } else {
            unread.push_back({.id = IdOf(*file.text), .because = refusal.because.value_or(file.path)});
            reading.Refuse(file.path, std::move(refusal));
        }
    }
}
// Refuses the name of one that was not found: missing its words; data::NotRead when it may be one that did not read.
[[noreturn]] void RefuseName(std::span<const UnreadRecord> unread, std::string_view id, const std::string& missing);
// The table of this id; RefuseName.
[[nodiscard]] std::uint32_t LootTableNamed(std::span<const LootTable> tables, std::span<const UnreadRecord> unread, std::string_view id,
                                           const std::string& missing);
struct MonsterSpawnsRead final {
    std::vector<MonsterSpawn> spawns;
    std::vector<UnreadRecord> unread;
};
// spawns/spawns.json and the files it lists: each of them, whatever the others are. One whose loot table did not read
// waits for it.
[[nodiscard]] MonsterSpawnsRead ReadMonsterSpawns(ContentReading& reading, const character::CharacterTable& characters,
                                                  std::span<const sim::Brain> brains, std::span<const LootTable> loot,
                                                  std::span<const UnreadRecord> unreadLoot);
// merchants/merchants.json and the merchants it lists: each of them, whatever the others are.
[[nodiscard]] MerchantContent ReadMerchants(ContentReading& reading, const ItemTables& tables, sim::LineTexts& lines);
// Every line a merchant says; what is wrong with the first that has another text already.
[[nodiscard]] std::optional<data::Refusal> AddLines(sim::LineTexts& lines, const Merchant& merchant);
// quests/quests.json and the quests it lists: each of them, whatever the others are. One that comes after a quest that
// does not read waits for it.
[[nodiscard]] QuestContent ReadQuests(ContentReading& reading, const ItemTables& tables, sim::LineTexts& lines);

struct ExpeditionsRead final {
    std::vector<ExpeditionContent> expeditions;
    // Of each of them, its file from the content's root.
    std::vector<std::string> paths;
};
// expeditions/expeditions.json and the expeditions it lists, each resolved (ResolveExpedition): each of them, whatever the
// others are.
[[nodiscard]] ExpeditionsRead ReadExpeditions(ContentReading& reading, const std::vector<sim::ArenaContent>& arenas,
                                              const std::vector<StageContent>& stages);
// Of every expedition of the content, in order: each leg that its players cannot finish, as its map has neither an
// extraction point nor a departure point. Only those with something to lose by it: a leg follows, or its rules fail those
// who stay. root: the content's; paths: as ExpeditionsRead has them.
[[nodiscard]] std::vector<ContentProblem> ExpeditionWarnings(const std::string& root, const std::vector<std::string>& paths,
                                                             const GameContent& content);

} // namespace object_fps_pvp::world
