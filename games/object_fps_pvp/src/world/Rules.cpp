#include "object_fps_pvp/world/Rules.hpp"

#include "data/JsonFields.hpp"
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

// What the rules digest says first: its format (a change to what it takes is a new tag).
inline constexpr std::string_view kRulesDigestTag = "gyo.object_fps_pvp.rules/6";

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
    Kind<&RuleTables::damage, &sim::ParseDamageRules>("damage", 0),
    Kind<&RuleTables::death, &sim::ParseDeathRules>("death", kBothEnds),
    Kind<&RuleTables::interaction, &sim::ParseInteractionRules>("interaction", kBothEnds),
    Kind<&RuleTables::groundItems, &sim::ParseGroundItemRules>("ground_items", kBothEnds),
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
            error = "no layer names " + std::string(rule.name) + " rules (" + names + ")";
            return false;
        }
    }
    return true;
}

// The layers a World of this end plays with this team rule, in order.
std::vector<const RuleLayer*> LayersOf(const InstalledRules& rules, const PlayEnd end, const std::size_t team) {
    return {&rules.common, &rules.ends[static_cast<std::size_t>(end)], &rules.teams[team].layer};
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

std::optional<std::vector<std::string>> ParseTeamList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        return data::ParseFileList(text, "teams", "team rule", "a team rule file");
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

std::optional<TeamFile> ParseTeam(const std::string_view text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the team rule");
        data::OnlyMembers(json, {"version", "id", "name", "solo", "rules"}, "the team rule");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        TeamFile team;
        team.id = data::String(data::Member(json, "id"), "id");
        if (team.id.empty() || team.id.size() > sim::kMaxContentIdBytes) {
            throw std::runtime_error("id is 1 to " + std::to_string(sim::kMaxContentIdBytes) + " characters");
        }
        team.name = data::String(data::Member(json, "name"), "name");
        team.solo = data::Boolean(data::Member(json, "solo"), "solo");
        team.rules = ReadRuleFiles(json);
        return team;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

void HashValue(K::Hasher&, const ActiveRules&) {}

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
    const std::string folder = root + "/teams/";
    auto listText = ReadContentText(fs, folder + "teams.json", error);
    if (!listText) return std::nullopt;
    auto list = ParseTeamList(*listText, error);
    if (!list) {
        error = folder + "teams.json: " + error;
        return std::nullopt;
    }
    std::vector<std::size_t> solos;
    for (const std::string& name : *list) {
        const std::string path = folder + name;
        auto text = ReadContentText(fs, path, error);
        if (!text) return std::nullopt;
        auto file = ParseTeam(*text, error);
        if (!file) {
            error = path + ": " + error;
            return std::nullopt;
        }
        if (std::any_of(rules.teams.begin(), rules.teams.end(), [&](const TeamContent& team) { return team.id == file->id; })) {
            error = path + ": another installed team rule has the id '" + file->id + "'";
            return std::nullopt;
        }
        auto layer = ReadLayer(fs, root, path, file->rules, error);
        if (!layer) return std::nullopt;
        if (file->solo) solos.push_back(rules.teams.size());
        rules.teams.push_back(TeamContent{file->id, file->name, std::move(*layer)});
    }
    if (solos.size() != 1) {
        error = folder + "teams.json: " + std::to_string(solos.size()) + " team rules are solo, not one (the single player plays one)";
        return std::nullopt;
    }
    rules.solo = solos.front();
    // Every composition a World can play, checked once.
    RuleTables composed;
    for (std::size_t team = 0; team < rules.teams.size(); ++team) {
        if (!Compose(LayersOf(rules, PlayEnd::Multi, team), PlayEnd::Multi, composed, error)) return std::nullopt;
    }
    if (!Compose(LayersOf(rules, PlayEnd::Solo, rules.solo), PlayEnd::Solo, composed, error)) return std::nullopt;
    return rules;
}

RuleTables ComposeRules(const InstalledRules& rules, const PlayEnd end, const std::size_t team) {
    GYO_ASSERT(team < rules.teams.size() && (end == PlayEnd::Multi || team == rules.solo));
    RuleTables tables;
    std::string error;
    const bool composed = Compose(LayersOf(rules, end, team), end, tables, error);
    GYO_ASSERT(composed && "LoadRules checked every composition a World can play");
    return tables;
}

std::uint64_t RulesDigest(const RuleTables& tables, const std::vector<sim::WeaponDefinition>& weapons, const std::vector<sim::ItemDefinition>& items) {
    K::Hasher h;
    HashValue(h, std::string(kRulesDigestTag));
    for (const RuleKind& kind : kRuleKinds) kind.hash(h, tables);
    HashValue(h, static_cast<std::uint64_t>(weapons.size()));
    for (const sim::WeaponDefinition& weapon : weapons) HashValue(h, weapon.rules);
    HashValue(h, static_cast<std::uint64_t>(items.size()));
    for (const sim::ItemDefinition& item : items) HashValue(h, item);
    return Digest64(h);
}

} // namespace object_fps_pvp::world
