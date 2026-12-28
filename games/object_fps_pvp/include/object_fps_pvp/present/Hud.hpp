#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::present {

// What the HUD's document (ui/pvp_hud.json) cannot say of itself: from where on a number is low, how long a change
// shows, how high a weapon's row is. Each part is the file's section of its name; what needs a section the file does
// not have does not show.
struct HudSettings final {
    struct Time final {
        double shortSeconds{};  // this much left or less: the time in its colour
    };
    std::optional<Time> time;
    struct Health final {
        float lowShare{};      // this share of the whole or less is low
        double lostSeconds{};  // how long what was just lost shows on the bar
    };
    std::optional<Health> health;
    // The rows' heights are shares of the two together, the corner's height in the document: a held one and another.
    struct Weapons final {
        float lowShare{};  // this share of the magazine or less is low
        float heldRow{};
        float otherRow{};
        double drySeconds{};  // how long a trigger pulled on nothing is told, no round being left anywhere
        std::uint32_t mostReserve{};  // more rounds carried than this are not written as a number
    };
    std::optional<Weapons> weapons;
};

// Parses ui/hud.json (version 2); nullopt with an error otherwise. A section it does not have is left out; a section it
// has is read whole, and a member it does not know is an error.
[[nodiscard]] std::optional<HudSettings> ParseHudSettings(const std::string& text, std::string& error);

// Whether HP is low (both in milli-points): the one rule of the number's colour and of the edge a hit leaves red.
[[nodiscard]] bool IsLow(const HudSettings::Health& settings, std::uint32_t hp, std::uint32_t wholeHp) noexcept;

// What the settings do not write, one line each: the section and what so does not show.
[[nodiscard]] std::vector<std::string> LeftOut(const HudSettings& settings);

// What was just lost of the own player's HP: what it had before, for a while after it fell (another fall meanwhile
// starts the while again, from what there was before the first). Never for what this Client did not see fall: the first
// HP seen in a life (a join, a new life, a new connection's first picture).
class HealthLoss final {
public:
    void Observe(std::uint64_t lifeGeneration, std::uint32_t hp, double nowSeconds, double lostSeconds) noexcept;
    // What it had before (none: nothing lost, or longer ago).
    [[nodiscard]] std::optional<std::uint32_t> Before() const noexcept { return before_; }

private:
    bool seen_{};
    std::uint64_t lifeGeneration_{};
    std::uint32_t hp_{};
    std::optional<std::uint32_t> before_;
    double fellAt_{};
};

// How the held weapon's rounds read.
enum class Ammo : std::uint8_t { Enough, Low, Empty, Reloading };
[[nodiscard]] Ammo AmmoOf(std::uint32_t rounds, std::uint32_t capacity, bool reloading, float lowShare) noexcept;

} // namespace object_fps_pvp::present
