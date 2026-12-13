// The codec the net Module makes from a type's fields (net-sync-diff-eb declaration 3.2-3.3a, 6.1): every supported
// type goes and comes back bit for bit, bytes that are not a T are refused without reading past the end, the
// signature follows the encoding's shape, and the types that have no codec are named. Synthetic data only.
#include <doctest/doctest.h>

#include <array>
#include <bit>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "engine/net/Codec.hpp"
#include "engine/net/FieldCodec.hpp"

namespace N = GYO::Engine::Net;

namespace {

enum class Part : std::uint8_t { None, Body, Head };
enum class Wide : std::int64_t { Low = -5, High = 1LL << 40 };
enum Plain { PlainA, PlainB };

struct Hit {
    std::uint64_t tick = 0;
    std::uint64_t attacker = 0;
    Part part = Part::None;
    friend bool operator==(const Hit&, const Hit&) = default;
};
struct Log {
    std::vector<Hit> hits;
};
// The same shape as Hit, its fields named otherwise.
struct Renamed {
    std::uint64_t when = 0;
    std::uint64_t who = 0;
    Part where = Part::None;
};
// Hit's fields in another order.
struct Reordered {
    std::uint64_t attacker = 0;
    Part part = Part::None;
    std::uint64_t tick = 0;
};
struct Inner {
    std::optional<std::string> label;
    std::array<Wide, 3> wides{};
    friend bool operator==(const Inner&, const Inner&) = default;
};
struct Everything {
    bool flag = false;
    std::int8_t i8 = 0;
    std::int16_t i16 = 0;
    std::int32_t i32 = 0;
    std::int64_t i64 = 0;
    std::uint8_t u8 = 0;
    std::uint16_t u16 = 0;
    std::uint32_t u32 = 0;
    std::uint64_t u64 = 0;
    float f32 = 0.0F;
    double f64 = 0.0;
    std::string text;
    std::vector<Inner> inners;
    std::optional<Hit> maybe;
    N::Fixed<std::int32_t, 1000> fixed;
    // Compared bit for bit (floats: -0.0 and NaN payloads), below.
};
struct Versioned {
    std::uint32_t value = 0;
    static constexpr std::uint32_t kNetVersion = 3;
};
struct Unversioned {
    std::uint32_t value = 0;
};

struct One {
    std::uint8_t f0 = 0;
};
struct Two {
    std::uint8_t f0 = 0, f1 = 0;
};
struct ThirtyOne {
    std::uint8_t f0 = 0, f1 = 0, f2 = 0, f3 = 0, f4 = 0, f5 = 0, f6 = 0, f7 = 0, f8 = 0, f9 = 0, f10 = 0, f11 = 0, f12 = 0, f13 = 0, f14 = 0,
                 f15 = 0, f16 = 0, f17 = 0, f18 = 0, f19 = 0, f20 = 0, f21 = 0, f22 = 0, f23 = 0, f24 = 0, f25 = 0, f26 = 0, f27 = 0, f28 = 0,
                 f29 = 0, f30 = 0;
};
struct ThirtyTwo {
    std::uint8_t f0 = 0, f1 = 0, f2 = 0, f3 = 0, f4 = 0, f5 = 0, f6 = 0, f7 = 0, f8 = 0, f9 = 0, f10 = 0, f11 = 0, f12 = 0, f13 = 0, f14 = 0,
                 f15 = 0, f16 = 0, f17 = 0, f18 = 0, f19 = 0, f20 = 0, f21 = 0, f22 = 0, f23 = 0, f24 = 0, f25 = 0, f26 = 0, f27 = 0, f28 = 0,
                 f29 = 0, f30 = 0, f31 = 0;
};
struct ThirtyThree {
    std::uint8_t f0 = 0, f1 = 0, f2 = 0, f3 = 0, f4 = 0, f5 = 0, f6 = 0, f7 = 0, f8 = 0, f9 = 0, f10 = 0, f11 = 0, f12 = 0, f13 = 0, f14 = 0,
                 f15 = 0, f16 = 0, f17 = 0, f18 = 0, f19 = 0, f20 = 0, f21 = 0, f22 = 0, f23 = 0, f24 = 0, f25 = 0, f26 = 0, f27 = 0, f28 = 0,
                 f29 = 0, f30 = 0, f31 = 0, f32 = 0;
};

// Types with no codec (declaration 3.2, the kind whose concept is false).
class Private {
    std::uint32_t value_ = 0;

public:
    [[nodiscard]] std::uint32_t Value() const { return value_; }
};
struct WithConstructor {
    explicit WithConstructor(std::uint32_t v) : value(v) {}
    std::uint32_t value;
};
struct Empty {};
struct ConstField {
    const std::uint32_t value = 0;
};
struct RefField {
    std::uint32_t& value;
};
struct HasPointer {
    std::uint32_t* value = nullptr;
};
struct HasPlainEnum {
    Plain value = PlainA;
};

template <class T>
std::vector<std::byte> Encoded(const T& value) {
    std::vector<std::byte> bytes;
    N::NetWriter writer(bytes);
    N::FieldCodec<T>().encode(writer, value);
    return bytes;
}
template <class T>
bool DecodedWhole(const std::vector<std::byte>& bytes, T& value) {
    N::NetReader reader(bytes);
    return N::FieldCodec<T>().decode(reader, value) && reader.Remaining() == 0;
}
template <class T>
bool Refused(const std::vector<std::byte>& bytes) {
    T value{};
    N::NetReader reader(bytes);
    return !N::FieldCodec<T>().decode(reader, value);
}
std::vector<std::byte> Bytes(std::initializer_list<int> values) {
    std::vector<std::byte> out;
    for (const int v : values) out.push_back(static_cast<std::byte>(v));
    return out;
}

} // namespace

TEST_CASE("fieldcodec: every supported type goes and comes back bit for bit") {
    Everything value;
    value.flag = true;
    value.i8 = -7;
    value.i16 = -30'000;
    value.i32 = -2'000'000'000;
    value.i64 = std::numeric_limits<std::int64_t>::min();
    value.u8 = 250;
    value.u16 = 65'000;
    value.u32 = 4'000'000'000U;
    value.u64 = std::numeric_limits<std::uint64_t>::max();
    value.f32 = std::bit_cast<float>(std::uint32_t{0x7FC0'1234U});  // a NaN with a payload
    value.f64 = -0.0;
    value.text = std::string("a\0b", 3);
    value.inners = {Inner{std::string("x"), {Wide::Low, Wide::High, Wide::Low}}, Inner{std::nullopt, {}}};
    value.maybe = Hit{9, 4, Part::Head};
    value.fixed = N::Fixed<std::int32_t, 1000>{-1234};
    const auto bytes = Encoded(value);
    Everything back;
    REQUIRE(DecodedWhole(bytes, back));
    CHECK(back.flag == value.flag);
    CHECK(back.i8 == value.i8);
    CHECK(back.i16 == value.i16);
    CHECK(back.i32 == value.i32);
    CHECK(back.i64 == value.i64);
    CHECK(back.u8 == value.u8);
    CHECK(back.u16 == value.u16);
    CHECK(back.u32 == value.u32);
    CHECK(back.u64 == value.u64);
    CHECK(std::bit_cast<std::uint32_t>(back.f32) == std::bit_cast<std::uint32_t>(value.f32));
    CHECK(std::bit_cast<std::uint64_t>(back.f64) == std::bit_cast<std::uint64_t>(value.f64));
    CHECK(back.text == value.text);
    CHECK(back.inners == value.inners);
    CHECK(back.maybe == value.maybe);
    CHECK(back.fixed == value.fixed);
    // The same bytes again (nothing depends on the order a container keeps that the other end might not).
    CHECK(Encoded(back) == bytes);
}

TEST_CASE("fieldcodec: a subnormal float and an infinite double come back as they were") {
    struct Floats {
        float small = 0.0F;
        double large = 0.0;
    };
    const Floats value{std::numeric_limits<float>::denorm_min(), -std::numeric_limits<double>::infinity()};
    Floats back;
    REQUIRE(DecodedWhole(Encoded(value), back));
    CHECK(std::bit_cast<std::uint32_t>(back.small) == std::bit_cast<std::uint32_t>(value.small));
    CHECK(std::bit_cast<std::uint64_t>(back.large) == std::bit_cast<std::uint64_t>(value.large));
}

TEST_CASE("fieldcodec: the wire is each field as NetWriter writes it, in order, with no names") {
    // Hit: u64 tick, u64 attacker, u8 part (little-endian); the hand-written HitLog codec wrote the same bytes.
    const auto bytes = Encoded(Log{{Hit{1, 2, Part::Body}}});
    CHECK(bytes == Bytes({1, 0, 0, 0, /**/ 1, 0, 0, 0, 0, 0, 0, 0, /**/ 2, 0, 0, 0, 0, 0, 0, 0, /**/ 1}));
    CHECK(Encoded(N::Fixed<std::int16_t, 10>{-2}) == Bytes({0xFE, 0xFF}));
}

TEST_CASE("fieldcodec: bytes that are not a T are refused, never read past the end") {
    // A vector's count more than the bytes left can hold (each Hit at least 17 bytes).
    CHECK(Refused<Log>(Bytes({2, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 1})));
    // The largest count, of elements of 64 KiB each: refused before anything is allocated (2^48 bytes would be more
    // than any platform's address space, so allocating first throws instead of being refused).
    struct Pages {
        std::vector<std::array<std::uint64_t, 8192>> pages;
    };
    CHECK(Refused<Pages>(Bytes({0xFF, 0xFF, 0xFF, 0xFF})));
    // A string longer than what is left.
    struct Text {
        std::string text;
    };
    CHECK(Refused<Text>(Bytes({4, 0, 0, 0, 'a', 'b'})));
    // An optional's flag that is neither 0 nor 1.
    struct Maybe {
        std::optional<std::uint8_t> value;
    };
    CHECK(Refused<Maybe>(Bytes({2, 7})));
    // A bool that is neither 0 nor 1.
    struct Flag {
        bool value = false;
    };
    CHECK(Refused<Flag>(Bytes({2})));
    // Cut short anywhere.
    const auto whole = Encoded(Log{{Hit{1, 2, Part::Body}, Hit{3, 4, Part::Head}}});
    for (std::size_t size = 0; size < whole.size(); ++size) {
        CHECK_MESSAGE(Refused<Log>(std::vector<std::byte>(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size))), "cut at " << size);
    }
}

TEST_CASE("fieldcodec: the signature follows the shape of the encoding, not the fields' names") {
    CHECK(N::FieldSignature<Hit>() == "{u64,u64,u8}");
    CHECK(N::FieldSignature<Log>() == "{vec<{u64,u64,u8}>}");
    CHECK(N::FieldSignature<Inner>() == "{opt<str>,arr<i64;3>}");
    CHECK(N::FieldSignature<Renamed>() == N::FieldSignature<Hit>());
    CHECK(N::FieldSignature<Reordered>() != N::FieldSignature<Hit>());
    struct AsArray {
        std::array<Hit, 1> hits;
    };
    CHECK(N::FieldSignature<AsArray>() != N::FieldSignature<Log>());
    CHECK(N::FieldSignature<N::Fixed<std::int32_t, 1000>>() == "fx<i32>/1000");
    CHECK(N::FieldSignature<N::Fixed<std::int32_t, 1000>>() != N::FieldSignature<N::Fixed<std::int32_t, 100>>());
}

TEST_CASE("fieldcodec: the author's kNetVersion goes into the hash text and the version with the shape") {
    CHECK(N::NetVersionOf<Versioned>() == 3);
    CHECK(N::NetVersionOf<Unversioned>() == 1);
    CHECK(N::FieldHashText<Versioned>() == "{u32}:v=3");
    CHECK(N::FieldHashText<Unversioned>() == "{u32}:v=1");
    CHECK(N::FieldCodec<Versioned>().version != N::FieldCodec<Unversioned>().version);
    CHECK(N::FieldCodec<Hit>().version == N::FieldCodec<Renamed>().version);
    CHECK(N::FieldCodec<Hit>().version != N::FieldCodec<Reordered>().version);
}

TEST_CASE("fieldcodec: aggregates of 1, 2, 31 and 32 fields go and come back; 33 have no codec") {
    One one{7};
    One oneBack;
    REQUIRE(DecodedWhole(Encoded(one), oneBack));
    CHECK(oneBack.f0 == 7);
    Two two{1, 2};
    Two twoBack;
    REQUIRE(DecodedWhole(Encoded(two), twoBack));
    CHECK((twoBack.f0 == 1 && twoBack.f1 == 2));
    ThirtyOne many;
    many.f30 = 30;
    ThirtyOne manyBack;
    REQUIRE(DecodedWhole(Encoded(many), manyBack));
    CHECK(manyBack.f30 == 30);
    CHECK(Encoded(many).size() == 31);
    ThirtyTwo most;
    most.f0 = 1;
    most.f31 = 31;
    ThirtyTwo mostBack;
    REQUIRE(DecodedWhole(Encoded(most), mostBack));
    CHECK((mostBack.f0 == 1 && mostBack.f31 == 31));
    CHECK(Encoded(most).size() == 32);
    static_assert(!N::FieldEncodable<ThirtyThree>);
}

TEST_CASE("fieldcodec: the types with no codec are named (their concept is false)") {
    static_assert(N::FieldEncodable<Hit>);
    static_assert(N::FieldEncodable<Everything>);
    static_assert(!N::FieldEncodable<std::uint32_t*>);
    static_assert(!N::FieldEncodable<HasPointer>);
    static_assert(!N::FieldEncodable<std::unordered_map<std::uint32_t, std::uint32_t>>);
    static_assert(!N::FieldEncodable<std::map<std::uint32_t, std::uint32_t>>);
    static_assert(!N::FieldEncodable<std::pair<std::uint32_t, std::uint32_t>>);
    static_assert(!N::FieldEncodable<std::vector<bool>>);
    static_assert(!N::FieldEncodable<char>);
    static_assert(!N::FieldEncodable<wchar_t>);
    static_assert(!N::FieldEncodable<Plain>);
    static_assert(!N::FieldEncodable<HasPlainEnum>);
    static_assert(!N::FieldEncodable<Private>);
    static_assert(!N::FieldEncodable<WithConstructor>);
    static_assert(!N::FieldEncodable<Empty>);
    static_assert(!N::FieldEncodable<ConstField>);
    static_assert(!N::FieldEncodable<RefField>);
    // An element of no bytes would leave a vector's count unbounded.
    static_assert(N::FieldEncodable<std::array<std::uint32_t, 0>>);
    static_assert(!N::FieldEncodable<std::vector<std::array<std::uint32_t, 0>>>);
    CHECK(true);
}

TEST_CASE("fieldcodec: Fixed rounds half away from zero, clamps, and keeps its integer") {
    using Milli = N::Fixed<std::int32_t, 1000>;
    using Whole = N::Fixed<std::int8_t, 1>;
    CHECK(Milli::From(1.5F).raw == 1500);
    CHECK(Milli::From(-0.25F).raw == -250);
    CHECK(Whole::From(2.5F).raw == 3);
    CHECK(Whole::From(-2.5F).raw == -3);
    CHECK(Whole::From(1000.0F).raw == 127);
    CHECK(Whole::From(-1000.0F).raw == -128);
    CHECK(Whole::From(std::numeric_limits<float>::quiet_NaN()).raw == 0);
    CHECK(Milli{1500}.Value() == 1.5F);
    Milli back;
    REQUIRE(DecodedWhole(Encoded(Milli{-123'456}), back));
    CHECK(back.raw == -123'456);
}

TEST_CASE("fieldcodec: DefaultCodec gives an aggregate the generated codec and a number the one it had") {
    const auto aggregate = N::DefaultCodec<Hit>();
    REQUIRE(static_cast<bool>(aggregate.encode));
    CHECK(aggregate.version == N::FieldCodec<Hit>().version);
    std::vector<std::byte> bytes;
    N::NetWriter writer(bytes);
    aggregate.encode(writer, Hit{1, 2, Part::Body});
    CHECK(bytes == Encoded(Hit{1, 2, Part::Body}));
    const auto number = N::DefaultCodec<std::uint32_t>();
    CHECK(number.version == 1);
    std::vector<std::byte> numberBytes;
    N::NetWriter numberWriter(numberBytes);
    number.encode(numberWriter, 0x01020304U);
    CHECK(numberBytes == Bytes({4, 3, 2, 1}));
    // A plain enum keeps the number default it had (the generated codec does not take it).
    CHECK(N::DefaultCodec<Plain>().version == 1);
    CHECK(static_cast<bool>(N::DefaultCodec<Plain>().encode));
    // A type with no codec has none, as before.
    CHECK(!static_cast<bool>(N::DefaultCodec<Private>().encode));
}
