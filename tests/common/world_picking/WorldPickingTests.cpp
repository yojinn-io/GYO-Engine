// world_picking (docs/architecture/target/v2/picking.zh-Hant.md, section World end): its settings from data, input's
// mouse Messages mapped to PointerInput, where each pointer is for the backends, the events triggered and written as
// PickingMessage in one order, PickingInteraction. A Game World with world_asset, input and world_picking; the
// backend is a System of the test in PickingBackendSet that hits the boxes under each pointer. Tags "[wpk-...]" are
// the mutants' expectations (mutations.json).
#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <type_traits>
#include <variant>
#include <vector>

#include "engine/asset/AssetStore.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/input/KeyCodeName.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/os/FileWatch.hpp"
#include "engine/picking/Events.hpp"
#include "engine/picking/PickingState.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_picking/PickingSettings.hpp"
#include "engine/world_picking/WorldPickingModule.hpp"

#include "StoreSupport.hpp"
#include "WorldAssetSupport.hpp"

namespace I = GYO::Engine::Input;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace P = GYO::Engine::Picking;
namespace WP = GYO::Engine::WorldPicking;
namespace C = GYO::Engine::Camera;
namespace T = GYO::Engine::Transform;
using GYO::Engine::Math::Ray;
using GYO::Engine::Math::Vec2;
using GYO::Engine::Math::Vec3;

using TimePoint = GYO::Engine::Time::TimePoint;
using namespace std::chrono_literals;

namespace {

// Math::Vec2 has no ==.
[[nodiscard]] bool Same(const Vec2 a, const Vec2 b) { return a.x == b.x && a.y == b.y; }

using SystemResult = K::SystemResult;
constexpr P::PointerId kMouse{P::PointerId::Kind::Mouse, 0};
constexpr std::string_view kAuthor = "game.picking.settings";
constexpr std::string_view kAuthorPath = "picking/settings.json";

// ---- What the test's Systems send and see

// What the input writer (before InputSet) and the author's pointer writer (PickingInputSet) send in the next frame.
struct Pending {
    std::vector<I::CursorMoved> moved;
    std::vector<I::MouseButtonInput> buttons;
    std::vector<I::KeyboardInput> keys;
    std::vector<I::CursorLeft> left;
    std::vector<I::KeyboardFocusLost> focusLost;
    std::vector<I::InputEventsDropped> dropped;
    std::vector<P::PointerInput> author;
    // An author's System before PickingHoverSet captures the mouse on this entity.
    std::optional<K::EntityId> capture;
    // An author's System after PickingPostInputSet and before PickingBackendSet sets these rays.
    std::vector<WP::PointerRays::Entry> rays;
};
Pending pending;

// A box the backend hits when a pointer is inside it.
struct Box {
    K::EntityId entity = 0;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float depth = 0;
};

// One observer call: the event's place in PickingEvent, the hop's entity and the trigger's target.
struct Observed {
    std::size_t type = 0;
    std::optional<K::EntityId> hop;
    std::optional<K::EntityId> original;
};

// The World's record for the test (a Resource): the backend's boxes and where it saw the mouse, the frame's
// PointerInput, PickingMessage and observer calls, PickingInteraction changes.
struct Log {
    static constexpr bool kInSummary = false;
    std::vector<Box> boxes;
    std::optional<P::PointerLocation> backendSawMouse;
    std::vector<WP::PointerRays::Entry> backendSawRays;
    std::vector<WP::PointerLocations::Entry> backendSawPlaces;
    std::vector<P::PointerInput> inputs;
    std::vector<P::PickingEvent> messages;
    std::vector<Observed> observed;
    std::optional<K::EntityId> stopAt;  // PointerClicked's observer stops it at this hop
    std::vector<std::pair<K::EntityId, WP::PickingInteraction::State>> changed;
};

template <class E>
std::size_t TypeOf() {
    return P::PickingEvent(E{}).index();
}

TimePoint At(const int ms) { return TimePoint{} + std::chrono::milliseconds(ms); }

template <class T>
void SendAll(std::vector<T>& list, K::MessageWriter<T>& writer) {
    for (T& m : list) writer.Send(std::move(m));
    list.clear();
}

SystemResult WriteInput(K::MessageWriter<I::CursorMoved> moved, K::MessageWriter<I::MouseButtonInput> buttons,
                        K::MessageWriter<I::KeyboardInput> keys, K::MessageWriter<I::CursorLeft> left,
                        K::MessageWriter<I::KeyboardFocusLost> focusLost, K::MessageWriter<I::InputEventsDropped> dropped) {
    SendAll(pending.moved, moved);
    SendAll(pending.buttons, buttons);
    SendAll(pending.keys, keys);
    SendAll(pending.left, left);
    SendAll(pending.focusLost, focusLost);
    SendAll(pending.dropped, dropped);
    return {};
}

SystemResult WriteAuthorPointers(K::MessageWriter<P::PointerInput> out) {
    SendAll(pending.author, out);
    return {};
}

// The backend: each pointer's place, the boxes under it.
SystemResult Backend(K::Res<WP::PointerLocations> locations, K::Res<WP::PointerRays> rays, K::ResMut<Log> log,
                     K::MessageWriter<P::PointerHits> out) {
    log->backendSawMouse = locations->Of(kMouse);
    log->backendSawRays.assign(rays->All().begin(), rays->All().end());
    log->backendSawPlaces.assign(locations->All().begin(), locations->All().end());
    for (const auto& [pointer, location] : locations->All()) {
        P::PointerHits hits{.pointer = pointer, .order = {}, .picks = {}};
        for (const Box& box : log.Read().boxes) {
            const Vec2 p = location.position;
            if (p.x >= box.x0 && p.x < box.x1 && p.y >= box.y0 && p.y < box.y1) {
                hits.picks.push_back({box.entity, P::HitData{.camera = 0, .depth = box.depth, .position = {}, .normal = {}}});
            }
        }
        out.Send(std::move(hits));
    }
    return {};
}

// An author's rays, after picking's and before the backends.
SystemResult SetRays(K::ResMut<WP::PointerRays> rays) {
    for (const WP::PointerRays::Entry& entry : pending.rays) rays->Set(entry.pointer, entry.camera, entry.ray, entry.length);
    pending.rays.clear();
    return {};
}

// An author's System that captures the mouse before picking steps.
SystemResult Capture(K::ResMut<P::PickingState> state) {
    if (pending.capture) {
        state->Capture(kMouse, *pending.capture, P::HitData{});
        pending.capture.reset();
    }
    return {};
}

SystemResult LogFrame(K::MessageReader<P::PointerInput> inputs, K::MessageReader<P::PickingMessage> messages,
                      K::ResMut<Log> log) {
    for (const P::PointerInput* input : inputs.Read()) log->inputs.push_back(*input);
    for (const P::PickingMessage* message : messages.Read()) log->messages.push_back(message->event);
    return {};
}

SystemResult LogChanged(K::Query<K::Read<WP::PickingInteraction>, K::Changed<WP::PickingInteraction>> changed,
                        K::ResMut<Log> log) {
    changed.ForEach([&log](const K::EntityId e, const WP::PickingInteraction& value) {
        log->changed.push_back({e, value.state});
    });
    return {};
}

template <class E>
SystemResult Observe(K::On<E> on, K::ResMut<Log> log) {
    log->observed.push_back({TypeOf<E>(), on.Target(), on.OriginalTarget()});
    if constexpr (std::is_same_v<E, P::PointerClicked>) {
        if (log.Read().stopAt && on.Target() == log.Read().stopAt) on.StopPropagation();
    }
    return {};
}

// An observer on every event of PickingEvent.
template <class... E>
void AddObservers(K::Registrar& r, std::type_identity<std::variant<E...>> /*events*/) {
    (r.Observer<E, &Observe<E>>({.name = "TestObserve" + std::string(E::kName)}), ...);
}

O::RegisterRow ModuleRow(std::string name, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = std::move(name);
    row.kind = O::UnitKind::Module;
    row.libraryOnly = false;
    row.defaultOn = true;
    row.depends = std::move(depends);
    return row;
}

// Where a test System runs in the frame schedule.
struct Place final {
    std::vector<K::SetTarget> sets = {};
    std::vector<K::OrderTarget> after = {};
    std::vector<K::OrderTarget> before = {};
};

K::SystemOptions Mounted(std::string name, std::string stage, Place place) {
    K::SystemOptions o;
    o.name = std::move(name);
    K::Mount m;
    m.schedule = std::string(O::DefaultSchedules::frame);
    m.stage = std::move(stage);
    m.sets = std::move(place.sets);
    m.before = std::move(place.before);
    m.after = std::move(place.after);
    o.mounts.push_back(std::move(m));
    return o;
}

// The author's settings file in a content root, and the test's control of its loading and its changes.
struct AuthorFile final {
    explicit AuthorFile(const std::string& name, const std::optional<std::string>& bytes)
        : content(name), executor(AssetTest::ControlledExecutor::Mode::Hold) {
        if (bytes) content.Add(std::string(kAuthor), "picking_settings", std::string(kAuthorPath), *bytes);
        content.Write();
        options.contentRoot = content.Root();
        options.executor = &executor;
        options.watch.enabled = true;
        options.watch.source = [changes = changes] {
            const std::lock_guard guard(changes->mutex);
            GYO::Engine::OS::FileWatchDrain drain;
            if (changes->paths.empty()) return drain;
            drain.changes.push_back({changes->paths.front(), GYO::Engine::OS::FileChangeKind::Changed});
            changes->paths.pop_front();
            return drain;
        };
    }
    void Change(const std::optional<std::string>& bytes) {
        const std::filesystem::path path = std::filesystem::path(content.Root()) / kAuthorPath;
        if (bytes) {
            std::ofstream(path, std::ios::binary | std::ios::trunc) << *bytes;
        } else {
            std::filesystem::remove(path);
        }
        const std::lock_guard guard(changes->mutex);
        changes->paths.emplace_back(kAuthorPath);
    }
    struct Changes final {
        std::mutex mutex;
        std::deque<std::string> paths;
    };
    WorldAssetTest::Content content;
    AssetTest::ControlledExecutor executor;
    std::shared_ptr<Changes> changes = std::make_shared<Changes>();
    GYO::Engine::WorldAsset::AssetOptions options;
};

// A Game World with world_asset, transform, camera, input and world_picking and the test's Systems; each Frame runs
// one frame. Whether the World mounts the default input mapping (PickingOptions::defaultInputMapping).
enum class Mapping : std::uint8_t { Default, AuthorOnly };

// What PickingOptionsOf (H1) and BackendMount (H2) gave the test's build.
std::optional<WP::PickingOptions> optionsSeen;
std::optional<K::Mount> mountSeen;

class PickWorld final {
public:
    // What a case left queued (one that stopped on a REQUIRE) does not reach the next case's World.
    // stage: PickingOptions::stage, none: not given (the default).
    explicit PickWorld(AuthorFile* author = nullptr, const Mapping mapping = Mapping::Default,
                       const std::optional<std::string>& stage = std::nullopt)
        : author_(author), product_(Make(author, mapping, stage)) {
        pending = {};
    }

    K::World& World() { return product_->World("Game").GetWorld(); }
    Log& Record() { return *World().ResourceMut<Log>(); }
    WP::PickingSettings& Settings() { return *World().ResourceMut<WP::PickingSettings>(); }
    WP::PickingSwitch& Switch() { return *World().ResourceMut<WP::PickingSwitch>(); }
    const WP::PickingSettingsState& State() { return *World().Resource<WP::PickingSettingsState>(); }
    const P::PickingState& Picking() { return *World().Resource<P::PickingState>(); }

    // One frame; the log holds this frame's inputs, messages, observer calls and changes.
    void Frame() {
        Log& log = Record();
        log.inputs.clear();
        log.messages.clear();
        log.observed.clear();
        log.changed.clear();
        auto ran = product_->RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
    // Frames, the jobs run before each, until done(), at most eight; whether it is.
    template <class Done>
    bool Until(Done done) {
        for (int i = 0; i < 8 && !done(); ++i) {
            if (author_ != nullptr) author_->executor.RunAll();
            Frame();
        }
        return done();
    }
    void Load() {
        (void)Until([this] { return State().Usable() || State().failure.has_value(); });
    }

private:
    static std::unique_ptr<O::Product> Make(AuthorFile* author, const Mapping mapping,
                                            const std::optional<std::string>& stage) {
        pending = Pending{};
        optionsSeen.reset();
        mountSeen.reset();
        O::RegisteredUnits units;
        units.rows.push_back(ModuleRow("world_asset"));
        units.modules.push_back({"world_asset", std::make_unique<GYO::Engine::WorldAsset::WorldAssetModule>()});
        units.rows.push_back(ModuleRow("transform"));
        units.modules.push_back({"transform", std::make_unique<T::TransformModule>()});
        units.rows.push_back(ModuleRow("camera", {"transform"}));
        units.modules.push_back({"camera", std::make_unique<C::CameraModule>()});
        units.rows.push_back(ModuleRow("input"));
        units.modules.push_back({"input", std::make_unique<I::InputModule>()});
        units.rows.push_back(ModuleRow("world_picking", {"input", "camera", "world_asset"}));
        units.modules.push_back({"world_picking", std::make_unique<WP::WorldPickingModule>()});
        O::ProductDescription description;
        description.name = "picking_world";
        O::WorldDescription game;
        game.name = "Game";
        game.units = {"world_asset", "transform", "camera", "input", "world_picking"};
        WP::PickingOptions options;
        options.defaultInputMapping = mapping == Mapping::Default;
        if (stage) options.stage = *stage;
        if (author != nullptr) {
            options.settings = std::string(kAuthor);
            description.options.Set(author->options);
        }
        // Not given when it is all the defaults (PickingOptionsOf's own then).
        if (!options.defaultInputMapping || stage || author != nullptr) game.options.Set(options);
        game.build = [](O::WorldSetup& setup) {
            K::Registrar& r = setup.Registrar();
            // The test's Systems go where world_picking's are (the options it was given, as PickingOptionsOf says).
            optionsSeen = WP::PickingOptionsOf(setup);
            mountSeen = WP::BackendMount(setup);
            const std::string stage = optionsSeen->stage;
            r.Resource<Log>({.name = "TestLog"});
            const std::string pre(O::DefaultSchedules::preUpdate);
            r.AddSystem<&WriteInput>(Mounted("TestWriteInput", pre, {.before = {I::InputSet{}}}));
            r.AddSystem<&WriteAuthorPointers>(Mounted("TestWriteAuthorPointers", stage, {.sets = {WP::PickingInputSet{}}}));
            r.AddSystem<&SetRays>(Mounted("TestSetRays", stage, {.after = {WP::PickingPostInputSet{}}, .before = {WP::PickingBackendSet{}}}));
            r.AddSystem<&Backend>(Mounted("TestBackend", stage, {.sets = {WP::PickingBackendSet{}}}));
            r.AddSystem<&Capture>(Mounted("TestCapture", stage, {.after = {WP::PickingBackendSet{}}, .before = {WP::PickingHoverSet{}}}));
            const std::string update(O::DefaultSchedules::update);
            r.AddSystem<&LogFrame>(Mounted("TestLogFrame", update, {}));
            r.AddSystem<&LogChanged>(Mounted("TestLogChanged", update, {}));
            AddObservers(r, std::type_identity<P::PickingEvent>{});
            setup.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
                world.SetResource(Log{});
                return {};
            });
        };
        description.worlds.push_back(std::move(game));
        auto built = O::Product::Build(std::move(description), std::move(units));
        REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
        if (author != nullptr) {
            const auto* registry = std::as_const((*built)->Buffer()).Find<GYO::Engine::Asset::AssetLoaderRegistry>();
            REQUIRE(registry != nullptr);
            REQUIRE(static_cast<bool>(registry->Register<WP::PickingSettingsLoader>()));
        }
        return std::move(*built);
    }

    AuthorFile* author_;
    std::unique_ptr<O::Product> product_;
};

// ---- Input helpers

void Move(const float x, const float y, const int ms) { pending.moved.push_back({.position = {x, y}, .time = At(ms)}); }
void Button(const I::MouseButton button, const I::ButtonState state, const float x, const float y, const int ms) {
    pending.buttons.push_back({.button = button, .state = state, .position = {x, y}, .time = At(ms)});
}
void Press(const float x, const float y, const int ms) { Button(I::MouseButton::Left, I::ButtonState::Pressed, x, y, ms); }
void Release(const float x, const float y, const int ms) {
    Button(I::MouseButton::Left, I::ButtonState::Released, x, y, ms);
}
void Key(const I::KeyCode key, const int ms, const bool repeat = false, const I::KeyModifiers modifiers = {}) {
    pending.keys.push_back(
        {.keyCode = key, .state = I::ButtonState::Pressed, .repeat = repeat, .character = 0, .modifiers = modifiers, .time = At(ms)});
}

using Action = P::PointerInput::Action;

const char* Name(const Action action) {
    switch (action) {
    case Action::Press: return "Press";
    case Action::Release: return "Release";
    case Action::Move: return "Move";
    case Action::Cancel: return "Cancel";
    case Action::CancelDrag: return "CancelDrag";
    case Action::Leave: return "Leave";
    }
    return "?";
}

std::string Text(const std::vector<P::PointerInput>& inputs) {
    std::ostringstream out;
    for (const P::PointerInput& input : inputs) {
        out << Name(input.action) << "(" << input.location.position.x << "," << input.location.position.y
            << ") ";
    }
    return out.str();
}

template <class E>
std::vector<E> All(const std::vector<P::PickingEvent>& events) {
    std::vector<E> out;
    for (const P::PickingEvent& event : events) {
        if (const E* e = std::get_if<E>(&event)) out.push_back(*e);
    }
    return out;
}

// A file of the engine's settings with members written over its top level (the author's).
std::string AuthorJson(std::string_view members) {
    return R"({"schema": "gyo.picking_settings", "version": 1)" + std::string(members.empty() ? "" : ", ") +
           std::string(members) + "}";
}

std::string EngineFile() {
    std::ifstream in(GYO_WORLD_PICKING_SETTINGS, std::ios::binary);
    REQUIRE(in.good());
    return std::string(std::istreambuf_iterator<char>(in), {});
}

// An input of an author's pointer (PointerId Custom 7), written in PickingInputSet the next frame.
constexpr P::PointerId kCustom{P::PointerId::Kind::Custom, 7};
void Author(const Action action, const float x, const float y, const int ms) {
    pending.author.push_back({.pointer = kCustom,
                              .location = {GYO::Engine::Camera::kMainTarget, {x, y}},
                              .action = action,
                              .button = P::PointerButton::Primary,
                              .delta = {},
                              .modifiers = {},
                              .time = At(ms)});
}

// A box from (0,0) to (100,100) on entity 10; the mouse put at (50,50) and read once.
void OverBox(PickWorld& world) {
    world.Record().boxes = {{10, 0, 0, 100, 100, 1}};
    Move(50, 50, 1);
    world.Frame();
}

// ---- Cameras (PointerRays)

constexpr K::EntityId kCamera2d = 30;
constexpr K::EntityId kCamera3d = 31;

// The main target: width x height logical pixels at scale 1, from the next frame's camera update.
void MainTarget(PickWorld& world, const int width, const int height) {
    world.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{width, height}, 1.0F});
}

// A camera with every component the camera Module would have given it; the derived ones are written by its update.
void AddCamera(PickWorld& world, const K::EntityId id, const bool is2d, const T::Transform& at, const C::Camera camera = {},
               const std::optional<C::CameraTarget> target = std::nullopt) {
    K::World& w = world.World();
    w.Insert(id, camera);
    if (is2d) {
        w.Insert(id, C::Camera2d{});
        w.Insert(id, C::Projection{C::OrthographicProjection::Default2d()});
    } else {
        w.Insert(id, C::Camera3d{});
        w.Insert(id, C::Projection{C::PerspectiveProjection{}});
    }
    w.Insert(id, target.value_or(C::kMainTarget));
    w.Insert(id, C::ComputedCamera{});
    w.Insert(id, C::CameraView{});
    w.Insert(id, at);
    w.Insert(id, T::GlobalTransform{T::ToMatrix(at)});
}

T::Transform Placed(const Vec3 translation, const float yaw = 0.0F) {
    T::Transform t;
    t.translation = translation;
    t.rotation = GYO::Engine::Math::MakeQuaternionFromAxisAngle(Vec3{0.0F, 1.0F, 0.0F}, yaw);
    return t;
}

// The ray Camera::ViewportToWorld gives at position for the camera as the World holds it now, normalized.
Ray Expected(PickWorld& world, const K::EntityId camera, const Vec2 position) {
    const C::ComputedCamera* computed = world.World().Get<C::ComputedCamera>(camera);
    const T::GlobalTransform* view = world.World().Get<T::GlobalTransform>(camera);
    REQUIRE(computed != nullptr);
    REQUIRE(view != nullptr);
    auto ray = C::ViewportToWorld(*computed, *view, position);
    REQUIRE(ray.has_value());
    return Ray{ray->origin, GYO::Engine::Math::Normalize(ray->direction)};
}

bool Near(const Vec3 a, const Vec3 b) {
    constexpr float e = 1e-5F;
    return std::abs(a.x - b.x) <= e && std::abs(a.y - b.y) <= e && std::abs(a.z - b.z) <= e;
}
bool SameRay(const Ray& a, const Ray& b) { return Near(a.origin, b.origin) && Near(a.direction, b.direction); }

// The ray the backend saw for (pointer, camera) this frame.
std::optional<Ray> SawRay(PickWorld& world, const P::PointerId pointer, const K::EntityId camera) {
    for (const WP::PointerRays::Entry& entry : world.Record().backendSawRays) {
        if (entry.pointer == pointer && entry.camera == camera) return entry.ray;
    }
    return std::nullopt;
}

// A 2D and a 3D camera on the main target (200 x 100), drawn once so that their derived values are there.
void TwoCameras(PickWorld& world) {
    MainTarget(world, 200, 100);
    AddCamera(world, kCamera2d, true, Placed({0.0F, 0.0F, 0.0F}));
    AddCamera(world, kCamera3d, false, Placed({1.0F, 2.0F, -5.0F}, 0.3F));
    world.Frame();
    for (const K::EntityId id : {kCamera2d, kCamera3d}) {
        const C::ComputedCamera* computed = world.World().Get<C::ComputedCamera>(id);
        REQUIRE(computed != nullptr);
        REQUIRE(computed->valid);
    }
}

} // namespace

// ---- 1-5: settings

TEST_CASE("world_picking: the engine's file writes every field with the values picking ran with") {
    auto patch = WP::ParsePickingSettings(EngineFile(), "engine");
    REQUIRE(patch.has_value());
    auto settings = WP::CompletePickingSettings(*patch);
    REQUIRE_MESSAGE(settings.has_value(), "[wpk-engine-file] " << (settings ? "" : settings.error().jsonPointer));
    CHECK(settings->gestures.dragThreshold == 10.0F);
    CHECK(settings->gestures.multiClickInterval == std::chrono::milliseconds(500));
    CHECK(settings->cancelDragKey == I::KeyCode::Escape);

    PickWorld world;
    CHECK(world.State().Usable());
    CHECK_FALSE(world.State().failure.has_value());
    CHECK(world.Settings().gestures.dragThreshold == 10.0F);

    // A file without one field is not whole.
    auto partial = WP::ParsePickingSettings(AuthorJson(R"("drag_threshold": 10)"), "partial");
    REQUIRE(partial.has_value());
    auto incomplete = WP::CompletePickingSettings(*partial);
    REQUIRE_FALSE_MESSAGE(incomplete.has_value(), "[wpk-complete-missing]");
    CHECK_MESSAGE(incomplete.error().jsonPointer == "/multi_click_interval", "[wpk-complete-missing]");
}

TEST_CASE("world_picking: an author's file replaces the fields it writes") {
    AuthorFile author("wpk-author", AuthorJson(R"("drag_threshold": 6, "cancel_drag_key": null)"));
    PickWorld world(&author);
    world.Load();
    REQUIRE(world.State().Usable());
    CHECK_MESSAGE(world.Settings().gestures.dragThreshold == 6.0F, "[wpk-author-applied]");
    CHECK_FALSE(world.Settings().cancelDragKey.has_value());
    CHECK_MESSAGE(world.Settings().gestures.multiClickInterval == std::chrono::milliseconds(500), "[wpk-author-keeps-engine]");
    CHECK(world.Switch().enabled);
}

TEST_CASE("world_picking: a wrong file is told with its source and field") {
    struct Case {
        std::string json;
        WP::PickingSettingsFailureCode code;
        std::string pointer;
    };
    using Code = WP::PickingSettingsFailureCode;
    const std::vector<Case> cases{
        {"{", Code::InvalidJson, ""},
        {R"({"schema": "gyo.ui_appearance", "version": 1})", Code::UnsupportedSchema, "/schema"},
        {R"({"schema": "gyo.picking_settings", "version": 2})", Code::UnsupportedVersion, "/version"},
        {AuthorJson(R"("hover_enabled": true)"), Code::ValidationFailed, "/hover_enabled"},
        // Whether picking runs and the mapping are not the file's (PickingSwitch, PickingOptions).
        {AuthorJson(R"("enabled": true)"), Code::ValidationFailed, "/enabled"},
        {AuthorJson(R"("default_input_mapping": true)"), Code::ValidationFailed, "/default_input_mapping"},
        {AuthorJson(R"("drag_threshold": -1)"), Code::ValidationFailed, "/drag_threshold"},
        {AuthorJson(R"("drag_threshold": "far")"), Code::ValidationFailed, "/drag_threshold"},
        {AuthorJson(R"("multi_click_interval": -5)"), Code::ValidationFailed, "/multi_click_interval"},
        {AuthorJson(R"("multi_click_interval": 2.5)"), Code::ValidationFailed, "/multi_click_interval"},
        {AuthorJson(R"("cancel_drag_key": "Esc")"), Code::ValidationFailed, "/cancel_drag_key"},
        {AuthorJson(R"("cancel_drag_key": 27)"), Code::ValidationFailed, "/cancel_drag_key"},
    };
    for (const Case& c : cases) {
        auto read = WP::ParsePickingSettings(c.json, "author.json");
        REQUIRE_MESSAGE(!read.has_value(), "[wpk-file-errors] " << c.json);
        CHECK_MESSAGE(read.error().code == c.code, "[wpk-file-errors] " << c.json);
        CHECK_MESSAGE(read.error().jsonPointer == c.pointer, "[wpk-file-errors] " << c.json);
        CHECK(read.error().source == "author.json");
    }
    // Key names are input's table, both ways.
    CHECK(I::KeyCodeFromName("Escape") == I::KeyCode::Escape);
    CHECK(I::KeyCodeFromName("ShiftLeft") == I::KeyCode::ShiftLeft);
    CHECK(I::KeyCodeName(I::KeyCode::F12) == "F12");
    CHECK_FALSE(I::KeyCodeFromName("escape").has_value());
}

TEST_CASE("world_picking: picking waits for the author's file; one that does not load is told, not replaced") {
    AuthorFile author("wpk-wait", AuthorJson(R"("drag_threshold": 6)"));
    PickWorld world(&author);
    world.Record().boxes = {{10, 0, 0, 100, 100, 1}};
    Move(50, 50, 1);
    world.Frame();  // the job held: not read yet
    CHECK_FALSE(world.State().Usable());
    CHECK_MESSAGE(world.Record().messages.empty(), "[wpk-wait-for-author] no event before the file is read");
    world.Load();
    REQUIRE(world.State().Usable());
    // The frame it is read picking starts, told where the mouse is (the move it did not run for).
    CHECK_MESSAGE(world.Picking().IsDirectlyHovered(10), "[wpk-ready-resync]");
    Move(60, 60, 2);
    world.Frame();
    CHECK_FALSE(world.Record().messages.empty());

    AuthorFile missing("wpk-missing", std::nullopt);
    PickWorld failed(&missing);
    failed.Record().boxes = {{10, 0, 0, 100, 100, 1}};
    failed.Load();
    CHECK_MESSAGE(!failed.State().Usable(), "[wpk-no-fallback]");
    CHECK(failed.State().failure.has_value());
    Move(50, 50, 3);
    failed.Frame();
    CHECK_MESSAGE(failed.Record().messages.empty(), "[wpk-no-fallback] no event with the engine's settings");

    AuthorFile wrong("wpk-wrong", AuthorJson(R"("drag_threshold": -1)"));
    PickWorld told(&wrong);
    told.Load();
    CHECK_FALSE(told.State().Usable());
    REQUIRE(told.State().failure.has_value());
    CHECK_MESSAGE(told.State().failure->detail.find("/drag_threshold") != std::string::npos,
                  "[wpk-no-fallback] " << told.State().failure->detail);
}

TEST_CASE("world_picking: a reload is applied; a reload that fails keeps the settings and is told") {
    AuthorFile author("wpk-reload", AuthorJson(R"("drag_threshold": 6)"));
    PickWorld world(&author);
    world.Load();
    REQUIRE(world.State().Usable());
    // world_asset sees a change by the file's time and size: each rewrite here changes the size too, so two writes in
    // one tick of the file system's clock (seen on Windows) still read as a change.
    world.Switch().enabled = false;
    author.Change(AuthorJson(R"("drag_threshold": 7.5)"));
    CHECK_MESSAGE(world.Until([&] { return world.Settings().gestures.dragThreshold == 7.5F; }), "[wpk-reload]");
    CHECK_MESSAGE(!world.Switch().enabled, "[wpk-switch-kept] a reload does not switch picking on");
    world.Switch().enabled = true;
    author.Change(std::nullopt);
    REQUIRE(world.Until([&] { return world.State().failure.has_value(); }));
    CHECK(world.State().Usable());
    CHECK_MESSAGE(world.Settings().gestures.dragThreshold == 7.5F, "[wpk-reload-failure] the settings read before");
    author.Change(AuthorJson(R"("drag_threshold": 8)"));
    CHECK(world.Until([&] { return world.Settings().gestures.dragThreshold == 8.0F; }));
    CHECK_FALSE(world.State().failure.has_value());
}

// ---- 6-13: input

TEST_CASE("world_picking: CursorMoved and the buttons map to the mouse's PointerInput") {
    PickWorld world;
    Move(10, 10, 1);
    Move(15, 12, 2);
    world.Frame();
    const std::vector<P::PointerInput>& inputs = world.Record().inputs;
    REQUIRE(inputs.size() == 2);
    CHECK(inputs[0].pointer == kMouse);
    CHECK(inputs[0].location.target == GYO::Engine::Camera::kMainTarget);
    CHECK_MESSAGE(Same(inputs[0].delta, Vec2{0, 0}), "[wpk-first-move] the first place moves by nothing");
    CHECK_MESSAGE(Same(inputs[1].delta, Vec2{5, 2}), "[wpk-move-delta]");

    Button(I::MouseButton::Left, I::ButtonState::Pressed, 15, 12, 3);
    Button(I::MouseButton::Right, I::ButtonState::Pressed, 15, 12, 4);
    Button(I::MouseButton::Middle, I::ButtonState::Released, 15, 12, 5);
    Button(I::MouseButton::Back, I::ButtonState::Pressed, 15, 12, 6);
    Button(I::MouseButton::Forward, I::ButtonState::Pressed, 15, 12, 7);
    world.Frame();
    const std::vector<P::PointerInput>& buttons = world.Record().inputs;
    REQUIRE_MESSAGE(buttons.size() == 3, "[wpk-back-forward-skipped] " << Text(buttons));
    CHECK(buttons[0].action == Action::Press);
    CHECK_MESSAGE(buttons[0].button == P::PointerButton::Primary, "[wpk-button-map]");
    CHECK_MESSAGE(buttons[1].button == P::PointerButton::Secondary, "[wpk-button-map]");
    CHECK(buttons[2].action == Action::Release);
    CHECK_MESSAGE(buttons[2].button == P::PointerButton::Middle, "[wpk-button-map]");
}

TEST_CASE("world_picking: input's Messages are merged by the time they happened") {
    PickWorld world;
    Move(10, 10, 1);
    world.Frame();
    // Sent by type (moves first), they happened interleaved; at 5 a move, a press and a leave at once.
    Move(20, 20, 2);
    Move(30, 30, 4);
    Move(40, 40, 5);
    Press(20, 20, 3);
    Press(40, 40, 5);
    pending.left.push_back({.time = At(5)});
    world.Frame();
    CHECK_MESSAGE(Text(world.Record().inputs) == "Move(20,20) Press(20,20) Move(30,30) Move(40,40) Press(40,40) Leave(40,40) ",
                  "[wpk-merge-by-time] " << Text(world.Record().inputs));
}

TEST_CASE("world_picking: the cursor leaving the window is the mouse's Leave and takes its place away") {
    PickWorld world;
    OverBox(world);
    CHECK(world.Picking().IsDirectlyHovered(10));
    pending.left.push_back({.time = At(2)});
    world.Frame();
    REQUIRE_MESSAGE(world.Record().inputs.size() == 1, "[wpk-left-leaves]");
    CHECK_MESSAGE(world.Record().inputs[0].action == Action::Leave, "[wpk-left-leaves]");
    CHECK_MESSAGE(Same(world.Record().inputs[0].location.position, Vec2{50, 50}), "[wpk-left-leaves] where it left");
    CHECK(All<P::PointerWentOut>(world.Record().messages).size() == 1);
    CHECK(All<P::PointerCancelled>(world.Record().messages).empty());
    CHECK_MESSAGE(!world.Record().backendSawMouse.has_value(), "[wpk-left-no-place] the backend sees no mouse");
    CHECK_FALSE(world.World().Resource<WP::PointerLocations>()->Of(kMouse).has_value());
    world.Frame();
    CHECK_MESSAGE(!world.Picking().IsDirectlyHovered(10), "[wpk-left-no-place] nothing hovered while it is out");
    // Out of the window there is nothing to cancel: no input, no place (not one at 0,0).
    pending.focusLost.push_back({.time = At(2)});
    Key(I::KeyCode::Escape, 2);
    world.Frame();
    CHECK_MESSAGE(world.Record().inputs.empty(), "[wpk-out-sends-nothing] " << Text(world.Record().inputs));
    CHECK_MESSAGE(!world.Record().backendSawMouse.has_value(), "[wpk-out-sends-nothing] no place");
    // A move then a leave in one frame: out.
    Move(50, 50, 3);
    pending.left.push_back({.time = At(4)});
    world.Frame();
    CHECK_MESSAGE(!world.Record().backendSawMouse.has_value(), "[wpk-left-no-place] left after the move");
    // Back on the window.
    Move(50, 50, 5);
    world.Frame();
    REQUIRE(world.Record().backendSawMouse.has_value());
    CHECK(Same(world.Record().backendSawMouse->position, Vec2{50, 50}));
    // A leave then a move in one frame: on the window, where it moved.
    pending.left.push_back({.time = At(6)});
    Move(60, 60, 7);
    world.Frame();
    REQUIRE_MESSAGE(world.Record().backendSawMouse.has_value(), "[wpk-left-no-place] back after the leave");
    CHECK(Same(world.Record().backendSawMouse->position, Vec2{60, 60}));
}

TEST_CASE("world_picking: a focus loss and dropped events cancel the mouse") {
    PickWorld world;
    OverBox(world);
    pending.focusLost.push_back({.time = At(2)});
    world.Frame();
    REQUIRE_MESSAGE(world.Record().inputs.size() == 1, "[wpk-focus-cancels]");
    CHECK_MESSAGE(world.Record().inputs[0].action == Action::Cancel, "[wpk-focus-cancels]");
    pending.dropped.push_back({.count = 3, .time = At(3)});
    world.Frame();
    REQUIRE_MESSAGE(world.Record().inputs.size() == 1, "[wpk-dropped-cancels]");
    CHECK_MESSAGE(world.Record().inputs[0].action == Action::Cancel, "[wpk-dropped-cancels]");
}

TEST_CASE("world_picking: the cancel key is the mouse's CancelDrag; not on a repeat, not with no key") {
    PickWorld world;
    OverBox(world);
    Key(I::KeyCode::Escape, 2);
    world.Frame();
    REQUIRE_MESSAGE(world.Record().inputs.size() == 1, "[wpk-cancel-key] " << Text(world.Record().inputs));
    CHECK_MESSAGE(world.Record().inputs[0].action == Action::CancelDrag, "[wpk-cancel-key]");
    CHECK_MESSAGE(world.Record().messages.empty(), "[wpk-cancel-key] no drag: no event, the hover stays");

    Press(50, 50, 3);
    Move(80, 50, 4);
    world.Frame();
    REQUIRE(All<P::DragStarted>(world.Record().messages).size() == 1);
    Key(I::KeyCode::Escape, 5, true);
    world.Frame();
    CHECK_MESSAGE(world.Record().inputs.empty(), "[wpk-cancel-not-repeat]");
    Key(I::KeyCode::Escape, 6);
    world.Frame();
    const std::vector<P::DragEnded> ended = All<P::DragEnded>(world.Record().messages);
    REQUIRE_MESSAGE(ended.size() == 1, "[wpk-cancel-key]");
    CHECK(ended[0].cancelled);
    CHECK_MESSAGE(All<P::PointerCancelled>(world.Record().messages).empty(), "[wpk-cancel-key] only the drag");
    CHECK(world.Picking().IsDirectlyHovered(10));

    // A drag that starts in the same frame as the key, before it, ends too (the frame's inputs in order).
    Release(80, 50, 7);
    Press(50, 50, 8);
    Move(80, 50, 9);
    Key(I::KeyCode::Escape, 10);
    world.Frame();
    REQUIRE(All<P::DragStarted>(world.Record().messages).size() == 1);
    CHECK_MESSAGE(All<P::DragEnded>(world.Record().messages).size() == 1, "[wpk-cancel-same-frame]");

    world.Settings().cancelDragKey.reset();
    Release(80, 50, 11);
    world.Frame();
    Key(I::KeyCode::Escape, 12);
    world.Frame();
    CHECK_MESSAGE(world.Record().inputs.empty(), "[wpk-cancel-null-key]");
}

TEST_CASE("world_picking: the modifiers are those of the last key event") {
    PickWorld world;
    OverBox(world);
    I::KeyModifiers shift;
    shift.Add(I::KeyModifier::Shift);
    Key(I::KeyCode::ShiftLeft, 2, false, shift);
    Press(50, 50, 3);
    Move(80, 50, 4);
    world.Frame();
    const std::vector<P::DragStarted> started = All<P::DragStarted>(world.Record().messages);
    REQUIRE(started.size() == 1);
    CHECK_MESSAGE(started[0].modifiers.Has(I::KeyModifier::Shift), "[wpk-modifiers]");
    pending.focusLost.push_back({.time = At(5)});
    Move(60, 50, 6);
    world.Frame();
    REQUIRE_FALSE(world.Record().inputs.empty());
    CHECK_MESSAGE(world.Record().inputs.back().modifiers == I::KeyModifiers{}, "[wpk-modifiers] cleared by a focus loss");
}

TEST_CASE("world_picking: with the default mapping off only the author's pointers move") {
    PickWorld world(nullptr, Mapping::AuthorOnly);
    world.Record().boxes = {{10, 0, 0, 100, 100, 1}};
    Move(50, 50, 1);
    world.Frame();
    CHECK_MESSAGE(world.Record().inputs.empty(), "[wpk-mapping-off]");
    const P::PointerId custom{P::PointerId::Kind::Custom, 7};
    pending.author.push_back({.pointer = custom,
                              .location = {GYO::Engine::Camera::kMainTarget, {50, 50}},
                              .action = Action::Move,
                              .button = P::PointerButton::Primary,
                              .delta = {},
                              .modifiers = {},
                              .time = At(2)});
    world.Frame();
    const std::vector<P::PointerWentOver> over = All<P::PointerWentOver>(world.Record().messages);
    REQUIRE(over.size() == 1);
    CHECK(over[0].pointer == custom);
    CHECK(over[0].target == 10);
}

TEST_CASE("world_picking: a backend reads this frame's place") {
    PickWorld world;
    Move(30, 40, 1);
    world.Frame();
    REQUIRE(world.Record().backendSawMouse.has_value());
    CHECK_MESSAGE(Same(world.Record().backendSawMouse->position, Vec2{30, 40}), "[wpk-backend-same-frame]");
}

// ---- 14-19: events

TEST_CASE("world_picking: events go up ChildOf from their target; Entered and Left do not") {
    PickWorld world;
    // A relationship holds only when its target is alive (Kernel DI-KS 31): the parents first.
    world.World().Insert(12, P::Pickable{});
    world.World().Insert(11, K::ChildOf{12});
    world.World().Insert(10, K::ChildOf{11});
    OverBox(world);
    int entered = 0;
    for (const Observed& o : world.Record().observed) {
        if (o.type != TypeOf<P::PointerEntered>()) continue;
        ++entered;
        CHECK_MESSAGE(o.hop == o.original, "[wpk-entered-not-propagated]");
    }
    CHECK(entered == 3);  // 10 and its ancestors 11 and 12, each its own
    Press(50, 50, 2);
    Release(50, 50, 3);
    world.Frame();
    std::vector<K::EntityId> hops;
    for (const Observed& o : world.Record().observed) {
        if (o.type == TypeOf<P::PointerClicked>()) {
            hops.push_back(*o.hop);
            CHECK(o.original == K::EntityId{10});
        }
    }
    CHECK_MESSAGE((hops == std::vector<K::EntityId>{10, 11, 12}), "[wpk-trigger-propagates]");

    world.Record().stopAt = 11;
    Press(50, 50, 4);
    Release(50, 50, 5);
    world.Frame();
    hops.clear();
    for (const Observed& o : world.Record().observed) {
        if (o.type == TypeOf<P::PointerClicked>()) hops.push_back(*o.hop);
    }
    CHECK(hops == std::vector<K::EntityId>{10, 11});
}

TEST_CASE("world_picking: the observers and the Message see the same events in the same order") {
    PickWorld world;
    world.Record().boxes = {{10, 0, 0, 50, 100, 1}, {20, 50, 0, 100, 100, 1}};
    std::vector<std::pair<std::size_t, K::EntityId>> observed;
    std::vector<std::pair<std::size_t, K::EntityId>> written;
    std::size_t dropped = 0;
    const auto frame = [&] {
        world.Frame();
        for (const Observed& o : world.Record().observed) {
            if (o.hop == o.original) observed.push_back({o.type, *o.original});
        }
        for (const P::PickingEvent& event : world.Record().messages) {
            written.push_back({event.index(), std::visit([](const auto& e) { return e.target; }, event)});
        }
        dropped += All<P::Dropped>(world.Record().messages).size();
    };
    // A press on 10, a drag over 20, a drop there: every kind of event but Cancel.
    Move(25, 50, 1);
    frame();
    Press(25, 50, 2);
    frame();
    Move(75, 50, 3);
    frame();
    Move(76, 50, 4);
    frame();
    Release(76, 50, 5);
    frame();
    CHECK(dropped == 1);
    CHECK_MESSAGE(observed == written, "[wpk-two-roads-one-order]");
}

TEST_CASE("world_picking: Pickable and ChildOf reach StepPicking through the World") {
    PickWorld world;
    world.World().Insert(11, P::Pickable{.blocksLower = true, .hoverable = false});
    world.World().Insert(10, K::ChildOf{11});
    world.Record().boxes = {{10, 0, 0, 100, 100, 1}, {11, 0, 0, 100, 100, 2}};
    Move(50, 50, 1);
    world.Frame();
    const std::vector<P::PointerWentOver> over = All<P::PointerWentOver>(world.Record().messages);
    REQUIRE(over.size() == 1);
    CHECK_MESSAGE(over[0].target == 10, "[wpk-pickable-query] the unhoverable entity is not hovered");
    CHECK_MESSAGE((over[0].path == std::vector<K::EntityId>{11}), "[wpk-childof-query]");
}

TEST_CASE("world_picking: PickingInteraction on the entities that carry it, written when it changes") {
    using State = WP::PickingInteraction::State;
    PickWorld world;
    world.World().Insert(10, WP::PickingInteraction{});
    world.Record().boxes = {{10, 0, 0, 100, 100, 1}, {20, 100, 0, 200, 100, 1}};
    const auto state = [&world] { return world.World().Get<WP::PickingInteraction>(10)->state; };
    world.Frame();  // the insertion's change seen
    Move(50, 50, 1);
    world.Frame();
    CHECK(state() == State::Hovered);
    CHECK_MESSAGE(world.World().Get<WP::PickingInteraction>(20) == nullptr, "[wpk-interaction-not-inserted]");
    Move(51, 50, 2);
    world.Frame();
    CHECK_MESSAGE(world.Record().changed.empty(), "[wpk-interaction-written-on-change]");
    Press(51, 50, 3);
    world.Frame();
    CHECK(state() == State::Pressed);
    Move(150, 50, 4);
    world.Frame();
    CHECK_MESSAGE(state() == State::Pressed, "[wpk-interaction-pressed-held] held and moved off");
    Release(150, 50, 5);
    world.Frame();
    CHECK(state() == State::None);
    Press(150, 50, 6);
    world.Frame();
    Move(50, 50, 7);
    world.Frame();
    CHECK_MESSAGE(state() == State::Hovered, "[wpk-interaction-pressed-held] pressed elsewhere, moved on");
}

TEST_CASE("world_picking: inputs while picking is off are not sent when it is on again") {
    PickWorld world;
    OverBox(world);
    // The author's pointer over the box before picking goes off, so a press of it would reach the box.
    Author(Action::Move, 50, 50, 1);
    world.Frame();
    REQUIRE(world.Picking().IsDirectlyHovered(10));
    world.Switch().enabled = false;
    world.Frame();
    // While off the default mapping writes nothing; an author's pointer still writes, and that input is dropped.
    Author(Action::Press, 50, 50, 2);
    Press(50, 50, 2);
    world.Frame();
    CHECK(world.Record().messages.empty());
    world.Switch().enabled = true;
    world.Frame();
    CHECK_MESSAGE(All<P::PointerPressed>(world.Record().messages).empty(), "[wpk-off-drops]");
    CHECK_FALSE(world.Picking().IsPressed(10));
}

TEST_CASE("world_picking: the frame picking goes off cancels every pointer; nothing stays pressed or hovered") {
    using State = WP::PickingInteraction::State;
    PickWorld world;
    world.World().Insert(10, WP::PickingInteraction{});
    OverBox(world);
    Author(Action::Move, 20, 20, 1);
    world.Frame();
    REQUIRE(world.Picking().LocationOf(kCustom).has_value());
    Press(50, 50, 2);
    Move(80, 50, 3);
    world.Frame();
    REQUIRE(All<P::DragStarted>(world.Record().messages).size() == 1);
    world.Switch().enabled = false;
    world.Frame();
    const std::vector<P::PickingEvent>& messages = world.Record().messages;
    CHECK_MESSAGE(All<P::DragEnded>(messages).size() == 1, "[wpk-off-cancels]");
    // The mouse and the author's pointer, each over the box.
    CHECK_MESSAGE(All<P::PointerCancelled>(messages).size() == 2, "[wpk-off-cancels]");
    CHECK_MESSAGE(All<P::PointerWentOut>(messages).size() == 2, "[wpk-off-cancels]");
    CHECK_FALSE(world.Picking().IsPressed(10));
    CHECK_FALSE(world.Picking().IsDirectlyHovered(10));
    CHECK_MESSAGE(world.World().Get<WP::PickingInteraction>(10)->state == State::None, "[wpk-off-cancels]");
    // Off: the release is dropped, and nothing is sent the frames after.
    Release(80, 50, 4);
    world.Frame();
    CHECK(world.Record().messages.empty());
}

TEST_CASE("world_picking: the frame picking is on again it is told where the mouse is, or that it left") {
    PickWorld world;
    world.Record().boxes = {{10, 0, 0, 50, 100, 1}, {20, 50, 0, 100, 100, 1}};
    Move(25, 50, 1);
    world.Frame();
    world.Switch().enabled = false;
    world.Frame();
    Move(75, 50, 2);
    world.Frame();
    world.Switch().enabled = true;
    world.Frame();
    REQUIRE_MESSAGE(world.Record().inputs.size() == 1, "[wpk-on-resync] " << Text(world.Record().inputs));
    CHECK(world.Record().inputs[0].action == Action::Move);
    CHECK_MESSAGE(Same(world.Record().inputs[0].location.position, Vec2{75, 50}), "[wpk-on-resync] where it is now");
    CHECK(Same(world.Record().inputs[0].delta, Vec2{0, 0}));
    CHECK_MESSAGE(world.Picking().IsDirectlyHovered(20), "[wpk-on-resync] hovered where it is now");

    // Off, the cursor leaves, on again: a Leave, and the mouse is nowhere.
    world.Switch().enabled = false;
    world.Frame();
    pending.left.push_back({.time = At(3)});
    world.Frame();
    world.Switch().enabled = true;
    world.Frame();
    REQUIRE_MESSAGE(world.Record().inputs.size() == 1, "[wpk-on-left-meanwhile] " << Text(world.Record().inputs));
    CHECK(world.Record().inputs[0].action == Action::Leave);
    CHECK_MESSAGE(!world.Record().backendSawMouse.has_value(), "[wpk-on-left-meanwhile]");
    CHECK_FALSE(world.Picking().LocationOf(kMouse).has_value());
}

TEST_CASE("world_picking: while picking is off the pointers' places stay those picking holds") {
    PickWorld world;
    OverBox(world);
    Author(Action::Move, 20, 20, 1);
    world.Frame();
    world.Switch().enabled = false;
    world.Frame();
    // While off: the author's pointer leaves, and moves are written; neither reaches the places nor picking.
    Author(Action::Leave, 20, 20, 2);
    world.Frame();
    const WP::PointerLocations& places = *world.World().Resource<WP::PointerLocations>();
    CHECK_MESSAGE(places.Of(kCustom).has_value(), "[wpk-off-places-kept] a Leave while off");
    CHECK(world.Picking().LocationOf(kCustom).has_value());
    Author(Action::Move, 70, 70, 3);
    world.Frame();
    REQUIRE(places.Of(kCustom).has_value());
    CHECK_MESSAGE(Same(places.Of(kCustom)->position, Vec2{20, 20}), "[wpk-off-places-kept] a Move while off");
}

TEST_CASE("world_picking: an author's System before PickingHoverSet captures the pointer") {
    PickWorld world;
    world.Record().boxes = {{10, 0, 0, 50, 100, 1}, {20, 50, 0, 100, 100, 1}};
    Move(25, 50, 1);
    world.Frame();
    pending.capture = 10;
    Move(75, 50, 2);
    world.Frame();
    CHECK_MESSAGE(world.Picking().IsDirectlyHovered(10), "[wpk-capture]");
    CHECK_FALSE(world.Picking().IsDirectlyHovered(20));
}

// ---- PointerRays (picking P5/P6 declaration, section 4.1) and the backends' mount (section 4.2)

TEST_CASE("world_picking: PointerRays holds this frame's ray of each camera the mouse is on, as ViewportToWorld's") {
    PickWorld world;
    TwoCameras(world);
    Move(50, 40, 1);
    world.Frame();
    const std::optional<Ray> flat = SawRay(world, kMouse, kCamera2d);
    const std::optional<Ray> deep = SawRay(world, kMouse, kCamera3d);
    REQUIRE_MESSAGE(flat.has_value(), "[wpk-rays-same-frame]");
    REQUIRE_MESSAGE(deep.has_value(), "[wpk-rays-same-frame]");
    CHECK(world.Record().backendSawRays.size() == 2);
    CHECK_MESSAGE(SameRay(*flat, Expected(world, kCamera2d, {50, 40})), "[wpk-rays-viewport-to-world]");
    CHECK_MESSAGE(SameRay(*deep, Expected(world, kCamera3d, {50, 40})), "[wpk-rays-viewport-to-world]");
    // R7: normalized (ViewportToWorld's direction is from the near to the far plane), that length kept.
    CHECK_MESSAGE(std::abs(GYO::Engine::Math::Length(deep->direction) - 1.0F) <= 1e-5F, "[wpk-rays-normalized]");
    CHECK_MESSAGE(std::abs(GYO::Engine::Math::Length(flat->direction) - 1.0F) <= 1e-5F, "[wpk-rays-normalized]");
    for (const WP::PointerRays::Entry& entry : world.Record().backendSawRays) {
        const C::ComputedCamera* computed = world.World().Get<C::ComputedCamera>(entry.camera);
        const T::GlobalTransform* view = world.World().Get<T::GlobalTransform>(entry.camera);
        auto ray = C::ViewportToWorld(*computed, *view, Vec2{50, 40});
        REQUIRE(ray.has_value());
        CHECK_MESSAGE(entry.length == doctest::Approx(GYO::Engine::Math::Length(ray->direction)), "[wpk-rays-length]");
    }
    // The 2D camera's: from z 1000 to z -1000.
    CHECK(world.Record().backendSawRays.front().length == doctest::Approx(2000.0F));
}

TEST_CASE("world_picking: a pointer outside a camera's viewport has no ray of it; right and bottom edges out") {
    PickWorld world;
    TwoCameras(world);
    Move(199.5F, 99.5F, 1);
    world.Frame();
    CHECK(world.Record().backendSawRays.size() == 2);
    Move(200, 50, 2);
    world.Frame();
    CHECK_MESSAGE(world.Record().backendSawRays.empty(), "[wpk-rays-closed-right] [wpk-rays-not-cleared]");
    Move(50, 100, 3);
    world.Frame();
    CHECK_MESSAGE(world.Record().backendSawRays.empty(), "[wpk-rays-closed-right]");
    Move(-1, 50, 4);
    world.Frame();
    CHECK_MESSAGE(world.Record().backendSawRays.empty(), "[wpk-rays-outside-viewport]");
    Move(0, 0, 5);
    world.Frame();
    CHECK_MESSAGE(world.Record().backendSawRays.size() == 2, "[wpk-rays-open-left] left and top edges in");
    // A camera's own viewport: the left half of the target.
    C::Camera half;
    half.viewport = C::Viewport{{0, 0}, {100, 100}};
    AddCamera(world, 40, false, Placed({0, 0, 0}), half);
    world.Frame();
    Move(150, 50, 6);
    world.Frame();
    CHECK_FALSE_MESSAGE(SawRay(world, kMouse, 40).has_value(), "[wpk-rays-outside-viewport]");
    CHECK(SawRay(world, kMouse, kCamera3d).has_value());
}

TEST_CASE("world_picking: the viewport is in logical pixels: physical ones over the scale factor") {
    PickWorld world;
    // 400 x 200 physical pixels at scale 2: 200 x 100 logical ones.
    world.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{400, 200}, 2.0F});
    AddCamera(world, kCamera3d, false, Placed({0.0F, 0.0F, 0.0F}));
    world.Frame();
    Move(150, 50, 1);
    world.Frame();
    CHECK(SawRay(world, kMouse, kCamera3d).has_value());
    Move(250, 50, 2);
    world.Frame();
    CHECK_FALSE_MESSAGE(SawRay(world, kMouse, kCamera3d).has_value(), "[wpk-rays-logical-pixels]");
}

TEST_CASE("world_picking: no ray of a camera that is inactive, not valid, or on another target") {
    PickWorld world;
    MainTarget(world, 200, 100);
    world.World().ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{5}, C::TargetSize{{200, 100}, 1.0F});
    C::Camera inactive;
    inactive.active = false;
    AddCamera(world, 41, false, Placed({0, 0, 0}), inactive);
    AddCamera(world, 42, false, Placed({0, 0, 0}), {}, C::CameraTarget{5});
    C::Camera empty;
    empty.viewport = C::Viewport{{0, 0}, {0, 0}};
    AddCamera(world, 43, false, Placed({0, 0, 0}), empty);
    AddCamera(world, 44, false, Placed({0, 0, 0}));
    world.Frame();
    Move(50, 40, 1);
    world.Frame();
    CHECK_FALSE_MESSAGE(SawRay(world, kMouse, 41).has_value(), "[wpk-rays-inactive-camera]");
    CHECK_FALSE_MESSAGE(SawRay(world, kMouse, 42).has_value(), "[wpk-rays-wrong-target]");
    CHECK_FALSE(SawRay(world, kMouse, 43).has_value());
    CHECK(SawRay(world, kMouse, 44).has_value());
    CHECK(world.Record().backendSawRays.size() == 1);
}

TEST_CASE("world_picking: a pointer that left has no ray") {
    PickWorld world;
    TwoCameras(world);
    Move(50, 40, 1);
    world.Frame();
    REQUIRE(world.Record().backendSawRays.size() == 2);
    pending.left.push_back({.time = At(2)});
    world.Frame();
    CHECK_MESSAGE(world.Record().backendSawRays.empty(), "[wpk-rays-not-cleared]");
}

TEST_CASE("world_picking: an author's ray set after PickingPostInputSet reaches the backends that frame") {
    PickWorld world;
    TwoCameras(world);
    // Its direction is normalized when set.
    pending.rays.push_back({kCustom, 99, Ray{{3, 4, 5}, {0, 0, 4}}, 50.0F});
    world.Frame();
    const std::optional<Ray> seen = SawRay(world, kCustom, 99);
    REQUIRE(seen.has_value());
    CHECK_MESSAGE(SameRay(*seen, Ray{{3, 4, 5}, {0, 0, 1}}), "[wpk-rays-set-normalized]");
    CHECK(world.Record().backendSawRays.back().length == 50.0F);
    world.Frame();
    CHECK_FALSE_MESSAGE(SawRay(world, kCustom, 99).has_value(), "[wpk-rays-not-cleared] made again each frame");
}

TEST_CASE("world_picking: the rays are those of the cameras as last drawn") {
    PickWorld world;
    TwoCameras(world);
    Move(50, 40, 1);
    world.Frame();
    // The camera moves before this frame: its GlobalTransform is written after picking, so this frame's ray is the
    // one of where it was drawn, the next frame's the one of where it is.
    const Ray drawn = Expected(world, kCamera3d, {60, 40});
    *world.World().GetMut<T::Transform>(kCamera3d) = Placed({4.0F, 0.0F, 2.0F}, -0.7F);
    Move(60, 40, 2);
    world.Frame();
    REQUIRE(SawRay(world, kMouse, kCamera3d).has_value());
    CHECK(SameRay(*SawRay(world, kMouse, kCamera3d), drawn));
    world.Frame();
    REQUIRE(SawRay(world, kMouse, kCamera3d).has_value());
    CHECK(SameRay(*SawRay(world, kMouse, kCamera3d), Expected(world, kCamera3d, {60, 40})));
    CHECK_FALSE(SameRay(drawn, Expected(world, kCamera3d, {60, 40})));
}

TEST_CASE("world_picking: while picking is off there are no rays") {
    PickWorld world;
    TwoCameras(world);
    Move(50, 40, 1);
    world.Frame();
    REQUIRE(SawRay(world, kMouse, kCamera3d).has_value());
    world.Switch().enabled = false;
    *world.World().GetMut<T::Transform>(kCamera3d) = Placed({4.0F, 0.0F, 2.0F}, -0.7F);
    world.Frame();
    CHECK_MESSAGE(world.Record().backendSawRays.empty(), "[wpk-rays-while-off] the frame it stops");
    world.Frame();
    CHECK_MESSAGE(world.Record().backendSawRays.empty(), "[wpk-rays-while-off]");
    world.Switch().enabled = true;
    world.Frame();
    REQUIRE(SawRay(world, kMouse, kCamera3d).has_value());
    CHECK(SameRay(*SawRay(world, kMouse, kCamera3d), Expected(world, kCamera3d, {50, 40})));
}

TEST_CASE("world_picking: PickingOptionsOf is the options given, or the defaults") {
    {
        PickWorld world;
        REQUIRE(optionsSeen.has_value());
        CHECK(optionsSeen->schedule == std::string(O::DefaultSchedules::frame));
        CHECK(optionsSeen->stage == std::string(O::DefaultSchedules::preUpdate));
        CHECK(optionsSeen->defaultInputMapping);
    }
    PickWorld world(nullptr, Mapping::AuthorOnly, std::string(O::DefaultSchedules::update));
    REQUIRE(optionsSeen.has_value());
    CHECK_MESSAGE(optionsSeen->stage == std::string(O::DefaultSchedules::update), "[wpk-options-of] the given options");
    CHECK_FALSE_MESSAGE(optionsSeen->defaultInputMapping, "[wpk-options-of] the given options");
}

TEST_CASE("world_picking: BackendMount puts a backend in PickingBackendSet on the options' stage") {
    {
        PickWorld world;
        REQUIRE(mountSeen.has_value());
        CHECK(mountSeen->stage == std::string(O::DefaultSchedules::preUpdate));
    }
    PickWorld world(nullptr, Mapping::AuthorOnly, std::string(O::DefaultSchedules::update));
    REQUIRE(mountSeen.has_value());
    CHECK_MESSAGE(mountSeen->schedule == std::string(O::DefaultSchedules::frame), "[wpk-backend-mount-options]");
    CHECK_MESSAGE(mountSeen->stage == std::string(O::DefaultSchedules::update), "[wpk-backend-mount-options]");
    CHECK(mountSeen->sets == std::vector<K::SetTarget>{WP::PickingBackendSet{}});
    CHECK(mountSeen->before.empty());
    CHECK(mountSeen->after.empty());
    Author(Action::Move, 30, 40, 1);
    world.Frame();
    const std::vector<WP::PointerLocations::Entry>& places = world.Record().backendSawPlaces;
    REQUIRE_MESSAGE(places.size() == 1, "[wpk-backend-mount-options]");
    CHECK(places[0].first == kCustom);
    CHECK_MESSAGE(Same(places[0].second.position, Vec2{30, 40}), "[wpk-backend-mount-options]");
}
