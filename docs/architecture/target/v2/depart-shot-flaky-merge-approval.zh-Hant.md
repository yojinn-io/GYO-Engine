<!-- batch: old-architecture-target-v2 -->
# 合併前核准頁：離場過場偶發（`v8-arch-gyo2-depart-shot-flaky`）

更新：2026-12-17（驗證完成；再合 gyo2 後翻找兩案的 L1 回歸；合併 gyo2 後的 L1 回歸、Linux 完整重跑；2026-12-16 L1 回歸與方向 1；2026-12-14 新頁）。

**狀態：已合併（2026-12-17，#517 `c56e14d18`，`-1217-merge-517`；主會話依常設合併授權合併）。** 合併前的狀態：驗證完成（L1 三平台綠；Linux 完整重跑 194/194 killed；翻找兩案的突變 2/2 killed）。

- PR：[yojinn-io/GYO-Engine#517](https://github.com/yojinn-io/GYO-Engine/pull/517)
- 宣告：[depart-shot-flaky-declaration.zh-Hant.md](depart-shot-flaky-declaration.zh-Hant.md)（2026-12-13 核准 A＋B；第 6 節是實作紀錄）。
- dev_log：[2026_12_14_gyo2_depart_shot_flaky.zh-Hant.md](../../../dev_logs/2026_12_14_gyo2_depart_shot_flaky.zh-Hant.md)。

要你看的有四件。

## 1. 結果

- 根因是 Engine net 的 clock sync，不是測試：(R1) Sim World 生成中不走 step，`SyncClock` 照樣同步；生成結束時落後約 5 tick（小於 snap 10），用 5 % 慢慢追。這段期間按鍵晚到 Match、被丟。(R2) 第一次同步時還沒有 RTT 樣本。
- 修法：(A) 這一幀的固定步沒跑（`WorldTime::FixedStepSkipped`）時離開同步、不動 Tick，下一個有走的幀 jump；(B) 照 lightyear，3 個 RTT 樣本之前不同步。
- 加壓重現：修前 41/120 失敗 → 修後 0/120（另不加壓 0/100、新 client 案加壓 0/36）。數字與證據位置見 dev_log。
- 既有測試的判定：第一版只放寬 `ClockTests.cpp` 第一案的等待上限 20→40；2026-12-16 突變找到一處判定不準，改了一案（下一條的 (3)）。
- **2026-12-16 L1 回歸**（run 49133470513，19 案）：A、B 都不改。失敗的是測試的前提與等待：(1) 多數案寫死「多人視角從 +Z 開始」，那是舊時序下 Client 的預設視角搶先蓋掉重生點 yaw 的結果，A 之後 Client 正確面向重生點（π/2），這些案改成先 `TurnTo` +Z 再放位置（2026-12-08 目標案已用同一做法）；(2) world 的 `Deploy(…, 4)` 與 fists 的「4 幀內到 Match」綁在 clock 領先量上，改成等 Match 跨過按鍵的 tick 再數。(1)(2) 判定不改。(3) 突變 `nt-clock-speed-reversed` 在 A／B 之後由旁邊的 CHECK 碰巧抓到，不是由「落後要加速」那條抓到：判定從「600 幀內最快 > 1」改成「延遲變大後第一次變速是加速」，比原本嚴、沒有放寬面（五點在本頁第 3 節）。(1)(2) 的五點檢證在宣告第 7 節，經過在 dev_log 2026-12-16 節。
- **L1**：run 49805559295（`16f8a64a5`）三平台綠，tests.xml 328／328／334 案 0 失敗，上次的 19 案所在的 `object_fps_pvp.world`、`client.2`～`.4` 都通過。
- **本機驗證（2026-12-16，Mac）**：pvp 全組 client 216/216、world 325/325；ctest 49 案中 48 通過，`object_fps_pvp.world` 在 load 約 65 下超過 ctest 120 s 上限（直接跑通過，CPU 57 s，改到的案合計 0.9 s）。D184 突變：world_time 9/9、net 10/10、pvp 73/73（其中 `pvp-character-not-shown` 的 cases 是 `client:*`，執行器的基準 300 s 一定逾時，另以 2400 s 單條跑、比對 expect，見第 5 節）。
- **Linux 完整重跑（2026-12-17，`88a2e158b`）**：計畫 `pr517-88a2e158b`，範圍是 `95a3d1daa..88a2e158b` 改到的檔案（net 147、world_time 46、orchestration 1）。seed 4 CPU／8 GiB，2 段各 2 CPU／4 GiB。結果 **VALID，194/194 killed**（survived、wrong_failure、stale 都是 0）。證據在主 checkout 的 `build/evidence/pr517-88a2e158b/`（`summary.txt`）。
- **合併 gyo2 後的 L1 回歸（2026-12-17）**：合併前核對時把 origin/gyo2 合進本分支（`8c575fbab`），L1 run 49923994508 在 macOS、Windows 失敗，本機另找到 1 案。gyo2 新加的 corpse 提示、滑鼠靈敏度兩案讀到還沒定下的 yaw；既有的 smoothness 案是固定等待。判定都不改，改前提與等待。停止線 (1) 生效，主會話依方向 1 判在授權內。smoothness 的起步延遲 A／B 讓它晚約 11 幀（約 2.75 tick，領先量 4→6 的成本），由 net 的 `clock:*` 守；上限 64 幀＝實測最差 46＋約 4 tick。五點在宣告第 7 節末小節。突變 6/6 killed。**規則對照**：合併前的核對抓到；停止線 (1) 生效、卡片停下交主會話，屬正常運作。
- **合併前核對的 L1**：`b405b5f9d`（run 49946768920）、追平 gyo2 的 `c0b6f274a`（run 49960569205）、`225785b86`（run 49970350723）三平台綠。
- **再合 gyo2（#474）後的翻找兩案（2026-12-17）**：`47d797272` 的 L1 run 49980072984 在 macOS、Windows 失敗：#474 新加的翻找兩案等不到「[E] 調べる」。只加負載重現不出來；用 `HeldJobs` 把 asset 載入扣 60／150 幀後確定性失敗。根因是重生後 Match 的 yaw 短暫閃成 0 約 2 tick，慢機器上 `Shown()` 落在這個窗口（第 5 節的產品競態）。和 corpse 案同一類，放置前先 `TurnTo`，判定不改。五點在宣告第 7 節末小節，證據在 `build/evidence/v8-arch-gyo2-depart-shot-flaky/merged-gyo2-474/`。突變 `pvp-i4u-search-holder`、`pvp-i4u-search-corpse-left-out` 交突變佇列（HANDOFF `-1217-mutation-decoupled`）。
- **修正後的 L1**：`26b6c1043`（run 50001676289）三平台綠，tests.xml linux 286、windows 346、macOS 340 案，0 失敗。之後 gyo2 的 sync-diff 改到 net `Replication.hpp/.cpp`（本 PR 這一層），再合一次（`c5a091a7e`，無衝突）：本機 `object_fps_pvp|net|world_time|timeline|kernel` 110/110，net、world_time 突變目錄的 find 全部唯一（0 stale）；L1 run 50015697882 三平台綠。突變佇列卡跑翻找兩案的突變（`dsf-517-search`，head `26b6c1043`）：VALID，2/2 killed（證據在主 checkout `build/evidence/dsf-517-search/`）。

## 2. 和宣告不同的一處

A 的訊號從 `TimeDiscarded(NotDriven)` 改成 `FixedTime::pending`（經 world_time 的具名判斷）。原因：`TimeDiscarded` 下一幀才發，恢復的第一幀會再解除同步一次，晚一幀 jump，那一幀的輸入仍會遲到。詳見宣告第 6 節。

## 3. 改嚴的一個判定：`clock: when the latency grows the speed goes up…`（net）

- 經過：突變 `nt-clock-speed-reversed`（落後時減速、超前時加速）在 A／B 之後成了 `wrong_failure`：案仍失敗，但抓到的是旁邊的 scale、jumps、error，不是「落後要加速」那條。merge-base `95a3d1daa` 上同一個突變 3 次都由那條抓到（決定性）。A／B 改了這案的時鐘軌跡：突變下先減速、snap、跑到超前後又被反向「加速」到 1.05，所以「600 幀內最快 > 1」守不住方向。
- 改法：判定改成「延遲變大後第一次變速是加速」（`speedChanges` 第一次增加時的 `scale` > 1）。訊息與突變目錄不改。改後實際程式第一次變速 1.05、`clock:*` 5/5；突變 10/10 killed。

| | 內容 |
|---|---|
| 守的性質 | net-module-declaration D-9：落後於目標的 Client 加速追上（方向） |
| 放寬的面 | 沒有。原本「先減速、之後某一刻到過 1.05」的時鐘會過，現在不過 |
| 收緊的面 | 方向只看第一次變速，反向的時鐘不能靠之後的超前補過 |
| 放寬的性質由誰守 | 無放寬。追上後回到 1、不 jump、誤差 ≤2 的三條 CHECK 不變 |
| 根據與證據 | `build/evidence/v8-arch-gyo2-depart-shot-flaky/l1-regression/`：`base-speed-reversed.txt`（merge-base）、`mut-net.txt`（改前 9/10）、`mut-net2.txt`（改後 10/10）；宣告第 7 節 |

## 4. 已定：net 的 `ClockSyncSettings` 這次要不要搬進資料檔（批次表〈每批的設計審查〉第 6 項）

**使用者定 A：記後續，這次不搬**（2026-12-17，原話「照建議，都核准」，HANDOFF `v8-arch-gyo2-1217-approve-526-524-517`）。

- 規則：預設值放資料、Engine 帶預設資料檔；已合併的寫死值「下次動到該 Module 時一起搬」。本批動到 `ClockSyncSettings`（加了 `handshakeSamples`），照字面這次就是「下次」。
- 現況：同一組還有 10 個寫死值（`snapTicks`、`deadbandTicks`、`speedup` 等，參數照 lightyear）。另外 `NetModule.cpp` 在 Prepare 無條件放 `ClockSync{}`，作者沒有正式的覆蓋入口。
- 選項：
  - **A（推薦）：記後續，本批不搬。** 理由：(1) 只搬新加的一個，同一個 struct 會有兩種來源；(2) 整組搬要加資料檔、parser、`NetWorldOptions` 的資產 id 與測試，約 3～4 h，不在核准的範圍內（本批是回歸修正）。〈後續小事〉觸發條件：下一次動 net clock sync 的批，或第一位要調 clock sync 參數的作者。
  - B：本批就整組搬（照 `world_picking` 的 `gyo_embed_text`＋`Parse…` 先例），PR 延後約半天。
- 設計審查的建議也是 A（`build/evidence/v8-arch-gyo2-depart-shot-flaky/design-review.md` 審 6）。

## 5. 記後續（請主會話合併後搬進〈後續小事〉）

| 項目 | 觸發條件 |
|---|---|
| `ClockSyncSettings` 整組搬進資料檔，並補作者覆蓋入口（第 4 件定 A） | 下一次動 net clock sync 的批，或第一位要調參數的作者 |
| `ClockSync.synced` 現在的意思是「Tick 對齊目標」，產品（`ClientWorld.cpp` 讀 `remoteTick`／`rttTicks`、插值清時間軸）拿它當「有估計」用。不走 step 時估計仍有效，卻被擋掉。把「有估計」和「Tick 對齊」分開（lightyear 的插值時間軸有自己的 sync 狀態） | 第一個「World 不走 step 時也要顯示對手」的場景 |
| pause 時 `pending` 是 0、算有走；暫停中誤差超過 10 會 jump（lightyear 一樣）。寫進 net 宣告 D-9 | 第一個要在 net Client 上 pause 的產品 |
| client 新案的等待條件 `behind()`（`lastError` 8～9.5）是修前的失敗路徑；修後多半走 150 幀上限。前提已用 `REQUIRE` 寫成和路徑無關（生成中＋RTT 已量到），等待可以再簡化 | 下一次動這一案 |
| 批次表〈後續小事〉「L1 linux-x64 偶發：`[pvp-depart-shot-plays]`」那一列：本 PR 合併後可以關 | 合併時 |
| 產品（object_fps_pvp Client）：看到自機之前就送出 present=1、預設視角 0 的控制，可能把新生命的重生點 yaw 蓋掉（「新生命面向重生點」被違反）。A／B 之後最終是重生點勝出，但重生後 Match 的 yaw 仍會短暫閃成 0 約 2 tick（2026-12-17 逐幀量到，`merged-gyo2-474/yaw-timeline.txt`）：別人看得到，而且在慢機器上 `Shown()` 會落在這個窗口，已讓 4 個 client 案在 CI 失敗（corpse、靈敏度、翻找兩案，測試已改成先 `TurnTo`）。看到自機前不送轉向、或 Face 之前的控制不帶視角；並補一個 client 案守「加入時面向重生點」 | 下一次動 Client 控制或加入流程的批 |
| 突變目錄：`pvp-character-not-shown` 的 cases 是 `client:*`（整組 client），沒設 `timeout`，執行器預設 300 s，基準一定逾時、整個執行器停下（ctest 把 client 拆成多份就是因為整組超過 300 s）。縮小 cases 到守它的案，或設 `timeout` | 下一次動 pvp 突變目錄的批 |
