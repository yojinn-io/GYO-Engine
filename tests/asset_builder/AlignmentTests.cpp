// AssetBuilder against object_fps_pvp's reading (asset-builder-declaration 4.11, AB-7): the outputs of the model
// viewer's nailer_v2 example read by the game as the shipped files are, and every game rule AssetBuilder refuses is
// refused by the game as well. Built only with object_fps_pvp (tests/asset_builder/CMakeLists.txt).
#include "TestSupport.hpp"

#include "asset_builder/Build.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include "object_fps_pvp/present/SoundCues.hpp"

#include <array>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

using namespace asset_builder;
using namespace asset_builder_tests;

namespace {

// The text with line ends as "\n": a checkout may give the repository's files "\r\n" (Git's autocrlf on Windows), and
// the edits below name the lines of the files as committed. JSON reads the same either way.
std::string Lf(std::string text) {
    std::erase(text, '\r');
    return text;
}

namespace Asset = GYO::Engine::Asset;
namespace Json = GYO::Engine::Json;
namespace Game = object_fps_pvp::present;
namespace fs = std::filesystem;

const fs::path kShipped = fs::path(GYO_ASSET_BUILDER_GAME_CONTENT);
// The model viewer's rewrite of nailer_v2's shipped events (tests/model_viewer/fixtures/nailer_v2.model_events.json of
// PR #501, copied into fixtures/).
const fs::path kExample = fs::path(GYO_ASSET_BUILDER_FIXTURES) / "nailer_v2.model_events.json";

constexpr std::string_view kViewmodel = "weapons/nailer_v2/viewmodel/";
constexpr std::string_view kAnimEventsId = "object_fps_pvp.anim_events.nailer_v2.viewmodel";
constexpr std::string_view kEventSoundsId = "object_fps_pvp.event_sounds.nailer_v2.viewmodel";
// The shipped entries the example names, and the game's sound settings (asset-builder-declaration 4.7).
constexpr std::array<std::string_view, 4> kReferenced{"object_fps_pvp.model.animation.nailer_v2.viewmodel.reload",
                                                      "object_fps_pvp.audio.gun_reload", "object_fps_pvp.audio.gun_shoot",
                                                      "object_fps_pvp.audio.settings"};

std::string Manifest() {
    const std::string at(kViewmodel);
    return R"({
  "schema": "gyo.asset_build",
  "version": 1,
  "builds": [
    {
      "source": ")" + at + R"(viewmodel.model_events.json",
      "outputs": {
        "anim_events": { "id": ")" + std::string(kAnimEventsId) + R"(", "path": ")" + at + R"(viewmodel.anim_events.json", "format": "gyo.anim_events", "version": 2 },
        "event_sounds": { "id": ")" + std::string(kEventSoundsId) + R"(", "path": ")" + at + R"(viewmodel.event_sounds.json", "format": "gyo.event_sounds", "version": 2 }
      },
      "params": { "sound_settings": "audio/sfx.json" }
    }
  ]
}
)";
}

// A content root with the shipped entries and files the example names, the example and the manifest.
struct Fixture final {
    fs::path root;

    explicit Fixture(const std::string& name) : root(WorkDirectory("alignment-" + name)) {
        const auto shipped = Asset::ReadContent(Utf8(kShipped));
        REQUIRE(shipped.has_value());
        Asset::Catalog catalog;
        for (const std::string_view id : kReferenced) {
            const Asset::CatalogEntry* found = nullptr;
            for (const Asset::Catalog& each : shipped->catalogs) {
                for (const Asset::CatalogEntry& entry : each.assets) {
                    if (entry.id.Text() == id) found = &entry;
                }
            }
            REQUIRE_MESSAGE(found != nullptr, id);
            catalog.assets.push_back(*found);
            WriteBytes(root / found->path, ReadBytes(kShipped / found->path));
        }
        const auto text = Asset::WriteCatalog(catalog);
        REQUIRE(text.has_value());
        WriteContent(root, {{"asset_catalog.json", *text}});
        WriteText(root / "asset_build.json", Manifest());
        WriteText(root / (std::string(kViewmodel) + "viewmodel.model_events.json"), Lf(ReadText(kExample)));
    }

    [[nodiscard]] BuildRequest Request() const { return BuildRequest{Utf8(root), std::nullopt}; }
    [[nodiscard]] std::string Built(const std::string_view name) const {
        return ReadText(root / (std::string(kViewmodel) + std::string(name)));
    }
    void EditExample(const std::string_view from, const std::string_view to) const {
        const fs::path path = root / (std::string(kViewmodel) + "viewmodel.model_events.json");
        WriteText(path, Replaced(ReadText(path), from, to));
    }
};

std::string Shipped(const std::string_view name) {
    return Lf(ReadText(kShipped / (std::string(kViewmodel) + std::string(name))));
}

// The JSON as data: written again without layout, numbers as their text.
std::string Compact(const std::string& text) {
    const auto document = Json::Parse(text);
    REQUIRE(document.has_value());
    std::string out;
    Json::Writer writer(out);
    WriteValue(writer, document->Root());
    REQUIRE(writer.Finish().has_value());
    return out;
}

Game::SoundSettings Settings() {
    std::string error;
    const auto settings = Game::ParseSoundSettings(ReadText(kShipped / "audio/sfx.json"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    return *settings;
}

std::optional<Game::EventSound> Read(const std::string& text, const std::string_view event) {
    std::string error;
    return Game::ParseEventSound(text, event, Settings(), error);
}

// The shipped event sounds with one value of one event replaced.
std::string ShippedWith(const std::string_view from, const std::string_view to) {
    return Replaced(Shipped("viewmodel.event_sounds.json"), from, to);
}

} // namespace

TEST_CASE("AB-7 (a): the example's outputs read as the shipped files do") {
    const Fixture fixture("example");
    const auto built = Build(fixture.Request());
    REQUIRE_MESSAGE(built.has_value(), (built ? std::string() : built.error().detail));
    CHECK(built->registered == std::vector<std::string>{std::string(kAnimEventsId), std::string(kEventSoundsId)});

    // anim_events: no reader the game exposes (ClientWorld.cpp reads it inline), so the JSON as data.
    CHECK(Compact(fixture.Built("viewmodel.anim_events.json")) == Compact(Shipped("viewmodel.anim_events.json")));
    // event_sounds: every event as the game's ParseEventSound reads it.
    const std::string ours_text = fixture.Built("viewmodel.event_sounds.json");
    const std::string shipped = Shipped("viewmodel.event_sounds.json");
    for (const std::string_view event : {"magazine_in", "shoot"}) {
        CAPTURE(event);
        const auto ours = Read(ours_text, event);
        REQUIRE(ours.has_value());
        CHECK(ours == Read(shipped, event));
    }
    CHECK(Compact(ours_text) == Compact(shipped));
}

TEST_CASE("AB-7 (b): every game rule AssetBuilder refuses, the game refuses as well") {
    // One value of magazine_in, as the example writes it and as the shipped file does.
    struct Rule final {
        const char* name;
        std::string_view inExample;
        std::string_view inExampleAs;
        std::string_view inShipped;
        std::string_view inShippedAs;
    };
    const std::initializer_list<Rule> rules{
        {"a gain above 4", "\"gain\": 0.8", "\"gain\": 4.5", "\"gain\": 0.8", "\"gain\": 4.5"},
        {"sync seconds no float holds", "\"sync_seconds\": 0.33", "\"sync_seconds\": 1e300", "\"sync_seconds\": 0.33",
         "\"sync_seconds\": 1e300"},
        {"no group", "\"gain\": 0.8,\n      \"group\": \"effects\"", "\"gain\": 0.8", "\"gain\": 0.8, \"group\": \"effects\" },",
         "\"gain\": 0.8 },"},
        {"a group the settings do not have", "\"group\": \"effects\"\n    },\n    \"shoot\"",
         "\"group\": \"no_such_group\"\n    },\n    \"shoot\"", "\"group\": \"effects\" },", "\"group\": \"no_such_group\" },"},
    };
    for (const Rule& rule : rules) {
        CAPTURE(rule.name);
        const Fixture fixture("refused");
        fixture.EditExample(rule.inExample, rule.inExampleAs);
        const auto built = Build(fixture.Request());
        REQUIRE_FALSE(built.has_value());
        CHECK(built.error().code == ErrorCode::GameRule);
        CHECK_FALSE(Read(ShippedWith(rule.inShipped, rule.inShippedAs), "magazine_in").has_value());
    }

    // The bound itself: a gain of 4 both take.
    const Fixture fixture("bound");
    fixture.EditExample("\"gain\": 0.8", "\"gain\": 4");
    REQUIRE(Build(fixture.Request()).has_value());
    CHECK(Read(ShippedWith("\"gain\": 0.8", "\"gain\": 4"), "magazine_in").has_value());
    CHECK(Read(fixture.Built("viewmodel.event_sounds.json"), "magazine_in").has_value());
}
