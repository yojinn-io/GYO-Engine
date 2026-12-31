// What connects the things of a map (tools-wiring declaration, L-1 to L-8): what can be connected by the description
// alone (a game with other words than ours), the same state as a group, being used, taking out and copying; and the
// examples of contract/links.json, which the game's tests read with the game's own reader.
#include "editor/data/SaveAll.hpp"
#include "editor/foundation/JsonRead.hpp"
#include "editor/level/Links.hpp"
#include "editor/level/Operations.hpp"

#include "TownMap.hpp"

#include "engine/json/Writer.hpp"

#include <algorithm>
#include <map>
#include <sstream>
#include <vector>

using namespace editor;
using namespace editor::level;
using namespace editor_tests;
namespace Json = GYO::Engine::Json;

namespace {

std::string Names(const std::string& member, const std::vector<std::string>& names) {
    std::string text = ", \"" + member + "\": [";
    for (const std::string& name : names) {
        const bool usedOnly = name.starts_with('*');
        const std::string bare = name.substr(usedOnly ? 1 : 0);
        text += (name == names.front() ? "" : ", ") + (R"({"name": ")" + bare + R"(", "label": {"ja": "j", "en": "e"})") +
                (usedOnly ? R"(, "used_only": true})" : "}");
    }
    return text + "]";
}

std::string KindText(const std::string& kind, const std::string& more) {
    return R"({"kind": ")" + kind + R"(", "label": {"ja": "j", "en": "e"}, "first_id": 1, "at": "at", "yaw": "yaw",
        "box": {"size": [1, 1, 1], "pivot": [0.5, 0, 0.5], "color": [1, 1, 1]}, "against_wall": false, "fields": [
        {"name": "at", "type": "position", "label": {"ja": "j", "en": "e"}}, {"name": "yaw", "type": "angle", "label": {"ja": "j", "en": "e"}},
        {"name": "first", "type": "boolean", "label": {"ja": "j", "en": "e"}, "optional": true},
        {"name": "more", "type": "group", "label": {"ja": "j", "en": "e"}, "optional": true, "fields": [{"name": "first", "type": "boolean", "label": {"ja": "j", "en": "e"}}]}])" + more + "}";
}

// Another game: lamps are on or off, and more can be asked of them; one uses a bell or a gong; a gate does not say it is
// used; to a flag nothing happens.
std::string OtherGame() {
    return R"({"schema": "gyo.game_description", "version": 1, "product": "other", "title": "Other", "content": "c", "maps": "m.json",
        "player": {"file": "p.json", "height": "h", "radius": "r"}, "lists": {}, "placeable": [)" +
           KindText("lamps", Names("events", {"used", "lit", "dark"}) + Names("actions", {"flip", "light", "put_out", "blink"}) + R"(, "state": true, "starts": "first")") + ", " +
           KindText("bells", Names("events", {"used"}) + Names("actions", {"*ring"})) + ", " +
           KindText("gongs", Names("events", {"used"}) + Names("actions", {"*strike"})) + ", " +
           KindText("gates", Names("events", {"raised"}) + Names("actions", {"raise"})) + ", " + KindText("flags", "") + "]}";
}

const Description& Other() {
    static const Description description = Need(ParseDescription(OtherGame()));
    return description;
}

struct Thing final {
    std::uint64_t id = 0;
    std::string kind;
    std::string members{}; // R"("state": {"of": 2})"
    std::string data{};
};

Scene SceneOf(const std::vector<Thing>& things) {
    Scene scene;
    for (const Thing& thing : things) {
        std::string text = R"({"id": )" + std::to_string(thing.id) + R"(, "set": ")" + thing.kind + R"(", "data": {)" + thing.data + "}";
        if (!thing.members.empty()) text += ", " + thing.members;
        scene.objects.push_back(Need(SceneObject::Read(text + "}", "")));
    }
    return scene;
}

// "1 state>2, 3 used[0]>4 ring".
std::string Said(const Scene& scene) {
    std::string all;
    for (const Link& link : LinksOf(scene)) {
        if (!all.empty()) all += ", ";
        all += std::to_string(link.from) + " ";
        all += link.act ? link.act->event + "[" + std::to_string(link.place) + "]>" : "state>";
        all += std::to_string(link.to);
        if (link.act) all += " " + link.act->action;
    }
    return all;
}

std::vector<std::string> ActsOf(const LinkOffer& offer) {
    std::vector<std::string> acts;
    for (const LinkAct& act : offer.acts) acts.push_back(act.event + " " + act.action);
    return acts;
}

Linked Same(const Scene& scene, const std::uint64_t from, const std::uint64_t to) { return Need(Connected(Other(), scene, from, to, {})); }
Linked When(const Scene& scene, const std::uint64_t from, const std::string& event, const std::uint64_t to, const std::string& action) {
    return Need(Connected(Other(), scene, from, to, LinkAct{event, action}));
}
Linked Cut(const Scene& scene, const std::uint64_t from, const std::string& at) { return Need(Disconnected(Other(), scene, from, at)); }

const std::string kOf2 = R"("state": {"of": 2})";

} // namespace

TEST_CASE("what a kind sends and can be asked is read from the description, and refused where it is written otherwise") {
    const Description description = Need(ParseDescription(ReadFile(kContract / "description.json")));
    const Kind& door = *description.FindKind("doors");
    REQUIRE(door.events.size() == 3);
    CHECK(door.events[1].name == "opened");
    CHECK(door.events[1].label.ja == "開いた");
    REQUIRE(door.actions.size() == 3);
    CHECK(door.actions[2].label.en == "Shut");
    CHECK_FALSE(door.actions[0].usedOnly);
    CHECK(door.onOff);
    CHECK(door.starts == "open");
    const Kind& chest = *description.FindKind("chests");
    CHECK(chest.actions.at(0).usedOnly);
    CHECK_FALSE(chest.onOff);
    CHECK(chest.starts.empty());
    CHECK(description.FindKind("targets")->events.empty());

    const auto refusedAt = [](const std::string& more) {
        std::string text = OtherGame();
        const auto read = ParseDescription(text.insert(text.rfind("}]}"), more));
        return read ? std::string("read") : read.error().detail;
    };
    CHECK(refusedAt("") == "read");
    CHECK(refusedAt(R"(, "state": 1)") == "flags.state");
    CHECK(refusedAt(R"(, "starts": "at")") == "flags.starts"); // no yes or no
    CHECK(refusedAt(R"(, "starts": "first")") == "read");
    CHECK(refusedAt(R"(, "starts": "more.first")") == "flags.starts");
    CHECK(refusedAt(R"(, "events": {})") == "flags.events");
    CHECK(refusedAt(R"(, "events": ["used"])") == "flags.events[0]");
    CHECK(refusedAt(R"(, "events": [{"name": "a.b", "label": {"ja": "j", "en": "e"}}])") == "flags.events[0]");
    CHECK(refusedAt(Names("actions", {"b", "a", "a"})) == "flags.actions[2]");
    CHECK(refusedAt(R"(, "actions": [{"label": {"ja": "j", "en": "e"}}])") == "flags.actions[0].name");
    CHECK(refusedAt(R"(, "actions": [{"name": "a", "label": {"ja": "j", "en": "e"}, "used_only": 1}])") == "flags.actions[0].used_only");
}

TEST_CASE("what two things can be connected as is what the description says of their kinds") {
    const Scene scene = SceneOf({{1, "lamps"}, {2, "lamps"}, {3, "bells"}, {4, "gongs"}, {5, "gates"}, {6, "flags"}, {7, "unheard"},
                                 {8, "lamps", R"("on": ["lit"])"}, {9, "lamps", R"("on": {"a.b": []})"}});
    const auto offer = [&](const std::uint64_t from, const std::uint64_t to) { return OfferOf(Other(), scene, from, to); };
    CHECK(offer(1, 2).same);
    CHECK(offer(1, 2).acts.size() == 12);
    CHECK_FALSE(offer(1, 5).same);
    CHECK(ActsOf(offer(1, 5)) == std::vector<std::string>{"used raise", "lit raise", "dark raise"});
    CHECK(ActsOf(offer(1, 3)) == std::vector<std::string>{"used ring"}); // someone has to use it
    CHECK(offer(5, 3).why == NoLink::NeedsUse);
    CHECK(offer(1, 6).why == NoLink::NoAction);
    CHECK(offer(6, 1).why == NoLink::NoEvent);
    CHECK(offer(7, 1).why == NoLink::NoEvent);
    CHECK(offer(1, 7).why == NoLink::NoAction);
    CHECK(offer(1, 1).why == NoLink::Itself);
    CHECK(offer(8, 1).why == NoLink::Unreadable);
    CHECK(offer(9, 1).why == NoLink::Unreadable);
    CHECK(offer(1, 8).why == NoLink::Unreadable);
    for (const char* wrong : {R"([{"target": "1", "action": "light"}])", R"([{"action": "light"}])", R"([{"target": 1}])", "{}"}) {
        CAPTURE(wrong);
        CHECK_FALSE(CanRead(*SceneOf({{1, "lamps", R"("on": {"lit": )" + std::string(wrong) + "}"}}).Find(1)));
    }

    // One action that needs someone, and what is there already, are not offered again.
    const Scene taken = SceneOf({{1, "lamps", R"("on": {"used": [{"target": 3, "action": "ring"}], "lit": [{"target": 5, "action": "raise"}]})"},
                                 {3, "bells"}, {4, "gongs"}, {5, "gates"}});
    CHECK(OfferOf(Other(), taken, 1, 4).why == NoLink::OneIsEnough);
    CHECK(OfferOf(Other(), taken, 1, 3).why == NoLink::ThereAlready);
    CHECK(ActsOf(OfferOf(Other(), taken, 1, 5)) == std::vector<std::string>{"used raise", "dark raise"});
    CHECK_FALSE(OfferOf(Other(), taken, 1, 5).why.has_value()); // something is offered
    // What needs nobody leaves the place to one that does.
    const Scene free = SceneOf({{1, "lamps", R"("on": {"used": [{"target": 5, "action": "raise"}]})"}, {3, "bells"}, {5, "gates"}});
    CHECK(ActsOf(OfferOf(Other(), free, 1, 3)) == std::vector<std::string>{"used ring"});

    // In the same state, turning over, on and off is nothing one could ask the other, also where no link is between the two.
    const Scene group = SceneOf({{1, "lamps", kOf2}, {2, "lamps"}, {3, "lamps", kOf2}});
    CHECK_FALSE(OfferOf(Other(), group, 1, 3).same);
    CHECK(ActsOf(OfferOf(Other(), group, 1, 3)) == std::vector<std::string>{"used blink", "lit blink", "dark blink"});
    // What is said is about what was asked for, also where something else could be.
    const auto refused = [](const Scene& in, const std::uint64_t from, const std::uint64_t to, const std::optional<LinkAct>& act) {
        const auto no = Connected(Other(), in, from, to, act);
        if (no) return std::string("connected");
        CHECK(no.error().code == ErrorCode::CannotConnect);
        return no.error().message;
    };
    CHECK(refused(group, 1, 3, {}) == "they are in the same state already");
    CHECK(refused(group, 1, 3, LinkAct{"lit", "light"}) == "they are in the same state already");
    CHECK(refused(scene, 1, 5, {}) == "one of them is not on or off");
    CHECK(refused(scene, 1, 5, LinkAct{"litt", "raise"}) == "the first has no such event, or the second no such action");
    CHECK(refused(scene, 1, 3, LinkAct{"lit", "ring"}) == "that action can only follow from being used");
    CHECK(Connected(Other(), group, 1, 9, {}).error().code == ErrorCode::Unknown);
}

TEST_CASE("connected as the same, every link there was still is") {
    // Both alone: the first has the state of the second.
    Linked linked = Same(SceneOf({{1, "lamps"}, {2, "lamps"}}), 1, 2);
    CHECK(Said(linked.scene) == "1 state>2");
    CHECK_FALSE(linked.note.joins.has_value());
    // One switch, then a second lamp from it: both links are where they were drawn, from whichever end.
    linked = Same(SceneOf({{1, "lamps", kOf2}, {2, "lamps"}, {3, "lamps"}}), 1, 3);
    CHECK(Said(linked.scene) == "2 state>1, 3 state>1");
    CHECK_FALSE(linked.note.joins.has_value());
    CHECK(Said(Same(SceneOf({{1, "lamps", kOf2}, {2, "lamps"}, {3, "lamps"}}), 3, 1).scene) == "2 state>1, 3 state>1");
    CHECK(Said(Same(SceneOf({{1, "lamps", kOf2}, {2, "lamps"}, {3, "lamps"}}), 2, 3).scene) == "1 state>2, 3 state>2");
    // To a group of three the new one comes; the others keep theirs, and it is said where the new link is not as drawn.
    const Scene three = SceneOf({{1, "lamps", kOf2}, {2, "lamps"}, {3, "lamps", kOf2}, {4, "lamps"}});
    for (const auto& [from, to] : {std::pair{1, 4}, std::pair{4, 1}}) {
        linked = Same(three, static_cast<std::uint64_t>(from), static_cast<std::uint64_t>(to));
        CHECK(Said(linked.scene) == "1 state>2, 3 state>2, 4 state>2");
        CHECK(linked.note.joins == 2U);
    }
    CHECK_FALSE(Same(three, 4, 2).note.joins.has_value());
    // Two groups: the first one's go to the other's.
    linked = Same(SceneOf({{1, "lamps", kOf2}, {2, "lamps"}, {3, "lamps", R"("state": {"of": 4})"}, {4, "lamps"}}), 1, 3);
    CHECK(Said(linked.scene) == "1 state>4, 2 state>4, 3 state>4");
    CHECK(linked.note.joins == 4U);
}

TEST_CASE("a group written by hand as the game does not read it is one all the same, and is put right when it is connected") {
    const Scene chain = SceneOf({{1, "lamps", kOf2}, {2, "lamps", R"("state": {"of": 3})"}, {3, "lamps"}, {4, "lamps"}});
    CHECK(GroupOf(Other(), chain, 1) == std::vector<std::uint64_t>{1, 2, 3});
    CHECK(Said(Same(chain, 4, 1).scene) == "1 state>3, 2 state>3, 4 state>3");
    const Scene round = SceneOf({{1, "lamps", kOf2}, {2, "lamps", R"("state": {"of": 1})"}, {3, "lamps", kOf2}, {4, "lamps"}});
    CHECK(GroupOf(Other(), round, 3) == std::vector<std::uint64_t>{1, 2, 3});
    CHECK(Said(Same(round, 4, 3).scene) == "2 state>1, 3 state>1, 4 state>1");
    // To one that is not there, or to itself, is to nobody: the new link takes its place, at either end.
    for (const std::string broken : {R"("state": {"of": 99})", R"("state": {"of": 1})"}) {
        const Scene scene = SceneOf({{1, "lamps", broken}, {2, "lamps"}});
        CHECK(GroupOf(Other(), scene, 1) == std::vector<std::uint64_t>{1});
        CHECK(Said(Same(scene, 1, 2).scene) == "1 state>2");
        CHECK(Said(Same(scene, 2, 1).scene) == "2 state>1");
        CHECK(Said(Cut(scene, 1, "state").scene).empty());
    }
    // One that has no state is as one that is not there, and is given none.
    const Scene gate = SceneOf({{1, "lamps", R"("state": {"of": 5})"}, {2, "lamps"}, {5, "gates"}});
    CHECK(GroupOf(Other(), gate, 1) == std::vector<std::uint64_t>{1});
    const Linked linked = Same(gate, 1, 2);
    CHECK(Said(linked.scene) == "1 state>2");
    CHECK(linked.scene.Find(5) == gate.Find(5));
    // What cannot be read stays as it is, also where it is not one of the two but would be written.
    const Scene unread = SceneOf({{1, "lamps", kOf2}, {2, "lamps", R"("state": {"of": "9"})"}, {3, "lamps"}});
    for (const auto& [from, to] : {std::pair{1, 3}, std::pair{3, 1}}) {
        const auto one = static_cast<std::uint64_t>(from);
        const auto other = static_cast<std::uint64_t>(to);
        CHECK_FALSE(OfferOf(Other(), unread, one, other).same);
        CHECK(Connected(Other(), unread, one, other, {}).error().code == ErrorCode::CannotConnect);
    }
}

TEST_CASE("one of several in the same state starts as the one they all follow, where that can be told") {
    // The third leads, by way of the second; what the first says itself is not asked about.
    const auto startOf = [](const std::string& ofThird, const std::uint64_t id) {
        const Scene scene = SceneOf({{1, "lamps", kOf2, R"("first": true)"}, {2, "lamps", R"("state": {"of": 3})"}, {3, "lamps", "", ofThird},
                                     {4, "lamps", "", R"("first": true)"}, {5, "lamps", R"("state": {"of": 99})"}});
        const auto start = SharedStartOf(Other(), scene, id);
        return start ? std::to_string(start->leader) + (start->isOn ? " on" : " off") : "none";
    };
    for (const std::uint64_t id : {1, 2, 3}) {
        CHECK(startOf("", id) == "3 off");
        CHECK(startOf(R"("first": false)", id) == "3 off");
        CHECK(startOf(R"("first": true)", id) == "3 on");
        CHECK(startOf(R"("first": "yes")", id) == "none");
    }
    CHECK(startOf("", 4) == "none"); // alone
    CHECK(startOf("", 5) == "none"); // to one that is not there
}

TEST_CASE("once they are the same, what turned one with another goes in the whole group, and nothing else does") {
    const Scene scene = SceneOf({{1, "lamps", R"("on": {"lit": [{"target": 2, "action": "light"}, {"target": 5, "action": "raise"}, {"target": 3, "action": "flip"}],
                                                       "dark": [{"target": 1, "action": "light"}]})"},
                                 {2, "lamps", R"("on": {"dark": [{"target": 1, "action": "put_out"}], "lit": [{"target": 1, "action": "blink"}]})"},
                                 {3, "lamps", R"("state": {"of": 2}, "on": {"lit": [{"target": 1, "action": "light"}]})"},
                                 {4, "lamps", R"("on": {"lit": [{"target": 1, "action": "light"}]})"}, {5, "gates"}});
    const Linked linked = Same(scene, 1, 2);
    CHECK(Said(linked.scene) == "1 state>2, 1 lit[0]>5 raise, 1 dark[0]>1 light, 2 lit[0]>1 blink, 3 state>2, 4 lit[0]>1 light");
    CHECK(linked.note.gone == 4);
    CHECK(linked.scene.Find(3)->Text().find("\"on\"") == std::string::npos); // nothing is left to say there
    CHECK(linked.scene.Find(4) == scene.Find(4));
    CHECK(linked.scene.Find(5) == scene.Find(5));
}

TEST_CASE("used, a thing goes on doing what it did, unless what is new takes its place") {
    const Scene scene = SceneOf({{1, "lamps"}, {2, "lamps"}, {3, "bells"}, {4, "gongs"}, {5, "gates"}});
    // Its own and the new one.
    Linked linked = When(scene, 3, "used", 5, "raise");
    CHECK(Said(linked.scene) == "3 used[0]>3 ring, 3 used[1]>5 raise");
    for (const std::uint64_t other : {1, 2, 4, 5}) CHECK(linked.scene.Find(other) == scene.Find(other));
    CHECK_FALSE(linked.note.usualGone.has_value());
    // The new one gone again, it is as it was before.
    linked = Cut(linked.scene, 3, "on.used[1]");
    CHECK(linked.scene.Find(3)->Text() == R"({"id":3,"set":"bells","data":{}})");
    CHECK(linked.note.usualBack.empty()); // it never stopped
    // Only one can need someone.
    linked = When(scene, 3, "used", 4, "strike");
    CHECK(Said(linked.scene) == "3 used[0]>4 strike");
    CHECK(linked.note.usualGone == LinkNote::Usual{3, "ring"});
    linked = Cut(linked.scene, 3, "on.used[0]");
    CHECK(Said(linked.scene).empty());
    CHECK(linked.note.usualBack == std::vector<LinkNote::Usual>{{3, "ring"}});
    // Another event has nothing of its own.
    CHECK(Said(When(scene, 1, "lit", 5, "raise").scene) == "1 lit[0]>5 raise");
    CHECK(Said(When(scene, 5, "raised", 1, "light").scene) == "5 raised[0]>1 light");
    CHECK(Cut(When(scene, 1, "lit", 5, "raise").scene, 1, "on.lit[0]").note.usualBack.empty());
    // Neither has one that is not used, though that is written.
    const Scene unused = SceneOf({{1, "lamps"}, {5, "gates", R"("on": {"used": [{"target": 1, "action": "light"}]})"}});
    CHECK(Cut(unused, 5, "on.used[0]").note.usualBack.empty());

    // What is written is what its author meant: also that it does nothing.
    const Scene still = SceneOf({{1, "lamps", R"("on": {"used": []})"}, {5, "gates"}});
    CHECK(LinksOf(still).empty());
    CHECK(CanRead(*still.Find(1)));
    linked = When(still, 1, "used", 5, "raise");
    CHECK(Said(linked.scene) == "1 used[0]>5 raise");
    CHECK_FALSE(linked.note.usualGone.has_value());
    // The thing's own taken out, the rest stays.
    const Scene both = When(scene, 3, "used", 5, "raise").scene;
    CHECK(Said(Cut(both, 3, "on.used[0]").scene) == "3 used[0]>5 raise");
}

TEST_CASE("a link in the place of another changes nothing but that one") {
    const auto instead = [](const Scene& scene, const std::string& at, const std::uint64_t from, const std::uint64_t to, const std::optional<LinkAct>& act) {
        const std::vector<Link> links = LinksOf(scene);
        const auto old = std::ranges::find_if(links, [&](const Link& one) { return std::to_string(one.from) + " " + one.At() == at; });
        REQUIRE(old != links.end());
        CHECK(OfferOf(Other(), scene, from, to, &*old).Has(act));
        Linked linked = Need(Connected(Other(), scene, from, to, act, &*old));
        const std::vector<Link> now = LinksOf(linked.scene);
        CHECK(std::ranges::find(now, linked.note.made.value()) != now.end());
        return linked;
    };
    // Where it was, among those of its event. What the author took from a used thing does not come back.
    const Scene scene = SceneOf({{1, "lamps", R"("on": {"used": [{"target": 5, "action": "raise"}, {"target": 2, "action": "blink"}]})"}, {2, "lamps"}, {3, "bells"},
                                 {4, "gongs"}, {5, "gates"}, {6, "gates"}, {7, "lamps", R"("state": {"of": 2})"}, {8, "lamps"}});
    Linked linked = instead(scene, "1 on.used[0]", 1, 6, LinkAct{"used", "raise"});
    CHECK(Said(linked.scene) == "1 used[0]>6 raise, 1 used[1]>2 blink, 7 state>2");
    CHECK(linked.note.usualBack.empty());
    for (const std::uint64_t other : {2, 3, 4, 5, 6, 7, 8}) CHECK(linked.scene.Find(other) == scene.Find(other));
    // To another event; from another thing, which goes on doing what it did; into the other kind of link and out of it.
    CHECK(Said(instead(scene, "1 on.used[0]", 1, 5, LinkAct{"lit", "raise"}).scene) == "1 used[0]>2 blink, 1 lit[0]>5 raise, 7 state>2");
    CHECK(Said(instead(scene, "1 on.used[0]", 3, 5, LinkAct{"used", "raise"}).scene) ==
          "1 used[0]>2 blink, 3 used[0]>3 ring, 3 used[1]>5 raise, 7 state>2");
    CHECK(Said(instead(scene, "1 on.used[1]", 1, 2, {}).scene) == "1 state>2, 1 used[0]>5 raise, 7 state>2");
    CHECK(Said(instead(scene, "7 state", 7, 2, LinkAct{"dark", "put_out"}).scene) == "1 used[0]>5 raise, 1 used[1]>2 blink, 7 dark[0]>2 put_out");
    CHECK(Said(instead(scene, "7 state", 7, 8, {}).scene) == "1 used[0]>5 raise, 1 used[1]>2 blink, 7 state>8");
    // It is no hindrance to itself: only one can need someone, and that one is on its way.
    const Scene only = SceneOf({{3, "bells", R"("on": {"used": [{"target": 4, "action": "strike"}]})"}, {4, "gongs"}, {9, "gongs"}, {5, "gates"}});
    CHECK_FALSE(OfferOf(Other(), only, 3, 9).Any());
    CHECK(Said(instead(only, "3 on.used[0]", 3, 9, LinkAct{"used", "strike"}).scene) == "3 used[0]>9 strike");
    CHECK(Said(instead(only, "3 on.used[0]", 3, 5, LinkAct{"used", "raise"}).scene) == "3 used[0]>5 raise");
    // Not one that is not there, nor to what it cannot be.
    const Link gone{.from = 1, .to = 5, .act = LinkAct{"lit", "raise"}};
    CHECK(Connected(Other(), scene, 1, 6, LinkAct{"used", "raise"}, &gone).error().code == ErrorCode::Unknown);
    const Link first = LinksOf(scene).front();
    CHECK(Connected(Other(), scene, 1, 6, {}, &first).error().code == ErrorCode::CannotConnect);
}

TEST_CASE("which link was made is said, also where one joins others") {
    const Scene scene = SceneOf({{1, "lamps", R"("state": {"of": 4})"}, {2, "lamps", R"("state": {"of": 4})"}, {3, "lamps"}, {4, "lamps"},
                                 {5, "lamps", R"("state": {"of": 6}, "on": {"lit": [{"target": 3, "action": "blink"}]})"}, {6, "lamps"}});
    const auto made = [&](const std::uint64_t from, const std::uint64_t to, const std::optional<LinkAct>& act) {
        const Linked linked = Need(Connected(Other(), scene, from, to, act));
        const std::vector<Link> now = LinksOf(linked.scene);
        CHECK(std::ranges::find(now, linked.note.made.value()) != now.end());
        return std::pair(linked.note.made->from, linked.note.made->to);
    };
    using Two = std::pair<std::uint64_t, std::uint64_t>;
    CHECK(made(3, 4, {}) == Two{3, 4});
    CHECK(made(4, 3, {}) == Two{3, 4});
    CHECK(made(3, 1, {}) == Two{3, 4});
    CHECK(made(1, 3, {}) == Two{3, 4});
    CHECK(made(5, 3, {}) == Two{3, 5}); // of only two, the end it was pulled at becomes the middle
    CHECK(made(1, 5, {}) == Two{1, 6});
    CHECK(made(5, 3, LinkAct{"lit", "flip"}) == Two{5, 3});
}

TEST_CASE("a link is broken when it is to nobody") {
    const Scene scene = SceneOf({{1, "lamps", R"("state": {"of": 1}, "on": {"lit": [{"target": 1, "action": "blink"}, {"target": 99, "action": "blink"}]})"},
                                 {2, "lamps", R"("state": {"of": 5})"}, {3, "lamps", kOf2}, {5, "gates"}, {6, "gates", kOf2}, {7, "lamps", R"("state": {"of": 99})"}});
    std::vector<std::string> broken;
    for (const Link& link : LinksOf(scene)) {
        if (IsBroken(Other(), scene, link)) broken.push_back(std::to_string(link.from) + " " + link.At());
    }
    CHECK(broken == std::vector<std::string>{"1 state", "1 on.lit[1]", "2 state", "6 state", "7 state"});
}

TEST_CASE("one link is taken out by what the game calls it, and the others stay as they were") {
    const Scene scene = SceneOf({{1, "lamps", R"("state": {"of": 2}, "on": {"lit": [{"target": 5, "action": "raise"}, {"target": 5, "action": "raise"}, {"target": 9, "action": "x"}]}, "note": 1.50)"},
                                 {2, "lamps"}, {5, "gates"}});
    CHECK(Said(Cut(scene, 1, "on.lit[1]").scene) == "1 state>2, 1 lit[0]>5 raise, 1 lit[1]>9 x");
    CHECK(Said(Cut(scene, 1, "on.lit[2]").scene) == "1 state>2, 1 lit[0]>5 raise, 1 lit[1]>5 raise"); // one to nothing, too
    const Scene cut = Cut(scene, 1, "state").scene;
    CHECK(Said(cut) == "1 lit[0]>5 raise, 1 lit[1]>5 raise, 1 lit[2]>9 x");
    CHECK(cut.Find(1)->Text().find("\"note\":1.50") != std::string::npos);
    CHECK(cut.Find(2) == scene.Find(2));
    for (const std::string at : {"on.lit[3]", "on.dark[0]", "on.lit", "data", ""}) {
        CAPTURE(at);
        CHECK(Disconnected(Other(), scene, 1, at).error().code == ErrorCode::Unknown);
    }
    CHECK(Disconnected(Other(), scene, 2, "state").error().code == ErrorCode::Unknown);
    CHECK(Disconnected(Other(), scene, 9, "state").error().code == ErrorCode::Unknown);
}

TEST_CASE("a thing goes with every link of it, and the rest are left to themselves") {
    const Scene scene = SceneOf({{1, "lamps", kOf2}, {2, "lamps", R"("on": {"lit": [{"target": 5, "action": "raise"}, {"target": 2, "action": "put_out"}]})"},
                                 {3, "lamps", kOf2}, {4, "gongs", R"("on": {"used": [{"target": 2, "action": "light"}]})"},
                                 {5, "gates", R"("on": {"raised": [{"target": 2, "action": "light"}, {"target": 1, "action": "light"}]})"},
                                 {6, "lamps", R"("on": ["lit"])"}});
    const Linked rest = Without(Other(), scene, 2);
    CHECK(Said(rest.scene) == "5 raised[0]>1 light");
    CHECK(rest.note.gone == 5); // its own to itself is not one between two
    CHECK(rest.note.usualBack == std::vector<LinkNote::Usual>{{4, "strike"}});
    CHECK(rest.scene.Find(2) == nullptr);
    CHECK(rest.scene.Find(6) == scene.Find(6));
    CHECK(Without(Other(), rest.scene, 1).note.gone == 1);
}

TEST_CASE("copied together they are connected as the originals are, and to nothing else") {
    const Scene scene = SceneOf({{1, "lamps", R"("state": {"of": 2}, "on": {"lit": [{"target": 5, "action": "raise"}, {"target": 1, "action": "put_out"}]})"},
                                 {2, "lamps", R"("on": {"used": []})"}, {3, "bells", R"("on": {"used": [{"target": 3, "action": "ring"}, {"target": 5, "action": "raise"}]})"},
                                 {5, "gates"}, {6, "lamps", R"("on": ["lit"])"},
                                 {11, "lamps"}, {12, "lamps"}, {13, "bells"}, {16, "lamps"}});
    using Pairs = std::vector<std::pair<std::uint64_t, std::uint64_t>>;
    const auto copied = [&](const Pairs& pairs) {
        const Scene all = WithCopiedLinks(Other(), scene, pairs);
        for (const std::uint64_t original : {1, 2, 3, 5, 6}) CHECK(all.Find(original) == scene.Find(original));
        Scene copies;
        for (const auto& [original, copy] : pairs) copies.objects.push_back(all.Find(copy));
        return copies;
    };
    const Scene two = copied({{1, 11}, {2, 12}});
    CHECK(Said(two) == "11 state>12, 11 lit[0]>11 put_out");
    CHECK(two.Find(12)->Text() == R"({"id":12,"set":"lamps","data":{},"on":{"used":[]}})"); // used, it does nothing either
    CHECK(Said(copied({{1, 11}})) == "11 lit[0]>11 put_out");
    CHECK(Said(copied({{3, 13}})).empty()); // rings as any bell does
    CHECK(Said(copied({{6, 16}})).empty());
    const Scene own = SceneOf({{1, "lamps", R"("state": {"of": 1})"}, {11, "lamps"}});
    CHECK(Said(WithCopiedLinks(Other(), own, Pairs{{1, 11}})) == "1 state>1"); // it was to nobody
    // A second time gives the same.
    const Scene once = WithCopiedLinks(Other(), scene, Pairs{{1, 11}});
    CHECK(Said(WithCopiedLinks(Other(), once, Pairs{{1, 11}, {2, 12}})) == Said(WithCopiedLinks(Other(), scene, Pairs{{1, 11}, {2, 12}})));
}

#ifdef GYO_EDITOR_GAME_DESCRIPTION
namespace {

// contract/links.json: every object's links after what the editor did, or as they were when it did nothing.
std::string LinksText(const Scene& scene) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    for (const auto& object : scene.objects) {
        const auto root = *object->Root().AsObject();
        if (!root.Find("state") && !root.Find("on")) continue;
        writer.Key(std::to_string(object->Id()));
        writer.BeginObject();
        for (const std::string_view member : {"state", "on"}) {
            if (const auto value = root.Find(member)) {
                writer.Key(member);
                Json::WriteValue(writer, *value);
            }
        }
        writer.EndObject();
    }
    writer.EndObject();
    REQUIRE(writer.Finish().has_value());
    return text;
}

Scene Did(const Description& description, const Scene& scene, const Json::ArrayView& step) {
    std::vector<std::string> words;
    for (const Json::Value word : step) words.push_back(word.AsString() ? std::string(*word.AsString()) : std::to_string(*word.AsUint64()));
    REQUIRE(words.size() >= 2);
    const std::uint64_t first = std::stoull(words[1]);
    if (words[0] == "remove") return Without(description, scene, first).scene;
    if (words[0] == "disconnect") return Need(Disconnected(description, scene, first, words.at(2))).scene;
    REQUIRE(words[0] == "connect");
    const auto act = words.size() > 3 ? std::optional(LinkAct{words[3], words.at(4)}) : std::nullopt;
    return Need(Connected(description, scene, first, std::stoull(words.at(2)), act)).scene;
}

} // namespace

TEST_CASE("the links the editor makes are those of the contract's examples, which the game reads") {
    const Description description = Need(ParseDescription(ReadFile(GYO_EDITOR_GAME_DESCRIPTION)));
    const auto document = Need(Json::Parse(ReadFile(kContract / "links.json")));
    const auto root = *document.Root().AsObject();
    const auto objects = *root.Find("objects")->AsArray();
    const auto cases = *root.Find("cases")->AsArray();
    int tried = 0;
    for (const Json::Value value : cases) {
        const auto one = *value.AsObject();
        const std::string name(*one.Find("name")->AsString());
        CAPTURE(name);
        Scene scene;
        const auto had = one.Find("had"); // links written by hand before
        for (const Json::Value object : objects) {
            std::string text = detail::TextOf(object);
            const auto its = had ? had->AsObject()->Find(std::to_string(*object.AsObject()->Find("id")->AsUint64())) : std::nullopt;
            if (its) text = text.substr(0, text.size() - 1) + "," + detail::TextOf(*its).substr(1);
            scene.objects.push_back(Need(SceneObject::Read(std::move(text), "")));
        }
        const auto steps = *one.Find("does")->AsArray();
        for (const Json::Value step : steps) scene = Did(description, scene, *step.AsArray());
        CHECK(LinksText(scene) == detail::TextOf(*one.Find("links")));
        ++tried;
    }
    CHECK(tried > 0);
}
#endif

TEST_CASE("a change of links is one step, and all of it goes back; a copy has its own links and not the original's others") {
    const auto root = MakeTown("links-level");
    WriteFile(ContentFolder(root) / kPath, R"({"version": 1, "objects": [
        {"id": 801, "set": "chests", "data": {"at": [2, 1, 3], "yaw": 0, "size": [1, 0.6, 0.6], "color": [1, 1, 1], "slots": 12, "table": "crate"}},
        {"id": 802, "set": "chests", "data": {"at": [2, 1, 5], "yaw": 0, "size": [1, 0.6, 0.6], "color": [1, 1, 1], "slots": 12, "table": "crate"}},
        {"id": 1, "set": "doors", "data": {"hinge": [2, 1, 9], "yaw": 0, "width": 1, "height": 2.1, "thickness": 0.1, "swing": 1, "open": false, "color": [1, 1, 1]}},
        {"id": 2, "set": "doors", "data": {"hinge": [4, 1, 9], "yaw": 0, "width": 1, "height": 2.1, "thickness": 0.1, "swing": 1, "open": false, "color": [1, 1, 1]}}]})");
    Session session = Need(OpenSession(ProjectFolder(root), "town", Utf8(root / "user"), &data::PlanSave));
    Level& level = session.level;
    const std::string before = Need(level.Written()).text;
    std::vector<std::string> steps{before};
    const auto step = [&](const bool done) {
        REQUIRE(done);
        steps.push_back(Need(level.Written()).text);
    };
    step(level.Connect(1, 2, {}).has_value());
    step(level.Connect(801, 1, LinkAct{"used", "open"}).has_value());
    CHECK(Said(level.Objects()) == "801 used[0]>801 search, 801 used[1]>1 open, 1 state>2");
    step(level.Copy(801, {{2, 1, 12}, 0.0}).has_value());
    CHECK(Said(level.Objects()) == "801 used[0]>801 search, 801 used[1]>1 open, 1 state>2");
    level.BeginDrag();
    const auto first = Need(level.Copy(801, {{4, 1, 12}, 0.0}));
    const auto second = Need(level.Copy(1, {{2, 1, 14}, 0.0}));
    level.LinkCopies(std::vector<std::pair<std::uint64_t, std::uint64_t>>{{801, first}, {1, second}});
    level.EndDrag();
    step(true);
    CHECK(Said(level.Objects()).ends_with(std::to_string(first) + " used[0]>" + std::to_string(first) + " search, " + std::to_string(first) +
                                         " used[1]>" + std::to_string(second) + " open"));
    step(level.Disconnect(1, "state").has_value());
    const LinkNote note = Need(level.Remove(1));
    CHECK(note.gone == 1);
    step(true);
    for (std::size_t at = steps.size(); at-- > 0;) {
        CHECK(Need(level.Written()).text == steps[at]);
        CHECK(level.Undo() == (at > 0));
    }
}

TEST_CASE("the command line connects, takes a link out, and says what went with it") {
    const auto root = MakeTown("links-command");
    WriteFile(ContentFolder(root) / kPath, R"({"version": 1, "objects": [
        {"id": 801, "set": "chests", "data": {"at": [2, 1, 3], "yaw": 0, "size": [1, 0.6, 0.6], "color": [1, 1, 1], "slots": 12, "table": "crate"}},
        {"id": 301, "set": "merchants", "data": {"at": [2, 1, 5], "yaw": 0, "size": [1, 0.6, 0.6], "color": [1, 1, 1], "merchant": "outfitter"}},
        {"id": 1, "set": "doors", "data": {"hinge": [2, 1, 9], "yaw": 0, "width": 1, "height": 2.1, "thickness": 0.1, "swing": 1, "open": false, "color": [1, 1, 1]}},
        {"id": 2, "set": "doors", "data": {"hinge": [4, 1, 9], "yaw": 0, "width": 1, "height": 2.1, "thickness": 0.1, "swing": 1, "open": false, "color": [1, 1, 1]}},
        {"id": 802, "set": "chests", "data": {"at": [2, 1, 12], "yaw": 0, "size": [1, 0.6, 0.6], "color": [1, 1, 1], "slots": 12, "table": "crate"}, "on": ["open"]}]})");
    std::string said;
    // Without a build of the game what is changed is a draft (5).
    const auto run = [&](const std::string& operation, const std::vector<std::string>& more) {
        std::vector<std::string> words{operation, ProjectFolder(root), "town"};
        words.insert(words.end(), more.begin(), more.end());
        std::ostringstream out;
        const int status = RunCommand(words, Utf8(root / "user"), &data::PlanSave, out, out);
        said = out.str();
        return status;
    };
    const auto says = [&](const std::string& text) { return said.find(text) != std::string::npos; };
    CHECK(run("level.connect", {"1", "2"}) == 5);
    CHECK(says("connected 1 to 2\n"));
    const auto all = [&] {
        std::string things;
        for (const std::string id : {"1", "2", "301", "801", "802"}) {
            CHECK(run("level.get", {id}) == 0);
            things += said;
        }
        return things;
    };
    // Refused, nothing is another than before.
    const std::string before = all();
    CHECK(run("level.connect", {"1", "2"}) == 4);
    CHECK(says("they are in the same state already"));
    CHECK(run("level.connect", {"802", "1", "--event", "used", "--action", "open"}) == 4);
    CHECK(says("are not written as the game reads them"));
    CHECK(run("level.disconnect", {"802", "on.used[0]"}) == 4);
    CHECK(says("are not written as the game reads them"));
    CHECK(all() == before);
    CHECK(run("level.connect", {"801", "301", "--event", "used", "--action", "talk"}) == 5);
    CHECK(says("connected 801 to 301\nused, 801 no longer does search\n"));
    CHECK(run("level.connect", {"801", "1", "--event", "used"}) == 4);
    CHECK(says("an event and an action go together"));
    CHECK(run("level.connect", {"801", "1", "--event", "opened", "--action", "open"}) == 4);
    CHECK(run("level.connect", {"801", "7"}) == 4);
    CHECK(run("level.connect", {"801"}) == 2);
    CHECK(run("level.disconnect", {"801", "on.used[1]"}) == 4);
    CHECK(run("level.disconnect", {"801", "on.used[0]"}) == 5);
    CHECK(says("disconnected 801 on.used[0]\nused, 801 does search again\n"));
    CHECK(run("level.remove", {"2"}) == 5);
    CHECK(says("removed 2\nlinks that went: 1\n"));
    CHECK(run("level.get", {"1"}) == 0);
    CHECK_FALSE(says("state"));
}
