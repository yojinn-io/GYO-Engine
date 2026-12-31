#pragma once

#include "editor/foundation/Project.hpp"
#include "editor/level/Placing.hpp"
#include "editor/level/Scene.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// The points a thing goes to from where it stands, for a kind whose description names them (RouteFields).
namespace editor::level {

struct Route final {
    std::vector<Three> points; // none: it has no route yet
    bool loops = false;        // from the last one to the start, else back the way it came
    bool isOn = false;         // whether it goes at all
    std::optional<double> radius; // how far about the start it goes without points
};

// None for a kind without one, where the thing does not have it as it is, and while what is written is no route.
[[nodiscard]] std::optional<Route> RouteOf(const Project& project, const SceneObject& object);
// Where a point is written, as a problem names it.
[[nodiscard]] std::string PlaceOfPoint(const RouteFields& route, std::size_t index);

// Before the point that is at the index now, or after the last. The first point begins a route: it is turned on, and
// the rest of it is what one begins with.
struct AddPoint final {
    std::size_t index = 0;
    Three at{};
};
struct MovePoint final {
    std::size_t index = 0;
    Three at{};
};
// The last one there is takes the route with it.
struct TakePoint final {
    std::size_t index = 0;
};
struct TakeRoute final {};
// From the last one to the start.
struct GoRound final {};
// The points and all that is written with them, from another thing of the kind.
struct LikeRoute final {
    std::uint64_t of = 0;
};
using RouteEdit = std::variant<AddPoint, MovePoint, TakePoint, TakeRoute, GoRound, LikeRoute>;

// The thing with its route changed; what the edit does not say stays as it is written.
[[nodiscard]] Result<std::shared_ptr<const SceneObject>> WithRoute(const Project& project, const Scene& scene, const SceneObject& object,
                                                                   const RouteEdit& edit);
// The thing's text with its points taken along from one place to another, and turned about it first.
[[nodiscard]] Result<std::string> WithPointsMoved(const Project& project, const SceneObject& object, std::string text, const Three& from, const Three& to, double turn);

} // namespace editor::level
