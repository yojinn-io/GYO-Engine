#include "engine/animation/CompiledProfile.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <variant>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Animation {
namespace {

using Failure = ProfileFailure;
template <class T>
using Checked = Base::Result<T, Failure>;

Base::Err<Failure> Fail(const ProfileCode code, const char* message, std::string detail) {
    return Base::Err(Failure::Make(code, message, std::move(detail)));
}

std::string_view NameOf(const std::string& name) noexcept { return name; }
template <class T>
std::string_view NameOf(const T& named) noexcept {
    return named.name;
}

template <class T>
std::optional<std::uint32_t> Position(const std::vector<T>& list, const std::string_view name) {
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (NameOf(list[i]) == name) return static_cast<std::uint32_t>(i);
    }
    return std::nullopt;
}

// Names of one kind: none empty, none twice.
Checked<std::monostate> Distinct(const std::vector<std::string>& names, const std::string& kind) {
    std::set<std::string_view> seen;
    for (const std::string& name : names) {
        if (name.empty()) return Fail(ProfileCode::BadName, "an empty name", kind);
        if (!seen.insert(name).second) return Fail(ProfileCode::DuplicateName, "two of one name", kind + " " + name);
    }
    return std::monostate{};
}

bool Normalized(const float at) noexcept { return std::isfinite(at) && at >= 0.0F && at <= 1.0F; }
bool FadeTime(const float seconds) noexcept { return std::isfinite(seconds) && seconds >= 0.0F; }


// A rule with its names still to check: its document's rule, and the scope and prefix of its fragment.
struct Pending final {
    const RuleSpec* rule = nullptr;
    const Fragment* fragment = nullptr;  // null for the profile's own
};

class Compiler final {
public:
    explicit Compiler(const ProfileDocument& document) : document_(document) {}

    Checked<CompiledProfile> Run(const std::span<const Fragment> fragments) {
        if (auto r = Names(); !r) return Base::Err(std::move(r).error());
        if (auto r = Layers(); !r) return Base::Err(std::move(r).error());
        if (auto r = Scopes(fragments); !r) return Base::Err(std::move(r).error());
        std::vector<Pending> pending;
        for (const RuleSpec& rule : document_.rules) pending.push_back({&rule, nullptr});
        for (const Fragment& fragment : fragments) {
            GYO_ASSERT(fragment.rules != nullptr);
            for (const RuleSpec& rule : fragment.rules->rules) pending.push_back({&rule, &fragment});
        }
        // Clips and masks are indexed by name once every rule is read, so collect them first.
        if (auto r = Collect(pending); !r) return Base::Err(std::move(r).error());
        std::set<std::string> ids;
        for (const Pending& p : pending) {
            auto rule = Rule(p);
            if (!rule) return Base::Err(std::move(rule).error());
            if (!ids.insert(rule->id).second) return Fail(ProfileCode::DuplicateId, "two rules of one id", rule->id);
            out_.rules.push_back(std::move(rule).value());
        }
        if (auto r = Defaults(); !r) return Base::Err(std::move(r).error());
        Sort();
        if (auto r = Ties(); !r) return Base::Err(std::move(r).error());
        if (auto r = Suppressions(); !r) return Base::Err(std::move(r).error());
        return std::move(out_);
    }

private:
    Checked<std::monostate> Names() {
        std::vector<std::string> dimensionNames;
        for (const DimensionSpec& dimension : document_.dimensions) {
            if (dimension.values.empty()) return Fail(ProfileCode::BadName, "a dimension has no value", dimension.name);
            dimensionNames.push_back(dimension.name);
        }
        if (auto r = Distinct(dimensionNames, "dimension"); !r) return r;
        for (const DimensionSpec& dimension : document_.dimensions) {
            if (auto r = Distinct(dimension.values, "value of " + dimension.name); !r) return r;
            out_.dimensions.push_back({dimension.name, dimension.values, dimension.open});
        }
        if (auto r = Distinct(document_.params, "param"); !r) return r;
        if (auto r = Distinct(document_.clocks, "clock"); !r) return r;
        if (auto r = Distinct(document_.variants, "variant"); !r) return r;
        out_.params = document_.params;
        out_.clocks = document_.clocks;
        out_.variants = document_.variants;
        return std::monostate{};
    }

    Checked<std::monostate> Layers() {
        std::vector<std::string> names;
        for (const LayerSpec& layer : document_.layers) names.push_back(layer.name);
        if (auto r = Distinct(names, "layer"); !r) return r;
        for (const LayerSpec& layer : document_.layers) {
            CompiledLayer compiled;
            compiled.name = layer.name;
            compiled.blend = layer.blend;
            compiled.required = layer.required;
            if (layer.mask && layer.mask->empty()) return Fail(ProfileCode::BadName, "an empty mask name", layer.name);
            if (!layer.weightParam.empty()) {
                const auto param = Position(out_.params, layer.weightParam);
                if (!param) return Fail(ProfileCode::UnknownParam, "a layer's weight names no param", layer.name + " " + layer.weightParam);
                compiled.weightParam = *param;
            } else if (!Normalized(layer.weight)) {
                return Fail(ProfileCode::BadWeight, "a layer's weight is not finite or outside 0..1", layer.name);
            }
            // With a param the number is unused: kept at 1, so the compiled form (and its bytes) has one shape.
            compiled.weight = compiled.weightParam != kNone ? 1.0F : layer.weight;
            if (!FadeTime(layer.fadeSeconds)) return Fail(ProfileCode::BadTime, "a fade time is not finite or below 0", layer.name);
            compiled.fadeSeconds = layer.fadeSeconds;
            out_.layers.push_back(std::move(compiled));
        }
        return std::monostate{};
    }

    // The values the scopes add to open dimensions, sorted by name after the profile's.
    Checked<std::monostate> Scopes(const std::span<const Fragment> fragments) {
        std::vector<std::set<std::string>> added(out_.dimensions.size());
        for (const Fragment& fragment : fragments) {
            for (const auto& [name, value] : fragment.scope) {
                const auto dimension = Position(out_.dimensions, name);
                if (!dimension) return Fail(ProfileCode::UnknownDimension, "a scope names no dimension", name);
                if (value.empty()) return Fail(ProfileCode::BadName, "an empty scope value", name);
                const CompiledDimension& d = out_.dimensions[*dimension];
                if (Position(d.values, value)) continue;
                if (!d.open) return Fail(ProfileCode::ClosedDimension, "a scope adds a value to a dimension that is not open", name + " " + value);
                added[*dimension].insert(value);
            }
        }
        for (std::size_t i = 0; i < added.size(); ++i) {
            for (const std::string& value : added[i]) out_.dimensions[i].values.push_back(value);
        }
        return std::monostate{};
    }

    Checked<std::monostate> CheckClip(const ClipName& clip, const std::string& id) {
        if (clip.library.empty() || clip.clip.empty()) return Fail(ProfileCode::BadName, "a clip with an empty name", id);
        clips_.insert(clip);
        return std::monostate{};
    }

    Checked<std::monostate> Collect(const std::vector<Pending>& pending) {
        for (const LayerSpec& layer : document_.layers) {
            if (layer.mask) masks_.insert(*layer.mask);
        }
        for (const Pending& p : pending) {
            const RuleSpec& rule = *p.rule;
            const std::string id = (p.fragment ? p.fragment->idPrefix : std::string()) + rule.id;
            for (const ClipName& clip : rule.source.clips) {
                if (auto r = CheckClip(clip, id); !r) return r;
            }
            for (const BlendPoint& point : rule.source.points) {
                if (auto r = CheckClip(point.clip, id); !r) return r;
            }
            if (rule.reference && rule.reference->kind == ReferenceKind::ClipAt) {
                if (auto r = CheckClip(rule.reference->clip, id); !r) return r;
            }
            if (rule.mask) {
                if (rule.mask->empty()) return Fail(ProfileCode::BadName, "an empty mask name", id);
                masks_.insert(*rule.mask);
            }
        }
        out_.clips.assign(clips_.begin(), clips_.end());
        out_.masks.assign(masks_.begin(), masks_.end());
        for (std::size_t l = 0; l < out_.layers.size(); ++l) {
            if (document_.layers[l].mask) out_.layers[l].mask = *Position(out_.masks, *document_.layers[l].mask);
        }
        return std::monostate{};
    }

    std::uint32_t ClipIndex(const ClipName& clip) const {
        return static_cast<std::uint32_t>(std::lower_bound(out_.clips.begin(), out_.clips.end(), clip) - out_.clips.begin());
    }

    Checked<Condition> Values(const std::string& id, const std::string& dimensionName, const std::vector<std::string>& values) {
        const auto dimension = Position(out_.dimensions, dimensionName);
        if (!dimension) return Fail(ProfileCode::UnknownDimension, "a rule's when names no dimension", id + " " + dimensionName);
        const CompiledDimension& d = out_.dimensions[*dimension];
        Condition condition{*dimension, std::vector<std::uint64_t>(Condition::WordsFor(d.values.size()), 0)};
        for (const std::string& value : values) {
            const auto index = Position(d.values, value);
            if (!index) return Fail(ProfileCode::UnknownValue, "a rule's when names no value of its dimension", id + " " + dimensionName + " " + value);
            condition.Set(*index);
        }
        return condition;
    }

    Checked<CompiledTime> Time(const TimeSpec& time, const std::string& id) {
        CompiledTime out;
        out.mode = time.mode;
        const bool still = time.mode == TimeMode::Still;
        if (still != time.clock.empty()) return Fail(ProfileCode::BadTime, "still takes no clock, and the other modes take one", id);
        if ((time.mode == TimeMode::Seconds) != time.wrap.has_value()) return Fail(ProfileCode::BadTime, "seconds takes a wrap, and the other modes take none", id);
        if (still && !Normalized(time.at)) return Fail(ProfileCode::BadTime, "a normalized time outside 0..1", id);
        if (!still) {
            const auto clock = Position(out_.clocks, time.clock);
            if (!clock) return Fail(ProfileCode::UnknownClock, "a time names no clock", id + " " + time.clock);
            out.clock = *clock;
        }
        out.wrap = time.mode == TimeMode::Seconds ? *time.wrap : (time.mode == TimeMode::Phase ? Math::TimeWrap::Loop : Math::TimeWrap::Clamp);
        out.at = still ? time.at : 0.0F;  // used by still only: 0 otherwise, so the compiled form has one shape
        return out;
    }

    Checked<CompiledSource> Source(const SourceSpec& source, const std::string& id) {
        CompiledSource out;
        out.kind = source.kind;
        switch (source.kind) {
        case SourceKind::Clip:
            if (source.clips.size() != 1 || !source.points.empty()) return Fail(ProfileCode::BadBlend, "a clip source without exactly one clip", id);
            break;
        case SourceKind::Variants: {
            if (source.clips.empty() || !source.points.empty()) return Fail(ProfileCode::BadBlend, "a variants source without a clip", id);
            const auto variant = Position(out_.variants, source.variant);
            if (!variant) return Fail(ProfileCode::UnknownVariant, "a source names no variant", id + " " + source.variant);
            out.variant = *variant;
            break;
        }
        case SourceKind::Blend1D: {
            if (source.points.size() < 2 || !source.clips.empty()) return Fail(ProfileCode::BadBlend, "a 1D blend with fewer than two points", id);
            for (std::size_t i = 0; i < source.points.size(); ++i) {
                const float at = source.points[i].at;
                if (!std::isfinite(at) || (i > 0 && !(at > source.points[i - 1].at))) {
                    return Fail(ProfileCode::BadBlend, "a 1D blend's points are not finite and increasing", id);
                }
            }
            const auto param = Position(out_.params, source.param);
            if (!param) return Fail(ProfileCode::UnknownParam, "a 1D blend names no param", id + " " + source.param);
            out.param = *param;
            for (const BlendPoint& point : source.points) out.points.push_back({point.at, ClipIndex(point.clip)});
            break;
        }
        }
        for (const ClipName& clip : source.clips) out.clips.push_back(ClipIndex(clip));
        auto time = Time(source.time, id);
        if (!time) return Base::Err(std::move(time).error());
        out.time = *time;
        return out;
    }

    Checked<CompiledRule> Rule(const Pending& p) {
        const RuleSpec& spec = *p.rule;
        CompiledRule rule;
        rule.id = (p.fragment ? p.fragment->idPrefix : std::string()) + spec.id;
        if (spec.id.empty()) return Fail(ProfileCode::BadName, "a rule with an empty id", rule.id);
        const auto layer = Position(out_.layers, spec.layer);
        if (!layer) return Fail(ProfileCode::UnknownLayer, "a rule names no layer", rule.id + " " + spec.layer);
        rule.layer = *layer;
        rule.priority = spec.priority;
        std::map<std::uint32_t, std::vector<std::uint64_t>> conditions;
        for (const auto& [name, values] : spec.when) {
            if (values.empty()) return Fail(ProfileCode::UnknownValue, "a rule's when gives a dimension no value", rule.id + " " + name);
            auto condition = Values(rule.id, name, values);
            if (!condition) return Base::Err(std::move(condition).error());
            auto [it, fresh] = conditions.emplace(condition->dimension, condition->values);
            if (!fresh) {
                for (std::size_t w = 0; w < it->second.size(); ++w) it->second[w] |= condition->values[w];
            }
        }
        if (p.fragment) {
            // The scope narrows the rule: with a dimension the rule writes, the values both allow.
            for (const auto& [name, value] : p.fragment->scope) {
                auto condition = Values(rule.id, name, {value});
                if (!condition) return Base::Err(std::move(condition).error());
                auto [it, fresh] = conditions.emplace(condition->dimension, condition->values);
                if (!fresh) {
                    bool any = false;
                    for (std::size_t w = 0; w < it->second.size(); ++w) {
                        it->second[w] &= condition->values[w];
                        any = any || it->second[w] != 0;
                    }
                    if (!any) return Fail(ProfileCode::UnknownValue, "a fragment's scope leaves a rule's when no value", rule.id + " " + name);
                }
            }
        }
        for (auto& [dimension, bits] : conditions) rule.when.push_back({dimension, std::move(bits)});
        auto source = Source(spec.source, rule.id);
        if (!source) return Base::Err(std::move(source).error());
        rule.source = std::move(source).value();
        const CompiledLayer& owner = out_.layers[rule.layer];
        rule.mask = spec.mask ? *Position(out_.masks, *spec.mask) : owner.mask;
        rule.blend = spec.blend.value_or(owner.blend);
        if (rule.blend == Blend::Additive && !spec.reference) {
            return Fail(ProfileCode::AdditiveWithoutReference, "an additive rule has no reference", rule.id);
        }
        if (rule.blend == Blend::Override && spec.reference) {
            return Fail(ProfileCode::UnusedReference, "an override rule has a reference", rule.id);
        }
        if (spec.reference) {
            rule.reference.kind = spec.reference->kind;
            if (spec.reference->kind != ReferenceKind::Baked) {
                if (!Normalized(spec.reference->at)) return Fail(ProfileCode::BadTime, "a normalized time outside 0..1", rule.id);
                rule.reference.at = spec.reference->at;
            }
            if (spec.reference->kind == ReferenceKind::ClipAt) rule.reference.clip = ClipIndex(spec.reference->clip);
        }
        rule.fadeSeconds = spec.fadeSeconds.value_or(owner.fadeSeconds);
        if (!FadeTime(rule.fadeSeconds)) return Fail(ProfileCode::BadTime, "a fade time is not finite or below 0", rule.id);
        std::set<std::uint32_t> suppressed;
        if (spec.suppressesAll) {
            for (std::uint32_t l = 0; l < out_.layers.size(); ++l) {
                if (l != rule.layer) suppressed.insert(l);
            }
        }
        for (const std::string& name : spec.suppresses) {
            const auto target = Position(out_.layers, name);
            if (!target) return Fail(ProfileCode::UnknownLayer, "a rule suppresses no layer", rule.id + " " + name);
            suppressed.insert(*target);
        }
        rule.suppresses.assign(suppressed.begin(), suppressed.end());
        return rule;
    }

    Checked<std::monostate> Defaults() {
        for (std::uint32_t l = 0; l < out_.layers.size(); ++l) {
            if (!out_.layers[l].required) continue;
            const bool found = std::any_of(out_.rules.begin(), out_.rules.end(),
                                           [l](const CompiledRule& r) { return r.layer == l && r.when.empty(); });
            if (!found) return Fail(ProfileCode::MissingDefault, "a required layer has no rule with an empty when", out_.layers[l].name);
        }
        return std::monostate{};
    }

    // Best first: priority, then the number of dimensions written, descending; then id, so the order is total. The
    // rules are then stored layer by layer in that order, so a rule's index (in the plan, say) does not depend on the
    // order of the documents either.
    void Sort() {
        std::vector<CompiledRule> rules = std::move(out_.rules);
        std::vector<std::vector<std::uint32_t>> byLayer(out_.layers.size());
        for (std::uint32_t r = 0; r < rules.size(); ++r) byLayer[rules[r].layer].push_back(r);
        out_.rules.clear();
        for (std::size_t l = 0; l < byLayer.size(); ++l) {
            std::vector<std::uint32_t>& order = byLayer[l];
            std::sort(order.begin(), order.end(), [&rules](const std::uint32_t a, const std::uint32_t b) {
                const CompiledRule& x = rules[a];
                const CompiledRule& y = rules[b];
                if (x.priority != y.priority) return x.priority > y.priority;
                if (x.when.size() != y.when.size()) return x.when.size() > y.when.size();
                return x.id < y.id;
            });
            for (const std::uint32_t r : order) {
                out_.layers[l].rules.push_back(static_cast<std::uint32_t>(out_.rules.size()));
                out_.rules.push_back(std::move(rules[r]));
            }
        }
    }

    // Two rules overlap when some input matches both: every dimension both write shares a value.
    bool Overlap(const CompiledRule& a, const CompiledRule& b) const {
        for (const Condition& x : a.when) {
            for (const Condition& y : b.when) {
                if (x.dimension != y.dimension) continue;
                bool shared = false;
                for (std::size_t w = 0; w < x.values.size(); ++w) shared = shared || (x.values[w] & y.values[w]) != 0;
                if (!shared) return false;
            }
        }
        return true;
    }

    // The dimensions two rules both write, for a tie's detail: " (stance, firing)", or "" when they write none in
    // common (then every input that matches one matches the other).
    std::string Shared(const CompiledRule& a, const CompiledRule& b) const {
        std::string out;
        for (const Condition& x : a.when) {
            for (const Condition& y : b.when) {
                if (x.dimension == y.dimension) out += (out.empty() ? " (" : ", ") + out_.dimensions[x.dimension].name;
            }
        }
        return out.empty() ? out : out + ")";
    }

    Checked<std::monostate> Ties() {
        for (const CompiledLayer& layer : out_.layers) {
            for (std::size_t i = 0; i < layer.rules.size(); ++i) {
                for (std::size_t j = i + 1; j < layer.rules.size(); ++j) {
                    const CompiledRule& a = out_.rules[layer.rules[i]];
                    const CompiledRule& b = out_.rules[layer.rules[j]];
                    if (a.priority != b.priority || a.when.size() != b.when.size()) break;
                    if (Overlap(a, b)) {
                        return Fail(ProfileCode::AmbiguousRules, "two rules of one rank match a common input", a.id + " " + b.id + Shared(a, b));
                    }
                }
            }
        }
        return std::monostate{};
    }

    // Kahn's order of the layer graph (an edge from a rule's layer to each layer it suppresses), the lowest layer
    // index first among those ready.
    Checked<std::monostate> Suppressions() {
        const std::size_t count = out_.layers.size();
        std::vector<std::set<std::uint32_t>> edges(count);
        std::vector<std::size_t> incoming(count, 0);
        for (const CompiledRule& rule : out_.rules) {
            for (const std::uint32_t target : rule.suppresses) {
                if (edges[rule.layer].insert(target).second) ++incoming[target];
            }
        }
        std::set<std::uint32_t> ready;
        for (std::uint32_t l = 0; l < count; ++l) {
            if (incoming[l] == 0) ready.insert(l);
        }
        while (!ready.empty()) {
            const std::uint32_t l = *ready.begin();
            ready.erase(ready.begin());
            out_.suppressionOrder.push_back(l);
            for (const std::uint32_t target : edges[l]) {
                if (--incoming[target] == 0) ready.insert(target);
            }
        }
        if (out_.suppressionOrder.size() != count) {
            // Every layer the order did not reach: the cycle's layers and those it takes away.
            std::string left;
            for (std::uint32_t l = 0; l < count; ++l) {
                if (incoming[l] != 0) left += (left.empty() ? "" : " ") + out_.layers[l].name;
            }
            return Fail(ProfileCode::SuppressionCycle, "layers take each other away in a cycle (detail: the layers of the cycle and those it takes away)", left);
        }
        return std::monostate{};
    }

    const ProfileDocument& document_;
    CompiledProfile out_;
    std::set<ClipName> clips_;
    std::set<std::string> masks_;
};

// Little-endian bytes of the canonical form.
class Bytes final {
public:
    void U32(const std::uint32_t v) {
        for (int i = 0; i < 4; ++i) out_.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xFFu));
    }
    void I32(const std::int32_t v) { U32(static_cast<std::uint32_t>(v)); }
    void F32(const float v) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &v, sizeof bits);
        U32(bits);
    }
    void Text(const std::string& text) {
        U32(static_cast<std::uint32_t>(text.size()));
        for (const char c : text) out_.push_back(static_cast<std::byte>(c));
    }
    std::vector<std::byte> Take() { return std::move(out_); }

private:
    std::vector<std::byte> out_;
};

} // namespace

Base::Result<CompiledProfile, ProfileFailure> Compile(const ProfileDocument& profile, const std::span<const Fragment> fragments) {
    return Compiler(profile).Run(fragments);
}

std::optional<DimensionId> FindDimension(const CompiledProfile& profile, const std::string_view name) {
    const auto i = Position(profile.dimensions, name);
    return i ? std::optional<DimensionId>(static_cast<DimensionId>(*i)) : std::nullopt;
}
std::optional<ValueId> FindValue(const CompiledProfile& profile, const DimensionId dimension, const std::string_view name) {
    const auto d = static_cast<std::size_t>(dimension);
    GYO_ASSERT(d < profile.dimensions.size());
    const auto i = Position(profile.dimensions[d].values, name);
    return i ? std::optional<ValueId>(static_cast<ValueId>(*i)) : std::nullopt;
}
std::optional<ParamId> FindParam(const CompiledProfile& profile, const std::string_view name) {
    const auto i = Position(profile.params, name);
    return i ? std::optional<ParamId>(static_cast<ParamId>(*i)) : std::nullopt;
}
std::optional<ClockId> FindClock(const CompiledProfile& profile, const std::string_view name) {
    const auto i = Position(profile.clocks, name);
    return i ? std::optional<ClockId>(static_cast<ClockId>(*i)) : std::nullopt;
}
std::optional<VariantId> FindVariant(const CompiledProfile& profile, const std::string_view name) {
    const auto i = Position(profile.variants, name);
    return i ? std::optional<VariantId>(static_cast<VariantId>(*i)) : std::nullopt;
}
std::optional<std::uint32_t> FindRule(const CompiledProfile& profile, const std::string_view id) {
    for (std::size_t i = 0; i < profile.rules.size(); ++i) {
        if (profile.rules[i].id == id) return static_cast<std::uint32_t>(i);
    }
    return std::nullopt;
}

std::vector<std::byte> CanonicalBytes(const CompiledProfile& profile) {
    // Every list is in the compiled order (rules layer by layer, best first), which the documents' order does not
    // change.
    Bytes b;
    // 2: the bytes are as in 1, but the evaluation turns a mask's edge and a masked motion in the body's space. Two
    // builds on either side of that change would pose the same profile differently, so they must not agree on it.
    b.Text("gyo.animation_profile.compiled/2");
    b.U32(static_cast<std::uint32_t>(profile.dimensions.size()));
    for (const CompiledDimension& d : profile.dimensions) {
        b.Text(d.name);
        b.U32(d.open ? 1 : 0);
        b.U32(static_cast<std::uint32_t>(d.values.size()));
        for (const std::string& v : d.values) b.Text(v);
    }
    for (const auto* list : {&profile.params, &profile.clocks, &profile.variants, &profile.masks}) {
        b.U32(static_cast<std::uint32_t>(list->size()));
        for (const std::string& name : *list) b.Text(name);
    }
    b.U32(static_cast<std::uint32_t>(profile.clips.size()));
    for (const ClipName& clip : profile.clips) {
        b.Text(clip.library);
        b.Text(clip.clip);
    }
    b.U32(static_cast<std::uint32_t>(profile.layers.size()));
    for (const CompiledLayer& layer : profile.layers) {
        b.Text(layer.name);
        b.U32(layer.mask);
        b.U32(static_cast<std::uint32_t>(layer.blend));
        b.F32(layer.weight);
        b.U32(layer.weightParam);
        b.F32(layer.fadeSeconds);
        b.U32(layer.required ? 1 : 0);
        b.U32(static_cast<std::uint32_t>(layer.rules.size()));
        for (const std::uint32_t r : layer.rules) {
            const CompiledRule& rule = profile.rules[r];
            b.Text(rule.id);
            b.I32(rule.priority);
            b.U32(static_cast<std::uint32_t>(rule.when.size()));
            for (const Condition& c : rule.when) {
                b.U32(c.dimension);
                b.U32(static_cast<std::uint32_t>(c.values.size()));
                for (const std::uint64_t w : c.values) {
                    b.U32(static_cast<std::uint32_t>(w));
                    b.U32(static_cast<std::uint32_t>(w >> 32));
                }
            }
            const CompiledSource& s = rule.source;
            b.U32(static_cast<std::uint32_t>(s.kind));
            b.U32(static_cast<std::uint32_t>(s.clips.size()));
            for (const std::uint32_t c : s.clips) b.U32(c);
            b.U32(s.variant);
            b.U32(s.param);
            b.U32(static_cast<std::uint32_t>(s.points.size()));
            for (const CompiledPoint& p : s.points) {
                b.F32(p.at);
                b.U32(p.clip);
            }
            b.U32(static_cast<std::uint32_t>(s.time.mode));
            b.U32(s.time.clock);
            b.U32(static_cast<std::uint32_t>(s.time.wrap));
            b.F32(s.time.at);
            b.U32(rule.mask);
            b.U32(static_cast<std::uint32_t>(rule.blend));
            b.U32(rule.reference.kind ? static_cast<std::uint32_t>(*rule.reference.kind) : 0);
            b.F32(rule.reference.at);
            b.U32(rule.reference.clip);
            b.F32(rule.fadeSeconds);
            b.U32(static_cast<std::uint32_t>(rule.suppresses.size()));
            for (const std::uint32_t l : rule.suppresses) b.U32(l);
        }
    }
    b.U32(static_cast<std::uint32_t>(profile.suppressionOrder.size()));
    for (const std::uint32_t l : profile.suppressionOrder) b.U32(l);
    return b.Take();
}

} // namespace GYO::Engine::Animation
