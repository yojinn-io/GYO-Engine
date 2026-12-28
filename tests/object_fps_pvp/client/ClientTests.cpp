// The Client (client/ClientWorld.hpp) without a window or a GPU: its Sim World (the client World), its Frame World
// with the Client's Systems (both on the test's thread here: the frame runs Sim, then Frame), its Render World without sdl_gpu (what it would draw is read at the Submit stage), a Match and a second plain Client
// over memory links, the content read from assets/object_fps_pvp through the asset Module. The input and window
// Messages are written by a test System where sdl_window writes them.
#include <doctest/doctest.h>

#include "../world/ChestTestSupport.hpp"
#include "../world/PortalRoomSupport.hpp"
#include "../world/WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/client/Console.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/RoundTexts.hpp"
#include "object_fps_pvp/client/Departure.hpp"
#include "object_fps_pvp/data/ArenaMap.hpp"
#include "object_fps_pvp/match/AdmissionRefusal.hpp"
#include "object_fps_pvp/client/Gateway.hpp"
#include "object_fps_pvp/client/InventoryView.hpp"
#include "object_fps_pvp/client/LocalFiles.hpp"
#include "object_fps_pvp/client/OverlayLines.hpp"
#include "object_fps_pvp/client/Overhead.hpp"
#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/NetChannels.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/Targets.hpp"
#include "object_fps_pvp/world/WearItems.hpp"

#include "gyo_test/LoopbackListener.hpp"
#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/client/Stash.hpp"
#include "object_fps_pvp/present/HitFeedback.hpp"
#include "object_fps_pvp/present/Skies.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"

#include "engine/asset/AssetStore.hpp"
#include "engine/asset/Catalog.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/audio/Clip.hpp"
#include "engine/model/FbxLoader.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/base/Log.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/boot_logo/BootLogoModule.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/image/Ktx2Loader.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/model/Animation.hpp"
#include "engine/net/NetService.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Shapes.hpp"
#include "engine/picking/PickingState.hpp"
#include "engine/asset/AssetId.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/ui/UiText.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/window/WindowModule.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/Presentation.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/threads/WorkerPool.hpp"
#include "engine/timeline/Timeline.hpp"
#include "engine/world_timeline/TimelinePlayer.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/window/Window.hpp"
#include "engine/world_asset/WorkerPoolExecutor.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <map>
#include <span>
#include <iterator>
#include <latch>
#include <limits>
#include <mutex>
#include <numbers>
#include <optional>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>
#include <random>
#include <chrono>
#include <set>
#include <tuple>
#include <thread>
#include <variant>

using namespace object_fps_pvp::test;
namespace PC = object_fps_pvp::client;
namespace I = GYO::Engine::Input;
namespace W = GYO::Engine::Window;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace WA = GYO::Engine::WorldAsset;
namespace sim = object_fps_pvp::sim;

namespace BL = GYO::Engine::BootLogo;
namespace PO = GYO::Engine::PerformanceOverlay;

namespace {

// The start screen's tests turn these on for the Setup they make (the others run without the boot logo and with the
// content given): the boot logo's options, and the content's load (the start screen runs it; none: given).
std::optional<BL::BootLogoOptions> setupBootLogo;
std::function<PC::ClientContent::Loaded()> setupLoad;
// A test's change to the presentation the Setup loads (none: as shipped).
std::function<void(PC::PresentationContent&)> setupPresentation;
// Where the Setup's assets are read from (none: the shipped content root).
std::optional<std::string> setupContentRoot;
// Where the Setup's asset jobs run (none: on its asset threads).
GYO::Engine::Asset::AssetExecutor* setupAssetJobs = nullptr;
// What a test adds to the Product after the game's own configure (none: nothing).
std::function<void(O::ProductSetup&)> setupConfigure;

// The shipped map an arena plays, read from its files (its catalog id names maps/<name>/), as the asset store reads it.
object_fps_pvp::data::ArenaMap ShippedMapOf(const object_fps_pvp::sim::ArenaContent& arena) {
    const std::string prefix = "object_fps_pvp.map.";
    REQUIRE(arena.map.rfind(prefix, 0) == 0);
    const std::string dir = std::string(PVP_CONTENT_ROOT) + "/maps/" + arena.map.substr(prefix.size()) + "/";
    const auto read = [](const std::string& path) -> std::optional<std::string> {
        std::ifstream in(path, std::ios::binary);
        if (!in) return std::nullopt;
        std::ostringstream text;
        text << in.rdbuf();
        return text.str();
    };
    std::string error;
    auto index = read(dir + "map.json");
    REQUIRE(index.has_value());
    auto map = object_fps_pvp::data::ReadArenaMap(
        *index, [&](const std::string& file, std::string&) { return read(dir + file); }, error);
    REQUIRE_MESSAGE(map.has_value(), error);
    return std::move(*map);
}

// Whether a Mesh3d's picture is the map's palette (the Frame World makes its own copy: compared by its pixels).
bool ShowsPalette(const R::Mesh3d& mesh, const object_fps_pvp::data::ArenaMap& map) {
    const auto* image = std::get_if<std::shared_ptr<const GYO::Engine::Image::ImageData>>(&mesh.image);
    if (image == nullptr || *image == nullptr) return false;
    const auto expected = GYO::Engine::VoxelMap::ExpandVoxelPalette(map.index);
    const auto pixels = (*image)->Pixels();
    return (*image)->Width() == expected.width && std::equal(pixels.begin(), pixels.end(), expected.pixels.begin(), expected.pixels.end());
}

// What the next frame's writer sends, as sdl_window would.
struct Pending final {
    static constexpr bool kInSummary = false;
    std::vector<I::KeyboardInput> keys;
    std::vector<I::MouseButtonInput> buttons;
    std::vector<I::CursorMoved> moves;
    std::vector<I::MouseMotion> motions;
    std::vector<W::WindowFocused> focus;
    std::vector<W::WindowResized> sizes;
    std::vector<I::TextComposition> compositions;
    std::vector<I::TextCommitted> committed;
};

K::SystemResult WriteEvents(K::ResMut<Pending> pending, K::MessageWriter<I::KeyboardInput> keys,
                            K::MessageWriter<I::MouseButtonInput> buttons, K::MessageWriter<I::CursorMoved> moves,
                            K::MessageWriter<I::MouseMotion> motions, K::MessageWriter<W::WindowFocused> focus,
                            K::MessageWriter<W::WindowResized> sizes, K::MessageWriter<I::TextComposition> compositions,
                            K::MessageWriter<I::TextCommitted> committed) {
    Pending& p = pending.Get();
    for (auto& m : p.keys) keys.Send(m);
    for (auto& m : p.buttons) buttons.Send(m);
    for (auto& m : p.moves) moves.Send(m);
    for (auto& m : p.motions) motions.Send(m);
    for (auto& m : p.focus) focus.Send(m);
    for (auto& m : p.sizes) sizes.Send(m);
    for (auto& m : p.compositions) compositions.Send(m);
    for (auto& m : p.committed) committed.Send(m);
    p = {};
    return {};
}

// The last frame's picture as the Render World held it at its Submit stage.
struct Picture final {
    std::size_t passes3d = 0;
    std::size_t draws3d = 0;
    std::size_t passes2d = 0;
    std::size_t draws2d = 0;
    // The passes that clear their target's colour or draw, in order: "2" or "3", with "c" when it clears.
    std::string order;
};
Picture lastPicture;
K::SystemResult KeepPicture(K::Res<R::RenderCommands> commands) {
    Picture p;
    for (const R::RenderPass& pass : commands->passes) {
        if (const auto* p3 = std::get_if<R::Pass3D>(&pass)) {
            ++p.passes3d;
            p.draws3d += p3->draws.size();
            if (!p3->draws.empty()) p.order += "3";
        } else if (const auto* p2 = std::get_if<R::Pass2D>(&pass)) {
            ++p.passes2d;
            p.draws2d += p2->draws.size();
            if (p2->clear || !p2->draws.empty()) p.order += p2->clear ? "2c" : "2";
        }
    }
    lastPicture = p;
    return {};
}

std::shared_ptr<PW::Seats> SeatsOf(const std::uint32_t capacity) {
    return std::make_shared<PW::Seats>(capacity);
}

I::KeyboardInput Key(I::KeyCode code, I::ButtonState state = I::ButtonState::Pressed);

// The game connected to the Match over the memory link.
PC::ScreenChange GameScreen() {
    return PC::ScreenChange{.screen = PC::Screen::MultiGame, .connect = N::NetConnectTarget{N::MemoryLink::EndpointA(), 1, {}}};
}

// Whether the World has a value of Resource T (an empty screen's World may not even register T).
template <class T>
bool HasResource(const K::World& world) {
    return world.Types().ResourceIdOf<T>().has_value() && world.Resource<T>() != nullptr;
}

// Every order a Product's Worlds write that found no target ("World: subject before|after|in target", joined by "; "; Kernel
// FrozenRegistry::UnresolvedOrders).
std::string UnresolvedOrders(O::Product& product) {
    std::string out;
    for (const std::string_view name : {"Sim", "Solo", "Frame", "Render", "Game"}) {
        if (!product.HasWorld(name)) continue;
        for (const K::UnresolvedOrder& order : product.World(name).GetWorld().Types().UnresolvedOrders()) {
            const char* relation = order.relation == K::OrderRelation::Before ? " before "
                                   : order.relation == K::OrderRelation::After ? " after "
                                                                               : " in ";
            out += (out.empty() ? "" : "; ") + std::string(name) + ": " + order.subject + relation + order.target;
        }
    }
    return out;
}

// Every World of a Product whose summary is an error ("World: detail", joined by "; "; Kernel World::Summary, DI-KS 27).
std::string SummaryErrors(O::Product& product) {
    std::string out;
    for (const std::string_view name : {"Sim", "Solo", "Frame", "Render", "Game"}) {
        if (!product.HasWorld(name)) continue;
        auto summary = product.World(name).GetWorld().Summary();
        if (!summary) out += (out.empty() ? "" : "; ") + std::string(name) + ": " + summary.error().detail;
    }
    return out;
}

struct TempDirectory final {
    std::filesystem::path path;
    TempDirectory() {
        std::random_device device;
        path = std::filesystem::temp_directory_path() / ("gyo-pvp-solo-" + std::to_string(device()));
        std::filesystem::remove_all(path);
    }
    ~TempDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
    [[nodiscard]] std::string Utf8() const { return path.generic_string(); }
};

std::string FileText(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// A content root of the test's own, a copy of the shipped one to add to: the Client's assets are read from it while this
// lives.
struct TestContentRoot {
    TempDirectory root;
    TestContentRoot() {
        std::filesystem::copy(PVP_CONTENT_ROOT, root.path, std::filesystem::copy_options::recursive);
        setupContentRoot = root.Utf8();
    }
    ~TestContentRoot() { setupContentRoot.reset(); }
    TestContentRoot(const TestContentRoot&) = delete;
    TestContentRoot& operator=(const TestContentRoot&) = delete;
    // An entry put first in its catalog (a JSON object).
    void Catalog(const std::string& entry) const {
        std::string catalog = FileText((root.path / "asset_catalog.json").string());
        const std::string assets = "\"assets\": [";
        const std::size_t entries = catalog.find(assets);
        REQUIRE(entries != std::string::npos);
        catalog.insert(entries + assets.size(), entry + ", ");
        Write("asset_catalog.json", catalog);
    }
    void Write(const std::string& path, const std::string& text) const {
        std::filesystem::create_directories((root.path / path).parent_path());
        std::ofstream out(root.path / path, std::ios::binary);
        out << text;
    }
};

// The lines of the log that start so (without that start) while it lives; one at a time.
struct LogNotes {
    static inline std::mutex mutex;
    static inline std::string start;
    static inline std::vector<std::string> lines;
    GYO::Engine::Base::LogHandler before;
    explicit LogNotes(std::string startsWith) {
        {
            const std::lock_guard lock(mutex);
            start = std::move(startsWith);
            lines.clear();
        }
        before = GYO::Engine::Base::SetLogHandler([](const GYO::Engine::Base::LogMessage& message) noexcept {
            const std::lock_guard lock(mutex);
            if (message.text.starts_with(start)) lines.emplace_back(message.text.substr(start.size()));
        });
    }
    ~LogNotes() { GYO::Engine::Base::SetLogHandler(before); }
    LogNotes(const LogNotes&) = delete;
    LogNotes& operator=(const LogNotes&) = delete;
    [[nodiscard]] std::string Last() const {
        const std::lock_guard lock(mutex);
        return lines.empty() ? std::string() : lines.back();
    }
    [[nodiscard]] std::vector<std::string> Lines() const {
        const std::lock_guard lock(mutex);
        return lines;
    }
};

// The shipped client/client.json (its hand-in seconds: a multiplayer game hands in by them).
PW::ClientConfig ShippedClientConfig() {
    std::string error;
    auto config = PW::ReadClientConfig(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(config.has_value(), error);
    return *config;
}

// The shipped merchants (merchants/), their items checked against the game's.
std::shared_ptr<const PC::MerchantContent> ShippedMerchants(const PW::GameContent& game) {
    std::string error;
    auto merchants = PC::LoadMerchants(PVP_CONTENT_ROOT, PW::ItemTables{game.weapons, game.items}, error);
    REQUIRE_MESSAGE(merchants.has_value(), error);
    return std::make_shared<const PC::MerchantContent>(std::move(*merchants));
}

// The Client's end of a memory link that loses the datagrams drop says to lose, as they arrive (none: it loses none).
class LosingLink final : public N::Link {
public:
    using Drop = std::function<bool(std::span<const std::byte>)>;
    LosingLink(N::MemoryLink inner, std::shared_ptr<Drop> drop) : inner_(std::move(inner)), drop_(std::move(drop)) {}
    N::NetResult<void> Send(const N::Endpoint to, const std::span<const std::byte> datagram) override { return inner_.Send(to, datagram); }
    N::NetResult<std::optional<N::ReceivedDatagram>> Receive(const std::span<std::byte> buffer) override {
        while (true) {
            auto received = inner_.Receive(buffer);
            if (!received || !received->has_value() || !*drop_ || !(*drop_)(buffer.first((*received)->size))) return received;
        }
    }

private:
    N::MemoryLink inner_;
    std::shared_ptr<Drop> drop_;
};

struct Setup final {
    // The player's directory when the test gives none (a multiplayer game reads the save before it enters).
    TempDirectory ownDirectory;
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::pair<N::MemoryLink, N::MemoryLink> first = N::MemoryLink::Pair({});
    std::pair<N::MemoryLink, N::MemoryLink> second = N::MemoryLink::Pair({});
    std::unique_ptr<GYO::Engine::Threads::WorkerPool> pool;
    std::unique_ptr<WA::WorkerPoolExecutor> executor;
    std::unique_ptr<O::Product> match, client, other;
    // Which of the Match's datagrams the Client loses (none: it loses none).
    std::shared_ptr<LosingLink::Drop> loseAtClient = std::make_shared<LosingLink::Drop>();

    // framesPerStep: the Client's frames per fixed step (a real Client draws several frames a step); the Match and the
    // other Client run one frame (one step) every framesPerStep frames, and the clock moves by a Client frame.
    int framesPerStep = 1;
    int frame = 0;
    // The Match does not run (its packets wait): a slow Match.
    bool holdMatch = false;

    std::shared_ptr<const PC::PresentationContent> presentation;
    // What the Client's Worlds read (the start screen fills it when it loads).
    std::shared_ptr<PC::ClientContent> content;
    // The other Client's input every step (none: it stands).
    std::optional<PW::PlayerInput> otherInput;
    // What the Match's program does after each of its frames (none: nothing; an expedition's: moving on to its next leg).
    std::function<void()> afterMatchFrame;
    // ... and the other Client's, after each of its frames (none: nothing).
    std::function<void()> afterOtherFrame;

    // matchArena: the arena the Match plays (the Client starts with arena 0 and follows it). first: the Client's first
    // screen (none: the game, connected to the Match over the memory link). delayAdvances: a fixed latency of this many
    // Advance calls each way between the Match and this Client (one Advance a frame). wrapMatch: the test's own Systems
    // at the Match (BuildMatch's wrap).
    explicit Setup(const int perStep = 1, const std::uint32_t seats = 4, const std::size_t matchArena = 0,
                   std::optional<PC::ScreenChange> firstScreen = std::nullopt, std::string dataDirectory = {},
                   std::optional<GYO::Engine::OS::SocketAddress> gateway = std::nullopt, std::vector<std::uint64_t> expectUsers = {},
                   const std::uint32_t delayAdvances = 0, const std::function<void(PC::ClientStart&)>& adjust = {},
                   GYO::Engine::Asset::AssetExecutor* jobs = nullptr, std::shared_ptr<const PW::GameContent> content = ShippedContent(),
                   const std::size_t matchTeamRules = 0, std::shared_ptr<const PW::GameContent> matchContent = nullptr,
                   const std::function<void(PW::WorldOptions&)>& matchOptions = {},
                   const std::function<O::WorldDescription(O::WorldDescription)>& wrapMatch = {})
        : framesPerStep(perStep) {
        if (delayAdvances != 0) {
            N::MemoryLinkSettings link;
            link.aToB.fixedDelaySteps = delayAdvances;
            link.bToA.fixedDelaySteps = delayAdvances;
            first = N::MemoryLink::Pair(link);
        }
        auto started = GYO::Engine::Threads::WorkerPool::Start({.name = "test assets", .threadCount = 2});
        REQUIRE(static_cast<bool>(started));
        pool = std::make_unique<GYO::Engine::Threads::WorkerPool>(std::move(started).value());
        executor = std::make_unique<WA::WorkerPoolExecutor>(*pool);
        auto reader = [c = clock] { return *c; };
        // The Match's content (none: the Client's) and the other Client's, which plays the Match's arena and team rule.
        if (!matchContent) matchContent = content;
        match = BuildMatch(matchContent, std::make_shared<HubLink>(std::vector<N::MemoryLink>{first.first, second.first}), SeatsOf(seats),
                           reader, matchArena, std::move(expectUsers), 60, matchTeamRules, {}, LoadoutForUsers(), matchOptions, wrapMatch);
        // The stage the Match plays, as the options give it.
        PW::WorldOptions played;
        if (matchOptions) matchOptions(played);
        other = BuildClient(matchContent, std::make_shared<N::MemoryLink>(second.second), 2, reader, matchArena, matchTeamRules, {}, played.stage);

        std::string error;
        auto loaded = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        if (setupPresentation) setupPresentation(*loaded);
        this->presentation = std::make_shared<const PC::PresentationContent>(std::move(*loaded));
        auto given = std::make_shared<PC::ClientContent>();
        if (setupLoad) {
            given->load = setupLoad;
        } else {
            given->game = content;
            given->presentation = this->presentation;
            given->merchants = ShippedMerchants(*content);
        }
        this->content = given;
        PC::ClientOptions options{std::move(given), 0, 1, jobs};
        O::WorldDescription solo = Stepped(PC::ClientSoloWorld(options), kStep / framesPerStep);
        O::WorldDescription sim = Stepped(PC::ClientSimWorld(options), kStep / framesPerStep);
        O::WorldDescription game = Stepped(PC::ClientFrameWorld(options, false), kStep / framesPerStep);
        game.build = [inner = std::move(game.build)](O::WorldSetup& setup) {
            inner(setup);
            K::Registrar& r = setup.Registrar();
            r.Resource<Pending>({.name = "test.Pending"});
            K::SystemOptions write;
            write.name = "test.WriteEvents";
            K::Mount mount;
            mount.schedule = std::string(O::DefaultSchedules::frame);
            mount.stage = std::string(O::DefaultSchedules::preUpdate);
            mount.before = {I::InputSet{}, W::WindowSet{}};
            write.mounts.push_back(std::move(mount));
            r.AddSystem<&WriteEvents>(std::move(write));
            setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
                Pending first;
                first.focus.push_back(W::WindowFocused{true, {}});
                first.sizes.push_back(W::WindowResized{{1280, 720}, 1.0F, {}});
                first.moves.push_back(I::CursorMoved{{640.0F, 360.0F}, {}});
                w.SetResource(std::move(first));
                return {};
            });
        };
        O::WorldDescription render = PC::ClientRenderWorld(false);
        // The Render World's time moves a Client frame each frame too (the boot logo's).
        render.prepare.push_back([perFrame = kStep / framesPerStep](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(GYO::Engine::WorldTime::TimeSampling{static_cast<GYO::Engine::WorldTime::Nanoseconds>(perFrame),
                                                                GYO::Engine::WorldTime::SamplingMode::ManualDelta});
            return {};
        });
        render.build = [inner = std::move(render.build)](O::WorldSetup& setup) {
            inner(setup);
            K::SystemOptions keep;
            keep.name = "test.KeepPicture";
            K::Mount mount;
            mount.schedule = std::string(O::DefaultSchedules::frame);
            mount.stage = std::string(GYO::Engine::RenderWorld::kSubmitStage);
            keep.mounts.push_back(std::move(mount));
            setup.Registrar().AddSystem<&KeepPicture>(std::move(keep));
        };
        O::ProductDescription description;
        description.name = "pvp-client";
        N::NetProductOptions net;
        object_fps_pvp::world::SetGameNet(net);
        net.role = N::NetRole::Client;
        net.link = std::make_shared<LosingLink>(first.second, loseAtClient);
        net.clock = reader;
        // Whom it connects to (net-connect-target: the game screen's NetConnectTarget, put by the Sim World's build).
        PC::ClientStart start;
        start.first = firstScreen.value_or(GameScreen());
        start.dataDirectory = dataDirectory.empty() ? ownDirectory.Utf8() : std::move(dataDirectory);
        start.config = ShippedClientConfig();
        // No Gateway given: one nobody answers at (port 1).
        start.gateway = gateway.value_or(GYO::Engine::OS::SocketAddress::Loopback(1));
        if (adjust) adjust(start);
        // The connection's thresholds are client.json's, as the program sets them.
        net.session = start.config.net;
        description.options.Set(net);
        description.options.Set(PC::PerformanceOverlayFor(start.settings));
        description.options.Set(std::move(start));
        BL::BootLogoOptions logo;
        logo.enabled = false;
        description.options.Set(setupBootLogo.value_or(logo));
        description.worlds.push_back(std::move(solo));
        description.worlds.push_back(std::move(sim));
        description.worlds.push_back(std::move(game));
        description.worlds.push_back(std::move(render));
        description.configure = [](O::ProductSetup& setup) {
            auto mixer = GYO::Engine::Audio::Mixer::Create({});
            REQUIRE(static_cast<bool>(mixer));
            setup.Buffer().Create<GYO::Engine::Audio::Mixer>(std::move(mixer).value());
            PC::ConfigureClient(setup);
            if (setupConfigure) setupConfigure(setup);
        };
        WA::AssetOptions assets;
        assets.contentRoot = setupContentRoot.value_or(PVP_CONTENT_ROOT);
        assets.executor = setupAssetJobs != nullptr ? setupAssetJobs : executor.get();
        description.options.Set(assets);
        auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
        REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
        client = std::move(built).value();
    }
    ~Setup() {
        client.reset();
        other.reset();
        match.reset();
    }
    // The Frame World (what the player sees) and the Sim World (the client World).
    K::World& Client() { return client->World("Frame").GetWorld(); }
    K::World& Sim() { return client->World("Sim").GetWorld(); }
    K::World& Solo() { return client->World("Solo").GetWorld(); }
    Pending& Next() { return *Client().ResourceMut<Pending>(); }
    // Runs frames until the game screen's Worlds have their map (they generate until then; the map is read on the asset
    // threads) and the own player is there, at most a few seconds: the frames a test counts start from a game that is
    // played.
    void Loaded() {
        const auto waiting = [this] {
            return client->Generating("Sim") || client->Generating("Solo") || client->Generating("Frame") ||
                   !PC::StatusOf(Client()).playing;
        };
        for (int i = 0; i < 2000 && waiting(); ++i) {
            Frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE_FALSE_MESSAGE(waiting(), "[pvp-client-loaded] the game is loaded and playing");
    }
    // Frames until the game shows: loaded (Loaded), the loading screen's work done and the match started, the loading
    // page gone (its request is applied the next frame) and the pointer taken by the game (the first frame without the
    // box, ReadControls). Before that a click or Tab is the loading screen's, not the game's, however long the own player
    // has been there.
    void Shown() {
        Loaded();
        const auto shown = [this] { return PC::StatusOf(Client()).ready && PC::StatusOf(Client()).started; };
        for (int i = 0; i < 2000 && !shown(); ++i) {
            Frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE_MESSAGE(shown(), "the game shows (loaded, drawn and started)");
        for (int i = 0; i < 20 && !PC::StatusOf(Client()).captured; ++i) Frame();
        REQUIRE_MESSAGE(PC::StatusOf(Client()).captured, "the game took the pointer as the loading screen went");
    }
    void Frame() {
        const bool step = frame++ % framesPerStep == 0;
        if (step && !holdMatch) {
            REQUIRE(static_cast<bool>(match->RunFrame()));
            if (afterMatchFrame) afterMatchFrame();
        }
        auto ran = client->RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
        // The screen changes between two frames, as sdl_window's runner does (SDLWindowBetweenFrames).
        if (PC::ScreenChangeWanted(*client)) {
            auto changed = PC::ChangeScreen(*client);
            REQUIRE_MESSAGE(static_cast<bool>(changed), (changed ? std::string() : changed.error().message + "\n" + changed.error().detail));
        }
        if (step && other) {
            // The other Client's input for its next step, when the test steers it.
            if (otherInput) {
                if (auto* local = N::LocalInput<PW::PlayerInput>(GameWorld(*other))) {
                    const auto target = static_cast<std::uint32_t>(TickOf(GameWorld(*other)) + 1);
                    local->Set(target, *otherInput, N::ViewTime{target, 0});
                }
            }
            REQUIRE(static_cast<bool>(other->RunFrame()));
            if (afterOtherFrame) afterOtherFrame();
        }
        first.first.Advance();
        second.first.Advance();
        *clock += N::NetTime(std::chrono::nanoseconds(kStep / framesPerStep));
        // The asset threads load in the background.
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    void Frames(const int n) {
        for (int i = 0; i < n; ++i) Frame();
    }
    [[nodiscard]] const PC::ScreenChange& Screen() { return client->Buffer().Find<PC::ScreenDirector>()->Current(); }
    [[nodiscard]] const PC::FrameNotes& Notes() { return *Client().Resource<PC::FrameNotes>(); }
    // The screen's document root (its UiRoot, its state, its bindings), or 0; not the engine's performance overlay's
    // (marked PerformanceOverlayRoot), nor the backdrop behind a screen's figures (it takes no input).
    K::EntityId Root() {
        for (const K::EntityId id : Client().Entities()) {
            const auto* root = Client().Get<GYO::Engine::Ui::UiRoot>(id);
            if (root != nullptr && root->acceptsInput && Client().Get<PO::PerformanceOverlayRoot>(id) == nullptr) return id;
        }
        return 0;
    }
    std::string Binding(const std::string_view id) {
        const auto* bindings = Client().Get<GYO::Engine::Ui::UiBindings>(Root());
        if (bindings == nullptr) return {};
        const auto* value = bindings->Find(id);
        if (value == nullptr) return {};
        const auto* text = std::get_if<std::string>(value);
        return text != nullptr ? *text : std::string();
    }
    // Runs frames until the screen's document is laid out and its words are drawn: the asset threads load it and its font
    // in the background, and it is laid out (UiRootState::shown) without its words before the font is there.
    void Load() {
        const auto shown = [this] {
            const auto* state = Client().Get<GYO::Engine::Ui::UiRootState>(Root());
            return state != nullptr && state->shown && Client().Resource<GYO::Engine::Ui::UiText>()->HasFont(PC::kUiFont);
        };
        for (int i = 0; i < 2000; ++i) {
            Frames(1);
            if (shown()) return;
        }
        FAIL("the screen's document or its font did not load");
    }
    void Press(const I::KeyCode code) {
        Next().keys.push_back(Key(code));
        Frames(1);
    }
};

// The name an installed expedition has for the player: empty where its file repeats the id.
std::string MapName(const std::string& id) {
    const auto& installed = ShippedContent()->expeditions;
    const auto found = std::ranges::find(installed, id, &PW::ExpeditionContent::id);
    REQUIRE(found != installed.end());
    return found->name != id ? found->name : std::string();
}
// What a page that picks a map says of it: its name, or without one its place in the list.
std::string MapLabel(const std::string& id) {
    const auto& installed = ShippedContent()->expeditions;
    const auto at = std::ranges::find(installed, id, &PW::ExpeditionContent::id) - installed.begin();
    return MapName(id).empty() ? std::to_string(at + 1) + " / " + std::to_string(installed.size()) : MapName(id);
}

// The pause's way out: its third button, after 続ける (the focus is on it as the pause opens) and the overlay's switch.
void PressWayOut(Setup& setup) {
    for (int i = 0; i < 2; ++i) setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
}
// The leave confirmed: 離れる, after やめる (the focus is on it as the confirmation opens).
void ConfirmLeave(Setup& setup) {
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
}
// Tab until the element has the focus: a case that needs a button, not its place in the page's order.
void TabTo(Setup& setup, const std::string_view element) {
    const auto focused = [&] {
        const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
        return state != nullptr && state->focused && state->focused == state->Node(element);
    };
    for (int i = 0; i < 20 && !focused(); ++i) setup.Press(I::KeyCode::Tab);
    REQUIRE_MESSAGE(focused(), "no focus by Tab on " << element);
}

// HUD texts drawn as pictures (HP, ammo, status).
std::size_t TextPictures(K::World& world) {
    std::size_t n = 0;
    for (const K::EntityId id : world.Entities()) {
        const auto* sprite = world.Get<R::Sprite>(id);
        if (sprite != nullptr && std::holds_alternative<std::shared_ptr<const GYO::Engine::Image::ImageData>>(sprite->image)) ++n;
    }
    return n;
}

// The entities whose Mesh3d is placed at a player's feet (the meshes of its body).
std::size_t BodiesAt(K::World& world, const GYO::Engine::Math::Vec3 feet) {
    std::size_t n = 0;
    for (const K::EntityId id : world.Entities()) {
        const auto* mesh = world.Get<R::Mesh3d>(id);
        const auto* t = world.Get<T::Transform>(id);
        if (mesh != nullptr && t != nullptr && GYO::Engine::Math::Length(t->translation - feet) < 0.5F) ++n;
    }
    return n;
}

std::uint64_t SoundsSubmitted(O::Product& product) {
    const auto* mixer = std::as_const(product.Buffer()).Find<GYO::Engine::Audio::Mixer>();
    return mixer != nullptr ? mixer->Stats().submitted : 0;
}

I::KeyboardInput Key(const I::KeyCode code, const I::ButtonState state) {
    I::KeyboardInput key;
    key.keyCode = code;
    key.state = state;
    return key;
}

} // namespace

TEST_CASE("client: it connects, shows the arena and the other player, has the pointer once the game shows and walks") {
    Setup setup;
    setup.Loaded();
    // What it draws needs its assets (the models, the HUD's font), which come after the own player.
    for (int i = 0; i < 2000 && !PC::StatusOf(setup.Client()).ready; ++i) setup.Frame();
    REQUIRE(PC::StatusOf(setup.Client()).ready);
    setup.Frames(120);
    PC::ClientStatus status = PC::StatusOf(setup.Client());
    REQUIRE(status.connected);
    REQUIRE(status.playing);
    CHECK(status.mismatch.empty());
    // Every order the Client's and the Match's Worlds write finds its target: a module in another schedule, a set
    // nobody declared or a System that is not there shows up here, not as a startup error.
    REQUIRE(setup.client->HasWorld("Frame"));
    REQUIRE(setup.match->HasWorld("Game"));
    CHECK_MESSAGE(UnresolvedOrders(*setup.client).empty(), "[pvp-orders-resolved] the Client: " << UnresolvedOrders(*setup.client));
    CHECK_MESSAGE(UnresolvedOrders(*setup.match).empty(), "[pvp-orders-resolved] the Match: " << UnresolvedOrders(*setup.match));
    // Every type with a value in those Worlds is in the summary with a hash function or declared out of it (DI-KS 27).
    CHECK_MESSAGE(SummaryErrors(*setup.client).empty(), "[pvp-summary-ok] the Client: " << SummaryErrors(*setup.client));
    CHECK_MESSAGE(SummaryErrors(*setup.match).empty(), "[pvp-summary-ok] the Match: " << SummaryErrors(*setup.match));
    // The Frame World draws the gyo.ui screens: the engine's fallback fonts are in its UiText (world_default_fonts),
    // so a character the screens' font lacks (a player's name) has a glyph.
    const auto* uiText = setup.Client().Resource<GYO::Engine::Ui::UiText>();
    REQUIRE(uiText != nullptr);
    CHECK_MESSAGE(uiText->HasFont(GYO::Engine::Asset::AddedAssetId("default_fonts.NotoSansTC-Regular").Text()),
                  "[pvp-frame-default-fonts] the Frame World's UiText has the engine's fallback fonts");
    // The picture: a 3D pass with the arena and the other player's stand-in body, then the HUD's 2D pass.
    CHECK_MESSAGE(lastPicture.passes3d >= 1, "the world camera draws a 3D pass");
    CHECK_MESSAGE(lastPicture.draws3d >= 2 + ShippedContent()->characters.Player().rig->body->meshes.size(),
                  "the arena, the other player's body and the first-person weapon are drawn: " << lastPicture.draws3d);
    CHECK_MESSAGE(lastPicture.passes2d >= 1, "the HUD camera draws a 2D pass");
    CHECK_MESSAGE(lastPicture.draws2d >= 1, "the HUD draws");
    CHECK_MESSAGE(TextPictures(setup.Client()) >= 2, "the HUD shows HP and ammo as text pictures");
    const K::EntityId rival = PlayerOf(setup.Client(), 2);
    REQUIRE(rival != 0);
    const std::size_t bodyMeshes = ShippedContent()->characters.Player().rig->body->meshes.size();
    CHECK_MESSAGE(BodiesAt(setup.Client(), setup.Client().Get<PW::PlayerBody>(rival)->feet) == bodyMeshes,
                  "the other player's body (every mesh of the model) where it stands");
    // Its body and the weapon in its hand are drawn with their materials' textures (the model files name them), each
    // with a white colour.
    std::set<std::string> bodyImages;
    std::size_t heldTextured = 0;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* mesh = setup.Client().Get<R::Mesh3d>(id);
        if (mesh == nullptr || setup.Client().Get<K::ChildOf>(id) != nullptr) continue;  // not the first-person parts
        const auto* model = std::get_if<GYO::Engine::Asset::Handle<GYO::Engine::Model::ModelData>>(&mesh->model);
        const auto* image = std::get_if<GYO::Engine::Asset::Handle<GYO::Engine::Image::ImageData>>(&mesh->image);
        if (model == nullptr || image == nullptr) continue;
        CHECK((mesh->color.r == 255 && mesh->color.g == 255 && mesh->color.b == 255 && mesh->color.a == 255));
        if (model->Id().Text() == ShippedContent()->characters.Player().rig->bodyAssetId) bodyImages.insert(image->Id().Text());
        if (model->Id().Text() == "object_fps_pvp.model.weapon.nailer_v2.world" && image->Id().Text() == "object_fps_pvp.texture.weapon.nailer_v2.world") {
            ++heldTextured;
        }
    }
    std::set<std::uint32_t> bodyMaterials;  // the materials the body's meshes use (each has its swatch)
    for (const auto& mesh : ShippedContent()->characters.Player().rig->body->meshes) bodyMaterials.insert(mesh.material);
    CHECK_MESSAGE(bodyImages.size() == bodyMaterials.size(), "[pvp-body-textures] the body's textures: " << bodyImages.size());
    CHECK_MESSAGE(heldTextured >= 1, "[pvp-held-textured] the weapon in its hand, with its texture");
    CHECK_MESSAGE(lastPicture.passes3d >= 2, "the world camera and the viewmodel camera each draw a 3D pass");
    // The camera at the own player's eye.
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const PW::PlayerBody before = *setup.Client().Get<PW::PlayerBody>(own);
    bool cameraAtEye = false;
    for (const K::EntityId id : setup.Client().Entities()) {
        if (setup.Client().Get<GYO::Engine::Camera::Camera3d>(id) == nullptr || !setup.Client().Get<GYO::Engine::Camera::Camera>(id)->active) continue;
        const auto* t = setup.Client().Get<T::Transform>(id);
        cameraAtEye = t != nullptr && t->translation.x == before.feet.x && t->translation.z == before.feet.z &&
                      t->translation.y == doctest::Approx(before.feet.y + 1.6F);
    }
    CHECK(cameraAtEye);
    // The loading screen gone, the game has the pointer (no click); the window is asked to lock and hide the cursor.
    setup.Shown();
    CHECK(PC::StatusOf(setup.Client()).captured);
    CHECK(setup.Client().Resource<W::WindowRequest>()->cursorGrab == W::CursorGrab::Locked);
    CHECK_FALSE(setup.Client().Resource<W::WindowRequest>()->cursorVisible);
    // The mouse turns the view: the camera turns, and the player at the Match turns with it.
    const auto cameraRotation = [&setup] {
        for (const K::EntityId id : setup.Client().Entities()) {
            if (setup.Client().Get<GYO::Engine::Camera::Camera3d>(id) != nullptr && setup.Client().Get<GYO::Engine::Camera::Camera>(id)->active) {
                return setup.Client().Get<T::Transform>(id)->rotation;
            }
        }
        return GYO::Engine::Math::Quaternion{};
    };
    const auto turnedFrom = cameraRotation();
    setup.Next().motions.push_back(I::MouseMotion{{200.0F, 0.0F}, {}});
    setup.Frames(20);
    const auto turnedTo = cameraRotation();
    CHECK_MESSAGE((turnedTo.x != turnedFrom.x || turnedTo.y != turnedFrom.y), "the camera turned with the mouse");
    CHECK(GameWorld(*setup.match).Get<PW::PlayerBody>(own)->yaw == doctest::Approx(GYO::Engine::Math::WrapRadians(before.yaw + 200.0F * 0.0025F)));
    // W held for a while: the player walks at the Match.
    setup.Next().keys.push_back(Key(I::KeyCode::W));
    setup.Frames(40);
    setup.Next().keys.push_back(Key(I::KeyCode::W, I::ButtonState::Released));
    setup.Frames(40);
    const PW::PlayerBody* atMatch = GameWorld(*setup.match).Get<PW::PlayerBody>(own);
    REQUIRE(atMatch != nullptr);
    CHECK_MESSAGE(GYO::Engine::Math::Length(atMatch->feet - before.feet) > 1.0F, "the player walked at the Match");
    CHECK(GameWorld(*setup.match).Get<PW::PlayerCombat>(own)->shots == 0);
    // A click fires, and the shot sounds.
    const std::uint64_t soundsBefore = SoundsSubmitted(*setup.client);
    I::MouseButtonInput click;
    click.button = I::MouseButton::Left;
    click.state = I::ButtonState::Pressed;
    click.position = {640.0F, 360.0F};
    setup.Next().buttons.push_back(click);
    setup.Frames(30);
    CHECK(GameWorld(*setup.match).Get<PW::PlayerCombat>(own)->shots == 1);
    CHECK_MESSAGE(SoundsSubmitted(*setup.client) > soundsBefore, "the shot was played");
    // Escape gives the pointer back.
    setup.Next().keys.push_back(Key(I::KeyCode::Escape));
    setup.Frame();
    CHECK_FALSE(PC::StatusOf(setup.Client()).captured);
    CHECK(setup.Client().Resource<W::WindowRequest>()->cursorVisible);
}

TEST_CASE("client: a click in a frame that runs no step still fires at the Match (four frames a step)") {
    Setup setup(4);
    setup.Loaded();
    setup.Frames(480);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    // The loading screen gone: a click before it is the screen's, not the game's; after it the game has the pointer.
    setup.Shown();
    REQUIRE(PC::StatusOf(setup.Client()).captured);
    I::MouseButtonInput click;
    click.button = I::MouseButton::Left;
    click.position = {640.0F, 360.0F};
    const auto press = [&](const I::ButtonState state) {
        click.state = state;
        setup.Next().buttons.push_back(click);
        setup.Frame();
    };
    setup.Frames(2);
    // Four shots, each clicked at another place in the four frames of a step, past the cooldown (11 steps).
    for (int shot = 0; shot < 4; ++shot) {
        setup.Frames(shot);
        press(I::ButtonState::Pressed);
        press(I::ButtonState::Released);
        setup.Frames(4 * 14 - shot);
    }
    setup.Frames(4 * 20);
    CHECK_MESSAGE(GameWorld(*setup.match).Get<PW::PlayerCombat>(own)->shots == 4, "every click reached the Match");
    CHECK(setup.Client().Get<PW::PlayerCombat>(own)->shots == 4);
}

TEST_CASE("client: E reaches the Match as one interaction press (four frames a step)") {
    Setup setup(4);
    setup.Loaded();
    setup.Frames(480);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    setup.Shown();
    setup.Frames(8);
    // E down in the second frame of a step, up two frames later; the Match's steps that carry the press are counted.
    std::set<std::uint64_t> pressedAt;
    const auto watch = [&] {
        const PW::PlayerInput* input = GameWorld(*setup.match).Get<PW::PlayerInput>(own);
        if (input != nullptr && input->Pressed(PW::kPressInteract)) pressedAt.insert(TickOf(GameWorld(*setup.match)));
    };
    setup.Frames(1);
    setup.Next().keys.push_back(Key(I::KeyCode::E));
    setup.Frame();
    watch();
    for (int i = 0; i < 2; ++i) {
        setup.Frame();
        watch();
    }
    setup.Next().keys.push_back(Key(I::KeyCode::E, I::ButtonState::Released));
    for (int i = 0; i < 4 * 30; ++i) {
        setup.Frame();
        watch();
    }
    CHECK_MESSAGE(pressedAt.size() == 1, "[pvp-interact-key-sent] one E is the press of exactly one step at the Match: " << pressedAt.size());
}

// live-frame-sim-thread declaration J5 (R5): the program lends the Sim World to a thread of its own; here the test's
// "Sim thread" runs its rounds with the Match and the MemoryLink (whose ends are used from one thread), one round a
// step in real time, while the main thread runs the Frame World's frames and stops 1500 ms between two of them, as
// when the OS holds the window. The stop is longer than J5's 250 ms so it also passes the controls' stale limit
// (SimControls: at least 200 ms, longer when the Frame World's frames are slow, as on a CI machine): first the held W goes on, then the movement is neutral and the view stays (the
// user's decision 2026-11-25, after master's D30); the Match gets an input every step all the while.
TEST_CASE("client: J5 while the main thread stops, the lent Sim World steps on, the Match gets its input every step, and stale controls stop the movement") {
    Setup setup;
    setup.other.reset();
    setup.Loaded();
    setup.Frames(120);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    // The loading screen gone: a click before it is the screen's, not the game's; after it the game has the pointer.
    setup.Shown();
    // W and Space held from here on: every step's input walks forward (and, with the shipped hold_jump, asks to jump)
    // while the controls are fresh.
    setup.Next().keys.push_back(Key(I::KeyCode::W));
    setup.Next().keys.push_back(Key(I::KeyCode::Space));
    setup.Frames(2);

    auto lent = setup.client->Lend("Sim");
    REQUIRE_MESSAGE(static_cast<bool>(lent), (lent ? std::string() : lent.error().message));
    O::WorldLease lease = std::move(lent).value();
    struct Round final {
        int phase = 0;  // 0 before the stop, 1 during it, 2 after
        std::uint64_t simTick = 0;
        std::uint64_t consumed = 0, missing = 0;  // the Match's counts of this Client's inputs
        float forward = 0.0F;                     // the input the Match gave the own player this step
        std::uint8_t present = 0;
        std::uint8_t jump = 0;
        float yaw = 0.0F;                         // the own player's view at the Match
    };
    std::vector<Round> rounds;
    std::atomic<int> phase{0};
    std::atomic<bool> stop{false};
    std::string simFailure;
    std::thread simThread([&] {
        // A round a step of real time (the Sim World's time is the test's step a round: ManualDelta).
        auto next = std::chrono::steady_clock::now();
        while (!stop.load()) {
            Round round;
            round.phase = phase.load();
            auto match = setup.match->RunFrame();
            auto sim = lease.RunRound();
            if (!match || !sim) {
                simFailure = !match ? match.error().message : sim.error().message;
                return;
            }
            setup.first.first.Advance();
            setup.second.first.Advance();
            *setup.clock += N::NetTime(std::chrono::nanoseconds(kStep));
            K::World& matchWorld = GameWorld(*setup.match);
            for (const K::EntityId id : matchWorld.Entities()) {
                if (const auto* inputs = matchWorld.Get<N::PeerInput<PW::PlayerInput>>(id)) {
                    round.consumed = inputs->counts.consumed;
                    round.missing = inputs->counts.missing;
                }
            }
            if (const auto* input = matchWorld.Get<PW::PlayerInput>(own)) {
                round.forward = input->forward;
                round.present = input->present;
                round.jump = input->Pressed(PW::kPressJump) ? 1 : 0;
            }
            if (const auto* body = matchWorld.Get<PW::PlayerBody>(own)) round.yaw = body->yaw;
            round.simTick = TickOf(lease.World());
            rounds.push_back(round);
            next += std::chrono::nanoseconds(kStep);
            std::this_thread::sleep_until(next);
        }
    });
    std::string mainFailure;
    const auto frames = [&](const int n) {
        for (int i = 0; i < n && mainFailure.empty(); ++i) {
            auto ran = setup.client->RunFrame();
            if (!ran) mainFailure = ran.error().message;
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
    };
    frames(20);
    phase = 1;
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    phase = 2;
    frames(40);
    stop = true;
    simThread.join();
    setup.client->Return(std::move(lease));
    REQUIRE_MESSAGE(simFailure.empty(), simFailure);
    REQUIRE_MESSAGE(mainFailure.empty(), mainFailure);
    const std::uint64_t frameTick = setup.Client().Resource<PC::ClientView>()->tick;

    std::vector<Round> stopped;
    for (const Round& round : rounds) {
        if (round.phase == 1) stopped.push_back(round);
    }
    REQUIRE_MESSAGE(stopped.size() >= 10, "[pvp-sim-thread-steps] rounds while the main thread stopped: " << stopped.size());
    const Round& first = stopped.front();
    const Round& last = stopped.back();
    CHECK_MESSAGE(last.simTick - first.simTick == stopped.size() - 1, "[pvp-sim-thread-steps] a step a round: " << first.simTick << ".." << last.simTick);
    CHECK_MESSAGE(last.consumed - first.consumed == stopped.size() - 1,
                  "[pvp-sim-thread-input] the Match took this Client's input every step: " << last.consumed - first.consumed);
    CHECK_MESSAGE(last.missing == first.missing, "[pvp-sim-thread-input] no step without its input: " << last.missing - first.missing);
    // Fresh at the stop's start: the held W goes on. Stale by its end (1500 ms past the last controls): no movement,
    // and once stale it stays so; the view stays where it was.
    CHECK_MESSAGE(first.forward > 0.0F, "[pvp-sim-thread-input] the held W goes on at the stop's start");
    CHECK_MESSAGE((last.forward == 0.0F && last.present == 0), "[pvp-sim-thread-stale] stale controls move nothing: forward " << last.forward);
    CHECK_MESSAGE(first.jump != 0, "[pvp-sim-thread-input] the held Space asks to jump at the stop's start");
    CHECK_MESSAGE(last.jump == 0, "[pvp-hold-stale] stale controls do not jump on a held Space");
    std::size_t neutralAt = stopped.size();
    for (std::size_t i = 0; i < stopped.size(); ++i) {
        if (stopped[i].forward == 0.0F && neutralAt == stopped.size()) neutralAt = i;
        if (neutralAt < i) CHECK_MESSAGE(stopped[i].forward == 0.0F, "[pvp-sim-thread-stale] W again at round " << i << " of the stop");
    }
    // Not at once: the limit is at least 200 ms of the Sim World's time, 12.8 of its steps after the last controls
    // (which came at most a round or so before the stop), and the Match applies the input of a tick the Client sent a
    // few steps ahead (its prediction's lead). (No upper bound here: the limit grows with the Frame World's slowest
    // recent frames; 15 or 16 rounds on the author's machine, 30 on a CI runner.)
    CHECK_MESSAGE(neutralAt >= 8, "[pvp-sim-thread-stale-limit] neutral from round " << neutralAt << " of the stop");
    CHECK_MESSAGE(last.yaw == doctest::Approx(first.yaw), "[pvp-sim-thread-stale] the view stays");
    // After the stop the Frame World shows the newest picture, not the ones it missed; its controls come again and the
    // held W with them.
    CHECK_MESSAGE(frameTick > last.simTick, "[pvp-sim-thread-newest] the Frame World's tick " << frameTick << " after the stop's last " << last.simTick);
    bool walksAgain = false;
    for (const Round& round : rounds) walksAgain = walksAgain || (round.phase == 2 && round.forward > 0.0F);
    CHECK_MESSAGE(walksAgain, "[pvp-sim-thread-stale] fresh controls walk again after the stop");
    // The Sim World is back on the main thread; still connected, still playing.
    setup.Next().keys.push_back(Key(I::KeyCode::W, I::ButtonState::Released));
    setup.Next().keys.push_back(Key(I::KeyCode::Space, I::ButtonState::Released));
    setup.Frames(10);
    CHECK(PC::StatusOf(setup.Client()).connected);
    CHECK(PlayerOf(GameWorld(*setup.match), 1) != 0);
}

// The Sim World lent: the Frame World runs several frames between two of its rounds, and the presses of those frames
// add up in the exchange (a click in an early frame is not overwritten by the later frames' controls).
TEST_CASE("client: with the Sim World lent, a click among several frames between two of its rounds fires once") {
    Setup setup;
    setup.other.reset();
    setup.Loaded();
    setup.Frames(120);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    // The loading screen gone: a click before it is the screen's, not the game's; after it the game has the pointer.
    setup.Shown();
    I::MouseButtonInput click;
    click.button = I::MouseButton::Left;
    click.position = {640.0F, 360.0F};
    setup.Frames(20);
    const std::uint32_t shotsBefore = GameWorld(*setup.match).Get<PW::PlayerCombat>(own)->shots;
    O::WorldLease lease = std::move(setup.client->Lend("Sim")).value();
    const auto frame = [&setup] { REQUIRE(static_cast<bool>(setup.client->RunFrame())); };
    const auto round = [&] {
        REQUIRE(static_cast<bool>(setup.match->RunFrame()));
        REQUIRE(static_cast<bool>(lease.RunRound()));
        setup.first.first.Advance();
        setup.second.first.Advance();
        *setup.clock += N::NetTime(std::chrono::nanoseconds(kStep));
    };
    // Four Frame frames, the click in the first, then one Sim round; then rounds and frames until it reached the Match.
    click.state = I::ButtonState::Pressed;
    setup.Next().buttons.push_back(click);
    frame();
    click.state = I::ButtonState::Released;
    setup.Next().buttons.push_back(click);
    frame();
    frame();
    frame();
    round();
    for (int i = 0; i < 20; ++i) {
        frame();
        round();
    }
    setup.client->Return(std::move(lease));
    CHECK_MESSAGE(GameWorld(*setup.match).Get<PW::PlayerCombat>(own)->shots == shotsBefore + 1,
                  "[pvp-exchange-accumulates] one click, one shot: " << GameWorld(*setup.match).Get<PW::PlayerCombat>(own)->shots - shotsBefore);
}

// PV17 (port declaration, segment 6): the other player walks; at four frames a step the Frame World shows it at a new
// place every frame (blended between two confirmed states, not a step at a time), behind the newest confirmed state;
// the inputs this Client sends carry the time the frame showed (a tick and its fraction).
TEST_CASE("client: the other player walks smoothly, a little behind the Match, and the inputs carry the time shown") {
  // No latency, and 13 Advance calls each way (about 100 ms of RTT at 64 Hz: the design review's case where a timeline
  // following the Match's tick now, as lightyear's does, runs past every state it has).
  for (const std::uint32_t delay : {0U, 13U}) {
    CAPTURE(delay);
    Setup setup(4, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
    setup.Loaded();
    setup.Frames(480);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    const K::EntityId rival = PlayerOf(setup.Client(), 2);
    REQUIRE(rival != 0);
    PW::PlayerInput walk;
    walk.forward = 1.0F;
    walk.present = 1;
    walk.yaw = setup.Sim().Get<PW::PlayerBody>(rival)->yaw;
    setup.otherInput = walk;
    // Measured from the first frame the other player is shown walking: how soon that comes is the latency and how far
    // the other Client runs ahead of the Match (its input waits there for its tick), not the blending. It came at
    // frames 30-31 with no latency and 44-46 with 13 each way; the limit leaves about four steps over that.
    const GYO::Engine::Math::Vec3 standing = setup.Client().Get<PW::PlayerBody>(rival)->feet;
    const auto walking = [&] { return GYO::Engine::Math::Length(setup.Client().Get<PW::PlayerBody>(rival)->feet - standing) > 1e-4F; };
    int waited = 0;
    for (; waited < 64 && !walking(); ++waited) setup.Frame();
    REQUIRE_MESSAGE(walking(), "the other player is shown walking within " << waited << " frames");
    // Our own Peer at the Match: the one that controls our player.
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const auto ownView = [&setup, own]() -> std::optional<N::ViewTime> {
        K::World& match = GameWorld(*setup.match);
        for (const K::EntityId id : match.Entities()) {
            const auto* controls = match.Get<N::PeerControls>(id);
            const auto* inputs = match.Get<N::PeerInput<PW::PlayerInput>>(id);
            if (controls != nullptr && inputs != nullptr && controls->entity == own) return inputs->lastView;
        }
        return std::nullopt;
    };
    int moved = 0, behind = 0, fractions = 0, viewsAhead = 0;
    const int frames = 4 * 20;
    GYO::Engine::Math::Vec3 last = setup.Client().Get<PW::PlayerBody>(rival)->feet;
    for (int i = 0; i < frames; ++i) {
        setup.Frame();
        const GYO::Engine::Math::Vec3 shown = setup.Client().Get<PW::PlayerBody>(rival)->feet;
        const GYO::Engine::Math::Vec3 newest = setup.Sim().Get<PW::PlayerBody>(rival)->feet;
        if (GYO::Engine::Math::Length(shown - last) > 1e-4F) ++moved;
        if (GYO::Engine::Math::Length(newest - shown) > 0.01F) ++behind;
        last = shown;
        if (const auto view = ownView()) {
            if (view->overstep != 0) ++fractions;
            const auto confirmed = setup.Sim().Resource<N::NetReplicaState>()->latestConfirmed;
            if (confirmed && view->tick > *confirmed) ++viewsAhead;
        }
    }
    setup.otherInput.reset();
    CHECK_MESSAGE(moved >= frames * 3 / 4, "[pvp-interp-smooth] the other player moved in " << moved << " of " << frames << " frames");
    CHECK_MESSAGE(behind >= frames * 3 / 4, "[pvp-interp-behind] shown behind the newest confirmed state in " << behind << " of " << frames << " frames");
    CHECK_MESSAGE(fractions > 0, "[pvp-interp-view] the view time sent carries the timeline's fraction");
    CHECK_MESSAGE(viewsAhead == 0, "[pvp-interp-view] the view time sent is never past the confirmed tick: " << viewsAhead);
  }
}

namespace {
// The colour of the hit marker the HUD draws (its strokes run along the diagonals; the crosshair's along the axes), or
// none when it draws none.
std::optional<R::Color8> HitMarkerColor(K::World& world) {
    std::optional<R::Color8> found;
    for (const K::EntityId id : world.Entities()) {
        const auto* shape = world.Get<R::Shape2d>(id);
        if (shape == nullptr || shape->vertices.size() < 2) continue;
        const auto& a = shape->vertices[0].position;
        const auto& b = shape->vertices[1].position;
        if (a.x != b.x && a.y != b.y) found = shape->vertices[0].color;
    }
    return found;
}
} // namespace

// The own shot that hits shows an X beside the crosshair, another colour for the head (playtest 2026-11-26, item 8). The
// Match's judgement (ShotRecord) is written here as JudgeShots writes it.
TEST_CASE("client: an own shot that hits shows the hit marker, in the head colour for a head; it fades") {
    Setup setup;
    setup.Loaded();
    setup.Frames(60);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const K::EntityId rival = PlayerOf(GameWorld(*setup.match), 2);
    REQUIRE(own != 0);
    REQUIRE(rival != 0);
    CHECK_FALSE(HitMarkerColor(setup.Client()).has_value());
    const auto& marker = *setup.presentation->hitFeedback.hitMarker;
    const auto judged = [&](const sim::HitPart part) {
        K::World& match = GameWorld(*setup.match);
        PW::ShotRecord record;
        record.tick = TickOf(match);
        record.kind = sim::ShotHitKind::Body;
        record.target = rival;
        record.part = part;
        record.damage = 1;
        *match.GetMut<PW::ShotRecord>(own) = record;
    };
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(v * 255.0F)); };
    judged(PartNamed("body"));
    std::optional<R::Color8> body;
    for (int i = 0; i < 20 && !body; ++i) {
        setup.Frame();
        body = HitMarkerColor(setup.Client());
    }
    REQUIRE_MESSAGE(body.has_value(), "[pvp-hit-marker] a body hit shows the marker");
    CHECK(body->r == byte(marker.color[0]));
    CHECK(body->g == byte(marker.color[1]));
    CHECK(body->b == byte(marker.color[2]));
    // Gone after its seconds (64 frames a second here).
    setup.Frames(static_cast<int>(marker.seconds * 64) + 4);
    CHECK_MESSAGE(!HitMarkerColor(setup.Client()).has_value(), "[pvp-hit-marker] the marker fades away");
    judged(PartNamed("head"));
    std::optional<R::Color8> head;
    for (int i = 0; i < 20 && !head; ++i) {
        setup.Frame();
        head = HitMarkerColor(setup.Client());
    }
    REQUIRE_MESSAGE(head.has_value(), "[pvp-hit-marker] a head hit shows the marker");
    CHECK_MESSAGE(head->g == byte(marker.headColor[1]), "[pvp-hit-marker-head] the head colour");
    CHECK(head->b == byte(marker.headColor[2]));
    // A part the struck kind does not have (a broken message): the plain colour.
    setup.Frames(static_cast<int>(marker.seconds * 64) + 4);
    REQUIRE_FALSE(HitMarkerColor(setup.Client()).has_value());
    judged(static_cast<sim::HitPart>(200));
    std::optional<R::Color8> unknown;
    for (int i = 0; i < 20 && !unknown; ++i) {
        setup.Frame();
        unknown = HitMarkerColor(setup.Client());
    }
    REQUIRE_MESSAGE(unknown.has_value(), "[lt-wire-part-range] a hit all the same");
    CHECK_MESSAGE(unknown->g == byte(marker.color[1]), "[lt-wire-part-range] the plain colour");
    CHECK_MESSAGE(unknown->b == byte(marker.color[2]), "[lt-wire-part-range] the plain colour");
}

// The kill's marker (overhead-ui-followup declaration 2.2, K3): from the Match's states, even when the death comes a
// few frames after the shot.
TEST_CASE("client: an own shot that kills turns the hit marker into the kill's colour, also when the death comes later") {
    Setup setup;
    setup.Loaded();
    setup.Frames(60);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const K::EntityId rival = PlayerOf(GameWorld(*setup.match), 2);
    REQUIRE(own != 0);
    REQUIRE(rival != 0);
    const auto& marker = *setup.presentation->hitFeedback.hitMarker;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(v * 255.0F)); };
    // The Match judged an own shot on the rival at its tick (die: the rival's death by the own hit at that tick).
    const auto judged = [&](const sim::HitPart part) {
        K::World& match = GameWorld(*setup.match);
        const std::uint64_t tick = TickOf(match);
        PW::ShotRecord record;
        record.tick = tick;
        record.kind = sim::ShotHitKind::Body;
        record.target = rival;
        record.part = part;
        record.damage = 1;
        *match.GetMut<PW::ShotRecord>(own) = record;
        return tick;
    };
    const auto die = [&](const std::uint64_t tick) {
        K::World& match = GameWorld(*setup.match);
        auto* combat = match.GetMut<PW::PlayerCombat>(rival);
        combat->hp = 0;
        combat->life = sim::LifeState::Dead;
        combat->lifeTick = tick;
        combat->respawnTick = tick + 100'000;  // no respawn while this case looks
        // Written directly from outside a System (no Net::ApplyDiff): the Match sends the log whole (the approved path).
        match.GetMut<PW::HitLog>(rival)->hits.push_back(PW::Hit{tick, own, PartNamed("head")});
    };
    const auto until = [&](const auto& want) {
        for (int i = 0; i < 20; ++i) {
            setup.Frame();
            if (const auto color = HitMarkerColor(setup.Client()); color && want(*color)) return true;
        }
        return false;
    };
    const auto isKill = [&](const R::Color8& c) { return c.r == byte(marker.kill->color[0]) && c.g == byte(marker.kill->color[1]) && c.b == byte(marker.kill->color[2]); };
    // A kill on the head: the kill's colour (over the head's).
    die(judged(PartNamed("head")));
    CHECK_MESSAGE(until(isKill), "[pvp-kill-marker-client] a killing shot shows the kill's colour");
    // Gone after the kill's seconds; the rival back to life (the Match's respawn).
    setup.Frames(static_cast<int>(marker.kill->seconds * 64) + 4);
    CHECK(!HitMarkerColor(setup.Client()).has_value());
    {
        K::World& match = GameWorld(*setup.match);
        auto* combat = match.GetMut<PW::PlayerCombat>(rival);
        combat->hp = 100'000;
        combat->life = sim::LifeState::Alive;
        ++combat->lives;
        combat->lifeTick = TickOf(match);
    }
    setup.Frames(10);
    // A body hit that does not kill: the hit colour, never the kill's.
    judged(PartNamed("body"));
    bool killShown = false;
    const bool body = until([&](const R::Color8& c) {
        killShown = killShown || isKill(c);
        return c.r == byte(marker.color[0]) && c.g == byte(marker.color[1]) && c.b == byte(marker.color[2]);
    });
    CHECK_MESSAGE(body, "[pvp-kill-marker-client] a hit that does not kill keeps the hit colour");
    CHECK_FALSE(killShown);
    setup.Frames(static_cast<int>(marker.seconds * 64) + 4);
    // The death a few frames after the shot (its state in a later part): still the kill's.
    const std::uint64_t tick = judged(PartNamed("body"));
    REQUIRE(until([&](const R::Color8&) { return true; }));
    die(tick);
    CHECK_MESSAGE(until(isKill), "[pvp-kill-marker-late-state] the death that came after the shot");
    // Rapid fire: a newer shot (a miss) came before the death of the marked one: still the kill's.
    setup.Frames(static_cast<int>(marker.kill->seconds * 64) + 4);
    {
        K::World& match = GameWorld(*setup.match);
        auto* combat = match.GetMut<PW::PlayerCombat>(rival);
        combat->hp = 100'000;
        combat->life = sim::LifeState::Alive;
        ++combat->lives;
        combat->lifeTick = TickOf(match);
    }
    setup.Frames(10);
    const std::uint64_t first = judged(PartNamed("body"));
    REQUIRE(until([&](const R::Color8&) { return true; }));
    {
        K::World& match = GameWorld(*setup.match);
        PW::ShotRecord miss;
        miss.tick = TickOf(match);
        miss.kind = sim::ShotHitKind::Miss;
        *match.GetMut<PW::ShotRecord>(own) = miss;
    }
    setup.Frames(2);
    die(first);
    CHECK_MESSAGE(until(isKill), "[pvp-kill-marker-rapid-fire] a newer miss came before the marked shot's death");
}

// The hit is heard where it lands, by distance (the user's decision of 2026-11-26, playtest item 1: B): a near target's
// hit sounds, a target across the 250 m map is too far to hear (the hit marker still shows). The Match's judgement is
// written as JudgeShots writes it.
TEST_CASE("client: an own hit sounds at the target: heard near, not across the big map") {
    std::size_t big = 0;
    for (std::size_t i = 0; i < ShippedContent()->arenas.size(); ++i) {
        if (ShippedContent()->arenas[i].id == "kiriyu_extraction_250m") big = i;
    }
    REQUIRE(big != 0);
    for (const std::size_t arena : {std::size_t{0}, big}) {
        CAPTURE(arena);
        Setup setup(1, 4, arena);
        setup.Loaded();
        setup.Frames(60);
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        const K::EntityId rival = PlayerOf(GameWorld(*setup.match), 2);
        REQUIRE(own != 0);
        REQUIRE(rival != 0);
        REQUIRE(setup.Client().Get<PW::PlayerBody>(rival) != nullptr);
        const float apart = GYO::Engine::Math::Length(setup.Client().Get<PW::PlayerBody>(rival)->feet -
                                                      setup.Client().Get<PW::PlayerBody>(own)->feet);
        const auto& cue = setup.presentation->sound.cues[static_cast<std::size_t>(object_fps_pvp::present::SoundCue::HitConfirmed)];
        REQUIRE(cue);
        const bool near = arena == 0;
        REQUIRE((near ? apart < cue->maximumDistance : apart > cue->maximumDistance));
        const std::uint64_t before = SoundsSubmitted(*setup.client);
        K::World& match = GameWorld(*setup.match);
        PW::ShotRecord record;
        record.tick = TickOf(match);
        record.kind = sim::ShotHitKind::Body;
        record.target = rival;
        record.part = PartNamed("body");
        record.damage = 1;
        *match.GetMut<PW::ShotRecord>(own) = record;
        bool marked = false;
        for (int i = 0; i < 20; ++i) {
            setup.Frame();
            marked = marked || HitMarkerColor(setup.Client()).has_value();
        }
        CHECK_MESSAGE(marked, "the hit marker shows near and far");
        if (near) {
            CHECK_MESSAGE(SoundsSubmitted(*setup.client) == before + 1, "[pvp-hit-sound-near] the hit on a near target sounds");
        } else {
            CHECK_MESSAGE(SoundsSubmitted(*setup.client) == before, "[pvp-hit-sound-far] the hit on a far target is not heard");
        }
    }
}

// A cue the sound settings do not write is not played (sound-required declaration 3): the own shot (at the centre) and
// the hit on a near target (where it lands) sound nothing, and the Client runs on; the hit marker still shows.
TEST_CASE("client: a cue the sound settings do not write is not played, and the client runs on") {
    for (const bool written : {true, false}) {
        CAPTURE(written);
        if (!written) {
            setupPresentation = [](PC::PresentationContent& presentation) {
                for (const auto cue : {object_fps_pvp::present::SoundCue::LocalShot, object_fps_pvp::present::SoundCue::HitConfirmed})
                    presentation.sound.cues[static_cast<std::size_t>(cue)].reset();
            };
        }
        Setup setup;
        setupPresentation = nullptr;
        setup.Loaded();
        setup.Frames(60);
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        const K::EntityId rival = PlayerOf(GameWorld(*setup.match), 2);
        REQUIRE(own != 0);
        REQUIRE(rival != 0);
        const std::uint64_t before = SoundsSubmitted(*setup.client);
        K::World& match = GameWorld(*setup.match);
        match.GetMut<PW::PlayerCombat>(own)->lastShotTick = TickOf(match);
        PW::ShotRecord record;
        record.tick = TickOf(match);
        record.kind = sim::ShotHitKind::Body;
        record.target = rival;
        record.part = PartNamed("body");
        record.damage = 1;
        *match.GetMut<PW::ShotRecord>(own) = record;
        bool marked = false;
        for (int i = 0; i < 20; ++i) {
            setup.Frame();
            marked = marked || HitMarkerColor(setup.Client()).has_value();
        }
        CHECK_MESSAGE(marked, "[sound-unwritten-marker] the hit marker shows");
        if (written) {
            CHECK_MESSAGE(SoundsSubmitted(*setup.client) == before + 2, "[sound-unwritten-written] the shot and the hit sound: "
                                                                            << SoundsSubmitted(*setup.client) - before);
        } else {
            CHECK_MESSAGE(SoundsSubmitted(*setup.client) == before, "[sound-unwritten-silent] neither sounds: "
                                                                        << SoundsSubmitted(*setup.client) - before);
        }
    }
}

// Space held jumps again on every landing (the shipped movement rules' hold_jump; playtest 2026-11-26, item 7); let go,
// the player stays down. The press of a tap still jumps once.
TEST_CASE("client: holding Space jumps again on every landing; letting go stops") {
    Setup setup;
    setup.Loaded();
    setup.Frames(60);
    REQUIRE(MatchTables(*ShippedContent()).movement.holdJump);
    // The loading screen gone: a click before it is the screen's, not the game's; after it the game has the pointer.
    setup.Shown();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    const auto takeoffs = [&](const int frames) {
        int count = 0;
        bool grounded = GameWorld(*setup.match).Get<PW::PlayerBody>(own)->grounded != 0;
        for (int i = 0; i < frames; ++i) {
            setup.Frame();
            const bool now = GameWorld(*setup.match).Get<PW::PlayerBody>(own)->grounded != 0;
            if (grounded && !now) ++count;
            grounded = now;
        }
        return count;
    };
    // A jump lasts about 0.52 s (2 x sqrt(2 h / g) at 0.6 m and 18 m/s^2): two seconds held is three or more.
    setup.Next().keys.push_back(Key(I::KeyCode::Space));
    const int held = takeoffs(128);
    CHECK_MESSAGE(held >= 3, "[pvp-hold-jump] two seconds of Space held jumped " << held << " times");
    setup.Next().keys.push_back(Key(I::KeyCode::Space, I::ButtonState::Released));
    setup.Frames(64);
    CHECK_MESSAGE(takeoffs(64) == 0, "[pvp-hold-jump] let go, the player stays down");
    // A tap: one jump.
    setup.Next().keys.push_back(Key(I::KeyCode::Space));
    setup.Frame();
    setup.Next().keys.push_back(Key(I::KeyCode::Space, I::ButtonState::Released));
    CHECK_MESSAGE(takeoffs(128) == 1, "a tap jumps once");
}

// The other players' steps are heard too, where they walk; a crouched walk is silent (playtest 2026-11-26, item 2).
TEST_CASE("client: the other player's steps sound while it walks standing, not while it walks crouched") {
    Setup setup(4);
    setup.Loaded();
    setup.Frames(60);
    const K::EntityId rival = PlayerOf(setup.Client(), 2);
    REQUIRE(rival != 0);
    PW::PlayerInput walk;
    walk.forward = 1.0F;
    walk.present = 1;
    walk.yaw = setup.Sim().Get<PW::PlayerBody>(rival)->yaw;
    walk.Hold(PW::kHoldCrouch, true);
    setup.otherInput = walk;
    // Crouching down and walking two seconds (about three metres): no sound at all (our player stands still).
    setup.Frames(4 * 16);
    const std::uint64_t crouchedBefore = SoundsSubmitted(*setup.client);
    const GYO::Engine::Math::Vec3 crouchedFrom = setup.Client().Get<PW::PlayerBody>(rival)->feet;
    setup.Frames(4 * 128);
    REQUIRE(GYO::Engine::Math::Length(setup.Client().Get<PW::PlayerBody>(rival)->feet - crouchedFrom) > 2.0F);
    CHECK_MESSAGE(SoundsSubmitted(*setup.client) == crouchedBefore, "[pvp-crouch-silent] a crouched walk made no sound");
    // Standing up and walking one more second (three metres, two strides of 1.5): its steps sound.
    walk.Hold(PW::kHoldCrouch, false);
    walk.yaw += 3.14159265F;
    setup.otherInput = walk;
    const std::uint64_t standingBefore = SoundsSubmitted(*setup.client);
    setup.Frames(4 * 64);
    CHECK_MESSAGE(SoundsSubmitted(*setup.client) >= standingBefore + 1, "[pvp-remote-steps] the other player's steps were played");
    setup.otherInput.reset();
}

// A respawn (a new life somewhere else) is a jump, not a walk: the Frame World's copy is at the old place or at the
// new one, never between (port declaration, segment 6, design 3).
TEST_CASE("client: the other player's new life is not blended from where it was") {
    Setup setup(4);
    setup.Loaded();
    setup.Frames(480);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    const K::EntityId rival = PlayerOf(setup.Client(), 2);
    REQUIRE(rival != 0);
    K::World& match = GameWorld(*setup.match);
    const GYO::Engine::Math::Vec3 from = match.Get<PW::PlayerBody>(rival)->feet;
    // Another spawn, far from where it stands.
    GYO::Engine::Math::Vec3 to = from;
    for (const auto& spawn : ShippedContent()->arenas[0].spawns) {
        if (GYO::Engine::Math::Length(spawn.position - from) > GYO::Engine::Math::Length(to - from)) to = spawn.position;
    }
    REQUIRE(GYO::Engine::Math::Length(to - from) > 2.0F);
    match.GetMut<PW::PlayerBody>(rival)->feet = to;
    match.GetMut<PW::PlayerCombat>(rival)->lifeTick = static_cast<std::uint32_t>(TickOf(match));
    int between = 0, atNew = 0;
    for (int i = 0; i < 4 * 20; ++i) {
        setup.Frame();
        const GYO::Engine::Math::Vec3 shown = setup.Client().Get<PW::PlayerBody>(rival)->feet;
        const bool old = GYO::Engine::Math::Length(shown - from) < 0.05F;
        const bool fresh = GYO::Engine::Math::Length(shown - to) < 0.05F;
        if (!old && !fresh) ++between;
        if (fresh) ++atNew;
    }
    CHECK_MESSAGE(between == 0, "[pvp-interp-life] frames between the death place and the spawn: " << between);
    CHECK(atNew > 0);
}

// The first-person parts in the Frame World: one per mesh of the weapon's model and of the arms', each posed in its own
// model's nodes and drawn with its material's texture.
TEST_CASE("client: the first-person weapon and arms are drawn from their own models, poses and textures") {
    Setup setup;
    setup.Loaded();
    setup.Frames(60);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    // Every weapon's parts are there (PoseViewmodel shows the one held): by model asset, the meshes each weapon's models
    // have (an arms' model may be several weapons').
    std::map<std::string, std::size_t> expected;
    std::map<std::string, const GYO::Engine::Model::ModelData*> models;
    std::set<std::string> weaponModels;  // each weapon's own model (the first of two)
    std::set<std::string> armsModels;    // the arms' (the last: a weapon of arms alone, the fists, has it only)
    for (const PC::ViewmodelDefinition& viewmodel : setup.presentation->viewmodels) {
        if (viewmodel.models.empty()) continue;  // a weapon without a first-person model: nothing drawn
        REQUIRE(viewmodel.models.size() <= 2);  // the weapon's and the arms', or the arms' alone
        for (const PC::ViewmodelModel& m : viewmodel.models) {
            expected[m.asset] += m.model->meshes.size();
            models[m.asset] = m.model.get();
        }
        if (viewmodel.models.size() == 2) weaponModels.insert(viewmodel.models[0].asset);
        armsModels.insert(viewmodel.models.back().asset);
    }
    std::map<std::string, std::size_t> parts;
    std::set<std::string> shownWeapons;
    std::set<std::string> images;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* mesh = setup.Client().Get<R::Mesh3d>(id);
        const auto* pose = setup.Client().Get<R::SkinPose>(id);
        if (mesh == nullptr || pose == nullptr || setup.Client().Get<K::ChildOf>(id) == nullptr) continue;
        const auto* model = std::get_if<GYO::Engine::Asset::Handle<GYO::Engine::Model::ModelData>>(&mesh->model);
        REQUIRE(model != nullptr);
        const auto which = models.find(model->Id().Text());
        REQUIRE(which != models.end());
        ++parts[which->first];
        // A shown part (of the weapon held, or the arms) is posed in its own model's nodes (the weapon's and the arms'
        // differ in number); the other weapons' are off the camera's layers.
        const auto* layers = setup.Client().Get<R::RenderLayers>(id);
        REQUIRE(layers != nullptr);
        if (layers->mask != 0U && weaponModels.contains(which->first)) shownWeapons.insert(which->first);
        if (layers->mask != 0U) {
            CHECK_MESSAGE(pose->nodes.size() == which->second->nodes.size(),
                          "[pvp-viewmodel-part-pose] a part posed in another model's nodes: " << pose->nodes.size());
        }
        if (const auto* image = std::get_if<GYO::Engine::Asset::Handle<GYO::Engine::Image::ImageData>>(&mesh->image)) {
            images.insert(image->Id().Text());
        }
    }
    for (const auto& [asset, count] : expected) {
        CAPTURE(asset);
        if (armsModels.contains(asset)) {
            CHECK_MESSAGE(parts[asset] == count, "[pvp-viewmodel-arms-drawn] arms parts: " << parts[asset]);
        } else {
            CHECK_MESSAGE(parts[asset] == count, "[ws-viewmodel-parts] " << parts[asset]);
        }
    }
    CHECK_MESSAGE(shownWeapons.size() == 1U, "[ws-viewmodel-hidden] the weapon held only: " << shownWeapons.size());
    CHECK_MESSAGE(!images.empty(), "[pvp-model-texture-drawn] the parts drawn with their textures");
}

// The viewmodel's recoil (port declaration, segment 6): a shot turns the weapon up, the anchor stays, and it comes back.
TEST_CASE("client: a shot kicks the first-person weapon up and it comes back") {
    Setup setup;
    setup.Loaded();
    setup.Frames(120);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    const PC::ViewmodelDefinition& viewmodel = setup.presentation->viewmodels.front();
    REQUIRE(viewmodel.recoilKickRadians > 0.0F);
    CHECK(PC::RecoilRadians(viewmodel, 0.0) == doctest::Approx(viewmodel.recoilKickRadians));
    CHECK(PC::RecoilRadians(viewmodel, 1.0) < viewmodel.recoilKickRadians * 0.01F);
    // The kicked placement keeps the anchor where it is and turns the weapon's forward up.
    const T::Transform rest = PC::ViewmodelPlacement(viewmodel);
    const T::Transform kicked = PC::ViewmodelPlacement(viewmodel, viewmodel.recoilKickRadians);
    const auto anchorAt = [&viewmodel](const T::Transform& t) { return GYO::Engine::Math::Rotate(t.rotation, viewmodel.anchor) + t.translation; };
    CHECK(GYO::Engine::Math::Length(anchorAt(kicked) - anchorAt(rest)) < 1e-4F);
    // The weapon's forward: what points ahead (+Z, left-handed) at rest.
    const GYO::Engine::Math::Vec3 forward =
        GYO::Engine::Math::Rotate(GYO::Engine::Math::Conjugate(rest.rotation), GYO::Engine::Math::Vec3{0.0F, 0.0F, 1.0F});
    CHECK(GYO::Engine::Math::Rotate(kicked.rotation, forward).y > 0.0F);
    // The weapon's parts in the Frame World.
    const auto partRotationY = [&setup, forward]() -> std::optional<float> {
        for (const K::EntityId id : setup.Client().Entities()) {
            const auto* t = setup.Client().Get<T::Transform>(id);
            const auto* layers = setup.Client().Get<R::RenderLayers>(id);
            if (t != nullptr && layers != nullptr && setup.Client().Get<R::SkinPose>(id) != nullptr &&
                setup.Client().Get<K::ChildOf>(id) != nullptr) {
                return GYO::Engine::Math::Rotate(t->rotation, forward).y;
            }
        }
        return std::nullopt;
    };
    REQUIRE(partRotationY().has_value());
    CHECK(*partRotationY() == doctest::Approx(0.0F).epsilon(1e-4));
    // The loading screen gone: a click before it is the screen's, not the game's; after it the game has the pointer.
    setup.Shown();
    I::MouseButtonInput click;
    click.button = I::MouseButton::Left;
    click.position = {640.0F, 360.0F};
    const auto press = [&](const I::ButtonState state) {
        click.state = state;
        setup.Next().buttons.push_back(click);
        setup.Frame();
    };
    setup.Frames(4);
    press(I::ButtonState::Pressed);  // fires
    press(I::ButtonState::Released);
    setup.Frames(2);
    CHECK_MESSAGE(*partRotationY() > 0.01F, "[pvp-recoil] the weapon turned up after the shot: " << *partRotationY());
    setup.Frames(64);
    CHECK_MESSAGE(*partRotationY() == doctest::Approx(0.0F).epsilon(1e-3), "[pvp-recoil] back at rest a second later: " << *partRotationY());
}

namespace {

// Runs frames until done says so (at most n); an answer may come from another thread (the Gateway, the asset threads).
template <class Done>
bool FramesUntil(Setup& setup, Done done, const int n = 600) {
    for (int i = 0; i < n; ++i) {
        if (done()) return true;
        setup.Frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return done();
}

// Turns this Client's view to yaw by the mouse and waits until its Sim World and the Match both have the own player
// looking there: a case that needs a direction, not its spawn's, turns to it.
bool TurnTo(Setup& setup, K::World& match, const K::EntityId own, const float yaw) {
    setup.Frames(2);
    const float now = setup.Sim().Get<PW::PlayerBody>(own)->yaw;
    setup.Next().motions.push_back(I::MouseMotion{{(yaw - now) / object_fps_pvp::present::MouseRadiansPerCount, 0.0F}, {}});
    const auto at = [&](const K::World& world) { return std::abs(world.Get<PW::PlayerBody>(own)->yaw - yaw) < 1e-3F; };
    return FramesUntil(setup, [&] { return at(setup.Sim()) && at(match); });
}

// Waits until this Client's lead over the newest state of the Match it has is within the rollback's depth. Before that
// (a while after a player joins over latency) its World takes none of the Match's state: it does not see its own player
// die or respawn, and goes on as the life it saw (rebuild-batch-plan's 後続小事, v8-product-pvp-respawn-yaw). A case
// about what a Client does with what it sees over latency starts after it.
void WithinRollback(Setup& setup) {
    const std::uint64_t depth = setup.Sim().Resource<N::NetWorldLink>()->rollbackDepth;
    const auto lead = [&] { return TickOf(setup.Sim()) - setup.Sim().Resource<N::NetReplicaState>()->latestConfirmed.value_or(0); };
    const bool within = FramesUntil(setup, [&] { return lead() <= depth; });
    REQUIRE_MESSAGE(within, "the premise: the Client's lead " << lead() << " within the rollback's depth " << depth);
}

// The Match has this player dead, to respawn ticks from now.
void KillAt(K::World& match, const K::EntityId own, const std::uint64_t ticks) {
    auto combat = match.GetMut<PW::PlayerCombat>(own);
    combat->hp = 0;
    combat->life = sim::LifeState::Dead;
    combat->lifeTick = TickOf(match);
    combat->respawnTick = TickOf(match) + ticks;
}

// Where a user's player looks at the Match, after each of its frames while it is watched (Setup::afterMatchFrame), in
// the life it began with: what the other players are sent.
struct WatchedLife final {
    std::uint32_t life = 0;
    PW::PlayerBody spawn;          // as the life began
    std::uint64_t ticks = 0;       // how many ticks it was watched for
    std::uint64_t turned = 0;      // how many of them it did not look where it began
    PW::PlayerBody away;           // the last of those
    float astray = 0.0F;           // the farthest it went across its spawn's facing, or against it

    void Look(K::World& match, const std::uint64_t user, const std::uint32_t wanted) {
        const K::EntityId player = PlayerOf(match, user);
        if (player == 0) return;
        const PW::PlayerCombat& combat = *match.Get<PW::PlayerCombat>(player);
        const PW::PlayerBody& body = *match.Get<PW::PlayerBody>(player);
        if (combat.lives != wanted || combat.life != sim::LifeState::Alive) return;
        if (life != wanted) {
            life = wanted;
            spawn = body;
        }
        ++ticks;
        const float x = body.feet.x - spawn.feet.x;
        const float z = body.feet.z - spawn.feet.z;
        const float sine = std::sin(spawn.yaw);
        const float cosine = std::cos(spawn.yaw);
        astray = std::max({astray, std::abs(x * cosine - z * sine), -(x * sine + z * cosine)});
        if (std::abs(GYO::Engine::Math::WrapRadians(body.yaw - spawn.yaw)) < 1e-3F && std::abs(body.pitch - spawn.pitch) < 1e-3F) return;
        ++turned;
        away = body;
    }
    [[nodiscard]] std::string Told() const {
        return "spawn yaw " + std::to_string(spawn.yaw) + ", turned in " + std::to_string(turned) + " of " + std::to_string(ticks) +
               " ticks, to yaw " + std::to_string(away.yaw) + " pitch " + std::to_string(away.pitch) + ", astray " + std::to_string(astray);
    }
};

} // namespace

// A player who comes in looks where its spawn does from its first tick at the Match: the controls its Client sends before
// it has seen the player (the view it starts with, 0) turn nobody. Over a link without latency and one of eight frames
// each way, and with the maps' work held back (a slow load).
TEST_CASE("client: a player who joins faces its spawn from its first tick at the Match") {
    for (const auto& [delay, held] : {std::pair{0U, 0}, std::pair{8U, 0}, std::pair{0U, 60}, std::pair{8U, 60}}) {
        CAPTURE(delay);
        CAPTURE(held);
        HeldJobs jobs;
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay, {}, &jobs);
        WatchedLife seen;
        setup.afterMatchFrame = [&] {
            if (setup.frame >= held) {
                while (jobs.RunOne()) {
                }
            }
            seen.Look(GameWorld(*setup.match), 1, 1);
        };
        setup.Shown();
        setup.Frames(60);
        setup.afterMatchFrame = nullptr;
        REQUIRE_MESSAGE(std::abs(seen.spawn.yaw) > 1.0F, "the spawn does not look where a Client's view starts: " << seen.spawn.yaw);
        CHECK_MESSAGE(seen.turned == 0U, "[pvp-join-faces-spawn] " << seen.Told());
        const float to = std::numbers::pi_v<float> / 2;
        CHECK_MESSAGE(TurnTo(setup, GameWorld(*setup.match), PW::OwnPlayer(setup.Sim()), to), "[pvp-join-faces-spawn] then it turns with the view");
    }
}

// So does a player who respawns: what its Client sent before it saw the new life (the old life's view, up or down too, or
// where the mouse turned it while the player was dead, and the keys still held) is the old life's. Forward is held all
// the while: the new life walks the way it faces only. The old life's view turned by the player, left as it spawned, and
// turned only while it was dead.
TEST_CASE("client: a player who respawns faces its spawn from its first tick at the Match, and no control of the old life moves it") {
    enum class Turned { Alive, Never, Dead };
    for (const std::uint32_t delay : {0U, 8U}) {
        for (const Turned turned : {Turned::Alive, Turned::Never, Turned::Dead}) {
            CAPTURE(delay);
            CAPTURE(static_cast<int>(turned));
            Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
            WatchedLife came;
            setup.afterMatchFrame = [&] { came.Look(GameWorld(*setup.match), 1, 1); };
            setup.Shown();
            WithinRollback(setup);
            K::World& match = GameWorld(*setup.match);
            const K::EntityId own = PW::OwnPlayer(setup.Sim());
            REQUIRE(own != 0);
            // A quarter turn and down: where no spawn looks.
            const auto turn = [&] {
                const float quarter = std::numbers::pi_v<float> / 2 / object_fps_pvp::present::MouseRadiansPerCount;
                setup.Next().motions.push_back(I::MouseMotion{{quarter, 0.4F / object_fps_pvp::present::MouseRadiansPerCount}, {}});
            };
            if (turned == Turned::Alive) {
                turn();
                REQUIRE(FramesUntil(setup, [&] { return match.Get<PW::PlayerBody>(own)->pitch > 0.3F; }));
            }
            // The rival where the own player came in: the farthest spawn from it is one that looks the other way.
            match.GetMut<PW::PlayerBody>(PlayerOf(match, 2))->feet = came.spawn.feet;
            setup.Next().keys.push_back(Key(I::KeyCode::W));
            setup.Frames(4);
            const std::uint32_t life = match.Get<PW::PlayerCombat>(own)->lives + 1;
            KillAt(match, own, 60);
            WatchedLife seen;
            setup.afterMatchFrame = [&] { seen.Look(match, 1, life); };
            setup.Frames(30);
            if (turned == Turned::Dead) turn();
            setup.Frames(30 + 60);
            setup.afterMatchFrame = nullptr;
            REQUIRE_MESSAGE(seen.ticks > 40U, "it respawned: " << seen.ticks);
            REQUIRE_MESSAGE(std::cos(seen.spawn.yaw - came.spawn.yaw) < 0.0F, "at a spawn that looks the other way: " << seen.Told());
            CHECK_MESSAGE(seen.turned == 0U, "[pvp-respawn-faces-spawn] " << seen.Told());
            CHECK_MESSAGE(seen.astray < 0.01F, "[pvp-respawn-old-controls] " << seen.Told());
            const PW::PlayerBody& now = *match.Get<PW::PlayerBody>(own);
            CHECK_MESSAGE(std::hypot(now.feet.x - seen.spawn.feet.x, now.feet.z - seen.spawn.feet.z) > 0.1F,
                          "[pvp-respawn-old-controls] the key still held walks the new life");
            CHECK_MESSAGE(TurnTo(setup, match, own, std::numbers::pi_v<float> / 2), "[pvp-respawn-faces-spawn] then it turns with the view");
        }
    }
}

// The trigger pulled while the player is dead is the dead life's: clicks up to the frame that shows the next life fire
// nothing in it, over latency too, and with several frames to a step (a step takes the presses of all of them). The
// button still down then is held, as a button held is anywhere, and no new press: a weapon that is not automatic waits
// for the next one.
TEST_CASE("client: the trigger pulled while dead fires no shot in the next life; a button still down is held, not pressed again") {
    // later: the frames the clicks begin later by (what the last frame before the next life does, press or release).
    for (const auto& [delay, perStep, later, keptDown] :
         {std::tuple{0U, 1, 0, false}, std::tuple{0U, 1, 1, false}, std::tuple{8U, 1, 0, false}, std::tuple{8U, 1, 1, false},
          std::tuple{0U, 3, 0, false}, std::tuple{0U, 3, 1, false}, std::tuple{0U, 1, 0, true}, std::tuple{8U, 1, 0, true}}) {
        CAPTURE(delay);
        CAPTURE(perStep);
        CAPTURE(later);
        CAPTURE(keptDown);
        Setup setup(perStep, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
        setup.Shown();
        WithinRollback(setup);
        K::World& match = GameWorld(*setup.match);
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        REQUIRE(own != 0);
        setup.Frames(4);
        const std::uint32_t shots = match.Get<PW::PlayerCombat>(own)->shots;
        const std::uint32_t life = match.Get<PW::PlayerCombat>(own)->lives + 1;
        KillAt(match, own, 60);
        const auto lives = [&](const PW::PlayerCombat* combat) {
            return combat != nullptr && combat->lives == life && combat->life == sim::LifeState::Alive;
        };
        std::uint32_t pressed = 0;
        std::uint32_t held = 0;
        setup.afterMatchFrame = [&] {
            const PW::PlayerInput* input = match.Get<PW::PlayerInput>(own);
            if (input == nullptr || !lives(match.Get<PW::PlayerCombat>(own))) return;
            pressed += input->Pressed(PW::kPressFire) ? 1U : 0U;
            held += input->Held(PW::kHoldFire) ? 1U : 0U;
        };
        bool down = false;
        const auto click = [&] {
            down = !down;
            I::MouseButtonInput button;
            button.button = I::MouseButton::Left;
            button.state = down ? I::ButtonState::Pressed : I::ButtonState::Released;
            button.position = {640.0F, 360.0F};
            setup.Next().buttons.push_back(button);
            setup.Frame();
        };
        setup.Frames(30 * perStep + later);
        const auto seen = [&] { return lives(setup.Client().Get<PW::PlayerCombat>(PlayerOf(setup.Client(), 1))); };
        REQUIRE(!seen());
        for (int i = 0; i < 300 && !seen(); ++i) {
            keptDown && down ? setup.Frame() : click();
        }
        REQUIRE(seen());
        // A press in the very frame that shows the new life is that life's.
        const std::uint32_t ownPress = !keptDown && down ? 1U : 0U;
        if (ownPress != 0) click();
        setup.Frames(90 * perStep);
        CHECK_MESSAGE(pressed == ownPress, "[pvp-respawn-old-trigger] presses in the new life: " << pressed << ", its own " << ownPress);
        CHECK_MESSAGE(match.Get<PW::PlayerCombat>(own)->shots == shots + ownPress, "[pvp-respawn-old-trigger] a shot of the dead life");
        if (keptDown) {
            CHECK_MESSAGE(held > 0U, "[pvp-respawn-trigger-held] the button still down is held in the new life");
            click();
        }
        click();
        click();
        setup.Frames(30 * perStep);
        CHECK_MESSAGE(match.Get<PW::PlayerCombat>(own)->shots == shots + ownPress + 1, "[pvp-respawn-old-trigger] the next press fires");
    }
}

// The loading waits for both Worlds' maps: the picture made in the Frame World is not enough while the Sim World's
// walls are still being built (its fixed steps have not started).
TEST_CASE("client: the loading screen waits for the Sim World's walls, not only for the Frame World's picture") {
    HeldJobs jobs;
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, &jobs);
    // The two Worlds read the map from one asset store, each at its own apply point, so either may see it complete
    // first (a region may finish loading between them). The Frame World asks for the picture in the frame its map
    // turns Building: the picture is the job asked for after the walls when they were already there (the Sim World
    // runs first in a frame), else the first.
    std::optional<std::size_t> picture;
    REQUIRE(FramesUntil(setup, [&] {
        if (!picture && setup.Client().Resource<PW::MapLoad>()->stage == PW::MapStage::Building) picture = jobs.Waiting() - 1;
        return jobs.Waiting() == 2;
    }));
    REQUIRE(picture);
    REQUIRE(jobs.RunAt(*picture));
    REQUIRE(FramesUntil(setup, [&] { return setup.Client().Resource<PW::MapLoad>()->stage == PW::MapStage::Done; }));
    REQUIRE(setup.Client().Resource<PC::ClientView>()->mapLoad.stage == PW::MapStage::Building);
    for (int i = 0; i < 120; ++i) {
        setup.Frame();
        REQUIRE_MESSAGE(!PC::StatusOf(setup.Client()).ready, "[pvp-loading-sim-walls] not ready before the Sim World's walls");
    }
    CHECK_MESSAGE(setup.Binding("loading") == "地図を組み立てています…",
                  "[pvp-loading-sim-walls] the assets step waits for the walls: " << setup.Binding("loading"));
    REQUIRE(jobs.RunOne());
    CHECK(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).ready; }));
}

// A Client whose Sim World still builds its walls (its fixed steps do not run) while its clock syncs, over a link of
// eight frames each way: the walls come when it is 8 to 9.5 ticks behind the sync's target (under the snap margin;
// a clock sync that kept syncing while the World did not step left it there to catch up at 1.05), or after 150
// frames. E pressed as soon as the game shows must still reach the Match (the inputs it sends are not late).
TEST_CASE("client: walls built while the clock syncs, latency eight frames: E pressed as the game shows reaches the Match") {
    HeldJobs jobs;
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 8, {}, &jobs);
    const auto behind = [&] {
        const auto* clock = setup.Sim().Resource<N::ClockSync>();
        return clock != nullptr && clock->lastError >= 8.0 && clock->lastError <= 9.5;
    };
    for (int i = 0; i < 150 && !behind(); ++i) setup.Frame();
    // The case's premise: the walls come after the connection could sync (its RTT measured), the Sim World not stepping.
    REQUIRE(setup.client->Generating("Sim"));
    REQUIRE_MESSAGE(setup.Sim().Resource<N::ClockSync>()->rttTicks >= 16.0,
                    "the clock has its RTT (eight frames each way) before the walls: " << setup.Sim().Resource<N::ClockSync>()->rttTicks);
    REQUIRE(FramesUntil(setup, [&] {
        while (jobs.RunOne()) {
        }
        return !setup.client->Generating("Sim") && !setup.client->Generating("Frame");
    }));
    setup.Shown();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    std::set<std::uint64_t> pressedAt;
    setup.afterMatchFrame = [&] {
        const PW::PlayerInput* input = GameWorld(*setup.match).Get<PW::PlayerInput>(own);
        if (input != nullptr && input->Pressed(PW::kPressInteract)) pressedAt.insert(TickOf(GameWorld(*setup.match)));
    };
    setup.Next().keys.push_back(Key(I::KeyCode::E));
    setup.Frame();
    setup.Next().keys.push_back(Key(I::KeyCode::E, I::ButtonState::Released));
    setup.Frames(40);
    setup.afterMatchFrame = nullptr;
    CHECK_MESSAGE(pressedAt.size() == 1, "[pvp-interact-after-walls] E pressed as the game shows is a press at the Match: " << pressedAt.size());
}

// The Match plays another arena than the one the Client starts with (a Match reached by its address): a World plays one
// arena, so the game is built again on the Match's (big-map declaration 15.3).
TEST_CASE("client: a game whose Match plays another arena is built again on it") {
    Setup setup(1, 4, 1);
    const object_fps_pvp::sim::ArenaContent& played = ShippedContent()->arenas[1];
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().arena == played.id; }),
                    "[pvp-arena-again] the game is built again on the Match's arena");
    setup.Loaded();
    setup.Frames(240);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    REQUIRE(setup.Sim().Resource<PW::GameRules>()->arena.id == played.id);
    CHECK_MESSAGE(setup.Client().Resource<PW::GameRules>()->arena.id == played.id, "[pvp-frame-arena] the Frame World's rules");
    const std::uint64_t matchWalls = GameWorld(*setup.match).Resource<PW::GameRules>()->wallsDigest;
    CHECK(setup.Sim().Resource<PW::GameRules>()->wallsDigest == matchWalls);
    CHECK(setup.Client().Resource<PW::GameRules>()->wallsDigest == matchWalls);
    CHECK(PC::StatusOf(setup.Client()).mismatch.empty());
    const object_fps_pvp::data::ArenaMap map = ShippedMapOf(played);
    bool drawn = false;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* mesh = setup.Client().Get<R::Mesh3d>(id);
        if (mesh != nullptr && ShowsPalette(*mesh, map)) drawn = true;
    }
    CHECK_MESSAGE(drawn, "[pvp-frame-arena] the played arena's picture is drawn");
}

// The Match plays another team rule than the one the Client starts with (it has both): a World plays one team rule, so
// the game is built again on the Match's (map-is-map declaration 2.3); a team rule of the same id with other rules
// cannot be played.
TEST_CASE("client: a game whose Match plays another team rule is built again on it; the same one with other rules, or another character, is left") {
    {
        // Two team rules of other interaction rules: survival and second.
        auto two = WithReachTeamRules("survival", "second");
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, two, *two->FindTeamRules("second"));
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().teamRules == "second"; }),
                        "[pvp-team-rules-again] the game is built again on the Match's team rule");
        setup.Loaded();
        setup.Frames(120);
        CHECK(PC::StatusOf(setup.Client()).playing);
        CHECK(setup.Sim().Resource<PW::ActiveRules>()->teamRulesId == "second");
        CHECK(setup.Sim().Resource<PW::ContentMismatch>()->reason.empty());
    }
    {
        // The Client's survival has other rules than the Match's: it cannot play it, and goes back with the reason.
        const auto other = OtherRules();
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, other, 0, ShippedContent());
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }),
                        "[pvp-team-rules-left] a team rule with other rules is not played");
        CHECK_MESSAGE(setup.Screen().status.find("の規則が Match と違います") != std::string::npos, "[pvp-team-rules-left] " << setup.Screen().status);
    }
    {
        // Another character (the user's decision U1): not played again, back with the reason.
        auto other = std::make_shared<PW::GameContent>(*ShippedContent());
        other->characterDigest ^= 1;
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, other, 0, ShippedContent());
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }),
                        "[pvp-character-left] a game of another character is not played");
        CHECK_MESSAGE(setup.Screen().status.find("キャラクター") != std::string::npos, setup.Screen().status);
    }
}

// The doors (interact-door declaration section 8) in the shipped survival on pvp_arena: its one door (scene id 1) at
// the hinge (14, 0, 4), facing +Z, its leaf along +X. The own player is put by the Match 0.45 m before the leaf,
// looking at it along +Z (its view turned there: TurnTo).
TEST_CASE("client: a door looked at within reach is prompted; E opens it, its picture swings and it is heard; shut again, too") {
    Setup setup;
    setup.Shown();
    constexpr K::EntityId door = PW::SceneEntity(1);
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    REQUIRE(TurnTo(setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = {14.5F, 0.0F, 4.0F - 0.5F};
    const auto prompt = [&] { return setup.Client().Resource<PC::FocusCard>()->action; };
    const auto shown = [&]() -> const PC::ShownDoor& {
        const auto& doors = setup.Client().Resource<PC::ClientDoors>()->doors;
        const auto found = doors.find(door);
        REQUIRE(found != doors.end());
        return found->second;
    };
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return prompt() == "[E] 開ける"; }), "[pvp-door-prompt] looking at the shut door: " << prompt());
    CHECK(shown().turned == 0.0F);
    REQUIRE(shown().picture != 0);
    // A door the Match is not sending (net's NotReceiving at the Sim World) is not prompted.
    setup.Sim().Insert(door, GYO::Engine::Net::NotReceiving{});
    CHECK_MESSAGE(FramesUntil(setup, [&] { return prompt().empty(); }), "[pvp-door-prompt-receiving] not sent: no prompt");
    REQUIRE(static_cast<bool>(setup.Sim().Remove<GYO::Engine::Net::NotReceiving>(door)));
    REQUIRE(FramesUntil(setup, [&] { return prompt() == "[E] 開ける"; }));
    // Something else in front of the door (any collider the view meets first, as at the Match): not the door's prompt.
    {
        constexpr K::EntityId screen = 6'000'002;
        const float eye = object_fps_pvp::sim::EyeHeight(setup.Sim().Resource<PW::GameRules>()->characters.Player().bodySize, false);
        setup.Sim().Insert(screen, GYO::Engine::Physics3d::Collider{GYO::Engine::Physics3d::Shape{GYO::Engine::Physics3d::Cuboid{{0.3F, 0.3F, 0.05F}}}});
        setup.Sim().Insert(screen, T::Transform{GYO::Engine::Math::Vec3{14.5F, eye, 4.0F - 0.25F}});
        CHECK_MESSAGE(FramesUntil(setup, [&] { return prompt().empty(); }), "[pvp-door-prompt-first-hit] the view meets another collider first");
        REQUIRE(setup.Sim().Despawn(screen));
        REQUIRE(FramesUntil(setup, [&] { return prompt() == "[E] 開ける"; }));
    }
    // E: the Match opens it; the picture swings to it over the presentation's time, and it is heard once (the player
    // stands still: no other sound).
    const std::uint64_t soundsBefore = SoundsSubmitted(*setup.client);
    setup.Next().keys.push_back(Key(I::KeyCode::E));
    setup.Frame();
    setup.Next().keys.push_back(Key(I::KeyCode::E, I::ButtonState::Released));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return shown().state && shown().state->open == 1; }), "the Match opened the door");
    CHECK(match.Get<PW::DoorState>(door)->open == 1);
    bool between = false;
    REQUIRE(FramesUntil(setup, [&] {
        between = between || (shown().turned > 0.0F && shown().turned < 1.0F);
        return shown().turned == 1.0F;
    }));
    CHECK_MESSAGE(between, "[pvp-door-swing] the picture swings: it is between shut and open for a while");
    const PW::DoorShape& shape = *match.Get<PW::DoorShape>(door);
    const T::Transform* picture = setup.Client().Get<T::Transform>(shown().picture);
    REQUIRE(picture != nullptr);
    CHECK_MESSAGE(picture->translation.x == shape.hinge.x, "[pvp-door-swing] the picture turns about the hinge");
    CHECK(picture->rotation.y == doctest::Approx(PW::DoorTurn(shape, 1.0F).y));
    CHECK_MESSAGE(SoundsSubmitted(*setup.client) == soundsBefore + 1, "[pvp-door-sound] opening is heard once: " << SoundsSubmitted(*setup.client) - soundsBefore);
    // The open leaf is not before the player any more: nothing to do with what it looks at.
    CHECK_MESSAGE(prompt().empty(), "[pvp-door-prompt] " << prompt());
    // Shut again at the Match: heard once, the picture swings back.
    match.GetMut<PW::DoorState>(door)->open = 0;
    REQUIRE(FramesUntil(setup, [&] { return shown().turned == 0.0F; }));
    CHECK_MESSAGE(SoundsSubmitted(*setup.client) == soundsBefore + 2, "[pvp-door-sound] shutting is heard once: " << SoundsSubmitted(*setup.client) - soundsBefore);
    CHECK_MESSAGE(prompt() == "[E] 開ける", "[pvp-door-prompt] " << prompt());
}

// The items on the ground (inventory-i2 declaration 4.10) in the shipped survival on pvp_arena: a box of 60 nails lies at
// (7.0, 0, 5.0). The own player (entering with a Nailer and four full pockets, the other two filled here) is put by the Match 1 m before it along
// +Z (its view turned there: TurnTo) and looks down at it with the mouse: the box is drawn where it lies and prompted as not fitting; its
// pockets emptied, as one to pick up; E picks it up and the prompt goes.
namespace {
// The own player put 1 m before the box of nail ammunition at (7, 0, 5), looking down at its top (eye 1.6 m, top
// 0.12 m), with no room for it (the two pockets it entered with free, slots 8 and 9, filled at the Match): the box.
K::EntityId LookAtGroundBox(Setup& setup) {
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    K::EntityId filling = 6'500'001;
    for (const std::uint32_t slot : {8U, 9U}) {
        match.Insert(filling, PW::Item{*PW::FindItem(*match.Resource<PW::GameRules>(), "nail_ammo")});
        match.Insert(filling, PW::ItemIn{own, slot});
        match.Insert(filling, PW::Stack{60});
        ++filling;
    }
    K::EntityId box = 0;
    for (const K::EntityId id : match.Keys<PW::OnGround>()) {
        if (match.Get<PW::OnGround>(id)->position.x == 7.0F) box = id;
    }
    REQUIRE(box != 0);
    REQUIRE(TurnTo(setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = {7.0F, 0.0F, 5.0F - 1.0F};
    const float down = std::atan2(1.6F - 0.12F, 1.0F);
    setup.Next().motions.push_back(I::MouseMotion{{0.0F, down / 0.0025F}, {}});
    setup.Frame();
    return box;
}
} // namespace

TEST_CASE("client: an item on the ground is drawn and prompted, as not fitting when it would not; E picks it up") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const K::EntityId box = LookAtGroundBox(setup);
    const auto prompt = [&] { return setup.Client().Resource<PC::FocusCard>()->action; };
    const auto info = [&] { return setup.Client().Resource<PC::FocusCard>()->info; };
    // The card (focus-card declaration 3.5): the action on its line, the item's name and count under it.
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return prompt() == "持ちきれない"; }), "[pu-prompt] six full pockets: " << prompt());
    CHECK_MESSAGE(info() == std::vector<std::string>{"釘 ×60"}, "[pvp-focus-card-pickup-info] its name and count");
    // The card on the HUD: its action and its info line are two of the HUD's text pictures (gone with the card below).
    const std::size_t withCard = TextPictures(setup.Client());
    REQUIRE_MESSAGE(setup.Client().Get<GYO::Engine::Render::Mesh3d>(box) != nullptr, "[pu-prompt] the box is drawn at the Frame World");
    // Its colour is its file's look (focus-card declaration 3.1), the presentation's: nail_ammo's 0.75, 0.6, 0.2.
    const auto color = setup.Client().Get<GYO::Engine::Render::Mesh3d>(box)->color;
    CHECK_MESSAGE((color.r == 191 && color.g == 153 && color.b == 51), "[pvp-item-look-drawn] " << int(color.r) << " " << int(color.g) << " " << int(color.b));
    CHECK_MESSAGE(setup.Client().Get<T::GlobalTransform>(box) != nullptr, "[pu-drawn] the box has its GlobalTransform (mesh_render draws only those)");
    REQUIRE(setup.Client().Get<T::Transform>(box) != nullptr);
    CHECK_MESSAGE(setup.Client().Get<T::Transform>(box)->translation.x == doctest::Approx(7.0F), "[pu-prompt] drawn where it lies");
    CHECK(setup.Client().Get<T::Transform>(box)->translation.z == doctest::Approx(5.0F));
    // The pockets emptied (at the Match): it fits.
    std::vector<K::EntityId> pockets;
    for (const K::EntityId id : *match.Get<PW::HeldItems>(own)) {
        if (match.Get<PW::Stack>(id) != nullptr) pockets.push_back(id);
    }
    REQUIRE(pockets.size() == 6);
    for (const K::EntityId id : pockets) REQUIRE(match.Despawn(id));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return prompt() == "[E] 拾う"; }), "[pu-prompt] room: " << prompt());
    CHECK_MESSAGE(info() == std::vector<std::string>{"釘 ×60"}, "[pvp-focus-card-pickup-info]");
    match.GetMut<PW::Stack>(box)->count = 40;
    CHECK_MESSAGE(FramesUntil(setup, [&] { return info() == std::vector<std::string>{"釘 ×40"}; }), "[pvp-focus-card-pickup-info] its count alone changed");
    // E: the Match picks it up; nothing on the ground before the player: no prompt.
    setup.Next().keys.push_back(Key(I::KeyCode::E));
    setup.Frame();
    setup.Next().keys.push_back(Key(I::KeyCode::E, I::ButtonState::Released));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::ItemIn>(box) != nullptr; }), "the Match picked it up");
    CHECK(match.Get<PW::ItemIn>(box)->holder == own);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return setup.Client().Get<GYO::Engine::Render::Mesh3d>(box) == nullptr; }),
                  "[pu-prompt] picked up: no longer drawn on the ground");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return prompt().empty(); }), "[pu-prompt] nothing before the player: " << prompt());
    CHECK_MESSAGE(info().empty(), "[pvp-focus-card-clear] no target: no info");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return TextPictures(setup.Client()) + 2 == withCard; }),
                  "[pvp-focus-card-drawn] the action and the info line drawn, then not: " << withCard << " " << TextPictures(setup.Client()));
}

// Without the interface's texts or the card's settings (focus-card declaration 3.3, 3.4): the focus is the box all the
// same; without the texts the card says nothing, without the settings it is written but not drawn.
TEST_CASE("client: without the interface's texts the focus card says nothing; without its settings it is not drawn") {
    std::size_t shipped = 0;
    for (const int variant : {0, 1, 2}) {
        CAPTURE(variant);
        if (variant == 1) setupPresentation = [](PC::PresentationContent& presentation) { presentation.lines = {}; };
        if (variant == 2) setupPresentation = [](PC::PresentationContent& presentation) { presentation.focusCard = {}; };
        Setup setup;
        setupPresentation = nullptr;
        setup.Shown();
        const K::EntityId box = LookAtGroundBox(setup);
        const auto& card = [&]() -> const PC::FocusCard& { return *setup.Client().Resource<PC::FocusCard>(); };
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return card().target == std::optional<K::EntityId>{box}; }), "the box in focus");
        setup.Frames(5);
        if (variant == 0) {
            CHECK(card().action == "持ちきれない");
            shipped = TextPictures(setup.Client());
            continue;
        }
        REQUIRE(shipped != 0);
        if (variant == 1) {
            CHECK_MESSAGE(card().action.empty(), "[pvp-focus-card-no-lines] " << card().action);
            CHECK_MESSAGE(card().info.empty(), "[pvp-focus-card-no-lines] no info without the action");
        } else {
            CHECK_MESSAGE(card().action == "持ちきれない", "[pvp-focus-card-no-settings] written: " << card().action);
        }
        CHECK_MESSAGE(TextPictures(setup.Client()) + 2 == shipped, "[pvp-focus-card-not-drawn] " << shipped << " " << TextPictures(setup.Client()));
    }
}

namespace {

// The keys and pages the inventory's cases use (below).
bool CanvasShown(Setup& setup, std::string_view canvas);
void TapTab(Setup& setup);
void TapE(Setup& setup);

} // namespace

namespace {

// A pack with nails in it 1 m before the own player, which looks at its middle (another pack worn, its pockets free): the
// box at x = 7 made one (a Match-made item: its id the Match's). Its prompt's lines.
constexpr const char* kPackPrompt = "[E] 調べる　長押し 拾う";
constexpr const char* kPackFullPrompt = "[E] 調べる　持ちきれない";
struct PackBefore final {
    K::EntityId own = 0;
    K::EntityId pack = 0;
    K::EntityId nails = 7'400'001;
    K::EntityId worn = 7'400'002;
};
PackBefore LookAtPack(Setup& setup) {
    PackBefore at;
    K::World& match = GameWorld(*setup.match);
    at.own = PW::OwnPlayer(setup.Sim());
    REQUIRE(at.own != 0);
    for (const K::EntityId id : match.Keys<PW::OnGround>()) {
        if (match.Get<PW::OnGround>(id)->position.x == 7.0F) at.pack = id;
    }
    REQUIRE(at.pack != 0);
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    const PW::OnGround lying = *match.Get<PW::OnGround>(at.pack);
    match.Remove<PW::Stack>(at.pack);
    match.Insert(at.pack, PW::Item{*PW::FindItem(rules, "pack_basic")});
    match.Insert(at.pack, lying);
    match.Insert(at.nails, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    match.Insert(at.nails, PW::ItemIn{at.pack, 1});
    match.Insert(at.nails, PW::Stack{25});
    const auto wear = std::ranges::find_if(rules.characters.Player().equipmentSlots, &object_fps_pvp::sim::EquipmentSlot::wear) - rules.characters.Player().equipmentSlots.begin() + 1;
    match.Insert(at.worn, PW::Item{*PW::FindItem(rules, "pack_basic")});
    match.Insert(at.worn, PW::ItemIn{at.own, static_cast<std::uint32_t>(wear)});
    REQUIRE(TurnTo(setup, match, at.own, 0.0F));
    match.GetMut<PW::PlayerBody>(at.own)->feet = {7.0F, 0.0F, 5.0F - 1.0F};
    // Down at the pack's middle (eye 1.6 m, middle 0.25 m, 1 m ahead).
    setup.Next().motions.push_back(I::MouseMotion{{0.0F, std::atan2(1.6F - 0.25F, 1.0F) / 0.0025F}, {}});
    setup.Frame();
    return at;
}
// The character's slots nails go in, all full or free again.
void FillPockets(Setup& setup, const K::EntityId own, const bool full) {
    K::World& match = GameWorld(*setup.match);
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    for (std::uint32_t slot = 1; slot <= rules.characters.Player().equipmentSlots.size(); ++slot) {
        if (!object_fps_pvp::sim::GoesIn(rules.items[*PW::FindItem(rules, "nail_ammo")], rules.characters.Player().equipmentSlots[slot - 1])) continue;
        const K::EntityId id = 7'400'100 + slot;
        if (!full && match.Alive(id)) match.Despawn(id);
        if (!full || PW::ItemInSlot(match, own, slot) != 0) continue;
        match.Insert(id, PW::Item{*PW::FindItem(rules, "nail_ammo")});
        match.Insert(id, PW::ItemIn{own, slot});
        match.Insert(id, PW::Stack{60});
    }
}
void ELet(Setup& setup, const bool down) {
    setup.Next().keys.push_back(Key(I::KeyCode::E, down ? I::ButtonState::Pressed : I::ButtonState::Released));
    setup.Frame();
}
// The frames of a step each that a length of seconds lasts (a frame and a step are one in these cases).
constexpr int FramesOf(const double seconds) {
    const double frames = seconds * 1e9 / static_cast<double>(kStep);
    const int whole = static_cast<int>(frames);
    return whole < frames ? whole + 1 : whole;
}
const PC::FocusCard& CardOf(Setup& setup) { return *setup.Client().Resource<PC::FocusCard>(); }
// How much of the hold's ring is drawn as done (0: no ring): the share of its strokes that are opaque.
float RingDone(Setup& setup) {
    std::size_t all = 0;
    std::size_t done = 0;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* shape = setup.Client().Get<GYO::Engine::Render::Shape2d>(id);
        if (shape == nullptr || shape->vertices.size() < 48U * 4U) continue;
        for (const auto& vertex : shape->vertices) {
            // On the ring (ui/focus_card.json: 28 across, 6 thick).
            const float from = std::hypot(vertex.position.x, vertex.position.y);
            if (from < 24.0F || from > 32.0F) return 0.0F;
            ++all;
            if (vertex.color.a == 255) ++done;
        }
    }
    return all == 0 ? 0.0F : static_cast<float>(done) / static_cast<float>(all);
}

} // namespace

// A pack on the ground (the user's 2026-12-24): tapped, E opens and searches it; held, it is picked up whole. The card says
// both, whether it is searched or not.
TEST_CASE("client: a pack on the ground: the card says both; tapped, E searches it and opens the inventory, however often; held, it is picked up") {
    // The ring in a colour whose components differ (shipped: white).
    setupPresentation = [](PC::PresentationContent& presentation) { presentation.focusCard.layout->hold.color = {0.2F, 0.4F, 0.6F}; };
    Setup setup;
    setupPresentation = nullptr;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const PackBefore at = LookAtPack(setup);
    const auto prompt = [&] { return CardOf(setup).action; };
    // The card (focus-card declaration 3.8): the action from its line, the pack's name under it.
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return prompt() == kPackPrompt; }), "[pvp-open-prompt] not searching it: " << prompt());
    CHECK_MESSAGE(CardOf(setup).info == std::vector<std::string>{"バックパック"}, "[pvp-i4s-prompt] its name");
    ELet(setup, true);
    setup.Frames(3);
    CHECK_MESSAGE(match.Get<PW::Searching>(at.own)->holder == 0U, "[pvp-open-tap] not at the press");
    CHECK_FALSE(CanvasShown(setup, "inventory"));
    ELet(setup, false);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::Searching>(at.own)->holder == at.pack; }), "[pvp-open-tap] the Match: the own player searches it");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400), "[pvp-open-ground-opens] and the inventory opens");
    // One worn already, and nails in this one, as its Client knows once they are found: into a pocket all the same.
    REQUIRE(FramesUntil(setup, [&] { return match.Get<PW::Revealed>(at.own)->Has(at.pack, at.nails); }, 400));
    setup.Frames(20);
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return !CanvasShown(setup, "inventory"); }, 400));
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }));
    CHECK_MESSAGE(prompt() == kPackPrompt, "[pvp-open-prompt] [pvp-pack-full-prompt] while it is searched too: " << prompt());
    TapE(setup);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400), "[pvp-open-ground-opens] again: open again");
    CHECK_MESSAGE(match.Get<PW::OnGround>(at.pack) != nullptr, "[pvp-open-e-never-picks] it still lies there");
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return !CanvasShown(setup, "inventory"); }, 400));
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }));

    // The pockets full: not into the one worn; none worn, it is put on.
    FillPockets(setup, at.own, true);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return prompt() == kPackFullPrompt; }), "[pvp-pack-full-prompt] [pvp-pack-not-nested] room only in the one worn: " << prompt());
    const PW::ItemIn on = *match.Get<PW::ItemIn>(at.worn);
    REQUIRE(match.Despawn(at.worn));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return prompt() == kPackPrompt; }), "[pvp-i4s-prompt] [pvp-pack-full-prompt] none worn: " << prompt());
    match.Insert(at.worn, PW::Item{*PW::FindItem(*match.Resource<PW::GameRules>(), "pack_basic")});
    match.Insert(at.worn, on);
    REQUIRE(FramesUntil(setup, [&] { return prompt() == kPackFullPrompt; }));
    // Held where it does not fit: no ring, no pickup; let go, it opens.
    ELet(setup, true);
    setup.Frames(FramesOf(0.8));
    CHECK_MESSAGE(RingDone(setup) == 0.0F, "[pvp-open-no-room] no ring");
    CHECK_FALSE(CanvasShown(setup, "inventory"));
    ELet(setup, false);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400), "[pvp-open-no-room] let go: it opens");
    CHECK(match.Get<PW::OnGround>(at.pack) != nullptr);
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return !CanvasShown(setup, "inventory"); }, 400));
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }));

    FillPockets(setup, at.own, false);
    REQUIRE(FramesUntil(setup, [&] { return prompt() == kPackPrompt; }));
    // Held: the ring fills, then it is picked up; let go after it, nothing opens.
    ELet(setup, true);
    setup.Frames(2);
    CHECK_MESSAGE(RingDone(setup) == 0.0F, "[pvp-open-ring] a tap shows none");
    setup.Frames(FramesOf(0.2));
    const float half = RingDone(setup);
    CHECK_MESSAGE((half > 0.4F && half < 0.75F), "[pvp-open-ring] about half of it: " << half);
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* ring = setup.Client().Get<GYO::Engine::Render::Shape2d>(id);
        if (ring == nullptr || ring->vertices.size() < 48U * 4U) continue;
        const auto colour = ring->vertices.front().color;
        CHECK_MESSAGE((colour.r == 51 && colour.g == 102 && colour.b == 153), "[pvp-open-ring] in its colour");
        const auto centre = setup.Client().Get<T::Transform>(id)->translation;
        CHECK_MESSAGE((centre.x == 0.0F && centre.y == 0.0F), "[pvp-open-ring] around the crosshair");
    }
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::ItemIn>(at.pack) != nullptr; }), "[pvp-pack-full-pocket] picked up");
    CHECK_MESSAGE((match.Get<PW::ItemIn>(at.pack)->holder == at.own && match.Get<PW::ItemIn>(at.pack)->slot != on.slot && *match.Get<PW::ItemIn>(at.nails) == PW::ItemIn{at.pack, 1}),
                  "[pvp-pack-full-pocket] into a pocket, the nails in it");
    ELet(setup, false);
    setup.Frames(FramesOf(1.2));
    CHECK_MESSAGE(RingDone(setup) == 0.0F, "[pvp-open-ring] gone");
    CHECK_MESSAGE(CardOf(setup).notice.empty(), "[pvp-open-failed] it came: " << CardOf(setup).notice);
    CHECK_FALSE_MESSAGE(CanvasShown(setup, "inventory"), "[pvp-open-once]");
}

// A hold that comes to nothing says so and does nothing: not picked up, not opened.
TEST_CASE("client: a hold at a pack ended by another focus, by a page or by another's taking it says so, and neither picks up nor opens it") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const PackBefore at = LookAtPack(setup);
    const auto prompted = [&] { return FramesUntil(setup, [&] { return CardOf(setup).action == kPackPrompt; }); };
    REQUIRE_MESSAGE(prompted(), CardOf(setup).action);
    const auto nothingCame = [&](const std::string& what) {
        CAPTURE(what);
        CHECK_MESSAGE(match.Get<PW::Searching>(at.own)->holder == 0U, "[pvp-open-ends] not searched");
        CHECK_MESSAGE(RingDone(setup) == 0.0F, "[pvp-open-ends] no ring");
    };
    SUBCASE("looked away") {
        ELet(setup, true);
        setup.Frames(FramesOf(0.2));
        REQUIRE(RingDone(setup) > 0.0F);
        setup.Next().motions.push_back(I::MouseMotion{{0.0F, -1.2F / 0.0025F}, {}});
        CHECK_MESSAGE(FramesUntil(setup, [&] { return CardOf(setup).notice == "拾うのをやめた"; }, 10), "[pvp-open-says] " << CardOf(setup).notice);
        setup.Frames(FramesOf(0.6));
        ELet(setup, false);
        setup.Frames(20);
        nothingCame("looked away");
        CHECK(match.Get<PW::OnGround>(at.pack) != nullptr);
        CHECK_FALSE(CanvasShown(setup, "inventory"));
        CHECK_MESSAGE(FramesUntil(setup, [&] { return CardOf(setup).notice.empty(); }, FramesOf(1.1)), "[pvp-open-says] then no more");
    }
    SUBCASE("the inventory opened") {
        ELet(setup, true);
        setup.Frames(FramesOf(0.2));
        TapTab(setup);
        setup.Frames(FramesOf(0.6));
        ELet(setup, false);
        setup.Frames(20);
        CHECK(CanvasShown(setup, "inventory"));
        nothingCame("a page");
        CHECK_MESSAGE(match.Get<PW::OnGround>(at.pack) != nullptr, "[pvp-open-ends] under a page nothing is picked up");
    }
    SUBCASE("another took it") {
        ELet(setup, true);
        setup.Frames(FramesOf(0.1));
        const K::EntityId rival = PlayerOf(match, 2);
        REQUIRE(rival != 0);
        match.Remove<PW::OnGround>(at.pack);
        match.Insert(at.pack, PW::ItemIn{rival, 8});
        CHECK_MESSAGE(FramesUntil(setup, [&] { return !CardOf(setup).notice.empty(); }, FramesOf(0.3)), "[pvp-open-says]");
        CHECK_MESSAGE(CardOf(setup).notice == "その物はもうない", "[pvp-open-says] " << CardOf(setup).notice);
        ELet(setup, false);
        setup.Frames(20);
        nothingCame("taken");
        CHECK(match.Get<PW::ItemIn>(at.pack)->holder == rival);
    }
}

// The round trip (100 ms each way): E tapped again before the first one is answered asks to search again, not to pick up (the
// Match's second-E rule of before took it as a pickup).
TEST_CASE("client: with a slow link, E tapped again and again at a pack only opens it") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 6);
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const PackBefore at = LookAtPack(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CardOf(setup).action == kPackPrompt; }), CardOf(setup).action);
    for (int tap = 0; tap < 3; ++tap) TapE(setup);
    REQUIRE(FramesUntil(setup, [&] { return match.Get<PW::Searching>(at.own)->holder == at.pack; }));
    setup.Frames(60);
    CHECK_MESSAGE(match.Get<PW::OnGround>(at.pack) != nullptr, "[pvp-open-e-never-picks] it lies there");
    CHECK_MESSAGE(CanvasShown(setup, "inventory"), "[pvp-open-ground-opens]");
}

// A corpse in focus (inventory-i4-corpse-search declaration 4.5): the card says E searches it; no info line. E searches it
// and opens the inventory (v8-product-pvp-corpse-open, the user's A); closed (nothing in it: all found), the card says the same
// and E opens it again. A lines file without the search's line leaves the card's action empty (focus-card declaration 3.3).
TEST_CASE("client: a corpse is prompted to search; E searches it and opens the inventory; closed, E opens it again; its line left out, nothing") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    const PW::PlayerBody& body = *match.Get<PW::PlayerBody>(own);
    const float facing = std::cos(body.yaw);
    REQUIRE(std::abs(facing) > 0.99F);
    // Nothing else in front: the items on the ground at x = 7 go.
    std::vector<K::EntityId> lying;
    for (const K::EntityId id : match.Keys<PW::OnGround>()) {
        if (std::abs(match.Get<PW::OnGround>(id)->position.x - 7.0F) < 1.5F) lying.push_back(id);
    }
    for (const K::EntityId id : lying) match.Despawn(id);
    match.GetMut<PW::PlayerBody>(own)->feet = {7.0F, 0.0F, 5.0F - 1.0F * facing};
    // A corpse 1 m ahead, lying as the own player faces (a Match-made entity: its id the Match's).
    const K::EntityId corpse = 7'300'001;
    match.Insert(corpse, PW::Corpse{.character = 0, .user = 9'000, .at = {7.0F, 0.0F, 5.0F}, .yaw = body.yaw, .tick = 0});
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Sim().Get<GYO::Engine::Transform::Transform>(corpse) != nullptr; }),
                    "the Sim World has the corpse and its box");
    // Down at the middle of its box (eye 1.6 m).
    const GYO::Engine::Math::Vec3 middle = setup.Sim().Get<GYO::Engine::Transform::Transform>(corpse)->translation;
    const float ahead = std::abs(middle.z - match.Get<PW::PlayerBody>(own)->feet.z);
    const float down = std::atan2(1.6F - middle.y, ahead);
    setup.Next().motions.push_back(I::MouseMotion{{0.0F, down / 0.0025F}, {}});
    setup.Frame();
    const auto prompt = [&] { return setup.Client().Resource<PC::FocusCard>()->action; };
    const auto info = [&] { return setup.Client().Resource<PC::FocusCard>()->info; };
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return prompt() == "[E] 調べる"; }), "[pvp-i4cs-prompt] not searching it: " << prompt());
    CHECK_MESSAGE(info().empty(), "[pvp-i4cs-prompt] no info line");
    setup.Next().keys.push_back(Key(I::KeyCode::E));
    setup.Frame();
    setup.Next().keys.push_back(Key(I::KeyCode::E, I::ButtonState::Released));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::Searching>(own)->holder == corpse; }), "the Match: the own player searches it");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400), "[pvp-corpse-opens] the same press opens the inventory");
    TapTab(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !CanvasShown(setup, "inventory"); }, 400), "Tab closes it");
    CHECK_MESSAGE(match.Get<PW::Searching>(own)->holder == corpse, "closed, a search done stays");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return prompt() == "[E] 調べる"; }), "[pvp-corpse-prompt] while it is searched too: " << prompt());
    CHECK_MESSAGE(info().empty(), "[pvp-i4cs-prompt] no info line");
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }), "the game has the pointer again");
    TapE(setup);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400), "[pvp-corpse-opens] E again: open again");
    CHECK_MESSAGE(match.Get<PW::Searching>(own)->holder == corpse, "still searched");
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return !CanvasShown(setup, "inventory"); }, 400));
    REQUIRE(FramesUntil(setup, [&] { return prompt() == "[E] 調べる"; }));
    // Without the search's line: nothing to say.
    setup.Client().ResourceMut<PC::InterfaceLines>()->lines.texts[static_cast<std::size_t>(object_fps_pvp::present::UiLine::Search)].reset();
    CHECK_MESSAGE(FramesUntil(setup, [&] { return prompt().empty(); }), "[pvp-i4cs-prompt] the line left out: " << prompt());
    CHECK_MESSAGE(setup.Client().Resource<PC::FocusCard>()->target == std::optional<K::EntityId>{corpse}, "the corpse is still the focus");
}

// The drop key (inventory-i4-move declaration 4.7): G asks the Match to drop what is in the own player's hand; with
// nothing in hand (the fists) it asks nothing. The Match's ledger keeps each request it was asked, by its number.
TEST_CASE("client: G drops the item in hand at the Match; with the fists in hand it asks nothing") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    const std::uint32_t slot = match.Get<PW::ActiveItem>(own)->slot;
    REQUIRE(slot != 0);
    K::EntityId inHand = 0;
    for (const K::EntityId id : *match.Get<PW::HeldItems>(own)) {
        if (match.Get<PW::ItemIn>(id)->slot == slot) inHand = id;
    }
    REQUIRE(inHand != 0);
    const auto asked = [&match]() -> std::size_t {
        const auto* kept = match.Resource<PW::ItemRequestRecord>()->KeptOf(1);
        return kept == nullptr ? 0 : kept->size();
    };
    REQUIRE(asked() == 0U);
    const auto pressG = [&setup] {
        setup.Next().keys.push_back(Key(I::KeyCode::G));
        setup.Frame();
        setup.Next().keys.push_back(Key(I::KeyCode::G, I::ButtonState::Released));
        setup.Frame();
    };
    pressG();
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::OnGround>(inHand) != nullptr; }), "[pvp-i4m-drop-key] G: the Match dropped it");
    CHECK_MESSAGE(asked() == 1U, "[pvp-i4m-drop-key] one request");
    CHECK(!match.Resource<PW::ItemRequestRecord>()->KeptOf(1)->front().refused);
    // The hand empties (S6'); then G asks nothing.
    REQUIRE(FramesUntil(setup, [&] { return setup.Sim().Get<PW::ActiveItem>(own)->slot == 0; }));
    setup.Frames(30);
    CHECK_MESSAGE(asked() == 1U, "[pvp-i4m-drop-key] one press, one request: " << asked());
    pressG();
    setup.Frames(30);
    CHECK_MESSAGE(asked() == 1U, "[pvp-i4m-drop-fists] the fists in hand: no request");
}

TEST_CASE("client: the door is the arena's: core PvP on pvp_arena shows it; an arena without one has no door to show and no prompt") {
    // The user's decision (map-is-map declaration 0.1): a scene object is the map's, whatever rules the match plays.
    {
        Setup core;
        core.Shown();
        CHECK_MESSAGE(FramesUntil(core, [&] { return !core.Client().Resource<PC::ClientDoors>()->doors.empty(); }),
                      "[pvp-map-is-map] core PvP on pvp_arena shows its door");
    }
    Setup setup(1, 4, BareArena());
    setup.Shown();
    setup.Frames(30);
    CHECK_MESSAGE(setup.Client().Resource<PC::ClientDoors>()->doors.empty(), "[pvp-door-prompt] no door on an arena without one");
    CHECK(setup.Client().Resource<PC::FocusCard>()->action.empty());
}

// The arena's map drawn region by region (big-map declaration section 15, L5): one Mesh3d per region of the played
// arena's map, each the region's model (read while the Frame World generated), with the region's box, and the 3D
// camera culled by the visibility Module.
TEST_CASE("client: the arena is drawn as one Mesh3d per region of its map, each with its box, culled per camera") {
    Setup setup(1, 4, 1);
    const object_fps_pvp::sim::ArenaContent& played = ShippedContent()->arenas[1];
    REQUIRE(FramesUntil(setup, [&] { return setup.Screen().arena == played.id; }));
    setup.Loaded();
    setup.Frames(240);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    const auto pictures = object_fps_pvp::data::RegionPictures(ShippedMapOf(played));
    REQUIRE(!pictures.empty());
    std::size_t regions = 0;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* mesh = setup.Client().Get<R::Mesh3d>(id);
        if (mesh == nullptr) continue;
        // The region's model is handed to the render World: drawn once, its vertices are only on the GPU.
        const auto* handed = std::get_if<std::shared_ptr<R::HandedModel>>(&mesh->model);
        if (handed == nullptr || *handed == nullptr) continue;
        const auto* box = setup.Client().Get<R::Aabb>(id);
        REQUIRE(box != nullptr);
        for (const auto& region : pictures) {
            if (box->local.minimum.x != region.bounds.minimum.x || box->local.minimum.z != region.bounds.minimum.z) continue;
            ++regions;
            CHECK_MESSAGE(box->local.maximum.x == region.bounds.maximum.x, "[pvp-region-box] the region's box");
            CHECK_MESSAGE(((*handed)->Taken() && (*handed)->Model()->meshes.front().positions.empty()),
                          "[pvp-region-handed] the region's model is handed over and its vertices taken once drawn");
            // What the render World drew for the entity: the region's own triangles.
            std::uint32_t indices = 0;
            for (const auto& item : setup.client->World("Render").GetWorld().Resource<R::Extracted3dItems>()->items) {
                if (item.entity == id) indices = item.indexCount;
            }
            CHECK_MESSAGE(indices == region.model->meshes.front().indices.size(), "[pvp-region-model] the region's faces: " << indices);
        }
    }
    CHECK_MESSAGE(regions == pictures.size(), "[pvp-region-meshes] one Mesh3d per region of the map: " << regions);
    bool culledList = false;
    for (const K::EntityId id : setup.Client().Entities()) {
        if (setup.Client().Get<GYO::Engine::Camera::Camera3d>(id) != nullptr && setup.Client().Get<R::CulledEntities>(id) != nullptr) {
            culledList = true;
        }
    }
    CHECK_MESSAGE(culledList, "[pvp-region-culled] the visibility Module checks the 3D camera");
}

// The loading's warm-up waits for the meshes mesh_render has not made yet (its bytes a frame), as for skipped draws.
TEST_CASE("client: the loading screen waits while meshes wait for their frame") {
    Setup setup;
    std::uint64_t shown = 0;
    // Meshes waiting all along, nothing skipped. Until the own player comes no frame is shown (so the warm-up's limit
    // of frames, counted in frames shown, is not spent however slow the machine is); then frames are shown, and still
    // it is not ready.
    ++shown;
    REQUIRE(FramesUntil(setup, [&] {
        setup.Client().SetResource(PC::DrawnFrames{true, shown, 0, 3});
        return PC::StatusOf(setup.Client()).playing;
    }));
    for (int i = 0; i < 30; ++i) {
        setup.Client().SetResource(PC::DrawnFrames{true, ++shown, 0, 3});
        setup.Frame();
        REQUIRE_MESSAGE(!PC::StatusOf(setup.Client()).ready, "[pvp-loading-waits-meshes] not ready while meshes wait (frame " << shown << ")");
    }
    REQUIRE_MESSAGE(FramesUntil(setup, [&] {
                        setup.Client().SetResource(PC::DrawnFrames{true, ++shown, 0, 0});
                        return PC::StatusOf(setup.Client()).ready;
                    }),
                    "[pvp-loading-waits-meshes] ready once none waits");
}

// The regions' pictures made on several threads (one job per region): every region drawn, in region order.
TEST_CASE("client: a map's regions made on several threads are all drawn, in region order") {
    auto started = GYO::Engine::Threads::WorkerPool::Start({.name = "test pictures", .threadCount = 4});
    REQUIRE(static_cast<bool>(started));
    WA::WorkerPoolExecutor jobs(*started);
    const auto* town = ShippedContent()->Find("kiriyu_town_graybox");
    REQUIRE(town != nullptr);
    const std::size_t index = static_cast<std::size_t>(town - ShippedContent()->arenas.data());
    {
        Setup setup(1, 4, index, std::nullopt, {}, std::nullopt, {}, 0, {}, &jobs);
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().arena == town->id; }), "[pvp-arena-again]");
        setup.Loaded();
        const auto pictures = object_fps_pvp::data::RegionPictures(ShippedMapOf(*town));
        REQUIRE(pictures.size() == 4);
        std::vector<GYO::Engine::Math::Aabb> drawn;
        for (const K::EntityId id : setup.Client().Entities()) {  // ascending: the order they were made in
            const auto* mesh = setup.Client().Get<R::Mesh3d>(id);
            const auto* box = setup.Client().Get<R::Aabb>(id);
            if (mesh != nullptr && box != nullptr && std::holds_alternative<std::shared_ptr<R::HandedModel>>(mesh->model)) drawn.push_back(box->local);
        }
        REQUIRE_MESSAGE(drawn.size() == pictures.size(), "[pvp-regions-parallel] every region: " << drawn.size());
        for (std::size_t i = 0; i < drawn.size(); ++i) {
            CAPTURE(i);
            CHECK_MESSAGE((drawn[i].minimum.x == pictures[i].bounds.minimum.x && drawn[i].minimum.z == pictures[i].bounds.minimum.z),
                          "[pvp-regions-parallel] in region order");
        }
    }
}

TEST_CASE("client: the other player's stand-in goes when it leaves; closing tells the Match at once") {
    // Seat rules that keep no seat (the shipped ones keep it until the game ends).
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, HoldContent(0.0));
    setup.Loaded();
    setup.Frames(120);
    const K::EntityId rival = PlayerOf(setup.Client(), 2);
    REQUIRE(rival != 0);
    const GYO::Engine::Math::Vec3 at = setup.Client().Get<PW::PlayerBody>(rival)->feet;
    REQUIRE(BodiesAt(setup.Client(), at) > 0);
    // The other Client closes, as the program does when its window closes: the Match drops it in a few frames.
    auto* service = setup.other->Buffer().Find<N::NetService>();
    REQUIRE(service != nullptr);
    service->Close();
    service->Flush(service->Now(), N::Stamp{});
    setup.other.reset();
    // The Frame World's copy goes after the Sim World's player: when the timeline passes the tick it left at.
    int simGone = -1, frameGone = -1;
    for (int i = 0; i < 20; ++i) {
        setup.Frame();
        if (simGone < 0 && !setup.Sim().Alive(rival)) simGone = i;
        if (frameGone < 0 && !setup.Client().Alive(rival)) frameGone = i;
    }
    CHECK_MESSAGE((simGone >= 0 && frameGone > simGone), "[pvp-interp-despawn] the copy goes after the Sim World's player: sim " << simGone << ", frame " << frameGone);
    CHECK_MESSAGE(PlayerOf(GameWorld(*setup.match), 2) == 0, "the Match took the player off without waiting for the timeout");
    CHECK_MESSAGE(PlayerOf(setup.Client(), 2) == 0, "[pvp-frame-mirror] the Frame World's copy went with the Sim World's player");
    CHECK(BodiesAt(setup.Client(), at) == 0);
}

// The rest of what the presentation reads, beside what a ContentFolder has (the weapons among it): the sound settings
// and the shipped sounds' folder, the interface's files, the skies, the controls and the content's index.
void CopyPresentationFiles(const ContentFolder& folder) {
    const std::filesystem::path root(PVP_CONTENT_ROOT);
    for (const char* sub : {"audio", "ui", "skies", "controls"}) {
        std::filesystem::copy(root / sub, folder.root / sub, std::filesystem::copy_options::recursive);
    }
    std::filesystem::copy_file(root / "content.json", folder.root / "content.json");
}

// A cue audio/sfx.json does not write is left out, and LoadPresentation names it for the caller to tell once
// (sound-required declaration section 3); the product content leaves nothing out.
TEST_CASE("client: the presentation reads without a cue its sound settings do not write, and names it") {
    std::string error;
    const auto shipped = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK_MESSAGE(shipped->leftOut.empty(), "[sound-abandoned-none] the product content leaves nothing out");
    ContentFolder folder;
    const std::filesystem::path root(PVP_CONTENT_ROOT);
    CopyPresentationFiles(folder);
    std::string text = ContentFolder::ReadText(root / "audio" / "sfx.json");
    const std::string landing = "\"landing\": {";
    const auto begin = text.find(landing);
    REQUIRE(begin != std::string::npos);
    const auto end = text.find("},", begin);
    REQUIRE(end != std::string::npos);
    text.erase(begin, end + 2 - begin);
    folder.Write("audio/sfx.json", text);
    const auto presentation = PC::LoadPresentation(folder.root.string(), error);
    REQUIRE_MESSAGE(presentation.has_value(), error);
    CHECK_FALSE(presentation->sound.cues[static_cast<std::size_t>(object_fps_pvp::present::SoundCue::Landing)]);
    REQUIRE(presentation->leftOut.size() == 1);
    CHECK_MESSAGE(presentation->leftOut.front() == folder.root.string() + "/audio/sfx.json does not write the cue landing (it is not played)",
                  "[sound-abandoned-named] " << presentation->leftOut.front());
}

// Sound settings that write only their version have no groups: no sound with a group is played, the weapons' event
// sounds included (the main session's ruling v8-arch-gyo2-sound-groups-absent; the weapons' side is the viewmodel's
// load, unarmed-punch), and the Client starts with them.
TEST_CASE("client: sound settings without groups sound none of the weapons' event sounds, and the client starts") {
    ContentFolder folder;
    CopyPresentationFiles(folder);
    folder.Write("audio/sfx.json", "{\"version\": 7}");
    std::string error;
    const auto presentation = PC::LoadPresentation(folder.root.string(), error);
    REQUIRE_MESSAGE(presentation.has_value(), "[pvp-sound-groups-absent] " << error);
    CHECK_FALSE(presentation->sound.groups);
    std::size_t sounded = 0;
    for (const PC::ViewmodelDefinition& viewmodel : presentation->viewmodels) {
        CHECK_MESSAGE(viewmodel.reloadSound.clip.empty(), "[pvp-sound-groups-absent] no reload sound");
        CHECK_MESSAGE(!viewmodel.shotSound, "[pvp-sound-groups-absent] no shot sound");
    }
    // The shipped weapons do sound (two of them, the fists aside), so the check above is about the groups.
    const auto shipped = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    for (const PC::ViewmodelDefinition& viewmodel : shipped->viewmodels) sounded += viewmodel.shotSound ? 1 : 0;
    CHECK_MESSAGE(sounded == 2, "[pvp-sound-groups-absent] the shipped weapons' shots sound: " << sounded);
    // The Client runs with them: the game reaches its first frames and plays without a sound.
    setupPresentation = [&](PC::PresentationContent& loaded) { loaded = *presentation; };
    Setup setup;
    setupPresentation = nullptr;
    setup.Loaded();
    const std::uint64_t before = SoundsSubmitted(*setup.client);
    setup.Frames(60);
    CHECK_MESSAGE(SoundsSubmitted(*setup.client) == before, "[pvp-sound-groups-absent] nothing is sounded");
}

// The interface's texts, the focus card and the items' looks are the presentation's (focus-card declaration 3.3, 3.4,
// 3.1): the shipped files read whole; without the texts or the card's settings the presentation loads and names each.
TEST_CASE("client: the presentation reads the interface's texts, the focus card's settings and every item's look") {
    std::string error;
    const auto shipped = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK_MESSAGE(object_fps_pvp::present::LeftOut(shipped->lines).empty(), "[pvp-presentation-lines] every line");
    CHECK_MESSAGE(shipped->focusCard.layout.has_value(), "[pvp-presentation-focus-card]");
    std::vector<std::string> looked;
    for (const auto& look : shipped->itemLooks) looked.push_back(look.id);
    CHECK_MESSAGE(looked == (std::vector<std::string>{"nailer_v2", "nail_ammo", "patchwood_ak", "rifle_ammo", "pack_basic"}),
                  "[pvp-presentation-item-looks] each item's, in the table's order");
    for (const char* file : {"lines.json", "focus_card.json"}) {
        ContentFolder folder;
        CopyPresentationFiles(folder);
        std::filesystem::remove(folder.root / "ui" / file);
        const auto presentation = PC::LoadPresentation(folder.root.string(), error);
        REQUIRE_MESSAGE(presentation.has_value(), "[pvp-presentation-ui-absent] " << file << ": " << error);
        REQUIRE_MESSAGE(presentation->leftOut.size() == 1, "[pvp-presentation-ui-absent] " << file);
        CHECK_MESSAGE(presentation->leftOut.front().find(folder.root.string() + "/ui/" + file + " is not there") == 0,
                      "[pvp-presentation-ui-absent] " << presentation->leftOut.front());
    }
}

// audio/sfx.json not there while the content has weapons (required-assets-fix declaration G5, with the sound-required
// ruling v8-arch-gyo2-sound-groups-absent): the presentation loads and names the file once, the weapons load without
// their sounds, and the game plays: a click fires at the Match, and the shot sounds nothing. With the file there, the
// same shot sounds (so the silence is the file's).
TEST_CASE("client: no sound settings while there are weapons: the game plays, a shot fires silently, the file is told") {
    std::string error;
    const auto shipped = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    ContentFolder folder;
    CopyPresentationFiles(folder);
    std::filesystem::remove(folder.root / "audio" / "sfx.json");
    const auto presentation = PC::LoadPresentation(folder.root.string(), error);
    REQUIRE_MESSAGE(presentation.has_value(), "[pvp-sfx-absent-weapons] " << error);
    REQUIRE(presentation->leftOut.size() == 1);
    CHECK_MESSAGE(presentation->leftOut.front() == folder.root.string() + "/audio/sfx.json is not there (the sounds are left out)",
                  "[pvp-sfx-absent-weapons] " << presentation->leftOut.front());
    CHECK_FALSE(presentation->sound.groups);
    REQUIRE_FALSE(presentation->viewmodels.empty());
    CHECK_MESSAGE(presentation->viewmodels.size() == shipped->viewmodels.size(), "[pvp-sfx-absent-weapons] every weapon loads");
    for (const PC::ViewmodelDefinition& viewmodel : presentation->viewmodels) {
        CHECK_MESSAGE(viewmodel.reloadSound.clip.empty(), "[pvp-sfx-absent-weapons] no reload sound");
        CHECK_MESSAGE(!viewmodel.shotSound, "[pvp-sfx-absent-weapons] no shot sound");
    }
    for (const bool there : {true, false}) {
        CAPTURE(there);
        setupPresentation = [&](PC::PresentationContent& loaded) { loaded = there ? *shipped : *presentation; };
        Setup setup;
        setupPresentation = nullptr;
        setup.Loaded();
        setup.Frames(120);
        REQUIRE_MESSAGE(PC::StatusOf(setup.Client()).playing, "[pvp-sfx-absent-weapons] the game plays");
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        REQUIRE(own != 0);
        // The loading screen gone: a click before it is the screen's, not the game's; after it the game has the pointer.
        setup.Shown();
        I::MouseButtonInput click;
        click.button = I::MouseButton::Left;
        click.position = {640.0F, 360.0F};
        const auto press = [&](const I::ButtonState state) {
            click.state = state;
            setup.Next().buttons.push_back(click);
            setup.Frame();
        };
        setup.Frames(4);
        const std::uint32_t shots = GameWorld(*setup.match).Get<PW::PlayerCombat>(own)->shots;
        const std::uint64_t before = SoundsSubmitted(*setup.client);
        press(I::ButtonState::Pressed);  // fires
        press(I::ButtonState::Released);
        setup.Frames(20);
        CHECK_MESSAGE(GameWorld(*setup.match).Get<PW::PlayerCombat>(own)->shots == shots + 1, "[pvp-sfx-absent-weapons] the shot reached the Match");
        if (there) {
            CHECK_MESSAGE(SoundsSubmitted(*setup.client) > before, "[pvp-sfx-absent-weapons] with the file the shot sounds");
        } else {
            CHECK_MESSAGE(SoundsSubmitted(*setup.client) == before, "[pvp-sfx-absent-weapons] without it nothing is sounded: "
                                                                         << SoundsSubmitted(*setup.client) - before);
        }
    }
}

// Every weapon's first person is placed by its definition: at rest turned by its rotation, its anchor at its offset.
// A weapon's clip of an event (the first of its row): the test needs the row.
const PC::ViewmodelClip& ClipOf(const PC::ViewmodelDefinition& viewmodel, const std::string_view event) {
    const std::vector<PC::ViewmodelClip>* clips = viewmodel.ClipsOf(event);
    REQUIRE_MESSAGE(clips != nullptr, "no clip for " << event);
    return clips->front();
}
// Every clip of a weapon's events.
std::vector<const PC::ViewmodelClip*> EveryClip(const PC::ViewmodelDefinition& viewmodel) {
    std::vector<const PC::ViewmodelClip*> every;
    for (const auto& [event, clips] : viewmodel.clips) {
        for (const PC::ViewmodelClip& clip : clips) every.push_back(&clip);
    }
    return every;
}

TEST_CASE("client: every weapon's first-person placement is its definition's rotation, with the anchor at the offset") {
    std::string error;
    const auto presentation = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(presentation.has_value(), error);
    REQUIRE(!presentation->viewmodels.empty());
    for (const PC::ViewmodelDefinition& viewmodel : presentation->viewmodels) {
        if (viewmodel.models.empty()) continue;  // nothing drawn, nothing placed
        CAPTURE(viewmodel.models.front().asset);
        const T::Transform placement = PC::ViewmodelPlacement(viewmodel);
        for (const Math::Vec3 axis : {Math::Vec3{1, 0, 0}, Math::Vec3{0, 1, 0}, Math::Vec3{0, 0, 1}}) {
            CHECK(Math::Length(Math::Rotate(placement.rotation, axis) - Math::Rotate(viewmodel.rotation, axis)) < 1e-5F);
        }
        CHECK(Math::Length(Math::Rotate(placement.rotation, viewmodel.anchor) + placement.translation - viewmodel.offset) < 1e-4F);
    }
}

// The weapon's model, the arms' and a clip file per role are read through the catalog; each clip moves every model, and
// a node the weapon's and the arms' models both have is in the same place in both (the arms hold the weapon).
TEST_CASE("client: the first-person arms follow the weapon's clip files, bound by name") {
    std::string error;
    const auto presentation = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(presentation.has_value(), error);
    REQUIRE(!presentation->viewmodels.empty());
    for (const PC::ViewmodelDefinition& viewmodel : presentation->viewmodels) {
    if (viewmodel.models.empty()) continue;  // nothing drawn
    CAPTURE(viewmodel.models.front().asset);
    const std::size_t count = viewmodel.models.size();
    REQUIRE(count <= 2);  // the weapon's and the arms', or the arms' alone
    CHECK(ClipOf(viewmodel, PC::kViewmodelIdle).wrap == GYO::Engine::Model::Wrap::Loop);
    // The nodes the weapon's and the arms' models share, by name (none: a weapon whose parts hang from its own nodes, or
    // the arms alone).
    std::vector<std::pair<std::uint32_t, std::uint32_t>> shared;
    if (count == 2) {
        const GYO::Engine::Model::ModelData& weapon = *viewmodel.models[0].model;
        const GYO::Engine::Model::ModelData& arms = *viewmodel.models[1].model;
        for (std::uint32_t n = 0; n < weapon.nodes.size(); ++n) {
            if (const auto other = arms.FindNode(weapon.nodes[n].name)) shared.emplace_back(n, *other);
        }
    }
    REQUIRE_FALSE(viewmodel.clips.empty());
    for (const PC::ViewmodelClip* clip : EveryClip(viewmodel)) {
        CAPTURE(clip->asset);
        REQUIRE(clip->source != nullptr);
        CHECK(clip->source->meshes.empty());  // a clip file: its skeleton and clip only
        CHECK(clip->Duration() > 0.0F);
        std::vector<Math::Matrix4> first;
        std::size_t moved = 0;  // the frames where a node of the weapon or the arms is not where it starts
        for (int step = 0; step <= 8; ++step) {
            const float t = clip->Duration() * static_cast<float>(step) / 8.0F;
            std::vector<GYO::Engine::Model::LocalTransform> sampled(clip->source->nodes.size());
            GYO::Engine::Model::SampleClip(clip->source->nodes, clip->source->clips[clip->clip], t, GYO::Engine::Model::Wrap::Clamp, sampled);
            std::vector<std::vector<Math::Matrix4>> posedModels(count);
            for (std::size_t i = 0; i < count; ++i) PC::PoseViewmodelModel(*viewmodel.models[i].model, clip->bindings[i], sampled, posedModels[i]);
            // Each bound node is where the clip file itself puts it (so the anchor, found in the clip file, is the
            // weapon's node too).
            std::vector<Math::Matrix4> own(clip->source->nodes.size());
            GYO::Engine::Model::ComputeModelSpace(clip->source->nodes, sampled, own);
            std::size_t off = 0;
            for (std::size_t i = 0; i < count; ++i) {
                const std::vector<Math::Matrix4>& posed = posedModels[i];
                for (const auto& b : clip->bindings[i]) {
                    if (std::memcmp(&posed[b.target], &own[b.source], sizeof(Math::Matrix4)) != 0) ++off;
                }
            }
            CHECK_MESSAGE(off == 0, "[pvp-viewmodel-as-clip] t " << t << ": " << off << " bound nodes away from the clip file's pose");
            std::size_t differ = 0;
            for (const auto& [w, a] : shared) {
                if (std::memcmp(&posedModels[0][w], &posedModels[1][a], sizeof(Math::Matrix4)) != 0) ++differ;
            }
            CHECK_MESSAGE(differ == 0, "[pvp-viewmodel-arms] t " << t << ": " << differ << " shared nodes apart");
            std::vector<Math::Matrix4> both;
            for (const std::vector<Math::Matrix4>& posed : posedModels) both.insert(both.end(), posed.begin(), posed.end());
            if (step == 0) {
                first = both;
            } else if (std::memcmp(both.data(), first.data(), both.size() * sizeof(Math::Matrix4)) != 0) {
                ++moved;
            }
        }
        // The clip plays: the models move over it.
        CHECK_MESSAGE(moved > 0, "[pvp-viewmodel-clip-moves] nothing moves over the clip");
    }
    }
}

// A clip file whose nodes miss a joint of the model's skin, or put a node under another parent, cannot drive it.
TEST_CASE("client: a clip file binds to the first-person models only with every skin joint, each under its parent") {
    namespace M = GYO::Engine::Model;
    const auto node = [](const char* name, const std::uint32_t parent) {
        M::Node n;
        n.name = name;
        n.parent = parent;
        return n;
    };
    M::ModelData target;
    target.nodes = {node("Armature", M::kNoParent), node("root_j", 0), node("hand_j", 1), node("Mesh", 0)};
    M::Skin skin;
    skin.joints = {1, 2};
    skin.inverseBindMatrices.resize(2);
    target.skins.push_back(skin);
    std::string error;
    {
        const std::vector<M::Node> source = {node("Armature", M::kNoParent), node("root_j", 0), node("hand_j", 1)};
        const auto bound = PC::BindViewmodelNodes(source, target, error);
        REQUIRE_MESSAGE(bound.has_value(), error);
        CHECK(bound->size() == 3);
    }
    {
        const std::vector<M::Node> source = {node("Armature", M::kNoParent), node("root_j", 0)};
        CHECK_MESSAGE(!PC::BindViewmodelNodes(source, target, error).has_value(), "[pvp-viewmodel-bind-joint] a skin joint left unbound");
        CHECK_MESSAGE(error.find("hand_j") != std::string::npos, error);
    }
    {
        // hand_j under Armature in the clip's nodes, under root_j in the model's.
        const std::vector<M::Node> source = {node("Armature", M::kNoParent), node("root_j", 0), node("hand_j", 0)};
        CHECK_MESSAGE(!PC::BindViewmodelNodes(source, target, error).has_value(), "[pvp-viewmodel-bind-parent] bound under another parent");
        CHECK_MESSAGE(error.find("hand_j") != std::string::npos, error);
    }
    {
        // root_j at the top of the clip's nodes, under Armature in the model's.
        const std::vector<M::Node> source = {node("root_j", M::kNoParent), node("hand_j", 0), node("Armature", M::kNoParent)};
        CHECK_MESSAGE(!PC::BindViewmodelNodes(source, target, error).has_value(), "[pvp-viewmodel-bind-root] a root bound under a parent");
        CHECK_MESSAGE(error.find("root_j") != std::string::npos, error);
    }
    {
        // The clip file's root scaled by 100 where the model's is not (one exported in centimetres, the other in
        // metres): the copied values would put the model 100 times off. A rounding difference is not one.
        std::vector<M::Node> source = {node("Armature", M::kNoParent), node("root_j", 0), node("hand_j", 1)};
        source[1].rest.scale = {1.0F, 0.9999995F, 1.0F};
        REQUIRE_MESSAGE(PC::BindViewmodelNodes(source, target, error).has_value(), error);
        source[0].rest.scale = {100.0F, 100.0F, 100.0F};
        CHECK_MESSAGE(!PC::BindViewmodelNodes(source, target, error).has_value(), "[pvp-viewmodel-bind-scale] another rest scale bound");
        CHECK_MESSAGE(error.find("Armature") != std::string::npos, error);
    }
}

// The models draw their own materials: every texture a shipped model's file names (by a path from the file) is an
// image of the catalog whose file is there, and the character, the arms and both weapons have theirs.
TEST_CASE("client: every texture a shipped model names is an image of the catalog") {
    namespace AS = GYO::Engine::Asset;
    auto content = AS::ReadContent(PVP_CONTENT_ROOT);
    REQUIRE_MESSAGE(content.has_value(), GYO::Engine::Base::Describe(content.error()));
    struct Paths final : AS::ContentPathIndex {
        std::map<std::string, std::vector<AS::AssetId>> ids;
        std::span<const AS::AssetId> IdsAt(const std::string_view path) const override {
            const auto found = ids.find(std::string(path));
            return found == ids.end() ? std::span<const AS::AssetId>{} : std::span<const AS::AssetId>(found->second);
        }
    } paths;
    std::map<std::string, const AS::CatalogEntry*> byId;
    for (const AS::Catalog& catalog : content->catalogs) {
        for (const AS::CatalogEntry& entry : catalog.assets) {
            paths.ids[entry.path].push_back(entry.id);
            byId[entry.id.Text()] = &entry;
        }
    }
    std::map<std::string, std::size_t> textured;
    for (const auto& [id, entry] : byId) {
        if (entry->type != "model") continue;
        CAPTURE(id);
        GYO::Engine::Model::FbxLoader loader;
        const auto settings = loader.ParseSettings(entry->settings);
        REQUIRE(settings.has_value());
        if (!settings->textures) continue;
        std::ifstream in(std::string(PVP_CONTENT_ROOT) + "/" + entry->path, std::ios::binary);
        const std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::vector<std::byte> bytes(raw.size());
        std::memcpy(bytes.data(), raw.data(), raw.size());
        AS::LoadContext context(entry->id, entry->path, bytes.size(), &paths);
        const auto model = loader.Load(bytes, *settings, context);
        REQUIRE(model.has_value());
        for (const AS::DeclaredReference& reference : context.References()) {
            CAPTURE(reference.writtenPath);
            CHECK_MESSAGE(!reference.failure.has_value(), "[pvp-model-textures] " << AS::ToString(*reference.failure));
            if (reference.failure) continue;
            const auto image = byId.find(reference.id.Text());
            REQUIRE(image != byId.end());
            CHECK(image->second->type == "image");
            CHECK(std::filesystem::exists(std::filesystem::path(PVP_CONTENT_ROOT) / reference.path));
        }
        for (const auto& material : model->materials) {
            if (!material.baseColorTexture.empty()) ++textured[id];
        }
        // A model read with its textures has them.
        CHECK_MESSAGE(textured[id] > 0, "[pvp-model-textures] no material of it names a texture");
    }
}

// ---- Changing weapons (weapon-switch declaration 4.3)

// While a player changes weapons, the first person plays the weapon in hand's Hide over the change's put-away span,
// then the new one's Draw over its take-out span, each stretched to the rules' time as the reload is.
TEST_CASE("client: a change of weapons plays Hide, then Draw, each stretched over its span; then the weapon's own clips") {
    std::string error;
    const auto presentation = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(presentation.has_value(), error);
    std::size_t played = 0;
    for (const PC::ViewmodelDefinition& viewmodel : presentation->viewmodels) {
        // The guns: each has Hide and Draw (the fists have neither, H1).
        if (viewmodel.ClipsOf(PC::kViewmodelHide) == nullptr || viewmodel.ClipsOf(PC::kViewmodelDraw) == nullptr) continue;
        ++played;
        CAPTURE(viewmodel.models.front().asset);
        const PC::ViewmodelClip& hide = ClipOf(viewmodel, PC::kViewmodelHide);
        const PC::ViewmodelClip& draw = ClipOf(viewmodel, PC::kViewmodelDraw);
        sim::AnimationInput input;
        input.lifeSeconds = 0.0;
        input.seconds = 10.25;
        input.hideStart = 10.0;
        input.hideEnd = 11.0;
        PC::ViewmodelPick pick = PC::ViewmodelClipAt(viewmodel, input);
        CHECK_MESSAGE(pick.clip == &hide, "[ws-clip-hide]");
        CHECK_MESSAGE(std::abs(pick.seconds - 0.25F * hide.Duration()) < 1e-5F, "[ws-clip-stretch] a quarter of the way");
        CHECK_MESSAGE(pick.abandoned.empty(), "[pvp-viewmodel-abandoned] none");
        // Even mid-reload or right after a shot: the change comes first.
        input.reloadStart = 9.5;
        input.reloadEnd = 12.0;
        input.shotSeconds = 10.2;
        CHECK_MESSAGE(PC::ViewmodelClipAt(viewmodel, input).clip == &hide, "[ws-clip-hide] before the reload and the shot");
        input = sim::AnimationInput{};
        input.seconds = 21.5;
        input.drawStart = 21.0;
        input.drawEnd = 23.0;
        pick = PC::ViewmodelClipAt(viewmodel, input);
        CHECK_MESSAGE(pick.clip == &draw, "[ws-clip-draw]");
        CHECK_MESSAGE(std::abs(pick.seconds - 0.25F * draw.Duration()) < 1e-5F, "[ws-clip-stretch] the draw over its span");
        // Taken out: the idle.
        input.seconds = 23.0;
        CHECK_MESSAGE(PC::ViewmodelClipAt(viewmodel, input).clip == &ClipOf(viewmodel, PC::kViewmodelIdle), "[ws-clip-done]");
    }
    CHECK_MESSAGE(played >= 2U, "[ws-clip-hide] the guns");
}

// The first person's clips by event (unarmed-punch declaration 14.3, as Bevy's AnimationGraph): the data names an
// event's clips, every row optional; the Client plays the event's clip, and one without a row is abandoned.
namespace {
// A clip file of one clip of the duration (picking reads its duration only).
PC::ViewmodelClip TimedClip(const float duration) {
    auto source = std::make_shared<GYO::Engine::Model::ModelData>();
    GYO::Engine::Model::AnimationClip clip;
    clip.name = "clip";
    clip.duration = duration;
    source->clips.push_back(clip);
    PC::ViewmodelClip timed;
    timed.asset = "test.clip";
    timed.source = std::move(source);
    return timed;
}
// Whether a pick passed over event for want of a row; the events it passed over, for a message.
bool Abandons(const PC::ViewmodelPick& pick, const std::string_view event) {
    return std::find(pick.abandoned.begin(), pick.abandoned.end(), event) != pick.abandoned.end();
}
std::string Joined(const PC::ViewmodelPick& pick) {
    std::string text;
    for (const std::string_view event : pick.abandoned) text += std::string{event} + " ";
    return text;
}

} // namespace

TEST_CASE("client: the first person plays an event's clip; an event without one is abandoned and the next is played") {
    PC::ViewmodelDefinition fists;  // Idle and two shots, as the fists' table
    fists.clips["Idle"] = {TimedClip(2.0F)};
    fists.clips["Shoot"] = {TimedClip(0.4F), TimedClip(0.45F)};
    const PC::ViewmodelClip& idle = fists.clips["Idle"][0];
    sim::AnimationInput input;
    input.lifeSeconds = 0.0;
    input.seconds = 10.0;
    // At rest: the idle; the new life's Draw has no row (told).
    PC::ViewmodelPick pick = PC::ViewmodelClipAt(fists, input);
    CHECK_MESSAGE(pick.clip == &idle, "[pvp-viewmodel-event-idle]");
    CHECK(pick.seconds == 10.0F);
    CHECK_MESSAGE(Abandons(pick, PC::kViewmodelDraw), "[pvp-viewmodel-abandoned] " << Joined(pick));
    // Putting away, taking out, reloading: no rows; the idle plays on (the timing is the rules', not the clip's).
    input.hideStart = 9.95;
    input.hideEnd = 10.05;
    pick = PC::ViewmodelClipAt(fists, input);
    CHECK_MESSAGE(pick.clip == &idle, "[pvp-viewmodel-abandoned-next] the hide abandoned: the idle");
    CHECK_MESSAGE(Abandons(pick, PC::kViewmodelHide), "[pvp-viewmodel-abandoned] " << Joined(pick));
    {
        // A weapon with a Draw but no Hide, changed: while it is put away the coming Draw (its span still ahead) is not
        // played; the idle is. Once the Draw's span begins, the Draw.
        PC::ViewmodelDefinition drawOnly;
        drawOnly.clips["Idle"] = {TimedClip(2.0F)};
        drawOnly.clips["Draw"] = {TimedClip(0.5F)};
        sim::AnimationInput change;
        change.seconds = 10.0;
        change.hideStart = 9.95;
        change.hideEnd = 10.05;
        change.drawStart = 10.05;
        change.drawEnd = 10.15;
        pick = PC::ViewmodelClipAt(drawOnly, change);
        CHECK_MESSAGE(pick.clip == &drawOnly.clips["Idle"][0], "[pvp-viewmodel-span-ahead] a Draw whose span is ahead is not played");
        CHECK_MESSAGE(Abandons(pick, PC::kViewmodelHide), "[pvp-viewmodel-span-ahead] " << Joined(pick));
        change.seconds = 10.1;
        pick = PC::ViewmodelClipAt(drawOnly, change);
        CHECK_MESSAGE(pick.clip == &drawOnly.clips["Draw"][0], "[pvp-viewmodel-span-ahead] the Draw in its span");
        CHECK(std::abs(pick.seconds - 0.25F) < 1e-4F);
    }
    input = sim::AnimationInput{};
    input.seconds = 10.0;
    input.drawStart = 9.95;
    input.drawEnd = 10.05;
    CHECK_MESSAGE(Abandons(PC::ViewmodelClipAt(fists, input), PC::kViewmodelDraw), "[pvp-viewmodel-abandoned]");
    CHECK(PC::ViewmodelClipAt(fists, input).clip == &idle);
    input = sim::AnimationInput{};
    input.seconds = 10.0;
    input.reloadStart = 9.0;
    input.reloadEnd = 11.0;
    CHECK_MESSAGE(Abandons(PC::ViewmodelClipAt(fists, input), PC::kViewmodelReload), "[pvp-viewmodel-abandoned]");
    CHECK(PC::ViewmodelClipAt(fists, input).clip == &idle);
    // A shot: the clip its shotClip picks (the third person's pick: shotClip modulo the clips), from its start.
    input = sim::AnimationInput{};
    input.seconds = 10.1;
    input.shotSeconds = 10.0;
    for (const std::uint32_t shotClip : {0U, 1U, 2U, 7U}) {
        CAPTURE(shotClip);
        input.shotClip = shotClip;
        pick = PC::ViewmodelClipAt(fists, input);
        CHECK_MESSAGE(pick.clip == &fists.clips["Shoot"][shotClip % 2U], "[pvp-viewmodel-shot-pick]");
        CHECK(std::abs(pick.seconds - 0.1F) < 1e-5F);
        CHECK_MESSAGE(pick.abandoned.empty(), "[pvp-viewmodel-abandoned] none for a shot it has");
    }
    // Past the clip: the idle.
    input.seconds = 10.5;
    input.shotClip = 0;
    CHECK(PC::ViewmodelClipAt(fists, input).clip == &idle);
    // A weapon with the idle alone: a shot is abandoned.
    PC::ViewmodelDefinition still;
    still.clips["Idle"] = {TimedClip(2.0F)};
    input.seconds = 10.1;
    pick = PC::ViewmodelClipAt(still, input);
    CHECK_MESSAGE(pick.clip == &still.clips["Idle"][0], "[pvp-viewmodel-abandoned-next]");
    CHECK_MESSAGE(Abandons(pick, PC::kViewmodelShoot), "[pvp-viewmodel-abandoned] " << Joined(pick));
    // No rows at all: nothing to sample.
    const PC::ViewmodelDefinition none;
    pick = PC::ViewmodelClipAt(none, input);
    CHECK_MESSAGE(pick.clip == nullptr, "[pvp-viewmodel-event-none]");
    // Every event passed over is in the pick, not the first alone: the shot, the new life's Draw and the idle.
    for (const std::string_view event : {PC::kViewmodelShoot, PC::kViewmodelDraw, PC::kViewmodelIdle}) {
        CHECK_MESSAGE(Abandons(pick, event), "[pvp-viewmodel-abandoned-every] " << event << " in " << Joined(pick));
    }
}

// An event's playing time (viewmodel.animset.json's seconds): the clip is played over it, whatever its own length; a
// span of the rules' (a change, a reload) stretches its clip over that span, its time or not.
TEST_CASE("client: an event's playing time plays its clip over it; a span of the rules' plays over the span") {
    PC::ViewmodelDefinition fists;  // as the fists' table: punches of 0.6 s and 0.8 s played over 0.5 s
    fists.clips["Idle"] = {TimedClip(2.0F)};
    fists.clips["Shoot"] = {TimedClip(0.6F), TimedClip(0.8F)};
    for (PC::ViewmodelClip& punch : fists.clips["Shoot"]) punch.seconds = 0.5F;
    const PC::ViewmodelClip& idle = fists.clips["Idle"][0];
    sim::AnimationInput input;
    input.lifeSeconds = 0.0;
    input.shotSeconds = 10.0;
    for (const std::uint32_t shotClip : {0U, 1U}) {
        CAPTURE(shotClip);
        input.shotClip = shotClip;
        const PC::ViewmodelClip& punch = fists.clips["Shoot"][shotClip];
        // Half way through the 0.5 s: half way through the clip.
        input.seconds = 10.25;
        PC::ViewmodelPick pick = PC::ViewmodelClipAt(fists, input);
        CHECK_MESSAGE(pick.clip == &punch, "[pvp-viewmodel-seconds-played]");
        CHECK_MESSAGE(std::abs(pick.seconds - 0.5F * punch.Duration()) < 1e-4F, "[pvp-viewmodel-seconds-played] half way: " << pick.seconds);
        // Just before the 0.5 s: near the clip's end; at it: the idle, though the clip itself is longer.
        input.seconds = 10.49;
        pick = PC::ViewmodelClipAt(fists, input);
        CHECK_MESSAGE(pick.clip == &punch, "[pvp-viewmodel-seconds-length] still the punch");
        CHECK(std::abs(pick.seconds - 0.98F * punch.Duration()) < 1e-3F);
        input.seconds = 10.5;
        CHECK_MESSAGE(PC::ViewmodelClipAt(fists, input).clip == &idle, "[pvp-viewmodel-seconds-length] over at 0.5 s");
    }
    // The idle's loop and the new life's Draw played over theirs.
    PC::ViewmodelDefinition slow;
    slow.clips["Idle"] = {TimedClip(2.0F)};
    slow.clips["Idle"][0].seconds = 4.0F;
    slow.clips["Draw"] = {TimedClip(0.5F)};
    slow.clips["Draw"][0].seconds = 1.0F;
    input = sim::AnimationInput{};
    input.lifeSeconds = 10.0;
    input.seconds = 10.75;
    PC::ViewmodelPick pick = PC::ViewmodelClipAt(slow, input);
    CHECK_MESSAGE(pick.clip == &slow.clips["Draw"][0], "[pvp-viewmodel-seconds-draw] still drawing past the clip's own 0.5 s");
    CHECK(std::abs(pick.seconds - 0.375F) < 1e-4F);
    input.seconds = 13.0;
    pick = PC::ViewmodelClipAt(slow, input);
    CHECK_MESSAGE(pick.clip == &slow.clips["Idle"][0], "[pvp-viewmodel-seconds-idle]");
    CHECK_MESSAGE(std::abs(pick.seconds - 6.5F) < 1e-4F, "[pvp-viewmodel-seconds-idle] 13 s of a 4 s loop of a 2 s clip: " << pick.seconds);
    // A change: the Draw over the rules' span, its own time not read.
    input = sim::AnimationInput{};
    input.seconds = 20.05;
    input.drawStart = 20.0;
    input.drawEnd = 20.1;
    pick = PC::ViewmodelClipAt(slow, input);
    CHECK_MESSAGE(pick.clip == &slow.clips["Draw"][0], "[pvp-viewmodel-seconds-span]");
    CHECK_MESSAGE(std::abs(pick.seconds - 0.25F) < 1e-4F, "[pvp-viewmodel-seconds-span] half the span: half the clip: " << pick.seconds);
}

TEST_CASE("client: an abandoned event is told once for each weapon and event") {
    PC::AbandonedEvents told;
    CHECK_MESSAGE(told.Note(2, PC::kViewmodelShoot), "[pvp-viewmodel-abandoned-told] the first time");
    for (int frame = 0; frame < 50; ++frame) CHECK_FALSE_MESSAGE(told.Note(2, PC::kViewmodelShoot), "[pvp-viewmodel-abandoned-once]");
    CHECK_MESSAGE(told.Note(2, PC::kViewmodelDraw), "[pvp-viewmodel-abandoned-told] another event");
    CHECK_MESSAGE(told.Note(1, PC::kViewmodelShoot), "[pvp-viewmodel-abandoned-told] another weapon");
}

// The log lines naming the fists' dropped first-person events (any thread writes them).
std::mutex fistsToldLock;
std::vector<std::string> fistsTold;
void KeepFistsTold(const GYO::Engine::Base::LogMessage& message) noexcept {
    try {
        if (message.text.find("fists/weapon.json has no clip for") == std::string_view::npos) return;
        const std::lock_guard<std::mutex> lock(fistsToldLock);
        fistsTold.emplace_back(message.text);
    } catch (...) {
    }
}

TEST_CASE("client: the fists' first person: their arms drawn, Idle and the punches played; the Draw, without a row, dropped and told once; the punches keep their timing") {
    {
        const std::lock_guard<std::mutex> lock(fistsToldLock);
        fistsTold.clear();
    }
    const GYO::Engine::Base::LogHandler previous = GYO::Engine::Base::SetLogHandler(&KeepFistsTold);
    struct Restore {
        GYO::Engine::Base::LogHandler handler;
        ~Restore() { GYO::Engine::Base::SetLogHandler(handler); }
    } restore{previous};
    Setup setup;
    setup.Shown();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    I::MouseButtonInput click;
    click.button = I::MouseButton::Left;
    click.position = {640.0F, 360.0F};
    const auto press = [&] {
        for (const I::ButtonState state : {I::ButtonState::Pressed, I::ButtonState::Released}) {
            click.state = state;
            setup.Next().buttons.push_back(click);
            setup.Frame();
        }
    };
    // The Nailer (all five clips) in hand: nothing dropped. Then empty hands at the Match: the fists.
    setup.Frames(30);
    {
        const std::lock_guard<std::mutex> lock(fistsToldLock);
        REQUIRE(fistsTold.empty());
    }
    *GameWorld(*setup.match).GetMut<PW::ActiveItem>(own) = PW::ActiveItem{0, 0, 0, 0};
    setup.Frames(120);
    REQUIRE(PW::WieldedOf(setup.Sim(), own).has_value());
    REQUIRE_MESSAGE(PW::WieldedOf(setup.Sim(), own)->weapon == 2U, "the fists in hand at the Client");
    // Punches: each reaches the Match; one within the cooldown (0.5 s, 32 steps) does not; one after it does.
    K::World& match = GameWorld(*setup.match);
    // A punch, then frames until the Match has stepped the Sim World's tick (the Client is ahead of it by its clock
    // sync's lead), then 4 more.
    const auto punch = [&] {
        press();
        const std::uint64_t pressed = TickOf(setup.Sim());
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return TickOf(match) >= pressed; }, 60), "the Match has stepped the punch's tick");
        setup.Frames(4);
    };
    const std::uint32_t before = match.Get<PW::PlayerCombat>(own)->shots;
    punch();
    CHECK_MESSAGE(match.Get<PW::PlayerCombat>(own)->shots == before + 1, "[pvp-fists-client-punch] the punch reaches the Match");
    punch();
    CHECK_MESSAGE(match.Get<PW::PlayerCombat>(own)->shots == before + 1, "[pvp-fists-client-cooldown] none within the cooldown");
    setup.Frames(40);
    punch();
    CHECK_MESSAGE(match.Get<PW::PlayerCombat>(own)->shots == before + 2, "[pvp-fists-client-cooldown] one after it");
    setup.Frames(40);
    std::vector<std::string> told;
    {
        const std::lock_guard<std::mutex> lock(fistsToldLock);
        told = fistsTold;
    }
    CAPTURE(told.size());
    // The Draw (the fists have no row for it; H1): told once over 120 frames.
    CHECK_MESSAGE(std::count_if(told.begin(), told.end(), [](const std::string& line) { return line.find(" Draw:") != std::string::npos; }) == 1,
                  "[pvp-viewmodel-abandoned-once] the fists' Draw");
    // The punches and the idle have their rows: never dropped.
    for (const char* event : {" Shoot:", " Idle:"}) {
        CHECK_MESSAGE(std::none_of(told.begin(), told.end(), [&](const std::string& line) { return line.find(event) != std::string::npos; }),
                      "[pvp-fists-fp-rows] the fists'" << event << " is played");
    }
    CHECK_MESSAGE(told.size() == std::set<std::string>(told.begin(), told.end()).size(), "[pvp-viewmodel-abandoned-once] no line twice");
    // The fists' arms are on the viewmodel camera's layer, every part of them; no other weapon's first-person part is.
    const PC::ViewmodelDefinition& fists = setup.presentation->viewmodels[2];
    REQUIRE(fists.models.size() == 1U);
    const std::string& fistsArms = fists.models[0].asset;
    std::set<std::string> gunAssets;  // the guns' models and their arms'
    for (std::size_t weapon = 0; weapon < 2; ++weapon) {
        for (const PC::ViewmodelModel& model : setup.presentation->viewmodels[weapon].models) gunAssets.insert(model.asset);
    }
    REQUIRE_FALSE(gunAssets.contains(fistsArms));
    std::size_t armsShown = 0;
    std::size_t gunsShown = 0;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* mesh = setup.Client().Get<R::Mesh3d>(id);
        const auto* layers = setup.Client().Get<R::RenderLayers>(id);
        if (mesh == nullptr || layers == nullptr || layers->mask == 0U || setup.Client().Get<K::ChildOf>(id) == nullptr) continue;
        const auto* model = std::get_if<GYO::Engine::Asset::Handle<GYO::Engine::Model::ModelData>>(&mesh->model);
        if (model == nullptr) continue;
        if (model->Id().Text() == fistsArms) ++armsShown;
        if (gunAssets.contains(model->Id().Text())) ++gunsShown;
    }
    CHECK_MESSAGE(armsShown == fists.models[0].model->meshes.size(), "[pvp-fists-fp-arms-drawn] " << armsShown);
    CHECK_MESSAGE(gunsShown == 0U, "[ws-viewmodel-hidden] no gun's part with the fists: " << gunsShown);
}

TEST_CASE("client: a weapon's first-person table reads any of its rows, one clip or several, and each event's playing time; version 1, a missing clip and a time not above 0 do not") {
    std::string error;
    const auto shipped = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    // The shipped fists: their arms alone; the idle at its own speed and two punches played over 0.5 s; no Reload, Draw
    // or Hide (H1), no reload sound.
    REQUIRE(shipped->viewmodels.size() == 3U);
    const PC::ViewmodelDefinition& fists = shipped->viewmodels[2];
    CHECK_MESSAGE(fists.models.size() == 1U, "[pvp-fists-fp-rows] the arms alone");
    REQUIRE_MESSAGE(fists.ClipsOf(PC::kViewmodelIdle) != nullptr, "[pvp-fists-fp-rows] the idle");
    CHECK_MESSAGE(!fists.ClipsOf(PC::kViewmodelIdle)->front().seconds.has_value(), "[pvp-viewmodel-seconds-optional] the idle at its own speed");
    REQUIRE_MESSAGE(fists.ClipsOf(PC::kViewmodelShoot) != nullptr, "[pvp-fists-fp-rows] the punches");
    CHECK_MESSAGE(fists.ClipsOf(PC::kViewmodelShoot)->size() == 2U, "[pvp-fists-fp-rows] two punches");
    for (const PC::ViewmodelClip& punch : *fists.ClipsOf(PC::kViewmodelShoot)) {
        CHECK_MESSAGE(punch.seconds == std::optional<float>{0.5F}, "[pvp-viewmodel-seconds-read] " << punch.asset);
    }
    for (const std::string_view event : {PC::kViewmodelReload, PC::kViewmodelDraw, PC::kViewmodelHide}) {
        CHECK_MESSAGE(fists.ClipsOf(event) == nullptr, "[pvp-fists-fp-rows] H1: " << event);
    }
    CHECK_MESSAGE(fists.reloadSound.clip.empty(), "[pvp-viewmodel-no-reload-sound]");
    CHECK_MESSAGE(!fists.shotSound.has_value(), "[pvp-fists-no-shot-sound] the fists' punches are silent");
    // The guns: all five events, the reload's sound and the shot's.
    for (std::size_t weapon = 0; weapon < 2; ++weapon) {
        CAPTURE(weapon);
        for (const std::string_view event : {PC::kViewmodelIdle, PC::kViewmodelShoot, PC::kViewmodelReload, PC::kViewmodelDraw, PC::kViewmodelHide}) {
            CHECK_MESSAGE(shipped->viewmodels[weapon].ClipsOf(event) != nullptr, "[pvp-viewmodel-guns-five] " << event);
        }
        CHECK_FALSE(shipped->viewmodels[weapon].reloadSound.clip.empty());
        REQUIRE_MESSAGE(shipped->viewmodels[weapon].shotSound.has_value(), "[pvp-gun-shot-sound]");
        CHECK_MESSAGE(shipped->viewmodels[weapon].shotSound->clip == "object_fps_pvp.audio.gun_shoot", "[pvp-gun-shot-sound]");
    }
    // A copy of the content whose Nailer's table is rewritten.
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / ("gyo-pvp-viewmodel-table-" + std::to_string(std::random_device{}()));
    std::filesystem::copy(PVP_CONTENT_ROOT, root, std::filesystem::copy_options::recursive);
    struct Remove {
        std::filesystem::path path;
        ~Remove() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } remove{root};
    const auto table = [&](const std::string& text) {
        std::ofstream out(root / "weapons" / "nailer_v2" / "viewmodel" / "viewmodel.animset.json", std::ios::binary);
        out << text;
    };
    const std::string idle = R"({"model_asset_id": "object_fps_pvp.model.animation.nailer_v2.viewmodel.idle", "clip": "Armature|Idle"})";
    const std::string shoot = R"({"model_asset_id": "object_fps_pvp.model.animation.nailer_v2.viewmodel.shoot", "clip": "Armature|Shoot"})";
    // The idle and two shots (the same clip twice), and a row no event plays: read; no reload sound.
    table(R"({"version": 2, "clips": {"Idle": )" + idle + R"(, "Shoot": [)" + shoot + ", " + shoot + R"(], "Slash": )" + shoot + "}}");
    const auto two = PC::LoadPresentation(root.string(), error);
    REQUIRE_MESSAGE(two.has_value(), "[pvp-viewmodel-rows-optional] " << error);
    const PC::ViewmodelDefinition& nailer = two->viewmodels[0];
    CHECK_MESSAGE(nailer.ClipsOf(PC::kViewmodelShoot)->size() == 2U, "[pvp-viewmodel-row-array]");
    CHECK_MESSAGE(nailer.ClipsOf(PC::kViewmodelReload) == nullptr, "[pvp-viewmodel-rows-optional]");
    CHECK_MESSAGE(nailer.ClipsOf("Slash") != nullptr, "[pvp-viewmodel-row-kept] a row no event plays yet");
    CHECK_MESSAGE(nailer.reloadSound.clip.empty(), "[pvp-viewmodel-no-reload-sound] no Reload row: no event, no sound");
    CHECK_MESSAGE(Math::Length(nailer.anchor - shipped->viewmodels[0].anchor) < 1e-6F, "[pvp-viewmodel-anchor] the Idle's start, as before");
    // No Idle: anchored at the weapon model's rest pose.
    table(R"({"version": 2, "clips": {"Shoot": )" + shoot + "}}");
    const auto restless = PC::LoadPresentation(root.string(), error);
    REQUIRE_MESSAGE(restless.has_value(), "[pvp-viewmodel-rows-optional] " << error);
    {
        const PC::ViewmodelDefinition& weapon = restless->viewmodels[0];
        const GYO::Engine::Model::ModelData& model = *weapon.models.front().model;
        std::vector<GYO::Engine::Model::LocalTransform> local(model.nodes.size());
        GYO::Engine::Model::RestPose(model.nodes, local);
        std::vector<Math::Matrix4> nodes(local.size());
        GYO::Engine::Model::ComputeModelSpace(model.nodes, local, nodes);
        const auto node = model.FindNode("main_j");
        REQUIRE(node.has_value());
        const Math::Vec3 rest{nodes[*node].values[12], nodes[*node].values[13], nodes[*node].values[14]};
        CHECK_MESSAGE(Math::Length(weapon.anchor - rest) < 1e-5F, "[pvp-viewmodel-anchor-rest]");
    }
    // Each event's playing time: every clip of its row has it; one for an event without a row is kept unread; a time not
    // above 0, or not a number, is not read.
    table(R"({"version": 2, "clips": {"Idle": )" + idle + R"(, "Shoot": [)" + shoot + ", " + shoot + R"(]}, "seconds": {"Shoot": 0.25, "Slash": 1}})");
    const auto timed = PC::LoadPresentation(root.string(), error);
    REQUIRE_MESSAGE(timed.has_value(), "[pvp-viewmodel-seconds-read] " << error);
    for (const PC::ViewmodelClip& shot : *timed->viewmodels[0].ClipsOf(PC::kViewmodelShoot)) {
        CHECK_MESSAGE(shot.seconds == std::optional<float>{0.25F}, "[pvp-viewmodel-seconds-read]");
    }
    CHECK_MESSAGE(!timed->viewmodels[0].ClipsOf(PC::kViewmodelIdle)->front().seconds.has_value(), "[pvp-viewmodel-seconds-optional]");
    for (const std::string bad : {"0", "-0.5", "\"fast\""}) {
        CAPTURE(bad);
        table(R"({"version": 2, "clips": {"Shoot": )" + shoot + R"(}, "seconds": {"Shoot": )" + bad + "}}");
        CHECK_FALSE_MESSAGE(PC::LoadPresentation(root.string(), error).has_value(), "[pvp-viewmodel-seconds-positive]");
        CHECK_MESSAGE(error.find("seconds") != std::string::npos, error);
    }
    // A definition without a model and an empty table: read; nothing to draw, no anchor_node needed, no rows.
    table(R"({"version": 2, "clips": {"Idle": )" + idle + "}}");
    {
        std::ofstream empty(root / "weapons" / "fists" / "viewmodel" / "viewmodel.animset.json", std::ios::binary);
        empty << R"({"version": 2, "clips": {}})";
        std::ofstream out(root / "weapons" / "fists" / "viewmodel" / "fists_viewmodel.json", std::ios::binary);
        out << R"({"version": 1, "animation_set_asset_id": "object_fps_pvp.animset.fists.viewmodel", "offset_meters": [0, 0, 0],)"
               R"( "rotation_degrees": [0, 0, 0], "scale": 1.0, "vertical_fov_degrees": 55.0, "near_clip": 0.01, "far_clip": 5.0,)"
               R"( "recoil": {"kick_degrees": 0.0, "recovery_per_second": 18.0}})";
    }
    const auto bare = PC::LoadPresentation(root.string(), error);
    REQUIRE_MESSAGE(bare.has_value(), "[pvp-viewmodel-no-model] " << error);
    CHECK_MESSAGE(bare->viewmodels[2].models.empty(), "[pvp-viewmodel-no-model]");
    CHECK_MESSAGE(bare->viewmodels[2].clips.empty(), "[pvp-viewmodel-empty-table]");
    // Version 1, and a row whose clip the file lacks: not read.
    table(R"({"version": 1, "clips": {"Idle": )" + idle + "}}");
    CHECK_FALSE_MESSAGE(PC::LoadPresentation(root.string(), error).has_value(), "[pvp-viewmodel-table-version]");
    CHECK_MESSAGE(error.find("unsupported version") != std::string::npos, error);
    table(R"({"version": 2, "clips": {"Idle": {"model_asset_id": "object_fps_pvp.model.animation.nailer_v2.viewmodel.idle", "clip": "Armature|Nothing"}}})");
    CHECK_FALSE_MESSAGE(PC::LoadPresentation(root.string(), error).has_value(), "[pvp-viewmodel-clip-missing]");
    CHECK_MESSAGE(error.find("no clip 'Armature|Nothing'") != std::string::npos, error);
    // A row neither a clip nor a non-empty array of clips, a clip without its library or its name: not read.
    for (const auto& [row, named] : std::vector<std::pair<std::string, std::string>>{
             {"[]", "role 'Idle' is an empty array"},
             {R"("Armature|Idle")", "role 'Idle'"},
             {R"({"clip": "Armature|Idle"})", "missing member model_asset_id"},
             {R"({"model_asset_id": "object_fps_pvp.model.animation.nailer_v2.viewmodel.idle"})", "missing member clip"}}) {
        table(R"({"version": 2, "clips": {"Idle": )" + row + "}}");
        CHECK_FALSE_MESSAGE(PC::LoadPresentation(root.string(), error).has_value(), "[pvp-viewmodel-row-refused] " << row);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-viewmodel-row-refused] " << error << " names " << named);
    }
}

// A first-person model of rigid parts on nodes (no skin): each part's node, or a node above it, is one the clips drive,
// so every part moves with them. Every weapon's model and the arms' that is such a model.
TEST_CASE("client: every first-person model without a skin hangs its parts from nodes its clips drive, and moves over them") {
    std::string error;
    const auto presentation = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(presentation.has_value(), error);
    for (const PC::ViewmodelDefinition& viewmodel : presentation->viewmodels) {
        for (std::size_t i = 0; i < viewmodel.models.size(); ++i) {
            const GYO::Engine::Model::ModelData& model = *viewmodel.models[i].model;
            if (!model.skins.empty() || model.meshes.empty()) continue;
            CAPTURE(viewmodel.models[i].asset);
            for (const PC::ViewmodelClip* clip : EveryClip(viewmodel)) {
                CAPTURE(clip->asset);
                std::set<std::uint32_t> bound;
                for (const auto& b : clip->bindings[i]) bound.insert(b.target);
                std::size_t loose = 0;
                for (const auto& mesh : model.meshes) {
                    std::uint32_t node = mesh.node;
                    while (node != GYO::Engine::Model::kNoParent && bound.count(node) == 0) node = model.nodes[node].parent;
                    if (node == GYO::Engine::Model::kNoParent) ++loose;
                }
                CHECK_MESSAGE(loose == 0, "[ws-rigid-bound] " << loose << " parts on no driven node");
                std::vector<Math::Matrix4> first, last;
                for (const float t : {0.0F, clip->Duration()}) {
                    std::vector<GYO::Engine::Model::LocalTransform> sampled(clip->source->nodes.size());
                    GYO::Engine::Model::SampleClip(clip->source->nodes, clip->source->clips[clip->clip], t, GYO::Engine::Model::Wrap::Clamp, sampled);
                    PC::PoseViewmodelModel(model, clip->bindings[i], sampled, t == 0.0F ? first : last);
                }
                std::size_t moved = 0;
                for (const auto& mesh : model.meshes) {
                    if (std::memcmp(&first[mesh.node], &last[mesh.node], sizeof(Math::Matrix4)) != 0) ++moved;
                }
                if (clip != &ClipOf(viewmodel, PC::kViewmodelIdle)) CHECK_MESSAGE(moved > 0, "[ws-rigid-moves]");
            }
        }
    }
}

// The third person's weapon hangs from the character's socket its grip names (H1), placed as its world file says: its
// translation, rotation and scale, whatever their values.
TEST_CASE("client: each weapon's third-person grip names a socket of the character, placed as its world file says") {
    std::string error;
    const auto presentation = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(presentation.has_value(), error);
    const auto rig = ShippedContent()->characters.Player().rig;
    REQUIRE(rig != nullptr);
    const auto hand = object_fps_pvp::character::SocketNode(*rig, "hand_r");
    REQUIRE(hand.has_value());
    CHECK_MESSAGE(rig->body->nodes[*hand].name == "hand_r", "[ws-grip-socket] the socket is its node");
    // Every weapon of the table (weapons.json), its world file (its weapon.json's "world") read here, by the weapon's
    // order (the presentation's viewmodels are in it).
    const auto read = [](const std::string& path) {
        std::ifstream in(std::string(PVP_CONTENT_ROOT) + "/weapons/" + path, std::ios::binary);
        REQUIRE_MESSAGE(in, path);
        std::ostringstream text;
        text << in.rdbuf();
        return text.str();
    };
    const auto list = object_fps_pvp::sim::ParseWeaponList(read("weapons.json"), error);
    REQUIRE_MESSAGE(list.has_value(), error);
    // Each weapon's world file's grip (none: a weapon without a world file, the fists: nothing in the hand).
    std::vector<std::optional<object_fps_pvp::sim::WeaponGrip>> files;
    for (const std::string& path : *list) {
        const auto weapon = object_fps_pvp::sim::ParseWeapon(read(path), error);
        REQUIRE_MESSAGE(weapon.has_value(), path << ": " << error);
        if (!weapon->world) {
            files.emplace_back();
            continue;
        }
        const std::string world = path.substr(0, path.find_last_of('/') + 1) + *weapon->world;
        const auto held = object_fps_pvp::sim::ParseHeldWeapon(read(world), error);
        REQUIRE_MESSAGE(held.has_value(), world << ": " << error);
        files.push_back(held->grip);
    }
    REQUIRE_MESSAGE(files.size() == presentation->viewmodels.size(), "[ws-grip] one entry for each weapon");
    REQUIRE_MESSAGE(std::count_if(files.begin(), files.end(), [](const auto& grip) { return grip.has_value(); }) >= 2, "[ws-grip] the guns");
    for (std::size_t weapon = 0; weapon < files.size(); ++weapon) {
        const PC::ViewmodelDefinition& viewmodel = presentation->viewmodels[weapon];
        CAPTURE(weapon);
        CHECK_MESSAGE(viewmodel.held.has_value() == files[weapon].has_value(), "[ws-grip] held exactly when the weapon has a world file");
        if (!files[weapon]) continue;
        REQUIRE_MESSAGE(viewmodel.held.has_value(), "[ws-grip]");
        CHECK_MESSAGE(object_fps_pvp::character::SocketNode(*rig, viewmodel.held->socket).has_value(), "[ws-grip-socket]");
        const object_fps_pvp::sim::WeaponGrip& grip = *files[weapon];
        const Math::Matrix4 expected =
            Math::ComposeTRS(grip.translation, Math::Quaternion{grip.rotation[0], grip.rotation[1], grip.rotation[2], grip.rotation[3]},
                             Math::Vec3{grip.scale, grip.scale, grip.scale});
        float largest = 0.0F;
        for (int i = 0; i < 16; ++i) largest = std::max(largest, std::abs(viewmodel.held->grip.values[i] - expected.values[i]));
        CHECK_MESSAGE(largest < 1e-6F, "[ws-grip-composed] " << largest);
    }
}

// A presentation file not there is no error: what it gives does not show, and the load names it once (leftOut); the
// files there are read as before.
TEST_CASE("client: a presentation file not there: the presentation loads, its effects are left out and told") {
    TempDirectory copy;
    std::filesystem::copy(PVP_CONTENT_ROOT, copy.path, std::filesystem::copy_options::recursive);
    std::filesystem::remove(copy.path / "ui" / "doors.json");
    std::filesystem::remove(copy.path / "ui" / "hit_feedback.json");
    // A file there that writes none of its parts: each part it does not write is told.
    {
        std::ofstream bare(copy.path / "ui" / "overhead.json", std::ios::binary | std::ios::trunc);
        bare << R"({"version": 2})";
    }
    std::string error;
    const auto presentation = PC::LoadPresentation(copy.Utf8(), error);
    REQUIRE_MESSAGE(presentation.has_value(), "[pvp-presentation-file-optional] " << error);
    CHECK_FALSE(presentation->doors.swingSeconds.has_value());
    CHECK_FALSE(presentation->hitFeedback.flash.has_value());
    CHECK_FALSE(presentation->hitFeedback.hitMarker.has_value());
    CHECK_FALSE(presentation->overhead.label.has_value());
    CHECK_MESSAGE((presentation->sound.groups && !presentation->sound.groups->empty()), "[pvp-presentation-file-there-read] a file there is read as before");
    const auto told = [&](const std::string& file) {
        std::size_t times = 0;
        for (const std::string& line : presentation->leftOut) times += line.find(file) != std::string::npos ? 1 : 0;
        return times;
    };
    CHECK_MESSAGE(told("ui/doors.json") == 1, "[pvp-presentation-omitted] told once");
    CHECK_MESSAGE(told("ui/hit_feedback.json") == 1, "[pvp-presentation-omitted] told once");
    CHECK_MESSAGE(told("ui/overhead.json") == 3, "[pvp-presentation-omitted] each part it does not write");
    CHECK_MESSAGE(presentation->leftOut.size() == 5, "[pvp-presentation-omitted] only what is left out");
    // There but not right is still an error, naming the file.
    {
        std::ofstream broken(copy.path / "ui" / "overhead.json", std::ios::binary | std::ios::trunc);
        broken << R"({"version": 1})";
    }
    CHECK_FALSE_MESSAGE(PC::LoadPresentation(copy.Utf8(), error).has_value(), "[pvp-presentation-file-there-read]");
    CHECK(error.find("overhead") != std::string::npos);
}

// A weapon whose grip names a socket the character does not have: that weapon is not drawn in another player's hand,
// and the game goes on (the hit shapes do not use the grip).
TEST_CASE("client: a grip on a socket the character lacks: the weapon is not in the other player's hand, the game goes on") {
    setupPresentation = [](PC::PresentationContent& presentation) {
        for (PC::ViewmodelDefinition& viewmodel : presentation.viewmodels) {
            if (viewmodel.held) viewmodel.held->socket = "no_such_socket";
        }
    };
    Setup setup;
    setupPresentation = nullptr;
    setup.Loaded();
    setup.Frames(120);
    const PC::ClientStatus status = PC::StatusOf(setup.Client());
    CHECK_MESSAGE(status.playing, "[pvp-grip-socket-optional] the game goes on");
    const K::EntityId rival = PlayerOf(setup.Client(), 2);
    REQUIRE(rival != 0);
    CHECK_MESSAGE(BodiesAt(setup.Client(), setup.Client().Get<PW::PlayerBody>(rival)->feet) == ShippedContent()->characters.Player().rig->body->meshes.size(),
                  "the other player's body is drawn");
    // The third-person models of the weapons, from the content the Client plays.
    std::set<std::string> heldModels;
    for (const PC::ViewmodelDefinition& viewmodel : setup.presentation->viewmodels) {
        if (viewmodel.held) heldModels.insert(viewmodel.held->model);
    }
    REQUIRE_FALSE(heldModels.empty());
    std::size_t held = 0;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* mesh = setup.Client().Get<R::Mesh3d>(id);
        if (mesh == nullptr || setup.Client().Get<K::ChildOf>(id) != nullptr) continue;  // not the first-person parts
        const auto* model = std::get_if<GYO::Engine::Asset::Handle<GYO::Engine::Model::ModelData>>(&mesh->model);
        if (model != nullptr && heldModels.count(model->Id().Text()) != 0) ++held;
    }
    CHECK_MESSAGE(held == 0, "[pvp-grip-socket-optional] not drawn in its hand: " << held);
}

TEST_CASE("client: a hit shows where it came from: the arc toward the attacker, the HP in red, the camera shaken") {
    Setup setup;
    setup.Loaded();
    setup.Frames(120);
    REQUIRE(PC::StatusOf(setup.Client()).playing);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const K::EntityId rival = PlayerOf(GameWorld(*setup.match), 2);
    REQUIRE(rival != 0);
    // The Match records a hit on the own player by the other one (as JudgeShots does).
    {
        K::World& match = GameWorld(*setup.match);
        match.GetMut<PW::HitLog>(own)->hits.push_back(PW::Hit{TickOf(match), rival, object_fps_pvp::test::PartNamed("body")});
        match.GetMut<PW::PlayerCombat>(own)->hp -= 25'000;
    }
    const auto arc = [&setup]() -> const R::Shape2d* {
        // The only HUD shape of dots: four corners each (ui/hit_feedback.json: seven dots).
        for (const K::EntityId id : setup.Client().Entities()) {
            const auto* shape = setup.Client().Get<R::Shape2d>(id);
            if (shape != nullptr && setup.Client().Get<R::Sprite>(id) == nullptr && shape->vertices.size() == 7 * 4) return shape;
        }
        return nullptr;
    };
    const auto hpRed = [&setup] {
        for (const K::EntityId id : setup.Client().Entities()) {
            const auto* sprite = setup.Client().Get<R::Sprite>(id);
            if (sprite != nullptr && sprite->color.r == 255 && sprite->color.g == 77 && sprite->color.b == 64) return true;
        }
        return false;
    };
    // The camera's right axis tips out of the horizontal only when it rolls.
    const auto cameraRoll = [&setup] {
        for (const K::EntityId id : setup.Client().Entities()) {
            if (setup.Client().Get<GYO::Engine::Camera::Camera3d>(id) == nullptr || !setup.Client().Get<GYO::Engine::Camera::Camera>(id)->active) continue;
            return std::abs(GYO::Engine::Math::Rotate(setup.Client().Get<T::Transform>(id)->rotation, {1.0F, 0.0F, 0.0F}).y);
        }
        return 0.0F;
    };
    CHECK(arc() == nullptr);
    CHECK_FALSE(hpRed());
    CHECK(cameraRoll() < 1e-5F);
    setup.Frames(4);
    REQUIRE(setup.Client().Get<PW::HitLog>(own)->Count() == 1);
    const R::Shape2d* shown = arc();
    REQUIRE_MESSAGE(shown != nullptr, "[pvp-hit-direction] the arc of dots is drawn");
    // Its middle points from the crosshair toward the attacker, relative to where the player looks.
    GYO::Engine::Math::Vec2 middle{};
    for (const auto& vertex : shown->vertices) middle = middle + vertex.position;
    const GYO::Engine::Math::Vec3 to = setup.Client().Get<PW::PlayerBody>(rival)->feet - setup.Client().Get<PW::PlayerBody>(own)->feet;
    const float bearing = GYO::Engine::Math::WrapRadians(std::atan2(to.x, to.z) - setup.Client().Get<PW::PlayerBody>(own)->yaw);
    CHECK(GYO::Engine::Math::WrapRadians(std::atan2(middle.x, middle.y) - bearing) == doctest::Approx(0.0F).epsilon(0.05));
    CHECK(shown->vertices.front().color.a > 0);
    CHECK_MESSAGE(hpRed(), "the HP turns red");
    CHECK_MESSAGE(cameraRoll() > 1e-3F, "the camera rolls with the hit");
    // A second and a half later all of it has faded.
    setup.Frames(96);
    CHECK(arc() == nullptr);
    CHECK_FALSE(hpRed());
    CHECK(cameraRoll() < 1e-5F);
}

TEST_CASE("client: a Match that refuses (no seat) ends the connection: back to the lobby, which says why") {
    Setup setup(1, 0);
    const K::World* render = &setup.client->World("Render").GetWorld();
    for (int i = 0; i < 120 && setup.Screen().screen == PC::Screen::MultiGame; ++i) setup.Frame();
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::Lobby, "[pvp-session-end] the game screen went back to the lobby");
    CHECK_MESSAGE(setup.Screen().status.find("断られました") != std::string::npos, setup.Screen().status);
    CHECK_MESSAGE(setup.Screen().status.find("the match is full") != std::string::npos, setup.Screen().status);
    CHECK_MESSAGE(setup.Notes().endReason.find("the match is full") != std::string::npos,
                  "[pvp-notes-carried] the reason is noted for the program, carried into the lobby's Frame World");
    CHECK_FALSE_MESSAGE(setup.Client().Resource<W::WindowRequest>()->close, "[pvp-screen-window-stays] the window stays open");
    CHECK_MESSAGE(&setup.client->World("Render").GetWorld() == render, "[pvp-screen-render-stays] the Render World was not replaced");
    // The lobby's Sim World plays nothing and connects to nothing.
    CHECK(!HasResource<N::NetConnectTarget>(setup.Sim()));
    CHECK(!HasResource<PW::GameRules>(setup.Sim()));
    setup.Load();
    CHECK_MESSAGE(setup.Binding("status").find("the match is full") != std::string::npos, "[pvp-lobby-reason] " << setup.Binding("status"));
}

namespace {

// The Client starting in the lobby (the Match and the other Client run beside it, unused).
PC::ScreenChange LobbyFirst(std::string status = {}) { return PC::ScreenChange{.screen = PC::Screen::Lobby, .status = std::move(status)}; }

// The shipped content with two expeditions of its own, whose ids and names are no arena's (safehouse phase 1
// declaration, E1): "trip" plays the corners; "fixed" the training.
std::shared_ptr<const PW::GameContent> TwoExpeditions() {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    const auto training = content->FindArena("pvp_training_v1");
    const auto corners = content->FindArena("pvp_corners_v1");
    REQUIRE((training && corners));
    content->expeditions = {PW::ExpeditionContent{"trip", "旅", {{*corners}}, PW::AfterLast::Leave},
                            PW::ExpeditionContent{"fixed", "固定", {{*training}}, PW::AfterLast::Leave}};
    return content;
}

// A content with a second team rule, "coop" (合作), not the single player's (map-is-map declaration 2.3), listed before
// survival or after it.
std::shared_ptr<const PW::GameContent> WithCoop(const PW::GameContent& base, const bool first) {
    RulesFolder folder;
    folder.Write("team_rules/coop.json", R"({"version": 1, "id": "coop", "name": "合作", "solo": false, "rules": {}})");
    folder.Write("team_rules/team_rules.json", first ? R"({"version": 1, "team_rules": ["coop.json", "survival.json"]})"
                                           : R"({"version": 1, "team_rules": ["survival.json", "coop.json"]})");
    std::string error;
    auto rules = PW::LoadRules(folder.root.string(), error);
    REQUIRE_MESSAGE(rules.has_value(), error);
    auto content = std::make_shared<PW::GameContent>(base);
    content->rules = std::move(*rules);
    return content;
}

// The shipped content with every expedition's leg on the field stage (the one that takes the carried items and writes
// them back): the save's flow at the single player's room, whichever map is chosen.
std::shared_ptr<const PW::GameContent> AllOnField() {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    for (PW::ExpeditionContent& expedition : content->expeditions) {
        for (PW::ExpeditionContent::Leg& leg : expedition.legs) leg.stage = Field();
    }
    return content;
}

// In the single player's room: the map of that id by its button (the second), then back on the start (the first: the
// focus goes round). A case that needs a map names it: the first of the list is what a new player is offered, and may change.
void ChooseMap(Setup& setup, const std::string& id) {
    const std::string name = MapLabel(id);
    setup.Press(I::KeyCode::Tab);
    for (std::size_t i = 0; i < ShippedContent()->expeditions.size() && setup.Binding("map") != name; ++i) setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(setup.Binding("map") == name, setup.Binding("map"));
    for (int i = 0; i < 3; ++i) setup.Press(I::KeyCode::Tab);
}

// TwoExpeditions with coop after survival.
std::shared_ptr<const PW::GameContent> TwoTeamRules() { return WithCoop(*TwoExpeditions(), false); }

} // namespace

// Portable mode (the user's decision of 2026-11-26, after Godot's self-contained mode): a file named "portable" beside
// the program puts the settings and the profiles there; without it, the user's data directory.
TEST_CASE("client: portable mode: the marker beside the program puts the files there; without it, the user's data directory") {
    std::set<std::string> files;
    const auto exists = [&files](const std::string& path) { return files.count(path) != 0; };
    const std::optional<std::string> user = std::string("/home/a/.local/share/GYO/object_fps_pvp");
    // No marker: the user's data directory.
    auto place = PC::ChooseDataPlace(std::string("/opt/gyo/bin/object_fps_pvp"), exists, user);
    REQUIRE(place.has_value());
    CHECK_FALSE(place->portable);
    CHECK_MESSAGE(place->directory == *user, "[pvp-portable] without the marker the user's data directory");
    // The marker beside the program.
    files.insert("/opt/gyo/bin/portable");
    place = PC::ChooseDataPlace(std::string("/opt/gyo/bin/object_fps_pvp"), exists, user);
    REQUIRE(place.has_value());
    CHECK_MESSAGE(place->portable, "[pvp-portable] the marker turns portable mode on");
    CHECK_MESSAGE(place->directory == "/opt/gyo/bin", "[pvp-portable] the files beside the program");
    // A marker somewhere else does not count.
    files = {"/opt/gyo/portable", "/opt/gyo/bin/object_fps_pvp/portable"};
    CHECK_FALSE(PC::ChooseDataPlace(std::string("/opt/gyo/bin/object_fps_pvp"), exists, user)->portable);
    // Windows' separators.
    CHECK(PC::PortableDirectory("C:\\Games\\GYO\\object_fps_pvp.exe") == "C:\\Games\\GYO");
    // A macOS app bundle: the directory that holds the .app (the bundle is read-only).
    CHECK_MESSAGE(PC::PortableDirectory("/Users/a/Games/GYO.app/Contents/MacOS/object_fps_pvp") == "/Users/a/Games",
                  "[pvp-portable-bundle] beside the .app");
    files = {"/Users/a/Games/portable"};
    place = PC::ChooseDataPlace(std::string("/Users/a/Games/GYO.app/Contents/MacOS/object_fps_pvp"), exists, user);
    REQUIRE(place.has_value());
    CHECK_MESSAGE((place->portable && place->directory == "/Users/a/Games"), "[pvp-portable-bundle] the marker beside the .app");
    // Not a bundle: a MacOS directory without Contents in an .app is the program's own directory.
    CHECK(PC::PortableDirectory("/Users/a/MacOS/object_fps_pvp") == "/Users/a/MacOS");
    CHECK(PC::PortableDirectory("/Users/a/Tools/Contents/MacOS/object_fps_pvp") == "/Users/a/Tools/Contents/MacOS");
    // The program's path not known: no portable mode; no user data directory either: nowhere.
    CHECK_FALSE(PC::ChooseDataPlace(std::nullopt, exists, user)->portable);
    CHECK_FALSE(PC::ChooseDataPlace(std::nullopt, exists, std::nullopt).has_value());
    files = {"/opt/gyo/bin/portable"};
    CHECK(PC::ChooseDataPlace(std::string("/opt/gyo/bin/object_fps_pvp"), exists, std::nullopt)->portable);
}

// The start screen (boot-logo declaration 4.5, 4.6, revision 2): the content loads while the Frame World generates; the
// engine's boot logo keeps the Worlds generating while it shows and waits for that loading; the next screen once
// generation has ended.
namespace {
// A load that waits for open (on the test's own thread), then gives the shipped content, or error.
struct GatedLoad {
    std::shared_ptr<std::atomic<bool>> open = std::make_shared<std::atomic<bool>>(false);
    std::string error;
    std::function<PC::ClientContent::Loaded()> Function() const {
        return [open = open, error = error] {
            while (!open->load()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            PC::ClientContent::Loaded loaded;
            if (!error.empty()) {
                loaded.error = error;
                return loaded;
            }
            std::string problem;
            auto presentation = PC::LoadPresentation(PVP_CONTENT_ROOT, problem);
            if (!presentation) {
                loaded.error = problem;
                return loaded;
            }
            loaded.game = ShippedContent();
            loaded.presentation = std::make_shared<const PC::PresentationContent>(std::move(*presentation));
            loaded.merchants = ShippedMerchants(*loaded.game);
            return loaded;
        };
    }
};
struct StartScreen {
    std::unique_ptr<GYO::Engine::Threads::WorkerPool> pool;
    std::unique_ptr<WA::WorkerPoolExecutor> jobs;
    std::unique_ptr<Setup> setup;
    StartScreen(const GatedLoad& load, std::optional<BL::BootLogoOptions> logo, const std::function<void(PC::ClientStart&)>& adjust = {}) {
        auto started = GYO::Engine::Threads::WorkerPool::Start({.name = "start screen", .threadCount = 1});
        REQUIRE(static_cast<bool>(started));
        pool = std::make_unique<GYO::Engine::Threads::WorkerPool>(std::move(started).value());
        jobs = std::make_unique<WA::WorkerPoolExecutor>(*pool);
        setupBootLogo = logo;
        setupLoad = load.Function();
        setup = std::make_unique<Setup>(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Splash}, std::string{}, std::nullopt,
                                        std::vector<std::uint64_t>{}, 0, adjust, jobs.get());
        setupBootLogo.reset();
        setupLoad = nullptr;
    }
    bool Generating() { return setup->client->Generating("Frame"); }
};

// The Setups made while this lives run their asset jobs on jobs.
struct AssetJobsOn final {
    explicit AssetJobsOn(GYO::Engine::Asset::AssetExecutor& jobs) { setupAssetJobs = &jobs; }
    ~AssetJobsOn() { setupAssetJobs = nullptr; }
    AssetJobsOn(const AssetJobsOn&) = delete;
    AssetJobsOn& operator=(const AssetJobsOn&) = delete;
};

// Where the screens' font is in the Client's Frame World.
GYO::Engine::Asset::AssetState FontState(Setup& setup) {
    const auto font = setup.Client().ResourceMut<WA::AssetRequests>()->Load<GYO::Engine::Text::FontData>(GYO::Engine::Asset::AssetId(std::string(PC::kUiFont)));
    return setup.Client().Resource<WA::AssetView>()->State(font);
}

// Whether the screen drew any words in its last frame.
bool DrawsWords(Setup& setup) {
    const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
    return state != nullptr && std::ranges::any_of(state->drawList.commands, [](const auto& command) {
               return std::holds_alternative<GYO::Engine::Ui::UiGlyphDraw>(command);
           });
}
} // namespace

TEST_CASE("client: the start screen loads the content under the boot logo, then the menu once the logo has faded") {
    GatedLoad load;
    BL::BootLogoOptions logo;
    logo.seconds = 0.25;
    StartScreen screen(load, logo);
    Setup& setup = *screen.setup;
    // 1/64 s a frame: past the logo's 0.25 s and its 0.5 s fade, had nothing been loading.
    setup.Frames(60);
    CHECK_MESSAGE((setup.Screen().screen == PC::Screen::Splash && screen.Generating()),
                  "[pvp-splash-wait-load] the start screen generates (loads) until the content is in");
    CHECK(setup.content->game == nullptr);
    load.open->store(true);
    for (int i = 0; i < 2000 && setup.content->game == nullptr; ++i) setup.Frames(1);
    REQUIRE_MESSAGE(setup.content->game != nullptr, "[pvp-splash-fills] the content is there for the next screens");
    CHECK_MESSAGE((setup.Screen().screen == PC::Screen::Splash && screen.Generating()), "[pvp-splash-wait-fade] the logo fades before the menu");
    for (int i = 0; i < 200 && setup.Screen().screen == PC::Screen::Splash; ++i) setup.Frames(1);
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::Menu, "[pvp-splash-menu] then the menu");
    setup.Load();
    CHECK(setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root())->canvas == "menu");
}

TEST_CASE("client: without a boot logo the start screen goes on as soon as the content and the font are in") {
    GatedLoad load;
    load.open->store(true);
    BL::BootLogoOptions off;
    off.enabled = false;
    StartScreen screen(load, off);
    Setup& setup = *screen.setup;
    REQUIRE(FramesUntil(setup, [&] { return setup.content->game != nullptr && FontState(setup) == GYO::Engine::Asset::AssetState::Loaded; }, 2000));
    setup.Frames(3);
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::Menu, "[pvp-splash-no-logo] the menu once loaded");
}

TEST_CASE("client: the start screen goes on to the screen it was given") {
    GatedLoad load;
    load.open->store(true);
    BL::BootLogoOptions off;
    off.enabled = false;
    StartScreen screen(load, off, [](PC::ClientStart& start) { start.afterSplash = PC::ScreenChange{.screen = PC::Screen::SoloRoom}; });
    Setup& setup = *screen.setup;
    for (int i = 0; i < 2000 && setup.Screen().screen == PC::Screen::Splash; ++i) setup.Frames(1);
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::SoloRoom, "[pvp-splash-after] ClientStart::afterSplash (--connect's game)");
}

TEST_CASE("client: content that does not load closes the window from the start screen and says why") {
    GatedLoad load;
    load.open->store(true);
    load.error = "rules/movement_rules.json: missing";
    BL::BootLogoOptions logo;
    StartScreen screen(load, logo);
    Setup& setup = *screen.setup;
    for (int i = 0; i < 2000 && setup.Notes().content.empty(); ++i) setup.Frames(1);
    CHECK_MESSAGE(setup.Notes().content == "rules/movement_rules.json: missing", "[pvp-splash-error] why, for the program to log");
    CHECK_MESSAGE(setup.Client().Resource<W::WindowRequest>()->close, "[pvp-splash-close] the window closes");
    // Past the logo and its fade: it goes on only once generation has ended.
    REQUIRE(FramesUntil(setup, [&] { return !screen.Generating(); }));
    setup.Frames(5);
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::Splash, "[pvp-splash-stays] no screen that needs the content");
}

// A case that looks at what is drawn read a page without its words on a busy runner: it had waited for the layout alone.
TEST_CASE("client: a screen the tests waited for has its words, however late its font") {
    HeldJobs assets;
    const AssetJobsOn held(assets);
    Setup setup(1, 4, 0, PC::ScreenChange{});
    // The font is the first the World asks for (every screen's part comes first): the others run, it stays.
    REQUIRE(FramesUntil(setup, [&] {
        while (assets.Waiting() > 1) assets.RunAt(assets.Waiting() - 1);
        const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
        return state != nullptr && state->shown;
    }, 2000));
    REQUIRE_MESSAGE(!DrawsWords(setup), "the premise: laid out, its font not there");
    // The font loads only once Load has run some frames, with the page laid out from the first.
    setup.afterMatchFrame = [&assets, frames = 0]() mutable {
        if (++frames >= 5) assets.RunOne();
    };
    setup.Load();
    CHECK_MESSAGE(DrawsWords(setup), "[pvp-test-load-words]");
}

// The menu's first frames were its boxes without their words, until the font had loaded.
TEST_CASE("client: the start screen waits for the screens' font: the menu has its words from its first frame") {
    GatedLoad load;
    load.open->store(true);
    BL::BootLogoOptions off;
    off.enabled = false;
    HeldJobs assets;
    const AssetJobsOn held(assets);
    StartScreen screen(load, off);
    Setup& setup = *screen.setup;
    for (int i = 0; i < 2000 && setup.content->game == nullptr; ++i) setup.Frames(1);
    REQUIRE(setup.content->game != nullptr);
    setup.Frames(20);
    CHECK_MESSAGE((setup.Screen().screen == PC::Screen::Splash && screen.Generating()), "[pvp-splash-wait-font] the content is in, the font is not");
    for (int i = 0; i < 200 && setup.Screen().screen == PC::Screen::Splash; ++i) {
        while (assets.RunOne()) {}
        setup.Frames(1);
    }
    REQUIRE(setup.Screen().screen == PC::Screen::Menu);
    // With no job run since: the font is the one the start screen loaded.
    setup.Frames(3);
    CHECK_MESSAGE(FontState(setup) == GYO::Engine::Asset::AssetState::Loaded, "[pvp-splash-font-kept] the menu's World has it loaded");
    for (int i = 0; i < 200 && !CanvasShown(setup, "menu"); ++i) {
        while (assets.RunOne()) {}
        setup.Frames(1);
    }
    REQUIRE(CanvasShown(setup, "menu"));
    CHECK_MESSAGE(DrawsWords(setup), "[pvp-splash-wait-font] the menu's first frame has its words");
}

// Waited for until it is there alone, such a font would leave the player at a black window.
TEST_CASE("client: a font that does not load does not hold the start screen") {
    for (const bool missing : {false, true}) {
        const TestContentRoot content;
        const std::string file = "fonts/BIZUDPGothic-Regular.ttf";
        REQUIRE(std::filesystem::exists(content.root.path / file));
        if (missing) {
            std::filesystem::remove(content.root.path / file);
        } else {
            content.Write(file, "not a font");
        }
        const LogNotes notes("the screens' font did not load: ");
        GatedLoad load;
        load.open->store(true);
        BL::BootLogoOptions off;
        off.enabled = false;
        StartScreen screen(load, off);
        Setup& setup = *screen.setup;
        for (int i = 0; i < 2000 && setup.Screen().screen == PC::Screen::Splash; ++i) setup.Frames(1);
        CHECK_MESSAGE(setup.Screen().screen == PC::Screen::Menu, "[pvp-splash-font-failed] " << std::string(missing ? "no file" : "not a font"));
        CHECK_MESSAGE(notes.Lines().size() == 1, "[pvp-splash-font-told] the log says so once");
    }
}

TEST_CASE("client: the menu goes to the lobby and back; the Render World stays and is told of each new Frame World") {
    Setup setup(1, 4, 0, PC::ScreenChange{});
    setup.Load();
    REQUIRE(setup.Screen().screen == PC::Screen::Menu);
    CHECK(setup.Binding("status") == "モードを選んでください");
    CHECK_MESSAGE(!HasResource<PW::GameRules>(setup.Sim()), "[pvp-menu-sim-empty] the menu's Sim World plays nothing");
    CHECK_MESSAGE(setup.client->Buffer().Find<N::NetService>()->Client() == nullptr, "[pvp-menu-no-connection]");
    const K::World* render = &setup.client->World("Render").GetWorld();
    const std::uint64_t swaps = render->Resource<O::ExtractSourceSwaps>()->count;
    // Multiplayer (the second button), Enter: the lobby.
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    I::KeyboardInput back = Key(I::KeyCode::Tab);
    back.modifiers.Add(I::KeyModifier::Shift);
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::Lobby, "[pvp-menu-multi]");
    setup.Load();
    setup.Frames(1);
    CHECK_MESSAGE((lastPicture.passes2d >= 1 && lastPicture.draws2d >= 1), "[pvp-lobby-drawn] the render World draws the lobby's UI pass");
    CHECK_MESSAGE(&setup.client->World("Render").GetWorld() == render, "[pvp-screen-render-stays]");
    CHECK_MESSAGE(render->Resource<O::ExtractSourceSwaps>()->count == swaps + 1, "[pvp-screen-swaps] the Render World was told");
    setup.Load();
    // The lobby's Back (the last of its focus order: Shift+Tab from the first, Enter): the menu again.
    setup.Next().keys.push_back(back);
    setup.Frames(1);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::Menu, "[pvp-lobby-back]");
    setup.Load();
    CHECK(setup.Binding("status") == "モードを選んでください");
    CHECK_FALSE(setup.Client().Resource<W::WindowRequest>()->close);
}

TEST_CASE("client: the menu's Quit closes the window; a reason given to the lobby is its first status") {
    {
        Setup setup(1, 4, 0, PC::ScreenChange{});
        setup.Load();
        for (int i = 0; i < 3; ++i) setup.Press(I::KeyCode::Tab);
        setup.Press(I::KeyCode::Enter);
        CHECK_MESSAGE(setup.Client().Resource<W::WindowRequest>()->close, "[pvp-menu-quit] the window closes");
    }
    Setup setup(1, 4, 0, LobbyFirst("Match に断られました（the match is full）"));
    setup.Load();
    CHECK(setup.Binding("status") == "Match に断られました（the match is full）");
}


namespace {

// A directory of its own under the system's temporary directory, removed afterwards.

} // namespace

TEST_CASE("client: single player: the room, a game without a server, the pause, the evacuation settles the save") {
    TempDirectory directory;
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, AllOnField());
    const auto noSocket = [&setup] { return !setup.client->Buffer().Find<N::NetService>()->UdpAddress().has_value(); };
    setup.Load();
    // The menu's first button: single player.
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::SoloRoom, "[pvp-menu-solo]");
    setup.Load();
    CHECK_MESSAGE(setup.Binding("record") == "戦績：まだありません", setup.Binding("record"));
    bool socketless = noSocket();
    for (int game = 1; game <= 2; ++game) {
        // The room's first button: the game.
        ChooseMap(setup, "pvp_training_v1");
        setup.Press(I::KeyCode::Enter);
        REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::SoloGame, "[pvp-solo-start]");
        CHECK_MESSAGE(HasResource<PW::GameRules>(setup.Solo()), "[pvp-solo-world] the Solo World plays");
        CHECK_MESSAGE(!HasResource<PW::GameRules>(setup.Sim()), "the Sim World does not");
        // The map is read on the asset threads: wait as Setup::Loaded does (a few seconds at most), not a count of frames
        // (L1 linux-x64 2026-11-27, with the client tests in four parallel entries: 60 frames were not enough).
        for (int i = 0; i < 2000 && !PC::StatusOf(setup.Client()).playing; ++i) {
            setup.Frame();
            socketless = socketless && noSocket();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE_MESSAGE(PC::StatusOf(setup.Client()).playing, "[pvp-solo-playing] the own player reached the Frame World");
        // The loading screen until the game is loaded and drawn; then the Local World starts.
        CHECK_MESSAGE(setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root())->canvas == "loading", "[pvp-loading-shown]");
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).started; }), "[pvp-solo-started]");
        CHECK(PC::StatusOf(setup.Client()).ready);
        setup.Frames(3);  // the loading page leaves (a request, applied next frame)
        const K::EntityId own = PW::OwnPlayer(setup.Solo());
        REQUIRE(own != 0);
        if (game == 1) {
            // The game took the pointer as the loading screen went; walk forward: the Solo World moves the player.
            const GYO::Engine::Math::Vec3 start = setup.Solo().Get<PW::PlayerBody>(own)->feet;
            REQUIRE(PC::StatusOf(setup.Client()).captured);
            setup.Next().keys.push_back(Key(I::KeyCode::W));
            setup.Frames(40);
            CHECK_MESSAGE(GYO::Engine::Math::Length(setup.Solo().Get<PW::PlayerBody>(own)->feet - start) > 0.5F, "[pvp-solo-walks]");
            setup.Next().keys.push_back(Key(I::KeyCode::W, I::ButtonState::Released));
            // Killed once (as a shot leaves it: to respawn some steps later): it respawns, and the game will settle one death.
            PW::PlayerCombat dead = *setup.Solo().Get<PW::PlayerCombat>(own);
            dead.hp = 0;
            dead.life = object_fps_pvp::sim::LifeState::Dead;
            dead.respawnTick = TickOf(setup.Solo()) + 10;
            setup.Solo().Insert(own, dead);
            setup.Frames(16);
            CHECK(setup.Solo().Get<PW::PlayerCombat>(own)->life == object_fps_pvp::sim::LifeState::Alive);
            // G with a weapon in hand: the Solo World drops it (the request goes into its own ledger, no Match).
            K::World& solo = setup.Solo();
            K::EntityId inHand = 0;
            if (const std::uint32_t slot = solo.Get<PW::ActiveItem>(own)->slot; slot != 0) {
                for (const K::EntityId id : *solo.Get<PW::HeldItems>(own)) {
                    if (solo.Get<PW::ItemIn>(id)->slot == slot) inHand = id;
                }
            } else {
                inHand = 7'000'001;
                solo.Insert(inHand, PW::Item{*PW::FindItem(*solo.Resource<PW::GameRules>(), "nailer_v2")});
                solo.Insert(inHand, PW::Magazine{12});
                solo.Insert(inHand, PW::WeaponTiming{});
                solo.Insert(inHand, PW::ItemIn{own, 1});
                solo.Insert(own, PW::ActiveItem::Holding(1));
                setup.Frames(2);
            }
            REQUIRE(inHand != 0);
            setup.Next().keys.push_back(Key(I::KeyCode::G));
            setup.Frame();
            setup.Next().keys.push_back(Key(I::KeyCode::G, I::ButtonState::Released));
            REQUIRE_MESSAGE(FramesUntil(setup, [&] { return solo.Get<PW::OnGround>(inHand) != nullptr; }), "[pvp-i4m-drop-solo] G: the Solo World dropped it");
            CHECK(solo.Get<PW::ItemIn>(inHand) == nullptr);
        }
        // Give the pointer back: the pause canvas, and the Solo World's time stops.
        setup.Press(I::KeyCode::Escape);
        setup.Frames(2);
        REQUIRE_MESSAGE(setup.Root() != 0, "[pvp-pause-shown] the pause page's root is there");
        const auto* overlay = setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root());
        CHECK_MESSAGE(overlay->canvas == "pause", "[pvp-pause-shown] " << overlay->canvas);
        const std::uint64_t pausedAt = TickOf(setup.Solo());
        setup.Frames(10);
        CHECK_MESSAGE(TickOf(setup.Solo()) == pausedAt, "[pvp-pause-stops] the single player's game stands still");
        // The settings from the pause: it stands still there too, and is back at the pause.
        setup.Load();
        TabTo(setup, "settings");
        setup.Press(I::KeyCode::Enter);
        REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "settings"); }, 400));
        setup.Frames(10);
        CHECK_MESSAGE(TickOf(setup.Solo()) == pausedAt, "[pvp-settings-solo-stops] and in the settings");
        setup.Press(I::KeyCode::Escape);
        REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
        for (int i = 0; i < 400; ++i) {
            const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
            if (state != nullptr && state->shown) break;
            setup.Frames(1);
        }
        CHECK_MESSAGE(setup.Binding("evacuate_label") == "撤退する", "[pvp-extract-withdraw] no point to extract at: " << setup.Binding("evacuate_label"));
        // 撤退する, the last button (the focus is on 続ける): evacuates.
        PressWayOut(setup);
        REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::Menu, "[pvp-solo-evacuate] back to the menu: " << setup.Binding("status"));
        CHECK_MESSAGE(setup.Screen().status.find("記録しました") != std::string::npos, setup.Screen().status);
        CHECK_MESSAGE(!HasResource<PW::GameRules>(setup.Solo()), "the menu's Solo World plays nothing");
        REQUIRE_MESSAGE(std::filesystem::exists(PC::SavePath(directory.Utf8())), "[pvp-solo-saved] the evacuation wrote the save");
        const auto save = PC::ReadSave(PC::SavePath(directory.Utf8()));
        REQUIRE_MESSAGE(save.has_value(), "[pvp-solo-saved]");
        CHECK_MESSAGE(save->record.games == static_cast<std::uint64_t>(game), "[pvp-solo-games] " << save->record.games);
        CHECK_MESSAGE(save->record.deaths == 1, "[pvp-solo-deaths] the first game's death: " << save->record.deaths);
        CHECK_MESSAGE(save->carried.empty(), "[pvp-solo-saved] the player had nothing: core PvP writes that back");
        // The room reads it.
        setup.Load();
        setup.Press(I::KeyCode::Enter);
        REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
        setup.Load();
        CHECK_MESSAGE(setup.Binding("record") == "戦績：出撃 " + std::to_string(game) + " 回・死亡 1 回", "[pvp-solo-record] " << setup.Binding("record"));
    }
    CHECK_MESSAGE(socketless, "[pvp-solo-no-socket] no UDP socket was opened throughout");
    CHECK_MESSAGE(!std::filesystem::exists(directory.path / "device-id"), "[pvp-solo-no-device-id] single player makes no Gateway device id");
    CHECK_MESSAGE(setup.Notes().failure.empty(), "[pvp-solo-documents] every screen's document was shown: " << setup.Notes().failure);
}

namespace {

// The single player's game, played: until its player reached the Frame World and the game started (the loading page gone).
void PlaySolo(Setup& setup) {
    for (int i = 0; i < 2000 && !PC::StatusOf(setup.Client()).playing; ++i) {
        setup.Frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE_MESSAGE(PC::StatusOf(setup.Client()).playing, "the own player reached the Frame World");
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).started; }));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }, 20),
                    "the game took the pointer as the loading screen went");
}

// The pause page's 撤退する, as the player evacuates.
void EvacuateSolo(Setup& setup) {
    setup.Press(I::KeyCode::Escape);
    setup.Frames(2);
    for (int i = 0; i < 400; ++i) {
        const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
        if (state != nullptr && state->shown) break;
        setup.Frames(1);
    }
    REQUIRE(setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root())->canvas == "pause");
    PressWayOut(setup);
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::Menu, "evacuated: " << setup.Screen().status);
}

// A save whose carried list has the Nailer, a stack and an entry the entry refuses (no such item).
PC::PlayerSave EnteringSave() {
    PC::PlayerSave save;
    save.carried = {{"nailer_v2", "primary", 7, 0}, {"nail_ammo", "pocket_2", 0, 30}, {"ghost", "secondary", 0, 0}};
    save.stash = {{"nail_ammo", 0, 5}};
    save.record = {1, 4};
    return save;
}

} // namespace

TEST_CASE("client: single player: the save's carried list is the player's; a refused entry goes to the stash; core PvP writes back what it has") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, EnteringSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, AllOnField());
    setup.Load();
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
    setup.Load();
    CHECK_MESSAGE(setup.Binding("record") == "戦績：出撃 1 回・死亡 4 回", "[sv-solo-record-shown] " << setup.Binding("record"));
    ChooseMap(setup, "pvp_training_v1");
    setup.Press(I::KeyCode::Enter);  // 開始
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::SoloGame, "[sv-solo-entry] " << setup.Binding("status"));
    CHECK_MESSAGE(setup.Screen().carried == EnteringSave().carried, "[sv-solo-entry] the save's carried list, as the room read it");
    PlaySolo(setup);
    K::World& solo = setup.Solo();
    const K::EntityId own = PW::OwnPlayer(solo);
    REQUIRE(own != 0);
    const K::EntityId nailer = PW::ItemInSlot(solo, own, 1);
    REQUIRE_MESSAGE(nailer != 0, "[sv-solo-entry] the Nailer in its slot");
    CHECK_MESSAGE(solo.Get<PW::Magazine>(nailer)->rounds == 7U, "[sv-solo-entry]");
    const K::EntityId stack = PW::ItemInSlot(solo, own, 4);
    REQUIRE(stack != 0);
    CHECK_MESSAGE(solo.Get<PW::Stack>(stack)->count == 30U, "[sv-solo-entry]");
    // The refused entry is in the stash, the others stay carried, the record as it was: one write.
    auto save = PC::ReadSave(path);
    REQUIRE(save.has_value());
    CHECK_MESSAGE(save->carried == (std::vector<PW::CarriedItem>{EnteringSave().carried[0], EnteringSave().carried[1]}), "[sv-solo-refused-moved]");
    CHECK_MESSAGE(save->stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 5}, {"ghost", 0, 0}}), "[sv-solo-refused-moved]");
    CHECK(save->record == (PC::PlayerRecord{1, 4}));
    const std::string afterEntry = FileText(path);
    setup.Frames(10);
    CHECK_MESSAGE(FileText(path) == afterEntry, "[sv-solo-refused-once] not written again");
    // Killed once (it respawns with its items), five rounds fired after (as the game would), then the evacuation: the
    // carried list is what the player has now.
    PW::PlayerCombat dead = *solo.Get<PW::PlayerCombat>(own);
    dead.hp = 0;
    dead.life = object_fps_pvp::sim::LifeState::Dead;
    dead.respawnTick = TickOf(solo) + 10;
    solo.Insert(own, dead);
    setup.Frames(16);
    REQUIRE(solo.Get<PW::PlayerCombat>(own)->life == object_fps_pvp::sim::LifeState::Alive);
    REQUIRE_MESSAGE(PW::ItemInSlot(solo, own, 1) == nailer, "the Nailer stays with the player through its death");
    solo.GetMut<PW::Magazine>(nailer)->rounds = 2;
    setup.Frames(2);
    EvacuateSolo(setup);
    save = PC::ReadSave(path);
    REQUIRE(save.has_value());
    CHECK_MESSAGE(save->carried == (std::vector<PW::CarriedItem>{{"nailer_v2", "primary", 2, 0}, {"nail_ammo", "pocket_2", 0, 30}}),
                  "[sv-solo-write-back] " << FileText(path));
    CHECK_MESSAGE(save->stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 5}, {"ghost", 0, 0}}), "[sv-solo-stash-kept] " << FileText(path));
    CHECK_MESSAGE(save->record == (PC::PlayerRecord{2, 5}), "[sv-solo-record] " << save->record.games << " " << save->record.deaths);
}

TEST_CASE("client: single player: refused entries that cannot be moved to the stash at the entry are moved by the evacuation") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, EnteringSave()).has_value());
    const PC::ScreenChange game{.screen = PC::Screen::SoloGame, .arena = "pvp_training_v1", .stage = "field", .carried = EnteringSave().carried};
    Setup setup(1, 4, 0, game, directory.Utf8());
    // The player's directory becomes a file while the player is made: the save at its path can be neither read nor written.
    const std::filesystem::path moved = directory.path.string() + ".moved";
    std::filesystem::rename(directory.path, moved);
    { std::ofstream(directory.path, std::ios::binary) << "not a directory"; }
    PlaySolo(setup);
    setup.Frames(4);
    const std::string atEntry = FileText((moved / "save.json").string());
    std::filesystem::remove(directory.path);
    std::filesystem::rename(moved, directory.path);
    CHECK_MESSAGE(PC::ReadSave(path).value() == EnteringSave(),
                  "[sv-solo-stash-retried] the entry's write failed: the save as it was " << atEntry);
    EvacuateSolo(setup);
    const auto save = PC::ReadSave(path);
    REQUIRE(save.has_value());
    CHECK_MESSAGE(save->carried == (std::vector<PW::CarriedItem>{EnteringSave().carried[0], EnteringSave().carried[1]}),
                  "[sv-solo-stash-retried] " << FileText(path));
    CHECK_MESSAGE(save->stash == (std::vector<PC::StashedItem>{{"nail_ammo", 0, 5}, {"ghost", 0, 0}}),
                  "[sv-solo-stash-retried] " << FileText(path));
}

// What a single player's game brings back replaces the carried list, and the receipt of the multiplayer game still open
// would then empty it (quest-core declaration 2.6).
TEST_CASE("client: single player: while a multiplayer game's hand-in has no receipt in the save, no game takes the carried list") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    PC::PlayerSave save = EnteringSave();
    save.entry = PC::SaveEntry{7, 9, 1, PC::EntryAddress{"127.0.0.1:40000"}, std::nullopt, false};
    // The field takes the carried list; as shipped, the training ground reads nothing of it and the safehouse shows a copy.
    bool takes = true;
    bool enters = false;
    std::string map = "pvp_training_v1";
    SUBCASE("handed in, no receipt") {}
    SUBCASE("handed in, no receipt: a stage that takes nothing") {
        takes = false;
        enters = true;
    }
    SUBCASE("handed in, no receipt: the safehouse") {
        takes = false;
        enters = true;
        map = "safehouse_team";
    }
    SUBCASE("the receipt written") {
        save.entry->received = true;
        enters = true;
    }
    REQUIRE(PC::WriteSave(path, save).has_value());
    const std::string before = FileText(path);
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, takes ? AllOnField() : ShippedContent());
    setup.Load();
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
    setup.Load();
    ChooseMap(setup, map);
    setup.Press(I::KeyCode::Enter);  // 開始
    setup.Frames(2);
    CHECK_MESSAGE((setup.Screen().screen == PC::Screen::SoloGame) == enters, "[qc-unsettled-solo] " << setup.Binding("status"));
    if (!enters) {
        CHECK_MESSAGE(setup.Binding("status") == "前の対戦の持ち物がまだ確定していません。ゲームを起動し直してください", "[qc-unsettled-solo] " << setup.Binding("status"));
        CHECK_MESSAGE(FileText(path) == before, "[qc-unsettled-solo] the save as it was");
    }
}

TEST_CASE("client: training: a single player's game on the training stage reads and writes nothing of the save") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, EnteringSave()).has_value());
    const std::string before = FileText(path);
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    setup.Load();
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
    setup.Load();
    ChooseMap(setup, "pvp_training_v1");
    setup.Press(I::KeyCode::Enter);  // 開始
    REQUIRE(setup.Screen().screen == PC::Screen::SoloGame);
    CHECK_MESSAGE(setup.Screen().stage == "training", "[pvp-train-solo-reads] " << setup.Screen().stage);
    CHECK_MESSAGE(setup.Screen().carried.empty(), "[pvp-train-solo-reads] the room read nothing: empty-handed");
    PlaySolo(setup);
    K::World& solo = setup.Solo();
    const K::EntityId own = PW::OwnPlayer(solo);
    REQUIRE(own != 0);
    CHECK_MESSAGE(PW::ItemInSlot(solo, own, 1) == 0, "[pvp-train-solo-reads] nothing in hand");
    PW::PlayerCombat dead = *solo.Get<PW::PlayerCombat>(own);
    dead.hp = 0;
    dead.life = object_fps_pvp::sim::LifeState::Dead;
    dead.respawnTick = TickOf(solo) + 10;
    solo.Insert(own, dead);
    setup.Frames(16);
    EvacuateSolo(setup);
    CHECK_MESSAGE(FileText(path) == before, "[pvp-train-solo-writes] the save untouched: " << FileText(path));
}

TEST_CASE("client: single player: a save that does not read keeps the player in the room, unwritten; a game left midway writes nothing") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    std::filesystem::create_directories(directory.path);
    const std::string broken = R"({"version": 7, "carried": []})";
    {
        std::ofstream out(path, std::ios::binary);
        out << broken;
    }
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, AllOnField());
    setup.Load();
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
    setup.Load();
    CHECK_MESSAGE(setup.Binding("record").find("記録の形式が違います") != std::string::npos, "[sv-solo-unreadable-shown] " << setup.Binding("record"));
    ChooseMap(setup, "pvp_training_v1");
    setup.Press(I::KeyCode::Enter);  // 開始
    setup.Frames(2);
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::SoloRoom, "[sv-solo-unreadable-stays]");
    CHECK_MESSAGE(setup.Binding("status").find("version is 7") != std::string::npos, "[sv-solo-unreadable-stays] " << setup.Binding("status"));
    CHECK_MESSAGE(FileText(path) == broken, "[sv-solo-unreadable-kept]");
    // A save that reads (nothing refused): played, the player killed, then the game left without the evacuation.
    PC::PlayerSave readable = EnteringSave();
    readable.carried.pop_back();
    REQUIRE(PC::WriteSave(path, readable).has_value());
    const std::string before = FileText(path);
    setup.Press(I::KeyCode::Enter);  // 開始
    REQUIRE(setup.Screen().screen == PC::Screen::SoloGame);
    PlaySolo(setup);
    const K::EntityId own = PW::OwnPlayer(setup.Solo());
    REQUIRE(own != 0);
    PW::PlayerCombat dead = *setup.Solo().Get<PW::PlayerCombat>(own);
    dead.hp = 0;
    dead.life = object_fps_pvp::sim::LifeState::Dead;
    dead.respawnTick = TickOf(setup.Solo()) + 10;
    setup.Solo().Insert(own, dead);
    setup.Frames(16);
    setup.Client().ResourceMut<PC::ScreenRequest>()->next = PC::ScreenChange{.screen = PC::Screen::Menu};
    setup.Frames(2);
    REQUIRE(setup.Screen().screen == PC::Screen::Menu);
    CHECK_MESSAGE(FileText(path) == before, "[sv-solo-midway-unwritten] " << FileText(path));
}

TEST_CASE("client: leaving the game closes the connection; a new game connects again and sees nothing of the last") {
    // Seat rules that keep no seat (the shipped ones keep it until the game ends).
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, HoldContent(0.0));
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).playing; }));
    REQUIRE(PlayerOf(GameWorld(*setup.match), 1) != 0);
    // To the lobby (as its screen's System would ask): the lobby's Sim World has no target, so the session closes.
    setup.Client().ResourceMut<PC::ScreenRequest>()->next = PC::ScreenChange{.screen = PC::Screen::Lobby};
    setup.Frame();
    REQUIRE(setup.Screen().screen == PC::Screen::Lobby);
    setup.Frames(20);
    CHECK_MESSAGE(setup.client->Buffer().Find<N::NetService>()->Client() == nullptr, "[pvp-screen-leave-closes] no session");
    CHECK_MESSAGE(PlayerOf(GameWorld(*setup.match), 1) == 0, "[pvp-screen-leave-match] the Match took the player off");
    // The game again. While the Sim World is held elsewhere (lent, as on its own thread), the new Frame World's first
    // frame sees no picture of the last game.
    setup.Client().ResourceMut<PC::ScreenRequest>()->next = GameScreen();
    setup.Frame();
    REQUIRE(setup.Screen().screen == PC::Screen::MultiGame);
    {
        auto lent = setup.client->Lend("Sim");
        REQUIRE(static_cast<bool>(lent));
        REQUIRE(static_cast<bool>(setup.client->RunFrame()));
        setup.client->Return(std::move(*lent));
    }
    CHECK_MESSAGE(!PC::StatusOf(setup.Client()).playing, "[pvp-screen-exchange-reset] the last game's own player is not shown");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).playing; }), "[pvp-screen-reconnects] the new game is played");
    CHECK(setup.Screen().screen == PC::Screen::MultiGame);
}

namespace {

// A Gateway that speaks the external protocol v1 (gateway-client-handoff section 2) for one user, on a loopback
// listener (tests/common/os): every request it is sent, in order; a room made by the user, readied and started.
class FakeGateway final {
public:
    struct Seen final {
        std::string method;
        std::string target;
        std::string authorization;
        std::string key;
        std::string body;
    };

    FakeGateway() {
        REQUIRE(listener_.Ok());
        thread_ = std::thread([this] { Serve(); });
    }
    ~FakeGateway() {
        stop_ = true;
        thread_.join();
    }
    [[nodiscard]] GYO::Engine::OS::SocketAddress Address() const { return listener_.Address(); }
    [[nodiscard]] std::vector<Seen> Requests() {
        const std::lock_guard<std::mutex> lock(mutex_);
        return seen_;
    }
    // An open room of another user (user 9, "KAI") the lobby lists and the user can join: its map and its players of 4.
    struct Offered final {
        std::uint64_t id = 0;
        int players = 2;
        std::string map = "pvp_corners_v1";
    };
    // The rooms of others, in the order listed.
    void OfferRooms(std::vector<Offered> rooms) {
        const std::lock_guard<std::mutex> lock(mutex_);
        offered_ = std::move(rooms);
    }
    void OfferRoom(const std::uint64_t id) { OfferRooms({Offered{.id = id}}); }
    // Calls of method to target are held (not answered) until released: a call in flight while the player acts.
    // Held() counts the calls that came while held.
    void Hold(std::string method, std::string target) {
        const std::lock_guard<std::mutex> lock(mutex_);
        held_ = {std::move(method), std::move(target)};
    }
    void Release() {
        const std::lock_guard<std::mutex> lock(mutex_);
        held_.reset();
    }
    [[nodiscard]] int Held() const { return heldCount_; }
    // Reads of room 3 answer 503 busy (the Gateway's trouble) while on.
    void FailRoomReads(const bool fail) { failRoomReads_ = fail; }
    // Reads of room 3 answer 200 with a body that is not a room while on.
    void GarbleRoomReads(const bool garble) { garbleRoomReads_ = garble; }
    // A started room 3 gives a connect whose server is not an address.
    void BadConnect(const bool bad) { badConnect_ = bad; }
    // Room 3's map, as its answers say it (an expedition's id; a room made here says the one it was made with).
    void PlayMap(std::string expedition) {
        const std::lock_guard<std::mutex> lock(mutex_);
        map_ = std::move(expedition);
    }
    // The room's match has ended: reads of the room answer 410 match_ended.
    void EndMatch() {
        const std::lock_guard<std::mutex> lock(mutex_);
        ended_ = true;
    }
    // Room 3's member (user 7) is named this in its answers (empty: no name field, as before names).
    void NameMember(std::string name) {
        const std::lock_guard<std::mutex> lock(mutex_);
        memberName_ = std::move(name);
    }
    // Room 3 is started (its reads give the member's connect).
    void StartRoom() {
        const std::lock_guard<std::mutex> lock(mutex_);
        starting_ = false;
        started_ = true;
    }
    // Room 3's start answers as the Gateway does (start-to-loading declaration 3.1): at once, the room starting; its reads
    // say starting until StartRoom or FailStart. Off: the start answers the room started (an older Gateway's way).
    void StartLater(const bool later) {
        const std::lock_guard<std::mutex> lock(mutex_);
        startLater_ = later;
    }
    // Room 3 starts (another owner pressed start): its reads say starting.
    void BeginStarting() {
        const std::lock_guard<std::mutex> lock(mutex_);
        starting_ = true;
    }
    // Room 3's start found no Match: its reads say open, with why (start_error).
    void FailStart(std::string code) {
        const std::lock_guard<std::mutex> lock(mutex_);
        starting_ = false;
        startError_ = std::move(code);
    }
    // Starts of room 3 are refused with this code (409) while it is set.
    void RefuseStart(std::string code) {
        const std::lock_guard<std::mutex> lock(mutex_);
        refuseStart_ = std::move(code);
    }
    // Room 3 has these members too (JSON objects), after the player.
    void SeatOthers(std::vector<std::string> others) {
        const std::lock_guard<std::mutex> lock(mutex_);
        others_ = std::move(others);
    }
    // Room 3 is owned by user 9 (ready), with this player (user 7) a member: the player is not its owner.
    void OwnedByAnother() {
        const std::lock_guard<std::mutex> lock(mutex_);
        owner_ = 9;
    }
    [[nodiscard]] int TimesAsked(const std::string& method, const std::string& target) {
        int asked = 0;
        for (const Seen& seen : Requests()) asked += seen.method == method && seen.target == target ? 1 : 0;
        return asked;
    }
    [[nodiscard]] int StartsAsked() { return TimesAsked("POST", "/v1/rooms/3/start"); }
    // The next read of the rooms answers 401 session_expired (once).
    void ExpireSession() {
        const std::lock_guard<std::mutex> lock(mutex_);
        expire_ = true;
    }

private:
    static std::string Header(const std::string& request, const std::string& name) {
        std::string lower = request;
        for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const std::string key = "\r\n" + name + ":";
        const std::size_t at = lower.find(key);
        if (at == std::string::npos) return {};
        std::size_t start = at + key.size();
        while (start < request.size() && request[start] == ' ') ++start;
        return request.substr(start, request.find("\r\n", start) - start);
    }
    static std::string Answer(const int status, const std::string& body) {
        return "HTTP/1.1 " + std::to_string(status) + " X\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(body.size()) +
               "\r\n\r\n" + body;
    }
    // The members a room of the list and a room read have in common.
    static std::string OfferedJson(const Offered& room, const int players) {
        return "\"id\":" + std::to_string(room.id) + ",\"team_rules\":\"survival\",\"map\":\"" + room.map + "\",\"players\":" + std::to_string(players) +
               ",\"capacity\":4,\"state\":\"open\"";
    }
    std::string RoomJson(const bool withConnect) const {
        const std::string other = owner_ == 7 ? std::string() : "{\"userId\":" + std::to_string(owner_) + ",\"ready\":true},";
        std::string json = "{\"id\":3,\"team_rules\":\"" + teamRules_ + "\",\"map\":\"" + map_ + "\",\"players\":1,\"capacity\":4,\"state\":\"" +
                           (started_ ? "started" : starting_ ? "starting" : "open") + "\",\"owner\":" + std::to_string(owner_) + ",\"members\":[" + other +
                           "{\"userId\":7," + (memberName_.empty() ? std::string() : "\"name\":\"" + memberName_ + "\",") + "\"ready\":" +
                           (ready_ ? "true" : "false") + "}";
        for (const std::string& seated : others_) json += "," + seated;
        json += "]";
        if (!startError_.empty()) json += ",\"start_error\":\"" + startError_ + "\"";
        if (withConnect && started_) {
            json += std::string(",\"connect\":{\"server\":\"") + (badConnect_ ? "not-an-address" : "127.0.0.1:47000") + "\",\"userId\":7,\"token\":\"00ff\"}";
        }
        return json + "}";
    }
    std::pair<int, std::string> Route(const std::string& method, const std::string& target, const std::string& body) {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (method == "POST" && target == "/v1/session") return {200, "{\"userId\":7,\"sessionToken\":\"session-token-" + std::to_string(++sessions_) + "\",\"expiresAt\":99}"};
        if (method == "GET" && target == "/v1/rooms") {
            if (std::exchange(expire_, false)) return {401, "{\"error\":\"session_expired\"}"};
            std::string rooms;
            for (const Offered& room : offered_) rooms += (rooms.empty() ? "{" : ",{") + OfferedJson(room, room.players) + "}";
            return {200, "{\"rooms\":[" + rooms + "]}"};
        }
        if (method == "POST" && target == "/v1/rooms") {
            const auto field = [&body](const std::string& name) {
                const std::size_t at = body.find("\"" + name + "\":\"");
                if (at == std::string::npos) return std::string();
                const std::size_t start = at + name.size() + 4;
                return body.substr(start, body.find('"', start) - start);
            };
            teamRules_ = field("team_rules");
            map_ = field("map");
            return {200, RoomJson(false)};
        }
        for (const Offered& room : offered_) {
            const std::string path = "/v1/rooms/" + std::to_string(room.id);
            const bool join = method == "POST" && (target == path + "/join" || target == path + "/ready");
            if (!join && !(method == "GET" && target == path)) continue;
            const std::string members = "{\"userId\":9,\"name\":\"KAI\",\"ready\":true},{\"userId\":7,\"ready\":false}";
            return {200, "{" + OfferedJson(room, room.players + 1) + ",\"owner\":9,\"members\":[" + (join ? std::string() : members) + "]}"};
        }
        if (method == "GET" && target == "/v1/rooms/3") {
            if (failRoomReads_) return {503, "{\"error\":\"busy\"}"};
            if (garbleRoomReads_) return {200, "{\"room\""};
            if (ended_) return {410, "{\"error\":\"match_ended\"}"};
            return {200, RoomJson(true)};
        }
        if (method == "POST" && target == "/v1/rooms/3/ready") {
            ready_ = body.find("true") != std::string::npos;
            return {200, RoomJson(false)};
        }
        if (method == "POST" && target == "/v1/rooms/3/start") {
            if (!refuseStart_.empty()) return {409, "{\"error\":\"" + refuseStart_ + "\"}"};
            if (!ready_) return {409, "{\"error\":\"not_all_ready\"}"};
            if (startLater_) {
                starting_ = true;
                startError_.clear();
                return {200, RoomJson(false)};
            }
            started_ = true;
            return {200, RoomJson(true)};
        }
        if (method == "POST" && target.ends_with("/leave")) return {200, "{\"left\":true}"};
        return {404, "{\"error\":\"unknown_route\"}"};
    }
    void Serve() {
        while (!stop_) {
            if (!listener_.Accept(std::chrono::milliseconds(50))) continue;
            const auto request = listener_.ReceiveRequest();
            if (!request) {
                listener_.CloseAccepted();
                continue;
            }
            const std::size_t space = request->find(' ');
            const std::size_t space2 = request->find(' ', space + 1);
            const std::string method = request->substr(0, space);
            const std::string target = request->substr(space + 1, space2 - space - 1);
            const std::size_t bodyAt = request->find("\r\n\r\n");
            const std::string body = bodyAt == std::string::npos ? std::string() : request->substr(bodyAt + 4);
            {
                const std::lock_guard<std::mutex> lock(mutex_);
                seen_.push_back({method, target, Header(*request, "authorization"), Header(*request, "idempotency-key"), body});
            }
            const auto holding = [&] {
                const std::lock_guard<std::mutex> lock(mutex_);
                return held_ && held_->first == method && held_->second == target;
            };
            if (holding()) {
                ++heldCount_;
                while (!stop_ && holding()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            const auto [status, answer] = Route(method, target, body);
            (void)listener_.Send(Answer(status, answer));
            listener_.CloseAccepted();
        }
    }

    GYO::Test::LoopbackListener listener_;
    std::atomic<bool> stop_{false};
    std::optional<std::pair<std::string, std::string>> held_;
    std::atomic<int> heldCount_{0};
    std::atomic<bool> failRoomReads_{false};
    std::atomic<bool> garbleRoomReads_{false};
    std::atomic<bool> badConnect_{false};
    std::thread thread_;
    std::mutex mutex_;
    std::vector<Seen> seen_;
    std::vector<Offered> offered_;
    bool expire_ = false;
    bool ended_ = false;
    int sessions_ = 0;
    std::string teamRules_ = "survival";
    std::string memberName_;
    std::vector<std::string> others_;
    std::string map_ = "pvp_training_v1";
    bool ready_ = false;
    bool started_ = false;
    bool starting_ = false;
    bool startLater_ = false;
    std::string startError_;
    std::string refuseStart_;
    std::uint64_t owner_ = 7;
};

// The root whose canvas is shown, or 0.
K::EntityId PageShown(Setup& setup, const std::string_view canvas) {
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(id);
        if (state != nullptr && state->shown && state->spawnedCanvas == canvas) return id;
    }
    return 0;
}

// What a page's bindings hold, on the root that shows the canvas (Setup::Binding reads the first root's): a string, or a
// boolean ("true", "false"); empty: neither.
std::string PageBinding(Setup& setup, const std::string_view canvas, const std::string_view id) {
    const auto* bindings = setup.Client().Get<GYO::Engine::Ui::UiBindings>(PageShown(setup, canvas));
    const auto* value = bindings != nullptr ? bindings->Find(id) : nullptr;
    if (value == nullptr) return {};
    if (const auto* flag = std::get_if<bool>(value)) return *flag ? "true" : "false";
    const auto* text = std::get_if<std::string>(value);
    return text != nullptr ? *text : std::string();
}

bool Asked(FakeGateway& gateway, const std::string& method, const std::string& target) {
    for (const FakeGateway::Seen& seen : gateway.Requests()) {
        if (seen.method == method && seen.target == target) return true;
    }
    return false;
}

// A field of a list's row (a string; empty: no such row).
std::string ListLine(Setup& setup, const std::size_t row, const std::string_view id, const std::string_view field = "line") {
    const auto* bindings = setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root());
    if (bindings == nullptr) return {};
    const auto* value = bindings->Find(id);
    const auto* list = value != nullptr ? std::get_if<GYO::Engine::Ui::UiList>(value) : nullptr;
    if (list == nullptr || row >= list->items.size()) return {};
    const auto found = list->items[row].fields.find(field);
    const auto* text = found != list->items[row].fields.end() ? std::get_if<std::string>(&found->second) : nullptr;
    return text != nullptr ? *text : std::string();
}

// The middles of the page's elements of these ids, from the left, in the pages' units from the window's middle.
std::vector<float> MiddlesOf(Setup& setup, const std::set<std::string>& ids) {
    const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
    REQUIRE((state != nullptr && state->shown));
    const auto canvas = GYO::Engine::Ui::CanvasFitOf(*state);
    REQUIRE(canvas.has_value());
    std::set<float> middles;
    for (const K::EntityId entity : setup.Client().Entities()) {
        const auto* node = setup.Client().Get<GYO::Engine::Ui::UiNode>(entity);
        const auto* computed = setup.Client().Get<GYO::Engine::Ui::UiComputedNode>(entity);
        if (node == nullptr || computed == nullptr || node->root != setup.Root() || !computed->shown || !ids.contains(node->element->id)) continue;
        const GYO::Engine::Math::Rect& b = computed->boundsPixels;
        middles.insert((b.x + b.width * 0.5F - canvas->offset.x) / canvas->scale - canvas->size.x * 0.5F);
    }
    return {middles.begin(), middles.end()};
}

// The lobby's page "create", shown (N, let go again). Its focus is on 作成; Tab goes on to the map's ◀ and ▶, the rules'
// ◀ and ▶, 戻る (the bar's Esc, which does the same, is the pointer's only).
void OpenCreate(Setup& setup) {
    setup.Next().keys.push_back(Key(I::KeyCode::N));
    setup.Frames(1);
    setup.Next().keys.push_back(Key(I::KeyCode::N, I::ButtonState::Released));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageShown(setup, "create") != 0; }), "[pvp-lobby-create-page]");
}

} // namespace

TEST_CASE("client: gateway: the requests carry the session's token, an idempotency key on each change, and the answers read") {
    std::optional<PC::GatewaySession> session = PC::GatewaySession{7, "tok", 99};
    const auto create = PC::ToHttp(PC::CreateRoomRequest("survival", "pvp_training_v1", "k1"), "127.0.0.1:7700", session);
    CHECK(create.method == "POST");
    CHECK(create.target == "/v1/rooms");
    CHECK(create.host == "127.0.0.1:7700");
    CHECK(create.body == "{\"team_rules\":\"survival\",\"map\":\"pvp_training_v1\"}");
    bool bearer = false, key = false;
    for (const auto& header : create.headers) {
        bearer = bearer || (header.name == "Authorization" && header.value == "Bearer tok");
        key = key || (header.name == "Idempotency-Key" && header.value == "k1");
    }
    CHECK_MESSAGE(bearer, "[pvp-gw-bearer]");
    CHECK_MESSAGE(key, "[pvp-gw-key]");
    const auto list = PC::ToHttp(PC::ListRoomsRequest(), "127.0.0.1:7700", session);
    for (const auto& header : list.headers) CHECK(header.name != "Idempotency-Key");
    CHECK(PC::ReadyRequest(3, false, "k").body == "{\"ready\":false}");
    CHECK(PC::ReadyRequest(3, true, "k").target == "/v1/rooms/3/ready");

    std::string error;
    const auto room = PC::ParseRoom("{\"id\":3,\"team_rules\":\"survival\",\"map\":\"m\",\"players\":1,\"capacity\":4,\"state\":\"started\",\"owner\":7,"
                                    "\"members\":[{\"userId\":7,\"ready\":true}],\"connect\":{\"server\":\"1.2.3.4:5\",\"userId\":7,\"token\":\"ab\"}}",
                                    error);
    REQUIRE_MESSAGE(room.has_value(), error);
    CHECK(room->state == "started");
    REQUIRE(room->connect.has_value());
    CHECK(room->connect->server == "1.2.3.4:5");
    CHECK(room->members.size() == 1);
    CHECK_FALSE(PC::ParseRoom("{\"id\":\"x\"}", error).has_value());
    CHECK(PC::ErrorCodeOf("{\"error\":\"room_full\"}") == "room_full");
    CHECK(PC::RandomHex(16).size() == 32);
}

TEST_CASE("client: name: the settings' name, or the host name's first label; the settings keep it; an old file has none") {
    int asked = 0;
    const auto host = [&asked](std::optional<std::string> name) {
        return [&asked, name] {
            ++asked;
            return name;
        };
    };
    PC::ClientSettings settings;
    CHECK_MESSAGE(PC::PlayerNameCandidate(settings, host("Kuro-MacBook-Pro.local")) == "Kuro-MacBook-Pro", "[pvp-name-first-label]");
    CHECK(PC::PlayerNameCandidate(settings, host("kuro-pc.example.com")) == "kuro-pc");
    CHECK(PC::PlayerNameCandidate(settings, host("desktop-7")) == "desktop-7");
    CHECK(PC::PlayerNameCandidate(settings, host(".local")).empty());
    CHECK_MESSAGE(PC::PlayerNameCandidate(settings, host(std::nullopt)).empty(), "[pvp-name-no-host]");
    CHECK(asked == 5);
    settings.name = "甲 A";
    CHECK_MESSAGE(PC::PlayerNameCandidate(settings, host("host.local")) == "甲 A", "[pvp-name-settings]");
    settings.name = "";
    CHECK_MESSAGE(PC::PlayerNameCandidate(settings, host("host.local")).empty(), "[pvp-name-empty-chosen]");
    CHECK_MESSAGE(asked == 5, "[pvp-name-host-not-asked] the host name is asked although the settings have a name");
    // Cut at a UTF-8 boundary: 86 three-byte characters are 258 bytes, 85 of them fit in 256.
    std::string long_;
    for (int i = 0; i < 86; ++i) long_ += "名";
    settings.name = long_;
    const std::string cut = PC::PlayerNameCandidate(settings, host(std::nullopt));
    CHECK_MESSAGE(cut.size() == 255, "[pvp-name-cut] " << cut.size());
    CHECK(cut == long_.substr(0, 255));

    std::string error;
    for (const std::optional<std::string>& name : {std::optional<std::string>{}, std::optional<std::string>{""}, std::optional<std::string>{"名前 \"q\""}}) {
        PC::ClientSettings chosen;
        chosen.name = name;
        const auto decoded = PC::DecodeSettings(PC::EncodeSettings(chosen), error);
        REQUIRE_MESSAGE(decoded.has_value(), error);
        CHECK_MESSAGE(decoded->name == name, "[pvp-settings-name] " << PC::EncodeSettings(chosen));
    }
    const auto old = PC::DecodeSettings("{\"version\":1,\"resolution\":[1280,720],\"windowMode\":\"windowed\",\"vsync\":true}", error);
    REQUIRE_MESSAGE(old.has_value(), error);
    CHECK_FALSE(old->name.has_value());
    CHECK_FALSE(PC::DecodeSettings("{\"version\":1,\"resolution\":[1280,720],\"windowMode\":\"windowed\",\"vsync\":true,\"name\":7}", error).has_value());
}

TEST_CASE("client: name: the session is opened with the name; the room's names are read; a player without one is Player N") {
    CHECK_MESSAGE(PC::SessionRequest({"d", "名前"}).body == "{\"deviceId\":\"d\",\"name\":\"名前\"}", "[pvp-gw-session-name]");
    std::string error;
    // The identity service's answer has the name too; the Client does not need it (the room and the Match give it).
    CHECK(PC::ParseSession("{\"userId\":7,\"name\":\"甲\",\"sessionToken\":\"t\",\"expiresAt\":9}", error).has_value());
    const auto room = PC::ParseRoom("{\"id\":3,\"team_rules\":\"survival\",\"map\":\"m\",\"players\":2,\"capacity\":4,\"state\":\"open\",\"owner\":7,"
                                    "\"members\":[{\"userId\":7,\"name\":\"甲\",\"ready\":true},{\"userId\":9,\"ready\":false}]}",
                                    error);
    REQUIRE_MESSAGE(room.has_value(), error);
    REQUIRE(room->members.size() == 2);
    CHECK_MESSAGE(room->members[0].name == "甲", "[pvp-gw-member-name]");
    CHECK(room->members[1].name.empty());
    CHECK_FALSE(PC::ParseRoom("{\"id\":3,\"team_rules\":\"c\",\"map\":\"m\",\"players\":1,\"capacity\":4,\"state\":\"open\",\"owner\":7,"
                              "\"members\":[{\"userId\":7,\"name\":1,\"ready\":true}]}",
                              error)
                     .has_value());
    CHECK_MESSAGE(PC::PlayerLabel(12, "") == "Player 12", "[pvp-label-fallback]");
    CHECK_MESSAGE(PC::PlayerLabel(12, "甲 A") == "甲 A", "[pvp-label-name]");
}

TEST_CASE("client: name: the lobby signs in with the start's name; the room shows each member's name") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.NameMember("甲 A");
    Setup setup(1, 4, 0, LobbyFirst(), directory.Utf8(), gateway.Address(), {}, 0, [](PC::ClientStart& start) { start.name = "テスト 名前"; });
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return !gateway.Requests().empty(); }));
    const FakeGateway::Seen first = gateway.Requests().front();
    REQUIRE(first.target == "/v1/session");
    CHECK_MESSAGE(first.body.find("\"name\":\"テスト 名前\"") != std::string::npos, "[pvp-gw-session-name] " << first.body);
    // Make a room.
    OpenCreate(setup);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Room; }), setup.Binding("status"));
    setup.Load();
    CHECK_MESSAGE(FramesUntil(setup, [&] { return ListLine(setup, 1, "members", "name") == "甲 A"; }),
                  "[pvp-room-member-name] " << ListLine(setup, 1, "members", "name"));
}

TEST_CASE("client: gateway: the lobby lists and records; a made room is readied and started; the game connects where the room says") {
    TempDirectory directory;
    PC::PlayerSave save;
    save.record = {3, 2};
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), save).has_value());
    FakeGateway gateway;
    Setup setup(1, 4, 0, LobbyFirst(), directory.Utf8(), gateway.Address());
    setup.Load();
    // The record is the local save's, read when the lobby is entered.
    CHECK_MESSAGE(setup.Binding("record") == "戦績：出撃 3 回・死亡 2 回", "[pvp-gw-record] " << setup.Binding("record"));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Asked(gateway, "GET", "/v1/rooms"); }), "[pvp-gw-record] " << setup.Binding("notice"));
    const auto requests = gateway.Requests();
    REQUIRE_FALSE(requests.empty());
    CHECK_MESSAGE((requests.front().method == "POST" && requests.front().target == "/v1/session"), "[pvp-gw-session-first]");
    // The device id is kept in the player's directory.
    const auto device = PC::ReadLocalText(directory.Utf8() + "/device-id");
    REQUIRE((device && device->has_value()));
    CHECK((*device)->size() == 64);
    // Make a room on a map that is neither the first nor the arena a Client starts with: the map's ▶, twice.
    CHECK_MESSAGE(setup.Binding("map") == "セーフハウス", "[pvp-default-map] the lobby's: " << setup.Binding("map"));
    OpenCreate(setup);
    for (int i = 0; i < 2; ++i) setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    setup.Press(I::KeyCode::Enter);
    const object_fps_pvp::sim::ArenaContent& picked = ShippedContent()->arenas[1];
    REQUIRE(setup.Binding("map") == MapLabel(picked.id));
    for (int i = 0; i < 4; ++i) setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Room; }), "[pvp-gw-create] " << setup.Binding("status"));
    CHECK(setup.Screen().room == 3);
    CHECK(Asked(gateway, "POST", "/v1/rooms"));
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return !setup.Binding("team_rules").empty(); }));
    CHECK_MESSAGE(setup.Binding("map") == MapName(picked.id), "[pvp-room-map] " << setup.Binding("map"));
    CHECK_MESSAGE(PageBinding(setup, "room", "has_map") == (MapName(picked.id).empty() ? "false" : "true"), "[pvp-room-map] its line");
    // The room's team rule by its name: the installed survival, the lobby's first (map-is-map declaration 2.3).
    CHECK_MESSAGE(setup.Binding("team_rules") == "ルール: 生存", "[pvp-room-team-rules] " << setup.Binding("team_rules"));
    // Ready (the first button), then start (the second): the game, connected where the started room says.
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("ready") == "準備する"; }));
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Binding("ready") == "準備をやめる"; }), "[pvp-gw-ready] " << setup.Binding("status"));
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::MultiGame; }), "[pvp-gw-start] " << setup.Binding("status"));
    REQUIRE(setup.Screen().connect.has_value());
    const auto* server = std::get_if<GYO::Engine::OS::SocketAddress>(&setup.Screen().connect->server);
    REQUIRE(server != nullptr);
    CHECK_MESSAGE(server->ToString() == "127.0.0.1:47000", "[pvp-gw-connect]");
    CHECK(setup.Screen().connect->userId == 7);
    CHECK(setup.Screen().connect->token == std::vector<std::byte>{std::byte{0x00}, std::byte{0xff}});
    CHECK(setup.Screen().room == 3);
    CHECK_MESSAGE(HasResource<N::NetConnectTarget>(setup.Sim()), "[pvp-screen-sim-target] the game's Sim World has the target");
    CHECK_MESSAGE(setup.Sim().Resource<PW::LocalUser>()->userId == 7, "[pvp-gw-user] the player is the Gateway's user");
    // The room's map is the arena the game starts with (the Sim World's and the Frame World's), before any Match says.
    CHECK_MESSAGE(setup.Screen().arena == picked.id, "[pvp-gw-map] " << setup.Screen().arena);
    CHECK_MESSAGE(setup.Screen().teamRules == "survival", "[pvp-gw-team-rules] " << setup.Screen().teamRules);
    CHECK_MESSAGE(setup.Sim().Resource<PW::GameRules>()->arena.id == picked.id, "[pvp-gw-map-sim]");
    CHECK_MESSAGE(setup.Client().Resource<PW::GameRules>()->arena.id == picked.id, "[pvp-gw-map-frame]");
    CHECK(setup.Client().Resource<PW::LocalUser>()->userId == 7);
    // Every call after the session's carried its token; every change its own key.
    for (const FakeGateway::Seen& seen : gateway.Requests()) {
        if (seen.target == "/v1/session") continue;
        CHECK_MESSAGE(seen.authorization == "Bearer session-token-1", "[pvp-gw-token] " << seen.method << " " << seen.target);
        if (seen.method == "POST") CHECK_MESSAGE(!seen.key.empty(), "[pvp-gw-keys] " << seen.target);
    }
    // Give up (the loading screen's 中止, the focused button: this test's Match never answers, so the game never
    // loads): the room is left and the lobby comes back.
    for (int i = 0; i < 400; ++i) {
        const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
        if (state != nullptr && state->shown) break;
        setup.Frames(1);
    }
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Asked(gateway, "POST", "/v1/rooms/3/leave"); }), "[pvp-gw-leave-sent]");
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::Lobby, "[pvp-gw-leave]");
}

TEST_CASE("client: gateway: the lobby's record is the local save's, read when the lobby is entered; the Gateway is not asked for it") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    FakeGateway gateway;
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), gateway.Address());
    setup.Load();
    // The menu's second button (multiplayer): the lobby.
    const auto enterLobby = [&] {
        setup.Press(I::KeyCode::Tab);
        setup.Press(I::KeyCode::Enter);
        REQUIRE(setup.Screen().screen == PC::Screen::Lobby);
        setup.Load();
    };
    // The lobby's Back (the last of its focus order: Shift+Tab from the first, Enter): the menu again.
    const auto backToMenu = [&] {
        I::KeyboardInput back = Key(I::KeyCode::Tab);
        back.modifiers.Add(I::KeyModifier::Shift);
        setup.Next().keys.push_back(back);
        setup.Frames(1);
        setup.Press(I::KeyCode::Enter);
        REQUIRE(setup.Screen().screen == PC::Screen::Menu);
        setup.Load();
    };
    enterLobby();
    CHECK_MESSAGE(setup.Binding("record") == "戦績：まだありません", "[sv-lobby-record-none] " << setup.Binding("record"));
    // A save written while the lobby is shown is not read until the lobby is entered again.
    PC::PlayerSave save;
    save.record = {2, 5};
    REQUIRE(PC::WriteSave(path, save).has_value());
    REQUIRE(FramesUntil(setup, [&] { return Asked(gateway, "GET", "/v1/rooms"); }));
    setup.Frames(5);
    CHECK_MESSAGE(setup.Binding("record") == "戦績：まだありません", "[sv-lobby-record-once] " << setup.Binding("record"));
    backToMenu();
    enterLobby();
    CHECK_MESSAGE(setup.Binding("record") == "戦績：出撃 2 回・死亡 5 回", "[sv-lobby-record-shown] " << setup.Binding("record"));
    // A save that does not read: the lobby says why.
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << R"({"version": 7, "carried": []})";
    }
    backToMenu();
    enterLobby();
    CHECK_MESSAGE(setup.Binding("record").find("記録の形式が違います") != std::string::npos, "[sv-lobby-record-unreadable] " << setup.Binding("record"));
    CHECK_MESSAGE(!Asked(gateway, "GET", "/v1/saves/me"), "[sv-lobby-record-local] the lobby asked the Gateway for the record");
}

TEST_CASE("client: the lobby's rules button goes round the installed team rules; the maps do not follow it; the room is made with the one shown") {
    TempDirectory directory;
    FakeGateway gateway;
    Setup setup(1, 4, 0, LobbyFirst(), directory.Utf8(), gateway.Address(), {}, 0, {}, nullptr, TwoTeamRules());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("team_rules") == "生存"; }));
    CHECK(setup.Binding("map") == "旅");
    // The rules' ▶ (Tab from 作成: the map's ◀ and ▶, the rules' ◀ and ▶): the next team rule (team_rules.json's order),
    // then the first again.
    OpenCreate(setup);
    for (int i = 0; i < 4; ++i) setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    const auto shown = [&setup](const std::string_view id) { return PageBinding(setup, "create", id); };
    CHECK_MESSAGE(shown("team_rules") == "合作", "[pvp-lobby-team-rules] " << shown("team_rules"));
    CHECK_MESSAGE(shown("map") == "旅", "[pvp-lobby-team-rules] the maps are every team rule's: " << shown("map"));
    setup.Press(I::KeyCode::Enter);
    CHECK_MESSAGE(shown("team_rules") == "生存", "[pvp-lobby-team-rules] " << shown("team_rules"));
    setup.Press(I::KeyCode::Enter);
    // 戻る, then 作成: the room is made with the team rule shown.
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Room; }), setup.Binding("status"));
    bool made = false;
    for (const FakeGateway::Seen& seen : gateway.Requests()) {
        if (seen.method == "POST" && seen.target == "/v1/rooms") made = seen.body.find("\"team_rules\":\"coop\"") != std::string::npos;
    }
    CHECK_MESSAGE(made, "[pvp-lobby-team-rules] the room is made with the team rule's id");
    setup.Load();
    CHECK_MESSAGE(FramesUntil(setup, [&] { return setup.Binding("team_rules") == "ルール: 合作"; }), "[pvp-room-team-rules] " << setup.Binding("team_rules"));
}

TEST_CASE("client: expeditions: a room's map is an expedition: made and shown by it; the started game plays its first leg") {
    TempDirectory directory;
    FakeGateway gateway;
    Setup setup(1, 4, 0, LobbyFirst(), directory.Utf8(), gateway.Address(), {}, 0, {}, nullptr, TwoExpeditions());
    setup.Load();
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Binding("map") == "旅"; }), "[pvp-exp-name] " << setup.Binding("map"));
    // The map's ▶, then 作成.
    OpenCreate(setup);
    for (int i = 0; i < 2; ++i) setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(PageBinding(setup, "create", "map") == "固定", "[pvp-exp-name] " << PageBinding(setup, "create", "map"));
    for (int i = 0; i < 4; ++i) setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Room; }), setup.Binding("status"));
    bool made = false;
    for (const FakeGateway::Seen& seen : gateway.Requests()) {
        if (seen.method == "POST" && seen.target == "/v1/rooms") made = seen.body.find("\"map\":\"fixed\"") != std::string::npos;
    }
    CHECK_MESSAGE(made, "[pvp-exp-room-map-id] the room is made with the expedition's id");
    setup.Load();
    CHECK_MESSAGE(FramesUntil(setup, [&] { return setup.Binding("map") == "固定"; }), "[pvp-exp-name] " << setup.Binding("map"));
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("ready") == "準備する"; }));
    setup.Press(I::KeyCode::Enter);
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("ready") == "準備をやめる"; }));
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::MultiGame; }), setup.Binding("status"));
    CHECK_MESSAGE(setup.Screen().arena == "pvp_training_v1", "[pvp-exp-room-leg] " << setup.Screen().arena);
    CHECK_MESSAGE(setup.Screen().teamRules == "survival", "[pvp-exp-room-leg] the room's team rule: " << setup.Screen().teamRules);
    CHECK_MESSAGE(setup.Screen().expedition == "fixed", "[pvp-exp-room-leg] " << setup.Screen().expedition);
    CHECK_MESSAGE(setup.Sim().Resource<PW::GameRules>()->arena.id == "pvp_training_v1", "[pvp-exp-room-leg]");
}

TEST_CASE("client: gateway: a listed room is joined; a lost session is opened again; a Gateway nobody answers at is told") {
    {
        TempDirectory directory;
        FakeGateway gateway;
        gateway.OfferRoom(5);
        Setup setup(1, 4, 0, LobbyFirst(), directory.Utf8(), gateway.Address());
        setup.Load();
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return ListLine(setup, 0, "rooms", "number") == "5"; }), "[pvp-gw-list] " << setup.Binding("notice"));
        gateway.ExpireSession();
        // Within a few lists the session is opened again (a second POST /v1/session) and the list goes on.
        REQUIRE_MESSAGE(FramesUntil(setup, [&] {
                            int sessions = 0;
                            for (const auto& seen : gateway.Requests()) sessions += seen.target == "/v1/session" ? 1 : 0;
                            return sessions == 2;
                        }),
                        "[pvp-gw-reopen] the session is opened again");
        CHECK_MESSAGE(FramesUntil(setup, [&] {
                          const auto all = gateway.Requests();
                          return !all.empty() && all.back().target == "/v1/rooms" && all.back().authorization == "Bearer session-token-2";
                      }),
                      "[pvp-gw-reopen] the list is asked again with the new token");
        // Join: Enter on the first row.
        setup.Press(I::KeyCode::Enter);
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Room; }), "[pvp-gw-join] " << setup.Binding("status"));
        CHECK(setup.Screen().room == 5);
        CHECK(Asked(gateway, "POST", "/v1/rooms/5/join"));
        // Not the owner (user 9 is): the start is the owner's. This player has no such button, and is told whom it waits
        // for; Space is its 準備する.
        setup.Load();
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageBinding(setup, "room", "member") == "true"; }), setup.Binding("status"));
        CHECK_MESSAGE(PageBinding(setup, "room", "owner") == "false", "[pvp-room-start-owner]");
        CHECK_MESSAGE(setup.Binding("main") == "準備する", "[pvp-room-start-owner] " << setup.Binding("main"));
        CHECK_MESSAGE(MiddlesOf(setup, {"start"}).empty(), "[pvp-room-start-hidden] no such button to press");
        setup.Press(I::KeyCode::Space);
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Asked(gateway, "POST", "/v1/rooms/5/ready"); }), "[pvp-room-start-refused] Space readies");
        // The word on the player's last action (C: the room's number copied) stays through the reads of the room that follow.
        setup.Press(I::KeyCode::C);
        CHECK_MESSAGE(setup.Binding("status") == "部屋番号をコピーしました", "[pvp-room-said-stays] " << setup.Binding("status"));
        const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(1600);
        while (std::chrono::steady_clock::now() < until) {
            setup.Frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK_MESSAGE(setup.Binding("status") == "部屋番号をコピーしました", "[pvp-room-said-stays] " << setup.Binding("status"));
        CHECK_MESSAGE(!Asked(gateway, "POST", "/v1/rooms/5/start"), "[pvp-room-start-refused] the Gateway was asked");
    }
    TempDirectory directory;
    Setup setup(1, 4, 0, LobbyFirst(), directory.Utf8());
    setup.Load();
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Binding("notice").find("接続できません") != std::string::npos; }, 2000),
                    "[pvp-gw-unreachable] " << setup.Binding("notice"));
}

// The whole line, run by the services' Go test TestTheRealClientPlaysThroughTheGateway (CTest
// object_fps_pvp.gateway_client, label network): the Gateway at GYO_PVP_GATEWAY with real Matches behind it, this
// Client over UDP. Without the variable the case says so and ends.
TEST_CASE("client: the loading screen covers the game until it is loaded and drawn; then the Match is told it is ready") {
    Setup setup;
    setup.Frame();  // the first frame enters the loading page
    REQUIRE_MESSAGE(setup.Root() != 0, "[pvp-loading-first] the loading page's root is there");
    const auto* overlay = setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root());
    CHECK_MESSAGE(overlay->canvas == "loading", "[pvp-loading-first] the first frame shows nothing of the game");
    double last = 0.0;
    bool monotonic = true;
    bool sawProgress = false;
    // The drawing as the program reports it: a frame shown each frame, no draw skipped.
    std::uint64_t shown = 0;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] {
                        setup.Client().SetResource(PC::DrawnFrames{true, ++shown, 0});
                        const PC::ClientStatus status = PC::StatusOf(setup.Client());
                        monotonic = monotonic && status.progress >= last;
                        sawProgress = sawProgress || (status.progress > 0.0 && status.progress < 1.0);
                        last = status.progress;
                        if (!status.ready) {
                            const auto* root = setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root());
                            if (root == nullptr || root->canvas != "loading") return true;
                        }
                        return status.ready;
                    }),
                    "[pvp-loading-ready] the game was loaded, drawn and its own player came");
    CHECK_MESSAGE(PC::StatusOf(setup.Client()).ready, "[pvp-loading-covers] the loading screen stayed until ready");
    CHECK(monotonic);
    CHECK_MESSAGE(sawProgress, "[pvp-loading-progress] the bar moved through the loading");
    CHECK(last == 1.0);
    // The input says so: the Match's player of this Client is ready.
    REQUIRE_MESSAGE(FramesUntil(setup, [&] {
                        const K::EntityId own = PlayerOf(GameWorld(*setup.match), 1);
                        return own != 0 && GameWorld(*setup.match).Get<PW::PlayerInput>(own) != nullptr &&
                               GameWorld(*setup.match).Get<PW::PlayerInput>(own)->Held(PW::kHoldReady);
                    }),
                    "[pvp-loading-told] the Match's player of this Client says it is ready");
    // A Match played from the first step: the screen is gone.
    setup.Frames(2);
    const auto* after = setup.Root() != 0 ? setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root()) : nullptr;
    CHECK_MESSAGE((after == nullptr || after->canvas != "loading"), "[pvp-loading-gone]");
    // The game shows when it begins, without the pause (the player's report: it paused as soon as it began, the pointer
    // being not yet the game's); it takes the pointer without a click (HANDOFF v8-arch-gyo2-pointer-on-enter).
    setup.Frames(5);
    CHECK(PC::StatusOf(setup.Client()).captured);
    const auto* later = setup.Root() != 0 ? setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root()) : nullptr;
    CHECK_MESSAGE((later == nullptr || later->canvas != "pause"), "[pvp-play-not-paused] no pause when the game begins");
}

TEST_CASE("client: gateway: a read of the room asked before the player got ready does not turn the button back") {
    TempDirectory directory;
    FakeGateway gateway;
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("ready") == "準備する" && Asked(gateway, "GET", "/v1/rooms/3"); }));
    // A read of the room goes out and is held: the player gets ready meanwhile.
    gateway.Hold("GET", "/v1/rooms/3");
    const auto begin = std::chrono::steady_clock::now();
    while (gateway.Held() == 0 && std::chrono::steady_clock::now() - begin < std::chrono::seconds(5)) {
        setup.Frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    REQUIRE(gateway.Held() == 1);
    setup.Press(I::KeyCode::Enter);
    REQUIRE(setup.Binding("ready") == "準備をやめる");
    // The held read answers (the room as it was: not ready), then the ready call goes and answers.
    gateway.Release();
    bool turnedBack = false;
    for (int i = 0; i < 200 && !Asked(gateway, "POST", "/v1/rooms/3/ready"); ++i) {
        setup.Frame();
        turnedBack = turnedBack || setup.Binding("ready") == "準備する";
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    for (int i = 0; i < 20; ++i) {
        setup.Frame();
        turnedBack = turnedBack || setup.Binding("ready") == "準備する";
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    REQUIRE(Asked(gateway, "POST", "/v1/rooms/3/ready"));
    CHECK_MESSAGE(!turnedBack, "[pvp-room-ready-not-undone] the read asked before the ready turned the button back");
    CHECK(setup.Binding("ready") == "準備をやめる");
}

TEST_CASE("client: gateway: two presses of ready before an answer end as the second asks; a refusal of an action stays") {
    TempDirectory directory;
    FakeGateway gateway;
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("ready") == "準備する" && Asked(gateway, "GET", "/v1/rooms/3"); }));
    // The room is read every 0.75 s of the Client's time (a step a frame, whatever the machine's speed): the windows
    // here count the reads the Gateway saw, not the wall clock. Reads after the request at `from` (an index of the
    // requests seen): one is asked only once the calls before it were answered and seen by the room.
    const auto readsAfter = [&gateway](const std::size_t from) {
        const std::vector<FakeGateway::Seen> seen = gateway.Requests();
        std::size_t reads = 0;
        for (std::size_t i = from; i < seen.size(); ++i) reads += seen[i].method == "GET" && seen[i].target == "/v1/rooms/3" ? 1 : 0;
        return reads;
    };
    const auto lastOf = [&gateway](const std::string& method, const std::string& target) {
        const std::vector<FakeGateway::Seen> seen = gateway.Requests();
        for (std::size_t i = seen.size(); i > 0; --i) {
            if (seen[i - 1].method == method && seen[i - 1].target == target) return i;
        }
        return std::size_t{0};
    };
    const auto runUntil = [&setup](const std::function<bool()>& done, const std::function<void()>& each) {
        for (int i = 0; i < 2000 && !done(); ++i) {
            setup.Frame();
            each();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return done();
    };
    // Ready, then not ready again, before the first answer: the first answer (ready) does not turn the button.
    gateway.Hold("POST", "/v1/rooms/3/ready");
    setup.Press(I::KeyCode::Enter);
    REQUIRE(FramesUntil(setup, [&] { return gateway.Held() == 1; }));
    setup.Press(I::KeyCode::Enter);
    REQUIRE(setup.Binding("ready") == "準備する");
    gateway.Release();
    bool turned = false;
    // Both ready calls answered, and two reads after them (the room's word on the readiness, read and shown).
    REQUIRE(runUntil([&] { return readsAfter(lastOf("POST", "/v1/rooms/3/ready")) >= 2; },
                     [&] { turned = turned || setup.Binding("ready") != "準備する"; }));
    CHECK_MESSAGE(!turned, "[pvp-room-ready-last-asked] the first answer turned the button");
    // The owner starts while not ready: the Gateway refuses (not_all_ready), and the word stays through the reads.
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE(FramesUntil(setup, [&] { return Asked(gateway, "POST", "/v1/rooms/3/start"); }));
    // Three reads after the start: the refusal and at least two reads were answered.
    REQUIRE(runUntil([&] { return readsAfter(lastOf("POST", "/v1/rooms/3/start")) >= 3; }, [] {}));
    CHECK_MESSAGE(setup.Binding("status") == "全員の準備がまだです", "[pvp-room-refusal-stays] " << setup.Binding("status"));
    // A read that goes wrong after it is the newer word: it takes the line.
    gateway.FailRoomReads(true);
    const std::size_t failing = gateway.Requests().size();
    // Two reads seen after the reads went wrong: the first of them (refused) was answered.
    REQUIRE(runUntil([&] { return readsAfter(failing) >= 2; }, [] {}));
    CHECK_MESSAGE(setup.Binding("status") == "Gateway: busy", "[pvp-room-problem-shown] " << setup.Binding("status"));
}

TEST_CASE("client: gateway: a started room whose connect cannot be read says so, over the word on the start") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.BadConnect(true);
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("ready") == "準備する" && Asked(gateway, "GET", "/v1/rooms/3"); }));
    setup.Press(I::KeyCode::Enter);
    REQUIRE(FramesUntil(setup, [&] { return Asked(gateway, "POST", "/v1/rooms/3/ready"); }));
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE(FramesUntil(setup, [&] { return Asked(gateway, "POST", "/v1/rooms/3/start"); }));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return setup.Binding("status") == "Gateway の接続先を読めません: not-an-address"; }),
                  "[pvp-room-connect-unreadable] " << setup.Binding("status"));
    CHECK(setup.Screen().screen == PC::Screen::Room);
}

// ---- The start, under a loading page (start-to-loading declaration 3.2, 3.5).

namespace {

std::string Canvas(Setup& setup);  // the canvas of the screen's root (below)

// Frames until the condition holds, at most `frames`, with a short sleep each (the fake Gateway answers on its thread).
bool RunUntil(Setup& setup, const std::function<bool()>& done, const int frames = 2000) {
    for (int i = 0; i < frames && !done(); ++i) {
        setup.Frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return done();
}

// The room's page with the player ready, as the last read of the room has it (the owner may start with everyone ready).
void ReadyInRoom(Setup& setup, FakeGateway& gateway) {
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("ready") == "準備する" && Asked(gateway, "GET", "/v1/rooms/3"); }));
    setup.Press(I::KeyCode::Enter);
    // Two reads after the ready call: the Gateway's calls go one at a time, so the second is asked only once the first
    // was answered and seen by the room (its members all ready).
    const auto readsAfterReady = [&gateway] {
        const std::vector<FakeGateway::Seen> seen = gateway.Requests();
        std::size_t reads = 0;
        bool after = false;
        for (const FakeGateway::Seen& request : seen) {
            after = after || (request.method == "POST" && request.target == "/v1/rooms/3/ready");
            reads += after && request.method == "GET" && request.target == "/v1/rooms/3" ? 1 : 0;
        }
        return reads;
    };
    REQUIRE(RunUntil(setup, [&] { return readsAfterReady() >= 2; }));
}

} // namespace

TEST_CASE("client: gateway: the owner's start puts the loading page up at once; it is asked once; the started room's game follows") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.StartLater(true);
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    ReadyInRoom(setup, gateway);
    // The start is held (no answer): the loading page is up before it.
    gateway.Hold("POST", "/v1/rooms/3/start");
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    setup.Frames(2);
    CHECK_MESSAGE(Canvas(setup) == "starting", "[pvp-room-start-loading-now] " << Canvas(setup));
    CHECK_MESSAGE(setup.Binding("loading") == "開始しています…", "[pvp-room-start-loading-now] " << setup.Binding("loading"));
    // Presses on the loading page ask nothing.
    for (int i = 0; i < 3; ++i) setup.Press(I::KeyCode::Enter);
    REQUIRE(RunUntil(setup, [&] { return gateway.Held() == 1; }));
    gateway.Release();
    REQUIRE_MESSAGE(RunUntil(setup, [&] { return setup.Binding("loading").find("対戦サーバーを起動しています") == 0; }),
                    "[pvp-room-start-loading-now] " << setup.Binding("loading"));
    for (int i = 0; i < 3; ++i) setup.Press(I::KeyCode::Enter);
    setup.Frames(20);
    CHECK_MESSAGE(gateway.StartsAsked() == 1, "[pvp-room-start-once] " << gateway.StartsAsked());
    CHECK(Canvas(setup) == "starting");
    gateway.StartRoom();
    CHECK_MESSAGE(RunUntil(setup, [&] { return setup.Screen().screen == PC::Screen::MultiGame; }), "[pvp-room-start-to-game]");
}

TEST_CASE("client: gateway: a member's loading page comes with the room starting; a start that found no Match brings the room back, saying why") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.OwnedByAnother();
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return PageBinding(setup, "room", "member") == "true"; }));
    gateway.BeginStarting();
    REQUIRE_MESSAGE(RunUntil(setup, [&] { return Canvas(setup) == "starting"; }), "[pvp-room-start-member-loading] " << Canvas(setup));
    CHECK_MESSAGE(RunUntil(setup, [&] { return setup.Binding("loading").find("対戦サーバーを起動しています") == 0; }),
                  "[pvp-room-start-member-loading] " << setup.Binding("loading"));
    gateway.FailStart("no_match_available");
    REQUIRE_MESSAGE(RunUntil(setup, [&] { return Canvas(setup) == "room"; }), "[pvp-room-start-failed-back] " << Canvas(setup));
    CHECK_MESSAGE(RunUntil(setup, [&] { return setup.Binding("status") == "対戦を始められませんでした（対戦サーバーを用意できません）。部屋主がもう一度開始できます"; }),
                  "[pvp-room-start-failed-back] " << setup.Binding("status"));
}

TEST_CASE("client: gateway: the owner's start that found no Match brings the room back with why, for the owner to start again") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.StartLater(true);
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    ReadyInRoom(setup, gateway);
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE(RunUntil(setup, [&] { return setup.Binding("loading").find("対戦サーバーを起動しています") == 0; }));
    gateway.FailStart("allocation_failed");
    REQUIRE_MESSAGE(RunUntil(setup, [&] { return Canvas(setup) == "room"; }), "[pvp-room-start-failed-back] " << Canvas(setup));
    CHECK_MESSAGE(RunUntil(setup, [&] { return setup.Binding("status") == "対戦を始められませんでした（対戦サーバーの準備に失敗しました）。もう一度開始してください"; }),
                  "[pvp-room-start-failed-back] " << setup.Binding("status"));
}

TEST_CASE("client: gateway: the owner's start refused on the loading page brings the room's page back at once, saying why") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.StartLater(true);
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    ReadyInRoom(setup, gateway);
    // A member got unready between the reads: the Gateway refuses the start. The reads go wrong meanwhile, so only the
    // start's own answer can bring the room's page back.
    gateway.RefuseStart("not_all_ready");
    gateway.FailRoomReads(true);
    gateway.Hold("POST", "/v1/rooms/3/start");
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    setup.Frames(2);
    REQUIRE(Canvas(setup) == "starting");
    REQUIRE(RunUntil(setup, [&] { return gateway.Held() == 1; }));
    gateway.Release();
    CHECK_MESSAGE(RunUntil(setup, [&] { return Canvas(setup) == "room"; }), "[pvp-room-start-refused-back] " << Canvas(setup));
    CHECK_MESSAGE(RunUntil(setup, [&] { return setup.Binding("status") == "全員の準備がまだです"; }),
                  "[pvp-room-start-refused-back] " << setup.Binding("status"));
}

TEST_CASE("client: gateway: a start pressed before the room read everyone ready, then taken, leaves no word of its own over its failure") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.StartLater(true);
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("ready") == "準備する" && Asked(gateway, "GET", "/v1/rooms/3"); }));
    // The ready call is held: the start is pressed while the last read has the owner not ready, and goes after it.
    gateway.Hold("POST", "/v1/rooms/3/ready");
    setup.Press(I::KeyCode::Enter);
    REQUIRE(RunUntil(setup, [&] { return gateway.Held() == 1; }));
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    gateway.Release();
    REQUIRE_MESSAGE(RunUntil(setup, [&] { return Canvas(setup) == "starting"; }), "[pvp-room-start-stale-word] " << Canvas(setup));
    gateway.FailStart("allocation_failed");
    REQUIRE_MESSAGE(RunUntil(setup, [&] { return Canvas(setup) == "room"; }), "[pvp-room-start-stale-word] " << Canvas(setup));
    CHECK_MESSAGE(RunUntil(setup, [&] { return setup.Binding("status") == "対戦を始められませんでした（対戦サーバーの準備に失敗しました）。もう一度開始してください"; }),
                  "[pvp-room-start-stale-word] " << setup.Binding("status"));
}

TEST_CASE("client: gateway: a member whose room started with a connect it cannot read is told so, over the word on its last action") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.OwnedByAnother();
    gateway.BadConnect(true);
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return PageBinding(setup, "room", "member") == "true"; }));
    setup.Press(I::KeyCode::C);
    REQUIRE_MESSAGE(RunUntil(setup, [&] { return setup.Binding("status") == "部屋番号をコピーしました"; }),
                    "[pvp-room-member-connect-unreadable] " << setup.Binding("status"));
    // The owner's start went through between two reads: this member's next read finds the room started.
    gateway.StartRoom();
    CHECK_MESSAGE(RunUntil(setup, [&] { return setup.Binding("status") == "Gateway の接続先を読めません: not-an-address"; }),
                  "[pvp-room-member-connect-unreadable] " << setup.Binding("status"));
    CHECK(Canvas(setup) == "room");
    CHECK(setup.Screen().screen == PC::Screen::Room);
}

TEST_CASE("client: gateway: a member who never saw the room starting is told its start found no Match") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.OwnedByAnother();
    gateway.FailStart("no_match_available");
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    CHECK_MESSAGE(RunUntil(setup, [&] { return setup.Binding("status") == "対戦を始められませんでした（対戦サーバーを用意できません）。部屋主がもう一度開始できます"; }),
                  "[pvp-room-start-failed-unseen] " << setup.Binding("status"));
    CHECK(Canvas(setup) == "room");
}

TEST_CASE("client: gateway: a read of the room that cannot be read on the loading page says why there, as one gone wrong") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.OwnedByAnother();
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    gateway.BeginStarting();
    REQUIRE(RunUntil(setup, [&] { return Canvas(setup) == "starting"; }));
    gateway.GarbleRoomReads(true);
    CHECK_MESSAGE(RunUntil(setup, [&] { return setup.Binding("loading").find("Gateway の答えを読めません") == 0; }),
                  "[pvp-room-starting-unreadable] " << setup.Binding("loading"));
    CHECK(Canvas(setup) == "starting");
}

TEST_CASE("client: gateway: reads of the room going wrong on the loading page say why; long enough in a row, the room's page comes back") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.OwnedByAnother();
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    gateway.BeginStarting();
    REQUIRE(RunUntil(setup, [&] { return Canvas(setup) == "starting"; }));
    gateway.FailRoomReads(true);
    CHECK_MESSAGE(RunUntil(setup, [&] { return setup.Binding("loading") == "Gateway: busy（再試行しています）"; }),
                  "[pvp-room-starting-read-problem] " << setup.Binding("loading"));
    CHECK(Canvas(setup) == "starting");
    // 30 s of the Client's time with every read gone wrong: the room's page (its way out), saying why.
    REQUIRE_MESSAGE(RunUntil(setup, [&] { return Canvas(setup) == "room"; }, 20000), "[pvp-room-starting-read-problem] " << Canvas(setup));
    CHECK_MESSAGE(setup.Binding("status") == "Gateway: busy", "[pvp-room-starting-read-problem] " << setup.Binding("status"));
}

TEST_CASE("client: gateway: each exchange is kept for the log: what was asked, its answer, how long it waited and took") {
    FakeGateway gateway;
    PC::GatewayClient client(gateway.Address(), PC::GatewaySignIn{"device", {}});
    client.Ask("list", PC::ListRoomsRequest());
    client.Ask("room", PC::RoomRequest(3));
    // The client's time is what each Update is given: one step per Update. An exchange answered within the Update
    // that started it took no step, so the list is held for a known number of Updates: it took at least those.
    constexpr std::int64_t kUpdateStep = 1'000'000;
    constexpr int kHeldUpdates = 20;
    gateway.Hold("GET", "/v1/rooms");
    std::vector<PC::GatewayResult> results;
    std::int64_t now = 0;
    int heldUpdates = 0;
    const auto begin = std::chrono::steady_clock::now();
    while (results.size() < 2 && std::chrono::steady_clock::now() - begin < std::chrono::seconds(5)) {
        if (auto result = client.Update(now)) results.push_back(std::move(*result));
        now += kUpdateStep;
        if (gateway.Held() == 1 && ++heldUpdates == kHeldUpdates) gateway.Release();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(heldUpdates >= kHeldUpdates);
    REQUIRE(results.size() == 2);
    const std::vector<PC::GatewayCallRecord> calls = client.TakeCalls();
    REQUIRE_MESSAGE(calls.size() == 3, "[pvp-gw-calls-kept] the session's, the list's and the room's: " << calls.size());
    CHECK((calls[0].session && calls[0].tag == "list" && calls[0].method == "POST" && calls[0].target == "/v1/session" && calls[0].status == 200));
    CHECK((!calls[1].session && calls[1].tag == "list" && calls[1].method == "GET" && calls[1].target == "/v1/rooms" && calls[1].status == 200));
    CHECK((calls[2].tag == "room" && calls[2].target == "/v1/rooms/3" && calls[2].status == 200));
    // The list went at once (its session first: they share its wait); the room's read waited behind both.
    CHECK((calls[0].waited == 0 && calls[1].waited == 0));
    CHECK_MESSAGE(calls[2].waited >= calls[0].took + calls[1].took, "[pvp-gw-calls-waited] " << calls[2].waited);
    CHECK_MESSAGE(calls[1].took >= kHeldUpdates * kUpdateStep, "[pvp-gw-calls-took] " << calls[1].took);
    CHECK_MESSAGE(client.TakeCalls().empty(), "a take empties them");
}

TEST_CASE("client: gateway: a game that ends on its own goes back to the lobby without leaving the room, and does not reconnect") {
    TempDirectory directory;
    FakeGateway gateway;
    // The Match refuses (no seat): the connection ends without the player asking.
    PC::ScreenChange game = GameScreen();
    game.room = 3;
    Setup setup(1, 0, 0, game, directory.Utf8(), gateway.Address());
    REQUIRE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }));
    setup.Frames(60);
    CHECK_MESSAGE(!Asked(gateway, "POST", "/v1/rooms/3/leave"), "[pvp-gw-end-keeps-room] the room is kept: the player may come back");
    CHECK_MESSAGE(setup.client->Buffer().Find<N::NetService>()->Client() == nullptr, "no connection is made again");
}

namespace {

// A server message only the Match registers: its World's registration differs from the Client's.
struct MatchOnlyNote final {
    K::EntityId peer = 0;
    std::uint32_t value = 0;
};
inline void HashValue(K::Hasher& h, const MatchOnlyNote& v) {
    HashValue(h, v.peer);
    HashValue(h, v.value);
}
O::WorldDescription WithMatchOnlyNote(O::WorldDescription description) {
    description.build = [inner = std::move(description.build)](O::WorldSetup& setup) {
        inner(setup);
        setup.Registrar().Message<MatchOnlyNote>({.name = "test.MatchOnlyNote"});
        N::NetEntry net(setup);
        net.ServerMessage<MatchOnlyNote>(
            "test.MatchOnlyNote", std::string(PW::kMatchFlowChannel),
            N::Codec<MatchOnlyNote>{[](N::NetWriter& w, const MatchOnlyNote& v) { w.Value(v.value); },
                                    [](N::NetReader& r, MatchOnlyNote& v) { return r.Value(v.value); }, 1},
            [](const MatchOnlyNote& m) { return std::optional<K::EntityId>(m.peer); });
    };
    return description;
}

} // namespace

TEST_CASE("client: a Match World that refuses the Client's World sends the game back to the lobby, which says why; the Match frees its place") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, ShippedContent(), 0, nullptr, {}, WithMatchOnlyNote);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }),
                    "[pvp-refused-lobby] the game screen went back to the lobby");
    CHECK_MESSAGE(setup.Screen().status.find("合いません") != std::string::npos, "[pvp-refused-reason] " << setup.Screen().status);
    CHECK_MESSAGE(setup.Notes().endReason.find("registration hash") != std::string::npos, "[pvp-refused-reason] " << setup.Notes().endReason);
    setup.Frames(60);
    K::World& match = GameWorld(*setup.match);
    bool stays = false;
    for (const K::EntityId id : match.Entities()) {
        const auto* peer = match.Get<N::Peer>(id);
        stays = stays || (peer != nullptr && peer->userId == 1);
    }
    CHECK_FALSE_MESSAGE(stays, "[pvp-refused-freed] the Match still holds the refused Client's connection");
}

TEST_CASE("client: a Match that closes the connection sends the game back to the lobby; it does not connect again") {
    Setup setup;
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).playing; }));
    // The Match closes this Client's connection (as when the same user's newer connection takes the player over).
    K::World& match = GameWorld(*setup.match);
    std::optional<std::uint32_t> connection;
    for (const K::EntityId id : match.Entities()) {
        const auto* peer = match.Get<N::Peer>(id);
        if (peer != nullptr && peer->userId == 1) connection = peer->connectionId;
    }
    REQUIRE(connection.has_value());
    setup.match->Buffer().Find<N::NetService>()->Server()->Close(*connection);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }), "[pvp-closed-lobby]");
    CHECK_MESSAGE(setup.Screen().status.find("閉じました") != std::string::npos, setup.Screen().status);
    setup.Frames(60);
    CHECK_MESSAGE(setup.client->Buffer().Find<N::NetService>()->Client() == nullptr, "[pvp-closed-no-reconnect] no new connection");
    bool back = false;
    for (const K::EntityId id : match.Entities()) {
        const auto* peer = match.Get<N::Peer>(id);
        back = back || (peer != nullptr && peer->userId == 1);
    }
    CHECK_FALSE(back);
}

TEST_CASE("client: gateway: a room whose match ended sends the room back to the lobby, which says so") {
    TempDirectory directory;
    FakeGateway gateway;
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    REQUIRE(FramesUntil(setup, [&] { return Asked(gateway, "GET", "/v1/rooms/3"); }));
    gateway.EndMatch();
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }), "[pvp-gw-room-gone]");
    CHECK(setup.Screen().status == "対戦は終わりました");
}

TEST_CASE("client: gateway: the error codes in the player's words; a call without an answer times out; the device id is kept") {
    const auto text = [](std::string code, const int status = 409) {
        PC::GatewayResult result;
        result.status = status;
        result.errorCode = std::move(code);
        return PC::GatewayErrorText(result, "1.2.3.4:5");
    };
    CHECK(text("unreachable", 0) == "Gateway（1.2.3.4:5）に接続できません");
    CHECK(text("timeout", 0) == "Gateway（1.2.3.4:5）から応答がありません");
    CHECK(text("room_full") == "部屋が満員です");
    CHECK(text("room_started") == "その部屋はもう始まっています");
    CHECK(text("room_starting") == "その部屋はもう始まっています");
    CHECK(text("room_not_found", 404) == "部屋がありません");
    CHECK(text("not_member", 403) == "この部屋のメンバーではありません");
    CHECK(text("match_ended", 410) == "対戦は終わりました");
    CHECK(text("not_owner", 403) == "開始できるのは部屋主だけです");
    CHECK(text("not_all_ready") == "全員の準備がまだです");
    CHECK(text("no_match_available", 503) == "対戦を始められませんでした。もう一度開始してください");
    CHECK(text("unknown_map", 400) == "Gateway がこのマップかルールを知りません");
    CHECK(text("unknown_team_rules", 400) == "Gateway がこのマップかルールを知りません");
    CHECK(text("", 500).find("HTTP 500") != std::string::npos);
    CHECK(text("key_failed", 500) == "Gateway: key_failed");
    CHECK(text("no_device", 0).find("この端末の ID") == 0);

    // A Gateway that takes the call and never answers: the call times out (the clock is the caller's).
    GYO::Test::LoopbackListener silent;
    REQUIRE(silent.Ok());
    PC::GatewayClient client(silent.Address(), PC::GatewaySignIn{"device", {}}, {}, 1'000'000'000);
    client.Ask("list", PC::ListRoomsRequest());
    std::optional<PC::GatewayResult> result;
    std::thread accept([&silent] { (void)silent.Accept(std::chrono::seconds(5)); });
    for (int i = 0; i < 200 && !result; ++i) {
        result = client.Update(static_cast<std::int64_t>(i) * 20'000'000);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    accept.join();
    REQUIRE_MESSAGE(result.has_value(), "[pvp-gw-timeout] the call never ended");
    CHECK_MESSAGE(result->errorCode == "timeout", "[pvp-gw-timeout] " << result->errorCode << " " << result->detail);
    // Kept for the log: the session's exchange (the first of the call) that had no answer.
    const std::vector<PC::GatewayCallRecord> calls = client.TakeCalls();
    REQUIRE_MESSAGE(calls.size() == 1, "[pvp-gw-calls-timeout] " << calls.size());
    CHECK_MESSAGE((calls[0].session && calls[0].status == 0 && calls[0].errorCode == "timeout" && calls[0].took >= 1'000'000'000),
                  "[pvp-gw-calls-timeout] " << calls[0].errorCode << " " << calls[0].took);

    // The device id kept in its file is the one used again.
    TempDirectory directory;
    const std::string path = directory.Utf8() + "/device-id";
    REQUIRE(static_cast<bool>(PC::WriteLocalText(path, "kept-device")));
    std::string error;
    CHECK_MESSAGE(PC::LoadDeviceId(path, error) == "kept-device", "[pvp-gw-device-kept] " << error);
}

TEST_CASE("client: the loading screen waits for the Match's start; it is judged on the arena the Match plays") {
    {
        // The Match waits for users 1 and 2; the other Client (user 2) never says it is ready.
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {1, 2});
        REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).ready; }));
        setup.Frames(10);
        CHECK_FALSE(PC::StatusOf(setup.Client()).started);
        REQUIRE_MESSAGE(setup.Root() != 0, "[pvp-loading-waits-start] the loading page's root is there");
        const auto* root = setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root());
        CHECK_MESSAGE(root->canvas == "loading", "[pvp-loading-waits-start] ready, but the match has not started: still covered");
        CHECK(setup.Binding("loading") == "ほかのプレイヤーを待っています…");
    }
    // The Match plays arena 1 and is slow: the Client loads arena 0 (its first) before the Match says which; when the
    // Match comes, the game is built again on arena 1, and is ready only once arena 1 is shown.
    Setup setup(1, 4, 1);
    setup.holdMatch = true;
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).progress >= 0.8; }));
    setup.holdMatch = false;
    REQUIRE(FramesUntil(setup, [&] { return setup.Screen().arena == ShippedContent()->arenas[1].id; }));
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).ready; }));
    const object_fps_pvp::data::ArenaMap shownMap = ShippedMapOf(ShippedContent()->arenas[1]);
    const object_fps_pvp::data::ArenaMap otherMap = ShippedMapOf(ShippedContent()->arenas[0]);
    bool shown = false;
    bool other = false;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* mesh = setup.Client().Get<R::Mesh3d>(id);
        if (mesh == nullptr) continue;
        shown = shown || ShowsPalette(*mesh, shownMap);
        other = other || (ShowsPalette(*mesh, otherMap) && !ShowsPalette(*mesh, shownMap));
    }
    CHECK_MESSAGE((shown && !other), "[pvp-loading-arena] when ready, the Match's arena is shown (and the first one no more)");
}

namespace {

// The centre of an element of the root's canvas, in the window's logical pixels (where the cursor points).
// (page: the root it is on; 0: the first root.)
GYO::Engine::Math::Vec2 ElementCentre(Setup& setup, const std::string_view id, const K::EntityId page = 0) {
    const K::EntityId root = page != 0 ? page : setup.Root();
    const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(root);
    REQUIRE((state != nullptr && state->shown));
    // The first element of that id in draw order, where world_ui laid it out (its entity's UiComputedNode).
    const GYO::Engine::Ui::UiComputedNode* first = nullptr;
    for (const K::EntityId entity : setup.Client().Entities()) {
        const auto* node = setup.Client().Get<GYO::Engine::Ui::UiNode>(entity);
        const auto* computed = setup.Client().Get<GYO::Engine::Ui::UiComputedNode>(entity);
        if (node == nullptr || computed == nullptr || node->root != root || !computed->shown || node->element->id != id) continue;
        if (first == nullptr || computed->drawOrder < first->drawOrder) first = computed;
    }
    if (first == nullptr) FAIL("no element " << id);
    const GYO::Engine::Math::Rect& b = first->boundsPixels;
    return {(state->viewportPosition.x + b.x + b.width * 0.5F) / state->scaleFactor,
            (state->viewportPosition.y + b.y + b.height * 0.5F) / state->scaleFactor};
}

// Whether the root shows the canvas, laid out.
bool CanvasShown(Setup& setup, const std::string_view canvas) {
    const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
    return state != nullptr && state->shown && setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root())->canvas == canvas;
}

// A left click at a point of the window: the cursor moves there, the button goes down, then up.
void ClickAt(Setup& setup, const GYO::Engine::Math::Vec2 at) {
    setup.Next().moves.push_back(I::CursorMoved{at, {}});
    setup.Frame();
    I::MouseButtonInput click;
    click.button = I::MouseButton::Left;
    click.state = I::ButtonState::Pressed;
    click.position = at;
    setup.Next().buttons.push_back(click);
    setup.Frame();
    click.state = I::ButtonState::Released;
    setup.Next().buttons.push_back(click);
    setup.Frame();
}

} // namespace

// ---- The lobby (pvp-lobby-screens declaration 2.1, 2.2, 6)

namespace {

using Offered = FakeGateway::Offered;

// The lobby in front of a Gateway that lists these rooms, once it shows them.
std::unique_ptr<Setup> LobbyWith(FakeGateway& gateway, const TempDirectory& directory, std::vector<Offered> rooms) {
    const std::string first = PC::RoomNumberText(rooms.front().id);
    gateway.OfferRooms(std::move(rooms));
    auto setup = std::make_unique<Setup>(1, 4, 0, LobbyFirst(), directory.Utf8(), gateway.Address());
    setup->Load();
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return ListLine(*setup, 0, "rooms", "number") == first; }), setup->Binding("notice"));
    return setup;
}

// The numbers of the rows shown, joined by ", ", the row picked in brackets. No REQUIRE here: a check's message calls
// this, and doctest holds its lock while it writes one, so an assertion that fails in it never returns.
std::string RowsShown(Setup& setup) {
    const auto* bindings = setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root());
    if (bindings == nullptr || bindings->Find("rooms") == nullptr) return "(no page with rooms takes input)";
    std::string out;
    for (const GYO::Engine::Ui::UiListItem& row : std::get<GYO::Engine::Ui::UiList>(*bindings->Find("rooms")).items) {
        const std::string number = std::get<std::string>(row.fields.at("number"));
        out += (out.empty() ? "" : ", ") + (std::get<bool>(row.fields.at("picked")) ? "[" + number + "]" : number);
    }
    return out;
}

void Type(Setup& setup, const std::string& text) {
    setup.Next().committed.push_back({text, {}});
    setup.Frames(1);
}
void Tap(Setup& setup, const I::KeyCode code) {
    setup.Press(code);
    setup.Next().keys.push_back(Key(code, I::ButtonState::Released));
    setup.Frames(1);
}

const std::vector<Offered> kSevenRooms{{100'001}, {100'002}, {100'003}, {100'004}, {100'005}, {100'006}, {100'007}};

} // namespace

TEST_CASE("client: lobby: a room's number is read in two groups of three; one of another length as it is") {
    CHECK_MESSAGE(PC::RoomNumberText(481'603) == "481 603", "[pvp-lobby-number]");
    CHECK_MESSAGE(PC::RoomNumberText(5) == "5", "[pvp-lobby-number]");
    CHECK_MESSAGE(PC::RoomNumberText(1'234'567) == "1234567", "[pvp-lobby-number]");
}

TEST_CASE("client: lobby: the arrows and a click pick a room, which stays picked as the list changes; the picked room's owner is shown") {
    TempDirectory directory;
    FakeGateway gateway;
    auto setup = LobbyWith(gateway, directory, {{200'001}, {200'002}, {200'003}});
    CHECK_MESSAGE(RowsShown(*setup) == "[200 001], 200 002, 200 003", "[pvp-lobby-pick-first] " << RowsShown(*setup));
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return setup->Binding("picked_owner") == "KAI"; }), "[pvp-lobby-owner] " << setup->Binding("picked_owner"));
    setup->Press(I::KeyCode::ArrowDown);
    CHECK_MESSAGE(RowsShown(*setup) == "200 001, [200 002], 200 003", "[pvp-lobby-pick-arrow] " << RowsShown(*setup));
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return Asked(gateway, "GET", "/v1/rooms/200002"); }), "[pvp-lobby-owner] the room picked is read");
    ClickAt(*setup, ElementCentre(*setup, "row_2"));
    CHECK_MESSAGE(RowsShown(*setup) == "200 001, 200 002, [200 003]", "[pvp-lobby-pick-click] " << RowsShown(*setup));
    CHECK_MESSAGE(gateway.TimesAsked("POST", "/v1/rooms/200003/join") == 0, "[pvp-lobby-pick-click] a click only picks");
    // A room gone and one made with a smaller number: the others keep their order, the new one is last, the pick stays.
    gateway.OfferRooms({{100'009}, {200'002}, {200'003}});
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return RowsShown(*setup) == "200 002, [200 003], 100 009"; }), "[pvp-lobby-pick-kept] " << RowsShown(*setup));
    // A click on the row that has the focus already (the third since the click above) picks the room it shows now.
    ClickAt(*setup, ElementCentre(*setup, "row_2"));
    CHECK_MESSAGE(RowsShown(*setup) == "200 002, 200 003, [100 009]", "[pvp-lobby-pick-same-row] " << RowsShown(*setup));
    // The picked one gone: no other is picked for the player, now or by the lists after it; 参加する has none to join.
    gateway.OfferRooms({{200'002}, {200'003}});
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return RowsShown(*setup) == "200 002, 200 003"; }), "[pvp-lobby-pick-gone] " << RowsShown(*setup));
    CHECK_MESSAGE(PageBinding(*setup, "lobby", "can_join") == "false", "[pvp-lobby-pick-gone]");
    CHECK_MESSAGE(setup->Binding("status") == "選んでいた部屋はなくなりました", "[pvp-lobby-pick-gone] " << setup->Binding("status"));
    const int lists = gateway.TimesAsked("GET", "/v1/rooms");
    REQUIRE(FramesUntil(*setup, [&] { return gateway.TimesAsked("GET", "/v1/rooms") >= lists + 2; }));
    CHECK_MESSAGE(RowsShown(*setup) == "200 002, 200 003", "[pvp-lobby-pick-gone] " << RowsShown(*setup));
    ClickAt(*setup, ElementCentre(*setup, "row_1"));
    CHECK_MESSAGE(RowsShown(*setup) == "200 002, [200 003]", "[pvp-lobby-pick-gone] " << RowsShown(*setup));
    // The one under the focus gone and the next in its place: Enter picks that one first, and joins it the second time.
    gateway.OfferRooms({{200'002}, {200'007}});
    REQUIRE(FramesUntil(*setup, [&] { return RowsShown(*setup) == "200 002, 200 007"; }));
    setup->Press(I::KeyCode::Enter);
    CHECK_MESSAGE(RowsShown(*setup) == "200 002, [200 007]", "[pvp-lobby-pick-gone] " << RowsShown(*setup));
    setup->Frames(30);
    CHECK_MESSAGE(gateway.TimesAsked("POST", "/v1/rooms/200007/join") == 0, "[pvp-lobby-pick-gone] Enter joined a room the player had not picked");
    setup->Press(I::KeyCode::Enter);
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Room; }), "[pvp-lobby-pick-gone] " << setup->Binding("status"));
}

TEST_CASE("client: lobby: more rooms than a page's five are on the next page; the room picked is one shown") {
    TempDirectory directory;
    FakeGateway gateway;
    auto setup = LobbyWith(gateway, directory, kSevenRooms);
    CHECK_MESSAGE(RowsShown(*setup) == "[100 001], 100 002, 100 003, 100 004, 100 005", "[pvp-lobby-page] " << RowsShown(*setup));
    CHECK_MESSAGE(setup->Binding("pages") == "1 / 2", "[pvp-lobby-page] " << setup->Binding("pages"));
    ClickAt(*setup, ElementCentre(*setup, "page_next"));
    CHECK_MESSAGE(RowsShown(*setup) == "[100 006], 100 007", "[pvp-lobby-page-next] " << RowsShown(*setup));
    ClickAt(*setup, ElementCentre(*setup, "page_next"));
    CHECK_MESSAGE(setup->Binding("pages") == "1 / 2", "[pvp-lobby-page-round] " << setup->Binding("pages"));
    // The rooms of the second page gone: the page there is.
    ClickAt(*setup, ElementCentre(*setup, "page_prev"));
    REQUIRE(setup->Binding("pages") == "2 / 2");
    gateway.OfferRooms({{100'001}, {100'002}});
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return RowsShown(*setup) == "100 001, 100 002"; }), "[pvp-lobby-page-gone] " << RowsShown(*setup));
}

TEST_CASE("client: lobby: the rooms are found by their number as it is typed; N typed there is no command; the page create gives the lobby back as it was") {
    TempDirectory directory;
    FakeGateway gateway;
    auto setup = LobbyWith(gateway, directory, {{481'603}, {520'177}, {481'940}, {733'940}});
    ClickAt(*setup, ElementCentre(*setup, "search"));
    // An input method's full width digits and the space of a number copied are digits; a letter is not.
    Type(*setup, "４８n");
    CHECK_MESSAGE(RowsShown(*setup) == "[481 603], 481 940", "[pvp-lobby-search] " << RowsShown(*setup));
    Tap(*setup, I::KeyCode::N);
    CHECK_MESSAGE(PageShown(*setup, "create") == 0, "[pvp-lobby-keys-typing] N typed in the number opened the page create");
    Type(*setup, "1 9");
    CHECK_MESSAGE(RowsShown(*setup) == "[481 940]", "[pvp-lobby-search] " << RowsShown(*setup));
    Type(*setup, "9");
    CHECK_MESSAGE(RowsShown(*setup).empty(), "[pvp-lobby-search] " << RowsShown(*setup));
    CHECK_MESSAGE((PageBinding(*setup, "lobby", "none_found") == "true" && PageBinding(*setup, "lobby", "none_open") == "false"), "[pvp-lobby-search-none]");
    setup->Press(I::KeyCode::Backspace);
    setup->Press(I::KeyCode::Backspace);
    // Left without Enter, the number typed stays; another room of it is picked.
    ClickAt(*setup, ElementCentre(*setup, "row_1"));
    setup->Frames(1);
    CHECK_MESSAGE(setup->Binding("search") == "481", "[pvp-lobby-search-kept] " << setup->Binding("search"));
    REQUIRE(RowsShown(*setup) == "481 603, [481 940]");
    // The page create and back (Esc): the number and the room picked are as they were.
    OpenCreate(*setup);
    Tap(*setup, I::KeyCode::Escape);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return PageShown(*setup, "create") == 0; }), "[pvp-lobby-create-esc]");
    CHECK(setup->Screen().screen == PC::Screen::Lobby);
    CHECK_MESSAGE(setup->Binding("search") == "481", "[pvp-lobby-create-back] " << setup->Binding("search"));
    CHECK_MESSAGE(RowsShown(*setup) == "481 603, [481 940]", "[pvp-lobby-create-back] " << RowsShown(*setup));
    // A digit taken back: more rooms are shown, the one picked is still that one, not the first of them.
    ClickAt(*setup, ElementCentre(*setup, "search"));
    setup->Press(I::KeyCode::Backspace);
    setup->Frames(1);
    CHECK_MESSAGE(RowsShown(*setup) == "481 603, [481 940]", "[pvp-lobby-search-pick] " << RowsShown(*setup));
    ClickAt(*setup, ElementCentre(*setup, "row_1"));
    // Its keys are the lobby's again: Enter on the row joins the room picked; Esc would leave.
    setup->Press(I::KeyCode::Enter);
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Room; }), "[pvp-lobby-create-back] " << setup->Binding("status"));
    CHECK(setup->Screen().room == 481'940);
}

TEST_CASE("client: lobby: a room's map is named in the list and beside it; one this Client does not have is not, nor said what it is played with") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.OfferRooms({{.id = 5, .map = "trip"}, {.id = 6, .map = "elsewhere"}});
    Setup setup(1, 4, 0, LobbyFirst(), directory.Utf8(), gateway.Address(), {}, 0, {}, nullptr, TwoExpeditions());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return ListLine(setup, 0, "rooms", "number") == "5"; }));
    CHECK_MESSAGE(ListLine(setup, 0, "rooms", "map") == "旅", "[pvp-lobby-row-map] " << ListLine(setup, 0, "rooms", "map"));
    CHECK_MESSAGE(ListLine(setup, 1, "rooms", "map") == "—", "[pvp-lobby-row-map] " << ListLine(setup, 1, "rooms", "map"));
    CHECK_MESSAGE((setup.Binding("picked_map") == "旅" && PageBinding(setup, "lobby", "has_picked_map") == "true"), "[pvp-lobby-picked-map]");
    setup.Press(I::KeyCode::ArrowDown);
    CHECK_MESSAGE(PageBinding(setup, "lobby", "has_picked_map") == "false", "[pvp-lobby-picked-map] " << setup.Binding("picked_map"));
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Room; }), setup.Binding("status"));
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return !setup.Binding("aim").empty(); }));
    for (const char* unknown : {"aim", "weapon", "pack"}) {
        CHECK_MESSAGE(setup.Binding(unknown) == "—", "[pvp-room-map-unknown] " << unknown << ": " << setup.Binding(unknown));
    }
}

TEST_CASE("client: lobby: a full room is not joined: said at once, nothing asked; Esc goes back to the menu") {
    TempDirectory directory;
    FakeGateway gateway;
    auto setup = LobbyWith(gateway, directory, {{.id = 300'001, .players = 4}, {.id = 300'002, .players = 3}, {.id = 300'003}});
    CHECK_MESSAGE((setup->Binding("rooms_found") == "3" && setup->Binding("rooms_joinable") == "2"), "[pvp-lobby-counts] " << setup->Binding("rooms_joinable"));
    CHECK_MESSAGE(ListLine(*setup, 0, "rooms", "map") == (MapName("pvp_corners_v1").empty() ? "—" : MapName("pvp_corners_v1")), "[pvp-lobby-row] " << ListLine(*setup, 0, "rooms", "map"));
    CHECK_MESSAGE(ListLine(*setup, 0, "rooms", "rules") == "生存", "[pvp-lobby-row] " << ListLine(*setup, 0, "rooms", "rules"));
    CHECK_MESSAGE(ListLine(*setup, 0, "rooms", "players") == "4 / 4", "[pvp-lobby-row] " << ListLine(*setup, 0, "rooms", "players"));
    CHECK_MESSAGE(PageBinding(*setup, "lobby", "can_join") == "false", "[pvp-lobby-full]");
    setup->Press(I::KeyCode::Enter);
    CHECK_MESSAGE(setup->Binding("status") == "部屋が満員です", "[pvp-lobby-full] " << setup->Binding("status"));
    ClickAt(*setup, ElementCentre(*setup, "join"));
    setup->Frames(30);
    CHECK_MESSAGE(gateway.TimesAsked("POST", "/v1/rooms/300001/join") == 0, "[pvp-lobby-full] the Gateway was asked");
    Tap(*setup, I::KeyCode::Escape);
    CHECK_MESSAGE(setup->Screen().screen == PC::Screen::Menu, "[pvp-lobby-esc]");
}

TEST_CASE("client: lobby: 参加する joins the room picked; what was said of another room, or on the other page, is not said any more") {
    TempDirectory directory;
    FakeGateway gateway;
    auto setup = LobbyWith(gateway, directory, {{.id = 300'001, .players = 4}, {.id = 300'002, .players = 3}});
    const auto full = [&] {
        ClickAt(*setup, ElementCentre(*setup, "row_0"));
        ClickAt(*setup, ElementCentre(*setup, "join"));
        REQUIRE_MESSAGE(setup->Binding("status") == "部屋が満員です", "[pvp-lobby-join-button] " << setup->Binding("status"));
    };
    full();
    OpenCreate(*setup);
    CHECK_MESSAGE(PageBinding(*setup, "create", "status").empty(), "[pvp-lobby-status-over] " << PageBinding(*setup, "create", "status"));
    // The room picked goes and comes back meanwhile: nothing of it is said on this page.
    gateway.OfferRooms({{.id = 300'002, .players = 3}});
    REQUIRE(FramesUntil(*setup, [&] { return RowsShown(*setup) == "300 002"; }));
    CHECK_MESSAGE(PageBinding(*setup, "create", "status").empty(), "[pvp-lobby-status-over] " << PageBinding(*setup, "create", "status"));
    gateway.OfferRooms({{.id = 300'001, .players = 4}});
    REQUIRE(FramesUntil(*setup, [&] { return RowsShown(*setup) == "[300 001]"; }));
    gateway.OfferRooms({{.id = 300'001, .players = 4}, {.id = 300'002, .players = 3}});
    REQUIRE(FramesUntil(*setup, [&] { return RowsShown(*setup) == "[300 001], 300 002"; }));
    Tap(*setup, I::KeyCode::Escape);
    REQUIRE(FramesUntil(*setup, [&] { return PageShown(*setup, "create") == 0; }));
    full();
    ClickAt(*setup, ElementCentre(*setup, "row_1"));
    CHECK_MESSAGE(setup->Binding("status").empty(), "[pvp-lobby-status-over] " << setup->Binding("status"));
    ClickAt(*setup, ElementCentre(*setup, "join"));
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Room; }), "[pvp-lobby-join-button] " << setup->Binding("status"));
    CHECK(setup->Screen().room == 300'002);
}

TEST_CASE("client: lobby: 参加する pressed again while the Gateway is asked asks nothing more") {
    TempDirectory directory;
    FakeGateway gateway;
    auto setup = LobbyWith(gateway, directory, {{300'002}});
    gateway.Hold("POST", "/v1/rooms/300002/join");
    ClickAt(*setup, ElementCentre(*setup, "join"));
    REQUIRE(FramesUntil(*setup, [&] { return gateway.Held() == 1; }));
    ClickAt(*setup, ElementCentre(*setup, "join"));
    // The room is gone by the answer: the lobby stays, where a second call kept waiting would go next.
    const std::string asking = setup->Binding("status");
    gateway.OfferRooms({});
    gateway.Release();
    REQUIRE(FramesUntil(*setup, [&] { return setup->Binding("status") != asking; }));
    const int lists = gateway.TimesAsked("GET", "/v1/rooms");
    REQUIRE(FramesUntil(*setup, [&] { return gateway.TimesAsked("GET", "/v1/rooms") > lists; }));
    CHECK_MESSAGE(gateway.TimesAsked("POST", "/v1/rooms/300002/join") == 1, "[pvp-lobby-join-once]");
}

TEST_CASE("client: lobby: the page create's ◀ goes back, round; the page shows what is chosen") {
    TempDirectory directory;
    FakeGateway gateway;
    Setup setup(1, 4, 0, LobbyFirst(), directory.Utf8(), gateway.Address());
    setup.Load();
    OpenCreate(setup);
    const auto shown = [&setup] { return PageBinding(setup, "create", "map"); };
    const auto click = [&setup](const std::string_view id) { ClickAt(setup, ElementCentre(setup, id, PageShown(setup, "create"))); };
    // More than two maps: the one before and the next are not the same.
    REQUIRE(ShippedContent()->expeditions.size() > 2);
    const std::string first = shown();
    // The first is the safehouse, which has a name: it is the picture's line, not the words for a map without one.
    CHECK_MESSAGE((PageBinding(setup, "create", "has_map") == "true" && PageBinding(setup, "create", "no_map") == "false"), "[pvp-lobby-create-map-line]");
    click("map_next");
    CHECK_MESSAGE(shown() != first, "[pvp-lobby-create-shown] " << shown());
    click("map_prev");
    CHECK_MESSAGE(shown() == first, "[pvp-lobby-create-prev] " << shown());
    click("map_prev");
    const std::string last = shown();
    CHECK_MESSAGE(last != first, "[pvp-lobby-create-prev] " << last);
    click("map_next");
    CHECK_MESSAGE(shown() == first, "[pvp-lobby-create-prev] the last one's next is the first: " << shown());
}

TEST_CASE("client: lobby: the page create's Esc in the bar is clicked: the lobby again, nothing made") {
    TempDirectory directory;
    FakeGateway gateway;
    Setup setup(1, 4, 0, LobbyFirst(), directory.Utf8(), gateway.Address());
    setup.Load();
    OpenCreate(setup);
    ClickAt(setup, ElementCentre(setup, "create_back_hint", PageShown(setup, "create")));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PageShown(setup, "create") == 0; }), "[pvp-lobby-create-esc-click]");
    CHECK(setup.Screen().screen == PC::Screen::Lobby);
}

TEST_CASE("client: lobby: R reads the list again at once") {
    TempDirectory directory;
    FakeGateway gateway;
    auto setup = LobbyWith(gateway, directory, {{400'001}});
    // Just after a list was asked for, the next is a second (60 frames) away.
    const int before = gateway.TimesAsked("GET", "/v1/rooms");
    REQUIRE(FramesUntil(*setup, [&] { return gateway.TimesAsked("GET", "/v1/rooms") > before; }));
    const int asked = gateway.TimesAsked("GET", "/v1/rooms");
    // Nothing pressed, half of that second: no other list, and the room picked read once at most.
    const int reads = gateway.TimesAsked("GET", "/v1/rooms/400001");
    for (int i = 0; i < 30; ++i) {
        setup->Frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK_MESSAGE(gateway.TimesAsked("GET", "/v1/rooms") == asked, "[pvp-lobby-polls] lists: " << gateway.TimesAsked("GET", "/v1/rooms") - asked);
    CHECK_MESSAGE(gateway.TimesAsked("GET", "/v1/rooms/400001") <= reads + 1, "[pvp-lobby-polls] reads: " << gateway.TimesAsked("GET", "/v1/rooms/400001") - reads);
    setup->Press(I::KeyCode::R);
    bool again = false;
    for (int i = 0; i < 20 && !again; ++i) {
        setup->Frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        again = gateway.TimesAsked("GET", "/v1/rooms") > asked;
    }
    CHECK_MESSAGE(again, "[pvp-lobby-refresh]");
}

namespace {

// 16:9, 16:10 and 21:9.
constexpr std::array<GYO::Engine::Math::Vec2, 3> kWindowSizes{{{1280.0F, 720.0F}, {1280.0F, 800.0F}, {1720.0F, 720.0F}}};

void ResizeWindow(Setup& setup, const GYO::Engine::Math::Vec2 size) {
    setup.Next().sizes.push_back(W::WindowResized{{static_cast<int>(size.x), static_cast<int>(size.y)}, 1.0F, {}});
    setup.Frames(3);
}

bool SamePixel(const float a, const float b) { return std::abs(a - b) < 1.0F; }

// The elements a page lays out, by id, in the window's pixels; whether each can be pressed.
std::map<std::string, std::pair<GYO::Engine::Math::Rect, bool>> BoxesOf(Setup& setup, const K::EntityId page) {
    namespace Ui = GYO::Engine::Ui;
    std::map<std::string, std::pair<GYO::Engine::Math::Rect, bool>> out;
    for (const K::EntityId entity : setup.Client().Entities()) {
        const auto* node = setup.Client().Get<Ui::UiNode>(entity);
        const auto* computed = setup.Client().Get<Ui::UiComputedNode>(entity);
        if (node == nullptr || computed == nullptr || node->root != page || !computed->shown || node->listItem) continue;
        const bool pressed = node->element->type == Ui::UiElementType::Button || node->element->type == Ui::UiElementType::TextField;
        out[node->element->id] = {computed->boundsPixels, pressed};
    }
    return out;
}

// A page on a window of this size: its bar (none: empty) reaches the window's edges, its content is in the middle, its
// buttons are inside and apart.
void CheckPageFits(Setup& setup, const std::string_view canvas, const std::string& bar, const std::string& content, const GYO::Engine::Math::Vec2 size) {
    INFO(canvas << " at " << size.x << " x " << size.y);
    const auto shown = BoxesOf(setup, PageShown(setup, canvas));
    if (!bar.empty()) {
        const GYO::Engine::Math::Rect edge = shown.at(bar).first;
        CHECK_MESSAGE((SamePixel(edge.x, 0.0F) && SamePixel(edge.width, size.x) && SamePixel(edge.y + edge.height, size.y)), "[pvp-lobby-bar-edges]");
    }
    const GYO::Engine::Math::Rect middle = shown.at(content).first;
    CHECK_MESSAGE(SamePixel(middle.x + middle.width * 0.5F, size.x * 0.5F), "[pvp-lobby-middle]");
    std::vector<std::pair<std::string, GYO::Engine::Math::Rect>> buttons;
    for (const auto& [id, box] : shown) {
        if (box.second) buttons.emplace_back(id, box.first);
    }
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        const auto& [id, a] = buttons[i];
        CHECK_MESSAGE((a.x >= 0.0F && a.y >= 0.0F && a.x + a.width <= size.x && a.y + a.height <= size.y), "[pvp-lobby-inside] " << id);
        for (std::size_t j = i + 1; j < buttons.size(); ++j) {
            const auto& [other, b] = buttons[j];
            const bool over = a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
            CHECK_MESSAGE(!over, "[pvp-lobby-apart] " << id << " and " << other);
        }
    }
}

} // namespace

TEST_CASE("client: lobby: on 16:9, 16:10 and 21:9 its bar reaches the window's edges, its rows' buttons are over the rows, its content is in the middle, its buttons are inside and apart") {
    namespace Ui = GYO::Engine::Ui;
    TempDirectory directory;
    FakeGateway gateway;
    auto setup = LobbyWith(gateway, directory, kSevenRooms);
    for (const GYO::Engine::Math::Vec2 size : kWindowSizes) {
        ResizeWindow(*setup, size);
        CheckPageFits(*setup, "lobby", "lobby_bar", "lobby_stage", size);
        const auto shown = BoxesOf(*setup, PageShown(*setup, "lobby"));
        int rows = 0;
        for (const K::EntityId entity : setup->Client().Entities()) {
            const auto* node = setup->Client().Get<Ui::UiNode>(entity);
            if (node == nullptr || !node->listItem || node->element->id != "room_panel") continue;
            const GYO::Engine::Math::Rect row = setup->Client().Get<Ui::UiComputedNode>(entity)->boundsPixels;
            const GYO::Engine::Math::Rect button = shown.at("row_" + std::to_string(*node->listItem)).first;
            CHECK_MESSAGE((SamePixel(row.x, button.x) && SamePixel(row.y, button.y) && SamePixel(row.width, button.width) && SamePixel(row.height, button.height)),
                          "[pvp-lobby-row-buttons] " << *node->listItem);
            ++rows;
        }
        CHECK_MESSAGE(rows == 5, "[pvp-lobby-row-buttons] " << rows);
    }
    OpenCreate(*setup);
    for (const GYO::Engine::Math::Vec2 size : kWindowSizes) {
        ResizeWindow(*setup, size);
        CheckPageFits(*setup, "create", "create_bar", "create_page", size);
    }
}

TEST_CASE("client: the pause comes when the window loses its focus; its box keeps the pointer until 続ける, then Tab opens the inventory") {
    Setup setup;
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).started && PC::StatusOf(setup.Client()).ready; }));
    setup.Frames(3);  // the loading page leaves (a request, applied next frame)
    const auto canvas = [&setup] {
        const auto* root = setup.Root() != 0 ? setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root()) : nullptr;
        return root != nullptr ? root->canvas : std::string();
    };
    REQUIRE(canvas().empty());
    // The window loses its focus while the game has the pointer: the pause.
    auto* window = setup.Client().ResourceMut<W::WindowState>();
    window->known = true;
    window->physicalSize = {1280, 720};
    window->focused = false;
    setup.Frames(2);
    CHECK_MESSAGE(canvas() == "pause", "[pvp-pause-focus] " << canvas());
    // Back in focus, the pause's box has the pointer: a click or Tab under it does not give the game the pointer.
    setup.Client().ResourceMut<W::WindowState>()->focused = true;
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
    ClickAt(setup, {20.0F, 20.0F});
    setup.Frames(2);
    CHECK_FALSE_MESSAGE(PC::StatusOf(setup.Client()).captured, "[pvp-pause-box-pointer] a click under the pause's box is the box's");
    setup.Press(I::KeyCode::Tab);
    setup.Next().keys.push_back(Key(I::KeyCode::Tab, I::ButtonState::Released));
    setup.Frames(2);
    CHECK_FALSE_MESSAGE(PC::StatusOf(setup.Client()).captured, "[pvp-pause-box-pointer] Tab under the pause's box is the box's");
    CHECK_MESSAGE(canvas() == "pause", "[pvp-pause-box-pointer] " << canvas());
    // 続ける: the game again, and the pointer the game's once the box is gone; Tab opens the inventory, not the pause
    // (inventory-i4-ui declaration 4.1), and Tab again closes it.
    ClickAt(setup, ElementCentre(setup, "resume"));
    setup.Frames(2);
    CHECK_MESSAGE(canvas().empty(), "[pvp-pause-resume] " << canvas());
    REQUIRE_MESSAGE(PC::StatusOf(setup.Client()).captured, "[pvp-pause-resume] 続ける gives the game the pointer");
    setup.Press(I::KeyCode::Tab);
    setup.Next().keys.push_back(Key(I::KeyCode::Tab, I::ButtonState::Released));
    setup.Frames(2);
    CHECK_MESSAGE(canvas() == "inventory", "[pvp-pause-tab] " << canvas());
    setup.Press(I::KeyCode::Tab);
    setup.Next().keys.push_back(Key(I::KeyCode::Tab, I::ButtonState::Released));
    REQUIRE(FramesUntil(setup, [&] { return canvas().empty() && PC::StatusOf(setup.Client()).captured; }, 20));
}

namespace {

// Tab pressed and let go.
void TapTab(Setup& setup) {
    setup.Press(I::KeyCode::Tab);
    setup.Next().keys.push_back(Key(I::KeyCode::Tab, I::ButtonState::Released));
    setup.Frames(2);
}

// The page's canvas (empty: none).
std::string PageOf(Setup& setup) {
    const auto* root = setup.Root() != 0 ? setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root()) : nullptr;
    return root != nullptr ? root->canvas : std::string();
}

// A list binding of the page's root (none: not there, or not a list).
const GYO::Engine::Ui::UiList* ListBinding(Setup& setup, const std::string_view id) {
    const auto* bindings = setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root());
    const auto* value = bindings != nullptr ? bindings->Find(id) : nullptr;
    return value != nullptr ? std::get_if<GYO::Engine::Ui::UiList>(value) : nullptr;
}

std::string ItemField(const GYO::Engine::Ui::UiListItem& item, const std::string_view name) {
    const auto found = item.fields.find(name);
    const auto* text = found != item.fields.end() ? std::get_if<std::string>(&found->second) : nullptr;
    return text != nullptr ? *text : std::string();
}

// The centre of an element of a list's row (its template's id, the row's index), in the window's logical pixels.
GYO::Engine::Math::Vec2 RowCentre(Setup& setup, const std::string_view id, const std::size_t row) {
    const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
    REQUIRE((state != nullptr && state->shown));
    for (const K::EntityId entity : setup.Client().Entities()) {
        const auto* node = setup.Client().Get<GYO::Engine::Ui::UiNode>(entity);
        const auto* computed = setup.Client().Get<GYO::Engine::Ui::UiComputedNode>(entity);
        if (node == nullptr || computed == nullptr || node->root != setup.Root() || !computed->shown || node->element->id != id ||
            node->listItem != row) {
            continue;
        }
        const GYO::Engine::Math::Rect& b = computed->boundsPixels;
        return {(state->viewportPosition.x + b.x + b.width * 0.5F) / state->scaleFactor,
                (state->viewportPosition.y + b.y + b.height * 0.5F) / state->scaleFactor};
    }
    FAIL("no row " << row << " of " << id);
    return {};
}

// Where the middle of a list's first cell is on the inventory page's canvas (1920 x 1080), to the pixel.
std::array<long, 2> FirstCellAt(Setup& setup, const std::string_view id) {
    const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
    REQUIRE(state != nullptr);
    const std::optional<GYO::Engine::Math::Vec2> at = GYO::Engine::Ui::ToCanvasPoint(*state, RowCentre(setup, id, 0));
    REQUIRE(at.has_value());
    return {std::lround(at->x), std::lround(at->y)};
}
// The first cells of the pockets and of the pack worn: whatever is opened; nothing opened (pvp-pack-rules declaration 7).
constexpr std::array<long, 2> kPocketOpened{168, 264};
constexpr std::array<long, 2> kPackOpened{168, 456};
constexpr std::array<long, 2> kPocketAlone{1112, 264};
constexpr std::array<long, 2> kPackAlone{1112, 456};

// A point off the inventory page: its bottom bar, which the pointer does not find.
GYO::Engine::Math::Vec2 OffPage(Setup& setup) { return ElementCentre(setup, "inv_bar"); }

// The left button pressed at one point of the window and the pointer moved to another (past picking's drag threshold, a
// few moves), the button still down.
void BeginDrag(Setup& setup, const GYO::Engine::Math::Vec2 from, const GYO::Engine::Math::Vec2 to) {
    setup.Next().moves.push_back(I::CursorMoved{from, {}});
    setup.Frame();
    I::MouseButtonInput button;
    button.button = I::MouseButton::Left;
    button.state = I::ButtonState::Pressed;
    button.position = from;
    setup.Next().buttons.push_back(button);
    setup.Frame();
    constexpr int kMoves = 4;
    for (int i = 1; i <= kMoves; ++i) {
        const float t = static_cast<float>(i) / kMoves;
        setup.Next().moves.push_back(I::CursorMoved{{from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t}, {}});
        setup.Frame();
    }
}
// The button let go there, in the next frame.
void ReleaseAt(Setup& setup, const GYO::Engine::Math::Vec2 to) {
    I::MouseButtonInput button;
    button.button = I::MouseButton::Left;
    button.state = I::ButtonState::Released;
    button.position = to;
    setup.Next().buttons.push_back(button);
}

// Such a drag released, Shift held through it when split.
void DragFromTo(Setup& setup, const GYO::Engine::Math::Vec2 from, const GYO::Engine::Math::Vec2 to, const bool split = false,
                const std::optional<I::KeyCode> releasedWith = std::nullopt) {
    if (split) {
        // The platform's key event carries the modifiers held with it, Shift's own press too.
        I::KeyboardInput shift = Key(I::KeyCode::ShiftLeft);
        shift.modifiers.Add(I::KeyModifier::Shift);
        setup.Next().keys.push_back(shift);
        setup.Frame();
    }
    BeginDrag(setup, from, to);
    ReleaseAt(setup, to);
    if (releasedWith) setup.Press(*releasedWith);
    setup.Frame();
    if (split) {
        setup.Next().keys.push_back(Key(I::KeyCode::ShiftLeft, I::ButtonState::Released));
        setup.Frame();
    }
}

// A list's rows as they read: label, item.
std::string RowsOf(Setup& setup, const std::string_view list) {
    const GYO::Engine::Ui::UiList* rows = ListBinding(setup, list);
    if (rows == nullptr) return "(none)";
    std::string text;
    for (const auto& row : rows->items) text += "[" + ItemField(row, "label") + "|" + ItemField(row, "item") + "]";
    // The stash's free cells, of no name, come last: left out. No other list has any.
    while (list == "inv_opened" && text.ends_with("[|]")) text.resize(text.size() - 3);
    return text;
}

// Whether a pocket's item (from 0) is marked as waiting for the Match's answer.
bool PocketWaits(Setup& setup, const std::size_t row) {
    const auto& fields = ListBinding(setup, "inv_pocket")->items[row].fields;
    const auto found = fields.find("waiting");
    return found != fields.end() && std::get_if<bool>(&found->second) != nullptr && *std::get_if<bool>(&found->second);
}

// The character's own slots on the page: the weapons', the gear's, then the pockets'.
std::string OwnRowsOf(Setup& setup) { return RowsOf(setup, "inv_weapon") + RowsOf(setup, "inv_gear") + RowsOf(setup, "inv_pocket"); }

// What OwnRowsOf reads when the slots hold these, the rest free.
std::string CarriedRows(const std::string& primary, const std::string& pocket1, const std::string& pocket2 = {}, const std::string& pocket3 = {},
                        const std::string& backpack = {}, const std::string& pocket4 = {}) {
    return "[武器 1|" + primary + "][武器 2|][バックパック|" + backpack + "][所持品 1|" + pocket1 + "][所持品 2|" + pocket2 + "][所持品 3|" + pocket3 +
           "][所持品 4|" + pocket4 + "][所持品 5|][所持品 6|]";
}

// The pages' lines ("items: ...").
struct ItemNotes final : LogNotes {
    ItemNotes() : LogNotes("items: ") {}
};

// A binding of the page's root as a value of T (none: not there, or another type).
template <class T>
std::optional<T> PageBinding(Setup& setup, const std::string_view id) {
    const auto* bindings = setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root());
    const auto* value = bindings != nullptr ? bindings->Find(id) : nullptr;
    const T* typed = value != nullptr ? std::get_if<T>(value) : nullptr;
    return typed != nullptr ? std::optional<T>(*typed) : std::nullopt;
}

} // namespace

TEST_CASE("client: inventory: Tab opens it over the game going on, Tab or Esc closes it and the game takes the pointer; it shows the own tree; no focus card meanwhile") {
    Setup setup;
    setup.Shown();
    LookAtGroundBox(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !PC::StatusOf(setup.Client()).cardAction.empty(); }), "the box's card shows");
    TapTab(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400), "[pvp-i4u-tab-opens] " << PageOf(setup));
    CHECK_MESSAGE(!PC::StatusOf(setup.Client()).captured, "[pvp-i4u-box-pointer] the page's box has the pointer");
    // The game goes on (no pause): the Sim World's steps are pictured on.
    const std::uint64_t opened = setup.Client().Resource<PC::ClientView>()->tick;
    setup.Frames(10);
    CHECK_MESSAGE(setup.Client().Resource<PC::ClientView>()->tick > opened, "[pvp-i4u-no-pause]");
    CHECK_MESSAGE(PageOf(setup) == "inventory", "[pvp-i4u-no-pause] " << PageOf(setup));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).cardAction.empty(); }), "[pvp-i4u-card-hidden] the card hides while it is open");
    // The character's 9 slots by their lines, the Nailer and a box in each pocket (LookAtGroundBox).
    CHECK_MESSAGE(OwnRowsOf(setup) ==
                      "[武器 1|ネイラー（12）][武器 2|][バックパック|][所持品 1|釘 ×60][所持品 2|釘 ×60][所持品 3|釘 ×60][所持品 4|釘 ×60]"
                      "[所持品 5|釘 ×60][所持品 6|釘 ×60]",
                  "[pvp-i4u-binding-tree] [pvp-i4u-slot-line] " << OwnRowsOf(setup));
    // Tab again: closed, the pointer the game's and the card back.
    TapTab(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageOf(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 20), "[pvp-i4u-no-return] " << PageOf(setup));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return !PC::StatusOf(setup.Client()).cardAction.empty(); }), "[pvp-i4u-card-hidden] back once closed");
    // Esc closes it too (not the pause).
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    setup.Press(I::KeyCode::Escape);
    setup.Next().keys.push_back(Key(I::KeyCode::Escape, I::ButtonState::Released));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageOf(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 20), "[pvp-i4u-esc-closes] " << PageOf(setup));
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured && !PC::StatusOf(setup.Client()).cardAction.empty(); }));
    setup.Next().keys.push_back(Key(I::KeyCode::E));
    TapTab(setup);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 60), "[pvp-invui-exit-only] E at an item holds no Tab");
}

TEST_CASE("client: inventory: dragging an item asks the Match: onto a slot a Move, off the lists a Drop, back onto its slot nothing; Shift splits a stack by the count chosen") {
    Setup setup;
    setup.Shown();
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    setup.Frames(3);
    // The Nailer, a box of 60 in each of the first four pockets, no backpack. row, waiting: a pocket's (from 0).
    REQUIRE_MESSAGE(OwnRowsOf(setup) == CarriedRows("ネイラー（12）", "釘 ×60", "釘 ×60", "釘 ×60", "", "釘 ×60"), OwnRowsOf(setup));
    const auto row = [&setup](const std::size_t r) { return ItemField(ListBinding(setup, "inv_pocket")->items[r], "item"); };
    const ItemNotes notes;
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const auto boxesHeld = [&] {
        std::size_t n = 0;
        const PW::ItemTree tree = PW::ItemTree::OfPlayer(*match.Resource<PW::GameRules>(), match, match, match, own);
        for (const PW::HeldEntry& entry : tree.Entries()) n += match.Resource<PW::GameRules>()->items[entry.item.definition].id == "nail_ammo" ? 1 : 0;
        return n;
    };
    // Pocket 1's box released on the page but on no list (its title): nothing; dragged away and back onto itself (the
    // element it was dragged from): nothing.
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), ElementCentre(setup, "inv_right_title"));
    const GYO::Engine::Math::Vec2 pocket1 = RowCentre(setup, "inv_pocket_cell", 0);
    DragFromTo(setup, pocket1, {pocket1.x + 15.0F, pocket1.y});
    setup.Frames(20);
    CHECK_MESSAGE((boxesHeld() == 4U && row(0) == "釘 ×60"), "[pvp-i4u-on-page] " << OwnRowsOf(setup));
    const auto refused = [&] { return PageBinding<std::string>(setup, "inv_refused").value_or("(none)"); };
    CHECK_MESSAGE(refused().empty(), "[pvp-stash-missed] the second drag, back onto its own slot, says nothing: " << refused());
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), ElementCentre(setup, "inv_right_title"));
    setup.Frames(3);
    CHECK_MESSAGE(refused() == "枠の上で離してください", "[pvp-stash-missed] " << refused());
    // Dragged off the page: dropped.
    setup.holdMatch = true;
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), OffPage(setup));
    // Until the Match answers the page shows the tree as it is, the item marked as waiting (nothing predicted). The mark
    // comes in the frame it is asked, before the page's lists are made again: looked at some frames later.
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PocketWaits(setup, 0); }), "[pvp-i4u-predict] asked");
    setup.Frames(5);
    CHECK_MESSAGE((PocketWaits(setup, 0) && row(0) == "釘 ×60"), "[pvp-i4u-predict] still in its slot, marked: " << OwnRowsOf(setup));
    setup.holdMatch = false;
    CHECK_MESSAGE(FramesUntil(setup, [&] { return boxesHeld() == 3U; }), "[pvp-i4u-drop] the Match dropped it: " << boxesHeld());
    CHECK_MESSAGE(FramesUntil(setup, [&] { return row(0).empty(); }), "[pvp-i4u-drop] the page follows: " << OwnRowsOf(setup));
    const auto noted = [&](const std::string_view end) {
        const std::lock_guard lock(ItemNotes::mutex);
        return std::ranges::any_of(notes.lines, [&](const std::string& line) { return line.ends_with(end); });
    };
    CHECK_MESSAGE(noted(" asked: nail_ammo from pocket_1 to the ground"), "[pvp-stash-noted] " << notes.Last());
    // Pocket 2's box onto pocket 1: moved there.
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 1), RowCentre(setup, "inv_pocket_cell", 0));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return row(0) == "釘 ×60" && row(1).empty(); }), "[pvp-i4u-move] " << OwnRowsOf(setup));
    CHECK_MESSAGE(noted(" asked: nail_ammo from pocket_2 to pocket_1"), "[pvp-stash-noted] " << notes.Last());
    // Dragged past the drag's threshold and released on its own slot: nothing moves.
    const GYO::Engine::Math::Vec2 own1 = RowCentre(setup, "inv_pocket_cell", 0);
    DragFromTo(setup, {own1.x - 12.0F, own1.y - 12.0F}, {own1.x + 12.0F, own1.y + 12.0F});
    setup.Frames(20);
    CHECK_MESSAGE(row(0) == "釘 ×60", "[pvp-i4u-same-slot] " << OwnRowsOf(setup));
    // Shift-dragged onto the free pocket 2: the count box asks, at half (Esc closes the box, not the page).
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 2), RowCentre(setup, "inv_pocket_cell", 1), true);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_split_open") == true; }), "[pvp-i4u-split-asks]");
    CHECK_MESSAGE(PageBinding<std::int64_t>(setup, "inv_split_count") == 30, "[pvp-i4u-split-asks] half of 60");
    setup.Press(I::KeyCode::Escape);
    setup.Next().keys.push_back(Key(I::KeyCode::Escape, I::ButtonState::Released));
    setup.Frames(3);
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_split_open") == false, "[pvp-i4u-split-esc] the box closes");
    CHECK_MESSAGE(PageOf(setup) == "inventory", "[pvp-i4u-split-esc] the page stays: " << PageOf(setup));
    setup.Frames(10);
    CHECK_MESSAGE(row(1).empty(), "[pvp-i4u-split-esc] nothing split: " << OwnRowsOf(setup));
    // Again, a count near the slider's left end chosen, and 確定: that many of pocket 3's 60 to pocket 2.
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 2), RowCentre(setup, "inv_pocket_cell", 1), true);
    REQUIRE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_split_open") == true; }));
    const GYO::Engine::Math::Vec2 slider = ElementCentre(setup, "inv_split_slider");
    ClickAt(setup, {slider.x - 145.0F, slider.y});  // the slider is 300 wide: near its left end
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageBinding<std::int64_t>(setup, "inv_split_count").value_or(30) < 10; }),
                    "[pvp-i4u-split-chosen] " << PageBinding<std::int64_t>(setup, "inv_split_count").value_or(-1));
    const std::int64_t chosen = *PageBinding<std::int64_t>(setup, "inv_split_count");
    ClickAt(setup, ElementCentre(setup, "inv_split_ok"));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return row(1) == "釘 ×" + std::to_string(chosen) && row(2) == "釘 ×" + std::to_string(60 - chosen); }),
                  "[pvp-i4u-split-chosen] " << chosen << ": " << OwnRowsOf(setup));
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_split_open") == false, "[pvp-i4u-split] the box closes");
    // Pocket 4's box onto the secondary weapon's slot: the Match refuses, the page says why, nothing moves.
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 3), RowCentre(setup, "inv_weapon_cell", 1));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PageBinding<std::string>(setup, "inv_refused") == std::optional<std::string>("その枠には入らない"); }),
                  "[pvp-i4u-refused] " << PageBinding<std::string>(setup, "inv_refused").value_or("(none)"));
    CHECK_MESSAGE(row(3) == "釘 ×60", "[pvp-i4u-refused] " << OwnRowsOf(setup));
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_result") == "", "[pvp-stash-refused-said] said in one place");
    CHECK_MESSAGE(notes.Last().ends_with(" refused: refusal.item.wrong_kind"), "[pvp-stash-noted] " << notes.Last());
    // The page opened again: that refusal is past.
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return PageOf(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 60));
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    setup.Frames(3);
    CHECK_MESSAGE(refused().empty(), "[pvp-stash-refused-said] opened again: " << refused());
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_result") == "", "[pvp-stash-refused-said] opened again: not on the bottom bar either");
}

namespace {

// The running game's authority: an item made in a slot of holder.
K::EntityId GiveItem(K::World& world, const K::EntityId id, const std::string& item, const K::EntityId holder, const std::uint32_t slot) {
    world.Insert(id, PW::Item{*PW::FindItem(*world.Resource<PW::GameRules>(), item)});
    world.Insert(id, PW::ItemIn{holder, slot});
    return id;
}

void OpenInventoryPage(Setup& setup) {
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    setup.Frames(3);
}

void TapKey(Setup& setup, const I::KeyCode key) {
    setup.Press(key);
    setup.Next().keys.push_back(Key(key, I::ButtonState::Released));
    setup.Frame();
}

constexpr std::uint32_t kPocket1 = 3;
constexpr std::uint32_t kBackpackSlot = 7;

} // namespace

// J2, J3: the gun in hand put in a pocket (no pack worn) leaves the hand; a drag and 装備 each put it back in its slot
// and, empty-handed, in hand (declaration 11.8).
TEST_CASE("client: inventory: the weapon in hand dragged into a pocket leaves the hand; dragged back or by 装備 it is in hand again; with none free it says so") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const K::EntityId gun = PW::ItemInSlot(match, own, 1);
    REQUIRE(gun != 0);
    const std::uint32_t rounds = match.Get<PW::Magazine>(gun)->rounds;
    OpenInventoryPage(setup);
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_equip_shown") == false, "[pvp-invui-equip] nothing selected");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_detail_name") == std::optional<std::string>(""), "[pvp-invui-detail]");
    DragFromTo(setup, RowCentre(setup, "inv_weapon_cell", 0), RowCentre(setup, "inv_pocket_cell", 4));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::ItemIn>(gun)->slot == 8U; }), "[pvp-invui-pocket-gun] in pocket 5: " << OwnRowsOf(setup));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::ActiveItem>(own)->slot == 0U; }), "[pvp-invui-pocket-gun] out of the hand");
    REQUIRE(FramesUntil(setup, [&] { return ItemField(ListBinding(setup, "inv_pocket")->items[4], "name") == "ネイラー"; }));
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 4), RowCentre(setup, "inv_weapon_cell", 0));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::ActiveItem>(own)->slot == 1U; }), "[pvp-weapon-put-drag] dragged back: in hand");
    REQUIRE(FramesUntil(setup, [&] { return ItemField(ListBinding(setup, "inv_pocket")->items[4], "name") != "ネイラー"; }));
    DragFromTo(setup, RowCentre(setup, "inv_weapon_cell", 0), RowCentre(setup, "inv_pocket_cell", 4));
    REQUIRE(FramesUntil(setup, [&] { return match.Get<PW::ActiveItem>(own)->slot == 0U; }));
    REQUIRE(FramesUntil(setup, [&] { return ItemField(ListBinding(setup, "inv_pocket")->items[4], "name") == "ネイラー"; }));
    // A click selects it: the bar below says what it is, and 装備 is offered.
    ClickAt(setup, RowCentre(setup, "inv_pocket_cell", 4));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_equip_shown") == true; }), "[pvp-invui-select]");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_detail_name") == std::optional<std::string>("ネイラー（12）"), "[pvp-invui-detail]");
    setup.Frames(2);
    ClickAt(setup, ElementCentre(setup, "inv_equip"));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::ItemIn>(gun)->slot == 1U; }), "[pvp-invui-equip-asks] " << OwnRowsOf(setup));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::ActiveItem>(own)->slot == 1U; }), "[pvp-weapon-put-equip] in hand again");
    CHECK_MESSAGE(match.Get<PW::Magazine>(gun)->rounds == rounds, "[pvp-invui-pocket-gun] its rounds as they were");
    // In its slot already: 装備 is offered no more, the item still selected.
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_equip_shown") == false; }), "[pvp-invui-equip]");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_detail_name") == std::optional<std::string>("ネイラー（12）"), "[pvp-invui-follow] followed");
    // Both weapon slots taken: said, and nothing moves.
    const K::EntityId spare = GiveItem(match, 6'700'001, "nailer_v2", own, 9);
    match.Insert(spare, PW::Magazine{5});
    const K::EntityId rifle = GiveItem(match, 6'700'002, "patchwood_ak", own, 2);
    match.Insert(rifle, PW::Magazine{5});
    REQUIRE(FramesUntil(setup, [&] { return ItemField(ListBinding(setup, "inv_pocket")->items[5], "name") == "ネイラー"; }));
    ClickAt(setup, RowCentre(setup, "inv_pocket_cell", 5));
    REQUIRE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_equip_shown") == true; }));
    setup.Frames(2);
    ClickAt(setup, ElementCentre(setup, "inv_equip"));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PageBinding<std::string>(setup, "inv_refused") == std::optional<std::string>("その枠は埋まっている"); }),
                  "[pvp-invui-equip-full] " << PageBinding<std::string>(setup, "inv_refused").value_or("(none)"));
    setup.Frames(10);
    CHECK_MESSAGE((match.Get<PW::ItemIn>(spare)->slot == 9U && match.Get<PW::ItemIn>(gun)->slot == 1U), "[pvp-invui-equip-full] nothing swapped");
}

// J7.
TEST_CASE("client: inventory: X drops the item selected, once; R and G do nothing while the page is open; with nothing selected X does nothing") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const K::EntityId gun = PW::ItemInSlot(match, own, 1);
    match.GetMut<PW::Magazine>(gun)->rounds = 4;
    OpenInventoryPage(setup);
    const std::size_t held = match.Get<PW::HeldItems>(own)->size();
    for (const I::KeyCode key : {I::KeyCode::R, I::KeyCode::G, I::KeyCode::X}) TapKey(setup, key);
    setup.Frames(100);
    CHECK_MESSAGE(match.Get<PW::HeldItems>(own)->size() == held, "[pvp-invui-keys] nothing dropped");
    CHECK_MESSAGE(match.Get<PW::Magazine>(gun)->rounds == 4U, "[pvp-invui-keys] not reloaded");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_drop_shown") == false, "[pvp-invui-discard]");
    const K::EntityId box = PW::ItemInSlot(match, own, kPocket1);
    ClickAt(setup, RowCentre(setup, "inv_pocket_cell", 0));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_drop_shown") == true; }), "[pvp-invui-select]");
    // A drag missed, then X: what the drag was told is past.
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 1), ElementCentre(setup, "inv_right_title"));
    REQUIRE(FramesUntil(setup, [&] { return !PageBinding<std::string>(setup, "inv_refused").value_or("").empty(); }));
    // Pressed on and on before the Match answers: one request.
    const auto answered = [&] {
        const auto* kept = match.Resource<PW::ItemRequestRecord>()->KeptOf(1);
        return kept != nullptr ? kept->size() : std::size_t{0};
    };
    REQUIRE(answered() == 0U);
    setup.Press(I::KeyCode::X);
    CHECK_MESSAGE((PocketWaits(setup, 0) && !PocketWaits(setup, 1)), "[pvp-invui-waiting-at-once] marked in the frame it is asked, it alone");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_refused") == "", "[pvp-stash-refused-said] until the next request");
    setup.Next().keys.push_back(Key(I::KeyCode::X, I::ButtonState::Released));
    for (int i = 0; i < 5; ++i) TapKey(setup, I::KeyCode::X);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::OnGround>(box) != nullptr; }), "[pvp-invui-discard] on the ground");
    setup.Frames(20);
    CHECK_MESSAGE(answered() == 1U, "[pvp-invui-ask-once] one request: " << answered());
    CHECK_MESSAGE(match.Get<PW::HeldItems>(own)->size() == held - 1, "[pvp-invui-discard] that one only");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_drop_shown") == false, "[pvp-invui-discard] gone: nothing selected");
    // The page's next op goes as before.
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 1), RowCentre(setup, "inv_pocket_cell", 0));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PW::ItemInSlot(match, own, kPocket1) != 0; }), "[pvp-invui-ask-once] the next op is asked");
    // Released on another slot as X is pressed, in one frame: the move only.
    const K::EntityId moved = PW::ItemInSlot(match, own, kPocket1);
    REQUIRE(FramesUntil(setup, [&] { return ItemField(ListBinding(setup, "inv_pocket")->items[0], "name") == "釘"; }));
    setup.Frames(20);
    ClickAt(setup, RowCentre(setup, "inv_pocket_cell", 0));
    REQUIRE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_drop_shown") == true; }));
    const std::size_t before = answered();
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), RowCentre(setup, "inv_pocket_cell", 1), false, I::KeyCode::X);
    setup.Next().keys.push_back(Key(I::KeyCode::X, I::ButtonState::Released));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return answered() > before; }), "[pvp-invui-ask-once] asked");
    setup.Frames(20);
    CHECK_MESSAGE(answered() == before + 1, "[pvp-invui-ask-once] one of the two: " << answered() - before);
    const auto* in = match.Get<PW::ItemIn>(moved);
    CHECK_MESSAGE((in != nullptr && in->holder == own && in->slot == kPocket1 + 1), "[pvp-invui-ask-once] moved, not dropped");
    // Two items asked about, a frame apart: the second is marked until its own answer, not until the first's request shows.
    const K::EntityId second = PW::ItemInSlot(match, own, kPocket1 + 2);
    ClickAt(setup, RowCentre(setup, "inv_pocket_cell", 2));
    setup.Frames(3);
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 1), RowCentre(setup, "inv_pocket_cell", 0));
    setup.Press(I::KeyCode::X);
    bool marked = true;
    CHECK(FramesUntil(setup, [&] {
        if (match.Get<PW::OnGround>(second) != nullptr) return true;
        marked = marked && PocketWaits(setup, 2);
        return false;
    }));
    CHECK_MESSAGE(marked, "[pvp-invui-waiting-at-once] the second asked");
}

// J1: from the merchant to the field, into the pack and out again, and a shot.
TEST_CASE("client: inventory: the merchant's pack, gun and boxes go to the field; on the page the gun and a box go in the pack and come back; the gun fires") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, PC::PlayerSave{}).has_value());
    const auto content = ShippedContent();
    const auto merchants = ShippedMerchants(*content);
    const PW::GameRules rules = PW::GameRulesOf(*content, PW::RuleTables{}, 0);
    REQUIRE(!merchants->merchants.empty());
    for (const PC::MerchantOffer& offer : merchants->merchants.front().offers) {
        const auto given = PC::GiveOfferToSave(path, rules, offer);
        REQUIRE((given.has_value() && !given->refused));
    }
    const auto start = PC::ReadSave(path);
    REQUIRE(start.has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::SoloGame, .arena = "pvp_training_v1", .stage = "field", .carried = start->carried},
                directory.Utf8());
    PlaySolo(setup);
    K::World& solo = setup.Solo();
    const K::EntityId own = PW::OwnPlayer(solo);
    const K::EntityId gun = PW::ItemInSlot(solo, own, 1);
    const K::EntityId box = PW::ItemInSlot(solo, own, kPocket1);
    const K::EntityId pack = PW::ItemInSlot(solo, own, kBackpackSlot);
    REQUIRE_MESSAGE((gun != 0 && box != 0 && pack != 0), "[pvp-invui-through]");
    const std::uint32_t rounds = solo.Get<PW::Magazine>(gun)->rounds;
    REQUIRE(rounds > 0U);
    OpenInventoryPage(setup);
    CHECK_MESSAGE(ListBinding(setup, "inv_pack")->items.size() == 18U, "[pvp-invui-through] the pack's 18");
    const auto in = [&](const K::EntityId item) { return *solo.Get<PW::ItemIn>(item); };
    DragFromTo(setup, RowCentre(setup, "inv_weapon_cell", 0), RowCentre(setup, "inv_pack_cell", 0));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return in(gun) == PW::ItemIn{pack, 1}; }), "[pvp-invui-through] the gun in the pack: " << RowsOf(setup, "inv_pack"));
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), RowCentre(setup, "inv_pack_cell", 17));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return in(box) == PW::ItemIn{pack, 18}; }), "[pvp-invui-through] the box in its last slot");
    REQUIRE(FramesUntil(setup, [&] { return ItemField(ListBinding(setup, "inv_pack")->items[17], "item") == "釘 ×60"; }));
    setup.Frames(3);
    DragFromTo(setup, RowCentre(setup, "inv_pack_cell", 17), RowCentre(setup, "inv_pocket_cell", 5));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return in(box) == PW::ItemIn{own, 9}; }), "[pvp-invui-through] and back");
    DragFromTo(setup, RowCentre(setup, "inv_pack_cell", 0), RowCentre(setup, "inv_weapon_cell", 0));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return in(gun) == PW::ItemIn{own, 1}; }), "[pvp-invui-through] and back");
    CHECK_MESSAGE(solo.Get<PW::Magazine>(gun)->rounds == rounds, "[pvp-invui-through] its rounds as they were");
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }, 20));
    TapKey(setup, I::KeyCode::Digit1);
    REQUIRE(FramesUntil(setup, [&] { return solo.Get<PW::ActiveItem>(own)->slot == 1U; }));
    setup.Frames(120);
    I::MouseButtonInput trigger;
    trigger.button = I::MouseButton::Left;
    trigger.state = I::ButtonState::Pressed;
    setup.Next().buttons.push_back(trigger);
    setup.Frames(3);
    trigger.state = I::ButtonState::Released;
    setup.Next().buttons.push_back(trigger);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return solo.Get<PW::Magazine>(gun)->rounds == rounds - 1; }), "[pvp-invui-through] it fires");
}

TEST_CASE("client: inventory: the pointer resting on an item shows its tooltip after the delay, by the pointer; not while dragging") {
    Setup setup;
    setup.Shown();
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    setup.Frames(3);
    const GYO::Engine::Math::Vec2 nailer = RowCentre(setup, "inv_weapon_cell", 0);
    setup.Next().moves.push_back(I::CursorMoved{nailer, {}});
    setup.Frames(2);
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_tip_shown") == false, "[pvp-i4u-tip-delay] not at once");
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_tip_shown") == true; }), "[pvp-i4u-tip-shows]");
    const std::string text = PageBinding<std::string>(setup, "inv_tip_text").value_or("");
    CHECK_MESSAGE(text.starts_with("ネイラー（12）"), "[pvp-i4u-tip-content] " << text);
    // Right of and below the pointer (the canvas fits the window: the same pixels here).
    const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
    const std::optional<GYO::Engine::Math::Vec2> at = GYO::Engine::Ui::ToCanvasPoint(*state, nailer);
    REQUIRE(at.has_value());
    CHECK_MESSAGE(PageBinding<double>(setup, "inv_tip_x").value_or(0.0) > at->x, "[pvp-i4u-tip-place]");
    CHECK_MESSAGE(PageBinding<double>(setup, "inv_tip_y").value_or(0.0) > at->y, "[pvp-i4u-tip-place]");
    // Off the items (onto the title): gone.
    setup.Next().moves.push_back(I::CursorMoved{ElementCentre(setup, "inv_right_title"), {}});
    setup.Frames(2);
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_tip_shown") == false, "[pvp-i4u-tip-leaves]");
    // A drag under way shows the dragged item by the pointer, and no tooltip.
    const GYO::Engine::Math::Vec2 box = RowCentre(setup, "inv_pocket_cell", 0);
    setup.Next().moves.push_back(I::CursorMoved{box, {}});
    setup.Frame();
    I::MouseButtonInput button;
    button.button = I::MouseButton::Left;
    button.state = I::ButtonState::Pressed;
    button.position = box;
    setup.Next().buttons.push_back(button);
    setup.Frame();
    for (int i = 1; i <= 3; ++i) {
        setup.Next().moves.push_back(I::CursorMoved{{box.x + 4.0F * static_cast<float>(i), box.y + 3.0F * static_cast<float>(i)}, {}});
        setup.Frame();
    }
    setup.Frames(60);
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_dragging") == true, "[pvp-i4u-drag-shown]");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_drag_label") == std::optional<std::string>("釘 ×60"), "[pvp-i4u-drag-shown]");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_tip_shown") == false, "[pvp-i4u-tip-not-dragging]");
    // Esc during the drag ends the drag, not the page; the button then released off the page drops nothing.
    const std::string before = OwnRowsOf(setup);
    setup.Press(I::KeyCode::Escape);
    setup.Next().keys.push_back(Key(I::KeyCode::Escape, I::ButtonState::Released));
    setup.Frames(3);
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_dragging") == false, "[pvp-i4u-drag-esc] the drag ends");
    CHECK_MESSAGE(PageOf(setup) == "inventory", "[pvp-i4u-drag-esc] the page stays: " << PageOf(setup));
    setup.Next().moves.push_back(I::CursorMoved{OffPage(setup), {}});
    setup.Frame();
    button.state = I::ButtonState::Released;
    button.position = OffPage(setup);
    setup.Next().buttons.push_back(button);
    setup.Frames(20);
    CHECK_MESSAGE(OwnRowsOf(setup) == before, "[pvp-i4u-drag-esc] nothing dropped: " << OwnRowsOf(setup));
}

// The search's column (inventory-i4-ui declaration 7.1, the search's part): searching a pack on the ground, the page's
// right column is that pack, only what was revealed; an item dragged from the own column onto its free slot is a Move
// into the pack searched; the pack out of reach, the page closes, and Tab's has no such column.
TEST_CASE("client: inventory: the search's column shows what was revealed; an item dragged onto it moves into the pack searched") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    K::EntityId box = 0;
    for (const K::EntityId id : match.Keys<PW::OnGround>()) {
        if (match.Get<PW::OnGround>(id)->position.x == 7.0F) box = id;
    }
    REQUIRE(box != 0);
    // The box's place holds a pack with two items (slots 1 and 2).
    const PW::OnGround lying = *match.Get<PW::OnGround>(box);
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    const K::EntityId pack = box;
    match.Remove<PW::Stack>(pack);
    match.Insert(pack, PW::Item{*PW::FindItem(rules, "pack_basic")});
    match.Insert(pack, lying);
    const K::EntityId first = 6'600'001;
    const K::EntityId second = 6'600'002;
    match.Insert(first, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    match.Insert(first, PW::ItemIn{pack, 1});
    match.Insert(first, PW::Stack{25});
    match.Insert(second, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    match.Insert(second, PW::ItemIn{pack, 2});
    match.Insert(second, PW::Stack{35});
    const float facing = std::cos(match.Get<PW::PlayerBody>(own)->yaw);
    REQUIRE(std::abs(facing) > 0.99F);
    match.GetMut<PW::PlayerBody>(own)->feet = {7.0F, 0.0F, 5.0F - 1.0F * facing};
    const float down = std::atan2(1.6F - 0.25F, 1.0F);
    setup.Next().motions.push_back(I::MouseMotion{{0.0F, down / 0.0025F}, {}});
    setup.Frame();
    const auto prompt = [&] { return setup.Client().Resource<PC::FocusCard>()->action; };
    REQUIRE(FramesUntil(setup, [&] { return prompt() == kPackPrompt; }));
    setup.Next().keys.push_back(Key(I::KeyCode::E));
    setup.Frame();
    setup.Next().keys.push_back(Key(I::KeyCode::E, I::ButtonState::Released));
    REQUIRE(FramesUntil(setup, [&] { return match.Get<PW::Searching>(own)->holder == pack; }));
    REQUIRE(FramesUntil(setup, [&] { return match.Get<PW::Revealed>(own)->Has(pack, first); }, 400));
    REQUIRE(!match.Get<PW::Revealed>(own)->Has(pack, second));
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    setup.Frames(3);
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_opened_shown") == true, "[pvp-i4u-search-column] shown while searching");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_worn_shown") == false, "[pvp-open-no-equipment] a pack on the ground");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_opened_title") == std::optional<std::string>("バックパック"), "[pvp-invui-opened-title]");
    // Only the revealed: slot 1's 25, not slot 2's 35.
    const std::string searched = RowsOf(setup, "inv_opened");
    CHECK_MESSAGE((searched.find("釘 ×25") != std::string::npos && searched.find("釘 ×35") == std::string::npos), "[pvp-i4u-search-revealed] " << searched);
    // Pocket 1's box onto the pack's slot 3: the Match moves it into the pack.
    const K::EntityId pocket1 = [&] {
        for (const K::EntityId id : *match.Get<PW::HeldItems>(own)) {
            if (match.Get<PW::ItemIn>(id)->slot == 3U) return id;
        }
        return K::EntityId{0};
    }();
    REQUIRE(pocket1 != 0);
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), RowCentre(setup, "inv_opened_cell", 2));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::ItemIn>(pocket1)->holder == pack; }),
                  "[pvp-i4u-search-move] into the pack searched: " << match.Get<PW::ItemIn>(pocket1)->holder << " " << RowsOf(setup, "inv_opened"));
    // The player steps away: the page closes (the user's J1), with the column to its last frame. Tab: none, though the items
    // are still known, and the pockets go right.
    CHECK_MESSAGE(FirstCellAt(setup, "inv_pocket_cell") == kPocketOpened, "[pvp-pack-still] a pack on the ground");
    match.GetMut<PW::PlayerBody>(own)->feet = {0.0F, 0.0F, 0.0F};
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !CanvasShown(setup, "inventory") || PageBinding<bool>(setup, "inv_opened_shown") == false; }, 400), "[pvp-opened-gone]");
    REQUIRE_MESSAGE(!CanvasShown(setup, "inventory"), "[pvp-opened-gone] it closes, and shows nothing else before it does");
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }));
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    setup.Frames(3);
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_opened_shown") == false, "[pvp-i4u-search-column] none once the search stopped");
    CHECK_MESSAGE(FirstCellAt(setup, "inv_pocket_cell") == kPocketAlone, "[pvp-pack-still] nothing opened");
}

// A corpse searched (inventory-i4-ui declaration 4.4; its slots CorpseSlots, inventory-i4-corpse-search declaration 2): the
// search's column shows the corpse's slots, its character's, each by its slot line, and what was revealed in them; no
// head, a corpse being no item.
TEST_CASE("client: inventory: a corpse searched shows its character's slots and what was revealed in them; the pack it wears is put on where one's own is worn, with all in it, one's own put down first") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    const PW::PlayerBody& body = *match.Get<PW::PlayerBody>(own);
    const float facing = std::cos(body.yaw);
    REQUIRE(std::abs(facing) > 0.99F);
    // Nothing else in front: the items on the ground at x = 7 go.
    std::vector<K::EntityId> lying;
    for (const K::EntityId id : match.Keys<PW::OnGround>()) {
        if (std::abs(match.Get<PW::OnGround>(id)->position.x - 7.0F) < 1.5F) lying.push_back(id);
    }
    for (const K::EntityId id : lying) match.Despawn(id);
    match.GetMut<PW::PlayerBody>(own)->feet = {7.0F, 0.0F, 5.0F - 1.0F * facing};
    // A corpse 1 m ahead with 25 nails in its third slot (the players' character: pocket 1).
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    const K::EntityId corpse = 7'300'001;
    const K::EntityId nails = 7'300'002;
    match.Insert(corpse, PW::Corpse{.character = 0, .user = 9'000, .at = {7.0F, 0.0F, 5.0F}, .yaw = body.yaw, .tick = 0});
    match.Insert(nails, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    match.Insert(nails, PW::ItemIn{corpse, 3});
    match.Insert(nails, PW::Stack{25});
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Sim().Get<GYO::Engine::Transform::Transform>(corpse) != nullptr; }),
                    "the Sim World has the corpse and its box");
    const GYO::Engine::Math::Vec3 middle = setup.Sim().Get<GYO::Engine::Transform::Transform>(corpse)->translation;
    const float ahead = std::abs(middle.z - match.Get<PW::PlayerBody>(own)->feet.z);
    const float down = std::atan2(1.6F - middle.y, ahead);
    setup.Next().motions.push_back(I::MouseMotion{{0.0F, down / 0.0025F}, {}});
    setup.Frame();
    const auto prompt = [&] { return setup.Client().Resource<PC::FocusCard>()->action; };
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return prompt() == "[E] 調べる"; }), prompt());
    setup.Next().keys.push_back(Key(I::KeyCode::E));
    setup.Frame();
    setup.Next().keys.push_back(Key(I::KeyCode::E, I::ButtonState::Released));
    REQUIRE(FramesUntil(setup, [&] { return match.Get<PW::Searching>(own)->holder == corpse; }));
    REQUIRE(FramesUntil(setup, [&] { return match.Get<PW::Revealed>(own)->Has(corpse, nails); }, 400));
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_opened").find("釘 ×25") != std::string::npos; }, 400),
                    "[pvp-i4u-search-corpse] what was revealed: " << RowsOf(setup, "inv_opened"));
    const std::string searched = RowsOf(setup, "inv_opened");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_opened_shown") == true, "[pvp-i4u-search-corpse] shown while searching a corpse");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_worn_shown") == false, "[pvp-open-no-equipment] a corpse");
    CHECK_MESSAGE(FirstCellAt(setup, "inv_pocket_cell") == kPocketOpened, "[pvp-pack-still] a corpse");
    CHECK_MESSAGE((searched.find("[武器 1|]") != std::string::npos && searched.find("[所持品 1|釘 ×25]") != std::string::npos &&
                   searched.find("[バックパック|]") != std::string::npos),
                  "[pvp-i4u-search-corpse] the character's slots: " << searched);
    CHECK_MESSAGE((PageBinding<bool>(setup, "inv_corpse_shown") == true && PageBinding<bool>(setup, "inv_wear_shown") == true), "[pvp-corpse-parts] a corpse's titles");
    // The corpse wears a pack with nails in it; the player none (the user's 2026-12-23, pvp-pack-rules declaration 8).
    const auto wear = static_cast<std::uint32_t>(std::ranges::find_if(rules.characters.Player().equipmentSlots, &object_fps_pvp::sim::EquipmentSlot::wear) - rules.characters.Player().equipmentSlots.begin()) + 1;
    const auto putOn = [&](const K::EntityId pack, const std::uint32_t count) {
        match.Insert(pack, PW::Item{*PW::FindItem(rules, "pack_basic")});
        match.Insert(pack, PW::ItemIn{corpse, wear});
        match.Insert(pack + 1, PW::Item{*PW::FindItem(rules, "nail_ammo")});
        match.Insert(pack + 1, PW::ItemIn{pack, 1});
        match.Insert(pack + 1, PW::Stack{count});
        REQUIRE(FramesUntil(setup, [&] { return match.Get<PW::Revealed>(own)->Has(corpse, pack); }, 400));
        REQUIRE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_opened").find("[バックパック|バックパック]") != std::string::npos; }, 400));
        setup.Frames(3);
    };
    const auto wornBy = [&](const K::EntityId pack, const K::EntityId who) {
        const auto* in = match.Get<PW::ItemIn>(pack);
        return in != nullptr && in->holder == who && in->slot == wear;
    };
    const auto whole = [&](const K::EntityId pack, const std::uint32_t count) {
        const auto* in = match.Get<PW::ItemIn>(pack + 1);
        return in != nullptr && in->holder == pack && match.Get<PW::Stack>(pack + 1)->count == count;
    };
    const K::EntityId first = 7'300'010;
    const K::EntityId second = 7'300'020;
    const auto theirs = [&] { return RowCentre(setup, "inv_opened_cell", wear - 1); };
    // After the six pockets, the cell where one's own is worn.
    const auto mine = [&] { return RowCentre(setup, "inv_pocket_cell", 6); };
    const auto said = [&] { return PageBinding<std::string>(setup, "inv_refused").value_or(""); };
    const auto label = [&] { return PageBinding<std::string>(setup, "inv_drag_label").value_or(""); };
    I::MouseButtonInput button;
    button.button = I::MouseButton::Left;
    // The corpse's pack held over a point, then let go there; what the drag says of it.
    const auto heldOver = [&](const GYO::Engine::Math::Vec2 to) {
        const GYO::Engine::Math::Vec2 from = theirs();
        button.state = I::ButtonState::Pressed;
        button.position = from;
        setup.Next().moves.push_back(I::CursorMoved{from, {}});
        setup.Frame();
        setup.Next().buttons.push_back(button);
        setup.Frame();
        setup.Next().moves.push_back(I::CursorMoved{{from.x - 20.0F, from.y}, {}});
        setup.Frame();
        setup.Next().moves.push_back(I::CursorMoved{to, {}});
        setup.Frames(3);
        std::string says = label();
        button.state = I::ButtonState::Released;
        button.position = to;
        setup.Next().buttons.push_back(button);
        setup.Frame();
        return says;
    };
    putOn(first, 25);
    // Into a pocket, what is in it with it, and back; between the cells, nothing.
    CHECK_MESSAGE(heldOver(RowCentre(setup, "inv_pocket_cell", 5)) == "バックパック", "[pvp-wear-said] over a pocket");
    const auto pocketed = [&] {
        const auto* in = match.Get<PW::ItemIn>(first);
        return in != nullptr && in->holder == own && in->slot != wear;
    };
    CHECK_MESSAGE((FramesUntil(setup, pocketed) && whole(first, 25)), "[pvp-pack-full-pocket] the corpse's: " << said());
    REQUIRE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_pocket").find("[所持品 6|バックパック]") != std::string::npos; }, 400));
    setup.Frames(3);
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 5), theirs());
    REQUIRE(FramesUntil(setup, [&] { return wornBy(first, corpse) && RowsOf(setup, "inv_opened").find("[バックパック|バックパック]") != std::string::npos; }, 400));
    setup.Frames(3);
    CHECK_MESSAGE(heldOver(ElementCentre(setup, "inv_left_title")) == "バックパック", "[pvp-wear-said] over no cell");
    CHECK_MESSAGE((FramesUntil(setup, [&] { return said() == "枠の上で離してください"; }) && wornBy(first, corpse)), "[pvp-wear-cell] " << said());
    CHECK_MESSAGE(heldOver(mine()) == "バックパック → 背負う", "[pvp-wear-said]");
    CHECK_MESSAGE((FramesUntil(setup, [&] { return wornBy(first, own); }) && whole(first, 25)), "[pvp-wear-cell] put on, what is in it with it");
    // One worn: said before it is let go, and after; nothing asked, nothing moved.
    putOn(second, 7);
    REQUIRE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_pocket").ends_with("[バックパック|バックパック]"); }, 400));
    setup.Frames(3);
    CHECK_MESSAGE(heldOver(mine()) == "バックパック → 背負えない", "[pvp-worn-first]");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return said() == "先に自分のバックパックを下ろしてください"; }), "[pvp-worn-first] " << said());
    setup.Frames(10);
    CHECK_MESSAGE((wornBy(first, own) && wornBy(second, corpse)), "[pvp-worn-first] nothing moved");
    CHECK_MESSAGE(said() == "先に自分のバックパックを下ろしてください", "[pvp-worn-first] nothing asked: no refusal of the Match's in its place: " << said());
    // Into the one worn neither: a pack goes in no pack.
    CHECK_MESSAGE(heldOver(RowCentre(setup, "inv_pack_cell", 5)) == "バックパック → 入らない", "[pvp-not-here-said]");
    CHECK_MESSAGE((FramesUntil(setup, [&] { return said() == "その枠には入らない"; }) && wornBy(second, corpse)), "[pvp-pack-not-nested] " << said());
    // One's own put down from its cell, the other is put on.
    DragFromTo(setup, mine(), OffPage(setup));
    CHECK_MESSAGE((FramesUntil(setup, [&] { return match.Get<PW::OnGround>(first) != nullptr; }) && whole(first, 25)), "[pvp-wear-cell] one's own to the ground, whole");
    REQUIRE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_pocket").ends_with("[バックパック|]"); }, 400));
    setup.Frames(3);
    DragFromTo(setup, theirs(), mine());
    CHECK_MESSAGE((FramesUntil(setup, [&] { return wornBy(second, own); }) && whole(second, 7)), "[pvp-wear-cell] then the corpse's put on");
    // Another the corpse wears off the page: to the ground, as anything of a corpse; one's own stays.
    const K::EntityId third = 7'300'030;
    putOn(third, 9);
    REQUIRE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_opened").find("[バックパック|バックパック]") != std::string::npos; }, 400));
    setup.Frames(3);
    DragFromTo(setup, theirs(), OffPage(setup));
    CHECK_MESSAGE((FramesUntil(setup, [&] { return match.Get<PW::OnGround>(third) != nullptr; }) && whole(third, 9) && wornBy(second, own)), "[pvp-corpse-pack-ground] whole");
    // One's own onto the corpse's back, free now.
    REQUIRE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_pocket").ends_with("[バックパック|バックパック]"); }, 400));
    setup.Frames(3);
    DragFromTo(setup, mine(), theirs());
    CHECK_MESSAGE((FramesUntil(setup, [&] { return wornBy(second, corpse); }) && whole(second, 7)), "[pvp-wear-cell] back onto the corpse");
}

TEST_CASE("client: inventory: the own player's death closes it; dead, Tab does not open it") {
    Setup setup;
    setup.Shown();
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    KillAt(match, own, 100'000);  // no respawn while this case looks
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageOf(setup) != "inventory"; }), "[pvp-i4u-death-closes]");
    TapTab(setup);
    setup.Frames(5);
    CHECK_MESSAGE(PageOf(setup) != "inventory", "[pvp-i4u-death-closes] dead, Tab opens nothing");
}

// Tab at each of the frames around the one that shows the death: the page is asked for while the player is alive and
// comes up once it is dead. Hurt is said for one frame, so this holds only while the page is looked at after it came up in
// that frame (FollowOwnHurt, the page's change, CloseInventory): with CloseInventory before the change it stays.
TEST_CASE("client: inventory: dead by the frame Tab brings it up in, it does not stay") {
    constexpr int kDies = 3;
    bool together = false;
    for (int tab = 0; tab <= kDies + 2; ++tab) {
        CAPTURE(tab);
        Setup setup;
        setup.Shown();
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        REQUIRE(own != 0);
        bool wasAlive = true;
        bool wasOpen = false;
        for (int frame = 0; frame < 20; ++frame) {
            if (frame == kDies) KillAt(GameWorld(*setup.match), own, 100'000);  // no respawn while this case looks
            if (frame == tab) setup.Next().keys.push_back(Key(I::KeyCode::Tab));
            if (frame == tab + 1) setup.Next().keys.push_back(Key(I::KeyCode::Tab, I::ButtonState::Released));
            setup.Frame();
            const bool alive = setup.Client().Get<PW::PlayerCombat>(own)->life == sim::LifeState::Alive;
            const bool open = PageOf(setup) == "inventory";
            together = together || (wasAlive && !alive && !wasOpen && open);
            wasAlive = alive;
            wasOpen = open;
        }
        CHECK_FALSE_MESSAGE(wasAlive, "the premise: the Client shows the death");
        CHECK_MESSAGE(!wasOpen, "[pvp-i4u-death-closes] " << PageOf(setup));
    }
    CHECK_MESSAGE(together, "the premise: once the page came up in the very frame that shows the death");
}

namespace {

// The loading page's root is up.
bool LoadingShown(Setup& setup) {
    const auto* root = setup.Root() != 0 ? setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root()) : nullptr;
    return root != nullptr && root->canvas == "loading";
}

} // namespace

TEST_CASE("client: the game takes the pointer as the loading screen goes, without a click: no shot, no pause") {
    Setup setup;
    setup.Loaded();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    REQUIRE(LoadingShown(setup));
    // The left button goes down under the loading screen and stays down: the box's, never the game's trigger.
    const GYO::Engine::Math::Vec2 corner{20.0F, 20.0F};
    setup.Next().moves.push_back(I::CursorMoved{corner, {}});
    setup.Frame();
    I::MouseButtonInput down;
    down.button = I::MouseButton::Left;
    down.state = I::ButtonState::Pressed;
    down.position = corner;
    setup.Next().buttons.push_back(down);
    setup.Frame();
    // The loading screen's frames: the pointer is not the game's.
    bool heldWhileLoading = false;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] {
                        heldWhileLoading = heldWhileLoading || PC::StatusOf(setup.Client()).captured;
                        return !LoadingShown(setup);
                    }, 2000),
                    "the loading screen went");
    CHECK_FALSE_MESSAGE(heldWhileLoading, "[pvp-enter-takes] the loading screen keeps the pointer");
    // The first frame that starts without the box takes it, as 続ける does; no click.
    setup.Frame();
    REQUIRE_MESSAGE(PC::StatusOf(setup.Client()).captured, "[pvp-enter-takes] the game has the pointer once the loading screen is gone");
    CHECK_MESSAGE(setup.Client().Resource<W::WindowRequest>()->cursorGrab == W::CursorGrab::Locked, "[pvp-enter-locks]");
    CHECK_FALSE_MESSAGE(setup.Client().Resource<W::WindowRequest>()->cursorVisible, "[pvp-enter-locks]");
    // Taking the pointer is no shot (the button still down) and no pause.
    setup.Frames(40);
    CHECK_MESSAGE(GameWorld(*setup.match).Get<PW::PlayerCombat>(own)->shots == 0, "[pvp-enter-no-shot]");
    CHECK_MESSAGE(setup.Root() == 0, "[pvp-enter-no-pause] no box over the game");
    CHECK(PC::StatusOf(setup.Client()).captured);
}

TEST_CASE("client: a window without the focus when the loading screen goes takes the pointer when it gets the focus; no shot, no pause") {
    Setup setup;
    setup.Loaded();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    // Another window is in front (a second Client on the same machine).
    auto* window = setup.Client().ResourceMut<W::WindowState>();
    window->known = true;
    window->physicalSize = {1280, 720};
    window->focused = false;
    REQUIRE(FramesUntil(setup, [&] { return !LoadingShown(setup); }, 2000));
    setup.Frames(5);
    CHECK_FALSE_MESSAGE(PC::StatusOf(setup.Client()).captured, "[pvp-enter-unfocused-waits] a window without the focus holds no pointer");
    CHECK_MESSAGE(setup.Root() == 0, "[pvp-enter-unfocused-waits] no pause");
    // Without the pointer the HUD asks for nothing (no hint to click).
    CHECK_MESSAGE(PC::StatusOf(setup.Client()).hudStatus.empty(), "[pvp-enter-no-hint] " << PC::StatusOf(setup.Client()).hudStatus);
    // The window comes to the front: the game takes the pointer, no click needed (the platform keeps the click that
    // brings a window to the front).
    setup.Client().ResourceMut<W::WindowState>()->focused = true;
    setup.Frame();
    CHECK_MESSAGE(PC::StatusOf(setup.Client()).captured, "[pvp-enter-focus-takes]");
    setup.Frames(40);
    CHECK_MESSAGE(GameWorld(*setup.match).Get<PW::PlayerCombat>(own)->shots == 0, "[pvp-enter-focus-takes] no shot");
    CHECK_MESSAGE(setup.Root() == 0, "[pvp-enter-focus-takes] no pause");
}

TEST_CASE("client: Esc or the focus lost in the frame the game is entered: the pause, and it stays; the pointer the player's") {
    for (const bool escape : {true, false}) {
        CAPTURE(escape);
        Setup setup;
        setup.Loaded();
        // The frame the loading screen asks for the game (ready and started): the next one enters it.
        REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).ready && PC::StatusOf(setup.Client()).started; }, 2000));
        REQUIRE(LoadingShown(setup));
        if (escape) {
            setup.Next().keys.push_back(Key(I::KeyCode::Escape));
        } else {
            auto* window = setup.Client().ResourceMut<W::WindowState>();
            window->known = true;
            window->physicalSize = {1280, 720};
            window->focused = false;
        }
        setup.Frame();
        REQUIRE_FALSE_MESSAGE(LoadingShown(setup), "the game page was entered in this frame");
        if (escape) setup.Next().keys.push_back(Key(I::KeyCode::Escape, I::ButtonState::Released));
        // Once the pause is up it stays, and the pointer stays the player's.
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400), "[pvp-enter-pause-stays] the pause came");
        setup.Client().ResourceMut<W::WindowState>()->focused = true;  // back in front, under the pause
        bool left = false;
        bool taken = false;
        for (int i = 0; i < 30; ++i) {
            setup.Frame();
            left = left || !CanvasShown(setup, "pause");
            taken = taken || PC::StatusOf(setup.Client()).captured;
        }
        CHECK_FALSE_MESSAGE(left, "[pvp-enter-pause-stays] the pause went away");
        CHECK_FALSE_MESSAGE(taken, "[pvp-enter-pause-stays] the game took the pointer under the pause");
    }
}

namespace {

// The engine's performance overlay's root in the Frame World (marked PerformanceOverlayRoot), or null.
const GYO::Engine::Ui::UiRoot* OverlayRootOf(Setup& setup, const GYO::Engine::Ui::UiRootState** state) {
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* root = setup.Client().Get<GYO::Engine::Ui::UiRoot>(id);
        if (root == nullptr || setup.Client().Get<PO::PerformanceOverlayRoot>(id) == nullptr) continue;
        *state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(id);
        return root;
    }
    return nullptr;
}

// The settings page from the menu's 設定 (its third button).
void OpenMenuSettings(Setup& setup) {
    setup.Load();
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "settings"); }, 400), "[pvp-settings-shown] the menu's 設定");
}
// The pause, by the window's focus lost and back; then the settings page from its 設定.
void OpenPause(Setup& setup) {
    auto* window = setup.Client().ResourceMut<W::WindowState>();
    window->known = true;
    window->physicalSize = {1280, 720};
    window->focused = false;
    setup.Frames(2);
    setup.Client().ResourceMut<W::WindowState>()->focused = true;
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
}
void OpenPauseSettings(Setup& setup) {
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
    ClickAt(setup, ElementCentre(setup, "settings"));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "settings"); }, 400), "[pvp-settings-from-pause] the pause's 設定");
}
// 適用, by the pointer.
void ApplySettings(Setup& setup) {
    ClickAt(setup, ElementCentre(setup, "apply"));
    setup.Frames(2);
}
// The settings page's 操作 tab.
void ControlsTab(Setup& setup) {
    ClickAt(setup, ElementCentre(setup, "tab_controls"));
    setup.Frames(1);
    REQUIRE(setup.Binding("tab") == "controls");
}
// Defined with the inventory's page.
GYO::Engine::Math::Rect PixelsOf(Setup& setup, std::string_view id, std::optional<std::size_t> row);
// The element with the focus (empty: none).
std::string FocusedElement(Setup& setup) {
    const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
    if (state == nullptr || !state->focused) return {};
    for (const auto& [id, node] : state->nodes) {
        if (node == *state->focused) return id;
    }
    return {};
}

} // namespace

TEST_CASE("client: the pause's settings: the performance overlay shown or hidden once applied, and saved") {
    TempDirectory directory;
    const std::string path = directory.Utf8() + "/settings.json";
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [&path](PC::ClientStart& start) { start.settingsPath = path; });
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).started && PC::StatusOf(setup.Client()).ready; }));
    setup.Frames(3);
    CHECK_MESSAGE(!setup.Client().Resource<PO::PerformanceOverlayConfig>()->visible, "[pvp-overlay-default-hidden] the settings' default");
    const GYO::Engine::Ui::UiRootState* state = nullptr;
    CHECK_MESSAGE(OverlayRootOf(setup, &state) == nullptr, "[pvp-overlay-default-hidden] no overlay root");
    OpenPause(setup);
    OpenPauseSettings(setup);
    ControlsTab(setup);
    CHECK((setup.Binding("name_3") == "パフォーマンス表示" && setup.Binding("value_3") == "オフ"));
    ClickAt(setup, ElementCentre(setup, "row_3"));
    CHECK_MESSAGE(setup.Binding("value_3") == "オン", "[pvp-pause-overlay-label] " << setup.Binding("value_3"));
    ApplySettings(setup);
    CHECK_MESSAGE(setup.Client().Resource<PC::ClientSettings>()->performanceOverlay, "[pvp-pause-overlay] the settings in force change");
    CHECK_MESSAGE(setup.Client().Resource<PO::PerformanceOverlayConfig>()->visible, "[pvp-pause-overlay-shown] the overlay is shown");
    CHECK_MESSAGE(CanvasShown(setup, "settings"), "[pvp-pause-overlay-stays] the page stays");
    const PC::LoadedSettings saved = PC::LoadSettings(path);
    CHECK_MESSAGE((saved.problem.empty() && saved.settings.performanceOverlay), "[pvp-pause-overlay-saved] " << saved.problem);
    // Its root shows the numbers in the game's font.
    REQUIRE_MESSAGE(FramesUntil(setup, [&] {
        const GYO::Engine::Ui::UiRootState* now = nullptr;
        const auto* root = OverlayRootOf(setup, &now);
        return root != nullptr && now != nullptr && now->shown;
    }, 400), "[pvp-overlay-root] the Frame World has the overlay's root");
    const GYO::Engine::Ui::UiRoot* overlay = OverlayRootOf(setup, &state);
    CHECK_MESSAGE(!overlay->acceptsInput, "[pvp-overlay-no-input]");
    CHECK_MESSAGE(!state->failure, "[pvp-overlay-laid-out] " << (state->failure ? state->failure->message : std::string()));
    ClickAt(setup, ElementCentre(setup, "row_3"));
    ApplySettings(setup);
    CHECK_MESSAGE(!setup.Client().Resource<PO::PerformanceOverlayConfig>()->visible, "[pvp-pause-overlay-hidden] hidden again");
    CHECK_MESSAGE(OverlayRootOf(setup, &state) == nullptr, "[pvp-pause-overlay-hidden] no overlay root");
    CHECK(!PC::LoadSettings(path).settings.performanceOverlay);
}

TEST_CASE("client: without its own player from the Match the loading screen does not end") {
    Setup setup;
    setup.holdMatch = true;  // nothing comes from the Match
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).progress >= 0.85; }));
    setup.Frames(20);
    CHECK_MESSAGE(!PC::StatusOf(setup.Client()).ready, "[pvp-loading-needs-player] the assets are done, the own player is not there");
}

namespace {

// The ResizeWindow and SetWindowMode Messages the Frame World sent (read where sdl_window would apply them).
std::vector<GYO::Engine::Math::Vec2i> resized;
std::vector<W::WindowMode> modes;
K::SystemResult KeepResizes(K::MessageReader<W::ResizeWindow> sent, K::MessageReader<W::SetWindowMode> mode) {
    for (const W::ResizeWindow* resize : sent.Read()) resized.push_back(resize->size);
    for (const W::SetWindowMode* set : mode.Read()) modes.push_back(set->mode);
    return {};
}

} // namespace

TEST_CASE("client: settings: the sizes offered in turn, applied to the window and saved; the next start reads them") {
    std::string error;
    PC::ClientSettings chosen{{1920, 1080}, W::WindowMode::BorderlessFullscreen, false};
    chosen.performanceOverlay = true;
    const auto decoded = PC::DecodeSettings(PC::EncodeSettings(chosen), error);
    REQUIRE_MESSAGE(decoded.has_value(), error);
    CHECK_MESSAGE(*decoded == chosen, "[pvp-settings-roundtrip]");
    const auto old = PC::DecodeSettings("{\"version\":1,\"resolution\":[1280,720],\"windowMode\":\"windowed\",\"vsync\":true}", error);
    REQUIRE_MESSAGE(old.has_value(), error);
    CHECK_MESSAGE(!old->performanceOverlay, "[pvp-settings-overlay-old] a file without it: hidden");
    CHECK_FALSE_MESSAGE(
        PC::DecodeSettings("{\"version\":1,\"resolution\":[1280,720],\"windowMode\":\"windowed\",\"vsync\":true,\"performanceOverlay\":1}", error)
            .has_value(),
        "[pvp-settings-overlay-type] not a boolean: not read");
    CHECK_FALSE_MESSAGE(PC::DecodeSettings("{\"version\":1,\"resolution\":[1000,700],\"windowMode\":\"windowed\",\"vsync\":true}", error).has_value(),
                        "[pvp-settings-fixed-sizes] a size not offered is not read");
    CHECK_FALSE(PC::DecodeSettings("{\"version\":2,\"resolution\":[1280,720],\"windowMode\":\"windowed\",\"vsync\":true}", error).has_value());
    CHECK(PC::NextResolution({2560, 1440}) == GYO::Engine::Math::Vec2i{1280, 720});
    TempDirectory directory;
    const std::string path = directory.Utf8() + "/settings.json";
    REQUIRE(static_cast<bool>(PC::WriteLocalText(path, "not json")));
    const PC::LoadedSettings bad = PC::LoadSettings(path);
    CHECK_MESSAGE((bad.settings == PC::ClientSettings{} && !bad.problem.empty()), "[pvp-settings-bad-file] the defaults, and why");

    // The menu's settings: next size twice, borderless, VSync off, the performance overlay shown, apply.
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    PC::ClientStart* start = setup.client->Buffer().Find<PC::ClientStart>();
    REQUIRE(start != nullptr);
    resized.clear();
    modes.clear();
    // (the Setup has no settings file: the test's directory is given here, as the program gives its own)
    setup.Client().ResourceMut<PC::ScreenRequest>()->next = PC::ScreenChange{};
    start->settingsPath = path;
    setup.Frame();
    // Inserted into the menu's Frame World (a replacement resets what was inserted).
    REQUIRE(static_cast<bool>(setup.client->InsertSystems("Frame", "test", [](K::Registrar& r) {
        K::SystemOptions keep;
        keep.name = "test.KeepResizes";
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::last);
        keep.mounts.push_back(std::move(mount));
        r.AddSystem<&KeepResizes>(std::move(keep));
    })));
    OpenMenuSettings(setup);
    TabTo(setup, "row_1");
    CHECK((setup.Binding("name_1") == "解像度" && setup.Binding("value_1") == "1280 × 720"));
    setup.Press(I::KeyCode::Enter);
    setup.Press(I::KeyCode::Enter);  // 1600, then 1920
    CHECK(setup.Binding("value_1") == "1920 × 1080");
    TabTo(setup, "row_0");
    setup.Press(I::KeyCode::Enter);  // borderless
    CHECK_MESSAGE(setup.Binding("value_1") == "1920 × 1080（ウィンドウ時）", "fullscreen has the screen's size: " << setup.Binding("value_1"));
    TabTo(setup, "row_3");
    setup.Press(I::KeyCode::Enter);  // VSync off
    ControlsTab(setup);
    TabTo(setup, "row_3");
    CHECK((setup.Binding("name_3") == "パフォーマンス表示" && setup.Binding("value_3") == "オフ"));
    setup.Press(I::KeyCode::Enter);  // the performance overlay shown, not applied yet
    CHECK(setup.Binding("value_3") == "オン");
    CHECK_MESSAGE(!setup.Client().Resource<PO::PerformanceOverlayConfig>()->visible, "[pvp-settings-overlay-not-applied]");
    TabTo(setup, "apply");
    setup.Press(I::KeyCode::Enter);  // apply
    setup.Frames(1);
    REQUIRE_MESSAGE(resized.size() == 1, "[pvp-settings-resize] the window is asked for the new size once");
    CHECK(resized.front() == GYO::Engine::Math::Vec2i{1920, 1080});
    REQUIRE_MESSAGE(modes.size() == 1, "[pvp-settings-mode] the window is asked for the mode");
    CHECK(modes.front() == W::WindowMode::BorderlessFullscreen);
    setup.Frames(1);  // the Render World's Extract copies VSync
    CHECK_MESSAGE(setup.client->World("Render").GetWorld().Resource<R::Presentation>()->presentMode == R::PresentMode::AutoNoVsync,
                  "[pvp-settings-vsync] VSync off reaches render's Presentation");
    CHECK_MESSAGE(setup.Client().Resource<PO::PerformanceOverlayConfig>()->visible, "[pvp-settings-overlay] applied: the overlay is shown");
    CHECK_MESSAGE(setup.Binding("settings_status").find("保存しました") != std::string::npos, setup.Binding("settings_status"));
    const PC::LoadedSettings saved = PC::LoadSettings(path);
    CHECK_MESSAGE((saved.problem.empty() && saved.settings == chosen), "[pvp-settings-saved] " << saved.problem);
    // Carried to the next screen: the lobby and back keep them.
    setup.Client().ResourceMut<PC::ScreenRequest>()->next = PC::ScreenChange{.screen = PC::Screen::Lobby};
    setup.Frame();
    CHECK_MESSAGE(*setup.Client().Resource<PC::ClientSettings>() == chosen, "[pvp-settings-carried]");
    CHECK_MESSAGE(setup.Client().Resource<PO::PerformanceOverlayConfig>()->visible, "[pvp-settings-overlay-carried] the next screen shows it too");
}

TEST_CASE("client: settings: the start's settings are the first screen's; what is not applied is dropped when the page is left") {
    PC::ClientSettings saved{{2560, 1440}, W::WindowMode::Windowed, false};
    Setup setup(1, 4, 0, PC::ScreenChange{}, {}, std::nullopt, {}, 0, [&saved](PC::ClientStart& start) { start.settings = saved; });
    setup.Frames(2);
    CHECK_MESSAGE(*setup.Client().Resource<PC::ClientSettings>() == saved, "[pvp-settings-start] the settings the program read");
    CHECK_MESSAGE(setup.client->World("Render").GetWorld().Resource<R::Presentation>()->presentMode == R::PresentMode::AutoNoVsync,
                  "[pvp-settings-start-vsync] ... their VSync from the first frames");
    OpenMenuSettings(setup);
    TabTo(setup, "row_1");
    CHECK(setup.Binding("value_1") == "2560 × 1440");
    setup.Press(I::KeyCode::Enter);  // 1280 (round), not applied
    CHECK(setup.Binding("value_1") == "1280 × 720");
    TabTo(setup, "settings_back");
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "menu"); }, 400), "[pvp-settings-back-menu] キャンセル: the menu");
    OpenMenuSettings(setup);
    CHECK_MESSAGE(setup.Binding("value_1") == "2560 × 1440", "[pvp-settings-dropped] " << setup.Binding("value_1"));
}

TEST_CASE("client: settings: the mouse sensitivity is saved, a file without it reads 1, and the page's slider changes it when applied") {
    std::string error;
    PC::ClientSettings chosen;
    chosen.mouseSensitivity = 0.55;
    const auto decoded = PC::DecodeSettings(PC::EncodeSettings(chosen), error);
    REQUIRE_MESSAGE(decoded.has_value(), error);
    CHECK_MESSAGE(*decoded == chosen, "[pvp-settings-sensitivity-roundtrip] " << PC::EncodeSettings(chosen));
    // A file of an earlier Client (12-14's form): the sensitivity it played with, the rest as written.
    const auto old = PC::DecodeSettings(
        "{\"version\":1,\"resolution\":[1600,900],\"windowMode\":\"windowed\",\"vsync\":false,\"name\":\"kuro\",\"performanceOverlay\":true}", error);
    REQUIRE_MESSAGE(old.has_value(), error);
    CHECK_MESSAGE(old->mouseSensitivity == 1.0, "[pvp-settings-sensitivity-old] a file without it: 1");
    CHECK_MESSAGE((old->resolution == GYO::Engine::Math::Vec2i{1600, 900} && !old->vsync && old->name == "kuro" && old->performanceOverlay),
                  "[pvp-settings-sensitivity-old-rest] the rest is read as written");
    // Any positive number is the player's (the page offers a range; a file written by hand may go past it).
    const auto beyond = PC::DecodeSettings(
        "{\"version\":1,\"resolution\":[1280,720],\"windowMode\":\"windowed\",\"vsync\":true,\"mouseSensitivity\":7.5}", error);
    REQUIRE_MESSAGE(beyond.has_value(), error);
    CHECK_MESSAGE(beyond->mouseSensitivity == 7.5, "[pvp-settings-sensitivity-beyond]");
    // 1e39 and 1e-50 are positive doubles, but no turn as the controls take them (a float: infinite, 0).
    for (const std::string_view bad : {"0", "-1", "1e39", "1e-50", "\"fast\"", "true"}) {
        CAPTURE(bad);
        CHECK_FALSE_MESSAGE(PC::DecodeSettings("{\"version\":1,\"resolution\":[1280,720],\"windowMode\":\"windowed\",\"vsync\":true,\"mouseSensitivity\":" +
                                                   std::string(bad) + "}",
                                               error)
                                .has_value(),
                            "[pvp-settings-sensitivity-bad] not a positive number: not read");
    }

    // The page's slider: the arrow keys move it by its step; it is in force once applied, and saved.
    TempDirectory directory;
    const std::string path = directory.Utf8() + "/settings.json";
    Setup setup(1, 4, 0, PC::ScreenChange{}, {}, std::nullopt, {}, 0, [&path](PC::ClientStart& start) { start.settingsPath = path; });
    OpenMenuSettings(setup);
    ControlsTab(setup);
    CHECK(setup.Binding("name_0") == "マウス感度");
    CHECK_MESSAGE(setup.Binding("value_0") == "1.00", "[pvp-settings-sensitivity-shown] " << setup.Binding("value_0"));
    setup.Press(I::KeyCode::ArrowLeft);
    setup.Press(I::KeyCode::ArrowLeft);
    CHECK_MESSAGE(setup.Binding("value_0") == "0.90", "[pvp-settings-sensitivity-keys] " << setup.Binding("value_0"));
    // The pointer on the slider's middle: the middle of its range, on the setting's step; the slider has the focus then,
    // and an arrow key is one step of the setting, not world_ui's of the slider as well.
    ClickAt(setup, ElementCentre(setup, "slider_0"));
    CHECK_MESSAGE(setup.Binding("value_0") == "1.55", "[pvp-settings-sensitivity-slider] " << setup.Binding("value_0"));
    CHECK(FocusedElement(setup) == "slider_0");
    setup.Press(I::KeyCode::ArrowRight);
    CHECK_MESSAGE(setup.Binding("value_0") == "1.60", "[pvp-settings-slider-key] " << setup.Binding("value_0"));
    TabTo(setup, "row_0");
    setup.Press(I::KeyCode::Enter);
    CHECK_MESSAGE(setup.Binding("value_0") == "1.60", "[pvp-settings-slider-enter] Enter changes nothing on a slider: " << setup.Binding("value_0"));
    CHECK_MESSAGE(setup.Client().Resource<PC::ClientSettings>()->mouseSensitivity == 1.0, "[pvp-settings-sensitivity-not-applied]");
    TabTo(setup, "apply");
    setup.Press(I::KeyCode::Enter);  // apply
    setup.Frames(1);
    CHECK_MESSAGE(setup.Client().Resource<PC::ClientSettings>()->mouseSensitivity == doctest::Approx(1.6),
                  "[pvp-settings-sensitivity-applied] " << setup.Binding("settings_status"));
    const PC::LoadedSettings saved = PC::LoadSettings(path);
    CHECK_MESSAGE((saved.problem.empty() && saved.settings.mouseSensitivity == doctest::Approx(1.6)), "[pvp-settings-sensitivity-saved] " << saved.problem);
}

TEST_CASE("client: settings: the mouse sensitivity in force turns the view: half of it, half the turn at the Match") {
    PC::ClientSettings settings;
    settings.mouseSensitivity = 0.5;
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [&settings](PC::ClientStart& start) { start.settings = settings; });
    setup.Shown();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    const float before = GameWorld(*setup.match).Get<PW::PlayerBody>(own)->yaw;
    setup.Next().motions.push_back(I::MouseMotion{{200.0F, 0.0F}, {}});
    setup.Frames(20);
    CHECK_MESSAGE(GameWorld(*setup.match).Get<PW::PlayerBody>(own)->yaw ==
                      doctest::Approx(GYO::Engine::Math::WrapRadians(before + 200.0F * object_fps_pvp::present::MouseRadiansPerCount * 0.5F)),
                  "[pvp-settings-sensitivity-turn]");
}

TEST_CASE("client: settings: the scale and the inversion of the turn up and down are in force on it alone") {
    PC::ClientSettings settings;
    settings.mouseVerticalScale = 0.5;
    settings.mouseInvertY = true;
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [&settings](PC::ClientStart& start) { start.settings = settings; });
    setup.Shown();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    const PW::PlayerBody before = *GameWorld(*setup.match).Get<PW::PlayerBody>(own);
    setup.Next().motions.push_back(I::MouseMotion{{200.0F, 100.0F}, {}});
    setup.Frames(20);
    const PW::PlayerBody after = *GameWorld(*setup.match).Get<PW::PlayerBody>(own);
    CHECK_MESSAGE(after.pitch == doctest::Approx(before.pitch - 100.0F * object_fps_pvp::present::MouseRadiansPerCount * 0.5F),
                  "[pvp-settings-vertical-turn] " << after.pitch);
    CHECK_MESSAGE(after.yaw == doctest::Approx(GYO::Engine::Math::WrapRadians(before.yaw + 200.0F * object_fps_pvp::present::MouseRadiansPerCount)),
                  "[pvp-settings-vertical-only] " << after.yaw);
}

TEST_CASE("client: settings: the picture, the volume and the turn up and down are saved; a file without them reads as before, a bad one is not read") {
    std::string error;
    PC::ClientSettings chosen;
    chosen.mouseVerticalScale = 1.35;
    chosen.mouseInvertY = true;
    chosen.antiAliasing = 4;
    chosen.brightness = 0.75;
    chosen.masterVolume = 0.0;
    const auto decoded = PC::DecodeSettings(PC::EncodeSettings(chosen), error);
    REQUIRE_MESSAGE(decoded.has_value(), error);
    CHECK_MESSAGE(*decoded == chosen, "[pvp-settings-items-roundtrip] " << PC::EncodeSettings(chosen));
    const std::string old = "{\"version\":1,\"resolution\":[1280,720],\"windowMode\":\"windowed\",\"vsync\":true";
    const auto without = PC::DecodeSettings(old + "}", error);
    REQUIRE_MESSAGE(without.has_value(), error);
    CHECK_MESSAGE((without->mouseVerticalScale == 1.0 && !without->mouseInvertY && without->antiAliasing == 1 && without->brightness == 1.0 &&
                   without->masterVolume == 1.0),
                  "[pvp-settings-items-old] as an earlier Client played");
    for (const std::string_view bad :
         {"\"mouseVerticalScale\":0", "\"mouseVerticalScale\":-1", "\"mouseInvertY\":1", "\"antiAliasing\":3", "\"antiAliasing\":8", "\"antiAliasing\":4294967298", "\"brightness\":0",
          "\"brightness\":1e39", "\"masterVolume\":-0.1", "\"masterVolume\":1.5", "\"masterVolume\":true"}) {
        CAPTURE(bad);
        CHECK_FALSE_MESSAGE(PC::DecodeSettings(old + "," + std::string(bad) + "}", error).has_value(), "[pvp-settings-items-bad]");
    }
}

namespace {

// The loudest sample the mixer renders of a sound of 10'000, played now by a submitter of the test's (one for the whole
// test: a mixer does not take a submitter's place back).
int Loudness(GYO::Engine::Audio::Mixer& mixer, GYO::Engine::Audio::Submitter& submitter) {
    namespace AU = GYO::Engine::Audio;
    auto clip = AU::Clip::Make(std::vector<std::int16_t>(4800U, 10'000), 1, AU::kSampleRate);
    REQUIRE(static_cast<bool>(clip));
    // Left at its default time: it starts with the block (Mixer.hpp, PlayRequest::at).
    REQUIRE(static_cast<bool>(submitter.Play(AU::PlayRequest{.clip = *clip})));
    std::vector<std::int16_t> heard(2U * 4800U);
    mixer.Render(GYO::Engine::Base::Span<std::int16_t>(heard.data(), heard.size()), GYO::Engine::Time::MonotonicClock::now());
    return *std::max_element(heard.begin(), heard.end());
}

} // namespace

TEST_CASE("client: settings: the volume is in force from the start, by the page once applied, and on the next screen") {
    PC::ClientSettings settings;
    settings.masterVolume = 0.5;
    Setup setup(1, 4, 0, PC::ScreenChange{}, {}, std::nullopt, {}, 0, [&settings](PC::ClientStart& start) { start.settings = settings; });
    auto* mixer = setup.client->Buffer().Find<GYO::Engine::Audio::Mixer>();
    REQUIRE(mixer != nullptr);
    auto submitter = mixer->CreateSubmitter();
    REQUIRE(static_cast<bool>(submitter));
    setup.Frames(2);
    CHECK_MESSAGE(Loudness(*mixer, *submitter) == doctest::Approx(5'000).epsilon(0.01), "[pvp-settings-volume-start]");
    OpenMenuSettings(setup);
    TapE(setup);  // サウンド
    CHECK((setup.Binding("name_0") == "全体の音量" && setup.Binding("value_0") == "50%"));
    for (int i = 0; i < 11; ++i) setup.Press(I::KeyCode::ArrowLeft);
    CHECK_MESSAGE(setup.Binding("value_0") == "0%", "[pvp-settings-volume-end] " << setup.Binding("value_0"));
    CHECK_MESSAGE(Loudness(*mixer, *submitter) == doctest::Approx(5'000).epsilon(0.01), "[pvp-settings-volume-not-applied]");
    ApplySettings(setup);
    CHECK_MESSAGE(Loudness(*mixer, *submitter) == 0, "[pvp-settings-volume-silent]");
    // The mixer is the Product's: set to something else here, so that what is heard is what the next screen gives it.
    mixer->SetMasterGain(1.0F);
    setup.Client().ResourceMut<PC::ScreenRequest>()->next = PC::ScreenChange{.screen = PC::Screen::Lobby};
    setup.Frames(2);
    CHECK_MESSAGE(Loudness(*mixer, *submitter) == 0, "[pvp-settings-volume-carried]");
}

TEST_CASE("client: settings: the volume at its default leaves a sound as it is") {
    Setup setup(1, 4, 0, PC::ScreenChange{});
    auto* mixer = setup.client->Buffer().Find<GYO::Engine::Audio::Mixer>();
    REQUIRE(mixer != nullptr);
    auto submitter = mixer->CreateSubmitter();
    REQUIRE(static_cast<bool>(submitter));
    setup.Frames(2);
    CHECK_MESSAGE(Loudness(*mixer, *submitter) == 10'000, "[pvp-settings-volume-full]");
}

TEST_CASE("client: settings: the anti-aliasing and the brightness applied in the menu are on the cameras of the game entered next") {
    Setup setup(1, 4, 0, PC::ScreenChange{});
    OpenMenuSettings(setup);
    ClickAt(setup, ElementCentre(setup, "next_2"));
    TabTo(setup, "row_4");
    setup.Press(I::KeyCode::ArrowRight);
    CHECK((setup.Binding("value_2") == "2x" && setup.Binding("value_4") == "105%"));
    ApplySettings(setup);
    setup.Client().ResourceMut<PC::ScreenRequest>()->next =
        PC::ScreenChange{.screen = PC::Screen::SoloGame, .arena = "pvp_training_v1", .stage = "field", .carried = EnteringSave().carried};
    setup.Frames(3);
    REQUIRE(setup.Screen().screen == PC::Screen::SoloGame);
    int cameras = 0;
    for (const K::EntityId id : setup.Client().Entities()) {
        if (setup.Client().Get<GYO::Engine::Camera::Camera3d>(id) == nullptr) continue;
        ++cameras;
        const auto* msaa = setup.Client().Get<R::Msaa>(id);
        const auto* grading = setup.Client().Get<R::ColorGrading>(id);
        CHECK_MESSAGE((msaa != nullptr && msaa->samples == R::Msaa::Samples::Sample2), "[pvp-settings-picture-carried]");
        CHECK_MESSAGE((grading != nullptr && grading->global.exposure == doctest::Approx(std::log2(1.05))), "[pvp-settings-picture-carried]");
    }
    CHECK_MESSAGE(cameras == 5, "[pvp-settings-picture-every] the round's page's among them: " << cameras);
}

TEST_CASE("client: settings: the anti-aliasing and the brightness are on every camera of the game's world, and off it again; at the defaults on none") {
    PC::ClientSettings settings;
    settings.antiAliasing = 4;
    settings.brightness = 1.5;
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [&settings](PC::ClientStart& start) { start.settings = settings; });
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).started && PC::StatusOf(setup.Client()).ready; }));
    setup.Frames(3);
    std::vector<K::EntityId> cameras;
    for (const K::EntityId id : setup.Client().Entities()) {
        if (setup.Client().Get<GYO::Engine::Camera::Camera3d>(id) != nullptr) cameras.push_back(id);
    }
    REQUIRE_MESSAGE(cameras.size() == 5, "the world's, the held weapon's, the cutscene's, the one of the colour around it and the round's page's");
    for (const K::EntityId id : cameras) {
        CAPTURE(id);
        const auto* msaa = setup.Client().Get<R::Msaa>(id);
        CHECK_MESSAGE((msaa != nullptr && msaa->samples == R::Msaa::Samples::Sample4), "[pvp-settings-picture-samples]");
        const auto* curve = setup.Client().Get<R::Tonemapping>(id);
        const auto* grading = setup.Client().Get<R::ColorGrading>(id);
        REQUIRE_MESSAGE((setup.Client().Get<R::Hdr>(id) != nullptr && curve != nullptr && grading != nullptr), "[pvp-settings-picture-bright]");
        CHECK_MESSAGE(curve->method == R::Tonemapping::Method::Linear, "[pvp-settings-picture-curve] the colours of 100 % are the plain camera's");
        CHECK_MESSAGE(grading->global.exposure == doctest::Approx(std::log2(1.5)), "[pvp-settings-picture-bright] " << grading->global.exposure);
    }
    // Changed by the page, then back at the defaults.
    OpenPause(setup);
    OpenPauseSettings(setup);
    CHECK((setup.Binding("name_2") == "アンチエイリアス" && setup.Binding("value_2") == "4x"));
    CHECK((setup.Binding("name_4") == "明るさ" && setup.Binding("value_4") == "150%"));
    ClickAt(setup, ElementCentre(setup, "prev_2"));
    TabTo(setup, "row_4");
    setup.Press(I::KeyCode::ArrowLeft);
    CHECK((setup.Binding("value_2") == "2x" && setup.Binding("value_4") == "145%"));
    ApplySettings(setup);
    for (const K::EntityId id : cameras) {
        CAPTURE(id);
        const auto* msaa = setup.Client().Get<R::Msaa>(id);
        CHECK_MESSAGE((msaa != nullptr && msaa->samples == R::Msaa::Samples::Sample2), "[pvp-settings-picture-changed]");
        const auto* grading = setup.Client().Get<R::ColorGrading>(id);
        CHECK_MESSAGE((grading != nullptr && grading->global.exposure == doctest::Approx(std::log2(1.45))), "[pvp-settings-picture-changed]");
    }
    ClickAt(setup, ElementCentre(setup, "defaults"));
    CHECK((setup.Binding("value_2") == "オフ" && setup.Binding("value_4") == "100%"));
    ApplySettings(setup);
    for (const K::EntityId id : cameras) {
        CAPTURE(id);
        CHECK_MESSAGE((setup.Client().Get<R::Msaa>(id) == nullptr && setup.Client().Get<R::Hdr>(id) == nullptr &&
                       setup.Client().Get<R::Tonemapping>(id) == nullptr && setup.Client().Get<R::ColorGrading>(id) == nullptr),
                      "[pvp-settings-picture-plain] nothing on the camera, as without the settings");
    }
}

TEST_CASE("client: settings: the resolution is physical pixels: the window is given the logical size at its scale factor") {
    CHECK(PC::WindowSizeFor({1920, 1080}, 1.25F) == GYO::Engine::Math::Vec2i{1536, 864});
    CHECK(PC::WindowSizeFor({2560, 1440}, 2.0F) == GYO::Engine::Math::Vec2i{1280, 720});
    CHECK(PC::WindowSizeFor({1280, 720}, 0.0F) == GYO::Engine::Math::Vec2i{1280, 720});
    PC::ClientSettings saved{{1920, 1080}, W::WindowMode::Windowed, true};
    Setup setup(1, 4, 0, PC::ScreenChange{}, {}, std::nullopt, {}, 0, [&saved](PC::ClientStart& start) { start.settings = saved; });
    REQUIRE(static_cast<bool>(setup.client->InsertSystems("Frame", "test", [](K::Registrar& r) {
        K::SystemOptions keep;
        keep.name = "test.KeepResizes";
        K::Mount mount;
        mount.schedule = std::string(O::DefaultSchedules::frame);
        mount.stage = std::string(O::DefaultSchedules::last);
        keep.mounts.push_back(std::move(mount));
        r.AddSystem<&KeepResizes>(std::move(keep));
    })));
    resized.clear();
    setup.Frames(3);
    CHECK_MESSAGE(resized.empty(), "a window at scale 1 is left as it opened");
    // The window says it is at 125 % (Windows' display scale): it is asked for the logical size of 1920 × 1080 pixels.
    auto* window = setup.Client().ResourceMut<W::WindowState>();
    window->known = true;
    window->scaleFactor = 1.25F;
    window->physicalSize = {1920, 1080};
    window->focused = true;
    // (the Setup's pointer, at the middle of a 1280 x 720 window, would rest on another button of this larger one)
    setup.Next().moves.push_back(I::CursorMoved{{1.0F, 1.0F}, {}});
    setup.Frames(2);
    REQUIRE_MESSAGE(resized.size() == 1, "[pvp-settings-physical] once, when the scale is said");
    CHECK_MESSAGE((resized.front() == GYO::Engine::Math::Vec2i{1536, 864}), "[pvp-settings-physical] " << resized.front().x);
    // Applied from the settings page: at the same scale.
    OpenMenuSettings(setup);
    TabTo(setup, "apply");
    resized.clear();
    setup.Press(I::KeyCode::Enter);
    setup.Frames(1);
    REQUIRE_MESSAGE(resized.size() == 1, setup.Binding("settings_status"));
    CHECK_MESSAGE((resized.front() == GYO::Engine::Math::Vec2i{1536, 864}), "[pvp-settings-apply-physical] " << resized.front().x);
    // The window goes to a screen at 200 %: asked again, for that scale.
    resized.clear();
    setup.Client().ResourceMut<W::WindowState>()->scaleFactor = 2.0F;
    setup.Frames(2);
    REQUIRE_MESSAGE(resized.size() == 1, "[pvp-settings-rescaled] once more, at the new scale");
    CHECK_MESSAGE((resized.front() == GYO::Engine::Math::Vec2i{960, 540}), "[pvp-settings-rescaled] " << resized.front().x);
}

TEST_CASE("client: single player: the room is the multiplayer's: the map chosen there is played, any installed one; the rules are survival, fixed") {
    TempDirectory directory;
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    setup.Load();
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
    setup.Load();
    CHECK_MESSAGE(setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root())->canvas == "solo_room", "[pvp-solo-room-shared]");
    // The solo team rule (team_rules/: the one the single player plays), by its name; no button changes it.
    CHECK_MESSAGE(setup.Binding("team_rules") == "ルール: 生存", "[pvp-solo-team-rules] " << setup.Binding("team_rules"));
    const auto& arenas = ShippedContent()->arenas;
    REQUIRE(arenas.size() >= 2);
    CHECK_MESSAGE(setup.Binding("map") == "セーフハウス", "[pvp-default-map] the single player's: " << setup.Binding("map"));
    // The map's ▶ (the second button), then the start (the first: the focus goes round ◀ and 戻る). Played on the second
    // arena: the first is what a game given no map plays.
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    CHECK_MESSAGE(setup.Binding("map") == MapLabel(arenas[0].id), "[pvp-solo-map-next] " << setup.Binding("map"));
    setup.Press(I::KeyCode::Enter);
    CHECK_MESSAGE(setup.Binding("map") == MapLabel(arenas[1].id), "[pvp-solo-map-next] " << setup.Binding("map"));
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::SoloGame, "[pvp-solo-start] " << setup.Binding("status"));
    CHECK_MESSAGE(setup.Screen().arena == arenas[1].id, "[pvp-solo-map] " << setup.Screen().arena);
    CHECK_MESSAGE(setup.Solo().Resource<PW::ActiveRules>()->teamRulesId == "survival", "[pvp-solo-team-rules] the survival is played");
    CHECK_MESSAGE(setup.Solo().Resource<PW::GameRules>()->arena.id == arenas[1].id, "[pvp-solo-map-played]");
    // 中止 on the loading screen (its focused button): back to the room, on the same map.
    for (int i = 0; i < 400; ++i) {
        const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
        if (state != nullptr && state->shown) break;
        setup.Frames(1);
    }
    REQUIRE(setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root())->canvas == "loading");
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::SoloRoom; }), "[pvp-solo-abort]");
    setup.Load();
    CHECK_MESSAGE(setup.Binding("map") == MapLabel(arenas[1].id), "[pvp-solo-map-kept] " << setup.Binding("map"));
}

TEST_CASE("client: single player: the rules are the solo team rule, wherever team_rules.json lists it") {
    // A team rule before survival that is not the single player's (map-is-map declaration 2.3: solo, not the first).
    const auto content = WithCoop(*ShippedContent(), true);
    REQUIRE(content->rules.solo == 1);
    TempDirectory directory;
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, content);
    setup.Load();
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
    setup.Load();
    CHECK_MESSAGE(setup.Binding("team_rules") == "ルール: 生存", "[pvp-solo-team-rules] " << setup.Binding("team_rules"));
    setup.Press(I::KeyCode::Enter);  // 開始 (the focused button)
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::SoloGame, setup.Binding("status"));
    CHECK_MESSAGE(setup.Solo().Resource<PW::ActiveRules>()->teamRulesId == "survival", "[pvp-solo-team-rules] the solo team rule is played");
}

TEST_CASE("client: expeditions: the single player's room lists the expeditions by name; the start plays the first leg; back on the same one") {
    TempDirectory directory;
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, TwoExpeditions());
    setup.Load();
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
    setup.Load();
    CHECK_MESSAGE(setup.Binding("map") == "旅", "[pvp-exp-name] " << setup.Binding("map"));
    CHECK_MESSAGE(setup.Binding("aim") == "制限時間なし", "[pvp-room-aim] " << setup.Binding("aim"));
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    CHECK_MESSAGE(setup.Binding("map") == "固定", "[pvp-exp-name] " << setup.Binding("map"));
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::SoloGame, setup.Binding("status"));
    // The first leg: the training.
    CHECK_MESSAGE(setup.Screen().arena == "pvp_training_v1", "[pvp-exp-solo-leg] " << setup.Screen().arena);
    CHECK_MESSAGE(setup.Screen().expedition == "fixed", "[pvp-exp-solo-leg] " << setup.Screen().expedition);
    CHECK_MESSAGE(setup.Solo().Resource<PW::GameRules>()->arena.id == "pvp_training_v1", "[pvp-exp-solo-leg]");
    // 中止 on the loading screen: back to the room, on the same expedition.
    for (int i = 0; i < 400; ++i) {
        const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
        if (state != nullptr && state->shown) break;
        setup.Frames(1);
    }
    REQUIRE(setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root())->canvas == "loading");
    setup.Press(I::KeyCode::Enter);
    REQUIRE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::SoloRoom; }));
    setup.Load();
    CHECK_MESSAGE(setup.Binding("map") == "固定", "[pvp-exp-solo-back] " << setup.Binding("map"));
}

namespace {

// The labels over the heads (overhead-ui declaration, section 5 C1-C3): the name and the bar pieces of a thing's label.
struct LabelParts final {
    K::EntityId name = 0;
    K::EntityId bar = 0;
};
LabelParts PartsOf(K::World& world, const K::EntityId target) {
    LabelParts parts;
    for (const K::EntityId id : world.Entities()) {
        const auto* part = world.Get<PC::OverheadPart>(id);
        if (part == nullptr || part->target != target) continue;
        (part->bar ? parts.bar : parts.name) = id;
    }
    return parts;
}

bool NameShows(K::World& world, const K::EntityId part) {
    const auto* sprite = world.Get<R::Sprite>(part);
    return sprite != nullptr && sprite->color.a == 255 &&
           std::holds_alternative<std::shared_ptr<const GYO::Engine::Image::ImageData>>(sprite->image);
}

// Where this frame's cameras put the anchor on the HUD (no walls), as ShowOverheads places it.
std::optional<GYO::Engine::Math::Vec2> Expected(K::World& world, const GYO::Engine::Math::Vec3 anchor) {
    namespace C = GYO::Engine::Camera;
    K::EntityId eye = 0, flat = 0;
    for (const K::EntityId id : world.Entities()) {
        const auto* camera = world.Get<C::Camera>(id);
        if (camera == nullptr) continue;
        if (world.Get<C::Camera3d>(id) != nullptr && camera->order == 0 && camera->active) eye = id;
        if (world.Get<C::Camera2d>(id) != nullptr) flat = id;
    }
    REQUIRE(eye != 0);
    REQUIRE(flat != 0);
    const PC::OverheadPlacement placed = PC::PlaceOverhead(*world.Get<C::ComputedCamera>(eye), *world.Get<T::GlobalTransform>(eye),
                                                           *world.Get<C::ComputedCamera>(flat), *world.Get<T::GlobalTransform>(flat), anchor, {});
    if (const auto* at = std::get_if<GYO::Engine::Math::Vec2>(&placed)) return *at;
    return std::nullopt;
}

// The world camera's forward on the ground.
GYO::Engine::Math::Vec3 GroundForward(K::World& world) {
    for (const K::EntityId id : world.Entities()) {
        const auto* camera = world.Get<GYO::Engine::Camera::Camera>(id);
        if (camera == nullptr || camera->order != 0 || !camera->active || world.Get<GYO::Engine::Camera::Camera3d>(id) == nullptr) continue;
        GYO::Engine::Math::Vec3 forward = GYO::Engine::Math::Rotate(world.Get<T::Transform>(id)->rotation, {0.0F, 0.0F, 1.0F});
        forward.y = 0.0F;
        return forward * (1.0F / GYO::Engine::Math::Length(forward));
    }
    FAIL("no world camera");
    return {};
}


// The other player stood a few metres before the own player's eye (at the Match: the Clients follow it).
K::EntityId RivalBefore(Setup& setup, const float metres) {
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const K::EntityId rival = PlayerOf(GameWorld(*setup.match), 2);
    REQUIRE(own != 0);
    REQUIRE(rival != 0);
    const GYO::Engine::Math::Vec3 forward = GroundForward(setup.Client());
    K::World& match = GameWorld(*setup.match);
    const GYO::Engine::Math::Vec3 feet = match.Get<PW::PlayerBody>(own)->feet;
    match.GetMut<PW::PlayerBody>(rival)->feet = feet + forward * metres;
    setup.Frames(90);
    return rival;
}
} // namespace

TEST_CASE("client: settings: the developer mode and its checks are saved, a file without them reads off, and the page's switch applies") {
    std::string error;
    PC::ClientSettings chosen;
    chosen.developerMode = true;
    chosen.showInteractables = true;
    const auto decoded = PC::DecodeSettings(PC::EncodeSettings(chosen), error);
    REQUIRE_MESSAGE(decoded.has_value(), error);
    CHECK_MESSAGE(*decoded == chosen, "[pvp-settings-developer-roundtrip] " << PC::EncodeSettings(chosen));
    PC::ClientSettings hits;
    hits.showHitShapes = true;
    const auto kept = PC::DecodeSettings(PC::EncodeSettings(hits), error);
    REQUIRE_MESSAGE(kept.has_value(), error);
    CHECK_MESSAGE(*kept == hits, "[pvp-settings-developer-roundtrip] " << PC::EncodeSettings(hits));
    const std::string old = "{\"version\":1,\"resolution\":[1280,720],\"windowMode\":\"windowed\",\"vsync\":true";
    const auto without = PC::DecodeSettings(old + "}", error);
    REQUIRE_MESSAGE(without.has_value(), error);
    CHECK_MESSAGE((!without->developerMode && !without->showHitShapes && !without->showInteractables), "[pvp-settings-developer-old]");
    for (const std::string_view key : {"developerMode", "showHitShapes", "showInteractables"}) {
        CAPTURE(key);
        CHECK_FALSE_MESSAGE(PC::DecodeSettings(old + ",\"" + std::string(key) + "\":1}", error).has_value(), "[pvp-settings-developer-type]");
    }

    TempDirectory directory;
    const std::string path = directory.Utf8() + "/settings.json";
    Setup setup(1, 4, 0, PC::ScreenChange{}, {}, std::nullopt, {}, 0, [&path](PC::ClientStart& start) { start.settingsPath = path; });
    OpenMenuSettings(setup);
    ControlsTab(setup);
    TabTo(setup, "row_4");
    CHECK((setup.Binding("name_4") == "開発者モード" && setup.Binding("value_4") == "オフ（押すとオン）"));
    setup.Press(I::KeyCode::ArrowRight);
    CHECK_MESSAGE(setup.Binding("value_4") == "オフ（押すとオン）", "[pvp-settings-developer-arrows] only pressed: " << setup.Binding("value_4"));
    setup.Press(I::KeyCode::Enter);
    CHECK_MESSAGE(setup.Binding("value_4") == "オン（押すとオフ）", "[pvp-settings-developer-switch] " << setup.Binding("value_4"));
    // By the pointer on its words: they lie over the row's button and leave the press to it.
    ClickAt(setup, ElementCentre(setup, "value_4"));
    CHECK_MESSAGE(setup.Binding("value_4") == "オフ（押すとオン）", "[pvp-settings-developer-click] " << setup.Binding("value_4"));
    ClickAt(setup, ElementCentre(setup, "name_4"));
    CHECK_MESSAGE(setup.Binding("value_4") == "オン（押すとオフ）", "[pvp-settings-developer-click] " << setup.Binding("value_4"));
    CHECK_FALSE(setup.Client().Resource<PC::ClientSettings>()->developerMode);
    TabTo(setup, "apply");
    setup.Press(I::KeyCode::Enter);
    setup.Frames(1);
    CHECK_MESSAGE(setup.Client().Resource<PC::ClientSettings>()->developerMode, "[pvp-settings-developer-applied]");
    CHECK_MESSAGE(PC::LoadSettings(path).settings.developerMode, "[pvp-settings-developer-saved]");
}

TEST_CASE("client: settings: turning the developer mode on says that it records from the next start, and where; whole on the page") {
    const auto status = [](Setup& setup) {
        ApplySettings(setup);
        return setup.Binding("settings_status");
    };
    TempDirectory directory;
    // As long as a player's own may be.
    const std::string place = directory.Utf8() + "/Library/Application Support/GYO/object_fps_pvp";
    Setup setup(1, 4, 0, PC::ScreenChange{}, {}, std::nullopt, {}, 0, [&place](PC::ClientStart& start) { start.settingsPath = place + "/settings.json"; });
    OpenMenuSettings(setup);
    ControlsTab(setup);
    ClickAt(setup, ElementCentre(setup, "value_4"));
    const std::string on = status(setup);
    CHECK_MESSAGE(on == "適用しました。次の起動から記録を残します（送信なし）\n" + place + "/logs", "[pvp-dev-note] " << on);
    // Every character of it is drawn, its middle inside its place.
    const GYO::Engine::Math::Rect in = PixelsOf(setup, "settings_status", std::nullopt);
    std::ptrdiff_t drawn = 0;
    for (const auto& command : setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root())->drawList.commands) {
        const auto* glyph = std::get_if<GYO::Engine::Ui::UiGlyphDraw>(&command);
        if (glyph == nullptr) continue;
        const float x = glyph->rect.x + glyph->rect.width * 0.5F;
        const float y = glyph->rect.y + glyph->rect.height * 0.5F;
        drawn += x >= in.x && x < in.x + in.width && y >= in.y && y < in.y + in.height ? 1 : 0;
    }
    const std::ptrdiff_t characters = std::count_if(on.begin(), on.end(), [](const char c) { return (c & 0xC0) != 0x80 && c != ' ' && c != '\n'; });
    CHECK_MESSAGE(drawn == characters, "[pvp-dev-note-whole] " << drawn << " of " << characters);
    CHECK_MESSAGE(status(setup) == "適用しました。保存しました", "[pvp-dev-note-turned-on] it was on already");
    ClickAt(setup, ElementCentre(setup, "value_4"));
    CHECK_MESSAGE(status(setup) == "適用しました。保存しました", "[pvp-dev-note-turned-on] turned off");

    // Not saved, it is off at the next start.
    Setup nowhere(1, 4, 0, PC::ScreenChange{});
    OpenMenuSettings(nowhere);
    ControlsTab(nowhere);
    ClickAt(nowhere, ElementCentre(nowhere, "value_4"));
    CHECK_MESSAGE(status(nowhere) == "適用しました（保存先がないため、保存していません）", "[pvp-dev-note-unsaved]");

    // From a game's pause too.
    Setup game(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [&place](PC::ClientStart& start) { start.settingsPath = place + "/of-a-game.json"; });
    REQUIRE(FramesUntil(game, [&] { return PC::StatusOf(game.Client()).started && PC::StatusOf(game.Client()).ready; }));
    game.Frames(3);
    OpenPause(game);
    OpenPauseSettings(game);
    ControlsTab(game);
    ClickAt(game, ElementCentre(game, "value_4"));
    CHECK_MESSAGE(status(game).ends_with(place + "/logs"), "[pvp-dev-note-in-game] " << game.Binding("settings_status"));
}

TEST_CASE("client: gateway: what is logged from the sign-in to the room's game has no token, device id, key or name in it") {
    TempDirectory directory;
    FakeGateway gateway;
    const LogNotes notes("");
    std::string logged;
    {
        Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address(), {}, 0,
                    [](PC::ClientStart& start) { start.name = "KUROKO-PC"; });
        setup.Load();
        ReadyInRoom(setup, gateway);
        setup.Press(I::KeyCode::Tab);
        setup.Press(I::KeyCode::Enter);
        REQUIRE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::MultiGame; }));
        setup.Frames(5);
        // As client_main's WatchFrame logs each exchange.
        for (const PC::GatewayCallRecord& call : setup.Client().ResourceMut<PC::GatewayClient>()->TakeCalls()) {
            logged += PC::Describe(call) + "\n";
        }
    }
    CHECK_MESSAGE(logged.starts_with("POST /v1/session (room, its session) -> 200\n"), "[pvp-gw-call-line] " << logged);
    {
        const std::lock_guard lock(LogNotes::mutex);
        for (const std::string& line : LogNotes::lines) logged += line + "\n";
    }
    const auto device = PC::ReadLocalText(directory.Utf8() + "/device-id");
    REQUIRE((device && device->has_value()));
    std::vector<std::string> secrets{**device, "session-token", "00ff", "KUROKO"};
    for (const FakeGateway::Seen& seen : gateway.Requests()) {
        if (!seen.key.empty()) secrets.push_back(seen.key);
    }
    CHECK(secrets.size() > 4);
    for (const std::string& secret : secrets) CHECK_MESSAGE(logged.find(secret) == std::string::npos, "[pvp-dev-log-secrets] " << secret);
}

TEST_CASE("client: settings page: Q and E turn the tab, what was chosen kept; the focus is on the first row, which the arrow keys then change") {
    Setup setup(1, 4, 0, PC::ScreenChange{});
    OpenMenuSettings(setup);
    CHECK(setup.Binding("tab") == "display");
    CHECK_MESSAGE(PageBinding(setup, "settings", "over_game") == "false", "[pvp-settings-behind] over the menu: no game shows beside it");
    TabTo(setup, "row_3");
    setup.Press(I::KeyCode::ArrowRight);
    CHECK((setup.Binding("name_3") == "垂直同期（VSync）" && setup.Binding("value_3") == "オフ"));
    CHECK_MESSAGE((PageBinding(setup, "settings", "on_3") == "true" && PageBinding(setup, "settings", "on_0") == "false"),
                  "[pvp-settings-row-lit] the row with the focus, and no other");
    TapE(setup);
    CHECK_MESSAGE(setup.Binding("tab") == "sound", "[pvp-settings-tab-keys] E: " << setup.Binding("tab"));
    CHECK_MESSAGE(FocusedElement(setup) == "row_0", "[pvp-settings-tab-focus] " << FocusedElement(setup));
    CHECK_MESSAGE((PageBinding(setup, "settings", "range_0") == "true" && PageBinding(setup, "settings", "choice_0") == "false"),
                  "[pvp-settings-row-kind] a number is a slider only, not a choice under it");
    // The tab has one row: the rows left out take no focus and no press.
    setup.Press(I::KeyCode::Tab);
    CHECK_MESSAGE(FocusedElement(setup) == "defaults", "[pvp-settings-tab-rows] after the last row, the buttons: " << FocusedElement(setup));
    TapE(setup);
    CHECK_MESSAGE(setup.Binding("tab") == "controls", "[pvp-settings-tab-keys] E: " << setup.Binding("tab"));
    CHECK_MESSAGE(FocusedElement(setup) == "row_0", "[pvp-settings-tab-focus] " << FocusedElement(setup));
    setup.Press(I::KeyCode::ArrowRight);
    CHECK_MESSAGE(setup.Binding("value_0") == "1.05", "[pvp-settings-tab-focus] the first row, as shown: " << setup.Binding("value_0"));
    Tap(setup, I::KeyCode::Q);
    CHECK_MESSAGE(setup.Binding("tab") == "sound", "[pvp-settings-tab-keys] Q: " << setup.Binding("tab"));
    Tap(setup, I::KeyCode::Q);
    CHECK_MESSAGE(setup.Binding("tab") == "display", "[pvp-settings-tab-keys] Q: " << setup.Binding("tab"));
    CHECK_MESSAGE(setup.Binding("value_3") == "オフ", "[pvp-settings-tab-keeps] " << setup.Binding("value_3"));
    // Round, and by the pointer.
    Tap(setup, I::KeyCode::Q);
    CHECK_MESSAGE(setup.Binding("tab") == "controls", "[pvp-settings-tab-round] " << setup.Binding("tab"));
    CHECK_MESSAGE(setup.Binding("value_0") == "1.05", "[pvp-settings-tab-keeps] " << setup.Binding("value_0"));
    ClickAt(setup, ElementCentre(setup, "tab_display"));
    CHECK_MESSAGE(setup.Binding("tab") == "display", "[pvp-settings-tab-click] " << setup.Binding("tab"));
    ClickAt(setup, ElementCentre(setup, "tab_sound"));
    CHECK_MESSAGE(setup.Binding("tab") == "sound", "[pvp-settings-tab-click] " << setup.Binding("tab"));
}

TEST_CASE("client: settings page: a key of the frame that puts the page, before it is shown, does nothing on it") {
    // Which frame that is, counted from the press on 設定, is the engine's to say: the one after which the page is shown.
    bool met = false;
    for (int wait = 0; wait < 6 && !met; ++wait) {
        Setup setup(1, 4, 0, PC::ScreenChange{});
        setup.Load();
        TabTo(setup, "settings");
        setup.Press(I::KeyCode::Enter);
        setup.Frames(wait);
        REQUIRE_MESSAGE(!CanvasShown(setup, "settings"), "no frame of the page before it is shown takes the key");
        setup.Press(I::KeyCode::E);
        met = CanvasShown(setup, "settings");
        if (!met) continue;
        CHECK_MESSAGE(setup.Binding("tab") == "display", "[pvp-settings-unseen-keys] " << setup.Binding("tab"));
        CHECK_MESSAGE((PageBinding(setup, "settings", "on_0") == "true" && PageBinding(setup, "settings", "on_1") == "false"),
                      "[pvp-settings-row-lit] the first row, from the first frame shown");
    }
    CHECK_MESSAGE(met, "[pvp-settings-unseen-keys] the page is shown");
}

TEST_CASE("client: settings page: the pointer reaches all that can be pressed, on every tab") {
    Setup setup(1, 4, 0, PC::ScreenChange{});
    OpenMenuSettings(setup);
    const std::string first = setup.Binding("tab");
    int tabs = 0;
    int bars = 0;
    do {
        ++tabs;
        // What the page shows with an action, whatever the document lists: a button added later is asked too.
        std::vector<std::pair<K::EntityId, std::string>> pressed;
        for (const K::EntityId entity : setup.Client().Entities()) {
            const auto* node = setup.Client().Get<GYO::Engine::Ui::UiNode>(entity);
            const auto* computed = setup.Client().Get<GYO::Engine::Ui::UiComputedNode>(entity);
            if (node == nullptr || computed == nullptr || node->root != setup.Root() || !computed->shown || node->element->action.empty()) continue;
            pressed.emplace_back(entity, node->element->id);
        }
        for (const auto& [entity, id] : pressed) {
            setup.Next().moves.push_back(I::CursorMoved{ElementCentre(setup, id), {}});
            setup.Frame();
            const auto hovered = setup.Client().Resource<GYO::Engine::Picking::PickingState>()->Hovered(GYO::Engine::Picking::kMousePointer);
            const auto* top = hovered.empty() ? nullptr : setup.Client().Get<GYO::Engine::Ui::UiNode>(hovered.front().entity);
            CHECK_MESSAGE((!hovered.empty() && hovered.front().entity == entity), "[pvp-settings-pointer-reaches] " << setup.Binding("tab") << ": " << id
                          << " is under " << (top != nullptr ? top->element->id : std::string("nothing")));
            if (id == "keys_back") ++bars;
        }
        TapE(setup);
    } while (setup.Binding("tab") != first && tabs < 10);
    CHECK_MESSAGE(tabs == 3, "[pvp-settings-pointer-reaches] every tab once: " << tabs);
    CHECK_MESSAGE(bars == tabs, "[pvp-settings-pointer-reaches] the bottom bar, on each tab: " << bars);
}

TEST_CASE("client: settings page: the arrows change a row's value both ways, round; an arrow pressed by the pointer leaves the keys on its row") {
    Setup setup(1, 4, 0, PC::ScreenChange{});
    OpenMenuSettings(setup);
    TabTo(setup, "row_1");
    setup.Press(I::KeyCode::ArrowLeft);
    CHECK_MESSAGE(setup.Binding("value_1") == "2560 × 1440", "[pvp-settings-arrows-back] before the first, the last: " << setup.Binding("value_1"));
    setup.Press(I::KeyCode::ArrowRight);
    CHECK_MESSAGE(setup.Binding("value_1") == "1280 × 720", "[pvp-settings-arrows-round] " << setup.Binding("value_1"));
    ClickAt(setup, ElementCentre(setup, "next_1"));
    CHECK_MESSAGE(setup.Binding("value_1") == "1600 × 900", "[pvp-settings-arrows-click] " << setup.Binding("value_1"));
    ClickAt(setup, ElementCentre(setup, "prev_1"));
    CHECK_MESSAGE(setup.Binding("value_1") == "1280 × 720", "[pvp-settings-arrows-click] " << setup.Binding("value_1"));
    setup.Press(I::KeyCode::ArrowRight);
    CHECK_MESSAGE(setup.Binding("value_1") == "1600 × 900", "[pvp-settings-arrows-same-row] " << setup.Binding("value_1"));
    // On a button the keys change no row.
    TabTo(setup, "apply");
    const std::string mode = setup.Binding("value_0");
    setup.Press(I::KeyCode::ArrowRight);
    CHECK_MESSAGE((setup.Binding("value_0") == mode && setup.Binding("value_1") == "1600 × 900"), "[pvp-settings-arrows-button]");
}

TEST_CASE("client: settings page: a sensitivity past the page's range stays by a step further out, and comes to the range by one inwards") {
    PC::ClientSettings written;
    written.mouseSensitivity = 7.5;
    Setup setup(1, 4, 0, PC::ScreenChange{}, {}, std::nullopt, {}, 0, [&written](PC::ClientStart& start) { start.settings = written; });
    OpenMenuSettings(setup);
    ControlsTab(setup);
    setup.Press(I::KeyCode::ArrowRight);
    CHECK_MESSAGE(setup.Binding("value_0") == "7.50", "[pvp-settings-past-range] " << setup.Binding("value_0"));
    setup.Press(I::KeyCode::ArrowLeft);
    CHECK_MESSAGE(setup.Binding("value_0") == "3.00", "[pvp-settings-past-range-in] " << setup.Binding("value_0"));
}

TEST_CASE("client: settings page: 初期値に戻す sets back the tab shown, in force once applied; the name and the other tab stay") {
    PC::ClientSettings chosen{{1920, 1080}, W::WindowMode::Windowed, false};
    chosen.name = "kuro";
    chosen.mouseSensitivity = 2.0;
    chosen.mouseVerticalScale = 0.5;
    chosen.mouseInvertY = true;
    chosen.brightness = 1.2;
    chosen.masterVolume = 0.4;
    chosen.performanceOverlay = true;
    chosen.developerMode = true;
    Setup setup(1, 4, 0, PC::ScreenChange{}, {}, std::nullopt, {}, 0, [&chosen](PC::ClientStart& start) { start.settings = chosen; });
    OpenMenuSettings(setup);
    ControlsTab(setup);
    ClickAt(setup, ElementCentre(setup, "defaults"));
    const std::vector<std::string> values{setup.Binding("value_0"), setup.Binding("value_1"), setup.Binding("value_2"), setup.Binding("value_3"),
                                          setup.Binding("value_4")};
    CHECK_MESSAGE((values == std::vector<std::string>{"1.00", "1.00", "オフ", "オフ", "オフ（押すとオン）"}), "[pvp-settings-defaults]");
    CHECK_MESSAGE(*setup.Client().Resource<PC::ClientSettings>() == chosen, "[pvp-settings-defaults-not-applied]");
    ApplySettings(setup);
    PC::ClientSettings expected = chosen;
    expected.mouseSensitivity = PC::ClientSettings{}.mouseSensitivity;
    expected.mouseVerticalScale = PC::ClientSettings{}.mouseVerticalScale;
    expected.mouseInvertY = false;
    expected.performanceOverlay = false;
    expected.developerMode = false;
    CHECK_MESSAGE(*setup.Client().Resource<PC::ClientSettings>() == expected, "[pvp-settings-defaults-tab] the name, the picture and the volume stay");
}

TEST_CASE("client: settings page: from a game's pause and back to it, by Esc and キャンセル; the Match goes on, and the player does nothing by the page's keys") {
    Setup setup;
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).started && PC::StatusOf(setup.Client()).ready; }));
    setup.Frames(3);
    OpenPause(setup);
    OpenPauseSettings(setup);
    CHECK_MESSAGE(PageBinding(setup, "settings", "over_game") == "true", "[pvp-settings-behind] the game shows beside the page");
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    const GYO::Engine::Math::Vec3 feet = GameWorld(*setup.match).Get<PW::PlayerBody>(own)->feet;
    const std::uint64_t before = TickOf(GameWorld(*setup.match));
    setup.Next().keys.push_back(Key(I::KeyCode::W));
    TapE(setup);
    setup.Frames(20);
    setup.Next().keys.push_back(Key(I::KeyCode::W, I::ButtonState::Released));
    setup.Frames(1);
    CHECK_MESSAGE(GYO::Engine::Math::Length(GameWorld(*setup.match).Get<PW::PlayerBody>(own)->feet - feet) < 0.01F,
                  "[pvp-settings-game-keys] the page has the keys");
    CHECK_MESSAGE(CanvasShown(setup, "settings"), "[pvp-settings-game-keys] no other page by them");
    CHECK_MESSAGE(TickOf(GameWorld(*setup.match)) > before, "[pvp-settings-match-goes-on]");
    Tap(setup, I::KeyCode::Escape);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 20), "[pvp-settings-back-pause] Esc: the pause, not the game");
    OpenPauseSettings(setup);
    ClickAt(setup, ElementCentre(setup, "settings_back"));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 20), "[pvp-settings-back-pause] キャンセル");
    // The bottom bar's Esc can be pressed too, as it lights up under the pointer.
    OpenPauseSettings(setup);
    ClickAt(setup, ElementCentre(setup, "keys_back"));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 20), "[pvp-settings-back-bar] the bar's Esc");
}

namespace {

// The shipped content with a settings page that is no document, the Client's assets read from it while this lives.
struct BrokenSettingsPage final {
    TempDirectory root;
    BrokenSettingsPage() {
        std::filesystem::copy(std::filesystem::path(PVP_CONTENT_ROOT), root.path, std::filesystem::copy_options::recursive);
        std::ofstream(root.path / "ui" / "pvp_settings.json", std::ios::binary | std::ios::trunc) << "not a document";
        setupContentRoot = root.Utf8();
    }
    ~BrokenSettingsPage() { setupContentRoot.reset(); }
    BrokenSettingsPage(const BrokenSettingsPage&) = delete;
    BrokenSettingsPage& operator=(const BrokenSettingsPage&) = delete;
};

} // namespace

TEST_CASE("client: settings page: its document not loading, the menu says so and a game's pause is back: the player is not stuck") {
    const BrokenSettingsPage broken;
    SUBCASE("the menu") {
        Setup setup(1, 4, 0, PC::ScreenChange{});
        setup.Load();
        setup.Press(I::KeyCode::Tab);
        setup.Press(I::KeyCode::Tab);
        setup.Press(I::KeyCode::Enter);
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "menu") && setup.Binding("status") == "設定画面を表示できません"; }, 400),
                        "[pvp-settings-broken-menu] " << setup.Binding("status"));
    }
    SUBCASE("a game's pause") {
        Setup setup;
        REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).started && PC::StatusOf(setup.Client()).ready; }));
        setup.Frames(3);
        OpenPause(setup);
        ClickAt(setup, ElementCentre(setup, "settings"));
        setup.Frames(2);
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400), "[pvp-settings-broken-pause] the pause again");
        ClickAt(setup, ElementCentre(setup, "resume"));
        setup.Frames(2);
        CHECK_MESSAGE(PC::StatusOf(setup.Client()).captured, "[pvp-settings-broken-pause] and the game");
    }
}

namespace {

// How many vertices of each color the developer console's outlines have this frame.
struct OutlineCount final {
    std::size_t hit = 0;
    std::size_t interactable = 0;
    std::size_t focus = 0;
};
OutlineCount Outlines(Setup& setup) {
    OutlineCount count;
    const auto* shape = setup.Client().Get<R::Shape2d>(3'000'035);
    REQUIRE(shape != nullptr);
    for (const R::Vertex2D& vertex : shape->vertices) {
        if (vertex.color == R::Color8{255, 90, 90, 255}) ++count.hit;
        if (vertex.color == R::Color8{255, 210, 74, 255}) ++count.interactable;
        if (vertex.color == R::Color8{90, 255, 125, 255}) ++count.focus;
    }
    return count;
}

// The vertices the scene's targets can have at most: a box's twelve strokes, four vertices each. More hit vertices are a
// player's.
std::size_t TargetVertices(Setup& setup) {
    std::size_t targets = 0;
    for (const K::EntityId id : setup.Client().Entities()) targets += setup.Client().Get<PW::TargetShape>(id) != nullptr ? 1 : 0;
    return targets * 12 * 4;
}

void TapConsoleKey(Setup& setup) {
    setup.Press(I::KeyCode::Backquote);
    setup.Next().keys.push_back(Key(I::KeyCode::Backquote, I::ButtonState::Released));
    setup.Frames(2);
}

void OpenConsole(Setup& setup) {
    TapConsoleKey(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "console"); }, 400), "[pvp-console-opens]");
}

void TypeText(Setup& setup, const std::string& text) {
    setup.Next().committed.push_back(I::TextCommitted{text, {}});
    setup.Frames(1);
}

} // namespace

TEST_CASE("client: the developer console: its key opens it only in the developer mode; a line typed is run, saved and kept as it closes") {
    TempDirectory directory;
    const std::string path = directory.Utf8() + "/settings.json";
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [&path](PC::ClientStart& start) { start.settingsPath = path; });
    setup.Shown();
    RivalBefore(setup, 4.0F);
    // The mode off: no console, and a check left on shows nothing.
    setup.Client().ResourceMut<PC::ClientSettings>()->showHitShapes = true;
    TapConsoleKey(setup);
    CHECK_MESSAGE(setup.Root() == 0, "[pvp-console-mode-off] no console");
    CHECK_MESSAGE(Outlines(setup).hit == 0, "[pvp-console-mode-off] nothing drawn");
    setup.Client().ResourceMut<PC::ClientSettings>()->showHitShapes = false;
    setup.Client().ResourceMut<PC::ClientSettings>()->developerMode = true;
    const auto typing = [&] { return setup.Client().Resource<I::TextInputRequest>()->enabled; };
    CHECK_FALSE(typing());
    OpenConsole(setup);
    CHECK_FALSE_MESSAGE(PC::StatusOf(setup.Client()).captured, "[pvp-console-pointer] the pointer is the player's");
    CHECK_MESSAGE(typing(), "[pvp-console-text-input] the backend is asked for text");
    CHECK(Outlines(setup).hit == 0);
    // Typed with the keys of its letters held, as a keyboard sends them: the player does not walk.
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const auto before = GameWorld(*setup.match).Get<PW::PlayerBody>(own)->feet;
    setup.Next().keys.push_back(Key(I::KeyCode::W));
    TypeText(setup, "show_hitboxes 1");
    CHECK_MESSAGE(setup.Binding("line") == "] show_hitboxes 1|", "[pvp-console-line] " << setup.Binding("line"));
    setup.Frames(30);
    CHECK_MESSAGE(GYO::Engine::Math::Length(GameWorld(*setup.match).Get<PW::PlayerBody>(own)->feet - before) < 0.01F, "[pvp-console-stands]");
    setup.Next().keys.push_back(Key(I::KeyCode::W, I::ButtonState::Released));
    setup.Press(I::KeyCode::Enter);
    setup.Frames(2);
    CHECK_MESSAGE(setup.Binding("line") == "] |", "[pvp-console-line] run: empty again");
    CHECK_MESSAGE(setup.Binding("output").ends_with("] show_hitboxes 1\nshow_hitboxes = 1"), "[pvp-console-output] " << setup.Binding("output"));
    CHECK_MESSAGE(PC::LoadSettings(path).settings.showHitShapes, "[pvp-console-saved]");
    CHECK_MESSAGE(Outlines(setup).hit > TargetVertices(setup), "[pvp-console-hit-shapes] the other player's shapes are drawn");
    CHECK_MESSAGE(Outlines(setup).interactable == 0, "[pvp-console-one-each] the other check stays off");
    const auto* placed = setup.Client().Get<T::GlobalTransform>(3'000'035);
    REQUIRE(placed != nullptr);
    CHECK_MESSAGE((placed->matrix.values[12] == 0.0F && placed->matrix.values[13] == 0.0F), "[pvp-console-outlines-at] the lines are the HUD's own units");
    // The keys of the line: Up brings back the line run (an Enter on an empty line is none), Tab completes a name.
    setup.Next().keys.push_back(Key(I::KeyCode::Enter, I::ButtonState::Released));
    setup.Frames(1);
    setup.Press(I::KeyCode::Enter);
    setup.Press(I::KeyCode::ArrowUp);
    CHECK_MESSAGE(setup.Binding("line") == "] show_hitboxes 1|", "[pvp-console-history] " << setup.Binding("line"));
    setup.Press(I::KeyCode::ArrowDown);
    TypeText(setup, "dev");
    setup.Press(I::KeyCode::Tab);
    CHECK_MESSAGE(setup.Binding("line") == "] developer |", "[pvp-console-complete] " << setup.Binding("line"));
    TapConsoleKey(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Root() == 0 && PC::StatusOf(setup.Client()).captured; }, 20), "[pvp-console-closes]");
    CHECK_FALSE_MESSAGE(typing(), "[pvp-console-text-input] and no more once it is closed");
    CHECK_MESSAGE(Outlines(setup).hit > TargetVertices(setup), "[pvp-console-stays-on] drawn in the game");
    // Not where the game does not let it be, though the setting is on.
    setup.Client().ResourceMut<PC::DeveloperRights>()->checks = false;
    setup.Frames(2);
    CHECK_MESSAGE(Outlines(setup).hit == 0, "[pvp-console-rights] not allowed: not drawn");
    // Esc closes it too, to the game and not to the pause.
    OpenConsole(setup);
    setup.Press(I::KeyCode::Escape);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Root() == 0 && PC::StatusOf(setup.Client()).captured; }, 20), "[pvp-console-closes] by Esc");
}

TEST_CASE("client: the developer console: what an input method composes is shown, and its Enter and Esc are not the console's") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [](PC::ClientStart& start) { start.settings.developerMode = true; });
    setup.Shown();
    OpenConsole(setup);
    const auto compose = [&setup](const std::string& text) { setup.Next().compositions.push_back(I::TextComposition{text, -1, -1, {}}); };
    // After what is typed already: a key the method takes must not run it.
    TypeText(setup, "he");
    compose("lp");
    setup.Frames(1);
    CHECK_MESSAGE(setup.Binding("line") == "] he[lp]|", "[pvp-console-composition] " << setup.Binding("line"));
    // The Enter that commits comes with the text it commits, and the composition is over.
    compose("");
    setup.Next().committed.push_back(I::TextCommitted{"lp", {}});
    setup.Press(I::KeyCode::Enter);
    CHECK_MESSAGE(setup.Binding("line") == "] help|", "[pvp-console-commit] typed, not run: " << setup.Binding("line"));
    setup.Next().keys.push_back(Key(I::KeyCode::Enter, I::ButtonState::Released));
    // The Esc that cancels a composition leaves the console open.
    compose("ni");
    setup.Frames(1);
    compose("");
    setup.Press(I::KeyCode::Escape);
    setup.Frames(3);
    CHECK_MESSAGE(CanvasShown(setup, "console"), "[pvp-console-commit] still open");
    CHECK_MESSAGE(setup.Binding("line") == "] help|", "[pvp-console-commit] " << setup.Binding("line"));
    setup.Press(I::KeyCode::Enter);
    CHECK_MESSAGE(setup.Binding("line") == "] |", "[pvp-console-commit] then Enter runs it: " << setup.Binding("line"));
    setup.Next().keys.push_back(Key(I::KeyCode::Enter, I::ButtonState::Released));
    setup.Frames(1);
    // Typed and entered within one frame: in the order they happened.
    const GYO::Engine::Time::TimePoint first{std::chrono::milliseconds(1)};
    setup.Next().committed.push_back(I::TextCommitted{"developer", first});
    I::KeyboardInput enter = Key(I::KeyCode::Enter);
    enter.time = first + std::chrono::milliseconds(1);
    setup.Next().keys.push_back(enter);
    setup.Frames(1);
    CHECK_MESSAGE(setup.Binding("line") == "] |", "[pvp-console-order] run whole: " << setup.Binding("line"));
    CHECK_MESSAGE(setup.Binding("output").find("developer = 1") != std::string::npos, "[pvp-console-order] " << setup.Binding("output"));
}

TEST_CASE("client: the developer console: on a window of another shape than 16:9 it is at the window's top, from edge to edge") {
    for (const GYO::Engine::Math::Vec2i window : {GYO::Engine::Math::Vec2i{1600, 1000}, GYO::Engine::Math::Vec2i{2100, 900}}) {
        CAPTURE(window.x);
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [](PC::ClientStart& start) { start.settings.developerMode = true; });
        setup.Shown();
        setup.Next().sizes.push_back(W::WindowResized{window, 1.0F, {}});
        setup.Frames(2);
        OpenConsole(setup);
        const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
        REQUIRE(state != nullptr);
        REQUIRE_MESSAGE(state->viewport.width == static_cast<float>(window.x), "the premise: laid out in the new window");
        const auto bounds = [&](const std::string_view id) {
            const std::optional<K::EntityId> node = state->Node(id);
            REQUIRE(node.has_value());
            return setup.Client().Get<GYO::Engine::Ui::UiComputedNode>(*node)->boundsPixels;
        };
        // Both windows are 1.25 pixels a design unit (the tighter axis).
        const auto width = static_cast<double>(window.x);
        for (const std::string_view id : {"console_panel", "console_rule"}) {
            CAPTURE(id);
            CHECK_MESSAGE(bounds(id).x == doctest::Approx(0.0), "[pvp-console-edges] " << bounds(id).x);
            CHECK_MESSAGE(bounds(id).width == doctest::Approx(width), "[pvp-console-edges] " << bounds(id).width);
        }
        CHECK_MESSAGE(bounds("console_panel").y == doctest::Approx(0.0), "[pvp-console-edges] the top " << bounds("console_panel").y);
        CHECK_MESSAGE(bounds("console_panel").height == doctest::Approx(348.0 * 1.25), "[pvp-console-edges] as high as on 16:9");
        for (const std::string_view id : {"output", "line"}) {
            CAPTURE(id);
            CHECK_MESSAGE(bounds(id).x == doctest::Approx(25.0), "[pvp-console-edges] " << bounds(id).x);
            CHECK_MESSAGE(bounds(id).width == doctest::Approx(width - 50.0), "[pvp-console-edges] " << bounds(id).width);
        }
    }
}

TEST_CASE("client: the developer console: the hit shapes of the scene's targets are outlined, the dead player's are not") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [](PC::ClientStart& start) {
        start.settings.developerMode = true;
        start.settings.showHitShapes = true;
    });
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    REQUIRE(Outlines(setup).hit > TargetVertices(setup));
    KillAt(GameWorld(*setup.match), rival, 100'000);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Outlines(setup).hit <= TargetVertices(setup); }), "[pvp-console-dead] a dead player has none");
    // Six metres before the big target, looking at it.
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(TurnTo(setup, GameWorld(*setup.match), own, 0.0F));
    GameWorld(*setup.match).GetMut<PW::PlayerBody>(own)->feet = {15.0F, 0.0F, 10.0F};
    CHECK_MESSAGE(FramesUntil(setup, [&] { return Outlines(setup).hit >= 12 * 4; }), "[pvp-console-targets] the target's box");
}

TEST_CASE("client: the developer console: the things E can use are outlined, the one it would use now in its own color") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [](PC::ClientStart& start) {
        start.settings.developerMode = true;
        start.settings.showInteractables = true;
    });
    setup.Shown();
    const K::EntityId box = LookAtGroundBox(setup);
    const auto focus = [&] { return setup.Client().Resource<PC::FocusCard>()->target; };
    REQUIRE(FramesUntil(setup, [&] { return focus() == std::optional<K::EntityId>{box}; }));
    setup.Frames(2);
    CHECK_MESSAGE(Outlines(setup).focus > 0, "[pvp-console-focus] the box under the crosshair");
    CHECK_MESSAGE(Outlines(setup).hit == 0, "[pvp-console-one-each]");
    // The view turned off it, the box still in the picture: outlined, no longer as the focus.
    setup.Next().motions.push_back(I::MouseMotion{{1.0F / 0.0025F, 0.0F}, {}});
    REQUIRE(FramesUntil(setup, [&] { return !focus(); }));
    setup.Frames(2);
    CHECK_MESSAGE(Outlines(setup).focus == 0, "[pvp-console-focus] nothing under the crosshair");
    CHECK_MESSAGE(Outlines(setup).interactable > 0, "[pvp-console-interactables] the box is still outlined");
    setup.Client().ResourceMut<PC::ClientSettings>()->showInteractables = false;
    setup.Frames(3);
    CHECK_MESSAGE(Outlines(setup).interactable == 0, "[pvp-console-interactables] off: nothing");
}

TEST_CASE("client: the developer console: a check turned on where the game has nothing for it says so, and shows what comes later") {
    TempDirectory directory;
    const PC::ScreenChange game{.screen = PC::Screen::SoloGame, .arena = "safehouse_team", .expedition = "safehouse_team", .stage = "safehouse"};
    Setup setup(1, 4, 0, game, directory.Utf8(), std::nullopt, {}, 0, [](PC::ClientStart& start) { start.settings.developerMode = true; });
    PlaySolo(setup);
    REQUIRE_MESSAGE(TargetVertices(setup) == 0, "the premise: no target, and the player alone");
    const auto run = [&setup](const std::string& line) {
        TypeText(setup, line);
        setup.Press(I::KeyCode::Enter);
        setup.Next().keys.push_back(Key(I::KeyCode::Enter, I::ButtonState::Released));
        setup.Frames(20);
        return setup.Binding("output");
    };
    const auto& lines = setup.presentation->lines;
    const std::string noHitShapes = "show_hitboxes = 1\n" + object_fps_pvp::present::Say(lines, object_fps_pvp::present::UiLine::ConsoleNoHitShapes, {}).value();
    const std::string noUsables = "show_usables = 1\n" + object_fps_pvp::present::Say(lines, object_fps_pvp::present::UiLine::ConsoleNoUsables, {}).value();
    OpenConsole(setup);
    CHECK_MESSAGE(run("show_hitboxes 1").ends_with(noHitShapes), "[pvp-console-nothing] " << setup.Binding("output"));
    CHECK_MESSAGE(Outlines(setup).hit == 0, "[pvp-console-nothing] the player's own body has no outline");
    CHECK_MESSAGE(run("show_hitboxes 0").ends_with("show_hitboxes = 0"), "[pvp-console-nothing] off: nothing to say: " << setup.Binding("output"));
    CHECK_MESSAGE(run("show_hitboxes 1").ends_with(noHitShapes), "[pvp-console-nothing] on again, again: " << setup.Binding("output"));
    // The merchant and the others are known a while after the line: not taken for none.
    CHECK_MESSAGE(run("show_usables 1").ends_with("show_usables = 1"), "[pvp-console-something] " << setup.Binding("output"));
    CHECK(Outlines(setup).interactable + Outlines(setup).focus > 0);
    // A target comes: outlined with no line typed, and no longer said to be missing.
    K::World& solo = setup.Solo();
    const PW::PlayerBody own = *solo.Get<PW::PlayerBody>(PW::OwnPlayer(solo));
    const K::EntityId target = 4'900'001;
    solo.Insert(target, PW::TargetShape{.at = own.feet + GroundForward(setup.Client()) * 2.0F, .health = 100, .name = "target"});
    CHECK_MESSAGE(FramesUntil(setup, [&] { return Outlines(setup).hit > 0; }, 60), "[pvp-console-something-later] the target's box");
    CHECK_MESSAGE(run("show_hitboxes 1").ends_with("show_hitboxes = 1"), "[pvp-console-something] " << setup.Binding("output"));
    // Nothing to use any more.
    const std::vector<K::EntityId> all(solo.Entities().begin(), solo.Entities().end());
    for (const K::EntityId id : all) solo.Remove<PW::Interactable>(id);
    CHECK_MESSAGE(run("show_usables 1").ends_with(noUsables), "[pvp-console-nothing] " << setup.Binding("output"));
    // Closed before it is known: the console opened again does not answer a line of before.
    run("show_usables 0");
    TypeText(setup, "show_usables 1");
    setup.Press(I::KeyCode::Enter);
    TapConsoleKey(setup);
    REQUIRE(FramesUntil(setup, [&] { return setup.Root() == 0; }, 20));
    OpenConsole(setup);
    setup.Frames(20);
    CHECK_MESSAGE(setup.Binding("output").ends_with("show_usables = 1"), "[pvp-console-nothing-late] " << setup.Binding("output"));
}

TEST_CASE("client: overhead: the other player's name stands over its head where the camera sees it, with no bar; the own has none") {
    Setup setup;
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    K::World& client = setup.Client();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    CHECK_MESSAGE(client.Get<PC::Overhead>(own) == nullptr, "[pvp-overhead-not-own]");
    const auto* label = client.Get<PC::Overhead>(rival);
    REQUIRE_MESSAGE(label != nullptr, "[pvp-overhead-player] the other player has a label");
    const auto* name = client.Get<PW::PlayerName>(rival);
    CHECK_MESSAGE(label->label == PC::PlayerLabel(2, name != nullptr ? name->text : std::string_view{}), "[pvp-overhead-player-name] " << label->label);
    CHECK_MESSAGE(!label->health.has_value(), "[pvp-overhead-player-no-bar] a player has no health bar");
    // Over the head: above the body's top.
    CHECK(label->anchor.y > client.Get<PW::PlayerBody>(rival)->feet.y + 1.6F);
    const LabelParts parts = PartsOf(client, rival);
    REQUIRE(parts.name != 0);
    CHECK(parts.bar == 0);
    REQUIRE_MESSAGE(NameShows(client, parts.name), "[pvp-overhead-shown] the name shows");
    const auto expected = Expected(client, label->anchor);
    REQUIRE(expected.has_value());
    const auto& at = client.Get<T::GlobalTransform>(parts.name)->matrix.values;
    CHECK_MESSAGE(std::abs(at[12] - expected->x) <= 1.0F, "[pvp-overhead-at] " << at[12] << " vs " << expected->x);
    CHECK(std::abs(at[13] - expected->y) <= 1.0F);
    // The view turns: in the same frame the name follows this frame's camera.
    const float before = at[12];
    setup.Next().motions.push_back(I::MouseMotion{{60.0F, 0.0F}, {}});
    setup.Frame();
    const auto turned = Expected(client, client.Get<PC::Overhead>(rival)->anchor);
    REQUIRE(turned.has_value());
    const auto& now = client.Get<T::GlobalTransform>(parts.name)->matrix.values;
    CHECK_MESSAGE(std::abs(now[12] - turned->x) <= 1.0F, "[pvp-overhead-same-frame] " << now[12] << " vs " << turned->x);
    CHECK(std::abs(now[12] - before) > 5.0F);
}

// The other player's body as the Match poses it (tp-holding declaration 3.2, 3.3, 3.5): the set of the weapon in its
// hand, and the lowered pose while it takes that weapon out. Its name stands over its head (the head's middle plus the
// clearance), so the Client's head is the name less the clearance. The Client shows the other players on its
// interpolation timeline, a fixed number of steps behind the Match and between two steps, the way it blends two of the
// Match's states: where the player stands and the time of its clips between the two, the rest (the weapon in hand and
// its change) the earlier one's. So each frame's head is compared with the Match's moving between the steps around one
// lag, each step's pose carried on in that step's state; the lag is the one that fits every frame.
//
// The draw is made the way SwitchWeapons leaves it once the weapon in hand is put away (no target, readyTick ahead),
// here for the weapon already in hand, written after the Match's step: its states hold it from the next step on. Taken
// out at once, the body drops to the lowered pose between two steps; the frames between them show the earlier step's
// state while the idle moves on. Twice: when the test gets there, and where the idle moves the head the most across the
// drop (it loops on the Match's time, so there wherever the test starts). A change driven by input, phase by phase on both ends,
// is SwitchTests' [tp-ends-same].
TEST_CASE("client: the other player's body is posed as the Match poses it: its weapon's set, and lowered while it takes the weapon out") {
    namespace Math = GYO::Engine::Math;
    namespace C = object_fps_pvp::character;
    // Steps a second; how close the Client's head is to the Match's (the same pose), how far from another set's (the set
    // moves the head over 1 cm: HoldingTests' [tp-compose-set]), how far the lowered pose takes it at least (about 2 cm
    // all the way down).
    constexpr std::uint64_t kPerSecond = 1'000'000'000 / static_cast<std::uint64_t>(kStep);
    constexpr float kSame = 1e-3F;
    constexpr float kOtherSet = 0.005F;
    constexpr float kLowered = 0.003F;
    Setup setup;
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    K::World& client = setup.Client();
    K::World& match = GameWorld(*setup.match);
    // The weapon's states the Match has had: standing with it, then each draw from the step after it was written.
    struct State {
        HeldPose held;
        std::uint64_t from = 0;
    };
    std::vector<State> states{{HeldPoseOf(match, rival), 0}};
    const HeldPose steady = states.front().held;
    REQUIRE(steady.holding != 0U);
    // The Match's state at step t (an index into states).
    const auto stateAt = [&](const std::uint64_t t) {
        std::size_t at = 0;
        for (std::size_t i = 0; i < states.size(); ++i) {
            if (states[i].from <= t) at = i;
        }
        return at;
    };
    // The Match's head at step t, posed with a state (cached: each is asked for many times); own: holding no weapon.
    std::map<std::tuple<std::uint64_t, std::size_t, bool>, Math::Vec3> heads;
    const auto headAt = [&](const std::uint64_t t, const std::size_t state, const bool own = false) {
        const auto key = std::make_tuple(t, state, own);
        const auto found = heads.find(key);
        if (found != heads.end()) return found->second;
        const HeldPose& held = states[state].held;
        return heads[key] = HeadOf(own ? ShapesHeldAlong(match, rival, t, 0U) : ShapesOf(match, rival, t, held.holding, held.change));
    };
    // How far a head is from the Match's between the steps one either side of t - lag, each step's pose carried on in
    // its state (stateOf: a step's state; own: holding no weapon instead of the weapon).
    const auto apart = [&](const Math::Vec3 shown, const std::uint64_t t, const std::uint64_t lag, const auto& stateOf, const bool own = false) {
        float nearest = std::numeric_limits<float>::max();
        for (std::uint64_t at = t - lag - 1; at < t - lag + 1; ++at) {
            const std::size_t state = stateOf(at);
            const Math::Vec3 from = headAt(at, state, own);
            const Math::Vec3 along = headAt(at + 1, state, own) - from;
            const float length = Math::Dot(along, along);
            const float k = length > 0.0F ? std::clamp(Math::Dot(shown - from, along) / length, 0.0F, 1.0F) : 0.0F;
            nearest = std::min(nearest, Math::Length(from + along * k - shown));
        }
        return nearest;
    };
    const auto standing = [](std::uint64_t) { return std::size_t{0}; };
    // The Client's head each frame and the Match's tick then.
    struct Seen {
        std::uint64_t tick = 0;
        Math::Vec3 head{};
    };
    std::vector<Seen> seen;
    const auto watch = [&](const std::uint64_t until) {
        while (TickOf(match) < until) {
            setup.Frame();
            seen.push_back({TickOf(match), client.Get<PC::Overhead>(rival)->anchor -
                                               Math::Vec3{0.0F, setup.presentation->overhead.label->headClearanceMetres, 0.0F}});
        }
    };
    const std::uint64_t draw = sim::TicksFor(InHand(match, rival)->drawSeconds, static_cast<std::uint64_t>(kStep));
    // Each draw's first frame, and the step it was written after.
    std::vector<std::size_t> drawn;
    std::vector<std::uint64_t> written;
    // The draw written after the Match's step now; frames until a second after the weapon is out.
    const auto takeOut = [&] {
        match.GetMut<PW::ActiveItem>(rival)->readyTick = TickOf(match) + draw;
        written.push_back(TickOf(match));
        states.push_back({HeldPoseOf(match, rival), written.back() + 1});
        drawn.push_back(seen.size());
        watch(TickOf(match) + draw + kPerSecond);
    };
    // Far enough in that a lag of up to a second still has a step either side; a second standing; the first draw.
    while (TickOf(match) <= kPerSecond + 1) setup.Frame();
    watch(TickOf(match) + kPerSecond);
    takeOut();
    // The second draw written after the step where the idle moves the head the most across the drop (the first draw's,
    // on its first step) over the steps either side, within one loop of the idle from here.
    const std::uint64_t dropAt = written.front() + 1;
    const Math::Vec3 drop = Math::Normalize(headAt(dropAt, 1) - headAt(dropAt, 0));
    // The loop of the idle the held set plays under the legs (the profile's first layer, standing still).
    const C::CharacterRig& character = *ShippedContent()->characters.Player().rig;
    C::BodyPoser poser = C::MakeBodyPoser(character);
    GYO::Engine::Animation::LayerFades fades;
    sim::AnimationInput still;
    still.holding = steady.holding;
    const GYO::Engine::Animation::PlanSample idle =
        C::ResolveBody(character, sim::Locomotion{}, still, fades, poser).layers.front().Entries().front().samples[0];
    const double idleSeconds = character.clips[character.binding.clips[idle.clip]].duration;
    const auto loop = static_cast<std::uint64_t>(std::ceil(idleSeconds * 1e9 / static_cast<double>(kStep)));
    std::uint64_t across = TickOf(match) + 1;
    float most = 0.0F;
    for (std::uint64_t t = across; t < TickOf(match) + 1 + loop; ++t) {
        const Math::Vec3 moved = headAt(t + 1, 0) - headAt(t - 1, 0);
        const float sideways = Math::Length(moved - drop * Math::Dot(moved, drop));
        if (sideways > most) {
            most = sideways;
            across = t;
        }
    }
    while (TickOf(match) < across) setup.Frame();
    takeOut();
    // The lag that fits every frame (none past a second).
    std::uint64_t lag = 0;
    float worst = std::numeric_limits<float>::max();
    for (std::uint64_t candidate = 0; candidate <= kPerSecond; ++candidate) {
        float fit = 0.0F;
        for (const Seen& frame : seen) fit = std::max(fit, apart(frame.head, frame.tick, candidate, stateAt));
        if (fit < worst) {
            worst = fit;
            lag = candidate;
        }
    }
    INFO("lag " << lag << " steps, worst " << worst << "; the idle moves the head across the drop up to " << most << " in two steps");
    // Standing: the weapon's set, not the character's own.
    const Seen& first = seen.front();
    const float fromSet = apart(first.head, first.tick, lag, standing);
    const float fromOwn = apart(first.head, first.tick, lag, standing, true);
    INFO("from the weapon's set " << fromSet << ", from the character's own " << fromOwn);
    CHECK_MESSAGE(fromSet < kSame, "[tp-client-set] the weapon's set, as the Match");
    CHECK_MESSAGE(fromOwn > kOtherSet, "[tp-client-set] not the character's own");
    // Every frame on the Match's pose at that one lag; lowered on each draw; back once out.
    CHECK_MESSAGE(worst < kSame, "[tp-client-lowered] each frame the Match's pose");
    for (std::size_t d = 0; d < drawn.size(); ++d) {
        const std::size_t end = d + 1 < drawn.size() ? drawn[d + 1] : seen.size();
        float lowered = 0.0F;
        for (std::size_t i = drawn[d]; i < end; ++i) lowered = std::max(lowered, apart(seen[i].head, seen[i].tick, lag, standing));
        INFO("draw " << d << " lowered by " << lowered);
        CHECK_MESSAGE(lowered > kLowered, "[tp-client-lowered] the head goes down while the weapon is taken out");
        CHECK_MESSAGE(apart(seen[end - 1].head, seen[end - 1].tick, lag, standing) < kSame, "[tp-client-lowered] back once out");
    }
}

// The Client carries each other player's fades of the animation profile from frame to frame, as the Match keeps them
// from step to step: a crouch brings the head down over several frames of the fade, not in one. (Made afresh each
// frame, the fades would hold nothing to fade from, and the head would drop at once.)
TEST_CASE("client: the other player's body fades from one rule to the next over frames, as the Match's does (pvp-profile)") {
    Setup setup;
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    K::World& client = setup.Client();
    const float clearance = setup.presentation->overhead.label->headClearanceMetres;
    const auto head = [&] { return client.Get<PC::Overhead>(rival)->anchor.y - clearance; };
    const float standing = head();
    PW::PlayerInput crouch;
    crouch.present = 1;
    crouch.yaw = setup.Sim().Get<PW::PlayerBody>(rival)->yaw;
    crouch.Hold(PW::kHoldCrouch, true);
    setup.otherInput = crouch;
    std::vector<float> heads;
    for (int i = 0; i < 120; ++i) {
        setup.Frame();
        heads.push_back(head());
    }
    const float crouched = heads.back();
    const float drop = standing - crouched;
    REQUIRE_MESSAGE(drop > 0.2F, "the crouch lowers the head: " << standing << " to " << crouched);
    // Frames whose head is well between the two (the idles' own motion is far under a twentieth of the drop).
    int between = 0;
    for (const float h : heads) {
        if (h < standing - 0.05F * drop && h > crouched + 0.05F * drop) ++between;
    }
    MESSAGE("the head drops " << drop << " m; frames between standing and crouched: " << between);
    CHECK_MESSAGE(between >= 3, "[pvp-client-fades-kept] the crouch fades in over frames");
}

TEST_CASE("client: overhead: the other player hit many times still has no health bar") {
    Setup setup;
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    for (int shot = 0; shot < 3; ++shot) {
        K::World& match = GameWorld(*setup.match);
        match.GetMut<PW::PlayerCombat>(rival)->hp -= 20'000;
        PW::ShotRecord record;
        record.tick = TickOf(match);
        record.kind = sim::ShotHitKind::Body;
        record.target = rival;
        record.part = PartNamed("body");
        record.damage = 20'000;
        *match.GetMut<PW::ShotRecord>(own) = record;
        setup.Frames(10);
    }
    REQUIRE(setup.Client().Get<PW::PlayerCombat>(rival)->hp < 100'000);
    const auto* label = setup.Client().Get<PC::Overhead>(rival);
    REQUIRE(label != nullptr);
    CHECK_MESSAGE(!label->health.has_value(), "[pvp-overhead-player-no-bar-hit]");
    CHECK(PartsOf(setup.Client(), rival).bar == 0);
}

TEST_CASE("client: overhead: turned away the name hides; the other player gone, its label goes") {
    // Seat rules that keep no seat (the shipped ones keep it until the game ends).
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, HoldContent(0.0));
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    K::World& client = setup.Client();
    const LabelParts parts = PartsOf(client, rival);
    REQUIRE(parts.name != 0);
    REQUIRE(NameShows(client, parts.name));
    // Half a turn: the other player is behind the camera.
    setup.Next().motions.push_back(I::MouseMotion{{std::numbers::pi_v<float> / 0.0025F, 0.0F}, {}});
    setup.Frames(2);
    CHECK_MESSAGE(!NameShows(client, parts.name), "[pvp-overhead-hidden-behind]");
    CHECK(client.Get<PC::Overhead>(rival) != nullptr);
    // Back again: shown.
    setup.Next().motions.push_back(I::MouseMotion{{-std::numbers::pi_v<float> / 0.0025F, 0.0F}, {}});
    setup.Frames(2);
    CHECK(NameShows(client, parts.name));
    // The other Client closes: its label's pieces go with it.
    auto* service = setup.other->Buffer().Find<N::NetService>();
    REQUIRE(service != nullptr);
    service->Close();
    service->Flush(service->Now(), N::Stamp{});
    setup.other.reset();
    setup.Frames(30);
    CHECK_FALSE(client.Alive(rival));
    CHECK_MESSAGE(PartsOf(client, rival).name == 0, "[pvp-overhead-gone] the name's piece went with the player");
}

// The name by the crosshair and the distance (overhead-ui-followup declaration 1.5-1.7, N5).
TEST_CASE("client: overhead: a name shows only while the crosshair rests on its player, lingers, then fades; smaller far away") {
    Setup setup;
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    K::World& client = setup.Client();
    const auto& s = setup.presentation->overhead;
    const LabelParts parts = PartsOf(client, rival);
    REQUIRE(parts.name != 0);
    REQUIRE_MESSAGE(NameShows(client, parts.name), "[pvp-overhead-aimed-shows] the crosshair on the other player");
    CHECK_MESSAGE(client.Get<T::Transform>(parts.name)->scale.x == doctest::Approx(1.0F), "[pvp-overhead-name-scale-near] 4 m: full size");
    // A little aside (0.35 rad): the other player is still on the picture, the crosshair beside it.
    setup.Next().motions.push_back(I::MouseMotion{{0.35F / 0.0025F, 0.0F}, {}});
    setup.Frames(2);
    REQUIRE(Expected(client, client.Get<PC::Overhead>(rival)->anchor).has_value());
    CHECK_MESSAGE(NameShows(client, parts.name), "[pvp-overhead-aim-linger] just after the crosshair left");
    setup.Frames(static_cast<int>((s.label->name->aimLingerSeconds + s.label->name->aimFadeSeconds) * 64) + 4);
    CHECK_MESSAGE(!NameShows(client, parts.name), "[pvp-overhead-unaimed-hides] seen, but not aimed at: no name");
    CHECK(client.Get<PC::Overhead>(rival) != nullptr);
    // Back on it: shown again.
    setup.Next().motions.push_back(I::MouseMotion{{-0.35F / 0.0025F, 0.0F}, {}});
    setup.Frames(2);
    CHECK_MESSAGE(NameShows(client, parts.name), "[pvp-overhead-aimed-again]");
    // Far away (still under the crosshair; the arena is 20 m across: the own player back to 6.5 m before its middle,
    // the other 13 m before it): smaller, by the distance from the eye to the label.
    {
        const GYO::Engine::Math::Vec3 forward = GroundForward(client);
        K::World& match = GameWorld(*setup.match);
        match.GetMut<PW::PlayerBody>(PW::OwnPlayer(setup.Sim()))->feet = GYO::Engine::Math::Vec3{5.0F, 0.0F, 10.0F} - forward * 6.5F;
        setup.Frames(30);
    }
    const K::EntityId far = RivalBefore(setup, 13.0F);
    REQUIRE(far == rival);
    REQUIRE(NameShows(client, parts.name));
    namespace C = GYO::Engine::Camera;
    GYO::Engine::Math::Vec3 eye{};
    for (const K::EntityId id : client.Entities()) {
        const auto* camera = client.Get<C::Camera>(id);
        if (camera != nullptr && camera->order == 0 && camera->active && client.Get<C::Camera3d>(id) != nullptr) {
            const auto& m = client.Get<T::GlobalTransform>(id)->matrix.values;
            eye = {m[12], m[13], m[14]};
        }
    }
    const float distance = GYO::Engine::Math::Distance(eye, client.Get<PC::Overhead>(rival)->anchor);
    REQUIRE(distance > s.label->name->scaleFullMetres);
    CHECK_MESSAGE(client.Get<T::Transform>(parts.name)->scale.x == doctest::Approx(object_fps_pvp::present::NameScale(distance, *s.label->name)),
                  "[pvp-overhead-name-scale-far] " << distance << " m");
    CHECK(client.Get<T::Transform>(parts.name)->scale.x < 1.0F);
}

// The kill of a shot the Match really judges (JudgeShots): the own player fires at the rival before it, one hit point
// left (overhead-ui-followup design review, pure review 6).
TEST_CASE("client: an own shot the Match judges to kill shows the kill's colour") {
    Setup setup;
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    const auto& marker = *setup.presentation->hitFeedback.hitMarker;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(v * 255.0F)); };
    GameWorld(*setup.match).GetMut<PW::PlayerCombat>(rival)->hp = 1;
    setup.Frames(5);
    I::MouseButtonInput click;
    click.button = I::MouseButton::Left;
    click.state = I::ButtonState::Pressed;
    click.position = {640.0F, 360.0F};
    setup.Next().buttons.push_back(click);
    setup.Frame();
    click.state = I::ButtonState::Released;
    setup.Next().buttons.push_back(click);
    bool kill = false;
    for (int i = 0; i < 60 && !kill; ++i) {
        setup.Frame();
        const auto color = HitMarkerColor(setup.Client());
        kill = color && color->r == byte(marker.kill->color[0]) && color->g == byte(marker.kill->color[1]) && color->b == byte(marker.kill->color[2]);
    }
    REQUIRE_MESSAGE(GameWorld(*setup.match).Get<PW::PlayerCombat>(rival)->life == sim::LifeState::Dead, "the Match judged the shot to kill");
    CHECK_MESSAGE(kill, "[pvp-kill-marker-judged] the kill's colour");
}

namespace {

// A whole Client (the program's Worlds, headless) against a real Gateway: the "network-room:" cases (their Gateway is
// the services' own, games/object_fps_pvp/services/stack/client_test.go).
struct NetworkClient final {
    TempDirectory directory;
    std::unique_ptr<GYO::Engine::Threads::WorkerPool> pool;
    std::unique_ptr<WA::WorkerPoolExecutor> executor;
    std::unique_ptr<O::Product> product;

    explicit NetworkClient(const GYO::Engine::OS::SocketAddress gateway, PC::ScreenChange first = LobbyFirst()) {
        auto started = GYO::Engine::Threads::WorkerPool::Start({.name = "network assets", .threadCount = 2});
        REQUIRE(static_cast<bool>(started));
        pool = std::make_unique<GYO::Engine::Threads::WorkerPool>(std::move(started).value());
        executor = std::make_unique<WA::WorkerPoolExecutor>(*pool);
        std::string error;
        auto presentation = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
        REQUIRE_MESSAGE(presentation.has_value(), error);
        PC::ClientOptions options{std::make_shared<PC::ClientContent>(PC::ClientContent{
                                      ShippedContent(), std::make_shared<const PC::PresentationContent>(std::move(*presentation)),
                                      ShippedMerchants(*ShippedContent()), {}}),
                                  0, 0, nullptr};
        O::ProductDescription description;
        description.name = "pvp-client";
        N::NetProductOptions net;
        object_fps_pvp::world::SetGameNet(net);
        net.role = N::NetRole::Client;
        description.options.Set(net);
        PC::ClientStart start;
        start.first = std::move(first);
        start.dataDirectory = directory.Utf8();
        start.config = ShippedClientConfig();
        start.gateway = gateway;
        description.options.Set(PC::PerformanceOverlayFor(start.settings));
        description.options.Set(start);
        BL::BootLogoOptions logo;
        logo.enabled = false;
        description.options.Set(logo);
        O::WorldDescription frame = PC::ClientFrameWorld(options, false);
        frame.build = [inner = std::move(frame.build)](O::WorldSetup& setup) {
            inner(setup);
            setup.Registrar().Resource<Pending>({.name = "test.Pending"});
            K::SystemOptions write;
            write.name = "test.WriteEvents";
            K::Mount mount;
            mount.schedule = std::string(O::DefaultSchedules::frame);
            mount.stage = std::string(O::DefaultSchedules::preUpdate);
            mount.before = {I::InputSet{}, W::WindowSet{}};
            write.mounts.push_back(std::move(mount));
            setup.Registrar().AddSystem<&WriteEvents>(std::move(write));
            setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
                Pending first;
                first.focus.push_back(W::WindowFocused{true, {}});
                first.sizes.push_back(W::WindowResized{{1280, 720}, 1.0F, {}});
                w.SetResource(std::move(first));
                return {};
            });
        };
        description.worlds.push_back(PC::ClientSoloWorld(options));
        description.worlds.push_back(PC::ClientSimWorld(options));
        description.worlds.push_back(std::move(frame));
        description.worlds.push_back(PC::ClientRenderWorld(false));
        description.configure = [](O::ProductSetup& setup) { PC::ConfigureClient(setup); };
        WA::AssetOptions assets;
        assets.contentRoot = PVP_CONTENT_ROOT;
        assets.executor = executor.get();
        description.options.Set(assets);
        auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
        REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
        product = std::move(built).value();
    }
    ~NetworkClient() {
        product.reset();
        executor.reset();
        pool.reset();
    }

    K::World& Frame() { return product->World("Frame").GetWorld(); }
    const PC::ScreenChange& Screen() { return product->Buffer().Find<PC::ScreenDirector>()->Current(); }
    // One frame, and the screen it asks for (between frames, as the program does).
    void Step() {
        auto ran = product->RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
        if (PC::ScreenChangeWanted(*product)) REQUIRE(static_cast<bool>(PC::ChangeScreen(*product)));
    }
    std::string Binding(const std::string_view id) {
        for (const K::EntityId e : Frame().Entities()) {
            const auto* bindings = Frame().Get<GYO::Engine::Ui::UiBindings>(e);
            if (bindings == nullptr) continue;
            const auto* value = bindings->Find(id);
            const auto* text = value != nullptr ? std::get_if<std::string>(value) : nullptr;
            if (text != nullptr) return *text;
        }
        return {};
    }
    std::vector<std::string> Lines(const std::string_view id, const std::string_view field = "line") {
        std::vector<std::string> lines;
        for (const K::EntityId e : Frame().Entities()) {
            const auto* bindings = Frame().Get<GYO::Engine::Ui::UiBindings>(e);
            const auto* value = bindings != nullptr ? bindings->Find(id) : nullptr;
            const auto* list = value != nullptr ? std::get_if<GYO::Engine::Ui::UiList>(value) : nullptr;
            if (list == nullptr) continue;
            for (const auto& item : list->items) {
                const auto found = item.fields.find(field);
                const auto* text = found != item.fields.end() ? std::get_if<std::string>(&found->second) : nullptr;
                if (text != nullptr) lines.push_back(*text);
            }
        }
        return lines;
    }
    bool Loaded() {
        for (const K::EntityId e : Frame().Entities()) {
            const auto* state = Frame().Get<GYO::Engine::Ui::UiRootState>(e);
            const auto* root = Frame().Get<GYO::Engine::Ui::UiRoot>(e);
            if (state != nullptr && state->shown && root != nullptr && root->acceptsInput) return true;
        }
        return false;
    }
    void Key(const I::KeyCode code) { Frame().ResourceMut<Pending>()->keys.push_back(::Key(code)); }
    void Focus(const bool focused) { Frame().ResourceMut<Pending>()->focus.push_back(W::WindowFocused{focused, {}}); }
    // The pointer to (x, y) of the 1280 x 720 window, and the left button pressed (released: false) there.
    void Mouse(const float x, const float y, const bool pressed) {
        Pending& pending = *Frame().ResourceMut<Pending>();
        pending.moves.push_back(I::CursorMoved{{x, y}, {}});
        I::MouseButtonInput button;
        button.button = I::MouseButton::Left;
        button.state = pressed ? I::ButtonState::Pressed : I::ButtonState::Released;
        button.position = {x, y};
        pending.buttons.push_back(button);
    }
};

// A frame of a Client, every 10 ms of real time, until done or the time is up.
template <class Done>
bool RunUntil(NetworkClient& client, const Done& done, const double seconds) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    while (std::chrono::steady_clock::now() < until) {
        if (done()) return true;
        client.Step();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return done();
}

// A key, and two frames for it to be read.
void Press(NetworkClient& client, const I::KeyCode code) {
    client.Key(code);
    client.Step();
    client.Step();
}

// Both Clients a frame each, every 10 ms of real time, until done or the time is up; the time it took.
template <class Done>
std::optional<double> RunBoth(NetworkClient& a, NetworkClient& b, const Done& done, const double seconds) {
    const auto begin = std::chrono::steady_clock::now();
    const auto until = begin + std::chrono::duration<double>(seconds);
    while (std::chrono::steady_clock::now() < until) {
        if (done()) return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        a.Step();
        b.Step();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if (done()) return seconds;
    return std::nullopt;
}

} // namespace

TEST_CASE("network: through the Gateway: a room made, readied and started, played in the Match, evacuated; the save is read") {
    const char* address = std::getenv("GYO_PVP_GATEWAY");
    if (address == nullptr) {
        MESSAGE("GYO_PVP_GATEWAY is not set: nothing to run against");
        return;
    }
    const auto gateway = PC::ParseMatchAddress(address);
    REQUIRE(gateway.has_value());
    NetworkClient client(*gateway);
    const auto loaded = [&] { return client.Loaded(); };
    REQUIRE_MESSAGE(RunUntil(client, [&] { return client.Binding("record").find("戦績：") == 0 && client.Binding("record") != "戦績：—"; }, 20),
                    "the lobby read the record: " << client.Binding("record") << " / " << client.Binding("notice"));
    const std::string before = client.Binding("record");
    REQUIRE(RunUntil(client, loaded, 20));
    // The page "create" (N; its focus is on 作成). The third map (the map's ▶, the second Tab, twice): a field, whose game
    // writes the save (the safehouse and the training ground before it do not: safehouse phase 1 declaration, T); then on
    // to 作成.
    Press(client, I::KeyCode::N);
    for (int i = 0; i < 2; ++i) Press(client, I::KeyCode::Tab);
    Press(client, I::KeyCode::Enter);
    Press(client, I::KeyCode::Enter);
    REQUIRE_MESSAGE(RunUntil(client, [&] { return client.Binding("map") == MapLabel("pvp_corners_v1"); }, 5), client.Binding("map"));
    for (int i = 0; i < 4; ++i) Press(client, I::KeyCode::Tab);
    Press(client, I::KeyCode::Enter);
    REQUIRE_MESSAGE(RunUntil(client, [&] { return client.Screen().screen == PC::Screen::Room; }, 20), client.Binding("status"));
    REQUIRE(RunUntil(client, loaded, 20));
    // (the first read of the room says it is this player's: 開始 is there for the Tab)
    REQUIRE_MESSAGE(RunUntil(client, [&] { return client.Binding("member_count") == "1"; }, 20), client.Binding("status"));
    Press(client, I::KeyCode::Enter);
    REQUIRE_MESSAGE(RunUntil(client, [&] { return client.Binding("ready") == "準備をやめる"; }, 20), client.Binding("status"));
    Press(client, I::KeyCode::Tab);
    Press(client, I::KeyCode::Enter);
    REQUIRE_MESSAGE(RunUntil(client, [&] { return client.Screen().screen == PC::Screen::MultiGame; }, 40), "started: " << client.Binding("status"));
    N::NetService& net = *client.product->Buffer().Find<N::NetService>();
    REQUIRE_MESSAGE(RunUntil(client, [&] { return PC::StatusOf(client.Frame()).playing; }, 40),
                    "[pvp-gw-e2e-playing] the own player came from the Match: " << PC::StatusOf(client.Frame()).endReason << " / screen "
                        << static_cast<int>(client.Screen().screen) << " (" << client.Screen().status << ") / session " << (net.Client() != nullptr)
                        << " / link failures " << net.LinkFailures() << " / target "
                        << HasResource<N::NetConnectTarget>(client.product->World("Sim").GetWorld()) << " / connected "
                        << PC::StatusOf(client.Frame()).connected);
    // The match starts (this Client was the room's one member, and it is ready): the loading screen goes.
    REQUIRE_MESSAGE(RunUntil(client, [&] { return PC::StatusOf(client.Frame()).started; }, 20), "[pvp-gw-e2e-started]");
    // Leave (Esc: the pause; Enter on この対戦を離れる, its third button, then on 離れる, the confirmation's second): the save is
    // written, the Match lets the player go, the room is left, the connection closes.
    for (int i = 0; i < 3; ++i) client.Step();
    Press(client, I::KeyCode::Escape);
    for (int i = 0; i < 3; ++i) client.Step();
    for (int i = 0; i < 2; ++i) Press(client, I::KeyCode::Tab);
    Press(client, I::KeyCode::Enter);
    for (int i = 0; i < 3; ++i) client.Step();
    Press(client, I::KeyCode::Tab);
    Press(client, I::KeyCode::Enter);
    REQUIRE_MESSAGE(RunUntil(client, [&] { return client.Screen().screen == PC::Screen::Lobby; }, 5), "[pvp-gw-e2e-evacuated]");
    CHECK_MESSAGE(RunUntil(client, [&] { return client.Binding("record").find("出撃 1 回") != std::string::npos; }, 40),
                  "[pvp-gw-e2e-saved] the record after one game: " << client.Binding("record") << " (before: " << before << ")");
}

TEST_CASE("network-room: A plays alone on the big map, then B joins A's room; A gets ready at once, and stays ready") {
    const char* address = std::getenv("GYO_PVP_GATEWAY");
    if (address == nullptr) {
        MESSAGE("GYO_PVP_GATEWAY is not set: nothing to run against");
        return;
    }
    const auto gateway = PC::ParseMatchAddress(address);
    REQUIRE(gateway.has_value());
    // As the player did: A from the menu, B in the lobby.
    NetworkClient a(*gateway, PC::ScreenChange{});
    NetworkClient b(*gateway);
    const auto press = [&](NetworkClient& who, const I::KeyCode code) {
        who.Key(code);
        REQUIRE(RunBoth(a, b, [] { return false; }, 0.03) == std::nullopt);
    };
    // A plays a single player game on the 250 m map first (the menu's first button; the room's map, the fifth
    // installed one; 開始), gives it up (Esc, 撤離せずに戻る: that map has extraction points, so back in the room), goes
    // back to the menu (Esc) and on to the lobby (the menu's second button).
    REQUIRE(RunBoth(a, b, [&] { return a.Loaded(); }, 20).has_value());
    press(a, I::KeyCode::Enter);
    REQUIRE(RunBoth(a, b, [&] { return a.Screen().screen == PC::Screen::SoloRoom && a.Loaded(); }, 20).has_value());
    press(a, I::KeyCode::Tab);
    for (int i = 0; i < 4; ++i) press(a, I::KeyCode::Enter);
    REQUIRE(a.Binding("map") == MapLabel("kiriyu_extraction_250m"));
    for (int i = 0; i < 3; ++i) press(a, I::KeyCode::Tab);
    press(a, I::KeyCode::Enter);
    REQUIRE(a.Screen().screen == PC::Screen::SoloGame);
    REQUIRE_MESSAGE(RunBoth(a, b, [&] { return PC::StatusOf(a.Frame()).started && PC::StatusOf(a.Frame()).ready; }, 60).has_value(),
                    "the single player game began");
    REQUIRE(!RunBoth(a, b, [] { return false; }, 1).has_value());
    press(a, I::KeyCode::Escape);
    REQUIRE(RunBoth(a, b, [&] { return a.Loaded(); }, 5).has_value());
    for (int i = 0; i < 2; ++i) press(a, I::KeyCode::Tab);
    press(a, I::KeyCode::Enter);
    REQUIRE_MESSAGE(RunBoth(a, b, [&] { return a.Screen().screen == PC::Screen::SoloRoom && a.Loaded(); }, 20).has_value(), a.Binding("status"));
    press(a, I::KeyCode::Escape);
    REQUIRE_MESSAGE(RunBoth(a, b, [&] { return a.Screen().screen == PC::Screen::Menu && a.Loaded(); }, 20).has_value(), a.Binding("status"));
    press(a, I::KeyCode::Tab);
    press(a, I::KeyCode::Enter);
    REQUIRE(RunBoth(a, b, [&] { return a.Screen().screen == PC::Screen::Lobby && a.Loaded() && b.Loaded() && a.Binding("notice").empty(); }, 20)
                .has_value());
    // A makes a room (N: the page "create", its focus on 作成), on the training ground (the second map: the map's ▶).
    press(a, I::KeyCode::N);
    for (int i = 0; i < 2; ++i) press(a, I::KeyCode::Tab);
    press(a, I::KeyCode::Enter);
    REQUIRE(a.Binding("map") == MapLabel("pvp_training_v1"));
    for (int i = 0; i < 4; ++i) press(a, I::KeyCode::Tab);
    press(a, I::KeyCode::Enter);
    REQUIRE_MESSAGE(RunBoth(a, b, [&] { return a.Screen().screen == PC::Screen::Room && a.Loaded(); }, 20).has_value(), a.Binding("status"));
    // B joins it (Enter on the first row, the room picked: the only one).
    REQUIRE_MESSAGE(RunBoth(a, b, [&] { return !b.Lines("rooms", "number").empty(); }, 20).has_value(), b.Binding("notice"));
    press(b, I::KeyCode::Enter);
    REQUIRE_MESSAGE(RunBoth(a, b, [&] { return b.Screen().screen == PC::Screen::Room && b.Loaded(); }, 20).has_value(), b.Binding("status"));
    // A sees B: then A gets ready at once.
    REQUIRE_MESSAGE(RunBoth(a, b, [&] { return a.Binding("member_count") == "2"; }, 20).has_value(), a.Binding("status"));
    // As the player does: clicks on 準備する (the room canvas's first button, at 48..352 x 511..551 of this window), several times,
    // each a press and a release a few frames apart; each time A's choice reaches the room and stays.
    const auto aReady = [&] {
        for (const K::EntityId e : b.Frame().Entities()) {
            const auto* bindings = b.Frame().Get<GYO::Engine::Ui::UiBindings>(e);
            const auto* value = bindings != nullptr ? bindings->Find("members") : nullptr;
            if (value == nullptr) continue;
            for (const auto& plate : std::get<GYO::Engine::Ui::UiList>(*value).items) {
                if (std::get<std::string>(plate.fields.at("tag")) == "部屋主") return std::get<bool>(plate.fields.at("ready"));
            }
        }
        return false;
    };
    for (int round = 0; round < 6; ++round) {
        const bool want = round % 2 == 0;
        // From the click (the UI acts on the release): A's ready call, as A kept it, and the room as B reads it.
        (void)a.Frame().ResourceMut<PC::GatewayClient>()->TakeCalls();
        // The player comes to A's window from B's.
        b.Focus(false);
        a.Focus(true);
        // Pressed in one frame, released in the next (picking's click goes to the hover of the frame before).
        a.Mouse(200.0F, 531.0F, true);
        a.Step();
        b.Step();
        a.Mouse(200.0F, 531.0F, false);
        std::optional<std::int64_t> readyCall;
        const auto sent = [&] {
            for (const PC::GatewayCallRecord& call : a.Frame().ResourceMut<PC::GatewayClient>()->TakeCalls()) {
                if (call.tag == "ready" && !call.session) {
                    CHECK_MESSAGE(call.status == 200, "[pvp-room-ready-quick] round " << round << ": " << call.status << " " << call.errorCode);
                    readyCall = call.waited + call.took;
                }
            }
            return readyCall.has_value();
        };
        REQUIRE_MESSAGE(RunBoth(a, b, sent, 5).has_value(), "[pvp-room-ready-quick] round " << round << ": A's ready call was not answered");
        MESSAGE("round " << round << ": A's ready call answered " << static_cast<double>(*readyCall) / 1e9 << " s after it was asked");
        CHECK_MESSAGE(*readyCall < 500'000'000, "[pvp-room-ready-quick] round " << round);
        const auto took = RunBoth(a, b, [&] { return a.Binding("ready") == (want ? "準備をやめる" : "準備する") && aReady() == want; }, 10);
        REQUIRE_MESSAGE(took.has_value(), "[pvp-room-ready-quick] round " << round << ": A's choice never reached the room: A shows '"
                                                                          << a.Binding("ready") << "', status '" << a.Binding("status") << "'");
        bool turned = false;
        RunBoth(a, b, [&] { turned = turned || a.Binding("ready") != (want ? "準備をやめる" : "準備する") || aReady() != want; return false; }, 2);
        CHECK_MESSAGE(!turned, "[pvp-room-ready-stays] round " << round << ": A's choice turned back");
        // ... and goes back to B's.
        a.Focus(false);
        b.Focus(true);
    }
}

// The targets' labels and what is drawn standing between (overhead-ui declaration section 5 C4, C5), in the shipped
// survival on pvp_arena: targets 101 (2.5, 0, 16) and 102 (8, 0, 16), engaged, no name, 150 points; 103 (15, 0, 16),
// always, named, 600 points; the door (scene id 1) at the hinge (14, 0, 4), its leaf along +X, 2.1 m high.
namespace {

constexpr K::EntityId kSmallTarget = PW::SceneEntity(101);
constexpr K::EntityId kBigTarget = PW::SceneEntity(103);
constexpr K::EntityId kArenaDoor = PW::SceneEntity(1);

// The own player, its view turned to +Z (TurnTo), `metres` before `at` along it.
void StandBefore(Setup& setup, const GYO::Engine::Math::Vec3 at, const float metres) {
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    REQUIRE(TurnTo(setup, GameWorld(*setup.match), own, 0.0F));
    GameWorld(*setup.match).GetMut<PW::PlayerBody>(own)->feet = {at.x, 0.0F, at.z - metres};
    setup.Frames(60);
}
// The other player `metres` beyond `at` along the own player's look.
K::EntityId RivalBeyond(Setup& setup, const GYO::Engine::Math::Vec3 at, const float metres) {
    const K::EntityId rival = PlayerOf(GameWorld(*setup.match), 2);
    REQUIRE(rival != 0);
    GameWorld(*setup.match).GetMut<PW::PlayerBody>(rival)->feet = {at.x, 0.0F, at.z + metres};
    setup.Frames(60);
    return rival;
}

// A bar's fill (its second rectangle): its width, or none when it draws no fill.
std::optional<float> FillWidth(const R::Shape2d& bar) {
    if (bar.vertices.size() < 8) return std::nullopt;
    float low = bar.vertices[4].position.x, high = low;
    for (std::size_t i = 4; i < 8; ++i) {
        low = std::min(low, bar.vertices[i].position.x);
        high = std::max(high, bar.vertices[i].position.x);
    }
    return high - low;
}

void Judged(Setup& setup, const K::EntityId target, const std::uint32_t damage) {
    K::World& match = GameWorld(*setup.match);
    match.GetMut<PW::TargetState>(target)->hp -= damage;
    PW::ShotRecord record;
    record.tick = TickOf(match);
    record.kind = sim::ShotHitKind::World;
    record.target = target;
    record.distance = 3.0F;
    *match.GetMut<PW::ShotRecord>(PW::OwnPlayer(setup.Sim())) = record;
}

} // namespace

TEST_CASE("client: overhead: a target's bar shows once the own shot hits it, by its health, with the hit marker, and fades") {
    Setup setup;
    setup.Shown();
    StandBefore(setup, {2.5F, 0.0F, 16.0F}, 3.0F);
    K::World& client = setup.Client();
    const auto* label = client.Get<PC::Overhead>(kSmallTarget);
    REQUIRE_MESSAGE(label != nullptr, "[pvp-overhead-target] a target has a label");
    CHECK(label->label.empty());
    REQUIRE(label->health.has_value());
    CHECK(*label->health == 1.0F);
    CHECK(label->bar == object_fps_pvp::present::OverheadPolicy::Engaged);
    const PW::TargetShape& shape = *client.Get<PW::TargetShape>(kSmallTarget);
    CHECK_MESSAGE(label->anchor.y > shape.at.y + shape.size.y, "over its top");
    // Its box is drawn: mesh_render draws a Mesh3d that has a GlobalTransform.
    CHECK(client.Get<R::Mesh3d>(kSmallTarget) != nullptr);
    CHECK_MESSAGE(client.Get<T::GlobalTransform>(kSmallTarget) != nullptr, "[pvp-target-drawn] the target's box has its GlobalTransform");
    LabelParts parts = PartsOf(client, kSmallTarget);
    REQUIRE(parts.bar != 0);
    CHECK_MESSAGE(client.Get<R::Shape2d>(parts.bar)->vertices.empty(), "[pvp-overhead-target-engaged] not hit: no bar");
    CHECK(parts.name == 0);
    CHECK_FALSE(HitMarkerColor(client).has_value());
    // The own shot hits it (the Match's judgement and the target's state, as JudgeShots and DamageTargets write them).
    Judged(setup, kSmallTarget, 25'000);
    bool marked = false;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] {
                        marked = marked || HitMarkerColor(client).has_value();
                        return !client.Get<R::Shape2d>(parts.bar)->vertices.empty();
                    }),
                    "[pvp-overhead-target-hit] the own hit shows its bar");
    setup.Frames(5);
    marked = marked || HitMarkerColor(client).has_value();
    CHECK_MESSAGE(marked, "[pvp-overhead-target-marker] a hit on a target shows the hit marker");
    const auto& s = setup.presentation->overhead;
    const auto width = FillWidth(*client.Get<R::Shape2d>(parts.bar));
    REQUIRE(width.has_value());
    CHECK_MESSAGE(*width == doctest::Approx(s.label->bar->widthPixels * 125.0F / 150.0F).epsilon(0.01), "[pvp-overhead-target-fraction] " << *width);
    // After its hold and its fade: gone.
    setup.Frames(static_cast<int>((s.engaged->holdSeconds + s.engaged->fadeSeconds) * 64.0) + 16);
    CHECK_MESSAGE(client.Get<R::Shape2d>(parts.bar)->vertices.empty(), "[pvp-overhead-target-fade] the bar went");
    // Hit again; the Match stops sending its state (net's NotReceiving at the Sim World): only what has no state, no bar.
    Judged(setup, kSmallTarget, 25'000);
    REQUIRE(FramesUntil(setup, [&] { return !client.Get<R::Shape2d>(parts.bar)->vertices.empty(); }));
    setup.Sim().Insert(kSmallTarget, GYO::Engine::Net::NotReceiving{});
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return client.Get<PW::TargetState>(kSmallTarget) == nullptr; }),
                    "[pvp-overhead-target-no-state] not sent: the picture has no state");
    setup.Frames(2);
    CHECK_MESSAGE(!client.Get<PC::Overhead>(kSmallTarget)->health.has_value(), "[pvp-overhead-target-no-state] no state: no bar");
    CHECK(client.Get<R::Shape2d>(PartsOf(client, kSmallTarget).bar)->vertices.empty());
    CHECK_MESSAGE(client.Get<R::Mesh3d>(kSmallTarget) != nullptr, "it stands as it was");
}

TEST_CASE("client: overhead: an always target shows its name and its bar before any hit") {
    Setup setup;
    setup.Shown();
    StandBefore(setup, {15.0F, 0.0F, 16.0F}, 3.0F);
    K::World& client = setup.Client();
    const auto* label = client.Get<PC::Overhead>(kBigTarget);
    REQUIRE(label != nullptr);
    CHECK_MESSAGE(label->label == "大きな的", "[pvp-overhead-target-name] " << label->label);
    CHECK(label->bar == object_fps_pvp::present::OverheadPolicy::Always);
    const LabelParts parts = PartsOf(client, kBigTarget);
    REQUIRE(parts.name != 0);
    REQUIRE(parts.bar != 0);
    CHECK_MESSAGE(NameShows(client, parts.name), "[pvp-overhead-target-always] its name");
    const auto width = FillWidth(*client.Get<R::Shape2d>(parts.bar));
    REQUIRE_MESSAGE(width.has_value(), "[pvp-overhead-target-always] its bar, full");
    CHECK(*width == doctest::Approx(setup.presentation->overhead.label->bar->widthPixels).epsilon(0.01));
    // Broken (the Match's state): drawn darker.
    const R::Color8 whole = client.Get<R::Mesh3d>(kBigTarget)->color;
    GameWorld(*setup.match).GetMut<PW::TargetState>(kBigTarget)->hp = 0;
    GameWorld(*setup.match).GetMut<PW::TargetState>(kBigTarget)->brokenTick = TickOf(GameWorld(*setup.match));
    REQUIRE(FramesUntil(setup, [&] { return client.Get<PW::TargetState>(kBigTarget)->brokenTick != 0; }));
    CHECK_MESSAGE(client.Get<R::Mesh3d>(kBigTarget)->color.r < whole.r, "[pvp-target-broken-drawn] darker while broken");
}

// A target's name by the crosshair, its bar not (overhead-ui-followup declaration 1.7, N6).
TEST_CASE("client: overhead: a target's name shows only when aimed at; its bar shows as before, aimed at or not") {
    Setup setup;
    setup.Shown();
    K::World& client = setup.Client();
    // 6 m before the big target and 2.5 m aside: on the picture, the crosshair beside it.
    StandBefore(setup, {12.5F, 0.0F, 16.0F}, 6.0F);
    const LabelParts big = PartsOf(client, kBigTarget);
    REQUIRE(big.name != 0);
    REQUIRE(big.bar != 0);
    REQUIRE(Expected(client, client.Get<PC::Overhead>(kBigTarget)->anchor).has_value());
    CHECK_MESSAGE(!NameShows(client, big.name), "[pvp-overhead-target-unaimed] not aimed at: no name");
    CHECK_MESSAGE(FillWidth(*client.Get<R::Shape2d>(big.bar)).has_value(), "[pvp-overhead-target-bar-unaimed] the always bar shows");
    // An engaged target (102, at (8, 0, 16): on the picture) hit while not aimed at: its bar shows.
    constexpr K::EntityId kMiddleTarget = PW::SceneEntity(102);
    Judged(setup, kMiddleTarget, 20'000);
    REQUIRE(FramesUntil(setup, [&] {
        const LabelParts small = PartsOf(client, kMiddleTarget);
        return small.bar != 0 && FillWidth(*client.Get<R::Shape2d>(small.bar)).has_value();
    }));
    // Straight before the big target: its name.
    StandBefore(setup, {15.0F, 0.0F, 16.0F}, 6.0F);
    CHECK_MESSAGE(NameShows(client, big.name), "[pvp-overhead-target-aimed] aimed at: its name");
}

// The crosshair stops at what is drawn in front (overhead-ui-followup declaration 1.5, R-a), and a target broken by an
// own shot is a kill (2.2).
TEST_CASE("client: overhead: a nameless target in front holds the crosshair; an own shot that breaks a target is a kill") {
    Setup setup;
    setup.Shown();
    K::World& client = setup.Client();
    // The rival 1.5 m behind target 101 (1.8 m high, no name), the own player 6 m before it: the crosshair (1.6 m up)
    // meets the target; the label over the rival's head stands above the target's top, in sight.
    const GYO::Engine::Math::Vec3 small{2.5F, 0.0F, 16.0F};
    StandBefore(setup, small, 6.0F);
    const K::EntityId rival = RivalBeyond(setup, small, 1.5F);
    REQUIRE(client.Get<PC::Overhead>(rival) != nullptr);
    const LabelParts parts = PartsOf(client, rival);
    REQUIRE(parts.name != 0);
    REQUIRE(Expected(client, client.Get<PC::Overhead>(rival)->anchor).has_value());
    CHECK_MESSAGE(!NameShows(client, parts.name), "[pvp-overhead-aim-blocked] the target in front holds the crosshair");
    // The own shot breaks target 101: the kill's colour.
    const auto& marker = *setup.presentation->hitFeedback.hitMarker;
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(v * 255.0F)); };
    K::World& match = GameWorld(*setup.match);
    const std::uint32_t whole = match.Get<PW::TargetState>(kSmallTarget)->hp;
    Judged(setup, kSmallTarget, whole);
    match.GetMut<PW::TargetState>(kSmallTarget)->brokenTick = TickOf(match);
    bool kill = false;
    for (int i = 0; i < 20 && !kill; ++i) {
        setup.Frame();
        const auto color = HitMarkerColor(client);
        kill = color && color->r == byte(marker.kill->color[0]) && color->g == byte(marker.kill->color[1]) && color->b == byte(marker.kill->color[2]);
    }
    CHECK_MESSAGE(kill, "[pvp-kill-target-client] a broken target is a kill");
}

// The playtest of 2026-12-06: an own shot at a broken target showed the hit marker. Fired by the own click and judged by
// the Match (JudgeShots): a broken target shows none; whole again, it does.
TEST_CASE("client: overhead: an own shot at a broken target shows no hit marker; whole again, it does") {
    Setup setup;
    setup.Shown();
    K::World& client = setup.Client();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    StandBefore(setup, {2.5F, 0.0F, 16.0F}, 3.0F);
    setup.Frames(30);
    // A click fires; the marker is watched while the Match's judgement reaches the Client.
    const auto fire = [&] {
        const std::uint32_t shots = match.Get<PW::PlayerCombat>(own)->shots;
        I::MouseButtonInput click;
        click.button = I::MouseButton::Left;
        click.position = {640.0F, 360.0F};
        bool marked = false;
        for (const I::ButtonState state : {I::ButtonState::Pressed, I::ButtonState::Released}) {
            click.state = state;
            setup.Next().buttons.push_back(click);
            setup.Frame();
            marked = marked || HitMarkerColor(client).has_value();
        }
        for (int i = 0; i < 30; ++i) {
            setup.Frame();
            marked = marked || HitMarkerColor(client).has_value();
        }
        REQUIRE(match.Get<PW::PlayerCombat>(own)->shots == shots + 1);
        return marked;
    };
    // Broken at the Match.
    match.GetMut<PW::TargetState>(kSmallTarget)->hp = 0;
    REQUIRE(FramesUntil(setup, [&] { return client.Get<PW::TargetState>(kSmallTarget)->brokenTick != 0; }));
    // The marker of any earlier hit faded (64 frames a second here).
    setup.Frames(static_cast<int>(setup.presentation->hitFeedback.hitMarker->seconds * 64) + 4);
    REQUIRE_FALSE(HitMarkerColor(client).has_value());
    CHECK_MESSAGE(!fire(), "[pvp-target-broken-no-marker] a shot at a broken target shows no hit marker");
    CHECK(match.Get<PW::ShotRecord>(own)->target == 0);
    // Whole again after its reset time: a shot at it shows the marker.
    REQUIRE(FramesUntil(setup, [&] { return client.Get<PW::TargetState>(kSmallTarget)->brokenTick == 0; }, 600));
    setup.Frames(30);
    CHECK_MESSAGE(fire(), "[pvp-target-reset-marker] whole again: a shot at it shows the hit marker");
    CHECK(match.Get<PW::ShotRecord>(own)->target == kSmallTarget);
}

TEST_CASE("client: overhead: what is drawn hides a name: a shut door, a target; the door's picture swung open shows it") {
    Setup setup;
    setup.Shown();
    K::World& client = setup.Client();
    // The rival 2 m beyond the shut door, the own player 2 m before it.
    const GYO::Engine::Math::Vec3 door{14.5F, 0.0F, 4.0F};
    StandBefore(setup, door, 2.0F);
    const K::EntityId rival = RivalBeyond(setup, door, 2.0F);
    REQUIRE(client.Get<PC::Overhead>(rival) != nullptr);
    const LabelParts parts = PartsOf(client, rival);
    REQUIRE(parts.name != 0);
    CHECK_MESSAGE(!NameShows(client, parts.name), "[pvp-overhead-door-hides] the shut door stands between");
    // Opened at the Match: while the picture swings it still stands between at first, then the name shows.
    const auto shown = [&]() -> const PC::ShownDoor& { return client.Resource<PC::ClientDoors>()->doors.at(kArenaDoor); };
    GameWorld(*setup.match).GetMut<PW::DoorState>(kArenaDoor)->open = 1;
    REQUIRE(FramesUntil(setup, [&] { return shown().state && shown().state->open == 1; }));
    CHECK_MESSAGE(shown().turned < 0.5F, "the picture has only begun to swing");
    CHECK_MESSAGE(!NameShows(client, parts.name), "[pvp-overhead-door-drawn] as the door is drawn, not as its state says");
    REQUIRE(FramesUntil(setup, [&] { return shown().turned == 1.0F; }));
    setup.Frames(2);
    CHECK_MESSAGE(NameShows(client, parts.name), "[pvp-overhead-door-open-shows] swung open, the name shows");
    // Behind the pillar in the middle of the map: hidden (the walls come from the Sim World's picture).
    const GYO::Engine::Math::Vec3 pillar{10.5F, 0.0F, 10.5F};
    StandBefore(setup, pillar, 3.5F);
    RivalBeyond(setup, pillar, 2.5F);
    CHECK_MESSAGE(!NameShows(client, PartsOf(client, rival).name), "[pvp-overhead-wall-hides] the map's wall stands between");
    // Behind the big target (2.4 m high): hidden.
    const GYO::Engine::Math::Vec3 big{15.0F, 0.0F, 16.0F};
    StandBefore(setup, big, 3.0F);
    RivalBeyond(setup, big, 2.0F);
    CHECK_MESSAGE(!NameShows(client, PartsOf(client, rival).name), "[pvp-overhead-target-hides] a target stands between");
}

// The monsters at the Client (monster-body declaration 10.1, K11 and K12): the Match's, shown on the other players'
// timeline, with the own shots' marker and sound, and K13: another kind as its own data says. pvp_arena with one
// hooded spirit, made tall enough for a level look to meet its core (its body 2.4 m, its core at the eye's height), or
// with one totem, a kind of the tests' own.
namespace {

constexpr GYO::Engine::Math::Vec3 kMonsterAt{2.5F, 0.0F, 12.0F};

// beside: another spawn, five metres to its side (empty: none).
std::shared_ptr<const PW::GameContent> MonsterContent(const std::string& spawn, const std::string& beside = {}) {
    const ContentFolder folder;
    folder.Kind("hooded_spirit", R"({"version": 9, "body": {"height": 2.4, "radius": 0.5, "eye_height": 1.6},
        "health": {"maximum_hp": 150, "parts": [{"name": "body", "permille": 1000}, {"name": "core", "permille": 2000, "critical": true}]},
        "remains_seconds": 1, "blocks": {"body": [0.2, 0.2, 0.3], "core": [1, 0.4, 0]}})",
                R"({"version": 2, "shapes": [
        {"part": "body", "kind": "box", "offset": [0, 1.2, 0], "half": [0.5, 1.2, 0.5]},
        {"part": "core", "kind": "box", "offset": [0, 1.6, 0.5], "half": [0.15, 0.15, 0.1]}]})");
    folder.Kind("totem", R"({"version": 9, "body": {"height": 2.6, "radius": 0.3, "eye_height": 1.6},
        "health": {"maximum_hp": 400, "parts": [{"name": "base", "permille": 500}, {"name": "mask", "permille": 1000, "critical": true},
            {"name": "crown", "permille": 0}]},
        "remains_seconds": 1, "blocks": {"base": [0, 0.5, 0], "mask": [0.5, 0.5, 0.5], "crown": [0.5, 0.5, 0]}})",
                R"({"version": 2, "shapes": [
        {"part": "base", "kind": "box", "offset": [0, 0.6, 0], "half": [0.3, 0.6, 0.3]},
        {"part": "mask", "kind": "box", "offset": [0, 1.6, 0], "half": [0.3, 0.4, 0.3]},
        {"part": "crown", "kind": "box", "offset": [0, 2.3, 0], "half": [0.2, 0.3, 0.2]}]})");
    folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "hooded_spirit", "totem"]})");
    folder.Write("spawns/totem.json", R"({"version": 1, "id": "totem", "character": "totem"})");
    folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["hooded_spirit.json", "totem.json"]})");
    std::string error;
    auto loaded = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(loaded.has_value(), error);
    auto copy = std::make_shared<PW::GameContent>(*ShippedContent());
    copy->characters = std::move(loaded->characters);
    copy->characterDigest = loaded->characterDigest;
    copy->monsterSpawns = std::move(loaded->monsterSpawns);
    std::string objects = R"({"id": 701, "set": "monsters", "data": {
        "at": [2.5, 0, 12], "yaw": 3.14159265, "spawn": ")" + spawn + R"(", "respawn": {"seconds": 2}}})";
    if (!beside.empty()) objects += R"(, {"id": 702, "set": "monsters", "data": {"at": [7.5, 0, 12], "yaw": 3.14159265, "spawn": ")" + beside + R"("}})";
    auto scene = PW::ParseScene(R"({"version": 1, "id": "room", "objects": [)" + objects + "]}",
                                copy->kinds, PW::SceneTables{PW::ItemTables{copy->weapons, copy->items}, copy->loot, copy->monsterSpawns}, error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    copy->scenes.at(0) = std::move(*scene);
    return copy;
}
std::shared_ptr<const PW::GameContent> WithMonster() {
    static const std::shared_ptr<const PW::GameContent> content = MonsterContent("hooded_spirit");
    return content;
}
// The one monster of a World (0: none).
K::EntityId MonsterOf(K::World& world) {
    const auto ids = world.Keys<PW::MonsterHealth>();
    return ids.empty() ? K::EntityId{0} : *ids.begin();
}
// The own player three metres before the monster, its look level at it.
struct MonsterSetup final {
    Setup setup;
    K::EntityId monster = 0;
    K::EntityId own = 0;
    explicit MonsterSetup(std::shared_ptr<const PW::GameContent> content = WithMonster())
        : setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, std::move(content)) {
        setup.Shown();
        StandBefore(setup, kMonsterAt, 3.0F);
        own = PW::OwnPlayer(setup.Sim());
        monster = MonsterOf(Match());
        REQUIRE(monster != 0);
        REQUIRE(FramesUntil(setup, [&] { return setup.Client().Get<PW::MonsterHealth>(monster) != nullptr; }));
    }
    K::World& Match() { return GameWorld(*setup.match); }
    // A click; the marker's colours seen while the Match's judgement reaches the Client.
    std::vector<R::Color8> Click(const int frames = 40, const std::function<void()>& eachFrame = {}) {
        std::vector<R::Color8> seen;
        I::MouseButtonInput click;
        click.button = I::MouseButton::Left;
        click.position = {640.0F, 360.0F};
        for (int i = 0; i < frames; ++i) {
            if (i < 2) {
                click.state = i == 0 ? I::ButtonState::Pressed : I::ButtonState::Released;
                setup.Next().buttons.push_back(click);
            }
            setup.Frame();
            if (const auto color = HitMarkerColor(setup.Client())) seen.push_back(*color);
            if (eachFrame) eachFrame();
        }
        return seen;
    }
    bool Saw(const std::vector<R::Color8>& seen, const std::array<float, 3>& rgb) const {
        const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(v * 255.0F)); };
        return std::any_of(seen.begin(), seen.end(),
                           [&](const R::Color8& c) { return c.r == byte(rgb[0]) && c.g == byte(rgb[1]) && c.b == byte(rgb[2]); });
    }
};

// The boxes a monster standing about `at` is drawn as: the meshes with a picture of six pixels in a row, the lowest first.
std::vector<K::EntityId> BoxesOf(K::World& client, const GYO::Engine::Math::Vec3 at = kMonsterAt) {
    std::vector<K::EntityId> found;
    for (const K::EntityId id : client.Keys<R::Mesh3d>()) {
        const auto* image = std::get_if<std::shared_ptr<const GYO::Engine::Image::ImageData>>(&client.Get<R::Mesh3d>(id)->image);
        if (image != nullptr && *image != nullptr && (*image)->Width() == 6U && (*image)->Height() == 1U &&
            std::abs(client.Get<T::Transform>(id)->translation.x - at.x) < 2.0F) {
            found.push_back(id);
        }
    }
    std::sort(found.begin(), found.end(), [&](const K::EntityId a, const K::EntityId b) {
        return client.Get<T::Transform>(a)->translation.y < client.Get<T::Transform>(b)->translation.y;
    });
    return found;
}
using Rgb = std::array<std::uint8_t, 3>;
Rgb FaceOf(K::World& client, const K::EntityId box, const std::size_t face) {
    const auto pixels = std::get<std::shared_ptr<const GYO::Engine::Image::ImageData>>(client.Get<R::Mesh3d>(box)->image)->Pixels();
    return {pixels[face * 4], pixels[face * 4 + 1], pixels[face * 4 + 2]};
}
// The colour a part's face should have in a look.
Rgb FaceColor(const Setup& setup, const GYO::Engine::Math::Vec3& color, const object_fps_pvp::present::BlockLook look, const std::size_t face) {
    const GYO::Engine::Math::Vec3 c = object_fps_pvp::present::BlockFaceColors(color, look, setup.presentation->blockBodies)[face];
    const auto byte = [](const float v) { return static_cast<std::uint8_t>(std::lround(v * 255.0F)); };
    return {byte(c.x), byte(c.y), byte(c.z)};
}
const std::vector<GYO::Engine::Math::Vec3>& ColorsOf(K::World& client, const K::EntityId monster) {
    return PW::KindOf(*client.Resource<PW::GameRules>(), *client.Get<PW::CharacterKindId>(monster)).blocks;
}

} // namespace

TEST_CASE("client: monsters: a monster is at the Client as the Match has it, hurt, dead, gone, and the next one") {
    MonsterSetup game;
    Setup& setup = game.setup;
    K::World& client = setup.Client();
    REQUIRE(client.Get<PW::CharacterKindId>(game.monster) != nullptr);
    CHECK_MESSAGE(*client.Get<PW::CharacterKindId>(game.monster) == *game.Match().Get<PW::CharacterKindId>(game.monster), "[mb-client-kind]");
    CHECK_MESSAGE(*client.Get<PW::MonsterBody>(game.monster) == *game.Match().Get<PW::MonsterBody>(game.monster), "[mb-client-body]");
    CHECK_MESSAGE(client.Get<PW::MonsterHealth>(game.monster)->hp == 150'000U, "[mb-client-health]");
    game.Match().GetMut<PW::MonsterHealth>(game.monster)->hp = 60'000;
    setup.Frames(20);
    CHECK_MESSAGE(client.Get<PW::MonsterHealth>(game.monster)->hp == 60'000U, "[mb-client-health] hurt");
    // Dead: it stays its second, then goes, at the Client a little after the Sim World's.
    game.Match().GetMut<PW::MonsterHealth>(game.monster)->hp = 0;
    game.Match().GetMut<PW::MonsterHealth>(game.monster)->deathTick = TickOf(game.Match());
    setup.Frames(20);
    REQUIRE(client.Get<PW::MonsterHealth>(game.monster) != nullptr);
    CHECK_MESSAGE(!client.Get<PW::MonsterHealth>(game.monster)->Alive(), "[mb-client-dead]");
    int simGone = -1, frameGone = -1;
    for (int i = 0; i < 90 && frameGone < 0; ++i) {
        setup.Frame();
        if (simGone < 0 && !setup.Sim().Alive(game.monster)) simGone = i;
        if (!client.Alive(game.monster)) frameGone = i;
    }
    CHECK_MESSAGE((simGone >= 0 && frameGone > simGone), "[mb-client-gone] sim " << simGone << ", frame " << frameGone);
    // The next one, another entity, whole.
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return MonsterOf(client) != 0; }), "[mb-client-next]");
    CHECK(MonsterOf(client) != game.monster);
    CHECK_MESSAGE(client.Get<PW::MonsterHealth>(MonsterOf(client))->hp == 150'000U, "[mb-client-next] whole");
}

TEST_CASE("client: monsters: a monster is drawn as the boxes a shot is judged by, lighter when hurt, dark when dead; its bar shows once hit") {
    MonsterSetup game;
    Setup& setup = game.setup;
    K::World& client = setup.Client();
    using object_fps_pvp::present::BlockLook;
    const std::vector<K::EntityId> boxes = BoxesOf(client);
    REQUIRE_MESSAGE(boxes.size() == 2U, "[mb-client-drawn] one box a shape: " << boxes.size());
    const K::EntityId body = boxes[0], core = boxes[1];
    const GYO::Engine::Math::Vec3 bodyColor = ColorsOf(client, game.monster)[0], coreColor = ColorsOf(client, game.monster)[1];
    // It faces the player (-Z): the core stands 0.5 m before its middle, at 1.6 m.
    const GYO::Engine::Math::Vec3 at = client.Get<T::Transform>(core)->translation;
    CHECK_MESSAGE(GYO::Engine::Math::Distance(at, kMonsterAt + GYO::Engine::Math::Vec3{0.0F, 1.6F, -0.5F}) < 0.001F, "[mb-client-drawn]");
    const auto& box = std::get<std::shared_ptr<const GYO::Engine::Model::ModelData>>(client.Get<R::Mesh3d>(body)->model)->meshes.at(0);
    float low = 0.0F, high = 0.0F;
    // Each face shows its own pixel of the picture (present::BoxFace's order).
    const std::array<GYO::Engine::Math::Vec3, 6> normals{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
    for (std::size_t i = 0; i < box.positions.size(); ++i) {
        low = std::min(low, box.positions[i].y);
        high = std::max(high, box.positions[i].y);
        const auto same = [&](const GYO::Engine::Math::Vec3& normal) { return GYO::Engine::Math::Distance(normal, box.normals[i]) < 0.001F; };
        const auto face = static_cast<std::size_t>(std::find_if(normals.begin(), normals.end(), same) - normals.begin());
        CHECK_MESSAGE(box.uvs[i].x * 6.0F == doctest::Approx(static_cast<float>(face) + 0.5F), "[mb-client-face-pixel] face " << face);
    }
    CHECK_MESSAGE((low == doctest::Approx(-1.2F) && high == doctest::Approx(1.2F)), "[mb-client-box-size] " << low << " to " << high);
    // Its front faces look outward: the way three corners turn is against the normal (Mesh::indices).
    REQUIRE(box.indices.size() == 36U);
    for (std::size_t i = 0; i < box.indices.size(); i += 3) {
        const GYO::Engine::Math::Vec3 a = box.positions[box.indices[i]];
        const GYO::Engine::Math::Vec3 turn = GYO::Engine::Math::Cross(box.positions[box.indices[i + 1]] - a, box.positions[box.indices[i + 2]] - a);
        CHECK_MESSAGE(GYO::Engine::Math::Dot(turn, box.normals[box.indices[i]]) < 0.0F, "[mb-client-box-front] triangle " << i / 3);
    }
    CHECK_MESSAGE(FaceOf(client, core, 4) == FaceColor(setup, coreColor, BlockLook::Whole, 4), "[mb-client-color] the core's own");
    CHECK_MESSAGE(FaceOf(client, body, 0) == FaceColor(setup, bodyColor, BlockLook::Whole, 0), "[mb-client-color] the body's own");
    // Not hit yet: no bar.
    const auto* label = client.Get<PC::Overhead>(game.monster);
    REQUIRE_MESSAGE(label != nullptr, "[mb-client-bar]");
    CHECK(label->label.empty());
    CHECK_MESSAGE(label->anchor.y > 2.4F, "[mb-client-bar] over its top");
    const LabelParts parts = PartsOf(client, game.monster);
    REQUIRE(parts.bar != 0);
    CHECK(client.Get<R::Shape2d>(parts.bar)->vertices.empty());
    // The own shot hurts it.
    bool lit = false;
    const auto watch = [&] { lit = lit || FaceOf(client, body, 0) == FaceColor(setup, bodyColor, BlockLook::Hit, 0); };
    game.Click(40, watch);
    const std::uint32_t left = game.Match().Get<PW::MonsterHealth>(game.monster)->hp;
    REQUIRE(left < 150'000U);
    CHECK_MESSAGE(lit, "[mb-client-lit]");
    CHECK_MESSAGE(FaceOf(client, body, 0) == FaceColor(setup, bodyColor, BlockLook::Whole, 0), "[mb-client-lit] only a moment");
    const auto width = FillWidth(*client.Get<R::Shape2d>(parts.bar));
    REQUIRE_MESSAGE(width.has_value(), "[mb-client-bar] hit: it shows");
    const auto& bar = *setup.presentation->overhead.label->bar;
    CHECK_MESSAGE(*width == doctest::Approx(bar.widthPixels * static_cast<float>(left) / 150'000.0F).epsilon(0.02), "[mb-client-bar] " << *width);
    // Dead: dark and without a bar where it stood, then gone with its boxes.
    game.Match().GetMut<PW::MonsterHealth>(game.monster)->hp = 0;
    game.Match().GetMut<PW::MonsterHealth>(game.monster)->deathTick = TickOf(game.Match());
    setup.Frames(20);
    REQUIRE(BoxesOf(client).size() == 2U);
    CHECK_MESSAGE(FaceOf(client, body, 0) == FaceColor(setup, bodyColor, BlockLook::Dead, 0), "[mb-client-dark]");
    CHECK_MESSAGE(client.Get<PC::Overhead>(game.monster) == nullptr, "[mb-client-bar-dead]");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return BoxesOf(client).empty(); }, 120), "[mb-client-boxes-gone]");
}

TEST_CASE("client: monsters: another kind is drawn, barred and marked as its own data says") {
    static const std::shared_ptr<const PW::GameContent> content = MonsterContent("totem", "hooded_spirit");
    MonsterSetup game(content);
    Setup& setup = game.setup;
    K::World& client = setup.Client();
    using object_fps_pvp::present::BlockLook;
    const std::vector<K::EntityId> boxes = BoxesOf(client);
    REQUIRE_MESSAGE(boxes.size() == 3U, "[mb-client-second-kind] a box for each of its three shapes: " << boxes.size());
    const std::array<GYO::Engine::Math::Vec3, 3> colors{{{0.0F, 0.5F, 0.0F}, {0.5F, 0.5F, 0.5F}, {0.5F, 0.5F, 0.0F}}};
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        CHECK_MESSAGE(FaceOf(client, boxes[i], 0) == FaceColor(setup, colors[i], BlockLook::Whole, 0), "[mb-client-second-kind] the colour of part " << i);
    }
    // The hooded spirit beside it is drawn as itself.
    const std::vector<K::EntityId> others = BoxesOf(client, {7.5F, 0.0F, 12.0F});
    REQUIRE_MESSAGE(others.size() == 2U, "[mb-client-two-kinds] " << others.size());
    CHECK_MESSAGE(FaceOf(client, others[0], 0) == FaceColor(setup, {0.2F, 0.2F, 0.3F}, BlockLook::Whole, 0), "[mb-client-two-kinds] its body");
    CHECK_MESSAGE(FaceOf(client, others[1], 0) == FaceColor(setup, {1.0F, 0.4F, 0.0F}, BlockLook::Whole, 0), "[mb-client-two-kinds] its core");
    const auto seen = game.Click();
    CHECK_MESSAGE(game.Saw(seen, setup.presentation->hitFeedback.hitMarker->headColor), "[mb-client-second-kind] its weak part");
    const std::uint32_t left = game.Match().Get<PW::MonsterHealth>(game.monster)->hp;
    REQUIRE((left > 0U && left < 400'000U));
    const auto width = FillWidth(*client.Get<R::Shape2d>(PartsOf(client, game.monster).bar));
    REQUIRE_MESSAGE(width.has_value(), "[mb-client-second-kind] its bar");
    const float whole = setup.presentation->overhead.label->bar->widthPixels;
    CHECK_MESSAGE(*width == doctest::Approx(whole * static_cast<float>(left) / 400'000.0F).epsilon(0.02), "[mb-client-second-kind] of its own HP: " << *width);
}

TEST_CASE("client: monsters: a monster of a kind the Client's content has no blocks for is not drawn, and the game goes on") {
    MonsterSetup game;
    K::World& client = game.setup.Client();
    REQUIRE(BoxesOf(client).size() == 2U);
    // As a Match of other content could name it: the players' kind, which has a model, and one past the table.
    for (const std::uint8_t kind : {std::uint8_t{0}, std::uint8_t{200}}) {
        client.GetMut<PW::CharacterKindId>(game.monster)->value = kind;
        game.setup.Frames(3);
        CHECK_MESSAGE(BoxesOf(client).empty(), "[mb-client-foreign-kind] kind " << static_cast<int>(kind));
        CHECK_MESSAGE(client.Get<PC::Overhead>(game.monster) == nullptr, "[mb-client-foreign-kind] no bar over nothing");
    }
}

TEST_CASE("client: monsters: a monster hurt by another player's shot is shown hurt with that shot, not before it") {
    MonsterSetup game;
    Setup& setup = game.setup;
    K::World& client = setup.Client();
    const K::EntityId rival = PlayerOf(game.Match(), 2);
    REQUIRE((rival != 0 && client.Get<PW::PlayerCombat>(rival) != nullptr));
    // Of the same step of the Match, on one timeline: the shot, and what it took.
    const std::uint64_t fired = TickOf(game.Match());
    game.Match().GetMut<PW::PlayerCombat>(rival)->lastShotTick = fired;
    game.Match().GetMut<PW::MonsterHealth>(game.monster)->hp = 90'000;
    int shot = -1, hurt = -1;
    for (int i = 0; i < 90 && (shot < 0 || hurt < 0); ++i) {
        setup.Frame();
        if (shot < 0 && client.Get<PW::PlayerCombat>(rival)->lastShotTick == fired) shot = i;
        if (hurt < 0 && client.Get<PW::MonsterHealth>(game.monster)->hp == 90'000U) hurt = i;
    }
    REQUIRE((shot >= 0 && hurt >= 0));
    CHECK_MESSAGE(hurt == shot, "[mb-client-same-timeline] shot in frame " << shot << ", hurt in frame " << hurt);
}

TEST_CASE("client: monsters: a monster first seen already hurt does not look as if hit now") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, WithMonster());
    K::World& match = GameWorld(*setup.match);
    REQUIRE(FramesUntil(setup, [&] { return MonsterOf(match) != 0; }));
    match.GetMut<PW::MonsterHealth>(MonsterOf(match))->hp = 60'000;
    setup.Loaded();
    REQUIRE(FramesUntil(setup, [&] { return !BoxesOf(setup.Client()).empty(); }, 600));
    K::World& client = setup.Client();
    REQUIRE(client.Get<PW::MonsterHealth>(MonsterOf(client))->hp == 60'000U);
    const Rgb whole = FaceColor(setup, ColorsOf(client, MonsterOf(client))[0], object_fps_pvp::present::BlockLook::Whole, 0);
    CHECK_MESSAGE(FaceOf(client, BoxesOf(client)[0], 0) == whole, "[mb-client-first-seen]");
}

// Nothing moves a monster yet: the test does, at the Match, a step at a time.
TEST_CASE("client: monsters: a monster that moves is shown smoothly, a little behind the Match") {
    Setup setup(4, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, WithMonster());
    setup.Loaded();
    setup.Frames(480);
    K::World& match = GameWorld(*setup.match);
    const K::EntityId monster = MonsterOf(match);
    REQUIRE(monster != 0);
    REQUIRE(setup.Client().Get<PW::MonsterBody>(monster) != nullptr);
    setup.afterMatchFrame = [&] {
        auto body = match.GetMut<PW::MonsterBody>(monster);
        body->feet.x += 0.04F;
        body->yaw += 0.02F;
    };
    setup.Frames(64);
    const std::vector<K::EntityId> boxes = BoxesOf(setup.Client(), setup.Client().Get<PW::MonsterBody>(monster)->feet);
    REQUIRE(boxes.size() == 2U);
    int moved = 0, turned = 0, behind = 0, drawn = 0;
    const int frames = 4 * 20;
    PW::MonsterBody last = *setup.Client().Get<PW::MonsterBody>(monster);
    for (int i = 0; i < frames; ++i) {
        setup.Frame();
        const PW::MonsterBody shown = *setup.Client().Get<PW::MonsterBody>(monster);
        if (shown.feet.x > last.feet.x + 1e-4F) ++moved;
        if (shown.yaw != last.yaw) ++turned;
        if (setup.Sim().Get<PW::MonsterBody>(monster)->feet.x > shown.feet.x + 0.01F) ++behind;
        // Its body stands on its feet; its core, 0.5 m before its middle, turns with it.
        const GYO::Engine::Math::Vec3 body = setup.Client().Get<T::Transform>(boxes[0])->translation - shown.feet;
        const GYO::Engine::Math::Vec3 core = setup.Client().Get<T::Transform>(boxes[1])->translation - shown.feet;
        const GYO::Engine::Math::Vec3 before = GYO::Engine::Math::Vec3{std::sin(shown.yaw), 0.0F, std::cos(shown.yaw)} * 0.5F;
        if (std::hypot(body.x, body.z) < 0.001F && std::hypot(core.x - before.x, core.z - before.z) < 0.001F) ++drawn;
        last = shown;
    }
    CHECK_MESSAGE(moved >= frames * 3 / 4, "[mb-client-smooth] moved in " << moved << " of " << frames << " frames");
    CHECK_MESSAGE(turned >= frames * 3 / 4, "[mb-client-turn] turned in " << turned << " of " << frames << " frames");
    CHECK_MESSAGE(behind >= frames * 3 / 4, "[mb-client-behind] behind in " << behind << " of " << frames << " frames");
    CHECK_MESSAGE(drawn == frames, "[mb-client-boxes-follow] drawn where it stands in " << drawn << " of " << frames << " frames");
}

TEST_CASE("client: monsters: an own shot at a monster's weak part shows the head colour, at its body the plain one, and its kill the kill's") {
    MonsterSetup game;
    const auto& marker = *game.setup.presentation->hitFeedback.hitMarker;
    const auto core = game.Click();
    REQUIRE(game.Match().Get<PW::ShotRecord>(game.own)->target == game.monster);
    CHECK_MESSAGE(game.Saw(core, marker.headColor), "[mb-client-critical]");
    CHECK_MESSAGE(!game.Saw(core, marker.kill->color), "[mb-client-kill] not dead yet");
    // It turns its back: the core is on the other side.
    game.Match().GetMut<PW::MonsterBody>(game.monster)->yaw = 0.0F;
    game.setup.Frames(30);
    const auto back = game.Click();
    CHECK_MESSAGE(game.Saw(back, marker.color), "[mb-client-plain]");
    CHECK_MESSAGE(!game.Saw(back, marker.headColor), "[mb-client-plain] not the weak part");
    game.Match().GetMut<PW::MonsterHealth>(game.monster)->hp = 1;
    game.setup.Frames(30);
    const auto killed = game.Click();
    REQUIRE(!game.Match().Get<PW::MonsterHealth>(game.monster)->Alive());
    CHECK_MESSAGE(game.Saw(killed, marker.kill->color), "[mb-client-kill] the kill's colour");
}

TEST_CASE("client: monsters: an own hit on a monster sounds at it") {
    MonsterSetup game;
    // The Match's judgement alone, no shot: only the hit can sound.
    const std::uint64_t before = SoundsSubmitted(*game.setup.client);
    PW::ShotRecord record;
    record.tick = TickOf(game.Match());
    record.kind = sim::ShotHitKind::Body;
    record.target = game.monster;
    record.part = sim::HitPart{1};
    record.damage = 1;
    *game.Match().GetMut<PW::ShotRecord>(game.own) = record;
    game.setup.Frames(20);
    CHECK_MESSAGE(SoundsSubmitted(*game.setup.client) == before + 1, "[mb-client-hit-sound]");
}

TEST_CASE("client: monsters: a monster in front holds the crosshair: the player behind it shows no name") {
    MonsterSetup game;
    Setup& setup = game.setup;
    const K::EntityId rival = RivalBeyond(setup, kMonsterAt, 2.0F);
    REQUIRE(setup.Client().Get<PC::Overhead>(rival) != nullptr);
    const LabelParts parts = PartsOf(setup.Client(), rival);
    REQUIRE(parts.name != 0);
    CHECK_MESSAGE(!NameShows(setup.Client(), parts.name), "[mb-client-aim]");
    // Out of the way, the name shows.
    game.Match().GetMut<PW::MonsterBody>(game.monster)->feet.x += 3.0F;
    setup.Frames(30);
    CHECK_MESSAGE(NameShows(setup.Client(), parts.name), "[mb-client-aim] nothing between");
    // Back, and dead: a shot passes it, and so does the look (long after the name last showed).
    const auto& aim = *setup.presentation->overhead.label->name;
    game.Match().GetMut<PW::MonsterBody>(game.monster)->feet.x -= 3.0F;
    setup.Frames(static_cast<int>((aim.aimLingerSeconds + aim.aimFadeSeconds) * 60.0) + 30);
    REQUIRE(!NameShows(setup.Client(), parts.name));
    game.Match().GetMut<PW::MonsterHealth>(game.monster)->hp = 0;
    game.Match().GetMut<PW::MonsterHealth>(game.monster)->deathTick = TickOf(game.Match());
    setup.Frames(30);
    REQUIRE(setup.Client().Get<PW::MonsterHealth>(game.monster) != nullptr);
    CHECK_MESSAGE(NameShows(setup.Client(), parts.name), "[mb-client-aim-dead]");
}

TEST_CASE("client: monsters: the single player's game shows its monster, hurt and gone") {
    TempDirectory directory;
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::SoloGame, .arena = "pvp_training_v1"}, directory.Utf8(), std::nullopt, {}, 0, {},
                nullptr, WithMonster());
    PlaySolo(setup);
    K::World& solo = setup.Solo();
    const K::EntityId monster = MonsterOf(solo);
    REQUIRE(monster != 0);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Client().Get<PW::MonsterBody>(monster) != nullptr; }), "[mb-client-solo]");
    solo.GetMut<PW::MonsterHealth>(monster)->hp = 40'000;
    setup.Frames(3);
    CHECK_MESSAGE(setup.Client().Get<PW::MonsterHealth>(monster)->hp == 40'000U, "[mb-client-solo] hurt");
    solo.GetMut<PW::MonsterHealth>(monster)->hp = 0;
    solo.GetMut<PW::MonsterHealth>(monster)->deathTick = TickOf(solo);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return !setup.Client().Alive(monster); }, 120), "[mb-client-solo] gone");
}

// ---- Multiplayer's save (save-loadout declaration 6.3, 6.5, 6.7, 17.3): a Match that seats a connection once its
// hand-in came (HandInMatch), as the Match program does.

namespace {

// The save a multiplayer test enters with: the core PvP loadout and a seventh entry the Match refuses (index 5).
PC::PlayerSave MultiSave() {
    PC::PlayerSave save;
    save.carried = PlayerLoadout();
    save.carried.push_back({"nailer_v2", "backpack", 12, 0});
    save.stash = {{"nail_ammo", 0, 5}};
    return save;
}

// Whether the Client says a list to wear while act runs, by its log (a World keeps no message its readers have read).
template <class Act>
bool WearSaid(Act&& act) {
    const LogNotes notes("worn: the save's list said");
    act();
    return !notes.lines.empty();
}

PC::PlayerSave ReadBack(const TempDirectory& directory) {
    auto save = PC::ReadSave(PC::SavePath(directory.Utf8()));
    REQUIRE_MESSAGE(save.has_value(), (save ? std::string() : PC::SaveText(save.error())));
    return *save;
}

void WriteStart(const TempDirectory& directory, const PC::PlayerSave& save) {
    std::filesystem::create_directories(directory.path);
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), save).has_value());
}

// A multiplayer game against a hand-in Match (its team rule: matchTeamRules), the player's directory given. adjust: the
// test's change of the Client's start (its client.json).
std::unique_ptr<Setup> MultiSetup(const TempDirectory& directory, const std::size_t matchTeamRules = 0, std::shared_ptr<const PW::GameContent> content = ShippedContent(),
                                  std::shared_ptr<const PW::GameContent> matchContent = nullptr,
                                  const std::function<void(PC::ClientStart&)>& adjust = {}) {
    return std::make_unique<Setup>(1, 4, 0, std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0, adjust, nullptr,
                                   std::move(content), matchTeamRules, std::move(matchContent), HandInMatch());
}

bool Received(const TempDirectory& directory) {
    const auto save = PC::ReadSave(PC::SavePath(directory.Utf8()));
    return save && save->entry && save->entry->received;
}

std::size_t MatchItems(Setup& setup) {
    std::size_t count = 0;
    // The items a player holds (not those on the ground a mode places).
    for (const K::EntityId id : GameWorld(*setup.match).Entities()) count += GameWorld(*setup.match).Get<PW::ItemIn>(id) != nullptr ? 1 : 0;
    return count;
}

// The Match kills the own player (user 1): dead now, back after a few steps.
void KillAtMatch(Setup& setup) {
    K::World& match = GameWorld(*setup.match);
    const K::EntityId player = PlayerOf(match, 1);
    REQUIRE(player != 0);
    KillAt(match, player, 20);
}

} // namespace

TEST_CASE("client: multiplayer: once the content check passes the entry is written and the list handed in; the receipt empties the carried list") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = MultiSetup(directory);
    const std::uint64_t request = setup->Screen().entry ? setup->Screen().entry->request : 0;
    REQUIRE_MESSAGE(request != 0, "[sv-entry-request] the game made an entry");
    // Before the check passes: no hand-in, so no player at the Match, and the save as it was.
    bool earlyPlayer = false;
    bool earlyEntry = false;
    for (int i = 0; i < 2000 && !setup->Client().Resource<PC::ClientView>()->mismatch.same; ++i) {
        earlyPlayer = earlyPlayer || PlayerOf(GameWorld(*setup->match), 1) != 0;
        earlyEntry = earlyEntry || ReadBack(directory).entry.has_value();
        setup->Frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(setup->Client().Resource<PC::ClientView>()->mismatch.same);
    CHECK_MESSAGE(!earlyPlayer, "[sv-hand-in-after-check] no player before the content check passed");
    CHECK_MESSAGE(!earlyEntry, "[sv-entry-before-hand-in] no entry before the content check passed");
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return Received(directory); }), "[sv-receipt-written]");
    // What was handed in is the save's carried list, read at the first hand-in (safehouse phase 1 declaration, Q-T3).
    CHECK_MESSAGE(setup->Client().Resource<PC::EntryCarried>()->items == MultiSave().carried, "[sv-entry-at-hand-in]");
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE(save.carried.empty(), "[sv-receipt-written] the carried list is the Match's now");
    const std::vector<PC::StashedItem> stash = {{"nail_ammo", 0, 5}, {"nailer_v2", 12, 0}};
    CHECK_MESSAGE(save.stash == stash, "[sv-receipt-written] the refused entry in the stash");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{1, 0}), "[sv-record-game-at-receipt]");
    REQUIRE(save.entry);
    CHECK_MESSAGE(save.entry->request == request, "[sv-entry-written]");
    CHECK_MESSAGE(save.entry->match == 0x51aa07c3e2b94f10ULL, "[sv-entry-written] the Match's id");
    CHECK(save.entry->user == 1);
    CHECK(MatchItems(*setup) == 5);
    CHECK(PlayerOf(GameWorld(*setup->match), 1) != 0);
}

TEST_CASE("client: multiplayer: the entry keeps how long its mode's Match holds a seat (the seat rules' hold_seconds)") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(7.5);
    auto setup = MultiSetup(directory, 0, content, content);
    REQUIRE(FramesUntil(*setup, [&] { return ReadBack(directory).entry.has_value(); }, 2000));
    CHECK_MESSAGE(ReadBack(directory).entry->holdSeconds == 7.5, "[ks-entry-hold] copied from the multiplayer end's seat rules");
}

TEST_CASE("client: multiplayer: the shipped seat rules keep the seat until the game ends: the entry has no hold_seconds") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = MultiSetup(directory, 0);
    REQUIRE(FramesUntil(*setup, [&] { return ReadBack(directory).entry.has_value(); }, 2000));
    CHECK_MESSAGE(!ReadBack(directory).entry->holdSeconds.has_value(), "[ks-entry-until-end] " << FileText(PC::SavePath(directory.Utf8())));
}

TEST_CASE("client: multiplayer: a Match of other content is handed nothing: the save stays as it was") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const std::string before = FileText(PC::SavePath(directory.Utf8()));
    auto setup = MultiSetup(directory, 0, OtherRules(), ShippedContent());
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Lobby; }, 2000));
    setup->Frames(60);
    CHECK_MESSAGE(FileText(PC::SavePath(directory.Utf8())) == before, "[sv-mismatch-untouched] the save's bytes as they were");
    CHECK_MESSAGE(PlayerOf(GameWorld(*setup->match), 1) == 0, "[sv-mismatch-untouched] nothing seated");
}

TEST_CASE("client: multiplayer: the settlement written back: the carried list is what came out, the deaths added, the entry cleared") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = MultiSetup(directory);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    KillAtMatch(*setup);
    setup->Frames(60);
    GameWorld(*setup->match).ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Lobby; }, 200), "[sv-outcome-leaves]");
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE(save.carried == PlayerLoadout(), "[sv-outcome-write-back] what the player carried out");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{1, 1}), "[sv-outcome-deaths] the death in the same write");
    CHECK_MESSAGE(!save.entry, "[sv-outcome-entry-cleared]");
    setup->Frames(10);
    CHECK_MESSAGE(ReadBack(directory).record.deaths == 1, "[sv-outcome-deaths-once] leaving does not add them again");
}

TEST_CASE("client: multiplayer: the round over while the inventory is open: written back and left the same") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = MultiSetup(directory);
    setup->Shown();
    TapTab(*setup);
    REQUIRE(FramesUntil(*setup, [&] { return CanvasShown(*setup, "inventory"); }, 400));
    GameWorld(*setup->match).ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Lobby; }, 200), "[pvp-invui-round-over]");
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE((save.carried == PlayerLoadout() && save.record == PC::PlayerRecord{1, 0} && !save.entry), "[pvp-invui-round-over] as with it shut");
}

TEST_CASE("client: multiplayer: a failed round written back: nothing is carried, its death added, the entry cleared, and the player is told") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = MultiSetup(directory);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    KillAtMatch(*setup);
    setup->Frames(60);
    GameWorld(*setup->match).ResourceMut<EndRounds>()->failed.push_back(1);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Lobby; }, 200), "[pvp-extract-multi-failed]");
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE(save.carried.empty(), "[pvp-extract-multi-failed] nothing came out");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{1, 1}), "[pvp-extract-multi-failed] the death in the same write");
    CHECK_MESSAGE(!save.entry, "[pvp-extract-multi-failed]");
    CHECK_MESSAGE(setup->Screen().status == "撤離できませんでした。記録しました", "[pvp-extract-multi-failed] " << setup->Screen().status);
}

TEST_CASE("client: multiplayer: a game whose Match plays another stage is built again on it, the entry kept") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    // The Client starts on the training stage (the first: --connect says none); the Match plays the field.
    auto setup = MultiSetup(directory);
    const std::uint64_t request = setup->Screen().entry->request;
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().stage == "field"; }, 2000), "[pvp-stage-followed] " << setup->Screen().stage);
    REQUIRE(setup->Screen().entry.has_value());
    CHECK_MESSAGE(setup->Screen().entry->request == request, "[pvp-stage-followed] the same request");
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return Received(directory); }, 2000), "[pvp-stage-followed] handed in on the Match's stage");
}

namespace {

// The pause's way out, then the leave's confirmation page.
void AskLeave(Setup& setup) {
    setup.Press(I::KeyCode::Escape);
    setup.Frames(2);
    for (int i = 0; i < 400; ++i) {
        const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
        if (state != nullptr && state->shown) break;
        setup.Frames(1);
    }
    REQUIRE(setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root())->canvas == "pause");
    CHECK_MESSAGE(setup.Binding("evacuate_label") == "この対戦を離れる", "[ks-leave-named] " << setup.Binding("evacuate_label"));
    PressWayOut(setup);
    setup.Frames(2);
    for (int i = 0; i < 400; ++i) {
        const auto* state = setup.Client().Get<GYO::Engine::Ui::UiRootState>(setup.Root());
        if (state != nullptr && state->shown) break;
        setup.Frames(1);
    }
}

} // namespace

TEST_CASE("client: training: a multiplayer game on the training stage reads and writes nothing of the save") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const std::string path = PC::SavePath(directory.Utf8());
    const std::string before = FileText(path);
    const auto training = ShippedContent()->FindStage("training");
    REQUIRE(training.has_value());
    std::unique_ptr<Setup> setup;
    // From the game's first frame on.
    const bool said = WearSaid([&] {
        setup = std::make_unique<Setup>(1, 4, 0, std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0,
                                        std::function<void(PC::ClientStart&)>{}, nullptr, ShippedContent(), 0, nullptr,
                                        [stage = *training](PW::WorldOptions& options) {
                                            HandInMatch()(options);
                                            options.stage = stage;
                                        });
        REQUIRE(FramesUntil(*setup, [&] { return setup->Client().Resource<PC::ClientView>()->mismatch.same; }, 2000));
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return PlayerOf(GameWorld(*setup->match), 1) != 0; }, 400), "[pvp-train-client-no-hand-in] seated");
        setup->Frames(64 * 2);
    });
    CHECK_MESSAGE(!said, "[pvp-wear-not-said] nor said to be worn");
    CHECK_MESSAGE(GameWorld(*setup->match).Resource<PW::SeatedPlayers>()->pending.empty(), "[pvp-train-client-no-hand-in] nothing handed in");
    CHECK_MESSAGE(MatchItems(*setup) == 0, "[pvp-train-client-no-hand-in] empty-handed at the Match");
    CHECK_MESSAGE(setup->Client().Resource<PC::EntryCarried>()->items.empty(), "[pvp-train-client-no-hand-in] no carried list read");
    // A death, counted by the Client: nothing of it is written either.
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    KillAtMatch(*setup);
    setup->Frames(90);
    // The menu's leave, confirmed: the Match lets the player go (not into a held seat), the save byte for byte as it was.
    setup->Shown();
    AskLeave(*setup);
    REQUIRE_MESSAGE(setup->Client().Get<GYO::Engine::Ui::UiRoot>(setup->Root())->canvas == "leave", "[pvp-train-leave-tells-match] seated: the leave is confirmed");
    ConfirmLeave(*setup);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen != PC::Screen::MultiGame; }, 400));
    setup->Frames(10);
    CHECK_MESSAGE(PlayerOf(GameWorld(*setup->match), 1) == 0, "[pvp-train-leave-tells-match] the Match let the player go");
    CHECK_MESSAGE(GameWorld(*setup->match).Resource<PW::SeatedPlayers>()->vacant.empty(), "[pvp-train-leave-tells-match] no seat held");
    CHECK_MESSAGE(FileText(path) == before, "[pvp-train-leave-writes] the save untouched: " << FileText(path));
}

TEST_CASE("client: training: a multiplayer game on the training stage ended by the Match goes back to the lobby, writing nothing") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const std::string path = PC::SavePath(directory.Utf8());
    const std::string before = FileText(path);
    const auto training = ShippedContent()->FindStage("training");
    REQUIRE(training.has_value());
    auto setup = std::make_unique<Setup>(1, 4, 0, std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0,
                                         std::function<void(PC::ClientStart&)>{}, nullptr, ShippedContent(), 0, nullptr,
                                         [stage = *training](PW::WorldOptions& options) {
                                             HandInMatch()(options);
                                             options.stage = stage;
                                         });
    REQUIRE(FramesUntil(*setup, [&] { return PlayerOf(GameWorld(*setup->match), 1) != 0; }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    KillAtMatch(*setup);
    setup->Frames(90);
    GameWorld(*setup->match).ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen != PC::Screen::MultiGame; }, 200), "[pvp-train-outcome-leaves]");
    CHECK_MESSAGE(setup->Screen().status.find("対戦が終わりました") != std::string::npos, "[pvp-train-outcome-leaves] " << setup->Screen().status);
    setup->Frames(10);
    // Left by the settlement: its death is not written either (WriteDeathsOnLeave).
    CHECK_MESSAGE(FileText(path) == before, "[pvp-train-leave-writes] the save untouched: " << FileText(path));
}

TEST_CASE("client: multiplayer: built again on the Match's team rule, the entry is kept") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    // The Match plays coop, the Client starts on survival (the first): the game is built again on coop.
    const auto content = WithCoop(*ShippedContent(), false);
    const auto coop = content->FindTeamRules("coop");
    REQUIRE(coop.has_value());
    auto setup = MultiSetup(directory, *coop, content, content);
    const std::uint64_t request = setup->Screen().entry->request;
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().teamRules == "coop"; }, 2000), "the game built again on coop");
    REQUIRE(setup->Screen().entry.has_value());
    CHECK_MESSAGE(setup->Screen().entry->request == request, "[sv-rebuild-keeps-entry] the same request");
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    // The list the first hand-in read from the save (safehouse phase 1 declaration, Q-T3).
    CHECK_MESSAGE(setup->Client().Resource<PC::EntryCarried>()->items == MultiSave().carried, "[sv-entry-at-hand-in]");
    CHECK_MESSAGE(MatchItems(*setup) == 5, "[sv-rebuild-keeps-entry] one set of items at the Match");
}

TEST_CASE("client: multiplayer: while the Match is slow the hand-in is sent again; one receipt is written and nothing is made twice") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = MultiSetup(directory);
    REQUIRE(FramesUntil(*setup, [&] { return ReadBack(directory).entry.has_value(); }, 2000));
    setup->holdMatch = true;
    setup->Frames(64 * 3);
    setup->holdMatch = false;
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 400));
    setup->Frames(120);
    CHECK_MESSAGE(ReadBack(directory).record.games == 1, "[sv-resend-one-write]");
    CHECK_MESSAGE(MatchItems(*setup) == 5, "[sv-resend-one-write] one set of items");
    CHECK(PlayerOf(GameWorld(*setup->match), 1) != 0);
    CHECK(setup->Screen().screen == PC::Screen::MultiGame);
    CHECK_MESSAGE(GameWorld(*setup->match).Resource<N::NetInbox>()->delivered >= 2, "[sv-resend] the hand-in came again while the Match was slow");
}

TEST_CASE("client: multiplayer: no receipt within hand_in.give_up_seconds: ResumeMatch, the entry stays, the carried list as it was") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    // A give-up shorter than the net's timeout (client.json's net.timeout_seconds): the game is left by the give-up. The
    // Match holds a seat (the multiplayer end's seat rules): ResumeMatch has a game to join again.
    constexpr double kGiveUp = 2.0;
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content, [](PC::ClientStart& start) { start.config.handIn.giveUp = kGiveUp; });
    REQUIRE(FramesUntil(*setup, [&] { return ReadBack(directory).entry.has_value(); }, 2000));
    setup->holdMatch = true;
    int frames = 0;
    while (setup->Screen().screen != PC::Screen::ResumeMatch && frames < 64 * 12) {
        setup->Frame();
        ++frames;
    }
    REQUIRE_MESSAGE(setup->Screen().screen == PC::Screen::ResumeMatch, "[sv-give-up] [ks-give-up-resumes]");
    CHECK_MESSAGE(frames >= static_cast<int>(kGiveUp * 64.0) - 4, "[sv-give-up] not before give_up_seconds: " << frames << " frames");
    CHECK_MESSAGE(frames <= static_cast<int>(kGiveUp * 64.0) + 32, "[sv-give-up] at give_up_seconds, not at the net's timeout: " << frames << " frames");
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE(save.entry.has_value(), "[sv-give-up-keeps-entry]");
    CHECK(!save.entry->received);
    CHECK_MESSAGE(save.carried == MultiSave().carried, "[sv-give-up-keeps-entry] the carried list not changed");
    CHECK(save.record.games == 0);
}

namespace {

// The receipt comes while the save can be neither read nor written (the player's directory is a file meanwhile).
struct UnwrittenReceipt final {
    bool left = false;  // the game was left for the lobby
    std::string before;  // the save's bytes, before the receipt and after
    std::string after;
};
UnwrittenReceipt LoseReceipt(Setup& setup, const TempDirectory& directory) {
    REQUIRE(FramesUntil(setup, [&] { return ReadBack(directory).entry.has_value(); }, 2000));
    setup.holdMatch = true;
    const std::filesystem::path moved = directory.path.string() + ".moved";
    std::filesystem::rename(directory.path, moved);
    { std::ofstream(directory.path, std::ios::binary) << "not a directory"; }
    UnwrittenReceipt lost;
    lost.before = FileText((moved / "save.json").string());
    setup.holdMatch = false;
    lost.left = FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }, 400);
    lost.after = FileText((moved / "save.json").string());
    std::filesystem::remove(directory.path);
    std::filesystem::rename(moved, directory.path);
    return lost;
}

// How many of each item a save has, carried and stashed (a stack's count; none of these tests' items holds others).
std::map<std::string, std::uint64_t> PiecesOf(const PC::PlayerSave& save) {
    std::map<std::string, std::uint64_t> pieces;
    for (const PW::CarriedItem& item : save.carried) pieces[item.item] += item.count != 0 ? item.count : 1;
    for (const PC::StashedItem& item : save.stash) pieces[item.item] += item.count != 0 ? item.count : 1;
    return pieces;
}

} // namespace

TEST_CASE("client: multiplayer: a receipt that cannot be written leaves the game; the save as it was") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = MultiSetup(directory);
    const UnwrittenReceipt lost = LoseReceipt(*setup, directory);
    CHECK_MESSAGE(lost.left, "[sv-receipt-write-fails-leaves]");
    CHECK_MESSAGE(lost.after == lost.before, "[sv-receipt-write-fails-leaves] the save as it was");
    CHECK(!ReadBack(directory).entry->received);
}

// The Match has the carried list and the save still has it too (quest-core declaration 2.6): what the player does with
// the stash meanwhile must neither make an item twice nor lose one once the game is joined again and over.
TEST_CASE("client: multiplayer: a receipt that could not be written, then a move of the stash: the game joined again and over, each item is there once") {
    TempDirectory directory;
    PC::PlayerSave start;
    start.carried = PlayerLoadout();
    start.stash = {{"nail_ammo", 0, 5}};
    WriteStart(directory, start);
    auto setup = MultiSetup(directory);
    REQUIRE(LoseReceipt(*setup, directory).left);
    const std::string path = PC::SavePath(directory.Utf8());
    const PW::GameRules rules = PW::GameRulesOf(*ShippedContent(), PW::RuleTables{}, 0);
    PC::StashMove moved;
    SUBCASE("a carried weapon put away") { moved = PC::PutAwayInSave(path, rules, 0).value(); }
    SUBCASE("a stashed stack taken out") { moved = PC::TakeOutOfSave(path, rules, 0).value(); }
    CHECK_MESSAGE((moved.refused && moved.refused->code == PC::StashRefusalCode::Unsettled), "[qc-unsettled-stash] refused");
    // The Client started again: the game of the save's entry is joined first ([ks-start-resumes]), read from the save as
    // it is now. The memory link has no address to keep in the entry: the connection is given.
    setup->Client().ResourceMut<PC::ScreenRequest>()->next =
        PC::ScreenChange{.screen = PC::Screen::ResumeMatch, .resume = PC::ResumeState{.atStart = true, .connect = GameScreen().connect}};
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return Received(directory); }, 2000), "[qc-unsettled-conserved] the receipt written this time: " << setup->Screen().status);
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    GameWorld(*setup->match).ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Lobby; }, 400), "[qc-unsettled-conserved] the game is over");
    const PC::PlayerSave over = ReadBack(directory);
    CHECK(!over.entry);
    auto before = PiecesOf(start);
    auto after = PiecesOf(over);
    CHECK_MESSAGE(after["nailer_v2"] == before["nailer_v2"], "[qc-unsettled-conserved] nailers: " << after["nailer_v2"] << ", were " << before["nailer_v2"]);
    CHECK_MESSAGE(after["nail_ammo"] == before["nail_ammo"], "[qc-unsettled-conserved] nails: " << after["nail_ammo"] << ", were " << before["nail_ammo"]);
}

TEST_CASE("client: multiplayer: two deaths, then the game left: the record's deaths +2, the rest as it was") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = MultiSetup(directory);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    for (int death = 0; death < 2; ++death) {
        KillAtMatch(*setup);
        setup->Frames(90);
    }
    const PC::PlayerSave before = ReadBack(directory);
    setup->Client().ResourceMut<PC::ScreenRequest>()->next = PC::ScreenChange{.screen = PC::Screen::Lobby};
    setup->Frame();
    REQUIRE(setup->Screen().screen == PC::Screen::Lobby);
    PC::PlayerSave after = ReadBack(directory);
    CHECK_MESSAGE(after.record.deaths == before.record.deaths + 2, "[sv-leave-deaths] " << after.record.deaths);
    after.record.deaths = before.record.deaths;
    CHECK_MESSAGE(after == before, "[sv-leave-deaths] nothing else changed");
}

TEST_CASE("client: multiplayer: deaths that cannot be written when the game is left are said after the next screen's status") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = MultiSetup(directory);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    KillAtMatch(*setup);
    setup->Frames(90);
    const PC::PlayerSave before = ReadBack(directory);
    // The player's directory becomes a file: the save at its path can be neither read nor written.
    const std::filesystem::path moved = directory.path.string() + ".moved";
    std::filesystem::rename(directory.path, moved);
    { std::ofstream(directory.path, std::ios::binary) << "not a directory"; }
    setup->Client().ResourceMut<PC::ScreenRequest>()->next =
        PC::ScreenChange{.screen = PC::Screen::Lobby, .status = "接続が切れました"};
    setup->Frame();
    std::filesystem::remove(directory.path);
    std::filesystem::rename(moved, directory.path);
    REQUIRE(setup->Screen().screen == PC::Screen::Lobby);
    const std::string status = setup->Screen().status;
    CHECK_MESSAGE(status.starts_with("接続が切れました　死亡数を記録できません: "), "[sv-leave-deaths-failure-said] " << status);
    CHECK_MESSAGE(ReadBack(directory) == before, "the save as it was");
}

// ---- ResumeMatch and the menu's leave (disconnect-keep-seat declaration 4.7, 4.10, 4.11; save-loadout declaration
// 17.3, 17.4, 17.6): a Match that holds a seat (the multiplayer end's seat rules), the Client's own thresholds (client.json).

namespace {

constexpr std::uint64_t kMatchId = 0x51aa07c3e2b94f10ULL;

// The Client's connection ends by its own timeout after a second of silence; ResumeMatch tries again every second.
void QuickReconnect(PC::ClientStart& start) {
    start.config.net.timeoutAfter = std::chrono::seconds(1);
    start.config.net.handshakeTimeout = std::chrono::milliseconds(500);
    start.config.reconnect.retry = 1.0;
}

// The memory link between the Client and the Match loses every datagram both ways (cut), or none.
void CutLink(Setup& setup, const bool cut) {
    N::MemoryLinkImpairment impairment;
    impairment.lossPer10000 = cut ? 10000 : 0;
    setup.first.first.SetOutgoingImpairment(impairment);
    setup.first.second.SetOutgoingImpairment(impairment);
}

// The own player at the Match, and the connection that controls it (0: none).
K::EntityId ControllerAtMatch(Setup& setup, const K::EntityId player) {
    K::World& match = GameWorld(*setup.match);
    for (const K::EntityId id : match.Entities()) {
        const auto* controls = match.Get<N::PeerControls>(id);
        if (controls != nullptr && controls->entity == player) return id;
    }
    return 0;
}


// A save with an entry of a game the player may still be in (the core PvP loadout already handed in when received).
PC::PlayerSave EntrySave(const PC::SaveEntry& entry) {
    PC::PlayerSave save = MultiSave();
    if (entry.received) {
        save.carried.clear();
        save.record.games = 1;
    }
    save.entry = entry;
    return save;
}

// The Client starting at the start screen (then afterSplash: the menu, unless the test says).
std::unique_ptr<Setup> StartSetup(const TempDirectory& directory, std::optional<GYO::Engine::OS::SocketAddress> gateway = std::nullopt,
                                  const std::function<void(PC::ClientStart&)>& adjust = {}) {
    return std::make_unique<Setup>(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Splash}, directory.Utf8(), gateway, std::vector<std::uint64_t>{}, 0,
                                   [adjust](PC::ClientStart& start) {
                                       start.afterSplash = PC::ScreenChange{.screen = PC::Screen::Menu};
                                       QuickReconnect(start);
                                       if (adjust) adjust(start);
                                   },
                                   nullptr, HoldContent(30.0), 0, HoldContent(30.0), HandInMatch());
}

} // namespace

TEST_CASE("client: resume: what ends an attempt's connection: over, or tried again") {
    using R = N::DisconnectReason;
    using M = object_fps_pvp::match::AdmissionRefusal;
    const auto refused = [](const M refusal) { return object_fps_pvp::match::EncodeAdmissionRefusal(refusal); };
    CHECK_MESSAGE(PC::JudgeAttemptEnd(R::Refused, refused(M::LeftMatch)) == PC::ResumeVerdict::Ended, "[ks-attempt-verdicts]");
    CHECK(PC::JudgeAttemptEnd(R::Refused, refused(M::MatchFull)) == PC::ResumeVerdict::Ended);
    CHECK_MESSAGE(PC::JudgeAttemptEnd(R::Refused, refused(M::Expired)) == PC::ResumeVerdict::Retry, "[ks-expired-token-retries]");
    CHECK(PC::JudgeAttemptEnd(R::Refused, refused(M::User)) == PC::ResumeVerdict::Retry);
    for (const R reason : {R::ProtocolMismatch, R::FingerprintMismatch, R::StepLengthMismatch, R::IdRangeOverlap, R::ClosedByRemote}) {
        CHECK_MESSAGE(PC::JudgeAttemptEnd(reason, "") == PC::ResumeVerdict::Ended, "[ks-attempt-verdicts] " << N::ToString(reason));
    }
    for (const R reason : {R::ChallengeFailed, R::HandshakeTimeout, R::Timeout}) {
        CHECK_MESSAGE(PC::JudgeAttemptEnd(reason, "") == PC::ResumeVerdict::Retry, "[ks-attempt-verdicts] " << N::ToString(reason));
    }
}

TEST_CASE("client: resume: a refusal is judged by its code, never by its text") {
    using R = N::DisconnectReason;
    using M = object_fps_pvp::match::AdmissionRefusal;
    const auto judged = [](const M refusal) { return PC::JudgeAttemptEnd(R::Refused, object_fps_pvp::match::EncodeAdmissionRefusal(refusal)); };
    // The token's refusals pass (a later attempt asks for a new token); the seat's do not.
    for (const M refusal : {M::Length, M::Version, M::Signature, M::Match, M::User, M::Expired}) {
        CHECK_MESSAGE(judged(refusal) == PC::ResumeVerdict::Retry, "[sv-refusal-token-retries] " << object_fps_pvp::match::AdmissionRefusalName(refusal));
    }
    CHECK_MESSAGE(judged(M::LeftMatch) == PC::ResumeVerdict::Ended, "[sv-refusal-left-ends]");
    CHECK_MESSAGE(judged(M::MatchFull) == PC::ResumeVerdict::Ended, "[sv-refusal-full-ends]");
    // A refusal without a code this build knows is the game's end, whatever its text says.
    CHECK_MESSAGE(PC::JudgeAttemptEnd(R::Refused, "token expired") == PC::ResumeVerdict::Ended, "[sv-refusal-uncoded-ends] the text alone");
    CHECK_MESSAGE(PC::JudgeAttemptEnd(R::Refused, "[refusal 99] token expired") == PC::ResumeVerdict::Ended, "[sv-refusal-uncoded-ends] an unknown code");
    CHECK_MESSAGE(PC::JudgeAttemptEnd(R::Refused, "") == PC::ResumeVerdict::Ended, "[sv-refusal-uncoded-ends] no detail");
}

TEST_CASE("client: a game from a room whose Match never answers goes back saying the Match did not answer; --connect's words stay") {
    for (const std::uint64_t room : {std::uint64_t{3}, std::uint64_t{0}}) {
        CAPTURE(room);
        PC::ScreenChange game = GameScreen();
        game.room = room;
        Setup setup(1, 4, 0, game, {}, std::nullopt, {}, 0, [](PC::ClientStart& start) { start.config.net.handshakeTimeout = std::chrono::milliseconds(500); });
        CutLink(setup, true);
        REQUIRE(FramesUntil(setup, [&] { return setup.Screen().screen != PC::Screen::MultiGame; }, 2000));
        if (room != 0) {
            CHECK_MESSAGE(setup.Screen().status == "対戦サーバーから応答がありません", "[pvp-game-handshake-from-room] " << setup.Screen().status);
        } else {
            CHECK_MESSAGE(setup.Screen().status == "Match から応答がありません。アドレスと Match の起動を確かめてください",
                          "[pvp-game-handshake-from-room] " << setup.Screen().status);
        }
    }
}

TEST_CASE("client: resume: a connection that times out joins the game again: the same player, the same request, nothing written or made twice") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content, QuickReconnect);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    const std::uint64_t request = setup->Screen().entry->request;
    const K::EntityId player = PlayerOf(GameWorld(*setup->match), 1);
    REQUIRE(player != 0);
    KillAtMatch(*setup);
    setup->Frames(10);
    REQUIRE(setup->Client().Resource<PC::ClientView>()->ownPlayer != 0);
    CutLink(*setup, true);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400), "[ks-timeout-resumes]");
    CHECK_MESSAGE(setup->Screen().deaths == 1, "[ks-resume-deaths-carried] the game's death goes along: " << setup->Screen().deaths);
    CHECK_MESSAGE(ReadBack(directory).entry.has_value(), "[ks-timeout-keeps-entry]");
    CHECK(ReadBack(directory).record.deaths == 0);
    CutLink(*setup, false);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::MultiGame && PC::StatusOf(setup->Client()).playing; }, 2000),
                    "[ks-resume-joins] " << setup->Screen().status);
    REQUIRE(setup->Screen().entry.has_value());
    CHECK_MESSAGE(setup->Screen().entry->request == request, "[ks-resume-same-request]");
    CHECK_MESSAGE(setup->Screen().connect->userId == 1, "[ks-resume-entry-user]");
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return ControllerAtMatch(*setup, player) != 0; }, 400), "[ks-resume-takes-over] the new connection controls it");
    CHECK_MESSAGE(PlayerOf(GameWorld(*setup->match), 1) == player, "[ks-resume-takes-over] the same player");
    CHECK_MESSAGE(MatchItems(*setup) == 5, "[ks-resume-takes-over] nothing made twice");
    const auto receipt = setup->Client().Resource<PC::ClientView>()->receipt;
    REQUIRE(receipt.has_value());
    CHECK_MESSAGE(receipt->intact, "[ks-resume-takes-over] the entry's receipt, intact");
    setup->Frames(30);
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{1, 0}), "[ks-resume-one-receipt] the receipt is not written again");
    REQUIRE(save.entry.has_value());
    CHECK(save.entry->request == request);
    CHECK(save.entry->received);
    // The game ends: its deaths are the ones before the reconnection too.
    GameWorld(*setup->match).ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Lobby; }, 200));
    CHECK_MESSAGE(ReadBack(directory).record.deaths == 1, "[ks-resume-deaths-carried] " << ReadBack(directory).record.deaths);
    CHECK(!ReadBack(directory).entry);
}

// The item requests a Sim World leaves waiting (inventory-i4-move declaration 4.7): a drop that never got to the Match
// before the connection was lost is sent again, by its number, by the next Sim World of the match, once it has its
// player. (That a number asked again is answered from the Match's ledger, not carried out twice: ItemRequestTests.)
TEST_CASE("client: resume: a drop that did not get through is sent again by the next Sim World; the Match carries it out once") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    // MultiSetup's, with the Match's results read (WithItemDriver).
    auto setup = std::make_unique<Setup>(1, 4, 0, std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0, QuickReconnect, nullptr,
                                         content, 0, content, HandInMatch(), &WithItemDriver);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    K::World& match = GameWorld(*setup->match);
    const auto& results = match.Resource<ItemDriver>()->results;
    const PW::ItemRequestRecord& record = *match.Resource<PW::ItemRequestRecord>();
    const K::EntityId player = PlayerOf(match, 1);
    REQUIRE(player != 0);
    const std::uint32_t slot = match.Get<PW::ActiveItem>(player)->slot;
    REQUIRE(slot != 0);
    K::EntityId inHand = 0;
    for (const K::EntityId id : *match.Get<PW::HeldItems>(player)) {
        if (match.Get<PW::ItemIn>(id)->slot == slot) inHand = id;
    }
    REQUIRE(inHand != 0);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).captured; }, 400), "the game has the pointer: the keys are the player's");
    // What the Client sends is lost; the Match is still heard (the Client's controls stay fresh: the press is taken).
    N::MemoryLinkImpairment lost;
    lost.lossPer10000 = 10000;
    setup->first.second.SetOutgoingImpairment(lost);
    setup->Next().keys.push_back(Key(I::KeyCode::G));
    setup->Frame();
    setup->Next().keys.push_back(Key(I::KeyCode::G, I::ButtonState::Released));
    setup->Frames(10);
    REQUIRE_MESSAGE(record.KeptOf(1) == nullptr, "the drop did not get to the Match");
    CutLink(*setup, true);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
    CutLink(*setup, false);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::MultiGame && PC::StatusOf(setup->Client()).playing; }, 2000));
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return match.Get<PW::OnGround>(inHand) != nullptr; }, 400),
                    "[pvp-i4m-resend] the next Sim World sent it again: the Match dropped it");
    REQUIRE(record.KeptOf(1) != nullptr);
    CHECK_MESSAGE(record.KeptOf(1)->size() == 1U, "[pvp-i4m-resend] one request, carried out once");
    REQUIRE(FramesUntil(*setup, [&] { return results.size() == 1U; }));
    CHECK(results.front().request == record.KeptOf(1)->front().request);
    CHECK(!results.front().refused);
    setup->Frames(30);
    CHECK_MESSAGE(results.size() == 1U, "[pvp-i4m-resend] answered once: the result ended its wait");
}

TEST_CASE("client: resume: a Match that closes the connection is not joined again: back to the lobby, the entry kept") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content, QuickReconnect);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    K::World& match = GameWorld(*setup->match);
    std::optional<std::uint32_t> connection;
    for (const K::EntityId id : match.Entities()) {
        const auto* peer = match.Get<N::Peer>(id);
        if (peer != nullptr && peer->userId == 1) connection = peer->connectionId;
    }
    REQUIRE(connection.has_value());
    setup->match->Buffer().Find<N::NetService>()->Server()->Close(*connection);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen != PC::Screen::MultiGame; }));
    REQUIRE_MESSAGE(setup->Screen().screen == PC::Screen::Lobby, "[ks-closed-not-resumed] " << static_cast<int>(setup->Screen().screen));
    setup->Frames(60);
    CHECK_MESSAGE(setup->client->Buffer().Find<N::NetService>()->Client() == nullptr, "[ks-closed-not-resumed] no new connection");
    CHECK_MESSAGE(ReadBack(directory).entry.has_value(), "[ks-closed-keeps-entry]");
}

TEST_CASE("client: resume: the Match's seat given up before the attempt: the game is over, the entry cleared, the leaving one death") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    // The Match holds the seat a quarter second (its own value, put into its rules after the rules digest was taken: both
    // ends agree on the content), from its own timeout of the connection (net's 10 s): the link stays cut until the
    // player departed there.
    auto setup = MultiSetup(directory, 0, HoldContent(30.0), HoldContent(30.0), QuickReconnect);
    GameWorld(*setup->match).ResourceMut<PW::GameRules>()->tables.seat.holdSeconds = 0.25;
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    CutLink(*setup, true);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
    REQUIRE(FramesUntil(*setup, [&] { return PlayerOf(GameWorld(*setup->match), 1) == 0; }, 64 * 12));
    CHECK(ReadBack(directory).entry.has_value());
    CutLink(*setup, false);
    // Refused at once ("left the match"), not tried again until the hold runs out.
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Lobby; }, 64 * 5), "[ks-resume-ended]");
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE(!save.entry, "[ks-resume-ended] the entry cleared");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{1, 1}), "[ks-resume-ended-death] the leaving is a death (the receipt was written)");
    CHECK(save.carried.empty());
    CHECK(OrphanItems(GameWorld(*setup->match)).empty());
}

TEST_CASE("client: resume: a Match other than the entry's is handed nothing: the game is over") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content, QuickReconnect);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    const K::EntityId player = PlayerOf(GameWorld(*setup->match), 1);
    CutLink(*setup, true);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
    // The save's entry names another Match (as when the address now runs another game).
    PC::PlayerSave other = ReadBack(directory);
    other.entry->match = kMatchId + 1;
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), other).has_value());
    CutLink(*setup, false);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Lobby; }, 3000), "[ks-match-id-checked]");
    CHECK_MESSAGE(setup->Screen().status.find("別の対戦") != std::string::npos, "[ks-match-id-checked] " << setup->Screen().status);
    CHECK_MESSAGE(!ReadBack(directory).entry, "[ks-match-id-checked] the entry cleared");
    CHECK_MESSAGE(ControllerAtMatch(*setup, player) == 0, "[ks-match-id-checked] nothing handed in: the player is not taken over");
}

TEST_CASE("client: resume: the menu's leave: confirmed, the save written first, the Match lets the player go at once; the menu") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content, QuickReconnect);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    setup->Shown();
    AskLeave(*setup);
    REQUIRE_MESSAGE(setup->Client().Get<GYO::Engine::Ui::UiRoot>(setup->Root())->canvas == "leave", "[ks-leave-confirm]");
    CHECK_MESSAGE(ReadBack(directory).entry.has_value(), "[ks-leave-confirm] nothing written before the confirmation");
    ConfirmLeave(*setup);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 400), "[ks-leave-goes] " << setup->Screen().status);
    CHECK_MESSAGE(PlayerOf(GameWorld(*setup->match), 1) == 0, "[ks-leave-departs] the Match let the player go, not into a held seat");
    CHECK(OrphanItems(GameWorld(*setup->match)).empty());
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE(!save.entry, "[ks-leave-entry-cleared]");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{1, 1}), "[ks-leave-death] the leaving is a death");
    setup->Frames(10);
    CHECK_MESSAGE(ReadBack(directory).record.deaths == 1, "[ks-leave-death] written once");
}

TEST_CASE("client: rooms: the leave's confirmation says the items are lost on the stages that take them, and only there") {
    // Every installed stage: what it says is what the leave does to the save.
    for (std::size_t stage = 0; stage < ShippedContent()->rules.stages.size(); ++stage) {
        const std::string& id = ShippedContent()->rules.stages[stage].id;
        CAPTURE(id);
        TempDirectory directory;
        WriteStart(directory, MultiSave());
        const std::string before = FileText(PC::SavePath(directory.Utf8()));
        Setup setup(1, 4, 0, std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0, std::function<void(PC::ClientStart&)>{},
                    nullptr, ShippedContent(), 0, nullptr, [stage](PW::WorldOptions& options) {
                        HandInMatch()(options);
                        options.stage = stage;
                    });
        const bool takes = ShippedContent()->RulesOf(PW::WorldEnd::Match, ShippedContent()->rules.solo, stage).tables.entry.Takes();
        CHECK_MESSAGE(takes == (id == "field" || id == "raid"), "[pvp-leave-words] the premise");
        setup.Shown();
        if (takes) REQUIRE(FramesUntil(setup, [&] { return Received(directory); }, 2000));
        AskLeave(setup);
        REQUIRE(Canvas(setup) == "leave");
        CHECK_MESSAGE(setup.Binding("leave_words") == (takes ? "持ち物は全部失います。対戦は続きます。" : "対戦は続きます。"), "[pvp-leave-words] " << setup.Binding("leave_words"));
        ConfirmLeave(setup);
        REQUIRE(FramesUntil(setup, [&] { return setup.Screen().screen != PC::Screen::MultiGame; }, 400));
        setup.Frames(10);
        if (takes) {
            CHECK_MESSAGE(ReadBack(directory).carried.empty(), "[pvp-leave-words] what was taken along is gone");
        } else {
            CHECK_MESSAGE(FileText(PC::SavePath(directory.Utf8())) == before, "[pvp-leave-words] nothing is lost");
        }
    }
}

TEST_CASE("client: resume: the leave asked while the game is being joined again says the items are lost") {
    // The attempt plays its first arena and stage until the Match answers: those take nothing, but the entry is in the save.
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    std::size_t stage = 0;
    while (ShippedContent()->rules.stages[stage].id != "field") ++stage;
    Setup setup(1, 4, 0, std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0, QuickReconnect, nullptr, ShippedContent(), 0,
                nullptr, [stage](PW::WorldOptions& options) {
                    HandInMatch()(options);
                    options.stage = stage;
                });
    REQUIRE(FramesUntil(setup, [&] { return Received(directory); }, 2000));
    CutLink(setup, true);
    REQUIRE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::ResumeMatch; }, 400));
    REQUIRE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::MultiGame && Canvas(setup) == "loading"; }, 400));
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Canvas(setup) == "leave"; }, 20), "[pvp-leave-words-resume] the leave is asked: " << Canvas(setup));
    CHECK_MESSAGE(setup.Binding("leave_words") == "持ち物は全部失います。対戦は続きます。", "[pvp-leave-words-resume] " << setup.Binding("leave_words"));
}

TEST_CASE("client: resume: the pause's leave clicked with the mouse: the click is the button's, the pointer stays the player's") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content, QuickReconnect);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    setup->Shown();
    // The game has the pointer (taken as the loading screen went), then Escape gives it back with the pause.
    REQUIRE(PC::StatusOf(setup->Client()).captured);
    setup->Press(I::KeyCode::Escape);
    REQUIRE(FramesUntil(*setup, [&] { return CanvasShown(*setup, "pause"); }, 400));
    REQUIRE_FALSE(PC::StatusOf(setup->Client()).captured);
    // この対戦を離れる clicked: the leave's confirmation, and the pointer still the player's to click its buttons.
    ClickAt(*setup, ElementCentre(*setup, "evacuate"));
    REQUIRE(FramesUntil(*setup, [&] { return CanvasShown(*setup, "leave"); }, 400));
    CHECK_FALSE_MESSAGE(PC::StatusOf(setup->Client()).captured, "[ui-click-not-game] the button's click did not take the pointer");
    CHECK(setup->Client().Resource<W::WindowRequest>()->cursorVisible);
    CHECK(setup->Client().Resource<W::WindowRequest>()->cursorGrab == W::CursorGrab::None);
    // A click under the confirmation, off its buttons, is the box's too.
    ClickAt(*setup, {20.0F, 20.0F});
    setup->Frames(2);
    CHECK_FALSE_MESSAGE(PC::StatusOf(setup->Client()).captured, "[ui-click-not-game] a click under the leave's box");
    // The pointer is free to press 離れる on the confirmation.
    ClickAt(*setup, ElementCentre(*setup, "leave"));
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 400), "[ui-click-not-game] " << setup->Screen().status);
}

TEST_CASE("client: resume: the leave waits for the Match's answer: a LeaveMatch that does not get through at first gets through later") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content, QuickReconnect);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    setup->Shown();
    AskLeave(*setup);
    REQUIRE(setup->Client().Get<GYO::Engine::Ui::UiRoot>(setup->Root())->canvas == "leave");
    // Nothing from the Client reaches the Match for a while (half a second: under the leave's wait, and the Match's
    // timeout).
    N::MemoryLinkImpairment lost;
    lost.lossPer10000 = 10000;
    setup->first.second.SetOutgoingImpairment(lost);
    ConfirmLeave(*setup);
    setup->Frames(32);
    CHECK_MESSAGE(PlayerOf(GameWorld(*setup->match), 1) != 0, "the Match has heard nothing yet");
    setup->first.second.SetOutgoingImpairment({});
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 400));
    setup->Frames(10);
    CHECK_MESSAGE(PlayerOf(GameWorld(*setup->match), 1) == 0, "[ks-leave-waits] the Match let the player go, not into a held seat");
}

TEST_CASE("client: resume: a leave whose save cannot be written stays in the game and sends nothing") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content, QuickReconnect);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    setup->Shown();
    AskLeave(*setup);
    REQUIRE(setup->Client().Get<GYO::Engine::Ui::UiRoot>(setup->Root())->canvas == "leave");
    const std::filesystem::path moved = directory.path.string() + ".moved";
    std::filesystem::rename(directory.path, moved);
    { std::ofstream(directory.path, std::ios::binary) << "not a directory"; }
    ConfirmLeave(*setup);
    setup->Frames(120);
    const bool stayed = setup->Screen().screen == PC::Screen::MultiGame;
    const std::string said = setup->Binding("leave_status");
    const bool kept = PlayerOf(GameWorld(*setup->match), 1) != 0 && ControllerAtMatch(*setup, PlayerOf(GameWorld(*setup->match), 1)) != 0;
    std::filesystem::remove(directory.path);
    std::filesystem::rename(moved, directory.path);
    CHECK_MESSAGE(stayed, "[ks-leave-write-first] the player stays");
    CHECK_MESSAGE(said.find("離れられません") != std::string::npos, "[ks-leave-write-first] " << said);
    CHECK_MESSAGE(kept, "[ks-leave-write-first] no LeaveMatch: the Match still has the player, controlled");
    CHECK(ReadBack(directory).entry.has_value());
}

TEST_CASE("client: resume: at the start an entry joins its game first, as the entry's user with its request; given up, the menu") {
    TempDirectory directory;
    PC::SaveEntry entry{0x9f3c2a7b11d04e58ULL, kMatchId, 7, PC::EntryAddress{"127.0.0.1:47000"}, 0.5, true};
    WriteStart(directory, EntrySave(entry));
    auto setup = StartSetup(directory);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400), "[ks-start-resumes]");
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::MultiGame; }, 100));
    REQUIRE(setup->Screen().connect.has_value());
    CHECK_MESSAGE(setup->Screen().connect->userId == 7, "[ks-resume-entry-user] the entry's user, not the Client's own");
    const auto* address = std::get_if<GYO::Engine::OS::SocketAddress>(&setup->Screen().connect->server);
    CHECK_MESSAGE((address != nullptr && address->ToString() == "127.0.0.1:47000"), "[ks-resume-entry-address]");
    REQUIRE(setup->Screen().entry.has_value());
    CHECK_MESSAGE(setup->Screen().entry->request == entry.request, "[ks-resume-entry-request]");
    CHECK(setup->Screen().entry->receipt);
    // Nobody answers at that address: the entry's hold_seconds from the flow's start, then the menu.
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 400), "[ks-resume-gives-up]");
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE(!save.entry, "[ks-resume-gives-up] the entry cleared");
    CHECK_MESSAGE(save.record.deaths == 1, "[ks-resume-gives-up] received: the leaving is a death");
}

TEST_CASE("client: resume: an entry without hold_seconds is not given up by time: nobody answers, it is tried again") {
    TempDirectory directory;
    PC::SaveEntry entry{0x9f3c2a7b11d04e58ULL, kMatchId, 7, PC::EntryAddress{"127.0.0.1:47000"}, std::nullopt, true};
    WriteStart(directory, EntrySave(entry));
    auto setup = StartSetup(directory);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
    const bool ended = FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 64 * 3);
    CHECK_FALSE_MESSAGE(ended, "[ks-resume-until-end] " << setup->Screen().status);
    CHECK_MESSAGE(setup->Screen().screen == PC::Screen::MultiGame, "[ks-resume-until-end] the attempt still waits for its handshake");
    CHECK_MESSAGE(ReadBack(directory).entry.has_value(), "[ks-resume-until-end] the entry kept");
}

TEST_CASE("client: resume: at the start an entry not received gives up without a death; the carried list as it was") {
    TempDirectory directory;
    PC::SaveEntry entry{0x9f3c2a7b11d04e58ULL, kMatchId, 7, PC::EntryAddress{"127.0.0.1:47000"}, 0.25, false};
    WriteStart(directory, EntrySave(entry));
    auto setup = StartSetup(directory);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::MultiGame; }, 400));
    CHECK_MESSAGE(setup->Screen().entry->items == MultiSave().carried, "[ks-resume-entry-items] the save's carried list, not handed in yet");
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 400));
    const PC::PlayerSave save = ReadBack(directory);
    CHECK(!save.entry);
    CHECK_MESSAGE(save.record == PC::PlayerRecord{}, "[ks-resume-not-received] no death");
    CHECK(save.carried == MultiSave().carried);
}

TEST_CASE("client: resume: through the entry's Gateway: a new connect from the room; an ended match ends it; trouble is tried again") {
    FakeGateway gateway;
    const auto entryAt = [&gateway](const std::uint64_t user) {
        return PC::SaveEntry{0x9f3c2a7b11d04e58ULL, kMatchId, user, PC::EntryRoom{3, gateway.Address().ToString()}, 30.0, true};
    };
    SUBCASE("the room's connect: an attempt as the entry's user, with the room's token") {
        TempDirectory directory;
        WriteStart(directory, EntrySave(entryAt(7)));
        gateway.StartRoom();
        gateway.PlayMap("safehouse_team");
        auto setup = StartSetup(directory);
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::MultiGame; }, 400), "[ks-resume-gateway-connect]");
        CHECK_MESSAGE(setup->Screen().expedition == "safehouse_team",
                      "[pvp-extract-resume-home] the room's expedition: settled after it joined again, the player still has a safehouse to go to");
        CHECK_MESSAGE(Asked(gateway, "GET", "/v1/rooms/3"), "[ks-resume-gateway-connect] the room read at the entry's Gateway");
        const PC::ScreenChange& attempt = setup->Screen();
        CHECK(attempt.room == 3);
        CHECK_MESSAGE(attempt.expedition == "safehouse_team", "[ks-resume-map-told] the room's map: " << attempt.expedition);
        CHECK(attempt.connect->userId == 7);
        CHECK(attempt.connect->token == std::vector<std::byte>{std::byte{0x00}, std::byte{0xff}});
        CHECK(attempt.entry->request == 0x9f3c2a7b11d04e58ULL);
    }
    SUBCASE("a match that ended (410): the entry cleared, the leaving a death, the menu") {
        TempDirectory directory;
        WriteStart(directory, EntrySave(entryAt(7)));
        gateway.EndMatch();
        auto setup = StartSetup(directory);
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 400), "[ks-entry-cleared-on-410]");
        CHECK_MESSAGE(!ReadBack(directory).entry, "[ks-entry-cleared-on-410]");
        CHECK(ReadBack(directory).record.deaths == 1);
        CHECK(setup->Screen().status == "対戦は終わりました");
    }
    SUBCASE("the room's connect is another user's: this profile cannot join it") {
        TempDirectory directory;
        WriteStart(directory, EntrySave(entryAt(9)));
        gateway.StartRoom();
        auto setup = StartSetup(directory);
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 400), "[ks-resume-other-user]");
        CHECK(!ReadBack(directory).entry);
    }
    SUBCASE("the Gateway in trouble until the entry's hold_seconds: the game given up") {
        TempDirectory directory;
        PC::SaveEntry entry = entryAt(7);
        entry.holdSeconds = 1.5;
        WriteStart(directory, EntrySave(entry));
        gateway.FailRoomReads(true);
        auto setup = StartSetup(directory);
        REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 64 * 4), "[ks-resume-hold-gives-up]");
        CHECK(!ReadBack(directory).entry);
    }
    SUBCASE("the Gateway's trouble (503): asked again after retry_seconds, the entry kept") {
        TempDirectory directory;
        WriteStart(directory, EntrySave(entryAt(7)));
        gateway.FailRoomReads(true);
        auto setup = StartSetup(directory);
        const auto reads = [&] {
            int n = 0;
            for (const auto& seen : gateway.Requests()) n += seen.method == "GET" && seen.target == "/v1/rooms/3" ? 1 : 0;
            return n;
        };
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return reads() >= 2; }, 400), "[ks-resume-retries]");
        CHECK(setup->Screen().screen == PC::Screen::ResumeMatch);
        CHECK_MESSAGE(ReadBack(directory).entry.has_value(), "[ks-resume-retries] the entry kept");
    }
}

TEST_CASE("client: resume: キャンセル asks once; 放棄する gives the game up (the entry cleared, a death); 待つ goes back") {
    TempDirectory directory;
    PC::SaveEntry entry{0x9f3c2a7b11d04e58ULL, kMatchId, 7, PC::EntryRoom{3, "127.0.0.1:1"}, 30.0, true};
    WriteStart(directory, EntrySave(entry));
    // The room's Gateway answers nobody (port 1): the screen stays while its reads fail.
    auto setup = StartSetup(directory);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
    setup->Load();
    REQUIRE(setup->Client().Get<GYO::Engine::Ui::UiRoot>(setup->Root())->canvas == "resume");
    // Its two lines: the attempts, and the reason on its own.
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return !setup->Binding("reason").empty(); }, 400), "[pvp-resume-reason]");
    CHECK_MESSAGE(setup->Binding("reason") == "Gateway（127.0.0.1:1）に接続できません", "[pvp-resume-reason] " << setup->Binding("reason"));
    CHECK_MESSAGE(setup->Binding("status").ends_with(" 回目）"), "[pvp-resume-reason] " << setup->Binding("status"));
    setup->Press(I::KeyCode::Enter);
    setup->Load();
    REQUIRE_MESSAGE(setup->Client().Get<GYO::Engine::Ui::UiRoot>(setup->Root())->canvas == "resume_cancel", "[ks-resume-cancel-asks]");
    // 待つ (the focused button): back to waiting.
    setup->Press(I::KeyCode::Enter);
    setup->Load();
    CHECK_MESSAGE(setup->Client().Get<GYO::Engine::Ui::UiRoot>(setup->Root())->canvas == "resume", "[ks-resume-cancel-waits]");
    CHECK(ReadBack(directory).entry.has_value());
    setup->Press(I::KeyCode::Enter);
    setup->Load();
    setup->Press(I::KeyCode::Tab);
    setup->Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 60), "[ks-resume-abandon]");
    CHECK_MESSAGE(!ReadBack(directory).entry, "[ks-resume-abandon] the entry cleared");
    CHECK(ReadBack(directory).record.deaths == 1);
}

// The number key 2 changes to the AK (weapon-switch declaration 4.3): the Match changes, and the first person follows
// it -- the AK's parts shown and posed in its own model's nodes, the Nailer's off the camera's layers.
TEST_CASE("client: the key 2 changes to the AK in slot 2: the Match changes, the first person shows the AK's parts posed and hides the Nailer's; the key is one change") {
    Setup setup;
    setup.Shown();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    // The AK in its secondary slot, put in at the Match (the entry's list gives the Nailer only).
    K::World& match = GameWorld(*setup.match);
    const PW::CarriedPlan plan = PW::PlanCarried(*match.Resource<PW::GameRules>(), match.Get<PW::Owner>(own)->userId,
                                                 std::vector<PW::CarriedItem>{{"patchwood_ak", "secondary", 30, 0}});
    REQUIRE(plan.refused.empty());
    K::EntityId nextItem = 7'000'001;
    const PW::ActiveItem before = *match.Get<PW::ActiveItem>(own);
    PW::PutCarried(match, own, plan, nextItem);
    *match.GetMut<PW::ActiveItem>(own) = before;  // the Nailer stays in hand
    setup.Frames(30);
    setup.Press(I::KeyCode::Digit2);
    setup.Next().keys.push_back(Key(I::KeyCode::Digit2, I::ButtonState::Released));
    setup.Frames(120);
    CHECK_MESSAGE(match.Get<PW::ActiveItem>(own)->slot == 2U, "[ws-client-key] the Match changed to slot 2");
    std::size_t akShown = 0;
    std::size_t nailerShown = 0;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* mesh = setup.Client().Get<R::Mesh3d>(id);
        const auto* pose = setup.Client().Get<R::SkinPose>(id);
        const auto* layers = setup.Client().Get<R::RenderLayers>(id);
        if (mesh == nullptr || pose == nullptr || layers == nullptr || setup.Client().Get<K::ChildOf>(id) == nullptr) continue;
        const auto* model = std::get_if<GYO::Engine::Asset::Handle<GYO::Engine::Model::ModelData>>(&mesh->model);
        if (model == nullptr) continue;
        if (model->Id().Text() == "object_fps_pvp.model.patchwood_ak" && layers->mask != 0U) {
            ++akShown;
            CHECK_MESSAGE(pose->nodes.size() == setup.presentation->viewmodels[1].models[0].model->nodes.size(), "[ws-client-ak-posed]");
        }
        if (model->Id().Text() == "object_fps_pvp.model.nailer_v2" && layers->mask != 0U) ++nailerShown;
    }
    CHECK_MESSAGE(akShown == setup.presentation->viewmodels[1].models[0].model->meshes.size(), "[ws-client-ak-shown] " << akShown);
    CHECK_MESSAGE(nailerShown == 0U, "[ws-client-nailer-hidden] " << nailerShown);
    // Dead and respawned: the first weapon slot in hand, and it stays there (the key was one change, not a held one).
    {
        PW::PlayerCombat& combat = *match.GetMut<PW::PlayerCombat>(own);
        combat.hp = 0;
        combat.life = sim::LifeState::Dead;
        combat.respawnTick = TickOf(match) + 4;
    }
    setup.Frames(10);
    REQUIRE(match.Get<PW::PlayerCombat>(own)->life == sim::LifeState::Alive);
    setup.Frames(120);
    CHECK_MESSAGE(match.Get<PW::ActiveItem>(own)->slot == 1U, "[ws-client-select-once] after the respawn the Nailer stays in hand");
}

namespace {

// Nothing renders the mixer in a test: take and play out what was sent so far (5 s).
void DrainMixer(GYO::Engine::Audio::Mixer& mixer) {
    std::vector<std::int16_t> drained(2U * GYO::Engine::Audio::kSampleRate * 5U);
    mixer.Render(GYO::Engine::Base::Span<std::int16_t>(drained.data(), drained.size()), GYO::Engine::Time::MonotonicClock::now());
}

// Where in its clip each play sent since the last render starts: one frame is rendered, which takes them; a play whose
// time has passed starts at once (late) and has mixed this one frame, one not yet due waits (the schedule delay) where it
// will start. A playhead counts from the clip's first frame. The plays are found by their handles: the submitter's index
// plus one in the top 7 bits and its sequence below (Mixer.hpp, SoundHandle), as the Client keeps none.
std::vector<std::uint32_t> PlayStarts(GYO::Engine::Audio::Mixer& mixer) {
    namespace AU = GYO::Engine::Audio;
    std::vector<std::int16_t> one(2U);
    mixer.Render(GYO::Engine::Base::Span<std::int16_t>(one.data(), one.size()), GYO::Engine::Time::MonotonicClock::now());
    std::vector<std::uint32_t> starts;
    const std::uint64_t submitted = mixer.Stats().submitted;
    for (std::uint64_t submitter = 1; submitter <= 64; ++submitter) {
        for (std::uint64_t sequence = 1; sequence <= submitted; ++sequence) {
            const AU::Playhead head = mixer.PlayheadOf(AU::SoundHandle{(submitter << 57) | sequence});
            if (head.status == AU::Playhead::Status::Scheduled) starts.push_back(head.clipFrame);
            if (head.status == AU::Playhead::Status::Playing) starts.push_back(head.clipFrame - 1U);
        }
    }
    return starts;
}

} // namespace

// v8-arch-gyo2-shot-sound-sync-offset: a shot's sound starts at the shot from its sync point on -- the play skips the
// frames of its clip before it (PlayRequest::clipOffset), seen at the Client's mixer as where the play starts.
TEST_CASE("client: a shot's sound is played from its sync point on") {
    constexpr float kSync = 0.1F; // within the shipped gun_shoot clip (0.32 s)
    setupPresentation = [](PC::PresentationContent& presentation) {
        for (PC::ViewmodelDefinition& viewmodel : presentation.viewmodels) {
            if (viewmodel.shotSound) viewmodel.shotSound->syncSeconds = kSync;
        }
    };
    Setup setup;
    setupPresentation = nullptr;
    setup.Shown();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    K::World& match = GameWorld(*setup.match);
    setup.Frames(120);
    REQUIRE(PW::WieldedOf(setup.Sim(), own)->weapon == 0U); // the Nailer
    auto* mixer = setup.client->Buffer().Find<GYO::Engine::Audio::Mixer>();
    REQUIRE(mixer != nullptr);
    namespace AU = GYO::Engine::Audio;
    DrainMixer(*mixer);
    const std::uint32_t shots = match.Get<PW::PlayerCombat>(own)->shots;
    I::MouseButtonInput click;
    click.button = I::MouseButton::Left;
    click.position = {640.0F, 360.0F};
    for (const I::ButtonState state : {I::ButtonState::Pressed, I::ButtonState::Released}) {
        click.state = state;
        setup.Next().buttons.push_back(click);
        setup.Frame();
    }
    setup.Frames(30);
    REQUIRE(match.Get<PW::PlayerCombat>(own)->shots == shots + 1);
    const std::vector<std::uint32_t> starts = PlayStarts(*mixer);
    const std::uint32_t expected = static_cast<std::uint32_t>(std::lround(kSync * AU::kSampleRate));
    const bool fromSync = std::find(starts.begin(), starts.end(), expected) != starts.end();
    CAPTURE(starts.size());
    CHECK_MESSAGE(fromSync, "[pvp-shot-sound-sync] a play starts " << expected << " frames into its clip");
}

// v8-arch-gyo2-unarmed-punch-review-fixes: a reload's sound is aligned as a shot's -- its sync point at its event; a
// play that starts after its sync before the event (here the reload begins at its event, 0.2 s after that time) starts
// that far into its clip, not from its start.
TEST_CASE("client: a reload's sound that starts after its time starts that far into its clip") {
    constexpr float kSync = 0.2F; // within the shipped reload clip
    setupPresentation = [](PC::PresentationContent& presentation) {
        for (PC::ViewmodelDefinition& viewmodel : presentation.viewmodels) {
            if (viewmodel.reloadSound.clip.empty()) continue;
            viewmodel.magazineInSeconds = 0.0F; // the event at the reload's start
            viewmodel.reloadSound.syncSeconds = kSync;
        }
    };
    Setup setup;
    setupPresentation = nullptr;
    setup.Shown();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    K::World& match = GameWorld(*setup.match);
    setup.Frames(120);
    REQUIRE(PW::WieldedOf(setup.Sim(), own)->weapon == 0U); // the Nailer
    const K::EntityId nailer = PW::HeldWeapon(match, own);
    REQUIRE(nailer != 0);
    // One round out (and nails carried), so R reloads.
    REQUIRE(match.Get<PW::Magazine>(nailer)->rounds > 0U);
    match.GetMut<PW::Magazine>(nailer)->rounds -= 1;
    REQUIRE(PW::CarriedRounds(match, own, PW::WieldedOf(match, own)->rules.magazine->caliber) > 0U);
    setup.Frames(10);
    auto* mixer = setup.client->Buffer().Find<GYO::Engine::Audio::Mixer>();
    REQUIRE(mixer != nullptr);
    namespace AU = GYO::Engine::Audio;
    DrainMixer(*mixer);
    setup.Press(I::KeyCode::R);
    setup.Next().keys.push_back(Key(I::KeyCode::R, I::ButtonState::Released));
    setup.Frames(10);
    REQUIRE_MESSAGE(match.Get<PW::WeaponTiming>(nailer)->reloadEndTick != 0U, "the reload began");
    // The frame that first shows the reload is at or after its start: the play starts at least the sync into its clip
    // (less a step's rounding of the reload's start), not at its first frame.
    const std::vector<std::uint32_t> starts = PlayStarts(*mixer);
    const auto lowest = static_cast<std::uint32_t>(std::lround((kSync - 0.05F) * AU::kSampleRate));
    const auto highest = static_cast<std::uint32_t>(std::lround((kSync + 1.0F) * AU::kSampleRate));
    const bool intoClip = std::any_of(starts.begin(), starts.end(), [&](const std::uint32_t at) { return at >= lowest && at <= highest; });
    CAPTURE(starts.size());
    for (const std::uint32_t at : starts) CAPTURE(at);
    CHECK_MESSAGE(intoClip, "[pvp-reload-sound-late] a play starts between " << lowest << " and " << highest << " frames into its clip");
}

// A shot sounds its weapon's shot sound (unarmed-punch declaration 4.8): the fists have none, so a punch, the own or
// another player's, is silent; the other player's Nailer is heard.
TEST_CASE("client: a punch is silent, the own and the other player's; the other player's Nailer shot is heard") {
    Setup setup;
    setup.Shown();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    K::World& match = GameWorld(*setup.match);
    const K::EntityId rival = PlayerOf(match, 2);
    REQUIRE(rival != 0);
    // Both empty-handed at the Match: the fists.
    *match.GetMut<PW::ActiveItem>(own) = PW::ActiveItem::Holding(0);
    *match.GetMut<PW::ActiveItem>(rival) = PW::ActiveItem::Holding(0);
    setup.Frames(120);
    REQUIRE(PW::WieldedOf(setup.Sim(), own)->weapon == 2U);
    // The own punch.
    const std::uint32_t shots = match.Get<PW::PlayerCombat>(own)->shots;
    const std::uint64_t ownBefore = SoundsSubmitted(*setup.client);
    I::MouseButtonInput click;
    click.button = I::MouseButton::Left;
    click.position = {640.0F, 360.0F};
    for (const I::ButtonState state : {I::ButtonState::Pressed, I::ButtonState::Released}) {
        click.state = state;
        setup.Next().buttons.push_back(click);
        setup.Frame();
    }
    setup.Frames(30);
    REQUIRE(match.Get<PW::PlayerCombat>(own)->shots == shots + 1);
    CHECK_MESSAGE(SoundsSubmitted(*setup.client) == ownBefore, "[pvp-punch-silent] the own punch: " << SoundsSubmitted(*setup.client) - ownBefore);
    // The other player punches over a second (two punches on its cooldown).
    PW::PlayerInput fire;
    fire.present = 1;
    fire.yaw = match.Get<PW::PlayerBody>(rival)->yaw;
    fire.Press(PW::kPressFire, true);
    const std::uint32_t rivalShots = match.Get<PW::PlayerCombat>(rival)->shots;
    const std::uint64_t remoteBefore = SoundsSubmitted(*setup.client);
    setup.otherInput = fire;
    setup.Frames(60);
    setup.otherInput.reset();
    setup.Frames(30);
    REQUIRE(match.Get<PW::PlayerCombat>(rival)->shots > rivalShots);
    CHECK_MESSAGE(SoundsSubmitted(*setup.client) == remoteBefore,
                  "[pvp-remote-punch-silent] the other player's punches: " << SoundsSubmitted(*setup.client) - remoteBefore);
    // Its Nailer in hand again: its shots are heard.
    *match.GetMut<PW::ActiveItem>(rival) = PW::ActiveItem::Holding(1);
    setup.Frames(60);
    const std::uint64_t nailerBefore = SoundsSubmitted(*setup.client);
    const std::uint32_t nailerShots = match.Get<PW::PlayerCombat>(rival)->shots;
    setup.otherInput = fire;
    setup.Frames(20);
    setup.otherInput.reset();
    setup.Frames(30);
    REQUIRE(match.Get<PW::PlayerCombat>(rival)->shots > nailerShots);
    CHECK_MESSAGE(SoundsSubmitted(*setup.client) > nailerBefore, "[pvp-remote-shot-heard] the other player's Nailer");
}

// F held (unarmed-punch declaration 4.9.1): held to controls.json's seconds the Match holsters (the default weapon in
// hand), and the Client hears the holster and the draw; held shorter, nothing.
TEST_CASE("client: F held to its seconds holsters the Nailer at the Match, heard as a holster and a draw; F held shorter does nothing") {
    Setup setup;
    setup.Shown();
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    K::World& match = GameWorld(*setup.match);
    REQUIRE(*match.Get<PW::ActiveItem>(own) == PW::ActiveItem::Holding(1));
    setup.Frames(30);
    const double hold = setup.presentation->controls.holsterHoldSeconds;
    const int frames = static_cast<int>(std::ceil(hold * 60.0));
    // Held for half its seconds: nothing.
    setup.Next().keys.push_back(Key(I::KeyCode::F, I::ButtonState::Pressed));
    setup.Frames(frames / 2);
    setup.Next().keys.push_back(Key(I::KeyCode::F, I::ButtonState::Released));
    setup.Frames(60);
    CHECK_MESSAGE(*match.Get<PW::ActiveItem>(own) == PW::ActiveItem::Holding(1), "[ws-client-holster-short] held shorter: no change");
    // Held past its seconds: the holster, heard once as a holster and once as a draw.
    const std::uint64_t soundsBefore = SoundsSubmitted(*setup.client);
    setup.Next().keys.push_back(Key(I::KeyCode::F, I::ButtonState::Pressed));
    setup.Frames(frames + 10);
    setup.Next().keys.push_back(Key(I::KeyCode::F, I::ButtonState::Released));
    setup.Frames(90);
    CHECK_MESSAGE(match.Get<PW::ActiveItem>(own)->slot == 0U, "[ws-client-holster] the default weapon in hand at the Match");
    CHECK_MESSAGE(!match.Get<PW::ActiveItem>(own)->Changing(), "[ws-client-holster] the change done");
    CHECK_MESSAGE(SoundsSubmitted(*setup.client) == soundsBefore + 2,
                  "[ws-client-holster-sound] the holster and the draw: " << SoundsSubmitted(*setup.client) - soundsBefore);
}

// The safehouse (safehouse phase 1 declaration S1-g): its merchant, stash chest and gate drawn as boxes; at the gate the
// prompt says how many of the players there have set off; when all have, the leg ends: a multiplayer game goes back to
// the lobby, a single player's to its room on the same expedition, and neither touches the save (the safehouse stage
// takes nothing). The gate stands at x 16.7 to 16.9, z 6.3 to 7.7.
namespace {

std::size_t SafehouseStage() {
    const auto stage = ShippedContent()->FindStage("safehouse");
    REQUIRE(stage.has_value());
    return *stage;
}

std::string Prompt(Setup& setup) { return setup.Client().Resource<PC::FocusCard>()->action; }

// A multiplayer game on the safehouse of a content, its save as MultiSave() in directory: the own player (user 1) and
// the other (user 2) placed at the gate as the S1 case places them.
std::unique_ptr<Setup> SafehouseGame(const TempDirectory& directory, std::shared_ptr<const PW::GameContent> content) {
    WriteStart(directory, MultiSave());
    return std::make_unique<Setup>(1, 4, SafehouseArena(), std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0,
                                   std::function<void(PC::ClientStart&)>{}, nullptr, std::move(content), 0, nullptr,
                                   [stage = SafehouseStage()](PW::WorldOptions& options) {
                                       HandInMatch()(options);
                                       options.stage = stage;
                                   });
}

void TapE(Setup& setup) {
    setup.Next().keys.push_back(Key(I::KeyCode::E));
    setup.Frame();
    setup.Next().keys.push_back(Key(I::KeyCode::E, I::ButtonState::Released));
    setup.Frame();
}

// ---- The departure's cutscene (cutscene product-deploy-shot).
namespace WTL = GYO::Engine::WorldTimeline;

// The gate the safehouse's cutscene cases set off from, and where they stand to use it: a multiplayer player at its end
// looking along +Z (its view turned there: TurnTo), any player at its side looking along +X (a single player's view, or
// the other player's input); the prompt there, with the players counted when they set off together.
constexpr K::EntityId kGate = PW::SceneEntity(501);
const GYO::Engine::Math::Vec3 kAtGateEnd{16.8F, 0.0F, 5.5F};
const GYO::Engine::Math::Vec3 kAtGateSide{15.8F, 0.0F, 7.0F};
const std::string kDeployPrompt = "[E] 出発する";
std::string DeployPrompt(const int setOff, const int players) {
    return kDeployPrompt + "（" + std::to_string(setOff) + "/" + std::to_string(players) + " 人）";
}
// The other player's input: looking along +X, ready to go on or not (it has no game screen of its own: the test says).
PW::PlayerInput OtherLooking(const bool readyToGo) {
    PW::PlayerInput look;
    look.present = 1;
    look.yaw = std::numbers::pi_v<float> / 2;
    look.Hold(PW::kHoldReadyToGo, readyToGo);
    return look;
}
// ... pressing E for one step.
void OtherUsesGate(Setup& setup, const PW::PlayerInput& look) {
    PW::PlayerInput press = look;
    press.Press(PW::kPressInteract, true);
    setup.otherInput = press;
    setup.Frame();
    setup.otherInput = look;
}

// The frames the gate's cutscene lasts, read from the timeline the Client loaded with the game: the one the gate's
// DeployCutscene names in the World that plays (the Sim World, or the single player's Solo World).
int GateCutsceneFrames(Setup& setup, K::World& playing) {
    const auto* cutscene = playing.Get<PW::DeployCutscene>(kGate);
    REQUIRE_MESSAGE(cutscene != nullptr, "the gate names its cutscene");
    const auto& requests = *setup.Client().Resource<WA::AssetRequests>();
    const auto handle = requests.Load<GYO::Engine::Timeline::Timeline>(GYO::Engine::Asset::AssetId(cutscene->timeline));
    const auto* timeline = setup.Client().Resource<WA::AssetView>()->Get(handle);
    REQUIRE_MESSAGE(timeline != nullptr, "the gate's cutscene is loaded with the game");
    return FramesOf(timeline->Data().duration);
}

// A multiplayer departure (declaration 5.1 point 2, revision 3: a bound in frames, not "until ready"): the gate's
// cutscene played whole (GateCutsceneFrames), what comes next loading after it, and a margin for the departure to be
// seen, the readiness to reach the Match, its settling and the screen's change. Measured with no latency
// (step5-departure-frames.txt, three runs each, the same every run): the shipped cutscene 224 frames, the game ended 233
// frames after the gate's use (together) and 231 (each), 4 frames after the Client was ready to go on; the lobby's
// document had loaded during the cutscene (asked for as it began). The margin is the 9 frames past the cutscene and 3
// more, the bound after the readiness the 4 frames and 2 more (a step each way); the loading allows half a second of
// frames for asset threads slower than the author's machine (it runs on them, in real time). A Match that waited a
// whole cutscene more (224 frames), or a readiness held back a few steps, is over the bound.
constexpr int kNextLoadFrames = 30;
constexpr int kDepartureMargin = 12;
constexpr int kAfterReadyFrames = 6;

// Whether a player's input holds the readiness to go on (world::kHoldReadyToGo): in its Client's Sim World, the input
// of the step that Client sends (the Match settles the player in the step it sees it, so its own copy goes with him).
bool ReadyInInput(K::World& world, const K::EntityId player) {
    const auto* input = world.Get<PW::PlayerInput>(player);
    return input != nullptr && input->Held(PW::kHoldReadyToGo);
}
bool ReadyToGo(K::World& client) { return client.Resource<PC::DepartureLoad>()->readyToGo; }

// A multiplayer game's departure until its game ends, at most most frames: the frames it took (-1: it did not end), of
// them those after the Client was first ready to go on (-1: it never was), and the loading screen's words the last
// frame it was ready and the game had not ended (empty: none).
struct DepartureFrames final {
    int total = -1;
    int afterReady = -1;
    std::string readyWords;
};
DepartureFrames UntilGameEnds(Setup& setup, const int most) {
    DepartureFrames seen;
    std::optional<int> readyAt;
    for (int frame = 1; frame <= most; ++frame) {
        setup.Frame();
        if (setup.Screen().screen != PC::Screen::MultiGame) {
            seen.total = frame;
            seen.afterReady = readyAt ? frame - *readyAt : -1;
            return seen;
        }
        if (!readyAt && ReadyToGo(setup.Client())) readyAt = frame;
        if (readyAt) seen.readyWords = setup.Binding("loading");
    }
    return seen;
}

// A cutscene of the test's own (kTestCutscene): kTestCutsceneSeconds long, its camera moving from kTestCameraFrom to
// kTestCameraTo, a sound over its second half heard at the camera; and the frames it lasts.
constexpr const char* kTestCutscene = "test.timeline.cutscene";
constexpr float kTestCutsceneSeconds = 2.0F;
constexpr int kTestCutsceneFrames = FramesOf(kTestCutsceneSeconds);
const GYO::Engine::Math::Vec3 kTestCameraFrom{10.0F, 3.0F, 2.0F};
const GYO::Engine::Math::Vec3 kTestCameraTo{11.0F, 2.5F, 3.0F};

std::string TestCutsceneText() {
    const auto vec = [](const GYO::Engine::Math::Vec3 v) {
        std::ostringstream text;
        text << "[" << v.x << ", " << v.y << ", " << v.z << "]";
        return text.str();
    };
    const std::string camera(PC::kCutsceneCameraBinding);
    std::ostringstream text;
    text << R"({"schema": "gyo.timeline", "version": 1, "duration": )" << kTestCutsceneSeconds << R"(, "wrap": "clamp", "tracks": [)"
         << R"({"kind": "transform.translation", "binding": ")" << camera << R"(", "type": "vec3", "keys": [{"t": 0.0, "value": )"
         << vec(kTestCameraFrom) << R"(, "interp": "linear"}, {"t": )" << kTestCutsceneSeconds << R"(, "value": )" << vec(kTestCameraTo) << "}]}, "
         << R"({"kind": ")" << PC::kCutsceneSoundTrack << R"(", "binding": ")" << camera
         << R"(", "segments": [{"start": 1.0, "end": 2.0, "asset": "object_fps_pvp.audio.door_open", "payload": "effects"}]}]})";
    return text.str();
}

// How a TestCutscene's content sets its players off: together or each (the departure rule); whether the scene names
// the test's cutscene (so the Client asks for it with the game's assets, else only once the player has set off); its
// timeline's text (none: TestCutsceneText).
struct TestCutsceneOptions final {
    bool together = false;
    bool sceneNamesIt = true;
    std::optional<std::string> timeline = std::nullopt;
};

// A content root with kTestCutscene in its catalog, and the shipped content with the safehouse's gate naming it.
struct TestCutscene final : TestContentRoot {
    std::shared_ptr<const PW::GameContent> game;
    explicit TestCutscene(const TestCutsceneOptions& options = {}) {
        const std::filesystem::path shipped(PVP_CONTENT_ROOT);
        Catalog(R"({"id": ")" + std::string(kTestCutscene) + R"(", "type": "timeline", "path": "timelines/test_cutscene.json"})");
        Write("timelines/test_cutscene.json", options.timeline.value_or(TestCutsceneText()));
        auto copy = std::make_shared<PW::GameContent>(*ShippedContent());
        std::string scene = FileText((shipped / "scenes" / "safehouse_team.json").string());
        const std::string named = "object_fps_pvp.timeline.safehouse_team_deploy";
        REQUIRE(scene.find(named) != std::string::npos);
        scene.replace(scene.find(named), named.size(), kTestCutscene);
        std::string error;
        auto read = PW::ParseScene(scene, copy->kinds, PW::SceneTables{{copy->weapons, copy->items}, copy->loot, copy->monsterSpawns}, error);
        REQUIRE_MESSAGE(read.has_value(), error);
        if (!options.sceneNamesIt) {
            for (PW::SceneObject& object : read->objects) object.data.timelines.clear();
        }
        copy->scenes[SafehouseArena()] = std::move(*read);
        copy->rules.teamRules[Survival()].layer.tables.departure.together = options.together;
        game = std::move(copy);
    }
};

// The player of the own departure's cutscene in the Frame World (0: none plays).
K::EntityId CutscenePlayer(K::World& world) {
    for (const K::EntityId id : world.Entities()) {
        if (world.Get<WTL::TimelinePlayer>(id) != nullptr) return id;
    }
    return 0;
}
const WTL::TimelinePlayer* PlayingCutscene(K::World& world) {
    const K::EntityId id = CutscenePlayer(world);
    return id != 0 ? world.Get<WTL::TimelinePlayer>(id) : nullptr;
}
std::optional<PC::Departure> DepartureNow(K::World& world) { return world.Resource<PC::DepartureState>()->Current(); }
bool SkipOffered(K::World& world) { return world.Resource<PC::CutsceneSkip>()->offered; }
// The entity the cutscene binds a name to (0: none).
K::EntityId Bound(K::World& world, const std::string_view name) {
    const K::EntityId id = CutscenePlayer(world);
    const auto* bindings = id != 0 ? world.Get<WTL::TimelineBindings>(id) : nullptr;
    return bindings != nullptr ? bindings->Find(name).value_or(0) : 0;
}
// The cameras on that draw the world (3D, seeing a layer): before a departure, the own player's eye's (EyeCameras).
std::vector<K::EntityId> WorldCamerasOn(K::World& world) {
    std::vector<K::EntityId> cameras;
    for (const K::EntityId id : world.Entities()) {
        const auto* camera = world.Get<GYO::Engine::Camera::Camera>(id);
        const auto* layers = world.Get<R::RenderLayers>(id);
        const bool sees = layers == nullptr || layers->mask != 0;
        if (world.Get<GYO::Engine::Camera::Camera3d>(id) != nullptr && camera != nullptr && camera->active && sees) cameras.push_back(id);
    }
    return cameras;
}
// The camera of the colour around the cutscene's picture: the 3D one drawn before the others (0: none).
K::EntityId SurroundCamera(K::World& world) {
    for (const K::EntityId id : world.Entities()) {
        const auto* camera = world.Get<GYO::Engine::Camera::Camera>(id);
        if (world.Get<GYO::Engine::Camera::Camera3d>(id) != nullptr && camera != nullptr && camera->order < 0) return id;
    }
    return 0;
}
// The cameras at the own player's eye, on or not.
std::vector<K::EntityId> EyeCameras(K::World& world) {
    std::vector<K::EntityId> cameras;
    for (const K::EntityId id : world.Entities()) {
        if (world.Get<PC::EyeCamera>(id) != nullptr) cameras.push_back(id);
    }
    return cameras;
}

// The skip's key once (pressed one frame, released the next).
void TapSkip(Setup& setup) {
    setup.Next().keys.push_back(Key(PC::kCutsceneSkipKey.key));
    setup.Frame();
    setup.Next().keys.push_back(Key(PC::kCutsceneSkipKey.key, I::ButtonState::Released));
    setup.Frame();
}

// The skip's key until the own cutscene has ended (skipped) or the game has gone, at most tries times: the frames it
// took (-1: not).
int SkipCutscene(Setup& setup, const int tries = 60) {
    for (int i = 0; i < tries; ++i) {
        const WTL::TimelinePlayer* playing = PlayingCutscene(setup.Client());
        if (playing == nullptr || playing->playhead.finished) return 2 * i;
        TapSkip(setup);
    }
    return -1;
}

// The test's asset threads kept busy until Release (or it goes): what the Client asks for meanwhile does not load. Each
// of the pool's threads takes one job that waits; the hold is there once every one has started.
struct HeldAssetThreads {
    std::shared_ptr<std::latch> entered;
    std::shared_ptr<std::latch> released = std::make_shared<std::latch>(1);
    bool held = true;
    explicit HeldAssetThreads(Setup& setup) {
        const std::size_t threads = setup.pool->ThreadCount();
        entered = std::make_shared<std::latch>(static_cast<std::ptrdiff_t>(threads));
        for (std::size_t i = 0; i < threads; ++i) {
            REQUIRE(setup.pool->Submit([entered = entered, released = released] {
                entered->count_down();
                released->wait();
            }));
        }
        entered->wait();
    }
    void Release() {
        if (!held) return;
        held = false;
        released->count_down();
    }
    ~HeldAssetThreads() { Release(); }
    HeldAssetThreads(const HeldAssetThreads&) = delete;
    HeldAssetThreads& operator=(const HeldAssetThreads&) = delete;
};

// Whether the single player's game is (still) the safehouse's leg.
bool OnSafehouse(Setup& setup) { return setup.Screen().screen == PC::Screen::SoloGame && setup.Screen().stage == "safehouse"; }

// A single player's game on the safehouse of the Setup's content, the game holding the pointer, the own player stood
// at the gate's side looking at it (along +X) and its prompt shown: the own player.
K::EntityId SoloAtGate(Setup& setup) {
    setup.Load();
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
    setup.Load();
    ChooseMap(setup, "safehouse_team");
    setup.Press(I::KeyCode::Enter);
    REQUIRE(setup.Screen().screen == PC::Screen::SoloGame);
    PlaySolo(setup);
    const K::EntityId own = PW::OwnPlayer(setup.Solo());
    REQUIRE(own != 0);
    setup.Solo().GetMut<PW::PlayerBody>(own)->feet = kAtGateSide;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == kDeployPrompt; }), "at the gate: " << Prompt(setup));
    return own;
}

} // namespace

TEST_CASE("client: safehouse: two players set off at the gate, the prompt counting them; then the game goes back to the lobby, the save as it was") {
    TempDirectory directory;
    auto setup = SafehouseGame(directory, Together(ShippedContent()));
    const std::string path = PC::SavePath(directory.Utf8());
    const std::string before = FileText(path);
    setup->Shown();
    CHECK_MESSAGE(setup->Screen().stage == "safehouse", "[pvp-safe-client] " << setup->Screen().stage);
    for (const std::uint32_t object : {301U, 401U, 501U}) {
        CAPTURE(object);
        CHECK_MESSAGE(setup->Client().Get<GYO::Engine::Render::Mesh3d>(PW::SceneEntity(object)) != nullptr,
                      "[pvp-safe-fixtures-drawn] each fixture is a box in the picture");
    }
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PW::OwnPlayer(setup->Sim());
    const K::EntityId other = PlayerOf(match, 2);
    REQUIRE((own != 0 && other != 0));
    // The own player looks along +Z (its view turned there) at the gate's end; the other along +X at its side.
    REQUIRE(TurnTo(*setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = kAtGateEnd;
    match.GetMut<PW::PlayerBody>(other)->feet = kAtGateSide;
    // The other player is the test's input, no game screen of its own: it says it is ready to go on from the start (as
    // the world cases, declaration section 8.8); the own Client says so once its cutscene is over and the lobby loaded.
    const PW::PlayerInput look = OtherLooking(true);
    setup->otherInput = look;
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return Prompt(*setup) == DeployPrompt(0, 2); }),
                    "[pvp-safe-prompt-count] at the gate, nobody set off: " << Prompt(*setup));
    // A gate the Match is not sending (net's NotReceiving at the Sim World) is not prompted.
    setup->Sim().Insert(kGate, GYO::Engine::Net::NotReceiving{});
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return Prompt(*setup).empty(); }), "[pvp-safe-prompt-receiving] not sent: no prompt");
    REQUIRE(static_cast<bool>(setup->Sim().Remove<GYO::Engine::Net::NotReceiving>(kGate)));
    REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == DeployPrompt(0, 2); }));
    TapE(*setup);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return Prompt(*setup) == DeployPrompt(1, 2); }),
                    "[pvp-safe-prompt-count] one of two: " << Prompt(*setup));
    setup->Frames(30);
    CHECK_MESSAGE(setup->Screen().screen == PC::Screen::MultiGame, "[pvp-safe-client-deploy] one of two: the game goes on");
    const int cutscene = GateCutsceneFrames(*setup, setup->Sim());
    OtherUsesGate(*setup, look);
    const DepartureFrames took = UntilGameEnds(*setup, cutscene + kNextLoadFrames + kDepartureMargin);
    REQUIRE_MESSAGE(took.total >= 0, "[pvp-safe-client-deploy] both set off: the game ends within the gate's cutscene ("
                                         << cutscene << " frames), the lobby's loading and the margin");
    CHECK_MESSAGE((took.afterReady >= 0 && took.afterReady <= kAfterReadyFrames),
                  "[pvp-depart-ready-leaves] the game ends soon after the Client is ready to go on: " << took.afterReady << " frames");
    CHECK_MESSAGE((took.readyWords.empty() || took.readyWords == "ほかのプレイヤーを待っています…"),
                  "[pvp-depart-words] together, ready: it waits for the others: " << took.readyWords);
    CHECK(setup->Screen().screen == PC::Screen::Lobby);
    setup->Frames(10);
    CHECK_MESSAGE(FileText(path) == before, "[pvp-safe-client-save] the save untouched: " << FileText(path));
}

TEST_CASE("client: safehouse: each: the player who uses the gate goes back to the lobby, the prompt without a count; the other plays on") {
    TempDirectory directory;
    auto setup = SafehouseGame(directory, ShippedContent());
    const std::string path = PC::SavePath(directory.Utf8());
    const std::string before = FileText(path);
    setup->Shown();
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PW::OwnPlayer(setup->Sim());
    const K::EntityId other = PlayerOf(match, 2);
    REQUIRE((own != 0 && other != 0));
    REQUIRE(TurnTo(*setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = kAtGateEnd;
    match.GetMut<PW::PlayerBody>(other)->feet = kAtGateSide;
    setup->otherInput = OtherLooking(false);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return Prompt(*setup) == kDeployPrompt; }),
                    "[pvp-depart-each-prompt] each: the prompt says no count: " << Prompt(*setup));
    const int cutscene = GateCutsceneFrames(*setup, setup->Sim());
    TapE(*setup);
    const DepartureFrames took = UntilGameEnds(*setup, cutscene + kNextLoadFrames + kDepartureMargin);
    REQUIRE_MESSAGE(took.total >= 0, "[pvp-depart-each-client] the one who used the gate: his game ends within the gate's cutscene ("
                                         << cutscene << " frames), the lobby's loading and the margin");
    CHECK_MESSAGE((took.afterReady >= 0 && took.afterReady <= kAfterReadyFrames),
                  "[pvp-depart-ready-leaves] his game ends soon after his Client is ready to go on: " << took.afterReady << " frames");
    CHECK_MESSAGE((took.readyWords.empty() || took.readyWords == "出発しています…"),
                  "[pvp-depart-each-words] each, ready: it waits for nobody else: " << took.readyWords);
    CHECK(setup->Screen().screen == PC::Screen::Lobby);
    setup->Frames(30);
    CHECK_MESSAGE(match.Alive(other), "[pvp-depart-each-client] the other plays on at the Match");
    CHECK_MESSAGE(PlayerOf(GameWorld(*setup->other), 2) != 0, "[pvp-depart-each-client] and at its Client");
    CHECK(!match.Resource<PW::LegEnd>()->ended);
    CHECK_MESSAGE(FileText(path) == before, "[pvp-safe-client-save] the save untouched: " << FileText(path));
}

TEST_CASE("client: safehouse: a single player sets off at the gate of an expedition's last leg: back to its room on it, the save as it was") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, EnteringSave()).has_value());
    const std::string before = FileText(path);
    auto oneLeg = std::make_shared<PW::GameContent>(*ShippedContent());
    PW::ExpeditionContent& trip = oneLeg->expeditions[*oneLeg->FindExpedition("safehouse_team")];
    trip.legs.resize(1);
    trip.afterLast = PW::AfterLast::Leave;
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, oneLeg);
    setup.Load();
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
    setup.Load();
    ChooseMap(setup, "safehouse_team");
    setup.Press(I::KeyCode::Enter);
    REQUIRE(setup.Screen().screen == PC::Screen::SoloGame);
    CHECK(setup.Screen().stage == "safehouse");
    PlaySolo(setup);
    K::World& solo = setup.Solo();
    const K::EntityId own = PW::OwnPlayer(solo);
    REQUIRE(own != 0);
    solo.GetMut<PW::PlayerBody>(own)->feet = kAtGateSide;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == kDeployPrompt; }),
                    "[pvp-depart-each-prompt] the single player's survival sets off alone: no count " << Prompt(setup));
    TapE(setup);
    // The gate's cutscene plays (cutscene product-deploy-shot U4 A): the player skips it.
    REQUIRE(FramesUntil(setup, [&] { return PlayingCutscene(setup.Client()) != nullptr; }));
    setup.Frames(30);
    static_cast<void>(SkipCutscene(setup));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen != PC::Screen::SoloGame; }, 400),
                    "[pvp-safe-client-solo-deploy] the single player set off: the game ends");
    CHECK(setup.Screen().screen == PC::Screen::SoloRoom);
    CHECK_MESSAGE(setup.Screen().status.find("出発しました") != std::string::npos, "[pvp-safe-client-solo-deploy] " << setup.Screen().status);
    setup.Load();
    CHECK_MESSAGE(setup.Binding("map") == "セーフハウス", "[pvp-safe-client-solo-deploy] the same expedition chosen: " << setup.Binding("map"));
    setup.Frames(10);
    CHECK_MESSAGE(FileText(path) == before, "[pvp-safe-client-save] the save untouched: " << FileText(path));
}

// The expedition's next leg (pvp-extraction-loop declaration 2.3): the raid, entered with the save's carried list; the save
// untouched by the departure.
TEST_CASE("client: safehouse: a single player sets off at the gate: on to the expedition's next leg, the save as it was") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, EnteringSave()).has_value());
    const std::string before = FileText(path);
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    static_cast<void>(SoloAtGate(setup));
    CHECK_MESSAGE(setup.Screen().carried.empty(), "[pvp-extract-solo-leg] the safehouse takes nothing from the save");
    TapE(setup);
    REQUIRE(FramesUntil(setup, [&] { return PlayingCutscene(setup.Client()) != nullptr; }));
    static_cast<void>(SkipCutscene(setup));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !OnSafehouse(setup); }, 400), "[pvp-extract-solo-leg] the leg ends");
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::SoloGame, "[pvp-extract-solo-leg] " << setup.Screen().status);
    CHECK_MESSAGE(setup.Screen().arena == "kiriyu_extraction_250m", "[pvp-extract-solo-leg] " << setup.Screen().arena);
    CHECK_MESSAGE(setup.Screen().stage == "raid", "[pvp-extract-solo-leg] " << setup.Screen().stage);
    CHECK_MESSAGE(setup.Screen().carried == EnteringSave().carried, "[pvp-extract-solo-leg] with what the save carries");
    CHECK_MESSAGE(FileText(path) == before, "[pvp-safe-client-save] the save untouched: " << FileText(path));
}

// The departure's cutscene (cutscene product-deploy-shot J5-J10, J20), on a timeline of the test's own: a single player
// sets off at the gate. While it plays the controls do nothing and the game waits for it; the skip's key is not taken
// before the room's document is there (U1 A), then it skips the cutscene and the game ends at once.
TEST_CASE("client: departure cutscene: a single player: the controls locked and the game kept while it plays; its skip key skips it once the room's document is there") {
    TestCutscene cutscene;
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, EnteringSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, cutscene.game);
    const K::EntityId own = SoloAtGate(setup);
    K::World& solo = setup.Solo();
    HeldAssetThreads held(setup);
    TapE(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PlayingCutscene(setup.Client()) != nullptr; }, 60), "[pvp-depart-shot-plays] the gate's cutscene plays");
    int played = 0;
    CHECK_MESSAGE(WorldCamerasOn(setup.Client()) == std::vector<K::EntityId>{Bound(setup.Client(), PC::kCutsceneCameraBinding)},
                  "[pvp-depart-eyes-off] only the cutscene's camera draws the world");
    // W held: the player does not move.
    const GYO::Engine::Math::Vec3 at = solo.Get<PW::PlayerBody>(own)->feet;
    setup.Next().keys.push_back(Key(I::KeyCode::W));
    setup.Frames(30);
    setup.Next().keys.push_back(Key(I::KeyCode::W, I::ButtonState::Released));
    setup.Frame();
    played += 31;
    CHECK_MESSAGE(GYO::Engine::Math::Length(solo.Get<PW::PlayerBody>(own)->feet - at) < 0.01F, "[pvp-depart-shot-locked] W moves nothing while it plays");
    CHECK_MESSAGE(OnSafehouse(setup), "[pvp-depart-solo-wait] the game waits for the cutscene");
    // The skip's key while the room's document cannot load: not offered, not taken.
    CHECK_MESSAGE(!SkipOffered(setup.Client()), "[pvp-depart-skip-ready] no skip offered before the document the game goes back to");
    TapSkip(setup);
    TapSkip(setup);
    played += 4;
    REQUIRE(PlayingCutscene(setup.Client()) != nullptr);
    CHECK_MESSAGE(!PlayingCutscene(setup.Client())->playhead.finished, "[pvp-depart-skip-ready] no skip before the document the game goes back to");
    CHECK(OnSafehouse(setup));
    held.Release();
    const bool offered = FramesUntil(setup, [&] { return !OnSafehouse(setup) || SkipOffered(setup.Client()); }, 60);
    CHECK_MESSAGE((OnSafehouse(setup) && !ReadyToGo(setup.Client())),
                  "[pvp-depart-ready-when] the room's document there, the cutscene playing: not ready to go on, the game goes on");
    REQUIRE_MESSAGE((offered && OnSafehouse(setup)), "[pvp-depart-skip-ready] offered once the document is there");
    const int skipping = SkipCutscene(setup);
    REQUIRE_MESSAGE(skipping >= 0, "[pvp-depart-solo-skip] the skip's key skips the cutscene once the document is there");
    played += skipping;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !OnSafehouse(setup); }, 10),
                    "[pvp-depart-solo-skip] skipped: the game ends at once");
    CHECK(setup.Screen().stage == "raid");
    CHECK_MESSAGE(played < kTestCutsceneFrames, "[pvp-depart-solo-skip] before the cutscene's end: " << played << " frames");
}

// The single player who does not skip (declaration 5.1 point 4): the game waits for the cutscene to its end (the room's
// document loaded meanwhile: ready to go on then, revision 3), then ends.
TEST_CASE("client: departure cutscene: a single player who does not skip is on the next leg once the cutscene has played") {
    TestCutscene cutscene;
    TempDirectory directory;
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), EnteringSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, cutscene.game);
    static_cast<void>(SoloAtGate(setup));
    TapE(setup);
    REQUIRE(FramesUntil(setup, [&] { return PlayingCutscene(setup.Client()) != nullptr; }, 60));
    int frames = 0;
    while (frames < 2 * kTestCutsceneFrames && OnSafehouse(setup)) {
        setup.Frame();
        ++frames;
    }
    CHECK_MESSAGE(frames >= kTestCutsceneFrames - 10, "[pvp-depart-solo-wait] not before the cutscene's end: " << frames << " frames");
    CHECK_MESSAGE(frames <= kTestCutsceneFrames + 20, "[pvp-depart-solo-end] by the cutscene's end and a little: " << frames << " frames");
    CHECK(setup.Screen().stage == "raid");
}

// Revision 3 (section 8.5): ready to go on once the cutscene is over and what comes next has loaded, neither alone. Played
// to its end with the room's document held back: the loading screen covers the game (the default bar, not back to the
// game) and the game waits; the document there, the game ends.
TEST_CASE("client: departure cutscene: a single player: played to its end, the room's document not there: the loading screen shows and the game waits") {
    TestCutscene cutscene;
    TempDirectory directory;
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), EnteringSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, cutscene.game);
    static_cast<void>(SoloAtGate(setup));
    HeldAssetThreads held(setup);
    TapE(setup);
    REQUIRE(FramesUntil(setup, [&] { return PlayingCutscene(setup.Client()) != nullptr; }, 60));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] {
                        return !OnSafehouse(setup) || DepartureNow(setup.Client()) == PC::Departure::AfterCutscene;
                    }, kTestCutsceneFrames + 20),
                    "the cutscene played to its end");
    bool covered = true;
    for (int i = 0; i < 20 && OnSafehouse(setup); ++i) {
        setup.Frame();
        covered = covered && OnSafehouse(setup) && CanvasShown(setup, "departing");
    }
    REQUIRE_MESSAGE(OnSafehouse(setup), "[pvp-depart-ready-when] the cutscene over, the room's document not there: the game waits");
    CHECK(!ReadyToGo(setup.Client()));
    CHECK_MESSAGE(covered, "[pvp-depart-progress-shown] from the cutscene's end the departure's loading screen covers the game, every frame");
    CHECK_MESSAGE(setup.Binding("loading") == "データを読み込んでいます…", "[pvp-depart-progress-shown] " << setup.Binding("loading"));
    // Set off, there is no way back: the departure's loading screen offers no 中止 (Enter, which takes the loading
    // screen's 中止, does nothing).
    setup.Press(I::KeyCode::Enter);
    setup.Frames(5);
    CHECK_MESSAGE((OnSafehouse(setup) && CanvasShown(setup, "departing")),
                  "[pvp-depart-no-abort] Enter on the departure's loading screen aborts nothing");
    held.Release();
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !OnSafehouse(setup); }, 60),
                    "[pvp-depart-ready-when] the document there: ready, the game ends");
    CHECK(setup.Screen().stage == "raid");
}

// A cutscene whose timeline does not load (J16): the departure goes on as without one, told once (a warning with the
// timeline's id and why it failed): nothing plays, the cameras at the eye stay, the single player's game ends once what
// comes next has loaded.
namespace {

std::mutex departureToldLock;
std::vector<std::string> departureTold;
void KeepDepartureTold(const GYO::Engine::Base::LogMessage& message) noexcept {
    try {
        if (message.level != GYO::Engine::Base::LogLevel::Warning || message.text.find(kTestCutscene) == std::string_view::npos) return;
        const std::lock_guard<std::mutex> lock(departureToldLock);
        departureTold.emplace_back(message.text);
    } catch (...) {
    }
}

} // namespace

TEST_CASE("client: departure cutscene: its timeline failed to load: told once, none plays and the game ends as without one") {
    {
        const std::lock_guard<std::mutex> lock(departureToldLock);
        departureTold.clear();
    }
    const GYO::Engine::Base::LogHandler previous = GYO::Engine::Base::SetLogHandler(&KeepDepartureTold);
    struct Restore {
        GYO::Engine::Base::LogHandler handler;
        ~Restore() { GYO::Engine::Base::SetLogHandler(handler); }
    } restore{previous};
    TestCutscene cutscene({.timeline = "not a timeline"});
    TempDirectory directory;
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), EnteringSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, cutscene.game);
    static_cast<void>(SoloAtGate(setup));
    const std::vector<K::EntityId> eyes = WorldCamerasOn(setup.Client());
    REQUIRE(!eyes.empty());
    CHECK(eyes == EyeCameras(setup.Client()));
    // The room's document held back: without a cutscene the game waits for it as with one (revision 3, section 8.5).
    HeldAssetThreads held(setup);
    TapE(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return DepartureNow(setup.Client()) == PC::Departure::NoCutscene; }, 60),
                    "[pvp-depart-failed-without] set off: without a cutscene");
    CHECK(PlayingCutscene(setup.Client()) == nullptr);
    CHECK_MESSAGE(WorldCamerasOn(setup.Client()) == eyes, "[pvp-depart-failed-without] the cameras at the eye stay on");
    setup.Frames(30);
    CHECK_MESSAGE(OnSafehouse(setup), "[pvp-depart-without-waits-load] no cutscene, the room's document not there: the game waits");
    CHECK_MESSAGE(CanvasShown(setup, "departing"), "[pvp-depart-without-waits-load] the departure's loading screen covers it");
    {
        const auto& requests = *setup.Client().Resource<WA::AssetRequests>();
        const auto timeline = requests.Load<GYO::Engine::Timeline::Timeline>(GYO::Engine::Asset::AssetId(kTestCutscene));
        const auto* failure = setup.Client().Resource<WA::AssetView>()->Failure(timeline);
        REQUIRE(failure != nullptr);
        const std::lock_guard<std::mutex> lock(departureToldLock);
        REQUIRE_MESSAGE(departureTold.size() == 1U, "[pvp-depart-failed-told] told once: " << departureTold.size() << " lines");
        CHECK_MESSAGE(departureTold.front().find(GYO::Engine::Asset::ToString(failure->code)) != std::string::npos,
                      "[pvp-depart-failed-told] with why it failed: " << departureTold.front());
    }
    held.Release();
    CHECK_MESSAGE(FramesUntil(setup, [&] { return !OnSafehouse(setup); }, 60), "[pvp-depart-failed-without] the leg ends");
}

TEST_CASE("client: departure cutscene: a single player's settings, opened from the pause while it plays, stop it as the pause does") {
    TestCutscene cutscene;
    TempDirectory directory;
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), EnteringSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, cutscene.game);
    static_cast<void>(SoloAtGate(setup));
    HeldAssetThreads held(setup);
    TapE(setup);
    REQUIRE(FramesUntil(setup, [&] { return PlayingCutscene(setup.Client()) != nullptr; }, 60));
    Tap(setup, I::KeyCode::Escape);
    OpenPauseSettings(setup);
    REQUIRE(PlayingCutscene(setup.Client()) != nullptr);
    const float at = PlayingCutscene(setup.Client())->playhead.time;
    setup.Frames(10);
    REQUIRE(PlayingCutscene(setup.Client()) != nullptr);
    CHECK_MESSAGE(PlayingCutscene(setup.Client())->playhead.time == at, "[pvp-settings-stops-cutscene] " << PlayingCutscene(setup.Client())->playhead.time);
    held.Release();
}

// The shipped gate's cutscene (cutscene product-deploy-shot item 1 of the review): the gate stands on its floor (its y
// the gate's) and only slides along +Z while it plays.
TEST_CASE("client: departure cutscene: the shipped gate slides along +Z on its floor while its cutscene plays") {
    TempDirectory directory;
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), EnteringSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    static_cast<void>(SoloAtGate(setup));
    REQUIRE(setup.Solo().Get<PW::DeployGate>(kGate) != nullptr);
    const GYO::Engine::Math::Vec3 stands = setup.Solo().Get<PW::DeployGate>(kGate)->shape.at;
    const int frames = GateCutsceneFrames(setup, setup.Solo());
    TapE(setup);
    REQUIRE(FramesUntil(setup, [&] { return PlayingCutscene(setup.Client()) != nullptr; }, 60));
    REQUIRE(Bound(setup.Client(), PC::kCutsceneGateBinding) == kGate);
    float last = stands.z;
    int seen = 0;
    while (seen < frames && OnSafehouse(setup)) {
        const auto* placed = setup.Client().Get<T::Transform>(kGate);
        REQUIRE(placed != nullptr);
        CHECK_MESSAGE(placed->translation.y == doctest::Approx(stands.y), "[pvp-depart-gate-floor] on its floor: " << placed->translation.y);
        CHECK_MESSAGE(placed->translation.x == doctest::Approx(stands.x), "[pvp-depart-gate-floor] not across: " << placed->translation.x);
        CHECK_MESSAGE(placed->translation.z >= last - 1e-4F, "[pvp-depart-gate-floor] along +Z only: " << placed->translation.z << " after " << last);
        last = placed->translation.z;
        setup.Frame();
        ++seen;
    }
    CHECK_MESSAGE(last > stands.z + 0.5F, "[pvp-depart-gate-floor] it slid: " << last);
}

// The departure's cutscene (cutscene product-deploy-shot J2, J5, J7, J8, J20), multiplayer with a latency (eight frames
// each way), on a timeline of the test's own: its timeline and sound are there when the game shows; seen after the
// latency it still plays from its start (revision 3, V2 A); the own body is drawn and only the cutscene's camera is on;
// the skip's key is not taken before the lobby's document is there; the readiness to go on is not sent while it plays; skipped,
// the skip is no longer offered, the readiness is sent and the camera stays at the cutscene's end until the Match
// settles the player.
TEST_CASE("client: departure cutscene: multiplayer: seen late it plays from its start; skipped, ready to go on, its camera stays at its end until the game ends") {
    TestCutscene cutscene;
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = std::make_unique<Setup>(1, 4, SafehouseArena(), std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 8,
                                         std::function<void(PC::ClientStart&)>{}, nullptr, cutscene.game, 0, nullptr,
                                         [stage = SafehouseStage()](PW::WorldOptions& options) {
                                             HandInMatch()(options);
                                             options.stage = stage;
                                         });
    setup->Shown();
    {
        const auto& requests = *setup->Client().Resource<WA::AssetRequests>();
        const auto& assets = *setup->Client().Resource<WA::AssetView>();
        const auto timeline = requests.Load<GYO::Engine::Timeline::Timeline>(GYO::Engine::Asset::AssetId(kTestCutscene));
        const auto clip = requests.Load<GYO::Engine::Audio::Clip>(GYO::Engine::Asset::AssetId("object_fps_pvp.audio.door_open"));
        CHECK_MESSAGE(assets.Get(timeline) != nullptr, "[pvp-depart-shot-loaded] the cutscene's timeline is there when the game shows");
        CHECK_MESSAGE(assets.Get(clip) != nullptr, "[pvp-depart-shot-loaded] and the sound its segment plays");
    }
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PW::OwnPlayer(setup->Sim());
    REQUIRE(own != 0);
    // Looking along +X at the gate's side.
    REQUIRE(TurnTo(*setup, match, own, std::numbers::pi_v<float> / 2));
    match.GetMut<PW::PlayerBody>(own)->feet = kAtGateSide;
    REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == kDeployPrompt; }));
    const std::vector<K::EntityId> eyes = EyeCameras(setup->Client());
    REQUIRE(!eyes.empty());
    REQUIRE(WorldCamerasOn(setup->Client()) == eyes);
    const K::EntityId surround = SurroundCamera(setup->Client());
    REQUIRE(surround != 0);
    CHECK_MESSAGE(!setup->Client().Get<GYO::Engine::Camera::Camera>(surround)->active, "[pvp-depart-surround-off] nothing but the game before the cutscene");
    HeldAssetThreads held(*setup);
    TapE(*setup);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return PlayingCutscene(setup->Client()) != nullptr; }, 120), "[pvp-depart-shot-plays] the gate's cutscene plays");
    const PC::ClientView& view = *setup->Client().Resource<PC::ClientView>();
    REQUIRE((view.departure.has_value() && view.synced && view.stepNanoseconds != 0));
    const double step = static_cast<double>(view.stepNanoseconds) / 1e9;
    CHECK_MESSAGE(PlayingCutscene(setup->Client())->playhead.time <= 2 * step,
                  "[pvp-depart-late-from-start] seen after the latency, it plays from its start: " << PlayingCutscene(setup->Client())->playhead.time);
    const K::EntityId camera = Bound(setup->Client(), PC::kCutsceneCameraBinding);
    REQUIRE(camera != 0);
    CHECK_MESSAGE(WorldCamerasOn(setup->Client()) == std::vector<K::EntityId>{camera},
                  "[pvp-depart-eyes-off] only the cutscene's camera draws the world, the cameras at the eye off");
    // Around its letterboxed picture: the same colour, by a camera over the whole window which sees nothing.
    CHECK_MESSAGE(setup->Client().Get<GYO::Engine::Camera::Camera>(surround)->active, "[pvp-depart-surround-on]");
    const auto* around = setup->Client().Get<R::ClearColorConfig>(surround);
    const auto* behind = setup->Client().Get<R::ClearColorConfig>(camera);
    REQUIRE((around != nullptr && behind != nullptr));
    CHECK_MESSAGE((around->mode == R::ClearColorConfig::Mode::Custom && around->mode == behind->mode && around->color == behind->color),
                  "[pvp-depart-surround-colour] the picture's own");
    CHECK_MESSAGE((setup->Client().Get<R::RenderLayers>(surround)->mask == 0 && setup->Client().Get<GYO::Engine::Camera::Letterbox>(surround) == nullptr),
                  "[pvp-depart-surround-whole] no layer, no letterbox");
    const K::EntityId shown = PlayerOf(setup->Client(), 1);
    REQUIRE(shown != 0);
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return BodiesAt(setup->Client(), setup->Client().Get<PW::PlayerBody>(shown)->feet) > 0; }, 30),
                  "[pvp-depart-own-body] the own body is drawn while the cutscene plays");
    // The skip's key while the lobby's document cannot load: not taken.
    TapSkip(*setup);
    TapSkip(*setup);
    CHECK_MESSAGE(!PlayingCutscene(setup->Client())->playhead.finished, "[pvp-depart-skip-ready] no skip before the document the game goes back to");
    CHECK_MESSAGE(!ReadyInInput(setup->Sim(), own), "[pvp-depart-ready-sent] not ready while it plays and the lobby's document is not there");
    held.Release();
    REQUIRE(FramesUntil(*setup, [&] { return SkipOffered(setup->Client()); }, 60));
    setup->Frames(20);
    CHECK_MESSAGE(!ReadyInInput(setup->Sim(), own), "[pvp-depart-ready-sent] the lobby's document there, the cutscene playing: not ready");
    REQUIRE_MESSAGE(SkipCutscene(*setup) >= 0, "the skip's key skips the cutscene once the lobby's document is there");
    REQUIRE_MESSAGE(setup->Screen().screen == PC::Screen::MultiGame, "the Match has not settled the player: its readiness comes after the latency");
    setup->Frames(5);
    CHECK_MESSAGE(!SkipOffered(setup->Client()), "[pvp-depart-skip-closed] at its end the skip is no longer offered");
    CHECK(DepartureNow(setup->Client()) == PC::Departure::AfterCutscene);
    const auto* placed = setup->Client().Get<T::Transform>(camera);
    REQUIRE(placed != nullptr);
    CHECK_MESSAGE(GYO::Engine::Math::Length(placed->translation - kTestCameraTo) < 0.01F,
                  "[pvp-depart-shot-camera] skipped: the cutscene's camera stays at its end, nothing else places it");
    CHECK_MESSAGE(WorldCamerasOn(setup->Client()) == std::vector<K::EntityId>{camera}, "[pvp-depart-shot-camera] and stays on");
    bool sent = false;
    const bool ended = FramesUntil(*setup, [&] {
        sent = sent || ReadyInInput(setup->Sim(), own);
        return setup->Screen().screen != PC::Screen::MultiGame;
    }, kTestCutsceneFrames + 100);
    CHECK_MESSAGE(sent, "[pvp-depart-ready-sent] skipped with the lobby's document there: ready, sent in the input");
    REQUIRE_MESSAGE(ended, "the Match settles the player once his readiness reaches it: the game ends");
    CHECK(setup->Screen().screen == PC::Screen::Lobby);
}

// The skip is offered only once the document of the screen the game goes back to is there with all it depends on
// (U1 A): the lobby's document read but its font not (a font of the test's that does not load), it is not.
TEST_CASE("client: departure cutscene: the skip is not offered while what the lobby's document depends on is not there") {
    TestCutscene cutscene;
    cutscene.Catalog(R"({"id": "test.font.broken", "type": "font", "path": "fonts/test_broken.ttf"})");
    cutscene.Write("fonts/test_broken.ttf", "not a font");
    std::string lobby = FileText((cutscene.root.path / "ui" / "pvp_lobby.json").string());
    const std::string font = "\"ui\": \"object_fps_pvp.font.ui\"";
    REQUIRE(lobby.find(font) != std::string::npos);
    lobby.replace(lobby.find(font), font.size(), "\"ui\": \"test.font.broken\"");
    cutscene.Write("ui/pvp_lobby.json", lobby);
    TempDirectory directory;
    auto setup = SafehouseGame(directory, cutscene.game);
    setup->Shown();
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PW::OwnPlayer(setup->Sim());
    REQUIRE(own != 0);
    REQUIRE(TurnTo(*setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = kAtGateEnd;
    REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == kDeployPrompt; }));
    TapE(*setup);
    REQUIRE(FramesUntil(*setup, [&] { return PlayingCutscene(setup->Client()) != nullptr; }, 120));
    const auto& requests = *setup->Client().Resource<WA::AssetRequests>();
    const auto& assets = *setup->Client().Resource<WA::AssetView>();
    const auto document = requests.Load<GYO::Engine::Ui::UiAsset>(GYO::Engine::Asset::AssetId("object_fps_pvp.ui.lobby"));
    bool documentThere = false;
    bool offered = false;
    while (setup->Screen().screen == PC::Screen::MultiGame && PlayingCutscene(setup->Client()) != nullptr &&
           !PlayingCutscene(setup->Client())->playhead.finished) {
        const WA::AssetReadiness ready = assets.Ready(std::vector<WA::UntypedHandle>{document});
        documentThere = documentThere || (ready.allFinished && ready.dependenciesFinished && !ready.complete);
        offered = offered || SkipOffered(setup->Client());
        setup->Frame();
    }
    REQUIRE_MESSAGE(documentThere, "the lobby's document finished loading, a font it depends on failed");
    CHECK_MESSAGE(!offered, "[pvp-depart-skip-complete] the skip is not offered while what it depends on is not there");
}

// A timeline that finishes loading after the departure has come (a Client whose scene's timelines were not asked for
// beforehand, its asset threads busy as it sets off): it waits for it, then plays it from its start (J16 is only a
// timeline that failed; revision 3, V2 A).
TEST_CASE("client: departure cutscene: its timeline loading late: it waits, then plays from its start") {
    TestCutscene cutscene({.sceneNamesIt = false});
    TempDirectory directory;
    auto setup = SafehouseGame(directory, cutscene.game);
    setup->Shown();
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PW::OwnPlayer(setup->Sim());
    REQUIRE(own != 0);
    REQUIRE(TurnTo(*setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = kAtGateEnd;
    REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == kDeployPrompt; }));
    HeldAssetThreads held(*setup);
    TapE(*setup);
    REQUIRE(FramesUntil(*setup, [&] { return DepartureNow(setup->Client()) != PC::Departure::Staying; }, 60));
    setup->Frames(30);
    CHECK_MESSAGE(DepartureNow(setup->Client()) == PC::Departure::Starting, "[pvp-depart-late-waits] set off, its timeline not there: it waits");
    CHECK(PlayingCutscene(setup->Client()) == nullptr);
    held.Release();
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return PlayingCutscene(setup->Client()) != nullptr; }, 60), "[pvp-depart-late-waits] then it plays");
    const PC::ClientView& view = *setup->Client().Resource<PC::ClientView>();
    REQUIRE((view.departure.has_value() && view.stepNanoseconds != 0));
    const double step = static_cast<double>(view.stepNanoseconds) / 1e9;
    CHECK_MESSAGE(PlayingCutscene(setup->Client())->playhead.time <= 2 * step,
                  "[pvp-depart-late-from-start] come late, it plays from its start: " << PlayingCutscene(setup->Client())->playhead.time);
}

// A departure seen before the game shows (a Client that comes back to a game where its player has set off): the cutscene
// waits for the game, loaded and started, then plays from its start (revision 3, V2 A). The Match expects a third user
// who does not come: loaded, the game waits for the start; the own player's record is put meanwhile, then the Match
// starts.
TEST_CASE("client: departure cutscene: set off before the game shows: it waits for the game, then plays from its start") {
    TestCutscene cutscene;
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = std::make_unique<Setup>(1, 4, SafehouseArena(), std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{1, 2, 3}, 0,
                                         std::function<void(PC::ClientStart&)>{}, nullptr, cutscene.game, 0, nullptr,
                                         [stage = SafehouseStage()](PW::WorldOptions& options) {
                                             HandInMatch()(options);
                                             options.stage = stage;
                                         });
    setup->Loaded();
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).ready; }));
    REQUIRE(!PC::StatusOf(setup->Client()).started);
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PlayerOf(match, 1);
    REQUIRE(own != 0);
    match.Insert(own, PW::DepartureRecord{kGate});
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return DepartureNow(setup->Client()) != PC::Departure::Staying; }, 60),
                    "the departure is seen while the game waits for its start");
    setup->Frames(30);
    CHECK_MESSAGE(DepartureNow(setup->Client()) == PC::Departure::Starting,
                  "[pvp-depart-waits-game] its timeline there, the game not started: the cutscene waits");
    CHECK(PlayingCutscene(setup->Client()) == nullptr);
    CHECK(!PC::StatusOf(setup->Client()).started);
    // The Match expects the own user only (the test's other Client has no screen: it never says it is ready).
    match.ResourceMut<PW::MatchStart>()->expect = {1};
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return PlayingCutscene(setup->Client()) != nullptr; }, 120),
                    "[pvp-depart-waits-game] the game started: the cutscene plays");
    CHECK(PC::StatusOf(setup->Client()).started);
    const double step = static_cast<double>(setup->Client().Resource<PC::ClientView>()->stepNanoseconds) / 1e9;
    CHECK_MESSAGE(PlayingCutscene(setup->Client())->playhead.time <= 2 * step,
                  "[pvp-depart-waits-game] from its start: " << PlayingCutscene(setup->Client())->playhead.time);
}

// The readiness to go on is not the player's controls (revision 3, section 8.8): the Frame World held (its controls
// stale), the Sim World still says it, and the Match settles the player when the other gets ready meanwhile. Together:
// the own Client ready, the other not; the Sim World lent and run alone past the stale limit; then the other ready.
TEST_CASE("client: departure cutscene: together: ready to go on, the controls gone stale: still said, settled once the other is ready") {
    TestCutscene cutscene({.together = true});
    TempDirectory directory;
    auto setup = SafehouseGame(directory, cutscene.game);
    setup->Shown();
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PW::OwnPlayer(setup->Sim());
    const K::EntityId other = PlayerOf(match, 2);
    REQUIRE((own != 0 && other != 0));
    REQUIRE(TurnTo(*setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = kAtGateEnd;
    match.GetMut<PW::PlayerBody>(other)->feet = kAtGateSide;
    const PW::PlayerInput look = OtherLooking(false);
    setup->otherInput = look;
    REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == DeployPrompt(0, 2); }));
    TapE(*setup);
    REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == DeployPrompt(1, 2); }));
    OtherUsesGate(*setup, look);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return ReadyInInput(setup->Sim(), own); }, kTestCutsceneFrames + kNextLoadFrames + kDepartureMargin),
                    "the cutscene played and the lobby loaded: ready to go on, said in the input");
    setup->Frames(5);
    REQUIRE_MESSAGE(setup->Screen().screen == PC::Screen::MultiGame, "the other not ready: the Match waits");
    // The Frame World held: only the Match, the Sim World and the other Client run, a step a round (the Sim World's time
    // a step a round: past the stale limit, at least 200 ms, after 13 rounds).
    O::WorldLease lease = std::move(setup->client->Lend("Sim")).value();
    const auto round = [&] {
        REQUIRE(static_cast<bool>(setup->match->RunFrame()));
        REQUIRE(static_cast<bool>(lease.RunRound()));
        if (auto* local = N::LocalInput<PW::PlayerInput>(GameWorld(*setup->other))) {
            const auto target = static_cast<std::uint32_t>(TickOf(GameWorld(*setup->other)) + 1);
            local->Set(target, *setup->otherInput, N::ViewTime{target, 0});
        }
        REQUIRE(static_cast<bool>(setup->other->RunFrame()));
        setup->first.first.Advance();
        setup->second.first.Advance();
        *setup->clock += N::NetTime(std::chrono::nanoseconds(kStep));
    };
    constexpr int kPastStale = 40;
    for (int i = 0; i < kPastStale; ++i) round();
    REQUIRE_MESSAGE(match.Alive(own), "the other not ready: the own player is not settled");
    setup->otherInput = OtherLooking(true);
    int settledAt = -1;
    for (int i = 0; i < 30 && settledAt < 0; ++i) {
        round();
        if (!match.Alive(own)) settledAt = i;
    }
    setup->client->Return(std::move(lease));
    CHECK_MESSAGE(settledAt >= 0, "[pvp-depart-ready-stale] the controls stale, the readiness still said: settled with the other");
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen != PC::Screen::MultiGame; }, 60),
                  "[pvp-depart-ready-stale] the game ends");
}

// The merchant (merchant declaration 4.1, 4.3, 10.1): looking at it the prompt says E talks; E opens its talk, whose
// 取引する opens its shop; 受け取る gives the picked offer to the save's carried list, all of it or (the merchant saying
// so) none; 戻る goes back to the talk, さようなら and Esc to the game. The merchant stands at x 13.6 to 14.4, z 3.6 to
// 4.4: a single player at x 12.6 looking along +X (the safehouse's spawn), a multiplayer one at z 2.6 looking along +Z
// (its view turned there: TurnTo), looks at it.
namespace {

const GYO::Engine::Math::Vec3 kSoloAtMerchant{12.6F, 0.0F, 4.0F};
const GYO::Engine::Math::Vec3 kMultiAtMerchant{14.0F, 0.0F, 2.6F};
const std::string kMerchantPrompt = "[E] 話しかける";

std::string Canvas(Setup& setup) {
    const auto* root = setup.Root() != 0 ? setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root()) : nullptr;
    return root != nullptr ? root->canvas : std::string();
}

// A save of the player's that carries nothing, with a stash and a record (a merchant touches neither).
PC::PlayerSave EmptyHanded() {
    PC::PlayerSave save;
    save.stash = {{"nail_ammo", 0, 5}};
    save.record = {3, 2};
    return save;
}

// The single player's game on the safehouse, the game holding the pointer.
void SoloSafehouse(Setup& setup) {
    setup.Load();
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    REQUIRE(setup.Screen().screen == PC::Screen::SoloRoom);
    setup.Load();
    ChooseMap(setup, "safehouse_team");
    setup.Press(I::KeyCode::Enter);
    REQUIRE(setup.Screen().screen == PC::Screen::SoloGame);
    PlaySolo(setup);
}

// Esc pressed and let go (pressed again, it is a new press).
void TapEscape(Setup& setup) {
    setup.Press(I::KeyCode::Escape);
    setup.Next().keys.push_back(Key(I::KeyCode::Escape, I::ButtonState::Released));
    setup.Frames(2);
}

// Presses Enter on the page's focused button once the page is shown.
void PressOn(Setup& setup, const std::string_view canvas, const int tabs = 0) {
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, canvas); }, 400), canvas << ": " << Canvas(setup));
    for (int i = 0; i < tabs; ++i) setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    setup.Frames(2);
}

} // namespace

TEST_CASE("client: merchant: a single player talks to it and takes its offer; what does not fit is not given and the save not written") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, EmptyHanded()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    SoloSafehouse(setup);
    K::World& solo = setup.Solo();
    const K::EntityId own = PW::OwnPlayer(solo);
    REQUIRE(own != 0);
    // Away from the merchant (at the gate's side) the gate's prompt; at the merchant its own.
    solo.GetMut<PW::PlayerBody>(own)->feet = kAtGateSide;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == kDeployPrompt; }), "[mc-focus-prompt] the gate's: " << Prompt(setup));
    solo.GetMut<PW::PlayerBody>(own)->feet = kSoloAtMerchant;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == kMerchantPrompt; }), "[mc-focus-prompt] " << Prompt(setup));
    // E elsewhere opens nothing: the player turned away (no prompt), E is the game's.
    solo.GetMut<PW::PlayerBody>(own)->feet = {14.0F, 0.0F, 9.0F};
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup).empty(); }), "[mc-focus-prompt] turned away: " << Prompt(setup));
    TapE(setup);
    setup.Frames(3);
    CHECK_MESSAGE(Canvas(setup).empty(), "[mc-talk-solo] E at nothing opens no page: " << Canvas(setup));
    solo.GetMut<PW::PlayerBody>(own)->feet = kSoloAtMerchant;
    REQUIRE(FramesUntil(setup, [&] { return Prompt(setup) == kMerchantPrompt; }));
    const std::string before = FileText(path);

    // E: the talk, the merchant's name and greeting; the world goes on; さようなら back to the game, its pointer.
    TapE(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "talk"); }, 400), "[mc-talk-solo] " << Canvas(setup));
    CHECK_MESSAGE(setup.Binding("speaker") == "商人", "[mc-talk-solo] " << setup.Binding("speaker"));
    CHECK_MESSAGE(setup.Binding("words") == "手ぶらか。ネイラーなら持っていけ。", "[mc-talk-solo] " << setup.Binding("words"));
    const std::uint64_t talkAt = TickOf(solo);
    setup.Frames(10);
    CHECK_MESSAGE(TickOf(solo) > talkAt, "[mc-talk-solo] the single player's game goes on at the talk");
    PressOn(setup, "talk", 1);  // さようなら
    CHECK_MESSAGE(Canvas(setup).empty(), "[mc-talk-solo] さようなら: the game " << Canvas(setup));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }), "[mc-talk-solo] the game takes the pointer");
    // E again, Esc: the game.
    TapE(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "talk"); }, 400));
    TapEscape(setup);
    CHECK_MESSAGE(Canvas(setup).empty(), "[mc-talk-solo] Esc: the game " << Canvas(setup));
    CHECK_MESSAGE(FileText(path) == before, "[mc-talk-solo] the talk writes nothing");

    // E, 取引する: the shop, the offer listed and picked; the world goes on.
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }));
    TapE(setup);
    PressOn(setup, "talk");  // 取引する
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "shop"); }, 400), "[mc-shop-solo] " << Canvas(setup));
    CHECK_MESSAGE(setup.Binding("title") == "商人", "[mc-shop-solo]");
    const std::uint64_t shopAt = TickOf(solo);
    setup.Frames(10);
    CHECK_MESSAGE(TickOf(solo) > shopAt, "[mc-shop-solo] the single player's game goes on at the shop");
    CHECK_MESSAGE(FileText(path) == before, "[mc-shop-solo] opening the shop writes nothing");
    // 受け取る: the save carries the offer; its stash and record as they were.
    PressOn(setup, "shop");
    auto given = PC::ReadSave(path);
    REQUIRE(given.has_value());
    const std::vector<PW::CarriedItem> carried{{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}, {"nail_ammo", "pocket_2", 0, 60}};
    CHECK_MESSAGE(given->carried == carried, "[mc-shop-solo] the save carries the offer");
    PC::PlayerSave rest = *given;
    rest.carried.clear();
    CHECK_MESSAGE(rest == EmptyHanded(), "[mc-shop-solo] the stash, the record and the entry as they were");
    CHECK_MESSAGE(setup.Binding("result") == "ネイラー → 武器 1、釘 ×60 → 所持品 1、釘 ×60 → 所持品 2",
                  "[mc-shop-solo] " << setup.Binding("result"));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PW::CarriedOf(solo, own) == carried && solo.Get<PW::ActiveItem>(own)->slot == 1U; }), "[pvp-wear-shop] worn, the gun in hand");
    // 受け取る again: the first weapon slot is taken, the second one goes in the other. Once more: no room for all of it, nothing is
    // given, the merchant says so; the file not written (it is laid out otherwise than WriteSave lays it out: written
    // again, it would change).
    setup.Press(I::KeyCode::Enter);
    setup.Next().keys.push_back(Key(I::KeyCode::Enter, I::ButtonState::Released));
    setup.Frames(2);
    CHECK_MESSAGE(setup.Binding("result") == "ネイラー → 武器 2、釘 ×60 → 所持品 3、釘 ×60 → 所持品 4", "[mc-shop-solo] " << setup.Binding("result"));
    const std::string once = FileText(path) + "\n  \n";
    {
        std::ofstream relaid(path, std::ios::binary);
        relaid << once;
    }
    REQUIRE(PC::ReadSave(path).has_value());
    setup.Press(I::KeyCode::Enter);
    setup.Frames(2);
    CHECK_MESSAGE(setup.Binding("result") == "持ちきれないな。整理してから、また来い。", "[mc-shop-solo] " << setup.Binding("result"));
    CHECK_MESSAGE(FileText(path) == once, "[mc-shop-solo] what does not fit writes nothing");
    // 戻る: the talk; Esc at the shop: the game.
    ClickAt(setup, ElementCentre(setup, "shop_back"));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "talk"); }, 400), "[mc-shop-solo] 戻る: the talk " << Canvas(setup));
    PressOn(setup, "talk");
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "shop"); }, 400));
    TapEscape(setup);
    CHECK_MESSAGE(Canvas(setup).empty(), "[mc-shop-solo] Esc: the game " << Canvas(setup));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }), "[mc-shop-solo] the game takes the pointer");
    // E at the stash chest (a fixture in focus, not a merchant; x 13.4 to 14.6, z 10.1 to 10.9, 0.8 high: looked at
    // from x 12.6, the view turned down) opens no talk.
    solo.GetMut<PW::PlayerBody>(own)->feet = {12.6F, 0.0F, 10.5F};
    setup.Next().motions.push_back(I::MouseMotion{{0.0F, 0.7F / 0.0025F}, {}});
    const auto focus = [&] { return setup.Client().Resource<PC::FocusCard>()->target; };
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return focus() == PW::SceneEntity(401); }),
                    "[mc-talk-solo] the stash chest in focus: " << (focus() ? *focus() : 0));
    TapE(setup);
    setup.Frames(3);
    CHECK_MESSAGE(Canvas(setup) != "talk", "[mc-talk-solo] E at the stash chest opens no talk: " << Canvas(setup));
}

namespace {

// The names of the offers the shop shows, in order, the picked one in brackets.
std::string OffersShown(Setup& setup) {
    const auto* bindings = setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root());
    const auto* offers = bindings != nullptr ? bindings->Find("offers") : nullptr;
    const auto* list = offers != nullptr ? std::get_if<GYO::Engine::Ui::UiList>(offers) : nullptr;
    if (list == nullptr) return "no list";
    std::string out;
    for (const auto& item : list->items) {
        const std::string& name = std::get<std::string>(item.fields.at("name"));
        out += (out.empty() ? "" : ", ") + (std::get<bool>(item.fields.at("picked")) ? "[" + name + "]" : name);
    }
    return out;
}

// The single player at the merchant, its shop open (a save that carries nothing, a stash and a record).
struct MerchantShopStage {
    TempDirectory directory;
    std::string path;
    std::unique_ptr<Setup> setup;
    explicit MerchantShopStage(std::shared_ptr<const PW::GameContent> content = ShippedContent(),
                               std::shared_ptr<const PC::MerchantContent> merchants = nullptr) {
        path = PC::SavePath(directory.Utf8());
        REQUIRE(PC::WriteSave(path, EmptyHanded()).has_value());
        setup = std::make_unique<Setup>(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0,
                                        std::function<void(PC::ClientStart&)>{}, nullptr, std::move(content));
        if (merchants) setup->content->merchants = std::move(merchants);
        SoloSafehouse(*setup);
        setup->Solo().GetMut<PW::PlayerBody>(PW::OwnPlayer(setup->Solo()))->feet = kSoloAtMerchant;
        REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == kMerchantPrompt; }));
        TapE(*setup);
        PressOn(*setup, "talk");
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return CanvasShown(*setup, "shop"); }, 400), Canvas(*setup));
    }
};

} // namespace

TEST_CASE("client: merchant: a save that does not read is not written; the shop says why") {
    MerchantShopStage stage;
    {
        std::ofstream broken(stage.path, std::ios::binary);
        broken << "{ not a save";
    }
    const std::string before = FileText(stage.path);
    PressOn(*stage.setup, "shop");
    CHECK_MESSAGE(FileText(stage.path) == before, "[mc-save-unreadable] not written");
    CHECK_MESSAGE(!stage.setup->Binding("result").empty(), "[mc-save-unreadable] the result says why");
    CHECK_MESSAGE(stage.setup->Binding("result").find("→") == std::string::npos, "[mc-save-unreadable] " << stage.setup->Binding("result"));
}

TEST_CASE("client: merchant: one the data does not have says so in its talk; its shop lists nothing and gives nothing") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, EmptyHanded()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    setup.content->merchants = std::make_shared<const PC::MerchantContent>();
    SoloSafehouse(setup);
    setup.Solo().GetMut<PW::PlayerBody>(PW::OwnPlayer(setup.Solo()))->feet = kSoloAtMerchant;
    REQUIRE(FramesUntil(setup, [&] { return Prompt(setup) == kMerchantPrompt; }));
    const std::string before = FileText(path);
    TapE(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "talk"); }, 400), "[mc-shop-unknown-merchant] " << Canvas(setup));
    CHECK_MESSAGE(setup.Binding("words").find("outfitter") != std::string::npos, "[mc-shop-unknown-merchant] " << setup.Binding("words"));
    PressOn(setup, "talk");
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "shop"); }, 400));
    CHECK_MESSAGE(OffersShown(setup).empty(), "[mc-shop-unknown-merchant] nothing listed: " << OffersShown(setup));
    ClickAt(setup, ElementCentre(setup, "offer"));
    CHECK_MESSAGE(FileText(path) == before, "[mc-shop-unknown-merchant] nothing given");
}

namespace {

// The merchant selling the offers "1" to "count", each of one more nail than the one before (from 1).
std::shared_ptr<const PC::MerchantContent> MerchantOf(const PW::GameContent& game, const int count) {
    std::string offers;
    for (int i = 1; i <= count; ++i) {
        const std::string n = std::to_string(i);
        offers += (i == 1 ? "" : ",") + (R"({"id": "o)" + n + R"(", "name": ")" + n + R"(", "items": [{"item": "nail_ammo", "count": )" + n + "}]}");
    }
    std::string error;
    auto merchant = PC::ParseMerchant(R"({"version": 1, "id": "outfitter", "name": "商人",)"
                                      R"( "greeting": {"line": "o.greeting", "text": "hello"}, "no_room": {"line": "o.no_room", "text": "no room"},)"
                                      R"( "offers": [)" + offers + "]}",
                                      PW::ItemTables{game.weapons, game.items}, error);
    REQUIRE_MESSAGE(merchant.has_value(), error);
    return std::make_shared<const PC::MerchantContent>(PC::MerchantContent{{std::move(*merchant)}});
}

// The nails the save carries, in its order ("": none).
std::string NailsCarried(const std::string& path) {
    const auto save = PC::ReadSave(path);
    REQUIRE(save.has_value());
    std::string out;
    for (const PW::CarriedItem& item : save->carried) out += (out.empty() ? "" : ", ") + std::to_string(item.count);
    return out;
}

} // namespace

TEST_CASE("client: merchant: a click on an offer picks it, and so do the arrows; 受け取る, or Enter on it, gives the picked one") {
    const auto game = ShippedContent();
    MerchantShopStage stage(game, MerchantOf(*game, 3));
    Setup& setup = *stage.setup;
    CHECK_MESSAGE(OffersShown(setup) == "[1], 2, 3", "[mc-shop-offers] the first picked: " << OffersShown(setup));
    CHECK_MESSAGE(PageBinding<bool>(setup, "many_offer_pages") == false, "[mc-shop-one-page] no other page to turn to");
    ClickAt(setup, ElementCentre(setup, "offer_row_2"));
    CHECK_MESSAGE(OffersShown(setup) == "1, 2, [3]", "[mc-shop-click] " << OffersShown(setup));
    CHECK_MESSAGE(NailsCarried(stage.path).empty(), "[mc-shop-click-only-picks] gave " << NailsCarried(stage.path));
    ClickAt(setup, ElementCentre(setup, "offer"));
    CHECK_MESSAGE(NailsCarried(stage.path) == "3", "[mc-shop-offers] 受け取る gives the picked one: " << NailsCarried(stage.path));
    ClickAt(setup, ElementCentre(setup, "offer_row_0"));
    CHECK_MESSAGE(OffersShown(setup) == "[1], 2, 3", "[mc-shop-click] " << OffersShown(setup));
    setup.Press(I::KeyCode::ArrowDown);
    CHECK_MESSAGE(OffersShown(setup) == "1, [2], 3", "[mc-shop-arrow] " << OffersShown(setup));
    setup.Press(I::KeyCode::Enter);
    setup.Frames(2);
    CHECK_MESSAGE(NailsCarried(stage.path) == "5", "[mc-shop-enter] Enter on an offer gives it, onto the 3: " << NailsCarried(stage.path));
    setup.Press(I::KeyCode::ArrowUp);
    CHECK_MESSAGE(OffersShown(setup) == "[1], 2, 3", "[mc-shop-arrow] " << OffersShown(setup));
}

TEST_CASE("client: merchant: more offers than a page's three are on the next page, whose offers are picked and given") {
    const auto game = ShippedContent();
    MerchantShopStage stage(game, MerchantOf(*game, 7));
    Setup& setup = *stage.setup;
    CHECK_MESSAGE(OffersShown(setup) == "[1], 2, 3", "[mc-shop-page] " << OffersShown(setup));
    CHECK_MESSAGE(setup.Binding("offer_pages") == "1 / 3", "[mc-shop-page] " << setup.Binding("offer_pages"));
    ClickAt(setup, ElementCentre(setup, "offer_next"));
    CHECK_MESSAGE(OffersShown(setup) == "[4], 5, 6", "[mc-shop-page-next] " << OffersShown(setup));
    CHECK_MESSAGE(setup.Binding("offer_pages") == "2 / 3", "[mc-shop-page-next] " << setup.Binding("offer_pages"));
    ClickAt(setup, ElementCentre(setup, "offer_row_1"));
    CHECK_MESSAGE(OffersShown(setup) == "4, [5], 6", "[mc-shop-page-click] " << OffersShown(setup));
    ClickAt(setup, ElementCentre(setup, "offer"));
    CHECK_MESSAGE(NailsCarried(stage.path) == "5", "[mc-shop-page-click] " << NailsCarried(stage.path));
    ClickAt(setup, ElementCentre(setup, "offer_prev"));
    CHECK_MESSAGE(OffersShown(setup) == "[1], 2, 3", "[mc-shop-page-prev] " << OffersShown(setup));
}

TEST_CASE("client: merchant: where the stage takes the carried items (written back when the game ends), the merchant gives nothing") {
    auto taking = std::make_shared<PW::GameContent>(*ShippedContent());
    for (PW::StageContent& place : taking->rules.stages) {
        if (place.id == "safehouse") place.layer.tables.entry.carried = sim::CarriedEntry::Taken;
    }
    MerchantShopStage stage(taking);
    const std::string before = FileText(stage.path);
    PressOn(*stage.setup, "shop");
    CHECK_MESSAGE(stage.setup->Binding("result") == "ここでは受け取れません", "[mc-shop-carried-stage] " << stage.setup->Binding("result"));
    CHECK_MESSAGE(FileText(stage.path) == before, "[mc-shop-carried-stage] the save not written");
}

TEST_CASE("client: merchant: in a multiplayer safehouse the shop writes the own save; the Match's player then wears it, the gun in hand") {
    TempDirectory directory;
    PC::PlayerSave start = MultiSave();
    start.carried.clear();
    WriteStart(directory, start);
    const std::string path = PC::SavePath(directory.Utf8());
    auto setup = std::make_unique<Setup>(1, 4, SafehouseArena(), std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0,
                                         std::function<void(PC::ClientStart&)>{}, nullptr, ShippedContent(), 0, nullptr,
                                         [stage = SafehouseStage()](PW::WorldOptions& options) {
                                             HandInMatch()(options);
                                             options.stage = stage;
                                         });
    setup->Shown();
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PW::OwnPlayer(setup->Sim());
    REQUIRE(own != 0);
    REQUIRE(TurnTo(*setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = kMultiAtMerchant;
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return Prompt(*setup) == kMerchantPrompt; }), "[mc-shop-multi] " << Prompt(*setup));
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    const auto held = [&] { return PW::CarriedOf(rules, match, match, match, own); };
    REQUIRE_MESSAGE(held().empty(), "[pvp-wear-shop] the save carries nothing: nor does the player");
    REQUIRE(match.Resource<PW::Departures>() != nullptr);
    const std::set<std::uint64_t> departedBefore = match.Resource<PW::Departures>()->users;
    REQUIRE(match.Get<PW::DeployState>(kGate) != nullptr);
    const PW::DeployState deployBefore = *match.Get<PW::DeployState>(kGate);
    const auto saved = PC::ReadSave(path);
    REQUIRE(saved.has_value());
    TapE(*setup);
    PressOn(*setup, "talk");
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return CanvasShown(*setup, "shop"); }, 400), "[mc-shop-multi] " << Canvas(*setup));
    PressOn(*setup, "shop");
    const auto given = PC::ReadSave(path);
    REQUIRE(given.has_value());
    const std::vector<PW::CarriedItem> carried{{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 60}, {"nail_ammo", "pocket_2", 0, 60}};
    CHECK_MESSAGE(given->carried == carried, "[mc-shop-multi] the save carries the offer");
    PC::PlayerSave rest = *given;
    rest.carried = saved->carried;
    CHECK_MESSAGE(rest == *saved, "[mc-shop-multi] the rest of the save as it was");
    setup->Frames(10);
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return held() == carried; }), "[pvp-wear-shop] the Match's player wears what the save carries");
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return match.Get<PW::ActiveItem>(own)->slot == 1U; }), "[pvp-wear-shop] the gun given in hand");
    CHECK_MESSAGE(PC::ReadSave(path).value().carried == carried, "[pvp-wear-shop] worn, and nothing written back");
    CHECK_MESSAGE(match.Resource<PW::Departures>()->users == departedBefore, "[mc-shop-multi] E at the merchant sets nobody off");
    CHECK_MESSAGE(*match.Get<PW::DeployState>(kGate) == deployBefore, "[mc-shop-multi] the gate's count as it was");
    TapEscape(*setup);
    CHECK_MESSAGE(Canvas(*setup).empty(), "[mc-shop-multi] Esc: the game " << Canvas(*setup));
    CHECK_MESSAGE(setup->Screen().screen == PC::Screen::MultiGame, "[mc-shop-multi] the game goes on");
}

// What the player of a safehouse wears (client/WornSave.hpp; pvp-safehouse-body declaration 4.4): the save's carried items,
// from when it comes in.
TEST_CASE("client: worn save: a single player comes into the safehouse with the save's items on; nothing there writes the save") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    PC::PlayerSave start = EmptyHanded();
    start.carried = {{"nailer_v2", "primary", 5, 0}, {"nail_ammo", "pocket_2", 0, 40}, {"pack_basic", "backpack", 0, 0, {{"patchwood_ak", "pack_3", 7, 0}}}};
    REQUIRE(PC::WriteSave(path, start).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    SoloSafehouse(setup);
    K::World& solo = setup.Solo();
    const K::EntityId own = PW::OwnPlayer(solo);
    REQUIRE(own != 0);
    const std::string before = FileText(path);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PW::CarriedOf(solo, own) == start.carried; }), "[pvp-wear-enter] the save's items");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return solo.Get<PW::ActiveItem>(own)->slot == 1U; }), "[pvp-wear-enter] the gun in hand");
    // Emptied behind the Client's back, as by a list the net did not take: said again.
    std::vector<K::EntityId> worn;
    for (const K::EntityId id : solo.Entities()) {
        if (solo.Get<PW::ItemIn>(id) != nullptr) worn.push_back(id);
    }
    REQUIRE(worn.size() == 4);
    for (const K::EntityId id : worn) solo.Despawn(id);
    REQUIRE(PW::CarriedOf(solo, own).empty());
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PW::CarriedOf(solo, own) == start.carried; }, 200), "[pvp-wear-resend] worn again");
    CHECK_MESSAGE(FileText(path) == before, "[pvp-wear-no-write] the save as it was");
}

TEST_CASE("client: worn save: an item the game does not know stays in the save, the others are worn") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    PC::PlayerSave start = EmptyHanded();
    start.carried = {{"railgun", "primary", 5, 0}, {"nailer_v2", "secondary", 9, 0}, {"nail_ammo", "pocket_2", 0, 40}};
    REQUIRE(PC::WriteSave(path, start).has_value());
    const std::string before = FileText(path);
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    SoloSafehouse(setup);
    K::World& solo = setup.Solo();
    const K::EntityId own = PW::OwnPlayer(solo);
    REQUIRE(own != 0);
    const std::vector<PW::CarriedItem> known(start.carried.begin() + 1, start.carried.end());
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PW::CarriedOf(solo, own) == known; }), "[pvp-wear-unknown] the items it knows");
    setup.Frames(10);
    CHECK_MESSAGE(!WearSaid([&] { setup.Frames(64 * 3); }), "[pvp-wear-unknown] not said again for the one that is not worn");
    CHECK_MESSAGE(PW::CarriedOf(solo, own) == known, "[pvp-wear-unknown] and still those");
    CHECK_MESSAGE(FileText(path) == before, "[pvp-wear-unknown] the save as it was");
}

TEST_CASE("client: worn save: a save that does not read: the player comes in empty-handed, the game goes on") {
    TempDirectory directory;
    std::filesystem::create_directories(directory.path);
    const std::string path = PC::SavePath(directory.Utf8());
    {
        std::ofstream broken(path, std::ios::binary);
        broken << "{ not a save";
    }
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    const bool said = WearSaid([&] {
        SoloSafehouse(setup);
        setup.Frames(30);
    });
    CHECK_MESSAGE(!said, "[pvp-wear-unreadable] no list to say");
    // It was read as the player came in, and why it does not read was logged then: not again every frame.
    {
        const LogNotes notes("the save was not written (the items worn)");
        setup.Frames(10);
        CHECK_MESSAGE(notes.Last().empty(), "[pvp-wear-unreadable] read once: " << notes.Last());
    }
    CHECK_MESSAGE(PW::CarriedOf(setup.Solo(), PW::OwnPlayer(setup.Solo())).empty(), "[pvp-wear-unreadable] empty-handed");
    CHECK_MESSAGE(FileText(path) == "{ not a save", "[pvp-wear-unreadable] not written");
}

namespace {

// The stash page (safehouse phase 1 declaration section 4): looking at the stash chest the prompt says E opens it; E
// opens the page, its lists the save's carried list and stash; 預ける and 取り出す move the picked item, each move written;
// 戻る and Esc go back to the game. The stash chest stands at x 13.4 to 14.6, z 10.1 to 10.9, 0.8 high: a single player at
// x 12.6 looking along +X, the view turned down, looks at it.
const GYO::Engine::Math::Vec3 kSoloAtStash{12.6F, 0.0F, 10.5F};
const GYO::Engine::Math::Vec3 kMultiAtStash{14.0F, 0.0F, 9.3F};
const std::string kStashPrompt = "[E] 倉庫を開く";

// The view turned down (by the mouse) until the stash chest is in focus.
void LookAtStash(Setup& setup) {
    setup.Next().motions.push_back(I::MouseMotion{{0.0F, 0.7F / 0.0025F}, {}});
    const auto focus = [&] { return setup.Client().Resource<PC::FocusCard>()->target; };
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return focus() == PW::SceneEntity(401); }), "the stash chest in focus: " << (focus() ? *focus() : 0));
}

// A save carrying the Nailer and a box, stashing a box, with a record (a move changes neither the record nor the entry).
PC::PlayerSave StashStart() {
    PC::PlayerSave save;
    save.carried = {{"nailer_v2", "primary", 12, 0}, {"nail_ammo", "pocket_1", 0, 40}};
    save.stash = {{"nail_ammo", 0, 30}};
    save.record = {3, 2};
    return save;
}

// Whether the stash page shows: the inventory's screen, its titles the stash's.
bool StashShown(Setup& setup) { return CanvasShown(setup, "inventory") && PageBinding<std::string>(setup, "inv_page") == std::optional<std::string>("stash"); }

// StashStart's things in a worn pack.
PC::PlayerSave PackedStart() {
    PC::PlayerSave save = StashStart();
    save.carried = {{"pack_basic", "backpack", 0, 0, {{"nailer_v2", "pack_1", 12, 0}, {"nail_ammo", "pack_2", 0, 40}}}};
    return save;
}

// What the worn pack's 18 slots read when the first three hold these.
std::string PackRows(const std::string& first, const std::string& second, const std::string& third = {}) {
    std::string rows = "[バッグ 1|" + first + "][バッグ 2|" + second + "][バッグ 3|" + third + "]";
    for (int slot = 4; slot <= 18; ++slot) rows += "[バッグ " + std::to_string(slot) + "|]";
    return rows;
}

// The single player at the stash chest on the safehouse, the save as given, the page open.
struct StashPageStage {
    TempDirectory directory;
    std::string path;
    std::unique_ptr<Setup> setup;
    explicit StashPageStage(const PC::PlayerSave& save, std::shared_ptr<const PW::GameContent> content = ShippedContent()) {
        path = PC::SavePath(directory.Utf8());
        REQUIRE(PC::WriteSave(path, save).has_value());
        setup = std::make_unique<Setup>(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0,
                                        std::function<void(PC::ClientStart&)>{}, nullptr, std::move(content));
        SoloSafehouse(*setup);
        setup->Solo().GetMut<PW::PlayerBody>(PW::OwnPlayer(setup->Solo()))->feet = kSoloAtStash;
        LookAtStash(*setup);
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return Prompt(*setup) == kStashPrompt; }), "[st-prompt] " << Prompt(*setup));
        TapE(*setup);
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return StashShown(*setup); }, 400), Canvas(*setup));
    }
};

// Together (a TestCutscene's content), the own player at the gate's end uses it (one of two set off), then opens a page
// (open: from where it stands until the page shows); the other uses the gate: both have, the own player sets off. The
// game, its departure seen.
std::unique_ptr<Setup> SetOffWithPageOpen(TempDirectory& directory, const TestCutscene& cutscene,
                                          const std::function<void(Setup&, K::World& match, K::EntityId own)>& open) {
    auto setup = SafehouseGame(directory, cutscene.game);
    setup->Shown();
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PW::OwnPlayer(setup->Sim());
    const K::EntityId other = PlayerOf(match, 2);
    REQUIRE((own != 0 && other != 0));
    REQUIRE(TurnTo(*setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = kAtGateEnd;
    match.GetMut<PW::PlayerBody>(other)->feet = kAtGateSide;
    const PW::PlayerInput look = OtherLooking(false);
    setup->otherInput = look;
    REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == DeployPrompt(0, 2); }));
    TapE(*setup);
    REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == DeployPrompt(1, 2); }));
    open(*setup, match, own);
    REQUIRE(DepartureNow(setup->Client()) == PC::Departure::Staying);
    OtherUsesGate(*setup, look);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return DepartureNow(setup->Client()) != PC::Departure::Staying; }, 120),
                    "both have used the gate: set off");
    return setup;
}

} // namespace

// The search's column in a single player's game (inventory-i4-ui declaration 7.1, the search's part): the Solo World
// has every item of a pack searched, so the column shows only what the search revealed (its Revealed).
TEST_CASE("client: inventory: single player: the search's column shows only what the search revealed") {
    TempDirectory directory;
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), StashStart()).has_value());
    // A safehouse whose players do not wear the save's items: where they do, the page is the save's and searches nothing.
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    std::ranges::find(content->rules.stages, "safehouse", &PW::StageContent::id)->layer.tables.entry.carried = sim::CarriedEntry::None;
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0, std::function<void(PC::ClientStart&)>{},
                nullptr, content);
    SoloSafehouse(setup);
    K::World& solo = setup.Solo();
    const K::EntityId own = PW::OwnPlayer(solo);
    REQUIRE(own != 0);
    const PW::GameRules& rules = *solo.Resource<PW::GameRules>();
    const PW::PlayerBody body = *solo.Get<PW::PlayerBody>(own);
    // A pack on the floor 1 m ahead (the view's direction: sim CombatRules), with two items (slots 1 and 2).
    const K::EntityId pack = 6'700'000;
    const K::EntityId first = 6'700'001;
    const K::EntityId second = 6'700'002;
    solo.Insert(pack, PW::Item{*PW::FindItem(rules, "pack_basic")});
    solo.Insert(pack, PW::OnGround{body.feet + Math::Vec3{std::sin(body.yaw), 0.0F, std::cos(body.yaw)}, 0.0F});
    solo.Insert(first, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    solo.Insert(first, PW::ItemIn{pack, 1});
    solo.Insert(first, PW::Stack{25});
    solo.Insert(second, PW::Item{*PW::FindItem(rules, "nail_ammo")});
    solo.Insert(second, PW::ItemIn{pack, 2});
    solo.Insert(second, PW::Stack{35});
    const float down = std::atan2(1.6F - 0.25F, 1.0F) - solo.Get<PW::PlayerBody>(own)->pitch;
    setup.Next().motions.push_back(I::MouseMotion{{0.0F, down / 0.0025F}, {}});
    setup.Frame();
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == kPackPrompt; }), Prompt(setup));
    TapE(setup);
    // E opens the page at once, so the search goes on under it.
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return solo.Get<PW::Searching>(own)->holder == pack; }), "[pvp-i4u-solo-not-paused] the search begins");
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return solo.Get<PW::Revealed>(own)->Has(pack, first); }, 400),
                    "[pvp-i4u-solo-not-paused] the search goes on");
    REQUIRE(!solo.Get<PW::Revealed>(own)->Has(pack, second));
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    setup.Frames(3);
    const std::string searched = RowsOf(setup, "inv_opened");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_opened_shown") == true, "[pvp-i4u-search-column] " << searched);
    CHECK_MESSAGE((searched.find("釘 ×25") != std::string::npos && searched.find("釘 ×35") == std::string::npos), "[pvp-i4u-solo-revealed] " << searched);
    // The page open, the single player's game goes on (only the pause stops the Solo World).
    const std::uint64_t tick = solo.Resource<WT::Tick>()->value;
    setup.Frames(30);
    CHECK_MESSAGE(solo.Resource<WT::Tick>()->value > tick, "[pvp-i4u-solo-not-paused] " << tick);
}

// A loot chest (loot-tables declaration, section 0): E at it begins its search and opens the inventory; what the
// search reveals shows there. The page closed, E opens it again and searches anew; a chest is never picked up.
TEST_CASE("client: a loot chest: it is drawn and prompted; E opens the inventory and searches it, its items showing as they are revealed; closed, E opens it again") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, KnownChest({7.0F, 0.0F, 5.0F}));
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(own != 0);
    REQUIRE_MESSAGE(setup.Sim().Get<PW::LootChest>(kChest) != nullptr, "the scene's chest at the Client");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return setup.Client().Get<GYO::Engine::Render::Mesh3d>(kChest) != nullptr; }), "[pvp-chest-drawn] its box is drawn");
    const float facing = std::cos(match.Get<PW::PlayerBody>(own)->yaw);
    REQUIRE(std::abs(facing) > 0.99F);
    match.GetMut<PW::PlayerBody>(own)->feet = {7.0F, 0.0F, 5.0F - 1.0F * facing};
    // Down at the middle of its box (eye 1.6 m, middle 0.3 m, 1 m ahead).
    setup.Next().motions.push_back(I::MouseMotion{{0.0F, std::atan2(1.6F - 0.3F, 1.0F) / 0.0025F}, {}});
    setup.Frame();
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == "[E] 調べる"; }), "[pvp-chest-prompt] " << Prompt(setup));
    CHECK(setup.Client().Resource<PC::FocusCard>()->target == std::optional<K::EntityId>{kChest});
    CHECK_MESSAGE(setup.Client().Resource<PC::FocusCard>()->info.empty(), "[pvp-chest-prompt] no info line");

    TapE(setup);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400), "[pvp-chest-opens] E opens the inventory");
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::Searching>(own)->holder == kChest; }), "[pvp-chest-opens] and the same press searches it");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PageBinding<std::string>(setup, "inv_page") == std::optional<std::string>("chest"); }), "[pvp-chest-title] its page says so");
    // Its second item (25 nails) shows once it is revealed, its third (35) not yet.
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_opened").find("釘 ×25") != std::string::npos; }, 400),
                    "[pvp-chest-opens] what is revealed shows: " << RowsOf(setup, "inv_opened"));
    CHECK_MESSAGE(RowsOf(setup, "inv_opened").find("釘 ×35") == std::string::npos, "[pvp-chest-opens] not what is not revealed");

    TapTab(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !CanvasShown(setup, "inventory"); }, 400), "Tab closes it");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::Searching>(own)->holder == 0; }), "[pvp-stop-sent] closed before all was revealed: the search ends");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == "[E] 調べる"; }), "[pvp-chest-prompt] " << Prompt(setup));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }), "the game has the pointer again");
    TapE(setup);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400), "[pvp-chest-opens] E again: open again");
    CHECK_MESSAGE(match.Get<PW::Searching>(own)->holder == kChest, "searched again");
}

namespace {

// The inventory page's layouts (inv_page) over the next frames, each named once as it changes; a frame without the page
// is none.
void PagesOver(Setup& setup, const int frames, std::vector<std::string>& pages) {
    for (int i = 0; i < frames; ++i) {
        setup.Frame();
        if (PageOf(setup) != "inventory") continue;
        const std::string page = PageBinding<std::string>(setup, "inv_page").value_or("?");
        if (pages.empty() || pages.back() != page) pages.push_back(page);
    }
}
// A key tapped, then frames more: from the very frame of the press.
std::vector<std::string> PagesAfter(Setup& setup, const I::KeyCode key, const int frames) {
    std::vector<std::string> pages;
    setup.Next().keys.push_back(Key(key));
    PagesOver(setup, 1, pages);
    setup.Next().keys.push_back(Key(key, I::ButtonState::Released));
    PagesOver(setup, frames, pages);
    return pages;
}
std::vector<std::string> PagesAfterE(Setup& setup, const int frames) { return PagesAfter(setup, I::KeyCode::E, frames); }
// The own player 1 m before (7, 0, 5), looking down at height, ahead of it.
void LookDownAt(Setup& setup, const K::EntityId own, const float height, const float ahead = 1.0F) {
    K::World& match = GameWorld(*setup.match);
    REQUIRE(TurnTo(setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = {7.0F, 0.0F, 5.0F - 1.0F};
    setup.Next().motions.push_back(I::MouseMotion{{0.0F, std::atan2(1.6F - height, ahead) / 0.0025F}, {}});
    setup.Frame();
}
bool FocusOn(Setup& setup, const K::EntityId id) {
    return FramesUntil(setup, [&] { return setup.Client().Resource<PC::FocusCard>()->target == std::optional(id); });
}

// Nails more in a pack.
void PutMore(K::World& match, const K::EntityId pack, const K::EntityId id = 7'400'003, const std::uint32_t slot = 2) {
    match.Insert(id, PW::Item{*PW::FindItem(*match.Resource<PW::GameRules>(), "nail_ammo")});
    match.Insert(id, PW::ItemIn{pack, slot});
    match.Insert(id, PW::Stack{35});
}

} // namespace

// The user's 2026-12-24 (a corpse's page flashed as it opened): the first frame the page is there it is laid out for what
// E was pressed at, and stays so. The Client knows that it searches only once the Match has said so.
TEST_CASE("client: E at a pack, a corpse or a loot chest: the inventory's first frame is laid out for it, and stays so, whatever the latency") {
    for (const std::uint32_t delay : {0U, 6U}) {
        CAPTURE(delay);
        SUBCASE("a pack") {
            Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
            setup.Shown();
            const PackBefore at = LookAtPack(setup);
            REQUIRE(FocusOn(setup, at.pack));
            CHECK_MESSAGE(PagesAfterE(setup, 200) == std::vector<std::string>{"ground"}, "[pvp-open-one-layout]");
        }
        SUBCASE("a chest") {
            Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay, {}, nullptr, KnownChest({7.0F, 0.0F, 5.0F}));
            setup.Shown();
            LookDownAt(setup, PW::OwnPlayer(setup.Sim()), 0.3F);
            REQUIRE(FocusOn(setup, kChest));
            CHECK_MESSAGE(PagesAfterE(setup, 200) == std::vector<std::string>{"chest"}, "[pvp-open-one-layout]");
        }
        SUBCASE("a corpse, a pack beside it being searched") {
            Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
            setup.Shown();
            K::World& match = GameWorld(*setup.match);
            const K::EntityId own = PW::OwnPlayer(setup.Sim());
            // Nothing else in front: the items on the ground at x = 7 go. The pack lies to the side, in reach.
            std::vector<K::EntityId> lying;
            for (const K::EntityId id : match.Keys<PW::OnGround>()) {
                if (std::abs(match.Get<PW::OnGround>(id)->position.x - 7.0F) < 1.5F) lying.push_back(id);
            }
            REQUIRE(!lying.empty());
            PW::OnGround aside = *match.Get<PW::OnGround>(lying.front());
            for (const K::EntityId id : lying) match.Despawn(id);
            aside.position = {7.9F, aside.position.y, 4.5F};
            const K::EntityId corpse = 7'300'001;
            const K::EntityId pack = 7'300'002;
            match.Insert(corpse, PW::Corpse{.character = 0, .user = 9'000, .at = {7.0F, 0.0F, 5.0F}, .yaw = 0.0F, .tick = 0});
            match.Insert(pack, PW::Item{*PW::FindItem(*match.Resource<PW::GameRules>(), "pack_basic")});
            match.Insert(pack, aside);
            REQUIRE(FramesUntil(setup, [&] { return setup.Sim().Get<GYO::Engine::Transform::Transform>(corpse) != nullptr; }));
            const GYO::Engine::Math::Vec3 middle = setup.Sim().Get<GYO::Engine::Transform::Transform>(corpse)->translation;
            LookDownAt(setup, own, middle.y, middle.z - 4.0F);
            REQUIRE(FocusOn(setup, corpse));
            *match.GetMut<PW::Searching>(own) = PW::Searching{pack, 0};
            REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Sim().Get<PW::Searching>(own)->holder == pack; }), "the premise: the pack is searched");
            CHECK_MESSAGE(PagesAfterE(setup, 200) == std::vector<std::string>{"corpse"}, "[pvp-open-one-layout] not the pack's before it");
        }
    }
}

// The search the Match does not begin (the player is no longer there as it takes the E) opens nothing; Tab then opens the
// own page as ever.
TEST_CASE("client: E at a pack the Match does not let search: no page at any frame; Tab then opens the own page") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 6);
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const PackBefore at = LookAtPack(setup);
    REQUIRE(FocusOn(setup, at.pack));
    match.GetMut<PW::PlayerBody>(at.own)->feet.z -= 6.0F;
    CHECK_MESSAGE(PagesAfterE(setup, 200).empty(), "[pvp-open-refused] no page");
    REQUIRE_MESSAGE(match.Get<PW::Searching>(at.own)->holder == 0U, "the premise: not searched");
    std::vector<std::string> pages;
    setup.Next().keys.push_back(Key(I::KeyCode::Tab));
    PagesOver(setup, 60, pages);
    CHECK_MESSAGE(pages == std::vector<std::string>{"worn"}, "[pvp-open-refused] Tab");
}

// The game was left for a page before the Match answered: the answer opens none over the game played on.
TEST_CASE("client: E at a pack, and the inventory or the pause opened and closed before the Match's answer: the answer opens none") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 8);
    setup.Shown();
    const PackBefore at = LookAtPack(setup);
    REQUIRE(FocusOn(setup, at.pack));
    CHECK(PagesAfterE(setup, 1).empty());
    const auto searching = [&] { return setup.Sim().Get<PW::Searching>(at.own)->holder; };
    std::vector<std::string> pages;
    SUBCASE("the inventory: its search ends too") {
        TapTab(setup);
        TapTab(setup);
        REQUIRE_MESSAGE((!CanvasShown(setup, "inventory") && searching() == 0U), "the premise: closed, not answered");
        bool answered = false;
        for (int i = 0; i < 100; ++i) {
            PagesOver(setup, 1, pages);
            answered = answered || searching() == at.pack;
        }
        REQUIRE_MESSAGE(answered, "the premise: answered");
        CHECK_MESSAGE(searching() == 0U, "[pvp-stop-sent]");
        // The Match goes on with it, as if the press had been lost: it is asked again.
        K::World& match = GameWorld(*setup.match);
        *match.GetMut<PW::Searching>(at.own) = PW::Searching{at.pack, TickOf(match) + 60};
        CHECK_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::Searching>(at.own)->holder == 0U; }, 50), "[pvp-stop-asked-again]");
        PagesOver(setup, 20, pages);
    }
    SUBCASE("the pause") {
        setup.Press(I::KeyCode::Escape);
        setup.Next().keys.push_back(Key(I::KeyCode::Escape, I::ButtonState::Released));
        setup.Frames(2);
        REQUIRE_MESSAGE((PageOf(setup) == "pause" && searching() == 0U), "the premise: paused, not answered");
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return searching() == at.pack; }), "the premise: answered");
        CHECK_MESSAGE(FramesUntil(setup, [&] { return searching() == 0U; }, 40), "[pvp-stop-sent] no page shows it: it ends, the pause still there");
        REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
        ClickAt(setup, ElementCentre(setup, "resume"));
        PagesOver(setup, 100, pages);
        CHECK_MESSAGE(PageOf(setup) != "pause", "the premise: the game again");
    }
    CHECK_MESSAGE(pages.empty(), "[pvp-open-left]");
}

// The user's 2026-12-24: "調査中斷". Closed before all was revealed, E begins anew; after, all is there at once. E comes
// before the Match has answered the stop (at the latency): what the Client still has of the old search is not shown.
TEST_CASE("client: the inventory closed on a search not done: E again, or Tab, never shows the old one; done, Tab shows the own page and E all of it at once; the focus lost closes nothing") {
    for (const std::uint32_t delay : {0U, 6U}) {
        for (const I::KeyCode closes : {I::KeyCode::Tab, I::KeyCode::Escape}) {
            CAPTURE(delay);
            CAPTURE(closes == I::KeyCode::Tab);
            Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
            setup.Shown();
            K::World& match = GameWorld(*setup.match);
            const PackBefore at = LookAtPack(setup);
            PutMore(match, at.pack);
            const auto found = [&](const std::string_view what) { return RowsOf(setup, "inv_opened").find(what) != std::string::npos; };
            // Pressed for one frame, let go in the next.
            const auto tap = [&](const I::KeyCode key) {
                setup.Next().keys.push_back(Key(key));
                setup.Frame();
                setup.Next().keys.push_back(Key(key, I::ButtonState::Released));
            };
            const auto close = [&] {
                tap(closes);
                REQUIRE(FramesUntil(setup, [&] { return PageOf(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 20));
            };
            // To the first frame of the page: its layout.
            const auto open = [&](const I::KeyCode key) {
                tap(key);
                REQUIRE(FramesUntil(setup, [&] { return PageOf(setup) == "inventory"; }, 200));
                return PageBinding<std::string>(setup, "inv_page").value_or("?");
            };
            REQUIRE(FocusOn(setup, at.pack));
            CHECK(open(I::KeyCode::E) == "ground");
            REQUIRE(FramesUntil(setup, [&] { return found("釘 ×25"); }, 400));
            REQUIRE(!found("釘 ×35"));

            // The focus lost: the page stays, and so does the search.
            setup.Client().ResourceMut<W::WindowState>()->known = true;
            setup.Client().ResourceMut<W::WindowState>()->focused = false;
            setup.Frames(2);
            CHECK_MESSAGE((PageOf(setup) == "inventory" && match.Get<PW::Searching>(at.own)->holder == at.pack), "[pvp-stop-focus]");
            setup.Client().ResourceMut<W::WindowState>()->focused = true;
            setup.Frames(2);

            close();
            CHECK_MESSAGE((delay == 0U || match.Get<PW::Searching>(at.own)->holder == at.pack), "the premise: the Match has not heard of it");
            // Tab: the own page, without the search that ends.
            CHECK_MESSAGE(open(I::KeyCode::Tab) == "worn", "[pvp-stop-unanswered] Tab");
            close();
            CHECK_MESSAGE((delay == 0U || setup.Sim().Get<PW::Searching>(at.own)->holder == at.pack), "the premise: the Client has no answer yet");
            CHECK(open(I::KeyCode::E) == "ground");
            CHECK_MESSAGE(!found("釘 ×25"), "[pvp-stop-unanswered] E: nothing of the old search");
            CHECK_MESSAGE(match.Get<PW::Revealed>(at.own)->items.empty(), "[pvp-stop-sent] anew at the Match too");
            REQUIRE(FramesUntil(setup, [&] { return found("釘 ×25") && found("釘 ×35"); }, 400));
            REQUIRE(FramesUntil(setup, [&] { return setup.Sim().Get<PW::Searching>(at.own)->next == 0U; }));

            close();
            CHECK_MESSAGE(open(I::KeyCode::Tab) == "worn", "[pvp-opened-tab] all found, still in reach and looked at: Tab");
            close();
            CHECK(open(I::KeyCode::E) == "ground");
            CHECK_MESSAGE((found("釘 ×25") && found("釘 ×35")), "[pvp-stop-done] all of it, at once");
        }
    }
}

namespace {

// Tab closes the page; the game has the pointer again.
void ClosePage(Setup& setup) {
    TapTab(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageOf(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 20), "[pvp-opened-closed]");
}
// E opens the pack, all in it is found, Tab closes it: the Match has it searched still.
void FoundAndClosed(Setup& setup, const PackBefore& at) {
    REQUIRE(FocusOn(setup, at.pack));
    REQUIRE(PagesAfterE(setup, 40) == std::vector<std::string>{"ground"});
    REQUIRE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_opened").find("釘 ×25") != std::string::npos && setup.Sim().Get<PW::Searching>(at.own)->next == 0U; }, 600));
    ClosePage(setup);
    setup.Frames(30);
    REQUIRE_MESSAGE(setup.Sim().Get<PW::Searching>(at.own)->holder == at.pack, "the premise: searched still");
}

} // namespace

// The user's 寶箱-3 (2026-12-25): a chest all found and closed, the aim elsewhere, still in its reach: Tab opened it
// again. Tab is one's own page, whatever was opened before; E at the chest opens it.
TEST_CASE("client: opened: a chest all found and closed, the aim gone elsewhere: Tab opens the own page; E at it again, the chest") {
    for (const std::uint32_t delay : {0U, 6U}) {
        CAPTURE(delay);
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay, {}, nullptr, KnownChest({7.0F, 0.0F, 5.0F}));
        setup.Shown();
        K::World& match = GameWorld(*setup.match);
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        LookDownAt(setup, own, 0.3F);
        REQUIRE(FocusOn(setup, kChest));
        REQUIRE(PagesAfterE(setup, 40) == std::vector<std::string>{"chest"});
        REQUIRE(FramesUntil(setup, [&] { return setup.Sim().Get<PW::Searching>(own)->next == 0U; }, 900));
        setup.Frames(3);
        const std::string all = RowsOf(setup, "inv_opened");
        ClosePage(setup);
        REQUIRE(TurnTo(setup, match, own, 1.6F));
        REQUIRE(FramesUntil(setup, [&] { return setup.Client().Resource<PC::FocusCard>()->target != std::optional(kChest); }));
        REQUIRE_MESSAGE(setup.Sim().Get<PW::Searching>(own)->holder == kChest, "the premise: in reach");
        CHECK_MESSAGE(PagesAfter(setup, I::KeyCode::Tab, 40) == std::vector<std::string>{"worn"}, "[pvp-opened-tab]");
        ClosePage(setup);
        REQUIRE(TurnTo(setup, match, own, 0.0F));
        REQUIRE(FocusOn(setup, kChest));
        CHECK_MESSAGE(PagesAfterE(setup, 2) == std::vector<std::string>{"chest"}, "[pvp-opened-again] without a round trip");
        CHECK_MESSAGE(RowsOf(setup, "inv_opened") == all, "[pvp-opened-again] all of it at once");
    }
}

// The page closed (its stop asked): answered in the very step the Match stopped the search in, not one later, which would
// hide a search begun since.
TEST_CASE("client: a search's stop is answered as of the step the Match took it in") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 6);
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const PackBefore at = LookAtPack(setup);
    REQUIRE(FocusOn(setup, at.pack));
    PutMore(match, at.pack);
    REQUIRE(PagesAfterE(setup, 60) == std::vector<std::string>{"ground"});
    REQUIRE(match.Get<PW::Searching>(at.own)->holder == at.pack);
    const auto view = [&] { return *setup.Client().Resource<PC::ClientView>(); };
    const std::uint32_t before = view().stopsAnswered;
    ClosePage(setup);
    std::optional<std::uint64_t> stopped;
    bool told = false;
    for (int i = 0; i < 60; ++i) {
        if (!stopped && match.Get<PW::Searching>(at.own)->holder == 0U) stopped = TickOf(match);
        const bool taken = stopped && view().latestConfirmed.value_or(0) >= *stopped;
        CHECK_MESSAGE((view().stopsAnswered != before) == taken, "[pvp-stop-answer-step] " << i);
        told = told || taken;
        setup.Frame();
    }
    CHECK_MESSAGE(told, "the premise: answered");
}

// Something put into it since is searched for, no page asked: the own page stays as it is.
TEST_CASE("client: opened: a pack all found and closed, an item put into it since: Tab opens the own page, and it stays") {
    for (const std::uint32_t delay : {0U, 6U}) {
        CAPTURE(delay);
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
        setup.Shown();
        K::World& match = GameWorld(*setup.match);
        const PackBefore at = LookAtPack(setup);
        FoundAndClosed(setup, at);
        PutMore(match, at.pack);
        REQUIRE(FramesUntil(setup, [&] { return setup.Sim().Get<PW::Searching>(at.own)->next != 0U; }));
        CHECK_MESSAGE(PagesAfter(setup, I::KeyCode::Tab, 60) == std::vector<std::string>{"worn"}, "[pvp-opened-tab] while it is searched for");
    }
}

// Whichever frame it comes in, to the one the page does: Tab is the own page, no other after it, and the search ends.
TEST_CASE("client: opened: E at a pack, then Tab at any frame before the Match's answer: the own page, and it stays; the search ends") {
    bool opened = false;
    for (int wait = 0; wait < 60 && !opened; ++wait) {
        CAPTURE(wait);
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 2);
        setup.Shown();
        const PackBefore at = LookAtPack(setup);
        PutMore(GameWorld(*setup.match), at.pack);
        REQUIRE(FocusOn(setup, at.pack));
        opened = !PagesAfterE(setup, wait).empty();
        if (opened) {
            CHECK_MESSAGE(wait > 1, "the premise: some frames before it opened");
            continue;
        }
        const std::vector<std::string> pages = PagesAfter(setup, I::KeyCode::Tab, 60);
        // The page came in this very frame: Tab closed it (to the pause: any page closed in the frame it comes in is).
        if (pages == std::vector<std::string>{"ground"} && PageOf(setup) == "pause") continue;
        CHECK_MESSAGE(pages == std::vector<std::string>{"worn"}, "[pvp-opened-before-answer]");
        CHECK_MESSAGE(GameWorld(*setup.match).Get<PW::Searching>(at.own)->holder == 0U, "[pvp-opened-unseen-ends] under the own page");
    }
    CHECK_MESSAGE(opened, "the premise: it opened at last");
}

// The user's J1 (2026-12-25, 「J1 照預設」): what was opened gone, the page closes, never one's own in its place.
TEST_CASE("client: opened: the pack opened is taken by another, or left behind: the page closes, and shows nothing else before it does") {
    for (const std::uint32_t delay : {0U, 6U}) {
        for (const bool taken : {false, true}) {
            CAPTURE(delay);
            CAPTURE(taken);
            Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
            setup.Shown();
            K::World& match = GameWorld(*setup.match);
            const PackBefore at = LookAtPack(setup);
            REQUIRE(FocusOn(setup, at.pack));
            REQUIRE(PagesAfterE(setup, 40) == std::vector<std::string>{"ground"});
            if (taken) {
                match.Remove<PW::OnGround>(at.pack);
                match.Insert(at.pack, PW::ItemIn{PlayerOf(match, 2), 8});
            } else {
                match.GetMut<PW::PlayerBody>(at.own)->feet.z -= 6.0F;
            }
            std::vector<std::string> pages;
            PagesOver(setup, 60, pages);
            CHECK_MESSAGE(pages == std::vector<std::string>{"ground"}, "[pvp-opened-gone] as it was until it closes");
            CHECK_MESSAGE(PageOf(setup).empty(), "[pvp-opened-gone] the game again");
        }
    }
}

// Over latency the Client first hears that the search ended as it stepped away, then that it began again: the page, open
// at once for all was found, waits for that answer.
TEST_CASE("client: opened: a pack all found, left and come back to, E before the Client hears of it: the page opens at once and stays") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 8);
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const PackBefore at = LookAtPack(setup);
    FoundAndClosed(setup, at);
    // The Match's search ended by a step away and back, as its Client does not know yet.
    *match.GetMut<PW::Searching>(at.own) = PW::Searching{};
    REQUIRE(FocusOn(setup, at.pack));
    std::vector<std::string> pages = PagesAfterE(setup, 0);
    REQUIRE_MESSAGE(setup.Sim().Get<PW::Searching>(at.own)->holder == at.pack, "the premise: not heard of at the press");
    REQUIRE(FramesUntil(setup, [&] { PagesOver(setup, 1, pages); return setup.Sim().Get<PW::Searching>(at.own)->holder == 0U; }));
    PagesOver(setup, 60, pages);
    CHECK_MESSAGE((pages == std::vector<std::string>{"ground"} && PageOf(setup) == "inventory"), "[pvp-opened-waits-answer]");
}

// The holder E was pressed at is taken by another in that very step, another container behind it: the Match searches that
// one. No page opens at it, and its search ends.
TEST_CASE("client: opened: E at a pack taken by another as the Match hears it, another behind: no page, and that search ends") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 6);
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const PackBefore at = LookAtPack(setup);
    const K::EntityId behind = 7'400'010;
    match.Insert(behind, PW::Item{*PW::FindItem(*match.Resource<PW::GameRules>(), "pack_basic")});
    match.Insert(behind, *match.Get<PW::OnGround>(at.pack));
    for (const std::uint32_t slot : {2U, 3U}) {
        PutMore(match, at.pack, 7'400'020 + slot, slot);
        PutMore(match, behind, 7'400'030 + slot, slot);
    }
    REQUIRE(FramesUntil(setup, [&] { return setup.Sim().Get<PW::OnGround>(behind) != nullptr; }));
    setup.Frames(3);
    const K::EntityId aimed = setup.Client().Resource<PC::FocusCard>()->target.value_or(0);
    REQUIRE((aimed == at.pack || aimed == behind));
    const K::EntityId other = aimed == at.pack ? behind : at.pack;
    // Taken as the press is on its way: its Client sees it lie there still.
    const PW::OnGround lying = *match.Get<PW::OnGround>(aimed);
    match.Remove<PW::OnGround>(aimed);
    match.Insert(aimed, PW::ItemIn{PlayerOf(match, 2), 8});
    std::vector<std::string> pages = PagesAfterE(setup, 0);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { PagesOver(setup, 1, pages); return match.Get<PW::Searching>(at.own)->holder == other; }, 40), "the premise: the Match took the other");
    PagesOver(setup, 60, pages);
    CHECK_MESSAGE(pages.empty(), "[pvp-opened-other]");
    CHECK_MESSAGE(match.Get<PW::Searching>(at.own)->holder == 0U, "[pvp-opened-unseen-ends]");
    // Refused is refused: back there and searched, it opens nothing by itself.
    match.Remove<PW::ItemIn>(aimed);
    match.Insert(aimed, lying);
    *match.GetMut<PW::Searching>(at.own) = PW::Searching{aimed, 0};
    REQUIRE(FramesUntil(setup, [&] { PagesOver(setup, 1, pages); return setup.Sim().Get<PW::Searching>(at.own)->holder == aimed; }));
    PagesOver(setup, 20, pages);
    CHECK_MESSAGE(pages.empty(), "[pvp-opened-forgotten]");
}

// The stop names no holder: while an E is not answered none is asked, or one a step after it ends the search it began. The
// pack beside is searched without a page, as if the press that stops it had been lost.
TEST_CASE("client: opened: E at a chest while a pack beside it is searched still: the chest opens, and its search goes on") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 6, {}, nullptr, KnownChest({7.0F, 0.0F, 5.0F}));
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    LookDownAt(setup, own, 0.3F);
    const K::EntityId pack = 7'300'002;
    match.Insert(pack, PW::Item{*PW::FindItem(*match.Resource<PW::GameRules>(), "pack_basic")});
    match.Insert(pack, PW::OnGround{{7.9F, 0.0F, 4.5F}, 0.0F});
    PutMore(match, pack, pack + 1, 1);
    PutMore(match, pack, pack + 2, 2);
    REQUIRE(FocusOn(setup, kChest));
    REQUIRE(FramesUntil(setup, [&] { return setup.Sim().Get<PW::OnGround>(pack) != nullptr; }));
    // Begun at the Match as E is pressed: its Client hears of it before the answer.
    *match.GetMut<PW::Searching>(own) = PW::Searching{pack, TickOf(match) + 60, 0, 2};
    std::vector<std::string> pages = PagesAfterE(setup, 0);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { PagesOver(setup, 1, pages); return setup.Sim().Get<PW::Searching>(own)->holder == pack; }, 40), "the premise: heard of");
    REQUIRE(FramesUntil(setup, [&] { PagesOver(setup, 1, pages); return match.Get<PW::Searching>(own)->holder == kChest; }, 40));
    bool goesOn = true;
    for (int i = 0; i < 40; ++i) {
        PagesOver(setup, 1, pages);
        goesOn = goesOn && match.Get<PW::Searching>(own)->holder == kChest;
    }
    CHECK_MESSAGE((goesOn && pages == std::vector<std::string>{"chest"}), "[pvp-opened-not-stopped]");
}

// Dead with it open, the page closes and it is forgotten: in the next life the Match searching it again (as if E had been
// pressed) opens nothing by itself, and Tab opens the own page.
TEST_CASE("client: opened: the own player's death with a pack open closes it; respawned, nothing opens by itself and Tab opens the own page") {
    for (const std::uint32_t delay : {0U, 6U}) {
        CAPTURE(delay);
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
        setup.Shown();
        WithinRollback(setup);
        K::World& match = GameWorld(*setup.match);
        const PackBefore at = LookAtPack(setup);
        REQUIRE(FocusOn(setup, at.pack));
        REQUIRE(PagesAfterE(setup, 40) == std::vector<std::string>{"ground"});
        KillAt(match, at.own, 60);
        std::vector<std::string> pages;
        PagesOver(setup, 40, pages);
        CHECK_MESSAGE((pages == std::vector<std::string>{"ground"} && PageOf(setup) != "inventory"), "[pvp-opened-death]");
        REQUIRE(FramesUntil(setup, [&] { return setup.Sim().Get<PW::PlayerCombat>(at.own)->life == sim::LifeState::Alive && PC::StatusOf(setup.Client()).captured; }));
        match.GetMut<PW::PlayerBody>(at.own)->feet = {7.0F, 0.0F, 4.0F};
        *match.GetMut<PW::Searching>(at.own) = PW::Searching{at.pack, 0};
        REQUIRE(FramesUntil(setup, [&] { return setup.Sim().Get<PW::Searching>(at.own)->holder == at.pack; }));
        pages.clear();
        PagesOver(setup, 20, pages);
        CHECK_MESSAGE(pages.empty(), "[pvp-opened-death] nothing by itself");
        CHECK_MESSAGE(PagesAfter(setup, I::KeyCode::Tab, 40) == std::vector<std::string>{"worn"}, "[pvp-opened-death] Tab");
    }
}

namespace {

// The rival's hit on the own player at the Match (as JudgeShots writes it), which takes milli of its HP (0: a hit that
// takes nothing, as armour may make one).
void HitOwn(K::World& match, const K::EntityId own, const std::uint32_t milli) {
    match.GetMut<PW::HitLog>(own)->hits.push_back(PW::Hit{TickOf(match), PlayerOf(match, 2), object_fps_pvp::test::PartNamed("body")});
    if (milli != 0) match.GetMut<PW::PlayerCombat>(own)->hp -= milli;
}
// The items the player holds at the Match, a stack one.
std::size_t ItemsHeld(K::World& match, const K::EntityId own) {
    return PW::ItemTree::OfPlayer(*match.Resource<PW::GameRules>(), match, match, match, own).Entries().size();
}
// The page went, and the game has the pointer.
bool ClosesSoon(Setup& setup) {
    return FramesUntil(setup, [&] { return PageOf(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 40);
}

} // namespace

// The user's 2026-12-25 (「中途受傷，應該會關閉窗口，tab，開箱子，調查屍體」): hurt, the inventory closes, whatever it
// shows. It is for that moment alone: opened again it stays, until the next one.
TEST_CASE("client: hurt: a hit that takes HP closes the inventory; opened again it stays until the next") {
    for (const std::uint32_t delay : {0U, 6U}) {
        CAPTURE(delay);
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
        setup.Shown();
        WithinRollback(setup);
        K::World& match = GameWorld(*setup.match);
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        REQUIRE(own != 0);
        for (int hits = 1; hits <= 2; ++hits) {
            CAPTURE(hits);
            REQUIRE(PagesAfter(setup, I::KeyCode::Tab, 30) == std::vector<std::string>{"worn"});
            CHECK_MESSAGE(PageOf(setup) == "inventory", "[pvp-hurt-once] it stays open");
            HitOwn(match, own, 10'000);
            CHECK_MESSAGE(ClosesSoon(setup), "[pvp-hurt-closes] " << PageOf(setup));
        }
    }
}

// What was opened with E as well: the search not done ends at the Match, and E at it begins with its first item.
TEST_CASE("client: hurt: a chest half searched closes, and its search ends; E at it again begins anew") {
    for (const std::uint32_t delay : {0U, 6U}) {
        CAPTURE(delay);
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay, {}, nullptr, KnownChest({7.0F, 0.0F, 5.0F}));
        setup.Shown();
        WithinRollback(setup);
        K::World& match = GameWorld(*setup.match);
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        LookDownAt(setup, own, 0.3F);
        REQUIRE(FocusOn(setup, kChest));
        REQUIRE(PagesAfterE(setup, 40) == std::vector<std::string>{"chest"});
        const auto found = [&](const std::string_view what) { return RowsOf(setup, "inv_opened").find(what) != std::string::npos; };
        REQUIRE(FramesUntil(setup, [&] { return found("釘 ×25"); }, 400));
        REQUIRE_MESSAGE(!found("釘 ×35"), "the premise: not all of it");
        HitOwn(match, own, 10'000);
        REQUIRE_MESSAGE(ClosesSoon(setup), "[pvp-hurt-chest] " << PageOf(setup));
        CHECK_MESSAGE(FramesUntil(setup, [&] { return match.Get<PW::Searching>(own)->holder == 0U && match.Get<PW::Revealed>(own)->items.empty(); }, 60),
                      "[pvp-hurt-chest] the search ends at the Match, nothing of it kept");
        REQUIRE(FocusOn(setup, kChest));
        CHECK_MESSAGE(PagesAfterE(setup, 20) == std::vector<std::string>{"chest"}, "[pvp-hurt-chest] E again");
        CHECK_MESSAGE(!found("釘 ×25"), "[pvp-hurt-chest] from its first item");
    }
}

// Hurt is HP lost, not a hit: a landing is in no HitLog, and a hit may take nothing.
TEST_CASE("client: hurt: a landing that takes HP closes the inventory, though nobody hit the player") {
    for (const std::uint32_t delay : {0U, 6U}) {
        CAPTURE(delay);
        Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, delay);
        setup.Shown();
        WithinRollback(setup);
        K::World& match = GameWorld(*setup.match);
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        const std::uint32_t whole = match.Get<PW::PlayerCombat>(own)->hp;
        OpenInventoryPage(setup);
        match.GetMut<PW::PlayerBody>(own)->feet.y += 7.0F;
        REQUIRE(FramesUntil(setup, [&] { return match.Get<PW::PlayerCombat>(own)->hp < whole; }));
        REQUIRE_MESSAGE((match.Get<PW::PlayerCombat>(own)->life == sim::LifeState::Alive && match.Get<PW::HitLog>(own)->Count() == 0U),
                        "the premise: hurt by the landing alone, and alive");
        CHECK_MESSAGE(ClosesSoon(setup), "[pvp-hurt-landing] " << PageOf(setup));
    }
}
TEST_CASE("client: hurt: a hit that takes no HP leaves the inventory open") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    OpenInventoryPage(setup);
    HitOwn(match, own, 0);
    REQUIRE(FramesUntil(setup, [&] { return setup.Client().Get<PW::HitLog>(own)->Count() == 1U; }));
    setup.Frames(20);
    CHECK_MESSAGE(PageOf(setup) == "inventory", "[pvp-hurt-nothing-taken] " << PageOf(setup));
}

// Hurt is said for one frame. An Esc of that very frame, which with the count box open closes the box alone, must not
// leave the page open: so Esc at each of the frames around it.
TEST_CASE("client: hurt: with the count box open the page closes with it, also at an Esc of the same frame") {
    bool together = false;
    for (int before = 0; before <= 5; ++before) {
        CAPTURE(before);
        Setup setup;
        setup.Shown();
        K::World& match = GameWorld(*setup.match);
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        OpenInventoryPage(setup);
        DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 2), RowCentre(setup, "inv_pocket_cell", 4), true);
        REQUIRE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_split_open") == true; }));
        const std::size_t held = ItemsHeld(match, own);
        const auto hp = [&] { return setup.Client().Get<PW::PlayerCombat>(own)->hp; };
        HitOwn(match, own, 10'000);
        setup.Frames(before);
        const std::uint32_t was = hp();
        const bool boxOpen = PageBinding<bool>(setup, "inv_split_open") == true;
        setup.Press(I::KeyCode::Escape);
        together = together || (boxOpen && hp() < was);
        setup.Next().keys.push_back(Key(I::KeyCode::Escape, I::ButtonState::Released));
        // An Esc after it closed is the game's: the pause.
        CHECK_MESSAGE(FramesUntil(setup, [&] { return PageOf(setup) != "inventory"; }, 20), "[pvp-hurt-esc]");
        setup.Frames(10);
        CHECK_MESSAGE(ItemsHeld(match, own) == held, "[pvp-hurt-gesture] no stack split");
    }
    CHECK_MESSAGE(together, "the premise: once both in one frame");
}

TEST_CASE("client: hurt: a drag under way goes with the page: let go after, it asks nothing") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    OpenInventoryPage(setup);
    const std::size_t held = ItemsHeld(match, own);
    // Off the page: let go there while the page is open, it is dropped.
    const GYO::Engine::Math::Vec2 off = OffPage(setup);
    BeginDrag(setup, RowCentre(setup, "inv_pocket_cell", 0), off);
    HitOwn(match, own, 10'000);
    REQUIRE_MESSAGE(ClosesSoon(setup), "[pvp-hurt-closes] " << PageOf(setup));
    ReleaseAt(setup, off);
    setup.Frames(20);
    CHECK_MESSAGE(ItemsHeld(match, own) == held, "[pvp-hurt-gesture] nothing dropped");
    OpenInventoryPage(setup);
    setup.Frames(20);
    CHECK_MESSAGE(ItemsHeld(match, own) == held, "[pvp-hurt-gesture] nor once it is open again");
}

// Only the inventory: the pause closed under the player's hand would give the game its clicks.
TEST_CASE("client: hurt: the pause stays") {
    Setup setup;
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    TapKey(setup, I::KeyCode::Escape);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
    const std::uint32_t whole = setup.Client().Get<PW::PlayerCombat>(own)->hp;
    HitOwn(match, own, 10'000);
    REQUIRE(FramesUntil(setup, [&] { return setup.Client().Get<PW::PlayerCombat>(own)->hp < whole; }));
    setup.Frames(20);
    CHECK_MESSAGE(PageOf(setup) == "pause", "[pvp-hurt-pause] " << PageOf(setup));
}

// The console and the inventory exclude each other: each page has the keys while it is open (settings-page declaration 11.3, 11.6).
TEST_CASE("client: the developer console: with the inventory open its key does nothing; with the console open Tab and E are its own") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, [](PC::ClientStart& start) { start.settings.developerMode = true; });
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const PackBefore at = LookAtPack(setup);
    REQUIRE(FocusOn(setup, at.pack));
    const auto playing = [&] { return PageOf(setup).empty() && PC::StatusOf(setup.Client()).captured; };
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    TapConsoleKey(setup);
    setup.Frames(5);
    CHECK_MESSAGE(PageOf(setup) == "inventory", "[pvp-console-inventory] it stays: " << PageOf(setup));
    CHECK_FALSE_MESSAGE(setup.Client().Resource<I::TextInputRequest>()->enabled, "[pvp-console-inventory] nothing typed");
    TapTab(setup);
    REQUIRE(FramesUntil(setup, playing));

    // Tab completes a name, E is a letter: neither tapped nor held does it reach the pack under the crosshair.
    OpenConsole(setup);
    TypeText(setup, "dev");
    TapTab(setup);
    CHECK_MESSAGE(setup.Binding("line") == "] developer |", "[pvp-console-own-keys] " << setup.Binding("line"));
    TapE(setup);
    setup.Frames(20);
    CHECK_MESSAGE(PageOf(setup) == "console", "[pvp-console-own-keys] " << PageOf(setup));
    CHECK_MESSAGE(match.Get<PW::Searching>(at.own)->holder == 0U, "[pvp-console-own-keys] nothing searched");
    // Held as the console closes, and let go in the game: still not a press in the game.
    ELet(setup, true);
    setup.Frames(FramesOf(0.8));
    TapConsoleKey(setup);
    REQUIRE(FramesUntil(setup, playing));
    setup.Frames(FramesOf(0.8));
    ELet(setup, false);
    setup.Frames(20);
    CHECK_MESSAGE(match.Get<PW::OnGround>(at.pack) != nullptr, "[pvp-console-own-keys] not picked up");
    CHECK_MESSAGE(PageOf(setup).empty(), "[pvp-console-own-keys] " << PageOf(setup));

    // A hold begun in the game ends as the console opens: neither picked up nor opened.
    ELet(setup, true);
    setup.Frames(FramesOf(0.2));
    REQUIRE_MESSAGE(RingDone(setup) > 0.0F, "the premise: a hold under way");
    OpenConsole(setup);
    setup.Frames(FramesOf(0.6));
    ELet(setup, false);
    TapConsoleKey(setup);
    REQUIRE(FramesUntil(setup, playing));
    setup.Frames(20);
    CHECK_MESSAGE(match.Get<PW::OnGround>(at.pack) != nullptr, "[pvp-console-ends-hold] not picked up");
    CHECK_MESSAGE((PageOf(setup).empty() && match.Get<PW::Searching>(at.own)->holder == 0U), "[pvp-console-ends-hold] not opened");

    TapE(setup);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400), "in the game E opens it as ever");
}

TEST_CASE("client: the developer console: E at a pack, and the console opened before the Match's answer: it stays, and no page opens after it") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 8, [](PC::ClientStart& start) { start.settings.developerMode = true; });
    setup.Shown();
    const PackBefore at = LookAtPack(setup);
    REQUIRE(FocusOn(setup, at.pack));
    CHECK(PagesAfterE(setup, 1).empty());
    const auto searching = [&] { return setup.Sim().Get<PW::Searching>(at.own)->holder; };
    TapConsoleKey(setup);
    REQUIRE_MESSAGE((PageOf(setup) == "console" && searching() == 0U), "the premise: open, not answered");
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return searching() == at.pack; }), "the premise: answered");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return searching() == 0U; }, 40), "[pvp-stop-sent] no page shows it: it ends");
    CHECK_MESSAGE(PageOf(setup) == "console", "[pvp-console-before-answer] " << PageOf(setup));
    TapConsoleKey(setup);
    std::vector<std::string> pages;
    PagesOver(setup, 100, pages);
    CHECK_MESSAGE((pages.empty() && PageOf(setup).empty()), "[pvp-console-before-answer] the game again");
}

// The own player sets off with the merchant's talk open (cutscene product-deploy-shot): together, it has used the gate
// and gone to the merchant before the other uses it. The departure closes the talk, and E at the merchant opens none
// after it (a departure is not taken back).
TEST_CASE("client: departure cutscene: the merchant's talk open as the own player sets off closes; E at the merchant then opens none") {
    TestCutscene cutscene({.together = true});
    TempDirectory directory;
    auto setup = SetOffWithPageOpen(directory, cutscene, [](Setup& at, K::World& match, const K::EntityId own) {
        match.GetMut<PW::PlayerBody>(own)->feet = kMultiAtMerchant;
        REQUIRE(FramesUntil(at, [&] { return Prompt(at) == kMerchantPrompt; }));
        TapE(at);
        REQUIRE(FramesUntil(at, [&] { return CanvasShown(at, "talk"); }, 400));
    });
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return Canvas(*setup).empty(); }, 5),
                  "[pvp-depart-pages-close] the talk closes as it sets off: " << Canvas(*setup));
    REQUIRE_MESSAGE(setup->Client().Resource<PC::FocusCard>()->target == std::optional<K::EntityId>{PW::SceneEntity(301)},
                    "the merchant is still looked at");
    // The game holding the pointer again (E is the game's only then).
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).captured; }, 20), "the game takes the pointer back as the page closes");
    TapE(*setup);
    setup->Frames(5);
    CHECK_MESSAGE(Canvas(*setup).empty(), "[pvp-depart-no-talk] E at the merchant opens nothing once set off: " << Canvas(*setup));
}

// The stash page as the merchant's (the departure closes it, E then opens none). The multiplayer view turned along +Z:
// from z 9.3, the view turned down, it looks at the chest.
TEST_CASE("client: departure cutscene: the stash page open as the own player sets off closes; E at the stash chest then opens none") {
    TestCutscene cutscene({.together = true});
    TempDirectory directory;
    auto setup = SetOffWithPageOpen(directory, cutscene, [](Setup& at, K::World& match, const K::EntityId own) {
        match.GetMut<PW::PlayerBody>(own)->feet = kMultiAtStash;
        LookAtStash(at);
        REQUIRE(FramesUntil(at, [&] { return Prompt(at) == kStashPrompt; }));
        TapE(at);
        REQUIRE(FramesUntil(at, [&] { return StashShown(at); }, 400));
    });
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return Canvas(*setup).empty(); }, 5),
                  "[pvp-depart-stash-closes] the stash page closes as it sets off: " << Canvas(*setup));
    REQUIRE_MESSAGE(setup->Client().Resource<PC::FocusCard>()->target == std::optional<K::EntityId>{PW::SceneEntity(401)},
                    "the stash chest is still looked at");
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).captured; }, 20), "the game takes the pointer back as the page closes");
    TapE(*setup);
    setup->Frames(5);
    CHECK_MESSAGE(Canvas(*setup).empty(), "[pvp-depart-no-stash] E at the stash chest opens nothing once set off: " << Canvas(*setup));
}

// The inventory as the talk and the stash page (inventory-i4-ui declaration 4.1): the departure closes it, and Tab
// opens none after it.
TEST_CASE("client: departure cutscene: the inventory open as the own player sets off closes; Tab then opens none") {
    TestCutscene cutscene({.together = true});
    TempDirectory directory;
    auto setup = SetOffWithPageOpen(directory, cutscene, [](Setup& at, K::World&, K::EntityId) {
        at.Press(I::KeyCode::Tab);
        at.Next().keys.push_back(Key(I::KeyCode::Tab, I::ButtonState::Released));
        REQUIRE(FramesUntil(at, [&] { return CanvasShown(at, "inventory"); }, 400));
    });
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return Canvas(*setup).empty(); }, 5),
                  "[pvp-i4u-depart-closes] the inventory closes as it sets off: " << Canvas(*setup));
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).captured; }, 20), "the game takes the pointer back as the page closes");
    setup->Press(I::KeyCode::Tab);
    setup->Next().keys.push_back(Key(I::KeyCode::Tab, I::ButtonState::Released));
    setup->Frames(5);
    CHECK_MESSAGE(Canvas(*setup).empty(), "[pvp-i4u-depart-closes] Tab opens nothing once set off: " << Canvas(*setup));
}

TEST_CASE("client: departure: multiplayer: with the inventory open E at the gate asks nothing; E asked, Tab opens none until the Match answered") {
    TestCutscene cutscene({.together = true});
    TempDirectory directory;
    auto setup = SafehouseGame(directory, cutscene.game);
    setup->Shown();
    K::World& match = GameWorld(*setup->match);
    REQUIRE(TurnTo(*setup, match, PW::OwnPlayer(setup->Sim()), 0.0F));
    match.GetMut<PW::PlayerBody>(PW::OwnPlayer(setup->Sim()))->feet = kAtGateEnd;
    const auto opens = [&](const int frames) {
        TapTab(*setup);
        return FramesUntil(*setup, [&] { return CanvasShown(*setup, "inventory"); }, frames);
    };
    const auto shut = [&] {
        TapTab(*setup);
        REQUIRE(FramesUntil(*setup, [&] { return Canvas(*setup).empty() && PC::StatusOf(setup->Client()).captured; }, 60));
    };
    REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == DeployPrompt(0, 2); }));
    REQUIRE(opens(400));
    TapE(*setup);
    setup->Frames(60);
    shut();
    CHECK_MESSAGE(Prompt(*setup) == DeployPrompt(0, 2), "[pvp-invui-exit-open] " << Prompt(*setup) << "; next, a press lost: its step is confirmed too");
    CutLink(*setup, true);
    TapE(*setup);
    CHECK_MESSAGE(!opens(20), "[pvp-invui-exit-asked] the Match not heard");
    CutLink(*setup, false);
    setup->Frames(60);
    CHECK_MESSAGE((Canvas(*setup).empty() && Prompt(*setup) == DeployPrompt(0, 2)), "[pvp-invui-exit-asked] that Tab is not kept");
    CHECK_MESSAGE(opens(60), "[pvp-invui-exit-answered] lost");
    shut();
    TapE(*setup);
    CHECK_MESSAGE((!opens(60) && Prompt(*setup) == DeployPrompt(1, 2)), "[pvp-invui-exit-asked]");
    CHECK_MESSAGE(opens(60), "[pvp-invui-exit-answered] waiting for the other");
    shut();
    // E, dead at once, and E again while dead (those controls go to no step): the next life's Tab opens it.
    const K::EntityId own = PW::OwnPlayer(setup->Sim());
    const std::uint32_t life = match.Get<PW::PlayerCombat>(own)->lives + 1;
    TapE(*setup);
    KillAt(match, own, 30);
    const auto shown = [&] { return setup->Client().Get<PW::PlayerCombat>(PlayerOf(setup->Client(), 1)); };
    REQUIRE(FramesUntil(*setup, [&] { return shown()->life == sim::LifeState::Dead; }, 30));
    TapE(*setup);
    REQUIRE(FramesUntil(*setup, [&] { return shown()->life == sim::LifeState::Alive && shown()->lives == life; }, 90));
    CHECK_MESSAGE(opens(60), "[pvp-invui-exit-answered] the next life");
}

TEST_CASE("client: stash: a single player opens it at the stash chest, puts away and takes out by dragging; each move written, the rest of the save as it was") {
    StashPageStage stage(PackedStart());
    Setup& setup = *stage.setup;
    K::World& solo = setup.Solo();
    const ItemNotes notes;
    const auto refused = [&] { return PageBinding<std::string>(setup, "inv_refused").value_or("(none)"); };
    // The page: the inventory's screen over the save, the pockets and the worn pack on the left (no weapon slot), the stash
    // on the right; the world goes on.
    CHECK_MESSAGE(RowsOf(setup, "inv_gear") == "[バックパック|バックパック]", "[st-page-open] " << RowsOf(setup, "inv_gear"));
    CHECK_MESSAGE(RowsOf(setup, "inv_pack") == PackRows("ネイラー（12）", "釘 ×40"), "[st-page-open] " << RowsOf(setup, "inv_pack"));
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_worn_shown") == false, "[pvp-pack-stash-page] neither the weapons nor the worn pack's slot");
    CHECK_MESSAGE(RowsOf(setup, "inv_opened") == "[|釘 ×30]", "[st-page-open] " << RowsOf(setup, "inv_opened"));
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_opened_shown") == true, "[st-page-open] the stash's list shows");
    const std::uint64_t openAt = TickOf(solo);
    setup.Frames(10);
    CHECK_MESSAGE(TickOf(solo) > openAt, "[st-page-open] the single player's game goes on at the stash page");
    CHECK_MESSAGE(PC::ReadSave(stage.path).value() == PackedStart(), "[st-page-open] opening the page writes nothing");

    // The Nailer dragged onto the stash's list: put away.
    DragFromTo(setup, RowCentre(setup, "inv_pack_cell", 0), RowCentre(setup, "inv_opened_cell", 0));
    PC::PlayerSave expected = PackedStart();
    std::vector<PW::CarriedItem>& pack = expected.carried[0].contents;
    pack = {{"nail_ammo", "pack_2", 0, 40}};
    expected.stash = {{"nail_ammo", 0, 30}, {"nailer_v2", 12, 0}};
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::ReadSave(stage.path).value() == expected; }), "[st-page-move] put away, written; the record as it was");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_result") == "ネイラー（12） → 倉庫", "[st-page-move] " << RowsOf(setup, "inv_pack"));
    CHECK_MESSAGE(RowsOf(setup, "inv_pack") == PackRows("", "釘 ×40"), "[st-page-move] the lists read again");
    CHECK_MESSAGE(RowsOf(setup, "inv_opened") == "[|釘 ×30][|ネイラー（12）]", "[st-page-move] " << RowsOf(setup, "inv_opened"));
    CHECK_MESSAGE(notes.Last() == "nailer_v2 from pack_1 to the stash done", "[pvp-stash-noted] " << notes.Last());
    CHECK_MESSAGE(refused().empty(), "[pvp-stash-refused-said] a move done: " << refused());

    // A move refused (the stash's box, more than a stack in the file by now): nothing moves, the page says why, the file
    // not written (laid out otherwise than WriteSave lays it out: written again, it would change).
    const std::string good = FileText(stage.path);
    const std::size_t thirty = good.find("30");
    REQUIRE((thirty != std::string::npos && good.find("30", thirty + 1) == std::string::npos));
    const auto put = [&](const std::string& text) {
        std::ofstream out(stage.path, std::ios::binary);
        out << text;
    };
    const std::string relaid = std::string(good).replace(thirty, 2, "61") + "\n  \n";
    put(relaid);
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), RowCentre(setup, "inv_pack_cell", 2));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return refused() == "「nail_ammo」の状態が合いません（count is not from 1 to the item's stack）"; }), "[st-page-refused] " << refused());
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_result") == "", "[pvp-stash-refused-said] said in one place");
    CHECK_MESSAGE(FileText(stage.path) == relaid, "[st-page-refused] what moves nothing writes nothing");
    CHECK_MESSAGE(notes.Last() == "nail_ammo from the stash to pack_3 refused: BadState", "[pvp-stash-noted] " << notes.Last());
    // A click takes it away; the item's description shows in its place.
    ClickAt(setup, RowCentre(setup, "inv_opened_cell", 0));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return refused().empty(); }, 20), "[pvp-stash-refused-said] until the next click: " << refused());
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_result") == "", "[pvp-stash-refused-said] and not said again");
    // Released between two cells, or off the page (no ground at the stash): nothing moves, and the page says so.
    const GYO::Engine::Math::Vec2 left = RowCentre(setup, "inv_pack_cell", 1);
    const GYO::Engine::Math::Vec2 right = RowCentre(setup, "inv_pack_cell", 2);
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), {(left.x + right.x) * 0.5F, left.y});
    setup.Frames(3);
    CHECK_MESSAGE(refused() == "枠の上で離してください", "[pvp-stash-missed] " << refused());
    CHECK_MESSAGE(notes.Last() == "nail_ammo from the stash: released on no slot", "[pvp-stash-noted] " << notes.Last());
    ClickAt(setup, RowCentre(setup, "inv_opened_cell", 0));
    REQUIRE(FramesUntil(setup, [&] { return refused().empty(); }, 20));
    DragFromTo(setup, RowCentre(setup, "inv_pack_cell", 1), OffPage(setup));
    setup.Frames(3);
    CHECK_MESSAGE(refused() == "枠の上で離してください", "[pvp-stash-missed] " << refused());
    CHECK_MESSAGE(FileText(stage.path) == relaid, "[st-page-refused] off the lists: nothing");
    // A stashed item let go over the stash's list: back where it was, nothing said.
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), ElementCentre(setup, "inv_opened_list"));
    setup.Frames(3);
    CHECK_MESSAGE(refused().empty(), "[pvp-stash-missed] over the stash: " << refused());

    // The stash's box dragged onto pack_3: taken out whole into it.
    put(good);
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), RowCentre(setup, "inv_pack_cell", 2));
    pack.push_back({"nail_ammo", "pack_3", 0, 30});
    expected.stash = {{"nailer_v2", 12, 0}};
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::ReadSave(stage.path).value() == expected; }), "[st-page-move] taken out, written");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_result") == "釘 ×30 → バッグ 3", "[st-page-move] " << *PageBinding<std::string>(setup, "inv_result"));
    // The Nailer back into the pack; the stash empty.
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), RowCentre(setup, "inv_pack_cell", 0));
    pack.push_back({"nailer_v2", "pack_1", 12, 0});
    expected.stash.clear();
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::ReadSave(stage.path).value() == expected; }), "[st-page-move] the Nailer taken out");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_result") == "ネイラー（12） → バッグ 1", "[st-page-move]");
    CHECK_MESSAGE(RowsOf(setup, "inv_opened").empty(), "[st-page-move] the stash empty");

    // Esc: the game, its pointer; E again opens it.
    TapEscape(setup);
    CHECK_MESSAGE(Canvas(setup).empty(), "[st-page-close] Esc: the game " << Canvas(setup));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }), "[st-page-close] the game takes the pointer");
    TapE(setup);
    REQUIRE(FramesUntil(setup, [&] { return StashShown(setup); }, 400));
    TapEscape(setup);
    CHECK_MESSAGE(Canvas(setup).empty(), "[st-page-close] Esc: the game " << Canvas(setup));
    // Tab closes it as well.
    TapE(setup);
    REQUIRE(FramesUntil(setup, [&] { return StashShown(setup); }, 400));
    TapTab(setup);
    CHECK_MESSAGE(Canvas(setup).empty(), "[pvp-invui-stash-tab] Tab: the game " << Canvas(setup));
    // E at the merchant opens its talk, not the stash page; E at nothing opens nothing.
    solo.GetMut<PW::PlayerBody>(PW::OwnPlayer(solo))->feet = {14.0F, 0.0F, 6.0F};
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup).empty(); }), "[st-page-open] turned away: " << Prompt(setup));
    TapE(setup);
    setup.Frames(3);
    CHECK_MESSAGE(Canvas(setup).empty(), "[st-page-open] E at nothing opens no page: " << Canvas(setup));
}

TEST_CASE("client: stash: a carried item dragged to another slot of the worn pack and out of it to the stash") {
    StashPageStage stage(PackedStart());
    Setup& setup = *stage.setup;
    const auto carried = [&] { return PC::ReadSave(stage.path).value().carried; };
    REQUIRE_MESSAGE(RowsOf(setup, "inv_pack") == PackRows("ネイラー（12）", "釘 ×40"), RowsOf(setup, "inv_pack"));
    // The pack's box into its third slot.
    DragFromTo(setup, RowCentre(setup, "inv_pack_cell", 1), RowCentre(setup, "inv_pack_cell", 2));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_pack") == PackRows("ネイラー（12）", "", "釘 ×40"); }),
                    "[st-page-carried-move] " << RowsOf(setup, "inv_pack") << " " << *PageBinding<std::string>(setup, "inv_result"));
    CHECK_MESSAGE((carried() == std::vector<PW::CarriedItem>{{"pack_basic", "backpack", 0, 0, {{"nailer_v2", "pack_1", 12, 0}, {"nail_ammo", "pack_3", 0, 40}}}}),
                  "[st-page-carried-move] written");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_result") == "釘 ×40 → バッグ 3", "[st-page-carried-move]");
    // The pack's second item onto the stash (an item inside a container, by its place).
    DragFromTo(setup, RowCentre(setup, "inv_pack_cell", 2), ElementCentre(setup, "inv_opened_list"));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_opened") == "[|釘 ×30][|釘 ×40]"; }), "[st-page-carried-move] " << RowsOf(setup, "inv_opened"));
    CHECK_MESSAGE((carried() == std::vector<PW::CarriedItem>{{"pack_basic", "backpack", 0, 0, {{"nailer_v2", "pack_1", 12, 0}}}}),
                  "[st-page-carried-move] the pack's box put away, the other stays");
}

// J4: the pockets, with no pack worn.
TEST_CASE("client: stash: with no pack worn, the pockets put away and take out; the page shows nothing of a pack") {
    StashPageStage stage(StashStart());
    Setup& setup = *stage.setup;
    CHECK_MESSAGE(OwnRowsOf(setup) == CarriedRows("ネイラー（12）", "釘 ×40"), "[pvp-stash-pockets] " << OwnRowsOf(setup));
    CHECK_MESSAGE((PageBinding<bool>(setup, "inv_no_pack") == false && PageBinding<bool>(setup, "inv_pack_shown") == false), "[pvp-stash-no-pack]");
    PC::PlayerSave expected = StashStart();
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), ElementCentre(setup, "inv_opened_list"));
    expected.carried.pop_back();
    expected.stash.push_back({"nail_ammo", 0, 40});
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::ReadSave(stage.path).value() == expected; }), "[pvp-stash-pockets] put away");
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), RowCentre(setup, "inv_pocket_cell", 4));
    expected.carried.push_back({"nail_ammo", "pocket_5", 0, 30});
    expected.stash.erase(expected.stash.begin());
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::ReadSave(stage.path).value() == expected; }), "[pvp-stash-pockets] taken out");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_result") == "釘 ×30 → 所持品 5", "[pvp-stash-pockets]");
}

// J8: the stash's free cells.
TEST_CASE("client: stash: empty, it shows a page of free cells: an item let go on one is put away; nothing is selected or dragged from one") {
    PC::PlayerSave expected = StashStart();
    expected.stash.clear();
    StashPageStage stage(expected);
    Setup& setup = *stage.setup;
    const auto text = [&](const std::string& binding) { return PageBinding<std::string>(setup, binding).value_or("(none)"); };
    REQUIRE_MESSAGE(ListBinding(setup, "inv_opened")->items.size() == 30U, "[pvp-stash-grid]");
    CHECK_MESSAGE(text("inv_opened_title") == "0 個", "[pvp-stash-count] " << text("inv_opened_title"));
    const std::string before = FileText(stage.path);
    ClickAt(setup, RowCentre(setup, "inv_opened_cell", 5));
    TapKey(setup, I::KeyCode::X);
    setup.Frames(3);
    CHECK_MESSAGE((text("inv_detail_name").empty() && PageBinding<bool>(setup, "inv_drop_shown") == false), "[pvp-stash-free-cell] not selected");
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 5), RowCentre(setup, "inv_pocket_cell", 3));
    setup.Frames(3);
    CHECK_MESSAGE((FileText(stage.path) == before && text("inv_refused").empty()), "[pvp-stash-free-cell] nothing to move");
    // Onto a free cell: put away. From the stash onto one: it stays, nothing said.
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), RowCentre(setup, "inv_opened_cell", 17));
    expected.carried.pop_back();
    expected.stash.push_back({"nail_ammo", 0, 40});
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::ReadSave(stage.path).value() == expected; }), "[pvp-stash-free-cell] put away");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return text("inv_opened_title") == "1 個"; }), "[pvp-stash-count] " << text("inv_opened_title"));
    CHECK_MESSAGE(text("inv_refused").empty(), "[pvp-stash-free-cell] " << text("inv_refused"));
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), RowCentre(setup, "inv_opened_cell", 9));
    setup.Frames(3);
    CHECK_MESSAGE((PC::ReadSave(stage.path).value() == expected && text("inv_refused").empty()), "[pvp-stash-free-cell] " << text("inv_refused"));
}

// J6: a stash of more than a page.
TEST_CASE("client: stash: more than a page: ▶ shows the rest, the 32nd taken out from there; 装備 is not offered; X drops nothing") {
    PC::PlayerSave start;
    start.carried = {{"pack_basic", "backpack", 0, 0}};
    for (std::uint32_t i = 1; i <= 30; ++i) start.stash.push_back({"nail_ammo", 0, i});
    start.stash.push_back({"nailer_v2", 9, 0});
    start.stash.push_back({"nail_ammo", 0, 32});
    StashPageStage stage(start);
    Setup& setup = *stage.setup;
    REQUIRE_MESSAGE(ListBinding(setup, "inv_opened")->items.size() == 30U, "[pvp-invui-pages]");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_opened_page") == std::optional<std::string>("1 / 2"), "[pvp-invui-pages]");
    setup.Frames(2);
    ClickAt(setup, ElementCentre(setup, "inv_opened_next"));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return RowsOf(setup, "inv_opened") == "[|ネイラー（9）][|釘 ×32]"; }), "[pvp-invui-pages] " << RowsOf(setup, "inv_opened"));
    // ◀ goes back, and at the first page stays there.
    const auto turnedTo = [&](const std::string& button, const std::string& page) {
        setup.Frames(2);
        ClickAt(setup, ElementCentre(setup, button));
        setup.Frames(5);
        CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_opened_page") == page, "[pvp-invui-pages] " << button);
    };
    for (int i = 0; i < 2; ++i) turnedTo("inv_opened_prev", "1 / 2");
    turnedTo("inv_opened_next", "2 / 2");
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 1), RowCentre(setup, "inv_pack_cell", 0));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PC::ReadSave(stage.path).value().carried[0].contents == std::vector<PW::CarriedItem>{{"nail_ammo", "pack_1", 0, 32}}; }),
                  "[pvp-invui-pages] the 32nd taken out");
    setup.Frames(3);
    const std::string before = FileText(stage.path);
    ClickAt(setup, RowCentre(setup, "inv_opened_cell", 0));
    const auto selected = [&] { return PageBinding<std::string>(setup, "inv_detail_name").value_or("(none)"); };
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return selected() == "ネイラー（9）"; }), "[pvp-invui-select] " << selected());
    ClickAt(setup, RowCentre(setup, "inv_pack_cell", 1));
    setup.Frames(3);
    CHECK_MESSAGE(selected() == "ネイラー（9）", "[pvp-invui-select] a free slot clicked: it stays selected");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_equip_shown") == false, "[pvp-stash-no-equip] a gun, two weapon slots free but out of sight");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_drop_shown") == false, "[pvp-invui-discard] no ground at the stash");
    TapKey(setup, I::KeyCode::X);
    setup.Frames(5);
    CHECK_MESSAGE(FileText(stage.path) == before, "[pvp-invui-discard] X does nothing");
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), RowCentre(setup, "inv_pack_cell", 1));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PC::ReadSave(stage.path).value().stash.size() == 30U; }), "[pvp-invui-pages] the 31st taken out");
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_opened_page") == std::optional<std::string>("1 / 1"), "[pvp-invui-pages] the last page gone, the one before shows");
}

TEST_CASE("client: stash: a pack of two pages opens at its first and turns; a move done, nothing is selected; an item the game does not know reads as its id") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    std::ranges::find(content->items, "pack_basic", &sim::ItemDefinition::id)->container.push_back({"pack_19", "pack"});
    PC::PlayerSave start = PackedStart();
    start.stash.push_back({"not_an_item", 0, 0});
    StashPageStage stage(start, content);
    Setup& setup = *stage.setup;
    const auto text = [&](const std::string& binding) { return PageBinding<std::string>(setup, binding).value_or("(none)"); };
    CHECK_MESSAGE(text("inv_pack_page") == "1 / 2", "[pvp-invui-pages] " << text("inv_pack_page"));
    setup.Frames(2);
    ClickAt(setup, ElementCentre(setup, "inv_pack_next"));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return text("inv_pack_page") == "2 / 2"; }, 20), "[pvp-invui-pages] " << text("inv_pack_page"));
    ClickAt(setup, ElementCentre(setup, "inv_pack_prev"));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return text("inv_pack_page") == "1 / 2"; }, 20), "[pvp-invui-pages] " << text("inv_pack_page"));
    ClickAt(setup, RowCentre(setup, "inv_opened_cell", 1));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return text("inv_detail_name") == "not_an_item"; }, 20), "[pvp-invui-select] " << text("inv_detail_name"));
    ClickAt(setup, RowCentre(setup, "inv_pack_cell", 1));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return text("inv_detail_name") == "釘 ×40"; }, 20), "[pvp-invui-select] " << text("inv_detail_name"));
    DragFromTo(setup, RowCentre(setup, "inv_pack_cell", 1), RowCentre(setup, "inv_pack_cell", 2));
    REQUIRE(FramesUntil(setup, [&] { return ItemField(ListBinding(setup, "inv_pack")->items[2], "item") == "釘 ×40"; }));
    CHECK_MESSAGE(text("inv_detail_name").empty(), "[pvp-invui-select] moved: its place may name another now: " << text("inv_detail_name"));
    // In Tab, where 装備 is offered for the gun selected: turning the page is not 装備.
    TapEscape(setup);
    REQUIRE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).captured; }));
    OpenInventoryPage(setup);
    ClickAt(setup, RowCentre(setup, "inv_pack_cell", 0));
    REQUIRE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_equip_shown") == true; }));
    const std::string before = FileText(stage.path);
    ClickAt(setup, ElementCentre(setup, "inv_pack_next"));
    REQUIRE(FramesUntil(setup, [&] { return text("inv_pack_page") == "2 / 2"; }, 20));
    CHECK_MESSAGE(FileText(stage.path) == before, "[pvp-wear-tab] a page turned moves nothing");
}

TEST_CASE("client: stash: a save that does not read: the lists empty, the page says why; nothing is written") {
    StashPageStage stage(StashStart());
    {
        std::ofstream broken(stage.path, std::ios::binary);
        broken << "{ not a save";
    }
    // The page read again: Esc, then E.
    TapEscape(*stage.setup);
    REQUIRE(FramesUntil(*stage.setup, [&] { return Prompt(*stage.setup) == kStashPrompt; }));
    TapE(*stage.setup);
    REQUIRE(FramesUntil(*stage.setup, [&] { return StashShown(*stage.setup); }, 400));
    CHECK_MESSAGE(FileText(stage.path) == "{ not a save", "[st-page-unreadable] not written");
    CHECK_MESSAGE(!PageBinding<std::string>(*stage.setup, "inv_result").value_or("").empty(), "[st-page-unreadable] the result says why");
    CHECK_MESSAGE(OwnRowsOf(*stage.setup) == CarriedRows("", ""), "[st-page-unreadable] " << OwnRowsOf(*stage.setup));
    CHECK_MESSAGE(RowsOf(*stage.setup, "inv_opened").empty(), "[st-page-unreadable] " << RowsOf(*stage.setup, "inv_opened"));
}

TEST_CASE("client: stash: a save changed while the page is open: the move is the file's, and what it says and shows is what moved") {
    StashPageStage stage(PackedStart());
    Setup& setup = *stage.setup;
    REQUIRE(RowsOf(setup, "inv_opened") == "[|釘 ×30]");
    // Written behind the page: the stash's box is 55.
    PC::PlayerSave behind = PackedStart();
    behind.stash = {{"nail_ammo", 0, 55}};
    REQUIRE(PC::WriteSave(stage.path, behind).has_value());
    // The box the page shows as 30 dragged onto pack_3: the file's 55 go.
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), RowCentre(setup, "inv_pack_cell", 2));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PageBinding<std::string>(setup, "inv_result") == "釘 ×55 → バッグ 3"; }),
                  "[st-page-behind] " << *PageBinding<std::string>(setup, "inv_result"));
    CHECK_MESSAGE(RowsOf(setup, "inv_opened").empty(), "[st-page-behind] the stash the move left");
    CHECK_MESSAGE(RowsOf(setup, "inv_pack") == PackRows("ネイラー（12）", "釘 ×40", "釘 ×55"), "[st-page-behind] " << RowsOf(setup, "inv_pack"));
}

TEST_CASE("client: stash: another item at the place by now: the page says the one shown is gone, and the save is not written") {
    StashPageStage stage(PackedStart());
    Setup& setup = *stage.setup;
    REQUIRE(RowsOf(setup, "inv_opened") == "[|釘 ×30]");
    PC::PlayerSave behind = PackedStart();
    behind.stash = {{"nailer_v2", 7, 0}};
    REQUIRE(PC::WriteSave(stage.path, behind).has_value());
    const std::string before = FileText(stage.path);
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), RowCentre(setup, "inv_pack_cell", 2));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PageBinding<std::string>(setup, "inv_refused") == "選んだ物がありません"; }),
                  "[pvp-stash-gone-said] " << *PageBinding<std::string>(setup, "inv_refused"));
    CHECK_MESSAGE(FileText(stage.path) == before, "[pvp-stash-gone-said] not written");
}

TEST_CASE("client: stash: where the stage takes the carried items (written back when the game ends), the stash page moves nothing") {
    auto taking = std::make_shared<PW::GameContent>(*ShippedContent());
    for (PW::StageContent& place : taking->rules.stages) {
        if (place.id == "safehouse") place.layer.tables.entry.carried = sim::CarriedEntry::Taken;
    }
    StashPageStage stage(PackedStart(), taking);
    const std::string before = FileText(stage.path);
    DragFromTo(*stage.setup, RowCentre(*stage.setup, "inv_pack_cell", 0), RowCentre(*stage.setup, "inv_opened_cell", 0));
    CHECK_MESSAGE(FramesUntil(*stage.setup, [&] { return PageBinding<std::string>(*stage.setup, "inv_refused") == "ここでは使えません"; }),
                  "[st-page-carried-stage] " << *PageBinding<std::string>(*stage.setup, "inv_refused"));
    DragFromTo(*stage.setup, RowCentre(*stage.setup, "inv_opened_cell", 0), RowCentre(*stage.setup, "inv_pack_cell", 2));
    stage.setup->Frames(3);
    CHECK_MESSAGE(FileText(stage.path) == before, "[st-page-carried-stage] the save not written");
}

TEST_CASE("client: stash: in a multiplayer safehouse the page moves the own save's items; the Match's player then wears them") {
    TempDirectory directory;
    PC::PlayerSave start = MultiSave();
    start.carried = PackedStart().carried;
    start.stash = StashStart().stash;
    WriteStart(directory, start);
    const std::string path = PC::SavePath(directory.Utf8());
    auto setup = std::make_unique<Setup>(1, 4, SafehouseArena(), std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0,
                                         std::function<void(PC::ClientStart&)>{}, nullptr, ShippedContent(), 0, nullptr,
                                         [stage = SafehouseStage()](PW::WorldOptions& options) {
                                             HandInMatch()(options);
                                             options.stage = stage;
                                         });
    setup->Shown();
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PW::OwnPlayer(setup->Sim());
    REQUIRE(own != 0);
    // Looking along +Z (the view turned there) from z 9.3, the view turned down.
    REQUIRE(TurnTo(*setup, match, own, 0.0F));
    match.GetMut<PW::PlayerBody>(own)->feet = {14.0F, 0.0F, 9.3F};
    LookAtStash(*setup);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return Prompt(*setup) == kStashPrompt; }), "[st-page-multi] " << Prompt(*setup));
    const PW::GameRules& rules = *match.Resource<PW::GameRules>();
    const auto held = [&] { return PW::CarriedOf(rules, match, match, match, own); };
    const auto saved = PC::ReadSave(path);
    REQUIRE(saved.has_value());
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return held() == saved->carried; }), "[pvp-wear-stash] the save's items worn");
    TapE(*setup);
    REQUIRE(FramesUntil(*setup, [&] { return StashShown(*setup); }, 400));
    const bool said = WearSaid([&] {
        DragFromTo(*setup, RowCentre(*setup, "inv_pack_cell", 0), RowCentre(*setup, "inv_opened_cell", 0));
        setup->Frames(2);
    });
    CHECK_MESSAGE(said, "[pvp-wear-stash] the new list said");
    const auto moved = PC::ReadSave(path);
    REQUIRE(moved.has_value());
    CHECK_MESSAGE((moved->carried == std::vector<PW::CarriedItem>{{"pack_basic", "backpack", 0, 0, {{"nail_ammo", "pack_2", 0, 40}}}}), "[st-page-multi] the Nailer put away");
    PC::PlayerSave rest = *moved;
    rest.carried = saved->carried;
    rest.stash = saved->stash;
    CHECK_MESSAGE(rest == *saved, "[st-page-multi] the rest of the save as it was");
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return held() == moved->carried; }), "[pvp-wear-stash] the Match's player wears what is left");
    CHECK_MESSAGE(PC::ReadSave(path).value() == *moved, "[pvp-wear-stash] worn, and nothing written back");
    TapEscape(*setup);
    CHECK_MESSAGE(Canvas(*setup).empty(), "[st-page-multi] Esc: the game " << Canvas(*setup));
    CHECK_MESSAGE(setup->Screen().screen == PC::Screen::MultiGame, "[st-page-multi] the game goes on");
}

// The safehouse's ways between the stash and the hand (pvp-safehouse-body declaration 4.4, J2, J3, J14), the save as given.
namespace {

struct WornStage {
    TempDirectory directory;
    std::string path;
    std::unique_ptr<Setup> setup;
    bool multi = false;
    K::EntityId own = 0;
    WornStage(const bool overNet, const PC::PlayerSave& save) : multi(overNet) {
        path = PC::SavePath(directory.Utf8());
        if (multi) {
            // It writes a save of its own; this one is read once the game has connected.
            setup = SafehouseGame(directory, ShippedContent());
            WriteStart(directory, save);
            setup->Shown();
            own = PW::OwnPlayer(setup->Sim());
            REQUIRE(own != 0);
            REQUIRE(TurnTo(*setup, World(), own, 0.0F));
        } else {
            WriteStart(directory, save);
            setup = std::make_unique<Setup>(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
            SoloSafehouse(*setup);
            own = PW::OwnPlayer(setup->Solo());
            REQUIRE(own != 0);
        }
        World().GetMut<PW::PlayerBody>(own)->feet = multi ? kMultiAtStash : kSoloAtStash;
        LookAtStash(*setup);
    }
    // The authority's.
    K::World& World() { return multi ? GameWorld(*setup->match) : setup->Solo(); }
    std::vector<PW::CarriedItem> Worn() { return PW::CarriedOf(World(), own); }
    PC::PlayerSave Save() { return ReadBack(directory); }
    // The slot of the weapon in hand (0: the fists), any change of it over.
    std::uint32_t Hand() {
        const auto& hand = [&]() -> const PW::ActiveItem& { return *World().Get<PW::ActiveItem>(own); };
        REQUIRE(FramesUntil(*setup, [&] { return !hand().Changing(); }));
        return hand().slot;
    }
    // The save says what the World's player wears, and nothing lies on the ground.
    void CheckWorn(const std::string& after) {
        // The save's list in the slots' order, as what is worn is listed.
        const auto said = [&] { return PW::WornList(*World().Resource<PW::GameRules>(), 1, Save().carried); };
        CHECK_MESSAGE(FramesUntil(*setup, [&] { return Worn() == said(); }), "[pvp-wear-way] worn: " << after);
        CHECK_MESSAGE(said().size() == Save().carried.size(), "[pvp-wear-way] all of it: " << after);
        setup->Frames(5);
        std::size_t ground = 0;
        for (const K::EntityId id : World().Entities()) ground += World().Get<PW::Item>(id) != nullptr && World().Get<PW::OnGround>(id) != nullptr ? 1 : 0;
        CHECK_MESSAGE(ground == 0, "[pvp-wear-ground] " << after);
    }
    void OpenStash() {
        REQUIRE(FramesUntil(*setup, [&] { return Prompt(*setup) == kStashPrompt && PC::StatusOf(setup->Client()).captured; }));
        TapE(*setup);
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return StashShown(*setup); }, 400), Canvas(*setup));
        setup->Frames(3);
    }
    void OpenTab() {
        REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).captured; }));
        OpenInventoryPage(*setup);
    }
    void Leave() {
        TapEscape(*setup);
        REQUIRE(Canvas(*setup).empty());
    }
};

} // namespace

TEST_CASE("client: worn save: a gun from the stash into the pack, 装備 in Tab, the gun in hand; back into the pack, the fists; and into the stash again") {
    bool overNet = false;
    SUBCASE("single player") {}
    SUBCASE("a Match") { overNet = true; }
    PC::PlayerSave start;
    start.carried = {{"pack_basic", "backpack", 0, 0}};
    start.stash = {{"nailer_v2", 9, 0}, {"patchwood_ak", 30, 0}};
    WornStage stage(overNet, start);
    Setup& setup = *stage.setup;
    stage.CheckWorn("come in");
    CHECK_MESSAGE(stage.Hand() == 0U, "[pvp-wear-way] nothing to hold: the fists");
    stage.OpenStash();
    DragFromTo(setup, RowCentre(setup, "inv_opened_cell", 0), RowCentre(setup, "inv_pack_cell", 0));
    stage.CheckWorn("taken out into the pack");
    CHECK_MESSAGE((stage.Save().carried == std::vector<PW::CarriedItem>{{"pack_basic", "backpack", 0, 0, {{"nailer_v2", "pack_1", 9, 0}}}}), "[pvp-wear-way] in the pack");
    CHECK_MESSAGE(stage.Hand() == 0U, "[pvp-wear-way] in the pack, not in hand");
    stage.Leave();

    stage.OpenTab();
    CHECK_MESSAGE(RowsOf(setup, "inv_pack") == PackRows("ネイラー（9）", ""), "[pvp-wear-tab] " << RowsOf(setup, "inv_pack"));
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_opened_shown") == false, "[pvp-wear-tab] no stash there");
    ClickAt(setup, RowCentre(setup, "inv_pack_cell", 0));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_equip_shown") == true; }), "[pvp-wear-tab] 装備 offered");
    ClickAt(setup, ElementCentre(setup, "inv_equip"));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return OwnRowsOf(setup) == CarriedRows("ネイラー（9）", "", "", "", "バックパック"); }), "[pvp-wear-tab] " << OwnRowsOf(setup));
    stage.CheckWorn("equipped");
    stage.Leave();
    CHECK_MESSAGE(FramesUntil(setup, [&] { return stage.Hand() == 1U; }, 5), "[pvp-wear-way] the gun in hand");

    // The fists again once it is in the pack; from there the stash page puts it away.
    stage.OpenTab();
    DragFromTo(setup, RowCentre(setup, "inv_weapon_cell", 0), RowCentre(setup, "inv_pack_cell", 2));
    stage.CheckWorn("back into the pack");
    CHECK_MESSAGE(stage.Hand() == 0U, "[pvp-wear-way] put into the pack: the fists");
    stage.Leave();
    stage.OpenStash();
    DragFromTo(setup, RowCentre(setup, "inv_pack_cell", 2), ElementCentre(setup, "inv_opened_list"));
    stage.CheckWorn("put away");
    CHECK_MESSAGE((stage.Save().carried == start.carried && stage.Save().stash == std::vector<PC::StashedItem>{{"patchwood_ak", 30, 0}, {"nailer_v2", 9, 0}}),
                  "[pvp-wear-way] both guns in the stash");
}

TEST_CASE("client: worn save: the connection lost, and the game joined again from the lobby: the player wears the save as it is by then, nothing lost or made twice") {
    TempDirectory directory;
    // One of its items the rules refuse: what is worn is not the save's list, so writing it back would show.
    const PC::PlayerSave start = MultiSave();
    WriteStart(directory, start);
    const std::string before = FileText(PC::SavePath(directory.Utf8()));
    const auto content = HoldContent(30.0);
    Setup setup(1, 4, SafehouseArena(), std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0, QuickReconnect, nullptr, content, 0, content,
                [stage = SafehouseStage()](PW::WorldOptions& options) {
                    HandInMatch()(options);
                    options.stage = stage;
                });
    K::World& match = GameWorld(*setup.match);
    const auto wears = [&](const std::vector<PW::CarriedItem>& carried) { return PW::WornList(*match.Resource<PW::GameRules>(), 1, carried); };
    REQUIRE(FramesUntil(setup, [&] { return PlayerOf(match, 1) != 0 && PC::StatusOf(setup.Client()).playing; }, 2000));
    const K::EntityId player = PlayerOf(match, 1);
    REQUIRE(wears(start.carried) != start.carried);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PW::CarriedOf(match, player) == wears(start.carried); }, 200), "[pvp-wear-resume] worn");
    // No hand-in, so no entry in the save to join again by (ResumeMatch): the lobby.
    CutLink(setup, true);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }, 400), "[pvp-wear-resume] the connection lost");
    CHECK_MESSAGE(FileText(PC::SavePath(directory.Utf8())) == before, "[pvp-wear-resume] the save as it was");
    const auto away = PC::PutAwayInSave(PC::SavePath(directory.Utf8()), *match.Resource<PW::GameRules>(), std::vector<std::size_t>{0}, start.carried[0].item);
    REQUIRE((away.has_value() && !away->refused));
    CutLink(setup, false);
    setup.Client().ResourceMut<PC::ScreenRequest>()->next = GameScreen();
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::MultiGame && PC::StatusOf(setup.Client()).playing; }, 2000),
                    "[pvp-wear-resume] " << setup.Screen().status);
    CHECK_MESSAGE(PlayerOf(match, 1) == player, "[pvp-wear-resume] the same player");
    const std::vector<PW::CarriedItem> now = wears(away->save.carried);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PW::CarriedOf(match, player) == now; }, 400), "[pvp-wear-resume] worn as the save is now");
    CHECK_MESSAGE(MatchItems(setup) == now.size(), "[pvp-wear-resume] each once: " << MatchItems(setup));
    CHECK_MESSAGE((ReadBack(directory).carried == away->save.carried && ReadBack(directory).stash == away->save.stash), "[pvp-wear-resume] nothing written back");
}

TEST_CASE("client: stash: what the merchant gives with no pack worn is in sight at the stash, in the pockets") {
    WornStage stage(false, EmptyHanded());
    Setup& setup = *stage.setup;
    const auto turnDown = [&](const float by) { setup.Next().motions.push_back(I::MouseMotion{{0.0F, by / 0.0025F}, {}}); };
    turnDown(-0.7F);
    stage.World().GetMut<PW::PlayerBody>(stage.own)->feet = kSoloAtMerchant;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == kMerchantPrompt; }), Prompt(setup));
    TapE(setup);
    PressOn(setup, "talk");
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "shop"); }, 400));
    PressOn(setup, "shop");
    stage.Leave();
    turnDown(0.7F);
    stage.World().GetMut<PW::PlayerBody>(stage.own)->feet = kSoloAtStash;
    stage.OpenStash();
    CHECK_MESSAGE(OwnRowsOf(setup) == CarriedRows("ネイラー（12）", "釘 ×60", "釘 ×60"), "[pvp-stash-merchant] " << OwnRowsOf(setup));
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_placed") == true, "[pvp-stash-merchant] the pockets show");
}

TEST_CASE("client: worn save: X in the safehouse's Tab puts the item selected into the stash, with no pack too, and a drag off the page moves nothing; a pack is put away only empty, changed in Tab for another with what is in each, and worn from the stash by way of a pocket") {
    bool overNet = false;
    SUBCASE("single player") {}
    SUBCASE("a Match") { overNet = true; }
    PC::PlayerSave start = StashStart();
    start.carried.push_back({"nail_ammo", "pocket_3", 0, 12});
    WornStage stage(overNet, start);
    Setup& setup = *stage.setup;
    stage.CheckWorn("come in");
    CHECK_MESSAGE(stage.Hand() == 1U, "[pvp-wear-x] the save's gun in hand");
    stage.OpenTab();
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_drop_shown") == false, "[pvp-wear-x] nothing selected");
    ClickAt(setup, RowCentre(setup, "inv_weapon_cell", 0));
    REQUIRE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_drop_shown") == true; }));
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_drop_label") == "倉庫へ", "[pvp-wear-x] X says where it goes");
    TapKey(setup, I::KeyCode::X);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return stage.Save().stash.size() == 2; }, 30), "[pvp-wear-x] the gun into the stash");
    CHECK_MESSAGE((stage.Save().stash.back() == PC::StashedItem{"nailer_v2", 12, 0}), "[pvp-wear-x] with its rounds");
    TapKey(setup, I::KeyCode::X);
    setup.Frames(3);
    CHECK_MESSAGE(stage.Save().stash.size() == 2, "[pvp-wear-x] nothing selected any more: X again does nothing");
    stage.CheckWorn("the gun put away");
    CHECK_MESSAGE(stage.Hand() == 0U, "[pvp-wear-x] the fists");
    const PC::PlayerSave before = stage.Save();
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), OffPage(setup));
    setup.Frames(3);
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_refused") == "枠の上で離してください", "[pvp-wear-off-page] said");
    CHECK_MESSAGE(stage.Save() == before, "[pvp-wear-off-page] nothing moves");
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), RowCentre(setup, "inv_weapon_cell", 1));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PageBinding<std::string>(setup, "inv_refused") == "その枠には入らない"; }, 30), "[pvp-wear-wrong-kind] said");
    CHECK_MESSAGE(stage.Save() == before, "[pvp-wear-wrong-kind] nothing moves");
    ClickAt(setup, RowCentre(setup, "inv_pocket_cell", 0));
    setup.Frames(2);
    TapKey(setup, I::KeyCode::X);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return stage.Save().stash.size() == 3; }, 30), "[pvp-wear-x] a box into the stash");
    CHECK_MESSAGE((stage.Save().carried == std::vector<PW::CarriedItem>{{"nail_ammo", "pocket_3", 0, 12}}), "[pvp-wear-x] the other box stays");
    stage.CheckWorn("a box put away");
    stage.Leave();

    // A pack with a gun and a box in it, another with a box in a pocket: X with the pack worn selected: refused, and said.
    PC::PlayerSave packed = PackedStart();
    packed.carried.push_back({"pack_basic", "pocket_3", 0, 0, {{"nail_ammo", "pack_1", 0, 7}}});
    packed.stash.push_back({"pack_basic", 0, 0, {{"nail_ammo", "pack_1", 0, 3}}});  // of a save of before
    REQUIRE(PC::WriteSave(stage.path, packed).has_value());
    stage.OpenTab();
    const auto refused = [&] { return PageBinding<std::string>(setup, "inv_refused").value_or("(none)"); };
    const std::string full = "先に中身を全部出さないと動かせない";
    const auto drag = [&](const std::string& from, const std::size_t at, const std::string& to, const std::size_t into, const std::string& slot) {
        DragFromTo(setup, RowCentre(setup, from, at), RowCentre(setup, to, into));
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return std::ranges::any_of(stage.Save().carried, [&](const PW::CarriedItem& each) { return each.slot == slot; }); }, 30), slot);
        setup.Frames(3);
    };
    CHECK_MESSAGE((FirstCellAt(setup, "inv_pocket_cell") == kPocketAlone && FirstCellAt(setup, "inv_pack_cell") == kPackAlone), "[pvp-pack-still] nothing opened");
    const auto put = [&] {
        ClickAt(setup, RowCentre(setup, "inv_gear_cell", 0));
        REQUIRE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_drop_shown") == true; }));
        TapKey(setup, I::KeyCode::X);
    };
    put();
    CHECK_MESSAGE(FramesUntil(setup, [&] { return refused() == full; }, 30), "[pvp-wear-x-pack] " << refused());
    CHECK_MESSAGE(stage.Save() == packed, "[pvp-pack-not-empty] nothing moves");
    // What is in the pack of a slot of the save's (none: no pack there).
    const auto inside = [&](const std::string& slot) {
        const PC::PlayerSave save = stage.Save();
        const auto found = std::ranges::find(save.carried, slot, &PW::CarriedItem::slot);
        return found != save.carried.end() && found->item == "pack_basic" ? std::optional(found->contents) : std::nullopt;
    };
    const auto gunAndBox = packed.carried[0].contents;
    const auto box = packed.carried[1].contents;
    // Changed for the one in the pocket in one drag, each with what is in it; the page says so of the one not worn.
    drag("inv_pocket_cell", 2, "inv_gear_cell", 0, "backpack");
    CHECK_MESSAGE((inside("backpack") == box && inside("pocket_3") == gunAndBox), "[pvp-pack-full-pocket] changed over: " << refused());
    CHECK_MESSAGE(RowsOf(setup, "inv_pack") == PackRows("釘 ×7", ""), "[pvp-pack-full-pocket] " << RowsOf(setup, "inv_pack"));
    stage.CheckWorn("the packs changed over");
    // The tooltip over a cell.
    const auto tip = [&](const std::string& list, const std::size_t at) {
        setup.Next().moves.push_back(I::CursorMoved{RowCentre(setup, list, at), {}});
        setup.Frames(2);
        static_cast<void>(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_tip_shown") == true; }));
        return PageBinding<std::string>(setup, "inv_tip_text").value_or("");
    };
    CHECK_MESSAGE(tip("inv_pocket_cell", 2) == "バックパック\n中身あり", "[pvp-pack-holds-said] in a pocket");
    // The one worn into a free pocket, the other put on.
    drag("inv_gear_cell", 0, "inv_pocket_cell", 1, "pocket_2");
    CHECK_MESSAGE((inside("pocket_2") == box && PageBinding<bool>(setup, "inv_no_pack") == true), "[pvp-pack-full-pocket] taken off");
    stage.CheckWorn("a pack with items in it taken off");
    drag("inv_pocket_cell", 2, "inv_gear_cell", 0, "backpack");
    CHECK_MESSAGE((inside("backpack") == gunAndBox && inside("pocket_2") == box), "[pvp-pack-full-pocket] the other put on");
    drag("inv_pocket_cell", 1, "inv_pocket_cell", 2, "pocket_3");
    // Emptied: into a pocket, where it shows no slots; worn again; X puts it away.
    drag("inv_pack_cell", 0, "inv_weapon_cell", 0, "primary");
    drag("inv_pack_cell", 1, "inv_pocket_cell", 0, "pocket_1");
    drag("inv_gear_cell", 0, "inv_pocket_cell", 1, "pocket_2");
    CHECK_MESSAGE((PageBinding<bool>(setup, "inv_no_pack") == true && RowsOf(setup, "inv_pack").empty()), "[pvp-pack-closed] " << RowsOf(setup, "inv_pack"));
    stage.CheckWorn("the pack in a pocket");
    CHECK_MESSAGE(tip("inv_pocket_cell", 1) == "バックパック", "[pvp-pack-holds-said] not of an empty one in a pocket, others beside it");
    drag("inv_pocket_cell", 1, "inv_gear_cell", 0, "backpack");
    CHECK_MESSAGE(RowsOf(setup, "inv_pack") == PackRows("", ""), "[pvp-pack-pocket] worn again");
    put();
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return stage.Save().stash.size() == 3U; }, 30), "[pvp-wear-x-pack] empty: put away");
    CHECK_MESSAGE((stage.Save().stash.back() == PC::StashedItem{"pack_basic", 0, 0}), "[pvp-wear-x-pack]");
    stage.CheckWorn("the pack put away");
    stage.Leave();
    // From the stash into a pocket; worn in Tab.
    stage.OpenStash();
    CHECK_MESSAGE((tip("inv_opened_cell", 1) == "バックパック\n中身あり" && tip("inv_opened_cell", 2) == "バックパック"), "[pvp-pack-holds-said] in the stash, and not of an empty one");
    drag("inv_opened_cell", 2, "inv_pocket_cell", 3, "pocket_4");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_pack_shown") == false, "[pvp-pack-stash-page] carried, not worn");
    stage.Leave();
    stage.OpenTab();
    drag("inv_pocket_cell", 3, "inv_gear_cell", 0, "backpack");
    stage.CheckWorn("the pack from the stash");
    stage.Leave();
    stage.OpenStash();
    CHECK_MESSAGE((FirstCellAt(setup, "inv_pocket_cell") == kPocketOpened && FirstCellAt(setup, "inv_pack_cell") == kPackOpened), "[pvp-pack-still] the stash");
}

TEST_CASE("client: worn save: another list in the file by now: a move refused shows and wears it, and nothing is selected any more") {
    WornStage stage(false, StashStart());
    Setup& setup = *stage.setup;
    stage.OpenTab();
    ClickAt(setup, RowCentre(setup, "inv_pocket_cell", 0));
    REQUIRE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_drop_shown") == true; }));
    // Written behind the page: the nails' place in the list is a gun's now.
    PC::PlayerSave behind = StashStart();
    behind.carried = {{"nailer_v2", "primary", 12, 0}, {"patchwood_ak", "secondary", 7, 0}};
    REQUIRE(PC::WriteSave(stage.path, behind).has_value());
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), RowCentre(setup, "inv_pocket_cell", 2));
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageBinding<std::string>(setup, "inv_refused") == "選んだ物がありません"; }), "[pvp-wear-behind] refused");
    stage.CheckWorn("refused, the list another by now");
    CHECK_MESSAGE(PageBinding<bool>(setup, "inv_drop_shown") == false, "[pvp-wear-behind] the gun is not selected for the nails");
    TapKey(setup, I::KeyCode::X);
    setup.Frames(3);
    CHECK_MESSAGE(stage.Save() == behind, "[pvp-wear-behind] X puts nothing away");
}

// A name longer than the overlay's row is cut at the row's end (gyo.ui has no overflow): the driver has its own line,
// so it is seen whatever the name.
TEST_CASE("client: the performance overlay's GPU lines: the name alone, the driver a line of its own") {
    const std::vector<PO::PerformanceOverlayLine> lines = PC::GpuLines("NVIDIA GeForce RTX 4070 Laptop GPU", "direct3d12");
    const std::vector<PO::PerformanceOverlayLine> expected{{"NVIDIA GeForce RTX 4070 Laptop GPU", ""}, {"Driver", "direct3d12"}};
    CHECK_MESSAGE(lines == expected, "[ol-gpu-driver-line] " << lines.size());
    const std::vector<PO::PerformanceOverlayLine> unnamed = PC::GpuLines("", "vulkan");
    REQUIRE(unnamed.size() == 2);
    CHECK_MESSAGE(unnamed[0].label == "?", "[ol-gpu-unnamed] " << unnamed[0].label);
}

// The Match moves on to the next leg of its expedition while a whole Client plays it (safehouse phase 2 E2-e, E2-f):
// a content with an expedition of the test's own (the shipped safehouse, then a leg of the test's), the Match on it, the
// own Client on its first leg and the other Client (the world tests' client World, user 2) following as the test says.
namespace {

// A multiplayer game on the first leg of an expedition of the test's own (the shipped safehouse, then the leg next, then
// the safehouse again; survival: each sets off alone), its save as
// MultiSave() in directory. The Match's program moves on after each of its frames; the other Client's World is built
// again on the leg its World says (world::LegFollow::moveTo: told the Match's World was replaced and that World's leg,
// WorldLeg), as a Client that follows does.
struct LegsGame {
    std::shared_ptr<const PW::GameContent> content;
    std::shared_ptr<PW::ExpeditionProgress> progress;
    std::shared_ptr<Leg> otherLeg = std::make_shared<Leg>(Leg{SafehouseArena(), SafehouseStage()});
    // What the other Client was told.
    std::shared_ptr<LegsTold> otherTold = std::make_shared<LegsTold>();
    std::unique_ptr<Setup> setup;
    explicit LegsGame(const TempDirectory& directory, const Leg next) {
        WriteStart(directory, MultiSave());
        auto [legs, expedition] = WithExpedition(ShippedContent(), {Leg{SafehouseArena(), SafehouseStage()}, next});
        content = std::move(legs);
        progress = std::make_shared<PW::ExpeditionProgress>(PW::ExpeditionProgress{expedition, 0, {}});
        setup = std::make_unique<Setup>(1, 4, SafehouseArena(), std::nullopt, directory.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 0,
                                        std::function<void(PC::ClientStart&)>{}, nullptr, content, Survival(), nullptr,
                                        [progress = progress](PW::WorldOptions& options) {
                                            HandInMatch()(options);
                                            options.expedition = progress;
                                        });
        setup->other = BuildClient(content, std::make_shared<N::MemoryLink>(setup->second.second), 2, [c = setup->clock] { return *c; },
                                   SafehouseArena(), Survival(), NotingLegs(otherTold), SafehouseStage(), LegOf(otherLeg));
        setup->afterMatchFrame = [this] { REQUIRE(static_cast<bool>(PW::MoveOnToNextLeg(*setup->match, *content, *progress))); };
        setup->afterOtherFrame = [this] {
            const PW::LegFollow* follow = GameWorld(*setup->other).Resource<PW::LegFollow>();
            if (follow == nullptr || !follow->moveTo) return;
            const std::optional<Leg> next = LegNamed(*content, *follow->moveTo);
            REQUIRE(next.has_value());
            *otherLeg = *next;
            REQUIRE(static_cast<bool>(setup->other->ReplaceWorld("Game", {})));
        };
    }
    K::World& Match() { return GameWorld(*setup->match); }
    // The connection the Client holds: its id and the handshake's salt (a new connection has another salt; the id may
    // be the same one again). None: not accepted.
    std::optional<std::pair<std::uint32_t, std::uint64_t>> Connection() {
        const N::ClientSession* session = setup->client->Buffer().Find<N::NetService>()->Client();
        if (session == nullptr || !session->Accepted()) return std::nullopt;
        return std::pair{session->Accepted()->connectionId, session->Accepted()->salt};
    }
    // Both players at the gate, the other looking at it, ready to go on and ready (as a loaded Client says), each set off
    // by the gate's prompt: the own player by E, the other by its input.
    PW::PlayerInput AtGate() {
        const K::EntityId own = PW::OwnPlayer(setup->Sim());
        const K::EntityId other = PlayerOf(Match(), 2);
        REQUIRE((own != 0 && other != 0));
        REQUIRE(TurnTo(*setup, Match(), own, 0.0F));
        Match().GetMut<PW::PlayerBody>(own)->feet = kAtGateEnd;
        Match().GetMut<PW::PlayerBody>(other)->feet = kAtGateSide;
        PW::PlayerInput look = OtherLooking(true);
        look.Hold(PW::kHoldReady, true);
        setup->otherInput = look;
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return Prompt(*setup) == kDeployPrompt; }), "at the gate: " << Prompt(*setup));
        return look;
    }
};

} // namespace

TEST_CASE("client: legs: both Clients follow the Match to its next leg on their connections; the loading screen covers it; the leg starts once both are ready") {
    TempDirectory directory;
    const auto training = ShippedContent()->FindStage("training");
    REQUIRE(training.has_value());
    LegsGame game(directory, Leg{BareArena(), *training});
    Setup& setup = *game.setup;
    setup.Shown();
    const PW::PlayerInput look = game.AtGate();
    const auto before = game.Connection();
    REQUIRE(before.has_value());
    REQUIRE(setup.Screen().entry.has_value());
    const std::uint64_t request = setup.Screen().entry->request;
    const std::uint64_t matchId = game.Match().Resource<PW::MatchInfo>()->matchId;

    // The other sets off and is ready: the own player has not set off, so the Match stays on this leg (Q-E2-1 A).
    OtherUsesGate(setup, look);
    setup.Frames(30);
    CHECK_MESSAGE(game.progress->leg == 0, "[pvp-legs-each-wait] one of two set off and ready: no next leg yet");
    CHECK_MESSAGE(game.Match().Alive(PlayerOf(game.Match(), 2)), "[pvp-legs-no-end-round] and his game does not end");
    CHECK(setup.Screen().screen == PC::Screen::MultiGame);

    // The own player sets off; once his cutscene is over and he is ready, the Match moves on, and the Client follows.
    const std::uint32_t epochBefore = setup.Sim().Resource<N::NetReplicaState>()->epoch;
    const int cutscene = GateCutsceneFrames(setup, setup.Sim());
    TapE(setup);
    const std::string corners = ShippedContent()->arenas[BareArena()].id;
    std::set<PC::Screen> screens;
    std::optional<int> movedAt;
    std::optional<int> followedAt;
    bool loadingShown = false;
    bool said = false;
    std::uint64_t rejected = 0;
    const int most = cutscene + kNextLoadFrames + kDepartureMargin + 2000;
    for (int frame = 0; frame < most && !(followedAt && PC::StatusOf(setup.Client()).started && PC::StatusOf(setup.Client()).ready); ++frame) {
        setup.Frame();
        screens.insert(setup.Screen().screen);
        if (!movedAt && game.progress->leg == 1) movedAt = frame;
        if (!followedAt && setup.Screen().arena == corners) followedAt = frame;
        if (followedAt) loadingShown = loadingShown || LoadingShown(setup);
        if (followedAt) said = said || !setup.Screen().status.empty();
        if (!followedAt) rejected = setup.Sim().Resource<N::NetReplicaState>()->drops[static_cast<std::size_t>(N::ReplicaDrop::SpawnRejected)];
    }
    REQUIRE_MESSAGE(movedAt.has_value(), "[pvp-legs-match-moves] both set off and ready: the Match moves on");
    REQUIRE_MESSAGE(followedAt.has_value(), "[pvp-legs-client-follows] the Client follows to the next leg");
    MESSAGE("[pvp-legs-client-follows] the Match moved on at frame " << *movedAt << ", the Client followed at " << *followedAt
                                                                     << "; spawns refused by the older Sim World " << rejected);
    const std::set<PC::Screen> game1{PC::Screen::MultiGame};
    CHECK_MESSAGE(screens == game1, "[pvp-legs-client-no-lobby] no other screen (no lobby)");
    CHECK_MESSAGE(!said, "[pvp-legs-client-no-lobby] nothing is said once it follows: " << setup.Screen().status);
    CHECK_MESSAGE(setup.Screen().arena == corners, "[pvp-legs-client-follows] the leg's arena");
    CHECK_MESSAGE(setup.Screen().stage == "training", "[pvp-legs-client-follows] the leg's stage");
    CHECK_MESSAGE(game.Connection() == before, "[pvp-legs-client-connection] on its connection");
    CHECK_MESSAGE((setup.Screen().entry.has_value() && setup.Screen().entry->request == request), "[pvp-legs-client-entry] with its entry");
    CHECK_MESSAGE(rejected == 0, "[pvp-legs-client-rejected] the older World refused no spawn of the newer");
    CHECK_MESSAGE(setup.Sim().Resource<N::NetReplicaState>()->epoch == epochBefore + 1,
                  "[pvp-legs-client-once] the Client builds its game once on the next leg (its map read once)");
    CHECK_MESSAGE(loadingShown, "[pvp-legs-client-loading] the loading screen covers the leg's loading");
    REQUIRE_MESSAGE((PC::StatusOf(setup.Client()).started && PC::StatusOf(setup.Client()).ready), "[pvp-legs-start] the leg starts");
    CHECK_MESSAGE(game.Match().Resource<PW::MatchInfo>()->phase == PW::MatchPhase::Playing, "[pvp-legs-start] once both are ready");
    CHECK_MESSAGE(game.Match().Resource<PW::MatchInfo>()->matchId == matchId, "[pvp-legs-match-id] the same match");
    CHECK_MESSAGE(PW::OwnPlayer(setup.Sim()) == PlayerOf(game.Match(), 1), "[pvp-legs-client-follows] its own player is the Match's");
    CHECK_MESSAGE(PlayerOf(GameWorld(*setup.other), 2) == PlayerOf(game.Match(), 2), "[pvp-legs-client-follows] and the other's");
    CHECK_MESSAGE(setup.match->Generating("Game") == false, "the Match's World generated");
}

TEST_CASE("client: legs: the new Match World's ServerWorld and leg lost twice, the Client follows once they come") {
    TempDirectory directory;
    const auto training = ShippedContent()->FindStage("training");
    REQUIRE(training.has_value());
    LegsGame game(directory, Leg{BareArena(), *training});
    Setup& setup = *game.setup;
    setup.Shown();
    const PW::PlayerInput look = game.AtGate();
    // From now on the Match sends the Client nothing else on the flow's channel: its first two datagrams with it (the
    // new World's WorldLeg and its first resend) are lost; the next one arrives. The new World's ServerWorld goes in the
    // same frame (written when its Peer is made, WorldLeg at its PeerConnected): it is in those datagrams, lost with them
    // (which comes first when they travel apart is net's T12).
    const std::size_t flow = *setup.client->Buffer().Find<N::NetService>()->ChannelIndex(PW::kMatchFlowChannel);
    auto lost = std::make_shared<int>(0);
    auto withServerWorld = std::make_shared<int>(0);
    *setup.loseAtClient = [flow, lost, withServerWorld](const std::span<const std::byte> datagram) {
        const auto summary = N::Connection::Inspect(datagram);
        if (!summary) return false;
        const bool onFlow = summary->piecesPerChannel.size() > flow && summary->piecesPerChannel[flow] != 0;
        if (onFlow && *lost < 2) {
            ++*lost;
            const bool structure = summary->piecesPerChannel.size() > N::kStructureChannel && summary->piecesPerChannel[N::kStructureChannel] != 0;
            if (structure) ++*withServerWorld;
            return true;
        }
        return false;
    };
    OtherUsesGate(setup, look);
    TapE(setup);
    const std::string corners = ShippedContent()->arenas[BareArena()].id;
    // The Client's game is built again (its Sim World starts generating) only once: on the leg it is told, not on one
    // it knew before.
    int builds = 0;
    bool generating = setup.client->Generating("Sim");
    const bool followed = FramesUntil(setup, [&] {
        const bool now = setup.client->Generating("Sim");
        if (now && !generating) ++builds;
        generating = now;
        return setup.Screen().arena == corners;
    }, 6000);
    REQUIRE(*lost == 2);
    REQUIRE_MESSAGE(*withServerWorld == 2, "the new World's ServerWorld was lost with its leg");
    REQUIRE_MESSAGE(followed, "[pvp-legs-client-late-announce] the Client follows once it is told where");
    CHECK_MESSAGE(setup.Screen().stage == "training", "[pvp-legs-client-late-announce] the leg's stage");
    CHECK_MESSAGE(builds == 1, "[pvp-legs-client-late-announce] built again once, on the leg it is told: " << builds);
}

TEST_CASE("client: legs: the leg that takes the carried items is handed them in when it is reached") {
    TempDirectory directory;
    const auto field = ShippedContent()->FindStage("field");
    REQUIRE(field.has_value());
    LegsGame game(directory, Leg{BareArena(), *field});
    Setup& setup = *game.setup;
    setup.Shown();
    // The safehouse takes nothing: no entry in the save yet.
    REQUIRE_FALSE(ReadBack(directory).entry.has_value());
    const PW::PlayerInput look = game.AtGate();
    REQUIRE(setup.Screen().entry.has_value());
    const std::uint64_t request = setup.Screen().entry->request;
    OtherUsesGate(setup, look);
    TapE(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().stage == "field"; }, 3000), "[pvp-legs-hand-in] the Client follows to the field");
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Received(directory); }, 3000), "[pvp-legs-hand-in] handed in, the receipt written");
    const PC::PlayerSave save = ReadBack(directory);
    REQUIRE(save.entry);
    CHECK_MESSAGE(save.entry->request == request, "[pvp-legs-hand-in] the entry's request is the game's");
    CHECK_MESSAGE(setup.Client().Resource<PC::EntryCarried>()->items == MultiSave().carried, "[pvp-legs-hand-in] what the save carried when it was reached");
    CHECK_MESSAGE(save.carried.empty(), "[pvp-legs-hand-in] the carried list is the Match's now");
    CHECK_MESSAGE(PlayerOf(game.Match(), 1) != 0, "[pvp-legs-hand-in] seated at the Match");
    CHECK(MatchItems(setup) >= 5);
}

namespace {

// The character body parts in the Frame World (the body model's meshes, not a first-person part): where each stands.
std::vector<GYO::Engine::Math::Vec3> BodyParts(Setup& setup) {
    const std::string body = GameWorld(*setup.match).Resource<PW::GameRules>()->characters.Player().rig->bodyAssetId;
    std::vector<GYO::Engine::Math::Vec3> at;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* mesh = setup.Client().Get<R::Mesh3d>(id);
        if (mesh == nullptr || setup.Client().Get<R::SkinPose>(id) == nullptr || setup.Client().Get<K::ChildOf>(id) != nullptr) continue;
        const auto* model = std::get_if<GYO::Engine::Asset::Handle<GYO::Engine::Model::ModelData>>(&mesh->model);
        if (model != nullptr && model->Id().Text() == body) at.push_back(setup.Client().Get<T::Transform>(id)->translation);
    }
    return at;
}

} // namespace

// A player that leaves the match (LeaveMatch) leaves as dead (inventory-i4-death declaration 4.8): on the training ground
// its corpse is drawn where it stood, the player no longer.
TEST_CASE("client: corpses: the other player that leaves the match: its corpse is drawn where it stood") {
    Setup setup;
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    K::World& match = GameWorld(*setup.match);
    K::World& client = setup.Client();
    const std::size_t meshes = BodyParts(setup).size();
    REQUIRE(meshes > 0);
    K::EntityId peer = 0;
    for (const K::EntityId id : match.Keys<N::Peer>()) {
        if (match.Get<N::Peer>(id)->userId == 2) peer = id;
    }
    REQUIRE(peer != 0);
    match.ResourceMut<Leaves>()->sent.push_back(N::FromPeer<PW::LeaveMatch>{peer, 2, {}});
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return client.Get<PW::PlayerCombat>(rival) == nullptr; }, 600), "the player is gone from the Frame World");
    setup.Frames(4);
    REQUIRE(match.Keys<PW::Corpse>().size() == 1);
    const PW::Corpse& corpse = *match.Get<PW::Corpse>(match.Keys<PW::Corpse>().front());
    const std::vector<GYO::Engine::Math::Vec3> parts = BodyParts(setup);
    REQUIRE_MESSAGE(parts.size() == meshes, "[pvp-i4death-corpse-left] the corpse alone: " << parts.size());
    const GYO::Engine::Math::Matrix4 placed = object_fps_pvp::character::BodyToWorld(*match.Resource<PW::GameRules>()->characters.Player().rig, corpse.at, corpse.yaw);
    const GYO::Engine::Math::Vec3 expected{placed.values[12], placed.values[13], placed.values[14]};
    for (const GYO::Engine::Math::Vec3 at : parts) CHECK_MESSAGE(GYO::Engine::Math::Length(at - expected) < 1e-3F, "[pvp-i4death-corpse-left] where it stood");
}

// A corpse drawn (inventory-i4-death declaration 4.7): the character lying where the corpse is, from the frame its player
// is shown alive again; never while that player is shown dead (or still alive, before the shown time reaches the death).
TEST_CASE("client: corpses: the other player's corpse is drawn once it is back, never while it is shown lying dead of that death") {
    Setup setup;
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    K::World& match = GameWorld(*setup.match);
    K::World& client = setup.Client();
    const std::size_t meshes = BodyParts(setup).size();
    REQUIRE_MESSAGE(meshes > 0, "the other player is drawn");
    // It falls out of the arena: dead at the next step, its items on a corpse (the training ground).
    match.GetMut<PW::PlayerBody>(rival)->feet.y = match.Resource<PW::GameRules>()->arena.killHeight - 1.0F;
    bool corpseCame = false;
    bool shownDead = false;
    std::size_t twice = 0;
    for (int i = 0; i < 8 * 64; ++i) {
        setup.Frame();
        corpseCame = corpseCame || !client.Keys<PW::Corpse>().empty();
        const PW::PlayerCombat* shown = client.Get<PW::PlayerCombat>(rival);
        REQUIRE(shown != nullptr);
        if (shown->life == sim::LifeState::Dead) shownDead = true;
        if (shownDead && shown->life == sim::LifeState::Alive) break;
        if (BodyParts(setup).size() != meshes) ++twice;
    }
    REQUIRE(match.Keys<PW::Corpse>().size() == 1);
    REQUIRE_MESSAGE(corpseCame, "[pvp-i4death-corpse-client] the corpse reaches the Frame World");
    REQUIRE_MESSAGE(shownDead, "the death was shown");
    CHECK_MESSAGE(twice == 0U, "[pvp-i4death-draw-twice] frames with the corpse drawn as well: " << twice);
    REQUIRE(client.Get<PW::PlayerCombat>(rival)->life == sim::LifeState::Alive);
    // Back: the corpse is drawn where it lies, beside the player.
    setup.Frames(4);
    const std::vector<GYO::Engine::Math::Vec3> parts = BodyParts(setup);
    CHECK_MESSAGE(parts.size() == 2 * meshes, "[pvp-i4death-corpse-drawn] the player and the corpse: " << parts.size());
    const PW::Corpse& corpse = *client.Get<PW::Corpse>(match.Keys<PW::Corpse>().front());
    const GYO::Engine::Math::Matrix4 placed = object_fps_pvp::character::BodyToWorld(*match.Resource<PW::GameRules>()->characters.Player().rig, corpse.at, corpse.yaw);
    const GYO::Engine::Math::Vec3 expected{placed.values[12], placed.values[13], placed.values[14]};
    const auto lying = std::count_if(parts.begin(), parts.end(), [&](const GYO::Engine::Math::Vec3 at) { return GYO::Engine::Math::Length(at - expected) < 1e-3F; });
    CHECK_MESSAGE(static_cast<std::size_t>(lying) == meshes, "[pvp-i4death-corpse-drawn] where the corpse lies: " << lying);
    // It dies again (respawned empty-handed: no second corpse): the first corpse is drawn all the while, beside the player
    // standing, then lying dead, then standing again.
    match.GetMut<PW::PlayerBody>(rival)->feet.y = match.Resource<PW::GameRules>()->arena.killHeight - 1.0F;
    bool againDead = false;
    std::size_t hidden = 0;
    for (int i = 0; i < 8 * 64; ++i) {
        setup.Frame();
        const sim::LifeState life = client.Get<PW::PlayerCombat>(rival)->life;
        if (life == sim::LifeState::Dead) againDead = true;
        if (againDead && life == sim::LifeState::Alive) break;
        if (BodyParts(setup).size() != 2 * meshes) ++hidden;
    }
    REQUIRE(againDead);
    REQUIRE(match.Keys<PW::Corpse>().size() == 1);
    CHECK_MESSAGE(hidden == 0U, "[pvp-i4death-older-corpse] frames without the first corpse while its player died again: " << hidden);
}

// The single player's loop (pvp-extraction-loop declaration 2.3, 2.6; J6 to J8): the safehouse, the raid, an extraction
// point, the safehouse again with the round's box, and out again with what was taken out; and the rounds that take nothing
// out, which leave what the save carries as it was.
namespace {

// What a player sets out with, all of it accepted by the entry; a pack in a pocket with items in it among it.
PC::PlayerSave RaidSave() {
    PC::PlayerSave save;
    save.carried = {{"nailer_v2", "primary", 7, 0}, {"nail_ammo", "pocket_2", 0, 30}, {"pack_basic", "pocket_3", 0, 0, {{"nail_ammo", "pack_2", 0, 12}}}};
    save.stash = {{"nail_ammo", 0, 5}};
    save.record = {1, 4};
    return save;
}

// The shipped content with the raid's time limit changed.
std::shared_ptr<const PW::GameContent> RaidLimit(const double seconds) {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    content->rules.stages[*content->FindStage("raid")].layer.tables.timeLimit.seconds = seconds;
    return content;
}

PC::PlayerSave SaveAt(const std::string& path) {
    auto save = PC::ReadSave(path);
    REQUIRE(save.has_value());
    return *save;
}

// From the safehouse (the game shown, no page over it) through the gate, its cutscene skipped, until the raid is played:
// the own player there. The raid's map is a big one: it is given longer than a small map's game (PlaySolo).
K::EntityId IntoRaid(Setup& setup, const std::string& prompt = kDeployPrompt) {
    const K::EntityId home = PW::OwnPlayer(setup.Solo());
    REQUIRE(home != 0);
    setup.Solo().GetMut<PW::PlayerBody>(home)->feet = kAtGateSide;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == prompt; }), "at the gate: " << Prompt(setup));
    TapE(setup);
    REQUIRE(FramesUntil(setup, [&] { return PlayingCutscene(setup.Client()) != nullptr; }));
    static_cast<void>(SkipCutscene(setup));
    REQUIRE(FramesUntil(setup, [&] { return !OnSafehouse(setup); }, 400));
    REQUIRE_MESSAGE(setup.Screen().stage == "raid", setup.Screen().status);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).playing; }, 20'000), "the raid's map was read");
    PlaySolo(setup);
    const K::EntityId own = PW::OwnPlayer(setup.Solo());
    REQUIRE(own != 0);
    return own;
}

// The own player before an extraction point of world (its authority's), looking at it as it is turned.
void StandAtPoint(K::World& world, const K::EntityId own) {
    const auto points = world.Keys<PW::ExtractPoint>();
    REQUIRE(!points.empty());
    PW::PlayerBody& body = *world.GetMut<PW::PlayerBody>(own);
    body.feet = world.Get<PW::ExtractPoint>(points.front())->shape.at - GYO::Engine::Math::Vec3{std::sin(body.yaw), 0.0F, std::cos(body.yaw)} * 1.6F;
}
void StandAtPoint(Setup& setup, const K::EntityId own) { StandAtPoint(setup.Solo(), own); }

// The safehouse again, its round's box shown.
void HomeWithBox(Setup& setup) {
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return OnSafehouse(setup); }, 400), "[pvp-extract-solo-home] " << setup.Screen().status);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "round"); }, 4000), "[pvp-extract-box] shown: " << Canvas(setup));
}

// The rows of the page's list, each its name and its quantity.
std::vector<std::string> BoxItems(Setup& setup) {
    std::vector<std::string> lines;
    const auto* value = setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root())->Find("round_items");
    REQUIRE(value != nullptr);
    for (const auto& item : std::get<GYO::Engine::Ui::UiList>(*value).items) {
        lines.push_back(std::get<std::string>(item.fields.at("name")) + " " + std::get<std::string>(item.fields.at("quantity")));
    }
    return lines;
}
// What the page calls the round, in its document's words for the cause it was given.
const GYO::Engine::Ui::UiElement* ElementOf(const std::vector<GYO::Engine::Ui::UiElement>& elements, const std::string_view id) {
    for (const auto& element : elements) {
        if (element.id == id) return &element;
        if (const auto* inside = ElementOf(element.children, id)) return inside;
    }
    return nullptr;
}
std::string Headline(Setup& setup) {
    const auto& root = *setup.Client().Get<GYO::Engine::Ui::UiRoot>(setup.Root());
    const auto* asset = setup.Client().Resource<WA::AssetView>()->Get(std::get<GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset>>(root.document));
    REQUIRE(asset != nullptr);
    const auto* canvas = GYO::Engine::Ui::FindCanvas(*asset->document, root.canvas);
    REQUIRE(canvas != nullptr);
    const auto* element = ElementOf(canvas->children, "round_result");
    REQUIRE(element != nullptr);
    REQUIRE(element->text.kind == GYO::Engine::Ui::UiTextSourceKind::Select);
    return element->text.cases.at(setup.Binding(element->text.selection.id));
}
bool SaysKept(Setup& setup) { return std::get<bool>(*setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root())->Find("round_kept")); }

// What the cameras draw: the figure (its meshes, on a layer only its camera sees) alone, or the game alone.
void CheckFigure(Setup& setup, const bool shown) {
    K::World& client = setup.Client();
    std::size_t meshes = 0;
    for (const K::EntityId id : client.Entities()) {
        const auto* layers = client.Get<R::RenderLayers>(id);
        meshes += client.Get<R::Mesh3d>(id) != nullptr && layers != nullptr && layers->mask == 1U << 4U ? 1 : 0;
    }
    CHECK_MESSAGE((meshes > 0) == shown, "[pvp-result-figure] its meshes: " << meshes);
    CHECK_MESSAGE(client.Get<GYO::Engine::Camera::Camera>(3'000'041)->active == shown, "[pvp-result-figure] its camera");
    CHECK_MESSAGE(client.Get<GYO::Engine::Camera::Camera>(3'000'010)->active == !shown, "[pvp-result-world-hidden] the world");
    CHECK_MESSAGE(client.Get<GYO::Engine::Camera::Camera>(3'000'018)->active == !shown, "[pvp-result-world-hidden] the weapon in hand");
    CHECK_MESSAGE((client.Get<R::RenderLayers>(3'000'011)->mask == 0U) == shown, "[pvp-result-hud-hidden]");
}

// The figure's rectangle in the window, in logical pixels: every vertex as it is posed, where its camera shows it.
GYO::Engine::Math::Rect FigureInWindow(Setup& setup) {
    namespace Math = GYO::Engine::Math;
    K::World& client = setup.Client();
    const auto& computed = *client.Get<GYO::Engine::Camera::ComputedCamera>(3'000'041);
    const auto& view = *client.Get<T::GlobalTransform>(3'000'041);
    REQUIRE(computed.valid);
    Math::Vec2 low{1.0e9F, 1.0e9F};
    Math::Vec2 high{-1.0e9F, -1.0e9F};
    for (const K::EntityId id : client.Entities()) {
        const auto* layers = client.Get<R::RenderLayers>(id);
        const auto* drawn = client.Get<R::Mesh3d>(id);
        if (drawn == nullptr || layers == nullptr || layers->mask != 1U << 4U) continue;
        const auto* model = client.Resource<WA::AssetView>()->Get(std::get<GYO::Engine::Asset::Handle<GYO::Engine::Model::ModelData>>(drawn->model));
        REQUIRE(model != nullptr);
        const auto& mesh = model->meshes.at(drawn->mesh);
        REQUIRE_MESSAGE(mesh.skin != GYO::Engine::Model::kNoSkin, "the premise: the body is skinned");
        const auto& skin = model->skins.at(mesh.skin);
        const auto& nodes = client.Get<R::SkinPose>(id)->nodes;
        const Math::Matrix4& world = client.Get<T::GlobalTransform>(id)->matrix;
        for (std::size_t v = 0; v < mesh.positions.size(); ++v) {
            Math::Vec3 at{};
            for (std::size_t j = 0; j < 4; ++j) {
                const std::uint16_t joint = mesh.vertexJoints[v][j];
                const float weight = mesh.vertexWeights[v][j];
                if (weight == 0.0F) continue;
                const Math::Vec3 moved = Math::TransformPoint(Math::Multiply(nodes.at(skin.joints[joint]), skin.inverseBindMatrices[joint]), mesh.positions[v]);
                at = {at.x + moved.x * weight, at.y + moved.y * weight, at.z + moved.z * weight};
            }
            const auto shown = GYO::Engine::Camera::WorldToViewport(computed, view, Math::TransformPoint(world, at));
            REQUIRE(shown.has_value());
            low = {std::min(low.x, shown->x), std::min(low.y, shown->y)};
            high = {std::max(high.x, shown->x), std::max(high.y, shown->y)};
        }
    }
    REQUIRE_MESSAGE(high.x > low.x, "the premise: there is a figure");
    return {low.x, low.y, high.x - low.x, high.y - low.y};
}

// Whether the box shows its pager.
bool Paged(Setup& setup) { return std::get<bool>(*setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root())->Find("round_paged")); }

// Whether the HUD shows the time left (its text's picture).
bool RoundTimeShown(Setup& setup) {
    const auto* sprite = setup.Client().Get<R::Sprite>(3'000'028);
    REQUIRE(sprite != nullptr);
    return sprite->color.a != 0;
}

// After a round that took nothing out: the save carries what the player entered with, one more game and its deaths; the
// page says how it ended and lists what is gone: of what the player set out with nothing is.
void CheckNothingOut(Setup& setup, const std::string& path, const std::uint64_t deaths, const std::string& title, const std::string& cause,
                     const std::string& headline, const std::vector<std::string>& lost = {}) {
    HomeWithBox(setup);
    const PC::PlayerSave save = SaveAt(path);
    CHECK_MESSAGE(save.carried == RaidSave().carried, "[pvp-extract-solo-kept] [pvp-pack-full-carried] what the save carries is as it was: " << FileText(path));
    CHECK_MESSAGE(save.stash == RaidSave().stash, "[pvp-extract-solo-kept]");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{2, 4 + deaths}), "[pvp-extract-solo-record] " << save.record.games << ", " << save.record.deaths);
    CHECK_MESSAGE(setup.Binding("round_cause") == cause, "[pvp-extract-box] " << setup.Binding("round_cause"));
    CHECK_MESSAGE(Headline(setup) == headline, "[pvp-result-headline] " << Headline(setup));
    CHECK_MESSAGE(BoxItems(setup) == lost, "[pvp-result-lost-solo] only what the save does not carry: " << BoxItems(setup).size());
    CHECK_MESSAGE(setup.Binding("round_record") == "物資は持ち帰れませんでした", "[pvp-extract-box] " << setup.Binding("round_record"));
    CHECK_MESSAGE(setup.Binding("round_record_tone") == "bad", "[pvp-result-record-tone] written, but nothing came home: " << setup.Binding("round_record_tone"));
    CHECK_MESSAGE(SaysKept(setup), "[pvp-result-kept]");
    // Not on the page: what the round was called and its deaths come home with it.
    const auto& round = setup.Screen().round;
    REQUIRE_MESSAGE(round.has_value(), "[pvp-extract-box]");
    CHECK_MESSAGE(round->title == title, "[pvp-extract-box] " << round->title);
    CHECK_MESSAGE(round->deaths == deaths, "[pvp-extract-box] " << round->deaths);
    CHECK_MESSAGE(round->record == "記録しました", "[pvp-extract-box] " << round->record);
}

} // namespace

TEST_CASE("client: extraction: a single player goes round twice: out by a point, the safehouse with the box, out again with what was taken out") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, RaidSave()).has_value());
    // Two frames a step: what E asks is answered some frames later, as in play.
    Setup setup(2, 4, 0, PC::ScreenChange{}, directory.Utf8());
    SoloSafehouse(setup);
    CHECK_MESSAGE(!RoundTimeShown(setup), "[pvp-extract-time] no limit in the safehouse");
    std::vector<PW::CarriedItem> carried = RaidSave().carried;
    for (std::uint32_t lap = 1; lap <= 2; ++lap) {
        CAPTURE(lap);
        const K::EntityId own = IntoRaid(setup);
        CHECK_MESSAGE(setup.Screen().carried == carried, "[pvp-extract-solo-lap] entered with what the last lap took out");
        K::World& solo = setup.Solo();
        const K::EntityId nailer = PW::ItemInSlot(solo, own, 1);
        REQUIRE_MESSAGE(nailer != 0, "[pvp-extract-solo-lap] the Nailer is on the player");
        CHECK_MESSAGE(FramesUntil(setup, [&] { return RoundTimeShown(setup); }, 60), "[pvp-extract-time] the time left is shown in the raid");
        // Rounds fired in the raid: what comes out is not what went in.
        solo.GetMut<PW::Magazine>(nailer)->rounds = 7 - lap;
        carried.front().rounds = 7 - lap;
        StandAtPoint(setup, own);
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == "[E] 撤離する"; }), "[pvp-extract-prompt] " << Prompt(setup));
        // The inventory and going out exclude each other: E in the frame after Tab does nothing; of the two in one frame, E counts.
        setup.Press(I::KeyCode::Tab);
        setup.Next().keys.push_back(Key(I::KeyCode::Tab, I::ButtonState::Released));
        TapE(setup);
        setup.Frames(60);
        CHECK_MESSAGE((CanvasShown(setup, "inventory") && setup.Screen().stage == "raid"), "[pvp-invui-exit-open] " << Canvas(setup));
        TapTab(setup);
        REQUIRE(FramesUntil(setup, [&] { return Canvas(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 60));
        setup.Next().keys.push_back(Key(I::KeyCode::Tab));
        TapE(setup);
        CHECK_MESSAGE((FramesUntil(setup, [&] { return !Canvas(setup).empty() || OnSafehouse(setup); }, 400) && OnSafehouse(setup)), "[pvp-invui-exit-asked]");
        setup.Next().keys.push_back(Key(I::KeyCode::Tab, I::ButtonState::Released));
        HomeWithBox(setup);
        const PC::PlayerSave save = SaveAt(path);
        CHECK_MESSAGE(save.carried == carried, "[pvp-extract-solo-out] [pvp-pack-full-carried] " << FileText(path));
        CHECK_MESSAGE(save.record == (PC::PlayerRecord{1 + lap, 4}), "[pvp-extract-solo-record] " << save.record.games);
        CHECK_MESSAGE(setup.Binding("round_cause") == "extracted", "[pvp-extract-box] " << setup.Binding("round_cause"));
        CHECK_MESSAGE(Headline(setup) == "撤離成功", "[pvp-result-headline] " << Headline(setup));
        REQUIRE_MESSAGE(setup.Screen().round.has_value(), "[pvp-extract-box]");
        CHECK_MESSAGE(setup.Screen().round->title == "撤離しました", "[pvp-extract-box] " << setup.Screen().round->title);
        CHECK_MESSAGE(setup.Screen().round->deaths == 0, "[pvp-extract-box] " << setup.Screen().round->deaths);
        // The nails in the pack are with those in the pocket.
        CHECK_MESSAGE(BoxItems(setup) == (std::vector<std::string>{"ネイラー × 1", "釘 × 42", "バックパック × 1"}),
                      "[pvp-extract-box-items] what the save was written with");
        CHECK_MESSAGE(setup.Binding("round_items_count") == "4 個", "[pvp-result-count] a stack is one: " << setup.Binding("round_items_count"));
        CHECK_MESSAGE(setup.Binding("round_record") == "記録しました", "[pvp-extract-box] " << setup.Binding("round_record"));
        CHECK_MESSAGE(setup.Binding("round_record_tone") == "good", "[pvp-result-record-tone] " << setup.Binding("round_record_tone"));
        CHECK_MESSAGE(!SaysKept(setup), "[pvp-result-kept] nothing was lost");
        CheckFigure(setup, true);
        CHECK_MESSAGE(!Paged(setup), "[pvp-extract-box-pages] one page: no pager");
        // 閉じる: the safehouse, played.
        PressOn(setup, "round");
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Canvas(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 60),
                        "[pvp-extract-box] closed, the game goes on: " << Canvas(setup));
        CheckFigure(setup, false);
    }
}

TEST_CASE("client: extraction: a single player who dies in the raid is back in the safehouse, the save's carried list as it was") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, RaidSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    SoloSafehouse(setup);
    const K::EntityId own = IntoRaid(setup);
    setup.Solo().GetMut<PW::PlayerBody>(own)->feet.y = setup.Solo().Resource<PW::GameRules>()->arena.killHeight - 1.0F;
    REQUIRE(FramesUntil(setup, [&] { return setup.Solo().Get<PW::PlayerCombat>(own)->life == object_fps_pvp::sim::LifeState::Dead; }, 60));
    SUBCASE("it waits for the round to end") { CheckNothingOut(setup, path, 1, "撤離できませんでした", "died", "死亡"); }
    SUBCASE("it gives the round up as it lies dead: it died all the same") {
        TapEscape(setup);
        REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 100));
        PressWayOut(setup);
        CheckNothingOut(setup, path, 1, "撤離せずに戻りました", "died", "死亡");
    }
}

TEST_CASE("client: extraction: a single player still in the raid at the time limit is back in the safehouse, the save's carried list as it was") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, RaidSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, RaidLimit(3.0));
    SoloSafehouse(setup);
    static_cast<void>(IntoRaid(setup));
    CheckNothingOut(setup, path, 0, "撤離できませんでした", "time_up", "時間切れ");
    CHECK_MESSAGE(setup.Binding("round_time") == "00:03", "[pvp-result-time] the whole limit: " << setup.Binding("round_time"));
}

TEST_CASE("client: extraction: a single player who gives the raid up on the pause takes nothing out; from the safehouse the pause goes to the room") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, RaidSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    SoloSafehouse(setup);
    const K::EntityId own = IntoRaid(setup);
    setup.Solo().GetMut<PW::Magazine>(PW::ItemInSlot(setup.Solo(), own, 1))->rounds = 1;
    // Nails found in the raid, on the stack it came with.
    const auto stack = [&]() -> K::EntityId {
        for (const K::EntityId item : *setup.Solo().Get<PW::HeldItems>(own)) {
            if (const auto* nails = setup.Solo().Get<PW::Stack>(item); nails != nullptr && nails->count == 30) return item;
        }
        return 0;
    }();
    REQUIRE(stack != 0);
    setup.Solo().GetMut<PW::Stack>(stack)->count = 45;
    setup.Frames(2);
    TapEscape(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
    CHECK_MESSAGE(setup.Binding("evacuate_label") == "撤離せずに戻る", "[pvp-extract-give-up] " << setup.Binding("evacuate_label"));
    // The raid's arena has no name for the player yet: no line for it, the title in the middle of the room it leaves.
    const std::string raidName = MapName("kiriyu_extraction_250m");
    const bool named = !raidName.empty();
    CHECK_MESSAGE(setup.Binding("note") == raidName, "[pvp-pause-map] " << setup.Binding("note"));
    CHECK_MESSAGE(MiddlesOf(setup, {"title_alone"}).size() == (named ? 0U : 1U), "[pvp-pause-map] the title alone");
    CHECK_MESSAGE(MiddlesOf(setup, {"note"}).size() == (named ? 1U : 0U), "[pvp-pause-map] its line");
    PressWayOut(setup);
    CheckNothingOut(setup, path, 0, "撤離せずに戻りました", "gave_up", "途中で帰還", {"釘 × 15"});
    CHECK_MESSAGE(setup.Binding("round_items_count") == "1 個", "[pvp-result-count] " << setup.Binding("round_items_count"));
    PressOn(setup, "round");
    REQUIRE(FramesUntil(setup, [&] { return Canvas(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 60));
    const std::string before = FileText(path);
    TapEscape(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
    CHECK_MESSAGE(setup.Binding("evacuate_label") == "部屋に戻る", "[pvp-extract-home-leave] " << setup.Binding("evacuate_label"));
    CHECK_MESSAGE(setup.Binding("note") == "セーフハウス", "[pvp-pause-map] by its name: " << setup.Binding("note"));
    PressWayOut(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !OnSafehouse(setup); }, 60), "[pvp-extract-home-leave]");
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::SoloRoom, "[pvp-extract-home-leave] " << setup.Screen().status);
    CHECK_MESSAGE(FileText(path) == before, "[pvp-extract-home-leave] the save untouched");
}

TEST_CASE("client: rooms: the pause names the arena as the expedition played does, not as another that begins there") {
    auto content = std::make_shared<PW::GameContent>(*TwoExpeditions());
    content->expeditions[1].legs = content->expeditions[0].legs;
    for (const char* name : {"旅", "固定"}) {
        TempDirectory directory;
        Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::SoloRoom}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, content);
        setup.Load();
        for (int i = 0; i < 2 && setup.Binding("map") != name; ++i) ClickAt(setup, ElementCentre(setup, "map_next"));
        REQUIRE(setup.Binding("map") == name);
        ClickAt(setup, ElementCentre(setup, "start"));
        REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::SoloGame, setup.Binding("status"));
        PlaySolo(setup);
        TapEscape(setup);
        REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
        CHECK_MESSAGE(setup.Binding("note") == name, "[pvp-pause-map-played] " << setup.Binding("note"));
    }
}

TEST_CASE("client: rooms: the pause names an arena that the expedition played does not begin at as the one that does") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    const auto raid = std::ranges::find(content->expeditions, "kiriyu_extraction_250m", &PW::ExpeditionContent::id);
    REQUIRE(raid != content->expeditions.end());
    raid->name = "霧生";
    TempDirectory directory;
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), RaidSave()).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, content);
    SoloSafehouse(setup);
    IntoRaid(setup);
    TapEscape(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
    REQUIRE(setup.Screen().expedition != "kiriyu_extraction_250m");
    CHECK_MESSAGE(setup.Binding("note") == "霧生", "[pvp-pause-map-begun] " << setup.Binding("note"));
}

// ---- The rooms, the title, the loading page and the pause (pvp-lobby-screens declaration 2.3, 2.4)

namespace {

// A field of a plate of the room (pvp_room.json's list "members"; the places from the left).
bool PlateFlag(Setup& setup, const std::size_t place, const std::string& field) {
    const auto* bindings = setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root());
    const auto* value = bindings != nullptr ? bindings->Find("members") : nullptr;
    REQUIRE(value != nullptr);
    return std::get<bool>(std::get<GYO::Engine::Ui::UiList>(*value).items.at(place).fields.at(field));
}

// The meshes of one figure.
std::size_t FigureMeshes() { return ShippedContent()->characters.Player().rig->body->meshes.size(); }

// Frames until the screen draws this many figures, all of their meshes, and a few more: it still draws as many (one put
// there again each frame would be right for one frame only).
bool FiguresDrawn(Setup& setup, const std::size_t figures) {
    const auto drawn = [&] { return lastPicture.draws3d == figures * FigureMeshes(); };
    if (!FramesUntil(setup, drawn, 2000)) return false;
    setup.Frames(5);
    return drawn();
}

// The figures on the screen, from the left: where each stands, in the pages' units from the window's middle, and the mesh
// it is drawn by (the first of its body's).
std::vector<std::pair<float, K::EntityId>> Figures(Setup& setup) {
    std::map<float, K::EntityId> at;
    for (const K::EntityId id : setup.Client().Entities()) {
        const auto* transform = setup.Client().Get<GYO::Engine::Transform::Transform>(id);
        if (transform == nullptr || setup.Client().Get<R::SkinPose>(id) == nullptr) continue;
        const auto [found, added] = at.try_emplace(transform->translation.x, id);
        if (!added) found->second = std::min(found->second, id);
    }
    return {at.begin(), at.end()};
}

std::string NameOfItem(const std::string& id) {
    for (const auto& item : ShippedContent()->items) {
        if (item.id == id) return item.name.text;
    }
    return {};
}

const std::string kReadyOther = R"({"userId":9,"name":"KAI","ready":true})";
const std::string kWaitingOther = R"({"userId":11,"name":"RIN","ready":false})";

} // namespace

TEST_CASE("client: rooms: the figures are drawn over the backdrop and under the page: only the first pass clears") {
    Setup setup(1, 4, 0, PC::ScreenChange{});
    setup.Load();
    REQUIRE_MESSAGE(FiguresDrawn(setup, 1), "[pvp-figure-menu] the menu's one: " << lastPicture.draws3d);
    // The first camera's clear is a pass of its own (Compose.hpp); then the backdrop, the figure and the page.
    // (the backdrop's document may load after the figure's model)
    static_cast<void>(FramesUntil(setup, [&] { return lastPicture.order == "2c232"; }, 400));
    CHECK_MESSAGE(lastPicture.order == "2c232", "[pvp-figure-order] " << lastPicture.order);
}

TEST_CASE("client: rooms: on 16:9, 16:10 and 21:9 the figures' camera shows as much of the canvas as the page does") {
    namespace C = GYO::Engine::Camera;
    Setup setup(1, 4, 0, PC::ScreenChange{});
    setup.Load();
    REQUIRE(FiguresDrawn(setup, 1));
    for (const GYO::Engine::Math::Vec2 size : kWindowSizes) {
        ResizeWindow(setup, size);
        setup.Frames(2);
        // The pages are laid out on 1920 x 1080 units, more of them where the window is higher or wider than that.
        const float units = std::max(1080.0F, 1920.0F * size.y / size.x);
        int cameras = 0;
        for (const K::EntityId id : setup.Client().Entities()) {
            if (setup.Client().Get<C::Camera3d>(id) == nullptr) continue;
            ++cameras;
            // The figures stand at z = 0, the camera before them.
            const float distance = -setup.Client().Get<T::Transform>(id)->translation.z;
            const float fov = std::get<C::PerspectiveProjection>(*setup.Client().Get<C::Projection>(id)).verticalFov;
            const float seen = 2.0F * distance * std::tan(fov / 2.0F);
            CHECK_MESSAGE(seen == doctest::Approx(units).epsilon(0.001), "[pvp-figure-fit] " << size.x << " x " << size.y << ": " << seen << " of " << units);
        }
        CHECK_MESSAGE(cameras == 1, "[pvp-figure-fit] the figures' camera");
    }
}

TEST_CASE("client: rooms: a figure and a plate for each member, the player's own in its place; who leaves goes") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.NameMember("YOU");
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("member_count") == "1"; }));
    CHECK_MESSAGE(PlateFlag(setup, 1, "own"), "[pvp-room-plates] the own place");
    CHECK_MESSAGE(ListLine(setup, 1, "members", "tag") == "部屋主・自分", "[pvp-room-plates] " << ListLine(setup, 1, "members", "tag"));
    CHECK_MESSAGE(PlateFlag(setup, 2, "open"), "[pvp-room-plate-open] alone: where the next one comes");
    REQUIRE_MESSAGE(FiguresDrawn(setup, 1), "[pvp-figure-members] " << lastPicture.draws3d << " of " << FigureMeshes());
    gateway.SeatOthers({kReadyOther, kWaitingOther});
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("member_count") == "3"; }));
    CHECK_MESSAGE(ListLine(setup, 1, "members", "name") == "YOU", "[pvp-room-plates] " << ListLine(setup, 1, "members", "name"));
    CHECK_MESSAGE((ListLine(setup, 2, "members", "name") == "KAI" && PlateFlag(setup, 2, "ready")), "[pvp-room-plates] " << ListLine(setup, 2, "members", "name"));
    CHECK_MESSAGE((ListLine(setup, 0, "members", "name") == "RIN" && !PlateFlag(setup, 0, "ready")), "[pvp-room-plates] " << ListLine(setup, 0, "members", "name"));
    CHECK_MESSAGE((PlateFlag(setup, 1, "tagged") && !PlateFlag(setup, 1, "untagged")), "[pvp-room-name-whole] a tag stands beside the own name");
    CHECK_MESSAGE((!PlateFlag(setup, 2, "tagged") && PlateFlag(setup, 2, "untagged")), "[pvp-room-name-whole] no tag: the whole plate is the name's");
    CHECK_FALSE_MESSAGE(PlateFlag(setup, 2, "open"), "[pvp-room-plate-open] taken");
    // The list cuts what stands out of it: every plate stands whole in it.
    for (const K::EntityId entity : setup.Client().Entities()) {
        const auto* node = setup.Client().Get<GYO::Engine::Ui::UiNode>(entity);
        const auto* computed = setup.Client().Get<GYO::Engine::Ui::UiComputedNode>(entity);
        if (node == nullptr || computed == nullptr || node->root != setup.Root() || !computed->shown || !node->element->id.ends_with("_plate_edge")) continue;
        const GYO::Engine::Math::Rect& plate = computed->boundsPixels;
        const GYO::Engine::Math::Rect& cut = computed->clipPixels;
        CHECK_MESSAGE((plate.x >= cut.x && plate.x + plate.width <= cut.x + cut.width), "[pvp-room-plate-whole] " << node->element->id << ": " << plate.x << " in " << cut.x);
    }
    CHECK_MESSAGE(setup.Binding("ready_count") == "1", "[pvp-room-counts] " << setup.Binding("ready_count"));
    CHECK_MESSAGE(FiguresDrawn(setup, 3), "[pvp-figure-members] " << lastPicture.draws3d << " of " << 3 * FigureMeshes());
    // Each stands over its plate.
    const std::vector<std::pair<float, K::EntityId>> three = Figures(setup);
    const std::vector<float> plates = MiddlesOf(setup, {"own_plate", "other_plate"});
    REQUIRE_MESSAGE((three.size() == 3 && plates.size() == 3), "[pvp-figure-over-plate] " << three.size() << " figures, " << plates.size() << " plates");
    for (std::size_t i = 0; i < three.size(); ++i) {
        CHECK_MESSAGE(three[i].first == doctest::Approx(plates[i]).epsilon(0.001), "[pvp-figure-over-plate] " << i << ": " << three[i].first << " / " << plates[i]);
    }
    // The one on the left leaves: the others are the same figures, where they stood.
    gateway.SeatOthers({kReadyOther});
    CHECK_MESSAGE(FiguresDrawn(setup, 2), "[pvp-figure-members] one left: " << lastPicture.draws3d << " of " << 2 * FigureMeshes());
    const std::vector<std::pair<float, K::EntityId>> two = Figures(setup);
    REQUIRE(two.size() == 2);
    CHECK_MESSAGE((two[0] == three[1] && two[1] == three[2]), "[pvp-figure-kept] who stays goes on as it was");
}

TEST_CASE("client: rooms: the owner is told what the room waits for; 開始 lights once all are ready, and Space starts") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.StartLater(true);
    gateway.SeatOthers({kWaitingOther});
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("member_count") == "2"; }));
    CHECK_MESSAGE(PageBinding(setup, "room", "owner") == "true", "[pvp-room-owner]");
    CHECK_MESSAGE(setup.Binding("main") == "開始", "[pvp-room-owner] " << setup.Binding("main"));
    CHECK_MESSAGE(setup.Binding("status") == "「準備する」を押してください", "[pvp-room-waits] " << setup.Binding("status"));
    ReadyInRoom(setup, gateway);
    CHECK_MESSAGE(setup.Binding("status") == "ほかの人の準備を待っています", "[pvp-room-waits] " << setup.Binding("status"));
    CHECK_MESSAGE(PageBinding(setup, "room", "can_start") == "false", "[pvp-room-can-start]");
    CHECK_MESSAGE(MiddlesOf(setup, {"start"}).size() == 1, "[pvp-room-owner] the owner's button is there");
    // A word on the player's last action gives way once the room waits for something else.
    setup.Press(I::KeyCode::C);
    CHECK_MESSAGE(setup.Binding("status") == "部屋番号をコピーしました", "[pvp-room-said-gives-way] " << setup.Binding("status"));
    gateway.SeatOthers({kReadyOther});
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageBinding(setup, "room", "can_start") == "true"; }), "[pvp-room-can-start]");
    CHECK_MESSAGE(setup.Binding("status") == "全員の準備ができました", "[pvp-room-waits] [pvp-room-said-gives-way] " << setup.Binding("status"));
    setup.Press(I::KeyCode::Space);
    setup.Frames(2);
    CHECK_MESSAGE(Canvas(setup) == "starting", "[pvp-room-space-starts] " << Canvas(setup));
    // The room's map is known here, whether it has a name (its line) or none.
    CHECK_MESSAGE((PageBinding(setup, "starting", "has_map") == "true") != (PageBinding(setup, "starting", "no_map") == "true"), "[pvp-loading-map]");
}

TEST_CASE("client: rooms: the page says what there is to do on the map, and what the player takes: its weapon and how full its bag is") {
    TempDirectory directory;
    PC::PlayerSave save;
    save.carried = {{"nailer_v2", "primary", 7, 0}, {"pack_basic", "backpack", 0, 0, {{"nail_ammo", "pack_2", 0, 12}}}};
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), save).has_value());
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::SoloRoom}, directory.Utf8());
    setup.Load();
    // Round to the safehouse by the page's own key (its raid: 15 minutes, extraction points).
    for (int i = 0; i < 8 && setup.Binding("map") != "セーフハウス"; ++i) {
        setup.Press(I::KeyCode::ArrowRight);
        setup.Next().keys.push_back(Key(I::KeyCode::ArrowRight, I::ButtonState::Released));
        setup.Frames(1);
    }
    REQUIRE_MESSAGE(setup.Binding("map") == "セーフハウス", "[pvp-solo-arrows] " << setup.Binding("map"));
    CHECK_MESSAGE(setup.Binding("aim") == "物資を集めて、15 分以内に撤離する", "[pvp-room-aim] " << setup.Binding("aim"));
    CHECK_MESSAGE(setup.Binding("weapon") == NameOfItem("nailer_v2"), "[pvp-room-gear] " << setup.Binding("weapon"));
    CHECK_MESSAGE(setup.Binding("pack") == "1 / 18", "[pvp-room-gear] " << setup.Binding("pack"));
    // A map whose game takes nothing the player carries.
    const std::string here = setup.Binding("map");
    const auto& maps = ShippedContent()->expeditions;
    const auto at = static_cast<std::size_t>(std::ranges::find(maps, here, &PW::ExpeditionContent::name) - maps.begin());
    REQUIRE(at < maps.size());
    setup.Press(I::KeyCode::ArrowLeft);
    CHECK_MESSAGE(setup.Binding("map") == MapLabel(maps[(at + maps.size() - 1) % maps.size()].id), "[pvp-solo-arrows] the one before: " << setup.Binding("map"));
    bool notTaken = false;
    for (std::size_t i = 0; i < ShippedContent()->expeditions.size() && !notTaken; ++i) {
        ClickAt(setup, ElementCentre(setup, "map_next"));
        notTaken = setup.Binding("weapon") == "持ち込めません" && setup.Binding("pack") == "持ち込めません";
    }
    CHECK_MESSAGE(notTaken, "[pvp-room-gear] the training takes nothing");
    // An id is never what the player reads.
    for (std::size_t i = 0; i < maps.size(); ++i) {
        ClickAt(setup, ElementCentre(setup, "map_next"));
        CHECK_MESSAGE(std::ranges::find(maps, setup.Binding("map"), &PW::ExpeditionContent::id) == maps.end(), "[pvp-map-no-id] " << setup.Binding("map"));
    }
    // Space starts the map shown.
    setup.Press(I::KeyCode::Space);
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::SoloGame, "[pvp-solo-space-starts]");
}

TEST_CASE("client: rooms: the pause says how long is left, in the HUD's stead, and opens on 続ける") {
    TempDirectory directory;
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    SoloSafehouse(setup);
    // Away from home (the raid): its limit goes on being told on the pause, which opens on 続ける.
    static_cast<void>(IntoRaid(setup));
    const auto hudTells = [&setup] {
        const auto* sprite = setup.Client().Get<R::Sprite>(3'000'028);
        return sprite != nullptr && !std::holds_alternative<std::monostate>(sprite->image);
    };
    REQUIRE_MESSAGE(FramesUntil(setup, hudTells, 60), "[pvp-pause-time] the HUD tells it while playing");
    TapEscape(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
    const std::string left = setup.Binding("time_left");  // (the raid's 15 minutes, just begun)
    CHECK_MESSAGE((left == "残り 15:00" || left.find("残り 14:") == 0), "[pvp-pause-time] " << left);
    setup.Frames(2);
    CHECK_MESSAGE(!hudTells(), "[pvp-pause-time-once] not over the pause's own");
    CHECK_MESSAGE(PageBinding(setup, "pause", "has_time_limit") == "true", "[pvp-pause-time]");
    setup.Press(I::KeyCode::Enter);
    setup.Frames(3);
    CHECK_MESSAGE(Canvas(setup).empty(), "[pvp-pause-focus-resume] Enter goes on with the game: " << Canvas(setup));
}

TEST_CASE("client: rooms: the loading page's words") {
    TempDirectory directory;
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::SoloRoom}, directory.Utf8());
    setup.Load();
    for (int i = 0; i < 8 && setup.Binding("map") != "セーフハウス"; ++i) ClickAt(setup, ElementCentre(setup, "map_next"));
    setup.Press(I::KeyCode::Space);
    REQUIRE(setup.Screen().screen == PC::Screen::SoloGame);
    setup.Frames(1);
    REQUIRE(Canvas(setup) == "loading");
    CHECK_MESSAGE(setup.Binding("map") == "セーフハウス", "[pvp-loading-map] " << setup.Binding("map"));
    CHECK_MESSAGE(setup.Binding("mode") == "シングルプレイ・制限時間 15 分", "[pvp-loading-map] " << setup.Binding("mode"));
    // (read without waiting for the document to be laid out: the loading may be over by then)
    const auto* page = setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root());
    CHECK_MESSAGE((page != nullptr && page->Find("has_map") != nullptr && std::get<bool>(*page->Find("has_map"))), "[pvp-loading-map]");
    std::set<std::string> shares;
    double last = 0.0;
    bool told = true;
    bool onwards = true;
    bool alone = true;
    static_cast<void>(FramesUntil(setup, [&] {
        if (Canvas(setup) == "loading") {
            const double share = std::get<double>(*setup.Client().Get<GYO::Engine::Ui::UiBindings>(setup.Root())->Find("progress"));
            told = told && setup.Binding("percent") == std::to_string(std::lround(share * 100.0)) + "%";
            onwards = onwards && share >= last;
            last = share;
            shares.insert(setup.Binding("percent"));
            alone = alone && setup.Binding("loading") != "ほかのプレイヤーを待っています…";
        }
        return Canvas(setup).empty();
    }, 2000));
    CHECK_MESSAGE(shares.size() > 1, "[pvp-loading-percent] " << shares.size());
    CHECK_MESSAGE(told, "[pvp-loading-percent] the bar's own share");
    CHECK_MESSAGE(onwards, "[pvp-loading-percent] never back");
    CHECK_MESSAGE(alone, "[pvp-loading-alone] a solo game waits for no other player");
}

TEST_CASE("client: rooms: a room says why the save does not read, where it cannot say what the player takes") {
    TempDirectory directory;
    FakeGateway gateway;
    std::filesystem::create_directories(directory.path);
    {
        std::ofstream out(PC::SavePath(directory.Utf8()), std::ios::binary);
        out << R"({"version": 7, "carried": []})";
    }
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
    setup.Load();
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("member_count") == "1"; }));
    CHECK_MESSAGE(setup.Binding("status").find("記録の形式が違います") != std::string::npos, "[pvp-room-save-unreadable] " << setup.Binding("status"));
}

// The pages tell one time limit and one entry of a map, before a team rule is chosen for it.
TEST_CASE("client: rooms: a stage's time limit and what it takes are the same whichever team rule plays it, alone or together") {
    const PW::GameContent& game = *ShippedContent();
    for (std::size_t stage = 0; stage < game.rules.stages.size(); ++stage) {
        const PW::RuleTables alone = game.RulesOf(PW::WorldEnd::Local, game.rules.solo, stage).tables;
        for (std::size_t teamRules = 0; teamRules < game.rules.teamRules.size(); ++teamRules) {
            const PW::RuleTables together = game.RulesOf(PW::WorldEnd::Client, teamRules, stage).tables;
            CAPTURE(game.rules.stages[stage].id);
            CAPTURE(game.rules.teamRules[teamRules].id);
            CHECK_MESSAGE(together.timeLimit.seconds == alone.timeLimit.seconds, "[pvp-map-rules-one]");
            CHECK_MESSAGE((together.entry.Takes() == alone.entry.Takes() && together.entry.Wears() == alone.entry.Wears()), "[pvp-map-rules-one]");
        }
    }
}

TEST_CASE("client: rooms: on 16:9, 16:10 and 21:9 the menu, the rooms, and the loading page reach the window's edges; their pages and the pause are in the middle, their buttons apart") {
    TempDirectory directory;
    FakeGateway gateway;
    const auto fits = [](Setup& setup, const std::string_view canvas, const std::string& bar, const std::string& content) {
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageShown(setup, canvas) != 0; }, 400), canvas);
        for (const GYO::Engine::Math::Vec2 size : kWindowSizes) {
            ResizeWindow(setup, size);
            CheckPageFits(setup, canvas, bar, content, size);
        }
        ResizeWindow(setup, kWindowSizes.front());
    };
    {
        Setup room(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Room, .room = 3}, directory.Utf8(), gateway.Address());
        REQUIRE(FramesUntil(room, [&] { return PageBinding(room, "room", "owner") == "true"; }));
        fits(room, "room", "room_bar", "room_stage");
    }
    Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8());
    fits(setup, "menu", "menu_bar", "menu_stage");
    setup.Press(I::KeyCode::Enter);  // シングルプレイ
    fits(setup, "solo_room", "solo_bar", "solo_stage");
    setup.Press(I::KeyCode::Space);
    fits(setup, "loading", "loading_low", "loading_stage");
    PlaySolo(setup);
    TapEscape(setup);
    fits(setup, "pause", "", "pause");
}

// However much was taken out, the box shows all of it, a page at a time (▲ and ▼; none where one page holds it).
TEST_CASE("client: extraction: the figure stands clear of what the page writes, whatever the window's shape") {
    TempDirectory directory;
    PC::ScreenChange back{.screen = PC::Screen::SoloGame, .arena = "safehouse_team", .expedition = "safehouse_team", .stage = "safehouse"};
    back.round = PC::RoundSummary{.title = "撤離しました", .record = "記録しました", .recorded = true};
    Setup setup(1, 4, 0, back, directory.Utf8(), std::nullopt, {}, 0, [](PC::ClientStart& start) { start.name = "小林"; });
    HomeWithBox(setup);
    // 16:9, 16:10, 21:9, 4:3.
    for (const GYO::Engine::Math::Vec2i window : {GYO::Engine::Math::Vec2i{1920, 1080}, {1920, 1200}, {2520, 1080}, {1440, 1080}}) {
        CAPTURE(window.x);
        CAPTURE(window.y);
        setup.Next().sizes.push_back(W::WindowResized{window, 1.0F, {}});
        setup.Frames(3);
        const GYO::Engine::Math::Rect figure = FigureInWindow(setup);
        const GYO::Engine::Math::Vec2 name = ElementCentre(setup, "round_player");
        // In the page's units (a window wider than 16:9 has its height's, another its width's).
        const float unit = std::min(static_cast<float>(window.x) / 1920.0F, static_cast<float>(window.y) / 1080.0F);
        CHECK_MESSAGE(figure.y + figure.height <= name.y - 26.0F * unit, "[pvp-result-figure-clear] its feet at " << figure.y + figure.height << ", the name's box at " << name.y - 26.0F * unit);
        CHECK_MESSAGE(name.y + 26.0F * unit <= ElementCentre(setup, "round_bar").y - 40.0F * unit, "[pvp-result-figure-clear] the name above the bar");
        CHECK_MESSAGE(figure.y >= ElementCentre(setup, "round_head_line").y, "[pvp-result-figure-clear] its head under the heading");
        CHECK_MESSAGE(figure.x >= ElementCentre(setup, "round_end_line").x + 204.0F * unit, "[pvp-result-figure-clear] right of the results");
        CHECK_MESSAGE(figure.x + figure.width <= ElementCentre(setup, "round_items_line").x - 204.0F * unit, "[pvp-result-figure-clear] left of the items");
    }
}

TEST_CASE("client: extraction: the page's buttons take the pointer: the pages, and both ways to close it") {
    TempDirectory directory;
    PC::ScreenChange back{.screen = PC::Screen::SoloGame, .arena = "safehouse_team", .expedition = "safehouse_team", .stage = "safehouse"};
    back.round = PC::RoundSummary{.title = "撤離しました", .record = "記録しました", .recorded = true};
    for (std::uint32_t i = 1; i <= 27; ++i) back.round->items.push_back({"item_" + std::to_string(i), i, 1});
    Setup setup(1, 4, 0, back, directory.Utf8());
    HomeWithBox(setup);
    const auto click = [&](const std::string_view button) {
        ClickAt(setup, ElementCentre(setup, button));
        setup.Frames(2);
    };
    click("round_next");
    CHECK_MESSAGE(setup.Binding("round_page") == "2 / 5", "[pvp-result-click] the next page: " << setup.Binding("round_page"));
    click("round_prev");
    click("round_prev");
    CHECK_MESSAGE(setup.Binding("round_page") == "5 / 5", "[pvp-result-click] the page before: " << setup.Binding("round_page"));
    std::string closes;
    SUBCASE("the button") { closes = "round_close"; }
    SUBCASE("the bar's Esc") { closes = "round_esc"; }
    click(closes);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return Canvas(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 60),
                  "[pvp-result-click] closed, the game goes on: " << closes);
}

TEST_CASE("client: extraction: the box turns the pages of a long list: every item once, in order") {
    TempDirectory directory;
    PC::RoundSummary round{.title = "撤離しました", .record = "記録しました", .recorded = true};
    std::vector<std::string> expected;
    for (std::uint32_t i = 1; i <= 27; ++i) {
        // Kinds the game does not have are shown by their ids.
        const std::string id = "item_" + std::to_string(i);
        round.items.push_back({id, i, 1});
        expected.push_back(id + " × " + std::to_string(i));
    }
    PC::ScreenChange back{.screen = PC::Screen::SoloGame, .arena = "safehouse_team", .expedition = "safehouse_team", .stage = "safehouse"};
    back.round = round;
    Setup setup(1, 4, 0, back, directory.Utf8(), std::nullopt, {}, 0, [](PC::ClientStart& start) { start.name = "小林"; });
    HomeWithBox(setup);
    CHECK_MESSAGE(setup.Binding("round_player") == "小林", "[pvp-result-name] " << setup.Binding("round_player"));
    CHECK_MESSAGE(Paged(setup), "[pvp-extract-box-pages] the pager is shown");
    CHECK_MESSAGE(setup.Binding("round_page") == "1 / 5", "[pvp-extract-box-pages] " << setup.Binding("round_page"));
    std::vector<std::string> seen;
    // Close, ▲, ▼: the third button turns to the next page.
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Tab);
    for (int page = 0; page < 5; ++page) {
        std::vector<std::string> lines = BoxItems(setup);
        // A first page that held everything, the others nothing, would show every item once too.
        CHECK_MESSAGE(lines.size() == (page < 4 ? 6U : 3U), "[pvp-extract-box-pages] page " << page + 1 << " holds " << lines.size());
        for (std::string& line : lines) seen.push_back(std::move(line));
        setup.Press(I::KeyCode::Enter);
        setup.Frames(2);
    }
    CHECK_MESSAGE(seen == expected, "[pvp-extract-box-pages] every item once: " << seen.size());
    CHECK_MESSAGE(setup.Binding("round_page") == "1 / 5", "[pvp-extract-box-pages] past the last, the first again");
    // ▲, three on from ▼ (Esc's button, past the last the first again): from the first page, the last.
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Tab);
    setup.Press(I::KeyCode::Enter);
    setup.Frames(2);
    CHECK_MESSAGE(setup.Binding("round_page") == "5 / 5", "[pvp-extract-box-pages] before the first, the last: " << setup.Binding("round_page"));
    TapEscape(setup);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return Canvas(setup).empty(); }, 60), "[pvp-extract-box-pages] Esc closes it");
}

// Survival's way back (pvp-extraction-loop declaration 2.4; J9 to J11): the Match settles the player's round, and the
// player is on its own in the safehouse, the room left behind it.
namespace {

const std::string kAlonePrompt = "[E] 一人で出発する";

// A multiplayer game of a Gateway's room 3 (none given: a Gateway nobody answers at) whose map is the shipped expedition,
// handed in and played, against a hand-in Match (the leg it plays does not matter here: what the settlement does is the
// expedition's).
std::unique_ptr<Setup> RoomGame(const TempDirectory& directory, std::optional<GYO::Engine::OS::SocketAddress> gateway = std::nullopt) {
    WriteStart(directory, MultiSave());
    PC::ScreenChange game = GameScreen();
    game.room = 3;
    game.expedition = "safehouse_team";
    auto setup = std::make_unique<Setup>(1, 4, 0, game, directory.Utf8(), gateway, std::vector<std::uint64_t>{}, 0,
                                         std::function<void(PC::ClientStart&)>{}, nullptr, ShippedContent(), 0, nullptr, HandInMatch());
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    return setup;
}

int LeavesAsked(FakeGateway& gateway) {
    int asked = 0;
    for (const FakeGateway::Seen& seen : gateway.Requests()) asked += seen.method == "POST" && seen.target == "/v1/rooms/3/leave" ? 1 : 0;
    return asked;
}

// The box closed, the safehouse is played: the game has the pointer, and its gate says the player goes alone.
void PlayHome(Setup& setup) {
    PressOn(setup, "round");
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Canvas(setup).empty() && PC::StatusOf(setup.Client()).captured; }, 60),
                    "[pvp-extract-survival-plays] " << Canvas(setup));
    const K::EntityId home = PW::OwnPlayer(setup.Solo());
    REQUIRE(home != 0);
    setup.Solo().GetMut<PW::PlayerBody>(home)->feet = kAtGateSide;
    CHECK_MESSAGE(FramesUntil(setup, [&] { return Prompt(setup) == kAlonePrompt; }), "[pvp-extract-survival-alone] " << Prompt(setup));
}

// The safehouse's pause leads to the lobby.
void HomeToLobby(Setup& setup) {
    TapEscape(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
    CHECK_MESSAGE(setup.Binding("evacuate_label") == "ロビーに戻る", "[pvp-extract-survival-lobby] " << setup.Binding("evacuate_label"));
    PressWayOut(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !OnSafehouse(setup); }, 60), "[pvp-extract-survival-lobby]");
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::Lobby, "[pvp-extract-survival-lobby] " << setup.Screen().status);
}

} // namespace

TEST_CASE("client: extraction: survival: out: the save written, then the room left, the safehouse alone with the box; a slow Gateway holds nothing up; left once") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.Hold("POST", "/v1/rooms/3/leave");
    auto setup = RoomGame(directory, gateway.Address());
    GameWorld(*setup->match).ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen != PC::Screen::MultiGame; }, 200), "[pvp-extract-survival-home]");
    REQUIRE_MESSAGE(OnSafehouse(*setup), "[pvp-extract-survival-home] " << setup->Screen().status);
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE(save.carried == PlayerLoadout(), "[pvp-extract-survival-save-first] written before the screen changes");
    CHECK_MESSAGE(!save.entry, "[pvp-extract-survival-save-first] the entry cleared");
    REQUIRE_MESSAGE(RunUntil(*setup, [&] { return gateway.Held() == 1; }), "[pvp-extract-survival-leave] the leave is sent from the safehouse");
    HomeWithBox(*setup);
    CHECK_MESSAGE(setup->client->Buffer().Find<N::NetService>()->Client() == nullptr, "[pvp-extract-survival-home] connected to no Match");
    CHECK_MESSAGE(setup->Binding("round_cause") == "extracted", "[pvp-extract-survival-box] " << setup->Binding("round_cause"));
    CHECK_MESSAGE(Headline(*setup) == "撤離成功", "[pvp-result-headline] " << Headline(*setup));
    REQUIRE_MESSAGE(setup->Screen().round.has_value(), "[pvp-extract-survival-box]");
    CHECK_MESSAGE(setup->Screen().round->title == "撤離しました", "[pvp-extract-survival-box] " << setup->Screen().round->title);
    CHECK_MESSAGE(setup->Screen().round->deaths == 0, "[pvp-extract-survival-box] " << setup->Screen().round->deaths);
    CHECK_MESSAGE(setup->Binding("round_record") == "記録しました", "[pvp-extract-survival-box] " << setup->Binding("round_record"));
    CHECK_MESSAGE(setup->Binding("round_record_tone") == "good", "[pvp-result-record-tone] " << setup->Binding("round_record_tone"));
    CHECK_MESSAGE(BoxItems(*setup) == (std::vector<std::string>{"ネイラー × 1", "釘 × 240"}), "[pvp-extract-survival-box] what the save was written with");
    PlayHome(*setup);
    CHECK_MESSAGE(LeavesAsked(gateway) == 1, "[pvp-extract-survival-leave] still not answered: the safehouse is played all the same");
    gateway.Release();
    const std::string before = FileText(PC::SavePath(directory.Utf8()));
    HomeToLobby(*setup);
    // The lobby lists the rooms once the leave is over: the calls go one at a time.
    REQUIRE(RunUntil(*setup, [&] { return Asked(gateway, "GET", "/v1/rooms"); }));
    setup->Frames(60);
    CHECK_MESSAGE(LeavesAsked(gateway) == 1, "[pvp-extract-survival-leave-once] " << LeavesAsked(gateway));
    CHECK_MESSAGE(FileText(PC::SavePath(directory.Utf8())) == before, "[pvp-extract-survival-lobby] the save untouched");
}

// The user's rule (the inventory excludes going out, and the other way round) where the Match answers: at the raid's own
// point, over a link that may lose the press. The gate's case is the departure's.
TEST_CASE("client: extraction: survival: with the inventory open E at a point does nothing; E asked, Tab opens none until the player is home") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto raid = ShippedContent()->FindArena("kiriyu_extraction_250m");
    const auto stage = ShippedContent()->FindStage("raid");
    REQUIRE((raid.has_value() && stage.has_value()));
    PC::ScreenChange game = GameScreen();
    game.room = 3;
    game.expedition = "safehouse_team";
    Setup setup(1, 4, *raid, game, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr, ShippedContent(), 0, nullptr,
                [stage](PW::WorldOptions& options) {
                    HandInMatch()(options);
                    options.stage = *stage;
                });
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PC::StatusOf(setup.Client()).playing; }, 20'000), "the raid's map was read: " << setup.Screen().status);
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    REQUIRE(TurnTo(setup, match, own, 0.0F));
    StandAtPoint(match, own);
    const auto prompted = [&] { return Prompt(setup) == "[E] 撤離する"; };
    const auto opens = [&](const int frames) {
        TapTab(setup);
        return FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, frames);
    };
    REQUIRE_MESSAGE(FramesUntil(setup, prompted), "[pvp-extract-prompt] " << Prompt(setup));
    REQUIRE(opens(400));
    TapE(setup);
    setup.Frames(60);
    CHECK_MESSAGE((CanvasShown(setup, "inventory") && match.Get<PW::PlayerBody>(own) != nullptr), "[pvp-extract-multi-bag-open] still in the raid");
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return Canvas(setup).empty() && PC::StatusOf(setup.Client()).captured && prompted(); }, 60));
    CutLink(setup, true);
    TapE(setup);
    CHECK_MESSAGE(!opens(20), "[pvp-extract-multi-bag-asked] the Match not heard");
    CutLink(setup, false);
    setup.Frames(60);
    REQUIRE_MESSAGE(prompted(), "the press was lost: " << Canvas(setup) << ", " << setup.Screen().status);
    TapE(setup);
    TapTab(setup);
    CHECK_MESSAGE((FramesUntil(setup, [&] { return CanvasShown(setup, "inventory") || OnSafehouse(setup); }, 400) && OnSafehouse(setup)),
                  "[pvp-extract-multi-bag-asked] " << Canvas(setup) << ", " << setup.Screen().status);
    HomeWithBox(setup);
    CHECK_MESSAGE(ReadBack(directory).carried == PlayerLoadout(), "[pvp-extract-multi-bag-asked] what it took out is written");
}

// The same rule where E opened the page (pvp-corpse-open, pvp-opened-target): a chest, a corpse and a pack on the ground,
// each with an extraction point beside it, over a latency: the page comes some frames after its E, the aim gone on.
namespace {

enum class Searched : std::uint8_t { Chest, Corpse, Pack };

class BesidePoint final {
public:
    // The own player handed in, before what is to be searched and looking down at it.
    explicit BesidePoint(const Searched what) {
        WriteStart(directory_, MultiSave());
        const auto stage = ShippedContent()->FindStage("raid");
        REQUIRE(stage.has_value());
        PC::ScreenChange game = GameScreen();
        game.room = 3;
        game.expedition = "safehouse_team";
        const std::string point = R"({"id": 502, "set": "extracts", "data": {"at": [5.4, 0.0, 4.0], "yaw": 0.0, "size": [1.2, 2.4, 1.2], "color": [0.2, 0.8, 0.9]}})";
        const std::string chest = what == Searched::Chest ? ChestObject(501, {7.0F, 0.0F, 5.0F}, "known_crate", 12) + ", " : std::string();
        setup_ = std::make_unique<Setup>(1, 4, 0, game, directory_.Utf8(), std::nullopt, std::vector<std::uint64_t>{}, 8,
                                         std::function<void(PC::ClientStart&)>{}, nullptr, ChestContent(chest + point), 0, nullptr,
                                         [stage](PW::WorldOptions& options) {
                                             HandInMatch()(options);
                                             options.stage = *stage;
                                         });
        REQUIRE(FramesUntil(*setup_, [&] { return Received(directory_); }, 2000));
        setup_->Shown();
        WithinRollback(*setup_);
        K::World& match = Match();
        own_ = PW::OwnPlayer(setup_->Sim());
        REQUIRE(own_ != 0);
        id_ = what == Searched::Chest ? kChest : K::EntityId{7'300'001};
        layout_ = what == Searched::Chest ? "chest" : what == Searched::Corpse ? "corpse" : "ground";
        float height = 0.3F;
        float ahead = 1.0F;
        if (what == Searched::Corpse) {
            match.Insert(id_, PW::Corpse{.character = 0, .user = 9'000, .at = {7.0F, 0.0F, 5.0F}, .yaw = 0.0F, .tick = TickOf(match)});
            REQUIRE(FramesUntil(*setup_, [&] { return setup_->Sim().Get<GYO::Engine::Transform::Transform>(id_) != nullptr; }));
            const GYO::Engine::Math::Vec3 middle = setup_->Sim().Get<GYO::Engine::Transform::Transform>(id_)->translation;
            height = middle.y;
            ahead = middle.z - 4.0F;
        } else if (what == Searched::Pack) {
            match.Insert(id_, PW::Item{*PW::FindItem(*match.Resource<PW::GameRules>(), "pack_basic")});
            match.Insert(id_, PW::OnGround{.position = {7.0F, 0.25F, 5.0F}, .yaw = 0.0F});
            PutMore(match, id_);
        }
        LookDownAt(*setup_, own_, height, ahead);
        down_ = std::atan2(1.6F - height, ahead) / 0.0025F;
        REQUIRE(FocusOn(*setup_, id_));
    }

    // The page closed and the search ended (the player away for a while), looking down at it again.
    void Again() {
        ClosePage(*setup_);
        const GYO::Engine::Math::Vec3 before = Match().Get<PW::PlayerBody>(own_)->feet;
        Match().GetMut<PW::PlayerBody>(own_)->feet.z -= 6.0F;
        REQUIRE(FramesUntil(*setup_, [&] { return setup_->Sim().Get<PW::Searching>(own_)->holder == 0U; }));
        Match().GetMut<PW::PlayerBody>(own_)->feet = before;
        setup_->Next().motions.push_back(I::MouseMotion{{1.5707963F / object_fps_pvp::present::MouseRadiansPerCount, down_}, {}});
        REQUIRE(FocusOn(*setup_, id_));
    }

    Setup& Game() { return *setup_; }
    K::World& Match() { return GameWorld(*setup_->match); }
    const TempDirectory& Directory() const { return directory_; }
    const std::string& Layout() const { return layout_; }
    bool InRaid() { return Match().Get<PW::PlayerBody>(own_) != nullptr; }

    // E at it, and the aim at once onto the point: there before the Match's answer, no page yet.
    void SearchThenAim() {
        TapE(*setup_);
        setup_->Next().motions.push_back(I::MouseMotion{{-1.5707963F / object_fps_pvp::present::MouseRadiansPerCount, -down_}, {}});
        REQUIRE_MESSAGE(FramesUntil(*setup_, [&] { return Prompt(*setup_) == "[E] 撤離する"; }, 8), Prompt(*setup_));
        REQUIRE_MESSAGE((PageOf(*setup_).empty() && setup_->Sim().Get<PW::Searching>(own_)->holder == 0U), "the premise: not answered");
    }

    // To the frame the Match begins the search. Its answer is a fixed latency away from there; from the press it is not:
    // how far the Client runs ahead of the Match differs from one game to the next.
    void SearchBegins() {
        const auto searched = [&] { return Match().Get<PW::Searching>(own_)->holder == id_; };
        REQUIRE_MESSAGE(!searched(), "the premise: the Match has not heard of it");
        REQUIRE(FramesUntil(*setup_, searched, 60));
        REQUIRE_MESSAGE(PageOf(*setup_).empty(), "the premise: not open yet");
    }

private:
    TempDirectory directory_;
    std::unique_ptr<Setup> setup_;
    K::EntityId own_ = 0;
    K::EntityId id_ = 0;
    std::string layout_;
    float down_ = 0.0F;
};

} // namespace

TEST_CASE("client: extraction: survival: a chest, a corpse or a pack: its page open, E at a point does nothing; E at the point before the answer: out, and no page") {
    for (const Searched what : {Searched::Chest, Searched::Corpse, Searched::Pack}) {
        CAPTURE(static_cast<int>(what));
        BesidePoint at(what);
        Setup& setup = at.Game();
        at.SearchThenAim();
        REQUIRE(FramesUntil(setup, [&] { return PageOf(setup) == "inventory"; }, 60));
        std::vector<std::string> pages = PagesAfterE(setup, 60);
        CHECK_MESSAGE((pages == std::vector<std::string>{at.Layout()} && PageOf(setup) == "inventory"), "[pvp-extract-searched-open] the page stays");
        CHECK_MESSAGE(at.InRaid(), "[pvp-extract-searched-open] still in the raid");
        at.Again();
        at.SearchThenAim();
        pages = PagesAfterE(setup, 1);
        for (int i = 0; i < 400 && !OnSafehouse(setup); ++i) PagesOver(setup, 1, pages);
        CHECK_MESSAGE(pages.empty(), "[pvp-extract-searched-asked]");
        HomeWithBox(setup);
        CHECK_MESSAGE(ReadBack(at.Directory()).carried == PlayerLoadout(), "[pvp-extract-searched-asked] what it took out is written");
    }
}

TEST_CASE("client: extraction: survival: E at a chest, then at a point the Match does not take: no page; Tab then opens the own page") {
    BesidePoint at(Searched::Chest);
    Setup& setup = at.Game();
    at.SearchThenAim();
    at.Match().Despawn(PW::SceneEntity(502));
    CHECK_MESSAGE(PagesAfterE(setup, 120).empty(), "[pvp-extract-searched-forgotten]");
    REQUIRE_MESSAGE(at.InRaid(), "the premise: not taken");
    CHECK_MESSAGE(PagesAfter(setup, I::KeyCode::Tab, 60) == std::vector<std::string>{"worn"}, "[pvp-extract-searched-forgotten] Tab");
}

// About the frame the page comes in: E at the point is the way out or nothing, never both.
TEST_CASE("client: extraction: survival: E at a point as a chest's page opens, or in one of the two frames before: out, or the page, never both") {
    int opens = 0;
    {
        BesidePoint at(Searched::Chest);
        at.SearchThenAim();
        at.SearchBegins();
        while (PageOf(at.Game()).empty() && opens < 60) {
            at.Game().Frame();
            ++opens;
        }
        REQUIRE_MESSAGE((opens > 2 && opens < 60), "the premise: some frames before it opened: " << opens);
        CHECK_MESSAGE(PagesAfterE(at.Game(), 60) == std::vector<std::string>{at.Layout()}, "[pvp-extract-searched-either] as it opens: the page");
        CHECK_MESSAGE(at.InRaid(), "[pvp-extract-searched-either] as it opens: not out");
    }
    bool out = false;
    for (const int before : {1, 2}) {
        CAPTURE(before);
        BesidePoint at(Searched::Chest);
        at.SearchThenAim();
        at.SearchBegins();
        std::vector<std::string> pages;
        PagesOver(at.Game(), opens - before, pages);
        REQUIRE_MESSAGE(pages.empty(), "the premise: not open yet");
        const bool shown = !PagesAfterE(at.Game(), 120).empty();
        CHECK_MESSAGE(shown == at.InRaid(), "[pvp-extract-searched-either] page " << shown);
        out = out || !shown;
    }
    CHECK_MESSAGE(out, "the premise: before it opened, the way out is taken");
}

TEST_CASE("client: extraction: survival: failed: nothing carried, the entry cleared, the box says so; with no Gateway to answer the safehouse is played") {
    TempDirectory directory;
    auto setup = RoomGame(directory);
    K::World& match = GameWorld(*setup->match);
    const auto life = [&] { return match.Get<PW::PlayerCombat>(PlayerOf(match, 1))->life; };
    std::string cause;
    std::string headline;
    std::optional<std::string> played;
    std::optional<std::vector<std::string>> lost;
    SUBCASE("lying dead") {
        // Played for some seconds, then dead for one: only the first count.
        setup->Frames(130);
        match.GetMut<PW::PlayerBody>(PlayerOf(match, 1))->feet.y = match.Resource<PW::GameRules>()->arena.killHeight - 1.0F;
        setup->Frames(60);
        REQUIRE(life() == sim::LifeState::Dead);
        const std::uint64_t died = match.Get<PW::PlayerCombat>(PlayerOf(match, 1))->lifeTick;
        played = object_fps_pvp::present::PlayedText(static_cast<std::uint32_t>((died - match.Resource<PW::MatchInfo>()->startTick) / 64));
        REQUIRE(*played != "00:00");
        lost = std::vector<std::string>{"ネイラー × 1", "釘 × 240"};
        cause = "died";
        headline = "死亡";
    }
    SUBCASE("died once, alive again as the time is up") {
        KillAtMatch(*setup);
        setup->Frames(60);
        REQUIRE(life() == sim::LifeState::Alive);
        cause = "time_up";
        headline = "時間切れ";
    }
    match.ResourceMut<EndRounds>()->failed.push_back(1);
    HomeWithBox(*setup);
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE(save.carried.empty(), "[pvp-extract-survival-failed] " << FileText(PC::SavePath(directory.Utf8())));
    CHECK_MESSAGE(!save.entry, "[pvp-extract-survival-failed]");
    CHECK_MESSAGE(save.record == (PC::PlayerRecord{1, 1}), "[pvp-extract-survival-failed] " << save.record.deaths);
    REQUIRE_MESSAGE(setup->Screen().round.has_value(), "[pvp-extract-survival-failed]");
    CHECK_MESSAGE(setup->Screen().round->title == "撤離できませんでした", "[pvp-extract-survival-failed] " << setup->Screen().round->title);
    CHECK_MESSAGE(setup->Screen().round->deaths == 1, "[pvp-extract-survival-failed] " << setup->Screen().round->deaths);
    CHECK_MESSAGE(setup->Screen().round->record == "記録しました", "[pvp-extract-survival-failed] " << setup->Screen().round->record);
    CHECK_MESSAGE(setup->Binding("round_cause") == cause, "[pvp-result-cause-multi] " << setup->Binding("round_cause"));
    CHECK_MESSAGE(setup->Binding("round_record") == "物資は持ち帰れませんでした", "[pvp-result-record-multi] " << setup->Binding("round_record"));
    CHECK_MESSAGE(Headline(*setup) == headline, "[pvp-result-headline] " << Headline(*setup));
    if (played) CHECK_MESSAGE(setup->Binding("round_time") == *played, "[pvp-result-time] " << setup->Binding("round_time") << ", not " << *played);
    if (lost) CHECK_MESSAGE(BoxItems(*setup) == *lost, "[pvp-result-lost-multi] all it had as it died is gone");
    CHECK_MESSAGE(!SaysKept(*setup), "[pvp-result-kept] handed in, it is lost");
    PlayHome(*setup);
}

TEST_CASE("client: extraction: survival: a settlement that cannot be written: the lobby says why, once; the room is kept for the next try") {
    TempDirectory directory;
    FakeGateway gateway;
    auto setup = RoomGame(directory, gateway.Address());
    KillAtMatch(*setup);
    setup->Frames(90);
    // The player's directory becomes a file: the save at its path can be neither read nor written.
    const std::filesystem::path moved = directory.path.string() + ".moved";
    std::filesystem::rename(directory.path, moved);
    { std::ofstream(directory.path, std::ios::binary) << "not a directory"; }
    GameWorld(*setup->match).ResourceMut<EndRounds>()->users.push_back(1);
    const bool left = FramesUntil(*setup, [&] { return setup->Screen().screen != PC::Screen::MultiGame; }, 200);
    const std::string status = setup->Screen().status;
    std::filesystem::remove(directory.path);
    std::filesystem::rename(moved, directory.path);
    REQUIRE(left);
    CHECK_MESSAGE(setup->Screen().screen == PC::Screen::Lobby, "[pvp-extract-survival-unwritten]");
    CHECK_MESSAGE(status.starts_with("対戦が終わりました。記録できません: "), "[pvp-extract-survival-unwritten] " << status);
    CHECK_MESSAGE(status.find("死亡数") == std::string::npos, "[pvp-extract-survival-unwritten] the deaths are not tried again: " << status);
    REQUIRE(RunUntil(*setup, [&] { return Asked(gateway, "GET", "/v1/rooms"); }));
    CHECK_MESSAGE(LeavesAsked(gateway) == 0, "[pvp-extract-survival-unwritten] the room is kept");
    CHECK_MESSAGE(ReadBack(directory).entry.has_value(), "[pvp-extract-survival-unwritten] the entry stays: the next start asks the Match again");
}

TEST_CASE("client: extraction: survival: from the safehouse the player sets off alone, by the single player's rules; its way out stays the lobby") {
    TempDirectory directory;
    const std::string path = PC::SavePath(directory.Utf8());
    REQUIRE(PC::WriteSave(path, RaidSave()).has_value());
    Setup setup(1, 4, 0,
                PC::ScreenChange{.screen = PC::Screen::SoloGame, .arena = "safehouse_team", .expedition = "safehouse_team", .stage = "safehouse", .afterMulti = true},
                directory.Utf8());
    PlaySolo(setup);
    static_cast<void>(IntoRaid(setup, kAlonePrompt));
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::SoloGame, "[pvp-extract-survival-solo-rules]");
    CHECK_MESSAGE(setup.Screen().carried == RaidSave().carried, "[pvp-extract-survival-solo-rules] with what the save carries");
    CHECK_MESSAGE(setup.client->Buffer().Find<N::NetService>()->Client() == nullptr, "[pvp-extract-survival-solo-rules] no Match");
    TapEscape(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "pause"); }, 400));
    PressWayOut(setup);
    CheckNothingOut(setup, path, 0, "撤離せずに戻りました", "gave_up", "途中で帰還");
    PlayHome(setup);
    HomeToLobby(setup);
}

TEST_CASE("client: extraction: survival: a single player's own game sends no call the lobby left waiting") {
    TempDirectory directory;
    FakeGateway gateway;
    gateway.Hold("GET", "/v1/rooms");
    Setup setup(1, 4, 0, PC::ScreenChange{.screen = PC::Screen::Lobby}, directory.Utf8(), gateway.Address());
    REQUIRE(RunUntil(setup, [&] { return gateway.Held() == 1; }));
    // Asked while the list is on its way: it waits its turn, and the player goes to play alone.
    setup.Client().ResourceMut<PC::GatewayClient>()->Ask("leave", PC::LeaveRequest(3, "key"));
    setup.Client().ResourceMut<PC::ScreenRequest>()->next =
        PC::ScreenChange{.screen = PC::Screen::SoloGame, .arena = "safehouse_team", .expedition = "safehouse_team", .stage = "safehouse"};
    setup.Frame();
    REQUIRE(OnSafehouse(setup));
    gateway.Release();
    PlaySolo(setup);
    static_cast<void>(RunUntil(setup, [&] { return LeavesAsked(gateway) != 0; }, 200));
    CHECK_MESSAGE(LeavesAsked(gateway) == 0, "[pvp-extract-survival-leave-only] its answer would find nobody");
}

// The way back of a team that goes on together (pvp-extraction-loop declaration 2.5; J15 to J17, J19): the shipped
// cooperation, a trip of the test's own (the raid, then the safehouse, then the raid again), the Match moving on between
// its frames. The other Client is connected and hands nothing in: it is still in the raid until it leaves (OtherLeaves).
namespace {

struct CoopGame {
    std::shared_ptr<PW::ExpeditionProgress> progress;
    std::shared_ptr<const PW::GameContent> content;
    std::unique_ptr<Setup> setup;
    const TempDirectory& directory;
    std::uint64_t request = 0;  // the first raid's

    // Handed in and played. room: the Gateway's room it came from (0: the Match's address).
    explicit CoopGame(const TempDirectory& given, const std::uint64_t room = 0, const std::function<void(PC::ClientStart&)>& adjust = QuickReconnect,
                      std::optional<GYO::Engine::OS::SocketAddress> gateway = std::nullopt) : directory(given) {
        WriteStart(directory, MultiSave());
        const auto raid = ShippedContent()->FindStage("raid");
        const auto cooperation = ShippedContent()->FindTeamRules("cooperation");
        REQUIRE((raid && cooperation));
        auto [trip, expedition] = WithExpedition(HoldContent(30.0), {Leg{BareArena(), *raid}, Leg{SafehouseArena(), SafehouseStage()}});
        content = std::move(trip);
        progress = std::make_shared<PW::ExpeditionProgress>(PW::ExpeditionProgress{expedition, 0, {}});
        PC::ScreenChange game = GameScreen();
        game.room = room;
        setup = std::make_unique<Setup>(1, 4, BareArena(), game, directory.Utf8(), gateway, std::vector<std::uint64_t>{}, 0, adjust, nullptr, content,
                                        *cooperation, nullptr, [progress = progress](PW::WorldOptions& options) {
                                            HandInMatch(600.0)(options);
                                            options.expedition = progress;
                                        });
        setup->afterMatchFrame = [this] { REQUIRE(static_cast<bool>(PW::MoveOnToNextLeg(*setup->match, *content, *progress))); };
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return Received(directory); }, 3000), setup->Screen().status);
        setup->Shown();
        request = ReadBack(directory).entry->request;
    }
    K::World& Match() { return GameWorld(*setup->match); }
    std::string File() { return FileText(PC::SavePath(directory.Utf8())); }
    void OtherLeaves() {
        for (const K::EntityId id : Match().Keys<N::Peer>()) {
            if (Match().Get<N::Peer>(id)->userId == 2) Match().ResourceMut<Leaves>()->sent.push_back(N::FromPeer<PW::LeaveMatch>{id, 2, {}});
        }
        REQUIRE(!Match().Resource<Leaves>()->sent.empty());
    }
    // The own player's round over, its Client on the page that waits.
    void Extract() {
        Match().ResourceMut<EndRounds>()->users.push_back(1);
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return CanvasShown(*setup, "waiting"); }, 200), "[pvp-extract-coop-waits] " << Canvas(*setup));
    }
    bool InSafehouse() { return setup->Screen().screen == PC::Screen::MultiGame && setup->Screen().stage == "safehouse" && PC::StatusOf(setup->Client()).playing; }
    void Home() {
        OtherLeaves();
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return InSafehouse(); }, 3000), "[pvp-extract-coop-home] " << setup->Screen().stage);
    }
    // From the safehouse to the raid again, with whoever the Match has there.
    void SetOff() {
        const std::uint64_t moves = progress->moves;
        Match().ResourceMut<PW::LegEnd>()->ended = true;
        REQUIRE(FramesUntil(*setup, [&] { return progress->moves == moves + 1; }, 60));
        REQUIRE(progress->leg == 0);
    }
    void CutOff() {
        CutLink(*setup, true);
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400),
                        "[pvp-extract-coop-resumes] " << setup->Screen().status);
    }
};

// The loading screen's 中止 pressed by one that waits there, joined again: asked before it leaves.
void AbortTheWait(Setup& setup) {
    REQUIRE(CanvasShown(setup, "loading"));
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen != PC::Screen::MultiGame || CanvasShown(setup, "leave"); }, 60),
                    "[pvp-extract-coop-abort-ask] " << Canvas(setup));
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::MultiGame, "[pvp-extract-coop-abort-ask] left unasked");
}

} // namespace

TEST_CASE("client: extraction: cooperation: out before the others: written, then waiting; the way out of it is the lobby, and costs nothing") {
    TempDirectory directory;
    FakeGateway gateway;
    CoopGame game(directory, 3, QuickReconnect, gateway.Address());
    Setup& setup = *game.setup;
    KillAtMatch(setup);
    setup.Frames(60);
    game.Match().ResourceMut<EndRounds>()->failed.push_back(1);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "waiting"); }, 200), "[pvp-extract-coop-waits] " << Canvas(setup));
    CHECK_MESSAGE(setup.Binding("title") == "撤離できませんでした", "[pvp-extract-coop-waits] " << setup.Binding("title"));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return setup.Binding("team_wait") == "仲間を待っています（1/2）"; }, 60),
                  "[pvp-extract-coop-count] " << setup.Binding("team_wait"));
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE((!save.entry && save.carried.empty() && save.record == PC::PlayerRecord{1, 1}), "[pvp-extract-coop-written] " << game.File());
    const std::string before = game.File();
    setup.Frames(120);
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::MultiGame, "[pvp-extract-coop-waits] the other still plays");
    CHECK_MESSAGE(LeavesAsked(gateway) == 0, "[pvp-extract-coop-waits] still of the room");
    CHECK_MESSAGE(PC::StatusOf(setup.Client()).hudStatus.empty(), "[pvp-extract-coop-no-status] " << PC::StatusOf(setup.Client()).hudStatus);
    // The other is cut off, its seat kept (as of one that was playing): the count follows, and it is still waited for.
    game.Match().ResourceMut<PW::SeatedPlayers>()->vacant[2] = {0, game.Match().Resource<WT::Tick>()->value};
    N::MemoryLinkImpairment lost;
    lost.lossPer10000 = 10000;
    setup.second.first.SetOutgoingImpairment(lost);
    setup.second.second.SetOutgoingImpairment(lost);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Binding("team_wait") == "仲間を待っています（1/1）"; }, 2000),
                    "[pvp-extract-coop-count] " << setup.Binding("team_wait"));
    // The way out asks once: a key too many goes back to waiting.
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "leave"); }, 60), "[pvp-extract-coop-ask] " << Canvas(setup));
    CHECK_MESSAGE(setup.Binding("leave_words") == "結果は記録済みです。仲間のところへは戻れません。", "[pvp-extract-coop-ask] " << setup.Binding("leave_words"));
    setup.Press(I::KeyCode::Enter);
    // Some frames on: a page asked for by the same key would be there by then.
    bool other = false;
    for (int i = 0; i < 20; ++i) {
        setup.Frame();
        other = other || Canvas(setup) == "pause" || Canvas(setup) == "loading";
    }
    REQUIRE_MESSAGE(CanvasShown(setup, "waiting"), "[pvp-extract-coop-ask-back] " << Canvas(setup));
    CHECK_MESSAGE(!other, "[pvp-extract-coop-ask-back] not by way of the pause or the loading screen");
    CHECK_MESSAGE(setup.Binding("team_wait") == "仲間を待っています（1/1）", "[pvp-extract-coop-ask-back] " << setup.Binding("team_wait"));
    CHECK_MESSAGE((setup.Screen().screen == PC::Screen::MultiGame && LeavesAsked(gateway) == 0), "[pvp-extract-coop-ask-back] still of the room");
    setup.Press(I::KeyCode::Enter);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "leave"); }, 60));
    ConfirmLeave(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }, 60), "[pvp-extract-coop-leave] at once");
    REQUIRE_MESSAGE(RunUntil(setup, [&] { return LeavesAsked(gateway) == 1; }), "[pvp-extract-coop-leave] the room too");
    CHECK_MESSAGE(game.File() == before, "[pvp-extract-coop-leave] nothing written: " << game.File());
}

TEST_CASE("client: extraction: cooperation: the round over while the game's leave is asked: the wait shows, and asks nothing the player did not") {
    TempDirectory directory;
    CoopGame game(directory);
    Setup& setup = *game.setup;
    // The inventory was open once: a System that reads the UI's actions on its page only holds the ones that came since.
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return !CanvasShown(setup, "inventory"); }, 60));
    AskLeave(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "leave"); }, 60));
    game.Match().ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE(FramesUntil(setup, [&] { return !ReadBack(directory).entry; }, 200));
    setup.Frames(20);
    CHECK_MESSAGE(CanvasShown(setup, "waiting"), "[pvp-extract-coop-unasked] " << Canvas(setup));
}

TEST_CASE("client: extraction: cooperation: cut off while the wait's leave is asked: the question stays until it is answered") {
    TempDirectory directory;
    CoopGame game(directory, 3);
    Setup& setup = *game.setup;
    game.Extract();
    setup.Press(I::KeyCode::Enter);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "leave"); }, 60));
    CutLink(setup, true);
    // The screen first: another one has no view of the game to ask.
    REQUIRE(FramesUntil(setup, [&] { return setup.Screen().screen != PC::Screen::MultiGame || setup.Client().Resource<PC::ClientView>()->ended; }, 400));
    setup.Frames(20);
    REQUIRE_MESSAGE(setup.Screen().screen == PC::Screen::MultiGame, "[pvp-extract-coop-ask-kept] " << setup.Screen().status);
    REQUIRE_MESSAGE(CanvasShown(setup, "leave"), "[pvp-extract-coop-ask-kept] " << Canvas(setup));
    SUBCASE("it leaves") {
        ConfirmLeave(setup);
        CHECK_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }, 60), "[pvp-extract-coop-ask-kept] " << Canvas(setup));
    }
    SUBCASE("it stays: joined again, as without the question") {
        setup.Press(I::KeyCode::Enter);
        CHECK_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::ResumeMatch; }, 60), "[pvp-extract-coop-ask-kept] " << Canvas(setup));
    }
}

TEST_CASE("client: extraction: cooperation: home with the team, the box there; the next raid is entered with a new request and what the save carries") {
    TempDirectory directory;
    CoopGame game(directory);
    Setup& setup = *game.setup;
    game.Extract();
    CHECK_MESSAGE(setup.Binding("title") == "撤離しました", "[pvp-extract-coop-waits] " << setup.Binding("title"));
    const PC::PlayerSave out = ReadBack(directory);
    CHECK_MESSAGE((!out.entry && out.carried == PlayerLoadout()), "[pvp-extract-coop-written]");
    game.Home();
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "round"); }, 4000), "[pvp-extract-coop-box] " << Canvas(setup));
    CHECK_MESSAGE(BoxItems(setup) == (std::vector<std::string>{"ネイラー × 1", "釘 × 240"}), "[pvp-extract-coop-box] all it carried out");
    CHECK_MESSAGE(Headline(setup) == "撤離成功", "[pvp-extract-coop-box] " << Headline(setup));
    CheckFigure(setup, true);
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PW::CarriedOf(game.Match(), PlayerOf(game.Match(), 1)) == PlayerLoadout(); }, 400),
                  "[pvp-extract-coop-home] it wears what it carried out");
    PressOn(setup, "round");
    game.Match().ResourceMut<PW::LegEnd>()->ended = true;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().stage == "raid" && Received(directory); }, 4000), "[pvp-extract-coop-second]");
    const PC::PlayerSave again = ReadBack(directory);
    CHECK_MESSAGE(again.entry->request != game.request, "[pvp-extract-coop-second] another request");
    CHECK_MESSAGE(setup.Client().Resource<PC::EntryCarried>()->items == PlayerLoadout(), "[pvp-extract-coop-second] what the save carried");
    CHECK_MESSAGE((again.carried.empty() && again.record == PC::PlayerRecord{2, 0}), "[pvp-extract-coop-second] " << game.File());
    CHECK_MESSAGE(PlayerOf(game.Match(), 1) != 0, "[pvp-extract-coop-second] seated");
}

TEST_CASE("client: extraction: cooperation: a settlement that comes together with the next leg is written before the leg is followed") {
    TempDirectory directory;
    CoopGame game(directory, 0, {});
    Setup& setup = *game.setup;
    CutLink(setup, true);
    game.Match().ResourceMut<EndRounds>()->users.push_back(1);
    game.OtherLeaves();
    REQUIRE(FramesUntil(setup, [&] { return game.progress->leg == 1; }, 60));
    CutLink(setup, false);
    REQUIRE(FramesUntil(setup, [&] { return setup.Screen().stage == "safehouse"; }, 2000));
    CHECK_MESSAGE(!ReadBack(directory).entry, "[pvp-extract-coop-with-move] " << game.File());
    CHECK_MESSAGE(setup.Screen().round.has_value(), "[pvp-extract-coop-with-move] and its box goes along");
}

TEST_CASE("client: extraction: cooperation: the entry gone from the save as the team goes home unsettled: there is nothing to lose") {
    TempDirectory directory;
    CoopGame game(directory);
    Setup& setup = *game.setup;
    // Another Client of this directory ended the entry; this game still holds it.
    PC::PlayerSave save = ReadBack(directory);
    save.entry.reset();
    REQUIRE(static_cast<bool>(PC::WriteSave(PC::SavePath(directory.Utf8()), save)));
    const std::string before = game.File();
    PW::NextLeg& next = *game.Match().ResourceMut<PW::NextLeg>();
    next.due = true;
    next.expect = {1};  // the other is only a link: it would never be ready
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return game.InSafehouse(); }, 3000), "[pvp-extract-coop-gone] " << setup.Screen().status);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !CanvasShown(setup, "loading"); }, 2000), "[pvp-extract-coop-gone] " << setup.Binding("loading"));
    AskLeave(setup);
    REQUIRE(Canvas(setup) == "leave");
    CHECK_MESSAGE(setup.Binding("leave_words") == "対戦は続きます。", "[pvp-extract-coop-gone] " << setup.Binding("leave_words"));
    CHECK_MESSAGE(game.File() == before, "[pvp-extract-coop-gone] " << game.File());
}

TEST_CASE("client: extraction: cooperation: cut off before the settlement came: asked for again in the safehouse, written once") {
    TempDirectory directory;
    CoopGame game(directory);
    Setup& setup = *game.setup;
    CutLink(setup, true);
    game.Match().ResourceMut<EndRounds>()->users.push_back(1);
    game.OtherLeaves();
    game.CutOff();
    REQUIRE(game.progress->leg == 1);
    CHECK(ReadBack(directory).entry.has_value());
    CutLink(setup, false);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return game.InSafehouse() && !ReadBack(directory).entry; }, 4000), "[pvp-extract-coop-late] " << setup.Screen().status);
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE((save.carried == PlayerLoadout() && save.record == PC::PlayerRecord{1, 0}), "[pvp-extract-coop-late] " << game.File());
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "round"); }, 4000), "[pvp-extract-coop-late] the box: " << Canvas(setup));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PW::CarriedOf(game.Match(), PlayerOf(game.Match(), 1)) == PlayerLoadout(); }, 400), "[pvp-extract-coop-late] worn");
    const std::string before = game.File();
    setup.Frames(200);
    CHECK_MESSAGE(game.File() == before, "[pvp-extract-coop-late] once");
}

TEST_CASE("client: extraction: cooperation: the settlement comes while the safehouse is played: worn, and its box shown") {
    TempDirectory directory;
    CoopGame game(directory);
    Setup& setup = *game.setup;
    CutLink(setup, true);
    game.Match().ResourceMut<EndRounds>()->users.push_back(1);
    game.OtherLeaves();
    game.CutOff();
    REQUIRE(game.progress->leg == 1);
    // The Match answers late: it does not know the settlement until the game shows here.
    const auto settled = std::exchange(game.Match().ResourceMut<PW::SeatedPlayers>()->settledBefore, {});
    REQUIRE(settled.contains(1));
    CutLink(setup, false);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return game.InSafehouse() && Canvas(setup) != "loading"; }, 4000), "[pvp-extract-coop-while-played] " << setup.Screen().status);
    setup.Frames(60);
    REQUIRE_MESSAGE((ReadBack(directory).entry && !CanvasShown(setup, "round")), "[pvp-extract-coop-while-played] " << game.File());
    REQUIRE(PW::CarriedOf(game.Match(), PlayerOf(game.Match(), 1)).empty());
    game.Match().ResourceMut<PW::SeatedPlayers>()->settledBefore = settled;
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return !ReadBack(directory).entry; }, 400), "[pvp-extract-coop-while-played] asked for again");
    CHECK_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "round"); }, 400), "[pvp-extract-coop-while-played] the box: " << Canvas(setup));
    CHECK_MESSAGE(FramesUntil(setup, [&] { return PW::CarriedOf(game.Match(), PlayerOf(game.Match(), 1)) == PlayerLoadout(); }, 400), "[pvp-extract-coop-while-played] worn");
}

TEST_CASE("client: extraction: cooperation: the settlement came once joined again, the others still playing: the way out costs nothing") {
    TempDirectory directory;
    CoopGame game(directory);
    Setup& setup = *game.setup;
    CutLink(setup, true);
    game.Match().ResourceMut<EndRounds>()->users.push_back(1);
    game.CutOff();
    CutLink(setup, false);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Binding("loading") == "仲間を待っています（1/2）"; }, 3000), "[pvp-extract-coop-late-leave] " << setup.Binding("loading") << setup.Screen().status);
    CHECK_MESSAGE(Canvas(setup) == "loading", "[pvp-extract-coop-late-leave] " << Canvas(setup));
    const std::string before = game.File();
    CHECK_MESSAGE((!ReadBack(directory).entry && ReadBack(directory).carried == PlayerLoadout()), "[pvp-extract-coop-late-leave] " << before);
    AbortTheWait(setup);
    REQUIRE_MESSAGE(setup.Binding("leave_words") == "結果は記録済みです。仲間のところへは戻れません。", "[pvp-extract-coop-late-leave] " << setup.Binding("leave_words"));
    // Not back to the waiting page, though the round is there to show: the game's picture is not.
    setup.Press(I::KeyCode::Enter);
    setup.Frames(20);
    REQUIRE_MESSAGE(CanvasShown(setup, "loading"), "[pvp-extract-coop-abort-back] " << Canvas(setup));
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::MultiGame, "[pvp-extract-coop-abort-back] still with the team");
    AbortTheWait(setup);
    ConfirmLeave(setup);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }, 60), "[pvp-extract-coop-late-leave] " << Canvas(setup));
    CHECK_MESSAGE(game.File() == before, "[pvp-extract-coop-late-leave] " << game.File());
}

TEST_CASE("client: extraction: cooperation: cut off while waiting, then in the safehouse: back each time, the save untouched") {
    TempDirectory directory;
    CoopGame game(directory);
    Setup& setup = *game.setup;
    game.Extract();
    const std::string before = game.File();
    game.CutOff();
    CHECK_MESSAGE(!setup.Screen().entry, "[pvp-extract-coop-resumes] with nothing to hand in");
    CutLink(setup, false);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Binding("loading") == "仲間を待っています（1/2）"; }, 3000), "[pvp-extract-coop-back] " << setup.Binding("loading"));
    setup.Frames(120);
    CHECK_MESSAGE(PlayerOf(game.Match(), 1) == 0, "[pvp-extract-coop-back] not seated again");
    CHECK_MESSAGE(setup.Screen().screen == PC::Screen::MultiGame, "[pvp-extract-coop-back]");
    // Its 中止 asks too: a key too many goes back to waiting.
    AbortTheWait(setup);
    setup.Press(I::KeyCode::Enter);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return CanvasShown(setup, "loading") && setup.Binding("loading") == "仲間を待っています（1/2）"; }, 60),
                    "[pvp-extract-coop-abort-back] " << Canvas(setup));
    game.Home();
    CHECK_MESSAGE(game.File() == before, "[pvp-extract-coop-back] " << game.File());
    game.CutOff();
    CutLink(setup, false);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return game.InSafehouse(); }, 3000), "[pvp-extract-coop-back-home] " << setup.Screen().status);
    // It has joined: the flow's give-up (30 s) does not end it any more.
    setup.Frames(64 * 35);
    CHECK_MESSAGE(game.InSafehouse(), "[pvp-extract-coop-joined] " << setup.Screen().status);
    CHECK_MESSAGE(game.File() == before, "[pvp-extract-coop-back-home] " << game.File());
    // Joined again with nothing in the save: the leave says so.
    AskLeave(setup);
    REQUIRE(Canvas(setup) == "leave");
    CHECK_MESSAGE(setup.Binding("leave_words") == "対戦は続きます。", "[pvp-extract-coop-leave-words] " << setup.Binding("leave_words"));
    setup.Press(I::KeyCode::Enter);
    // And it goes on to the next raid as any other.
    game.Match().ResourceMut<PW::LegEnd>()->ended = true;
    CHECK_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().stage == "raid" && Received(directory); }, 4000), "[pvp-extract-coop-back-second]");
}

TEST_CASE("client: extraction: cooperation: cut off before the settlement came, the others already in the next raid: written, then out of the match") {
    TempDirectory directory;
    CoopGame game(directory);
    Setup& setup = *game.setup;
    CutLink(setup, true);
    game.Match().ResourceMut<EndRounds>()->users.push_back(1);
    REQUIRE(FramesUntil(setup, [&] { return PlayerOf(game.Match(), 1) == 0; }, 60));
    // Home without waiting for the other, which stays connected: the next raid has one to wait for.
    game.Match().ResourceMut<PW::NextLeg>()->due = true;
    REQUIRE(FramesUntil(setup, [&] { return game.progress->leg == 1; }, 60));
    game.CutOff();
    REQUIRE(FramesUntil(setup, [&] { return PlayerOf(game.Match(), 2) != 0; }, 60));
    SUBCASE("the Match has not found it gone") {}
    SUBCASE("the Match has") {
        REQUIRE(FramesUntil(setup, [&] { return game.Match().Resource<PW::SeatedPlayers>()->vacant.contains(1); }, 2000));
    }
    game.SetOff();
    CutLink(setup, false);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }, 3000), "[pvp-extract-coop-gone] " << Canvas(setup));
    const PC::PlayerSave save = ReadBack(directory);
    CHECK_MESSAGE((!save.entry && save.carried == PlayerLoadout() && save.record == PC::PlayerRecord{1, 0}), "[pvp-extract-coop-gone-written] " << game.File());
}

TEST_CASE("client: extraction: cooperation: back in the safehouse once, cut off as the team sets off: played on in the next raid if it went along, else out with nothing lost") {
    TempDirectory directory;
    CoopGame game(directory);
    Setup& setup = *game.setup;
    game.Extract();
    game.CutOff();
    CutLink(setup, false);
    REQUIRE(FramesUntil(setup, [&] { return setup.Binding("loading") == "仲間を待っています（1/2）"; }, 3000));
    game.Home();
    const std::string before = game.File();
    CutLink(setup, true);
    SUBCASE("the Match has not found it gone") {
        game.SetOff();
        game.CutOff();
        CutLink(setup, false);
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Received(directory) && PC::StatusOf(setup.Client()).playing; }, 4000),
                        "[pvp-extract-coop-next-raid] " << setup.Screen().status);
        CHECK_MESSAGE(ReadBack(directory).entry->request != game.request, "[pvp-extract-coop-next-raid]");
        CHECK_MESSAGE(PlayerOf(game.Match(), 1) != 0, "[pvp-extract-coop-next-raid] seated");
        CHECK_MESSAGE(setup.Client().Resource<PC::EntryCarried>()->items == PlayerLoadout(), "[pvp-extract-coop-next-raid]");
    }
    SUBCASE("the Match has") {
        game.CutOff();
        REQUIRE(FramesUntil(setup, [&] { return game.Match().Resource<PW::SeatedPlayers>()->vacant.contains(1); }, 2000));
        game.SetOff();
        CutLink(setup, false);
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }, 3000), "[pvp-extract-coop-not-along] " << Canvas(setup));
        CHECK_MESSAGE(game.File() == before, "[pvp-extract-coop-not-along] " << game.File());
    }
}

TEST_CASE("client: extraction: cooperation: cut off while waiting, the team in the next raid by then: that one is played, not waited in") {
    TempDirectory directory;
    CoopGame game(directory);
    Setup& setup = *game.setup;
    game.Extract();
    CutLink(setup, true);
    game.OtherLeaves();
    REQUIRE(FramesUntil(setup, [&] { return game.progress->leg == 1 && PlayerOf(game.Match(), 1) != 0; }, 60));
    game.SetOff();
    game.CutOff();
    CutLink(setup, false);
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return Received(directory) && PC::StatusOf(setup.Client()).playing; }, 4000),
                    "[pvp-extract-coop-later-raid] " << setup.Screen().status);
    CHECK_MESSAGE(ReadBack(directory).entry->request != game.request, "[pvp-extract-coop-later-raid]");
}

TEST_CASE("client: extraction: cooperation: the reconnection given up with nothing in the save: the lobby, nothing written") {
    TempDirectory directory;
    // Long between two attempts: the reconnection's page stays for the player to press on.
    CoopGame game(directory, 0, [](PC::ClientStart& start) {
        QuickReconnect(start);
        start.config.reconnect.retry = 20.0;
    });
    Setup& setup = *game.setup;
    game.Extract();
    const std::string before = game.File();
    game.CutOff();
    SUBCASE("by the player") {
        PressOn(setup, "resume");
        REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "resume_cancel"); }, 60));
        CHECK_MESSAGE(PageBinding<bool>(setup, "at_stake") == false, "[pvp-extract-coop-cancel-words]");
        setup.Press(I::KeyCode::Tab);
        setup.Press(I::KeyCode::Enter);
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }, 60), "[pvp-extract-coop-given-up]");
    }
    SUBCASE("by the seat rules' time") {
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::Lobby; }, 64 * 40), "[pvp-extract-coop-given-up]");
    }
    CHECK_MESSAGE(game.File() == before, "[pvp-extract-coop-given-up] " << game.File());
}

// What the multiplayer's hand-in, leave and reconnection promise and nothing else here would notice broken (the gaps the
// first pull request's mutation run found).
TEST_CASE("client: multiplayer: the hand-in and the leave are sent at once, not at their first resend; the resend gets through") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content);
    REQUIRE(FramesUntil(*setup, [&] { return ReadBack(directory).entry.has_value(); }, 2000));
    // client.json's hand_in.resend_seconds and reconnect.leave_resend_seconds: a second, 64 frames of a step.
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return Received(directory); }, 40), "[sv-hand-in-at-once]");
    setup->Shown();
    KillAtMatch(*setup);
    setup->Frames(90);
    AskLeave(*setup);
    SUBCASE("at once") {
        ConfirmLeave(*setup);
        CHECK_MESSAGE(FramesUntil(*setup, [&] { return PlayerOf(GameWorld(*setup->match), 1) == 0; }, 40), "[ks-leave-at-once]");
        REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Menu; }, 400));
        setup->Frames(5);
        CHECK_MESSAGE(ReadBack(directory).record.deaths == 2, "[ks-leave-deaths-once] the death and the leaving: " << ReadBack(directory).record.deaths);
    }
    SUBCASE("the Match slow: asked again after a second") {
        setup->holdMatch = true;
        ConfirmLeave(*setup);
        setup->Frames(100);
        setup->holdMatch = false;
        REQUIRE(FramesUntil(*setup, [&] { return PlayerOf(GameWorld(*setup->match), 1) == 0; }, 60));
        CHECK_MESSAGE(GameWorld(*setup->match).Resource<Leaves>()->heard == 2, "[ks-leave-first-resend] " << GameWorld(*setup->match).Resource<Leaves>()->heard);
    }
}

TEST_CASE("client: multiplayer: a hand-in answered is not given up, however long the game lasts") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    auto setup = MultiSetup(directory, 0, ShippedContent(), nullptr, [](PC::ClientStart& start) { start.config.handIn.giveUp = 2.0; });
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    // Not once on the way: a ResumeMatch would be back in the game soon.
    CHECK_FALSE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen != PC::Screen::MultiGame; }, 64 * 3), "[sv-answered-stays] " << setup->Screen().status);
}

TEST_CASE("client: resume: joined again, the game is not given up once the entry's hold_seconds are over") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(4.0);
    auto setup = MultiSetup(directory, 0, content, content, QuickReconnect);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    CutLink(*setup, true);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
    CutLink(*setup, false);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::MultiGame && PC::StatusOf(setup->Client()).playing; }, 2000));
    setup->Frames(64 * 5);
    CHECK_MESSAGE(setup->Screen().screen == PC::Screen::MultiGame, "[ks-resume-answered-stays] " << setup->Screen().status);
}

TEST_CASE("client: resume: an attempt that meets another game counts the deaths once") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content, QuickReconnect);
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    KillAtMatch(*setup);
    setup->Frames(60);
    CutLink(*setup, true);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
    REQUIRE(setup->Screen().deaths == 1);
    PC::PlayerSave other = ReadBack(directory);
    other.entry->match = kMatchId + 1;
    REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), other).has_value());
    CutLink(*setup, false);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::Lobby; }, 3000));
    CHECK_MESSAGE(ReadBack(directory).record.deaths == 2, "[ks-attempt-deaths-once] the death and the leaving: " << ReadBack(directory).record.deaths);
}

// The leave from an attempt of ResumeMatch (disconnect-keep-seat declaration 4.11): before the Match has said which leg it
// plays, the attempt's World plays the first installed stage, which takes nothing from the save; the entry is there all
// the same.
namespace {

// The loading screen's 中止 pressed once it is shown, and the leave's confirmation it opens.
void AskLeaveWhileLoading(Setup& setup) {
    REQUIRE_MESSAGE(FramesUntil(setup, [&] { return setup.Screen().screen == PC::Screen::MultiGame && CanvasShown(setup, "loading"); }, 2000),
                    setup.Screen().status);
    setup.Press(I::KeyCode::Enter);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "leave"); }, 120));
}

// A game handed in whose link was cut, on its way back: an attempt of ResumeMatch that reaches nobody, its connection
// ended by the handshake's timeout (seconds) unless the link is mended. The entry's rules give the game up at no time.
std::unique_ptr<Setup> CutOffGame(const TempDirectory& directory, const std::int64_t handshake, const double leaveWait) {
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(std::nullopt);
    auto setup = MultiSetup(directory, 0, content, content, [=](PC::ClientStart& start) {
        QuickReconnect(start);
        start.config.net.handshakeTimeout = std::chrono::seconds(handshake);
        start.config.reconnect.leaveWait = leaveWait;
    });
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    CutLink(*setup, true);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
    return setup;
}

// The leave's confirmation answered with going back (やめる has the focus as it opens).
void GoBackFromLeave(Setup& setup) { setup.Press(I::KeyCode::Enter); }

} // namespace

TEST_CASE("client: resume: an attempt left before it connects gives the game up in the save, its deaths counted once") {
    // What the attempt's World plays before the Match says its leg; one that took the carried items would show nothing here.
    REQUIRE(ShippedContent()->FindStage("training") == std::optional<std::size_t>{0});
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    // The entry's hold runs out while the leave still waits for the Match's answer.
    const auto content = HoldContent(8.0);
    auto setup = MultiSetup(directory, 0, content, content, [](PC::ClientStart& start) {
        QuickReconnect(start);
        start.config.net.handshakeTimeout = std::chrono::seconds(60);
        start.config.reconnect.leaveWait = 9.0;
    });
    REQUIRE(FramesUntil(*setup, [&] { return Received(directory); }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return PC::StatusOf(setup->Client()).playing; }, 2000));
    KillAtMatch(*setup);
    setup->Frames(10);
    CutLink(*setup, true);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
    REQUIRE(setup->Screen().deaths == 1);
    AskLeaveWhileLoading(*setup);
    CHECK(ReadBack(directory).entry.has_value());
    ConfirmLeave(*setup);
    setup->Frames(2);
    CHECK_MESSAGE(!ReadBack(directory).entry, "[ks-attempt-leave-written] the entry cleared: the next start joins nothing");
    CHECK_MESSAGE(ReadBack(directory).record.deaths == 2, "[ks-attempt-leave-written] the death and the leaving: " << ReadBack(directory).record.deaths);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen != PC::Screen::MultiGame; }, 64 * 12));
    CHECK_MESSAGE(setup->Screen().screen == PC::Screen::Menu, "[ks-attempt-leave-goes] " << setup->Screen().status);
    CHECK_MESSAGE(setup->Screen().status == "この対戦を離れました", "[ks-attempt-leave-goes] " << setup->Screen().status);
    CHECK_MESSAGE(ReadBack(directory).record.deaths == 2, "[ks-attempt-leave-once] " << ReadBack(directory).record.deaths);
}

TEST_CASE("client: resume: the leave's confirmation stays when the attempt's connection ends; what is answered then is done") {
    TempDirectory directory;
    auto setup = CutOffGame(directory, 2, 60.0);
    AskLeaveWhileLoading(*setup);
    const auto closed = [&] { return setup->Screen().screen != PC::Screen::MultiGame || !CanvasShown(*setup, "leave"); };
    REQUIRE_FALSE_MESSAGE(FramesUntil(*setup, closed, 64 * 4), "[ks-leave-asked-stays] " << setup->Screen().status);
    REQUIRE_MESSAGE(setup->Client().Resource<PC::ClientView>()->ended, "the connection ended meanwhile");
    CHECK(ReadBack(directory).entry.has_value());
    SUBCASE("離れる: the game is left at once, there is nobody to answer") {
        ConfirmLeave(*setup);
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen != PC::Screen::MultiGame; }, 60), "[ks-leave-ended-goes]");
        CHECK_MESSAGE(setup->Screen().screen == PC::Screen::Menu, "[ks-leave-ended-goes] " << setup->Screen().status);
        CHECK_MESSAGE(setup->Screen().status == "この対戦を離れました", "[ks-leave-ended-goes] " << setup->Screen().status);
        CHECK_MESSAGE(!ReadBack(directory).entry, "[ks-attempt-leave-written]");
    }
    SUBCASE("back: the game is tried again") {
        GoBackFromLeave(*setup);
        REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 120), "[ks-leave-cancel-resumes]");
        CHECK_MESSAGE(ReadBack(directory).entry.has_value(), "[ks-leave-cancel-resumes] the entry kept");
    }
}

TEST_CASE("client: resume: a leave confirmed before the attempt's connection ends is not joined again") {
    TempDirectory directory;
    auto setup = CutOffGame(directory, 2, 60.0);
    AskLeaveWhileLoading(*setup);
    ConfirmLeave(*setup);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen != PC::Screen::MultiGame; }, 64 * 4), "[ks-leave-ended-goes]");
    CHECK_MESSAGE(setup->Screen().screen == PC::Screen::Menu, "[ks-leave-ended-goes] " << static_cast<int>(setup->Screen().screen));
    CHECK_MESSAGE(setup->Screen().status == "この対戦を離れました", "[ks-leave-ended-goes] " << setup->Screen().status);
}

TEST_CASE("client: resume: the Match's leg is followed while the leave is being confirmed: the others there wait for the player") {
    TempDirectory directory;
    auto setup = CutOffGame(directory, 60, 60.0);
    const K::EntityId player = PlayerOf(GameWorld(*setup->match), 1);
    REQUIRE(player != 0);
    AskLeaveWhileLoading(*setup);
    // The Match may not have found the first connection gone yet: joined is another one's.
    const K::EntityId cut = ControllerAtMatch(*setup, player);
    CutLink(*setup, false);
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] {
        const K::EntityId controller = ControllerAtMatch(*setup, player);
        return controller != 0 && controller != cut;
    }, 2000), "[ks-leave-asked-leg] joined, the same player");
    CHECK(ReadBack(directory).entry.has_value());
}

TEST_CASE("client: resume: a leave confirmed before the attempt connects does not join the game when it does") {
    TempDirectory directory;
    auto setup = CutOffGame(directory, 60, 4.0);
    const K::EntityId player = PlayerOf(GameWorld(*setup->match), 1);
    REQUIRE(player != 0);
    AskLeaveWhileLoading(*setup);
    ConfirmLeave(*setup);
    setup->Frames(2);
    CutLink(*setup, false);
    bool moved = false;
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] {
        // A screen with no game has no view of one.
        const auto* view = setup->Client().Resource<PC::ClientView>();
        moved = moved || (view != nullptr && view->movedTo.has_value());
        return setup->Screen().screen != PC::Screen::MultiGame;
    }, 64 * 6), "[ks-leave-begun-stays]");
    CHECK_MESSAGE(moved, "the attempt connected, and the Match said its leg, before the game was left");
    CHECK_MESSAGE(setup->Screen().status == "この対戦を離れました", "[ks-leave-begun-stays] " << setup->Screen().status);
    CHECK_MESSAGE(ControllerAtMatch(*setup, player) == 0, "[ks-leave-begun-stays] the player is not taken over");
}

TEST_CASE("client: multiplayer: the leave's confirmation stays when the hand-in is given up; back, the game is joined again") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = HoldContent(30.0);
    auto setup = MultiSetup(directory, 0, content, content, [](PC::ClientStart& start) { start.config.handIn.giveUp = 2.0; });
    REQUIRE(FramesUntil(*setup, [&] { return ReadBack(directory).entry.has_value(); }, 2000));
    setup->holdMatch = true;
    AskLeaveWhileLoading(*setup);
    const auto closed = [&] { return setup->Screen().screen != PC::Screen::MultiGame || !CanvasShown(*setup, "leave"); };
    REQUIRE_FALSE_MESSAGE(FramesUntil(*setup, closed, 64 * 4), "[ks-leave-asked-stays] " << setup->Screen().status);
    GoBackFromLeave(*setup);
    CHECK_MESSAGE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 120), "[ks-leave-cancel-resumes]");
}

// Before a Client leaves a Match of other content it may be told a kind of character its own content does not have: that
// one is not drawn and has no name, and the Client runs on.
TEST_CASE("client: kinds: a player of a kind the content does not have is not shown, and stops nothing") {
    Setup setup;
    setup.Shown();
    const K::EntityId rival = RivalBefore(setup, 4.0F);
    REQUIRE(setup.Client().Get<PC::Overhead>(rival) != nullptr);
    REQUIRE(BodiesAt(setup.Client(), setup.Client().Get<PW::PlayerBody>(rival)->feet) != 0);
    GameWorld(*setup.match).GetMut<PW::CharacterKindId>(rival)->value = 200;
    setup.Frames(60);
    const PW::CharacterKindId* known = setup.Client().Get<PW::CharacterKindId>(rival);
    REQUIRE_MESSAGE(known != nullptr, "[mb-kind-frame-world]");
    CHECK_MESSAGE(known->value == 200, "[mb-kind-frame-world] the kind reaches the Frame World");
    CHECK_MESSAGE(setup.Client().Get<PC::Overhead>(rival) == nullptr, "[mb-kind-unknown-client]");
    // Nor anywhere else: a part of a body that was not posed would lie at the origin.
    for (int i = 0; i < 4; ++i) {
        CHECK_MESSAGE(BodyParts(setup).empty(), "[mb-kind-unknown-body] frame " << i);
        setup.Frames(1);
    }
}

// ---- The inventory page over a window of any shape (pvp-inventory-fullscreen declaration).
namespace {

// Windows of the design's shape, of a higher one (16:10) and of a wider one: one canvas unit is as many pixels in each.
constexpr std::array<std::array<int, 2>, 3> kWindows{{{1280, 720}, {1280, 800}, {1720, 720}}};
constexpr float kUnit = 1280.0F / 1920.0F;

void ResizeTo(Setup& setup, const std::array<int, 2> size) {
    setup.Next().sizes.push_back(W::WindowResized{{size[0], size[1]}, 1.0F, {}});
    setup.Frames(3);
}

// Where an element (a list's: of that row) is laid out, in the window's pixels.
GYO::Engine::Math::Rect PixelsOf(Setup& setup, const std::string_view id, const std::optional<std::size_t> row = std::nullopt) {
    for (const K::EntityId entity : setup.Client().Entities()) {
        const auto* node = setup.Client().Get<GYO::Engine::Ui::UiNode>(entity);
        const auto* computed = setup.Client().Get<GYO::Engine::Ui::UiComputedNode>(entity);
        if (node != nullptr && computed != nullptr && node->root == setup.Root() && computed->shown && node->element->id == id && node->listItem == row) {
            return computed->boundsPixels;
        }
    }
    FAIL("no element " << id);
    return {};
}

bool Near(const float a, const float b) { return std::abs(a - b) < 0.02F; }

// The open inventory page in each window, compared with itself in one of the design's shape.
void CheckInEachWindow(Setup& setup) {
    using GYO::Engine::Math::Rect;
    using GYO::Engine::Math::Vec2;
    // What stands on the panels: the first cell of each list there is, and the search's bar.
    std::vector<std::pair<std::string, std::optional<std::size_t>>> standing;
    for (const auto& [list, cell] : {std::pair{"inv_pocket", "inv_pocket_cell"}, std::pair{"inv_pack", "inv_pack_cell"}, std::pair{"inv_opened", "inv_opened_cell"}}) {
        if (const auto* rows = ListBinding(setup, list); rows != nullptr && !rows->items.empty()) standing.emplace_back(cell, 0);
    }
    const bool searching = PageBinding<bool>(setup, "inv_search_running") == true;
    if (searching) standing.emplace_back("inv_search_track", std::nullopt);
    std::optional<std::vector<Vec2>> first;
    for (const std::array<int, 2> window : kWindows) {
        CAPTURE(window[0]);
        CAPTURE(window[1]);
        ResizeTo(setup, window);
        const auto width = static_cast<float>(window[0]);
        const auto height = static_cast<float>(window[1]);
        const Rect back = PixelsOf(setup, "inv_back");
        const Rect bar = PixelsOf(setup, "inv_bar");
        CHECK_MESSAGE((Near(back.x, 0.0F) && Near(back.y, 0.0F) && Near(back.width, width)), "[pvp-full-edges] the light part: " << back.x << ", " << back.y << ", " << back.width);
        CHECK_MESSAGE((Near(bar.x, 0.0F) && Near(bar.width, width) && Near(bar.y + bar.height, height)), "[pvp-full-edges] the bar: " << bar.x << ", " << bar.y << ", " << bar.width);
        CHECK_MESSAGE(Near(back.y + back.height, bar.y), "[pvp-full-edges] they meet");
        CHECK_MESSAGE(Near(bar.height, 80.0F * kUnit), "[pvp-full-bar] " << bar.height);
        const Rect left = PixelsOf(setup, "inv_left_edge");
        const Rect right = PixelsOf(setup, "inv_right_edge");
        CHECK_MESSAGE(Near(left.x, width - (right.x + right.width)), "[pvp-full-panels] as far from either side: " << left.x);
        CHECK_MESSAGE((Near(left.y, 32.0F * kUnit) && Near(bar.y - (left.y + left.height), 24.0F * kUnit)),
                      "[pvp-full-panels] from the top and to the bar: " << left.y << ", " << bar.y - (left.y + left.height));
        // What they stand in clips them: as wide as the design.
        const Rect stage = PixelsOf(setup, "inv_stage");
        CHECK_MESSAGE((Near(stage.width, 1920.0F * kUnit) && Near(stage.x, (width - stage.width) * 0.5F)), "[pvp-full-panels] the stage: " << stage.x << ", " << stage.width);
        // Each distance that is the same in every window.
        std::vector<Vec2> distances;
        for (const char* id : {"inv_left_edge", "inv_left", "inv_right_edge", "inv_right"}) {
            const Rect panel = PixelsOf(setup, id);
            distances.push_back({panel.y, bar.y - (panel.y + panel.height)});
            distances.push_back({panel.x - left.x, panel.width});
        }
        for (const auto& [id, row] : standing) {
            const Rect at = PixelsOf(setup, id, row);
            distances.push_back({at.x - left.x, at.y - left.y});
        }
        const Rect key = PixelsOf(setup, "inv_close_key_edge");
        distances.push_back({key.x - left.x, key.y - bar.y});
        if (!first) first = distances;
        REQUIRE(distances.size() == first->size());
        for (std::size_t i = 0; i < distances.size(); ++i) {
            CAPTURE(i);
            CHECK_MESSAGE((Near(distances[i].x, (*first)[i].x) && Near(distances[i].y, (*first)[i].y)),
                          "[pvp-full-panels] " << distances[i].x << ", " << distances[i].y << " not " << (*first)[i].x << ", " << (*first)[i].y);
        }
    }
    CHECK_MESSAGE((PageBinding<bool>(setup, "inv_search_running") == true) == searching, "the premise: searched at the end as at the start");
}

} // namespace

TEST_CASE("client: inventory: in a window of any shape the page is over all of it: the bar at its bottom as high as ever, the panels down to the bar and in the middle") {
    SUBCASE("nothing opened") {
        Setup setup;
        setup.Shown();
        TapTab(setup);
        REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
        setup.Frames(3);
        CheckInEachWindow(setup);
    }
    SUBCASE("a corpse, being searched") {
        Setup setup;
        setup.Shown();
        K::World& match = GameWorld(*setup.match);
        const K::EntityId own = PW::OwnPlayer(setup.Sim());
        // Nothing else in front: the items on the ground at x = 7 go.
        std::vector<K::EntityId> lying;
        for (const K::EntityId id : match.Keys<PW::OnGround>()) {
            if (std::abs(match.Get<PW::OnGround>(id)->position.x - 7.0F) < 1.5F) lying.push_back(id);
        }
        for (const K::EntityId id : lying) match.Despawn(id);
        const K::EntityId corpse = 7'300'001;
        match.Insert(corpse, PW::Corpse{.character = 0, .user = 9'000, .at = {7.0F, 0.0F, 5.0F}, .yaw = 0.0F, .tick = 0});
        // A box in each of its pockets: the search outlasts the windows.
        for (std::uint32_t slot = 3; slot <= 6; ++slot) {
            const K::EntityId box = corpse + slot;
            match.Insert(box, PW::Item{*PW::FindItem(*match.Resource<PW::GameRules>(), "nail_ammo")});
            match.Insert(box, PW::ItemIn{corpse, slot});
            match.Insert(box, PW::Stack{25});
        }
        REQUIRE(FramesUntil(setup, [&] { return setup.Sim().Get<GYO::Engine::Transform::Transform>(corpse) != nullptr; }));
        const GYO::Engine::Math::Vec3 middle = setup.Sim().Get<GYO::Engine::Transform::Transform>(corpse)->translation;
        LookDownAt(setup, own, middle.y, middle.z - 4.0F);
        REQUIRE(FocusOn(setup, corpse));
        TapE(setup);
        REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
        setup.Frames(3);
        REQUIRE(PageBinding<std::string>(setup, "inv_page") == std::optional<std::string>("corpse"));
        REQUIRE(PageBinding<bool>(setup, "inv_search_running") == true);
        CheckInEachWindow(setup);
    }
    SUBCASE("the stash, a pack worn") {
        const StashPageStage stage(PackedStart());
        stage.setup->Frames(3);
        CheckInEachWindow(*stage.setup);
    }
}

TEST_CASE("client: inventory: in a window of any shape the tooltip and the dragged item are by the pointer, the count box in the middle; only the bar at the bottom drops") {
    using GYO::Engine::Math::Rect;
    using GYO::Engine::Math::Vec2;
    Setup setup;
    setup.Shown();
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    setup.Frames(3);
    const auto item = [&](const std::size_t row) { return ItemField(ListBinding(setup, "inv_pocket")->items[row], "item"); };
    REQUIRE((item(0) == "釘 ×60" && item(3) == "釘 ×60" && item(4).empty()));
    const auto tooltip = *setup.presentation->inventory.tooltip;
    I::MouseButtonInput button;
    button.button = I::MouseButton::Left;
    for (const std::array<int, 2> window : kWindows) {
        CAPTURE(window[0]);
        CAPTURE(window[1]);
        ResizeTo(setup, window);
        const auto width = static_cast<float>(window[0]);
        // The fourth pocket: in the wide window its tooltip fits beside it, past where the design's own width ends.
        const Vec2 at = RowCentre(setup, "inv_pocket_cell", 3);
        setup.Next().moves.push_back(I::CursorMoved{at, {}});
        REQUIRE_MESSAGE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_tip_shown") == true; }), "[pvp-full-pointer]");
        setup.Frames(3);
        const Rect tip = PixelsOf(setup, "inv_tip");
        const float beside = tooltip.offsetPixels[0] * kUnit;
        const bool fits = at.x + beside + tip.width <= width;
        CHECK_MESSAGE((fits || width < 1720.0F), "the premise: in the wide window it fits");
        CHECK_MESSAGE(Near(tip.x, fits ? at.x + beside : at.x - beside - tip.width), "[pvp-full-pointer] the tooltip: " << tip.x << ", the pointer " << at.x);
        CHECK_MESSAGE(Near(tip.y, at.y + tooltip.offsetPixels[1] * kUnit), "[pvp-full-pointer] the tooltip: " << tip.y << ", the pointer " << at.y);
        // Dragged along, let go on the page's title.
        const Vec2 title = ElementCentre(setup, "inv_right_title");
        const Vec2 from = RowCentre(setup, "inv_pocket_cell", 0);
        setup.Next().moves.push_back(I::CursorMoved{from, {}});
        setup.Frame();
        button.state = I::ButtonState::Pressed;
        button.position = from;
        setup.Next().buttons.push_back(button);
        setup.Frame();
        for (const float t : {0.3F, 0.6F, 1.0F}) {
            setup.Next().moves.push_back(I::CursorMoved{{from.x + (title.x - from.x) * t, from.y + (title.y - from.y) * t}, {}});
            setup.Frame();
        }
        setup.Frames(3);
        REQUIRE(PageBinding<bool>(setup, "inv_dragging") == true);
        const Rect drag = PixelsOf(setup, "inv_drag");
        const Vec2 away{drag.x - title.x, drag.y - title.y};
        CHECK_MESSAGE((Near(away.x, 0.0F) && Near(away.y, 0.0F)), "[pvp-full-pointer] the dragged item: " << away.x << ", " << away.y);
        button.state = I::ButtonState::Released;
        button.position = title;
        setup.Next().buttons.push_back(button);
        setup.Frames(3);
        // The count box.
        DragFromTo(setup, from, RowCentre(setup, "inv_pocket_cell", 4), true);
        REQUIRE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_split_open") == true; }));
        setup.Frames(3);
        const Rect box = PixelsOf(setup, "inv_split");
        CHECK_MESSAGE((Near(box.x + box.width * 0.5F, width * 0.5F) && Near(box.y + box.height * 0.5F, static_cast<float>(window[1]) * 0.5F)),
                      "[pvp-full-split] " << box.x << ", " << box.y);
        setup.Press(I::KeyCode::Escape);
        setup.Next().keys.push_back(Key(I::KeyCode::Escape, I::ButtonState::Released));
        setup.Frames(3);
        REQUIRE(PageBinding<bool>(setup, "inv_split_open") == false);
    }
    // The higher window: its top is the page (a strip beside it once, where a release dropped), its bottom the bar.
    ResizeTo(setup, kWindows[1]);
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), {640.0F, 4.0F});
    setup.Frames(20);
    CHECK_MESSAGE(item(0) == "釘 ×60", "[pvp-full-drop] at the top: " << OwnRowsOf(setup));
    CHECK_MESSAGE(PageBinding<std::string>(setup, "inv_refused") == std::optional<std::string>("枠の上で離してください"), "[pvp-full-drop] at the top");
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), {640.0F, 796.0F});
    CHECK_MESSAGE(FramesUntil(setup, [&] { return item(0).empty(); }), "[pvp-full-drop] on the bar: " << OwnRowsOf(setup));
}

// The slider's own value is where it stands from 0 to 1: a number beside the count that says nothing (the user's
// 2026-12-26 "這個滑軌上面的數字是什麼。"). gyo.ui draws it always; the page gives it a colour that does not show.
TEST_CASE("client: inventory: a split's count box shows the count alone: no number on its slider, wherever it stands") {
    namespace Ui = GYO::Engine::Ui;
    Setup setup;
    setup.Shown();
    TapTab(setup);
    REQUIRE(FramesUntil(setup, [&] { return CanvasShown(setup, "inventory"); }, 400));
    setup.Frames(3);
    DragFromTo(setup, RowCentre(setup, "inv_pocket_cell", 0), RowCentre(setup, "inv_pocket_cell", 4), true);
    REQUIRE(FramesUntil(setup, [&] { return PageBinding<bool>(setup, "inv_split_open") == true; }));
    setup.Frames(3);
    // The glyphs to be seen with their middle in an element: not those under the box (a panel drawn over them).
    const auto glyphsIn = [&](const std::string_view id) {
        const GYO::Engine::Math::Rect in = PixelsOf(setup, id);
        const auto* state = setup.Client().Get<Ui::UiRootState>(setup.Root());
        REQUIRE(state != nullptr);
        int seen = 0;
        for (const Ui::UiDrawCommand& command : state->drawList.commands) {
            if (const auto* quad = std::get_if<Ui::UiQuadDraw>(&command)) {
                const GYO::Engine::Math::Rect& over = quad->rect;
                const bool covers = quad->color.alpha >= 1.0F && over.x <= in.x && over.y <= in.y && over.x + over.width >= in.x + in.width &&
                                    over.y + over.height >= in.y + in.height;
                if (covers) seen = 0;
            }
            const auto* glyph = std::get_if<Ui::UiGlyphDraw>(&command);
            if (glyph == nullptr || glyph->color.alpha <= 0.0F) continue;
            const float x = glyph->rect.x + glyph->rect.width * 0.5F;
            const float y = glyph->rect.y + glyph->rect.height * 0.5F;
            seen += x >= in.x && x < in.x + in.width && y >= in.y && y < in.y + in.height ? 1 : 0;
        }
        return seen;
    };
    const GYO::Engine::Math::Rect slider = PixelsOf(setup, "inv_split_slider");
    std::vector<std::int64_t> counts;
    for (const float at : {0.05F, 0.5F, 0.95F}) {
        CAPTURE(at);
        ClickAt(setup, {slider.x + slider.width * at, slider.y + slider.height * 0.5F});
        setup.Frames(3);
        CHECK_MESSAGE(glyphsIn("inv_split_slider") == 0, "[pvp-split-slider-number] " << glyphsIn("inv_split_slider"));
        CHECK_MESSAGE(glyphsIn("inv_split_title") > 0, "the premise: the count beside it is drawn");
        counts.push_back(PageBinding<std::int64_t>(setup, "inv_split_count").value_or(-1));
    }
    CHECK_MESSAGE((counts[0] < 10 && counts[1] > 20 && counts[1] < 40 && counts[2] > 50), "[pvp-split-slider-number] the slider still chooses: "
                      << counts[0] << ", " << counts[1] << ", " << counts[2]);
}

// The sky (pvp-map-sky declaration 6.1): the arena the game plays names one, skies/skies.json says what it looks like.
namespace {

namespace IM = GYO::Engine::Image;

// An image that finishes loading once it is let go: a sky slower than everything else the game loads.
std::shared_ptr<std::latch> heldImage;
struct HeldImageLoader final {
    using Output = IM::ImageData;
    using Settings = IM::PngSettings;
    using Code = IM::PngLoaderCode;
    static constexpr std::string_view kTypeName = "image";
    static constexpr std::array<std::string_view, 1> kFormats{"held"};
    static constexpr std::size_t kDefaultMaxBytes = 1024;
    [[nodiscard]] GYO::Engine::Base::Result<Settings, GYO::Engine::Asset::LoaderFailure<Code>> ParseSettings(std::optional<std::string_view>) const {
        return Settings{};
    }
    [[nodiscard]] GYO::Engine::Base::Result<IM::ImageData, GYO::Engine::Asset::LoaderFailure<Code>> Load(std::span<const std::byte>, const Settings&,
                                                                                                       GYO::Engine::Asset::LoadContext&) const {
        heldImage->wait();
        return IM::ImageData(1, 1, IM::ColorSpace::Srgb, std::vector<std::uint8_t>(4, 255));
    }
};

// The skies of the test's own: "first" and "second", each a cube of one texel a face (KTX 2.0, as the sky's processor
// writes), "unread" (a file no loader reads, as a sky's recipe is before it is processed) and "held" (HeldImageLoader).
struct TestSkies final : TestContentRoot {
    TestSkies() {
        const IM::ImageData cube(1, 1, IM::ColorSpace::Linear, IM::ImageFormat::Rgba16Float, 1, std::vector<std::uint8_t>(std::size_t{6} * 8, 0),
                                 IM::ImageShape::Cube);
        const std::vector<std::byte> bytes = IM::WriteKtx2(cube);
        const std::string file(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        for (const auto& [id, path, text] : std::vector<std::tuple<std::string, std::string, std::string>>{
                 {"first", "skies/test_first.ktx2", file}, {"second", "skies/test_second.ktx2", file},
                 {"unread", "skies/test_unread.ibl", "{}"}, {"held", "skies/test_held.held", "held"}}) {
            Catalog(R"({"id": "test.sky.)" + id + R"(", "type": "image", "path": ")" + path + R"("})");
            Write(path, text);
        }
        setupPresentation = [](PC::PresentationContent& presentation) {
            presentation.skies.skies = {{"first", "test.sky.first", 250.0F, 90.0F},
                                        {"second", "test.sky.second", std::nullopt, 0.0F},
                                        {"unread", "test.sky.unread", std::nullopt, 0.0F},
                                        {"held", "test.sky.held", std::nullopt, 0.0F}};
        };
    }
    ~TestSkies() { setupPresentation = nullptr; }
};

// The Setups made while it lives can read "held", which waits until LetGo (at the latest when this goes).
struct HeldImage final {
    HeldImage() {
        heldImage = std::make_shared<std::latch>(1);
        setupConfigure = [](O::ProductSetup& setup) {
            const auto* registry = setup.Buffer().Find<GYO::Engine::Asset::AssetLoaderRegistry>();
            REQUIRE(registry != nullptr);
            REQUIRE(registry->Register<HeldImageLoader>().has_value());
        };
    }
    ~HeldImage() {
        setupConfigure = nullptr;
        LetGo();
    }
    void LetGo() {
        if (!heldImage->try_wait()) heldImage->count_down();
    }
    HeldImage(const HeldImage&) = delete;
    HeldImage& operator=(const HeldImage&) = delete;
};

// The shipped content with these arenas (by id) under these skies, the others under none.
std::shared_ptr<const PW::GameContent> UnderSkies(const std::map<std::string, std::string>& skies) {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    for (sim::ArenaContent& arena : content->arenas) arena.sky.reset();
    for (const auto& [arena, sky] : skies) {
        const auto index = content->FindArena(arena);
        REQUIRE(index.has_value());
        content->arenas[*index].sky = sky;
    }
    return content;
}

// The arena a Setup plays when it is told no other.
std::shared_ptr<const PW::GameContent> TrainingUnder(const std::string& sky) { return UnderSkies({{"pvp_training_v1", sky}}); }

std::unique_ptr<Setup> SkyGame(std::shared_ptr<const PW::GameContent> content) {
    return std::make_unique<Setup>(1, 4, 0, std::nullopt, std::string{}, std::nullopt, std::vector<std::uint64_t>{}, 0,
                                   std::function<void(PC::ClientStart&)>{}, nullptr, std::move(content));
}

// The world camera: of the cameras at the own player's eye, the one that draws first (0: none yet).
K::EntityId WorldCamera(K::World& world) {
    for (const K::EntityId id : EyeCameras(world)) {
        if (world.Get<GYO::Engine::Camera::Camera>(id)->order == 0) return id;
    }
    return 0;
}

// The departure's cutscene's camera, before it plays too (Bound finds it only then): the one with a letterbox (0: none).
K::EntityId CutsceneCamera(K::World& world) {
    for (const K::EntityId id : world.Entities()) {
        if (world.Get<GYO::Engine::Camera::Letterbox>(id) != nullptr) return id;
    }
    return 0;
}

std::vector<K::EntityId> WithSkybox(K::World& world) {
    std::vector<K::EntityId> found;
    for (const K::EntityId id : world.Entities()) {
        if (world.Get<R::Skybox>(id) != nullptr) found.push_back(id);
    }
    return found;
}

// The asset a camera's sky shows (empty: it has no sky, or one without a picture).
std::string SkyOn(K::World& world, const K::EntityId camera) {
    const auto* sky = camera != 0 ? world.Get<R::Skybox>(camera) : nullptr;
    const auto* image = sky != nullptr ? std::get_if<GYO::Engine::Asset::Handle<IM::ImageData>>(&sky->image) : nullptr;
    return image != nullptr ? image->Id().Text() : std::string();
}

GYO::Engine::Asset::AssetState SkyState(Setup& setup, const std::string& id) {
    const auto handle = setup.Client().Resource<WA::AssetRequests>()->Load<IM::ImageData>(GYO::Engine::Asset::AssetId(id));
    setup.Frames(2);
    return setup.Client().Resource<WA::AssetView>()->State(handle);
}

bool ClearsTo(K::World& world, const K::EntityId camera, const R::Color8 color) {
    const auto* clear = world.Get<R::ClearColorConfig>(camera);
    return clear != nullptr && clear->mode == R::ClearColorConfig::Mode::Custom && clear->color == color;
}

// The world's clear colour before the loading screen covers it, and after.
constexpr R::Color8 kCoveredBlack{0, 0, 0, 255};
constexpr R::Color8 kNoSkyColor{120, 150, 180, 255};

} // namespace

TEST_CASE("client: sky: the arena's sky is on the world camera and the cutscene's, never the weapon's or the HUD's, its picture once the loading screen covers the game") {
    const TestSkies skies;
    const auto setup = SkyGame(TrainingUnder("first"));
    K::EntityId camera = 0;
    int before = 0;
    const bool revealed = FramesUntil(*setup, [&] {
        camera = WorldCamera(setup->Client());
        if (camera == 0) return false;
        if (!ClearsTo(setup->Client(), camera, kCoveredBlack)) return true;
        ++before;
        REQUIRE_MESSAGE(setup->Client().Get<R::Skybox>(camera) != nullptr, "[pvp-sky-covered]");
        CHECK_MESSAGE(SkyOn(setup->Client(), camera).empty(), "[pvp-sky-covered] no picture before the loading screen covers the game");
        return false;
    }, 4000);
    REQUIRE_MESSAGE((revealed && before > 0), "[pvp-sky-covered] frames before it was covered: " << before);
    setup->Shown();
    K::World& world = setup->Client();
    camera = WorldCamera(world);
    const K::EntityId cutscene = CutsceneCamera(world);
    REQUIRE(cutscene != 0);
    std::vector<K::EntityId> expected{camera, cutscene};
    std::ranges::sort(expected);
    std::vector<K::EntityId> with = WithSkybox(world);
    std::ranges::sort(with);
    CHECK_MESSAGE(with == expected, "[pvp-sky-cameras] only the cameras that draw the world: " << with.size());
    for (const K::EntityId id : expected) {
        CAPTURE(id);
        const auto* sky = world.Get<R::Skybox>(id);
        REQUIRE_MESSAGE(sky != nullptr, "[pvp-sky-cameras]");
        CHECK_MESSAGE(SkyOn(world, id) == "test.sky.first", "[pvp-sky-shown] " << SkyOn(world, id));
        CHECK_MESSAGE(sky->brightness == 250.0F, "[pvp-sky-brightness] " << sky->brightness);
        // A quarter turn about +Y takes +Z to +X.
        const GYO::Engine::Math::Vec3 turned = GYO::Engine::Math::Rotate(sky->rotation, {0, 0, 1});
        CHECK_MESSAGE(GYO::Engine::Math::Length(turned - GYO::Engine::Math::Vec3{1, 0, 0}) < 1e-5F, "[pvp-sky-rotation] " << turned.x << ", " << turned.z);
    }
    CHECK_MESSAGE(SkyState(*setup, "test.sky.first") == GYO::Engine::Asset::AssetState::Loaded, "[pvp-sky-loads] the game reads a processed sky");
}

TEST_CASE("client: sky: a sky that does not write its brightness has render's; an arena that names none, or one that is not there, shows the clear colour") {
    const TestSkies skies;
    {
        const auto setup = SkyGame(TrainingUnder("second"));
        setup->Shown();
        const auto* sky = setup->Client().Get<R::Skybox>(WorldCamera(setup->Client()));
        REQUIRE(sky != nullptr);
        CHECK_MESSAGE(sky->brightness == R::kDefaultEnvironmentLuminance, "[pvp-sky-default-brightness] " << sky->brightness);
    }
    for (const bool named : {false, true}) {
        CAPTURE(named);
        const auto setup = SkyGame(named ? TrainingUnder("no_such_sky") : UnderSkies({}));
        setup->Shown();
        CHECK_MESSAGE(WithSkybox(setup->Client()).empty(), "[pvp-sky-none]");
        CHECK_MESSAGE(ClearsTo(setup->Client(), WorldCamera(setup->Client()), kNoSkyColor), "[pvp-sky-none] the clear colour");
    }
}

TEST_CASE("client: sky: a sky that does not load holds nothing: the game shows, over the clear colour, and it is told once") {
    const TestSkies skies;
    LogNotes notes("the sky ");
    const auto setup = SkyGame(TrainingUnder("unread"));
    setup->Shown();
    CHECK_MESSAGE(SkyState(*setup, "test.sky.unread") == GYO::Engine::Asset::AssetState::Failed, "[pvp-sky-failed]");
    CHECK_MESSAGE(ClearsTo(setup->Client(), WorldCamera(setup->Client()), kNoSkyColor), "[pvp-sky-failed] the clear colour under it");
    setup->Frames(10);
    REQUIRE_MESSAGE(notes.Lines().size() == 1, "[pvp-sky-failed-told] " << notes.Lines().size());
    CHECK_MESSAGE(notes.Last().starts_with("test.sky.unread did not load ("), "[pvp-sky-failed-told] " << notes.Last());
}

TEST_CASE("client: sky: the loading screen waits for the sky") {
    const TestSkies skies;
    std::unique_ptr<Setup> setup;  // before the held image: that goes first, letting go of the thread the Setup joins
    HeldImage held;
    setup = SkyGame(TrainingUnder("held"));
    setup->Loaded();
    const auto reading = [&] {
        const auto* store = std::as_const(setup->client->Buffer()).Find<GYO::Engine::Asset::AssetStoreDiagnostics>();
        REQUIRE(store != nullptr);
        return store->Counts().jobsWaiting + store->Counts().jobsInFlight;
    };
    const auto ready = [&] { return PC::StatusOf(setup->Client()).ready; };
    REQUIRE_MESSAGE(FramesUntil(*setup, [&] { return reading() == 1; }, 4000), "[pvp-sky-waits] all but the sky is read: " << reading());
    // More frames than the game takes to show once its assets are there, as the end of the case checks.
    constexpr int kFrames = 60;
    CHECK_MESSAGE(!FramesUntil(*setup, ready, kFrames), "[pvp-sky-waits] not ready without its sky");
    held.LetGo();
    REQUIRE(FramesUntil(*setup, [&] { return reading() == 0; }, 4000));
    CHECK_MESSAGE(FramesUntil(*setup, ready, kFrames), "[pvp-sky-waits] ready with it");
}

TEST_CASE("client: sky: on to the next leg, the sky is the new arena's: none to one, and one to none") {
    const TestSkies skies;
    for (const bool toSky : {true, false}) {
        CAPTURE(toSky);
        TempDirectory directory;
        REQUIRE(PC::WriteSave(PC::SavePath(directory.Utf8()), RaidSave()).has_value());
        Setup setup(1, 4, 0, PC::ScreenChange{}, directory.Utf8(), std::nullopt, {}, 0, {}, nullptr,
                    UnderSkies({{toSky ? "kiriyu_extraction_250m" : "safehouse_team", "first"}}));
        SoloSafehouse(setup);
        CHECK_MESSAGE(SkyOn(setup.Client(), WorldCamera(setup.Client())) == (toSky ? "" : "test.sky.first"), "[pvp-sky-leg] in the safehouse");
        static_cast<void>(IntoRaid(setup));
        CHECK_MESSAGE(SkyOn(setup.Client(), WorldCamera(setup.Client())) == (toSky ? "test.sky.first" : ""), "[pvp-sky-leg] in the raid");
        CHECK_MESSAGE(WithSkybox(setup.Client()).size() == (toSky ? 2U : 0U), "[pvp-sky-leg] nothing left of the leg before");
    }
}

TEST_CASE("client: sky: without skies.json the presentation reads, told once; a file there that is wrong is an error naming it") {
    ContentFolder folder;
    CopyPresentationFiles(folder);
    std::filesystem::remove(folder.root / "skies" / "skies.json");
    std::string error;
    const auto without = PC::LoadPresentation(folder.root.string(), error);
    REQUIRE_MESSAGE(without.has_value(), "[pvp-sky-file-absent] " << error);
    CHECK(without->skies.skies.empty());
    REQUIRE_MESSAGE(without->leftOut.size() == 1, "[pvp-sky-file-absent]");
    CHECK_MESSAGE(without->leftOut.front() == folder.root.string() + "/skies/skies.json is not there (the skies are left out)",
                  "[pvp-sky-file-absent] " << without->leftOut.front());
    folder.Write("skies/skies.json", R"({"version": 1, "skies": [{"id": "a", "image": "a"}]})");
    const auto with = PC::LoadPresentation(folder.root.string(), error);
    REQUIRE_MESSAGE(with.has_value(), error);
    CHECK_MESSAGE((with->skies.skies.size() == 1 && with->leftOut.empty()), "[pvp-sky-file-read]");
    folder.Write("skies/skies.json", R"({"version": 1, "skies": [{"id": "a"}]})");
    CHECK_FALSE_MESSAGE(PC::LoadPresentation(folder.root.string(), error).has_value(), "[pvp-sky-file-wrong]");
    CHECK_MESSAGE(error.find("skies/skies.json") != std::string::npos, "[pvp-sky-file-wrong] " << error);
}

// Both ways to lose the sky look like an arena that has none: an arena that names none, and an image the catalog does not
// have. The arenas without a floor of their own to look at (the sky would show under the feet) and the trial map have none.
TEST_CASE("client: sky: the shipped kiriyu arenas name a sky that is there, its image is the catalog's; the arenas that draw no floor name none") {
    std::string error;
    const auto presentation = PC::LoadPresentation(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(presentation.has_value(), error);
    const PW::GameContent& content = *ShippedContent();
    CHECK_MESSAGE(object_fps_pvp::present::SkyProblems(content.arenas, presentation->skies).empty(), "[pvp-sky-shipped]");
    for (const char* id : {"kiriyu_extraction_250m", "kiriyu_incident_250m", "kiriyu_town_graybox"}) {
        CAPTURE(id);
        const auto arena = content.FindArena(id);
        REQUIRE(arena.has_value());
        CHECK_MESSAGE(content.arenas[*arena].sky.has_value(), "[pvp-sky-shipped]");
    }
    const auto shipped = GYO::Engine::Asset::ReadContent(PVP_CONTENT_ROOT);
    REQUIRE_MESSAGE(shipped.has_value(), GYO::Engine::Base::Describe(shipped.error()));
    for (const object_fps_pvp::present::Sky& sky : presentation->skies.skies) {
        CAPTURE(sky.id);
        const GYO::Engine::Asset::CatalogEntry* image = nullptr;
        for (const auto& catalog : shipped->catalogs) {
            for (const auto& entry : catalog.assets) {
                if (entry.id.Text() == sky.image) image = &entry;
            }
        }
        REQUIRE_MESSAGE(image != nullptr, "[pvp-sky-shipped-image] " << sky.image);
        CHECK_MESSAGE(image->type == "image", "[pvp-sky-shipped-image] " << image->type);
        CHECK_MESSAGE(std::filesystem::exists(std::filesystem::path(PVP_CONTENT_ROOT) / image->path), "[pvp-sky-shipped-image] " << image->path);
    }
    for (const char* id : {"pvp_training_v1", "pvp_corners_v1", "biome_trial", "safehouse_team"}) {
        CAPTURE(id);
        const auto arena = content.FindArena(id);
        REQUIRE(arena.has_value());
        CHECK_MESSAGE(!content.arenas[*arena].sky.has_value(), "[pvp-sky-shipped]");
    }
}

namespace {

// Which way from straight ahead the hit feedback's arc of dots points (none: not shown), to the right positive.
std::optional<float> HitArcAngle(K::World& world) {
    for (const K::EntityId id : world.Entities()) {
        const auto* shape = world.Get<R::Shape2d>(id);
        if (shape == nullptr || world.Get<R::Sprite>(id) != nullptr || shape->vertices.size() != 7 * 4) continue;
        GYO::Engine::Math::Vec2 middle{};
        for (const auto& vertex : shape->vertices) middle = middle + vertex.position;
        return std::atan2(middle.x, middle.y);
    }
    return std::nullopt;
}
float Apart(const float a, const float b) { return std::abs(GYO::Engine::Math::WrapRadians(a - b)); }

} // namespace

// Portal declaration 5.2: the mouse's yaw stays the input's; what the player sees by it is turned as its body is.
TEST_CASE("client: portal rooms: one turned by a portal looks as its body faces, and a hit through the doorway comes from behind the doorway") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, FurnishedWith(ShellAndRoom(), 0));
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    const K::EntityId rival = PlayerOf(match, 2);
    REQUIRE(rival != 0);
    REQUIRE(TurnTo(setup, match, own, 2.0F));
    {
        auto body = match.GetMut<PW::PlayerBody>(own);
        body->feet = {5.0F, 0.0F, 13.0F};
        body->viewBasis = 1.0F;
        body->crossings = 1;
    }
    match.GetMut<PW::PlayerBody>(rival)->feet = {405.0F, 0.0F, -3.0F};
    setup.Frames(30);
    CHECK_MESSAGE(Apart(match.Get<PW::PlayerBody>(own)->yaw, 3.0F) < 2e-3F, "[portal-view] the same input, turned: " << match.Get<PW::PlayerBody>(own)->yaw);
    const GYO::Engine::Math::Vec3 ahead = GroundForward(setup.Client());
    CHECK_MESSAGE(Apart(std::atan2(ahead.x, ahead.z), 3.0F) < 2e-3F, "[portal-view] the camera with it");
    match.GetMut<PW::HitLog>(own)->hits.push_back(PW::Hit{TickOf(match), rival, object_fps_pvp::test::PartNamed("body")});
    setup.Frames(4);
    const std::optional<float> arc = HitArcAngle(setup.Client());
    REQUIRE_MESSAGE(arc.has_value(), "[portal-hit-arc]");
    // The room's (405, -3) is (10, 7) behind the shell's doorway.
    CHECK_MESSAGE(Apart(*arc, std::atan2(5.0F, -6.0F) - 3.0F) < 0.05F, "[portal-hit-arc] " << *arc);
}

// Declaration 5.5 (f): its seat held, the connection lost and made again (ResumeMatch).
TEST_CASE("client: portal rooms: a player cut off in the room comes back to it there, facing as it did") {
    TempDirectory directory;
    WriteStart(directory, MultiSave());
    const auto content = FurnishedWith(ShellAndRoom(), 0);
    content->rules.ends[static_cast<std::size_t>(PW::PlayEnd::Multi)].tables.seat.holdSeconds = 30.0;
    auto setup = MultiSetup(directory, 0, content, content, QuickReconnect);
    setup->Shown();
    K::World& match = GameWorld(*setup->match);
    const K::EntityId own = PlayerOf(match, 1);
    REQUIRE(own != 0);
    {
        auto body = match.GetMut<PW::PlayerBody>(own);
        body->feet = {400.0F, 0.0F, -4.0F};
        body->viewBasis = 1.0F;
        body->crossings = 1;
    }
    setup->Frames(30);
    const PW::PlayerBody left = *match.Get<PW::PlayerBody>(own);
    CutLink(*setup, true);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::ResumeMatch; }, 400));
    CutLink(*setup, false);
    REQUIRE(FramesUntil(*setup, [&] { return setup->Screen().screen == PC::Screen::MultiGame && PC::StatusOf(setup->Client()).playing; }, 2000));
    REQUIRE(FramesUntil(*setup, [&] { return ControllerAtMatch(*setup, own) != 0; }, 400));
    setup->Frames(60);
    REQUIRE(match.Get<PW::PlayerInput>(own)->present != 0);
    for (K::World* world : {&match, &setup->Sim()}) {
        const PW::PlayerBody back = *world->Get<PW::PlayerBody>(own);
        CHECK_MESSAGE(Apart(back.yaw, left.yaw) < 1e-3F, "[portal-rejoin] " << back.yaw << ", before " << left.yaw);
        CHECK_MESSAGE(back.viewBasis == 1.0F, "[portal-rejoin]");
        CHECK_MESSAGE(GYO::Engine::Math::Length(back.feet - left.feet) < 0.02F, "[portal-rejoin] where it was");
    }
}

TEST_CASE("client: portal rooms: another player who goes through is seen on one side or the other, never on the way between") {
    Setup setup(4, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, FurnishedWith(ShellAndRoom(), 0));
    setup.Loaded();
    setup.Frames(480);
    K::World& match = GameWorld(*setup.match);
    const K::EntityId rival = PlayerOf(match, 2);
    REQUIRE((rival != 0 && setup.Client().Get<PW::PlayerBody>(rival) != nullptr));
    const GYO::Engine::Math::Vec3 from = match.Get<PW::PlayerBody>(rival)->feet, to{400.0F, 0.0F, -1.0F};
    {
        auto body = match.GetMut<PW::PlayerBody>(rival);
        body->feet = to;
        body->crossings = 1;
    }
    int between = 0, there = 0;
    for (int i = 0; i < 4 * 20; ++i) {
        setup.Frame();
        const GYO::Engine::Math::Vec3 shown = setup.Client().Get<PW::PlayerBody>(rival)->feet;
        const bool old = GYO::Engine::Math::Length(shown - from) < 0.05F, fresh = GYO::Engine::Math::Length(shown - to) < 0.05F;
        between += !old && !fresh ? 1 : 0;
        there += fresh ? 1 : 0;
    }
    CHECK_MESSAGE(between == 0, "[portal-interp] frames between the two sides: " << between);
    CHECK(there > 0);
}

TEST_CASE("client: portal rooms: the name of a player behind a shell does not show through it") {
    Setup setup(1, 4, 0, std::nullopt, {}, std::nullopt, {}, 0, {}, nullptr, FurnishedWith(ShellAndRoom(), 0));
    setup.Shown();
    K::World& match = GameWorld(*setup.match);
    const K::EntityId own = PW::OwnPlayer(setup.Sim());
    match.GetMut<PW::PlayerBody>(own)->feet = {5.0F, 0.0F, 5.0F};
    REQUIRE(TurnTo(setup, match, own, 0.0F));
    // The shell's back is at 8.4, its doorway at 10.
    const auto shows = [&](const float z) {
        const K::EntityId rival = PlayerOf(match, 2);
        REQUIRE(rival != 0);
        match.GetMut<PW::PlayerBody>(rival)->feet = {5.0F, 0.0F, z};
        setup.Frames(120);
        const LabelParts parts = PartsOf(setup.Client(), rival);
        return parts.name != 0 && NameShows(setup.Client(), parts.name);
    };
    CHECK_MESSAGE(shows(7.5F), "[portal-name] before the shell");
    CHECK_MESSAGE(!shows(12.0F), "[portal-name] behind it");
}
