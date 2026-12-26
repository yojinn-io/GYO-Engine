#include "editor/foundation/GameProgram.hpp"

#include "editor/foundation/Files.hpp"

#include "JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"
#include "engine/os/Files.hpp"
#include "engine/os/Process.hpp"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Os = GYO::Engine::OS;

constexpr std::int64_t kBakeVersion = 1;
constexpr std::string_view kInspect = "inspect";

std::string BakePath(const std::string& buildDirectory, const std::string& product) {
    return buildDirectory + "/content/" + product + "/bake.json";
}

// Where the repository keeps its builds, one folder each; none above the project.
std::optional<std::string> BuildsAbove(std::string folder) {
    while (true) {
        std::string builds = folder + "/build/target/_build";
        const auto status = Os::Files::Stat(builds);
        if (status && status->kind == Os::Files::FileKind::Directory) return builds;
        const std::size_t slash = folder.find_last_of('/');
        if (slash == std::string::npos) return std::nullopt;
        folder.resize(slash);
    }
}

// Files of one question: checks may overlap, when an earlier one ran past its limit.
std::string WorkFile(const std::string& workFolder, const std::string_view name) {
    static std::atomic<std::uint64_t> next{0};
    const auto time = std::chrono::system_clock::now().time_since_epoch().count();
    return workFolder + "/" + std::to_string(time) + "-" + std::to_string(next++) + "-" + std::string(name);
}

// Removes the files of a question when it is over. What stays is only litter in the editor's own folder.
class Litter final {
public:
    explicit Litter(std::vector<std::string> paths) : paths_(std::move(paths)) {}
    Litter(const Litter&) = delete;
    Litter& operator=(const Litter&) = delete;
    ~Litter() {
        for (const std::string& path : paths_) static_cast<void>(RemoveIfPresent(path));
    }

private:
    std::vector<std::string> paths_;
};

// Runs inspect with the arguments; the text it wrote to answer.
Result<std::string> Ask(const GameBuild& build, std::vector<std::string> arguments, const std::string& answer) {
    const auto program = build.programs.find(kInspect);
    if (program == build.programs.end()) {
        return Base::Err(Error::Make(ErrorCode::NotBuilt, "the build has no program that answers", build.directory));
    }
    // The program writes the answer beside others of the editor's, whose folder it does not make.
    if (auto made = WriteTextReplacing(answer, ""); !made) return Base::Err(std::move(made).error());
    if (auto cleared = RemoveIfPresent(answer); !cleared) return Base::Err(std::move(cleared).error());
    arguments.insert(arguments.begin(), program->second);
    std::string printed;
    const auto ended = Os::Process::Run(arguments, [&](const std::string_view piece) { printed += piece; });
    if (!ended) {
        const bool missing = ended.error().code == Os::OSErrorCode::NotFound;
        return Base::Err(Error::Make(missing ? ErrorCode::NotBuilt : ErrorCode::ProgramFailed, "the game's program did not start",
                                     Base::CauseDetail(ended.error(), program->second)));
    }
    if (ended->code != 0) {
        const std::string end = ended->code ? "exit status " + std::to_string(*ended->code) : "ended by a signal";
        return Base::Err(Error::Make(ErrorCode::ProgramFailed, "the game's program failed", end + "\n" + printed));
    }
    auto text = ReadTextIfPresent(answer);
    if (!text) return Base::Err(std::move(text).error());
    if (!*text) return Base::Err(Error::Make(ErrorCode::ProgramFailed, "the game's program left no answer", printed));
    return std::move(**text);
}

} // namespace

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
    const auto command = detail::RequireArray(*root, "command", path);
    if (!command) return Base::Err(command.error());
    for (const Json::Value part : *command) {
        const auto word = part.AsString();
        if (!word) return Base::Err(detail::Invalid("the command is not texts", path));
        build.command.emplace_back(*word);
    }
    if (const auto programs = detail::RequireObject(*root, "programs", path)) {
        for (const Json::Member program : *programs) {
            const auto file = program.value.AsString();
            if (!file) return Base::Err(detail::Invalid("a program is not a path", path));
            build.programs.emplace(program.key, *file);
        }
    }
    return build;
}

Result<GameBuild> FindBuild(const std::string& projectFolder, const std::string& product) {
    std::optional<GameBuild> newest;
    std::chrono::nanoseconds newestTime{};
    const auto builds = BuildsAbove(projectFolder);
    const auto names = builds ? Os::Files::ListDirectory(*builds) : std::vector<std::string>{};
    if (names) {
        for (const std::string& name : *names) {
            // A build that is not configured, not built or not readable is not the one to ask.
            auto build = ReadBuild(*builds + "/" + name, product);
            if (!build || !build->programs.contains(kInspect)) continue;
            const auto status = Os::Files::Stat(build->programs.find(kInspect)->second);
            if (!status || (newest && status->modifiedSinceUnixEpoch <= newestTime)) continue;
            newestTime = status->modifiedSinceUnixEpoch;
            newest = std::move(*build);
        }
    }
    if (newest) return std::move(*newest);
    return Base::Err(Error::Make(ErrorCode::NotBuilt, "no build of the game has a program that answers", projectFolder));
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
        const auto object = value.AsObject();
        if (!object) return Base::Err(detail::Invalid("not an object", "problems"));
        Problem problem;
        auto said = detail::RequireString(*object, "detail", "problems");
        if (!said) return Base::Err(std::move(said).error());
        problem.detail = std::move(*said);
        problem.path = detail::StringOf(*object, "path").value_or("");
        problem.member = detail::StringOf(*object, "member").value_or("");
        if (object->Find("object")) {
            const auto id = detail::RequireUint(*object, "object", "problems");
            if (!id) return Base::Err(id.error());
            problem.object = *id;
        }
        const auto message = object->Find("message");
        LocalText sentence = message ? detail::LocalTextOf(*message) : LocalText{};
        if (sentence.Empty()) {
            problem.message = Phrase{problem.object ? "check.game" : "check.file", {}};
        } else {
            problem.message = std::move(sentence);
        }
        answer.problems.push_back(std::move(problem));
    }
    return answer;
}

Result<CheckAnswer> CheckGame(const GameBuild& build, const CheckRequest& request, const std::string& workFolder) {
    const std::string question = WorkFile(workFolder, "check.json");
    const std::string answer = WorkFile(workFolder, "answer.json");
    const Litter litter({question, answer});
    if (auto written = WriteTextReplacing(question, WriteCheckRequest(request)); !written) {
        return Base::Err(std::move(written).error());
    }
    const auto text = Ask(build, {"check", question, answer}, answer);
    if (!text) return Base::Err(text.error());
    return ParseCheckAnswer(*text);
}

struct BackgroundCheck::Shared final {
    std::mutex mutex;
    std::optional<Result<CheckAnswer>> answer;
};

BackgroundCheck::BackgroundCheck(std::function<Result<CheckAnswer>()> check, const Clock::time_point now)
    : shared_(std::make_shared<Shared>()), started_(now) {
    const auto put = [](Shared& shared, Result<CheckAnswer> answer) {
        const std::scoped_lock lock(shared.mutex);
        shared.answer.emplace(std::move(answer));
    };
    try {
        std::thread([to = shared_, ask = std::move(check), put] { put(*to, ask()); }).detach();
    } catch (const std::system_error& error) {
        put(*shared_, Base::Err(Error::Make(ErrorCode::ProgramFailed, "no thread to ask the game on", error.what())));
    }
}

std::optional<Result<CheckAnswer>> BackgroundCheck::Poll(const Clock::time_point now) {
    if (!shared_) return std::nullopt;
    std::optional<Result<CheckAnswer>> answer;
    {
        const std::scoped_lock lock(shared_->mutex);
        answer.swap(shared_->answer);
    }
    if (!answer && now - started_ >= kLimit) {
        answer.emplace(Base::Err(Error::Make(ErrorCode::TimedOut, "the game's check did not end in time")));
    }
    if (answer) shared_.reset();
    return answer;
}

} // namespace editor
