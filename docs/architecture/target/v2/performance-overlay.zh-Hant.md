# Engine 的效能 HUD（`engine/modules/performance_overlay`、`world_performance_overlay`、`performance_overlay_render`）

更新：2026-12-06（過長的行改用省略號，`v8-arch-gyo2-ui-text-overrun`）；2026-12-05（新頁，`v8-arch-gyo2-performance-overlay`；同日純粹 Code Review 之後改了字型、曲線的排法、跨 World 的保存，宣告第 10 節）。由來：[事前宣告](performance-overlay-declaration.zh-Hant.md)修訂 1（使用者 2026-12-05 動工前核准「選 B，核准，開始」）。**Design Invariants 的最終文字在合併前核准定**。

Owner：架構。程式：`engine/modules/performance_overlay/`（程式庫，`GYO::Engine::PerformanceOverlay`，target `GYO::PerformanceOverlay`：資料型別）、`engine/modules/world_performance_overlay/`（`GYO::Engine::WorldPerformanceOverlay`，target `GYO::WorldPerformanceOverlay`，登記單位 `WorldPerformanceOverlayModule`）、`engine/modules/performance_overlay_render/`（`GYO::Engine::PerformanceOverlayRender`，target `GYO::PerformanceOverlayRender`，登記單位 `PerformanceOverlayRenderModule`）。行為測試：`tests/common/performance_overlay/`（ctest `performance_overlay.module`）、Object_PvP 的設定頁與暫停畫面（`tests/object_fps_pvp/client/ClientTests.cpp`「client: settings: …」「the pause's switch …」）。

## 一個例子

使用者在 Windows 上玩 Object_PvP，覺得畫面一頓一頓的。遊戲中按 Esc，暫停畫面的「パフォーマンス表示: オフ」按一下變成オン：畫面右上角馬上出現一塊半透明的框，第一行 `58.9 FPS  17.0 ms  max 41.6 ms`，下面是最近 120 幀的長條（一條一幀，越高越慢，越慢越紅），再下面是 Client 加的幾行（GPU 名稱與驅動、視窗像素與 present mode、錄製的 CPU 時間、GPU 看到做完的時刻）。HUD 關著時也一直在量，所以打開的那一刻，前面兩秒的長條就在。設定存進 `settings.json`，下次啟動照舊；主菜單的「設定」也有同一個開關（按「適用」生效）。換一款用 GYO 做的解謎遊戲，作者只要把 `world_performance_overlay`、`performance_overlay_render` 列進 units、給一個字型 asset 的 id，就有同樣的框。

## 1. 位置與依賴

```text
GYO::Asset ◄── GYO::PerformanceOverlay（程式庫）
GYO::PerformanceOverlay、GYO::Ui、GYO::WorldUi、GYO::WorldTime、GYO::WorldAsset、GYO::Text、GYO::Asset ◄── GYO::WorldPerformanceOverlay
GYO::PerformanceOverlay、GYO::Render、GYO::RenderWorld、GYO::CameraRender、GYO::UiRender ◄── GYO::PerformanceOverlayRender
```

- 照 `ui`（程式庫）／`world_ui`／`ui_render` 的形狀：`performance_overlay` 是程式庫（`library_only=yes`），放兩端共用的型別（`FrameIntervals`、選項、`PerformanceOverlayConfig`、`PerformanceOverlayLines`、`PerformanceOverlayHistory`、`PerformanceOverlayFontFailure`、marker `PerformanceOverlayRoot`、`PerformanceOverlayGraph`、常數）。編排層規定「進 World 的依賴要在同一個 World」（O-E3），所以畫圖端不能依賴 World 端，只能依賴程式庫。
- `world_performance_overlay`、`performance_overlay_render` 是 `library_only=no`、`default=no`：Product 不列就不帶（同 `world_ui`、`ui_render`）。
- `world_performance_overlay` 進 UI 所在的 World（帶 `world_ui` 與 `world_time` 的 World；Client 的 Frame World）：量幀間隔、顯示字。
- `performance_overlay_render` 進畫圖的 World（帶 `render_world`、有 `extractFrom` 的 World，同 `ui_render`；Client 的 Render World）：在 extract schedule 把來源 World 的 `PerformanceOverlayGraph` 抄進自己的 `ExtractedPerformanceOverlayGraph`，再把曲線排進 camera 的 `Overlay` phase。
- 不碰 Kernel、`sdl_window`、`sdl_gpu`。GPU 的數字由遊戲層抄進 `PerformanceOverlayLines`（§1.3：Engine 不讀 Plugin）。
- `ui_render` 多公開一個排序用的名字 `QueueUiPassesSystem`（同 `camera_render` 的 `ComposeCameraPassesSystem`），曲線排在它之後。

## 2. 用法與後果

- **選項 `PerformanceOverlayOptions`**（產品選項，`world_performance_overlay` 的 `Configure` 讀）：`visible`（預設 true：列了 Module 的作者，預設就是想看到；照 Bevy `FpsOverlayConfig::enabled`）、`font`（`world_asset` 的 catalog 裡字型 asset 的 id；Engine 沒有內建字型；照 Bevy `FpsOverlayConfig::text_config` 的 `Handle<Font>`）。作者要先登記字型的 loader（`Text::FontLoader`），同作者自己的 UI。
- **執行中的設定 `PerformanceOverlayConfig`**（UI 的 World 的 Resource）：`visible`、`refreshNanoseconds`（數字多久寫一次，預設 100 ms）、`targetFps`（60）、`minFps`（30）；作者任何時候改，下一幀生效。World 被換掉時帶到新的 World（`CarryOver`）；新的 World 沒有帶來的值時，`visible` 從選項開始。照 Bevy `FpsOverlayConfig`（`enabled`、`refresh_interval`、`frame_time_graph_config`）。
- **作者的行 `PerformanceOverlayLines`**：作者寫什麼就顯示什麼（前 `kMaxLines` = 8 行）。Module 不解讀內容。比框寬的行（以及第一行的數字）照 `gyo.ui` 的 `text_overflow: ellipsis` 截到放得下、行尾加省略號（Module 的文件用 version 3；`v8-arch-gyo2-ui-text-overrun`，起因是 Windows 實機上 GPU 名稱過長、行尾被裁在字的中間）。
- **量測**：每幀在 frame schedule 的 `Update` 把 `RealTime::delta` 放進 `PerformanceOverlayHistory`（最近 `kHistoryFrames` = 120 幀）；0 不放（第一幀）。關著時也量。World 被換掉時帶到新的 World（`CarryOver`）。
- **數字**：從同一段歷史算平均幀間隔、FPS（＝每秒的奈秒數／平均）、最長的幀間隔；每 `refreshNanoseconds`（真實時間）寫一次 binding。root 出現時立刻寫一次。
- **字**：打開時，先向 `world_asset` 要字型；載入之後產生一個 UI 根，帶 marker `PerformanceOverlayRoot`，文件是 Module 在程式裡建的（不需要 catalog），`order = kOverlayOrder`（`INT32_MAX - 32`，照 Bevy 的 `FPS_OVERLAY_ZINDEX`）、`acceptsInput = false`（不吃滑鼠與鍵盤）。設計畫布 1280×720（Fit），框錨在右上角。關掉時移除這個根，再打開時重新產生。作者走訪 `UiRoot` 時，用 marker 認出它。
- **曲線**：`world_performance_overlay` 在 `Last` 寫 `PerformanceOverlayGraph`（UI 根的 camera、設計畫布在 camera viewport 上的 view（照 ui 的 `FitDesignCanvas`）、曲線的位置、比例、歷史）。`performance_overlay_render` 在 `ui_render` 的 `QueueUiPasses` 之後、`camera_render` 的 `ComposeCameraPasses` 之前，把一個 `Pass2D` 排進那台 camera 的 `Overlay` phase：camera 的 viewport 與 target，view 是設計畫布的座標，所以曲線和框的位置一起縮放。半透明黑底，一條長條一幀（最新的在右邊），高度在 `1／(targetFps × 1.2)` 到 `1／minFps` 秒之間取 log2 比例，顏色從綠到紅照 `幀間隔／(1／minFps)` 線性混合（Bevy `frame_time_graph.wesl` 的 `mix(green, red, dt / dt_max)`）。最短也畫 `kLeastBarHeight`（1 個設計單位），看得到每一幀。全部一個 draw（白色貼圖）。
- **字型出問題**：id 不在 catalog（請求被拒絕）或載入失敗時，`PerformanceOverlayFontFailure::failure` 是那個 `AssetLoadFailure`（Handle 在 Module 手上，別人看不到被拒絕的請求），不產生根、不畫曲線，照樣量。字型載入了、text Module 卻加不進去時，是根的失敗（`FontUnusable`，同 `world_ui`）。沒有啟動錯誤：字型是 asset，執行中才載入。

## 3. Design Invariants

- **PO-1 預設與作者的選擇。** 不列就不存在；列了預設顯示，作者用選項或執行中的 Resource 關掉；作者在執行中的選擇帶過 World 的替換。沒有強制顯示或禁止顯示的守衛。
- **PO-2 一直在量。** 關著也量；歷史跨過 World 的替換。打開時看得到打開之前的幀。
- **PO-3 疊在最上層、不搶輸入。** 字的根在同一台相機上 `order` 最大的一級（留 32 給作者），不收輸入；曲線在那台 camera 的 `Overlay` phase、UI 的 pass 之後。作者放在 `kOverlayOrder` 之上的根，字會蓋過 HUD 的字，曲線仍在最上面（曲線不是 UI 元素）。
- **PO-4 只說數字，不判斷。** Module 不判斷「卡不卡」，不記 log，不改幀的節奏。
- **PO-5 字型出問題要說出來。** 字型被拒絕或載入失敗時，`PerformanceOverlayFontFailure` 說是哪個 id、為什麼，不換別的字型。

守衛：`performance_overlay.module`（`tests/common/performance_overlay/PerformanceOverlayTests.cpp`，標籤 `[po-…]`）、Object_PvP 的設定頁與暫停畫面（`[pvp-settings-overlay…]`、`[pvp-pause-overlay…]`）。突變：`tests/common/performance_overlay/performance_overlay_mutations.json`。

## 4. Object_PvP 的接法

- Frame World 列 `world_performance_overlay`，Render World 列 `performance_overlay_render`；產品選項 `PerformanceOverlayFor(settings)`：`visible` 照玩家的設定，字型是 UI 的字型 asset `object_fps_pvp.font.ui`（`kUiFont`，和 UI 共用同一份）。
- **設定**：`ClientSettings::performanceOverlay`（預設 false），`settings.json` 的可省略鍵 `"performanceOverlay"`（沒有＝false；版本號不變）。
- **兩個開關**：主菜單的「設定」頁（action `pvp.performance_overlay`：改選的值，按「適用」生效並存檔，同 VSync）；遊戲中按 Esc 的暫停畫面（action `pvp.pause_performance_overlay`：按一下立刻生效並存檔；存不了記 log，這次執行照樣切換）。兩處都用 `SaveSettingsFile`（沒有路徑時不存）。
- **接線**：每個畫面的 Frame World 一個 `PreUpdate` 的 System（`FollowPerformanceOverlay`），`ClientSettings::performanceOverlay` 和 `PerformanceOverlayConfig::visible` 不同時寫過去（玩家的設定是唯一的來源；`PerformanceOverlayConfig` 本身也帶過畫面的切換）。
- **GPU 的行**（`client_main.cpp`，只在設定打開時）：Frame World 的 `ExchangeIn` 讀 `SDLGPUStatus`，寫 GPU 名稱與驅動（`DeviceName()`、`DriverName()`）、視窗像素與 present mode、上一幀各 pass 錄製的 CPU 時間加總、`LastFrameSeenDone()` 的 `within`（寫成「GPU seen done <=」：是 device 看到做完的上限，不是 GPU 的時間）。

## 5. 範圍的界限

- 量不到：present delay、GPU 實際花的時間（SDL 3.4 沒有 timestamp query）。macOS 上要看這些，用 Metal HUD（`MTL_HUD_ENABLED=1`），GYO 不包它（照 Bevy `fps_overlay.rs:46-52`）。
- 不做（有人點名再加）：熱鍵、啟動參數、拖曳與收合、一般化的 diagnostics store、記憶體與 draw call 等其他 monitor、把數字寫進 log。
- 位置（右上角）、字級、顏色不開放給作者（Bevy 的位置也是固定的，`fps_overlay.rs:195-200`）；產品自己的 HUD 擋到時，有人點名再加。
- 曲線只畫在 UI 根所在的那台 camera；兩個 World 都帶 `world_performance_overlay` 時，各量各的。
- 字和曲線都照設計畫布縮放；視窗很小時字也很小，不另外處理。

## 6. Replacement Criteria

- 出現第二個讀幀間隔的人（log、別的 overlay）：把量測拆成自己的 Module（一般化的 diagnostics store），這個 Module 只讀。
- 有產品要 GPU 的實際時間：等 SDL 有 timestamp query，或改由 `sdl_gpu` 自己寫進量測的 store。
