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

// Two numbers, each not negative.
std::array<float, 2> Pair(const Json::Value& value, const std::string& what) {
    const auto list = value.AsArray();
    if (!list || list.value().Size() != 2) throw std::runtime_error(what + " is two numbers");
    std::array<float, 2> pair{};
    std::size_t axis = 0;
    for (const auto component : list.value()) pair[axis++] = NotNegative(component, what);
    return pair;
}

// The most columns or rows of a grid: far above what a page shows, so a page's size stays a small number.
constexpr std::uint64_t kMaxGridSide = 64;

SlotGrid GridOf(const Json::ObjectView& grids, const std::string& name) {
    const std::string what = "grids." + name;
    const auto json = data::AsObject(data::Member(grids, name), what);
    data::OnlyMembers(json, {"columns", "rows", "step"}, what);
    const auto side = [&](const std::string& member) {
        const std::uint64_t count = data::Unsigned(data::Member(json, member), what + "." + member);
        if (count < 1 || count > kMaxGridSide) throw std::runtime_error(what + "." + member + " is not 1 to " + std::to_string(kMaxGridSide));
        return static_cast<std::uint32_t>(count);
    };
    return SlotGrid{side("columns"), side("rows"), Pair(data::Member(json, "step"), what + ".step")};
}

// A slot's place, but for the members that are one page's own.
SlotPlace SlotPlaceOf(const std::string& slot, const Json::ObjectView& json, const std::string& what) {
    SlotPlace place;
    place.slot = slot;
    const std::string list = data::String(data::Member(json, "list"), what + ".list");
    if (list != "weapon" && list != "gear") throw std::runtime_error(what + ".list is not weapon or gear");
    place.list = list == "weapon" ? SlotList::Weapon : SlotList::Gear;
    place.at = Pair(data::Member(json, "at"), what + ".at");
    return place;
}

// The members of the layout, which come together.
constexpr std::array<const char*, 5> kLayoutMembers{"places", "carried", "window", "corpse", "grids"};

InventoryLayout LayoutOf(const Json::ObjectView& settings) {
    InventoryLayout layout;
    for (const auto member : data::AsObject(data::Member(settings, "places"), "places")) {
        const std::string what = "places." + std::string(member.key);
        const auto json = data::AsObject(member.value, what);
        data::OnlyMembers(json, {"list", "at", "at_corpse", "at_searched"}, what);
        SlotPlace place = SlotPlaceOf(std::string(member.key), json, what);
        place.atCorpse = Pair(data::Member(json, "at_corpse"), what + ".at_corpse");
        if (data::HasMember(json, "at_searched")) place.atSearched = Pair(data::Member(json, "at_searched"), what + ".at_searched");
        layout.places.push_back(std::move(place));
    }
    // A part of the page with a place while something is opened and one while nothing is.
    const auto part = [&](const std::string& name, auto& place) {
        const auto json = data::AsObject(data::Member(settings, name), name);
        data::OnlyMembers(json, {"at", "at_opened"}, name);
        place.at = Pair(data::Member(json, "at"), name + ".at");
        place.atOpened = Pair(data::Member(json, "at_opened"), name + ".at_opened");
    };
    part("carried", layout.carried);
    part("window", layout.window);
    const auto body = data::AsObject(data::Member(settings, "corpse"), "corpse");
    data::OnlyMembers(body, {"pocket", "pack"}, "corpse");
    layout.corpse = CorpsePlace{Pair(data::Member(body, "pocket"), "corpse.pocket"), Pair(data::Member(body, "pack"), "corpse.pack")};
    const auto each = data::AsObject(data::Member(settings, "grids"), "grids");
    data::OnlyMembers(each, {"pocket", "pack", "opened"}, "grids");
    layout.pocket = GridOf(each, "pocket");
    layout.pack = GridOf(each, "pack");
    layout.opened = GridOf(each, "opened");
    return layout;
}

} // namespace

std::array<float, 2> PlaceIn(const SlotGrid& grid, const std::uint32_t index) noexcept {
    return {static_cast<float>(index % grid.columns) * grid.step[0], static_cast<float>(index / grid.columns) * grid.step[1]};
}

const SlotPlace* InventoryLayout::PlaceOf(const std::string_view slot) const noexcept {
    const auto found = std::find_if(places.begin(), places.end(), [&](const SlotPlace& place) { return place.slot == slot; });
    return found != places.end() ? &*found : nullptr;
}

std::optional<InventorySettings> ParseInventorySettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 5) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "double_click_seconds", "tooltip", "places", "carried", "window", "corpse", "grids"}, "the settings");
        InventorySettings settings;
        if (std::ranges::any_of(kLayoutMembers, [&](const char* member) { return data::HasMember(json, member); })) settings.layout = LayoutOf(json);
        if (data::HasMember(json, "double_click_seconds")) {
            settings.doubleClickSeconds = NotNegative(data::Member(json, "double_click_seconds"), "double_click_seconds");
        }
        if (!data::HasMember(json, "tooltip")) return settings;
        const auto tooltip = data::AsObject(data::Member(json, "tooltip"), "tooltip");
        data::OnlyMembers(tooltip, {"delay_seconds", "rearm_pixels", "offset_pixels"}, "tooltip");
        TooltipSettings made;
        made.delaySeconds = NotNegative(data::Member(tooltip, "delay_seconds"), "tooltip.delay_seconds");
        made.rearmPixels = NotNegative(data::Member(tooltip, "rearm_pixels"), "tooltip.rearm_pixels");
        made.offsetPixels = Pair(data::Member(tooltip, "offset_pixels"), "tooltip.offset_pixels");
        settings.tooltip = made;
        return settings;
    } catch (const std::exception& exception) {
        error = "inventory settings: " + std::string(exception.what());
        return std::nullopt;
    }
}

std::optional<QuestPageSettings> ParseQuestPageSettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "name_letters", "places", "grids"}, "the settings");
        QuestPageSettings settings;
        const std::uint64_t letters = data::Unsigned(data::Member(json, "name_letters"), "name_letters");
        if (letters < 1 || letters > sim::kMaxItemNameBytes) throw std::runtime_error("name_letters is not 1 to " + std::to_string(sim::kMaxItemNameBytes));
        settings.nameLetters = static_cast<std::uint32_t>(letters);
        InventoryLayout& layout = settings.layout.emplace();
        for (const auto member : data::AsObject(data::Member(json, "places"), "places")) {
            const std::string what = "places." + std::string(member.key);
            const auto place = data::AsObject(member.value, what);
            data::OnlyMembers(place, {"list", "at"}, what);
            layout.places.push_back(SlotPlaceOf(std::string(member.key), place, what));
        }
        const auto grids = data::AsObject(data::Member(json, "grids"), "grids");
        data::OnlyMembers(grids, {"pocket", "pack", "opened"}, "grids");
        layout.pocket = GridOf(grids, "pocket");
        layout.pack = GridOf(grids, "pack");
        layout.opened = GridOf(grids, "opened");
        return settings;
    } catch (const std::exception& exception) {
        error = "quest page settings: " + std::string(exception.what());
        return std::nullopt;
    }
}

std::vector<std::string> LeftOut(const InventorySettings& settings) {
    std::vector<std::string> left;
    if (!settings.tooltip) left.push_back("the tooltip (no tooltip shows)");
    if (!settings.doubleClickSeconds) left.push_back("double_click_seconds (no double click opens a pack's window)");
    if (!settings.layout) left.push_back("the places and grids (the inventory shows no slot)");
    return left;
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
