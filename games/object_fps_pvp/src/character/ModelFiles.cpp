#include "character/ModelFiles.hpp"

#include "data/JsonFields.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/base/Error.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/model/FbxLoader.hpp"
#include "engine/model/Retarget.hpp"

#include <cstddef>
#include <span>
#include <sstream>
#include <stdexcept>

namespace object_fps_pvp::character {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace IO = GYO::Engine::IO;

namespace {

std::vector<std::byte> ReadBytes(IO::FS::NativeFileSystem& fs, const std::string& path) {
    auto uri = IO::FS::NativeFileUri(path);
    if (!uri) throw std::runtime_error(path + ": " + Base::Describe(uri.error()));
    auto bytes = IO::Helpers::ReadAllBytes(fs, *uri);
    if (!bytes) throw std::runtime_error(path + ": " + Base::Describe(bytes.error()));
    return std::move(*bytes);
}

std::string TextOf(const std::vector<std::byte>& bytes) { return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()); }

} // namespace

ModelFiles::ModelFiles(std::string root, data::GivenFiles* const given) : root_(std::move(root)), given_(given) {
    const std::string text = TextAt("asset_catalog.json");
    const auto document = data::ParseDocument(text);
    const auto catalog = data::AsObject(document.Root(), "asset_catalog.json");
    const auto assets = data::Member(catalog, "assets").AsArray();
    if (!assets) throw std::runtime_error("asset_catalog.json: assets is not an array");
    for (const auto item : assets.value()) {
        const auto asset = data::AsObject(item, "a catalog entry");
        Entry entry;
        entry.path = data::String(data::Member(asset, "path"), "path");
        if (data::HasMember(asset, "settings")) {
            const auto settings = data::AsObject(data::Member(asset, "settings"), "settings");
            if (data::HasMember(settings, "meshes")) {
                const auto meshes = data::Member(settings, "meshes").AsBool();
                entry.meshes = meshes ? *meshes : true;
            }
        }
        entries_[data::String(data::Member(asset, "id"), "id")] = entry;
    }
}

const ModelFiles::Entry& ModelFiles::EntryOf(const std::string& id) const {
    const auto found = entries_.find(id);
    if (found == entries_.end()) throw std::runtime_error("asset_catalog.json has no '" + id + "'");
    return found->second;
}

const std::string* ModelFiles::FindPath(const std::string& id) const {
    const auto found = entries_.find(id);
    return found != entries_.end() ? &found->second.path : nullptr;
}

std::vector<std::byte> ModelFiles::Bytes(const std::string& path) {
    const std::string* const given = given_ == nullptr ? nullptr : given_->Take(path);
    if (given == nullptr) return ReadBytes(fs_, root_ + "/" + path);
    const auto bytes = std::as_bytes(std::span(*given));
    return {bytes.begin(), bytes.end()};
}

std::string ModelFiles::TextAt(const std::string& path) { return TextOf(ReadBytes(fs_, root_ + "/" + path)); }

std::string ModelFiles::Text(const std::string& id) { return TextOf(Bytes(EntryOf(id).path)); }

Model::ModelData ModelFiles::Fbx(const std::string& id) {
    const Entry& entry = EntryOf(id);
    const std::string path = root_ + "/" + entry.path;
    const std::vector<std::byte> bytes = Bytes(entry.path);
    Model::FbxLoader loader;
    Model::FbxSettings settings;
    settings.textures = false;
    settings.meshes = entry.meshes;
    A::LoadContext context(A::AssetId(id), entry.path, bytes.size());
    auto model = loader.Load(bytes, settings, context);
    if (!model) throw std::runtime_error(path + ": " + Base::Describe(model.error()));
    if (const auto scaled = ScaleRefusal(*model)) throw std::runtime_error(path + ": " + *scaled);
    return std::move(*model);
}

std::uint32_t ClipPool::Index(const sim::ClipRef& ref) {
    const auto key = std::make_pair(ref.model, ref.clip);
    if (const auto found = indices_.find(key); found != indices_.end()) return found->second;
    const Library& library = LibraryOf(ref.model);
    const auto clip = library.model.FindClip(ref.clip);
    if (!clip) throw std::runtime_error("the animation library '" + ref.model + "' has no clip '" + ref.clip + "'");
    auto retargeted = Model::Retarget(library.model.nodes, body_.nodes, library.model.clips[*clip], library.binding.bindings, library.binding.settings);
    if (!retargeted) throw std::runtime_error("retargeting '" + ref.clip + "': " + Base::Describe(retargeted.error()));
    clips_.push_back(std::move(*retargeted));
    const auto index = static_cast<std::uint32_t>(clips_.size() - 1);
    indices_.emplace(key, index);
    return index;
}

const ClipPool::Library& ClipPool::LibraryOf(const std::string& id) {
    if (const auto found = libraries_.find(id); found != libraries_.end()) return found->second;
    Library library{files_.Fbx(id), {}};
    const std::string its = "the animation library '" + id + "' (" + files_.PathOf(id) + "): ";
    std::string error;
    auto binding = BindLibrary(library.model, body_, error);
    if (!binding) throw std::runtime_error(its + error);
    library.binding = std::move(*binding);
    if (size_ == Size::Same && library.binding.elsewhere) {
        const std::string larger = Written(library.binding.settings.translationScale);
        throw std::runtime_error(its + "its bone '" + *library.binding.elsewhere + "' is not where the model has it at rest" +
                                 (larger == "1" ? "" : " (the model is " + larger + " times as large as its skeleton)") +
                                 ": give the two the same skeleton of the same size, and export again");
    }
    return libraries_.emplace(id, std::move(library)).first->second;
}

std::string Written(const float value) {
    std::ostringstream out;
    out << value;
    return out.str();
}

} // namespace object_fps_pvp::character
