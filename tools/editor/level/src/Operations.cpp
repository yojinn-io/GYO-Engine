#include "editor/level/Operations.hpp"

#include "editor/foundation/Settings.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/CommandLine.hpp"
#include "engine/shell/ObjectText.hpp"

#include <algorithm>
#include <ostream>
#include <thread>
#include <utility>

namespace editor::level {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;
using Shell::Arguments;
using Shell::Effect;
using Shell::Positional;
using Shell::ValueShape;
using Reply = Result<Shell::Reply>;

using namespace arg;

template <class Write>
Reply Answer(std::string text, Write&& write) {
    auto data = Shell::ObjectText(std::forward<Write>(write));
    if (!data) return Base::Err(Error::Make(ErrorCode::InvalidFormat, "the reply cannot be written", Base::Describe(data.error())));
    return Shell::Reply{std::move(text), std::move(*data)};
}

Reply Said(std::string text) {
    return Shell::Reply{std::move(text), {}};
}

std::uint64_t IdOf(const Arguments& arguments) {
    return static_cast<std::uint64_t>(arguments.Integer(kId));
}

Placement PlaceIn(const Arguments& arguments) {
    Placement place;
    for (std::size_t axis = 0; axis < place.at.size(); ++axis) place.at[axis] = arguments.Number(kAt[axis]);
    if (arguments.Has(kYaw)) place.yaw = arguments.Number(kYaw);
    return place;
}

// What a change answers: the object it made, changed or took out.
Reply Changed(const Result<void>& done, const std::uint64_t id, const std::string_view what) {
    if (!done) return Base::Err(done.error());
    return Answer(std::string(what) + " " + std::to_string(id) + "\n", [&](Json::Writer& writer) {
        writer.Key(kId);
        writer.Uint(id);
    });
}

Reply Made(const Result<std::uint64_t>& id, const std::string_view what) {
    if (!id) return Base::Err(id.error());
    return Changed({}, *id, what);
}

// What a change of links answers beside the object: what else it did.
Reply Relinked(const Result<LinkNote>& done, const std::uint64_t id, std::string text) {
    if (!done) return Base::Err(done.error());
    text += '\n';
    if (done->joins) text += "all of them have the state of " + std::to_string(*done->joins) + " now\n";
    if (done->gone > 0) text += "links that went: " + std::to_string(done->gone) + "\n";
    if (done->usualGone) text += "used, " + std::to_string(done->usualGone->of) + " no longer does " + done->usualGone->action + "\n";
    for (const LinkNote::Usual& usual : done->usualBack) text += "used, " + std::to_string(usual.of) + " does " + usual.action + " again\n";
    return Answer(std::move(text), [&](Json::Writer& writer) {
        const auto write = [&](const LinkNote::Usual& usual) {
            writer.BeginObject();
            writer.Key("of");
            writer.Uint(usual.of);
            writer.Key("action");
            writer.String(usual.action);
            writer.EndObject();
        };
        writer.Key(kId);
        writer.Uint(id);
        writer.Key("links_gone");
        writer.Uint(done->gone);
        if (done->joins) {
            writer.Key("joins");
            writer.Uint(*done->joins);
        }
        if (done->usualGone) {
            writer.Key("usual_gone");
            write(*done->usualGone);
        }
        writer.Key("usual_back");
        writer.BeginArray();
        for (const LinkNote::Usual& usual : done->usualBack) write(usual);
        writer.EndArray();
    });
}

Reply Connect(Session& session, const Arguments& arguments) {
    const std::uint64_t from = IdOf(arguments);
    const auto to = static_cast<std::uint64_t>(arguments.Integer(kTo));
    std::optional<LinkAct> act;
    if (arguments.Has(kEvent) != arguments.Has(kAction)) {
        return Base::Err(Error::Make(ErrorCode::CannotConnect, "an event and an action go together", std::to_string(from)));
    }
    if (arguments.Has(kEvent)) act = LinkAct{std::string(arguments.String(kEvent)), std::string(arguments.String(kAction))};
    return Relinked(session.level.Connect(from, to, act), from, "connected " + std::to_string(from) + " to " + std::to_string(to));
}

Reply List(Session& session, const Arguments&) {
    std::string text;
    for (const auto& object : session.level.Objects().objects) {
        text += std::to_string(object->Id()) + " " + object->Kind();
        const Kind* kind = session.level.Game().description.FindKind(object->Kind());
        if (kind == nullptr) text += " (not in the game's description)";
        if (const auto place = kind == nullptr ? std::nullopt : PlaceOf(*kind, object->Data())) {
            for (const double number : place->at) {
                text += ' ';
                Json::Writer(text).Double(number);
            }
        }
        text += '\n';
    }
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("objects");
        writer.BeginArray();
        for (const auto& object : session.level.Objects().objects) Json::WriteValue(writer, object->Root());
        writer.EndArray();
    });
}

Reply Get(Session& session, const Arguments& arguments) {
    const auto object = session.level.Objects().Find(IdOf(arguments));
    if (!object) return Base::Err(Error::Make(ErrorCode::Unknown, "the map has no such object", std::to_string(IdOf(arguments))));
    return Shell::Reply{object->Text() + "\n", object->Text()};
}

Reply Check(Session& session, const Arguments&) {
    auto written = session.level.Written();
    if (!written) return Base::Err(std::move(written).error());
    if (auto begun = session.check.Begin(session.ask, {std::move(*written)}, Session::Clock::now()); !begun) return Base::Err(std::move(begun).error());
    session.answer.reset();
    session.checked = session.level.StepNumber();
    return Said("");
}

Reply Save(Session& session, const Arguments&) {
    GYO_ASSERT(session.save.has_value()); // a window does not call it
    session.saved.reset();
    session.saving = session.level.StepNumber();
    Savable* const part = &session.level;
    if (auto begun = session.save->Begin({&part, 1}, session.ask, Session::Clock::now()); !begun) return Base::Err(std::move(begun).error());
    return Said("");
}

OperationTable MakeOperations() {
    const auto id = Positional(std::string(kId), "The object's id", ValueShape::Integer(1, static_cast<std::int64_t>(kMaxObjectId)));
    // Where a thing goes, after the parameters before it.
    const auto placed = [](std::vector<Shell::Parameter> parameters) {
        for (const std::string_view axis : kAt) parameters.push_back(Positional(std::string(axis), "In metres", ValueShape::Number()));
        parameters.push_back(Shell::Optional(std::string(kYaw), ValueShape::Number(), "Its direction in radians: 0 is +Z, a quarter turn +X"));
        return parameters;
    };
    OperationTable table;
    table.Add({std::string(op::kList), "The objects in the map.", {}, Effect::ReadOnly}, &List);
    table.Add({std::string(op::kGet), "One object, as the file has it.", {id}, Effect::ReadOnly}, &Get);
    table.Add({std::string(op::kAdd), "Place a new thing.", placed({Positional(std::string(kKind), "A kind of the game's description")}),
               Effect::ChangesState},
              [](Session& session, const Arguments& arguments) {
                  return Made(session.level.Add(arguments.String(kKind), PlaceIn(arguments)), "added");
              });
    table.Add({std::string(op::kSet), "Set a field of an object.",
               {id, Positional(std::string(kField), "The field; '.' goes into a group"),
                Positional(std::string(kValue), "The value as JSON: 6, '\"crate\"' (a text in quotes), null to take it out")},
               Effect::ChangesState},
              [](Session& session, const Arguments& arguments) {
                  return Changed(session.level.Set(IdOf(arguments), arguments.String(kField), arguments.String(kValue)), IdOf(arguments),
                                 "changed");
              });
    table.Add({std::string(op::kMove), "Move an object; without --yaw it keeps its direction.", placed({id}), Effect::ChangesState},
              [](Session& session, const Arguments& arguments) {
                  return Changed(session.level.Move(IdOf(arguments), PlaceIn(arguments)), IdOf(arguments), "moved");
              });
    table.Add({std::string(op::kRemove), "Take an object out, and every link of it.", {id}, Effect::ChangesState},
              [](Session& session, const Arguments& arguments) {
                  const std::uint64_t taken = IdOf(arguments);
                  return Relinked(session.level.Remove(taken), taken, "removed " + std::to_string(taken));
              });
    table.Add({std::string(op::kCopy), "Place a copy of an object.", placed({id}), Effect::ChangesState},
              [](Session& session, const Arguments& arguments) {
                  return Made(session.level.Copy(IdOf(arguments), PlaceIn(arguments)), "copied to");
              });
    table.Add({std::string(op::kConnect), "Connect two objects: always in the same state, or with --event and --action, one does something when something happens to the other.",
               {id, Positional(std::string(kTo), "The other object's id", ValueShape::Integer(1, static_cast<std::int64_t>(kMaxObjectId))),
                Shell::Optional(std::string(kEvent), ValueShape::String(), "What happens to the first: an event of its kind"),
                Shell::Optional(std::string(kAction), ValueShape::String(), "What the other then does: an action of its kind")},
               Effect::ChangesState}, &Connect);
    table.Add({std::string(op::kDisconnect), "Take a link out.",
               {id, Positional(std::string(kLink), "The member that says it: state, or on.turned_on[0]")}, Effect::ChangesState},
              [](Session& session, const Arguments& arguments) {
                  const std::uint64_t from = IdOf(arguments);
                  const std::string at(arguments.String(kLink));
                  return Relinked(session.level.Disconnect(from, at), from, "disconnected " + std::to_string(from) + " " + at);
              });
    table.Add({std::string(op::kCheck), "Ask the game about the map as it is here.", {}, Effect::ReadOnly}, &Check);
    table.Add({std::string(op::kSave), "Save: into the game's file when the game takes it, or as a draft.", {}, Effect::WritesOutside}, &Save);
    return table;
}

void Print(std::ostream& out, const Problems& problems) { editor::Print(out, problems, AllWords()); }

int Failed(std::ostream& err, const Error& error, const int status) {
    err << "error: " << Base::Describe(error) << '\n';
    return status;
}

void Wait(Session& session) {
    while (session.Waiting()) {
        session.Poll(Session::Clock::now());
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

} // namespace

void Session::Poll(const Clock::time_point now) {
    if (auto said = check.Poll(now)) answer = std::move(said);
    Savable* const part = &level;
    auto outcomes = save ? save->Poll({&part, 1}, now) : std::nullopt;
    if (!outcomes) return;
    all = std::move(*outcomes);
    saved = level.OutcomeIn(all);
    if (!*saved || !(*saved)->answer) return;
    checked = saving;
    check.GiveUp(); // one about a step before it has nothing newer to say
}

Result<Session> OpenSession(const std::string& gameFolder, const std::string_view map, const std::string& userFolder, const PendingSave::Plan plan) {
    auto opened = OpenProject(gameFolder);
    if (!opened) return Base::Err(std::move(opened).error());
    const auto project = std::make_shared<const Project>(std::move(*opened));
    Workspace workspace(userFolder, project->description.product, project->folder, project->content);
    auto ask = AskGame(project, workspace);
    auto level = Level::Open(project, workspace, map);
    if (!level) return Base::Err(std::move(level).error());
    return Session{std::move(*level), std::move(ask), SharedSave(project, std::move(workspace), plan)};
}

const OperationTable& Operations() {
    static const OperationTable table = MakeOperations();
    return table;
}

std::string CommandsHelp() {
    std::string text;
    for (const Shell::OperationInfo& info : Operations().Infos()) {
        const std::string words = Shell::Usage(info);
        text += "  gyo_editor " + info.name + " <game folder> <map>" + (words.empty() ? "" : " " + words) + "\n      " + info.description + "\n";
    }
    return text;
}

int RunCommand(const std::span<const std::string> words, const std::string& userFolder, const PendingSave::Plan plan, std::ostream& out,
               std::ostream& err) {
    const Shell::OperationInfo* info = words.empty() ? nullptr : Operations().Find(words[0]);
    if (info == nullptr || words.size() < 3) {
        err << "error: not a command, a game folder and a map\n";
        return 2;
    }
    const auto arguments = Shell::ArgumentsFromCommandLine(*info, words.subspan(3));
    if (!arguments) {
        err << "error: " << Base::Describe(arguments.error()) << '\n';
        return 2;
    }
    auto session = OpenSession(words[1], words[2], userFolder, plan);
    if (!session) return Failed(err, session.error(), 3);
    Print(err, session->level.Game().problems);
    if (session->level.WhereKept() == KeptIn::Draft) err << "this is the draft, which the game does not read yet\n";
    const auto call = [&](const std::string_view name, const std::string_view values) -> int {
        const auto called = Operations().CallText(*session, name, values);
        if (!called) {
            err << "error: " << Base::Describe(called.error()) << '\n';
            return 2;
        }
        if (!*called) return Failed(err, called->error(), 4);
        out << (*called)->text;
        return 0;
    };
    if (const int status = call(info->name, *arguments); status != 0) return status;
    if (info->effect == Effect::ChangesState) {
        if (const int status = call(op::kSave, "{}"); status != 0) return status;
    }
    Wait(*session);
    if (session->answer) {
        const Problems own = session->level.Check();
        Print(out, own);
        if (!*session->answer) return Failed(err, session->answer->error(), 5);
        const CheckAnswer& answer = **session->answer;
        Print(out, answer.problems);
        Print(out, answer.warnings);
        const std::string& path = *session->level.Map().scene;
        if (!answer.Checked(path)) out << "the game did not get to " << path << '\n';
        return answer.Checked(path) && !HasErrorIn(own, path) && !HasErrorIn(answer.problems, path) ? 0 : 5;
    }
    if (session->saved) {
        if (!*session->saved) return Failed(err, session->saved->error(), 4);
        const SaveOutcome& saved = **session->saved;
        Print(out, session->level.Check());
        if (saved.answer && *saved.answer) {
            Print(out, (*saved.answer)->problems);
            Print(out, (*saved.answer)->warnings);
        }
        for (const auto& [path, other] : session->all) {
            if (path == *session->level.Map().scene) continue;
            out << path << ": " << (other ? AllWords().Text(other->why, Language::English) : Base::Describe(other.error())) << '\n';
        }
        out << AllWords().Text(saved.why, Language::English) << '\n';
        const bool allWritten = std::ranges::all_of(session->all, [](const auto& one) { return one.second.has_value(); });
        if (!allWritten) return 4;
        if (saved.state == SaveState::Saved) return !saved.answer || *saved.answer ? 0 : 5;
        out << "the draft is " << session->level.DraftPath() << '\n';
        return 5;
    }
    return 0;
}

} // namespace editor::level
