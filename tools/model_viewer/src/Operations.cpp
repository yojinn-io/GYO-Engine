#include "model_viewer/Operations.hpp"

#include "model_viewer/Commands.hpp"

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

Reply Done(const Viewer& viewer) {
    return Answer(viewer.Status(), [&](Json::Writer& writer) {
        writer.Key("unsaved");
        writer.Bool(viewer.Unsaved());
    });
}

// A Viewer's call that answers with its Status(), or its error.
Reply StatusOf(const Viewer& viewer, Result<void> done) {
    if (!done) return Base::Err(std::move(done).error());
    return Done(viewer);
}

std::size_t Index(const Shell::Arguments& arguments) { return static_cast<std::size_t>(arguments.Integer("index")); }

} // namespace

// The handlers, named apart from the core's functions of the same name.
namespace handlers {
namespace {

// ---- the command line's commands

Reply Info(Viewer&, const Shell::Arguments& arguments) {
    const std::string path(arguments.String("file"));
    auto text = InfoText(path);
    if (!text) return Base::Err(std::move(text).error());
    return Answer(std::move(text).value(), [&](Json::Writer& writer) {
        writer.Key("kind");
        writer.String(ClassifyPath(path) == PathKind::Model ? "model" : "document");
    });
}

Reply Roundtrip(Viewer&, const Shell::Arguments& arguments) {
    auto text = RoundtripText(std::string(arguments.String("document")));
    if (!text) return Base::Err(std::move(text).error());
    return Answer(std::move(text).value(), [](Json::Writer&) {});
}

// ---- the viewer

Reply Open(Viewer& viewer, const Shell::Arguments& arguments) {
    return StatusOf(viewer, viewer.Open(std::string(arguments.String("path"))));
}

Reply New(Viewer& viewer, const Shell::Arguments&) {
    viewer.NewDocument();
    return Done(viewer);
}

Reply Save(Viewer& viewer, const Shell::Arguments& arguments) {
    if (!arguments.Has("path")) return StatusOf(viewer, viewer.SaveDocument());
    return StatusOf(viewer, viewer.SaveDocumentAs(std::string(arguments.String("path"))));
}

Reply SelectClip(Viewer& viewer, const Shell::Arguments& arguments) {
    if (!arguments.Has("clip")) {
        viewer.SelectClip(std::nullopt);
        return Answer("The rest pose", [](Json::Writer&) {});
    }
    const std::string_view name = arguments.String("clip");
    const auto index = viewer.Model() != nullptr ? viewer.Model()->FindClip(name) : std::nullopt;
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
    viewer.SetPreviewMesh(arguments.Has("path") ? std::optional<std::string>(arguments.String("path")) : std::nullopt);
    return Done(viewer);
}

// An edit of the clip shown that answers with the event's index after it.
Reply Moved(const Viewer& viewer, Result<std::size_t> index) {
    if (!index) return Base::Err(std::move(index).error());
    return Answer(viewer.Status(), [&](Json::Writer& writer) {
        writer.Key("index");
        writer.Uint(*index);
    });
}

Reply AddEvent(Viewer& viewer, const Shell::Arguments& arguments) {
    return Moved(viewer, viewer.AddEvent(std::string(arguments.String("event")), arguments.Number("seconds")));
}

Reply MoveEvent(Viewer& viewer, const Shell::Arguments& arguments) {
    return Moved(viewer, viewer.MoveEvent(Index(arguments), arguments.Number("seconds")));
}

Reply RenameEvent(Viewer& viewer, const Shell::Arguments& arguments) {
    return StatusOf(viewer, viewer.RenameEvent(Index(arguments), std::string(arguments.String("event"))));
}

Reply RemoveEvent(Viewer& viewer, const Shell::Arguments& arguments) {
    return StatusOf(viewer, viewer.RemoveEvent(Index(arguments)));
}

Reply SetSound(Viewer& viewer, const Shell::Arguments& arguments) {
    EventSound sound;
    sound.sound = arguments.String("sound");
    if (arguments.Has("sync_seconds")) sound.syncSeconds = arguments.Number("sync_seconds");
    sound.gain = arguments.Has("gain") ? arguments.Number("gain") : 1.0;
    if (arguments.Has("group")) sound.group = std::string(arguments.String("group"));
    return StatusOf(viewer, viewer.SetSound(std::string(arguments.String("event")), std::move(sound)));
}

Reply RemoveSound(Viewer& viewer, const Shell::Arguments& arguments) {
    return StatusOf(viewer, viewer.RemoveSound(arguments.String("event")));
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
        writer.Key("unsaved");
        writer.Bool(viewer.Unsaved());
    });
}

} // namespace
} // namespace handlers

void AddOperations(OperationTable& table) {
    table.Add({.name = "model.info",
               .description = "Describe a model (nodes, meshes, materials, clips) or a document (its clips checked "
                              "against their models, its sounds, the files it names that are not there).",
               .parameters = {Positional("file", "The model (.fbx) or document (.json); only read")},
               .effect = Effect::ReadOnly},
              &handlers::Info);
    table.Add({.name = "model.roundtrip",
               .description = "Read a document, check it against its models and write it again in memory: whether "
                              "the text comes back byte for byte.",
               .parameters = {Positional("document", "The document (.json); only read")},
               .effect = Effect::ReadOnly},
              &handlers::Roundtrip);
    table.Add({.name = "model.open",
               .description = "Open a document (.json) or a model (.fbx).",
               .parameters = {Required("path", ValueShape::String(), "The document or model")},
               .effect = Effect::ChangesState},
              &handlers::Open);
    table.Add({.name = "model.new",
               .description = "An empty document, not saved anywhere.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &handlers::New);
    table.Add({.name = "model.save",
               .description = "Save the document: to its own file (refused when the file changed since it was opened "
                              "or saved), or to path, which is then its file.",
               .parameters = {Optional("path", ValueShape::String(), "Where to save (default: the document's file)")},
               .effect = Effect::WritesOutside},
              &handlers::Save);
    table.Add({.name = "model.select_clip",
               .description = "Show a clip of the model shown, or its rest pose.",
               .parameters = {Optional("clip", ValueShape::String(), "The clip's name (default: the rest pose)")},
               .effect = Effect::ChangesState},
              &handlers::SelectClip);
    table.Add({.name = "model.set_preview_mesh",
               .description = "Set the mesh model the clips are shown on, kept in the document.",
               .parameters = {Optional("path", ValueShape::String(), "The mesh model (.fbx) (default: none)")},
               .effect = Effect::ChangesState},
              &handlers::SetPreviewMesh);
    table.Add({.name = "model.add_event",
               .description = "Add an event to the clip shown.",
               .parameters = {Required("event", ValueShape::String(), "The event's name"),
                              Required("seconds", ValueShape::Number(0.0), "Its time in the clip")},
               .effect = Effect::ChangesState},
              &handlers::AddEvent);
    table.Add({.name = "model.move_event",
               .description = "Move an event of the clip shown to another time.",
               .parameters = {Required("index", ValueShape::Integer(0), "The event, in order of time"),
                              Required("seconds", ValueShape::Number(0.0), "Its new time in the clip")},
               .effect = Effect::ChangesState},
              &handlers::MoveEvent);
    table.Add({.name = "model.rename_event",
               .description = "Rename an event of the clip shown.",
               .parameters = {Required("index", ValueShape::Integer(0), "The event, in order of time"),
                              Required("event", ValueShape::String(), "Its new name")},
               .effect = Effect::ChangesState},
              &handlers::RenameEvent);
    table.Add({.name = "model.remove_event",
               .description = "Remove an event of the clip shown.",
               .parameters = {Required("index", ValueShape::Integer(0), "The event, in order of time")},
               .effect = Effect::ChangesState},
              &handlers::RemoveEvent);
    table.Add({.name = "model.set_sound",
               .description = "Set the sound an event name plays.",
               .parameters = {Required("event", ValueShape::String(), "The event's name"),
                              Required("sound", ValueShape::String(), "The WAV (48000 Hz PCM16)"),
                              Optional("sync_seconds", ValueShape::Number(0.0),
                                       "How long before the event the sound starts (default: at the event)"),
                              Optional("gain", ValueShape::Number(0.0, kMaxGain), "The gain (default: 1)"),
                              Optional("group", ValueShape::String(), "The game's sound group (default: none)")},
               .effect = Effect::ChangesState},
              &handlers::SetSound);
    table.Add({.name = "model.remove_sound",
               .description = "Remove the sound of an event name.",
               .parameters = {Required("event", ValueShape::String(), "The event's name")},
               .effect = Effect::ChangesState},
              &handlers::RemoveSound);
    table.Add({.name = "model.undo",
               .description = "Undo the last change to the document.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &handlers::Undo);
    table.Add({.name = "model.redo",
               .description = "Redo the last change undone.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &handlers::Redo);
    table.Add({.name = "model.inspect",
               .description = "The document, the model and clip shown, the clip's events, the sounds, the files not "
                              "found and whether it is unsaved.",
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
    case DialogPurpose::OpenDocument:
    case DialogPurpose::OpenModel: return "model.open";
    case DialogPurpose::SaveDocumentAs: return "model.save";
    case DialogPurpose::PreviewMesh: return "model.set_preview_mesh";
    case DialogPurpose::Sound: return {};
    }
    return {};
}

std::string_view OperationForCommand(const std::string_view command) {
    if (command == "info") return "model.info";
    if (command == "roundtrip") return "model.roundtrip";
    return {};
}

} // namespace model_viewer
