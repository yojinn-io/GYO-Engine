// Shapes as triangles, made here on the CPU as Godot's StyleBoxFlat makes its (scene/resources/style_box_flat.cpp),
// so the 2D pass and its shaders stay a texture times a colour. A curve is a chain of short lines with a band one
// pixel wide along it, half on each side, whose alpha goes from the shape's to nothing. Straight edges lie on whole
// pixels, where a pixel's centre is half a pixel from the edge: it is at one end of the band, never within it, so
// straight edges stay sharp.

#include "UiShapes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <optional>
#include <variant>

#include "engine/math/geometry/Rect.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/ui_render/UiPass.hpp"

namespace GYO::Engine::UiRender {
namespace {

// Half the width of the band along a curve, in pixels.
constexpr float kHalfBand = 0.5F;
// How far a fill reaches under a border along a curve, so that nothing shows between them. Less than half a pixel: at
// half, where the curve ends the fill would cover the centres of a whole line of the border's pixels.
constexpr float kUnderBorder = 0.49F;
// The farthest a chain of lines is from its curve, in pixels.
constexpr float kCurveError = 0.1F;

// The clip as a draw's; false: nothing lies inside it.
[[nodiscard]] bool DrawClipOf(const Math::Rect clip, std::optional<Math::Rect>& drawClip) {
    if (!(clip.width < Ui::kNoClip.width) && !(clip.height < Ui::kNoClip.height)) return true;
    if (!(clip.width > 0.0F) || !(clip.height > 0.0F)) return false;
    drawClip = clip;
    return true;
}

// Makes the pass's indices from indexOffset on a draw, or part of the last one when it has the same texture and clip.
void CloseDraw(Render::Pass2D& pass, const std::uint32_t indexOffset, const Render::TextureId texture,
               const std::optional<Math::Rect>& clip) {
    const std::uint32_t indexCount = static_cast<std::uint32_t>(pass.indices.size()) - indexOffset;
    if (indexCount == 0) return;
    const auto sameClip = [&clip](const std::optional<Math::Rect>& other) {
        if (clip.has_value() != other.has_value()) return false;
        if (!clip) return true;
        return clip->x == other->x && clip->y == other->y && clip->width == other->width && clip->height == other->height;
    };
    if (!pass.draws.empty()) {
        Render::Draw2D& last = pass.draws.back();
        if (last.texture == texture && last.blend == Render::BlendMode::Alpha && sameClip(last.clip) &&
            last.indexOffset + last.indexCount == indexOffset && last.vertexOffset == 0) {
            last.indexCount += indexCount;
            return;
        }
    }
    Render::Draw2D draw;
    draw.texture = texture;
    draw.blend = Render::BlendMode::Alpha;
    draw.clip = clip;
    draw.indexOffset = indexOffset;
    draw.indexCount = indexCount;
    draw.vertexOffset = 0;
    pass.draws.push_back(draw);
}

std::uint32_t AddVertex(Render::Pass2D& pass, const Math::Vec2 position, const Render::Color8 color) {
    pass.vertices.push_back({position, {}, color});
    return static_cast<std::uint32_t>(pass.vertices.size() - 1);
}

void AddTriangles(Render::Pass2D& pass, const std::initializer_list<std::uint32_t> indices) {
    pass.indices.insert(pass.indices.end(), indices);
}

// Nothing for one that is empty.
void AddRect(Render::Pass2D& pass, const float left, const float top, const float right, const float bottom,
             const Render::Color8 color) {
    if (!(right > left) || !(bottom > top)) return;
    const std::uint32_t a = AddVertex(pass, {left, top}, color);
    const std::uint32_t b = AddVertex(pass, {right, top}, color);
    const std::uint32_t c = AddVertex(pass, {right, bottom}, color);
    const std::uint32_t d = AddVertex(pass, {left, bottom}, color);
    AddTriangles(pass, {a, b, c, a, c, d});
}

[[nodiscard]] Render::Color8 Faded(Render::Color8 color, const float share) noexcept {
    color.a = static_cast<std::uint8_t>(std::lround(static_cast<float>(color.a) * share));
    return color;
}

[[nodiscard]] Math::Vec2 Between(const Math::Vec2 a, const Math::Vec2 b, const float share) noexcept {
    return {a.x + (b.x - a.x) * share, a.y + (b.y - a.y) * share};
}

// The lines a quarter circle of radius is drawn as.
[[nodiscard]] int SegmentsOf(const float radius) noexcept {
    if (radius <= kCurveError) return 1;
    const float half = std::acos(1.0F - kCurveError / radius);
    return std::max(1, static_cast<int>(std::ceil(std::numbers::pi_v<float> / 4.0F / half)));
}

// One corner of a box, in its own axes: from the corner of the rect inwards, so all four are worked out alike.
// The outer curve is a quarter circle; the border's inner edge is the quarter ellipse left by taking the border's two
// widths off the radius (Bevy's inner_radius, bevy_ui/src/ui_node.rs), and square when either width is all of it.
struct Corner final {
    Math::Vec2 origin{};
    // Which way is inwards on each axis: 1 or -1.
    Math::Vec2 inwards{};
    float radius = 0.0F;
    // The widths of the border's side along y (left or right) and along x (top or bottom).
    float across = 0.0F;
    float down = 0.0F;

    [[nodiscard]] Math::Vec2 ToRect(const Math::Vec2 at) const noexcept {
        return {origin.x + inwards.x * at.x, origin.y + inwards.y * at.y};
    }
    [[nodiscard]] bool Round() const noexcept { return radius > 0.0F; }
    [[nodiscard]] bool RoundInside() const noexcept { return radius > across && radius > down; }
    // The part of the box the corner draws; the border's straight sides start where it ends. A square corner draws
    // nothing: the top and the bottom side run to the rect's edges, the left and the right one between them.
    [[nodiscard]] float ExtentAcross() const noexcept { return Round() ? std::max(radius, across) : 0.0F; }
    [[nodiscard]] float ExtentDown() const noexcept { return Round() ? std::max(radius, down) : down; }

    // Calls visit with the direction from the curve's centre to each of its points, from the side along y to the one
    // along x: exact at both ends, where the straight sides go on, and turned by one angle in between.
    template <class Visit>
    void ForEachDirection(Visit visit) const {
        const int segments = SegmentsOf(radius);
        const float angle = std::numbers::pi_v<float> / 2.0F / static_cast<float>(segments);
        const Math::Vec2 turn{std::cos(angle), std::sin(angle)};
        Math::Vec2 direction{1.0F, 0.0F};
        for (int step = 0; step < segments; ++step) {
            visit(direction);
            direction = {direction.x * turn.x - direction.y * turn.y, direction.x * turn.y + direction.y * turn.x};
        }
        visit(Math::Vec2{0.0F, 1.0F});
    }
    // The outer curve's point in direction, moved out by offset (negative: in). Moved in by more than the radius the
    // corner is square.
    [[nodiscard]] Math::Vec2 Outer(const Math::Vec2 direction, const float offset) const noexcept {
        const float r = std::max(0.0F, radius + offset);
        return {r - offset - r * direction.x, r - offset - r * direction.y};
    }
    // The same of the border's inner edge.
    [[nodiscard]] Math::Vec2 Inner(const Math::Vec2 direction, const float offset) const noexcept {
        const float rx = std::max(0.0F, radius - across + offset);
        const float ry = std::max(0.0F, radius - down + offset);
        return {across + rx - offset - rx * direction.x, down + ry - offset - ry * direction.y};
    }
    // The border's width in direction.
    [[nodiscard]] float Width(const Math::Vec2 direction) const noexcept {
        return across * direction.x * direction.x + down * direction.y * direction.y;
    }
};

// The border's curved part of a corner. Where it is thinner than a pixel (it ends in nothing towards a side without a
// border) it is as faint as it is thin.
void AddCornerBand(Render::Pass2D& pass, const Corner& corner, const Render::Color8 color) {
    const Render::Color8 none = Faded(color, 0.0F);
    const auto first = static_cast<std::uint32_t>(pass.vertices.size());
    corner.ForEachDirection([&](const Math::Vec2 direction) {
        const float width = std::min(1.0F, corner.Width(direction));
        Math::Vec2 outer = corner.Outer(direction, -kHalfBand);
        Math::Vec2 inner = corner.Inner(direction, kHalfBand);
        if (width < 1.0F) outer = inner = Between(corner.Outer(direction, 0.0F), corner.Inner(direction, 0.0F), 0.5F);
        AddVertex(pass, corner.ToRect(corner.Outer(direction, kHalfBand)), none);
        AddVertex(pass, corner.ToRect(outer), Faded(color, width));
        AddVertex(pass, corner.ToRect(inner), Faded(color, width));
        AddVertex(pass, corner.ToRect(corner.Inner(direction, -kHalfBand)), none);
    });
    const auto last = static_cast<std::uint32_t>(pass.vertices.size()) - 4;
    for (std::uint32_t point = first; point < last; point += 4) {
        for (std::uint32_t a = point; a < point + 3; ++a) AddTriangles(pass, {a, a + 1, a + 5, a, a + 5, a + 4});
    }
}

// A round corner whose inside is square: the border covers all of the corner's part within the curve.
void AddCornerBlock(Render::Pass2D& pass, const Corner& corner, const Render::Color8 color) {
    const Render::Color8 none = Faded(color, 0.0F);
    const float across = corner.ExtentAcross();
    const float down = corner.ExtentDown();
    const std::uint32_t inside = AddVertex(pass, corner.ToRect({across, down}), color);
    std::uint32_t last = 0;
    const auto add = [&](const Math::Vec2 solid, const Math::Vec2 outside) {
        const std::uint32_t at = AddVertex(pass, corner.ToRect(solid), color);
        AddVertex(pass, corner.ToRect(outside), none);
        if (last != 0) AddTriangles(pass, {inside, last, at, last, last + 1, at + 1, last, at + 1, at});
        last = at;
    };
    add({kHalfBand, down}, {-kHalfBand, down});
    corner.ForEachDirection([&](const Math::Vec2 direction) {
        add(corner.Outer(direction, -kHalfBand), corner.Outer(direction, kHalfBand));
    });
    add({across, kHalfBand}, {across, -kHalfBand});
}

// Calls add with the fill's outline at a corner, from the side along y to the one along x (backwards: the other way
// round): where it is still whole, and where it has faded to nothing (the same point where a border covers its edge).
template <class Add>
void ForEachFillPoint(const Corner& corner, const bool backwards, const Add add) {
    if (!corner.RoundInside()) {
        const auto at = [](const float border, const float bare) { return border > 0.0F ? border : bare; };
        add(corner.ToRect({at(corner.across, kHalfBand), at(corner.down, kHalfBand)}),
            corner.ToRect({at(corner.across, -kHalfBand), at(corner.down, -kHalfBand)}));
        return;
    }
    corner.ForEachDirection([&](const Math::Vec2 forwards) {
        // The directions lie alike about the diagonal, so the last one is the first with its axes changed over.
        const Math::Vec2 direction = backwards ? Math::Vec2{forwards.y, forwards.x} : forwards;
        const float covered = std::min(1.0F, corner.Width(direction));
        const Math::Vec2 whole = corner.Inner(direction, -kHalfBand + (kHalfBand + kUnderBorder) * covered);
        add(corner.ToRect(whole), corner.ToRect(Between(corner.Outer(direction, kHalfBand), whole, covered)));
    });
}

// The inside of the border, its corners in the order around it (top left first, clockwise).
void AddFill(Render::Pass2D& pass, const std::array<Corner, 4>& corners, const Math::Vec2 centre,
             const Render::Color8 color) {
    const Render::Color8 none = Faded(color, 0.0F);
    const std::uint32_t middle = AddVertex(pass, centre, color);
    // A point's two vertices; one and the same where the fill does not fade.
    struct Point final {
        std::uint32_t whole = 0;
        std::uint32_t none = 0;
    };
    const auto join = [&](const Point& from, const Point& to) {
        AddTriangles(pass, {middle, from.whole, to.whole});
        if (from.none != from.whole || to.none != to.whole) {
            AddTriangles(pass, {from.whole, from.none, to.none, from.whole, to.none, to.whole});
        }
    };
    std::optional<Point> first;
    Point last;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        // Around the box every other corner is gone through from its side along x.
        ForEachFillPoint(corners[i], i % 2 == 1, [&](const Math::Vec2 whole, const Math::Vec2 faded) {
            Point point;
            point.whole = AddVertex(pass, whole, color);
            point.none = whole.x != faded.x || whole.y != faded.y ? AddVertex(pass, faded, none) : point.whole;
            if (first) {
                join(last, point);
            } else {
                first = point;
            }
            last = point;
        });
    }
    join(last, *first);
}

// Two of a slice's insets as drawn on whole pixels: at least one pixel for one that is written, both within extent.
[[nodiscard]] std::array<float, 2> DrawnInsets(const double first, const double second, const float extent) noexcept {
    const auto whole = [extent](const double inset) {
        return inset > 0.0 ? std::min(extent, std::max(1.0F, static_cast<float>(std::round(inset)))) : 0.0F;
    };
    const float start = whole(first);
    return {start, std::min(whole(second), extent - start)};
}

// The share both insets take so that they fit in extent; 1 when they do.
[[nodiscard]] double FitShare(const double first, const double second, const double extent) noexcept {
    return first + second > extent ? extent / (first + second) : 1.0;
}

} // namespace

UiRoom RoomFor(const Ui::UiDrawCommand& command) noexcept {
    constexpr UiRoom kRect{4, 6};
    if (const auto* image = std::get_if<Ui::UiImageDraw>(&command); image != nullptr && image->slice) {
        return {9 * kRect.vertices, 9 * kRect.indices};
    }
    const auto* box = std::get_if<Ui::UiBoxDraw>(&command);
    if (box == nullptr) return kRect;
    // The fill's rectangle or its middle, and the border's sides.
    UiRoom room{5 * kRect.vertices, 5 * kRect.indices};
    for (const float radius : box->radius) {
        // Six vertices a point: four of the border's band, two of the fill's outline; 27 indices from one to the next.
        // One point more than the curve's own covers a corner whose inside is square.
        const auto points = static_cast<std::size_t>(radius > 0.0F ? SegmentsOf(radius) + 2 : 1);
        room.vertices += 6 * points;
        room.indices += 27 * points;
    }
    return room;
}

void AppendUiRect(Render::Pass2D& pass, const Math::Rect rect, const Math::Rect uv, const Render::Color8 color,
                  const Render::TextureId texture, const Math::Rect clip) {
    std::optional<Math::Rect> drawClip;
    if (!(rect.width > 0.0F) || !(rect.height > 0.0F) || !DrawClipOf(clip, drawClip)) return;
    const auto first = static_cast<std::uint32_t>(pass.vertices.size());
    pass.vertices.push_back({{rect.x, rect.y}, {uv.x, uv.y}, color});
    pass.vertices.push_back({{rect.x + rect.width, rect.y}, {uv.x + uv.width, uv.y}, color});
    pass.vertices.push_back({{rect.x + rect.width, rect.y + rect.height}, {uv.x + uv.width, uv.y + uv.height}, color});
    pass.vertices.push_back({{rect.x, rect.y + rect.height}, {uv.x, uv.y + uv.height}, color});
    const auto indexOffset = static_cast<std::uint32_t>(pass.indices.size());
    AddTriangles(pass, {first, first + 1, first + 2, first, first + 2, first + 3});
    CloseDraw(pass, indexOffset, texture, drawClip);
}

void AppendUiBox(Render::Pass2D& pass, const Ui::UiBoxDraw& box) {
    std::optional<Math::Rect> drawClip;
    if (!DrawClipOf(box.clip, drawClip)) return;
    const float left = box.rect.x;
    const float top = box.rect.y;
    const float right = box.rect.x + box.rect.width;
    const float bottom = box.rect.y + box.rect.height;
    const auto [borderLeft, borderTop, borderRight, borderBottom] = box.border;
    const std::array<Corner, 4> corners{
        Corner{{left, top}, {1.0F, 1.0F}, box.radius[0], borderLeft, borderTop},
        Corner{{right, top}, {-1.0F, 1.0F}, box.radius[1], borderRight, borderTop},
        Corner{{right, bottom}, {-1.0F, -1.0F}, box.radius[2], borderRight, borderBottom},
        Corner{{left, bottom}, {1.0F, -1.0F}, box.radius[3], borderLeft, borderBottom},
    };
    const auto indexOffset = static_cast<std::uint32_t>(pass.indices.size());

    const float insideLeft = left + borderLeft;
    const float insideTop = top + borderTop;
    const float insideRight = right - borderRight;
    const float insideBottom = bottom - borderBottom;
    if (box.fill && insideRight > insideLeft && insideBottom > insideTop) {
        const Render::Color8 fill = ToColor8(*box.fill);
        if (std::none_of(corners.begin(), corners.end(), [](const Corner& corner) { return corner.Round(); })) {
            AddRect(pass, insideLeft, insideTop, insideRight, insideBottom, fill);
        } else {
            AddFill(pass, corners, {(insideLeft + insideRight) * 0.5F, (insideTop + insideBottom) * 0.5F}, fill);
        }
    }

    if (std::any_of(box.border.begin(), box.border.end(), [](const float width) { return width > 0.0F; })) {
        const Render::Color8 color = ToColor8(box.borderColor);
        for (const Corner& corner : corners) {
            if (!corner.Round() || (corner.across <= 0.0F && corner.down <= 0.0F)) continue;
            if (corner.RoundInside()) {
                AddCornerBand(pass, corner, color);
            } else {
                AddCornerBlock(pass, corner, color);
            }
        }
        const auto& [topLeft, topRight, bottomRight, bottomLeft] = corners;
        AddRect(pass, left + topLeft.ExtentAcross(), top, right - topRight.ExtentAcross(), insideTop, color);
        AddRect(pass, left + bottomLeft.ExtentAcross(), insideBottom, right - bottomRight.ExtentAcross(), bottom, color);
        AddRect(pass, left, top + topLeft.ExtentDown(), insideLeft, bottom - bottomLeft.ExtentDown(), color);
        AddRect(pass, insideRight, top + topRight.ExtentDown(), right, bottom - bottomRight.ExtentDown(), color);
    }
    CloseDraw(pass, indexOffset, Render::TextureId{}, drawClip);
}

void AppendUiImage(Render::Pass2D& pass, const Ui::UiImageDraw& image, const UiPicture& picture) {
    const Render::Color8 tint = ToColor8(image.tint);
    const Math::Rect& rect = image.rect;
    const Math::Rect& uv = image.sourceUv;
    if (!image.slice) {
        AppendUiRect(pass, rect, uv, tint, picture.texture, image.clip);
        return;
    }
    // Insets past the picture are held in it, and corners past the element in the element, all four in one
    // proportion so that they keep their shape.
    std::array<double, 4> insets{};
    std::copy(image.slice->insets.begin(), image.slice->insets.end(), insets.begin());
    const double inPicture = std::min(FitShare(insets[0], insets[2], static_cast<double>(uv.width) * picture.size.x),
                                      FitShare(insets[1], insets[3], static_cast<double>(uv.height) * picture.size.y));
    for (double& inset : insets) inset *= inPicture;
    const double scale = image.slice->scale;
    const double drawn = scale * std::min(FitShare(insets[0] * scale, insets[2] * scale, rect.width),
                                          FitShare(insets[1] * scale, insets[3] * scale, rect.height));
    const auto [left, right] = DrawnInsets(insets[0] * drawn, insets[2] * drawn, rect.width);
    const auto [top, bottom] = DrawnInsets(insets[1] * drawn, insets[3] * drawn, rect.height);
    const std::array<float, 4> xs{0.0F, left, rect.width - right, rect.width};
    const std::array<float, 4> ys{0.0F, top, rect.height - bottom, rect.height};
    const std::array<float, 4> us{0.0F, static_cast<float>(insets[0] / picture.size.x),
                                  uv.width - static_cast<float>(insets[2] / picture.size.x), uv.width};
    const std::array<float, 4> vs{0.0F, static_cast<float>(insets[1] / picture.size.y),
                                  uv.height - static_cast<float>(insets[3] / picture.size.y), uv.height};
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 3; ++column) {
            AppendUiRect(pass, {rect.x + xs[column], rect.y + ys[row], xs[column + 1] - xs[column], ys[row + 1] - ys[row]},
                         {uv.x + us[column], uv.y + vs[row], us[column + 1] - us[column], vs[row + 1] - vs[row]}, tint,
                         picture.texture, image.clip);
        }
    }
}

} // namespace GYO::Engine::UiRender
