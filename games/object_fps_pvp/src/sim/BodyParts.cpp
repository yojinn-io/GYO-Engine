#include "object_fps_pvp/sim/BodyParts.hpp"

namespace object_fps_pvp::sim {

const BodyPart* BodyParts::Find(const HitPart part) const noexcept {
    return part == HitPart::None || IndexOf(part) >= list.size() ? nullptr : &list[IndexOf(part)];
}

HitPart BodyParts::Named(const std::string_view name) const noexcept {
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i].name == name) return static_cast<HitPart>(i + 1);
    }
    return HitPart::None;
}

} // namespace object_fps_pvp::sim
