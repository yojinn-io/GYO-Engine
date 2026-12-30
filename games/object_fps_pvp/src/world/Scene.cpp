#include "object_fps_pvp/world/Scene.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "world/SceneBindings.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::world {

namespace Json = GYO::Engine::Json;

namespace {

// The member of a scene object that names its kind (scene-format: "set", the kind of object).
constexpr const char* kKindMember = "set";
constexpr const char* kBindingsMember = "on";
constexpr const char* kStateMember = "state";

// What an error says of an object of a kind, before what is wrong with it.
std::string ObjectAt(const std::size_t index, const std::uint64_t id) {
    return "object " + std::to_string(index) + " (id " + std::to_string(id) + "): ";
}
std::string OfKind(const std::string& kind) { return "kind '" + kind + "': "; }

// Reads one object into the scene; ids: those of the objects before it. The first thing wrong is thrown, with problem
// saying what is known of it by then.
void ReadSceneObject(const Json::Value& item, const std::size_t index, const std::vector<SceneKind>& kinds, const SceneTables& tables,
                     std::set<std::uint64_t>& ids, SceneContent& scene, SceneProblem& problem) {
    problem.detail = "object " + std::to_string(index) + ": ";
    const auto object = data::AsObject(item, "an object");
    const std::uint64_t id = data::Unsigned(data::Member(object, "id"), "id");
    if (id == 0 || id > kMaxSceneObjectId) throw std::runtime_error("id is not 1 to " + std::to_string(kMaxSceneObjectId));
    problem.object = static_cast<std::uint32_t>(id);
    problem.detail = ObjectAt(index, id);
    if (!ids.insert(id).second) throw std::runtime_error("id is another object's");
    // A misspelt "on" would leave the object doing what it always does, and nothing would say why.
    data::OnlyFields(object, {"id", kKindMember, "data", kBindingsMember, kStateMember}, "an object", {});
    const std::string name = data::String(data::Member(object, kKindMember), kKindMember);
    const auto found = std::find_if(kinds.begin(), kinds.end(), [&](const SceneKind& kind) { return kind.name == name; });
    if (found == kinds.end()) throw std::runtime_error("the game has no scene kind '" + name + "'");
    const auto fields = data::AsObject(data::Member(object, "data"), "data");
    SceneProblem why;
    auto read = found->readScene(fields, tables, why);
    if (!read) {
        problem.member = why.member;
        problem.message = why.message;
        problem.because = why.because;
        throw std::runtime_error(OfKind(name) + why.detail);
    }
    problem.detail += OfKind(name);
    SceneObject made{.id = *problem.object, .kind = name, .data = std::move(*read)};
    if (data::HasMember(object, kStateMember)) made.stateOf = ReadStateOf(data::Member(object, kStateMember), *found);
    if (data::HasMember(object, kBindingsMember)) made.on = ReadBindings(data::Member(object, kBindingsMember), *found);
    // Its own; LinkStates gives one that has another's state that one's.
    if (found->onOff) made.onOff = OnOffStart{.on = made.data.startsOn.value_or(false)};
    scene.objects.push_back(std::move(made));
}

} // namespace

SceneRead ReadScene(const std::string_view text, const std::vector<SceneKind>& kinds, const SceneTables& tables) {
    SceneRead read;
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the scene");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported scene version");
        read.scene.id = data::String(data::Member(json, "id"), "id");
        if (read.scene.id.empty() || read.scene.id.size() > sim::kMaxContentIdBytes) {
            throw std::runtime_error("id is 1 to " + std::to_string(sim::kMaxContentIdBytes) + " bytes");
        }
        const auto objects = data::Member(json, "objects").AsArray();
        if (!objects) throw std::runtime_error("objects is not an array");
        std::size_t index = 0;
        std::set<std::uint64_t> ids;
        for (const auto item : objects.value()) {
            SceneProblem problem;
            try {
                ReadSceneObject(item, index++, kinds, tables, ids, read.scene, problem);
            } catch (const data::FieldRefused& refused) {
                problem.member = refused.Member();
                problem.message = refused.Message();
                problem.detail += refused.what();
                read.problems.push_back(std::move(problem));
            } catch (const std::exception& exception) {
                problem.detail += exception.what();
                read.problems.push_back(std::move(problem));
            }
        }
    } catch (const std::exception& exception) {
        read.problems.push_back({.object = {}, .member = {}, .message = {}, .detail = exception.what()});
    }
    return read;
}

std::optional<SceneContent> ParseScene(const std::string_view text, const std::vector<SceneKind>& kinds, const SceneTables& tables,
                                       std::string& error) {
    error.clear();
    SceneRead read = ReadScene(text, kinds, tables);
    if (read.problems.empty()) return std::move(read.scene);
    error = std::move(read.problems.front().detail);
    return std::nullopt;
}

std::optional<SceneProblem> LinkScene(SceneContent& scene, const std::vector<SceneKind>& kinds, const SceneSite& site) {
    std::optional<SceneFault> fault = LinkStates(scene, kinds);
    if (!fault) fault = LinkBindings(scene, kinds);
    for (const SceneKind& kind : kinds) {
        if (!fault && kind.link) fault = kind.link(scene, site);
    }
    if (!fault) return std::nullopt;
    const SceneObject& object = scene.objects.at(fault->object);
    return SceneProblem{.object = object.id, .member = std::move(fault->member), .message = std::move(fault->message),
                        .detail = ObjectAt(fault->object, object.id) + OfKind(object.kind) + fault->what};
}

void HashValue(K::Hasher& h, const WrittenAct& v) {
    HashValue(h, v.target);
    HashValue(h, v.action);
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
        // Each after a mark, and only where it is written: an object without it hashes as before.
        if (object->stateOf) {
            HashValue(h, std::string(kStateMember));
            HashValue(h, *object->stateOf);
        }
        if (object->on.empty()) continue;
        HashValue(h, std::string(kBindingsMember));
        for (const auto& [event, acts] : object->on) {
            HashValue(h, event);
            HashValue(h, acts);
        }
    }
    return Digest64(h);
}

std::vector<K::EntityId> PutScene(const SceneContent& scene, K::World& world) {
    std::vector<K::EntityId> put;
    for (const SceneObject& object : scene.objects) {
        GYO_ASSERT(object.bindings.events.size() == object.on.size() && "LinkScene comes before");
        GYO_ASSERT((!object.stateOf || object.onOff->follows != 0) && "LinkScene comes before");
        if (object.onOff) PutOnOff(world, SceneEntity(object.id), *object.onOff);
        object.data.put(world, SceneEntity(object.id));
        if (!object.on.empty()) world.Insert(SceneEntity(object.id), object.bindings);
        put.push_back(SceneEntity(object.id));
    }
    return put;
}

} // namespace object_fps_pvp::world
