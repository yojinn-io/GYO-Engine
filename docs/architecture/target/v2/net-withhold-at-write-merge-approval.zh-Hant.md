# 合併前核准：伺服器訊息在寫入時排除還沒 ready 的 Peer（`v8-arch-gyo2-net-withhold-at-write`）

更新：2026-12-19。**狀態：實作完成；L1 見第 5 節。**

**要你定的事：沒有。** 動工前的兩件事（公開標頭、兩個既有案例改前提），主會話已經判了（宣告第 5、6 節）。

起因：健檢 H 收尾卡（#540）發現，Peer 就緒前寫進 `NetOutbox` 的伺服器訊息，就緒後仍會送給它，違反 `net.zh-Hant.md` 第 8 節的 Q3＝A。使用者 12-19 同意改程式。

範圍：`engine/modules/net`（`Replication.hpp` 加一個欄位，`Replication.cpp` 的寫入與取出）、net 的測試、突變清單、`net.zh-Hant.md` 第 8 節。wire、協議版本、協議雜湊都不變。

宣告：[net-withhold-at-write-declaration.zh-Hant.md](net-withhold-at-write-declaration.zh-Hant.md)（語義表在第 2 節，對照在第 3 節）。

---

## 1. 改了什麼

| 寫入時點 | 修正前 | 修正後 |
|---|---|---|
| 就緒前（含讀到 resync 的那一幀） | 取出時已 ready 就送 | 不送，計 withheld |
| `PeerReady` 那一幀起（含作者的補送） | 送 | 送 |
| 寫入時 ready、取出前 client World 換掉（epoch 變） | 送給新的 client World | 不送，計 withheld |

- `OutgoingServerMessage::readyAt{}`：寫入時 ready 的（連線、epoch）。
- `CollectServerMessage`：只對這些連線記 `readyAt`、hold。
- `ReplicateOut`：連線在 `readyAt` 裡、現在仍 ready、epoch 相同才送，其餘符合 `recipient` 的計 withheld。
- `serverMessagesLost` 只計寫入時 ready 的連線。

## 2. 測試

新案例（`ReplicationTests.cpp`）：

| 案例 | 判定 |
|---|---|
| written before its Peer is ready | `[nt-withheld-before-ready]` 送的＝`PeerReady` 那幀起寫的；`[nt-withheld-counted]` withheld＝之前寫的；client 收到的＝送的。每幀一步、半步一幀各跑一次 |
| written before a replaced client World's resync | `[nt-withheld-epoch]` 新 client World 收到的＝它的 `PeerReady` 那幀起寫的 |
| written while its Peer was ready, taken once it is not | `[nt-withheld-accounted]` 送的＋withheld＝寫的（測試直接送一則「要較舊世代、epoch 不變」的 resync） |

## 3. 判定的變更（改判定的檢證）

| # | 測試 | 修改前 | 修改後 | 守的性質 | 緩的面 | 緊的面 | 原本的性質由誰繼續守（突變確認） |
|---|---|---|---|---|---|---|---|
| 1 | B2「a server message written in a frame without a fixed step goes out with the next tick」 | Peer 存在就開始寫，斷言 40 則全送 | 讀到 `PeerReady` 起才寫，仍斷言 40 則全送 | 無步幀寫的訊息不丟、等下一個 tick 送 | ready 前寫的 2 則不再算進「全送」（照 Q3＝A 本來就不送） | 無 | 無步幀的性質仍由 B2 守：`nt-outbox-cleared-without-tick` 在修正後 **（結果待填）**。ready 前的不送由 `[nt-withheld-before-ready]` 守 |
| 2 | wg-g4 | 規則到 tick 15；「之後不再計 withheld」從 `ReplaceClient` 之前量 | 規則到 tick 40；從讀到 resync 之後量（同 `wg-g12`） | 不送給要舊 World 的 client World；要求之後恢復 | `ReplaceClient` 到讀到 resync 之間的計數不算「之後」 | 「之後的送達」要 ready 之後寫的訊息才成立，不再靠時間巧合 | 不送：`wg-paused-sends`、`wg-paused-message-sent`（find 照新程式改寫）**（結果待填）**；恢復：`nt-withheld-epoch-recorded-wrong` **（結果待填）** |

## 4. 突變

（待填）

## 5. 驗證

（待填）

## 6. 規則對照

- **該抓到的**：`net.zh-Hant.md` DI 4「之前寫的伺服器訊息不送、不留、計數」，以及守它的 `wg-g12`（World 世代閘門宣告修訂 2 的 G12，#527）。
  - `wg-g12` 量 withheld 的時點，是 `AskedGenerationOf` 有值之後；期望值從那個 withheld 推算出來。讀到 resync 那一幀寫的訊息，在修正前會被送出，所以期望值和缺陷一致，抓不到。
  - B2、wg-g4 的寫法也依賴這個缺陷（第 3 節）。
- **實際抓到的**：健檢 H 收尾卡為 `nt-outbox-taken-per-peer` 寫的新情境測試（`[nt-r1-neighbours]`）。寫的時候發現第二個 Peer 收到 2 則、照條文應是 1 則，交主會話。
- 教訓（只記，不加規則）：「不送」的判定，量的起點要放在條文定義的時點（寫入時），不要放在實作判斷的時點（取出時）。
