#include "client/HudShapes.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace object_fps_pvp::client {

namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;

namespace {

constexpr float kTurn = 2.0F * std::numbers::pi_v<float>;
constexpr float kHalfFade = 0.5F;

R::Color8 Clear(R::Color8 color) noexcept {
    color.a = 0;
    return color;
}

// Points in rows of columns, a quad between each four; at(row, column) gives a point's place and its colour.
template <class At>
void Grid(R::Shape2d& shape, const std::uint32_t rows, const std::uint32_t columns, const At& at) {
    const auto base = static_cast<std::uint32_t>(shape.vertices.size());
    for (std::uint32_t r = 0; r < rows; ++r) {
        for (std::uint32_t c = 0; c < columns; ++c) shape.vertices.push_back(at(r, c));
    }
    for (std::uint32_t r = 0; r + 1 < rows; ++r) {
        for (std::uint32_t c = 0; c + 1 < columns; ++c) {
            const std::uint32_t i = base + r * columns + c;
            for (const std::uint32_t of : {i, i + 1, i + columns + 1, i, i + columns + 1, i + columns}) shape.indices.push_back(of);
        }
    }
}

// Four stops across a length from..to: its edges fading out, solid between.
std::array<float, 4> Faded(const float from, const float to) noexcept {
    const float in = std::min(kHalfFade, (to - from) * 0.5F);
    return {from - kHalfFade, from + in, to - in, to + kHalfFade};
}

void Stroke(R::Shape2d& shape, const Math::Vec2 a, const Math::Vec2 b, const float width, const R::Color8 color) {
    const float length = Math::Length(b - a);
    const Math::Vec2 along = (b - a) * (1.0F / length);
    const Math::Vec2 side{-along.y, along.x};
    const std::array<float, 4> across = Faded(-width * 0.5F, width * 0.5F);
    const std::array<float, 4> down = Faded(0.0F, length);
    Grid(shape, 4, 4, [&](const std::uint32_t r, const std::uint32_t c) {
        const bool edge = r % 3 == 0 || c % 3 == 0;
        return R::Vertex2D{a + along * down[r] + side * across[c], {}, edge ? Clear(color) : color};
    });
}

// A band along a circle, clockwise from the top (radians).
void Arc(R::Shape2d& shape, const float radius, const float width, const float from, const float to, const R::Color8 color) {
    // Straight pieces: enough of them that a circle of the HUD's size reads round.
    constexpr float kPieces = 96.0F;
    const std::array<float, 4> across = Faded(radius - width * 0.5F, radius + width * 0.5F);
    // A whole circle has no ends to fade.
    const bool whole = to - from >= kTurn;
    std::vector<float> angles;
    const auto pieces = static_cast<std::uint32_t>(std::max(1.0F, std::ceil((to - from) / kTurn * kPieces)));
    const float fade = kHalfFade / radius;
    if (!whole) angles.push_back(from - fade);
    for (std::uint32_t i = 0; i <= pieces; ++i) angles.push_back(from + (to - from) * static_cast<float>(i) / static_cast<float>(pieces));
    if (!whole) angles.push_back(to + fade);
    const auto columns = static_cast<std::uint32_t>(angles.size());
    Grid(shape, 4, columns, [&](const std::uint32_t r, const std::uint32_t c) {
        const bool edge = r % 3 == 0 || (!whole && (c == 0 || c + 1 == columns));
        return R::Vertex2D{Math::Vec2{std::sin(angles[c]), std::cos(angles[c])} * across[r], {}, edge ? Clear(color) : color};
    });
}

// A rectangle with rounded corners.
void Plate(R::Shape2d& shape, const Math::Rect at, const float rounded, const R::Color8 color) {
    constexpr std::uint32_t kPieces = 6;  // of a corner
    const float radius = std::min({rounded, at.width * 0.5F, at.height * 0.5F});
    const float in = std::min(kHalfFade, radius);
    const auto base = static_cast<std::uint32_t>(shape.vertices.size());
    std::uint32_t points = 0;
    for (std::uint32_t corner = 0; corner < 4; ++corner) {
        const Math::Vec2 middle{corner == 0 || corner == 3 ? at.x + at.width - radius : at.x + radius,
                                corner < 2 ? at.y + at.height - radius : at.y + radius};
        for (std::uint32_t i = 0; i <= kPieces; ++i, ++points) {
            const float angle = (static_cast<float>(corner) + static_cast<float>(i) / kPieces) * kTurn * 0.25F;
            const Math::Vec2 out{std::cos(angle), std::sin(angle)};
            shape.vertices.push_back({middle + out * (radius - in), {}, color});
            shape.vertices.push_back({middle + out * (radius + kHalfFade), {}, Clear(color)});
        }
    }
    for (std::uint32_t i = 0; i < points; ++i) {
        const std::uint32_t here = base + i * 2;
        const std::uint32_t next = base + (i + 1) % points * 2;
        for (const std::uint32_t of : {base, here, next, here, here + 1, next + 1, here, next + 1, next}) shape.indices.push_back(of);
    }
}

} // namespace

R::Color8 Ink(const std::array<float, 3>& rgb, const float alpha) noexcept {
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); };
    return R::Color8{byte(rgb[0]), byte(rgb[1]), byte(rgb[2]), byte(alpha)};
}

R::Shape2d RedEdge(const present::HitFeedbackSample::Edge& edge, const Math::Vec2 size) {
    R::Shape2d shape;
    if (edge.alpha <= 0.0F) return shape;
    // Eight pieces to an eighth of the turn: a point falls on each corner of the picture.
    constexpr std::uint32_t kPieces = 64;
    const Math::Vec2 corner = size * (0.5F * std::numbers::sqrt2_v<float>);
    Grid(shape, 2, kPieces + 1, [&](const std::uint32_t r, const std::uint32_t c) {
        const float angle = kTurn * static_cast<float>(c) / kPieces;
        const float share = r == 0 ? edge.clearShare : 1.0F;
        return R::Vertex2D{{corner.x * share * std::cos(angle), corner.y * share * std::sin(angle)}, {}, Ink(edge.color, r == 0 ? 0.0F : edge.alpha)};
    });
    return shape;
}

R::Shape2d HitArcs(const present::HitFeedbackSettings::Direction& look, const std::vector<present::HitFeedbackSample::Direction>& shown) {
    R::Shape2d shape;
    for (const present::HitFeedbackSample::Direction& one : shown) {
        const float from = one.radians - look.arcRadians * 0.5F;
        const float to = one.radians + look.arcRadians * 0.5F;
        Arc(shape, look.radiusPixels, look.widthPixels + 2.0F * look.edgePixels, from, to, Ink(look.edgeColor, one.alpha));
        Arc(shape, look.radiusPixels, look.widthPixels, from, to, Ink(look.color, one.alpha));
    }
    return shape;
}

R::Shape2d HitMarkerShape(const present::HitFeedbackSettings::HitMarker& look, const present::HitMarkerSample& sample) {
    R::Shape2d shape;
    if (sample.alpha <= 0.0F) return shape;
    const auto& rgb = sample.kill && look.kill ? look.kill->color : sample.head ? look.headColor : look.color;
    const auto strokes = [&](const float edge, const R::Color8 color) {
        for (const Math::Vec2 diagonal : {Math::Vec2{1, 1}, Math::Vec2{-1, 1}, Math::Vec2{-1, -1}, Math::Vec2{1, -1}}) {
            const Math::Vec2 out = diagonal * (1.0F / std::numbers::sqrt2_v<float>);
            Stroke(shape, out * (look.fromPixels - edge), out * (look.toPixels + edge), look.widthPixels + 2.0F * edge, color);
        }
    };
    strokes(look.edgePixels, Ink(look.edgeColor, sample.alpha));
    strokes(0.0F, Ink(rgb, sample.alpha));
    return shape;
}

R::Shape2d ProgressRing(const present::FocusCardSettings::Ring& look, const std::array<float, 3>& color, const float done) {
    R::Shape2d shape;
    Arc(shape, look.radiusPixels, look.widthPixels + 2.0F * look.edgePixels, 0.0F, kTurn, Ink(look.edgeColor, look.edgeAlpha));
    Arc(shape, look.radiusPixels, look.widthPixels, 0.0F, kTurn, Ink(look.restColor, look.restAlpha));
    if (done > 0.0F) Arc(shape, look.radiusPixels, look.widthPixels, 0.0F, std::min(done, 1.0F) * kTurn, Ink(color, 1.0F));
    return shape;
}

LabelPlaces PlaceLabel(const present::OverheadSettings::Label& look, const std::optional<Math::Vec2> name, const bool bar) {
    const float barWidth = bar ? look.bar->widthPixels : 0.0F;
    const float barHeight = bar ? look.bar->heightPixels : 0.0F;
    if (!name) {
        const float pad = look.plate.barPadPixels;
        return {{-barWidth * 0.5F - pad, -barHeight * 0.5F - pad, barWidth + 2.0F * pad, barHeight + 2.0F * pad}, look.plate.barRadiusPixels, {}};
    }
    const float gap = bar ? look.bar->gapPixels : 0.0F;
    const float bottom = bar ? -barHeight * 0.5F - gap - look.plate.padBottomPixels : 0.0F;
    const float nameBottom = bar ? barHeight * 0.5F + gap : look.plate.padBottomPixels;
    const float width = std::max(name->x, barWidth) + 2.0F * look.plate.padSidePixels;
    const float top = nameBottom + name->y + look.plate.padTopPixels;
    return {{-width * 0.5F, bottom, width, top - bottom}, look.plate.radiusPixels, {0.0F, nameBottom + name->y * 0.5F}};
}

R::Shape2d LabelPlate(const present::OverheadSettings::Plate& look, const LabelPlaces& places, const float alpha) {
    R::Shape2d shape;
    Plate(shape, places.plate, places.radius, Ink(look.color, look.alpha * alpha));
    return shape;
}

R::Shape2d LabelBar(const present::OverheadSettings::Bar& look, const bool low, const float fraction, const float alpha) {
    R::Shape2d shape;
    const Math::Rect whole{-look.widthPixels * 0.5F, -look.heightPixels * 0.5F, look.widthPixels, look.heightPixels};
    const float radius = look.heightPixels * 0.5F;
    Plate(shape, whole, radius, Ink(look.backColor, look.backAlpha * alpha));
    Math::Rect filled = whole;
    filled.width *= std::clamp(fraction, 0.0F, 1.0F);
    if (filled.width > 0.0F) Plate(shape, filled, radius, Ink(low ? look.lowColor : look.fillColor, alpha));
    return shape;
}

} // namespace object_fps_pvp::client
