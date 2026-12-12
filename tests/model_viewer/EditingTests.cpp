// Editing with undo, and the Viewer's files: what a save writes, what it refuses, and what an open keeps.
#include "TestSupport.hpp"

#include "model_viewer/EventHistory.hpp"
#include "model_viewer/Viewer.hpp"

#include <filesystem>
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

TEST_CASE("A save is refused for an event after the clip's end or a clip its model has not; nothing is written") {
    const Folder folder = WithTriangle("refuse");
    Viewer viewer = MakeViewer();
    REQUIRE(viewer.OpenModel(folder.model));
    REQUIRE(viewer.AddEvent("late", 0.5)); // the clip is 2/30 s
    const std::string path = Utf8(folder.root / "t.model_events.json");
    auto saved = viewer.SaveDocumentAs(path);
    REQUIRE_FALSE(saved);
    CHECK(saved.error().code == ErrorCode::InvalidDocument);
    CHECK(saved.error().detail == "clips[0].events[0].seconds");
    CHECK_FALSE(std::filesystem::exists(path));
    CHECK(viewer.Unsaved());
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
    REQUIRE(viewer.SetSound("e", {.sound = "/assets/a.wav", .gain = 1.0}));
    CHECK(viewer.Events().sounds.size() == 1);
    CHECK(viewer.MissingFiles().size() == 1);
}
