// What a scene's objects are bound to (world/Bindings.hpp; scene-binding declaration 3, 4 and 8, clauses SB-1 to
// SB-9 and SB-12), and what has the state of another (world/OnOff.hpp; linked-state declaration 7.1, LS-1 to LS-15), from outside: a lone Match on a room of the test's own, a player using what stands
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

#include "engine/authority/Registrations.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/net/Replication.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <functional>
#include <numbers>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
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
    std::vector<std::pair<K::EntityId, std::uint32_t>> events;
    // What the next step's Acts are to have, behind its own: (thing, action), nobody using it.
    std::vector<std::pair<K::EntityId, std::uint32_t>> toAsk;
};

K::SystemResult Hear(K::MessageReader<PW::Interacted> interacted, K::MessageReader<PW::Act> acts, K::MessageReader<PW::SceneEvent> events,
                    K::Res<GYO::Engine::WorldTime::Tick> tick, K::ResMut<Heard> heard) {
    for (const PW::Interacted* one : interacted.Read()) heard->uses.push_back(one->tick);
    for (const PW::Act* one : acts.Read()) heard->acts.push_back({tick->value, *one});
    for (const PW::SceneEvent* one : events.Read()) heard->events.emplace_back(one->object, one->event);
    return {};
}
K::SystemResult AskNow(K::MessageWriter<PW::Act> acts, K::ResMut<Heard> heard) {
    for (const auto& [thing, action] : std::exchange(heard->toAsk, {})) acts.Send(PW::Act{0, thing, action});
    return {};
}

O::WorldDescription Hearing(O::WorldDescription world) {
    world.build = [inner = std::move(world.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Resource<Heard>({.name = "test.Heard"});
        setup.Registrar().AddSystem<&Hear>(PW::FixedSystem("test.Hear", std::string(O::DefaultSchedules::postUpdate), {PW::RunBindingsSystem{}}));
        K::SystemOptions ask = PW::FixedSystem("test.AskNow", std::string(O::DefaultSchedules::postUpdate), {PW::RunBindingsSystem{}});
        ask.mounts.front().before = {PW::SettleOnOffSystem{}};
        setup.Registrar().AddSystem<&AskNow>(std::move(ask));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(Heard{});
            return {};
        });
    };
    return world;
}

struct Room : PlayedMatch {
    K::EntityId player = 0;
    explicit Room(const std::string& objects) : Room(BoundRoom(objects)) {}
    explicit Room(const std::shared_ptr<PW::GameContent>& content) : PlayedMatch(content, Survival(), 0, &Hearing) {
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
    // One step in which the things are asked so, in this order (an action by its place).
    void Ask(const std::vector<std::pair<std::uint32_t, PW::OnOffAction>>& asks) {
        for (const auto& [id, action] : asks) World().ResourceMut<Heard>()->toAsk.emplace_back(PW::SceneEntity(id), static_cast<std::uint32_t>(action));
        Run(1);
    }
    // How the things are, a letter each: 1 on (open), 0 off.
    std::string How(const std::vector<std::uint32_t>& ids) {
        std::string how;
        for (const std::uint32_t id : ids) how += IsOn(World(), id) ? '1' : '0';
        return how;
    }
    // How often this happened to the thing.
    std::ptrdiff_t TimesByNextStep(const std::uint32_t id, const PW::OnOffEvent event) {
        Run(1);  // it is heard of in the step after
        return std::ranges::count(Said().events, std::pair(PW::SceneEntity(id), static_cast<std::uint32_t>(event)));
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
        Room room(ask("open") + ", " + FarDoor() + ", " + FarSwitch(R"({"used": [)" + Asks(kFarDoor, "close") + "]}"));
        const K::EntityId body = room.AddPlayer(inOpenLeaf);
        room.Use();
        room.Run(30);
        CHECK_MESSAGE(!IsOpen(room.World(), kFarDoor), "[pvp-door-waits] a body in the way");
        room.World().GetMut<PW::PlayerBody>(body)->feet = {2.0F, 0.0F, 2.0F};
        room.Run(3);
        CHECK_MESSAGE(IsOpen(room.World(), kFarDoor), "[pvp-door-waits] it opens by itself");
        // Asked once, done once: shut again it stays shut.
        room.World().GetMut<PW::PlayerBody>(body)->feet = {5.0F, 0.0F, 15.0F};
        room.Tap(body);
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
    SetOnOff(session.Match(), PW::SceneEntity(61), 1);
    REQUIRE_FALSE(IsOn(session.Client(0), 61));
    session.Frames(90);
    CHECK_MESSAGE(IsOn(session.Client(0), 61), "[pvp-switch-wire] turned before it joined");
    CHECK_FALSE(IsOn(session.Client(0), kFarSwitch));
    SetOnOff(session.Match(), PW::SceneEntity(kFarSwitch), 1);
    session.Frames(30);
    CHECK_MESSAGE(IsOn(session.Client(0), kFarSwitch), "[pvp-switch-wire] turned while it plays");
}

TEST_CASE("world: switches: a Client does not take a switch that is neither on nor off") {
    const auto content = BoundRoom(FarSwitch());
    Session session(1, 4, 0, content, {}, 60, std::nullopt, content);
    session.Frames(90);
    SetOnOff(session.Match(), PW::SceneEntity(kFarSwitch), 2);
    session.Frames(30);
    CHECK_MESSAGE(session.Client(0).Get<PW::OnOffState>(PW::SceneEntity(kFarSwitch))->on == 0, "[pvp-switch-wire-range]");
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

TEST_CASE("world: bindings: an object's events are kept in their numbers' order, however they were read") {
    // Read as turned_off, turned_on (their names' order); the hash is that of the events in their numbers' order.
    Room room(FarSwitch(R"({"turned_on": [], "turned_off": []})"));
    const auto* bound = room.World().Get<PW::Bindings>(PW::SceneEntity(kFarSwitch));
    REQUIRE(bound != nullptr);
    CHECK_MESSAGE((bound->events.size() == 2 && std::ranges::is_sorted(bound->events, {}, &PW::EventActs::event)), "[pvp-bind-order] by event");
}

// ---- What has the state of another (world/OnOff.hpp).

namespace {

using enum PW::OnOffAction;
using PW::OnOffEvent;

// A door (70), two switches (50, 60) and a second door (71) with its state; no "starts_on" and "open" but the first door's.
constexpr std::uint32_t kSecondDoor = 71;
const std::vector<std::uint32_t> kGroup{kThing, kFarSwitch, kFarDoor, kSecondDoor};
std::string WithoutStart(std::string object) {
    for (const std::string start : {R"(, "starts_on": false)", R"("open": false, )"}) {
        if (const auto at = object.find(start); at != std::string::npos) object.erase(at, start.size());
    }
    return object;
}
std::string Group(const bool open = false) {
    return Linked(WithoutStart(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"))), kFarDoor) + ", " + Linked(WithoutStart(FarSwitch()), kFarDoor) + ", " +
           FarDoor(open) + ", " + Linked(WithoutStart(Bound(kSecondDoor, "doors", DoorData("[9, 0, 16]"))), kFarDoor);
}
// In the open leaf of the first door, in its shut one, and in neither.
constexpr Math::Vec3 kInOpen{5.0F, 0.0F, 9.5F};
constexpr Math::Vec3 kInShut{5.5F, 0.0F, 10.0F};
constexpr Math::Vec3 kInNeither{2.0F, 0.0F, 2.0F};

} // namespace

TEST_CASE("world: linked state: a door of its own does with one act a step what it did before there was any") {
    // The doors' System of before (OperateDoors, #706), for one door: how it stands, and what it waits to be.
    struct LoneDoor final {
        bool open = false;
        std::optional<bool> asked;
        void Step(const std::optional<PW::OnOffAction> action, const bool blocked) {
            const bool cannot = !open;  // the one pose somebody may stand in is the other one
            const auto turn = [&](const bool to) {
                if (!(blocked && to == cannot)) open = to;
            };
            if (action) {
                const bool to = *PW::OnAfter(static_cast<std::uint32_t>(*action), open);
                if (open != to) turn(to);
                if (open == to) asked.reset();
                else if (*action != Toggle) asked = to;
            }
            if (asked) {
                turn(*asked);
                if (open == *asked) asked.reset();
            }
        }
    } rule;
    Room room(FarDoor());
    const K::EntityId body = room.AddPlayer(kInNeither);
    std::uint32_t dice = 1;
    int turned = 0, waited = 0;
    for (int i = 0; i < 600; ++i) {
        dice = dice * 1664525U + 1013904223U;
        const std::uint32_t act = (dice >> 16U) % 6U;
        const bool blocked = ((dice >> 24U) & 3U) != 0;
        const std::optional<PW::OnOffAction> action = act < PW::kOnOffActions ? std::optional(static_cast<PW::OnOffAction>(act)) : std::nullopt;
        room.World().GetMut<PW::PlayerBody>(body)->feet = !blocked ? kInNeither : rule.open ? kInShut : kInOpen;
        const bool was = rule.open;
        rule.Step(action, blocked);
        room.Ask(action ? std::vector<std::pair<std::uint32_t, PW::OnOffAction>>{{kFarDoor, *action}} : std::vector<std::pair<std::uint32_t, PW::OnOffAction>>{});
        REQUIRE_MESSAGE(IsOpen(room.World(), kFarDoor) == rule.open, "[ls-door-as-before] step " << i);
        turned += was != rule.open ? 1 : 0;
        waited += rule.asked ? 1 : 0;
    }
    CHECK_MESSAGE((turned > 50 && waited > 50), "both were played: " << turned << ", " << waited);
}

TEST_CASE("world: linked state: whichever is turned, all that have the state are so in that step, each with its own event") {
    Room room(Group());
    CHECK(room.How(kGroup) == "0000");
    room.Run(4);
    CHECK_MESSAGE(room.Said().events.empty(), "[ls-start-no-event]");
    std::ptrdiff_t round = 0;
    for (const std::uint32_t by : kGroup) {
        CAPTURE(by);
        ++round;
        room.Ask({{by, Toggle}});
        CHECK_MESSAGE(room.How(kGroup) == "1111", "[ls-together] " << room.How(kGroup));
        for (const std::uint32_t id : kGroup) CHECK_MESSAGE(room.TimesByNextStep(id, OnOffEvent::TurnedOn) == round, "[ls-event] " << id);
        room.Ask({{by, Toggle}});
        CHECK_MESSAGE(room.How(kGroup) == "0000", "[ls-together] " << room.How(kGroup));
        for (const std::uint32_t id : kGroup) CHECK_MESSAGE(room.TimesByNextStep(id, OnOffEvent::TurnedOff) == round, "[ls-event] " << id);
    }
}

TEST_CASE("world: linked state: with somebody in the door's way the switches turn at once and the door waits") {
    const auto blocked = [](Room& room) {
        const K::EntityId body = room.AddPlayer(kInOpen);
        room.Ask({{kThing, Toggle}});
        REQUIRE_MESSAGE(room.How(kGroup) == "1101", "[ls-waits] " << room.How(kGroup));
        room.Run(30);
        REQUIRE_MESSAGE(room.How(kGroup) == "1101", "[ls-waits] " << room.How(kGroup));
        CHECK_MESSAGE(room.TimesByNextStep(kFarDoor, OnOffEvent::TurnedOn) == 0, "[ls-waits-event] not open yet");
        return body;
    };
    const auto leave = [](Room& room, const K::EntityId body) { room.World().GetMut<PW::PlayerBody>(body)->feet = kInNeither; };
    SUBCASE("it opens once nobody is") {
        Room room(Group());
        const K::EntityId body = blocked(room);
        leave(room, body);
        room.Run(3);
        CHECK_MESSAGE(room.How(kGroup) == "1111", "[ls-waits] " << room.How(kGroup));
        CHECK_MESSAGE(room.TimesByNextStep(kFarDoor, OnOffEvent::TurnedOn) == 1, "[ls-waits-event] once, when it is open");
    }
    SUBCASE("a switch pressed again ends the wait") {
        Room room(Group());
        const K::EntityId body = blocked(room);
        room.Ask({{kFarSwitch, Toggle}});
        CHECK_MESSAGE(room.How(kGroup) == "0000", "[ls-waits-ended] " << room.How(kGroup));
        leave(room, body);
        room.Run(10);
        CHECK_MESSAGE(room.How(kGroup) == "0000", "[ls-waits-ended] " << room.How(kGroup));
        CHECK_MESSAGE(room.TimesByNextStep(kFarDoor, OnOffEvent::TurnedOn) == 0, "[ls-waits-ended] it never opened");
    }
    SUBCASE("a hand at the door that waits changes nothing") {
        Room room(Group());
        const K::EntityId body = blocked(room);
        room.Ask({{kFarDoor, Toggle}});
        CHECK_MESSAGE(room.How(kGroup) == "1101", "[ls-waits-hand] " << room.How(kGroup));
        leave(room, body);
        room.Run(3);
        CHECK_MESSAGE(room.How(kGroup) == "1111", "[ls-waits-hand] " << room.How(kGroup));
    }
    SUBCASE("a hand at the door nobody asked yet turns nothing on") {
        Room room(Group());
        room.AddPlayer(kInOpen);
        room.Ask({{kFarDoor, Toggle}});
        CHECK_MESSAGE(room.How(kGroup) == "0000", "[ls-waits-hand] " << room.How(kGroup));
    }
}

TEST_CASE("world: linked state: in one step, what was asked last holds; toggles that undo each other ask for nothing") {
    using Asks = std::vector<std::pair<std::uint32_t, PW::OnOffAction>>;
    const auto after = [](const bool on, const Asks& asks) {
        Room room(Group(on));
        room.Ask(asks);
        return room.How(kGroup);
    };
    CHECK_MESSAGE(after(false, {{kThing, Toggle}, {kThing, Toggle}}) == "0000", "[ls-step] two at one switch");
    CHECK_MESSAGE(after(false, {{kThing, Toggle}, {kFarSwitch, Toggle}}) == "1111", "[ls-step] one at each of two: both asked for on");
    CHECK_MESSAGE(after(true, {{kThing, Toggle}, {kFarDoor, TurnOn}}) == "1111", "[ls-step-last] the door asked open last");
    CHECK_MESSAGE(after(true, {{kFarDoor, TurnOn}, {kThing, Toggle}}) == "0000", "[ls-step-last] the switch last");
    CHECK_MESSAGE(after(false, {{kFarDoor, Toggle}, {kThing, Toggle}, {kFarDoor, TurnOff}}) == "0000", "[ls-step-last] by a thing's last act, not its first");
    CHECK_MESSAGE(after(false, {{kThing, TurnOn}, {kFarDoor, Toggle}, {kFarDoor, Toggle}}) == "1111", "[ls-step] the two at the door ask nothing");
    // The same input does the same, step for step.
    const auto play = [] {
        Room room(Group());
        const K::EntityId body = room.AddPlayer(kInNeither);
        std::uint32_t dice = 7;
        std::vector<std::string> steps;
        for (int i = 0; i < 200; ++i) {
            Asks asks;
            for (int n = 0; n < 3; ++n) {
                dice = dice * 1664525U + 1013904223U;
                if (((dice >> 28U) & 3U) == 0) asks.emplace_back(kGroup[(dice >> 16U) % kGroup.size()], static_cast<PW::OnOffAction>((dice >> 20U) % 3U));
            }
            const bool open = IsOpen(room.World(), kFarDoor);
            room.World().GetMut<PW::PlayerBody>(body)->feet = i % 7 < 3 ? kInNeither : open ? kInShut : kInOpen;
            room.Ask(asks);
            steps.push_back(room.How(kGroup));
        }
        return steps;
    };
    CHECK_MESSAGE(play() == play(), "[ls-same]");
}

TEST_CASE("world: linked state: a start that is not written is that of the object it is linked to; without one, off") {
    Room open(Group(true));
    CHECK_MESSAGE(open.How(kGroup) == "1111", "[ls-start] " << open.How(kGroup));
    const auto stands = [](const std::uint32_t id) {
        const auto content = BoundRoom(Group(true));
        PlayedMatch match(content, Survival());
        // Put again and looked at before any step: a step would stand it right (PoseDoors).
        PW::PutScene(content->scenes[0], match.World());
        return *match.World().Get<GYO::Engine::Transform::Transform>(PW::SceneEntity(id)) == PW::DoorPose(*match.World().Get<PW::DoorShape>(PW::SceneEntity(id)), true);
    };
    CHECK_MESSAGE(stands(kSecondDoor), "[ls-start] and it stands so");
    Room off(WithoutStart(FarDoor()) + ", " + WithoutStart(FarSwitch()));
    CHECK_MESSAGE(off.How({kFarDoor, kFarSwitch}) == "00", "[ls-start] neither written nor linked");
    Room linked(WithoutStart(FarDoor()) + ", " + Linked(WithoutStart(FarSwitch()), kFarDoor));
    CHECK_MESSAGE(linked.How({kFarDoor, kFarSwitch}) == "00", "[ls-start] linked, and written at neither");
    // ... and is put so: the first step would set a wrong one right, and say that it turned.
    const auto neither = BoundRoom(WithoutStart(FarDoor()) + ", " + Linked(WithoutStart(FarSwitch()), kFarDoor));
    PlayedMatch match(neither, Survival());
    PW::PutScene(neither->scenes[0], match.World());
    CHECK_MESSAGE((!IsOn(match.World(), kFarDoor) && !IsOn(match.World(), kFarSwitch)), "[ls-start] linked, and written at neither, before any step");
    CHECK_MESSAGE(DigestOf(WithoutStart(FarDoor()) + ", " + WithoutStart(FarSwitch())) == DigestOf(FarDoor() + ", " + FarSwitch()), "[ls-start] as if written off");
}

TEST_CASE("world: linked state: a state that cannot be is refused, by its object and member") {
    const std::string chest = Bound(2, "chests", BoxAt("[5, 0, 5]", R"(, "slots": 12, "table": "crate_weapon")"));
    const std::string others = Bound(1, "doors", DoorData("[5, 0, 10]")) + ", " + chest + ", " + Linked(Bound(8, "switches", SwitchData("[10, 0, 5]")), 1) + ", ";
    const auto with = [&](const std::string& state, const std::string& on = {}, const bool startsOn = false) {
        std::string object = Bound(9, "switches", SwitchData("[8, 0, 5]", startsOn), on);
        object.pop_back();
        return others + object + R"(, "state": )" + state + "}";
    };
    const std::string linked = R"({"of": 1})";
    const auto fine = [&](const std::string& objects) {
        const auto wrong = WrongWith(objects);
        CHECK_MESSAGE(!wrong.has_value(), "[ls-refused] " << wrong->detail);
    };
    fine(with(linked));
    fine(with(linked, R"({"used": [)" + Asks(9, "turn_on") + "]}"));  // its own: the whole group's
    struct Refused final {
        std::string objects;
        std::string member;
        std::string says;
        bool words;
    };
    const std::vector<Refused> all{
        {with("1"), "state", "state: wrong kind (expected Object", false},
        {with("{}"), "state.of", "missing member of", false},
        {with(R"({"of": 0})"), "state.of", "of is not 1 to 99999", false},
        {with(R"({"of": 1, "inverted": true})"), "state.inverted", "takes no 'inverted'", false},
        {with(R"({"of": 99})"), "state.of", "state.of: no object 99", true},
        {with(R"({"of": 9})"), "state.of", "state.of: it is the object itself", true},
        {with(R"({"of": 2})"), "state.of", "state.of: 'chests' is not on or off", true},
        {with(R"({"of": 8})"), "state.of", "state.of: object 8 has object 1's state: name 1", true},
        {with(linked, {}, true), "state", "state: starts on, object 1 starts off", true},
        {with(linked, R"({"turned_on": [)" + Asks(1, "open") + "]}"), "on.turned_on[0].target", "object 1 has the same state already", true},
        {with(linked, R"({"used": [)" + Asks(9, "toggle") + ", " + Asks(1, "toggle") + "]}"), "on.used[1].target", "object 1 has the same state already", true},
        {with(linked, R"({"used": [)" + Asks(8, "turn_off") + "]}"), "on.used[0].target", "object 8 has the same state already", true},
    };
    for (const Refused& refused : all) {
        CAPTURE(refused.says);
        const auto wrong = WrongWith(refused.objects);
        REQUIRE_MESSAGE(wrong.has_value(), "[ls-refused]");
        CHECK_MESSAGE(wrong->object == 9, "[ls-refused] the object");
        CHECK_MESSAGE(wrong->member == refused.member, "[ls-refused] the member: " << wrong->member);
        CHECK_MESSAGE(wrong->detail.find(refused.says) != std::string::npos, "[ls-refused] " << wrong->detail);
        CHECK_MESSAGE(wrong->detail.starts_with("object 3 (id 9): kind 'switches': "), "[ls-refused] " << wrong->detail);
        CHECK_MESSAGE(wrong->message.has_value() == refused.words, "[ls-refused] the editor's words");
    }
    // The object named asks one that has its state, and a kind that is neither on nor off.
    const auto back = WrongWith(Bound(1, "doors", DoorData("[5, 0, 10]"), R"({"opened": [)" + Asks(8, "turn_on") + "]}") + ", " + Linked(Bound(8, "switches", SwitchData("[10, 0, 5]")), 1));
    REQUIRE_MESSAGE(back.has_value(), "[ls-refused]");
    CHECK_MESSAGE((back->object == 1 && back->member == "on.opened[0].target"), "[ls-refused] " << back->detail);
    const auto neither = WrongWith(FarDoor() + ", " + Linked(chest, kFarDoor));
    REQUIRE_MESSAGE(neither.has_value(), "[ls-refused]");
    CHECK_MESSAGE((neither->member == "state" && neither->detail.ends_with("state: 'chests' is not on or off")), "[ls-refused] " << neither->detail);
}

TEST_CASE("world: linked state: the scene's digest has whose state each has") {
    const std::string doors = FarDoor() + ", " + Bound(kSecondDoor, "doors", DoorData("[9, 0, 16]")) + ", ";
    const std::uint64_t first = DigestOf(doors + Linked(FarSwitch(), kFarDoor));
    CHECK_MESSAGE(first != DigestOf(doors + FarSwitch()), "[ls-digest] linked or not");
    CHECK_MESSAGE(first != DigestOf(doors + Linked(FarSwitch(), kSecondDoor)), "[ls-digest] to which");
    CHECK_MESSAGE(first == DigestOf(Linked(FarSwitch(), kFarDoor) + ", " + doors.substr(0, doors.size() - 2)), "[ls-digest] the file's order");
}

TEST_CASE("world: linked state: a Client has each as it is: a switch that is on, and its door still shut") {
    const auto content = BoundRoom(Group());
    Session session(1, 4, 0, content, {}, 60, std::nullopt, content);
    // Before the Client is in: somebody in the door's way, and a switch turned on.
    constexpr K::EntityId body = 5'000'001;
    PW::PlayerCombat alive;
    alive.hp = 100;
    PW::PutPlayer(session.Match(), body, {.body = {.feet = kInOpen}, .combat = alive, .user = 99, .active = {}});
    session.Match().GetMut<PW::OnOffWanted>(PW::SceneEntity(kFarDoor))->on = true;
    session.Frames(90);
    const auto how = [&] {
        std::string all;
        for (const std::uint32_t id : kGroup) all += IsOn(session.Client(0), id) ? '1' : '0';
        return all;
    };
    CHECK_MESSAGE(how() == "1101", "[ls-client] as one that joins finds them: " << how());
    session.Match().GetMut<PW::PlayerBody>(body)->feet = kInNeither;
    session.Frames(30);
    CHECK_MESSAGE(how() == "1111", "[ls-client] and the door when it opens: " << how());
}

TEST_CASE("world: linked state: what is told with on: a switch for nothing, one that only opens, a door that shuts another") {
    SUBCASE("a switch bound to nothing turns, and nothing else does") {
        Room room(FarSwitch() + ", " + FarDoor());
        room.Ask({{kFarSwitch, Toggle}});
        room.Run(4);
        CHECK_MESSAGE(room.How({kFarSwitch, kFarDoor}) == "10", "[ls-on-nothing]");
    }
    SUBCASE("a switch that only opens") {
        std::string door = Bound(kFarDoor, "doors", DoorData("[5, 0, 10]"), R"({"used": []})");
        Room room(Bound(kThing, "switches", SwitchData("[14.5, 0, 4.5]"), R"({"used": [)" + Asks(kThing, "turn_on") + R"(], "turned_on": [)" + Asks(kFarDoor, "open") + "]}") +
                  ", " + door);
        for (int i = 0; i < 3; ++i) {
            room.Use();
            CHECK_MESSAGE(room.How({kThing, kFarDoor}) == "11", "[ls-on-only-opens]");
        }
        // Nor does a hand at the door shut it.
        const K::EntityId hand = room.AddPlayer({5.5F, 0.0F, 9.2F}, -std::numbers::pi_v<float> / 2);
        const std::size_t uses = room.Said().uses.size();
        room.Tap(hand, PW::kPressInteract, -std::numbers::pi_v<float> / 2);
        REQUIRE_MESSAGE(room.Said().uses.size() > uses, "it was used");
        CHECK_MESSAGE(IsOpen(room.World(), kFarDoor), "[ls-on-only-opens] by hand");
    }
    SUBCASE("of two doors, one that opens shuts the other") {
        const auto shuts = [](const std::uint32_t id, const std::string& hinge, const std::uint32_t other) {
            return Bound(id, "doors", DoorData(hinge), R"({"opened": [)" + Asks(other, "close") + "]}");
        };
        Room room(shuts(kFarDoor, "[5, 0, 10]", kSecondDoor) + ", " + shuts(kSecondDoor, "[9, 0, 16]", kFarDoor));
        const std::vector<std::uint32_t> doors{kFarDoor, kSecondDoor};
        room.Ask({{kFarDoor, Toggle}});
        room.Run(8);
        CHECK_MESSAGE(room.How(doors) == "10", "[ls-on-one-open]");
        room.Ask({{kSecondDoor, Toggle}});
        CHECK_MESSAGE(room.How(doors) == "11", "[ls-on-one-open] for one step");
        room.Run(1);
        CHECK_MESSAGE(room.How(doors) == "01", "[ls-on-one-open]");
        room.Run(8);
        CHECK_MESSAGE(room.How(doors) == "01", "[ls-on-one-open] and it goes no further");
        // Shut by hand, it asks nothing of the other.
        room.Ask({{kSecondDoor, Toggle}});
        // Both opened in one step: both are shut, and stay so.
        room.Ask({{kFarDoor, Toggle}, {kSecondDoor, Toggle}});
        REQUIRE(room.How(doors) == "11");
        room.Run(1);
        CHECK_MESSAGE(room.How(doors) == "00", "[ls-on-both]");
        room.Run(8);
        CHECK_MESSAGE(room.How(doors) == "00", "[ls-on-both] and stay so");
    }
}

TEST_CASE("world: linked state: a kind of a test's own that says it is on or off is linked as the game's are") {
    PW::SceneKind lamps;
    lamps.name = "lamps";
    lamps.actions = {{"break", {"割る", "Break"}}};
    PW::MakeOnOff(lamps, {{"lit", {"ついた", "Lit"}}, {"out", {"消えた", "Out"}}, {"toggle", {"切り替える", "Toggle"}}, {"light", {"つける", "Light"}}, {"put_out", {"消す", "Put out"}}});
    lamps.build = [](O::WorldSetup&) {};
    lamps.readScene = [](const auto&, const PW::SceneTables&, PW::SceneProblem&) {
        PW::SceneData data;
        data.put = [](K::World&, K::EntityId) {};
        return std::optional(data);
    };
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    content->kinds.push_back(lamps);
    std::string error;
    auto scene = PW::ParseScene(R"({"version": 1, "id": "s", "objects": [)" + FarDoor(true) + ", " + Linked(Bound(1, "lamps", "{}"), kFarDoor) + ", " +
                                    FarSwitch(R"({"turned_on": [)" + Asks(1, "break") + "]}") + "]}", content->kinds, PW::SceneTables{}, error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    content->scenes[0] = std::move(*scene);
    const auto wrong = PW::LinkScene(content->scenes[0], content->kinds, PW::SceneSite{content->arenas[0], content->characters.Player().bodySize});
    REQUIRE_MESSAGE(!wrong.has_value(), wrong->detail);
    Room room(content);
    CHECK_MESSAGE(room.How({1, kFarDoor}) == "11", "[ls-kind] it starts as the door does");
    room.Ask({{1, Toggle}});
    CHECK_MESSAGE(room.How({1, kFarDoor}) == "00", "[ls-kind] it turns the door");
    room.Ask({{kFarDoor, Toggle}});
    CHECK_MESSAGE(room.How({1, kFarDoor}) == "11", "[ls-kind] the door turns it");
    // An action of its own behind the three is its System's, not a turn.
    room.Ask({{kFarSwitch, Toggle}});
    room.Run(4);
    REQUIRE(room.At(1).back().act.action == 3);
    CHECK_MESSAGE(room.How({1, kFarDoor}) == "11", "[ls-kind-own-action]");
}

TEST_CASE("world: linked state: the events and the actions of a kind that is on or off begin with those of all such, in their order") {
    using Names = std::vector<std::string>;
    std::vector<std::tuple<std::string, Names, Names>> onOff;
    for (const PW::SceneKind& kind : PW::SceneKinds()) {
        if (!kind.onOff) continue;
        REQUIRE((kind.events.size() >= 2 && kind.actions.size() >= PW::kOnOffActions));
        Names events, actions;
        for (std::size_t i = 0; i < 2; ++i) events.push_back(kind.events[i].name);
        for (std::size_t i = 0; i < PW::kOnOffActions; ++i) actions.push_back(kind.actions[i].name);
        onOff.emplace_back(kind.name, events, actions);
    }
    CHECK_MESSAGE((onOff == decltype(onOff){{"doors", {"opened", "closed"}, {"toggle", "open", "close"}},
                                            {"switches", {"turned_on", "turned_off"}, {"toggle", "turn_on", "turn_off"}}}), "[ls-kinds]");
}

namespace {

// What a Client of another build has registered besides, and why the Match would not have it.
struct AnotherState final {
    std::uint8_t open = 0;
    friend bool operator==(const AnotherState&, const AnotherState&) = default;
};
void HashValue(K::Hasher& h, const AnotherState& v) { HashValue(h, v.open); }
struct Refusals final {
    static constexpr bool kInSummary = false;
    std::vector<N::ServerWorldRefused> all;
};
K::SystemResult HearRefusals(K::MessageReader<N::ServerWorldRefused> refused, K::ResMut<Refusals> refusals) {
    for (const N::ServerWorldRefused* one : refused.Read()) refusals->all.push_back(*one);
    return {};
}

} // namespace

TEST_CASE("world: linked state: a Client whose replicated components are others is refused before it has anything of the World") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    PW::SceneKind old;
    old.name = "old_doors";
    old.build = [](O::WorldSetup& setup) {
        GYO::Engine::Authority::AuthorityEntry(setup).Component<AnotherState>("DoorState");
        N::NetEntry(setup).Replicate<AnotherState>("DoorState", {[](N::NetWriter& w, const AnotherState& v) { w.Value(v.open); },
                                                                 [](N::NetReader& r, AnotherState& v) { return r.Value(v.open); }, 1});
        setup.Registrar().Resource<Refusals>({.name = "test.Refusals"});
        setup.Registrar().AddSystem<&HearRefusals>(PW::FrameSystem("test.HearRefusals", std::string(O::DefaultSchedules::update)));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(Refusals{});
            return {};
        });
    };
    content->kinds.push_back(old);
    Session session(1, 4, 0, content);
    SetOnOff(session.Match(), PW::SceneEntity(1), 1);
    session.Frames(90);
    const auto& refused = session.Client(0).Resource<Refusals>()->all;
    REQUIRE_MESSAGE(refused.size() == 1, "[ls-other-build]");
    CHECK_MESSAGE(refused[0].reason == N::DisconnectReason::ProtocolMismatch, "[ls-other-build] " << refused[0].detail);
    CHECK_MESSAGE(!IsOpen(session.Client(0), 1), "[ls-other-build] it was sent nothing");
}

TEST_CASE("world: linked state: the training arena's switch and door are one from both sides") {
    PlayedMatch match(ShippedContent(), Survival());
    const auto* at = match.World().Get<PW::FixtureShape>(PW::SceneEntity(1001));
    REQUIRE(at != nullptr);
    const K::EntityId atSwitch = match.AddPlayer(at->at - Math::Vec3{0.0F, 0.0F, 1.0F});
    const K::EntityId atDoor = match.AddPlayer({14.5F, 0.0F, 3.5F});
    match.Run(2);
    const auto use = [&](const K::EntityId player, const float yaw, const bool open) {
        match.Press(player, PW::kPressInteract, yaw);
        for (int i = 0; i < 4 && IsOn(match.World(), 1001) != open; ++i) match.Run(1);
        match.Release(player, yaw);
        match.Run(8);
        CHECK_MESSAGE((IsOpen(match.World(), 1) == open && IsOn(match.World(), 1001) == open), "[pvp-bind-training] " << (player == atDoor ? "the door" : "the switch"));
    };
    // The open leaf stands along the hinge's side: it is shut looking along -X.
    constexpr float atOpenLeaf = -std::numbers::pi_v<float> / 2;
    use(atSwitch, 0.0F, true);
    use(atDoor, atOpenLeaf, false);
    use(atDoor, 0.0F, true);
    use(atSwitch, 0.0F, false);
}

#ifdef PVP_EDITOR_CONTRACT  // the editor is in the tree

TEST_CASE("world: scene bindings: what the editor connects, as its contract's examples have it, the game links") {
    namespace Json = GYO::Engine::Json;
    const auto examples = Json::Parse(ContentFolder::ReadText(std::filesystem::path(PVP_EDITOR_CONTRACT) / "links.json"));
    REQUIRE(examples.has_value());
    const auto root = examples.value().Root().AsObject().value();
    const auto text = [](const Json::Value& value) {
        std::string all;
        Json::Writer writer(all);
        Json::WriteValue(writer, value);
        REQUIRE(writer.Finish().has_value());
        return all;
    };
    const auto things = root.Find("objects")->AsArray().value();
    const auto cases = root.Find("cases")->AsArray().value();
    // The scene of one example: every object there still is, with its links. starts: how door 2 starts.
    const auto wrongWith = [&](const Json::ObjectView& one, const std::string& starts) {
        const auto links = one.Find("links")->AsObject().value();
        std::string objects;
        for (const auto value : things) {
            const std::uint64_t id = *value.AsObject().value().Find("id")->AsUint64();
            if (text(*one.Find("does")).find("[\"remove\"," + std::to_string(id) + "]") != std::string::npos) continue;
            std::string object = text(value);
            if (id == 2) object.replace(object.find("\"open\":false"), 12, "\"open\":" + starts);
            if (const auto its = links.Find(std::to_string(id))) object = object.substr(0, object.size() - 1) + "," + text(*its).substr(1);
            objects += (objects.empty() ? "" : ",") + object;
        }
        const auto content = ChestContent(objects);
        PW::SceneContent scene = content->scenes[0];
        return PW::LinkScene(scene, content->kinds, PW::SceneSite{content->arenas[0], content->characters.Player().bodySize});
    };
    int tried = 0;
    bool isStartSaid = false;
    for (const auto value : cases) {
        const auto one = value.AsObject().value();
        const std::string name(one.Find("name")->AsString().value());
        const auto wrong = wrongWith(one, "false");
        CHECK_MESSAGE(!wrong.has_value(), "[pvp-editor-links] " << name << ": " << (wrong ? wrong->detail : std::string()));
        // The editor leaves how things start alone: where that is not the same, this is what its author is told.
        if (name == "two groups") {
            const auto start = wrongWith(one, "true");
            REQUIRE_MESSAGE(start.has_value(), "[pvp-editor-links] a door that starts otherwise linked");
            REQUIRE(start->message.has_value());
            CHECK_MESSAGE(start->message->ja == "最初の状態がつなぎ先と違います", "[pvp-editor-links] " << start->detail);
            isStartSaid = true;
        }
        ++tried;
    }
    CHECK(tried > 0);
    CHECK(isStartSaid);
}

#endif
