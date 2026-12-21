<!-- batch: v2-net-channels-research -->
# net 的通道登記機制：研究（`v8-arch-gyo2-net-channels`）

2026-12-13 新建。Owner：「任務卡」net 通道登記機制（GYO2 重建主會話開出，HANDOFF `v8-arch-gyo2-1213-net-channels-card`）。作者 Opus 5.5／high。**只研究、不改程式。** 推薦在第 5 節，要使用者決定的在第 6 節。事前宣告另一份：`../net-channels-declaration.zh-Hant.md`。

**使用者的核心**（side chat 2026-12-13，逐件看 #499 第 4 件 wire 格式時，原話依序）：
1. 「這個是多通道嗎？還是共用一路」
2. 「我在想為何不改成多通道，先買這一路明顯承擔了不同的業務。」
3. side chat 先推薦「登記後續、量到再改」，使用者回：「？？？這是機制問題。」
4. 「A，轉主會話開卡，回到第 4 件」（A＝現在開卡，先研究再寫宣告；#499 照常核准、合併，不併進來）。

所以本份研究的是**機制**：通道由誰登記、怎麼登記；不是「量到 head-of-line 才改」。

查證等級：
- **源碼**：本機 `~/Code/GitHome`，附檔名與行號，路徑從各 repo 的根算起。bevy_replicon `0.45.5`（`d80c849`，2026-11-01）、lightyear（`736e1695`，2026-11-05）、Unity Netcode for Entities `7.2.0`。三家都由主筆自己讀，沒有用子代理。
- **GYO 源碼**：`gyo2` `d5f2019de`，下面的行號都是這個版本的。#499（`claude/gyo2-sync-diff-51bbdc`，2026-12-13 仍 OPEN）另外讀了 net 的差異。
- **不參考 master**（`gyo2-no-master-algorithms-data`）：本份沒有引用 master 的網路算法、常數、數據。

---

## 0. 用遊戲講（只是例子，不是理由）

玩家 A 在撤離點把背包整個上繳（`HandInCarried`）。Match 回一則 `CarriedOut`，裡面是整份物品清單，幾 KB，要分好幾片送。同一 tick，另一個玩家 B 在 A 眼前開了門、丟了一顆手榴彈（結構更新：新實體、元件加減）。

- **現在**：`CarriedOut` 和結構更新擠在同一條「可靠、照順序」的 0 號通道。`CarriedOut` 的某一片丟了，要等重送；在它之後送出的結構更新，即使早就到了，也要排在它後面才交出。A 的畫面上，手榴彈晚一個 RTT 以上才出現。
- **改了之後**：結構更新走同步自己的通道，`CarriedOut` 走遊戲登記的通道。`CarriedOut` 丟片只讓它自己晚到；結構照常到。`CarriedOut` 仍然要等它指到的結構套用完才交給遊戲（現有的機制，第 3.3 節）。

改 net 的理由是機制：同步和產品業務是不同的業務，共用一條有序通道，一方的延遲會變成另一方的延遲；產品也不能選可靠性。這是 Engine 才補得了的地方（遊戲不能自己開通道，`NetModule.cpp:184` 直接覆蓋產品給的通道表）。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| Engine 只提供機制，替得掉的規則由作者選 | AGENTS §1-1；使用者 | 通道由產品登記；同步只留自己的 |
| ECS 相關機制以 Bevy（含生態）為主參考，偏離要寫衝突點與膠水量 | 使用者 2026-11-23（`bevy-primary-reference`） | 第 2 節以 replicon 為主 |
| transport 只用 UDP；斷線偵測與重連只在 UDP 上做，不加 TCP 雙通道 | 使用者（`udp-only-liveness`） | 通道全在 GYO 自己的 `Connection` 上（第 4.4 節） |
| 傳輸層自己做（`Connection`），`Link` 只搬 datagram | net 宣告 D-2（2026-11-22 核准） | 通道登記接到 `ConnectionSettings::channels`，不動 `Link` |
| 連線屬於 Product，World 可以被換掉而連線留著 | net 宣告 D-3、D-5、D-8 | 通道表必須在 Product 層定（第 4.1 節） |
| 伺服器訊息等它指到的結構 tick 套用完才交出（C-MS1） | net 宣告 C-MS1 | 伺服器訊息可以搬離結構的通道（第 3.3 節） |
| 機制就是壓力，不拿「沒觀測到壓力」擋機制 | 使用者 2026-12-01（`os-layer-original-intent`）；本卡原話 3 | 不用「量到再改」當觸發 |
| 建機制這一輪，保守選項會被上層蓋住 | 使用者 2026-11-15（`gyo2-mechanism-not-conservative`） | 第 4.2 節可靠性的種類 |
| #499 照常核准合併，不併進來 | 使用者 2026-12-13 原話 4 | 動工前 fetch＋merge gyo2；`DiffReset` 搬到同步的 Client 方向通道 |

---

## 2. 別家怎麼做

### 2.1 bevy_replicon（主參考）

- **同步自己的通道，兩個方向分開編號**：`RepliconChannels` 有 `server` 與 `client` 兩張表（`src/shared/backend/channels.rs:29-36`）。預設 server 兩條、client 一條（`:38-49`）：
  - `ServerChannel::Updates`（Ordered，實體對應、插入、移除、despawn）、`ServerChannel::Mutations`（Unreliable，元件的值）（`:130-150`）；
  - `ClientChannel::MutationAcks`（Ordered，確認 Mutations）（`:164-177`）。
  - 文件寫明為什麼要兩條：只用可靠的話，過期的值也會重送；只用不可靠的話，部分更新會破壞邏輯（`:93-112`）。
- **產品的訊息各開一條通道**：「Other channels are used for events, with one channel per event」（`:22-24`）。登記時給可靠性：`add_client_message::<M>(channel: Channel)`（`src/shared/message/client_message.rs:36-41`），內部 `create_client_channel(channel)` 取得新編號（`:176-179`）；伺服器方向 `create_server_channel`（`src/shared/message/server_message.rs:247-250`）。編號就是登記順序（`channels.rs:52-68`）。
- **可靠性三種**：`Unreliable`、`Unordered`（可靠無序）、`Ordered`（可靠有序）（`channels.rs:185-194`）。
- **伺服器訊息帶 tick，Client 排隊等結構**：預設每則伺服器訊息等「那個 tick 的插入、移除、despawn」都套用完才寫出（`server_message.rs:128-153`），Client 收到時 tick 比已套用的新就進佇列（`:500-513`）。`make_message_independent` 可以讓一種訊息不等（`:153`）。
- **怎麼接到 backend**：backend 讀 `RepliconChannels` 開自己的通道，「Created channels should have the defined delivery guarantee or stronger」（`channels.rs:26-28`）。收方依通道數準備佇列（`src/client.rs:109`、`src/server.rs:254`）。
- **協議 hash**：`ProtocolHasher` 收「哪一種登記＋型別名」（`src/shared/protocol.rs:82-115`、`:122-125`）。**通道的可靠性不進 hash**；靠的是「同一個 App 登記同樣的東西，通道就一樣」。

### 2.2 lightyear

- **通道是作者登記的型別，和訊息分開**：`app.add_channel::<C>(ChannelSettings{mode, priority, …}).add_direction(NetworkDirection::…)`（`crates/transport/transport/src/channel/registry.rs:269-297`、`:251-258`）。方向決定哪一端開送方、哪一端開收方（`crates/transport/transport/src/client.rs:30-43`、`server.rs:30-43`）。
- **每次送訊息時指定通道**：`MessageSender<M>::send::<C>(message)`（`crates/transport/messages/src/send.rs:99-116`）。很多種訊息可以共用一條通道。
- **可靠性六種**：`UnorderedUnreliableWithAcks`、`UnorderedUnreliable`、`SequencedUnreliable`（只收最新的）、`UnorderedReliable`、`SequencedReliable`、`OrderedReliable`（`crates/transport/transport/src/channel/builder.rs:586-604`）。通道還有 `priority`、`send_frequency`、`retry_unsent_messages`、`timeline`（`builder.rs:91-120`）。
- **Engine 自己的子系統也走同一個登記**：ping（`crates/core/sync/src/ping/plugin.rs:162-170`，UnorderedUnreliable、優先度無限大）、輸入（`crates/inputs/inputs/src/plugin.rs:31`）、複製（`crates/replication/replication/src/channels.rs:52-78`）。
- **複製已經改用 replicon**：lightyear 把 replicon 的三條通道登記成自己的通道（Updates：OrderedReliable、優先度 10；Mutations：UnorderedUnreliable、優先度 1；MutationAcks：OrderedReliable、優先度 10），用 `RepliconChannelMap` 對應編號（`channels.rs:13-41`）。這就是「replicon 的通道表怎麼接到一個 transport」的實例。
- **協議 hash**：登記通道時 hash 型別（`registry.rs:134-135`），**不 hash `mode`**；`timeline` 有測試釘住會改 hash（`builder.rs:183-195`）。握手在哪裡比對這個 hash，本機源碼裡沒有找到（未確認）。

### 2.3 Unity Netcode for Entities（7.2.0）

- **通道（pipeline）固定，不讓作者登記**：`DefaultDriverConstructor` 每個 driver 開四條：`unreliablePipeline`（UnreliableSequenced）、`reliablePipeline`、`outOfBandPipeline`（都是 ReliableSequenced）、`unreliableFragmentedPipeline`（`Runtime/Connection/DefaultDriverConstructor.cs:466-469`；用途 `NetworkDriverStore.cs:54-69`）。
- **所有一般 RPC 共用一條可靠通道**：`RpcSystem.cs:491` 一律寫進 `reliablePipeline`。
- **7.x 加了 out-of-band RPC，原因正是 head-of-line**：`IOutOfBandRpcCommand` 的說明寫「bypass congestion using standard RPCs and vice versa」「two systems communicating whose RPCs are unrelated and you don't want congestion in one to impact the other」（`Runtime/Rpc/IRpcCommand.cs:97-110`），送在 `outOfBandPipeline`（`RpcSystem.cs:499-504`）。它和一般 RPC 之間、和 snapshot 之間都不保證先後。
- Unity 的 snapshot 走不可靠通道，沒有「可靠的結構流」，所以沒有「RPC 擋住結構」的問題；它碰到的是「RPC 擋住 RPC」，補法是多開一條固定通道，而不是讓作者登記。
- **協議比對**：RPC 集合的 hash（`RpcCollectionVersion`）在握手比對（`Runtime/Connection/NetworkProtocolVersion.cs:143-147`、`NetworkStreamReceiveSystem.cs:515`）。

### 2.4 對照表

| 問題 | replicon | lightyear | Unity | GYO 現在 |
|---|---|---|---|---|
| 通道誰登記 | 同步固定；產品訊息登記時自動各開一條 | 作者登記通道（Engine 子系統也是） | 固定四條 | 固定三條（`NetModule.cpp:184`） |
| 什麼時候 | App build（Plugin） | App build（Plugin） | driver 建立時 | Product `Configure` |
| 訊息怎麼選通道 | 一種訊息＝一條，登記時給可靠性 | 送時指定通道型別 | 不能選（一般／out-of-band 兩條） | 不能選（伺服器訊息在 0 號、Client 訊息在 2 號） |
| 可靠性種類 | 3 | 6 | 固定（unreliable sequenced、reliable sequenced、fragmented） | 2（`Connection.hpp:41-47`） |
| 方向 | server／client 兩張表分開編號 | 每條通道 `add_direction` | 兩端對稱 | 兩端對稱；每條通道兩個方向各一條獨立的序號流 |
| 同步自己的通道 | S→C 2 條、C→S 1 條 | 照 replicon | snapshot 不可靠、RPC 可靠 | 0 號（S→C 結構＋伺服器訊息；C→S 確認、resync）、1 號（S→C 值；C→S 輸入） |
| 通道設定進協議 hash | 否 | 只 hash 型別與 timeline，不 hash mode | 不適用 | 否（兩端寫死一樣） |
| 伺服器訊息等結構 | 等（可設 independent） | 照 replicon | 不等 | 等（C-MS1，`Replication.cpp:1939-1947`） |

三家的共同點：**同步的通道是 net 自己的，產品業務不跟它共用**（replicon、lightyear 結構上分開；Unity 的 RPC 本來就不和 snapshot 共用）。分歧在產品通道的粒度（一種訊息一條／作者命名的通道）與可靠性的種類。

---

## 3. GYO 現狀（`gyo2` `d5f2019de`）

### 3.1 通道表

- `NetModule::Configure` 覆蓋產品給的 `options.session.transport.channels`，寫死三條：`{OrderedReliable, 1}`、`{Unreliable, 0}`、`{OrderedReliable, 0}`（`engine/modules/net/src/NetModule.cpp:182-184`）。公開常數 `kReliableChannel = 0`、`kValuesChannel = 1`、`kClientMessageChannel = 2`（`include/engine/net/NetModule.hpp:75-81`）。
- `Connection` 的每條通道在兩端各有送方與收方，兩個方向的序號流互不相干（`Connection.hpp:222-231`：`nextSendId`、`nextReceiveId` 各一）。所以 0 號的「S→C 結構」和「C→S 確認」本來就不會互相擋；會互相擋的是**同一個方向上**共用一條通道的業務。
- 兩端的通道表要一樣（`Connection.hpp:57`），但握手不比對通道表（`HandshakeFacts`，`Handshake.hpp:71-82`），因為現在兩端都寫死。

### 3.2 各種訊息走哪條（`Replication.cpp:69-72` 的 `Kind`）

| 方向 | 通道 | 訊息 | 程式 |
|---|---|---|---|
| S→C | 0 可靠有序 | `Structure`、**產品的 `ServerMessage`** | 送 `:930`、`:987`；收 `:1914-1938` |
| S→C | 1 不可靠 | `Values` | 送 `:1127`；收 `:1948` |
| C→S | 0 可靠有序 | `Confirm`、`Resync`（#499 加 `DiffReset`） | 送 `:1907`、`:2063`；收 `:227-262` |
| C→S | 1 不可靠 | `Inputs` | 送 `:2269`；收 `:2104` |
| C→S | 2 可靠有序 | **產品的 `ClientMessage`** | 送 `:2232`；收 `:2165` |
| S→C | 2 | 沒有用 | — |

問題（使用者原話 2 的「承擔了不同的業務」）：
1. **S→C 的 0 號**：產品的 `ServerMessage` 和同步的 `Structure` 共用一條有序可靠流。一則大的伺服器訊息（分片多、丟一片就要等重送）會擋住它後面的結構更新。
2. **產品不能選通道與可靠性**：Client 訊息全部共用 2 號；伺服器訊息只能可靠有序；想要「丟了就算了」（例：表情、提示音）或「可靠但不必照順序」的業務沒有地方放。
3. 背包研究早就記下「Engine 要解決：遊戲不能自己開通道」（`docs/architecture/target/v2/inventory-equipment-research.zh-Hant.md:322`，#361 Q6；存檔批宣告第 3 節引用）。存檔批（save-loadout 宣告第 16 節 S1）只把 **Client 訊息**搬到自己的 2 號通道，伺服器訊息留在 0 號。

### 3.3 伺服器訊息已經帶結構 tick

- 送：`ServerMessage` 的信封是 `kind、世代、epoch、wire、結構 tick、長度、bytes`（`Replication.cpp:982-986`）。
- 收：讀到後放進 `heldMessages`，等 `StructureApplied(requiredStructure, appliedStructureTick)` 才搬到 `readyMessages`（`:1924-1947`）。

這就是 replicon 的「伺服器訊息等結構」（2.1）。所以**伺服器訊息不需要和結構在同一條有序流上**，搬到別的通道，C-MS1 照樣成立。換世代時：任何通道上新世代的訊息都會切換世代並清掉 `heldMessages`（`Current()`，`:1829-1856`）；值通道（1 號）本來就會這樣，伺服器訊息搬走不增加新的情況。

### 3.4 協議 hash

- `NetRegistry::Hash()` 收元件、Resource、伺服器訊息（`m:`）、Client 訊息（`cm:`）、輸入的名字、順序、codec 版本（`Replication.cpp:23-47`），在 `Facts()` 放進 `HandshakeFacts::protocolHash`（`NetModule.cpp:44-46`）。
- 網路協議版本 `kNetProtocolVersion = 6`（`Handshake.hpp:33-34`）。
- #499 在 hash 加 `:diff=<version>`（只有 diff 型登記時），不升協議版本；`DiffReset = 8` 走 0 號 C→S。

### 3.5 產品的使用者（要遷移的）

`object_fps_pvp` 有 7 個登記，Client 3、伺服器 4：

| 檔案 | Client 訊息 | 伺服器訊息 |
|---|---|---|
| `games/object_fps_pvp/src/world/CarriedWire.cpp:151-156` | `HandInCarried`、`LeaveMatch` | `CarriedReceived`、`CarriedOut`、`LeftMatch` |
| `games/object_fps_pvp/src/world/ItemRequests.cpp:125-127` | `ItemRequest` | `ItemRequestResult` |

產品的 `NetProductOptions` 在 `client_main.cpp:482-485`、`match_main.cpp:328-333`；測試另有 `tests/object_fps_pvp/world/WorldTestSupport.hpp` 等 12 處。Engine 測試直接用通道常數的：`tests/common/net/ReplicationTests.cpp`、`ClientMessageTests.cpp`、`ResourceTests.cpp`、`InputTests.cpp`、`GameTestSupport.hpp`。

---

## 4. 研究要回答的五問

### 4.1 通道由誰登記、什麼時候登記；登記順序和協議 hash

**層**：通道必須在 **Product 層**定。
- 連線屬於 Product（`NetService` 在 Product 的 buffer），握手時用 `SessionSettings::transport` 建 `Connection`（`ServerHost.cpp:80-82`、`ClientSession.cpp:61-63`），伺服器換 World、Client 換 World 都可能沿用同一條連線（net 宣告 D-5、D-8）。
- 訊息是 World 層登記的（`NetEntry`）。如果像 replicon 那樣「登記訊息時自動開一條通道」，換 World 時通道表會變，連線就要重建通道，還在飛的可靠訊息沒有地方去。replicon 沒有這個問題，是因為它的 App 只有一個 World。
- 所以照 lightyear 的分法：**通道在 Product 層登記（有名字、可靠性、方向、優先度），訊息在 World 層登記時用名字選通道**。作者要「一種訊息一條」也做得到（每種訊息登記一條通道），只是由作者決定，不是 net 決定。

**登記的入口**（兩個做法，推薦 A）：
- A：`NetProductOptions::channels`（產品本來就在兩端各做一份 `NetProductOptions`，第 3.5 節）。`NetModule::Configure` 把同步自己的通道放前面、產品的接在後面，交給 `ConnectionSettings::channels`。
- B：Product 層的登記入口（例：`NetChannelEntry(productSetup).Channel(...)`），在產品的 `configure` 呼叫。`configure` 在所有 Module 的 `Configure` 之後（`Product.cpp:250-264`），連線在之後的握手才建，時間上可行；但多一個入口型別，而 A 已經夠用。

**順序與編號**：同步的通道固定在最前面（replicon 的「always reserved」，`channels.rs:86-92`）；產品的通道照登記順序接在後面，編號＝位置。兩端要登記同樣的通道、同樣的順序。

**協議 hash**：要比對。現在兩端寫死所以沒比；改成產品登記之後，兩端登記不同會讓 `Connection` 的收方把片放錯通道，錯而不報。
- 產品通道表（名字、可靠性、方向、順序）和每則訊息選的通道名都進 hash。**優先度不進**：它只決定送方怎麼排片，兩端不必一樣。
- 這一點偏離 replicon（通道不進 hash）與 lightyear（不 hash mode）。理由：GYO 的通道表是產品自己寫的資料，不是由同一份登記程式推出來的，兩端不一樣是可能發生的；膠水量是 hash 的文字多幾段。
- 同步自己的通道由協議版本守（升 7）。產品沒登記通道與訊息時，`NetRegistry::Hash()` 的文字可以不變（照 #499「沒有 diff 型登記時 hash 不變」的做法）。

### 4.2 可靠性的種類

| 種類 | replicon | lightyear | Unity | 意思 | `Connection` 要加的 |
|---|---|---|---|---|---|
| 不可靠（無序） | `Unreliable` | `UnorderedUnreliable` | （fragmented） | 最多一次、不保證順序 | 已有 |
| 不可靠序列 | — | `SequencedUnreliable` | `UnreliableSequenced`（預設的不可靠） | 最多一次，比已交出的舊就丟 | 收方記最新 id，舊的丟並計數 |
| 可靠無序 | `Unordered` | `UnorderedReliable` | — | 恰好一次、到了就交出 | 收方用現有的窗去重，到齊就交出，不等缺號 |
| 可靠序列 | — | `SequencedReliable` | — | 重送到被確認，但收方只交比已交出新的 | 可靠的送方＋序列的收方 |
| 可靠有序 | `Ordered` | `OrderedReliable` | `ReliableSequenced` | 恰好一次、照順序 | 已有 |
| 不可靠＋送達通知 | — | `UnorderedUnreliableWithAcks` | — | 不可靠，但送方知道哪則被收到 | 要給送方回報的 API；GYO 的同步已經用確認訊息做同一件事 |

選項：
- **A：維持兩種**。最小，但產品的「可靠但不必照順序」沒有地方放，同一條通道上的產品業務還是會互相擋。
- **B：replicon 的三種**（加可靠無序）。Bevy 主參考的集合。
- **C：B＋兩種序列**（共五種，不含 `WithAcks`）。Unity 的預設不可靠通道就是序列的；「只要最新」的業務（例：狀態型的提示）如果沒有，作者會在訊息裡自己帶 tick、自己丟舊的——就是機制被上層蓋住（前提表第 8 列）。
- 不收 `UnorderedUnreliableWithAcks`：它是 lightyear 給「自己做確認」的子系統用的，GYO 的同步用確認訊息（`Confirm`）做這件事，沒有對應的使用者，而且要多一個回報 API。

推薦 **C**（第 6 節 Q1 交使用者定）。`Connection` 的改動集中在收方的交出規則，送方只有「可靠／不可靠」兩種行為，不碰標頭與 wire。

### 4.3 同步自己要幾條通道，兩個方向怎麼分

同步自己有四條流（第 3.2 節）：S→C 的結構（可靠有序）、S→C 的值（不可靠）、C→S 的確認類（`Confirm`、`Resync`、#499 的 `DiffReset`，可靠有序，彼此的先後有意義）、C→S 的輸入（不可靠）。

- **A：四條單向通道**（推薦）。`Structure`（S→C，可靠有序）、`Values`（S→C，不可靠）、`Confirm`（C→S，可靠有序：`Confirm`、`Resync`、`DiffReset`）、`Inputs`（C→S，不可靠）。每條只用一個方向，名字就是它的業務；對應 replicon 的 `Updates`、`Mutations`、`MutationAcks`，多一條輸入（replicon 不管輸入，GYO 的 net 管，NT-1 (4)）。另一個方向的那一半不用，代價是每條通道一份空的收方狀態。
- **B：兩條雙向通道**（現在的 0、1 號拿掉產品訊息）。最少改動；但一條通道在兩個方向承擔不同的業務（S→C 結構、C→S 確認），正是使用者原話 2 指的「一路承擔不同業務」，只是方向不同所以不互擋。
- 優先度照現在：可靠的兩條 1、不可靠的兩條 0。lightyear 給輸入與 ping 最高優先度，但 GYO 的優先度只決定一個封包裡片的先後，每次 `Collect` 所有到期的片都會送出（`Connection.hpp:162-164`），不會餓死，所以不調。

**兩條本卡必須守的不變式**（主會話 2026-12-13 補 brief；使用者看 #499 第 5 件「讀不完就不確認」時問「如果改成多通道之後，會不會有影響」，同意分析）。「讀不完就不確認」本身不受通道數影響；會受影響的是通道之間沒有先後保證：
1. **同一個（實體, wire）的差分固定走同一條通道**：拆到兩條會亂序到達，Client 的基準套不上，一直重送或觸發 `DiffReset`；要拆就得每條通道各一個游標，等於改 #499 的 DI-4，要先問使用者。replicon 的值全走 `Mutations` 一條（`channels.rs:135-140`）。4.3 A 的 `Values` 一條滿足它。
2. **`Confirm` 和 `DiffReset` 留在同一條有序可靠通道**：分開的話，伺服器可能先收到 `DiffReset` 再收到它之前的舊確認，游標被推回去；要分開，確認就要帶序號或世代。replicon 的確認只走 `MutationAcks` 一條（`channels.rs:164-169`）。4.3 A 的 `Confirm` 一條滿足它。

產品訊息搬出 0 號通道，不影響這兩條。宣告寫成 NT-12 (5)、(6)，由測試 C7、C8 守。

**方向是通道的屬性**（lightyear `add_direction`）。產品通道也有方向：`ServerToClient`、`ClientToServer`、`Both`。訊息選的通道方向不含它的方向，就是登記錯了，在 World 的 Check 報（新 NT-E 代號），不在送的時候擋。

### 4.4 怎麼接到 transport adapter

- GYO 的外部 adapter 是 `Link`（UDP 的 `UdpLink`、測試的 `MemoryLink`），只搬 datagram，不認得通道（`Link.hpp:11`）。通道在 GYO 自己的 `Connection`（net 宣告 D-2）。所以登記的路徑是：產品的通道表 → `NetModule::Configure` 組成 `ConnectionSettings::channels`（同步的在前）→ `ServerHost`／`ClientSession` 建 `Connection`。**`Link` 不改。**
- 如果以後換成自帶通道的 backend（例：平台的 P2P socket），adapter 照 replicon 的契約對應：讀通道表，開「同樣或更強的保證」的通道（replicon `channels.rs:26-28`），用一張表對編號（lightyear `RepliconChannelMap`，`channels.rs:22-41`）。本卡不做，只讓通道表是一份資料，這條路就是通的。
- 斷線偵測與重連只看 UDP 上的資料流與 keepalive（`udp-only-liveness`），和通道數無關，不動。

### 4.5 現有產品訊息怎麼遷移

- 7 個登記改成帶通道名（第 3.5 節）。`object_fps_pvp` 在兩端共用的地方定一份通道表（例：`world/NetChannels`），`client_main.cpp`、`match_main.cpp`、測試的 `WorldTestSupport.hpp` 都用它。
- **保持現在的行為**：一條 `Both` 方向、可靠有序的遊戲通道（名字實作時定），7 個訊息都走它。這樣同一個方向上遊戲訊息彼此的先後和現在一樣（例：Client 先 `HandInCarried` 再 `LeaveMatch`，Match 照這個順序收；若拆成兩條通道，`LeaveMatch` 可能先到，玩家先被移走，上繳就失敗）。唯一的改變是不再排在結構後面——由 C-MS1 的等待補上。
- 要不要按業務拆通道、要不要改可靠性，是遊戲的決定，不在本卡。

---

## 5. 推薦（交宣告照這個寫）

1. **通道在 Product 層登記**：`NetProductOptions::channels`（名字、可靠性、方向、優先度）。同步的四條固定在最前面（4.3 A），產品的照順序接在後面。
2. **訊息在 World 層用名字選通道**：`ServerMessage`、`ClientMessage` 多一個必填的通道名；replicon 與 lightyear 都要求作者明寫通道（或可靠性），不設預設。找不到通道、方向不合，在 `NetModule::Check` 報。
3. **同步只留自己的四條**：`Structure`、`Values`、`Confirm`、`Inputs`（值與差分只走 `Values` 一條；`Confirm`、`Resync`、`DiffReset` 同在 `Confirm` 一條，4.3 的兩條不變式）；拿掉 `kClientMessageChannel`；`ServerMessage` 離開結構的通道，靠現有的結構 tick 等待（3.3）。
4. **可靠性五種**（4.2 C，第 6 節 Q1）。
5. **協議**：`kNetProtocolVersion` 6 → 7；產品的通道表與每則訊息的通道名進協議 hash，優先度不進；沒登記產品通道與訊息時 hash 文字不變。
6. **`Link` 不改**；`Connection` 只改收方的交出規則（新種類）。
7. **遷移**：`object_fps_pvp` 一條 `Both` 可靠有序的遊戲通道，7 個訊息都走它，行為不變。

### 5.1 給〈機制層總覽〉的一列（由主會話決定是否補進 `rebuild-batch-plan.zh-Hant.md`）

| 機制 | 現況 | 本卡之後 |
|---|---|---|
| net 的通道 | 寫死三條；產品訊息和同步共用、不能選可靠性 | 同步固定四條單向；產品在 Product 層登記通道（五種可靠性、方向、優先度），訊息登記時選通道；通道表進協議 hash |

---

## 6. 要使用者決定的問題

**Q1：可靠性要幾種？**
- **A**：維持兩種（不可靠、可靠有序）。
- **B**：replicon 的三種（加可靠無序）。
- **C**：五種（B＋不可靠序列、可靠序列）〔推薦〕。
- 機制：種類是通道的屬性，送方只有「重送／不重送」兩種行為，差別都在收方怎麼交出（4.2 表）。
- 取捨：B 是主參考的集合，C 多兩種是 lightyear 與 Unity 有、replicon 沒有的。少了序列，「只要最新」的業務會由作者在訊息裡自己帶 tick 丟舊的（前提表第 8 列）。C 比 B 多約 3 h（`Connection` 的兩種收方規則、各自的測試與突變）。
- 證據：replicon `channels.rs:185-194`；lightyear `builder.rs:586-604`；Unity `DefaultDriverConstructor.cs:466`（預設不可靠就是序列的）。

其他的（層、入口、同步通道的形、方向、協議 hash、遷移）照源碼與既有決定自己判了，理由在第 4 節；推翻的話在宣告核准時指出。

---

## 7. 〈後續小事〉裡等這張卡的列（照〈開卡 brief 的固定項〉判）

| 列 | 判定 | 理由 |
|---|---|---|
| 「`Sha256` 改成從位元組版 `Sha256Digest` 出 hex 後，net 的 `Handshake.cpp:95` …仍自己轉 hex」（觸發：下一個碰 net 的批） | **這次做** | 本卡改 `Handshake.hpp` 的協議版本；`ChallengeOf` 直接取 `Sha256Digest` 的前 8 bytes，值不變，有測試守 |
| 「net 結構更新帶全部複製元件…是否有意未查」（觸發：下次動 net 複製的卡） | **不做** | 本卡只動訊息走哪條通道，不動結構更新的內容；觸發條件維持「下次動 `Replication.cpp` 結構更新內容的卡」 |

---

## 8. 未查、未確認

- lightyear 的通道 hash 在握手的哪裡比對，本機源碼沒找到。
- Unity 的使用者能不能換掉 `DefaultDriverConstructor` 而讓 RPC 走自訂 pipeline：`RpcSystem.cs:491` 寫死 `reliablePipeline`，看起來不能，但沒有讀完 driver 換掉的路徑。
- 沒有量測 head-of-line 的實際延遲。這是機制問題（原話 3），不用量測決定要不要做；宣告的測試用「丟掉產品通道的片時結構照常套用」證明機制（先寫會失敗的測試）。

---

## 修訂 1（2026-12-13）：宣告的敵對式檢查帶回來的研究結論

宣告（`../net-channels-declaration.zh-Hant.md`）的敵對式檢查（Opus／high，只給宣告與使用者原話）指出幾件屬於研究層的事，結論改在這裡，細節在宣告修訂 1：

- **第 6 節多兩題**：
  - Q2：伺服器訊息能不能登記成「不等結構」（replicon `make_message_independent`，`server_message.rs:128-153`，進 hash `protocol.rs:112-115`）。拆通道後結構丟片時，所有伺服器訊息都要等，包括不指向實體的；原本把它寫成「有需求再做」，是用需求當機制的觸發，改成交使用者，推薦本卡做。
  - Q3：`object_fps_pvp` 的 7 個訊息。第 4.5 節原本推薦「一條通道、行為不變」，是在遊戲層重現「一條路承擔不同業務」；改成交使用者，推薦按業務兩條（撤離與比賽流程一條、物品請求一條）。
- **每條通道各自的重送設定**（lightyear `ReliableSettings`，`builder.rs:586-620`）：本卡做，只影響送方、不進 hash。`reliableWindow` 與佇列上限仍整條連線共用。
- **協議 hash 要多收傳輸的 wire 設定**（mtu、`maxMessageBytes`、`reliableWindow`）：不一致時 `Connection` 拒收整個 datagram、一直重送，錯而不報（`Connection.cpp:62-69`、`:273-284`）。第 4.1 節「通道表進 hash」的理由同樣適用。
- **第 3.3 節的修正**：「伺服器訊息搬到別的通道，C-MS1 照樣成立」要加兩個條件。
  1. 結構被拒送時，訊息帶的是舊的結構 tick（`Replication.cpp:952-956`、`:985`），拆通道後會比它要的結構早交出 → 所需結構改成本 tick。
  2. 換世代時清掉的保留訊息要計數（`:1849`）。現在的等待分支實際上用不到，拆通道後才第一次承重。
- **既有缺陷**：Client World 替換後第一幀、和 `Resync` 同時到的 Client 訊息被當成 `StaleEpoch` 丟掉（`:2180-2183` 在 First，`ReadClient` 在 Last）。不同通道之間本來就沒有先後，所以在本卡修：比 ledger 新的 epoch 先保留。
