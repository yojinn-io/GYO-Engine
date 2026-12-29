#include "client/MonsterMarks.hpp"

#include "client/ClientScreen.hpp"
#include "client/MonsterView.hpp"
#include "client/RemoteView.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/render/Drawables.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <variant>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;

std::vector<GroundMark> GroundMarksOf(const character::CharacterDefinition& kind, const PW::MonsterBody& body, const PW::ActMoment& moment) {
    if (moment.CutShortBy(moment.tick)) return {};
    const PW::AttackPhase phase = PW::PhaseOf(kind, moment.act, moment.tick, moment.stepNanoseconds);
    if (phase != PW::AttackPhase::Windup && phase != PW::AttackPhase::Strike) return {};
    const sim::MeleeAttack& attack = kind.attacks[moment.act.attack];
    // (A windup is at least a step: sim::StepsOf.)
    const float share = static_cast<float>(moment.tick - moment.act.since) / static_cast<float>(sim::StepsOf(attack, moment.stepNanoseconds).strike);
    std::vector<GroundMark> marks;
    for (const Math::Vec3& landing : moment.act.Landings()) {
        if (const auto ground = sim::GroundCovered(attack, body.feet, landing)) marks.push_back({*ground, share});
    }
    return marks;
}

T::Transform MarkPose(const sim::CoveredGround& ground, const float share, const float liftMetres) {
    T::Transform pose;
    pose.translation = ground.from + Math::Vec3{0.0F, liftMetres, 0.0F};
    if (ground.radius > 0.0F) {
        pose.scale = Math::Vec3{ground.radius * share, 1.0F, ground.radius * share};
        return pose;
    }
    pose.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, sim::YawTo(Math::Vec3{}, ground.way).value_or(0.0F));
    pose.scale = Math::Vec3{ground.width, 1.0F, ground.length * share};
    return pose;
}

namespace {

// A flat mesh facing up: a fan of the corners round the first.
std::shared_ptr<const Model::ModelData> FlatModel(const std::span<const Math::Vec3> corners, const char* name) {
    auto model = std::make_shared<Model::ModelData>();
    model->nodes.push_back(Model::Node{.name = name});
    Model::Mesh mesh;
    mesh.name = name;
    mesh.node = 0;
    for (const Math::Vec3& corner : corners) {
        mesh.positions.push_back(corner);
        mesh.normals.push_back(Math::Vec3{0.0F, 1.0F, 0.0F});
        mesh.uvs.push_back(Math::Vec2{});
    }
    for (std::uint32_t i = 2; i < corners.size(); ++i) {
        for (const std::uint32_t corner : {0U, i - 1, i}) mesh.indices.push_back(corner);
    }
    model->meshes.push_back(std::move(mesh));
    return model;
}
std::shared_ptr<const Model::ModelData> DiscModel() {
    // Its sides are less than 1 cm inside a circle of 8 m.
    constexpr std::size_t kSides = 64;
    std::vector<Math::Vec3> corners;
    for (std::size_t i = 0; i < kSides; ++i) {
        const float turn = 2.0F * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(kSides);
        corners.push_back(Math::Vec3{std::sin(turn), 0.0F, std::cos(turn)});
    }
    return FlatModel(corners, "disc");
}
std::shared_ptr<const Model::ModelData> RectangleModel() {
    const std::array<Math::Vec3, 4> corners{{{-0.5F, 0.0F, 0.0F}, {-0.5F, 0.0F, 1.0F}, {0.5F, 0.0F, 1.0F}, {0.5F, 0.0F, 0.0F}}};
    return FlatModel(corners, "rectangle");
}

// One mesh of a mark: of which monster's which landing, the whole or what fills it.
struct MarkPiece final {
    static constexpr bool kInSummary = false;
    K::EntityId of = 0;
    std::uint32_t landing = 0;
    bool filling = false;
};
struct MarkModels final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const Model::ModelData> disc, rectangle;
};

R::Color8 ColorOf(const present::BlockBodySettings::Marks::Paint& paint) {
    const auto byte = [](const float value) { return static_cast<std::uint8_t>(std::lround(value * 255.0F)); };
    return {byte(paint.color.x), byte(paint.color.y), byte(paint.color.z), byte(paint.opacity)};
}

// Frame World, Main/Update: every mark of every monster, as of the own player's step (MomentNow).
K::SystemResult MarkGround(K::Res<ClientScreen> screen, K::Res<PW::GameRules> rules, K::Res<RemoteView> remote, K::Res<ClientView> sim, K::Res<MarkModels> models,
                           K::Query<K::Read<PW::CharacterKindId>, K::Read<PW::MonsterBody>> monsters,
                           K::Query<K::Read<MarkPiece>, K::Write<T::Transform>, K::Write<R::Mesh3d>> pieces,
                           K::Spawn<K::Bundle<R::Mesh3d, T::Transform, T::GlobalTransform, MarkPiece>> spawn, K::Despawn despawn) {
    // None: not marked, which the start says (present::LeftOut).
    const std::optional<present::BlockBodySettings::Marks>& settings = screen->presentation->blockBodies.marks;
    if (!settings) return {};
    struct Shown final {
        T::Transform at;
        std::shared_ptr<const Model::ModelData> model;
        R::Color8 color;
    };
    std::map<std::tuple<K::EntityId, std::uint32_t, bool>, Shown> shown;
    monsters.ForEach([&](const K::EntityId id, const PW::CharacterKindId& kind, const PW::MonsterBody& body) {
        const std::vector<GroundMark> marks = GroundMarksOf(PW::KindOf(*rules, kind), BodyNow(*remote, id, body), MomentNow(*remote, *sim, id));
        for (std::uint32_t landing = 0; landing < marks.size(); ++landing) {
            const sim::CoveredGround& ground = marks[landing].ground;
            const auto& model = ground.radius > 0.0F ? models->disc : models->rectangle;
            shown[{id, landing, false}] = Shown{MarkPose(ground, 1.0F, settings->liftMetres), model, ColorOf(settings->whole)};
            // Half as high again, so that it is drawn over the whole.
            if (const float share = marks[landing].share; share > 0.0F) {
                shown[{id, landing, true}] = Shown{MarkPose(ground, share, 1.5F * settings->liftMetres), model, ColorOf(settings->filling)};
            }
        }
    });
    pieces.ForEach([&](const K::EntityId piece, const MarkPiece& which, K::Mut<T::Transform> transform, K::Mut<R::Mesh3d> mesh) {
        const auto found = shown.find({which.of, which.landing, which.filling});
        // (One attack may follow another of the other shape in one frame.)
        const auto* model = std::get_if<std::shared_ptr<const Model::ModelData>>(&mesh.Read().model);
        if (found == shown.end() || model == nullptr || *model != found->second.model) {
            despawn.Entity(piece);
            return;
        }
        if (!(transform.Read() == found->second.at)) transform.Get() = found->second.at;
        shown.erase(found);
    });
    for (const auto& [which, one] : shown) {
        R::Mesh3d mesh;
        mesh.model = one.model;
        mesh.color = one.color;
        mesh.blend = R::BlendMode::Alpha;
        auto made = spawn.New(mesh, one.at, T::GlobalTransform{T::ToMatrix(one.at)}, MarkPiece{std::get<0>(which), std::get<1>(which), std::get<2>(which)});
        if (!made) return Base::Err(std::move(made).error());
    }
    return {};
}

} // namespace

void RegisterMonsterMarkTypes(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Component<MarkPiece>({.name = "object_fps_pvp.MarkPiece"});
    r.Resource<MarkModels>({.name = "object_fps_pvp.MarkModels"});
}

void BuildMonsterMarks(O::WorldSetup& setup) {
    setup.Registrar().AddSystem<&MarkGround>(InUpdate("object_fps_pvp.MarkGround"));
    setup.Prepare([](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(MarkModels{DiscModel(), RectangleModel()});
        return {};
    });
}

} // namespace object_fps_pvp::client
