#pragma once

// The codec the net Module makes from a type's own fields (net-sync-diff-eb declaration 3.2-3.3b). The author writes
// no encode or decode: every field is written as it is (each on its own, little-endian, as Codec.hpp's NetWriter
// writes numbers), so a field cannot be left out or narrowed, and decoding gives every field back bit for bit.
//
//   struct Hit { std::uint64_t tick; EntityId attacker; Part part; };   // an aggregate: no constructor, all public
//   Net::FieldCodec<Hit>()                                              // Codec<Hit>, lossless
//
// A type has one (FieldEncodable) when it is one of:
//   - a fixed-width integer (std::int8_t ... std::uint64_t as these very types), bool, float, double, or an enum class
//     whose underlying type is a fixed-width integer;
//   - std::string; std::vector<E> (E not bool, E at least one byte on the wire); std::array<E, N>; std::optional<E>;
//   - Fixed<I, Scale> (below);
//   - an aggregate of 1 to kMaxFields fields with no base class, each field neither const nor a reference and itself
//     one of these.
// Anything else has none: a pointer, long and the other integers whose width differs between platforms, char,
// wchar_t, an enum that is not an enum class, unordered containers (their order is the standard library's), std::map,
// std::pair, std::tuple, std::vector<bool>, a class with a constructor or a private member.
// Two kinds of type do not compile at all instead of having none: an aggregate with a C array member, and one with a
// base class (the count of its fields comes out one too many, and the structured binding then fails). A recursive
// type (a vector of itself) does not compile either.
//
// The precision of a value is its type's: a field that is to go with less precision is a Fixed, at every end (the
// server's own value too), so the same operations give the same value everywhere. The codec has no precision of its
// own.
//
// What goes into the protocol hash: the signature (the shape of the encoding; a field renamed does not change it)
// and the author's T::kNetVersion (optional, default 1), raised when a meaning changes that the shape does not show
// (FieldHashText; a Diffable type's registration writes it as text, a Replicate codec's version is its hash).

#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#include <array>

#include "engine/base/Assert.hpp"
#include "engine/base/Fnv1a.hpp"
#include "engine/net/Codec.hpp"

namespace GYO::Engine::Net {

namespace Detail {

template <class T>
concept FixedWidthInteger = std::same_as<T, std::int8_t> || std::same_as<T, std::int16_t> || std::same_as<T, std::int32_t> ||
                            std::same_as<T, std::int64_t> || std::same_as<T, std::uint8_t> || std::same_as<T, std::uint16_t> ||
                            std::same_as<T, std::uint32_t> || std::same_as<T, std::uint64_t>;

} // namespace Detail

// A fixed-point number, raw / Scale: a value with a precision of its own, kept as an integer at every end (declaration
// 3.3a). From and Value convert; an operation that changes it should change raw (integer arithmetic gives the same
// result on every platform).
template <class I, std::int64_t Scale>
struct Fixed {
    static_assert(Detail::FixedWidthInteger<I>, "Net::Fixed: raw is a fixed-width integer");
    static_assert(Scale > 0, "Net::Fixed: Scale is positive");

    static constexpr std::int64_t kScale = Scale;

    I raw = 0;

    // value * Scale, rounded half away from zero and clamped to I (NaN: 0).
    [[nodiscard]] static Fixed From(const float value) noexcept {
        const double scaled = std::round(static_cast<double>(value) * static_cast<double>(Scale));
        if (scaled != scaled) return Fixed{};
        if (scaled <= static_cast<double>(std::numeric_limits<I>::min())) return Fixed{std::numeric_limits<I>::min()};
        if (scaled >= static_cast<double>(std::numeric_limits<I>::max())) return Fixed{std::numeric_limits<I>::max()};
        return Fixed{static_cast<I>(scaled)};
    }
    [[nodiscard]] float Value() const noexcept { return static_cast<float>(static_cast<double>(raw) / static_cast<double>(Scale)); }
    friend bool operator==(const Fixed&, const Fixed&) = default;
};

// The most fields an aggregate with a generated codec has.
inline constexpr std::size_t kMaxFields = 32;

namespace Detail {

static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559, "FieldCodec: IEEE floating point");

template <class T>
inline constexpr bool kIsVector = false;
template <class E, class A>
inline constexpr bool kIsVector<std::vector<E, A>> = std::same_as<A, std::allocator<E>>;
template <class T>
inline constexpr bool kIsArray = false;
template <class E, std::size_t N>
inline constexpr bool kIsArray<std::array<E, N>> = true;
template <class T>
inline constexpr bool kIsOptional = false;
template <class E>
inline constexpr bool kIsOptional<std::optional<E>> = true;
template <class T>
inline constexpr bool kIsFixed = false;
template <class I, std::int64_t Scale>
inline constexpr bool kIsFixed<Fixed<I, Scale>> = true;

template <class T>
concept ScopedEnum = std::is_enum_v<T> && !std::is_convertible_v<T, std::underlying_type_t<T>> && FixedWidthInteger<std::underlying_type_t<T>>;

// A number on the wire as NetWriter::Value writes it.
template <class T>
concept WireValue = FixedWidthInteger<T> || std::same_as<T, bool> || std::same_as<T, float> || std::same_as<T, double> || ScopedEnum<T>;

// Stands for any field's initializer when counting an aggregate's fields (unevaluated only).
struct AnyField {
    template <class U>
    constexpr operator U&() const&& noexcept {
        return *Nothing<U>();
    }
    // Never called: a body keeps compilers from warning that the conversion is not defined.
    template <class U>
    static constexpr U* Nothing() noexcept {
        return nullptr;
    }
};

template <class T, std::size_t... I>
constexpr bool InitializableWith(std::index_sequence<I...>) {
    return requires { T{((void)I, AnyField{})...}; };
}

// The aggregate's field count: the most initializers it takes (kMaxFields + 1: more than kMaxFields). A C array
// member or a base class makes it too many (see the top).
template <class T, std::size_t N = 0>
constexpr std::size_t FieldCount() {
    if constexpr (N > kMaxFields) {
        return N;
    } else if constexpr (!InitializableWith<T>(std::make_index_sequence<N + 1>{})) {
        return N;
    } else {
        return FieldCount<T, N + 1>();
    }
}

// Calls visit with every field of the aggregate value, in declaration order (structured bindings; one branch a field
// count). Generated for 1 to 32 fields (kMaxFields).
template <std::size_t N, class T, class Visit>
constexpr decltype(auto) ApplyFields(T& value, Visit&& visit) {
    if constexpr (N == 0) {
        static_assert(N != 0, "FieldCodec: an aggregate with no field has no codec");
    } else if constexpr (N == 1) {
        auto& [f0] = value;
        return visit(f0);
    } else if constexpr (N == 2) {
        auto& [f0, f1] = value;
        return visit(f0, f1);
    } else if constexpr (N == 3) {
        auto& [f0, f1, f2] = value;
        return visit(f0, f1, f2);
    } else if constexpr (N == 4) {
        auto& [f0, f1, f2, f3] = value;
        return visit(f0, f1, f2, f3);
    } else if constexpr (N == 5) {
        auto& [f0, f1, f2, f3, f4] = value;
        return visit(f0, f1, f2, f3, f4);
    } else if constexpr (N == 6) {
        auto& [f0, f1, f2, f3, f4, f5] = value;
        return visit(f0, f1, f2, f3, f4, f5);
    } else if constexpr (N == 7) {
        auto& [f0, f1, f2, f3, f4, f5, f6] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6);
    } else if constexpr (N == 8) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7);
    } else if constexpr (N == 9) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8);
    } else if constexpr (N == 10) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9);
    } else if constexpr (N == 11) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10);
    } else if constexpr (N == 12) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11);
    } else if constexpr (N == 13) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12);
    } else if constexpr (N == 14) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13);
    } else if constexpr (N == 15) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14);
    } else if constexpr (N == 16) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15);
    } else if constexpr (N == 17) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16);
    } else if constexpr (N == 18) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17);
    } else if constexpr (N == 19) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18);
    } else if constexpr (N == 20) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19);
    } else if constexpr (N == 21) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20);
    } else if constexpr (N == 22) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21);
    } else if constexpr (N == 23) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22);
    } else if constexpr (N == 24) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23);
    } else if constexpr (N == 25) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24);
    } else if constexpr (N == 26) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25);
    } else if constexpr (N == 27) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26);
    } else if constexpr (N == 28) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27);
    } else if constexpr (N == 29) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28);
    } else if constexpr (N == 30) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29);
    } else if constexpr (N == 31) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30);
    } else if constexpr (N == 32) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30, f31] = value;
        return visit(f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30, f31);
    } else {
        static_assert(N <= kMaxFields, "FieldCodec: at most kMaxFields fields");
    }
}

// The declared types of the aggregate's N fields (decltype of a structured binding keeps a member's const and reference:
// a field that is either has no codec).
// The bindings are named in decltype only; the void casts mark them used (MSVC C4189).
template <std::size_t N, class T>
auto FieldTypesOf(T& value) {
    if constexpr (N == 0) {
        return std::type_identity<std::tuple<>>{};
    } else if constexpr (N == 1) {
        auto& [f0] = value;
        ((void)f0);
        return std::type_identity<std::tuple<decltype(f0)>>{};
    } else if constexpr (N == 2) {
        auto& [f0, f1] = value;
        ((void)f0, (void)f1);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1)>>{};
    } else if constexpr (N == 3) {
        auto& [f0, f1, f2] = value;
        ((void)f0, (void)f1, (void)f2);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2)>>{};
    } else if constexpr (N == 4) {
        auto& [f0, f1, f2, f3] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3)>>{};
    } else if constexpr (N == 5) {
        auto& [f0, f1, f2, f3, f4] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4)>>{};
    } else if constexpr (N == 6) {
        auto& [f0, f1, f2, f3, f4, f5] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5)>>{};
    } else if constexpr (N == 7) {
        auto& [f0, f1, f2, f3, f4, f5, f6] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6)>>{};
    } else if constexpr (N == 8) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7)>>{};
    } else if constexpr (N == 9) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8)>>{};
    } else if constexpr (N == 10) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9)>>{};
    } else if constexpr (N == 11) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10)>>{};
    } else if constexpr (N == 12) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11)>>{};
    } else if constexpr (N == 13) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12)>>{};
    } else if constexpr (N == 14) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13)>>{};
    } else if constexpr (N == 15) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14)>>{};
    } else if constexpr (N == 16) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15)>>{};
    } else if constexpr (N == 17) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16)>>{};
    } else if constexpr (N == 18) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17)>>{};
    } else if constexpr (N == 19) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18)>>{};
    } else if constexpr (N == 20) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19)>>{};
    } else if constexpr (N == 21) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20)>>{};
    } else if constexpr (N == 22) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21)>>{};
    } else if constexpr (N == 23) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21, (void)f22);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21), decltype(f22)>>{};
    } else if constexpr (N == 24) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21, (void)f22, (void)f23);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21), decltype(f22), decltype(f23)>>{};
    } else if constexpr (N == 25) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21, (void)f22, (void)f23, (void)f24);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21), decltype(f22), decltype(f23), decltype(f24)>>{};
    } else if constexpr (N == 26) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21, (void)f22, (void)f23, (void)f24, (void)f25);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21), decltype(f22), decltype(f23), decltype(f24), decltype(f25)>>{};
    } else if constexpr (N == 27) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21, (void)f22, (void)f23, (void)f24, (void)f25, (void)f26);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21), decltype(f22), decltype(f23), decltype(f24), decltype(f25), decltype(f26)>>{};
    } else if constexpr (N == 28) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21, (void)f22, (void)f23, (void)f24, (void)f25, (void)f26, (void)f27);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21), decltype(f22), decltype(f23), decltype(f24), decltype(f25), decltype(f26), decltype(f27)>>{};
    } else if constexpr (N == 29) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21, (void)f22, (void)f23, (void)f24, (void)f25, (void)f26, (void)f27, (void)f28);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21), decltype(f22), decltype(f23), decltype(f24), decltype(f25), decltype(f26), decltype(f27), decltype(f28)>>{};
    } else if constexpr (N == 30) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21, (void)f22, (void)f23, (void)f24, (void)f25, (void)f26, (void)f27, (void)f28, (void)f29);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21), decltype(f22), decltype(f23), decltype(f24), decltype(f25), decltype(f26), decltype(f27), decltype(f28), decltype(f29)>>{};
    } else if constexpr (N == 31) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21, (void)f22, (void)f23, (void)f24, (void)f25, (void)f26, (void)f27, (void)f28, (void)f29, (void)f30);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21), decltype(f22), decltype(f23), decltype(f24), decltype(f25), decltype(f26), decltype(f27), decltype(f28), decltype(f29), decltype(f30)>>{};
    } else if constexpr (N == 32) {
        auto& [f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30, f31] = value;
        ((void)f0, (void)f1, (void)f2, (void)f3, (void)f4, (void)f5, (void)f6, (void)f7, (void)f8, (void)f9, (void)f10, (void)f11, (void)f12, (void)f13, (void)f14, (void)f15, (void)f16, (void)f17, (void)f18, (void)f19, (void)f20, (void)f21, (void)f22, (void)f23, (void)f24, (void)f25, (void)f26, (void)f27, (void)f28, (void)f29, (void)f30, (void)f31);
        return std::type_identity<std::tuple<decltype(f0), decltype(f1), decltype(f2), decltype(f3), decltype(f4), decltype(f5), decltype(f6), decltype(f7), decltype(f8), decltype(f9), decltype(f10), decltype(f11), decltype(f12), decltype(f13), decltype(f14), decltype(f15), decltype(f16), decltype(f17), decltype(f18), decltype(f19), decltype(f20), decltype(f21), decltype(f22), decltype(f23), decltype(f24), decltype(f25), decltype(f26), decltype(f27), decltype(f28), decltype(f29), decltype(f30), decltype(f31)>>{};
    }
}

template <class T>
using FieldTypes = typename decltype(FieldTypesOf<FieldCount<T>()>(std::declval<T&>()))::type;

template <class T>
consteval bool Encodable();

template <class Tuple>
struct AllEncodable;
template <class... F>
struct AllEncodable<std::tuple<F...>> {
    static constexpr bool value = ((!std::is_const_v<std::remove_reference_t<F>> && !std::is_reference_v<F> && Encodable<F>()) && ...);
};

template <class T>
consteval bool AggregateEncodable() {
    if constexpr (!std::is_class_v<T> || std::is_union_v<T> || !std::is_aggregate_v<T>) {
        return false;
    } else {
        constexpr std::size_t count = FieldCount<T>();
        if constexpr (count == 0 || count > kMaxFields) {
            return false;
        } else {
            return AllEncodable<FieldTypes<T>>::value;
        }
    }
}

template <class T>
consteval std::size_t MinSize();

template <class T>
consteval bool Encodable() {
    if constexpr (WireValue<T> || std::same_as<T, std::string> || kIsFixed<T>) {
        return true;
    } else if constexpr (kIsVector<T>) {
        using E = typename T::value_type;
        if constexpr (std::same_as<E, bool> || !Encodable<E>()) {
            return false;
        } else {
            // The count's bound (decode) divides by it: an element of no bytes would leave a count unbounded.
            return MinSize<E>() >= 1;
        }
    } else if constexpr (kIsArray<T> || kIsOptional<T>) {
        return Encodable<typename T::value_type>();
    } else {
        return AggregateEncodable<T>();
    }
}

// The fewest bytes a value of T takes on the wire.
template <class T>
consteval std::size_t MinSize() {
    if constexpr (std::same_as<T, bool>) {
        return 1;
    } else if constexpr (ScopedEnum<T>) {
        return sizeof(std::underlying_type_t<T>);
    } else if constexpr (WireValue<T>) {
        return sizeof(T);
    } else if constexpr (kIsFixed<T>) {
        return sizeof(T::raw);
    } else if constexpr (std::same_as<T, std::string> || kIsVector<T>) {
        return sizeof(std::uint32_t);
    } else if constexpr (kIsOptional<T>) {
        return 1;
    } else if constexpr (kIsArray<T>) {
        return std::tuple_size_v<T> * MinSize<typename T::value_type>();
    } else {
        return []<class... F>(std::type_identity<std::tuple<F...>>) { return (std::size_t{0} + ... + MinSize<std::remove_cvref_t<F>>()); }(
            std::type_identity<FieldTypes<T>>{});
    }
}

template <class I>
std::string IntegerSignature() {
    return std::string(std::is_signed_v<I> ? "i" : "u") + std::to_string(8 * sizeof(I));
}

template <class T>
std::string Signature() {
    if constexpr (std::same_as<T, bool>) {
        return "b";
    } else if constexpr (std::same_as<T, float>) {
        return "f32";
    } else if constexpr (std::same_as<T, double>) {
        return "f64";
    } else if constexpr (ScopedEnum<T>) {
        return IntegerSignature<std::underlying_type_t<T>>();
    } else if constexpr (FixedWidthInteger<T>) {
        return IntegerSignature<T>();
    } else if constexpr (kIsFixed<T>) {
        using I = std::remove_cvref_t<decltype(T::raw)>;
        return "fx<" + IntegerSignature<I>() + ">/" + std::to_string(T::kScale);
    } else if constexpr (std::same_as<T, std::string>) {
        return "str";
    } else if constexpr (kIsVector<T>) {
        return "vec<" + Signature<typename T::value_type>() + ">";
    } else if constexpr (kIsArray<T>) {
        return "arr<" + Signature<typename T::value_type>() + ";" + std::to_string(std::tuple_size_v<T>) + ">";
    } else if constexpr (kIsOptional<T>) {
        return "opt<" + Signature<typename T::value_type>() + ">";
    } else {
        return []<class... F>(std::type_identity<std::tuple<F...>>) {
            std::string text = "{";
            bool first = true;
            ((text += (first ? "" : ","), text += Signature<std::remove_cvref_t<F>>(), first = false), ...);
            return text + "}";
        }(std::type_identity<FieldTypes<T>>{});
    }
}

template <class T>
void Encode(NetWriter& writer, const T& value) {
    if constexpr (WireValue<T>) {
        writer.Value(value);
    } else if constexpr (kIsFixed<T>) {
        writer.Value(value.raw);
    } else if constexpr (std::same_as<T, std::string>) {
        GYO_ASSERT(value.size() <= std::numeric_limits<std::uint32_t>::max() && "FieldCodec: a string is at most 2^32 - 1 bytes");
        writer.Value(static_cast<std::uint32_t>(value.size()));
        writer.Bytes(std::as_bytes(std::span<const char>(value.data(), value.size())));
    } else if constexpr (kIsVector<T>) {
        GYO_ASSERT(value.size() <= std::numeric_limits<std::uint32_t>::max() && "FieldCodec: a vector has at most 2^32 - 1 elements");
        writer.Value(static_cast<std::uint32_t>(value.size()));
        for (const auto& element : value) Encode(writer, element);
    } else if constexpr (kIsArray<T>) {
        for (const auto& element : value) Encode(writer, element);
    } else if constexpr (kIsOptional<T>) {
        writer.Value(static_cast<std::uint8_t>(value.has_value() ? 1 : 0));
        if (value) Encode(writer, *value);
    } else {
        ApplyFields<FieldCount<T>()>(value, [&writer](const auto&... field) { (Encode(writer, field), ...); });
    }
}

// false: the bytes are not a T (value is then partly written).
template <class T>
[[nodiscard]] bool Decode(NetReader& reader, T& value) {
    if constexpr (WireValue<T>) {
        return reader.Value(value);
    } else if constexpr (kIsFixed<T>) {
        return reader.Value(value.raw);
    } else if constexpr (std::same_as<T, std::string>) {
        std::uint32_t size = 0;
        std::span<const std::byte> bytes;
        if (!reader.Value(size) || !reader.Bytes(size, bytes)) return false;
        value.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        return true;
    } else if constexpr (kIsVector<T>) {
        using E = typename T::value_type;
        std::uint32_t count = 0;
        if (!reader.Value(count) || count > reader.Remaining() / MinSize<E>()) return false;
        value.assign(count, E{});
        for (auto& element : value) {
            if (!Decode(reader, element)) return false;
        }
        return true;
    } else if constexpr (kIsArray<T>) {
        for (auto& element : value) {
            if (!Decode(reader, element)) return false;
        }
        return true;
    } else if constexpr (kIsOptional<T>) {
        std::uint8_t present = 0;
        if (!reader.Value(present) || present > 1) return false;
        if (present == 0) {
            value.reset();
            return true;
        }
        return Decode(reader, value.emplace());
    } else {
        return ApplyFields<FieldCount<T>()>(value, [&reader](auto&... field) { return (Decode(reader, field) && ...); });
    }
}

} // namespace Detail

// Whether the net Module makes T's codec (the list at the top).
template <class T>
concept FieldEncodable = Detail::Encodable<T>();

// T::kNetVersion, or 1: raised by the author when a meaning changes that the encoding's shape does not show (what an
// operation does, what an enum value stands for, a unit).
template <class T>
[[nodiscard]] constexpr std::uint32_t NetVersionOf() {
    if constexpr (requires { T::kNetVersion; }) {
        static_assert(T::kNetVersion >= 1, "kNetVersion is at least 1");
        return static_cast<std::uint32_t>(T::kNetVersion);
    } else {
        return 1;
    }
}

// The shape of T's encoding, e.g. {vec<{u64,u64,u8}>}: what goes into the protocol hash for a generated codec.
template <FieldEncodable T>
[[nodiscard]] std::string FieldSignature() {
    return Detail::Signature<T>();
}

// What the protocol hash takes of a generated codec: its signature and the author's version, as text.
template <FieldEncodable T>
[[nodiscard]] std::string FieldHashText() {
    return FieldSignature<T>() + ":v=" + std::to_string(NetVersionOf<T>());
}

// The codec made from T's fields. Its version is FieldHashText's FNV-1a folded to 32 bits, so that a codec given as
// Replicate's (whose hash takes the version alone) changes the hash when the shape or kNetVersion does.
template <FieldEncodable T>
[[nodiscard]] Codec<T> FieldCodec() {
    Codec<T> codec;
    codec.encode = [](NetWriter& writer, const T& value) { Detail::Encode(writer, value); };
    codec.decode = [](NetReader& reader, T& value) { return Detail::Decode(reader, value); };
    const std::uint64_t hash = Base::Fnv1a64(FieldHashText<T>());
    codec.version = static_cast<std::uint32_t>(hash ^ (hash >> 32));
    return codec;
}

// The default codec: a number or an enum as NetWriter::Value writes it (version 1, as before); an
// aggregate with a generated codec (FieldCodec); any other type none (empty functions): the author gives one.
template <class T>
[[nodiscard]] Codec<T> DefaultCodec() {
    if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>) {
        Codec<T> codec;
        codec.encode = [](NetWriter& writer, const T& value) { writer.Value(value); };
        codec.decode = [](NetReader& reader, T& value) { return reader.Value(value); };
        return codec;
    } else if constexpr (std::is_class_v<T> && std::is_aggregate_v<T> && FieldEncodable<T>) {
        return FieldCodec<T>();
    } else {
        return Codec<T>{};
    }
}

} // namespace GYO::Engine::Net
