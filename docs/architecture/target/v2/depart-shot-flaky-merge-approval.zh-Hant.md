# 合併前核准頁：離場過場偶發（`v8-arch-gyo2-depart-shot-flaky`）

更新：2026-12-14（新頁）。

**狀態：驗證未完（ctest 與 D184 突變等電腦醒來再跑，L1 已 dispatch）；完成後交使用者核准。合併要使用者另外說「合併」。**

- PR：[yojinn-io/GYO-Engine#517](https://github.com/yojinn-io/GYO-Engine/pull/517)
- 宣告：[depart-shot-flaky-declaration.zh-Hant.md](depart-shot-flaky-declaration.zh-Hant.md)（2026-12-13 核准 A＋B；第 6 節是實作紀錄）。
- dev_log：[2026_12_14_gyo2_depart_shot_flaky.zh-Hant.md](../../../dev_logs/2026_12_14_gyo2_depart_shot_flaky.zh-Hant.md)。

要你看的有三件。

## 1. 結果

- 根因是 Engine net 的 clock sync，不是測試：(R1) Sim World 生成中不走 step，`SyncClock` 照樣同步；生成結束時落後約 5 tick（小於 snap 10），用 5 % 慢慢追。這段期間按鍵晚到 Match、被丟。(R2) 第一次同步時還沒有 RTT 樣本。
- 修法：(A) 這一幀的固定步沒跑（`WorldTime::FixedStepSkipped`）時離開同步、不動 Tick，下一個有走的幀 jump；(B) 照 lightyear，3 個 RTT 樣本之前不同步。
- 加壓重現：修前 41/120 失敗 → 修後 0/120（另不加壓 0/100、新 client 案加壓 0/36）。數字與證據位置見 dev_log。
- 既有測試的判定一個也沒改（`ClockTests.cpp` 第一案只放寬等待上限 20→40）。

## 2. 和宣告不同的一處

A 的訊號從 `TimeDiscarded(NotDriven)` 改成 `FixedTime::pending`（經 world_time 的具名判斷）。原因：`TimeDiscarded` 下一幀才發，恢復的第一幀會再解除同步一次，晚一幀 jump，那一幀的輸入仍會遲到。詳見宣告第 6 節。

## 3. 請你定：net 的 `ClockSyncSettings` 這次要不要搬進資料檔（批次表〈每批的設計審查〉第 6 項）

- 規則：預設值放資料、Engine 帶預設資料檔；已合併的寫死值「下次動到該 Module 時一起搬」。本批動到 `ClockSyncSettings`（加了 `handshakeSamples`），照字面這次就是「下次」。
- 現況：同一組還有 10 個寫死值（`snapTicks`、`deadbandTicks`、`speedup` 等，參數照 lightyear）。另外 `NetModule.cpp` 在 Prepare 無條件放 `ClockSync{}`，作者沒有正式的覆蓋入口。
- 選項：
  - **A（推薦）：記後續，本批不搬。** 理由：(1) 只搬新加的一個，同一個 struct 會有兩種來源；(2) 整組搬要加資料檔、parser、`NetWorldOptions` 的資產 id 與測試，約 3～4 h，不在核准的範圍內（本批是回歸修正）。〈後續小事〉觸發條件：下一次動 net clock sync 的批，或第一位要調 clock sync 參數的作者。
  - B：本批就整組搬（照 `world_picking` 的 `gyo_embed_text`＋`Parse…` 先例），PR 延後約半天。
- 設計審查的建議也是 A（`build/evidence/v8-arch-gyo2-depart-shot-flaky/design-review.md` 審 6）。

## 4. 記後續（請主會話合併後搬進〈後續小事〉）

| 項目 | 觸發條件 |
|---|---|
| `ClockSyncSettings` 整組搬進資料檔，並補作者覆蓋入口（第 3 件選 A 時） | 下一次動 net clock sync 的批，或第一位要調參數的作者 |
| `ClockSync.synced` 現在的意思是「Tick 對齊目標」，產品（`ClientWorld.cpp` 讀 `remoteTick`／`rttTicks`、插值清時間軸）拿它當「有估計」用。不走 step 時估計仍有效，卻被擋掉。把「有估計」和「Tick 對齊」分開（lightyear 的插值時間軸有自己的 sync 狀態） | 第一個「World 不走 step 時也要顯示對手」的場景 |
| pause 時 `pending` 是 0、算有走；暫停中誤差超過 10 會 jump（lightyear 一樣）。寫進 net 宣告 D-9 | 第一個要在 net Client 上 pause 的產品 |
| client 新案的等待條件 `behind()`（`lastError` 8～9.5）是修前的失敗路徑；修後多半走 150 幀上限。前提已用 `REQUIRE` 寫成和路徑無關（生成中＋RTT 已量到），等待可以再簡化 | 下一次動這一案 |
| 批次表〈後續小事〉「L1 linux-x64 偶發：`[pvp-depart-shot-plays]`」那一列：本 PR 合併後可以關 | 合併時 |
