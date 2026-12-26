// The maintenance channel (docs/architecture/target/v2/world-inspection-declaration.zh-Hant.md section 7; Design
// Invariants WI-1 to WI-6 in docs/architecture/target/v2/world-inspection.zh-Hant.md). The Module's own mechanism:
// when it sends, what a snapshot looks like, how records refer to each other, that it changes nothing. What the
// Kernel's read surface holds is the Kernel's to test; here a section is checked against the read surface only to
// see that it is wired.
#include <doctest/doctest.h>

// MSVC needs <ostream> for doctest to print std::string_view in CHECK.
#include <ostream>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/logging/Write.hpp"

#include "WorldInspectionTestSupport.hpp"
#include "OrderName.hpp"

using GYO::Test::OrderName;
using GYO::Test::SetName;

using namespace GYO::Test::WorldInspection;

namespace {

// ---- A World that registers one of each kind of thing the read surface lists.

struct Mass final {
    std::int32_t value = 0;
};
struct Seed final {
    std::int32_t value = 0;
};
struct Counter final {
    std::int32_t n = 0;
};
struct Mirror final {
    std::int32_t n = 0;
};
struct Ping final {
    std::int32_t n = 0;
};
struct Rang final {};
struct TrackedSet final {};

struct SeqAllotter final {
    K::EntityId next = 1;
    std::optional<K::EntityId> Allot() { return next++; }
    bool Owns(K::EntityId) const { return false; }
};

// A boat is docked at one pier; the boat stays when the pier is despawned.
struct DockedTo final {
    K::EntityId pier = 0;
    static constexpr K::RelationshipKind kRelationship{.source = "DockedTo", .target = "Docked"};
    static K::EntityId TargetOf(const DockedTo& v) noexcept { return v.pier; }
};

void HashValue(K::Hasher& h, const Mass& v) { h.U64(static_cast<std::uint32_t>(v.value)); }
void HashValue(K::Hasher& h, const Seed& v) { h.U64(static_cast<std::uint32_t>(v.value)); }
void HashValue(K::Hasher& h, const Counter& v) { h.U64(static_cast<std::uint32_t>(v.n)); }
void HashValue(K::Hasher& h, const Mirror& v) { h.U64(static_cast<std::uint32_t>(v.n)); }
void HashValue(K::Hasher& h, const Ping& v) { h.U64(static_cast<std::uint32_t>(v.n)); }
void HashValue(K::Hasher& h, const SeqAllotter& v) { h.U64(v.next); }
void HashValue(K::Hasher& h, const DockedTo& v) { h.U64(v.pier); }

Mass MassFromSeed(const Seed& seed) { return Mass{seed.value * 2}; }
bool Always() { return true; }

K::SystemResult Bump(K::ResMut<Counter> counter) {
    counter->n += 1;
    return {};
}
K::SystemResult SendPing(K::MessageWriter<Ping> pings, K::Res<Counter> counter) {
    pings.Send(Ping{counter->n});
    return {};
}
K::SystemResult ReadPing(K::MessageReader<Ping> pings) {
    static_cast<void>(pings.Read());
    return {};
}
K::SystemResult SpawnSeed(K::Spawn<K::Bundle<Seed>> spawn, K::Res<Counter> counter) {
    if (counter->n == 1) {
        auto spawned = spawn.New(Seed{3});
        if (!spawned) return GYO::Engine::Base::Err(spawned.error());
    }
    return {};
}
K::SystemResult ReadTracked(K::SetRead<TrackedSet>) { return {}; }
K::SystemResult Retired(K::Res<Counter>) { return {}; }
K::SystemResult Replacement(K::Res<Counter>) { return {}; }
K::SystemResult Idle(K::Res<Counter>) { return {}; }
K::SystemResult OnMassAdded(K::ResMut<Counter>) { return {}; }
K::SystemResult OnRang(K::On<Rang>) { return {}; }
K::SystemResult OnUndocked(K::On<K::TargetDespawned<DockedTo>>) { return {}; }
K::SystemResult Copy(K::ExtractRes<Counter> counter, K::ResMut<Mirror> mirror) {
    mirror->n = counter.Present() ? counter->n : -1;
    return {};
}
K::SystemResult Late(K::Res<Mirror>) { return {}; }

K::SystemOptions In(std::string name, std::string schedule, std::string stage) {
    K::SystemOptions o;
    o.name = std::move(name);
    K::Mount m;
    m.schedule = std::move(schedule);
    m.stage = std::move(stage);
    o.mounts.push_back(std::move(m));
    return o;
}

void RegisterSim(K::Registrar& r) {
    r.Schedule({.name = "Step", .stages = {"A", "B"}, .syncPoints = {{.name = "Mid", .stage = "A"}}});
    r.Schedule({.name = "Other", .stages = {"S"}, .hookRoundLimit = 4});
    r.Component<Mass>({.name = "Mass"});
    r.Component<Seed>({.name = "Seed"});
    r.InitialValue<Mass, &MassFromSeed>();
    r.NamedSet<TrackedSet>("Tracked");
    r.AddToSet<TrackedSet, Mass>();
    r.Resource<Counter>({.name = "Counter"});
    r.Resource<SeqAllotter>({.name = "SeqAllotter"});
    r.Allotter<SeqAllotter>();
    r.Message<Ping>({.name = "Ping", .capacity = 8});
    r.Event<Rang>({.name = "Rang"});
    r.Effect("IO:test");
    r.Relationship<DockedTo>();
    // Two sets of one name in two schedules (a set's name is unique in its schedule only).
    r.Set({.name = "Late", .schedule = "Step", .after = {OrderName<"Bump">{}}}, {K::Condition<&Always>("Always")});
    r.Set({.name = "Late", .schedule = "Other", .before = {SetName<"NeverDeclared">{}}});

    K::SystemOptions bump = In("Bump", "Step", "A");
    bump.effects = {"IO:test"};
    r.AddSystem<&Bump>(bump);
    K::SystemOptions send = In("SendPing", "Step", "A");
    // NotLoaded: a target no Module registered (an unresolved order).
    send.mounts[0].after = {OrderName<"Bump">{}, OrderName<"NotLoaded">{}};
    send.mounts[0].before = {OrderName<"Mid">{}};
    r.AddSystem<&SendPing>(send);
    K::SystemOptions read = In("ReadPing", "Step", "B");
    read.mounts[0].sets = {SetName<"Late">{}};
    read.mounts[0].conditions = {K::Condition<&Always>("Always")};
    r.AddSystem<&ReadPing>(read);
    r.AddSystem<&SpawnSeed>(In("SpawnSeed", "Step", "B"));
    r.AddSystem<&ReadTracked>(In("ReadTracked", "Step", "B"));
    // A tombstone, and a live System that took its name.
    r.AddSystem<&Retired>(In("Gone", "Step", "B"));
    REQUIRE(r.RemoveSystem("Gone"));
    r.AddSystem<&Replacement>(In("Gone", "Step", "B"));
    K::SystemOptions idle = In("Idle", "Other", "S");
    idle.mounts[0].sets = {SetName<"Late">{}, SetName<"NotDeclared">{}};
    r.AddSystem<&Idle>(idle);
    r.Hook<Mass, &OnMassAdded>(K::HookTrigger::OnAdd, {.name = "OnMassAdded"});
    r.Observer<Rang, &OnRang>({.name = "OnRang"});
    // The kernel's own event of a relationship (trigger=target_despawned).
    r.Observer<K::TargetDespawned<DockedTo>, &OnUndocked>({.name = "OnUndocked"});
}

O::PrepareFn PutSimResources() {
    return [](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(Counter{});
        world.SetResource(SeqAllotter{});
        return {};
    };
}

O::PrepareFn PutMirror() {
    return [](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(Mirror{});
        return {};
    };
}

// "Sim" (the World above, frame {"Step"}) and "View" (extracts Counter from "Sim"); each calls Inspect when asked.
O::ProductDescription Scenario(const bool inspectSim, const bool inspectView = false) {
    O::ProductDescription d;
    d.name = "game";
    O::WorldDescription sim;
    sim.name = "Sim";
    sim.skeleton = O::ScheduleSkeleton::Off;
    sim.frame = {"Step"};
    sim.build = [inspectSim](O::WorldSetup& s) {
        RegisterSim(s.Registrar());
        if (inspectSim) WI::Inspect(s);
    };
    sim.prepare.push_back(PutSimResources());
    d.worlds.push_back(std::move(sim));

    O::WorldDescription view;
    view.name = "View";
    view.skeleton = O::ScheduleSkeleton::Off;
    view.frame = {"Extract"};
    view.extractFrom = "Sim";
    view.build = [inspectView](O::WorldSetup& s) {
        K::Registrar& r = s.Registrar();
        r.Schedule({.name = "Extract", .extract = true, .stages = {"S"}});
        r.Resource<Mirror>({.name = "Mirror"});
        r.AddSystem<&Copy>(In("Copy", "Extract", "S"));
        if (inspectView) WI::Inspect(s);
    };
    view.prepare.push_back(PutMirror());
    d.worlds.push_back(std::move(view));
    return d;
}

// The records of a snapshot as text, one line each, kept to what this test registers and to what is the same on
// every platform and build machine: no record the kernel or the orchestration layer registered, none of the
// fields that count or number them ("id", "n", "records"), no "size" or "align", and "registered_at" down to its
// file's last path part (the path is the build machine's, the line moves with every edit). The Logger's times are
// not in a StoredField.
std::string Normalized(const Snapshot& snapshot) {
    std::string out;
    for (const L::StoredRecord& record : snapshot.records) {
        const L::StoredField* owner = record.Find("owner");
        if (owner != nullptr && (owner->text == "kernel" || owner->text == "orchestration")) continue;
        out += record.text;
        for (const L::StoredField& field : record.fields) {
            if (field.key == "id" || field.key == "n" || field.key == "records" || field.key == "size" ||
                field.key == "align") {
                continue;
            }
            out += ' ';
            out += field.key;
            out += '=';
            switch (field.type) {
            case L::FieldValue::Type::Int: out += std::to_string(field.intValue); break;
            case L::FieldValue::Type::Uint: out += std::to_string(field.uintValue); break;
            case L::FieldValue::Type::Double: out += std::to_string(field.doubleValue); break;
            case L::FieldValue::Type::Bool: out += field.boolValue ? "true" : "false"; break;
            case L::FieldValue::Type::String:
                if (field.key == "registered_at") {
                    const std::size_t slash = field.text.find_last_of("/\\");
                    const std::string file = slash == std::string::npos ? field.text : field.text.substr(slash + 1);
                    out += file.substr(0, file.find(':'));
                } else {
                    out += field.text;
                }
                break;
            }
        }
        out += '\n';
    }
    return out;
}

// The golden text next to this file, without carriage returns (a checkout may add them).
std::string Golden() {
    std::ifstream in(GYO_WORLD_INSPECTION_GOLDEN, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), "cannot read " << GYO_WORLD_INSPECTION_GOLDEN);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::erase(text, '\r');
    return text;
}

} // namespace

// ---- WI-5, WI-6: one snapshot

TEST_CASE("contract: WI-5: a snapshot runs from begin to end; n counts from 0 with no gap; end counts the records") {
    Logged logged;
    auto product = Make(Scenario(true));
    const auto snapshots = Snapshots(logged);
    REQUIRE(snapshots.size() == 1);
    for (const Snapshot& snapshot : snapshots) {
        REQUIRE(snapshot.records.size() >= 2);
        CHECK(snapshot.records.front().text == "begin");
        CHECK(snapshot.records.back().text == "end");
        CHECK(Uint(snapshot.records.back(), "records") == snapshot.records.size());
        for (std::size_t i = 0; i < snapshot.records.size(); ++i) {
            const L::StoredRecord& record = snapshot.records[i];
            CHECK(Uint(record, "n") == i);
            CHECK(Uint(record, "contract") == WI::kContract);
            CHECK(Uint(record, "version") == snapshot.version);
            CHECK(record.world == "Sim");
            CHECK(record.level == L::Level::Debug);
        }
    }
}

TEST_CASE("contract: WI-6: each section of the registry snapshot is wired to its read of the FrozenRegistry") {
    Logged logged;
    auto product = Make(Scenario(true));
    const K::FrozenRegistry& types = product->World("Sim").GetWorld().Types();
    const auto registry = Of(Snapshots(logged), "Sim");
    REQUIRE(registry.size() == 1);
    const Snapshot& s = registry[0];
    CHECK(s.Section("component").size() == types.Components().size());
    CHECK(s.Section("resource").size() == types.Resources().size());
    CHECK(s.Section("message").size() == types.Messages().size());
    CHECK(s.Section("event").size() == types.Events().size());
    CHECK(s.Section("effect").size() == types.Effects().size());
    CHECK(s.Section("named_set").size() == types.NamedSets().size());
    CHECK(s.Section("relationship").size() == types.Relationships().size());
    CHECK(s.Section("schedule").size() == types.Schedules().size());
    CHECK(s.Section("set").size() == types.Sets().size());
    CHECK(s.Section("system").size() == types.Systems().size());
    CHECK(s.Section("hook").size() == types.Hooks().size());
    CHECK(s.Section("observer").size() == types.Observers().size());
    CHECK(s.Section("initial_value").size() == types.InitialValues().size());
    CHECK(s.Section("plan").size() == types.Plans().size());
    CHECK(s.Section("tie_break").size() == types.TieBreaks().size());
    CHECK_MESSAGE(s.Section("unresolved_order").size() == types.UnresolvedOrders().size(), "[wi-unresolved-order]");
    REQUIRE(s.Section("allotter").size() == 1);
    CHECK(Text(*s.Section("allotter")[0], "resource") == "SeqAllotter");
    REQUIRE(s.Section("named_set_member").size() == 1);
    CHECK(Text(*s.Section("named_set_member")[0], "component") == "Mass");
    const auto messages = s.Section("message");
    REQUIRE(messages.size() == 1);
    CHECK(Text(*messages[0], "name") == "Ping");
    CHECK(Text(*messages[0], "owner") == types.Messages()[0].owner);
    CHECK(Uint(*messages[0], "capacity") == 8);
}

TEST_CASE("contract: WI-6: a System is referred to by its registration sequence; a tombstone's name is no reference") {
    Logged logged;
    auto product = Make(Scenario(true));
    const K::FrozenRegistry& types = product->World("Sim").GetWorld().Types();
    const Snapshot s = Of(Snapshots(logged), "Sim").at(0);
    const K::SystemInfo* live = types.SystemNamed("Gone");
    REQUIRE(live != nullptr);
    std::uint64_t tombstone = 0;
    bool tombstoneFound = false;
    for (const L::StoredRecord* record : s.Section("system")) {
        if (Text(*record, "name") == "Gone" && Bool(*record, "removed")) {
            tombstone = Uint(*record, "seq");
            tombstoneFound = true;
        }
    }
    REQUIRE(tombstoneFound);
    CHECK(tombstone != live->registrationSeq);
    // The plan step of "Gone" names the live one.
    std::set<std::uint64_t> stepped;
    for (const L::StoredRecord* step : s.Section("plan_step")) {
        if (Text(*step, "kind") == "system") stepped.insert(Uint(*step, "system"));
    }
    CHECK(stepped.count(live->registrationSeq) == 1);
    CHECK(stepped.count(tombstone) == 0);
    // A reader of Ping is the System ReadPing, by its sequence.
    const auto readers = s.Section("message_reader");
    REQUIRE_FALSE(readers.empty());
    std::set<std::uint64_t> readerSeqs;
    for (const L::StoredRecord* reader : readers) readerSeqs.insert(Uint(*reader, "system"));
    CHECK(readerSeqs.count(types.SystemNamed("ReadPing")->registrationSeq) == 1);
    // An order edge names Systems by sequence too; the stage edges into stage B reach the live "Gone", never the
    // tombstone.
    std::set<std::uint64_t> ordered;
    for (const L::StoredRecord* edge : s.Section("order_edge")) {
        ordered.insert(Uint(*edge, "first"));
        ordered.insert(Uint(*edge, "second"));
    }
    CHECK(ordered.count(live->registrationSeq) == 1);
    CHECK(ordered.count(tombstone) == 0);
    bool declared = false;
    for (const L::StoredRecord* edge : s.Section("order_edge")) {
        if (Text(*edge, "order_source") == "declared" && Uint(*edge, "first") == types.SystemNamed("Bump")->registrationSeq &&
            Uint(*edge, "second") == types.SystemNamed("SendPing")->registrationSeq) {
            declared = true;
        }
    }
    CHECK(declared);
}

TEST_CASE("contract: WI-6: an order with no target is an unresolved_order: who (a System by seq, a set by name), what it asked") {
    Logged logged;
    auto product = Make(Scenario(true));
    const Snapshot s = Of(Snapshots(logged), "Sim").at(0);
    const K::FrozenRegistry& types = product->World("Sim").GetWorld().Types();
    const auto unresolved = s.Section("unresolved_order");
    REQUIRE_MESSAGE(unresolved.size() == 3, "[wi-unresolved-order]");
    CHECK(Text(*unresolved[0], "schedule") == "Step");
    CHECK(Uint(*unresolved[0], "system") == types.SystemNamed("SendPing")->registrationSeq);
    CHECK(Text(*unresolved[0], "relation") == "after");
    CHECK(Text(*unresolved[0], "name") == "NotLoaded");
    CHECK_FALSE(Bool(*unresolved[0], "target_set"));
    CHECK(Text(*unresolved[1], "schedule") == "Other");
    CHECK(Uint(*unresolved[1], "system") == types.SystemNamed("Idle")->registrationSeq);
    CHECK(Text(*unresolved[1], "relation") == "in");
    CHECK(Text(*unresolved[1], "name") == "NotDeclared");
    CHECK(Bool(*unresolved[1], "target_set"));
    CHECK(Text(*unresolved[2], "schedule") == "Other");
    CHECK_MESSAGE(Text(*unresolved[2], "set") == "Late", "[wi-unresolved-set-subject] a set's order names the set");
    CHECK(Text(*unresolved[2], "relation") == "before");
    CHECK(Text(*unresolved[2], "name") == "NeverDeclared");
    CHECK(Bool(*unresolved[2], "target_set"));
}

TEST_CASE("contract: WI-6: a set, its order and its conditions carry their schedule (a set name is unique per schedule)") {
    Logged logged;
    auto product = Make(Scenario(true));
    const Snapshot s = Of(Snapshots(logged), "Sim").at(0);
    std::multiset<std::string> sets;
    for (const L::StoredRecord* set : s.Section("set")) sets.insert(Text(*set, "schedule") + "/" + Text(*set, "name"));
    CHECK(sets == std::multiset<std::string>{"Other/Late", "Step/Late"});
    const auto orders = s.Section("set_order");
    REQUIRE(orders.size() == 2);
    CHECK(Text(*orders[0], "schedule") == "Step");
    CHECK(Text(*orders[0], "relation") == "after");
    CHECK(Text(*orders[0], "name") == "Bump");
    CHECK_FALSE(Bool(*orders[0], "target_set"));
    CHECK(Text(*orders[1], "schedule") == "Other");
    CHECK(Text(*orders[1], "relation") == "before");
    CHECK(Text(*orders[1], "name") == "NeverDeclared");
    CHECK_MESSAGE(Bool(*orders[1], "target_set"), "[wi-target-set] an order to a set label says so");
    const auto conditions = s.Section("set_condition");
    REQUIRE(conditions.size() == 1);
    CHECK(Text(*conditions[0], "schedule") == "Step");
    const auto points = s.Section("sync_point");
    REQUIRE(points.size() == 1);
    CHECK(Text(*points[0], "schedule") == "Step");
}

TEST_CASE("contract: WI-6: an extract read carries the source World's name and the source's id") {
    Logged logged;
    auto product = Make(Scenario(false, true));
    const Snapshot s = Of(Snapshots(logged), "View").at(0);
    std::vector<const L::StoredRecord*> extracts;
    for (const L::StoredRecord* access : s.Section("access")) {
        if (Text(*access, "mode") == "extract_read") extracts.push_back(access);
    }
    REQUIRE(extracts.size() == 1);
    CHECK(Text(*extracts[0], "source_world") == "Sim");
    CHECK(Text(*extracts[0], "kind") == "resource");
    const K::FrozenRegistry& source = product->World("Sim").GetWorld().Types();
    CHECK(Uint(*extracts[0], "id") == *source.ResourceIdOf<Counter>());
}

TEST_CASE("contract: WI-6: the World's options are one record, world_options, carrying dynamic_insert only") {
    Logged logged;
    O::ProductDescription d = Scenario(true);
    d.worlds[0].dynamicInsert = false;
    auto product = Make(std::move(d));
    const auto snapshots = Snapshots(logged);
    REQUIRE(snapshots.size() == 1);
    const auto options = snapshots[0].Section("world_options");
    REQUIRE(options.size() == 1);
    CHECK_FALSE(Bool(*options[0], "dynamic_insert"));
    std::multiset<std::string> keys;
    for (const L::StoredField& field : options[0]->fields) keys.insert(field.key);
    CHECK(keys == std::multiset<std::string>{"contract", "version", "n", "dynamic_insert"});
}

// ---- When it sends

TEST_CASE("version: a snapshot goes when the World is built, and again only when the registry's version changes") {
    Logged logged;
    auto product = Make(Scenario(true));
    const std::uint64_t first = product->World("Sim").GetWorld().Types().Version();
    CHECK(Of(Snapshots(logged), "Sim").size() == 1);
    Frame(*product);
    Frame(*product);
    CHECK(Of(Snapshots(logged), "Sim").size() == 1);
    auto inserted = product->InsertSystems("Sim", "late", [](K::Registrar& r) {
        r.Resource<Mirror>({.name = "Mirror"});
        r.AddSystem<&Late>(In("LateReader", "Step", "B"));
    });
    REQUIRE_MESSAGE(static_cast<bool>(inserted), (inserted ? std::string() : inserted.error().detail));
    // The insert built the Plans at once; the next "out" sends the new version.
    Frame(*product);
    const auto registry = Of(Snapshots(logged), "Sim");
    REQUIRE(registry.size() == 2);
    CHECK(registry[1].version != first);
    CHECK(registry[1].version == product->World("Sim").GetWorld().Types().Version());
    Frame(*product);
    CHECK(Of(Snapshots(logged), "Sim").size() == 2);
}

TEST_CASE("version: a sink that starts to take the category later gets the current snapshot at the next round") {
    Logged logged(L::Level::Info);
    auto product = Make(Scenario(true));
    CHECK(Snapshots(logged).empty());
    Frame(*product);
    CHECK(Snapshots(logged).empty());
    L::SetLevel("memory", WI::kCategory, L::Level::Debug);
    Frame(*product);
    const auto registry = Of(Snapshots(logged), "Sim");
    REQUIRE(registry.size() == 1);
    CHECK(registry[0].version == product->World("Sim").GetWorld().Types().Version());
    Frame(*product);
    CHECK(Of(Snapshots(logged), "Sim").size() == 1);
}

// ---- WI-3: only through logging, and only when taken

TEST_CASE("quiet: WI-3: a sink that does not take the category gets no record; other categories are not touched") {
    Logged logged(L::Level::Info);
    auto product = Make(Scenario(true));
    Frame(*product);
    GYO::Engine::Logging::Write(L::Level::Debug, "other", "still taken");
    CHECK(logged.Category(WI::kCategory).empty());
    CHECK(logged.Category("other").size() == 1);
}

// Run by world_inspection.silent (SilentProbe.cmake): with no Logger installed nothing goes to standard error.
TEST_CASE("quiet: WI-3: with no Logger installed nothing is written") {
    REQUIRE_FALSE(L::Installed());
    auto product = Make(Scenario(true, true));
    Frame(*product);
    Frame(*product);
}

// ---- WI-2: using it changes nothing

TEST_CASE("unchanged: WI-2: with and without Inspect, the registry and the World summary are the same") {
    Logged logged;
    auto with = Make(Scenario(true, true));
    auto without = Make(Scenario(false, false));
    for (int i = 0; i < 3; ++i) {
        Frame(*with);
        Frame(*without);
    }
    REQUIRE_FALSE(logged.Category(WI::kCategory).empty());
    for (const char* name : {"Sim", "View"}) {
        const K::World& a = with->World(name).GetWorld();
        const K::World& b = without->World(name).GetWorld();
        CHECK(a.Types().Version() == b.Types().Version());
        CHECK(a.Types().Systems().size() == b.Types().Systems().size());
        CHECK(a.Types().Resources().size() == b.Types().Resources().size());
        CHECK(a.Types().Components().size() == b.Types().Components().size());
        REQUIRE(a.Types().Plans().size() == b.Types().Plans().size());
        for (std::size_t i = 0; i < a.Types().Plans().size(); ++i) {
            const K::Plan& pa = a.Types().Plans()[i];
            const K::Plan& pb = b.Types().Plans()[i];
            CHECK(pa.schedule == pb.schedule);
            REQUIRE(pa.steps.size() == pb.steps.size());
            for (std::size_t j = 0; j < pa.steps.size(); ++j) {
                CHECK(pa.steps[j].name == pb.steps[j].name);
                CHECK(pa.steps[j].system == pb.steps[j].system);
            }
        }
        const auto sa = a.Summary();
        const auto sb = b.Summary();
        REQUIRE(sa);
        REQUIRE(sb);
        CHECK(*sa == *sb);
    }
}

// ---- WI-4: the same records on every platform

TEST_CASE("golden: WI-4: the registry snapshot is the same on every platform, without the platform's own fields") {
    Logged logged;
    auto product = Make(Scenario(true));
    const Snapshot s = Of(Snapshots(logged), "Sim").at(0);
    // On a difference doctest prints both texts: the golden file is tests/common/world_inspection/golden_registry.txt.
    CHECK(Normalized(s) == Golden());
}
