// The moods of a character (sim/Moods.hpp), and what is heard of them and of its steps as a Client shows it
// (present/MonsterVoice.hpp; pvp-monster-notice declaration 6.1: V3, V5). What a character's file says of the sounds is
// SoundCuesTests.cpp's.
#include <doctest/doctest.h>

#include "world/CharacterFileSupport.hpp"

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/present/MonsterVoice.hpp"
#include "object_fps_pvp/sim/Moods.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::sim;
using object_fps_pvp::present::MonsterCues;
using object_fps_pvp::present::MonsterLook;
using object_fps_pvp::present::MonsterVoiceWatch;
using object_fps_pvp::present::SoundSettings;
using GYO::Engine::Math::Vec3;

using Clips = std::vector<std::string>;

SoundSettings::Cue Clip(const std::string& clip) { return {.clip = clip, .volume = 1.0F}; }
// calm breathes every second; hunt: a scream, at most every ten seconds, and pants; wary: a growl alone; dull: nothing.
MonsterCues Spoken() {
    MonsterCues cues;
    cues.moods["calm"].again = MonsterCues::Again{Clip("breath"), 1.0, 1.0};
    cues.moods["hunt"].enter = MonsterCues::Enter{Clip("scream"), 10.0};
    cues.moods["hunt"].again = MonsterCues::Again{Clip("pant"), 0.5, 0.5};
    cues.moods["wary"].enter = MonsterCues::Enter{Clip("growl"), 0.0};
    cues.moods["dull"];
    return cues;
}

// One monster followed: what it is heard to do.
struct Heard {
    MonsterCues cues = Spoken();
    MonsterVoiceWatch watch;
    MonsterLook look;
    explicit Heard(const std::uint64_t seed = 7) : watch(seed) {}
    Clips At(const double now, const std::optional<float> farthestStep = 2.0F) {
        Clips clips;
        for (const SoundSettings::Cue* sound : watch.Observe(cues, look, now, farthestStep)) clips.push_back(sound->clip);
        return clips;
    }
    Clips In(const char* mood, const double now) {
        look.mood = mood;
        return At(now);
    }
};

// The moods of a character whose file has the member given ("" : none).
std::optional<std::vector<std::string>> ParseMoods(const std::string& member, std::string& error) {
    const auto kind = object_fps_pvp::character::ParseCharacter(object_fps_pvp::test::CharacterWith(member), false, error);
    return kind ? std::optional(kind->moods) : std::nullopt;
}

} // namespace

TEST_CASE("PvP moods: a character's moods read, each by its number; what the list may not say is refused") {
    std::string error;
    const auto moods = ParseMoods(R"("moods": [{"name": "calm"}, {"name": "hunt"}])", error);
    REQUIRE_MESSAGE(moods.has_value(), error);
    CHECK_MESSAGE((MoodNumber(*moods, "calm") == 1U && MoodNumber(*moods, "hunt") == 2U), "[mv-number] from 1");
    CHECK_MESSAGE(MoodNumber(*moods, "glad") == 0U, "[mv-number] none of that name");
    CHECK_MESSAGE((MoodName(*moods, 1) == "calm" && MoodName(*moods, 2) == "hunt"), "[mv-number]");
    CHECK_MESSAGE((MoodName(*moods, 0).empty() && MoodName(*moods, 3).empty()), "[mv-number] none, and one there is not");
    const auto none = ParseMoods("", error);
    REQUIRE_MESSAGE(none.has_value(), error);
    CHECK_MESSAGE(none->empty(), "[mv-read] not written");
    const auto many = [](const std::size_t count) {
        std::string list;
        for (std::size_t i = 0; i < count; ++i) list += (i == 0 ? R"({"name": "m)" : R"(, {"name": "m)") + std::to_string(i) + "\"}";
        return R"("moods": [)" + list + "]";
    };
    const auto most = ParseMoods(many(kMaxMoods), error);
    REQUIRE_MESSAGE(most.has_value(), error);
    CHECK_MESSAGE(MoodNumber(*most, "m254") == 255U, "[mv-most]");
    const std::vector<std::pair<std::string, std::string>> refused{
        {R"("moods": {})", "moods is not an array"},         {R"("moods": [])", "moods does not have 1 to 255 names"},
        {many(kMaxMoods + 1), "moods does not have 1 to 255 names"}, {R"("moods": [1])", "moods[0]: wrong kind"},
        {R"("moods": [{"name": ""}])", "moods[0].name is empty"},      {R"("moods": [{"name": "a"}, {"name": "b"}, {"name": "a"}])", "moods: two are named 'a'"},
    };
    for (const auto& [text, why] : refused) {
        CHECK_FALSE_MESSAGE(ParseMoods(text, error).has_value(), "[mv-refused] " << why);
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[mv-refused] expected '" << why << "', read: " << error);
    }
}

TEST_CASE("PvP voices: coming to a mood sounds its enter once, but not of the mood it is first seen in, and not again within its quiet seconds") {
    Heard first;
    CHECK_MESSAGE(first.In("hunt", 0.0).empty(), "[mv-enter-first] what it was in when it came here was not heard");
    Heard one;
    CHECK(one.In("calm", 0.0).empty());
    CHECK_MESSAGE(one.In("hunt", 0.1) == Clips{"scream"}, "[mv-enter]");
    CHECK_MESSAGE(one.In("hunt", 0.2).empty(), "[mv-enter] once");
    CHECK(one.In("calm", 0.3).empty());
    CHECK_MESSAGE(one.In("hunt", 10.0).empty(), "[mv-quiet] 9.9 seconds after");
    CHECK(one.In("calm", 10.05).empty());
    CHECK_MESSAGE(one.In("hunt", 10.2) == Clips{"scream"}, "[mv-quiet] from when it sounded, not from when it was kept quiet");
    // Each mood's its own; without quiet seconds each time.
    CHECK_MESSAGE(one.In("wary", 10.3) == Clips{"growl"}, "[mv-quiet] another's is not kept quiet by it");
    CHECK(one.In("dull", 10.4).empty());
    CHECK_MESSAGE(one.In("wary", 10.5) == Clips{"growl"}, "[mv-enter] each time");
    // From none it is a change as any other, and so from one without sounds.
    Heard none;
    CHECK(none.In("", 0.0).empty());
    CHECK_MESSAGE(none.In("hunt", 0.1) == Clips{"scream"}, "[mv-enter] from none");
    CHECK(none.In("glad", 0.2).empty());
    CHECK_MESSAGE(none.In("wary", 0.3) == Clips{"growl"}, "[mv-enter] one with no sounds written is silent, and what follows is heard");
}

TEST_CASE("PvP voices: while in a mood its again sounds, each time after another while between its two, from when it came to it") {
    Heard one;
    CHECK(one.In("calm", 5.0).empty());
    CHECK_MESSAGE(one.At(5.9).empty(), "[mv-again] not before the first interval");
    CHECK_MESSAGE(one.At(6.0) == Clips{"breath"}, "[mv-again]");
    CHECK_MESSAGE(one.At(6.9).empty(), "[mv-again]");
    CHECK_MESSAGE(one.At(20.0) == Clips{"breath"}, "[mv-again] once, however long it was not looked at");
    CHECK(one.At(20.9).empty());
    CHECK_MESSAGE(one.In("hunt", 20.95) == Clips{"scream"}, "[mv-again] what is left of the mood before is not heard");
    CHECK_MESSAGE(one.At(21.4).empty(), "[mv-again]");
    CHECK_MESSAGE(one.At(21.45) == Clips{"pant"}, "[mv-again] its own");

    // The whiles vary, within the two, and not as another monster's.
    const auto whiles = [](const std::uint64_t seed) {
        Heard heard(seed);
        heard.cues.moods["calm"].again->toSeconds = 2.0;
        heard.look.mood = "calm";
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
    // Monsters brought out together have ids side by side: they do not begin alike either.
    std::vector<double> firsts;
    for (std::uint64_t seed = 100; seed < 108; ++seed) {
        Heard heard(seed);
        heard.cues.moods["calm"].again->toSeconds = 2.0;
        CHECK(heard.In("calm", 0.0).empty());
        double at = 0.0;
        while (at < 3.0 && heard.At(at).empty()) at += 0.01;
        firsts.push_back(at);
    }
    const auto [soonest, latest] = std::ranges::minmax(firsts);
    CHECK_MESSAGE(latest - soonest > 0.2, "[mv-again-seed] " << soonest << " to " << latest);
    CHECK_MESSAGE(mine == whiles(1), "[mv-again-seed] the same monster, the same");
}

TEST_CASE("PvP voices: it steps by its own stride, a jump of place is no walk, and the dead are silent") {
    Heard one;
    one.cues.footsteps = MonsterCues::Footsteps{Clip("step"), 1.0F};
    one.look.mood = "dull";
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
    CHECK_MESSAGE(one.In("hunt", 60.0).empty(), "[mv-dead]");
    CHECK_MESSAGE(one.At(90.0).empty(), "[mv-dead]");
}
