// Compile-failure samples of the net Module's replication of relationships (net-relationship declaration 6.2 and
// 8.1). Compiled at configure time once per variant by tests/common/net/CMakeLists.txt, with the judgement of
// tests/common/support/ExpectStaticAssert.cmake (a static assertion failing with the variant's own marker on the
// same line):
//   GYO_NET_SAMPLE_ACCEPTED   a relationship's source replicated, the kernel's ChildOf and an author's ItemIn (the
//                             control; must compile).
//   REPLICATE_CHILDREN        NetEntry::Replicate of the kernel's Children (a target side)
//   REPLICATE_HELD_ITEMS      NetEntry::Replicate of an author's RelationshipTarget<ItemIn>
#include "engine/net/Replication.hpp"

namespace {

namespace K = GYO::Kernel;
namespace N = GYO::Engine::Net;

struct ItemIn {
    K::EntityId holder = 0;
    static constexpr K::RelationshipKind kRelationship{.source = "ItemIn", .target = "HeldItems"};
    static K::EntityId TargetOf(const ItemIn& v) noexcept { return v.holder; }
};
using HeldItems = K::RelationshipTarget<ItemIn>;

template <class T>
N::Codec<T> Empty() {
    return {[](N::NetWriter&, const T&) {}, [](N::NetReader&, T&) { return true; }, 1};
}

[[maybe_unused]] void Sample(GYO::Engine::Orchestration::WorldSetup& setup) {
    N::NetEntry net(setup);
#if defined(GYO_NET_SAMPLE_ACCEPTED)
    net.Replicate<K::ChildOf>("ChildOf", Empty<K::ChildOf>());
    net.Replicate<ItemIn>("ItemIn", Empty<ItemIn>(), {.visibility = N::RelationshipVisibility::FollowTarget});
#elif defined(REPLICATE_CHILDREN)
    net.Replicate<K::Children>("Children", Empty<K::Children>());
#elif defined(REPLICATE_HELD_ITEMS)
    net.Replicate<HeldItems>("HeldItems", Empty<HeldItems>());
#endif
}

} // namespace
