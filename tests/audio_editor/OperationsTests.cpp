// The audio editor's operations (tools/audio_editor/include/audio_editor/Operations.hpp; shell-declaration.zh-Hant.md
// section 7, T1, T4 and T6): a call through the table does what the Editor's own call does, the Editor's failures are
// errors, and every operation's arguments have a JSON Schema.
#include "TestSupport.hpp"

#include "audio_editor/Editor.hpp"
#include "audio_editor/Operations.hpp"
#include "audio_editor/Wav.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/Schema.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

using namespace audio_editor;
using namespace audio_editor_tests;

namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;

Editor Silent() { return Editor(audio_preview::PreviewPlayer(std::nullopt, nullptr)); }

const std::string kSource = Utf8(kReference / "mono_44100_pcm16.wav");

std::string Quoted(const std::string_view text) {
    std::string out;
    Json::Writer writer(out);
    writer.String(text);
    REQUIRE(writer.Finish().has_value());
    return out;
}

std::string PathArgument(const std::string& path) { return "{\"path\":" + Quoted(path) + "}"; }

// The reply of a call the table and the handler both took.
Shell::Reply Called(const OperationTable& table, Editor& editor, const std::string_view name,
                    const std::string_view arguments) {
    auto called = table.CallText(editor, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    REQUIRE_MESSAGE(called->has_value(), (*called ? "" : Base::Describe(called->error())));
    return std::move(*called).value();
}

// The handler's own error of a call the table took.
Error HandlerError(const OperationTable& table, Editor& editor, const std::string_view name,
                   const std::string_view arguments) {
    auto called = table.CallText(editor, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    REQUIRE_FALSE(called->has_value());
    return called->error();
}

std::int64_t Integer(const Json::Document& document, const std::string_view key) {
    const auto object = document.Root().AsObject();
    REQUIRE(object.has_value());
    const auto value = object->Find(key);
    REQUIRE(value.has_value());
    const auto number = value->AsInt64();
    REQUIRE(number.has_value());
    return *number;
}

Json::Document Data(const Shell::Reply& reply) {
    auto document = Json::Parse(reply.data);
    REQUIRE_MESSAGE(document.has_value(), reply.data);
    return std::move(document).value();
}

} // namespace

TEST_CASE("[audio-ops-same] a call through the table leaves the editor as the Editor's own call does") {
    const auto root = WorkDirectory("ops_same");
    const OperationTable table = MakeOperationTable();
    Editor direct = Silent();
    Editor called = Silent();

    const auto opened = direct.Open(kSource);
    REQUIRE(opened.has_value());
    const Shell::Reply open = Called(table, called, "audio.open", PathArgument(kSource));
    CHECK(called.Project() == direct.Project());
    CHECK(open.text == *opened);

    REQUIRE(direct.SetTrim(10, 200).has_value());
    const Shell::Reply trim = Called(table, called, "audio.set_trim", R"({"start":10,"end":200})");
    CHECK(called.Project() == direct.Project());
    CHECK(Integer(Data(trim), "start") == 10);
    CHECK(Integer(Data(trim), "end") == 200);

    REQUIRE(direct.SetGain(-2.5).has_value());
    Called(table, called, "audio.set_gain", R"({"gain_db":-2.5})");
    CHECK(called.Project() == direct.Project());

    // Saving and exporting write files, and say what they wrote.
    const std::string project = Utf8(root / "shot.audio.json");
    const Shell::Reply saved = Called(table, called, "audio.save_project", PathArgument(project));
    CHECK(saved.text == "Saved project " + project);
    CHECK_FALSE(called.Unsaved());
    CHECK(called.ProjectPath() == project);

    const std::string output = Utf8(root / "shot.wav");
    const Shell::Reply exported = Called(table, called, "audio.export", PathArgument(output));
    CHECK(exported.text.rfind("Wrote " + output + ": 206 frames", 0) == 0);
    CHECK(Integer(Data(exported), "output_rate") == 48000);
    CHECK(called.Project().request.outputPath == output);
    CHECK(called.Unsaved()); // the output is the project's
    CHECK(std::filesystem::exists(root / "shot.wav"));
    // Without a path: the project's output again.
    std::filesystem::remove(root / "shot.wav");
    Called(table, called, "audio.export", "{}");
    CHECK(std::filesystem::exists(root / "shot.wav"));

    const Shell::Reply inspected = Called(table, called, "audio.inspect", "{}");
    const Json::Document data = Data(inspected);
    CHECK(Integer(data, "trim_start") == 10);
    CHECK(Integer(data, "trim_end") == 200);
    CHECK(*data.Root().AsObject()->Find("output_path")->AsString() == output);
}

TEST_CASE("[audio-ops-convert] audio.convert writes the clip to its output and says what it wrote") {
    const auto root = WorkDirectory("ops_convert");
    const OperationTable table = MakeOperationTable();
    Editor editor = Silent();
    const std::string output = Utf8(root / "clip.wav");
    const Shell::Reply reply =
        Called(table, editor, "audio.convert", "{\"source\":" + Quoted(kSource) + ",\"output\":" + Quoted(output) + "}");
    CHECK(reply.text.rfind(kSource + " -> " + output + ": 44100 Hz 16-bit 1 ch -> 48000 Hz 16-bit, ", 0) == 0);
    CHECK(*Data(reply).Root().AsObject()->Find("output_path")->AsString() == output);
    CHECK(std::filesystem::exists(root / "clip.wav"));
    CHECK(HandlerError(table, editor, "audio.convert", "{\"source\":" + Quoted(kSource) + ",\"output\":" + Quoted(kSource) + "}")
              .code == ErrorCode::InvalidOutput);
}

TEST_CASE("[audio-ops-errors] the Editor's failures are its errors, passed on by the operations untouched") {
    const auto root = WorkDirectory("ops_errors");
    WriteText(root / "bad.wav", "not a wav");
    const OperationTable table = MakeOperationTable();
    Editor editor = Silent();

    const auto unknown = editor.Open("notes.txt");
    REQUIRE_FALSE(unknown.has_value());
    CHECK(unknown.error().code == ErrorCode::UnknownFileKind);
    CHECK(unknown.error().detail == "notes.txt");
    CHECK(HandlerError(table, editor, "audio.open", R"({"path":"notes.txt"})").code == ErrorCode::UnknownFileKind);

    const auto missing = editor.OpenSource(Utf8(root / "missing.wav"), true);
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().code == ErrorCode::ReadFailed);
    // The project names the source that did not open.
    CHECK(editor.Project().request.sourcePath == Utf8(root / "missing.wav"));

    const auto bad = editor.OpenSource(Utf8(root / "bad.wav"), true);
    REQUIRE_FALSE(bad.has_value());
    CHECK(bad.error().code == ErrorCode::InvalidWav);
    CHECK(HandlerError(table, editor, "audio.open", PathArgument(Utf8(root / "bad.wav"))).code ==
          ErrorCode::InvalidWav);

    const auto project = editor.OpenProject(Utf8(root / "missing.audio.json"));
    REQUIRE_FALSE(project.has_value());
    CHECK(project.error().code == ErrorCode::ReadFailed);

    const auto exported = editor.Export();
    REQUIRE_FALSE(exported.has_value());
    CHECK(exported.error().code == ErrorCode::InvalidOutput); // no output chosen
    CHECK(HandlerError(table, editor, "audio.export", "{}").code == ErrorCode::InvalidOutput);
    // An export to a path that fails keeps the project's output as it was.
    CHECK(HandlerError(table, editor, "audio.export", R"({"path":"clip.ogg"})").code == ErrorCode::InvalidOutput);
    CHECK(editor.Project().request.outputPath.empty());

    // Trimming needs a source and a trim within it; the shell refuses a gain outside the Editor's range before the
    // handler runs.
    Editor empty = Silent();
    CHECK(HandlerError(table, empty, "audio.set_trim", R"({"start":0,"end":1})").code == ErrorCode::InvalidSettings);
    REQUIRE(empty.OpenSource(kSource, true).has_value());
    CHECK(HandlerError(table, empty, "audio.set_trim", R"({"start":0,"end":999999999})").code ==
          ErrorCode::InvalidSettings);
    CHECK(HandlerError(table, empty, "audio.set_trim", R"({"start":5,"end":5})").code == ErrorCode::InvalidSettings);
    const auto loud = table.CallText(empty, "audio.set_gain", R"({"gain_db":99})");
    REQUIRE_FALSE(loud.has_value());
    CHECK(loud.error().code == Shell::ShellFailureCode::InvalidArguments);

    // A project whose source does not open is still opened: the source is the project's, not the open's.
    REQUIRE(editor.SaveProjectTo(Utf8(root / "a.audio.json")).has_value());
    Editor reopened = Silent();
    CHECK(reopened.OpenProject(Utf8(root / "a.audio.json")).has_value());
    CHECK_FALSE(reopened.Source().has_value());
    CHECK(reopened.ProjectPath() == Utf8(root / "a.audio.json"));
}

TEST_CASE("[audio-ops-info] audio.info says what the command line prints, and the numbers as data") {
    const OperationTable table = MakeOperationTable();
    Editor editor = Silent();
    const std::string source = Utf8(kReference / "stereo_22050_pcm24.wav");
    const Shell::Reply reply = Called(table, editor, "audio.info", "{\"source\":" + Quoted(source) + "}");
    const auto decoded = DecodeWav(ReadBytes(kReference / "stereo_22050_pcm24.wav"));
    REQUIRE(decoded.has_value());
    const double peak = Peak(*decoded);
    std::array<char, 32> peakText{};
    std::snprintf(peakText.data(), peakText.size(), "%.3f", peak);
    CHECK(reply.text == source + ": 22050 Hz, 24-bit integer, 2 ch, 300 frames (0.014 s), peak " + peakText.data() +
                            "\n");
    const Json::Document data = Data(reply);
    CHECK(*data.Root().AsObject()->Find("peak")->AsDouble() == peak);
    CHECK(Integer(data, "sample_rate") == 22050);
    CHECK(Integer(data, "bits") == 24);
    CHECK(Integer(data, "channels") == 2);
    CHECK(Integer(data, "frames") == 300);

    const Error unreadable = HandlerError(table, editor, "audio.info", R"({"source":"missing.wav"})");
    CHECK(unreadable.code == ErrorCode::ReadFailed);
}

TEST_CASE("[audio-ops-schema] every operation's arguments have a JSON Schema that reads back") {
    const OperationTable table = MakeOperationTable();
    for (const Shell::OperationInfo& info : table.Infos()) {
        CAPTURE(info.name);
        CHECK(info.name.rfind("audio.", 0) == 0);
        const auto schema = Shell::InputSchema(info);
        REQUIRE(schema.has_value());
        CHECK(Json::Parse(*schema).has_value());
    }
    CHECK(OperationForCommand("info") == "audio.info");
    CHECK(OperationForCommand("convert") == "audio.convert");
    CHECK(OperationForCommand("play").empty());
    for (const DialogPurpose purpose :
         {DialogPurpose::OpenSource, DialogPurpose::OpenProject, DialogPurpose::SaveProject, DialogPurpose::Output}) {
        REQUIRE(table.Find(OperationForDialog(purpose)) != nullptr);
    }
    REQUIRE(table.Find(OperationForCommand("info")) != nullptr);
    REQUIRE(table.Find(OperationForCommand("convert")) != nullptr);
}
