# 網路 Module（`engine/modules/net`）

更新：2026-11-22（新頁，`v8-arch-gyo2-net-module` 第 1 步前半 1a：傳輸層）；2026-11-23（第 3 步後半 3b：對時、W-8；新增第 10 節，第 9 節拿掉 3a 的暫時做法，NT-1、NT-4 補 3b）；2026-11-23（第 3 步前半 3a：輸入、重連、CCR-8；新增第 9 節，第 3、7、8 節補，NT-1、NT-3、NT-10 補 3a）；2026-11-23（第 2 步：元件的複製、伺服器訊息、`OnServer()`／`OnClient()`、World 世代；新增第 8 節，第 7 節補登記的東西，NT-1、NT-3、NT-8、NT-9、NT-10 補第 2 步）；2026-11-22（第 1 步後半 1b：握手、存活、登記單位、Peer 實體、套用點；第 1、2 節改寫，第 3 節補握手的種類與 payload，新增第 6、7 節，NT-1、NT-6、NT-7、NT-8、NT-10 補 1b）。由來：[事前宣告](net-module-declaration.zh-Hant.md)（修訂 2，2026-11-22 動工前核准「照建議，全部核准」）D-2、D-3、D-12、第 8 節 G-2、第 12 節。**Design Invariants 與 Replacement Criteria 是草稿，最終文字在合併前核准定稿。**本頁照 1a、1b、第 2 步、3a、3b 的實作寫。；2026-11-23（PR-1 合併前設計審查的修正：B1、B2、S1～S4、小事 1～7，dev_log review_fixes）；2026-11-30（`v8-arch-gyo2-net-relationship`：關係的複製與一則＝一次 commit，新增第 15 節，NT-1、NT-8、NT-9 補句、NT-11 新增，RC-NT10～13；[事前宣告](net-relationship-declaration.zh-Hant.md)修訂 8，使用者 2026-11-30 動工前核准；**實作，最終文字在合併前核准定稿**）；2026-12-02（`v8-arch-gyo2-save-loadout` 第 1 步：遊戲登記的 Client 訊息，第 8 節加「Client 訊息」，第 3 節的網路協議版本改 6，第 7 節補通道與登記，NT-1、NT-3、NT-6 補句，RC-NT14；[存檔批宣告](save-loadout-declaration.zh-Hant.md)第 5、16 節，使用者 2026-12-01 動工前核准 `v8-arch-gyo2-save-loadout-approved`；**實作，最終文字在合併前核准定稿**）；2026-12-03（`v8-arch-gyo2-i4-net` 第 1 步：`PeerVisibility` 三態、跟隨中的實體也能藏，第 14、15 節、NT-1、NT-11 (2) 補；第 2 步：新實體的上限 `SpawnBytesPerTick`，第 14 節、NT-1 補；[事前宣告](i4-net-declaration.zh-Hant.md)修訂 1，使用者 2026-12-02 動工前核准；**實作，最終文字在合併前核准定稿**）；2026-12-12（`v8-arch-gyo2-sync-diff`：元件內差分，第 8 節加〈元件內差分〉，RC-NT15～19；事前宣告（冷庫 `docs/architecture/target/v2/net-sync-diff-declaration.zh-Hant.md`）修訂 1，使用者 2026-12-12 動工前核准；**實作，最終文字在合併前核准定稿**）；2026-12-13（RC-NT15 從限界改成缺陷：使用者合併前核准時判定是機制的缺口，PR #499 是缺陷版，修正卡 `v8-arch-gyo2-diff-write-detection`，HANDOFF `v8-arch-gyo2-1213-diff-write-detection-card`）；2026-12-13（`v8-arch-gyo2-diff-write-detection` N1：入口與送出前的驗證改比 Kernel 的寫入序號（W-11），第 8 節「作者介面」「直接寫」改寫，DI-6 新增，RC-NT15 改成已修正；[事前宣告](diff-write-detection-declaration.zh-Hant.md)，使用者 2026-12-13 選 Q1＝A、動工前核准 `v8-arch-gyo2-1213-diff-write-q1-a`；**實作，最終文字在合併前核准定稿**）；2026-12-16（`v8-arch-gyo2-sync-diff` E-b：Engine 從型別的欄位生成無損 codec（`FieldCodec`），差分路徑只用它；第 8 節的編碼與〈元件內差分〉改寫，RC-NT20、RC-NT21；E-b 宣告（冷庫 `docs/architecture/target/v2/net-sync-diff-eb-declaration.zh-Hant.md`）修訂 1，使用者 2026-12-13 動工前核准 `v8-arch-gyo2-1213-approve-499-eb`；**實作，最終文字在合併前核准定稿**）；2026-12-17（`v8-arch-gyo2-net-channels`：通道登記機制。傳輸層的可靠性五種、每條通道的重送設定；同步自己的四條通道、產品的通道表、訊息選通道；第 2、3、4、5、7、8 節改寫，NT-1、NT-3、NT-8 補，NT-12 新增，RC-NT22～26（宣告寫的 RC-NT20～24 和 E-b 撞號，改號）；事前宣告（冷庫 `docs/architecture/target/v2/net-channels-declaration.zh-Hant.md`）修訂 2，使用者 2026-12-13「照建議核准。」（Q1＝C、Q2＝A、Q3＝B）；**實作，最終文字在合併前核准定稿**）；2026-12-17（`v8-arch-gyo2-diff-reset-whole`：`DiffReset` 後伺服器不送整份的缺陷。第 8 節〈元件內差分〉「斷層」改寫，DI-4 補末句，DI-7 新增，RC-NT19 補說，RC-NT27 新增並改成已修正；[事前宣告](diff-reset-whole-declaration.zh-Hant.md)，使用者 2026-12-17「A2，核准 DI-7」`v8-arch-gyo2-1217-diff-reset-q1-a2`；**實作，最終文字在合併前核准定稿**）；2026-12-17（`v8-arch-gyo2-world-generation-gate` 第一批：World 世代的閘門。Client World 只鏡像一個伺服器世代、較新世代的訊息不寫進它（`NewerGeneration`）；伺服器換 World 後對既有連線先暫停、等現在世代的 resync；通知看封包標頭；第 3、8 節改寫、範圍的限界拿掉一條，NT-8 補，NT-13 新增，RC-NT28、RC-NT29（和 `v8-arch-gyo2-diff-reset-whole` 的 RC-NT27 撞號，改號）、RC-NT30、RC-NT31；網路協議版本 8；實作時改了已核准的文字：每個 Client World 都明確 resync、新 Peer 也等被要求（使用者選 A，HANDOFF `v8-arch-gyo2-1217-527-q2-explicit-resync`）、未綁定的 Client World 不送 Client 訊息與輸入（使用者「照建議」選 B，HANDOFF `v8-arch-gyo2-1217-527-q3-no-send-unbound`），NT-13 第 2、4 條；事前宣告（冷庫 `docs/architecture/target/v2/world-generation-gate-declaration.zh-Hant.md`）修訂 1，使用者 2026-12-16「照建議，都核准」（Q1＝B′、Q2＝B、Q3＝A）；**實作，最終文字在合併前核准定稿**）；2026-12-18（同卡，宣告修訂 2：World 轉換協議。判準「活過 World 替換的放連線層、描述 World 的放 World」；換上之前不碰連線層（`WorldSwap`）、每個伺服器 World 自己的世代、公告 `ServerWorld`、加入閘、`PeerReady`、連線範圍的伺服器訊息、facts 分成連線的與 World 的（World 的在 resync 比，不一致拒絕 World、連線保留）、session 紀錄；第 1、3、6、7、8 節改寫，NT-1、NT-10、NT-12、NT-13 改寫，RC-NT26 拿掉、RC-NT30 改寫、RC-NT32～34 新增；協議版本仍是 8（#527 未合併，併進 8）；[宣告修訂 2](world-generation-gate-declaration-r2.zh-Hant.md)，使用者 2026-12-18「核准 #527 宣告修訂 2」，Q8＝A、Q9＝A；**實作，最終文字在合併前核准定稿**）；2026-12-19（`v8-arch-gyo2-net-withhold-at-write`：回歸修正。伺服器訊息在寫入時判 ready（Q3＝A），就緒前寫的不再於就緒後送出；client World 換 epoch 時寫入前的也不送；第 8 節「伺服器只送給 ready 的 Peer」與「World 結束時的計數」補時點；DI 4 本文不改（程式改成照它做）；[小宣告](net-withhold-at-write-declaration.zh-Hant.md)，主會話 2026-12-19 核准；**實作，最終文字在合併前核准定稿**）

Owner：架構。程式：`engine/modules/net/`（`GYO::Engine::Net`，target `GYO::Net`，登記單位 `NetModule`）。行為測試：`tests/common/net/`（ctest `net.header`、`net.connection`、`net.transport`、`net.link`、`net.handshake`、`net.liveness`、`net.module`、`net.replication`、`net.scenario`、`net.input`、`net.reconnect`、`net.clock`、`net.relationship`，標籤 `cpu`；負向編譯樣本 `net.relationship_compile_fail`，configure 時）；突變清單 [`scripts/net_mutations.json`](scripts/net_mutations.json)（`nt-`、`nr-`、`nc-`）。Client 訊息的案例（`ClientMessageTests.cpp`，`client message:`、`[nc-…]`）在 `gyo_net_tests` 裡，但 ctest 的 group 清單（`tests/common/net/CMakeLists.txt:19-20`）沒有 `client message`，所以沒有 ctest 跑它們（2026-12-02 查到，待補）。

## 一個例子

PvP 射擊的 Client 在第 100 步要把「開槍」可靠地送到 Match，同時每個 tick 送一份不可靠的位置。

- Client 的 `Connection` 有兩條通道：0 號 Ordered Reliable（優先度 1）、1 號 Unreliable（優先度 0）。`Send(0, 開槍)`、`Send(1, 位置)` 只是排進佇列。
- 這一幀的送件時，`Collect(now, {tick=100, 世代})` 把該送的片裝進封包（先放優先度高的），交給 `UdpLink` 送出。標頭帶 tick 100、連線識別、packet id、以及「我收到 Match 的最新封包是哪個、它之前 32 個收到哪些」。
- 這個封包掉了。Match 的回覆沒有確認它；過了 `max(1.5×RTT, 下限)`，「開槍」放進下一個封包重送。位置不重送：下一個 tick 會送新的。
- Match 的 `Connection::Receive(bytes, now)` 讀標頭、比連線識別、去重，把訊息放進各通道的收件佇列，`Pop(0)` 拿到「開槍」，恰好一次。每個丟掉的封包或片都記在一個理由下（重複、太舊、分片逾時……）。
- 測試把 `UdpLink` 換成 `MemoryLink`：同一個種子每次掉同樣的包、重複同樣的包、延後同樣的包，上層一行不改。

連線本身：Client 送「請求」，Match 回「挑戰」（一個它算得出來的雜湊，自己不留任何東西），Client 帶著請求與挑戰回「回應」，Match 比協議版本、協議雜湊、步長、配發器範圍、（有權威策略時）一致性指紋，問產品要不要收，然後回「接受」或「拒絕」（寫明哪一項）。接受之後 Match 的 World 多一個 Peer 實體，並發 `PeerConnected`；Client 關掉或 10 秒沒消息，Peer 實體刪掉並發 `PeerDisconnected`（理由 `ClosedByRemote`、`Timeout`……）。

單機的 2D 橫版不選網路：Product 沒有 `NetProductOptions` 就不建 socket、不建傳輸物件；World 沒有 `NetWorldOptions` 就不登記任何東西（G-1）。

## 1. 位置與依賴

```text
GYO::Base、GYO::OS、GYO::Time、GYO::Kernel、GYO::Orchestration
GYO::WorldTime、GYO::Rollback、GYO::Authority、GYO::EntityIds   ◄── GYO::Net
```

- 登記檔 `config/modules.csv` 的 `net` 列（1b 起，宣告 D-10）：`library_only=no`、`default=yes`、`depends=world_time;rollback;authority;entity_ids`、登記單位 `GYO::Engine::Net::NetModule`（`engine/net/NetModule.hpp`）。1a 時是 `library_only=yes`、`default=no`。
- link 寫在 `engine/modules/net/CMakeLists.txt`：`GYO::Base`、`GYO::OS`、`GYO::Time`（IO 層的單調時鐘，D-9）、`GYO::Kernel`、`GYO::Orchestration`；其他 Module 從登記檔來（`gyo_link_registered_dependencies`）。反方向沒有。socket 只經 `core/os` 的 `DatagramSocket`（宣告 D-1；AGENTS §1-4：一個外部組件一個 adapter，OS 的 socket 的 adapter 是 `core/os`，`UdpLink` 只是轉接）。網路 Module 不 include 平台標頭。
- 標頭：
  - `NetFailure.hpp`：錯誤 `NetFailure`（E2，`…Failure` 照命名規範 N25）。
  - `Link.hpp`：`Endpoint`、`ReceivedDatagram`、`Link`（interface）。
  - `UdpLink.hpp`、`MemoryLink.hpp`：兩個 Link。
  - `PacketHeader.hpp`：標頭、封包種類、`SequenceNewer`。
  - `Connection.hpp`：通道、設定、丟棄理由、計數、`Connection`。
  - `Handshake.hpp`：斷線理由、`IdRange`、連線的事實 `HandshakeFacts`（握手比）與 World 的事實 `WorldFacts`（resync 比）、請求與接受的內容、`SessionSettings`、`CompareFacts`、`CompareWorldFacts`。
  - `ClientSession.hpp`、`ServerHost.hpp`：連線層（握手、存活、keepalive），仍是純的狀態機。
  - `NetService.hpp`：Product 一份的傳輸物件與 `NetProductOptions`。
  - `NetModule.hpp`：登記單位、`NetWorldOptions`、`Peer`、`PeerConnected`、`PeerReady`、`PeerDisconnected`、`NetWorldLink`。
- 內部：`src/ByteCursor.hpp`（小端序的 span 讀寫，不依賴 `core/io` 的 stream；宣告第 7 節第 4 項）。

## 2. 組成

| 部件 | 做什麼 | 不做什麼 |
|---|---|---|
| `Link` | 送一個 datagram 到某個 `Endpoint`；收一個（沒有就回「沒有」）；不阻塞 | 不認得封包、通道、遊戲狀態 |
| `Endpoint` | 不透明的 `u64`，意思屬於做出它的 Link；上層只比較、複製 | — |
| `UdpLink` | 包 `OS::DatagramSocket`；`ToEndpoint` 把 IPv4 四個 octet 與 port 放進低 48 位元；決定 OS 錯誤對網路的意思：送件 `WouldBlock`→`LinkBusy`、`Unreachable`→`Unreachable`、收件 `TooLarge`→`DatagramTooLarge`、其他→`LinkFailed`（os.md DI 7 把這個判斷交給呼叫者） | 不重試、不計數 |
| `MemoryLink` | 同一行程的一對端點；每個方向可設掉包率、重複率、延後（延後幾步）；splitmix64 固定種子，跨平台結果相同；計數注入的掉包、重複、延後；可觀察每個注入的 datagram | 不讀時鐘：時間是 `Advance()` 的步數 |
| `Connection` | 一條連線的純狀態機：`Send` 排訊息、`Receive(bytes, now)` 收、`Collect(now, stamp)` 給要送的 datagram、`Pop` 交出訊息、`KeepAlive` 給一個 AckOnly、`Close` 送斷線 | 不碰 socket、不讀時鐘、不認得 World |
| `ClientSession` | Client 端的連線層：請求、回應的重送，接受或拒絕，存活（連線→中斷→斷線），閒置時的 keepalive；接受後持有一條 `Connection`；記著伺服器公告的最新世代（`Announce`，修訂 2） | 同上 |
| `ServerHost` | 伺服器端的連線層：無狀態的挑戰、比對連線的事實、問產品、配連線識別；每個連線一條 `Connection`、存活、keepalive；事件 `Connected`／`Disconnected`；每條連線最後一次 resync 要的世代、epoch、被拒（修訂 2） | 同上 |
| `NetService` | Product 一份：Link 與連線層；`Pump` 收、`Flush` 送、`Close` 給產品關；伺服器 World 的世代（`BeginServerWorld`、`AnnounceServerWorld`）與每條連線的 `NetSessionRecord`（修訂 2） | 不認得 World 的型別（World 那一半在 `NetModule` 的 System） |

**設定**（`ConnectionSettings`；預設值與系譜）：

| 欄位 | 預設 | 系譜 |
|---|---|---|
| `mtu` | 1200 | lightyear `crates/io/link/src/mtu.rs:5` `DEFAULT_MTU` |
| 重送延遲 | `max(resendFactor × 平滑 RTT, resendMinDelay)`，每條通道各自設定（`ChannelSettings`，`v8-arch-gyo2-net-channels`）；預設 1.5、0 | lightyear `channel/builder.rs:620-638` `ReliableSettings`（`rtt_resend_factor` 1.5、`rtt_resend_min_delay` 預設 0） |
| 平滑 RTT | 第一個樣本直接採用，之後 `rtt += (樣本 − rtt) / 12`，整數奈秒 | lightyear `crates/core/sync/src/ping/estimator.rs:4` `RTT_EWMA_ALPHA = 1/12` |
| `fragmentTimeout` | 3000 ms | lightyear `channel/receive.rs:53` `DISCARD_AFTER` |
| `maxMessageBytes` | 16 MiB | lightyear `channel/fragments/receive.rs` `DEFAULT_MAX_FRAGMENTED_MESSAGE_SIZE` |
| `disconnectPackets` | 10 | lightyear `crates/connection/netcode/src/client.rs:57` `num_disconnect_packets` |
| `reliableWindow` | 256 | 本卡定：u16 的序號用一半以內就不會判錯先後；256 遠大於 64 Hz 下一個 RTT 內的可靠訊息數。要是 2 的次方（斷言，審查小事 4）：環以 `id % 大小` 索引，65 536 整除才不會在回繞處讓窗內兩個 id 落在同一格 |
| `inboxCapacity` | 1024 | 本卡定（設定值） |
| `sendQueueCapacity` | 4096 | 本卡定（設定值） |
| `maxPendingFragmented` | 64 | 本卡定（設定值） |

封包層記住的歷史（送出 1024 個、收到 1024 個）是內部常數，遠大於一個標頭確認的 33 個。

**連線層的設定**（`SessionSettings`；都是設定值）：

| 欄位 | 預設 | 系譜 |
|---|---|---|
| `keepaliveInterval` | 100 ms：距上次送出超過它才送 keepalive；握手的請求、回應也照這個間隔重送 | lightyear netcode `crates/connection/netcode/src/lib.rs:116` `PACKET_SEND_RATE_SEC = 1/10`；送 keepalive 的判斷照 `server.rs:893`（`last_send + rate < now`） |
| `interruptAfter` | 1 s：Client 超過它沒收到就進「中斷」 | 主會話定（10 個 keepalive 間隔） |
| `timeoutAfter` | 10 s：超過它沒收到就斷線（`Timeout`），兩端都是 | lightyear netcode `server.rs:34` `CLIENT_TIMEOUT_SECS`；判斷照 `server.rs:856`（`last_receive + timeout < now`） |
| `handshakeTimeout` | 15 s：握手超過它沒完成就 `HandshakeTimeout` | lightyear netcode `lib.rs:115` `CONNECTION_TIMEOUT_SEC` |

門檻一律是「超過」：剛好等於門檻還不算。

## 3. wire 格式

所有欄位小端序。版本 `kProtocolVersion = 1`；格式只隨版本變。

**標頭**（24 bytes；lightyear 的五欄 `type`、`packet_id`、`ack`、`ack bitfield`、`tick` 加魔數、協議版本、連線識別、World 世代，宣告 D-2）：

| 位移 | 大小 | 欄位 | 說明 |
|---|---|---|---|
| 0 | u16 | 魔數 | `0x4E47`（線上的位元組是 `'G' 'N'`） |
| 2 | u8 | 協議版本 | 1 |
| 3 | u8 | 封包種類 | 下表 |
| 4 | u32 | 連線識別 | 握手產生（1b）；不符的 datagram 丟掉並計數 |
| 8 | u32 | World 世代 | 送端 World 被替換時加一（D-5，第 2 步起用） |
| 12 | u16 | packet id | 每送一個封包加一，只增不重用（2^16 回繞）；第一個是 1 |
| 14 | u16 | ack | 收到對方最新的 packet id（什麼都沒收到時是 0：id 0 要回繞一圈才送到） |
| 16 | u32 | ack bitfield | 第 i 位＝ `ack − 1 − i` 也收到了（之前 32 個） |
| 20 | u32 | tick | 送端 World 的 tick（D-9：判定用的時間只有 tick） |

**封包種類**：

| 值 | 種類 | 說明 |
|---|---|---|
| 1 | `Data` | 帶訊息（可以沒有），要求對方確認 |
| 2 | `AckOnly` | 只有標頭；不要求確認，兩端閒置時不會互相回 ack 不停（lightyear `packet_type.rs:27-37`） |
| 3 | `Disconnect` | 送端關閉連線；冗餘送 `disconnectPackets` 個 |
| 16 | `ConnectRequest` | Client 的請求（下表）；連線識別 0 |
| 17 | `Challenge` | 伺服器的挑戰：u64 |
| 18 | `ConnectResponse` | 請求的內容原樣＋挑戰 u64 |
| 19 | `Accepted` | 接受（下表）；標頭的連線識別＝新的連線識別 |
| 20 | `Rejected` | 拒絕：理由 u8（`DisconnectReason`）＋u16 長度前綴的說明文字 |

其他值是 `UnknownPacketKind`。0 不是種類。握手的封包 packet id 與 ack 欄都是 0，不經 `Connection`（`Connection` 讀到握手的種類是 `DecodeFailed`）。

**請求的內容**（`ConnectRequest`，種類 16 與 18）：

| 欄位 | 大小 | 說明 |
|---|---|---|
| 網路協議版本 | u32 | `kNetProtocolVersion`（8；8 起是 World 轉換協議：握手只比連線的事實、接受不帶 World 的事實，伺服器 World 對每條連線公告自己（`ServerWorld`），Client World 用帶 World facts 的 resync 要了才送，不一致回 `ResyncRefused`，加連線範圍的伺服器訊息（`ConnectionMessage`，種類 11），請求不再帶 epoch（Client World 的 epoch 由 resync 帶；使用者 2026-12-18 A，推翻窄複查 R2 的「請求帶 epoch」），`v8-arch-gyo2-world-generation-gate` 修訂 2；7 起通道的編號與用途改變（第 7 節：0 結構更新、1 值、2 確認類、3 輸入、4 起產品通道），`v8-arch-gyo2-net-channels`；6 起可靠通道多一種遊戲登記的 Client 訊息（種類 7，第 8 節「Client 訊息」），`v8-arch-gyo2-save-loadout`；5 起結構更新多「替換」（op 5），關係的來源隨結構走，`v8-arch-gyo2-net-relationship`；4 起結構更新多「附上」「藏起」兩種操作，`v8-arch-gyo2-interact-door`；2 起接受帶 salt、請求帶 epoch（8 拿掉），審查 S2、窄複查 R2；3 起每則值訊息帶延後清單，PR-2 第 5 步，PR-2 審查 M2：PR-1 的 2 已進 gyo2，所以升版）：標頭之上的訊息的意思；標頭的 `kProtocolVersion` 是分幀，不同就根本讀不了 |
| 傳輸雜湊 | u64 | `NetService::TransportHash()`：產品的通道表、連線範圍的伺服器訊息（照名字排序：名字、codec 版本、通道，`conn:`）與傳輸的 wire 設定（修訂 2 起；登記的雜湊、步長、配發器範圍、指紋改由 resync 帶，第 8 節） |
| 使用者 id | u64 | 不透明；產品對到自己的 Player |
| salt | u64 | 3a：每次握手一個；同一次握手重送的回應帶同一個，重連（新的握手）帶更大的（D-8）。審查 S2 起是遞增的：IO 層單調時鐘的奈秒，時鐘沒動時取上一個加一。限界：單調時鐘只在同一個行程內可比，重開的 Client 抽到的 salt 可能比上一個行程的小，這時新握手被當成舊的丟掉，要等舊連線逾時（10 秒，小於握手逾時 15 秒）。接受（Accepted）帶回同一個 salt |
| token | u16＋bytes | 只帶、不驗證（Q7） |

請求的 datagram 不得小於挑戰（32 bytes），不夠就補零：伺服器回的永遠不比收到的大（防放大）；伺服器不回小於挑戰的請求（`Unexpected`）。

**接受的內容**（種類 19）：連線識別 u32（隨機、非 0）、salt u64（它回應的那次握手的）。修訂 2 起不帶 World 的事實（tick、步長、World 世代、配發器範圍）：換 World 就過時；Client 從 `ServerWorld` 得知伺服器 World，對時只用綁定世代的戳（第 8、10 節）。

**Data 的 payload**：標頭之後一連串的 entry，直到 datagram 結束。

| 欄位 | 大小 | 說明 |
|---|---|---|
| 通道 | u8 | 通道的編號（兩端照同樣的順序列通道） |
| flags | u8 | bit 0：分片；其他位元必須是 0 |
| id | u16 | 可靠的三種與序列的兩種：通道內的訊息序號；Unreliable 的分片訊息：重組用的編號；Unreliable 不分片：0 |
| 分片序號 | u16 | 只在分片時有 |
| 分片總數 | u16 | 只在分片時有；2 以上 |
| 長度 | u16 | 這一片的位元組數 |
| 內容 | 長度 | — |

- 不分片的訊息最多 `mtu − 24 − 6` bytes（1200 時 1170）；超過就切成每片 `mtu − 24 − 10` bytes（1200 時 1166）。
- 讀不了的 payload（未知的通道、分片序號超過總數、超過上限的長度、剩下不夠）是 `MalformedPayload` 或 `Truncated`；整個 datagram 丟掉、計數、`Receive` 回錯誤。

## 4. 通道、確認、重送

- **五種通道**（宣告 D-2 的兩種；`v8-arch-gyo2-net-channels` 加三種，通道宣告（冷庫 `docs/architecture/target/v2/net-channels-declaration.zh-Hant.md`）第 4.2 節，Q1＝C；照 lightyear `ChannelMode` 的五種）：
  - `Unreliable`：每則最多一次、不保證順序；分片的訊息全到才交出，`fragmentTimeout` 內沒到齊就整則丟。
  - `OrderedReliable`：每則恰好一次、照送的順序；收方去重、缺號時等。
  - `UnorderedReliable`：每則恰好一次、到齊就交出，不等缺號；收方在窗內去重（已交出的再到計 `DuplicateMessage`）。
  - `SequencedUnreliable`：不重送；每則有序號，比已交出的最新那則舊的就丟（`Superseded`）；一則完整時，還在組的更舊的也丟。組裝中的位置（`maxPendingFragmented`）滿時讓出最舊的那則（`BufferFull`），不拒收較新的。
  - `SequencedReliable`：重送到被確認；收方只留最新的一則，比已交出的舊的丟（`Superseded`）；那片照樣算收到、封包照樣確認，送方就停止重送。最後一則一定交出。
  - `reliableWindow`：送方是可靠的三種各自在途的上限；收方只有 `OrderedReliable`、`UnorderedReliable` 有窗（超出窗的片照舊拒收不確認），`SequencedReliable` 只留最新一則、沒有窗。判斷用 `IsReliable(kind)`、`IsSequenced(kind)`、`HasReceiveWindow(kind)`（`Connection.hpp`）。
  - `SequencedReliable` 的送方和有序可靠一樣保留並重送每則未確認的訊息，收方只交出最新的（照 lightyear：`crates/transport/transport/src/channel/send.rs:128` 的 `SequencedReliable` 走同一個 reliable sender）。種類不上 wire，兩端的通道表由協議雜湊比（第 7 節）。
- **重送設定在通道上**：`ChannelSettings::resendFactor`、`resendMinDelay`（照 lightyear `ReliableSettings`）；只影響送方，不進協議雜湊。`ConnectionSettings::resendMinDelay` 已拿掉。`resendFactor` 要有限、不為負（產品通道由 `NT-E8` 擋；`Connection` 收到別的是程式錯誤）；延遲在 double 裡算、上限夾在 `NetTime` 的範圍內。
- **優先度**：每條通道一個數值；裝封包時先放優先度高的通道的片，相同的照通道的順序（第 5 步才用到頻寬分配）。
- **確認**（Gaffer 式，照 lightyear）：packet id 只增；每個標頭確認對方最新的 packet id 與它之前 32 個；封包被確認 ⇒ 它帶的可靠訊息的片被確認。
- **重送在訊息層**：可靠的片在那條通道的重送延遲之後還沒被確認，就放進下一個封包（不是重送舊封包）。
- **被確認之後就不能丟**：一個封包裡只要有一片可靠訊息超出收方的窗，整個封包在被使用之前就拒收（`ReliableWindowFull`），不記成收到、不確認，送方會重送。
- **AckOnly**：收到要求確認的封包、而這一輪沒有資料要送時，送一個 AckOnly。

## 5. 丟棄的計數（宣告 D-12）

每個丟棄的出口一個理由，各自計數（`ConnectionStats::drops`），每條通道另記各理由丟了幾片（`ChannelStats::piecesDropped`）。計數不寫判定資料；1b 起交給 Peer 實體或 World 的 Resource。

| 理由 | 單位 | 什麼時候 |
|---|---|---|
| `DecodeFailed` | datagram | 標頭或 payload 讀不了（`Receive` 也回錯誤） |
| `ConnectionMismatch` | datagram | 連線識別不符 |
| `DuplicatePacket` | datagram | 已收過的 packet id |
| `TooOld` | datagram | 比收到的歷史（1024 個）還舊，分不出是不是重複 |
| `ReliableWindowFull` | datagram | 帶了超出收方窗的可靠片：拒收、不確認 |
| `DuplicateMessage` | 片 | 已收過的可靠片 |
| `FragmentTimeout` | 片 | Unreliable 的分片訊息逾時沒到齊 |
| `BufferFull` | 片 | Unreliable 的收件佇列滿，或分片重組的位置滿 |
| `Superseded` | 片 | 序列的通道：比已交出的最新那則舊，或比剛交出的那則舊、還在組的（`v8-arch-gyo2-net-channels`） |
| `SendRejected` | 訊息 | `Send` 拒收（送件佇列滿，或大於 `maxMessageBytes`） |
| `UnknownSource` | datagram | 連線層：沒有連線的來源送來的資料封包（含斷線之後才到的） |
| `Unexpected` | datagram | 連線層：不合狀態的握手封包（送到伺服器的挑戰、連上後才到的 `Accepted`、小於挑戰的請求） |

「片」：不分片的訊息是一片，分片的訊息每個分片一片；重送也算送出的片。

判定 G-2 的件數突き合わせ用兩種單位，都要逐項相等：
- datagram（每個方向）：送出＋注入的重複＝收下＋各封包層理由的丟棄＋注入的掉包；
- 片（每個方向、每條通道）：送出的片＋注入的重複裡的片＝交出的片＋各理由丟的片＋注入的掉包裡的片。

## 6. 握手與存活（宣告 D-6、D-8）

- **握手**：Client「請求」→ Match「挑戰」→ Client「回應」→ Match「接受」或「拒絕」。
  - **挑戰無狀態**：挑戰＝伺服器的隨機 secret、來源 endpoint、請求的位元組做 SHA-256 取前 64 位元（`Detail::ChallengeOf`）。Match 收到回應時重算，對了才比對、才配連線；在那之前不為握手留任何東西。系譜：netcode.io 的 challenge token（lightyear 的 netcode crate）。
  - **比對的順序**（`CompareFacts`，第一個不同的回拒絕）：網路協議版本、傳輸雜湊（都是 `ProtocolMismatch`，說明寫哪一項）。修訂 2 起 World 的事實不在握手比，在每個 Client World 的 resync 比（`CompareWorldFacts`，第 8 節）：登記的雜湊（`ProtocolMismatch`）→ 步長（`StepLengthMismatch`）→ 配發器範圍重疊（`IdRangeOverlap`，說明寫兩個範圍）→ 指紋（`FingerprintMismatch`）；不一致時拒絕的是那個 Client World，連線保留。
  - **K1 不比指紋**（resync 時）：Client World 沒有指紋（沒有權威策略）時不比；有時，伺服器 World 也要有、而且相同。
  - **產品決定收不收**：`NetProductOptions::admission` 在「接受」之前呼叫，回 `Err` 就是 `Refused`，說明是錯誤的訊息。同一個 endpoint 的重連也在這之後才結束舊連線（第 9 節）。
  - 挑戰回錯：`ChallengeFailed`。同一個 Client 重送回應（它的「接受」掉了）時，Match 回同一個連線識別。
- **斷線理由**（`DisconnectReason`）：`Closed`、`Timeout`、`ClosedByRemote`、`ProtocolMismatch`、`StepLengthMismatch`、`IdRangeOverlap`、`FingerprintMismatch`、`ChallengeFailed`、`HandshakeTimeout`、`Refused`。關閉時冗餘送 10 個 Disconnect（第 2 節）。
- **存活**：
  - 這條連線的任何 datagram（連線識別相符，重複的也算）都刷新「最後收到」。別的連線的不算。
  - 距上次送出超過 `keepaliveInterval`、這一幀又沒有別的要送時，送一個 AckOnly 當 keepalive（不另設種類：AckOnly 本來就不引發回 ack）。有資料要送的那一幀不送 keepalive。
  - Client：超過 `interruptAfter` 沒收到 →「中斷」（連線保留，收到任何東西就回到「連線」）；超過 `timeoutAfter` →「斷線（`Timeout`）」。伺服器：超過 `timeoutAfter` 就斷線。
  - 斷線之後不自己重連：重連是新的 Client World（產品的 `ReplaceWorld`），新 World 的第一幀照它的 `NetConnectTarget` 開新的握手；沒有就不連（D-8）。〔`v8-arch-gyo2-net-connect-target`，使用者 2026-11-25「選(1)，socket延後開」，事前宣告（冷庫 `docs/architecture/target/v2/net-connect-target-declaration.zh-Hant.md`）；**最終文字在合併前核准**〕

## 7. 接線（宣告 D-3、D-10；編排層 O-12、O-15）

- **Product 一份**：`ProductDescription::options` 有 `NetProductOptions` 時，`NetModule::Configure` 建 `NetService` 放進 Product 一份的共用處：
  - Link：給了 `link`（例：`MemoryLink` 的一端）就用它；沒給就照 `bind` 開 UDP（`UdpLink`）。〔`v8-arch-gyo2-net-connect-target`，使用者 2026-11-25「選(1)，socket延後開」，事前宣告（冷庫 `docs/architecture/target/v2/net-connect-target-declaration.zh-Hant.md`）；**最終文字在合併前核准**〕Server 在這裡開（要 listen；開不了回報 `NT-E4`）；Client 在第一次拿到 `NetConnectTarget` 時才開（單人模式不開 port），開不了計一次 link failure（`NetLinkFailed`）、不連；換到沒有目標的 client World 時送完剩下的 datagram 就關掉（下一個帶目標的再開）。
  - **連誰**：〔`v8-arch-gyo2-net-connect-target`，使用者 2026-11-25「選(1)，socket延後開」，事前宣告（冷庫 `docs/architecture/target/v2/net-connect-target-declaration.zh-Hant.md`）；**最終文字在合併前核准**〕不在 `NetProductOptions`：client World 的 Resource `NetConnectTarget{server, userId, token}`（`server` 是 UDP 的位址或產品給的 Link 上的 Endpoint），由產品的準備函式或替換的 `ReplaceRequest::extra` 放入。net 在 World 的第一幀（`ReceiveNet` 最前面）讀一次：沒有（或位址種類和傳輸不合：計一次 link failure）就關掉還活著的連線、不連；和還活著的連線同一個目標就沿用（新 World 照 R2 送 resync）；不同的目標就關掉舊的（Disconnect 當場送出）、開新的；斷掉的連線丟掉、開新的。系譜：Unity 的單人 `CreateLocalWorld`／多人 `CreateClientWorld`（`ClientServerBootstrap.cs:98`、`:339`）；lightyear、Godot 在執行中給位址。
  - 角色、`SessionSettings`、`admission`；`clock`（沒給就讀 `core/time` 的單調時鐘）；`seed`（伺服器的挑戰 secret 與連線識別的種子，沒給就用 `std::random_device`）。〔`v8-arch-gyo2-net-connect-target`，使用者 2026-11-25「選(1)，socket延後開」，事前宣告（冷庫 `docs/architecture/target/v2/net-connect-target-declaration.zh-Hant.md`）〕使用者 id、token 不在這裡，在 client World 的 `NetConnectTarget`。
  - 沒有 `NetProductOptions`：什麼都不建、不開 socket（G-1）。
- **World 的角色**：`WorldDescription::options` 的 `NetWorldOptions{role, idRange, join}`（`join` 修訂 2，第 8 節的加入閘；伺服器 World 不看）。沒有就**什麼都不登記**（G-1）。有角色時登記：
  - ECS 元件 `Peer`（連線識別、使用者 id、丟棄計數）、Resource `NetWorldLink`、`NetConnectTarget`（產品放入，`v8-arch-gyo2-net-connect-target`）、訊息 `PeerConnected`、`PeerReady`（修訂 2）、`PeerDisconnected`；
  - 收件 System `ReceiveNet` 在 `Main`／`First`、送件 System `SendNet` 在 `Main`／`Last`（套用點）；
  - 有權威策略的 World：兩個 System 經 `authority.OneEndOnly` 標記；沒有權威策略的（K1）不碰權威 Module（否則 AU-E2）。
  - `Check`：有角色但 Product 沒有 `NetProductOptions` 是 `NT-E1`；角色和 Product 的不同是 `NT-E2`；一個 Product 第二個有角色的 World 是 `NT-E3`。
- **System 怎麼拿到傳輸物件**：準備函式在 World 放 `NetWorldLink`（指向 `NetService`，O-15）。伺服器 World 的準備函式也從 `NetService::BeginServerWorld()` 拿自己的世代（第 8 節）。修訂 2 起不把 World 的事實交給 `NetService`（拿掉 `SetFacts`）：World facts 由 World 自己在送 resync（Client）與讀 resync（伺服器）時算（`WorldFactsOf`）：登記的雜湊、步長讀 `FixedTime`、範圍讀 `RangeAllotter`（`NetWorldOptions::idRange` 給了就用它）、指紋用 `Authority::ConsistencyFingerprintOf`（有權威策略時）。連線層只帶連線的事實（`NetService::ConnectionFacts()`）：伺服器的 `ServerHost` 在第一個換上的伺服器 World 的 `ReceiveNet` 建（`StartServer`），Client 照 `SetTarget`。
- **每一幀**：`ReceiveNet` 讀時鐘、`Pump`（收每個等著的 datagram、算存活），把連線層的事件寫進 World：連上 → spawn 一個 `Peer` 實體、發 `PeerConnected{peer, userId}`；斷了 → despawn、發 `PeerDisconnected{peer, userId, reason, detail}`（Client 的握手失敗沒有 Peer 實體，`peer` 是 0）。`SendNet` `Flush`（送）、把每條連線的丟棄計數寫回 `Peer`。tick 讀時間 Module 的 `Tick`，寫進標頭。
- **時間**：時鐘只在 IO 層（存活、RTT），不寫進判定資料（D-9）。
- **不是判定資料**：`Peer`、`NetWorldLink` 不進權威登記、不進 digest；它們的雜湊函式什麼都不雜湊（連線識別是隨機的，不是兩次執行要一致的 World 狀態）。
- **Link 的錯誤**（E2）：`NetService` 記下並計數（`LinkFailures`、`LastLinkFailure`），World 照跑；收件時只有 `DatagramTooLarge`（那一個丟掉）繼續收，其他錯誤停掉這一幀的收件（審查小事 3）；`ReceiveNet` 每幀看到新的失敗就發 World 的訊息 `NetLinkFailed{failures, code, message}`（形狀照 `TimeDiscarded`），產品看得到。交給 runner 的部分在合併前核准時交使用者。
- **第 2 步加的登記**（有角色時）：
  - 兩端：Resource `NetWorldRole`（執行條件讀它）、ECS 元件 `PeerLedger`（Peer 實體上的帳本）、訊息 `NetLinkFailed`。
  - 伺服器：Resource `NetOutbox`、System `ReplicateOut`（`Main`／`Last`，在 `SendNet` 之前，`ExclusiveWorld`）、每種伺服器訊息一個 `CollectServerMessages:<名字>`（`Main`／`PostUpdate`）。
  - 3a：兩端 ECS 元件 `PeerControls`、每種輸入的 `PeerInput:<名字>` 與入口 `ApplyInput:<名字>`；伺服器 `ReceiveInputs`（`ExclusiveWorld`），Client `SendInputs`（`ExclusiveWorld`），有權威策略時都標 `OneEndOnly`。
  - Client：Resource `NetReplicaState`、訊息 `ServerWorldReplaced`、`ServerWorldRefused`、`JoinServerWorld`（修訂 2）、System `ApplyReplication`（`Main`／`First`，在 `ReceiveNet` 之後，`ExclusiveWorld`）、`NotifyReplica`（`Main`／`PreUpdate`）、`TakeJoin` 與 `SendJoin`（`Main`／`Last`，`SendJoin` 在 `TakeJoin` 之後、`SendNet` 之前）、每種伺服器訊息一個 `DeliverServerMessages:<名字>`（`Main`／`PreUpdate`）。
  - 有權威策略的 World：`ReplicateOut`、`ApplyReplication`、`DeliverServerMessages:*` 也標 `authority.OneEndOnly`（它們用 `ExclusiveWorld` 或寫遊戲的訊息，只在一端）。
  - 傳輸的通道由網路 Module 定（`NetModule::Configure`；`v8-arch-gyo2-net-channels`，通道宣告（冷庫 `docs/architecture/target/v2/net-channels-declaration.zh-Hant.md`）第 4.1、4.3 節；實作，最終文字在合併前核准定稿）：同步自己的四條在前面，每條只用一個方向；之後是產品的通道表 `NetProductOptions::channels`，照順序。產品給的 `session.transport.channels` 被覆蓋（它是 net 的）。

    | 編號 | 常數 | 方向 | 種類 | 優先度 | 放的 |
    |---|---|---|---|---|---|
    | 0 | `kStructureChannel` | 伺服器 → Client | Ordered Reliable | 1 | 結構更新、`ServerWorld`（修訂 2） |
    | 1 | `kValuesChannel` | 伺服器 → Client | Unreliable | 0 | 值（含差分的操作與整份） |
    | 2 | `kConfirmChannel` | Client → 伺服器（`ResyncRefused` 反方向，修訂 2） | Ordered Reliable | 1 | 確認、resync、`DiffReset`；伺服器 → Client 只有 `ResyncRefused` |
    | 3 | `kInputsChannel` | Client → 伺服器 | Unreliable | 0 | 輸入 |
    | 4～ | `kFirstProductChannel` 起 | 產品定 | 產品定 | 產品定 | 產品的伺服器訊息、Client 訊息 |

    對應 bevy_replicon 的 `ServerChannel::{Updates, Mutations}`、`ClientChannel::MutationAcks`（`src/shared/backend/channels.rs:38-49`），多一條輸入。值只有一條、確認類只有一條的理由是 NT-12 (5)、(6)。
  - **產品的通道表**：`NetChannel{name, kind, direction, priority, resendFactor, resendMinDelay}`；`ChannelDirection` 是 `ServerToClient`、`ClientToServer`、`Both`（兩個方向是不同的序號流）。名字空的、重名、`resendFactor` 不是有限的非負數、連同 net 的四條超過 `kMaxChannels`（255）條 → `NT-E8`，不建 `NetService`，Product 建不起來（同 `NT-E4`）。`NetService::ChannelIndex(name)` 給產品通道的傳輸編號。
  - 同步的四條在用的方向上只收上表的訊息，別的種類計 `Malformed`。對方送到自己只送不收的通道（net 的兩條、只有反方向的產品通道）的，照樣讀出、計 `Malformed`（伺服器在 `ReceiveClientMessages`、Client 在 `ApplyReplication`），不會堆滿那條通道。
  - 通道常數、`SyncChannelSettings()`（net 自己四條的種類與優先度 `kSyncReliablePriority`、`kSyncUnreliablePriority`）在 `NetService.hpp`。
  - Client 訊息（`v8-arch-gyo2-save-loadout` 第 1 步，第 8 節）：伺服器 Resource `NetInbox`、System `ReceiveClientMessages`（`Main`／`First`，在 `ReceiveNet` 之後，`ExclusiveWorld`），每種 Client 訊息一個 `DeliverClientMessages:<名字>`（`Main`／`PreUpdate`）；Client 每種一個 `CollectClientMessages:<名字>`（`Main`／`PostUpdate`）；兩端每種登記訊息 `FromPeer:<名字>`（`FromPeer<M>`）。有權威策略時都標 `authority.OneEndOnly`。
  - Client 角色的 World 選了回滾策略是 K3（第 13 節）。第 4 步之前的 `NT-E5`（「第 4 步才有」）已拿掉。K3 上會回滾、上 wire 的值不是 Resource 本身的複製 Resource 是 `NT-E6`（第 13 節；PR-2 設計審查 B2）。

## 8. 複製（宣告 D-4、D-5、D-13、C-MS1）

**登記**（兩端照同樣的順序寫；作者自己登記元件與訊息型別）：

```cpp
Net::NetEntry net(setup);
net.Replicate<Position>("Position", PositionCodec());      // 元件；編碼函式逐欄寫
net.ServerMessage<DoorOpened>("DoorOpened", "game", DoorOpenedCodec());   // 走產品的通道 "game"（第 7 節）
```

- 元件、伺服器訊息、Resource（第 12 節，Q8 (b)）。
- 編碼（`Codec<T>`：`encode`、`decode`、`version`）：數值與 enum 有預設；其他型別由作者給，**沒有位元組照抄**（padding 不上 wire）。`NetWriter`／`NetReader` 逐欄寫小端序。
- **從欄位生成的 codec**（`FieldCodec.hpp`；E-b）：aggregate（沒有建構子、成員都公開、沒有基底、1～32 個欄位）由 Engine 從欄位生成 codec，每個欄位原樣寫，來回逐位元相同。支援的欄位：固定寬度整數（`std::int8_t`～`std::uint64_t` 本身）、`bool`、`float`、`double`、底層是固定寬度整數的 `enum class`、`std::string`、`std::vector`（不含 `vector<bool>`）、`std::array`、`std::optional`、`Net::Fixed<I, Scale>`、上述的 aggregate。`FieldEncodable<T>` 說它能不能生成；`DefaultCodec<T>` 對能生成的 aggregate 回生成的 codec（`Replicate`、輸入、Resource 的預設都經它），數值與 enum 照舊。生成的 codec 的 `version` 是「簽名＋`kNetVersion`」的 FNV-1a，所以欄位的形狀變了，協議 hash 就變。
- wire id＝登記的順序；協議雜湊＝名字、順序、編碼版本的雜湊（`NetRegistry::Hash`），取代 1b 的空登記雜湊，握手照舊比（兩端登記不同 → `ProtocolMismatch`）。

**送**（伺服器的 `ReplicateOut`，每個 tick、每個 Peer；同一個 tick 不送第二次）：

- **結構更新**：Peer 的帳本記著這個 Client 有哪些實體、每個實體有哪些複製元件（遮罩）。和 World 現在的比：多出來的 → 生成，少了的 → 刪除，遮罩不同 → 加減元件。一則、Ordered Reliable、整則一起套用。結構有變的實體，它的全部複製元件的值併進這一則。沒有變化就不送。連線收下了才改帳本：可靠的送件被拒（佇列滿、太大）時帳本不動、下一個 tick 再做一次，計 `PeerLedger::reliableRejected`（審查 S3）。
- **伺服器訊息**：收集到的（`CollectServerMessages`，用自己的游標讀 World 的 `Message<M>`），在結構更新之後、送在登記時選的產品通道上（`v8-arch-gyo2-net-channels`；通道名必填、沒有預設，不存在或方向不含伺服器 → Client 是 `NT-E7`）；帶它要的結構 tick；可以只送給一個 Peer（`recipient`）。
  - **要的結構**：這一 tick 這個 Peer 的結構更新送出去了 → 這一 tick；被連線拒絕 → 也是這一 tick（被拒的改變留在帳本上，之後的 tick 帶著送；改變自己抵消、沒有東西可送時，帳本的 `structureOwed` 讓下一個 tick 照樣送一則空的結構更新，所以這個 tick 一定會被套用）；這一 tick 沒有結構改變 → 上一次送出的結構 tick。
  - **連線範圍的**（`AddConnectionMessage<M>(NetProductOptions&, 名字, 通道, codec, recipient)`，修訂 2 的 2.3；取代 `Independent<M>()`）：屬於連線、不屬於伺服器 World 的訊息。**只在 Product 的連線層登記一次**（`NetProductOptions::connectionMessages`），World 不登記：`NetModule::Build` 在每個有網路角色的 World 裝上 `Message<M>`、`FromServerWorld<M>` 與送（伺服器，`SendConnectionMessages<M>`，`PostUpdate`）或交出（Client，`DeliverConnectionMessages<M>`，`PreUpdate`）的 System，作者不登記這兩個訊息。寫它的那一幀就直接送給它的連線（不經 `NetOutbox`、不看 Peer ready 沒有）；wire 是 `ConnectionMessage`（種類 11，在它登記的通道上：`Head(11, 寫它的 World 的世代, 0)`、wire u16＝它在 Product 的表裡照名字排序的序號（名字是身分，登記的先後不算；同一個名字登記兩次：NT-E8）、長度 u32、bytes），收方用連線層那一份表解讀，所以伺服器換到登記不同的 World、或 Client World 被拒時照樣交出（使用者 2026-12-18 定 A′）。通道不是產品的、或不送伺服器的方向：NT-E7，Product 不建。Client 不等結構、不看綁定，在當時跑的 Client World 交出 `FromServerWorld<M>{generation, message}`。最新的由作者保留（例：CarryOver 的 Resource）。進傳輸的雜湊（`conn:`），握手時比。和要等結構的訊息放在同一條通道時，它會越過同一條通道上更早、還在等的訊息；要保持順序就給它自己的通道。連線沒收下的（佇列滿、太大）不重送，計在那條連線的 `NetSessionRecord::connectionMessagesRejected`；沒換上的 World 寫的不送，計 `NetService::ConnectionMessagesBeforeSwap()`（Product 一份：那時這個 World 還沒有 Peer，分不到連線）。
- **要的結構 tick 的寫法**：wire 上是「結構 tick＋1」，0＝還沒有結構更新；tick 0 的結構和其他 tick 一樣（審查 S1）。
- **值**：帳本裡每個實體記著 Client 上次確認的快照的 World 戳記；元件的變更戳記（Kernel 的 `ReadColumn`）比它新的，送最新的值。Unreliable，分成數則，每則帶 tick、「這個 tick 共幾則」、要的結構 tick；一個實體的資料不拆開（一則約 1100 bytes，放得進一個不分片的封包）。沒有變化也送一則空的（C-RP4）。
- **一個 tick 編碼一次**（3c）：快照（實體依 id 排序、每個元件一格的變更戳記）每 tick 取一次；一個值第一次有 Peer 要送時編碼，同一個 tick 的其他 Peer 用同樣的位元組（`ReplicateOut` 執行中 World 不變，wire 上的位元組和各自編碼相同）。費用與量法見 dev_log 2026-11-23 step3c（判定 G-12）。
- **確認**（應用層）：Client 處理完一則值訊息才回確認（Ordered Reliable）；伺服器收到才把那則帶的實體的戳記前推。封包層的 ack 不前推帳本。帳本只決定送什麼，不是遊戲狀態的副本。

**收**（Client 的 `ApplyReplication`，K1、K2）：

- 結構更新照順序整則套用：生成用 `SpawnWithId`（同號，D-4），加元件用 `Insert`，改值用 `Modify`（會打上變更戳記，遊戲的 `Changed<T>` 讀得到），刪除用 `Despawn`。
- 值等它要的結構 tick 套用後才寫；比已經寫過的（同一個實體、同一個元件）舊的不寫（新的蓋舊的）。
- **值相同就不寫**（3a，CCR-8）：寫之前用那個型別的編碼函式把現值編碼，和收到的位元組比，相同就不 `Modify`、不打變更戳記（`NetReplicaState::unchangedNotWritten` 計數）。值訊息送的是「自上次確認以來的最新值」，確認還沒到時會重送同一個值；不比就寫的話，遊戲的 `Changed<T>` 分不出伺服器真的換了值。比位元組，所以 `T` 不必有 `==`。
- 伺服器訊息等它要的結構 tick 套用後，由 `DeliverServerMessages` 寫進 World 的 `Message<M>`；不算進確認點。`ApplyReplication` 先讀 `kStructureChannel`，再讀每條方向含伺服器 → Client 的產品通道（只收伺服器訊息；wire id 登記的通道不是它到的那條 → `Malformed`），放進 `heldMessages`，最後把結構已套用的照到達順序放行（`v8-arch-gyo2-net-channels`）。
  - **交出的時間**：訊息交出時它要的結構一定已套用，但之後的結構也可能已套用（指到的實體可能已經 despawn）。拆通道後兩者的間隔沒有上限（replicon 同）；遊戲處理訊息時要能處理指到的實體已經不在。
  - 不可靠與序列的產品通道：伺服器訊息丟了就沒有；到了照樣等結構。可靠無序與不可靠：訊息之間不保證先後。
- **D-7 的兩個條件**（K1 也記，不寫回滾的入口）：第 C 個 tick 的值訊息全部處理過（每則都要等它要的結構套用）。`NetReplicaState::latestConfirmed` 是最新的這種 C，`maxAppliedTick` 是寫進 World 的最新的值或結構的 tick。
- 丟棄有理由、有計數（`ReplicaDrop`）：舊世代、較新世代（`NewerGeneration`）、舊 epoch、讀不了、`SpawnWithId` 被拒、找不到對象（實體或元件已不在；結構更新也算，審查 S4）、比寫過的舊。
- 伺服器收到 Client 的東西也一樣（審查 S4、小事 2）：確認、resync、輸入訊息讀不了或種類不對是 `Malformed`，確認與輸入的世代不是現在的是 `StaleGeneration`，確認的 epoch 不對是 `StaleEpoch`，計在那個 Peer 的 `PeerLedger::drops`。

**World 世代與 resync**（`v8-arch-gyo2-world-generation-gate` 修訂 2：World 轉換協議，[宣告修訂 2](world-generation-gate-declaration-r2.zh-Hant.md)；bevy_replicon 的 `AuthorizedClient` 與 `ServerTriggerExt`、Unity 的 `NetworkStreamInGame` 與 `AutomaticStateReplication`）：

判準：活過 World 替換的放在連線層（`NetService`、`ServerHost`、`ClientSession`），描述一個 World 的放在那個 World（`NetWorldLink`、`NetReplicaState`、`PeerLedger`）。

- **換上之前不碰連線層**（2.1a）：Orchestration 在每個 World 寫 Resource `WorldSwap{swappedIn}`（建 World 時 `false`，啟動與替換換上時 `true`，O-8）。`ReceiveNet` 每幀把它抄進 `NetWorldLink::swappedIn`；碰連線層的 System 在沒換上時直接返回。新 World 在準備與 `beforeSwap`（替換時在新 World 上跑）期間不 `Pump`、不取事件、不建 Peer、不公告、不送；替換失敗時那個 World 從沒換上，舊 World 照常（T7、BS）。
- **每個伺服器 World 自己的世代**（2.1b）：伺服器 World 在準備時從 `NetService::BeginServerWorld()` 拿到世代（每次加一），存在 `NetWorldLink::generation`；它寫標頭、送、比都用這個。換上後第一次 `ReceiveNet` 公告（`NetService::AnnounceServerWorld`），之後 `NetService::Generation()` 回它。換上之前就建好的新 World 不改舊 World 的戳（T7）。
- **公告**（`ServerWorld`，種類 9，`kStructureChannel`）：伺服器 World 為每條連線建 Peer 時（新連線，或換上後替既有連線重建，帳本從空開始）送一則 `ServerWorld{generation}`，在同一條有序通道上排在前一個 World 送的之後。連線沒收下時（佇列滿），之後每幀再送，到收下為止（`NetWorldLink::untold`，T13）。Client 的連線記下知道的最新世代（`ClientSession::Announce`；同一個或較舊的不推進，T3）。封包標頭的世代只是診斷，不推進任何狀態。
- **通知**：連線的第一則 `ServerWorld` 不是替換。之後的只對**已綁定**、而且世代比綁定的新的 Client World 發 `ServerWorldReplaced{generation}`（同一個世代一次、只增；一幀內換了幾次就照順序各發一次，T3）。手動加入的 World 綁定的世代比連線已知的舊時，綁定那一幀補發一次。未綁定的 World 不通知（由加入閘處理）。
- **加入閘**（2.5；`NetWorldOptions::join`）：`NetJoin::Automatic`（預設）：Client World 一知道伺服器 World 就送 resync 要它，未綁定時知道更新的再要。`NetJoin::Manual`：作者寫 `JoinServerWorld{generation}` 才要（`TakeJoin`，`Main`／`Last`）；resync 在寫下的**同一幀**送出（`SendJoin`，`Last`，在 `TakeJoin` 之後、`SendNet` 之前；送不出時下一幀 `ApplyReplication` 再要）。和自動加入一樣，收到 W1 的那一幀就要得到（使用者 2026-12-18 B′′；Unity 在遊戲加上 `NetworkStreamInGame` 後同一幀送，bevy_replicon 作者的 System 排在送出之前）。
- **resync**（種類 4，`kConfirmChannel`）：帶要的世代、Client World 的 epoch、這個 Client World 的 World facts（`WorldFacts`：登記的雜湊、步長、配發器範圍、指紋）。伺服器的連線記下最後一次的要求（世代、epoch，`ServerHost::AskedGenerationOf`、`EpochOf`）。伺服器在 `ReplicateOut`（`Main`／`Last`）讀它。
  - 要的是本 World 的世代：用本 World 的 World facts 比（`CompareWorldFacts`，第 6 節的順序）。一致 → 清帳本、記 epoch，那個 Peer ready；下一幀的 `ReceiveNet` 發 `PeerReady{peer, userId, epoch}`（每個（伺服器 World × Client World epoch）一次，2.4）。
  - 不一致 → 回 `ResyncRefused{generation, epoch, reason, detail}`（種類 10，`kConfirmChannel`；reason 是 `ProtocolMismatch`（登記的雜湊）、`StepLengthMismatch`、`IdRangeOverlap`、`FingerprintMismatch`），那個 Peer 不 ready，計 `NetSessionRecord::resyncsRefused`，**連線保留**（Q9）。Client World 讀到世代與 epoch 都是自己最後一次要求的拒絕，發 `ServerWorldRefused{generation, reason, detail}`、不綁定；作者換 Client World 再要（`object_fps_pvp` 當成連線結束、回大廳）。連線沒收下拒絕時（佇列滿），下次讀之前再送，到收下或這個 Client 之後的 resync 取代它為止（`PeerLedger::refusalUnsent`，F7）。別的 epoch 的拒絕計 `StaleEpoch`，已綁定或別的世代的計 `StaleGeneration`。
  - 要的是較舊的世代：只記在連線上，不比、不計數（那是連線最新的要求；本 World 不送給它）。
  - 要的是還沒換上的世代（沒有伺服器 World 公告過它）：丟掉、計 `StaleGeneration`，連線記成沒有要任何 World；那個世代換上時不會不比 facts 就 ready（F6）。
- **綁定**：Client World 綁定它最後一次 resync 要的世代（`NetReplicaState::generation`）：收到那個世代、帶本 World epoch 的訊息時綁定。之後比它舊的計 `StaleGeneration`、比它新的計 `NewerGeneration`、別的 epoch 的計 `StaleEpoch`，都不寫進它。留著的 Client World 不再收新世代；要跟上就換 Client World（Q5：Engine 只保證契約，範例在 `object_fps_pvp`）。
- **伺服器只送給 ready 的 Peer**：沒 ready 時不送結構、值、Resource。這個 World 給它的伺服器訊息不送、不留，計 `PeerLedger::serverMessagesWithheld`（Q3＝A：作者在 `PeerReady` 補送）。連線範圍的訊息不看這個。
  - **ready 看寫入時**（`v8-arch-gyo2-net-withhold-at-write`，2026-12-19 修正）：`CollectServerMessage` 寫入時記下當時 ready 的（連線、epoch）；`ReplicateOut` 取出時，連線在其中、現在仍 ready、epoch 相同才送。所以寫入時沒 ready 的 Peer，之後 ready 了也不送：讀到 resync 的那一幀寫的也一樣（`PostUpdate` 早於 `ReplicateOut`），`PeerReady` 那一幀起寫的才送。寫入時 ready、取出前 client World 換掉（epoch 變）或被拒的也不送（新的 client World 由它自己的 `PeerReady` 補送）。修正前是在取出時才判 ready，就緒前留在 outbox 的訊息會在就緒後送出，作者在 `PeerReady` 補送時會重複收到。
  - 「寫入時」指 `CollectServerMessages`（`PostUpdate`）收進 outbox 的時候。`PostUpdate` 之後才寫的（例：`Last`）下一幀才收，算下一幀寫的。
  - `serverMessagesWithheld` 在取出時計：每則、每個符合 `recipient` 但不送的 Peer 加一（含寫入後才連上的 Peer）。帳本隨 World 結束，所以「寫入時沒 ready、沒有步就換了 World」的那幾則不留下任何計數（也不算 `serverMessagesLost`）。
  - 對照：bevy_replicon 在 client 連上時把它排除在既有緩衝之外（`message_buffer.rs` `exclude_client`），授權在送出時判；lightyear 在寫入時就解析目標。GYO 在寫入時判 ready，比 replicon 嚴格，理由是作者在 `PeerReady` 補送（[小宣告](net-withhold-at-write-declaration.zh-Hant.md)第 3 節）。
- **上行**：輸入、Client 訊息、確認、`DiffReset` 帶綁定的世代與 epoch。未綁定的 World 除了 resync 什麼都不送：Client 訊息留在 `NetReplicaState::waitingClientMessages`，綁定那一幀照寫的順序送出；輸入不送（伺服器照 G-6 計那些 tick 沒有輸入）。伺服器照世代與 epoch 判（`ReceiveClientMessages`、確認、`ReceiveInputs` 都比 epoch；2.8）。
- **對時**：`SyncClock` 只用綁定世代的標頭戳；綁定前不估（2.8）。
- **World 結束時的計數**（2.6；連線層的 `NetSessionRecord`，`NetService::Session(connectionId)`）：伺服器 World 為一條連線寫了、到下一個 World 公告時還沒送出的伺服器訊息計 `serverMessagesLost`（只計寫入時那條連線的 Peer 已 ready 的；寫入時沒 ready 的本來就不給它，`v8-arch-gyo2-net-withhold-at-write`）；Client World 換掉時還留著的 Client 訊息計 `clientMessagesLost`；Client 的連線結束時留著的計 `NetReplicaState::clientMessagesUnsent`。帳本隨 World 結束，這些計數要活過 World，所以放在連線層。
- **epoch**：`NetService` 數到的第幾個 Client World 減一，每個 Client World 遞增，Client 永不從訊息拿（審查 B1、窄複查 R2）。epoch 跟連線走：伺服器的連線記著最後一次 resync 帶的 epoch（還沒 resync 的連線是 0），伺服器換 World 時新帳本從它開始。修訂 2 起握手的請求不帶 epoch（使用者 2026-12-18 A，推翻窄複查 R2 的「請求帶 epoch」）：resync 之前兩個方向都不送 World 的東西——伺服器送出要 `AskedGenerationOf` 是本世代（只有 resync 設，同時覆寫帳本的 epoch），Client 送輸入與訊息要已綁定（伺服器處理 resync 後才送）；後建的伺服器 World 由 `EpochOf` 取 resync 存回的值，只有從沒 resync 的連線拿到 0，而它兩方向都被閘門擋（HANDOFF `-1218-527-request-epoch-verified`）。

**只在一端跑的邏輯**（D-13）：`OnServer()`、`OnClient()` 是讀 `NetWorldRole` 的執行條件。兩端登記同一個 System 加條件，一致性指紋相同，另一端不跑。只能用在有角色的 World。

**範圍的限界**：

- 每個 tick 送一次：一幀跑了好幾個 tick 時只送最後一個；沒有固定步、tick 不動的 World 不複製。
  - tick 不動的期間（沒有固定步、伺服器長時間暫停），作者發的伺服器訊息留在 `NetOutbox` 裡、只進不出，恢復時一次送出，可能超過可靠佇列而被拒（有計數）。上限等有點名的情境再定（PR-1 窄複查之後的確認，小事 1）。
- 「複製的實體」＝至少有一個複製元件的實體。全部複製元件都拿掉的實體，在 Client 上被刪掉。Peer 實體不複製。
- 最多 64 種複製元件（遮罩是 64 位元）。
- tick 在 wire 上截成 u32，各處直接比大小、不處理回繞：64 Hz 約 2.1 年回繞一次，一個 World 連續跑這麼久不在範圍內（審查小事 7）。
- 超過 `maxMessageBytes`（16 MiB）的結構更新每個 tick 被拒、只計 `reliableRejected`，不拆分、不斷線（審查 S3）。點名的規模（約 400 個實體）是幾十 KB；超過時見 RC-NT8。
- 關係（`ChildOf` 與作者的關係）的複製見第 15 節（K8 的待辦由 `v8-arch-gyo2-net-relationship` 接手，2026-11-30）。

### Client 訊息（`v8-arch-gyo2-save-loadout` 第 1 步）

〔[存檔批宣告](save-loadout-declaration.zh-Hant.md)第 5.2 節、決策點 A1（`v8-arch-gyo2-save-loadout-a`）；實作與審查後的偏離在宣告第 16 節；**實作，最終文字在合併前核准定稿**〕伺服器訊息的反方向：遊戲登記一種 World 訊息 `M`，Client 寫的每一則可靠、照順序送到伺服器，伺服器收到的是帶著「從哪條連線來」的 `FromPeer<M>`。net 只收送，不知道內容。產品的第一個用處是存檔批的上繳（`HandInCarried`）與主動離開（`LeaveMatch`）。

```cpp
net.ClientMessage<HandInCarried>("HandInCarried", "object_fps_pvp.MatchFlow", HandInCarriedCodec());   // 兩端照同樣的順序寫
// 伺服器的 System 讀 Kernel::MessageReader<Net::FromPeer<HandInCarried>>：
//   FromPeer<M>{peer（那條連線的 Peer 實體）, userId（那個 Peer 的 userId，P12：產品自己對到 Player）, message}
```

- **登記**（`NetEntry::ClientMessage<M>`，`Replication.hpp:1090-1116`）：`M` 由作者在兩端登記成 Message（照 `ServerMessage`）；`FromPeer<M>` 由 `NetEntry` 在兩端登記（名字 `FromPeer:<名字>`，兩端的登記相同）。Client 訊息有自己的 wire id（`NetRegistry::clientMessages` 的順序，和伺服器訊息分開）。
- **協議雜湊**：名字、順序、codec 版本以 `cm:` 前綴進 `NetRegistry::Hash`（`Replication.cpp:40-42`），和伺服器訊息的 `m:` 分開：同名的伺服器訊息與 Client 訊息算出不同的雜湊；沒有 Client 訊息的登記，雜湊和以前相同。兩端登記不同 → `ProtocolMismatch`。
- **通道**：登記時選的產品通道（`v8-arch-gyo2-net-channels`；不存在或方向不含 Client → 伺服器是 `NT-E7`）。和 net 自己的確認、resync 不共用佇列（存檔批宣告第 16 節 S1 的分開，由通道表一般化）。協議雜湊帶通道名（`:ch=<名字>`）。一則可靠訊息裝一則 Client 訊息：種類 `ClientMessage = 7`（`Replication.cpp:72`）、伺服器 World 世代、Client 的 epoch、wire id，之後到結尾都是 `M` 的位元組（沒有長度欄）。大於一個 datagram 的照可靠通道的分片送，上限是 `maxMessageBytes`。
- **Client 送**：`CollectClientMessages:<名字>`（`Main`／`PostUpdate`）用自己的游標讀 World 的 `Message<M>`，逐則編碼交給連線（`SendClientMessage`）；datagram 在這一幀的 `SendNet` 送出。帶綁定的世代與這個 World 的 epoch；還沒綁定時留在 `waitingClientMessages`、綁定後送（上面「上行的世代」）。計數在 `NetReplicaState`：`clientMessagesSent`（交給連線）、`clientMessagesUnsent`（寫的時候沒有連線或還沒有 Peer：丟掉）、`clientMessagesRejected`（連線拒收：佇列滿、太大）。**不重送**：沒送出去的就沒了，要送到由產品重送（存檔批的上繳就是重送到收據為止）。
- **伺服器收**：`ReceiveClientMessages`（`Main`／`First`，在 `ReceiveNet` 之後，`ExclusiveWorld`；`Replication.cpp:1988-2053`）每個 Peer 讀方向含 Client → 伺服器的產品通道（4 起），照 wire id 分桶放進 `NetInbox`；同一幀的 `DeliverClientMessages:<名字>`（`Main`／`PreUpdate`）整桶取出、用 `M` 的 codec 解開，寫進 `Message<FromPeer<M>>`（`NetInbox::delivered` 計數）。丟掉的記在那個 Peer 的 `PeerLedger::drops`：讀不了信封、種類不對、wire id 超出 → `Malformed`；世代不是現在的 → `StaleGeneration`；epoch 不是那條連線的 → `StaleEpoch`（修訂 2 拿掉 `NetInbox::early`：Client World 綁定後才送 Client 訊息，伺服器那時已讀到它的 resync）；wire id 登記的通道不是它到的那條 → `Malformed`；codec 解不開或有剩下的位元組 → 記在 `NetInbox::undecoded`，下一次 `ReceiveClientMessages` 併進那個 Peer 的 `Malformed`。讀到的筆數是 `PeerLedger::clientMessagesReceived`。
- **順序**：同一條連線上的 Client 訊息照寫的順序到；不同型別各自進自己的 `FromPeer<M>`，各自照順序（`[nc-two-types]`）。和輸入（Unreliable）、和伺服器訊息之間不保證先後（Unity `IRpcCommand.cs:75-79` 同樣聲明）。
- **不是輸入**：不綁 tick、不預測、不回滾、不進 digest（`NetInbox` 的雜湊是空的）。要綁 tick 或要 Client 預測結果的走輸入（第 9 節；RC-NT14）。請求的編號與冪等是產品的，放在 `M` 裡；net 只保證傳輸層不重複（NT-3）。
- **換 World**：Client 訊息綁伺服器 World 的世代；伺服器換 World 時，舊世代的訊息被丟掉並計數，Client 也不會再收到 `PeerConnected`，所以產品不能只在連線建立時送一次（存檔批的上繳每條連線、每次比對通過都送）。
- 守衛：`ClientMessageTests.cpp` 的 `[nc-arrives]`、`[nc-two-clients]`、`[nc-two-types]`、`[nc-large]`、`[nc-unsent]`、`[nc-rejected]`、`[nc-dropped]`、`[nc-hash]`、`[nc-mismatch]`（ctest 未登記，見開頭）；突變 `nc-` 16 件（`net_mutations.json`）。

### 元件內差分（`v8-arch-gyo2-sync-diff`）

一個複製元件裡只改了一小部分時（清單加一筆、清空），送「改了什麼」而不是整份。照 bevy_replicon 的 `Diffable`：作者定義操作，改值經入口記錄，不比新舊值。由來：事前宣告（冷庫 `docs/architecture/target/v2/net-sync-diff-declaration.zh-Hant.md`）修訂 1，使用者 2026-12-12 動工前核准（Q1＝A、Q2＝A）；codec 與 Client 的基準由 E-b 宣告（冷庫 `docs/architecture/target/v2/net-sync-diff-eb-declaration.zh-Hant.md`）取代（使用者 2026-12-13 選 E-b、選 A）。**實作，最終文字在合併前核准定稿。**

```cpp
struct HitLog final {
    std::vector<Hit> hits;
    struct Diff final { enum class Op : std::uint8_t { Add, Clear } op; Hit hit; };
    static bool ApplyDiff(HitLog& log, const Diff& diff);   // false：套不上（值不動）
    static constexpr std::uint16_t kHistoryLength = 64;     // 可選，預設 64
};
net.ReplicateDiff<HitLog>("HitLog");   // 兩端，不收 codec；單機 World：Net::RegisterDiffHistory<HitLog>(registrar, "HitLog")
Net::ApplyDiff(players.GetMut<HitLog>(e), histories.GetMut<Net::DiffHistory<HitLog>>(e), diff);   // 寫入的入口
```

- **codec**（E-b 3.1～3.3b）：`T` 與 `T::Diff` 一律用從欄位生成的 codec（第 8 節上面），`ReplicateDiff` 沒有收 codec 的參數，也沒有可特化的 trait 或 ADL 的自訂點，作者不能換（D-5 只在這條路徑上推翻）。所以 codec 一定無損，Client 的值不會因 codec 捨入。要降精度就把欄位寫成 `Net::Fixed<I, Scale>`（伺服器的值本身就是那個精度，各端存同一個整數；`Scale` 進簽名）。`T::kNetVersion`（可選，預設 1）給簽名看不出的語意變更用（操作的意義、enum 值的意義、單位、同型別欄位對調）；只看最外層的 `T`，巢狀型別與 `T::Diff` 上的 `kNetVersion` 不看（E-b 3.3），它們的語意變了也改 `T` 的。
- **約定**（`Diff.hpp` 的註解，不加守衛）：`ApplyDiff` 只做結構性的修改、只讀 `T` 和操作；不做浮點運算；不依賴實作定義的順序（走訪無序容器、相等鍵的不穩定排序）。違反時 Client 無聲地和伺服器不同，直到下一次整份。
- **作者介面**（`Diff.hpp`）：概念 `Diffable<T>`（`T`、`T::Diff` 都是 `FieldEncodable`，`T` 可複製）；`DiffHistory<T>`（伺服器掛在實體上，`kInSummary = false`，不回滾、不進 digest）；入口 `Net::ApplyDiff`：歷史是空的（單機、Client、還沒補上）就只呼叫 `T::ApplyDiff`；否則先比格子的寫入序號（`Mut<T>::LastWrite()`，Kernel W-11：每一次取得可寫存取都拿新號）和歷史記的（`DiffHistory<T>::lastWrite`），不同就是之前有直接寫，清歷史、索引 +2、這一筆不記；相同且套上了，索引 +1、記這一筆。先比序號再看結果：回 false 時也比。
- **直接寫**：不經入口直接寫是正規的路徑，值照樣對：送出前的驗證（`ReplicateOut` 取快照之後）比格子的寫入序號（`ExclusiveWorld::LastWrite<T>`），不同就清歷史、索引 +1，下一次送整份（計數「直接寫之後」）。序號每次寫都換，所以同一次 System 呼叫裡入口之後的直接寫、同一個同步點拿掉又加回（新格拿新號）都看得到（DI-6；RC-NT15 已修正）。**入口之後經非 const 的 `Mut` 讀（`->`、`*`）也算寫**，會送一次整份；入口之後要讀用 `Mut::Read()`。
- **伺服器選形式**（每個 Peer、每個實體、每個 diff 型 wire）：帳本的游標＝索引 → 這個 wire 不送；游標在歷史的窗內 → 送操作（`[1][to u32][count u16][操作…]`）；其他 → 整份（`[0][index u32][T]`），原因五種：結構、沒有游標、直接寫之後、超窗、Client 要求（各自計數）。結構更新裡 diff 型一律整份，送出成功就設游標。
- **確認**：游標＝`max(游標, 那則的索引)`；沒有游標時只有整份的確認建立游標（`DiffReset` 之後在途的操作被 Client 丟掉，那則照常確認，不能讓它建游標）。
- **Client**：每個（實體, wire）一個基準（`NetReplicaState::diffBases`：索引與 `T` 本身，存在 `std::any`；E-b 3.4）。整份：索引比基準新才換，解碼不成 `T` 就計 `Malformed`、送 `DiffReset`；操作：在基準的 `T` 上就地套「基準之後的那幾筆」，整段套完才編碼一次、寫一次 World。操作不經過 `T` 的 codec。結構的整份一律覆蓋基準；實體結束、藏起、元件拿掉時清基準；新世代清全部。基準先更新，再走既有的路（`written` 比較、K3 inbox、等待、套用）。
- **一則讀不完就不確認**：值的 part 先整則讀一遍（長度、wire、diff 的形式），讀不完就計 `Malformed`、不套、不確認（伺服器會再送）。
- **K3**：inbox 收完整的 `T`。比基準舊的整份照收（MC-1）；比基準舊的操作，從確認值歷史（`diffKept`，存 `T` 的複本，修剪到回滾深度，留最新的一份）找起點重建那一 tick 的值（`diffHistoryRebuilt`）。
- **斷層**：操作的起點比基準新（照設計不會出現，`diffGaps`）或套不上（含 `ApplyDiff` 對未知的操作回 false：生成的 codec 讀得進任何 enum 值，範圍由 `ApplyDiff` 判） → Client 丟掉基準、送 `DiffReset`（`Kind = 8`，可靠）；伺服器拿掉游標、記「Client 要求」（`askedWhole`）；在 Client 確認帶整份的那一則之前，這個 wire 每 tick 都是候選、送整份（原因「Client 要求」），不看實體的確認點，實體的其他元件不跟著重送（DI-7）。實體的確認點不動：`DiffReset` 之前送出的 part 的確認可能在它之後才到（RC-NT27 已修正）。
- **協議 hash**：diff 型那一段寫 `c:name:gen=<T 的簽名>:v=<kNetVersion>:diff=<T::Diff 的簽名>;`（簽名例：`HitLog` 是 `{vec<{u64,u64,u8}>}`），取代 codec 的版本；沒有 diff 型元件的登記，hash 不變（測試釘住）。一端整份、一端 diff → `ProtocolMismatch`。網路協議版本不變。
- **不變式**（宣告 4.9）：DI-1 Client 基準的 `T`＝伺服器在那個索引時的 `T`（測試比兩者經生成的 codec 編出的 bytes）；K3 inbox 的每個 `(tick, 值)`＝伺服器那 tick 的 `T`。DI-2 `T` 只因入口或直接寫而變。DI-3 索引只往前、一個索引對一個值。DI-4 游標不超過 Client 的基準（`diffGaps == 0`）；萬一出現，`DiffReset` 修好：整份被確認之前一直送，沒有遺失時一次來回（DI-7）。DI-5 一則裡同一個（實體, wire）只有一段，套完才寫一次。DI-6（`v8-arch-gyo2-diff-write-detection`）伺服器只對「自入口最後一次記錄以來沒有被寫過」的 `T` 送操作：入口記下寫完時的寫入序號，送出前的驗證比格現在的寫入序號，不同就送整份並計「直接寫之後」。「寫」照 Kernel W-11：取得可寫存取、覆蓋、新格都算。範圍是 Kernel 的寫入契約：跨 System 呼叫保留參考、之後經它寫，不在契約內。DI-7（`v8-arch-gyo2-diff-reset-whole`）Client 要求整份的（實體, wire），在伺服器收到帶它整份的那一則的確認之前（或結構帶整份、實體藏起或結束、Resync 換掉帳本之前），每個 tick 都是候選，不看實體的確認點。所以 `DiffReset` 的修復和「它之前送出的 part 的確認何時到」無關，整份遺失也會再送。前提：Client 同一幀先寫確認、再寫 `DiffReset`，走同一條有序通道（NT-12 (6)）；反過來時，同一幀晚到的舊整份的確認會在請求之後被讀到，把 Client 已丟掉的值當成游標、清掉請求（C8b、突變 `sd-reset-before-confirm`）。
- **量**（`DiffReplicationTests.cpp` T15：3 個清單、每 tick 一兩個操作、無損、170 幀）：伺服器送出的 bytes，整份 48,321，Diffable 24,693。
- 第一個使用者：`object_fps_pvp` 的 `HitLog`（一命裡被打的每一次；`JudgeShots` 加一筆、`RespawnPlayers` 清空，都經入口）。
- 守衛：`DiffReplicationTests.cpp`（`net.diff`）、`FieldCodecTests.cpp`（`net.fieldcodec`）；突變 `net_mutations.json` 的 `sd-*`、`fc-*`。

## 9. 輸入與重連（宣告 D-11、C-IN1～3、D-8；3a）

**登記**（兩端一樣）：

```cpp
Net::InputOptions<Move> options;
options.codec = MoveCodec();
options.held = [](Move& m) { m.fire = 0; };   // 沿用上一格時清掉單次觸發的欄位
Net::NetEntry(setup).Input<Move>("Move", options);
```

- `T` 是玩家實體上的元件，兩端相同；作者自己登記它（判定的輸入用 `authority.Component<T>(name, {.input = true})`，回滾策略的 World 由權威代為登記元件的輸入紀錄）。
- 協議雜湊含輸入（名字、編碼版本、冗餘份數）。
- Peer 實體上：`PeerInput<T>`（按 tick 的緩衝、計數）與 `PeerControls{entity}`（控制的實體，由產品寫；網路不認得 Player）。

**入口 System** `ApplyInput:<名字>`（`FixedUpdate`／`First`）：兩端同名、同存取、同掛載，所以一致性指紋相同。第 n 步把每個 Peer 的第 n 格寫進它控制的實體上的 `T`；沒有那一格就沿用上一格（`InputOptions::held` 清掉單次觸發的欄位），計數「缺」（`missing`）。有權威策略的 World 經 `authority.Ingress`（重跑時不跑，回滾寫回紀錄），K1 直接 `AddSystem`。

**Client**：

- 產品把本機的輸入放進自己 Peer 的緩衝：`Net::LocalInput<T>(world)->Set(tick, value, view)`；`tick` 是 Match 的 tick。
- `SendInputs`（`Main`／`Last`，在 `SendNet` 之前）每 tick 送一則：`end_tick`（緩衝最新的一格）＋最後 N 格，Unreliable。N 預設 5（lightyear `crates/inputs/inputs/src/config.rs:16-19、50` 的 `packet_redundancy`）。
- 每格帶**畫面的時間** `ViewTime{tick, overstep}`：玩家按下時畫面看到的 Match tick 與往下一個 tick 的小數，小數一個 byte（lightyear 的 `Overstep`：內部 U0F16，上 wire 是 U0F8，`crates/core/core/src/time.rs:25-33、90-104`；它的註解說一個 byte 的量化誤差約 0.2%）。

**Match**：`ReceiveInputs`（`Main`／`First`，在 `ReceiveNet` 之後）替每個 Peer 備好緩衝（從連上的第一幀起，入口跑的每一步都算進消耗或缺），把輸入訊息填進去：

- 收的窗＝`(已消耗的 tick, 現在的 tick + L]`，L 預設 64（回滾的 `InputHistoryLength::Long`；lightyear 收 ±64）。已消耗的（`late`）、窗外的（`outsideWindow`）丟掉並各自計數。還沒消耗過（產品還沒給 `PeerControls`）時，被現在的 tick 超過、沒人消耗的格修剪掉，計 `expired`（審查小事 1）。
- 讀不了的輸入訊息、別的世代的輸入（Client 填綁定的世代，還沒綁定時不送）丟掉並計在 Peer 的 `PeerLedger::drops`（審查 S4、小事 2）。
- 每個（Peer, tick）只收一次（C-IN1）：重複的計 `duplicates`、不覆蓋。
- **單次觸發**（C-IN3）：作者把觸發放在輸入元件的欄位裡。冗餘的幾格裡任一格帶到，就算那一格（每格只收一次，所以只觸發一次）；那一格始終沒到時沿用上一格，`held` 清掉觸發，不會再觸發一次。系譜：Unity 的 `InputEvent`（掉包也不漏、不重複的單次事件）、lightyear 的 `ActionState` 的 just pressed。
- 件數：收到的格＝收下＋重複＋已消耗＋窗外；收下＝消耗＋過期＋還在前面的（有 `PeerControls` 時過期是 0）；入口跑的步＝消耗＋缺。

**重連**（D-8）：

- Client 斷線後網路發 `PeerDisconnected`，不替產品換 World。產品換一個新的 Client World（`ReplaceWorld`），新 World 的第一幀照它的 `NetConnectTarget` 用同一個使用者 id 重新握手：新連線、新 Peer、Match 重送整份（新 World 也送 resync）。〔`v8-arch-gyo2-net-connect-target`，使用者 2026-11-25「選(1)，socket延後開」，事前宣告（冷庫 `docs/architecture/target/v2/net-connect-target-declaration.zh-Hant.md`）；**最終文字在合併前核准**〕
- 斷掉的 session 還沒送完的 Disconnect 先送，再開新的握手。
- 握手的請求帶 salt：同一個 endpoint 帶更大的 salt 的回應是新的握手，照一般的握手先比事實、問 `admission`，都過了 Match 才結束舊的連線（`ClosedByRemote`）、配新的連線識別；被拒的新握手（過期或不合法的 token、事實不同）只回「拒絕」，舊的連線照舊（Gateway #340 審查 N9，`v8-arch-gyo2-net-order-mutations`；守衛 `net.handshake`，突變 `nt-reconnect-ends-before-check`、`nt-reconnect-old-kept`。系譜：netcode.io 的拒絕都在改連線表之前（lightyear `crates/connection/netcode/src/server.rs:691-782` `process_connection_request`，`conn_cache.add` 在最後）；偏離：netcode.io 對已連線的位址直接拒絕新的請求（`:720-726` `ClientEntityInUse`），不換掉舊連線，這裡照審查 S2 把更大 salt 當重連，驗過後替換）；同一個 salt 是重送的回應，回同一個連線識別；更小的 salt 是舊握手晚到的回應，丟掉並計 `Unexpected`，現有的連線不動（審查 S2 (a)）。Client 只採用帶自己 salt 的接受，別的計 `Unexpected`（S2 (b)）。系譜：netcode.io 的 connect token 帶建立時間、伺服器不接受過期的（時間決定新舊）；這裡只比大小、不設期限。
- 舊連線還在飛的 datagram：新連線連上後是連線識別不符（`ConnectionMismatch`），連上之前是 `UnknownSource`，都計數；已斷的 session 收到的也計 `UnknownSource`。
- **tick 對齊**：3b 的對時（第 10 節）。Client 的入口與送件以對時後的自己的 `Tick` 為鍵（3a 測試裡「讀 Match 的 tick 加提前量」的暫時做法已拿掉）。

## 10. 對時（宣告 D-9、第 18 節 (A)；3b）

Client 的 World（K1 也有）掛 `SyncClock`（`ExclusiveWorld<Writes<Tick, FixedTime, TimeSyncScale>>`，`Main`／`Last`，在 `SendInputs` 之前）；它登記進時間 Module 的 `TickWriters`（`AddTickWriter`），有權威策略時標 `OneEndOnly`。狀態在 Resource `ClockSync`（量到的誤差、倍率、跳的次數）。〔2026-11-25 PvP 第 6 段〕`ClockSync` 也存這一幀的遠端估計 `remoteTick`（Match 現在的 tick，含小數；lightyear 的 `RemoteTimeline::current_estimate()`）、`rttTicks` 與 `jitterTicks`，給產品的內插時間軸用（能拿到的最新狀態約在 `remoteTick − rttTicks / 2`）；同步的行為不變。網路仍不做內插（宣告 Q7）。

- **量測**（牆鐘只在 IO 層）：
  - Match 的 tick 在每個封包的標頭；RTT 由封包確認的樣本推（1a 的 EWMA 1/12），jitter＝RTT 偏差的一半（偏差的 EWMA 1/6、第一個樣本的一半；lightyear `crates/core/sync/src/ping/estimator.rs`）。
  - **Match 現在第幾步**：照 lightyear 的 `RemoteTimeline`（`crates/core/sync/src/timeline/remote.rs:109-221`）。收到較新的封包時算 `raw＝它的 Match tick＋RTT/2÷步長－它到的時間÷步長`，平滑的位移 `offset` 第一次取 raw，之後以 EMA 追（權重隨 jitter 從 0.10（≤1 ms）降到 0.02（≥10 ms））；`remote＝現在÷步長＋offset`。
  - **目標**＝`remote＋（RTT/2＋4×jitter）÷步長＋1＋1＋1`：lightyear 的輸入時間線（`crates/core/sync/src/timeline/input.rs:628-629`）：網路延遲、jitter 邊際（4×jitter＋1 tick）、輸入自己的一個 tick、誤差邊際 1 tick（`SyncConfig` 的預設，`sync.rs:210-220`）。
- **調整**（誤差＝目標－（`Tick`＋餘數÷步長））：
  - 剛連上（握手的 Match tick）或 |誤差| > 10 tick：`JumpFixedSteps(round(誤差))`。
  - |誤差| > 1 tick 連續 3 次同方向：倍率 1.05（落後）或 1/1.05（超前）。
  - |誤差| ≤ 1 tick（死區＝lightyear 的 `error_margin`，也就是目標裡加的那一個 tick）：倍率 1。
  - 倍率寫進 `TimeSyncScale`，`AdvanceTime` 乘上產品的倍率。lightyear 的增益隨誤差加大（`1＋0.05×誤差÷10×2`）；這裡照主會話的卡片用固定的 1.05。
- 跳之後，回滾照既有的規則（確認點早於第一筆記錄就放棄）；K3 見第 13 節。

## 11. ECS 元件與 W-8（3b 修正）

網路登記成 ECS 元件的型別（`Peer`、`PeerLedger`、`PeerControls`、`PeerInput<T>`）要 nothrow 可搬移（Kernel spec W-8）。MSVC 的 `std::map`、`std::deque`、`std::unordered_map` 的搬移建構不是 noexcept（libc++、libstdc++ 是），所以元件裡的容器一律用 `std::vector` 或排序的 `std::vector` 的 `FlatMap`（`FlatMap.hpp`）。每個元件的定義旁有 `static_assert(kStorable<…>)`；macOS 與 Linux 驗不出 MSVC 的這一點，L1 的 windows-x64 是實際的守衛。Resource（`NetReplicaState`、`NetWorldLink`）沒有這個斷言，照舊。

## 12. Resource 的複製（宣告 Q8 (b)；第 2 步的補完）

```cpp
net.ReplicateResource<Score>("Score", {ScoreCodec()});                  // 值＝Resource 本身，預設的 apply
N::NetEntry::ResourceOptions<StateMachine<Weather>, Weather> weather;    // 值是 Weather，不是封閉的 StateMachine
weather.read  = [](const StateMachine<Weather>& m) { return m.Current(); };
weather.apply = &AdoptByRequestSilent<Weather>;                          // 或 AdoptByRequest<Weather>
net.ReplicateResource<StateMachine<Weather>, Weather>("Weather", weather);
```

- **登記**：`ReplicateResource<R, V = R>(名字, {codec, read, apply})`。`R` 是作者在兩端登記的 Resource；`V` 是上 wire 的值。`V` 就是 `R` 時 `read`、`apply` 可以不給。`V` 不是 `R` 時（例：狀態機的值型別封閉、Client 造不出 `StateMachine<S>`）兩個都要給（斷言）。wire id＝登記順序；協議雜湊加 `r:名字:版本`，雜湊的版本字串升到 `/3`（值訊息多了一段，見下）。
- **送**（伺服器的 `ReplicateOut`）：每 tick 讀每個登記的 Resource 的變更戳記（Kernel 的 `ExclusiveWorld::ResourceStamp<R>()`）與值（`read`；`nullopt` 或 Resource 不在就不送），所有 Peer 共用。Peer 的帳本 `PeerLedger::resources` 記每個 Resource 上次確認的 World 戳記（和實體的 `confirmedStamp` 同一個尺度）；戳記比它新、或還沒確認過，就送。
- **wire**：每則值訊息在 tick、結構 tick、第幾則、共幾則之後，先放 `u8` Resource 個數與每個（`u16` wire id、`u32` 長度、值），再放實體。Resource 只放在第 0 則（算進那一則的大小），其他則的個數是 0。
- **確認**：和實體同一條。Client 處理完那一則才回確認；伺服器收到時把那一則帶的 Resource 的確認戳記前推（`PendingPart::resources`）。
- **收**（Client 的 `ApplyReplication`，K1、K2）：和實體的值一樣，等那一則要的結構 tick 套用後才寫；比寫過的 tick 舊就丟（`StaleValue`）。寫用登記的 `apply`：
  - 預設（`V`＝`R`）：用 codec 把現值編碼、和收到的位元組比，相同就不寫（CCR-8，`resourceValuesUnchanged` 計數），不同就 `Modify`，Resource 不在就 `SetResource`。
  - 作者給的 `apply`：`Kernel::SystemResult(Kernel::ExclusiveWorld<>&, const V&)`，回 Err 時 World 照 Kernel 的錯誤停。作者的 `apply` 也先比、相同就不寫（CCR-8）。狀態機的兩個套用函式（`AdoptByRequest`、`AdoptByRequestSilent`，狀態機頁第 2 節）照這個形狀，經要求換值，生效在狀態的套用 System（預設 `PreUpdate` 之後），所以收到與生效在同一幀，比它早跑的 System 看到舊值。
  - K3：登記成可回滾的 Resource（值就是 Resource 本身時）寫回滾的入口 `ResourceValue`，其他照 `apply`（第 13 節）。
- **狀態機與網路不互相依賴**：網路不連狀態機，狀態機只用 Kernel 的型別（狀態機 DI 8 的連結集只有 Kernel 與編排層）；產品在自己的 `build` 把兩者接起來。
- **時間的 Resource 不複製**：它們每幀被寫，`Changed()` 恆為真，戳記每 tick 都新；每端各自走自己的時間（D-9）。作者不登記它們；不加守衛。
- **計數**：`PeerLedger::resourceValuesSent`；`NetReplicaState::resourceValuesApplied`、`resourceValuesUnchanged`、`resourcesWritten`（每個 wire id 寫過的最新 tick）。

## 13. 模擬又回滾的 Client（K3；宣告 D-5、D-7，第 4 步）

〔實作，合併前核准定稿〕Client 角色、選了回滾策略的 World 是 K3。網路在準備 World 時，照回滾 Module 的 `RollbackRegistry` 記下哪些複製的元件、Resource 會回滾（`NetWorldLink::rollbackComponents`、`rollbackResources`），以及策略的 `DefaultInputLength()`（官方策略＝深度）。

- **會回滾的元件**：值寫 `RollbackInbox::Value`、拿掉寫 `Removed`，tick 是那一則的 tick；**不在 `First` 直接加減**（回滾 R-2 前提 5）。
- **伺服器生成、刪除的實體**：寫 `Entered`／`Exited`（回滾 R-8 的明說，網路 PR-2 閘口 1 的 A）。網路不在 `First` 生成或刪除實體：實體在確認點的回滾裡用同一個編號生成、照入口的值放回；之後的回滾不會刪掉它（記下的存活集合沒有它也一樣）。退出的實體在確認點的回滾裡刪掉。
  - 〔實作，PR-2 設計審查 B1〕再看到的實體（入口還記得它）：生成是整份，所以它沒帶的會回滾的元件寫 `Removed`（隱藏期間被拿掉的；入口裡較舊的值不會把它放回）。
- **不會回滾的複製元件**：直接寫（同 K1）。實體還不在 World 時（等確認點的回滾放回）先留著（`NetReplicaState::waitingDirect`，每個 wire 留最新的），由 `WriteWaiting` 寫進去，實體一出現就是齊的：重跑的每一步、那一幀結束時都看得到（例外：生成與退出都收到了、確認點還在兩者之間時，回滾放回的實體只有會回滾的元件，到確認點過了退出為止）〔`v8-arch-gyo2-net-whole-spawn`；條文使用者 2027-01-02 核准〕。它掛兩處：回滾放回之後、重跑之前（`RollbackRestored`）；回滾的決定階段、`RunRollback` 之後（確認點前進但不必回滾的那一幀）。〔實作，PR-2 設計審查 S1、B1〕
  - 生成帶來的值一律先留著，等回滾在 ≥ 生成 tick 的確認點決定過、實體在 World 裡才寫：之前那份實體（退出還沒在確認點生效）可能被回到退出與進入之間的回滾刪掉。留著的期間，這個實體後來的值也留著。
  - 生成是整份：寫的時候，不在生成清單裡的不回滾元件從實體上拿掉（之前那份留下的）。
  - 拿掉不回滾的元件時，留著的那一個 wire 一併丟掉，之後不會寫回去。
- **複製的 Resource**：會回滾、而且上 wire 的值就是 Resource 本身的，寫 `ResourceValue`（閘口 1 的 F）；不回滾的照第 12 節的 `apply`。會回滾、上 wire 的值不是 Resource 本身（`ReplicateResource<R, V>`，V ≠ R）的，`Check` 回 `NT-E6`、不建 World（PR-2 設計審查 B2；使用者 2026-11-23 選 U2 (a)：一直拒絕）。`apply` 在 `First` 直接寫會回滾的資料，下一次回滾就把它蓋掉（R-2 前提 5）。
- **Client 自己的 Peer 實體**〔實作，`v8-product-pvp-port` 2026-11-24〕：`ReceiveNet` 在步外生成它；確認點早於連上的那一步時，第一次回滾會把它刪掉（PvP 移植時發現：伺服器連上時已有的實體讓那次回滾發生）。K3 的 World 多一個 System `KeepPeerInBeing`（回滾的決定 stage、在 `RunRollback` 之前，`ExclusiveWorld`，標 `OneEndOnly`），替它加回滾 Module 的 `KeepThroughRollback`（回滾頁第 2 節）。守衛：`net.k3`「the client's own Peer entity outlives the rollbacks to points before it connected」；突變 `nt-k3-peer-not-kept`。
- **確認點**（D-7）：第 C 個 tick 的值訊息全部處理過、而且它們要求的結構更新已套用（`NetReplicaState::latestConfirmed`）時，寫 `ConfirmedThrough(C)`。C 只落在伺服器送了值的 tick；伺服器一幀跑好幾步時只送最後一步（第 20 節 U4），C 跳著前進（閘口 1 的 B）。伺服器訊息不算。
- **晚到的值**：比 C 舊的照樣寫進入口（MC-1：回滾在 C 用「C 當時或之前最後的值」）；比 C 還舊超過深度的丟掉，計 `ReplicaDrop::BeyondDepth`。K1、K2 的「比寫過的舊就不寫」不用在 K3 的回滾元件上。
- **計數**：`NetReplicaState::inboxValues`、`inboxRemovals`、`inboxEntries`、`inboxExits`、`inboxConfirmed`；`entriesWhileAlive`（生成到的時候之前那份還在 World 裡）。回滾端的 `RollbackHistory::rollbacksForEntries`：明說進入的實體讓存活集合不同而回滾的次數（使用者 2026-11-23 選 U3：計數、不量 CPU）。
- **範圍的限界**：
  - 伺服器換了 World（新的世代、tick 從頭算）時，入口的確認點不會往回走；K3 的 Client 要跟著換 World（`ServerWorldReplaced`，第 8 節）。
  - 實體出現在確認點之後（約一個來回），不在伺服器生成的那一 tick 就出現；之後由預測補到現在。
  - 遠端玩家的輸入本線不送（宣告 Q7），Client 上它們的輸入元件是預設值。
  - 〔PR-2 設計審查 M7〕伺服器的生成、刪除與會回滾的值只經回滾放進 World。回滾模式是 `Check` 或 `Disabled` 時永遠不放回，Client 的 World 只剩自己的預測。
  - 〔PR-2 設計審查 M4〕`BeyondDepth` 用策略的 `DefaultInputLength()`（輸入紀錄的長度）代替回滾深度：官方策略兩者相同，作者的策略不一定。回滾目前沒有查深度的 API，這一步不加；入口本來就會被較新的條目蓋過、修剪也會整理。
  - 〔U2 (a) 的待辦〕K3 上 V ≠ R 的會回滾 Resource（例如狀態機）一直拒絕。有點名的功能需要時，由狀態機 Module 提供「伺服器的值變成 R」的轉換給網路用（會碰狀態機 DI 8：網路與狀態機互不依賴），那時另開。
  - 〔PR-2 設計審查 S1〕生成帶來的不回滾元件，在回滾於 ≥ 生成 tick 的確認點決定過之後才寫。`WriteWaiting` 看這一幀交出的確認點（`ApplyReplication` 排在 `RunRollback` 之前，決定階段設在 `First` 也一樣）；它超過 World 現在的 tick 時回滾還沒決定，等著〔`v8-arch-gyo2-net-whole-spawn`；條文使用者 2027-01-02 核准〕。前提是策略退回的就是交出的確認點（官方策略如此）。在 `RollbackRestored` 裡寫的時候「重跑中」是舉起的，即使這個值是第一次寫進 World：讀它的 hook 與 observer 要自己判斷。放棄的回滾（超過深度）不放回實體時，它們一直留著。
  - 〔PR-2 設計審查 S6〕入口忘掉一個退出的實體之後，比退出更早的值才晚到時，入口會再為它留一筆（MC-1 照收）；數量受晚到的值限制。
- **守衛**：G-10（`net.k3`：確定性的 2D 樣本，最後 80 步輸入是預設值；Client 第 P 步的 `Digest` 等於 Match 的；網路生成的實體不被回滾刪掉；件數）、伺服器一幀三步、權威刪掉整個實體；PR-2 設計審查：`net.k3` 的「hidden and seen again」（B1、權威拿掉會回滾的元件、K3＋可見性、不回滾元件的值等實體與加上）、「with losses」（B1 的入口還記得的情況；種子 1、18、24）、「S1 b made to happen」兩案（確定性的 Link，確認點落在 [退出, 進入)；窄複查 N1）、「taken off in the frame its entity comes in」（S1 a）；一次寫齊：`[nt-k3-whole]`、`[nt-k3-whole-relationship]`、`-no-rollback`、`-ahead`、`-first`；`net.replication` 的 `NT-E6`；突變 `nt-k3-*`。

## 14. 相關性與優先度（宣告 C-VIS1、C-VIS2、F4、F7、F19，第 5 步）

〔實作，合併前核准定稿〕

- **相關性不是視線**：`PeerVisibility` 是「伺服器要不要把一個實體送給這個 Client」，規則由作者定（距離、隊伍、開打前）；Engine 不做視線剔除（bevy_replicon、lightyear、Unity Netcode 都沒有）。關係來源的「跟隨」見第 15 節。
- **每個 Peer 一份可見性**：Peer 實體上的 `PeerVisibility`（伺服器）。規則由作者給：作者的 System 每 tick 照自己的規則填它，形狀照 replicon 的 `ClientVisibility`（伺服器每個 client 一份、由產品填）。
  - 每個實體對一個 Peer 有三態（I4-net N1，[宣告](i4-net-declaration.zh-Hant.md)第 4 節）：**給看**（`Show(e)`，在 `entities`）、**沒寫**（兩個都沒呼叫）、**藏起**（`Hide(e)`，在 `hidden`）。後呼叫的贏；`entities` 與 `hidden` 各自遞增、不會同時有同一個實體。
  - `everything`（預設 true）：真＝沒寫的也看得到；假＝只看得到給看的。藏起的在兩種模式都看不到。
  - `Sees(e)`＝不藏起，而且（`everything` 或給看）；`Hides(e)`＝藏起。沒有「回到沒寫」的動詞（作者每 tick 新建一份時用不到；要的話直接改欄位）。
  - 跟隨中的實體只讀藏起（第 15 節）：給看不讓它比持有者先到，藏起讓它和跟隨它的實體都不送。
  - 沒有 `PeerVisibility` 的 Peer 看得到全部（第 4 步以前的行為）。
- **元件範圍（私人資料，C-VIS2）**：`Replicate<T>(名字, codec, {.privateComponent = true})` 的元件只送給 `PeerVisibility::ShowPrivate<T>(entity)` 的 Peer（replicon 的可見性範圍到元件）。其他 Peer 看得到實體也收不到這個元件。
- **失去可見＝對那個 Peer 刪除**（只用 `WhileVisible`，replicon 的 `ScopeLifetime::WhileVisible`）：結構更新送刪除；再看到時是生成，用同一個編號整份送。Client 端：K1、K2 生成、刪除；K3 寫 `Entered`／`Exited`（第 13 節）。放好的實體（`Placed`）例外，見下一條。
- **放好的實體（`Placed`，`v8-arch-gyo2-interact-door`，宣告 `interact-door-declaration.zh-Hant.md` 第 4 節）**：兩端各自用同一個編號、在第一步之前放好的實體（scene 的物件；編號就是身分，P1 (a)）。產品在兩端放 `Placed`。
  - 結構更新的操作（`StructureOp`：0 改結構、1 生成、2 刪除、3 附上、4 藏起、5 替換；其他值是 Malformed）多兩種（`kNetProtocolVersion` 4；替換是 5，見第 15 節）：**3＝附上**（Peer 第一次或再次看到它；取代生成）、**4＝藏起**（Peer 的 `PeerVisibility` 看不到它了；取代刪除；多帶 1 byte 的 `HiddenRule`）。看得到、但複製元件全被拿掉（或只剩沒給這個 Peer 看的私人元件）時不是藏起，是 0＝改結構（元件拿掉，實體照樣在收）。
  - **刪除**：伺服器刪掉它時送 2＝刪除，看得到與藏起的 Peer 都送（帳本的 `PeerLedger::hidden`）。還沒送過給這個 Peer（一開始就看不到、或在 Peer 連上之前就刪了）也送：伺服器的 `NetPlacedRecord` 記著它刪過的 `Placed` 實體，每個 Peer 送一次（`PeerLedger::placedGoneSent`；Resync 從頭再送）。
  - **附上**：Client 的實體要活著、有 `Placed`，否則計 `MissingTarget`、不建立實體。整份寫上（`ApplyMode::Set`）；這次沒送到的已登記複製元件拿掉（看不見期間伺服器拿掉的，P3 (a)；replicon、lightyear 不重播這一項）；拿掉 `NotReceiving`。K3 不寫 `Entered`；回滾元件進入口、拿掉的走 `removedToInbox`。計 `NetReplicaState::attaches`。
  - **藏起**：放上 `NotReceiving`；規則是伺服器端實體上的 `WhenHidden`（沒有＝`Detach`）。`Detach`：拿掉複製來的元件（K3 走 `removedToInbox`），實體與它自己的元件留著（replicon 的 `WhileVisible`，範圍縮成複製元件）。`Retain`：留最後的值（replicon 的 `AfterFirstVisibility`）。藏起期間不送改動。計 `hides`。
  - **`NotReceiving`**：Client 端本地的元件，不是判定資料、不回滾。還沒附上過的 `Placed` 實體、沒有連線時、伺服器的 World 換了（新的 generation）之後還沒重新附上的，也帶著它（`ApplyReplication` 每幀照 `NetReplicaState::receiving` 補）。
  - **K3 與藏起**：藏起的實體沒有任何快照帶它；K3 在每個值的 tick 對它寫 `NotSent`（和延後的實體同一條路），所以 `Retain` 留下的舊值不會在確認點被當成「沒變」而回滾。作者自己的規則接在它上面（例：不畫、停預測），或用 `PeerVisibility` 讓它一直看得見。
  - 和別家：預設（作者不寫＝`Detach`）與單位（實體）照 replicon、lightyear、Unity Netcode；標 `NotReceiving` 與附上時對齊被拿掉的元件是 GYO 加的（使用者 2026-11-28，P2、P3）。
  - K3 不用 `NotSent` 表示看不到：看不到的實體在 Client 上不該存在（宣告選的 `WhileVisible`），`NotSent` 只表示「這份沒帶」、實體還在。
- **優先度**：`NetEntry::ValueBytesPerTick(bytes)`（預設 0＝不限）給每個 Peer 每 tick 值的位元組上限。放不下時取 lightyear 的累積優先度的概念，做法不同（PR-2 設計審查 M3 更正出處）：lightyear 的累積在可靠通道的待送訊息上（`crates/transport/transport/src/channel/send_reliable.rs` 第 37、153 行：每次 `+= base_priority × multiplier`，到 ack 才移除；`packet/priority_manager.rs` 是排序與 token bucket）；這裡在實體上累積、送出就歸零，下一 tick 用最新的值重新編碼：
  - 每個有值要送的實體，分數＝累積的優先度＋權重（實體上的 `NetPriority::weight`，沒有時 1），由高到低放進上限；第一個一定放。
  - 放不下的累積起來（`PeerLedger::waiting`），送出後歸零；實體對這個 Peer 刪除、整份隨結構送出、或 Client 要求重送全部（Resync）時也歸零（PR-2 設計審查 M1）。
  - 值訊息照舊分則（一則約 1100 bytes）。
  - 退掉的：replicon 的 `priority × (tick − 上次確認的 tick) ≥ 1`。它限的是送的頻率，不是「一個 tick 放不下時分到後面」。
- **新實體的上限（I4-net N2，[宣告](i4-net-declaration.zh-Hant.md)第 5 節）**：`NetEntry::SpawnBytesPerTick(bytes)`（預設 0＝不限）給每個 Peer 每 tick「新開始送」的位元組上限，和值的預算分開（通道與意思不同）。
  - 算的是結構更新裡的生成（`StructureOp::Spawn`，實體整份）。附上（`Placed`）、替換、改結構、刪除、藏起不算；Resync 與剛連上時全部是生成，照上限攤開。
  - 選法照值的預算：分數＝累積的優先度（`PeerLedger::spawnWaiting`）＋`NetPriority::weight`，由高到低、同分照編號，第一個一定放。選一個實體時，連它的關係指著的新實體一起選、一起算位元組（目標不落在來源後面，#393 第 6.4 節）。
  - 已在 Client 的實體（帳本裡的、`Placed`、替換 `Placed` 那份的）這一 tick 用跟隨或 `WithholdEntity` 的關係指著的新實體（和它們指著的新實體）不受上限、先算進用掉的位元組（Q3 A：否則已在的實體會被刪又生成，或 `Placed` 被藏起）。只扣那一格的關係（`WithholdComponent`）不例外：那一格等目標到了再補。所以那一 tick 可能超過上限；「第一個一定放」只看不受上限以外的。
  - 沒選上的當成這一 tick 看不到（交給有效可見性的延後清單，不經 `PeerVisibility`），再算一次有效可見性；跟隨它的、指著它的照原本的規則等它。和 Peer、實體的先後無關。
  - 帳本的累積優先度與計數在這一 tick 的結構更新送出之後才寫回（可靠通道拒絕時照舊，S3 的同一條紀律）。
  - 不加 wire、協議版本與雜湊不變。計數：`PeerLedger::spawnsDeferred`（每個實體每 tick 一次）、`longestSpawnWait`、`spawnWaitedTicks`；送出、或不再是候選（伺服器刪了、作者藏了、看不到了）就從 `spawnWaiting` 拿掉。
  - 和別家：replicon 的優先度只管改值（`server.rs:1326-1327`）、lightyear 在傳輸層用位元組的 token bucket 管全部（`priority_manager.rs:21-22`）、Unity 的新物件與更新共用一份每包的位元組預算（`GhostSendSystem.cs:200`）；三家都沒有單獨的「新實體上限」，這裡照值的預算的做法另立一份（使用者 Q2 A：位元組）。
  - 範圍的限界：沒有每個 Peer 各自的上限（值的預算也沒有）。超過上限時每個候選每 tick 都編碼一次來算大小（只在上限 > 0 時；值的預算同樣）。每 tick 都有不受上限的實體時，比剩下的上限大的一組會等到分數最高、成為「第一個」為止。
- **延後的實體告訴 Client**：值訊息的第 0 則在 Resource 之後多一段（`u16` 個數＋實體編號），其他則的個數是 0（每則多 2 bytes）。K3 對它們寫 `RollbackInbox::NotSent(entity, tick)`：在這個 C 不比對、不推成「沒變」（回滾 R-8 的第三態）；K1、K2 只是晚點收到。
- **計數**：`PeerLedger::valuesDeferred`、`waitedTicks`、`longestWait`；`NetReplicaState::inboxNotSent`。新實體的上限延後的實體不在 Client 上，K3 不對它寫 `NotSent`；到的那一刻寫 `Entered`。
- **範圍的限界**：
  - 〔PR-2 設計審查 M6〕有了可見性之後，伺服器訊息（事件）可能指向這個 Peer 看不到、Client 上不存在的實體；G-5 (3)「事件交出時實體已存在」只在看得到全部時成立。事件的收件者與內容由作者決定（`ServerMessage` 的 recipient）。
  - 〔PR-2 設計審查 M8〕延後清單（每筆 8 bytes）只放在第 0 則，不算進預算。大量延後時第 0 則變大、可能分片，整則遺失的機會變高，確認點較常停。有點名的情境延後超過約 100 個實體時再看（例如改成「這個 tick 全部沒帶」）。
  - 頻寬判定的情境是合成的（見 dev_log）。
- **頻寬判定**（閘口 2 的 2.3，事前宣告；使用者選 (b) ≤ 512 kbps）：`net.bandwidth`（ctest 的 `cpu` 標籤，算位元組、不計時）。數字見 dev_log 2026-11-23 step5。
- **守衛**：`net.placed`（附上、`MissingTarget`、`Detach`、`Retain`、附上時對齊、看得到與藏起時的刪除）、`net.k3` 的「a Placed entity is attached without an entry…」（兩種規則都過 G-10）；G-11（`net.visibility`，PR-2 設計審查加「整份重送」的不變元件；`net.visibility` 的私人元件不再顯示一案；`net.k3` 的 NotSent 一案）、頻寬判定；新實體的上限：`net.spawn_budget`（`[ns-*]`，含有上限的守恆）；突變 `ns-*`。突變 `nt-vis-*`、`nr-hide-everything-ignored`、`nr-hide-keeps-shown`、`nt-private-*`、`nt-budget-ignored`、`nt-budget-first-not-sent`、`nt-priority-not-accumulated`、`nt-priority-weight-ignored`、`nt-deferred-not-notsent`。G-11 另有：私人元件以實體為單位（E2 帶不給人看的 `Secret`）、沒有 `PeerVisibility` 的 Peer（第三個 Client）收不到私人元件；`net.k3` 另有：預算比一個實體小時每 tick 仍送一個、權重大的等得少。

## 15. 關係的複製（`v8-arch-gyo2-net-relationship`）

〔實作，合併前核准定稿〕[事前宣告](net-relationship-declaration.zh-Hant.md)修訂 8（Q-A A、Q-A1 (i)、Q-A2 (a″)、Q-B A、Q-C A、Q-E A）。

- **登記**：關係的來源側（`Kernel::kRelationshipSource<R>`，例：`ChildOf`、作者的 `ItemIn`）照一般元件 `Replicate<R>(名字, codec, options)`；目標側（`RelationshipTarget<R>`、`Children`）編譯期拒（`GYO_NET_REJECT_REPLICATE_RELATIONSHIP_TARGET`），Client 的 Kernel 由來源推出。目標編號原樣上 wire（NT-9）。
  - `options.visibility = RelationshipVisibility::FollowTarget`：來源的可見性跟著目標（預設 `Own`）。`options.whenTargetAbsent`：目標不在那個 Client 時 `WithholdEntity`（預設，整個來源實體不送）或 `WithholdComponent`（只扣那一格）；只對不跟隨的關係有作用（跟隨的關係目標不在時，實體看不到）。只有關係來源能給。
  - 關係來源只走結構更新；值的訊息裡出現關係來源＝`Malformed`。
- **伺服器**：
  - 來源的改值走結構更新（帳本 `LedgerEntity::relationshipStamp`；來源格的變更戳記比它新就重送那個實體的結構），不走值的訊息。
  - **有效可見性**（所有讀可見性的地方，含帳本迴圈的 `Placed` 分支）：沒有跟隨的關係 → 自己的 `PeerVisibility`；有 → 沿跟隨的關係往上走到根，每個根都要看得到、而且在那個 Client 存在（Q-A1 (i)：自己在 `entities` 裡不算），而且自己沒被 `PeerVisibility` 藏起（I4-net N1：兩種模式都算；只往收緊的方向，給看照舊不覆蓋跟隨）。藏起的跟隨實體照失去可見處理：一般實體刪除，`Placed` 藏起（`WhenHidden`）；跟隨它的實體因為根不在 Client 也不送，指著它的不跟隨的來源照 `whenTargetAbsent` 扣下。跟隨的關係成環時，環上與掛在環上的實體照自己的可見性（`PeerLedger::followCycles`：一個環第一次被看到的那一 tick 加一）。私人元件照自己的 `ShowPrivate`；私人的關係沒對這個 Peer 顯示時不算跟隨（照自己的可見性）。
  - **目標在那個 Client 存在**＝伺服器上活著的 `Placed`，或目標的有效可見性為真、而且這個 Peer 會收到它一個不是關係來源的複製元件（私人元件已濾掉、扣下已算進去）。不遞迴到只有關係來源的實體（RC-NT10）。不存在時照 `whenTargetAbsent` 扣下（`PeerLedger::relationshipsWithheld`／`componentsWithheld`：上一 tick 沒扣、這一 tick 扣的那一刻加一，含這一 tick 才出現就扣下的）。結果是最大不動點：先當每個實體整份都送，規則拿掉的拿掉到不再變為止，和實體的先後無關（關係可以互指）。
  - **每個編號一個 tick 只送一個淨結果**：生成（`Placed` 是附上）、刪除（`Placed` 看不到時是藏起）、改了、**替換**（5：Client 的 `Placed` 那份刪掉，同號的一般實體整份生成）。先生再刪不送；刪生刪只送刪除；`Placed` 實體失去 `Placed`、或刪掉後同號再生成一般實體，而這一 tick 看得到 → 一條替換（`kNetProtocolVersion` 5）。同號再放成 `Placed`（拿掉又放回）是延續：照 `Placed` 附上或改了，Client 留著自己那份（`Placed` 的編號就是身分）。
  - 協議雜湊：複製的關係來源那一段寫成 `c:名字:版本:rel=<目標側名字>,<detach|despawn>,<many|one>;`；跟隨與扣下不收；沒有關係的登記照舊（前綴 `/3`）。
- **Client：一則結構更新＝一次 commit**。先把整則讀成「每個編號一個結果」，讀不了（或同一個編號兩次）就整則丟掉、計 `Malformed`。套用只有一條規則：Kernel 的連帶處理（目標被刪時拿掉或連帶刪來源）只能碰到結果裡也不在的東西。
  1. C1 保護（K1、K2）：這一則要刪或替換掉的實體，凡有複製的來源指著它、而結果裡那個來源還在的：結果拿掉了關係 → 現在拿掉；結果的目標現在活著、不是離開的 → 現在改掛；這一則沒改到那個來源（藏起的 `Placed`、不在這一則裡的）而目標被刪 → 現在拿掉（Kernel 不會把它連帶刪）；否則現在拿掉、C4 再插。
  2. C2 生成（用第一個不是關係來源的元件；只有關係來源的實體留到 C4）。
  3. C3 刪除、替換（舊的那份刪掉，再生成新的那份；計 `NetReplicaState::replaces`）。
  4. C4 關係：結果拿掉的先拿掉，再照 op 的順序插入；插入前先查目標活著，不活著就不插、計 `ReplicaDrop::RelationshipRejected`，原本的關係留著（被拒的插入會讓 Kernel 拿掉原本的關係）。`One` 的兩個來源交換目標不另做事：Kernel 插入時把目標清單上原有的那個來源拿掉（跑它的 OnRemove，不記 `Displaced`），被拿掉的那個由它自己的插入掛到新目標（`World.cpp:1215-1235`）。
  5. C5 其他元件的加減與設值、附上、藏起。
- **K3**：刪除與生成照舊進回滾 Module 的入口（`Exited`／`Entered`）。會回滾的來源（作者用回滾 Module 登記了來源與目標側）進入口；不回滾的來源，在來源與目標都在 World 裡、而且目標沒有還沒決定的生成（`waitingDirect` 的 `notBefore`）之前，留在 `NetReplicaState::waitingRelationships`（`relationshipsWaiting`：進去的那一刻加一），條件成立時由 `WriteWaiting` 寫（同第 13 節的兩處）；直接寫的時候，同一格較舊的等待值丟掉。實體其他不回滾的值不跟著等。
- **範圍的限界**：
  - 目標側的順序（附掛先後）兩端不保證相同（Q-C (A)）；要順序用來源的資料欄（例：`slot`）。目標側的 `HashValue` 含順序，`authority.Mark` 關係時 Mark 來源側。
  - Client 上的 hook 與 observer 讀到的是「這一則的結果在這個 Client 怎麼達成」：C1 先拿掉、C4 再插回的來源多一對 OnRemove／OnAdd；`Detach` 的目標被刪時，來源的 OnRemove 在 C3 跑（目標已不在，和 Match 一樣）。
  - 跟隨只是「暫時不看」作者對成員的判斷：作者的規則仍要對每個實體給判斷，物品一停止跟隨（丟下、持有者死亡）的那一 tick 就看它自己的 `PeerVisibility`。
  - 同目標同資料每 tick 再插入、或每 tick 換目標的關係，會讓那個實體每 tick 走結構（RC-NT12）。相關實體的其他值不保證同一則到（RC-NT11）。
  - `Replicate<ChildOf>` 是全有或全無：伺服器內部的父子（父不複製）在預設的 `WithholdEntity` 下子不送，選 `WithholdComponent` 時子送而沒有 `ChildOf`。
  - 一般實體（不是 `Placed`）同一 tick 用同一個編號刪掉又生成：伺服器分不出換了一份（Kernel 不認世代），送一條改結構，Client 上那份留著它自己的元件（RC-NT13）。
  - K3 上「舊目標被刪、同一 tick 換到新目標」的不回滾來源，從那次回滾的 `Restore` 到下一次寫之間不在任何地方（幾幀）。K3 不回滾的關係在回滾重算的 tick 裡讀到的是現在的值。
  - Client 自己插入或拿掉一個複製的來源：不擋；伺服器不會因此重送，Client 的改動留到伺服器上那個來源再變為止。
- **守衛**：`net.relationship`（K1、K3 的 `[nr-…]`，含隨機的守恆 `[nr-conservation]`）、`net.relationship_compile_fail`；突變 `nr-*`。

## Design Invariants

**草稿**（宣告第 12 節）。最終文字在合併前核准定稿。守衛欄寫 1a 已有的；綁實作方式的守衛（`gyo_expect_links` 等）在 scenario「伺服器＋兩個 Client」通過之後立（舊 AGENTS §3「ガードを立てる時期」；宣告第 8 節）。

<a id="nt-1"></a>
**NT-1 職責。** 網路 Module 的職責是：(1) 連線（握手、存活、斷線理由；修訂 2 起加伺服器 World 的公告、Client World 的加入與拒絕、連線範圍的伺服器訊息，第 8 節〈World 世代與 resync〉）；(2) 傳輸（標頭、ack、通道、分片）；(3) 複製（登記、結構與值、確認、帳本、可見性與跟隨、關係）；(4) 輸入的收送與緩衝、入口；(5) 遊戲的訊息的收送（伺服器訊息；存檔批起兩個方向，加 Client 訊息）；(6) 對時的量測與給時間 Module 的輸入；(7) 丟棄的計數。不存判定資料的副本、不回滾、不認得 Player、不認得特定產品。1a 有 (2)、(7)；1b 有 (1)（握手、存活、斷線理由，第 6 節）；第 2 步有 (3) 的登記、結構與值、確認、帳本（可見性在第 5 步）與 (5)（第 8 節）；3a 有 (4) 的輸入的收送、緩衝、入口與 (1) 的重連（第 9 節）；3b 有 (6) 對時的量測與給時間 Module 的輸入（第 10 節）；Q8 (b) 在 (3) 加 Resource 的複製（第 12 節；實作，合併前核准定稿）；第 4 步在 (3) 加 K3 的寫法（第 13 節；實作，合併前核准定稿）；第 5 步在 (3) 加可見性、元件範圍、優先度（第 14 節；實作，合併前核准定稿）。存檔批第 1 步（`v8-arch-gyo2-save-loadout`）在 (5) 加 Client 訊息：遊戲登記、net 照登記收送、不知道內容，伺服器收到 `FromPeer<M>`（第 8 節「Client 訊息」；實作，合併前核准定稿）；守衛 `[nc-arrives]`、`[nc-two-types]`、`[nc-dropped]` 等，突變 `nc-`；I4-net 在 (3) 加可見性的藏起（三態，跟隨中的實體也讀；第 14、15 節；實作，合併前核准定稿），與新實體的上限（`SpawnBytesPerTick`；第 14 節），守衛 `net.relationship` 的 `[nr-hide-*]`、`net.visibility` 的 `[nt-vis-hide-everything]`、`[nt-vis-last-call-wins]`、`net.spawn_budget`，突變 `nr-hide-*`、`nr-show-keeps-hidden`、`ns-*`。守衛（第 5 步）：`net.visibility`、`net.bandwidth`、`net.k3` 的 NotSent 一案。守衛（第 4 步）：`net.k3` 三案；突變 `nt-k3-*`。守衛（Q8）：`net.resource`、`net.statesync`；突變 `nt-resource-*`。守衛（3b）：`net.clock` 兩案；突變 `nt-clock-*`。守衛：G-6（`net.input`）、G-9（`net.reconnect`）；突變 `nt-input-*`、`nt-held-fires-again`、`nt-reconnect-reuses-connection`、`nt-reconnect-ends-before-check`、`nt-reconnect-old-kept`。第 2 步的守衛：守衛：G-5（`net.replication`）、scenario（`net.scenario`）；突變 `nt-value-before-structure`、`nt-ledger-at-send`、`nt-empty-tick-not-sent`、`nt-ledger-not-advanced`、`nt-generation-unchecked`、`nt-removed-not-encoded`、`nt-resync-ignored`（`nt-k3-as-k2` 隨 NT-E5 拿掉在第 4 步退役，由 `nt-k3-as-k1` 接手）。1b 的守衛：G-3（`net.handshake`）、G-4（`net.liveness`）；突變 `nt-compare-*`、`nt-k1-compared`、`nt-challenge-unchecked`、`nt-admission-ignored`、`nt-request-min-size`、`nt-liveness-not-refreshed`、`nt-keepalive-with-data`、`nt-interrupt-at-threshold`、`nt-timeout-at-threshold`。`v8-arch-gyo2-net-channels` 在 (2) 加五種可靠性與每條通道的重送設定，在 (5) 加產品的通道表與訊息選通道（第 4、7、8 節、NT-12；實作，合併前核准定稿）。

<a id="nt-2"></a>
**NT-2 一套內部協議。** Link 之上只有一種協議；Link 只有 bytes 與連線狀態。1a：`Link` 只有 `Send`、`Receive`；`UdpLink`、`MemoryLink` 換了上層不改（`net.transport` 用 `MemoryLink`、`net.link` 用 `UdpLink`，`Connection` 同一份）。

<a id="nt-3"></a>
**NT-3 冪等的鍵。** 每一筆帶宣告 D-4 表的鍵，重複收到不改結果。1a：可靠訊息的鍵（連線、通道、訊息序號），重複收到丟掉並計數；封包層以 packet id 去重。第 2 步：值以（World 世代、實體、元件、tick）為鍵，新的蓋舊的、比寫過的舊就不寫並計數；結構以（World 世代、結構 tick）在一條有序的通道上恰好一次。3a：輸入以（Peer, tick）為鍵，只收一次、不覆蓋；值相同就不寫（CCR-8）。Q8：Resource 的值以（World 世代、wire id、tick）為鍵，比寫過的舊就不寫並計數；預設的 apply 值相同就不寫（實作，合併前核准定稿）。存檔批第 1 步：Client 訊息的傳輸鍵同可靠訊息（連線、2 號通道、訊息序號），恰好一次、照順序；舊世代、舊 epoch 的丟掉並計數；請求的冪等由產品放在訊息裡（net 不認得請求，實作，合併前核准定稿）。守衛：G-2（`net.transport`）、G-5、G-6；突變 `nt-ordered-no-dedup`、`nt-packet-no-dedup`、`nt-stale-value-applied`、`nt-input-overwritten`、`nt-ccr8-write-same`。`v8-arch-gyo2-net-channels`：可靠無序以（連線、通道、訊息序號）在窗內去重，恰好一次、不保證順序；序列的兩種以通道內的序號只交出更新的（舊的計 `Superseded`）；伺服器訊息與 Client 訊息的傳輸鍵是它們登記的產品通道（實作，合併前核准定稿）。守衛 `net.channelkind`。

<a id="nt-4"></a>
**NT-4 判定用的時間只有 tick。** 牆鐘只在 IO 層。3b：對時讀牆鐘只為量測，改 World 的只有時間 Module 的 `JumpFixedSteps` 與 `TimeSyncScale`（判定用的仍只有 tick）。1a：`Connection` 不讀時鐘，時間由呼叫者給（`NetTime`），只用來算 RTT、重送與分片逾時；標頭的 tick 照呼叫者給的寫。

<a id="nt-5"></a>
**NT-5 確認點。** 只在宣告 D-7 的兩個條件成立後寫 `ConfirmedThrough`。（第 4 步）

<a id="nt-6"></a>
**NT-6 不選就沒有**（G-1）。Product 沒有 `NetProductOptions` 就不建 `NetService`、不開 socket；World 沒有 `NetWorldOptions` 就不登記任何東西（System、Resource、元件、訊息都和不選網路 Module 時逐項相同）。守衛：`net.module`「without a role or settings the net Module adds nothing (G-1)」；突變 `nt-registers-without-role`。存檔批第 1 步（實作，合併前核准定稿）：沒有 `ClientMessage` 登記的 World 不多 `FromPeer`、`CollectClientMessages`、`DeliverClientMessages`，協議雜湊和以前相同（`[nc-hash]`、突變 `nc-hash-without-client`）；伺服器角色的 World 照角色一律登記 `NetInbox` 與 `ReceiveClientMessages`（和 `NetOutbox`、`ReplicateOut` 一樣隨角色，不看有沒有 Client 訊息；宣告第 5.3 節寫的「什麼都不多」在這兩樣上和實作不同）。

<a id="nt-7"></a>
**NT-7 依賴。** 網路依賴權威、回滾、時間、entity_ids；它們都不依賴網路；外部組件只經 `core/os`。1b：登記檔 `depends=world_time;rollback;authority;entity_ids`，另連 `GYO::Base`、`GYO::OS`、`GYO::Time`、`GYO::Kernel`、`GYO::Orchestration`。守衛（`net.scenario` 通過後立，舊 AGENTS §3）：`tests/common/net/CMakeLists.txt` 的 `gyo_expect_links(gyo_net …)`（連結集剛好是這五個與登記的四個 Module）；突變 `nt-links-more`。

<a id="nt-8"></a>
**NT-8 丟棄有理由、有計數。** 第 5 節的十二個理由（1a 九個，1b 加連線層的 `UnknownSource`、`Unexpected`，`v8-arch-gyo2-net-channels` 加序列通道的 `Superseded`）；`Connection`、`ClientSession`、`ServerHost`、`NetService` 沒有不計數的丟棄出口；複製另有九個理由（`ReplicaDrop`；`v8-arch-gyo2-net-relationship` 加 `RelationshipRejected`：Client 上關係來源的目標不活著，不插入；`v8-arch-gyo2-world-generation-gate` 加 `NewerGeneration`：比 Client World 鏡像的世代新的訊息，不寫進它），Link 的失敗發 `NetLinkFailed`。守衛：G-2 的件數突き合わせ（`net.transport`）、`net.connection` 的各案；突變 `nt-timeout-uncounted`、`nt-connid-unchecked`。

<a id="nt-9"></a>
**NT-9 編號。** 伺服器配的實體在 Client 上用同一個編號；範圍由產品分開，握手時檢查不重疊（Q1 核准：兩端同號，照 LIM-7）。第 2 步：Client 用 `SpawnWithId` 生成伺服器配的編號；元件裡的 `EntityId` 原樣上 wire、不用對照表。關係的來源側照一般元件複製，目標編號原樣上 wire；目標側不複製（`Replicate<RelationshipTarget<R>>` 編譯期拒），Client 的 Kernel 由來源推出（第 15 節）。守衛：G-5（實體編號集合與互指的元件逐項相同、`SpawnRejected` 為 0）、`net.relationship_compile_fail`。

<a id="nt-10"></a>
**NT-10 每收件者的狀態在 Peer 實體。** 帳本、可見性、輸入緩衝；不進判定、可重建。修訂 2：Peer 實體屬於一個 World、隨它結束；要活過 World 替換的每連線狀態（最後一次 resync 要的世代與 epoch、被拒、`NetSessionRecord`）在連線層（`ServerHost`、`NetService`）。第 5 步加 `PeerVisibility`（作者填的可見性）與帳本的優先度累積。1b：每條連線一個 `Peer` 實體（伺服器每個 Client 一個、Client 一個），連上時 spawn、斷了 despawn，帶連線識別、使用者 id、丟棄計數；第 2 步加帳本 `PeerLedger`（Client 有的實體與元件遮罩、確認過的戳記、未確認的值訊息；Q8 加每個複製的 Resource 確認過的戳記）；3a 加輸入緩衝 `PeerInput<T>` 與控制的實體 `PeerControls`；可見性在第 5 步加。守衛：`net.module`「a client connects, both Worlds get a Peer, and closing ends the server's with ClosedByRemote」；突變 `nt-peer-not-despawned`。

**NT-11 關係的複製。**〔實作，合併前核准定稿〕(1) 收到的來源一律插入，不就地寫；來源的改值走結構更新；(2) 作者選了跟隨的關係，來源的有效可見性＝往上走到每個根的可見性，而且根在那個 Client 存在，而且來源自己沒被藏起（所有讀可見性的地方；給看不覆蓋跟隨，藏起在兩種模式都有效，I4-net N1）；(3) 目標不在那個 Client 時照作者的選擇扣下整個來源實體或那一格；Client 插入前先查目標；(4) 一則結構更新＝一次 commit：伺服器每個編號一個淨結果（生成、刪除、改了、替換），Client 先完整解析成結果，再套進 World，Kernel 的連帶處理只碰到結果裡也不在的；(5) K3 不回滾的來源等來源與目標都在 World 裡、而且目標的生成已決定過才寫；(6) 協議雜湊收複製的關係來源的宣告（不收跟隨）。目標側的順序不跨端保證。守衛：`net.relationship`、`net.relationship_compile_fail`；突變 `nr-*`（I4-net N1：`[nr-hide-*]`、`[nt-vis-hide-everything]`、`[nt-vis-last-call-wins]`，突變 `nr-hide-*`、`nr-show-keeps-hidden`）。

<a id="nt-12"></a>
**NT-12 通道的分工。**〔`v8-arch-gyo2-net-channels`；通道宣告（冷庫 `docs/architecture/target/v2/net-channels-declaration.zh-Hant.md`）第 4.9 節；實作，合併前核准定稿〕
1. net 的四條同步通道只放第 7 節表上的訊息；產品的訊息只走產品登記的通道（`NT-E7`）。
2. 兩端的通道表（同步的＋產品的：名字、種類、方向、順序）、連線範圍的伺服器訊息與傳輸的 wire 設定（mtu、`maxMessageBytes`、`reliableWindow`）一致，由協議版本與兩個雜湊保證：傳輸的雜湊（`NetService::TransportHash`）在握手比，不一致就不連線（`ProtocolMismatch`）；登記的雜湊（`NetRegistry::Hash`，訊息帶 `:ch=<通道名>`）是 World 的事實，在 resync 比，不一致拒絕那個 Client World、連線保留（修訂 2，2.7）。優先度與重送設定只影響送方，不進。
3. 傳輸層照第 4 節交出：可靠的恰好一次（有序的照順序）；不可靠的最多一次；序列的交出的序號只增。net 在傳輸層之上丟掉的（舊世代、舊 epoch、錯通道）都計數。
4. 伺服器訊息不論走哪條通道、哪種可靠性，都不在它要的結構 tick 套用前交給 World（C-MS1）；結構被拒送時要的結構是本 tick，之後一定有一則結構更新（`structureOwed`）。連線範圍的（`AddConnectionMessage`，Product 登記）除外：它屬於連線，不等任何 World 的結構（修訂 2，2.3）。
5. 同一個（實體, wire）的值與差分固定走同一條通道（`kValuesChannel`）；值不分到第二條通道。要拆要先問使用者（改差分的 DI-4：游標一個（實體, wire）一個，前提是一條通道）。
6. 確認、`DiffReset` 與 resync 留在同一條有序可靠通道（`kConfirmChannel`），伺服器照 Client 寫的順序讀到。要分開，要先讓確認帶序號或世代。
7. Client 訊息不因和 resync 走不同通道而丟：Client World 綁定之後才送（修訂 2：伺服器只在讀到 resync 之後送複製，Client 綁定時伺服器的帳本已在它的 epoch）；修訂 1 的「伺服器先保留新 epoch 的」（`NetInbox::early`）拿掉。

守衛：`net.channel`（C2～C6、C9～C12）、`net.diff` 的 C7、`net.channelkind`（C1）；突變 `nch-*`（宣告第 7 節）。(6) 的 C8（亂序的 C→S 上要整份）移到差分修正卡：它在本卡之前就因差分的既有缺陷失敗（宣告第 13 節 X-7）。

<a id="nt-13"></a>
**NT-13 World 轉換協議。**〔`v8-arch-gyo2-world-generation-gate`；[宣告修訂 2](world-generation-gate-declaration-r2.zh-Hant.md)第 2 節（取代修訂 1 第 5.6 節的四條）；實作，合併前核准定稿〕
1. 一個 Client World 同一時間只鏡像一個伺服器世代；別的世代的訊息不寫進它。
2. Client World 綁定它最後一次 resync 要的世代；世代只由 `ServerWorld` 得知，封包標頭不推進任何狀態。上行帶綁定的世代；未綁定時除了 resync 什麼都不送（Client 訊息留到綁定後送）。
3. 「伺服器換了 World」的通知只對已綁定的 Client World、在公告的世代比它綁定的新時發；同一個世代只發一次。
4. 伺服器 World 只對 ready 的 Peer（它的 Client World 用 resync 要了這個 World、World facts 一致）送複製與這個 World 的伺服器訊息；之前寫的伺服器訊息不送、不留、計數。連線範圍的伺服器訊息不看 ready。
5. `PeerReady` 每個（伺服器 World × Client World epoch）發一次；作者在它之後補送那個 Client 需要的初始訊息（內容要能重送）。
6. 伺服器換了 World，留著的 Client World 不會跟上；要跟上就換 Client World（Engine 只保證契約，跟隨的規則是作者的，Q5）。
7. 換上之前的 World 不碰連線層；每個伺服器 World 用自己的世代寫、送、比（2.1a、2.1b）。
8. World 的事實不一致時拒絕的是那個 Client World（`ResyncRefused` → `ServerWorldRefused`），連線保留。

守衛：`net.replication` 的 `[wg-*]`（`WorldGenerationTests.cpp`：G1～G12、G15、G16；G13 在 `InputTests.cpp`；修訂 1 的 G14 隨 `heldUntilAsked` 拿掉）與 `[wt-*]`（T1～T12、BS、F1～F5、C1、L1、R1-K3 的 `[wt-k3-messages]`；I1 在 `InputTests.cpp`）、`net.scenario` 的 R1、`net.channel` 的 C11、C12、C4；Orchestration 的 `[o-worldswap-*]`；突變 `wg-*`、`wt-*`。

### Replacement Criteria

**草稿**（宣告第 12 節，寫在積上去之前）。符合任一條時，停下來交使用者「修還是重建」。

- **RC-NT1**：職責清單（NT-1）要多一項，或判不出某樣東西屬網路、權威、回滾、時間哪一個。
- **RC-NT2**：有點名的產品在一個 World 的生命內用完產品分給伺服器的編號範圍。
- **RC-NT3**：要讓複製正確，必須在 Kernel 或編排層加網路專用的欄位、分支或觀察點。
- **RC-NT4**：每加一種 Link，上層（傳輸、複製）就要改。
- **RC-NT5**：同一個回避策（對映、去重、狀態的副本）要放進兩個以上的地方，或 Link、中繼開始需要遊戲的狀態才能正確。
- **RC-NT6**：G-8 的數字超過使用者選的頻寬預算，而且相關性與優先度都已用上。
- **RC-NT7**：每加一種要複製的元件，就要改網路 Module 的程式（不只是登記）。
- **RC-NT8**：點名的產品的結構更新超過 `maxMessageBytes`（現在每 tick 被拒、只計數，見第 8 節的限界）。
- **RC-NT9**（觀測項；使用者 2026-11-23 選 U3）：K3 上每個進入可見範圍的實體都讓確認點的回滾整段重跑（`RollbackHistory::rollbacksForEntries` 計數）。點名的產品裡這個成本超過計畫的預算時，檢討改成 lightyear 的做法（伺服器複製來的實體直接生成、帶確認過的歷史，不經整段重跑）。計數的守衛：`net.k3`「hidden and seen again」的 U3 檢查；突變 `rb-entry-rollbacks-not-counted`。
- **RC-NT10**：有點名的產品需要「只有關係來源的實體當目標」，或 Client 要知道不相關的目標（關係宣告 Q-A2 (b) 的情況）。
- **RC-NT11**：有點名的產品需要相關實體的其他值同一則到（replicon `sync_related_entities`、Unity 的 `GhostGroup`）。
- **RC-NT12**：每 tick 換目標的關係讓結構更新的大小或可靠佇列成了問題。
- **RC-NT13**：有點名的產品需要一般實體同號換一份時 Client 也換一份（要 Kernel 給實體「這一份」的身分）。
- **RC-NT14**（`v8-arch-gyo2-save-loadout`，實作，合併前核准定稿）：有點名的產品需要 Client 訊息和某個 tick 綁定、或要 Client 預測它的結果（那它應該是輸入，不是訊息）；或 Client 訊息和輸入的先後成了判定的前提。
- **RC-NT15**（`v8-arch-gyo2-sync-diff`；**已修正**，`v8-arch-gyo2-diff-write-detection`）：原本是同一次 System 呼叫裡，先經 `Net::ApplyDiff`、再直接寫同一個元件時，兩次寫入拿到同一個戳記（戳記每次呼叫一個），伺服器偵測不到那次直接寫，Client 無聲地少那次改動（使用者 2026-12-13 判定是機制的缺口）。
  - 修正：Kernel 的元件格多一個寫入序號（W-11，每次寫都換號），入口與送出前的驗證改比序號（DI-6）。T22a～f 釘住。
  - 剩下的範圍外：跨 System 呼叫保留 `T&`、之後經它寫，不是 Kernel 的寫入契約，看不到（DI-6 末句）。
- **RC-NT16**：只有元件的差分；Resource 的差分（replicon `apply_resource_diff`）等有點名的 Resource。
- **RC-NT17**：不壓縮操作；操作比整份大也送操作（replicon 同）。有點名的情境量到再看。
- **RC-NT18**：歷史的索引 u32、不回繞（同 tick 的限界）。一個實體在一個 World 裡 2^32 次操作不在範圍內。
- **RC-NT19**：斷層（DI-4 說它不會出現）靠 `DiffReset` 修好，沒有遺失時一次來回（DI-7；修正前和它之前的確認一起到時修不好，RC-NT27）；在那之前 Client 的 World 保留斷層前的值。
- **RC-NT20**（E-b，實作，合併前核准定稿）：生成的 codec 不支援 `std::map`（有序，可以安全支援）、有基底類別的型別、C 陣列、超過 32 個欄位的 aggregate。有點名的使用者時再加。
- **RC-NT21**（E-b，實作，合併前核准定稿）：存檔（`save_version`）不用 `FieldCodec`；它是 net 的。存檔要從欄位生成時再看（簽名與版本的規則可以共用，wire 的穩定性要求不同）。
- **RC-NT22**（`v8-arch-gyo2-net-channels`，實作，合併前核准定稿）：`reliableWindow`、送件佇列的上限整條連線共用，不分通道（重送設定已分通道）。有點名的產品因一條通道塞滿而讓別條被拒時再分。
- **RC-NT23**（同上）：通道表在 Product 層；同一條連線上換 World 不換通道表。
- **RC-NT24**（同上）：優先度只排片的先後，沒有頻寬分配與 lightyear 的 `send_frequency`。
- **RC-NT25**（同上）：只有 GYO 自己的 `Connection`；自帶通道的 backend（replicon `channels.rs:26-28`、lightyear `RepliconChannelMap`）的對應沒有做。換 backend 時，adapter 讀同一份通道表、開同樣或更強保證的通道。
- **RC-NT26**（拿掉，修訂 2）：`NetInbox::early` 不存在了（NT-12 (7)）。
- **RC-NT27**（`v8-arch-gyo2-sync-diff`；**已修正**，`v8-arch-gyo2-diff-reset-whole`）：原本是 `DiffReset` 時伺服器把實體的確認點歸 0，用它表示「要送」。`DiffReset` 和它之前送出的 part 的確認在伺服器的同一次讀取裡一起到時，那些確認把確認點推過 Trail 的改動，那個 wire 不再是候選，整份不送；Client 的值停在 `DiffReset` 之前，直到那個元件再被寫（RC-NT19 的「一次來回修好」不成立）。Client→伺服器固定延遲、不亂序，而且那份整份沒有遺失時不出現；Client→伺服器的抖動、`DiffReset` 那個封包遺失後重送會讓它們一起到（推論，未實測），伺服器→Client 遺失那份整份時，之後到的舊確認同樣會蓋掉請求。
  - 修正：「Client 要求」本身讓那個 wire 成為候選（DI-7），拿掉確認點歸 0（使用者 2026-12-17 選 A2，HANDOFF `v8-arch-gyo2-1217-diff-reset-q1-a2`）。C8 釘住（Client→伺服器的封包逐幀少延一步，請求和它之後的確認同一步到，不依賴 seed），T20 不變；C8b 釘住 DI-7 的前提（Client 先寫確認再寫請求）。
- **RC-NT28**（`v8-arch-gyo2-world-generation-gate`，實作，合併前核准定稿）：沒有「就地跟隨」（不換 Client World、跟到新世代）。要它得清掉從舊世代收到的實體、還原被 `Replace`／刪掉的 `Placed`、回滾 World 的歷史以新世代重設（lightyear `ReplicationReceiver` 與 `Persistent`、Unity 的 prespawn）；有點名的產品要留著 Client World 時再做（宣告第 13 節）。
- **RC-NT29**（同上）：Client World 為還沒套用的結構保留的伺服器訊息（`heldMessages`）不因伺服器換 World 而清掉（已綁定的 World 不再收新世代，那些訊息仍屬於它鏡像的世代）；結構永遠到不了時一直留著，Client World 換掉時連同它一起消失、不計數（閘門之前是伺服器換 World 時清掉並計 `StaleGeneration`，通道卡 C11）。有點名的情境要逾時或計數再加。
- **RC-NT30**（同上，修訂 2 改寫）：Client World 綁定前寫的 Client 訊息（`NetReplicaState::waitingClientMessages`）沒有上限：正常的 Client 在一個來回內綁定；永遠不綁定的 Client World（被拒、作者不換）會一直留到它換掉或斷線，換掉時計 `clientMessagesLost`、斷線時計 `clientMessagesUnsent`。伺服器對沒 ready 的 Peer 不留伺服器訊息（修訂 1 的 `heldUntilAsked` 拿掉，Q3＝A：計 `serverMessagesWithheld`，作者在 `PeerReady` 補送）。連線範圍的伺服器訊息不等 ready（bevy_replicon 的獨立訊息、Unity 的 RPC 同）。有點名的情境要上限或逾時再加。
- **RC-NT31**（同上）：Client World 綁定前不送輸入，伺服器對那些 tick 照 G-6 當作沒有輸入（計數）；綁定後每 tick 照常送最近幾格；綁定前那幾個 tick 會不會因此被補上，未確認。綁定前的輸入要不要也留到綁定後送，等有點名的產品再定。
- **RC-NT32**（同上，修訂 2）：伺服器在 `ReplicateOut`（`Main`／`Last`）讀確認通道（resync 在這裡），`PeerReady` 在下一幀的 `ReceiveNet` 發：ready 比讀到 resync 晚一幀。移到 `First` 要動確認與 `DiffReset` 的讀取點，等有點名的需求再做。
- **RC-NT33**（同上，修訂 2）：沒有「延後 ready」（作者讓伺服器 World 等自己準備好才接受某個 Client World）。現在的手段是 Client 的 `NetJoin::Manual`；伺服器端的閘等有點名的產品再設計。
- **RC-NT34**（同上，修訂 2）：`DropOldFirst` 的替換在舊 World 銷毀後、新 World 換上前（`beforeSwap` 期間）沒有換上的 World：沒人 `Pump`、不公告、不送（2.1a）。`beforeSwap` 很長時，連線的存活只在換上後的第一次 `Pump` 才推進，可能逾時（宣告修訂 2 第 11 節末條）。有點名的長同步再設計。
