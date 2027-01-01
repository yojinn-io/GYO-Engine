#include "editor/foundation/Play.hpp"

#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include <array>
#include <exception>
#include <system_error>
#include <utility>

namespace editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

// How often the game's answer is looked for.
constexpr std::chrono::milliseconds kLook{100};

} // namespace

std::string WritePlayRequest(const PlayRequest& request, const std::string& answer) {
    std::string text;
    Json::Writer writer(text, {.indent = 2, .lines = 1});
    writer.BeginObject();
    writer.Key("schema");
    writer.String("gyo.play_request");
    writer.Key("version");
    writer.Int(1);
    writer.Key("map");
    writer.String(request.map);
    writer.Key("at");
    writer.BeginArray();
    for (const double number : request.at) writer.Double(number);
    writer.EndArray();
    writer.Key("yaw");
    writer.Double(request.yaw);
    writer.Key("answer");
    writer.String(answer);
    if (request.timeLeft) {
        writer.Key("time_left");
        writer.Double(*request.timeLeft);
    }
    writer.EndObject();
    // Names from parsed JSON, a path from the OS layer and places in a map.
    const auto finished = writer.Finish();
    GYO_ASSERT(finished.has_value());
    return text += '\n';
}

Result<PlayAnswer> ParsePlayAnswer(const std::string_view text) {
    const auto document = detail::ReadFormat(text, "gyo.play_answer", "answer");
    if (!document) return Base::Err(document.error());
    const auto moved = document->Root().AsObject()->Find("moved");
    if (!moved || !moved->AsBool()) return Base::Err(detail::Invalid("does not say whether it began elsewhere", "moved"));
    return PlayAnswer{*moved->AsBool()};
}

Play::Play(Build build, PlayRequest request, std::string workFolder) {
    try {
        thread_ = std::thread([this, build = std::move(build), request = std::move(request), workFolder = std::move(workFolder)] {
            Run(build, request, workFolder);
        });
    } catch (const std::system_error& error) {
        news_.failed = Error::Make(ErrorCode::ProgramFailed, "no thread to play on", error.what());
        hasEnded_ = true;
    }
}

void Play::GiveUp() {
    const std::scoped_lock lock(mutex_);
    isGivenUp_ = true;
}

Play::~Play() {
    GiveUp();
    if (thread_.joinable()) thread_.join();
}

void Play::Run(const Build& build, const PlayRequest& request, const std::string& workFolder) {
    const std::string files = workFolder + "/" + UniqueName() + "-";
    const std::string question = files + "play.json";
    const std::string answer = files + "played.json";
    const detail::Litter litter({question, answer});
    Result<void> ended;
    try {
        ended = PlayToEnd(build, request, question, answer);
    } catch (const std::exception& error) { // out of memory: the document is still there to save
        ended = Base::Err(Error::Make(ErrorCode::ProgramFailed, "playing failed", error.what()));
    }
    const std::scoped_lock lock(mutex_);
    // One that was over before it was looked for.
    if (!std::exchange(answer_, {}).empty() && !news_.begun) {
        const auto text = ReadTextIfPresent(answer);
        const auto said = text && *text ? std::optional(ParsePlayAnswer(**text)) : std::nullopt;
        if (said && *said) news_.begun = **said;
        else if (said && ended) ended = Base::Err(said->error());
    }
    if (!ended) news_.failed = std::move(ended).error();
    hasEnded_ = true;
}

Result<void> Play::PlayToEnd(const Build& build, const PlayRequest& request, const std::string& question, const std::string& answer) {
    const auto game = build();
    if (!game) return Base::Err(game.error());
    const auto program = game->Main();
    if (!program) return Base::Err(Error::Make(ErrorCode::NotBuilt, "the build has no game to play", game->directory));
    if (IsGivenUp()) return {};
    if (!game->command.empty()) {
        if (auto updated = RunProgram(game->command); !updated) {
            const std::scoped_lock lock(mutex_);
            news_.notUpdated = std::move(updated).error();
        }
    }
    if (auto written = WriteTextReplacing(question, WritePlayRequest(request, answer)); !written) return written;
    {
        const std::scoped_lock lock(mutex_);
        if (isGivenUp_) return {};
        answer_ = answer;
    }
    const auto played = RunProgram(std::array{*program, std::string("--play"), question});
    if (!played) return Base::Err(played.error());
    return {};
}

bool Play::IsGivenUp() {
    const std::scoped_lock lock(mutex_);
    return isGivenUp_;
}

Play::News Play::Hear(const Clock::time_point now) {
    const std::scoped_lock lock(mutex_);
    const bool looks = !hasBegun_ && !answer_.empty() && (!looked_ || now - *looked_ >= kLook);
    if (looks) {
        looked_ = now;
        const auto text = ReadTextIfPresent(answer_);
        // One that cannot be read is said when the game is over.
        const auto said = text && *text ? std::optional(ParsePlayAnswer(**text)) : std::nullopt;
        if (said && *said) news_.begun = **said;
    }
    if (hasBegun_) news_.begun.reset();
    hasBegun_ |= news_.begun.has_value();
    isOver_ = hasEnded_;
    return std::exchange(news_, {});
}

} // namespace editor
