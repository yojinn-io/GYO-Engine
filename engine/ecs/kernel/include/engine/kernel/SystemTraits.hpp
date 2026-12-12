#pragma once

#include "engine/base/Result.hpp"
#include "engine/kernel/Access.hpp"
#include "engine/kernel/KernelError.hpp"
#include "engine/kernel/ParamPacks.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/TypeList.hpp"

#include <cstddef>
#include <type_traits>

// Compile-time checks of a System's callable and signature (target/kernel
// DI-KS 1; spec S-1 to S-3, S-5, S-10, B.4 points 1 to 5).
//
// A System is a non-member function passed as a non-type template argument
// (AddSystem<&Fn>) or a captureless lambda passed as a type (AddSystem<F>).
// Rejected, each with its own reason so a test can tell them apart (spec J-10,
// AGENTS 14.2): a lambda with a capture, a member function, a generic lambda or
// an overloaded operator(), a return type other than Result<void, KernelError>,
// a parameter without ParamTraits, a signature that reads and writes one key
// or writes it twice, ExclusiveWorld beside other parameters, more than 16
// parameters. A run condition returns bool and has read-only parameters (S-5).
// A parameter may be a pack of parameters (ParamPacks.hpp): S-3 sees through
// it, S-10 counts its leaves, and the limit of 16 counts the outer list only.

namespace GYO::Kernel {

using SystemResult = Engine::Base::Result<void, KernelError>;

// Spec B.4 point 5, B.6 risk 3. Counts the parameters of the signature; a pack's members are not counted.
inline constexpr std::size_t kMaxParameters = 16;

enum class Rejection : unsigned char {
    None,
    NotCallable,
    MemberFunction,
    GenericOrOverloaded,
    CapturingCallable,
    ReturnType,
    Parameter,
    TooManyParameters,
    SelfConflict,
    ExclusiveWorldNotAlone,
    ConditionReturn,
    ConditionNotReadOnly,
    // Condition<&Fn>(name, value): Fn's first parameter is not const V&.
    ConditionValue,
};

namespace Detail {

template <class F>
struct Signature {
    static constexpr bool function = false;
    static constexpr bool member = false;
};
template <class R, class... A>
struct Signature<R (*)(A...)> {
    static constexpr bool function = true;
    static constexpr bool member = false;
    using Return = R;
    using Params = TypeList<A...>;
    using Pointer = R (*)(A...);
};
template <class R, class... A>
struct Signature<R (*)(A...) noexcept> : Signature<R (*)(A...)> {};
template <class R, class C, class... A>
struct Signature<R (C::*)(A...)> {
    static constexpr bool function = false;
    static constexpr bool member = true;
    using Return = R;
    using Params = TypeList<A...>;
    using Pointer = R (*)(A...);
};
template <class R, class C, class... A>
struct Signature<R (C::*)(A...) const> : Signature<R (C::*)(A...)> {};
template <class R, class C, class... A>
struct Signature<R (C::*)(A...) noexcept> : Signature<R (C::*)(A...)> {};
template <class R, class C, class... A>
struct Signature<R (C::*)(A...) const noexcept> : Signature<R (C::*)(A...)> {};

// A condition with a value (Condition<&Fn>(name, value)): Fn is bool(const V&, P...); the value is its first
// parameter and the rest are the condition's parameters, under the rules of every condition.
template <class Sig>
struct ValuedCondition {
    static constexpr bool shape = false;
};
template <class R, class V, class... P>
struct ValuedCondition<R (*)(const V&, P...)> {
    static constexpr bool shape = true;
    using Value = V;
    using Rest = R (*)(P...);
};
template <class R, class V, class... P>
struct ValuedCondition<R (*)(const V&, P...) noexcept> : ValuedCondition<R (*)(const V&, P...)> {};

template <class F>
concept SingleCallOperator = std::is_class_v<F> && requires { &F::operator(); };

// The parameter list's derived facts.
template <class ParamList>
struct ParamFacts;

template <class... P>
struct ParamFacts<TypeList<P...>> {
    static constexpr bool allValid = (ParamTraits<P>::valid && ...);
    static constexpr std::size_t count = sizeof...(P);
};

// Spec S-3: one key written twice, or both read and written, by one signature.
// Reads may repeat (two queries reading the same column are fine).
template <class Entries>
struct SelfConflictT;

template <class... E>
struct SelfConflictT<TypeList<E...>> {
    using List = TypeList<E...>;
    template <class X>
    struct One : std::false_type {};
    template <class T>
    struct One<Access::ComponentWrite<T>>
        : std::bool_constant<(CountOf<List, Access::ComponentWrite<T>>::value > 1) ||
                             Contains<List, Access::ComponentRead<T>>> {};
    template <class T>
    struct One<Access::ResourceWrite<T>>
        : std::bool_constant<(CountOf<List, Access::ResourceWrite<T>>::value > 1) ||
                             Contains<List, Access::ResourceRead<T>>> {};
    template <class T>
    struct One<Access::MessageWrite<T>>
        : std::bool_constant<(CountOf<List, Access::MessageWrite<T>>::value > 1) ||
                             Contains<List, Access::MessageRead<T>>> {};
    static constexpr bool value = (One<E>::value || ...);
};

// A self-conflict a pack's Contribution does not show. A ParamSet's Contribution
// is collapsed (a write covers a read of its key), so S-3 on the signature
// cannot see a conflict inside one member, nor one member reading message M
// while another writes it (MessageWriter::Send can reallocate the buffer the
// reader's records point into). A ParamTuple or named struct hides nothing of
// its own: its Contribution is its members' concatenated.
template <class Entries>
struct MessageReadAndWriteT;

template <class... E>
struct MessageReadAndWriteT<TypeList<E...>> {
    template <class X>
    struct ReadAlsoWritten : std::false_type {};
    template <class M>
    struct ReadAlsoWritten<Access::MessageRead<M>>
        : std::bool_constant<Contains<TypeList<E...>, Access::MessageWrite<M>>> {};
    static constexpr bool value = (ReadAlsoWritten<E>::value || ...);
};

template <class P>
struct HiddenConflictT : std::false_type {};

template <class List>
struct AnyHiddenConflictT;

template <class... P>
struct AnyHiddenConflictT<TypeList<P...>> : std::bool_constant<(HiddenConflictT<P>::value || ...)> {};

template <class... P>
struct HiddenConflictT<ParamTuple<P...>> : AnyHiddenConflictT<TypeList<P...>> {};

template <class T>
    requires NamedParamPack<T>
struct HiddenConflictT<T> : AnyHiddenConflictT<typename T::ParamFields> {};

template <class... P>
struct HiddenConflictT<ParamSet<P...>>
    : std::bool_constant<((HiddenConflictT<P>::value || SelfConflictT<typename ParamTraits<P>::Contribution>::value) ||
                          ...) ||
                         MessageReadAndWriteT<Concat<typename ParamTraits<P>::Contribution...>>::value> {};

template <class... P>
    requires((ParamTraits<P>::valid && ...))
struct ValidParamFacts {
    using Contribution = Concat<typename ParamTraits<P>::Contribution...>;
    static constexpr bool readOnly = (ParamTraits<P>::readOnly && ...);
    static constexpr bool extractOnly = (ParamTraits<P>::extractOnly || ...);
    // S-3 inside a pack (HiddenConflictT).
    static constexpr bool hiddenConflict = (HiddenConflictT<P>::value || ...);
    // S-10 on the leaves: a pack holding ExclusiveWorld and nothing else is ExclusiveWorld alone.
    using Leaves = LeavesOf<P...>;
    static constexpr std::size_t soleCount = []<class... L>(TypeList<L...>) {
        return (std::size_t{0} + ... + (ParamTraits<L>::sole ? 1U : 0U));
    }(Leaves{});
};

template <class ParamList>
constexpr Rejection CheckParams() {
    using Facts = ParamFacts<ParamList>;
    if constexpr (Facts::count > kMaxParameters) {
        return Rejection::TooManyParameters;
    } else if constexpr (!Facts::allValid) {
        return Rejection::Parameter;
    } else {
        return []<class... P>(TypeList<P...>) {
            using Valid = ValidParamFacts<P...>;
            if constexpr (SelfConflictT<typename Valid::Contribution>::value || Valid::hiddenConflict) {
                return Rejection::SelfConflict;
            } else if constexpr (Valid::soleCount > 0 && Valid::Leaves::size != 1) {
                return Rejection::ExclusiveWorldNotAlone;
            } else {
                return Rejection::None;
            }
        }(ParamList{});
    }
}

template <class Sig>
constexpr Rejection CheckSystemSignature() {
    if constexpr (!std::is_same_v<typename Sig::Return, SystemResult>) {
        return Rejection::ReturnType;
    } else {
        return CheckParams<typename Sig::Params>();
    }
}

template <class Sig>
constexpr Rejection CheckConditionSignature() {
    if constexpr (!std::is_same_v<typename Sig::Return, bool>) {
        return Rejection::ConditionReturn;
    } else {
        constexpr Rejection params = CheckParams<typename Sig::Params>();
        if constexpr (params != Rejection::None) {
            return params;
        } else {
            return []<class... P>(TypeList<P...>) {
                if constexpr (sizeof...(P) == 0 || ValidParamFacts<P...>::readOnly) {
                    return Rejection::None;
                } else {
                    return Rejection::ConditionNotReadOnly;
                }
            }(typename Sig::Params{});
        }
    }
}

template <class F>
constexpr Rejection CheckCallableShape() {
    if constexpr (!std::is_class_v<F>) {
        return Rejection::NotCallable;
    } else if constexpr (!SingleCallOperator<F>) {
        // No operator(), a template operator() (generic lambda) or several.
        return Rejection::GenericOrOverloaded;
    } else if constexpr (!Signature<decltype(&F::operator())>::member) {
        return Rejection::NotCallable;
    } else if constexpr (!std::is_empty_v<F> || !std::is_default_constructible_v<F> ||
                         !std::is_convertible_v<F, typename Signature<decltype(&F::operator())>::Pointer>) {
        // A capture, or a function object with state or a this to reach.
        return Rejection::CapturingCallable;
    } else {
        return Rejection::None;
    }
}

} // namespace Detail

// Why AddSystem<F> (a lambda type) would be rejected; Rejection::None when it is accepted.
template <class F>
constexpr Rejection SystemRejectionOf() {
    constexpr Rejection shape = Detail::CheckCallableShape<F>();
    if constexpr (shape != Rejection::None) {
        return shape;
    } else {
        return Detail::CheckSystemSignature<Detail::Signature<decltype(&F::operator())>>();
    }
}

// Why AddSystem<Fn> (a function pointer or member pointer constant) would be rejected.
template <auto Fn>
constexpr Rejection SystemRejectionOfFunction() {
    using Sig = Detail::Signature<decltype(Fn)>;
    if constexpr (Sig::member) {
        return Rejection::MemberFunction;
    } else if constexpr (!Sig::function) {
        return Rejection::NotCallable;
    } else {
        return Detail::CheckSystemSignature<Sig>();
    }
}

template <class F>
constexpr Rejection ConditionRejectionOf() {
    constexpr Rejection shape = Detail::CheckCallableShape<F>();
    if constexpr (shape != Rejection::None) {
        return shape;
    } else {
        return Detail::CheckConditionSignature<Detail::Signature<decltype(&F::operator())>>();
    }
}

template <auto Fn>
constexpr Rejection ConditionRejectionOfFunction() {
    using Sig = Detail::Signature<decltype(Fn)>;
    if constexpr (Sig::member) {
        return Rejection::MemberFunction;
    } else if constexpr (!Sig::function) {
        return Rejection::NotCallable;
    } else {
        return Detail::CheckConditionSignature<Sig>();
    }
}

// Why Condition<&Fn>(name, value) would be rejected: Fn is a non-member function whose first parameter is
// const V& (the value; V copyable and hashable) and whose others follow the rules of every condition.
template <auto Fn>
constexpr Rejection ValuedConditionRejectionOf() {
    using Sig = Detail::Signature<decltype(Fn)>;
    if constexpr (Sig::member) {
        return Rejection::MemberFunction;
    } else if constexpr (!Sig::function) {
        return Rejection::NotCallable;
    } else if constexpr (!Detail::ValuedCondition<typename Sig::Pointer>::shape) {
        return Rejection::ConditionValue;
    } else {
        using Rest = typename Detail::ValuedCondition<typename Sig::Pointer>::Rest;
        return Detail::CheckConditionSignature<Detail::Signature<Rest>>();
    }
}

namespace Detail {

// One static_assert per reason, each with its own marker: tests/common/kernel's
// try_compile samples look for the marker on a static assertion's failure line,
// so a failure for any other reason is not taken as the expected one (spec J-10,
// migration plan U5).
template <Rejection R>
constexpr void RequireAccepted() {
    static_assert(R != Rejection::NotCallable, "GYO_KERNEL_REJECT_NOT_CALLABLE: a System is a function or a lambda");
    static_assert(R != Rejection::MemberFunction,
                  "GYO_KERNEL_REJECT_MEMBER_FUNCTION: a member function reaches state through this (DI-KS 1)");
    static_assert(R != Rejection::GenericOrOverloaded,
                  "GYO_KERNEL_REJECT_GENERIC: a generic lambda or an overloaded operator() has no single "
                  "parameter list to derive access from (DI-KS 1)");
    static_assert(R != Rejection::CapturingCallable,
                  "GYO_KERNEL_REJECT_CAPTURE: a System callable has no capture and no state (DI-KS 1, spec S-1)");
    static_assert(R != Rejection::ReturnType,
                  "GYO_KERNEL_REJECT_RETURN: a System returns Result<void, KernelError> (DI-KS 2, spec S-2)");
    static_assert(R != Rejection::Parameter,
                  "GYO_KERNEL_REJECT_PARAMETER: every System parameter is a kernel handle with ParamTraits, "
                  "taken by value; not World&, T&, a pointer or int (spec S-2)");
    static_assert(R != Rejection::TooManyParameters,
                  "GYO_KERNEL_REJECT_TOO_MANY: at most 16 parameters (spec B.4); group parameters into a "
                  "ParamTuple, a named struct with ParamFields, or a ParamSet");
    static_assert(R != Rejection::SelfConflict,
                  "GYO_KERNEL_REJECT_SELF_CONFLICT: a signature may not write a key twice or both read and "
                  "write it (spec S-3)");
    static_assert(R != Rejection::ExclusiveWorldNotAlone,
                  "GYO_KERNEL_REJECT_EXCLUSIVE_WORLD: ExclusiveWorld is the only parameter (spec S-10)");
    static_assert(R != Rejection::ConditionReturn, "GYO_KERNEL_REJECT_CONDITION_RETURN: a run condition returns bool");
    static_assert(R != Rejection::ConditionNotReadOnly,
                  "GYO_KERNEL_REJECT_CONDITION_WRITE: a run condition has read-only parameters (spec S-5)");
    static_assert(R != Rejection::ConditionValue,
                  "GYO_KERNEL_REJECT_CONDITION_VALUE: a condition with a value takes it as its first parameter, "
                  "const V& (DI-KS 1)");
}

// The checks below read the leaves of the parameter list (ParamPacks.hpp), so a
// pack does not hide what it holds.
template <class List>
struct LeavesOfListT;
template <class... P>
struct LeavesOfListT<TypeList<P...>> {
    using type = LeavesOf<P...>;
};
template <class List>
using LeavesOfList = typename LeavesOfListT<List>::type;

// A hook holds no MessageReader: a hook is not a reader and has no cursor
// (event cursor declaration 3.2; the hook gets HookCtx and writes only through
// deferred records, messages and diagnostics).
template <class P>
inline constexpr bool kIsMessageReader = false;
template <class M>
inline constexpr bool kIsMessageReader<MessageReader<M>> = true;

template <auto Fn>
constexpr bool HookHoldsMessageReader() {
    using Sig = Signature<decltype(Fn)>;
    if constexpr (!Sig::function) {
        return false;
    } else {
        return []<class... L>(TypeList<L...>) {
            return (kIsMessageReader<std::remove_cvref_t<L>> || ...);
        }(LeavesOfList<typename Sig::Params>{});
    }
}

// An observer (event cursor declaration 3.3): no ExclusiveWorld (an observer
// runs inside another call or a sync point, so it could not change the World
// whole; Bevy refuses an exclusive System as an observer too), and exactly one
// On<E> of its own event.
template <class P>
inline constexpr bool kIsExclusiveWorld = false;
template <class D>
inline constexpr bool kIsExclusiveWorld<ExclusiveWorld<D>> = true;

template <class P>
inline constexpr bool kIsOn = false;
template <class E>
inline constexpr bool kIsOn<On<E>> = true;

template <auto Fn>
constexpr bool ObserverHoldsExclusiveWorld() {
    using Sig = Signature<decltype(Fn)>;
    if constexpr (!Sig::function) {
        return false;
    } else {
        return []<class... L>(TypeList<L...>) {
            return (kIsExclusiveWorld<std::remove_cvref_t<L>> || ...);
        }(LeavesOfList<typename Sig::Params>{});
    }
}

// True when Fn has exactly one On<...> parameter and it is On<E>.
template <class E, auto Fn>
constexpr bool ObserverTakesOwnEvent() {
    using Sig = Signature<decltype(Fn)>;
    if constexpr (!Sig::function) {
        return true;  // rejected as a System already
    } else {
        return []<class... L>(TypeList<L...>) {
            constexpr std::size_t any = (std::size_t{0} + ... + (kIsOn<std::remove_cvref_t<L>> ? 1U : 0U));
            constexpr std::size_t own = (std::size_t{0} + ... + (std::is_same_v<std::remove_cvref_t<L>, On<E>> ? 1U : 0U));
            return any == 1 && own == 1;
        }(LeavesOfList<typename Sig::Params>{});
    }
}

using ResolveFn = void (*)(AccessResolver&);

template <class... P>
void ResolveParams(AccessResolver& resolver) {
    std::size_t position = 0;
    ((resolver.Parameter(position++), ResolveEntries(resolver, typename ParamTraits<P>::Contribution{})), ...);
}

// The type-erased call of a System, hook or run condition (spec B.4 points 7
// and 9): one function per callable; the handles are prvalues that initialize
// the by-value parameters directly, so no tuple and no move is involved. Fetch
// has no side effect, so the unspecified argument evaluation order (MSVC and
// Clang differ) cannot change a result.
using RunFn = SystemResult (*)(SystemContext&);
// A run condition's call: the value given at its registration (Condition<&Fn>(name, value)), or null.
using ConditionFn = bool (*)(SystemContext&, const void* value);

template <class Sig>
struct InvokerOf;
template <class R, class... P>
struct InvokerOf<R (*)(P...)> {
    template <auto Fn>
    static R CallFunction([[maybe_unused]] SystemContext& call) {
        return Fn(ParamTraits<P>::Fetch(call)...);
    }
    template <class F>
    static R CallLambda([[maybe_unused]] SystemContext& call) {
        return F{}(ParamTraits<P>::Fetch(call)...);
    }
    template <auto Fn>
    static R CallCondition([[maybe_unused]] SystemContext& call, const void*) {
        return Fn(ParamTraits<P>::Fetch(call)...);
    }
    template <class F>
    static R CallLambdaCondition([[maybe_unused]] SystemContext& call, const void*) {
        return F{}(ParamTraits<P>::Fetch(call)...);
    }
    // A condition with a value: Fn's first parameter is const V&, the value given at registration.
    template <auto Fn, class V>
    static R CallValuedCondition([[maybe_unused]] SystemContext& call, const void* value) {
        return Fn(*static_cast<const V*>(value), ParamTraits<P>::Fetch(call)...);
    }
};


template <class Sig>
struct ResolverOf;
template <class R, class... P>
struct ResolverOf<R (*)(P...)> {
    static constexpr ResolveFn value = &ResolveParams<P...>;
    static constexpr bool extractOnly = (ParamTraits<P>::extractOnly || ...);
};

} // namespace Detail

} // namespace GYO::Kernel
