"""Makes the program the trial is walked in: the Client's main with the hall put in between its frames, what happens in it the
first line of the performance overlay.   make_play.py <client_main.cpp> <out.cpp>"""
import pathlib
import sys

s = open(sys.argv[1]).read()


def one(old, new):
    global s
    assert s.count(old) == 1, (s.count(old), old)
    s = s.replace(old, new)


one('#include "object_fps_pvp/client/ClientWorld.hpp"\n', f'#include "{pathlib.Path(__file__).resolve().with_name("hall.hpp")}"\n#include "object_fps_pvp/client/ClientWorld.hpp"\n')
one("        setup.ExchangeIn([gpu, meshes](K::World& w)", """        const auto hall = std::make_shared<BossHall::Hall>();
        const auto key = std::make_shared<bool>(false);
        setup.ExchangeIn([gpu, meshes, hall, key](K::World& w)""")
one("            // The performance overlay's lines of the GPU and the window,", """            {
                const auto* keys = w.Resource<I::ButtonInput<I::KeyCode>>();
                const auto* time = w.Resource<WT::RealTime>();
                const bool down = keys != nullptr && keys->Pressed(I::KeyCode::V);
                hall->Frame(w, time != nullptr ? static_cast<float>(static_cast<double>(time->delta) / 1e9) : 0.0F, down && !*key);
                *key = down;
            }
            // The performance overlay's lines of the GPU and the window,""")
one("PO::PerformanceOverlayLines lines{OverlayLines(*gpu, w.Resource<W::WindowState>())};", """PO::PerformanceOverlayLines lines{OverlayLines(*gpu, w.Resource<W::WindowState>())};
                lines.lines.insert(lines.lines.begin(), {"HALL (V)", hall->Name()});""")
open(sys.argv[2], "w").write(s)
