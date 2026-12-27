#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Things of which one is picked by chance, each with a whole weight: its chance is its weight in the sum of all. The
// file keeps the weights and an author thinks in chances, so this turns a chance someone asks for into weights. It knows
// nothing of what is picked. The game's own code picks; this only edits what it picks from.
namespace editor::data {

// How far a chance may be from the one asked for: 0.05 points of a hundred.
inline constexpr double kChanceError = 0.0005;

struct Chances final {
    std::vector<std::uint64_t> weights; // each 1 or more
    // What the weights were multiplied by here to make a chance fine enough. Only this much is ever divided out again,
    // so the numbers an author wrote do not become others. 1: as the file had them.
    std::uint64_t scale = 1;
    bool operator==(const Chances&) const = default;
};

// 0 to 1.
[[nodiscard]] double ChanceOf(const Chances& chances, std::size_t index);

// The weights with which the one at index has that chance, to kChanceError; index may be one past the last: a new one.
// Without a payer every other one gives or takes in proportion, so their weights stay (or are all multiplied alike) and
// any two of them keep their ratio. With a payer the sum stays, the payer alone gives or takes, and every other one
// keeps its chance. None: a chance not between 0 and 1, both excluded; a payer without enough (see MostFrom); nobody to
// share with; or a weight that would be more than most, the largest the file may hold.
[[nodiscard]] std::optional<Chances> WithChance(const Chances& chances, std::size_t index, double chance, std::uint64_t most,
                                                std::optional<std::size_t> payer = {});

// The chance that the one at index and the payer have together: what index can come close to and not reach.
[[nodiscard]] double MostFrom(const Chances& chances, std::size_t index, std::size_t payer);

// Without the one at index: the others share its chance in proportion.
[[nodiscard]] Chances Without(const Chances& chances, std::size_t index);

} // namespace editor::data
