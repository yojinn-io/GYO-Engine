// The editor's project file (master's "A project reads back as saved..."): version 3 names the source and the output
// file; version 2 (a content root, a catalog, an id and a path) is read as version 3.
#include "TestSupport.hpp"

#include "audio_editor/ProjectFile.hpp"

#include <filesystem>
#include <optional>
#include <string>

using namespace audio_editor;
using namespace audio_editor_tests;

namespace {

AudioProject Shutter(const std::filesystem::path& root) {
    AudioProject project;
    project.request = {Utf8(root / "sources" / std::filesystem::path(u8"シャッター.wav")),
                       Utf8(root / "out" / "shutter.wav"),
                       {.trimStart = 12, .trimEnd = 3400, .gainDb = -4.7}};
    return project;
}

std::string Version2(const std::string& content, const std::string& path, const std::string& catalog) {
    return R"({
  "format": "gyo.audio_editor.project",
  "version": 2,
  "source": "in/raw.wav",
  "content": ")" + content + R"(",
  "catalog": )" + catalog + R"(,
  "id": "game.audio.shutter",
  "path": ")" + path + R"(",
  "trim_start": 12,
  "trim_end": null,
  "gain_db": -4.7
}
)";
}

} // namespace

TEST_CASE("A project reads back as saved, version 3") {
    const auto root = WorkDirectory("project");
    const AudioProject project = Shutter(root);
    const std::string path = Utf8(root / "projects" / "shutter.audio.json");
    REQUIRE(SaveProject(path, project).has_value());
    const auto loaded = LoadProject(path);
    REQUIRE(loaded.has_value());
    CHECK(loaded->version == kProjectVersion);
    CHECK(loaded->project == project);
    CHECK(ProjectText(loaded->project) == ReadText(root / "projects" / "shutter.audio.json"));
    CHECK(ProjectText(project).find("\"version\": 3") != std::string::npos);

    AudioProject untrimmed = project;
    untrimmed.request.outputPath.clear(); // no output chosen yet
    untrimmed.request.settings = {.gainDb = 0.1 + 0.2}; // a double that needs all its digits
    REQUIRE(SaveProject(path, untrimmed).has_value());
    const auto again = LoadProject(path);
    REQUIRE(again.has_value());
    CHECK(again->project == untrimmed);
    CHECK_FALSE(again->project.request.settings.trimEnd.has_value());
}

TEST_CASE("A version 2 project is read as version 3: the output is its content root joined with its path") {
    const auto parsed = ParseProject(Version2("/work/content", "audio/shutter.wav", "\"audio_catalog.json\""));
    REQUIRE(parsed.has_value());
    CHECK(parsed->version == 2);
    const ExportRequest& request = parsed->project.request;
    CHECK(request.sourcePath == "in/raw.wav");
    CHECK(request.outputPath == "/work/content/audio/shutter.wav");
    CHECK(request.settings.trimStart == 12);
    CHECK_FALSE(request.settings.trimEnd.has_value());
    CHECK(request.settings.gainDb == -4.7);
    // Saved, it is version 3.
    CHECK(ProjectText(parsed->project).find("\"version\": 3") != std::string::npos);

    // A catalog not named (null) reads the same; an empty content root or path is no output.
    const auto unnamed = ParseProject(Version2("/work/content", "audio/shutter.wav", "null"));
    REQUIRE(unnamed.has_value());
    CHECK(unnamed->project == parsed->project);
    for (const auto& [content, path] : {std::pair<std::string, std::string>{"", "audio/shutter.wav"}, {"/work/content", ""}}) {
        const auto empty = ParseProject(Version2(content, path, "null"));
        REQUIRE(empty.has_value());
        CHECK(empty->project.request.outputPath.empty());
    }
}

TEST_CASE("A project of another version or with other fields is refused") {
    const auto root = WorkDirectory("project-refused");
    const AudioProject project = Shutter(root);
    // Master's version 1 (asset_root, asset_catalog) and any later version are not read, whether the fields are
    // version 3's or version 2's: the version decides, not the fields.
    const std::string text = ProjectText(project);
    const std::string old = Version2("/c", "a.wav", "null");
    for (const auto& [fields, written] : {std::pair{&text, "\"version\": 3"}, std::pair{&old, "\"version\": 2"}}) {
        for (const char* version : {"\"version\": 1", "\"version\": 4"}) {
            CAPTURE(version);
            std::string other_text = *fields;
            const auto at = other_text.find(written);
            REQUIRE(at != std::string::npos);
            other_text.replace(at, 12, version);
            CAPTURE(other_text);
            const auto other = ParseProject(other_text);
            REQUIRE_FALSE(other.has_value());
            CHECK(other.error().code == ErrorCode::InvalidProject);
        }
    }

    for (const std::string& broken :
         {std::string("[]"), std::string("not json"), std::string(R"({"format": "gyo.audio_editor.project"})"),
          std::string(text).replace(text.find("\"gain_db\""), 9, "\"gain\""),
          std::string(text).replace(text.find("\"output\""), 8, "\"path\""),
          std::string(text).replace(text.find("\"version\": 3"), 12, "\"version\": 2"),
          std::string(old).replace(old.find("\"version\": 2"), 12, "\"version\": 3"),
          std::string(old).replace(old.find("null"), 4, "7")}) {
        CAPTURE(broken);
        const auto parsed = ParseProject(broken);
        REQUIRE_FALSE(parsed.has_value());
        CHECK(parsed.error().code == ErrorCode::InvalidProject);
    }
}
