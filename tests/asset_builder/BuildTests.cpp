// build and check: a model_events document made into anim_events and event_sounds, the catalog set against the
// manifest, every refusal leaving the content root as it was, and check telling what a build would change.
#include "TestSupport.hpp"

#include "asset_builder/Build.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/model/FbxLoader.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace asset_builder;
using namespace asset_builder_tests;
namespace Asset = GYO::Engine::Asset;
namespace Model = GYO::Engine::Model;
namespace fs = std::filesystem;

namespace {

// The name of the fixture model's one-second clip, as FbxLoader reads it.
std::string BendClip() {
    const std::vector<std::byte> bytes = ReadBytes(kModelFixture);
    const Model::FbxLoader loader;
    Asset::LoadContext context(Asset::AssetId("bar"), "bar.fbx", Model::FbxLoader::kDefaultMaxBytes);
    auto model = loader.Load(bytes, {}, context);
    REQUIRE(model.has_value());
    for (const Model::AnimationClip& clip : model->clips) {
        if (clip.name.find("Bend") != std::string::npos) return clip.name;
    }
    FAIL("no Bend clip");
    return {};
}

constexpr std::string_view kCatalog = R"({
  "version": 1,
  "assets": [
    {"id": "game.model.bar", "type": "model", "path": "models/bar.fbx", "settings": {"textures": false}},
    {"id": "game.audio.a", "type": "sound", "path": "audio/a.wav"},
    {"id": "game.audio.b", "type": "sound", "path": "audio/b.wav"},
    {"id": "game.audio.slow", "type": "sound", "path": "audio/slow.wav"},
    {"id": "game.model.notes", "type": "model", "path": "notes.fbx"},
    {"id": "game.text.sfx", "type": "text", "path": "audio/sfx.json"}
  ]
}
)";

constexpr std::string_view kManifest = R"({
  "schema": "gyo.asset_build",
  "version": 1,
  "builds": [
    {
      "source": "weapons/w/w.model_events.json",
      "outputs": {
        "anim_events": { "id": "game.anim_events.w", "path": "weapons/w/w.anim_events.json", "format": "gyo.anim_events", "version": 2 },
        "event_sounds": { "id": "game.event_sounds.w", "path": "weapons/w/w.event_sounds.json", "format": "gyo.event_sounds", "version": 2 }
      },
      "params": { "sound_settings": "audio/sfx.json" }
    }
  ]
}
)";

std::string Document(const std::string& clip) {
    return R"({
  "schema": "gyo.model_events",
  "version": 1,
  "preview_mesh": "../../models/bar.fbx",
  "clips": [
    {
      "model": "../../models/bar.fbx",
      "clip": ")" + clip + R"(",
      "events": [
        { "seconds": 0.25, "event": "magazine_in" },
        { "seconds": 0.50, "event": "end" }
      ]
    }
  ],
  "sounds": {
    "magazine_in": { "sound": "../../audio/a.wav", "sync_seconds": 0.33, "gain": 0.8, "group": "effects" },
    "shoot": { "sound": "../../audio/b.wav", "gain": 1.0, "group": "ui" }
  }
}
)";
}

std::string ExpectedAnimEvents(const std::string& clip) {
    return "{\n  \"schema\": \"gyo.anim_events\",\n  \"version\": 2,\n  \"clips\": [\n    {\n"
           "      \"model_asset_id\": \"game.model.bar\",\n      \"clip\": \"" + clip + "\",\n      \"events\": [\n"
           "        { \"seconds\": 0.25, \"event\": \"magazine_in\" },\n"
           "        { \"seconds\": 0.50, \"event\": \"end\" }\n      ]\n    }\n  ]\n}\n";
}

constexpr std::string_view kExpectedEventSounds =
    "{\n  \"schema\": \"gyo.event_sounds\",\n  \"version\": 2,\n"
    "  \"animation_events_asset_id\": \"game.anim_events.w\",\n  \"events\": {\n"
    "    \"magazine_in\": { \"sound_asset_id\": \"game.audio.a\", \"sync_seconds\": 0.33, \"gain\": 0.8, \"group\": \"effects\" },\n"
    "    \"shoot\": { \"sound_asset_id\": \"game.audio.b\", \"gain\": 1.0, \"group\": \"ui\" }\n  }\n}\n";

struct Fixture final {
    fs::path root;
    std::string clip;

    explicit Fixture(const std::string& name) : root(WorkDirectory("build-" + name)), clip(BendClip()) {
        WriteContent(root, {{"asset_catalog.json", std::string(kCatalog)}});
        WriteBytes(root / "models/bar.fbx", ReadBytes(kModelFixture));
        WriteBytes(root / "audio/a.wav", Wav(48000, 1, 16, 480));
        WriteBytes(root / "audio/b.wav", Wav(48000, 2, 16, 480));
        WriteBytes(root / "audio/slow.wav", Wav(44100, 1, 16, 441));
        WriteText(root / "notes.fbx", "not a model\n");
        WriteText(root / "audio/sfx.json", R"({"version": 7, "groups": {"effects": 1.0, "ui": 0.5}})");
        WriteText(root / "asset_build.json", std::string(kManifest));
        WriteText(root / "weapons/w/w.model_events.json", Document(clip));
    }

    [[nodiscard]] BuildRequest Request() const { return BuildRequest{Utf8(root), std::nullopt}; }

    void Edit(const std::string& path, const std::string_view from, const std::string_view to) const {
        WriteText(root / path, Replaced(ReadText(root / path), from, to));
    }

    [[nodiscard]] Asset::Content Content() const {
        auto content = Asset::ReadContent(Utf8(root));
        REQUIRE(content.has_value());
        return std::move(content).value();
    }
};

// The refusal of a build, which writes nothing; check refuses the same way.
Error Refusal(const Fixture& fixture) {
    const auto before = Snapshot(fixture.root);
    const auto built = Build(fixture.Request());
    REQUIRE_FALSE(built.has_value());
    CHECK(Snapshot(fixture.root) == before);
    const auto checked = Check(fixture.Request());
    REQUIRE_FALSE(checked.has_value());
    CHECK(checked.error().code == built.error().code);
    return built.error();
}

} // namespace

TEST_CASE("AB-4: a build writes both outputs as the mapping gives them and registers them as text") {
    const Fixture fixture("outputs");
    const auto built = Build(fixture.Request());
    REQUIRE(built.has_value());
    CHECK(built->written == std::vector<std::string>{"weapons/w/w.anim_events.json", "weapons/w/w.event_sounds.json",
                                                     "asset_catalog.json", "asset_build.outputs.json"});
    CHECK(built->registered == std::vector<std::string>{"game.anim_events.w", "game.event_sounds.w"});
    CHECK(ReadText(fixture.root / "weapons/w/w.anim_events.json") == ExpectedAnimEvents(fixture.clip));
    CHECK(ReadText(fixture.root / "weapons/w/w.event_sounds.json") == kExpectedEventSounds);
    const Asset::Content content = fixture.Content();
    for (const auto& [id, path] : {std::pair{"game.anim_events.w", "weapons/w/w.anim_events.json"},
                                   std::pair{"game.event_sounds.w", "weapons/w/w.event_sounds.json"}}) {
        const Asset::CatalogEntry* entry = Entry(content, id);
        REQUIRE(entry != nullptr);
        CHECK(entry->type == "text");
        CHECK(entry->path == path);
    }
    // The catalog keeps every byte the author wrote; the two entries follow the last one.
    CHECK(ReadText(fixture.root / "asset_catalog.json") ==
          Replaced(std::string(kCatalog), "\"path\": \"audio/sfx.json\"}",
                   "\"path\": \"audio/sfx.json\"},\n"
                   "    {\"id\": \"game.anim_events.w\", \"type\": \"text\", \"path\": \"weapons/w/w.anim_events.json\"},\n"
                   "    {\"id\": \"game.event_sounds.w\", \"type\": \"text\", \"path\": \"weapons/w/w.event_sounds.json\"}"));

    // Again: the same bytes are not written again, and nothing is registered twice.
    const auto before = Snapshot(fixture.root);
    const auto again = Build(fixture.Request());
    REQUIRE(again.has_value());
    CHECK(again->written.empty());
    CHECK(again->registered.empty());
    CHECK(again->unchanged.size() == 2);
    CHECK(Snapshot(fixture.root) == before);
}

TEST_CASE("AB-4: outputs with no clips and no sounds are empty lists") {
    const Fixture fixture("empty");
    WriteText(fixture.root / "weapons/w/w.model_events.json",
              R"({"schema": "gyo.model_events", "version": 1, "clips": [], "sounds": {}})");
    REQUIRE(Build(fixture.Request()).has_value());
    CHECK(ReadText(fixture.root / "weapons/w/w.anim_events.json") ==
          "{\n  \"schema\": \"gyo.anim_events\",\n  \"version\": 2,\n  \"clips\": []\n}\n");
    CHECK(ReadText(fixture.root / "weapons/w/w.event_sounds.json") ==
          "{\n  \"schema\": \"gyo.event_sounds\",\n  \"version\": 2,\n"
          "  \"animation_events_asset_id\": \"game.anim_events.w\",\n  \"events\": {}\n}\n");
}

TEST_CASE("AB-4: outputs already registered at their paths as text leave the catalog alone") {
    const Fixture fixture("registered");
    fixture.Edit("asset_catalog.json", "\"path\": \"audio/sfx.json\"}",
                 "\"path\": \"audio/sfx.json\"},\n"
                 "    {\"id\": \"game.anim_events.w\", \"type\": \"text\", \"path\": \"weapons/w/w.anim_events.json\"},\n"
                 "    {\"id\": \"game.event_sounds.w\", \"type\": \"text\", \"path\": \"weapons/w/w.event_sounds.json\"}");
    const std::string catalog = ReadText(fixture.root / "asset_catalog.json");
    const auto built = Build(fixture.Request());
    REQUIRE(built.has_value());
    CHECK(built->registered.empty());
    CHECK(std::find(built->written.begin(), built->written.end(), "asset_catalog.json") == built->written.end());
    CHECK(ReadText(fixture.root / "asset_catalog.json") == catalog);
}

TEST_CASE("AB-4: --source builds that build only") {
    const Fixture fixture("source");
    fixture.Edit("asset_build.json", "\n  ]\n}", R"(,
    {
      "source": "weapons/v/v.model_events.json",
      "outputs": {
        "anim_events": { "id": "game.anim_events.v", "path": "weapons/v/v.anim_events.json", "format": "gyo.anim_events", "version": 2 },
        "event_sounds": { "id": "game.event_sounds.v", "path": "weapons/v/v.event_sounds.json", "format": "gyo.event_sounds", "version": 2 }
      },
      "params": { "sound_settings": "audio/sfx.json" }
    }
  ]
})");
    WriteText(fixture.root / "weapons/v/v.model_events.json", Document(fixture.clip));
    BuildRequest request = fixture.Request();
    request.source = "weapons/v/v.model_events.json";
    const auto built = Build(request);
    REQUIRE(built.has_value());
    CHECK(built->registered == std::vector<std::string>{"game.anim_events.v", "game.event_sounds.v"});
    CHECK(fs::exists(fixture.root / "weapons/v/v.anim_events.json"));
    CHECK_FALSE(fs::exists(fixture.root / "weapons/w/w.anim_events.json"));

    request.source = "weapons/x.json";
    const auto unknown = Build(request);
    REQUIRE_FALSE(unknown.has_value());
    CHECK(unknown.error().code == ErrorCode::InvalidManifest);
}

TEST_CASE("AB-5: a document its converter does not read is refused and nothing is written") {
    const Fixture fixture("document");
    const std::string path = "weapons/w/w.model_events.json";
    SUBCASE("not JSON") { WriteText(fixture.root / path, "{"); }
    SUBCASE("no schema") { fixture.Edit(path, "\"schema\": \"gyo.model_events\",", ""); }
    SUBCASE("a member version 1 does not have") { fixture.Edit(path, "\"clips\": [", "\"notes\": 1,\n  \"clips\": ["); }
    SUBCASE("a clip without events") {
        fixture.Edit(path, "{ \"seconds\": 0.25, \"event\": \"magazine_in\" },\n        { \"seconds\": 0.50, \"event\": \"end\" }", "");
    }
    SUBCASE("events out of order") { fixture.Edit(path, "\"seconds\": 0.50", "\"seconds\": 0.10"); }
    SUBCASE("negative seconds") { fixture.Edit(path, "\"seconds\": 0.25", "\"seconds\": -0.25"); }
    SUBCASE("an empty event name") { fixture.Edit(path, "\"event\": \"end\"", "\"event\": \"\""); }
    SUBCASE("a gain above what the mixer plays") { fixture.Edit(path, "\"gain\": 0.8", "\"gain\": 8.5"); }
    SUBCASE("negative sync seconds") { fixture.Edit(path, "\"sync_seconds\": 0.33", "\"sync_seconds\": -1"); }
    SUBCASE("an empty group") { fixture.Edit(path, "\"group\": \"ui\"", "\"group\": \"\""); }
    SUBCASE("a sound without a gain") { fixture.Edit(path, ", \"gain\": 1.0", ""); }
    SUBCASE("a model and clip listed twice") {
        fixture.Edit(path, "\n  ],\n  \"sounds\"",
                     ",\n    { \"model\": \"../../models/bar.fbx\", \"clip\": \"" + fixture.clip +
                         "\", \"events\": [{ \"seconds\": 0.1, \"event\": \"x\" }] }\n  ],\n  \"sounds\"");
    }
    SUBCASE("a model and clip listed twice, the model under another spelling") {
        // Another spelling of models/bar.fbx as asset resolves it (ContentPath): one file, so one listing.
        fixture.Edit(path, "\n  ],\n  \"sounds\"",
                     ",\n    { \"model\": \"./../../models/bar.fbx\", \"clip\": \"" + fixture.clip +
                         "\", \"events\": [{ \"seconds\": 0.1, \"event\": \"x\" }] }\n  ],\n  \"sounds\"");
    }
    SUBCASE("a clip the model does not have") { fixture.Edit(path, "\"clip\": \"" + fixture.clip, "\"clip\": \"Run"); }
    SUBCASE("an event after the clip's end") { fixture.Edit(path, "\"seconds\": 0.50", "\"seconds\": 1.5"); }
    CHECK(Refusal(fixture).code == ErrorCode::InvalidDocument);
}

TEST_CASE("AB-5: a source no converter takes is refused") {
    const Fixture fixture("converter");
    SUBCASE("another version of the document") { fixture.Edit("weapons/w/w.model_events.json", "\"version\": 1", "\"version\": 2"); }
    SUBCASE("another version of an output") { fixture.Edit("asset_build.json", "\"gyo.event_sounds\", \"version\": 2", "\"gyo.event_sounds\", \"version\": 3"); }
    SUBCASE("an output missing") {
        fixture.Edit("asset_build.json",
                     ",\n        \"event_sounds\": { \"id\": \"game.event_sounds.w\", \"path\": \"weapons/w/w.event_sounds.json\", "
                     "\"format\": \"gyo.event_sounds\", \"version\": 2 }",
                     "");
    }
    CHECK(Refusal(fixture).code == ErrorCode::NoConverter);
}

TEST_CASE("AB-5: a parameter the converter does not take, or one it needs, is the manifest's fault") {
    const Fixture fixture("parameters");
    SUBCASE("missing") { fixture.Edit("asset_build.json", "\"sound_settings\": \"audio/sfx.json\"", ""); }
    SUBCASE("unknown") { fixture.Edit("asset_build.json", "\"sound_settings\": \"audio/sfx.json\"", "\"sound_settings\": \"audio/sfx.json\", \"x\": \"y\""); }
    SUBCASE("sound settings outside the content root") {
        fixture.Edit("asset_build.json", "\"sound_settings\": \"audio/sfx.json\"", "\"sound_settings\": \"../sfx.json\"");
    }
    CHECK(Refusal(fixture).code == ErrorCode::InvalidManifest);
}

TEST_CASE("AB-5: a path that names no registered file of the type needed is refused") {
    const Fixture fixture("references");
    const std::string path = "weapons/w/w.model_events.json";
    SUBCASE("not registered") { fixture.Edit(path, "\"sound\": \"../../audio/a.wav\"", "\"sound\": \"../../audio/c.wav\""); }
    SUBCASE("registered as another type") { fixture.Edit(path, "\"sound\": \"../../audio/a.wav\"", "\"sound\": \"../../models/bar.fbx\""); }
    SUBCASE("a sound in the game's format registered as text") {
        WriteBytes(fixture.root / "audio/t.wav", Wav(48000, 1, 16, 480));
        fixture.Edit("asset_catalog.json", "{\"id\": \"game.audio.b\"",
                     "{\"id\": \"game.text.t\", \"type\": \"text\", \"path\": \"audio/t.wav\"},\n    {\"id\": \"game.audio.b\"");
        fixture.Edit(path, "\"sound\": \"../../audio/a.wav\"", "\"sound\": \"../../audio/t.wav\"");
    }
    SUBCASE("a model registered as a sound") { fixture.Edit(path, "\"model\": \"../../models/bar.fbx\"", "\"model\": \"../../audio/a.wav\""); }
    SUBCASE("above the content root") { fixture.Edit(path, "\"sound\": \"../../audio/a.wav\"", "\"sound\": \"../../../audio/a.wav\""); }
    SUBCASE("with a backslash") { fixture.Edit(path, "\"sound\": \"../../audio/a.wav\"", "\"sound\": \"..\\\\..\\\\audio\\\\a.wav\""); }
    // Whether a written path names a content file is asset's resolution alone (ResolveReferencePath), for every path
    // of the document: these only show it is the one asked.
    SUBCASE("an absolute path") { fixture.Edit(path, "\"model\": \"../../models/bar.fbx\"", "\"model\": \"/models/bar.fbx\""); }
    SUBCASE("a preview mesh that names no content file") {
        fixture.Edit(path, "\"preview_mesh\": \"../../models/bar.fbx\"", "\"preview_mesh\": \"../../../bar.fbx\"");
    }
    SUBCASE("two entries have the file") {
        fixture.Edit("asset_catalog.json", "{\"id\": \"game.audio.b\"", "{\"id\": \"game.audio.a2\", \"type\": \"sound\", \"path\": \"audio/a.wav\"},\n    {\"id\": \"game.audio.b\"");
    }
    SUBCASE("a model that does not load") { fixture.Edit(path, "\"model\": \"../../models/bar.fbx\"", "\"model\": \"../../notes.fbx\""); }
    SUBCASE("a sound not in the game's format") { fixture.Edit(path, "\"sound\": \"../../audio/a.wav\"", "\"sound\": \"../../audio/slow.wav\""); }
    CHECK(Refusal(fixture).code == ErrorCode::InvalidReference);
}

TEST_CASE("AB-5: an event sound the game does not take is refused, with no value filled in") {
    const Fixture fixture("game");
    const std::string path = "weapons/w/w.model_events.json";
    SUBCASE("a gain above 4") { fixture.Edit(path, "\"gain\": 0.8", "\"gain\": 4.5"); }
    SUBCASE("no group") { fixture.Edit(path, ", \"group\": \"ui\"", ""); }
    SUBCASE("a group the sound settings do not have") { fixture.Edit(path, "\"group\": \"ui\"", "\"group\": \"music\""); }
    SUBCASE("sync seconds no float holds") { fixture.Edit(path, "\"sync_seconds\": 0.33", "\"sync_seconds\": 1e300"); }
    const Error error = Refusal(fixture);
    CHECK(error.code == ErrorCode::GameRule);
    CHECK(error.detail.find("weapons/w/w.model_events.json: sounds.") == 0);
}

TEST_CASE("AB-5: sound settings without groups take any group, as the game reads none of the event sounds then") {
    const Fixture fixture("no-groups");
    WriteText(fixture.root / "audio/sfx.json", R"({"version": 7})");
    fixture.Edit("weapons/w/w.model_events.json", "\"group\": \"ui\"", "\"group\": \"music\"");
    REQUIRE(Build(fixture.Request()).has_value());
    // A group is still required: the format has one, and the game reads it once the settings have groups.
    fixture.Edit("weapons/w/w.model_events.json", ", \"group\": \"music\"", "");
    CHECK(Refusal(fixture).code == ErrorCode::GameRule);
}

TEST_CASE("AB-5: a gain of 4 is the game's and is kept as written") {
    const Fixture fixture("gain-four");
    fixture.Edit("weapons/w/w.model_events.json", "\"gain\": 0.8", "\"gain\": 4.0e0");
    REQUIRE(Build(fixture.Request()).has_value());
    CHECK(ReadText(fixture.root / "weapons/w/w.event_sounds.json").find("\"gain\": 4.0e0,") != std::string::npos);
}

TEST_CASE("AB-5: the manifest and the catalog disagreeing is refused and the catalog is not changed") {
    const Fixture fixture("mismatch");
    SUBCASE("the id registered at another path") {
        fixture.Edit("asset_catalog.json", "{\"id\": \"game.audio.b\"",
                     "{\"id\": \"game.anim_events.w\", \"type\": \"text\", \"path\": \"old/w.anim_events.json\"},\n    {\"id\": \"game.audio.b\"");
    }
    SUBCASE("the path registered under another id") {
        fixture.Edit("asset_catalog.json", "{\"id\": \"game.audio.b\"",
                     "{\"id\": \"game.anim_events.old\", \"type\": \"text\", \"path\": \"weapons/w/w.anim_events.json\"},\n    {\"id\": \"game.audio.b\"");
    }
    SUBCASE("the id registered as another type") {
        fixture.Edit("asset_catalog.json", "{\"id\": \"game.audio.b\"",
                     "{\"id\": \"game.anim_events.w\", \"type\": \"json\", \"path\": \"weapons/w/w.anim_events.json\"},\n    {\"id\": \"game.audio.b\"");
    }
    const Error error = Refusal(fixture);
    CHECK(error.code == ErrorCode::CatalogMismatch);
    CHECK(error.detail.find("game.anim_events") != std::string::npos);
}

TEST_CASE("AB-5: an output that would replace a catalog, a build's source or another asset's file is refused") {
    const Fixture fixture("kept");
    std::string output = "asset_catalog.json";
    SUBCASE("a catalog") {}
    SUBCASE("another asset's file by another spelling") {
        std::error_code error;
        fs::create_directory_symlink(fixture.root / "audio", fixture.root / "sounds", error);
        if (error) {
            MESSAGE("skipped: no symbolic link here (" << error.message() << ")");
            return;
        }
        output = "sounds/a.wav";
    }
    SUBCASE("a build's source by another spelling") {
        std::error_code error;
        fs::create_directory_symlink(fixture.root / "weapons/w", fixture.root / "alias", error);
        if (error) {
            MESSAGE("skipped: no symbolic link here (" << error.message() << ")");
            return;
        }
        output = "alias/w.model_events.json";
    }
    fixture.Edit("asset_build.json", "\"weapons/w/w.anim_events.json\"", "\"" + output + "\"");
    CHECK(Refusal(fixture).code == ErrorCode::ReplacesKeptFile);
}

TEST_CASE("AB-5: one build refused writes no other build's outputs") {
    const Fixture fixture("partial");
    fixture.Edit("asset_build.json", "\n  ]\n}", R"(,
    {
      "source": "weapons/v/v.model_events.json",
      "outputs": {
        "anim_events": { "id": "game.anim_events.v", "path": "weapons/v/v.anim_events.json", "format": "gyo.anim_events", "version": 2 },
        "event_sounds": { "id": "game.event_sounds.v", "path": "weapons/v/v.event_sounds.json", "format": "gyo.event_sounds", "version": 2 }
      },
      "params": { "sound_settings": "audio/sfx.json" }
    }
  ]
})");
    WriteText(fixture.root / "weapons/v/v.model_events.json",
              Replaced(Document(fixture.clip), "\"gain\": 0.8", "\"gain\": 5"));
    CHECK(Refusal(fixture).code == ErrorCode::GameRule);
    CHECK_FALSE(fs::exists(fixture.root / "weapons/w/w.anim_events.json"));
}

TEST_CASE("AB-6: check is up to date after a build and names every difference after a change") {
    const Fixture fixture("check");
    {
        const auto before = Check(fixture.Request());
        REQUIRE(before.has_value());
        CHECK(before->missing == std::vector<std::string>{"weapons/w/w.anim_events.json", "weapons/w/w.event_sounds.json"});
        CHECK(before->unregistered == std::vector<std::string>{"game.anim_events.w", "game.event_sounds.w"});
    }
    REQUIRE(Build(fixture.Request()).has_value());
    const auto clean = Check(fixture.Request());
    REQUIRE(clean.has_value());
    CHECK(clean->UpToDate());

    SUBCASE("an output's value changed by hand") {
        fixture.Edit("weapons/w/w.event_sounds.json", "\"gain\": 0.8", "\"gain\": 0.9");
        const auto checked = Check(fixture.Request());
        REQUIRE(checked.has_value());
        CHECK(checked->different == std::vector<std::string>{"weapons/w/w.event_sounds.json"});
        CHECK(checked->missing.empty());
        CHECK(checked->unregistered.empty());
    }
    SUBCASE("a catalog entry removed") {
        fixture.Edit("asset_catalog.json",
                     ",\n    {\"id\": \"game.event_sounds.w\", \"type\": \"text\", \"path\": \"weapons/w/w.event_sounds.json\"}", "");
        const auto checked = Check(fixture.Request());
        REQUIRE(checked.has_value());
        CHECK(checked->unregistered == std::vector<std::string>{"game.event_sounds.w"});
        CHECK(checked->different.empty());
    }
    SUBCASE("the source changed") {
        fixture.Edit("weapons/w/w.model_events.json", "\"seconds\": 0.25", "\"seconds\": 0.3");
        const auto checked = Check(fixture.Request());
        REQUIRE(checked.has_value());
        CHECK(checked->different == std::vector<std::string>{"weapons/w/w.anim_events.json"});
    }
    SUBCASE("an output removed") {
        fs::remove(fixture.root / "weapons/w/w.anim_events.json");
        const auto checked = Check(fixture.Request());
        REQUIRE(checked.has_value());
        CHECK(checked->missing == std::vector<std::string>{"weapons/w/w.anim_events.json"});
    }
}

TEST_CASE("AB-case: build refuses a file it reads that is stored under another spelling, writing nothing") {
    const Fixture fixture("case-read");
    Respell(fixture.root / "models" / "bar.fbx", fixture.root / "models" / "Bar.fbx");
    if (IgnoresCase(fixture.root)) {
        const Error error = Refusal(fixture);
        CHECK(error.code == ErrorCode::CaseMismatch);
        CHECK(error.detail == "weapons/w/w.model_events.json: models/bar.fbx is stored as models/Bar.fbx");
    } else {
        CHECK_FALSE(Build(fixture.Request()).has_value()); // models/bar.fbx is not there to read
    }
}

TEST_CASE("AB-case: a build manifest stored under another spelling is refused") {
    const Fixture fixture("case-manifest");
    Respell(fixture.root / "asset_build.json", fixture.root / "Asset_Build.json");
    if (IgnoresCase(fixture.root)) {
        const Error error = Refusal(fixture);
        CHECK(error.code == ErrorCode::CaseMismatch);
        CHECK(error.detail == "asset_build.json is stored as Asset_Build.json");
    } else {
        CHECK_FALSE(Build(fixture.Request()).has_value());
    }
}

TEST_CASE("AB-case: build refuses to write an output stored under another spelling") {
    const Fixture fixture("case-output");
    REQUIRE(Build(fixture.Request()).has_value());
    Respell(fixture.root / "weapons" / "w" / "w.anim_events.json", fixture.root / "weapons" / "w" / "W.anim_events.json");
    if (IgnoresCase(fixture.root)) {
        const Error error = Refusal(fixture);
        CHECK(error.code == ErrorCode::CaseMismatch);
        CHECK(error.detail == "weapons/w/w.anim_events.json is stored as weapons/w/W.anim_events.json");
    } else {
        CHECK(Build(fixture.Request()).has_value()); // a file of another name: the output is written anew
    }
}

TEST_CASE("AB-case: build reads only what it needs; check names every registered file and source misspelled") {
    const Fixture fixture("case-check");
    REQUIRE(Build(fixture.Request()).has_value());
    Respell(fixture.root / "audio" / "slow.wav", fixture.root / "audio" / "Slow.wav");
    Respell(fixture.root / "notes.fbx", fixture.root / "Notes.fbx");
    Respell(fixture.root / "weapons", fixture.root / "Weapons");
    if (IgnoresCase(fixture.root)) {
        const auto before = Snapshot(fixture.root);
        const auto checked = Check(fixture.Request());
        REQUIRE_FALSE(checked.has_value());
        CHECK(checked.error().code == ErrorCode::CaseMismatch);
        CHECK(checked.error().detail == "weapons/w/w.model_events.json is stored as Weapons/w/w.model_events.json\n"
                                        "audio/slow.wav is stored as audio/Slow.wav\n"
                                        "notes.fbx is stored as Notes.fbx\n"
                                        "weapons/w/w.anim_events.json is stored as Weapons/w/w.anim_events.json\n"
                                        "weapons/w/w.event_sounds.json is stored as Weapons/w/w.event_sounds.json");
        // build checks the files it writes, then stops at the first file it reads.
        const auto built = Build(fixture.Request());
        REQUIRE_FALSE(built.has_value());
        CHECK(built.error().detail == "weapons/w/w.anim_events.json is stored as Weapons/w/w.anim_events.json\n"
                                      "weapons/w/w.event_sounds.json is stored as Weapons/w/w.event_sounds.json");
        CHECK(Snapshot(fixture.root) == before);
    } else {
        CHECK_FALSE(Check(fixture.Request()).has_value()); // the source is not there to read
    }
}

TEST_CASE("AB-DI3: a write that fails part way names what it wrote, and building again completes it") {
    const Fixture fixture("io");
    // The outputs' folder can be written, the content root (the catalog's folder) cannot.
    fs::create_directories(fixture.root / "weapons/w");
    fs::permissions(fixture.root, fs::perms::owner_write, fs::perm_options::remove);
    // Where permissions do not stop this process (Windows' read-only folders, a superuser), a write to the root
    // succeeds and there is no part-way failure to make.
    const bool writable = std::ofstream(fixture.root / "probe.txt").good();
    if (writable) {
        fs::permissions(fixture.root, fs::perms::owner_write, fs::perm_options::add);
        MESSAGE("skipped: permissions do not stop this process from writing the content root");
        return;
    }
    const auto built = Build(fixture.Request());
    fs::permissions(fixture.root, fs::perms::owner_write, fs::perm_options::add);
    REQUIRE_FALSE(built.has_value());
    CHECK(built.error().code == ErrorCode::WriteFailed);
    CHECK(built.error().detail.find("written before it: weapons/w/w.anim_events.json, weapons/w/w.event_sounds.json") !=
          std::string::npos);
    CHECK(ReadText(fixture.root / "weapons/w/w.anim_events.json") == ExpectedAnimEvents(fixture.clip));

    const auto again = Build(fixture.Request());
    REQUIRE(again.has_value());
    CHECK(again->written == std::vector<std::string>{"asset_catalog.json", "asset_build.outputs.json"});
    CHECK(Check(fixture.Request())->UpToDate());
}
