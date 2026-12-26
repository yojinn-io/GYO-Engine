#pragma once

// An order label named by a string literal, for tests whose System and set names are throwaway ("One", "Gone"):
// OrderName<"One">{} is a Kernel::OrderLabel whose kName is "One". A product writes one type per target instead, so a
// misspelt target does not compile; a test that needs a name no schedule has (an unresolved order) writes it here.
// A set's name is a SetName.

#include "engine/kernel/Declarations.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

namespace GYO::Test {

template <std::size_t N>
struct LabelText {
    // Implicit: the string literal of OrderName<"...">.
    constexpr LabelText(const char (&text)[N]) { std::copy_n(text, N, chars); }
    char chars[N]{};
};

template <LabelText Text>
struct OrderName final {
    static constexpr std::string_view kName{Text.chars, sizeof(Text.chars) - 1};
};

// The same for a set: SetName<"Gen">{} is a Kernel::SetLabelType, for Mount::sets and for an order to the set's members.
template <LabelText Text>
struct SetName final : GYO::Kernel::SetLabel {
    static constexpr std::string_view kName{Text.chars, sizeof(Text.chars) - 1};
};

// OrderName<Prefix> followed by the decimal N, for a test that registers a numbered row of Systems ("Count0" ...).
template <LabelText Prefix, std::size_t N>
struct NumberedOrderName final {
    static constexpr std::string_view kPrefix = OrderName<Prefix>::kName;
    static constexpr std::size_t kDigits = [] {
        std::size_t digits = 1;
        for (std::size_t rest = N; rest >= 10; rest /= 10) ++digits;
        return digits;
    }();
    static constexpr auto kChars = [] {
        std::array<char, kPrefix.size() + kDigits> chars{};
        std::copy(kPrefix.begin(), kPrefix.end(), chars.begin());
        std::size_t rest = N;
        for (std::size_t i = chars.size(); i > kPrefix.size(); --i) {
            chars[i - 1] = static_cast<char>('0' + rest % 10);
            rest /= 10;
        }
        return chars;
    }();
    static constexpr std::string_view kName{kChars.data(), kChars.size()};
};

static_assert(NumberedOrderName<"System", 0>::kName == "System0");
static_assert(NumberedOrderName<"System", 495>::kName == "System495");

} // namespace GYO::Test
