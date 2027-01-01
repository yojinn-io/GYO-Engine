<p align="center">
  <img src="docs/images/readme/banner.png" alt="GYO Engine" width="1280">
</p>

[日本語](README.md) · [English](README.en.md) · **繁體中文**

**GYO 是以 ECS（Entity Component System）為核心的 C++20 遊戲引擎。** 這個 repository 放著引擎、用它做的兩個遊戲，以及製作遊戲內容的設計工具。

[![Cross-platform CI](https://github.com/yojinn-io/GYO-Engine/actions/workflows/cross-platform.yml/badge.svg?branch=master)](https://github.com/yojinn-io/GYO-Engine/actions/workflows/cross-platform.yml)
![Platform: Windows x64 | Linux x64](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20Linux%20x64-blue)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
[![Code: MIT](https://img.shields.io/badge/code-MIT-blue)](LICENSE)

| ![天上有黑洞的小鎮，第一人稱持槍](docs/images/readme/object_fps_pvp.jpg) | ![GYO Editor 開著遊戲的地圖，選取了一個寶箱](docs/images/readme/editor.png) |
|---|---|
| **Object_FPS_PVP**：用 GYO 做的第一人稱撤離射擊遊戲 | **GYO Editor**：在遊戲的地圖上擺放物件、修改數值 |

> [!NOTE]
> **開發中。** API 與資料格式還會改，不承諾相容。沒有獨立的 SDK：遊戲放在這個 repository 裡一起建置。

## 試試看

### 下載來玩

在 [Releases](https://github.com/yojinn-io/GYO-Engine/releases) 開啟名稱以 `object_connect-snapshot-` 或 `object_fps_pvp-snapshot-` 開頭的項目，解開 `gyo-<遊戲>-windows-x64.tar.gz` 或 `gyo-<遊戲>-linux-x64.tar.gz`，執行 `bin/` 裡的 `gyo_<遊戲>`。

- snapshot 是 master 每次通過 CI 後自動產生的測試版，沒有程式碼簽章。
- 標示「Latest」的 `object_fps_pvp-v1.2.0` 是重寫引擎之前的舊版。
- `object_fps_pvp` 可以直接玩單人；多人需要另外執行伺服器。

### 從原始碼建置

需要 Git、CMake 3.30 以上、Ninja、Python 3 與 C++20 編譯器（CI 使用 MSVC 與 GCC 14）。Windows 請在 x64 的 MSVC 開發人員命令提示字元裡執行；Linux 需要的套件列在[這裡](docs/architecture.md#linux-packages)（英文）。

```sh
git clone https://github.com/yojinn-io/GYO-Engine.git
cd GYO-Engine
cmake --preset dev -DGYO_GAMES=object_connect
cmake --build --preset dev --target gyo_object_connect
./build/target/object_connect/bin/gyo_object_connect
```

第一次會下載第三方原始碼並建置 shader compiler，需要比較久。

## 引擎的功能

- **ECS（Kernel）**：遊戲狀態都放在 World 裡。System 是普通的函式，讀什麼、寫什麼由參數的型別表示；Kernel 依此判斷 System 之間的存取衝突與執行順序。
- **選用的 Module 與 Plugin**：遊戲與工具只帶自己選的功能。SDL3、Dear ImGui 等第三方軟體都在 Plugin 裡，沒選就不下載也不建置。
- **渲染**：以 SDL_GPU 繪製 2D 與 3D，支援 PBR 材質、陰影、SSAO、Bloom、景深、動態模糊、TAA／FXAA 與粒子。
- **多人連線**：UDP、伺服器權威、回滾。
- **其他**：骨骼動畫、時間軸、UI、文字排版、混音、體素地圖、尋路、3D 碰撞查詢。

**目前沒有**：剛體物理、腳本語言，以及手機、家用主機與 Web 的支援。

## 用 GYO 做的遊戲

| ![Object_Connect：用血管把器官連起來](docs/images/readme/object_connect.png) | ![第一人稱持槍，面對另一名玩家](docs/images/readme/object_fps_pvp-2.jpg) |
|---|---|
| **Object_Connect**：用血管連接器官的 2D 解謎遊戲 | **Object_FPS_PVP**：第一人稱撤離射擊遊戲，單人或多人 |

兩個遊戲互相獨立。刪掉任何一個，引擎與另一個遊戲照樣能建置。

## 設計工具

| 工具 | 用途 |
|---|---|
| GYO Editor（`editor`） | 在遊戲的地圖上擺放物件、把物件連起來、修改遊戲資料（開發中） |
| `voxel_map_editor` | 編輯體素地圖 |
| `ui_editor` | 編輯遊戲的 UI 畫面 |
| `item_editor` | 編輯物品資料 |
| `audio_editor` | 編輯 WAV 檔 |
| `model_viewer` | 檢視模型、編輯動畫事件 |
| `asset_builder` | 匯入素材、產生遊戲資料 |

建置好的工具在 Releases 裡名稱以 `tools-snapshot-` 開頭的項目（不含遊戲的資料）。工具只輸出資料，所以遊戲沒有工具也能執行。建置方法見[工具的登記與建置](docs/tool_projects.md)（英文）。

## 做自己的遊戲

一個 System 就是一個函式（摘自 [examples/ecs_basics](examples/ecs_basics/main.cpp)；`K` 是 `GYO::Kernel`）：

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

請從[開發者手冊](docs/handbook/README.ja.md)（日文）開始。新遊戲需要哪些檔案，見[建立與複製遊戲](docs/creating_games.md)（英文）。

## 文件

| 想知道 | 看這份 |
|---|---|
| 怎麼用引擎、有哪些 Module | [開發者手冊](docs/handbook/README.ja.md)（日文） |
| repository 的結構與建置 | [Repository structure and build](docs/architecture.md)（英文） |
| 設計原則、層與依賴 | [Engine architecture: entry](docs/architecture/README.md)（英文） |
| 每個 Module 的規格（契約） | [target/v2](docs/architecture/target/v2/README.md)（繁體中文） |
| CI 與發佈 | [日文](docs/releasing.ja.md)、[繁體中文](docs/releasing.zh-Hant.md) |
| 與 AI agent 一起開發的規則 | [AGENTS.md](AGENTS.md)（日文） |

## 平台

每個程式碼變更合併前都要在 Windows x64 與 Linux x64 通過 CI。macOS（Apple Silicon）在合併後另外檢查，失敗也不擋合併，也沒有下載包。CI 沒有實體 GPU。

## 回饋

歡迎在 [Issues](https://github.com/yojinn-io/GYO-Engine/issues) 回報問題或提問。架構還在大改，目前不接受 Pull Request。

## 授權

- **原始碼**：[MIT License](LICENSE)。
- **素材**（模型、圖、聲音、地圖等遊戲資料）：不在 MIT 的範圍內。為這個專案製作的素材保留權利，可以用來建置與執行這個 repository 的遊戲，其他用途需要許可。取自別處的素材依各自的授權。詳見 [assets/README.md](assets/README.md)（英文）。
- **第三方程式碼，以及標示了其他授權的檔案**：依各自的授權。

部分 shader 與 C++ 程式碼移植自開源專案，主要是 [Bevy](https://github.com/bevyengine/bevy)，另有 Godot、avian、Intel XeGTAO、Google Filament 等。授權全文在程式碼旁的 `licenses/`，下載包則收在 `THIRD_PARTY_NOTICES.txt`。
