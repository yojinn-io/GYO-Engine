# Engine 的效能 HUD（`engine/modules/performance_overlay`、`world_performance_overlay`、`performance_overlay_render`）

更新：2026-12-28（Object_PvP 的開關從設定頁改到開發者控制台，`v8-product-pvp-performance-console`）；2026-12-23（預設文件改用 `expand`，框貼著視區真正的右上角，`v8-arch-gyo2-ui-expand`）；2026-12-07（過長的行改用省略號，`v8-arch-gyo2-ui-text-overrun`）；2026-12-06（`v8-arch-gyo2-performance-overlay-restyle`：外觀搬到一份 gyo.ui 文件、版面照 Metal HUD、依好壞上色、記憶體；重排的宣告（冷庫 `docs/architecture/target/v2/performance-overlay-restyle-declaration.zh-Hant.md`），使用者 2026-12-05 核准、記憶體選 B）。前一版：2026-12-05（新頁，`v8-arch-gyo2-performance-overlay`；事前宣告（冷庫 `docs/architecture/target/v2/performance-overlay-declaration.zh-Hant.md`）修訂 1，使用者核准「選 B，核准，開始」）。**Design Invariants 的最終文字在合併前核准定**。

Owner：架構。程式：`engine/modules/performance_overlay/`（程式庫，`GYO::Engine::PerformanceOverlay`，target `GYO::PerformanceOverlay`：資料型別與約定）、`engine/modules/world_performance_overlay/`（`GYO::Engine::WorldPerformanceOverlay`，target `GYO::WorldPerformanceOverlay`，登記單位 `WorldPerformanceOverlayModule`；預設文件 `data/performance_overlay.ui.json`）、`engine/modules/performance_overlay_render/`（`GYO::Engine::PerformanceOverlayRender`，target `GYO::PerformanceOverlayRender`，登記單位 `PerformanceOverlayRenderModule`）。行為測試：`tests/common/performance_overlay/`（ctest `performance_overlay.module`；作者文件在 `content/`）、`tests/common/os/ProcessTests.cpp`（記憶體）、Object_PvP 的控制台與設定（`tests/object_fps_pvp/client/ClientTests.cpp`「client: the developer console: show_performance …」「client: settings: the performance overlay …」）。

## 一個例子

使用者在 Windows 上玩 Object_PvP，覺得畫面一頓一頓的。先在「設定」→「操作」打開「開発者モード」、按「適用」；遊戲中按 1 左邊的鍵開控制台，打 `show_performance 1` 按 Enter：畫面右上角馬上出現一塊黑色的框，照 Metal HUD 排成兩欄：`FPS 58.9`、`Frame 17.0 ms`、`Max 41.6 ms`、`Memory 234.4 MiB`，標籤靠左、數值靠右；正常的數值是白字，比目標慢的是橘字，比最低幀率還慢的是紅字。下面是最近 120 幀的長條（一條一幀，越高越慢；好的是藍色、普通橘色、差的紅色），中間一條白線是目標（1／60 秒）。再下面是 Client 加的幾行（GPU 名稱與驅動、視窗像素與 present mode、錄製的 CPU 時間、GPU 看到做完的時刻），框跟著行數變高。HUD 關著時也一直在量，所以打開的那一刻，前面兩秒的長條就在。設定存進 `settings.json`，下次啟動照舊；`show_performance 0` 關掉。

換一款用 GYO 做的解謎遊戲：作者只要把 `world_performance_overlay`、`performance_overlay_render` 列進 units、給一個字型 asset 的 id，就有同樣的框。作者想把框擺到左下角、只留 FPS 和曲線：從預設文件複製一份 gyo.ui 文件，刪掉不要的元素、移動 `graph`，放進自己的 catalog，選項 `document` 給它的 id。

## 1. 位置與依賴

```text
GYO::Asset、GYO::Math ◄── GYO::PerformanceOverlay（程式庫）
GYO::PerformanceOverlay、GYO::Ui、GYO::WorldUi、GYO::WorldTime、GYO::WorldAsset、GYO::Text、GYO::Asset、GYO::OS ◄── GYO::WorldPerformanceOverlay
GYO::PerformanceOverlay、GYO::Render、GYO::RenderWorld、GYO::CameraRender、GYO::UiRender ◄── GYO::PerformanceOverlayRender
```

- 照 `ui`（程式庫）／`world_ui`／`ui_render` 的形狀：`performance_overlay` 是程式庫（`library_only=yes`），放兩端共用的型別（`FrameIntervals`、選項、`PerformanceOverlayConfig`、`PerformanceOverlayLine(s)`、`PerformanceOverlayHistory`、`PerformanceOverlayFailure`、marker `PerformanceOverlayRoot`、`PerformanceOverlayGraph`、`GraphColours`、分級 `FrameLevel`、約定的名字）。編排層規定「進 World 的依賴要在同一個 World」（O-E3），所以畫圖端不能依賴 World 端，只能依賴程式庫。
- `world_performance_overlay`、`performance_overlay_render` 是 `library_only=no`、`default=no`：Product 不列就不帶（同 `world_ui`、`ui_render`）。
- `world_performance_overlay` 進 UI 所在的 World（帶 `world_ui` 與 `world_time` 的 World；Client 的 Frame World）：量幀間隔、讀記憶體、寫文件的 binding、找出曲線的位置。
- `performance_overlay_render` 進畫圖的 World（帶 `render_world`、有 `extractFrom` 的 World，同 `ui_render`；Client 的 Render World）：在 extract schedule 把來源 World 的 `PerformanceOverlayGraph` 抄進自己的 `ExtractedPerformanceOverlayGraph`，再把曲線排進 camera 的 `Overlay` phase。
- 記憶體從 OS 層讀（`OS::Process::ResidentMemoryBytes()`，[OS 層](../../os.md)）。照 Bevy `system_information_diagnostics_plugin.rs:149-163`（sysinfo 的 `Process::memory()`）。
- 不碰 Kernel、`sdl_window`、`sdl_gpu`。GPU 的數字由遊戲層抄進 `PerformanceOverlayLines`（§1.3：Engine 不讀 Plugin）。
- `ui_render` 多公開一個排序用的名字 `QueueUiPassesSystem`（同 `camera_render` 的 `ComposeCameraPassesSystem`），曲線排在它之後。

## 2. 用法與後果

- **選項 `PerformanceOverlayOptions`**（產品選項，`world_performance_overlay` 的 `Configure` 讀）：
  - `visible`（預設 true：列了 Module 的作者，預設就是想看到；照 Bevy `FpsOverlayConfig::enabled`）。
  - `font`：預設文件用的字型，`world_asset` 的 catalog 裡字型 asset 的 id（Engine 沒有內建字型；照 Bevy `FpsOverlayConfig::text_config` 的 `Handle<Font>`）。12-17 起 Engine 有 `default_fonts`（[default-fonts.zh-Hant.md](default-fonts.zh-Hant.md)），overlay 的選項這批不改，見〈後續小事〉。作者要先登記字型的 loader（`Text::FontLoader`），同作者自己的 UI。
  - `document`：作者自己的 gyo.ui 文件（catalog 裡 `ui` asset 的 id），整份取代預設文件。空：預設文件。給了的話，字型由文件自己的 `fonts` 宣告、`world_ui` 載入，`font` 不讀；作者要先登記 `Ui::UiDocumentLoader`。
- **執行中的設定 `PerformanceOverlayConfig`**（UI 的 World 的 Resource）：`visible`、`refreshNanoseconds`（數字多久寫一次，預設 100 ms）、`targetFps`（60）、`minFps`（30）；作者任何時候改，下一幀生效。World 被換掉時帶到新的 World（`CarryOver`）；新的 World 沒有帶來的值時，`visible` 從選項開始。照 Bevy `FpsOverlayConfig`（`enabled`、`refresh_interval`、`frame_time_graph_config`）。
- **作者的行 `PerformanceOverlayLines`**：`PerformanceOverlayLine{label, value}` 的清單，全部交給文件（顯示幾行由文件的 `max_items` 決定）。`value` 空：標籤佔整行。Module 不解讀內容。預設文件（version 7，`scale_mode` 是 `expand`：框在相機視區真正的右上角，離頂、離右各 8 單位，視區不是 16:9 時也是；`v8-arch-gyo2-ui-expand`）的 `line_label`、`line_value` 都是 `text_overflow: ellipsis`：比框寬時截到放得下、行尾加省略號（`v8-arch-gyo2-ui-text-overrun`，起因是 Windows 實機上 GPU 名稱過長、被裁在字的中間）。兩者各自量整行的框寬，所以 `label` 與 `value` 都長時仍會重疊（同一行的兩個元素互不知道對方的寬）。
- **量測**：每幀在 frame schedule 的 `Update` 把 `RealTime::delta` 放進 `PerformanceOverlayHistory`（最近 `kHistoryFrames` = 120 幀）；0 不放（第一幀）。關著時也量。World 被換掉時帶到新的 World（`CarryOver`）。
- **數字**：從同一段歷史算平均幀間隔、FPS（＝每秒的奈秒數／平均）、最長的幀間隔；記憶體是 OS 層給的行程實體記憶體（`MiB`，讀不到寫 `n/a`，OS 層的 `OSError` 放進 `PerformanceOverlayFailure::memory`，下次讀到就清掉，其他照樣顯示、不中斷；是 resident／working set，不是 macOS 活動監視器顯示的 footprint，數字會不同）。寫數字的 System 自己向 OS 層要記憶體，格式化的函數不碰 OS。每 `refreshNanoseconds`（真實時間）寫一次 binding；root 出現時立刻寫一次。數字的格式（小數一位）、單位（`ms`、`MiB`）、還沒量到時的 `--` 由 Module 決定。
- **好、普通、差**（`FrameLevelOf`）：一個幀間隔 `dt` 秒，`dt ≤ kTargetSlack／targetFps`（`kTargetSlack` = 1.05，吸收 VSync 的抖動與 59.94 Hz 的螢幕）是好，`dt > 1／minFps` 是差，其他是普通。平均用平均幀間隔判（FPS 由平均算出，所以 FPS 的顏色也看 `frame_level`），最長用最長的判。三級是對 Bevy（綠到紅連續混色，`frame_time_graph.wesl:13-20`）與 Godot（綠黃紅三點漸層，門檻固定 0〜30 ms，`node_3d_editor_viewport.cpp:3779-3800`）的**偏離**：連續的顏色看不出哪一幀有問題（#445 的問題 3），三級照 Metal HUD「正常就不顯眼」；顏色放在資料裡，取自 Godot 的 theme 與 Bevy 那條 `TODO use customizable gradient`。
- **字**：打開時，先向 `world_asset` 要字型（預設文件）或文件（作者的）；載入之後產生一個 UI 根，帶 marker `PerformanceOverlayRoot`，canvas `overlay`，`order = kOverlayOrder`（`INT32_MAX - 32`，照 Bevy 的 `FPS_OVERLAY_ZINDEX`）、`acceptsInput = false`（不吃滑鼠與鍵盤）。關掉時移除這個根，再打開時重新產生。作者走訪 `UiRoot` 時，用 marker 認出它。
- **曲線**：`world_performance_overlay` 在 `Last` 寫 `PerformanceOverlayGraph`：UI 根的 camera、`world_ui` 生成元素實體用的那份文件（`UiRootState::spawnedDocument`，作者的文件重新載入時跟著換）裡 `graph` 元素排好之後的矩形（它的元素實體的 `UiComputedNode::boundsPixels`，`world_ui` 這一幀排的，camera viewport 的像素；2026-12-11 `v8-arch-gyo2-ui-node-entities` 改讀元素實體）、比例、目標、四種顏色、歷史。`performance_overlay_render` 在 `ui_render` 的 `QueueUiPasses` 之後、`camera_render` 的 `ComposeCameraPasses` 之前，把一個 `Pass2D` 排進那台 camera 的 `Overlay` phase（view 是 viewport 的像素）：一條長條一幀（最新的在右邊），高度在 `1／(targetFps × 1.2)` 到 `1／minFps` 秒之間取 log2 比例（Bevy `frame_time_graph.wesl`），顏色照分級取文件的 `graph_good`／`graph_warn`／`graph_bad`；最後一條橫線畫在 `1／targetFps` 的高度，顏色 `graph_target`（Metal HUD 的目標線）。最短也畫 `kLeastBarHeight`（1 像素），看得到每一幀；目標線 `kTargetLineThickness`（1 像素）。全部一個 draw（白色貼圖）。文件的顏色是線性的，用 `ui_render` 的 `ToColor8` 轉成 sRGB 再畫，所以同一個顏色名字，曲線和字一樣亮。長條與目標線的幾何由 Module 決定。曲線不受 `graph` 所在容器的裁切（它不是 UI 元素）。
- **asset 出問題**：字型或文件的 id 不在 catalog（請求被拒絕）或載入失敗時，`PerformanceOverlayFailure::asset` 是那個 `AssetLoadFailure`（Handle 在 Module 手上，別人看不到被拒絕的請求），不產生根、不畫曲線，照樣量；之後載入了（檔案改好重新載入），根出現時清掉。字型載入了、text Module 卻加不進去時，是根的失敗（`FontUnusable`，同 `world_ui`）。沒有啟動錯誤：都是 asset，執行中才載入。

**Module 和文件之間的約定**（資料契約；名字是 `PerformanceOverlay.hpp` 的常數）：

| 約定 | 內容 | 文件沒有時 |
|---|---|---|
| canvas | `overlay`（`kCanvas`） | 根的 failure（`world_ui` 報） |
| binding（Module 寫） | `fps`、`frame`、`max`、`memory`（string）；`frame_level`、`max_level`（enum：`good`／`warn`／`bad`）；`lines`（list，欄位 `label`、`value`） | 全部都寫，文件讀它宣告的那些（`world_ui` 只查文件引用的 binding）。`lines` 的每一項只放文件替它宣告的欄位（`world_ui` 要項目的欄位和宣告完全一樣）。型別與 enum 的值必須照這一欄；不符時，`world_ui` 略過讀它的元素（`UiRootState::skipped`） |
| 曲線的位置 | id 為 `graph` 的元素（`kGraphElement`，不在清單的 template 裡） | 不畫曲線，也不要求曲線的顏色 |
| 曲線的顏色 | `colors` 裡的 `graph_good`、`graph_warn`、`graph_bad`、`graph_target`（`kGraphColours`） | 有 `graph` 卻少了顏色：根排好版之後，`PerformanceOverlayFailure::missingColours` 列出少了哪些，不畫曲線（不拿寫死的顏色頂替），其他照樣顯示；關掉時清空 |

數值上色用 gyo.ui 的 `text_color` 的 `select`（依 `*_level` 選顏色）。預設文件的面板跟著行數變高：每一行（包括 `lines` 的每一項）自己畫一條同色的底。預設文件在建置時嵌進程式（CMake 讀檔產生 `.cpp`），不需要 catalog。

## 3. Design Invariants

- **PO-1 預設與作者的選擇。** 不列就不存在；列了預設顯示，作者用選項或執行中的 Resource 關掉；作者在執行中的選擇帶過 World 的替換。沒有強制顯示或禁止顯示的守衛。
- **PO-2 一直在量。** 關著也量；歷史跨過 World 的替換。打開時看得到打開之前的幀。
- **PO-3 疊在最上層、不搶輸入。** 字的根在同一台相機上 `order` 最大的一級（留 32 給作者），不收輸入；曲線在那台 camera 的 `Overlay` phase、UI 的 pass 之後。作者放在 `kOverlayOrder` 之上的根，字會蓋過 HUD 的字，曲線仍在最上面（曲線不是 UI 元素）。
- **PO-4 只說數字與分級，不判斷。** Module 把數字照作者的門檻分成好、普通、差交給文件；不判斷「卡不卡」，不記 log，不改幀的節奏。
- **PO-5 asset 出問題要說出來。** 字型或文件被拒絕或載入失敗時，`PerformanceOverlayFailure` 說是哪個 id、為什麼，不換別的字型或文件；文件少了曲線的顏色時，說少了哪些；OS 層讀不到記憶體時，帶出它的 `OSError`。只說發生了什麼，怎麼處理由作者決定。
- **PO-6 外觀是資料。** 版面、顏色、字級、位置、標籤的文字都在 gyo.ui 文件裡，作者可以整份換掉；Module 只認第 2 節的約定。數字的格式與單位、長條與目標線的幾何由 Module 決定（同 Bevy `fps_overlay.rs:266`、Godot `node_3d_editor_viewport.cpp:3781`）。（2026-12-06 使用者核准這個寫法，HANDOFF `v8-arch-gyo2-perf-hud-restyle-q3-q5`；另一個寫法見第 6 節第 4 點。）

守衛：`performance_overlay.module`（`tests/common/performance_overlay/PerformanceOverlayTests.cpp`，標籤 `[po-…]`、`[rs-…]`）、Object_PvP 的控制台與設定（`[pvp-overlay-…]`、`[pvp-settings-overlay…]`、`[pvp-settings-no-overlay-row]`）。突變：`tests/common/performance_overlay/performance_overlay_mutations.json`（已於 #674 刪除）。

## 4. Object_PvP 的接法

- Frame World 列 `world_performance_overlay`，Render World 列 `performance_overlay_render`；產品選項 `PerformanceOverlayFor(settings)`：`visible` 照玩家的設定，字型是 UI 的字型 asset `object_fps_pvp.font.ui`（`kUiFont`，和 UI 共用同一份），用預設文件（不給 `document`）。
- **設定**：`ClientSettings::performanceOverlay`（預設 false），`settings.json` 的可省略鍵 `"performanceOverlay"`（沒有＝false；版本號不變）。
- **一個開關**：開發者控制台的 `show_performance 0/1`（`src/client/Console.cpp`），打了立刻生效並存檔（`SaveSettingsFile`，沒有路徑時不存）。`ConsoleAccess::Always`：它只顯示機器的數字，不看對局允不允許。控制台只在遊戲中（單人、多人）打得開；主選單與大廳沒有控制台，照存下的值顯示。
- **和開發者模式無關**：值是 1 就顯示，模式開著或關著都一樣；模式只決定控制台打不打得開。所以模式關著時要關掉它，得先開模式、進控制台打 `show_performance 0`。
- **量準確的數字**：開開發者模式 → 控制台打 `show_performance 1` → 關掉開發者模式 → 重開遊戲。數字還在，而且不含 GPU 驗證層（前提是沒有設環境變數 `GYO_GPU_VALIDATION`）。開發者模式開著啟動時會要求驗證層（`client_main.cpp`），機器有裝的話，數字含它的成本〔讀，沒有量過多少〕。
- **接線**：每個畫面的 Frame World 一個 `PreUpdate` 的 System（`FollowPerformanceOverlay`），`ClientSettings::performanceOverlay` 和 `PerformanceOverlayConfig::visible` 不同時寫過去（玩家的設定是唯一的來源；`PerformanceOverlayConfig` 本身也帶過畫面的切換）。
- **GPU 的行**（`client_main.cpp` 的 `OverlayLines`，只在設定打開時）：Frame World 的 `ExchangeIn` 讀 `SDLGPUStatus`，寫成「標籤＋數值」：GPU 名稱（`DeviceName()`；名稱太長，獨佔一行、數值空，照 Metal HUD 的裝置那一行）與 `Driver`／驅動（`DriverName()`，另起一行，照 Godot 系統資訊把驅動和顯卡名稱分開；名稱比一行長時尾巴會被裁掉，驅動照樣看得到；這兩行由 client 程式庫的 `GpuLines` 組）、`Window`／視窗像素與 present mode、`Record`／上一幀各 pass 錄製的 CPU 時間加總、`GPU done <=`／`LastFrameSeenDone()` 的 `within`（是 device 看到做完的上限，不是 GPU 的時間）。

## 5. 範圍的界限

- 量不到：present delay、GPU 實際花的時間（SDL 3.4 沒有 timestamp query）、Direct／Composited、Game Mode。macOS 上要看這些，用 Metal HUD（`MTL_HUD_ENABLED=1`），GYO 不包它（照 Bevy `fps_overlay.rs:46-52`）。
- 不做（有人點名再加）：熱鍵、啟動參數、拖曳與收合、一般化的 diagnostics store、draw call 等其他 monitor、把數字寫進 log。
- 預設文件沒有圓角、格線、外框（gyo.ui 的 `panel` 只有一種填色）；曲線是長條，不是折線。
- 曲線不是 UI 元素：位置跟著文件，層級仍是 `Overlay` phase（要改時見 `feature-lines.zh-Hant.md` 的「PO-3 曲線的層級」）。
- 曲線只畫在 UI 根所在的那台 camera；兩個 World 都帶 `world_performance_overlay` 時，各量各的。
- 字和曲線都照文件的設計畫布縮放；視窗很小時字也很小，不另外處理。

## 6. Replacement Criteria

- 出現第二個讀幀間隔或記憶體的人（log、別的 overlay）：把量測拆成自己的 Module（一般化的 diagnostics store），這個 Module 只讀。
- 有產品要 GPU 的實際時間：等 SDL 有 timestamp query，或改由 `sdl_gpu` 自己寫進量測的 store。
- 有作者要讓 UI 疊在曲線上面，或要曲線受容器裁切：曲線改成 gyo.ui 的元素型別（要改 `ui` 的格式）；那時 `PublishOverlayGraph` 每幀多排一次版面的成本也一起拿掉。
- 有作者要改數字的格式（小數位、單位、在地化）：數字改成 number binding（gyo.ui 的 `format` 與 `compose`），格式交給文件；「還沒量到」要另外用一個 binding 表示。
