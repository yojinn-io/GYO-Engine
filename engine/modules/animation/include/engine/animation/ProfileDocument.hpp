#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/math/scalar/Keyframes.hpp"

// The animation profile's two documents as read (docs/architecture/target/v2/animation.zh-Hant.md section 3): which
// layers a body is posed in, the dimensions, parameters, clocks and variants the game gives each step, and the rules
// that pick each layer's clips. Names are still strings; Compile (CompiledProfile.hpp) checks them and turns them into
// indices. Plain data, so an author can also build a document in code.

namespace GYO::Engine::Animation {

// A clip by the asset id of the library that holds it and its name there.
struct ClipName final {
    std::string library;
    std::string clip;

    [[nodiscard]] friend bool operator==(const ClipName&, const ClipName&) = default;
    [[nodiscard]] friend auto operator<=>(const ClipName&, const ClipName&) = default;
};

// How a layer's or a rule's samples go onto the layers below: mixed in by weight (override) or added as motion
// relative to a reference (additive).
enum class Blend : std::uint8_t {
    Override = 1,
    Additive = 2,
};

// How a clock's value becomes a clip's time.
enum class TimeMode : std::uint8_t {
    // The clock is seconds; wrap says what a time past the clip's ends means.
    Seconds = 1,
    // The clock's fractional part is the clip's normalized time (it loops).
    Phase = 2,
    // The clock is the normalized time, held to 0..1.
    Progress = 3,
    // No clock: the normalized time at.
    Still = 4,
};

struct TimeSpec final {
    TimeMode mode = TimeMode::Seconds;
    std::string clock;                     // every mode but Still
    std::optional<Math::TimeWrap> wrap;    // Seconds only
    float at = 0.0F;                       // Still only, 0..1
};

enum class SourceKind : std::uint8_t {
    // One clip.
    Clip = 1,
    // One of clips, chosen by a variant: clips[value mod count].
    Variants = 2,
    // Between the two points around a parameter's value.
    Blend1D = 3,
};

struct BlendPoint final {
    float at = 0.0F;
    ClipName clip;
};

struct SourceSpec final {
    SourceKind kind = SourceKind::Clip;
    std::vector<ClipName> clips;     // Clip: one; Variants: one or more
    std::string variant;             // Variants: the variant that chooses
    std::string param;               // Blend1D: the parameter
    std::vector<BlendPoint> points;  // Blend1D: two or more, at increasing
    TimeSpec time;
};

// What an additive rule's motion is measured from.
enum class ReferenceKind : std::uint8_t {
    // The same clip (or clips) at the normalized time at.
    SameClipAt = 1,
    // Another clip at the normalized time at.
    ClipAt = 2,
    // The clip is already a difference: translation 0, rotation identity, scale 1.
    Baked = 3,
};

struct ReferenceSpec final {
    ReferenceKind kind = ReferenceKind::SameClipAt;
    float at = 0.0F;   // SameClipAt, ClipAt
    ClipName clip;     // ClipAt
};

struct RuleSpec final {
    std::string id;
    std::string layer;
    // Per dimension the values the rule takes; a dimension not written takes any value.
    std::vector<std::pair<std::string, std::vector<std::string>>> when;
    std::int32_t priority = 0;
    SourceSpec source;
    std::optional<std::string> mask;  // absent: the layer's
    std::optional<Blend> blend;       // absent: the layer's
    std::optional<ReferenceSpec> reference;
    std::optional<float> fadeSeconds;  // absent: the layer's
    // The layers this rule's layer takes away while the rule plays; suppressesAll: every other layer.
    std::vector<std::string> suppresses;
    bool suppressesAll = false;
};

struct DimensionSpec final {
    std::string name;
    std::vector<std::string> values;
    // A fragment's scope may add values (a weapon's id).
    bool open = false;
};

struct LayerSpec final {
    std::string name;
    std::optional<std::string> mask;  // absent: the whole body
    Blend blend = Blend::Override;
    float weight = 1.0F;       // used when weightParam is empty
    std::string weightParam;   // the parameter that is the layer's weight
    float fadeSeconds = 0.0F;
    // The layer always has a rule: one with an empty when must exist.
    bool required = false;
};

struct ProfileDocument final {
    std::vector<DimensionSpec> dimensions;
    std::vector<std::string> params;
    std::vector<std::string> clocks;
    std::vector<std::string> variants;
    std::vector<LayerSpec> layers;
    std::vector<RuleSpec> rules;
};

// A fragment of rules (a weapon's own), joined to a profile by Compile.
struct RulesDocument final {
    std::vector<RuleSpec> rules;
};

inline constexpr std::string_view kProfileSchema = "gyo.animation_profile";
inline constexpr std::string_view kRulesSchema = "gyo.animation_rules";
inline constexpr std::int64_t kProfileVersion = 1;

enum class ProfileFileCode : std::uint8_t {
    // The text is not JSON.
    BadJson = 1,
    // schema is not the document's, or version is not 1.
    BadVersion = 2,
    // A field is missing, has the wrong kind, holds a word the contract does not have, or is one the contract (or
    // the time's mode, the source's kind, the reference's kind) does not have; a name is empty.
    BadField = 3,
};

[[nodiscard]] constexpr const char* ToString(const ProfileFileCode code) noexcept {
    switch (code) {
    case ProfileFileCode::BadJson: return "BadJson";
    case ProfileFileCode::BadVersion: return "BadVersion";
    case ProfileFileCode::BadField: return "BadField";
    }
    return "Unknown";
}

using ProfileFileFailure = Base::Error<ProfileFileCode>;

// Read the documents' shape only; a failure's detail names the field by JSON pointer. Whether the names refer to
// one another is Compile's.
[[nodiscard]] Base::Result<ProfileDocument, ProfileFileFailure> ParseProfile(std::string_view utf8Json);
[[nodiscard]] Base::Result<RulesDocument, ProfileFileFailure> ParseRules(std::string_view utf8Json);

} // namespace GYO::Engine::Animation
