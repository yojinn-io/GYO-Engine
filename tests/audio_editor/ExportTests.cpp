// Exporting a sound into a content root (master's ExportSound tests in tests/audio_editor/AudioEditorCoreTests.cpp,
// with a content root in place of an asset root and one catalog file), and the clip read back by the audio Module.
#include "TestSupport.hpp"

#include "audio_editor/SoundExport.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/WavLoader.hpp"

#include <filesystem>
#include <iterator>
#include <span>
#include <string>

using namespace audio_editor;
using namespace audio_editor_tests;
namespace Engine = GYO::Engine;

namespace {

constexpr const char* kCatalog = R"({
  "version": 1,
  "assets": [
    { "id": "game.text.settings", "type": "text", "path": "settings.json" },
    { "id": "game.audio.shot",
      "type": "sound", "path": "audio/shot.wav" },

    { "id": "game.font.ui", "type": "font", "path": "fonts/ui.ttf" }
  ]
}
)";

// A content root with one catalog, and a source outside it.
struct Workspace final {
    std::filesystem::path root;
    std::filesystem::path content;
    std::filesystem::path source;
};

Workspace MakeWorkspace(const std::string& name, const char* reference, const std::string& catalog) {
    Workspace workspace;
    workspace.root = WorkDirectory(name);
    workspace.content = workspace.root / "content";
    workspace.source = workspace.root / "outside" / "raw.wav";
    WriteContent(workspace.content, {{"asset_catalog.json", catalog}});
    std::filesystem::create_directories(workspace.source.parent_path());
    std::filesystem::copy_file(kReference / reference, workspace.source);
    return workspace;
}

ExportRequest Request(const Workspace& workspace, std::string id, std::string path) {
    ExportRequest request;
    request.sourcePath = Utf8(workspace.source);
    request.contentRoot = Utf8(workspace.content);
    request.id = std::move(id);
    request.path = std::move(path);
    return request;
}

} // namespace

TEST_CASE("ExportSound writes the clip and its entry, the audio Module reads the clip, and the source stays") {
    const Workspace workspace = MakeWorkspace("export", "stereo_22050_pcm24.wav", kCatalog);
    const auto sourceBytes = ReadBytes(workspace.source);
    const ExportRequest request = Request(workspace, "game.audio.reload", "audio/reload.wav");
    const auto report = ExportSound(request);
    REQUIRE(report.has_value());
    CHECK(report->added);
    CHECK(report->catalog == "asset_catalog.json");
    CHECK(report->outputRate == Engine::Audio::kSampleRate);
    CHECK(report->channels == 2);
    CHECK(report->frames == 653); // floor(300 * 48000 / 22050), as the script's reference has it
    CHECK(ReadBytes(workspace.source) == sourceBytes);
    // No temporary file is left beside the clip, whatever engine/io names it.
    const auto audio = workspace.content / "audio";
    CHECK(std::distance(std::filesystem::directory_iterator(audio), std::filesystem::directory_iterator{}) == 1);
    CHECK(ReadText(workspace.content / "asset_catalog.json").find("\"path\": \"audio/reload.wav\"") != std::string::npos);
    const auto content = Engine::Asset::ReadContent(Utf8(workspace.content));
    REQUIRE(content.has_value());
    CHECK(content->catalogs.at(0).assets.back().id.Text() == "game.audio.reload");

    // The sound loader takes it: 48000 Hz, PCM16, the source's two channels.
    const auto clip = ReadBytes(audio / "reload.wav");
    Engine::Asset::LoadContext context(Engine::Asset::AssetId("game.audio.reload"), "audio/reload.wav",
                                       Engine::Audio::WavLoader::kDefaultMaxBytes);
    const auto loaded = Engine::Audio::WavLoader{}.Load(std::span<const std::byte>(clip), {}, context);
    REQUIRE(loaded.has_value());
    CHECK(loaded->View().channels == 2);
    CHECK(loaded->View().frames == 653);

    // The same request again gives the same bytes and updates in place.
    const auto second = ExportSound(request);
    REQUIRE(second.has_value());
    CHECK_FALSE(second->added);
    CHECK(ReadBytes(audio / "reload.wav") == clip);
}

TEST_CASE("ExportSound keeps an existing entry's other fields when it moves the clip") {
    const Workspace workspace = MakeWorkspace("metadata", "mono_44100_pcm16.wav", R"({
  "version": 1,
  "assets": [
    { "id": "game.audio.shot", "type": "sound", "path": "audio/shot.wav", "note": "kept" }
  ]
}
)");
    const auto report = ExportSound(Request(workspace, "game.audio.shot", "audio/shot_v2.wav"));
    REQUIRE(report.has_value());
    CHECK_FALSE(report->added);
    CHECK(report->previousPath == std::optional<std::string>("audio/shot.wav"));
    CHECK(ReadText(workspace.content / "asset_catalog.json") == R"({
  "version": 1,
  "assets": [
    { "id": "game.audio.shot", "type": "sound", "path": "audio/shot_v2.wav", "note": "kept" }
  ]
}
)");
}

TEST_CASE("ExportSound refuses a content root asset refuses, and writes nothing") {
    const std::string catalog = R"({
  "version": 1,
  "assets": [
    { "id": "game.audio.old", "type": "sound", "path": "../outside.wav" }
  ]
}
)";
    const Workspace workspace = MakeWorkspace("bad-catalog", "mono_44100_pcm16.wav", catalog);
    const auto refused = ExportSound(Request(workspace, "game.audio.new", "audio/new.wav"));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidCatalog);
    CHECK(ReadText(workspace.content / "asset_catalog.json") == catalog);
    CHECK_FALSE(std::filesystem::exists(workspace.content / "audio" / "new.wav"));

    // An id in two catalogs (rule (A) 3 across the content).
    const Workspace twice = MakeWorkspace("duplicate-id", "mono_44100_pcm16.wav", kCatalog);
    WriteContent(twice.content,
                 {{"asset_catalog.json", kCatalog},
                  {"more.json", R"({"version": 1, "assets": [{"id": "game.font.ui", "type": "font", "path": "b.ttf"}]})"}});
    const auto duplicate = ExportSound(Request(twice, "game.audio.new", "audio/new.wav"));
    REQUIRE_FALSE(duplicate.has_value());
    CHECK(duplicate.error().code == ErrorCode::InvalidCatalog);
    CHECK_FALSE(std::filesystem::exists(twice.content / "audio" / "new.wav"));

    // No content.json: a file that cannot be read.
    ExportRequest nowhere = Request(twice, "game.audio.new", "audio/new.wav");
    nowhere.contentRoot = Utf8(twice.root / "nowhere");
    const auto missing = ExportSound(nowhere);
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().code == ErrorCode::ReadFailed);
}

TEST_CASE("ExportSound refuses to overwrite its source, content.json or a catalog, and writes nothing for a bad source") {
    const Workspace workspace = MakeWorkspace("refuse", "mono_44100_pcm16.wav", kCatalog);
    std::filesystem::create_directories(workspace.content / "audio");
    std::filesystem::copy_file(kReference / "mono_44100_pcm16.wav", workspace.content / "audio" / "raw.wav");
    const std::string manifest = ReadText(workspace.content / "content.json");

    ExportRequest request = Request(workspace, "game.audio.raw", "audio/raw.wav");
    request.sourcePath = Utf8(workspace.content / "audio" / "raw.wav");
    const auto rawBytes = ReadBytes(workspace.content / "audio" / "raw.wav");
    auto refused = ExportSound(request);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidRegistration);
    CHECK(ReadBytes(workspace.content / "audio" / "raw.wav") == rawBytes);

    // A catalog named like a clip: the clip may not replace it.
    WriteContent(workspace.content, {{"asset_catalog.json", kCatalog}, {"audio/list.wav", R"({"version": 1, "assets": []})"}});
    request = Request(workspace, "game.audio.list", "audio/list.wav");
    refused = ExportSound(request);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidRegistration);
    CHECK(ReadText(workspace.content / "audio" / "list.wav") == R"({"version": 1, "assets": []})");
    WriteText(workspace.content / "content.json", manifest);

    // Not a .wav path: the sound loader would not take the entry.
    refused = ExportSound(Request(workspace, "game.audio.ogg", "audio/a.ogg"));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidRegistration);

    WriteText(workspace.root / "bad.wav", "RIFF....WAVEjunk");
    request = Request(workspace, "game.audio.bad", "audio/bad.wav");
    request.sourcePath = Utf8(workspace.root / "bad.wav");
    refused = ExportSound(request);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidWav);
    CHECK_FALSE(std::filesystem::exists(workspace.content / "audio" / "bad.wav"));
    CHECK(ReadText(workspace.content / "asset_catalog.json") == kCatalog);
    CHECK_FALSE(std::filesystem::exists(workspace.content / "audio" / "a.ogg"));
}

TEST_CASE("ExportSound updates an id in the catalog that has it and leaves the other catalog's bytes") {
    const std::string more = R"({"version": 1,
 "assets": [{"id": "game.audio.step", "type": "sound", "path": "audio/step.wav", "loop": false}]})";
    const Workspace workspace = MakeWorkspace("two-catalogs", "mono_44100_pcm16.wav", kCatalog);
    WriteContent(workspace.content, {{"asset_catalog.json", kCatalog}, {"audio.json", more}});
    const auto report = ExportSound(Request(workspace, "game.audio.step", "audio/step_v2.wav"));
    REQUIRE(report.has_value());
    CHECK(report->catalog == "audio.json");
    CHECK_FALSE(report->added);
    CHECK(ReadText(workspace.content / "asset_catalog.json") == kCatalog);
    CHECK(ReadText(workspace.content / "audio.json") ==
          R"({"version": 1,
 "assets": [{"id": "game.audio.step", "type": "sound", "path": "audio/step_v2.wav", "loop": false}]})");

    ExportRequest named = Request(workspace, "game.audio.new", "audio/new.wav");
    named.catalog = "audio.json";
    const auto added = ExportSound(named);
    REQUIRE(added.has_value());
    CHECK(added->catalog == "audio.json");
    CHECK(ReadText(workspace.content / "asset_catalog.json") == kCatalog);
    CHECK(ReadText(workspace.content / "audio.json").find("\"id\": \"game.audio.new\"") != std::string::npos);
}

TEST_CASE("ExportSound never replaces another registered asset's file, whatever the case of the path") {
    const Workspace workspace = MakeWorkspace("other-asset", "mono_44100_pcm16.wav", kCatalog);
    WriteText(workspace.content / "audio" / "shot.wav", "ORIGINAL");
    // The same path as another id: refused by the registration.
    auto refused = ExportSound(Request(workspace, "game.audio.new", "audio/shot.wav"));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidRegistration);
    // Another case: the same file where names ignore case (macOS and Windows by default), refused; another file where
    // they do not (Linux), written beside it. Either way the other asset's file stays.
    const auto other = ExportSound(Request(workspace, "game.audio.new", "Audio/Shot.wav"));
    if (!other) CHECK(other.error().code == ErrorCode::InvalidRegistration);
    CHECK(ReadText(workspace.content / "audio" / "shot.wav") == "ORIGINAL");
}
