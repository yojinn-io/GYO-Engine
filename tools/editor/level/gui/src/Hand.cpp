#include "editor/level/gui/Hand.hpp"

namespace editor::level::gui {

namespace Math = GYO::Engine::Math;

void Hand::Follow(const Level& level, const Math::Ray& ray, const float cut, const double step) {
    // Where its own place is while the mouse stays on the point it took hold of.
    const auto ground = level.Walls().GroundAt({ray.origin - grip_, ray.direction}, cut);
    if (!ground) {
        Leave();
        return;
    }
    const editor::Kind& kind = *level.Game().description.FindKind(thing_->Kind());
    const Placement place = level.Walls().Settle(kind, thing_->Data(), {ground->x, ground->y, ground->z}, step);
    auto there = level.PutAt(*thing_, place);
    if (!there) return;
    place_ = place;
    shown_ = std::move(*there);
    fits_ = level.Fits(*shown_);
}

void Hand::Leave() {
    if (does_ != Does::Move) shown_.reset();
}

} // namespace editor::level::gui
