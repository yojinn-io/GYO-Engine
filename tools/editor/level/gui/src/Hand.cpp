#include "editor/level/gui/Hand.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace editor::level::gui {
namespace {

namespace Gui = editor::gui;
namespace Math = GYO::Engine::Math;

constexpr double kTurnStep = Hand::kTurnDegrees * std::numbers::pi / 180;

} // namespace

Hand::Hand(const Does does, std::vector<Thing> things, const Gui::Handle handle, const Three& at, const Math::Ray& ray)
    : does_(does), things_(std::move(things)), by_(handle), at_(at), from_(Gui::Reach(handle, ToVec3(at), ray)) {}

bool Hand::Follow(const Level& level, const Math::Ray& ray, const float cut, const double step) {
    if (by_) {
        const auto now = Gui::Reach(*by_, ToVec3(at_), ray);
        if (!now) return false;
        if (!from_) from_ = now; // it was taken hold of where that says nothing
        // How far it goes keeps to the steps, not where it comes to be: what stood off the grid is not pulled to it.
        const double by = static_cast<double>(*now) - static_cast<double>(*from_);
        if (*by_ == Gui::Handle::Turn) {
            return Go(level, {}, OnGrid(std::remainder(by, 2 * std::numbers::pi), step > 0 ? kTurnStep : 0));
        }
        Three way{};
        way[*by_ == Gui::Handle::X ? 0 : *by_ == Gui::Handle::Y ? 1 : 2] = OnGrid(by, step);
        return Go(level, way, 0);
    }
    // Where its own place is while the mouse stays on the point it took hold of.
    const auto ground = level.Walls().GroundAt({ray.origin - grip_, ray.direction}, cut);
    if (!ground) return Leave();
    const Thing& first = things_.front();
    editor::Kind kind = *level.Game().description.FindKind(first.thing->Kind());
    // Several stay as they are to each other: a wall turns none of them.
    kind.againstWall &= things_.size() == 1;
    const Placement place = level.Walls().Settle(kind, first.thing->Data(), {ground->x, ground->y, ground->z}, step);
    atWall_ = place.yaw.has_value();
    if (things_.size() == 1) return Put(level, {place});
    return Go(level, {place.at[0] - first.was.at[0], place.at[1] - first.was.at[1], place.at[2] - first.was.at[2]}, 0);
}

bool Hand::Go(const Level& level, const Three& way, const double turn) {
    std::vector<Placement> places;
    for (const Thing& one : things_) {
        const double x = one.was.at[0] - at_[0];
        const double z = one.was.at[2] - at_[2];
        // As a yaw turns: +Z to +X.
        const double sine = std::sin(turn);
        const double cosine = std::cos(turn);
        Placement place = one.was;
        if (turn != 0) place.at = {at_[0] + x * cosine + z * sine, one.was.at[1], at_[2] - x * sine + z * cosine};
        for (std::size_t axis = 0; axis < way.size(); ++axis) place.at[axis] += way[axis];
        // Not brought back into one turn: turned back, it is the number it was.
        if (place.yaw) *place.yaw += turn;
        places.push_back(place);
    }
    return Put(level, places, things_.size() > 1 ? turn : 0);
}

bool Hand::Put(const Level& level, const std::vector<Placement>& places, const double turn) {
    const auto isThere = [](const Thing& one, const Placement& place) { return one.shown && one.place == place; };
    if (std::ranges::equal(things_, places, isThere)) return false;
    std::vector<std::shared_ptr<const SceneObject>> shown;
    for (std::size_t i = 0; i < things_.size(); ++i) {
        auto there = level.PutAt(*things_[i].thing, places[i], turn);
        if (!there) return false;
        shown.push_back(std::move(*there));
    }
    for (std::size_t i = 0; i < things_.size(); ++i) {
        things_[i].place = places[i];
        things_[i].fits = level.Fits(*shown[i]);
        things_[i].shown = std::move(shown[i]);
    }
    turned_ = turn;
    return true;
}

bool Hand::Leave() {
    if (does_ == Does::Move || !IsShown()) return false;
    for (Thing& one : things_) one.shown.reset();
    return true;
}

bool Hand::Fits() const {
    return std::ranges::all_of(things_, &Thing::fits);
}

std::vector<Hand::Thing> ThingsOf(const Level& level, const std::vector<std::uint64_t>& ids) {
    std::vector<Hand::Thing> things;
    for (const std::uint64_t id : ids) {
        const auto object = level.Objects().Find(id);
        const editor::Kind* const kind = object ? level.Game().description.FindKind(object->Kind()) : nullptr;
        const auto place = kind != nullptr ? PlaceOf(*kind, object->Data()) : std::nullopt;
        if (place) things.push_back({object, id, *place});
    }
    return things;
}

} // namespace editor::level::gui
