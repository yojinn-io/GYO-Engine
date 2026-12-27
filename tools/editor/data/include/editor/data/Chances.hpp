#pragma once

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Things of which one is picked by chance, each with a whole weight: its chance is its weight in the sum of all. The
// file keeps the weights and an author thinks in chances, so this turns a chance someone asks for into weights. It knows
// nothing of what is picked. The game's own code picks; this only edits what it picks from.
namespace editor::data {

struct Chances final {
    std::vector<std::uint64_t> weights; // each 1 or more: a file that says otherwise is not for these functions
    // What these very weights were multiplied by here to make a chance fine enough. Only this much is ever divided out
    // again, so the numbers an author wrote do not become others. Weights that come from anywhere else, the file opened
    // again too, start at 1: the two are kept and undone together.
    std::uint64_t scale = 1;
    bool operator==(const Chances&) const = default;
};

enum class ChanceRefusal : std::uint8_t {
    OutOfRange = 1, // not between 0 and 1, both excluded: to have none of one is to take it away
    Alone,          // there is no other to share with
    PayerShort,     // the payer has too little; ChanceOfBoth is what can be come close to
    TooLarge,       // a weight would be more than the file may hold
};

[[nodiscard]] constexpr const char* ToString(const ChanceRefusal code) noexcept {
    switch (code) {
    case ChanceRefusal::OutOfRange: return "OutOfRange";
    case ChanceRefusal::Alone: return "Alone";
    case ChanceRefusal::PayerShort: return "PayerShort";
    case ChanceRefusal::TooLarge: return "TooLarge";
    }
    return "Unknown";
}

using ChancesResult = GYO::Engine::Base::Result<Chances, GYO::Engine::Base::Error<ChanceRefusal>>;

// How far a chance may be from the one asked for: 0.05 points of a hundred, and for a small one a twentieth of itself.
[[nodiscard]] double ChanceError(double chance);

// 0 to 1.
[[nodiscard]] double ChanceOf(const Chances& chances, std::size_t index);

// The weights with which the one at index has that chance, to its ChanceError; index one past the last is a new one.
// Every other gives or takes in proportion, so any two of them keep their ratio exactly: their weights stay, or are all
// multiplied alike. The first of all needs none of this: any weight is all of the chance.
[[nodiscard]] ChancesResult WithChance(const Chances& chances, std::size_t index, double chance, std::uint64_t maxWeight);

// The same with the sum kept: the payer, another one, alone gives or takes, and all the others keep their chances.
[[nodiscard]] ChancesResult WithChanceFrom(const Chances& chances, std::size_t index, std::size_t payer, double chance,
                                           std::uint64_t maxWeight);

// What the one at index (or a new one) and the payer have together.
[[nodiscard]] double ChanceOfBoth(const Chances& chances, std::size_t index, std::size_t payer);

// Without the one at index: the others share its chance in proportion, or the payer alone takes it.
[[nodiscard]] Chances Without(const Chances& chances, std::size_t index, std::optional<std::size_t> payer = {});

} // namespace editor::data
