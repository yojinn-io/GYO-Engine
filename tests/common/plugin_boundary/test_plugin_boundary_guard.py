"""Self-test of plugin_boundary_guard.py on synthetic trees (no repository file is read)."""
import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plugin_boundary_guard as guard  # noqa: E402

ROOTS = ("engine", "plugins", "games", "tests")
REGISTER_HEADER = "name,dir,target,description,library_only,default,depends,private_depends,unit,header\n"
REGISTER = REGISTER_HEADER + (
    "sdl,sdl,GYO::SDL,SDL,yes,no,,,,\n"
    "sdl_x,sdl_x,GYO::SDLX,x,yes,no,sdl,,,\n"
    "cvtt,cvtt,GYO::Cvtt,not an sdl* row,yes,no,,,,\n"
)


class GuardTree(unittest.TestCase):
    def setUp(self):
        self._directory = tempfile.TemporaryDirectory()
        self.root = Path(self._directory.name)
        self.write("config/plugins.csv", REGISTER)
        self.write("engine/core/base/include/engine/base/Base.hpp", "#pragma once\n")
        self.write("engine/core/base/src/Base.cpp", '#include "engine/base/Base.hpp"\n#include <vector>\n')
        self.write("plugins/sdl/include/plugins/sdl/ClockPair.hpp", "#pragma once\n")
        self.write("plugins/sdl_x/src/adapters/sdl/Window.hpp", "#pragma once\n#include <SDL3/SDL_video.h>\n")
        self.write("plugins/sdl_x/src/adapters/sdl/Window.cpp",
                   '#include "Window.hpp"\n#include <SDL3/SDL.h>\n#include "plugins/sdl/ClockPair.hpp"\n')
        self.write("plugins/sdl_x/src/XPlugin.cpp", '#include "XPort.hpp"\n#include "engine/base/Base.hpp"\n')
        self.write("plugins/sdl_x/src/XPort.hpp", "#pragma once\n")

    def tearDown(self):
        self._directory.cleanup()

    def write(self, relative, text):
        path = self.root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def findings(self, roots=ROOTS):
        return guard.check(self.root, roots)

    def assertFinding(self, rule, relative, line=None):
        found = self.findings()
        prefix = f"{relative}:{line}:" if line else f"{relative}:"
        self.assertTrue(any(f.startswith(prefix) and f" {rule} " in f for f in found),
                        f"no {rule} at {prefix} in {found}")

    def test_clean_tree_has_no_finding(self):
        self.assertEqual(self.findings(), [])

    # engine-includes-plugin

    def test_engine_including_plugin_quoted_or_angled_is_reported(self):
        self.write("engine/core/base/src/Quoted.cpp", '#include "plugins/sdl/ClockPair.hpp"\n')
        self.write("engine/core/base/src/Angled.cpp", "#include <plugins/sdl/ClockPair.hpp>\n")
        self.assertFinding("engine-includes-plugin", "engine/core/base/src/Quoted.cpp", 1)
        self.assertFinding("engine-includes-plugin", "engine/core/base/src/Angled.cpp", 1)

    def test_engine_including_a_removed_plugin_is_reported_by_its_name(self):
        self.write("engine/core/base/src/Gone.cpp", '#include "plugins/gone/Gone.hpp"\n')
        self.assertFinding("engine-includes-plugin", "engine/core/base/src/Gone.cpp", 1)

    def test_engine_relative_include_into_plugins_is_resolved_and_reported(self):
        self.write("engine/core/base/src/Relative.cpp",
                   '#include "../../../../plugins/sdl/include/plugins/sdl/ClockPair.hpp"\n')
        self.assertFinding("engine-includes-plugin", "engine/core/base/src/Relative.cpp", 1)

    def test_engine_relative_include_with_backslashes_is_resolved_and_reported(self):
        self.write("engine/core/base/src/Windows.cpp",
                   '#include "..\\..\\..\\..\\plugins\\sdl\\include\\plugins\\sdl\\ClockPair.hpp"\n')
        self.assertFinding("engine-includes-plugin", "engine/core/base/src/Windows.cpp", 1)

    def test_engine_judges_the_file_beside_not_a_like_named_plugin_file(self):
        # A name a vendored library also has under plugins/ is not a Plugin include; neither is engine/'s own
        # plugins/ subdirectory reached from beside.
        self.write("engine/core/base/src/Vendored.cpp", "#include <stb_image.h>\n")
        self.write("plugins/cvtt/src/stb_image.h", "#pragma once\n")
        self.write("engine/core/base/src/plugins/Own.hpp", "#pragma once\n")
        self.write("engine/core/base/src/UsesOwn.cpp", '#include "plugins/Own.hpp"\n')
        self.assertEqual(self.findings(), [])

    def test_a_byte_order_mark_does_not_hide_the_first_line(self):
        path = self.root / "engine/core/base/src/Bom.cpp"
        path.write_bytes(b"\xef\xbb\xbf#include <SDL3/SDL.h>\n")
        self.assertFinding("sdl-outside-adapter", "engine/core/base/src/Bom.cpp", 1)

    def test_engine_own_includes_comments_and_literals_are_not_reported(self):
        self.write("engine/core/base/src/Quiet.cpp",
                   '#include "engine/base/Base.hpp"\n'
                   '// #include "plugins/sdl/ClockPair.hpp"\n'
                   "/* #include <SDL3/SDL.h> */\n"
                   'const char* text = "#include <plugins/sdl/ClockPair.hpp>";\n'
                   'const char* raw = R"(\n#include <SDL3/SDL.h>\n)";\n')
        self.assertEqual(self.findings(), [])

    def test_a_directive_after_a_comment_on_its_line_is_read(self):
        self.write("engine/core/base/src/After.cpp", '/* lead */ #include "plugins/sdl/ClockPair.hpp"\n')
        self.assertFinding("engine-includes-plugin", "engine/core/base/src/After.cpp", 1)

    # sdl-outside-adapter

    def test_sdl_header_in_engine_is_reported_as_engine(self):
        self.write("engine/core/base/src/Timer.cpp", "#include <vector>\n#include <SDL3/SDL_timer.h>\n")
        found = self.findings()
        self.assertTrue(any(f.startswith("engine/core/base/src/Timer.cpp:2: sdl-outside-adapter") and
                            "engine/ has no SDL" in f for f in found), found)

    def test_sdl_header_outside_the_adapter_directories_is_reported(self):
        self.write("games/g/src/Game.cpp", "#include <SDL3/SDL.h>\n")
        self.write("plugins/sdl_x/src/Outside.cpp", '#include "SDL3/SDL_events.h"\n')
        self.write("plugins/cvtt/src/adapters/sdl/NotListed.cpp", "#include <SDL3/SDL.h>\n")
        self.write("plugins/sdl_x/adapters/sdl/NotSrc.cpp", "#include <SDL3/SDL.h>\n")
        self.write("tests/common/x/Probe.cpp", "#include <SDL.h>\n#include <SDL_events.h>\n"
                   "#include <SDL3_shadercross/SDL_shadercross.h>\n#include <SDL2/SDL.h>\n")
        self.assertFinding("sdl-outside-adapter", "games/g/src/Game.cpp", 1)
        self.assertFinding("sdl-outside-adapter", "plugins/sdl_x/src/Outside.cpp", 1)
        self.assertFinding("sdl-outside-adapter", "plugins/cvtt/src/adapters/sdl/NotListed.cpp", 1)
        self.assertFinding("sdl-outside-adapter", "plugins/sdl_x/adapters/sdl/NotSrc.cpp", 1)
        for line in (1, 2, 3, 4):
            self.assertFinding("sdl-outside-adapter", "tests/common/x/Probe.cpp", line)

    def test_objective_cpp_and_c_files_are_scanned(self):
        self.write("plugins/sdl_x/src/MetalLayer.mm", "#import <SDL3/SDL_metal.h>\n")
        self.write("plugins/sdl_x/src/Cocoa.m", "#include <SDL3/SDL.h>\n")
        self.assertFinding("sdl-outside-adapter", "plugins/sdl_x/src/MetalLayer.mm", 1)
        self.assertFinding("sdl-outside-adapter", "plugins/sdl_x/src/Cocoa.m", 1)

    def test_sdl_headers_inside_the_adapter_directories_are_not_reported(self):
        self.write("plugins/sdl_x/tests/adapters/sdl/LayerTests.mm", "#include <SDL3/SDL.h>\n")
        self.write("plugins/sdl/src/adapters/sdl/Build.cpp", "#include <SDL3/SDL_version.h>\n")
        self.assertEqual(self.findings(), [])

    def test_the_adapter_directories_follow_the_register(self):
        self.write("plugins/sdl_extra/src/adapters/sdl/Extra.cpp", "#include <SDL3/SDL.h>\n")
        self.assertFinding("sdl-outside-adapter", "plugins/sdl_extra/src/adapters/sdl/Extra.cpp", 1)
        self.write("config/plugins.csv", REGISTER + "sdl_extra,sdl_extra,GYO::SDLExtra,e,yes,no,sdl,,,\n")
        self.assertEqual(self.findings(), [])

    def test_a_row_named_like_sdl_but_not_sdl_star_has_no_adapter_directory(self):
        self.write("config/plugins.csv", REGISTER + "sdlish,sdlish,GYO::Sdlish,s,yes,no,,,,\n")
        self.write("plugins/sdlish/src/adapters/sdl/S.cpp", "#include <SDL3/SDL.h>\n")
        self.assertFinding("sdl-outside-adapter", "plugins/sdlish/src/adapters/sdl/S.cpp", 1)

    # adapter-included-outside

    def test_adapter_file_included_from_outside_is_reported(self):
        self.write("plugins/sdl_x/src/ByPath.cpp", '#include "adapters/sdl/Window.hpp"\n')
        self.write("plugins/sdl_x/src/Relative.cpp", '#include "./adapters/sdl/Window.hpp"\n')
        self.write("plugins/sdl_x/tests/ByName.cpp", "#include <Window.hpp>\n")
        self.assertFinding("adapter-included-outside", "plugins/sdl_x/src/ByPath.cpp", 1)
        self.assertFinding("adapter-included-outside", "plugins/sdl_x/src/Relative.cpp", 1)
        self.assertFinding("adapter-included-outside", "plugins/sdl_x/tests/ByName.cpp", 1)

    def test_adapter_files_including_each_other_are_not_reported(self):
        self.write("plugins/sdl_x/tests/adapters/sdl/WindowTests.cpp",
                   '#include "adapters/sdl/Window.hpp"\n#include "../../../src/adapters/sdl/Window.hpp"\n')
        self.write("plugins/sdl/tests/adapters/sdl/Main.cpp", '#include "Window.hpp"\n')
        self.assertEqual(self.findings(), [])

    def test_a_name_also_found_outside_the_adapter_directories_is_not_judged(self):
        self.write("plugins/sdl_x/src/Window.hpp", "#pragma once\n")
        self.write("plugins/sdl_x/tests/Either.cpp", '#include "Window.hpp"\n')
        self.assertEqual(self.findings(), [])

    # Errors and absent roots

    def test_missing_engine_is_an_error(self):
        for path in sorted((self.root / "engine").rglob("*"), reverse=True):
            path.unlink() if path.is_file() else path.rmdir()
        with self.assertRaises(guard.GuardError):
            self.findings()

    def test_roots_without_engine_are_an_error(self):
        with self.assertRaises(guard.GuardError):
            guard.check(self.root, ("plugins", "games"))

    def test_a_file_not_in_utf8_is_an_error(self):
        path = self.root / "games/g/src/Latin1.cpp"
        path.parent.mkdir(parents=True)
        path.write_bytes(b"// caf\xe9\n")
        with self.assertRaises(guard.GuardError):
            self.findings()

    def test_a_register_without_dir_is_an_error(self):
        self.write("config/plugins.csv", "name,target\nsdl,GYO::SDL\n")
        with self.assertRaises(guard.GuardError):
            self.findings()

    def test_a_missing_register_is_an_error(self):
        (self.root / "config/plugins.csv").unlink()
        with self.assertRaises(guard.GuardError):
            self.findings()

    def test_a_tree_without_plugins_passes_and_names_the_absent_roots(self):
        for path in sorted((self.root / "plugins").rglob("*"), reverse=True):
            path.unlink() if path.is_file() else path.rmdir()
        absent = []
        self.assertEqual(guard.check(self.root, ROOTS, absent), [])
        self.assertIn("plugins", absent)
        self.assertIn("games", absent)

    def test_exit_status_tells_clean_finding_and_error_apart(self):
        def status(argv):
            with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                return guard.main(argv)
        roots = guard.source_roots
        guard.source_roots = lambda: ROOTS
        try:
            self.assertEqual(status(["--root", str(self.root)]), 0)
            self.write("games/g/src/Game.cpp", "#include <SDL3/SDL.h>\n")
            self.assertEqual(status(["--root", str(self.root)]), 1)
            (self.root / "config/plugins.csv").unlink()
            self.assertEqual(status(["--root", str(self.root)]), 2)
        finally:
            guard.source_roots = roots


if __name__ == "__main__":
    unittest.main()
