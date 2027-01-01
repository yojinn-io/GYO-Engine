# Repository structure and build

What the repository is made of and how it is built. Rewritten 2026-12-23 from the code: the former page described the
engine before GYO2 (read it with `git show 17345f4e7:docs/architecture.md`; the line numbers other documents cite are
of that version or earlier).

This page states no Design Invariants. Where they are, and the rules for layers and names:
[Engine architecture: entry](architecture/README.md). How to use the engine: the
[developer handbook](handbook/README.ja.md).

## Repository ownership

```text
GYO-Engine/
  engine/
    core/                    base, math, os, io, time, threads; knows nothing of ECS
    ecs/                     the Kernel (ECS) and entity_store
    orchestration/           assembles a Product and its Worlds and runs them
    modules/<name>/          Modules: capabilities a product selects
  plugins/<name>/            Plugins: connect third-party software
  config/                    the registers: games, tools, modules, plugins
  games/<game>/              game source, project.json, and the game's own Go services
  assets/<game>/             the game's content, catalogs and content.json
  tools/<tool>/              design tools
  examples/                  programs that show how a product uses the engine
  tests/
    common/                  engine, build and CI tests
    <project>/               tests of one game or tool
  build/
    cmake/                   build composition shared by every product
    ci/                      integration, packaging and release support
    acceptance/              checks run from outside a product, common and per project
    target/                  ignored: build trees, runnable products, reports
  docs/                      documents
  third_party/               wrappers of pinned dependencies
```

Dependencies point down only: products (games, tools, examples) use Plugins and the engine; Plugins use the engine; the
engine includes neither. Nothing the engine ships names a product. A plugin ABI and dynamic loading stay forbidden
(user, 2026-11-11, `v8-arch-kernel-delta-approved`). The dependencies between Modules and Plugins are the
`depends` and `private_depends` columns of `config/modules.csv` and `config/plugins.csv`. The build links Modules from
them, and the orchestration layer checks those of the units a Product carries.

## Layers: admission and format ownership

Where a new piece goes is decided by the documents the [entry](architecture/README.md#layers-and-dependencies) names:
[runtime-composition](architecture/target/runtime-composition.zh-Hant.md) section 4 and
rules N5 and N6 of [rebuild-naming](architecture/target/v2/rebuild-naming.zh-Hant.md) (a name in the engine refers only
to the engine's own concepts). The Framework layer this section once described was removed with its code.

The owner of a data format follows from what the format describes. A format that describes one asset belongs to the engine
(user, 2026-11-04); a format that says what things mean to one product belongs to that product. A document that needs
both answers is two documents. How assets combine was the Framework's to describe; formats of that kind that use only the
engine's own words (`gyo.timeline`, `gyo.animation_rules`) are in Modules today.

## Build and project management

<a id="build-project-management"></a>

The repository root is the one entry of the build (`CMakeLists.txt`, `build/cmake/GyoBuild.cmake`). Four registers in
`config/` say what exists; nothing is found by scanning directories.

| Register | Selects | Where it lives |
|---|---|---|
| `games.csv` | games, with `enabled` and one flag per OS | `games/<name>/`, `assets/<name>/` |
| `tools.csv` | tools, with `enabled`, `default`, `release` and one flag per OS | `tools/<name>/` |
| `modules.csv` | nothing by itself: lists the Modules, their targets, dependencies and whether a product carries them by default | `engine/<dir>/` |
| `plugins.csv` | nothing by itself: the same for Plugins | `plugins/<dir>/` |

- `GYO_GAMES` and `GYO_TOOLS` choose from the registers: `AUTO` takes what is enabled for the target OS (for tools, the
  default ones), an empty value takes none, and a semicolon-separated list takes a permitted subset. An unknown or
  disabled name is an error.
- A product says which Modules and Plugins it carries with `gyo_product_units`
  ([creating games](creating_games.md)). A Plugin that no configured product carries, and that `GYO_PLUGINS` does not
  name, is not configured: nothing of it is downloaded or built.
- Presets: `dev` (products only), `test` (tests, default tools, every Plugin), `core` (engine tests without games, tools
  or Plugins) and `ci-<os>`.
- Games are assembled in `build/target/<game>/bin`, packageable tools in `build/target/toolchain/bin`, tools that stay
  local in `build/target/_tools/<owner>/bin`, and build trees in `build/target/_build/<preset>`. The preset `private`
  ([private animations](creating_games.md#private-animations)) assembles its games in `build/target-private/<game>/bin`.

Tools have more to declare (variants, required games): [tool registration](tool_projects.md).

### Linux packages

SDL is built from source and needs the development packages of the system libraries it uses. CI installs these on Ubuntu 24.04
(`.github/actions/native-setup/action.yml`) and compiles with GCC 14; other distributions and compilers are not tested:

```sh
sudo apt-get install -y git python3 gcc-14 g++-14 ninja-build pkg-config \
    libasound2-dev libpulse-dev libudev-dev libx11-dev libxext-dev \
    libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
    libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev \
    libdrm-dev libgbm-dev libegl1-mesa-dev libgl1-mesa-dev libdbus-1-dev
export CC=gcc-14 CXX=g++-14
```

CMake must be 3.30 or later, which is newer than the version packaged with Ubuntu 24.04. Running a game also needs a Vulkan driver.

## Content assembly

```text
assets/<game>/content.json -> catalogs -> build/assemble_runtime.py -> build/target/<game>/bin/assets/<game>/
```

`content.json` lists the catalogs and a catalog lists the assets by id, type and path. The assembler copies them. An
entry whose type and format has a registered processor is deployed as that processor's output instead: shaders by
`sdl_gpu`, for example. A product uses only the processors of the Modules and Plugins it carries. The program reads only
what is beside its executable. The catalog's Data Contract and the rules of processing are in
[asset](architecture/target/v2/asset.zh-Hant.md); Python (`build/content_contract.py`) and C++ check the same rules.

## Tests and releases

- Tests are in `tests/`, not in the engine or the games (a Plugin's own tests are in its directory, and Go tests beside
  their package). No test source or macro enters a shipped program.
- A pull request must pass the `CI gate` check (`.github/workflows/cross-platform.yml`). It runs L1 on linux-x64 and
  windows-x64: every enabled game, the default tools and the tests. A change of documents only skips L1. macos-arm64 runs the same steps after a merge and blocks nothing
  (`.github/workflows/macos.yml`).
- A release is prepared for one train, `tools` or one game, and its archives hold no engine SDK and no source. See the
  release guide ([日本語](releasing.ja.md), [繁體中文](releasing.zh-Hant.md)).
- Real-machine sessions collect a common set of data first: [field sessions](architecture/field-session.md).

## Plan records and identifiers

Each plan folder (for example `docs/object_fps_pvp/plans/v7.1/`) keeps a HANDOFF with a decision log, and batches left dev_logs in `docs/dev_logs/` until 2026-12-22; later batches record their course in the pull request description, and finished batch documents move to the cold store (`tools/cold_lookup.py`). Two identifier schemes exist; read an identifier by the scheme of the record it appears in.

- **Until 2026-10-29: running numbers.** Decisions were `D1`, `D2`, … continuing across product versions (v6 → v7 → v7.1). Inventory and batch codes were short codes such as `B6`, `A4`, `E3`, `F7`. A `Dnnn` in a dev_log, commit message or HANDOFF means the decision of that record's own plan folder: a v7.1 dev_log's `D243` is v7.1 HANDOFF's `D243`. The same number can mean different things in different folders: v7.1 HANDOFF's `D243`～`D245` (worker-wake-phase) are unrelated to v8's former `D243`～`D254`.
- **From 2026-10-30 (v8 onward): `<version>-<area>-<topic>`**, like a commit message scope, in ASCII lowercase with hyphens, so the identifier says what the item is about. Areas: `v8-product-…` (product tasks and decisions), `v8-engine-…`, `v8-tool-…`, `v8-docs-…`, and `pv8-<topic>-…` for the network protocol (for example `pv8-action-…`, `pv8-item-…`). Batches and decisions use the same scheme.
- v8 started with running numbers; its `D243`～`D254` were renamed (for example `D243` → `v8-product-scope`). The mapping table is in the v8 HANDOFF's 代號對照. Older plan folders keep their running numbers.
- dev_logs and commit messages are historical records and are not rewritten to the new identifiers; resolve an old number through the mapping table of its plan folder.
