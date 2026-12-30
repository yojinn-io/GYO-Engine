#include "object_fps_pvp/sim/Voice.hpp"

#include "data/JsonFields.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <stdexcept>
#include <vector>

namespace object_fps_pvp::sim {

namespace Json = GYO::Engine::Json;

namespace {

// A sound, and beside it the members more that the caller reads itself.
VoiceSound ReadSound(const Json::ObjectView& json, const std::initializer_list<std::string_view> more, const std::string_view what) {
    std::vector<std::string_view> members{"clip", "volume", "maximum_distance"};
    members.insert(members.end(), more);
    data::OnlyMembers(json, std::span<const std::string_view>(members), what);
    VoiceSound sound;
    sound.clip = data::String(data::Member(json, "clip"), "clip");
    if (sound.clip.empty()) throw std::runtime_error("clip is empty");
    sound.volume = data::NonNegative(data::Member(json, "volume"), "volume");
    if (sound.volume > 4.0F) throw std::runtime_error("volume is over 4");
    sound.maximumDistance = data::Positive(data::Member(json, "maximum_distance"), "maximum_distance");
    return sound;
}

Mood::Enter ReadEnter(const Json::Value& value) {
    const auto json = data::AsObject(value, "enter");
    Mood::Enter enter{ReadSound(json, {"quiet_seconds"}, "enter"), 0.0};
    if (data::HasMember(json, "quiet_seconds")) enter.quietSeconds = data::PositiveSeconds(data::Member(json, "quiet_seconds"), "quiet_seconds");
    return enter;
}

Mood::Again ReadAgain(const Json::Value& value) {
    const auto json = data::AsObject(value, "again");
    Mood::Again again{ReadSound(json, {"seconds", "to_seconds"}, "again"), data::PositiveSeconds(data::Member(json, "seconds"), "seconds"), 0.0};
    again.toSeconds = data::HasMember(json, "to_seconds") ? data::PositiveSeconds(data::Member(json, "to_seconds"), "to_seconds") : again.seconds;
    if (again.toSeconds < again.seconds) throw std::runtime_error("to_seconds is under seconds");
    return again;
}

std::vector<Mood> ReadMoods(const Json::Value& value) {
    const auto list = value.AsArray();
    if (!list) throw std::runtime_error("moods is not an array");
    if (list.value().Size() == 0) throw std::runtime_error("moods is empty");
    if (list.value().Size() > kMaxMoods) throw std::runtime_error("moods has more than " + std::to_string(kMaxMoods));
    std::vector<Mood> moods;
    for (const auto item : list.value()) {
        const auto json = data::AsObject(item, "a mood");
        Mood mood{.name = data::String(data::Member(json, "name"), "name"), .enter = {}, .again = {}};
        if (mood.name.empty()) throw std::runtime_error("a mood's name is empty");
        try {
            data::OnlyMembers(json, {"name", "enter", "again"}, "a mood");
            if (std::ranges::find(moods, mood.name, &Mood::name) != moods.end()) throw std::runtime_error("another mood has the name");
            if (data::HasMember(json, "enter")) mood.enter = ReadEnter(data::Member(json, "enter"));
            if (data::HasMember(json, "again")) mood.again = ReadAgain(data::Member(json, "again"));
        } catch (const std::exception& exception) {
            throw std::runtime_error("mood '" + mood.name + "': " + exception.what());
        }
        moods.push_back(std::move(mood));
    }
    return moods;
}

VoiceSteps ReadSteps(const Json::Value& value) {
    try {
        const auto json = data::AsObject(value, "it");
        VoiceSound sound = ReadSound(json, {"stride_metres"}, "it");
        return {std::move(sound), data::Positive(data::Member(json, "stride_metres"), "stride_metres")};
    } catch (const std::exception& exception) {
        throw std::runtime_error(std::string("footsteps: ") + exception.what());
    }
}

} // namespace

std::uint8_t MoodNumber(const Voice& voice, const std::string_view name) noexcept {
    const auto found = std::ranges::find(voice.moods, name, &Mood::name);
    return found == voice.moods.end() ? std::uint8_t{0} : static_cast<std::uint8_t>(found - voice.moods.begin() + 1);
}

const Mood* MoodOf(const Voice& voice, const std::uint8_t number) noexcept {
    return number == 0 || number > voice.moods.size() ? nullptr : &voice.moods[number - 1U];
}

std::optional<Voice> ParseVoice(const std::string_view characterText, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(characterText);
        const auto character = data::AsObject(document.Root(), "the character");
        Voice voice;
        if (data::HasMember(character, "moods")) voice.moods = ReadMoods(data::Member(character, "moods"));
        if (data::HasMember(character, "footsteps")) voice.steps = ReadSteps(data::Member(character, "footsteps"));
        return voice;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
