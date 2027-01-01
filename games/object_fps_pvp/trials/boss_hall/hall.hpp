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
#include "engine/world_time/TimeTypes.hpp"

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
namespace WT = GYO::Engine::WorldTime;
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

// The World a player walks in: what shuts the way in is solid, or not there. Once a step, between its rounds.
inline void HoldShut(K::World& w, const bool solid) {
    constexpr K::EntityId kShutter = 3'900'001;
    const Size* size = SizeOf(w);
    if (size == nullptr || solid == (w.Get<P::Collider>(kShutter) != nullptr)) return;
    if (!solid) {
        w.Despawn(kShutter);
        return;
    }
    T::Transform at;
    at.translation = kMiddle + M::Vec3{0.0F, 2.0F, 0.1F - size->radius};
    w.Insert(kShutter, at);
    w.Insert(kShutter, P::Collider{P::Shape{P::Cuboid{M::Vec3{kHalfWide, 2.0F, 0.6F}}}});
}

// ... and its player is back where they began.
inline void SendBack(K::World& w, const K::EntityId player) {
    const Size* size = SizeOf(w);
    auto* body = size == nullptr ? nullptr : w.GetMut<PW::PlayerBody>(player);
    if (body != nullptr) body->feet = kMiddle + M::Vec3{0.0F, 0.0F, OnTheRooms(kStart, size->radius)};
}

// What the red eyes do to who is among them, as anything of the game's that strikes a player does it: the health it leaves, and a
// hit in their log, which the screen's edge, the shake and the sound of being hit go by. Never none: the trial has no death of its
// own, so the last of it is only told.
class Drain final {
public:
    // Between the World's rounds, of the steps since the last time. True: nothing would be left.
    [[nodiscard]] bool Step(K::World& w, const K::EntityId player, const bool among) {
        const auto* fixed = w.Resource<WT::FixedTime>();
        const auto* tick = w.Resource<WT::Tick>();
        auto* combat = w.GetMut<PW::PlayerCombat>(player);
        auto* hits = w.GetMut<PW::HitLog>(player);
        if (fixed == nullptr || tick == nullptr || combat == nullptr || hits == nullptr) return false;
        const float seconds = static_cast<float>(static_cast<double>(fixed->elapsed - std::exchange(was_, fixed->elapsed)) / 1e9);
        full_ = std::max(full_, combat->hp);
        next_ = std::max(0.0F, next_ - seconds);
        if (!among || next_ > 0.0F) return false;
        next_ = kNumbers.bites;
        const auto bite = static_cast<std::uint32_t>(std::max(1.0F, std::round(static_cast<float>(full_) * kNumbers.bites / kNumbers.drains)));
        if (combat->hp <= bite) return true;
        PW::StruckTo(*combat, combat->hp - bite, tick->value);
        hits->hits.push_back(PW::Hit{.tick = tick->value});
        return false;
    }
    // All of it again.
    void Heal(K::World& w, const K::EntityId player) {
        if (auto* combat = w.GetMut<PW::PlayerCombat>(player); combat != nullptr && full_ > 0) combat->hp = full_;
        next_ = 0;
    }

private:
    std::uint32_t full_ = 0;  // the most it has been
    float next_ = 0;
    GYO::Engine::WorldTime::Nanoseconds was_ = 0;
};

enum class Part : int { Screen = 0, Front = 1, Case = 2, Floor = 3, Dark = 4, Wall = 5, Ceiling = 6, Door = 7 };
// Of a room's parts, which (boss_hall.hlsl): a Wall is plaster or lacquered wood, a Ceiling boards or its paper lamp.
inline constexpr float kPlaster = 0, kWood = 1, kBoards = 0, kPaper = 1, kLit = 2;

// What is heard of it, and where.
enum class Sound { Slide };
struct Heard final {
    Sound sound{};
    M::Vec3 at{};
};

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
    // One of a room: its uv in metres, along and up.
    void Of(const V3& corner, const V3& along, const V3& up, const V3& normal, const Part part, const float which, const std::array<float, 2>& from, const std::array<float, 2>& to) {
        const V3 b = Along(corner, along, 1), c = Along(b, up, 1), d = Along(corner, up, 1);
        Quad({corner, b, c, d}, {{{from[0], from[1]}, {to[0], from[1]}, {to[0], to[1]}, {from[0], to[1]}}}, normal, {which, 0, static_cast<float>(static_cast<int>(part)), 1});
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

// Asleep: the rooms, and the red eyes on the wall too. Waking: where they met they turn white and go back to the way in; there, all of them shake until it stands.
enum class State { Asleep, Waking, Awake };

// One Frame World's: Host only, between its rounds.
class Hall final {
public:
    // Once a frame: seconds, since the last one; again: starts it over (TakeBack, for the player).
    void Frame(K::World& w, const float seconds, const bool again) {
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
        if (again) Again(kNumbers.back);
        Go(w, step);
        Draw(w);
        if (!doll_.empty() && death != nullptr && idle != nullptr) Pose(w, *death, *idle);
    }

    [[nodiscard]] bool Ready() const { return !doll_.empty(); }
    [[nodiscard]] bool Shut() const { return shut_; }
    // The player is to be put back where they began: told once.
    [[nodiscard]] bool TakeBack() { return std::exchange(sendBack_, false); }
    [[nodiscard]] int Deaths() const { return deaths_; }
    // The player is among the red eyes, and loses health while they are.
    [[nodiscard]] bool Among() const { return among_; }
    // They have none left: all black, and from the start.
    void Died() {
        ++deaths_;
        Again(kNumbers.black + kNumbers.back);
    }
    // How many doors are behind the player; how far along the rooms the eyes have come, far before them: there are none.
    [[nodiscard]] int Passed() const { return passed_; }
    [[nodiscard]] float Front() const { return front_; }
    // How long ago they were on the wall; 0: they are not yet.
    [[nodiscard]] float Scanned() const { return scan_; }
    // How tall the doll is made, in metres: as it stands before it falls. What is solid of it stays as it is.
    void Tall(const float metres) { tall_ = metres; }
    // What is to be heard since this was asked last.
    [[nodiscard]] std::vector<Heard> TakeHeard() { return std::exchange(heard_, {}); }
    [[nodiscard]] State Now() const { return state_; }
    [[nodiscard]] std::size_t Monitors() const { return monitors_; }
    [[nodiscard]] std::size_t Triangles() const { return triangles_; }
    [[nodiscard]] std::size_t Meshes() const { return hall_.size(); }
    [[nodiscard]] std::string Name() const { return std::to_string(static_cast<int>(size_.radius * 2)) + " m " + (shut_ ? "SHUT " : "OPEN ") + Doing() + ", DOLL " + std::to_string(static_cast<int>(tall_)) + " m"; }
    // ... and as the player reads it.
    [[nodiscard]] std::string Stage() const {
        switch (state_) {
        case State::Asleep: return scan_ > 0.0F ? "紅色掃描" : front_ > kNone ? "追逐" : "和室";
        case State::Waking: return "醒來";
        case State::Awake: return "已醒";
        }
        return "-";
    }
    [[nodiscard]] std::string Doing() const {
        switch (state_) {
        case State::Asleep: return scan_ > 0.0F ? "1 SCAN" : (passed_ < kRooms ? "0 ROOM " + std::to_string(passed_ + 1) : "0 HALL") + (among_ ? " HURT" : front_ > kNone ? " EYES" : "");
        case State::Waking: return "2 WAKING " + std::to_string(static_cast<int>(since_ / length_ * 100.0F)) + "%";
        case State::Awake: return "3 AWAKE";
        }
        return "-";
    }

private:
    static constexpr int kSectors = 16;
    static constexpr float kNone = -100.0F;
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
        std::array<MeshOfHall, kSectors + 1 + kRooms> parts;
        const std::vector<Monitor> all = AllMonitors(size_.radius);
        monitors_ = all.size();
        for (const Monitor& m : all) {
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
        // Under the heap: from the last door, dark.
        const float heap = -size_.radius - kHeapDeep, inner = -size_.radius + 0.6F;
        const V3 up{0, kLintel, 0};
        house.Board({-kDoor, 0, heap}, {0, 0, inner - heap}, up, {1, 0, 0}, Part::Dark);
        house.Board({kDoor, 0, heap}, {0, 0, inner - heap}, up, {-1, 0, 0}, Part::Dark);
        house.Board({-kDoor, kLintel, heap}, {2 * kDoor, 0, 0}, {0, 0, inner - heap}, {0, -1, 0}, Part::Dark);
        house.Board({-kDoor, kCeiling, heap}, {2 * kDoor, 0, 0}, {0, kLintel - kCeiling, 0}, {0, 0, 1}, Part::Dark);
        house.Board({-kDoor, 0.01F, heap}, {2 * kDoor, 0, 0}, {0, 0, -kShell - heap}, {0, 1, 0}, Part::Floor);
        for (const float x : {-kMouth[0], kMouth[0]}) Lantern(house, x, kMouth[1] - size_.radius - kHeapDeep, kLantern[3] * kLastLantern);
        for (int i = 0; i < kRooms; ++i) Room(parts[static_cast<std::size_t>(kSectors + 1 + i)], i);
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
        // The two panels in the middle of each door, where they stand when it is shut.
        for (int i = 0; i < 2 * kRooms; ++i) {
            MeshOfHall panel;
            Panel(panel, i % 2 == 0 ? -kPanel : 0.0F, OnTheRooms(static_cast<float>(i / 2 + 1) * kDeep, size_.radius), 0.018F, 4 * (i / 2 + 1) + 1 + i % 2);
            const M::Aabb box = panel.Box();
            R::Mesh3d mesh;
            mesh.model = panel.Take();
            const K::EntityId id = kFirst + 1000 + panels_.size();
            Spawn(w, id, std::move(mesh), box);
            panels_.push_back(id);
        }
        GYO::Engine::Base::Log(GYO::Engine::Base::LogLevel::Info, "boss_hall", std::to_string(monitors_) + " monitors, " + std::to_string(triangles_) + " triangles in " + std::to_string(hall_.size()) + " meshes");
    }

    // One panel of a door, both its sides, from x on; half: its thickness's.
    static void Panel(MeshOfHall& into, const float x, const float z, const float half, const int which) {
        for (const float side : {-1.0F, 1.0F}) {
            into.Of({x, 0, z + side * half}, {kPanel, 0, 0}, {0, kDoorHigh, 0}, {0, 0, side}, Part::Door, static_cast<float>(which), {-kPanel / 2, 0}, {kPanel / 2, kDoorHigh});
            const float edge = side < 0 ? x : x + kPanel;
            into.Of({edge, 0, z - half}, {0, 0, 2 * half}, {0, kDoorHigh, 0}, {side, 0, 0}, Part::Wall, kWood, {0, 0}, {2 * half, kDoorHigh});
        }
    }
    // A lantern on the floor: a box of paper.
    static void Lantern(MeshOfHall& into, const float x, const float z, const float high) {
        constexpr float kHalf = kLantern[2];
        into.Of({x - kHalf, high, z - kHalf}, {2 * kHalf, 0, 0}, {0, 0, 2 * kHalf}, {0, 1, 0}, Part::Ceiling, kLit, {-kHalf, high - 0.01F}, {kHalf, high});
        for (const float side : {-1.0F, 1.0F}) {
            into.Of({x - kHalf, 0, z + side * kHalf}, {2 * kHalf, 0, 0}, {0, high, 0}, {0, 0, side}, Part::Ceiling, kLit, {-kHalf, 0}, {kHalf, high});
            into.Of({x + side * kHalf, 0, z - kHalf}, {0, 0, 2 * kHalf}, {0, high, 0}, {side, 0, 0}, Part::Ceiling, kLit, {-kHalf, 0}, {kHalf, high});
        }
    }
    // A room of the row, and the wall with the door at its far end (the first: at its near end too, a door that never opens).
    void Room(MeshOfHall& into, const int i) const {
        const float near = OnTheRooms(static_cast<float>(i) * kDeep, size_.radius), far = near + kDeep;
        into.Board({-kRoomHalf, 0.01F, near}, {2 * kRoomHalf, 0, 0}, {0, 0, kDeep}, {0, 1, 0}, Part::Floor);
        into.Of({-kRoomHalf, kCeiling, near}, {2 * kRoomHalf, 0, 0}, {0, 0, kDeep}, {0, -1, 0}, Part::Ceiling, kBoards, {0, 0}, {2 * kRoomHalf, kDeep});
        for (const float side : {-1.0F, 1.0F}) into.Of({side * kRoomHalf, 0, near}, {0, 0, kDeep}, {0, kCeiling, 0}, {-side, 0, 0}, Part::Wall, kPlaster, {0, 0}, {kDeep, kCeiling});
        constexpr float kThick = 0.045F;
        for (int k = i == 0 ? 0 : 1; k < 2; ++k) {
            const float z = k == 0 ? near : far;
            const int door = i + k;
            for (const float side : {-1.0F, 1.0F}) {
                into.Of({-kRoomHalf, kDoorHigh, z + side * kThick}, {2 * kRoomHalf, 0, 0}, {0, kCeiling - kDoorHigh, 0}, {0, 0, side}, Part::Wall, kPlaster, {0, kDoorHigh}, {2 * kRoomHalf, kCeiling});
                const float from = side < 0 ? -kRoomHalf : 2 * kPanel;
                for (const float face : {-1.0F, 1.0F}) into.Of({from, 0, z + face * kThick}, {kRoomHalf - 2 * kPanel, 0, 0}, {0, kDoorHigh, 0}, {0, 0, face}, Part::Wall, kPlaster, {0, 0}, {kRoomHalf - 2 * kPanel, kDoorHigh});
                Panel(into, side < 0 ? -2 * kPanel : kPanel, z, kThick, 4 * door + (side < 0 ? 0 : 3));
            }
            into.Of({-kPanel, kDoorHigh, z - kThick}, {2 * kPanel, 0, 0}, {0, 0, 2 * kThick}, {0, -1, 0}, Part::Wall, kWood, {0, 0}, {2 * kPanel, 2 * kThick});
            if (k == 0) for (const float x : {-kPanel, 0.0F}) Panel(into, x, z, 0.018F, 4 * door + (x < 0 ? 1 : 2));
        }
        for (const float x : {-kLantern[0], kLantern[0]}) Lantern(into, x, far - kLantern[1], kLantern[3] * (i + 1 == kRooms ? kLastLantern : 1.0F));
        // The lamp: a box of paper under the ceiling.
        constexpr float kWide = 0.24F, kLow = kCeiling - 0.34F;
        const float z = near + kDeep / 2;
        into.Of({-kWide, kLow, z - kWide}, {2 * kWide, 0, 0}, {0, 0, 2 * kWide}, {0, -1, 0}, Part::Ceiling, kPaper, {-1, -1}, {1, 1});
        for (const float side : {-1.0F, 1.0F}) {
            into.Of({-kWide, kLow, z + side * kWide}, {2 * kWide, 0, 0}, {0, kCeiling - kLow, 0}, {0, 0, side}, Part::Ceiling, kPaper, {-1, -1}, {1, 1});
            into.Of({side * kWide, kLow, z - kWide}, {0, 0, 2 * kWide}, {0, kCeiling - kLow, 0}, {side, 0, 0}, Part::Ceiling, kPaper, {-1, -1}, {1, 1});
        }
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
        lowest_ = low.y, tallest_ = high.y - low.y;
        const float scale = kNumbers.dollHeight / tallest_;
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
    // How far from the way in the front of the red eyes is on each side of the wall, in hundredths of all of it: they meet at 50, and the
    // last of them goes in there. 0: there are none.
    static constexpr float kTurned = 4.0F;  // past the last red eye: it is white by then
    [[nodiscard]] float Scan() const {
        const float t = scan_ / kNumbers.scan, slow = kNumbers.slow;
        const float at = 50.0F * (t < 1.0F ? t * (slow + (1.0F - slow) * t) : 1.0F + (2.0F - slow) * (t - 1.0F));
        // Having met they wait there until all of them have turned white.
        return at < 50.0F ? at : Back() < kNumbers.scanWide + kTurned ? 50.0F : 0.0F;
    }
    // How far along the rooms there are no red eyes any more.
    [[nodiscard]] float Tail() const { return scan_ > 0.0F ? scan_ / kNumbers.clears * (kWall + kNumbers.inside + 2.0F) : kNone; }
    // Waking: how much of their way the white eyes have come, 0 to 1.
    [[nodiscard]] float White() const { return std::min(1.0F, since_ / kNumbers.returns); }
    // The white eyes begin where the red ones met, behind the doll, and go back to the way in on both sides. How far on each:
    // 50 is the way in, and past it until the last screen is on. Faster at first.
    [[nodiscard]] float Back() const {
        const float t = state_ == State::Asleep ? 0.0F : state_ == State::Waking ? White() : 1.0F;
        return 53.0F * t * (1.0F + kNumbers.returnsFast * (1.0F - t));
    }
    void To(const State state) {
        state_ = state;
        since_ = 0;
    }

    // All of it as it was; dark: how long nothing is seen and then comes back.
    void Again(const float dark) {
        shut_ = false;
        fallen_ = lit_ = scan_ = 0;
        passed_ = 0;
        opening_ = false;
        open_ = {};
        front_ = kNone;
        among_ = false;
        arriving_ = kNumbers.arrives;
        behind_ = 99;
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
        const M::Vec3 eye = camera != nullptr ? camera->translation - kMiddle : M::Vec3{};
        const float far = std::hypot(eye.x, eye.z), along = AlongTheRooms(eye.z, size_.radius);
        // In the first frames of a game the camera is not with the player yet, and can be anywhere.
        here_ = here_ || (std::abs(eye.x) < kRoomHalf && std::abs(along - kStart) < 1.5F);
        if (here_ && wait_ <= 0.0F) {
            const bool in = passed_ == kRooms && far < size_.radius - kNumbers.inside;
            Rooms(along, in, step);
            // On to the wall once the player is in; when none are left in the rooms the way in is shut, and not while the player is in it.
            if (scan_ > 0.0F || (in && front_ >= kWall)) scan_ += step;
            if (scan_ >= kNumbers.clears && in) shut_ = true;
        }
        fallen_ = shut_ ? std::min(fallen_ + step, kNumbers.dark) : 0.0F;
        lit_ = state_ != State::Asleep ? std::min(1.0F, lit_ + step / kNumbers.lights) : 0.0F;
        const auto put = [&w](const K::EntityId id, const T::Transform& at) {
            *w.GetMut<T::Transform>(id) = at;
            *w.GetMut<T::GlobalTransform>(id) = T::GlobalTransform{T::ToMatrix(at)};
        };
        for (std::size_t i = 0; i < gate_.size(); ++i) {
            constexpr float kFrom = 4.2F;  // inside the heap, over the way in and beside it
            const float since = std::max(0.0F, fallen_ - static_cast<float>(i / 4) * 0.24F - static_cast<float>(i * 7 % 4) * 0.05F);
            const float off = std::max(0.0F, kFrom - 0.5F * kNumbers.falls * since * since);
            T::Transform at;
            if (i % 4 == 0) at.translation.x = -off;
            else if (i % 4 == 3) at.translation.x = off;
            else at.translation.y = off;
            if (since <= 0.0F) at.scale = {0.001F, 0.001F, 0.001F};  // it is on, and the heap has gaps
            put(gate_[i], at);
        }
        for (std::size_t i = 0; i < panels_.size(); ++i) {
            const float side = i % 2 == 0 ? -1.0F : 1.0F, open = open_[i / 2];
            T::Transform at;
            at.translation.x = side * kPanel * open * open * (3.0F - 2.0F * open);
            put(panels_[i], at);
        }
        // Nothing of the weapon in the hand either.
        if (auto* hand = w.GetMut<GYO::Engine::Camera::Camera>(PC::kViewCamera); hand != nullptr && dark_ != (blind_ > kNumbers.back)) {
            dark_ = !dark_;
            hand->active = !dark_;
        }
        switch (state_) {
        case State::Asleep:
            if (Ready() && scan_ >= kNumbers.scan) To(State::Waking);
            break;
        case State::Waking: if (since_ >= length_) To(State::Awake); break;
        case State::Awake: break;
        }
    }

    // The doors and what comes after the player, of the rooms.
    void Rooms(const float along, const bool in, const float step) {
        const auto door = [this](const int i, const float high) { return kMiddle + M::Vec3{0.0F, high, OnTheRooms(static_cast<float>(i + 1) * kDeep, size_.radius)}; };
        behind_ += step;
        if (passed_ < kRooms) {
            const float from = static_cast<float>(passed_) * kDeep;
            if (!opening_ && along > from + kNumbers.opensAt * kDeep) {
                opening_ = true;
                heard_.push_back({Sound::Slide, door(passed_, 1.0F)});
            }
            if (opening_ && along > from + kDeep + kNumbers.past) {
                ++passed_;
                opening_ = false;
                behind_ = 0;
            }
        }
        for (int i = 0; i < kRooms; ++i) {
            float& open = open_[static_cast<std::size_t>(i)];
            if (i < passed_ || (i == passed_ && opening_)) open = std::min(1.0F, open + step / kNumbers.opens);
        }
        if (front_ <= kNone && (passed_ > kNumbers.eyesFrom || (passed_ == kNumbers.eyesFrom && behind_ > kNumbers.eyesAfter))) front_ = 0.0F;
        if (front_ <= kNone) return;
        // Not through a door that is shut, and little farther than the player: there is something to run out of. Who is in does not wait for them.
        const float last = passed_ < kRooms && !opening_ ? static_cast<float>(passed_ + 1) * kDeep : kWall + kNumbers.inside;
        float speed = kNumbers.creeps + std::clamp((along - front_ - kNumbers.leash) * kNumbers.catches, 0.0F, kNumbers.floods);
        if (in) {
            speed = std::max(speed, (kWall - front_) / std::max(arriving_, 0.05F));
            arriving_ -= step;
        }
        front_ = std::max(front_, std::min({front_ + speed * step, along + kNumbers.over, last}));
        among_ = !in && along < front_ - 0.1F && along > Tail();
    }

    // How bright each eighth of the wall is, as boss_hall.hlsl's ShownBy has its screens on the whole.
    [[nodiscard]] std::array<double, 8> Glow() const {
        std::array<double, 8> glow{};
        for (std::size_t i = 0; i < 8; ++i) {
            const float turn = (static_cast<float>(i) + 0.5F) * kPi / 4;
            const float place = OnTheBar({std::cos(turn), 0, std::sin(turn)});
            const float flicker = 0.03F * std::sin(seconds_ * 7.0F + static_cast<float>(i) * 2.3F);
            switch (state_) {
            case State::Asleep: break;
            case State::Waking: {
                const float on = Back() * 62.5F / 53.0F - (50.0F - std::min(place, 100.0F - place));
                glow[i] = std::clamp(on / 12.5F, 0.0F, 1.0F) * (1.0F + 2.0F * flicker);
                break;
            }
            case State::Awake: glow[i] = since_ < kNumbers.held ? 1.0F + 2.0F * flicker : 0.34F + flicker; break;
            }
            if (Scan() > 0.0F) {
                const double red = static_cast<double>(std::max(0.0F, 1.0F - std::abs(Scan() - kNumbers.scanWide / 2 - std::min(place, 100.0F - place)) / 12.5F));
                // Where they turn white what they throw goes over into what the white ones do, without a dip between.
                glow[i] = std::min(1.0, static_cast<double>(glow[i]) + red * (1.0 - static_cast<double>(std::clamp(Back() / (kNumbers.scanWide + kTurned), 0.0F, 1.0F))));
            }
        }
        return glow;
    }

    void Draw(K::World& w) {
        const std::array<double, 8> g = Glow();
        const auto made = [&](const bool doll) {
            R::Material3d material;
            material.shader = shader_;
            // All of them white, at once: they shake together from there until a little after it stands, and none of them before.
            const bool all = state_ == State::Waking ? since_ >= kNumbers.returns : state_ == State::Awake && since_ < kNumbers.held;
            // Red as long as red eyes are on the wall, and white by when the last of them is gone.
            const float white = state_ == State::Asleep ? 0.0F : Scan() > 0.0F ? std::clamp(Back() / kNumbers.scanWide, 0.0F, 1.0F) : 1.0F;
            const auto between = [white](const double red, const double clear) { return red + (clear - red) * static_cast<double>(white); };
            material.parameters = std::vector<R::NamedParameter>{
                {"glow_a", {g[0], g[1], g[2], g[3]}},
                {"glow_b", {g[4], g[5], g[6], g[7]}},
                {"middle", {kMiddle.x, kMiddle.y, kMiddle.z}},
                {"seconds", {seconds_}},
                {"bar", {state_ != State::Waking ? 0.0F : Back()}},
                {"phase", {all ? 2.0 : state_ == State::Waking ? 1.0 : 0.0}},
                {"stare", {scan_ > 0.0F ? 1.0 : 0.0}},
                {"shake", {all ? kNumbers.shake : 0.0F}},
                {"lamp", {kNumbers.lamp * std::min(1.0F, 2.0F * lit_)}},
                {"scan", {Scan()}},
                {"scan_wide", {kNumbers.scanWide}},
                {"tint", {between(1.0, 0.86), between(0.05, 0.90), between(0.03, 1.0)}},
                {"lit", {Walls()}},
                {"shut", {fallen_ / kNumbers.dark}},
                {"rooms", {kHeapDeep, kDeep, kRooms, kRoomHalf}},
                {"open_a", {open_[0], open_[1], open_[2], open_[3]}},
                {"open_b", {open_[4], open_[5], open_[6], 0.0}},
                {"door", {kPanel, kDoorHigh, kCeiling}},
                {"front", {front_}},
                {"tail", {Tail()}},
                {"room_lamp", {kNumbers.room}},
                {"lantern", {kLantern[0], kLantern[1], kLantern[2], kLantern[3]}},
                {"mouth", {kMouth[0], kMouth[1], passed_ == kRooms ? kNumbers.mouth * std::clamp(behind_ / 0.35F, 0.0F, 1.0F) * std::clamp(1.0F - fallen_ / 1.0F, 0.0F, 1.0F) : 0.0F}},
                {"lanterns", {kNumbers.lantern, kNumbers.lastLantern, kLastLantern}},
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
        for (const K::EntityId id : panels_) w.GetMut<R::MeshMaterial3d>(id)->material = hall;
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
        const float scale = tall_ / tallest_;
        for (const K::EntityId id : doll_) {
            w.GetMut<R::SkinPose>(id)->nodes = nodes;
            T::Transform& placed = *w.GetMut<T::Transform>(id);
            placed.scale = {scale, scale, scale};
            placed.translation.y = kMiddle.y - lowest_ * scale;
            w.GetMut<T::GlobalTransform>(id)->matrix = T::ToMatrix(placed);
        }
    }

    A::Handle<R::ShaderData> shader_;
    A::Handle<IM::ImageData> eyes_, skin_;
    A::Handle<MD::ModelData> death_, idle_;
    Size size_ = kSizes[0];
    std::set<std::string> told_;
    std::vector<K::EntityId> hall_, doll_, gate_, panels_;
    std::vector<std::pair<std::size_t, std::size_t>> fromIdle_;
    std::size_t monitors_ = 0, triangles_ = 0;
    State state_ = State::Asleep;
    float seconds_ = 0, since_ = 0, length_ = 4.3F;
    float fallen_ = 0;  // how long the gate has been falling
    float lit_ = 0;     // how much of the hall is on
    float scan_ = 0;    // how long ago the red eyes came to the wall
    int passed_ = 0;       // how many doors are behind the player
    float tall_ = kNumbers.dollHeight, lowest_ = 0, tallest_ = 1;  // the doll: as asked; of its file
    bool opening_ = false;  // the next one is open, or opens
    std::array<float, kRooms> open_{};
    float behind_ = 99;    // how long ago the player came through the last of them
    float front_ = kNone;  // how far along the rooms the red eyes have come
    float arriving_ = kNumbers.arrives;  // in how long they are at the wall at the latest, once the player is in
    std::vector<Heard> heard_;
    float blind_ = 0;   // for how long less than all is seen
    float wait_ = 0;    // for how long the player is on the way back
    int deaths_ = 0;
    bool among_ = false;
    bool here_ = false;  // the player has been seen where they begin
    bool shut_ = false, sendBack_ = false;
    bool dark_ = false;  // the weapon in the hand is not drawn
};

} // namespace BossHall
