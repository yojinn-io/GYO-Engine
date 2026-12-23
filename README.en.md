[日本語](README.md) · [繁體中文](README.zh-Hant.md)

# GYO-Engine

GYO is a C++20 game engine. Its center is an ECS (the Kernel); time, input, windows, assets, rendering, UI, audio, physics, networking and more are Modules a product selects. Engine libraries are statically linked into games and design tools. Games own their rules and content; the engine depends on no particular game or tool.

If you want to make a game, start with the [developer handbook](docs/handbook/README.ja.md) (in Japanese).

## Directories and responsibilities

| Directory | Responsibility |
|---|---|
| `engine/` | The engine: `core/` (the base: OS, math, time and so on), `ecs/` (the Kernel), `orchestration/` (assembling the Product and its Worlds), `modules/` (capabilities to select) |
| `plugins/` | Plugins that connect third-party software (SDL, Dear ImGui and others); built only when a product selects them |
| `config/` | The registers: `games.csv`, `tools.csv`, `modules.csv`, `plugins.csv` |
| `games/<game>/` | Game code and a minimal project declaration; a game's own Go services live here too |
| `assets/<game>/` | The game's content, its catalogs and `content.json` |
| `tools/<tool>/` | Design tools (maps, audio, models, assets, items, UI); some support Python scripts are here too |
| `examples/` | Example programs showing how a product uses the engine (neither engine nor tests; `GYO_BUILD_EXAMPLES`, following `BUILD_TESTING` by default) |
| `tests/common`, `tests/<project>` | Common engine tests and project-specific tests |
| `build/cmake`, `build/ci` | Build, integration and packaging support |
| `build/acceptance/` | Common and project-specific acceptance checks, run from outside the product |
| `build/target/` | Build trees, runnable products and logs, ignored by Git |
| `docs/`, `third_party/` | Design documents and wrappers of pinned dependencies |

Do not delete all of `build/`: it contains maintained development support.

## Build a game

You need CMake 3.30 or later, a C++20 compiler, Ninja and Python 3. On Windows, initialize the x64 MSVC developer environment. Dependency sources are fetched into the build tree. The engine manages the shader compiler, which is built for the host together with the `sdl_gpu` Plugin (`plugins/sdl_gpu/shader_tool`).

Enable the game and the target OS in `config/games.csv`, then run from the repository root:

```sh
cmake --preset dev -DGYO_GAMES=object_connect -DGYO_TOOLS=
cmake --build --preset dev --target gyo_object_connect
```

The build tree is `build/target/_build/dev`; the runnable game is `build/target/object_connect/bin`. The game reads only `assets/object_connect` beside its executable. Running it does not need the source tree.

`dev` turns off tests, packaging and design tools. Games depend on no tests, CI code or design tools. To check the parts of the engine that need no window and no GPU:

```sh
cmake --preset core
cmake --build --preset core
ctest --preset core
```

The `test` preset builds every enabled game, the default tools and all Plugins with their tests. GPU checks need a suitable rendering environment.

## Design tools and assets

```sh
cmake --preset dev -DGYO_GAMES= -DGYO_TOOLS=ui_editor
cmake --build --preset dev --target gyo_ui_editor
```

Tools are assembled in `build/target/toolchain/bin`. A tool writes data and a game reads only that data; a game runs without any tool.

Put assets in `assets/<game>/` and register them in a catalog. The build assembles what the catalogs list; formats that need processing (shaders, textures and others) are converted by the processors of the Modules and Plugins the product selects. Local builds and CI take the same path. A game's CMake file contains no asset rules.

How to make a new game, or copy one, is in [creating and copying games](docs/creating_games.md).

## Integration and release

Games are selected by `games.csv` and tools by `tools.csv`, never inferred from directories. The required platforms are windows-x64 and linux-x64. macos-arm64 is checked by an optional workflow after a merge to master.

`Prepare Release` takes one release train (`tools` or one game), fixes a commit, builds and validates it, and prepares the tag and a Draft Release. Publishing the draft is a separate action. Archives hold executables, assets and runtime dependencies only, with no engine SDK and no source code. The procedure is in the release guide ([日本語](docs/releasing.ja.md), [繁體中文](docs/releasing.zh-Hant.md)).

## Design documents

- [Developer handbook](docs/handbook/README.ja.md) (Japanese): how to use the engine, the list of Modules, how to read the examples
- [Entry to the engine's architecture documents](docs/architecture/README.md): Design Invariants, layers and dependencies, naming, current state
- [Repository structure and build](docs/architecture.md)
- [The contract of each Module](docs/architecture/target/v2/README.md) (Traditional Chinese)
- [Error-handling contract (Result / Error / Assert)](docs/architecture/error-handling.md)
- [Register of cross-component rules](docs/cross-component-rules.md)
- [Registering and selecting tools](docs/tool_projects.md)
- Release guide ([日本語](docs/releasing.ja.md), [繁體中文](docs/releasing.zh-Hant.md))

The enabled games are `object_connect`, a 2D puzzle game, and `object_fps_pvp`, a networked shooter. They are independent projects: deleting either leaves the engine and the other products working.
