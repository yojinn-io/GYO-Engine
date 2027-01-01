#include "object_fps_pvp/client/PlayRequest.hpp"

#include "client/GameOrigin.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/client/LocalFiles.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "data/JsonFields.hpp"
#include "gyo/GameConfig.hpp"

#include "engine/json/Writer.hpp"
#include "engine/window/Window.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace J = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;
namespace W = GYO::Engine::Window;

namespace {

constexpr std::string_view kRequestSchema = "gyo.play_request";
constexpr std::string_view kAnswerSchema = "gyo.play_answer";
constexpr std::int64_t kPlayVersion = 1;

std::string NotEmpty(const J::ObjectView& object, const std::string_view name) {
    std::string text = data::String(data::Member(object, name), name);
    if (text.empty()) throw std::runtime_error(std::string(name) + " is empty");
    return text;
}

// The game screen's: the request the game is played for, and whether it has been answered (or its answer not written).
struct PlayAnswering final {
    static constexpr bool kInSummary = false;
    PlayRequest request;
    bool done = false;
};

// After every System that ends the game: what the game goes to before it was answered (its map did not load, the player's
// 中止) is not the tool's, so the window closes instead. A screen change would make the Frame World again, without the
// window's request.
K::SystemResult AnswerPlay(K::Res<ClientView> sim, K::Res<GameOrigin> origin, K::ResMut<PlayAnswering> play, K::ResMut<ScreenRequest> request,
                           K::ResMut<FrameNotes> notes, K::ResMut<W::WindowRequest> window) {
    if (play.Read().done) return {};
    if (request.Read().next) {
        request->next.reset();
        window->close = true;
        if (!notes.Read().map.empty()) notes->play = "the map did not load";  // why: FrameNotes::map
        return {};
    }
    if (window.Read().close || !sim->started || !sim->start.at) return {};
    play->done = true;
    const std::string text = PlayAnswerText({origin->expedition, *sim->start.at, sim->start.moved});
    if (auto written = WriteLocalText(play.Read().request.answer, text); !written) {
        notes->play = "the answer was not written: " + Base::Describe(written.error());
        window->close = true;
    }
    return {};
}

} // namespace

std::optional<PlayRequest> ParsePlayRequest(const std::string_view text, std::string& error) {
    try {
        const J::Document document = data::ParseDocument(text);
        const J::ObjectView json = data::AsObject(document.Root(), "the request");
        if (data::String(data::Member(json, "schema"), "schema") != kRequestSchema) {
            throw std::runtime_error("schema is not '" + std::string(kRequestSchema) + "'");
        }
        if (data::Integer(data::Member(json, "version"), "version") != kPlayVersion) {
            throw std::runtime_error("version is not " + std::to_string(kPlayVersion));
        }
        PlayRequest request{.map = NotEmpty(json, "map"),
                            .at = data::Vector3(data::Member(json, "at"), "at"),
                            .yaw = data::Finite(data::Member(json, "yaw"), "yaw"),
                            .answer = NotEmpty(json, "answer")};
        if (const auto left = json.Find("time_left")) request.timeLeft = data::PositiveSeconds(*left, "time_left");
        return request;
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
}

std::optional<PlayRequest> ReadPlayRequest(const std::string& path, std::string& error) {
    const auto text = ReadLocalText(path);
    if (!text || !*text) {
        error = text ? "it is not there" : Base::Describe(text.error());
        return std::nullopt;
    }
    return ParsePlayRequest(**text, error);
}

std::string PlayAnswerText(const PlayAnswer& answer) {
    std::string text;
    J::Writer writer(text, {.indent = 2, .lines = 1});
    writer.BeginObject();
    writer.Key("schema");
    writer.String(kAnswerSchema);
    writer.Key("version");
    writer.Int(kPlayVersion);
    writer.Key("expedition");
    writer.String(answer.expedition);
    writer.Key("at");
    writer.BeginArray();
    for (const float number : {answer.at.x, answer.at.y, answer.at.z}) writer.Double(number);
    writer.EndArray();
    writer.Key("moved");
    writer.Bool(answer.moved);
    writer.EndObject();
    (void)writer.Finish();
    text += '\n';
    return text;
}

std::optional<PlayedLeg> LegToPlay(const std::span<const world::ExpeditionContent> expeditions, const std::span<const sim::ArenaContent> arenas,
                                   const std::string_view map) {
    const auto plays = [&](const world::ExpeditionContent::Leg& leg) { return arenas[leg.arena].id == map; };
    std::optional<PlayedLeg> later;
    for (std::size_t i = 0; i < expeditions.size(); ++i) {
        const auto& legs = expeditions[i].legs;
        const auto found = std::ranges::find_if(legs, plays);
        if (found == legs.end()) continue;
        const PlayedLeg played{i, static_cast<std::size_t>(found - legs.begin())};
        if (played.leg == 0) return played;
        if (!later) later = played;
    }
    return later;
}

std::optional<std::size_t> StageToPlay(const world::GameContent& game, const std::size_t stage, const std::optional<double>& timeLeft) {
    const auto limited = [&](const std::size_t one) {
        return game.RulesOf(world::WorldEnd::Local, game.rules.solo, one).tables.timeLimit.seconds.has_value();
    };
    if (!timeLeft || limited(stage)) return stage;
    for (std::size_t i = 0; i < game.rules.stages.size(); ++i) {
        if (limited(i)) return i;
    }
    return std::nullopt;
}

std::optional<ScreenChange> EnterPlay(const world::GameContent& game, const PlayRequest& request, const std::string& savePath, std::string& error) {
    const auto played = LegToPlay(game.expeditions, game.arenas, request.map);
    if (!played) {
        error = "no expedition plays the map '" + request.map + "'";
        return std::nullopt;
    }
    const world::ExpeditionContent& expedition = game.expeditions[played->expedition];
    const auto stage = StageToPlay(game, expedition.legs[played->leg].stage, request.timeLeft);
    if (!stage) {
        error = "time_left: no stage has a time limit";
        return std::nullopt;
    }
    auto entered = EnterSoloLeg(game, expedition, played->leg, *stage, savePath);
    if (!entered) {
        error = Base::Describe(entered.error());
        return std::nullopt;
    }
    entered->play = request;
    return std::move(*entered);
}

void BuildPlayAnswer(O::WorldSetup& setup, const PlayRequest& request) {
    K::Registrar& r = setup.Registrar();
    r.Resource<PlayAnswering>({.name = "object_fps_pvp.PlayAnswering"});
    K::SystemOptions answer;
    answer.name = "object_fps_pvp.AnswerPlay";
    Mount(answer, O::DefaultSchedules::frame, O::DefaultSchedules::last);
    r.AddSystem<&AnswerPlay>(std::move(answer));
    setup.Prepare([request](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(PlayAnswering{request});
        return {};
    });
}

Base::Result<ToolProfile, SaveFailure> PrepareToolProfile(const std::string& place, const std::string_view profile) {
    ToolProfile made{.directory = place + "/" + std::string(kToolPlayProfile)};
    PlayerSave save;
    if (auto own = ReadSave(SavePath(place + "/" + std::string(profile)))) {
        save.body.items = std::move(own->body.items);
    } else {
        made.problem = Base::Describe(own.error());
    }
    if (auto written = WriteSave(SavePath(made.directory), save); !written) return Base::Err(std::move(written).error());
    return made;
}

} // namespace object_fps_pvp::client
