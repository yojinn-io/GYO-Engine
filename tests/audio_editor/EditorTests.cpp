// The editor's state behind its window: opening, what each file dialog asks for and does with its path, and whether
// something is unsaved (the dialogs' bookkeeping and the close prompt are imgui_tool_window's, tested in its own tests).
#include "TestSupport.hpp"

#include "audio_editor/Editor.hpp"
#include "audio_editor/Operations.hpp"

#include "engine/json/Writer.hpp"
#include "engine/shell/ObjectText.hpp"

#include "engine/window/Window.hpp"

#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <vector>

using namespace audio_editor;
using namespace audio_editor_tests;

namespace {

namespace Window = GYO::Engine::Window;

Editor Silent() { return Editor(PreviewPlayer(std::nullopt, nullptr)); }

const std::string kSource = Utf8(kReference / "mono_44100_pcm16.wav");

// What the window does with a dialog's answer: the purpose's operation, with the path.
void Choose(Editor& editor, const DialogPurpose purpose, const std::string& path) {
    const OperationTable table = MakeOperationTable();
    const auto arguments = GYO::Engine::Shell::ObjectText([&](GYO::Engine::Json::Writer& writer) {
        writer.Key("path");
        writer.String(path);
    });
    REQUIRE(arguments.has_value());
    REQUIRE(table.CallText(editor, OperationForDialog(purpose), *arguments).has_value());
}

// The project file's text with the number after key replaced (the editor writes what it keeps; a file edited by hand
// may say anything).
std::string WithNumber(std::string text, const std::string& key, const std::string& number) {
    const std::size_t at = text.find("\"" + key + "\"");
    REQUIRE(at != std::string::npos);
    const std::size_t begin = text.find_first_of("0123456789n", text.find(':', at));
    const std::size_t end = text.find_first_of(",}\n", begin);
    return text.replace(begin, end - begin, number);
}

} // namespace

TEST_CASE("Each dialog asks for its purpose's file, and the path chosen does what it was asked for") {
    Editor editor = Silent();
    const Window::ShowFileDialog source = editor.DialogFor(DialogPurpose::OpenSource);
    CHECK(source.kind == Window::FileDialogKind::OpenFile);
    REQUIRE(source.filters.size() == 1);
    CHECK(source.filters[0].extensions == std::vector<std::string>{"wav", "wave"});
    CHECK(editor.DialogFor(DialogPurpose::OpenProject).kind == Window::FileDialogKind::OpenFile);
    CHECK(editor.DialogFor(DialogPurpose::SaveProject).kind == Window::FileDialogKind::SaveFile);
    CHECK(editor.DialogFor(DialogPurpose::ContentRoot).kind == Window::FileDialogKind::OpenFolder);

    Choose(editor, DialogPurpose::OpenSource, kSource);
    REQUIRE(editor.Source().has_value());
    CHECK(editor.Project().request.sourcePath == kSource);
    // The next dialog starts where the last file was.
    CHECK(editor.DialogFor(DialogPurpose::OpenSource).defaultLocation == kSource);

    const auto root = WorkDirectory("editor_dialogs");
    const std::string project = Utf8(root / "a.audio.json");
    Choose(editor, DialogPurpose::SaveProject, project);
    CHECK(editor.ProjectPath() == project);
    CHECK(editor.DialogFor(DialogPurpose::SaveProject).defaultLocation == project);

    editor.DialogFailed("no portal");
    CHECK(editor.Status().find("no portal") != std::string::npos);
}

TEST_CASE("Unsaved follows the project: an untouched or saved one is not, a change is") {
    Editor editor = Silent();
    CHECK_FALSE(editor.Unsaved());
    static_cast<void>(editor.OpenSource(kSource, true));
    CHECK(editor.Unsaved());
    const auto root = WorkDirectory("editor_close");
    static_cast<void>(editor.SaveProjectTo(Utf8(root / "a.audio.json")));
    CHECK_FALSE(editor.Unsaved());
    editor.SetGain(-3.0);
    CHECK(editor.Unsaved());
}

TEST_CASE("The editor opens a project by its extension, keeps its settings and exports to the catalog named") {
    const auto root = WorkDirectory("editor_open");
    WriteContent(root / "content", {{"first.json", R"({"version": 1, "assets": []})"},
                                    {"audio_catalog.json", R"({"version": 1, "assets": []})"}});
    Editor editor = Silent();
    static_cast<void>(editor.OpenSource(kSource, true));
    const std::uint64_t frames = editor.Source()->Frames();
    static_cast<void>(editor.SetTrim(frames + 10, frames + 10));
    CHECK(editor.TrimEnd() == frames);
    CHECK(editor.TrimStart() == frames - 1);
    CHECK_FALSE(editor.Project().request.settings.trimEnd.has_value());
    static_cast<void>(editor.SetTrim(10, 200));
    CHECK(editor.Project().request.settings.trimEnd == std::optional<std::size_t>(200));
    editor.SetGain(99.0);
    CHECK(editor.Project().request.settings.gainDb == kMaxGainDb);
    editor.SetGain(-2.5);

    static_cast<void>(editor.SetContentRoot(Utf8(root / "content")));
    CHECK(editor.Catalogs() == std::vector<std::string>{"first.json", "audio_catalog.json"});
    editor.SetCatalog("audio_catalog.json");
    editor.SetId("game.audio.shot");
    editor.SetPath("audio/shot.wav");
    // The extension in any case is a project.
    static_cast<void>(editor.SaveProjectTo(Utf8(root / "shot.audio.JSON")));
    REQUIRE_FALSE(editor.Unsaved());

    Editor reopened = Silent();
    static_cast<void>(reopened.Open(Utf8(root / "shot.audio.JSON")));
    REQUIRE(reopened.Source().has_value());
    CHECK(reopened.Project() == editor.Project());
    CHECK_FALSE(reopened.Unsaved());
    CHECK(reopened.Catalogs() == editor.Catalogs());
    static_cast<void>(reopened.Export());
    CHECK(reopened.Status().rfind("Added game.audio.shot in audio_catalog.json", 0) == 0);
    CHECK(ReadText(root / "content" / "audio_catalog.json").find("game.audio.shot") != std::string::npos);
    CHECK(ReadText(root / "content" / "first.json") == R"({"version": 1, "assets": []})");
    CHECK(std::filesystem::exists(root / "content" / "audio" / "shot.wav"));

    Editor wav = Silent();
    static_cast<void>(wav.Open(kSource));
    CHECK(wav.Source().has_value());
}

TEST_CASE("A project whose trim does not fit its source opens as written and edits within the source") {
    const auto root = WorkDirectory("editor_trim_unfit");
    Editor editor = Silent();
    static_cast<void>(editor.OpenSource(kSource, true));
    const std::uint64_t frames = editor.Source()->Frames();
    static_cast<void>(editor.SetTrim(10, 200));
    static_cast<void>(editor.SaveProjectTo(Utf8(root / "a.audio.json")));
    const std::string written = ReadText(root / "a.audio.json");
    const std::string huge = std::to_string(std::numeric_limits<std::uint64_t>::max());

    struct Case {
        const char* name;
        std::string start;
        std::string end;
        std::uint64_t trimStart;
        std::uint64_t trimEnd;
    };
    for (const Case& c : {Case{"end 0", "10", "0", 0, 1}, Case{"end past the source", "10", huge, 10, frames},
                          Case{"start past the end", huge, "200", 199, 200}}) {
        CAPTURE(c.name);
        WriteText(root / "b.audio.json", WithNumber(WithNumber(written, "trim_start", c.start), "trim_end", c.end));
        Editor opened = Silent();
        static_cast<void>(opened.Open(Utf8(root / "b.audio.json")));
        REQUIRE(opened.Source().has_value());
        CHECK(opened.TrimEnd() == c.trimEnd);
        CHECK(opened.TrimStart() == c.trimStart);
        CHECK(opened.TrimStart() < opened.TrimEnd());
        CHECK(opened.TrimEnd() <= frames);
        CHECK_FALSE(opened.Unsaved());
    }
}

TEST_CASE("Opening a project tells what does not fit its content root and changes nothing") {
    const auto root = WorkDirectory("editor_open_catalog");
    WriteContent(root / "content", {{"first.json", R"({"version": 1, "assets": []})"}});
    Editor editor = Silent();
    static_cast<void>(editor.OpenSource(kSource, true));
    static_cast<void>(editor.SetContentRoot(Utf8(root / "content")));
    editor.SetCatalog("gone.json");
    static_cast<void>(editor.SaveProjectTo(Utf8(root / "a.audio.json")));

    Editor opened = Silent();
    static_cast<void>(opened.Open(Utf8(root / "a.audio.json")));
    REQUIRE(opened.Source().has_value());
    CHECK(opened.Project().request.catalog == std::optional<std::string>("gone.json"));
    CHECK_FALSE(opened.Unsaved());
    CHECK(opened.Status().find("lists no catalog gone.json") != std::string::npos);
    CHECK(opened.Status().find("Opened project") == 0);

    // Choosing the root again is an edit: the catalog it does not list is dropped.
    static_cast<void>(opened.SetContentRoot(Utf8(root / "content")));
    CHECK_FALSE(opened.Project().request.catalog.has_value());
    CHECK(opened.Unsaved());

    std::filesystem::remove_all(root / "content");
    Editor missing = Silent();
    static_cast<void>(missing.Open(Utf8(root / "a.audio.json")));
    REQUIRE(missing.Source().has_value());
    CHECK(missing.Status().find("The content root does not read") != std::string::npos);
    CHECK_FALSE(missing.Unsaved());
}

TEST_CASE("A path that is neither a WAV nor a project is refused; a new source forgets the last render") {
    CHECK(ClassifyPath("a.WAVE") == PathKind::Source);
    CHECK(ClassifyPath("a.wav") == PathKind::Source);
    CHECK(ClassifyPath("a.audio.Json") == PathKind::Project);
    CHECK(ClassifyPath("notes.txt") == PathKind::Unknown);
    CHECK(ClassifyPath("play") == PathKind::Unknown);

    Editor editor = Silent();
    static_cast<void>(editor.Open("notes.txt"));
    CHECK_FALSE(editor.Source().has_value());
    CHECK(editor.Project().request.sourcePath.empty());
    CHECK(editor.Status().find("notes.txt") != std::string::npos);

    static_cast<void>(editor.OpenSource(kSource, true));
    editor.Play(GYO::Engine::Time::TimePoint{});
    CHECK(editor.LastSaturated().has_value());
    static_cast<void>(editor.OpenSource(kSource, true));
    CHECK_FALSE(editor.LastSaturated().has_value());
    CHECK(editor.PlayedFrames() == 0);
}
