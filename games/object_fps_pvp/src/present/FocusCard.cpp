#include "object_fps_pvp/present/FocusCard.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>

namespace object_fps_pvp::present {

namespace Json = GYO::Engine::Json;

namespace {

std::array<float, 3> Color(const Json::ObjectView& object, const std::string& key) {
    const auto color = data::Color(data::Member(object, key), key);
    return {color.x, color.y, color.z};
}

} // namespace

std::optional<FocusCardSettings> ParseFocusCardSettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 4) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "ring"}, "the settings");
        const auto object = data::AsObject(data::Member(json, "ring"), "ring");
        data::OnlyMembers(object, {"radius_pixels", "width_pixels", "edge_pixels", "edge_color", "edge_alpha", "rest_color", "rest_alpha", "hold_color", "reload_color", "use_color"},
                          "ring");
        FocusCardSettings::Ring ring;
        ring.radiusPixels = data::Positive(data::Member(object, "radius_pixels"), "ring.radius_pixels");
        ring.widthPixels = data::Positive(data::Member(object, "width_pixels"), "ring.width_pixels");
        ring.edgePixels = data::Positive(data::Member(object, "edge_pixels"), "ring.edge_pixels");
        ring.edgeColor = Color(object, "edge_color");
        ring.edgeAlpha = data::Share(data::Member(object, "edge_alpha"), "ring.edge_alpha");
        ring.restColor = Color(object, "rest_color");
        ring.restAlpha = data::Share(data::Member(object, "rest_alpha"), "ring.rest_alpha");
        ring.holdColor = Color(object, "hold_color");
        ring.reloadColor = Color(object, "reload_color");
        ring.useColor = Color(object, "use_color");
        return FocusCardSettings{ring};
    } catch (const std::exception& exception) {
        error = "focus card settings: " + std::string(exception.what());
        return std::nullopt;
    }
}

std::vector<std::string> LeftOut(const FocusCardSettings& settings) {
    if (settings.ring) return {};
    return {"the ring (neither a hold, a reload nor a use shows how far it is)"};
}

CardSays CardSaysOf(const CardMoment& moment) noexcept {
    if (moment.notice && moment.failed) return CardSays::Notice;
    if (moment.thing) return CardSays::Thing;
    if (moment.notice) return CardSays::Notice;
    if (moment.effect) return CardSays::Effect;
    if (!moment.magazine || moment.rounds > 0) return CardSays::Nothing;
    if (moment.carried == 0) return moment.dry && moment.mayFire ? CardSays::NoRounds : CardSays::Nothing;
    return moment.mayReload && !moment.reloading ? CardSays::Reload : CardSays::Nothing;
}

} // namespace object_fps_pvp::present
