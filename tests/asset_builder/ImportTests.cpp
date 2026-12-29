// import: a file copied into a content root and registered; a sound or a model checked as the game reads it. The
// refusals of master's export (tests/audio_editor/ExportTests.cpp before AssetBuilder took the registration over)
// that are about the content root are here.
#include "TestSupport.hpp"

#include "asset_builder/Import.hpp"

#include "engine/asset/Catalog.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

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

// --- The files a loader names by path, imported with the file (asset-builder-case-voxel-declaration 3.3) ---

namespace {

constexpr const char* kRegion = "regions/r_0_0_bbd760b6722afc04.json";

// The shipped biome map (one region) copied to the inbox.
void CopyBiome(const Fixture& fixture) {
    const fs::path from = fs::path(GYO_REPOSITORY_ASSETS) / "object_fps_pvp" / "maps" / "biome";
    WriteBytes(fixture.inbox / "biome" / "map.json", ReadBytes(from / "map.json"));
    WriteBytes(fixture.inbox / "biome" / kRegion, ReadBytes(from / kRegion));
}

ImportRequest BiomeRequest(const Fixture& fixture) {
    return fixture.Request("biome/map.json", "maps/biome/map.json", "game.map.biome", "voxel_map");
}

} // namespace

TEST_CASE("AB-refs: a voxel map comes with its regions, registered under ids made from their paths") {
    const Fixture fixture("refs-map");
    CopyBiome(fixture);
    const auto imported = ImportAsset(BiomeRequest(fixture));
    REQUIRE(imported.has_value());
    CHECK(imported->added);
    REQUIRE(imported->references.size() == 1);
    const ImportedReference& region = imported->references.front();
    CHECK(region.id == "game.map.biome.regions.r_0_0_bbd760b6722afc04");
    CHECK(region.type == "voxel_region");
    CHECK(region.path == std::string("maps/biome/") + kRegion);
    CHECK(region.copied);
    CHECK(region.added);
    CHECK(imported->unresolved.empty());
    CHECK(ReadBytes(fixture.root / "maps/biome" / kRegion) == ReadBytes(fixture.inbox / "biome" / kRegion));
    const Asset::Content content = fixture.Content();
    const Asset::CatalogEntry* entry = Entry(content, region.id);
    REQUIRE(entry != nullptr);
    CHECK(entry->type == "voxel_region");
    CHECK(entry->path == region.path);
    REQUIRE(Entry(content, "game.map.biome") != nullptr);
}

TEST_CASE("AB-refs: a baked surface comes with its tiles, and a file that is none is refused") {
    const Fixture fixture("refs-nav");
    const fs::path from = fs::path(GYO_REPOSITORY_ASSETS) / "object_fps_pvp" / "maps" / "pvp_arena" / "nav" / "medium";
    fs::create_directories(fixture.inbox);
    fs::copy(from, fixture.inbox / "medium", fs::copy_options::recursive);
    const ImportRequest request = fixture.Request("medium/nav.json", "maps/a/nav/medium/nav.json", "game.nav.a.medium", "nav_mesh");
    SUBCASE("as baked") {
        const auto imported = ImportAsset(request);
        REQUIRE(imported.has_value());
        CHECK(imported->unresolved.empty());
        REQUIRE(imported->references.size() == 1);
        CHECK_MESSAGE(imported->references.front().type == "nav_tile", "[ab-nav]");
        CHECK_MESSAGE(imported->references.front().path.starts_with("maps/a/nav/medium/tiles/"), "[ab-nav] " << imported->references.front().path);
        const Asset::CatalogEntry* entry = Entry(fixture.Content(), "game.nav.a.medium");
        REQUIRE(entry != nullptr);
    }
    SUBCASE("an index that is not one") {
        WriteText(fixture.inbox / "medium" / "nav.json", "{}\n");
        CHECK_MESSAGE(Refusal(fixture, request) == ErrorCode::InvalidImport, "[ab-nav]");
    }
    SUBCASE("a tile that is not one") {
        for (const auto& tile : fs::directory_iterator(fixture.inbox / "medium" / "tiles")) WriteText(tile.path(), "{}\n");
        CHECK_MESSAGE(Refusal(fixture, request) == ErrorCode::InvalidImport, "[ab-nav]");
    }
}

TEST_CASE("AB-refs: a region already registered at its path keeps its id, and the same bytes are not copied") {
    const Fixture fixture("refs-kept");
    CopyBiome(fixture);
    const std::string path = std::string("maps/biome/") + kRegion;
    WriteContent(fixture.root, {{"asset_catalog.json",
                                 Replaced(kCatalog, "  ]\n", ",\n    {\"id\": \"game.map.biome.r_0_0\", \"type\": \"voxel_region\", "
                                                             "\"path\": \"" + path + "\"}\n  ]\n")}});
    WriteBytes(fixture.root / path, ReadBytes(fixture.inbox / "biome" / kRegion));
    SUBCASE("the same bytes") {
        const auto imported = ImportAsset(BiomeRequest(fixture));
        REQUIRE(imported.has_value());
        REQUIRE(imported->references.size() == 1);
        CHECK(imported->references.front().id == "game.map.biome.r_0_0");
        CHECK_FALSE(imported->references.front().added);
        CHECK_FALSE(imported->references.front().copied);
        CHECK(Entry(fixture.Content(), "game.map.biome.regions.r_0_0_bbd760b6722afc04") == nullptr);
    }
    SUBCASE("not in the folder imported from: the content root's file is the one read") {
        fs::remove(fixture.inbox / "biome" / kRegion);
        const auto imported = ImportAsset(BiomeRequest(fixture));
        REQUIRE(imported.has_value());
        CHECK(imported->unresolved.empty());
        REQUIRE(imported->references.size() == 1);
        CHECK(imported->references.front().id == "game.map.biome.r_0_0");
        CHECK_FALSE(imported->references.front().copied);
    }
    SUBCASE("other bytes: that entry's file is not replaced") {
        WriteText(fixture.root / path, "{}\n");
        const auto before = Snapshot(fixture.root);
        const auto imported = ImportAsset(BiomeRequest(fixture));
        REQUIRE_FALSE(imported.has_value());
        CHECK(imported.error().code == ErrorCode::ReplacesKeptFile);
        CHECK(Snapshot(fixture.root) == before);
    }
}

TEST_CASE("AB-refs: a referenced path registered as another type, or a made id taken by another path, is refused") {
    const Fixture fixture("refs-refused");
    CopyBiome(fixture);
    SUBCASE("another type at the path") {
        WriteContent(fixture.root, {{"asset_catalog.json",
                                     Replaced(kCatalog, "  ]\n", std::string(",\n    {\"id\": \"game.text.r\", \"type\": \"text\", "
                                                                             "\"path\": \"maps/biome/") + kRegion + "\"}\n  ]\n")}});
    }
    SUBCASE("the made id at another path") {
        WriteContent(fixture.root, {{"asset_catalog.json",
                                     Replaced(kCatalog, "  ]\n", ",\n    {\"id\": \"game.map.biome.regions.r_0_0_bbd760b6722afc04\", "
                                                                 "\"type\": \"voxel_region\", \"path\": \"elsewhere.json\"}\n  ]\n")}});
    }
    const auto before = Snapshot(fixture.root);
    const auto imported = ImportAsset(BiomeRequest(fixture));
    REQUIRE_FALSE(imported.has_value());
    CHECK(imported.error().code == ErrorCode::InvalidRegistration);
    CHECK(Snapshot(fixture.root) == before);
}

TEST_CASE("AB-refs: a referenced file that is not there is reported, and the file is imported without it") {
    const Fixture fixture("refs-missing");
    CopyBiome(fixture);
    fs::remove(fixture.inbox / "biome" / kRegion);
    const auto imported = ImportAsset(BiomeRequest(fixture));
    REQUIRE(imported.has_value());
    CHECK(imported->references.empty());
    REQUIRE(imported->unresolved.size() == 1);
    CHECK(imported->unresolved.front().written == kRegion);
    CHECK(imported->unresolved.front().reason.starts_with("no file at "));
    CHECK(Entry(fixture.Content(), "game.map.biome") != nullptr);
}

TEST_CASE("AB-refs: a region its loader refuses refuses the import, and nothing is written") {
    const Fixture fixture("refs-bad-region");
    CopyBiome(fixture);
    WriteText(fixture.inbox / "biome" / kRegion, "{}\n");
    const auto before = Snapshot(fixture.root);
    const auto imported = ImportAsset(BiomeRequest(fixture));
    REQUIRE_FALSE(imported.has_value());
    CHECK(imported.error().code == ErrorCode::InvalidImport);
    CHECK(Snapshot(fixture.root) == before);
}

TEST_CASE("AB-refs: a model's textures come with it unless its settings turn them off") {
    const Fixture fixture("refs-model");
    WriteBytes(fixture.inbox / "textures" / "paint.png", std::vector<std::byte>{std::byte{1}, std::byte{2}});
    SUBCASE("textures on (the loader's default)") {
        const auto imported = ImportAsset(fixture.Request("bar.fbx", "models/bar.fbx", "game.model.bar", "model"));
        REQUIRE(imported.has_value());
        REQUIRE(imported->references.size() == 1);
        CHECK(imported->references.front().id == "game.model.bar.textures.paint");
        CHECK(imported->references.front().type == "image");
        CHECK(imported->references.front().path == "models/textures/paint.png");
        CHECK(fs::exists(fixture.root / "models/textures/paint.png"));
    }
    SUBCASE("textures off") {
        ImportRequest request = fixture.Request("bar.fbx", "models/bar.fbx", "game.model.bar", "model");
        request.settings = R"({"textures": false})";
        const auto imported = ImportAsset(request);
        REQUIRE(imported.has_value());
        CHECK(imported->references.empty());
        CHECK(imported->unresolved.empty());
        CHECK_FALSE(fs::exists(fixture.root / "models/textures/paint.png"));
    }
}

TEST_CASE("AB-refs: two referenced files that make the same id are refused, and nothing is written") {
    // The ids drop the last extension: regions/a.json and regions/a.bin both make game.map.two.regions.a.
    const Fixture fixture("refs-same-id");
    const fs::path from = GYO_ASSET_BUILDER_TWO_REGION_MAP;
    std::string map = ReadText(from / "map.json");
    map = Replaced(map, "regions/r_-1_0_96e1b233dc9068b6.json", "regions/a.json");
    map = Replaced(map, "regions/r_0_0_184a3a63ff437fba.json", "regions/a.bin");
    WriteText(fixture.inbox / "two" / "map.json", map);
    WriteBytes(fixture.inbox / "two" / "regions" / "a.json", ReadBytes(from / "regions/r_-1_0_96e1b233dc9068b6.json"));
    WriteBytes(fixture.inbox / "two" / "regions" / "a.bin", ReadBytes(from / "regions/r_0_0_184a3a63ff437fba.json"));
    const auto before = Snapshot(fixture.root);
    const auto imported =
        ImportAsset(fixture.Request("two/map.json", "maps/two/map.json", "game.map.two", "voxel_map"));
    REQUIRE_FALSE(imported.has_value());
    CHECK(imported.error().code == ErrorCode::InvalidRegistration);
    CHECK(imported.error().detail.find("game.map.two.regions.a") != std::string::npos);
    CHECK(Snapshot(fixture.root) == before);
}
