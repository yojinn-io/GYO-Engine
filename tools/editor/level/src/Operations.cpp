#include "editor/level/Operations.hpp"

#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Settings.hpp"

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
    if (session.check) return Base::Err(Error::Make(ErrorCode::Busy, "the check before this one goes on"));
    auto written = session.level.Written();
    if (!written) return Base::Err(std::move(written).error());
    session.answer.reset();
    session.checked = session.level.StepNumber();
    session.check.emplace([ask = session.ask, candidate = std::move(*written)] { return ask({candidate}); }, kCheckLimit,
                          Session::Clock::now());
    return Said("");
}

Reply Save(Session& session, const Arguments&) {
    session.saved.reset();
    session.saving = session.level.StepNumber();
    if (auto begun = session.level.Save(session.plan, session.ask, Session::Clock::now()); !begun) return Base::Err(std::move(begun).error());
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
    table.Add({std::string(op::kRemove), "Take an object out.", {id}, Effect::ChangesState},
              [](Session& session, const Arguments& arguments) {
                  return Changed(session.level.Remove(IdOf(arguments)), IdOf(arguments), "removed");
              });
    table.Add({std::string(op::kCopy), "Place a copy of an object.", placed({id}), Effect::ChangesState},
              [](Session& session, const Arguments& arguments) {
                  return Made(session.level.Copy(IdOf(arguments), PlaceIn(arguments)), "copied to");
              });
    table.Add({std::string(op::kCheck), "Ask the game about the map as it is here.", {}, Effect::ReadOnly}, &Check);
    table.Add({std::string(op::kSave), "Save: into the game's file when the game takes it, or as a draft.", {}, Effect::WritesOutside}, &Save);
    return table;
}

void Print(std::ostream& out, const Problems& problems) {
    for (const Problem& problem : problems) {
        out << (problem.severity == Severity::Error ? "error" : "warning");
        if (!problem.path.empty()) out << ' ' << problem.path;
        if (problem.object) out << ' ' << *problem.object;
        if (!problem.member.empty()) out << ' ' << problem.member;
        out << ": " << problem.Message(AllWords(), Language::English);
        if (!problem.detail.empty()) out << " (" << problem.detail << ')';
        out << '\n';
    }
}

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
    if (check) {
        if (auto said = check->Poll(now)) {
            answer = std::move(said);
            if (check->Running()) late = std::move(check);
            check.reset();
        }
    }
    if (auto outcome = level.PollSave(now)) {
        if (*outcome && (*outcome)->answer) {
            checked = saving;
            // One about a step before it has nothing newer to say.
            if (check) late = std::exchange(check, std::nullopt);
        }
        saved = std::move(outcome);
    }
}

PendingSave::Ask AskGame(std::shared_ptr<const Project> project, const Workspace& workspace) {
    return [project = std::move(project), workspace](const std::vector<Candidate>& candidates) -> Result<CheckAnswer> {
        const auto build = BuildToAsk(*project, workspace);
        if (!build) return Base::Err(build.error());
        return CheckGame(*build, project->content, candidates, workspace.WorkFolder());
    };
}

Result<Session> OpenSession(const std::string& gameFolder, const std::string_view map, const std::string& userFolder, const PendingSave::Plan plan) {
    auto opened = OpenProject(gameFolder);
    if (!opened) return Base::Err(std::move(opened).error());
    const auto project = std::make_shared<const Project>(std::move(*opened));
    Workspace workspace(userFolder, project->description.product, project->folder);
    auto ask = AskGame(project, workspace);
    auto level = Level::Open(project, std::move(workspace), map);
    if (!level) return Base::Err(std::move(level).error());
    return Session{std::move(*level), std::move(ask), plan};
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
        const std::string& path = *session->level.Map().scene;
        if (!answer.Checked(path)) out << "the game did not get to " << path << '\n';
        return answer.Checked(path) && !HasErrorIn(own, path) && !HasErrorIn(answer.problems, path) ? 0 : 5;
    }
    if (session->saved) {
        if (!*session->saved) return Failed(err, session->saved->error(), 4);
        const SaveOutcome& saved = **session->saved;
        Print(out, session->level.Check());
        if (saved.answer && *saved.answer) Print(out, (*saved.answer)->problems);
        for (const auto& [path, other] : session->level.SavedToo()) {
            out << path << ": " << (other ? AllWords().Text(other->why, Language::English) : Base::Describe(other.error())) << '\n';
        }
        out << AllWords().Text(saved.why, Language::English) << '\n';
        const bool allWritten = std::ranges::all_of(session->level.SavedToo(), [](const auto& other) { return other.second.has_value(); });
        if (!allWritten) return 4;
        if (saved.state == SaveState::Saved) return !saved.answer || *saved.answer ? 0 : 5;
        out << "the draft is " << session->level.DraftPath() << '\n';
        return 5;
    }
    return 0;
}

} // namespace editor::level
