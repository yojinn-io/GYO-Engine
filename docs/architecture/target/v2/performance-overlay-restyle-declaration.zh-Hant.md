<!-- batch: old-architecture-target-v2 -->
# 效能 HUD 照 Metal HUD 重排樣式的事前宣告（`v8-arch-gyo2-performance-overlay-restyle`）

日期：2026-12-05。「任務卡」效能 HUD 照 Metal HUD 重排樣式（架構師開的卡）。作者 Opus 5.5／high。
狀態：**已核准**（2026-12-05，使用者在卡片會話回「核准」；第 9 節第 1 點選 B「B，放進來」）。核准後的修訂在第 10 節。

**使用者原話**（2026-12-05，主會話）：「那個性能顯示的module，為何不直接抄那個，查閃爍任務卡的樣式。現在自己做一個，難看死了。」
「那個」是 Apple 的 Metal Performance HUD（`MTL_HUD_ENABLED=1`），閃爍卡查問題時用的就是它（[閃爍宣告](client-flicker-declaration.zh-Hant.md) 第 1 節）。

前一批：[效能 HUD 的宣告](performance-overlay-declaration.zh-Hant.md)、[Module 頁面](performance-overlay.zh-Hant.md)（#445，merge commit `12d918d6a`）。

## 0. 代號對照

| 代號 | 白話 |
|---|---|
| `v8-arch-gyo2-performance-overlay-restyle` | 這一批：效能 HUD 的版面改成 Metal HUD 的樣子，樣式從程式搬到一份 gyo.ui 文件，作者可以整份換掉 |
| S1 | 樣式搬到資料：預設文件、Module 和文件之間的約定、公開型別的變化 |
| S2 | 新的版面與上色：預設文件的內容、數值和長條依好壞上色、目標線 |
| S3 | Object_PvP 的接法：Client 的幾行改成「標籤＋數值」 |

## 1. 現況與證據

截圖放在主 checkout 的 `build/evidence/gyo2-performance-overlay-restyle/`（git 不追蹤）。這台是 Intel MacBook，AMD Radeon Pro 5500M，主菜單，`gyo2` 的 `6dbfe43d1`，用 `GYO-Engine-rederive` 已建好的 Client，以 portable 模式啟動（設定檔放在 evidence 資料夾）：

| 檔案 | 內容 |
|---|---|
| `02-gyo-hud-445-window.jpg`、`03-gyo-hud-445-zoom.jpg` | #445 的 HUD（視窗 1920×1080） |
| `04-metal-hud-window.jpg`、`05-metal-hud-zoom.jpg` | Metal HUD（同一個視窗大小，我們的 HUD 關著） |
| `01-metal-hud-fullscreen-5120x2880.jpg` | Metal HUD（LG 外接螢幕，全螢幕） |

**Metal HUD 的版面**（從 `05-metal-hud-zoom.jpg` 讀出來）：
- 右上角一塊接近不透明的黑色面板，圓角，字是等寬字型。
- 上半部是裝置資訊：GPU 名稱；解析度在左、`Composited` 在右；記憶體；`Game Mode` 在左、`Off` 在右。
- 下半部是量測值：標籤靠左、數值靠右，兩欄對齊（`FPS 59.02`、`GPU 0.77ms`、`Frame Interval 16.94ms`）。
- 最下面是幀間隔的曲線：有外框和直的格線；正常的幀是藍色、落在目標上的一條水平線；遲到的幀往上衝，畫成紅色。
- 數值一般是白色，狀態不理想的（`Composited`、`Game Mode Off`）用橘色。

**#445 的 HUD 有這些問題**（`03-gyo-hud-445-zoom.jpg`）：
1. 數字擠在同一行（`54.4 FPS  18.4 ms  max 44.7 ms`），沒有欄位，數值的寬度一變，整行就跟著跳。
2. 面板的高度固定留 8 行（`OverlayDocument.cpp:32-33`、`:64`），Client 只給 4 行，下面空了一大塊。
3. 長條的顏色照 Bevy，用 `mix(綠, 紅, 幀間隔／(1／minFps))` 連續混色（`GraphPass.cpp:31-34`）。60 FPS 的幀已經混到一半，所以正常的幀全是黃綠色，看不出哪些幀有問題。
4. 顏色、框、字級、位置都寫死在 `engine/modules/world_performance_overlay/src/OverlayDocument.cpp:14-68` 和 `engine/modules/performance_overlay_render/src/GraphPass.cpp:16-18`。作者只能整個關掉，不能改外觀。

## 2. 前提：Engine 要解決，還是作者能處理

- 量測和畫曲線的機制已經在 Engine 裡（#445）。這一批不改量測的方法，只改「外觀從哪裡來」。
- 外觀屬於規則，應該由作者選（AGENTS §1.1、§1.10）。現在作者沒得選，因為外觀寫死在程式裡。只有 Engine 能把這個口打開：Module 要改成讀資料。所以這一批是 Engine 的事。
- Engine 出一份預設的外觀（照 Metal HUD 排），作者可以整份換掉。這和 `ui` 本來的用法一樣：作者自己的畫面本來就是 gyo.ui 文件。

## 3. 別家對照

| 項目 | Metal HUD | Bevy `fps_overlay` | Godot 3D 視窗的 View Frame Time | 這一批 |
|---|---|---|---|---|
| 位置 | 右上角 | 左上角（`PositionType::Absolute`，沒有偏移，`bevy_dev_tools/src/fps_overlay.rs:192-200`） | 右上角（`PRESET_TOP_RIGHT`，`editor/scene/3d/node_3d_editor_viewport.cpp:7223-7226`） | 右上角（**照 Metal、Godot**） |
| 欄位 | 裝置、解析度、合成方式、記憶體、FPS、GPU 時間、幀間隔 | 只有 `FPS: xx.xx`（`fps_overlay.rs:203-211`、`:266`） | CPU Time、GPU Time、FPS 三行（`:3781-3795`） | FPS、幀間隔、最長幀間隔＋作者的行（第 4.2 節） |
| 兩欄對齊 | 有 | 沒有 | 沒有（一行一句） | 有（**照 Metal**） |
| 依好壞上色 | 有（橘色） | 沒有，字是 `text_color` 一種顏色（`fps_overlay.rs:114`） | 每一行各自上色：綠／黃／紅三點漸層，顏色取自 theme（`:3779-3800`、`:3902-3904`） | 有：好／普通／差三級，顏色在文件裡（**照 Godot 的三級，顏色放資料照 Godot 的 theme**） |
| 曲線 | 折線，有目標線、格線、外框 | 長條，綠到紅連續混色，log2 高度（`frame_time_graph/frame_time_graph.wesl:16-20`、`:53-55`；顏色是寫死的，註解 `TODO use customizable gradient`） | 沒有 | 長條（**照 Bevy**，卡片也指定長條）＋目標線（**照 Metal**）；顏色照門檻分三級、放在文件裡（**照 Bevy 那條 TODO 想做的事**） |
| 外觀從哪裡來 | 固定，只能在 Apple 的設定面板裡改 | `FpsOverlayConfig` 的字型、字色（`fps_overlay.rs:110-123`） | 編輯器的 theme（stylebox、顏色） | 一份 gyo.ui 文件，作者可以整份換掉（**比 Bevy 開放得多，接近 Godot 的 theme**） |
| GPU 時間 | 有（Metal 自己量） | 沒有 | 有，用 RenderingDevice 的 timestamp query（`servers/rendering/rendering_device.h:1870`、`:1931`） | **不做**：SDL 3.4.0 的 `SDL_gpu.h` 沒有 timestamp query（第 4.2 節） |

Bevy 在 `fps_overlay.rs:50-52` 建議能用原生的就用原生的（Metal 用 `MTL_HUD_ENABLED=1`）。#445 已經照這句寫進 Module 頁面第 5 節，這一批不變：GYO 不包 Metal HUD，只是照它的版面排。

**和 Metal HUD 不一樣的地方，以及原因**：
- **列的順序**：Metal HUD 把裝置資訊放最上面；這一批把作者的行（裝置、視窗等）放在最下面。gyo.ui 沒有「依內容決定大小」的版面，行數會變的清單只能放在最後，面板才能跟著行數變高（第 4.3 節的做法）。把清單放最上面，下面固定的部分就得先預留 8 行的位置，又會回到問題 2。
- **沒有圓角、沒有格線和外框**：gyo.ui 的 `panel` 只有一種填色，沒有圓角和框線。要加就得改 `ui` 的格式，這一批不做。
- **長條，不是折線**：卡片指定長條。折線要另外寫畫線的程式，長條沿用 #445 的 2D pass。
- **字型**：Metal 用等寬字型；預設文件用作者給的字型（Object_PvP 是 UI 字型），數值靠右對齊，數字變寬變窄也不會讓整行跳動。作者想要等寬字型，可以在文件裡換。
- **不用 Apple 的任何素材**：只照版面排，顏色是我們自己訂的值，字型是作者的字型。

## 4. 設計

### 4.1 版面（預設文件）

```text
┌──────────────────────────────┐  ← 右上角，離邊 8；黑色 75% 不透明
│ FPS                     59.8 │  ← 標籤白色靠左；數值依好壞上色、靠右
│ Frame                16.7 ms │
│ Max                  33.4 ms │
│ Memory             234.4 MiB │  ← 第 9 節選 B 後加上
│ ▁▁▂▁▁▁▁█▁▁▁▁▁▁▁▂▁▁▁▁▁▁▁▁▁▁▁ │  ← 長條，最近 120 幀；- - - 目標線（1／targetFps）
│ AMD Radeon Pro 5500M (metal) │  ← 作者的行：標籤靠左、數值靠右（GPU 名稱獨佔一行）
│ Window       1920x1080 Vsync │
│ Record      0.10 ms (4 pass) │
│ GPU done <=         16.53 ms │
└──────────────────────────────┘  ← 面板的高度跟著作者的行數走
```

- 設計畫布 1280×720（Fit，和 #445 一樣）。面板寬 240，一行高 15，字 12 pt，左右留白 6。在 1920×1080 的視窗裡，一行約 22 px。
- 顏色（全部寫在文件的 `colors` 裡）：面板 `#000000C0`；標籤 `#FFFFFFFF`；數值 好 `#FFFFFFFF`、普通 `#FF9F0AFF`（橘）、差 `#FF453AFF`（紅）；長條 好 `#4C8DFFFF`（藍）、普通 橘、差 紅；目標線 `#FFFFFF80`。好的時候是白字、藍長條，照 Metal HUD「正常就不顯眼」的配色。

### 4.2 欄位：只放量得到的

| 欄位 | 現在 | 這一批 | 來源 |
|---|---|---|---|
| FPS | 有（摘要那一行） | 拆成自己的一行，依好壞上色 | 歷史的平均幀間隔（`FrameIntervals::FramesPerSecond`） |
| 平均幀間隔 | 有 | 拆成自己的一行（`Frame`），上色 | `FrameIntervals::MeanNanoseconds` |
| 最長幀間隔 | 有 | 拆成自己的一行（`Max`），上色 | `FrameIntervals::MaxNanoseconds` |
| 幀間隔的長條 | 有 | 依門檻分三色＋目標線 | 歷史 |
| GPU 名稱與驅動 | 作者的行 | 作者的行（`GPU`／名稱） | Client：`SDLGPUStatus::DeviceName()`、`DriverName()` |
| 視窗像素與 present mode | 作者的行 | 作者的行（`Window`／`1920x1080 Vsync`） | Client：`WindowState`、`ActivePresentMode()` |
| 錄製的 CPU 時間 | 作者的行 | 作者的行（`Record`） | Client：`LastFrameTiming()` |
| GPU 看到做完的上限 | 作者的行 | 作者的行（`GPU done <=`） | Client：`LastFrameSeenDone()` |
| **GPU 實際花的時間** | 沒有 | **不做** | SDL 3.4.0 的 `SDL_gpu.h` 沒有 timestamp query（整個標頭搜不到 `timestamp`；可用的只有 fence，`SDL_QueryGPUFence`，`:4431`）。不拿 `GPU done <=` 冒充 GPU 時間 |
| present delay | 沒有 | 不做 | SDL 沒有提供 |
| Direct／Composited | 沒有 | 不做 | 只有 macOS 的 WindowServer 知道，SDL 沒有提供 |
| Game Mode | 沒有 | 不做 | 只有 macOS 有，SDL 沒有提供 |
| 行程的記憶體 | 沒有 | **這一批**（第 9 節第 1 點選 B）：自己的一行（`Memory`），binding `memory` | OS 層新增 `OS::Process::ResidentMemoryBytes()`（第 10 節） |

除了記憶體（第 9 節選 B），這一批沒有新增欄位：量得到的都已經有了，量不到的不放。其他要多的只有「依好壞上色」和「兩欄對齊」，這兩件是版面的事，不是欄位的事。

### 4.3 樣式搬到資料

**預設文件**：`engine/modules/world_performance_overlay/data/performance_overlay.ui.json`，是一份普通的 gyo.ui 文件。建置時由 CMake 讀進來，產生一個 `.cpp`，裡面只放這份文字。Engine 沒有自己的 catalog，所以預設要隨程式帶著，作者不用多做事：和 #445 一樣，只要列 units、給字型就能用。這和 `render` 把內建 shader 放在 `engine/modules/render/shaders/` 當檔案（`engine/modules/render/CMakeLists.txt:37-38`）是同一種分法：資料是資料檔，不寫在程式裡。

**作者整份換掉**：`PerformanceOverlayOptions` 多一個 `document`（`world_asset` 的 catalog 裡一份 `ui` asset 的 id）。
- 沒給：用預設文件，字型照 `font`（和 #445 一樣）。
- 給了：Module 向 `world_asset` 要這份文件（`Handle<UiAsset>`，`UiRoot::document` 本來就收這種，`UiRoot.hpp:31-33`）。文件裡的字型由文件自己的 `fonts` 宣告，`world_ui` 會一起載入（`UiAsset.hpp:1-5`）；`font` 用不到。作者要先登記 `UiDocumentLoader`，和他自己的畫面一樣。
- 作者可以從預設文件複製一份，放進自己的 catalog 再改。

**Module 和文件之間的約定**（寫進 Module 頁面，當成資料契約）：

| 約定 | 內容 | 文件沒有時 |
|---|---|---|
| canvas | `overlay` | 根的 failure（`world_ui` 本來就這樣報） |
| binding（Module 寫） | `fps`、`frame`、`max`、`memory`（string）；`fps_level`、`frame_level`、`max_level`（enum：`good`／`warn`／`bad`）；`lines`（list，欄位 `label`、`value`） | **不寫**：文件沒宣告的 binding，Module 就不寫。作者可以拿掉任何一欄 |
| 曲線的位置 | id 為 `graph` 的元素：Module 讀它排好之後的矩形（`UiRuntime::EvaluateLayout` 的 `boundsPixels`，`UiRuntime.hpp:26-34`、`:131`），曲線就畫在那裡 | 不畫曲線（作者拿掉曲線） |
| 曲線的顏色 | 文件 `colors` 裡的 `graph_good`、`graph_warn`、`graph_bad`、`graph_target` | 有 `graph` 元素卻少了顏色：`PerformanceOverlayFailure` 說少了哪一個，不畫曲線（不拿寫死的顏色頂替） |

數值上色用 gyo.ui 本來就有的 `text_color` 的 `select`（依 enum binding 選顏色，`UiDocumentCodec.cpp:334-351`）。不需要改 `ui`。

**面板的高度跟著行數走**：每一行（包括 `lines` 清單的每個項目）自己畫一條同色的底。行數變多，底就跟著接下去，面板看起來就是剛好包住內容。用的是 `fixed_step_list` 的 `template` 裡放一個 `panel`，不需要改 `ui`。

### 4.4 公開形狀的變化

| 型別 | 現在 | 改成 |
|---|---|---|
| `PerformanceOverlayOptions` | `visible`、`font` | 多 `document`（空＝預設文件） |
| `PerformanceOverlayLines` | `std::vector<std::string> lines` | `std::vector<PerformanceOverlayLine> lines`，`PerformanceOverlayLine{label, value}`（`value` 空：標籤佔整行） |
| `kMaxLines`（8） | Module 只取前 8 行 | **拿掉**：Module 全部交給文件，最多顯示幾行由文件的 `max_items` 決定 |
| `PerformanceOverlayFontFailure` | 字型被拒絕或載入失敗 | 改名 `PerformanceOverlayFailure`：字型或文件（asset）被拒絕或載入失敗，或文件少了曲線的顏色 |
| `PerformanceOverlayGraph` | `view`（設計畫布）、`area`（設計單位）、`fastestSeconds`、`slowestSeconds`、歷史 | `area` 改成 camera viewport 的像素（從排版來）、拿掉 `view`；多 `targetSeconds`、四種顏色（`GraphColours`） |
| `Detail::DesignSize()`、`GraphArea()` | 寫死的位置 | 拿掉 |

`PerformanceOverlayConfig`（`visible`、`refreshNanoseconds`、`targetFps`、`minFps`）不變。

### 4.5 好、普通、差怎麼分

一個幀間隔 `dt`（秒）：
- **好**：`dt ≤ 1.05／targetFps`。留 5%，是因為 VSync 下的幀間隔會在目標附近抖動，而且 59.94 Hz 的螢幕本來就略低於 60；不留的話，正常的幀一半會變成橘色。
- **差**：`dt > 1／minFps`。
- **普通**：其他。

FPS、平均、最長都用同一套規則（FPS 用平均幀間隔判）。門檻從 `PerformanceOverlayConfig` 的 `targetFps`、`minFps` 來，作者隨時可以改，和 #445 一樣。5% 是常數，不開放：它的作用是吸收螢幕的抖動，不是一條遊戲規則。長條的高度照舊用 log2 的比例（Bevy，`frame_time_graph.wesl:53-55`）；目標線畫在 `1／targetFps` 的高度。

### 4.6 Object_PvP 的接法

- `client_main.cpp` 的 `OverlayLines`（`:448-464`）改成回傳「標籤＋數值」：`AMD Radeon Pro 5500M (metal)`（數值空，獨佔一行；第 10 節）、`Window`／`1920x1080 Vsync`、`Record`／`0.10 ms (4 passes)`、`GPU done <=`／`16.53 ms`。
- 用預設文件，不給 `document`。字型照舊是 `kUiFont`。
- 設定頁和暫停畫面的開關不變。

## 5. 批次表〈後續小事〉裡重疊的兩件

| 項目 | 這一批處理嗎 | 理由 |
|---|---|---|
| 效能 HUD：曲線的層級（PO-3） | **不處理** | 曲線還是 `Overlay` phase 的 pass。這一批讓曲線的**位置**跟著文件走，但層級沒變。要讓曲線變成 UI 元素，`ui` 要多一種「畫一串數字」的元素型別，等於改 `ui` 的格式，比這一批大得多。原本的觸發條件（有作者需要疊過 HUD）也還沒出現 |
| 效能 HUD 與 `boot_logo` 的共用抽取 | **不處理** | 觸發條件是「下一個碰 `Orchestration`／`render` 介面的批」。這一批兩者的介面都不碰 |

## 6. 判定與測試

測試：`tests/common/performance_overlay/PerformanceOverlayTests.cpp`（ctest `performance_overlay.module`）、Object_PvP 的 Client 測試。

新增的判定：
- **RS-T1 預設文件**：預設文件能讀、能驗證（`UiDocumentCodec::Parse`），而且照第 4.3 節的約定提供 canvas、binding、`graph` 和四種顏色。
- **RS-T2 拆成欄位**：`fps`、`frame`、`max` 各自是那個數字；`*_level` 照第 4.5 節分級，三級都要走到，`1.05` 的邊界兩側也要測。
- **RS-T3 作者的行**：`lines` 每一項的 `label`、`value` 照作者給的；超過 8 行也全部交給文件。
- **RS-T4 作者換文件**：給 `document` 時，根的文件是那份 asset；文件沒宣告的 binding 不寫；沒有 `graph` 元素就不畫曲線；文件被拒絕或載入失敗時，`PerformanceOverlayFailure` 說是哪個 id、為什麼。
- **RS-T5 曲線跟著文件**：曲線的位置是 `graph` 元素排好之後的矩形（換一份把 `graph` 擺到別處的文件，曲線跟著過去）；長條的顏色依分級取文件裡的三種顏色；目標線的高度。
- **RS-T6 少了顏色**：有 `graph`、少了 `graph_bad` 之類的顏色時，`PerformanceOverlayFailure` 說少了哪一個、不畫曲線。

**改判定的檢證**（照 HANDOFF 的「改判定的檢證」；這些判定的意思變了，不是為了讓測試通過才改）：

| 現在的判定 | 守的性質 | 怎麼改 | 性質由誰接著守 |
|---|---|---|---|
| `[po-summary]`、`[po-write-on-show]`、`[po-refresh*]`（`:293`、`:308-318`，讀 `summary` 這個 binding） | 數字對、按間隔更新 | binding 從 `summary` 改成 `fps`／`frame`／`max` | 同樣的判定改讀新的 binding（RS-T2），更新間隔的判定不變 |
| `[po-graph-colour]`（`:404-405`，綠多於紅、紅 255） | 越慢越紅 | 連續混色改成三級 | RS-T5：三級各自取文件的顏色；突變 `po-graph-*` 換成分級版 |
| `[po-graph-*]` 的 `graph.area`（`:401-403`，設計單位） | 長條在框裡、高度比例 | `area` 改成像素 | 高度比例的判定不變，只改單位；位置由 RS-T5 守 |
| 作者的行（`:349-359`，前 8 行） | 作者寫什麼就顯示什麼 | 型別改成標籤＋數值，不再截成 8 行 | RS-T3 |
| `[po-font-failed]`、`[po-font-ok]`（`:415-432`） | 字型出問題要說出來（PO-5） | 型別改名 | 同樣的判定，改用新名字；文件的失敗由 RS-T4 加上 |

**相關的突變**（D184：只跑相關的）：`tests/common/performance_overlay/performance_overlay_mutations.json` 裡 `find` 落在這次改動範圍的那些（`po-lines-dropped`、`po-font-failure-untold`、`po-graph-*`），換成新的寫法；再加 `rs-level-boundary`（把 1.05 改成 1.0）、`rs-level-bad`（`>` 改成 `>=`）、`rs-binding-undeclared-written`、`rs-graph-colour-fallback`（少顏色時改用寫死的顏色）、`rs-graph-area-fixed`（曲線位置不跟文件）。PR 合併前在背景把這個檔案完整跑一次。（這份清單已於 #674 刪除。）

## 7. 給使用者看的截圖（三平台各一張）

合併前，三個平台各截一張新 HUD 的圖，和第 1 節的 Metal HUD 放在一起比：
- **macOS**：卡片自己截（computer-use，主菜單，視窗 1920×1080，portable 模式）。
- **Linux**：先試 `docker context gyo-linux` 裡用 Xvfb＋Lavapipe 跑 Client 再截圖。**還沒確認這條路走得通**；走不通的話，改成寫一支腳本讓使用者在 Linux 機器上跑。
- **Windows**：寫一支腳本（建置好的 Client、portable 模式、HUD 打開），使用者在 Windows 機器上跑，按 Win+Shift+S 截圖。照「實機場次每台一支腳本」，交出前每條命令都先實際跑過。

截圖放在主 checkout 的 `build/evidence/gyo2-performance-overlay-restyle/`。

## 8. 批次、模型、檔位

這一批改 Module 的公開形狀（第 4.4 節），還新增一份資料契約（第 4.3 節），照 `agents/navigator.md` 算**上段**。

```text
v8-arch-gyo2-performance-overlay-restyle
├─ S1  Opus／high｜樣式搬到資料：預設文件與嵌入、document 選項、約定、公開型別（RS-T1、T4、T6）
├─ S2  Opus／high｜版面與上色：預設文件的內容、分級、長條與目標線（RS-T2、T3、T5）
├─ S3  Opus／high｜Object_PvP：OverlayLines 改成標籤＋數值
├─ D   Opus／high｜設計審查
├─ R   Fable／high｜純粹 Code Review（只給 S1〜S3 的 git 範圍）
└─ L1  三平台綠；macOS 截圖；dev_log 和這一批同一個變更提交；Linux、Windows 截圖照第 7 節
```

| 代號 | 實作者 | 審查者 | 驗證者 | 理由 |
|---|---|---|---|---|
| S1 | Opus／high | Opus／high（D）、Fable／high（R） | Opus／high | 上段（公開介面、資料契約）；用 `ui`、`world_asset` 現成的介面組起來，不涉及時序或協議，不用 xhigh |
| S2 | Opus／high | 同上 | 同上 | 同上 |
| S3 | Opus／high | 同上 | 同上 | 遊戲層跟著公開型別改 |

- 一個 PR，base `gyo2`，draft。S1、S2、S3 依序做。
- 文件：本宣告、Module 頁面 `performance-overlay.zh-Hant.md`（第 2、3、5 節與約定；PO-5 的名字；新增一條 Design Invariant「外觀是資料」，最終文字在合併前核准時定）、dev_log。HANDOFF 和批次表由主會話記。
- 合併等使用者在主會話說「合併」。

**停止條件**：
- 實作時發現 gyo.ui 做不到第 4.3 節的哪一件（例如 `fixed_step_list` 的項目沒辦法自帶底色），就停下回報，不改 `ui` 來將就。
- 時間盒：實作加測試估 4 小時，超過 6 小時就停下回報。
- 要改第 4.4 節沒列的公開型別，就停下回報。

## 9. 請使用者決定

1. **行程的記憶體要不要放進這一批**（Metal HUD 的 `App: 134MB`）。
   - A：不放（建議）。這一批只改外觀；記憶體要在 OS 層三個平台各寫一個函數（macOS `task_info`、Windows `GetProcessMemoryInfo`、Linux `/proc/self/statm`），而且照 Module 頁面第 6 節的替換條件，出現第二個讀的人時，應該做成一般化的 diagnostics store。等有人點名再開一批。
   - B：放進來。多一個 OS 層的函數和它的三平台測試，大約多半天。
2. **整體方向**：照第 4 節做（Engine 出一份照 Metal HUD 排的預設文件，作者可以整份換掉）。核准就照做。

列的順序（第 3 節）、顏色的值、5% 的容許、長條加目標線，這些照卡片的指示和別家的做法由卡片判。看了截圖不滿意，再調預設文件就好：只改資料，不改程式。

## 10. 核准後的修訂（2026-12-05〜06，實作時）

**第 9 節的決定**：1 選 B（記憶體放進來）；2 照第 4 節做。實作中使用者補了兩句：「首先，如果我們的os層支撐不了就加OS的功能。」「第二，這個HUD是一個Module別忘了。」

**記憶體**（第 4.2 節）：
- OS 層新增 `OS::Process::ResidentMemoryBytes()`（`engine/core/os/include/engine/os/Process.hpp`），回傳行程現在佔用的實體記憶體（bytes），失敗回 `OSError`。macOS 用 `task_info(MACH_TASK_BASIC_INFO)` 的 `resident_size`，Linux 讀 `/proc/self/statm` 的第二欄乘上頁大小，Windows 用 `GetProcessMemoryInfo` 的 `WorkingSetSize`（Windows 7 起是 kernel32 的 `K32GetProcessMemoryInfo`，不另外連結 `psapi`，見第 10 節）。照 Bevy 的做法：`bevy_diagnostic` 的 `system_information_diagnostics_plugin.rs:149-163` 用 sysinfo 的 `Process::memory()`，sysinfo 在這三個平台讀的也是同樣的來源。
- Module 讀 OS 層，再把數字寫進 `memory` binding（`134.5 MiB`；讀不到寫 `n/a`）。HUD 仍然是一個 Module：遊戲不用做任何事。
- 測試：`tests/common/os/ProcessTests.cpp` 碰 64 MiB 的記憶體，確認數字至少增加一半。

**和第 4.4 節不同、或第 4.4 節沒列的公開形狀**（都是第 4.3、4.5 節已核准內容的寫法，不是新的設計）：
- `FrameLevel`、`FrameLevelOf`、`FrameLevelName`、`kTargetSlack`（第 4.5 節的分級）。
- 約定的名字寫成常數：`kCanvas`、`kFpsBinding` 等 binding id、`kLevelSuffix`、`kLabelField`、`kValueField`、`kGraphElement`、`kGraphColours`（第 4.3 節的約定）。
- `PerformanceOverlayGraph` 沒有第 4.4 節寫的 `warnSeconds`：分級只要 `targetSeconds` 和 `slowestSeconds` 就夠，多一個欄位是重複的資料。

**實作時測試抓到的錯**：曲線的顏色原本直接把文件的顏色轉成 0〜255。gyo.ui 的顏色是線性的（`UiColor`），`ui_render` 畫的時候會先轉成 sRGB（`UiRenderModule.cpp:136-142`），所以同一個顏色名字，曲線會比文字暗。`GraphPass` 改成和 `ui_render` 一樣先轉 sRGB；突變 `rs-graph-colour-linear` 守這一點。

**拿掉的程式**：`ShowOverlay` 裡「asset 載入成功就清掉 `PerformanceOverlayFailure::asset`」那一行。Handle 失敗後不會重新要，同一個 World 裡失敗的 asset 不會變成成功；新的 World 在 `Prepare` 本來就重設 failure。這一行跑不到，所以拿掉（AGENTS §2.2）。

**測試用的作者文件**（`tests/common/performance_overlay/content/`）：`author`（只宣告 `fps`，`graph` 擺在別處）、`no_graph`（沒有 `graph`，也沒有曲線的顏色：確認沒有曲線的文件不會被要求曲線的顏色）、`no_bad`（有 `graph`、少了 `graph_bad`）。

**突變**（第 6 節列的是計畫時的名字，實際的名字以 `performance_overlay_mutations.json` 為準；這份清單已於 #674 刪除）：改了 `po-lines-dropped`、`po-font-failure-untold`；新增 `rs-document-failure-untold`、`rs-level-no-slack`、`rs-level-bad-at-slowest`、`rs-level-max-by-mean`、`rs-level-target-fixed`、`rs-memory-unread`、`rs-undeclared-written`、`rs-author-document-ignored`、`rs-graph-element-ignored`、`rs-no-graph-asks-colours`、`rs-missing-colour-drawn`、`rs-missing-colour-untold`、`rs-graph-one-colour`、`rs-graph-colour-linear`、`rs-target-line-misplaced`。第 6 節的 `rs-graph-colour-fallback`（少了顏色時用寫死的顏色）沒有加：程式裡沒有寫死的顏色可以退回去，少了顏色就不畫，由 `rs-missing-colour-drawn` 守。

**macOS 截圖後的調整**（`06-restyle-macos-window-gpu-overlap.jpg`）：`GPU` 那一行的數值（`AMD Radeon Pro 5500M (metal)`）太長，靠右對齊時蓋到左邊的標籤。改成照 Metal HUD 的裝置那一行：GPU 名稱當標籤、數值留空，獨佔一行（約定本來就允許數值空時標籤佔整行）。只改 Object_PvP 的 `OverlayLines`，不改 Module 和預設文件。

**Windows 實機之後的調整**（2026-12-06，使用者在主會話：「只有一個問題就是如果GPU 名字太長，那個（顯示模式）會被截掉。」修法使用者回「沒問題，照你建議」）：GPU 名稱和驅動同一行時，名稱比一行長（預設文件文字區 228）就把結尾的 `(驅動)` 裁掉；gyo.ui 沒有處理過長文字的方式，直接裁切。改成驅動另起一行（`Driver`／`direct3d12`），GPU 名稱獨佔一行，照 Godot `editor/editor_node.cpp:6243-6264` 把驅動和顯卡名稱分開。兩行由 client 程式庫的 `GpuLines`（`games/object_fps_pvp/src/client/OverlayLines.cpp`）組，`client_main.cpp` 的 `OverlayLines` 呼叫它，所以測得到。名稱本身太長時尾巴仍然會被裁；gyo.ui 的文字溢出處理（省略號，Godot `TextServer::OverrunBehavior`）另開一張卡，不在這一批（停止條件：不改 `ui`）。預設文件的 preview 跟著改成兩行。

**審查之後的調整**（設計審查 Opus／high、純粹 Code Review Fable／high；逐條在 dev_log）：
- 第 4.3 節約定表的「文件沒宣告的 binding 不寫」改掉：`world_ui` 只查文件引用的 binding，多寫的不影響，所以頂層的 binding 全部都寫。真正會讓清單失敗的是 `lines` 每一項的欄位（`world_ui` 要和宣告完全一樣），所以改成只放文件替 `lines` 宣告的欄位。
- 拿掉 `fps_level`：它和 `frame_level` 都由平均幀間隔判，永遠一樣。預設文件的 FPS 改看 `frame_level`。
- 文件只有一個來源：曲線讀 `world_ui` 排版用的那份（`UiRuntime::Document()`），作者的文件重新載入時跟著換。
- PO-6 的寫法縮小（數字的格式與單位、長條的幾何由 Module 決定）。2026-12-06 使用者核准照這個寫法定稿（HANDOFF `v8-arch-gyo2-perf-hud-restyle-q3-q5`）。

**L1 第 1 次之後**：Windows 不連結 `psapi`（`tests/common/os/CMakeLists.txt` 的連結期待只允許列出的系統函式庫；`GetProcessMemoryInfo` 由 kernel32 提供）。

**讀記憶體失敗**（2026-12-06 使用者決定，HANDOFF `v8-arch-gyo2-perf-hud-restyle-q3-q5`；這是第 4.4 節沒列的公開型別變更，停止條件由這個決定核准）：`PerformanceOverlayFailure` 加 `std::optional<OS::OSError> memory`。讀不到時放 OS 層的錯誤，畫面寫 `n/a`，其他照樣顯示、不中斷；下次讀到就清掉。`performance_overlay` 程式庫因此公開連結 `GYO::OS`（只用 `OSError` 型別）。測試：讀到時沒有失敗（`[rs-memory-ok]`）、之前的失敗在讀到後清掉（`[rs-memory-cleared]`）；突變 `rs-memory-failure-kept`、`rs-memory-failure-on-read`。OS 在測試的三個平台都讀得到，錯誤那一邊沒有測試：要測就得加替代 OS 的測試接口，不加。
