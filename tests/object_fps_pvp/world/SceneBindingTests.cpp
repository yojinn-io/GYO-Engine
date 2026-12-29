// What a scene's objects are bound to (world/Bindings.hpp, world/Switches.hpp; scene-binding declaration 3, 4 and 8,
// clauses SB-1 to SB-9 and SB-12), from outside: a lone Match on a room of the test's own, a player using what stands
// before it. What a Client says of the same rooms is ClientTests' (SB-10, SB-11).
#include <doctest/doctest.h>

#include "BindingSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

// Every Interacted and Act of the Match, with its step (the test's own bookkeeping).
struct Heard final {
    static constexpr bool kInSummary = false;
    std::vector<std::uint64_t> uses;
    struct Asked final {
        std::uint64_t tick = 0;
        PW::Act act;
    };
    std::vector<Asked> acts;
};

K::SystemResult Hear(K::MessageReader<PW::Interacted> interacted, K::MessageReader<PW::Act> acts, K::Res<GYO::Engine::WorldTime::Tick> tick, K::ResMut<Heard> heard) {
    for (const PW::Interacted* one : interacted.Read()) heard->uses.push_back(one->tick);
    for (const PW::Act* one : acts.Read()) heard->acts.push_back({tick->value, *one});
    return {};
}

O::WorldDescription Hearing(O::WorldDescription world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<Heard>({.name = "test.Heard"});
        setup.Registrar().AddSystem<&Hear>(PW::FixedSystem("test.Hear", std::string(O::DefaultSchedules::postUpdate), {PW::RunBindingsSystem{}}));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(Heard{});
            return {};
        });
    };
    return world;
}

struct Room : PlayedMatch {
    K::EntityId player = 0;
    explicit Room(const std::string& objects) : PlayedMatch(BoundRoom(objects), Survival(), 0, &Hearing) {
        player = AddPlayer(kBeforeThing);
        Run(2);
    }
    const Heard& Said() { return *World().Resource<Heard>(); }
    // The acts at an object of the scene.
    std::vector<Heard::Asked> At(const std::uint32_t id) {
        std::vector<Heard::Asked> at;
        std::ranges::copy_if(Said().acts, std::back_inserter(at), [&](const Heard::Asked& one) { return one.act.target == PW::SceneEntity(id); });
        return at;
    }
    // E in one step alone (PlayedMatch::Tap presses it in every step of its frames), then a little on.
    void Use() {
        UseUntil([] { return true; });
    }
    // ... the step after which done was so at first.
    std::uint64_t UseUntil(const std::function<bool()>& done) {
        const std::size_t before = Said().uses.size();
        Press(player, PW::kPressInteract);
        std::optional<std::uint64_t> at;
        for (int i = 0; i < 12; ++i) {
            Run(1);
            if (Said().uses.size() != before) Release(player);
            if (!at && done()) at = TickOf(World());
        }
        REQUIRE(at.has_value());
        return *at;
    }
};

std::string Asks(const std::uint32_t target, const std::string& action) {
    return R"({"target": )" + std::to_string(target) + R"(, "action": ")" + action + R"("})";
}

PW::SceneRead ReadOf(const std::string& objects) {
    const PW::GameContent& content = *ShippedContent();
    const PW::ItemTables items{content.weapons, content.items};
    return PW::ReadScene(R"({"version": 1, "id": "s", "objects": [)" + objects + "]}", content.kinds,
                         {.items = items, .loot = content.loot, .monsterSpawns = content.monsterSpawns, .characters = content.characters.kinds});
}
// The first thing wrong with a scene, read and then linked.
std::optional<PW::SceneProblem> WrongWith(const std::string& objects) {
    PW::SceneRead read = ReadOf(objects);
    if (!read.problems.empty()) return read.problems.front();
    const PW::GameContent& content = *ShippedContent();
    return PW::LinkScene(read.scene, content.kinds, PW::SceneSite{content.arenas[0], content.characters.Player().bodySize});
}
std::uint64_t DigestOf(const std::string& objects) {
    const PW::SceneRead read = ReadOf(objects);
    REQUIRE_MESSAGE(read.problems.empty(), read.problems.front().detail);
    return PW::SceneDigest(read.scene);
}

} // namespace

TEST_CASE("world: bindings: with nothing written, E has the thing itself do its kind's first action, in the step it is used") {
    for (const Usable& usable : Usables()) {
        CAPTURE(usable.set);
        Room room(Bound(kThing, usable.set, usable.Data()));
        room.Use();
        REQUIRE(room.Said().uses.size() == 1);
        REQUIRE_MESSAGE(room.Said().acts.size() == 1, "[pvp-bind-default] " << room.Said().acts.size() << " acts");
        const auto& [tick, act] = room.Said().acts.front();
        CHECK_MESSAGE(std::tuple(act.actor, act.target, act.action) == std::tuple(room.player, PW::SceneEntity(kThing), 0U), "[pvp-bind-default]");
        CHECK_MESSAGE(tick == room.Said().uses.front(), "[pvp-bind-default] no step later than the use");
    }
    Room door(Bound(kThing, "doors", DoorData("[14, 0, 4.5]")));
    const std::uint64_t opened = door.UseUntil([&] { return IsOpen(door.World(), kThing); });
    CHECK_MESSAGE(opened == door.Said().uses.front(), "[pvp-bind-default] the door is open in that step");
}

TEST_CASE("world: bindings: a written used takes the place of what the thing does; an empty one leaves nothing") {
    for (const Usable& usable : Usables()) {
        CAPTURE(usable.set);
        Room bound(Bound(kThing, usable.set, usable.Data(), R"({"used": [)" + Asks(kFarSwitch, "turn_on") + "]}") + ", " + FarSwitch());
        bound.Use();
        CHECK_MESSAGE(IsOn(bound.World(), kFarSwitch), "[pvp-bind-used]");
        CHECK_MESSAGE(bound.At(kThing).empty(), "[pvp-bind-used] the thing itself does nothing any more");

        Room empty(Bound(kThing, usable.set, usable.Data(), R"({"used": []})"));
        empty.Use();
        REQUIRE(empty.Said().uses.size() == 1);
        CHECK_MESSAGE(empty.Said().acts.empty(), "[pvp-bind-empty]");
        // Nor does any kind's System answer the use itself.
        K::World& world = empty.World();
        const auto* searching = world.Get<PW::Searching>(empty.player);
        CHECK_MESSAGE((searching == nullptr || searching->holder == 0), "[pvp-bind-empty] nothing is searched");
        CHECK_MESSAGE(world.Get<PW::RoundOver>(empty.player) == nullptr, "[pvp-bind-empty] nobody is out");
        if (usable.set == "doors") CHECK_MESSAGE(!IsOpen(world, kThing), "[pvp-bind-empty] the door");
        if (usable.set == "switches") CHECK_MESSAGE(!IsOn(world, kThing), "[pvp-bind-empty] the switch");
        if (usable.set == "deploy") CHECK_MESSAGE(world.Get<PW::DeployState>(PW::SceneEntity(kThing))->ready == 0, "[pvp-bind-empty] the gate");
    }
    // Another event written says nothing of its use.
    Room other(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), R"({"turned_on": []})"));
    other.Use();
    CHECK_MESSAGE(IsOn(other.World(), kThing), "[pvp-bind-default] a switch whose on writes another event");
}

TEST_CASE("world: bindings: what needs its user is done to the one that used the thing bound to it") {
    const auto lever = [](const std::string& action) { return Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), R"({"used": [)" + Asks(80, action) + "]}"); };
    Room chest(lever("search") + ", " + Bound(80, "chests", BoxAt("[15.6, 0, 4.5]", R"(, "slots": 12, "table": "known_crate")")));
    chest.Use();
    const auto* searching = chest.World().Get<PW::Searching>(chest.player);
    REQUIRE_MESSAGE(searching != nullptr, "[pvp-bind-actor] a lever at a chest");
    CHECK_MESSAGE(searching->holder == PW::SceneEntity(80), "[pvp-bind-actor] the chest is searched, not the lever");
    Room way(lever("extract") + ", " + Bound(80, "extracts", BoxAt("[5, 0, 16]")));
    way.Use();
    CHECK_MESSAGE(way.World().Get<PW::RoundOver>(way.player) != nullptr, "[pvp-bind-actor] a lever at an extraction point");
    Room gate(lever("deploy") + ", " + Bound(80, "deploy", BoxAt("[5, 0, 16]")));
    gate.AddPlayer({3.0F, 0.0F, 3.0F});
    gate.Use();
    CHECK_MESSAGE(gate.World().Get<PW::DeployState>(PW::SceneEntity(80))->ready == 1, "[pvp-bind-actor] a lever at a gate");
}

TEST_CASE("world: switches: turned on, what it is bound to follows in the next step; off again too; unchanged, nothing does") {
    const std::string follows = R"("turned_on": [)" + Asks(kFarDoor, "open") + R"(], "turned_off": [)" + Asks(kFarDoor, "close") + "]";
    Room room(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), "{" + follows + "}") + ", " + FarDoor());
    for (const bool on : {true, false}) {
        std::uint64_t turned = 0;
        const std::uint64_t moved = room.UseUntil([&] {
            if (turned == 0 && IsOn(room.World(), kThing) == on) turned = TickOf(room.World());
            return IsOpen(room.World(), kFarDoor) == on;
        });
        CHECK_MESSAGE(moved == turned + 1, "[pvp-switch-next-step] turned at " << turned << ", the door at " << moved);
    }
    CHECK_MESSAGE(room.At(kFarDoor).size() == 2, "[pvp-switch-once] once each time");
    for (const Heard::Asked& asked : room.At(kFarDoor)) CHECK_MESSAGE(asked.act.actor == 0, "[pvp-switch-nobody] nobody used the door");

    // turn_on at one that is on.
    Room on(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), R"({"used": [)" + Asks(kThing, "turn_on") + "], " + follows + "}") + ", " + FarDoor());
    on.Use();
    on.Use();
    REQUIRE(on.At(kThing).size() == 2);
    CHECK_MESSAGE(IsOn(on.World(), kThing), "[pvp-switch-turn-on]");
    CHECK_MESSAGE(on.At(kFarDoor).size() == 1, "[pvp-switch-unchanged] turned on twice, on once");
    // turn_off, at one that starts on; how it starts is no change.
    Room off(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]", true), R"({"used": [)" + Asks(kThing, "turn_off") + "], " + follows + "}") + ", " + FarDoor());
    REQUIRE_MESSAGE(IsOn(off.World(), kThing), "[pvp-switch-starts-on]");
    CHECK_MESSAGE(off.At(kFarDoor).empty(), "[pvp-switch-starts-on] nothing happened to it");
    off.Use();
    CHECK_MESSAGE(!IsOn(off.World(), kThing), "[pvp-switch-turn-off]");
    CHECK(off.At(kFarDoor).size() == 1);

    // Two players at one switch in one step.
    Room two(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), "{" + follows + "}") + ", " + FarDoor());
    const K::EntityId other = two.AddPlayer({14.1F, 0.0F, 3.0F});
    two.World().GetMut<PW::PlayerBody>(two.player)->feet.x = 14.8F;
    two.Run(2);
    two.Press(other, PW::kPressInteract);
    two.Press(two.player, PW::kPressInteract);
    for (int i = 0; i < 4 && two.Said().uses.empty(); ++i) two.Run(1);
    two.Release(other);
    two.Release(two.player);
    two.Run(8);
    REQUIRE_MESSAGE(two.At(kThing).size() == 2, "both used it");
    REQUIRE(two.At(kThing)[0].tick == two.At(kThing)[1].tick);
    CHECK_MESSAGE(!IsOn(two.World(), kThing), "[pvp-switch-two] as it was");
    CHECK_MESSAGE(two.At(kFarDoor).empty(), "[pvp-switch-two] nothing happened to it");
}

TEST_CASE("world: bindings: the same asked twice in a step is asked once") {
    const std::string twice = R"({"used": [)" + Asks(kFarSwitch, "toggle") + ", " + Asks(kFarSwitch, "toggle") + "]}";
    Room room(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), twice) + ", " + FarSwitch());
    room.Use();
    CHECK_MESSAGE(room.At(kFarSwitch).size() == 1, "[pvp-bind-once] " << room.At(kFarSwitch).size());
    CHECK(IsOn(room.World(), kFarSwitch));
}

TEST_CASE("world: bindings: switches bound in a circle go round a step at a time, and never more of it at once") {
    const auto turns = [](const std::uint32_t other) {
        return R"("turned_on": [)" + Asks(other, "toggle") + ", " + Asks(other, "toggle") + R"(], "turned_off": [)" + Asks(other, "toggle") + "]";
    };
    Room room(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), "{" + turns(kFarSwitch) + "}") + ", " + FarSwitch("{" + turns(kThing) + "}"));
    room.Use();
    room.Run(64);
    const std::vector<Heard::Asked>& acts = room.Said().acts;
    CHECK_MESSAGE(acts.size() > 60, "[pvp-bind-circle] it goes on: " << acts.size());
    for (std::size_t i = 1; i < acts.size(); ++i) CHECK_MESSAGE(acts[i].tick == acts[i - 1].tick + 1, "[pvp-bind-circle] one a step");
}

TEST_CASE("world: bindings: what an event asks is done in the file's order, and the same input does the same") {
    const auto play = [](const std::string& first, const std::string& second) {
        Room room(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), R"({"used": [)" + Asks(kFarSwitch, first) + ", " + Asks(kFarSwitch, second) + "]}") + ", " +
                  FarSwitch(R"({"turned_on": [)" + Asks(kFarDoor, "toggle") + "]}") + ", " + FarDoor());
        std::vector<std::tuple<std::uint64_t, bool, bool>> steps;
        for (int i = 0; i < 40; ++i) {
            if (i % 16 == 0) room.Press(room.player, PW::kPressInteract);
            if (i % 16 == 1) room.Release(room.player);
            room.Run(1);
            steps.emplace_back(TickOf(room.World()), IsOn(room.World(), kFarSwitch), IsOpen(room.World(), kFarDoor));
        }
        return steps;
    };
    const auto off = play("turn_on", "turn_off");
    const auto on = play("turn_off", "turn_on");
    CHECK_MESSAGE(!std::get<1>(off.back()), "[pvp-bind-order] off last");
    CHECK_MESSAGE(std::get<1>(on.back()), "[pvp-bind-order] on last");
    CHECK(std::get<2>(on.back()));
    CHECK_MESSAGE(play("turn_off", "turn_on") == on, "[pvp-bind-same]");
}

TEST_CASE("world: bindings: in one step what players use comes first, then what happened in the step before") {
    // Used in two steps on end: in the second the use shuts the door, and the switch the first turned on opens it.
    Room room(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), R"({"used": [)" + Asks(kFarSwitch, "turn_on") + ", " + Asks(kFarDoor, "close") + "]}") + ", " +
              FarSwitch(R"({"turned_on": [)" + Asks(kFarDoor, "open") + "]}") + ", " + FarDoor());
    room.Press(room.player, PW::kPressInteract);
    for (int i = 0; i < 6 && room.Said().uses.size() < 2; ++i) room.Run(1);
    room.Release(room.player);
    REQUIRE(room.Said().uses.size() == 2);
    room.Run(8);
    const auto asked = room.At(kFarDoor);
    REQUIRE(asked.size() == 3);
    REQUIRE_MESSAGE(asked[1].tick == asked[2].tick, "the use and the switch's event in one step");
    CHECK_MESSAGE((asked[1].act.actor == room.player && asked[2].act.actor == 0), "[pvp-bind-uses-first]");
    CHECK_MESSAGE(IsOpen(room.World(), kFarDoor), "[pvp-bind-uses-first] opened last");
}

TEST_CASE("world: bindings: an on that says what cannot be is refused, by its object and member") {
    const std::string door = Bound(1, "doors", DoorData("[5, 0, 10]"));
    const std::string chest = Bound(2, "chests", BoxAt("[5, 0, 5]", R"(, "slots": 12, "table": "crate_weapon")"));
    const std::string target = Bound(3, "targets", R"({"at": [2, 0, 5], "yaw": 0, "size": [0.6, 1.8, 0.3], "health": 150, "reset_seconds": 3,
        "overhead": "always", "color": [0.9, 0.5, 0.1]})");
    const auto withSwitch = [&](const std::string& on) { return door + ", " + chest + ", " + target + ", " + Bound(9, "switches", SwitchData("[8, 0, 5]"), on); };
    CHECK_FALSE(WrongWith(withSwitch(R"({"used": [)" + Asks(2, "search") + ", " + Asks(1, "open") + R"(], "turned_on": [)" + Asks(1, "open") + "]}")).has_value());
    struct Refused final {
        std::string on;
        std::string member;
        std::string says;
        bool words;  // it has its own for the editor
    };
    const std::vector<Refused> all{
        {"3", "on", "on: wrong kind (expected Object", false},
        {R"({"opened": []})", "on.opened", "'switches' has no event 'opened'", false},
        {R"({"used": {}})", "on.used", "on.used", false},
        {R"({"used": [3]})", "on.used[0]", "on.used[0]", false},
        {R"({"used": [{"action": "open"}]})", "on.used[0].target", "target", false},
        {R"({"used": [{"target": 1}]})", "on.used[0].action", "action", false},
        {R"({"used": [{"target": 0, "action": "open"}]})", "on.used[0].target", "target is not 1 to 99999", false},
        {R"({"used": [{"target": 1, "action": "open", "after": 2}]})", "on.used[0].after", "takes no 'after'", false},
        {R"({"used": [{"target": 1, "action": "Open"}]})", "on.used[0].action", "action", false},
        {R"({"used": [)" + Asks(1, "open") + ", " + Asks(99, "open") + "]}", "on.used[1].target", "no object 99", true},
        {R"({"turned_off": [)" + Asks(1, "talk") + "]}", "on.turned_off[0].action", "'doors' has no action 'talk'", true},
        {R"({"turned_on": [)" + Asks(3, "open") + "]}", "on.turned_on[0].action", "'targets' has no action 'open'", true},
        {R"({"turned_on": [)" + Asks(2, "search") + "]}", "on.turned_on[0].action", "'search' needs someone who uses it", true},
        {R"({"used": [)" + Asks(2, "search") + ", " + Asks(2, "search") + "]}", "on.used", "only one action may need someone", true},
    };
    for (const Refused& refused : all) {
        CAPTURE(refused.on);
        const auto wrong = WrongWith(withSwitch(refused.on));
        REQUIRE_MESSAGE(wrong.has_value(), "[pvp-bind-refused]");
        CHECK_MESSAGE(wrong->object == 9, "[pvp-bind-refused] the object");
        CHECK_MESSAGE(wrong->member == refused.member, "[pvp-bind-refused] the member: " << wrong->member);
        CHECK_MESSAGE(wrong->detail.find(refused.says) != std::string::npos, "[pvp-bind-refused] " << wrong->detail);
        CHECK_MESSAGE(wrong->detail.starts_with("object 3 (id 9): kind 'switches': "), "[pvp-bind-refused] " << wrong->detail);
        CHECK_MESSAGE(wrong->message.has_value() == refused.words, "[pvp-bind-refused] the editor's words");
    }
    // A kind nothing happens to, and a member of the object that is not "on".
    const auto still = WrongWith(Bound(3, "pickups", R"({"at": [1, 0, 1], "yaw": 0, "content": {"item": "pack_basic"}})", R"({"used": []})"));
    REQUIRE(still.has_value());
    CHECK_MESSAGE(still->member == "on.used", "[pvp-bind-refused] " << still->detail);
    std::string misspelt = Bound(1, "doors", DoorData("[5, 0, 10]"), R"({"used": []})");
    misspelt.replace(misspelt.find("\"on\""), 4, "\"On\"");
    const auto unknown = WrongWith(misspelt);
    REQUIRE_MESSAGE(unknown.has_value(), "[pvp-bind-misspelt]");
    CHECK_MESSAGE((unknown->member == "On" && unknown->detail.ends_with("an object takes no 'On'")), "[pvp-bind-misspelt] " << unknown->detail);
}

TEST_CASE("world: bindings: the scene's digest has what is bound, however it is laid out") {
    const auto scene = [](const std::string& on) { return FarDoor() + ", " + FarSwitch(on); };
    const std::string opens = R"({"turned_on": [)" + Asks(kFarDoor, "open") + R"(], "turned_off": [)" + Asks(kFarDoor, "close") + "]}";
    const std::uint64_t base = DigestOf(scene(opens));
    CHECK_MESSAGE(DigestOf(scene(R"({"turned_off":[{"action":"close","target":70}],"turned_on":[{"action":"open","target":70}]})")) == base,
                  "[pvp-bind-digest] the members in another order");
    CHECK_MESSAGE(DigestOf(FarSwitch(opens) + ", " + FarDoor()) == base, "[pvp-bind-digest] the objects in another order");
    CHECK_MESSAGE(DigestOf(scene("{}")) == DigestOf(scene("")), "[pvp-bind-digest] an on with nothing in it is none");
    const std::vector<std::string> others{
        "", R"({"turned_on": [)" + Asks(kFarDoor, "open") + "]}", R"({"turned_on": [)" + Asks(kFarDoor, "open") + R"(], "turned_off": []})",
        R"({"turned_on": [)" + Asks(kFarDoor, "open") + R"(], "turned_off": [)" + Asks(kFarDoor, "toggle") + "]}",
        R"({"turned_on": [)" + Asks(kFarDoor, "open") + R"(], "turned_off": [)" + Asks(kFarSwitch, "turn_on") + "]}",
        R"({"turned_on": [)" + Asks(kFarDoor, "open") + R"(], "used": [)" + Asks(kFarDoor, "close") + "]}"};
    for (const std::string& other : others) CHECK_MESSAGE(DigestOf(scene(other)) != base, "[pvp-bind-digest] another: " << other);
    CHECK_MESSAGE(DigestOf(scene(others[1])) != DigestOf(scene(others[2])), "[pvp-bind-digest] an event with nothing is not one unwritten");
    // How a switch starts is the play's, its colors the picture's.
    CHECK(DigestOf(FarSwitch()) != DigestOf(FarSwitch("", true)));
    std::string green = FarSwitch();
    green.replace(green.find("[0, 1, 0]"), 9, "[1, 0, 0]");
    CHECK_MESSAGE(DigestOf(green) == DigestOf(FarSwitch()), "[pvp-switch-color]");
}

TEST_CASE("world: doors: open and close leave a door that stands so, and wait while a living player is in the way; a toggle does not") {
    const auto ask = [](const std::string& action) { return Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), R"({"used": [)" + Asks(kFarDoor, action) + "]}"); };
    constexpr Math::Vec3 inOpenLeaf{5.0F, 0.0F, 9.5F};
    SUBCASE("as it stands") {
        for (const bool open : {false, true}) {
            Room room(ask(open ? "open" : "close") + ", " + FarDoor(open));
            room.Use();
            REQUIRE(room.At(kFarDoor).size() == 1);
            CHECK_MESSAGE(IsOpen(room.World(), kFarDoor) == open, "[pvp-door-as-asked]");
        }
    }
    SUBCASE("open waits, until the body is gone") {
        Room room(ask("open") + ", " + FarDoor());
        const K::EntityId body = room.AddPlayer(inOpenLeaf);
        room.Use();
        room.Run(30);
        CHECK_MESSAGE(!IsOpen(room.World(), kFarDoor), "[pvp-door-waits] a body in the way");
        room.World().GetMut<PW::PlayerBody>(body)->feet = {2.0F, 0.0F, 2.0F};
        room.Run(3);
        CHECK_MESSAGE(IsOpen(room.World(), kFarDoor), "[pvp-door-waits] it opens by itself");
        // Asked once, done once: shut by hand it stays shut.
        room.World().GetMut<PW::DoorState>(PW::SceneEntity(kFarDoor))->open = 0;
        room.Run(10);
        CHECK_MESSAGE(!IsOpen(room.World(), kFarDoor), "[pvp-door-waits] and asks no more");
    }
    SUBCASE("close waits as open does") {
        Room room(ask("close") + ", " + FarDoor(true));
        const K::EntityId body = room.AddPlayer({5.5F, 0.0F, 10.0F});
        room.Use();
        room.Run(30);
        CHECK_MESSAGE(IsOpen(room.World(), kFarDoor), "[pvp-door-waits] a body in the doorway");
        room.World().GetMut<PW::PlayerBody>(body)->feet = {2.0F, 0.0F, 2.0F};
        room.Run(3);
        CHECK_MESSAGE(!IsOpen(room.World(), kFarDoor), "[pvp-door-waits] it shuts by itself");
    }
    SUBCASE("a hand at a door that waits neither ends the wait nor turns it the other way") {
        // The door before the player, asked to open by the far switch, which another player uses; a third stands in its way.
        Room room(Bound(kThing, "doors", DoorData("[14, 0, 4.5]")) + ", " + FarSwitch(R"({"turned_on": [)" + Asks(kThing, "open") + "]}"));
        const K::EntityId other = room.AddPlayer({5.0F, 0.0F, 15.0F});
        const K::EntityId body = room.AddPlayer({13.8F, 0.0F, 3.9F});
        room.Press(other, PW::kPressInteract);
        for (int i = 0; i < 4 && !IsOn(room.World(), kFarSwitch); ++i) room.Run(1);
        room.Release(other);
        room.Run(4);
        REQUIRE(room.At(kThing).size() == 1);
        room.Use();
        REQUIRE(room.At(kThing).size() == 2);
        CHECK_MESSAGE(!IsOpen(room.World(), kThing), "[pvp-door-waits-hand] still in the way");
        room.World().GetMut<PW::PlayerBody>(body)->feet = {2.0F, 0.0F, 2.0F};
        room.Run(10);
        CHECK_MESSAGE(IsOpen(room.World(), kThing), "[pvp-door-waits-hand] it opens, and stays so");
    }
    SUBCASE("a dead body is not in the way") {
        Room room(ask("open") + ", " + FarDoor());
        const K::EntityId body = room.AddPlayer(inOpenLeaf);
        room.Use();
        REQUIRE_FALSE(IsOpen(room.World(), kFarDoor));
        room.World().GetMut<PW::PlayerCombat>(body)->life = sim::LifeState::Dead;
        room.World().GetMut<PW::PlayerCombat>(body)->respawnTick = ~std::uint64_t{0};
        room.Run(3);
        CHECK_MESSAGE(IsOpen(room.World(), kFarDoor), "[pvp-door-waits] a dead one");
    }
    SUBCASE("what is asked last is what it waits for") {
        const std::string follows = R"({"turned_on": [)" + Asks(kFarDoor, "open") + R"(], "turned_off": [)" + Asks(kFarDoor, "close") + "]}";
        Room room(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), follows) + ", " + FarDoor());
        const K::EntityId body = room.AddPlayer(inOpenLeaf);
        room.Use();
        room.Use();
        REQUIRE_FALSE(IsOn(room.World(), kThing));
        room.World().GetMut<PW::PlayerBody>(body)->feet = {2.0F, 0.0F, 2.0F};
        room.Run(10);
        CHECK_MESSAGE(!IsOpen(room.World(), kFarDoor), "[pvp-door-asked-last] shut as asked last");
    }
    SUBCASE("a toggle is not kept") {
        Room room(ask("toggle") + ", " + FarDoor());
        const K::EntityId body = room.AddPlayer(inOpenLeaf);
        room.Use();
        room.World().GetMut<PW::PlayerBody>(body)->feet = {2.0F, 0.0F, 2.0F};
        room.Run(10);
        CHECK_MESSAGE(!IsOpen(room.World(), kFarDoor), "[pvp-door-toggle-once]");
        room.Use();
        CHECK_MESSAGE(IsOpen(room.World(), kFarDoor), "[pvp-door-toggle-once] asked again it opens");
    }
}

TEST_CASE("world: switches: a Client has a switch as the Match has it: turned while it looks, and as it stands when it joins") {
    const auto content = BoundRoom(FarSwitch() + ", " + Bound(61, "switches", SwitchData("[8, 0, 16]")));
    Session session(1, 4, 0, content, {}, 60, std::nullopt, content);
    // Before the Client is in: as one that comes back finds it.
    session.Match().GetMut<PW::SwitchState>(PW::SceneEntity(61))->on = 1;
    REQUIRE_FALSE(IsOn(session.Client(0), 61));
    session.Frames(90);
    CHECK_MESSAGE(IsOn(session.Client(0), 61), "[pvp-switch-wire] turned before it joined");
    CHECK_FALSE(IsOn(session.Client(0), kFarSwitch));
    session.Match().GetMut<PW::SwitchState>(PW::SceneEntity(kFarSwitch))->on = 1;
    session.Frames(30);
    CHECK_MESSAGE(IsOn(session.Client(0), kFarSwitch), "[pvp-switch-wire] turned while it plays");
}

TEST_CASE("world: switches: a Client does not take a switch that is neither on nor off") {
    const auto content = BoundRoom(FarSwitch());
    Session session(1, 4, 0, content, {}, 60, std::nullopt, content);
    session.Frames(90);
    session.Match().GetMut<PW::SwitchState>(PW::SceneEntity(kFarSwitch))->on = 2;
    session.Frames(30);
    CHECK_MESSAGE(session.Client(0).Get<PW::SwitchState>(PW::SceneEntity(kFarSwitch))->on == 0, "[pvp-switch-wire-range]");
}

TEST_CASE("world: bindings: every kind that can be used has something to do; no name is there twice") {
    std::vector<std::string> usable;
    for (const PW::SceneKind& kind : PW::SceneKinds()) {
        CAPTURE(kind.name);
        if (kind.usable) usable.push_back(kind.name);
        CHECK_MESSAGE((!kind.usable || !kind.actions.empty()), "[pvp-bind-kinds]");
        CHECK_MESSAGE(std::ranges::find(kind.events, "used", &PW::KindEvent::name) == kind.events.end(), "[pvp-bind-kinds] used is not listed: usable says it");
        const auto once = [](const auto& list) {
            return std::ranges::all_of(list, [&](const auto& one) { return std::ranges::count(list, one.name, [](const auto& each) { return each.name; }) == 1; });
        };
        CHECK_MESSAGE((once(kind.events) && once(kind.actions)), "[pvp-bind-kinds] a name twice");
    }
    // The rooms of this file have every one of them.
    std::vector<std::string> rooms;
    for (const Usable& one : Usables()) rooms.push_back(one.set);
    std::ranges::sort(usable);
    std::ranges::sort(rooms);
    CHECK_MESSAGE(usable == rooms, "[pvp-bind-kinds] a kind that can be used is not in Usables (BindingSupport.hpp)");
}

TEST_CASE("world: bindings: what happens to a thing that cannot be used is not taken for its use") {
    // The game's kinds and one of the test's own: nothing uses it, and it has one event and an action.
    std::vector<PW::SceneKind> kinds = PW::SceneKinds();
    PW::SceneKind lamp;
    lamp.name = "lamps";
    lamp.events = {{"burnt_out", {"切れた", "Burnt out"}}};
    lamp.actions = {{"relight", {"つける", "Relight"}}};
    lamp.build = [](O::WorldSetup&) {};
    lamp.readScene = [](const auto&, const PW::SceneTables&, PW::SceneProblem&) { return std::optional<PW::SceneData>(PW::SceneData{}); };
    kinds.push_back(lamp);
    const auto linked = [&](const std::string& on) {
        PW::SceneRead read = PW::ReadScene(R"({"version": 1, "id": "s", "objects": [)" + Bound(1, "lamps", "{}", on) + ", " +
                                               Bound(2, "extracts", BoxAt("[5, 0, 5]")) + ", " + FarDoor() + "]}", kinds, PW::SceneTables{});
        REQUIRE_MESSAGE(read.problems.empty(), read.problems.front().detail);
        auto wrong = PW::LinkScene(read.scene, kinds, PW::SceneSite{ShippedContent()->arenas[0], ShippedContent()->characters.Player().bodySize});
        return std::pair(std::move(read.scene), wrong ? wrong->detail : std::string());
    };
    const std::string refused = linked(R"({"burnt_out": [)" + Asks(2, "extract") + "]}").second;
    CHECK_MESSAGE(refused.find("'extract' needs someone who uses it") != std::string::npos, "[pvp-bind-not-used] " << refused);
    const auto [scene, none] = linked(R"({"burnt_out": [)" + Asks(kFarDoor, "open") + "]}");
    REQUIRE_MESSAGE(none.empty(), none);
    const PW::Bindings& bindings = scene.objects.front().bindings;
    CHECK_MESSAGE(std::ranges::find(bindings.events, PW::kUsedEvent, &PW::EventActs::event) == bindings.events.end(), "[pvp-bind-not-used] not its use");
    CHECK_MESSAGE((PW::ActsOf(&bindings, PW::SceneEntity(1), 1) == std::vector{PW::BoundAct{PW::SceneEntity(kFarDoor), 1}}), "[pvp-bind-not-used] its own event");
    CHECK_MESSAGE(PW::ActsOf(nullptr, PW::SceneEntity(1), 1).empty(), "[pvp-bind-not-used] nothing written, nothing done");
}

TEST_CASE("world: bindings: the training arena's switch opens and shuts its door") {
    PlayedMatch match(ShippedContent(), Survival());
    const auto* at = match.World().Get<PW::FixtureShape>(PW::SceneEntity(1001));
    REQUIRE(at != nullptr);
    // Read as turned_off, turned_on (their names' order); its hash is that of the events in their numbers' order.
    const auto* bound = match.World().Get<PW::Bindings>(PW::SceneEntity(1001));
    REQUIRE(bound != nullptr);
    CHECK_MESSAGE((bound->events.size() == 2 && std::ranges::is_sorted(bound->events, {}, &PW::EventActs::event)), "[pvp-bind-order] by event");
    const K::EntityId player = match.AddPlayer(at->at - Math::Vec3{0.0F, 0.0F, 1.0F});
    match.Run(2);
    for (const bool open : {true, false}) {
        match.Press(player, PW::kPressInteract);
        for (int i = 0; i < 4 && IsOn(match.World(), 1001) != open; ++i) match.Run(1);
        match.Release(player);
        match.Run(8);
        CHECK_MESSAGE(IsOpen(match.World(), 1) == open, "[pvp-bind-training]");
    }
}
