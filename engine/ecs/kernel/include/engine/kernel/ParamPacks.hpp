#pragma once

#include "engine/kernel/Access.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/TypeList.hpp"

#include <concepts>
#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

// System parameters that hold other parameters (target/kernel DI-KS 1; v8-arch-gyo2-kernel-systemparam, after
// Bevy's tuple parameters, derive(SystemParam) and ParamSet):
//
//   ParamTuple<P...>   members fetched together; Get<I>() and structured bindings. Its access is the members'.
//   a named struct     an aggregate whose fields are parameters, listed in order by
//                      `using ParamFields = TypeList<...>;`. Its access is the fields'; it may have member
//                      functions. A field is taken by value (spec S-2): a reference field is not a parameter.
//   ParamSet<P...>     members that may overlap each other (two queries writing one component): S-3 is applied
//                      to each member alone. Its access is the members' union with a component or resource
//                      write covering a read of the same key, so a scheduler sees the widest use. A message
//                      read is not covered: one member reading message M while another writes M is a
//                      self-conflict (a write invalidates what MessageReader::Read handed out).
//
// Each is a parameter of its own (it has ParamTraits), so packs nest. A pack's ParamTraits lists its Members;
// that is the one place a pack is told from a handle. Every check made on a parameter (S-10, a hook's
// MessageReader, an observer's ExclusiveWorld and On<E>) is made on the leaves: the parameters left when every
// pack is opened. Like every handle, a pack is neither copied nor moved: Fetch returns a prvalue
// that initializes the System's parameter directly, and each member is initialized the same way.

namespace GYO::Kernel {

namespace Detail {

// One member of a ParamTuple or ParamSet, told apart by its index so two members of one type are two bases.
template <std::size_t I, class P>
struct PackSlot {
    P value;
};

// The member at index I: P is deduced from the one base PackSlot<I, P>.
template <std::size_t I, class P>
P& SlotValue(PackSlot<I, P>& slot) noexcept {
    return slot.value;
}
template <std::size_t I, class P>
const P& SlotValue(const PackSlot<I, P>& slot) noexcept {
    return slot.value;
}

// Neither copied nor moved, like a handle, so a pack with no member (ParamTuple<>) does not move either. The
// last base, so the members' braces come first and this one is initialized from none.
struct Pinned {
    Pinned() = default;
    Pinned(const Pinned&) = delete;
    Pinned(Pinned&&) = delete;
    Pinned& operator=(const Pinned&) = delete;
    Pinned& operator=(Pinned&&) = delete;
    ~Pinned() = default;
};

template <class Indices, class... P>
struct PackSlots;
template <std::size_t... I, class... P>
struct PackSlots<std::index_sequence<I...>, P...> : PackSlot<I, P>..., Pinned {
    template <std::size_t K>
    [[nodiscard]] auto& Get() noexcept {
        return SlotValue<K>(*this);
    }
    template <std::size_t K>
    [[nodiscard]] const auto& Get() const noexcept {
        return SlotValue<K>(*this);
    }
};

} // namespace Detail

template <class... P>
struct ParamTuple : Detail::PackSlots<std::index_sequence_for<P...>, P...> {};

// The tuple protocol of structured bindings (auto& [a, b] = pack;), found by argument-dependent lookup.
template <std::size_t I, class... P>
[[nodiscard]] auto& get(ParamTuple<P...>& pack) noexcept {
    return pack.template Get<I>();
}
template <std::size_t I, class... P>
[[nodiscard]] const auto& get(const ParamTuple<P...>& pack) noexcept {
    return pack.template Get<I>();
}

template <class... P>
struct ParamSet : Detail::PackSlots<std::index_sequence_for<P...>, P...> {
    static_assert(sizeof...(P) > 0, "a ParamSet holds at least one parameter");
};

namespace Detail {

template <class T>
concept NamedParamPack = requires { typename T::ParamFields; };

// A pack: its ParamTraits lists the Members (a valid ParamTuple, named struct or ParamSet). A handle, and a
// pack that is no parameter, is a leaf.
template <class P>
concept ParamPack = requires {
    typename ParamTraits<P>::Members;
    { ParamTraits<P>::overlapping } -> std::convertible_to<bool>;
};

// ---- Leaves: the parameters left when every pack is opened.

template <class P>
struct LeavesT {
    using type = TypeList<P>;
};
template <class List>
struct ListLeavesT;
template <class... P>
struct ListLeavesT<TypeList<P...>> {
    using type = Concat<typename LeavesT<P>::type...>;
};
template <ParamPack P>
struct LeavesT<P> : ListLeavesT<typename ParamTraits<P>::Members> {};

template <class... P>
using LeavesOf = Concat<typename LeavesT<P>::type...>;
template <class List>
using LeavesOfList = typename ListLeavesT<List>::type;

// ---- A ParamSet's Contribution: each entry once, and a component or resource read dropped where the same key
// is written. A message read stays: a write of the same message conflicts with it (S-3).

template <class Out, class... Rest>
struct UniqueT {
    using type = Out;
};
template <class... Out, class Head, class... Rest>
struct UniqueT<TypeList<Out...>, Head, Rest...>
    : UniqueT<std::conditional_t<Contains<TypeList<Out...>, Head>, TypeList<Out...>, TypeList<Out..., Head>>,
              Rest...> {};

template <class Entries>
struct CollapseT;
template <class... E>
struct CollapseT<TypeList<E...>> {
    template <class X>
    struct Covered : std::false_type {};
    template <class T>
    struct Covered<Access::ComponentRead<T>> : std::bool_constant<Contains<TypeList<E...>, Access::ComponentWrite<T>>> {};
    template <class T>
    struct Covered<Access::ResourceRead<T>> : std::bool_constant<Contains<TypeList<E...>, Access::ResourceWrite<T>>> {};
    // Never covered: a write of M invalidates the records a read of M handed out, so S-3 sees both.
    template <class T>
    struct Covered<Access::MessageRead<T>> : std::false_type {};
    using Kept = Concat<std::conditional_t<Covered<E>::value, TypeList<>, TypeList<E>>...>;
};
template <class Entries>
struct UniqueOfT;
template <class... E>
struct UniqueOfT<TypeList<E...>> : UniqueT<TypeList<>, E...> {};

template <class Entries>
using Collapse = typename UniqueOfT<typename CollapseT<Entries>::Kept>::type;

// ---- Traits shared by the three packs.

struct InvalidPack {
    static constexpr bool valid = false;
};

// The facts of a pack whose members are all parameters; P are the members. A pack has no `sole`: S-10 is
// checked on the leaves (SystemTraits.hpp).
template <bool Overlapping, class... P>
struct PackFacts {
    static constexpr bool valid = true;
    using Members = TypeList<P...>;
    // Members may overlap each other: S-3 is applied to each member alone (SystemTraits.hpp).
    static constexpr bool overlapping = Overlapping;
    static constexpr bool readOnly = (ParamTraits<P>::readOnly && ...);
    static constexpr bool extractOnly = (ParamTraits<P>::extractOnly || ...);
};

template <class... P>
struct TupleTraits : PackFacts<false, P...> {
    using Contribution = Concat<typename ParamTraits<P>::Contribution...>;

    static ParamTuple<P...> Fetch([[maybe_unused]] SystemContext& call) {
        return ParamTuple<P...>{{{ParamTraits<P>::Fetch(call)}...}};
    }
};

template <class... P>
struct SetTraits : PackFacts<true, P...> {
    using Contribution = Collapse<Concat<typename ParamTraits<P>::Contribution...>>;

    // Every member at once: Fetch has no side effect, so fetching one before another changes nothing.
    static ParamSet<P...> Fetch(SystemContext& call) { return ParamSet<P...>{{{ParamTraits<P>::Fetch(call)}...}}; }
};

// ---- Named struct: T is initialized from its listed fields, in order, each by value.

// Declared only: a value of G in an unevaluated operand.
template <class G>
G MadeForCheck() noexcept;

// Field I's argument an xvalue, the others prvalues.
template <std::size_t K, std::size_t I, class G>
using ArgAt = std::conditional_t<K == I, G&&, G>;

template <class T, std::size_t I, class Fields, class Indices>
struct XvalueBindsT;
template <class T, std::size_t I, class... F, std::size_t... K>
struct XvalueBindsT<T, I, TypeList<F...>, std::index_sequence<K...>> {
    static constexpr bool value = requires { T{MadeForCheck<ArgAt<K, I, F>>()...}; };
};

// True when field I can be initialized from an xvalue. A handle or a ParamTuple or ParamSet taken by value
// cannot (none moves), so the field is a reference: it would bind to a parameter that dies when Fetch returns
// (spec S-2). A named struct with no listed field may move, so as a field it is taken for a reference.
template <class T, class Fields, class Indices>
struct AnyReferenceFieldT;
template <class T, class... F, std::size_t... I>
struct AnyReferenceFieldT<T, TypeList<F...>, std::index_sequence<I...>> {
    static constexpr bool value =
        (XvalueBindsT<T, I, TypeList<F...>, std::index_sequence_for<F...>>::value || ...);
};

template <class... P>
inline constexpr bool kAllParams = (ParamTraits<P>::valid && ...);

// T is a parameter when every listed field is one, T is an aggregate initialized by the list, and no field is
// a reference.
template <class T, class... F>
constexpr bool NamedFieldsMatch() {
    if constexpr (!kAllParams<F...> || !std::is_aggregate_v<T>) {
        return false;
    } else {
        return requires { T{MadeForCheck<F>()...}; } &&
               !AnyReferenceFieldT<T, TypeList<F...>, std::index_sequence_for<F...>>::value;
    }
}

// A named struct is a ParamTuple of its fields under another name, fetched as T.
template <class T, class... F>
struct NamedTraitsOf : TupleTraits<F...> {
    static T Fetch([[maybe_unused]] SystemContext& call) { return T{ParamTraits<F>::Fetch(call)...}; }
};

template <class T, class Fields>
struct NamedTraits : InvalidPack {};
template <class T, class... F>
struct NamedTraits<T, TypeList<F...>>
    : std::conditional_t<NamedFieldsMatch<T, F...>(), NamedTraitsOf<T, F...>, InvalidPack> {};

} // namespace Detail

template <class... P>
struct ParamTraits<ParamTuple<P...>>
    : std::conditional_t<Detail::kAllParams<P...>, Detail::TupleTraits<P...>, Detail::InvalidPack> {};

template <class... P>
struct ParamTraits<ParamSet<P...>>
    : std::conditional_t<Detail::kAllParams<P...>, Detail::SetTraits<P...>, Detail::InvalidPack> {};

template <class T>
    requires Detail::NamedParamPack<T>
struct ParamTraits<T> : Detail::NamedTraits<T, typename T::ParamFields> {};

} // namespace GYO::Kernel

template <class... P>
struct std::tuple_size<GYO::Kernel::ParamTuple<P...>> : std::integral_constant<std::size_t, sizeof...(P)> {};

template <std::size_t I, class... P>
struct std::tuple_element<I, GYO::Kernel::ParamTuple<P...>> {
    using type = std::remove_reference_t<decltype(std::declval<GYO::Kernel::ParamTuple<P...>&>().template Get<I>())>;
};
