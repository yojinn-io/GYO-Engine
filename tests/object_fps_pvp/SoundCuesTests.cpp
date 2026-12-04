#include <doctest/doctest.h>

#include "object_fps_pvp/present/SoundCues.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/json/Document.hpp"

#include <cmath>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <map>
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
    CHECK(settings.cues[static_cast<std::size_t>(SoundCue::LocalShot)].clip == "object_fps_pvp.audio.gun_shoot");
    CHECK(settings.cues[static_cast<std::size_t>(SoundCue::HitConfirmed)].clip == "object_fps_pvp.audio.hit_flesh");
    CHECK(settings.cues[static_cast<std::size_t>(SoundCue::DoorOpen)].clip == "object_fps_pvp.audio.door_open");
    CHECK(settings.cues[static_cast<std::size_t>(SoundCue::DoorClose)].clip == "object_fps_pvp.audio.door_close");
    // The placeholders of the sound fill (sound-fill declaration 3.1).
    for (const auto& [cue, clip] : std::vector<std::pair<SoundCue, std::string>>{
             {SoundCue::WeaponHolster, "object_fps_pvp.audio.weapon_holster"},
             {SoundCue::WeaponDraw, "object_fps_pvp.audio.weapon_draw"},
             {SoundCue::DryFire, "object_fps_pvp.audio.dry_fire"},
             {SoundCue::PlayerDeath, "object_fps_pvp.audio.player_death"},
             {SoundCue::ItemPickup, "object_fps_pvp.audio.item_pickup"}}) {
        CAPTURE(SoundCueName(cue));
        CHECK(settings.cues[static_cast<std::size_t>(cue)].clip == clip);
    }
    // Every cue names a group of the settings; the effects group is at full volume.
    for (const SoundSettings::Cue& cue : settings.cues) CHECK(HasGroup(settings, cue.group));
    REQUIRE(settings.groups.contains("effects"));
    CHECK(settings.groups.at("effects") == doctest::Approx(1));
    CHECK(settings.strideDistance > 0);
    std::string error;
    CHECK_FALSE(ParseSoundSettings("{\"version\":6}", error));
    CHECK_FALSE(error.empty());
    for (const auto& [what, text] : std::vector<std::pair<std::string, std::string>>{
             {"version 5", Changed("\"version\": 6", "\"version\": 5")},
             // Event sounds are the weapon's own data since version 3.
             {"version 2's animation_events",
              Changed("\"version\": 6,",
                      "\"version\": 6, \"animation_events\": {\"magazine_in\": {\"cue\": \"reload\", \"sync_seconds\": 0.33}},")},
             {"no groups", Changed("\"groups\": { \"effects\": 1.0 },", "")},
             {"a group above 1", Changed("\"effects\": 1.0", "\"effects\": 1.5")},
             {"a cue without a group", Changed("\"volume\": 0.8, \"group\": \"effects\"", "\"volume\": 0.8")},
             {"a cue's group not among the groups", Changed("\"volume\": 0.8, \"group\": \"effects\"", "\"volume\": 0.8, \"group\": \"music\"")},
             {"a volume above 4", Changed("\"volume\": 0.8", "\"volume\": 9.0")},
             {"no occluded gain", Changed(", \"occluded_gain\": 0.25", "")},
             {"an occluded gain above 1", Changed("\"occluded_gain\": 0.25", "\"occluded_gain\": 1.5")},
             {"a maximum distance of 0", Changed("\"maximum_distance\": 30.0", "\"maximum_distance\": 0")}}) {
        CAPTURE(what);
        CHECK_FALSE(ParseSoundSettings(text, error));
        CHECK_FALSE(error.empty());
    }
}

TEST_CASE("PvP spatial gains pan by bearing with constant power and fall off with distance") {
    SoundSettings settings = ProductSettings();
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

TEST_CASE("PvP footstep tracker steps every stride on the ground and lands once") {
    SoundSettings settings = ProductSettings();
    settings.strideDistance = 1;
    settings.teleportDistance = 2;
    FootstepTracker steps;
    using Step = FootstepTracker::Step;
    CHECK(steps.Observe({0, 0, 0}, true, false, 1, settings) == Step::None); // the first sample only starts
    CHECK(steps.Observe({0.6F, 0, 0}, true, false, 1, settings) == Step::None);
    CHECK(steps.Observe({1.2F, 0, 0}, true, false, 1, settings) == Step::Footstep);
    CHECK(steps.Observe({1.8F, 0, 0}, true, false, 1, settings) == Step::None);
    CHECK(steps.Observe({2.4F, 0, 0}, true, false, 1, settings) == Step::Footstep);
    // In the air no steps, however far; touching down is one landing.
    CHECK(steps.Observe({3.4F, 1, 0}, false, false, 1, settings) == Step::None);
    CHECK(steps.Observe({4.4F, 1, 0}, false, false, 1, settings) == Step::None);
    CHECK(steps.Observe({4.5F, 0, 0}, true, false, 1, settings) == Step::Landing);
    CHECK(steps.Observe({4.6F, 0, 0}, true, false, 1, settings) == Step::None);
    // Standing still never steps.
    CHECK(steps.Observe({4.6F, 0, 0}, true, false, 1, settings) == Step::None);
    // A teleport or a new life restarts silently.
    CHECK(steps.Observe({20, 0, 0}, true, false, 1, settings) == Step::None);
    CHECK(steps.Observe({20.9F, 0, 0}, false, false, 1, settings) == Step::None);
    CHECK(steps.Observe({20.9F, 0, 0}, true, false, 2, settings) == Step::None); // new life: no landing replay
}

TEST_CASE("PvP footsteps: a crouched walk is silent and does not count toward the next step; a crouched landing sounds") {
    SoundSettings settings = ProductSettings();
    settings.strideDistance = 1;
    settings.teleportDistance = 2;
    FootstepTracker steps;
    using Step = FootstepTracker::Step;
    CHECK(steps.Observe({0, 0, 0}, true, false, 1, settings) == Step::None);
    CHECK(steps.Observe({0.9F, 0, 0}, true, false, 1, settings) == Step::None);
    // Crouched, a whole stride and more passes without a step.
    CHECK(steps.Observe({1.8F, 0, 0}, true, true, 1, settings) == Step::None);
    CHECK(steps.Observe({2.7F, 0, 0}, true, true, 1, settings) == Step::None);
    // Standing again: the stride starts over (the crouched distance and the 0.9 before it are not counted).
    CHECK(steps.Observe({3.6F, 0, 0}, true, false, 1, settings) == Step::None);
    CHECK(steps.Observe({4.5F, 0, 0}, true, false, 1, settings) == Step::Footstep);
    // Falling off a ledge crouched still lands.
    CHECK(steps.Observe({5.0F, 1, 0}, false, true, 1, settings) == Step::None);
    CHECK(steps.Observe({5.5F, 0, 0}, true, true, 1, settings) == Step::Landing);
}

TEST_CASE("PvP heard gains: a cue beyond its maximum distance is not played; the map between lowers it by the occluded gain") {
    const SoundSettings settings = ProductSettings();
    const auto& footstep = settings.cues[static_cast<std::size_t>(SoundCue::Footstep)];
    REQUIRE(footstep.maximumDistance < 1000.0F);
    REQUIRE(settings.occludedGain > 0.0F);
    REQUIRE(settings.occludedGain < 1.0F);
    const Vec3 ear{0, 0, 0};
    const auto near = HeardGains(SoundCue::Footstep, ear, 0, {0, 0, 2}, false, settings);
    REQUIRE(near);
    const auto expected = SpatialGains(ear, 0, {0, 0, 2}, footstep.volume, settings);
    CHECK(near->left == doctest::Approx(expected.left));
    CHECK(near->right == doctest::Approx(expected.right));
    // Just inside and just beyond its distance (measured in 3D).
    CHECK(HeardGains(SoundCue::Footstep, ear, 0, {0, 0, footstep.maximumDistance - 0.1F}, false, settings));
    CHECK_FALSE(HeardGains(SoundCue::Footstep, ear, 0, {0, footstep.maximumDistance, 0.5F}, false, settings));
    // The remote shot carries farther than a step.
    CHECK(HeardGains(SoundCue::RemoteShot, ear, 0, {0, 0, footstep.maximumDistance + 1}, false, settings));
    const auto behind = HeardGains(SoundCue::Footstep, ear, 0, {0, 0, 2}, true, settings);
    REQUIRE(behind);
    CHECK(behind->left == doctest::Approx(near->left * settings.occludedGain));
    CHECK(behind->right == doctest::Approx(near->right * settings.occludedGain));
    // A cue without a maximum distance is heard however far.
    SoundSettings unlimited = settings;
    unlimited.cues[static_cast<std::size_t>(SoundCue::Footstep)].maximumDistance = std::numeric_limits<float>::infinity();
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
    settings.groups["effects"] = 0.5F;
    const auto centred = Grouped(CentredGains(0.8F), "effects", settings);
    CHECK(centred.left == doctest::Approx(0.4));
    CHECK(centred.right == doctest::Approx(0.4));
    const auto heard = HeardGains(SoundCue::Footstep, {0, 0, 0}, 0, {1, 0, 2}, false, settings);
    REQUIRE(heard);
    const auto sent = Grouped(*heard, "effects", settings);
    CHECK(sent.left == doctest::Approx(heard->left * 0.5F));
    CHECK(sent.right == doctest::Approx(heard->right * 0.5F));
    // A group at 0 is silent; one the settings do not have is silent too (its readers refuse it).
    settings.groups["effects"] = 0.0F;
    CHECK(Grouped(CentredGains(1), "effects", settings).left == doctest::Approx(0));
    CHECK_FALSE(HasGroup(settings, "music"));
    CHECK(Grouped(CentredGains(1), "music", settings).right == doctest::Approx(0));
}

TEST_CASE("PvP event sounds: a weapon's event names its clip, sync, gain and a group of the sound settings") {
    const SoundSettings settings = ProductSettings();
    std::string error;
    const auto sound = ParseEventSound(EventSoundsText(), "magazine_in", settings, error);
    REQUIRE_MESSAGE(sound, error);
    CHECK(sound->clip == "object_fps_pvp.audio.gun_reload");
    CHECK(sound->syncSeconds == doctest::Approx(0.33));
    CHECK(sound->gain == doctest::Approx(0.8));
    CHECK(sound->group == "effects");
    for (const auto& [what, text, event] : std::vector<std::tuple<std::string, std::string, std::string>>{
             {"version 1", Changed("\"version\": 2", "\"version\": 1", EventSoundsText()), "magazine_in"},
             {"no group", Changed(", \"group\": \"effects\"", "", EventSoundsText()), "magazine_in"},
             {"a group the settings lack", Changed("\"group\": \"effects\"", "\"group\": \"music\"", EventSoundsText()), "magazine_in"},
             {"another event", EventSoundsText(), "magazine_out"}}) {
        CAPTURE(what);
        CHECK_FALSE(ParseEventSound(text, event, settings, error));
        CHECK_FALSE(error.empty());
    }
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

TEST_CASE("PvP weapon change watch: put away when a change begins with a weapon in hand, taken out when it is drawn") {
    using Ticks = WeaponChangeTicks;
    WeaponChangeWatch watch;
    auto heard = watch.Observe(Ticks{10, false, 20});
    CHECK_FALSE(heard.holster); // the first observation only stands
    CHECK_FALSE(heard.draw);
    heard = watch.Observe(Ticks{10, false, 20});
    CHECK_FALSE(heard.holster);
    CHECK_FALSE(heard.draw);
    // A change begins: the weapon in hand is put away (once, however long it takes).
    heard = watch.Observe(Ticks{100, true, 20});
    CHECK(heard.holster);
    CHECK_FALSE(heard.draw);
    CHECK_FALSE(watch.Observe(Ticks{100, true, 20}).holster);
    // The other is taken out: its ready tick moves on.
    heard = watch.Observe(Ticks{100, false, 130});
    CHECK_FALSE(heard.holster);
    CHECK(heard.draw);
    CHECK_FALSE(watch.Observe(Ticks{100, false, 130}).draw);
    // Cut short while taking out: another change puts it away again.
    CHECK(watch.Observe(Ticks{120, true, 130}).holster);
    // A whole change between two observations: both.
    heard = watch.Observe(Ticks{200, false, 240});
    CHECK_FALSE(heard.holster); // the change is over when seen: only the weapon now in hand is heard coming out
    CHECK(heard.draw);
    // A new life: ActiveItem's ready tick back to 0 -- not a draw.
    CHECK_FALSE(watch.Observe(Ticks{0, false, 0}).draw);
    // The next real change is heard.
    CHECK(watch.Observe(Ticks{300, true, 0}).holster);
    CHECK(watch.Observe(Ticks{300, false, 330}).draw);
    // Holding nothing: nothing to put away, and what was seen stands.
    heard = watch.Observe(std::nullopt);
    CHECK_FALSE(heard.holster);
    CHECK_FALSE(heard.draw);
    // A weapon picked up into the empty hand: in hand with ActiveItem's ticks as they were -- not a draw.
    heard = watch.Observe(Ticks{300, false, 330});
    CHECK_FALSE_MESSAGE(heard.draw, "[sound-pickup-not-draw]");
    CHECK_FALSE(heard.holster);
}

TEST_CASE("PvP death watch: a death sounds once; the first observation and a new life do not") {
    DeathWatch watch;
    CHECK_FALSE(watch.Observe(false, 5));
    CHECK(watch.Observe(true, 50));
    CHECK_FALSE(watch.Observe(true, 50)); // the same death seen again
    CHECK_FALSE(watch.Observe(false, 80)); // the new life
    CHECK(watch.Observe(true, 120));
    DeathWatch late;
    CHECK_FALSE(late.Observe(true, 50)); // seen first already dead
    CHECK_FALSE(late.Observe(true, 50));
    CHECK_FALSE(late.Observe(false, 80));
    CHECK(late.Observe(true, 90));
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
    for (const Json::Value entry : *list) {
        auto object = entry.AsObject();
        REQUIRE(object);
        if (*object->Find("type")->AsString() != "sound") continue;
        sounds.emplace(std::string(*object->Find("id")->AsString()), std::string(*object->Find("path")->AsString()));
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
    // The cues and the Nailer's reload sound name clips of the catalog (the five placeholders among them).
    std::set<std::string> named;
    for (const auto& cue : ProductSettings().cues) named.insert(cue.clip);
    std::string error;
    const auto reload = ParseEventSound(EventSoundsText(), "magazine_in", ProductSettings(), error);
    REQUIRE_MESSAGE(reload, error);
    named.insert(reload->clip);
    for (const std::string& clip : named) CHECK_MESSAGE(sounds.contains(clip), "[sound-assets-load] " << clip << " is not a sound of the catalog");
    for (const char* placeholder : {"weapon_holster", "weapon_draw", "dry_fire", "player_death", "item_pickup"}) {
        CHECK_MESSAGE(sounds.contains(std::string("object_fps_pvp.audio.") + placeholder), "[sound-assets-load] " << placeholder);
    }
}
