// A chance someone asks for, as the weights a file keeps (editor/data/Chances.hpp).
#include "TestSupport.hpp"

#include "editor/data/Chances.hpp"

#include <cmath>
#include <cstdint>
#include <numeric>
#include <utility>
#include <vector>

using namespace editor::data;
using editor_tests::Need;

namespace {

using Weights = std::vector<std::uint64_t>;
constexpr std::uint64_t kMost = 1'000'000;
const Weights kCrate{35, 30, 10, 5, 20};

Chances Of(Weights weights) { return {std::move(weights), 1}; }
std::uint64_t Sum(const Weights& weights) { return std::accumulate(weights.begin(), weights.end(), std::uint64_t{0}); }

ChanceRefusal Refusal(const ChancesResult& result) {
    REQUIRE_FALSE(result.has_value());
    return result.error().code;
}

// Whether any two but the one at skip have the ratio they had: compared as products, without rounding.
bool SameRatios(const Weights& before, const Weights& after, const std::size_t skip) {
    for (std::size_t a = 0; a < before.size(); ++a) {
        for (std::size_t b = 0; b < before.size(); ++b) {
            if (a != skip && b != skip && before[a] * after[b] != before[b] * after[a]) return false;
        }
    }
    return true;
}

} // namespace

TEST_CASE("one chance is changed and the others keep their weights") {
    CHECK(ChanceOf(Of(kCrate), 1) == 0.3);
    const Chances half = Need(WithChance(Of(kCrate), 1, 0.5, kMost));
    CHECK(half == Of({35, 70, 10, 5, 20}));
    CHECK(ChanceOf(half, 0) == 0.25);
    CHECK(Need(WithChance(half, 1, 0.3, kMost)) == Of(kCrate));
}

TEST_CASE("weights are made finer only as far as a chance needs, and coarse again without touching the author's") {
    const Chances third = Need(WithChance(Of(kCrate), 1, 0.33, kMost));
    CHECK(third == Chances{{350, 345, 100, 50, 200}, 10});
    CHECK(Need(WithChance(third, 1, 0.5, kMost)) == Of({35, 70, 10, 5, 20}));
    CHECK(Without(third, 1) == Of({35, 10, 5, 20}));
    // An author's own common factor stays.
    CHECK(Need(WithChance(Of({300, 100, 200}), 1, 0.5, kMost)) == Of({300, 500, 200}));
    CHECK(Without(Of({300, 7, 200}), 1) == Of({300, 200}));
    Chances read; // as from a file: nothing was multiplied yet
    read.weights = {300, 100, 200};
    CHECK(Need(WithChance(read, 1, 0.5, kMost)).weights == Weights{300, 500, 200});
}

TEST_CASE("every tenth of a hundredth comes near enough, and the others keep their ratios or their chances") {
    for (const Weights& weights : {kCrate, Weights{1, 1}, Weights{60, 15, 5, 20}, Weights{3, 2, 2}, Weights{5, 5, 20}}) {
        for (std::size_t index = 0; index < weights.size(); ++index) {
            const std::size_t payer = index == 0 ? 1 : 0;
            for (int tenths = 1; tenths < 1000; ++tenths) {
                const double asked = tenths / 1000.0;
                CAPTURE(index);
                CAPTURE(asked);
                const Chances made = Need(WithChance(Of(weights), index, asked, kMost));
                CHECK(std::abs(ChanceOf(made, index) - asked) <= ChanceError(asked));
                CHECK(SameRatios(weights, made.weights, index));

                const auto paid = WithChanceFrom(Of(weights), index, payer, asked, kMost);
                REQUIRE(paid.has_value() == (asked < ChanceOfBoth(Of(weights), index, payer)));
                if (!paid) continue;
                CHECK(std::abs(ChanceOf(*paid, index) - asked) <= ChanceError(asked));
                CHECK(paid->weights[payer] >= 1);
                for (std::size_t other = 0; other < weights.size(); ++other) {
                    if (other != index && other != payer) CHECK(paid->weights[other] * Sum(weights) == weights[other] * Sum(paid->weights));
                }
            }
        }
    }
}

TEST_CASE("a small chance is not rounded to another one") {
    const Chances rare = Need(WithChance(Of({900, 900, 1}), 2, 0.0001, kMost));
    CHECK(std::abs(ChanceOf(rare, 2) - 0.0001) <= 0.000005);
    CHECK(ChanceError(0.5) == 0.0005);
}

TEST_CASE("the same one changed again and again does not pile up") {
    Chances chances = Of(kCrate);
    for (int round = 0; round < 200; ++round) {
        chances = Need(WithChance(chances, 1, round % 2 == 0 ? 0.123 : 0.457, kMost));
        REQUIRE(SameRatios(kCrate, chances.weights, 1));
    }
    CHECK(Need(WithChance(chances, 1, 0.3, kMost)) == Of(kCrate));
}

TEST_CASE("one is added and one is taken away") {
    const Chances more = Need(WithChance(Of(kCrate), 5, 0.1, kMost));
    REQUIRE(more.weights.size() == 6);
    CHECK(std::abs(ChanceOf(more, 5) - 0.1) <= ChanceError(0.1));
    CHECK(SameRatios({35, 30, 10, 5, 20, 0}, more.weights, 5));
    CHECK(Without(more, 5) == Of(kCrate));
}

TEST_CASE("a payer alone gives, and is given back") {
    const Chances crate = Of(kCrate);
    CHECK(ChanceOfBoth(crate, 1, 4) == 0.5);
    // A new one has nothing yet, not what the last one that was taken away had.
    Chances shorter = Of({35, 30, 10, 5, 20, 500});
    shorter.weights.pop_back();
    CHECK(ChanceOfBoth(shorter, 5, 4) == 0.2);
    const Chances paid = Need(WithChanceFrom(crate, 1, 4, 0.4, kMost));
    CHECK(paid == Of({35, 40, 10, 5, 10}));
    CHECK(Need(WithChanceFrom(paid, 1, 4, 0.3, kMost)) == crate);
    const Chances added = Need(WithChanceFrom(crate, 5, 4, 0.1, kMost));
    CHECK(added == Of({35, 30, 10, 5, 10, 10}));
    CHECK(Without(added, 5, 4) == crate);
    CHECK(Need(WithChanceFrom(Need(WithChanceFrom(crate, 1, 4, 0.333, kMost)), 1, 4, 0.3, kMost)) == crate);
    // Up to what both have, though the payer is left with next to nothing.
    CHECK(Need(WithChanceFrom(Of({3, 2, 2}), 1, 2, 0.571, kMost)).weights == Weights{3000, 3997, 3});
}

TEST_CASE("what no weights can say is refused, and why") {
    const Chances crate = Of(kCrate);
    for (const double chance : {0.0, 1.0, -0.1, 1.5, std::nan("")}) {
        CHECK(Refusal(WithChance(crate, 1, chance, kMost)) == ChanceRefusal::OutOfRange);
        CHECK(Refusal(WithChanceFrom(crate, 1, 4, chance, kMost)) == ChanceRefusal::OutOfRange);
    }
    CHECK(Refusal(WithChance(Of({5}), 0, 0.5, kMost)) == ChanceRefusal::Alone);
    CHECK(Refusal(WithChance(Of({}), 0, 0.5, kMost)) == ChanceRefusal::Alone);
    CHECK(Refusal(WithChanceFrom(crate, 1, 4, 0.5, kMost)) == ChanceRefusal::PayerShort);
    CHECK(Refusal(WithChanceFrom(crate, 5, 4, 0.2, kMost)) == ChanceRefusal::PayerShort);
    CHECK(Refusal(WithChanceFrom(Of({200, 133, 667}), 0, 1, 33.3 / 100, kMost)) == ChanceRefusal::PayerShort);
    CHECK(Refusal(WithChance(crate, 1, 1.0 - 1e-16, kMost)) == ChanceRefusal::TooLarge);
    // More than the file may hold, by the one asked for or by the others.
    CHECK(Refusal(WithChance(crate, 1, 0.5, 69)) == ChanceRefusal::TooLarge);
    CHECK(WithChance(crate, 1, 0.5, 70).has_value());
    CHECK(Refusal(WithChance(crate, 1, 0.33, 349)) == ChanceRefusal::TooLarge);
    CHECK(WithChance(crate, 1, 0.33, 350).has_value());
    CHECK(Need(WithChance(Of({1}), 1, 0.001, 1000)).weights == Weights{1000, 1});
    CHECK(Refusal(WithChance(crate, 1, 1e-9, kMost)) == ChanceRefusal::TooLarge);
}
