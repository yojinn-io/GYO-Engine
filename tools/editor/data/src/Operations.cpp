#include "editor/data/Operations.hpp"

#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/Settings.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/CommandLine.hpp"
#include "engine/shell/ObjectText.hpp"

#include <algorithm>
#include <ostream>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>

namespace editor::data {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;
using Shell::Arguments;
using Shell::Effect;
using Shell::Positional;
using Shell::ValueShape;
using Reply = Result<Shell::Reply>;

template <class Write>
Reply Answer(std::string text, Write&& write) {
    auto data = Shell::ObjectText(std::forward<Write>(write));
    if (!data) return Base::Err(Error::Make(ErrorCode::InvalidFormat, "the reply cannot be written", Base::Describe(data.error())));
    return Shell::Reply{std::move(text), std::move(*data)};
}

Result<Entry> RecordOf(const Session& session, const Arguments& arguments) {
    return session.documents.Find(arguments.String(arg::kKind), arguments.String(arg::kRecord));
}

std::optional<std::size_t> PayerOf(const Arguments& arguments) {
    if (!arguments.Has(arg::kPayer)) return std::nullopt;
    return static_cast<std::size_t>(arguments.Integer(arg::kPayer));
}

// What a change answers: the file it is in, and where.
Reply Changed(Session& session, const Result<void>& done, const std::string_view what, const std::string& path, const std::string_view place) {
    if (!done) return Base::Err(done.error());
    session.changed = path;
    return Answer(std::string(what) + " " + path + (place.empty() ? "" : " " + std::string(place)) + "\n", [&](Json::Writer& writer) {
        writer.Key("path");
        writer.String(path);
        writer.Key("place");
        writer.String(place);
    });
}

Reply List(Session& session, const Arguments& arguments) {
    const std::string_view kind = arguments.String(arg::kKind);
    const auto* const entries = session.documents.All().Of(kind);
    if (entries == nullptr) return Base::Err(Error::Make(ErrorCode::Unknown, "the game has no such kind of data, or its index cannot be read", std::string(kind)));
    std::string text;
    for (const Entry& entry : *entries) text += (entry.id.empty() ? entry.name : entry.id) + " " + entry.path + "\n";
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("records");
        writer.BeginArray();
        for (const Entry& entry : *entries) writer.String(entry.id.empty() ? entry.name : entry.id);
        writer.EndArray();
    });
}

Reply Get(Session& session, const Arguments& arguments) {
    const auto record = RecordOf(session, arguments);
    if (!record) return Base::Err(record.error());
    return Shell::Reply{record->content->Text() + "\n", record->content->Text()};
}

Reply ChancesOf(Session& session, const Arguments& arguments) {
    const auto record = RecordOf(session, arguments);
    if (!record) return Base::Err(record.error());
    const auto chances = session.documents.ChancesOf(record->path, arguments.String(arg::kList));
    if (!chances) return Base::Err(chances.error());
    std::string text;
    for (std::size_t at = 0; at < chances->size(); ++at) {
        text += std::to_string(at) + " ";
        Json::Writer(text).Double((*chances)[at]);
        text += '\n';
    }
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("chances");
        writer.BeginArray();
        for (const double chance : *chances) writer.Double(chance);
        writer.EndArray();
    });
}

Reply Set(Session& session, const Arguments& arguments) {
    const auto record = RecordOf(session, arguments);
    if (!record) return Base::Err(record.error());
    const std::string_view field = arguments.String(arg::kField);
    return Changed(session, session.documents.Set(record->path, field, arguments.String(arg::kValue)), "changed", record->path, field);
}

Reply AddRow(Session& session, const Arguments& arguments) {
    const auto record = RecordOf(session, arguments);
    if (!record) return Base::Err(record.error());
    const auto row = session.documents.AddRow(record->path, arguments.String(arg::kList),
                                              arguments.Has(arg::kValue) ? std::optional(std::string(arguments.String(arg::kValue))) : std::nullopt,
                                              arguments.Has(arg::kChance) ? std::optional(arguments.Number(arg::kChance)) : std::nullopt);
    if (!row) return Base::Err(row.error());
    return Changed(session, {}, "added", record->path, *row);
}

Reply RemoveRow(Session& session, const Arguments& arguments) {
    const auto record = RecordOf(session, arguments);
    if (!record) return Base::Err(record.error());
    const std::string_view row = arguments.String(arg::kRow);
    return Changed(session, session.documents.RemoveRow(record->path, row), "removed", record->path, row);
}

Reply SetChance(Session& session, const Arguments& arguments) {
    const auto record = RecordOf(session, arguments);
    if (!record) return Base::Err(record.error());
    const std::string_view row = arguments.String(arg::kRow);
    return Changed(session, session.documents.SetChance(record->path, row, arguments.Number(arg::kChance), PayerOf(arguments)), "changed", record->path, row);
}

Reply Copy(Session& session, const Arguments& arguments) {
    const auto record = RecordOf(session, arguments);
    if (!record) return Base::Err(record.error());
    const auto path = session.documents.Copy(*record, arguments.String(arg::kNewId));
    if (!path) return Base::Err(path.error());
    return Changed(session, {}, "copied to", *path, {});
}

Reply Remove(Session& session, const Arguments& arguments) {
    const auto record = RecordOf(session, arguments);
    if (!record) return Base::Err(record.error());
    return Changed(session, session.documents.Remove(*record), "removed", record->path, {});
}

Reply Check(Session& session, const Arguments&) {
    if (auto begun = session.check.Begin(session.ask, session.documents.Changed(), Session::Clock::now()); !begun) return Base::Err(std::move(begun).error());
    session.answer.reset();
    return Shell::Reply{};
}

Reply Save(Session& session, const Arguments&) {
    GYO_ASSERT(session.save.has_value()); // a window does not call it
    session.saved.reset();
    Savable* const part = &session.documents;
    if (auto begun = session.save->Begin({&part, 1}, session.ask, Session::Clock::now()); !begun) return Base::Err(std::move(begun).error());
    return Shell::Reply{};
}

OperationTable MakeOperations() {
    const auto kind = Positional(std::string(arg::kKind), "A kind of data of the game's description");
    const auto record = Positional(std::string(arg::kRecord), "Its id, or its file as the index has it");
    const auto list = Positional(std::string(arg::kList), "The list, as pools[0].entries");
    const auto row = Positional(std::string(arg::kRow), "The row, as pools[0].entries[2]");
    const auto payer = Shell::Optional(std::string(arg::kPayer), ValueShape::Integer(0), "The number of the row that alone gives or gets the chance");
    const std::string json = "as JSON: 6, '\"nails\"' (a text in quotes)";
    OperationTable table;
    table.Add({std::string(op::kList), "The records of a kind.", {kind}, Effect::ReadOnly}, &List);
    table.Add({std::string(op::kGet), "One record, as it is here: its draft when it has one.", {kind, record}, Effect::ReadOnly}, &Get);
    table.Add({std::string(op::kChances), "The chance of each row of a list, 0 to 1.", {kind, record, list}, Effect::ReadOnly}, &ChancesOf);
    table.Add({std::string(op::kSet), "Set a field of a record.",
               {kind, record, Positional(std::string(arg::kField), "The field, as pools[0].entries[2].item"),
                Positional(std::string(arg::kValue), "The value " + json + ", null to take it out")},
               Effect::ChangesState},
              &Set);
    table.Add({std::string(op::kAddRow), "Add a row at the end of a list.",
               {kind, record, list, Shell::Optional(std::string(arg::kValue), ValueShape::String(), "The row " + json + "; without it what a new one starts with"),
                Shell::Optional(std::string(arg::kChance), ValueShape::Number(0.0, 1.0), "Its chance where one is picked by chance; 0.1 without it")},
               Effect::ChangesState},
              &AddRow);
    table.Add({std::string(op::kRemoveRow), "Take a row out of a list; its chance goes to the others.", {kind, record, row}, Effect::ChangesState},
              &RemoveRow);
    table.Add({std::string(op::kSetChance), "Set the chance of a row; the others change in proportion.",
               {kind, record, row, Positional(std::string(arg::kChance), "0 to 1", ValueShape::Number(0.0, 1.0)), payer}, Effect::ChangesState},
              &SetChance);
    table.Add({std::string(op::kCopy), "A new record that begins as this one.",
               {kind, record, Positional(std::string(arg::kNewId), "The id of the new one")}, Effect::ChangesState},
              &Copy);
    table.Add({std::string(op::kRemove), "Take a record nothing uses out of the game, and its file.", {kind, record}, Effect::ChangesState}, &Remove);
    table.Add({std::string(op::kCheck), "Ask the game about the data as it is here.", {}, Effect::ReadOnly}, &Check);
    table.Add({std::string(op::kSave), "Save: into the game's files what the game takes, the rest as drafts.", {}, Effect::WritesOutside}, &Save);
    return table;
}

int Failed(std::ostream& err, const std::string& what, const int status) {
    err << "error: " << what << '\n';
    return status;
}

int Checked(const Session& session, std::ostream& out, std::ostream& err) {
    const Problems own = session.documents.Check();
    Print(out, own, AllWords());
    if (!*session.answer) return Failed(err, Base::Describe(session.answer->error()), 5);
    const CheckAnswer& answer = **session.answer;
    Print(out, answer.problems, AllWords());
    Print(out, answer.warnings, AllWords());
    bool isRead = answer.unread.empty();
    for (const CheckAnswer::Unread& one : answer.unread) out << "the game did not get to " << one.path << '\n';
    for (const Candidate& one : session.documents.Changed()) {
        if (answer.Checked(one.path)) continue;
        out << "the game did not read " << one.path << '\n';
        isRead = false;
    }
    const auto isError = [](const Problem& one) { return one.severity == Severity::Error; };
    return isRead && std::ranges::none_of(own, isError) && std::ranges::none_of(answer.problems, isError) ? 0 : 5;
}

// asked: the file the command was about; none: all of them. The drafts that were there and are still do not make another
// one that failed.
int Saved(const Session& session, const std::optional<std::string>& asked, std::ostream& out) {
    Print(out, session.documents.Check(), AllWords());
    int status = 0;
    std::set<std::string> said; // one answer may be about several files
    for (const auto& [path, ended] : *session.saved) {
        out << path << ": " << (ended ? AllWords().Text(ended->why, Language::English) : Base::Describe(ended.error())) << '\n';
        if (!ended) {
            status = 4;
            continue;
        }
        Print(out, ended->problems, AllWords());
        const bool isUnanswered = ended->answer && !*ended->answer;
        if (ended->answer && !isUnanswered) {
            std::ostringstream warnings;
            Print(warnings, (*ended->answer)->warnings, AllWords());
            if (said.insert(warnings.str()).second) out << warnings.str();
        }
        if (isUnanswered) out << path << ": " << Base::Describe(ended->answer->error()) << '\n';
        const bool isItsOwn = !asked || path == *asked;
        if (status == 0 && isItsOwn && (ended->state != SaveState::Saved || isUnanswered)) status = 5;
    }
    return status;
}

} // namespace

void Session::Poll(const Clock::time_point now) {
    if (auto said = check.Poll(now)) answer = std::move(said);
    Savable* const part = &documents;
    if (auto outcomes = save ? save->Poll({&part, 1}, now) : std::nullopt) saved = std::move(outcomes);
}

Result<Session> OpenSession(const std::string& gameFolder, const std::string& userFolder, const PendingSave::Plan plan) {
    auto opened = OpenProject(gameFolder);
    if (!opened) return Base::Err(std::move(opened).error());
    const auto project = std::make_shared<const Project>(std::move(*opened));
    Workspace workspace(userFolder, project->description.product, project->folder, project->content);
    auto ask = AskGame(project, workspace);
    return Session{Documents::Open(project, workspace), std::move(ask), SharedSave(project, std::move(workspace), plan)};
}

const OperationTable& Operations() {
    static const OperationTable table = MakeOperations();
    return table;
}

std::string CommandsHelp() {
    std::string text;
    for (const Shell::OperationInfo& info : Operations().Infos()) {
        const std::string words = Shell::Usage(info);
        text += "  gyo_editor " + info.name + " <game folder>" + (words.empty() ? "" : " " + words) + "\n      " + info.description + "\n";
    }
    return text;
}

int RunCommand(const std::span<const std::string> words, const std::string& userFolder, const PendingSave::Plan plan, std::ostream& out,
               std::ostream& err) {
    const Shell::OperationInfo* const info = words.empty() ? nullptr : Operations().Find(words[0]);
    if (info == nullptr || words.size() < 2) return Failed(err, "not a command and a game folder", 2);
    const auto arguments = Shell::ArgumentsFromCommandLine(*info, words.subspan(2));
    if (!arguments) return Failed(err, Base::Describe(arguments.error()), 2);
    auto session = OpenSession(words[1], userFolder, plan);
    if (!session) return Failed(err, Base::Describe(session.error()), 3);
    Print(err, session->documents.All().Game().problems, AllWords());
    Print(err, session->documents.DraftsLeft(), AllWords());
    for (const std::string& path : session->documents.Drafted()) err << path << " is the draft, which the game does not read yet\n";
    const auto call = [&](const std::string_view name, const std::string_view values) -> int {
        const auto called = Operations().CallText(*session, name, values);
        if (!called) return Failed(err, Base::Describe(called.error()), 2);
        if (!*called) return Failed(err, Base::Describe(called->error()), 4);
        out << (*called)->text;
        return 0;
    };
    if (const int status = call(info->name, *arguments); status != 0) return status;
    std::optional<std::string> asked;
    if (info->effect == Effect::ChangesState) {
        asked = session->changed;
        if (const int status = call(op::kSave, "{}"); status != 0) return status;
    }
    while (session->Waiting()) {
        session->Poll(Session::Clock::now());
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (session->answer) return Checked(*session, out, err);
    return session->saved ? Saved(*session, asked, out) : 0;
}

} // namespace editor::data
