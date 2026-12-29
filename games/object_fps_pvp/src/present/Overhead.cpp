#include "object_fps_pvp/present/Overhead.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "data/JsonFields.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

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

std::optional<OverheadSettings> ParseOverheadSettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 3) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "head_clearance_metres", "plate", "name", "bar", "engaged"}, "the settings");
        OverheadSettings settings;
        std::optional<float> clearance;
        if (data::HasMember(json, "head_clearance_metres")) {
            clearance = static_cast<float>(data::Number(data::Member(json, "head_clearance_metres"), "head_clearance_metres"));
            if (!std::isfinite(*clearance) || *clearance < 0) throw std::runtime_error("head_clearance_metres is not negative");
        }
        std::optional<OverheadSettings::Name> readName;
        std::optional<OverheadSettings::Bar> readBar;
        if (data::HasMember(json, "name")) {
            const auto name = data::AsObject(data::Member(json, "name"), "name");
            OverheadSettings::Name& n = readName.emplace();
            n.textPixels = Positive(name, "text_pixels");
            n.maxWidthPixels = Positive(name, "max_width_pixels");
            n.color = Color(data::Member(name, "color"), "name.color");
            const auto aim = data::AsObject(data::Member(name, "aim"), "name.aim");
            n.aimLingerSeconds = Seconds(aim, "linger_seconds");
            n.aimFadeSeconds = Seconds(aim, "fade_seconds");
            const auto scale = data::AsObject(data::Member(name, "scale"), "name.scale");
            n.scaleFullMetres = Positive(scale, "full_metres");
            n.scaleMinimum = Fraction(scale, "min_scale", false);
            data::OnlyMembers(name, {"text_pixels", "max_width_pixels", "color", "aim", "scale"}, "name");
            data::OnlyMembers(aim, {"linger_seconds", "fade_seconds"}, "name.aim");
            data::OnlyMembers(scale, {"full_metres", "min_scale"}, "name.scale");
        }
        if (data::HasMember(json, "bar")) {
            const auto bar = data::AsObject(data::Member(json, "bar"), "bar");
            OverheadSettings::Bar& b = readBar.emplace();
            b.widthPixels = Positive(bar, "width_pixels");
            b.heightPixels = Positive(bar, "height_pixels");
            b.gapPixels = static_cast<float>(data::Number(data::Member(bar, "gap_pixels"), "gap_pixels"));
            if (!std::isfinite(b.gapPixels) || b.gapPixels < 0) throw std::runtime_error("gap_pixels is negative");
            b.backColor = Color(data::Member(bar, "back_color"), "bar.back_color");
            b.backAlpha = Fraction(bar, "back_alpha", false);
            b.fillColor = Color(data::Member(bar, "fill_color"), "bar.fill_color");
            b.lowColor = Color(data::Member(bar, "low_color"), "bar.low_color");
            data::OnlyMembers(bar, {"width_pixels", "height_pixels", "gap_pixels", "back_color", "back_alpha", "fill_color", "low_color"}, "bar");
        }
        if (data::HasMember(json, "engaged")) {
            const auto engaged = data::AsObject(data::Member(json, "engaged"), "engaged");
            settings.engaged = OverheadSettings::Engaged{Fraction(engaged, "low_health", true), Seconds(engaged, "hold_seconds"),
                                                         Seconds(engaged, "fade_seconds")};
            data::OnlyMembers(engaged, {"low_health", "hold_seconds", "fade_seconds"}, "engaged");
        }
        // The height places the name and the bar: written with either of them, it is needed (no default: how high
        // over a head depends on the heads).
        if (readName || readBar) {
            if (!clearance) throw std::runtime_error("head_clearance_metres is needed with a name or a bar");
            const auto plate = data::AsObject(data::Member(json, "plate"), "plate");
            OverheadSettings::Plate p{.color = Color(data::Member(plate, "color"), "plate.color"), .alpha = Fraction(plate, "alpha", false)};
            for (const auto& [key, into] : {std::pair{"pad_top_pixels", &p.padTopPixels}, {"pad_side_pixels", &p.padSidePixels}, {"pad_bottom_pixels", &p.padBottomPixels},
                                            {"radius_pixels", &p.radiusPixels}, {"bar_pad_pixels", &p.barPadPixels}, {"bar_radius_pixels", &p.barRadiusPixels}}) {
                *into = Positive(plate, key);
            }
            data::OnlyMembers(plate, {"color", "alpha", "pad_top_pixels", "pad_side_pixels", "pad_bottom_pixels", "radius_pixels", "bar_pad_pixels", "bar_radius_pixels"}, "plate");
            settings.label = OverheadSettings::Label{*clearance, p, std::move(readName), std::move(readBar)};
        }
        return settings;
    } catch (const std::exception& exception) {
        error = "overhead settings: " + std::string(exception.what());
        return std::nullopt;
    }
}

std::vector<std::string> LeftOut(const OverheadSettings& settings) {
    std::vector<std::string> lines;
    if (!settings.label || !settings.label->name) lines.emplace_back("the name section (no name shows)");
    if (!settings.label || !settings.label->bar) lines.emplace_back("the bar section (no health bar shows)");
    if (!settings.engaged) lines.emplace_back("the engaged section (a health bar shows only where it always does)");
    return lines;
}

float HealthFraction(const std::uint32_t milliPoints, const std::uint32_t wholeMilliPoints) noexcept {
    const std::uint32_t whole = sim::DisplayPoints(wholeMilliPoints);
    if (whole == 0) return 0.0F;
    const std::uint32_t left = sim::DisplayPoints(milliPoints);
    return left >= whole ? 1.0F : static_cast<float>(left) / static_cast<float>(whole);
}

float OverheadBarAlpha(const OverheadPolicy policy, const std::optional<float> health, const std::optional<double> lastOwnHit,
                       const double nowSeconds, const std::optional<OverheadSettings::Engaged>& engaged) noexcept {
    if (!health) return 0.0F;
    if (policy == OverheadPolicy::Always) return 1.0F;
    if (!engaged) return 0.0F;
    if (*health <= engaged->lowHealth) return 1.0F;
    if (!lastOwnHit) return 0.0F;
    const double since = nowSeconds - *lastOwnHit;
    if (since <= engaged->holdSeconds) return 1.0F;
    const double fading = since - engaged->holdSeconds;
    if (fading >= engaged->fadeSeconds) return 0.0F;
    return static_cast<float>(1.0 - fading / engaged->fadeSeconds);
}

float AimedNameAlpha(const std::optional<double> lastAimed, const double nowSeconds, const OverheadSettings::Name& name) noexcept {
    if (!lastAimed) return 0.0F;
    const double since = nowSeconds - *lastAimed;
    if (since <= name.aimLingerSeconds) return 1.0F;
    const double fading = since - name.aimLingerSeconds;
    if (fading >= name.aimFadeSeconds) return 0.0F;
    return static_cast<float>(1.0 - fading / name.aimFadeSeconds);
}

float NameScale(const float distanceMetres, const OverheadSettings::Name& name) noexcept {
    if (!(distanceMetres > name.scaleFullMetres)) return 1.0F;
    return std::max(name.scaleFullMetres / distanceMetres, name.scaleMinimum);
}

} // namespace object_fps_pvp::present
