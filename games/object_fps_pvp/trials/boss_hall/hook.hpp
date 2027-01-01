#pragma once

// Hangs the hall in the Client's two Worlds of a single player's game: the one the player walks in and the one that is
// drawn. The program (make_play.py) and the test that goes through its screens (cases.cpp) use the same.

#include "hall.hpp"

#include "object_fps_pvp/client/ClientWorld.hpp"
#include "client/MonsterSounds.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/SystemMounts.hpp"

#include "engine/orchestration/Orchestration.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace BossHall {

namespace I = GYO::Engine::Input;
namespace O = GYO::Engine::Orchestration;

// What the two Worlds tell each other, and the program.
struct Hung final {
    std::atomic<int> solid = kNothing;
    std::atomic<bool> back = false, among = false, died = false;
    bool stay = true;            // the doors passed stay open (N), in whichever size
    std::size_t tall = 0;        // which of kDollHeights (H), in whichever size
    std::string name;            // what happens in the hall, for the overlay; empty: no hall is played
    const Hall* hall = nullptr;  // the one played now
    std::array<int, 2> heard{};  // how often each Sound was asked for since the program began
};

// What the hall sounds this frame. The game's own way to sound a thing at a place is a monster's (MonsterSounds), which its
// System writes anew each frame: these are added after it, before they are played.
struct HallSounds final {
    static constexpr bool kInSummary = false;
    std::vector<PC::PlacedSound> now;
};
struct PlaySoundsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.PlaySounds";
};
inline K::SystemResult AddHallSounds(K::ResMut<HallSounds> hall, K::ResMut<PC::MonsterSounds> sounds) {
    if (hall.Read().now.empty()) return {};
    for (PC::PlacedSound& one : std::exchange(hall->now, {})) sounds->now.push_back(std::move(one));
    return {};
}

// Only the screen a single player plays in: in every other one the World they walk in is empty, without even the types.
inline bool Plays(O::WorldSetup& setup) {
    const auto* screens = std::as_const(setup.ProductBuffer()).Find<PC::ScreenDirector>();
    return screens != nullptr && screens->Current().screen == PC::Screen::SoloGame;
}

inline std::shared_ptr<Hung> Hang(O::WorldDescription& solo, O::WorldDescription& frame, std::shared_ptr<PC::ClientContent> content, std::string save) {
    auto hung = std::make_shared<Hung>();
    solo.build = [inner = std::move(solo.build), hung](O::WorldSetup& setup) {
        inner(setup);
        if (!Plays(setup)) return;
        setup.ExchangeIn([hung, drain = Drain{}](K::World& w) mutable -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            HoldShut(w, hung->solid.load());
            const K::EntityId own = PW::OwnPlayer(w);
            if (hung->back.exchange(false)) {
                SendBack(w, own);
                drain.Heal(w, own);
            }
            if (drain.Step(w, own, hung->among.load())) {
                hung->among = false;
                hung->died = true;
            }
            return {};
        });
    };
    frame.build = [inner = std::move(frame.build), hung, content = std::move(content), save = std::move(save)](O::WorldSetup& setup) {
        inner(setup);
        // Another screen, or another game: nothing of the last one's.
        hung->solid = kNothing;
        hung->back = hung->among = hung->died = false;
        hung->name.clear();
        hung->hall = nullptr;
        if (!Plays(setup)) return;
        setup.Registrar().Resource<HallSounds>({.name = "object_fps_pvp.trial.HallSounds"});
        K::SystemOptions sounds = PC::InUpdate("object_fps_pvp.trial.AddHallSounds", {PC::HearMonstersSystem{}});
        sounds.mounts.front().before.push_back(PlaySoundsSystem{});
        setup.Registrar().AddSystem<&AddHallSounds>(std::move(sounds));
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(HallSounds{});
            return {};
        });
        const auto* screens = std::as_const(setup.ProductBuffer()).Find<PC::ScreenDirector>();
        setup.ExchangeIn([hung, content, save, screens, hall = std::make_shared<Hall>(), again = false, other = false, doors = false, grow = false](K::World& w) mutable -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            const auto* keys = w.Resource<I::ButtonInput<I::KeyCode>>();
            const auto* time = w.Resource<GYO::Engine::WorldTime::RealTime>();
            const auto pressed = [keys](const I::KeyCode key, bool& was) {
                const bool is = keys != nullptr && keys->Pressed(key);
                const bool fresh = is && !was;
                was = is;
                return fresh;
            };
            const bool change = pressed(I::KeyCode::N, doors);
            hung->stay = hung->stay != change;
            hall->Stay(hung->stay);
            if (pressed(I::KeyCode::H, grow)) hung->tall = (hung->tall + 1) % std::size(kDollHeights);
            hall->Tall(kDollHeights[hung->tall]);
            hall->Frame(w, time != nullptr ? static_cast<float>(static_cast<double>(time->delta) / 1e9) : 0.0F, pressed(I::KeyCode::V, again) || change);
            if (hung->died.exchange(false)) hall->Died();
            if (hall->TakeBack()) hung->back = true;
            hung->among = hall->Among();
            hung->solid = hall->Solid();
            for (const Heard& one : hall->TakeHeard()) {
                constexpr std::array<std::pair<const char*, float>, 2> kSounds{{{"slide", 0.7F}, {"slam", 1.3F}}};
                const auto& [clip, volume] = kSounds[static_cast<std::size_t>(one.sound)];
                ++hung->heard[static_cast<std::size_t>(one.sound)];
                w.ResourceMut<HallSounds>()->now.push_back({{.clip = std::string("object_fps_pvp.trial.boss_hall.") + clip, .volume = volume, .maximumDistance = 60.0F, .group = 0}, one.at});
            }
            hung->name = hall->Name();
            hung->hall = hall.get();
            // The other size: begun as the level editor's play is, once this one's has answered (before, it would close the window).
            const auto* sim = w.Resource<PC::ClientView>();
            const auto* rules = w.Resource<PW::GameRules>();
            auto* request = w.ResourceMut<PC::ScreenRequest>();
            if (pressed(I::KeyCode::B, other) && hall->Ready() && sim != nullptr && sim->started && rules != nullptr && request != nullptr && !request->next && screens->Current().play) {
                const Size& to = kSizes[rules->arena.id == kSizes[0].arena ? 1 : 0];
                PC::PlayRequest asked = *screens->Current().play;
                asked.map = to.arena;
                asked.at = kMiddle + M::Vec3{0.0F, 0.0F, OnTheRooms(kStart, to.radius)};
                std::string error;
                request->next = PC::EnterPlay(*content->game, asked, save, error);
                if (!request->next) GYO::Engine::Base::Log(GYO::Engine::Base::LogLevel::Error, "boss_hall", "the other hall: " + error);
            }
            return {};
        });
    };
    return hung;
}

} // namespace BossHall
