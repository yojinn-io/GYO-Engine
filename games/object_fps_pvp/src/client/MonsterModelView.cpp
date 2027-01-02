#include "client/MonsterModelView.hpp"

#include "client/ClientScreen.hpp"
#include "client/ModelDraw.hpp"
#include "client/SceneLight.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/character/MonsterModel.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/render/Drawables.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace MD = GYO::Engine::Model;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace WA = GYO::Engine::WorldAsset;

MonsterModelHandles RequestMonsterModels(const character::CharacterTable& characters, const WA::AssetRequests& requests) {
    MonsterModelHandles handles;
    for (std::uint32_t kind = 0; kind < characters.kinds.size(); ++kind) {
        const std::shared_ptr<const character::MonsterRig>& monster = characters.kinds[kind].monster;
        if (monster) handles.emplace(kind, requests.Load<MD::ModelData>(A::AssetId(monster->model->bodyAssetId)));
    }
    return handles;
}

namespace {

// One mesh of a drawn monster or of its corpse (of; its index in the model of the kind), and the look it is in.
struct MonsterMesh final {
    static constexpr bool kInSummary = false;
    K::EntityId of = 0;
    std::uint32_t kind = 0;
    std::uint32_t mesh = 0;
    present::BlockLook look = present::BlockLook::Whole;
};

// The materials of each mesh of a kind's model, by the look: every monster of the kind shares them.
struct MonsterMaterials final {
    static constexpr bool kInSummary = false;
    using Looks = std::array<R::MeshMaterial3d, present::kBlockLooks.size()>;
    std::map<std::pair<std::uint32_t, std::uint32_t>, Looks> meshes;
};

K::SystemResult ShowMonsterModels(K::Res<MonsterFigures> figures, K::Res<MonsterModels> models, K::Res<ClientScreen> screen, K::Res<PW::GameRules> rules,
                                  K::Res<SceneLight> light, K::Res<WA::AssetView> view, K::Res<WA::AssetRequests> requests,
                                  K::Query<K::Write<MonsterMesh>, K::Write<T::Transform>, K::Write<R::SkinPose>, K::Write<R::MeshMaterial3d>> meshes,
                                  K::ResMut<MonsterMaterials> materials,
                                  K::Spawn<K::Bundle<R::Mesh3d, R::MeshMaterial3d, T::Transform, T::GlobalTransform, R::SkinPose, MonsterMesh>> spawn,
                                  K::Despawn despawn) {
    struct Posed final {
        const MonsterFigure* figure = nullptr;
        const MD::ModelData* model = nullptr;
        std::vector<Math::Matrix4> nodes;
    };
    std::map<K::EntityId, Posed> posed;
    character::MonsterPoser poser;
    for (const auto& [id, figure] : figures->figures) {
        const auto handle = models->handles.find(figure.kind);
        const MD::ModelData* model = handle != models->handles.end() ? view->Get(handle->second) : nullptr;
        if (model == nullptr) continue;
        const character::CharacterDefinition& kind = rules->characters.kinds[figure.kind];
        const character::MonsterModel& own = *kind.monster->model;
        // The poses are the rules' copy's, read from the same file: the drawn one must have its nodes.
        if (model->nodes.size() != own.body->nodes.size()) {
            return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, own.bodyAssetId + ": the model the store loaded does not have the monster's nodes"));
        }
        Posed& one = posed[id];
        one.figure = &figure;
        one.model = model;
        character::ModelSpace(own, character::PoseMonster(kind, PW::PoseMomentOf(kind, figure.seen), poser), one.nodes);
    }
    const auto materialOf = [&](const Posed& one, const std::uint32_t mesh, const R::Mesh3d& drawn) -> const R::MeshMaterial3d& {
        const auto [entry, made] = materials->meshes.try_emplace({one.figure->kind, mesh});
        if (made) {
            for (const present::BlockLook look : present::kBlockLooks) {
                entry->second[static_cast<std::size_t>(look)] = MaterialOf(*light, drawn, *one.model, present::TintOf(look, screen->presentation->blockBodies));
            }
        }
        return entry->second[static_cast<std::size_t>(one.figure->look)];
    };
    const auto meshOf = [&](const Posed& one, const std::uint32_t mesh) { return MeshOf(models->handles.at(one.figure->kind), *one.model, mesh, *requests); };
    std::set<K::EntityId> drawn;
    meshes.ForEach([&](const K::EntityId part, K::Mut<MonsterMesh> which, K::Mut<T::Transform> transform, K::Mut<R::SkinPose> pose, K::Mut<R::MeshMaterial3d> material) {
        const auto found = posed.find(which.Read().of);
        if (found == posed.end() || found->second.figure->kind != which.Read().kind) {
            despawn.Entity(part);
            return;
        }
        const Posed& one = found->second;
        drawn.insert(found->first);
        if (!(transform.Read() == one.figure->at)) transform.Get() = one.figure->at;
        pose.Get().nodes = one.nodes;
        if (which.Read().look != one.figure->look) {
            which.Get().look = one.figure->look;
            material.Get() = materialOf(one, which.Read().mesh, meshOf(one, which.Read().mesh));
        }
    });
    // The rest has no mesh yet.
    for (const auto& [id, one] : posed) {
        for (std::uint32_t mesh = 0; !drawn.contains(id) && mesh < one.model->meshes.size(); ++mesh) {
            const R::Mesh3d made = meshOf(one, mesh);
            auto spawned = spawn.New(made, materialOf(one, mesh, made), one.figure->at, T::GlobalTransform{T::ToMatrix(one.figure->at)}, R::SkinPose{one.nodes},
                                     MonsterMesh{id, one.figure->kind, mesh, one.figure->look});
            if (!spawned) return Base::Err(std::move(spawned).error());
        }
    }
    return {};
}

} // namespace

void RegisterMonsterModelTypes(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<MonsterMesh>({.name = "object_fps_pvp.MonsterMesh"});
    r.Resource<MonsterFigures>({.name = "object_fps_pvp.MonsterFigures"});
    r.Resource<MonsterModels>({.name = "object_fps_pvp.MonsterModels"});
    r.Resource<MonsterMaterials>({.name = "object_fps_pvp.MonsterMaterials"});
}

void BuildMonsterModelView(O::WorldSetup& setup) {
    setup.Registrar().AddSystem<&ShowMonsterModels>(InUpdate("object_fps_pvp.ShowMonsterModels", {ShowMonstersSystem{}}));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(MonsterFigures{});
        world.SetResource(MonsterModels{});
        world.SetResource(MonsterMaterials{});
        return {};
    });
}

} // namespace object_fps_pvp::client
