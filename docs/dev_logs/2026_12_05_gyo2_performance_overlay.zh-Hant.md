# 2026-12-05 Engine 的效能 HUD（`v8-arch-gyo2-performance-overlay`）

Owner：「任務卡」效能 HUD Module（架構師開的卡）。分支 `claude/gyo2-performance-overlay`（PR 開向 `gyo2`）。作者 Opus 5.5／high。宣告：[performance-overlay-declaration.zh-Hant.md](../architecture/target/v2/performance-overlay-declaration.zh-Hant.md)（修訂 1，第 10 節是實作時的調整）；Module 頁：[performance-overlay.zh-Hant.md](../architecture/target/v2/performance-overlay.zh-Hant.md)。

## 前提（使用者的決定）

1. 「另外，你的這個右上角的性能測試很不錯，請做成一個Module，可以在客戶端的啟動中做一個開關。是否顯示，這個交給主會話，開一張任務卡。」（使用者看到的是 Metal Performance HUD，閃爍卡用 `MTL_HUD_ENABLED=1` 開的。）
2. 修訂 1：「我希望把，這個開關放在設定的資料框裡。可以隨時啟動和關閉。以便未來我自己做測試時發現問題。」
3. 動工前核准：「選 B，核准，開始」＝自己畫跨平台的 overlay、不包 Metal HUD（A）；曲線放在這一批；設定頁＋暫停畫面都有開關（B）。

## 做了什麼

- **三個單位**（照 `ui`／`world_ui`／`ui_render`）：
  - `performance_overlay`（程式庫）：`FrameIntervals`（最近 120 幀，0 不放，平均／最長／FPS）、`PerformanceOverlayOptions`、`PerformanceOverlayConfig`、`PerformanceOverlayLines`、`PerformanceOverlayGraph`、常數。
  - `world_performance_overlay`（UI 的 World）：每幀在 `Update` 放 `RealTime::delta`；歷史在 Product 的共用處，跨過 World 的替換。一個自己的 UI 根（程式裡建的 gyo.ui 文件、作者的字型、`order = INT32_MAX - 32`、不收輸入），每 100 ms 寫數字與作者的行；關著時切到空的 canvas、照樣量。`Last` 寫 `PerformanceOverlayGraph`。字型讀不到是 PO-E1～E3。
  - `performance_overlay_render`（畫圖的 World）：extract 抄 `PerformanceOverlayGraph`；`kSubmitStage` 前一個 stage 排一個 `Pass2D`，在 UI 根的 viewport、設計畫布的座標，log2 高度、綠到紅（Bevy 的 frame time graph）。
- **sdl_gpu**：`SDLGPUStatus::DeviceName()`（`SDL_PROP_GPU_DEVICE_NAME_STRING`）。
- **Object_PvP**：`ClientSettings::performanceOverlay`（`settings.json` 可省略的鍵，預設 false）；設定頁一列（「適用」生效並存檔）；暫停畫面一個按鈕（立刻生效並存檔）；每個畫面的 Frame World 一個 `FollowPerformanceOverlay`；`SettingsFile` 讓設定頁與暫停畫面共用存檔路徑；`client_main.cpp` 在設定打開時把 GPU 名稱與驅動、視窗像素與 present mode、錄製的 CPU 時間、GPU 看到做完的時刻寫進 `PerformanceOverlayLines`。

## 中途的發現

- 第一次跑 Engine 測試：`performance_overlay_render` 依賴進 World 的 `performance_overlay` → O-E3（進 World 的依賴要在同一個 World）。改成三個單位，共用的型別放程式庫（宣告第 10 節）。
- 測試的 content root 要有 `content.json`（WA-E1）：測試在建置目錄產生一個空 catalog 的 content root，複製測試字型。
- Client 測試第一次跑：同一個執行檔的 Match Product（沒有 World 列 HUD）在 `Configure` 回報 PO-E1、起不來。執行檔登記的單位每個都跑 `Configure`；改成 `Configure` 只記下字型的問題，列了它的 World 在 `Finish` 回報（`[po-unlisted]`）。
- Client 測試的 `Setup::Root()` 找「第一個 UI 根」；Frame World 多了 HUD 自己的根，改成跳過 `order == kOverlayOrder` 的根。

## 審查

（待補：純粹 Code Review，Fable／high）

## 檢驗（macOS x64，本機）

- `ctest -L "cpu|gpu"`：310/310 通過（cpu 293、gpu 17）；merge `gyo2`（#441、#442 之後的 `b7a101e21`）之後再跑一次，310/310 通過。
- 新測試：`performance_overlay.module` 9 案 126 斷言；Object_PvP 的設定頁 3 案與暫停畫面的開關 1 案（`[pvp-settings-overlay…]`、`[pvp-pause-overlay…]`）；`sdl_gpu.frames` 的 `[gp-frames-device]`（這台 Mac：`metal`、`AMD Radeon Pro 5500M`）。
- 第一次跑設定頁的測試：換畫面之後立刻檢查 `PerformanceOverlayConfig` 失敗。新的 World 的 `Prepare` 用選項的起始值，`FollowPerformanceOverlay` 在第一幀的 `PreUpdate` 才同步（HUD 的根在 `Update` 才產生，畫面上不會閃一幀）。測試改成跑一幀再檢查。
- 突變（D184：這一批的，全是新的）：`performance_overlay_mutations.json` 15/15 killed。第一次 11/15：
  - `po-history-size` wrong_failure、`po-order-not-top` survived：測試用 `kHistoryFrames`／`kOverlayOrder` 自己算預期值（常數被改，預期值跟著改）。改成字面的 120 與 `INT32_MAX - 32`。
  - `po-graph-height-linear` survived：測試只看兩端（最快、最慢）。加「兩端的幾何中點是一半高度」（log2 的特徵）。
  - `po-history-per-world` survived：突變寫錯（新 World 的根在 `UpdateOverlay` 之前就產生，條件永遠不成立）。改成在 `Prepare` 清空歷史。
