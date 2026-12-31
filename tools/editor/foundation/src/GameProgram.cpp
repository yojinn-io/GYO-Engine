#include "editor/foundation/GameProgram.hpp"

#include "editor/foundation/Files.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"
#include "engine/os/Files.hpp"
#include "engine/os/Process.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

namespace editor {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Os = GYO::Engine::OS;

constexpr std::int64_t kBakeVersion = 1;
constexpr std::string_view kInspect = "inspect";
constexpr std::string_view kMain = "main";
// Of what a program prints, which a game does as long as it is played.
constexpr std::size_t kMostPrinted = 8192;

// Where the repository keeps its builds, one folder each; none above the project.
std::optional<std::string> BuildsAbove(std::string folder) {
    while (true) {
        std::string builds = folder + "/build/target/_build";
        const auto status = Os::Files::Stat(builds);
        if (status && status->kind == Os::Files::FileKind::Directory) return builds;
        // A repository's root: a folder, or a file in a linked worktree.
        if (Os::Files::Stat(folder + "/.git")) return std::nullopt;
        const std::size_t slash = folder.find_last_of('/');
        if (slash == std::string::npos) return std::nullopt;
        folder.resize(slash);
    }
}

std::optional<std::string> ProgramOf(const GameBuild& build, const std::string_view role) {
    const auto program = build.programs.find(role);
    return program != build.programs.end() ? std::optional(program->second) : std::nullopt;
}

// These lists are there only when the game has something to say in them, and an older game does not know them.
Result<void> ReadUnread(const Json::ObjectView& root, std::vector<CheckAnswer::Unread>& unread) {
    if (!root.Find("unread")) return {};
    const auto all = detail::RequireArray(root, "unread", "");
    if (!all) return Base::Err(all.error());
    for (const Json::Value value : *all) {
        const auto object = value.AsObject();
        if (!object) return Base::Err(detail::Invalid("not an object", "unread"));
        CheckAnswer::Unread one{detail::StringOr(*object, "path"), {}, detail::StringOr(*object, "because")};
        if (auto read = detail::Optional(*object, "object", "unread", one.object); !read) return Base::Err(std::move(read).error());
        if (!Asset::IsRelativeContentPath(one.path) || !Asset::IsRelativeContentPath(one.because)) {
            return Base::Err(detail::Invalid("does not say which file, or because of which", "unread"));
        }
        unread.push_back(std::move(one));
    }
    return {};
}

// One of problems, or of notices: list is which.
Result<Problem> ReadProblem(const Json::Value& value, const std::string& list) {
    const auto object = value.AsObject();
    if (!object) return Base::Err(detail::Invalid("not an object", list));
    Problem problem;
    auto said = detail::RequireString(*object, "detail", list);
    if (!said) return Base::Err(std::move(said).error());
    problem.detail = std::move(*said);
    std::optional<std::string> path;
    std::optional<std::string> member;
    if (auto read = detail::Optional(*object, "path", list, path); !read) return Base::Err(std::move(read).error());
    if (auto read = detail::Optional(*object, "member", list, member); !read) return Base::Err(std::move(read).error());
    if (auto read = detail::Optional(*object, "object", list, problem.object); !read) return Base::Err(std::move(read).error());
    // An object's problem without its file, or a file spelled another way, would hold no save back.
    const bool named = path ? Asset::IsRelativeContentPath(*path) : !problem.object;
    if (!named) return Base::Err(detail::Invalid("not a content path", list + ".path"));
    problem.path = path.value_or("");
    problem.member = member.value_or("");
    if (const auto message = object->Find("message")) {
        LocalText sentence = detail::LocalTextOf(*message);
        if (sentence.Empty()) return Base::Err(detail::Invalid("not a sentence", list + ".message"));
        problem.message = std::move(sentence);
    } else {
        problem.message = Phrase{problem.object ? "check.game" : "check.file", {}};
    }
    return problem;
}

Result<void> ReadNotices(const Json::ObjectView& root, Problems& problems) {
    if (!root.Find("notices")) return {};
    const auto all = detail::RequireArray(root, "notices", "");
    if (!all) return Base::Err(all.error());
    for (const Json::Value value : *all) {
        auto notice = ReadProblem(value, "notices");
        if (!notice) return Base::Err(std::move(notice).error());
        // The editor's own words for a problem say that the game cannot read it, which is not so here.
        if (std::holds_alternative<Phrase>(notice->message)) return Base::Err(detail::Invalid("without a sentence", "notices"));
        notice->severity = Severity::Warning;
        problems.push_back(std::move(*notice));
    }
    return {};
}

Result<void> ReadUnlisted(const Json::ObjectView& root, std::vector<std::string>& unlisted) {
    if (!root.Find("unlisted")) return {};
    const auto all = detail::RequireArray(root, "unlisted", "");
    if (!all) return Base::Err(all.error());
    for (const Json::Value value : *all) {
        const auto path = value.AsString();
        if (!path || !Asset::IsRelativeContentPath(*path)) return Base::Err(detail::Invalid("not a content path", "unlisted"));
        unlisted.emplace_back(*path);
    }
    return {};
}

// Runs inspect with the arguments; the text it wrote to answer.
Result<std::string> Ask(const GameBuild& build, std::vector<std::string> arguments, const std::string& answer) {
    const auto program = build.Inspect();
    if (!program) {
        return Base::Err(Error::Make(ErrorCode::NotBuilt, "the build has no program that answers", build.directory));
    }
    arguments.insert(arguments.begin(), *program);
    const auto printed = RunProgram(arguments);
    if (!printed) return printed;
    auto text = ReadTextIfPresent(answer);
    if (!text) return Base::Err(std::move(text).error());
    if (!*text) return Base::Err(Error::Make(ErrorCode::ProgramFailed, "the game's program left no answer", *printed));
    return std::move(**text);
}

} // namespace

std::optional<std::string> GameBuild::Inspect() const { return ProgramOf(*this, kInspect); }

std::optional<std::string> GameBuild::Main() const { return ProgramOf(*this, kMain); }

Result<std::string> RunProgram(const std::span<const std::string> command) {
    std::string printed;
    bool isWhole = true;
    const auto keepEnd = [&](const std::size_t atMost) {
        if (printed.size() <= atMost) return;
        printed.erase(0, printed.size() - kMostPrinted);
        isWhole = false;
    };
    const auto ended = Os::Process::Run(command, [&](const std::string_view piece) {
        printed += piece;
        keepEnd(2 * kMostPrinted);
    });
    keepEnd(kMostPrinted);
    if (!isWhole) printed.erase(0, printed.find('\n') + 1); // from the beginning of a line; all of it when it is one line
    if (!ended) {
        const bool missing = ended.error().code == Os::OSErrorCode::NotFound;
        return Base::Err(Error::Make(missing ? ErrorCode::NotBuilt : ErrorCode::ProgramFailed, "the program did not start",
                                     Base::CauseDetail(ended.error(), command.empty() ? std::string() : command.front())));
    }
    if (ended->code != 0) {
        const std::string end = ended->code ? "exit status " + std::to_string(*ended->code) : "ended by a signal";
        return Base::Err(Error::Make(ErrorCode::ProgramFailed, "the program failed", end + "\n" + printed));
    }
    return printed;
}

std::string BakePath(const std::string& buildDirectory, const std::string& product) {
    return buildDirectory + "/content/" + product + "/bake.json";
}

Result<GameBuild> ReadBuild(const std::string& buildDirectory, const std::string& product) {
    const std::string path = BakePath(buildDirectory, product);
    const auto text = ReadTextIfPresent(path);
    if (!text) return Base::Err(text.error());
    if (!*text) return Base::Err(Error::Make(ErrorCode::NotBuilt, "the build directory has no content of the game", path));
    const auto document = Json::Parse(**text);
    const auto root = document ? document->Root().AsObject() : Json::JsonResult<Json::ObjectView>(Base::Err(document.error()));
    const auto version = root ? root->Find("version") : std::nullopt;
    if (!version || !version->AsInt64() || *version->AsInt64() != kBakeVersion) {
        return Base::Err(detail::Invalid("not a bake.json this editor reads", path));
    }
    GameBuild build;
    build.directory = buildDirectory;
    if (root->Find("programs")) {
        const auto programs = detail::RequireObject(*root, "programs", path);
        if (!programs) return Base::Err(programs.error());
        for (const Json::Member program : *programs) {
            const auto file = program.value.AsString();
            if (!file) return Base::Err(detail::Invalid("a program is not a path", path));
            build.programs.emplace(program.key, *file);
        }
    }
    if (const auto pack = root->Find("private_assets")) {
        const auto folder = pack->AsString();
        if (!folder || folder->empty()) return Base::Err(detail::Invalid("private_assets is not a path", path));
        build.privateAssets.emplace(*folder);
    }
    if (root->Find("command")) {
        const auto command = detail::RequireArray(*root, "command", path);
        if (!command) return Base::Err(command.error());
        for (const Json::Value word : *command) {
            const auto one = word.AsString();
            if (!one) return Base::Err(detail::Invalid("the command is not made of texts", path));
            build.command.emplace_back(*one);
        }
    }
    return build;
}

Result<GameBuild> ReadBuildToAsk(const std::string& buildDirectory, const std::string& product) {
    auto build = ReadBuild(buildDirectory, product);
    if (!build) return build;
    const auto program = build->Inspect();
    if (program && Os::Files::Stat(*program)) return build;
    return Base::Err(Error::Make(ErrorCode::NotBuilt, "the build has no program that answers", program.value_or(buildDirectory)));
}

Result<GameBuild> FindBuild(const std::string& projectFolder, const std::string& product) {
    std::optional<GameBuild> newest;
    std::chrono::nanoseconds newestTime{};
    std::string unread;
    const auto builds = BuildsAbove(projectFolder);
    const auto names = builds ? Os::Files::ListDirectory(*builds) : std::vector<std::string>{};
    if (names) {
        for (const std::string& name : *names) {
            // A build that is not configured, not built or not readable is not the one to ask.
            auto build = ReadBuild(*builds + "/" + name, product);
            if (!build && build.error().code != ErrorCode::NotBuilt) unread += "\n" + Base::Describe(build.error());
            if (!build || !build->Inspect()) continue;
            const auto status = Os::Files::Stat(*build->Inspect());
            if (!status || (newest && status->modifiedSinceUnixEpoch <= newestTime)) continue;
            newestTime = status->modifiedSinceUnixEpoch;
            newest = std::move(*build);
        }
    }
    if (newest) return std::move(*newest);
    return Base::Err(Error::Make(ErrorCode::NotBuilt, "no build of the game has a program that answers", projectFolder + unread));
}

bool CheckAnswer::Checked(const std::string_view path) const {
    return std::ranges::find(checked, path) != checked.end();
}

std::string WriteCheckRequest(const CheckRequest& request) {
    std::string text;
    Json::Writer writer(text, {.indent = 2, .lines = 1});
    writer.BeginObject();
    writer.Key("schema");
    writer.String("gyo.check_request");
    writer.Key("version");
    writer.Int(1);
    writer.Key("content");
    writer.String(request.content);
    writer.Key("replace");
    writer.BeginArray();
    for (const CheckRequest::Replacement& one : request.replace) {
        writer.BeginObject();
        writer.Key("path");
        writer.String(one.path);
        writer.Key("file");
        writer.String(one.file);
        writer.EndObject();
    }
    writer.EndArray();
    if (request.privateAssets) {
        writer.Key("private_assets");
        writer.String(*request.privateAssets);
    }
    writer.EndObject();
    // Paths come from the OS layer and from parsed JSON: UTF-8 both.
    const auto finished = writer.Finish();
    GYO_ASSERT(finished.has_value());
    return text += '\n';
}

Result<CheckAnswer> ParseCheckAnswer(const std::string_view text) {
    const auto document = detail::ReadFormat(text, "gyo.check_answer", "answer");
    if (!document) return Base::Err(document.error());
    const Json::ObjectView root = *document->Root().AsObject();
    const auto checked = detail::RequireArray(root, "checked", "");
    if (!checked) return Base::Err(checked.error());
    const auto problems = detail::RequireArray(root, "problems", "");
    if (!problems) return Base::Err(problems.error());
    CheckAnswer answer;
    for (const Json::Value value : *checked) {
        const auto path = value.AsString();
        if (!path) return Base::Err(detail::Invalid("not a path", "checked"));
        answer.checked.emplace_back(*path);
    }
    for (const Json::Value value : *problems) {
        auto problem = ReadProblem(value, "problems");
        if (!problem) return Base::Err(std::move(problem).error());
        answer.problems.push_back(std::move(*problem));
    }
    if (auto read = ReadNotices(root, answer.problems); !read) return Base::Err(std::move(read).error());
    if (auto read = ReadUnread(root, answer.unread); !read) return Base::Err(std::move(read).error());
    if (auto read = ReadUnlisted(root, answer.unlisted); !read) return Base::Err(std::move(read).error());
    return answer;
}

Result<CheckAnswer> CheckGame(const GameBuild& build, const std::string& content, const std::vector<Candidate>& candidates,
                              const std::string& workFolder) {
    // Checks may overlap, when an earlier one ran past its limit.
    const std::string files = workFolder + "/" + UniqueName() + "-";
    const std::string question = files + "check.json";
    const std::string answer = files + "answer.json";
    CheckRequest request{content, {}, build.privateAssets};
    std::vector<std::string> made{question, answer};
    for (const Candidate& candidate : candidates) {
        made.push_back(files + "candidate-" + std::to_string(request.replace.size()) + ".json");
        request.replace.push_back({candidate.path, made.back()});
    }
    const detail::Litter litter(std::move(made));
    for (std::size_t at = 0; at < candidates.size(); ++at) {
        if (auto written = WriteTextReplacing(request.replace[at].file, candidates[at].text); !written) return Base::Err(std::move(written).error());
    }
    if (auto written = WriteTextReplacing(question, WriteCheckRequest(request)); !written) {
        return Base::Err(std::move(written).error());
    }
    const auto said = Ask(build, {"check", question, answer}, answer);
    if (!said) return Base::Err(said.error());
    return ParseCheckAnswer(*said);
}

Result<std::string> DescribeGame(const GameBuild& build, const std::string& workFolder) {
    const std::string answer = workFolder + "/" + UniqueName() + "-description.json";
    const detail::Litter litter({answer});
    return Ask(build, {"describe", answer}, answer);
}

void CleanWork(const std::string& workFolder, const std::chrono::system_clock::time_point now) {
    const auto names = Os::Files::ListDirectory(workFolder);
    if (!names) return; // there was no question yet
    for (const std::string& name : *names) {
        const std::string path = workFolder + "/" + name;
        const auto status = Os::Files::Stat(path);
        // One that stays is only litter in the editor's own folder.
        if (status && now.time_since_epoch() - status->modifiedSinceUnixEpoch > std::chrono::hours(1)) static_cast<void>(Os::Files::RemoveFile(path));
    }
}

} // namespace editor
