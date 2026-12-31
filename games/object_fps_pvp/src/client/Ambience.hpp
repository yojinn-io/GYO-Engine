#pragma once

// The ambience of where the player is: one sound that goes on over the screens and the maps, and gives way to the next
// place's, each going and coming over audio/sfx.json's fade_seconds. A place is a map, a box in one (world/SoundAreas.hpp)
// or a screen without a map.

#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/data/Ambience.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/SoundAreas.hpp"

#include "client/SoundFades.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace O = GYO::Engine::Orchestration;

// The Product's one (its buffer): a World is built again for every screen and map, and the sound goes on.
class Ambience final {
public:
    // The submitter is its own: what it holds of the mixer is only the ambience's.
    explicit Ambience(GYO::Engine::Audio::Submitter submitter) : submitter_(std::move(submitter)) {}

    // The place the player is in now (none: a silent one), with the volume it is heard at. What plays already goes on, at
    // that volume; anything else goes, and this comes, each over the seconds.
    void GoTo(const std::optional<data::Ambience>& place, double seconds);
    // The one way its volume changes: once, to this over the seconds, which the mixer carries out. Not for a value every
    // frame: a change starts only after the mixer's schedule delay, and one sent before that takes its place, so the
    // volume would stand still for as long as they are sent.
    void ChangeVolume(float volume, double seconds);
    [[nodiscard]] bool HasPlace() const noexcept { return place_.has_value(); }

    // The player comes to a map, by its arena's id (none: a screen without one), and hears its place. isAgain: it joins
    // again a game it was in; in the map it left, what plays goes on, be it an area's. Whatever a cutscene had made of the
    // volume is over.
    void ComeTo(const std::optional<std::string>& map, const std::optional<data::Ambience>& place, double seconds, bool isAgain,
                GYO::Engine::Time::TimePoint now);
    // Within the map: into an area, or out of all of them (none), where the place is the map's again.
    void MoveTo(std::optional<std::uint32_t> area, const std::optional<data::Ambience>& place, double seconds);
    [[nodiscard]] std::optional<std::uint32_t> Area() const noexcept { return area_; }

    // A cutscene's part of the volume, 0 to 1, which every place's is multiplied by: to this, over the seconds from a time
    // that is not still to come. As ChangeVolume, once and not every frame.
    void ScaleTo(float scale, double seconds, GYO::Engine::Time::TimePoint begins);
    // What it is now, for the sounds that are told their volume every frame.
    [[nodiscard]] float ScaleAt(GYO::Engine::Time::TimePoint now) const noexcept { return scale_.At(now); }

    // Every frame: loads, starts and stops what the above asked for. What the mixer had no room for is sent again.
    void Update(const GYO::Engine::WorldAsset::AssetRequests& requests, const GYO::Engine::WorldAsset::AssetView& view,
                GYO::Engine::Time::TimePoint now);

private:
    struct Playing final {
        std::string clip;
        GYO::Engine::Audio::SoundHandle sound;
        SoundFade volume{};  // the place's, as last sent
        std::optional<GYO::Engine::Time::TimePoint> nextLeg{};
        bool isScaleSent = true;
    };
    // Starts the place's sound, silent, once it is loaded.
    void Start(const GYO::Engine::WorldAsset::AssetRequests& requests, const GYO::Engine::WorldAsset::AssetView& view,
               GYO::Engine::Time::TimePoint now);
    // To what plays, where there is something to send. Where the mixer has no room for it, the next frame sends it.
    void SendVolume(GYO::Engine::Time::TimePoint now);
    // False: it plays on, to be let go of again.
    [[nodiscard]] bool LetGo(GYO::Engine::Time::TimePoint now);

    GYO::Engine::Audio::Submitter submitter_;
    std::optional<data::Ambience> place_;
    GYO::Engine::Time::Duration fade_{};
    std::optional<Playing> playing_;
    // The place's sound until it plays: the mixer holds what plays.
    GYO::Engine::Asset::Handle<GYO::Engine::Audio::Clip> loading_;
    // The place's sound did not load: not asked for again while the player is there.
    bool unheard_ = false;
    std::set<std::string> told_;  // the clips the log has told of

    std::optional<std::string> map_;
    std::optional<std::uint32_t> area_;
    // When each sound of the map was first begun: one come back to is where it would be by now.
    std::map<std::string, GYO::Engine::Time::TimePoint> begun_;
    SoundFade scale_{.from = 1.0F, .to = 1.0F};
};

// In every screen but the start screen (it is the boot logo's): goes to the screen's place, and plays it. arena: the one
// a game screen plays (null: another screen), and areas those of its scene. Without the mixer or audio/sfx.json's ambience section nothing is registered.
//   Main/Update     GoToMatchArena        a multiplayer game not told its arena: there once the Match has it joined
//   Main/Update     MoveAmongSoundAreas   a map with areas: once there, by the own ear (OwnEar)
//   Main/Update     PlayAmbience
void BuildAmbience(O::WorldSetup& setup, const ScreenChange& change, const present::SoundSettings& sound, const sim::ArenaContent* arena,
                   std::vector<world::SoundArea> areas);

} // namespace object_fps_pvp::client
