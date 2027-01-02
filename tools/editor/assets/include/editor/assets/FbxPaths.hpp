#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The places on the computer it was made on that a program writes into an FBX file, and with them the name of whoever's
// computer that is.
namespace editor::assets {

struct WithoutPaths final {
    // As long as before, '_' in the place of each.
    std::string bytes;
    std::size_t count = 0; // of the texts that had one
    // The nodes, the materials and the clips that have that name in theirs, which are left as they are.
    std::vector<std::string> named{};
};
// None for what is no FBX file, or goes on past its end.
[[nodiscard]] std::optional<WithoutPaths> BlankPaths(std::string_view fbx);

} // namespace editor::assets
