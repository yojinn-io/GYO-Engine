// boot_logo (docs/architecture/target/v2/boot-logo.zh-Hant.md): from outside, what the World that draws is asked to
// draw. A recorder in render_world's Submit stage stands where sdl_gpu's GPUSubmit stands. Tags "[bl-...]" are the
// mutants' expectations.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/asset/LoadContext.hpp"
#include "engine/asset/ReadWholeFile.hpp"
#include "engine/boot_logo/BootLogoModule.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace BL = GYO::Engine::BootLogo;
namespace C = GYO::Engine::Camera;
namespace WT = GYO::Engine::WorldTime;
namespace I = GYO::Engine::Image;

namespace {

constexpr WT::Nanoseconds kFrame = 100'000'000;  // each frame advances 0.1 s of real time

// What the last frame's Submit saw.
struct Seen {
    std::vector<R::RenderPass> passes;
    std::vector<R::TextureOp> asks;
    std::size_t live = 0;
};
Seen seen;
int extraPasses = 0;
// The game World's loading (a generation System holds while it is true) and how many frames its game logic ran.
bool gameLoading = false;
int gameFrames = 0;

K::SystemResult Record(K::Res<R::RenderCommands> commands, K::Res<R::RenderTextures> textures) {
    seen.passes = commands->passes;
    seen.asks.assign(textures->Pending().begin(), textures->Pending().end());
    seen.live = textures->LiveCount();
    return {};
}
// Another producer of the frame, in the last stage: the logo is drawn over it.
K::SystemResult Produce(K::ResMut<R::RenderCommands> commands) {
    for (int i = 0; i < extraPasses; ++i) commands->passes.push_back(R::Pass2D{});
    return {};
}

K::SystemOptions At(std::string name, std::string_view stage, std::vector<K::ConditionRef> conditions = {}) {
    K::SystemOptions o;
    o.name = std::move(name);
    K::Mount m;
    m.schedule = std::string(O::DefaultSchedules::frame);
    m.stage = std::string(stage);
    m.conditions = std::move(conditions);
    o.mounts.push_back(std::move(m));
    return o;
}

// The game's loading, as an author writes it (O-14): holds generation while there is more to load.
K::SystemResult Load(K::ResMut<O::WorldGeneration> generation) {
    if (gameLoading) generation->Hold();
    return {};
}
// The game itself: runs once generation has ended.
K::SystemResult Play() {
    ++gameFrames;
    return {};
}
void GameSystems(O::WorldSetup& s) {
    s.Registrar().AddSystem<&Load>(At("TestLoad", O::DefaultSchedules::update, {O::WhileGenerating()}));
    s.Registrar().AddSystem<&Play>(At("TestPlay", O::DefaultSchedules::update, {O::AfterGenerating()}));
}

O::RegisterRow Row(std::string name, const bool library, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = std::move(name);
    row.kind = O::UnitKind::Module;
    row.libraryOnly = library;
    row.defaultOn = !library;
    row.depends = std::move(depends);
    return row;
}
template <class M>
void Add(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
    units.rows.push_back(Row(name, false, std::move(depends)));
    units.modules.push_back({std::move(name), std::make_unique<M>()});
}
O::RegisteredUnits Units() {
    O::RegisteredUnits units;
    for (const char* library : {"render", "image", "asset"}) units.rows.push_back(Row(library, true));
    Add<GYO::Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
    Add<WT::WorldTimeModule>(units, "world_time");
    Add<GYO::Engine::WorldAsset::WorldAssetModule>(units, "world_asset");
    Add<GYO::Engine::Transform::TransformModule>(units, "transform");
    Add<C::CameraModule>(units, "camera", {"transform"});
    Add<RW::RenderWorldModule>(units, "render_world", {"render"});
    Add<BL::BootLogoModule>(units, "boot_logo", {"render", "render_world", "world_time", "image", "asset"});
    return units;
}

// Each frame 0.1 s; the main target of size (unless nullopt).
O::PrepareFn TimeAndTarget(std::optional<GYO::Engine::Math::Vec2i> size) {
    return [size](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        w.SetResource(WT::TimeSampling{kFrame, WT::SamplingMode::ManualDelta});
        if (size) {
            C::CameraTargetSizes sizes;
            sizes.Set(C::CameraTarget{}, C::TargetSize{*size, 1.0F});
            w.SetResource(std::move(sizes));
        }
        return {};
    };
}

void Recorders(O::WorldSetup& s) {
    s.Registrar().AddSystem<&Record>(At("TestRecord", RW::kSubmitStage));
    s.Registrar().AddSystem<&Produce>(At("TestProduce", O::DefaultSchedules::last));
}

struct Setup {
    std::optional<BL::BootLogoOptions> options;
    std::optional<GYO::Engine::Math::Vec2i> size = GYO::Engine::Math::Vec2i{1600, 900};
    std::string contentRoot;
    bool extract = true;
};

// A World that has the window (camera's target sizes) and a World that draws, extracting from it; or one World that
// does both (extract false).
O::ProductDescription Describe(const Setup& setup) {
    seen = {};
    extraPasses = 0;
    gameLoading = false;
    gameFrames = 0;
    O::ProductDescription d;
    d.name = "boots";
    if (setup.options) d.options.Set(*setup.options);
    if (!setup.contentRoot.empty()) {
        GYO::Engine::WorldAsset::AssetOptions assets;
        assets.contentRoot = setup.contentRoot;
        d.options.Set(assets);
    }
    if (setup.extract) {
        O::WorldDescription game;
        game.name = "Game";
        game.units = {"entity_ids", "world_time", "transform", "camera"};
        game.prepare.push_back(TimeAndTarget(setup.size));
        game.build = GameSystems;
        d.worlds.push_back(std::move(game));
        O::WorldDescription render;
        render.name = "Render";
        render.extractFrom = "Game";
        render.units = {"entity_ids", "world_time", "render_world", "boot_logo"};
        render.build = Recorders;
        render.prepare.push_back(TimeAndTarget(std::nullopt));
        d.worlds.push_back(std::move(render));
    } else {
        O::WorldDescription one;
        one.name = "Render";
        one.units = {"entity_ids", "world_time", "transform", "camera", "render_world", "boot_logo"};
        one.build = [](O::WorldSetup& s) {
            Recorders(s);
            GameSystems(s);
        };
        one.prepare.push_back(TimeAndTarget(setup.size));
        d.worlds.push_back(std::move(one));
    }
    return d;
}

std::unique_ptr<O::Product> Make(const Setup& setup = {}) {
    auto built = O::Product::Build(Describe(setup), Units());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    return std::move(*built);
}

// What the units reported when the Product did not start.
std::string Reported(const O::ProductStartupReport& report) {
    std::string text = report.detail + "\n";
    for (const O::UnitReportedError& e : report.unitErrors) text += e.unit + " " + e.code + " " + e.message + "\n";
    return text;
}

void Frames(O::Product& p, const int count = 1) {
    for (int i = 0; i < count; ++i) {
        auto ran = p.RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
}

// The World with the game (the extracting Product's "Game", the one-World Product's "Render").
bool GameGenerating(O::Product& p) { return p.Generating(p.HasWorld("Game") ? "Game" : "Render"); }

const R::Pass2D* LastPass() {
    if (seen.passes.empty()) return nullptr;
    return std::get_if<R::Pass2D>(&seen.passes.back());
}

const R::TextureCreate* CreatedTexture() {
    for (const R::TextureOp& op : seen.asks) {
        if (const auto* create = std::get_if<R::TextureCreate>(&op)) return create;
    }
    return nullptr;
}

bool Released() {
    for (const R::TextureOp& op : seen.asks) {
        if (std::holds_alternative<R::TextureRelease>(op)) return true;
    }
    return false;
}

I::ImageData Decoded(const std::string& path) {
    auto bytes = GYO::Engine::Asset::ReadWholeFile(path, I::PngLoader::kDefaultMaxBytes);
    REQUIRE(static_cast<bool>(bytes));
    GYO::Engine::Asset::LoadContext context(GYO::Engine::Asset::AssetId("test.picture"), "picture.png", I::PngLoader::kDefaultMaxBytes);
    auto image = I::PngLoader{}.Load(*bytes, I::PngSettings{}, context);
    REQUIRE(static_cast<bool>(image));
    return std::move(*image);
}

// The colour of the pass's draw (all its vertices have one colour).
R::Color8 ColourOf(const R::Pass2D& pass, const std::size_t draw) {
    return pass.vertices[pass.draws[draw].vertexOffset].color;
}
// The rectangle of the pass's draw: its first and third vertices.
GYO::Engine::Math::Rect RectOf(const R::Pass2D& pass, const std::size_t draw) {
    const auto& a = pass.vertices[pass.draws[draw].vertexOffset].position;
    const auto& c = pass.vertices[pass.draws[draw].vertexOffset + 2].position;
    return {a.x, a.y, c.x - a.x, c.y - a.y};
}

} // namespace

TEST_CASE("boot_logo: by default the engine's logo is drawn over the frame, on black, its height 30% of the shorter side") {
    auto p = Make();
    extraPasses = 2;
    Frames(*p);
    CHECK_MESSAGE(GameGenerating(*p), "[bl-default-on] on by default: the game has not started");
    REQUIRE(seen.passes.size() == 3);
    const R::Pass2D* pass = LastPass();
    REQUIRE(pass != nullptr);
    CHECK_MESSAGE(pass->draws.size() == 2, "[bl-last] the logo's pass comes after every pass of the frame");
    REQUIRE(pass->draws.size() == 2);
    CHECK_FALSE(pass->target.has_value());  // the main target
    REQUIRE(pass->view.has_value());
    CHECK(pass->view->width == doctest::Approx(1600.0F));
    CHECK(pass->view->height == doctest::Approx(900.0F));
    CHECK_MESSAGE(pass->draws[0].texture == R::TextureId{}, "[bl-background] the background is a plain quad");
    CHECK_MESSAGE((ColourOf(*pass, 0) == R::Color8{0, 0, 0, 255}), "[bl-background-black] black and opaque by default");
    const auto whole = RectOf(*pass, 0);
    CHECK(whole.width == doctest::Approx(1600.0F));
    CHECK(whole.height == doctest::Approx(900.0F));

    const R::TextureCreate* created = CreatedTexture();
    REQUIRE_MESSAGE(created != nullptr, "[bl-texture] the picture becomes a texture");
    const I::ImageData engine = Decoded(GYO_BOOT_LOGO_PNG);
    CHECK_MESSAGE((created->desc.width == engine.Width() && created->desc.height == engine.Height()), "[bl-engine-picture] the engine's logo");
    CHECK_MESSAGE(created->pixels == std::vector<std::uint8_t>(engine.Pixels().begin(), engine.Pixels().end()),
                  "[bl-engine-pixels] its pixels as the PNG decodes them");
    CHECK(pass->draws[1].texture == created->id);
    CHECK_MESSAGE((ColourOf(*pass, 1) == R::Color8{255, 255, 255, 255}), "[bl-opaque] opaque while shown");
    const auto picture = RectOf(*pass, 1);
    CHECK_MESSAGE(picture.height == doctest::Approx(270.0F), "[bl-height] 30% of the shorter side (900)");
    CHECK(picture.width == doctest::Approx(270.0F * static_cast<float>(engine.Width()) / static_cast<float>(engine.Height())));
    CHECK_MESSAGE(picture.x == doctest::Approx((1600.0F - picture.width) / 2.0F), "[bl-centre-x] centred");
    CHECK_MESSAGE(picture.y == doctest::Approx((900.0F - 270.0F) / 2.0F), "[bl-centre-y] centred");
    CHECK(gameFrames == 0);
}

TEST_CASE("boot_logo: the author's picture and background replace the engine's") {
    Setup setup;
    setup.contentRoot = GYO_BOOT_LOGO_CONTENT;
    BL::BootLogoOptions options;
    options.image = "author_16x8.png";
    options.background = R::Color8{20, 30, 60, 255};
    setup.options = options;
    setup.size = GYO::Engine::Math::Vec2i{400, 1000};
    auto p = Make(setup);
    Frames(*p);
    const R::Pass2D* pass = LastPass();
    REQUIRE(pass != nullptr);
    CHECK_MESSAGE(ColourOf(*pass, 0) == (R::Color8{20, 30, 60, 255}), "[bl-author-background] the author's background");
    const R::TextureCreate* created = CreatedTexture();
    REQUIRE(created != nullptr);
    const I::ImageData author = Decoded(std::string(GYO_BOOT_LOGO_CONTENT) + "/author_16x8.png");
    CHECK_MESSAGE(created->pixels == std::vector<std::uint8_t>(author.Pixels().begin(), author.Pixels().end()),
                  "[bl-author-picture] the author's picture");
    const auto* told = std::as_const(p->Buffer()).Find<BL::BootLogoPicture>();
    REQUIRE(told != nullptr);
    CHECK_MESSAGE(told->Failure() == nullptr, "[bl-drawn-not-failed] a picture that is drawn is no failure");
    const auto picture = RectOf(*pass, 1);
    CHECK_MESSAGE(picture.height == doctest::Approx(120.0F), "[bl-short-side] the shorter side is the width here (400)");
    CHECK(picture.width == doctest::Approx(240.0F));
}

TEST_CASE("boot_logo: a picture wider than the target is made smaller to fit its width") {
    Setup setup;
    setup.contentRoot = GYO_BOOT_LOGO_CONTENT;
    BL::BootLogoOptions options;
    options.image = "wide_40x4.png";
    setup.options = options;
    setup.size = GYO::Engine::Math::Vec2i{100, 1000};
    auto p = Make(setup);
    Frames(*p);
    const R::Pass2D* pass = LastPass();
    REQUIRE(pass != nullptr);
    const auto picture = RectOf(*pass, 1);
    CHECK_MESSAGE(picture.width == doctest::Approx(100.0F), "[bl-fit-width] as wide as the target");
    CHECK_MESSAGE(picture.height == doctest::Approx(10.0F), "[bl-fit-height] in the picture's proportions");
    CHECK(picture.y == doctest::Approx(495.0F));
}

TEST_CASE("boot_logo: turned off, nothing is drawn and no picture is made") {
    BL::BootLogoOptions options;
    options.enabled = false;
    options.image = "not read when off.png";
    Setup setup;
    setup.options = options;
    auto p = Make(setup);
    Frames(*p, 3);
    CHECK_MESSAGE(seen.passes.empty(), "[bl-off-no-pass] no pass");
    CHECK_MESSAGE(seen.live == 0, "[bl-off-no-texture] no texture");
    CHECK_MESSAGE(!GameGenerating(*p), "[bl-off-no-gate] the game starts as soon as it has loaded");
    CHECK(gameFrames == 2);
}

TEST_CASE("boot_logo: it stays its minimum time, then fades out over 0.5 s and lets its texture go") {
    BL::BootLogoOptions options;
    options.seconds = 0.3;
    Setup setup;
    setup.options = options;
    auto p = Make(setup);
    // Frame 1 shows it; frames 2 to 4 add 0.1 s each; at 0.3 s it starts to fade.
    Frames(*p, 4);
    REQUIRE(LastPass() != nullptr);
    CHECK_MESSAGE(ColourOf(*LastPass(), 0).a == 255, "[bl-minimum] opaque until the minimum time is up");
    Frames(*p);
    REQUIRE(LastPass() != nullptr);
    CHECK_MESSAGE(ColourOf(*LastPass(), 0).a == 204, "[bl-fade-background] 0.1 s into the fade: 80%");
    CHECK_MESSAGE(ColourOf(*LastPass(), 1).a == 204, "[bl-fade-picture] the picture fades with it");
    Frames(*p, 3);
    REQUIRE(LastPass() != nullptr);
    CHECK(ColourOf(*LastPass(), 0).a == 51);
    CHECK(seen.live == 1);
    Frames(*p);
    CHECK_MESSAGE(seen.passes.empty(), "[bl-fade-end] gone after 0.5 s of fading");
    CHECK_MESSAGE(Released(), "[bl-release] its texture is let go");
    CHECK(seen.live == 0);
    CHECK_MESSAGE(gameFrames == 0, "[bl-game-waits] the game has not run under the logo");
    // Let go in the World that draws, after the game World's round: every World judges the gate as the frame began, so
    // both end their generation in the next frame, together.
    CHECK_MESSAGE(p->Generating("Render"), "[bl-same-frame] the World that let go does not end before the others");
    Frames(*p);
    CHECK(!p->Generating("Render"));
    CHECK_MESSAGE(!GameGenerating(*p), "[bl-gate-released] faded out: generation ends");
    Frames(*p);
    CHECK_MESSAGE(gameFrames == 1, "[bl-game-starts] then the game runs");
    CHECK(seen.passes.empty());
}

TEST_CASE("boot_logo: by default it stays 2 s") {
    auto p = Make();
    // Frame 1 shows it; 19 more frames are 1.9 s.
    Frames(*p, 20);
    CHECK_MESSAGE((LastPass() != nullptr && ColourOf(*LastPass(), 0).a == 255), "[bl-default-seconds] opaque for 2 s by default");
    REQUIRE(LastPass() != nullptr);
    // At 2.0 s it starts to fade; the next frame is 0.1 s into the fade.
    Frames(*p, 2);
    REQUIRE(LastPass() != nullptr);
    CHECK_MESSAGE(ColourOf(*LastPass(), 0).a == 204, "[bl-default-seconds] 2 s by default");
}

TEST_CASE("boot_logo: while a World is still loading it stays past its minimum time; loaded, it fades") {
    BL::BootLogoOptions options;
    options.seconds = 0.0;
    Setup setup;
    setup.options = options;
    auto p = Make(setup);
    gameLoading = true;
    Frames(*p, 10);
    CHECK_MESSAGE((LastPass() != nullptr && ColourOf(*LastPass(), 0).a == 255), "[bl-wait-loading] still opaque after 1 s while the game loads");
    REQUIRE(LastPass() != nullptr);
    gameLoading = false;
    // The game World runs before the World that draws: the frame it stops holding, the logo starts to fade.
    Frames(*p);
    REQUIRE(LastPass() != nullptr);
    CHECK(ColourOf(*LastPass(), 0).a == 255);
    Frames(*p);
    REQUIRE(LastPass() != nullptr);
    CHECK_MESSAGE(ColourOf(*LastPass(), 0).a == 204, "[bl-loaded-fades] loaded: it fades");
    CHECK(GameGenerating(*p));
}

TEST_CASE("boot_logo: it waits at most 30 s for a World that is still loading; that World still loads on its own after") {
    BL::BootLogoOptions options;
    options.seconds = 0.0;
    Setup setup;
    setup.options = options;
    auto p = Make(setup);
    gameLoading = true;
    // Frame 1 shows it; 300 more frames are 30 s: the last of them sees the wait is up.
    Frames(*p, 301);
    CHECK_MESSAGE((LastPass() != nullptr && ColourOf(*LastPass(), 0).a == 255), "[bl-longest-wait] opaque for 30 s while the game loads");
    Frames(*p);
    CHECK_MESSAGE((LastPass() != nullptr && ColourOf(*LastPass(), 0).a == 204), "[bl-longest-wait] after 30 s it fades though the game still loads");
    // 0.4 s more of fading, then it lets the gate go.
    Frames(*p, 4);
    CHECK(seen.passes.empty());
    Frames(*p, 2);
    CHECK_MESSAGE(GameGenerating(*p), "[bl-longest-wait-still-loading] the game World still generates while it loads");
    CHECK_MESSAGE(gameFrames == 0, "[bl-longest-wait-still-loading] the game does not start before it has loaded");
    gameLoading = false;
    Frames(*p, 2);
    CHECK_MESSAGE(gameFrames == 1, "[bl-longest-wait-loaded] loaded: the game starts");
}

TEST_CASE("boot_logo: it shows once per Product, not again in a World put in place of the one that drew it") {
    BL::BootLogoOptions options;
    options.seconds = 0.0;
    Setup setup;
    setup.options = options;
    auto p = Make(setup);
    Frames(*p, 9);
    REQUIRE(!GameGenerating(*p));
    auto replaced = p->ReplaceWorld("Render", {});
    REQUIRE(static_cast<bool>(replaced));
    Frames(*p, 2);
    CHECK_MESSAGE(seen.passes.empty(), "[bl-once] not drawn again");
    CHECK(seen.live == 0);
}

TEST_CASE("boot_logo: a World that draws what it has itself reads its own target size") {
    Setup setup;
    setup.extract = false;
    setup.size = GYO::Engine::Math::Vec2i{800, 600};
    auto p = Make(setup);
    Frames(*p);
    const R::Pass2D* pass = LastPass();
    REQUIRE(pass != nullptr);
    REQUIRE(pass->view.has_value());
    CHECK_MESSAGE(pass->view->width == doctest::Approx(800.0F), "[bl-own-target] the World's own camera target size");
    CHECK(RectOf(*pass, 1).height == doctest::Approx(180.0F));
}

TEST_CASE("boot_logo: until the target's size is known the pass is the background alone") {
    Setup setup;
    setup.size = std::nullopt;
    auto p = Make(setup);
    Frames(*p);
    const R::Pass2D* pass = LastPass();
    REQUIRE(pass != nullptr);
    CHECK_MESSAGE(pass->draws.size() == 1, "[bl-no-size] the background alone");
    REQUIRE(pass->view.has_value());
    CHECK(pass->view->width == doctest::Approx(1.0F));
    CHECK(RectOf(*pass, 0).width == doctest::Approx(1.0F));
}

TEST_CASE("boot_logo: carried but in no World that draws, it holds nothing") {
    O::ProductDescription d = Describe({});
    d.worlds.back().units = {"entity_ids", "world_time", "render_world"};
    auto built = O::Product::Build(std::move(d), Units());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    auto& p = **built;
    Frames(p, 2);
    CHECK(seen.passes.empty());
    CHECK_MESSAGE(!GameGenerating(p), "[bl-unused-off] nobody draws it, so it holds nothing: the game starts");
}

TEST_CASE("boot_logo: an author's picture that cannot be read is told; the Product starts and the logo is its background alone") {
    struct Case {
        std::string image;
        std::string contentRoot;
        BL::PictureFailureCode code;
        std::string tag;
    };
    const std::vector<Case> cases{
        {"absent.png", GYO_BOOT_LOGO_CONTENT, BL::PictureFailureCode::Unreadable, "[bl-e2] a file that cannot be read"},
        {"not_a_png.png", GYO_BOOT_LOGO_CONTENT, BL::PictureFailureCode::NotPng, "[bl-e3] not a PNG"},
        {"../outside.png", GYO_BOOT_LOGO_CONTENT, BL::PictureFailureCode::BadPath, "[bl-e1-path] not a content path"},
        {"wide_40x4.png", "", BL::PictureFailureCode::BadPath, "[bl-e1-root] no content root"},
    };
    for (const Case& c : cases) {
        CAPTURE(c.image);
        BL::BootLogoOptions options;
        options.image = c.image;
        Setup setup;
        setup.contentRoot = c.contentRoot;
        setup.options = options;
        auto built = O::Product::Build(Describe(setup), Units());
        if (!built) {
            FAIL_CHECK("[bl-unreadable-starts] not a startup error: " << Reported(built.error()));
            continue;
        }
        const auto* told = std::as_const((*built)->Buffer()).Find<BL::BootLogoPicture>();
        REQUIRE(told != nullptr);
        const BL::PictureFailure* failure = told->Failure();
        CHECK_MESSAGE((failure != nullptr && failure->code == c.code), c.tag);
        if (failure != nullptr) CHECK_MESSAGE(failure->message.find(c.image) != std::string::npos, "it names the picture: " << failure->message);
    }
}

TEST_CASE("boot_logo: without the author's picture the background stays its time, holds the game and fades the same way") {
    BL::BootLogoOptions options;
    options.image = "absent.png";
    options.seconds = 0.3;
    Setup setup;
    setup.contentRoot = GYO_BOOT_LOGO_CONTENT;
    setup.options = options;
    auto p = Make(setup);
    Frames(*p);
    const R::Pass2D* pass = LastPass();
    REQUIRE_MESSAGE(pass != nullptr, "[bl-unreadable-background] the background is drawn");
    CHECK_MESSAGE(pass->draws.size() == 1, "[bl-unreadable-background] the background alone");
    CHECK(ColourOf(*pass, 0) == (R::Color8{0, 0, 0, 255}));
    CHECK_MESSAGE((CreatedTexture() == nullptr && seen.live == 0), "[bl-unreadable-no-engine-picture] no picture, not the engine's either");
    CHECK_MESSAGE(GameGenerating(*p), "[bl-unreadable-gate] the game waits under it as under the picture");
    // As with a picture: opaque for 0.3 s, then 0.1 s into the fade is 80%.
    Frames(*p, 3);
    REQUIRE(LastPass() != nullptr);
    CHECK_MESSAGE(ColourOf(*LastPass(), 0).a == 255, "[bl-unreadable-time] opaque until the minimum time is up");
    Frames(*p);
    REQUIRE(LastPass() != nullptr);
    CHECK_MESSAGE(ColourOf(*LastPass(), 0).a == 204, "[bl-unreadable-time] then it fades");
    Frames(*p, 4);
    CHECK(seen.passes.empty());
    CHECK(gameFrames == 0);
    Frames(*p, 2);
    CHECK_MESSAGE(!GameGenerating(*p), "[bl-unreadable-gate] faded out: generation ends");
    CHECK(gameFrames == 1);
}
