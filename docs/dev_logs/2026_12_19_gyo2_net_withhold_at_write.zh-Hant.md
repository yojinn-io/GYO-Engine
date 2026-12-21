<!-- batch: 2026_12_19_gyo2_net_withhold_at_write -->
# 2026-12-19 伺服器訊息在寫入時排除還沒 ready 的 Peer（`v8-arch-gyo2-net-withhold-at-write`）

Owner：任務卡「net 伺服器訊息就緒前排除（Q3=A）」（GYO2 主會話開）。分支 `claude/net-withhold-fix-d1bf31`，開向 `master`，基礎 `59df6e32c`（#539 搬 master 之後）。作者 Opus 5.5。宣告：[net-withhold-at-write-declaration.zh-Hant.md](../architecture/target/v2/net-withhold-at-write-declaration.zh-Hant.md)。核准頁：[net-withhold-at-write-merge-approval.zh-Hant.md](../architecture/target/v2/net-withhold-at-write-merge-approval.zh-Hant.md)。

## 前提

1. 健檢 H 收尾卡（#540）發現：Peer 就緒前寫進 `NetOutbox` 的伺服器訊息，就緒後仍會送給它，違反 `net.zh-Hant.md` 第 8 節的 Q3＝A（不送、不留、計 `serverMessagesWithheld`，作者在 `PeerReady` 補送）。
2. 使用者 12-19 同意開卡，方向：改程式符合 Q3＝A，不改規格。
3. 停止條件：規格有歧義、牽動 wire 或公開 API、估時超過 1.5 倍。

## 做了什麼

- **重現**：新案例在修正前失敗（宣告第 1 節）。每幀一步、半步一幀兩種情況，ready 前寫的 2 則都在 ready 後送出，withheld 是 0。client World 換掉之後，新 World 多收 1～2 則換掉之前寫的。作者在 `PeerReady` 補送時會重複收到，這個推論成立：多送的就是 `PeerReady` 那一幀之前寫的訊息。
- **對照**：
  - bevy_replicon：`exclude_client` 在寫入時點排除「連線晚於訊息」的 client，授權（`AuthorizedClient`）在送出時判。所以「已連上、還沒授權」的 client 會收到授權前寫的訊息，和修正前的 GYO 一樣。
  - lightyear：寫入時就解析目標，沒有 World 層的緩衝。
  - Q3＝A 比 replicon 嚴格，和 lightyear 同方向。
- **修法**：
  - `OutgoingServerMessage` 加 `readyConnections{}`：寫入時 ready 的（連線、epoch），連線 id 遞增（宣告時叫 `readyAt`，審查 M1 改名）。
  - `CollectServerMessage` 只對這些連線 hold。
  - `ReplicateOut` 取出時，連線在其中、現在仍 ready、epoch 相同才送，其餘符合 `recipient` 的計 withheld。
  - 共用的判斷抽成 `ReadyFor`。
- **語義的兩個變化**（主會話要求寫明）：
  1. 就緒那一幀（讀到 resync 的那一幀）寫的也不送：`PostUpdate` 早於 `ReplicateOut`，寫入時還沒 ready。`PeerReady` 那一幀起寫的才送，作者的補送正好接上。
  2. 寫入時 ready、取出前 client World 換掉（epoch 變）的，改成計 withheld。修正前會送給新的 client World。新的 client World 由它自己的 `PeerReady` 補送。
- **`serverMessagesLost`**：只計寫入時 ready 的連線。寫入時沒 ready 的訊息本來就不給那條連線，所以 World 換掉時不算 lost。
- **既有案例改前提**（主會話同意，這兩個是照缺陷寫的）：
  - B2：寫入者改成讀到 `PeerReady` 起才寫。
  - wg-g4：規則延到 tick 40；「之後不再計」的基準點改成讀到 resync 之後。
  - 原本守的性質用突變確認仍由它們守著（核准頁第 3 節）。
- **公開標頭**：主會話判「不算牽動公開 API」（宣告第 5 節）。新欄位有預設值。
- **純淨 Code Review**（Fable 5.2／high）：High 0、Medium 3、Low 6，沒有 bug。修了 M2（release 只對 hold 過的）、M3（`ReadyFor` 移到內部標頭 `src/ServerReady.hpp`，三處共用）、M1 的最小版（具名 `ReadyConnection`、`readyConnections`、`lower_bound`）、L1（文件寫明判定在 `CollectServerMessages` 收進 outbox 時）、L2（抽成 `ShareOf`）、L4（premise 改查 `ServerHost::EpochOf`）、L5 的一部分。M1 不改成 watermark：每則帶收件者的形狀和 replicon、lightyear 同型。逐條在核准頁第 5 節。
- **recipient**：補突變時發現，World 的伺服器訊息沒有任何測試用到 recipient（寫入時的 recipient 過濾的突變存活）。加了一個案例，兩側的過濾都由它守。

途中出過的錯：
- `wg-paused-message-sent` 的 find 落在這次改的行上，第一次跑突變時對不上。照新程式改寫 find，意思不變。
- 原本以為「`ready &&` 那一項」可以靠被拒的情境殺掉；讀程式發現被拒時 epoch 也會一起變，正常的 client 走不到。改成由測試直接送一則 resync 來造出這個狀態。

## 驗證

見核准頁第 4、5 節。#540 合併後 merge origin/master（`30cb3499d`，沒有衝突）重跑：`gyo_net_tests` 313/313，突變 13/13 killed（含 #540 版的 `nt-outbox-taken-per-peer`）。證據：主 checkout `build/evidence/v8-arch-gyo2-net-withhold-at-write/`。
