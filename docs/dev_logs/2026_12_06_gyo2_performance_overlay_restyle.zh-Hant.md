# 2026-12-06 效能 HUD 照 Metal HUD 重排樣式（`v8-arch-gyo2-performance-overlay-restyle`）

Owner：「任務卡」效能 HUD 照 Metal HUD 重排樣式（架構師開的卡）。分支 `claude/gyo2-perf-hud-restyle`（PR 開向 `gyo2`）。作者 Opus 5.5／high。宣告：[performance-overlay-restyle-declaration.zh-Hant.md](../architecture/target/v2/performance-overlay-restyle-declaration.zh-Hant.md)（第 10 節是核准後的修訂）；Module 頁：[performance-overlay.zh-Hant.md](../architecture/target/v2/performance-overlay.zh-Hant.md)。

## 前提（使用者的決定）

1. 「那個性能顯示的module，為何不直接抄那個，查閃爍任務卡的樣式。現在自己做一個，難看死了。」（「那個」＝Metal Performance HUD。）
2. 宣告核准：「核准」；記憶體：「B，放進來」。
3. 實作中：「首先，如果我們的os層支撐不了就加OS的功能。」「第二，這個HUD是一個Module別忘了。」

## 做了什麼

- **外觀搬到資料**：`world_performance_overlay/data/performance_overlay.ui.json` 是一份普通的 gyo.ui 文件，建置時由 CMake 讀進來產生 `.cpp`（`OverlayDocumentText.cpp.in`）。程式裡不再有顏色、位置、字級。選項多 `document`：作者給一份 `ui` asset 的 id，整份取代預設文件。
- **約定**（`PerformanceOverlay.hpp` 的常數；Module 頁第 2 節）：canvas `overlay`；binding `fps`、`frame`、`max`、`memory`、`*_level`（`good`／`warn`／`bad`）、`lines`（`label`、`value`）；元素 `graph`；顏色 `graph_good`、`graph_warn`、`graph_bad`、`graph_target`。文件沒宣告的 binding 不寫；沒有 `graph` 就不畫曲線；有 `graph` 卻少了顏色，`PerformanceOverlayFailure::missingColours` 說少了哪些、不畫曲線。
- **版面**：右上角，兩欄（標籤靠左、數值靠右），數值依分級上色（`text_color` 的 `select`）；長條依分級取三色，加一條目標線；作者的行用 `fixed_step_list`，每一行自己畫底，框跟著行數變高。
- **分級**：`FrameLevelOf`：`dt ≤ 1.05／targetFps` 好、`dt > 1／minFps` 差、其他普通。
- **曲線的位置**：`graph` 元素排好之後的矩形（`UiRuntime::EvaluateLayout` 的 `boundsPixels`），viewport 的像素；`PerformanceOverlayGraph` 拿掉 `view`，多 `targetSeconds`、`colours`。
- **記憶體**：OS 層新增 `OS::Process::ResidentMemoryBytes()`（macOS `task_info`、Linux `/proc/self/statm`、Windows `GetProcessMemoryInfo`）。Module 讀它寫 `memory`；遊戲不用做任何事。
- **改名與拿掉**：`PerformanceOverlayFontFailure` → `PerformanceOverlayFailure`（字型或文件）；`kMaxLines` 拿掉（幾行由文件的 `max_items` 決定）；`PerformanceOverlayLines` 改成 `PerformanceOverlayLine{label, value}`。
- **Object_PvP**：`OverlayLines` 改成標籤＋數值；GPU 名稱獨佔一行（數值空）。

## 中途的發現

- 新的曲線顏色測試第一次跑失敗：`GraphPass` 把文件的顏色直接轉成 0〜255，可是 gyo.ui 的顏色是線性的，`ui_render` 畫的時候先轉 sRGB（`UiRenderModule.cpp:136-142`）。同一個顏色名字，曲線會比字暗。改成和 `ui_render` 一樣先轉 sRGB；突變 `rs-graph-colour-linear` 守。
- `ShowOverlay` 裡「asset 載入成功就清掉 failure」那一行跑不到（失敗的 Handle 不會重新要，新的 World 在 `Prepare` 本來就重設），拿掉。
- 測試用的 `no_graph` 文件原本有曲線的顏色，「沒有曲線的文件不會被要求曲線的顏色」這條判定抓不到錯；改成沒有曲線的顏色。
- macOS 截圖（`build/evidence/gyo2-performance-overlay-restyle/06-restyle-macos-window-gpu-overlap.jpg`）：`GPU` 那一行的數值太長，蓋到標籤。照 Metal HUD 的裝置那一行，GPU 名稱獨佔一行。
- 截圖時使用者也在操作那個視窗（log 有設定頁的點擊，HUD 被切成オフ）。portable 模式，設定寫在 evidence 資料夾，沒有碰到使用者真正的 `settings.json`。

## 測試

- `gyo_performance_overlay_tests`：13 個案例全過（macOS x64，本機）。新增：預設文件的約定（RS-T1）、分級的邊界與 `*_level`（RS-T2）、作者的行全部交給文件（RS-T3）、作者的文件（RS-T4）、曲線的位置、顏色與目標線（RS-T5）、少了顏色與沒有曲線（RS-T6）、記憶體。
- `gyo_os_tests`（`*process*`）：9 個案例全過，含新的記憶體案例。
- `gyo_object_fps_pvp_client_tests`（`*overlay*,*settings*`）：9 個案例全過。
- 突變：`performance_overlay_mutations.json` 35 個（新增 15 個 `rs-*` 與 `rs-document-failure-untold`；改 `po-lines-dropped`、`po-font-failure-untold`）。整個檔案完整跑一次（macOS x64，本機）：**35／35 killed**。
