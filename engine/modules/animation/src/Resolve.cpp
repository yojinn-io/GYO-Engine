#include "engine/animation/Resolve.hpp"

#include <algorithm>
#include <cmath>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Animation {
namespace {

bool Matches(const CompiledRule& rule, const std::span<const ValueId> values) noexcept {
    for (const Condition& condition : rule.when) {
        if (!condition.Has(static_cast<std::size_t>(values[condition.dimension]))) return false;
    }
    return true;
}

std::uint32_t Choose(const CompiledProfile& profile, const CompiledLayer& layer, const std::span<const ValueId> values) noexcept {
    for (const std::uint32_t r : layer.rules) {
        if (Matches(profile.rules[r], values)) return r;
    }
    return kNone;
}

// How far the switch that replaced a fading rule has faded in: 0 when it happened, 1 once its fade time has passed.
float FadeIn(const FadingRule& fading, const double now) noexcept {
    const double in = (now - fading.since) / static_cast<double>(fading.fadeSeconds);
    return static_cast<float>(std::clamp(in, 0.0, 1.0));
}

// The clip held at a fraction at of its duration.
PlanSample StillSample(const std::uint32_t clip, const float at) noexcept {
    PlanSample sample;
    sample.clip = clip;
    sample.mode = SampleTime::Normalized;
    sample.time = at;
    return sample;
}

PlanSample Sample(const std::uint32_t clip, const CompiledTime& time, const ResolveInput& input) noexcept {
    if (time.mode == TimeMode::Still) return StillSample(clip, time.at);
    PlanSample sample;
    sample.clip = clip;
    sample.wrap = time.wrap;
    switch (time.mode) {
    case TimeMode::Seconds:
        sample.mode = SampleTime::Seconds;
        sample.time = input.clocks[time.clock];
        break;
    case TimeMode::Phase: {
        const double clock = input.clocks[time.clock];
        sample.mode = SampleTime::Normalized;
        sample.time = clock - std::floor(clock);
        break;
    }
    case TimeMode::Progress:
        sample.mode = SampleTime::Normalized;
        sample.time = std::clamp(input.clocks[time.clock], 0.0, 1.0);
        break;
    case TimeMode::Still:
        break;
    }
    return sample;
}

// The entry's samples and their mix, and its reference samples.
void FillEntry(const CompiledProfile& profile, const std::uint32_t index, const ResolveInput& input, PlanEntry& entry) noexcept {
    const CompiledRule& rule = profile.rules[index];
    const CompiledSource& source = rule.source;
    entry.rule = index;
    entry.blend = rule.blend;
    entry.mask = rule.mask;
    entry.mix = 0.0F;
    switch (source.kind) {
    case SourceKind::Clip:
        entry.samples[0] = Sample(source.clips[0], source.time, input);
        entry.sampleCount = 1;
        break;
    case SourceKind::Variants: {
        const std::uint32_t pick = input.variants[source.variant] % static_cast<std::uint32_t>(source.clips.size());
        entry.samples[0] = Sample(source.clips[pick], source.time, input);
        entry.sampleCount = 1;
        break;
    }
    case SourceKind::Blend1D: {
        const float p = input.params[source.param];
        const std::vector<CompiledPoint>& points = source.points;
        if (!(p > points.front().at)) {
            entry.samples[0] = Sample(points.front().clip, source.time, input);
            entry.sampleCount = 1;
        } else if (!(p < points.back().at)) {
            entry.samples[0] = Sample(points.back().clip, source.time, input);
            entry.sampleCount = 1;
        } else {
            std::size_t i = 1;
            while (!(p < points[i].at)) ++i;
            entry.samples[0] = Sample(points[i - 1].clip, source.time, input);
            entry.samples[1] = Sample(points[i].clip, source.time, input);
            entry.sampleCount = 2;
            entry.mix = (p - points[i - 1].at) / (points[i].at - points[i - 1].at);
        }
        break;
    }
    }
    entry.reference = rule.reference.kind;
    entry.referenceCount = 0;
    if (!rule.reference.kind) return;
    switch (*rule.reference.kind) {
    case ReferenceKind::SameClipAt:
        for (std::uint32_t s = 0; s < entry.sampleCount; ++s) entry.referenceSamples[s] = StillSample(entry.samples[s].clip, rule.reference.at);
        entry.referenceCount = entry.sampleCount;
        break;
    case ReferenceKind::ClipAt:
        entry.referenceSamples[0] = StillSample(rule.reference.clip, rule.reference.at);
        entry.referenceCount = 1;
        break;
    case ReferenceKind::Baked: break;
    }
}

} // namespace

LayerFades MakeFades(const CompiledProfile& profile, const std::size_t capacityPerLayer) {
    LayerFades fades;
    fades.capacity = capacityPerLayer;
    fades.layers.resize(profile.layers.size());
    for (LayerFade& layer : fades.layers) layer.slots.resize(capacityPerLayer);
    return fades;
}

PlaybackPlan MakePlan(const CompiledProfile& profile, const std::size_t capacityPerLayer) {
    PlaybackPlan plan;
    plan.layers.resize(profile.layers.size());
    for (PlanLayer& layer : plan.layers) layer.slots.resize(capacityPerLayer + 1);
    return plan;
}

void Resolve(const CompiledProfile& profile, const ResolveInput& input, LayerFades& fades, PlaybackPlan& out) {
    const std::size_t count = profile.layers.size();
    GYO_ASSERT(input.values.size() == profile.dimensions.size() && input.params.size() == profile.params.size() &&
               input.clocks.size() == profile.clocks.size() && input.variants.size() == profile.variants.size());
    GYO_ASSERT(fades.layers.size() == count && out.layers.size() == count);
    for (std::size_t d = 0; d < input.values.size(); ++d) {
        GYO_ASSERT(static_cast<std::size_t>(input.values[d]) < profile.dimensions[d].values.size());
    }
    // Each layer's first matching rule; then the suppressions, a layer after every layer that may take it away.
    for (std::size_t l = 0; l < count; ++l) {
        out.layers[l].rule = Choose(profile, profile.layers[l], input.values);
        out.layers[l].suppressed = false;
    }
    for (const std::uint32_t l : profile.suppressionOrder) {
        PlanLayer& layer = out.layers[l];
        if (layer.suppressed) {
            layer.rule = kNone;
            continue;
        }
        if (layer.rule == kNone) continue;
        for (const std::uint32_t target : profile.rules[layer.rule].suppresses) out.layers[target].suppressed = true;
    }
    for (std::size_t l = 0; l < count; ++l) {
        const CompiledLayer& compiled = profile.layers[l];
        PlanLayer& layer = out.layers[l];
        LayerFade& fade = fades.layers[l];
        GYO_ASSERT(fade.slots.size() == fades.capacity && fade.count <= fades.capacity && layer.slots.size() >= fades.capacity + 1);
        FadingRule* const fading = fade.slots.data();
        // The fades: a changed rule (or none) fades in over its fade time, or the layer's when there is none; the
        // replaced one is kept with that switch. A switch of fade time 0, or a capacity of 0, keeps nothing older.
        if (layer.rule != fade.current) {
            const float seconds = layer.rule != kNone ? profile.rules[layer.rule].fadeSeconds : compiled.fadeSeconds;
            if (seconds <= 0.0F || fades.capacity == 0 || !fades.started) {
                fade.count = 0;
            } else {
                if (fade.count == fades.capacity) {
                    std::move(fading + 1, fading + fade.count, fading);
                    --fade.count;
                }
                fading[fade.count++] = {fade.current, input.now, seconds};
            }
            fade.current = layer.rule;
        }
        // A switch that has faded in fully leaves nothing older: drop the rules up to the one it replaced.
        for (std::size_t i = fade.count; i-- > 0;) {
            if (FadeIn(fading[i], input.now) >= 1.0F) {
                std::move(fading + i + 1, fading + fade.count, fading);
                fade.count -= i + 1;
                break;
            }
        }
        // The weights, from the newest switch back: each switch's incoming rule takes its fade-in of what is left,
        // the oldest rule the rest. A new switch fades in from 0, so no weight jumps when it happens (a layer that
        // switches again while it still fades keeps every weight it had). The fading entries may hold "none" (the
        // layer lost its rule): it takes its part and writes nothing, so the layer's weights add up to less than 1.
        layer.count = 0;
        const auto write = [&](const std::uint32_t rule, const float weight) {
            if (rule == kNone) return;
            PlanEntry& entry = layer.slots[layer.count++];
            FillEntry(profile, rule, input, entry);
            entry.weight = weight;
        };
        const std::size_t fadingCount = fade.count;
        float remaining = 1.0F;
        // Written newest first, then reversed into oldest first.
        if (fadingCount == 0) {
            write(fade.current, 1.0F);
        } else {
            const float in = FadeIn(fading[fadingCount - 1], input.now);
            write(fade.current, in);
            remaining = 1.0F - in;
            for (std::size_t i = fadingCount - 1; i > 0; --i) {
                const float incoming = FadeIn(fading[i - 1], input.now);
                write(fading[i].rule, incoming * remaining);
                remaining *= 1.0F - incoming;
            }
            write(fading[0].rule, remaining);
        }
        std::reverse(layer.slots.begin(), layer.slots.begin() + static_cast<std::ptrdiff_t>(layer.count));
        layer.weight = compiled.weightParam != kNone ? input.params[compiled.weightParam] : compiled.weight;
    }
    fades.started = true;
}

} // namespace GYO::Engine::Animation
