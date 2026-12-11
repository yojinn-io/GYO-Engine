// The editor's project file (master's "A project reads back as saved..." with version 2's fields: a content root and
// a catalog of its content.json instead of master's asset root and catalog file).
#include "TestSupport.hpp"

#include "audio_editor/ProjectFile.hpp"

#include <filesystem>
#include <optional>
#include <string>

using namespace audio_editor;
using namespace audio_editor_tests;

TEST_CASE("A project reads back as saved, and is refused inside the content root or with another version") {
    const auto root = WorkDirectory("project");
    AudioProject project;
    project.request = {Utf8(root / "sources" / std::filesystem::path(u8"シャッター.wav")), Utf8(root / "content"),
                       "game.audio.shutter", "audio/shutter.wav", std::string("audio_catalog.json"),
                       {.trimStart = 12, .trimEnd = 3400, .gainDb = -4.7}};
    const std::string path = Utf8(root / "projects" / "shutter.audio.json");
    REQUIRE(SaveProject(path, project).has_value());
    const auto loaded = LoadProject(path);
    REQUIRE(loaded.has_value());
    CHECK(*loaded == project);
    CHECK(ProjectText(*loaded) == ReadText(root / "projects" / "shutter.audio.json"));

    AudioProject untrimmed = project;
    untrimmed.request.catalog.reset();
    untrimmed.request.settings = {.gainDb = 0.1 + 0.2}; // a double that needs all its digits
    REQUIRE(SaveProject(path, untrimmed).has_value());
    const auto again = LoadProject(path);
    REQUIRE(again.has_value());
    CHECK(*again == untrimmed);
    CHECK_FALSE(again->request.settings.trimEnd.has_value());
    CHECK_FALSE(again->request.catalog.has_value());

    std::filesystem::create_directories(root / "content");
    const std::string inside = Utf8(root / "content" / "audio" / "shutter.audio.json");
    const auto refused = SaveProject(inside, project);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::InvalidProject);
    CHECK_FALSE(std::filesystem::exists(root / "content" / "audio"));

    // Master's version 1 (asset_root, asset_catalog) and any later version are not read.
    for (const char* version : {"\"version\": 1", "\"version\": 3"}) {
        CAPTURE(version);
        std::string text = ProjectText(project);
        const auto at = text.find("\"version\": 2");
        REQUIRE(at != std::string::npos);
        text.replace(at, 12, version);
        const auto other = ParseProject(text);
        REQUIRE_FALSE(other.has_value());
        CHECK(other.error().code == ErrorCode::InvalidProject);
    }

    const std::string text = ProjectText(project);
    for (const std::string& broken :
         {std::string("[]"), std::string("not json"), std::string(R"({"format": "gyo.audio_editor.project"})"),
          std::string(text).replace(text.find("\"gain_db\""), 9, "\"gain\""),
          std::string(text).replace(text.find("\"audio_catalog.json\""), 20, "7")}) {
        CAPTURE(broken);
        const auto parsed = ParseProject(broken);
        REQUIRE_FALSE(parsed.has_value());
        CHECK(parsed.error().code == ErrorCode::InvalidProject);
    }
}
