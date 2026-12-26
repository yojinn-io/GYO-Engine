#pragma once

// A Game World for the tests of a picking backend (sprite_picking, physics_picking): world_asset, transform, camera,
// input and world_picking (its default input mapping off: the test writes every PointerInput) and the backend's own
// units. The test's Systems write the pointers' inputs (PickingInputSet), an author's rays (after
// PickingPostInputSet, before PickingBackendSet) and another backend's hits (PickingBackendSet), and record the frame's PointerHits (after PickingBackendSet) and
// PickingMessage (Last).

#include <doctest/doctest.h>

#include <chrono>
#include <functional>
#include <memory>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/picking/Events.hpp"
#include "engine/picking/Hits.hpp"
#include "engine/picking/PickingState.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_picking/WorldPickingModule.hpp"

namespace GYO::Test::PickingBackend {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace P = GYO::Engine::Picking;
namespace WP = GYO::Engine::WorldPicking;
namespace C = GYO::Engine::Camera;
namespace T = GYO::Engine::Transform;
namespace M = GYO::Engine::Math;

// What the test's Systems send in the next frame.
struct Pending final {
    std::vector<P::PointerInput> inputs;
    std::vector<WP::PointerRays::Entry> rays;
    // Another backend's hits (a UI drawn over the camera), sent in PickingBackendSet every frame.
    std::vector<P::PointerHits> otherHits;
};
inline Pending pending;

// The frame's record (a Resource).
struct Log final {
    static constexpr bool kInSummary = false;
    std::vector<P::PointerHits> hits;
    std::vector<P::PickingEvent> messages;
};

inline K::SystemResult WritePointers(K::MessageWriter<P::PointerInput> out) {
    for (P::PointerInput& input : pending.inputs) out.Send(std::move(input));
    pending.inputs.clear();
    return {};
}

inline K::SystemResult SetRays(K::ResMut<WP::PointerRays> rays) {
    for (const WP::PointerRays::Entry& entry : pending.rays) rays->Set(entry.pointer, entry.camera, entry.ray, entry.length);
    pending.rays.clear();
    return {};
}

inline K::SystemResult WriteOtherHits(K::MessageWriter<P::PointerHits> out) {
    for (const P::PointerHits& hits : pending.otherHits) out.Send(P::PointerHits(hits));
    return {};
}

inline K::SystemResult RecordHits(K::MessageReader<P::PointerHits> hits, K::ResMut<Log> log) {
    for (const P::PointerHits* hit : hits.Read()) log->hits.push_back(*hit);
    return {};
}

inline K::SystemResult RecordMessages(K::MessageReader<P::PickingMessage> messages, K::ResMut<Log> log) {
    for (const P::PickingMessage* message : messages.Read()) log->messages.push_back(message->event);
    return {};
}

inline K::SystemOptions Mounted(std::string name, std::string stage, std::vector<K::SetTarget> sets,
                                std::vector<K::OrderTarget> after = {}, std::vector<K::OrderTarget> before = {}) {
    K::SystemOptions o;
    o.name = std::move(name);
    K::Mount m;
    m.schedule = std::string(O::DefaultSchedules::frame);
    m.stage = std::move(stage);
    m.sets = std::move(sets);
    m.after = std::move(after);
    m.before = std::move(before);
    o.mounts.push_back(std::move(m));
    return o;
}

// One unit of the World: its register row's name and dependencies, and the Module.
struct Unit final {
    std::string name;
    std::vector<std::string> depends;
    std::function<std::unique_ptr<O::Module>()> make;
};

template <class M>
Unit UnitOf(std::string name, std::vector<std::string> depends = {}) {
    return Unit{std::move(name), std::move(depends), [] { return std::unique_ptr<O::Module>(std::make_unique<M>()); }};
}

class BackendWorld final {
public:
    // extra: the backend's units after world_picking. assets: world_asset's options (a content root and executor).
    explicit BackendWorld(std::vector<Unit> extra, const GYO::Engine::WorldAsset::AssetOptions* assets = nullptr) {
        pending = {};
        std::vector<Unit> all{UnitOf<GYO::Engine::WorldAsset::WorldAssetModule>("world_asset"),
                              UnitOf<T::TransformModule>("transform"),
                              UnitOf<C::CameraModule>("camera", {"transform"}),
                              UnitOf<GYO::Engine::Input::InputModule>("input"),
                              UnitOf<WP::WorldPickingModule>("world_picking", {"input", "camera", "world_asset"})};
        for (Unit& unit : extra) all.push_back(std::move(unit));
        O::RegisteredUnits units;
        O::WorldDescription game;
        game.name = "Game";
        for (const Unit& unit : all) {
            O::RegisterRow row;
            row.name = unit.name;
            row.kind = O::UnitKind::Module;
            row.libraryOnly = false;
            row.defaultOn = true;
            row.depends = unit.depends;
            units.rows.push_back(std::move(row));
            units.modules.push_back({unit.name, unit.make()});
            game.units.push_back(unit.name);
        }
        WP::PickingOptions picking;
        picking.defaultInputMapping = false;
        game.options.Set(picking);
        game.build = [](O::WorldSetup& setup) {
            K::Registrar& r = setup.Registrar();
            r.Resource<Log>({.name = "TestLog"});
            const std::string pre(O::DefaultSchedules::preUpdate);
            r.AddSystem<&WritePointers>(Mounted("TestWritePointers", pre, {WP::PickingInputSet{}}));
            r.AddSystem<&SetRays>(Mounted("TestSetRays", pre, {}, {WP::PickingPostInputSet{}}, {WP::PickingBackendSet{}}));
            r.AddSystem<&WriteOtherHits>(Mounted("TestWriteOtherHits", pre, {WP::PickingBackendSet{}}));
            r.AddSystem<&RecordHits>(Mounted("TestRecordHits", pre, {}, {WP::PickingBackendSet{}}, {WP::PickingHoverSet{}}));
            r.AddSystem<&RecordMessages>(Mounted("TestRecordMessages", std::string(O::DefaultSchedules::last), {}));
            setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
                world.SetResource(Log{});
                return {};
            });
        };
        O::ProductDescription description;
        description.name = "picking_backend";
        if (assets != nullptr) description.options.Set(*assets);
        description.worlds.push_back(std::move(game));
        auto built = O::Product::Build(std::move(description), std::move(units));
        REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
        product_ = std::move(*built);
    }

    O::Product& Product() { return *product_; }
    K::World& World() { return product_->World("Game").GetWorld(); }
    Log& Record() { return *World().ResourceMut<Log>(); }

    // One frame; the log holds this frame's hits and events.
    void Frame() {
        Record() = Log{};
        auto ran = product_->RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
    // One frame that the World is expected to fail; its error's message and detail.
    std::string FailedFrame() {
        auto ran = product_->RunFrame();
        REQUIRE_FALSE_MESSAGE(static_cast<bool>(ran), "[pbs-frame-failed] the frame ran");
        return ran.error().message + "\n" + ran.error().detail;
    }

    // The main target's size (logical pixels at scale 1), from the next camera update.
    void Target(const int width, const int height) {
        World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{width, height}, 1.0F});
    }

    // A camera with every component the camera Module would have given it (the derived ones written by its update).
    void AddCamera(const K::EntityId id, const C::Projection& projection, const bool is2d, const T::Transform& at,
                   const C::Camera camera = {}) {
        K::World& w = World();
        w.Insert(id, camera);
        if (is2d) {
            w.Insert(id, C::Camera2d{});
        } else {
            w.Insert(id, C::Camera3d{});
        }
        w.Insert(id, projection);
        w.Insert(id, C::kMainTarget);
        w.Insert(id, C::ComputedCamera{});
        w.Insert(id, C::CameraView{});
        Place(id, at);
    }
    void Place(const K::EntityId id, const T::Transform& at) {
        World().Insert(id, at);
        World().Insert(id, T::GlobalTransform{T::ToMatrix(at)});
    }

    // The test's pointer (the mouse id) on the main target; each input a millisecond after the last. A Move's delta
    // is from the last place sent (0 for the first), as world_picking's mapping gives it.
    void Send(const P::PointerInput::Action action, const M::Vec2 at,
              const P::PointerButton button = P::PointerButton::Primary) {
        time_ += std::chrono::milliseconds(1);
        const M::Vec2 delta = action == P::PointerInput::Action::Move && last_ ? M::Vec2{at.x - last_->x, at.y - last_->y}
                                                                               : M::Vec2{};
        last_ = at;
        pending.inputs.push_back({.pointer = P::kMousePointer,
                                  .location = {C::kMainTarget, at},
                                  .action = action,
                                  .button = button,
                                  .delta = delta,
                                  .modifiers = {},
                                  .time = time_});
    }
    void Move(const M::Vec2 at) { Send(P::PointerInput::Action::Move, at); }
    // A ray of the mouse through camera, set by the author this frame (an exact one: no viewport conversion).
    static void Ray(const K::EntityId camera, const M::Ray& ray, const float length = std::numeric_limits<float>::infinity()) {
        pending.rays.push_back({P::kMousePointer, camera, ray, length});
    }

    // The entities the mouse hovers this frame, topmost first.
    std::vector<K::EntityId> Hovered() {
        std::vector<K::EntityId> out;
        for (const P::Hover& hover : World().Resource<P::PickingState>()->Hovered(P::kMousePointer)) {
            out.push_back(hover.entity);
        }
        return out;
    }
    // The hits of camera this frame (its one PointerHits), or none.
    std::optional<P::PointerHits> HitsOf(const K::EntityId camera) {
        for (const P::PointerHits& hits : Record().hits) {
            if (!hits.picks.empty() && hits.picks.front().second.camera == camera) return hits;
        }
        return std::nullopt;
    }
    template <class E>
    std::vector<E> Events() {
        std::vector<E> out;
        for (const P::PickingEvent& event : Record().messages) {
            if (const E* e = std::get_if<E>(&event)) out.push_back(*e);
        }
        return out;
    }

private:
    std::unique_ptr<O::Product> product_;
    GYO::Engine::Time::TimePoint time_{};
    std::optional<M::Vec2> last_;
};

inline T::Transform At(const M::Vec3 translation, const M::Quaternion rotation = {}, const M::Vec3 scale = {1.0F, 1.0F, 1.0F}) {
    T::Transform t;
    t.translation = translation;
    t.rotation = rotation;
    t.scale = scale;
    return t;
}

inline M::Quaternion Turn(const M::Vec3 axis, const float radians) { return M::MakeQuaternionFromAxisAngle(axis, radians); }

} // namespace GYO::Test::PickingBackend
