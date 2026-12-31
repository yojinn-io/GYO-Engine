#include "object_fps_pvp/world/Rules.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/world/Loot.hpp"
#include "world/ContentText.hpp"

#include "engine/base/Assert.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/kernel/Hash.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>

namespace object_fps_pvp::world {

namespace Json = GYO::Engine::Json;
namespace K = GYO::Kernel;

namespace {

// The ends a kind is required at (bit: PlayEnd).
inline constexpr std::uint8_t kSoloEnd = 1U << static_cast<unsigned>(PlayEnd::Solo);
inline constexpr std::uint8_t kMultiEnd = 1U << static_cast<unsigned>(PlayEnd::Multi);
inline constexpr std::uint8_t kBothEnds = kSoloEnd | kMultiEnd;
// A kind no end requires (its default when no layer names it).
inline constexpr std::uint8_t kNoEnd = 0;

// What the rules digest says first: its format (a change to what it takes is a new tag).
inline constexpr std::string_view kRulesDigestTag = "gyo.object_fps_pvp.rules/24";

// A rule kind the game knows: its name in a layer's rules, the ends a match must have it at (none: it may be left out,
// RuleTables' value is played), how its file is read into the tables, how a composition takes it from the layer that
// names it, and how its values go into the rules digest.
struct RuleKind final {
    std::string_view name;
    std::uint8_t requiredAt = 0;
    bool (*read)(std::string_view text, RuleTables& into, std::string& error) = nullptr;
    void (*take)(RuleTables& into, const RuleTables& from) = nullptr;
    void (*hash)(K::Hasher& h, const RuleTables& tables) = nullptr;
};

template <auto Member, auto Parse>
bool ReadInto(const std::string_view text, RuleTables& into, std::string& error) {
    auto table = Parse(text, error);
    if (!table) return false;
    into.*Member = std::move(*table);
    return true;
}

template <auto Member>
void Take(RuleTables& into, const RuleTables& from) {
    into.*Member = from.*Member;
}

template <auto Member>
void HashOf(K::Hasher& h, const RuleTables& tables) {
    HashValue(h, tables.*Member);
}

template <auto Member, auto Parse>
constexpr RuleKind Kind(const std::string_view name, const std::uint8_t requiredAt) {
    return {name, requiredAt, &ReadInto<Member, Parse>, &Take<Member>, &HashOf<Member>};
}

constexpr RuleKind kRuleKinds[] = {
    Kind<&RuleTables::movement, &sim::ParseMovementRules>("movement", kBothEnds),
    Kind<&RuleTables::damage, &sim::ParseDamageRules>("damage", kNoEnd),
    Kind<&RuleTables::death, &sim::ParseDeathRules>("death", kBothEnds),
    Kind<&RuleTables::interaction, &sim::ParseInteractionRules>("interaction", kBothEnds),
    Kind<&RuleTables::groundItems, &sim::ParseGroundItemRules>("ground_items", kBothEnds),
    Kind<&RuleTables::entry, &sim::ParseEntryRules>("entry", kBothEnds),
    Kind<&RuleTables::seat, &sim::ParseSeatRules>("seat", kMultiEnd),
    Kind<&RuleTables::harm, &sim::ParseHarmRules>("harm", kNoEnd),
    Kind<&RuleTables::playerActions, &sim::ParsePlayerActionRules>("player_actions", kNoEnd),
    Kind<&RuleTables::record, &sim::ParseRecordRules>("record", kNoEnd),
    Kind<&RuleTables::teammates, &sim::ParseTeammateRules>("teammates", kNoEnd),
    Kind<&RuleTables::departure, &sim::ParseDepartureRules>("departure", kNoEnd),
    Kind<&RuleTables::search, &sim::ParseSearchRules>("search", kBothEnds),
    Kind<&RuleTables::timeLimit, &sim::ParseTimeLimitRules>("time_limit", kNoEnd),
    Kind<&RuleTables::afterExtract, &sim::ParseAfterExtractRules>("after_extract", kNoEnd),
    Kind<&RuleTables::lagCompensation, &sim::ParseLagCompensationRules>("lag_compensation", kNoEnd),
};
inline constexpr std::size_t kKindCount = std::size(kRuleKinds);
static_assert(kKindCount <= 32, "RuleLayer::kinds has a bit per kind");

constexpr std::uint32_t Bit(const std::size_t kind) { return std::uint32_t{1} << kind; }

RuleFiles ReadRuleFiles(const Json::ObjectView& json) {
    RuleFiles files;
    // (A kind named twice in one layer is not JSON the reader takes: a repeated key.)
    for (const auto rule : data::AsObject(data::Member(json, "rules"), "rules")) {
        files.emplace_back(std::string(rule.key), data::ContentPath(rule.value, "a rule file"));
    }
    return files;
}

// A layer's rule files read into its tables. nullopt with error: a kind the game does not know, or a file that does
// not read or parse.
std::optional<RuleLayer> ReadLayer(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& root, std::string path, const RuleFiles& files,
                                   std::string& error) {
    RuleLayer layer{std::move(path), 0, {}};
    for (const auto& [kind, rulePath] : files) {
        const auto known = std::find_if(std::begin(kRuleKinds), std::end(kRuleKinds), [&](const RuleKind& k) { return k.name == kind; });
        if (known == std::end(kRuleKinds)) {
            error = layer.path + ": the game knows no rule kind '" + kind + "'";
            return std::nullopt;
        }
        auto text = ReadContentText(fs, root + "/" + rulePath, error);
        if (!text) return std::nullopt;
        if (!known->read(*text, layer.tables, error)) {
            error = root + "/" + rulePath + ": " + error;
            return std::nullopt;
        }
        layer.kinds |= Bit(static_cast<std::size_t>(known - std::begin(kRuleKinds)));
    }
    return layer;
}

// The layers of a composition together, at this end: each kind taken from the one layer that names it. false with
// error: a kind two layers name (naming both), or a kind the end requires that none names.
bool Compose(const std::vector<const RuleLayer*>& layers, const PlayEnd end, RuleTables& into, std::string& error) {
    std::array<const RuleLayer*, kKindCount> owner{};
    for (const RuleLayer* layer : layers) {
        for (std::size_t kind = 0; kind < kKindCount; ++kind) {
            if ((layer->kinds & Bit(kind)) == 0) continue;
            if (owner[kind] != nullptr) {
                error = layer->path + ": the rule kind '" + std::string(kRuleKinds[kind].name) + "' is also " + owner[kind]->path +
                        "'s (a kind is in one layer only)";
                return false;
            }
            owner[kind] = layer;
            kRuleKinds[kind].take(into, layer->tables);
        }
    }
    for (std::size_t kind = 0; kind < kKindCount; ++kind) {
        const RuleKind& rule = kRuleKinds[kind];
        if (owner[kind] == nullptr && (rule.requiredAt & (1U << static_cast<unsigned>(end))) != 0) {
            std::string names;
            for (const RuleLayer* layer : layers) names += (names.empty() ? "" : ", ") + layer->path;
            // Of the last, a stage's: what waits for the rules is told which file it waits for (ContentReading::Stop).
            error = layers.back()->path + ": no layer names " + std::string(rule.name) + " rules (" + names + ")";
            return false;
        }
    }
    return true;
}

// Whether the kinds composed go together; error says why not (pvp-stage-item-rules declaration 3, 8.2, 8.3). What is worn
// is a copy: dropped, the save would still have the item, and the next list said would put it on the player again; a
// magazine filled again would be no copy any more. A game that takes nothing leaves the save as it is, its record too.
bool KindsAgree(const RuleTables& tables, const std::string& stage, std::string& error) {
    if (tables.entry.Wears() && tables.playerActions.dropAndTakeItems) {
        error = stage + ": entry says \"worn\", so its player_actions must say \"drop_and_take_items\": false (left out, they allow it)";
        return false;
    }
    if (tables.entry.Wears() && tables.death.refillMagazines) {
        error = stage + ": entry says \"worn\", so its death must say \"refill_magazines\": false";
        return false;
    }
    if (!tables.entry.Takes() && tables.record.counted.value_or(false)) {
        error = stage + ": record says \"counted\": true, so its entry must say \"taken\" (a game that takes nothing is in no record)";
        return false;
    }
    return true;
}

// The layers a World of this end plays with this team rule on this stage, in order.
std::vector<const RuleLayer*> LayersOf(const InstalledRules& rules, const PlayEnd end, const std::size_t teamRules, const std::size_t stage) {
    return {&rules.common, &rules.ends[static_cast<std::size_t>(end)], &rules.teamRules[teamRules].layer, &rules.stages[stage].layer};
}

// An id as a team rule's or a stage's: 1 to 64 characters (as an arena's).
std::string ReadId(const Json::ObjectView& json) {
    std::string id = data::String(data::Member(json, "id"), "id");
    if (id.empty() || id.size() > sim::kMaxContentIdBytes) throw std::runtime_error("id is 1 to " + std::to_string(sim::kMaxContentIdBytes) + " characters");
    return id;
}

std::optional<RuleFiles> ReadLayerFile(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& path, std::string& error) {
    auto text = ReadContentText(fs, path, error);
    if (!text) return std::nullopt;
    auto files = ParseRuleLayer(*text, error);
    if (!files) error = path + ": " + error;
    return files;
}

// A layer file of the common rules or an end, read.
std::optional<RuleLayer> LoadLayer(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& root, const std::string& path, std::string& error) {
    const auto files = ReadLayerFile(fs, path, error);
    if (!files) return std::nullopt;
    return ReadLayer(fs, root, path, *files, error);
}

} // namespace

std::optional<RuleFiles> ParseRuleLayer(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the rule layer");
        data::OnlyMembers(json, {"version", "rules"}, "the rule layer");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        return ReadRuleFiles(json);
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<std::vector<std::string>> ParseTeamRulesList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        return data::ParseFileList(text, "team_rules", "team rule", "a team rule file");
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<TeamRulesFile> ParseTeamRules(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the team rule");
        data::OnlyMembers(json, {"version", "id", "name", "solo", "rules"}, "the team rule");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        TeamRulesFile teamRules;
        teamRules.id = ReadId(json);
        teamRules.name = data::String(data::Member(json, "name"), "name");
        teamRules.solo = data::Boolean(data::Member(json, "solo"), "solo");
        teamRules.rules = ReadRuleFiles(json);
        return teamRules;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<std::vector<std::string>> ParseStageList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        return data::ParseFileList(text, "stages", "stage", "a stage file");
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<StageFile> ParseStage(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the stage");
        data::OnlyMembers(json, {"version", "id", "rules"}, "the stage");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        return StageFile{ReadId(json), ReadRuleFiles(json)};
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<InstalledRules> LoadRules(const std::string& root, std::string& error) {
    error.clear();
    GYO::Engine::IO::FS::NativeFileSystem fs;
    InstalledRules rules;
    auto common = LoadLayer(fs, root, root + "/rules/rules.json", error);
    if (!common) return std::nullopt;
    rules.common = std::move(*common);
    for (const PlayEnd end : {PlayEnd::Solo, PlayEnd::Multi}) {
        auto layer = LoadLayer(fs, root, root + (end == PlayEnd::Solo ? "/plays/solo.json" : "/plays/multi.json"), error);
        if (!layer) return std::nullopt;
        rules.ends[static_cast<std::size_t>(end)] = std::move(*layer);
    }
    const std::string folder = root + "/team_rules/";
    auto listText = ReadContentText(fs, folder + "team_rules.json", error);
    if (!listText) return std::nullopt;
    auto list = ParseTeamRulesList(*listText, error);
    if (!list) {
        error = folder + "team_rules.json: " + error;
        return std::nullopt;
    }
    std::vector<std::size_t> solos;
    for (const std::string& name : *list) {
        const std::string path = folder + name;
        auto text = ReadContentText(fs, path, error);
        if (!text) return std::nullopt;
        auto file = ParseTeamRules(*text, error);
        if (!file) {
            error = path + ": " + error;
            return std::nullopt;
        }
        if (std::any_of(rules.teamRules.begin(), rules.teamRules.end(), [&](const TeamRulesContent& other) { return other.id == file->id; })) {
            error = path + ": another installed team rule has the id '" + file->id + "'";
            return std::nullopt;
        }
        auto layer = ReadLayer(fs, root, path, file->rules, error);
        if (!layer) return std::nullopt;
        if (file->solo) solos.push_back(rules.teamRules.size());
        rules.teamRules.push_back(TeamRulesContent{file->id, file->name, std::move(*layer)});
    }
    if (solos.size() != 1) {
        error = folder + "team_rules.json: " + std::to_string(solos.size()) + " team rules are solo, not one (the single player plays one)";
        return std::nullopt;
    }
    rules.solo = solos.front();
    const std::string stages = root + "/stages/";
    auto stageListText = ReadContentText(fs, stages + "stages.json", error);
    if (!stageListText) return std::nullopt;
    auto stageList = ParseStageList(*stageListText, error);
    if (!stageList) {
        error = stages + "stages.json: " + error;
        return std::nullopt;
    }
    for (const std::string& name : *stageList) {
        const std::string path = stages + name;
        auto text = ReadContentText(fs, path, error);
        if (!text) return std::nullopt;
        auto file = ParseStage(*text, error);
        if (!file) {
            error = path + ": " + error;
            return std::nullopt;
        }
        if (std::any_of(rules.stages.begin(), rules.stages.end(), [&](const StageContent& other) { return other.id == file->id; })) {
            error = path + ": another installed stage has the id '" + file->id + "'";
            return std::nullopt;
        }
        auto layer = ReadLayer(fs, root, path, file->rules, error);
        if (!layer) return std::nullopt;
        rules.stages.push_back(StageContent{file->id, std::move(*layer)});
    }
    // Every composition a World can play, checked once.
    for (std::size_t stage = 0; stage < rules.stages.size(); ++stage) {
        const auto plays = [&](const PlayEnd end, const std::size_t index) {
            RuleTables composed;
            return Compose(LayersOf(rules, end, index, stage), end, composed, error) && KindsAgree(composed, rules.stages[stage].layer.path, error);
        };
        for (std::size_t index = 0; index < rules.teamRules.size(); ++index) {
            if (!plays(PlayEnd::Multi, index)) return std::nullopt;
        }
        if (!plays(PlayEnd::Solo, rules.solo)) return std::nullopt;
    }
    return rules;
}

RuleTables ComposeRules(const InstalledRules& rules, const PlayEnd end, const std::size_t teamRules, const std::size_t stage) {
    GYO_ASSERT(teamRules < rules.teamRules.size() && (end == PlayEnd::Multi || teamRules == rules.solo) && stage < rules.stages.size());
    RuleTables tables;
    std::string error;
    const bool composed = Compose(LayersOf(rules, end, teamRules, stage), end, tables, error);
    GYO_ASSERT(composed && "LoadRules checked every composition a World can play");
    return tables;
}

std::uint64_t RulesDigest(const RuleTables& tables, const std::vector<sim::WeaponDefinition>& weapons, const std::vector<sim::ItemDefinition>& items,
                          const std::vector<LootTable>& loot, const std::vector<sim::EffectDefinition>& effects) {
    K::Hasher h;
    HashValue(h, std::string(kRulesDigestTag));
    for (const RuleKind& kind : kRuleKinds) kind.hash(h, tables);
    HashValue(h, static_cast<std::uint64_t>(weapons.size()));
    for (const sim::WeaponDefinition& weapon : weapons) HashValue(h, weapon.rules);
    HashValue(h, static_cast<std::uint64_t>(items.size()));
    for (const sim::ItemDefinition& item : items) HashValue(h, ItemDigest(item));
    HashValue(h, static_cast<std::uint64_t>(loot.size()));
    for (const LootTable& table : loot) HashValue(h, table);
    HashValue(h, static_cast<std::uint64_t>(effects.size()));
    for (const sim::EffectDefinition& effect : effects) HashValue(h, effect);
    return Digest64(h);
}

} // namespace object_fps_pvp::world
