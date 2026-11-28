#include "BootLogoPass.hpp"

#include <algorithm>
#include <cmath>

namespace GYO::Engine::BootLogo::Detail {

std::optional<Math::Rect> PictureRect(const std::uint32_t targetWidth, const std::uint32_t targetHeight, const std::uint32_t pictureWidth,
                                      const std::uint32_t pictureHeight, const float heightShare) {
    if (targetWidth == 0 || targetHeight == 0 || pictureWidth == 0 || pictureHeight == 0) return std::nullopt;
    const float targetW = static_cast<float>(targetWidth);
    const float targetH = static_cast<float>(targetHeight);
    const float aspect = static_cast<float>(pictureWidth) / static_cast<float>(pictureHeight);
    float height = std::min(targetW, targetH) * heightShare;
    float width = height * aspect;
    if (width > targetW) {
        width = targetW;
        height = width / aspect;
    }
    return Math::Rect{(targetW - width) * 0.5F, (targetH - height) * 0.5F, width, height};
}

namespace {

std::uint8_t Scaled(const std::uint8_t value, const float opacity) {
    return static_cast<std::uint8_t>(std::lround(static_cast<float>(value) * std::clamp(opacity, 0.0F, 1.0F)));
}

// Two triangles of a rectangle, uv over the whole texture.
void AddQuad(Render::Pass2D& pass, const Math::Rect& r, const Render::Color8 color, const Render::TextureId texture) {
    const auto base = static_cast<std::uint32_t>(pass.vertices.size());
    const auto first = static_cast<std::uint32_t>(pass.indices.size());
    pass.vertices.push_back({{r.x, r.y}, {0.0F, 0.0F}, color});
    pass.vertices.push_back({{r.x + r.width, r.y}, {1.0F, 0.0F}, color});
    pass.vertices.push_back({{r.x + r.width, r.y + r.height}, {1.0F, 1.0F}, color});
    pass.vertices.push_back({{r.x, r.y + r.height}, {0.0F, 1.0F}, color});
    for (const std::uint32_t i : {0U, 1U, 2U, 0U, 2U, 3U}) pass.indices.push_back(i);
    Render::Draw2D draw;
    draw.texture = texture;
    draw.blend = Render::BlendMode::Alpha;
    draw.indexOffset = first;
    draw.indexCount = 6;
    draw.vertexOffset = base;
    pass.draws.push_back(draw);
}

} // namespace

Render::Pass2D LogoPass(const Render::Color8 background, const float opacity, const std::optional<TargetPixels> target,
                        const Render::TextureId texture, const std::optional<Math::Rect> picture) {
    Render::Pass2D pass;
    pass.target = std::nullopt;  // the main target
    const Math::Rect whole = target ? Math::Rect{0.0F, 0.0F, static_cast<float>(target->width), static_cast<float>(target->height)}
                                    : Math::Rect{0.0F, 0.0F, 1.0F, 1.0F};
    pass.view = whole;
    Render::Color8 under = background;
    under.a = Scaled(background.a, opacity);
    AddQuad(pass, whole, under, Render::TextureId{});
    if (picture) AddQuad(pass, *picture, Render::Color8{255, 255, 255, Scaled(255, opacity)}, texture);
    return pass;
}

} // namespace GYO::Engine::BootLogo::Detail
