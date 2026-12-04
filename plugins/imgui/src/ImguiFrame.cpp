#include "plugins/imgui/ImguiFrame.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include <imgui.h>

namespace GYO::Plugins::Imgui {

// The frame data copies Dear ImGui's buffers as they are: its vertex is render's Vertex2D byte for byte (position,
// uv, colour; IM_COL32 packs R in the lowest byte, so the bytes in memory are R, G, B, A on the little-endian
// platforms GYO builds for), its index is 32 bits (ImguiConfig.hpp) and its texture id is 64 bits.
static_assert(sizeof(ImDrawVert) == sizeof(Engine::Render::Vertex2D));
static_assert(offsetof(ImDrawVert, pos) == offsetof(Engine::Render::Vertex2D, position));
static_assert(offsetof(ImDrawVert, uv) == offsetof(Engine::Render::Vertex2D, uv));
static_assert(offsetof(ImDrawVert, col) == offsetof(Engine::Render::Vertex2D, color));
static_assert(std::is_same_v<ImDrawIdx, std::uint32_t> || (sizeof(ImDrawIdx) == 4 && std::is_unsigned_v<ImDrawIdx>));
static_assert(std::is_same_v<ImTextureID, std::uint64_t> || sizeof(ImTextureID) == sizeof(std::uint64_t));
static_assert(ImTextureID_Invalid == 0);

} // namespace GYO::Plugins::Imgui
