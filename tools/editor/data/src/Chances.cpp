#include "editor/data/Chances.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <string>
#include <utility>

namespace editor::data {
namespace {

namespace Base = GYO::Engine::Base;
using Weights = std::vector<std::uint64_t>;

std::uint64_t Sum(const Weights& weights) {
    return std::accumulate(weights.begin(), weights.end(), std::uint64_t{0});
}

Base::Err<Base::Error<ChanceRefusal>> Refused(const ChanceRefusal why, std::string message) {
    return Base::Err(Base::Error<ChanceRefusal>::Make(why, std::move(message)));
}

// The most that was multiplied in here and that every one of the weights, and number, can be divided by.
std::uint64_t Common(const Weights& weights, const std::uint64_t scale, const std::uint64_t number = 0) {
    return std::accumulate(weights.begin(), weights.end(), std::gcd(scale, number),
                           [](const std::uint64_t common, const std::uint64_t weight) { return std::gcd(common, weight); });
}

bool IsNear(const std::uint64_t weight, const std::uint64_t sum, const double chance) {
    return std::abs(static_cast<double>(weight) / static_cast<double>(sum) - chance) <= ChanceError(chance);
}

// The weights with those at the two places left out.
Weights Others(const Chances& chances, const std::size_t index, const std::optional<std::size_t> payer = {}) {
    Weights others = chances.weights;
    if (index == others.size()) others.push_back(0);
    others[index] = 0;
    if (payer) others[*payer] = 0;
    return others;
}

// Ten times finer each time, until weigh(finer) gives the weights: none to go on.
template <typename Weigh>
ChancesResult Finer(const Weights& others, const std::uint64_t maxWeight, const Weigh& weigh) {
    const std::uint64_t largest = *std::max_element(others.begin(), others.end());
    for (std::uint64_t finer = 1; largest <= maxWeight / finer; finer *= 10) {
        std::optional<Chances> made = weigh(finer);
        if (!made) {
            if (finer > maxWeight / 10) break;
            continue;
        }
        if (*std::max_element(made->weights.begin(), made->weights.end()) > maxWeight) break;
        return std::move(*made);
    }
    return Refused(ChanceRefusal::TooLarge, "a weight would be more than the file may hold");
}

Chances Multiplied(Weights weights, const std::uint64_t finer, const std::uint64_t scale) {
    for (std::uint64_t& weight : weights) weight *= finer;
    return {std::move(weights), scale * finer};
}

void Divide(Weights& weights, const std::uint64_t by) {
    for (std::uint64_t& weight : weights) weight /= by;
}

} // namespace

double ChanceError(const double chance) { return std::min(0.0005, chance / 20); }

double ChanceOf(const Chances& chances, const std::size_t index) {
    GYO_ASSERT(index < chances.weights.size());
    return static_cast<double>(chances.weights[index]) / static_cast<double>(Sum(chances.weights));
}

double ChanceOfBoth(const Chances& chances, const std::size_t index, const std::size_t payer) {
    GYO_ASSERT(index <= chances.weights.size() && payer < chances.weights.size() && index != payer);
    const std::uint64_t one = index < chances.weights.size() ? chances.weights[index] : 0;
    return static_cast<double>(one + chances.weights[payer]) / static_cast<double>(Sum(chances.weights));
}

ChancesResult WithChance(const Chances& chances, const std::size_t index, const double chance, const std::uint64_t maxWeight) {
    GYO_ASSERT(index <= chances.weights.size());
    if (!(chance > 0.0 && chance < 1.0)) return Refused(ChanceRefusal::OutOfRange, "not a chance between 0 and 1");
    Weights others = Others(chances, index);
    if (Sum(others) == 0) return Refused(ChanceRefusal::Alone, "there is no other to share with");
    const std::uint64_t common = Common(others, chances.scale);
    Divide(others, common);
    const std::uint64_t rest = Sum(others);
    return Finer(others, maxWeight, [&](const std::uint64_t finer) -> std::optional<Chances> {
        const double exact = static_cast<double>(rest * finer) * chance / (1.0 - chance);
        if (exact > static_cast<double>(maxWeight) + 1) return std::nullopt; // also what no whole number holds
        const auto weight = static_cast<std::uint64_t>(std::llround(exact));
        if (!IsNear(weight, rest * finer + weight, chance)) return std::nullopt;
        Chances made = Multiplied(others, finer, chances.scale / common);
        made.weights[index] = weight;
        return made;
    });
}

ChancesResult WithChanceFrom(const Chances& chances, const std::size_t index, const std::size_t payer, const double chance,
                             const std::uint64_t maxWeight) {
    const double both = ChanceOfBoth(chances, index, payer);
    if (!(chance > 0.0 && chance < 1.0)) return Refused(ChanceRefusal::OutOfRange, "not a chance between 0 and 1");
    // Within a rounding of all they have is all they have.
    if (chance >= both * (1.0 - 1e-12)) return Refused(ChanceRefusal::PayerShort, "the payer has too little");
    Weights others = Others(chances, index, payer);
    const std::uint64_t common = Common(others, chances.scale, Sum(chances.weights));
    Divide(others, common);
    const std::uint64_t sum = Sum(chances.weights) / common;
    const std::uint64_t shared = sum - Sum(others);
    return Finer(others, maxWeight, [&](const std::uint64_t finer) -> std::optional<Chances> {
        const auto weight = static_cast<std::uint64_t>(std::llround(static_cast<double>(sum * finer) * chance));
        // The payer keeps something: near what both have, that too may need finer weights.
        if (!IsNear(weight, sum * finer, chance) || weight >= shared * finer) return std::nullopt;
        Chances made = Multiplied(others, finer, chances.scale / common);
        made.weights[index] = weight;
        made.weights[payer] = shared * finer - weight;
        return made;
    });
}

Chances Without(const Chances& chances, const std::size_t index, const std::optional<std::size_t> payer) {
    GYO_ASSERT(index < chances.weights.size() && (!payer || (*payer < chances.weights.size() && *payer != index)));
    Chances left = chances;
    if (payer) left.weights[*payer] += left.weights[index];
    left.weights.erase(left.weights.begin() + static_cast<std::ptrdiff_t>(index));
    const std::uint64_t common = Common(left.weights, left.scale);
    Divide(left.weights, common);
    left.scale /= common;
    return left;
}

} // namespace editor::data
