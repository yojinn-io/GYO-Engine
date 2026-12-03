#include "object_fps_pvp/world/Rules.hpp"

#include "data/JsonFields.hpp"
#include "world/ContentText.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/kernel/Hash.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>

namespace object_fps_pvp::world {

namespace Json = GYO::Engine::Json;
namespace K = GYO::Kernel;

namespace {

// A rule kind the game knows: its name in a layer's rules, whether a match must have it, how its file is read into
// the round's rules and how its values go into the rules digest. A new kind is a member of RoundRules and a row here.
struct RuleKind final {
    std::string_view name;
    bool required = false;
    bool (*read)(std::string_view text, RoundRules& into, std::string& error) = nullptr;
    void (*hash)(K::Hasher& h, const RoundRules& rules) = nullptr;
};

template <auto Member, auto Parse>
bool ReadInto(const std::string_view text, RoundRules& into, std::string& error) {
    auto table = Parse(text, error);
    if (!table) return false;
    into.*Member = std::move(*table);
    return true;
}

template <auto Member>
void HashOf(K::Hasher& h, const RoundRules& rules) {
    HashValue(h, rules.*Member);
}

constexpr RuleKind kRuleKinds[] = {
    {"movement", true, &ReadInto<&RoundRules::movement, &sim::ParseMovementRules>, &HashOf<&RoundRules::movement>},
    {"damage", false, &ReadInto<&RoundRules::damage, &sim::ParseDamageRules>, &HashOf<&RoundRules::damage>},
    {"death", true, &ReadInto<&RoundRules::death, &sim::ParseDeathRules>, &HashOf<&RoundRules::death>},
    {"interaction", true, &ReadInto<&RoundRules::interaction, &sim::ParseInteractionRules>, &HashOf<&RoundRules::interaction>},
    {"ground_items", true, &ReadInto<&RoundRules::groundItems, &sim::ParseGroundItemRules>, &HashOf<&RoundRules::groundItems>},
};

RuleFiles ReadRuleFiles(const Json::ObjectView& json) {
    RuleFiles files;
    // (A kind named twice in one layer is not JSON the reader takes: a repeated key.)
    for (const auto rule : data::AsObject(data::Member(json, "rules"), "rules")) {
        files.emplace_back(std::string(rule.key), data::ContentPath(rule.value, "a rule file"));
    }
    return files;
}

// A layer of a match's rules: the file that says it (for the errors) and its rule files.
struct Layer final {
    std::string path;
    const RuleFiles* files = nullptr;
};

// The rules of the layers together: each kind from the one layer that names it, read into the round's rules.
std::optional<RoundRules> Compose(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& root, const std::vector<Layer>& layers,
                                  const std::vector<sim::WeaponDefinition>& weapons, const std::vector<sim::ItemDefinition>& items,
                                  std::string& error) {
    RoundRules rules;
    std::map<std::string, const std::string*> owner;
    for (const Layer& layer : layers) {
        for (const auto& [kind, rulePath] : *layer.files) {
            const auto known = std::find_if(std::begin(kRuleKinds), std::end(kRuleKinds), [&](const RuleKind& k) { return k.name == kind; });
            if (known == std::end(kRuleKinds)) {
                error = layer.path + ": the game knows no rule kind '" + kind + "'";
                return std::nullopt;
            }
            if (const auto other = owner.find(kind); other != owner.end()) {
                error = layer.path + ": the rule kind '" + kind + "' is also " + *other->second + "'s (a kind is in one layer only)";
                return std::nullopt;
            }
            owner.emplace(kind, &layer.path);
            auto text = ReadContentText(fs, root + "/" + rulePath, error);
            if (!text) return std::nullopt;
            if (!known->read(*text, rules, error)) {
                error = root + "/" + rulePath + ": " + error;
                return std::nullopt;
            }
        }
    }
    for (const RuleKind& kind : kRuleKinds) {
        if (kind.required && owner.find(std::string(kind.name)) == owner.end()) {
            std::string names;
            for (const Layer& layer : layers) names += (names.empty() ? "" : ", ") + layer.path;
            error = "no layer names " + std::string(kind.name) + " rules (" + names + ")";
            return std::nullopt;
        }
    }
    rules.rulesDigest = RulesDigest(rules, weapons, items);
    return rules;
}

std::optional<RuleFiles> ReadLayerFile(GYO::Engine::IO::FS::NativeFileSystem& fs, const std::string& path, std::string& error) {
    auto text = ReadContentText(fs, path, error);
    if (!text) return std::nullopt;
    auto files = ParseRuleLayer(*text, error);
    if (!files) error = path + ": " + error;
    return files;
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
        if (team.id.empty() || team.id.size() > sim::kMaxContentIdBytes) throw std::runtime_error("id is 1 to 64 characters");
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

std::optional<std::vector<TeamContent>> LoadTeams(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons,
                                                  const std::vector<sim::ItemDefinition>& items, std::string& error) {
    error.clear();
    GYO::Engine::IO::FS::NativeFileSystem fs;
    const std::string commonPath = root + "/rules/rules.json";
    const std::string soloPath = root + "/plays/solo.json";
    const std::string multiPath = root + "/plays/multi.json";
    const auto common = ReadLayerFile(fs, commonPath, error);
    if (!common) return std::nullopt;
    const auto soloEnd = ReadLayerFile(fs, soloPath, error);
    if (!soloEnd) return std::nullopt;
    const auto multiEnd = ReadLayerFile(fs, multiPath, error);
    if (!multiEnd) return std::nullopt;
    const std::string folder = root + "/teams/";
    auto listText = ReadContentText(fs, folder + "teams.json", error);
    if (!listText) return std::nullopt;
    auto list = ParseTeamList(*listText, error);
    if (!list) {
        error = folder + "teams.json: " + error;
        return std::nullopt;
    }
    std::vector<TeamContent> teams;
    std::size_t solos = 0;
    for (const std::string& name : *list) {
        const std::string path = folder + name;
        auto text = ReadContentText(fs, path, error);
        if (!text) return std::nullopt;
        auto file = ParseTeam(*text, error);
        if (!file) {
            error = path + ": " + error;
            return std::nullopt;
        }
        if (std::any_of(teams.begin(), teams.end(), [&](const TeamContent& team) { return team.id == file->id; })) {
            error = path + ": another installed team rule has the id '" + file->id + "'";
            return std::nullopt;
        }
        TeamContent team{file->id, file->name, {}, std::nullopt};
        auto multi = Compose(fs, root, {{commonPath, &*common}, {multiPath, &*multiEnd}, {path, &file->rules}}, weapons, items, error);
        if (!multi) return std::nullopt;
        team.multi = std::move(*multi);
        if (file->solo) {
            ++solos;
            team.solo = Compose(fs, root, {{commonPath, &*common}, {soloPath, &*soloEnd}, {path, &file->rules}}, weapons, items, error);
            if (!team.solo) return std::nullopt;
        }
        teams.push_back(std::move(team));
    }
    if (solos != 1) {
        error = folder + "teams.json: " + std::to_string(solos) + " team rules are solo, not one (the single player plays one)";
        return std::nullopt;
    }
    return teams;
}

std::uint64_t RulesDigest(const RoundRules& rules, const std::vector<sim::WeaponDefinition>& weapons, const std::vector<sim::ItemDefinition>& items) {
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.rules/6"));
    for (const RuleKind& kind : kRuleKinds) kind.hash(h, rules);
    HashValue(h, static_cast<std::uint64_t>(weapons.size()));
    for (const sim::WeaponDefinition& weapon : weapons) HashValue(h, weapon.rules);
    HashValue(h, static_cast<std::uint64_t>(items.size()));
    for (const sim::ItemDefinition& item : items) HashValue(h, item);
    return Digest64(h);
}

} // namespace object_fps_pvp::world
