#include "object_fps_pvp/client/PlayRequest.hpp"

#include "data/JsonFields.hpp"
#include "gyo/GameConfig.hpp"

#include "engine/base/Log.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace J = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

namespace {

constexpr std::string_view kRequestSchema = "gyo.play_request";
constexpr std::string_view kAnswerSchema = "gyo.play_answer";
constexpr std::int64_t kPlayVersion = 1;

std::string NotEmpty(const J::ObjectView& object, const std::string_view name) {
    std::string text = data::String(data::Member(object, name), name);
    if (text.empty()) throw std::runtime_error(std::string(name) + " is empty");
    return text;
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
        return PlayRequest{.map = NotEmpty(json, "map"),
                           .at = data::Vector3(data::Member(json, "at"), "at"),
                           .yaw = data::Finite(data::Member(json, "yaw"), "yaw"),
                           .answer = NotEmpty(json, "answer")};
    } catch (const std::runtime_error& failure) {
        error = failure.what();
        return std::nullopt;
    }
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

Base::Result<void, SaveFailure> PlaceToolSave(const std::string& ownSave, const std::string& toolSave) {
    PlayerSave save;
    if (auto own = ReadSave(ownSave)) {
        save.carried = std::move(own->carried);
    } else {
        Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the player's save was not read, the game begins with empty hands: " + SaveText(own.error()));
    }
    return WriteSave(toolSave, save);
}

} // namespace object_fps_pvp::client
