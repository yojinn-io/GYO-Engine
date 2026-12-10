#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/model/Mask.hpp"

// The masks of one skeleton as a file names them (docs/architecture/target/v2/animation.zh-Hant.md section 6): each
// a name and the subtrees, exclusions and single weights that make it (Model::MaskSpec). Which nodes a name means is
// known only against a skeleton (BuildMasks).

namespace GYO::Engine::AnimationModel {

struct NamedMask final {
    std::string name;
    Model::MaskSpec spec;
};

struct BoneMasks final {
    std::vector<NamedMask> masks;  // in the file's order
};

inline constexpr std::string_view kBoneMasksSchema = "gyo.bone_masks";
inline constexpr std::int64_t kBoneMasksVersion = 1;

enum class BoneMasksFileCode : std::uint8_t {
    // The text is not JSON.
    BadJson = 1,
    // schema is not gyo.bone_masks, or version is not 1.
    BadVersion = 2,
    // A field is missing, has the wrong kind or is one the contract does not have; a name is empty; a weight is not
    // a number.
    BadField = 3,
};

[[nodiscard]] constexpr const char* ToString(const BoneMasksFileCode code) noexcept {
    switch (code) {
    case BoneMasksFileCode::BadJson: return "BadJson";
    case BoneMasksFileCode::BadVersion: return "BadVersion";
    case BoneMasksFileCode::BadField: return "BadField";
    }
    return "Unknown";
}

using BoneMasksFileFailure = Base::Error<BoneMasksFileCode>;

// gyo.bone_masks version 1: the file's shape only (a failure's detail names the field by JSON pointer). Whether the
// node names are on a skeleton and the weights in range is BuildMasks's; whether the mask names are distinct, Bind's.
[[nodiscard]] Base::Result<BoneMasks, BoneMasksFileFailure> ParseBoneMasks(std::string_view utf8Json);

} // namespace GYO::Engine::AnimationModel
