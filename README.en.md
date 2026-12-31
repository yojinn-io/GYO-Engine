<p align="center">
  <img src="docs/images/readme/banner.png" alt="GYO Engine" width="1280">
</p>

[日本語](README.md) · **English** · [繁體中文](README.zh-Hant.md)

**GYO is a C++20 game engine built around an ECS.** This repository holds the engine, two games made with it, and the design tools that make the games' content.

[![Cross-platform CI](https://github.com/yojinn-io/GYO-Engine/actions/workflows/cross-platform.yml/badge.svg?branch=master)](https://github.com/yojinn-io/GYO-Engine/actions/workflows/cross-platform.yml)
![Platform: Windows x64 | Linux x64](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20Linux%20x64-blue)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
[![Code: MIT](https://img.shields.io/badge/code-MIT-blue)](LICENSE)

| ![Holding a gun in first person in a town with a black hole in the sky](docs/images/readme/object_fps_pvp.jpg) | ![GYO Editor with a map of the game open and a chest selected](docs/images/readme/editor.png) |
|---|---|
| **Object_FPS_PVP**: a first-person extraction shooter made with GYO | **GYO Editor**: places things in a game's maps and changes their numbers |

> [!NOTE]
> **In development.** The API and the data formats still change, and compatibility is not promised. There is no separate SDK: a game lives in this repository and is built with it.

## Try it

### Download and play

On the [Releases](https://github.com/yojinn-io/GYO-Engine/releases) page, open one whose name starts with `object_connect-snapshot-` or `object_fps_pvp-snapshot-`, extract `gyo-<game>-windows-x64.tar.gz` or `gyo-<game>-linux-x64.tar.gz`, and run `gyo_<game>` in its `bin/` folder.

- Snapshots are test builds, made automatically each time master passes CI. They are not code-signed.
- `object_fps_pvp-v1.2.0`, marked "Latest", is an old version from before the engine was rewritten.
- `object_fps_pvp` can be played alone right away. Multiplayer needs a server that you run separately.

### Build from source

You need Git, CMake 3.30 or later, Ninja, Python 3 and a C++20 compiler (CI uses MSVC and GCC 14). On Windows, open the x64 MSVC developer environment first. The packages Linux needs are listed [here](docs/architecture.md#linux-packages).

```sh
git clone https://github.com/yojinn-io/GYO-Engine.git
cd GYO-Engine
cmake --preset dev -DGYO_GAMES=object_connect
cmake --build --preset dev --target gyo_object_connect
./build/target/object_connect/bin/gyo_object_connect
```

The first build takes longer, because it downloads third-party sources and builds the shader compiler.

## What the engine has

- **ECS (the Kernel)**: all game state lives in Worlds. A System is a plain function whose parameter types say what it reads and writes; from them the Kernel works out conflicts and order between Systems.
- **Modules and Plugins to choose from**: a product carries only the features it selects. Third-party software such as SDL3 and Dear ImGui stays inside Plugins, and is neither downloaded nor built unless selected.
- **Rendering**: 2D and 3D on SDL_GPU, with PBR materials, shadows, SSAO, bloom, depth of field, motion blur, TAA/FXAA and particles.
- **Multiplayer**: UDP, server authority and rollback.
- **Also**: skeletal animation, timelines, UI, text layout, audio mixing, voxel maps, pathfinding and 3D collision queries.

**Not there today**: rigid-body physics, a scripting language, and support for mobile, consoles or the web.

## Games made with GYO

| ![Object_Connect: organs joined by blood vessels](docs/images/readme/object_connect.png) | ![Holding another gun and facing another player](docs/images/readme/object_fps_pvp-2.jpg) |
|---|---|
| **Object_Connect**: a 2D puzzle about joining organs with blood vessels | **Object_FPS_PVP**: a first-person extraction shooter, alone or with others |

The two games are independent. Delete either one, and the engine and the other game still build.

## Design tools

| Tool | What it does |
|---|---|
| GYO Editor (`editor`) | Places things in a game's maps, links them together and changes the game's data. Still being made, so it is not in the downloads; build it from source |
| `voxel_map_editor` | Edits voxel maps |
| `ui_editor`, `item_editor`, `audio_editor` | Edit a game's screens, its item data and WAV files |
| `model_viewer`, `asset_builder` | Show models and their animation events; import assets and build game data |

Tools only write data, so a game runs without any of them. How to build them is in [Registering and building design tools](docs/tool_projects.md).

## Make your own game

A System is one function (from [examples/ecs_basics](examples/ecs_basics/main.cpp)):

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

Start with the [developer handbook](docs/handbook/README.ja.md) (Japanese). The files a new game needs are in [Creating and copying games](docs/creating_games.md).

## Documentation

| To learn about | Read |
|---|---|
| Using the engine; the list of Modules | [Developer handbook](docs/handbook/README.ja.md) (Japanese) |
| The repository's structure and build | [Repository structure and build](docs/architecture.md) |
| Design principles, layers and dependencies | [Engine architecture: entry](docs/architecture/README.md) |
| The contract of each Module | [target/v2](docs/architecture/target/v2/README.md) (Traditional Chinese) |
| CI and releases | [Japanese](docs/releasing.ja.md), [Traditional Chinese](docs/releasing.zh-Hant.md) |

## Platforms

Every change must pass CI on Windows x64 and Linux x64 before it is merged. macOS (Apple Silicon) is checked separately after the merge; a failure there blocks nothing, and there are no macOS downloads. CI has no physical GPU.

## Taking part

Bug reports and questions are welcome in [Issues](https://github.com/yojinn-io/GYO-Engine/issues). Pull requests are not accepted for now, because the architecture is still changing a lot.

## License

- **Source code**: [MIT License](LICENSE).
- **Assets** (models, images, audio, maps and other game data): not covered by the MIT License. Assets made for this project are all rights reserved: you may use them to build and run the games in this repository, and any other use needs permission. Assets from elsewhere stay under their own licenses. Details are in [assets/README.md](assets/README.md).
- **Third-party code, and files marked with another license**: under their own terms.

Parts of the shaders and the C++ code are ported from open-source projects, mainly [Bevy](https://github.com/bevyengine/bevy), and also Godot, avian, Intel XeGTAO, Google Filament and others. The full license texts are in each Module's `licenses/` folder, and in `THIRD_PARTY_NOTICES.txt` in the downloads.
