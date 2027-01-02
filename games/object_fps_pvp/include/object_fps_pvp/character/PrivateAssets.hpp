#pragma once

// Whether this build carries the private animations: those whose licence allows them in a build but not as files of their
// own, so they are not in this repository (build/assemble_runtime.py --private puts them in the content). Which clips a
// character plays with may depend on it, so it is asked before the characters are read.

#include "object_fps_pvp/data/Refusal.hpp"

#include <optional>
#include <string>

namespace object_fps_pvp::character {

struct PrivateAssets final {
    // Eight hexadecimal digits: the same for the same animations.
    std::string code;
};

// Of the content under root (the game's asset directory) into assets; nullopt there: it has none. False with refusal: its
// private_assets.json does not read.
[[nodiscard]] bool ReadPrivateAssets(const std::string& root, std::optional<PrivateAssets>& assets, data::FileRefusal& refusal);

// Why the private animations' own content root (which a build puts in the content) cannot be read; nullopt: its catalog
// reads, and each file of it is there. It is this machine's to put right, and no file's of the content.
[[nodiscard]] std::optional<std::string> PackTrouble(const std::string& pack);

// For a log: "private animations 3f9a1c27", "no private animations".
[[nodiscard]] std::string Describe(const std::optional<PrivateAssets>& assets);

} // namespace object_fps_pvp::character
