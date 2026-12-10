// The editor's state behind its window: opening, the file dialogs it waits for (only the latest one's answer counts)
// and asking before a window with unsaved changes closes (tools-port declaration section 4.2, point 8: written here,
// moved to a shared plugin by T2).
#include "TestSupport.hpp"

#include "audio_editor/Editor.hpp"

#include "engine/window/Window.hpp"

#include <filesystem>
#include <optional>
#include <string>

using namespace audio_editor;
using namespace audio_editor_tests;

namespace {

namespace Window = GYO::Engine::Window;

Editor Silent() { return Editor(PreviewPlayer(std::nullopt, nullptr)); }

Window::FileDialogResult Answer(const std::uint64_t tag, const Window::FileDialogOutcome outcome,
                                const std::string& path = {}) {
    Window::FileDialogResult result;
    result.tag = tag;
    result.outcome = outcome;
    result.path = path;
    return result;
}

const std::string kSource = Utf8(kReference / "mono_44100_pcm16.wav");

} // namespace

TEST_CASE("Only the latest dialog's answer counts; a failure keeps waiting, stop waiting drops what still comes") {
    Editor editor = Silent();
    const Window::ShowFileDialog first = editor.Ask(DialogPurpose::OpenSource);
    CHECK(first.kind == Window::FileDialogKind::OpenFile);
    REQUIRE(first.filters.size() == 1);
    CHECK(first.filters[0].extensions == std::vector<std::string>{"wav", "wave"});
    const Window::ShowFileDialog second = editor.Ask(DialogPurpose::OpenSource);
    CHECK(second.tag != first.tag);

    editor.Answer(Answer(first.tag, Window::FileDialogOutcome::Chosen, kSource));
    CHECK_FALSE(editor.Source().has_value());
    CHECK(editor.Waiting());

    editor.Answer(Answer(second.tag, Window::FileDialogOutcome::Failed));
    CHECK(editor.Waiting());
    editor.Answer(Answer(second.tag, Window::FileDialogOutcome::Chosen, kSource));
    CHECK_FALSE(editor.Waiting());
    REQUIRE(editor.Source().has_value());
    CHECK(editor.Project().request.sourcePath == kSource);

    const Window::ShowFileDialog folder = editor.Ask(DialogPurpose::ContentRoot);
    CHECK(folder.kind == Window::FileDialogKind::OpenFolder);
    editor.StopWaiting();
    editor.Answer(Answer(folder.tag, Window::FileDialogOutcome::Chosen, "/nowhere"));
    CHECK(editor.Project().request.contentRoot.empty());

    const Window::ShowFileDialog cancelled = editor.Ask(DialogPurpose::SaveProject);
    CHECK(cancelled.kind == Window::FileDialogKind::SaveFile);
    editor.Answer(Answer(cancelled.tag, Window::FileDialogOutcome::Cancelled));
    CHECK_FALSE(editor.Waiting());
    CHECK(editor.ProjectPath().empty());
}

TEST_CASE("A window with unsaved changes asks before it closes; a saved or untouched one closes") {
    Editor editor = Silent();
    CHECK(editor.RequestClose());

    editor.OpenSource(kSource, true);
    REQUIRE(editor.Unsaved());
    CHECK_FALSE(editor.RequestClose());
    CHECK(editor.ClosePending());
    CHECK_FALSE(editor.AnswerClose(false));
    CHECK_FALSE(editor.ClosePending());
    CHECK_FALSE(editor.RequestClose());
    CHECK(editor.AnswerClose(true));

    const auto root = WorkDirectory("editor_close");
    editor.SaveProjectTo(Utf8(root / "a.audio.json"));
    CHECK_FALSE(editor.Unsaved());
    CHECK(editor.RequestClose());
    editor.SetGain(-3.0);
    CHECK(editor.Unsaved());
    CHECK_FALSE(editor.RequestClose());
}

TEST_CASE("The editor opens a project by its extension, keeps its settings and exports to the catalog named") {
    const auto root = WorkDirectory("editor_open");
    WriteContent(root / "content", {{"first.json", R"({"version": 1, "assets": []})"},
                                    {"audio_catalog.json", R"({"version": 1, "assets": []})"}});
    Editor editor = Silent();
    editor.OpenSource(kSource, true);
    const std::uint64_t frames = editor.Source()->Frames();
    editor.SetTrim(frames + 10, frames + 10);
    CHECK(editor.TrimEnd() == frames);
    CHECK(editor.TrimStart() == frames - 1);
    CHECK_FALSE(editor.Project().request.settings.trimEnd.has_value());
    editor.SetTrim(10, 200);
    CHECK(editor.Project().request.settings.trimEnd == std::optional<std::size_t>(200));
    editor.SetGain(99.0);
    CHECK(editor.Project().request.settings.gainDb == kMaxGainDb);
    editor.SetGain(-2.5);

    editor.SetContentRoot(Utf8(root / "content"));
    CHECK(editor.Catalogs() == std::vector<std::string>{"first.json", "audio_catalog.json"});
    editor.Project().request.catalog = "audio_catalog.json";
    editor.Project().request.id = "game.audio.shot";
    editor.Project().request.path = "audio/shot.wav";
    // The extension in any case is a project.
    editor.SaveProjectTo(Utf8(root / "shot.audio.JSON"));
    REQUIRE_FALSE(editor.Unsaved());

    Editor reopened = Silent();
    reopened.Open(Utf8(root / "shot.audio.JSON"));
    REQUIRE(reopened.Source().has_value());
    CHECK(reopened.Project() == editor.Project());
    CHECK_FALSE(reopened.Unsaved());
    CHECK(reopened.Catalogs() == editor.Catalogs());
    reopened.Export();
    CHECK(reopened.Status().rfind("Added game.audio.shot in audio_catalog.json", 0) == 0);
    CHECK(ReadText(root / "content" / "audio_catalog.json").find("game.audio.shot") != std::string::npos);
    CHECK(ReadText(root / "content" / "first.json") == R"({"version": 1, "assets": []})");
    CHECK(std::filesystem::exists(root / "content" / "audio" / "shot.wav"));

    Editor wav = Silent();
    wav.Open(kSource);
    CHECK(wav.Source().has_value());
}
