#include "object_fps_pvp/present/Hud.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/present/Overhead.hpp"

#include <algorithm>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace Json = GYO::Engine::Json;

namespace {

// A share of a whole: above 0, at most 1.
float Share(const Json::ObjectView& object, const std::string& key) {
    const float share = data::Positive(data::Member(object, key), key);
    if (share > 1.0F) throw std::runtime_error(key + " is at most 1");
    return share;
}

} // namespace

std::optional<HudSettings> ParseHudSettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 3) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "time", "health", "weapons", "effects"}, "the settings");
        const auto section = [&json](const char* name) -> std::optional<Json::ObjectView> {
            if (data::HasMember(json, name)) return data::AsObject(data::Member(json, name), name);
            return std::nullopt;
        };
        HudSettings settings;
        if (const auto time = section("time")) {
            data::OnlyMembers(*time, {"short_seconds"}, "time");
            settings.time = HudSettings::Time{data::Positive(data::Member(*time, "short_seconds"), "short_seconds")};
        }
        if (const auto health = section("health")) {
            data::OnlyMembers(*health, {"low_share", "lost_seconds"}, "health");
            settings.health = HudSettings::Health{Share(*health, "low_share"), data::Positive(data::Member(*health, "lost_seconds"), "lost_seconds")};
        }
        if (const auto weapons = section("weapons")) {
            data::OnlyMembers(*weapons, {"low_share", "held_row", "other_row", "dry_seconds", "most_reserve"}, "weapons");
            const auto most = data::Integer(data::Member(*weapons, "most_reserve"), "most_reserve");
            if (most < 1 || most > 999'999) throw std::runtime_error("most_reserve is 1 to 999999");
            settings.weapons = HudSettings::Weapons{Share(*weapons, "low_share"), data::Positive(data::Member(*weapons, "held_row"), "held_row"),
                                                    data::Positive(data::Member(*weapons, "other_row"), "other_row"),
                                                    data::Positive(data::Member(*weapons, "dry_seconds"), "dry_seconds"), static_cast<std::uint32_t>(most)};
        }
        if (const auto effects = section("effects")) {
            data::OnlyMembers(*effects, {"most_rows", "told_seconds"}, "effects");
            const auto most = data::Integer(data::Member(*effects, "most_rows"), "most_rows");
            if (most < 1 || most > 100) throw std::runtime_error("most_rows is 1 to 100");
            settings.effects = HudSettings::Effects{static_cast<std::uint32_t>(most), data::Positive(data::Member(*effects, "told_seconds"), "told_seconds")};
        }
        return settings;
    } catch (const std::exception& exception) {
        error = "HUD settings: " + std::string(exception.what());
        return std::nullopt;
    }
}

bool IsLow(const HudSettings::Health& settings, const std::uint32_t hp, const std::uint32_t wholeHp) noexcept {
    return HealthFraction(hp, wholeHp) <= settings.lowShare;
}

std::vector<std::string> LeftOut(const HudSettings& settings) {
    std::vector<std::string> lines;
    if (!settings.time) lines.emplace_back("the time section (a short time left looks as any other)");
    if (!settings.health) lines.emplace_back("the health section (low HP looks as any other, a hit that leaves little does not keep the edge red, what was just lost does not show)");
    if (!settings.weapons) lines.emplace_back("the weapons section (the weapons do not show, a trigger pulled with no round left is not told)");
    if (!settings.effects) lines.emplace_back("the effects section (the effects on the body do not show, a bad one just got is not told)");
    return lines;
}

void HealthLoss::Observe(const std::uint64_t lifeGeneration, const std::uint32_t hp, const double nowSeconds, const double lostSeconds) noexcept {
    if (!seen_ || lifeGeneration != lifeGeneration_) {
        seen_ = true;
        lifeGeneration_ = lifeGeneration;
        before_.reset();
    } else {
        if (nowSeconds - fellAt_ >= lostSeconds) before_.reset();
        if (hp < hp_) {
            before_ = std::max(before_.value_or(0), hp_);
            fellAt_ = nowSeconds;
        }
        // Healed past it: nothing of it is lost any more.
        if (before_ && *before_ <= hp) before_.reset();
    }
    hp_ = hp;
}

Ammo AmmoOf(const std::uint32_t rounds, const std::uint32_t capacity, const bool reloading, const float lowShare) noexcept {
    if (reloading) return Ammo::Reloading;
    if (rounds == 0) return Ammo::Empty;
    return static_cast<float>(rounds) / static_cast<float>(capacity) <= lowShare ? Ammo::Low : Ammo::Enough;
}

EffectRows EffectRowsOf(const std::vector<bool>& good, const std::uint32_t most) {
    EffectRows rows;
    for (const bool kind : {false, true}) {
        for (std::size_t i = 0; i < good.size(); ++i) {
            if (good[i] == kind) rows.shown.push_back(i);
        }
    }
    if (rows.shown.size() > most) {
        rows.more = rows.shown.size() - most;
        rows.shown.resize(most);
    }
    return rows;
}

std::uint64_t WholeSeconds(const std::uint64_t steps, const std::uint64_t stepNanoseconds) noexcept {
    constexpr std::uint64_t kSecond = 1'000'000'000;
    return (steps * stepNanoseconds + kSecond - 1) / kSecond;
}

QuickLook QuickLookOf(const bool does, const bool heals, const bool low) noexcept {
    if (!does) return QuickLook::Idle;
    return heals && low ? QuickLook::Needed : QuickLook::Useful;
}

} // namespace object_fps_pvp::present
