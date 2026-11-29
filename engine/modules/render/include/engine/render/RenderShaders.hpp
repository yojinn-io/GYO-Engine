#pragma once

// The shaders the render World names (render-pipeline declaration 17, Design Invariant RD-16): an id for each name a
// backend carries a shader under (an HLSL file's name without ".hlsl": the built-in ones, and the ones a backend is
// handed besides; B2 adds shaders made from a ShaderData asset). render_world's Resource in the render World; the data
// side gives the ids (as RenderTextures does), a backend reads the table to find a shader by its name (SDL-5: it
// only reads). The ids start at 1 and are never given again; one name has one id. A new render World has a new
// table: a backend keeps its shaders and pipelines by name, never by id, so an id of an earlier World never names the
// wrong one.

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "engine/kernel/Hash.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::Render {

class RenderShaders final {
public:
    // The id of this name, given the first time it is asked for. An empty name is no shader: ShaderId{}.
    ShaderId Named(std::string_view name);
    // The name of an id this table gave; nullptr for ShaderId{} and for an id it did not give.
    [[nodiscard]] const std::string* NameOf(ShaderId id) const noexcept;
    [[nodiscard]] std::size_t Count() const noexcept { return names_.size(); }

private:
    // names_[i] is the name of id i + 1.
    std::vector<std::string> names_;
    std::map<std::string, std::uint32_t, std::less<>> ids_;
};

inline void HashValue(Kernel::Hasher&, const RenderShaders&) {}

} // namespace GYO::Engine::Render
