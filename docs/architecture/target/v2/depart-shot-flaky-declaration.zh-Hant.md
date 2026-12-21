<!-- batch: v2-depart-shot-flaky -->
# 小宣告：`[pvp-depart-shot-plays]` 偶發失敗（任務卡「離場過場偶發」，2026-12-13）

批次代號：`v8-arch-gyo2-depart-shot-flaky`（上段：回歸／偶發缺陷；碰 net 的 clock sync＝時序）。
證據：主 checkout `build/evidence/v8-arch-gyo2-depart-shot-flaky/`（診斷碼 `diag.patch` 沒有進 repo）。

**核准（2026-12-13）**：主會話把「核准 A＋B（推薦），還是只核准 A」交給使用者，使用者回「照建議」→ A＋B 都核准，範圍＝本宣告（`8faac1df2`），停止條件照第 5 節（主會話 HANDOFF `v8-arch-gyo2-1213-depart-shot-fix-ab`）。

## 1. 重現方法與基準失敗率

- 對象：`object_fps_pvp.client` 的 `client: departure cutscene: multiplayer: seen late …`（`ClientTests.cpp:7672`），單一 test case 重複執行（`repeat.py`，每次逾時 300 s）。
- 本機（gyo2 `e0456d89c`）不加負載：**0/120**（20＋100）；#503 卡的 binary 同機 0/40。
- 本機 12 份平行（CPU 加壓）：**41/120 失敗（34 %）**（`loaded-12x10.txt`）。#503 卡當時的 4 過 1 敗，是機器上有其他會話在跑的狀態。
- 決定成敗的量（`lead-vs-result.txt`，共 240 次）：TapE 之後 Client 的輸入領先（Sim tick − Match tick）
  - 領先 ≥ 9：全過（199 次），E 的按下在 Match 被吃到。
  - 領先 ≤ 8：全敗（41 次，其中 8 有 1 次），E 的按下**從未到達 Match**（晚到的 slot 被丟，`late` 計數），所以沒有 `DepartureRecord`，120 幀內過場當然不會開始。和 120 幀夠不夠無關：過的那些都在 18～19 幀內開始。

## 2. 根因（假設 → 驗證 → 對照 → 推論）

測試的連線是 Match↔Client 各 8 個 Advance 的固定延遲。Client 的輸入要領先 Match 至少 8 tick 才來得及。

**主因（R1）：World 在 Generating 時 fixed step 不跑，但 `SyncClock` 照跑、已宣告 synced。**
- Client 的 Sim World 用 `StepsAfterGenerating()`（`PvpWorld.cpp:2432`）：地圖牆在資產執行緒建完之前 `RunFixedSteps` 不跑，那段時間被丟掉（`DiscardCause::NotDriven`）。
- `SyncClock`（`engine/modules/net/src/Replication.cpp:2281`）掛在 Main/Last，沒有這個條件；生成期間它照樣 jump、設 `synced=true`。
- 失敗樣本（`logs/fail-sync-trace.log`）：f=50 在生成中 jump 到領先 18，接著 f=50～65 Sim tick 停在 68；生成結束時領先只剩 3，誤差約 5 tick，小於 snap 門檻 10，只能以 5 % 加速追（約 100 幀）。負載下生成結束得晚（起點 tick 123～161），測試開始時還在追 → 領先 3～7 → 按下晚到被丟。
- 不加負載時生成在連線前就結束（f≤5），沒有這段落差。

**次因（R2）：第一次同步在還沒有 RTT 樣本時就做了。**
- f=37 第一次 jump 時 `rtt=0`；offset 的 EMA 用這個偏低 rtt/2（8 tick）的值當種子，之後以 α≈0.1 慢慢收斂。
- 結果：不加負載、測試開始時（約 f=85）餘裕是 0（`DIAG Q`：Match 收到的最新 slot＝當下消費的 tick，`logs/pass-converged-slack.log` 前段）；收斂後（約 f=130）remote 估計與實際差 1、領先 10～11、餘裕約 2 tick。設計的 `marginTicks=3` 在連線後的過渡期沒有實現，任何 1 tick 的晃動就會掉輸入。

**對照（lightyear，`~/Code/GitHome/lightyear` 736e1695）**
- `crates/core/sync/src/timeline/sync.rs:84-86`：取得 `handshake_pings`（預設 3，`:217` 附近）個延遲樣本之前不同步 → GYO 沒有這一步（R2 的來源）。
- `:91-93`：未 synced → Resync（jump）；`:258`：誤差 >`max_error_margin`(10) → Resync；其餘 speed adjust（與誤差成比例，最多 ×1.1；GYO 是固定 ×1.05）。GYO 的參數照搬。
- lightyear 沒有「World 生成中 fixed step 不跑」這個概念；它只在斷線時 `set_synced(false)`（`:361-368`）。所以 R1 是 GYO 自己的偏離（Generating＋`fixedStepConditions`）沒有接到 clock sync。

**推論**：這不是測試本身依賴不確定的東西，而是產品／引擎的真缺陷：真實 Client 載入較久時，畫面出來後的頭 1～2 秒，按鍵會在 Match 端被丟（按 E 沒反應、移動被拉回）。測試只是在固定延遲 8 下把它照出來。所以修在 net 的 clock sync，不改測試的等待幀數。

## 3. 修法（要動 Engine net Module 的時序，請核准）

- **A（必要，修 R1）**：`SyncClock` 看到這個 World 的 fixed step 沒被驅動（`TimeDiscarded` 的 `NotDriven`）時，把 sync 視為斷開（`synced=false`），下一次有驅動的幀 Resync（jump 到目標）。
  - 只對 `NotDriven`（World 自己選擇不走 tick）；`StepLimit`／`FrameLimit`（卡頓）維持 lightyear 的行為（>10 才 jump），不擴大。
  - 判準是通用的機制：「tick 沒有跟著時間走，clock sync 的前提就不成立」，不是 PvP 專用。
- **B（建議同一個 PR，修 R2）**：照 lightyear 的 handshake：`ClockSyncSettings` 加「同步前要的 RTT 樣本數」（預設 3），樣本不足時不 seed offset、不 jump、不設 synced。`Connection` 需要提供樣本數（現在只有 `haveRtt_`）。
  - 只做 A 也能讓本案穩定（過的那 199 次餘裕都是 0～2）；B 是把設計的 3 tick 餘裕在過渡期也做出來。若要縮小範圍，可以只做 A，B 記到〈後續小事〉。
- **測試**（先寫、先看它失敗）：
  - net 單元測試：client World 的 fixed step 被條件擋住 N 幀（已 synced 之後）→ 放開的第一幀 Resync，`|lastError| < deadband`。B：RTT 樣本 <3 時不 synced、不 jump。
  - client 測試（確定性重現，不靠負載）：延遲 8、用 `HeldJobs` 讓 Sim World 的生成拖到第一次同步之後，放開 → `Shown()` → E 的按下要到達 Match（照 `[pvp-interact-key-sent]` 的數法）。修之前必失敗。
  - 原本的 `[pvp-depart-shot-plays]` 不改。
- 不改：120 幀、重試、測試的等待；snap 門檻與 5 % 加速。

## 4. 驗證與次數

- 同一方法重跑：12 份平行 ×10＝120 次，要 0 失敗。統計：基準 34 %，若修好前的機率不變，120 次全過的機率是 0.66^120 ≈ 2×10⁻²²；即使只取不加負載的保守上限 5 %，0.95^120 ≈ 0.2 %。另跑不加負載 100 次。
- net、object_fps_pvp 的 ctest；L1 三平台綠。
- D184：跑 `net_mutations.json` 裡 find 落在 `SyncClock`／`Connection` RTT 的突變，加本批的新突變（拿掉 NotDriven 重置、拿掉樣本數門檻）。
- 若 B 讓既有 net 測試的判定要改（同步時機變晚），照五點寫「改判定的檢證」。

## 5. 估時與停止條件

- 估時：A＋測試 2 h；B＋測試 1.5 h；ctest、突變、120 次重跑 1.5 h；PR 與 L1 1 h。合計約 6 h（只做 A 約 4.5 h）。
- 停止條件：
  1. A 做完，加壓 120 次仍有失敗 → 停下回報（根因不完整）。
  2. B 讓 3 個以上既有測試的判定要改，或影響 Match 端／其他產品的同步行為 → 停下回報。
  3. 超過估時 1.5 倍（9 h）→ 停下回報。
- 不用 Linux 主機。

## 6. 實作紀錄（偏離、審查處置）

- **偏離宣告一處：A 不讀 `TimeDiscarded`，改讀 `FixedTime::pending`。** `TimeDiscarded(NotDriven)` 要到下一幀的 `AdvanceTime` 才發，恢復 step 的第一幀 `SyncClock` 會讀到上一幀的 NotDriven、再解除同步一次，晚一幀才 jump；那一幀的輸入照舊會遲到。`pending` 在同一幀的固定步那一段之後就知道。world_time 出具名判斷 `FixedStepSkipped(const FixedTime&)`（`TimeTypes.hpp`），`AdvanceTime` 記 `NotDriven` 與 `SyncClock` 共用同一個定義（設計審查審 1）。依賴「Main/Last 在 FixedMainLoop 之後」，寫在 `world-time.zh-Hant.md` 第 2 節的函式表（審 2）。
- **B**：`Connection::HasRtt()` 換成 `RttSamples()`（repo 內沒有其他使用者）；`ClockSyncSettings::handshakeSamples = 3`（lightyear `sync.rs:85`、預設 `:215`）。
- **測試**：net 三案（`[nt-clock-handshake]`、`[nt-clock-resume]`、生成中連線）、client 一案（`[pvp-interact-after-walls]`，`HeldJobs` 確定性重現）都先在修正前看到失敗。原本的 `[pvp-depart-shot-plays]`、120 幀都不改。
- **改判定**：沒有。`ClockTests.cpp` 第一案「等到第一次 jump」迴圈的上限 20→40 是等待上限、不是判定（判定的 7 項不變）；原因是 B 讓第一次同步多等 3 個 RTT 樣本（實測第 24 幀）。停止條件 2（3 個以上既有判定要改）沒有觸發。
- **設計審查**（Opus／high，`build/evidence/v8-arch-gyo2-depart-shot-flaky/design-review.md`）：設計合理、沒有 blocker。本批採用：具名判斷（原列記後續，改動小，本批做）、world-time 文件補讀者與 stage 先後、`Replication.hpp` 的 lightyear 措辭（`PredictionWindowWait` 保留 synced）與 `remoteTick` 的註解。記後續與交使用者定的，見合併前核准頁。
- **純淨 Code Review**（Opus／high；Fable 暫停中，`pure-code-review.md`）6 項：1（讀別的 Module 的交接欄位、stage 依賴）→ 具名判斷＋文件寫明 stage 先後（作者把固定步移到 Last 之後是 stage 契約，不加守衛）；2（handshake 分支沒清 `haveOffset`）→ 兩個「沒有估計」的分支合成一個重置；3（`FixedTime` 讀三次）→ 讀一次；4（飽和計數過度）→ 不改（計數做為機制、門檻由設定決定，飽和只有一行）；5（`std::optional<bool>` 三態參數）→ 改 `enum class ClientSteps`；6（client 案的前提沒有斷言）→ 迴圈後 `REQUIRE` 前提（Sim World 還在生成、RTT 已量到 ≥16 tick），和走哪條路徑無關；`Setup` 的位置參數是既有 helper，不在本批改。

## 7. 補記（2026-12-16）：L1 回歸與方向 1

- **經過**：L1 run 49133470513（`9a99a261d`）三平台 19 案失敗，碰到第 5 節停止條件 2，停下回報。使用者選方向 1（HANDOFF `v8-arch-gyo2-1216-517-direction-1`，「照建議，選 1」）：B 照做，寫死的等待假設改掉並附五點檢證；A 先查根因（時間盒 4 h），要改時間同步的行為或契約就停。
- **A 的根因**（dev_log 2026-12-16 節）：在測試的前提，不在 A。Client 在看到自機之前送出預設視角 0 的控制，舊時序下它會先到 Match，把重生點的 yaw（safehouse 是 π/2）蓋成 0；測試寫死「多人視角從 +Z 開始」。A 讓 Client 先看到自機、面向重生點（符合 `ReadControls`「新生命面向重生點」），依賴 +Z 的案就失敗。2026-12-08 目標案已為同一競態加了 `TurnTo`（`6925ed490`）。時間同步的行為與契約不改。
- **新估時與停止線**：原估 6 h，到 L1 回歸前約用了 6 h。追加：A 根因 1.5 h（時間盒 4 h 內）、測試修正 1 h、ctest／突變（pvp 73＋net 10＋world_time 9 條）與 L1 約 3～4 h（多半是機器時間）。合計約 12 h。停止線：(1) 修正後 L1 三平台仍有本 PR 造成的失敗 → 停下回報；(2) 突變有本批改動的測試造成的存活 → 停下回報；(3) 追加部分超過 8 h → 停下回報。

### 改判定的檢證（五點）

下表兩類沒改判定（`CHECK`／`REQUIRE` 的條件與訊息），改的是前提（放置前先轉視角）和等待（從哪裡開始數幀），照規則仍逐點寫。改了判定的只有 net 的一案，見下一小節。

| | `GateSession::Deploy`（world 8 案）、fists 的揮拳（client 1 案） | 放置前 `TurnTo` +Z（client 27 案：safehouse 系列、門、地上物品、背包、overhead） |
|---|---|---|
| 守的性質 | 按鍵到 Match 之後：計數、離場、腿結束、冷卻（不變） | 站在指定位置看向指定方向時：提示、焦點、名字與血條的顯示（不變） |
| 放寬的面 | 不再要求「按下後第 4 幀以內 Match 就吃到」。這原本只是 clock 領先量（舊估計偏低時是 4，B 之後穩定是 6）的副產品，不是測試要守的性質 | 不再在「重生點給的那一側」（pvp_arena 的 ±Z）跑，一律 +Z。±Z 是為了遷就初始視角，不是要測的性質 |
| 收緊的面 | 新增 `REQUIRE`：60 幀內 Match 跨過按鍵的 tick | 新增 `REQUIRE`：Sim 與 Match 的 yaw 都到 +Z |
| 放寬的性質由誰守 | 輸入準時到 Match：`[pvp-interact-key-sent]`、`[pvp-interact-after-walls]`，以及 net 的 `clock:*`（領先量、handshake） | 「新生命面向重生點」目前只有 `Controls::Face` 的單元層級，沒有 client 案守「加入時面向重生點」。這不是本批放寬造成的（舊測試反而依賴它被違反），記後續 |
| 根據與證據 | `l1-regression/README.zh-Hant.md`（按 E 時領先 6 對 4，兩者都在 deadband 內） | `order-A.txt`、`order-noA.txt`（轉向與 Face 的先後）、`yaw0-A.txt`（重生點改 0 時 11/12 通過） |

### 改判定的檢證：`clock: when the latency grows the speed goes up…`（net，突變 `nt-clock-speed-reversed` 找到）

- **經過**：D184 突變 net 10 條中 `nt-clock-speed-reversed`（落後時減速、超前時加速）是 `wrong_failure`：案仍失敗，但抓到它的是旁邊的 scale、jumps、error，不是 expect 指定的「落後要加速」。merge-base（`95a3d1daa`）的 net 程式上跑同一個突變 3 次，每次都由 expect 那條抓到（fastest=1，決定性）；本 PR 的 A／B 改了這案的時鐘軌跡：突變下先減速、snap、跑到超前後又被反向「加速」到 1.05，所以「600 幀內最快速度 > 1」守不住方向。不是本批改動的測試造成的（停止線 (2) 不適用），是判定本身不準，歸「契約要補」。
- **改法**：判定從「600 幀內最快速度 > 1」改成「延遲變大後第一次變速是加速」（`speedChanges` 第一次增加時的 `scale` > 1）。訊息與突變目錄不改。

| | 內容 |
|---|---|
| 守的性質 | net-module-declaration D-9：落後於目標的 Client 加速追上（方向） |
| 放寬的面 | 不再接受「之後某一刻到過 1.05」：先減速、後來才加速的時鐘原本會過，現在不過。沒有放寬的面 |
| 收緊的面 | 方向只看第一次變速，反向的時鐘不能靠之後的超前補過 |
| 放寬的性質由誰守 | 無放寬。追上後回到 1、不 jump、誤差 ≤2 的三條 CHECK 不變 |
| 根據與證據 | 實際程式：第一次變速 1.05，`clock:*` 5/5；突變：改後由 expect 抓到（dev_log 2026-12-16 節；`build/evidence/…/l1-regression/base-speed-reversed.txt`） |

### 改判定的檢證：合併 gyo2 後的三案（2026-12-17）

- **經過**：合併前對 origin/gyo2 核對，gyo2 從 merge-base `95a3d1daa` 之後又合了多個 PR。合進本分支（`8c575fbab`，沒有衝突）後跑 L1 run 49923994508：linux 綠，macOS 與 Windows 失敗；本機又找到 1 案。碰到第 5 節停止線 (1)，停下交主會話。主會話依 `v8-arch-gyo2-1216-517-direction-1` 判為同一類（讀到還沒定下的 yaw、固定幀數的等待），判定不改，在授權內，照備好的修正繼續。
- **三案**：
  - (a) gyo2 新案 `client: a corpse is prompted to search…`：讀 Match 的 yaw 時還是 Client 早送的 0，屍體放在 +Z 前方；之後視角到重生點 π，屍體在背後，提示空白（Windows）。
  - (b) gyo2 新案 `client: settings: the mouse sensitivity in force turns the view…`：`before` 讀到 Match 的 0，Client 從 π 轉 0.25，結果 -2.89159（＝π+0.25-2π）對期望 0.25（macOS、Windows）。
  - (c) 既有案 `client: the other player walks smoothly…` delay 13：本機 5/20 失敗（都是 moved 59/80，門檻 60）；engine 六檔換回 gyo2（拿掉 A／B）0/20。逐幀看，只有起步晚，之後每幀都動、中途不停。
- 下表沒改判定（`CHECK`／`REQUIRE` 的條件與訊息），改的是前提與等待，照規則逐點寫。

| | (a) 放置前 `TurnTo` +Z | (b) `before` 讀 Client 的視角 | (c) 從畫面上對方開始走才量 |
|---|---|---|---|
| 守的性質 | 看著屍體時的提示、搜索中的提示、拿掉該行時的空白（不變） | Match 的轉向＝滑鼠量 × 靈敏度，從 Client 的視角起算（不變） | 走路時每幀都顯示在新位置、落在最新確認狀態之後、送出的視角時間帶分數且不超過確認的 tick（不變） |
| 放寬的面 | 不再在「Match 當下的 yaw」那一側放屍體，一律 +Z（同第一小節的 `TurnTo`） | 不再要求 `Shown()` 時 Match 的 yaw 已等於 Client 的視角。那只是競態的副產品 | 起步延遲不算在量測窗口內。原本隱含「24＋20＝44 幀內開始走」，現在是 64 幀內 |
| 收緊的面 | 新增 `REQUIRE`：Sim 與 Match 的 yaw 都到 +Z | 無 | 新增 `REQUIRE`：64 幀內開始走。窗口全是走路的幀（實測 80/80，原本 59～75/80），中途停頓會更明顯 |
| 放寬的性質由誰守 | 同第一小節：「新生命面向重生點」沒有 client 案守，已記後續 | 既有 `client: … the mouse turns the view`（:641）也從 Client 的視角起算；`TurnTo` 的 `REQUIRE` 守 Sim 與 Match 會一致 | 見下 |
| 根據與證據 | L1 49923994508 log | 同左；-2.89159＋2π＝π＋0.25 | `merged-gyo2/start-frames.txt`、`README.zh-Hant.md` |

(c) 的起步延遲（主會話要求寫明）：

- **實測**（各 15 次，`start-frames.txt`）：從開始送走路輸入到畫面上對方開始動，有 A／B 時 delay 0 是 30～31 幀、delay 13 是 44～46 幀；拿掉 A／B 時是 19 幀、33～35 幀。A／B 讓起步晚約 11 幀（約 2.75 tick，4 幀一 tick），兩種延遲都一樣。不是先前回報的「1～2 幀」：1～2 幀只是超出舊門檻的部分，那次說錯了。
- **原因（推論）**：對方 Client 的輸入是給它自己下一個 tick 的，到 Match 後要等 Match 跑到那個 tick 才用。B 之後 Client 的領先穩定在 6 tick，舊時序是 4（2026-12-16 實測，`l1-regression/README.zh-Hant.md`），多 2 tick＝8 幀。其餘約 3 幀沒有拆開，未確認。
- **有沒有其他判定守著**：pvp 層沒有判定守「對方輸入到畫面」的上限。下層有：net 的 `clock:*` 守領先量與估計——`leadMin > 0`、穩定後誤差 ≤2 tick、`[nt-clock-remote]`（remote 估計離 Match ≤2 tick、RTT 5～10 tick）、`[nt-clock-handshake]`。領先量照 lightyear 由 RTT 與 jitter 算，變大是 B 讓第一次同步就知道 RTT 的結果（舊時序第一次同步時 RTT 還是 0，領先偏低、落在 deadband 內沒被拉回）。所以這 11 幀是領先量正確化的成本，不是插值變差。
- **上限 64 幀的來由**：實測最差 46 幀，加約 4 tick（16 幀）餘量。原本暫定的 600 沒有根據，已改。

### 改判定的檢證：再合 gyo2（#474）後的翻找兩案（2026-12-17）

- **經過**：之後又兩次追平 gyo2（`c0b6f274a`、`225785b86`），L1 都綠。第三次（`47d797272`，帶進 #474 背包 I4-ui）的 L1 run 49980072984 在 macOS 兩案、Windows 一案失敗，linux 綠：#474 新加的 `client: inventory: the search's column shows what was revealed…`、`client: inventory: a corpse searched shows its character's slots…` 都停在等「[E] 調べる」。gyo2 自己在 `f369fbec8` 的 L1 三平台綠。
- **重現**：本機只加負載（36 次、48 次、整組 16 次）重現不出來。用 `HeldJobs` 把 asset 工作扣住 60／150 幀（慢機器的載入），兩案每次都失敗；加 `TurnTo` 後每次都通過。
- **根因**（逐幀量測，`merged-gyo2-474/yaw-timeline.txt`）：有 A／B 時，Client 先看到重生點的 π；約 4 幀後 Match 的 yaw 短暫變成 0（Client 看到自己的玩家之前早送的視角 0 才到），再兩幀被 Client 的 π 蓋回。載入快時，這個窗口在 `Shown()` 之前就過了；載入慢時，ready 與 captured 緊接在看到玩家之後，`Shown()` 正好落在窗口裡。測試照讀到的 0 把人放在箱子的 −Z 側，之後 yaw 回到 π，人背對箱子，提示一直不出來。沒有 A／B 時，早送的 0 一定先到，Client 看到的就是 0，Match 和 Sim 一路都是 0，不會不一致。所以平台差異來自載入速度，linux 的 runner 載得快。(a) 上次寫的「讀到 Client 早送的 0」，指的就是這個窗口。
- 修法和 (a) 相同：放置前先 `TurnTo` +Z。判定不改。整檔掃過，在 `Shown()` 後沒先 `TurnTo` 就讀 Match yaw 的案，只剩這兩案。另外被掃到的兩案，一案讀的是 Client 自己的 yaw、取相對方向，一案是單機（Solo World，不經 ClockSync），都不屬這一類。

| | 翻找兩案：放置前 `TurnTo` +Z |
|---|---|
| 守的性質 | 搜索欄只顯示揭露的內容、拖進搜索中的背包是 Move、屍體欄按角色的格位顯示（不變） |
| 放寬的面 | 不再沿「`Shown()` 當下 Match 的 yaw」放人，一律 +Z |
| 收緊的面 | 新增 `REQUIRE`：Sim 與 Match 的 yaw 都到 +Z |
| 放寬的性質由誰守 | 這兩案本來就不守「`Shown()` 時 Match 的 yaw＝玩家視角」。重生後 Match 的 yaw 短暫閃成 0 約 2 tick，是 Client 在看到自己的玩家之前就送 present 的視角造成的產品競態（核准頁第 5 節）。目前沒有測試守，已記為後續；它多了一個可見的症狀：別人會看到剛重生的玩家朝向閃一下 |
| 根據與證據 | 主 checkout `build/evidence/v8-arch-gyo2-depart-shot-flaky/merged-gyo2-474/`（L1 log、`slowload-result.txt`、`yaw-timeline.txt`） |
