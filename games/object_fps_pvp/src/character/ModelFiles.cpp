#include "character/ModelFiles.hpp"

#include "data/JsonFields.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/base/Error.hpp"
#include "engine/io/helpers/ReadAllBytes.hpp"
#include "engine/model/FbxLoader.hpp"
#include "engine/model/Retarget.hpp"

#include <cstddef>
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

} // namespace

ModelFiles::ModelFiles(std::string root, const std::optional<std::string>& pack) : root_(std::move(root)) {
    AddCatalog(root_);
    if (pack) AddCatalog(*pack);
}

void ModelFiles::AddCatalog(const std::string& root) {
    const std::string text = TextUnder(root, "asset_catalog.json");
    try {
        AddEntries(text, root);
    } catch (const std::runtime_error& failure) {
        throw std::runtime_error(root + "/asset_catalog.json: " + failure.what());
    }
}

void ModelFiles::AddEntries(const std::string& catalogText, const std::string& root) {
    const auto document = data::ParseDocument(catalogText);
    const auto catalog = data::AsObject(document.Root(), "the catalog");
    const auto assets = data::Member(catalog, "assets").AsArray();
    if (!assets) throw std::runtime_error("assets is not an array");
    for (const auto item : assets.value()) {
        const auto asset = data::AsObject(item, "a catalog entry");
        Entry entry;
        entry.root = root;
        entry.path = data::String(data::Member(asset, "path"), "path");
        if (data::HasMember(asset, "settings")) {
            const auto settings = data::AsObject(data::Member(asset, "settings"), "settings");
            if (data::HasMember(settings, "meshes")) {
                const auto meshes = data::Member(settings, "meshes").AsBool();
                entry.meshes = meshes ? *meshes : true;
            }
        }
        const std::string id = data::String(data::Member(asset, "id"), "id");
        // Which of the two would be read is not known. What else a pack may not have, the build says.
        if (const auto known = entries_.find(id); known != entries_.end() && known->second.root != root) {
            throw std::runtime_error("the content has an asset '" + id + "' too");
        }
        entries_[id] = entry;
    }
}

void ModelFiles::NeedEach() {
    for (const auto& [id, entry] : entries_) {
        const std::string path = entry.root + "/" + entry.path;
        const auto uri = IO::FS::NativeFileUri(path);
        if (!uri) throw std::runtime_error(path + ": " + Base::Describe(uri.error()));
        const auto found = fs_.Exists(*uri);
        if (!found) throw std::runtime_error(path + ": " + Base::Describe(found.error()));
        if (!*found) throw std::runtime_error(path + ": the catalog lists it as '" + id + "', and it is not there");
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

std::string ModelFiles::TextAt(const std::string& path) { return TextUnder(root_, path); }

std::string ModelFiles::TextUnder(const std::string& root, const std::string& path) {
    const std::vector<std::byte> bytes = ReadBytes(fs_, root + "/" + path);
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

std::string ModelFiles::Text(const std::string& id) {
    const Entry& entry = EntryOf(id);
    return TextUnder(entry.root, entry.path);
}

Model::ModelData ModelFiles::Fbx(const std::string& id) {
    const Entry& entry = EntryOf(id);
    const std::string path = entry.root + "/" + entry.path;
    const std::vector<std::byte> bytes = ReadBytes(fs_, path);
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
