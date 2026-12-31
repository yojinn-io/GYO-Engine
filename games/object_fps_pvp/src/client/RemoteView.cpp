#include "client/RemoteView.hpp"

#include "object_fps_pvp/world/MonsterPose.hpp"

#include <algorithm>

namespace object_fps_pvp::client {

double ShownTick(const RemoteView& remote, const ClientView& sim) noexcept {
    return remote.timeline.synced ? std::max(remote.timeline.tick, 0.0) : static_cast<double>(sim.latestConfirmed.value_or(sim.tick));
}

std::optional<double> TimeShown(const present::InterpolationTimeline& timeline, const std::optional<std::uint64_t> newest) noexcept {
    if (!timeline.synced || !newest) return std::nullopt;
    return std::min(timeline.tick, static_cast<double>(*newest));
}

double PosedTick(const RemoteView& remote, const ClientView& sim) noexcept {
    const double shown = ShownTick(remote, sim);
    return sim.latestConfirmed ? std::min(shown, static_cast<double>(*sim.latestConfirmed)) : shown;
}

// present::BlendPose: where it stands and looks, not across a new life or a portal.
RemoteSample Blend(const RemoteSample& a, const RemoteSample& b, const double fraction) {
    RemoteSample out = a;
    if (!a.body || !b.body) return out;
    const auto pose = [](const RemoteSample& sample) {
        return present::RemotePose{sample.body->feet, sample.body->yaw, sample.body->pitch, sample.combat ? sample.combat->lifeTick : 0,
                                   sample.body->crossings};
    };
    const present::RemotePose blended = present::BlendPose(pose(a), pose(b), fraction);
    out.body->feet = blended.feet;
    out.body->yaw = blended.yaw;
    out.body->pitch = blended.pitch;
    return out;
}

MonsterSample Blend(const MonsterSample& a, const MonsterSample& b, const double fraction) {
    MonsterSample out = a;
    // A monster has one life: the next one of its point is another entity.
    const present::RemotePose blended = present::BlendPose({.feet = a.body.feet, .yaw = a.body.yaw}, {.feet = b.body.feet, .yaw = b.body.yaw}, fraction);
    out.body.feet = blended.feet;
    out.body.yaw = blended.yaw;
    out.body.gait = PW::BlendGaits(a.body.gait, b.body.gait, static_cast<float>(fraction));
    const double time = static_cast<double>(a.tick) + fraction * static_cast<double>(b.tick - a.tick);
    out.health.hurtTick = PW::HurtAt(a.health.hurtTick, b.health.hurtTick, time);
    // An attack begun by then, and its death, too: a picture that did not come leaves steps between the two.
    if (!b.health.Alive() && static_cast<double>(b.health.deathTick) <= time) out.health = b.health;
    if (static_cast<double>(b.act.since) <= time) out.act = b.act;
    return out;
}

} // namespace object_fps_pvp::client
