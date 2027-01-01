#include <doctest/doctest.h>

#include "object_fps_pvp/present/MonsterVoice.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"
#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/sim/CharacterList.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/json/Document.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::present;
using GYO::Engine::Math::Vec3;

std::string FileText(const std::string& path) {
    std::ifstream file(path);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

// The tests' own: the shipped values are their author's to change.
std::string ProductText() { return FileText(PVP_SOUND_SETTINGS_PATH); }

// The Nailer's event sounds as shipped.
std::string EventSoundsText() { return FileText(std::string(PVP_CONTENT_ROOT) + "/weapons/nailer_v2/viewmodel/viewmodel.event_sounds.json"); }

SoundSettings ProductSettings() {
    std::string error;
    const auto settings = ParseSoundSettings(ProductText(), error);
    REQUIRE_MESSAGE(settings, error);
    return *settings;
}

// The product text with one spelling replaced (it must be there exactly once).
std::string Changed(const std::string& from, const std::string& to, std::string text = ProductText()) {
    const auto at = text.find(from);
    REQUIRE(at != std::string::npos);
    REQUIRE(text.find(from, at + 1) == std::string::npos);
    text.replace(at, from.size(), to);
    return text;
}
} // namespace

TEST_CASE("PvP sound settings parse the product content and reject bad values") {
    const auto settings = ProductSettings();
    // The shot cues are how loud and how far: their sound is the shooter's weapon's (unarmed-punch declaration 4.8).
    for (const SoundCue shot : {SoundCue::LocalShot, SoundCue::RemoteShot}) {
        CAPTURE(SoundCueName(shot));
        CHECK_MESSAGE(IsShotCue(shot), "[sound-shot-cue]");
        REQUIRE(settings.cues[static_cast<std::size_t>(shot)]);
        CHECK_MESSAGE(settings.cues[static_cast<std::size_t>(shot)]->clip.empty(), "[sound-shot-cue] no clip of its own");
    }
    CHECK_FALSE(IsShotCue(SoundCue::HitConfirmed));
    CHECK(settings.cues[static_cast<std::size_t>(SoundCue::LocalShot)]->volume == doctest::Approx(0.8));
    CHECK(settings.cues[static_cast<std::size_t>(SoundCue::RemoteShot)]->maximumDistance == doctest::Approx(200));
    CHECK(settings.cues[static_cast<std::size_t>(SoundCue::HitConfirmed)]->clip == "object_fps_pvp.audio.hit_flesh");
    CHECK(settings.cues[static_cast<std::size_t>(SoundCue::DoorOpen)]->clip == "object_fps_pvp.audio.door_open");
    CHECK(settings.cues[static_cast<std::size_t>(SoundCue::DoorClose)]->clip == "object_fps_pvp.audio.door_close");
    // The placeholders of the sound fill (sound-fill declaration 3.1).
    for (const auto& [cue, clip] : std::vector<std::pair<SoundCue, std::string>>{
             {SoundCue::WeaponHolster, "object_fps_pvp.audio.weapon_holster"},
             {SoundCue::WeaponDraw, "object_fps_pvp.audio.weapon_draw"},
             {SoundCue::DryFire, "object_fps_pvp.audio.dry_fire"},
             {SoundCue::PlayerDeath, "object_fps_pvp.audio.player_death"},
             {SoundCue::ItemPickup, "object_fps_pvp.audio.item_pickup"},
             {SoundCue::UseBegin, "object_fps_pvp.audio.weapon_holster"},
             {SoundCue::UseEnd, "object_fps_pvp.audio.item_pickup"},
             {SoundCue::EffectBad, "object_fps_pvp.audio.hit_flesh"}}) {
        CAPTURE(SoundCueName(cue));
        REQUIRE(settings.cues[static_cast<std::size_t>(cue)]);
        CHECK(settings.cues[static_cast<std::size_t>(cue)]->clip == clip);
    }
    // The blow that gives a bad effect sounds with the same clip: the effect's starts after it.
    CHECK_MESSAGE(settings.cues[static_cast<std::size_t>(SoundCue::EffectBad)]->delaySeconds == doctest::Approx(0.3), "[sound-delay]");
    CHECK_MESSAGE(settings.cues[static_cast<std::size_t>(SoundCue::HitTaken)]->delaySeconds == 0.0, "[sound-delay] not written: at once");
    // Every cue with a clip is in the effects group, at full volume.
    const auto effects = FindGroup(settings, "effects");
    REQUIRE(effects);
    for (const std::optional<SoundSettings::Cue>& cue : settings.cues) {
        REQUIRE(cue);
        if (!cue->clip.empty()) CHECK(cue->group == *effects);
    }
    REQUIRE(settings.groups);
    CHECK((*settings.groups)[*effects].coefficient == doctest::Approx(1));
    REQUIRE(settings.footsteps);
    CHECK(settings.footsteps->strideDistance > 0);
    std::string error;
    // A file that writes only its version writes nothing else: every cue and every section is left out, and named
    // (sound-required declaration section 3; without the groups no cue plays, told once); without a version it is refused.
    const auto onlyVersion = ParseSoundSettings("{\"version\":8}", error);
    REQUIRE_MESSAGE(onlyVersion, "[sound-only-version] " << error);
    for (const std::optional<SoundSettings::Cue>& cue : onlyVersion->cues) CHECK_FALSE(cue);
    CHECK_FALSE(onlyVersion->groups);
    CHECK_FALSE(onlyVersion->spatial);
    CHECK_FALSE(onlyVersion->footsteps);
    CHECK_FALSE(onlyVersion->ambience);
    CHECK(LeftOut(*onlyVersion) == std::vector<std::string>{"the groups section (no sound with a group is played)",
                                                            "the spatial section (no cue is heard from a position)",
                                                            "the footstep section (no footstep or landing is played)",
                                                            "the ambience section (no place has any)"});
    // The ambience section without the title screen's: silent there, as its author has it, and nothing is left out.
    const auto silentMenu = ParseSoundSettings(R"({"version": 8, "ambience": {"volume": 0.5, "fade_seconds": 2}})", error);
    REQUIRE_MESSAGE(silentMenu, "[pvp-ambience-settings] " << error);
    REQUIRE(silentMenu->ambience);
    CHECK_FALSE(silentMenu->ambience->menu);
    CHECK_MESSAGE(LeftOut(*silentMenu).size() == LeftOut(*onlyVersion).size() - 1, "[pvp-ambience-settings] no title screen's is not left out");
    CHECK_MESSAGE(LeftOut(settings).empty(), "[pvp-ambience-settings] the file the tests play says all of it");
    const auto withMenu = ParseSoundSettings(R"({"version": 8, "ambience": {"volume": 0.5, "fade_seconds": 2, "menu": {"clip": "title", "volume": 1.5}}})", error);
    REQUIRE_MESSAGE(withMenu, "[pvp-ambience-settings] " << error);
    CHECK((withMenu->ambience->volume == 0.5F && withMenu->ambience->fadeSeconds == 2.0));
    CHECK(withMenu->ambience->menu == object_fps_pvp::data::Ambience{"title", 1.5F});
    CHECK_FALSE(ParseSoundSettings("{}", error));
    CHECK_FALSE(error.empty());
    for (const auto& [what, text] : std::vector<std::pair<std::string, std::string>>{
             {"version 7", Changed("\"version\": 8", "\"version\": 7")},
             // Event sounds are the weapon's own data since version 3.
             {"version 2's animation_events",
              Changed("\"version\": 8,",
                      "\"version\": 8, \"animation_events\": {\"magazine_in\": {\"cue\": \"reload\", \"sync_seconds\": 0.33}},")},
             // Without the groups a written cue is still read whole (and then left out).
             {"no groups, a volume above 4",
              Changed("\"volume\": 0.9, \"group\"", "\"volume\": 9.0, \"group\"", Changed("\"groups\": { \"effects\": 1.0 },", ""))},
             {"a group above 1", Changed("\"effects\": 1.0", "\"effects\": 1.5")},
             {"a group below 0", Changed("\"effects\": 1.0", "\"effects\": -0.5")},
             {"a cue without a group", Changed("\"volume\": 0.9, \"group\": \"effects\"", "\"volume\": 0.9")},
             {"a cue's group not among the groups", Changed("\"volume\": 0.9, \"group\": \"effects\"", "\"volume\": 0.9, \"group\": \"music\"")},
             {"a shot cue with a clip", Changed("\"local_shot\": { \"volume\": 0.8 }",
                                                "\"local_shot\": { \"clip\": \"object_fps_pvp.audio.gun_shoot\", \"volume\": 0.8 }")},
             {"a shot cue with a member no cue has", Changed("\"local_shot\": { \"volume\": 0.8 }", "\"local_shot\": { \"volume\": 0.8, \"maximum_distanse\": 9 }")},
             {"a shot cue with a group", Changed("\"remote_shot\": { \"volume\": 1.0,", "\"remote_shot\": { \"group\": \"effects\", \"volume\": 1.0,")},
             {"a shot cue that starts late", Changed("\"local_shot\": { \"volume\": 0.8 }", "\"local_shot\": { \"volume\": 0.8, \"delay_seconds\": 0.1 }")},
             {"a delay below 0", Changed("\"delay_seconds\": 0.3", "\"delay_seconds\": -0.3")},
             {"a delay above 10", Changed("\"delay_seconds\": 0.3", "\"delay_seconds\": 10.5")},
             {"a volume above 4", Changed("\"volume\": 0.8", "\"volume\": 9.0")},
             {"a cue with an empty clip", Changed("\"hit_taken\": { \"clip\": \"object_fps_pvp.audio.hit_flesh\"", "\"hit_taken\": { \"clip\": \"\"")},
             {"no occluded gain", Changed(", \"occluded_gain\": 0.25", "")},
             {"an occluded gain above 1", Changed("\"occluded_gain\": 0.25", "\"occluded_gain\": 1.5")},
             {"a maximum distance of 0", Changed("\"maximum_distance\": 30.0", "\"maximum_distance\": 0")},
             // A misspelt name is refused, not taken for a cue or a section left out.
             {"an unknown cue", Changed("\"landing\":", "\"landin\":")},
             {"an unknown section", Changed("\"spatial\":", "\"spatail\":")}}) {
        CAPTURE(what);
        CHECK_FALSE(ParseSoundSettings(text, error));
        CHECK_FALSE(error.empty());
    }
}

// What the file does not write is not played, and named (sound-required declaration section 3); what it writes is read
// whole (the rejections above).
TEST_CASE("PvP sound settings leave out a cue or a section the file does not write, and name it") {
    const SoundSettings product = ProductSettings();
    std::string error;
    const Vec3 ear{0, 0, 0};
    SUBCASE("the product content writes everything") {
        CHECK_MESSAGE(LeftOut(product).empty(), "[sound-unwritten-none]");
        CHECK(product.spatial);
        CHECK(product.footsteps);
    }
    SUBCASE("a cue") {
        const auto parsed = ParseSoundSettings(
            Changed("    \"landing\": { \"clip\": \"object_fps_pvp.audio.player_footstep\", \"volume\": 1.8, \"maximum_distance\": 40.0, "
                    "\"group\": \"effects\" },\n",
                    ""),
            error);
        REQUIRE_MESSAGE(parsed, error);
        CHECK_MESSAGE(!parsed->cues[static_cast<std::size_t>(SoundCue::Landing)], "[sound-unwritten-cue] landing is left out");
        CHECK_MESSAGE(LeftOut(*parsed) == std::vector<std::string>{"the cue landing (it is not played)"},
                      "[sound-unwritten-cue] only landing is named");
        CHECK_FALSE(HeardGains(SoundCue::Landing, ear, 0, {0, 0, 1}, false, *parsed));
        // The others are read as they are written.
        for (std::size_t i = 0; i < SoundCueCount; ++i) {
            if (i == static_cast<std::size_t>(SoundCue::Landing)) continue;
            CAPTURE(SoundCueName(static_cast<SoundCue>(i)));
            REQUIRE(parsed->cues[i]);
            CHECK(parsed->cues[i]->clip == product.cues[i]->clip);
            CHECK(parsed->cues[i]->volume == product.cues[i]->volume);
        }
    }
    SUBCASE("the spatial section") {
        const auto parsed = ParseSoundSettings(
            Changed("  \"spatial\": { \"reference_distance\": 3.0, \"minimum_gain\": 0.08, \"occluded_gain\": 0.25 },\n", ""), error);
        REQUIRE_MESSAGE(parsed, error);
        CHECK_FALSE(parsed->spatial);
        CHECK_MESSAGE(LeftOut(*parsed) == std::vector<std::string>{"the spatial section (no cue is heard from a position)"},
                      "[sound-unwritten-spatial] spatial is named");
        // Nothing is heard from a position; the cues played at the centre are still there.
        CHECK_MESSAGE(!HeardGains(SoundCue::Footstep, ear, 0, {0, 0, 1}, false, *parsed),
                      "[sound-unwritten-spatial] a step is not heard from a position");
        CHECK(parsed->cues[static_cast<std::size_t>(SoundCue::LocalShot)]);
    }
    SUBCASE("the footstep section") {
        const auto parsed = ParseSoundSettings(
            Changed(",\n  \"footsteps\": { \"stride_distance\": 1.5, \"teleport_distance\": 2.0 }", ""), error);
        REQUIRE_MESSAGE(parsed, error);
        CHECK_FALSE(parsed->footsteps);
        CHECK_MESSAGE(LeftOut(*parsed) == std::vector<std::string>{"the footstep section (no footstep or landing is played)"},
                      "[sound-unwritten-footsteps] footsteps is named");
        // A walk, a fall forward, a jump straight up and its landing in place: no step or landing.
        FootstepTracker steps;
        bool stepped = false;
        const auto observe = [&](const Vec3 at, const bool grounded) {
            stepped |= steps.Observe(at, grounded, false, 1, parsed->footsteps) != FootstepTracker::Step::None;
        };
        for (int i = 0; i <= 20; ++i) observe({0.5F * static_cast<float>(i), 0, 0}, true);
        observe({11, 1, 0}, false);
        observe({11.5F, 0, 0}, true);
        observe({11.5F, 1, 0}, false);
        observe({11.5F, 0, 0}, true);
        CHECK_MESSAGE(!stepped, "[sound-unwritten-footsteps] no step or landing");
        // Standing on the ground: no step, frame after frame (zero tuning would step every frame).
        for (int i = 0; i < 20; ++i) observe({11.5F, 0, 0}, true);
        CHECK_MESSAGE(!stepped, "[sound-unwritten-footsteps-standing] standing makes no step");
        // The settings when sfx.json is not there (default-constructed: nothing written) stand as silently.
        FootstepTracker absent;
        bool absentStepped = false;
        for (int i = 0; i < 20; ++i)
            absentStepped |= absent.Observe({0, 0, 0}, true, false, 1, SoundSettings{}.footsteps) != FootstepTracker::Step::None;
        CHECK_MESSAGE(!absentStepped, "[sound-unwritten-footsteps-standing] default settings make no step standing");
    }
    SUBCASE("the groups") {
        // Every cue but the shot cues names a group: without the groups none is played, and that is told once (the main
        // session's ruling v8-arch-gyo2-sound-groups-absent); a group written without the name a cue gives is refused
        // (above). The shot cues have no group (their weapon's shot sound has, and is not sounded: the viewmodel's
        // load), so they are read as written.
        const auto parsed = ParseSoundSettings(Changed("\"groups\": { \"effects\": 1.0 },", ""), error);
        REQUIRE_MESSAGE(parsed, "[sound-unwritten-groups] " << error);
        CHECK_FALSE(parsed->groups);
        for (std::size_t i = 0; i < SoundCueCount; ++i) {
            CAPTURE(SoundCueName(static_cast<SoundCue>(i)));
            if (IsShotCue(static_cast<SoundCue>(i))) {
                CHECK(parsed->cues[i]);
            } else {
                CHECK_MESSAGE(!parsed->cues[i], "[sound-unwritten-groups] no cue is played");
            }
        }
        CHECK_MESSAGE(LeftOut(*parsed) == std::vector<std::string>{"the groups section (no sound with a group is played)"},
                      "[sound-unwritten-groups] the groups are named once");
        CHECK_FALSE(FindGroup(*parsed, "effects"));
        CHECK(parsed->spatial);
        CHECK(parsed->footsteps);
    }
}

TEST_CASE("PvP sound settings: a character's file says what its monsters sound like, each cue by its place, and what is misspelt is refused") {
    std::string error;
    const auto settings = ParseSoundSettings(R"({"version": 8, "groups": {"effects": 1}})", error);
    REQUIRE_MESSAGE(settings, error);
    // (Of its other members this reader takes its attacks' names, and whether they expose.)
    const auto text = [](const std::string& sounds) {
        return R"({"version": 1, "attacks": [{"name": "slam", "exposes": {}}, {"name": "kick"}], "sounds": {)" + sounds + "}}";
    };
    const std::string cue = R"({"clip": "a.clip", "volume": 2, "maximum_distance": 45, "group": "effects"})";
    const std::string whole = text(R"("attacks": {"slam": {"begins": )" + cue + R"(, "covers": )" + cue + R"(}, "kick": {"strikes": )" + cue + R"(}}, "falls": )" + cue);
    const auto read = ParseMonsterCues(whole, *settings, error);
    REQUIRE_MESSAGE(read, error);
    REQUIRE_MESSAGE(read->attacks.size() == 2U, "[boss-sound-read]");
    const MonsterCues::Attack &slam = read->attacks.at("slam"), &kick = read->attacks.at("kick");
    CHECK_MESSAGE((slam.begins && !slam.strikes && slam.covers), "[boss-sound-read]");
    CHECK_MESSAGE((!kick.begins && kick.strikes && !kick.covers), "[boss-sound-read]");
    REQUIRE_MESSAGE(read->falls, "[boss-sound-read]");
    CHECK_MESSAGE((read->falls->clip == "a.clip" && read->falls->volume == 2.0F && read->falls->maximumDistance == 45.0F), "[boss-sound-read]");
    for (const std::string& none : {text(""), std::string(R"({"version": 1})")}) {
        const auto silent = ParseMonsterCues(none, *settings, error);
        REQUIRE_MESSAGE(silent, error);
        CHECK_MESSAGE((silent->attacks.empty() && !silent->falls), "[boss-sound-read] none written");
    }
    // Without the groups none is played, as any other cue.
    const auto silent = ParseMonsterCues(whole, SoundSettings{}, error);
    REQUIRE_MESSAGE(silent, error);
    CHECK_MESSAGE((!silent->falls && !silent->attacks.at("slam").begins), "[boss-sound-read] no groups");
    for (const std::string& wrong : {R"("fall": )" + cue, R"("attacks": {"slam": {"begin": )" + cue + "}}",
                                     std::string(R"("falls": {"clip": "", "volume": 1, "group": "effects"})"),
                                     std::string(R"("falls": {"clip": "a", "volume": 9, "group": "effects"})"),
                                     std::string(R"("falls": {"clip": "a", "volume": 1, "group": "music"})"),
                                     std::string(R"("falls": {"clip": "a", "volume": 1, "group": "effects", "pan": 1})")}) {
        CAPTURE(wrong);
        CHECK_FALSE_MESSAGE(ParseMonsterCues(text(wrong), *settings, error), "[boss-sound-refused]");
        CHECK_MESSAGE(!error.empty(), "[boss-sound-refused]");
    }
    // Which one is said; what could never sound is refused.
    const auto refused = [&](const std::string& character) { return ParseMonsterCues(character, *settings, error) ? std::string() : error; };
    CHECK_MESSAGE(refused(text(R"("attacks": {"slam": {"strikes": {"clip": "a", "volume": 9, "group": "effects"}}})")) == "sounds.attacks.slam.strikes: volumes are in [0, 4]",
                  "[boss-sound-which]");
    CHECK_MESSAGE(refused(text(R"("attacks": {"salm": {"begins": )" + cue + "}}")) == "sounds.attacks.salm is of no attack the character has", "[boss-sound-names]");
    CHECK_MESSAGE(refused(R"({"sounds": {"attacks": {"slam": {}}}})") == "sounds.attacks.slam is of no attack the character has", "[boss-sound-names] it has none");
    CHECK_MESSAGE(refused(text(R"("attacks": {"kick": {"covers": )" + cue + "}}")) == "sounds.attacks.kick.covers is of an attack that exposes nothing", "[boss-sound-names]");
}

TEST_CASE("PvP sound settings: a character whose attacks are no array has no sounds of them") {
    std::string error;
    const auto settings = ParseSoundSettings(R"({"version": 8, "groups": {"effects": 1}})", error);
    REQUIRE_MESSAGE(settings, error);
    CHECK_FALSE_MESSAGE(ParseMonsterCues(R"({"attacks": {"name": "slam"}, "sounds": {"attacks": {"slam": {}}}})", *settings, error), "[boss-sound-attacks]");
    CHECK_MESSAGE(error == "attacks is no array", "[boss-sound-attacks] " << error);
}

TEST_CASE("PvP spatial gains pan by bearing with constant power and fall off with distance") {
    SoundSettings::Spatial settings;
    settings.referenceDistance = 2;
    settings.minimumGain = 0.1F;
    // Yaw 0 looks along +Z; +X is to the right.
    const auto ahead = SpatialGains({0, 0, 0}, 0, {0, 0, 1}, 1, settings);
    CHECK(ahead.left == doctest::Approx(1));
    CHECK(ahead.right == doctest::Approx(1));
    const auto right = SpatialGains({0, 0, 0}, 0, {1, 0, 0}, 1, settings);
    CHECK(right.left == doctest::Approx(0).epsilon(1e-6));
    CHECK(right.right == doctest::Approx(std::sqrt(2.0F)));
    const auto left = SpatialGains({0, 0, 0}, 0, {-1, 0, 0}, 1, settings);
    CHECK(left.left > left.right);
    // Turning the listener right puts a source ahead on its left.
    const auto turned = SpatialGains({0, 0, 0}, 1.5707964F, {0, 0, 1}, 1, settings);
    CHECK(turned.left > turned.right);
    // Equal power on both sides: left^2 + right^2 is constant around the listener.
    for (const float angle : {0.0F, 0.5F, 1.0F, 2.0F, 3.0F}) {
        const auto g = SpatialGains({0, 0, 0}, 0, {std::sin(angle), 0, std::cos(angle)}, 1, settings);
        CHECK(g.left * g.left + g.right * g.right == doctest::Approx(2));
    }
    const auto distant = SpatialGains({0, 0, 0}, 0, {0, 0, 8}, 1, settings);
    CHECK(distant.left == doctest::Approx(0.25)); // reference 2 over distance 8
    const auto beyond = SpatialGains({0, 0, 0}, 0, {0, 0, 100}, 1, settings);
    CHECK(beyond.left == doctest::Approx(0.1)); // never below the minimum gain
    const auto here = SpatialGains({1, 0, 1}, 0, {1, 2, 1}, 0.5F, settings);
    CHECK(here.left == doctest::Approx(here.right));
}

TEST_CASE("PvP spatial gains are ones the mixer takes, from whichever side a sound comes") {
    SoundSettings::Spatial settings;
    settings.referenceDistance = 2;
    settings.minimumGain = 0.1F;
    // All round the listener, and closely about each of its four sides, where a gain comes to 0; near and far.
    std::vector<float> bearings;
    for (int i = 0; i < 3600; ++i) bearings.push_back(static_cast<float>(i) * 0.0017453293F);
    for (const float side : {0.0F, 1.5707964F, 3.1415927F, 4.712389F}) {
        for (int i = -100; i <= 100; ++i) bearings.push_back(side + static_cast<float>(i) * 1e-5F);
    }
    std::size_t refused = 0;
    StereoGains worst{};
    for (const float yaw : {0.0F, 0.7F, -2.5F}) {
        for (const float metres : {0.5F, 1.0F, 30.0F}) {
            for (const float bearing : bearings) {
                const auto gains = SpatialGains({0, 0, 0}, yaw, {metres * std::sin(yaw + bearing), 0, metres * std::cos(yaw + bearing)}, 1, settings);
                if (GYO::Engine::Audio::IsValidGain(gains.left) && GYO::Engine::Audio::IsValidGain(gains.right)) continue;
                ++refused;
                worst = gains;
            }
        }
    }
    CHECK_MESSAGE(refused == 0U, "[pvp-sound-side] " << refused << " refused, the last " << worst.left << " " << worst.right);
}

TEST_CASE("PvP sound settings: a character's file says what its moods and its steps sound like, and what is misspelt or out of range is refused") {
    std::string error;
    const auto settings = ParseSoundSettings(R"({"version": 8, "groups": {"effects": 1}})", error);
    REQUIRE_MESSAGE(settings, error);
    const auto text = [](const std::string& sounds) { return R"({"version": 1, "moods": ["calm", "hunt", "wary", "dull"], "sounds": {)" + sounds + "}}"; };
    const std::string cue = R"("clip": "a.clip", "volume": 2, "maximum_distance": 45, "group": "effects")";
    const std::string whole = text(R"("moods": {"calm": {"again": {)" + cue + R"(, "seconds": 2, "to_seconds": 3}}, "hunt": {"enter": {)" + cue +
                                   R"(, "quiet_seconds": 10}, "again": {)" + cue + R"(, "seconds": 0.7}}, "wary": {"enter": {)" + cue +
                                   R"(}}, "dull": {}}, "footsteps": {)" + cue + R"(, "stride_metres": 1.25})");
    const auto read = ParseMonsterCues(whole, *settings, error);
    REQUIRE_MESSAGE(read, error);
    REQUIRE_MESSAGE(read->moods.size() == 4U, "[mv-read]");
    const MonsterCues::Mood &calm = read->moods.at("calm"), &hunt = read->moods.at("hunt"), &wary = read->moods.at("wary"), &dull = read->moods.at("dull");
    REQUIRE_MESSAGE((!calm.enter && calm.again && hunt.enter && hunt.again && wary.enter && !wary.again && !dull.enter && !dull.again), "[mv-read]");
    CHECK_MESSAGE((calm.again->seconds == 2.0 && calm.again->toSeconds == 3.0), "[mv-read]");
    CHECK_MESSAGE((hunt.again->seconds == 0.7 && hunt.again->toSeconds == 0.7), "[mv-read] no to_seconds: always as long");
    CHECK_MESSAGE((hunt.enter->quietSeconds == 10.0 && wary.enter->quietSeconds == 0.0), "[mv-read] no quiet_seconds: each time");
    CHECK_MESSAGE((hunt.enter->cue.clip == "a.clip" && hunt.enter->cue.volume == 2.0F && hunt.enter->cue.maximumDistance == 45.0F), "[mv-read]");
    REQUIRE_MESSAGE(read->footsteps, "[mv-read]");
    CHECK_MESSAGE((read->footsteps->strideMetres == 1.25F && read->footsteps->cue.clip == "a.clip"), "[mv-read]");
    CHECK_MESSAGE(ClipsOf(*read).size() == 5U, "[mv-clips] every one is loaded");
    const auto silent = ParseMonsterCues(whole, SoundSettings{}, error);
    REQUIRE_MESSAGE(silent, error);
    CHECK_MESSAGE((!silent->moods.at("hunt").enter && !silent->moods.at("hunt").again && !silent->footsteps), "[mv-read] no groups");
    const auto mood = [&](const std::string& more) { return text(R"("moods": {"calm": {)" + more + "}}"); };
    const std::vector<std::pair<std::string, std::string>> refused{
        {text(R"("moods": [])"), "sounds.moods"},
        {text(R"("moods": {"clam": {}})"), "sounds.moods.clam is of no mood the character has"},
        {R"({"sounds": {"moods": {"calm": {}}}})", "sounds.moods.calm is of no mood the character has"},
        {mood(R"("enter": {"clip": "a", "volume": 9, "group": "effects"})"), "sounds.moods.calm.enter: volumes are in [0, 4]"},
        {mood(R"("leave": {})"), "sounds.moods.calm takes no 'leave'"},
        {mood(R"("enter": {"volume": 1, "group": "effects"})"), "missing member clip"},
        {mood(R"("enter": {)" + cue + R"(, "seconds": 1})"), "sounds.moods.calm.enter: the cue takes no 'seconds'"},
        {mood(R"("enter": {)" + cue + R"(, "quiet_seconds": 0})"), "sounds.moods.calm.enter: quiet_seconds"},
        {mood(R"("again": {)" + cue + "}"), "missing member seconds"},
        {mood(R"("again": {)" + cue + R"(, "seconds": 0})"), "sounds.moods.calm.again: seconds"},
        {mood(R"("again": {)" + cue + R"(, "seconds": 2, "to_seconds": 1.9})"), "sounds.moods.calm.again: to_seconds is under its seconds"},
        {mood(R"("again": {)" + cue + R"(, "seconds": 2, "quiet_seconds": 1})"), "sounds.moods.calm.again: the cue takes no 'quiet_seconds'"},
        {text(R"("footsteps": {)" + cue + "}"), "missing member stride_metres"},
        {text(R"("footsteps": {)" + cue + R"(, "stride_metres": 0})"), "sounds.footsteps: stride_metres"},
        {text(R"("footsteps": {)" + cue + R"(, "stride_metres": 1, "seconds": 1})"), "sounds.footsteps: the cue takes no 'seconds'"},
    };
    for (const auto& [wrong, why] : refused) {
        CAPTURE(wrong);
        CHECK_FALSE_MESSAGE(ParseMonsterCues(wrong, *settings, error), "[mv-refused]");
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[mv-refused] expected '" << why << "', read: " << error);
    }
}

// (pvp-monster-notice declaration 6.1: N5. Behind a block the player hears only by this that it goes, before it looks back.)
TEST_CASE("PvP sound settings: the shipped stalker breathes once at least between leaving and looking back, and is heard so through a wall") {
    const std::string root = PVP_CONTENT_ROOT;
    std::string error;
    const auto brain = object_fps_pvp::sim::ParseBrain(FileText(root + "/brains/stalker.json"), error);
    REQUIRE_MESSAGE(brain, error);
    const auto leaves = std::find_if(brain->states.begin(), brain->states.end(), [](const auto& state) { return state.name == "walk_off"; });
    REQUIRE(leaves != brain->states.end());
    REQUIRE((leaves->to.size() == 1U && leaves->to[0].when.size() == 1U && leaves->to[0].when[0].is == object_fps_pvp::sim::BrainConditionKind::InState));
    const SoundSettings settings = ProductSettings();
    const auto cues = ParseMonsterCues(FileText(root + "/characters/hooded_spirit/character.json"), settings, error);
    REQUIRE_MESSAGE(cues, error);
    const auto mood = cues->moods.find(leaves->mood);
    REQUIRE((mood != cues->moods.end() && mood->second.again));
    const double leaving = leaves->to[0].when[0].value;
    CHECK_MESSAGE(mood->second.again->toSeconds < leaving, "[mn-breath]");
    for (std::uint64_t monster = 1; monster <= 20; ++monster) {
        MonsterVoiceWatch voice(monster);
        static_cast<void>(voice.Observe(*cues, {.mood = "wary"}, 0.0, std::nullopt));
        std::size_t breaths = 0;
        for (int frame = 0; frame < static_cast<int>(leaving * 60.0); ++frame) {
            breaths += voice.Observe(*cues, {.mood = leaves->mood}, 0.1 + static_cast<double>(frame) / 60.0, std::nullopt).size();
        }
        CHECK_MESSAGE(breaths >= 1U, "[mn-breath] of " << monster);
    }
    const auto gains = HeardGains(mood->second.again->cue, {0, 0, 0}, 0, {0, 0, 6}, true, settings);
    REQUIRE_MESSAGE(gains, "[mn-breath] 6 m away");
    CHECK_MESSAGE((gains->left > 0.0F && gains->right > 0.0F), "[mn-breath]");
}

// (pvp-monster-melee-brains declaration 6.1: A12.)
TEST_CASE("PvP sound settings: the shipped stalker that is wary again and again growls no oftener than its quiet seconds let it") {
    std::string error;
    const auto cues = ParseMonsterCues(FileText(std::string(PVP_CONTENT_ROOT) + "/characters/hooded_spirit/character.json"), ProductSettings(), error);
    REQUIRE_MESSAGE(cues, error);
    const auto wary = cues->moods.find("wary");
    REQUIRE((wary != cues->moods.end() && wary->second.enter));
    const double quiet = wary->second.enter->quietSeconds;
    // It comes to it again after so long: unless it is kept quiet for longer, nothing here is.
    constexpr double kHalf = 0.5, kAgain = 2.0 * kHalf;
    CHECK_MESSAGE(quiet > kAgain, "[mb-growl] " << quiet);
    MonsterVoiceWatch voice(1);
    std::vector<double> growls;
    for (int half = 0; half < 120; ++half) {
        const double now = kHalf * half;
        const auto heard = voice.Observe(*cues, {.mood = half % 2 == 0 ? "calm" : "wary"}, now, std::nullopt);
        if (std::ranges::find(heard, &wary->second.enter->cue) != heard.end()) growls.push_back(now);
    }
    REQUIRE_MESSAGE(growls.size() > 1U, "[mb-growl] " << growls.size());
    for (std::size_t i = 1; i < growls.size(); ++i) CHECK_MESSAGE(growls[i] - growls[i - 1] >= quiet, "[mb-growl] after " << growls[i] - growls[i - 1] << " s");
}

TEST_CASE("PvP footstep tracker steps every stride on the ground and lands once") {
    SoundSettings settings = ProductSettings();
    settings.footsteps = SoundSettings::Footsteps{.strideDistance = 1, .teleportDistance = 2};
    FootstepTracker steps;
    using Step = FootstepTracker::Step;
    CHECK(steps.Observe({0, 0, 0}, true, false, 1, settings.footsteps) == Step::None); // the first sample only starts
    CHECK(steps.Observe({0.6F, 0, 0}, true, false, 1, settings.footsteps) == Step::None);
    CHECK(steps.Observe({1.2F, 0, 0}, true, false, 1, settings.footsteps) == Step::Footstep);
    CHECK(steps.Observe({1.8F, 0, 0}, true, false, 1, settings.footsteps) == Step::None);
    CHECK(steps.Observe({2.4F, 0, 0}, true, false, 1, settings.footsteps) == Step::Footstep);
    // In the air no steps, however far; touching down is one landing.
    CHECK(steps.Observe({3.4F, 1, 0}, false, false, 1, settings.footsteps) == Step::None);
    CHECK(steps.Observe({4.4F, 1, 0}, false, false, 1, settings.footsteps) == Step::None);
    CHECK(steps.Observe({4.5F, 0, 0}, true, false, 1, settings.footsteps) == Step::Landing);
    CHECK(steps.Observe({4.6F, 0, 0}, true, false, 1, settings.footsteps) == Step::None);
    // Standing still never steps.
    CHECK(steps.Observe({4.6F, 0, 0}, true, false, 1, settings.footsteps) == Step::None);
    // A teleport or a new life restarts silently.
    CHECK(steps.Observe({20, 0, 0}, true, false, 1, settings.footsteps) == Step::None);
    CHECK(steps.Observe({20.9F, 0, 0}, false, false, 1, settings.footsteps) == Step::None);
    CHECK(steps.Observe({20.9F, 0, 0}, true, false, 2, settings.footsteps) == Step::None); // new life: no landing replay
}

TEST_CASE("PvP footsteps: a crouched walk is silent and does not count toward the next step; a crouched landing sounds") {
    SoundSettings settings = ProductSettings();
    settings.footsteps = SoundSettings::Footsteps{.strideDistance = 1, .teleportDistance = 2};
    FootstepTracker steps;
    using Step = FootstepTracker::Step;
    CHECK(steps.Observe({0, 0, 0}, true, false, 1, settings.footsteps) == Step::None);
    CHECK(steps.Observe({0.9F, 0, 0}, true, false, 1, settings.footsteps) == Step::None);
    // Crouched, a whole stride and more passes without a step.
    CHECK(steps.Observe({1.8F, 0, 0}, true, true, 1, settings.footsteps) == Step::None);
    CHECK(steps.Observe({2.7F, 0, 0}, true, true, 1, settings.footsteps) == Step::None);
    // Standing again: the stride starts over (the crouched distance and the 0.9 before it are not counted).
    CHECK(steps.Observe({3.6F, 0, 0}, true, false, 1, settings.footsteps) == Step::None);
    CHECK(steps.Observe({4.5F, 0, 0}, true, false, 1, settings.footsteps) == Step::Footstep);
    // Falling off a ledge crouched still lands.
    CHECK(steps.Observe({5.0F, 1, 0}, false, true, 1, settings.footsteps) == Step::None);
    CHECK(steps.Observe({5.5F, 0, 0}, true, true, 1, settings.footsteps) == Step::Landing);
}

TEST_CASE("PvP heard gains: a cue beyond its maximum distance is not played; the map between lowers it by the occluded gain") {
    const SoundSettings settings = ProductSettings();
    REQUIRE(settings.cues[static_cast<std::size_t>(SoundCue::Footstep)]);
    REQUIRE(settings.spatial);
    const SoundSettings::Cue& footstep = *settings.cues[static_cast<std::size_t>(SoundCue::Footstep)];
    const float occludedGain = settings.spatial->occludedGain;
    REQUIRE(footstep.maximumDistance < 1000.0F);
    REQUIRE(occludedGain > 0.0F);
    REQUIRE(occludedGain < 1.0F);
    const Vec3 ear{0, 0, 0};
    const auto near = HeardGains(SoundCue::Footstep, ear, 0, {0, 0, 2}, false, settings);
    REQUIRE(near);
    const auto expected = SpatialGains(ear, 0, {0, 0, 2}, footstep.volume, *settings.spatial);
    CHECK(near->left == doctest::Approx(expected.left));
    CHECK(near->right == doctest::Approx(expected.right));
    // Just inside and just beyond its distance (measured in 3D).
    CHECK(HeardGains(SoundCue::Footstep, ear, 0, {0, 0, footstep.maximumDistance - 0.1F}, false, settings));
    CHECK_FALSE(HeardGains(SoundCue::Footstep, ear, 0, {0, footstep.maximumDistance, 0.5F}, false, settings));
    // The remote shot carries farther than a step.
    CHECK(HeardGains(SoundCue::RemoteShot, ear, 0, {0, 0, footstep.maximumDistance + 1}, false, settings));
    const auto behind = HeardGains(SoundCue::Footstep, ear, 0, {0, 0, 2}, true, settings);
    REQUIRE(behind);
    CHECK(behind->left == doctest::Approx(near->left * occludedGain));
    CHECK(behind->right == doctest::Approx(near->right * occludedGain));
    // A cue without a maximum distance is heard however far.
    SoundSettings unlimited = settings;
    unlimited.cues[static_cast<std::size_t>(SoundCue::Footstep)]->maximumDistance = std::numeric_limits<float>::infinity();
    CHECK(HeardGains(SoundCue::Footstep, ear, 0, {0, 0, 10000}, false, unlimited));
}

TEST_CASE("PvP hit taken sounds for a new hit and the killing one, never for a new life's first state") {
    CHECK(HitTakenSounds(HitFeedbackOutcome::Played));
    CHECK(HitTakenSounds(HitFeedbackOutcome::SuppressedDead)); // the killing blow sounds, though it does not flash
    CHECK_FALSE(HitTakenSounds(HitFeedbackOutcome::SuppressedNewLife));
    CHECK_FALSE(HitTakenSounds(HitFeedbackOutcome::None));
}

TEST_CASE("PvP sound groups: a sound is sent at its gains times its group's coefficient") {
    SoundSettings settings = ProductSettings();
    const auto effects = FindGroup(settings, "effects");
    REQUIRE(effects);
    CHECK_FALSE(FindGroup(settings, "music"));
    REQUIRE(settings.groups);
    (*settings.groups)[*effects].coefficient = 0.5F;
    const auto centred = Grouped(CentredGains(0.8F), *effects, settings);
    CHECK(centred.left == doctest::Approx(0.4));
    CHECK(centred.right == doctest::Approx(0.4));
    const auto heard = HeardGains(SoundCue::Footstep, {0, 0, 0}, 0, {1, 0, 2}, false, settings);
    REQUIRE(heard);
    const auto sent = Grouped(*heard, *effects, settings);
    CHECK(sent.left == doctest::Approx(heard->left * 0.5F));
    CHECK(sent.right == doctest::Approx(heard->right * 0.5F));
    // A group at 0 is silent.
    (*settings.groups)[*effects].coefficient = 0.0F;
    CHECK(Grouped(CentredGains(1), *effects, settings).left == doctest::Approx(0));
}

TEST_CASE("PvP sound gains: a sound's own gain scales its cue's gains, each side at most 4") {
    const StereoGains scaled = Scaled({0.5F, 0.25F}, 2.0F);
    CHECK_MESSAGE(scaled.left == doctest::Approx(1.0), "[sound-scaled]");
    CHECK_MESSAGE(scaled.right == doctest::Approx(0.5), "[sound-scaled]");
    // The loudest a file may write: a cue's volume of 4 and a sound's gain of 4 are sent at 4, not 16.
    const StereoGains loudest = Scaled(CentredGains(4.0F), 4.0F);
    CHECK_MESSAGE(loudest.left == doctest::Approx(4.0), "[sound-scaled-at-most]");
    CHECK_MESSAGE(loudest.right == doctest::Approx(4.0), "[sound-scaled-at-most]");
}

TEST_CASE("PvP event sounds: a weapon's event names its clip, sync, gain and a group of the sound settings") {
    const SoundSettings settings = ProductSettings();
    std::string error;
    const auto sound = ParseEventSound(EventSoundsText(), "magazine_in", settings, error);
    REQUIRE_MESSAGE(sound, error);
    CHECK(sound->clip == "object_fps_pvp.audio.gun_reload");
    CHECK(sound->syncSeconds == doctest::Approx(0.33));
    CHECK(sound->gain == doctest::Approx(0.8));
    CHECK(sound->group == *FindGroup(settings, "effects"));
    // The sync point is optional (v8-arch-gyo2-shot-sound-sync-offset): none written is the clip's start.
    const auto unsynced = ParseEventSound(Changed("\"sync_seconds\": 0.33, ", "", EventSoundsText()), "magazine_in", settings, error);
    REQUIRE_MESSAGE(unsynced, error);
    CHECK_MESSAGE(unsynced->syncSeconds == 0.0F, "[sound-sync-optional]");
    for (const auto& [what, text, event] : std::vector<std::tuple<std::string, std::string, std::string>>{
             {"version 1", Changed("\"version\": 2", "\"version\": 1", EventSoundsText()), "magazine_in"},
             {"no group", Changed("\"gain\": 0.8, \"group\": \"effects\"", "\"gain\": 0.8", EventSoundsText()), "magazine_in"},
             {"a group the settings lack", Changed("\"gain\": 0.8, \"group\": \"effects\"", "\"gain\": 0.8, \"group\": \"music\"", EventSoundsText()),
              "magazine_in"},
             {"no clip", Changed("\"object_fps_pvp.audio.gun_reload\"", "\"\"", EventSoundsText()), "magazine_in"},
             {"a gain above 4", Changed("\"gain\": 0.8", "\"gain\": 4.5", EventSoundsText()), "magazine_in"},
             {"a negative sync", Changed("\"sync_seconds\": 0.33", "\"sync_seconds\": -0.1", EventSoundsText()), "magazine_in"},
             {"a shot's negative sync",
              Changed("\"object_fps_pvp.audio.gun_shoot\", \"gain\"", "\"object_fps_pvp.audio.gun_shoot\", \"sync_seconds\": -0.1, \"gain\"",
                      EventSoundsText()),
              "shoot"},
             {"another event", EventSoundsText(), "magazine_out"}}) {
        CAPTURE(what);
        CHECK_FALSE(ParseEventSound(text, event, settings, error));
        CHECK_FALSE(error.empty());
    }
    // The shot sound is the weapon's too (unarmed-punch declaration 4.8): the Nailer's and the AK's, as shipped (no sync
    // point: from the clip's start).
    for (const char* weapon : {"nailer_v2", "patchwood_ak"}) {
        CAPTURE(weapon);
        const auto shot = ParseEventSound(FileText(std::string(PVP_CONTENT_ROOT) + "/weapons/" + weapon + "/viewmodel/viewmodel.event_sounds.json"),
                                          "shoot", settings, error);
        REQUIRE_MESSAGE(shot, error);
        CHECK_MESSAGE(shot->clip == "object_fps_pvp.audio.gun_shoot", "[sound-weapon-shot]");
        CHECK(shot->syncSeconds == doctest::Approx(0));
        CHECK(shot->gain == doctest::Approx(1));
        CHECK(shot->group == *FindGroup(settings, "effects"));
    }
}

TEST_CASE("PvP event sounds: a sound's sync point is the frames of its clip before it, to the nearest frame") {
    EventSound sound;
    CHECK_MESSAGE(ClipFrameAt(sound, 0.0, 48000) == 0U, "[sound-sync-frames] none: the clip's start");
    sound.syncSeconds = 0.25F;
    CHECK_MESSAGE(ClipFrameAt(sound, 0.0, 48000) == 12000U, "[sound-sync-frames]");
    CHECK_MESSAGE(ClipFrameAt(sound, 0.0, 44100) == 11025U, "[sound-sync-frames] at the rate given");
    sound.syncSeconds = 10.6F / 48000.0F; // 10.6 frames
    CHECK_MESSAGE(ClipFrameAt(sound, 0.0, 48000) == 11U, "[sound-sync-frames] the nearest frame");
    sound.syncSeconds = 1e9F;
    CHECK_MESSAGE(ClipFrameAt(sound, 0.0, 48000) == std::numeric_limits<std::uint32_t>::max(), "[sound-sync-frames] past any clip: the largest");
    // Before the clip's start, or not a number (a sync the parser refuses, set by hand): its first frame.
    sound.syncSeconds = -0.5F;
    CHECK_MESSAGE(ClipFrameAt(sound, 0.0, 48000) == 0U, "[sound-sync-frames] before the clip: its first frame");
    sound.syncSeconds = std::numeric_limits<float>::quiet_NaN();
    CHECK_MESSAGE(ClipFrameAt(sound, 0.0, 48000) == 0U, "[sound-sync-frames] not a number: its first frame");
}

// v8-arch-gyo2-unarmed-punch-review-fixes: one model for a shot's and a reload's sound -- the sync point is heard at the
// event; a play that starts at another time starts where its clip is then.
TEST_CASE("PvP event sounds: a play that starts after or before its event starts that far from its sync point") {
    EventSound sound;
    sound.syncSeconds = 0.33F;
    const double sync = static_cast<double>(sound.syncSeconds);
    CHECK_MESSAGE(ClipFrameAt(sound, -sync, 48000) == 0U, "[sound-clip-frame-at] its sync before the event: the clip's start");
    CHECK_MESSAGE(ClipFrameAt(sound, -sync + 0.05, 48000) == 2400U, "[sound-clip-frame-at] 50 ms late: 50 ms into its clip");
    CHECK_MESSAGE(ClipFrameAt(sound, 0.1, 48000) == 20640U, "[sound-clip-frame-at] 0.1 s after the event: 0.43 s into its clip");
    CHECK_MESSAGE(ClipFrameAt(sound, -1.0, 48000) == 0U, "[sound-clip-frame-at] earlier than its start: its first frame");
}

// The play of an event's sound as it is sent: its start ahead within the lookahead is sent that much later from the
// clip's start (no part cut off); a start already passed is sent now that far into its clip; one further ahead waits.
TEST_CASE("PvP event sounds: a play is sent ahead to its start, or now into its clip once its start has passed") {
    EventSound sound;
    sound.syncSeconds = 0.25F;
    constexpr double kStep = 0.015625;
    CHECK_MESSAGE(!StartOf(sound, -0.5, kStep, 48000), "[sound-start-of] its start 0.25 s ahead: not yet");
    const auto ahead = StartOf(sound, -0.26, kStep, 48000);
    REQUIRE_MESSAGE(ahead, "[sound-start-of] its start 10 ms ahead, within the step");
    CHECK_MESSAGE(ahead->delaySeconds == doctest::Approx(0.01), "[sound-start-of] sent that much later");
    CHECK_MESSAGE(ahead->clipFrame == 0U, "[sound-start-of] from the clip's start");
    CHECK_MESSAGE((StartOf(sound, -0.25, kStep, 48000) == SoundStart{0.0, 0}), "[sound-start-of] at its start: now, from the start");
    CHECK_MESSAGE((StartOf(sound, -0.2, kStep, 48000) == SoundStart{0.0, 2400}), "[sound-start-of] 50 ms past its start: now, 50 ms in");
    CHECK_MESSAGE((StartOf(sound, 0.0, kStep, 48000) == SoundStart{0.0, 12000}), "[sound-start-of] at the event: now, from its sync point");
}

TEST_CASE("PvP record watch: a larger tick sounds once; the first observation and an unchanged tick do not") {
    RecordWatch watch;
    CHECK_FALSE(watch.Observe(40)); // a join: what happened before is not heard
    CHECK_FALSE(watch.Observe(40));
    CHECK(watch.Observe(41));
    CHECK_FALSE(watch.Observe(41));
    CHECK(watch.Observe(90));
    RecordWatch fresh;
    CHECK_FALSE(fresh.Observe(0));
    CHECK(fresh.Observe(7)); // the first time it happens after a join
}

namespace {
using Cues = PlayerSoundWatch::Cues;
bool Has(const Cues& cues, const SoundCue cue) { return cues[static_cast<std::size_t>(cue)]; }
// A living player holding a weapon with these ticks; no click, nothing picked up yet.
PlayerSoundState Holding(const WeaponChangeTicks ticks) {
    PlayerSoundState state;
    state.held = ticks;
    return state;
}
PlayerSoundState Dead(const std::uint64_t lifeTick, const bool dead = true) {
    PlayerSoundState state;
    state.dead = dead;
    state.lifeTick = lifeTick;
    return state;
}
} // namespace

TEST_CASE("PvP player sounds: put away when a change begins with a weapon in hand, taken out when it is drawn") {
    using Ticks = WeaponChangeTicks;
    PlayerSoundWatch watch;
    CHECK(watch.Observe(Holding(Ticks{10, false, 20})).none()); // the first observation only stands
    CHECK(watch.Observe(Holding(Ticks{10, false, 20})).none());
    // A change begins: the weapon in hand is put away (once, however long it takes).
    Cues heard = watch.Observe(Holding(Ticks{100, true, 20}));
    CHECK(Has(heard, SoundCue::WeaponHolster));
    CHECK(heard.count() == 1U);
    CHECK_MESSAGE(watch.Observe(Holding(Ticks{100, true, 20})).none(), "[sound-holster-once] the change still under way");
    // The other is taken out: its ready tick moves on.
    heard = watch.Observe(Holding(Ticks{100, false, 130}));
    CHECK(Has(heard, SoundCue::WeaponDraw));
    CHECK(heard.count() == 1U);
    CHECK(watch.Observe(Holding(Ticks{100, false, 130})).none());
    // Cut short while taking out: another change puts it away again.
    CHECK(Has(watch.Observe(Holding(Ticks{120, true, 130})), SoundCue::WeaponHolster));
    // A whole change between two observations: the change is over when seen, only the weapon now in hand is heard
    // coming out.
    heard = watch.Observe(Holding(Ticks{200, false, 240}));
    CHECK(Has(heard, SoundCue::WeaponDraw));
    CHECK_FALSE(Has(heard, SoundCue::WeaponHolster));
    // A new life: ActiveItem's ready tick back to 0 -- not a draw.
    CHECK_MESSAGE(watch.Observe(Holding(Ticks{0, false, 0})).none(), "[sound-respawn-not-draw]");
    // The next real change is heard.
    CHECK(Has(watch.Observe(Holding(Ticks{300, true, 0})), SoundCue::WeaponHolster));
    CHECK(Has(watch.Observe(Holding(Ticks{300, false, 330})), SoundCue::WeaponDraw));
    // Holding nothing: nothing to put away, and what was seen stands.
    CHECK(watch.Observe(PlayerSoundState{}).none());
    // In hand again with ActiveItem's ticks as they were -- not a draw. (A weapon picked up empty-handed came so until
    // v8-arch-gyo2-unarmed-pickup-sync-seconds; now it is a change, heard as one.)
    CHECK_MESSAGE(watch.Observe(Holding(Ticks{300, false, 330})).none(), "[sound-pickup-not-draw]");
}

TEST_CASE("PvP player sounds: the first observation that holds a weapon is where its change stands, even after ones without") {
    using Ticks = WeaponChangeTicks;
    PlayerSoundWatch watch;
    // Seen first with nothing in hand (its weapon's picture comes a frame later), then in the middle of a change.
    CHECK(watch.Observe(PlayerSoundState{}).none());
    CHECK_MESSAGE(watch.Observe(Holding(Ticks{100, true, 20})).none(), "[sound-change-first-held]");
    CHECK(Has(watch.Observe(Holding(Ticks{100, false, 130})), SoundCue::WeaponDraw));
}

TEST_CASE("PvP player sounds: a death sounds once; the first observation and a new life do not") {
    PlayerSoundWatch watch;
    CHECK(watch.Observe(Dead(5, false)).none());
    Cues heard = watch.Observe(Dead(50));
    CHECK(Has(heard, SoundCue::PlayerDeath));
    CHECK(heard.count() == 1U);
    CHECK_MESSAGE(watch.Observe(Dead(50)).none(), "[sound-death-once] the same death seen again");
    CHECK(watch.Observe(Dead(80, false)).none()); // the new life
    CHECK(Has(watch.Observe(Dead(120)), SoundCue::PlayerDeath));
    PlayerSoundWatch late;
    CHECK(late.Observe(Dead(50)).none()); // seen first already dead
    CHECK_MESSAGE(late.Observe(Dead(50)).none(), "[sound-death-first-seen]");
    CHECK(late.Observe(Dead(80, false)).none());
    CHECK(Has(late.Observe(Dead(90)), SoundCue::PlayerDeath));
}

TEST_CASE("PvP player sounds: an empty click and a pickup each sound once for a new tick of their record") {
    PlayerSoundWatch watch;
    PlayerSoundState state;
    state.dryTick = 40;
    CHECK(watch.Observe(state).none()); // a join: what happened before is not heard; the pickup's record is not here yet
    state.pickupTick = 30;
    CHECK_MESSAGE(watch.Observe(state).none(), "[sound-pickup-first-known] where the record stands");
    state.dryTick = 41;
    Cues heard = watch.Observe(state);
    CHECK(Has(heard, SoundCue::DryFire));
    CHECK(heard.count() == 1U);
    CHECK(watch.Observe(state).none());
    state.pickupTick = 55;
    heard = watch.Observe(state);
    CHECK(Has(heard, SoundCue::ItemPickup));
    CHECK(heard.count() == 1U);
    CHECK(watch.Observe(state).none());
}

TEST_CASE("PvP player sounds: a use begun, and one over at its tick; one given up before, a join in the middle of one and a new use at once") {
    const auto using_ = [](const std::uint64_t start, const std::uint64_t end, const std::uint64_t tick) {
        PlayerSoundState state;
        state.use = UseTicks{start, end};
        state.tick = tick;
        return state;
    };
    PlayerSoundWatch watch;
    CHECK(watch.Observe(using_(0, 0, 90)).none());
    Cues heard = watch.Observe(using_(100, 292, 100));
    CHECK_MESSAGE((Has(heard, SoundCue::UseBegin) && heard.count() == 1U), "[sound-use-begin]");
    CHECK_MESSAGE(watch.Observe(using_(100, 292, 291)).none(), "[sound-use-begin] once");
    heard = watch.Observe(using_(0, 0, 292));
    CHECK_MESSAGE((Has(heard, SoundCue::UseEnd) && heard.count() == 1U), "[sound-use-end]");
    CHECK_MESSAGE(watch.Observe(using_(0, 0, 293)).none(), "[sound-use-end] once");
    // Given up a tick before its end.
    CHECK(Has(watch.Observe(using_(300, 492, 300)), SoundCue::UseBegin));
    CHECK_MESSAGE(watch.Observe(using_(0, 0, 491)).none(), "[sound-use-given-up]");
    CHECK_MESSAGE(watch.Observe(using_(0, 0, 600)).none(), "[sound-use-given-up] nor later");
    // Over, and the next one begun, between two observations.
    CHECK(Has(watch.Observe(using_(700, 800, 700)), SoundCue::UseBegin));
    heard = watch.Observe(using_(805, 905, 806));
    CHECK_MESSAGE((Has(heard, SoundCue::UseBegin) && Has(heard, SoundCue::UseEnd)), "[sound-use-end] the next at once");
    // Seen first in the middle of one: it did not begin now; its end is heard.
    PlayerSoundWatch late;
    CHECK_MESSAGE(late.Observe(using_(100, 292, 200)).none(), "[sound-use-first-seen]");
    CHECK_MESSAGE(Has(late.Observe(using_(0, 0, 292)), SoundCue::UseEnd), "[sound-use-first-seen]");
}

TEST_CASE("sound: every sound in the catalog loads with the Engine's WavLoader as 48 kHz PCM16, and every cue's clip is one") {
    namespace Json = GYO::Engine::Json;
    namespace Audio = GYO::Engine::Audio;
    namespace Asset = GYO::Engine::Asset;
    const std::string root = PVP_CONTENT_ROOT;
    const std::string catalogText = FileText(root + "/asset_catalog.json");
    auto document = Json::Parse(catalogText);
    REQUIRE(document);
    auto catalog = document->Root().AsObject();
    REQUIRE(catalog);
    auto assets = catalog->Find("assets");
    REQUIRE(assets);
    auto list = assets->AsArray();
    REQUIRE(list);
    std::map<std::string, std::string> sounds;
    const auto text = [](const Json::ObjectView& object, const std::string_view key) {
        const auto member = object.Find(key);
        REQUIRE_MESSAGE(member, key);
        const auto value = member->AsString();
        REQUIRE_MESSAGE(value, key);
        return std::string(*value);
    };
    for (const Json::Value entry : *list) {
        auto object = entry.AsObject();
        REQUIRE(object);
        if (text(*object, "type") != "sound") continue;
        sounds.emplace(text(*object, "id"), text(*object, "path"));
    }
    for (const auto& [id, path] : sounds) {
        CAPTURE(id);
        std::ifstream file(root + "/" + path, std::ios::binary);
        REQUIRE(file);
        const std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        Asset::LoadContext context(Asset::AssetId(id), path, Audio::WavLoader::kDefaultMaxBytes);
        const auto clip = Audio::WavLoader{}.Load(std::as_bytes(std::span(bytes.data(), bytes.size())), Audio::WavSettings{}, context);
        CHECK_MESSAGE(clip.has_value(), "[sound-assets-load] " << path);
        if (clip) CHECK(clip->View().frames > 0U);
    }
    // The cues of the shipped settings (those its author leaves in; the shot cues have no clip: their sound is the
    // weapon's) and each weapon's reload and shot sounds name clips of the catalog.
    std::set<std::string> named;
    std::string unread;
    const auto shipped = ParseSoundSettings(FileText(root + "/audio/sfx.json"), unread);
    REQUIRE_MESSAGE(shipped, unread);
    for (const auto& cue : shipped->cues) {
        if (cue && !cue->clip.empty()) named.insert(cue->clip);
    }
    for (const char* weapon : {"nailer_v2", "patchwood_ak"}) {
        for (const char* event : {"magazine_in", "shoot"}) {
            CAPTURE(weapon);
            CAPTURE(event);
            std::string error;
            const auto sound = ParseEventSound(FileText(root + "/weapons/" + weapon + "/viewmodel/viewmodel.event_sounds.json"), event,
                                               ProductSettings(), error);
            REQUIRE_MESSAGE(sound, error);
            named.insert(sound->clip);
        }
    }
    // And what each character's file says it sounds like.
    std::string error;
    const auto characters = object_fps_pvp::sim::ParseCharacterList(FileText(root + "/characters/characters.json"), error);
    REQUIRE_MESSAGE(characters, error);
    std::size_t sounding = 0;
    for (const std::string& name : characters->names) {
        const auto cues = ParseMonsterCues(FileText(root + "/characters/" + name + "/character.json"), ProductSettings(), error);
        REQUIRE_MESSAGE(cues, error);
        const std::vector<std::string> clips = object_fps_pvp::present::ClipsOf(*cues);
        named.insert(clips.begin(), clips.end());
        sounding += clips.empty() ? 0U : 1U;
    }
    CHECK_MESSAGE(sounding > 0U, "[sound-assets-load] some character sounds");
    for (const std::string& clip : named) CHECK_MESSAGE(sounds.contains(clip), "[sound-assets-load] " << clip << " is not a sound of the catalog");
    for (const char* placeholder : {"weapon_holster", "weapon_draw", "dry_fire", "player_death", "item_pickup"}) {
        CHECK_MESSAGE(sounds.contains(std::string("object_fps_pvp.audio.") + placeholder), "[sound-assets-load] " << placeholder);
    }
}
