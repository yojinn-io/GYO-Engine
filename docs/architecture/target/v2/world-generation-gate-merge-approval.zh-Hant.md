<!-- batch: old-architecture-target-v2 -->
# 合併前核准：World 世代的閘門（`v8-arch-gyo2-world-generation-gate`）

更新：2026-12-18。**狀態：實作完成，沒有待決。S16 審查的修正、W5 的 A′（照名字排序）、核心 PvP 的 B′′（`SendJoin`，X-R2-13）、第 4 節兩條存活突變（`ConnectRequest::epoch` 拿掉，X-R2-14；`handshakeSamples` 的 Engine 層測試）與 3.2-6 的遊戲層測試都照使用者 2026-12-18 的決定做完。本機 net 308/308、orchestration 148/148、world 345/345（1 skipped）、client 251/251；核心 PvP 逐位元相同。PR #527。**

宣告：[world-generation-gate-declaration-r2.zh-Hant.md](world-generation-gate-declaration-r2.zh-Hant.md)（修訂 2；使用者 2026-12-18「核准 #527 宣告修訂 2」，Q8、Q9 同日定案）。修訂 1 的宣告：[world-generation-gate-declaration.zh-Hant.md](world-generation-gate-declaration.zh-Hant.md)。dev_log：[2026_12_17_gyo2_world_generation_gate.zh-Hant.md](../../../dev_logs/2026_12_17_gyo2_world_generation_gate.zh-Hant.md)。證據：`build/evidence/v8-arch-gyo2-world-generation-gate/`（主 checkout，git 不追蹤）。

修訂 1 的第一批、第二批、S4、S6 的紀錄移到〈附錄 A〉（當時的紀錄，不改寫）。附錄 A 的待決（B-1、S4【4】、`NetInbox::early`）由修訂 2 處理：B-1 由第 3 節的 `WorldLeg`＋加入閘取代（`[pvp-legs-just-connected]` 通過）；其餘見第 5 節。

要你定的事（S14～S16 完成後補齊）：

1. **第 1 節**：條文的最終文字（S15 後）。
2. **第 2 節**：和宣告修訂 2 的偏差。
3. **第 3 節**：判定的變更（守、緩、緊；S14 由檢證者確認）。
4. **第 2 節末〈改到已核准的文字〉**：宣告第 7 節要求列出的每一處。
5. ~~**第 4 節**：存活的 2 條突變（`nt-request-epoch-missing` 要不要連欄位一起拿掉、`nt-clock-no-handshake`）。~~ **已定**（使用者 2026-12-18）：`nt-request-epoch-missing` A「拿掉，併進協議版本 8」（X-R2-14，HANDOFF `-1218-527-remove-request-epoch`、`-1218-527-request-epoch-verified`）；`nt-clock-no-handshake` B「測試把 handshakeSamples 調大」（第 3.1 節第 11 條，HANDOFF `-1218-527-clock-handshake-test`）。
7. ~~**第 3.2 節第 6 條**：`FollowWorldLeg` 的「不分順序」沒有遊戲層測試。~~ **已定 B**（使用者 2026-12-18「在測試裡直接寫入兩則訊息」；HANDOFF `-1218-527-follow-order-test`）：第 3.2 節第 11 條。
6. ~~**第 5 節〈待定〉**：連線範圍訊息（W5）的 wire 身分（S16 兩份審查都抓到；A／B／C）。~~ **已定 A′**（使用者 2026-12-18：「多處註冊是一個很大的風險來源，不一致之後又會冒出一堆的同步問題」；HANDOFF `-1218-527-w5-identity-product`）。實作見第 2 節 X-R2-12（公開介面變更，上段）。

---

## 1. 條文的最終文字

- `docs/architecture/target/v2/net.zh-Hant.md`：
  - 第 1 節：`Handshake.hpp`（`HandshakeFacts`／`WorldFacts`、`CompareWorldFacts`）、`NetModule.hpp`（`PeerReady`）。
  - 第 2 節：`ClientSession`、`ServerHost`、`NetService` 三列補修訂 2 的職責（公告的世代、最後一次 resync、session 紀錄）。
  - 第 3 節：協議版本 8 的說明改寫；請求的「協議雜湊、步長、配發器範圍、指紋」換成「傳輸雜湊」；接受只帶連線識別與 salt。
  - 第 6 節：握手只比協議版本、傳輸雜湊；World 的四項移到 resync（`CompareWorldFacts`），不一致拒絕 Client World、連線保留。
  - 第 7 節：不再把 World 的事實交給 `NetService`（`SetFacts` 拿掉），伺服器 World 在準備時拿世代；通道表的確認通道多 `ResyncRefused`（反方向）、結構通道多 `ServerWorld`；`NetWorldOptions::join`；登記多 `PeerReady`、`ServerWorldRefused`、`JoinServerWorld`。
  - 第 8 節：`Independent` 換成連線範圍的訊息；〈World 世代與 resync〉整段重寫（判準、換上之前不碰連線層、每個 World 自己的世代、公告、通知、加入閘、resync 與拒絕、綁定、只送給 ready 的 Peer、上行、對時、World 結束時的計數、epoch）；Client 訊息的「`NetInbox::early`」拿掉。
  - NT-1 (1)、NT-10 補句；NT-12 (2)(4)(7) 改寫；**NT-13 改寫成「World 轉換協議」八條**（取代修訂 1 的四條）。
  - RC-NT26 拿掉；RC-NT30 改寫；**RC-NT32～34 新增**（`PeerReady` 晚一幀、沒有「延後 ready」、`DropOldFirst` 的空檔沒人 `Pump`）。
- `orchestration.zh-Hant.md`：O-8 末加 `WorldSwap` 的寫入時點與守衛；O-4 的事實清單加 `WorldSwap`（和 `WorldGeneration`、`ExtractSourceSwaps` 同類，不算多一項）。
- `safehouse-phase2-declaration.zh-Hant.md` §1.4：Bevy 一列的「不新增膠水」改成偏離，列膠水量（設計 4.9）。
- 遊戲文件：`game-flow-declaration.zh-Hant.md` 換段兩處、`gateway-client-handoff.zh-Hant.md` 換段一處，`LegMovesOn` 換成 `WorldLeg`／`KnownLegs`／`FollowWorldLeg`。

---

## 2. 和宣告修訂 2 的偏差

| # | 一句話 |
|---|---|
| X-R2-1 | 2.7「計數（`PeerLedger` 的拒絕數）」：拒絕數放在連線層的 session 紀錄 `NetSessionRecord::resyncsRefused`（`NetService::Session(id)`）。帳本隨 World 結束，拒絕之後 Client 換 Client World 再要，計數要活過 World（第 2 節開頭的判準） |
| X-R2-2 | 2.2「排入時點」：連線的第一則 W1 不是替換，Client 不發 `ServerWorldReplaced`；之後的只對**已綁定**、且世代比綁定的新的 Client World 發（未綁定的 Client World 由加入閘處理，不通知；G2）。手動加入的 World 綁定的世代比連線已公告的舊時，綁定那一幀補發一次（同一幀 W1 已發過就不重發） |
| X-R2-3 | 2.4 未定的「別的世代的 `Resync`」：**較舊的**記在連線上（要的世代與 epoch），不比 facts、不計 `StaleGeneration`（那是連線最新的要求，不是丟棄；G11）。**還沒換上的**（沒有伺服器 World 公告過）丟掉、計 `StaleGeneration`，連線記成沒有要任何 World（S16 審查：原本記成有效要求，那個世代換上時不比 facts 就 ready；F6） |
| X-R2-4 | 2.6「`NetInbox` 沒交出的」：不會有。`NetInbox` 由同一個 World 的 `ReceiveClientMessages` 在 `First` 交出，World 結束時沒有剩下的；不另計數 |
| X-R2-5 | 遊戲：不玩遊戲的 Sim World（大廳等）只登記 `KnownLegs`、不再帶出。從遊戲回大廳時 CarryOver 要求新 World 有登記；下一場是另一條連線，段要從零開始 |
| X-R2-6 | 宣告第 3 節「段不同就照 g 的段重建」的連帶：Client World 一律手動加入（`NetJoin::Manual`），`FollowWorldLeg` 只在 `WorldLeg` 和自己的 `ThisLeg` 相同（arena、team rule、stage）時加入；Match 的 `MatchInfo` 的這三項和它的 `ThisLeg` 同一來源（`RulesOf` 對 Match、Client 不改 team rule 與 stage）。所以 `FollowMatchContent` 的 TeamRules、Stage、Arena 三個分支走不到。**S16 拿掉**（主會話 2026-12-18：走不到就照「該不該存在」拿掉，不只退役突變）：`MismatchKind` 剩 Rules、Character、ArenaData、Scene、Walls；`ContentMismatch::matchStage` 拿掉；Client 的 `LeaveOnEnd` 拿掉「別的段就照 mismatch 重建」的分支（別的段由 `movedTo` 處理）；`MismatchText` 拿掉三句。防禦：不留——段的 id 不同時，同一段的內容比較（規則摘要含 stage 組成的規則表、arena 摘要）仍會抓到大多數內容差異；Client 加入別的段的唯一入口是加入閘，由 `[pvp-legs-other-leg]`、`[pvp-legs-join]` 守。S15 拿掉 `pvp-team-rules-mismatch-unseen`；S16 退役 `pvp-stage-mismatch-unchecked`，並把守舊重建分支的 4 條改寫到 `movedTo` 的 `GameAgainOn`（第 4 節） |
| X-R2-7 | 宣告只列新種類 9、10：連線範圍的訊息另有 wire 種類 11（`ConnectionMessage`：`Head(11, 世代, 0)`、wire u16、長度 u32、bytes）。協議版本仍是 8（未合併） |
| X-R2-8 | 2.6「session 紀錄」：只放計數（`serverMessagesLost`、`clientMessagesLost`、`resyncsRefused`、`connectionMessagesRejected`）；Client World 的 epoch 與最後一次要的世代仍在 `ServerHost`（`EpochOf`、`AskedGenerationOf`、`RefusedOf`），`PeerLedger::epoch` 留著（伺服器 World 讀帳本就有，不必每次查連線層）。Client 的 `clientMessagesLost` 在下一個有網路角色的 Client World 的 `SetTarget` 時計（中間換成沒有網路角色的 World 就晚計）；Client 一個行程只有一條連線，紀錄只有一份 |
| X-R2-9 | 2.3「換上前寫的計在 session 紀錄」：計在 `NetService::ConnectionMessagesBeforeSwap()`（Product 一份）。那時這個 World 還沒有 Peer，分不到連線 |
| X-R2-10 | 2.1a「`NetWorldLink` 上一個函式讀 `WorldSwap`」：`ReceiveNet`（`First` 最前面）每幀把它抄進 `NetWorldLink::swappedIn`，各 System 讀這個 bool。效果相同 |
| X-R2-12 | **公開介面變更（上段：公開介面、wire 身分）**，W5 的 wire 身分照使用者定的 A′：連線範圍的訊息**只在 Product 的連線層登記一次**。(1) `NetEntry::ConnectionScoped<M>()` 拿掉，換成 `AddConnectionMessage<M>(NetProductOptions&, 名字, 通道, codec, recipient)`，存在 `NetProductOptions::connectionMessages`、由 `NetService` 持有；(2) `NetModule::Build` 在每個有網路角色的 World 裝上 `Message<M>`、`FromServerWorld<M>` 與送（伺服器 `SendConnectionMessages<M>`，`PostUpdate`）／交出（Client `DeliverConnectionMessages<M>`，`PreUpdate`）的 System，**作者不再登記 `Message<M>`**（Kernel 對重複登記報錯）；(3) wire id＝它在 Product 的表裡**照名字排序**的序號（主會話 2026-12-18 補：名字是身分、登記的先後不算，傳輸雜湊照同一順序算；之後換成「名字 → 短 id」的每連線對照表時不必推翻，HANDOFF `-1218-unified-identity-mechanism`；同一個名字登記兩次：`Configure` 報 NT-E8），收方用連線層那一份表解讀（不看 World 的登記）；(4) 名字、codec 版本、通道算進傳輸雜湊（`conn:`），握手時比，不一致不連線；登記的雜湊不再帶 `:connection`；(5) 通道不是產品的、或不送伺服器的方向：`Configure` 報 NT-E7（原本在每個 World 的 `Check`）。不加 Assert：只有一份表，結構上不會不一致。遊戲：`SetGameNet(NetProductOptions&)` 填通道與 `WorldLeg`，Match、Client 與測試共 10 處由 `net.channels = NetChannels()` 換成它。**工時重估：3～4 h**（原估 A 4～6 h；A′ 不必在每個 World 比對表、不加 Assert；實作到 net 全過約 0.5 h，照名字排序另約 0.3 h，其餘是全量重跑、文件、L1）。修訂 2 的總估時 55 h、停止線 82 h 不變 |
| X-R2-13 | **Engine 送出時序的變更（上段：Engine 的送出時序）**，使用者 B′′「在 #527 裡消除那一幀」（HANDOFF `-1218-527-resync-same-frame`）：手動加入（`NetJoin::Manual`）的 resync 原本由下一幀 `First` 的 `ApplyReplication` 送，比 base 的自動加入晚一幀（核心 PvP 的 Client 晚一個 tick 加入，Match 在 t=24 也差 4 行）。改成新的 System `SendJoin`（`Main`／`Last`，`TakeJoin` 之後、`SendNet` 之前）在寫下 `JoinServerWorld` 的同一幀送；送不出（佇列滿）時下一幀 `ApplyReplication` 再要，照舊。「要哪個世代、送 resync」的程式抽成一個函式（`AskForServerWorld`），兩處共用。對照：Unity 是遊戲加上 `NetworkStreamInGame` 後 net 同一幀送出；bevy_replicon 是作者的 System 排在送出之前 |
| X-R2-14 | **wire 欄位拿掉（上段：協議）**，使用者 A「拿掉，併進協議版本 8」（HANDOFF `-1218-527-remove-request-epoch`）：`ConnectRequest::epoch` 拿掉，**推翻窄複查 R2 的「請求帶 epoch」**。協議版本 8 未合併，併進 8、不另升版。伺服器的連線在第一次 resync 前記 epoch 0（`ServerHost`）；`NetService::SetTarget` 不再收 epoch、`NetWorldLink::clientEpoch` 拿掉。修訂 2 後請求的 epoch 沒有讀者：伺服器送出要 `AskedGenerationOf` 是本世代（只有 resync 設，同時覆寫帳本的 epoch），Client 送輸入與訊息要已綁定，後建的伺服器 World 由 `EpochOf` 取 resync 存回的值——初始 0 不會誤判（使用者在 side chat 查證，HANDOFF `-1218-527-request-epoch-verified`；不加測試，使用者「測試就不用了」）。`ModuleTests` 的 salt 案拿掉 `Request().epoch` 的檢查（第 3.1 節第 12 條） |
| X-R2-11 | S16 審查加的（宣告沒寫、行為的修正）：(1) W1 連線沒收下時每幀重送（`NetWorldLink::untold`，T13）；(2) `ResyncRefused` 連線沒收下時下次讀之前重送（`PeerLedger::refusalUnsent`，F7）；(3) 連線範圍訊息被拒計 `connectionMessagesRejected`；(4) 遊戲：Client 讀到 `ServerWorldRefused` 當成連線結束（「Match と合いません」），回大廳時關連線、Match 放掉座位（`[pvp-refused-*]`）。Engine 照 Q9 保留連線、只告知；處理由遊戲決定 |

### 改到已核准的文字（宣告修訂 2 第 7 節要求列出）

- 設計 W3「`Resync` 格式不動」：Q6 推翻（`Resync` 帶 World facts；協議雜湊拆 `transportHash`／`registrationHash`）。
- 修訂 1 宣告第 6 節整節（`LegMovesOn`、「全部交出才換」）、5.5、5.6；NT-12 (7)、NT-13、D-5、D-6；`Independent`（由連線範圍的訊息取代）。
- 修訂 2 的 2.3 與 S15 條文的 `NetEntry::ConnectionScoped<M>()`（在 World 登記、進登記的雜湊）：使用者 2026-12-18 定 A′，改成 Product 登記、進傳輸的雜湊（X-R2-12）。
- 修訂 2 的 2.1「不改 Orchestration」（Q8：`WorldSwap`）；2.7「以既有的理由結束連線」（Q9：`ResyncRefused`）。
- 窄複查 R2 的「握手的請求帶 epoch」（`net.zh-Hant.md` 第 3 節請求表、第 8 節 epoch）：使用者 2026-12-18 A，拿掉（X-R2-14）。
- 條文的實際改寫在 S15 寫進第 1 節。

---

## 3. 判定的變更（改判定的檢證）

每條：**守**＝原本守的性質；**緩**＝放寬的面；**緊**＝收緊的面；**接手**＝緩的性質由哪個判定繼續守。證據檔在證據資料夾。

S14 檢證者（Opus／high）：15 條中 12 條可採用，3 條要修改（3.1-1 的「緊」只有兩案、3.1-8 漏列 T11 與 salt 案、3.2-6 的接手沒有遊戲層測試），已照改。檢證者的暫時突變 M1～M7：M1～M6 被抓到、M7 存活（3.2-6）。HEAD 實跑 net 296、world 344、client 250 全過；工作樹還原確認。

### 3.1 Engine（net）

1. **facts 不一致的端到端 6 案**（`ReplicationTests.cpp`「two ends that replicate differently」、`ResourceTests.cpp`「different Resources」、`ClientMessageTests.cpp` `[nc-mismatch]`、`DiffReplicationTests.cpp` T13、`LinkTests.cpp` G-7、`ModuleTests.cpp` 指紋與範圍）：
   - 守：兩端不一致時不交換 World 的資料，Client 知道原因。
   - 緩：「斷線」→「World 被拒（`ServerWorldRefused`，理由照舊）、連線保留」（Q9）。幀數 4～6 → 12（多一個來回：W1 → `Resync` → 拒絕）。`ModuleTests` 不再看伺服器沒有 Peer（連線保留，Peer 在）。
   - 緊：加「連線沒有斷」（`disconnected` 空）、「Client World 沒有綁定」（後者只有 Replication、ClientMessage 兩案）；Replication 案的 detail 從 `protocol hash` 改成 `registration hash`（只指出 World 的那一半）。Link G-7 加「兩條連線都在」。
   - 接手：F1～F5（World facts 各項、拒絕看 epoch、同一連線換對的 Client World 後 ready）。
2. **SessionTests G-3 系列**（「each fact that differs is rejected」、「without an authority strategy」）：握手只比 `protocolVersion`、`transportHash`；World 的四項改成直接比 `CompareWorldFacts`。守：每一項不一致都被拒。緩：時點從握手移到 `Resync`。緊：無。接手：上一條的端到端 6 案、F1～F3。`Accepted` 不再帶 World 欄位，accept 測試不看它們（2.7）。
3. **ChannelTests C12、C4**：`Independent<Blob>()` → 連線範圍的 Blob（A′ 後由 `Duo` 在兩端的 `NetProductOptions` 用 `AddConnectionMessage` 登記，World 不登記 `Message<Blob>`）；判定「不等結構」→「不等任何 World」（交出的形狀帶世代）。守：獨立的訊息不被結構卡住。緩：無。緊：連線範圍的訊息在未綁定、換 World 時也交出（T12）。
   - **C4 `[nch-c4-connection-scoped]`（A′）**：原本比「登記的雜湊有沒有 `:connection`」，改成比傳輸雜湊（`NetService::TransportHash`）：加一則連線範圍訊息、改它的名字、通道、codec 版本，各自改變傳輸雜湊。守：兩端連線範圍訊息不一致時被抓到。緩：不再進登記的雜湊（那是每個 World 的事實，在 resync 比）。緊：改到握手就比，不一致不連線（原本只拒那個 Client World）；名字、通道、版本各自有斷言。接手：本案。
   - **C3 加 `[nch-c3-scoped]`、`[nch-c3-scoped-twice]`、新增 C5c `[nch-c5c-*]`**（A′，加強）：同一個連線範圍訊息名字登記兩次 → NT-E8；連線範圍訊息的通道不是產品的、或是 Client 的方向 → NT-E7（兩端）；在 Server 方向的通道 → 建得起來。收到的連線範圍訊息不在它的通道上、或 wire id 不在表裡 → Malformed、不交給 World。
4. **G8**（`[wg-g8]`）：前提「第二個 World 讀了舊的 `Resync`、把 epoch 留在連線上」從看第二個 World 的帳本改成看連線層（`ServerHost::EpochOf`）。判定 `[wg-g8-not-held]` 不變。理由：帳本隨 World 結束，epoch 是連線的事（2.6）。
5. **G9**（`[wg-g9-counted]`）：輸入不變（第一個 World 的資料全丟）。修訂 2 下 Client 從沒收到第一個 World 的 W1、沒要過它，它什麼都沒送；「舊的被丟並計數（> 0）」改成「沒有舊的到達（== 0）」。
   - 守：未綁定的 World 不被舊世代綁住。
   - 緩：這一案不再走「舊的到了、被丟」那條路。G9 的標題與標籤 `[wg-g9-counted]` 不再描述它實際測的事（W1{1} 也丟了，它測的是「問最新的那一代」）。
   - 接手：T9（要了新的之後舊的回應才到：丟並計數、不綁定）。檢證者的暫時突變（未綁定時收舊世代）在 `replication:*` 65 案中只有 T9 失敗：舊世代的路只由 T9 守。
6. **G9b**（`[wg-g9b-*]`）：輸入不變。舊 World 的回應在結構通道上排在新 World 的 W1 之前（同一通道、照順序；標頭只是診斷），Client World 綁定它要的舊世代、之後被通知新的；作者照 Q5 換 Client World 後綁到新的、狀態相等。
   - 守：最後收斂到伺服器現在的 World，狀態相等。
   - 緩：中間多一次「綁定舊的 → 通知 → 換」（附錄 A 的 X-6「綁定加下限」靠標頭得知較新世代，修訂 2 的 2.2 讓標頭只當診斷，這條下限就沒有依據；「要了新的之後不被舊的綁住」由 T9 守）。
   - 緊：明寫通知恰好一次（`{2}`；標籤 `[wg-g9b-no-notice]` 的字面意思與現在的斷言相反，是識別碼，照舊）。
7. **`[nr-hide-none-same]`、`[ns-unlimited-same]`**（`kSentBefore`）：wire 變了（每個 Peer 收一則 W1、`Resync` 帶 World facts、`Accepted` 少了 World 欄位），hash 重釘：way 0 `1464040410275945377`、way 1、2 `7823153707982888119`。兩案的新值相同；`e04c572d8`（修訂 2 之前）兩案照舊值通過。緩：同附錄 A.3 的說明（基準換成本修訂之後的程式）。
8. **測試輸入的修正（判定不變）**：
   - T9、T12 兩案：W1 與連線範圍訊息同一幀送出就在同一個 datagram，丟包分不開。測試的 `Where` 改成 `PeerConnected` 後 3 幀送；T9、T12-W5-first 用 4 步延遲（零延遲時 W1 每幀重送、仍同包）；T9 的扣留加上值通道（只扣結構時值先到、先綁定）。
   - S1 兩案：丟的「第一個結構封包」變成了 W1；改成 Client World 送出 `Resync` 之後才開始丟。判定與前提（值先到、結構後到）不變。
   - T11：預期從 1 改成 `NetOutbox` 實際留著的數（2：沒有固定步的兩幀各寫一則；S10 寫的 1 是算錯）。改後兩邊各自量，比原本嚴（檢證者的暫時突變 `lost += held + 1000` 印出 `1002 == 2`）。
   - `ModuleTests` 的 salt 案：`SetFacts` 拿掉（2.7），改由 `SetTarget` 開新 session。判定不變。
9. **W5 的身分（A′ 先失敗的三案，新增）**：`[wt-w5-identity-server]`（伺服器換到登記不同的 World，`Where` 仍以正確型別交出）、`[wt-w5-identity-refused]`（Client World 被拒時仍交出）。A′ 之前兩案失敗（`w5-before.txt`：304 案 2 失敗），之後通過。`[wt-w5-identity-order]`（兩端用不同的先後登記同一組連線範圍訊息：握手通過、`Where` 正確交出）：照名字排序之前失敗（`w5-order-before.txt`：`wheres 0`），之後通過。Gate 的 `Where` 改在兩端的 `NetProductOptions` 登記，`RegisterGateGame` 不再登記 `Message<Where>`。
10. **T5b `[wt-t5-same-frame]`（B′′ 先失敗，新增）**：手動加入的 Client World 寫下 `JoinServerWorld` 的那一幀就送出 resync（`resyncsSent == 1`、`askedGeneration == 1`），伺服器在它的下一幀讀到。修正前失敗（`s16-same-frame-before.txt`：`resyncs sent … 0`），修正後通過。既有判定不變（T5 `[wt-t5-manual]` 的 `resyncsSent == 1` 照舊）。
11. **對時的 `handshakeSamples`（使用者 B，新增）**：`ClockTests` 的「the first sync waits for the author's handshakeSamples」把 `handshakeSamples` 設成 8（綁定時連線只有 3 個樣本），斷言 Client World 已綁定、樣本不到 8 時不估，第一次估時樣本 ≥ 8（`[nt-clock-handshake-samples]`）。緊：「樣本數不到作者設定的值就不估」是帶參數的機制契約，原本測試剛好用預設值 3、綁定時已滿，路走不到。只改測試的對時設定，連線與產品程式不動。`nt-clock-no-handshake` 改由它殺（第 4 節）。
12. **`ModuleTests` 的 salt 案（X-R2-14）**：拿掉 `CHECK(Request().epoch == i)`（欄位拿掉）；`SetTarget` 不再傳 epoch。salt 的判定不變。緩：請求帶 epoch 不再檢查——欄位本身拿掉，Client World 的 epoch 由 resync 帶，`[wt-*]` 與 R2 b（新連線的訊息帶新 World 的 epoch）照舊守。

### 3.2 遊戲（object_fps_pvp）

1. **`LegSwitchTests.cpp` 拿掉兩案**（「the Match tells every Peer…」、「does not move on while a message … waits」）：守的程式（`LegMovesOn`、outbox 檢查）拿掉。修訂 1 的 `[pvp-legs-late-peer]` 併進 `[pvp-legs-just-connected]`。換成「each Match World tells each Peer its leg…」（`[pvp-legs-told]`、`[pvp-legs-join]`）與 `[pvp-legs-just-connected]`（附錄 A 的 B-1，修正前失敗、現在通過）。
2. **harness**：`ToldLeg`、`followedLegs` → 讀 Client World 的 `LegFollow::moveTo`；`SwitchMatch` 不再替 Match 寫 `LegMovesOn`（新 Match World 自己告知）。`LegsTold.legs` 照世代記 `WorldLeg`。
3. **`[pvp-leg-generation]`**：`SwitchMatch` 之後先跑一幀再看 `Generation()`（2.1b：換上後第一幀公告）。並加「換上之前仍是舊的」。
4. **HandIn、Session 的 Client 照 Match 的 stage 建**：測試的 Client 原本建在 training、Match 在 field；加入閘只加入同一段。判定不變。
5. **`WorldTests.cpp` 兩案**（別的 arena、別的 team rule）：`ContentMismatch` 的 Arena／TeamRules → `[pvp-legs-other-leg]`：不加入、`LegFollow::moveTo` 指向 Match 的段。
   - 守：Client 知道 Match 在哪一段（Client 程式在那一段重建，沒有就結束：`LeaveOnEnd` 對 `movedTo` 與對這三種不合的處理相同）。
   - 緩：不再經過加入與 `MatchInfo`。
   - 接手：Rules、Character 的不合仍由 `ContentMismatch` 守（同一案的另外三段）。
6. **`ClientTests.cpp`「遺失兩次」那案**：新 Match World 的 W1（結構通道）與 `WorldLeg`（flow 通道）同一幀送出、在同一個 datagram，「先通知、後段」在這個遊戲不會發生。改成「兩者一起丟兩次（斷言丟的兩包都帶結構）、送到後跟上」。
   - 守：通知與段都到了才跟、跟到對的段。
   - 緩：不再分出「通知先到」的順序。
   - 接手：Engine 交出的兩種順序由 net T12 守。**`FollowWorldLeg` 的「不分順序」（通知先到時記住、段晚幾幀到再跟）沒有遊戲層測試**：檢證者的暫時突變 M7（每幀忘掉之前收到的通知）在 world legs 7 案、client legs 3 案下存活。分類：這個遊戲的接線讓 W1 與 `WorldLeg` 同一幀寫、同一個 datagram 送、同一時機重送，那條路在現在的接線走不到；要測得改傳輸設定（mtu）硬拆或公開 `FollowWorldLeg` 做單元測試，都是為測試改產品，不做。程式照契約保留（net T12 說兩種順序都可能，範例照契約寫，Q5）。修訂前的 stampedFirst 前提在遊戲層從沒成立過，不是本次拿掉的保護。**使用者定 B（2026-12-18）：測試直接寫入兩則訊息**——第 11 條。
7. **`LegsGame`**（`ClientTests.cpp`）：另一個 Client 照它 World 的 `LegFollow::moveTo` 重建（原本讀 `LegMovesOn`）。判定不變。
8. **`SetGameNet`（A′）**：`WorldLeg` 改在 Product 登記（`SetGameNet`），World 不再登記 `Message<WorldLeg>`。Match、Client 程式與測試的 10 處 `net.channels = NetChannels()` 換成 `SetGameNet(net)`。判定不變。
9. **`[pvp-refused-*]`（S16，新增）**：Match World 拒絕 Client World 時，Client 回大廳、說明是「Match と合いません」、Match 放掉座位。修正前失敗、修正後通過。
10. **S16 突變佇列的回報（加強，判定不變）**：
    - 「leg lost twice」加 `[pvp-legs-client-late-announce]` 的「只重建一次」：數 Client 的 Sim World 開始生成的次數，斷言只有一次（在被告知的段）。緊：原本只看最後落點，重建兩次也通過。佇列卡存活的 `pvp-legs-moves-without-leg`（被通知換了、還不知道新段時先移到已知最新的段）**加了這條仍存活**（本機 `s16-pvp-late-mutant.txt`）：這一案的 W1 與 `WorldLeg` 一起丟、一起到，收到通知那一幀已知道新段，突變和原程式走同一條路。屬於上面第 6 條的情形（「通知先到、段晚到」在這個遊戲的接線走不到），照第 6 條的分類退役這條突變，列進同一條後續。**之後**：第 11 條的測試走得到這條路，突變恢復，由它殺（第 4 節）。
    - 標籤：Trip 的「每個人都在這一段、在玩」加 `[pvp-legs-all-joined]`；`Setup::Loaded()` 加 `[pvp-client-loaded]`；`[pvp-team-rules-left]` 的回大廳理由（「の規則が Match と違います」）加標籤。判定不變，讓突變的 expect 對得上前置步驟的失敗。
    - 「同一段、規則不同 → 回大廳」在 Client 層由既有的 `[pvp-team-rules-left]`（`ClientTests.cpp`「…the same one with other rules, or another character, is left」）守，新增突變 `pvp-mismatch-not-left`（mismatch 不離開）由它殺。
11. **「通知先到、段晚到」的跟隨（使用者 B，新增）**：`LegSwitchTests` 的「world: legs a Client World told of a replacement before the new Match World's leg follows it once the leg comes」。不連 Match、不改產品：Client World 設成已綁定 Match World 1，測試的 System（`Main`／`PreUpdate`）照 net 的樣子先寫 `FromServerWorld<WorldLeg>{1, 自己的段}`，再寫 `ServerWorldReplaced{2}`，六幀後才寫 `FromServerWorld<WorldLeg>{2, 另一段}`；斷言段到之前 `LegFollow::moveTo` 空（不移到已知最新的段）、段到後是那一段（`[pvp-legs-notice-first]`）。照源碼確認：Engine 發的訊息可以由測試的 System 用 `MessageWriter` 寫（既有 `WriteLeaves` 寫 `N::FromPeer<...>` 同形），不必改產品。緊：補上第 6 條的缺口；檢證者的 M7（每幀忘掉通知，`pvp-legs-notice-forgotten`）與第 10 條廢止的 `pvp-legs-moves-without-leg` 本機都 killed（第 4 節）。

---

## 4. 突變

12-17 原則：只跑改動行上的、新加或改過的、殺它的測試被改過的；只跑這一層。本機 `run_mutations.py`。證據 `s15-net-mutants.txt`、`s15-net-mutants-r2.txt`、`s15-orc-mutants.txt`。

- **net**（`net_mutations.json`）：55 條（改寫 28、新增 19、範圍內既有 13，重疊不重算），**53 killed、2 存活（要你定，下面）**。
  - 改寫 find（本批程式改了，意思不變）28 條：`nt-compare-hash`（改比傳輸雜湊）、`nt-generation-unchecked`（通知改看 W1）、`nt-epoch-taken-from-message`、`nt-first-message-epoch-unchecked`、`wg-bind-any-epoch`、`nt-confirm-generation-unchecked`、`nt-input-generation-unchecked`、`nt-resync-epoch-not-kept`（cases 加 T4：同世代的 epoch 由 T4 守，G8 走別的世代的分支）、`nt-salt-not-increasing`、`nt-target-socket-kept`、`nc-stale-generation-taken`、`nch-hash-no-message-channel`、`nch-independent-waits`（連線範圍的訊息改走 World 訊息的路）、`nch-wrong-way-unread-client`（確認通道現在 Client 也讀，只剩輸入通道）、`wg-newer-applied`、`wg-notice-repeated`（改成綁定那一幀的補發不去重，G9b）、`wg-resync-not-retried`、`wg-first-world-silent`、`wg-pause-skipped`、`wg-resync-any-generation`、`wg-paused-message-sent`、`wg-bound-late-dropped`、`wg-peer-ready-*` 三條、`nt-request-epoch-missing`、`nt-clock-no-handshake`。
  - 只改 cases／expect：`nt-compare-step`、`-range`、`-fingerprint`（案名改成 `each World fact`）、`nt-resource-hash-missing`（測試訊息改成 registration hash；第一次 wrong_failure）。
  - 拿掉 2 條（被突變的東西不存在了）：`wg-notice-missing`（標頭不再推進任何狀態，2.2）、`wg-bind-older-than-newest`（X-6 的標頭下限沒有依據了；綁定照最後一次 resync，由 `wt-t9-bind-any` 守）。
  - 新增 `wt-` 19 條：T1、T4、BS（伺服器）、T7、T9、T11、L1、T12 兩條、World facts（登記的雜湊、不一致照舊 ready、被拒仍告知 ready、被拒仍送）、F5、C1、I1，全部 killed。
  - 我加了又拿掉的 2 條（協議下走不到）：`wt-t3-repeat-announces`（一條連線、一個 World 只送一則 W1，在有序通道上，同世代或較舊的 W1 不會到）、`wt-bs-client-aside`（`ReceiveNet` 已先擋 `Pump`，舊 World 每幀把收到的取完，旁邊的 World 取不到東西）。
  - 範圍內的 `wt-t7-generation-at-prepare` 第一輪存活：T7 沒看連線層的世代 → T7 加 `[wt-t7-generation]`（加強，既有判定不變），之後 killed。
- **存活 2 條，使用者 2026-12-18 已定**（下面是當時的說明）：
  - `nt-request-epoch-missing`（握手請求的 epoch 寫 0）：修訂 2 後每個 World 的交換都從帶 epoch 的 resync 開始，伺服器在讀到 resync 之前什麼都不送，Client 綁定前什麼都不送，請求裡的 epoch 沒有讀者。建議 A：拿掉 `ConnectRequest::epoch`（wire 欄位，推翻窄複查 R2 的「請求帶 epoch」；協議版本 8 未合併，併進 8）；B：保留欄位、突變標成修訂 2 後走不到。
  - `nt-clock-no-handshake`（對時不等 RTT 樣本）：綁定要一個來回，綁定時測試的連線已有 3 個樣本，「沒有 RTT 就估」走不到；是否在別的連線條件下仍可能，未證明。建議保留程式、突變標成修訂 2 後走不到（測試走不到，不為它改測試的連線）。
  - **結果**：`nt-request-epoch-missing` 隨欄位廢止（A）。`nt-clock-no-handshake` 照 B 改由 `[nt-clock-handshake-samples]` 殺，本機 **killed**（`s16-net-mutants-clock.txt`）。
- **orchestration**（`orchestration_mutations.json`）：5/5 killed。`or-gate-new-not-counted` 改寫 find；新增 `or-worldswap-replaced-not-in-place`、`-start-not-in-place`、`-built-in-place`；範圍內的 `sc-replace-keeps-old`。`or-skeleton-after-units`、`wg-skeleton-off-unregistered` 在本批之前就已失效（`e04c572d8` 也找不到），列後續。
- **S16（A′、審查的修正、佇列卡的回報）**：
  - 遊戲（3.2-6 的 B）：新增 `pvp-legs-notice-forgotten`（M7：`FollowWorldLeg` 每幀把 `LegFollow::replaced` 歸 0）、恢復 `pvp-legs-moves-without-leg`（改由新測試殺），本機 2/2 killed（`s16-pvp-notice-first-mutant.txt`），交佇列卡。
  - net（B′′）：`wt-t5-join-next-frame`（`SendJoin` 不送）、`wt-t5-join-after-send`（排在 `SendNet` 之後）2/2 killed（`s16-net-mutants-join.txt`）。被抽成 `AskForServerWorld` 的既有突變 find 仍對得上（意思不變，不重跑）。
  - net：S16 修正 5 條（`wt-t3-repeat-announces` 恢復、`wt-f6-newer-unchecked`、`wt-t13-w1-not-retold`、`wt-f7-refusal-not-resent`、`wt-w5-rejected-uncounted`）5/5 killed（`s16-net-mutants.txt`）。A′ 的 10 條（新增 `wt-w5-identity-world-wire`、`wt-w5-identity-registration-order`、`nch-c3-scoped-name-twice`、`nch-c3-scoped-channel-unchecked`、`nch-c4-scoped-not-hashed`、`nch-c5c-scoped-any-channel`；改寫 find `nch-hash-no-message-channel`、`wg-resync-any-generation`、`wt-t12-scoped-waits-ready`、`wt-w5-rejected-uncounted`）10/10 killed（`s16-net-mutants-a2.txt`）。拿掉 `nch-independent-waits`（被突變的分支已不存在：連線範圍的路與 World 訊息的路不再共用函式）。
  - 遊戲（佇列卡 `bfb077201` 的 12 條：killed 7、存活 2、wrong_failure 3）：
    - `pvp-stage-mismatch-unchecked` 退役（Stage 分支拿掉，X-R2-6）；守舊重建分支的 `pvp-arena-not-again`、`pvp-team-rules-not-followed`、`pvp-stage-not-followed`、`sv-rebuild-new-entry` 改寫到 `movedTo` 的 `GameAgainOn`（意思不變：照 Match 的段重建）；`pvp-team-rules-rebuilt` 換成 `pvp-mismatch-not-left`（同一段、內容不同時不離開）；`pvp-rules-digest-unseen` 改寫 find。
    - `pvp-legs-moves-without-leg` 退役（第 3.2 節第 10 條：這個遊戲的接線走不到，同第 6 條）。
    - wrong_failure 3 條（`pvp-legs-world-leg-unsent`、`pvp-legs-legs-not-by-generation`、`pvp-legs-client-leaves-to-lobby`）：前置步驟加標籤（`[pvp-legs-all-joined]`、`[pvp-client-loaded]`），expect 納入。
    - 新增 `pvp-legs-refusal-unseen`（S16 的拒絕處理）。
    - 佇列卡重跑（`b18fcb5de`，Linux 主機，`build/evidence/wgg-527b/summary.txt`）：VALID，10 條 **10 killed**、存活 0、wrong_failure 0、stale 0；加標籤的 3 條由新標籤殺，`pvp-mismatch-not-left` killed（「同一段、規則不同 → 離開」有測試守）。
- **遊戲**（`games/object_fps_pvp/docs/mutations.json`，交突變佇列卡，不等結果）：拿掉 `pvp-legs-unannounced`、`-replace-before-announce`、`-late-peer-unannounced`、`-moves-on-notice-alone`（`LegMovesOn` 與 outbox 檢查已不存在）、`pvp-team-rules-mismatch-unseen`（X-R2-6：別的 team rule 的 Client 先 `moveTo`、走不到 `ContentMismatch`；由 `pvp-legs-join-other-leg` 守）；改寫 `pvp-legs-client-ignores-replaced`；新增 `pvp-legs-world-leg-unsent`、`-moves-without-leg`、`-join-other-leg`、`-legs-not-by-generation`、`-known-not-carried`。

---

## 5. 審查與驗證

- 本機（S13 完成時）：net 296/296（`s13-net-all.txt`）、orchestration 148/148（`s13-orchestration-all.txt`）、world 344/344（`s13-world-all.txt`）、client 250/250（`s13-client-2.txt`）。
- S16：設計審查（Opus／high）、純淨 Code Review（Fable／high），指出的問題已修（第 2 節 X-R2-11、X-R2-12、第 3 節）。本機（B′′ 後，全量）：net 307/307（`s16-net-all.txt`）、orchestration 148/148、world 344/344（1 skipped）、client 251/251。
- L1（`b18fcb5de`，run 50276415880）：linux-x64、macos-arm64 通過；windows-x64 失敗在新的編譯警告 C4458（`LegSwitchTests.cpp`，本批 `b69057fc5` 的區域變數 `follow` 遮蔽成員）。已改名，下一次 L1 確認。
- **核心 PvP（宣告第 9 節）**：**B′′ 之後逐位元相同**（`compare.py`：masked identical、unmasked identical，26955／26955 行；`s16-core-head-plain.txt`）。t=24 的 Match 也回到相同（實跑確認）。`report --check` 通過。以下是 B′′ 之前的紀錄：base `4fb77d1fc`、head 本次。`report --check` 兩端都通過；`compare.py` 遮罩後**不同**（19324 行，`s16-core-base-plain.txt`／`s16-core-head-plain.txt`）。分析：
  - Match 的摘要每個 tick 都相同；兩個 Client 的摘要序列與 base 相同，但**晚一個 tick**（base 在 t=13 有狀態，head 在 t=14；t=16 起逐 tick 相同）。輸出的最後 40 行（遊戲結果、coverage）相同。行數少 22 行，都是 Client 在遊戲裡少一個 tick 的輸出。
  - **原因（確認）**：在加入路徑每一步記下所在的幀（暫時的記錄程式，跑完還原、不 commit；`s16-joinlog-base.txt`、`s16-joinlog-head.txt`，以 Match 的 `net m t=` 行為幀）：

    | 步驟 | base | head |
    |---|---|---|
    | Client 收到 W1 | （沒有 W1） | t=8 |
    | Client 收到 `WorldLeg`（連線範圍訊息）、交給 `FollowWorldLeg` | — | t=8 |
    | `FollowWorldLeg` 寫 `JoinServerWorld` | — | t=8 |
    | Client 送 `Resync` | **t=8** | **t=9** |
    | 伺服器讀 `Resync` | t=10 | t=11 |
    | Client 第一份資料（綁定） | t=12 | t=13 |

    兩個 Client 相同。W1 與 `WorldLeg` 在 base 送 `Resync` 的同一幀就到了，伺服器先送 W1 不多花時間；多的一幀只在「`JoinServerWorld` 寫下 → `Resync` 送出」：`FollowWorldLeg`（Update）寫、`TakeJoin`（`Last`）記下，`Resync` 由下一幀 `First` 的 `ApplyReplication` 送。之後每一步都晚一幀。
  - **轉交的新判準不成立**（「Match 的輸出逐位元相同；Client 的摘要序列相同，只差加入的 tick；結果相同」）：逐行比 Match 的輸出（`net m` 的行，兩邊各 6861 行），**t=24 有 4 行不同**：base 在 t=24 已收到兩個 Client 的輸入（`present=1 holds=2`），head 沒有（`present=0`）；因此 Match 這一 tick 的 rest 摘要（`9eba6daa…` 對 `bed19175…`）與 u=1 的朝向不同。t=24 之前、之後的 Match 都相同。Client 序列相同只晚一 tick、最後 40 行相同，這兩條成立。
    - 讀法：Client 晚一幀加入，第一筆輸入也晚一幀到 Match；Match 在那一 tick 把「沒收到」的輸入當成沒有輸入，下一 tick 起相同。是同一個原因的後果，但「Match 逐位元相同」寫不成立。
  - 主會話的指示「原因不是這個，或時間到了還沒查清楚：停下回報、不改判準」：原因是這個，但給的判準不成立，所以**沒有改宣告第 9 節**，停下等你定。可選：A. 判準改成「Match 只在 Client 第一筆輸入到達的 tick 不同（輸入的 `present` 與其後果），其餘逐位元相同；Client 序列相同只差加入的 tick；結果相同」；B. 先拿掉那一幀（例：手動加入的 `Resync` 在寫下 `JoinServerWorld` 的同一幀送出），再比一次、看能否回到逐位元相同。
  - 不論哪個，拿掉這一幀可列後續（例：`FollowWorldLeg` 排在 net 送出之前，或 `TakeJoin` 之後同一幀送 `Resync`）。
  - **使用者定 B′′（在 #527 裡消除那一幀，A、B 都不採用）**：第 2 節 X-R2-13。之後逐位元相同（上）。
- L1（`d5ed845ae`，B′′ 與 C4458 的修正，run 50287712518）：linux-x64、windows-x64、macos-arm64 全綠。
- L1（第 4 節與 3.2-6 的 commit）：推送後觸發，結果見 PR。
- 附錄 A 的待決：都已解決。B-1 由修訂 2 取代（上）；S4【4】（`PeerConnected` 的時點）由使用者 B 加 `PeerReady`（HANDOFF `-1218-527-q4-peer-ready`，`NetModule.hpp` 的 `PeerReady`）；`NetInbox::early` 由使用者 A 拿掉（HANDOFF `-1218-527-remove-early`，第 1 節第 8 節的改寫）。

---

## 附錄 A：修訂 1 的紀錄（第一批、第二批、S4、S6；當時的紀錄）

### A.1. 條文的最終文字

- `docs/architecture/target/v2/net.zh-Hant.md`：
  - 第 3 節：網路協議版本 8。
  - 第 8 節〈World 世代與 resync〉改寫：閘門（綁定、較新世代不寫並計數）、伺服器暫停、通知看封包標頭、上行的世代、未綁定時再送 resync；丟棄理由加「較新世代」；範圍的限界拿掉「舊 World 收到新世代」一條。
  - NT-8 補 `NewerGeneration`（九個理由）；**NT-13（World 世代的閘門）**新增。
  - **RC-NT28**（沒有就地跟隨）、**RC-NT29**（Client World 保留中的伺服器訊息不因伺服器換 World 清掉，Client World 換掉時一起消失、不計數）新增。
  - **RC-NT30**（要求／綁定前留著的訊息沒有上限；World 換掉時消失、不計數；Client 斷線時計 Unsent）、**RC-NT31**（綁定前不送輸入）新增（S4【2】【3】）。
- 宣告：第 9 節末句與 S7 的「Linux 完整突變重跑」照 2026-12-17 的突變原則改寫（HANDOFF `v8-arch-gyo2-1217-mutation-principle`）。

---

### A.2. 和宣告的偏差

| # | 一句話 |
|---|---|
| X-1 | 8.3 的 S1 tick 0 案改在**既有連線上的新 Client World** 做，不是宣告寫的「新連線」：新連線沒有 RTT 樣本，結構每幀重送、和值擠同一個資料包，值永遠不會先到（實測）。兩個 S1 案都用三步延遲的連結。主會話 2026-12-17 同意（`-1217-527-stop-four`） |
| X-2 | G3 後半：停寫後再比（最後一則 Ping 還在路上） |
| X-3 | 新增 G8 `[wg-g8]`（殺 `nt-resync-epoch-not-kept`；Gate 加伺服器端的丟包過濾 `dropToClient`） |
| X-4 | 新增 RC-NT29（C11 改寫後浮出的限界）。宣告寫的 RC-NT27 和 `v8-arch-gyo2-diff-reset-whole`（#531）的 RC-NT27 撞號，本卡的兩條改成 RC-NT28、RC-NT29 |
| X-5 | 突變目錄的增減（第 4 節） |
| X-6 | **綁定加下限**（S4 設計審查 B1＝純淨第 3 項）：宣告 5.1 寫「那則訊息的世代必定是伺服器那時的世代」，沒有考慮那個 World 已經換掉、而這個 World 已要了新的。未綁定的 Client World 收到比連線知道的最新世代舊的訊息，記 `StaleGeneration`、不綁定（G9、G9b；突變 `wg-bind-older-than-newest`）。NT-13 第 2 條照改。**這一項改了已核准的宣告文字**（5.1 加修訂註記）；主會話 2026-12-17 判為本卡缺陷、在核准範圍內修 |
| X-7 | 宣告 5.1 的「知道的最新世代＝max（接受、信封、標頭），放在 `ClientSession`」：實作只取接受與標頭、每幀算出不存（`NewestGeneration`）。等價：信封的世代不大於承載它的封包的戳，`RemoteStamp` 只隨最新的 packetId 更新（`Connection.cpp:443-448`） |
| X-8 | 宣告 8.1 的 G7 拆兩案：G7（只判通知 {2, 3}，Client 不換）、G7b（判綁到 3、狀態相等；`wg-resync-any-generation` 的殺手） |
| X-9 | 通知可能跳號：一幀內看到兩次換 World 只發最新的（net 頁第 8 節註明；第二批不能假設通知連號） |
| X-10 | 第二批：宣告第 6 節寫「`MoveOnToNextLeg` 只在『現在每個 Peer 都已交出』之後」。實作只看 `NetOutbox` 是否清空，不再逐一核對 `NextLeg::told`：Peer 在 `ReceiveNet`（`First`）建立，`AnnounceLeg` 每幀在 `EndLeg` 之後（`Update`）對還沒說過的 Peer 發 `LegMovesOn`，所以幀末在場的 Peer 必定都已說過；再核對一次是多餘的程式，它的突變也殺不掉。`told` 只用來「每個 Peer 只說一次」 |
| X-11 | 第二批：Match 被測試手動換 World 的 S0 案（`SwitchMatch`）沒有 `LegMovesOn`；測試照 Match 的程式該做的，替它把下一段告訴 Client（測試輔助，斷言不變；宣告 8.3 已列此輔助的改法） |
| X-12 | 第二批：「Client 跟隨時讀圖一次」以 Sim World 的 epoch 只加一判（`[pvp-legs-client-once]`：建一次 World＝讀一次圖） |
| X-13 | **S4【2】，改了已核准的文字**（宣告 5.3、5.5、5.6 第 4 條；net 頁第 8 節、NT-13 第 4 條）：每個 Client World，包括連線的第一個，都明確送一次 `Resync`；伺服器的新 Peer 也一律等被要求才送。拿掉 `resyncPending`、`ServerHost` 代表「還沒有」的 0（改成 `std::optional`）、`ReceiveNet` 的補寫。先失敗的測試 G10（第一則 `Accepted` 丟掉、伺服器換 World，修正前伺服器一直不送：`q2-g10-before-fix.txt`）。使用者選 A（HANDOFF `v8-arch-gyo2-1217-527-q2-explicit-resync`） |
| X-14 | **S4【3】，改了已核准的文字**（宣告 5.3、5.6 第 2 條；net 頁第 8 節「上行的世代」「Client 送」、NT-13 第 2 條）：未綁定的 Client World 除了 `Resync` 什麼都不送。Client 訊息留在 `NetReplicaState::waitingClientMessages`、綁定的那一幀照順序送；輸入不送（RC-NT31）。先失敗的測試 G11（Rc1：修正前 30 則只收到 25 則、5 則記 `StaleGeneration`：`q3-g11-before-fix.txt`）。「留著還是丟掉」由本卡定：留著（宣告 5.3 修訂註記寫理由）。使用者「照建議」選 B（HANDOFF `v8-arch-gyo2-1217-527-q3-no-send-unbound`） |
| X-15 | X-13 的連帶（本卡在設計審查定）：新 Peer 等被要求，原本會讓「連上到要求」之間寫的伺服器訊息被扣下丟掉，既有的 R1（`ScenarioTests.cpp`，沒有固定步的幀連上也收得到之後寫的每一則）失敗。改成還沒要過的 Peer 把訊息留在 `PeerLedger::heldUntilAsked`，要了現在的世代就在下一個 tick 送出；要了別的世代時計進 `serverMessagesWithheld`（G12）。R1 的判定不變。bevy_replicon 是丟掉並記 log、作者在 `Add<AuthorizedClient>` 時再送（`message_buffer.rs:74-107`、`tic_tac_toe.rs:360`）；GYO 的 `PeerConnected` 在要求之前就發，作者看不到「什麼時候要了」，所以留著。上限：RC-NT30。實作時 `ServerHost` 建 Peer 照位置傳 `0`，讓 optional 變成「已要求 0」，R1 因此仍失敗；改成 `std::nullopt`，突變 `wg-new-peer-asked` 守 |

---

### A.3. 判定的變更

主會話 2026-12-17 判定在已核准範圍內（Q2＝B「Client 留著 World 的 Engine 案例改成換 World」），照「改判定的檢證」走；申請書與檢證結果：`build/evidence/v8-arch-gyo2-world-generation-gate/t10-c11-judgment-change.md`。

- **T10**（`DiffReplicationTests.cpp`，`[sd-generation]`）：輸入改成伺服器換 World 後 Client 也換、連結兩方向三步延遲；判定不變，加前提「舊 World 在路上的值到了新 Client World 並被丟（`StaleEpoch > 0`）」。
  - 檢證者（Opus／high）：要修改——零延遲時舊值根本沒到，`[sd-generation]` 是空檢查（暫時突變 M3 抓不到）→ 改用延遲連結並加前提；改後 M1、M3 都抓得到。
- **C11**（`ChannelTests.cpp`）：輸入不變；判定從「清掉保留訊息並計 `StaleGeneration`」改成保留中照舊保留、新 World 的訊息沒到、伺服器 `serverMessagesWithheld > 0`（S4 前叫 `serverMessagesPaused`）、伺服器 `serverMessagesSent == 0`、Client 的 `NewerGeneration` 不增加、收到＝交出＋丟＋保留中。
  - 檢證者：可採用，第 4 點要修——原本的「沒送」看的是 Client 端，Client 的閘門先丟了，「伺服器照送」（M1）抓不到 → C11、G4 加伺服器端的 `serverMessagesSent == 0` 與 Client 的 `NewerGeneration`；M1 收進目錄為 `wg-paused-sends`，killed。
- 8.3 已列的：S1 改兩案；R2 a 後半 Client 也換；`ToldLeg` 等遊戲端輔助、`[pvp-leg-rejected]`（第二批）。
- **S4【2】【3】帶來的（加入多一個來回；判定都不變）**：
  - **C7**（`DiffReplicationTests.cpp`，`[nch-c7-one-channel]`）：「送出的 part＝收到＋遺失」原本在第 260 幀剛好沒有在途的 part 才成立（伺服器每 tick 都在送：Resource 每 tick 變）。加入晚一個來回後，那一幀有 1 個在途（實測 +0～+5 幀：在途 1、1、1、1、2、2…）。**輸入**加一步：伺服器停下後只跑 Client，直到 `InFlightToSelf() == 0`（`REQUIRE`），再比。**守的性質**：值與它的操作只走值通道。**緩的面**：無（等式不變，只把「沒有在途」寫成前提）。**緊的面**：前提明寫、不靠碰巧。證據 `q2-c7-timeout.txt`。
  - **Module timeout**（`ModuleTests.cpp`，「a client that stops answering ends with Timeout」）：Client 最後一幀的 ack 還在路上，伺服器下一幀收到、`lastReceived` 被刷新，3×4 秒只過了 8 秒。**輸入**：Client 停下後，伺服器先跑一幀（時鐘不動）收完在途的，再過 3×4 秒。判定不變。證據同上。
  - **`kSentBefore`**（`RelationshipReplicationTests.cpp`，`[nr-hide-none-same]`、`[ns-unlimited-same]`）：釘的是整場送出的 bytes 的 hash，加入時序變了就變。**重釘**：兩案的新值完全相同（way 0：17831575157461383946；way 1、2：14075857860618811142），即「沒有 Hide＝N1 前」「預算不夾＝沒有預算」在新時序下仍彼此一致；`370488c04`（【2】之前）兩案照舊值通過（`merge531-net-all.txt`），只加【2】的差分後一起變（`q2-net-all-r3.txt`）。**緩的面**：基準從「N1 前的程式」換成「【2】之後的程式」，N1 前的程式在新時序下的值無法重算——這一點靠兩案一致、與只有【2】的差分這兩項間接支持，未直接證明。**已放寬、沒有別的判定接手**：從此「沒有 Hide 時不多送任何 byte」沒有判定直接守，`kSentBefore` 只是現況的快照加上 way 1、2 彼此相等（S6 設計審查第 5 題）。要你接受這一點。
  - **G3**（`[wg-g3-new-world]`）、**C10**（`[nch-c10-arrives]`、`[nch-c10-not-stale]`）：判定與輸入都不變，仍通過；**通過的理由變了**：「新 Client World 第一幀寫的」現在由 Client 留到綁定後送，不再靠伺服器的 `NetInbox::early`。G3 的測試註解照改。`early` 只剩手寫的原始封包（C10 後半、C10b、C10c）走得到（第 5.4 節的待決）。
  - **R2 b**（`ReplicationTests.cpp`，重連後 `StaleEpoch == 0`）：計數與判定不變，通過。
  - G1～G9、R2 a、S1 兩案：不變，通過。新增 G10～G13。

---

### A.4. 突變

本批只跑這一層、只跑改動行上的／新加或改過的／殺手被改過的（12-17 原則）；本機結果，交突變佇列卡另跑。

- 新增 `wg-` 13 條（宣告第 9 節 11 條＋`wg-paused-sends`、`wg-bind-older-than-newest`）：全部 killed。`wg-bound-late-dropped` 的 find 隨 X-6 改寫，killed。
- 改寫 find（本批程式改了，意思不變）：`nt-generation-unchecked`、`nt-epoch-taken-from-message`、`nt-first-message-epoch-unchecked`：killed。`nt-epoch-taken-from-message` 的殺手換成 B1 的「舊 epoch 的訊息丟並計數」與 G2（8.3 允許）。
- 殺手被改的：`nt-structure-none-as-applied`（S1）killed。
- **`nt-new-ledger-epoch-zero`**：殺手從 R2 a 換成 R2 b（重連），expect 照改。主會話同意（`-1217-527-stop-four`）。
- **`nt-resync-epoch-not-kept`**：R2 a 改輸入後存活；加 G8 殺它，機制不動（主會話選 A，不拿掉 `SetEpoch`）。
- `wg-paused-message-sent`：cases 加 C11。
- 拿掉（被突變的程式已不存在）：`sd-generation-keeps-base`（性質由 G1b、`wg-newer-applied` 守）、`nch-held-cleared-uncounted`（C11 改寫）。
- S4 的命名與衍生值整理：`wg-pause-skipped`、`wg-resync-any-generation`、`wg-paused-message-sent` 的 find 照原意改寫到新的程式（意圖不變），第二個 G7 改名 G7b、`wg-resync-any-generation` 的 cases 跟著改；連同 `wg-paused-sends`、`nt-resync-epoch-not-kept` 重跑，全部 killed。
- 第二批（`games/object_fps_pvp/docs/mutations.json`）：拿掉 `pvp-legs-client-ignores-leg`、`pvp-legs-leg-unsaid`（`legsPlayed` 已不存在）；新增 `pvp-legs-client-ignores-replaced`、`pvp-legs-moves-on-notice-alone`、`pvp-legs-unannounced`、`pvp-legs-replace-before-announce`（拿掉 outbox 的檢查）、`pvp-legs-late-peer-unannounced`。5/5 killed（`s5-mutants.txt`、`s5-mutants-r2.txt`）：`pvp-legs-moves-on-notice-alone` 第一次是 wrong_failure——測試的前提（「收到通知時還沒跟」）被突變本身破壞；前提改由丟包的 Link 觀察（`LegMovesOn` 送到之前已經收過第 2 代的封包），與 `NoteLegMove` 無關，之後 killed。
- **S4【2】【3】**：改寫 find（程式改了）：`nc-wrong-channel`（送出移到 `SendUp`）、`wg-resync-not-retried`、`wg-paused-message-sent`（意思不變）；`wg-pause-skipped` 隨【2】改成「還沒要過的 Peer 也照送」，殺手換成 G12 `[wg-g12-not-sent]`；`wg-uplink-newest` 隨【3】改成「Client 訊息帶的不是綁定的世代」（未綁定時已不送），殺手換成 G11（G3 的前提在突變下先失敗，wrong_failure）。新增 8 條：`wg-first-world-silent`（G10）、`wg-new-peer-asked`、`wg-unasked-messages-dropped`、`wg-unasked-messages-kept`（R1）、`wg-unasked-other-uncounted`（G12）、`wg-unbound-sends-dropped`、`wg-unbound-waiting-kept`（G11）、`wg-unbound-inputs`（G13）。殺手被改的：`nch-values-split`（C7）。14/14 killed（`q23-mutants.txt`、`-r2`、`-r3`）：第一輪 11/14，`wg-pause-skipped` 存活（沒有案例直接看「還沒要過時伺服器什麼都沒送」→ G12 加 `[wg-g12-not-sent]`，放在前提之前）、`wg-unbound-inputs` 存活（G13 沒有寫本地輸入，`encodeRecent` 沒東西可送 → 每幀寫）、`wg-uplink-newest` wrong_failure（上述）。
- 證據：`s1-mutants.txt`、`s1-mutants-r2.txt`、`s3-mutants.txt`、`s3-mutants-r2.txt`、`s3-mutants-r3.txt`、`s4-mutants.txt`、`s4-mutants-r2.txt`、`s4-mutants-r3.txt`。

---

### A.5. 審查與驗證

#### A.5.1 第一批的審查（S4，`53d1f3d2b..739d7311f`）

設計審查 Opus／high（blocker 1、should 2、nit 4）；純淨 Code Review Fable／high（高 1、中高 1、中 4、低 3）。證據 `review-*.txt`。

| 指摘 | 處理 |
|---|---|
| 設計 B1＝純淨 3：未綁定、已要了新世代的 World 被較舊世代綁住 | **修**（X-6，`43df5747a`）：G9、G9b 先失敗再修；改了已核准的宣告 5.1 文字 |
| 純淨 1（高）：第一則 `Accepted` 丟失、重送時帶新世代 → 連線永遠收不到 | **修**（S4【2】，使用者選 A；X-13，`e29a4a77b`） |
| 設計 S1：未綁定時上行帶猜的世代，伺服器在路上再換時被丟、Client 不知道 | **修**（S4【3】，使用者選 B；X-14，`e29a4a77b`） |
| 純淨 2（中高）：暫停中的 Peer 也發 `PeerConnected`，解除時沒有事件 | **待使用者決定**（S4【4】） |
| 設計 S2：核准頁漏兩項偏差 | **修**：X-7、X-8 |
| 純淨 4：`paused` 是衍生值卻另存一份；`ServerHost` 當別層的儲存 | **修**：拿掉 `PeerLedger::paused`，`ReplicateOut` 每幀比 `GenerationOf` 與現在世代；resync 一律記它要的世代。`ServerHost` 記連線層的世代保留（連線跨 World 保留，帳本不保留） |
| 純淨 8：命名、多餘的 `if (newTick)`、`kReplicaDropCount` 手寫 | **修**：`serverMessagesPaused` → `serverMessagesWithheld`；`outgoing` 只在新 tick 有內容，拿掉多餘判斷；`kReplicaDropCount` 由最後一個列舉值推出。`Kind::Resync` 名字照舊（已在 net 頁登記的協議用詞） |
| 純淨 9：測試輔助重複、兩個 G7 | **修**：`DropOf`、`FilterLink` 移進 `NetTestSupport.hpp`（4 個檔案的副本拿掉、`DropLink` 併入）；第二個 G7 改名 G7b。各檔的 `Clock`、`Slow()` 是本批之前就有的重複，不在本批範圍，列後續 |
| 設計 N3：通知可能跳號 | **修**：X-9（net 頁註明） |
| 純淨 5：Client 端狀態散在 5 個欄位、`Current()` 有副作用 | 【2】【3】之後 `askedGeneration` 仍在（重新要求要用它），隱含請求與 `resyncPending` 拿掉了。狀態機化列後續（S6 純淨第 2 項） |
| 純淨 6：留下的舊 Client World 照送上行 | 設計內：伺服器照世代記 `StaleGeneration`；作者留著舊 World 是自己的選擇（net 頁第 8 節「留著舊 World 就收不到新世代」） |
| 純淨 7：沒有原地跟上的路 | 設計內（Q2=B，RC-NT28） |
| 設計 N1、N2：`Accepted()` 防護不一致、確認類上行用 `value_or(0)` | **修**（S6）：隱含請求拿掉後 `Accepted()` 的讀取也沒了；確認與 `DiffReset` 只在處理過值之後送（必定已綁定），改成直接取綁定的世代 |
| 設計 N4：註解過長 | **修**（隨 `NetModule.cpp` 那段改寫） |

#### A.5.2 主會話第 1 題：`Resync` 重送的競態是否列全

設計審查以「每幀的處理順序」把同一幀／同一次讀取的到達順序列成 19 種（全文 `review-*.txt` 與 dev_log〈S4〉）。結論：

- 主會話點名的三種：
  - (a) 標頭新世代＋舊世代訊息同一次讀取：已綁定時照常套用、幀末通知一次（G1、G6）；未綁定時舊 epoch 的記 `StaleEpoch`（G2）。
  - (b) 舊 World 已發的可靠訊息以新戳重送：舊 epoch 的記 `StaleEpoch`（G2、T10）；**本 epoch 的會把未綁定的 World 綁在舊世代——這是 B1，已修（G9、G9b）**。
  - (c) `Resync` 送出後世代又變：讀到它的 World 已換 → 清帳本、記 epoch、仍暫停，Client 看到新戳再送（G7b）；已回應、回應晚於新戳到 → 同 B1（G9b）；回應早於新戳到 → 合法綁在舊世代、之後通知，產品再換（設計內）。
- 其他：`Resync` 被拒送（下一幀再送；B1 的下限用 `newest` 也蓋住這一幀）、一幀內兩次換 World（只通知最新，X-9）、伺服器同一次讀到新舊兩則 `Resync`（OrderedReliable，不會反序）、新 Peer 與 `Resync(現在)` 同幀（不會發生：Client 只能從這個世代的戳得知它）、C10 `early` 與 `Resync` 同幀（G8）、`early` 未放出時換 World（RC-NT26）、暫停中寫的伺服器訊息（G4、C11）。
- 仍開著的一種：未綁定時寫的上行，伺服器在路上再換（設計 S1，Rc1：30 則收到 25 則）——已由 S4【3】關閉（G11）。

#### A.5.3 驗證

- S6 之後：見第 5.4 節末。
- 本機 net 全部 260/260、180406 個斷言（`s4-net-all-r2.txt`，S4 修正後）。
- S3 時：258/258、180018 個斷言（`s3-net-all.txt`）。

#### A.5.4 第二批與 S4【2】【3】的審查（S6，`43df5747a`、`b5cdc06be`、`d5feebe9b`、`e29a4a77b`）

設計審查 Opus／high（blocker 1、should 4、nit 6）；純淨 Code Review Fable／high（高 3、中 3、中低 2、低 4）。摘要：`review-s6-design.md`、`review-s6-pure.md`（證據資料夾）。

| 指摘 | 處理 |
|---|---|
| **設計 B-1（blocker）**：換段前約一個 RTT 內連上的 Client，`LegMovesOn` 進了 `heldUntilAsked`、outbox 清空，`MoveOnToNextLeg` 換 World，訊息隨舊 World 消失；它從沒綁定、收不到通知，跟不上下一段。X-10 的論證被 X-15 推翻 | **已重現**（`LegSwitchTests.cpp`「a Peer that connects right before the Match moves on」，`[pvp-legs-just-connected]`：`told->legs == 0`、900 幀後仍在另一段；`b1-before-fix.txt`；測試本身先不提交，差分在 `b1-failing-test.diff`，修法定了之後和修正一起提交）。**修法待決**：A（建議）Client World 綁定後 `MatchInfo` 的段和建 World 用的段不同就跟過去（遊戲層，不依賴【4】）；B Match 等所有 Peer 的 `heldUntilAsked` 清空；C Engine 對未綁定 World 綁到更新世代也通知（改 NT-13 第 3 條）。已轉主會話 |
| 設計 S-1＝純淨 3：新連線與換 World 後重建的 Peer 對 `PeerConnected` 時寫的訊息處理不一致；作者看不到 Peer 的狀態 | **待使用者決定**（S4【4】，`PeerConnected` 的時點）。已向主會話說明三種情況（第 1 種留、第 2、3 種丟並計數） |
| 純淨 1＝設計 N-5：`NetInbox::early` 只剩手寫封包走得到 | **待使用者決定**（推翻 #530 NT-12 第 7 條，排在【4】之後） |
| 設計 S-2：留著的訊息「排在前面、同通道照順序」沒有測試守 | **修**：G14 `[wg-g14-order]`（每幀一則編號訊息，要求前留著的與之後的都照寫的順序到）；突變 `wg-held-after-outgoing` |
| 設計 S-3：G13 只守「送世代 0」，沒守「根本不送」 | **修**：G13 加「未綁定時沒有一幀送過輸入」；突變 `wg-unbound-inputs-newest`（帶最新世代送，伺服器照收也抓得到） |
| 設計 S-4：核准頁多處過時 | **修**：狀態行、第 1 節 RC、5.1 表（純淨 1、設計 S1、純淨 5、設計 N1／N2）、5.2 末條、5.3 |
| 設計 N-1：NT-13 第 4 條「留到那時」寫得太寬 | **修**：只有沒要過的 Peer 留，要過別的世代的計數不送 |
| 設計 N-2：net 頁行號過時 | **修** |
| 設計 N-3：「下一個 tick」不精確 | **修**：改成「要求被讀到之後的第一個新 tick」 |
| 設計 N-4＝純淨 4 第 3 點：斷線時留著的 Client 訊息不計數 | **修**：沒有連線時計入 `clientMessagesUnsent` 並清空；G15 `[wg-g15-unsent]`；突變 `wg-waiting-unsent-uncounted` |
| 設計 N-6：獨立的伺服器訊息也扣到要求之後（replicon 的獨立訊息、Unity 的 RPC 不等） | **記限界**：RC-NT30 補一句，刻意（Peer 要求前不知道它鏡像哪個世代） |
| 純淨 4：兩條留存佇列沒有上限；flush 被拒就丟 | 上限：RC-NT30（同 RC-NT26 的處理，有點名情境再加）。flush 被拒：和一般送出一致（`clientMessagesRejected`／`reliableRejected` 計數、不重送，net 頁第 8 節「不重送」），不另做 |
| 純淨 5：遊戲用 `NetOutbox` 空當「已告知」的替身 | 和 B-1 同源，隨 B-1 的修法處理 |
| 純淨 7：上行的閘門散在三處、`Uplink` 退化 | **修**：`Uplink` 收成 `UplinkOf` 回傳連線；確認、`DiffReset` 不再 `value_or(0)` |
| 純淨 8：命名 | **修**：`ServerHost::GenerationOf`／`SetGeneration` → `AskedGenerationOf`／`SetAskedGeneration`；`SendUp` → `SendMirroredClientMessage`；測試的 `paused` 變數與訊息改 withheld（`[wg-g1-paused]` 等標籤是突變與文件的識別碼，照舊）。`Current`、`LosingLink` 照舊（本批前就有／測試內） |
| 純淨 11：測試結構 | **修**：連續空行。`LosingLink` 與 `FilterLink` 合一、「兩件事都到才跟」的測試副本、`epoch` 當替身：列後續（遊戲測試的整理） |
| 純淨 12：`kReplicaDropCount`、同一行兩個 `for`、`NewerGeneration` 只剩防禦 | 兩個 `for` **修**（拆成 `sendMessage` 與兩個迴圈）；`Count` 列舉值與 `NewerGeneration` 的角色：本批前的形狀，列後續 |
| 純淨 2：閘門是隱性狀態機 | **列後續**（顯式狀態；牽涉 `Current()` 三處呼叫，不在本卡） |
| 純淨 6、9、10：下一段算三次、`ServerHost` 存 replication 狀態、三元組三種形狀 | **列後續**（B-1 的修法可能改到第 6 項，屆時一起看） |
