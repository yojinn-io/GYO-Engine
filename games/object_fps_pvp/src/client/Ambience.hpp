#pragma once

// The ambience of where the player is: one sound that goes on over the screens and the maps, and gives way to the next
// place's, each going and coming over audio/sfx.json's fade_seconds.

#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/data/Ambience.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"
#include "object_fps_pvp/sim/Arena.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/audio/Clip.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <optional>
#include <string>
#include <utility>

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

    // Every frame: loads, starts and stops what the above asked for. What the mixer had no room for is sent again.
    void Update(const GYO::Engine::WorldAsset::AssetRequests& requests, const GYO::Engine::WorldAsset::AssetView& view,
                GYO::Engine::Time::TimePoint now);

private:
    struct Playing final {
        std::string clip;
        GYO::Engine::Audio::SoundHandle sound;
        float volume = 0.0F;  // the last one sent
    };
    // Starts the place's sound, silent, once it is loaded.
    void Start(const GYO::Engine::WorldAsset::AssetRequests& requests, const GYO::Engine::WorldAsset::AssetView& view,
               GYO::Engine::Time::TimePoint now);
    [[nodiscard]] bool SendVolume(float volume, GYO::Engine::Time::TimePoint now);
    // False: it plays on, to be let go of again.
    [[nodiscard]] bool LetGo(GYO::Engine::Time::TimePoint now);

    GYO::Engine::Audio::Submitter submitter_;
    std::optional<data::Ambience> place_;
    GYO::Engine::Time::Duration fade_{};
    std::optional<Playing> playing_;
    // The place's sound until it plays: the mixer holds what plays.
    GYO::Engine::Asset::Handle<GYO::Engine::Audio::Clip> loading_;
    // The place's sound did not load: told, and not asked for again while the player is there.
    bool unheard_ = false;
    // When the last sound let go of has ended: the mixer gives its clip back on this submitter's next call after that.
    std::optional<GYO::Engine::Time::TimePoint> ended_;
};

// In every screen but the start screen (it is the boot logo's): goes to the screen's place, and plays it. arena: the one
// a game screen plays (null: another screen). Without the mixer or audio/sfx.json's ambience section nothing is registered.
//   Main/Update     GoToMatchArena        a multiplayer game not told its arena: there once the Match has it joined
//   Main/Update     PlayAmbience
void BuildAmbience(O::WorldSetup& setup, const ScreenChange& change, const present::SoundSettings& sound, const sim::ArenaContent* arena);

} // namespace object_fps_pvp::client
