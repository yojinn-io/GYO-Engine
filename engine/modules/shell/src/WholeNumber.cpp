#include "WholeNumber.hpp"

#include <cmath>

namespace GYO::Engine::Shell::Detail {

WholeNumber ReadWholeNumber(const Json::Value value) {
    if (value.GetKind() != Json::Kind::Number) return {WholeNumberRead::NotANumber, 0};
    if (value.IsIntegerLiteral()) {
        const auto exact = value.AsInt64();
        if (!exact) return {WholeNumberRead::OutOfRange, 0};
        return {WholeNumberRead::Fits, *exact};
    }
    // A literal with '.', 'e' or 'E': its double, which Parse keeps finite.
    const double number = *value.AsDouble();
    if (std::trunc(number) != number) return {WholeNumberRead::NotWhole, 0};
    // int64 holds [-2^63, 2^63); both bounds are exact doubles.
    constexpr double kLimit = 9223372036854775808.0;
    if (number < -kLimit || number >= kLimit) return {WholeNumberRead::OutOfRange, 0};
    return {WholeNumberRead::Fits, static_cast<std::int64_t>(number)};
}

} // namespace GYO::Engine::Shell::Detail
