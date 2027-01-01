#include "object_fps_pvp/sim/Noticing.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"

#include "engine/math/scalar/Angle.hpp"

#include <algorithm>

namespace object_fps_pvp::sim {

namespace {

// So near is certain: ten tenths added up may be a little under one.
constexpr float kCertainShare = 0.9999F;

// Whether it knows yet where one is that it has turned away from.
bool Remembers(const Notice& notice, const Sight& sight, const LookTime& time) noexcept {
    return sight.turnedAwaySeconds > 0.0 && notice.facedTick != 0 && time.tick < notice.facedTick + TicksFor(sight.turnedAwaySeconds, time.stepNanos);
}

} // namespace

bool TakesTime(const Sight& sight) noexcept {
    return std::any_of(sight.zones.begin(), sight.zones.end(), [](const SightZone& zone) { return zone.nearSeconds > 0.0; });
}

std::optional<double> SecondsToNotice(const Sight& sight, const float metres, const float asideRadians, const bool crouched) noexcept {
    std::optional<double> quickest;
    for (const SightZone& zone : sight.zones) {
        if (metres < zone.fromMetres || metres > zone.toMetres) continue;
        // (All round it holds whatever half a turn is rounded to.)
        if (zone.degrees < 360.0F && asideRadians > GYO::Engine::Math::DegreesToRadians(0.5F * zone.degrees)) continue;
        const double along = static_cast<double>((metres - zone.fromMetres) / (zone.toMetres - zone.fromMetres));
        const double seconds = (zone.nearSeconds + (zone.farSeconds - zone.nearSeconds) * along) * (crouched ? static_cast<double>(sight.crouchScale) : 1.0);
        quickest = std::min(quickest.value_or(seconds), seconds);
    }
    return quickest;
}

bool StruckLately(const Notice& notice, const Sight& sight, const LookTime& time) noexcept {
    return notice.struckTick != 0 && time.tick < notice.struckTick + TicksFor(sight.forgetSeconds, time.stepNanos);
}

std::optional<InView> ViewAt(const Sight& sight, const Notice& notice, const LookTime& time, const float metres, const float asideRadians,
                             const bool crouched) noexcept {
    if (const std::optional<double> seconds = SecondsToNotice(sight, metres, asideRadians, crouched)) return InView{seconds};
    // (How far they are it asks all the same.)
    if (Remembers(notice, sight, time) && SecondsToNotice(sight, metres, 0.0F, crouched)) return InView{};
    return std::nullopt;
}

void Look(Notice& notice, const Sight& sight, const std::optional<InView>& view, const LookTime& time) noexcept {
    if (view) {
        notice.seenTick = time.tick;
        // (Certain of them already; and the time it remembers them for goes on.)
        if (!view->seconds) return;
        if (!notice.certain) {
            const bool atOnce = *view->seconds <= 0.0 || StruckLately(notice, sight, time);
            notice.share = atOnce ? 1.0F : std::min(notice.share + static_cast<float>(time.passedSeconds / *view->seconds), 1.0F);
            notice.certain = notice.share >= kCertainShare;
        }
        if (notice.certain) notice.facedTick = time.tick;
        return;
    }
    if (!notice.certain) {
        notice.share = std::max(notice.share - static_cast<float>(time.passedSeconds / sight.forgetSeconds), 0.0F);
        return;
    }
    if (time.tick < notice.seenTick + TicksFor(sight.loseSeconds, time.stepNanos)) return;
    notice.certain = false;
    notice.share = sight.waryAt;
    notice.facedTick = 0;
}

bool Forgotten(const Notice& notice, const Sight& sight, const LookTime& time) noexcept {
    return !notice.certain && notice.share <= 0.0F && !StruckLately(notice, sight, time);
}

} // namespace object_fps_pvp::sim
