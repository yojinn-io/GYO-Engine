#pragma once

// How the Client shows a body drawn as blocks (a character kind without a model; monster-body declaration 4.6):
// nothing lights a block, so what tells its sides apart, that it was hit, that it is about to strike and that it is dead is
// in its colours.
// Content, so it is edited without code: ui/block_bodies.json. Presentation only: no rule reads it.

#include "engine/math/linear/Vec3.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::present {

// Each part is the file's member of its name; a part the file does not have does not show.
struct BlockBodySettings final {
    // What each face's colour is multiplied by (front: the back too); above 1 lighter, as far as white goes. None:
    // every face the same.
    struct Faces final {
        float top{}, side{}, front{}, bottom{};
    };
    std::optional<Faces> faces;
    // A body that lost health is this much of the way to white (0: as it is, 1: white) for so long.
    struct Hit final {
        float lighten{};
        double seconds{};
    };
    std::optional<Hit> hit;
    // A body in the windup of an attack is this much of the way to a colour (0: as it is, 1: all of that colour).
    struct Windup final {
        GYO::Engine::Math::Vec3 color{};
        float share{};
    };
    std::optional<Windup> windup;
    // A dead body's colours are multiplied by this.
    struct Dead final {
        float shade{};
    };
    std::optional<Dead> dead;
};

// Parses ui/block_bodies.json (version 1); nullopt with an error naming the member otherwise. A part it has is read
// whole, and a member it does not know is an error.
[[nodiscard]] std::optional<BlockBodySettings> ParseBlockBodySettings(const std::string& text, std::string& error);

// What the settings do not write, one line each: the part and what so does not show.
[[nodiscard]] std::vector<std::string> LeftOut(const BlockBodySettings& settings);

enum class BlockLook : std::uint8_t { Whole, Hit, Windup, Dead };
inline constexpr std::array kBlockLooks{BlockLook::Whole, BlockLook::Hit, BlockLook::Windup, BlockLook::Dead};

// How a body looks now. windup: whether an attack of it is about to strike, which shows over a hit: whoever shoots it all
// the while must see it too. lastHurt: when it was last seen to lose health (none: never), on the clock of now.
[[nodiscard]] BlockLook BlockLookAt(bool alive, bool windup, std::optional<double> lastHurt, double nowSeconds,
                                    const BlockBodySettings& settings) noexcept;

// A box's faces, in its own space (+Z is a body's front). The order the colours are given in, and the pixels of a box's
// picture (client/BoxModel).
enum class BoxFace : std::uint8_t { PosX, NegX, PosY, NegY, PosZ, NegZ };
inline constexpr std::size_t kBoxFaceCount = 6;
using BoxFaceColors = std::array<GYO::Engine::Math::Vec3, kBoxFaceCount>;

// The colours of a block's faces by BoxFace, each component in [0, 1], from the block's own colour.
[[nodiscard]] BoxFaceColors BlockFaceColors(GYO::Engine::Math::Vec3 color, BlockLook look, const BlockBodySettings& settings) noexcept;

} // namespace object_fps_pvp::present
