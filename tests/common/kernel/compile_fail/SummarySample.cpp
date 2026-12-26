// Compile-failure samples of the World summary's declaration (kernel DI-KS 27; v8-arch-gyo2-summary-exclude).
// Compiled at configure time once per variant by tests/common/kernel/CMakeLists.txt, with the judgement of
// tests/common/support/ExpectStaticAssert.cmake (a static assertion failing with the variant's own marker on the
// same line):
//   GYO_KERNEL_SAMPLE_ACCEPTED   a type declared out of the summary with no hash function, and one in it with a
//                                hash function, registered as a component, a resource, a message and a
//                                relationship; must compile (the control).
// One variant per registration of a type declared out of the summary that has a hash function:
//   SX_COMPONENT, SX_RESOURCE, SX_MESSAGE   Registrar::Component, Resource, Message
//   SX_RELATIONSHIP                         Registrar::Relationship of a source declared out of the summary
#include "engine/kernel/Kernel.hpp"

namespace {

using namespace GYO::Kernel;

#if defined(GYO_KERNEL_SAMPLE_ACCEPTED)
struct LeftOut {
    static constexpr bool kInSummary = false;
    int v = 0;
};
struct Kept {
    int v = 0;
    friend void HashValue(Hasher& h, const Kept& value) { HashValue(h, value.v); }
};
struct LeftOutSeat {
    static constexpr bool kInSummary = false;
    EntityId on = 0;
    static constexpr RelationshipKind kRelationship{.source = "LeftOutSeat", .target = "LeftOutRiders"};
    static EntityId TargetOf(const LeftOutSeat& value) noexcept { return value.on; }
    friend bool operator==(const LeftOutSeat&, const LeftOutSeat&) = default;
};
[[maybe_unused]] void Register(Registrar& registrar) {
    (void)registrar.Component<LeftOut>({.name = "LeftOut"});
    (void)registrar.Component<Kept>({.name = "Kept"});
    (void)registrar.Resource<LeftOut>({.name = "LeftOutResource"});
    (void)registrar.Message<LeftOut>({.name = "LeftOutMessage"});
    registrar.Relationship<LeftOutSeat>();
}
#else
struct LeftOutButHashed {
    static constexpr bool kInSummary = false;
    int v = 0;
    friend void HashValue(Hasher& h, const LeftOutButHashed& value) { HashValue(h, value.v); }
};
#if defined(SX_COMPONENT)
[[maybe_unused]] void Bad(Registrar& registrar) { (void)registrar.Component<LeftOutButHashed>({.name = "Bad"}); }
#elif defined(SX_RESOURCE)
[[maybe_unused]] void Bad(Registrar& registrar) { (void)registrar.Resource<LeftOutButHashed>({.name = "Bad"}); }
#elif defined(SX_MESSAGE)
[[maybe_unused]] void Bad(Registrar& registrar) { (void)registrar.Message<LeftOutButHashed>({.name = "Bad"}); }
#elif defined(SX_RELATIONSHIP)
struct HashedSeat {
    static constexpr bool kInSummary = false;
    EntityId on = 0;
    static constexpr RelationshipKind kRelationship{.source = "HashedSeat", .target = "HashedRiders"};
    static EntityId TargetOf(const HashedSeat& value) noexcept { return value.on; }
    friend bool operator==(const HashedSeat&, const HashedSeat&) = default;
    friend void HashValue(Hasher& h, const HashedSeat& value) { HashValue(h, value.on); }
};
[[maybe_unused]] void Bad(Registrar& registrar) { registrar.Relationship<HashedSeat>(); }
#endif
#endif

} // namespace
