#pragma once

#include "editor/foundation/Error.hpp"

#include <map>
#include <string>
#include <string_view>

// Who made an asset: LICENSES/sources.json of the content, which no game reads and no catalog has.
namespace editor::assets {

inline constexpr std::string_view kCreditsPath = "LICENSES/sources.json";

struct Credit final {
    std::string madeBy;
    // Both empty: whoever brought it in made it.
    std::string license;
    std::string from; // where it is to be had

    // One who made it, or someone else with all that has to be said then.
    [[nodiscard]] bool IsWhole() const noexcept { return !madeBy.empty() && license.empty() == from.empty(); }
    [[nodiscard]] friend bool operator==(const Credit&, const Credit&) = default;
};

using Credits = std::map<std::string, Credit, std::less<>>; // by the asset's id

// No text: none.
[[nodiscard]] Result<Credits> ParseCredits(std::string_view text);
[[nodiscard]] Result<std::string> WriteCredits(const Credits& credits);

} // namespace editor::assets
