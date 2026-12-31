<p align="center">
  <img src="docs/images/readme/banner.png" alt="GYO Engine" width="1280">
</p>

[日本語](README.md) · **English** · [繁體中文](README.zh-Hant.md)

**GYO is a C++20 game engine built around an entity component system (ECS).** This repository contains the engine, two games made with it, and the tools used to create their content.

[![Cross-platform CI](https://github.com/yojinn-io/GYO-Engine/actions/workflows/cross-platform.yml/badge.svg?branch=master)](https://github.com/yojinn-io/GYO-Engine/actions/workflows/cross-platform.yml)
![Platform: Windows x64 | Linux x64](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20Linux%20x64-blue)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
[![Code: MIT](https://img.shields.io/badge/code-MIT-blue)](LICENSE)

| ![First-person view of a gun held in a town, with a black hole in the sky](docs/images/readme/object_fps_pvp.jpg) | ![GYO Editor with a game map open and a treasure chest selected](docs/images/readme/editor.png) |
|---|---|
| **Object_FPS_PVP**: a first-person extraction shooter made with GYO | **GYO Editor**: for placing objects in a game's maps and editing their values |

> [!NOTE]
> **In development.** The API and data formats are still changing, and backward compatibility is not guaranteed. There is no standalone SDK: games live in this repository and are built together with the engine.

## Try it

### Download and play

On the [Releases](https://github.com/yojinn-io/GYO-Engine/releases) page, open a release whose name starts with `object_connect-snapshot-` or `object_fps_pvp-snapshot-`. Download and extract `gyo-<game>-windows-x64.tar.gz` (on Linux, `gyo-<game>-linux-x64.tar.gz`), then run `gyo_<game>` in its `bin/` folder.

- Snapshots are test builds, made automatically each time the `master` branch passes CI. They are not code-signed.
- `object_fps_pvp-v1.2.0`, marked "Latest", is an old version from before the engine was rewritten.
- `object_fps_pvp` can be played solo right away. Multiplayer requires a separately run server.

### Build from source

You need Git, CMake 3.30 or later, Ninja, Python 3 and a C++20 compiler (CI uses MSVC and GCC 14). On Windows, run the commands from an x64 MSVC developer prompt. The packages Linux needs are listed [here](docs/architecture.md#linux-packages).

```sh
git clone https://github.com/yojinn-io/GYO-Engine.git
cd GYO-Engine
cmake --preset dev -DGYO_GAMES=object_connect
cmake --build --preset dev --target gyo_object_connect
./build/target/object_connect/bin/gyo_object_connect
```

The first build takes a while because it downloads third-party source code and builds the shader compiler.

## Features

- **ECS (the Kernel)**: all game state lives in Worlds. A System is a plain function whose parameter types say what it reads and writes; the Kernel uses them to detect access conflicts between Systems and determine their order.
- **Optional Modules and Plugins**: a game or tool includes only the features it selects. Third-party software such as SDL3 and Dear ImGui is confined to Plugins, and is neither downloaded nor built unless selected.
- **Rendering**: 2D and 3D on SDL_GPU, with PBR materials, shadows, SSAO, bloom, depth of field, motion blur, TAA/FXAA and particles.
- **Multiplayer**: UDP, server-authoritative simulation and rollback.
- **Also**: skeletal animation, timelines, UI, text layout, audio mixing, voxel maps, pathfinding and 3D collision queries.

**Not currently available**: rigid-body physics, a scripting language, or support for mobile, consoles or the web.

## Games made with GYO

| ![Object_Connect gameplay: organs connected by blood vessels](docs/images/readme/object_connect.png) | ![First-person view of a gun, facing another player](docs/images/readme/object_fps_pvp-2.jpg) |
|---|---|
| **Object_Connect**: a 2D puzzle game about connecting organs with blood vessels | **Object_FPS_PVP**: a first-person extraction shooter for solo or multiplayer play |

The two games are independent. Delete either one, and the engine and the other game still build.

## Content tools

| Tool | What it does |
|---|---|
| GYO Editor (`editor`) | Places objects in a game's maps, links them together and edits the game's data (in development) |
| `voxel_map_editor` | Edits voxel maps |
| `ui_editor` | Edits a game's UI screens |
| `item_editor` | Edits item data |
| `audio_editor` | Edits WAV files |
| `model_viewer` | Shows models and edits their animation events |
| `asset_builder` | Imports assets and builds game data |

Prebuilt tools are on the Releases page, in the releases whose names start with `tools-snapshot-` (the games' data is not included). The tools only produce data, so games run without them. How to build them is in [Registering and building design tools](docs/tool_projects.md).

## Make your own game

A System is one function (excerpt from [examples/ecs_basics](examples/ecs_basics/main.cpp); `K` is `GYO::Kernel`):

```cpp
struct Position {
    std::int32_t x = 0;
};
struct Velocity {
    std::int32_t dx = 0;
};

// Moves every ball that is not tired. Write<Position> gives Mut<Position>; Read<Velocity> gives const Velocity&.
K::SystemResult MoveBalls(K::Query<K::Write<Position>, K::Read<Velocity>, K::Without<Tired>> balls) {
    balls.ForEach([](K::EntityId, K::Mut<Position> position, const Velocity& velocity) { position->x += velocity.dx; });
    return {};
}
```

Start with the [developer handbook](docs/handbook/README.ja.md) (Japanese). [Creating and copying games](docs/creating_games.md) describes the files a new game needs.

## Documentation

| To learn about | Read |
|---|---|
| Using the engine; the list of Modules | [Developer handbook](docs/handbook/README.ja.md) (Japanese) |
| The repository's structure and build | [Repository structure and build](docs/architecture.md) |
| Design principles, layers and dependencies | [Engine architecture: entry](docs/architecture/README.md) |
| The contract of each Module | [target/v2](docs/architecture/target/v2/README.md) (Traditional Chinese) |
| CI and releases | [Japanese](docs/releasing.ja.md), [Traditional Chinese](docs/releasing.zh-Hant.md) |
| The rules for developing with AI agents | [AGENTS.md](AGENTS.md) (Japanese) |

## Platforms

Every code change must pass CI on Windows x64 and Linux x64 before it is merged. macOS (Apple Silicon) is checked separately after merging; failures there do not block anything, and no macOS downloads are provided. CI runs without a physical GPU.

## Feedback

Bug reports and questions are welcome in [Issues](https://github.com/yojinn-io/GYO-Engine/issues). Pull requests are not accepted for now, because the architecture is still undergoing major changes.

## License

- **Source code**: [MIT License](LICENSE).
- **Assets** (models, images, audio, maps and other game data): not covered by the MIT License. Assets made for this project are Copyright (c) 2026 yojinn-io, all rights reserved, except that you may use them to build and run the games in this repository; any other use requires permission. Third-party assets remain under their own licenses. See [assets/README.md](assets/README.md) for details.
- **Third-party code and files marked with a different license**: covered by their own licenses.

Parts of the shaders and the C++ code are ported from open-source projects, mainly [Bevy](https://github.com/bevyengine/bevy), but also Godot, avian, Intel XeGTAO, Google Filament and others. The full license texts are in `licenses/` folders next to the code, and in `THIRD_PARTY_NOTICES.txt` in the downloads.
