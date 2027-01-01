// The points a thing goes to (tools-patrol declaration, R-1, R-3 to R-6): by the description alone, for a game with other
// words than ours; and the examples of contract/routes.json, which the game's tests read with the game's own reader.
#include "editor/data/SaveAll.hpp"
#include "editor/foundation/JsonRead.hpp"
#include "editor/level/Operations.hpp"
#include "editor/level/Routes.hpp"

#include "RoutesExample.hpp"

#include <algorithm>
#include <map>
#include <numbers>
#include <variant>
#include <vector>

using namespace editor;
using namespace editor::level;
using namespace editor_tests;
namespace Json = GYO::Engine::Json;

namespace {

using Object = std::shared_ptr<const SceneObject>;

constexpr double kQuarter = std::numbers::pi / 2;
const std::string kTrip = R"("trip": {"stops": [{"where": [3, 1, 3]}, {"where": [3, 1, 6]}], "turns": "back"})";

// As a scene has it that is open.
Object Read(const std::string& text) { return Need(SceneObject::Read(detail::TextOf(Need(Json::Parse(text)).Root()), "")); }

Session Harbor(const std::string& name, const std::vector<std::string>& ferries) {
    const auto root = MakeHarbor(name, ferries);
    return Need(OpenSession(ProjectFolder(root), "town", Utf8(root / "user"), &data::PlanSave));
}

std::string MoreOf(const Level& level) { return editor_tests::MoreOf(level.Objects().Find(701)->Text()); }

} // namespace

#ifdef GYO_EDITOR_GAME_DESCRIPTION
TEST_CASE("the routes the editor makes are those of the contract's examples, which the game reads") {
    Project project;
    project.description = Need(ParseDescription(ReadFile(GYO_EDITOR_GAME_DESCRIPTION)));
    const auto document = Need(Json::Parse(ReadFile(kContract / "routes.json")));
    std::map<std::string, Object, std::less<>> examples;
    const auto root = *document.Root().AsObject();
    const Json::ArrayView cases = *root.Find("cases")->AsArray();
    for (const Json::Value value : cases) {
        const auto one = *value.AsObject();
        examples[std::string(*one.Find("name")->AsString())] = Read(detail::TextOf(*one.Find("object")));
    }
    const auto example = [&](const std::string_view name) {
        const auto found = examples.find(name);
        REQUIRE(found != examples.end());
        return found->second;
    };
    const auto after = [&](Object object, const std::vector<RouteEdit>& edits, const Scene& scene = {}) {
        for (const RouteEdit& edit : edits) object = Need(WithRoute(project, scene, *object, edit));
        return Plain(object->Text());
    };
    const Three a{17, 0, 8};
    const Three b{16, 0, 6};
    const Three c{14, 0, 7};
    const Object placed = example("as it is placed: no box touched, no route");
    const Object begun = example("a route begun: one point");
    const Object back = example("a route back the way it came");
    const Object round = example("a route round again");
    const Object off = example("a route that is off is kept");
    const Object guard = example("stands guard");
    const Object rests = example("a route with its own rests");

    CHECK(after(placed, {AddPoint{0, a}}) == begun->Text());
    CHECK(after(guard, {AddPoint{0, a}}) == example("a route begun on one that stood guard: on, and written")->Text());
    CHECK(after(begun, {AddPoint{1, b}, AddPoint{2, c}}) == back->Text());
    CHECK(after(begun, {AddPoint{1, c}, AddPoint{1, b}}) == back->Text()); // between two
    CHECK(after(placed, {AddPoint{0, c}, AddPoint{0, a}, AddPoint{1, b}}) == back->Text());
    CHECK(after(begun, {AddPoint{1, b}, AddPoint{2, a}, MovePoint{2, c}}) == back->Text());
    CHECK(after(off, {MovePoint{1, a}, MovePoint{1, b}}) == off->Text()); // it stays off
    CHECK(after(back, {GoRound{}}) == round->Text());
    CHECK(after(back, {TakePoint{2}, TakePoint{1}}) == begun->Text());
    CHECK(after(back, {TakePoint{1}, AddPoint{1, b}}) == back->Text());
    CHECK(after(begun, {TakePoint{0}}) == placed->Text());
    CHECK(after(rests, {TakeRoute{}}) == placed->Text());
    CHECK(after(off, {TakeRoute{}}) == guard->Text());
    std::string other = rests->Text();
    const Scene scene{{placed, Read(other.replace(other.find("703"), 3, "704"))}};
    CHECK(after(placed, {LikeRoute{704}}, scene) == rests->Text());

    CHECK(RouteOf(project, *guard)->isOn == false);
    CHECK(RouteOf(project, *example("every box on, and written"))->isOn);
    CHECK(RouteOf(project, *placed)->isOn);
    CHECK(RouteOf(project, *round)->loops);
    CHECK_FALSE(RouteOf(project, *back)->loops);
}
#endif

TEST_CASE("a route is what the description says it is, in another game's words, and one step each") {
    const std::string untouched = Ferry(702, "[1, 1, 9]", R"("sails": false, "later": 1e2)");
    Session session = Harbor("routes-edits", {Ferry(701, "[1, 1, 3]", R"("sails": false)"), untouched, Ferry(703, "[1, 1, 12]", kTrip + R"(, "sails": false)")});
    Level& level = session.level;
    const std::string before = Need(level.Written()).text;
    const auto change = [&](const RouteEdit& edit) { return level.ChangeRoute(701, edit).has_value(); };
    const std::string stops = R"("trip":{"stops":[{"where":[3,1,3]}],"turns":"back"})";
    CHECK(change(AddPoint{0, {3, 1, 3}}));
    CHECK(MoreOf(level) == R"("sails":true,)" + stops);
    CHECK(level.Undo()); // the yes with it
    CHECK(Need(level.Written()).text == before);
    CHECK(level.Redo());

    // As many as the description allows.
    for (std::size_t i = 1; i < 4; ++i) CHECK(change(AddPoint{i, {3, 1, 3.0 + static_cast<double>(i)}}));
    CHECK_FALSE(change(AddPoint{2, {5, 1, 5}}));
    CHECK(RouteOf(level.Game(), *level.Objects().Find(701))->points.size() == 4);
    CHECK_FALSE(change(MovePoint{4, {5, 1, 5}}));
    CHECK_FALSE(change(TakePoint{4}));
    CHECK_FALSE(change(MovePoint{0, {1e7, 1, 5}}));
    // What changes nothing is no step.
    const std::uint64_t step = level.StepNumber();
    CHECK(change(MovePoint{0, {3, 1, 3}}));
    CHECK(level.StepNumber() == step);
    CHECK(change(GoRound{}));
    CHECK(MoreOf(level).find(R"("turns":"round")") != std::string::npos);
    for (int i = 0; i < 4; ++i) CHECK(change(TakePoint{0}));
    CHECK(MoreOf(level) == R"("sails":true)");
    CHECK_FALSE(change(GoRound{}));

    // Another's, though that one is off.
    CHECK_FALSE(change(LikeRoute{702}));
    CHECK(change(LikeRoute{703}));
    CHECK(MoreOf(level) == R"("sails":true,"trip":{"stops":[{"where":[3,1,3]},{"where":[3,1,6]}],"turns":"back"})");
    CHECK(level.Objects().Find(702)->Text() == Read(untouched)->Text());
    CHECK_FALSE(level.ChangeRoute(999, TakeRoute{}).has_value());
}

TEST_CASE("a route goes along however its thing is moved, turns with others about a point, and not when it only turns itself") {
    Session session = Harbor("routes-moved", {Ferry(701, "[1, 1, 3]", kTrip)});
    Level& level = session.level;
    const std::string before = MoreOf(level);
    const auto points = [&](const std::uint64_t id = 701) { return RouteOf(level.Game(), *level.Objects().Find(id))->points; };
    using Points = std::vector<Three>;
    const Points moved{{4, 1, 4}, {4, 1, 7}};
    const auto isMoved = [&] {
        const bool is = points() == moved;
        CHECK(level.Undo());
        CHECK(MoreOf(level) == before);
        return is;
    };
    CHECK(level.Move(701, {{2, 1, 4}, {}}).has_value());
    CHECK(isMoved());
    CHECK(level.Set(701, "at", "[2, 1, 4]").has_value());
    CHECK(isMoved());
    // The command line's; with a direction it is moved, not turned.
    CHECK(Need(Operations().CallText(session, op::kMove, R"({"id": 701, "x": 2, "y": 1, "z": 4, "yaw": 1})")).has_value());
    CHECK(isMoved());
    CHECK(level.Move(701, {{1, 1, 3}, kQuarter}).has_value());
    CHECK(MoreOf(level) == before);
    CHECK(level.Undo());
    // About a point beside it, and about where it stands: as a yaw turns, +Z to +X.
    CHECK(level.Move(701, {{2, 1, 4}, kQuarter}, kQuarter).has_value());
    CHECK(points() == Points{{2, 1, 2}, {5, 1, 2}});
    CHECK(level.Undo());
    CHECK(level.Move(701, {{1, 1, 3}, kQuarter}, kQuarter).has_value());
    CHECK(points() == Points{{1, 1, 1}, {4, 1, 1}});
    CHECK(level.Undo());

    const auto copy = Need(level.Copy(701, {{2, 1, 4}, {}}));
    CHECK(points(copy) == moved);
    CHECK(MoreOf(level) == before);
    // A place that is given back is not written anew.
    CHECK(Need(level.PutAt(*level.Objects().Find(701), {{1, 1, 3}, 0}))->Text() == level.Objects().Find(701)->Text());
}

TEST_CASE("a point in a wall, off the map or over nothing is said at the point, and is no error") {
    const Session session = Harbor("routes-points", {Ferry(701, "[1, 1, 3]", R"("trip": {"stops": [{"where": [6.5, 1, 3]}, {"where": [20, 1, 3]}, {"where": [3, 2, 3]}, {"where": [3, 1, 3]}], "turns": "back"})")});
    std::map<std::string, std::string> said;
    for (const Problem& problem : session.level.Check()) {
        if (!problem.member.starts_with("trip")) continue;
        CHECK(problem.severity == Severity::Warning);
        CHECK(problem.object == 701);
        said[problem.member] = std::get<Phrase>(problem.message).word;
    }
    CHECK(said == std::map<std::string, std::string>{{"trip.stops[0].where", "level.in_wall"}, {"trip.stops[1].where", "level.off_map"}, {"trip.stops[2].where", "level.in_air"}});
}

TEST_CASE("one that has no route is left alone: another kind, one whose record has none, and what cannot be read as one") {
    const std::string wrong = R"("trip": {"stops": [{"where": [3, 1]}], "turns": "back"})";
    const Session session = Harbor("routes-none", {Ferry(701, "[1, 1, 3]", {}, "raft"), Ferry(702, "[1, 1, 6]", wrong), Ferry(703, "[1, 1, 9]", R"("trip": 5)"), Ferry(704, "[1, 1, 12]"),
                                                   R"({"id": 1, "set": "doors", "data": {"hinge": [2, 1, 9], "yaw": 0, "width": 1, "height": 2.1, "thickness": 0.1, "swing": 1, "open": false, "color": [1, 1, 1]}})"});
    // The records are read by who has them open: here only what the boats say of themselves.
    Project project = session.level.Game();
    const auto slow = Need(Json::Parse(R"({"rig": {"sails": true, "reach": 1.5}})"));
    const auto raft = Need(Json::Parse("{}"));
    project.recordAt = [&](const std::string&, bool, const std::string_view value) { return std::optional(*(value == "raft" ? raft : slow).Root().AsObject()); };
    const Scene& scene = session.level.Objects();
    for (const std::uint64_t id : {701, 702, 703, 1}) {
        CAPTURE(id);
        CHECK_FALSE(RouteOf(project, *scene.Find(id)).has_value());
        CHECK_FALSE(WithRoute(project, scene, *scene.Find(id), AddPoint{0, {3, 1, 3}}).has_value());
        const std::string& text = scene.Find(id)->Text();
        CHECK(Need(WithPointsMoved(project, *scene.Find(id), text, {0, 0, 0}, {1, 0, 0}, 1)) == text);
    }
    const auto route = RouteOf(project, *scene.Find(704));
    REQUIRE(route.has_value());
    CHECK(route->isOn);
    CHECK(route->points.empty());
    CHECK(route->radius == 1.5);
}

TEST_CASE("a route whose points are in the thing itself has beside them what the thing has") {
    Project project;
    project.description = Need(ParseDescription(R"({"schema": "gyo.game_description", "version": 1, "product": "other", "title": "Other", "content": "c", "maps": "m.json",
        "player": {"file": "p.json", "height": "h", "radius": "r"}, "lists": {}, "placeable": [{"kind": "carts", "label": {"ja": "j", "en": "e"}, "first_id": 1, "at": "at", "yaw": "yaw",
        "box": {"size": [1, 1, 1], "pivot": [0.5, 0, 0.5], "color": [1, 1, 1]}, "against_wall": false, "fields": [
        {"name": "at", "type": "position", "label": {"ja": "j", "en": "e"}}, {"name": "yaw", "type": "angle", "label": {"ja": "j", "en": "e"}},
        {"name": "goes", "type": "boolean", "label": {"ja": "j", "en": "e"}, "optional": true},
        {"name": "stops", "type": "list", "label": {"ja": "j", "en": "e"}, "optional": true, "of": {"type": "group", "label": {"ja": "j", "en": "e"}, "fields": [{"name": "at", "type": "position", "label": {"ja": "j", "en": "e"}}]}},
        {"name": "end", "type": "choice", "label": {"ja": "j", "en": "e"}, "choices": [{"value": "again", "label": {"ja": "j", "en": "e"}}, {"value": "home", "label": {"ja": "j", "en": "e"}}]},
        {"name": "far", "type": "number", "label": {"ja": "j", "en": "e"}}],
        "route": {"points": "stops", "loop": "end", "loop_value": "again", "on": "goes", "radius": "far"}}]})"));
    const auto cart = [](const std::string& more) { return Read(R"({"id": 1, "set": "carts", "data": {"at": [1, 1, 3], "yaw": 0, "end": "home", "far": 4)" + more + "}}"); };
    const Object bare = cart("");
    CHECK_FALSE(RouteOf(project, *bare)->isOn); // it does not say what it is unwritten
    CHECK(RouteOf(project, *bare)->radius == 4.0);
    const Object begun = Need(WithRoute(project, {}, *bare, AddPoint{0, {2, 1, 3}}));
    CHECK(Plain(begun->Text()) == cart(R"(, "goes": true, "stops": [{"at": [2, 1, 3]}])")->Text());
    const Object round = Need(WithRoute(project, {}, *begun, GoRound{}));
    CHECK(RouteOf(project, *round)->loops);
    CHECK(Need(WithRoute(project, {}, *begun, TakePoint{0}))->Text() == cart(R"(, "goes": true)")->Text());
    const Scene scene{{round}};
    const Object like = Need(WithRoute(project, scene, *bare, LikeRoute{1}));
    CHECK(RouteOf(project, *like)->loops);
    CHECK(RouteOf(project, *like)->points == std::vector<Three>{{2, 1, 3}});
}

TEST_CASE("a route names fields that are there and can be it; with one of a type the editor does not know the kind has none") {
    const auto with = [](const std::string& from, const std::string& to) {
        const std::string whole = R"({"schema": "gyo.game_description", "version": 1, "product": "other", "title": "Other", "content": "c", "maps": "m.json",
            "player": {"file": "p.json", "height": "h", "radius": "r"}, "lists": {)" + kBoatList + R"(}, "placeable": [)" + kFerryKind + "], " + kBoatRecords + "}";
        std::string text = whole;
        REQUIRE(text.find(from) != std::string::npos);
        return ParseDescription(text.replace(text.rfind(from), from.size(), to));
    };
    const auto plain = Need(with("ferries", "ferries"));
    REQUIRE(plain.kinds.front().route.has_value());
    CHECK(plain.kinds.front().route->at == "where");
    CHECK(plain.kinds.front().route->most == 4);
    CHECK_FALSE(with(R"("points": "trip.stops")", R"("points": "trip.gone")").has_value());
    CHECK_FALSE(with(R"("points": "trip.stops")", R"("points": "trip.waits")").has_value());
    CHECK_FALSE(with(R"("name": "where", "type": "position")", R"("name": "where", "type": "boolean")").has_value());
    CHECK_FALSE(with(R"("loop": "trip.turns")", R"("loop": "trip.waits")").has_value());
    CHECK_FALSE(with(R"("loop_value": "round")", R"("loop_value": "sideways")").has_value());
    CHECK_FALSE(with(R"("on": "sails")", R"("on": "boat.rig.sails")").has_value());
    CHECK_FALSE(with(R"("radius": "boat.rig.reach")", R"("radius": "sails")").has_value());
    const auto newer = Need(with(R"("name": "turns", "type": "choice")", R"("name": "turns", "type": "wheel")"));
    CHECK_FALSE(newer.kinds.front().route.has_value());
}
