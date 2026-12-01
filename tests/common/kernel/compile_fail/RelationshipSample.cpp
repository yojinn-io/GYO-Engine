// Compile-failure samples of the relationships (kernel DI-KS 29; declarations v8-arch-gyo2-kernel-relationship
// 5.2 and 12.2, v8-arch-gyo2-kernel-relationship-general 6.1, 6.2 and 9.1). Compiled at configure time once per
// variant by tests/common/kernel/CMakeLists.txt, with the judgement of
// tests/common/support/ExpectStaticAssert.cmake (a static assertion failing with the variant's own marker on the
// same line):
//   GYO_KERNEL_SAMPLE_ACCEPTED   every entry that may touch a relationship's source or target (the kernel's
//                                ChildOf / Children and an author's ItemIn / HeldItems), used as allowed; must
//                                compile (the control).
// One variant per refused entry and relationship; a source is not written in place, a target is kept by the
// kernel (only a RestoreSet puts one back):
//   REL_WRITE_TERM_CHILDOF, REL_WRITE_TERM_CHILDREN        Query<Write<...>>
//   REL_WORLD_GET_MUT_CHILDOF, REL_WORLD_GET_MUT_CHILDREN  World::GetMut
//   REL_EXCLUSIVE_MODIFY_CHILDOF, REL_EXCLUSIVE_MODIFY_CHILDREN  ExclusiveWorld::Modify
//   REL_COMMANDS_INSERT, REL_COMMANDS_REMOVE               Commands with Children
//   REL_COMMANDS_FOR_INSERT, REL_COMMANDS_FOR_REMOVE       CommandsFor with Children
//   REL_SPAWN, REL_SPAWN_WITH_ID                           a bundle with Children
//   REL_EXCLUSIVE_INSERT, REL_EXCLUSIVE_REMOVE, REL_EXCLUSIVE_SPAWN, REL_EXCLUSIVE_SPAWN_WITH_ID
//   REL_WORLD_INSERT, REL_WORLD_REMOVE                     the Host's direct puts of Children
//   REL_INITIAL_VALUE                                      Children as an initial value target
//   REL_DIAGNOSTICS                                        a System writing RejectedRelationship
//   each of the above with _ITEM_IN / _HELD_ITEMS for the author's relationship (the source for the in-place
//   writes, the target for the rest), and:
//   REL_COMPONENT_ITEM_IN, REL_COMPONENT_HELD_ITEMS        Registrar::Component of a relationship's component
//   REL_INITIAL_VALUE_CHILDOF, REL_INITIAL_VALUE_ITEM_IN   a relationship's source as an initial value target
//                                                          (the user's Q4 (A); REL_INITIAL_VALUE_CHILDOF replaces
//                                                          the run-time case [kr-kernel-owned])
//   REL_NOT_SOURCE_RELATIONSHIP, REL_NOT_SOURCE_TARGET     a type that is not a RelationshipSource (its TargetOf
//                                                          returns a reference) given to Registrar::Relationship
//                                                          or RelationshipTarget
#include "engine/kernel/Kernel.hpp"

namespace {

using namespace GYO::Kernel;

struct SampleItem {
    int v;
};
inline Children SampleChildren(const SampleItem&) { return Children{}; }

// An author's relationship (a scene's name, in a test only): an item in a holder's slot.
struct ItemIn {
    EntityId holder = 0;
    int slot = 0;
    static constexpr RelationshipKind kRelationship{.source = "ItemIn", .target = "HeldItems"};
    static EntityId TargetOf(const ItemIn& value) noexcept { return value.holder; }
    friend bool operator==(const ItemIn&, const ItemIn&) = default;
};
using HeldItems = RelationshipTarget<ItemIn>;
inline HeldItems SampleHeldItems(const SampleItem&) { return HeldItems{}; }
inline ChildOf SampleChildOf(const SampleItem&) { return ChildOf{}; }
inline ItemIn SampleItemIn(const SampleItem&) { return ItemIn{}; }
inline SampleItem SampleFromItemIn(const ItemIn&) { return SampleItem{0}; }

#if defined(GYO_KERNEL_SAMPLE_ACCEPTED)
SystemResult Reads(Query<Read<ChildOf>, With<Children>> of, Query<Read<Children>, Changed<Children>> children) {
    (void)of.Count();
    (void)children.Count();
    return {};
}
SystemResult Writes(Commands commands, CommandsFor<Inserts<ChildOf>, Removes<ChildOf>> typed,
                    SpawnWithId<Bundle<ChildOf>> spawn) {
    commands.Insert(1, ChildOf{2});
    commands.Remove<ChildOf>(1);
    typed.Insert(1, ChildOf{2});
    typed.Remove<ChildOf>(1);
    spawn.New(3, ChildOf{2});
    return {};
}
SystemResult Exclusive(ExclusiveWorld<> world) {
    (void)world.Insert(1, ChildOf{2});
    (void)world.Remove<ChildOf>(1);
    world.ReadColumn<Children>([](EntityId, ChangeStamp, ChangeStamp, const Children&) {});
    RestoreSet set;
    set.Column<ChildOf>({});
    set.Column<Children>({});
    return world.Restore(std::move(set));
}
[[maybe_unused]] void Host(World& world) {
    world.Insert(1, ChildOf{2});
    (void)world.Remove<ChildOf>(1);
    (void)world.Get<Children>(2);
}
SystemResult ItemReads(Query<Read<ItemIn>, With<HeldItems>> of, Query<Read<HeldItems>, Changed<HeldItems>> held) {
    (void)of.Count();
    (void)held.Count();
    return {};
}
SystemResult ItemWrites(Commands commands, CommandsFor<Inserts<ItemIn>, Removes<ItemIn>> typed,
                        SpawnWithId<Bundle<ItemIn>> spawn) {
    commands.Insert(1, ItemIn{2, 3});
    commands.Remove<ItemIn>(1);
    typed.Insert(1, ItemIn{2, 3});
    typed.Remove<ItemIn>(1);
    spawn.New(3, ItemIn{2, 3});
    return {};
}
SystemResult ItemExclusive(ExclusiveWorld<> world) {
    (void)world.Insert(1, ItemIn{2, 3});
    (void)world.Remove<ItemIn>(1);
    world.ReadColumn<HeldItems>([](EntityId, ChangeStamp, ChangeStamp, const HeldItems&) {});
    RestoreSet set;
    set.Column<ItemIn>({});
    set.Column<HeldItems>({});
    return world.Restore(std::move(set));
}
[[maybe_unused]] void ItemHost(World& world) {
    world.Insert(1, ItemIn{2, 3});
    (void)world.Remove<ItemIn>(1);
    (void)world.Get<HeldItems>(2);
}
[[maybe_unused]] void Register(Registrar& registrar) {
    registrar.Relationship<ItemIn>();
    registrar.InitialValue<SampleItem, &SampleFromItemIn>();
}
#elif defined(REL_WRITE_TERM_CHILDOF)
SystemResult Bad(Query<Write<ChildOf>> q) { (void)q.Count(); return {}; }
#elif defined(REL_WRITE_TERM_CHILDREN)
SystemResult Bad(Query<Write<Children>> q) { (void)q.Count(); return {}; }
#elif defined(REL_WORLD_GET_MUT_CHILDOF)
[[maybe_unused]] void Bad(World& world) { (void)world.GetMut<ChildOf>(1); }
#elif defined(REL_WORLD_GET_MUT_CHILDREN)
[[maybe_unused]] void Bad(World& world) { (void)world.GetMut<Children>(1); }
#elif defined(REL_EXCLUSIVE_MODIFY_CHILDOF)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.Modify<ChildOf>(1, [](ChildOf&) {}); return {}; }
#elif defined(REL_EXCLUSIVE_MODIFY_CHILDREN)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.Modify<Children>(1, [](Children&) {}); return {}; }
#elif defined(REL_COMMANDS_INSERT)
SystemResult Bad(Commands commands) { commands.Insert(1, Children{}); return {}; }
#elif defined(REL_COMMANDS_REMOVE)
SystemResult Bad(Commands commands) { commands.Remove<Children>(1); return {}; }
#elif defined(REL_COMMANDS_FOR_INSERT)
SystemResult Bad(CommandsFor<Inserts<Children>, Removes<>> typed) { (void)sizeof(typed); return {}; }
#elif defined(REL_COMMANDS_FOR_REMOVE)
SystemResult Bad(CommandsFor<Inserts<>, Removes<Children>> typed) { (void)sizeof(typed); return {}; }
#elif defined(REL_SPAWN)
SystemResult Bad(Spawn<Bundle<Children>> spawn) { (void)sizeof(spawn); return {}; }
#elif defined(REL_SPAWN_WITH_ID)
SystemResult Bad(SpawnWithId<Bundle<Children>> spawn) { (void)sizeof(spawn); return {}; }
#elif defined(REL_EXCLUSIVE_INSERT)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.Insert(1, Children{}); return {}; }
#elif defined(REL_EXCLUSIVE_REMOVE)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.Remove<Children>(1); return {}; }
#elif defined(REL_EXCLUSIVE_SPAWN)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.Spawn(Children{}); return {}; }
#elif defined(REL_EXCLUSIVE_SPAWN_WITH_ID)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.SpawnWithId(1, Children{}); return {}; }
#elif defined(REL_WORLD_INSERT)
[[maybe_unused]] void Bad(World& world) { world.Insert(1, Children{}); }
#elif defined(REL_WORLD_REMOVE)
[[maybe_unused]] void Bad(World& world) { (void)world.Remove<Children>(1); }
#elif defined(REL_INITIAL_VALUE)
[[maybe_unused]] void Bad(Registrar& registrar) { registrar.InitialValue<Children, &SampleChildren>(); }
#elif defined(REL_DIAGNOSTICS)
SystemResult Bad(DiagnosticsWriter<RejectedRelationship> writer) { (void)sizeof(writer); return {}; }
#elif defined(REL_WRITE_TERM_ITEM_IN)
SystemResult Bad(Query<Write<ItemIn>> q) { (void)q.Count(); return {}; }
#elif defined(REL_WRITE_TERM_HELD_ITEMS)
SystemResult Bad(Query<Write<HeldItems>> q) { (void)q.Count(); return {}; }
#elif defined(REL_WORLD_GET_MUT_ITEM_IN)
[[maybe_unused]] void Bad(World& world) { (void)world.GetMut<ItemIn>(1); }
#elif defined(REL_WORLD_GET_MUT_HELD_ITEMS)
[[maybe_unused]] void Bad(World& world) { (void)world.GetMut<HeldItems>(1); }
#elif defined(REL_EXCLUSIVE_MODIFY_ITEM_IN)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.Modify<ItemIn>(1, [](ItemIn&) {}); return {}; }
#elif defined(REL_EXCLUSIVE_MODIFY_HELD_ITEMS)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.Modify<HeldItems>(1, [](HeldItems&) {}); return {}; }
#elif defined(REL_COMMANDS_INSERT_HELD_ITEMS)
SystemResult Bad(Commands commands) { commands.Insert(1, HeldItems{}); return {}; }
#elif defined(REL_COMMANDS_REMOVE_HELD_ITEMS)
SystemResult Bad(Commands commands) { commands.Remove<HeldItems>(1); return {}; }
#elif defined(REL_COMMANDS_FOR_INSERT_HELD_ITEMS)
SystemResult Bad(CommandsFor<Inserts<HeldItems>, Removes<>> typed) { (void)sizeof(typed); return {}; }
#elif defined(REL_COMMANDS_FOR_REMOVE_HELD_ITEMS)
SystemResult Bad(CommandsFor<Inserts<>, Removes<HeldItems>> typed) { (void)sizeof(typed); return {}; }
#elif defined(REL_SPAWN_HELD_ITEMS)
SystemResult Bad(Spawn<Bundle<HeldItems>> spawn) { (void)sizeof(spawn); return {}; }
#elif defined(REL_SPAWN_WITH_ID_HELD_ITEMS)
SystemResult Bad(SpawnWithId<Bundle<HeldItems>> spawn) { (void)sizeof(spawn); return {}; }
#elif defined(REL_EXCLUSIVE_INSERT_HELD_ITEMS)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.Insert(1, HeldItems{}); return {}; }
#elif defined(REL_EXCLUSIVE_REMOVE_HELD_ITEMS)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.Remove<HeldItems>(1); return {}; }
#elif defined(REL_EXCLUSIVE_SPAWN_HELD_ITEMS)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.Spawn(HeldItems{}); return {}; }
#elif defined(REL_EXCLUSIVE_SPAWN_WITH_ID_HELD_ITEMS)
SystemResult Bad(ExclusiveWorld<> world) { (void)world.SpawnWithId(1, HeldItems{}); return {}; }
#elif defined(REL_WORLD_INSERT_HELD_ITEMS)
[[maybe_unused]] void Bad(World& world) { world.Insert(1, HeldItems{}); }
#elif defined(REL_WORLD_REMOVE_HELD_ITEMS)
[[maybe_unused]] void Bad(World& world) { (void)world.Remove<HeldItems>(1); }
#elif defined(REL_INITIAL_VALUE_HELD_ITEMS)
[[maybe_unused]] void Bad(Registrar& registrar) { registrar.InitialValue<HeldItems, &SampleHeldItems>(); }
#elif defined(REL_COMPONENT_ITEM_IN)
[[maybe_unused]] void Bad(Registrar& registrar) { (void)registrar.Component<ItemIn>({.name = "ItemIn"}); }
#elif defined(REL_COMPONENT_HELD_ITEMS)
[[maybe_unused]] void Bad(Registrar& registrar) { (void)registrar.Component<HeldItems>({.name = "HeldItems"}); }
#elif defined(REL_INITIAL_VALUE_CHILDOF)
[[maybe_unused]] void Bad(Registrar& registrar) { registrar.InitialValue<ChildOf, &SampleChildOf>(); }
#elif defined(REL_INITIAL_VALUE_ITEM_IN)
[[maybe_unused]] void Bad(Registrar& registrar) { registrar.InitialValue<ItemIn, &SampleItemIn>(); }
#elif defined(REL_NOT_SOURCE_RELATIONSHIP) || defined(REL_NOT_SOURCE_TARGET)
struct RefSeat {
    EntityId on = 0;
    static constexpr RelationshipKind kRelationship{.source = "RefSeat", .target = "RefRiders"};
    static const EntityId& TargetOf(const RefSeat& value) noexcept { return value.on; }
    friend bool operator==(const RefSeat&, const RefSeat&) = default;
};
#if defined(REL_NOT_SOURCE_RELATIONSHIP)
[[maybe_unused]] void Bad(Registrar& registrar) { registrar.Relationship<RefSeat>(); }
#else
[[maybe_unused]] void Bad() { (void)sizeof(RelationshipTarget<RefSeat>); }
#endif
#endif

} // namespace
