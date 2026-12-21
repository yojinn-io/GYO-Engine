<!-- batch: v2-i4-net -->
# 事前宣告：跟隨中的實體的藏起與新實體的上限（`v8-arch-gyo2-i4-net`）

更新：2026-12-02（修訂 1：第 12 節 Q1–Q3 已定，三題都是 A）。Owner：net Module（GYO2 主會話開出的任務卡）。**狀態：動工前核准前（核准前不實作）**。作者 Opus 5.5／high（上段：net 的公開介面、複製協議的行為）。

- 開卡：使用者 2026-12-02 在主會話：「先把能排的機制層排上去，這些都是要做了。」
- 上層：背包 I4 統合（#413，`inventory-i4-integration-declaration.zh-Hant.md` 修訂 1，head `a703e440`）的 I4-net（統合裡的代號 `v8-arch-gyo2-inventory-i4-net`，本卡用 `v8-arch-gyo2-i4-net`，指同一批）。本份實作統合的契約 N1、N2，守 N3。I4 統合的動工前核准還沒給，但 Q1 已定（HANDOFF `v8-arch-gyo2-inventory-i4-q1-q3`）。
- 讀的程式：`gyo2` d522b479，與 #404 存檔批的分支 `claude/gyo2-save-loadout`（5cf6a114，還沒合併）。#404 改的是 `Replication.cpp` 的收的那一側（第 40 行附近與 1985 行以後）與 `Replication.hpp` 的 Client 訊息；本份要改的 `PeerView`、`ReplicateOut`、`PeerVisibility` 它沒碰，行號只差 3 行（`Replication.cpp`）。下面的行號都是 `gyo2` d522b479 的。

---

## 0. 用遊戲講（只是例子，不是理由）

- **例 1（N1）**：玩家 P 背著背包 B，B 裡有醫療包 M。`ItemIn` 登記成跟隨，所以 M 跟著 B、B 跟著 P：別的玩家看得到 P，就會收到 B 和 M。遊戲想讓別人看不到 M，現在沒有地方說——遊戲在 `PeerVisibility` 對 M 怎麼寫，net 都不讀。
- **例 2（N2）**：四個人同時打開一個裝了 200 件的箱子。200 件在同一個 tick 對四個 Peer 都變成「新看到」，每個 Peer 那一 tick 的結構更新多 200 個生成，整則用可靠通道送。值有每 tick 的預算，結構沒有。

改 net 的理由是機制本身（第 1 節），背包、翻找只是用到它的例子；隱身的人身上的件、只給隊友看的標記也是同一件事。

---

## 1. 為什麼要改（機制本身）

### 1.1 N1：作者對一般實體說得上話，對跟隨中的實體說不上話

- 一般實體：送不送由作者的 `PeerVisibility` 決定（`Replication.cpp:505` `Sees`）。
- 跟隨中的實體：`visible_[i] = follows_[i] || Sees(taken.id);`（`Replication.cpp:445`）。只要有跟隨的關係，作者的判斷就不讀（註解 `:420-428`，#393 Q-A1 (i)）；之後的不動點只看目標（`:448-473`）。
- `PeerVisibility::Hide` 在 `everything = true` 時沒有作用（`Replication.hpp:517-536`：`Sees` 是 `everything || 在 entities 裡`）。所以 `everything = true` 時，作者連一般實體也藏不了，只能改成白名單、每 tick 列出其他全部。

兩個不一致：(a) 同樣是「這個 Peer 不要收到這個實體」，一般實體能說、跟隨中的不能；(b) `Hide` 在一種模式有作用、在另一種沒有。

#393 的 Q-A1 (i) 要保護的是「**明寫給看**不覆蓋跟隨」（物品不會比持有者先到，#393 第 6.4 節）。它只要求跟隨中的實體**不能因為作者給看而先到**；沒有要求作者**不能藏**。往收緊的方向補，(i) 保護的性質不變。

### 1.2 N2：每 tick 新開始送的實體沒有上限

- 新看到的實體走結構更新（`Replication.cpp:654-800`）：每個實體一個生成，帶它全部的值（`:746-778`），整則一則、可靠通道（`:781`）。沒有上限。
- 值的預算（`ValueBytesPerTick`）跳過這一 tick 結構有變的實體（`:897`），只管值的變化（`:916-950`）。
- 可靠的一則太大或佇列滿時被拒，帳本不前進，下一 tick 整則重做（`:781`、`:804-807`，`reliableRejected`；上限 `Connection.hpp:72-74`）——尖峰不會被攤平，只會重來。
- 作者也攤平不了：跟隨的實體跟著目標一起出現（作者的判斷不讀），`everything = true` 時新生成的實體下一 tick 就送。

機制由 Engine 提供是使用者已定的（HANDOFF `v8-arch-gyo2-inventory-u4-search-budget` (2)「Engine 只提供機制——每 tick 每玩家新增可見物品的預算上限」）。

---

## 2. 前提表

| # | 前提 | 誰定的 | 掛在上面的決定 |
|---|---|---|---|
| P1 | Engine 只提供機制；替換得了的規則由作者選 | AGENTS §1.1 | N1、N2 都是作者選的開關，不設＝行為不變 |
| P2 | 跟隨：持有者看不到或不在 Client 時，跟隨的實體不送；明寫給看不覆蓋跟隨（Q-A1 (i)） | 使用者 `-net-relationship-approved` | N1 只往收緊方向；N2 選的時候先選目標 |
| P3 | 「物品不會比持有者先到」（#393 第 6.4 節） | 同上 | N2 延後持有者時，跟隨它的新實體也不送 |
| P4 | N1 的理由是機制不一致，玩法只當例子 | 使用者 `-inventory-i4-q1-q3`（Q1＝A） | 第 1.1 節 |
| P5 | 每 tick 每玩家新增可見的上限由 Engine 提供；翻出的時間與順序是遊戲規則 | 使用者 `-inventory-u4-search-budget` | N2 只管「新開始送」，不管翻找 |
| P6 | 相關性由作者每 tick 填 `PeerVisibility`（replicon 的 `ClientVisibility` 的形） | net 第 5 步（C-VIS1，已核准） | N1 擴充同一個結構，不換形 |
| P7 | 失去可見＝對那個 Peer 刪除（`WhileVisible`）；`Placed` 藏起照 `WhenHidden` | net 第 5 步、`-interact-door` | 被藏的跟隨實體照同一條路刪或藏起 |
| P8 | 值的預算用位元組、累積優先度、第一個一定放（lightyear 的累積的概念） | net 第 5 步（PR-2 設計審查 M3） | N2 照同一套做法 |
| P9 | 一則結構更新＝一次 commit，每個編號一 tick 一個淨結果 | 使用者 Q-E（#393 修訂 7） | N2 延後＝這一 tick 沒有那個編號的 op |
| P10 | 不改 `ItemIn` 的登記選項、不改協議版本以外的東西 | I4 統合 N3 | 第 6 節：兩項都不改 wire |
| P11 | 不為誤用加守衛；測試保護機制，只測 net 這一層 | AGENTS §3、`-tests-protect-mechanism-by-layer` | 第 8 節 |
| P12 | Q1–Q3 都是 A：`Hide` 三態、上限以位元組計、已在 Client 的實體改指的新實體不受上限 | 使用者「#415 照建議」（HANDOFF `v8-arch-gyo2-i4-net-q1-q3`） | 第 4.1、5.1、5.3 節；第 12 節 |

---

## 3. 參考實作

| 題目 | bevy_replicon | lightyear | Unity Netcode | GYO 取哪個 |
|---|---|---|---|---|
| 可見性的形 | 每個 client 一份 `ClientVisibility`，**只記有藏東西的實體**（`src/server/visibility/client_visibility.rs:15`、`:21`）；預設看得到 | 建在 replicon 上；room、手動可見性、`ReplicationTarget` 三者 **AND**（`crates/replication/replication/src/send.rs:197`） | relevancy 集合 | 照 replicon 加一份「藏起」的名單，和作者的判斷 AND（N1） |
| 階層成員能不能自己藏 | 沒有跟隨（階層只用來同一則送：`src/server/related_entities.rs:20-28`） | 成員繼承根的 rooms 與可見性；明寫的成員自己算（`visibility/room.rs:167-179` `RoomsOverridden`、`visibility/immediate.rs:223` `VisibilityOverridden`、`hierarchy.rs:494-500`），**能藏也能給看** | group 子項目繼承根，**不能單獨設**（`Documentation~/ghost-groups.md:25`） | 能藏、不能給看（**偏離** lightyear 的「給看」那一半，P2；**偏離** Unity 的「不能藏」，P4） |
| 新實體每 tick 的上限 | 沒有：優先度只管 mutation，插入、拿掉走 Updates（`src/server.rs:1326-1327`） | 在傳輸層用位元組的 token bucket 管全部封包（`crates/transport/transport/src/packet/priority_manager.rs:21-22`、`:195`），可靠的訊息留在佇列裡 | 新 ghost 和更新**共用一份每包位元組預算**（`Runtime/Snapshot/GhostSendSystem.cs:200` `DefaultSnapshotPacketSize`），新 ghost 的重要度可以乘大（`:180` `FirstSendImportanceMultiplier`、`:1572-1575`）；另有 CPU 的上限 `MaxSendChunks`（`:275`） | 位元組、累積優先度（Unity 的形；GYO 已有的值預算的做法）；和值的預算分開（第 5.4 節） |
| 延後的新實體 | — | 留在可靠通道的佇列（`send_reliable.rs`） | 這一包沒寫進去、下一包照重要度 | 這一 tick 不送那個編號，等下一 tick（P9） |

三家都沒有「每 tick 新實體」這個單獨的上限：lightyear 和 Unity 是一份位元組預算管全部，replicon 不管。GYO 的結構與值分在兩個通道（可靠／不可靠，同 replicon、lightyear），所以上限加在結構那一側（第 5.4 節）。

膠水量：N1 改 `PeerVisibility`（一個名單、兩個動詞的意思）與 `PeerView` 的進入點（一行）；N2 在 `ReplicateOut` 的結構迴圈前加選擇（約 150 行）與帳本的三個欄位。

---

## 4. N1 設計：作者能藏跟隨中的實體

### 4.1 `PeerVisibility` 的三態（Q1 已定 A）

每個實體對一個 Peer 有三種狀態：

| 狀態 | 怎麼來 | 一般實體 | 跟隨中的實體 |
|---|---|---|---|
| 給看 | `Show(e)` | 送 | 照跟隨（Q-A1 (i)，不因給看而先到） |
| 沒寫 | 兩個都沒呼叫 | `everything` 為真時送，否則不送 | 照跟隨 |
| 藏起 | `Hide(e)` | 不送 | **不送**（新） |

- `PeerVisibility` 多一個遞增的 `hidden`（被藏的實體）。`Show(e)`：放進 `entities`、從 `hidden` 拿掉。`Hide(e)`：從 `entities` 拿掉、放進 `hidden`。後呼叫的贏。
- `Sees(e)`＝不在 `hidden`，而且（`everything` 或在 `entities`）。多一個 `Hides(e)`＝在 `hidden`。
- `PeerView`：`visible_[i] = follows_[i] ? !Hides(id) : Sees(id)`（`Replication.cpp:445` 這一行）。其他不動。
- 沒有 `PeerVisibility` 的 Peer 看得到全部（照舊）。

### 4.2 為什麼這樣就「逐層」

`PeerView` 的不動點已經逐層算：跟隨的實體要每個跟隨的目標 `Visible` 而且在 Client（`Replication.cpp:448-473`）。被藏的實體 `Visible` 為假，所以：

- 套娃：藏背包 B → B 不送 → 跟隨 B 的 M 的目標不 `Visible` → M 也不送。
- 藏的是內層 M、外層 B 照送。
- 不跟隨、指著被藏實體的關係來源：照作者的 `whenTargetAbsent` 扣下（Q-A2 (a″)，原路）。
- 被藏的 `Placed` 實體：帳本迴圈的 `Placed` 分支讀 `view.Visible`（`:684`），送藏起（`WhenHidden`），不是拿掉全部元件。
- 跟隨的環上的實體（`FindFollowCycles`）照自己的 `Sees`，`hidden` 也算進去。
- 私人元件照舊看 `ShowPrivate`；整個實體被藏時什麼都不送。

### 4.3 不變的

- 「明寫給看不覆蓋跟隨」不變：`Show` 一個跟隨中的實體，持有者看不到時照樣不送（`[nr-follow-wins]` 照過）。
- 沒有任何實體被 `Hide` 的 World，每個 Peer 收到的位元組和現在相同（第 8 節 `[nr-hide-none-same]`）。
- 現在沒有任何呼叫者用 `Hide`（`git grep "\.Hide("`：engine、games、tests 都沒有；遊戲每 tick 新建一份 `PeerVisibility` 只用 `Show`，`PvpWorld.cpp:929-935`），改 `Hide` 的意思不改任何現有的判定。
- 作者的規則要照常算跟隨中的實體（net 頁第 15 節的限界）：照舊。

---

## 5. N2 設計：每個 Peer 每 tick 新開始送的實體有上限

### 5.1 開關

- `NetEntry::SpawnBytesPerTick(bytes)`（預設 0＝不限），和 `ValueBytesPerTick` 同一張表、同一種寫法（`Replication.hpp:764`）。伺服器每個 Peer 每 tick 套用同一個數。
- 單位：位元組（Q2 已定 A）。算的是那個實體的生成 op 的大小（編號、op、它全部的元件），和值的預算算法相同。

### 5.2 算哪些

- **算**：這一 tick 要對這個 Peer **生成**的實體（`StructureOp::Spawn`：Client 上本來沒有這個編號）。
- **不算**：附上（`Attach`，`Placed`：Client 已有那個實體）、替換（`Replace`：牽涉 `NetPlacedRecord` 的推進，延後會讓一個編號跨 tick 有兩份狀態）、改結構（`Change`）、刪除、藏起。
- Resync（Client 要求全部重送）與剛連上時，全部都是生成，所以也照上限攤開。

### 5.3 怎麼選

1. 先照現在的規則算一次 `PeerView`，得到這一 tick 要生成的候選（看得到、不在帳本裡、不是 `Placed`）。
2. 候選的位元組合計不超過上限 → 全送（和現在相同，不做下面的事）。
3. 超過 → 每個候選的分數＝累積的優先度（`PeerLedger::spawnWaiting`）＋權重（實體上的 `NetPriority::weight`，沒有時 1），由高到低、同分照編號，放進上限；**第一個一定放**（同值預算，保證每 tick 至少前進一個）。
4. **先目標後來源**（P3）：一個候選若有跟隨的關係（或預設 `WithholdEntity` 的關係），它的每個目標要已在 Client 或這一 tick 已被選上，才算這一輪的候選；目標被選上後它才進來。這樣選上的位元組不會浪費在「選上了但因目標沒到而送不出」的實體。
5. **例外（Q3 已定 A）**：已在 Client 的實體（在帳本裡）這一 tick 的關係指著一個新實體時，那個新實體不受上限、先算進用掉的位元組。否則已在的實體會因目標沒到被刪（跟隨或 `WithholdEntity`）、下一 tick 再生成。
6. 沒選上的當成**這一 tick 看不到**，再算一次 `PeerView`（第二次只在超過上限時才算）。所以跟隨它的實體、指著它的關係來源都照原本的規則（不送、扣下），不會比它先到。
7. 沒選上的分數存進 `spawnWaiting`（下一 tick 再加權重）；送出、或不再是候選（伺服器刪了、作者藏了、看不到了）就拿掉。

結果只看這一 tick 的快照、帳本、`NetPriority` 與上限，和 Peer、實體的先後無關（決定性）。

### 5.4 和值的預算分開

- 結構走可靠通道、值走不可靠通道；延後的值在 Client 上是「這份沒帶」（K3 寫 `NotSent`），延後的生成在 Client 上是「還沒出現」。兩件事的意思和通道都不同。
- 合成一份會改變已設 `ValueBytesPerTick` 的作者的行為（結構開始吃值的預算），違反「不設＝行為不變」。
- Unity 合成一份是因為它的新 ghost 和更新在同一個快照包裡（第 3 節）；GYO 的分法同 replicon、lightyear。

### 5.5 Client 與遊戲怎麼知道

- 等著的實體在那個 Client 上就是還沒出現（統合 N2 的契約）。**不加 wire**：沒生成的實體 Client 上沒有，K3 不需要 `NotSent`（那是給已在的實體的）。它到的時候照一般生成走（K3 寫 `Entered`）。
- 伺服器上：`PeerLedger` 多 `spawnWaiting`（累積的優先度；不在表裡＝沒在等）、`spawnsDeferred`（被延後的次數）、`longestSpawnWait`（最久連續等了幾 tick）。遊戲要知道「某件對某人還沒送到」時讀帳本（同值預算的 `waiting`）；net 不替遊戲決定怎麼辦。

### 5.6 範圍的限界

- 例外（第 5.3 節第 5 條）讓那一 tick 可能超過上限；超出量＝這一 tick 已在 Client 的實體改指的新實體，只在搬進「新出現的」持有者時發生。
- 改結構（`Change`）不限：已在的實體多一個元件、換一個關係，仍照現在一次送。
- 延後的新實體在 Client 上晚到，作者的規則（例：翻找的「已翻出」）在伺服器上已經算它看得到；這兩者的落差由遊戲讀 `spawnWaiting` 處理。
- 上限是每 tick 每 Peer 的同一個數；不做每個 Peer 各自的上限（值的預算也沒有）。

---

## 6. 協議與相容

- N1、N2 都只改伺服器怎麼選，不改 wire：`kNetProtocolVersion` 不變（`gyo2` 的 `Handshake.hpp:33` 是 5，#404 之後是 6）、協議雜湊不變（`PeerVisibility` 與上限都不進雜湊）。
- Client 端不改。舊的 Client 看到的只是「某些實體晚到、某些實體沒到」，這兩種今天已經會發生（可見性、跟隨）。
- 不改 `ItemIn` 的登記選項（統合 N3）；`Replicate<R>` 的 `options` 不加東西。

---

## 7. 要改的文件（核准後、和實作同一個 PR）

| 文件 | 改什麼 |
|---|---|
| `net.zh-Hant.md` 第 14 節 | `PeerVisibility` 的三態（`hidden`、`Hide` 的新意思、`Hides`）；新實體的上限（`SpawnBytesPerTick`、算哪些、先目標後來源、例外、計數）；範圍的限界 |
| `net.zh-Hant.md` 第 15 節、NT-11 (2) | 有效可見性：跟隨中的實體被藏時不送（往收緊方向）；Q-A1 (i) 的「給看不覆蓋跟隨」不變 |
| `net.zh-Hant.md` NT-1 的守衛清單 | 加本批的守衛與突變前綴 |
| `inventory-i4-integration-declaration.zh-Hant.md` | 不改（N1、N2 的契約照它；介面細節在本份）。若統合的 PR 先合併，第 9 節「N2 的計量單位…未確認」由主會話在 HANDOFF 指到本份 |
| `docs/dev_logs/` | 每一步一篇（`dev-log-per-batch`） |
| `docs/architecture/target/v2/scripts/net_mutations.json` | 第 8.3 節的突變 |

---

## 8. 判定、測試與突變

只測 net 這一層（MemoryLink 的 K1／K3 測試，ctest 的 `cpu` 標籤，L1 三平台會跑）。遊戲用它的接線由 I4-move、I4-search 確認。

### 8.1 N1（`tests/common/net/RelationshipReplicationTests.cpp`、`VisibilityTests.cpp`）

| 標記 | 做什麼 | 判定 |
|---|---|---|
| `[nr-hide-follower]` | 跟隨：H 看得到，作者 `Hide(I)`；之後 `Show(I)`；白名單與 `everything = true` 各一次 | `Hide` 期間 Client 沒有 I、有 H；`Show` 之後 I 同一個編號回來、`ItemIn{H}` 在 |
| `[nr-hide-nested]` | 三層：M 在 B、B 在 H，`Hide(B)` | Client 有 H，沒有 B、M；拿掉 `Hide` 後 B、M 一起回來 |
| `[nr-hide-inner]` | 同上，`Hide(M)` | Client 有 H、B，沒有 M |
| `[nr-hide-show-holder-hidden]` | `Show(I)`、H 看不到 | I 不送（Q-A1 (i) 不變；和 `[nr-follow-wins]` 同一件事，換成新的三態寫） |
| `[nr-hide-withholds]` | 不跟隨的關係來源 S 指著被藏的 I | 照 `whenTargetAbsent` 扣下（`relationshipsWithheld` 加一） |
| `[nr-hide-placed]` | 跟隨中的 `Placed` 實體被藏 | 送藏起（`NotReceiving`、`WhenHidden`），不是拿掉全部元件 |
| `[nr-hide-cycle]` | 跟隨的環上一個實體被藏 | 它不送；其他照各自的可見性 |
| `[nr-hide-none-same]` | 一個有跟隨、白名單、`everything`、`Placed` 的情境，不呼叫 `Hide`；有 `hidden` 的版本與改之前的程式各跑一次 | 每個 Peer 每 tick 的結構與值訊息位元組相同（和改之前的版本比；寫死的期望值在改之前產生） |
| `[nt-vis-hide-everything]` | `everything = true`、一般實體 `Hide(E)` | Client 沒有 E；其他照舊 |
| `[nt-vis-last-call-wins]` | 同一個實體 `Show` 後 `Hide`、`Hide` 後 `Show` | 後呼叫的贏 |
| `[nr-conservation]` 擴充 | 隨機的腳本多一種動作：隨機 `Hide`／`Show` 跟隨中的實體（K1、K3 各一組，固定種子） | 原本的守恆判定照過；另加「Client 上任何一幀沒有被藏的實體」 |

### 8.2 N2（新檔 `tests/common/net/SpawnBudgetTests.cpp`，新組 `net.spawn_budget`）

| 標記 | 做什麼 | 判定 |
|---|---|---|
| `[ns-cap]` | 一 tick 生成 100 個實體，上限約 10 個的大小 | 每 tick 生成 op 的位元組 ≤ 上限（第一個例外）；全部在 ⌈100/10⌉＋1 tick 內到；Client 不會多出伺服器沒有的 |
| `[ns-first-always]` | 上限比一個實體小 | 每 tick 剛好生成一個 |
| `[ns-priority]` | 權重 5 與 1 的兩群 | 權重大的先到；權重小的也在有限 tick 內到（累積） |
| `[ns-holder-first]` | H 與 20 個跟隨 H 的件同一 tick 新出現，上限約 3 個；另一組用不跟隨、`WithholdEntity` 的關係 | 任何一幀 Client 上沒有「件在、H 不在」；上限用在送得出的實體上 |
| `[ns-moved-into-new]` | 已在 Client 的 I 改跟隨這一 tick 新出現的 C，上限已滿 | C 同一 tick 到；Client 上 I 沒有被刪又生成（OnRemove／OnAdd 0） |
| `[ns-unlimited-same]` | 同一個情境，上限 0 與改之前的程式 | 結構訊息位元組相同 |
| `[ns-resync]` | Client 要求重送全部 | 重送照上限攤開，全部到齊 |
| `[ns-gone-while-waiting]` | 等著的實體在送出前被伺服器刪掉、或被作者藏起 | 它從來沒到；`spawnWaiting` 沒有它；沒有對它送刪除 |
| `[ns-placed-not-counted]` | `Placed` 的附上與替換和生成同一 tick | 附上與替換不算進上限、照舊同一 tick 送 |
| `[ns-k3]` | K3 的 Client，延後的實體晚到 | 到的那一刻寫 `Entered`；沒有 `NotSent`；Client 第 P 步的 `Digest` 等於 Match 的（`net.k3` 的比法） |
| `[nr-conservation]` 擴充 | 隨機腳本加一組有上限的（K1、K3 各一組） | 原本的守恆判定照過（「物品不會比持有者先到」在上限下也成立） |

### 8.3 突變（`net_mutations.json`；D184：每步只跑相關的）

新加（前綴 `nr-hide-`、`ns-`）：
- `nr-hide-follower-ignored`：`:445` 改回 `follows_[i] || Sees(...)` → `[nr-hide-follower]` 殺。
- `nr-hide-everything-ignored`：`Sees` 在 `everything` 時不看 `hidden` → `[nt-vis-hide-everything]` 殺。
- `nr-hide-keeps-shown`：`Hide` 不從 `entities` 拿掉 → `[nt-vis-last-call-wins]` 殺。
- `nr-show-keeps-hidden`：`Show` 不從 `hidden` 拿掉 → `[nr-hide-follower]` 的 `Show` 那一半殺。
- `ns-cap-ignored`：不檢查上限 → `[ns-cap]` 殺。
- `ns-first-not-sent`：拿掉「第一個一定放」→ `[ns-first-always]` 殺。
- `ns-priority-not-accumulated`、`ns-weight-ignored` → `[ns-priority]` 殺。
- `ns-target-order-ignored`：拿掉「先目標後來源」→ `[ns-holder-first]` 殺。
- `ns-second-view-skipped`：不算第二次 `PeerView` → `[ns-holder-first]`（件比 H 先到）殺。
- `ns-moved-into-new-capped`：拿掉第 5.3 節第 5 條的例外 → `[ns-moved-into-new]` 殺。
- `ns-waiting-not-cleared` → `[ns-gone-while-waiting]` 殺。

重跑的既有突變：find 落在改動範圍的（`PeerView` 的建構、`ReplicateOut` 的結構迴圈與值預算）與殺它的測試被改的（`nr-follow-*`、`nt-vis-*`、`nt-budget-*`、`nt-priority-*`；實作時照 json 的 find 列出確切名單）。完整的 net 突變在 PR 合併前背景跑一次（D184），在 Linux 上跑時照第 10 節的 docker 規定。

### 8.4 判定的變更

預期沒有：現有的測試不呼叫 `Hide`，上限預設 0。實作中若有既有判定要改，照「改判定的檢證」（守的性質、緩的面、緊的面、緩的性質是否由別的判定守著、證據位置）寫進 dev_log，交使用者。

---

## 9. 步驟、模型與檔位

```
I4-net（上段）
├─ 第 1 步  high｜N1：PeerVisibility 三態、PeerView 進入點、8.1 的測試與突變、net 頁第 14／15 節
├─ 第 2 步  high｜N2：SpawnBytesPerTick、選擇與第二次 PeerView、帳本欄位、8.2 的測試與突變、net 頁第 14 節
└─ 第 3 步  high｜審查與收口：設計審查、純粹 Code Review、相關突變重跑、dev_log、L1 三平台
```

| 步 | 上段／下段（根據） | 實作者 | 審查者 | 檢證者 | 純粹審查者 | 估計 |
|---|---|---|---|---|---|---|
| 1 | 上段（公開介面 `PeerVisibility`、可見性的判定） | Opus／high | Opus／high | Opus／high | — | 0.5～0.75 天 |
| 2 | 上段（複製協議的行為：結構更新的內容） | Opus／high | Opus／high | Opus／high | — | 1～1.25 天 |
| 3 | 上段（同上的收口） | Opus／high | Opus／high | Opus／high | Fable／high（navigator 的純粹 Code Review） | 0.5 天 |

合計 2～2.5 天（統合的估計 2～2.5 天）。實作者是本卡會話（Opus／high）；審查者、檢證者是子 Agent，起動前在本卡列出模型、檔位、種類、資料。

---

## 10. 依賴與驗證環境

- **#404 合併後才動工**：#404 改 `Replication.cpp`／`.hpp`（Client 訊息、第 3 條通道）。合併後本分支 fetch＋merge `origin/gyo2`（不 rebase、不 force push），對照第 6 節與行號再開工。
- I4-data 碰不同的檔（遊戲的資料與存檔），可以同時做。I4-move、I4-search 等本批合併。
- 驗收主要看 L1 三平台（`cpu|shader`）；本批的測試都是 `cpu`。network 標籤的測試不加。
- Linux 主機只經 `docker --context gyo-linux`、映像 `gyo-linux-toolchain:l1-20261112`；不 bind mount、不 `--privileged`、不用 host network／pid、不掛 docker.sock；資料只放 `gyo-i4-net-` 開頭的 named volume；不直接 SSH；不碰別人的映像、容器、volume；磁碟與資源在容器裡當場查。用不用 Linux 看使用者當時的指示。

---

## 11. 停止條件

1. 要改「明寫給看不覆蓋跟隨」（Q-A1 (i)），或要改 `ItemIn` 的登記選項、`Replicate<R>` 的 options → 停，交使用者（統合第 7 節第 4 條）。
2. 要改 wire、協議版本或協議雜湊 → 停（統合 N3）。
3. 要改 I4 統合 N1～N3 的形狀 → 停，回統合改、交使用者。
4. #404 合併後的 `Replication.cpp`／`.hpp` 和本份引用的不同（`PeerView`、結構迴圈、值預算、`PeerVisibility`）→ 停，對齊本份再開工。
5. 既有測試的判定要改 → 照第 8.4 節，交使用者。
6. 守恆測試的失敗要改 Kernel 才能修 → 停（Kernel 是上段，先問）。
7. 超過估計 1.5 倍，或單一問題查超過 2 小時 → 停，回報（`time-box-and-decision-gate`）。

---

## 12. 已定（Q1–Q3）

使用者 2026-12-02 在 side chat（「btw: 一件件來」）定，原話：「#415 照建議」。由主會話記錄（HANDOFF `v8-arch-gyo2-i4-net-q1-q3`，commit `5eda54a7`）。三題都是 A，理由照下面各表。這三題的決定不等於動工前核准；整份宣告由使用者在主會話核准後才動工。

| 題 | 定的 | 比過、沒選的 |
|---|---|---|
| Q1 作者怎麼說「藏」 | A：`Hide` 改成三態（沒寫、給看、藏起）；兩種模式都有效，跟隨中的實體也能藏 | B 加新動詞、`Hide` 不動；C 照 replicon 用過濾元件 |
| Q2 新實體上限的單位 | A：位元組，`SpawnBytesPerTick` | B 件數；C 位元組與件數兩個都給 |
| Q3 已在 Client 的實體改指這一 tick 才出現的新實體 | A：那個新實體不受上限，同一 tick 送出 | B 硬守上限（多一對刪除與生成） |

下面保留當時交使用者比的表（機制、取捨、證據）。

**Q1 N1 的介面：作者怎麼說「藏」**（第 4.1 節）—— 已定 A

| | 機制 | 取捨 |
|---|---|---|
| **A（已定）`Hide` 改成「藏起」，三態** | `PeerVisibility` 多 `hidden`；`Show`／`Hide` 後呼叫的贏；`Hide` 在兩種模式都有作用，跟隨中的實體也讀 `Hide` | 一個動詞補齊兩個不一致（第 1.1 節 (a)(b)）。改的是已核准的 `Hide` 的意思（白名單時多了「跟隨中的也藏」），但現在沒有任何呼叫者（第 4.3 節）。少的：沒有「回到沒寫」的動詞（遊戲每 tick 新建一份時用不到；要的話直接改欄位） |
| B 加一個新動詞（例：`Exclude`），`Hide` 不動 | `Hide` 照舊只改白名單（`everything` 時仍沒作用）；新的名單只負責「藏」 | 不改已核准的意思；但兩個「不要送」的動詞、`Hide` 在 `everything` 時沒作用的不一致留著 |
| C 照 replicon 的過濾元件 | 被藏的實體自己帶一個元件（例：`HiddenFrom{peers}`），net 讀它 | 換掉 C-VIS1 的形（每個 Peer 一份 → 每個實體一份），作者的規則要寫在兩個地方；這一題用不到 |

證據：`Replication.hpp:517-536`、`Replication.cpp:445`、`:505`；replicon `client_visibility.rs:15`、`:21`；lightyear `send.rs:197`。

**Q2 N2 的單位**（第 5.1 節；統合把它交給本批，三家都沒有單獨的「新實體上限」，所以交使用者）—— 已定 A

| | 機制 | 取捨 |
|---|---|---|
| **A（已定）位元組** `SpawnBytesPerTick` | 生成 op 的大小合計 | 管的是流量（使用者原話「預算控制（流量）」）；和 `ValueBytesPerTick`、lightyear 的 token bucket、Unity 的包大小同一種單位；大的實體（玩家）和小的（子彈盒）照實際大小算。Client 上建實體的成本和件數成正比，件大小差不多時兩者接近 |
| B 件數 `SpawnsPerTick` | 生成的實體個數 | 直接對應「每 tick 翻出 N 件」與 Client 建實體的成本；大小差很多的實體一樣算一個，流量不準 |
| C 兩個都給 | 先碰到哪個就停 | 兩種成本都管（Unity 也有位元組與 `MaxSendChunks` 兩種）；多一個開關、多一組測試與突變 |

證據：`Replication.cpp:781`、`:916-950`；Unity `GhostSendSystem.cs:200`、`:275`；lightyear `priority_manager.rs:21-22`；replicon `server.rs:1326-1327`。

**Q3 已在 Client 的實體改指一個「這一 tick 新出現、但被上限擋下」的實體時**（第 5.3 節第 5 條）—— 已定 A

| | 機制 | 取捨 |
|---|---|---|
| **A（已定）那個新實體不受上限** | 先算進用掉的位元組，同一 tick 送 | 上限不會讓已在 Client 的東西被刪又生成（OnRemove／OnAdd、K3 的 `Exited`／`Entered`）；那一 tick 可能超過上限（超出量＝已在的實體改指的新實體，第 5.6 節） |
| B 照上限 | 新實體等；已在的實體因目標不在被刪（跟隨或 `WithholdEntity`），下一 tick 再生成 | 上限是硬的；但多一對刪除與生成，例：把口袋裡的件放進剛出現的背包 |

證據：`Replication.cpp:448-473`（目標不在時跟隨的實體不送）；#393 第 6.4 節、Q-A2 (a″)。

### 12.1 本卡照源碼、命名規範、職責清單自己判的

- 名字：`hidden`、`Hides`、`SpawnBytesPerTick`、`spawnWaiting`、`spawnsDeferred`、`longestSpawnWait`、測試組 `net.spawn_budget`、標記 `[nr-hide-*]`／`[ns-*]`（照現有的 `Show`／`ShowPrivate`、`ValueBytesPerTick`、`waiting`／`valuesDeferred`／`longestWait`）。
- N2 和值的預算分開（第 5.4 節：通道與意思不同；合成會改已設 `ValueBytesPerTick` 的行為）。
- 只算生成，不算附上、替換、改結構（第 5.2 節）。
- 先目標後來源、延後＝這一 tick 看不到再算一次 `PeerView`（P3 直接推出）。
- 不加 wire、遊戲要知道時讀 `PeerLedger`（同值預算）。
- 不做每個 Peer 各自的上限（值的預算也沒有，沒有點名的需要）。

---

## 13. 檢查與核准

- 修訂 0：照卡片寫。
- 修訂 1（本稿）：第 12 節 Q1–Q3 移到「已定」（三題都是 A，使用者「#415 照建議」，HANDOFF `v8-arch-gyo2-i4-net-q1-q3`）；第 4.1、5.1、5.3、8.2、8.3 節的「建議」「選 A 時」改成已定。設計內容沒變。
- 敵對式檢查還沒做；要不要做、在核准前還是實作第 1 步前做，由主會話與使用者定。
- **動工前核准：還沒給**（整份由使用者在主會話核准）。
