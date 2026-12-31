#include "editor/level/gui/Route.hpp"

#include "editor/level/gui/Lines.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace editor::level::gui {
namespace {

namespace Gui = editor::gui;
namespace Math = GYO::Engine::Math;
namespace color = editor::gui::color;

constexpr ImU32 kRoute = IM_COL32(124, 58, 190, 255);
constexpr ImU32 kNowhere = IM_COL32(150, 150, 150, 255);
// Of one that is off, in place of 255.
constexpr ImU32 kFaint = 95;
// In pixels.
constexpr float kDot = 8;
constexpr float kPoint = 11;
constexpr float kNearPoint = 13;
constexpr float kNearLine = 6;
constexpr float kDotAside = 26; // from the middle of the last point
constexpr float kSign = 9;
constexpr float kLabelUnder = 40;
// Where along a way that is gone back the arrow back is, from the end that is turned at.
constexpr float kTurnsAt = 0.22F;
constexpr int kAround = 48;
constexpr float kOverGround = 0.03F;
// How far over the start the ground around it is looked for.
constexpr float kLookFrom = 1.0F;

ImU32 Faded(const ImU32 rgba, const bool isOn) { return isOn ? rgba : (rgba & ~IM_COL32_A_MASK) | (kFaint << IM_COL32_A_SHIFT); }

Bow Straight(const ImVec2 from, const ImVec2 to) { return {from, {(from.x + to.x) / 2, (from.y + to.y) / 2}, to}; }

void DrawDisc(const ImVec2 at, const float radius, const ImU32 rgba, const ImU32 edge = IM_COL32_WHITE) {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    list.AddCircleFilled(at, radius + 2, edge);
    list.AddCircleFilled(at, radius, rgba);
}

void DrawSign(const ImVec2 at, const float radius, const ImU32 rgba, const std::string& text, const ImU32 edge = IM_COL32_WHITE) {
    DrawDisc(at, radius, rgba, edge);
    const ImVec2 size = ImGui::CalcTextSize(text.c_str());
    ImGui::GetWindowDrawList()->AddText({at.x - size.x / 2, at.y - size.y / 2}, IM_COL32_WHITE, text.c_str());
}

std::vector<Math::Vec3> GroundAround(const Level& level, const Math::Vec3 start, const double radius) {
    std::vector<Math::Vec3> around;
    for (int i = 0; i < kAround; ++i) {
        const float turn = 2 * std::numbers::pi_v<float> * static_cast<float>(i) / kAround;
        const Math::Vec3 at = start + Math::Vec3{std::sin(turn), 0, std::cos(turn)} * static_cast<float>(radius);
        const auto ground = level.Walls().GroundAt({at + Math::Vec3{0, kLookFrom, 0}, {0, -1, 0}});
        around.push_back(ground.value_or(at) + Math::Vec3{0, kOverGround, 0});
    }
    return around;
}

} // namespace

void RouteLines::Follow(const Level& level, const Objects& things, const bool canChange, const Problems& ways, const Problems& points) {
    const std::optional<std::uint64_t> before = shown_.size() == 1 ? std::optional(shown_.front().id) : std::nullopt;
    const std::size_t had = before ? shown_.front().route.points.size() : 0;
    shown_.clear();
    most_.reset();
    for (const auto& thing : things) {
        auto route = RouteOf(level.Game(), *thing);
        if (!route) continue;
        const Kind& kind = *level.Game().description.FindKind(thing->Kind());
        const auto place = PlaceOf(kind, thing->Data());
        if (!place) continue;
        Shown one{.id = thing->Id(), .start = ToVec3(place->at), .route = std::move(*route)};
        const std::size_t count = one.route.points.size();
        const auto isSaid = [&](const Problems& problems, const std::string& member) {
            return std::ranges::any_of(problems, [&](const Problem& problem) { return problem.object == one.id && problem.member == member; });
        };
        for (std::size_t i = 0; i < count; ++i) {
            one.brokenWays.push_back(isSaid(ways, PlaceOfPoint(*kind.route, i)));
            one.wrongPoints.push_back(isSaid(points, PlaceOfPoint(*kind.route, i)));
        }
        one.brokenWays.push_back(isSaid(ways, kind.route->loop));
        if (one.route.isOn && count == 0 && one.route.radius && *one.route.radius > 0) one.around = GroundAround(level, one.start, *one.route.radius);
        most_ = kind.route->most;
        shown_.push_back(std::move(one));
    }
    canChange_ = canChange && things.size() == 1 && shown_.size() == 1;
    const bool isSame = canChange_ && before == shown_.front().id;
    const std::size_t count = canChange_ ? shown_.front().route.points.size() : 0;
    if (!isSame || count != had) chosen_.reset(); // its index is another point's now, or all of the route's
    if (!pull_) return;
    if (!isSame || (pull_->isNew && IsFull())) pull_.reset();
    else if (!pull_->isHeld) pull_->index = count;
}

void RouteLines::Choose(const Grip& grip) {
    if (grip.part == Part::Dot) return;
    chosen_ = grip.part == Part::Point ? grip.index : shown_.front().route.points.size();
}

std::optional<RouteLines::Grip> RouteLines::Under(const ImVec2 mouse) const {
    if (!canChange_ || pull_) return std::nullopt;
    if (dot_ && Apart(mouse, *dot_) <= kNearPoint) return Grip{Part::Dot, shown_.front().route.points.size()};
    std::optional<Grip> nearest;
    const auto take = [&](const Part part, const std::size_t index, const float apart, const float most) {
        if (apart <= (nearest ? nearest->apart : most)) nearest = Grip{part, index, apart};
    };
    for (const DrawnPoint& one : points_) take(Part::Point, one.index, Apart(mouse, one.at), kNearPoint);
    if (nearest) return nearest; // it is over the lines that end there
    for (const DrawnLine& one : lines_) take(Part::Line, one.index, Straight(one.from, one.to).DistanceTo(mouse), kNearLine);
    return nearest;
}

bool RouteLines::Take(const Grip& grip, const bool isHeld) {
    const bool isNew = grip.part != Part::Point;
    if (!canChange_ || (isNew && IsFull())) return false;
    chosen_.reset();
    pull_ = Pull{.index = grip.index, .isNew = isNew, .isHeld = isHeld};
    return true;
}

void RouteLines::Over(const Level& level, const std::vector<std::uint64_t>& things, const std::optional<Three>& ground) {
    pull_->over.reset();
    pull_->ground = ground;
    const Shown& one = shown_.front();
    if (!pull_->isNew || pull_->index != one.route.points.size()) return;
    for (const std::uint64_t id : things) {
        if (one.route.points.empty() == (id == one.id)) continue; // round to itself with a route, another's only without
        if (id == one.id) {
            pull_->over = id;
            return;
        }
        const auto mine = level.Objects().Find(one.id);
        const auto other = level.Objects().Find(id);
        if (!mine || other->Kind() != mine->Kind()) continue;
        const auto theirs = RouteOf(level.Game(), *other);
        if (!theirs || theirs->points.empty()) continue;
        pull_->over = id;
        theirs_ = theirs->points;
        theirsLoops_ = theirs->loops;
        return;
    }
}

std::optional<RouteEdit> RouteLines::LetGo() {
    const Pull pull = *pull_;
    if (pull.isHeld || pull.over) pull_.reset();
    if (pull.over) return *pull.over == shown_.front().id ? RouteEdit(GoRound{}) : RouteEdit(LikeRoute{*pull.over});
    if (!pull.ground) return std::nullopt;
    if (pull.isNew) return AddPoint{pull.index, *pull.ground};
    return MovePoint{pull.index, *pull.ground};
}

RouteLines::Shown RouteLines::Pulling() const {
    Shown one = shown_.front();
    std::vector<Three>& points = one.route.points;
    const auto at = static_cast<std::ptrdiff_t>(pull_->index);
    if (pull_->over == one.id) {
        one.route.loops = true;
    } else if (pull_->over) {
        points = theirs_;
        one.route.loops = theirsLoops_;
    } else if (pull_->ground && pull_->isNew) {
        points.insert(points.begin() + at, *pull_->ground);
    } else if (pull_->ground) {
        points[pull_->index] = *pull_->ground;
    } else {
        return one;
    }
    // Drawn from nothing it is turned on; and what was said is about the ways as they are.
    one.route.isOn |= shown_.front().route.points.empty();
    one.brokenWays.assign(points.size() + 1, false);
    one.wrongPoints.assign(points.size(), false);
    one.around.clear();
    return one;
}

void RouteLines::DrawAround(const MapView::Seen& seen, const Shown& one) const {
    for (std::size_t i = 0; i + 1 < one.around.size(); i += 2) {
        const auto from = seen.OnScreen(one.around[i]);
        const auto to = seen.OnScreen(one.around[i + 1]);
        if (from && to) ImGui::GetWindowDrawList()->AddLine(*from, *to, Faded(kRoute, false), 3);
    }
}

void RouteLines::DrawOne(const MapView::Seen& seen, const Shown& one, const bool canTake) {
    const std::vector<Three>& points = one.route.points;
    const auto onScreen = [&](const std::size_t index) {
        return seen.OnScreen((index < points.size() ? ToVec3(points[index]) : one.start) + Math::Vec3{0, kOverGround, 0});
    };
    const bool isAllChosen = canTake && chosen_ == points.size();
    const std::size_t ways = points.empty() ? 0 : points.size() + (one.route.loops ? 1 : 0);
    for (std::size_t i = 0; i < ways; ++i) {
        const auto from = onScreen(i > 0 ? i - 1 : points.size()); // the one after the last is the start
        const auto to = onScreen(i);
        if (!from || !to) continue;
        const Bow line = Straight(*from, *to);
        const bool isBroken = one.brokenWays[i];
        const ImU32 rgba = Faded(isBroken ? color::kWarning : kRoute, one.route.isOn);
        if (one.route.isOn || isAllChosen) DrawEdge(line, isAllChosen);
        if (isBroken) DrawDashes(line, rgba);
        else DrawWhole(line, rgba);
        const ImVec2 way{to->x - from->x, to->y - from->y};
        const ImVec2 back{-way.x, -way.y};
        if (isBroken) DrawSign(line.At(0.5F), kSign, rgba, "!");
        else DrawTip(line.At(0.55F), way, rgba);
        if (!one.route.loops && i == 0) DrawTip(line.At(kTurnsAt), back, rgba);
        if (!one.route.loops && i + 1 == ways) DrawTip(line.At(1 - kTurnsAt), back, rgba);
        if (canTake) lines_.push_back({i, *from, *to});
    }
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto at = onScreen(i);
        if (!at) continue;
        const bool isChosen = isAllChosen || (canTake && chosen_ == i);
        DrawSign(*at, kPoint, Faded(one.wrongPoints[i] ? color::kWarning : kRoute, one.route.isOn), std::to_string(i + 1), isChosen ? color::kChosen : IM_COL32_WHITE);
        if (canTake) points_.push_back({i, *at});
    }
    DrawAround(seen, one);
}

void RouteLines::Draw(const Gui::Speech& speech, const MapView::Seen& seen, const std::optional<ImVec2> dot, const ImVec2 mouse) {
    lines_.clear();
    points_.clear();
    dot_.reset();
    if (pull_) {
        const Shown pulling = Pulling();
        DrawOne(seen, pulling, false);
        const char* says = nullptr;
        if (pull_->over) says = *pull_->over == pulling.id ? (pull_->isHeld ? "route.let_go_round" : "route.click_round") : (pull_->isHeld ? "route.let_go_like" : "route.click_like");
        else if (!pull_->ground) DrawDisc(mouse, kDot, kNowhere);
        if (says != nullptr) Gui::Plate({mouse.x, mouse.y - kLabelUnder}, speech(says)).Draw();
        return;
    }
    for (const Shown& one : shown_) DrawOne(seen, one, canChange_);
    if (!canChange_ || IsFull()) return;
    const auto last = std::ranges::find(points_, shown_.front().route.points.size() - 1, &DrawnPoint::index);
    if (shown_.front().route.points.empty()) dot_ = dot;
    else if (last != points_.end()) dot_ = ImVec2{last->at.x + kDotAside, last->at.y};
    if (dot_) DrawDisc(*dot_, kDot, kRoute);
}

} // namespace editor::level::gui
