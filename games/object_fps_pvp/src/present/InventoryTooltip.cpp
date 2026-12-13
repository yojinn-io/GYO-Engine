#include "object_fps_pvp/present/InventoryTooltip.hpp"

#include "data/JsonFields.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace Json = GYO::Engine::Json;

namespace {

float NotNegative(const Json::Value& value, const std::string& what) {
    const auto number = static_cast<float>(data::Number(value, what));
    if (!std::isfinite(number) || number < 0) throw std::runtime_error(what + " is negative or not a number");
    return number;
}

} // namespace

std::optional<InventorySettings> ParseInventorySettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "tooltip"}, "the settings");
        InventorySettings settings;
        if (!data::HasMember(json, "tooltip")) return settings;
        const auto tooltip = data::AsObject(data::Member(json, "tooltip"), "tooltip");
        data::OnlyMembers(tooltip, {"delay_seconds", "rearm_pixels", "offset_pixels"}, "tooltip");
        TooltipSettings made;
        made.delaySeconds = NotNegative(data::Member(tooltip, "delay_seconds"), "tooltip.delay_seconds");
        made.rearmPixels = NotNegative(data::Member(tooltip, "rearm_pixels"), "tooltip.rearm_pixels");
        const auto offset = data::Member(tooltip, "offset_pixels").AsArray();
        if (!offset || offset.value().Size() != 2) throw std::runtime_error("tooltip.offset_pixels is two numbers");
        std::size_t axis = 0;
        for (const auto component : offset.value()) made.offsetPixels[axis++] = NotNegative(component, "tooltip.offset_pixels");
        settings.tooltip = made;
        return settings;
    } catch (const std::exception& exception) {
        error = "inventory settings: " + std::string(exception.what());
        return std::nullopt;
    }
}

std::vector<std::string> LeftOut(const InventorySettings& settings) {
    if (settings.tooltip) return {};
    return {"the tooltip (no tooltip shows)"};
}

TooltipWait FollowHover(const TooltipWait& wait, const std::optional<TooltipHover>& hover, const double now, const TooltipSettings& settings) {
    if (!hover) return {};
    if (wait.began && wait.began->holder == hover->holder && wait.began->slot == hover->slot &&
        std::hypot(hover->x - wait.began->x, hover->y - wait.began->y) <= settings.rearmPixels) {
        return wait;
    }
    return TooltipWait{hover, now};
}

bool TooltipShows(const TooltipWait& wait, const double now, const TooltipSettings& settings) {
    return wait.began.has_value() && now - wait.since >= settings.delaySeconds;
}

std::array<float, 2> PlaceTooltip(const std::array<float, 2> pointer, const std::array<float, 2> size, const std::array<float, 2> page,
                                  const TooltipSettings& settings) {
    std::array<float, 2> at{};
    for (std::size_t axis = 0; axis < 2; ++axis) {
        const float after = pointer[axis] + settings.offsetPixels[axis];
        const float before = pointer[axis] - settings.offsetPixels[axis] - size[axis];
        if (after + size[axis] <= page[axis]) {
            at[axis] = after;
        } else if (before >= 0.0F) {
            at[axis] = before;
        } else {
            at[axis] = std::max(0.0F, page[axis] - size[axis]);
        }
    }
    return at;
}

TooltipContent TooltipOf(const UiLines& lines, const sim::ItemDefinition& item, const std::uint32_t rounds, const std::uint32_t count,
                         const std::span<const sim::ItemLook> looks) {
    TooltipContent content;
    content.label = ItemLabel(lines, item.name.text, rounds, count);
    if (item.description) content.description = item.description->text;
    const auto look = std::find_if(looks.begin(), looks.end(), [&](const sim::ItemLook& found) { return found.id == item.id; });
    const sim::ItemLook shown = look != looks.end() ? *look : sim::ItemLook{};
    content.swatch = {shown.color.x, shown.color.y, shown.color.z};
    return content;
}

} // namespace object_fps_pvp::present
