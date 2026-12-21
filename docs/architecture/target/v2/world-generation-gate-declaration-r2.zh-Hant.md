<!-- batch: v2-world-generation-gate -->
# 事前宣告 修訂 2：World 轉換協議（`v8-arch-gyo2-world-generation-gate`，PR #527）

2026-12-18 新建。Owner：net Module（「任務卡」World 世代閘門）。**狀態：使用者 2026-12-18 核准（「核准 #527 宣告修訂 2」，`bd022c21b`，HANDOFF `-1218-527-r2-approved`）；敵對檢查修訂 1 的 Q8、Q9 使用者已定（`-1218-527-q8-worldswap`、`-1218-527-q9-refuse-world`，gyo2 `b6f32fa45`）。動工中（S10 起）。**

**修訂紀錄**
- 初版 `6212a36bb`；第 10 節理由改寫 `bd022c21b`（使用者核准的版本）。
- 敵對檢查修訂 1（2026-12-18）：Opus／high 子代理，只給本宣告與使用者原話（Q1～Q7、補丁鏈的意見、第 10 節、核准），可讀源碼；不給設計文件、HANDOFF 與我的推理。blocker 1、should 9、nit 4。我抽查了程式事實（`ReceiveNet` 掛在 `First`、`TakeEvents` 取了就清空、`SetFacts` 建立 `ServerHost`／`ClientSession`、`ConnectAccepted` 的 World 欄位與讀者、`WorldGeneration` 的先例），都屬實。全部採納：
  - blocker：facts 不一致時結束連線＝World 的事造成連線的後果 → Q9。
  - 特別問題（主會話指定）：T7 沒重現時存活記號是否仍必要 → 必要（W1、W5、Client 都依賴換上的時點），而且應寫進宣告、不留給停止條件（停止條件是給動工前不可知的事；T7 在 S10 寫時 W1 還沒有行為，偵測不到這條路；綁在 T7 上等於改 Q7 的範圍）→ 2.1 拆成 2.1a（無條件，Q8）與 2.1b（T7）。
  - should：2.1a 的清單補齊、統一的閘；T7 加 prepare 失敗；2.1b 列全讀世代的地方；`SetFacts` 順便建立 host／session 的處理；`ConnectAccepted` 的 World 欄位；T3 拆成已綁定／未綁定、同一幀多則 W1；`PeerReady` 的契約改「之後寫的保證、之前的不保證」；World 結束時的計數改邊寫邊計；存活記號沒比過 Orchestration 的既有做法 → Q8。
  - nit：停止條件的例外（T7、R1-K3）；beforeSwap 跑到 `ReceiveNet` 的前提；2.3 引文的出處；2.1 兩點為何都要。
  - 估時 +3 h（`[wt-bs-*]`、F4、T3 拆開、Q8／Q9 的實作）：54 h，停止線 81 h。
- Q8、Q9 定案（2026-12-18）：2.1a 照 Q8＝A 改寫（Orchestration 的 `WorldSwap`）；2.7 照 Q9＝A 改寫（`ResyncRefused`）；F1～F3 改寫成「連線還在、事件、重建後 ready」；第 7 節加 Orchestration 頁；估時 +1 h（Orchestration 層的測試、O-8、突變）：55 h，停止線 82 h。 作者 Opus 5.5／high。上段：net 的 wire（新 `Kind`：`ServerWorld`、`ResyncRefused`；`Resync` 與握手的內容）、公開介面（`PeerReady`、`ServerWorldRefused`、連線範圍的伺服器訊息、加入閘）、**Orchestration 的公開 Resource `WorldSwap`（Q8）**、Design Invariants（NT-12、NT-13；Orchestration 的 O-8）、遊戲的網路訊息。

- 依據：World 轉換協議設計（PR #532，`world-transition-protocol-design.zh-Hant.md`，讀的是 `origin/claude/gyo2-world-transition-design-9c9aac`，§7 定案尚未寫回文件）。以下的「設計 4.3」等都指那份文件。
- 使用者的決定（HANDOFF，gyo2 `a936b10aa`）：
  - Q2「A，把協議做進 #527」→ `-1218-527-shrink-a-protocol`（範圍、保留與拿掉的清單）
  - Q1「B，通用的連線範圍訊息」→ `-1218-527-q1-where-generic`
  - Q3「A，丟掉並計數，作者在 PeerReady 補送」→ `-1218-527-q3-drop-before-ready`
  - Q4「A，伺服器 World × Client epoch」→ `-1218-527-q4-key-world-epoch`（改寫 `-1218-527-q4-peer-ready`）
  - Q5「B，只在範例遊戲示範，Engine 只保證契約」→ `-1218-527-q5-follow-in-example`
  - Q6「B，移到 Resync，每個 Client World 加入時都比」→ `-1218-527-q6-facts-at-resync`
  - Q7「A，先寫 T7 重現，重現了就改公告點」→ `-1218-527-q7-announce-at-swap`
- 本修訂**取代**原宣告（`world-generation-gate-declaration.zh-Hant.md`）的：5.3 的 S4【3】以外的上行規則（綁定的來源）、5.4 通知、5.5 的 X-15 段與 S7 段、5.6 第 2～5 條、第 6 節（`LegMovesOn`、「全部交出才換」、S7 的第二條路）、9 的第二批突變、10 的估時與停止條件。原宣告其餘照舊。
- 程式基準：本分支 `192c87582`（`6a308efb8`＋merge gyo2 `a936b10aa`，merge 只帶進 HANDOFF）。行號都是它的。
- s7-wip（`build/evidence/v8-arch-gyo2-world-generation-gate/s7-wip.diff`，未提交）：設計 6.1 判為「保留」的列，動工時從它取回；「改寫」「被取代」的不取。
- **不參考 master**（`gyo2-no-master-algorithms-data`）。
- 宣告階段只讀碼與寫文件，沒有建置、沒有跑測試。

---

## 1. 範圍：留下、取回、拿掉、加

照 `-1218-527-shrink-a-protocol`。

**留下（已在分支上）**：Engine `739d7311f`（閘門＋暫停）、`43df5747a`（未綁定不綁舊世代）、`b5cdc06be`（暫停改推導）、`e29a4a77b` 的【2】【3】部分（每個 Client World 都 `Resync`；未綁定不送 Client 訊息與輸入）、`5b1538693`（S6 修正）、`6a308efb8`（C4456）；`d5feebe9b` 的「拿掉 `legsPlayed`」（`MatchInfo` codec 11）。

**從 s7-wip 取回（設計 6.1 的「保留」列）**：
- 拿掉 `PeerLedger::heldUntilAsked`；就緒前寫的計 `serverMessagesWithheld`、不留（Q3）。
- 拿掉 `NetInbox::early`、`earlyDroppedWithPeer`；比帳本新的 epoch 計 `StaleEpoch`（`-1218-527-remove-early`）。
- R1 改成「就緒後寫的每一則都送到」；C10 後半、`[nc-dropped]`、G8 `[wg-g8-not-held]`、G12 的改寫；C10b、C10c、G14 拿掉。
- `PeerReady` 的事件本身與 `ReceiveNet` 的發法（鍵照第 2.4 節改寫，不照 s7-wip）。

**拿掉（已在分支上的）**：`heldUntilAsked`、`early`（同上）；遊戲的 `LegMovesOn`、`AnnounceLeg`、`NextLeg::told`（與 s7-wip 的 `NextLeg::ready`）、`MoveOnToNextLeg` 的 `NetOutbox` 空檢查、Client 的 `NoteLegMove`／`SimLegs` 的「兩者都到才換」；s7-wip 的 `MismatchedLeg` 跟法不取回。

**加**：第 2 節（Engine）、第 3 節（遊戲）。

---

## 2. Engine（net）

判準一條（設計 4.1）：**換 World 之後仍有意義的放連線層；描述「這個 World 的內容送到哪」的放 World 層，隨 World 結束，結束時計數。**

### 2.1 換上之前不碰連線層（2.1a）、World 自己的世代（2.1b）

**〔敵對檢查修訂 1 改寫〕** 原文把兩件事都綁在 T7 上。敵對檢查指出：W1 的排入時點（2.2）、W5 在 beforeSwap 寫的計數（2.3）、Client 端的 beforeSwap 都依賴「換上那一刻」，和 T7 測的（世代被提前加一）是不同的事。所以拆成兩件；**2.1a 無條件做、做法是 Orchestration 的 `WorldSwap`（使用者 Q8＝A，改了已核准的「不改 Orchestration」與 Q7 的適用範圍）**；2.1b 照 T7。

- **現況**（讀碼）：
  - beforeSwap 在新 World 上跑（`Product.cpp:1022-1031`，`RunWith(*fresh, ...)`）。beforeSwap 列的 schedule 含 `First` 時，新 World 的 `ReceiveNet`（`NetModule.cpp:258` 掛在 `First`）會 `Pump` 連線層（`:73`）、`TakeEvents`（`:80`，取了就清空，`ServerHost.hpp:58-59`）、為每條連線建 Peer 並發 `PeerConnected`（`:84-101`）。Client 的新 World 會 `SetTarget`、在 `ApplyReplication` 把舊 Client World 的結構與產品通道訊息 Pop 走、送新 epoch 的 `Resync`（`Replication.cpp:2350-2420`）。Object_PvP 的 `ReplaceWorld("Game", {})`（`PvpWorld.cpp:2561`）沒有 beforeSwap，但機制要對任何作者成立。
  - 伺服器 World 在 net 的 prepare 時 `BeginServerWorld()` 把 Product 層的 `generation_` 加一（`NetService.hpp:163`，`NetModule.cpp:361`），並 `SetFacts(..., true)`（`:378`）。之後的失敗都留下 g+1：後面的 prepare 函式失敗（`Product.cpp:993-996`）、beforeSwap 失敗、Step 5 的 extract reader 失敗（`:1034-1053`）。`ReplicateOut`（`Replication.cpp:803`）、標頭（`NetService.cpp:162`）、`ReceiveInputs`（`:2640`）、`ReceiveClientMessages`（`:2753`）讀的都是 Product 層的「現在」。
  - 現況已有的、和 T7 無關的缺口：新 World 在 beforeSwap 吃掉 `Disconnected`，替換失敗後舊 World 永遠看不到那次斷線（留下 zombie Peer、不發 `PeerDisconnected`）；Client 的新 World 在 beforeSwap Pop 走舊 Client World 的資料。
- **2.1a 換上之前不碰連線層（無條件；Q8＝A）**：
  - 一個有網路角色的 World 在**換上之前**（prepare、beforeSwap 期間），它的每個 net System 都把連線層當不可用：伺服器不 `Pump`、不 `TakeEvents`、不建 Peer、不發 `PeerConnected`、不排 W1、不送 W5（寫了計數，2.3）、不 `Flush`、不設 facts；Client 不 `SetTarget`、不 Pop 任何通道、不送 `Resync`、輸入、Client 訊息，不對時。統一在 `NetWorldLink` 上一個閘，所有 net System 先經過它（不逐個 System 判斷）。
  - 換上之後的第一幀：伺服器在 `ReceiveNet` 公告自己的世代、為每條連線建 Peer、排 W1；Client 照常。
  - **「換上了」由 Orchestration 明說（Q8＝A）**：Orchestration 新增公開 Resource `WorldSwap{swappedIn}`（`engine/orchestration/include/engine/orchestration/`，暫名照命名規範定）。
    - 寫的時點：`MakeExecutor` 建 World 時（prepare 之前）寫 `false`，和 `WorldGeneration` 同一處（`Product.cpp:482-488`）；換上（Step 6，`Product.cpp:1090-1102`）時寫 `true`；Product 起始時的 World 在建好、成為那個位置的 World 時寫 `true`。替換失敗時新 World 被丟掉，從沒成為 `true`。
    - 和 `WorldGeneration`、`ExtractSourceSwaps` 同一個做法：Orchestration 在兩次 Run 之間把它知道的事實寫進 World，Module 讀；Orchestration 不知道 net。`HashValue` 照 `WorldGeneration` 的先例（逐欄）。
    - net 的閘：`NetWorldLink` 上一個函式讀 `WorldSwap`，所有 net System 先經過它。
    - 比過（使用者已定）：net 自己的存活記號——靠 World 銷毀的時點推斷、依賴 NT-E3，是推斷不是明說。對照：Bevy 的 `OnEnter`／`OnExit`；Unity `DriverMigrationSystem` 由遊戲明確呼叫（`DriverMigrationSystem.cs:24-28`）。
    - Orchestration 層的測試（只測它自己的機制，`tests-protect-mechanism-by-layer`）：`[o-worldswap-before]`（prepare 與 beforeSwap 期間是 `false`）、`[o-worldswap-after]`（換上後第一個 Run 起是 `true`）、`[o-worldswap-failed]`（替換失敗時被丟掉的 World 從沒 `true`、舊 World 仍 `true`）、`[o-worldswap-start]`（起始的 World 是 `true`）。
  - 先失敗的測試：`[wt-bs-w1]`（beforeSwap 跑 `First` 之後失敗：Client 收不到 W1{g+1}、沒有通知）、`[wt-bs-events]`（beforeSwap 期間斷線，替換失敗後舊 World 發 `PeerDisconnected`、刪 Peer）、`[wt-bs-client-pop]`（Client 的新 World beforeSwap 後失敗：舊 Client World 收到它的結構與訊息，沒有新 epoch 的 `Resync`）。
- **2.1b World 自己的世代（Q7：T7 重現了才做）**：
  - 每個伺服器 World 在 prepare 拿到自己的世代，存在 `NetWorldLink`。讀「世代」的每一處都改讀它：`ReplicateOut`、標頭的戳、W1、W5 的信封、`ReadClient` 的 `Resync` 比對、`ReceiveInputs`、`ReceiveClientMessages`。Product 層分成「發號用的計數」與「公告中的世代」（換上時由 2.1a 推進）。
  - 為什麼 2.1a 之外還要 2.1b：2.1a 只讓沒換上的 World 不碰連線層；替換失敗時 Product 層的計數已是 g+1，舊 World 仍讀它，標頭、`ReplicateOut`、輸入與 Client 訊息的世代比對都會錯（T7）。2.1b 讓每個 World 只用自己的。
  - T7 寫不出失敗：照實記「不會發生」與原因，2.1b 不做；2.1a 照做（它由 `[wt-bs-*]` 守）。
  - `DropOldFirst`：舊 World 先銷毀；新 World 在 beforeSwap 期間仍未換上（2.1a 照樣不碰連線層）；beforeSwap 失敗時 Product 結束（`ReplaceOrder::DropOldFirst` 的定義）。

### 2.2 W1：伺服器公告的 World（Q1＝B，只帶世代）

- 新增 `Kind::ServerWorld`（伺服器 → Client，`kStructureChannel`）：`Head(kind, generation, epoch=0)`，沒有內容。
- **排入時點**：換上的伺服器 World 為一條連線建 Peer 時，對那條連線排一則（新連線與換 World 都是這一處，設計 9.3）。不看 ready。
- Client：`ApplyReplication` 在 `Current()` 判世代之前讀它，交給連線層（`ClientSession` 記「公告的世代」，只增；舊的、重複的忽略）。不寫進 World 的複製狀態。
- **Client 的「最新世代」只由 W1 推進**（設計 4.3、敵對檢查 B3）。封包標頭的世代只當診斷，不觸發 `Resync`、不觸發通知；`NewestGeneration`（`Replication.cpp:2303`）改讀 W1 推進的值。`ConnectAccepted::worldGeneration` 拿掉（2.7）。
- **〔敵對檢查修訂 1〕通知**：每讀到一則比已通知的新的 W1，就照順序發一次 `ServerWorldReplaced`；同一幀讀到多則也各發一次（現況同一幀只推最新的一則，`Replication.cpp:2582`）。
- 協議版本仍是 8（gyo2 是 7，#527 還沒合併；`Handshake.hpp:36-39` 版本 8 的說明改寫）。

### 2.3 W5：連線範圍的伺服器訊息（Q1＝B）

- **登記**：`NetEntry::ServerMessage<M>` 之後呼叫 `NetEntry::ConnectionScoped<M>()`（暫名）。**取代現在的 `Independent<M>()`**：「不等結構」是它的子集（連線範圍的訊息不等任何 World）。`Independent` 的使用者只有 `ChannelTests.cpp:168`，改用它（改判定的檢證）。比過：保留 `Independent` 另加一種——兩種「不等」並存，作者要分辨；`independent` 的範圍併入 Q1＝B 是設計第 5 節 NT-12 (4) 列的判定。
- **伺服器**：寫進 `Message<M>` 後，由收集的 System 直接交給連線的可靠佇列（登記的產品通道），**不經 `NetOutbox`、不看 ready**。信封的世代＝送出它的 World 自己的世代（2.1）。`recipient` 照舊（nullopt＝每條連線）。beforeSwap 期間（2.1 的「不碰連線層」）寫的：不送、計數（session 紀錄，2.6）。
- **Client**：連線層收著；有網路角色的 Client World 每幀交出（含 Unbound，不看綁定、不看世代）。交出的形狀帶世代：`FromServerWorld<M>{generation, message}`（暫名）。交出一次就不再交（事件，不是狀態）；「取最新」由作者做（HANDOFF `-1218-527-q1-where-generic` 決定列的文字「Client 取世代最大者」，不是使用者原話），範例遊戲示範（第 3 節）。沒有網路角色的 World 在跑時，連線沒人 pump，訊息留在傳輸層（同現況）。
- 比過「Engine 在連線層保留最新值、每個 Client World 都讀得到」：那是 Engine 認得「狀態」的語意；Q1＝B 選通用的訊息，取最新屬作者。

### 2.4 ready 與 `PeerReady`（Q3、Q4）

- 伺服器 World 的 Peer ＝「這條連線在這個 World 的在場」。**ready 的鍵是（伺服器 World × Client epoch）**：這條連線最後一次 `Resync` 要的是本 World 的世代，且帳本的 epoch＝那次 `Resync` 的 epoch。
- `PeerReady{peer, userId, epoch}`：每個（伺服器 World × epoch）發一次。同一世代裡 Client 換了 Client World、帶新 epoch 再 `Resync`，帳本重置、再發（T4）。`Resync` 在 `Main/Last` 讀（`ReadClient`），所以作者在下一幀的 `First` 之後看到；讀確認通道移到 `First` 不在本卡做（設計第 8 節，列 RC）。
- 未 ready：不送結構、值、Resource；寫給它的 World 範圍伺服器訊息丟並計數（`serverMessagesWithheld`），不留（s7-wip 取回）。
- **〔敵對檢查修訂 1〕判定的時點**：訊息在送出的那一刻（`ReplicateOut`，`Main/Last`）看 ready；ready 由同一個 `ReplicateOut` 裡先跑的 `ReadClient` 讀到 `Resync` 時成立（`Replication.cpp:888-889`），沒有固定步的幀寫的訊息留在 `NetOutbox` 到下一個 tick（`:804-815`）。所以契約寫成：**`PeerReady` 之後寫的保證送到；之前寫的不保證**（多半丟並計數，送出時已 ready 的會送到）。G16、P1 不斷言「之前寫的一定被丟」。
- 作者的 `PeerReady` 處理在同世代可能被叫多次，補送的內容要可重送（net 頁寫明）。

### 2.5 Client：加入閘與綁定

- **加入閘**：`NetWorldOptions::join`（暫名）＝`Automatic`（預設）／`Manual`。
  - 自動：連線層公告了 g（W1），就送 `Resync(g, e)`；公告變大就再送（現況的重送規則，來源改成 W1）。
  - 手動：作者寫 `JoinServerWorld{generation}`（暫名，World 訊息）時送 `Resync(那個 g, e)`。
  - 對照：Unity `AutomaticStateReplication` 關掉後由遊戲加 `NetworkStreamInGame`（`NetworkStreamConnectionComponent.cs:82-91`）；replicon 自訂授權（`src/lib.rs:556-563`）。
- **綁定的世代＝最後一次 `Resync` 要的那一代**（明說，不推斷；設計 4.3、敵對檢查 S10）。現在的 `Current()`（`Replication.cpp:2278-2300`）「帶本 epoch、不舊於最新的第一則」改成：未綁定時，只收世代＝`askedGeneration` 的；別的世代計 `StaleGeneration`（較舊）或 `NewerGeneration`（較新）。
- **契約（Q5）**：世代變了（W1 公告 g' > 綁定的 g），這個 Client World 不再收 g' 的任何東西，發一次 `ServerWorldReplaced{g'}`；作者**必須**換 Client World，只決定換成什麼、何時換。Engine 不提供跟隨 System。
- 未綁定時不送 Client 訊息與輸入（【3】照舊）。

### 2.6 session 紀錄與 World 結束時的計數

- `NetService` 每條連線一份具名的 session 紀錄（暫名 `NetSession`）：Client World 的 epoch、最後一次要的世代（現在散在 `ServerHost` 的 epoch 與 asked generation，`ServerHost.hpp:64-70`、`:81`）、**World 結束時的遺失計數**：
  - 伺服器：舊 World 的 `NetOutbox` 沒送出的、`NetInbox` 沒交出的、beforeSwap 期間寫的連線範圍訊息。
  - Client：Client World 換掉時 `waitingClientMessages` 留著的（【3】補計數）。
- **〔敵對檢查修訂 1〕邊寫邊計**：寫進 `NetOutbox`／`NetInbox`／`waitingClientMessages` 時，在 session 紀錄的「這個世代還留著的」加一，送出、交出時減一。連線層公告新世代（2.1a，換上那一刻）時，舊世代還留著的轉成遺失計數；Client 換 Client World 時同理（以 epoch 為鍵）。不在銷毀時讀別的 Resource（銷毀順序未確認），也不計在會跟著 World 消失的 Resource 上（設計 4.5、設計的敵對檢查 S12）。作者從 `NetService` 讀。
- `PeerLedger::epoch` 這類從連線層抄來的副本：能直接讀 session 紀錄就拿掉（S11 判）。

### 2.7 facts 分兩類（Q6）

`HandshakeFacts`（`Handshake.hpp:77-88`）與握手的比對（`CompareFacts`，`Handshake.cpp:30-57`）逐項分：

| 項目 | 現在從哪來 | 屬於 | 比對的時點（本修訂） | 理由 |
|---|---|---|---|---|
| `protocolVersion` | `kNetProtocolVersion` | **連線** | 握手（照舊） | wire 本身的版本；不同就連封包都讀不了 |
| `protocolHash` 的傳輸部分 | `NetService::TransportHash()`：產品通道、wire 設定（`NetModule.cpp:50`，NT-12 (2)） | **連線** | 握手 | Product 層，一個 Product 一份，跨 World 不變 |
| `protocolHash` 的登記部分 | `NetRegistry::Hash()`：這個 World 登記的 Component、Resource、訊息、輸入與 codec 版本（`NetModule.cpp:49`） | **World** | `Resync` | 每個 World 各自登記；伺服器換到登記不同的 World 時現在沒人比（`ServerHost.cpp:68` 只在握手） |
| `stepNanoseconds` | World 的 `FixedTime` | **World** | `Resync` | World 的 Resource |
| `idRange` | World 的 `RangeAllotter` 或 `NetWorldOptions::idRange` | **World** | `Resync` | 比的是這一對 World 的範圍重疊 |
| `fingerprint` | World 的權威策略（`ConsistencyFingerprintOf(world)`） | **World** | `Resync` | World 的策略 |
| `userId`、`token`、`salt`（`ConnectRequest`） | Client | 連線 | 握手（不是 facts，列出以免漏） | 身分與握手 |

- `protocolHash` 拆成兩個值：`transportHash`（連線）與 `registrationHash`（World）。
- **wire**：`ConnectRequest` 只帶連線的 facts；`Resync` 加上 Client World 的 World facts（設計 W3 寫「格式不動」，是 Q6 定案之前的；Q6＝B 推翻這一點，列進核准頁）。
- **伺服器**：`ReadClient` 讀到 `Resync`，**只在它要的世代＝本 World 的世代時**用這個伺服器 World 的 World facts 比（敵對檢查修訂 1：別的世代的 `Resync` 不比，免得拿 g+1 的 facts 比 g 的 Client World 而誤判）。一致 → ready。
- **不一致時拒絕的是 World，不是連線（Q9＝A；改了已核准的「以既有的理由結束連線」）**：
  - 伺服器回一則 `ResyncRefused{generation, reason, detail}`（新 `Kind`，`kConfirmChannel`；reason 用既有的 `ProtocolMismatch`、`StepLengthMismatch`、`IdRangeOverlap`、`FingerprintMismatch`，detail 寫是哪一項）。那個 Peer 不 ready、計數（`PeerLedger` 的拒絕數），連線保留；之後同一個連線再送的 `Resync`（新 epoch、對的登記）照常比、一致就 ready。
  - Client：那個 Client World 讀到 `ResyncRefused`（世代＝它要的、epoch＝它的）時發 `ServerWorldRefused{generation, reason, detail}`（暫名），不綁定。作者照 Q5 的契約換 Client World 再 `Resync`。別的 epoch 的 `ResyncRefused`（較早的 Client World 的）丟並計數。
  - 理由：Q6 把比對從連線搬到 World，後果也要跟著留在 World 層（第 2 節開頭的判準）；GYO 的連線活過 World，replicon 一條連線只對一個 World（`bevy_replicon/src/server.rs:269-293` 的斷線＝拒絕那個 World），不能照搬。
  - 比過（使用者已定）：B 再讓 W1 帶 facts、Client 先比（推翻 Q1 的「W1 只帶世代」）；C 結束連線（原宣告）。
- `NetService::SetFacts` 每幀重設（`NetModule.cpp:154`）與 prepare 時的設（`:378`）拿掉：World facts 由 World 自己在 `ReadClient` 時算，連線層只留連線的 facts。這也拿掉 R4 的 facts 那一半。**〔敵對檢查修訂 1〕** `SetFacts` 現在順便建立 `ServerHost`（`NetService.cpp:50-56`，第一次呼叫時）與每幀的 `ClientSession`（`:59-72`）；拿掉後改成明說的建立：伺服器在第一個換上的伺服器 World 的 `ReceiveNet`、Client 照 `SetTarget`（現在就是 `SetTarget` 決定要不要連），建立時帶連線的 facts。
- **〔敵對檢查修訂 1〕`ConnectAccepted` 的 World 欄位拿掉**：`tick`、`stepNanoseconds`、`worldGeneration`、`idRange`（`Handshake.hpp:107-115`，取自 World facts，`ServerHost.cpp:156-157`）都是 World 的事實，換 World 就過時。讀者只有 `NewestGeneration` 的世代（改讀 W1）與 `SyncClock` 的 tick（2.8 改成只用綁定世代的戳，綁定前不估）；步長與範圍只有 `SessionTests.cpp:83-86` 讀。拿掉後 `Accepted` 只帶 `connectionId`、`salt`（握手 wire，協議版本 8 內）。
- `NetService::SetFacts` 每幀重設（`NetModule.cpp:154`）與 prepare 時的設（`:378`）拿掉：World facts 由 World 自己在 `ReadClient` 時算，連線層只留連線的 facts。這也拿掉 R4 的 facts 那一半。

### 2.8 World 層只吃綁定世代的東西

- `SyncClock`（`Replication.cpp:2835-`）：只用世代＝綁定世代的標頭戳（現在任何世代的 `RemoteStamp` 都用）；未綁定時不估（同握手前）。
- `ReceiveInputs`（`Replication.cpp:2611-`）：補 epoch 判定（現在只比世代）；epoch 不是帳本的計 `StaleEpoch`。

---

## 3. 遊戲（`object_fps_pvp`）：範例的跟隨

- **Match**：每個伺服器 World 在 `PeerConnected` 時，對那個 Peer 送一則連線範圍的 `WorldLeg{arenaId, teamRulesId, stageId}`（暫名；`LegMovesOn` 的 codec，語意改成「這個伺服器 World 是哪一段」）。換段只是 `ReplaceWorld`：不再先告知、不記 `told`、不看 `NetOutbox`。`MoveOnToNextLeg` 在 `due` 時就換（`EndLeg` 在 `Update`，換在幀與幀之間）。
- **Client（跟隨 System，範例）**：
  - 收到的 `FromServerWorld<WorldLeg>` 照世代記進一個跨 World 帶著的 Resource（`CarryOver`），只留世代最大的幾則。
  - `ServerWorldReplaced{g'}` 到了，且 g' 的段已知 → 照它 `GameAgainOn`；段還沒到就等它到（T12）。
  - Client World 用**手動加入閘**：建它時記下為哪一段建；只在知道的段裡、世代 g 的段＝自己的段時寫 `JoinServerWorld{g}`。段不同就照 g 的段重建（B-1，T5）。
  - Client 的 `ContentMismatch` 分支（`LeaveOnEnd`，`ClientWorld.cpp:2805-2814`）保留：它是內容不合時的保護，不是換段的路。
- **`PeerReady`**：Object_PvP 現在不用這個機制（`SeatPlayers`，`PvpWorld.cpp:1240`，不寫 World 範圍的伺服器訊息），不加示範訊息。契約的 Engine 那一半在 Engine 層驗證，作者那一半寫在 net 頁（第 10 節，使用者已定）。
- **換段時留在舊 World 的伺服器訊息**：拿掉 `NetOutbox` 空檢查後，換段那一幀寫的 World 範圍訊息（例：`kMatchFlowChannel` 的 `CarriedReceived`、`LeftMatch`）會隨舊 World 結束、計入遺失。S13 逐則查哪些可能在換段前幾幀寫、Client 跨段還需要；需要的改成連線範圍（W5），並寫先失敗的測試；都不需要就照實記錄理由。
- 文件：`NetChannels.hpp:8` 的說明、`game-flow-declaration.zh-Hant.md:120`、`:295`、`gateway-client-handoff.zh-Hant.md:68`。

---

## 4. 到達順序（設計 4.5 的 T1～T11，加 T12）

每一條是先失敗的測試，或寫明為什麼不會發生。新 API（W1、W5、加入閘、`PeerReady` 的 epoch）先加**只有宣告、沒有行為**的版本讓測試編得過，測試在執行時失敗（S10 留輸出）。測試名的 `[tag]` 是暫定。

| # | 時序 | 期待（本協議） | 測試（先失敗的理由） |
|---|---|---|---|
| T1 | 標頭 g+1 比 W1{g+1} 先到 | 不 `Resync`、不通知；W1 到了才做 | `[wt-t1]`：W1 用丟包延後。現況看標頭就重送 `Resync`、發通知 → 失敗 |
| T2 | W1{g+1} 丟包 | 重送前不 `Resync(g+1)`；伺服器不送 g+1 的資料 | `[wt-t2]`：丟第一次的 W1。現況靠標頭推進 → 失敗；另斷言重送後收斂 |
| T3 | 伺服器連換兩次（g → g+1 → g+2） | 〔修訂 1 拆開〕**已綁定 g 的 Client World**：通知 g+1、g+2 各一次、照順序（同一幀到也各一次），不送 `Resync`。**之後建的、未綁定的 Client World**：自動閘照公告的最新世代送 `Resync(g+2)`，只認 g+2；若它在 W1{g+1}、W1{g+2} 之間建好，先後送 `Resync(g+1)`、`Resync(g+2)`，只認後者 | `[wt-t3-bound]`、`[wt-t3-same-frame]`、`[wt-t3-unbound]`：W1 不存在 → 失敗（G7 現在看標頭，判定的來源改，見 6） |
| T4 | 同一世代裡 Client 換 Client World | `Resync(g, e+1)` → 帳本重置 → `PeerReady{e+1}` → 作者重送的初始訊息到新 Client World | `[wt-t4]`：s7-wip 的鍵是連線、現況沒有 `PeerReady` → 失敗 |
| T5 | 換段前一刻才連上（B-1） | 手動閘：為 X 建的 World 不放行 g+1，作者換成 Y 再 `Resync(g+1)`；自動閘：X 綁 g+1 收一次整份，再照契約換（多一次整份） | 遊戲 `[pvp-legs-just-connected]`（`b1-failing-test.diff` 的情境，改用 `WorldLeg`）＋ Engine `[wt-t5-auto]`、`[wt-t5-manual]`。現況沒有加入閘 → 失敗 |
| T6 | 換段途中斷線 | session 結束、`PeerDisconnected`；重連＝新連線＋新 Client World，收到 W1{當前}、`WorldLeg{當前}` | `[wt-t6]`：W1 不存在 → 失敗 |
| T7 | 替換失敗（beforeSwap 失敗；〔修訂 1〕net 之後的 prepare 函式失敗） | 連線層沒公告 g+1；舊 World 照常、標頭仍是 g；Client 沒有任何變化（沒有通知、沒有 `Resync(g+1)`）；舊 World 照常收輸入與 Client 訊息 | `[wt-t7-header]`：舊 World 的標頭仍是 g；`[wt-t7-no-false-move]`：Client 沒收到通知；`[wt-t7-old-content]`：Client 若照標頭換了並要 g+1，舊 World 不會把舊內容標成 g+1 送出；`[wt-t7-prepare-fails]`：作者的 prepare（`ReplaceRequest::extra`）失敗也一樣；`[wt-t7-inputs]`：替換失敗後舊 World 仍收輸入。**推論現況會失敗**（世代在 prepare 加一、舊 World 讀 Product 層世代）；**寫不出失敗就照實記「不會發生」與原因，2.1b 不做**（2.1a 不受影響） |
| T8 | 同一次讀取裡 W1{g+1} 與第 g 代的結構一起到 | 結構照綁定的 g 套用；W1 交連線層；之後才通知 | `[wt-t8]`：W1 不存在 → 失敗 |
| T9 | `Resync(g)` 與 `Resync(g+1)` 都送了，g 的回應先到 | 丟並計數，不綁定 g | `[wt-t9]`：現在綁「不舊於最新的第一則」，最新來自標頭、時序可讓它綁 g → 失敗（設定：W1{g+1} 晚到） |
| T10 | Client 訊息比 `Resync` 先到（`early` 的情況） | **不會發生**：綁定前不送 Client 訊息（【3】），綁定要伺服器先處理 `Resync`、送出第 g 代的資料；同一個 Client World 的 Client 訊息因果上在 `Resync` 被處理之後。真的收到（手寫封包）記 `StaleEpoch` | 計數可見：C10 後半（s7-wip 取回） |
| T11 | 伺服器 World 換掉時 `NetOutbox` 還有訊息 | 不送，計入 session 紀錄的遺失計數 | `[wt-t11]`：現況隨 World 消失、不計 → 失敗 |
| **T12** | **W5 與 W1 走不同通道，沒有先後** | 作者用信封上的世代配對：兩種順序結果相同 | `[wt-t12-w1-first]`：W1{g+1} 先到（丟 W5 一次延後），`ServerWorldReplaced{g+1}` 先發，作者等到 `FromServerWorld<M>{g+1}` 才配對成功；`[wt-t12-w5-first]`：W5{g+1} 先到（丟 W1 一次），作者先記住，通知到時配對；兩案的最終狀態相同；`[wt-t12-unbound]`：W5 在 Client World 未綁定時也交出。W5 不存在 → 失敗。遊戲另有 `[pvp-legs-leg-after-notice]`、`[pvp-legs-leg-before-notice]` |

另外的先失敗測試（不是到達順序，但屬本修訂的行為）：

| # | 內容 | 測試 |
|---|---|---|
| F1 | 同一條連線上第二個 Client World 的登記和伺服器 World 不同 → **連線還在**、那個 Client World 收到 `ServerWorldRefused`（不綁定、伺服器不送它任何東西）；作者用對的登記重建 Client World 再 `Resync` → ready、收到整份 | `[wt-f1-refused]`、`[wt-f1-connection-kept]`、`[wt-f1-rebuilt-ready]`：現況不比 → 照常 ready → 失敗 |
| F2 | 伺服器換到登記不同的 World → 既有連線為舊 World 建的 Client World 的 `Resync` 被拒、連線還在；重建成對的再 `Resync` → ready | `[wt-f2-refused]`、`[wt-f2-rebuilt-ready]`：同上 |
| F3 | facts 的每一項各以自己的 reason 被拒（步長、範圍、指紋、登記），detail 寫是哪一項；伺服器的拒絕數計入 | `[wt-f3-*]`：同上 |
| F5 | 較早的 Client World 的 `ResyncRefused` 晚到：現在的 Client World 不發事件、計數 | `[wt-f5]`：`ResyncRefused` 不存在 → 失敗 |
| C1 | `SyncClock` 不用別的世代的標頭戳 | `[wt-c1]`：現況任何世代都用 → 失敗 |
| I1 | `ReceiveInputs` 丟別的 epoch 的輸入並計數 | `[wt-i1]`：現況只比世代 → 失敗 |
| P1 | `PeerReady` 每（World × epoch）一次：G16 的四個 tag（s7-wip）＋T4 | 照 s7-wip 改寫 |
| BS | 換上之前不碰連線層（2.1a） | `[wt-bs-w1]`、`[wt-bs-events]`、`[wt-bs-client-pop]`（2.1）：現況 beforeSwap 會建 Peer、吃掉事件、Pop 走資料 → 失敗 |
| F4 | 別的世代的 `Resync` 不比 facts | `[wt-f4]`：換 World 後讀到舊世代的 `Resync`，不因 g+1 的 facts 誤判 |
| L1 | Client World 換掉時 `waitingClientMessages` 留著的計入 session 紀錄 | `[wt-l1]`：現況不計 → 失敗 |
| R1-K3 | 回滾 Client World（K3）：`PeerReady` 之後送的伺服器訊息照契約交出——每則一次，不被回滾吃掉、不重複 | `[wt-k3-messages]`（Engine 層，用 `RollbackClientTests` 的 K3 World）。**現有測試沒有涵蓋**：`RollbackClientTests.cpp` 的 K3 案例都不用伺服器訊息，用伺服器訊息的案例（`ReplicationTests.cpp:535` 等、G16）都是不回滾的 World。註解說 Client 訊息「不綁 tick、不預測、不回滾」（`Replication.hpp:1431`），伺服器訊息在 K3 的交出未讀碼確認。S10 先寫：失敗就修（屬 Engine 或 rollback Module 的契約）；現在已照契約就照實記「通過」，留作守這條契約的測試，不算先失敗 |

---

## 5. 對照設計第 5 節的決定表（逐條）

主會話寫「第 6 節的決定表」；設計文件的決定對照表在第 5 節，第 6 節是縮法（6.1 s7-wip 的去向已在本宣告第 1 節）。這裡逐條對第 5 節。

| 代號 | 設計判定 | 本宣告的處置 |
|---|---|---|
| P5 | 保留 | 不動 |
| #414 D2 A1 | 保留 | 不動 |
| P12 | 改寫（Peer＝連線在這個 World 的在場） | 2.4；net 頁 NT-10 補一句 |
| D-3 | 保留 | 不動 |
| D-3 (b) 退掉 | 保留 | 帳本留在 Peer；session 紀錄（2.6）不是帳本 |
| D-3／NT-E3 | 保留 | 2.1a 用 `WorldSwap`（Q8＝A），不依賴它 |
| D-5 世代 | 改寫（待 T7） | 2.1；T7 |
| D-5 通知 | 改寫 | 2.2（只由 W1 推出）、2.5（契約） |
| D-6 | 改寫（Q6＝B） | 2.7；F1～F3 |
| D-8 | 保留 | T6 |
| R2／審查 B1 | 保留 | epoch 集中到 session 紀錄（2.6），語意不變 |
| `-net-connect-target-per-world`／`-user` | 保留 | 2.1 Client 端 beforeSwap 不 `SetTarget` |
| safehouse-phase2 §1.4 | 改寫（不是「不新增膠水」） | 文件（第 7 節） |
| NT-1 (1) | 改寫（加 session 紀錄） | net 頁 |
| NT-10 | 改寫 | net 頁 |
| NT-12 (1) | 保留（表加 `ServerWorld`） | 2.2；net 頁 |
| NT-12 (4) | 保留（`independent` 併入 Q1＝B） | 2.3（`ConnectionScoped` 取代 `Independent`） |
| NT-12 (6) | 保留 | 不動 |
| NT-12 (7)／RC-NT26 | 推翻 | 第 1 節取回 s7-wip；T10 |
| `-1217-merge-530` | 改寫（只有 (7)） | 同上 |
| #527 Q1＝B′ | 改寫（不加 `Kind` 推翻） | 2.2 加 W1 |
| #527 Q2＝B／RC-NT28 | 保留 | 2.5 契約 |
| #527 Q3＝A | 推翻 | 第 1 節拿掉 `LegMovesOn`；第 3 節 |
| #527 第 6 節「全部交出才換」 | 推翻 | 第 3 節；換段時留下的訊息照 2.6 計數、S13 逐則查 |
| X-15 `heldUntilAsked` | 推翻 | 第 1 節 |
| `-1217-527-q2-explicit-resync` | 保留 | 2.5（加入閘也送 `Resync`） |
| `-1217-527-q3-no-send-unbound` | 保留（補計數） | 2.5、2.6、L1 |
| `-1218-527-q4-peer-ready` | 改寫（鍵） | 2.4；T4 |
| `-1218-527-b1-follow-matchinfo` | 推翻 | 第 3 節（`WorldLeg`＋手動加入閘）；T5 |
| NT-13 (1) | 保留 | 不動 |
| NT-13 (2) | 改寫（綁定＝最後一次 `Resync`；最新只由 W1） | 2.2、2.5；T1、T9 |
| NT-13 (3) | 改寫（通知只由 W1；必須換） | 2.2、2.5 |
| NT-13 (4) | 改寫（ready 前丟並計數） | 2.4 |
| RC-NT29 | 保留 | 不動 |
| RC-NT30 | 改寫 | net 頁：`heldUntilAsked` 拿掉；`waitingClientMessages` 計入 session；`independent` 併入 W5 |
| RC-NT31 | 保留 | 不動 |
| `-1210-469-world-generation-a2` | 保留 | 不動 |
| `-1217-527-design-questions` (2) | 改寫成答案 | net 頁：World 範圍的訊息不保證、計數；跨 World 的用 W5 |
| `-1217-527-design-questions` (1) | 保留，擴大 | 第 4 節 T1～T12 |
| `-1217-diff-reset-q1-a2` 的根因類別 | 保留（設計規則） | 2.2「最新只由 W1 推進」 |
| `-1217-527-stop-four` | 改寫 | C11 與 `nt-resync-epoch-not-kept` 對應到 T4、T9（第 6 節） |
| Unity `DriverMigrationSystem` | 參考 | 2.3 的形狀 |
| `-1217-527-before-move` | 保留（Q2＝A） | #527 做完再搬 master |
| `-disconnect-keep-seat`、`-seat-hold-until-round-end` | 保留 | T6 只看連線層；座位不動 |
| `-disconnect-rules` | 保留 | 不動 |
| `-restore-entry-new-world-default` | 保留 | 不動 |
| `-build-world-phase-is-mechanism` | 保留 | 第 3 節不碰 Loading |
| `-1216-start-to-loading-*` | 保留 | 不動 |
| `-net-is-mechanism-first` | 保留 | 不動 |
| `-net-module-declaration-approved` Q2 | 保留 | 不動 |

---

## 6. 改判定的檢證（會改的既有判定、輸入或突變）

動工時逐條寫進核准頁的「守、緩、緊」，並由檢證者（實作者的模型，Opus／high）用實際資料確認。

- s7-wip 取回的：R1、C10 後半、`[nc-dropped]`、G8 `[wg-g8-not-held]`、G12（改寫）；C10b、C10c、G14（拿掉）。
- **握手 facts**：`SessionTests.cpp:106`「each fact that differs is rejected」與 `:133`「without an authority strategy」：握手只比連線的 facts，World 的四項改到 `Resync`（F3 接手）。端到端的 `ProtocolMismatch` 類測試（`ReplicationTests.cpp:210`、`ResourceTests.cpp:363`、`ClientMessageTests.cpp:424`、`DiffReplicationTests.cpp:1100`、`LinkTests.cpp:108`、`ModuleTests.cpp:213-237`）：理由不變、時點晚一個來回；預期判定不改，S10 實跑確認。`ChannelTests.cpp:526`（C4，產品通道不同）仍在握手（傳輸雜湊）。
- **G 系列**（最新世代改由 W1 推進）：G2b、G7、G7b、G9、G9b、G10 的輸入（靠標頭推進的地方）可能要改；判定（結果）預期不變。逐條確認，改的照列。
- **C11、`nt-resync-epoch-not-kept`**：對應到 T4、T9（`-1217-527-stop-four` 改寫）。
- **`nt-outbox-taken-per-peer`**（s7-wip 存活）：加案例「多個 Peer 在不同幀就緒，各自只收到自己就緒後的」。
- **`ChannelTests.cpp:168` 的 `Independent<Blob>()`**：改 `ConnectionScoped`，判定「不等結構」改成「不等任何 World」。
- **遊戲**：`LegSwitchTests.cpp` 的「the Match tells every Peer…」（:579）、「does not move on while a message … waits」（:610）拿掉（守的程式拿掉）；:326、:367 的 harness 輔助 `ToldLeg`（:217）與 `ClientTests.cpp` 的換段測試（:9483-9647，「told … where it moves on」那一案的前提是 `LegMovesOn`）改讀 `WorldLeg`＋`ServerWorldReplaced`。

---

## 7. 文件

- `net.zh-Hant.md`：第 2 節訊息表（`PeerReady`、`ServerWorld`、連線範圍訊息）；第 3 節 `HandshakeFacts` 與握手；第 8 節「World 世代與 resync」重寫（公告點、W1、加入閘、綁定、ready、session 紀錄）；NT-1 (1)、NT-10、NT-12 (1)(4)(7)、NT-13 (2)(3)(4) 改寫、加 (5)「`PeerReady` 每（World × epoch）一次」、(6)「世代變了 Client World 必須換」；RC-NT26 拿掉、RC-NT30 改寫；新 RC：讀確認通道仍在 `Last`（`PeerReady` 晚一幀）、「延後 ready」沒有設計、`DropOldFirst` 的 beforeSwap 會公告。
- `orchestration.zh-Hant.md`：O-8（替換）加 `WorldSwap` 的寫入時點（建 World 時 `false`、換上時 `true`、替換失敗的 World 從沒 `true`）；O-4 的職責清單「把 Orchestration 知道的事實寫進 World」那一項（和 `WorldGeneration`、`ExtractSourceSwaps` 並列）；更新行。`orchestration_mutations.json` 加 `WorldSwap` 的突變。
- `safehouse-phase2-declaration.zh-Hant.md:74`（§1.4）：改成偏離，列膠水量（設計 4.9）。
- 遊戲文件（第 3 節末）。
- 核准頁：重寫成本修訂的版本（X 列從修訂 2 起編）；**列出所有改到已核准文字的地方**（設計 W3「格式不動」被 Q6 推翻、原宣告第 6 節整節、5.5、5.6、NT-12 (7)、NT-13、D-5、D-6、`Independent`、本修訂 2.1 的「不改 Orchestration」（Q8）、2.7 的「結束連線」（Q9））。
- dev_log：每步同一個 commit。

---

## 8. 突變（12-17 原則：只跑這次改動有沒有被守住）

- net（`net_mutations.json`）：新前綴 `wt-`：W1 不推進／標頭仍推進（T1）、W1 重複時再推進（T3）、PeerReady 不看 epoch（T4）、beforeSwap 碰連線層（T7）、綁定不看最後一次 `Resync`（T9）、World 結束不計數（T11、L1）、W5 經 ready（T12）、W5 未綁定不交出（T12）、World facts 不比（F1～F3 各一）、不一致時照舊 ready、`ResyncRefused` 不看 epoch（F5）、`SyncClock` 用任何世代（C1）、`ReceiveInputs` 不比 epoch（I1）。s7-wip 的 `wg-peer-ready-*`、`nch-new-epoch-taken` 取回並改 expect。find 落在改動行上的既有突變、殺手被改的（第 6 節）一起跑。
- 遊戲（`mutations.json`）：拿掉 `pvp-legs-unannounced`、`pvp-legs-replace-before-announce`、`pvp-legs-late-peer-unannounced`、`pvp-legs-moves-on-notice-alone`、`pvp-legs-told-*` 與 outbox 那條（`:16083`）；新增：Match 不送 `WorldLeg`、Client 不等段就換、手動閘放行不同段、配對不看世代。
- Orchestration（`orchestration_mutations.json`）：`WorldSwap` 換上時不寫 `true`、建 World 時不寫 `false`、替換失敗時寫 `true`（各由 `[o-worldswap-*]` 殺）。
- 本機跑 net 與 Orchestration 層；遊戲層交突變佇列卡（`local_3c900a6b`），合併不等結果。

---

## 9. 模型、檔位、估時、停止

上段（wire、公開介面、Design Invariants）。小模型不用在實作、審查、檢證。

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus／high | 主會話指定 |
| 敵對檢查（本宣告） | Opus／high，只拿本宣告與原始要求（使用者的 Q1～Q7 原話、`-1218-527-patch-chain-to-harness` 的原話），不拿我的推理 | 主會話指定；脈絡分離 |
| 設計審查 | Opus／high | 批次表〈每批的設計審查〉 |
| 純淨 Code Review | `pure-code-reviewer`，Fable／high | Engine 機制級、協議（`pure-review-fable-only-for-mechanism`） |
| 檢證者 | Opus／high | navigator（緩的性質是否仍被守住，不用小模型） |
| xhigh | 不用；設計審查認為公告點的先後要 xhigh 的檢查時，先問主會話 | — |

| 步 | 內容 | 估時 |
|---|---|---|
| S8 | 本宣告；交主會話 | 3 h |
| S9 | 敵對檢查、修訂、交核准 | 2 h |
| S10 | 只有宣告的新 API；第 4 節的先失敗測試（T1～T12、BS、F1～F5、C1、I1、L1、R1-K3、T4／G16）與 `[o-worldswap-*]`；留輸出 | 11 h |
| S11 | Orchestration 的 `WorldSwap`；Engine 伺服器：2.1a、T7 決定的 2.1b、W1、`PeerReady` 的鍵、session 紀錄與遺失計數、World facts 到 `Resync`（`ResyncRefused`）、`Accepted` 與 host 的建立、W5 的送方 | 11 h |
| S12 | Engine Client：只由 W1 推進、加入閘、綁定＝最後一次 `Resync`、W5 的收方、`SyncClock`、`ReceiveInputs` | 8 h |
| S13 | 遊戲：拆 `LegMovesOn` 等、`WorldLeg`、跟隨 System＋手動加入閘、換段時留下的訊息逐則查、測試 | 7 h |
| S14 | 第 6 節的改判定、文件、突變目錄與本機 net 突變、dev_log | 5 h |
| S15 | 設計審查、純淨 Code Review、處理 | 5 h |
| S16 | L1 三平台、核心 PvP `compare.py`、突變交佇列卡、核准頁 | 3 h |
| | **合計（本修訂起）** | **55 h** |

設計卡估 35～50 h；取上緣，因為 Q6（facts 到 `Resync`，wire 與握手的測試）與 T12 是設計估時之後才加的。

**停止門檻＝55 h × 1.5＝82 h（本修訂起算）**；單一問題超過 2 h 停下回報。另外停下回報：
- 第 4 節某條「先失敗」在現在的程式上沒有失敗（前提錯了）。例外：T7（寫不出失敗就照實記「不會發生」、2.1b 不做）與 R1-K3（現在已照契約就記「通過」）。
- `WorldSwap` 的寫入時點和 Orchestration 既有的替換步驟衝突（例：O-8、O-12 的 extract reader 要在換上前看到它）。
- 第 6 節以外的既有判定要改；或第 6 節列的突變重跑後殺不掉。
- S13 查到 Client 跨段需要的 World 範圍訊息，而改成 W5 會動到第 3 節以外的遊戲流程。
- 核心 PvP 的 `compare.py`：遮掉 protocol hash（版本 8、`registrationHash`／`transportHash` 的拆法改變它）與 `MatchInfo` 的行後，其餘有任何位元組不同。

---

## 10. 使用者已定的事

1. **Object_PvP 不為 `PeerReady` 加示範訊息（A）**。使用者 2026-12-18（side chat，轉給本卡）：「但是這個地方是機制而不是需求呀。我們在定的是契約。請用這個標準來判斷。」「同意，轉給 #527 卡片改第 10 節的理由」。比過：A 不加；B 加一則（例：座位結果）。判準：契約是否完整、由誰保證、在哪一層驗證（不是「產品需不需要」）。
   - 契約分兩半。**Engine 保證**：每個（伺服器 World × epoch）發一次 `PeerReady`；之後寫的 World 範圍伺服器訊息會送到，之前寫的丟並計數。**作者的義務**：在 `PeerReady` 補送該 Client 需要的初始訊息，內容可重送。
   - Engine 那一半只在 Engine 層驗證（G16、T4、G12）。遊戲層加一則訊息，不讓這個保證多守住任何東西；照分層的測試，遊戲層只在用到機制時測接線（`tests-protect-mechanism-by-layer`）。
   - 作者那一半寫在 net 頁的契約條文（NT-13 (5)）裡；範例證明不了它。
   - Object_PvP 現在沒用到這個機制。為了用而加的訊息，驗證的是那則訊息自己的接線，不是契約；等 Object_PvP 有真的初始訊息時，接線測試跟著那個功能來。
   - B 的座位結果還會讓同一件事有兩個來源：座位本來就走複製。
   - 本來的理由「沒有產品需要、會成為假需求」拿掉：那是以需求為判準。
   - 第 3 節「`PeerReady`」那一條照此改寫。
   - 衍生的待查：回滾 Client World（K3）的契約，見第 4 節 R1-K3、第 11 節。

**〔敵對檢查修訂 1〕使用者已定（改到已核准的文字）**

2. **Q8：2.1a 無條件做；換上由 Orchestration 的 `WorldSwap` 明說**。使用者 2026-12-18：「A（建議）：由 Orchestration 在換上 World 時寫一個明確的 WorldSwap Resource。」（HANDOFF `-1218-527-q8-worldswap`）。比過：B net 自己的存活記號（原宣告）。改了已核准的「不改 Orchestration」與 Q7 的適用範圍（T7 只管 2.1b）。
3. **Q9：World facts 不一致時拒絕的是 World**：伺服器回 `ResyncRefused`，Client World 收到事件、不 ready，連線保留。使用者 2026-12-18：「走A」（HANDOFF `-1218-527-q9-refuse-world`）。比過：B A＋W1 帶 facts（推翻 Q1）；C 結束連線（原宣告）。改了已核准的 2.7「以既有的理由結束連線」。

其餘照第 2、3 節的建議做（名字是暫名，照命名規範自己定）。

---

## 11. 未確認

- `WorldSwap` 在 `World::Summary`、K3 快照中的處理（照 `WorldGeneration` 的先例：有 `HashValue`）；被借出的 World（O-13）帶著它。

- 伺服器訊息交給回滾 Client World（K3）時是否照契約（每則一次、不被回滾吃掉、不重複）：現有測試沒有涵蓋，程式未讀；第 4 節 R1-K3 在 Engine 層查，不靠 Object_PvP 的示範。

- T7 的現況行為（推論會失敗）。
- W1 與 W5 在同一次 `ApplyReplication` 的讀取順序（結構通道先讀、產品通道後讀）是否讓 T12 的某一種順序在同一幀內就配對；測試要兩種都涵蓋。
- `ConnectAccepted::tick` 在 `SyncClock` 的用法改成「只用綁定世代的戳」後是否還有讀者。
- 換段時舊 World 留下的訊息（第 3 節）實際有哪些。
- 端到端的 `ProtocolMismatch` 類測試在 facts 改到 `Resync` 後是否不改判定（第 6 節）。
- 設計第 8 節列的：對時的世代盲點的影響大小、長時間同步的 `ReplaceWorld` 期間存活檢查沒人推動。
