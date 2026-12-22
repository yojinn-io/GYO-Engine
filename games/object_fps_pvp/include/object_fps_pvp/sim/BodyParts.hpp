#pragma once

// The parts a kind of character's body has for the damage (limb-damage-data declaration 2.1): each kind's own list, in
// its character.json's "health". The code knows no part by name: a hit shape names its part, the list says what a hit
// there means. A part goes by its number: its place in the list, from 1.

#include "object_fps_pvp/sim/CharacterStats.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace object_fps_pvp::sim {

// Where a hit met a body: None (nobody's body, or a source that meets no part, as a fall), else the number of a part of
// the struck character's BodyParts. The number is what is exchanged and recorded, so a part added later goes at the
// list's end.
enum class HitPart : std::uint8_t { None = 0 };
inline constexpr std::size_t kMaxBodyParts = std::numeric_limits<std::underlying_type_t<HitPart>>::max();
inline constexpr std::size_t kMaxPartNameBytes = 32;
// Where a part's own value is in a list kept by number (BodyParts::list, world::PartHealth::hp). Not for None.
[[nodiscard]] constexpr std::size_t IndexOf(const HitPart part) noexcept { return static_cast<std::size_t>(part) - 1; }

struct BodyPart final {
    std::string name;
    // How much of a weapon's damage it takes.
    std::uint32_t permille = 0;
    // Of two shapes met at one distance the higher counts; equal, the one written first.
    std::uint32_t rank = 0;
    // Whether a shot stops at it: one that does not lets the parts of the same body behind it count first.
    bool blocks = true;
    // The shooter's hit marker shows its strong colour.
    bool critical = false;
    // Its own HP, in milli-points, besides the character's (nullopt: it has none).
    std::optional<std::uint32_t> maximumHp{};
    // The character dies when this part's own HP is gone.
    bool lethal = false;
    friend bool operator==(const BodyPart&, const BodyPart&) = default;
};

struct BodyParts final {
    std::vector<BodyPart> list;

    // The part of a number (nullptr: None, or a number past the list, which only a broken message has).
    [[nodiscard]] const BodyPart* Find(HitPart part) const noexcept;
    // The number of the part of a name (None: no such part).
    [[nodiscard]] HitPart Named(std::string_view name) const noexcept;
    friend bool operator==(const BodyParts&, const BodyParts&) = default;
};

// A character's health as its file says it: its most HP and its parts.
struct CharacterHealth final {
    CharacterStats stats;
    BodyParts parts;
};

// Reads the "health" of a character file: { maximum_hp, parts: [{ name, permille, rank?, blocks?, critical?, maximum_hp?,
// lethal? }] }. nullopt with error: a member missing or unknown; maximum_hp not a whole number of milli-points from 1 to
// 2^32 - 1; not 1 to 255 parts; a name not of 1 to 32 bytes, or two parts of one name; a permille or rank not a whole
// number from 0 to 2^32 - 1; lethal without a maximum_hp of its own.
[[nodiscard]] std::optional<CharacterHealth> ParseHealth(std::string_view characterText, std::string& error);

} // namespace object_fps_pvp::sim
