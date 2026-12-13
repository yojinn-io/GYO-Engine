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
