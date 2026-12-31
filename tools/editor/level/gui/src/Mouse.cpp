#include "editor/level/gui/Mouse.hpp"

#include "editor/level/Picking.hpp"

#include <algorithm>
#include <cmath>

namespace editor::level::gui {
namespace {

namespace Math = GYO::Engine::Math;

// How far from the last click one is at the same point, in pixels.
constexpr float kSamePoint = 4.0F;

bool IsIn(const Mouse::Ids& ids, const std::uint64_t id) { return std::ranges::find(ids, id) != ids.end(); }

// What stands between two corners: those that were, and what is seen with its middle in there.
Mouse::Ids InFrame(const Level& level, const MapView::Seen& seen, const float cut, const ImVec2 from, const ImVec2 to, Mouse::Ids ids) {
    for (const auto& object : level.Objects().objects) {
        const auto box = level.BoxOf(*object);
        if (!box || !Shown(*box, cut) || IsIn(ids, object->Id())) continue;
        const auto at = seen.OnScreen(box->center);
        if (at && (at->x - from.x) * (at->x - to.x) <= 0 && (at->y - from.y) * (at->y - to.y) <= 0) ids.push_back(object->Id());
    }
    return ids;
}

} // namespace

Mouse::Ids Mouse::Toggled(Ids ids, const std::uint64_t id) {
    if (std::erase(ids, id) == 0) ids.push_back(id);
    return ids;
}

Mouse::Taken Mouse::Take(const Level& level, Ids chosen, const std::optional<Three>& handlesAt) {
    Taken taken;
    if (pressed_->wire || pressed_->route) {
        taken.wire = pressed_->wire;
        taken.route = pressed_->route;
        return taken;
    }
    if (!pressed_->handle && pressed_->things.empty()) {
        draws_ = true;
        return taken;
    }
    std::optional<std::uint64_t> under;
    if (!pressed_->handle) {
        // A chosen one, also when it is behind another there.
        const auto one = std::ranges::find_if(pressed_->things, [&](const std::uint64_t id) { return IsIn(chosen, id); });
        under = one != pressed_->things.end() ? *one : pressed_->things.front();
        if (!IsIn(chosen, *under)) {
            chosen = {*under};
            taken.chosen = chosen;
        }
    }
    auto things = ThingsOf(level, chosen);
    if (things.empty()) return taken;
    if (pressed_->isShift) {
        Ids ids;
        for (const Hand::Thing& one : things) ids.push_back(one.from);
        auto copies = level.CopiesOf(ids);
        if (!copies) {
            pressed_.reset();
            taken.refused = std::move(copies).error();
            return taken;
        }
        for (std::size_t i = 0; i < things.size(); ++i) things[i].thing = std::move((*copies)[i]);
    }
    const auto does = pressed_->isShift ? Hand::Does::Copy : Hand::Does::Move;
    if (pressed_->handle) {
        hand_.emplace(does, std::move(things), *pressed_->handle, *handlesAt, pressed_->ray);
        return taken;
    }
    // The one the mouse is on goes first: the others follow it.
    const auto first = std::ranges::find(things, *under, &Hand::Thing::from);
    if (first == things.end()) return taken;
    std::iter_swap(things.begin(), first);
    const auto box = level.BoxOf(*level.Objects().Find(*under));
    const auto t = box ? DistanceTo(*box, pressed_->ray) : std::nullopt;
    if (!t) return taken;
    const Math::Vec3 grip = Math::PointAt(pressed_->ray, *t) - ToVec3(things.front().was.at);
    hand_.emplace(does, std::move(things), grip);
    return taken;
}

bool Mouse::Follow(const Level& level, const std::optional<Math::Ray>& ray, const float cut, const double step) {
    return hand_ && (ray ? hand_->Follow(level, *ray, cut, step) : hand_->Leave());
}

Mouse::Let Mouse::LetGo(const Level& level, const MapView::Seen& seen, const float cut, const Ids& chosen, const ImVec2 mouse) {
    const auto pressed = std::exchange(pressed_, std::nullopt);
    if (hand_) return *std::exchange(hand_, std::nullopt);
    if (!pressed) return {};
    if (pressed->wire) return *pressed->wire;
    if (pressed->route) return *pressed->route;
    // What is outside is not seen.
    if (draws_) return InFrame(level, seen, cut, pressed->at, seen.Within(mouse), pressed->isShift ? chosen : Ids());
    return PickAt(*pressed, chosen);
}

Mouse::Let Mouse::PickAt(const Pressed& pressed, const Ids& chosen) {
    const Ids& things = pressed.things;
    const bool isAgain = picked_ && std::hypot(pressed.at.x - picked_->at.x, pressed.at.y - picked_->at.y) < kSamePoint && picked_->things == things;
    // The handles are over what was chosen, and it is what was meant unless the click is at the same point again.
    if (pressed.handle && !isAgain) picked_ = Picked{pressed.at, things};
    if (pressed.handle && (pressed.isShift || !isAgain)) return {};
    if (pressed.isShift) return things.empty() ? Let() : Let(Toggled(chosen, things.front()));
    std::size_t next = 0;
    // At the same point again: the one behind it.
    if (isAgain && chosen.size() == 1) {
        const auto now = std::ranges::find(things, chosen.front());
        if (now != things.end()) next = static_cast<std::size_t>(now - things.begin() + 1) % things.size();
    }
    picked_ = Picked{pressed.at, things};
    return things.empty() ? Ids() : Ids{things[next]};
}

} // namespace editor::level::gui
