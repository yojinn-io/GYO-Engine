// Editing with undo, and the Viewer's files: what a save writes, what it refuses, and what an open keeps.
#include "TestSupport.hpp"

#include "model_viewer/EventHistory.hpp"
#include "model_viewer/Viewer.hpp"

#include <filesystem>
#include <limits>
#include <utility>
#include <optional>
#include <string>

using namespace model_viewer;
using namespace model_viewer_tests;

namespace {

constexpr const char* kModel = "/assets/a.fbx";

Viewer MakeViewer() { return Viewer(PreviewSounds(std::nullopt)); }

// A folder with the triangle at models/t.fbx; the Viewer shows it with its clip "Take".
struct Folder final {
    std::filesystem::path root;
    std::string model;
};

Folder WithTriangle(const std::string& name) {
    Folder folder{.root = WorkDirectory(name), .model = {}};
    std::filesystem::create_directories(folder.root / "models");
    std::filesystem::copy_file(kTriangle, folder.root / "models" / "t.fbx");
    folder.model = Utf8(folder.root / "models" / "t.fbx");
    return folder;
}

} // namespace

TEST_CASE("Events stay in order of their seconds; equal seconds keep the order they were added") {
    EventHistory history;
    CHECK(history.AddEvent(kModel, "Take", {.seconds = 0.5, .name = "b"}) == 0);
    CHECK(history.AddEvent(kModel, "Take", {.seconds = 0.25, .name = "a"}) == 0);
    CHECK(history.AddEvent(kModel, "Take", {.seconds = 0.5, .name = "c"}) == 2);
    const auto& events = history.Events().clips.at(0).events;
    CHECK(events[0].name == "a");
    CHECK(events[1].name == "b");
    CHECK(events[2].name == "c");
    CHECK(history.MoveEvent(kModel, "Take", 0, 0.75) == 2);
    CHECK(history.Events().clips.at(0).events[2].name == "a");
}

TEST_CASE("Undo gives the events back exactly; the same time or name is not a step") {
    EventHistory history;
    history.AddEvent(kModel, "Take", {.seconds = 0.5, .name = "a"});
    history.AddEvent(kModel, "Take", {.seconds = 0.5, .name = "b"});
    const ModelEvents before = history.Events();
    // Moving to its own time would put the event behind the others at that time: no step, no change.
    CHECK(history.MoveEvent(kModel, "Take", 0, 0.5) == 0);
    history.RenameEvent(kModel, "Take", 0, "a");
    CHECK(history.Events() == before);
    history.RenameEvent(kModel, "Take", 1, "renamed");
    REQUIRE(history.Undo());
    CHECK(history.Events() == before);
    REQUIRE(history.Redo());
    CHECK(history.Events().clips[0].events[1].name == "renamed");
    REQUIRE(history.Undo());
    REQUIRE(history.Undo());
    REQUIRE(history.Undo());
    CHECK(history.Events().clips.empty());
    CHECK_FALSE(history.Undo());
}

TEST_CASE("A clip that loses its last event goes; a sound is set, replaced and removed") {
    EventHistory history;
    history.AddEvent(kModel, "Take", {.seconds = 0.5, .name = "a"});
    history.RemoveEvent(kModel, "Take", 0);
    CHECK(history.Events().clips.empty());
    history.SetSound("a", {.sound = "/assets/a.wav", .gain = 0.5});
    history.SetSound("a", {.sound = "/assets/b.wav", .gain = 0.5});
    REQUIRE(history.Events().sounds.size() == 1);
    CHECK(history.Events().sounds[0].sound.sound == "/assets/b.wav");
    history.RemoveSound("a");
    CHECK(history.Events().sounds.empty());
}

TEST_CASE("Unsaved follows the state last saved through undo and redo") {
    EventHistory history(ModelEvents{}, true);
    CHECK_FALSE(history.Unsaved());
    history.AddEvent(kModel, "Take", {.seconds = 0.5, .name = "a"});
    CHECK(history.Unsaved());
    history.MarkSaved();
    history.Undo();
    CHECK(history.Unsaved());
    history.Redo();
    CHECK_FALSE(history.Unsaved());
    history.Undo();
    history.AddEvent(kModel, "Take", {.seconds = 0.25, .name = "b"}); // the saved state is no longer reachable
    CHECK(history.Unsaved());
    history.Undo();
    CHECK(history.Unsaved());

    // Events that no file holds are unsaved in every state, the first one too.
    EventHistory recovered(ModelEvents{}, false);
    CHECK(recovered.Unsaved());
    // A viewer's empty document has nothing to lose.
    CHECK_FALSE(Viewer(PreviewSounds(std::nullopt)).Unsaved());
}

TEST_CASE("A dragged marker stays within the clip") {
    CHECK(DragSeconds(-1.0, 2.0) == 0.0);
    CHECK(DragSeconds(3.0, 2.0) == 2.0);
    CHECK(DragSeconds(1.5, 2.0) == 1.5);
}

TEST_CASE("A saved document names its files relative to itself and opens again the same") {
    const Folder folder = WithTriangle("save");
    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenModel(folder.model));
    REQUIRE(viewer.Clip());
    CHECK(viewer.Clip()->name == "Take");
    REQUIRE(viewer.AddEvent("step", 0.05));
    const std::string path = Utf8(folder.root / "events" / "t.model_events.json");
    REQUIRE(viewer.SaveDocumentAs(path));
    CHECK_FALSE(viewer.Unsaved());
    const std::string text = ReadText(path);
    CHECK(text.find("\"model\": \"../models/t.fbx\"") != std::string::npos);
    // Nothing but the document was written.
    std::size_t files = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder.root)) files += entry.is_regular_file();
    CHECK(files == 2);

    Viewer again = MakeViewer();
    REQUIRE(again.OpenDocument(path));
    CHECK(again.Events() == viewer.Events());
    CHECK(again.ModelPath() == folder.model);
    REQUIRE(again.ShownEvents());
    CHECK(again.ShownEvents()->events.at(0).name == "step");
}

TEST_CASE("A document moved with its files still opens") {
    const Folder folder = WithTriangle("move");
    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenModel(folder.model));
    REQUIRE(viewer.AddEvent("step", 0.05));
    REQUIRE(viewer.SaveDocumentAs(Utf8(folder.root / "t.model_events.json")));
    const auto moved = WorkDirectory("moved") / "inside";
    std::filesystem::create_directories(moved.parent_path());
    std::filesystem::rename(folder.root, moved);
    Viewer again = MakeViewer();
    REQUIRE(again.OpenDocument(Utf8(moved / "t.model_events.json")));
    CHECK(again.Model() != nullptr);
    CHECK(again.MissingFiles().empty());
}

// A document whose clip of models/t.fbx has its one event at seconds.
std::string OneEvent(const std::string& clip, const double seconds) {
    return "{\n  \"schema\": \"gyo.model_events\",\n  \"version\": 1,\n  \"clips\": [\n    {\n"
           "      \"model\": \"models/t.fbx\",\n      \"clip\": \"" + clip + "\",\n      \"events\": [\n"
           "        {\n          \"seconds\": " + std::to_string(seconds) + ",\n          \"event\": \"e\"\n        }\n"
           "      ]\n    }\n  ],\n  \"sounds\": {}\n}\n";
}

TEST_CASE("A document that does not fit its model opens with the problem told; its save is refused, nothing written") {
    const Folder folder = WithTriangle("refuse");
    WriteText(folder.root / "late.model_events.json", OneEvent("Take", 0.5)); // the clip is 2/30 s
    WriteText(folder.root / "other.model_events.json", OneEvent("Walk", 0.0)); // the model has no such clip
    for (const auto& [name, where] : {std::pair{"late", "clips[0].events[0].seconds"}, std::pair{"other", "clips[0].clip"}}) {
        CAPTURE(name);
        Viewer viewer = MakeViewer();
        REQUIRE(viewer.OpenDocument(Utf8(folder.root / (std::string(name) + ".model_events.json"))));
        REQUIRE(viewer.Problems().size() == 1);
        CHECK(viewer.Problems()[0].find(where) != std::string::npos);
        CHECK(viewer.Clip() != nullptr); // the model's first clip is shown: the author can put it right
        const std::string path = Utf8(folder.root / "saved.model_events.json");
        auto saved = viewer.SaveDocumentAs(path);
        REQUIRE_FALSE(saved);
        CHECK(saved.error().code == ErrorCode::InvalidDocument);
        CHECK(saved.error().detail == where);
        CHECK_FALSE(std::filesystem::exists(path));
    }
}

TEST_CASE("An edit is refused when the document could not hold it: an empty name, a time outside the clip") {
    const Folder folder = WithTriangle("edit_refused");
    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenModel(folder.model));
    // Where the refusal points (the error's detail), or the test stops when it was not refused.
    const auto refusedAt = [](Result<std::size_t> added) {
        REQUIRE_FALSE(added);
        CHECK(added.error().code == ErrorCode::InvalidDocument);
        return added.error().detail;
    };
    CHECK(refusedAt(viewer.AddEvent("", 0.0)) == "event.event");
    CHECK(refusedAt(viewer.AddEvent("e", -0.5)) == "event.seconds");
    CHECK(refusedAt(viewer.AddEvent("e", std::numeric_limits<double>::quiet_NaN())) == "event.seconds");
    CHECK(refusedAt(viewer.AddEvent("late", 0.5)) == "event.seconds"); // the clip is 2/30 s
    CHECK_FALSE(viewer.CanUndo());
    REQUIRE(viewer.AddEvent("e", 0.05));
    CHECK_FALSE(viewer.MoveEvent(0, 0.5));
    CHECK_FALSE(viewer.RenameEvent(0, ""));
    REQUIRE(viewer.ShownEvents());
    CHECK(viewer.ShownEvents()->events.at(0).name == "e");
    CHECK(viewer.ShownEvents()->events.at(0).seconds == 0.05);
}

TEST_CASE("A model opened alone shows its first clip, ready to play") {
    const Folder folder = WithTriangle("alone");
    Viewer viewer = MakeViewer();
    viewer.SetLoop(false);
    viewer.SetSpeed(0.5);
    REQUIRE(viewer.OpenModel(folder.model));
    REQUIRE(viewer.Clip());
    CHECK(viewer.Clock().durationSeconds == viewer.Clip()->duration);
    CHECK_FALSE(viewer.Clock().loop);  // the author's choices stay
    CHECK(viewer.Clock().speed == 0.5);
    viewer.Play();
    viewer.Update(GYO::Engine::Time::MonotonicClock::now(), 0.02);
    CHECK(viewer.Clock().seconds > 0.0);
}

TEST_CASE("One file is one path however it is named") {
    const Folder folder = WithTriangle("one_path");
    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenModel(folder.model));
    REQUIRE(viewer.AddEvent("step", 0.05));
    const std::string path = Utf8(folder.root / "t.model_events.json");
    REQUIRE(viewer.SaveDocumentAs(path));
    // The same model again, by a path with "." and "..": the clip's events are still the ones shown.
    REQUIRE(viewer.OpenModel(Utf8(folder.root / "models" / "." / ".." / "models" / "t.fbx")));
    CHECK(viewer.ModelPath() == folder.model);
    REQUIRE(viewer.ShownEvents());
    REQUIRE(viewer.AddEvent("again", 0.06));
    CHECK(viewer.Events().clips.size() == 1);
    CHECK(viewer.SaveDocument());
}

TEST_CASE("A model that did not load is read again once it is put right") {
    const Folder folder = WithTriangle("put_right");
    const auto bad = folder.root / "models" / "later.fbx";
    WriteText(bad, "not an fbx");
    Viewer viewer = MakeViewer();
    REQUIRE_FALSE(viewer.OpenModel(Utf8(bad)));
    std::filesystem::copy_file(kTriangle, bad, std::filesystem::copy_options::overwrite_existing);
    REQUIRE(viewer.OpenModel(Utf8(bad)));
    CHECK(viewer.Clip() != nullptr);
    // Opened again, it is read again: a file broken since does not open from what was read before.
    WriteText(bad, "not an fbx");
    CHECK_FALSE(viewer.OpenModel(Utf8(bad)));
}

TEST_CASE("A document's name ends in .model_events.json") {
    const Folder folder = WithTriangle("suffix");
    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenModel(folder.model));
    REQUIRE(viewer.AddEvent("step", 0.05));
    auto saved = viewer.SaveDocumentAs(Utf8(folder.root / "t.json"));
    REQUIRE_FALSE(saved);
    CHECK(saved.error().code == ErrorCode::InvalidDocument);
    CHECK_FALSE(std::filesystem::exists(folder.root / "t.json"));
}

TEST_CASE("A model that is not there does not stop a save; the file is told as missing") {
    const auto root = WorkDirectory("missing");
    const std::string text = "{\n  \"schema\": \"gyo.model_events\",\n  \"version\": 1,\n  \"clips\": [\n    {\n"
                             "      \"model\": \"models/none.fbx\",\n      \"clip\": \"Take\",\n      \"events\": [\n"
                             "        {\n          \"seconds\": 9.0,\n          \"event\": \"e\"\n        }\n      ]\n"
                             "    }\n  ],\n  \"sounds\": {}\n}\n";
    WriteText(root / "a.model_events.json", text);
    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenDocument(Utf8(root / "a.model_events.json")));
    REQUIRE(viewer.MissingFiles().size() == 1);
    CHECK(viewer.MissingFiles()[0] == Utf8(root / "models" / "none.fbx"));
    CHECK(viewer.Model() == nullptr);
    REQUIRE(viewer.SaveDocumentAs(Utf8(root / "b.model_events.json")));
    CHECK(ReadText(root / "b.model_events.json") == text);
}

TEST_CASE("A file changed by someone else is not saved over") {
    const Folder folder = WithTriangle("stale");
    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenModel(folder.model));
    REQUIRE(viewer.AddEvent("step", 0.05));
    const auto path = folder.root / "t.model_events.json";
    REQUIRE(viewer.SaveDocumentAs(Utf8(path)));
    WriteText(path, ReadText(path) + " ");
    REQUIRE(viewer.RenameEvent(0, "other"));
    auto saved = viewer.SaveDocument();
    REQUIRE_FALSE(saved);
    CHECK(saved.error().code == ErrorCode::ChangedOnDisk);
    CHECK(ReadText(path).ends_with("}\n "));
}

TEST_CASE("A document with a broken reference opens and keeps it until the file is chosen again") {
    const Folder folder = WithTriangle("broken");
    const auto path = folder.root / "t.model_events.json";
    {
        Viewer viewer = MakeViewer();
        REQUIRE(viewer.OpenModel(folder.model));
        REQUIRE(viewer.AddEvent("step", 0.05));
        REQUIRE(viewer.SetSound("step", {.sound = Utf8(folder.root / "e.wav"), .gain = 1.0}));
        REQUIRE(viewer.SaveDocumentAs(Utf8(path)));
    }
    std::string text = ReadText(path);
    const std::string written = "\"sound\": \"e.wav\"";
    REQUIRE(text.find(written) != std::string::npos);
    text.replace(text.find(written), written.size(), "\"sound\": \"C:/e.wav\""); // absolute on every platform
    WriteText(path, text);

    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenDocument(Utf8(path)));
    REQUIRE(viewer.BrokenReferences().size() == 1);
    CHECK(viewer.BrokenReferences()[0].where == "sounds.step.sound");
    CHECK(viewer.BrokenReferences()[0].reference == "C:/e.wav");
    CHECK(viewer.MissingFiles().empty()); // a broken reference is not looked for
    CHECK(viewer.ModelPath() == folder.model);
    // Saved, it is written back as it was.
    REQUIRE(viewer.SaveDocument());
    CHECK(ReadText(path) == text);
    // Chosen again, it is a host path like the others.
    REQUIRE(viewer.SetSound("step", {.sound = Utf8(folder.root / "e.wav"), .gain = 1.0}));
    CHECK(viewer.BrokenReferences().empty());
    REQUIRE(viewer.SaveDocument());
    CHECK(ReadText(path).find(written) != std::string::npos);
}

TEST_CASE("A broken reference chosen again as the same file is no longer broken") {
    const Folder folder = WithTriangle("broken_again");
    const auto path = folder.root / "t.model_events.json";
    const std::string sound = Utf8(folder.root / "e.wav");
    {
        Viewer viewer = MakeViewer();
        REQUIRE(viewer.OpenModel(folder.model));
        REQUIRE(viewer.AddEvent("step", 0.05));
        REQUIRE(viewer.SetSound("step", {.sound = sound, .gain = 1.0}));
        REQUIRE(viewer.SaveDocumentAs(Utf8(path)));
    }
    std::string text = ReadText(path);
    const std::string written = "\"sound\": \"e.wav\"";
    text.replace(text.find(written), written.size(), "\"sound\": \"" + sound + "\""); // written absolute
    WriteText(path, text);

    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenDocument(Utf8(path)));
    REQUIRE(viewer.BrokenReferences().size() == 1);
    REQUIRE(viewer.SetSound("step", {.sound = sound, .gain = 1.0})); // the file the reference meant
    CHECK(viewer.BrokenReferences().empty());
    REQUIRE(viewer.Undo());
    CHECK(viewer.BrokenReferences().size() == 1);
    REQUIRE(viewer.Redo());
    CHECK(viewer.BrokenReferences().empty());
    REQUIRE(viewer.SaveDocument());
    CHECK(ReadText(path).find(written) != std::string::npos);
}

TEST_CASE("A broken model reference opened again as the same file is no longer broken") {
    const Folder folder = WithTriangle("broken_model_again");
    const auto path = folder.root / "t.model_events.json";
    {
        Viewer viewer = MakeViewer();
        REQUIRE(viewer.OpenModel(folder.model));
        REQUIRE(viewer.AddEvent("step", 0.05));
        REQUIRE(viewer.SaveDocumentAs(Utf8(path)));
    }
    std::string text = ReadText(path);
    const std::string written = "\"model\": \"models/t.fbx\"";
    const std::string model = Utf8(std::filesystem::absolute(folder.model));
    text.replace(text.find(written), written.size(), "\"model\": \"" + model + "\""); // written absolute
    WriteText(path, text);

    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenDocument(Utf8(path)));
    REQUIRE(viewer.BrokenReferences().size() == 1);
    CHECK(viewer.Model() == nullptr);
    REQUIRE(viewer.OpenModel(model)); // the file the reference meant
    CHECK(viewer.Model() != nullptr);
    CHECK(viewer.BrokenReferences().empty());
    REQUIRE(viewer.Undo());
    CHECK(viewer.BrokenReferences().size() == 1);
    REQUIRE(viewer.Redo());
    REQUIRE(viewer.SaveDocument());
    CHECK(ReadText(path).find(written) != std::string::npos);
}

TEST_CASE("A broken reference that names a file from where it is saved as is refused") {
    const Folder folder = WithTriangle("broken_deeper");
    const auto path = folder.root / "t.model_events.json";
    {
        Viewer viewer = MakeViewer();
        REQUIRE(viewer.OpenModel(folder.model));
        REQUIRE(viewer.AddEvent("step", 0.05));
        REQUIRE(viewer.SetSound("step", {.sound = Utf8(folder.root / "e.wav"), .gain = 1.0}));
        REQUIRE(viewer.SaveDocumentAs(Utf8(path)));
    }
    // One '..' more than the document's folder has names: above the root from here, a file from one folder deeper.
    std::string above;
    for (const auto& name : std::filesystem::absolute(folder.root).relative_path()) {
        static_cast<void>(name);
        above += "../";
    }
    above += "../e.wav";
    std::string text = ReadText(path);
    const std::string written = "\"sound\": \"e.wav\"";
    text.replace(text.find(written), written.size(), "\"sound\": \"" + above + "\"");
    WriteText(path, text);

    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenDocument(Utf8(path)));
    REQUIRE(viewer.BrokenReferences().size() == 1);
    REQUIRE(viewer.SaveDocument()); // where it was: still names no file, written as it was
    CHECK(ReadText(path) == text);
    std::filesystem::create_directories(folder.root / "deeper");
    const auto deeper = folder.root / "deeper" / "t.model_events.json";
    const auto saved = viewer.SaveDocumentAs(Utf8(deeper));
    REQUIRE_FALSE(saved);
    CHECK(saved.error().code == ErrorCode::InvalidReference);
    CHECK_FALSE(std::filesystem::exists(deeper)); // nothing written
}

TEST_CASE("A document whose first model is a broken reference shows no model of the one before") {
    const Folder folder = WithTriangle("broken_first");
    const auto path = folder.root / "t.model_events.json";
    {
        Viewer viewer = MakeViewer();
        REQUIRE(viewer.OpenModel(folder.model));
        REQUIRE(viewer.AddEvent("step", 0.05));
        REQUIRE(viewer.SaveDocumentAs(Utf8(path)));
    }
    std::string text = ReadText(path);
    const std::string written = "\"model\": \"models/t.fbx\"";
    text.replace(text.find(written), written.size(), "\"model\": \"C:/t.fbx\"");
    WriteText(path, text);

    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenModel(folder.model));
    REQUIRE(viewer.Model() != nullptr);
    REQUIRE(viewer.OpenDocument(Utf8(path)));
    CHECK(viewer.ModelPath() == "C:/t.fbx"); // the document's, as written
    CHECK(viewer.Model() == nullptr);
    CHECK_FALSE(viewer.Clip());
}

TEST_CASE("Saving as the document's own file by any name is a save") {
    const Folder folder = WithTriangle("stale_as");
    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenModel(folder.model));
    REQUIRE(viewer.AddEvent("step", 0.05));
    const auto path = folder.root / "t.model_events.json";
    REQUIRE(viewer.SaveDocumentAs(Utf8(path)));
    WriteText(path, ReadText(path) + " ");
    REQUIRE(viewer.RenameEvent(0, "other"));
    // The same file by its own name and by another: what changed on disk is not saved over.
    for (const auto& named : {path, folder.root / "models" / ".." / "t.model_events.json"}) {
        auto saved = viewer.SaveDocumentAs(Utf8(named));
        REQUIRE_FALSE(saved);
        CHECK(saved.error().code == ErrorCode::ChangedOnDisk);
        CHECK(ReadText(path).ends_with("}\n "));
    }
    // Another file is written as asked.
    REQUIRE(viewer.SaveDocumentAs(Utf8(folder.root / "u.model_events.json")));
}

TEST_CASE("A document that does not open leaves the one before; a model that does not open leaves none") {
    const Folder folder = WithTriangle("keep");
    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenModel(folder.model));
    REQUIRE(viewer.AddEvent("step", 0.05));
    WriteText(folder.root / "bad.model_events.json", "{}");
    auto opened = viewer.OpenDocument(Utf8(folder.root / "bad.model_events.json"));
    REQUIRE_FALSE(opened);
    CHECK(opened.error().code == ErrorCode::InvalidDocument);
    CHECK(viewer.Events().clips.size() == 1);

    WriteText(folder.root / "bad.fbx", "not an fbx");
    auto model = viewer.OpenModel(Utf8(folder.root / "bad.fbx"));
    REQUIRE_FALSE(model);
    CHECK(viewer.Model() == nullptr);
    CHECK(viewer.Clip() == nullptr);
    CHECK_FALSE(viewer.AddEvent("x", 0.0));
}

TEST_CASE("A sound the document cannot hold is refused before it is set") {
    Viewer viewer = MakeViewer();
    auto set = viewer.SetSound("e", {.sound = "/assets/a.wav", .gain = kMaxGain * 2});
    REQUIRE_FALSE(set);
    CHECK(set.error().code == ErrorCode::InvalidDocument);
    CHECK(viewer.Events().sounds.empty());
    REQUIRE(viewer.SetSound("e", {.sound = "/assets/a.wav", .gain = 0.8}));
    CHECK(viewer.Events().sounds.size() == 1);
    CHECK(viewer.MissingFiles().size() == 1);
    // The same sound again is no step: one undo takes the sound away.
    REQUIRE(viewer.SetSound("e", {.sound = "/assets/a.wav", .gain = 0.8}));
    REQUIRE(viewer.Undo());
    CHECK(viewer.Events().sounds.empty());
}
