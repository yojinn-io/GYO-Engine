#include "object_fps_pvp/present/InventoryTooltip.hpp"

#include <algorithm>
#include <cmath>

namespace object_fps_pvp::present {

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
