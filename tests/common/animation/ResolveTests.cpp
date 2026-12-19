#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "AnimationSupport.hpp"
#include "AssertTestSupport.hpp"

// Resolve (animation.zh-Hant.md sections 2.3 and 2.4) on profiles written here: which rule each layer plays, the suppressions,
// the samples and their times, the fades and their weights, and the plan's independence from the documents' order.
// Plans only: no skeleton.

using namespace GYO::Test::Animation;

namespace {

A::PlaybackPlan Once(const A::CompiledProfile& profile, const Input& input, const double now = 0.0) {
    A::LayerFades fades = A::MakeFades(profile, 4);
    A::PlaybackPlan plan = A::MakePlan(profile, 4);
    A::Resolve(profile, input.At(now), fades, plan);
    return plan;
}

float Total(const A::PlanLayer& layer) {
    float total = 0.0F;
    for (const A::PlanEntry& e : layer.Entries()) total += e.weight;
    return total;
}

} // namespace

TEST_CASE("Resolve: each layer plays its best matching rule: priority first and then the more specific") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    Input input(profile);
    A::PlaybackPlan plan = Once(profile, input);
    CHECK(Chosen(profile, plan, "base") == "base.idle");
    CHECK(Chosen(profile, plan, "gait") == "gait.walk");
    CHECK(Chosen(profile, plan, "aim") == "aim.neutral");
    CHECK(Chosen(profile, plan, "action") == "action.idle");
    // More specific.
    input.Set("stance", "crouch");
    CHECK(Chosen(profile, Once(profile, input), "base") == "base.crouch");
    // Higher priority beats more specific; and the jump takes the gait away.
    input.Set("jump", "air");
    plan = Once(profile, input);
    CHECK(Chosen(profile, plan, "base") == "base.jump");
    CHECK(Chosen(profile, plan, "gait").empty());
    CHECK(LayerOf(profile, plan, "gait").suppressed);
    CHECK(LayerOf(profile, plan, "gait").Entries().empty());
    CHECK_FALSE(LayerOf(profile, plan, "aim").suppressed);
    // A hit (priority 30) over a shot (10).
    input.Set("jump", "none").Set("firing", "yes");
    CHECK(Chosen(profile, Once(profile, input), "action") == "action.shoot");
    input.Set("hit", "head");
    CHECK(Chosen(profile, Once(profile, input), "action") == "action.hit");
    // The death takes every other layer away.
    input.Set("life", "dead");
    plan = Once(profile, input);
    CHECK(Chosen(profile, plan, "base") == "base.dead");
    for (const char* layer : {"gait", "aim", "action"}) {
        CHECK(Chosen(profile, plan, layer).empty());
        CHECK(LayerOf(profile, plan, layer).suppressed);
    }
    CHECK_FALSE(LayerOf(profile, plan, "base").suppressed);
}

TEST_CASE("Resolve: a layer that is taken away takes nothing away itself") {
    // a takes b away, b takes c away: while a's rule plays, b has none, so c keeps its rule. The layers are listed
    // c, b, a: the suppressions follow who may take whom away, not the layers' order.
    const std::string clip = R"({"clip":{"library":"l","clip":"c"},"time":{"mode":"still","at":0}})";
    const std::string text = R"({"schema":"gyo.animation_profile","version":1,
      "dimensions":[{"name":"on","values":["no","yes"]}],
      "layers":[{"name":"c"},{"name":"b"},{"name":"a"}],
      "rules":[{"id":"a.on","layer":"a","when":{"on":"yes"},"suppresses":["b"],"source":)" + clip + R"(},
               {"id":"b.any","layer":"b","suppresses":["c"],"source":)" + clip + R"(},
               {"id":"c.any","layer":"c","source":)" + clip + R"(}]})";
    const A::CompiledProfile profile = Compiled(text);
    Input input(profile);
    A::PlaybackPlan plan = Once(profile, input);
    CHECK(Chosen(profile, plan, "a").empty());
    CHECK(Chosen(profile, plan, "b") == "b.any");
    CHECK(Chosen(profile, plan, "c").empty());
    CHECK(LayerOf(profile, plan, "c").suppressed);
    input.Set("on", "yes");
    plan = Once(profile, input);
    CHECK(Chosen(profile, plan, "a") == "a.on");
    CHECK(Chosen(profile, plan, "b").empty());
    CHECK(Chosen(profile, plan, "c") == "c.any");
    CHECK_FALSE(LayerOf(profile, plan, "c").suppressed);
}

TEST_CASE("Resolve: times by mode") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    Input input(profile);
    input.Clock("life", 12.75).Clock("gait", 3.25).Clock("fire", 1.5).Set("firing", "yes");
    const A::PlaybackPlan plan = Once(profile, input);
    // Seconds: the clock, with the rule's wrap.
    const A::PlanSample idle = LayerOf(profile, plan, "base").Entries().back().samples[0];
    CHECK(ClipOf(profile, idle) == "Idle");
    CHECK(idle.mode == A::SampleTime::Seconds);
    CHECK(idle.wrap == GYO::Engine::Math::TimeWrap::Loop);
    CHECK(idle.time == 12.75);
    // Phase: the clock's fraction, looping.
    const A::PlanSample walk = LayerOf(profile, plan, "gait").Entries().back().samples[0];
    CHECK(walk.mode == A::SampleTime::Normalized);
    CHECK(walk.wrap == GYO::Engine::Math::TimeWrap::Loop);
    CHECK(walk.time == 0.25);
    // Progress: held to 0..1.
    const A::PlanSample shot = LayerOf(profile, plan, "action").Entries().back().samples[0];
    CHECK(shot.mode == A::SampleTime::Normalized);
    CHECK(shot.wrap == GYO::Engine::Math::TimeWrap::Clamp);
    CHECK(shot.time == 1.0);
    // Still: the rule's time.
    const A::PlanSample aim = LayerOf(profile, plan, "aim").Entries().back().samples[0];
    CHECK(aim.mode == A::SampleTime::Normalized);
    CHECK(aim.time == 0.0);
    input.Clock("fire", -0.5).Clock("gait", -0.25);
    const A::PlaybackPlan before = Once(profile, input);
    CHECK(LayerOf(profile, before, "action").Entries().back().samples[0].time == 0.0);
    CHECK(LayerOf(profile, before, "gait").Entries().back().samples[0].time == 0.75);
}

TEST_CASE("Resolve: a 1D blend gives the two points around the param and their mix") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    Input input(profile);
    const auto entry = [&](const float run) {
        input.Param("run", run);
        return LayerOf(profile, Once(profile, input), "gait").Entries().back();
    };
    A::PlanEntry e = entry(0.25F);
    REQUIRE(e.sampleCount == 2);
    CHECK(ClipOf(profile, e.samples[0]) == "Walk");
    CHECK(ClipOf(profile, e.samples[1]) == "Jog");
    CHECK(e.mix == doctest::Approx(0.25F));
    // At or beyond the ends: one point.
    for (const float run : {0.0F, -1.0F}) {
        e = entry(run);
        CHECK(e.sampleCount == 1);
        CHECK(ClipOf(profile, e.samples[0]) == "Walk");
    }
    for (const float run : {1.0F, 2.0F}) {
        e = entry(run);
        CHECK(e.sampleCount == 1);
        CHECK(ClipOf(profile, e.samples[0]) == "Jog");
    }
    // Three points: the segment the param is in.
    const std::string three = R"({"id":"gait.three","layer":"gait","when":{"stance":"crouch"},"source":{"blend1d":{"param":"run","points":[
        {"at":-1,"clip":{"library":"l","clip":"Up"}},{"at":0,"clip":{"library":"l","clip":"Mid"}},{"at":2,"clip":{"library":"l","clip":"Down"}}]},
        "time":{"mode":"still","at":0}}})";
    const A::CompiledProfile withThree = Compiled(BodyProfile(three));
    Input crouched(withThree);
    crouched.Set("stance", "crouch").Param("run", 0.5F);
    const A::PlanEntry mid = LayerOf(withThree, Once(withThree, crouched), "gait").Entries().back();
    REQUIRE(mid.sampleCount == 2);
    CHECK(ClipOf(withThree, mid.samples[0]) == "Mid");
    CHECK(ClipOf(withThree, mid.samples[1]) == "Down");
    CHECK(mid.mix == doctest::Approx(0.25F));
}

TEST_CASE("Resolve: variants pick by value mod count and references follow the rule") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    Input input(profile);
    input.Set("firing", "yes");
    for (const std::uint32_t variant : {0u, 1u, 2u, 7u}) {
        input.Variant("shot", variant);
        const A::PlanEntry e = LayerOf(profile, Once(profile, input), "action").Entries().back();
        CHECK(ClipOf(profile, e.samples[0]) == (variant % 2 == 0 ? "ShootA" : "ShootB"));
        // same_clip_at: the same clip at the reference's time.
        REQUIRE(e.reference == std::optional<A::ReferenceKind>(A::ReferenceKind::SameClipAt));
        REQUIRE(e.referenceCount == 1);
        CHECK(e.referenceSamples[0].clip == e.samples[0].clip);
        CHECK(e.referenceSamples[0].mode == A::SampleTime::Normalized);
        CHECK(e.referenceSamples[0].time == 0.0);
        CHECK(e.blend == A::Blend::Additive);
    }
    // clip_at and baked; an override rule has none.
    const std::string more = R"({"id":"action.other","layer":"action","when":{"ads":"yes"},"priority":5,"reference":{"clip_at":{"library":"l","clip":"Ref","at":0.5}},
        "source":{"clip":{"library":"l","clip":"Aim"},"time":{"mode":"still","at":0}}},
      {"id":"action.baked","layer":"action","when":{"stance":"crouch"},"priority":6,"reference":"baked",
        "source":{"clip":{"library":"l","clip":"Delta"},"time":{"mode":"still","at":0}}})";
    const A::CompiledProfile withMore = Compiled(BodyProfile(more));
    Input other(withMore);
    other.Set("ads", "yes");
    A::PlanEntry e = LayerOf(withMore, Once(withMore, other), "action").Entries().back();
    REQUIRE(e.referenceCount == 1);
    CHECK(ClipOf(withMore, e.referenceSamples[0]) == "Ref");
    CHECK(e.referenceSamples[0].time == doctest::Approx(0.5));
    other.Set("ads", "no").Set("stance", "crouch");
    e = LayerOf(withMore, Once(withMore, other), "action").Entries().back();
    CHECK(e.reference == std::optional<A::ReferenceKind>(A::ReferenceKind::Baked));
    CHECK(e.referenceCount == 0);
    const A::PlanEntry base = LayerOf(withMore, Once(withMore, other), "base").Entries().back();
    CHECK(base.blend == A::Blend::Override);
    CHECK_FALSE(base.reference.has_value());
    // An additive 1D blend with same_clip_at: each of its two samples has its own reference.
    const std::string lean = R"({"id":"action.lean","layer":"action","when":{"ads":"yes"},"priority":5,"reference":{"same_clip_at":0.5},
        "source":{"blend1d":{"param":"run","points":[{"at":0,"clip":{"library":"l","clip":"LeanL"}},{"at":1,"clip":{"library":"l","clip":"LeanR"}}]},
                  "time":{"mode":"phase","clock":"gait"}}})";
    const A::CompiledProfile withLean = Compiled(BodyProfile(lean));
    Input leaning(withLean);
    leaning.Set("ads", "yes").Param("run", 0.25F);
    e = LayerOf(withLean, Once(withLean, leaning), "action").Entries().back();
    REQUIRE(e.sampleCount == 2);
    REQUIRE(e.referenceCount == 2);
    CHECK(ClipOf(withLean, e.referenceSamples[0]) == "LeanL");
    CHECK(ClipOf(withLean, e.referenceSamples[1]) == "LeanR");
    CHECK(e.referenceSamples[1].time == doctest::Approx(0.5));
}

TEST_CASE("Resolve: a layer's weight is its number or its param and an entry carries its rule's mask") {
    const std::string own = R"({"id":"action.arm","layer":"action","when":{"ads":"yes"},"priority":5,"mask":"RightArm","reference":"baked",
        "source":{"clip":{"library":"l","clip":"Arm"},"time":{"mode":"still","at":0}}})";
    const A::CompiledProfile profile = Compiled(BodyProfile(own));
    Input input(profile);
    input.Param("move", 0.4F);
    A::PlaybackPlan plan = Once(profile, input);
    CHECK(LayerOf(profile, plan, "gait").weight == 0.4F);
    CHECK(LayerOf(profile, plan, "base").weight == 1.0F);
    REQUIRE(profile.masks == std::vector<std::string>{"RightArm", "UpperBody"});
    CHECK(LayerOf(profile, plan, "base").Entries().back().mask == A::kNone);
    CHECK(LayerOf(profile, plan, "action").Entries().back().mask == 1u);
    input.Set("ads", "yes");
    plan = Once(profile, input);
    CHECK(LayerOf(profile, plan, "action").Entries().back().mask == 0u);
}

TEST_CASE("Resolve: a changed rule fades out over the new rule's fade time and switches weigh by their fade-ins") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    A::LayerFades fades = A::MakeFades(profile, 4);
    A::PlaybackPlan plan = A::MakePlan(profile, 4);
    Input input(profile);
    A::Resolve(profile, input.At(1.0), fades, plan);
    REQUIRE(LayerOf(profile, plan, "action").Entries().size() == 1);
    CHECK(LayerOf(profile, plan, "action").Entries()[0].weight == 1.0F);
    // The shot replaces the idle at 2.0; the action layer's fade time is 0.1.
    input.Set("firing", "yes");
    A::Resolve(profile, input.At(2.0), fades, plan);
    const A::PlanLayer* action = &LayerOf(profile, plan, "action");
    REQUIRE(action->Entries().size() == 2);
    CHECK(profile.rules[action->Entries()[0].rule].id == "action.idle");
    CHECK(action->Entries()[0].weight == 1.0F);
    CHECK(profile.rules[action->Entries()[1].rule].id == "action.shoot");
    CHECK(action->Entries()[1].weight == 0.0F);
    A::Resolve(profile, input.At(2.025), fades, plan);
    CHECK(action->Entries()[0].weight == doctest::Approx(0.75F));
    CHECK(action->Entries()[1].weight == doctest::Approx(0.25F));
    A::Resolve(profile, input.At(2.11), fades, plan);
    REQUIRE(action->Entries().size() == 1);
    CHECK(profile.rules[action->Entries()[0].rule].id == "action.shoot");
    CHECK(action->Entries()[0].weight == 1.0F);
    // A second change while the first still fades: the new switch fades in from 0 and every weight stays as it was;
    // from the newest switch back, each incoming rule takes its fade-in of what is left, the oldest the rest.
    input.Set("hit", "body");
    A::Resolve(profile, input.At(3.0), fades, plan);
    A::Resolve(profile, input.At(3.05), fades, plan);
    const float hitBefore = action->Entries()[1].weight;
    CHECK(hitBefore == doctest::Approx(0.5F));
    input.Set("hit", "none").Set("firing", "no");
    A::Resolve(profile, input.At(3.05), fades, plan);
    action = &LayerOf(profile, plan, "action");
    REQUIRE(action->Entries().size() == 3);
    CHECK(profile.rules[action->Entries()[0].rule].id == "action.shoot");
    CHECK(profile.rules[action->Entries()[1].rule].id == "action.hit");
    CHECK(profile.rules[action->Entries()[2].rule].id == "action.idle");
    CHECK(action->Entries()[2].weight == 0.0F);
    CHECK(action->Entries()[1].weight == hitBefore);
    CHECK(action->Entries()[0].weight == doctest::Approx(0.5F));
    // At 3.08: idle 0.3; hit 0.8 of the 0.7 left; shoot the rest.
    A::Resolve(profile, input.At(3.08), fades, plan);
    CHECK(action->Entries()[2].weight == doctest::Approx(0.3F));
    CHECK(action->Entries()[1].weight == doctest::Approx(0.56F));
    CHECK(action->Entries()[0].weight == doctest::Approx(0.14F));
    CHECK(Total(*action) == doctest::Approx(1.0F));
    // Once the hit has faded in fully, the shot is dropped.
    A::Resolve(profile, input.At(3.11), fades, plan);
    REQUIRE(action->Entries().size() == 2);
    CHECK(profile.rules[action->Entries()[0].rule].id == "action.hit");
}

TEST_CASE("Resolve: a switch fades in over the incoming rule's own fade time, or the layer's when it has none") {
    // The action layer fades in 0.1 s; a flinch at a head hit fades in 0.05 s.
    const A::CompiledProfile profile = Compiled(BodyProfile(
        R"({"id":"action.flinch","layer":"action","when":{"hit":"head"},"priority":40,"reference":"baked","fade_seconds":0.05,
            "source":{"clip":{"library":"game.library","clip":"Flinch"},"time":{"mode":"still","at":0}}})"));
    A::LayerFades fades = A::MakeFades(profile, 2);
    A::PlaybackPlan plan = A::MakePlan(profile, 2);
    Input input(profile);
    A::Resolve(profile, input.At(1.0), fades, plan);
    input.Set("hit", "head");
    A::Resolve(profile, input.At(2.0), fades, plan);
    A::Resolve(profile, input.At(2.025), fades, plan);
    const A::PlanLayer& action = LayerOf(profile, plan, "action");
    REQUIRE(action.Entries().size() == 2);
    CHECK(profile.rules[action.Entries()[1].rule].id == "action.flinch");
    CHECK(action.Entries()[1].weight == doctest::Approx(0.5F));
    // Back to idle, which has no fade time of its own: the layer's 0.1 s, not the flinch's.
    input.Set("hit", "none");
    A::Resolve(profile, input.At(3.0), fades, plan);
    A::Resolve(profile, input.At(3.05), fades, plan);
    REQUIRE(action.Entries().size() == 2);
    CHECK(profile.rules[action.Entries()[1].rule].id == "action.idle");
    CHECK(action.Entries()[1].weight == doctest::Approx(0.5F));
}

TEST_CASE("Resolve: a fade time of 0 or a capacity of 0 switches at once") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    for (const std::size_t capacity : {std::size_t{0}, std::size_t{4}}) {
        A::LayerFades fades = A::MakeFades(profile, capacity);
        A::PlaybackPlan plan = A::MakePlan(profile, capacity);
        Input input(profile);
        A::Resolve(profile, input.At(0.0), fades, plan);
        // The base layer's fade time is 0.
        input.Set("stance", "crouch");
        A::Resolve(profile, input.At(1.0), fades, plan);
        REQUIRE(LayerOf(profile, plan, "base").Entries().size() == 1);
        CHECK(LayerOf(profile, plan, "base").Entries()[0].weight == 1.0F);
        input.Set("firing", "yes");
        A::Resolve(profile, input.At(2.0), fades, plan);
        CHECK(LayerOf(profile, plan, "action").Entries().size() == (capacity == 0 ? 1u : 2u));
    }
}

TEST_CASE("Resolve: a full layer drops its oldest fading rule") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    A::LayerFades fades = A::MakeFades(profile, 2);
    A::PlaybackPlan plan = A::MakePlan(profile, 2);
    Input input(profile);
    A::Resolve(profile, input.At(0.0), fades, plan);                          // idle
    A::Resolve(profile, input.Set("firing", "yes").At(0.01), fades, plan);    // shoot, idle fading
    A::Resolve(profile, input.Set("hit", "body").At(0.02), fades, plan);      // hit, idle and shoot fading
    A::Resolve(profile, input.Set("hit", "none").At(0.03), fades, plan);      // shoot, idle dropped
    const A::PlanLayer& action = LayerOf(profile, plan, "action");
    REQUIRE(action.Entries().size() == 3);
    CHECK(profile.rules[action.Entries()[0].rule].id == "action.shoot");
    CHECK(profile.rules[action.Entries()[1].rule].id == "action.hit");
    CHECK(profile.rules[action.Entries()[2].rule].id == "action.shoot");
    CHECK(fades.layers[3].Fading().size() == 2);
    CHECK(Total(action) == doctest::Approx(1.0F));
}

TEST_CASE("Resolve: a layer that loses its rule fades it out over the layer's fade time and its weights add up to less than 1") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    A::LayerFades fades = A::MakeFades(profile, 4);
    A::PlaybackPlan plan = A::MakePlan(profile, 4);
    Input input(profile);
    A::Resolve(profile, input.At(0.0), fades, plan);
    input.Set("life", "dead");
    A::Resolve(profile, input.At(1.0), fades, plan);
    A::Resolve(profile, input.At(1.04), fades, plan);
    const A::PlanLayer& action = LayerOf(profile, plan, "action");
    CHECK(action.rule == A::kNone);
    REQUIRE(action.Entries().size() == 1);
    CHECK(profile.rules[action.Entries()[0].rule].id == "action.idle");
    CHECK(action.Entries()[0].weight == doctest::Approx(0.6F));
    A::Resolve(profile, input.At(1.11), fades, plan);
    CHECK(action.Entries().empty());
    // The rule coming back fades in over the lower layers, from nothing.
    input.Set("life", "alive");
    A::Resolve(profile, input.At(2.0), fades, plan);
    A::Resolve(profile, input.At(2.05), fades, plan);
    REQUIRE(action.Entries().size() == 1);
    CHECK(action.Entries()[0].weight == doctest::Approx(0.5F));
}

TEST_CASE("Resolve: switching swept at 1/240 s moves no weight faster than the fade allows (scenario 4)") {
    const double step = 1.0 / 240.0;
    // Each case: the most any rule's weight moves in one step, divided by the switches fading in over that step. Each
    // fading switch moves a weight by at most step / 0.1 (plus the float rounding); with a fade of 0, every switch is
    // a jump of 1 (the negative control).
    const auto worstStep = [&](const std::string& fade, const std::size_t capacity) {
        std::string text = BodyProfile(
            R"({"id":"action.pistol","layer":"action","when":{"equipment":"pistol"},"priority":5,"reference":"baked",
                "source":{"clip":{"library":"game.library","clip":"PistolIdle"},"time":{"mode":"still","at":0}}})");
        const std::string from = R"("blend":"additive","fade_seconds":0.1})";
        text.replace(text.find(from), from.size(), R"("blend":"additive","fade_seconds":)" + fade + "}");
        const A::CompiledProfile profile = Compiled(text);
        A::LayerFades fades = A::MakeFades(profile, capacity);
        A::PlaybackPlan plan = A::MakePlan(profile, capacity);
        Input input(profile);
        const std::size_t action = static_cast<std::size_t>(&LayerOf(profile, plan, "action") - plan.layers.data());
        std::vector<float> last;  // the weight of each rule in the action layer
        std::size_t lastFading = 0;
        float worst = 0.0F;
        for (int i = 0; i < 720; ++i) {
            const double now = i * step;
            // Switches: the shot on at 0.25 s, a hit from 0.3 s to 0.32 s, the shot off at 0.6 s, on again at 0.62 s,
            // four switches within one fade around 1.5 s (the fourth finds three fading rules), death from 2 s to
            // 2.05 s (the layer is taken away: it fades to no rule and back), and the pistol from 2.4 s to 2.45 s.
            const bool firing = (now >= 0.25 && now < 0.6) || (now >= 0.62 && now < 1.5) || (now >= 1.51 && now < 1.52);
            const bool hit = (now >= 0.3 && now < 0.32) || (now >= 1.505 && now < 1.515);
            const bool dead = now >= 2.0 && now < 2.05;
            const bool pistol = now >= 2.4 && now < 2.45;
            input.Set("firing", firing ? "yes" : "no").Set("hit", hit ? "body" : "none").Set("life", dead ? "dead" : "alive");
            input.Set("equipment", pistol ? "pistol" : "unarmed");
            A::Resolve(profile, input.At(now), fades, plan);
            std::vector<float> weights(profile.rules.size(), 0.0F);
            for (const A::PlanEntry& e : LayerOf(profile, plan, "action").Entries()) weights[e.rule] += e.weight;
            const std::size_t fading = fades.layers[action].Fading().size();
            if (!last.empty()) {
                const float switches = static_cast<float>(std::max<std::size_t>({lastFading, fading, 1}));
                for (std::size_t r = 0; r < weights.size(); ++r) {
                    worst = std::max(worst, std::fabs(weights[r] - last[r]) / switches);
                }
            }
            last = weights;
            lastFading = fading;
        }
        return worst;
    };
    const float bound = static_cast<float>(step / 0.1) + 1e-5F;
    // A switch moves nothing when it happens; over each step after, it moves at most step / 0.1.
    const float smooth = worstStep("0.1", 4);
    INFO("worst step with a fade of 0.1 s and room for every switch: " << smooth);
    CHECK(smooth <= bound);
    // With room for three, the fourth switch drops the oldest fading rule and what it had left goes at once
    // (the declared cost of a fixed capacity); a fade of 0 jumps by 1 on every switch (the negative control).
    CHECK(worstStep("0.1", 3) > bound);
    CHECK(worstStep("0", 4) == 1.0F);
}

TEST_CASE("Resolve: the same inputs from the same fades give the same plan bit for bit") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    const auto run = [&profile] {
        A::LayerFades fades = A::MakeFades(profile, 3);
        A::PlaybackPlan plan = A::MakePlan(profile, 3);
        Input input(profile);
        input.Param("run", 0.37F).Param("move", 0.8F).Clock("life", 3.3).Clock("gait", 1.7).Clock("fire", 0.4);
        A::Resolve(profile, input.At(1.0), fades, plan);
        A::Resolve(profile, input.Set("firing", "yes").At(1.03), fades, plan);
        A::Resolve(profile, input.Set("hit", "head").At(1.07), fades, plan);
        return plan;
    };
    const A::PlaybackPlan first = run();
    CHECK(SamePlan(first, run()));
    CHECK(LayerOf(profile, first, "action").Entries().size() == 3);
}

TEST_CASE("Resolve: copies of the fades and of the plan run on as the originals do") {
    // A match resolves on a copy of a player's fades to pose the hit shapes without moving them.
    const A::CompiledProfile profile = Compiled(BodyProfile());
    A::LayerFades fades = A::MakeFades(profile, 3);
    A::PlaybackPlan plan = A::MakePlan(profile, 3);
    Input input(profile);
    A::Resolve(profile, input.At(1.0), fades, plan);
    A::Resolve(profile, input.Set("firing", "yes").At(1.03), fades, plan);
    A::LayerFades fadesCopy = fades;
    A::PlaybackPlan planCopy = plan;
    input.Set("hit", "head");
    A::Resolve(profile, input.At(1.07), fades, plan);
    A::Resolve(profile, input.At(1.07), fadesCopy, planCopy);
    CHECK(SamePlan(plan, planCopy));
    CHECK(LayerOf(profile, planCopy, "action").Entries().size() == 3);
}

TEST_CASE("Resolve: spans of other sizes and values out of range are a Programmer Error") {
    const A::CompiledProfile profile = Compiled(BodyProfile());
    A::LayerFades fades = A::MakeFades(profile, 1);
    A::PlaybackPlan plan = A::MakePlan(profile, 1);
    Input input(profile);
    A::ResolveInput short_ = input.At(0.0);
    short_.params = short_.params.first(1);
    GYO_CHECK_ASSERTS(A::Resolve(profile, short_, fades, plan));
    std::vector<A::ValueId> values(profile.dimensions.size(), A::ValueId{});
    values[0] = static_cast<A::ValueId>(2);  // stance has two values
    A::ResolveInput outOfRange = input.At(0.0);
    outOfRange.values = values;
    GYO_CHECK_ASSERTS(A::Resolve(profile, outOfRange, fades, plan));
    A::PlaybackPlan other;
    GYO_CHECK_ASSERTS(A::Resolve(profile, input.At(0.0), fades, other));
}
