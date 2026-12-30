// What a monster sounds like and when: what a character file's moods and footsteps say and refuse (sim/Voice.hpp), and what
// is played of them as a Client shows the monster (present/MonsterVoice.hpp; pvp-monster-notice declaration 8: V3, V5).
#include <doctest/doctest.h>

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/present/MonsterVoice.hpp"
#include "object_fps_pvp/sim/Voice.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::sim;
using object_fps_pvp::present::MonsterLook;
using object_fps_pvp::present::MonsterVoiceWatch;
using GYO::Engine::Math::Vec3;

using Clips = std::vector<std::string>;

// 1 calm: breathes every second. 2 hunt: a scream, at most every ten seconds, and pants. 3 wary: a growl alone. 4 dull: nothing.
Voice Spoken() {
    Voice voice;
    voice.moods = {
        Mood{.name = "calm", .enter = {}, .again = Mood::Again{{"breath", 1.0F, 10.0F}, 1.0, 1.0}},
        Mood{.name = "hunt", .enter = Mood::Enter{{"scream", 1.0F, 10.0F}, 10.0}, .again = Mood::Again{{"pant", 1.0F, 10.0F}, 0.5, 0.5}},
        Mood{.name = "wary", .enter = Mood::Enter{{"growl", 1.0F, 10.0F}, 0.0}, .again = {}},
        Mood{.name = "dull", .enter = {}, .again = {}},
    };
    return voice;
}

// One monster followed: what it is heard to do.
struct Heard {
    Voice voice = Spoken();
    MonsterVoiceWatch watch;
    MonsterLook look;
    explicit Heard(const std::uint64_t seed = 7) : watch(seed) {}
    Clips At(const double now, const std::optional<float> farthestStep = 2.0F) {
        Clips clips;
        for (const VoiceSound* sound : watch.Observe(voice, look, now, farthestStep)) clips.push_back(sound->clip);
        return clips;
    }
    Clips In(const std::uint8_t mood, const double now) {
        look.mood = mood;
        return At(now);
    }
};

} // namespace

TEST_CASE("PvP voices: a character's moods and footsteps read, each mood by its number") {
    std::string error;
    const auto voice = ParseVoice(R"({"moods": [
        {"name": "calm", "again": {"clip": "a", "volume": 0.5, "maximum_distance": 14, "seconds": 2, "to_seconds": 3}},
        {"name": "hunt", "enter": {"clip": "b", "volume": 4, "maximum_distance": 45, "quiet_seconds": 10}, "again": {"clip": "c", "volume": 0, "maximum_distance": 22, "seconds": 0.7}},
        {"name": "wary", "enter": {"clip": "d", "volume": 1, "maximum_distance": 20}},
        {"name": "dull"}],
        "footsteps": {"clip": "e", "volume": 1, "maximum_distance": 18, "stride_metres": 1.25}})", error);
    REQUIRE_MESSAGE(voice.has_value(), error);
    REQUIRE(voice->moods.size() == 4U);
    CHECK_MESSAGE((voice->moods[0] == Mood{.name = "calm", .enter = {}, .again = Mood::Again{{"a", 0.5F, 14.0F}, 2.0, 3.0}}), "[mv-read]");
    CHECK_MESSAGE((voice->moods[1].enter == Mood::Enter{{"b", 4.0F, 45.0F}, 10.0}), "[mv-read]");
    CHECK_MESSAGE((voice->moods[1].again == Mood::Again{{"c", 0.0F, 22.0F}, 0.7, 0.7}), "[mv-read] no to_seconds: always as long");
    CHECK_MESSAGE((voice->moods[2].enter == Mood::Enter{{"d", 1.0F, 20.0F}, 0.0}), "[mv-read] no quiet_seconds: each time");
    CHECK_MESSAGE((!voice->moods[3].enter && !voice->moods[3].again), "[mv-read] a mood may be silent");
    CHECK_MESSAGE((voice->steps == VoiceSteps{{"e", 1.0F, 18.0F}, 1.25F}), "[mv-read]");
    CHECK_MESSAGE((MoodNumber(*voice, "calm") == 1U && MoodNumber(*voice, "dull") == 4U), "[mv-number] from 1");
    CHECK_MESSAGE(MoodNumber(*voice, "glad") == 0U, "[mv-number] none of that name");
    CHECK_MESSAGE(MoodOf(*voice, 2) == &voice->moods[1], "[mv-number]");
    CHECK_MESSAGE((MoodOf(*voice, 0) == nullptr && MoodOf(*voice, 5) == nullptr), "[mv-number] none, and one it has not");
    const auto silent = ParseVoice("{}", error);
    REQUIRE_MESSAGE(silent.has_value(), error);
    CHECK_MESSAGE(*silent == Voice{}, "[mv-read] neither written");
}

TEST_CASE("PvP voices: what moods and footsteps may not say is refused, naming the mood") {
    const auto refused = [](const std::string& text, const std::string& why) {
        CAPTURE(text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseVoice(text, error).has_value(), "[mv-refused]");
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[mv-refused] expected '" << why << "', read: " << error);
    };
    const auto moods = [&](const std::string& list, const std::string& why) { refused(R"({"moods": [)" + list + "]}", why); };
    const auto mood = [&](const std::string& more, const std::string& why) { moods(R"({"name": "m", )" + more + "}", "mood 'm': " + why); };
    refused(R"({"moods": {}})", "moods is not an array");
    moods("", "moods is empty");
    moods(R"({})", "missing member name");
    moods(R"({"name": ""})", "a mood's name is empty");
    moods(R"({"name": "m"}, {"name": "m"})", "mood 'm': another mood has the name");
    const auto many = [](const std::size_t count) {
        std::string list;
        for (std::size_t i = 0; i < count; ++i) list += (i == 0 ? "" : ", ") + (R"({"name": "m)" + std::to_string(i) + "\"}");
        return list;
    };
    std::string error;
    CHECK_MESSAGE(ParseVoice(R"({"moods": [)" + many(kMaxMoods) + "]}", error).has_value(), "[mv-most] " << error);
    moods(many(kMaxMoods + 1), "moods has more than 255");
    mood(R"("leave": {})", "a mood takes no 'leave'");
    // A sound, whichever it is.
    mood(R"("enter": {"volume": 1, "maximum_distance": 9})", "missing member clip");
    mood(R"("enter": {"clip": "", "volume": 1, "maximum_distance": 9})", "clip is empty");
    mood(R"("enter": {"clip": "c", "maximum_distance": 9})", "missing member volume");
    mood(R"("enter": {"clip": "c", "volume": -1, "maximum_distance": 9})", "volume");
    mood(R"("enter": {"clip": "c", "volume": 4.1, "maximum_distance": 9})", "volume is over 4");
    mood(R"("enter": {"clip": "c", "volume": 1})", "missing member maximum_distance");
    mood(R"("enter": {"clip": "c", "volume": 1, "maximum_distance": 0})", "maximum_distance");
    const std::string sound = R"("clip": "c", "volume": 1, "maximum_distance": 9)";
    mood(R"("enter": {)" + sound + R"(, "quiet_seconds": 0})", "quiet_seconds");
    mood(R"("enter": {)" + sound + R"(, "seconds": 1})", "enter takes no 'seconds'");
    mood(R"("again": {)" + sound + "}", "missing member seconds");
    mood(R"("again": {)" + sound + R"(, "seconds": 0})", "seconds");
    mood(R"("again": {)" + sound + R"(, "seconds": 2, "to_seconds": 1.9})", "to_seconds is under seconds");
    mood(R"("again": {)" + sound + R"(, "seconds": 2, "quiet_seconds": 1})", "again takes no 'quiet_seconds'");
    const auto steps = [&](const std::string& more, const std::string& why) { refused(R"({"footsteps": {)" + sound + more + "}}", "footsteps: " + why); };
    steps("", "missing member stride_metres");
    steps(R"(, "stride_metres": 0)", "stride_metres");
    steps(R"(, "stride_metres": 1, "seconds": 1)", "it takes no 'seconds'");
    refused(R"({"footsteps": []})", "footsteps: ");
}

TEST_CASE("PvP voices: coming to a mood sounds its enter once, but not of the first mood, and not again within its quiet seconds") {
    Heard first;
    CHECK_MESSAGE(first.In(2, 0.0).empty(), "[mv-enter-first] what it was in when it came here was not heard");
    Heard one;
    CHECK(one.In(1, 0.0).empty());
    CHECK_MESSAGE(one.In(2, 0.1) == Clips{"scream"}, "[mv-enter]");
    CHECK_MESSAGE(one.In(2, 0.2).empty(), "[mv-enter] once");
    CHECK(one.In(1, 0.3).empty());
    CHECK_MESSAGE(one.In(2, 10.0).empty(), "[mv-quiet] 9.9 seconds after");
    CHECK(one.In(1, 10.05).empty());
    CHECK_MESSAGE(one.In(2, 10.2) == Clips{"scream"}, "[mv-quiet] from when it sounded, not from when it was kept quiet");
    // Each mood's its own; without quiet seconds each time.
    CHECK_MESSAGE(one.In(3, 10.3) == Clips{"growl"}, "[mv-quiet] another's is not kept quiet by it");
    CHECK(one.In(4, 10.4).empty());
    CHECK_MESSAGE(one.In(3, 10.5) == Clips{"growl"}, "[mv-enter] each time");
    // One that was in none before has come to it unheard, as at the first.
    Heard none;
    CHECK(none.In(0, 0.0).empty());
    CHECK_MESSAGE(none.In(2, 0.1).empty(), "[mv-enter-first] none is no mood");
    CHECK(none.In(9, 0.2).empty());
    CHECK_MESSAGE(none.In(3, 0.3) == Clips{"growl"}, "[mv-enter] a number it has not is silent, and what follows is heard");
}

TEST_CASE("PvP voices: while in a mood its again sounds, each time after another while between its two, from when it came to it") {
    Heard one;
    CHECK(one.In(1, 5.0).empty());
    CHECK_MESSAGE(one.At(5.9).empty(), "[mv-again] not before the first interval");
    CHECK_MESSAGE(one.At(6.0) == Clips{"breath"}, "[mv-again]");
    CHECK_MESSAGE(one.At(6.9).empty(), "[mv-again]");
    CHECK_MESSAGE(one.At(20.0) == Clips{"breath"}, "[mv-again] once, however long it was not looked at");
    CHECK(one.At(20.9).empty());
    CHECK_MESSAGE(one.In(2, 20.95) == Clips{"scream"}, "[mv-again] what is left of the mood before is not heard");
    CHECK_MESSAGE(one.At(21.4).empty(), "[mv-again]");
    CHECK_MESSAGE(one.At(21.45) == Clips{"pant"}, "[mv-again] its own");

    // The whiles vary, within the two, and not as another monster's.
    const auto whiles = [](const std::uint64_t seed) {
        Heard heard(seed);
        heard.voice.moods[0].again->toSeconds = 2.0;
        heard.look.mood = 1;
        std::vector<double> times;
        for (int step = 0; step < 100 * 60; ++step) {
            const double now = static_cast<double>(step) / 60.0;
            if (!heard.At(now).empty()) times.push_back(now);
        }
        std::vector<double> between;
        for (std::size_t i = 1; i < times.size(); ++i) between.push_back(times[i] - times[i - 1]);
        return between;
    };
    const std::vector<double> mine = whiles(1), other = whiles(2);
    REQUIRE(mine.size() > 40U);
    const auto [least, most] = std::ranges::minmax(mine);
    CHECK_MESSAGE((least > 0.99 && most < 2.02), "[mv-again-between] " << least << " to " << most);
    CHECK_MESSAGE(most - least > 0.5, "[mv-again-between] they vary");
    CHECK_MESSAGE(mine != other, "[mv-again-seed]");
    CHECK_MESSAGE(mine == whiles(1), "[mv-again-seed] the same monster, the same");
}

TEST_CASE("PvP voices: it steps by its own stride, a jump of place is no walk, and the dead are silent") {
    Heard one;
    one.voice.steps = VoiceSteps{{"step", 1.0F, 10.0F}, 1.0F};
    one.look.mood = 4;
    const auto at = [&](const float x, const std::optional<float> farthest = 2.0F) {
        one.look.feet = Vec3{x, 0.0F, 0.0F};
        return one.At(0.0, farthest);
    };
    CHECK(at(0.0F).empty());
    CHECK_MESSAGE(at(0.6F).empty(), "[mv-step]");
    CHECK_MESSAGE(at(1.2F) == Clips{"step"}, "[mv-step] a stride");
    CHECK_MESSAGE(at(1.2F).empty(), "[mv-step] standing is silent");
    CHECK_MESSAGE(at(8.0F).empty(), "[mv-step-jump]");
    CHECK(at(8.6F).empty());
    CHECK_MESSAGE(at(9.2F) == Clips{"step"}, "[mv-step-jump] it walks on from there");
    CHECK_MESSAGE(at(10.4F, std::nullopt).empty(), "[mv-step-none] the game has no steps");
    one.look.alive = false;
    CHECK_MESSAGE(at(10.6F).empty(), "[mv-dead]");
    CHECK_MESSAGE(one.In(2, 60.0).empty(), "[mv-dead]");
    CHECK_MESSAGE(one.At(90.0).empty(), "[mv-dead]");
}

TEST_CASE("PvP voices: the shipped spirit has a sound for each mood") {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/characters/hooded_spirit/character.json");
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    std::string error;
    const auto spirit = object_fps_pvp::character::ParseCharacter(text.str(), false, error);
    REQUIRE_MESSAGE(spirit.has_value(), error);
    for (const char* name : {"calm", "wary", "hunt", "search"}) {
        const Mood* mood = MoodOf(spirit->voice, MoodNumber(spirit->voice, name));
        REQUIRE_MESSAGE(mood != nullptr, name);
        CHECK_MESSAGE((mood->enter || mood->again), "[mv-shipped] " << name);
    }
    CHECK_MESSAGE(spirit->voice.steps.has_value(), "[mv-shipped]");
}
