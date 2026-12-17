// The cell's write number (spec W-11; v8-arch-gyo2-diff-write-detection declaration sections 2.1 and 5): every
// write to a component cell takes its column's next number, so a number kept before a write is never seen again,
// whether the write has the same stamp (the same System call) or the cell was taken off and put back. Read access
// keeps the number. The relationship target's cases are in RelationshipTests.cpp [kr-write-number]. Each case's tag
// in brackets is what the declaration's section 6 mutants expect. Every rig here runs with verification on: the
// boundary comparison must not report the number a declared write changes.

#include "WorldTestSupport.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace GYO::Test::Kernel;

std::vector<std::uint64_t>& Numbers() {
    static std::vector<std::uint64_t> numbers;
    return numbers;
}

bool SameTag(const Tag& a, const Tag& b) { return a.t == b.t; }

// ---- Mut<T> (Query)

// Takes the numbers around each kind of access to entity 1's Tag, in one System call (one stamp).
SystemResult MutAccesses(Query<Write<Tag>> tags) {
    Mut<Tag> tag = tags.GetMut<Tag>(1);
    Numbers().push_back(tag.LastWrite());
    static_cast<void>(tag.Read().t);
    Numbers().push_back(tag.LastWrite());
    const Mut<Tag>& constant = tag;
    static_cast<void>(constant->t);
    Numbers().push_back(tag.LastWrite());
    static_cast<void>(tag.Get());
    Numbers().push_back(tag.LastWrite());
    (*tag).t += 1;
    Numbers().push_back(tag.LastWrite());
    tag->t += 1;
    Numbers().push_back(tag.LastWrite());
    const ChangeStamp stamp = tag.LastChanged();
    // A second Get in the same call, same stamp: still a new number.
    static_cast<void>(tag.Get());
    Numbers().push_back(tag.LastWrite());
    Log().push_back(tag.LastChanged() == stamp ? "stamp-kept" : "stamp-moved");
    return Ok();
}

// The same through ForEach (the Mut<T> a Write<T> term gives).
SystemResult ForEachAccesses(Query<Write<Tag>> tags) {
    tags.ForEach([](EntityId, Mut<Tag> tag) {
        Numbers().push_back(tag.LastWrite());
        static_cast<void>(tag.Read());
        Numbers().push_back(tag.LastWrite());
        tag->t += 1;
        Numbers().push_back(tag.LastWrite());
    });
    return Ok();
}

// Reads the number of entity 1's Tag (and of an entity with none) through the exclusive handle.
SystemResult LogNumber(ExclusiveWorld<> world) {
    const std::optional<std::uint64_t> number = world.LastWrite<Tag>(1);
    Numbers().push_back(number ? *number : 0);
    Log().push_back(world.LastWrite<Tag>(99).has_value() ? "99-has" : "99-none");
    return Ok();
}

// ---- ExclusiveWorld::Modify

SystemResult ModifyAndLog(ExclusiveWorld<> world) {
    Numbers().push_back(*world.LastWrite<Tag>(1));
    auto modified = world.Modify<Tag>(1, [](Tag& t) { t.t += 1; });
    if (!modified) return GYO::Engine::Base::Err(std::move(modified).error());
    Numbers().push_back(*world.LastWrite<Tag>(1));
    // f not called: the cell is not written (the entity has no Tag).
    auto absent = world.Modify<Tag>(99, [](Tag& t) { t.t += 1; });
    if (!absent) return GYO::Engine::Base::Err(std::move(absent).error());
    Numbers().push_back(*world.LastWrite<Tag>(1));
    return Ok();
}

// ---- Column::Put: the commands' Insert overwriting, a cell taken off and put back, a new cell

std::uint64_t& PutStep() {
    static std::uint64_t step = 0;
    return step;
}

SystemResult PutByStep(Commands commands) {
    switch (PutStep()) {
    case 1: commands.Insert(1, Tag{7}); break;           // an overwrite
    case 2:                                               // taken off and put back at one sync point
        commands.Remove<Tag>(1);
        commands.Insert(1, Tag{8});
        break;
    case 3: commands.Insert(2, Tag{9}); break;           // a new cell of another entity (alive, with a Pos)
    default: break;
    }
    return Ok();
}

SystemResult LogBothNumbers(ExclusiveWorld<> world) {
    const std::optional<std::uint64_t> one = world.LastWrite<Tag>(1);
    const std::optional<std::uint64_t> two = world.LastWrite<Tag>(2);
    Numbers().push_back(one ? *one : 0);
    Numbers().push_back(two ? *two : 0);
    return Ok();
}

// ---- ExclusiveWorld::Restore (through Column::Put)

SystemResult RestoreAndLog(ExclusiveWorld<> world) {
    Numbers().push_back(*world.LastWrite<Tag>(1));
    {
        RestoreSet set;
        set.Column<Tag>({{1, Tag{5}}}, &SameTag);  // the value it has: not written
        if (auto restored = world.Restore(std::move(set)); !restored) return GYO::Engine::Base::Err(std::move(restored).error());
    }
    Numbers().push_back(*world.LastWrite<Tag>(1));
    {
        RestoreSet set;
        set.Column<Tag>({{1, Tag{6}}}, &SameTag);  // another value: written
        if (auto restored = world.Restore(std::move(set)); !restored) return GYO::Engine::Base::Err(std::move(restored).error());
    }
    Numbers().push_back(*world.LastWrite<Tag>(1));
    return Ok();
}

void Reset() {
    Numbers().clear();
    Log().clear();
    PutStep() = 0;
}

} // namespace

TEST_CASE("W-11: each write through Mut takes a new number in the same call; Read and const -> do not [we-seq-mut]") {
    Reset();
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&MutAccesses>(B("MutAccesses", "A"));
    });
    rig->world().Insert(1, Tag{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    const std::vector<std::uint64_t>& n = Numbers();
    REQUIRE(n.size() == 7);
    CHECK(n[1] == n[0]);  // Read()
    CHECK(n[2] == n[0]);  // const ->
    CHECK(n[3] > n[2]);   // Get()
    CHECK(n[4] > n[3]);   // *
    CHECK(n[5] > n[4]);   // ->
    CHECK(n[6] > n[5]);   // Get() again, same stamp
    CHECK(Log() == std::vector<std::string>{"stamp-kept"});
}

TEST_CASE("W-11: the Mut a Write term gives in ForEach takes a new number when written [we-seq-mut]") {
    Reset();
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&ForEachAccesses>(B("ForEachAccesses", "A"));
    });
    rig->world().Insert(1, Tag{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Numbers().size() == 3);
    CHECK(Numbers()[1] == Numbers()[0]);
    CHECK(Numbers()[2] > Numbers()[1]);
}

TEST_CASE("W-11: ExclusiveWorld::Modify takes a new number; LastWrite of an absent cell is nothing [we-seq-modify]") {
    Reset();
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&ModifyAndLog>(B("ModifyAndLog", "A"));
        r.AddSystem<&LogNumber>(B("LogNumber", "B"));
    });
    rig->world().Insert(1, Tag{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    const std::vector<std::uint64_t>& n = Numbers();
    REQUIRE(n.size() == 4);
    CHECK(n[1] > n[0]);
    CHECK(n[2] == n[1]);  // the Modify of an absent cell wrote nothing
    CHECK(n[3] == n[2]);  // a later System reads the same number
    CHECK(Log() == std::vector<std::string>{"99-none"});
}

TEST_CASE("W-11: the Host's World::GetMut in Ready takes a new number [we-seq-getmut]") {
    Reset();
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&LogNumber>(B("LogNumber", "A"));
    });
    World& world = rig->world();
    world.Insert(1, Tag{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());  // no write between: the same number
    world.GetMut<Tag>(1)->t += 1;
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Numbers().size() == 3);
    CHECK(Numbers()[1] == Numbers()[0]);
    CHECK(Numbers()[2] > Numbers()[1]);
}

TEST_CASE("W-11: an overwrite, a cell taken off and put back, and a new cell each take the column's next number [we-seq-put]") {
    Reset();
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&PutByStep>(B("PutByStep", "A"));
        r.AddSystem<&LogBothNumbers>(B("LogBothNumbers", "B"));
    });
    rig->world().Insert(1, Tag{0});
    rig->world().Insert(2, Pos{0});
    for (std::uint64_t step = 0; step <= 3; ++step) {
        PutStep() = step;
        KERNEL_REQUIRE_RUN_OK(rig->Run());
    }
    // Pairs (Tag of 1, Tag of 2) after each Run; 0: no cell.
    const std::vector<std::uint64_t>& n = Numbers();
    REQUIRE(n.size() == 8);
    CHECK(n[1] == 0);
    CHECK(n[2] > n[0]);  // overwrite
    CHECK(n[4] > n[2]);  // taken off and put back: the new cell's number is above the old one's
    CHECK(n[6] == n[4]);
    CHECK(n[7] > n[6]);  // a new cell of 2: above every number the column gave before
}

TEST_CASE("W-11: a restore keeps the number of a cell whose value is equal and moves it when it writes [we-seq-restore]") {
    Reset();
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&RestoreAndLog>(B("RestoreAndLog", "A"));
    });
    rig->world().Insert(1, Tag{5});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Numbers().size() == 3);
    CHECK(Numbers()[1] == Numbers()[0]);
    CHECK(Numbers()[2] > Numbers()[1]);
}
