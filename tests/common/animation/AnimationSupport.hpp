#pragma once

#include <bit>
#include <cstdint>
#include <ostream>  // doctest streams strings and string views into std::ostream (MSVC: C2027 without it)
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "doctest/doctest.h"
#include "engine/animation/CompiledProfile.hpp"
#include "engine/animation/ProfileDocument.hpp"
#include "engine/animation/Resolve.hpp"

// Profiles written as text for the tests, and the game's input to Resolve by name.

namespace GYO::Test::Animation {

namespace A = GYO::Engine::Animation;

// A body of four layers: base (required: idle, crouch, a jump that takes the gait away, a death that takes every
// other layer away), gait (weighted by move: walk to jog by run), aim (the upper body, still) and action (the upper
// body, additive, fading in 0.1 s: idle, a shot of two variants, a hit). extraRules are appended to its rules.
inline std::string BodyProfile(const std::string& extraRules = "", const std::string& extraDimensions = "") {
    const std::string clip = R"("library":"game.library","clip":)";
    std::string text = R"({"schema":"gyo.animation_profile","version":1,
  "dimensions":[{"name":"stance","values":["stand","crouch"]},{"name":"firing","values":["no","yes"]},
    {"name":"hit","values":["none","body","head"]},{"name":"life","values":["alive","dead"]},
    {"name":"jump","values":["none","air"]},{"name":"ads","values":["no","yes"]},
    {"name":"equipment","values":["unarmed","pistol"],"open":true})" + extraDimensions + R"(],
  "params":["move","run"],"clocks":["life","gait","fire"],"variants":["shot"],
  "layers":[{"name":"base","required":true},{"name":"gait","weight":{"param":"move"}},
    {"name":"aim","mask":"UpperBody"},{"name":"action","mask":"UpperBody","blend":"additive","fade_seconds":0.1}],
  "rules":[
    {"id":"base.idle","layer":"base","source":{"clip":{)" + clip + R"("Idle"},"time":{"mode":"seconds","clock":"life","wrap":"loop"}}},
    {"id":"base.crouch","layer":"base","when":{"stance":"crouch"},"source":{"clip":{)" + clip + R"("CrouchIdle"},"time":{"mode":"seconds","clock":"life","wrap":"loop"}}},
    {"id":"base.jump","layer":"base","when":{"jump":"air"},"priority":10,"suppresses":["gait"],"source":{"clip":{)" + clip + R"("JumpLoop"},"time":{"mode":"seconds","clock":"life","wrap":"loop"}}},
    {"id":"base.dead","layer":"base","when":{"life":"dead"},"priority":100,"suppresses":"*","source":{"clip":{)" + clip + R"("Death"},"time":{"mode":"seconds","clock":"life","wrap":"clamp"}}},
    {"id":"gait.walk","layer":"gait","source":{"blend1d":{"param":"run","points":[{"at":0,"clip":{)" + clip + R"("Walk"}},{"at":1,"clip":{)" + clip + R"("Jog"}}]},"time":{"mode":"phase","clock":"gait"}}},
    {"id":"aim.neutral","layer":"aim","source":{"clip":{)" + clip + R"("AimNeutral"},"time":{"mode":"still","at":0}}},
    {"id":"action.idle","layer":"action","reference":{"same_clip_at":0},"source":{"clip":{)" + clip + R"("Idle"},"time":{"mode":"seconds","clock":"life","wrap":"loop"}}},
    {"id":"action.shoot","layer":"action","when":{"firing":"yes"},"priority":10,"reference":{"same_clip_at":0},"source":{"variants":{"by":"shot","clips":[{)" + clip + R"("ShootA"},{)" + clip + R"("ShootB"}]},"time":{"mode":"progress","clock":"fire"}}},
    {"id":"action.hit","layer":"action","when":{"hit":["body","head"]},"priority":30,"reference":{"same_clip_at":0},"source":{"clip":{)" + clip + R"("Hit"},"time":{"mode":"progress","clock":"fire"}}})";
    if (!extraRules.empty()) text += "," + extraRules;
    return text + "]}";
}

inline A::ProfileDocument Read(const std::string& text) {
    auto document = A::ParseProfile(text);
    INFO(text);
    REQUIRE_MESSAGE(document.has_value(), (document.has_value() ? std::string() : document.error().message + " " + document.error().detail));
    return *std::move(document);
}

inline A::CompiledProfile Compiled(const std::string& text, std::span<const A::Fragment> fragments = {}) {
    auto compiled = A::Compile(Read(text), fragments);
    REQUIRE_MESSAGE(compiled.has_value(), (compiled.has_value() ? std::string() : std::string(A::ToString(compiled.error().code)) + " " + compiled.error().detail));
    return *std::move(compiled);
}

// The game's input by name: every dimension at its first value, every param and clock 0, until set.
class Input final {
public:
    explicit Input(const A::CompiledProfile& profile)
        : profile_(&profile), values_(profile.dimensions.size(), A::ValueId{}), params_(profile.params.size(), 0.0F),
          clocks_(profile.clocks.size(), 0.0), variants_(profile.variants.size(), 0) {}

    Input& Set(const std::string_view dimension, const std::string_view value) {
        const auto d = A::FindDimension(*profile_, dimension);
        REQUIRE(d.has_value());
        const auto v = A::FindValue(*profile_, *d, value);
        REQUIRE(v.has_value());
        values_[static_cast<std::size_t>(*d)] = *v;
        return *this;
    }
    Input& Param(const std::string_view name, const float value) {
        const auto p = A::FindParam(*profile_, name);
        REQUIRE(p.has_value());
        params_[static_cast<std::size_t>(*p)] = value;
        return *this;
    }
    Input& Clock(const std::string_view name, const double value) {
        const auto c = A::FindClock(*profile_, name);
        REQUIRE(c.has_value());
        clocks_[static_cast<std::size_t>(*c)] = value;
        return *this;
    }
    Input& Variant(const std::string_view name, const std::uint32_t value) {
        const auto v = A::FindVariant(*profile_, name);
        REQUIRE(v.has_value());
        variants_[static_cast<std::size_t>(*v)] = value;
        return *this;
    }
    [[nodiscard]] A::ResolveInput At(const double now) const { return {now, values_, params_, clocks_, variants_}; }

private:
    const A::CompiledProfile* profile_;
    std::vector<A::ValueId> values_;
    std::vector<float> params_;
    std::vector<double> clocks_;
    std::vector<std::uint32_t> variants_;
};

// The id of the rule a layer chose, or "" for none.
inline std::string Chosen(const A::CompiledProfile& profile, const A::PlaybackPlan& plan, const std::string_view layer) {
    for (std::size_t l = 0; l < profile.layers.size(); ++l) {
        if (profile.layers[l].name != layer) continue;
        const std::uint32_t rule = plan.layers[l].rule;
        return rule == A::kNone ? std::string() : profile.rules[rule].id;
    }
    FAIL("no layer " << layer);
    return {};
}

inline const A::PlanLayer& LayerOf(const A::CompiledProfile& profile, const A::PlaybackPlan& plan, const std::string_view layer) {
    for (std::size_t l = 0; l < profile.layers.size(); ++l) {
        if (profile.layers[l].name == layer) return plan.layers[l];
    }
    FAIL("no layer " << layer);
    return plan.layers.front();
}

inline std::string ClipOf(const A::CompiledProfile& profile, const A::PlanSample& sample) { return profile.clips[sample.clip].clip; }

inline bool SameBits(const double a, const double b) { return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b); }
inline bool SameBits(const float a, const float b) { return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b); }

inline bool SameSample(const A::PlanSample& a, const A::PlanSample& b) {
    return a.clip == b.clip && a.mode == b.mode && a.wrap == b.wrap && SameBits(a.time, b.time);
}

// Equal plans, field by field and bit for bit.
inline bool SamePlan(const A::PlaybackPlan& a, const A::PlaybackPlan& b) {
    if (a.layers.size() != b.layers.size()) return false;
    for (std::size_t l = 0; l < a.layers.size(); ++l) {
        const A::PlanLayer& x = a.layers[l];
        const A::PlanLayer& y = b.layers[l];
        if (!SameBits(x.weight, y.weight) || x.rule != y.rule || x.suppressed != y.suppressed || x.Entries().size() != y.Entries().size()) return false;
        for (std::size_t e = 0; e < x.Entries().size(); ++e) {
            const A::PlanEntry& p = x.Entries()[e];
            const A::PlanEntry& q = y.Entries()[e];
            if (p.rule != q.rule || !SameBits(p.weight, q.weight) || p.blend != q.blend || p.mask != q.mask ||
                p.sampleCount != q.sampleCount || !SameBits(p.mix, q.mix) || p.reference != q.reference || p.referenceCount != q.referenceCount) {
                return false;
            }
            for (std::uint32_t s = 0; s < p.sampleCount; ++s) {
                if (!SameSample(p.samples[s], q.samples[s])) return false;
            }
            for (std::uint32_t s = 0; s < p.referenceCount; ++s) {
                if (!SameSample(p.referenceSamples[s], q.referenceSamples[s])) return false;
            }
        }
    }
    return true;
}

} // namespace GYO::Test::Animation
