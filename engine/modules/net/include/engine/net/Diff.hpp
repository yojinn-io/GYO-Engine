#pragma once

// Changes inside one replicated component (net-sync-diff declaration 4.1-4.4; bevy_replicon's Diffable): the author
// gives the component's operations, the server records each one it applies through ApplyDiff, and a Peer that has a
// recent value is sent the operations after it instead of the whole value.
//
//   struct Trail { std::vector<int> items; struct Diff { ... }; static bool ApplyDiff(Trail&, const Diff&); };
//   NetEntry(setup).ReplicateDiff<Trail>("Trail");                         // both ends
//   RegisterDiffHistory<Trail>(setup.Registrar(), "Trail");                 // a World without the net Module
//   Net::ApplyDiff(trails.GetMut<Trail>(e), histories.GetMut<Net::DiffHistory<Trail>>(e), Trail::Diff{...});
//
// A write that does not go through ApplyDiff is allowed: the server sees it (by the cell's write number, kernel W-11:
// every write takes a new one, in the same System call too) and sends the whole value to every Peer once. Taking T for
// writing is a write: after ApplyDiff, read T through Mut::Read(), not the non-const ->.
//
// T and T::Diff go on the wire by the codec the net Module makes from their fields (FieldCodec.hpp; net-sync-diff-eb
// declaration 3.1): there is no codec of the author's here, and none can be given. A value goes and comes back bit
// for bit; a precision of its own is the type's (a Fixed field, at every end, the server's value too). T::kNetVersion
// (optional, default 1) is raised when what an operation does, or what a value stands for, changes and the fields'
// shape does not (both ends must agree on it).
//
// The client keeps T itself and applies the same operations in the same order, so its T is the server's only when:
//   - ApplyDiff makes structural edits only (add, remove, set one element, clear) and reads nothing but T and the
//     operation (no Resource, no global, no clock);
//   - ApplyDiff does no floating-point arithmetic (it may store a float the operation carries): platforms and their
//     libm need not round alike;
//   - ApplyDiff depends on no order the standard library leaves to the implementation: an unordered container it
//     walks, or a sort that is not stable (std::sort, std::nth_element) with equal keys. Use std::stable_sort, or
//     keys that differ.
// Nothing checks these; a T that breaks one leaves the client with a different value until the next whole one.

#include <concepts>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/net/FieldCodec.hpp"

namespace GYO::Engine::Net {

// A type whose values change by the author's operations: T::Diff is one operation, T::ApplyDiff applies it (false:
// it does not apply to this value, which stays as it was). T::kHistoryLength (optional, 1 to 65535, default 64) is how
// many operations the server keeps for a Peer that is behind. T and T::Diff are types the net Module makes a codec
// for (FieldEncodable); T is copied (the client keeps the values a rollback may go back to).
template <class T>
concept Diffable = std::default_initializable<T> && std::copy_constructible<T> && FieldEncodable<T> &&
                   std::default_initializable<typename T::Diff> && std::copy_constructible<typename T::Diff> &&
                   FieldEncodable<typename T::Diff> && requires(T& value, const typename T::Diff& diff) {
                       { T::ApplyDiff(value, diff) } -> std::same_as<bool>;
                   };

// The operations a history holds when T does not say (T::kHistoryLength).
inline constexpr std::uint16_t kDefaultHistoryLength = 64;

template <Diffable T>
[[nodiscard]] constexpr std::uint16_t HistoryLengthOf() {
    if constexpr (requires { T::kHistoryLength; }) {
        static_assert(T::kHistoryLength >= 1 && T::kHistoryLength <= 65535, "Diffable: kHistoryLength is 1 to 65535");
        return static_cast<std::uint16_t>(T::kHistoryLength);
    } else {
        return kDefaultHistoryLength;
    }
}

// The server's record of one entity's operations on T (declaration 4.4). Put on the entity by the server's
// replication before any Peer is sent T; it lives with the entity, not with T, so a T taken off and put back goes on
// from the same index.
template <Diffable T>
struct DiffHistory final {
    static constexpr bool kInSummary = false;

    // The index of the newest operation (a whole value sent is sent with it).
    std::uint32_t index = 0;
    // The index when the operations were last cleared: a cursor before it needs the whole value.
    std::uint32_t base = 0;
    // T's write number (kernel W-11) after the last write through ApplyDiff, or as the server's check last saw it.
    std::optional<std::uint64_t> lastWrite;
    // The operations up to index, the oldest first; at most HistoryLengthOf<T>().
    std::vector<typename T::Diff> ring;
    // Where the oldest operation is in ring once it is full.
    std::uint32_t start = 0;
    // The writes the server found that did not go through ApplyDiff.
    std::uint64_t directWrites = 0;

    [[nodiscard]] std::uint32_t Held() const noexcept { return static_cast<std::uint32_t>(ring.size()); }
    // The n-th operation from the oldest held.
    [[nodiscard]] const typename T::Diff& At(const std::uint32_t n) const { return ring[(start + n) % ring.size()]; }
    void Push(typename T::Diff diff) {
        if (ring.size() < HistoryLengthOf<T>()) {
            ring.push_back(std::move(diff));
            return;
        }
        ring[start] = std::move(diff);
        start = (start + 1) % static_cast<std::uint32_t>(ring.size());
    }
    // A write that did not go through ApplyDiff: no Peer can be sent operations from before it. by: how far the index
    // moves (2 when found while recording, so the write and the recorded one each have their own; 1 at the check).
    void Reset(const std::uint32_t by) {
        ring.clear();
        start = 0;
        index += by;
        base = index;
        ++directWrites;
    }
};

// Applies diff to value through T::ApplyDiff and records it in history (declaration 4.4). history is empty in a World
// without the net Module, at a client, and before the server put it on the entity: the operation is only applied.
// Returns T::ApplyDiff's result.
template <Diffable T>
bool ApplyDiff(Kernel::Mut<T> value, Kernel::Mut<DiffHistory<T>> history, const typename T::Diff& diff) {
    if (!history) return T::ApplyDiff(value.Get(), diff);
    GYO_ASSERT(history.Entity() == value.Entity() && "Net::ApplyDiff: the value and the history are of one entity");
    const std::uint64_t before = value.LastWrite();
    const bool applied = T::ApplyDiff(value.Get(), diff);
    const std::uint64_t after = value.LastWrite();
    DiffHistory<T>& kept = history.Get();
    // A write since the last one recorded (compared before the result: a refused operation still has to see it).
    if (kept.lastWrite != before) {
        kept.Reset(2);
    } else if (applied) {
        ++kept.index;
        kept.Push(diff);
    }
    kept.lastWrite = after;
    return applied;
}

// Registers DiffHistory<T> in a World without the net Module, so the author's System that declares it is accepted
// there (R-E4). NetEntry::ReplicateDiff<T> registers it in the Worlds with the net Module.
template <Diffable T>
void RegisterDiffHistory(Kernel::Registrar& registrar, const std::string& name) {
    registrar.Component<DiffHistory<T>>({.name = "DiffHistory:" + name});
}

} // namespace GYO::Engine::Net
