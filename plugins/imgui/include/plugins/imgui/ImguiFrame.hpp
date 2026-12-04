#pragma once

// What world_imgui hands imgui_render each frame (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md,
// section 4.2, points 2, 6 and 7): Dear ImGui's draw data and its textures' asks, copied out of the context at the
// end of the frame, so the render World reads plain data through the Extract and never touches the context. No
// pointer into Dear ImGui is kept: a draw's texture is the id Dear ImGui resolved when it was copied.
//
// Texture ids (ImTextureID, 64 bits): a texture of Dear ImGui's own (its font atlas) is the key world_imgui gave it,
// from 1; a render target of the source World (render's RenderTargets) is ImguiTargetTexture(target), its id with
// kImguiTargetBit set. The two never meet. 0 is Dear ImGui's ImTextureID_Invalid.
//
// Coordinates are Dear ImGui's: logical pixels of the camera's viewport, origin at its top-left corner, y down.

#include <cstdint>
#include <optional>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/kernel/Hash.hpp"
#include "engine/math/geometry/Rect.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Plugins::Imgui {

// The bit that marks a texture id as a render target's.
inline constexpr std::uint64_t kImguiTargetBit = 1ULL << 63U;

// The texture id ImGui::Image takes to show a render target of the source World (a preview camera's CameraTarget):
// imgui_render draws what the render World made for that target (render's TargetTextures). The main target has none
// (it is the window the UI is drawn on).
[[nodiscard]] constexpr std::uint64_t ImguiTargetTexture(const Engine::Camera::CameraTarget target) noexcept {
    return kImguiTargetBit | target.id;
}

// The render target a texture id names, or nullopt (a texture of Dear ImGui's own).
[[nodiscard]] constexpr std::optional<Engine::Camera::CameraTarget> TargetOfTexture(const std::uint64_t texture) noexcept {
    if ((texture & kImguiTargetBit) == 0) return std::nullopt;
    return Engine::Camera::CameraTarget{static_cast<std::uint32_t>(texture & 0xFFFFFFFFULL)};
}

// One draw: indexCount indices from indexOffset of the frame's indices, each plus vertexOffset naming a vertex.
struct ImguiDraw final {
    std::uint64_t texture = 0;
    // Only what lies inside is drawn, in logical pixels.
    Engine::Math::Rect clip{};
    std::uint32_t indexOffset = 0;
    std::uint32_t indexCount = 0;
    std::uint32_t vertexOffset = 0;
};

// An ask about one of Dear ImGui's own textures (its ImTextureData's WantCreate, WantUpdates and WantDestroy), in the
// order they were made. Pixels: 4 bytes R, G, B, A per pixel, alpha straight, rows with no padding.
struct ImguiTextureOp final {
    enum class Kind : std::uint8_t {
        // A new texture of width x height; pixels its whole content.
        Create = 1,
        // region of the texture gets pixels.
        Update,
        // The texture is let go.
        Destroy,
    };
    Kind kind = Kind::Create;
    std::uint64_t key = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    Engine::Render::TextureRegion region{};
    std::vector<std::uint8_t> pixels;
};

// world_imgui's Resource in the source World: this frame's draw data.
struct ImguiFrame final {
    // Which context made it (a new context, as after the World is replaced, has its own textures: the render side
    // lets the old ones go).
    std::uint64_t context = 0;
    // The source camera entity the UI is drawn over (ImguiCamera's, or the default); nullopt: none, nothing is drawn.
    std::optional<std::uint64_t> camera;
    // Dear ImGui's display size this frame: the camera viewport's logical size.
    Engine::Math::Vec2 displaySize{};
    // The draw lists one after another (Dear ImGui's vertex layout is render's Vertex2D).
    std::vector<Engine::Render::Vertex2D> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<ImguiDraw> draws;
    std::vector<ImguiTextureOp> textures;
};

// What the OS and Dear ImGui did this frame, different on every machine: hashed as nothing (as input's Messages).
inline void HashValue(Kernel::Hasher&, const ImguiFrame&) {}

} // namespace GYO::Plugins::Imgui
