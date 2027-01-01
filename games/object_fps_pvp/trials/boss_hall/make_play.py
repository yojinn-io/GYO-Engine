"""Makes the program the trial is walked in: the Client's main with the hall put in between its frames, what happens in it the
first line of the performance overlay, and a key that goes to the hall of the other size.   make_play.py <client_main.cpp> <out.cpp>"""
import pathlib
import sys

s = open(sys.argv[1]).read()


def one(old, new):
    global s
    assert s.count(old) == 1, (s.count(old), old)
    s = s.replace(old, new)


one('#include "object_fps_pvp/client/ClientWorld.hpp"\n', f'#include "{pathlib.Path(__file__).resolve().with_name("hall.hpp")}"\n#include "object_fps_pvp/client/ClientWorld.hpp"\n#include "client/ScreenBuilds.hpp"\n#include <atomic>\n')
one("    description.options.Set(std::move(start));\n", "    const std::string save = PC::SavePath(start.dataDirectory);\n    const auto played = content;\n    const auto shut = std::make_shared<std::atomic<bool>>(false), back = std::make_shared<std::atomic<bool>>(false);\n    description.options.Set(std::move(start));\n")
one("frameWorld.build = [inner = std::move(frameWorld.build)]", "frameWorld.build = [inner = std::move(frameWorld.build), played, save, shut, back]")
one("    description.worlds.push_back(PC::ClientSoloWorld(options));\n", """    O::WorldDescription solo = PC::ClientSoloWorld(options);
    solo.build = [inner = std::move(solo.build), shut, back](O::WorldSetup& setup) {
        inner(setup);
        setup.ExchangeIn([shut, back](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            BossHall::HoldShut(w, shut->load());
            if (back->exchange(false)) BossHall::SendBack(w, object_fps_pvp::world::OwnPlayer(w));
            return {};
        });
    };
    description.worlds.push_back(std::move(solo));
""")
one("        setup.ExchangeIn([gpu, meshes](K::World& w)", """        const auto hall = std::make_shared<BossHall::Hall>();
        const auto key = std::make_shared<bool>(false);
        const auto other = std::make_shared<bool>(false);
        const auto* screens = std::as_const(setup.ProductBuffer()).Find<PC::ScreenDirector>();
        setup.ExchangeIn([gpu, meshes, hall, key, other, played, save, screens, shut, back](K::World& w)""")
one("            // The performance overlay's lines of the GPU and the window,", """            {
                const auto* keys = w.Resource<I::ButtonInput<I::KeyCode>>();
                const auto* time = w.Resource<WT::RealTime>();
                const bool down = keys != nullptr && keys->Pressed(I::KeyCode::V);
                hall->Frame(w, time != nullptr ? static_cast<float>(static_cast<double>(time->delta) / 1e9) : 0.0F, down && !*key);
                if (down && !*key) back->store(true);
                *key = down;
                shut->store(hall->Shut());
                // The other size: begun as the level editor's play is, once this one's has answered (before, it would close the window).
                const bool change = keys != nullptr && keys->Pressed(I::KeyCode::B);
                const auto* sim = w.Resource<PC::ClientView>();
                const auto* rules = w.Resource<object_fps_pvp::world::GameRules>();
                auto* request = w.ResourceMut<PC::ScreenRequest>();
                if (change && !*other && hall->Ready() && sim != nullptr && sim->started && rules != nullptr && request != nullptr && !request->next && screens != nullptr && screens->Current().play) {
                    const auto& sizes = BossHall::kSizes;
                    const BossHall::Size& to = sizes[rules->arena.id == sizes[0].arena ? 1 : 0];
                    PC::PlayRequest asked = *screens->Current().play;
                    asked.map = to.arena;
                    asked.at = {BossHall::kMiddle.x + BossHall::kStartX, 0.0F, BossHall::kMiddle.z - to.radius - BossHall::kStartZ};
                    std::string error;
                    request->next = PC::EnterPlay(*played->game, asked, save, error);
                    if (!request->next) Log(GYO::Engine::Base::LogLevel::Error, "the other hall: " + error);
                }
                *other = change;
            }
            // The performance overlay's lines of the GPU and the window,""")
one("PO::PerformanceOverlayLines lines{OverlayLines(*gpu, w.Resource<W::WindowState>())};", """PO::PerformanceOverlayLines lines{OverlayLines(*gpu, w.Resource<W::WindowState>())};
                lines.lines.insert(lines.lines.begin(), {"HALL (V, B)", hall->Name()});""")
open(sys.argv[2], "w").write(s)
