#pragma once

// Hangs the hall in the Client's two Worlds of a single player's game: the one the player walks in and the one that is
// drawn. The program (make_play.py) and the test that goes through its screens (cases.cpp) use the same.

#include "hall.hpp"

#include "object_fps_pvp/client/ClientWorld.hpp"
#include "client/MonsterSounds.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/SystemMounts.hpp"

#include "engine/orchestration/Orchestration.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace BossHall {

namespace I = GYO::Engine::Input;
namespace O = GYO::Engine::Orchestration;
namespace Ui = GYO::Engine::Ui;

// What the two Worlds tell each other, and the program.
struct Hung final {
    std::atomic<int> solid = kNothing;
    std::atomic<bool> back = false, among = false, died = false;
    bool stay = true;            // the doors passed stay open (N), in whichever size
    std::size_t tall = 0;        // which of kDollHeights (H), in whichever size
    bool words = true;           // what is set is written on the screen (J)
    std::string name;            // what happens in the hall, for the overlay; empty: no hall is played
    const Hall* hall = nullptr;  // the one played now
    std::array<int, 2> heard{};  // how often each Sound was asked for since the program began
};

// What is set and how far the player is from the doll, in the picture's corner and, as it changes, in the log: who tells how it
// looked can tell of what.
inline constexpr K::EntityId kWords = 3'910'900;
inline std::string Metres(const float metres) {
    std::array<char, 16> text{};
    std::snprintf(text.data(), text.size(), "%.1f", static_cast<double>(metres));
    return text.data();
}
inline void Write(K::World& w, const Hung& hung, const Size& size, const float far) {
    if (w.Get<Ui::UiRoot>(kWords) == nullptr) {
        Ui::UiRoot root;
        root.document = w.Resource<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.trial.boss_hall.words"));
        root.canvas = "words";
        root.camera = PC::kHudCamera;
        root.order = -1;  // with the HUD, under the pages
        root.acceptsInput = false;
        w.Insert(kWords, std::move(root));
        w.Insert(kWords, Ui::UiRootState{});
        w.Insert(kWords, Ui::UiBindings{});
    }
    const float tall = kDollHeights[hung.tall];
    Ui::UiBindings words;
    words.Set("show", hung.words);
    words.Set("hall", "大廳：直徑 " + std::to_string(static_cast<int>(2 * size.radius)) + " 公尺（B 換）");
    words.Set("doll", "Boss：" + std::to_string(static_cast<int>(tall)) + " 公尺，頭頂 " + Metres(tall * kHead) + " 公尺（H 換）");
    words.Set("doors", std::string("身後的門：") + (hung.stay ? "不關" : "關") + "（N 換）");
    words.Set("far", "離 Boss：" + Metres(far) + " 公尺");
    if (w.Get<Ui::UiBindings>(kWords)->values != words.values) *w.GetMut<Ui::UiBindings>(kWords) = std::move(words);
}
inline void Note(const Hung& hung, const Size& size, const float far, const std::int64_t elapsed, const std::string& what) {
    const float tall = kDollHeights[hung.tall];
    GYO::Engine::Base::Log(GYO::Engine::Base::LogLevel::Info, "boss_hall",
                           "set (" + what + "): hall " + std::to_string(static_cast<int>(2 * size.radius)) + " m, doll " + std::to_string(static_cast<int>(tall)) + " m (head " +
                               Metres(tall * kHead) + " m), doors " + (hung.stay ? "stay open" : "shut") + ", " + Metres(far) + " m from it, words " + (hung.words ? "shown" : "hidden") +
                               ", at " + Metres(static_cast<float>(static_cast<double>(elapsed) / 1e9)) + " s, " + hung.name);
}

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
        setup.ExchangeIn([hung, content, save, screens, hall = std::make_shared<Hall>(), again = false, other = false, doors = false, grow = false, hide = false, noted = false](K::World& w) mutable -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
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
            const bool grown = pressed(I::KeyCode::H, grow), hidden = pressed(I::KeyCode::J, hide);
            hung->words = hung->words != hidden;
            if (grown) hung->tall = (hung->tall + 1) % std::size(kDollHeights);
            hall->Tall(kDollHeights[hung->tall]);
            const bool restart = pressed(I::KeyCode::V, again);
            hall->Frame(w, time != nullptr ? static_cast<float>(static_cast<double>(time->delta) / 1e9) : 0.0F, restart || change);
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
            if (const Size* size = SizeOf(w); size != nullptr && hall->Ready() && w.Get<T::Transform>(PC::kCamera) != nullptr) {
                const M::Vec3 from = w.Get<T::Transform>(PC::kCamera)->translation - kMiddle;
                const float far = std::hypot(from.x, from.z);
                Write(w, *hung, *size, far);
                const char* const what = !std::exchange(noted, true) ? "begun" : grown ? "H" : change ? "N" : restart ? "V" : hidden ? "J" : nullptr;
                if (what != nullptr) Note(*hung, *size, far, time != nullptr ? time->elapsed : 0, what);
            }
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
