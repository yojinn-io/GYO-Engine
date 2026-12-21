<!-- batch: 2026_11_28_gyo2_boot_logo -->
# 2026-11-28 Engine 的啟動 Logo（`v8-arch-gyo2-boot-logo`）

Owner：「任務卡」啟動 Logo（由 GYO2 重建主會話開出）。分支 `claude/gyo2-boot-logo`（draft PR #383，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[boot-logo-declaration.zh-Hant.md](../architecture/target/v2/boot-logo-declaration.zh-Hant.md)（修訂 1、修訂 2）；Module 頁：[boot-logo.zh-Hant.md](../architecture/target/v2/boot-logo.zh-Hant.md)。

## 前提（使用者的決定，已轉主會話）

1. 「Engine的啟動Logo，可以默認啟用嗎？如果作者不去手動換，就會在。」
2. 目的：「這個畫面出來時，能給後台爭取一下加載時間。」流程：「雙擊程序後，裡面出現這個logo，然後後台在載入，載入結束後，logo淡出，進入遊戲。」
3. 圖是使用者自己的，字寫「GYO ENGINE」，大小「用Unity Logo一樣的size，不要太大」。
4. 修訂 1：「照建議，核准」（Q1 條件式預設帶、Q2 最短 2 秒、Q4 取代 PvP 的開始畫面、Q5 PvP 先開窗在 Logo 期間讀）。
5. 修訂 2：「logo顯示階段，還沒進入正式遊戲」，比過別家後「就選 A，開始」（Logo 期間每個 World 保持生成中）。
6. 回饋：「你又加了」（拿掉自己加的欄位）、「你又“甲”了」（選項標籤改 A／B／C）。

## 做了什麼

- **登記檔 `default=follow`**（`build/cmake/GyoUnitRegistry.cmake`、O-6）：產品帶了它依賴的進 World 的單位才預設帶，`DISABLE_MODULES` 可以拿掉；`default=yes` 的不能依賴它。
- **編排層的生成閘門**（`GenerationGate`、`ProductSetup::Generation()`、O-14）：持有期間每個 World 保持生成中；`WorldsHolding()` 數還在靠自己生成的 World；World 被替換時不再算它。原子（借出的 World 在別的執行緒判定）。
- **`engine/modules/boot_logo`**：畫圖的 World 最後補一個 2D pass（底色＋圖，高度是短邊的 30%）。Engine 的圖在建置時嵌進程式。最短 2 秒、等到沒有 World 在載入，再 0.5 秒淡出。有畫圖的 World 加入時持有生成閘門，淡完放開。作者的圖讀不到是 BL-E1～E3。狀態只在 `src/`，公開的只有選項、常數、stage 名、Module。
- **Logo 圖**：使用者的 1254×1254 webp → `make_boot_logo.swift`（macOS 的 CoreGraphics／CoreText；本機 Python 沒有 PIL，下載要另外同意，所以改用 Swift）→ 黑底依亮度轉透明、640×640、下面「GYO ENGINE」（BIZ UDPGothic）→ 656×741 PNG。授權寫在 `engine/modules/boot_logo/assets/LICENSE.zh-Hant.md`。
- **Object_PvP**：開始畫面的文件與 `splashSeconds` 刪掉。程式先開窗；`Splash` 用 `WorkerTask` 在 compute 執行緒讀 `GameContent`／`PresentationContent`，讀的期間 `Hold()` Frame World 的生成，讀好填進各 World 共用的 `ClientContent`；生成結束（讀好、Logo 淡完）才換到 `ClientStart::afterSplash`。Render World 加 `world_time`（`fixedStep=false`）與 `boot_logo`。`--frames` 在 `Splash` 只在生成結束後才數。讀不到：`FrameNotes::content`、關窗、程式結束。
- **Object_Connect**：程式不改（選單與 BGM 本來就掛 `AfterGenerating`）。測試把 Logo 關掉，另加「Logo 期間沒有 BGM、淡完才響」的測試。

## 審查

- 設計審查（Opus／high，和作者同模型）與純淨 Code Review（Fable／high）在修訂 1 的 commit `ac1162f6` 上做。修訂 2 一起處理了：
  - 設計審查 B1（Object_Connect 的測試被 Logo 弄壞，本機 `ctest` 也確認失敗）：測試關掉 Logo。
  - S1（`--frames` 的冒煙測試停在 `Splash`）：`Splash` 只在生成結束後數幀，`documentScene` 的例外拿掉。
  - S2、純淨 Review H2（公開介面太大、跨 World 共用可改的狀態）：`BootLogoStatus` 拿掉，狀態移到 `src/`。
  - S3（`afterSplash` 沒測試）、S4（預設 2 秒沒測試）：各加測試與突變。
  - S5（執行時要有 camera）：寫進 Module 頁第 1 節。
  - 純淨 Review M1（重造 `WorkerTask`）：改用 `PW::WorkerTask`。M2（`Hold` 是一個 bool）：作者的 `Hold` 拿掉，閘門計數。M6（`--frames`）：同 S1。L2（`EngineLogoPng` 沒有共用宣告）：放進 `BootLogoState.hpp`，產生的檔 include 它。L4（沒用的 include）：拿掉。N3（圖留到 Product 結束）：淡完放掉。N4（`defaultOn` 的註解）：改寫。N5／H1（`ClientContent` 未載入時被讀）：`ArenaOf` 與 `BuildSplash` 加斷言，描述寫明。N6（worker 執行緒裡的 `REQUIRE`）：改回傳錯誤。
  - 沒處理、照宣告保留：M3（作者的圖用路徑；使用者核准的寫法，宣告 4.3）、M4（大小與淡出不開放調整；使用者「不要太大」、修訂 1 拿掉的欄位）、M7（`Splash` 的名字；現有場景名，改名不在範圍）。
- 修訂 2 的程式（`ac1162f6..d678ee81`）另做一次純淨 Code Review（Fable／high）。處理了：
  - M2（閘門在幀中途被讀，各 World 不在同一幀開始）：`RunFrame` 開始時把閘門的值存一份，同一幀所有 World 用它判（`[bl-same-frame]`、突變 `or-gate-not-latched`）。
  - M4（新建的 World 跑完第一輪才計入）：建好就算，第一次判定沒有人 `Hold()` 才扣（`[wg-gate-built]`、突變 `or-gate-not-counted-when-built`）。
  - M1（計數的加減散在三處）：收成 `Product::CountHolding`。M3 的一部分（release build 下 `Release` 溢位）：先檢查再減。
  - 名字：`WorldsLoading` 改 `WorldsHolding`（它數的是 `Hold()`，「載入」是我的解讀）。
  - M6（場景政策從外面再傳一個 bool；`conditions.push_back` 重複三次）：`BuildSceneCommon` 自己查場景，`InSceneUpdate` 收條件。Low：`ModeOf` 補斷言、`GenerationGate` 與 `BootLogoState` 的實作各自一個 .cpp、`EngineLogoPng` 的宣告移到自己的標頭、Object_Connect 測試不再加總累計的計數。
  - M7 的一部分：`--frames` 在 `Splash` 結束時，`documentScene` 的例外放回（開始畫面沒有文件）。
  - 沒處理、寫進 Module 頁的 Replacement Criteria：H1（失敗時一直 `Hold`、跨 World 互等）、M3 的持有物件（RAII）、M5（只顯示不擋的開關；使用者選 A 時沒有要）。M7 的狀態 enum、測試的魔術數與全域變數：照現有測試的寫法，不另改。

## 檢驗（macOS x64，本機）

- `ctest -L "cpu|gpu"`：修訂 2 之後 269/269 通過（修訂 1 時 268/269，`object_connect.runtime` 失敗，即設計審查 B1）。
- 新測試：`boot_logo.module` 12 案 164 斷言；`orchestration` 的閘門 2 案（全部 145 案通過）；`cmake.UnitRegistry` 的 follow 6 項與壞登記 3 項；Object_PvP 的開始畫面 4 案；Object_Connect「the music waits for the engine's boot logo to fade」。
- 突變（D184：只跑這一批的，全是新的或 find 在改動範圍）：
  - `boot_logo_mutations.json` 22/22 killed（BL-1 九個、BL-2 一個、BL-3 六個、BL-4 三個、BL-5 兩個、第 2 節一個）。第一次跑 19/22：三個 wrong_failure，原因是 `REQUIRE` 擋在帶標籤的檢查前面（`[bl-wait-loading]`、`[bl-default-seconds]`），以及 `bl-fade-never-ends` 的真正效果是閘門不放開（expect 改指 `[bl-gate-released]`）。改的是本批新加的測試與突變。
  - `orchestration_mutations.json` 的 `or-gate-*` 4 個、`ur-follow-*` 4 個：8/8 killed。第一次 `ur-follow-disable-refused` wrong_failure：CMake 把錯誤訊息折成兩行，expect 改成只比第一行。
  - Object_PvP 的 `pvp-splash-*` 5 個：5/5 killed（修訂 1 的 3 個舊 `pvp-splash-*` 退役，`splashSeconds` 與按鍵跳過已拿掉）。第一次 `pvp-splash-no-hold` wrong_failure：等 40 幀時 Logo 還在淡出、看不出差別；改等 60 幀（超過 0.25 秒＋0.5 秒）。
  - 數量：BL-1～BL-6（6 條）＋O-14、O-6 各改一段，上限 8 × 5＝40；本批 35 個。
- 修訂 2 的審查之後（`d678ee81` 之後的 commit）：全量 `ctest -L "cpu|gpu"` 269/269；相關的 40 個 ctest 在最後一次改動後再跑一次全過。突變：boot_logo 22/22（6 個 find 隨 `BootLogoState.cpp` 搬家，第一次 stale）、`or-gate-*` 6/6（`or-gate-replaced-counted` survived：一個 World 只有一個計數旗標，替換時先扣再加是多餘的，拿掉那一行，改成 `or-gate-new-not-counted`，測試加「替換生成已結束的 World」）、`pvp-splash-*` 5/5、`ur-follow-*` 4/4（登記檔沒再改）。
- 實機（使用者，這台 Mac）：Object_Connect 在修訂 2 上——Logo 期間沒有聲音、選單沒出來，淡完才進主選單、BGM 才響。使用者：「對，就是這樣」。
- 本機 Mac 是 Intel（macos-x64，只做本機建置）。
- L1（手動 dispatch，`d55f22ab`，run 46152311180）：`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64` 都 success。
- Object_PvP 開給使用者看（這台 Mac，2026-11-29，`d55f22ab`，`--verbose` 的日誌；使用者還沒給看法）：視窗 1173 ms 打開就是 Logo，遊戲資料在 Logo 下面讀了 825 ms（1998 ms 讀完），3926 ms 進主菜單。

## 量測（`--verbose`，本機；同時有全量建置在背景跑，數字偏大）

- 修訂 1 的實機（2026-11-28）：視窗打開、Logo 出來在啟動後 1714 ms；遊戲資料讀了 1097 ms（在 Logo 下面，啟動後 2812 ms 讀完）；主菜單在 4565 ms。
- 改之前（程式在開窗前同步讀資料）：沒有另外量。由同一次的數字推算，開窗大約在 1714 + 1097 ≈ 2.8 秒；現在 1.7 秒就看到 Logo。
