#pragma once

// One reading of the content: its files as they are on the disk or as they are given instead, what was found wrong in
// which, and at its end what became of each file given (world/ContentRead.hpp).

#include "data/ContentList.hpp"
#include "object_fps_pvp/data/Refusal.hpp"
#include "object_fps_pvp/sim/EffectDefinition.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/world/ContentRead.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/LootTables.hpp"
#include "object_fps_pvp/world/Merchants.hpp"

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

    explicit ContentReading(std::string root, std::span<const ReplacedFile> replaced = {}) : root_(std::move(root)), replaced_(replaced) {}

    [[nodiscard]] const std::string& Root() const noexcept { return root_; }
    [[nodiscard]] ContentRead& Result() noexcept { return read_; }
    // A file's text; nullopt with why.
    [[nodiscard]] std::optional<std::string> Text(const std::string& path, std::string& why);
    // Every file of the list, whether or not all are there; nullopt: its index does not read. What is wrong is noted.
    [[nodiscard]] std::optional<std::vector<File>> List(const data::ContentList& list, ParseList parse);

    // The file was read to its end.
    void Read(const std::string& path);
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
    std::string root_;
    std::span<const ReplacedFile> replaced_;
    GYO::Engine::IO::FS::NativeFileSystem files_;
    ContentRead read_;
    // By the index: what it lists; nullopt: it does not read.
    std::map<std::string, std::optional<std::set<std::string>>> lists_;
    std::string stoppedAt_;
};

[[nodiscard]] const std::string& IndexOf(const data::ContentList& list);

// effects/effects.json and the effects it lists; lines: the content's so far, and then their names'. False: the reading
// stopped, for the first that is wrong.
[[nodiscard]] bool ReadEffects(ContentReading& reading, std::vector<sim::EffectDefinition>& effects, sim::LineTexts& lines);

struct LootTablesRead final {
    std::vector<LootTable> tables;
    std::vector<UnreadTable> unread;
};
// loot/loot.json and the tables it lists: each of them, whatever the others are.
[[nodiscard]] LootTablesRead ReadLootTables(ContentReading& reading, const ItemTables& items);
// The table of this id. Throws what refuses the member that names it, missing its words; data::NotRead when it may be one
// that did not read.
[[nodiscard]] std::uint32_t LootTableNamed(std::span<const LootTable> tables, std::span<const UnreadTable> unread, std::string_view id,
                                           const std::string& missing);
// merchants/merchants.json and the merchants it lists: each of them, its lines against those of the content read before
// (lines) and the others' before it.
[[nodiscard]] MerchantContent ReadMerchants(ContentReading& reading, const ItemTables& tables, sim::LineTexts lines);

} // namespace object_fps_pvp::world
