#include "object_fps_pvp/present/HitFeedback.hpp"

#include "object_fps_pvp/sim/ViewLimits.hpp"
#include "data/JsonFields.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/math/scalar/Scalar.hpp"

#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

namespace {

std::array<float, 3> Color(const Json::Value& value) {
    const auto array = value.AsArray();
    if (!array || array.value().Size() != 3) throw std::runtime_error("colors are three components");
    std::array<float, 3> color{};
    std::size_t i = 0;
    for (const auto component : array.value()) {
        color[i] = static_cast<float>(data::Number(component, "a color component"));
        if (!std::isfinite(color[i]) || color[i] < 0 || color[i] > 1) throw std::runtime_error("color components are in [0, 1]");
        ++i;
    }
    return color;
}

double Seconds(const Json::Value& value) {
    const auto seconds = data::Number(value, "a duration");
    if (!std::isfinite(seconds) || seconds <= 0) throw std::runtime_error("durations are positive seconds");
    return seconds;
}

float Positive(const Json::Value& value) {
    const auto number = static_cast<float>(data::Number(value, "a size or amplitude"));
    if (!std::isfinite(number) || number <= 0) throw std::runtime_error("sizes and amplitudes are positive");
    return number;
}

// A share above 0, at most 1 (below 1 for one that leaves something).
float Share(const Json::ObjectView& in, const char* key, const bool below = false) {
    const float share = Positive(data::Member(in, key));
    if (share > 1 || (below && share == 1)) throw std::runtime_error(std::string(key) + (below ? " is in (0, 1)" : " is in (0, 1]"));
    return share;
}

// Linear fade from 1 at the start to 0 after the duration.
float Fade(double elapsed, double seconds) {
    return elapsed < 0 || elapsed >= seconds ? 0.0F : static_cast<float>(1.0 - elapsed / seconds);
}

} // namespace

std::optional<HitFeedbackSettings> ParseHitFeedbackSettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 5) throw std::runtime_error("unsupported version");
        // The section of this name, or none (left out: its effect does not show).
        const auto section = [](const Json::ObjectView& in, const char* name) -> std::optional<Json::ObjectView> {
            if (data::HasMember(in, name)) return data::AsObject(data::Member(in, name), name);
            return std::nullopt;
        };
        HitFeedbackSettings settings;
        if (const auto flash = section(json, "flash")) {
            HitFeedbackSettings::Flash& f = settings.flash.emplace();
            f.color = Color(data::Member(*flash, "color"));
            f.peakAlpha = Share(*flash, "peak_alpha");
            f.clearShare = Share(*flash, "clear_share", true);
            f.seconds = Seconds(data::Member(*flash, "seconds"));
            data::OnlyMembers(*flash, {"color", "peak_alpha", "clear_share", "seconds"}, "flash");
        }
        if (const auto low = section(json, "low")) {
            settings.low = HitFeedbackSettings::Low{Color(data::Member(*low, "color")), Share(*low, "peak_alpha"), Share(*low, "clear_share", true),
                                                    Seconds(data::Member(*low, "seconds")), Seconds(data::Member(*low, "fade_seconds"))};
            data::OnlyMembers(*low, {"color", "peak_alpha", "clear_share", "seconds", "fade_seconds"}, "low");
        }
        if (const auto direction = section(json, "direction")) {
            HitFeedbackSettings::Direction& d = settings.direction.emplace();
            d.radiusPixels = Positive(data::Member(*direction, "radius_pixels"));
            d.arcRadians = Math::DegreesToRadians(Positive(data::Member(*direction, "arc_degrees")));
            d.widthPixels = Positive(data::Member(*direction, "width_pixels"));
            d.edgePixels = Positive(data::Member(*direction, "edge_pixels"));
            d.color = Color(data::Member(*direction, "color"));
            d.edgeColor = Color(data::Member(*direction, "edge_color"));
            d.seconds = Seconds(data::Member(*direction, "seconds"));
            data::OnlyMembers(*direction, {"radius_pixels", "arc_degrees", "width_pixels", "edge_pixels", "color", "edge_color", "seconds"}, "direction");
        }
        if (const auto shake = section(json, "shake")) {
            HitFeedbackSettings::Shake& k = settings.shake.emplace();
            k.pitchRadians = Math::DegreesToRadians(Positive(data::Member(*shake, "pitch_degrees")));
            k.rollRadians = Math::DegreesToRadians(Positive(data::Member(*shake, "roll_degrees")));
            k.seconds = Seconds(data::Member(*shake, "seconds"));
            data::OnlyMembers(*shake, {"pitch_degrees", "roll_degrees", "seconds"}, "shake");
        }
        if (const auto marker = section(json, "hit_marker")) {
            HitFeedbackSettings::HitMarker& m = settings.hitMarker.emplace();
            m.fromPixels = Positive(data::Member(*marker, "from_pixels"));
            m.toPixels = Positive(data::Member(*marker, "to_pixels"));
            if (m.toPixels <= m.fromPixels) throw std::runtime_error("the hit marker's to_pixels is beyond its from_pixels");
            m.widthPixels = Positive(data::Member(*marker, "width_pixels"));
            m.edgePixels = Positive(data::Member(*marker, "edge_pixels"));
            m.edgeColor = Color(data::Member(*marker, "edge_color"));
            m.color = Color(data::Member(*marker, "color"));
            m.headColor = Color(data::Member(*marker, "head_color"));
            m.seconds = Seconds(data::Member(*marker, "seconds"));
            if (const auto kill = section(*marker, "kill")) {
                m.kill = HitFeedbackSettings::HitMarker::Kill{Color(data::Member(*kill, "color")), Seconds(data::Member(*kill, "seconds"))};
                data::OnlyMembers(*kill, {"color", "seconds"}, "hit_marker.kill");
            }
            data::OnlyMembers(*marker, {"from_pixels", "to_pixels", "width_pixels", "edge_pixels", "color", "edge_color", "head_color", "seconds", "kill"}, "hit_marker");
        }
        data::OnlyMembers(json, {"version", "flash", "low", "direction", "shake", "hit_marker"}, "the settings");
        return settings;
    } catch (const std::exception& exception) {
        error = "hit feedback settings: " + std::string(exception.what());
        return std::nullopt;
    }
}

HitFeedbackObservation LocalHitFeedback::Observe(const LifeHitRecord& own, const sim::LifeState lifeState,
                                                const Math::Vec3 ownPosition, const double nowSeconds) {
    const auto count = static_cast<std::uint32_t>(own.attackers.size());
    if (!seen_ || own.lifeGeneration != lifeGeneration_) {
        // A join or a new life: remember the state, play nothing old.
        seen_ = true;
        lifeGeneration_ = own.lifeGeneration;
        damageCount_ = count;
        active_ = false;
        bearings_.clear();
        if (count == 0) return {};
        return {HitFeedbackOutcome::SuppressedNewLife, count};
    }
    if (lifeState == sim::LifeState::Dead) {
        const auto hits = count > damageCount_ ? count - damageCount_ : 0U;
        damageCount_ = count;
        active_ = false;
        bearings_.clear();
        if (hits == 0) return {};
        return {HitFeedbackOutcome::SuppressedDead, hits};
    }
    if (count <= damageCount_) return {};
    const auto hits = count - damageCount_;
    active_ = true;
    low_ = own.low;
    startSeconds_ = nowSeconds;
    // Each new hit points at its own attacker.
    for (std::uint32_t i = damageCount_; i < count; ++i) {
        const std::optional<Math::Vec3>& attacker = own.attackers[i];
        if (!attacker) continue;
        const float dx = attacker->x - ownPosition.x;
        const float dz = attacker->z - ownPosition.z;
        // Yaw turns +Z toward +X, so the bearing of (dx, dz) is atan2(dx, dz).
        if (dx * dx + dz * dz > 1e-6F) bearings_.push_back(Bearing{std::atan2(dx, dz), nowSeconds});
    }
    damageCount_ = count;
    return {HitFeedbackOutcome::Played, hits};
}

std::vector<std::string> LeftOut(const HitFeedbackSettings& settings) {
    std::vector<std::string> lines;
    if (!settings.flash) lines.emplace_back("the flash section (the hit flash does not show)");
    if (!settings.low) lines.emplace_back("the low section (the red of a hit that leaves little HP does not show)");
    if (!settings.direction) lines.emplace_back("the direction section (the hit direction does not show)");
    if (!settings.shake) lines.emplace_back("the shake section (the hit shake does not show)");
    if (!settings.hitMarker) {
        lines.emplace_back("the hit_marker section (the hit marker does not show)");
    } else if (!settings.hitMarker->kill) {
        lines.emplace_back("the hit_marker.kill section (the kill's marker does not show)");
    }
    return lines;
}

HitFeedbackSample LocalHitFeedback::Sample(const double nowSeconds, const float viewYaw,
                                           const HitFeedbackSettings& settings) const noexcept {
    HitFeedbackSample sample;
    if (!active_ || !std::isfinite(nowSeconds)) return sample;
    const double elapsed = nowSeconds - startSeconds_;
    if (settings.flash) sample.edge = {settings.flash->peakAlpha * Fade(elapsed, settings.flash->seconds), settings.flash->clearShare, settings.flash->color};
    if (low_ && settings.low && elapsed >= 0) {
        const float stays = elapsed < settings.low->seconds ? 1.0F : Fade(elapsed - settings.low->seconds, settings.low->fadeSeconds);
        const float alpha = settings.low->peakAlpha * stays;
        if (alpha > sample.edge.alpha) sample.edge = {alpha, settings.low->clearShare, settings.low->color};
    }
    if (settings.shake) {
        const float shake = Fade(elapsed, settings.shake->seconds);
        // One damped swing: up and to the side, settling as it fades.
        const float swing = shake * shake;
        sample.shakePitchRadians = -settings.shake->pitchRadians * swing;
        sample.shakeRollRadians = settings.shake->rollRadians * swing;
    }
    if (settings.direction) {
        for (const Bearing& bearing : bearings_) {
            const float alpha = Fade(nowSeconds - bearing.startSeconds, settings.direction->seconds);
            if (alpha > 0) sample.directions.push_back({Math::WrapRadians(bearing.radians - viewYaw), alpha});
        }
    }
    return sample;
}

bool HitMarker::Observe(const std::uint64_t shotTick, const bool hit, const bool head, const double nowSeconds) noexcept {
    if (!seen_) {
        // The record before this Client looked is not shown.
        seen_ = true;
        tick_ = shotTick;
        return false;
    }
    if (shotTick <= tick_) return false;
    tick_ = shotTick;
    if (!hit) return false;
    active_ = true;
    markedTick_ = shotTick;
    head_ = head;
    kill_ = false;
    startSeconds_ = nowSeconds;
    return true;
}

void HitMarker::ConfirmKill(const std::uint64_t shotTick, const double nowSeconds, const HitFeedbackSettings::HitMarker& marker) noexcept {
    if (!active_ || kill_ || shotTick != markedTick_ || !marker.kill) return;
    if (!(nowSeconds - startSeconds_ < marker.seconds)) return;
    kill_ = true;
    startSeconds_ = nowSeconds;
}

HitMarkerSample HitMarker::Sample(const double nowSeconds, const HitFeedbackSettings::HitMarker& marker) const noexcept {
    if (!active_ || !std::isfinite(nowSeconds)) return {};
    if (kill_ && marker.kill) return {Fade(nowSeconds - startSeconds_, marker.kill->seconds), head_, true};
    return {Fade(nowSeconds - startSeconds_, marker.seconds), head_, false};
}

void ClientView::Reset(const float yaw, const float pitch) noexcept {
    view_ = {yaw, pitch};
    shakePitch_ = shakeRoll_ = 0;
}

void ClientView::Turn(const float deltaX, const float deltaY) noexcept {
    view_.yaw = Math::WrapRadians(view_.yaw + deltaX * MouseRadiansPerCount);
    view_.pitch = Math::Clamp(view_.pitch + deltaY * MouseRadiansPerCount,
                              -sim::MaximumPitchRadians, sim::MaximumPitchRadians);
}

void ClientView::Present(const HitFeedbackSample& feedback) noexcept {
    shakePitch_ = feedback.shakePitchRadians;
    shakeRoll_ = feedback.shakeRollRadians;
}

CameraAngles ClientView::Camera() const noexcept {
    return {view_.pitch + shakePitch_, view_.yaw, shakeRoll_};
}

} // namespace object_fps_pvp::present
