#include "doctest/doctest.h"

#include <algorithm>
#include <bit>
#include <limits>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "AnimationSupport.hpp"

// Compile (animation.zh-Hant.md sections 2.1, 2.2 and 4): every refusal by its code, the ties, the suppression order, and the
// compiled profile's independence from the order of the documents (scenario 6); a profile changed by data alone
// (scenarios 3 and 8).

using namespace GYO::Test::Animation;

namespace {

const std::string kStill = R"("source":{"clip":{"library":"l","clip":"c"},"time":{"mode":"still","at":0}})";

A::ProfileFailure Refusal(const A::ProfileDocument& document, std::span<const A::Fragment> fragments = {}) {
    auto compiled = A::Compile(document, fragments);
    REQUIRE_FALSE(compiled.has_value());
    return compiled.error();
}

void Refused(const std::string& extraRules, const A::ProfileCode code, const std::string& extraDimensions = "") {
    INFO(extraRules << extraDimensions);
    CHECK(A::ToString(Refusal(Read(BodyProfile(extraRules, extraDimensions))).code) == std::string(A::ToString(code)));
}

std::string Rule(const std::string& id, const std::string& layer, const std::string& more) {
    return R"({"id":")" + id + R"(","layer":")" + layer + R"(")" + more + "," + kStill + "}";
}


} // namespace

TEST_CASE("Compile refuses names: empty and duplicate") {
    A::ProfileDocument d = Read(BodyProfile());
    d.dimensions.push_back({"stance", {"x"}, false});
    CHECK(Refusal(d).code == A::ProfileCode::DuplicateName);
    d = Read(BodyProfile());
    d.dimensions[0].values.push_back("stand");
    CHECK(Refusal(d).code == A::ProfileCode::DuplicateName);
    d = Read(BodyProfile());
    d.dimensions.push_back({"empty", {}, false});
    CHECK(Refusal(d).code == A::ProfileCode::BadName);
    d = Read(BodyProfile());
    d.params.push_back("move");
    CHECK(Refusal(d).code == A::ProfileCode::DuplicateName);
    d = Read(BodyProfile());
    d.clocks.push_back("");
    CHECK(Refusal(d).code == A::ProfileCode::BadName);
    d = Read(BodyProfile());
    d.variants.push_back("shot");
    CHECK(Refusal(d).code == A::ProfileCode::DuplicateName);
    d = Read(BodyProfile());
    d.layers.push_back(d.layers[0]);
    CHECK(Refusal(d).code == A::ProfileCode::DuplicateName);
    d = Read(BodyProfile());
    d.rules[0].source.clips[0].clip.clear();
    CHECK(Refusal(d).code == A::ProfileCode::BadName);
    d = Read(BodyProfile());
    d.rules[0].id.clear();
    CHECK(Refusal(d).code == A::ProfileCode::BadName);
}

TEST_CASE("Compile refuses layers: an unknown weight param and a weight outside 0..1 and a bad fade time") {
    A::ProfileDocument d = Read(BodyProfile());
    d.layers[1].weightParam = "speed";
    CHECK(Refusal(d).code == A::ProfileCode::UnknownParam);
    for (const float bad : {-0.1F, 1.1F, std::numeric_limits<float>::quiet_NaN()}) {
        d = Read(BodyProfile());
        d.layers[2].weight = bad;
        CHECK(Refusal(d).code == A::ProfileCode::BadWeight);
    }
    d = Read(BodyProfile());
    d.layers[3].fadeSeconds = -1.0F;
    CHECK(Refusal(d).code == A::ProfileCode::BadTime);
}

TEST_CASE("Compile refuses rules by code") {
    Refused(Rule("x", "legs", ""), A::ProfileCode::UnknownLayer);
    Refused(Rule("x", "base", R"(,"when":{"speed":"fast"})"), A::ProfileCode::UnknownDimension);
    Refused(Rule("x", "base", R"(,"when":{"stance":"prone"})"), A::ProfileCode::UnknownValue);
    Refused(Rule("base.idle", "base", R"(,"when":{"ads":"yes"})"), A::ProfileCode::DuplicateId);
    Refused(Rule("x", "base", R"(,"suppresses":["legs"])"), A::ProfileCode::UnknownLayer);
    Refused(R"({"id":"x","layer":"base","when":{"ads":"yes"},"source":{"clip":{"library":"l","clip":"c"},"time":{"mode":"seconds","clock":"sun","wrap":"loop"}}})",
            A::ProfileCode::UnknownClock);
    Refused(R"({"id":"x","layer":"base","when":{"ads":"yes"},"source":{"variants":{"by":"pick","clips":[{"library":"l","clip":"c"}]},"time":{"mode":"still","at":0}}})",
            A::ProfileCode::UnknownVariant);
    Refused(R"({"id":"x","layer":"base","when":{"ads":"yes"},"source":{"blend1d":{"param":"speed","points":[{"at":0,"clip":{"library":"l","clip":"a"}},{"at":1,"clip":{"library":"l","clip":"b"}}]},"time":{"mode":"still","at":0}}})",
            A::ProfileCode::UnknownParam);
    Refused(R"({"id":"x","layer":"base","when":{"ads":"yes"},"source":{"blend1d":{"param":"run","points":[{"at":0,"clip":{"library":"l","clip":"a"}}]},"time":{"mode":"still","at":0}}})",
            A::ProfileCode::BadBlend);
    Refused(R"({"id":"x","layer":"base","when":{"ads":"yes"},"source":{"blend1d":{"param":"run","points":[{"at":1,"clip":{"library":"l","clip":"a"}},{"at":1,"clip":{"library":"l","clip":"b"}}]},"time":{"mode":"still","at":0}}})",
            A::ProfileCode::BadBlend);
    Refused(R"({"id":"x","layer":"base","when":{"ads":"yes"},"source":{"clip":{"library":"l","clip":"c"},"time":{"mode":"still","at":1.5}}})",
            A::ProfileCode::BadTime);
    Refused(Rule("x", "base", R"(,"when":{"ads":"yes"},"fade_seconds":-0.5)"), A::ProfileCode::BadTime);
    Refused(Rule("x", "base", R"(,"when":{"ads":"yes"},"reference":{"same_clip_at":2})"), A::ProfileCode::UnusedReference);
    Refused(Rule("x", "action", R"(,"when":{"ads":"yes"},"priority":5)"), A::ProfileCode::AdditiveWithoutReference);
    Refused(Rule("x", "base", R"(,"when":{"ads":"yes"},"blend":"additive")"), A::ProfileCode::AdditiveWithoutReference);
    Refused(Rule("x", "action", R"(,"when":{"ads":"yes"},"priority":5,"blend":"override","reference":"baked")"), A::ProfileCode::UnusedReference);
    Refused(Rule("x", "action", R"(,"when":{"ads":"yes"},"priority":5,"reference":{"same_clip_at":-0.1})"), A::ProfileCode::BadTime);
}

TEST_CASE("Compile refuses a time that does not fit its mode and a source that does not fit its kind (documents built in code)") {
    A::ProfileDocument d = Read(BodyProfile());
    d.rules[0].source.time.wrap.reset();
    CHECK(Refusal(d).code == A::ProfileCode::BadTime);
    d = Read(BodyProfile());
    d.rules[4].source.time.wrap = GYO::Engine::Math::TimeWrap::Clamp;  // gait.walk: phase
    CHECK(Refusal(d).code == A::ProfileCode::BadTime);
    d = Read(BodyProfile());
    d.rules[5].source.time.clock = "life";  // aim.neutral: still
    CHECK(Refusal(d).code == A::ProfileCode::BadTime);
    d = Read(BodyProfile());
    d.rules[0].source.clips.push_back({"l", "second"});
    CHECK(Refusal(d).code == A::ProfileCode::BadBlend);
    d = Read(BodyProfile());
    d.rules[7].source.clips.clear();  // action.shoot: variants
    CHECK(Refusal(d).code == A::ProfileCode::BadBlend);
}

TEST_CASE("Compile refuses a required layer without a default and a suppression cycle") {
    A::ProfileDocument d = Read(BodyProfile());
    d.rules.erase(d.rules.begin());  // base.idle
    CHECK(Refusal(d).code == A::ProfileCode::MissingDefault);
    // gait takes aim away, aim takes gait away (and action, after the cycle).
    const auto cycle = Refusal(Read(BodyProfile(Rule("gait.x", "gait", R"(,"when":{"ads":"yes"},"priority":5,"suppresses":["aim"])") + "," +
                                                Rule("aim.x", "aim", R"(,"when":{"ads":"yes"},"priority":5,"suppresses":["gait","action"])"))));
    CHECK(cycle.code == A::ProfileCode::SuppressionCycle);
    CHECK(cycle.detail == "gait aim action");
    // A layer that takes itself away.
    Refused(Rule("aim.self", "aim", R"(,"when":{"ads":"yes"},"priority":5,"suppresses":["aim"])"), A::ProfileCode::SuppressionCycle);
    // Two "*": each takes the other away.
    Refused(Rule("aim.all", "aim", R"(,"when":{"ads":"yes"},"priority":5,"suppresses":"*")"), A::ProfileCode::SuppressionCycle);
}

TEST_CASE("Compile refuses ties of one layer and rank that share an input and takes those that do not (scenario 6)") {
    // stance and firing are both written once: crouch and yes may come together.
    const std::string a = Rule("base.a", "base", R"(,"when":{"stance":"crouch"},"priority":5)");
    const std::string b = Rule("base.b", "base", R"(,"when":{"firing":"yes"},"priority":5)");
    const auto tie = Refusal(Read(BodyProfile(a + "," + b)));
    CHECK(tie.code == A::ProfileCode::AmbiguousRules);
    CHECK(tie.detail == "base.a base.b");
    // Exclusive values: never both.
    const std::string c = Rule("base.c", "base", R"(,"when":{"stance":"stand"},"priority":5)");
    CHECK(A::Compile(Read(BodyProfile(a + "," + c))).has_value());
    // Value sets that share one value.
    const std::string d = Rule("base.d", "base", R"(,"when":{"hit":["body","head"]},"priority":5)");
    const std::string e = Rule("base.e", "base", R"(,"when":{"hit":["head"]},"priority":5)");
    const auto shared = Refusal(Read(BodyProfile(d + "," + e)));
    CHECK(shared.code == A::ProfileCode::AmbiguousRules);
    CHECK(shared.detail == "base.d base.e (hit)");
    // Another priority, or another number of dimensions, is no tie.
    const std::string f = Rule("base.f", "base", R"(,"when":{"firing":"yes"},"priority":6)");
    const std::string g = Rule("base.g", "base", R"(,"when":{"firing":"yes","ads":"yes"},"priority":5)");
    CHECK(A::Compile(Read(BodyProfile(a + "," + f + "," + g))).has_value());
    // Other layers do not tie.
    const std::string h = Rule("gait.h", "gait", R"(,"when":{"firing":"yes"},"priority":5)");
    CHECK(A::Compile(Read(BodyProfile(a + "," + h))).has_value());
}

TEST_CASE("Compile sorts each layer's rules by priority and then by the number of dimensions written") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    std::vector<std::string> base;
    for (const std::uint32_t r : profile.layers[0].rules) base.push_back(profile.rules[r].id);
    CHECK(base == std::vector<std::string>{"base.dead", "base.jump", "base.crouch", "base.idle"});
    // Suppressors come before the layers they take away.
    CHECK(profile.suppressionOrder.front() == 0u);
    CHECK(profile.suppressionOrder.size() == 4);
    // The more specific first even when its id sorts last.
    const A::CompiledProfile more = Compiled(BodyProfile(Rule("base.z_crouch_air", "base", R"(,"when":{"stance":"crouch","jump":"air"})")));
    base.clear();
    for (const std::uint32_t r : more.layers[0].rules) base.push_back(more.rules[r].id);
    CHECK(base == std::vector<std::string>{"base.dead", "base.jump", "base.z_crouch_air", "base.crouch", "base.idle"});
}

TEST_CASE("Compile: a fragment's scope narrows its rules and adds values to an open dimension only") {
    const auto rules = A::ParseRules(R"({"schema":"gyo.animation_rules","version":1,"rules":[)" +
                                     Rule("shoot", "action", R"(,"when":{"firing":"yes"},"priority":10,"reference":"baked")") + "]}");
    REQUIRE(rules.has_value());
    const A::Fragment rifle{&*rules, {{"equipment", "rifle"}}, "rifle."};
    const A::CompiledProfile profile = Compiled(BodyProfile(), std::span(&rifle, 1));
    const auto equipment = A::FindDimension(profile, "equipment");
    REQUIRE(equipment.has_value());
    CHECK(profile.dimensions[static_cast<std::size_t>(*equipment)].values == std::vector<std::string>{"unarmed", "pistol", "rifle"});
    const A::Fragment closed{&*rules, {{"stance", "prone"}}, "x."};
    CHECK(Refusal(Read(BodyProfile()), std::span(&closed, 1)).code == A::ProfileCode::ClosedDimension);
    const A::Fragment unknown{&*rules, {{"mood", "calm"}}, "x."};
    CHECK(Refusal(Read(BodyProfile()), std::span(&unknown, 1)).code == A::ProfileCode::UnknownDimension);
    // With a dimension the rule writes, the scope keeps the values both allow; none left is a refusal.
    const auto narrowed = A::ParseRules(R"({"schema":"gyo.animation_rules","version":1,"rules":[)" +
                                        Rule("shoot", "action", R"(,"when":{"firing":"yes","equipment":["unarmed","pistol"]},"priority":10,"reference":"baked")") + "]}");
    REQUIRE(narrowed.has_value());
    const A::Fragment pistol{&*narrowed, {{"equipment", "pistol"}}, "pistol."};
    const A::CompiledProfile scoped = Compiled(BodyProfile(), std::span(&pistol, 1));
    for (const char* held : {"unarmed", "pistol"}) {
        Input input(scoped);
        input.Set("firing", "yes").Set("equipment", held);
        A::LayerFades fades = A::MakeFades(scoped, 0);
        A::PlaybackPlan plan = A::MakePlan(scoped, 0);
        A::Resolve(scoped, input.At(0.0), fades, plan);
        CHECK(Chosen(scoped, plan, "action") == (std::string(held) == "pistol" ? "pistol.shoot" : "action.shoot"));
    }
    const auto other = A::ParseRules(R"({"schema":"gyo.animation_rules","version":1,"rules":[)" +
                                     Rule("shoot", "action", R"(,"when":{"equipment":"pistol"},"priority":10,"reference":"baked")") + "]}");
    REQUIRE(other.has_value());
    const A::Fragment disjoint{&*other, {{"equipment", "rifle"}}, "rifle."};
    CHECK(Refusal(Read(BodyProfile()), std::span(&disjoint, 1)).code == A::ProfileCode::UnknownValue);
    // Two fragments of one prefix give one id twice.
    const A::Fragment twice[] = {rifle, {&*rules, {{"equipment", "pistol"}}, "rifle."}};
    CHECK(Refusal(Read(BodyProfile()), twice).code == A::ProfileCode::DuplicateId);
}

TEST_CASE("Compile: the compiled profile and every plan do not depend on the order of the rules or the fragments (scenario 6)") {
    const auto rifleRules = A::ParseRules(R"({"schema":"gyo.animation_rules","version":1,"rules":[)" +
                                          Rule("shoot", "action", R"(,"when":{"firing":"yes"},"priority":10,"reference":"baked")") + "," +
                                          Rule("ads", "base", R"(,"when":{"ads":"yes"},"priority":20,"suppresses":["aim"])") + "]}");
    const auto pistolRules = A::ParseRules(R"({"schema":"gyo.animation_rules","version":1,"rules":[)" +
                                           Rule("shoot", "action", R"(,"when":{"firing":"yes"},"priority":10,"reference":"baked")") + "]}");
    REQUIRE(rifleRules.has_value());
    REQUIRE(pistolRules.has_value());
    const std::vector<A::Fragment> fragments{{&*rifleRules, {{"equipment", "rifle"}}, "rifle."},
                                             {&*pistolRules, {{"equipment", "smg"}}, "smg."}};
    const A::ProfileDocument document = Read(BodyProfile());
    const A::CompiledProfile reference = *A::Compile(document, fragments);
    const std::vector<std::byte> bytes = A::CanonicalBytes(reference);
    // The inputs: every value of four dimensions, with the clocks and params fixed.
    const auto plans = [](const A::CompiledProfile& profile) {
        std::vector<A::PlaybackPlan> out;
        for (const char* equipment : {"unarmed", "pistol", "rifle", "smg"}) {
            for (const char* firing : {"no", "yes"}) {
                for (const char* ads : {"no", "yes"}) {
                    for (const char* life : {"alive", "dead"}) {
                        Input input(profile);
                        input.Set("equipment", equipment).Set("firing", firing).Set("ads", ads).Set("life", life).Param("run", 0.3F).Clock("life", 2.5);
                        A::LayerFades fades = A::MakeFades(profile, 2);
                        out.push_back(A::MakePlan(profile, 2));
                        A::Resolve(profile, input.At(1.0), fades, out.back());
                    }
                }
            }
        }
        return out;
    };
    const std::vector<A::PlaybackPlan> expected = plans(reference);
    const auto same = [&](const A::CompiledProfile& profile) {
        if (A::CanonicalBytes(profile) != bytes) return false;
        const std::vector<A::PlaybackPlan> got = plans(profile);
        for (std::size_t i = 0; i < got.size(); ++i) {
            if (!SamePlan(got[i], expected[i])) return false;
        }
        return true;
    };
    // Every order of the two fragments, each with its profile's rules in every order of a small group (the first
    // four rules permuted), then a fixed-seed shuffle of all of them (a larger group).
    std::vector<std::size_t> head{0, 1, 2, 3};
    int checked = 0;
    do {
        for (const bool swapFragments : {false, true}) {
            A::ProfileDocument permuted = document;
            for (std::size_t i = 0; i < head.size(); ++i) permuted.rules[i] = document.rules[head[i]];
            std::vector<A::Fragment> order = fragments;
            if (swapFragments) std::swap(order[0], order[1]);
            const auto compiled = A::Compile(permuted, order);
            REQUIRE(compiled.has_value());
            CHECK(same(*compiled));
            ++checked;
        }
    } while (std::next_permutation(head.begin(), head.end()));
    std::mt19937 random(20261209u);
    for (int round = 0; round < 20; ++round) {
        A::ProfileDocument shuffled = document;
        std::shuffle(shuffled.rules.begin(), shuffled.rules.end(), random);
        const auto compiled = A::Compile(shuffled, fragments);
        REQUIRE(compiled.has_value());
        CHECK(same(*compiled));
        ++checked;
    }
    CHECK(checked == 68);
    // A change that matters shows in the bytes.
    A::ProfileDocument changed = document;
    changed.rules[7].priority = 11;
    CHECK(A::CanonicalBytes(*A::Compile(changed, fragments)) != bytes);
}

TEST_CASE("Compile: a profile with an ADS walk rule replaces the base and takes the aim away while the reload stays (scenario 3)") {
    const std::string reload = Rule("action.reload", "action", R"(,"when":{"firing":"yes","ads":["no","yes"]},"priority":20,"reference":"baked")");
    const std::string adsWalk = Rule("base.ads_walk", "base", R"(,"when":{"ads":"yes"},"priority":20,"suppresses":["aim"])");
    const A::CompiledProfile without = Compiled(BodyProfile(reload));
    const A::CompiledProfile with = Compiled(BodyProfile(reload + "," + adsWalk));
    for (const A::CompiledProfile* profile : {&without, &with}) {
        Input input(*profile);
        input.Set("ads", "yes").Set("firing", "yes");
        A::LayerFades fades = A::MakeFades(*profile, 2);
        A::PlaybackPlan plan = A::MakePlan(*profile, 2);
        A::Resolve(*profile, input.At(0.0), fades, plan);
        const bool ads = profile == &with;
        CHECK(Chosen(*profile, plan, "base") == (ads ? "base.ads_walk" : "base.idle"));
        CHECK(Chosen(*profile, plan, "aim") == (ads ? "" : "aim.neutral"));
        CHECK(Chosen(*profile, plan, "action") == "action.reload");
    }
}

TEST_CASE("Compile: a new equipment value and its rules come from data alone (scenario 8)") {
    // An open dimension takes the new value from a fragment's scope; its rules play where the scope matches.
    const auto rifle = A::ParseRules(R"({"schema":"gyo.animation_rules","version":1,"rules":[)" +
                                     Rule("idle", "base", R"(,"priority":1)") + "," +
                                     Rule("shoot", "action", R"(,"when":{"firing":"yes"},"priority":10,"reference":"baked")") + "]}");
    REQUIRE(rifle.has_value());
    const A::Fragment fragment{&*rifle, {{"equipment", "rifle"}}, "rifle."};
    const A::CompiledProfile profile = Compiled(BodyProfile(), std::span(&fragment, 1));
    Input input(profile);
    input.Set("firing", "yes");
    A::PlaybackPlan plan = A::MakePlan(profile, 2);
    A::LayerFades fades = A::MakeFades(profile, 2);
    A::Resolve(profile, input.At(0.0), fades, plan);
    CHECK(Chosen(profile, plan, "base") == "base.idle");
    CHECK(Chosen(profile, plan, "action") == "action.shoot");
    input.Set("equipment", "rifle");
    fades = A::MakeFades(profile, 2);
    A::Resolve(profile, input.At(0.0), fades, plan);
    CHECK(Chosen(profile, plan, "base") == "rifle.idle");
    CHECK(Chosen(profile, plan, "action") == "rifle.shoot");
}
