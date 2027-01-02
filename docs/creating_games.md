# Creating and copying games

A game is a source project inside this repository, built from the repository root. There is no engine SDK to install.
This page covers the files and the build. How to write the `main`, the World and the Systems is in the
[developer handbook, chapter 2](handbook/02-author-guide.ja.md) (Japanese).

## Files of a game

Use a lowercase name matching `[a-z][a-z0-9_]*`. `common` and `toolchain` are reserved, and a game and a tool cannot
share a name.

```text
config/games.csv                 one row for the game
games/my_game/
  CMakeLists.txt                 targets and links only
  project.json
  src/, include/
assets/my_game/                  only when the game has content
  content.json
  asset_catalog.json
  ...the files the catalog lists
```

`project.json`:

```json
{
  "version": 1,
  "display_name": "My Game",
  "components": []
}
```

Keep `components` empty. It selected the SDL and other backends before GYO2; those are Plugins now, and linking a
component stops the configuration.

`CMakeLists.txt`:

```cmake
gyo_game_project()

gyo_game_add_executable(main MAIN OUT_TARGET my_game_main
    LIBRARIES GYO::Kernel GYO::Orchestration GYO::WorldTime
    SOURCES src/main.cpp)

gyo_product_units(${my_game_main} MODULES render_world PLUGINS sdl_window sdl_gpu)
```

- `gyo_game_project()` comes first. It generates `gyo/GameConfig.hpp`, with `GYO_GAME_ID`, `GYO_GAME_DISPLAY_NAME`,
  `GYO_GAME_ASSETS` and `GYO_GAME_CONTENT_MANIFEST`.
- `MAIN` marks the game's program, whose target is `gyo_my_game`. `gyo_game_add_library` makes the game's own libraries.
  Use the variable `OUT_TARGET` returns, not a written target name.
- `LIBRARIES` takes the names in the `target` column of `config/modules.csv`, and those of `engine/core`, `engine/ecs`
  and `engine/orchestration` (`GYO::OS`, `GYO::Kernel`, `GYO::Orchestration` and so on).
- `gyo_product_units` says which units go into the program's Worlds, and generates `MakeRegisteredUnits()`, which `main`
  passes to `Product::Build`. Modules with `default=yes` need not be written; `DISABLE_MODULES` leaves one out.

Do not write asset copying, install rules, tests or CI steps in this file. The shared build does them. A complete small
game to read is `games/object_connect`.

## Register and build

Add a row to `config/games.csv`:

```csv
name,description,version,enabled,windows,linux,macos
my_game,My game,0.1.0,1,1,1,1
```

Only `enabled` and the OS flags select a game. A directory without a row is never built.

```sh
cmake --preset dev -DGYO_GAMES=my_game -DGYO_TOOLS=
cmake --build --preset dev --target gyo_my_game
```

The runnable game is `build/target/my_game/bin/gyo_my_game` (with `.exe` on Windows, beside the runtime DLLs), next
to `assets/my_game`. It can be started from any working directory. Use separate build trees and output roots
(`GYO_OUTPUT_ROOT`) for two configurations of the same game at once.

## Content

`assets/my_game/content.json` lists the catalogs:

```json
{
  "version": 1,
  "catalogs": ["asset_catalog.json"]
}
```

A catalog lists the assets:

```json
{
  "version": 1,
  "assets": [
    { "id": "my_game.title", "type": "image", "path": "textures/title.png" }
  ]
}
```

- `id`, `type` and `path` are nonempty strings. An id appears once in all of the game's catalogs. A path is relative to
  `assets/my_game`, normalized, and uses `/`. `format` is optional; without it the format is the file's extension.
- An entry of a type and format with a registered processor is converted during the build. The game's HLSL shaders are
  such entries (`type` `shader`, processed by `sdl_gpu`). The product must carry the Module or Plugin that registers the
  processor.
- No asset directory means no content. A directory without `content.json` is an error.
- The build puts the result in `bin/assets/my_game/`, and removes files there that are no longer listed. The game reads
  only that directory; content shared between games is copied into each.

The full rules are the asset Module's Data Contract ([asset](architecture/target/v2/asset.zh-Hant.md)).

The build runs one script for this, which can also be run by hand:

```sh
python3 build/assemble_runtime.py --product my_game --stage build/target/manual/my_game --assets assets/my_game
```

Without `--processors` it converts nothing, so an entry that needs a processor is copied as it is.

### Private animations

Some animations may be in a build but not in this repository as files of their own. They stay in a folder that is not
part of it, with a content root for each game: `<folder>/my_game/content.json`, a catalog of the same name as one of the
game's, and the files. To play with them:

```sh
cmake --preset private -DGYO_PRIVATE_ASSETS=/absolute/path/of/the/folder
```

```sh
cmake --build --preset private
```

- Left out, `GYO_PRIVATE_ASSETS` is `assets/private` of the checkout, which Git ignores: clone their repository there. In
  another place, give it at every configuration with the preset. Let it be a clone, not its files unpacked: on a branch of
  before that line of `.gitignore`, `git add -A` takes files in, and of a clone only its commit's name.
- Another output or folder inside this checkout must be one that Git ignores.
- After putting another folder in its place, configure again: only what comes into a folder or leaves it is noticed.
- The products are in `build/target-private/`, so that the other builds do not take the animations away.
- Every entry is a `model` with `"meshes": false` and `"textures": false`. No id or path may be one of the game's.
- Tests and packages never have them: the configuration stops when they are asked for together, `cmake --install` leaves
  them out of a build that has them, and a package with `private_assets.json` is refused.
- The editor checks what you save with the build it uses. Its menu says whether that build has them; without them it warns
  that the animations of a model that plays them were not checked.
- `private_assets.json`, written beside the game's `content.json` only then, has a code that tells one set from another.

## Go services

A game with its own server programs keeps a `go.mod` in `games/<game>/` and declares each service:

```cmake
gyo_game_add_go_service(services PACKAGE ./services/cmd/services PLATFORMS windows-x64 linux-x64)
```

The game must be enabled on Linux, because CI checks Go only there, and `PLATFORMS` must be among the platforms its row
enables. An ordinary build of the game does not need Go. `games/object_fps_pvp` is the example.

## Manual copy

<a id="manual-copy"></a>

1. Copy an enabled game, for example `games/object_connect`, to `games/my_variant`, and `assets/object_connect` to
   `assets/my_variant`.
2. Change `display_name` in `project.json`. If the game has a Go module, change the module path in `go.mod`
   (`gyo.local/<game>`) and its imports.
3. Add a row for `my_variant` to `config/games.csv`.
4. Build with `-DGYO_GAMES=my_variant`.

The target names, the game's identity and its asset directory follow the new directory name, so a
game like `object_connect` needs no source change. `games/object_fps_pvp/CMakeLists.txt` names the game itself for its
second program, `match` (`gyo_install_product_target` and the `add_dependencies` after it): change both lines in a copy.
C++ namespaces and asset ids can stay as they are.

## Tests

Tests of the game are optional and go in `tests/my_game/`; checks run on the packaged game go in
`build/acceptance/my_game/`. With `BUILD_TESTING` on, the build adds `tests/my_game/` when it has a `CMakeLists.txt`.
With packaging on, it reads `build/acceptance/my_game/checks.json`; that directory needs a `CMakeLists.txt` only when a
check has its own program (a probe). Do not put test code in the game's own directory. A game without its own checks still gets the common package checks.
Releases: [日本語](releasing.ja.md), [繁體中文](releasing.zh-Hant.md).
