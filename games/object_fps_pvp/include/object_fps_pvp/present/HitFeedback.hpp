#pragma once

#include "object_fps_pvp/sim/LifeState.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::present {

// First-person feedback when the local player is hit. Presentation only: it
// reads the own player's hit record and never changes the view the player
// controls, the input it sends or the shot rays (see ClientView).
// Each effect is the file's section of its name; a section the file does not have is an effect that does not show.
struct HitFeedbackSettings final {
    struct Flash final {
        std::array<float, 3> color{};
        float peakAlpha{};
        float clearShare{};  // of the way from the picture's middle to a corner: red only beyond it
        double seconds{};
    };
    std::optional<Flash> flash;
    // After a hit that left little HP the edge stays red for seconds, then fades.
    struct Low final {
        std::array<float, 3> color{};
        float peakAlpha{};
        float clearShare{};
        double seconds{};
        double fadeSeconds{};
    };
    std::optional<Low> low;
    // An arc around the crosshair toward the attacker, on a dark one edgePixels wider on each side.
    struct Direction final {
        float radiusPixels{}, arcRadians{}, widthPixels{}, edgePixels{};
        std::array<float, 3> color{};
        std::array<float, 3> edgeColor{};
        double seconds{};
    };
    std::optional<Direction> direction;
    struct Shake final {
        float pitchRadians{}, rollRadians{};
        double seconds{};
    };
    std::optional<Shake> shake;
    // The hit marker: an X around the crosshair when the own shot hits a player, four strokes from fromPixels to
    // toPixels out along the diagonals, widthPixels wide; headColor for a head; the kill's colour
    // for its seconds when the shot killed (over the head's; no kill section: a kill does not change the marker).
    struct HitMarker final {
        float fromPixels{}, toPixels{}, widthPixels{}, edgePixels{};
        std::array<float, 3> edgeColor{};
        std::array<float, 3> color{};
        std::array<float, 3> headColor{};
        double seconds{};
        struct Kill final {
            std::array<float, 3> color{};
            double seconds{};
        };
        std::optional<Kill> kill;
    };
    std::optional<HitMarker> hitMarker;
};

// Parses ui/hit_feedback.json (version 5); nullopt with an error otherwise. A section it does not have is left out; a
// section it has is read whole, and a member it does not know is an error.
[[nodiscard]] std::optional<HitFeedbackSettings> ParseHitFeedbackSettings(const std::string& text, std::string& error);

// What the settings do not write, one line each: the section and what so does not show.
[[nodiscard]] std::vector<std::string> LeftOut(const HitFeedbackSettings& settings);

// The hits a player took in its current life: which life it is, and for each hit
// in it (in order) where its attacker is in the same state (none when the
// attacker is not in it). A new life starts again from no hits.
struct LifeHitRecord final {
    std::uint64_t lifeGeneration{1};
    std::vector<std::optional<GYO::Engine::Math::Vec3>> attackers;
    bool low{};  // the player's HP is little now
};

struct HitFeedbackSample final {
    // The red at the picture's edge: the flash or the low HP's, whichever is stronger.
    struct Edge final {
        float alpha{};
        float clearShare{};
        std::array<float, 3> color{};
        [[nodiscard]] friend bool operator==(const Edge&, const Edge&) = default;
    };
    Edge edge;
    // One per new hit with a usable attacker, while it shows: the attacker's
    // bearing relative to the view yaw (0 ahead, positive to the right) and
    // the indicator's alpha (each fades from its own hit's observation).
    struct Direction final {
        float radians{};
        float alpha{};
        [[nodiscard]] friend bool operator==(const Direction&, const Direction&) = default;
    };
    std::vector<Direction> directions;
    // Render-camera offsets only.
    float shakePitchRadians{}, shakeRollRadians{};
};

// What one Observe decided about new hits (the reason is this owner's own
// judgement, so a missing flash can be located in a log).
enum class HitFeedbackOutcome : std::uint8_t {
    None,              // no new hit in this state
    Played,            // new hits started the effect
    SuppressedDead,    // new hits, but the player is dead: no effect
    SuppressedNewLife, // the first state of a life (a join or a respawn) carries hits: never replayed
};
struct HitFeedbackObservation final {
    HitFeedbackOutcome outcome{HitFeedbackOutcome::None};
    std::uint32_t hits{}; // the damage count's increase this state brought (all of it for a new life)
};

class LocalHitFeedback final {
public:
    void Reset() noexcept { *this = {}; }
    // The own hit record of the newest state, with the own position from that
    // same state, at a monotonic presentation time. A new hit is one past the
    // count last seen in the same life: duplicate or late states start
    // nothing, a state that brings several hits at once starts one effect and
    // a direction for each of them, and the first state seen in a life (a join
    // or a new life) never replays. Death suppresses the effect.
    HitFeedbackObservation Observe(const LifeHitRecord& own, sim::LifeState lifeState,
                                   GYO::Engine::Math::Vec3 ownPosition, double nowSeconds);
    [[nodiscard]] HitFeedbackSample Sample(double nowSeconds, float viewYaw,
                                           const HitFeedbackSettings& settings) const noexcept;

private:
    bool seen_{};
    std::uint64_t lifeGeneration_{};
    std::uint32_t damageCount_{};
    bool active_{};
    bool low_{};
    double startSeconds_{};
    struct Bearing final {
        float radians{};
        double startSeconds{};
    };
    std::vector<Bearing> bearings_;
};

// The hit marker of the own shots (the HUD's X beside the crosshair, as in COD): the own player's last judged shot
// (the Match's ShotRecord), by its tick. A newer shot that hit (it named a player or a Shootable) shows it, in the
// head colour for a head; a newer miss does not take a shown marker away; the first record seen (a join, a screen) is
// not shown. That the marked shot killed may be learnt a little later than the shot (the target's state comes in its
// own part, maybe after a newer shot of the own): confirmed while that shot's marker still shows, it turns into the
// kill's, shown from then for the kill's seconds.
struct HitMarkerSample final {
    float alpha{};
    bool head{};
    bool kill{};
    [[nodiscard]] friend bool operator==(const HitMarkerSample&, const HitMarkerSample&) = default;
};
class HitMarker final {
public:
    // Whether this shot is now the marked one.
    bool Observe(std::uint64_t shotTick, bool hit, bool head, double nowSeconds) noexcept;
    // The shot of shotTick killed what it hit (with marker's kill part; none: no kill shows).
    void ConfirmKill(std::uint64_t shotTick, double nowSeconds, const HitFeedbackSettings::HitMarker& marker) noexcept;
    [[nodiscard]] HitMarkerSample Sample(double nowSeconds, const HitFeedbackSettings::HitMarker& marker) const noexcept;

private:
    bool seen_{};
    std::uint64_t tick_{};
    bool active_{};
    std::uint64_t markedTick_{};
    bool head_{};
    bool kill_{};
    double startSeconds_{};
};

// The view the player controls and the camera that renders it. The mouse
// turns the view; the movement input, the shots and the HUD read Input(); the
// hit shake only reaches Camera().
struct ViewAngles final {
    float yaw{}, pitch{};
};
struct CameraAngles final {
    float pitch{}, yaw{}, roll{};
};

class ClientView final {
public:
    void Reset(float yaw, float pitch) noexcept;
    // One frame's relative mouse delta in counts; pitch clamps to the view limit.
    void Turn(float deltaX, float deltaY) noexcept;
    // This frame's render-only offsets.
    void Present(const HitFeedbackSample& feedback) noexcept;
    [[nodiscard]] ViewAngles Input() const noexcept { return view_; }
    [[nodiscard]] CameraAngles Camera() const noexcept;

private:
    ViewAngles view_{};
    float shakePitch_{}, shakeRoll_{};
};

// One mouse count turns the view by this many radians.
inline constexpr float MouseRadiansPerCount = 0.0025F;

} // namespace object_fps_pvp::present
