<!-- batch: old-architecture-target-v2 -->
# World 轉換協議（設計）

- **狀態**：設計。修訂 1（敵對檢查後，見第 10 節）。第 7 節 Q1～Q7 使用者 2026-12-18 已全部定案（HANDOFF `v8-arch-gyo2-1218-527-shrink-a-protocol`、`v8-arch-gyo2-1218-527-q1-where-generic`～`v8-arch-gyo2-1218-527-q7-announce-at-swap`，gyo2 `a936b10aa`）；定案寫回第 5、6、7 節。
- **開卡出處**：HANDOFF `v8-arch-gyo2-1218-527-patch-chain-to-harness` 之後，架構師（GYO2 重建主會話）開的任務卡。使用者原話（2026-12-18）：「先做一輪設計，產出『World 轉換協議』：對照 Unity Netcode、replicon、lightyear，列出 GYO2 哪些決定保留、哪些推翻。做完再決定 #527 要縮成什麼樣子。」；「你要找的不是單一方案，要處理的是全局決策」。
- **讀的程式版本**：gyo2 `cf1fe031d`；#527 分支 `origin/claude/gyo2-world-generation-gate-ce2799` head `6a308efb8`（只讀）。行號以 gyo2 為準；標「#527」的行號以 `6a308efb8` 為準。
- **作法**：ultracode。3 提案者（A 連線優先、B 資料形式與相容性優先、C 作者使用面優先）、1 統合者、1 敵對檢查者，都是 Opus/high。統合者抽查了根源前提與每家別家的關鍵行（第 2、3 節標「抽查」的），其餘引用標明來自提案。敵對檢查者只拿到本文件與使用者原話；它的指摘由任務卡抽查程式後修訂（第 10 節）。
- **不參考 master** 的網路算法、常數、數據（使用者 2026-11-20）。
- **沒有建置、沒有跑測試。** 行為的描述來自讀碼；推論處標「推論」。

---

## 0. 用遊戲講

例子只是例子，理由在第 2～4 節。

**安全屋 → 訓練場換段（世代 1 → 2）**

- 現在（#527）：Match 在安全屋的 World 裡對每個 Peer 送一次 `LegMovesOn`（「下一段是訓練場」），等 `NetOutbox` 空了才 `ReplaceWorld`。Client 同時收到 `LegMovesOn` 和 `ServerWorldReplaced{2}` 才換成訓練場的 Client World，再送 `Resync(2)`，伺服器才開始送整份。
- 本協議：Match 照舊 `ReplaceWorld`。訓練場的伺服器 World 在 prepare 拿到世代 2，但連線層要等它**換上那一刻**才對外說「現在是第 2 代」（W1），連同「去哪＝訓練場」（第 7 節 Q1 的兩種載體之一）。Client 的連線層記下「伺服器現在：第 2 代、訓練場」。安全屋的 Client World 什麼新資料都不收（閘門照舊），收到 `ServerWorldReplaced{2}`；照契約它必須被換掉，遊戲的跟隨 System 照「訓練場」建新的 Client World。新 World 的加入閘放行，送 `Resync(2)`，伺服器的 Peer 變成 ready、發 `PeerReady`，遊戲在這時送初始訊息，然後整份複製。`LegMovesOn`、`told`、「outbox 空了才換」都不要了。

**換段前一刻才連上的玩家（B-1）**

- 現在：他的 Peer 在安全屋 World 建出來，`LegMovesOn` 被放進那個 World 的帳本（`heldUntilAsked`），等他要求。Match 先換了 World，帳本連同 `LegMovesOn` 一起消失。他的 Client World 綁到第 2 代，卻照安全屋建（已重現：`build/evidence/v8-arch-gyo2-world-generation-gate/b1-failing-test.diff`，`told->legs == 0`）。
- 本協議：他的連線先收到「第 1 代、安全屋」，遊戲照它建了安全屋的 Client World。Match 換上訓練場後，他的連線又收到「第 2 代、訓練場」（W1 走有序可靠通道，丟了會重送）。遊戲的加入閘只放行「和自己建的段相符」的世代，所以安全屋的 Client World 不會要第 2 代；跟隨 System 照「訓練場」換一個 Client World，再加入。「去哪」從來不是要剛好在場才收得到的事件。

**半路加入**（Object_PvP 由 admission 拒絕新玩家，`-disconnect-rules`；合作類產品可以接受）

- 新連線 → Peer 建出來 → 「第 g 代、去哪」 → Client 建對的 World → `Resync` → `PeerReady` → 整份。和第一次連上、和換段逐步相同。

**斷線重連保座位**

- 重連是新連線、新 Client World（D-8）。走同一條路：拿到「現在第幾代、去哪」，就算斷線期間換過段，也直接建對的那一段。伺服器那邊 `PeerConnected(userId)` → 作者照 userId 接回座位（`Seats` 在 Product 層，照舊）→ `PeerReady` 時補送收據等初始訊息。

**同一段裡 Client 自己重建 World**（例：內容不合、`ContentMismatch` → `GameAgainOn`）

- 世代沒變，新的 Client World 送 `Resync(同一代, 新 epoch)`；伺服器重置帳本，**再發一次 `PeerReady`**，遊戲重送初始訊息。現況（s7-wip）這一步不發，初始訊息到不了新的 Client World。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在上面的決定 |
|---|---|---|
| Engine 只提供機制，替換得了的規則由作者選；既定值便利、不束縛作者 | AGENTS §1-1、§1-10 | 「去哪」的內容、世代變了之後換成什麼 Client World、加入閘自動或手動由作者定（4.8）；Q1 的推薦（通用載體）；`-1218-527-b1-follow-matchinfo` 的理由 |
| Kernel 的職責是 ECS；ECS 相關機制以 Bevy 生態為主參考，偏離要寫衝突點與膠水量 | AGENTS §1-2、使用者 2026-11-23 | 第 3 節；4.9 |
| World＝場景；單人一個 World、多人另一個；換段＝換 World | 使用者 2026-11-25（`-net-connect-target-user` 的過程，P5）；#414 D2 A1 | `ReplaceWorld` 換段；與 Bevy「一個 World＋State」的偏離（4.9）。**本協議保留** |
| 連線屬 Product，換 World 時連線可以留著；傳輸物件放 Product 一份的共用處 | net 宣告 D-3、P11（O-15）；`-net-connect-target-per-world` | 跨 World 沿用同一條連線；`Resync` |
| Peer 與 Player 分開；Peer 是實體，帶每收件者的帳本（P12）；拒絕把帳本放進傳輸表（D-3 (b)） | 使用者 2026-11-11；net 宣告 D-3 | NT-10；帳本壽命＝（連線 × World）。**本協議保留** |
| epoch＝第幾個 Client World，Client 永不從訊息拿 | 審查 B1、窄複查 R2 | 新帳本從連線層的 epoch 開始 |
| 重連一律是新連線＋新 Client World | net 宣告 D-8 | 重連與換段走同一條路 |
| 一個 Product 只有一個 World 有網路角色 | net 宣告 D-3、NT-E3 | 連線層的狀態交給「現在那個 World」讀 |
| 不做就地跟隨，Client 一律換 World | #527 Q2＝B（`-1216-approve-wave1`） | 一個 Client World 綁一個世代；契約「世代變了，Client World 必須換」（4.3） |
| 「連上」和「可以送了」分兩階段 | 使用者 2026-12-18（`-1218-527-q4-peer-ready`） | `PeerReady`（鍵改成伺服器 World × epoch，Q4） |
| 穩定版本優先：重大架構問題先完成穩定版本再重構，缺陷版要標明 | 使用者（記憶 `stable-version-first`） | 第 6 節選項 B 的依據 |
| 遊戲不在複製資料裡自己加計數；Engine 補接收端閘門 | 使用者 2026-12-10（`-1210-469-world-generation-a2`） | NT-13；拿掉 `legsPlayed` |
| 機制不走保守路線；有缺口的機制不先進主線 | 使用者 2026-11-15、12-01、12-13 | 不採「選用、預設照舊」；第 6 節的缺陷要標明 |
| 推翻決定時分清：(1) 那個決定只考慮功能、沒考慮全局機制；(2) 現在的方案為了功能在破壞架構 | 使用者 2026-12-18（`-1218-527-patch-chain-to-harness` 的原話） | 第 5 節每條的理由欄 |
| 不參考 master | 使用者 2026-11-20 | 全篇 |
| **參考，不是規則**：推翻的次數分不出好壞；分得出的是洞從哪裡來、往哪裡去，以及狀態放在哪一層（被拿掉的補時序狀態，都放在不擁有那份資訊的一層） | harness 卡的「GYO 決策紀錄」（PR #528，`046a9e2d2`，未合併）：`decision-record/README.zh-Hant.md` 3.1 X1、X2，3.3；#527 是 D41 | 4.1 判準；第 5 節「推翻」的讀法 |

---

## 2. 現況：根源前提的確認

### 2.1 每樣狀態放在哪一層（程式事實）

標「抽查」的是統合者自己打開檔案確認過的行。

| 狀態 | 層 | 換 World 時 | 出處 |
|---|---|---|---|
| `NetService`（Link、`ServerHost`、`ClientSession`） | **Product**（Product buffer） | 留著 | `NetModule.cpp:237`、`NetService.hpp:189-190`（抽查） |
| `Connection`（通道、可靠佇列、重送、RTT） | **連線層**（`ServerHost::Peer::connection`） | 留著 | `ServerHost.hpp:73-83`（抽查） |
| 伺服器世代 generation | **Product**（`NetService::generation_`） | 加一，**加的時點是新 World 的 prepare**，不是換上那一刻；伺服器 World 讀的「本世代」是這個 Product 層的值（#527 `Replication.cpp:803`），不是每個 World 各存一份 | `NetService.hpp:163`、`:192`；`NetModule.cpp:331`（`setup.Prepare`）、`:361`（抽查）；`Product.cpp:1021-1029`：BuildNewFirst 的 beforeSwap 在新 World 跑 schedule，`NetModule.cpp:108-116` 的註解寫明會跑到該 World 的 `ReceiveNet`（修訂 1 抽查） |
| 握手比對用的 facts | **連線層**（`ServerHost::facts_`） | 也在 prepare 換掉（`SetFacts(..., true)`），但每幀 `Send` 又以 `SetFacts(..., false)` 寫回當前 World 的（所以會自己恢復）；只在握手時比（`CompareFacts`），既有連線不再比 | `NetModule.cpp:378`、`:154`；`ServerHost.cpp:68`（抽查；`:154` 為修訂 1 抽查） |
| 每個封包標頭的世代、`ConnectAccepted::worldGeneration` | 連線層 | — | `PacketHeader.hpp:49-50`；`Handshake.hpp:110`；`ServerHost.cpp:155-157`（抽查） |
| Client World 計數（epoch 的來源） | **Product**（`clientWorlds_`） | 每個 Client World 在 prepare 加一 | `NetService.hpp:166`；`NetModule.cpp:369-370`（抽查） |
| 每條連線的 epoch（伺服器端） | **連線層**（`ServerHost::Peer::epoch`） | 留著；新帳本從它抄 | `ServerHost.hpp:77`；`NetModule.cpp:99-101`（抽查） |
| Client 要過的世代（#527） | **連線層**（`ServerHost::Peer::generation`） | 留著 | #527 `ServerHost.hpp:69-70`、`:82`；#527 `Replication.cpp:313`（抽查） |
| Client 端「連線知道的最新世代」 | **連線層**（`Accepted` 的世代與最新封包標頭取大） | 留著 | #527 `Replication.cpp:2303-2307`（抽查） |
| Peer 實體 | **World** | 舊的隨 World 消失；新 World 第一幀替每條連線重建，**再發一次 `PeerConnected`** | `NetModule.cpp:92-104`（抽查） |
| 帳本 `PeerLedger` | **World**（Peer 上） | 從空開始 | `NetModule.cpp:99-101`；`Replication.hpp:390-455` |
| `NetOutbox`（作者的伺服器訊息） | **World** Resource | 沒送出的隨 World 消失，不計數 | `Replication.hpp:277`；`NetModule.cpp:362`（抽查） |
| `NetInbox::early`（#530，NT-12 (7)） | **World** Resource | 消失（RC-NT26 已寫） | `Replication.hpp:294-309`（抽查） |
| `heldUntilAsked`（#527 X-15） | **World**（帳本內） | **消失、不計數**（B-1 的直接路徑） | #527 `Replication.hpp:417`；#527 `Replication.cpp:888-905`、`:1137`（抽查） |
| `NetReplicaState`（綁定的世代、epoch、`heldMessages`、#527 的 `waitingClientMessages`） | **World**（Client World） | 隨 Client World 換掉 | `NetModule.cpp:366-371`；#527 `Replication.hpp:483-485`、`:544`（抽查） |
| `ClockSync` | **World**（Client World）；RTT 在 `Connection` | 重設 | `NetModule.cpp:372`（抽查）；`Replication.cpp:2794-2820` |
| 遊戲：`Seats`、`ExpeditionProgress` | **Product**（`match_main` 的 `shared_ptr`） | 留著 | `PvpWorld.hpp:280`、`:311-316`；`match_main.cpp:308`、`:321`（提案引用） |
| 遊戲：「下一段」的告知 | **World**（`LegMovesOn`，World 範圍的一次性伺服器訊息） | 隨舊 World 消失 | #527 `PvpWorld.cpp:1469-1483`（`AnnounceLeg`）、`:2551-2554`（拿 outbox 空當「已告知」）（抽查） |
| 編排層的 `CarryOver` | net 沒有用 | — | `Setup.hpp:279`；只有 `Screens.cpp:430-436`（抽查） |

**另外看到的兩件（不在主線上，但協議要定規則）**

- `ReceiveInputs` 只比世代、不比 epoch：同一世代裡，舊 Client World 的輸入會被收下（`Replication.cpp:2574-2581`，抽查）。
- `SyncClock` 用 `RemoteStamp()` 的 tick，不看世代：伺服器換 World 後，仍綁在舊世代的 Client World 會照新伺服器 World 的 tick 對時（`Replication.cpp:2818-2820`，抽查）。新伺服器 World 的 tick 是否從 0 開始未查，影響大小未知。

### 2.2 判定：根源前提部分成立

**成立的部分**

- 帳本、`NetOutbox`、`NetInbox::early`、`heldUntilAsked`、Peer 實體、Client 的接收狀態都在 World 裡，換 World 時跟著重建或丟掉。
- `NetService`、`ServerHost`、`ClientSession`、`Connection` 屬 Product 層，跨 World 活著。

**不成立或要修正的部分**

1. **世代、epoch、要過的世代已經在連線層。** 主會話推論「要過的世代放在 World」不對：#527 已把它放進 `ServerHost`，Client 端「最新世代」也是連線層的值。
2. **帳本放在 World 本身不是問題。** 別家的帳本壽命也等於「在遊戲中」那一段，不等於連線：
   - Unity 的送出查詢要求 `NetworkStreamInGame`（`GhostSendSystem.cs:653-655`，抽查），連線不在查詢裡就把它的送出狀態 Dispose（`GhostSendSystem.cs:2320-2330`，抽查）。
   - replicon 的 `ClientTicks`、`Updates`、`Mutations` 是 `AuthorizedClient` 的 required components（`src/server.rs:1296-1306`，抽查）。
3. **「別家連線在 World 外」不精確。** 三家的連線也是 World 裡的實體（Unity `Documentation~/network-connection.md:3`，抽查；replicon `ConnectedClient`；lightyear link 實體）。replicon、lightyear 不換 World，換地圖是同一個 World 裡的 spawn／despawn。**Unity 有換 World 的正式路徑**（修訂 1，敵對檢查 B1）：`DriverMigrationSystem`「把傳輸的連線暫時留著、搬到另一個 World」，用途寫明是 lobby World 與 game World 之間沿用同一批連線（`Runtime/Connection/DriverMigrationSystem.cs:24-28`；`Documentation~/client-server-worlds.md:110-114`）。搬的是帶 `NetworkStreamConnection` 的整個實體（`DriverMigrationSystem.cs:113-116`、`:146-147` 的 `MoveEntitiesFrom`），所以連線實體上的元件（`NetworkStreamInGame`、RPC 緩衝）跟著走；新 World 的接收系統從 ticket 載回 driver 與 `NetworkId` 的配發狀態（`NetworkStreamReceiveSystem.cs:369-379`）。測試只驗 RPC 在搬遷前後照送、連線 id 不變（`Tests/Editor/WorldMigrationTests.cs:27-30`、`:170`）。ghost 的送出狀態在系統裡，新 World 的系統從空開始（推論，未逐行讀 `GhostSendSystem` 的遷移）；Unity 沒有世代的概念，誰在何時遷移、Client 該去哪由遊戲協調（未見 Engine 機制）。所以 GYO 的 `ReplaceWorld`＋連線留在 Product 層和 Unity 同形；差別是 GYO 用世代讓 Engine 知道「換了」，Unity 留給遊戲。

### 2.3 根源（改寫後）

把三份提案的根源分析合起來，根源是兩個決定疊在一起之後，**沒有人定義「跨 World 的東西」歸誰**：

- 「World＝場景、換段＝`ReplaceWorld`」（P5、#414 D2 A1）；
- 「每收件者的狀態放在 World 的 Peer 上」（P12、D-3）。

兩者都對，但合起來之後，需要跨過 World 邊界的資訊沒有正式的家，只能一塊一塊放：

| 代號 | 根源 | 說明 |
|---|---|---|
| R1 | **連線層只有裸世代號，沒有「伺服器現在在哪個 World」的狀態** | 「換了」是連線層的狀態（標頭世代），「換到哪」卻只能用 World 範圍的一次性事件送，而事件會隨送出它的 World 一起死（`LegMovesOn` → B-1） |
| R2 | **同一件 session 狀態拆在兩層，沒有一個擁有者** | 「要了哪一代」記在連線層（`ServerHost::Peer::generation`），等它的佇列卻在 World 層（`heldUntilAsked`）。要求活下來，佇列死了（X-15 → B-1） |
| R3 | **沒有「可以送了」的入口，只好把訊息留著等** | `PeerConnected` 在 Peer 建出來時發，那時 Peer 還沒要過世代。作者在 `PeerConnected` 送的訊息沒地方去，才有 `heldUntilAsked`（X-15）。`PeerReady`（12-18）出現後，留著就沒有理由 |
| R4 | **世代在 prepare 加一，不在換上那一刻；beforeSwap 會讓還沒換上的 World 碰連線層**（推論，未測） | BuildNewFirst 的 beforeSwap 在新 World 跑 schedule（`Product.cpp:1021-1029`），會跑到它的 `ReceiveNet`（替連線建 Peer、發事件）。beforeSwap 失敗時（`giveBack` 後舊 World 繼續跑），舊 World 讀到的 Product 層世代已是 g+1（#527 `Replication.cpp:803`）：Client 換 World 後要 g+1，舊 World 接受，把舊內容標成 g+1 送出——假換段＋內容錯配。facts 由每幀的 `Send` 寫回（`NetModule.cpp:154`），會自己恢復，世代不會。照 AGENTS §2-5，要先寫失敗的測試重現（T7） |

**和決策紀錄的對照**（參考）：決策紀錄把 D41 歸在 H3（自加的前提，「連線狀態放在 World 裡」標推論）、X1（補丁引出新洞：X-15 為修 X-13 加保留區，引出 B-1）、X2（補時序的狀態：`early`、`heldUntilAsked`、「outbox 空」當「已告知」）。本節的程式確認讓 H3 的推論更精確：世代、epoch、要過的世代已在連線層；放錯層的是等它們的佇列與「去哪」（R1、R2）。這也符合決策紀錄 3.1 X2 的讀法——被拿掉的狀態放在不擁有那份資訊的一層。

R1～R3 是 #527 補丁鏈的根；R4 是這次讀碼看到的相鄰問題，但本協議的「公告點」會碰到它，所以一起解（4.3）。

### 2.4 #527 補丁鏈各補丁對應到哪個根源

| 補丁 | 做什麼 | 對應根源 | 協議之後還要嗎 |
|---|---|---|---|
| #530 `NetInbox::early`（NT-12 (7)） | 比帳本新的 epoch 的 Client 訊息先保留，等 `Resync` | 不是 R1～R3：`Resync` 和 Client 訊息走不同通道、沒有先後 | 不要。【3】之後因果上不會發生（`-1218-527-remove-early`，已決定） |
| 【2】每個 Client World 一律明確 `Resync` | 加入一律由 Client 明說 | 不是補丁，是「加入」本身 | **要**：它就是 ready 的入口 |
| 【3】未綁定時不送 Client 訊息 | 留在 `waitingClientMessages` | 不是補丁：它在 World 層內部，壽命一致 | **要** |
| X-15 `heldUntilAsked` | 還沒要過世代的 Peer，伺服器訊息先留著 | R2、R3 | 不要。`PeerReady` 之前寫的丟並計數（replicon 同形） |
| 宣告第 6 節 `LegMovesOn`＋`told`＋outbox 空檢查 | 舊 World 先說「下一段」，全部交出才換 | R1；outbox 空檢查是遊戲去讀 net 的內部佇列推斷「已告知」（純淨 Code Review 第 5 項） | 不要。由 `ServerWorld` 狀態取代 |
| B-1 | 換段前一刻連上的 Client 跟不上 | R1＋R2 | 用手動加入閘的產品（Object_PvP）結構上不發生；只用自動加入閘的產品會先綁一次再換（多收一次整份，T5） |
| 12-18 `PeerReady` | 「可以送了」的事件 | R3 的正解 | **要，改鍵**：每（伺服器 World × epoch）一次（T4） |
| 12-18 照 `MatchInfo` 跟過去 | 綁定後看複製來的狀態補救 | R1 的局部補救 | 不要。原則（跟狀態、不跟事件）保留；來源改成連線層的「去哪」，綁定前就讀得到；配合手動加入閘，不必先綁錯一次 |

---

## 3. 別家怎麼做

| | Unity Netcode for Entities | bevy_replicon | lightyear（本機 `736e1695`） |
|---|---|---|---|
| 連線 | World 裡的實體，有 `NetworkStreamConnection`；關掉時實體被刪（`Documentation~/network-connection.md:3`，抽查） | `ConnectedClient` 實體，一個 App 一個 World | link 實體＋`Connected` |
| 在遊戲中／已授權 | `NetworkStreamInGame`：沒有它，伺服器不送快照、Client 不送 command，只處理 RPC。預設拿到 `NetworkId` 就自動加，可關掉 `AutomaticStateReplication` 改由遊戲用 RPC 協商後手動加（`Runtime/Connection/NetworkStreamConnectionComponent.cs:82-91`、`network-connection.md:10-12`，抽查） | `AuthorizedClient`：預設在 `ProtocolHash` 相符時插入，不符就斷線（`src/server.rs:269-293`，抽查）；可自訂（`src/lib.rs:556-563`，抽查）。帳本類是它的 required components（`src/server.rs:1296-1306`，抽查） | 送端 `ReplicationSender`：沒有它「連著、訊息照流，但不收複製」（`crates/replication/replication/src/send.rs:112-127`，抽查）。收端 `ReplicationReceiver`：拿掉時清 checkpoint、despawn 收到的實體（`Persistent` 除外）（`crates/replication/replication/src/client.rs:182-221`，抽查） |
| 帳本壽命 | ＝在遊戲中的期間（`GhostSendSystem.cs:2320-2330` Dispose，抽查） | ＝已授權的期間（required components） | ＝sender／receiver 存在的期間 |
| 暫停（讀圖） | 拿掉 `NetworkStreamInGame`，讀完再加回（`network-connection.md:12`，抽查） | 在 client 實體插 `Disabled`；恢復時補上新實體與最新值，中間值不補，**訊息不替暫停的 Client 排隊**（`src/lib.rs:566-576`，抽查） | 插拔 sender／receiver |
| 不受閘門管的訊息 | RPC | independent 訊息：不等複製、立刻送（`src/shared/message/server_message.rs:128-143`，抽查）；未授權時只收 independent（`src/lib.rs:558-560`，抽查） | 訊息本來就不受 sender 管 |
| 換地圖 | 兩條路：(a) 不換 World，載入／卸載 subscene；「讓每個 Client 載入某關」用 RPC（提案 B 引 `rpcs.md:22`、`ghost-spawning.md:195-205`，未抽查）。(b) **換 World、保留連線**：`DriverMigrationSystem` 把帶 `NetworkStreamConnection` 的實體（連同 `NetworkStreamInGame`、RPC 緩衝）搬到新 World（`DriverMigrationSystem.cs:24-28`、`:113-116`；`client-server-worlds.md:110-114`，修訂 1 抽查）；兩端各自遷移，沒有世代，由遊戲協調 | 不換 World：關卡是一般實體，或 Bevy `States`＋`DespawnOnExit`（`bevy/crates/bevy_state/src/state_scoped.rs:145`，抽查） | 同 replicon；沒找到專用機制 |
| 半路加入 | 新連線 → `NetworkId` → InGame → 整份，和一開始相同 | 新連線 → 授權 → 整份，相同 | 同 replicon |
| 「去哪」 | **事件**（遊戲的 RPC），但 RPC 佇列在連線實體上，換 World 時跟著搬 | **狀態**（同一個 World 的複製內容）；庫本身不管 | 同 replicon |

**lightyear 不是獨立的第二家。** 本機 lightyear 依賴 `bevy_replicon` 0.45.2（`lightyear/Cargo.toml:245`，抽查），複製建在 replicon 上。真正獨立的對照是 Unity 與 replicon 兩家。

**Unreal Seamless Travel、Source changelevel**：記憶、未查證。伺服器先叫 Client 旅行（URL 帶地圖名），NetDriver 與連線跨過渡地圖保留；Source 由 serverinfo 告知地圖名，signon 退回重走。兩者對新連線都在握手或第一批資料帶上「現在是哪張圖」。

**共同點**

1. 「連線」和「在遊戲中（收複製）」是兩個階段；讀圖時暫停的是第二階段。
2. 帳本的壽命＝在遊戲中的那一段，不是整條連線。
3. 有一類訊息不受在遊戲中的閘門管（Unity RPC、replicon independent、lightyear 訊息）。
4. 新世界的複製不寫進舊世界；每個收件者在新階段從空開始。
5. 對未就緒的對象，訊息不排隊（replicon 明寫；Unity 快照停送）。
6. **沒有一家讓「會被換掉的那一層」扛「去哪」**：Unity 換 World 時 RPC 佇列跟著連線實體搬（`DriverMigrationSystem.cs:113-116`），replicon 的關卡狀態在不換的 World 裡，Unreal／Source 放在握手（記憶、未查證）。

**分歧**

- 就緒由誰決定：Unity 預設自動、可改手動（兩端）；replicon 自動授權＋手動 `Disabled`（伺服器端）；lightyear 手動插拔（兩端各一個標記）。
- 「去哪」：Unity 是事件、replicon／lightyear 是狀態。
- 協議比對的時點：replicon 在授權（連上之後）；GYO 在握手；Unity 在傳輸層連上之後、拿到 `NetworkId` 之前，以 RPC 交換（`NetworkStreamReceiveSystem.cs:729`、`:855` 的 `RequestProtocolVersionHandshake`，敵對檢查 N14 引、未抽查）；Unity 遷移 World 後是否重比，未查。
- 換 World 的協調：Unity 留給遊戲（兩端各自遷移、手動處理 `NetworkStreamInGame`）；GYO 由世代讓 Engine 知道「換了」，並用閘門保證新世代不寫進舊 World。

**對 GYO 的含意**：GYO 和 Unity 一樣會換掉 World，「不會被換掉的那一層」只能是連線層。Unity 的答案是「連線實體連同它的 RPC 佇列一起搬」，相當於第 7 節 Q1 的 B（連線範圍的訊息）；「去哪」做成以世代為鍵的狀態（不論載體是 A 或 B），晚到也收斂。

---

## 4. 協議本身

### 4.1 判準（一條）

> **定案註記**（2026-12-18）：Q1＝B、Q5＝B。本節並列 Q1＝A／Q1＝B 兩種寫法的地方，以 Q1＝B（W1 只帶世代＋W5 連線範圍的訊息）為準，Q1＝A 的寫法留作比較；4.8 的跟隨 System 只在範例遊戲示範。

**一樣東西如果在換 World 之後仍然有意義，就放連線層；如果描述的是「這個 World 的內容送到了哪裡」，就放 World 層，隨 World 結束，結束時要計數，不能靜默。** 同一件事不拆在兩層。

### 4.2 層的劃分

| 層 | 擁有 | 生命週期 | 誰推動 |
|---|---|---|---|
| **L1 連線層**（`NetService`、`ServerHost`、`ClientSession`、`Connection`） | 握手與身分（userId、token、salt）、存活、通道與可靠佇列、RTT、connection id、丟棄計數、epoch 的計數。**伺服器「公告中的世代」**：連線層對外說的伺服器 World，只在換上那一刻推進（4.3）；標頭、facts、W1 都用它。**具名的 session 紀錄**（每條連線）：Client World 的 epoch、它最後一次要的世代（現有 `Peer::epoch`＋#527 `Peer::generation`，集中成一個具名結構）、**World 結束時的遺失計數**（舊 World 的 `NetOutbox` 沒送出的、`NetInbox` 沒交出的、Client World 換掉時 `waitingClientMessages` 留著的；作者從 `NetService` 讀，敵對檢查 S12）。**「去哪」的載體**：Q1＝A 時是公告附帶的描述位元組；Q1＝B 時是連線範圍的訊息佇列（第 7 節 Q1） | 連上 → 斷線（公告中的世代跟 Product） | 有網路角色、**已換上**的 World 的 `ReceiveNet`／`SendNet` |
| **L2 World 層：伺服器 World** | 自己的世代（prepare 時拿到，存在 World 內，不再讀 Product 層的「現在」）；Peer 實體＝「這條連線在這個 World 的在場」；`PeerLedger`、`PeerInput`、`PeerControls`、`PeerVisibility`；`NetOutbox`／`NetInbox`＝這個 World 的訊息；ready＝這條連線最後一次 `Resync` 要的是本 World 的世代，且帳本的 epoch＝那次 `Resync` 的 epoch | 這個（連線 × 伺服器 World） | 複製的 System |
| **L2 World 層：Client World** | `NetReplicaState`（綁定的世代、epoch、套用進度、`heldMessages`、`waitingClientMessages`）；`ClockSync` 的 offset；加入閘（預設自動、作者可改手動）；Q1＝A 時 `NetServerWorld`＝連線層公告的唯讀映像 | 這個 Client World | 複製的 System |
| **L3 作者** | 「去哪」的內容與 codec（Object_PvP：arena、team rules、stage）、何時 `ReplaceWorld`（兩端）、世代變了之後換成什麼 Client World、何時換、要不要手動放行加入、`PeerReady` 時送什麼、座位、admission、Loading 畫面、跨 World 要帶的遊戲狀態（`CarryOver` 或 Product 層物件） | — | 遊戲 |

`PeerLedger::epoch` 這類從連線層抄來的副本，實作時評估是否直接讀連線層（不是協議的必要條件）。

### 4.3 轉換的步驟與狀態

**伺服器：換 World 的兩個時點**

- **prepare**（`BuildNewFirst` 的新 World 建出、還沒換上）：新 World 拿到自己的世代 g+1，記在新 World 裡。連線層公告的仍是 g。**beforeSwap 期間新 World 的 net System 不碰連線層**：不替連線建 Peer、不送、不改 facts（現況會：`Product.cpp:1021-1029` 在新 World 跑 beforeSwap 的 schedule，`NetModule.cpp:108-116` 的註解寫明這種情況會跑到 `ReceiveNet`；世代在 prepare 就加一，`NetModule.cpp:361`、`NetService.hpp:163`）。
- **換上那一刻**（新 World 換上後的第一幀）：連線層公告 g+1——之後送出的標頭、facts、W1 都是 g+1；舊 World 的 Peer 隨它消失，舊 World 沒送出、沒交出的計入 session 紀錄的遺失計數。
- **beforeSwap 失敗**：連線層從沒公告過 g+1，舊 World 照常跑，沒有東西要撤回（敵對檢查 B4、S6；R4 一起消失）。

**伺服器：每條連線 × 每個伺服器 World**

```
Peer 建出（PeerConnected）── 已送 W1{G}，未 ready
   │  讀到 Resync(G, e)，G＝本 World 世代
   ▼
Ready(G, e)（PeerReady{peer, epoch e}）── 送結構、值、Resource、伺服器訊息
   │
   ├─ 又讀到 Resync(G, e')，e' > e（Client 在同一世代換了 Client World）：帳本重置，再發 PeerReady{peer, e'}
   ├─ 讀到 Resync(G', e')，G' ≠ G：帳本重置、記 epoch，回到未 ready（計數）
   ├─ 伺服器換 World（G → G+1）：舊 Peer 隨舊 World 消失；新 World 換上後建新 Peer、送 W1{G+1}，回到「未 ready」
   └─ 連線結束：PeerDisconnected
```

- **ready 的鍵是（伺服器 World × Client epoch）**，不是 Peer 實體。現況的 s7-wip 以連線為鍵、每個伺服器 World 一次（`NetWorldLink::ready`，`world.ready.insert(id)`），同一世代裡 Client 換了 Client World（`ContentMismatch` → `GameAgainOn`，#527 `ClientWorld.cpp:2805-2814`）時不會再發，作者在 `PeerReady` 送的初始訊息到不了新的 Client World（敵對檢查 B2）。
- 未 ready 時：不送複製；寫給它的 World 範圍伺服器訊息**丟掉並計數**（`serverMessagesWithheld`），不留著。這是 replicon 的形狀（`src/lib.rs:576`）。

**Client：連線層**

- 「公告的伺服器 World」**只由 W1 推進**（鍵 g，取最大；Q1＝A 時連同描述一起換）。封包標頭的世代只當提示與診斷，不觸發 `Resync`、不觸發通知（敵對檢查 B3：標頭比 W1 先到時，世代與「去哪」會短暫不成對）。
- `Accepted` 的世代不再用來推「最新世代」：新連線的第一個 Peer 建出時就會送 W1（4.4）。

**Client：每個 Client World（epoch e，建在 prepare）**

```
Unbound ── 加入閘：
   │  自動（預設）：連線層公告了 g，就送 Resync(g, e)；之後公告變大就再送一次
   │  手動（作者選）：作者放行時，送 Resync(作者指定的 g, e)
   │  只認最後一次 Resync 要的世代；較早要過的世代的資料丟掉並計數
   ▼
Bound(g) ── 第一則帶本 epoch、世代＝最後一次要的 g 的複製訊息
   │  公告 g' > g：發 ServerWorldReplaced{g'}（每代一次）；g' 的資料一律不寫進這個 World（NT-13 (1)）
   ▼
作者換 Client World（必須換，換成什麼由作者定）→ 新 World 回到 Unbound(e+1)
```

- **世代變了，這個 Client World 就必須換**：NT-13 (1)（一個 Client World 只鏡像一代）＋ #527 Q2＝B（不做就地跟隨）推出這條契約。作者只決定換成什麼、何時換、要不要過場；不能決定「不換」——描述相同、世代不同（同一段重開、結算後同圖再來）也要換（敵對檢查 S7）。
- **手動加入閘**對應 Unity 的 `AutomaticStateReplication` 關掉後由遊戲手動加 `NetworkStreamInGame`（`NetworkStreamConnectionComponent.cs:82-91`），以及 replicon 自訂授權（`src/lib.rs:556-563`）。Object_PvP 用它做到「為安全屋建的 World 不收訓練場的整份」。
- Unbound 期間：不送 Client 訊息與輸入；Client 訊息留在 `waitingClientMessages`，綁定後送；World 換掉時計入 session 紀錄的遺失計數（【3】照舊，補上計數）。
- 綁定由「明說的 `Resync`」決定，不推斷：綁定的世代＝**最後一次** `Resync` 要的那一代。Unbound 期間可能先後要過 g 與 g+1（#527 `Replication.cpp:2378-2387` 會在最新世代變大時再送），舊伺服器 World 回應 g 的資料先到時丟並計數（敵對檢查 S10）。這修掉純淨 Code Review 第 2 項說的隱性狀態機（#527 `Current()`，`Replication.cpp:2279-2300`）。

### 4.4 wire（盡量少改）

| 代號 | 改動 | 內容 | 相容性 |
|---|---|---|---|
| W1 | 新增 `Kind::ServerWorld`（伺服器 → Client，`kStructureChannel`） | `Head(kind, generation, epoch=0)`；Q1＝A 時再加長度＋描述位元組（作者的，Engine 不解讀）。**排入時點**：換上那一刻對所有連線各一則；之後新連線的 Peer 建出時對那條連線一則。不看 ready | NT-12 (1) 的表加一列；協議版本：若在 #527 裡做就併進 8，否則＋1 |
| W2 | Client 讀 W1 | `ApplyReplication` 讀到它時，**在 `Current()` 判世代之前**交給連線層，不寫進 World 的複製狀態 | 無 |
| W3 | `Resync` | 格式不動；每個 Client World 送（【2】照舊）；ready 的鍵改成（世代 × epoch） | 無 |
| W4 | 遊戲 | 拿掉 `LegMovesOn`、`MatchInfo` 的 `legsPlayed`（codec 11，同 #527） | 遊戲的協議雜湊改變 |
| W5（只在 Q1＝B） | 連線範圍的伺服器訊息 | 產品登記時選「連線範圍」；寫進就直接進連線的可靠佇列（不經 World 的 `NetOutbox`、不看 ready）；信封帶**送出它的 World 的世代**；Client 的連線層收著，任何 Client World（含 Unbound）都讀得到 | 第 7 節 Q1、Q4 |

**否決的 wire 形狀**

- 在 `ConnectAccepted` 也帶描述（提案 C）：新連線的 Peer 一建出來就會收到 W1，兩個載體重複。只留 W1 一處。
- 另開一條控制通道由 `NetService::Pump` 自己讀（提案 A 的選項）：連線層更純，但 `kFirstProductChannel` 從 4 變 5，影響每個產品的通道表；W1 走結構通道已經保證順序。
- 「每個 Client 信封都當宣告」（提案 B 的 W2）：見第 9 節。

### 4.5 順序與冪等

- **W1{g} 先於第 g 代的任何結構**：第 g 代的結構只在 Peer ready 之後送，ready 要 Client 送 `Resync(g)`，Client 只在讀到 W1{g}（自動）或作者放行（手動）之後送——因果上 W1 在前。舊世代在途的結構都在換上之前送出，排在 W1 之前（同一條有序可靠通道）。
- **W1 的鍵是 generation**，只增；重複或較舊的忽略。
- **`Resync` 的鍵是 (generation, epoch)**；可靠通道保證恰好一次；過時的計數、不改狀態。
- **`PeerReady` 每（伺服器 World × epoch）一次**，不靠送達（每個 World 重算）。
- **`ServerWorldReplaced` 每個 Client World 每代一次**，只由 W1 推出；Q1＝A 時描述和它一起到，Q1＝B 時作者用 W5 信封上的世代配對。
- **`early` 不需要**：Client 綁定要等伺服器處理過 `Resync`、送出第 g 代的訊息；綁定前不送 Client 訊息（【3】），所以 Client 訊息必在 `Resync` 之後被處理。真的收到比帳本新的 epoch，記 `StaleEpoch` 並計數（`-1218-527-remove-early`）。
- **World 範圍的東西結束時計數**，計在 session 紀錄（L1），不計在會跟著 World 消失的 Resource 上。作者的規則是「跨 World 的事實用『去哪』的載體或 Product 層物件，不用 World 範圍的訊息」。
- **World 層只吃綁定世代的東西**：`ClockSync` 只取綁定世代的封包戳；`ReceiveInputs` 補 epoch 判定（2.1 的兩件）。

**到達順序表**（`-1217-527-design-questions` (1) 要求「列全同幀／同一次讀取的到達順序，每種寫成先失敗的測試或寫明不會發生」；這裡列協議層的，實作卡再補到逐條測試）

| # | 時序 | 本協議下的結果 | 處置 |
|---|---|---|---|
| T1 | 標頭 g+1 比 W1{g+1} 先到 | 不動作（標頭只是提示）；W1 到了才 `Resync`、才通知 | 先失敗的測試 |
| T2 | W1{g+1} 丟包 | 可靠通道重送；之前 Client 不 `Resync(g+1)`，伺服器對它不送 g+1 的資料 | 先失敗的測試 |
| T3 | 伺服器連換兩次（g → g+1 → g+2），Client 還在 g | W1{g+1}、W1{g+2} 依序到；自動加入閘先後送 `Resync(g+1)`、`Resync(g+2)`，只認 g+2；g+1 的 World 已不在，不會回應 | 先失敗的測試 |
| T4 | 同一世代裡 Client 換 Client World（`ContentMismatch`、Client 比伺服器先換） | `Resync(g, e+1)` → 帳本重置 → `PeerReady{e+1}` → 作者重送初始訊息 | 先失敗的測試（B2） |
| T5 | 換段前一刻才連上（B-1） | 收 W1{g}、建 X；換上後收 W1{g+1}。手動加入閘（Object_PvP）：為 X 建的 World 不放行 g+1，作者換成 Y 再 `Resync(g+1)`。自動加入閘：X 先綁 g+1 收一次整份，再照契約換掉（多一次整份，見 S9） | 先失敗的測試（沿用 `b1-failing-test.diff` 的情境） |
| T6 | 換段途中斷線 | session 結束、`PeerDisconnected`；重連＝新連線＋新 Client World，收到 W1{當前} | 先失敗的測試 |
| T7 | beforeSwap 失敗 | 連線層從沒公告 g+1；舊 World 照常；Client 看不到任何變化 | 先失敗的測試（R4） |
| T8 | 同一次讀取裡 W1{g+1} 與第 g 代的結構一起到 | 結構照綁定的 g 套用；W1 交連線層；之後才通知 | 先失敗的測試 |
| T9 | `Resync(g)` 與 `Resync(g+1)` 都送了，g 的回應先到（S10） | 丟並計數，不綁定 | 先失敗的測試 |
| T10 | Client 訊息比 `Resync` 先到（`early` 的情況） | 【3】之後不會發生（綁定前不送）；真的收到記 `StaleEpoch` | 寫明不會發生＋計數可見 |
| T11 | 伺服器 World 換掉時 `NetOutbox` 還有訊息 | 不送、計入 session 紀錄的遺失計數 | 先失敗的測試 |

### 4.6 「該去哪個 World」：狀態

**結論：狀態**，放在連線層，以 generation 為版本、取最新值。`ServerWorldReplaced` 只是從狀態推出的通知。載體有兩種寫法（第 7 節 Q1）：A 由 Engine 在 W1 帶作者的描述；B 由作者用連線範圍的訊息（W5）送，信封帶世代，作者取最新。兩者都是狀態、都以世代為鍵。

理由：

1. 事件只送給在場且 ready 的人；B-1、半路加入、重連都是「當時不在場」。狀態在任何時點讀都對。
2. 晚到、重送、Client 正在換 World 都收斂到最新值，不需要佇列，也不需要 Match 記「告訴過誰」。
3. 主參考 replicon／lightyear 把關卡當狀態；Unity 換 World 時把連線實體連同它的 RPC 佇列搬到新 World（`DriverMigrationSystem.cs:113-116`），「去哪」由遊戲在不會被換掉的連線上說。GYO 只是把這格狀態放到不會被換掉的連線層。

| 資訊 | 形式 | 晚到、重複時 |
|---|---|---|
| 公告的世代 | 狀態（單調，只由 W1 推進） | 取最大，收斂 |
| 標頭的世代 | 提示（不推進任何狀態） | — |
| epoch | 狀態（單調，每個信封都帶） | 取最大，收斂 |
| 「伺服器現在第 g 代、去哪」 | 狀態（W1 帶描述，或 W5 帶世代） | 舊的、重複的忽略 |
| 「Client World e 要第 g 代」 | 狀態（`Resync`，鍵 (g, e)） | 冪等；只認最後一次 |
| `PeerConnected`／`PeerReady`／`ServerWorldReplaced` | 由狀態推出的邊緣事件 | `PeerReady` 每（World × epoch）一次；其餘每個 World 各一次 |
| 作者的 World 範圍訊息 | 事件 | 未 ready 或世代不符時丟並計數（伺服器端）；未綁定時留到綁定（Client 端，壽命一致） |

### 4.7 新連線、換段、半路加入、重連走同一條路

**能。** 四者都是：

- 伺服器：（換上之後）Peer 建出（`PeerConnected`，作者照 userId 入座）→ W1{當前} → 讀到 `Resync(當前, e)` → `PeerReady{e}`（作者送初始訊息）→ 整份。
- Client：讀連線層公告的 World（與「去哪」）→ 需要時建對的 Client World → 加入閘放行 → `Resync` → 綁定 → 整份。

差別只在「Peer 為什麼被建出來」（新連線，或新的伺服器 World 換上）與「Client World 為什麼被建出來」（第一次、換段、同世代裡作者重建），協議不分。T1～T11 是這條路在丟包、亂序、連換、失敗時的行為。

### 4.8 Engine 機制 vs 作者規則

**Engine**

- 連線層的全部；公告中的世代（換上才推進）、epoch；session 紀錄與它的遺失計數。
- W1 與「去哪」的搬運（Q1＝A：不透明的描述位元組、`NetServerWorld`；Q1＝B：連線範圍的訊息）。
- 兩端閘門：Client World 只鏡像一代（NT-13 (1)）；伺服器對未 ready 的 Peer 不送、計數。
- `PeerConnected`／`PeerReady`／`PeerDisconnected`／`ServerWorldReplaced`。
- 加入閘：預設自動（便利的既定值）；作者可改手動。
- 契約：世代變了，Client World 必須換。
- 所有丟掉、扣下、隨 World 結束的都計數，計在活得比 World 久的地方。

**作者**

- 「去哪」的內容與 codec；伺服器在哪裡設它（Q1＝A：一個 Resource；Q1＝B：在 `PeerConnected` 送一則連線範圍的訊息）。
- 何時 `ReplaceWorld`（兩端）；世代變了之後換成什麼、何時換、要不要過場；要不要手動加入閘。
- `PeerReady` 時送什麼；座位、admission；跨 World 要帶的遊戲狀態。
- 範例遊戲（Object_PvP）示範一個「跟隨」System：世代變了就照「去哪」建下一個 Client World，手動加入閘只放行和自己建的段相符的世代。是否把它做成 Engine 的預設 System，交使用者（第 7 節 Q5）。

**前提檢查（Engine 要解決還是作者能處理）**：作者能不能自己用 World 範圍的訊息做出「去哪」的狀態？不能。World 範圍的訊息隨 World 結束、而且要 ready 之後才送；Client World 在綁定前看不到任何複製內容。只有連線層比伺服器 World 活得久，又排在新世代的複製之前，所以「有一個不隨 World 死的載體」只有 Engine 做得到。載體的**內容**仍是作者的（AGENTS §1-6：Engine 不認得「段」）。至於載體做成專用的（A）還是通用的（B），兩者都只有 Engine 做得到，差在 Engine 認不認得「這是去哪」。

### 4.9 偏離 Bevy 生態：衝突點與膠水量

| 偏離 | 衝突點 | 膠水量 |
|---|---|---|
| 換段＝換整個 World（Bevy 是同一個 World 的 `States`＋`DespawnOnExit`；Unity 有 `DriverMigrationSystem` 的同形路徑） | 「在遊戲中」與帳本跟著 World 死；新世代的資料不能進舊 World | 已有：世代（D-5）、epoch／`Resync`（R2）、閘門（#527）。新增：公告點（換上才推進）、beforeSwap 不碰連線層。**這不是「不新增膠水」**（改寫 safehouse-phase2 §1.4 的說法，見第 5 節） |
| 帳本壽命＝（連線 × World）；replicon 是授權期間 | World 被換掉 | 與 Unity 的「在遊戲中」期間同形，不算新膠水 |
| ready 由 `Resync` 推出，鍵是（世代 × epoch）；replicon 是協議雜湊自動授權＋手動 `Disabled` | 世代或 Client World 變了就必須重新 ready | `PeerReady` 一個事件（12-18 已決定，鍵改寫）。Client 端的加入閘（自動／手動）對應 Unity 的 `AutomaticStateReplication`。要伺服器端「延後 ready」時再加開關，列 RC |
| 「去哪」由連線層帶（Q1＝A 描述，或 Q1＝B 連線範圍的訊息）；replicon 讓作者複製一個 State，Unity 用跟著連線搬的 RPC | World 的資源跨不過 `ReplaceWorld`，而閘門不讓新世代進舊 World | A：1 個 `Kind`＋描述、伺服器讀一個作者 Resource、Client 一格值與一個映像 Resource。B：1 個 `Kind`（只帶世代）、連線範圍訊息的登記與 Client 端收件處。兩者都估 150～250 行（三份提案的估值，推論）＋測試 |
| 未 ready 時訊息丟並計數 | 與 replicon 相同 | 無 |

其餘形狀照主參考：`Resync`／`PeerReady`＝`ProtocolHash`／`AuthorizedClient`；暫停丟訊息＝`Disabled`。

### 4.10 其他產品（檢查通用性）

- **單機**：不選 net，什麼都不多（G-1）。
- **合作 PvE 換關**：伺服器 `ReplaceWorld`，描述設成關卡 id；Client 照描述換 World。寫法和 Object_PvP 一樣。
- **大廳 → 對局 → 結算，同一個伺服器程序**：三個伺服器 World 各帶描述（lobby／match:地圖／results），連線從頭到尾不斷。結算也可以只是對局 World 裡的一個狀態（描述不變、不換 World）。
- **大廳在 HTTP 的產品**（Object_PvP 的 Gateway）：大廳的 Client World 沒有 `NetConnectTarget` 就不連線（D-8 照舊）。

### 4.11 逐題回答五個問題

1. **伺服器換 World 時，連線、帳本、訊息、複製怎麼過去？** 連線、session 紀錄（含遺失計數）與「去哪」留在連線層；連線層對外的世代在新 World **換上那一刻**才推進；Peer、帳本、`NetOutbox`／`NetInbox`、輸入緩衝隨舊 World 結束並計數；複製在新世代 `Resync` 後整份重送。理由：帳本描述的是「這個 World 送到哪」，換 World 後本來就無效（Unity、replicon 的帳本壽命也是「在遊戲中」）；跨 World 的只有「現在第幾代、去哪」這格狀態。
2. **新連線、換段、半路加入能不能走同一條路？** 能，重連、同世代重建 Client World 也是：Peer 建出 → W1（與「去哪」）→ 加入閘 → `Resync` → `PeerReady` → 整份。理由：起點都是「這條連線在這個 World 有了 Peer」或「這個 Client World 要加入」，「去哪」是狀態，誰在什麼時候進來讀到的都是最新值；T1～T11 列出丟包、亂序、連換、失敗時的行為。
3. **「該去哪個 World」是狀態還是事件？** 狀態，放在連線層，以世代為版本、取最新值；只由 W1（或帶世代的連線範圍訊息）推進，標頭的世代只當提示。理由：事件要求收件者在場且 ready，B-1、半路加入、重連都不滿足；狀態冪等、收斂。
4. **哪些屬連線層、跨 World 不變；哪些屬 World 層？** 照 4.2：描述「連線本身」與「連線現在在哪、要去哪」、以及要活過 World 的計數，歸連線層；描述「這個 World 的內容送到哪」的歸 World 層。理由：壽命不同的東西不放同一層，同一件事不拆兩層。
5. **Engine 提供哪些機制，哪些交給作者？** Engine 提供連線層、公告點、世代與 epoch、「去哪」的載體、兩端閘門、加入閘（預設自動）、ready 與四個事件、計數，以及契約「世代變了，Client World 必須換」；作者決定「去哪」的內容、何時換 World、換成什麼、加入閘要不要手動、`PeerReady` 送什麼、座位與 admission。理由：AGENTS §1-1、§1-6、§1-10；內容是產品規則，Engine 只搬，而「綁定前就讀得到」只有連線層做得到（4.8）。

---

## 5. 決定對照表

判定：保留／推翻／改寫。理由欄的 (1)＝「那個決定只考慮功能實現，沒考慮全局機制」；(2)＝「現在的方案為了實現功能在破壞架構」（使用者 12-18）；其他理由照寫。

| 代號 | 內容（一句） | 判定 | 理由 | 出處 |
|---|---|---|---|---|
| P5 | World＝場景；換段＝換 World | 保留 | 使用者的模型；本協議補上它缺的「跨 World 的東西歸誰」 | HANDOFF `-net-connect-target-user`（:373） |
| #414 D2 A1 | 段與段在同一個 Match 程序換 World | 保留 | 同上 | HANDOFF :726（未讀 #414 原文） |
| P12 | Peer 與 Player 分開；Peer 是實體 | 改寫（語意補一句） | 保留實體；語意定為「連線在這個 World 的在場」，跨 World 的 session 不在 Peer | net 宣告 :71 |
| D-3 | 傳輸物件與連線表放 Product 一份 | 保留 | 正是連線層 | net 宣告 D-3 |
| D-3 (b) 退掉 | 帳本不放傳輸表、放 Peer 實體 | 保留 | 帳本壽命＝（連線 × World），與 Unity、replicon 同形；退掉的是帳本，不是 session | 同上 |
| D-3／NT-E3 | 一個 Product 只有一個 World 有網路角色 | 保留 | 連線層的狀態靠它決定交給誰讀 | 同上 |
| D-5 世代 | 換 World 時世代加一、標頭帶它 | 改寫（Q7＝A 定案：先寫 T7 重現，重現了才改公告點；`v8-arch-gyo2-1218-527-q7-announce-at-swap`） | 新 World 在 prepare 拿到自己的世代，連線層在**換上那一刻**才公告；beforeSwap 期間新 World 不碰連線層（4.3）。先寫 T7 的失敗測試重現，再改；理由屬 (1)：只看了成功的換法 | D-5；`NetModule.cpp:361`；`Product.cpp:1021-1029` |
| D-5 通知 | 「伺服器換了」是一則通知，換不換由產品決定 | 改寫 | 「伺服器在哪」成為連線層狀態（W1），通知只從 W1 推出（標頭世代只當提示）；「換不換」改成契約「必須換」，換成什麼由產品決定（4.3）。(1)：只回答了「換了」，沒回答「換到哪」 | D-5 |
| D-6 | 握手比對協議雜湊、步長、範圍、指紋 | 改寫（Q6＝B 定案；`v8-arch-gyo2-1218-527-q6-facts-at-resync`） | 新的伺服器 World 換了登記時，既有連線不再比（`ServerHost.cpp:68` 只在握手）。定案：World 的 facts 比對移到 `Resync`，每個 Client World 加入時都比 | D-6 |
| D-8 | 重連一律是新連線＋新 Client World | 保留 | 正好讓重連和換段走同一條路 | net 宣告 D-8 |
| R2／審查 B1 | epoch＝Client World 數，不從訊息拿；跟連線走 | 保留 | session 紀錄的核心 | net 頁第 8 節；`ServerHost.hpp:77` |
| `-net-connect-target-per-world`／`-user` | `NetConnectTarget` 放 Client World，同目標沿用連線 | 保留 | 換段不換連線的根據；伺服器的描述 Resource 和它對稱 | HANDOFF :372-373 |
| safehouse-phase2 §1.4 | 換段＝換 World，偏離 Bevy 但「不新增膠水」 | 改寫 | 膠水實際存在（世代閘門、`Resync`、`ServerWorld`），要寫成偏離並列膠水量。(1) | `safehouse-phase2-declaration.zh-Hant.md:74` |
| NT-1 (1) | 連線的職責：握手、存活、斷線理由 | 改寫 | 加「session 紀錄與伺服器 World 的描述」 | `net.zh-Hant.md:543` |
| NT-10 | 每收件者的狀態在 Peer 實體 | 改寫 | 補一句：跨 World 的 session 與 `ServerWorld` 在連線層，不在 Peer | `net.zh-Hant.md:570` |
| NT-12 (1) | 同步四條通道的分工表 | 保留（表加 `ServerWorld` 一列） | wire 只多一種 | `net.zh-Hant.md:575-` |
| NT-12 (4) | 伺服器訊息不在結構之前交出，`independent` 除外 | 保留（`independent` 的範圍併入 Q1＝B 定案的連線範圍訊息） | — | 同上 |
| NT-12 (6) | 確認、`DiffReset`、resync 同一條有序通道 | 保留 | 舊 epoch 確認的丟棄靠它 | 同上 |
| NT-12 (7)／RC-NT26 | 比帳本新的 epoch 的 Client 訊息先保留（`early`） | 推翻（已由使用者 12-18 決定） | 為通道先後補的；【3】之後因果上不會發生。(1)：#530 核准時【3】還沒決定 | `-1218-527-remove-early`（HANDOFF :1309） |
| `-1217-merge-530` | NT-12 七條定稿 | 改寫 | 只有 (7) 推翻，其餘保留 | HANDOFF :1301 |
| #527 Q1＝B′ | 兩端閘門、暫停到 `Resync`、通知看標頭、**不加 `Kind`** | 改寫 | 兩端閘門與暫停保留（對應 Unity InGame、replicon 授權）；「不加 `Kind`」推翻（加 W1）。(1)：只考慮「換了」，沒考慮「換到哪」 | #527 宣告第 4、5 節 |
| #527 Q2＝B／RC-NT28 | 不做就地跟隨 | 保留 | 「一個 Client World 綁一代」是本協議的前提 | #527 宣告；#527 net 頁 :631 |
| #527 Q3＝A | Match 在舊 World 用 `LegMovesOn` 先說下一段 | **推翻** | 一次性事件隨舊 World 死、要求收件者在場又 ready（B-1）。(1)：只考慮「在場的 Peer 換段」，沒考慮新連線、重連 | #527 宣告第 4 節 Q3、第 6 節 |
| #527 第 6 節「全部交出才換」 | 拿 `NetOutbox` 空與 `told` 當「已告知」 | **推翻** | 遊戲去讀 net 的內部佇列推斷送達，量錯東西（純淨 Code Review 第 5 項）。(2) | #527 `PvpWorld.cpp:2551-2554` |
| X-15 `heldUntilAsked` | 還沒要過世代的 Peer，伺服器訊息先留著 | **推翻**（Q3＝A 定案：丟並計數，作者在 `PeerReady` 補送；`v8-arch-gyo2-1218-527-q3-drop-before-ready`） | 連線範圍的等待放進會死的 World（R2），是 B-1 的直接路徑；`PeerReady` 之後沒有理由留。(2) | #527 `Replication.hpp:417`、`Replication.cpp:888-905` |
| `-1217-527-q2-explicit-resync` | 每個 Client World 明確 `Resync`，新 Peer 也等被要求 | 保留 | ready 的唯一入口 | HANDOFF :1305 |
| `-1217-527-q3-no-send-unbound` | 綁定前不送 Client 訊息與輸入 | 保留（補計數） | 在 World 層內部，壽命一致；Client World 換掉時留著的要計數 | HANDOFF :1306 |
| `-1218-527-q4-peer-ready` | 另加「可以送了」的事件，每個世代發一次 | 改寫（Q4＝A 定案；`v8-arch-gyo2-1218-527-q4-key-world-epoch`） | 形狀保留（兩階段，replicon、lightyear 同形）；鍵從「每個伺服器 World」改成（伺服器 World × epoch），同世代換 Client World 也再發（T4）。(1)：只考慮了「每個世代」，沒考慮同世代的第二個 Client World | HANDOFF :1307 |
| `-1218-527-b1-follow-matchinfo` | 綁定後照 `MatchInfo` 跟過去；Engine 不改 | **推翻**（Q1＝B 定案；`v8-arch-gyo2-1218-527-q1-where-generic`） | 原則（跟狀態、不跟事件；Engine 提供機制、作者用不用自己選）保留，做法推翻：作者在綁定前讀不到任何狀態（4.8 前提檢查），所以「Engine 不改」的前提不成立，Engine 要提供「去哪」的載體與加入閘；綁定後補救會先綁錯一次。(1)：把 B-1 當單一競態，沒看成「跨 World 的資訊用事件」這一類 | HANDOFF :1308 |
| NT-13 (1) | 一個 Client World 只鏡像一個世代 | 保留 | 閘門的核心 | #527 net 頁 :590 |
| NT-13 (2) | 綁定取自帶本 epoch、不舊於最新的第一則訊息；未綁定只送 resync | 改寫 | 綁定的世代＝最後一次 `Resync` 要的那一代（明說，不推斷，S10）；「最新」只由 W1 推進；加入閘（自動／手動） | #527 net 頁 :591 |
| NT-13 (3) | 通知只看世代、每代一次 | 改寫 | 通知只由 W1 推出；加一條契約「世代變了，Client World 必須換」 | #527 net 頁 :592 |
| NT-13 (4) | 每個 Peer 以當代 resync 開始；訊息「沒要過就留、要過別的就丟」 | 改寫 | 前半保留；後半改成「ready 前丟並計數」，三種命運變一種 | #527 net 頁 :593 |
| RC-NT29 | Client World 為結構保留的訊息不因伺服器換 World 而清 | 保留 | 屬於已綁定的世代 | #527 net 頁 :632 |
| RC-NT30 | `heldUntilAsked`／`waitingClientMessages` 沒有上限；`independent` 也扣 | 改寫 | `heldUntilAsked` 拿掉；`waitingClientMessages` 留，World 換掉時計入 session 紀錄；`independent` 的範圍併入 Q1＝B 定案的連線範圍訊息 | #527 net 頁 :633 |
| RC-NT31 | 綁定前不送輸入 | 保留 | — | #527 net 頁 :634 |
| `-1210-469-world-generation-a2` | Engine 補閘門，之後換掉 `legsPlayed` | 保留 | — | HANDOFF :920 |
| `-1217-527-design-questions` (2) | 評估 Engine 是否保證「換 World 前發的先交給連線」 | 改寫成答案 | World 範圍的訊息：不保證、計數；跨 World 的事實用 `ServerWorld` | HANDOFF :1302 |
| `-1217-527-design-questions` (1) | `Resync` 重送規則要列全同幀／同一次讀取的到達順序，每種寫成先失敗的測試或寫明不會發生 | 保留，擴大到本協議 | W1、加入閘、只認最後一次 `Resync` 也要列；4.5 的到達順序表 T1～T11 | HANDOFF :1302 |
| `-1217-diff-reset-q1-a2` 的根因類別 | 不要用會被後到訊息改寫的狀態表達意圖 | 保留，當設計規則 | 標頭世代先於 W1 到時「最新世代」與「去哪」不成對，正是這一類（敵對檢查 B3）；所以「最新」只由 W1 推進 | HANDOFF :1297 |
| `-1217-527-stop-four` | C11 改寫（保留中照留、`serverMessagesPaused`）、`nt-resync-epoch-not-kept` 加案例 | 改寫 | 「保留中」在 Q3＝A 下不存在（ready 前丟並計數）；C11 與 `nt-resync-epoch-not-kept` 要照 T4、T9 重新對應（s7-wip 已顯示後者存活） | HANDOFF :1303 |
| Unity `DriverMigrationSystem` 的對照（非 GYO 決定） | 換 World 保留連線的別家路徑 | 參考 | `ReplaceWorld`＋連線在 Product 層與它同形；「去哪」在 Unity 由跟著連線搬的 RPC 說，對應 Q1＝B | `DriverMigrationSystem.cs:24-28`、`:113-116` |
| `-1217-527-before-move` | #527 在搬 master 前收完 | 保留（Q2＝A 定案；`v8-arch-gyo2-1218-527-shrink-a-protocol`） | 第 6 節：協議做進 #527，#527 仍在搬 master 前收完 | HANDOFF :1300 |
| `-disconnect-keep-seat`、`-seat-hold-until-round-end` | 座位跨 World 保留在 Product 層的程式 | 保留 | 「跨 World 的放在 World 之上」的先例；重連走同一條路 | HANDOFF :651、:765 |
| `-disconnect-rules` | 新玩家不能中途加入 | 保留 | 在 admission 做；機制仍支援半路加入 | HANDOFF :390 |
| `-restore-entry-new-world-default` | 讀檔一律在新 World | 保留 | 一致 | HANDOFF :136 |
| `-build-world-phase-is-mechanism` | Loading 是遊戲流程，不是機制 | 保留 | 描述只說伺服器在哪，不定 Loading | HANDOFF :141 |
| `-1216-start-to-loading-*` | 按開始後所有 Client 進 Loading | 保留 | 同一種「狀態 → 換畫面」的形狀；描述讓 Client 更早知道要載什麼 | HANDOFF :1246-1247（未讀宣告全文） |
| `-net-is-mechanism-first` | 網路是機制 | 保留 | — | HANDOFF :1080 |
| `-net-module-declaration-approved` Q2 | 行程內 Link、帳本在 Match 的 Peer | 保留 | 同 D-3 | HANDOFF :277 |

**統計**（Q1～Q7 定案後，共 50 列，其中 1 列是別家參考）：推翻 5 列 6 條（#527 Q3＝A、#527 第 6 節「全部交出才換」、X-15〔Q3＝A〕、`-1218-527-b1-follow-matchinfo`〔Q1＝B〕、NT-12 (7) 與 RC-NT26——最後兩條使用者 12-18 已決定）；改寫 16 列（含 D-5 世代時點〔Q7＝A，T7 重現後改〕、D-6〔Q6＝B〕、改鍵的 `-1218-527-q4-peer-ready`〔Q4＝A〕）；保留 28 列（含 `-1217-527-before-move`〔Q2＝A〕）。表內已沒有待定的列。**根層的決定（P5、P12、D-3、D-8、R2）都保留**。推翻的都在補丁層與「去哪」的載體；改寫集中在「公告／通知／綁定／ready／等待」五處的語意。

**用決策紀錄的訊號讀**（參考，不是規則；harness 卡 PR #528 `046a9e2d2` 的 `decision-record/README.zh-Hant.md` 第 3 節）：推翻的 5 列都屬 X1（補丁引出新洞）或 X2（補時序的狀態），而且狀態都在不擁有那份資訊的一層（World 存連線的等待、遊戲推斷 net 的送達）；本協議把它們移到擁有者（連線層），或拿掉那份保證。保留的根層決定（P5、P12、D-3、D-8、R2），狀態都在擁有者那一層。所以本表的判準不是「推翻幾條」，是「狀態回到擁有者那一層」（4.1）。

---

## 6. #527 的縮法

**定案：A**（使用者 2026-12-18：「A，把協議做進 #527」；HANDOFF `v8-arch-gyo2-1218-527-shrink-a-protocol`）。B、C 留作決定前的比較紀錄。

#527 的 commit（`git log origin/gyo2..6a308efb8`）：宣告 `b6772b898`、`d4ed23979`、`1ca404d94`；Engine `739d7311f`（閘門＋暫停）、`43df5747a`（未綁定不綁舊世代）、`b5cdc06be`（暫停改推導）；遊戲 `d5feebe9b`（`LegMovesOn`、拿掉 `legsPlayed`）；Engine `e29a4a77b`（【2】【3】＋X-15）、`5b1538693`（S6 修正）、`6a308efb8`（C4456）；合併 `53d1f3d2b`、`370488c04`。另有卡片暫停前未提交的 S7（`build/evidence/v8-arch-gyo2-world-generation-gate/s7-wip.diff`，基準 `6a308efb8`，17 檔：`PeerReady`、拿掉 `heldUntilAsked` 與 `early`、`AnnounceLeg` 只告訴就緒的 Peer、`LegSwitchTests` 補照 `MatchInfo` 跟過去；本機 net 266/266、world 346/346、client 250/250；net 突變 11/13，存活 `nt-outbox-taken-per-peer`、`nt-resync-epoch-not-kept`；遊戲突變、compare.py、L1 未跑）。照 AGENTS §4 不 rebase、不 force push，以下都是在分支上加新的 commit。

### 6.1 s7-wip（照 case 補的樣本）在本協議下的去向

| s7-wip 的改動 | 本協議下 | 理由 |
|---|---|---|
| `PeerReady`：`ReceiveNet` 在 Peer 要了現在的世代後發一次，以連線為鍵、每個伺服器 World 一次 | **改寫**：鍵改成（伺服器 World × epoch） | 同一世代裡換 Client World 時不再發（T4、敵對檢查 B2） |
| 拿掉 `heldUntilAsked`；就緒前寫的計 `serverMessagesWithheld`、不留（X-17） | **保留** | 與協議相同（R2、R3；replicon 形狀） |
| 拿掉 `NetInbox::early`；比帳本新的 epoch 記 `StaleEpoch` | **保留** | 與協議相同（T10） |
| R1 改成「就緒後寫的每一則都送到」 | **保留** | 與協議相同 |
| G16（新連線就緒一次、換 World 後再一次） | **改寫**：加 T4（同世代、新 epoch 再發一次） | B2 |
| `AnnounceLeg` 只告訴就緒的 Peer（`NextLeg::ready`）＋`LegMovesOn`；`MoveOnToNextLeg` 看 `NetOutbox` 清空 | **被取代**：「去哪」改由連線層的狀態帶（W1／W5），Match 不記「告訴過誰」 | R1；outbox 空檢查是遊戲讀 net 內部佇列推斷送達（純淨 Code Review 第 5 項） |
| `LegSwitchTests` 的 harness 補 `MismatchedLeg`（綁定後照 `MatchInfo` 跟過去） | **被取代**：跟隨 System 在綁定前就照「去哪」建；Client 程式的 `ContentMismatch` 分支本身保留（內容不合時的保護，不是換段的路） | B-1 在本協議下靠手動加入閘結構上不發生（T5） |
| 存活突變 `nt-outbox-taken-per-peer` | 要新案例：多個 Peer 在不同幀就緒、各自只收到自己就緒後的（推論，未試） | R1 改在 `PeerReady` 寫後，原案例不再區分 |
| 存活突變 `nt-resync-epoch-not-kept` | T4、T9 的測試應能殺（推論，未試） | G8 改看 `StaleEpoch` 後，原案例不再區分 |

### 6.2 使用者不喜歡的三題，在各選項裡的處置

12-18 使用者對 `-1218-527-q4-peer-ready`、`-1218-527-b1-follow-matchinfo`、`-1218-527-remove-early` 說「其實這些我都不喜歡」。照使用者的兩點判：

| 題 | 判 | 選項 A | 選項 B | 選項 C |
|---|---|---|---|---|
| `PeerReady` | 形狀對（兩階段，別家同形），鍵錯：(1) 只考慮「每個世代一次」，沒考慮同世代換 Client World | 改鍵後做 | 照 s7-wip（鍵錯，標缺陷） | 協議卡做 |
| 照 `MatchInfo` 跟過去 | (1)：把 B-1 當單一競態，「Engine 不改」的前提不成立（綁定前讀不到任何狀態，4.8） | 不做，改用「去哪」的狀態＋手動加入閘 | 照 s7-wip 做（標缺陷：多讀一次圖、靠事後補救） | 不做 |
| 拿掉 `early` | 對：【3】之後因果上不會發生 | 做 | 做 | 協議卡做 |

### A　把協議做進 #527（推薦；使用者定案）

- **做法**：#527 出宣告修訂（本協議的範圍），重新動工前核准、敵對檢查後動工。
- **留下**：Engine 的 `739d7311f`、`43df5747a`、`b5cdc06be`、`e29a4a77b`（【2】【3】部分）、`5b1538693`、`6a308efb8`；`d5feebe9b` 的「拿掉 `legsPlayed`」；s7-wip 的「保留」各列（6.1）。
- **加**：公告點改到換上那一刻、beforeSwap 不碰連線層；W1；Client 只由 W1 推進世代；加入閘（自動／手動）；只認最後一次 `Resync`；`PeerReady` 改鍵；session 紀錄與遺失計數；Q1 選定的載體；`ClockSync`、`ReceiveInputs` 的世代／epoch 判定。遊戲：跟隨 System＋手動加入閘。
- **拿掉**：`heldUntilAsked`、`early`、`LegMovesOn`、`AnnounceLeg`、`told`、outbox 空檢查、`MismatchedLeg` 的跟法。
- **缺陷**：無缺陷版。T1～T11 各有先失敗的測試。
- **代價**：搬 master 延後；wire 的上段變更要宣告修訂與核准。
- **估時量級**：約 35～50 h（含宣告修訂、核准、敵對檢查；三份提案估實作 28～50 h），停止線照宣告訂。

### B　s7-wip 當穩定版先合，協議卡搬 master 後做

- **做法**：照 s7-wip 收尾（文件、2 條存活突變、遊戲突變、compare.py、L1），合進 gyo2；協議卡在搬 master 之後。
- **依據**：記憶「穩定版本優先」——重大架構問題（推翻設計前提、跨模組調整）先完成穩定版本再重構，缺陷版要標明。
- **缺陷版要標明的**（RC＋核准頁＋dev_log）：(a) `PeerReady` 以連線為鍵，同世代換 Client World 收不到初始訊息（T4）；(b) 世代在 prepare 加一、beforeSwap 會跑新 World 的 net（T7）；(c) `LegMovesOn`、`AnnounceLeg`、outbox 空檢查、`MismatchedLeg` 是要拆的；(d) B-1 靠綁定後補救（多讀一次圖、收兩次整份）。
- **代價**：把確定要拆的遊戲程式先合進主線（使用者說的 (2) 的形狀）；(a) 是機制的缺口，和「有缺口的機制不先進主線」（使用者 2026-12-13）衝突，要使用者明說例外。
- **估時量級**：#527 收尾約 8～12 h；協議卡另約 35～50 h，含拆除。

### C　#527 不進這次搬 master

- **做法**：#527 不合併，分支留作協議卡的起點（不刪、不改寫歷史）。gyo2 照現況搬 master：新世代的訊息會套進舊 World（`net.zh-Hant.md:274` 的限界）、遊戲靠 `legsPlayed`。協議卡在搬 master 後從 #527 的 Engine commit 起做（內容同 A）。
- **代價**：推翻 `-1217-527-before-move`（使用者 12-17 選了「照順序」），要改 #529 閘門第 1 條；搬遷前的健檢 H 不涵蓋 net 接收端的改動；主線帶著已知錯的行為（F2）。
- **好處**：搬 master 最早。
- **估時量級**：#527 本身 0；協議卡約 35～50 h（搬 master 後）。

**推薦 A。** 理由：

1. 使用者 12-17 定了「#527 整張做完再搬」，理由是讓健檢 H 一次涵蓋 net 接收端（`-1217-527-before-move`）；A 照這個決定，只是把內容換成協議。
2. B 有機制的缺口（T4），又把要拆的程式先合進主線；C 讓主線帶著已知錯的行為。兩者都要使用者明說例外。
3. 補丁鏈的根（R1～R3）在 #527 的範圍內；分兩張卡等於讓同一個元件再被修一輪。

若搬 master 的時點比較重要，C 比 B 好：C 不把要拆的程式合進主線，B 會。

---

## 7. 要使用者決定的事（2026-12-18 全部定案）

各題第一行是定案；其下的選項與推薦是決定前的紀錄，不改。

**Q1　「去哪」的載體**（原 Q1 與 Q4 合併，敵對檢查 S8）
- **定案：B**（使用者 2026-12-18：「B，通用的連線範圍訊息」；HANDOFF `v8-arch-gyo2-1218-527-q1-where-generic`）。
- A：專用。W1 帶作者的描述位元組，Engine 映成 `NetServerWorld`；加入閘的手動判斷可用「描述相符」。作者寫得最少；Engine 多認得一個概念（「這是伺服器 World 的描述」），內容仍不解讀。
- B：通用。W1 只帶世代；Engine 提供「連線範圍的伺服器訊息」（W5：不經 World、不看 ready、信封帶送出 World 的世代），作者在每個伺服器 World 的 `PeerConnected` 送「去哪」，Client 取世代最大的；手動加入閘由作者放行。形狀同 Unity（RPC 在換 World 時跟著連線實體搬，`DriverMigrationSystem.cs:113-116`；遊戲手動加 `NetworkStreamInGame`）與 replicon（independent 訊息不看授權，`src/shared/message/server_message.rs:128-143`）。也順便回答 RC-NT30 後半（`independent` 也被扣）。
- 推薦 B：一個載體涵蓋「去哪」與其他跨 World 的事實（座位收據、踢出理由），Engine 只提供通用機制（AGENTS §1-1），兩家主參考都有對應。代價：作者多寫「取最新」與跟隨 System（範例遊戲示範）；膠水量和 A 同級（約 150～250 行＋測試，推論）。
- 不採「不改」：維持 World 範圍的事件＋綁定後看 `MatchInfo`，B-1 這一類（換 World 時不在場）沒有結構上的解。

**Q2　#527 的縮法**
- **定案：A**（使用者 2026-12-18：「A，把協議做進 #527」；HANDOFF `v8-arch-gyo2-1218-527-shrink-a-protocol`）。
- A：協議做進 #527（推薦）。B：s7-wip 當穩定版先合（缺陷版）。C：#527 不進這次搬 master。
- 理由見第 6 節。

**Q3　寫給未 ready 的 Peer 的伺服器訊息（推翻 X-15）**
- **定案：A**（使用者 2026-12-18：「A，丟掉並計數，作者在 PeerReady 補送」；HANDOFF `v8-arch-gyo2-1218-527-q3-drop-before-ready`）。
- A：丟並計數，作者在 `PeerReady` 送（推薦；replicon `src/lib.rs:576`；s7-wip 已這樣做，X-17 是卡片自己的評估，使用者尚未核准）。
- B：維持 `heldUntilAsked`。
- 推薦 A：`PeerReady` 之後留著沒有用途，而留著的佇列住在會死的 World（B-1 的路徑）。

**Q4　`PeerReady` 的鍵（改寫 `-1218-527-q4-peer-ready`）**
- **定案：A**（使用者 2026-12-18：「A，伺服器 World × Client epoch」；HANDOFF `v8-arch-gyo2-1218-527-q4-key-world-epoch`）。
- A：（伺服器 World × Client epoch）：同一世代裡 Client 換了 Client World 也再發一次（推薦）。
- B：維持每個伺服器 World 一次（s7-wip 的做法），同世代換 Client World 時作者自己補送。
- 推薦 A：B 讓作者在 `PeerReady` 送的初始訊息到不了第二個 Client World（T4）；`Resync` 本來就以 (世代, epoch) 為鍵，ready 跟它一致。

**Q5　「世代變了就換 Client World」的跟隨 System 放哪**（敵對檢查 S7）
- **定案：B**（使用者 2026-12-18：「B，只在範例遊戲示範，Engine 只保證契約」；HANDOFF `v8-arch-gyo2-1218-527-q5-follow-in-example`）。
- A：Engine 提供選用的跟隨 System（作者給建構函式與加入閘的判斷）。
- B：只在範例遊戲（Object_PvP）示範；Engine 只保證契約（世代變了，Client World 不再收新資料、發通知）。
- 推薦 B：何時換、要不要過場、Loading 畫面放哪是產品規則；Engine 已用閘門與通知保證「不換就收不到」，不會靜默錯。這一條是便利，不是機制的缺口。
- 不論選哪個，契約「世代變了，Client World 必須換；作者不能選不換」寫進 NT-13。

**Q6　握手 facts 只在握手比（D-6）**
- **定案：B**（使用者 2026-12-18：「B，移到 Resync，每個 Client World 加入時都比」；HANDOFF `v8-arch-gyo2-1218-527-q6-facts-at-resync`）。
- A：寫成 RC，等有點名的產品（伺服器的 World 之間登記不同）再做。
- B：協議卡把 World 的 facts 比對移到 `Resync`（replicon 在授權時比 `ProtocolHash`，`src/server.rs:269-293`）。
- 推薦 B：`Resync` 本來就是每個 World 的加入點；現況在換了登記的 World 上會靜默不一致，這是機制的缺口，不是功能需求。

**Q7　世代的公告點（R4）**
- **定案：A**（使用者 2026-12-18：「A，先寫 T7 重現，重現了就改公告點」；HANDOFF `v8-arch-gyo2-1218-527-q7-announce-at-swap`）。
- A：公告點改到換上那一刻，beforeSwap 期間新 World 的 net System 不碰連線層；先寫 T7 的失敗測試重現（推薦）。
- B：寫成 RC，不處理。
- 推薦 A：照現況，beforeSwap 失敗後舊 World 讀 Product 層的世代（#527 `Replication.cpp:803`），會把自己當成 g+1：Client 換 World 後要 g+1，舊 World 接受並把舊內容標成 g+1 送出——假換段＋內容錯配。facts 每幀由 `Send` 重設（`NetModule.cpp:154`），會自己恢復，世代不會。要先證明。

---

## 8. 不確定與風險

- **沒有建置、沒有跑測試**。第 0、4 節的時序（含 B-1 在本協議下收斂）都來自讀碼。
- **R4 未重現**（T7）：prepare 時就加世代、beforeSwap 跑新 World 的 net，在 beforeSwap 失敗時的實際行為（假換段＋內容錯配是推論）；beforeSwap 會不會跑到 `ReplicateOut`、把新 World 的資料標成舊世代送給已 ready 的 Peer，也未確認。
- **到達順序表 T1～T11 是協議層的**：同幀、同一次讀取的細分（例：W1 與 `ServerWorldReplaced` 在同一幀到時通知的時點）由實作卡補成逐條測試。
- **Q1＝B 的 W5 走產品通道**，和 W1（結構通道）之間沒有先後；作者用信封上的世代配對。手動加入閘下作者可在 W1 還沒到時就放行 `Resync(g')`（伺服器那時已換上，會回應），未逐條推過。
- **s7-wip 的兩條存活突變**在本協議下由哪些測試殺，是推論（6.1）。
- **對時的世代盲點**（`Replication.cpp:2818-2820`）：只讀了程式；新伺服器 World 的 tick 是否從 0 開始未查，影響大小未知。
- **`ReceiveInputs` 不比 epoch**（`Replication.cpp:2579`）：gyo2 的行為；#527 上是否已被 G13 等改過，未逐行比對。
- **W1 的讀取時點**：W1 由 Client World 的 `ApplyReplication` 交給連線層，所以沒有網路角色的 World 在跑時讀不到。那時連線本身也沒人 pump（`NetModule.cpp:76`）；長時間同步的 `ReplaceWorld` 期間存活檢查沒人推動、可能逾時，未查。
- **描述大小**：是否受 `maxMessageBytes` 限制、要不要分片，未查。
- **描述與 `MatchInfo` 重複**：arena 等 id 有兩個來源。建議描述只放「建 World 的鍵」，`MatchInfo` 留內容摘要供 `ContentMismatch` 檢查。
- **`PeerReady` 的時點**：`ReadClient` 在 `ReplicateOut`（`Main/Last`）裡跑，作者要到下一幀才看得到；是否把讀確認通道移到 `First`，屬實作細節，未定。
- **「延後 ready」**（等 Client World 生成完地圖才收整份，replicon `Disabled` 的用法）：沒有設計，列 RC。
- **改判定**：`ScenarioTests` 的 R1（「連上後寫的都收到」→「ready 後寫的」）、C11、G12、G14 等要走「改判定的檢證」；突變 `wg-unasked-messages-kept`、`pvp-legs-*` 等要退役或重新對應（提案 B 4.11 的清單，未逐條核對）。
- **別家**：Unity 換關的完整流程（subscene／prespawn 的 scene hash 是否「狀態式地告訴 Client 要載哪些」）沒讀；`GhostReceiveSystem.cs` 的行號來自提案，未抽查；Unreal、Source 是記憶、未查證；lightyear 不是獨立的第二家。
- **未讀全文的文件**：`disconnect-keep-seat-declaration`、`start-to-loading-declaration`、`orchestration.zh-Hant.md`、`net-channels-merge-approval`、#527 核准頁第 3～5 節、#527 dev_log。第 5 節對它們的判定只依 HANDOFF 的決定列與程式。
- **估時**都是量級，沒有分解到檔案，也沒有扣掉 #527 已花的時數。
- **敵對檢查已做一輪**（第 10 節），敵對檢查者也是 Opus：同重量的盲點只靠「脈絡分離」減少，沒有別的重量的檢查（navigator「ultracode 的 workflow 的模型」）。修訂 1 本身沒有再做敵對檢查。
- **Unity 的遷移**：只讀了 `DriverMigrationSystem`、文件與 `WorldMigrationTests`；ghost 送出狀態在遷移後從空開始、遷移後協議版本是否重比，是推論或未查。

---

## 9. 統合紀錄

### 9.1 三份提案各自的主張

- **提案 A（連線優先）**：根源是連線層只有裸世代號、沒有「伺服器在哪」的狀態（R1～R4）；加連線層的公告（`Announce`）、`Join`／`PeerJoined`；`independent` 改成連線範圍；世代改在第一幀加一；#527 推薦照 12-18 三題做＋拿掉 `heldUntilAsked`，公告留給下一張卡。
- **提案 B（資料形式與相容性優先）**：根源是 session 狀態拆在兩層、宣告是一次性訊息、綁定靠推斷；session 紀錄（連線層）／World 投影（World 層）；`Kind::ServerWorld` 在 Peer 建出時送；每個 Client 信封都當宣告；未綁定時 Client 訊息丟並計數；#527 推薦把協議做進同一個 PR。
- **提案 C（作者使用面優先）**：根源是「World＝場景」與「每收件者狀態在 World」疊在一起，沒人定義跨 World 的 session；`Accepted` 與 `WorldFacts` 帶 tag；選用的 `NetWorldTag` 綁定；從作者寫法比較三家；#527 推薦縮成穩定的單一路徑、協議另開卡。

### 9.2 主骨架

**以提案 A 的層劃分與狀態機為主骨架**（L1／L2／L3、「換 World 後還有沒有意義」的判準、伺服器每條連線的狀態機、Client World 的狀態機）。理由：

1. 它的根源分析最貼近程式：世代、epoch、要過的世代已在連線層，這是統合者抽查後確認的；它也是唯一看到 R4（世代在 prepare 加一）的，統合者抽查 `NetModule.cpp:331`、`:361` 與 `Product.cpp:992-1028` 確認了程式事實（行為仍是推論）。
2. 它的判準是一條，可套到以後的每個新狀態，符合「處理全局決策」而不是只修 #527。

### 9.3 併進來的點

- 提案 B：「同一件事不拆在兩層」寫進判準（4.1）；狀態／事件分類表（4.6）；`ServerWorld` 在**每個伺服器 World 建出 Peer 時**送（一處涵蓋新連線與換 World，取代 A 的「第一幀＋Respond」兩處、C 的 `Accepted`＋`WorldFacts` 兩處）；`ClockSync` 與 `ReceiveInputs` 的兩件發現（統合者抽查確認）；session 紀錄具名化；`Kind` 名稱 `ServerWorld`（與既有的 `ServerWorldReplaced` 一致）；描述只放「建 World 的鍵」。
- 提案 C：根源的表述（兩個對的決定疊在一起，沒人定義跨 World 的東西歸誰，2.3）；選用的描述比對（修訂 1 改成加入閘的手動模式，Q1）；其他產品的例子（4.10）；safehouse-phase2 §1.4「不新增膠水」要改寫；#527 縮法的推薦（穩定版、單一路徑，本文件的選項 A）；W1 的讀取在 `Current()` 之前（與 A 相同）。
- 提案 A：World 範圍的東西結束時要計數；世代時點與 facts 比對（Q6、Q7）；`independent` 的範圍（修訂 1 併入 Q1 的 B，放協議卡）。

### 9.4 否決的點與理由

| 提案 | 點 | 否決理由 |
|---|---|---|
| B | 每個 Client 信封都當宣告（任何通道讀到較大 epoch 就照 `Resync` 處理） | 不可靠的輸入也會觸發帳本重置，讓在途的舊 epoch 確認被丟（提案 B 自己也列為未證明）；`early` 的問題在【3】之後因果上已不會發生，不需要再加一層語意；replicon 也是一個明確的 `ProtocolHash` 入口 |
| B | 未綁定時 Client 訊息丟並計數、拿掉 `waitingClientMessages` | 它在 World 層內部、壽命一致，不是 B-1 那一類；推翻使用者 12-17 選的【3】沒有架構上的理由 |
| B | 綁定改成「綁到最新描述的世代、不改綁」 | 採其精神（綁定由明說的狀態決定），但具體改成「綁定的世代＝自己 `Resync` 要的那一代」，不必讓綁定依賴描述是否已到 |
| B | 協議版本維持 8、#527 推薦做完整協議 | 見第 6 節：wire 變更應有自己的宣告；版本號隨縮法決定 |
| C | `ConnectAccepted` 也帶 tag | 與 W1 重複；新連線的 Peer 建出時就會收到 W1 |
| C | `PeerLedger::epoch` 副本拿掉 | 不是協議的必要條件，降為實作時評估 |
| A | `Resync` 改名 `Join`、`PeerReady` 改名 `PeerJoined` | 不改行為的改名；`PeerReady` 是 12-18 已用的名字，維持 |
| A | 另開控制通道的選項 | `kFirstProductChannel` 從 4 變 5，影響每個產品的通道表；結構通道已保證順序 |
| A | #527 推薦「`LegMovesOn` 留作快路徑＋`MatchInfo` 跟隨」 | 兩條路並存，協議卡要拆；改推薦單一路徑（本文件 A） |

### 9.5 提案之間的矛盾，以源碼為準

- **Unity 的連線在不在 World 外**：主會話的前提說在外；A、B、C 都說在 World 裡。統合者抽查 `network-connection.md:3`：連線是實體，關掉時實體被刪。以「在 World 裡、但 World 不換」為準。
- **replicon 的帳本壽命**：B 寫「＝連線」，A、C 寫「＝授權」。抽查 `src/server.rs:1296-1306`：帳本元件是 `AuthorizedClient` 的 required components，以「＝授權期間」為準。
- **Unity 的 `NetworkStreamInGame` 行號**：卡片寫 `:84-90`，提案寫 `:82-91`；抽查為 `:82-91`（註解起於 82，struct 結束於 91）。
- **lightyear 是否獨立的第二家**：A 指出建在 replicon 上；抽查 `lightyear/Cargo.toml:245` 依賴 `bevy_replicon` 0.45.2，採 A 的說法。

---

## 10. 敵對檢查與修訂 1

敵對檢查者（Opus／high）只拿到本文件的統合版與使用者原話（開卡與 12-18），可讀源碼與參考實作。結果：blocker 5、should 7、nit 3。任務卡逐條抽查程式後修訂；blocker 的程式事實都成立。

| # | 等級 | 指摘（摘要） | 抽查 | 處置 |
|---|---|---|---|---|
| B1 | blocker | Unity 有 `DriverMigrationSystem`（換 World、保留連線），「三家都不換 World」錯 | 成立：`DriverMigrationSystem.cs:24-28`、`:113-116`；`client-server-worlds.md:110-114`；`WorldMigrationTests.cs` | 改 2.2 第 3 點、第 3 節表、共同點 6、含意；Q1 的 B 以它為對照 |
| B2 | blocker | `PeerReady` 以 Peer 為鍵，同世代換 Client World 不再發 | 成立：#527 `Replication.cpp:295-313` 的 `Resync` 重置帳本、改 epoch；s7-wip 以 `world.ready.insert(id)` 記連線 | ready 的鍵改（世代 × epoch）（4.3、Q4）；決定表 `-1218-527-q4-peer-ready` 改「改寫」；T4 |
| B3 | blocker | 標頭世代先於 W1 到，世代與描述不成對，B-1 的症狀換形回來 | 成立：`NetService.cpp:162` 每個封包的標頭帶 Product 層的世代 | 「最新」只由 W1 推進，標頭只當提示（4.3、4.6）；T1；決定表加 `-1217-diff-reset-q1-a2` 的根因類別 |
| B4 | blocker | beforeSwap 在新 World 跑一幀，W1 會從沒換上的 World 漏進連線層 | 成立：`Product.cpp:1021-1029`；`NetModule.cpp:108-116` 的註解 | 公告點改到換上那一刻、beforeSwap 期間不碰連線層（4.3）；T7；Q7 改寫 |
| B5 | blocker | 推薦的縮法把使用者不喜歡的 `b1-follow-matchinfo` 當唯一路徑；缺陷不只是效能 | 成立（文件自相矛盾：4.8 說只有 Engine 做得到） | 第 6 節重寫：6.2 三題的處置表；選項改為 A 協議做進 #527（推薦）、B s7-wip 當穩定版（依「穩定版本優先」，缺陷列全）、C 不進這次搬 master |
| S6 | should | R4 的事實與影響寫錯（facts 每幀重設；舊 World 讀 Product 層世代） | 成立：`NetModule.cpp:154`；#527 `Replication.cpp:803` | 2.1、2.3 R4、Q7 改寫 |
| S7 | should | 世代變了 Client World 就非換不可，作者只能決定換成什麼 | 成立（NT-13 (1)＋Q2＝B 推出） | 契約寫進 4.3、4.8；跟隨 System 放哪成為 Q5 |
| S8 | should | Q1-B 與 Q4-A 是同一個通用機制，不該拆開判 | 同意 | 合成 Q1（A 專用描述／B 通用連線範圍訊息）；**推薦由統合版的 A 改成 B**（一個載體、Unity 與 replicon 都有對應、Engine 只提供通用機制） |
| S9 | should | 預設不比描述時，B-1 只是可收斂，不是結構上消失 | 成立 | T5 寫實：手動加入閘的產品結構上不發生，自動的會多收一次整份 |
| S10 | should | Unbound 期間可能要過兩個世代，綁定有歧義 | 成立：#527 `Replication.cpp:2378-2387` 會再送 | 只認最後一次 `Resync`，較早的資料丟並計數（4.3）；T9 |
| S11 | should | 決定表漏了 `-1217-527-design-questions` (1)、`-1217-diff-reset-q1-a2`、`-1217-527-stop-four` | 成立 | 三列補進第 5 節；4.5 加到達順序表 |
| S12 | should | World 結束時的計數若記在 World 的 Resource 上會一起消失 | 成立 | 計數放 L1 的 session 紀錄（4.2、4.5） |
| N13 | nit | D-6 實質是改寫 | 同意 | 改「改寫（待 Q6）」，統計更新 |
| N14 | nit | Unity 的協議比對是在連上後以 RPC | 未抽查（引行號照錄） | 第 3 節分歧改寫，標未抽查 |
| N15 | nit | Unbound 且描述不符的 World 收不到事件 | 同意 | 由手動加入閘取代「描述比對」：作者每幀看「去哪」（Q1＝A 讀 `NetServerWorld`，Q1＝B 讀連線範圍訊息）決定放行 |

**修訂 1 也併入**：s7-wip（卡片暫停前未提交的 S7）在本協議下的去向（6.1），由主會話 2026-12-18 轉來當「照 case 補」的參考樣本，不當設計前提。

