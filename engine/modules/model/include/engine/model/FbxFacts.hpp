#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/model/FbxLoader.hpp"

// What an FBX file holds that a ModelData leaves out, for whoever takes files in
// from elsewhere (an importer, a check of a content folder). It says what is
// there, not what is right.

namespace GYO::Engine::Model {

// A picture on a property of a material, used by the loader or not.
struct FbxPicture final {
    // As the file calls it ("DiffuseColor", "NormalMap").
    std::string property;
    // The file name as Material::baseColorTexture has it; the absolute one when
    // there is no relative one.
    std::string path;
    // It is what Material::baseColor is painted with.
    bool isBaseColor = false;
};

struct FbxFacts final {
    // Of each of ModelData::materials, in its order. (A file from before FBX 7
    // has its pictures on the meshes: they are not here.)
    std::vector<std::vector<FbxPicture>> pictures;
    // The file names of the pictures whose bytes are in the file, whether or
    // not a material has them.
    std::vector<std::string> embedded;
    // Something in the file has keys: of a clip, or of none (then ModelData has
    // no clip that would tell).
    bool isAnimated = false;
};

// Fails as FbxLoader does, with its codes NotFbx and Undecodable.
[[nodiscard]] Base::Result<FbxFacts, Base::Error<FbxLoaderCode>> ReadFbxFacts(std::span<const std::byte> bytes);

} // namespace GYO::Engine::Model
