#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/animation/ProfileDocument.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

// A profile and its fragments compiled (docs/architecture/target/v2/animation.zh-Hant.md sections 2.1, 2.2 and 4): every name
// checked and turned into an index, each layer's rules sorted, the ties refused. Immutable once made, shared by every
// entity that plays it; Resolve (Resolve.hpp) reads it each step by index only.

namespace GYO::Engine::Animation {

// Indices into the compiled profile's lists, found once at load (FindDimension and the others).
enum class DimensionId : std::uint32_t {};
enum class ValueId : std::uint32_t {};  // within its dimension
enum class ParamId : std::uint32_t {};
enum class ClockId : std::uint32_t {};
enum class VariantId : std::uint32_t {};

inline constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();

// A profile's rule set joined from another document: the conditions added to each of its rules (a weapon's id, say;
// an open dimension takes values the profile does not list) and the prefix of its rule ids.
struct Fragment final {
    const RulesDocument* rules = nullptr;
    std::vector<std::pair<std::string, std::string>> scope;
    std::string idPrefix;
};

struct CompiledDimension final {
    std::string name;
    // The profile's values in its order, then the values the fragments' scopes add, by name.
    std::vector<std::string> values;
    bool open = false;
};

struct CompiledLayer final {
    std::string name;
    std::uint32_t mask = kNone;  // into masks; kNone: the whole body
    Blend blend = Blend::Override;
    float weight = 1.0F;
    std::uint32_t weightParam = kNone;  // into params; kNone: weight
    float fadeSeconds = 0.0F;
    bool required = false;
    // The layer's rules, best first: priority, then the number of dimensions written, both descending, then id.
    std::vector<std::uint32_t> rules;
};

// One dimension a rule writes and the values it takes, one bit per value.
struct Condition final {
    static constexpr std::size_t kBitsPerWord = 64;

    std::uint32_t dimension = 0;
    std::vector<std::uint64_t> values;

    // The words a set of count values takes.
    [[nodiscard]] static std::size_t WordsFor(const std::size_t count) noexcept {
        return (count + kBitsPerWord - 1) / kBitsPerWord;
    }
    void Set(const std::size_t value) noexcept { values[value / kBitsPerWord] |= std::uint64_t{1} << (value % kBitsPerWord); }
    [[nodiscard]] bool Has(const std::size_t value) const noexcept {
        return (values[value / kBitsPerWord] >> (value % kBitsPerWord) & 1u) != 0;
    }
};

struct CompiledTime final {
    TimeMode mode = TimeMode::Seconds;
    std::uint32_t clock = kNone;  // kNone for Still
    Math::TimeWrap wrap = Math::TimeWrap::Clamp;
    float at = 0.0F;
};

struct CompiledPoint final {
    float at = 0.0F;
    std::uint32_t clip = 0;
};

struct CompiledSource final {
    SourceKind kind = SourceKind::Clip;
    std::vector<std::uint32_t> clips;  // into clips: Clip one, Variants one or more
    std::uint32_t variant = kNone;
    std::uint32_t param = kNone;
    std::vector<CompiledPoint> points;
    CompiledTime time;
};

struct CompiledReference final {
    std::optional<ReferenceKind> kind;  // absent for an override rule
    float at = 0.0F;
    std::uint32_t clip = kNone;
};

struct CompiledRule final {
    std::string id;  // with its fragment's prefix
    std::uint32_t layer = 0;
    std::int32_t priority = 0;
    std::vector<Condition> when;  // by dimension, ascending
    CompiledSource source;
    // The rule's own, or its layer's.
    std::uint32_t mask = kNone;
    Blend blend = Blend::Override;
    CompiledReference reference;
    float fadeSeconds = 0.0F;
    // The layers it takes away, ascending ("*": every other layer).
    std::vector<std::uint32_t> suppresses;
};

struct CompiledProfile final {
    std::vector<CompiledDimension> dimensions;
    std::vector<std::string> params;
    std::vector<std::string> clocks;
    std::vector<std::string> variants;
    std::vector<CompiledLayer> layers;
    std::vector<CompiledRule> rules;
    // Every clip and mask the rules and layers name, each once, sorted: their indices do not depend on the order of
    // the documents.
    std::vector<ClipName> clips;
    std::vector<std::string> masks;
    // The layers in the order their suppressions apply: a layer after every layer that may take it away.
    std::vector<std::uint32_t> suppressionOrder;
};

// The first rule broken, in the order Compile checks them (the profile's names, its layers, the fragments' scopes,
// the rules, the required layers' defaults, the ties, the suppressions).
enum class ProfileCode : std::uint8_t {
    // A name is empty (a rule's id, a mask's, a scope's value included), or a dimension has no value.
    BadName = 1,
    // Two dimensions, params, clocks, variants or layers of one name, or two values of one dimension.
    DuplicateName = 2,
    // Two rules of one id (with the fragments' prefixes).
    DuplicateId = 3,
    UnknownDimension = 4,
    // A rule's when names no value of its dimension or gives a dimension none, or a fragment's scope leaves a rule's
    // when no value (the scope and the rule's own values of that dimension share none).
    UnknownValue = 5,
    UnknownLayer = 6,
    UnknownParam = 7,
    UnknownClock = 8,
    UnknownVariant = 9,
    // A fragment's scope gives a dimension that is not open a value it does not have.
    ClosedDimension = 10,
    // Two rules of one layer, priority and number of dimensions written match a common input. The detail names
    // both and the dimensions they both write.
    AmbiguousRules = 11,
    // A layer takes itself away, directly or through others. The detail names the layers the order did not reach:
    // the cycle's and those after it.
    SuppressionCycle = 12,
    // A required layer has no rule with an empty when.
    MissingDefault = 13,
    // A rule whose blend (its own or its layer's) is additive has no reference.
    AdditiveWithoutReference = 14,
    // A rule whose blend is override has a reference.
    UnusedReference = 15,
    // A time does not fit its mode (a clock with Still, none without; a wrap other than with Seconds, none with
    // it), a normalized time outside 0..1, or a fade time not finite or below 0.
    BadTime = 16,
    // A source's clips or points do not fit its kind: not one clip, no variant clip, fewer than two points, points
    // whose at is not finite or not increasing.
    BadBlend = 17,
    // A layer's weight is not finite or outside 0..1.
    BadWeight = 18,
};

[[nodiscard]] constexpr const char* ToString(const ProfileCode code) noexcept {
    switch (code) {
    case ProfileCode::BadName: return "BadName";
    case ProfileCode::DuplicateName: return "DuplicateName";
    case ProfileCode::DuplicateId: return "DuplicateId";
    case ProfileCode::UnknownDimension: return "UnknownDimension";
    case ProfileCode::UnknownValue: return "UnknownValue";
    case ProfileCode::UnknownLayer: return "UnknownLayer";
    case ProfileCode::UnknownParam: return "UnknownParam";
    case ProfileCode::UnknownClock: return "UnknownClock";
    case ProfileCode::UnknownVariant: return "UnknownVariant";
    case ProfileCode::ClosedDimension: return "ClosedDimension";
    case ProfileCode::AmbiguousRules: return "AmbiguousRules";
    case ProfileCode::SuppressionCycle: return "SuppressionCycle";
    case ProfileCode::MissingDefault: return "MissingDefault";
    case ProfileCode::AdditiveWithoutReference: return "AdditiveWithoutReference";
    case ProfileCode::UnusedReference: return "UnusedReference";
    case ProfileCode::BadTime: return "BadTime";
    case ProfileCode::BadBlend: return "BadBlend";
    case ProfileCode::BadWeight: return "BadWeight";
    }
    return "Unknown";
}

using ProfileFailure = Base::Error<ProfileCode>;

// The profile with every fragment joined. A fragment's rules take its scope as conditions too (with a dimension the
// rule also writes, the rule takes the values both allow). The result does not depend on the order of the rules in
// the documents or of the fragments. A fragment's rules may not be null (a Programmer Error).
[[nodiscard]] Base::Result<CompiledProfile, ProfileFailure> Compile(const ProfileDocument& profile,
                                                                    std::span<const Fragment> fragments = {});

[[nodiscard]] std::optional<DimensionId> FindDimension(const CompiledProfile& profile, std::string_view name);
[[nodiscard]] std::optional<ValueId> FindValue(const CompiledProfile& profile, DimensionId dimension,
                                               std::string_view name);
[[nodiscard]] std::optional<ParamId> FindParam(const CompiledProfile& profile, std::string_view name);
[[nodiscard]] std::optional<ClockId> FindClock(const CompiledProfile& profile, std::string_view name);
[[nodiscard]] std::optional<VariantId> FindVariant(const CompiledProfile& profile, std::string_view name);
[[nodiscard]] std::optional<std::uint32_t> FindRule(const CompiledProfile& profile, std::string_view id);

// The bytes a content digest hashes: everything Resolve reads, in the compiled order, so two compiled profiles with
// the same bytes resolve every input the same way, whatever the order of their documents.
[[nodiscard]] std::vector<std::byte> CanonicalBytes(const CompiledProfile& profile);

} // namespace GYO::Engine::Animation
