#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <deque>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "engine/animation/CompiledProfile.hpp"
#include "engine/animation/ProfileDocument.hpp"
#include "engine/animation/ProfileLoader.hpp"
#include "engine/asset/AssetStore.hpp"

// The gyo.animation_profile and gyo.animation_rules Data Contracts, version 1 (animation.zh-Hant.md section 3):
// reading the examples in contract/, every refusal of a document's shape, and the loaders through the asset store.

using namespace GYO::Engine;
using Animation::ProfileFileCode;

namespace {

std::string ReadExample(const std::string& name) {
    std::ifstream in(std::string(GYO_ANIMATION_CONTRACT_DIR) + "/" + name, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// A profile of version 1 with one layer and the given rule (and more top-level fields).
std::string Profile(const std::string& rule, const std::string& layer = R"({"name":"base"})", const std::string& more = "") {
    return R"({"schema":"gyo.animation_profile","version":1,"clocks":["life"],"layers":[)" + layer + R"(],"rules":[)" + rule +
           "]" + more + "}";
}

const std::string kClip = R"({"library":"lib","clip":"Idle"})";
const std::string kTime = R"({"mode":"seconds","clock":"life","wrap":"loop"})";

std::string Rule(const std::string& more = "", const std::string& source = "") {
    return R"({"id":"r","layer":"base","source":)" + (source.empty() ? R"({"clip":)" + kClip + R"(,"time":)" + kTime + "}" : source) +
           more + "}";
}

void Refused(const std::string& text, const ProfileFileCode code, const std::string& pointer) {
    const auto read = Animation::ParseProfile(text);
    INFO(text);
    REQUIRE_FALSE(read.has_value());
    CHECK(read.error().code == code);
    CHECK(read.error().detail.find(pointer) == 0);
}

class InlineExecutor final : public Asset::AssetExecutor {
public:
    void Submit(Job job) override {
        queue_.push_back(std::move(job));
        if (running_) return;
        running_ = true;
        while (!queue_.empty()) {
            Job next = std::move(queue_.front());
            queue_.pop_front();
            next();
        }
        running_ = false;
    }

private:
    std::deque<Job> queue_;
    bool running_ = false;
};

} // namespace

TEST_CASE("Profile contract reads the example with every kind of field and its defaults") {
    const auto read = Animation::ParseProfile(ReadExample("profile.json"));
    REQUIRE(read.has_value());
    const Animation::ProfileDocument& p = *read;
    REQUIRE(p.dimensions.size() == 3);
    CHECK(p.dimensions[2].name == "weapon");
    CHECK(p.dimensions[2].open);
    CHECK_FALSE(p.dimensions[0].open);
    CHECK(p.params == std::vector<std::string>{"move", "run", "aim"});
    CHECK(p.clocks == std::vector<std::string>{"life", "gait", "fire"});
    CHECK(p.variants == std::vector<std::string>{"shot"});
    REQUIRE(p.layers.size() == 4);
    CHECK(p.layers[0].required);
    CHECK_FALSE(p.layers[0].mask.has_value());
    CHECK(p.layers[1].weightParam == "move");
    CHECK(p.layers[2].blend == Animation::Blend::Override);
    CHECK(p.layers[2].weight == 1.0F);
    CHECK(p.layers[3].blend == Animation::Blend::Additive);
    CHECK(p.layers[3].fadeSeconds == doctest::Approx(0.1F));
    REQUIRE(p.rules.size() == 6);
    const Animation::RuleSpec& gait = p.rules[2];
    CHECK(gait.source.kind == Animation::SourceKind::Blend1D);
    CHECK(gait.source.points.size() == 2);
    CHECK(gait.source.time.mode == Animation::TimeMode::Phase);
    CHECK(gait.when.size() == 1);
    CHECK(gait.when[0].second == std::vector<std::string>{"stand"});
    const Animation::RuleSpec& shoot = p.rules[5];
    CHECK(shoot.priority == 10);
    CHECK(shoot.mask == std::optional<std::string>("RightArm"));
    CHECK(shoot.fadeSeconds == std::optional<float>(0.05F));
    CHECK(shoot.source.kind == Animation::SourceKind::Variants);
    CHECK(shoot.source.variant == "shot");
    CHECK(shoot.source.clips.size() == 2);
    REQUIRE(shoot.reference.has_value());
    CHECK(shoot.reference->kind == Animation::ReferenceKind::SameClipAt);
    CHECK(shoot.suppresses == std::vector<std::string>{"aim"});
    CHECK(p.rules[3].source.time.mode == Animation::TimeMode::Still);
    CHECK(Animation::Compile(p).has_value());
}

TEST_CASE("Rules contract reads the fragment example, and it compiles into the profile with a scope") {
    const auto rules = Animation::ParseRules(ReadExample("rules.json"));
    REQUIRE(rules.has_value());
    REQUIRE(rules->rules.size() == 3);
    CHECK(rules->rules[0].blend == std::optional<Animation::Blend>(Animation::Blend::Override));
    REQUIRE(rules->rules[1].reference.has_value());
    CHECK(rules->rules[1].reference->kind == Animation::ReferenceKind::Baked);
    REQUIRE(rules->rules[2].reference.has_value());
    CHECK(rules->rules[2].reference->kind == Animation::ReferenceKind::ClipAt);
    CHECK(rules->rules[2].reference->clip == Animation::ClipName{"game.rifle", "RifleShoot"});
    CHECK(rules->rules[2].reference->at == 0.5F);
    const auto profile = Animation::ParseProfile(ReadExample("profile.json"));
    REQUIRE(profile.has_value());
    const Animation::Fragment fragment{&*rules, {{"weapon", "rifle"}}, "rifle."};
    const auto compiled = Animation::Compile(*profile, std::span(&fragment, 1));
    REQUIRE(compiled.has_value());
    CHECK(Animation::FindRule(*compiled, "rifle.kick").has_value());
}

TEST_CASE("Profile contract refuses text that is not JSON, and another schema or version") {
    const auto notJson = Animation::ParseProfile("{");
    REQUIRE_FALSE(notJson.has_value());
    CHECK(notJson.error().code == ProfileFileCode::BadJson);
    Refused(R"({"schema":"gyo.animation_rules","version":1,"layers":[],"rules":[]})", ProfileFileCode::BadVersion, "/schema");
    Refused(R"({"schema":"gyo.animation_profile","version":2,"layers":[],"rules":[]})", ProfileFileCode::BadVersion, "/version");
    Refused(R"({"schema":"gyo.animation_profile","version":1.0,"layers":[],"rules":[]})", ProfileFileCode::BadVersion, "/version");
    const auto rules = Animation::ParseRules(R"({"schema":"gyo.animation_profile","version":1,"rules":[]})");
    REQUIRE_FALSE(rules.has_value());
    CHECK(rules.error().code == ProfileFileCode::BadVersion);
}

TEST_CASE("Profile contract refuses a missing, unknown, wrongly typed or empty field, naming it by pointer") {
    Refused(R"({"schema":"gyo.animation_profile","version":1,"layers":[]})", ProfileFileCode::BadField, "/rules");
    Refused(Profile(Rule(), R"({"name":"base"})", R"(,"extra":1)"), ProfileFileCode::BadField, "/extra");
    Refused(Profile(Rule(), R"({"name":""})"), ProfileFileCode::BadField, "/layers/0/name");
    Refused(Profile(Rule(), R"({"name":"base","blend":"mix"})"), ProfileFileCode::BadField, "/layers/0/blend");
    Refused(Profile(Rule(), R"({"name":"base","weight":"half"})"), ProfileFileCode::BadField, "/layers/0/weight");
    Refused(Profile(Rule(), R"({"name":"base","fade_seconds":1e39})"), ProfileFileCode::BadField, "/layers/0/fade_seconds");
    Refused(Profile(Rule(), R"({"name":"base","weight":{"param":"move","x":1}})"), ProfileFileCode::BadField, "/layers/0/weight/x");
    Refused(Profile(Rule(), R"({"name":"base","required":1})"), ProfileFileCode::BadField, "/layers/0/required");
    Refused(Profile(Rule(R"(,"priority":1.5)")), ProfileFileCode::BadField, "/rules/0/priority");
    Refused(Profile(Rule(R"(,"priority":4294967296)")), ProfileFileCode::BadField, "/rules/0/priority");
    Refused(Profile(Rule(R"(,"when":{"stance":[]})")), ProfileFileCode::BadField, "/rules/0/when/stance");
    Refused(Profile(Rule(R"(,"when":{"stance":3})")), ProfileFileCode::BadField, "/rules/0/when/stance");
    Refused(Profile(Rule(R"(,"suppresses":"all")")), ProfileFileCode::BadField, "/rules/0/suppresses");
    Refused(Profile(Rule(R"(,"reference":"raw")")), ProfileFileCode::BadField, "/rules/0/reference");
    Refused(Profile(Rule(R"(,"reference":{"same_clip_at":0,"clip_at":{}})")), ProfileFileCode::BadField, "/rules/0/reference");
    Refused(Profile(Rule("", R"({"time":)" + kTime + "}")), ProfileFileCode::BadField, "/rules/0/source");
    Refused(Profile(Rule("", R"({"clip":)" + kClip + R"(,"blend1d":{},"time":)" + kTime + "}")), ProfileFileCode::BadField,
            "/rules/0/source");
    Refused(Profile(Rule("", R"({"clip":{"library":"lib"},"time":)" + kTime + "}")), ProfileFileCode::BadField,
            "/rules/0/source/clip/clip");
    Refused(Profile(Rule("", R"({"variants":{"by":"shot","clips":[]},"time":)" + kTime + "}")), ProfileFileCode::BadField,
            "/rules/0/source/variants/clips");
    // Each time mode takes only its own fields.
    Refused(Profile(Rule("", R"({"clip":)" + kClip + R"(,"time":{"mode":"seconds","clock":"life"}})")), ProfileFileCode::BadField,
            "/rules/0/source/time/wrap");
    Refused(Profile(Rule("", R"({"clip":)" + kClip + R"(,"time":{"mode":"phase","clock":"life","wrap":"loop"}})")),
            ProfileFileCode::BadField, "/rules/0/source/time/wrap");
    Refused(Profile(Rule("", R"({"clip":)" + kClip + R"(,"time":{"mode":"still","clock":"life","at":0}})")),
            ProfileFileCode::BadField, "/rules/0/source/time/clock");
    Refused(Profile(Rule("", R"({"clip":)" + kClip + R"(,"time":{"mode":"later"}})")), ProfileFileCode::BadField,
            "/rules/0/source/time/mode");
    Refused(R"({"schema":"gyo.animation_profile","version":1,"dimensions":[{"name":"stance","values":[]}],"layers":[],"rules":[]})",
            ProfileFileCode::BadField, "/dimensions/0/values");
}

TEST_CASE("Profile and rules loaders through the asset store: the examples load, a broken file fails with its code") {
    InlineExecutor executor;
    Asset::AssetStoreOptions options;
    options.contentRoot = GYO_ANIMATION_CONTRACT_DIR;
    Asset::CatalogEntry profile;
    profile.id = Asset::AssetId("game.profile");
    profile.type = "animation_profile";
    profile.path = "profile.json";
    Asset::CatalogEntry broken = profile;
    broken.id = Asset::AssetId("game.broken");
    broken.path = "broken.json";
    Asset::CatalogEntry rules;
    rules.id = Asset::AssetId("game.rules");
    rules.type = "animation_rules";
    rules.path = "rules.json";
    const std::vector<Asset::CatalogEntry> entries{profile, broken, rules};
    Asset::AssetStore store(entries, options, &executor);
    REQUIRE(store.Loaders().Register<Animation::ProfileLoader>().has_value());
    REQUIRE(store.Loaders().Register<Animation::RulesLoader>().has_value());
    const auto loaded = store.Read(store.Request<Animation::ProfileDocument>(Asset::AssetId("game.profile")));
    REQUIRE(loaded != nullptr);
    CHECK(loaded->layers.size() == 4);
    const auto fragment = store.Read(store.Request<Animation::RulesDocument>(Asset::AssetId("game.rules")));
    REQUIRE(fragment != nullptr);
    CHECK(fragment->rules.size() == 3);
    CHECK(store.Read(store.Request<Animation::ProfileDocument>(Asset::AssetId("game.broken"))) == nullptr);
    const Asset::AssetSnapshot snapshot = store.Snapshot();
    const Asset::AssetRecord* const record = snapshot.Find(Asset::AssetId("game.broken"));
    REQUIRE(record != nullptr);
    REQUIRE(record->failure.has_value());
    CHECK(record->failure->code == Asset::AssetLoadFailureCode::LoaderFailed);
    CHECK(record->failure->detail.find("BadVersion") != std::string::npos);
    CHECK(record->failure->detail.find("game.broken") != std::string::npos);
}
