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
#include <utility>
#include <vector>

using namespace audio_editor;
using namespace audio_editor_tests;

namespace {

namespace Window = GYO::Engine::Window;

Editor Silent() { return Editor(audio_preview::PreviewPlayer(std::nullopt, nullptr)); }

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
    const Window::ShowFileDialog output = editor.DialogFor(DialogPurpose::Output);
    CHECK(output.kind == Window::FileDialogKind::SaveFile);
    REQUIRE(output.filters.size() == 1);
    CHECK(output.filters[0].extensions == std::vector<std::string>{"wav"});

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

    // The output chosen is the project's, and the clip is written there.
    const std::string clip = Utf8(root / "shot.wav");
    Choose(editor, DialogPurpose::Output, clip);
    CHECK(editor.Project().request.outputPath == clip);
    CHECK(std::filesystem::exists(root / "shot.wav"));
    CHECK(editor.DialogFor(DialogPurpose::Output).defaultLocation == clip);
}

TEST_CASE("Unsaved follows the project: an untouched or saved one is not, a change is") {
    Editor editor = Silent();
    CHECK_FALSE(editor.Unsaved());
    static_cast<void>(editor.OpenSource(kSource, true));
    CHECK(editor.Unsaved());
    const auto root = WorkDirectory("editor_close");
    static_cast<void>(editor.SaveProjectTo(Utf8(root / "a.audio.json")));
    CHECK_FALSE(editor.Unsaved());
    REQUIRE(editor.SetGain(-3.0).has_value());
    CHECK(editor.Unsaved());
    static_cast<void>(editor.SaveProjectTo(Utf8(root / "a.audio.json")));
    editor.SetOutput(Utf8(root / "a.wav"));
    CHECK(editor.Unsaved());
}

TEST_CASE("The editor opens a project by its extension, keeps its settings and exports to its output") {
    const auto root = WorkDirectory("editor_open");
    Editor editor = Silent();
    REQUIRE(editor.OpenSource(kSource, true).has_value());
    const std::uint64_t frames = editor.Source()->Frames();
    REQUIRE(editor.SetTrim(0, frames).has_value());
    CHECK_FALSE(editor.Project().request.settings.trimEnd.has_value()); // the whole source follows the source
    REQUIRE(editor.SetTrim(10, 200).has_value());
    CHECK(editor.Project().request.settings.trimEnd == std::optional<std::size_t>(200));
    REQUIRE(editor.SetGain(-2.5).has_value());
    editor.SetOutput(Utf8(root / "out" / "shot.wav"));
    std::filesystem::create_directories(root / "out");
    // The extension in any case is a project.
    REQUIRE(editor.SaveProjectTo(Utf8(root / "shot.audio.JSON")).has_value());
    REQUIRE_FALSE(editor.Unsaved());

    Editor reopened = Silent();
    const auto opened = reopened.Open(Utf8(root / "shot.audio.JSON"));
    REQUIRE(opened.has_value());
    CHECK(opened->rfind("Opened project", 0) == 0);
    REQUIRE(reopened.Source().has_value());
    CHECK(reopened.Project() == editor.Project());
    CHECK_FALSE(reopened.Unsaved());
    const auto exported = reopened.Export();
    REQUIRE(exported.has_value());
    CHECK(exported->frames == 206); // floor(190 * 48000 / 44100)
    CHECK(std::filesystem::exists(root / "out" / "shot.wav"));

    Editor wav = Silent();
    REQUIRE(wav.Open(kSource).has_value());
    CHECK(wav.Source().has_value());
}

TEST_CASE("A trim or a gain out of range is refused and changes nothing") {
    Editor editor = Silent();
    CHECK(editor.SetTrim(0, 1).error().code == ErrorCode::InvalidSettings); // no source
    REQUIRE(editor.OpenSource(kSource, true).has_value());
    const std::uint64_t frames = editor.Source()->Frames();
    REQUIRE(editor.SetTrim(10, 200).has_value());
    REQUIRE(editor.SetGain(-2.5).has_value());
    const AudioProject before = editor.Project();
    for (const auto& [start, end] : {std::pair<std::uint64_t, std::uint64_t>{0, 0}, {0, frames + 1}, {200, 200},
                                     {201, 200}, {frames + 10, frames + 10}}) {
        CAPTURE(start);
        CAPTURE(end);
        const auto refused = editor.SetTrim(start, end);
        REQUIRE_FALSE(refused.has_value());
        CHECK(refused.error().code == ErrorCode::InvalidSettings);
    }
    for (const double gain : {kMaxGainDb + 0.01, kMinGainDb - 0.01, 99.0, std::numeric_limits<double>::quiet_NaN()}) {
        CAPTURE(gain);
        const auto refused = editor.SetGain(gain);
        REQUIRE_FALSE(refused.has_value());
        CHECK(refused.error().code == ErrorCode::InvalidSettings);
    }
    CHECK(editor.Project() == before);
    REQUIRE(editor.SetTrim(frames - 1, frames).has_value());
    REQUIRE(editor.SetGain(kMaxGainDb).has_value());
    REQUIRE(editor.SetGain(kMinGainDb).has_value());
}

TEST_CASE("A project whose trim does not fit its source opens as written and edits within the source") {
    const auto root = WorkDirectory("editor_trim_unfit");
    Editor editor = Silent();
    REQUIRE(editor.OpenSource(kSource, true).has_value());
    const std::uint64_t frames = editor.Source()->Frames();
    REQUIRE(editor.SetTrim(10, 200).has_value());
    REQUIRE(editor.SaveProjectTo(Utf8(root / "a.audio.json")).has_value());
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

TEST_CASE("A version 2 project opens as version 3: its clip goes where version 2 put it, and it is unsaved") {
    const auto root = WorkDirectory("editor_open_v2");
    const std::string text = std::string(R"({
  "format": "gyo.audio_editor.project",
  "version": 2,
  "source": )") + "\"" + kSource + "\"" + R"(,
  "content": ")" + Utf8(root / "content") + R"(",
  "catalog": "audio_catalog.json",
  "id": "game.audio.shot",
  "path": "audio/shot.wav",
  "trim_start": 10,
  "trim_end": 200,
  "gain_db": -2.5
}
)";
    WriteText(root / "old.audio.json", text);
    Editor editor = Silent();
    const auto opened = editor.Open(Utf8(root / "old.audio.json"));
    REQUIRE(opened.has_value());
    REQUIRE(editor.Source().has_value());
    CHECK(editor.Project().request.outputPath == Utf8(root / "content") + "/audio/shot.wav");
    CHECK(editor.Project().request.settings.trimStart == 10);
    CHECK(opened->find("A version 2 project") != std::string::npos);
    CHECK(opened->find(Utf8(root / "content") + "/audio/shot.wav") != std::string::npos);
    CHECK(editor.Unsaved());
    CHECK(ReadText(root / "old.audio.json") == text); // opening changes no file
    REQUIRE(editor.SaveProjectTo(Utf8(root / "old.audio.json")).has_value());
    CHECK_FALSE(editor.Unsaved());
    CHECK(ReadText(root / "old.audio.json").find("\"version\": 3") != std::string::npos);
}

TEST_CASE("A project whose source does not open is opened, and the message says why") {
    const auto root = WorkDirectory("editor_open_missing");
    Editor editor = Silent();
    REQUIRE(editor.OpenSource(kSource, true).has_value());
    std::filesystem::copy_file(kReference / "mono_44100_pcm16.wav", root / "gone.wav");
    REQUIRE(editor.OpenSource(Utf8(root / "gone.wav"), true).has_value());
    REQUIRE(editor.SaveProjectTo(Utf8(root / "a.audio.json")).has_value());
    std::filesystem::remove(root / "gone.wav");

    Editor opened = Silent();
    const auto message = opened.Open(Utf8(root / "a.audio.json"));
    REQUIRE(message.has_value());
    CHECK_FALSE(opened.Source().has_value());
    CHECK(opened.Project().request.sourcePath == Utf8(root / "gone.wav"));
    CHECK(message->find("Cannot open the source") != std::string::npos);
    CHECK_FALSE(opened.Unsaved());
}

TEST_CASE("A path that is neither a WAV nor a project is refused; a new source forgets the last render") {
    CHECK(ClassifyPath("a.WAVE") == PathKind::Source);
    CHECK(ClassifyPath("a.wav") == PathKind::Source);
    CHECK(ClassifyPath("a.audio.Json") == PathKind::Project);
    CHECK(ClassifyPath("notes.txt") == PathKind::Unknown);
    CHECK(ClassifyPath("play") == PathKind::Unknown);

    Editor editor = Silent();
    const auto refused = editor.Open("notes.txt");
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == ErrorCode::UnknownFileKind);
    CHECK(refused.error().detail == "notes.txt");
    CHECK_FALSE(editor.Source().has_value());
    CHECK(editor.Project().request.sourcePath.empty());

    REQUIRE(editor.OpenSource(kSource, true).has_value());
    REQUIRE(editor.Play(GYO::Engine::Time::TimePoint{}).has_value());
    CHECK(editor.LastSaturated().has_value());
    static_cast<void>(editor.OpenSource(kSource, true));
    CHECK_FALSE(editor.LastSaturated().has_value());
    CHECK(editor.PlayedFrames() == 0);
}
