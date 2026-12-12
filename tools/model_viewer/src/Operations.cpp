#include "model_viewer/Operations.hpp"

#include "model_viewer/Commands.hpp"
#include "model_viewer/Files.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/ObjectText.hpp"

#include <optional>
#include <string>
#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;
using Shell::Effect;
using Shell::ValueShape;
using Reply = Result<Shell::Reply>;

using Shell::Optional;
using Shell::Positional;
using Shell::Required;

// The reply: the text, and the members write writes into the data object.
template <class Write>
Reply Answer(std::string text, Write&& write) {
    auto data = Shell::ObjectText(std::forward<Write>(write));
    if (!data) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the reply's data could not be written",
                                     Base::Describe(data.error())));
    }
    return Shell::Reply{.text = std::move(text), .data = std::move(data).value()};
}

// What the preview cannot show, after a change: the files not found and the problems (Viewer::Problems()).
std::string Notes(const Viewer& viewer) {
    std::string notes;
    const auto count = [](const std::size_t n, const char* what) {
        return std::to_string(n) + " " + what + (n == 1 ? "" : "s");
    };
    if (!viewer.MissingFiles().empty()) notes += count(viewer.MissingFiles().size(), "file") + " not found";
    if (!viewer.Problems().empty()) notes += (notes.empty() ? "" : "; ") + count(viewer.Problems().size(), "problem");
    return notes.empty() ? notes : " (" + notes + ")";
}

// A change done: its text, the notes, and whether the document is unsaved.
Reply Changed(const Viewer& viewer, std::string text) {
    return Answer(std::move(text) + Notes(viewer), [&](Json::Writer& writer) {
        writer.Key("unsaved");
        writer.Bool(viewer.Unsaved());
    });
}

// A Viewer's call that answers with text once it is done, or its error.
Reply ChangedBy(const Viewer& viewer, Result<void> done, std::string text) {
    if (!done) return Base::Err(std::move(done).error());
    return Changed(viewer, std::move(text));
}

std::size_t Index(const Shell::Arguments& arguments) { return static_cast<std::size_t>(arguments.Integer(key::kIndex)); }

std::string SecondsText(const double seconds) { return std::to_string(seconds) + " s"; }

} // namespace

// The handlers, named apart from the core's functions of the same name.
namespace handlers {
namespace {

// ---- the command line's commands

Reply Info(Viewer&, const Shell::Arguments& arguments) {
    const std::string path(arguments.String(key::kFile));
    auto text = InfoText(path, arguments.Has(key::kContent) ? std::string(arguments.String(key::kContent)) : std::string());
    if (!text) return Base::Err(std::move(text).error());
    return Answer(std::move(text).value(), [&](Json::Writer& writer) {
        writer.Key("kind");
        writer.String(ClassifyPath(path) == PathKind::Model ? "model" : "document");
    });
}

Reply Roundtrip(Viewer&, const Shell::Arguments& arguments) {
    auto text = RoundtripText(std::string(arguments.String(key::kDocument)), std::string(arguments.String(key::kContent)));
    if (!text) return Base::Err(std::move(text).error());
    return Answer(std::move(text).value(), [](Json::Writer&) {});
}

// ---- the viewer

Reply SetContentRoot(Viewer& viewer, const Shell::Arguments& arguments) {
    const std::string path(arguments.String(key::kPath));
    return ChangedBy(viewer, viewer.SetContentRoot(path), "Content root " + path);
}

Reply Open(Viewer& viewer, const Shell::Arguments& arguments) {
    const std::string path(arguments.String(key::kPath));
    return ChangedBy(viewer, viewer.Open(path), "Opened " + path);
}

Reply New(Viewer& viewer, const Shell::Arguments&) {
    viewer.NewDocument();
    return Changed(viewer, "New document");
}

Reply Save(Viewer& viewer, const Shell::Arguments& arguments) {
    auto saved = arguments.Has(key::kPath) ? viewer.SaveDocumentAs(std::string(arguments.String(key::kPath)))
                                           : viewer.SaveDocument();
    if (!saved) return Base::Err(std::move(saved).error());
    return Changed(viewer, "Saved " + viewer.DocumentPath());
}

Reply SelectClip(Viewer& viewer, const Shell::Arguments& arguments) {
    if (!arguments.Has(key::kClip)) {
        viewer.SelectClip(std::nullopt);
        return Answer("The rest pose", [](Json::Writer&) {});
    }
    const std::string_view name = arguments.String(key::kClip);
    const auto model = viewer.Model();
    const auto index = model ? model->FindClip(name) : std::nullopt;
    if (!index) {
        return Base::Err(Error::Make(ErrorCode::InvalidModel, "the model shown has no such clip", std::string(name)));
    }
    viewer.SelectClip(*index);
    return Answer("Clip " + std::string(name), [&](Json::Writer& writer) {
        writer.Key("duration");
        writer.Double(viewer.Clip()->duration);
    });
}

Reply SetPreviewMesh(Viewer& viewer, const Shell::Arguments& arguments) {
    if (!arguments.Has(key::kPath)) return ChangedBy(viewer, viewer.SetPreviewMesh(std::nullopt), "No preview mesh");
    const std::string path(arguments.String(key::kPath));
    return ChangedBy(viewer, viewer.SetPreviewMesh(path), "Preview mesh " + path);
}

// An edit of the clip shown that answers with the event's index after it.
Reply Moved(const Viewer& viewer, Result<std::size_t> index, const std::string& text) {
    if (!index) return Base::Err(std::move(index).error());
    return Answer(text + Notes(viewer), [&](Json::Writer& writer) {
        writer.Key(key::kIndex);
        writer.Uint(*index);
        writer.Key("unsaved");
        writer.Bool(viewer.Unsaved());
    });
}

Reply AddEvent(Viewer& viewer, const Shell::Arguments& arguments) {
    const std::string event(arguments.String(key::kEvent));
    const double seconds = arguments.Number(key::kSeconds);
    return Moved(viewer, viewer.AddEvent(event, seconds), "Added " + event + " at " + SecondsText(seconds));
}

Reply MoveEvent(Viewer& viewer, const Shell::Arguments& arguments) {
    const double seconds = arguments.Number(key::kSeconds);
    return Moved(viewer, viewer.MoveEvent(Index(arguments), seconds), "Moved the event to " + SecondsText(seconds));
}

Reply RenameEvent(Viewer& viewer, const Shell::Arguments& arguments) {
    const std::string event(arguments.String(key::kEvent));
    return ChangedBy(viewer, viewer.RenameEvent(Index(arguments), event), "Renamed the event " + event);
}

Reply RemoveEvent(Viewer& viewer, const Shell::Arguments& arguments) {
    return ChangedBy(viewer, viewer.RemoveEvent(Index(arguments)), "Removed the event");
}

Reply SetSound(Viewer& viewer, const Shell::Arguments& arguments) {
    const std::string event(arguments.String(key::kEvent));
    EventSound sound;
    sound.sound = arguments.String(key::kSound);
    if (arguments.Has(key::kSyncSeconds)) sound.syncSeconds = arguments.Number(key::kSyncSeconds);
    sound.gain = arguments.Has(key::kGain) ? arguments.Number(key::kGain) : 1.0;
    if (arguments.Has(key::kGroup)) sound.group = std::string(arguments.String(key::kGroup));
    const std::string file = sound.sound;
    return ChangedBy(viewer, viewer.SetSound(event, std::move(sound)), "Sound of " + event + ": " + file);
}

Reply RemoveSound(Viewer& viewer, const Shell::Arguments& arguments) {
    const std::string event(arguments.String(key::kEvent));
    return ChangedBy(viewer, viewer.RemoveSound(event), "Removed the sound of " + event);
}

Reply Undo(Viewer& viewer, const Shell::Arguments&) {
    const bool undone = viewer.Undo();
    return Answer(undone ? "Undone" : "Nothing to undo", [&](Json::Writer& writer) {
        writer.Key("changed");
        writer.Bool(undone);
    });
}

Reply Redo(Viewer& viewer, const Shell::Arguments&) {
    const bool redone = viewer.Redo();
    return Answer(redone ? "Redone" : "Nothing to redo", [&](Json::Writer& writer) {
        writer.Key("changed");
        writer.Bool(redone);
    });
}

Reply Inspect(Viewer& viewer, const Shell::Arguments&) {
    const ModelEvents& events = viewer.Events();
    const ClipEvents* shown = viewer.ShownEvents();
    std::string text = "Document " + (viewer.DocumentPath().empty() ? std::string("(not saved)") : viewer.DocumentPath()) +
                       "; model " + (viewer.ModelPath().empty() ? std::string("(none)") : viewer.ModelPath()) +
                       "; clip " + (viewer.Clip() != nullptr ? viewer.Clip()->name : std::string("(rest pose)")) + "; " +
                       std::to_string(shown != nullptr ? shown->events.size() : 0) + " events shown, " +
                       std::to_string(events.sounds.size()) + " sounds" + (viewer.Unsaved() ? "; unsaved" : "");
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("content_root");
        writer.String(viewer.ContentRoot());
        writer.Key("document_path");
        writer.String(viewer.DocumentPath());
        writer.Key("model_path");
        writer.String(viewer.ModelPath());
        writer.Key("clip");
        if (viewer.Clip() != nullptr) {
            writer.String(viewer.Clip()->name);
        } else {
            writer.Null();
        }
        writer.Key("events");
        writer.BeginArray();
        if (shown != nullptr) {
            for (const Event& event : shown->events) {
                writer.BeginObject();
                writer.Key("seconds");
                writer.Double(event.seconds);
                writer.Key("event");
                writer.String(event.name);
                writer.EndObject();
            }
        }
        writer.EndArray();
        writer.Key("sounds");
        writer.BeginArray();
        for (const NamedSound& named : events.sounds) writer.String(named.event);
        writer.EndArray();
        writer.Key("missing_files");
        writer.BeginArray();
        for (const std::string& file : viewer.MissingFiles()) writer.String(file);
        writer.EndArray();
        writer.Key("problems");
        writer.BeginArray();
        for (const std::string& problem : viewer.Problems()) writer.String(problem);
        writer.EndArray();
        writer.Key("unsaved");
        writer.Bool(viewer.Unsaved());
    });
}

} // namespace
} // namespace handlers

void AddOperations(OperationTable& table) {
    table.Add({.name = std::string(op::kInfo),
               .description = "Describe a model (nodes, meshes, materials, clips) or a document (its clips checked "
                              "against their models, its sounds, the files it names that are not there).",
               .parameters = {Positional(std::string(key::kFile), "The model (.fbx) or document (.model_events.json); only read"),
                              Optional(std::string(key::kContent), ValueShape::String(),
                                       "The content root the document is under (a model needs none)")},
               .effect = Effect::ReadOnly},
              &handlers::Info);
    table.Add({.name = std::string(op::kRoundtrip),
               .description = "Read a document, check it against its models and write it again in memory: whether "
                              "the text comes back byte for byte.",
               .parameters = {Positional(std::string(key::kDocument), "The document (.model_events.json); only read"),
                              Required(std::string(key::kContent), ValueShape::String(), "The content root the document is under")},
               .effect = Effect::ReadOnly},
              &handlers::Roundtrip);
    table.Add({.name = std::string(op::kSetContentRoot),
               .description = "Set the content root, the folder the files are under; the document and the model shown go.",
               .parameters = {Required(std::string(key::kPath), ValueShape::String(), "The content root")},
               .effect = Effect::ChangesState},
              &handlers::SetContentRoot);
    table.Add({.name = std::string(op::kOpen),
               .description = "Open a document (.model_events.json) or a model (.fbx).",
               .parameters = {Required(std::string(key::kPath), ValueShape::String(), "The document or model")},
               .effect = Effect::ChangesState},
              &handlers::Open);
    table.Add({.name = std::string(op::kNew),
               .description = "An empty document, not saved anywhere.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &handlers::New);
    table.Add({.name = std::string(op::kSave),
               .description = "Save the document: to its own file (refused when the file changed since it was opened "
                              "or saved), or to path, which is then its file.",
               .parameters = {Optional(std::string(key::kPath), ValueShape::String(), "Where to save (default: the document's file)")},
               .effect = Effect::WritesOutside},
              &handlers::Save);
    table.Add({.name = std::string(op::kSelectClip),
               .description = "Show a clip of the model shown, or its rest pose.",
               .parameters = {Optional(std::string(key::kClip), ValueShape::String(), "The clip's name (default: the rest pose)")},
               .effect = Effect::ChangesState},
              &handlers::SelectClip);
    table.Add({.name = std::string(op::kSetPreviewMesh),
               .description = "Set the mesh model the clips are shown on, kept in the document.",
               .parameters = {Optional(std::string(key::kPath), ValueShape::String(), "The mesh model (.fbx) (default: none)")},
               .effect = Effect::ChangesState},
              &handlers::SetPreviewMesh);
    table.Add({.name = std::string(op::kAddEvent),
               .description = "Add an event to the clip shown.",
               .parameters = {Required(std::string(key::kEvent), ValueShape::String(), "The event's name"),
                              Required(std::string(key::kSeconds), ValueShape::Number(0.0), "Its time in the clip")},
               .effect = Effect::ChangesState},
              &handlers::AddEvent);
    table.Add({.name = std::string(op::kMoveEvent),
               .description = "Move an event of the clip shown to another time.",
               .parameters = {Required(std::string(key::kIndex), ValueShape::Integer(0), "The event, in order of time"),
                              Required(std::string(key::kSeconds), ValueShape::Number(0.0), "Its new time in the clip")},
               .effect = Effect::ChangesState},
              &handlers::MoveEvent);
    table.Add({.name = std::string(op::kRenameEvent),
               .description = "Rename an event of the clip shown.",
               .parameters = {Required(std::string(key::kIndex), ValueShape::Integer(0), "The event, in order of time"),
                              Required(std::string(key::kEvent), ValueShape::String(), "Its new name")},
               .effect = Effect::ChangesState},
              &handlers::RenameEvent);
    table.Add({.name = std::string(op::kRemoveEvent),
               .description = "Remove an event of the clip shown.",
               .parameters = {Required(std::string(key::kIndex), ValueShape::Integer(0), "The event, in order of time")},
               .effect = Effect::ChangesState},
              &handlers::RemoveEvent);
    table.Add({.name = std::string(op::kSetSound),
               .description = "Set the sound an event name plays.",
               .parameters = {Required(std::string(key::kEvent), ValueShape::String(), "The event's name"),
                              Required(std::string(key::kSound), ValueShape::String(), "The WAV (" + std::to_string(GYO::Engine::Audio::kSampleRate) + " Hz PCM16)"),
                              Optional(std::string(key::kSyncSeconds), ValueShape::Number(0.0),
                                       "How long before the event the sound starts (default: at the event)"),
                              Optional(std::string(key::kGain), ValueShape::Number(0.0, kMaxGain), "The gain (default: 1)"),
                              Optional(std::string(key::kGroup), ValueShape::String(), "A sound group, kept as written (default: none)")},
               .effect = Effect::ChangesState},
              &handlers::SetSound);
    table.Add({.name = std::string(op::kRemoveSound),
               .description = "Remove the sound of an event name.",
               .parameters = {Required(std::string(key::kEvent), ValueShape::String(), "The event's name")},
               .effect = Effect::ChangesState},
              &handlers::RemoveSound);
    table.Add({.name = std::string(op::kUndo),
               .description = "Undo the last change to the document.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &handlers::Undo);
    table.Add({.name = std::string(op::kRedo),
               .description = "Redo the last change undone.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &handlers::Redo);
    table.Add({.name = std::string(op::kInspect),
               .description = "The document, the model and clip shown, the clip's events, the sounds, the files not "
                              "found, the problems and whether it is unsaved.",
               .parameters = {},
               .effect = Effect::ReadOnly},
              &handlers::Inspect);
}

OperationTable MakeOperationTable() {
    OperationTable table;
    AddOperations(table);
    return table;
}

std::string_view OperationForDialog(const DialogPurpose purpose) {
    switch (purpose) {
    case DialogPurpose::ContentRoot: return op::kSetContentRoot;
    case DialogPurpose::OpenDocument:
    case DialogPurpose::OpenModel: return op::kOpen;
    case DialogPurpose::SaveDocumentAs: return op::kSave;
    case DialogPurpose::PreviewMesh: return op::kSetPreviewMesh;
    case DialogPurpose::Sound: return {};
    }
    return {};
}

std::string_view OperationForCommand(const std::string_view command) {
    if (command == "info") return op::kInfo;
    if (command == "roundtrip") return op::kRoundtrip;
    return {};
}

} // namespace model_viewer
