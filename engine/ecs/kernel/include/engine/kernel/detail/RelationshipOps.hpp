#pragma once

// Internal to the kernel (namespace Detail): one relationship's two columns read and changed without their types
// (Relationship.hpp; DI-KS 29, 30, 34). Registrar::Relationship<R> makes the operations of R; the World's apply
// steps, which are not templates, use them through the relationship table (RegistryData::relationships).

#include "engine/kernel/Relationship.hpp"
#include "engine/kernel/detail/Storage.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace GYO::Kernel::Detail {

// The kernel's only way to change a target's list (Relationship.hpp: SourceList's mutators are private; DI-KS 29).
struct RelationshipStore {
    static void Append(SourceList& list, EntityId source) { list.Append(source); }
    static bool Erase(SourceList& list, EntityId source) noexcept { return list.Erase(source); }
};

// A target cell: its list, its changed stamp and its write number (spec W-11); all nullptr when the entity has none.
struct TargetCell {
    SourceList* list = nullptr;
    ChangeStamp* changed = nullptr;
    std::uint64_t* written = nullptr;
};

struct RelationshipOps {
    // The target the source cell of entity names; nothing when the entity has none.
    std::optional<EntityId> (*targetOf)(const ColumnBase& sources, EntityId entity) = nullptr;
    // The target the source cell at index names.
    EntityId (*targetAt)(const ColumnBase& sources, std::size_t index) = nullptr;
    // The target a recorded source value names (a TypedBox of the source type).
    EntityId (*targetIn)(const ValueBox& value) = nullptr;
    // The target cell of entity.
    TargetCell (*cellOf)(ColumnBase& targets, EntityId entity) = nullptr;
    // The list of the target cell at index.
    const SourceList& (*listAt)(const ColumnBase& targets, std::size_t index) = nullptr;
    // Puts a new target cell on entity that lists source only.
    void (*make)(ColumnBase& targets, EntityId entity, EntityId source, ChangeStamp stamp) = nullptr;
};

template <class R>
RelationshipOps RelationshipOpsOf() {
    using Target = RelationshipTarget<R>;
    RelationshipOps ops;
    ops.targetOf = [](const ColumnBase& sources, EntityId entity) -> std::optional<EntityId> {
        const Cell<R>* cell = static_cast<const Column<R>&>(sources).Find(entity);
        if (cell == nullptr) return std::nullopt;
        return R::TargetOf(cell->value);
    };
    ops.targetAt = [](const ColumnBase& sources, std::size_t index) {
        return R::TargetOf(static_cast<const Column<R>&>(sources).cells[index].value);
    };
    ops.targetIn = [](const ValueBox& value) { return R::TargetOf(static_cast<const TypedBox<R>&>(value).value); };
    ops.cellOf = [](ColumnBase& targets, EntityId entity) {
        Cell<Target>* cell = static_cast<Column<Target>&>(targets).Find(entity);
        if (cell == nullptr) return TargetCell{};
        return TargetCell{&cell->value, &cell->changed, &cell->written};
    };
    ops.listAt = [](const ColumnBase& targets, std::size_t index) -> const SourceList& {
        return static_cast<const Column<Target>&>(targets).cells[index].value;
    };
    ops.make = [](ColumnBase& targets, EntityId entity, EntityId source, ChangeStamp stamp) {
        Target list;
        RelationshipStore::Append(list, source);
        static_cast<Column<Target>&>(targets).Put(entity, std::move(list), stamp);
    };
    return ops;
}

} // namespace GYO::Kernel::Detail
