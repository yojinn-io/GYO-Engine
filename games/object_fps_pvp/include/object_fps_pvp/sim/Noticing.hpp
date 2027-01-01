#pragma once

// How a monster comes to notice whom it sees (pvp-monster-notice declaration 3.1): the longer it has somebody in view the
// surer it is, near and before it soon, far and aside slowly; out of view it forgets. Nothing here knows the World: the
// caller says how far and how far aside somebody is, and whether a wall is between.

#include <cstdint>
#include <optional>
#include <vector>

namespace object_fps_pvp::sim {

// One part of what it sees.
struct SightZone final {
    // The whole angle to its front, over the ground.
    float degrees = 0.0F;
    // How far from its eyes to theirs, both ends in it.
    float fromMetres = 0.0F;
    float toMetres = 0.0F;
    // How long it has somebody in view until it is certain, at either end, straight between (both 0: at once).
    double nearSeconds = 0.0;
    double farSeconds = 0.0;
    friend bool operator==(const SightZone&, const SightZone&) = default;
};

struct Sight final {
    // None: it sees nobody.
    std::vector<SightZone> zones;
    // What follows is of zones that take time alone (TakesTime).
    // A crouched player takes this many times as long.
    float crouchScale = 1.0F;
    // From how much of being certain on it suspects somebody.
    float waryAt = 1.0F;
    // How long it takes to forget one it was all but certain of, and how long it remembers who struck it.
    double forgetSeconds = 0.0;
    // How long one it was certain of is out of view until it no longer is.
    double loseSeconds = 0.0;
    // How long it keeps one it is certain of in view after it has turned away from them (0: not at all).
    double turnedAwaySeconds = 0.0;
    friend bool operator==(const Sight&, const Sight&) = default;
};

// Whether some zone takes time. In a sight none of whose does, to be in view is to be certain, and nothing is remembered.
[[nodiscard]] bool TakesTime(const Sight& sight) noexcept;

// How long it has somebody in view until it is certain: by the quickest of the zones they are in (nullopt: in none).
// asideRadians: from where it faces, over the ground, to either side.
[[nodiscard]] std::optional<double> SecondsToNotice(const Sight& sight, float metres, float asideRadians, bool crouched) noexcept;

// What it has noticed of one player.
struct Notice final {
    // How much of being certain, 0 to 1.
    float share = 0.0F;
    bool certain = false;
    // When it last had them in view, and when they last struck it (0: never).
    std::uint64_t seenTick = 0;
    std::uint64_t struckTick = 0;
    // When it last had them in view and faced them, of one it is certain of (0: it is not).
    std::uint64_t facedTick = 0;
    friend bool operator==(const Notice&, const Notice&) = default;
};

// The step it thinks in.
struct LookTime final {
    std::uint64_t tick = 0;
    std::uint64_t stepNanos = 0;
    // Since it last looked.
    double passedSeconds = 0.0;
};

// Whether they struck it within its forgetSeconds.
[[nodiscard]] bool StruckLately(const Notice& notice, const Sight& sight, const LookTime& time) noexcept;

// How it has somebody in view.
struct InView final {
    // SecondsToNotice's. nullopt: it has turned away from them and remembers them, which it does only of one it is certain of.
    std::optional<double> seconds;
};

// How it has one so far off and so far aside in view, were nothing between their eyes (nullopt: it has not): in a zone as it
// faces; or, for turnedAwaySeconds from when it last had them so, a wall between them meanwhile or not, in one as though it
// faced them. Else it would lose whom it is after by turning to the way that leads round to them.
[[nodiscard]] std::optional<InView> ViewAt(const Sight& sight, const Notice& notice, const LookTime& time, float metres, float asideRadians,
                                           bool crouched) noexcept;

// It looks once. view: nullopt for one it does not have in view, a wall between them too. Who struck it lately it is
// certain of as soon as it has them in view.
void Look(Notice& notice, const Sight& sight, const std::optional<InView>& view, const LookTime& time) noexcept;

// Whether nothing is left of it.
[[nodiscard]] bool Forgotten(const Notice& notice, const Sight& sight, const LookTime& time) noexcept;

} // namespace object_fps_pvp::sim
