#pragma once

// The look trial of a round hall of stacked monitors with the doll in the middle (v8-product-pvp-boss-hall-trial): its
// picture put into a Frame World whose map is the trial's, and what happens in it. Only a picture: no health, no attack, no
// other player's sight of it; each Client would play its own.

#include "heap.hpp"
#include "object_fps_pvp/world/ArenaLoad.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "client/FrameEntities.hpp"

#include "engine/base/Log.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/input/Input.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace BossHall {

namespace A = GYO::Engine::Asset;
namespace IM = GYO::Engine::Image;
namespace K = GYO::Kernel;
namespace M = GYO::Engine::Math;
namespace MD = GYO::Engine::Model;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace WA = GYO::Engine::WorldAsset;
namespace P = GYO::Engine::Physics3d;
namespace PC = object_fps_pvp::client;
namespace PW = object_fps_pvp::world;

// Where the hall's middle is in the trial's map.
inline constexpr M::Vec3 kMiddle{kMiddleInMap[0], kMiddleInMap[1], kMiddleInMap[2]};

// The hall a World plays in, or none.
inline const Size* SizeOf(const K::World& w) {
    const auto* rules = w.Resource<PW::GameRules>();
    const auto size = rules == nullptr ? std::end(kSizes) : std::ranges::find(kSizes, rules->arena.id, &Size::arena);
    return size == std::end(kSizes) ? nullptr : size;
}

// The World a player walks in: the way in is shut, or not. Once a step, between its rounds.
inline void HoldShut(K::World& w, const bool shut) {
    constexpr K::EntityId kGate = 3'900'001;
    const Size* size = SizeOf(w);
    if (size == nullptr || shut == (w.Get<P::Collider>(kGate) != nullptr)) return;
    if (!shut) {
        w.Despawn(kGate);
        return;
    }
    T::Transform at;
    at.translation = kMiddle + M::Vec3{0.0F, 2.0F, 0.1F - size->radius};
    w.Insert(kGate, at);
    w.Insert(kGate, P::Collider{P::Shape{P::Cuboid{{2.1F, 2.0F, 0.6F}}}});
}

// ... and its player is back where they began.
inline void SendBack(K::World& w, const K::EntityId player) {
    const Size* size = SizeOf(w);
    auto* body = size == nullptr ? nullptr : w.GetMut<PW::PlayerBody>(player);
    if (body != nullptr) body->feet = kMiddle + M::Vec3{kStartX, 0.0F, -size->radius - kStartZ};
}

enum class Part : int { Screen = 0, Front = 1, Case = 2, Floor = 3, Dark = 4 };

class MeshOfHall final {
public:
    // Four corners in the order of their uvs (-1,-1), (1,-1), (1,1), (-1,1); seen from the side normal points to.
    void Quad(const std::array<V3, 4>& corners, const std::array<std::array<float, 2>, 4>& uvs, const V3& normal, const std::array<float, 4>& own) {
        const auto first = static_cast<std::uint32_t>(mesh_.positions.size());
        for (std::size_t i = 0; i < 4; ++i) {
            mesh_.positions.push_back(M::Vec3{corners[i][0], corners[i][1], corners[i][2]} + kMiddle);
            mesh_.normals.push_back({normal[0], normal[1], normal[2]});
            mesh_.uvs.push_back({uvs[i][0], uvs[i][1]});
            mesh_.tangents.push_back(own);
        }
        // Model space's front face: (b - a) x (c - a) against the normal.
        const V3 turned = Cross(Along(corners[1], corners[0], -1), Along(corners[2], corners[0], -1));
        const bool against = turned[0] * normal[0] + turned[1] * normal[1] + turned[2] * normal[2] < 0;
        for (const std::uint32_t i : against ? std::array<std::uint32_t, 6>{0, 1, 2, 0, 2, 3} : std::array<std::uint32_t, 6>{0, 2, 1, 0, 3, 2}) mesh_.indices.push_back(first + i);
    }
    void Add(const Monitor& m) {
        const float w = m.width / 2, h = m.height / 2;
        const auto at = [&](const float x, const float y, const float z) { return Along(Along(Along(m.at, m.right, x * w), m.up, y * h), m.normal, z); };
        const float place = m.place != 0.0F ? m.place : OnTheBar(m.at);
        const auto own = [&](const Part part) {
            return std::array<float, 4>{static_cast<float>(m.seed), place, static_cast<float>(static_cast<int>(part) + 8 * m.dead), m.height / m.width};
        };
        constexpr std::array<std::array<float, 2>, 4> kWhole{{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}};
        // The glass, a little behind its frame, and lower than the middle of it is above.
        constexpr float kX = 0.80F, kY = 0.76F, kUp = 0.08F;
        const float in = -0.045F * m.width;
        Quad({at(-kX, -kY + kUp, in), at(kX, -kY + kUp, in), at(kX, kY + kUp, in), at(-kX, kY + kUp, in)}, kWhole, m.normal, own(Part::Screen));
        // The frame: four boards round the opening, and the four sides of the opening.
        const std::array<std::array<float, 2>, 4> outer{{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}};
        const std::array<std::array<float, 2>, 4> inner{{{-kX, -kY + kUp}, {kX, -kY + kUp}, {kX, kY + kUp}, {-kX, kY + kUp}}};
        const float deep = -m.depth;
        constexpr float kTaper = 0.72F;
        for (std::size_t i = 0; i < 4; ++i) {
            const auto& o1 = outer[i];
            const auto& o2 = outer[(i + 1) % 4];
            const auto& i1 = inner[i];
            const auto& i2 = inner[(i + 1) % 4];
            Quad({at(o1[0], o1[1], 0), at(o2[0], o2[1], 0), at(i2[0], i2[1], 0), at(i1[0], i1[1], 0)}, {o1, o2, i2, i1}, m.normal, own(Part::Front));
            // i: the bottom, the right, the top, the left.
            const V3 out = i == 0 ? Along({0, 0, 0}, m.up, -1) : i == 1 ? m.right : i == 2 ? m.up : Along({0, 0, 0}, m.right, -1);
            const V3 lip = Unit(Along(Along({0, 0, 0}, out, -1), m.normal, 0.5F));
            Quad({at(i1[0], i1[1], 0), at(i2[0], i2[1], 0), at(i2[0], i2[1], in), at(i1[0], i1[1], in)}, {i1, i2, i2, i1}, lip, own(Part::Front));
            if (m.dead == 2) continue;
            Quad({at(o1[0], o1[1], 0), at(o2[0], o2[1], 0), at(o2[0] * kTaper, o2[1] * kTaper, deep), at(o1[0] * kTaper, o1[1] * kTaper, deep)}, {o1, o2, o2, o1}, out, own(Part::Case));
        }
        if (m.dead != 2 && m.loose) {
            Quad({at(-kTaper, -kTaper, deep), at(kTaper, -kTaper, deep), at(kTaper, kTaper, deep), at(-kTaper, kTaper, deep)}, kWhole, Along({0, 0, 0}, m.normal, -1), own(Part::Case));
        }
    }
    // A rectangle of the building itself, cut so that no piece is large (its light is worked out per pixel, its box is culled whole).
    void Board(const V3& corner, const V3& along, const V3& up, const V3& normal, const Part part) {
        const V3 b = Along(corner, along, 1), c = Along(b, up, 1), d = Along(corner, up, 1);
        Quad({corner, b, c, d}, {{{corner[0], corner[2]}, {b[0], b[2]}, {c[0], c[2]}, {d[0], d[2]}}}, normal, {0, 0, static_cast<float>(static_cast<int>(part)), 1});
    }
    [[nodiscard]] bool Empty() const { return mesh_.positions.empty(); }
    [[nodiscard]] std::size_t Triangles() const { return mesh_.indices.size() / 3; }
    [[nodiscard]] M::Aabb Box() const {
        M::Aabb box{mesh_.positions.front(), mesh_.positions.front()};
        for (const M::Vec3& p : mesh_.positions) {
            box.minimum = {std::min(box.minimum.x, p.x), std::min(box.minimum.y, p.y), std::min(box.minimum.z, p.z)};
            box.maximum = {std::max(box.maximum.x, p.x), std::max(box.maximum.y, p.y), std::max(box.maximum.z, p.z)};
        }
        return box;
    }
    [[nodiscard]] std::shared_ptr<R::HandedModel> Take() {
        MD::ModelData model;
        model.nodes.push_back(MD::Node{});
        model.meshes.push_back(std::move(mesh_));
        return std::make_shared<R::HandedModel>(std::make_shared<const MD::ModelData>(std::move(model)));
    }

private:
    MD::Mesh mesh_;
};

enum class State { Asleep, Round, Held, Waking, Awake };

// One Frame World's: Host only, between its rounds.
class Hall final {
public:
    // Once a frame: seconds, since the last one; again: starts it over (TakeBack, for the player). collapses: which of the
    // two plays it is, the way in coming down behind the player, or shut after the red eyes; another than before starts over.
    void Frame(K::World& w, const float seconds, const bool again, const bool collapses = true) {
        const Size* size = SizeOf(w);
        if (size == nullptr) return;
        size_ = *size;
        const auto* requests = w.Resource<WA::AssetRequests>();
        const auto* view = w.Resource<WA::AssetView>();
        const auto* load = w.Resource<PW::MapLoad>();
        if (requests == nullptr || view == nullptr || load == nullptr) return;
        if (shader_.Id().Empty()) {
            shader_ = requests->Load<R::ShaderData>(A::AssetId("object_fps_pvp.trial.boss_hall.shader"));
            eyes_ = requests->Load<IM::ImageData>(A::AssetId("object_fps_pvp.sky.kiriyu_black_hole.eyes"));
            skin_ = requests->Load<IM::ImageData>(A::AssetId("object_fps_pvp.trial.boss_hall.skin"));
            death_ = requests->Load<MD::ModelData>(A::AssetId("object_fps_pvp.trial.boss_hall.death"));
            idle_ = requests->Load<MD::ModelData>(A::AssetId("object_fps_pvp.trial.boss_hall.idle"));
        }
        if (load->stage != PW::MapStage::Done) return;
        if (hall_.empty()) Build(w);
        const MD::ModelData* death = view->Get(death_);
        const MD::ModelData* idle = view->Get(idle_);
        if (doll_.empty() && death != nullptr && idle != nullptr && view->Get(skin_) != nullptr) BuildDoll(w, *death, *idle);
        // A thing that did not load would only not be there.
        const auto told = [&](const auto& handle) {
            const A::AssetLoadFailure* failure = view->Failure(handle);
            if (failure != nullptr && told_.insert(std::string(handle.Id().Text())).second) GYO::Engine::Base::Log(GYO::Engine::Base::LogLevel::Error, "boss_hall", GYO::Engine::Base::Describe(*failure));
        };
        told(shader_), told(eyes_), told(skin_), told(death_), told(idle_);
        const float step = std::min(seconds, 0.1F);
        seconds_ += step;
        if (again || collapses != collapses_) {
            collapses_ = collapses;
            Again(kNumbers.back);
        }
        Go(w, step);
        Draw(w);
        if (!doll_.empty() && death != nullptr && idle != nullptr) Pose(w, *death, *idle);
    }

    [[nodiscard]] bool Ready() const { return !doll_.empty(); }
    [[nodiscard]] bool Shut() const { return shut_; }
    // The player is to be put back where they began: told once.
    [[nodiscard]] bool TakeBack() { return std::exchange(sendBack_, false); }
    [[nodiscard]] int Hits() const { return hits_; }
    [[nodiscard]] float Alarm() const { return alarm_; }
    // How far along the way in all has come down.
    [[nodiscard]] float Front() const { return alarm_ > kNumbers.warns ? kNumbers.trigger - kNumbers.behind + (alarm_ - kNumbers.warns) * kNumbers.speed : -100.0F; }
    [[nodiscard]] State Now() const { return state_; }
    [[nodiscard]] std::size_t Monitors() const { return monitors_; }
    [[nodiscard]] std::size_t Triangles() const { return triangles_; }
    [[nodiscard]] std::size_t Meshes() const { return hall_.size(); }
    [[nodiscard]] std::string Name() const { return std::to_string(static_cast<int>(size_.radius * 2)) + " m " + (collapses_ ? "COLLAPSE " : "RED EYES FIRST ") + (shut_ ? "SHUT " : "OPEN ") + Doing(); }
    [[nodiscard]] std::string Doing() const {
        switch (state_) {
        case State::Asleep: return Scan() > 0.0F ? "0 SCAN" : alarm_ > 0.0F && !shut_ ? "0 RUN" : "0 ASLEEP";
        case State::Round: return "1 ROUND " + std::to_string(static_cast<int>(since_ / kNumbers.round * 100.0F)) + "%";
        case State::Held: return "2 ALL EYES";
        case State::Waking: return "3 WAKING";
        case State::Awake: return "4 AWAKE";
        }
        return "-";
    }

private:
    static constexpr int kSectors = 16;
    static constexpr K::EntityId kFirst = 3'910'001;

    void Spawn(K::World& w, const K::EntityId id, R::Mesh3d mesh, const M::Aabb& box) {
        w.Insert(id, T::Transform{});
        w.Insert(id, T::GlobalTransform{T::ToMatrix(T::Transform{})});
        w.Insert(id, R::Aabb{box});
        w.Insert(id, R::MeshMaterial3d{});
        w.Insert(id, R::NotShadowCaster{});
        w.Insert(id, std::move(mesh));
    }

    void Build(K::World& w) {
        // A monitor with the others of its part of the ring, so that what is behind the viewer is left out whole.
        constexpr int kWayParts = 4;  // along the way in
        std::array<MeshOfHall, kSectors + 1 + kWayParts> parts;
        const std::vector<Monitor> all = AllMonitors(size_.radius);
        monitors_ = all.size();
        for (const Monitor& m : all) {
            if (m.place < kGuide) {
                const int part = std::clamp(static_cast<int>((OfTheWay(0.0F) - m.place) / kWay * kWayParts), 0, kWayParts - 1);
                parts[static_cast<std::size_t>(kSectors + 1 + part)].Add(m);
                continue;
            }
            const float turn = std::atan2(m.at[2], m.at[0]) / (2 * kPi) + 1.0F;
            parts[static_cast<std::size_t>(turn * kSectors) % kSectors].Add(m);
        }
        MeshOfHall& house = parts[kSectors];
        const float kShell = size_.radius + 2.2F;
        constexpr float kTop = kNumbers.roof, kDoor = kHalfWide, kLintel = 3.4F;
        house.Board({-kShell, 0.01F, -kShell}, {2 * kShell, 0, 0}, {0, 0, 2 * kShell}, {0, 1, 0}, Part::Floor);
        house.Board({-kShell, kTop, -kShell}, {2 * kShell, 0, 0}, {0, 0, 2 * kShell}, {0, -1, 0}, Part::Dark);
        constexpr int kSides = 72;
        for (int i = 0; i < kSides; ++i) {
            const auto on = [kShell](const int k) {
                const float t = (static_cast<float>(k) - 0.5F) / kSides * 2 * kPi - kPi / 2;
                return V3{std::cos(t) * kShell, 0, std::sin(t) * kShell};
            };
            V3 from = on(i);
            const V3 along = Along(on(i + 1), from, -1), normal = Unit({-(from[0] + along[0] / 2), 0, -(from[2] + along[2] / 2)});
            if (i < 2 || i == kSides - 1) from[1] = kLintel;  // over the door
            house.Board(from, along, {0, kTop - from[1], 0}, normal, Part::Dark);
        }
        // The way in: behind the monitors along its walls, and up to where more of them hang. Its last metres are under the heap.
        constexpr float kOut = kHalfWide + kLining, kEnd = kFarEnd + kLining;
        const float far = -size_.radius - kOuter - kLining, corner = -size_.radius - kCorner + kLining, heap = -size_.radius - kWayEnds, inner = -size_.radius + 0.6F;
        const V3 up{0, kLintel, 0}, shaft{0, kShaft, 0};
        house.Board({-kOut, 0, far}, {0, 0, heap - far}, shaft, {1, 0, 0}, Part::Dark);
        house.Board({kOut, 0, corner}, {0, 0, heap - corner}, shaft, {-1, 0, 0}, Part::Dark);
        house.Board({-kOut, 0, far}, {kEnd + kOut, 0, 0}, shaft, {0, 0, 1}, Part::Dark);
        house.Board({kOut, 0, corner}, {kEnd - kOut, 0, 0}, shaft, {0, 0, -1}, Part::Dark);
        house.Board({kEnd, 0, far}, {0, 0, corner - far}, shaft, {-1, 0, 0}, Part::Dark);
        house.Board({-kOut, kShaft, far}, {kEnd + kOut, 0, 0}, {0, 0, corner - far}, {0, -1, 0}, Part::Dark);
        house.Board({-kOut, kShaft, corner}, {2 * kOut, 0, 0}, {0, 0, heap - corner}, {0, -1, 0}, Part::Dark);
        house.Board({-kOut, kLintel, heap}, {2 * kOut, 0, 0}, {0, kShaft - kLintel, 0}, {0, 0, -1}, Part::Dark);
        house.Board({-kOut, 0, heap}, {kOut - kDoor, 0, 0}, up, {0, 0, -1}, Part::Dark);
        house.Board({kDoor, 0, heap}, {kOut - kDoor, 0, 0}, up, {0, 0, -1}, Part::Dark);
        house.Board({-kDoor, 0, heap}, {0, 0, inner - heap}, up, {1, 0, 0}, Part::Dark);
        house.Board({kDoor, 0, heap}, {0, 0, inner - heap}, up, {-1, 0, 0}, Part::Dark);
        house.Board({-kDoor, kLintel, heap}, {2 * kDoor, 0, 0}, {0, 0, inner - heap}, {0, -1, 0}, Part::Dark);
        house.Board({-kOut, 0.01F, far}, {kEnd + kOut, 0, 0}, {0, 0, corner - far}, {0, 1, 0}, Part::Floor);
        house.Board({-kOut, 0.01F, corner}, {2 * kOut, 0, 0}, {0, 0, -kShell - corner}, {0, 1, 0}, Part::Floor);
        for (MeshOfHall& part : parts) {
            if (part.Empty()) continue;
            triangles_ += part.Triangles();
            const M::Aabb box = part.Box();
            R::Mesh3d mesh;
            mesh.model = part.Take();
            const K::EntityId id = kFirst + hall_.size();
            Spawn(w, id, std::move(mesh), box);
            hall_.push_back(id);
        }
        // Each by itself: they fall one after the other.
        const auto alone = [&](const std::vector<Monitor>& monitors, std::vector<K::EntityId>& into, const K::EntityId first) {
            MeshOfHall one;
            for (const Monitor& m : monitors) one.Add(m);
            const M::Aabb box = one.Box();
            R::Mesh3d mesh;
            mesh.model = one.Take();
            const K::EntityId id = first + into.size();
            Spawn(w, id, std::move(mesh), box);
            into.push_back(id);
        };
        for (const Monitor& m : GateMonitors(size_.radius)) alone({m}, gate_, kFirst + 50);
        for (const Pile& pile : Piles(size_.radius)) {
            alone(pile.monitors, piles_, kFirst + 1000);
            pileAt_.emplace_back(pile.along, pile.late);
        }
        GYO::Engine::Base::Log(GYO::Engine::Base::LogLevel::Info, "boss_hall", std::to_string(monitors_) + " monitors, " + std::to_string(triangles_) + " triangles in " + std::to_string(hall_.size()) + " meshes");
    }

    static const MD::AnimationClip& Longest(const MD::ModelData& model) {
        return *std::ranges::max_element(model.clips, {}, [](const MD::AnimationClip& c) { return c.duration; });
    }

    void BuildDoll(K::World& w, const MD::ModelData& death, const MD::ModelData& idle) {
        for (std::size_t i = 0; i < idle.nodes.size(); ++i) {
            for (std::size_t j = 0; j < death.nodes.size(); ++j) {
                if (death.nodes[j].name == idle.nodes[i].name) fromIdle_.emplace_back(i, j);
            }
        }
        // As tall as asked, by how it stands before it falls.
        std::vector<MD::LocalTransform> local(death.nodes.size());
        std::vector<M::Matrix4> nodes(death.nodes.size());
        MD::SampleClip(death.nodes, Longest(death), 0.0F, MD::Wrap::Clamp, local);
        MD::ComputeModelSpace(death.nodes, local, nodes);
        M::Vec3 low{1e9F, 1e9F, 1e9F}, high{-1e9F, -1e9F, -1e9F};
        for (const MD::Mesh& mesh : death.meshes) {
            for (const R::Vertex3D& v : mesh.skin != MD::kNoSkin ? R::SkinVertices(death, mesh, nodes) : std::vector<R::Vertex3D>{}) {
                low = {std::min(low.x, v.position.x), std::min(low.y, v.position.y), std::min(low.z, v.position.z)};
                high = {std::max(high.x, v.position.x), std::max(high.y, v.position.y), std::max(high.z, v.position.z)};
            }
        }
        const float scale = kNumbers.dollHeight / (high.y - low.y);
        T::Transform at;
        at.translation = kMiddle + M::Vec3{0.0F, -low.y * scale, 0.0F};
        at.rotation = M::MakeQuaternionFromAxisAngle({0, 1, 0}, kPi);  // to the door
        at.scale = {scale, scale, scale};
        for (std::uint32_t m = 0; m < death.meshes.size(); ++m) {
            R::Mesh3d mesh;
            mesh.model = death_;
            mesh.mesh = m;
            const K::EntityId id = kFirst + 100 + m;
            w.Insert(id, at);
            w.Insert(id, T::GlobalTransform{T::ToMatrix(at)});
            w.Insert(id, R::MeshMaterial3d{});
            w.Insert(id, R::NotShadowCaster{});
            w.Insert(id, R::NoFrustumCulling{});
            w.Insert(id, R::SkinPose{});
            w.Insert(id, std::move(mesh));
            doll_.push_back(id);
        }
        GYO::Engine::Base::Log(GYO::Engine::Base::LogLevel::Info, "boss_hall",
                               "the doll: " + std::to_string(death.meshes.size()) + " meshes, " + std::to_string(death.nodes.size()) + " nodes (" + std::to_string(fromIdle_.size()) + " of the idle's " +
                                   std::to_string(idle.nodes.size()) + "), " + std::to_string(Longest(death).duration) + " s, from " + std::to_string(high.y - low.y) + " to " + std::to_string(kNumbers.dollHeight) +
                                   " m tall, " + std::to_string((high.x - low.x) * scale) + " wide, " + std::to_string((high.z - low.z) * scale) + " deep");
    }

    [[nodiscard]] float Walls() const { return std::max(0.0F, 2.0F * lit_ - 1.0F); }
    // Where the front of the red eyes is, 0 to 100 and as much as they are wide; 0: there are none.
    [[nodiscard]] float Scan() const { return scan_ < kNumbers.scan ? scan_ / kNumbers.scan * (100.0F + kNumbers.scanWide) : 0.0F; }
    void To(const State state) {
        state_ = state;
        since_ = 0;
    }

    // All of it as it was; dark: how long nothing is seen and then comes back.
    void Again(const float dark) {
        shut_ = false;
        fallen_ = lit_ = scan_ = alarm_ = quiet_ = 0;
        blind_ = dark;
        // The player is not back before some frames later: until then where the eye is says nothing.
        wait_ = std::max(0.5F, dark - kNumbers.back);
        sendBack_ = true;
        To(State::Asleep);
    }

    void Go(K::World& w, const float step) {
        since_ += step;
        blind_ = std::max(0.0F, blind_ - step);
        wait_ = std::max(0.0F, wait_ - step);
        const auto* camera = w.Get<T::Transform>(PC::kCamera);
        const M::Vec3 eye = camera != nullptr ? camera->translation - kMiddle : M::Vec3{kStartX, 0.0F, -size_.radius - kStartZ};
        const float far = std::hypot(eye.x, eye.z), along = AlongTheWay(eye.x, eye.z, size_.radius);
        const bool in = far < size_.radius - kNumbers.inside;
        // In the first frames of a game the camera is not with the player yet, and can be anywhere.
        here_ = here_ || (std::abs(eye.x - kStartX) < 2.0F && std::abs(eye.z + size_.radius + kStartZ) < 2.0F);
        if (!here_ || wait_ > 0.0F) {
            // Nobody is there yet.
        } else if (collapses_) {
            if (alarm_ > 0.0F || along > kNumbers.trigger) alarm_ += step;
            constexpr float kPast = kWay + 1.2F;  // where the last of it lies
            if (!shut_ && along < std::min(Front(), kPast)) {
                ++hits_;
                Again(kNumbers.black + kNumbers.back);
            } else if (Front() > kPast) {
                shut_ = true;
            }
            if (shut_) quiet_ += step;
            if (quiet_ > kNumbers.hush) scan_ += step;
        } else {
            // Whoever came in is scanned, once; then the way in is shut behind them, when they are not in it.
            if (scan_ > 0.0F || in) scan_ += step;
            if (scan_ >= kNumbers.scan && in) shut_ = true;
        }
        // What shuts it is down when the rest of it has come to the hall.
        const bool falls = collapses_ ? Front() > kWay - 0.6F * kNumbers.speed : shut_;
        fallen_ = falls ? std::min(fallen_ + step, kNumbers.dark) : 0.0F;
        const bool light = shut_ && (collapses_ ? scan_ >= kNumbers.scan + kNumbers.pause : fallen_ >= kNumbers.dark);
        lit_ = light ? std::min(1.0F, lit_ + step / kNumbers.lights) : 0.0F;
        // How it shakes: a little while the screens warn, more the nearer it comes down.
        const float near = alarm_ <= 0.0F || wait_ > 0.0F ? 0.0F : alarm_ < kNumbers.warns ? 0.25F : std::clamp(1.1F - (along - std::min(Front(), kWay)) / 14.0F, 0.0F, 1.0F);
        const float still = shut_ ? std::max(0.0F, 1.0F - quiet_ / 0.6F) : 1.0F;
        const float size = kNumbers.quake * near * still;
        // Never down: the map has a floor of its own.
        const M::Vec3 quake{size * std::sin(seconds_ * 61.0F), size * std::abs(std::sin(seconds_ * 37.0F)), size * std::sin(seconds_ * 53.0F + 2.0F)};
        const auto put = [&w](const K::EntityId id, const T::Transform& at) {
            *w.GetMut<T::Transform>(id) = at;
            *w.GetMut<T::GlobalTransform>(id) = T::GlobalTransform{T::ToMatrix(at)};
        };
        T::Transform moved;
        moved.translation = quake;
        for (const K::EntityId id : hall_) put(id, moved);
        for (std::size_t i = 0; i < gate_.size(); ++i) {
            constexpr float kFrom = 4.2F;  // inside the heap, over the way in and beside it
            const float since = std::max(0.0F, fallen_ - static_cast<float>(i / 4) * 0.24F - static_cast<float>(i * 7 % 4) * 0.05F);
            const float off = std::max(0.0F, kFrom - 0.5F * kNumbers.falls * since * since);
            T::Transform at = moved;
            if (i % 4 == 0) at.translation.x -= off;
            else if (i % 4 == 3) at.translation.x += off;
            else at.translation.y += off;
            if (since <= 0.0F) at.scale = {0.001F, 0.001F, 0.001F};  // it is on, and the heap has gaps
            put(gate_[i], at);
        }
        for (std::size_t i = 0; i < piles_.size(); ++i) {
            const float drop = std::sqrt(2.0F * kUnderRoof / kNumbers.falls);
            const float lands = kNumbers.warns + std::max(0.0F, pileAt_[i].first - kNumbers.trigger + kNumbers.behind) / kNumbers.speed + pileAt_[i].second;
            const float since = std::max(0.0F, alarm_ - lands + drop);
            T::Transform at = moved;
            at.translation.y += std::max(0.0F, kUnderRoof - 0.5F * kNumbers.falls * since * since);
            put(piles_[i], at);
        }
        // Nothing of the weapon in the hand either.
        if (auto* hand = w.GetMut<GYO::Engine::Camera::Camera>(PC::kViewCamera); hand != nullptr && dark_ != (blind_ > kNumbers.back)) {
            dark_ = !dark_;
            hand->active = !dark_;
        }
        switch (state_) {
        case State::Asleep:
            if (Ready() && shut_ && lit_ >= 1.0F && far < size_.wakesAt) To(State::Round);
            break;
        case State::Round: if (since_ >= kNumbers.round) To(State::Held); break;
        case State::Held: if (since_ >= kNumbers.held) To(State::Waking); break;
        case State::Waking: if (since_ >= length_) To(State::Awake); break;
        case State::Awake: break;
        }
    }

    // How bright each eighth of the wall is, as boss_hall.hlsl's ShownBy has its screens on the whole.
    [[nodiscard]] std::array<double, 8> Glow() const {
        std::array<double, 8> glow{};
        if (Scan() > 0.0F) {
            for (std::size_t i = 0; i < 8; ++i) {
                const float turn = (static_cast<float>(i) + 0.5F) * kPi / 4;
                glow[i] = std::max(0.0F, 1.0F - std::abs(Scan() - kNumbers.scanWide / 2 - OnTheBar({std::cos(turn), 0, std::sin(turn)})) / 12.5F);
            }
            return glow;
        }
        for (std::size_t i = 0; i < 8; ++i) {
            const float turn = (static_cast<float>(i) + 0.5F) * kPi / 4;
            const float place = OnTheBar({std::cos(turn), 0, std::sin(turn)});
            const float flicker = 0.03F * std::sin(seconds_ * 7.0F + static_cast<float>(i) * 2.3F);
            switch (state_) {
            case State::Asleep:
            case State::Awake: glow[i] = 0.34F + flicker; break;
            case State::Round: glow[i] = std::clamp((since_ / kNumbers.round * 100.0F - place + 6.25F) / 12.5F, 0.0F, 1.0F); break;
            case State::Held: glow[i] = 1.0; break;
            case State::Waking: glow[i] = 1.0F + 2.0F * flicker; break;
            }
        }
        for (double& one : glow) one *= Walls();
        return glow;
    }

    void Draw(K::World& w) {
        const std::array<double, 8> g = Glow();
        const auto made = [&](const bool doll) {
            R::Material3d material;
            material.shader = shader_;
            const bool all = state_ == State::Held || state_ == State::Waking;
            material.parameters = std::vector<R::NamedParameter>{
                {"glow_a", {g[0], g[1], g[2], g[3]}},
                {"glow_b", {g[4], g[5], g[6], g[7]}},
                {"middle", {kMiddle.x, kMiddle.y, kMiddle.z}},
                {"seconds", {seconds_}},
                {"bar", {state_ == State::Round ? since_ / kNumbers.round * 102.0F : 0.0F}},
                {"phase", {all ? 2.0 : state_ == State::Round ? 1.0 : 0.0}},
                {"stare", {state_ == State::Asleep && Scan() <= 0.0F ? 0.0 : 1.0}},
                {"shake", {state_ == State::Waking ? kNumbers.shake : 0.0F}},
                {"lamp", {kNumbers.lamp * std::min(1.0F, 2.0F * lit_)}},
                {"scan", {Scan()}},
                {"scan_wide", {kNumbers.scanWide}},
                {"tint", Scan() > 0.0F ? std::vector<double>{1.0, 0.05, 0.03} : std::vector<double>{0.86, 0.90, 1.0}},
                {"lit", {Walls()}},
                {"shut", {collapses_ ? 0.0F : fallen_ / kNumbers.dark}},
                {"way", {kHalfWide, kCorner, kStartX, kWay}},
                {"alarm", {alarm_ > 0.0F ? 1.0 : 0.0}},
                {"front", {Front()}},
                {"reach", {std::max(kNumbers.trigger - 1.0F, Front() + kNumbers.ahead)}},
                {"collapses", {collapses_ ? 1.0 : 0.0}},
                {"seen", {1.0F - std::clamp(blind_ / kNumbers.back, 0.0F, 1.0F)}},
                {"doll", {doll ? 1.0 : 0.0}},
                {"split", {kNumbers.split}},
                {"shares", {kNumbers.eyes, kNumbers.snow, kNumbers.dull}},
                {"shortest", {kNumbers.shortest}},
                {"longer", {kNumbers.longer}},
                {"radius", {size_.radius}},
                {"top", {kNumbers.top}},
                {"roof", {kNumbers.roof}},
                {"brightness", {kNumbers.brightness}},
            };
            R::MaterialTexture texture;
            texture.image = doll ? skin_ : eyes_;
            texture.format = doll ? R::TextureFormat::Rgba8UnormSrgb : R::TextureFormat::Rgba8Unorm;
            material.textures.push_back(std::move(texture));
            material.cull = doll ? R::CullMode::None : R::CullMode::Back;
            return std::make_shared<const R::Material3d>(std::move(material));
        };
        const auto hall = made(false), doll = made(true);
        for (const K::EntityId id : hall_) w.GetMut<R::MeshMaterial3d>(id)->material = hall;
        for (const K::EntityId id : gate_) w.GetMut<R::MeshMaterial3d>(id)->material = hall;
        for (const K::EntityId id : piles_) w.GetMut<R::MeshMaterial3d>(id)->material = hall;
        for (const K::EntityId id : doll_) w.GetMut<R::MeshMaterial3d>(id)->material = doll;
    }

    // The death of the model's own file, backwards while it wakes.
    void Pose(K::World& w, const MD::ModelData& death, const MD::ModelData& idle) {
        const MD::AnimationClip& clip = Longest(death);
        length_ = clip.duration;
        const float at = state_ == State::Waking ? length_ - since_ : state_ == State::Awake ? 0.0F : length_;
        std::vector<MD::LocalTransform> local(death.nodes.size());
        MD::SampleClip(death.nodes, clip, at, MD::Wrap::Clamp, local);
        if (state_ == State::Awake) {
            std::vector<MD::LocalTransform> own(idle.nodes.size()), still = local;
            MD::SampleClip(idle.nodes, Longest(idle), since_, MD::Wrap::Loop, own);
            for (const auto& [from, to] : fromIdle_) still[to] = own[from];
            MD::Blend(local, still, std::min(1.0F, since_ / kNumbers.calm), local);
        }
        std::vector<M::Matrix4> nodes(death.nodes.size());
        MD::ComputeModelSpace(death.nodes, local, nodes);
        for (const K::EntityId id : doll_) w.GetMut<R::SkinPose>(id)->nodes = nodes;
    }

    A::Handle<R::ShaderData> shader_;
    A::Handle<IM::ImageData> eyes_, skin_;
    A::Handle<MD::ModelData> death_, idle_;
    Size size_ = kSizes[0];
    std::set<std::string> told_;
    std::vector<K::EntityId> hall_, doll_, gate_, piles_;
    std::vector<std::pair<float, float>> pileAt_;
    std::vector<std::pair<std::size_t, std::size_t>> fromIdle_;
    std::size_t monitors_ = 0, triangles_ = 0;
    State state_ = State::Asleep;
    float seconds_ = 0, since_ = 0, length_ = 4.3F;
    float fallen_ = 0;  // how long the gate has been falling
    float lit_ = 0;     // how much of the hall is on
    float scan_ = 0;    // how long ago the scan began
    float alarm_ = 0;   // how long ago the way in began to come down; 0: it has not
    float quiet_ = 0;   // how long ago it was shut so
    float blind_ = 0;   // for how long less than all is seen
    float wait_ = 0;    // for how long the player is on the way back
    int hits_ = 0;
    bool here_ = false;  // the player has been seen where they begin
    bool shut_ = false, collapses_ = true, sendBack_ = false;
    bool dark_ = false;  // the weapon in the hand is not drawn
};

} // namespace BossHall
