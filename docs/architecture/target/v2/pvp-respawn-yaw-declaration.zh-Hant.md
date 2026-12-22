<!-- batch: v8-product-pvp-respawn-yaw -->
# 宣告：加入與重生時面向重生點（`v8-product-pvp-respawn-yaw`）

2026-12-22，任務卡，作者 Opus 5.6／high。上層：主會話（架構師）。基底 master `1261d75b0`。**狀態：草稿，等重現；動工前未核准。**

種類：**功能**（遊戲層 `games/object_fps_pvp` 的缺陷修正），下段。目標：玩家加入與重生時，從第一個 tick 起就面向重生點，別人看不到閃動；之後的轉向照常。

證據標記：〔讀〕只讀過程式；〔跑〕實際跑過；〔紀錄〕以前的量測。**這一版沒有任何〔跑〕**：重現測試已寫好、還沒編譯（等 Mac 建置時段與使用者同意）。

## 1. 根因

Client 每一步都送 `present=1` 加目前的視角，不管這個視角屬不屬於現在這條命（`Controls::Take`，`src/present/Controls.cpp:97-102`）。權威端只看「活著而且 `present != 0`」，就用輸入的視角蓋掉身體的（`StepBody`，`src/world/PvpWorld.cpp:442-446`）。〔讀〕

```text
加入：Client 還沒看到自己的玩家 → 視角是預設的 0 → Match 的 yaw：重生點 → 0 → 重生點
      Client 端的玩家是新出現的 entity，之前沒有輸入紀錄可重算，yaw 仍是重生點
      → Face 對齊到重生點 → 之後送的視角蓋回來，所以只閃一下〔紀錄〕

重生：Match 在 tick T 寫入重生點（RespawnPlayers，PvpWorld.cpp:918 起）
      → T+1 起讀到的，是 Client 還沒看到新生命時送的「死前（或死亡中轉過）的視角」→ 蓋掉
      → Client 收到 T 的狀態，退回 T 再重算到現在；重算用的是同一批舊輸入（StateRollbackStrategy.cpp:327）
        → Client 自己的 yaw 也變成舊視角
      → ReadControls 看到新的 lives，呼叫 Face(body.yaw)（ClientWorld.cpp:652-660），但 body.yaw 已經是舊視角
      → 之後一直送舊視角：整條新生命都不面向重生點〔讀，待跑〕
```

**和 12-17 紀錄的差別**：

- 不是中間有改動造成的。`Take` 的 `present = true`、`Face` 的條件、`StepBody` 的條件都是 `812fb3ed7`、`4969b41fd`（2026-11-24 移植）就有，之後沒有改過邏輯（`git log -S`；`1fdbacbde` 只是搬檔）。
- 12-17 量的是**加入**（`Setup` 開場到 `Shown()`，`yaw-timeline.txt`；同目錄 README 也寫「Client 看到玩家前」），〈後續小事〉寫成「重生後」。真正的重生沒有量過，也沒有測試守。
- 加入時會「閃」，是 #517 修了 clock sync 之後才有的：之前早送的 0 一定先到，一路都是 0。

**影響範圍**〔讀〕：同一批舊輸入也帶俯仰角、移動、跳、開火、換彈、換武器，約一個來回延遲內會作用在新生命上。加入時俯仰角預設就是 0，看不出來。`expect` 有名單的 Match，開始前輸入不算數（`Playable`，`Sight.cpp:45`），所以加入的閃動只發生在已開始的 Match（中途加入、斷線重連、沒有名單）。單機走同一條輸入路徑；畫面和模擬之間隔了不只一步時也會發生。

## 2. 要使用者決定

**Q1：重生後面向哪裡？**

- **A（建議）：面向重生點。** 死前與死亡期間的視角都不帶進新生命；死亡期間滑鼠只轉死亡畫面的鏡頭。
- B：保留死亡時最後的視角（含死亡期間滑鼠轉的）。加入時仍面向重生點。

現有規則是 A，出處只有程式註解（`ClientWorld.cpp:652`「A new life of the own player (joined or respawned) faces its spawn.」、`ControlsState.hpp:26`，`812fb3ed7`）；移植前的產品也這樣做（`5d0a516cd` 的 `PvpApplication.cpp:318-323`）。沒有找到使用者明說的決定。
建議 A 的理由：地圖作者替每個重生點寫了 `yaw`，選 B 等於重生時不用它。選 B 時，玩家可能一重生就面對牆。
玩家看得到的差別：現在實際的行為預期接近 B〔待跑〕，選 A 之後會感覺到「重生時畫面轉向」。

## 3. 修法比較

| | A. Client 看到自己活著才送有效控制（建議） | B. Face 之前的控制不帶視角 | C. 權威端判斷控制屬於哪條命 |
|---|---|---|---|
| 做法 | 自己的玩家不在、已死、或視角還沒轉到這條命時，送中性輸入（`present=0`） | 移動照送，另外標明「沒有視角」 | C1 輸入帶 `lives`；C2 拿輸入已有的 `ViewTime` 比 `lifeTick` |
| 視角 | 修好 | 修好 | 修好 |
| 舊的移動、開火 | 一起擋掉 | 擋不掉 | 一起擋掉 |
| 斷線重連、同一條命 | 擋得住 | 擋得住 | C1 要先知道 `lives`；C2 擋不住（`lifeTick` 是舊的） |
| wire／Engine | 都不動 | 要多一個旗標，動 wire | C1 動 wire；C2 不動 wire，但重算時要有每一步的 `ViewTime`，現在沒有留，要動 Engine；還多等一段內插延遲 |
| 限制 | 重生秒數短於「來回延遲＋輸入領先量」時擋不住 | 同左 | 沒有這個限制 |

參考實作（`~/Code/GitHome`）：

- **lightyear**：輸入綁目標 entity（`InputTarget::Entity`，`crates/inputs/inputs/src/client.rs:386-403`）；Client 端還沒有那個 entity 就沒有東西可送。伺服器收到不認得的 entity 就丟掉（`server.rs:461-478`）。
- **Unity Netcode**：只替本機擁有、開了 `AutoCommandTarget` 的 ghost 送命令（`Runtime/Command/CommandSendSystem.cs:178`）；伺服器用 ghostId＋spawnTick 找對象，找不到就不套用（`CommandReceiveSystem.cs:355-375`）。
- 兩家的共同點：**輸入屬於某一個 entity，Client 沒看到它就不送**。A 對應這一點。GYO 的輸入屬於連線（`PeerInput`），重生沿用同一個 entity，所以「哪一條命」要由遊戲層補上。

選 A 的理由：它擋的是原因（控制屬於不存在或已結束的命），一次蓋住視角、移動、開火，而且用的是現有的中性輸入路徑（`step.locked`，`ClientWorld.cpp:729`）。限制：出貨的規則都是 3 秒；`rules/death_*.json` 寫到比延遲還短時才會碰到，屆時再做 C1。這個限制寫進程式註解。

## 4. 要改的檔（A）

- `src/client/ControlsState.hpp`、`src/client/ClientWorld.cpp`：`ReadControls` 記下「視角是不是屬於自己現在活著的這條命」；送出時不是就設 `step.locked`。約 10 行。
- `include/object_fps_pvp/present/Controls.hpp`：`locked` 的說明補上這個情況。約 3 行。
- `tests/object_fps_pvp/client/ClientTests.cpp`：第 5 節，約 140 行。`docs/mutations.json`：約 30 行。
- 合計約 190 行（增＋刪，不含本宣告）。不動 wire、不動 `engine/**`、不動資料檔。
- 和別的 PR：`yojinn-io/GYO-Engine#592` 也動 `ReadControls` 與 `ControlsState.hpp`（加 `discardPressed`），位置不同；`#591` 大改 `ClientWorld.cpp`，但沒動這幾處。本卡排在兩者之後合併，屆時跟上一次。

## 5. 測試與突變

- 新增兩案（`ClientTests.cpp`），每個 Match tick 都看 yaw、pitch：
  - **加入**：延遲 0／8 幀 × 正常／慢載入（扣住 asset 工作 60 幀）。
  - **重生**：延遲 0／8 幀 × 死前轉過視角／沒轉過／只在死亡期間動滑鼠；全程按住 W，新生命只能沿重生點的方向走。重生點刻意換成朝向相反的那一個，否則「沒轉過」看不出錯。
  - 兩案最後都確認之後仍能正常轉向。Q1 選 B 時，重生案的期望要改寫。
- 12-17 那 4 案的繞法：屍體提示、翻找兩案的 `TurnTo` 逐一拿掉（要人面向特定方向才成立的，保留並寫理由）；靈敏度案改回從 Match 的 yaw 量。用 `slowload.py` 扣 60／150 幀各跑一次，再各連跑 20 次，全過才算能拿掉。其他案的 `TurnTo` 是測試需要 +Z，不是繞這個缺陷，不動。
- 突變三條：不看「活著」、不看「是不是這條命」（視角沒轉到就放行）、送出時不設 `locked`。現有的 `pvp-stale-ignored`、`pvp-depart-input-not-locked` 的 `find` 不受影響。

## 6. 停止條件

- 重現的結果和第 1 節不符（加入不閃，或重生沒有停在舊視角）→ 停，改寫根因。
- 要動 wire 或 Engine 公開介面 → 停，交使用者。
- 超過 300 行（增＋刪）→ 停。
- 改了之後既有的 client 測試要改判定才過（第 5 節列的除外）→ 停。

## 7. 模型／檔位與時間盒

- 實作：Opus 5.6／high。設計審查、純淨 Code Review 各一次，Opus／high（遊戲層）。
- 查證時間盒 1.5 h，只計實際工作時間，等建置的時間扣掉。待開卡：無。
