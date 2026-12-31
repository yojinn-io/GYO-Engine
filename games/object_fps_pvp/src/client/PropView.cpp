#include "client/PropView.hpp"

#include "client/ModelDraw.hpp"
#include "client/SceneLight.hpp"
#include "client/SystemMounts.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <cstdint>
#include <utility>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace WA = GYO::Engine::WorldAsset;

namespace {

K::SystemResult ShowProps(K::ResMut<PropsToShow> toShow, K::Res<WA::AssetView> view, K::Res<WA::AssetRequests> requests, K::Res<SceneLight> light,
                          K::Spawn<K::Bundle<R::Mesh3d, R::MeshMaterial3d, T::Transform, T::GlobalTransform, ShownProp>> spawn) {
    std::vector<std::string> loaded;
    for (const auto& [id, of] : toShow.Read().byModel) {
        const GYO::Engine::Model::ModelData* const model = of.props.empty() ? nullptr : view->Get(of.model);
        if (model == nullptr) continue;
        loaded.push_back(id);
        for (std::uint32_t m = 0; m < model->meshes.size(); ++m) {
            const R::Mesh3d mesh = MeshOf(of.model, *model, m, *requests);
            const R::MeshMaterial3d material = MaterialOf(*light, mesh, *model);
            for (const PW::PlacedProp& prop : of.props) {
                // Without a SkinPose a model is drawn at rest, as its boxes were worked out (world::PropModelOf).
                auto spawned = spawn.New(mesh, material, prop.pose, T::GlobalTransform{T::ToMatrix(prop.pose)}, ShownProp{prop.entity});
                if (!spawned) return Base::Err(std::move(spawned).error());
            }
        }
    }
    for (const std::string& id : loaded) toShow->byModel.at(id).props.clear();
    return {};
}

} // namespace

void RegisterPropViewTypes(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Resource<PropsToShow>({.name = "object_fps_pvp.PropsToShow"});
    r.Component<ShownProp>({.name = "object_fps_pvp.ShownProp"});
}

void BuildPropView(O::WorldSetup& setup) { setup.Registrar().AddSystem<&ShowProps>(InUpdate("object_fps_pvp.ShowProps")); }

void PrepareProps(K::World& world, const std::vector<PW::PlacedProp>& props) {
    const WA::AssetRequests& requests = *world.Resource<WA::AssetRequests>();
    PropsToShow toShow;
    for (const PW::PlacedProp& prop : props) {
        const auto [of, isNew] = toShow.byModel.try_emplace(prop.model);
        if (isNew) of->second.model = requests.Load<GYO::Engine::Model::ModelData>(A::AssetId(prop.model));
        of->second.props.push_back(prop);
    }
    world.SetResource(std::move(toShow));
}

} // namespace object_fps_pvp::client
