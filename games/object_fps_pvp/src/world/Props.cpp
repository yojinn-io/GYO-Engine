#include "object_fps_pvp/world/Props.hpp"

#include "object_fps_pvp/character/BodyModel.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "character/ModelFiles.hpp"
#include "world/AssetKinds.hpp"
#include "world/Placeables.hpp"
#include "world/SceneFields.hpp"

#include "engine/base/Assert.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/MeshBoxes.hpp"

#include <algorithm>
#include <any>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <numbers>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;
namespace P = GYO::Engine::Physics3d;
namespace T = GYO::Engine::Transform;

namespace {

// Where the editor starts to number them: past every other kind's, for there may be thousands.
constexpr std::uint32_t kFirstProp = 2001;
// Two angles this close, in radians, are one: a quarter turn is not a whole number, and a file has seven digits of it.
constexpr double kSameTurn = 1.0e-4;
// Two faces this close, in metres, are one: a turned floor's positions are written rounded, and each piece's rounds its own
// way.
constexpr double kSameFace = 1.0e-3;

// ---- One object

struct PropName final {
    std::string id;
    std::shared_ptr<const PropModel> model;
};
struct Prop final {
    PropName model;
    Math::Vec3 at{};
    float yaw = 0.0F;
};

const FieldTable<Prop>& PropTable() {
    static const FieldTable<Prop> table =
        FieldTable<Prop>()
            .Reference("model", &Prop::model, {"モデル", "Model"}, PropModelList(),
                       [](std::string id, const std::string& at, const SceneTables& tables) {
                           if (!tables.propModel) throw std::runtime_error("there are no prop models here");
                           auto model = tables.propModel(id, at);
                           return PropName{std::move(id), std::move(model)};
                       })
            .Position("at", &Prop::at, {"位置", "Position"})
            .Angle("yaw", &Prop::yaw, {"向き", "Direction"}, {.initial = 0.0, .step = kYawStep});
    return table;
}

// What a World gets of one no link has put into its group: nothing it could stand on.
void PutUnlinked(K::World&, K::EntityId) { GYO_ASSERT(false && "a scene is put after LinkScene"); }

SceneData PropObject(const Prop& prop) {
    K::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.prop/1"));
    HashValue(h, prop.model.id);
    for (const float value : {prop.at.x, prop.at.y, prop.at.z, prop.yaw}) HashValue(h, value);
    // The model's own boxes, for two ends may have different files of one name. Not the group's: a turn's sine is not the
    // same to the last bit on every platform, and that must keep nobody from joining.
    HashValue(h, static_cast<std::uint64_t>(prop.model.model->boxes.size()));
    for (const Math::Aabb& box : prop.model.model->boxes) {
        for (const Math::Vec3& corner : {box.minimum, box.maximum}) {
            for (const float value : {corner.x, corner.y, corner.z}) HashValue(h, value);
        }
    }
    return SceneData{.digest = Digest64(h), .put = &PutUnlinked, .read = prop};
}

std::optional<SceneData> ReadProp(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(PropTable(), data, tables, "a prop", problem, &PropObject);
}

// ---- The whole file

// A yaw as quarter turns, which take a box to a box exactly, and what is left: from 0 to a quarter turn.
struct Turn final {
    int quarters = 0;
    double rest = 0.0;
    // The same of every rest that is one.
    std::int64_t group = 0;
};
Turn TurnOf(const float yaw) {
    constexpr double kQuarter = 0.5 * std::numbers::pi;
    const double turn = std::fmod(static_cast<double>(yaw), 4.0 * kQuarter);
    const double quarters = std::floor((turn + kSameTurn) / kQuarter);
    const double rest = turn - quarters * kQuarter;
    Turn read{.quarters = (static_cast<int>(quarters) + 4) % 4};
    if (rest >= kSameTurn) {
        read.rest = rest;
        read.group = std::llround(rest / kSameTurn);
    }
    return read;
}

using Point = std::array<double, 3>;
// About +Y, as Math::MakeQuaternionFromAxisAngle turns.
Point Turned(const Point& p, const double cosine, const double sine) {
    return {p[0] * cosine + p[2] * sine, p[1], p[2] * cosine - p[0] * sine};
}
Point Widened(const Math::Vec3& v) { return {v.x, v.y, v.z}; }
Math::Vec3 Narrowed(const Point& p) { return {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])}; }

struct WideBox final {
    Point minimum{};
    Point maximum{};
};

// Of boxes that meet, the faces that are one go to their middle, along each axis. A row of them, each close to the next, is
// one: a split anywhere in it would part two that meet. Boxes that do not meet have nothing to do with one another, however
// close their faces are along one axis.
void JoinFaces(std::vector<WideBox>& boxes) {
    // By where they begin along x: those a box may meet are the next ones, up to where it ends.
    std::vector<std::size_t> order(boxes.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::sort(order, {}, [&](const std::size_t box) { return boxes[box].minimum[0]; });
    std::vector<std::array<std::size_t, 2>> meeting;
    for (std::size_t i = 0; i < order.size(); ++i) {
        const WideBox& box = boxes[order[i]];
        for (std::size_t j = i + 1; j < order.size() && boxes[order[j]].minimum[0] - box.maximum[0] <= kSameFace; ++j) {
            const WideBox& other = boxes[order[j]];
            const auto apart = [&](const std::size_t axis) {
                return other.minimum[axis] - box.maximum[axis] > kSameFace || box.minimum[axis] - other.maximum[axis] > kSameFace;
            };
            if (!apart(1) && !apart(2)) meeting.push_back({order[i], order[j]});
        }
    }

    const std::vector<WideBox> own = boxes;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        // Two faces of each box, and of each the one it is joined to, itself if it is the first of its row.
        const auto at = [&](const std::size_t face) { return face % 2 == 0 ? own[face / 2].minimum[axis] : own[face / 2].maximum[axis]; };
        std::vector<std::size_t> joined(2 * boxes.size());
        std::iota(joined.begin(), joined.end(), std::size_t{0});
        const auto firstOf = [&](std::size_t face) {
            while (joined[face] != face) face = joined[face] = joined[joined[face]];
            return face;
        };
        for (const auto& [box, other] : meeting) {
            for (const std::size_t face : {2 * box, 2 * box + 1}) {
                for (const std::size_t next : {2 * other, 2 * other + 1}) {
                    if (std::abs(at(face) - at(next)) <= kSameFace) joined[firstOf(next)] = firstOf(face);
                }
            }
        }
        std::vector<std::array<double, 2>> ends(joined.size());
        for (std::size_t face = 0; face < joined.size(); ++face) ends[face] = {at(face), at(face)};
        for (std::size_t face = 0; face < joined.size(); ++face) {
            auto& [low, high] = ends[firstOf(face)];
            low = std::min(low, at(face));
            high = std::max(high, at(face));
        }
        const auto middle = [&](const std::size_t face) {
            const auto [low, high] = ends[firstOf(face)];
            return 0.5 * (low + high);
        };
        for (std::size_t box = 0; box < boxes.size(); ++box) {
            const double minimum = middle(2 * box), maximum = middle(2 * box + 1);
            // One so thin that both its faces are in a row would be left without a thickness.
            if (minimum >= maximum) continue;
            boxes[box].minimum[axis] = minimum;
            boxes[box].maximum[axis] = maximum;
        }
    }
}

struct Member final {
    std::size_t object = 0;
    const Prop* prop = nullptr;
    Turn turn;
};

// Props that stand square to one another, in the axes and from the place of the first.
GYO::Engine::Base::Result<PropGroup, P::Physics3dError> GroupOf(const std::vector<Member>& members) {
    const Member& first = members.front();
    const Point origin = Widened(first.prop->at);
    const double cosine = std::cos(first.turn.rest), sine = std::sin(first.turn.rest);
    std::vector<WideBox> wide;
    for (const Member& member : members) {
        const Point at = Widened(member.prop->at);
        const Point from = Turned({at[0] - origin[0], at[1] - origin[1], at[2] - origin[2]}, cosine, -sine);
        constexpr std::array<std::array<double, 2>, 4> kQuarters{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};
        const auto [quarterCosine, quarterSine] = kQuarters[static_cast<std::size_t>(member.turn.quarters)];
        for (const Math::Aabb& box : member.prop->model.model->boxes) {
            const Point a = Turned(Widened(box.minimum), quarterCosine, quarterSine), b = Turned(Widened(box.maximum), quarterCosine, quarterSine);
            WideBox& placed = wide.emplace_back();
            for (std::size_t axis = 0; axis < 3; ++axis) {
                placed.minimum[axis] = from[axis] + std::min(a[axis], b[axis]);
                placed.maximum[axis] = from[axis] + std::max(a[axis], b[axis]);
            }
        }
    }
    JoinFaces(wide);
    std::vector<Math::Aabb> boxes;
    for (const WideBox& box : wide) boxes.push_back({Narrowed(box.minimum), Narrowed(box.maximum)});
    auto set = P::BoxSet::Build(boxes);
    if (!set) return GYO::Engine::Base::Err(std::move(set).error());
    const auto rest = static_cast<float>(first.turn.rest);
    return PropGroup{std::move(set).value(), {first.prop->at, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, rest)}};
}

std::optional<SceneFault> LinkProps(SceneContent& scene, const SceneSite&) {
    std::vector<Member> props;
    for (std::size_t i = 0; i < scene.objects.size(); ++i) {
        if (const auto* prop = std::any_cast<Prop>(&scene.objects[i].data.read)) props.push_back({i, prop, TurnOf(prop->yaw)});
    }
    // By id: of two boxes equally near the first is met, and the file's order is not the scene's content.
    std::ranges::sort(props, {}, [&](const Member& member) { return scene.objects[member.object].id; });
    std::map<std::int64_t, std::vector<Member>> groups;
    for (const Member& member : props) groups[member.turn.group].push_back(member);
    scene.propGroups.clear();
    for (const auto& [turn, members] : groups) {
        auto group = GroupOf(members);
        if (!group) return SceneFault{members.front().object, "its boxes: " + group.error().message};
        for (const Member& member : members) scene.objects[member.object].data.put = [](K::World&, K::EntityId) {};
        scene.objects[members.front().object].data.put = [group = *group](K::World& world, const K::EntityId entity) {
            world.Insert(entity, P::Collider{P::Shape{group.boxes}});
            world.Insert(entity, T::Transform{group.pose.translation, group.pose.rotation});
        };
        scene.propGroups.push_back(std::move(group).value());
    }
    return std::nullopt;
}

} // namespace

PropModel PropModelOf(const GYO::Engine::Model::ModelData& model) {
    std::vector<Math::Vec3> vertices;
    std::vector<std::uint32_t> triangles;
    const auto meshes = character::RestPositions(model);
    for (std::size_t mesh = 0; mesh < meshes.size(); ++mesh) {
        const auto first = static_cast<std::uint32_t>(vertices.size());
        vertices.insert(vertices.end(), meshes[mesh].begin(), meshes[mesh].end());
        for (const std::uint32_t index : model.meshes[mesh].indices) triangles.push_back(first + index);
    }
    auto boxes = P::BoxesOfMesh(vertices, triangles);
    if (!boxes) throw std::runtime_error(boxes.error().message);
    if (boxes->empty()) throw std::runtime_error("it has no surface");
    return {std::move(boxes).value()};
}

PropModels PropModelsUnder(std::string root, data::GivenFiles* const given) {
    // model: nullptr with why it is none. Of one that does not read many props may be.
    struct Read final {
        std::shared_ptr<const PropModel> model;
        std::string why;
    };
    struct Known final {
        std::optional<character::ModelFiles> catalog;
        std::map<std::string, Read> models;
    };
    return [root = std::move(root), given, known = std::make_shared<Known>()](const std::string& id, const std::string& at) {
        if (!known->catalog) known->catalog.emplace(root, given);
        const std::string* const path = known->catalog->FindPath(id);
        if (path == nullptr || !IsOfKind(kPropModel, id, *path)) {
            throw data::FieldRefused(at, "'" + id + "' is no prop model of the catalog",
                                     Words{"小道具のモデルの一覧にありません", "Not in the list of prop models"});
        }
        const auto [entry, isNew] = known->models.try_emplace(id);
        Read& read = entry->second;
        if (isNew) {
            try {
                read.model = std::make_shared<const PropModel>(PropModelOf(known->catalog->Fbx(id)));
            } catch (const std::exception& failure) {
                read.why = failure.what();
                if (given != nullptr) given->Refuse(*path);
            }
        }
        if (!read.model) {
            throw data::FieldRefused(at, "the prop model '" + id + "': " + read.why,
                                     Words{"このモデルはゲームで使えません", "The game cannot use this model"});
        }
        return read.model;
    };
}

std::vector<PlacedProp> PropsOf(const SceneContent& scene) {
    std::vector<PlacedProp> props;
    for (const SceneObject& object : scene.objects) {
        const auto* prop = std::any_cast<Prop>(&object.data.read);
        if (prop == nullptr) continue;
        props.push_back({SceneEntity(object.id), prop->model.id, T::Transform{prop->at, Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, prop->yaw)}});
    }
    return props;
}

Placeable PlaceableProp() {
    return {.label = {"小道具", "Prop"},
            .icon = "prop",
            .firstId = kFirstProp,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = std::array<double, 3>{1.0, 1.0, 1.0}, .pivot = {0.5, 0.0, 0.5}, .color = std::array<double, 3>{0.6, 0.6, 0.6}},
            .fields = PropTable().Notes()};
}

SceneKind PropsKind() {
    SceneKind kind;
    kind.name = kPropsKind;
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadProp;
    kind.link = &LinkProps;
    return kind;
}

} // namespace object_fps_pvp::world
