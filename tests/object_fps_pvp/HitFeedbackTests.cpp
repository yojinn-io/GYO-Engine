#include <doctest/doctest.h>

#include "object_fps_pvp/present/HitFeedback.hpp"
#include "object_fps_pvp/sim/ViewLimits.hpp"

#include <cmath>
#include <fstream>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {
using namespace object_fps_pvp::present;
using object_fps_pvp::sim::LifeState;
using object_fps_pvp::sim::MaximumPitchRadians;
using GYO::Engine::Math::Vec3;

std::string ProductSettingsText() {
    std::ifstream file(PVP_HIT_FEEDBACK_PATH);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

HitFeedbackSettings ProductSettings() {
    std::string error;
    const auto settings = ParseHitFeedbackSettings(ProductSettingsText(), error);
    REQUIRE_MESSAGE(settings, error);
    return *settings;
}

constexpr Vec3 Self{5, 0, 5};
constexpr Vec3 EastAttacker{9, 0, 5};
constexpr Vec3 NorthAttacker{5, 0, 9};

// A life's hits, each by an attacker at attacker (none: not in the state).
LifeHitRecord Own(std::uint32_t damageCount, std::uint64_t lifeGeneration = 1, std::optional<Vec3> attacker = EastAttacker) {
    return {.lifeGeneration = lifeGeneration, .attackers = std::vector<std::optional<Vec3>>(damageCount, attacker)};
}
} // namespace

TEST_CASE("Hit feedback settings come from the product file and reject invalid values") {
    const auto settings = ProductSettings();
    CHECK((settings.flash->peakAlpha == doctest::Approx(0.5) && settings.flash->clearShare == doctest::Approx(0.62)));
    CHECK(settings.flash->seconds == doctest::Approx(0.3));
    CHECK(settings.direction->seconds == doctest::Approx(1.0));
    CHECK((settings.low->peakAlpha == doctest::Approx(0.3) && settings.low->clearShare == doctest::Approx(0.66) && settings.low->seconds == doctest::Approx(3.0)));
    CHECK((settings.direction->radiusPixels == 190 && settings.direction->widthPixels == 8 && settings.direction->edgePixels == 2.5F));
    CHECK(settings.shake->pitchRadians == doctest::Approx(std::numbers::pi / 180));
    CHECK(settings.shake->seconds == doctest::Approx(0.25));
    CHECK(settings.hitMarker->seconds == doctest::Approx(0.25));
    CHECK((settings.hitMarker->fromPixels == 18 && settings.hitMarker->toPixels == 34 && settings.hitMarker->widthPixels == 4));
    CHECK(settings.hitMarker->color != settings.hitMarker->headColor);
    const auto text = ProductSettingsText();
    for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
             {"\"version\": 5", "\"version\": 4"}, {"\"peak_alpha\": 0.5", "\"peak_alpha\": 0"},
             {"\"peak_alpha\": 0.5", "\"peak_alpha\": 1.5"}, {"\"clear_share\": 0.66", "\"clear_share\": 1"},
             {"\"seconds\": 0.25", "\"seconds\": -0.25"}, {"[0.839,", "[1.839,"},
             {"\"shake\"", "\"wobble\""}, {"\"hit_marker\"", "\"marker\""}, {"\"to_pixels\": 34", "\"to_pixels\": 18"},
             {"\"head_color\": [1.0, 0.851, 0.2]", "\"head_color\": [1.0, 0.851]"}}) {
        CAPTURE(to);
        auto changed = text;
        const auto at = changed.find(from);
        REQUIRE(at != std::string::npos);
        changed.replace(at, from.size(), to);
        std::string error;
        CHECK_FALSE(ParseHitFeedbackSettings(changed, error));
        CHECK_FALSE(error.empty());
    }
}

TEST_CASE("Hit feedback starts once per new hit and never replays old or late snapshots") {
    const auto settings = ProductSettings();
    LocalHitFeedback feedback;
    // The first state seen (a join) never plays, even with earlier hits in it.
    feedback.Observe(Own(2), LifeState::Alive, Self, 10.0);
    CHECK(feedback.Sample(10.0, 0, settings).edge.alpha == 0);
    // A new hit starts the effect at its observation time.
    feedback.Observe(Own(3), LifeState::Alive, Self, 11.0);
    CHECK(feedback.Sample(11.0, 0, settings).edge.alpha == doctest::Approx(settings.flash->peakAlpha));
    CHECK(feedback.Sample(11.15, 0, settings).edge.alpha == doctest::Approx(settings.flash->peakAlpha / 2));
    CHECK(feedback.Sample(11.31, 0, settings).edge.alpha == 0);
    // A duplicate or late snapshot with the same or an older count does not restart it.
    feedback.Observe(Own(3), LifeState::Alive, Self, 11.2);
    feedback.Observe(Own(2), LifeState::Alive, Self, 11.25);
    CHECK(feedback.Sample(11.31, 0, settings).edge.alpha == 0);
    // Several hits at once start one effect.
    feedback.Observe(Own(6), LifeState::Alive, Self, 12.0);
    CHECK(feedback.Sample(12.0, 0, settings).edge.alpha == doctest::Approx(settings.flash->peakAlpha));
}

TEST_CASE("Hit feedback: after a hit that leaves little HP the edge stays red three seconds, then fades; the flash over it first") {
    const auto settings = ProductSettings();
    LocalHitFeedback feedback;
    feedback.Observe(Own(1), LifeState::Alive, Self, 9.0);
    LifeHitRecord low = Own(1);
    low.low = true;
    feedback.Observe(low, LifeState::Alive, Self, 9.5);
    CHECK_MESSAGE(feedback.Sample(9.5, 0, settings).edge.alpha == 0, "[pvp-hud-low-edge] little HP without a new hit (a join): nothing");
    low.attackers.push_back(EastAttacker);
    feedback.Observe(low, LifeState::Alive, Self, 10.0);
    CHECK_MESSAGE(feedback.Sample(10.0, 0, settings).edge.clearShare == settings.flash->clearShare, "[pvp-hud-low-edge] the flash first");
    for (const double at : {10.3, 11.5, 12.99}) {
        const auto edge = feedback.Sample(at, 0, settings).edge;
        CHECK_MESSAGE((edge.alpha == settings.low->peakAlpha && edge.clearShare == settings.low->clearShare), "[pvp-hud-low-edge] steady at " << at);
    }
    CHECK_MESSAGE(feedback.Sample(13.0 + settings.low->fadeSeconds / 2, 0, settings).edge.alpha == doctest::Approx(settings.low->peakAlpha / 2), "[pvp-hud-low-edge] fades");
    CHECK_MESSAGE(feedback.Sample(13.0 + settings.low->fadeSeconds, 0, settings).edge.alpha == 0, "[pvp-hud-low-edge] gone");
    // A hit that leaves enough: the flash alone.
    LifeHitRecord enough = low;
    enough.low = false;
    enough.attackers.push_back(EastAttacker);
    feedback.Observe(enough, LifeState::Alive, Self, 20.0);
    CHECK_MESSAGE(feedback.Sample(20.5, 0, settings).edge.alpha == 0, "[pvp-hud-low-edge] enough HP");
}

TEST_CASE("Hit feedback is isolated per life and suppressed by death") {
    const auto settings = ProductSettings();
    LocalHitFeedback feedback;
    feedback.Observe(Own(0), LifeState::Alive, Self, 1.0);
    // The first state of a new life, already hit, does not replay.
    feedback.Observe(Own(1, 2), LifeState::Alive, Self, 2.0);
    CHECK(feedback.Sample(2.0, 0, settings).edge.alpha == 0);
    CHECK(feedback.Sample(2.0, 0, settings).directions.empty());
    // The fatal hit shows death only.
    feedback.Observe(Own(2, 2), LifeState::Dead, Self, 3.0);
    const auto dead = feedback.Sample(3.0, 0, settings);
    CHECK(dead.edge.alpha == 0);
    CHECK(dead.directions.empty());
    CHECK(dead.shakePitchRadians == 0);
}

// log-contract: the Client logs each Observe that saw new hits with the owner's
// own reason, so a missing flash can be located in the log.
TEST_CASE("Hit feedback reports what it did with new hits and why") {
    LocalHitFeedback feedback;
    using enum HitFeedbackOutcome;
    // A join without hits, then one with earlier hits in a new life.
    CHECK(feedback.Observe(Own(0), LifeState::Alive, Self, 1.0).outcome == None);
    const auto newLife = feedback.Observe(Own(2, 2), LifeState::Alive, Self, 2.0);
    CHECK(newLife.outcome == SuppressedNewLife);
    CHECK(newLife.hits == 2);
    // New hits while alive play; the same count again is nothing new.
    const auto played = feedback.Observe(Own(4, 2), LifeState::Alive, Self, 3.0);
    CHECK(played.outcome == Played);
    CHECK(played.hits == 2);
    CHECK(feedback.Observe(Own(4, 2), LifeState::Alive, Self, 3.1).outcome == None);
    // The fatal hit is suppressed by death.
    const auto dead = feedback.Observe(Own(5, 2), LifeState::Dead, Self, 4.0);
    CHECK(dead.outcome == SuppressedDead);
    CHECK(dead.hits == 1);
    CHECK(feedback.Observe(Own(5, 2), LifeState::Dead, Self, 4.1).outcome == None);
}

TEST_CASE("Hit direction points at the attacker from the same snapshot and turns with the view") {
    const auto settings = ProductSettings();
    LocalHitFeedback feedback;
    feedback.Observe(Own(0), LifeState::Alive, Self, 0.0);
    feedback.Observe(Own(1), LifeState::Alive, Self, 1.0);
    // Yaw turns +Z toward +X: an attacker at +X is to the right while facing +Z.
    const auto ahead = feedback.Sample(1.0, 0, settings);
    REQUIRE(ahead.directions.size() == 1);
    CHECK(ahead.directions[0].radians == doctest::Approx(std::numbers::pi / 2));
    CHECK(ahead.directions[0].alpha == doctest::Approx(1));
    // Turning toward the attacker puts it ahead.
    const auto turned = feedback.Sample(1.5, static_cast<float>(std::numbers::pi / 2), settings);
    REQUIRE(turned.directions.size() == 1);
    CHECK(std::abs(turned.directions[0].radians) < 1e-6F);
    CHECK(turned.directions[0].alpha == doctest::Approx(0.5));
    CHECK(feedback.Sample(2.01, 0, settings).directions.empty());

    LocalHitFeedback absent, same;
    absent.Observe(Own(0), LifeState::Alive, Self, 0.0);
    absent.Observe(Own(1, 1, std::nullopt), LifeState::Alive, Self, 1.0);
    CHECK(absent.Sample(1.0, 0, settings).directions.empty());
    CHECK(absent.Sample(1.0, 0, settings).edge.alpha > 0);
    same.Observe(Own(0), LifeState::Alive, Self, 0.0);
    same.Observe(Own(1, 1, Self), LifeState::Alive, Self, 1.0);
    CHECK(same.Sample(1.0, 0, settings).directions.empty());
}

TEST_CASE("Hit direction: each new hit points at its own attacker and fades from its own observation") {
    const auto settings = ProductSettings();
    LocalHitFeedback feedback;
    feedback.Observe(Own(0), LifeState::Alive, Self, 0.0);
    // Two attackers' hits in one state (two shooters within one round trip): one effect, two directions.
    LifeHitRecord two{.lifeGeneration = 1, .attackers = {EastAttacker, NorthAttacker}};
    CHECK(feedback.Observe(two, LifeState::Alive, Self, 1.0).hits == 2);
    const auto both = feedback.Sample(1.0, 0, settings);
    REQUIRE_MESSAGE(both.directions.size() == 2, "[pvp-hit-direction-each] one direction per new hit");
    CHECK(both.directions[0].radians == doctest::Approx(std::numbers::pi / 2));
    CHECK(std::abs(both.directions[1].radians) < 1e-6F);
    // A later hit adds its own; the earlier two keep fading from their own start.
    two.attackers.push_back(EastAttacker);
    feedback.Observe(two, LifeState::Alive, Self, 1.5);
    const auto three = feedback.Sample(1.5, 0, settings);
    REQUIRE(three.directions.size() == 3);
    CHECK(three.directions[0].alpha == doctest::Approx(0.5));
    CHECK(three.directions[2].alpha == doctest::Approx(1));
    const auto later = feedback.Sample(2.2, 0, settings);
    REQUIRE_MESSAGE(later.directions.size() == 1, "the first two faded, the third still shows");
    // A hit whose attacker is not in the state has no direction; the others are kept.
    two.attackers.push_back(std::nullopt);
    feedback.Observe(two, LifeState::Alive, Self, 2.3);
    CHECK(feedback.Sample(2.3, 0, settings).directions.size() == 1);
}

TEST_CASE("Hit shake reaches only the camera: sent view angles are bit-identical with and without it") {
    const auto settings = ProductSettings();
    LocalHitFeedback hits;
    hits.Observe(Own(0), LifeState::Alive, Self, 0.0);
    ClientView shaken, still;
    shaken.Reset(0.3F, -0.2F);
    still.Reset(0.3F, -0.2F);
    const std::vector<std::pair<float, float>> mouse{{12.0F, -4.0F}, {0.0F, 0.0F}, {-30.0F, 9.0F}, {7.0F, 7.0F}, {500.0F, -900.0F}, {-3.0F, 2.0F}, {0.0F, 1.0F}};
    double now = 1.0;
    bool shook = false;
    for (std::size_t frame = 0; frame < mouse.size(); ++frame, now += 1.0 / 60) {
        if (frame == 1) hits.Observe(Own(1), LifeState::Alive, Self, now);
        shaken.Turn(mouse[frame].first, mouse[frame].second);
        still.Turn(mouse[frame].first, mouse[frame].second);
        const auto sample = hits.Sample(now, shaken.Input().yaw, settings);
        shaken.Present(sample);
        still.Present({});
        CAPTURE(frame);
        // Bit-identical inputs: what Advance and SubmitAction send.
        CHECK(shaken.Input().yaw == still.Input().yaw);
        CHECK(shaken.Input().pitch == still.Input().pitch);
        // The camera alone carries the shake.
        CHECK(shaken.Camera().yaw == still.Camera().yaw);
        CHECK(shaken.Camera().pitch == shaken.Input().pitch + sample.shakePitchRadians);
        CHECK(shaken.Camera().roll == sample.shakeRollRadians);
        shook = shook || sample.shakePitchRadians != 0;
    }
    CHECK(shook);
    // After the shake fades the camera equals the view again.
    shaken.Present(hits.Sample(now + 1.0, shaken.Input().yaw, settings));
    CHECK(shaken.Camera().pitch == shaken.Input().pitch);
    CHECK(shaken.Camera().roll == 0);
}

TEST_CASE("Client view turns by mouse counts, wraps yaw and clamps pitch") {
    ClientView view;
    view.Reset(0, 0);
    view.Turn(100, -40);
    CHECK(view.Input().yaw == doctest::Approx(0.25));
    CHECK(view.Input().pitch == doctest::Approx(-0.1));
    view.Turn(0, 1e6F);
    CHECK(view.Input().pitch == MaximumPitchRadians);
    view.Turn(0, -1e6F);
    CHECK(view.Input().pitch == -MaximumPitchRadians);
    view.Reset(3.1F, 0);
    view.Turn(40, 0);
    CHECK(view.Input().yaw < 0);
    CHECK(view.Input().yaw == doctest::Approx(3.2 - 2 * std::numbers::pi).epsilon(1e-5));
}

// The settings are read through the game's own JSON field reading (GYO2's json
// Module in place of master's nlohmann): a number left out is an error, never
// a neighbouring member's value.
TEST_CASE("Hit feedback settings reject a missing number") {
    auto text = ProductSettingsText();
    const std::string seconds = ", \"seconds\": 0.25";
    const auto at = text.find(seconds);
    REQUIRE(at != std::string::npos);
    text.erase(at, seconds.size());
    std::string error;
    CHECK_FALSE(ParseHitFeedbackSettings(text, error));
    CHECK(error.find("seconds") != std::string::npos);
}

TEST_CASE("Hit marker: a newer own shot that hit a player shows it, the head in its colour; the first record seen never") {
    const HitFeedbackSettings::HitMarker settings = *ProductSettings().hitMarker;
    HitMarker marker;
    // The first record seen (before this Client looked), a hit: not shown.
    marker.Observe(10, true, false, 1.0);
    CHECK(marker.Sample(1.0, settings).alpha == 0.0F);
    // A newer miss: nothing.
    marker.Observe(12, false, false, 2.0);
    CHECK(marker.Sample(2.0, settings).alpha == 0.0F);
    // A newer hit: shown at once, fading over its seconds.
    marker.Observe(14, true, false, 3.0);
    CHECK(marker.Sample(3.0, settings).alpha == doctest::Approx(1.0F));
    CHECK_FALSE(marker.Sample(3.0, settings).head);
    CHECK(marker.Sample(3.0 + settings.seconds / 2, settings).alpha == doctest::Approx(0.5F));
    CHECK(marker.Sample(3.0 + settings.seconds, settings).alpha == 0.0F);
    // The same record again (a later state of it) does not start it again.
    marker.Observe(14, true, false, 4.0);
    CHECK(marker.Sample(4.0, settings).alpha == 0.0F);
    // A head: the head colour.
    marker.Observe(20, true, true, 5.0);
    CHECK(marker.Sample(5.0, settings).alpha == doctest::Approx(1.0F));
    CHECK(marker.Sample(5.0, settings).head);
    // A newer miss while it shows does not take it away.
    marker.Observe(21, false, false, 5.05);
    CHECK(marker.Sample(5.05, settings).alpha > 0.0F);
    CHECK(marker.Sample(5.05, settings).head);
}

TEST_CASE("Hit marker: a kill confirmed while its shot's marker shows turns it into the kill's, for the kill's seconds") {
    const HitFeedbackSettings::HitMarker settings = *ProductSettings().hitMarker;
    const double marker = settings.seconds;
    const double kill = settings.kill->seconds;
    HitMarker m;
    m.Observe(10, false, false, 0.0);  // the first record seen
    CHECK_MESSAGE(m.Observe(14, true, false, 1.0), "[pvp-kill-marker-marked] a newer hit is the marked shot");
    CHECK_FALSE(m.Sample(1.0, settings).kill);
    // Confirmed a frame later (the target's state came after the shot's).
    m.ConfirmKill(14, 1.02, settings);
    const HitMarkerSample confirmed = m.Sample(1.02, settings);
    CHECK_MESSAGE(confirmed.kill, "[pvp-kill-marker]");
    CHECK(confirmed.alpha == doctest::Approx(1.0F));
    // Shown for the kill's seconds from the confirmation.
    CHECK_MESSAGE(m.Sample(1.02 + kill / 2, settings).alpha == doctest::Approx(0.5F), "[pvp-kill-marker-seconds]");
    CHECK(m.Sample(1.02 + kill, settings).alpha == 0.0F);
    // A kill on the head: still the kill's (the head kept for the sample).
    m.Observe(20, true, true, 5.0);
    CHECK_FALSE(m.Sample(5.0, settings).kill);
    m.ConfirmKill(20, 5.0, settings);
    CHECK(m.Sample(5.0, settings).kill);
    CHECK(m.Sample(5.0, settings).head);
    // An older shot's confirmation: nothing.
    m.Observe(30, true, false, 8.0);
    m.ConfirmKill(20, 8.0, settings);
    CHECK_MESSAGE(!m.Sample(8.0, settings).kill, "[pvp-kill-marker-old-shot]");
    // After a newer shot that missed (the marked shot's marker still shows) its kill is still confirmed: rapid fire.
    m.Observe(31, false, false, 8.01);
    m.ConfirmKill(30, 8.02, settings);
    CHECK_MESSAGE(m.Sample(8.02, settings).kill, "[pvp-kill-marker-after-miss]");
    // Confirmed after the shot's marker went away: not shown.
    m.Observe(40, true, false, 10.0);
    m.ConfirmKill(40, 10.0 + marker, settings);
    CHECK_MESSAGE(!m.Sample(10.0 + marker, settings).kill, "[pvp-kill-marker-late]");
    // The first record seen, a kill: never shown.
    HitMarker fresh;
    fresh.Observe(50, true, false, 12.0);
    fresh.ConfirmKill(50, 12.0, settings);
    CHECK_MESSAGE(fresh.Sample(12.0, settings).alpha == 0.0F, "[pvp-kill-marker-first-record]");
}

TEST_CASE("Hit feedback settings: the kill's colour and seconds") {
    const HitFeedbackSettings settings = ProductSettings();
    CHECK(settings.hitMarker->kill->seconds == doctest::Approx(0.6));
    CHECK(settings.hitMarker->kill->color != settings.hitMarker->color);
    CHECK(settings.hitMarker->kill->color != settings.hitMarker->headColor);
    const auto text = ProductSettingsText();
    for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
             {"\"kill\"", "\"killed\""},
             {"\"color\": [1.0, 0.231, 0.149]", "\"color\": [1.0, 0.231]"},
             {"\"color\": [1.0, 0.231, 0.149]", "\"color\": [1.0, 1.231, 0.149]"},
             {"\"seconds\": 0.6 } }", "\"seconds\": 0 } }"}}) {
        CAPTURE(to);
        auto changed = text;
        const auto at = changed.find(from);
        REQUIRE(at != std::string::npos);
        changed.replace(at, from.size(), to);
        std::string error;
        CHECK_MESSAGE(!ParseHitFeedbackSettings(changed, error), "[pvp-kill-settings]");
        CHECK_FALSE(error.empty());
    }
}

// A section the file does not have is an effect that does not show, told once (required-assets-fix declaration 4.1
// G6); a section it has is read whole, and a member it does not know is still an error.
TEST_CASE("Hit feedback settings: a section left out does not show and is told; a section kept is read whole") {
    const auto text = ProductSettingsText();
    std::string error;
    const auto shipped = ParseHitFeedbackSettings(text, error);
    REQUIRE_MESSAGE(shipped, error);
    CHECK_MESSAGE(LeftOut(*shipped).empty(), "[pvp-hit-feedback-omitted] the shipped file has every section");

    auto changed = text;
    const auto flashAt = changed.find("  \"flash\"");
    REQUIRE(flashAt != std::string::npos);
    changed.erase(flashAt, changed.find('\n', flashAt) + 1 - flashAt);
    const std::string kill = ",\n                  \"kill\": { \"color\": [1.0, 0.231, 0.149], \"seconds\": 0.6 }";
    const auto killAt = changed.find(kill);
    REQUIRE(killAt != std::string::npos);
    changed.erase(killAt, kill.size());
    const auto settings = ParseHitFeedbackSettings(changed, error);
    REQUIRE_MESSAGE(settings, error);
    CHECK_FALSE_MESSAGE(settings->flash, "[pvp-hit-feedback-section-optional]");
    REQUIRE(settings->hitMarker);
    CHECK_FALSE_MESSAGE(settings->hitMarker->kill, "[pvp-hit-feedback-section-optional]");
    CHECK(settings->direction);
    const std::vector<std::string> leftOut = LeftOut(*settings);
    REQUIRE_MESSAGE(leftOut.size() == 2, "[pvp-hit-feedback-omitted] each section left out is told once");
    CHECK(leftOut[0].find("the flash section") != std::string::npos);
    CHECK(leftOut[1].find("the hit_marker.kill section") != std::string::npos);

    // No flash: a hit shows none, the rest still plays.
    LocalHitFeedback feedback;
    feedback.Observe(Own(0), LifeState::Alive, Self, 10.0);
    feedback.Observe(Own(1), LifeState::Alive, Self, 11.0);
    const HitFeedbackSample sample = feedback.Sample(11.1, 0, *settings);
    CHECK_MESSAGE(sample.edge.alpha == 0.0F, "[pvp-hit-feedback-section-optional] no flash section: no flash");
    CHECK(sample.directions.size() == 1);
    // No kill section: a kill leaves the marker as it is.
    HitMarker marker;
    marker.Observe(1, false, false, 1.0);
    REQUIRE(marker.Observe(2, true, false, 2.0));
    marker.ConfirmKill(2, 2.1, *settings->hitMarker);
    CHECK_FALSE_MESSAGE(marker.Sample(2.1, *settings->hitMarker).kill, "[pvp-hit-feedback-section-optional] no kill section: no kill marker");
    CHECK(marker.Sample(2.1, *settings->hitMarker).alpha > 0.0F);

    // A member it does not know is an error, as a section it has but half.
    auto unknown = text;
    unknown.replace(unknown.find("\"peak_alpha\""), std::string("\"peak_alpha\"").size(), "\"peak\"");
    CHECK_FALSE(ParseHitFeedbackSettings(unknown, error));
    CHECK(error.find("peak_alpha") != std::string::npos);
    auto extra = text;
    extra.insert(extra.find("\"flash\""), "\"glow\": {}, ");
    CHECK_FALSE_MESSAGE(ParseHitFeedbackSettings(extra, error), "[pvp-hit-feedback-unknown-member]");
    CHECK(error.find("glow") != std::string::npos);
}
