#pragma once

// What world_imgui hands imgui_render (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 4.2,
// points 2, 6 and 7), so the render World reads plain data through the Extract and never touches Dear ImGui's
// context:
// - ImguiFrame: this frame's draw data, copied out of the context at the end of the frame. No pointer into Dear ImGui
//   is kept: a draw's texture is the id Dear ImGui resolved when it was copied.
// - ImguiTextureSet: Dear ImGui's own textures as they stand, each with a revision. The render side brings its
//   textures up to the revisions it sees, so an Extract that comes twice over one frame, misses one, or a render World
//   made anew, all end with the same textures (as ui_render's glyph atlas, by revision).
//
// Texture ids (ImTextureID, 64 bits): a texture of Dear ImGui's own (its font atlas) is the key world_imgui gave it,
// from 1; a render target of the source World (render's RenderTargets) is ImguiTargetTexture(target), its id with
// kImguiTargetBit set. The two never meet. 0 is Dear ImGui's ImTextureID_Invalid.
//
// Coordinates are Dear ImGui's: logical pixels of the camera's viewport, origin at its top-left corner, y down.

#include <cstddef>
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

// One changed region of a texture and the revision the change made.
struct ImguiTextureChange final {
    std::uint64_t revision = 0;
    Engine::Render::TextureRegion region{};
};

// One of Dear ImGui's own textures as it stands. Pixels: 4 bytes R, G, B, A per pixel, alpha straight, rows with no
// padding.
struct ImguiTexture final {
    std::uint64_t key = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    // 1 when made; one more for every change.
    std::uint64_t revision = 0;
    // The whole content at this revision.
    std::vector<std::uint8_t> pixels;
    // The latest changes, oldest first, at most kImguiChangesKept: a reader that applied a revision older than the
    // first change's previous one takes the whole texture.
    std::vector<ImguiTextureChange> changes;
};

// How many changes a texture keeps for readers that are behind.
inline constexpr std::size_t kImguiChangesKept = 64;

// world_imgui's Resource in the source World: Dear ImGui's textures that live. A texture Dear ImGui let go is not here.
struct ImguiTextureSet final {
    // Which context made them (a new context, as after the World is replaced, has its own textures: the render side
    // lets the old ones go).
    std::uint64_t context = 0;
    std::vector<ImguiTexture> textures;
};

// world_imgui's Resource in the source World: this frame's draw data.
struct ImguiFrame final {
    // The source camera entity the UI is drawn over (ImguiCamera's, or the default); nullopt: none, nothing is drawn.
    std::optional<std::uint64_t> camera;
    // Dear ImGui's display this frame (its coordinates): the camera viewport's logical size when the UI was laid out.
    Engine::Math::Vec2 displaySize{};
    // The draw lists one after another (Dear ImGui's vertex layout is render's Vertex2D).
    std::vector<Engine::Render::Vertex2D> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<ImguiDraw> draws;
};

// What the OS and Dear ImGui did this frame, different on every machine: hashed as nothing (as input's Messages).
inline void HashValue(Kernel::Hasher&, const ImguiFrame&) {}
inline void HashValue(Kernel::Hasher&, const ImguiTextureSet&) {}

} // namespace GYO::Plugins::Imgui
