<!-- batch: v8-product-pvp-respawn-yaw -->
# 宣告：加入與重生時面向重生點（`v8-product-pvp-respawn-yaw`）

2026-12-22，任務卡，作者 Opus 5.6／high。上層：主會話（架構師）。基底 master `1261d75b0`。**狀態：動工前已核准（主會話 2026-12-22，依據 `4235344a0`，照修法 A；附帶條件的結果見第 9 節）；修訂 1（2026-12-22，Q1-A，第 10 節）。**

種類：**功能**（遊戲層 `games/object_fps_pvp` 的缺陷修正），下段。目標：玩家加入與重生時，從第一個 tick 起就面向重生點，別人看不到閃動；之後的轉向照常。

證據標記：〔讀〕只讀過程式；〔跑〕在 master 的產品程式上實際跑過（Mac，`gyo_object_fps_pvp_client_tests`）；〔紀錄〕以前的量測。
輸出在主 checkout `build/evidence/v8-product-pvp-respawn-yaw/`（`repro-master-*.log`、`probe-join-*.txt`、探測程式 `probe.cpp.txt`）。

## 1. 根因

Client 每一步都送 `present=1` 加目前的視角，不管這個視角屬不屬於現在這條命（`Controls::Take`，`src/present/Controls.cpp:97-102`）。權威端只看「活著而且 `present != 0`」，就用輸入的視角蓋掉身體的（`StepBody`，`src/world/PvpWorld.cpp:442-446`）。

```text
加入：Client 還沒看到自己的玩家 → 視角是預設的 0 → 這些輸入到了 Match 就把重生點的 yaw 蓋成 0
      ├─ 0 到之前就看到玩家：Face 對齊到重生點，之後的視角蓋回來 → 閃 2 tick〔跑〕
      └─ 0 到之後才看到玩家：Face 對齊到 0 → 一直是 0〔跑：延遲 6、8 幀〕

重生：Match 在 tick T 寫入重生點（RespawnPlayers，PvpWorld.cpp:918 起）
      → T+1 讀到的，是 Client 還沒看到新生命時送的「死前（或死亡中轉過）的視角」→ 蓋掉
      → Client 收到 T 的狀態，退回 T 重算到現在，用的是同一批舊輸入（StateRollbackStrategy.cpp:327）
        → Client 自己的 yaw 也變成舊視角
      → ReadControls 看到新的 lives，呼叫 Face(body.yaw)（ClientWorld.cpp:652-660），但 body.yaw 已經是舊視角
      → 整條新生命都不面向重生點〔Match 端的結果是跑的；Client 端的經過是讀的〕
```

〔跑〕的數字：

- 加入，重生點 yaw π。延遲 0／正常、0／慢載入、8 幀／慢載入：各 2 tick 是 0。延遲 8 幀／正常載入：看到的 263 tick 裡 214 tick 是 0，到最後都沒回來。
- 重生，延遲 0／8 幀 × 死前轉過／沒轉過／只在死亡期間動滑鼠，6 組裡 5 組是紅的：重生後第 1 tick 就轉走，看到的 61 tick 裡 60 tick 都不對，轉到死前的視角，或死亡期間滑鼠轉出來的方向；俯仰角一起被帶走。按住 W 時，1 秒內往舊方向走了 2.8 m。
  沒紅的是「延遲 8 幀、沒轉過」：加入時的缺陷先把視角停在 0，換到的重生點 yaw 剛好也是 0，舊視角看不出來。修了加入之後，這一組才真的有在驗。

**和 12-17 紀錄的差別**：不是中間有改動造成的（`Take`、`Face`、`StepBody` 的條件在 2026-11-24 的 `812fb3ed7`、`4969b41fd` 就有，`git log -S`）。12-17 量的是**加入**，〈後續小事〉寫成「重生後」；重生沒有量過，也沒有測試守。那一列在本卡的 PR 改正。

**影響範圍**：俯仰角與移動〔跑〕；跳、開火、換彈、換武器走同一筆輸入〔讀〕。有名單的 Match 在開始前輸入不算數（`Playable`，`Sight.cpp:45`），所以加入的問題只發生在已開始的 Match（中途加入、斷線重連、沒有名單）。單機走同一條輸入路徑，畫面和模擬隔了不只一步時也會發生〔讀〕。

## 2. 已定：重生後面向重生點（Q1-A）

使用者 2026-12-22 決定（`v8-product-pvp-respawn-yaw-q1`，原話「照建議」）：重生後面向重生點，死前與死亡期間的視角都不帶進新生命。比過的 B 是保留死亡時最後的視角。死亡期間滑鼠仍然轉得動死亡畫面的鏡頭。
玩家看得到的差別：現在實際的行為是 B（第 1 節），改了之後重生時畫面會轉向重生點。

## 3. 修法比較

| | A. Client 看到自己活著才送有效控制（建議） | B. Face 之前的控制不帶視角 | C. 權威端判斷控制屬於哪條命 |
|---|---|---|---|
| 做法 | 自己的玩家不在、已死、或視角還沒轉到這條命時，送中性輸入（`present=0`） | 移動照送，另外標明「沒有視角」 | C1 輸入帶 `lives`；C2 拿輸入已有的 `ViewTime` 比 `lifeTick` |
| 視角 | 修好 | 修好 | 修好 |
| 舊的移動、開火 | 一起擋掉 | 擋不掉 | 一起擋掉 |
| 斷線重連、同一條命 | 擋得住 | 擋得住 | C1 要先知道 `lives`；C2 擋不住（`lifeTick` 是舊的） |
| wire／Engine | 都不動 | 要多一個旗標，動 wire | C1 動 wire；C2 不動 wire，但重算時要有每一步的 `ViewTime`，現在沒有留，要動 Engine；還多等一段內插延遲 |
| 限制 | 重生秒數很短時擋不住（第 3.1 節） | 同左 | 沒有這個限制 |

參考實作（`~/Code/GitHome`）：

- **lightyear**：輸入綁目標 entity（`InputTarget::Entity`，`crates/inputs/inputs/src/client.rs:386-403`）；Client 端還沒有那個 entity 就沒有東西可送。伺服器收到不認得的 entity 就丟掉（`server.rs:461-478`）。
- **Unity Netcode**：只替本機擁有、開了 `AutoCommandTarget` 的 ghost 送命令（`Runtime/Command/CommandSendSystem.cs:178`）；伺服器用 ghostId＋spawnTick 找對象，找不到就不套用（`CommandReceiveSystem.cs:355-375`）。
- 兩家的共同點：**輸入屬於某一個 entity，Client 沒看到它就不送**。A 對應這一點。GYO 的輸入屬於連線（`PeerInput`），重生沿用同一個 entity，所以「哪一條命」要由遊戲層補上。

選 A 的理由：它擋的是原因（控制屬於不存在或已結束的命），一次蓋住視角、移動、開火；送的是現有的中性輸入（空的 `StepInput`，`present=0`；修訂 2 前寫的是 `step.locked`），不加新的傳輸內容。

### 3.1 A 的限制：重生秒數比網路延遲還短

- **條件**：Client 要先看到死亡，中性輸入才會送出去；重生比第一筆中性輸入早到 Match，就還是會吃到舊輸入。所需時間約是「單程延遲＋輸入領先量」。實測（`fixA-boundary.txt`，領先量收斂之後量）：死亡到重生至少要 6／7／8／15／18／20 tick（單程延遲 0／1／2／4／6／8 幀），也就是約 0.10～0.33 秒。
- **作者的設定會不會碰到**：會。`rules/death_*.json` 的 `respawn.seconds` 接受任何正數。出貨的兩份都是 3 秒，網路正常時碰不到。
- **網路中斷時也會碰到**〔讀〕：Match 缺輸入就沿用上一筆，只清掉按下（`Replication.hpp:988-996`）。死亡期間上行中斷約 3 秒以上、又還沒到連線逾時的 10 秒（`match.json:9`），中性輸入到不了，重生後會面向舊視角並照舊的移動走，直到新的輸入到達。C1 也擋得住這種情況。
- **碰到時的樣子**：和現在一樣，那次重生面向舊視角，並帶一小段舊的移動。不會當掉，兩端也不會不一致。
- **怎麼處理**：
  - 本卡把這個限制寫在 `DeathRules::afterSeconds` 的註解（#591 前叫 `respawnSeconds`）。
  - 不在讀檔時設下限：界線由每個玩家的網路決定，寫死的數字會錯，也屬於擋誤用的守衛（AGENTS §3）。
  - 第一個要做「立刻重生」的產品規則出現時改做 C1（輸入帶 `lives`，動 wire）。登記在〈後續小事〉。

## 4. 要改的檔（A）

- `src/client/ControlsState.hpp`、`src/client/ClientWorld.cpp`：`ReadControls` 記下「視角是不是屬於自己現在活著的這條命」；送出時不是就送空的 `StepInput`（修訂 2）。約 10 行。
- `include/object_fps_pvp/sim/DeathRules.hpp`：第 3.1 節的限制，約 3 行註解（`#591` 也動這個檔）。
- `tests/object_fps_pvp/client/ClientTests.cpp`：第 5 節，約 145 行。`docs/mutations.json`：約 30 行。
- `rebuild-batch-plan.zh-Hant.md`：改正一列、加兩列。
- 合計約 200 行（增＋刪，不含本宣告）。不動 wire、不動 `engine/**`、不動資料檔。
- 和別的 PR：`yojinn-io/GYO-Engine#592` 也動 `ReadControls` 與 `ControlsState.hpp`（加 `discardPressed`），位置不同；`#591` 大改 `ClientWorld.cpp`，但沒動這幾處。本卡排在兩者之後合併，屆時跟上一次。

## 5. 測試與突變

- 新增兩案（`ClientTests.cpp`，已寫好，現在是紅的），每個 Match tick 都看 yaw、pitch：
  - **加入**：延遲 0／8 幀 × 正常／慢載入（扣住 asset 工作 60 幀）。
  - **重生**：延遲 0／8 幀 × 死前轉過視角／沒轉過／只在死亡期間動滑鼠；全程按住 W，新生命只能沿重生點的方向走。重生點刻意換成朝向相反的那一個，否則「沒轉過」看不出錯。
  - 兩案最後都確認之後仍能正常轉向。
- **開火**（核准條件 3）：死亡期間一直點左鍵，點到畫面看到新生命的前一幀，重生後不會射出殘留的一發；延遲 0／8 幀，另有一步三幀的一組。重生後仍按著的算「按住」，不算新的一次按下，沿用現在的規則：自動武器會繼續開火，非自動武器要放開再按。
- 12-17 那 4 案的繞法：屍體提示、翻找兩案的 `TurnTo` 逐一拿掉（要人面向特定方向才成立的，保留並寫理由）；靈敏度案改回從 Match 的 yaw 量。用 `slowload.py` 扣 60／150 幀各跑一次，再各連跑 20 次，全過才算能拿掉。其他案的 `TurnTo` 是測試需要 +Z，不是繞這個缺陷，不動。
- 突變三條：不看「活著」、沒看到自己就放行、送出時不問是誰的命。現有的 `pvp-stale-ignored`、`pvp-depart-input-not-locked` 的 `find` 不受影響。

## 6. 停止條件

- 做了 A，兩個新案仍有任何一組是紅的 → 停，根因沒找全。
- 要動 wire 或 Engine 公開介面 → 停，交使用者。
- 超過 300 行（增＋刪）→ 停。
- 改了之後既有的 client 測試要改判定才過（第 5 節列的除外）→ 停。

## 7. 模型／檔位

實作 Opus 5.6／high。設計審查、純淨 Code Review 各一次，Opus／high（遊戲層）。

## 8. 查到的另一件事（不在本卡修）

來回延遲大時，剛加入的 Client 會有一段時間看不到自己，也看不到別人〔跑〕：延遲 8 幀時約 2.5～3 秒（第 51～224 幀），延遲 12 幀（來回約 400 ms）時 400 幀內都沒出現。
原因：Client 的領先量超過 Engine 預設的回滾深度 20（`StateRollbackStrategy.hpp:38`），`Decide` 就放棄對齊（`context.Abandon`，`StateRollbackStrategy.cpp:207-209`），而權威的狀態與新的實體要靠對齊才會進入 World；領先量一降到 20 就出現（`probe-join-lead.txt`）。`object_fps_pvp` 沒有另設深度。

**影響比加入更大**〔跑〕：領先量超過深度的期間，Client 收不到任何權威更新，連自己死亡與重生都看不到。這時重生，A 擋不住：Client 以為舊的那條命還活著，照樣送舊控制，重生後仍面向舊視角（`fixA-1-join-respawn.log`、`fixA-1-trigger.log`、`fixA-probe-respawn-lead.txt`）。加入不受影響：看不到自己的期間送中性輸入，出現時面向重生點。

**領先量為什麼會到 29～30、之後降到 19**〔讀＋跑，`fixA-probe-lead.txt`〕，兩個原因都有：

- **刻意領先**：目標是「RTT/2＋4×jitter＋3 tick」（`ClockSyncSettings::marginTicks`，`Replication.cpp:3168`），收到的狀態又晚 RTT/2，所以領先量的穩定值約是 RTT＋3：延遲 8 幀是 19，延遲 12 幀是 27。RTT 超過約 17 tick（約 283 ms）就永遠超過 20，不會自己好。
- **對時還沒收斂**：第一個 RTT 樣本把偏差設成樣本的一半（`Connection.cpp:217`），`Jitter()` 再取一半（`Connection.hpp:218`），所以 4×jitter 一開始等於整個 RTT。首次對時在第 3 個樣本後就跳過去（`handshakeSamples`），多算了約 11 tick；約 20 幀後 jitter 就歸零，但誤差不到 `snapTicks` 10，不再跳，只用 1/1.05 倍速每 21 幀降 1 tick，約 3.5 秒才收斂。

重現：主 checkout `build/evidence/v8-product-pvp-respawn-yaw/repro-lead-over-depth.cpp.txt` 是不等領先量的兩案，貼進 `ClientTests.cpp` 就是失敗的測試（同目錄 `repro-lead-over-depth.md` 有步驟）；不放進測試組。
這件要動 Engine 的 net／rollback 或產品的設定，登記〈後續小事〉，要不要開卡由主會話定。

## 9. 核准條件的查核

- **`present=0` 沒有別的意思**〔讀〕：在 `1261d75b0`、`#591`、`#592` 三個版本查所有讀者，只有雜湊與編解碼、`StepBody`（轉向與移動）、`SwitchWeapons`（選武器）、`UseWeapons`（開火與換彈）。離席、斷線、閒置、復活、屍體、結算都不看它；`--idle-seconds` 看的是有沒有玩家。準備與出發的兩個按住旗標（`kHoldReady`、`kHoldReadyToGo`）照舊送出。
- **死亡期間還能做的事不走這筆輸入**〔讀〕：選單、暫停、頁面、略過過場直接讀 `ClientControls`；復活由 Match 計時，沒有按鍵要求；死亡鏡頭讀本機視角，滑鼠仍然轉得動。唯一的變化是死亡期間按 G 不再送出丟棄請求，Match 本來就會拒絕（`MoveItems.cpp:279`）。

## 10. 修訂 1：停止條件 1 觸發，測試補一個前提（Q1-A，主會話 2026-12-22）

- **觸發**：修法 A 寫好後，重生案延遲 0 的 3 組綠，延遲 8 幀的 3 組紅；開火案延遲 8 幀有 1 組紅。照第 6 節停下回報。
- **原因**：這幾組在剛加入時就讓玩家死亡，當時領先量 29 超過回滾深度 20，Client 看不到自己死亡（第 8 節）。
- **為什麼不是 A 漏了根因**：同一個延遲、同一份程式，只差死亡時的領先量（`fixA-probe-respawn-lead.txt`）：

```text
死亡時領先量 29：觀察到死後 130 tick，Client 一直顯示第一條命活著、present=1；Match 重生後第 1 tick 就被舊視角蓋掉
死亡時領先量 19：+8 tick 看到死亡 → +9 送 present=0 → +20 到 Match → +59 Match 重生，面向重生點
                → +67 看到新生命並轉向 → +68 送新視角 → +79 到 Match，全程沒有轉開
```

- **決定**：重生與開火兩案先等「Client 的領先量回到回滾深度以內」再讓玩家死亡。深度取 Engine 的值（`NetWorldLink::rollbackDepth`），等不到就失敗並印出領先量。這是新測試的前提，不是改既有判定。加入案不等。
- 第 8 節的缺陷留給後續的卡，登記在〈後續小事〉。

## 11. 修訂 2：送空的 `StepInput`，不借用 `locked`（審查後，2026-12-23）

設計審查與純淨 Code Review 都指出：借用 `locked` 時，看到新生命之前的按下要另外清一次（`ClientExchange::Merge` 只留最新的 `locked`，卻累加按下），規則散在兩處。改成 `Take()` 之後直接送空的 `StepInput`：

- `locked` 維持單一意思（已出發），`Controls.hpp` 不用改。
- 按下、移動、視角、蹲下一次清掉。玩家看得到的行為和修訂前相同：`present=0` 時視角與蹲下本來就沒人讀（`PvpWorld.cpp:442-458`），兩端的預測也不會因此不同（設計審查複查）。
- 修法 A 的做法、wire、Engine 都不變。

## 12. 跟上 master：死亡結束這一局的關卡（#591，2026-12-23）

#591 加了「死亡後不重生、這一局結束」（`AfterDeath::End`）、期限與單人多段。死亡到結算那段送空的 `StepInput` 不影響它〔讀〕：

- **死亡結束這一局、期限**：`JudgeRounds`（`RoundEnd.cpp`）只看生命狀態、`respawnTick`、期限與出發紀錄，不讀輸入。
- **撤離點**：活著才能使用（`Interaction.cpp:55`），活著時的輸入不變。
- **換到下一段**：`EndLeg` 讀的輸入只有 `kHoldReadyToGo`；它和 `kHoldReady` 都在清空之後才寫進去，死亡期間照舊送出。
- 第 3.1 節的限制只對會重生的關卡成立；死亡結束這一局的關卡沒有下一條命。
