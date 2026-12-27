// A chance someone asks for, as the weights a file keeps (editor/data/Chances.hpp).
#include "TestSupport.hpp"

#include "editor/data/Chances.hpp"

#include <cmath>
#include <cstdint>
#include <numeric>
#include <vector>

using namespace editor::data;

namespace {

using Weights = std::vector<std::uint64_t>;
constexpr std::uint64_t kMost = 1'000'000;

Chances Of(Weights weights) { return {std::move(weights), 1}; }
std::uint64_t Sum(const Weights& weights) { return std::accumulate(weights.begin(), weights.end(), std::uint64_t{0}); }

Chances Made(const std::optional<Chances>& made) {
    REQUIRE(made.has_value());
    return *made;
}

// Any two but the one at skip have the ratio they had: compared as products, without rounding.
void SameRatios(const Weights& before, const Weights& after, const std::size_t skip) {
    for (std::size_t a = 0; a < before.size(); ++a) {
        for (std::size_t b = 0; b < before.size(); ++b) {
            if (a != skip && b != skip) CHECK(before[a] * after[b] == before[b] * after[a]);
        }
    }
}

} // namespace

TEST_CASE("one chance is changed and the others keep their weights") {
    const Chances crate = Of({35, 30, 10, 5, 20});
    CHECK(ChanceOf(crate, 1) == 0.3);
    const Chances half = Made(WithChance(crate, 1, 0.5, kMost));
    CHECK(half == Of({35, 70, 10, 5, 20}));
    CHECK(ChanceOf(half, 0) == 0.25);
    CHECK(Made(WithChance(half, 1, 0.3, kMost)) == crate);
}

TEST_CASE("weights are made finer only as far as a chance needs, and coarse again without touching the author's") {
    const Chances crate = Of({35, 30, 10, 5, 20});
    const Chances third = Made(WithChance(crate, 1, 0.33, kMost));
    CHECK(third == Chances{{350, 345, 100, 50, 200}, 10});
    CHECK(Made(WithChance(third, 1, 0.5, kMost)) == Of({35, 70, 10, 5, 20}));
    CHECK(Without(third, 1) == Of({35, 10, 5, 20}));
    // An author's own common factor stays.
    CHECK(Made(WithChance(Of({300, 100, 200}), 1, 0.5, kMost)) == Of({300, 500, 200}));
    CHECK(Without(Of({300, 7, 200}), 1) == Of({300, 200}));
}

TEST_CASE("every chance that can be typed comes within the limit, and the others keep their ratios") {
    for (const Weights& weights : {Weights{35, 30, 10, 5, 20}, Weights{1, 1}, Weights{60, 15, 5, 20}, Weights{7, 1, 1000}, Weights{999, 3, 1}}) {
        for (std::size_t index = 0; index < weights.size(); ++index) {
            for (int tenths = 1; tenths < 1000; ++tenths) {
                CAPTURE(index);
                CAPTURE(tenths);
                const double asked = tenths / 1000.0;
                const Chances made = Made(WithChance(Of(weights), index, asked, 1'000'000'000));
                REQUIRE(std::abs(ChanceOf(made, index) - asked) <= kChanceError);
                SameRatios(weights, made.weights, index);
            }
        }
    }
}

TEST_CASE("changes one after another do not pile up") {
    Chances chances = Of({35, 30, 10, 5, 20});
    for (int round = 0; round < 200; ++round) {
        chances = Made(WithChance(chances, 1, round % 2 == 0 ? 0.123 : 0.457, kMost));
        SameRatios({35, 30, 10, 5, 20}, chances.weights, 1);
    }
    CHECK(Made(WithChance(chances, 1, 0.3, kMost)) == Of({35, 30, 10, 5, 20}));
}

TEST_CASE("one is added and one is taken away") {
    const Chances crate = Of({35, 30, 10, 5, 20});
    const Chances more = Made(WithChance(crate, 5, 0.1, kMost));
    REQUIRE(more.weights.size() == 6);
    CHECK(std::abs(ChanceOf(more, 5) - 0.1) <= kChanceError);
    SameRatios({35, 30, 10, 5, 20, 1}, more.weights, 5);
    CHECK(Without(more, 5) == crate);
}

TEST_CASE("a payer alone gives, and gives back") {
    const Chances crate = Of({35, 30, 10, 5, 20});
    CHECK(MostFrom(crate, 1, 4) == 0.5);
    const Chances paid = Made(WithChance(crate, 1, 0.4, kMost, 4));
    CHECK(paid == Of({35, 40, 10, 5, 10}));
    CHECK(Made(WithChance(paid, 1, 0.3, kMost, 4)) == crate);
    const Chances added = Made(WithChance(crate, 5, 0.1, kMost, 4));
    CHECK(added == Of({35, 30, 10, 5, 10, 10}));
    // Finer weights: the ones that do not pay keep their chances to the last digit.
    const Chances fine = Made(WithChance(crate, 1, 0.333, kMost, 4));
    CHECK(fine.weights[0] * 100 == 35 * Sum(fine.weights));
    CHECK(Made(WithChance(fine, 1, 0.3, kMost, 4)) == crate);
    // It keeps at least something: taking it away is another thing to do.
    CHECK_FALSE(WithChance(crate, 1, 0.5, kMost, 4).has_value());
    CHECK_FALSE(WithChance(crate, 1, 0.6, kMost, 4).has_value());
}

TEST_CASE("what no weights can say is refused") {
    const Chances crate = Of({35, 30, 10, 5, 20});
    for (const double chance : {0.0, 1.0, -0.1, 1.5, std::nan("")}) CHECK_FALSE(WithChance(crate, 1, chance, kMost).has_value());
    CHECK_FALSE(WithChance(Of({5}), 0, 0.5, kMost).has_value()); // nobody to share with
    CHECK_FALSE(WithChance(Of({}), 0, 0.5, kMost).has_value());
    // More than the file may hold, by the one asked for or by the others.
    CHECK_FALSE(WithChance(crate, 1, 0.5, 69).has_value());
    CHECK(WithChance(crate, 1, 0.5, 70).has_value());
    CHECK_FALSE(WithChance(crate, 1, 0.33, 349).has_value());
    CHECK(WithChance(crate, 1, 0.33, 350).has_value());
}
