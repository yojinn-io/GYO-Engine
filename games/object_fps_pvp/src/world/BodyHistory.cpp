#include "object_fps_pvp/world/BodyHistory.hpp"

#include "object_fps_pvp/world/MonsterPose.hpp"

#include "engine/base/Assert.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/scalar/Angle.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace object_fps_pvp::world {

BodySample BlendBodies(const BodySample& a, const BodySample& b, const float fraction) {
    GYO_ASSERT(a.id == b.id && "a body is blended with itself at another step");
    BodySample out = a;
    if (a.lifeTick != b.lifeTick || a.crossings != b.crossings) return out;
    GYO_ASSERT(a.shapes.size() == b.shapes.size() && "one character keeps its kind, and its kind its shapes");
    out.feet = Math::Lerp(a.feet, b.feet, fraction);
    out.yaw = Math::LerpRadiansShortest(a.yaw, b.yaw, fraction);
    out.gait = BlendGaits(a.gait, b.gait, fraction);
    for (std::size_t i = 0; i < out.shapes.size(); ++i) {
        character::HitShape& shape = out.shapes[i];
        const character::HitShape& next = b.shapes[i];
        shape.a = Math::Lerp(shape.a, next.a, fraction);
        shape.b = Math::Lerp(shape.b, next.b, fraction);
        if (shape.box && next.box) shape.box->rotation = Math::Slerp(shape.box->rotation, next.box->rotation, fraction);
    }
    return out;
}

std::optional<double> RewoundTo(const GYO::Engine::Net::ViewTime& seen, const std::uint64_t now, const double limit) {
    const double time = static_cast<double>(seen.tick) + static_cast<double>(seen.overstep) / 256.0;
    const double latest = static_cast<double>(now);
    if (time >= latest) return std::nullopt;
    return std::max(time, latest - limit);
}

BodyHistory::BodyHistory(const double limit) : limit_(limit), steps_(static_cast<std::size_t>(std::ceil(limit)) + 1) {
    GYO_ASSERT(limit > 0.0 && "without a time to go back there is no history to keep");
}

void BodyHistory::Begin(const std::uint64_t tick) {
    current_ = static_cast<std::size_t>(tick % steps_.size());
    Step& step = steps_[current_];
    step.tick = tick;
    step.bodies.clear();
    seen_.clear();
}

void BodyHistory::Add(BodySample body) { steps_[current_].bodies.push_back(std::move(body)); }

void BodyHistory::Saw(const K::EntityId player, const double time) { seen_.push_back({player, time}); }

std::optional<double> BodyHistory::SeenBy(const K::EntityId player) const {
    const auto found = std::find_if(seen_.begin(), seen_.end(), [&](const Seen& seen) { return seen.player == player; });
    return found == seen_.end() ? std::nullopt : std::optional(found->time);
}

const BodySample* BodyHistory::Find(const std::uint64_t tick, const K::EntityId id) const {
    const Step& step = steps_[static_cast<std::size_t>(tick % steps_.size())];
    if (step.tick != tick) return nullptr;
    const auto found = std::find_if(step.bodies.begin(), step.bodies.end(), [&](const BodySample& body) { return body.id == id; });
    return found == step.bodies.end() ? nullptr : &*found;
}

std::optional<BodySample> BodyHistory::At(const K::EntityId id, const double time) const {
    if (time < 0.0) return std::nullopt;
    const double whole = std::floor(time);
    const auto tick = static_cast<std::uint64_t>(whole);
    const BodySample* const before = Find(tick, id);
    if (before == nullptr) return std::nullopt;
    const auto fraction = static_cast<float>(time - whole);
    // At a step itself too: what hurt the body in that step is in the next one's sample (HurtAt).
    const BodySample* const after = Find(tick + 1, id);
    if (after == nullptr) return *before;
    BodySample between = fraction > 0.0F ? BlendBodies(*before, *after, fraction) : *before;
    between.hurtTick = HurtAt(before->hurtTick, after->hurtTick, time);
    return between;
}

} // namespace object_fps_pvp::world
