<!-- batch: v2-net-withhold-at-write -->
# 小宣告：伺服器訊息在寫入時排除還沒 ready 的 Peer（任務卡「net 伺服器訊息就緒前排除（Q3=A）」，2026-12-19）

批次代號：`v8-arch-gyo2-net-withhold-at-write`（上段：回歸修正，碰 net 的 Design Invariants（DI 4）與同步行為）。
**狀態：動工前已核准**（2026-12-19，主會話「宣告核准，可以照你列的順序動工」；第 5 節判「不算牽動公開 API」、第 6 節同意改前提）。
基準：origin/master `59df6e32c`（#539 搬進 master 後）。證據：主 checkout `build/evidence/v8-arch-gyo2-net-withhold-at-write/`。
由來：健檢 H 收尾卡（PR #540）的發現；使用者 12-19 同意開卡，方向「改程式符合 Q3＝A，不改規格」。

## 1. 重現（修正前失敗，已實測）

新案例（`ReplicationTests.cpp`，不動 #540 的案例）：伺服器從 Peer 存在起每幀寫一則 `DoorOpened`，記下每則的幀與 `PeerReady` 的幀。

| 案例 | 每幀一步 | 半步一幀（有無步幀） |
|---|---|---|
| ready 前寫的不送、計 withheld | 送 80／應 78；withheld 0／應 2 | 同左 |
| client World 換掉（epoch 變）後，新 World 只收它 `PeerReady` 那幀起寫的 | 收 61／應 60 | 收 62／應 60 |

證據：`before-fix-repro.txt`（HEAD `59df6e32c`＋`repro-test.patch`）。

**「作者照規格在 `PeerReady` 補送會重複收到」**：成立。上表多送的 2 則，就是 `PeerReady` 那幀之前寫的訊息。作者在 `PeerReady` 補送的，正是這段期間的狀態，所以會和它們重複。

## 2. 語義（修正後）

時點：伺服器在 `ReplicateOut`（`Main`／`Last`）讀到 resync、World facts 一致，那個 Peer 從這一刻起 ready；下一幀的 `ReceiveNet` 發 `PeerReady`。作者的伺服器訊息由 `CollectServerMessages`（`PostUpdate`）收進 `NetOutbox`；那一幀如果 tick 有動，同一幀的 `ReplicateOut` 就取出，沒動就留到下一個 tick。

| 寫入時點 | 修正前 | 修正後 |
|---|---|---|
| 就緒前（讀到 resync 的那幀以前） | 取出時已 ready 就送 → 違反「不留」 | 不送；取出時計 `serverMessagesWithheld` |
| 就緒那一幀（讀到 resync 的那幀；`PostUpdate` 早於 `Last`） | 同一幀取出，已 ready → 送 | 寫入時還沒 ready → 不送，計 withheld |
| `PeerReady` 那幀以後（含作者的補送） | 送 | 送（寫入時 ready、取出時仍 ready、epoch 相同） |
| 寫入時 ready，取出前 client World 換掉（epoch 變）或被拒 | 換 epoch：送給新的 client World；被拒：計 withheld | 都計 withheld（新 epoch 由它自己的 `PeerReady` 補送） |
| 寫入後才連上的 Peer | 計 withheld | 計 withheld（不變） |
| 連線範圍的訊息 | 不看 ready | 不變（不經 `NetOutbox`） |

- **ready 的判斷時點**：寫入時。取出時再判一次，兩個時點都 ready、而且 epoch 相同才送。
- **`serverMessagesWithheld` 的計數時點**：`ReplicateOut` 取出時，每則、每個符合 `recipient` 但不送的 Peer 加一。計數時點和修正前相同，換的是判斷。
- **`serverMessagesLost`**（2.6，連線層）：只計寫入時 ready 的連線。寫入時沒 ready 的訊息本來就不屬於那條連線，所以 World 換掉時不算 lost。

## 3. 對照

- **bevy_replicon**（`~/Code/GitHome/bevy_replicon` `d80c849`）：
  - 伺服器訊息按 tick 緩衝，`ServerTick` 有變才送（`src/server/message.rs:183-190`）。
  - client 連上時 `exclude_client`（`src/server.rs:258-261`），把它排除在既有緩衝之外（`src/shared/message/server_message/message_buffer.rs:51-56`）。這是寫入時點的排除。
  - 授權（`AuthorizedClient`，帶 `ClientTicks`，`src/server.rs:1298-1306`）則在送出時判（`message_buffer.rs:58-120`）。
  - 所以在 replicon 裡，「寫入前已連上、寫入後才授權」的 client 會收到。這和 GYO 修正前的行為相同。
- **lightyear**（`~/Code/GitHome/lightyear` `736e1695`）：
  - 送訊息時當場把目標解析成具體的 client（`crates/transport/messages/src/server.rs:49-64`），直接放進各 client 的 transport（`crates/transport/messages/src/multi.rs:32-57`）。
  - 沒有 World 層的緩衝：寫入時不在的 client 永遠收不到。這是寫入時點的判斷。
- **偏離**：GYO 的 `PeerReady` 對應 replicon 的授權，但 Q3＝A 要求「寫入時」判 ready，比 replicon 嚴格，和 lightyear「寫入時決定目標」同方向。
  - 理由：作者在 `PeerReady` 補送，所以 ready 之前寫的訊息再送一次就會重複（第 1 節）。
  - 膠水量：一個欄位、寫入時一次判斷。

## 4. 修法（原型已在本機跑過，未 commit：`prototype.patch`）

- `OutgoingServerMessage` 加一個欄位 `readyAt`：寫入時 ready 的（連線、epoch）。
- `CollectServerMessage` 寫入時只對 ready 的連線記 `readyAt`，並 `HoldServerMessage`。
- `ReplicateOut` 取出時：連線在 `readyAt`、現在仍 ready、epoch 相同才送，其他符合 `recipient` 的計 withheld。
  - `ReleaseServerMessage` 照舊對每個符合 `recipient` 的呼叫：一次取出整個 outbox，release 有 0 下限，結果相同。
- 新增內部函式 `ReadyFor`（`Replication.cpp` 的匿名 namespace），寫入與取出共用；`NetModule.cpp` 發 `PeerReady` 的判斷不動。
- 改動約 40 行：`Replication.hpp` +4、`Replication.cpp` 約 +35／−15。
- 原型結果：`gyo_net_tests` 310/310（`prototype-full-net.txt`），前提要改兩個既有案例（第 6 節）。
- #540 的最新 `ScenarioTests.cpp`（`cf3b431d8`，含 `nt-r1-neighbours`）在原型下 3/3 通過（`prototype-with-540-scenario.txt`）。

## 5. 要主會話判斷的一點（停止條件：公開 API）

- `OutgoingServerMessage` 在公開標頭 `engine/net/Replication.hpp`，是 Resource `NetOutbox` 的元素（`kInSummary = false`）。這次只**加**一個欄位：
  - 函式簽名不變。
  - wire 不變：協議版本、協議雜湊都不變。
  - 作者寫的程式不受影響（作者不讀也不寫 `NetOutbox`）。
- 任何修法都要在寫入時留下標記，標記只能放在 `NetOutbox` 或 `PeerLedger`，兩者都在這個公開標頭裡。
- 我的判斷：這不算「牽動公開 API」（加欄位、無簽名變更、Engine 從原始碼建置）。主會話判定算的話，停下轉交。
- **主會話判定（2026-12-19）：不算。** 理由：兩者放在公開標頭，是因為 `CollectServerMessages<M>` 是寫在標頭裡的 template，不是給作者的介面。新欄位要有預設值，讓現有的初始化寫法照舊可用（實作：`readyAt{}`）。
  - 查證（`git grep`，`games`、`tests`、`examples`、`tools`、`plugins`）：沒有任何程式碼建構或讀取 `OutgoingServerMessage`。`NetOutbox` 只出現兩次：`games/object_fps_pvp/include/object_fps_pvp/world/PvpWorld.hpp:475` 是註解；`tests/common/net/WorldGenerationTests.cpp:1248` 只讀 `messages.size()`。

## 6. 改判定的檢證（兩個既有案例的前提要改）

**(a) `replication: a server message written in a frame without a fixed step goes out with the next tick (B2)`**

- 守的性質：沒有固定步的那幀寫的伺服器訊息，下一個 tick 送出，一則不漏。
- 緩的面：寫入者原本從 Peer 存在就開始寫，其中 2 則寫在 ready 之前，現在照 Q3＝A 不送，「40 則全送」不再成立。改成從讀到 `PeerReady` 起才寫，仍是 40 則、仍是半步一幀。判定 `serverMessagesSent == 40` 不變。
- 緊的面：無。
- 緩掉的部分（ready 前寫的）由新案例 `[nt-withheld-before-ready]`、`[nt-withheld-counted]` 以等號判定。
- 證據：`prototype-full-net.txt`；修正前的值在 `before-fix-repro.txt`。

**(b) `replication: G4 … [wg-g4]`**

- 守的性質：伺服器 World 換掉後，對還在要舊 World 的 client World 什麼都不送；client World 換掉並要求新 World 後，不再計 withheld，之後的訊息送達。
- 失敗的原因：新伺服器 World 的規則到 tick 15 停。最後一則（tick 12 換門）剛好寫在讀到新 resync 的那一幀，是 ready 之前寫的，所以現在被扣下，之後沒有訊息可送。
- 改法：
  - 規則延到 tick 40，讓 ready 之後還有訊息。
  - 「不再計 withheld」的基準點，從 `ReplaceClient` 之前改成讀到 resync 之後（`gate.Withholds()` 變 false 的那幀，同 `wg-g12` 的量法）。
- 緩的面：基準點往後移，`ReplaceClient` 到讀到 resync 之間的計數不再算進「之後」。照 Q3＝A，這段期間本來就應該計。
- 緊的面：`> 0` 現在要 ready 之後寫的訊息才達成，不再靠時間巧合。
- 這段期間「不送」由同案例的 `[wg-g4-not-sent]` 與新案例的 `[nt-withheld-epoch]` 守。
- 證據：同上。

**原本守的性質仍由它們守著（主會話要求用突變確認，結果見核准頁第 3 節）**：
- B2「無步幀寫的訊息不送、等下一個 tick」：在修正後的程式上重跑既有的 `nt-outbox-cleared-without-tick`，殺手是 B2。
- wg-g4「不送給要舊 World 的 client World」：重跑既有的 `wg-paused-sends`、`wg-paused-message-sent`。後者的 find 落在這次改的行上，所以照新程式改寫 find，意思不變。
- wg-g4「要求之後恢復」：新增 `nt-withheld-epoch-recorded-wrong`（寫入時記錯 epoch，ready 之後一則也送不出），殺手指定 `[wg-g4-resumed]`。

其他既有案例不改判定。`wg-g12`（ready 前寫的不留）的期望值由 withheld 算出，修正後仍成立（已實測）。

## 7. 文件

- `net.zh-Hant.md`：
  - 第 8 節「伺服器只送給 ready 的 Peer」補時點：寫入時判 ready，取出時再判；epoch 變了也不送；`serverMessagesWithheld` 在取出時計。
  - 「World 結束時的計數」補一句：`serverMessagesLost` 只計寫入時 ready 的連線。
  - DI 4 本文已經寫了「之前寫的伺服器訊息不送、不留、計數」，不改；只在更新列記這次的修正。
  - 不加 RC：這不是限界，是程式沒照規格做。
- 核准頁、dev_log、HANDOFF 照慣例，和程式同一個 PR。

## 8. 突變（照 `-1217-mutation-principle`：只放改動行，本機跑）

| id | 改法 | 預期殺手 |
|---|---|---|
| `nt-withheld-write-ignores-ready` | 寫入時不判 ready（拿掉 `ReadyFor` 那行） | `[nt-withheld-before-ready]` |
| `nt-withheld-epoch-ignored` | 取出時不比 epoch | `[nt-withheld-epoch]` |
| `nt-withheld-uncounted` | 不送時不計 withheld | `[nt-withheld-counted]` |
| `nt-withheld-send-ignores-ready` | 取出時不再判 ready（只看 `readyAt`） | 新案例 `[nt-withheld-accounted]`（見下） |
| `nt-withheld-epoch-recorded-wrong` | 寫入時記的 epoch 加一 | `[wg-g4-resumed]`（第 6 節的確認） |

- `nt-withheld-send-ignores-ready`：正常的 client 被拒或換 World 時，epoch 也會一起變，所以走不到「ready 變 false、epoch 沒變」。這一項只影響計數（不 ready 的 Peer 之後一定 `continue`）。補了一個案例：測試從 client 的連線直接送一則「要較舊世代、epoch 不變」的 resync，斷言「每則給 Peer 的訊息不是送出就是計 withheld」（`[nt-withheld-accounted]`）。

- 不加：release 的條件。推論是等價突變：一次取出整個 outbox、release 有 0 下限，結果相同。
- #540 的 `nt-outbox-taken-per-peer`：改動不碰它的 find，在修正後的程式上再跑一次，確認仍被殺。

## 9. 審查與驗證

- 純淨 Code Review：Fable／high（`.claude/agents/pure-code-reviewer.md`，只給範圍；net 是機制）。
- L1 三平台綠燈。
- 本機：`gyo_net_tests` 全部、上面的突變。

## 10. 估時與停止條件

- 估時：已用約 2 h（調查、重現、原型）。剩下：實作定稿＋案例 0.5 h、突變 1 h、文件 1.5 h、審查與 L1 1 h。合計約 6 h。
- 停止條件：
  1. 主會話判第 5 節算「牽動公開 API」→ 停下轉交。
  2. 除了第 6 節的兩個，還有既有案例要改判定 → 停下。
  3. 超過 9 h → 停下回報。
- 依賴：#540 合併後，先 merge origin/master 再定稿；它的案例我不改。
