#pragma once

// Whether this build carries the private animations: those whose licence allows them in a build but not as files of their
// own, so they are not in this repository (build/assemble_runtime.py --private puts them in the content). Which clips a
// character plays with may depend on it, so it is asked before the characters are read.

#include "object_fps_pvp/data/Refusal.hpp"

#include "engine/base/Result.hpp"

#include <optional>
#include <string>

namespace object_fps_pvp::character {

struct PrivateAssets final {
    // Eight hexadecimal digits: the same for the same animations.
    std::string code;
};

// Of the content under root (the game's asset directory). nullopt: it has none. An error: its private_assets.json does not
// read.
[[nodiscard]] GYO::Engine::Base::Result<std::optional<PrivateAssets>, data::FileRefusal> ReadPrivateAssets(const std::string& root);

// For a log: "private animations 3f9a1c27", "no private animations".
[[nodiscard]] std::string Describe(const std::optional<PrivateAssets>& assets);

} // namespace object_fps_pvp::character
