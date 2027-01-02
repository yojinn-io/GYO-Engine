#pragma once

// Reading the content's catalog, its models and texts by their ids, for the readers of a rig, of a monster's model and of a
// prop's; and the clips put onto a body.

#include "object_fps_pvp/character/BodyModel.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::character {

// The files under a content root, by path and by the ids of its asset_catalog.json (the game's Data Contract with the asset
// Module). Each reader throws std::runtime_error naming the file.
// pack: the content root of the private animations, when they are not put in the content yet (a deployment has them there):
// the ids of its catalog too, their files under it. An id both have is refused.
class ModelFiles final {
public:
    explicit ModelFiles(std::string root, const std::optional<std::string>& pack = {});

    // Throws when a file of the catalogs is not there. What is in them is not read.
    void NeedEach();
    // From the root.
    [[nodiscard]] std::string TextAt(const std::string& path);
    [[nodiscard]] std::string Text(const std::string& id);
    // Refuses one that is scaled (ScaleRefusal). Without its textures: a Client draws the store's copy, which has them.
    [[nodiscard]] Model::ModelData Fbx(const std::string& id);
    [[nodiscard]] const std::string& PathOf(const std::string& id) const { return EntryOf(id).path; }
    // nullptr: the catalog has none of this id.
    [[nodiscard]] const std::string* FindPath(const std::string& id) const;

private:
    struct Entry final {
        std::string root;
        std::string path;
        bool meshes = true;
    };
    [[nodiscard]] const Entry& EntryOf(const std::string& id) const;
    void AddCatalog(const std::string& root);
    void AddEntries(const std::string& catalogText, const std::string& root);
    [[nodiscard]] std::string TextUnder(const std::string& root, const std::string& path);

    std::string root_;
    GYO::Engine::IO::FS::NativeFileSystem fs_;
    std::map<std::string, Entry> entries_;
};

// Clips put onto the body, each once: each library read once and bound to the body by node name (BindLibrary).
class ClipPool final {
public:
    // Whether a library may be of another size than the body, its clips made as much larger; Same: every bone of the two is at
    // the same place at rest.
    enum class Size : std::uint8_t { Any, Same };

    ClipPool(ModelFiles& files, const Model::ModelData& body, std::vector<Model::AnimationClip>& clips, const Size size = Size::Any)
        : files_(files), body_(body), clips_(clips), size_(size) {}

    // The pool index of a clip, retargeting it the first time.
    std::uint32_t Index(const sim::ClipRef& ref);

private:
    struct Library final {
        Model::ModelData model;
        LibraryBinding binding;
    };
    const Library& LibraryOf(const std::string& id);

    ModelFiles& files_;
    const Model::ModelData& body_;
    std::vector<Model::AnimationClip>& clips_;
    Size size_;
    std::map<std::string, Library> libraries_;
    std::map<std::pair<std::string, std::string>, std::uint32_t> indices_;
};

// As a person writes it: 1.8, not 1.800000.
[[nodiscard]] std::string Written(float value);

} // namespace object_fps_pvp::character
