#include "object_fps_pvp/present/FocusCard.hpp"

#include "data/JsonFields.hpp"

#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace Json = GYO::Engine::Json;

namespace {

float NotNegative(const Json::ObjectView& object, const std::string& key, const std::string& what) {
    const auto number = static_cast<float>(data::Number(data::Member(object, key), what));
    if (!std::isfinite(number) || number < 0) throw std::runtime_error(what + " is not negative");
    return number;
}

std::array<float, 3> ReadColor(const Json::ObjectView& object, const std::string& key) {
    const auto color = data::Member(object, "color").AsArray();
    if (!color || color.value().Size() != 3) throw std::runtime_error(key + ".color is three components");
    std::array<float, 3> read{};
    std::size_t i = 0;
    for (const auto component : color.value()) {
        read[i] = static_cast<float>(data::Number(component, key + ".color"));
        if (!std::isfinite(read[i]) || read[i] < 0 || read[i] > 1) throw std::runtime_error(key + ".color's components are in [0, 1]");
        ++i;
    }
    return read;
}

FocusCardSettings::Text ReadText(const Json::ObjectView& json, const std::string& key) {
    const auto object = data::AsObject(data::Member(json, key), key);
    data::OnlyMembers(object, {"text_pixels", "color"}, key);
    FocusCardSettings::Text text;
    text.textPixels = data::Positive(data::Member(object, "text_pixels"), key + ".text_pixels");
    text.color = ReadColor(object, key);
    return text;
}

FocusCardSettings::Ring ReadRing(const Json::ObjectView& json, const std::string& key) {
    const auto object = data::AsObject(data::Member(json, key), key);
    data::OnlyMembers(object, {"radius_pixels", "thickness_pixels", "rest_alpha", "color"}, key);
    FocusCardSettings::Ring ring;
    ring.radiusPixels = data::Positive(data::Member(object, "radius_pixels"), key + ".radius_pixels");
    ring.thicknessPixels = data::Positive(data::Member(object, "thickness_pixels"), key + ".thickness_pixels");
    ring.restAlpha = NotNegative(object, "rest_alpha", key + ".rest_alpha");
    if (ring.restAlpha > 1) throw std::runtime_error(key + ".rest_alpha is at most 1");
    ring.color = ReadColor(object, key);
    return ring;
}

} // namespace

std::optional<FocusCardSettings> ParseFocusCardSettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 2) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "below_crosshair_pixels", "line_gap_pixels", "max_width_pixels", "action", "info", "hold"}, "the settings");
        FocusCardSettings::Layout layout;
        layout.belowCrosshairPixels = NotNegative(json, "below_crosshair_pixels", "below_crosshair_pixels");
        layout.lineGapPixels = NotNegative(json, "line_gap_pixels", "line_gap_pixels");
        layout.maxWidthPixels = data::Positive(data::Member(json, "max_width_pixels"), "max_width_pixels");
        layout.action = ReadText(json, "action");
        layout.info = ReadText(json, "info");
        layout.hold = ReadRing(json, "hold");
        return FocusCardSettings{layout};
    } catch (const std::exception& exception) {
        error = "focus card settings: " + std::string(exception.what());
        return std::nullopt;
    }
}

std::vector<std::string> LeftOut(const FocusCardSettings& settings) {
    if (settings.layout) return {};
    return {"the card (no focus card shows)"};
}

} // namespace object_fps_pvp::present
