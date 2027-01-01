"""Makes the program the trial is walked in: the Client's main with the hall hung in its Worlds (hook.hpp), what happens in it the
first line of the performance overlay.   make_play.py <client_main.cpp> <out.cpp>"""
import pathlib
import sys

s = open(sys.argv[1]).read()


def one(old, new):
    global s
    assert s.count(old) == 1, (s.count(old), old)
    s = s.replace(old, new)


one('#include "object_fps_pvp/client/ClientWorld.hpp"\n', f'#include "{pathlib.Path(__file__).resolve().with_name("hook.hpp")}"\n#include "object_fps_pvp/client/ClientWorld.hpp"\n')
one("    description.options.Set(std::move(start));\n    PC::ClientOptions options{std::move(content),", """    const std::string save = PC::SavePath(start.dataDirectory);
    const auto played = content;
    description.options.Set(std::move(start));
    PC::ClientOptions options{std::move(content),""")
one("    O::WorldDescription frameWorld = PC::ClientFrameWorld(options);\n", """    O::WorldDescription frameWorld = PC::ClientFrameWorld(options);
    O::WorldDescription solo = PC::ClientSoloWorld(options);
    const auto hung = BossHall::Hang(solo, frameWorld, played, save);
""")
one("    description.worlds.push_back(PC::ClientSoloWorld(options));\n", "    description.worlds.push_back(std::move(solo));\n")
one("frameWorld.build = [inner = std::move(frameWorld.build)]", "frameWorld.build = [inner = std::move(frameWorld.build), hung]")
one("        setup.ExchangeIn([gpu, meshes](K::World& w)", "        setup.ExchangeIn([gpu, meshes, hung](K::World& w)")
one("PO::PerformanceOverlayLines lines{OverlayLines(*gpu, w.Resource<W::WindowState>())};", """PO::PerformanceOverlayLines lines{OverlayLines(*gpu, w.Resource<W::WindowState>())};
                if (!hung->name.empty()) lines.lines.insert(lines.lines.begin(), {"HALL (V, B, N)", hung->name});""")
open(sys.argv[2], "w").write(s)
