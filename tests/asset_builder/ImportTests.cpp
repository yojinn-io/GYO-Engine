// import: a file copied into a content root and registered; a sound or a model checked as the game reads it. The
// refusals of master's export (tests/audio_editor/ExportTests.cpp before AssetBuilder took the registration over)
// that are about the content root are here.
#include "TestSupport.hpp"

#include "asset_builder/Import.hpp"

#include "engine/asset/Catalog.hpp"

#include <filesystem>
#include <optional>
#include <string>

using namespace asset_builder;
using namespace asset_builder_tests;
namespace Asset = GYO::Engine::Asset;
namespace fs = std::filesystem;

namespace {

constexpr const char* kCatalog = "{\n  \"version\": 1,\n  \"assets\": [\n"
                                 "    {\"id\": \"game.text.settings\", \"type\": \"text\", \"path\": \"settings.json\"}\n"
                                 "  ]\n}\n";

// A content root with one catalog and its one asset, and a folder of files to import beside it.
struct Fixture final {
    fs::path root;
    fs::path inbox;

    explicit Fixture(const std::string& name) {
        const fs::path work = WorkDirectory("import-" + name);
        root = work / "content";
        inbox = work / "inbox";
        WriteContent(root, {{"asset_catalog.json", kCatalog}});
        WriteText(root / "settings.json", "{}\n");
        WriteText(root / "asset_build.json", "{\"schema\": \"gyo.asset_build\", \"version\": 1, \"builds\": []}\n");
        WriteBytes(inbox / "a.wav", Wav(48000, 2, 16, 480));
        WriteBytes(inbox / "slow.wav", Wav(44100, 1, 16, 441));
        WriteBytes(inbox / "wide.wav", Wav(48000, 1, 24, 480));
        WriteBytes(inbox / "bar.fbx", ReadBytes(kModelFixture));
        WriteText(inbox / "notes.txt", "not a model\n");
    }

    [[nodiscard]] ImportRequest Request(const std::string& file, std::string path, std::string id, std::string type) const {
        ImportRequest request;
        request.contentRoot = Utf8(root);
        request.file = Utf8(inbox / file);
        request.path = std::move(path);
        request.id = std::move(id);
        request.type = std::move(type);
        return request;
    }

    [[nodiscard]] Asset::Content Content() const {
        auto content = Asset::ReadContent(Utf8(root));
        REQUIRE(content.has_value());
        return std::move(content).value();
    }
};

ErrorCode Refusal(const Fixture& fixture, const ImportRequest& request) {
    const auto before = Snapshot(fixture.root);
    const auto imported = ImportAsset(request);
    REQUIRE_FALSE(imported.has_value());
    CHECK(Snapshot(fixture.root) == before); // nothing written
    return imported.error().code;
}

} // namespace

TEST_CASE("AB-case: a path whose folder is stored under another spelling is refused and nothing is written") {
    const Fixture fixture("case-folder");
    WriteText(fixture.root / "Audio" / "keep.txt", "x\n");
    const auto before = Snapshot(fixture.root);
    const auto imported = ImportAsset(fixture.Request("a.wav", "audio/a.wav", "game.audio.a", "sound"));
    if (IgnoresCase(fixture.root)) {
        REQUIRE_FALSE(imported.has_value());
        CHECK(imported.error().code == ErrorCode::CaseMismatch);
        CHECK(imported.error().detail == "audio/a.wav is stored as Audio/a.wav");
        CHECK(Snapshot(fixture.root) == before);
    } else {
        // Another folder where names compare byte for byte: nothing is misspelled.
        CHECK(imported.has_value());
    }
}

TEST_CASE("AB-case: a file already in the content root, registered under another spelling of its name, is refused") {
    const Fixture fixture("case-file");
    WriteBytes(fixture.root / "audio" / "Hit.wav", Wav(48000, 1, 16, 480));
    ImportRequest request = fixture.Request("a.wav", "audio/hit.wav", "game.audio.hit", "sound");
    request.file = Utf8(fixture.root / "audio" / "Hit.wav");
    const auto imported = ImportAsset(request);
    if (IgnoresCase(fixture.root)) {
        REQUIRE_FALSE(imported.has_value());
        CHECK(imported.error().code == ErrorCode::CaseMismatch);
        CHECK(imported.error().detail == "audio/hit.wav is stored as audio/Hit.wav");
    } else {
        CHECK(imported.has_value()); // audio/hit.wav is another file there: the sound is copied to it
    }
}

TEST_CASE("AB-case: a catalog content.json lists under another spelling is refused") {
    const Fixture fixture("case-catalog");
    Respell(fixture.root / "asset_catalog.json", fixture.root / "Asset_Catalog.json");
    const auto imported = ImportAsset(fixture.Request("a.wav", "audio/a.wav", "game.audio.a", "sound"));
    REQUIRE_FALSE(imported.has_value());
    if (IgnoresCase(fixture.root)) {
        CHECK(imported.error().code == ErrorCode::CaseMismatch);
        CHECK(imported.error().detail == "asset_catalog.json is stored as Asset_Catalog.json");
    } else {
        CHECK(imported.error().code == ErrorCode::ReadFailed);
    }
}

TEST_CASE("AB-2: a sound is copied to its path and registered") {
    const Fixture fixture("sound");
    const auto imported = ImportAsset(fixture.Request("a.wav", "audio/a.wav", "game.audio.a", "sound"));
    REQUIRE(imported.has_value());
    CHECK(imported->copied);
    CHECK(imported->added);
    CHECK(imported->catalog == "asset_catalog.json");
    CHECK(ReadBytes(fixture.root / "audio/a.wav") == ReadBytes(fixture.inbox / "a.wav"));
    const Asset::Content content = fixture.Content();
    const Asset::CatalogEntry* entry = Entry(content, "game.audio.a");
    REQUIRE(entry != nullptr);
    CHECK(entry->type == "sound");
    CHECK(entry->path == "audio/a.wav");
    CHECK(ReadText(fixture.root / "asset_catalog.json") ==
          "{\n  \"version\": 1,\n  \"assets\": [\n"
          "    {\"id\": \"game.text.settings\", \"type\": \"text\", \"path\": \"settings.json\"},\n"
          "    {\"id\": \"game.audio.a\", \"type\": \"sound\", \"path\": \"audio/a.wav\"}\n  ]\n}\n");
}

TEST_CASE("AB-2: a file already at its path is registered without a copy") {
    const Fixture fixture("in-place");
    WriteBytes(fixture.root / "audio/a.wav", ReadBytes(fixture.inbox / "a.wav"));
    ImportRequest request = fixture.Request("a.wav", "audio/a.wav", "game.audio.a", "sound");
    request.file = Utf8(fixture.root / "audio/a.wav");
    const auto imported = ImportAsset(request);
    REQUIRE(imported.has_value());
    CHECK_FALSE(imported->copied);
    CHECK(Entry(fixture.Content(), "game.audio.a") != nullptr);
}

TEST_CASE("AB-2: a registration the catalog already has leaves the catalog's file as it is") {
    const Fixture fixture("already-registered");
    // Laid out by hand, not as asset writes it: rewriting it would change its bytes.
    const std::string catalog = "{ \"version\": 1, \"assets\": [\r\n"
                                "\t{ \"id\": \"game.text.settings\", \"type\": \"text\", \"path\": \"settings.json\" },\r\n"
                                "\t{ \"id\": \"game.audio.a\", \"type\": \"sound\", \"path\": \"audio/a.wav\" }\r\n"
                                "] }\r\n";
    WriteText(fixture.root / "asset_catalog.json", catalog);
    WriteBytes(fixture.root / "audio/a.wav", ReadBytes(fixture.inbox / "a.wav"));
    const auto imported = ImportAsset(fixture.Request("a.wav", "audio/a.wav", "game.audio.a", "sound"));
    REQUIRE(imported.has_value());
    CHECK_FALSE(imported->added);
    CHECK(ReadText(fixture.root / "asset_catalog.json") == catalog);
}

TEST_CASE("AB-2: a model is registered with its settings when it loads under them") {
    const Fixture fixture("model");
    ImportRequest request = fixture.Request("bar.fbx", "models/bar.fbx", "game.model.bar", "model");
    request.settings = R"({ "meshes": false, "textures": false })";
    const auto imported = ImportAsset(request);
    REQUIRE(imported.has_value());
    const Asset::Content content = fixture.Content();
    const Asset::CatalogEntry* entry = Entry(content, "game.model.bar");
    REQUIRE(entry != nullptr);
    CHECK(entry->settings == std::optional<std::string>(R"({"meshes":false,"textures":false})"));

    // The same id again with other settings: only the settings change.
    ImportRequest again = fixture.Request("bar.fbx", "models/bar.fbx", "game.model.bar", "model");
    again.settings = R"({"tangents": false})";
    const auto updated = ImportAsset(again);
    REQUIRE(updated.has_value());
    CHECK_FALSE(updated->added);
    CHECK(Entry(fixture.Content(), "game.model.bar")->settings == std::optional<std::string>(R"({"tangents":false})"));
}

TEST_CASE("AB-2: other types are registered by the catalog's rules only") {
    const Fixture fixture("text");
    const auto imported = ImportAsset(fixture.Request("notes.txt", "notes/notes.txt", "game.text.notes", "text"));
    REQUIRE(imported.has_value());
    CHECK(Entry(fixture.Content(), "game.text.notes")->type == "text");
}

TEST_CASE("AB-2: a sound or a model the game would not read is refused and nothing is written") {
    const Fixture fixture("format");
    SUBCASE("not 48000 Hz") {
        CHECK(Refusal(fixture, fixture.Request("slow.wav", "audio/slow.wav", "game.audio.slow", "sound")) ==
              ErrorCode::InvalidImport);
    }
    SUBCASE("not 16-bit") {
        CHECK(Refusal(fixture, fixture.Request("wide.wav", "audio/wide.wav", "game.audio.wide", "sound")) ==
              ErrorCode::InvalidImport);
    }
    SUBCASE("a sound not in the loader's format") {
        CHECK(Refusal(fixture, fixture.Request("a.wav", "audio/a.ogg", "game.audio.a", "sound")) == ErrorCode::InvalidImport);
    }
    SUBCASE("not FBX") {
        CHECK(Refusal(fixture, fixture.Request("notes.txt", "models/notes.fbx", "game.model.notes", "model")) ==
              ErrorCode::InvalidImport);
    }
    SUBCASE("settings the model loader does not take") {
        ImportRequest request = fixture.Request("bar.fbx", "models/bar.fbx", "game.model.bar", "model");
        request.settings = R"({"lods": 3})";
        CHECK(Refusal(fixture, request) == ErrorCode::InvalidImport);
    }
    SUBCASE("settings that are not an object") {
        ImportRequest request = fixture.Request("bar.fbx", "models/bar.fbx", "game.model.bar", "model");
        request.settings = "[]";
        CHECK(Refusal(fixture, request) == ErrorCode::InvalidRegistration);
    }
}

TEST_CASE("AB-2: a file that would replace content.json, a catalog, the manifest or another asset is refused") {
    const Fixture fixture("kept");
    CHECK(Refusal(fixture, fixture.Request("notes.txt", "asset_catalog.json", "game.text.notes", "text")) ==
          ErrorCode::ReplacesKeptFile);
    CHECK(Refusal(fixture, fixture.Request("notes.txt", "asset_build.json", "game.text.notes", "text")) ==
          ErrorCode::ReplacesKeptFile);
    // content.json is no asset path at all, and a path of another id is the registration's refusal.
    CHECK(Refusal(fixture, fixture.Request("notes.txt", "content.json", "game.text.notes", "text")) ==
          ErrorCode::InvalidRegistration);
    CHECK(Refusal(fixture, fixture.Request("notes.txt", "settings.json", "game.text.notes", "text")) ==
          ErrorCode::InvalidRegistration);
    // Another asset's file reached by another spelling of its path.
    std::error_code error;
    fs::create_directory_symlink(fixture.root, fixture.root / "alias", error);
    if (error) {
        MESSAGE("skipped: no symbolic link here (" << error.message() << ")");
        return;
    }
    CHECK(Refusal(fixture, fixture.Request("notes.txt", "alias/settings.json", "game.text.notes", "text")) ==
          ErrorCode::ReplacesKeptFile);
}

TEST_CASE("AB-2: a file that cannot be read is ReadFailed") {
    const Fixture fixture("missing");
    CHECK(Refusal(fixture, fixture.Request("none.wav", "audio/none.wav", "game.audio.none", "sound")) == ErrorCode::ReadFailed);
}
