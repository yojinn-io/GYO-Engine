#include "object_fps_pvp/present/Overhead.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "data/JsonFields.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace Json = GYO::Engine::Json;

namespace {

std::array<float, 3> Color(const Json::Value& value, const std::string& what) {
    const auto array = value.AsArray();
    if (!array || array.value().Size() != 3) throw std::runtime_error(what + " is three components");
    std::array<float, 3> color{};
    std::size_t i = 0;
    for (const auto component : array.value()) {
        color[i] = static_cast<float>(data::Number(component, what));
        if (!std::isfinite(color[i]) || color[i] < 0 || color[i] > 1) throw std::runtime_error(what + "'s components are in [0, 1]");
        ++i;
    }
    return color;
}

float Positive(const Json::ObjectView& object, const std::string& key) {
    const auto number = static_cast<float>(data::Number(data::Member(object, key), key));
    if (!std::isfinite(number) || number <= 0) throw std::runtime_error(key + " is positive");
    return number;
}

double Seconds(const Json::ObjectView& object, const std::string& key) {
    const double seconds = data::Number(data::Member(object, key), key);
    if (!std::isfinite(seconds) || seconds < 0) throw std::runtime_error(key + " is seconds, not negative");
    return seconds;
}

float Fraction(const Json::ObjectView& object, const std::string& key, const bool openAbove) {
    const auto number = static_cast<float>(data::Number(data::Member(object, key), key));
    if (!std::isfinite(number) || number <= 0 || (openAbove ? number >= 1 : number > 1)) {
        throw std::runtime_error(key + (openAbove ? " is in (0, 1)" : " is in (0, 1]"));
    }
    return number;
}

} // namespace

std::optional<OverheadSettings> ParseOverheadSettings(const std::string& text, std::string& error, std::vector<std::string>* omitted) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 2) throw std::runtime_error("unsupported version");
        const auto told = [&](const char* member, const char* effect) {
            if (omitted != nullptr) omitted->push_back(std::string("no '") + member + "': " + effect);
        };
        OverheadSettings settings;
        if (data::HasMember(json, "head_clearance_metres")) {
            const auto clearance = static_cast<float>(data::Number(data::Member(json, "head_clearance_metres"), "head_clearance_metres"));
            if (!std::isfinite(clearance) || clearance < 0) throw std::runtime_error("head_clearance_metres is not negative");
            settings.headClearanceMetres = clearance;
        } else {
            told("head_clearance_metres", "no label shows");
        }
        if (data::HasMember(json, "name")) {
            const auto name = data::AsObject(data::Member(json, "name"), "name");
            OverheadSettings::Name& n = settings.name.emplace();
            n.textPixels = Positive(name, "text_pixels");
            n.color = Color(data::Member(name, "color"), "name.color");
            const auto aim = data::AsObject(data::Member(name, "aim"), "name.aim");
            n.aimLingerSeconds = Seconds(aim, "linger_seconds");
            n.aimFadeSeconds = Seconds(aim, "fade_seconds");
            const auto scale = data::AsObject(data::Member(name, "scale"), "name.scale");
            n.scaleFullMetres = Positive(scale, "full_metres");
            n.scaleMinimum = Fraction(scale, "min_scale", false);
            data::OnlyMembers(name, {"text_pixels", "color", "aim", "scale"}, "name");
            data::OnlyMembers(aim, {"linger_seconds", "fade_seconds"}, "name.aim");
            data::OnlyMembers(scale, {"full_metres", "min_scale"}, "name.scale");
        } else {
            told("name", "no name shows");
        }
        if (data::HasMember(json, "bar")) {
            const auto bar = data::AsObject(data::Member(json, "bar"), "bar");
            OverheadSettings::Bar& b = settings.bar.emplace();
            b.widthPixels = Positive(bar, "width_pixels");
            b.heightPixels = Positive(bar, "height_pixels");
            b.gapPixels = static_cast<float>(data::Number(data::Member(bar, "gap_pixels"), "gap_pixels"));
            if (!std::isfinite(b.gapPixels) || b.gapPixels < 0) throw std::runtime_error("gap_pixels is negative");
            b.backColor = Color(data::Member(bar, "back_color"), "bar.back_color");
            b.backAlpha = Fraction(bar, "back_alpha", false);
            b.fillColor = Color(data::Member(bar, "fill_color"), "bar.fill_color");
            b.lowColor = Color(data::Member(bar, "low_color"), "bar.low_color");
            data::OnlyMembers(bar, {"width_pixels", "height_pixels", "gap_pixels", "back_color", "back_alpha", "fill_color", "low_color"}, "bar");
        } else {
            told("bar", "no health bar shows");
        }
        if (data::HasMember(json, "engaged")) {
            const auto engaged = data::AsObject(data::Member(json, "engaged"), "engaged");
            settings.engaged = OverheadSettings::Engaged{Fraction(engaged, "low_health", true), Seconds(engaged, "hold_seconds"),
                                                         Seconds(engaged, "fade_seconds")};
            data::OnlyMembers(engaged, {"low_health", "hold_seconds", "fade_seconds"}, "engaged");
        } else {
            told("engaged", "a health bar shows only where it always does");
        }
        data::OnlyMembers(json, {"version", "head_clearance_metres", "name", "bar", "engaged"}, "the settings");
        return settings;
    } catch (const std::exception& exception) {
        error = "overhead settings: " + std::string(exception.what());
        return std::nullopt;
    }
}

float HealthFraction(const std::uint32_t milliPoints, const std::uint32_t wholeMilliPoints) noexcept {
    const std::uint32_t whole = sim::DisplayPoints(wholeMilliPoints);
    if (whole == 0) return 0.0F;
    const std::uint32_t left = sim::DisplayPoints(milliPoints);
    return left >= whole ? 1.0F : static_cast<float>(left) / static_cast<float>(whole);
}

float OverheadBarAlpha(const OverheadPolicy policy, const std::optional<float> health, const std::optional<double> lastOwnHit,
                       const double nowSeconds, const OverheadSettings& settings) noexcept {
    if (!health || !settings.bar) return 0.0F;
    if (policy == OverheadPolicy::Always) return 1.0F;
    if (!settings.engaged) return 0.0F;
    const OverheadSettings::Engaged& engaged = *settings.engaged;
    if (*health <= engaged.lowHealth) return 1.0F;
    if (!lastOwnHit) return 0.0F;
    const double since = nowSeconds - *lastOwnHit;
    if (since <= engaged.holdSeconds) return 1.0F;
    const double fading = since - engaged.holdSeconds;
    if (fading >= engaged.fadeSeconds) return 0.0F;
    return static_cast<float>(1.0 - fading / engaged.fadeSeconds);
}

float AimedNameAlpha(const std::optional<double> lastAimed, const double nowSeconds, const OverheadSettings& settings) noexcept {
    if (!lastAimed || !settings.name) return 0.0F;
    const OverheadSettings::Name& name = *settings.name;
    const double since = nowSeconds - *lastAimed;
    if (since <= name.aimLingerSeconds) return 1.0F;
    const double fading = since - name.aimLingerSeconds;
    if (fading >= name.aimFadeSeconds) return 0.0F;
    return static_cast<float>(1.0 - fading / name.aimFadeSeconds);
}

float NameScale(const float distanceMetres, const OverheadSettings& settings) noexcept {
    if (!settings.name || !(distanceMetres > settings.name->scaleFullMetres)) return 1.0F;
    return std::max(settings.name->scaleFullMetres / distanceMetres, settings.name->scaleMinimum);
}

} // namespace object_fps_pvp::present
