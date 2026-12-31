<!-- batch: old-architecture-target-v2 -->
# 效能 HUD Module 的事前宣告（`v8-arch-gyo2-performance-overlay`）

日期：2026-12-05。「任務卡」效能 HUD Module（架構師開的卡）。作者 Opus 5.5／high。
狀態：**修訂 1，已核准**（使用者 2026-12-05：「選 B，核准，開始」＝第 9 節第 1 點 A、第 2 點放、第 3 點 B）。實作時的調整見第 10 節；Module 的頁面是 [performance-overlay.zh-Hant.md](performance-overlay.zh-Hant.md)。
修訂 1（2026-12-05）：開關從啟動參數改到 Client 的設定頁，執行中隨時切換（第 4.5 節；使用者原話在下面）。

**使用者原話**（2026-12-05，在「任務卡」Client 畫面閃爍；閃爍卡照四樣格式轉給主會話）：
「另外，你的這個右上角的性能測試很不錯，請做成一個Module，可以在客戶端的啟動中做一個開關。是否顯示，這個交給主會話，開一張任務卡。」

修訂 1 的原話（2026-12-05，看過草稿之後，在這張卡）：「我希望把，這個開關放在設定的資料框裡。可以隨時啟動和關閉。以便未來我自己做測試時發現問題。」

**使用者看到的東西**：Apple 的 Metal Performance HUD，不是 GYO 畫的。閃爍卡用環境變數 `MTL_HUD_ENABLED=1` 啟動 Client，沒改程式（出處：主 checkout 的 `build/evidence/gyo2-client-flicker/20261205-141258/client-hud.log`，`[libMTLHud]` 那幾行）。它顯示 GPU 名稱、FPS、frame interval 的曲線、present delay、解析度。只有 macOS／Metal 有；Windows（D3D12／Vulkan）、Linux（Vulkan）沒有同樣的東西。

## 0. 代號對照

| 代號 | 白話 |
|---|---|
| `v8-arch-gyo2-performance-overlay` | 這一批：Engine 加一個選用的 Module `performance_overlay`，在畫面右上角畫 FPS、幀間隔與它的曲線，三個平台都一樣；Client 的設定頁有一個開關，執行中隨時開關、存進設定檔，預設關 |
| P1 | 量測＋文字＋執行中的顯示開關：幀間隔的歷史、FPS、平均與最長的幀間隔、作者給的幾行字；Client 的設定頁開關與 GPU 那幾行 |
| P2 | 曲線：最近 120 幀的幀間隔畫成長條 |

## 1. 要解決的問題（遊戲的例子）

使用者在 Windows 上玩 Object_PvP，覺得畫面一頓一頓的。現在要看「是不是掉幀、掉多少」，只有兩條路：開 `--verbose` 看 log 裡的 `slow frame: 108.5 ms`（只記超過 100 ms 的幀，`games/object_fps_pvp/src/client_main.cpp:135`、`:185`），或在 Mac 上開 Metal HUD。Windows 和 Linux 上沒有畫面上的即時數字。

這一批之後：在主菜單的「設定」把「パフォーマンス表示」切成オン、按「適用」，馬上（不用重開）三個平台的右上角都有一塊半透明的框：第一行 `60.0 FPS  16.7 ms  max 33.4 ms`，下面是最近 120 幀的長條（一條一幀，越高越慢），再下面是 Client 自己加的幾行（`metal · Vsync · 1920×1080`、錄製 CPU 時間、GPU 看到做完的時刻）。再切回オフ就消失；設定存進 `settings.json`，下次啟動照舊。HUD 關著的時候也一直在量，所以一打開，前面 120 幀的曲線就在。換一款用 GYO 做的解謎遊戲，作者只要把 Module 列進 units、給一個字型，就有同樣的框，不必寫量測與畫圖的程式。

## 2. 前提：Engine 要解決，還是作者能處理

- **作者今天能自己做**。要的東西都已經公開：幀間隔是 `world_time` 的 `RealTime::delta`（`engine/modules/world_time/include/engine/world_time/TimeTypes.hpp:65`），GPU 的計時是 `SDLGPUStatus::LastFrameTiming()`／`LastFrameSeenDone()`（`plugins/sdl_gpu/include/plugins/sdl_gpu/SDLGPUPlugin.hpp:144-147`），字可以用作者自己拿著的 UI 文件畫（`engine/modules/ui/include/engine/ui/UiRoot.hpp:33`）。Object_PvP 的 slow frame log 就是在遊戲層自己做的。所以這**不是**「只有 Engine 做得到」的事。
- **放進 Engine 的理由是 §1.10 的便利預設**：每款遊戲要量的是同一個東西（Engine 的幀迴圈），畫法也一樣。Bevy（`bevy_dev_tools`）和 Godot（`Performance`、`--print-fps`）都由 Engine 提供（第 5 節）。Module 是選用的：不列進 units 就完全不存在，列了也可以關；不規定作者一定要用、也不擋作者自己做。
- 有兩件事作者要自己寫會比較麻煩，Engine 做比較合適：(a) Client 換畫面時會換掉 Frame World，曲線要跨過換畫面才看得到換畫面那一下的卡頓；這要放在 Product 的 buffer，和 `boot_logo` 一樣（`engine/modules/boot_logo/include/engine/boot_logo/BootLogoModule.hpp:10-14`）。(b) 曲線用 render World 的 2D pass 畫（第 4.4 節），作者自己做要碰 render World 的 stage。
- 這不是「放鬆底層機制」：這一批不改 Kernel、編排層、`render`、`ui` 的契約，只加一個用公開介面組起來的 Module。

## 3. 歸屬

- **Engine Module `performance_overlay`**（`engine/modules/performance_overlay`）。照 Module 判準：我們自己維護、介面是我們的，所以是 Module，不是 Plugin。`config/modules.csv` 的 `default=no`：Product 不列它就不帶（和 `world_ui`、`render_world` 一樣）。
- **不是工具**：工具是另外跑的程式、經資料格式交接（AGENTS §1.7）。這個 HUD 在遊戲執行時、在同一個 Product 裡畫，和 Bevy 的 `bevy_dev_tools` 一樣屬於引擎的執行期 Module。
- **不放 Kernel**：Kernel 的職責是 ECS。
- **不放 `sdl_gpu`／`sdl_window`**：Plugin 是 SDL 的 adapter（§1.4），不帶 Engine 的畫面元素。
- **Engine 不讀 Plugin**（§1.3）：Module 不 include `SDLGPUStatus`。GPU 那幾行由遊戲層（Client）的接線抄進 Module 的 `PerformanceOverlayLines`（第 4.2 節）。這和 Bevy 的分法同方向：`bevy_render` 把自己的計時寫進 `bevy_diagnostic` 的 store，overlay 只讀 store（`crates/bevy_render/src/diagnostic/mod.rs:64-70`、`:127-136`）。差別是 GYO 這邊寫的人是遊戲層，不是 Plugin（第 5.3 節）。
- **遊戲層（Object_PvP 的 Client）**：設定頁的開關與設定檔的欄位、把 Module 列進 units、給字型、抄 GPU 那幾行。

## 4. 設計

### 4.1 一個 Module，進兩種 World

照 GYO 現有的分法（`world_ui` 在來源 World、`ui_render` 在 render World），這個 Module 在兩種 World 裡做不同的事。看 World 帶了什麼來決定，不另外加設定：

| World | 條件 | 做什麼 |
|---|---|---|
| 來源 World（Client 的 Frame World） | 帶 `world_ui` 與 `world_time` | 量幀間隔、更新歷史、放一個 UI 根顯示字（P1） |
| render World（Client 的 Render World） | 帶 `render_world` | 從來源 World 抽出歷史，在最後補一個 2D pass 畫長條（P2） |

一個 World 兩個條件都不符就什麼都不做。依賴：`world_time`、`world_ui`、`ui`、`text`、`render`、`render_world`、`camera`（目標的大小）、`world_asset`（讀字型的 `contentRoot`）。

### 4.2 資料：怎麼量、怎麼接

- **幀間隔**：來源 World 每幀在 `Last` stage 讀 `RealTime::delta`，放進歷史。`delta == 0`（第一幀）不放，照 Bevy（`crates/bevy_diagnostic/src/frame_time_diagnostics_plugin.rs:80-83`）。
- **歷史**：最近 `kHistoryFrames = 120` 幀（Bevy 的 `DEFAULT_MAX_HISTORY_LENGTH`，`crates/bevy_diagnostic/src/lib.rs:51`），滿了丟最舊的。放在 Product 的 buffer（`PerformanceOverlayState`），所以 Client 換畫面、Frame World 被換掉之後，曲線接著畫。寫的只有來源 World 的那一個 System。
- **顯示的數字**：都從同一段歷史算：平均幀間隔、FPS＝1000／平均（ms）、最長的幀間隔。Bevy 的 FPS overlay 顯示的是 EMA（`fps_overlay.rs:263-266`，平滑係數 `2/(120+1)`，`frame_time_diagnostics_plugin.rs:33`）；這裡用簡單平均（Bevy 也有，`diagnostic.rs:243`），理由是「最長」要和平均同一個窗口才對得上。
- **更新字的頻率**：每 100 ms 改一次 binding（Bevy 的預設，`fps_overlay.rs:131`）；歷史每幀都更新。這兩個是常數，不做成作者的欄位。
- **作者給的行**：`PerformanceOverlayLines`（來源 World 的 Resource，`std::vector<std::string>`）。作者寫什麼就顯示什麼，最多 `kLines = 8` 行，多的不顯示。Module 不解讀內容。
- **和現有的東西怎麼接**：
  - `FrameTiming`／`FrameSeenDone`（`SDLGPUPlugin.hpp:85-105`）：Client 在 Frame World 的 `ExchangeIn` 裡讀 `SDLGPUStatus`，寫進 `PerformanceOverlayLines`（和現有的 `DrawnFrames` 同一個做法，`client_main.cpp:450-462`）。Client 寫的行：驅動名稱與 present mode、GPU 名稱、視窗的實際像素、上一幀錄製的 CPU 時間（各 pass 的 `cpu` 加總）、`LastFrameSeenDone()` 的 `within`（寫成「GPU 看到做完 ≤ x ms」，不寫成 GPU 時間：它不是，`SDLGPUPlugin.hpp:94-100`）。只在開關打開時接。
  - **GPU 名稱**：`sdl_gpu` 加一個 getter `SDLGPUStatus::DeviceName()`，讀 SDL 3.4 的 `SDL_GetGPUDeviceProperties` 的 `SDL_PROP_GPU_DEVICE_NAME_STRING`（`SDL_gpu.h:2549-2551`，release-3.4.0）。外接螢幕、多張顯示卡時，看得出畫的是哪一張。這是唯一改 Plugin 的地方。
  - **heartbeat、slow frame log**：不動（`client_main.cpp:135-185`、`:235-368`）。它們是 `--verbose` 的 log，記的是「卡住時在哪一段」，這個 HUD 記的是「每幀多久」，兩者並存。閃爍卡的偵測程式也不動。
- **量不到的**：present delay、GPU 實際花的時間。SDL 3.4 沒有 timestamp query（RC-RP5，`docs/architecture/target/v2/sdl.zh-Hant.md` 的除錯標記與計時一段），也沒有 present 的時刻。這些只有 Metal HUD（macOS）或擷取工具看得到（第 7 節）。

### 4.3 顯示（P1）：用 ui Module 畫字

- 來源 World 放一個 UI 根（`UiRoot`）：文件是 Module 在程式裡建的 `UiDocument`（`UiDocumentRef` 的第三種，`UiRoot.hpp:33`），不需要 catalog 裡的資產。
  - `order = kOverlayOrder = INT32_MAX - 32`：同一台相機上最後畫（`UiRoot.hpp:44-45`）。照 Bevy 的 `FPS_OVERLAY_ZINDEX = i32::MAX - 32`（`fps_overlay.rs:34-37`），留空間給作者硬要蓋在上面的東西。
  - `acceptsInput = false`（`UiRoot.hpp:47`）：不吃滑鼠和鍵盤，照 Bevy 的 `Pickable::IGNORE`（`fps_overlay.rs:201`、`:209`）。
  - `camera` 不指定：用 target 0 上 order 最大的相機（ui 的預設）。沒有相機的畫面就不顯示字，這是 ui 的規則，不另外處理。
  - 版面：錨在右上角（使用者看到的位置）；一塊半透明的 panel，上面一行 Module 自己的數字（binding：數字型），下面一個 `fixed_step_list`（binding：List，每項一個字串）放作者給的行。
- **字型**：Engine 沒有內建字型（Bevy 有 `default_font`，第 5.3 節）。`PerformanceOverlayOptions::font` 是作者給的字型，`world_asset` 的 `contentRoot` 下的相對路徑；Module 在 `Configure` 讀進來，各 World 用 `UiText::AddFont` 加。開著卻沒給字型、或讀不到，是啟動錯誤（說出發生了什麼，Engine 不拿別的字型頂替；和 `boot_logo` 讀不到作者的圖同樣處理，`BootLogoModule.hpp:16-18`）。

### 4.4 顯示（P2）：曲線用 render World 的 2D pass

- ui 的元素大小是文件裡固定的（`UiRectTransform`，`engine/modules/ui/include/engine/ui/UiDocument.hpp:71-77`），binding 改不了高度，所以長條不能用 ui 畫。Bevy 是另寫一個 UI material 的 shader（`frame_time_graph/mod.rs:79-96`）；GYO 不為它加 shader。
- 改用 `boot_logo` 的做法：render World 在 `kSubmitStage` 前插一個 stage，補一個 `Pass2D`，用白色貼圖（`TextureId{}`，`engine/modules/render/include/engine/render/RenderCommands.hpp:97`）畫 120 條長方形。資料在 extract schedule 從來源 World 讀（同 `boot_logo` 讀 `CameraTargetSizes` 的路，`BootLogoModule.hpp:20-22`）。
- 高度與顏色照 Bevy 的 frame time graph：目標 60 FPS、最低 30 FPS（`fps_overlay.rs:163-170`），縱軸用 log2（`frame_time_graph/mod.rs:65-75`），比目標快是綠、比最低慢是紅、中間是黃。這三個是常數。
- 位置：主目標的右上角，固定的實際像素大小；字的框接在它下面。兩者一個在 render pass、一個在 UI 的 viewport，邊界可能差幾個像素，這一批不追。

### 4.5 開關：Client 的設定頁，執行中隨時切換，預設關

**Engine 這邊**（照 Bevy 的 `FpsOverlayConfig`：Plugin 給起始值，執行中改 Resource 就切換，`fps_overlay.rs:54-57`、`:87`、`:96-98`、`:283-311`）：
- `PerformanceOverlayConfig`（來源 World 的 Resource）：`bool visible`。作者在任何時候改它，下一幀生效。
- `PerformanceOverlayOptions`（`ProductDescription::options`）：
  - `bool visible = true`：每個來源 World 的 `PerformanceOverlayConfig` 的起始值。照 Bevy 的預設 true（`fps_overlay.rs:130`）：把 Module 列進 units 的作者，預設就是想看到它。
  - `std::string font`：見 4.3。
  - 只有這兩個欄位。
- **關著的時候**：量測照跑（每幀放一個數進歷史），字不更新、UI 根切到一個空的 canvas（ui 換 canvas 就生效，`UiRoot.hpp` 的 `canvas`）、曲線的 pass 不排。所以打開的那一刻，前面的歷史已經在，看得到「打開之前那幾秒」。
- Frame World 換掉時，新的 World 的 `visible` 回到起始值；要一直保持的作者（Client）自己在每個 World 寫一次（下一點）。

**Client 這邊**：
- **設定頁**：主菜單的「設定」多一列「パフォーマンス表示: オン／オフ」，和 VSync 同一種做法：按一下切換、按「適用」生效並存檔（`games/object_fps_pvp/src/client/Screens.cpp:105-111`、`:175-218`；文件 `assets/object_fps_pvp/ui/pvp_menu.json` 的 `settings` canvas 加一個按鈕、一個 binding、一個 action `pvp.performance_overlay`）。
- **設定檔**：`ClientSettings` 多一個 `bool performanceOverlay = false`（`Settings.hpp:35-47`）；`settings.json` 多一個**可省略**的鍵 `"performanceOverlay"`，沒有就是 false。版本號維持 1：舊的檔案照樣讀（沒有這個鍵＝關），舊的 Client 讀新的檔案也只是不看這個鍵（`DecodeSettings` 只讀它認得的鍵，`Settings.cpp:44-72`）。和可省略的 `name` 同一種處理。
- **接線**：Frame World 一個 System，`ClientSettings::performanceOverlay` 和 `PerformanceOverlayConfig::visible` 不同時就寫過去（每個畫面的 World 一建好、以及「適用」之後的那一幀）。`ClientSettings` 本來就跟著換畫面走（`Settings.hpp:36-38`），所以換畫面後開關照舊。
- **預設關**：玩家平常不需要看到；Godot 的 `print_fps` 預設也是 false（`main/main.cpp:2263`）。
- **不加啟動參數**：使用者要的是設定頁的開關；一個開關兩個入口，要再定兩邊誰優先，這一批不做。

**「隨時」的範圍**（第 9 節第 3 點）：現在的設定頁只從主菜單進得去；遊戲中按 Esc 的暫停畫面只有「再開」「撤退」（`assets/object_fps_pvp/ui/pvp_game.json` 的 `pause` canvas）。所以只做設定頁的話，遊戲中要切換得先離開遊戲。建議在暫停畫面也放同一個開關（寫同一個 `ClientSettings`、同樣存檔），遊戲中按 Esc 就能切。

## 5. 別家對照

### 5.1 Bevy（主參考）

| 項目 | Bevy | 出處 |
|---|---|---|
| 量測與顯示分開 | `FrameTimeDiagnosticsPlugin` 只量（`fps`、`frame_time`、`frame_count` 進 `DiagnosticsStore`）；`FpsOverlayPlugin` 只讀 store 來畫 | `crates/bevy_diagnostic/src/frame_time_diagnostics_plugin.rs:38-88`；`crates/bevy_dev_tools/src/fps_overlay.rs:68-105`、`:257-268` |
| 量什麼 | `Time<Real>` 的 delta；delta 為 0 不記 | `frame_time_diagnostics_plugin.rs:73-88` |
| 歷史長度 | 120 | `crates/bevy_diagnostic/src/lib.rs:51` |
| 顯示 | bevy_ui 的節點，`GlobalZIndex(i32::MAX - 32)`、`Pickable::IGNORE`、絕對定位 | `fps_overlay.rs:34-37`、`:191-211` |
| 更新頻率 | 預設 100 ms；低於 50 ms 會警告 | `fps_overlay.rs:39-40`、`:79-85`、`:131` |
| 開關 | `FpsOverlayConfig::enabled`（預設 true），改 Resource 就切換 | `fps_overlay.rs:107-136`、`:283-311` |
| 曲線 | `FrameTimeGraphPlugin`：UI material＋自己的 shader，log2 縱軸，目標／最低 FPS 決定顏色 | `crates/bevy_dev_tools/src/frame_time_graph/mod.rs:27-128` |
| 多項數字的框 | `DiagnosticsOverlay`：任何 `DiagnosticPath` 都能列，可拖曳、可收合 | `crates/bevy_dev_tools/src/diagnostics_overlay.rs:33-116` |
| render 端的計時 | `RenderDiagnosticsPlugin`：render app 錄完一幀，經 `Arc<Mutex>` 交回主 World，再寫進 store | `crates/bevy_render/src/diagnostic/mod.rs:64-70`、`:127-136` |
| **原生 HUD** | 文件直接建議「能用平台原生的就用」，Metal 的寫法就是設環境變數 `MTL_HUD_ENABLED=1`；Bevy 不包它 | `fps_overlay.rs:46-52` |

### 5.2 Godot

| 項目 | Godot | 出處 |
|---|---|---|
| 量測 | `Performance` 單例，固定的 monitor 列舉（`TIME_FPS`、`TIME_PROCESS`…、`RENDER_TOTAL_DRAW_CALLS_IN_FRAME`），也能 `add_custom_monitor` | `main/performance.h:64-130`、`:140`、`:149` |
| FPS 的算法 | 每秒數一次畫了幾幀（不是平均幀間隔）；同時記這一秒裡 process 最長的時間 | `main/main.cpp:5170-5190`；`core/config/engine.h:134` |
| 顯示 | 遊戲裡沒有內建的 overlay；數字在編輯器的 debugger 裡看，或印到 stdout | `main/main.cpp:5175-5179` |
| 開關 | 啟動參數 `--print-fps`；專案設定 `debug/settings/stdout/print_fps`，預設 false | `main/main.cpp:634`、`:1950-1951`、`:2263`、`:3544` |

### 5.3 和 Bevy 不同的地方

| 不同處 | 衝突點 | 膠水 |
|---|---|---|
| 沒有一般化的 diagnostics store（Bevy 的 `DiagnosticsStore`＋路徑），量測放在這個 Module 裡 | 之後要讓別的東西（log、別的 overlay）讀同一份數字時，要把量測拆出去成自己的 Module，公開的名字會變 | 現在 0：只有這一個讀的人。拆的時機是出現第二個讀的人 |
| GPU 的數字由遊戲層抄進來（`PerformanceOverlayLines`），不是 render 端自己寫進 store | Bevy 是 `bevy_render` 自己寫；GYO 的 Plugin 不依賴這個 Module（Plugin 不該為一個選用的除錯畫面加依賴），而且使用者 2026-11-27 決定計時不寫進渲染 World（`docs/architecture/target/v2/render-pipeline-declaration.zh-Hant.md:658`） | Client 約 30 行（讀 `SDLGPUStatus`、排成字串）。另一款遊戲要看 GPU 數字也要寫一樣的 30 行 |
| 作者給的是「幾行字」，不是有名字的數值 | Bevy 的每一項有路徑、單位、精度，overlay 自己格式化；GYO 由作者排好字串 | 作者自己 `std::format`。換來的是 Module 不必知道驅動名稱、present mode 這類非數值的東西 |
| 沒有內建字型 | Bevy 的 `bevy_text` 有 `default_font`；GYO 的 Engine 不帶字型（授權與大小） | 作者在 options 給一個路徑，1 行。沒給就是啟動錯誤 |
| 曲線用 render World 的 2D pass，不用 UI material shader | GYO 的 ui 沒有自訂 material；字和曲線分在兩個 World，位置各算各的 | `boot_logo` 那樣的一個 stage＋一個純函式產生 `Pass2D`，估 150 行 |
| FPS 用 120 幀的簡單平均，不用 EMA | 數字跳得比 Bevy 多一點 | 0 |
| 開關在遊戲的設定頁、存進設定檔 | Bevy 只有 Resource，怎麼開由遊戲決定；這一點和 Bevy 一樣，設定頁是 Client 的事 | Client：設定頁一列、設定檔一個鍵、一個接線 System，約 60 行（含 UI 文件） |

### 5.4 Metal HUD 要不要包一層

**建議不包**，照 Bevy（`fps_overlay.rs:46-52`）：
- 它不用改程式就能用（閃爍卡就是這樣用的），包一層只是換一個開法。
- 要在程式裡開，有兩種：啟動時 `setenv`（必須在 Metal 建裝置之前，有沒有效**未確認**），或拿 SDL 建的 `CAMetalLayer` 設 `developerHUDProperties`（要在 `sdl_gpu` 寫 Objective-C，碰 SDL 內部的 layer）。兩種都只有 macOS 有，而主戰場是 Windows（Client）和 Linux（Match）。
- 它看得到 GYO 量不到的 present delay 與 GPU 時間，所以有用；宣告和 Module 的頁面寫明「macOS 上要看這些，用 `MTL_HUD_ENABLED=1`」。

## 6. 判定與測試

測試只保護機制：資料有接上、開關有作用、畫面有疊在上面。不測好不好看、不測字的位置。全部是 `cpu` 標籤（L1 會跑）。

| 代號 | 測什麼 | 標籤 |
|---|---|---|
| PO-T1 | 歷史：放進 0 不算；放滿 120 之後丟最舊的；平均、FPS、最長三個數字照歷史算 | cpu |
| PO-T2 | 接上：在一個帶 `world_time`＋`world_ui` 的 World 跑幾幀（手動推進 `RealTime`），UI 根存在、`order == kOverlayOrder`、`acceptsInput == false`；過了 100 ms 之後 binding 的數字等於 PO-T1 的算法 | cpu |
| PO-T3 | 執行中的開關：`visible` 從 true 改 false 的下一幀，UI 根在空的 canvas、沒有曲線的 pass、歷史照樣增加；再改回 true，下一幀字與曲線回來，曲線含關著時量的幀。`PerformanceOverlayOptions::visible = false` 時，World 一開始就是關的 | cpu |
| PO-T4 | 作者的行：`PerformanceOverlayLines` 的內容進到 List binding；超過 8 行只取前 8 行 | cpu |
| PO-T5 | 跨過換 World：來源 World 換掉之後，新的 World 接著同一段歷史 | cpu |
| PO-T6 | 曲線（P2）：純函式從歷史產生的 `Pass2D`，條數＝歷史的幀數、高度照 log2 的比例單調、三種顏色的分界 | cpu |
| PO-T7 | 啟動錯誤：帶著 Module 卻沒給字型、字型讀不到，`Product::Build` 回錯誤，錯誤碼分得出是哪一種（關著也要字型：執行中隨時會打開） | cpu |
| PO-T8 | Client 的開關：(a) 設定檔：沒有 `performanceOverlay` 的舊檔讀成 false，寫出再讀回值不變；(b) 設定頁的 `pvp.performance_overlay` 切換編輯中的值、`pvp.apply` 之後 `ClientSettings` 改變；(c) 接線：`ClientSettings::performanceOverlay` 改了之後，`PerformanceOverlayConfig::visible` 跟著改；(d) 暫停畫面的開關（第 9 節第 3 點選 B 時）同 (b) | cpu |

- `SDLGPUStatus::DeviceName()`：在既有的 `sdl_gpu` gpu 測試裡多一個檢查「有裝置時不是空字串」（gpu 標籤，Linux 的 L1 用 Lavapipe 跑）。
- 突變：`tests/common/performance_overlay/mutations.json`，只放和上面判定對應的（忽略 `visible`、關著時不量、不跳過 0、容量錯、`order` 不是最上層、`acceptsInput` 為 true、作者的行沒接上、曲線條數錯）。照 D184，這一批只跑這些。
- 不加防誤用的守衛（AGENTS §3）。

## 7. 範圍外

- 包 Metal HUD（5.4，建議不包；使用者要的話另開一批，先做一個 `setenv` 有沒有效的探測）。
- present delay、GPU 實際時間、每個 pass 的 GPU 時間：SDL 3.4 量不到（RC-RP5）。
- 按鍵（熱鍵）切換、啟動參數；拖曳、收合（Bevy 的 `DiagnosticsOverlay` 有）。
- 一般化的 diagnostics store（5.3 第一列）。
- 記憶體、draw call 數、實體數等其他 monitor（Godot 的 `Performance` 有）。
- 把 HUD 的數字寫進 log 或檔案（`--verbose` 已經有 slow frame）。
- 改 `--verbose` 的 heartbeat、slow frame，以及閃爍卡的偵測程式。
- 字和曲線的位置對齊到像素。
- Object_Connect 或其他產品接上這個 Module（之後要用時，列進 units、給字型就好）。

## 8. 批次、模型、檔位

這一批碰公開介面（新的 Engine Module 型別、`SDLGPUStatus` 多一個 getter），照 `agents/navigator.md` 算**上段**。

```
v8-arch-gyo2-performance-overlay
├─ P1  Opus／high｜量測＋文字＋執行中的開關＋Client 的設定頁與設定檔＋DeviceName（PO-T1〜T5、T7、T8）
├─ P2  Opus／high｜曲線的 2D pass（PO-T6）
├─ R   Fable／high｜純粹 Code Review（只給範圍：P1〜P2 的 git 範圍）
└─ L1  三平台綠，dev_log 與這一批同一個變更提交
```

| 代號 | 實作者 | 審查者 | 驗證者 | 理由 |
|---|---|---|---|---|
| P1 | Opus／high | Fable／high（R） | Opus／high | 上段（公開介面）；照既有的 `boot_logo`、`world_ui` 組起來，不是時序或協議，不用 xhigh |
| P2 | Opus／high | 同上 | 同上 | 同上 |

- 一個 PR，目標 `gyo2`。P1、P2 依序做（P2 讀 P1 的歷史）。
- 文件：本宣告、Module 的頁面 `docs/architecture/target/v2/performance-overlay.zh-Hant.md`（新）、`config/modules.csv` 一行、`sdl.zh-Hant.md` 的 `DeviceName` 一句、dev_log。
- 合併等使用者在主會話說「合併」。

## 9. 請使用者決定

1. **方向**：自己畫跨平台的 overlay（A），Metal HUD 不包（5.4）。比過的另外兩種：只包 Metal HUD（只有 macOS 有，Windows、Linux 沒有）；兩種並存（多一份 macOS 才有的 Objective-C，換來的東西不改程式也拿得到）。建議 A。
2. **曲線（P2）放不放在這一批**：放的話約多 150 行與一個 render World 的 stage；不放的話這一批只有字，最長幀間隔的數字看得到卡頓，但看不到「哪幾幀、隔多久一次」。建議放（使用者看到的 HUD 最有用的就是這條曲線）。
3. **遊戲中怎麼切換**（修訂 1 加的）：
   - A：只放主菜單的設定頁。遊戲中要切換得先離開遊戲。
   - B：設定頁＋遊戲中按 Esc 的暫停畫面也放同一個開關。多改 `pvp_game.json` 的 `pause` canvas 與暫停畫面的 action 處理，約 30 行。
   - 建議 B：使用者說「隨時」、而且是為了自己測試時發現問題，問題多半在遊戲中出現。

開關的資料形式（`settings.json` 可省略的鍵、版本號不變）、預設關、Module 名字與欄位，這些照第 4.5 節與 AGENTS 的規則由卡片判，不另外問。

## 10. 實作時的調整（2026-12-05，核准後）

都不改第 9 節的三個決定；照 AGENTS 由卡片判，記在這裡供合併前核准。最後五列是純粹 Code Review（Fable／high）之後改的，其中字型那一列改了公開的介面（選項的 `font` 從 content path 改成 asset id、字型的錯誤不再是啟動錯誤）。

| 宣告寫的 | 實作 | 理由 |
|---|---|---|
| 一個 Module 進兩種 World（4.1） | 三個單位：程式庫 `performance_overlay`（共用的型別）、`world_performance_overlay`（UI 的 World）、`performance_overlay_render`（畫圖的 World） | 照 `ui`／`world_ui`／`ui_render` 的形狀：一個 Module 的依賴只有一份，合在一起會逼 UI 的 World 也帶 `render`、`render_world`；畫圖端又不能依賴進 World 的 World 端（O-E3：進 World 的依賴要在同一個 World，第一次跑測試時撞到），所以共用的型別放程式庫。產品列兩個名字 |
| 幀間隔在 `Last` 讀（4.2） | 在 `Update` 讀（顯示也在那裡更新）；給 render 的資料在 `Last` 寫 | 量測與寫字同一個 System，數字和歷史同一幀；`Last` 只抄出去 |
| 三種顏色的分界（4.4、PO-T6） | 綠到紅的線性混合，比例＝幀間隔／最低 FPS 的幀間隔 | 照 Bevy shader 的實際寫法（`frame_time_graph.wesl` 的 `mix(green, red, dt / dt_max)`）；宣告寫的「中間是黃」是混合的中段 |
| 曲線在主目標右上角、固定實際像素，框接在下面（4.4） | 曲線畫在框裡（數字那行的下面），排進 UI 根所在 camera 的 `Overlay` phase、`ui_render` 的 pass 之後；view 是設計畫布的座標（World 端用 `FitDesignCanvas` 算好） | 字和曲線的位置一起縮，宣告擔心的「差幾個像素」不會發生。第一版自己在 `kSubmitStage` 前插 stage、畫到主目標；審查第 1 條指出它繞過 camera 的合成（target、viewport、與 `boot_logo` 的先後沒有人宣告），改走 `ui_render` 同一條路（`CameraPasses`） |
| 長條的寬度與高度（4.4） | 寬度固定（框寬／120，最新的在右邊），最短 1 個設計單位 | 歷史沒滿時長條從右邊長出來，不會變寬；比目標快的幀也看得到 |
| 啟動錯誤「錯誤碼分得出是哪一種」（PO-T7）；字型是 content path，`Configure` 讀檔 | 字型是 catalog 的 asset id，經 `world_asset` 載入（同作者的 UI 文件）；被拒絕（id 不在 catalog）或載入失敗時，`AssetLoadFailure` 寫進 `PerformanceOverlayFontFailure`，不顯示 root；沒有啟動錯誤、沒有 PO-E 碼 | 審查第 3 條：同一個字型檔不載兩次（Client 給的就是 UI 的字型）、不在 asset pipeline 外另讀檔、沒列它的 Product 也不讀檔；Bevy `FpsOverlayConfig::text_config` 也是 `Handle<Font>`。代價：字型的錯誤在執行中才知道。Handle 在 Module 手上，id 被拒絕時別人看不到（不進 `AssetView::Failures`），所以要一個公開的 Resource；Engine 的 Module 不寫 log。第一版（`Configure` 讀檔、`Finish` 回報 PO-E1～E3）撤掉 |
| 暫停畫面的開關「同 (b)」（PO-T8 (d)） | 按一下立刻生效並存檔（沒有「適用」） | 暫停畫面沒有「適用」鍵；存不了記 log，這次執行照樣切換 |
| 設定檔的路徑在設定頁自己的狀態 | 每個畫面的 Frame World 都有 `SettingsFile`（設定頁與暫停畫面共用） | 兩個地方都要存；不各自從 `ClientStart` 抄 |
| 歷史跨過 World 的替換（PO-2） | 歷史（`PerformanceOverlayHistory`）與開關（`PerformanceOverlayConfig`）都是 World 的 Resource，`WorldSetup::CarryOver` 帶到新的 World | 審查第 2 條：第一版把歷史放在 Product buffer、每個 World 存一個可寫的指標，寫入對 ECS 看不到；`CarryOver` 就是為這個需求存在的（遊戲的 `FrameNotes`、`WindowFit`）。開關也帶過去：作者在執行中關掉，換畫面後仍是關的（之前會回到選項的起始值） |
| root 用 `order` 認（PO-3） | root 帶 marker component `PerformanceOverlayRoot`；隱藏時 despawn root，顯示時重生（重生時立刻寫數字） | 審查第 5、9 條：作者與測試走訪 `UiRoot` 時用 marker 篩，不靠 `order` 的值；空的 `hidden` canvas、`written` 旗標都拿掉 |
| 曲線的比例、刷新間隔是常數 | `PerformanceOverlayConfig` 加 `refreshNanoseconds`（100 ms）、`targetFps`（60）、`minFps`（30），預設不變 | 審查第 4 條；照 Bevy `FpsOverlayConfig`（`refresh_interval`、`frame_time_graph_config { target_fps, min_fps }`，`bevy_dev_tools/src/fps_overlay.rs:110-160`）。位置、字級、顏色不開放：Bevy 的位置也是固定的（同檔 `:195-200`），有人點名再加 |
| `DeviceName()` 的測試檢查「不是空字串」（第 7 節） | `[gp-frames-device]` 只印出名稱，不檢查 | 審查第 13 條：SDL 說這個屬性驅動可以不給（`GPUDevice` 以 `nullptr` 為預設取），空字串是合法的值；檢查它等於把環境的性質當成契約 |
