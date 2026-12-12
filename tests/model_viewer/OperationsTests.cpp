// The model viewer's operations (tools/model_viewer/include/model_viewer/Operations.hpp): a call through the table
// does what the Viewer's own call does, the Viewer's failures are its errors, an edit answers with the event's index,
// and every operation's arguments have a JSON Schema.
#include "TestSupport.hpp"

#include "model_viewer/Commands.hpp"
#include "model_viewer/Operations.hpp"
#include "model_viewer/Viewer.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/Schema.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

using namespace model_viewer;
using namespace model_viewer_tests;

namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;

Viewer Silent() { return Viewer(PreviewSounds(std::nullopt)); }

std::string Quoted(const std::string_view text) {
    std::string out;
    Json::Writer writer(out);
    writer.String(text);
    REQUIRE(writer.Finish().has_value());
    return out;
}

std::string PathArgument(const std::string& path) { return "{\"path\":" + Quoted(path) + "}"; }

// The reply of a call the table and the handler both took.
Shell::Reply Called(const OperationTable& table, Viewer& viewer, const std::string_view name,
                    const std::string_view arguments) {
    auto called = table.CallText(viewer, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    REQUIRE_MESSAGE(called->has_value(), (*called ? "" : Base::Describe(called->error())));
    return std::move(*called).value();
}

// The handler's own error of a call the table took.
Error HandlerError(const OperationTable& table, Viewer& viewer, const std::string_view name,
                   const std::string_view arguments) {
    auto called = table.CallText(viewer, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    REQUIRE_FALSE(called->has_value());
    return called->error();
}

std::uint64_t Index(const Shell::Reply& reply) {
    auto document = Json::Parse(reply.data);
    REQUIRE_MESSAGE(document.has_value(), reply.data);
    const auto object = document->Root().AsObject();
    REQUIRE(object.has_value());
    const auto value = object->Find("index");
    REQUIRE(value.has_value());
    const auto number = value->AsUint64();
    REQUIRE(number.has_value());
    return *number;
}


} // namespace

TEST_CASE("[model-ops-same] a call through the table leaves the viewer as the Viewer's own call does") {
    const OperationTable table = MakeOperationTable();
    const Content content = WithTriangle("ops_same");
    const std::string model = content.File("models/t.fbx");
    Viewer called = Silent();
    Viewer direct = Silent();

    Called(table, called, "model.set_content_root", PathArgument(content.Root()));
    REQUIRE(direct.SetContentRoot(content.Root()));
    CHECK(called.ContentRoot() == direct.ContentRoot());
    Called(table, called, "model.open", PathArgument(model));
    REQUIRE(direct.OpenModel(model));
    CHECK(called.ModelPath() == direct.ModelPath());
    Called(table, called, "model.select_clip", R"({"clip": "Take"})");
    direct.SelectClip(0);
    CHECK(called.ClipIndex() == direct.ClipIndex());

    CHECK(Index(Called(table, called, "model.add_event", R"({"event": "b", "seconds": 0.05})")) == 0);
    CHECK(Index(Called(table, called, "model.add_event", R"({"event": "a", "seconds": 0.0125})")) == 0);
    REQUIRE(direct.AddEvent("b", 0.05));
    REQUIRE(direct.AddEvent("a", 0.0125));
    CHECK(called.Events() == direct.Events());

    CHECK(Index(Called(table, called, "model.move_event", R"({"index": 0, "seconds": 0.06})")) == 1);
    REQUIRE(direct.MoveEvent(0, 0.06));
    Called(table, called, "model.rename_event", R"({"index": 0, "event": "renamed"})");
    REQUIRE(direct.RenameEvent(0, "renamed"));
    const std::string sound = content.File("audio/a.wav");
    Called(table, called, "model.set_sound",
           R"({"event": "renamed", "sound": )" + Quoted(sound) +
               R"(, "sync_seconds": 0.25, "gain": 0.5, "group": "effects"})");
    REQUIRE(direct.SetSound("renamed", {.sound = sound, .syncSeconds = 0.25, .gain = 0.5, .group = "effects"}));
    CHECK(called.Events() == direct.Events());

    Called(table, called, "model.remove_sound", R"({"event": "renamed"})");
    Called(table, called, "model.remove_event", R"({"index": 1})");
    REQUIRE(direct.RemoveSound("renamed"));
    REQUIRE(direct.RemoveEvent(1));
    CHECK(called.Events() == direct.Events());

    Called(table, called, "model.undo", "{}");
    CHECK(direct.Undo());
    CHECK(called.Events() == direct.Events());
    Called(table, called, "model.redo", "{}");
    CHECK(direct.Redo());
    CHECK(called.Events() == direct.Events());

    Called(table, called, "model.select_clip", "{}");
    CHECK_FALSE(called.ClipIndex());
}

TEST_CASE("[model-ops-save] model.save writes to a path, then to the document's own file") {
    const OperationTable table = MakeOperationTable();
    const Content content = WithTriangle("ops_save");
    const auto document = content.root / "t.model_events.json";
    Viewer viewer = Silent();
    Called(table, viewer, "model.set_content_root", PathArgument(content.Root()));
    Called(table, viewer, "model.open", PathArgument(content.File("models/t.fbx")));
    Called(table, viewer, "model.add_event", R"({"event": "step", "seconds": 0.05})");
    // No file yet: the Viewer's own refusal.
    CHECK(HandlerError(table, viewer, "model.save", "{}").code == ErrorCode::InvalidDocument);
    Called(table, viewer, "model.save", PathArgument(Utf8(document)));
    CHECK_FALSE(viewer.Unsaved());
    Called(table, viewer, "model.rename_event", R"({"index": 0, "event": "other"})");
    WriteText(document, ReadText(document) + " ");
    CHECK(HandlerError(table, viewer, "model.save", "{}").code == ErrorCode::ChangedOnDisk);
}

TEST_CASE("[model-ops-errors] the Viewer's failures are its errors; values outside a parameter are the table's") {
    const OperationTable table = MakeOperationTable();
    Viewer viewer = Silent();
    CHECK(HandlerError(table, viewer, "model.open", PathArgument("/none/a.txt")).code == ErrorCode::UnknownFileKind);
    CHECK(HandlerError(table, viewer, "model.open", PathArgument("/none/a.fbx")).code == ErrorCode::InvalidReference);
    CHECK(HandlerError(table, viewer, "model.set_content_root", PathArgument("")).code == ErrorCode::InvalidReference);
    CHECK(HandlerError(table, viewer, "model.add_event", R"({"event": "e", "seconds": 0.0})").code ==
          ErrorCode::InvalidDocument); // no clip shown
    CHECK(HandlerError(table, viewer, "model.select_clip", R"({"clip": "Take"})").code == ErrorCode::InvalidModel);
    CHECK_FALSE(table.CallText(viewer, "model.add_event", R"({"event": "e", "seconds": -1})"));
    CHECK_FALSE(table.CallText(viewer, "model.set_sound", R"({"event": "e", "sound": "/a.wav", "gain": 9})"));
    CHECK(viewer.Events().sounds.empty());
}

TEST_CASE("[model-ops-info] model.info and model.roundtrip say what the command line prints") {
    const OperationTable table = MakeOperationTable();
    Viewer viewer = Silent();
    const std::string model = Utf8(kTriangle);
    const auto info = Called(table, viewer, "model.info", R"({"file": )" + Quoted(model) + "}");
    CHECK(info.text == *InfoText(model, {}));
    CHECK(info.data == R"({"kind":"model"})");
    // The fixture names ../../../audio: three folders under the content root.
    const auto root = WorkDirectory("ops_info");
    const auto document = root / "weapons" / "nailer" / "viewmodel" / "nailer_v2.model_events.json";
    WriteText(document, ReadText(kFixtures / "nailer_v2.model_events.json"));
    const auto roundtrip = Called(table, viewer, "model.roundtrip",
                                  R"({"document": )" + Quoted(Utf8(document)) + R"(, "content": )" + Quoted(Utf8(root)) + "}");
    CHECK(roundtrip.text.find("byte for byte the same") != std::string::npos);
    // Two folders under the root, its sounds would leave it.
    const auto shallow = root / "weapons" / "nailer_v2.model_events.json";
    WriteText(shallow, ReadText(kFixtures / "nailer_v2.model_events.json"));
    CHECK(HandlerError(table, viewer, "model.roundtrip",
                       R"({"document": )" + Quoted(Utf8(shallow)) + R"(, "content": )" + Quoted(Utf8(root)) + "}")
              .code == ErrorCode::InvalidReference);
}

TEST_CASE("[model-ops-schema] every operation's arguments have a JSON Schema that reads back") {
    const OperationTable table = MakeOperationTable();
    for (const Shell::OperationInfo& info : table.Infos()) {
        CAPTURE(info.name);
        CHECK(info.name.rfind("model.", 0) == 0);
        const auto schema = Shell::InputSchema(info);
        REQUIRE(schema.has_value());
        CHECK(Json::Parse(*schema).has_value());
    }
    CHECK(OperationForCommand("info") == "model.info");
    CHECK(OperationForCommand("roundtrip") == "model.roundtrip");
    CHECK(OperationForCommand("play").empty());
    for (const DialogPurpose purpose : {DialogPurpose::ContentRoot, DialogPurpose::OpenDocument, DialogPurpose::OpenModel,
                                        DialogPurpose::SaveDocumentAs, DialogPurpose::PreviewMesh}) {
        REQUIRE(table.Find(OperationForDialog(purpose)) != nullptr);
    }
    CHECK(OperationForDialog(DialogPurpose::Sound).empty());
}
