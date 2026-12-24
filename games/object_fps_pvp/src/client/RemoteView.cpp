#include "client/RemoteView.hpp"

namespace object_fps_pvp::client {

// present::BlendPose: where it stands and looks, not across a new life.
RemoteSample Blend(const RemoteSample& a, const RemoteSample& b, const double fraction) {
    RemoteSample out = a;
    if (!a.body || !b.body) return out;
    const auto pose = [](const RemoteSample& sample) {
        return present::RemotePose{sample.body->feet, sample.body->yaw, sample.body->pitch, sample.combat ? sample.combat->lifeTick : 0};
    };
    const present::RemotePose blended = present::BlendPose(pose(a), pose(b), fraction);
    out.body->feet = blended.feet;
    out.body->yaw = blended.yaw;
    out.body->pitch = blended.pitch;
    return out;
}

} // namespace object_fps_pvp::client
