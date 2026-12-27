#pragma once

// A Pass2D drawn on the CPU, so a test looks at pixels without a GPU: triangles by the GPU's rule (a pixel is drawn when
// its centre is inside, or on a top or a left edge; positions on 1/256 of a pixel), the vertex colours between the
// vertices, clips by render's ClipToPixels, straight alpha blended in the stored bytes' scale. Textures are not read.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "engine/math/geometry/Rect.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Test::UiSupport {

struct PassPicture final {
    // 0..1 of red, green and blue.
    using Pixel = std::array<float, 3>;

    PassPicture(const Engine::Render::Pass2D& pass, const int pictureWidth, const int pictureHeight)
        : width(pictureWidth), height(pictureHeight), pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {
        namespace R = Engine::Render;
        const Engine::Math::Rect view{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
        const R::TargetSize size{static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)};
        for (const R::Draw2D& draw : pass.draws) {
            const R::PixelRect clip = R::ClipToPixels(draw.clip, view, size);
            for (std::uint32_t i = 0; i + 2 < draw.indexCount; i += 3) {
                const auto vertex = [&](const std::uint32_t at) {
                    return pass.vertices[pass.indices[draw.indexOffset + i + at] + draw.vertexOffset];
                };
                Triangle({vertex(0), vertex(1), vertex(2)}, clip);
            }
        }
    }

    [[nodiscard]] const Pixel& At(const int x, const int y) const {
        return pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
    }

    int width;
    int height;
    std::vector<Pixel> pixels;

private:
    void Triangle(std::array<Engine::Render::Vertex2D, 3> v, const Engine::Render::PixelRect& clip) {
        std::array<std::array<std::int64_t, 2>, 3> p{};
        for (std::size_t i = 0; i < 3; ++i) {
            p[i] = {std::llround(static_cast<double>(v[i].position.x) * 256.0), std::llround(static_cast<double>(v[i].position.y) * 256.0)};
        }
        const auto cross = [](const auto& a, const auto& b, const std::int64_t x, const std::int64_t y) {
            return (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]);
        };
        std::int64_t area = cross(p[0], p[1], p[2][0], p[2][1]);
        if (area == 0) return;
        if (area < 0) {
            std::swap(p[1], p[2]);
            std::swap(v[1], v[2]);
            area = -area;
        }
        const auto [left, right] = std::minmax({p[0][0], p[1][0], p[2][0]});
        const auto [top, bottom] = std::minmax({p[0][1], p[1][1], p[2][1]});
        const int x0 = std::max(static_cast<int>(clip.x), static_cast<int>(left / 256) - 1);
        const int x1 = std::min(static_cast<int>(clip.x + clip.width), static_cast<int>(right / 256) + 1);
        const int y0 = std::max(static_cast<int>(clip.y), static_cast<int>(top / 256) - 1);
        const int y1 = std::min(static_cast<int>(clip.y + clip.height), static_cast<int>(bottom / 256) + 1);
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                std::array<double, 3> share{};
                bool inside = true;
                for (std::size_t i = 0; i < 3 && inside; ++i) {
                    // The edge across from vertex i. With y down and this winding a top edge runs right, a left one up.
                    const auto& a = p[(i + 1) % 3];
                    const auto& b = p[(i + 2) % 3];
                    const std::int64_t at = cross(a, b, x * 256 + 128, y * 256 + 128);
                    const bool topLeft = (a[1] == b[1] && b[0] > a[0]) || b[1] < a[1];
                    inside = at > 0 || (at == 0 && topLeft);
                    share[i] = static_cast<double>(at) / static_cast<double>(area);
                }
                if (inside) Blend(x, y, v, share);
            }
        }
    }

    void Blend(const int x, const int y, const std::array<Engine::Render::Vertex2D, 3>& v, const std::array<double, 3>& share) {
        std::array<double, 4> color{};
        for (std::size_t i = 0; i < 3; ++i) {
            const Engine::Render::Color8 c = v[i].color;
            color[0] += share[i] * c.r / 255.0;
            color[1] += share[i] * c.g / 255.0;
            color[2] += share[i] * c.b / 255.0;
            color[3] += share[i] * c.a / 255.0;
        }
        Pixel& to = pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
        for (std::size_t i = 0; i < 3; ++i) {
            to[i] = static_cast<float>(color[i] * color[3] + static_cast<double>(to[i]) * (1.0 - color[3]));
        }
    }
};

} // namespace GYO::Test::UiSupport
