<!-- batch: v2-net-withhold-at-write -->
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

- `OutgoingServerMessage::readyConnections{}`：寫入時 ready 的連線與 epoch（`ReadyConnection`），依連線 id 遞增。
- `CollectServerMessage`：只對這些連線記下、hold。
- `ReplicateOut`：每個 Peer 的分配抽成 `ShareOf`。連線在記下的名單裡、現在仍 ready、epoch 相同才送，其餘符合 `recipient` 的計 withheld；release 只對 hold 過的。
- ready 的判斷 `ReadyFor` 放在內部標頭 `src/ServerReady.hpp`，寫入、取出、發 `PeerReady`（`NetModule.cpp`）三處共用。
- `serverMessagesLost` 只計寫入時 ready 的連線。

## 2. 測試

新案例（`ReplicationTests.cpp`）：

| 案例 | 判定 |
|---|---|
| written before its Peer is ready | `[nt-withheld-before-ready]` 送的＝`PeerReady` 那幀起寫的；`[nt-withheld-counted]` withheld＝之前寫的；client 收到的＝送的。每幀一步、半步一幀各跑一次 |
| written before a replaced client World's resync | `[nt-withheld-epoch]` 新 client World 收到的＝它的 `PeerReady` 那幀起寫的 |
| written while its Peer was ready, taken once it is not | `[nt-withheld-accounted]` 送的＋withheld＝寫的（測試直接送一則「要較舊世代、epoch 不變」的 resync） |
| with a recipient（審查 L6 後加） | `[nt-recipient-only]` 給別人的不送也不計；`[nt-recipient-held]` 沒有步就換掉伺服器 World 時，`serverMessagesLost` 只算給這個 Peer 的 |

## 3. 判定的變更（改判定的檢證）

| # | 測試 | 修改前 | 修改後 | 守的性質 | 緩的面 | 緊的面 | 原本的性質由誰繼續守（突變確認） |
|---|---|---|---|---|---|---|---|
| 1 | B2「a server message written in a frame without a fixed step goes out with the next tick」 | Peer 存在就開始寫，斷言 40 則全送 | 讀到 `PeerReady` 起才寫，仍斷言 40 則全送 | 無步幀寫的訊息不丟、等下一個 tick 送 | ready 前寫的 2 則不再算進「全送」（照 Q3＝A 本來就不送） | 無 | 無步幀的性質仍由 B2 守：`nt-outbox-cleared-without-tick` 在修正後 killed。ready 前的不送由 `[nt-withheld-before-ready]` 守 |
| 2 | wg-g4 | 規則到 tick 15；「之後不再計 withheld」從 `ReplaceClient` 之前量 | 規則到 tick 40；從讀到 resync 之後量（同 `wg-g12`） | 不送給要舊 World 的 client World；要求之後恢復 | `ReplaceClient` 到讀到 resync 之間的計數不算「之後」 | 「之後的送達」要 ready 之後寫的訊息才成立，不再靠時間巧合 | 不送：`wg-paused-sends`、`wg-paused-sends` killed、`wg-paused-message-sent`（find 照新程式改寫）killed；恢復：`nt-withheld-epoch-recorded-wrong` killed（殺手 `[wg-g4-resumed]`） |

## 4. 突變

照 `-1217-mutation-principle`：只放改動行上的新突變、find 落在改動行上的、殺手測試被改過的。全部在本機 Mac（Intel，`core` preset）跑。審查修正後（`ShareOf`、`ReadyFor` 移位置）find 跟著新程式改寫，全部重跑：12 條 killed，`nt-outbox-taken-per-peer` 等 #540。#540 合併、merge origin/master（`30cb3499d`）之後，用 `net_mutations.json`（本批的突變已併入）把 13 條全部重跑：13/13 killed。

| 突變 | 種類 | 結果 |
|---|---|---|
| `nt-withheld-write-ignores-ready` | 新 | killed（`[nt-withheld-before-ready]`） |
| `nt-withheld-epoch-ignored` | 新 | killed（`[nt-withheld-epoch]`） |
| `nt-withheld-uncounted` | 新 | killed（`[nt-withheld-counted]`） |
| `nt-withheld-send-ignores-ready` | 新 | killed（`[nt-withheld-accounted]`） |
| `nt-withheld-epoch-recorded-wrong` | 新（第 3 節的確認） | killed（`[wg-g4-resumed]`） |
| `nt-outbox-cleared-without-tick` | 既有，殺手 B2 改過 | killed |
| `wg-paused-sends` | 既有，殺手 wg-g4 改過 | killed |
| `wg-paused-message-sent` | 既有，find 落在改動行 | 改寫 find（意思不變）。第一次是 wrong_failure：計數移到閘門之前，這條突變不再影響 `[wg-g4-counted]`，失敗在同一案例的 `[wg-g4-not-sent]`（結構送出、client 以 `NewerGeneration` 丟掉）。expect 照實際輸出改成 `wg\-g4\-not\-sent\|nch\-c11\-` 後 killed |
| `nt-withheld-write-recipient-ignored` | 新（審查後） | 第一次存活：World 的伺服器訊息沒有任何測試用到 recipient。補案例後 killed（`[nt-recipient-held]`） |
| `nt-withheld-share-recipient-ignored` | 新（審查後） | killed（`[nt-recipient-only]`） |
| `nt-ready-ignores-refusal` | 新（`ReadyFor` 移到內部標頭） | killed（`[wt-f1-refused]`） |
| `nt-peerready-ignores-generation` | 新（`NetModule.cpp` 改寫的那一行） | killed（`[wt-f1-refused]`） |
| `nt-outbox-taken-per-peer` | 既有，find 在同一函式 | 用 master（#540 前）的版本跑是 survived：這條本來就是健檢 H 的存活條目，#540 改寫了它的殺手。#540 合併後用它的新版（殺手 `[nt-r1-neighbours]`）重跑：killed |

- 不加：release 的條件。推論是等價突變：一次取出整個 outbox、release 有 0 下限，結果相同。
- 證據：`mutations-local.txt`、`mutations-local-rerun-wg-paused.txt`（審查前）；`mutations-local-after-review.txt`、`mutations-local-recipient.txt`（審查後）；目錄 `withhold_mutations.json`；#540 合併後：`mutations-local-after-540.txt`。

## 5. 驗證

- 本機（Mac Intel，`core` preset）：`gyo_net_tests` 審查前 311/311（`final-full-net.txt`），審查修正後 312/312（`final-full-net-after-review.txt`）。
- #540 的最新 `ScenarioTests.cpp`（`cf3b431d8`）在修正後 3/3 通過（`prototype-with-540-scenario.txt`）。
- 純淨 Code Review（`pure-code-reviewer`，Fable 5.2／high；範圍 `59df6e32c..f797235d3` 的兩個 Engine 檔與兩個測試檔）：High 0、Medium 3、Low 6，沒有看到 bug。報告在 `review-pure.md`。

| 指摘 | 處理 |
|---|---|
| M1 每則訊息帶收件清單、匿名 pair、線性查找、名字 | **最小修改**：具名 `ReadyConnection`、改名 `readyConnections`、`lower_bound`（`link.peers` 是 `std::map`，名單本來就遞增）。不改 watermark 或依幀分批：每則帶收件者的形狀和 replicon（每個 tick 的 excluded 集合）、lightyear（寫入時決定目標）同型，watermark 是自己的新設計；一幀的訊息數與人數在點名規模（約 400 實體、十數人）下成本小。watermark 抓到的「同 epoch 先失去再回到 ready」見下方後續 1 |
| M2 Hold／Release 不對稱 | **修**：release 只對 hold 過的連線。角落（寫入時沒 ready、沒有步、World 換掉）不算 lost 也不算 withheld：照 Q3＝A 那則本來就不屬於那條連線，不算 lost；withheld 在帳本上，帳本隨 World 結束。寫進 `net.zh-Hant.md` 第 8 節，不加測試 |
| M3 ready 判定散在三處 | **修**：`ReadyFor` 移到內部標頭，三處共用（不加 `ServerHost` 的成員：公開標頭）。測試的 `Withholds()` 不改（用到它的案例都沒有被拒）。兩份 ready 紀錄與兩個 epoch 來源是改動前就有的，見後續 1、2 |
| L1 判定在收集時 | **修文件**：`net.zh-Hant.md` 寫明「寫入時」＝`CollectServerMessages`（`PostUpdate`）收進 outbox 時，`PostUpdate` 之後寫的算下一幀 |
| L2 `ReplicateOut` 的內嵌分類 | **修**：抽成 `ShareOf`，`sending` 存索引 |
| L3 分兩處填、初始化寫法 | 不改：`readyConnections{}` 是主會話要求的預設值（現有的初始化寫法不會出現缺欄位的警告）；收件名單只有 `CollectServerMessage` 知道當時的 ready 狀態，template 不讀 ServerHost |
| L4 premise 檢查錯的值 | **修**：改查 `ServerHost::EpochOf` |
| L5 夾具重複、數字 | **部分修**：sampling 改具名常數。`ClientMessage(4, …)` 照同檔既有寫法（`Kind` 在 `.cpp` 內）；夾具共用與 `FramesUntil` 不在本批 |
| L6 沒有多 Peer、recipient | **recipient 補案例**：寫入時的 recipient 過濾的突變存活（沒有測試用到 recipient），加了「with a recipient」案例（第 2 節）。多 Peer 不加：逐連線的判定由 #540 的 `[nt-r1-neighbours]`（兩個 client，送出數等於就緒後寫的數）守 |

審查修正後：`gyo_net_tests` 312/312；突變重跑見第 4 節。
- L1 三平台：`ec0ac4808` 上手動觸發 run 50489338695，`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64` 都 success（`f797235d3` 的 run 50487808588 被較新的觸發取消）。merge #540 之後再跑一次（見下一項）。
- #540 合併後：merge origin/master（`30cb3499d`，沒有衝突）。`gyo_net_tests` 313/313（`final-full-net-after-540.txt`），#540 的 `scenario:*` 3/3；突變 13/13 killed，含 #540 版的 `nt-outbox-taken-per-peer`（第 4 節）。

## 6. 後續（交主會話判斷是否登記〈後續小事〉）

1. 「這條連線以哪個 epoch ready」有兩份紀錄：ServerHost 的 resync 狀態（收件與送出用）、`NetWorldLink::ready`（發 `PeerReady` 用，只在斷線時清）。同一個 epoch 先失去再回到 ready（client 送一則要較舊世代的 resync，再要回來）時，不會再發 `PeerReady`，作者不知道要補送中間被扣下的訊息。正常的 client 走不到（每個 client World 的 epoch 都不同）。改動前就有。
2. epoch 有兩個來源：收件判斷用 `ServerHost::EpochOf`，訊息標頭用 `PeerLedger::epoch`；ready 時兩者相等，由 `ReadClient` 各分支保證，沒有集中在一處。改動前就有。

## 7. 規則對照

- **該抓到的**：`net.zh-Hant.md` DI 4「之前寫的伺服器訊息不送、不留、計數」，以及守它的 `wg-g12`（World 世代閘門宣告修訂 2 的 G12，#527）。
  - `wg-g12` 量 withheld 的時點，是 `AskedGenerationOf` 有值之後；期望值從那個 withheld 推算出來。讀到 resync 那一幀寫的訊息，在修正前會被送出，所以期望值和缺陷一致，抓不到。
  - B2、wg-g4 的寫法也依賴這個缺陷（第 3 節）。
- **實際抓到的**：健檢 H 收尾卡為 `nt-outbox-taken-per-peer` 寫的新情境測試（`[nt-r1-neighbours]`）。寫的時候發現第二個 Peer 收到 2 則、照條文應是 1 則，交主會話。
- 教訓（只記，不加規則）：「不送」的判定，量的起點要放在條文定義的時點（寫入時），不要放在實作判斷的時點（取出時）。
