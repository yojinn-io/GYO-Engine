#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "engine/animation/CompiledProfile.hpp"
#include "engine/math/scalar/Keyframes.hpp"

// Each step's choice (docs/architecture/target/v2/animation.zh-Hant.md section 2.3): the game gives the dimensions'
// values, the parameters, the clocks and the variants; Resolve picks each layer's rule, applies the suppressions,
// moves the fades and writes the playback plan: per layer the clips to sample, at which times, with which weights.
// It knows no skeleton and no clip's length: the plan is data, read by animation_model's Evaluate or by an author's
// own code (who may also fill a plan without Resolve).

namespace GYO::Engine::Animation {

struct ResolveInput final {
    double now = 0.0;                        // the caller's seconds (a tick's time); the fades are measured in it
    std::span<const ValueId> values;         // one per dimension
    std::span<const float> params;           // one per param
    std::span<const double> clocks;          // one per clock
    std::span<const std::uint32_t> variants;  // one per variant
};

// A rule that was replaced and still fades out (kNone: the layer had no rule), with the switch that replaced it: when
// it happened and the time the incoming rule takes to fade in.
struct FadingRule final {
    std::uint32_t rule = kNone;
    double since = 0.0;
    float fadeSeconds = 0.0F;
};

struct LayerFade final {
    std::uint32_t current = kNone;  // the layer's rule; kNone: none (taken away, or no rule matches)
    std::size_t count = 0;          // fading rules in use, at the front of slots
    // The capacity's slots, sized once by MakeFades; a copy keeps them, so Resolve can run on a copy too.
    std::vector<FadingRule> slots;
    // Oldest first.
    [[nodiscard]] std::span<const FadingRule> Fading() const noexcept { return {slots.data(), count}; }
};

// Each entity's fade state, kept by the game between steps (Bevy's AnimationTransitions, transition.rs:33-36).
struct LayerFades final {
    std::size_t capacity = 0;  // fading rules per layer; a full layer drops its oldest
    std::vector<LayerFade> layers;
    // False until the first Resolve, which starts every layer at its rule without a fade.
    bool started = false;
};

// What a sample's time is.
enum class SampleTime : std::uint8_t {
    // Seconds, with the wrap for times past the clip's ends.
    Seconds = 1,
    // A fraction of the clip's duration, already wrapped or held to 0..1.
    Normalized = 2,
};

struct PlanSample final {
    std::uint32_t clip = 0;  // into CompiledProfile::clips
    SampleTime mode = SampleTime::Seconds;
    Math::TimeWrap wrap = Math::TimeWrap::Clamp;
    double time = 0.0;
};

// One rule's part of a layer: its samples (two for a 1D blend: mixed from the first toward the second by mix), its
// weight among the layer's entries, and for an additive rule the reference samples (none for a baked reference).
struct PlanEntry final {
    std::uint32_t rule = 0;
    float weight = 0.0F;
    Blend blend = Blend::Override;
    std::uint32_t mask = kNone;  // into CompiledProfile::masks; kNone: the whole body
    std::array<PlanSample, 2> samples{};
    std::uint32_t sampleCount = 0;
    float mix = 0.0F;
    std::optional<ReferenceKind> reference;
    std::array<PlanSample, 2> referenceSamples{};
    std::uint32_t referenceCount = 0;
};

struct PlanLayer final {
    float weight = 1.0F;
    std::uint32_t rule = kNone;  // the rule chosen this step, kNone: none
    bool suppressed = false;     // taken away by another layer's rule this step
    std::size_t count = 0;          // entries in use, at the front of slots
    std::vector<PlanEntry> slots;   // capacity + 1, sized once by MakePlan; a copy keeps them
    // Oldest fading rule first, the chosen rule (if any) last. Their weights add up to 1, or to less while the layer
    // fades from or to having no rule.
    [[nodiscard]] std::span<const PlanEntry> Entries() const noexcept { return {slots.data(), count}; }
};

// One per layer, in the profile's layer order.
struct PlaybackPlan final {
    std::vector<PlanLayer> layers;
};

// Sized once for a profile: Resolve then allocates nothing, also on copies of them. One plan may serve every entity
// whose fades have at most its capacity.
[[nodiscard]] LayerFades MakeFades(const CompiledProfile& profile, std::size_t capacityPerLayer);
[[nodiscard]] PlaybackPlan MakePlan(const CompiledProfile& profile, std::size_t capacityPerLayer);

// Picks each layer's first matching rule, takes away the suppressed layers (in suppressionOrder: a suppressed
// layer's rule takes nothing away), moves the fades and writes the samples. A changed rule (or none) fades in over
// its fade time, or the layer's when it is none; the replaced one is kept with that switch (a full layer drops its
// oldest; a fade time of 0, a capacity of 0 or the first Resolve keep nothing). Weights, from the newest switch
// back: each switch's incoming rule takes its fade-in, (now - since) / fadeSeconds held to 0..1, of what is left, and
// the oldest rule the rest; a switch that has faded in fully removes everything older. So a switch moves no weight
// when it happens, also while an earlier switch still fades. The input's spans have one element per dimension, param,
// clock and variant, values in range; fades and plan are made for the profile (MakeFades, MakePlan): otherwise a
// Programmer Error.
void Resolve(const CompiledProfile& profile, const ResolveInput& input, LayerFades& fades, PlaybackPlan& out);

} // namespace GYO::Engine::Animation
