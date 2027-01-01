#pragma once

#include "editor/foundation/Error.hpp"

#include "engine/audio/Clip.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/model/ModelData.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// An asset's bytes as something to look at or to hear, read as the game reads them. An error is InvalidFormat.
namespace editor::assets {

struct ShownModel final {
    std::shared_ptr<const GYO::Engine::Model::ModelData> model;
    GYO::Engine::Math::Aabb bounds{};             // of what is seen as the file has it, in metres
    std::size_t triangles = 0;
    std::size_t bones = 0; // that move something seen
    // The content path each material's picture is looked for at; empty: it has none.
    std::vector<std::string> pictures;
};

// path: its content path, from which it names its pictures.
[[nodiscard]] Result<ShownModel> ReadModel(std::string_view bytes, const std::string& path);
[[nodiscard]] Result<std::shared_ptr<const GYO::Engine::Image::ImageData>> ReadPicture(std::string_view bytes);
[[nodiscard]] Result<GYO::Engine::Audio::Clip> ReadSound(std::string_view bytes);

// The lowest and the highest that a part of a sound has, -1 to 1, of all its channels.
struct WavePart final {
    float low = 0;
    float high = 0;
};
// The seconds into it at which it is loudest; the first of several.
[[nodiscard]] double LoudestOf(const GYO::Engine::Audio::Clip& clip);
[[nodiscard]] std::vector<WavePart> WaveOf(const GYO::Engine::Audio::Clip& clip, std::size_t parts, double from = 0, double to = 1);

} // namespace editor::assets
