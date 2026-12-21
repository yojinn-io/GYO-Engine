<!-- batch: 2026_12_14_gyo2_depart_shot_flaky -->
# 2026-12-14 離場過場偶發：clock sync 在 World 不走 step 時離開同步、handshake（`v8-arch-gyo2-depart-shot-flaky`）

Owner：「任務卡」離場過場偶發（GYO2 重建主會話開出，回報主會話）。分支 `claude/mystifying-elbakyan-b19e45`，PR #517（draft，開向 `gyo2`）。宣告：[depart-shot-flaky-declaration.zh-Hant.md](../architecture/target/v2/depart-shot-flaky-declaration.zh-Hant.md)（2026-12-13 核准 A＋B，使用者「照建議」）。合併前核准頁：[depart-shot-flaky-merge-approval.zh-Hant.md](../architecture/target/v2/depart-shot-flaky-merge-approval.zh-Hant.md)。實作者 Opus 5.5／high（本卡）。

## 前提

1. 來源：批次表〈後續小事〉「L1 linux-x64 偶發：`object_fps_pvp.client.4` `[pvp-depart-shot-plays]`」（#496 卡、#503 卡各見一次）。
2. 宣告第 1、2 節：不加壓 0/120，12 份平行加壓 41/120 失敗；成敗由 TapE 時 Client 的輸入領先決定（≥9 全過、≤8 全敗，E 的按下沒到 Match）。根因 R1（生成中不走 step、`SyncClock` 照跑）與 R2（第一次同步沒有 RTT 樣本）。
3. 照 AGENTS §2.5：重現 → 失敗的測試 → 修。不改 120 幀、不加重試。

## 做了什麼

- world_time：`FixedStepSkipped(const FixedTime&)`（`pending > 0`），`AdvanceTime` 記 `NotDriven` 改用它。
- net：`SyncClock` 在 `FixedStepSkipped` 時 `synced=false`、不動 Tick，下一個有走的幀 jump（A）；`ClockSyncSettings::handshakeSamples = 3`，`Connection::RttSamples()` 取代 `HasRtt()`，樣本不足時不估計（B）。沒有估計的兩個分支（沒連線、handshake 未滿）共用一個重置。
- 測試：`tests/common/net/ClockTests.cpp` 三案；`tests/object_fps_pvp/client/ClientTests.cpp` 一案（延遲 8、`HeldJobs` 把生成拖到 RTT 量到之後）。突變：`net_mutations.json` 加 `nt-clock-sync-while-not-driven`、`nt-clock-no-handshake`，`nt-clock-no-jump` 的 find 跟著改；`world_time_mutations.json` 兩條的 find 跟著改。
- 文件：宣告第 6 節（偏離與審查處置）、`world-time.zh-Hant.md` 第 2 節函式表加 `FixedStepSkipped` 與讀者。

## 設計審查

設計審查（Opus／high）與純淨 Code Review（Opus／high，Fable 暫停中）各一次，範圍 `95a3d1daa..88219fabc`；處置在宣告第 6 節。採用後的程式是第二個 commit。

## 驗證

（下面的數字是最終程式）

證據都在主 checkout `build/evidence/v8-arch-gyo2-depart-shot-flaky/`（修正前的在根目錄，第一版修正 `88219fabc` 的在 `after/`，審查處置後的最終程式在 `after2/`）。

- 修正前（宣告第 1 節）：不加壓 0/120；12 份平行加壓 41/120 失敗。
- 新測試修正前都失敗：net 三案（第一次同步時 rtt=0、remote 差 8；停 6 幀後恢復誤差 5.44 沒 jump；生成中 jump 5 次）；client 案拿掉 `SyncClock` 的檢查時 3/3 失敗（E 的按下 0 次到 Match）。
- 最終程式（`after2/`）：
  - `gyo_net_tests --test-case="clock:*"` 5/5、`gyo_world_time_tests` 52/52、client 新案通過。
  - 目標案 `[pvp-depart-shot-plays]` 12 份平行 ×10：**0/120 失敗**（負載 135～258，`loaded-12x10.txt`、`load-at-start.txt`）。每次都確認跑了 1 個案。
  - 目標案順序 100 次：**0/100 失敗**。負載 70～243（`unloaded-load.txt`）：2026-12-14 約 01:11 起機器上有使用者開的單人模式 Client（全螢幕、Metal）與其他卡的建置在跑，嚴格說不是不加壓（`machine-note.txt`）。
  - 第一版修正（`after/`）：12 份平行 0/120、順序 0/100、client 新案加壓 12×3 0/36。
- 統計：修正前加壓失敗率 34 %，若沒有修好，120 次全過的機率是 0.66^120 ≈ 2×10⁻²²。
- 還沒跑（使用者讓電腦休眠，主會話指示醒來再跑）：ctest（`net`、`world_time`、`world_timeline`、`object_fps_pvp`）、D184 突變（net 10 條：`nt-resend-no-rtt`、`nt-clock-*` 9 條；world_time 9 條：find 含 `FixedStepSkipped` 或 `pending` 的）。
- L1：見 PR。

## 後續

見合併前核准頁第 5 節。

## 2026-12-16 L1 回歸（run 49133470513，`9a99a261d`）與方向 1

- **現象**：三平台 `object_fps_pvp.world`、`client.2`～`.4` 失敗（macOS `client.4` 逾時），合計 19 案；gyo2 同期 L1（`422b44420`）綠 → 本 PR 的回歸。草稿 PR 不跑 L1，`88219fabc` 起就有，到 dispatch 才看到；本機只跑了目標案與新案，沒跑 pvp 全組，是我漏掉的。
- **分類**（本機以診斷開關各關 A／B，逐案四種條件；證據 `build/evidence/v8-arch-gyo2-depart-shot-flaky/l1-regression/`）：A 單獨造成 client 12 案（主會話轉述時的「13」是我數錯）；B 單獨造成 world 2 案、client 1 案；本機四種條件都過、只在 CI 失敗的 4 案。審查後的處置（`9a99a261d`）不是原因，A、B 的判定在 `88219fabc` 就相同。
- **停止條件 2 觸發 → 停下回報**；使用者選方向 1（HANDOFF `v8-arch-gyo2-1216-517-direction-1`，「照建議，選 1」）：B 照做，寫死的等待改掉並附五點檢證；A 先查根因（時間盒 4 h），要改時間同步的行為或契約就停。

### A 的根因（查約 1.5 h）：測試依賴「Client 一開始看 +Z」，那是舊時序下的競態結果

- 假設：A 讓某個同步相關的狀態在失敗案裡反覆斷開。驗證：逐幀印 `SyncClock`（`order-A.txt`）→ 生成結束後兩個 Client 都穩定 synced，不成立。
- 對照（safehouse「two players」案，開 A／關 A）：自機位置、門的 DeployState 都一樣，只有自機的 yaw 不同：開 A 是 π/2（+X），關 A 是 0（+Z）。safehouse 的四個重生點 yaw 都是 π/2。
- 追時序（`ReadControls` 的 Face、Match 的 `StepBody` 轉向；`order-A.txt`、`order-noA.txt`）：
  - 關 A（舊行為）：Client 在看到自機之前，就送出 present=1、視角預設 0 的控制；Match 先把重生點的 yaw 改成 0，Client 之後「面向新生命」時讀到的是 0。
  - 開 A：Client 先看到自機（0.42 s），面向重生點的 π/2；之後送出的控制也是 π/2。
- 推論：「新生命面向重生點」是 Client 既有的契約（`ReadControls`），開 A 的結果符合它。既有測試寫死的「多人視角從 +Z 開始（its view as the Client starts）」，是舊時序裡預設視角搶先蓋掉重生點的結果。這個競態 2026-12-08 已經發現過：本卡目標案 `[pvp-depart-shot-plays]` 為此加了 `TurnTo`（`6925ed490`），但其他依賴方向的案沒有跟著改。
- 驗證：暫時把 safehouse 重生點 yaw 改成 0、開 A 跑 12 案 → 11 案通過（`yaw0-A.txt`）。剩下的 overhead「aimed at」案在 pvp_arena：開 A 或開 B 時自機拿到面向 −Z 的重生點，`Facing` 雖然接受 ±Z，但這一案「畫面上看得到」的幾何只在 +Z 那側成立。它在只開 A、只開 B 時都失敗，只在兩個都關時通過，不是 A 單獨造成的。
- 結論：根因小，在測試前提，不在時間同步的機制；A 不改，本卡一起修。產品端「看到自機前送出預設視角的控制」是既有競態，記後續（合併前核准頁第 5 節）。

### 修正（測試，判定不改）

- `TurnTo` 移到 `FramesUntil` 旁共用。依賴方向的案先用它把視角轉到 +Z，再放位置：safehouse 系列（two players、each、skip、timeline late、together、`SetOffWithPageOpen`、merchant 多人、stash 多人、`LegsGame::AtGate`）、門、地上物品（`LookAtGroundBox`）、背包；`StandBefore` 一律 +Z，`Facing` 拿掉，`RivalBeyond` 跟著 +Z。註解「its view as the Client starts」改成「its view turned there」。
- B：`GateSession::Deploy` 記下按鍵送到的 tick，等 Match 跨過它再跑 `frames` 幀（數值不改，意思變成「Match 吃到之後」）；fists 案的揮拳同樣等 Match 跨過 Sim 的 tick 再數 4 幀。

### 本機驗證（修正後，未提交的工作樹；Mac，A、B 都開）

- pvp 全組直接跑：client 216/216、world 325/325（1 skipped，是刻意 `doctest::skip()` 的姿勢基準寫入案）。
- ctest（`net`、`world_time`、`world_timeline`、`object_fps_pvp`，-j4）：49 案中 48 通過，`object_fps_pvp.world` 逾時（ctest 上限 120 s）。當時 8 張卡同時恢復，load average 約 65（16 核）；同一個 binary 直接跑通過，CPU user 57 s、real 166 s。改到的 deploy 系列案合計 0.9 s，最慢的是載入類案（20 s、11 s 等，本 PR 未碰）。判為負載，不是回歸；L1 會再確認。
- D184 突變（執行器一次一條，建置 `CMAKE_BUILD_PARALLEL_LEVEL=4`）：
  - world_time 9 條：9/9 killed。
  - net 10 條：第一次 9/10，`nt-clock-speed-reversed` 是 `wrong_failure`（案失敗，但抓到的不是 expect 的「落後要加速」）。merge-base `95a3d1daa` 的 net 程式上跑同一個突變 3 次都由 expect 那條抓到（決定性，`base-speed-reversed.txt`）：本 PR 的 A／B 改了 `clock: when the latency grows…` 的軌跡，突變下先減速、snap、超前後被反向加速到 1.05，「600 幀內最快 > 1」守不住方向。判為「契約要補」：判定改成「延遲變大後第一次變速是加速」（宣告第 7 節有五點）。改後實際程式第一次變速 1.05、`clock:*` 5/5，突變重跑 **10/10 killed**。
  - pvp 73 條：執行器在基準就停了兩次（load 65 與約 20 時都一樣）。原因不是負載：只有 `pvp-character-not-shown` 的 cases 是 `client:*`（整組 client），目錄沒設 `timeout`，預設 300 s 本來就不夠。其他 72 條照執行器跑 **72/72 killed**；這一條用同樣的 find／replace、test 逾時 2400 s 單條跑，214 案中 14 失敗、expect 命中，**killed**。合計 **73/73**。目錄的 timeout 記後續（核准頁第 5 節）。
- L1 run 49805559295（`16f8a64a5`）：三平台綠。tests.xml：linux-x64 328、macos-arm64 328、windows-x64 334 案，0 失敗；上次失敗的 `object_fps_pvp.world`、`client.2`～`.4` 都通過（證據 `build/evidence/v8-arch-gyo2-depart-shot-flaky/l1-after-fix/`）。
- Linux 完整重跑（2026-12-17，`88a2e158b`，`docker --context gyo-linux`）：計畫 `pr517-88a2e158b`，範圍是 `95a3d1daa..88a2e158b` 改到的檔案，194 條（net 147、world_time 46、orchestration 1）。seed 4 CPU／8 GiB 建置約 32 分；之後 2 段，各 2 CPU／4 GiB。結果 **VALID，194/194 killed**（survived、wrong_failure、stale 都是 0）。每條平均：`gyo_net_tests` 101 s、`gyo_world_time_tests` 8 s。證據在主 checkout 的 `build/evidence/pr517-88a2e158b/`。跑完已 clean 容器與 volume，image 保留。

## 2026-12-17 合併 origin/gyo2 後的 L1 回歸

- 合併前對 origin/gyo2 核對：gyo2 從 merge-base `95a3d1daa` 之後又合了 #512、#504、#500、#505、#521 等。照「fetch＋merge＋一般推送」合進本分支（`8c575fbab`，沒有衝突）。
- L1 run 49923994508（`8c575fbab`）：linux 綠，macOS 與 Windows 失敗。本機整組（client 219、world 339、logic 130、net 181、world_time 52、world_timeline 24）第一次全過，第二次 client 有 1 案失敗。三案的原因、修法與五點在宣告第 7 節末小節：
  - gyo2 新案 corpse 提示、滑鼠靈敏度轉向：`Shown()` 後直接讀 Match 的 yaw，讀到 Client 早送的 0（核准頁第 5 節記的產品競態）。A 之後 Client 面向重生點 π。
  - 既有案 the other player walks smoothly（delay 13）：固定等待 `Frames(4*6)` 綁在時序上。A／B 讓起步晚約 11 幀（30～31／44～46 對 19／33～35），之後每幀都動。
- 中途有一次判斷錯：一開始只看到 corpse 案的 `abs(cos(yaw)) > 0.99`，以為它不受影響；本機加不加 `TurnTo` 都過，就撤回了。L1 證明會在 CI 失敗。
- 停止線 (1) 生效：停下交主會話。主會話依 `v8-arch-gyo2-1216-517-direction-1` 判為同類、判定不改，照備好的修正繼續，要求寫明 (c) 的起步延遲由誰守、上限的來由（600 沒根據，改成實測最差 46 幀＋約 4 tick＝64）。
- 驗證（修正後）：corpse、靈敏度各 10/10；smoothness 20/20（moved、behind 都 80/80），上限改 64 後再 20/20。突變：殺這三案的 6 條 6/6 killed（`pvp-interp-*` 4 條在上限 64 後重跑）。證據在主 checkout `build/evidence/v8-arch-gyo2-depart-shot-flaky/merged-gyo2/`。
- **規則對照**：本來該抓到的是合併前對 origin/gyo2 的核對（卡片 brief 的「最後回報前核對殘留」），實際也是它抓到的（合併後的 L1）。停止線 (1) 生效，卡片停下交主會話，屬正常運作。

## 2026-12-17 再合 gyo2（#474）後的翻找兩案

- 合併前核對的 L1：`b405b5f9d` 三平台綠。之後兩次追平 gyo2（`c0b6f274a`、`225785b86`，L1 都綠）。理由：gyo2 在 ClientTests.cpp 加了案、#523 改了 `DepartureView`。主會話提醒：merge-tree 乾淨就夠，只有衝突或改動碰到本 PR 這一層時才再合。
- 第三次（`47d797272`，帶進 #474）的 L1 run 49980072984：macOS 兩案、Windows 一案失敗，都是 #474 新加的翻找兩案，等不到「[E] 調べる」。
- 一開始照 corpse 案同類直接加了 `TurnTo`，沒有先重現。主會話要求先重現、查根因、把平台差異列進假設，才補做。
- 重現：只加負載重現不出來（12 份並行跑探針 36 次、兩案 16 份並行 48 次、整組 8 份並行 16 次）。逐幀記錄 Match 與 Sim 的 yaw：有 A／B 時，Client 先看到 π，約 4 幀後 Match 短暫變成 0，兩幀後回到 π。用 `HeldJobs` 扣住 asset 工作 60／150 幀後，`Shown()` 正好落在 0 的窗口，兩案確定性失敗；加 `TurnTo` 後通過。拿掉 A／B（engine 六檔換回 gyo2）時一路都是 0，不會不一致。
- 平台差異：差在載入速度（linux runner 載得快，窗口在 `Shown()` 前就過了），不是浮點或編譯器。
- 修正：兩案放置前 `TurnTo` +Z，判定不改。五點在宣告第 7 節末小節。產品競態多了「重生後 yaw 閃 0 約 2 tick」這個症狀，記在核准頁第 5 節。
- 突變：使用者決定突變和合併脫鉤（HANDOFF `-1217-mutation-decoupled`）。`pvp-i4u-search-holder`、`pvp-i4u-search-corpse-left-out` 跑到一半停掉，套著的突變已還原，交突變佇列卡。
- 修正後 L1 run 50001676289（`26b6c1043`）三平台綠。突變佇列卡回報 `dsf-517-search`：VALID，2/2 killed。
- 之後 gyo2 的 sync-diff 改到 net `Replication.hpp/.cpp`，碰到本 PR 這一層，再合一次（`c5a091a7e`，無衝突）。本機 110/110；net、world_time 突變目錄的 find 全部唯一。L1 run 50015697882 三平台綠。
- **規則對照**：該抓到的是合併前的核對（合併後的 L1），實際也是它抓到的。「重現 → 失敗的測試 → 修」這一步我跳過了，是主會話抓到的。
