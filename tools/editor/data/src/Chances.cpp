#include "editor/data/Chances.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace editor::data {
namespace {

std::uint64_t Sum(const std::vector<std::uint64_t>& weights) {
    return std::accumulate(weights.begin(), weights.end(), std::uint64_t{0});
}

double WeightAt(const Chances& chances, const std::size_t index) {
    return index < chances.weights.size() ? static_cast<double>(chances.weights[index]) : 0.0;
}

// Divides out what this editor multiplied in, as far as every one of the numbers allows.
void Reduce(std::vector<std::uint64_t>& numbers, std::uint64_t& scale) {
    std::uint64_t common = scale;
    for (const std::uint64_t number : numbers) common = std::gcd(common, number);
    if (common <= 1) return;
    for (std::uint64_t& number : numbers) number /= common;
    scale /= common;
}

} // namespace

double ChanceOf(const Chances& chances, const std::size_t index) {
    GYO_ASSERT(index < chances.weights.size());
    return static_cast<double>(chances.weights[index]) / static_cast<double>(Sum(chances.weights));
}

double MostFrom(const Chances& chances, const std::size_t index, const std::size_t payer) {
    GYO_ASSERT(index <= chances.weights.size() && payer < chances.weights.size() && index != payer);
    return (WeightAt(chances, index) + WeightAt(chances, payer)) / static_cast<double>(Sum(chances.weights));
}

std::optional<Chances> WithChance(const Chances& chances, const std::size_t index, const double chance,
                                  const std::uint64_t most, const std::optional<std::size_t> payer) {
    GYO_ASSERT(index <= chances.weights.size() && (!payer || (*payer < chances.weights.size() && *payer != index)));
    if (!(chance > 0.0 && chance < 1.0)) return std::nullopt;

    // What keeps its weight, then, with a payer, the sum, which is kept too. The two that change are 0 meanwhile.
    std::vector<std::uint64_t> kept = chances.weights;
    if (index == kept.size()) kept.push_back(0);
    kept[index] = 0;
    if (payer) kept[*payer] = 0;
    if (payer) kept.push_back(Sum(chances.weights));
    std::uint64_t scale = chances.scale;
    Reduce(kept, scale);
    std::uint64_t sum = 0;
    if (payer) {
        sum = kept.back();
        kept.pop_back();
    }
    const std::uint64_t others = Sum(kept);
    const std::uint64_t whole = payer ? sum : others;
    if (whole == 0) return std::nullopt;

    // Ten times finer until the chance is near enough. The whole is at least 1, so this ends at most.
    for (std::uint64_t finer = 1; finer <= most; finer *= 10) {
        const double exact = static_cast<double>(whole * finer) * (payer ? chance : chance / (1.0 - chance));
        if (exact > static_cast<double>(most)) return std::nullopt;
        const auto weight = std::max<std::uint64_t>(1, static_cast<std::uint64_t>(std::llround(exact)));
        const std::uint64_t all = payer ? whole * finer : whole * finer + weight;
        if (std::abs(static_cast<double>(weight) / static_cast<double>(all) - chance) > kChanceError) continue;

        Chances made{kept, scale * finer};
        for (std::uint64_t& one : made.weights) one *= finer;
        made.weights[index] = weight;
        if (payer) {
            const std::uint64_t given = others * finer + weight;
            if (given >= all) return std::nullopt;
            made.weights[*payer] = all - given;
        }
        if (*std::max_element(made.weights.begin(), made.weights.end()) > most) return std::nullopt;
        return made;
    }
    return std::nullopt;
}

Chances Without(const Chances& chances, const std::size_t index) {
    GYO_ASSERT(index < chances.weights.size());
    Chances left = chances;
    left.weights.erase(left.weights.begin() + static_cast<std::ptrdiff_t>(index));
    Reduce(left.weights, left.scale);
    return left;
}

} // namespace editor::data
