#include "object_fps_pvp/world/Scene.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::world {

namespace {

// The member of a scene object that names its kind (scene-format: "set", the kind of object).
constexpr const char* kKindMember = "set";

// What an error says of an object of a kind, before what is wrong with it.
std::string ObjectAt(const std::size_t index, const std::uint64_t id) {
    return "object " + std::to_string(index) + " (id " + std::to_string(id) + "): ";
}
std::string OfKind(const std::string& kind) { return "kind '" + kind + "': "; }

} // namespace

std::optional<SceneContent> ParseScene(const std::string_view text, const std::vector<SceneKind>& kinds, const SceneTables& tables,
                                       std::string& error) {
    error.clear();
    std::string where;
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the scene");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported scene version");
        SceneContent scene;
        scene.id = data::String(data::Member(json, "id"), "id");
        if (scene.id.empty() || scene.id.size() > sim::kMaxContentIdBytes) {
            throw std::runtime_error("id is 1 to " + std::to_string(sim::kMaxContentIdBytes) + " bytes");
        }
        const auto objects = data::Member(json, "objects").AsArray();
        if (!objects) throw std::runtime_error("objects is not an array");
        std::size_t index = 0;
        std::set<std::uint64_t> ids;
        for (const auto item : objects.value()) {
            where = "object " + std::to_string(index) + ": ";
            const auto object = data::AsObject(item, "an object");
            const std::uint64_t id = data::Unsigned(data::Member(object, "id"), "id");
            if (id == 0 || id > kMaxSceneObjectId) throw std::runtime_error("id is not 1 to " + std::to_string(kMaxSceneObjectId));
            where = ObjectAt(index++, id);
            if (!ids.insert(id).second) throw std::runtime_error("id is another object's");
            const std::string name = data::String(data::Member(object, kKindMember), kKindMember);
            const auto found = std::find_if(kinds.begin(), kinds.end(), [&](const SceneKind& kind) { return kind.name == name; });
            if (found == kinds.end()) throw std::runtime_error("the game has no scene kind '" + name + "'");
            const auto fields = data::AsObject(data::Member(object, "data"), "data");
            SceneObject read;
            read.id = static_cast<std::uint32_t>(id);
            read.kind = name;
            std::string why;
            auto data = found->readScene(fields, tables, why);
            if (!data) throw std::runtime_error(OfKind(name) + why);
            read.data = std::move(*data);
            scene.objects.push_back(std::move(read));
        }
        return scene;
    } catch (const std::exception& exception) {
        error = where + exception.what();
        return std::nullopt;
    }
}

bool LinkScene(SceneContent& scene, const std::vector<SceneKind>& kinds, const SceneSite& site, std::string& error) {
    error.clear();
    for (const SceneKind& kind : kinds) {
        if (!kind.link) continue;
        if (const std::optional<SceneFault> fault = kind.link(scene, site)) {
            const SceneObject& object = scene.objects.at(fault->object);
            error = ObjectAt(fault->object, object.id) + OfKind(object.kind) + fault->what;
            return false;
        }
    }
    return true;
}

std::uint64_t SceneDigest(const SceneContent& scene) {
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.scene/2"));
    // By id (the file's order is not the scene's content).
    std::vector<const SceneObject*> objects;
    for (const SceneObject& object : scene.objects) objects.push_back(&object);
    std::sort(objects.begin(), objects.end(), [](const SceneObject* a, const SceneObject* b) { return a->id < b->id; });
    HashValue(h, static_cast<std::uint64_t>(objects.size()));
    for (const SceneObject* object : objects) {
        HashValue(h, object->id);
        HashValue(h, object->kind);
        HashValue(h, object->data.digest);
    }
    return Digest64(h);
}

std::vector<K::EntityId> PutScene(const SceneContent& scene, K::World& world) {
    std::vector<K::EntityId> put;
    for (const SceneObject& object : scene.objects) {
        object.data.put(world, SceneEntity(object.id));
        put.push_back(SceneEntity(object.id));
    }
    return put;
}

} // namespace object_fps_pvp::world
