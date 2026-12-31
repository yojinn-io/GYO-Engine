#include "editor/level/Routes.hpp"

#include "editor/foundation/JsonRead.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace editor::level {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
using Object = std::shared_ptr<const SceneObject>;

Error CannotPlace(std::string message, std::string detail) {
    return Error::Make(ErrorCode::CannotPlace, std::move(message), std::move(detail));
}

// What the points are in, with all that is written beside them; themselves when that is the thing.
std::string WholeOf(const RouteFields& route) { return route.points.substr(0, route.points.rfind('.')); }

// Whether all on the way there may be in the data.
bool MayHave(const Kind& kind, const Json::ObjectView& data, const std::string_view path, const RecordAt& recordAt) {
    const std::vector<Field>* fields = &kind.fields;
    std::optional<Json::ObjectView> in = data;
    const auto steps = detail::StepsOf(path);
    for (const detail::PathStep& step : *steps) {
        const auto name = std::get<std::string_view>(step);
        const Field& field = *std::ranges::find(*fields, name, &Field::name); // the description was read with it
        if (in && !MayBeIn(field, *in, recordAt)) return false;
        const auto value = in ? in->Find(name) : std::nullopt;
        in.reset();
        if (value && value->AsObject()) in = *value->AsObject();
        fields = &field.fields;
    }
    return true;
}

// Of a yes or no, by what is written, and by the description where nothing is.
bool IsYes(const Field& field, const std::optional<Json::Value>& value) {
    if (!value) return field.unwritten.value_or(false);
    const auto yes = value->AsBool();
    return yes && *yes;
}

std::optional<Json::Value> ValueIn(const SceneObject& object, const std::string_view path) {
    return FindValue(*object.Root().AsObject()->Find("data"), path);
}

const Field& FieldOf(const Kind& kind, const SceneObject& object, const std::string_view path) {
    return *FindField(kind.fields, *object.Root().AsObject()->Find("data"), path);
}

// The changes of one edit, each a member of the data; the first that cannot be made is the answer.
class Change final {
public:
    Change(const Project& project, const Kind& kind, const SceneObject& object) : project_(project), kind_(kind), object_(object), text_(object.Text()) {}

    // value: none takes it out.
    void Write(const std::string& member, const std::optional<std::string_view> value) {
        if (failed_) return;
        auto changed = detail::WithMember(text_, "data." + member, value);
        if (changed) text_ = std::move(*changed);
        else failed_ = std::move(changed).error();
    }
    void WritePoints(const std::vector<std::string>& points) {
        std::string list = "[";
        for (const std::string& point : points) list += (list.size() > 1 ? "," : "") + point;
        Write(kind_.route->points, list + "]");
    }
    void WriteStart(const std::string& member) {
        const auto start = StartValue(FieldOf(kind_, object_, member), project_.lists, project_.recordAt);
        if (start) Write(member, *start);
        else if (!failed_) failed_ = CannotPlace("there is nothing it could begin with", member);
    }
    void TurnOn() {
        const std::string& on = kind_.route->on;
        if (!IsYes(FieldOf(kind_, object_, on), ValueIn(object_, on))) Write(on, "true");
    }
    void TakeOut(const std::string& member) {
        if (ValueIn(object_, member)) Write(member, std::nullopt);
    }
    void Fail(Error error) { failed_ = std::move(error); }

    [[nodiscard]] std::string NewPoint(const Three& at) {
        const auto point = StartValue(FieldOf(kind_, object_, kind_.route->points).fields.front(), project_.lists, project_.recordAt);
        auto placed = detail::WithMember(point.value_or("{}"), kind_.route->at, TextOfPlace(AsWritten(at)));
        if (placed) return std::move(*placed);
        Fail(std::move(placed).error());
        return {};
    }

    [[nodiscard]] Result<Object> End() && {
        if (failed_) return Base::Err(std::move(*failed_));
        return SceneObject::Read(std::move(text_), std::to_string(object_.Id()));
    }

private:
    const Project& project_;
    const Kind& kind_;
    const SceneObject& object_;
    std::string text_;
    std::optional<Error> failed_;
};

std::vector<std::string> PointTexts(const Kind& kind, const SceneObject& object) {
    std::vector<std::string> texts;
    const auto points = ValueIn(object, kind.route->points);
    if (!points) return texts;
    const Json::ArrayView list = *points->AsArray(); // RouteOf has read them
    for (const Json::Value point : list) texts.push_back(detail::TextOf(point));
    return texts;
}

} // namespace

std::optional<Route> RouteOf(const Project& project, const SceneObject& object) {
    const Kind* const kind = project.description.FindKind(object.Kind());
    if (kind == nullptr || !kind->route) return std::nullopt;
    const RouteFields& fields = *kind->route;
    const Json::ObjectView data = object.Data();
    for (const std::string* const path : {&fields.points, &fields.loop, &fields.on}) {
        if (!MayHave(*kind, data, *path, project.recordAt)) return std::nullopt;
    }
    Route route;
    const std::string whole = WholeOf(fields);
    if (const auto all = ValueIn(object, whole); whole != fields.points && all && !all->AsObject()) return std::nullopt;
    if (const auto points = ValueIn(object, fields.points)) {
        const auto list = points->AsArray();
        if (!list) return std::nullopt;
        for (const Json::Value point : *list) {
            const auto at = FindValue(point, fields.at);
            const auto place = at ? detail::ThreeNumbers(*at) : std::nullopt;
            if (!place) return std::nullopt;
            route.points.push_back(*place);
        }
    }
    const auto loop = ValueIn(object, fields.loop);
    route.loops = loop && loop->AsString() && *loop->AsString() == fields.loopValue;
    route.isOn = IsYes(FieldOf(*kind, object, fields.on), ValueIn(object, fields.on));
    if (const auto radius = ValueAlong(fields.radius, data, project.recordAt); radius && radius->AsDouble()) route.radius = *radius->AsDouble();
    return route;
}

std::string PlaceOfPoint(const RouteFields& route, const std::size_t index) { return detail::JoinPlace(route.points, index) + "." + route.at; }

Result<Object> WithRoute(const Project& project, const Scene& scene, const SceneObject& object, const RouteEdit& edit) {
    const Kind* const kind = project.description.FindKind(object.Kind());
    const auto now = RouteOf(project, object);
    if (!now) return Base::Err(Error::Make(ErrorCode::Unknown, "it has no route that can be changed", std::to_string(object.Id())));
    const RouteFields& fields = *kind->route;
    const std::string whole = WholeOf(fields);
    Change change(project, *kind, object);
    std::vector<std::string> points = PointTexts(*kind, object);
    const auto isReached = [&](const Three& at) {
        if (std::ranges::all_of(at, IsInReach)) return true;
        change.Fail(CannotPlace("no map is that large", TextOfPlace(at)));
        return false;
    };
    const auto isThere = [&](const std::size_t index, const std::size_t count) {
        if (index < count) return true;
        change.Fail(Error::Make(ErrorCode::Unknown, "the route has no such point", std::to_string(index)));
        return false;
    };
    const auto takeAll = [&] {
        change.TakeOut(whole);
        // Beside the points in the thing itself it is left behind.
        if (!fields.loop.starts_with(whole + ".")) change.TakeOut(fields.loop);
    };
    if (const auto* const add = std::get_if<AddPoint>(&edit); add != nullptr && isThere(add->index, points.size() + 1) && isReached(add->at)) {
        if (fields.most && points.size() >= *fields.most) return Base::Err(CannotPlace("the route has as many points as it can", std::to_string(*fields.most)));
        if (points.empty()) {
            change.TurnOn();
            if (!ValueIn(object, whole)) change.WriteStart(whole);
            if (!fields.loop.starts_with(whole + ".") && !ValueIn(object, fields.loop)) change.WriteStart(fields.loop);
        }
        points.insert(points.begin() + static_cast<std::ptrdiff_t>(add->index), change.NewPoint(add->at));
        change.WritePoints(points);
    } else if (const auto* const move = std::get_if<MovePoint>(&edit); move != nullptr && isThere(move->index, points.size()) && isReached(move->at)) {
        const Three at = AsWritten(move->at);
        // What is not another number stays as it was written.
        if (at != now->points[move->index]) change.Write(PlaceOfPoint(fields, move->index), TextOfPlace(at));
    } else if (const auto* const take = std::get_if<TakePoint>(&edit); take != nullptr && isThere(take->index, points.size())) {
        points.erase(points.begin() + static_cast<std::ptrdiff_t>(take->index));
        if (points.empty()) takeAll();
        else change.WritePoints(points);
    } else if (std::holds_alternative<TakeRoute>(edit)) {
        takeAll();
    } else if (const auto* const end = std::get_if<EndRoute>(&edit); end != nullptr && end->loops != now->loops) {
        const Field& loop = FieldOf(*kind, object, fields.loop);
        const auto other = std::ranges::find_if(loop.choices, [&](const Choice& choice) { return choice.value != fields.loopValue; });
        change.Write(fields.loop, detail::Quoted(end->loops ? fields.loopValue : other->value));
    } else if (const auto* const like = std::get_if<LikeRoute>(&edit)) {
        const Object of = scene.Find(like->of);
        const auto route = of && of->Kind() == object.Kind() ? RouteOf(project, *of) : std::nullopt;
        if (!route || route->points.empty()) return Base::Err(Error::Make(ErrorCode::Unknown, "it has no route to be taken over", std::to_string(like->of)));
        change.TurnOn();
        change.Write(whole, detail::TextOf(*ValueIn(*of, whole)));
        if (const auto loop = ValueIn(*of, fields.loop); loop && !fields.loop.starts_with(whole + ".")) change.Write(fields.loop, detail::TextOf(*loop));
    }
    return std::move(change).End();
}

Result<std::string> WithPointsMoved(const Project& project, const SceneObject& object, std::string text, const Three& from, const Three& to, const double turn) {
    if (from == to && turn == 0) return text;
    const auto route = RouteOf(project, object);
    if (!route) return text;
    const RouteFields& fields = *project.description.FindKind(object.Kind())->route;
    const double sine = std::sin(turn);
    const double cosine = std::cos(turn);
    for (std::size_t i = 0; i < route->points.size(); ++i) {
        const Three& was = route->points[i];
        const double x = was[0] - from[0];
        const double z = was[2] - from[2];
        // As a yaw turns: +Z to +X.
        const Three at = AsWritten(Three{to[0] + x * cosine + z * sine, was[1] + to[1] - from[1], to[2] - x * sine + z * cosine});
        if (at == was) continue;
        if (!std::ranges::all_of(at, IsInReach)) return Base::Err(CannotPlace("no map is that large", TextOfPlace(at)));
        auto moved = detail::WithMember(text, "data." + PlaceOfPoint(fields, i), TextOfPlace(at));
        if (!moved) return moved;
        text = std::move(*moved);
    }
    return text;
}

} // namespace editor::level
