<!-- batch: 2026_12_06_gyo2_performance_overlay_restyle -->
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
- 突變：`performance_overlay_mutations.json`。審查前 35 個，完整跑一次 35／35 killed。審查後 38 個（拿掉 `rs-undeclared-written`；加 `rs-line-fields-undeclared`、`rs-author-font-asked`、`rs-graph-target-fixed`、`rs-missing-colour-kept`；`find` 跟著程式改），完整跑一次（macOS x64，本機）：**38／38 killed**。
- 審查後重跑：`gyo_performance_overlay_tests` 13 個案例、`gyo_os_tests`（`*process*`）9 個、Client（`*overlay*,*settings*`）9 個，全過。
- L1 第 1 次（run 47539619694，`c41aaf269`）：macos-arm64 通過；windows-x64 在 configure 失敗（`tests/common/os/CMakeLists.txt` 的連結期待：`gyo_os` 多了 `psapi`）；linux-x64 測試全過，但編譯警告比對多 1 個（`PerformanceOverlayTests.cpp:149` 的 `-Wmissing-field-initializers`，`document` 沒寫）。
  - 處置：拿掉 `psapi` 的連結，不改期待。Windows 7 起 `psapi.h` 把 `GetProcessMemoryInfo` 換成 kernel32 的 `K32GetProcessMemoryInfo`（`PSAPI_VERSION` 2），不需要多連一個系統函式庫；測試的指定初始化補上 `.document = {}`。
- L1 第 2 次（run 47544763919，`da2bdd56f`）：linux-x64、macos-arm64、windows-x64 全部通過，CI gate 通過。

### 讀記憶體失敗帶出來（2026-12-06）

- 使用者決定（主會話轉來，HANDOFF `v8-arch-gyo2-perf-hud-restyle-q3-q5`）：`PerformanceOverlayFailure` 帶出 OS 層的 `OSError`，畫面照樣 `n/a`。使用者在卡片問「要不要中斷」，我建議不中斷：錯誤只說發生了什麼；Bevy 的 `system_information_diagnostics_plugin.rs` 也不中斷（行程記憶體讀不到 `:163` 用 0，系統資訊 `:256-284` 寫 `"not available"`，平台不支援 `:313` 警告一次）。
- 先寫測試：`[rs-memory-ok]`（讀到時沒有失敗）、`[rs-memory-cleared]`（之前的失敗在讀到後清掉）。改程式前編譯失敗（`PerformanceOverlayFailure` 沒有 `memory`）。新測試第一次寫成 2 幀（50 ms）沒到更新間隔（100 ms），改成 5 幀；判定沒改。
- 改：`ReadMemory` 讀 OS 層並寫 failure，`ShowOverlay` 與 `WriteOverlayNumbers` 都經過它。`performance_overlay` 公開連結 `GYO::OS`。
- 結果：`gyo_performance_overlay_tests` 14 個案例全過；Client（`*overlay*,*settings*`）9 個全過。
- 突變（D184，只跑相關的）：新增 `rs-memory-failure-kept`、`rs-memory-failure-on-read`，加上 `find` 在改動範圍的 `rs-memory-unread`：3／3 killed。錯誤那一邊（OS 讀不到）在測試的三個平台都不會發生，不加替代 OS 的測試接口，所以沒有突變守它（寫在突變檔的說明）。
- L1 第 3 次（run 47602051125，`d0993ea95`）：linux-x64、macos-arm64、windows-x64 全部通過，CI gate 通過。
- Windows 截圖用的封裝（使用者選 B）：package-trial run 47606404732（`d0993ea95`，workflow_dispatch）全部成功；artifact `gyo-package-object_fps_pvp-windows-x64`（約 40 MB，2026-12-20 到期）。截圖由主會話併進 Windows 檢查單交給使用者。

### Windows 實機：GPU 名稱太長時驅動被裁掉（2026-12-06）

- 使用者在 Windows 實機（演示分支 `claude/gyo2-demo-1207`，package trial run 47634368645）：「沒有問題，而是 frame 很穩定。」「只有一個問題就是如果GPU 名字太長，那個（顯示模式）會被截掉。」memory 有沒有顯示 MiB 數字，使用者沒說，未確認。
- 重現：Module 測試放一行 `NVIDIA GeForce RTX 4070 Laptop GPU (direct3d12)`，`UiRootState::drawList` 裡 80 個字有 10 個超出那一行的框（正好是 `(direct3d12)`）。原因：名稱與驅動組成同一行（`client_main.cpp`），預設文件一行文字區 228，gyo.ui 沒有換行、縮小或省略號，超出就裁（`UiRuntime.cpp:508,528`）。
- 比較過的修法：A 驅動另起一行（Godot `editor/editor_node.cpp:6243-6264` 也把驅動和顯卡名稱分開）；B 驅動放前面；C gyo.ui 加文字溢出處理（Godot `servers/text/text_server.h:124-138`；Unity TextMeshPro、Unreal UMG 也有，本機沒有源碼，未對照；MangoHud、RTSS 沒查）；D 加寬（只移門檻）。推薦 A 在這個 PR、C 另開卡；使用者回「沒問題，照你建議」。
- 先寫測試：client 測試 `[ol-gpu-driver-line]`、`[ol-gpu-unnamed]`（`GpuLines` 不存在，編譯失敗）→ 新增 `GpuLines`（client 程式庫的 `OverlayLines.{hpp,cpp}`），`client_main.cpp` 改用它。名稱是空字串時照舊寫 `?`。
- Module 層重現用的測試（長行沒有字被裁）沒有留：名稱太長被裁是 gyo.ui 的限制（C 的卡），這次修的是遊戲端，守在 client 測試。
- 結果：client（`*GPU lines*,*overlay*,*settings*`）10 個案例全過。突變（D184）：新增 `ol-driver-in-name-line`（驅動併回名稱那一行），1／1 killed。
- L1 第 4 次（run 47644073774，`6e14749d8`）：linux-x64、macos-arm64、windows-x64 全部通過，CI gate 通過。

## 截圖

主 checkout 的 `build/evidence/gyo2-performance-overlay-restyle/`：
- macOS（Intel MacBook、AMD Radeon Pro 5500M、Metal、視窗 1920×1080、主菜單）：`07-restyle-macos-window.jpg`、`08-restyle-macos-zoom.jpg`；GPU 那一行修好之前的是 `06-…`。和 Metal HUD 的 `04-…`、`05-…` 並排看。
- Linux（`docker context gyo-linux` 裡自己的 container `gyo-perf-hud-restyle`，Xvfb 1920×1080、Lavapipe）：`09-restyle-linux-lavapipe.png`、`10-restyle-linux-zoom.png`。用的是 `7d67cfa98`（審查前）的 Client。Xvfb 下 VSync 沒有作用，約 162 FPS，每一幀都比曲線的最快值快，長條全是最低高度。Lavapipe 的 GPU 名稱比框還寬，超出的部分被裁掉。截圖用 Xvfb 的 `-fbdir` 寫出畫面，再用一支只用標準程式庫的 Python 轉成 PNG（第一次讀錯了顏色遮罩的欄位，白字變青色，改好重轉）。
- Windows：還沒截（交使用者決定做法）。

## 審查

設計審查（general-purpose，Opus／high；給 git 範圍、宣告、Module 頁、AGENTS §1、別家原始碼的位置）與純粹 Code Review（`pure-code-reviewer`，Fable 5.2／high；prompt 只給 repository 與 `git diff 6dbfe43d1 7d67cfa98`）。兩份都沒有 blocker。

| 來源 | 指出 | 處理 |
|---|---|---|
| 設計 1、純粹 6 | PO-6 說「程式裡沒有外觀的值」，但數字的格式、單位、長條的幾何在程式裡 | 縮小 PO-6 的說法，寫明格式與幾何由 Module 決定（同 Bevy `fps_overlay.rs:266`、Godot）；改用 number binding 記進 Replacement Criteria。最終文字等合併前核准 |
| 設計 2、純粹 2 | 「只寫宣告了的 binding」沒有效果（`world_ui` 只查文件引用的）；真正會失敗的是 `lines` 每一項的欄位數 | 採：頂層全寫；`lines` 只放文件宣告的欄位（`LineFields`）；約定表寫明型別不符時 `world_ui` 略過。測試 `[rs-author-lines]`、突變 `rs-line-fields-undeclared` |
| 設計 3a | 「給了 document 就不讀 font」沒有測試守 | 採：作者文件的案例不給字型（`[rs-author-root]`）、突變 `rs-author-font-asked` |
| 設計 3b | 曲線的 `targetSeconds` 沒有測試守 | 採：render 案例改 `targetFps`（`[rs-graph-target-config]`）、突變 `rs-graph-target-fixed` |
| 純粹 1 | 顯示的文件有兩個來源（spawn 時存的、`world_ui` 重建的 runtime） | 採：拿掉 `OverlayStatus::shown`、`declared`；曲線讀 `UiRuntime::Document()`，寫數字讀現在的文件 |
| 純粹 3 | 拿掉 failure 的 reset 之後，失敗的 asset 之後載入了，failure 留著；`missingColours` 關掉時留著 | 採：根出現時清掉 `asset`（我原本判斷那一行跑不到，是錯的：檔案改好會重新載入）；關掉時清 `missingColours`（`[rs-missing-colour-cleared]`、突變 `rs-missing-colour-kept`）。改成單一狀態的 variant：不採，記進後續 |
| 設計 7 | 少了顏色只在根排到 camera 上才回報 | 採：根排好版就回報，不看 camera |
| 純粹 7 | OS 查詢藏在格式化函數裡 | 採：寫數字的 System 向 OS 要記憶體，`Bindings` 只格式化 |
| 純粹 6 後半 | 記憶體讀不到時 `OSError` 被吞成 `n/a` | **交使用者**：放進公開的 `PerformanceOverlayFailure` 要改公開型別（宣告的停止條件） |
| 純粹 15 | `fps_level` 和 `frame_level` 永遠一樣；binding 名用字串拼接 | 採：拿掉 `fps_level`，`kFrameLevelBinding`、`kMaxLevelBinding` 兩個具名常數 |
| 設計 8、純粹 9 | 顏色靠陣列下標對應；out-param | 採：四個具名顏色常數；`GraphColoursOf` 回傳顏色＋少了哪些（`Base::Result` 只收有錯誤碼的型別，所以用 struct） |
| 純粹 8 | 1.2 是裸字面量；兩個 1 px 常數分在兩處 | 採：`kFastestOverTarget`、`kTargetLineThickness` 和 `kLeastBarHeight` 並列。容許度放進 Config、驗證 config：不採（Bevy `FrameTimeGraphConfig` 也只開 `target_fps`、`min_fps`；誤用不加守衛） |
| 純粹 11 | 字型 id 有兩份字面量 | 採：從預設文件的 `fonts` 讀 |
| 純粹 12 | sRGB 轉換和 `ui_render` 重複、NaN 行為不同 | 採：用 `UiRender::ToColor8` |
| 純粹 13 | OS 層命名不一、錯誤碼全是 `Unsupported` | 採：virtual 改名 `ResidentMemoryBytes`；失敗改 `IOFailed`。Windows 的空 override 沿用 `NativeExecutablePath` 的形狀，不改 |
| 設計 5 | resident 不是 macOS 活動監視器的 footprint | 採：`Process.hpp`、`os.md`、Module 頁寫明 |
| 設計 4 | 「照 Godot 的三級」其實是偏離 | 採：Module 頁改寫成偏離與理由 |
| 設計 6、純粹 5 | 曲線不受容器裁切 | 約定寫明不裁切；改成 UI 元素記進 Replacement Criteria（同 PO-3） |
| 設計 9、純粹 4 | 每幀多排一次版面 | 不採，記進後續（和 PO-3 一起） |
| 設計 10 | preview 用了真實的 GPU 名稱 | 採：`GPU name (driver)` |
| 純粹 10 | `font`／`document` 用空字串互斥 | 不採：Bevy `FpsOverlayConfig` 也是平鋪的欄位；規則寫在 Module 頁 |
| 純粹 14 | 命名 | 部分採：`present`（根）、`fontHandle`／`documentHandle`、`TellAssetFailure`、`LevelName`；`OverlayStatus` 不再複製選項 |
| 純粹 16 | GPU 名稱塞進 `label` | 不採：照 Metal HUD 的裝置那一行；名稱和標籤放一行會互相蓋住（`06-…`） |
| 設計 11、12 | OS 錯誤的原生細節；`[rs-memory]` 只看單位 | 不採：換算是格式，不是機制 |
