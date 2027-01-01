// The map a World plays, read while the World generates (world/ArenaLoad.hpp; big-map declaration 15.6): the World
// holds its generation until every region is read and its walls are built (and no step runs before), the progress
// never goes back, a map that does not read fails with its reason and keeps the World generating, the connections
// that come meanwhile wait, and the Match keeps none of the map once its walls are built.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "engine/asset/AssetStore.hpp"
#include "engine/navigation/NavMeshLoaders.hpp"
#include "engine/net/NetService.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/world_asset/WorkerPoolExecutor.hpp"
#include "engine/threads/WorkerPool.hpp"
#include "engine/voxel_map/VoxelMapLoaders.hpp"
#include "object_fps_pvp/world/NetChannels.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include <algorithm>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <random>
#include <thread>
#include <chrono>

using namespace object_fps_pvp::test;
namespace AS = GYO::Engine::Asset;
namespace VM = GYO::Engine::VoxelMap;
namespace WA = GYO::Engine::WorldAsset;
namespace fs = std::filesystem;

namespace {

std::size_t ArenaIndex(const std::string& id) {
    const auto* arena = ShippedContent()->Find(id);
    REQUIRE(arena != nullptr);
    return static_cast<std::size_t>(arena - ShippedContent()->arenas.data());
}

// A Local World on the arena, reading the content under root with the asset jobs on assets and the walls built on
// walls (none: in the System), with the loaders configure registers (the game's). Built, not generated.
std::unique_ptr<O::Product> LocalOn(const std::size_t arena, AS::AssetExecutor& assets, AS::AssetExecutor* walls,
                                    const std::string& root = PVP_CONTENT_ROOT,
                                    std::shared_ptr<const PW::GameContent> content = ShippedContent(),
                                    std::function<void(O::ProductSetup&)> configure = PW::ConfigureGame) {
    O::ProductDescription description;
    description.name = "pvp-solo";
    WA::AssetOptions options;
    options.contentRoot = root;
    options.executor = &assets;
    description.options.Set(options);
    description.configure = std::move(configure);
    description.worlds.push_back(Stepped(PW::LocalWorld({.content = std::move(content), .arena = arena, .localUser = 9, .jobs = walls})));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    return std::move(built).value();
}

// A directory with the shipped content's catalog and one map's files (the catalog's other files are not read).
struct MapCopy {
    fs::path root;
    explicit MapCopy(const std::string& map) {
        std::random_device random;
        root = fs::temp_directory_path() / ("gyo_pvp_map_" + std::to_string(random()));
        const fs::path from = PVP_CONTENT_ROOT;
        fs::create_directories(root / "maps");
        fs::copy_file(from / "content.json", root / "content.json");
        fs::copy_file(from / "asset_catalog.json", root / "asset_catalog.json");
        fs::copy(from / "maps" / map, root / "maps" / map, fs::copy_options::recursive);
    }
    ~MapCopy() {
        std::error_code ignored;
        fs::remove_all(root, ignored);
    }
    fs::path Region(const std::string& map, const std::size_t index) const {
        std::vector<fs::path> regions;
        for (const auto& entry : fs::directory_iterator(root / "maps" / map / "regions")) regions.push_back(entry.path());
        std::sort(regions.begin(), regions.end());
        REQUIRE(index < regions.size());
        return regions[index];
    }
};

// Puts another text in the place of one that is in a file.
void ReplaceIn(const fs::path& file, const std::string& from, const std::string& to) {
    std::string text = ContentFolder::ReadText(file);
    const std::size_t at = text.find(from);
    REQUIRE_MESSAGE(at != std::string::npos, from);
    text.replace(at, from.size(), to);
    std::ofstream(file, std::ios::binary) << text;
}

const PW::MapLoad& LoadOf(O::Product& product) { return *GameWorld(product).Resource<PW::MapLoad>(); }

// Runs frames until the map is done or failed (the jobs run at once), at most a few.
void UntilSettled(O::Product& product) {
    for (int frame = 0; frame < 32; ++frame) {
        const PW::MapStage stage = LoadOf(product).stage;
        if (stage == PW::MapStage::Done || stage == PW::MapStage::Failed) return;
        REQUIRE(static_cast<bool>(product.RunFrame()));
    }
}

} // namespace

TEST_CASE("world: a World generates until its map's regions are read and its walls built, and ends in the frame they are") {
    HeldJobs assets;
    HeldJobs walls;
    const std::size_t arena = ArenaIndex("kiriyu_town_graybox");
    auto product = LocalOn(arena, assets, &walls);
    K::World& world = GameWorld(*product);
    std::uint32_t done = 0;
    bool monotonic = true;
    bool stepped = false;
    // The index and its regions, one job a frame: generating all along, no step taken.
    for (int frame = 0; frame < 64 && LoadOf(*product).stage == PW::MapStage::Reading; ++frame) {
        REQUIRE(static_cast<bool>(product->RunFrame()));
        CHECK_MESSAGE(product->Generating("Game"), "[pvp-map-held] generating while the map is read");
        monotonic = monotonic && LoadOf(*product).done >= done;
        done = LoadOf(*product).done;
        stepped = stepped || TickOf(world) != 0;
        (void)assets.RunOne();
    }
    CHECK_MESSAGE(monotonic, "[pvp-map-progress] the regions read never go back");
    CHECK_MESSAGE(!stepped, "[pvp-steps-wait] no step before the World has generated");
    REQUIRE(LoadOf(*product).stage == PW::MapStage::Building);
    CHECK(LoadOf(*product).total == 4);
    CHECK(LoadOf(*product).done == 4);
    // The walls wait on the worker: still generating.
    REQUIRE(walls.Waiting() == 1);
    REQUIRE(static_cast<bool>(product->RunFrame()));
    REQUIRE(static_cast<bool>(product->RunFrame()));
    CHECK_MESSAGE(product->Generating("Game"), "[pvp-walls-held] generating while the walls are built");
    CHECK(world.Get<GYO::Engine::Physics3d::Collider>(PW::kArenaEntity) == nullptr);
    // Built: the frame that takes them ends the generation.
    REQUIRE(walls.RunOne());
    REQUIRE(static_cast<bool>(product->RunFrame()));
    CHECK_MESSAGE(!product->Generating("Game"), "[pvp-map-ends] generated in the frame the walls came");
    CHECK(LoadOf(*product).stage == PW::MapStage::Done);
    REQUIRE(world.Get<GYO::Engine::Physics3d::Collider>(PW::kArenaEntity) != nullptr);
    const std::uint64_t digest = world.Resource<PW::GameRules>()->wallsDigest;
    CHECK(digest != 0);
    CHECK(world.Resource<PW::MatchInfo>()->wallsDigest == digest);
    // Then the game is played: the steps run and the player is there.
    REQUIRE(static_cast<bool>(product->RunFrame()));
    REQUIRE(static_cast<bool>(product->RunFrame()));
    CHECK(TickOf(world) > 0);
    CHECK(PlayerOf(world, 9) != 0);
}

TEST_CASE("world: a map read on several threads gives the same walls as on one") {
    // kiriyu_incident_250m: 16 regions, each a job of the asset store.
    const std::size_t arena = ArenaIndex("kiriyu_incident_250m");
    auto inline1 = LocalOn(arena, TestJobs(), nullptr);
    UntilSettled(*inline1);
    REQUIRE(LoadOf(*inline1).stage == PW::MapStage::Done);
    auto files = GYO::Engine::Threads::WorkerPool::Start({.name = "map files", .threadCount = 4});
    auto compute = GYO::Engine::Threads::WorkerPool::Start({.name = "map compute", .threadCount = 2});
    REQUIRE((static_cast<bool>(files) && static_cast<bool>(compute)));
    WA::WorkerPoolExecutor filesExecutor(*files);
    WA::WorkerPoolExecutor computeExecutor(*compute);
    auto parallel = LocalOn(arena, filesExecutor, &computeExecutor);
    for (int frame = 0; frame < 2000 && LoadOf(*parallel).stage != PW::MapStage::Done && LoadOf(*parallel).stage != PW::MapStage::Failed; ++frame) {
        REQUIRE(static_cast<bool>(parallel->RunFrame()));
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE_MESSAGE(LoadOf(*parallel).stage == PW::MapStage::Done, LoadOf(*parallel).failure);
    const std::uint64_t one = GameWorld(*inline1).Resource<PW::GameRules>()->wallsDigest;
    CHECK(one != 0);
    CHECK_MESSAGE(GameWorld(*parallel).Resource<PW::GameRules>()->wallsDigest == one, "[pvp-map-parallel] the same walls (BoxSet digest)");
    parallel.reset();
}

TEST_CASE("world: a map with a region missing or not the index's fails with its reason, and the World keeps generating") {
    {
        MapCopy copy("pvp_corners");
        fs::remove(copy.Region("pvp_corners", 0));
        auto product = LocalOn(ArenaIndex("pvp_corners_v1"), TestJobs(), nullptr, copy.root.string());
        UntilSettled(*product);
        const PW::MapLoad& load = LoadOf(*product);
        CHECK_MESSAGE(load.stage == PW::MapStage::Failed, "[pvp-map-failure] a missing region fails the map");
        CHECK_MESSAGE(load.failure.find("object_fps_pvp.map.pvp_corners") != std::string::npos, load.failure);
        REQUIRE(static_cast<bool>(product->RunFrame()));
        CHECK(product->Generating("Game"));
        CHECK(PlayerOf(GameWorld(*product), 9) == 0);
    }
    {
        MapCopy copy("pvp_corners");
        {
            std::ofstream out(copy.Region("pvp_corners", 0), std::ios::binary | std::ios::app);
            out << ' ';
        }
        auto product = LocalOn(ArenaIndex("pvp_corners_v1"), TestJobs(), nullptr, copy.root.string());
        UntilSettled(*product);
        const PW::MapLoad& load = LoadOf(*product);
        CHECK_MESSAGE(load.stage == PW::MapStage::Failed, "[pvp-map-failure] a region that is not the index's fails the map");
        CHECK_MESSAGE(load.failure.find("R3") != std::string::npos, load.failure);
        CHECK(product->Generating("Game"));
    }
}

namespace {

// The training arena, whose monsters have a surface to walk on.
constexpr const char* kNavMap = "pvp_arena";
constexpr const char* kNavId = "object_fps_pvp.nav.pvp_arena.medium";
constexpr const char* kNavFolder = "maps/pvp_arena/nav/medium";

fs::path NavIndexOf(const MapCopy& copy) { return copy.root / kNavFolder / "nav.json"; }
// A tile's file.
fs::path NavTileOf(const MapCopy& copy) {
    const fs::directory_iterator tile(copy.root / kNavFolder / "tiles");
    REQUIRE(tile != fs::directory_iterator{});
    return tile->path();
}

} // namespace

TEST_CASE("world: a World generates until the surface its monsters walk on is read and built with the walls") {
    // Whichever comes last, the map or the surface: the oldest job first, or the newest.
    bool newestFirst = false;
    SUBCASE("the map first") {}
    SUBCASE("the surface first") { newestFirst = true; }
    HeldJobs assets;
    HeldJobs built;
    auto product = LocalOn(ArenaIndex("pvp_training_v1"), assets, &built);
    K::World& world = GameWorld(*product);
    // Every file but one read (a frame asks for what those name): still reading.
    std::size_t read = 0;
    for (int frame = 0; frame < 64 && LoadOf(*product).stage == PW::MapStage::Reading; ++frame) {
        REQUIRE(static_cast<bool>(product->RunFrame()));
        if (LoadOf(*product).stage != PW::MapStage::Reading) break;
        CHECK_MESSAGE(built.Waiting() == 0U, "[mp-nav-load] nothing is built before the surface is read");
        if (assets.Waiting() > 0U && assets.RunAt(newestFirst ? assets.Waiting() - 1 : 0)) ++read;
    }
    CHECK_MESSAGE(read == 4U, "[mp-nav-load] the map, its region, the surface and its tile");
    REQUIRE(LoadOf(*product).stage == PW::MapStage::Building);
    CHECK_MESSAGE(world.Resource<PW::WalkableGround>()->surfaces.empty(), "[mp-nav-load] no surface before the walls");
    CHECK(product->Generating("Game"));
    REQUIRE(built.RunOne());
    REQUIRE(static_cast<bool>(product->RunFrame()));
    CHECK_FALSE(product->Generating("Game"));
    const auto& surfaces = world.Resource<PW::WalkableGround>()->surfaces;
    REQUIRE_MESSAGE(surfaces.size() == 1U, "[mp-nav-load] built with the walls");
    CHECK(surfaces.front().Body().name == "medium");
    CHECK(surfaces.front().PolygonCount() > 0U);
}

TEST_CASE("world: a World has every surface its arena names") {
    const std::size_t arena = ArenaIndex("pvp_training_v1");
    // One is all that ships: named twice, which only the arena's file may not.
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    content->arenas[arena].nav.emplace().surfaces = {kNavId, kNavId};
    auto product = LocalOn(arena, TestJobs(), nullptr, PVP_CONTENT_ROOT, content);
    UntilSettled(*product);
    REQUIRE_MESSAGE(LoadOf(*product).stage == PW::MapStage::Done, LoadOf(*product).failure);
    const auto& surfaces = GameWorld(*product).Resource<PW::WalkableGround>()->surfaces;
    REQUIRE_MESSAGE(surfaces.size() == 2U, "[mp-nav-every]");
    CHECK_MESSAGE((surfaces[0].PolygonCount() > 0U && surfaces[0].PolygonCount() == surfaces[1].PolygonCount()), "[mp-nav-every]");
}

TEST_CASE("world: every shipped arena loads: its map is whole and nobody starts in a wall") {
    const auto content = ContentAsShipped();
    for (std::size_t arena = 0; arena < content->arenas.size(); ++arena) {
        auto product = LocalOn(arena, TestJobs(), nullptr, PVP_SHIPPED_ROOT, content);
        UntilSettled(*product);
        CHECK_MESSAGE(LoadOf(*product).stage == PW::MapStage::Done, "[pvp-shipped-loads] " << content->arenas[arena].id << ": " << LoadOf(*product).failure);
    }
}

TEST_CASE("world: a surface that is missing, is not one or is another map's fails with its reason, and the World keeps generating") {
    const auto failure = [](const MapCopy& copy) {
        auto product = LocalOn(ArenaIndex("pvp_training_v1"), TestJobs(), nullptr, copy.root.string());
        UntilSettled(*product);
        const PW::MapLoad load = LoadOf(*product);
        CHECK_MESSAGE(load.stage == PW::MapStage::Failed, "[mp-nav-failure]");
        REQUIRE(static_cast<bool>(product->RunFrame()));
        CHECK_MESSAGE(product->Generating("Game"), "[mp-nav-failure] still generating");
        CHECK_MESSAGE(load.failure.find(kNavId) != std::string::npos, "[mp-nav-failure] which surface: " << load.failure);
        CAPTURE(load.failure);
        return load.failure;
    };
    SUBCASE("a tile that is not there") {
        MapCopy copy(kNavMap);
        fs::remove(NavTileOf(copy));
        CHECK(failure(copy).find(std::string(kNavId) + ".tiles") != std::string::npos);
    }
    SUBCASE("a tile that is not the index's") {
        MapCopy copy(kNavMap);
        std::ofstream(NavTileOf(copy), std::ios::binary | std::ios::app) << ' ';
        CHECK(failure(copy).find("does not build") != std::string::npos);
    }
    SUBCASE("an index that is none") {
        MapCopy copy(kNavMap);
        ReplaceIn(NavIndexOf(copy), "gyo.nav_mesh", "gyo.nav_other");
        CHECK(failure(copy).find(AS::ToString(AS::AssetLoadFailureCode::LoaderFailed)) != std::string::npos);
    }
    SUBCASE("a surface baked from another map") {
        MapCopy copy(kNavMap);
        const auto index = GYO::Engine::Navigation::ParseNavMesh(ContentFolder::ReadText(NavIndexOf(copy)));
        REQUIRE(index.has_value());
        ReplaceIn(NavIndexOf(copy), index->mapSha256, std::string(64, '0'));
        CHECK(failure(copy).find("another map") != std::string::npos);
    }
}

TEST_CASE("world: a surface whose tiles have no loader fails with its reason") {
    // The store skips what a surface names and nobody reads: no failure of its own.
    const auto noTiles = [](O::ProductSetup& setup) {
        auto& loaders = *setup.Buffer().Find<AS::AssetLoaderRegistry>();
        REQUIRE(static_cast<bool>(loaders.Register<VM::VoxelMapLoader>()));
        REQUIRE(static_cast<bool>(loaders.Register<VM::VoxelRegionLoader>()));
        REQUIRE(static_cast<bool>(loaders.Register<GYO::Engine::Navigation::NavMeshLoader>()));
    };
    auto product = LocalOn(ArenaIndex("pvp_training_v1"), TestJobs(), nullptr, PVP_CONTENT_ROOT, ShippedContent(), noTiles);
    UntilSettled(*product);
    CHECK_MESSAGE(LoadOf(*product).stage == PW::MapStage::Failed, "[mp-nav-no-loader]");
    CHECK_MESSAGE(LoadOf(*product).failure.find(std::string(kNavId) + ": no loader") != std::string::npos, "[mp-nav-no-loader] " << LoadOf(*product).failure);
}

TEST_CASE("world: a Client plays an arena without reading the surface its Match walks its monsters on") {
    const std::size_t arena = ArenaIndex("pvp_training_v1");
    // No such asset: whoever asks for it fails.
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    content->arenas[arena].nav.emplace().surfaces = {"nav.none"};
    auto alone = LocalOn(arena, TestJobs(), nullptr, PVP_CONTENT_ROOT, content);
    UntilSettled(*alone);
    CHECK_MESSAGE(LoadOf(*alone).stage == PW::MapStage::Failed, "[mp-nav-authority] an authority wants it");
    CHECK_MESSAGE(LoadOf(*alone).failure.find("nav.none") != std::string::npos, LoadOf(*alone).failure);

    std::pair<N::MemoryLink, N::MemoryLink> link = N::MemoryLink::Pair({});
    auto client = BuildClient(content, std::make_shared<N::MemoryLink>(link.second), 1, [] { return N::NetTime{}; }, arena);
    UntilSettled(*client);
    CHECK_MESSAGE(LoadOf(*client).stage == PW::MapStage::Done, "[mp-nav-authority] a Client does not: " << LoadOf(*client).failure);
    CHECK_MESSAGE(GameWorld(*client).Resource<PW::WalkableGround>()->surfaces.empty(), "[mp-nav-authority] nor has it any");
}

TEST_CASE("world: an arena whose spawn is inside its map's walls fails, naming the spawn") {
    // pvp_arena's pillar stands over x and z in [9, 11].
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    content->arenas[0].spawns[1].position = {10.0F, 0.0F, 10.0F};
    auto product = LocalOn(0, TestJobs(), nullptr, PVP_CONTENT_ROOT, content);
    UntilSettled(*product);
    const PW::MapLoad& load = LoadOf(*product);
    CHECK_MESSAGE(load.stage == PW::MapStage::Failed, "[pvp-spawn-in-wall] " << load.failure);
    CHECK(load.failure.find("spawn 1") != std::string::npos);
}

namespace {

// A Match whose map waits for the test (its asset jobs held), on one memory link, with Clients the test adds.
struct HeldMatch {
    HeldJobs assets;
    std::pair<N::MemoryLink, N::MemoryLink> link = N::MemoryLink::Pair({});
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::shared_ptr<PW::Seats> seats = std::make_shared<PW::Seats>();
    std::unique_ptr<O::Product> match;
    std::vector<std::unique_ptr<O::Product>> clients;

    HeldMatch() {
        O::ProductDescription description;
        description.name = "pvp-match";
        N::NetProductOptions net;
        object_fps_pvp::world::SetGameNet(net);
        net.role = N::NetRole::Server;
        net.link = std::make_shared<N::MemoryLink>(link.first);
        net.clock = [c = clock] { return *c; };
        net.seed = 7;
        net.admission = PW::SeatAdmission(seats);
        description.options.Set(net);
        WA::AssetOptions options;
        options.contentRoot = PVP_CONTENT_ROOT;
        options.executor = &assets;
        description.options.Set(options);
        description.configure = [](O::ProductSetup& setup) { PW::ConfigureGame(setup); };
        description.worlds.push_back(Stepped(PW::MatchWorld({.content = ShippedContent(), .arena = 0, .seats = seats})));
        auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
        REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
        match = std::move(built).value();
    }
    void AddClient(const std::uint64_t user) {
        clients.push_back(BuildClient(ShippedContent(), std::make_shared<N::MemoryLink>(link.second), user, [c = clock] { return *c; }));
    }
    // The last Client closes as its program does (the disconnect packets at once) and goes.
    void CloseLastClient() {
        auto* service = clients.back()->Buffer().Find<N::NetService>();
        REQUIRE(service != nullptr);
        service->Close();
        service->Flush(service->Now(), N::Stamp{});
        clients.pop_back();
    }
    void Frames(const int n) {
        for (int frame = 0; frame < n; ++frame) {
            REQUIRE(static_cast<bool>(match->RunFrame()));
            for (auto& client : clients) REQUIRE(static_cast<bool>(client->RunFrame()));
            *clock += Ms(16);
        }
    }
    // The map's jobs run: the Match generates.
    void Generate() {
        for (int frame = 0; frame < 64 && match->Generating("Game"); ++frame) {
            while (assets.RunOne()) {
            }
            Frames(1);
        }
        REQUIRE_FALSE(match->Generating("Game"));
    }
    std::size_t PlayersOf(const std::uint64_t user) {
        std::size_t count = 0;
        K::World& world = GameWorld(*match);
        for (const K::EntityId id : world.Entities()) {
            const PW::Owner* owner = world.Get<PW::Owner>(id);
            count += owner != nullptr && owner->userId == user ? 1 : 0;
        }
        return count;
    }
};

} // namespace

TEST_CASE("world: a Client that connects while the Match generates is seated once its walls are built") {
    HeldMatch held;
    held.AddClient(1);
    // The Match's map waits: the Client connects, and has no player yet.
    held.Frames(60);
    REQUIRE(held.match->Generating("Game"));
    CHECK(held.seats->Taken() == 1);
    CHECK_MESSAGE(held.PlayersOf(1) == 0, "[pvp-seat-waits] no player before the walls");
    held.Generate();
    held.Frames(60);
    CHECK_MESSAGE(held.PlayersOf(1) == 1, "[pvp-seat-waits] seated once the walls are there");
    CHECK(GameWorld(*held.clients[0]).Resource<PW::ContentMismatch>()->reason.empty());
}

TEST_CASE("world: a Client that comes and goes while the Match generates leaves no player; one that comes again has one") {
    {
        HeldMatch held;
        held.AddClient(1);
        held.Frames(60);
        REQUIRE(held.seats->Taken() == 1);
        held.CloseLastClient();
        held.Frames(30);
        REQUIRE(held.match->Generating("Game"));
        held.Generate();
        held.Frames(30);
        CHECK_MESSAGE(held.PlayersOf(1) == 0, "[pvp-seat-gone] a connection that ended while the Match generated is not seated");
        CHECK(held.seats->Taken() == 0);
    }
    {
        HeldMatch held;
        held.AddClient(1);
        held.Frames(60);
        held.CloseLastClient();
        held.Frames(30);
        held.AddClient(1);
        held.Frames(60);
        REQUIRE(held.match->Generating("Game"));
        held.Generate();
        held.Frames(60);
        CHECK_MESSAGE(held.PlayersOf(1) == 1, "[pvp-seat-gone] the user who came again has one player");
        CHECK(held.seats->Taken() == 1);
    }
}

TEST_CASE("world: the Match keeps none of its map once its walls are built") {
    auto seats = std::make_shared<PW::Seats>();
    std::pair<N::MemoryLink, N::MemoryLink> link = N::MemoryLink::Pair({});
    auto match = BuildMatch(ShippedContent(), std::make_shared<N::MemoryLink>(link.first), seats, [] { return N::NetTime{}; });
    for (int frame = 0; frame < 4; ++frame) REQUIRE(static_cast<bool>(match->RunFrame()));
    const auto* diagnostics = std::as_const(match->Buffer()).Find<AS::AssetStoreDiagnostics>();
    REQUIRE(diagnostics != nullptr);
    const AS::AssetProbe index = diagnostics->Probe(AS::AssetId(ShippedContent()->arenas[0].map));
    CHECK_MESSAGE(index.state != AS::AssetState::Loaded, "[pvp-map-released] the map's index is not held: " << AS::ToString(index.state));
    // Its region (the faces are there): pvp_arena has one.
    const AS::AssetProbe region = diagnostics->Probe(AS::AssetId(ShippedContent()->arenas[0].map + ".r_0_0"));
    CHECK_MESSAGE(region.state != AS::AssetState::Loaded, "[pvp-map-released] the map's region is not held: " << AS::ToString(region.state));
    // Nor the surface it walks its monsters on, with its tiles.
    REQUIRE(ShippedContent()->arenas[0].nav.has_value());
    for (const std::string& id : ShippedContent()->arenas[0].nav->surfaces) {
        CHECK_MESSAGE(diagnostics->Probe(AS::AssetId(id)).state != AS::AssetState::Loaded, "[mp-nav-released] " << id);
    }
}
