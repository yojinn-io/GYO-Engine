#pragma once

// Hangs the hall in the Client's two Worlds of a single player's game: the one the player walks in and the one that is
// drawn. The program (make_play.py) and the test that goes through its screens (cases.cpp) use the same.

#include "hall.hpp"

#include "object_fps_pvp/client/ClientWorld.hpp"
#include "client/ScreenBuilds.hpp"

#include "engine/orchestration/Orchestration.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <atomic>
#include <memory>
#include <string>
#include <utility>

namespace BossHall {

namespace I = GYO::Engine::Input;
namespace O = GYO::Engine::Orchestration;

// What the two Worlds tell each other, and the program.
struct Hung final {
    std::atomic<bool> shut = false, back = false;
    std::string name;            // what happens in the hall, for the overlay; empty: no hall is played
    const Hall* hall = nullptr;  // the one played now
    bool collapses = true;       // which of the two plays; kept from one hall to the next
};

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
        setup.ExchangeIn([hung](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            HoldShut(w, hung->shut.load());
            if (hung->back.exchange(false)) SendBack(w, PW::OwnPlayer(w));
            return {};
        });
    };
    frame.build = [inner = std::move(frame.build), hung, content = std::move(content), save = std::move(save)](O::WorldSetup& setup) {
        inner(setup);
        // Another screen, or another game: nothing of the last one's.
        hung->shut = hung->back = false;
        hung->name.clear();
        hung->hall = nullptr;
        if (!Plays(setup)) return;
        const auto* screens = std::as_const(setup.ProductBuffer()).Find<PC::ScreenDirector>();
        setup.ExchangeIn([hung, content, save, screens, hall = std::make_shared<Hall>(), again = false, other = false, another = false](K::World& w) mutable -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            const auto* keys = w.Resource<I::ButtonInput<I::KeyCode>>();
            const auto* time = w.Resource<GYO::Engine::WorldTime::RealTime>();
            const auto pressed = [keys](const I::KeyCode key, bool& was) {
                const bool is = keys != nullptr && keys->Pressed(key);
                const bool fresh = is && !was;
                was = is;
                return fresh;
            };
            if (pressed(I::KeyCode::N, another)) hung->collapses = !hung->collapses;
            hall->Frame(w, time != nullptr ? static_cast<float>(static_cast<double>(time->delta) / 1e9) : 0.0F, pressed(I::KeyCode::V, again), hung->collapses);
            if (hall->TakeBack()) hung->back = true;
            hung->shut = hall->Shut();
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
                asked.at = {kMiddle.x + kStartX, 0.0F, kMiddle.z - to.radius - kStartZ};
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
