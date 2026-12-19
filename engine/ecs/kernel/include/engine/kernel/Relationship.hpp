#pragma once

// Relationships (declarations v8-arch-gyo2-kernel-relationship and v8-arch-gyo2-kernel-relationship-general,
// DI-KS 29 to 34; the shape of Bevy's bevy_ecs relationship: a source component on the source entity names one
// target entity, and the target component on the target lists the sources, kept by the kernel).
//
// The kernel keeps the mechanism only: "A names B", the list on B, and what happens to A when B is despawned.
// What a relationship means (its fields, which entities have it, where a source may go) is the author's.
// A source type R declares its relationship on the type, as Bevy's derive does, so every entry knows at
// compile time that R is a source:
//
//     struct R {
//         EntityId target = 0;   // the target field
//         ...                    // any other data
//         static constexpr RelationshipKind kRelationship{.source = "R", .target = "Rs"};
//         static EntityId TargetOf(const R& value) noexcept { return value.target; }
//     };
//     using Rs = RelationshipTarget<R>;   // the target, a name of the author's
//
// and registers both components with Registrar::Relationship<R>(). The kernel ships one pair, ChildOf (source)
// and Children (target, Despawn), registered by the kernel itself when a Registry is made, so every World has
// them (ComponentId 0 and 1, the first row of the relationship table). A source cannot be written in place, only
// inserted (a new target, or new data for the same target) or removed; a target is read only, and only
// ExclusiveWorld::Restore puts one back (RestoreSet::Column). Both are refused at compile time everywhere else
// (the RelationshipTraits checks below are used by every entry that writes a component).
//
// Pointing at itself, custom collections and reordering are a shape only: kernel RC 27.

#include "engine/base/Assert.hpp"
#include "engine/entity_store/EntityId.hpp"
#include "engine/kernel/Hash.hpp"

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>

namespace GYO::Kernel {

// What happens to a source when its target is despawned (DI-KS 32, 34). When one entity is the target of
// several relationships, every Despawn is expanded first, then every Detach is applied (Bevy's on_despawn
// before on_discard), each in the order of the relationship table.
enum class OnTargetDespawn : std::uint8_t {
    // The default: the source stays; its relationship is removed in the same step, after its OnRemove.
    Detach,
    // The source is despawned with its target, depth first (a linked despawn).
    Despawn,
};

// How many sources one target has (DI-KS 34; the user's Q1 (A)).
enum class SourcesPerTarget : std::uint8_t {
    Many,
    // A new source replaces the one the target lists (Bevy's one-to-one).
    One,
};

// A relationship's declaration on its source type (R::kRelationship): the names of its two components (the
// source's is the RejectedRelationship::relationship of its failures), what a despawn of the target does, and
// how many sources a target has.
struct RelationshipKind {
    const char* source = "";
    const char* target = "";
    OnTargetDespawn onTargetDespawn = OnTargetDespawn::Detach;
    SourcesPerTarget sources = SourcesPerTarget::Many;
};

// A type that declares a relationship: R::kRelationship and R::TargetOf, the target field.
template <class R>
concept RelationshipSource = requires(const R& value) {
    { R::kRelationship } -> std::convertible_to<RelationshipKind>;
    { R::TargetOf(value) } -> std::same_as<Engine::EntityStore::EntityId>;
};

namespace Detail {

struct RelationshipStore;

// The list of every relationship's target (RelationshipTarget<R>): the sources, in the order they were
// attached (DI-KS 30, the user's Q1 (A')): a source attached later comes after; sources attached in one
// application come in the order of the records that attached them, (planPos, recSeq).
//
// Its size is the same on every 64-bit platform and build type (a component's size is part of the
// registry every reader sees): a pointer and two 32-bit counts, not a std::vector.
class SourceList {
public:
    using EntityId = Engine::EntityStore::EntityId;

    SourceList() noexcept = default;
    SourceList(const SourceList& other) : SourceList() { CopyFrom(other); }
    SourceList& operator=(const SourceList& other) {
        if (this != &other) {
            SourceList copy(other);
            *this = std::move(copy);
        }
        return *this;
    }
    SourceList(SourceList&& other) noexcept
        : data_(std::move(other.data_)), size_(other.size_), capacity_(other.capacity_) {
        other.size_ = 0;
        other.capacity_ = 0;
    }
    SourceList& operator=(SourceList&& other) noexcept {
        if (this == &other) return *this;
        data_ = std::move(other.data_);
        size_ = other.size_;
        capacity_ = other.capacity_;
        other.size_ = 0;
        other.capacity_ = 0;
        return *this;
    }
    ~SourceList() = default;

    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
    [[nodiscard]] const EntityId* begin() const noexcept { return data_.get(); }
    [[nodiscard]] const EntityId* end() const noexcept { return data_.get() + size_; }
    [[nodiscard]] EntityId operator[](std::size_t index) const noexcept { return data_[index]; }
    [[nodiscard]] bool Contains(EntityId source) const noexcept { return std::find(begin(), end(), source) != end(); }

    friend bool operator==(const SourceList& a, const SourceList& b) noexcept {
        return a.size_ == b.size_ && std::equal(a.begin(), a.end(), b.begin());
    }

private:
    friend struct RelationshipStore;

    void CopyFrom(const SourceList& other) {
        Reserve(other.size_);
        std::copy(other.begin(), other.end(), data_.get());
        size_ = other.size_;
    }
    void Reserve(std::uint32_t capacity) {
        if (capacity <= capacity_) return;
        auto grown = std::make_unique<EntityId[]>(capacity);
        std::copy(begin(), end(), grown.get());
        data_ = std::move(grown);
        capacity_ = capacity;
    }
    void Append(EntityId source) {
        if (size_ == capacity_) {
            GYO_ASSERT(capacity_ < 0x80000000U);  // 2^31 sources: the count would overflow
            Reserve(capacity_ == 0 ? 4U : capacity_ * 2U);
        }
        data_[size_++] = source;
    }
    // Keeps the order of the others; false when source is not in it.
    bool Erase(EntityId source) noexcept {
        EntityId* at = std::find(data_.get(), data_.get() + size_, source);
        if (at == data_.get() + size_) return false;
        std::copy(at + 1, data_.get() + size_, at);
        --size_;
        return true;
    }

    std::unique_ptr<EntityId[]> data_;
    std::uint32_t size_ = 0;
    std::uint32_t capacity_ = 0;
};

} // namespace Detail

// The target of relationship R, on the target entity: the sources whose R names it, in attach order. Present
// exactly when at least one alive entity has an R naming this entity (for SourcesPerTarget::One, at most one
// listed). Read only: kept by the kernel. Named by the author with an alias (Bevy's RelationshipTarget trait).
template <class R>
class RelationshipTarget : public Detail::SourceList {
    static_assert(RelationshipSource<R>,
                  "GYO_KERNEL_REJECT_RELATIONSHIP_DECLARATION: R declares its relationship: static constexpr "
                  "RelationshipKind kRelationship and static EntityId TargetOf(const R&) (DI-KS 29)");

public:
    using Source = R;
    // In the World summary exactly when its source is (Hash.hpp): a relationship is not half in it.
    static constexpr bool kInSummary = !ExcludedFromSummary<R>;
};

// The count, then each source in order (the order is part of the World summary). None when the source is left out
// of the summary: a type left out has no hash function.
template <class R>
    requires(!ExcludedFromSummary<R>)
void HashValue(Hasher& h, const RelationshipTarget<R>& value) {
    h.U64(value.size());
    for (const auto child : value) HashValue(h, child);
}

// The parent of the entity that holds it. Insert another ChildOf to give the entity a new parent (it is
// appended to the new parent's Children); remove it to detach. A parent that is not alive, or the entity
// itself, makes the relationship fail at the sync point (RejectedRelationship, DI-KS 31). The kernel's own
// relationship: its children are despawned with it.
struct ChildOf {
    Engine::EntityStore::EntityId parent = 0;

    static constexpr RelationshipKind kRelationship{
        .source = "ChildOf", .target = "Children", .onTargetDespawn = OnTargetDespawn::Despawn};
    static Engine::EntityStore::EntityId TargetOf(const ChildOf& value) noexcept { return value.parent; }

    friend bool operator==(const ChildOf&, const ChildOf&) = default;
};

inline void HashValue(Hasher& h, const ChildOf& value) { HashValue(h, value.parent); }

// The children of the entity that holds it (ChildOf's target).
using Children = RelationshipTarget<ChildOf>;

template <class T>
struct IsRelationshipTarget : std::false_type {};
template <class R>
struct IsRelationshipTarget<RelationshipTarget<R>> : std::true_type {};

// What the entries that write a component check at compile time (DI-KS 29), from the declarations above.
template <class T>
struct RelationshipTraits {
    // Every relationship's source and target: not written in place (Write<T>, World::GetMut, ExclusiveWorld::Modify).
    static constexpr bool noInPlaceWrite = RelationshipSource<T> || IsRelationshipTarget<T>::value;
    // Every relationship's target: not inserted, spawned or removed, and not an initial value target.
    static constexpr bool keptByKernel = IsRelationshipTarget<T>::value;
};

template <class T>
inline constexpr bool kNoInPlaceWrite = RelationshipTraits<std::remove_cv_t<T>>::noInPlaceWrite;
template <class T>
inline constexpr bool kKeptByKernel = RelationshipTraits<std::remove_cv_t<T>>::keptByKernel;
template <class T>
inline constexpr bool kRelationshipSource = RelationshipSource<std::remove_cv_t<T>>;
template <class T>
inline constexpr bool kRelationshipTarget = IsRelationshipTarget<std::remove_cv_t<T>>::value;

// Why a relationship failed at an application (DI-KS 31).
enum class RelationshipRejectReason : std::uint8_t {
    TargetNotAlive,
    SelfReference,
    // A SourcesPerTarget::One relationship replaced by a later one, with no hook to tell of it: a source this
    // application added (never notified), or one the Host's path replaced (Q1 (A)).
    Displaced,
};

// Which application the relationship failed in.
enum class RelationshipPath : std::uint8_t {
    SyncPoint,
    ImmediateChange,
    Restore,
    Host,
};

// DI-KS 31: one relationship that did not hold, a diagnostics record of the
// kernel's own like RejectedSpawn: read with World::Diagnostics<RejectedRelationship>()
// and taken with TakeDiagnostics between two Runs. A product System may not write this type.
struct RejectedRelationship {
    Engine::EntityStore::EntityId entity = 0;
    Engine::EntityStore::EntityId target = 0;
    RelationshipRejectReason reason = RelationshipRejectReason::TargetNotAlive;
    // The name of the relationship's source component ("ChildOf").
    std::string relationship;
    // The System or hook that recorded it; "Host" for the Host's World::Insert.
    std::string emitter;
    bool emitterIsHook = false;
    // The schedule and step of the record (empty and 0 for the Host).
    std::string schedule;
    std::uint32_t step = 0;
    // The sync point that applied it (as RejectedSpawn::appliedAt; 0 for the Host).
    std::uint32_t appliedAt = 0;
    std::uint64_t syncEpoch = 0;
    RelationshipPath path = RelationshipPath::SyncPoint;
};

} // namespace GYO::Kernel
