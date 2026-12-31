#pragma once

// How the Client shows a monster's body, one drawn as blocks (a character kind without a model; monster-body declaration 4.6):
// nothing lights a block, so what tells its sides apart, that it was hit, that it is about to strike and that it is dead is
// in its colours; where its blow lands is marked on the ground (pvp-boss declaration 6.1). One on a model has the same looks
// for what its clips do not tell (pvp-monster-model declaration 3.2).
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
    // A part that cannot be struck now (world::PlacedPart::covered): its colours are multiplied by this.
    struct Covered final {
        float shade{};
    };
    std::optional<Covered> covered;
    // The ground an attack covers (sim::CoveredGround), so far over it: the whole of it, and over that what fills it by the
    // time it strikes.
    struct Marks final {
        struct Paint final {
            GYO::Engine::Math::Vec3 color{};
            float opacity{};
        };
        Paint whole{}, filling{};
        float liftMetres{};
    };
    std::optional<Marks> marks;
    // A dead body's colours are multiplied by this.
    struct Dead final {
        float shade{};
    };
    std::optional<Dead> dead;
};

// Parses ui/block_bodies.json (version 2); nullopt with an error naming the member otherwise. A part it has is read
// whole, and a member it does not know is an error.
[[nodiscard]] std::optional<BlockBodySettings> ParseBlockBodySettings(const std::string& text, std::string& error);

// What the settings do not write, one line each: the part and what so does not show.
[[nodiscard]] std::vector<std::string> LeftOut(const BlockBodySettings& settings);

enum class BlockLook : std::uint8_t { Whole, Hit, Windup, Covered, Dead };
inline constexpr std::array kBlockLooks{BlockLook::Whole, BlockLook::Hit, BlockLook::Windup, BlockLook::Covered, BlockLook::Dead};

// What a block's look tells of its body, the first that is so: dead; a part that cannot be struck now; an attack that is
// about to strike, over a hit (whoever shoots it all the while must see it too); a hit.
struct BlockState final {
    bool alive = true;
    bool covered = false;
    bool windup = false;
    // When the body was last seen to lose health (none: never), on the clock of nowSeconds.
    std::optional<double> lastHurt{};
};
[[nodiscard]] BlockLook BlockLookAt(const BlockState& state, double nowSeconds, const BlockBodySettings& settings) noexcept;

// What a look does to a body's own colour: it goes so much of the way to another (0: none, 1: all), and is then multiplied.
struct LookTint final {
    GYO::Engine::Math::Vec3 toward{1.0F, 1.0F, 1.0F};
    float share = 0.0F;
    float shade = 1.0F;
};
[[nodiscard]] LookTint TintOf(BlockLook look, const BlockBodySettings& settings) noexcept;

// A box's faces, in its own space (+Z is a body's front). The order the colours are given in, and the pixels of a box's
// picture (client/BoxModel).
enum class BoxFace : std::uint8_t { PosX, NegX, PosY, NegY, PosZ, NegZ };
inline constexpr std::size_t kBoxFaceCount = 6;
using BoxFaceColors = std::array<GYO::Engine::Math::Vec3, kBoxFaceCount>;

// The colours of a block's faces by BoxFace, each component in [0, 1], from the block's own colour.
[[nodiscard]] BoxFaceColors BlockFaceColors(GYO::Engine::Math::Vec3 color, BlockLook look, const BlockBodySettings& settings) noexcept;

} // namespace object_fps_pvp::present
