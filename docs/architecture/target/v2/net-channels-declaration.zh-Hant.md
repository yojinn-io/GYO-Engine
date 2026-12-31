<!-- batch: old-architecture-target-v2 -->
# 事前宣告：net 的通道登記機制（`v8-arch-gyo2-net-channels`）

2026-12-13 新建（修訂 1：敵對式檢查的意見；修訂 2：Q3 的先後依賴調查；核准後補記：純淨 Code Review 12-13 改 Opus、12-16 改回 Fable）。Owner：net Module（GYO2 主會話開出的「任務卡」net 通道登記機制）。**狀態：待動工前核准；核准後先不動工（見下）。** 作者 Opus 5.5／high。上段：改 wire、協議 hash、net 的公開介面。

- 開卡：HANDOFF `v8-arch-gyo2-1213-net-channels-card`（使用者 2026-12-13 side chat 決定，主會話「開 net 通道卡」）。
- 研究頁：`research/net-channels-research.zh-Hant.md`（`7908c080e` 起）。本份照它第 5 節的推薦寫；Q1〜Q3 未定前照推薦寫，選別的時的刪減寫在第 10 節。
- 讀的程式：`gyo2` `d5f2019de`；#499（`claude/gyo2-sync-diff-51bbdc` `fd4d2518c`，仍 OPEN）讀了 net 的差異。沒特別寫的行號都是 `d5f2019de` 的。
- **不參考 master**（`gyo2-no-master-algorithms-data`）：沒有引用 master 的網路算法、常數、數據。
- **#499**（主會話 2026-12-13 更正 brief）：使用者決定 #499 先不合併，等本卡與寫入偵測卡（`v8-arch-gyo2-diff-write-detection`）都出結論再整份重看。本宣告以 #499 分支為準；會動到 #499 的地方與要重看的決定在第 4.14 節。**核准後先不動工**：實作建在哪個基礎上，由主會話看完兩張卡的結論再定（第 5 節 S0）。

**使用者原話**（side chat 2026-12-13）：「這個是多通道嗎？還是共用一路」「我在想為何不改成多通道，先買這一路明顯承擔了不同的業務。」；side chat 推薦「登記後續、量到再改」後：「？？？這是機制問題。」；「A，轉主會話開卡，回到第 4 件」。

**主會話補 brief**（2026-12-13，接 `v8-arch-gyo2-1213-net-channels-card`）：使用者看 #499 第 5 件「讀不完就不確認」時問「這裡有一個情況，如果改成多通道之後，會不會有影響。」，看完分析後「同意，轉主會話，第 5 件核准，下一件」。由此加兩條本卡必須守的不變式（第 4.9 節 NT-12 (5)、(6)）。

**修訂紀錄**
- 初版。
- 修訂 1（同日，送出前）：敵對式檢查（Opus／high 子代理，只給本宣告與使用者原話；可讀源碼與參考實作）。blocker 2、should 9、nit 10，**全部採納**（修正寫法或改設計）：
  - B1：結構被拒送時，伺服器訊息帶的是舊結構 tick，拆通道後會比它要的結構早交出 → 4.5 的「所需結構」規則＋C9。
  - B2：「不等結構的伺服器訊息」（replicon independent）原本寫成「有需求再做」，是機制問題用需求當觸發 → 改列 Q2（推薦本卡做）。
  - S3 換世代時 `heldMessages` 靜默清掉 → 計數（4.10、C11）。S4 Client World 替換後第一幀，和 `Resync` 同時到的 Client 訊息被當成 `StaleEpoch` 丟掉（既有缺陷；拆通道後兩者本來就沒有先後）→ 比 ledger 新的 epoch 先保留（4.5、C10）。S5 送方也要改 → 4.2 列出。S6 加 C2b（產品通道互不擋）。S7 C6 改成確定性的。S8 第 8 節補檔。S9 mtu、`maxMessageBytes`、`reliableWindow` 不一致時錯而不報 → 進協議 hash（4.6）。S10 遊戲的拆法 → 列 Q3。S11 每條通道各自的重送設定 → 本卡做（4.2）。
  - nit：行號、可靠無序的先後寫法、沒用的半邊不計數的寫法、NT-E8 連帶 NT-E1、replicon 的描述與「通道名必填」的理由、C1 反方向也丟包、`nch-seq-reliable-not-acked` 改寫、C2 的篩選編號、既有突變列出 id、交出時間沒有上限的語意。
  - 估時 38 h → 50 h（Q2＝A、Q3＝B）。
- 修訂 2（同日）：主會話轉來「Q3 選 B 的代價只寫了一種，查遊戲程式還有沒有其他依賴先後的地方」。查了兩端 7 個訊息的收送與 System 順序，結論：除了 `LeaveMatch` 那一處沒有別的；那一處的「沒有玩家」今天同幀到時就會出現，B 不增加新結果。逐處寫在第 10 節 Q3 的表，4.8 改引用它。估時不變。

---

## 0. 用遊戲講（只是例子，不是理由）

玩家 A 上繳背包，Match 回一則幾 KB 的 `CarriedOut`，分好幾片。同一 tick，B 在 A 眼前丟了一顆手榴彈（結構更新）。

- **現在**：兩者擠在同一條可靠有序的 0 號通道。`CarriedOut` 丟一片，後面的結構更新就算早到了也要等它重送完才交出，手榴彈晚出現。
- **本份做完**：
  - 結構走同步自己的 `Structure` 通道，`CarriedOut` 走遊戲登記的通道。`CarriedOut` 丟片只讓它自己晚到；它仍等自己指到的結構套用完才交給遊戲（C-MS1）。
  - 反過來，結構丟片時，要等結構的伺服器訊息照樣等（這是對的：它指到的實體還沒到）；作者登記成「不等結構」的訊息（例：聊天，Q2）不等。
  - 產品自己的兩條通道之間也互不擋（例：物品請求的結果和上繳的結果）。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| Engine 只提供機制，規則由作者選 | AGENTS §1-1；使用者 | 產品登記通道、選可靠性與重送設定（4.1、4.2）；訊息選要不要等結構（Q2） |
| ECS 相關機制以 Bevy 為主參考 | 使用者 2026-11-23 | 同步通道照 replicon 的分法（4.3）；偏離列在 2.3 |
| 機制就是壓力；建機制這一輪不選保守的 | 使用者 2026-12-01、2026-11-15；本卡原話 3 | 不以量測或「有需求再做」當機制的觸發；Q1、Q2 的推薦 |
| transport 只用 UDP；存活與重連只在 UDP | 使用者（`udp-only-liveness`） | `Link` 不改；不加 TCP |
| 傳輸層自己做，`Link` 只搬 datagram | net 宣告 D-2 | 通道登記接到 `ConnectionSettings::channels`（4.7） |
| 連線屬於 Product，換 World 時連線可以留著 | net 宣告 D-3、D-5、D-8 | 通道表在 Product 層（4.1）；RC-NT22 |
| 伺服器訊息等它指到的結構 tick（C-MS1） | net 宣告 C-MS1 | 伺服器訊息搬離結構通道（4.5）。**現在等待的分支實際上用不到**（同一條有序流保證 Pop 時結構已套用）；拆通道後它第一次承重，所以 4.5 補了拒送、換世代的規則 |
| 誤用不加守衛，守衛只守寫明的契約 | 使用者 2026-11-21 | 只在 Check 報「登記錯」（4.4）；沒用的半邊不檢查（4.3） |
| 誤差只告訴外面發生了什麼 | AGENTS §1-9；使用者 2026-11-20 | 新的丟棄都計數（4.10） |

---

## 2. 參考實作

### 2.1 bevy_replicon（主參考）

- 同步固定三條，方向分開編號：`ServerChannel::{Updates (Ordered), Mutations (Unreliable)}`、`ClientChannel::MutationAcks (Ordered)`（`src/shared/backend/channels.rs:38-49`、`:130-177`）。
- 產品訊息一種一條通道，由 replicon 自動開，作者只給可靠性（`channels.rs:22-24`、`:52-68`；`client_message.rs:36-41`、`:176-179`；`server_message.rs:247-250`）。
- 可靠性三種（`channels.rs:185-194`）。
- 伺服器訊息帶 tick，Client 排隊等結構；`make_message_independent` 讓一種訊息不等，並進協議 hash（`server_message.rs:128-153`、`:347-357`、`:500-513`；`src/shared/protocol.rs:112-115`）。
- backend 開「同樣或更強保證」的通道（`channels.rs:26-28`）。

### 2.2 lightyear（第二家）

- 通道是作者登記的型別，有方向、優先度、每條通道一份 `ReliableSettings`（`rtt_resend_factor`、`rtt_resend_min_delay`）；訊息送時選通道（`crates/transport/transport/src/channel/registry.rs:251-297`；`channel/builder.rs:91-120`、`:586-620`；`crates/transport/messages/src/send.rs:99-116`）。
- 可靠性六種（`channel/builder.rs:586-604`）。
- Engine 自己的子系統也走同一個登記；複製用 replicon 的三條，以 `RepliconChannelMap` 對到自己的通道（`crates/replication/replication/src/channels.rs:13-78`）。

### 2.3 和參考的偏離（每條附理由與膠水量）

| 偏離 | 參考 | 理由 | 膠水量 |
|---|---|---|---|
| 產品通道在 Product 層由作者命名，訊息用名字選；不是「一種訊息自動開一條」 | replicon 自動開；lightyear 作者登記 | GYO 的連線活過 World 替換，訊息卻是 World 登記的；照 replicon 做，換 World 就要換通道表。作者要一種一條，就登記一條（研究頁 4.1） | 名字查表、Check 一個報告 |
| 訊息的通道名必填，沒有預設 | replicon 必填可靠性；lightyear 送時必填通道 | 預設通道等於 net 替作者決定「哪些業務共用一條路」，又回到使用者指出的問題；明寫只是一個字串 | 無 |
| 同步多一條 C→S 的 `Inputs` | replicon 不管輸入 | GYO 的 net 收送輸入（NT-1 (4)） | 無（已有，只是換編號） |
| 通道表（名字、種類、方向、順序）與傳輸的 wire 設定（mtu、`maxMessageBytes`、`reliableWindow`）進協議 hash | replicon 不 hash 通道；lightyear 不 hash mode | 這些是兩端各寫一份的資料，可能不一樣；不一樣時 `Connection` 錯而不報（拒收整個 datagram、一直重送） | hash 文字多幾段 |
| 可靠性五種（Q1 推薦 C） | replicon 3、lightyear 6 | 研究頁 4.2；不收 `UnorderedUnreliableWithAcks`（沒有對應的使用者，GYO 的同步用 `Confirm` 做同一件事） | `Connection` 送方與收方，4.2 列出 |
| 結構被拒送時，伺服器訊息改要「本 tick」的結構 | replicon 的 backend 不拒送 | GYO 的 `Connection::Send` 會因佇列滿拒收（`Connection.cpp:157`），拆通道後結構與訊息的佇列各算各的 | 一個條件 |
| 優先度只排片的先後，不做頻寬分配、`send_frequency` | lightyear 有 | GYO 每次 `Collect` 送出所有到期的片（`Connection.hpp:162-164`）；頻寬是另一個機制（RC-NT23） | 無 |

---

## 3. 現況：本份要接的點

- 通道表寫死在 `NetModule::Configure`（`src/NetModule.cpp:182-184`），覆蓋產品給的 `options.session.transport.channels`；常數 `kReliableChannel`、`kValuesChannel`、`kClientMessageChannel`（`include/engine/net/NetModule.hpp:75-81`）。
- 各訊息的通道（`src/Replication.cpp:69-72`）：
  - S→C 0 號：`Structure`（送 `:930`，拒送時 `lastStructureTick` 不前進 `:952-956`）、產品 `ServerMessage`（送 `:978-990`，帶 `StructureOnWire(ledger.lastStructureTick)`）；Client 收 `:1914-1938`。
  - S→C 1 號：`Values`（`:1127`、`:1948`）。
  - C→S 0 號：`Confirm`、`Resync`（送 `:1907`、`:2063`；伺服器收 `ReadClient` `:225-262`，在 Last 的 `ReplicateOut` 裡呼叫 `:776`）；#499 加 `DiffReset`。
  - C→S 1 號：`Inputs`（`:2269`、`:2104`）。
  - C→S 2 號：產品 `ClientMessage`（`:2232`；伺服器在 First 的 `ReceiveClientMessages` 收 `:2165`，epoch 要等於 `ledger.epoch` `:2180-2183`）。
- 伺服器訊息帶結構 tick，Client 放 `heldMessages` 等結構（`:982-986`、`:1924-1947`）；換世代時 `Current()` 清掉 `heldMessages`，不計數（`:1849`）。
- 協議 hash：`NetRegistry::Hash()`（`:23-47`），`Facts()` 放進握手（`NetModule.cpp:44-46`）；協議版本 6（`Handshake.hpp:33-34`）。
- 可靠性兩種（`Connection.hpp:39-45`）。`OrderedReliable` 寫死的地方：送方 `Connection.cpp:166-170`（只有可靠或分片的才有序號）、`:229-232`（`Acknowledge` 只對有序可靠彈出 `outgoing`）、`:468-470`、`:498-503`（`Collect` 判斷要不要重送）；收方 `:133`、`:306-340`、`:410`、`:528`。重送延遲整條連線一個 `resendMinDelay`（`Connection.hpp:59-61`）。
- 產品使用者：`object_fps_pvp` 7 個（`CarriedWire.cpp:151-156`、`ItemRequests.cpp:125-127`）。

---

## 4. 設計

### 4.1 Product 層：通道表

`NetService.hpp`：

```cpp
enum class ChannelDirection : std::uint8_t { ServerToClient = 1, ClientToServer, Both };

// One of the product's channels (NetProductOptions::channels): after the net Module's own, in this order.
struct NetChannel final {
    std::string name;
    ChannelKind kind = ChannelKind::OrderedReliable;
    ChannelDirection direction = ChannelDirection::Both;
    std::int32_t priority = 0;
    // The reliable kinds: resend after max(resendFactor x RTT, resendMinDelay) (lightyear ReliableSettings).
    float resendFactor = 1.5f;
    NetTime resendMinDelay{0};
};

struct NetProductOptions final {
    ...
    // The product's channels. Both ends list the same ones in the same order (the protocol hash compares them).
    std::vector<NetChannel> channels;
};
```

- `NetModule::Configure`：`session.transport.channels` ＝ 同步的四條（4.3）＋ `options.channels` 照順序。產品給的 `session.transport.channels` 照舊被覆蓋（它是 net 的）。
- 通道表不能用：名字空的、重名、總數超過 255 → `setup.Report("NT-E8", …)`，不建 `NetService`（照 NT-E4 的做法）。這時每個有 net 角色的 World 也會連帶報 `NT-E1`（「Product 沒有 net 設定」）；`NT-E1` 的訊息改成「沒有 net 設定，或 net 設定被 NT-E4／NT-E8 拒絕」。
- `NetService::ChannelIndex(std::string_view name) -> std::optional<std::size_t>`：產品通道的編號（測試與 `NetEntry` 用）。

### 4.2 可靠性與重送設定（`Connection`；Q1＝C 時五種）

`ChannelKind` 加三種，舊的兩個值不變。種類不上 wire（只進 hash 的文字）。

| 種類 | 送方 | 收方交出的規則 |
|---|---|---|
| `Unreliable`（1，已有） | 不重送 | 到了就交（分片全到才交） |
| `OrderedReliable`（2，已有） | 重送到被確認 | 照順序，缺號就等 |
| `UnorderedReliable`（3） | 重送到被確認 | 每則到齊就交，不等缺號；窗內去重（重複的計 `DuplicateMessage`） |
| `SequencedUnreliable`（4） | 不重送；**每則都有序號**（現在不可靠、未分片的 id 是 0） | 比已交出的最新那則舊，就丟 |
| `SequencedReliable`（5） | 重送到被確認 | 比已交出的最新那則舊，就丟；那片照樣算收到（封包照樣確認），送方停止重送 |

- **送方要改的**：`Send` 給序列的每則序號（`Connection.cpp:166-170`）；`Acknowledge` 對三種可靠的都彈出 `outgoing`（`:229-232`），否則送方的窗滿了就卡死、`PendingPieces` 不歸零；`Collect` 的 `reliable` 判斷（`:468-470`、`:498-503`）。用一個 `IsReliable(kind)`、`IsSequenced(kind)` 取代散在各處的 `== OrderedReliable`。
- **收方要改的**：`:133`、`:306-340`、`:410`、`:528`，照上表。
- **每條通道的重送設定**：`ChannelSettings` 多 `resendFactor`、`resendMinDelay`（照 lightyear `ReliableSettings`）；`ConnectionSettings::resendMinDelay` 拿掉，改由每條通道給。只影響送方，不進 hash。同步的四條用現在的值（1.5、0）。
- 新的丟棄理由 `DropReason::Superseded`（單位：片；比已交出的舊而丟）。`kDropReasonCount` 11 → 12，`Peer::drops`、`ChannelStats::piecesDropped` 隨之變長。
- 片的守恆（net 頁第 5 節）照舊成立：交出的片＋各理由丟的片＝送出的片＋注入重複的片－注入掉包的片。
- 序列的「新舊」用通道內訊息序號（u16，`SequenceNewer`）。可靠的三種共用 `reliableWindow`：超出窗的片照舊拒收不確認（`ReliableWindowFull`）。

### 4.3 同步自己的四條通道（net 的，固定在最前面）

`NetModule.hpp`（取代三個舊常數）：

| 編號 | 常數 | 方向 | 種類 | 優先度 | 訊息 |
|---|---|---|---|---|---|
| 0 | `kStructureChannel` | S→C | `OrderedReliable` | 1 | `Structure` |
| 1 | `kValuesChannel` | S→C | `Unreliable` | 0 | `Values` |
| 2 | `kConfirmChannel` | C→S | `OrderedReliable` | 1 | `Confirm`、`Resync`、`DiffReset` |
| 3 | `kInputsChannel` | C→S | `Unreliable` | 0 | `Inputs` |
| 4〜 | `kFirstProductChannel = 4` | 產品定 | 產品定 | 產品定 | 產品的 `ServerMessage`、`ClientMessage` |

- 對應 replicon 的 `Updates`、`Mutations`、`MutationAcks`，多一條輸入。`kClientMessageChannel` 拿掉。
- **值只有一條**：所有值的 part（含 #499 的差分操作與整份）都走 `kValuesChannel`。同一個（實體, wire）的差分拆到兩條通道會亂序到達，Client 的基準套不上，結果是一直重送或觸發 `DiffReset`；要拆就得每條通道各一個游標，等於改 #499 的 DI-4，要先問使用者（NT-12 (5)）。replicon 的值也全走一條 `Mutations`（`channels.rs:135-140`）。
- **確認類同一條**：`Confirm`、`Resync`、`DiffReset` 都在 `kConfirmChannel`（可靠有序）。分開的話，伺服器可能先收到 `DiffReset`，再收到它之前的舊確認，游標被推回去；`Resync` 之後的確認帶新的 epoch，也要排在 `Resync` 後面。要分開，訊息就要帶序號或世代讓伺服器丟過時的確認（NT-12 (6)）。replicon 的確認只走 `MutationAcks` 一條（`channels.rs:164-169`）。
- **Client 訊息和 `Resync` 之間沒有先後**（不同通道）：由 4.5 的「比 ledger 新的 epoch 先保留」處理，不靠通道。
- 同步的四條，在用的那個方向上只收上表的訊息，別的種類計 `Malformed`。每條另一個方向的那一半（以及只有一個方向的產品通道的另一半）沒有人讀：對方送進去的片會堆到收件上限、可靠的片之後會讓整個 datagram 被拒（`ReliableWindowFull`）。那是誤用，不加檢查。

### 4.4 World 層：訊息選通道

`Replication.hpp`：

```cpp
template <class M>
void ServerMessage(std::string name, std::string channel, Codec<M> codec,
                   std::function<std::optional<Kernel::EntityId>(const M&)> recipient = {});
template <class M>
void ClientMessage(std::string name, std::string channel, Codec<M> codec);
```

- 通道名必填，沒有預設（理由見 2.3）。
- Q2＝A 時，伺服器訊息另有「不等結構」的登記（形式實作時定：一個選項或 `NetEntry::Independent<M>()`），進協議 hash（replicon 同）。
- `MessageEntryBase` 多 `channel`（名字）與 `channelIndex`。`NetEntry` 登記時從 `setup.ProductBuffer().Find<NetService>()` 查編號；查不到就留空。
- `NetModule::Check` 報 `NT-E7`：訊息的通道不在產品的通道表裡，或通道的方向不含訊息的方向（伺服器訊息要 `ServerToClient`／`Both`，Client 訊息要 `ClientToServer`／`Both`）。送與收的時候不再檢查。
- 一條產品通道可以放很多種訊息（wire id 在信封裡，照舊）；伺服器訊息與 Client 訊息可以共用一條 `Both` 通道（兩個方向是不同的序號流）。

### 4.5 送與收

- **伺服器送** `ServerMessage`：`connection->Send(entry.channelIndex, …)`；信封不變（kind 3、世代、epoch、wire、所需結構、長度、bytes）。`OutgoingServerMessage` 多帶通道編號。拒收照舊計 `reliableRejected`。
  - **所需結構**（B1）：這一幀這個 Peer 的結構更新被拒送時，所需結構＝本 tick（`StructureOnWire(tick)`）；被拒的改變留在帳本上，之後一定以更新的 tick 重送（現在的做法）。否則照舊＝`lastStructureTick`。`Resync` 之後 `lastStructureTick` 是空的：同一幀的結構先送（`ReplicateOut` 的順序），送成功就有值；被拒就照上一句。
  - Q2＝A 時，不等結構的訊息所需結構寫 0（「不需要」）。
- **Client 收**：`ApplyReplication` 先讀 `kStructureChannel`（只收 `Structure`），再讀每條方向含 S→C 的產品通道（只收 `ServerMessage`，放 `heldMessages`），最後照舊把結構已套用的搬到 `readyMessages`。訊息 wire id 登記的通道不是它到的那條，計 `Malformed`。
  - 換世代時清掉的 `heldMessages` 每則計 `StaleGeneration`（S3）。
- **Client 送** `ClientMessage`：`Send(entry.channelIndex, …)`，信封不變。
- **伺服器收**：`ReadClient` 讀 `kConfirmChannel`；`ReceiveInputs` 讀 `kInputsChannel`；`ReceiveClientMessages` 讀每條方向含 C→S 的產品通道，wire id 登記的通道不符計 `Malformed`。
  - **epoch**（S4）：比 `ledger.epoch` 舊的計 `StaleEpoch`（照舊）；**比它新的先放在 `NetInbox` 這個 Peer 的保留區**，等 `ReadClient` 讀到 `Resync`、ledger 前進到那個 epoch 後的下一次 `ReceiveClientMessages` 交出。Peer 斷線時保留的丟掉並計數。
- **交出的時間**：伺服器訊息交出時，它要的結構一定已套用，但之後的結構可能也已套用（實體可能已經 despawn）。拆通道後兩者的間隔沒有上限（replicon 同）；遊戲處理訊息時要能處理指到的實體已經不在（例：`CarriedOut` 指到的 peer）。寫進 net 頁第 8 節。
- 序列與不可靠的產品通道：伺服器訊息丟了就沒有；到了照樣等結構。可靠無序與不可靠：訊息之間不保證先後（`heldMessages` 照到達順序放行）。

### 4.6 wire 與協議

- 標頭、片的格式不變（通道編號本來就是 u8）。
- `kNetProtocolVersion` 6 → 7：通道表的編號與用途變了（伺服器訊息不在 0 號、確認與輸入換編號）。`Handshake.hpp` 的版本沿革加一行。
- 協議 hash：`facts.protocolHash` ＝ 登記的 hash 與傳輸的 hash 合起來（`Facts()`，`NetModule.cpp:44-46`）。
  - 登記的（`NetRegistry::Hash()`，簽名不變）：伺服器訊息與 Client 訊息的段加 `:ch=<通道名>`（Q2＝A 時加 `:independent`）。沒有伺服器訊息與 Client 訊息時文字和現在一樣。
  - 傳輸的（新）：每條產品通道 `pc:<名字>:<種類>:<方向>;`，照順序；`t:<mtu>:<maxMessageBytes>:<reliableWindow>;`。**優先度與重送設定不進**（只影響送方）。
- #499 的 `DiffReset` 改送 `kConfirmChannel`。

### 4.7 transport adapter

- `Link`（`UdpLink`、`MemoryLink`）不改：它只搬 datagram，不認得通道。
- 以後換成自帶通道的 backend 時，adapter 讀同一份通道表、開同樣或更強保證的通道（replicon `channels.rs:26-28`、lightyear `RepliconChannelMap`）。本份不做（RC-NT24）。

### 4.8 遷移

- `object_fps_pvp`：新增 `world/NetChannels.hpp`（兩端共用的通道表）。Q3＝B 時兩條 `Both`、`OrderedReliable`、優先度 0 的通道：
  - 撤離與比賽流程：`HandInCarried`、`CarriedReceived`、`CarriedOut`、`LeaveMatch`、`LeftMatch`（保住 `HandInCarried` 在 `LeaveMatch` 前的先後；拆開的話 `LeaveMatch` 可能先到，玩家先被移走，上繳就失敗）。
  - 物品請求：`ItemRequest`、`ItemRequestResult`。和上一條之間不再有先後：`LeaveMatch` 可能比之前送的 `ItemRequest` 先到，那則請求得到現有的「沒有玩家」回覆（今天兩者同幀到時已是這個結果）。其他跨業務的先後查過，沒有依賴：逐處見第 10 節 Q3 的表。
  - 名字實作時定。
- 設定 `NetProductOptions` 的地方都加 `channels`（第 8 節逐檔列）。
- Engine 測試：三個舊常數換成新常數或 `ChannelIndex`（第 8 節逐檔列）。

### 4.9 不變式（加進 `net.zh-Hant.md` 的 Design Invariants，草稿）

**NT-12 通道的分工。**
1. net 的四條同步通道只放第 4.3 節表上的訊息；產品的訊息只走產品登記的通道。
2. 兩端的通道表（同步的＋產品的：名字、種類、方向、順序）與傳輸的 wire 設定（mtu、`maxMessageBytes`、`reliableWindow`）一致，由協議版本與協議 hash 保證；不一致就不連線（`ProtocolMismatch`）。
3. 傳輸層照第 4.2 節表交出：可靠的恰好一次（有序的照順序）；不可靠的最多一次；序列的交出的序號只增。net 在傳輸層之上丟掉的（舊世代、舊 epoch、錯通道）都計數。
4. 伺服器訊息不論走哪條通道、哪種可靠性，都不在它所需的結構 tick 套用前交給 World（C-MS1）；結構被拒送時所需結構是本 tick（4.5）。Q2＝A 時，登記成不等結構的除外。
5. 同一個（實體, wire）的值與差分固定走同一條通道（`kValuesChannel`）；值不分到第二條通道。要拆要先問使用者（改 #499 的 DI-4）。
6. `Confirm` 與 `DiffReset`（與 `Resync`）留在同一條有序可靠通道（`kConfirmChannel`），伺服器照 Client 寫的順序讀到。要分開，要先讓確認帶序號或世代。
7. Client 訊息不因和 `Resync` 走不同通道而丟：比伺服器帳本新的 epoch 先保留，帳本跟上後交出。

產品訊息搬出 0 號通道，不影響 (5)、(6)。

### 4.10 計數

- 新丟棄理由 `Superseded`（4.2）。
- 錯通道的訊息計 `Malformed`（Client 的 `ReplicaDrop`、伺服器的 `PeerLedger::drops`），不加新理由。
- 換世代時清掉的保留伺服器訊息計 `StaleGeneration`。
- 保留中的新 epoch Client 訊息在 Peer 斷線時丟掉，計 `StaleEpoch`。

### 4.11 限界（加進 `net.zh-Hant.md` 的 RC 表）

- RC-NT20：`reliableWindow`、佇列上限整條連線共用，不分通道（重送設定已分通道）。
- RC-NT21（Q2＝B 時才有）：伺服器訊息都等結構，沒有 replicon 的 independent。
- RC-NT22：通道表在 Product 層；同一條連線上換 World 不換通道表。
- RC-NT23：優先度只排片的先後，沒有頻寬分配與 `send_frequency`。
- RC-NT24：只有 GYO 自己的 `Connection`；自帶通道的 backend 的對應沒有做。

### 4.12 〈後續小事〉裡等這張卡的列

| 列 | 判定 |
|---|---|
| net 的 `Handshake.cpp:95` 自己把 `Sha256` 的 hex 轉回數字（觸發：下一個碰 net 的批） | **這次做**：`ChallengeOf` 改取 `Sha256Digest` 的前 8 bytes（大端，值和現在一樣）。挑戰只由伺服器算、伺服器驗，值不是兩端的契約 |
| net 結構更新帶全部複製元件，是否有意未查（觸發：下次動 net 複製的卡） | **不做**：本份只動訊息走哪條通道，不動結構更新的內容。觸發改寫成「下次動 `engine/modules/net/src/Replication.cpp` 結構更新內容（`StructureOp`）的卡」 |

### 4.13 本份順手修的既有缺陷

- 4.5 的 epoch 保留（S4）：Client World 替換後第一幀、和 `Resync` 同時到的 Client 訊息被當成 `StaleEpoch` 丟掉（`Replication.cpp:2180-2183` 在 First，`ReadClient` 在 Last）。現在就有；拆通道後兩者本來就沒有先後，所以在本份修。先寫會失敗的測試（C10）。
- 4.5 的換世代計數（S3）：`heldMessages` 靜默清掉（`:1849`）。
- NT-12 (2) 的傳輸設定進 hash（S9）：mtu 等不一致時錯而不報（`Connection.cpp:62-69`、`:273-284`）。

### 4.14 和 #499 的關係（以 `fd4d2518c` 為準，行號是 #499 的 `engine/modules/net/src/Replication.cpp`）

**本設計會動到 #499 的地方**：

| 地方 | #499 現在 | 本卡之後 |
|---|---|---|
| 確認的路徑：伺服器讀 `Confirm`、`Resync`、`DiffReset` | `ReadClient` 讀 `kReliableChannel`（`:280`，`DiffReset` 分支 `:305-317`） | 讀 `kConfirmChannel`；三種仍在同一條可靠有序通道（NT-12 (6)） |
| Client 送 `Confirm`、`Resync`、`DiffReset` | `kReliableChannel`（`:2277`、`:2438`、`:2445-2451`） | `kConfirmChannel` |
| 值（含差分的操作與整份） | `kValuesChannel` 送 `:1268`、收 `:2318` | 不變（仍是 1 號；NT-12 (5)） |
| 結構、伺服器訊息、輸入、Client 訊息 | `:1030`／`:2284`、`:1088`、`:2494`／`:2659`、`:2555`／`:2622` | 第 4.3、4.5 節的新通道 |
| wire：`Kind`（`:76-84`，`DiffReset = 8`） | 0 號通道 C→S 的種類 | 種類的值不變，只是在 `kConfirmChannel` 上；`Kind` 的註解改寫 |
| 協議版本 | #499 維持 6（`Handshake.hpp:34`） | 7（第 4.6 節）。兩張卡誰先合併，結果都是 7 |
| 協議 hash | #499 加 `:diff=<version>`（`:29`），沒有 diff 型登記時文字不變 | 本卡在登記的 hash 加 `:ch=…`，另加傳輸的 hash。互不干擾 |
| #499 的測試與突變 | 原始送 `kReliableChannel` 的、`find` 寫了 `kReliableChannel` 的 | 換成 `kConfirmChannel`，判定不改；逐條在 S0 列進第 8 節的表 |

**要重看的 #499 決定**（不是要推翻，是它們的前提和通道有關，本卡要保住）：
1. **確認規則 ★A**（「沒有游標時只有整份的確認建立游標」）與 **RC-NT19**（斷層靠 `DiffReset` 一次來回修好）：前提是伺服器照 Client 寫的順序讀到 `Confirm` 與 `DiffReset`。本卡用 NT-12 (6)＋C8 保住。
2. **DI-4**（游標不超過 Client 的基準，一個（實體, wire）一個游標）：前提是值只走一條通道。本卡用 NT-12 (5)＋C7 保住；要拆通道就要改 DI-4，先問使用者。
3. **wire 表「網路協議版本 6 不變」**：本卡合併後版本是 7。#499 的核准文字要改寫成「版本由通道卡升到 7」（看哪張先合併）。
4. 寫入偵測卡（`v8-arch-gyo2-diff-write-detection`）的結論本卡不知道；它若改確認或 `DiffReset` 的形式（例：確認帶序號），NT-12 (6) 的「要分開就要先帶序號」就有了前提，屆時再看。

**兩種基礎的差別**（交主會話定，估時差約 1 h）：
- **#499 先進 gyo2，本卡建在其上**：S2 直接改 #499 的三處 `kReliableChannel`；C7、C8 用 #499 的 `net.diff` 與 `[sd-cursor-forward]`。
- **本卡先進 gyo2，#499 之後 merge 本卡**：本卡的 C7、C8 沒有差分可用，只能先守「值只在 `kValuesChannel`」與「`Confirm`／`Resync` 的先後」；差分那一半由 #499 merge 後補進 C7、C8，`DiffReset` 的三處由 #499 那邊改到 `kConfirmChannel`。

---

## 5. 分步（一個 PR，`v8-arch-gyo2-net-channels`）

| 步 | 內容 | 完成條件 |
|---|---|---|
| S0 | 照主會話定的基礎 fetch＋merge（第 4.14 節）；寫 C2、C9、C10（先失敗的三個），用**現在的** API 跑，確認失敗並留輸出 | 失敗輸出存進證據目錄 |
| S1 | `Connection`：三種新可靠性（送方、收方）、`Superseded`、每條通道的重送設定；C1 | net.transport 全過 |
| S2 | 同步四條通道、產品通道表、`NT-E7`／`NT-E8`、訊息選通道、送收改路、所需結構、epoch 保留、換世代計數、協議 7 與 hash、`DiffReset` 改路、Sha256；Q2＝A 時 independent | C2〜C11 全過；net 既有群組全過 |
| S3 | `object_fps_pvp` 遷移 | 遊戲群組全過 |
| S4 | 文件（net 頁第 3、4、7、8 節、NT-1、NT-3、NT-12、RC-NT20〜24）、dev_log | 同一個變更 |
| S5 | 設計審查、純淨 Code Review、修正；突變（D184 範圍 A）；L1 | 第 9 節 |

---

## 6. 測試

### 6.1 Engine（`tests/common/net/`）

- **C1 傳輸**（`TransportTests.cpp` 或新檔，MemoryLink 兩個方向都有丟包、重複、延遲，固定 seed，每種跑 1000 則；反方向丟包是為了讓 ack 遺失、已收到的片被重送，走到訊息層的去重）：
  - `UnorderedReliable`：每則恰好一次；有延遲時出現亂序（證明不等缺號）。
  - `SequencedUnreliable`：交出的序號嚴格遞增；`Superseded` 有計數。
  - `SequencedReliable`：交出的序號嚴格遞增；最後一則一定交出；送方最終沒有待確認的片（`PendingPieces() == 0`）。
  - 三種可靠的：送方最終 `PendingPieces() == 0`（送方彈出 `outgoing`）。
  - 重送設定：兩條可靠通道，一條 `resendMinDelay` 大、一條小，同樣丟包下前者重送的片數較少。
  - 每種都對片的守恆（4.2）。
- **C2 head-of-line**（新檔 `ChannelTests.cpp`；**S0 先寫、先失敗**）：
  - 測試端包一層 `Link`：用 `Connection::Inspect` 看 S→C 的 datagram，丟掉第一個「只帶伺服器訊息那條通道的片」的 datagram；訊息那條通道的重送延遲設大（例：500 ms），讓重送晚很多幀。
  - 第 T tick 伺服器送一則大的伺服器訊息（要分片），第 T+1 tick spawn 一個實體。
  - 判定：Client 在第 T+1 tick 的結構送出後的下一幀已有那個實體；伺服器訊息在重送到達之前沒有交出、到達後交出，而且不早於它所需的結構。
  - 現在的程式：結構和訊息在同一條有序流，T+1 的結構要等重送 → 判定失敗（S0 的證據）。
  - 改了之後：登記多一個通道名，篩選的通道編號從 0 換成 `ChannelIndex(…)`（測試裝置跟著改），判定不改。
- **C2b 產品通道互不擋**：兩條產品通道 A、B，同一 tick 各送一則；丟 A 的片。判定：B 的訊息在下一幀交出，A 的在重送後交出。
- **C3 登記**：訊息的通道不存在 → `NT-E7`；方向不合（伺服器訊息登記到 `ClientToServer` 的通道）→ `NT-E7`；重名、空名 → `NT-E8`（同時有 `NT-E1`）。
- **C4 協議 hash**：兩端的產品通道名、種類、方向、順序、訊息選的通道、mtu、`maxMessageBytes`、`reliableWindow` 有一個不同 → `ProtocolMismatch`；只有優先度或重送設定不同 → 連得上；沒有伺服器訊息與 Client 訊息時 `NetRegistry::Hash()` 等於現在的值（釘住）。
- **C5 錯通道**：產品通道上送 `Confirm` 型、`Structure` 通道上送 `ServerMessage`、Client 訊息到了不是它登記的那條 → 各計 `Malformed`，World 沒有收到。
- **C6 等結構（確定性）**：丟掉「只帶結構通道片」的 datagram，讓同 tick 的伺服器訊息先到。判定：訊息被保留，結構到了才交出（NT-12 (4)）。伺服器訊息登記在不可靠、序列、可靠無序、可靠有序的通道上各跑一次。
- **C7 值只走一條（守 NT-12 (5)）**：測試端 `Link` 用 `Connection::Inspect` 數 S→C datagram 裡各通道的片；有差分登記（#499 的 diff 型元件）與丟包、延遲時，所有 `Values` 種類的訊息只出現在 `kValuesChannel`；既有的守恆「`valuePartsSent == valuePartsReceived + lostPieces[kValuesChannel]`」（`ReplicationTests.cpp:171-178`、`ResourceTests.cpp:321-325`）照舊成立；#499 的 `net.diff` 結尾的 `diffGaps == 0`、游標不倒退照舊成立。
- **C8 確認類的先後（守 NT-12 (6)）**：C→S 加延遲與亂序（`MemoryLinkImpairment::delayPer10000`），讓 Client 在一段時間內先送幾則 `Confirm`、再送 `DiffReset`、再送 `Confirm`。判定：伺服器讀到的順序和 Client 寫的一樣，游標不倒退（#499 的 `[sd-cursor-forward]`），斷層一次來回修好（`diffGaps == 0`）。
- **C9 結構被拒送（B1；S0 先寫、先失敗）**：只讓結構通道的佇列滿（結構通道的送出上限設小、丟它的 ack），同一 tick spawn 一個實體並送一則指到它的伺服器訊息。判定：`messagesBeforeEntity == 0`（訊息不早於實體交出）；結構送出後訊息交出。
- **C10 Resync 與 Client 訊息（S4；S0 先寫、先失敗）**：Client 換 World（同一條連線，`Resync`），新 World 的第一幀寫一則 Client 訊息。判定：伺服器收到那則訊息（`FromPeer<M>`），`StaleEpoch` 沒有增加。比 ledger 舊的 epoch 照舊丟並計數。
- **C11 換世代的保留訊息**：伺服器換 World 時 Client 有保留中的伺服器訊息。判定：被清掉的每則計 `StaleGeneration`，送出的＝交出的＋各理由丟的。
- **C12（Q2＝A 時）不等結構的伺服器訊息**：丟掉結構的片，independent 的訊息照樣在下一幀交出；同一則改成一般的就被保留。

### 6.2 遊戲（`tests/object_fps_pvp/`）

- 既有的上繳、物品請求、離開比賽測試不改判定，照常通過（只有登記多通道名、`NetProductOptions` 多通道表）。

---

## 7. 突變（D184 範圍 A）

新的：

| id | 改法 | 守衛 |
|---|---|---|
| `nch-unordered-waits` | 可靠無序也等缺號 | C1 亂序 |
| `nch-unordered-no-dedup` | 可靠無序不去重 | C1 恰好一次（反方向丟包） |
| `nch-seq-unreliable-keeps-old` | 不可靠序列不丟舊的 | C1 遞增 |
| `nch-seq-reliable-keeps-old` | 可靠序列不丟舊的 | C1 遞增 |
| `nch-seq-reliable-not-resent` | 可靠序列的送方當成不可靠（不重送） | C1 最後一則一定交出 |
| `nch-reliable-not-popped` | `Acknowledge` 只對有序可靠彈出 `outgoing`（現在的寫法） | C1 `PendingPieces` |
| `nch-resend-setting-ignored` | 送方用固定的重送設定，不看通道的 | C1 重送設定 |
| `nch-server-message-on-structure` | 伺服器訊息送在 `kStructureChannel` | C2 |
| `nch-all-on-first-product-channel` | 忽略 `channelIndex`，產品訊息都送第一條產品通道 | C2b |
| `nch-held-not-waiting` | 產品通道來的伺服器訊息不等結構 | C6、既有 G-5 (3) 的 `messagesBeforeEntity`（`ReplicationTests.cpp:153-158`） |
| `nch-rejected-structure-old-tick` | 結構被拒時訊息照舊帶 `lastStructureTick` | C9 |
| `nch-new-epoch-dropped` | 比 ledger 新的 epoch 照舊丟 | C10 |
| `nch-held-cleared-uncounted` | 換世代清掉保留訊息不計數 | C11 |
| `nch-hash-no-table` | hash 不收產品通道表 | C4 |
| `nch-hash-no-transport` | hash 不收 mtu／`maxMessageBytes`／`reliableWindow` | C4 |
| `nch-hash-no-message-channel` | hash 不收訊息的通道名 | C4 |
| `nch-hash-priority` | hash 收優先度 | C4 |
| `nch-check-direction` | Check 不看方向 | C3 |
| `nch-check-unknown` | Check 不看通道存不存在 | C3 |
| `nch-wrong-channel-accepted` | 收方不比對訊息登記的通道 | C5 |
| `nch-confirm-on-inputs` | `Confirm` 改送 `kInputsChannel` | 既有確認測試 |
| `nch-values-split` | 差分操作的 part 改送一條產品通道（或第二條不可靠通道） | C7 |
| `nch-diffreset-own-channel` | `DiffReset` 改送另一條通道（`kInputsChannel`） | C8 |
| `nch-independent-waits`（Q2＝A） | independent 的也等結構 | C12 |

既有的，`find` 落在改動範圍的照 D184 重跑（`docs/architecture/target/v2/scripts/net_mutations.json`）：`nt-challenge-unchecked`、`nt-resync-ignored`、`nc-wrong-channel`、`nc-hash-without-client`、`nc-hash-same-prefix`、`nc-kind-unchecked`、`nt-ordered-no-dedup`、`nt-fragment-incomplete`、`nt-packet-no-dedup`、`nt-timeout-uncounted`、`nt-ack-ignores-pieces`、`nt-value-before-structure`，以及 #499 在基礎裡時 `DiffReset` 那幾條。`find` 因改寫而失效的照原意改寫（不改 `expect`）。〔2026-12-17 改，主會話 HANDOFF `v8-arch-gyo2-1217-mutation-principle`、`-1217-mutation-decoupled`：只跑三種——改動行上的、本批新加或改過的、殺它的測試本批被改過的；只跑 net 這一層；不做完整重跑。本批該跑的交突變佇列卡，合併不等它的結果。〕

---

## 8. 改判定的檢證

判定不改、只改通道編號、登記參數或設定的：

| 檔案 | 改的 | 為什麼判定不變 |
|---|---|---|
| `tests/common/net/ReplicationTests.cpp:652-694` | 原始送 `kReliableChannel` 的 C→S 確認類 → `kConfirmChannel`；`:655`、`:665` 的輸入型 → `kInputsChannel`；`:694` 伺服器送的 → `kStructureChannel` | 判定是 `Malformed`、`StaleGeneration` 等計數，訊息在原本的業務通道上 |
| `tests/common/net/ReplicationTests.cpp:627-642`（S3 案，`sendQueueCapacity = 1`） | 不改 | **守的性質變了**：前提原是「結構與伺服器訊息共用一個佇列」，拆開後是「結構的佇列」單獨滿。判定不變；結構被拒時伺服器訊息的時序由 C9 另外守 |
| `tests/common/net/ClientMessageTests.cpp:384-398` | `kClientMessageChannel` → 測試通道的 `ChannelIndex` | 同上 |
| `tests/common/net/InputTests.cpp:114` | 輸入的遺失片從 `kValuesChannel` 讀 → `kInputsChannel` | 輸入原本就在 1 號的 C→S 半邊；換到 3 號，數的是同一批片 |
| `tests/common/net/ResourceTests.cpp:321-325`、`ReplicationTests.cpp:171-178` | 不變（`kValuesChannel` 仍是 1） | — |
| `GameTestSupport.hpp:217`、`ReplicationTests.cpp:581`、`ClientMessageTests.cpp:117-118` | 登記多一個通道名 | 只是 API |
| `tests/common/net/ModuleTestSupport.hpp:115`（所有 `GameTestSupport` 測試的 `NetProductOptions`） | 加測試用的產品通道 | 只是設定 |
| 印出 protocol hash 的：`ClientMessageTests.cpp:405-419`、`RelationshipReplicationTests.cpp:1332`、`tests/object_fps_pvp/script/CorePvpScript.cpp:697` | `NetRegistry::Hash()` 簽名不變；`facts.protocolHash` 的值因傳輸的 hash 而變 | 若有比對固定值的，換成新值前先確認它比的是「兩端相同」而不是常數；比常數的停下交檢證 |
| `object_fps_pvp` 設定 `NetProductOptions` 的：`client_main.cpp:482-485`、`match_main.cpp:328-333`、`tests/object_fps_pvp/client/ClientTests.cpp:384`、`:5359`、`script/CorePvpScript.cpp:426`、`:623`、`:639`、`world/MapLoadTests.cpp:215`、`world/WorldTestSupport.hpp:468`、`:499` | 加遊戲的通道表（`NetChannels.hpp`） | 只是設定 |

若實作時發現任何測試的判定（期望值、時序、計數）要改，停下，寫「守的性質、放鬆的面、收緊的面、放鬆的性質由誰守、證據」交改判定的檢證（Opus／high），不自己改。

---

## 9. 模型、檔位、估時、停止

| 角色 | 模型／檔位 |
|---|---|
| 實作者 | Opus／high（上段：wire、協議 hash、公開介面） |
| 敵對式檢查（本宣告） | Opus／high，只給本宣告與使用者原話（已做，修訂 1） |
| 設計審查 | Opus／high |
| 純淨 Code Review | Fable／high（機制級：net 通道登記是 Engine 協議級機制），`.claude/agents/pure-code-reviewer.md`。經過：12-13 使用者「token量不足，fable先停用。」曾改 Opus／high；12-16 主會話通知 Fable 恢復、只用在機制級／複雜功能的純淨 Code Review，本卡改回 Fable／high |
| 改判定的檢證（有的話） | Opus／high |

估時（Q1＝C、Q2＝A、Q3＝B）：

| 項 | h |
|---|---|
| S0 基礎＋C2、C9、C10 先失敗 | 4 |
| S1 `Connection` 三種（送方、收方）、每通道重送設定＋C1 | 10 |
| S2 通道表、改路、Check、所需結構、epoch 保留、換世代計數、hash、協議、Sha256＋C2b〜C11 | 16 |
| S2 independent＋C12（Q2＝A） | 2 |
| S3 遊戲遷移（兩條通道） | 3 |
| S4 文件、dev_log | 4 |
| S5 審查兩輪與修正 | 5 |
| 突變（範圍 A）＋L1 | 6 |
| 合計 | **50** |

Q1＝B 減約 3 h，Q1＝A 減約 7 h；Q2＝B 減 2 h；Q3＝A 減 1 h。**停止門檻＝估時 × 1.5**（上表：75 h）；單一問題超過 2 h 停下回報。另外停下回報的情況：主會話還沒定實作的基礎；別的卡也升了 `kNetProtocolVersion` 或改了 `Replication.cpp` 的 `Kind`；C2、C9、C10 在現在的程式上**沒有**失敗（前提錯了）。

---

## 10. 要使用者決定的事

**Q1：可靠性幾種？**（研究頁第 6 節）
- A：維持兩種。刪 4.2 的三種新規則、`Superseded`、C1 的三案、突變前六條。
- B：replicon 的三種（加可靠無序）。刪序列兩種與對應的測試、突變。
- **C：五種〔推薦〕**。理由：少了序列，「只要最新」的業務會由作者在訊息裡自己帶 tick 丟舊的，機制被上層蓋住；Unity 的預設不可靠通道就是序列的（`DefaultDriverConstructor.cs:466`）。代價：比 B 多約 3 h，全在 `Connection`。

**Q2：伺服器訊息要不要能登記成「不等結構」（replicon `make_message_independent`）？**
- **A：本卡做〔推薦〕**。登記時選，進協議 hash，不進 `heldMessages`。
- B：不做，留 RC-NT21。
- 機制：伺服器訊息預設等它所需的結構（C-MS1）。拆通道後，結構通道丟一片，之後所有伺服器訊息都要等重送，包括不指向任何實體的（例：聊天、比賽計時提示）。S→C 方向「不同業務擠在一條路」只拆了一半。
- 取捨：A 多約 2 h；用錯了（指向實體的訊息登記成不等）會讓遊戲讀到還沒到的實體，replicon 文件明寫這個風險（`server_message.rs:145-150`），是作者的選擇，不加守衛。B 的話日後補上要再改協議 hash。
- 證據：replicon `server_message.rs:128-153`、`:347-357`；`protocol.rs:112-115`。

**Q3：`object_fps_pvp` 的 7 個訊息怎麼放？**
- A：一條通道，同方向的先後和現在完全一樣。
- **B：按業務兩條〔推薦〕**：撤離與比賽流程一條（`HandInCarried`、`CarriedReceived`、`CarriedOut`、`LeaveMatch`、`LeftMatch`），物品請求一條（`ItemRequest`、`ItemRequestResult`）。
- 取捨：A 是在遊戲層重現「一條路承擔不同業務」；B 讓物品請求和上繳互不擋，代價是 `LeaveMatch` 可能比之前送的 `ItemRequest` 先到，那則請求得到現有的「沒有玩家」回覆（4.8）。這個結果今天就會出現（下表 1），B 只讓它多一種到法。
- **兩條業務之間的先後依賴**（修訂 2，主會話要求查；讀 `gyo2` `d5f2019de`）。結論：**除了 1，查過，沒有**；1 也不產生今天沒有的結果。

  | # | 先後 | 現在怎麼保證 | 拆開（B）後 |
  |---|---|---|---|
  | 1 | Client 先送 `ItemRequest`、後送 `LeaveMatch` | 同一條有序通道：`ItemRequest` 比 `LeaveMatch` 早到或同幀到。同幀時並不保證請求被執行：`AskItemRequests` 只把請求放進 inbox（`world/ItemRequests.cpp:51-68`），真正執行的 `MoveItems` 在 Fixed 的 PostUpdate（`world/GroundItems.cpp:608-611`），Frame 的 `fixedMainLoop` 排在 `update` 前（`engine/orchestration/src/Product.cpp:56-57`），所以是下一幀才執行；而 `LeaveOnRequest` 在同一幀的 update 讓玩家 `LeaveAsDead`、指令在 stage 結束時套用（`world/PvpWorld.cpp:1072-1100`、`:1420-1427`、`:2268-2281`），下一幀 `MoveItems` 找不到玩家 → `NoPlayer`（`GroundItems.cpp:568-569`）。 | `ItemRequest` 可能晚一幀以上才到，`AskItemRequests` 依 user 找不到玩家，當場回 `NoPlayer`。結果和今天同幀時一樣（請求沒執行、`NoPlayer` 不記進 ledger），只是多一種到法。存檔不受影響：Client 送 `LeaveMatch` 前已寫好存檔（`AbandonEntry`，`LeaveByMenu`，`client/ClientWorld.cpp:2726-2746`）。 |
  | 2 | 新進場：`HandInCarried` 與之後的 `ItemRequest` | 不靠通道。Client 要看到自己的玩家才送 `ItemRequest`（`client/ItemRequestsSent.cpp:53-60`）；伺服器要收下上繳才生出玩家（`TakeHandIns` → `SeatPlayers`／`SeatHandedIn`，`world/PvpWorld.cpp:1112-1153`、`:1190`、`:1298`、順序 `:2271-2277`），玩家經結構通道才到 Client。因果經過伺服器，不經 2 號通道的先後。 | 不變。 |
  | 3 | 重連：`HandInCarried` 與補送的 `ItemRequest`（前一個 Sim World 留下的，`ItemRequestsSent.cpp:61-69`） | **今天就沒有保證**：補送只等自己的玩家（空位上的）與 `matchId` 複製到；上繳要等 Frame World 的內容檢查通過、經 exchange 再交給 Sim World（`ClientWorld.cpp:2797-2848`、`:3429-3436`），通常比補送晚送出，同一條通道也是請求先到。伺服器依連線的 user 找玩家（`Owner.userId`，不看 `PeerControls`／`byPeer`，`ItemRequests.cpp:51-68`；ledger 也依 user，`ItemRequests.cpp:16-29`），所以接管前後執行結果相同；上繳被拒（另一個 request：玩家 `LeaveAsDead`）時，請求在玩家離開前執行，今天也會。 | 不變。 |
  | 4 | Client 端套用 `CarriedReceived`／`CarriedOut`／`LeftMatch` 與 `ItemRequestResult` | 兩邊寫不同的資源：前者寫 `SimHandIn`（`ClientWorld.cpp:1901-1907`），存檔只從 receipt 與 outcome 寫（`WriteReceipt`、`WriteOutcome`，`:2867-2905`）；後者只改 `ClientItemRequests` 的 `pending`／`recent`（`ItemRequestsSent.cpp:45-49`、`:81-85`），`recent` 沒有其他讀者（`git grep ClientItemRequests` 只剩 `ClientWorld.cpp:739-796` 的 `dropAsked`）。`CarriedOut` 的物品是伺服器結算時算的（`SettleRounds`，`PvpWorld.cpp:1464`），不從 Client 的請求結果算。 | 不變。`CarriedOut` 比某則結果先到時 Client 離開，未回覆的請求經 exchange 帶走（`ItemRequestsSent.cpp:119-122`），下一場是別的 match 就丟掉（`:62-69`）；同一場再連上時，ledger 回已記的結果。今天連線一關、結果沒收到也是這樣。 |
  | 5 | `EndRound`（撤離、結束）與 `ItemRequest` | `EndRound` 由 `EndLeg` 從 `PlayerInput` 判斷（`PvpWorld.cpp:1370-1379`），輸入走輸入通道，今天就和 2 號通道沒有先後。 | 不變。 |

  查的範圍：兩端 7 個訊息的寫入與讀取（`git grep` `HandInCarried\|CarriedReceived\|CarriedOut\|LeaveMatch\|LeftMatch\|ItemRequest\|ItemRequestResult` 於 `games/object_fps_pvp/src`）、伺服器 Frame 與 Fixed 的 System 順序（`PvpWorld.cpp:2266-2292`、`ItemRequests.cpp:118-135`、`GroundItems.cpp:599-611`）、Client 的送出契機（`HandIn`、`SendHandIn`、`SendLeave`、`SendItemRequests`）與存檔寫入。沒查：Gateway 端（不經這 7 個訊息）。
  - 因此 6.2 不加新的遊戲測試：B 沒有產生今天沒有的結果；既有測試照常通過即可。

其餘照研究頁第 4 節與修訂 1 自己判了（層、入口、同步通道四條單向、方向、hash 的內容、每條通道的重送設定、所需結構的規則、epoch 保留）；要推翻請在核准時指出。

---

## 11. 待開卡清單

| 項 | 觸發條件（搜得到的形式） |
|---|---|
| 伺服器訊息的 independent（Q2＝B 時才有，RC-NT21） | 有產品登記的 `ServerMessage` 不指向實體、又不能等結構時；或下次動 `engine/modules/net/src/Replication.cpp` 的 `heldMessages` 的卡 |
| 每條通道各自的 `reliableWindow`、佇列上限（RC-NT20） | 下次動 `engine/modules/net/include/engine/net/Connection.hpp` 的 `ConnectionSettings` 的卡 |
| 頻寬分配與 `send_frequency`（RC-NT23） | 開「net 頻寬」卡時（`ValueBytesPerTick` 之外要整條連線的上限） |
| 自帶通道的 backend 的通道對應（RC-NT24） | 開第二種 `Link`／backend 的卡時（`engine/modules/net/include/engine/net/Link.hpp` 多一個實作） |

---

## 12. 未查、未確認

- lightyear 的通道 hash 在握手的哪裡比對，沒找到。
- C2、C6 的測試端 `Link` 能不能穩定地只丟「只帶某一條通道的片」的 datagram（片怎麼裝進封包由 `Connection` 決定）：S0 寫測試時確認，做不到就停下回報、改寫判定方式。
- C9 怎麼只讓結構通道的佇列滿（`sendQueueCapacity` 是整條連線的設定，每條通道各算）：S0 寫測試時確認。
- #499 的 `DiffReset` 相關突變數、C7、C8 用到的 #499 測試名（`net.diff`、`[sd-cursor-forward]`）照 #499 的核准資料寫，S0 定了基礎之後對源碼確認。
- 寫入偵測卡（`v8-arch-gyo2-diff-write-detection`）的內容沒有讀。
- 印出 protocol hash 的三個測試是比「兩端相同」還是比常數，沒逐一讀。

---

## 13. 實作後的偏離（2026-12-17，動工後補記）

| # | 宣告 | 實作 | 理由 |
|---|---|---|---|
| X-1 | 第 5 節：S0 先寫失敗的測試，S1 再改 `Connection` | S1（五種可靠性、每條通道的重送設定）先做、先 commit（`ce8defc1d`），S0 的 C2、C9、C10 之後在舊的路由上跑過、確認失敗（證據 `build/evidence/v8-arch-gyo2-net-channels/s0-*`） | S0 的測試要用 S1 的型別才編得過；失敗的是 S2 的路由，S1 不影響它們的判定 |
| X-2 | 4.5（B1）：結構被拒時訊息要的結構是本 tick | 加帳本 `PeerLedger::structureOwed`：被拒的改變自己抵消、沒有東西可送時，下一個 tick 照樣送一則空的結構更新 | 只寫「本 tick」時，被拒的改變若在下一 tick 互相抵消，就再也不會有那個 tick 的結構更新，訊息永遠等著。C9b 守它 |
| X-3 | 6.1 C3：NT-E8 連帶 NT-E1 | 只有 NT-E8 | NT-E8 在 `Configure`（Product 層），報了就不建 `NetService`、Product 建不起來，走不到 World 的 NT-E1。宣告的前提錯了；NT-E1 的訊息維持原文 |
| X-4 | 6.1 C6：三種通道 | 五種都跑 | Q1＝C 有五種，兩個序列的也要守「等結構」 |
| X-5 | 6.1 | 多 C9b（見 X-2）、C2b（一條產品通道丟片不擋另一條） | 守新加的 `structureOwed` 與「不同產品通道之間不互相等」 |
| X-6 | 4.11：RC-NT20～24 | RC-NT22～26（另加 RC-NT26：伺服器為新 epoch 保留的 Client 訊息沒有上限） | #499 E-b（2026-12-16）已用掉 RC-NT20、21。RC-NT26 是 C10 的 epoch 保留帶來的限界 |
| X-7 | 6.1 C8、第 7 節 `nch-diffreset-own-channel` | 本卡不放 C8 與該突變，移到差分修正卡 | C8 在 gyo2 `964d02740`（本卡之前）上本來就會失敗：#499 差分機制的既有缺陷，不是通道造成的（證據 `build/evidence/v8-arch-gyo2-net-channels/c8-*`；測試 `c8-test.patch`、突變 `c8-mutants.json`）。主會話 2026-12-17 選 B |
| X-8 | 4.10：Peer 先斷時保留的 Client 訊息計 `StaleEpoch` | 計 `NetInbox::earlyDroppedWithPeer` | Peer 不在了，帳本（`PeerLedger::drops`）也跟著不在，計數要放在 World 的 Resource |
| X-9 | 4.2：`resendFactor` 是 `float` | `double`，延遲在 double 裡算、夾在 `NetTime` 範圍內；不是有限非負數時 NT-E8 | 各平台同值；審查（純淨 L2）指出 NaN、負數、過大值轉 `NetTime` 是未定義行為 |
| X-10 | 6.1 C1：重送設定在丟包下比片數 | 手遞 datagram 的確定性測試（RTT 100 ms，150／300／400 ms 各自重送） | 片數受亂數影響，時間點能直接證明每條通道用自己的設定 |
| X-11 | 第 7 節的突變 | `nch-seq-unreliable-keeps-old`、`nch-seq-reliable-keeps-old` 併成 `nch-sequenced-older-delivered`（同一行的同一條件）；另加 `nch-structure-not-owed`、`nch-early-peer-gone-uncounted`、`nch-wrong-channel-accepted-server`、`nch-early-after-new`，與審查後的 `nch-seq-full-rejects-newest`、`nch-wrong-way-unread-server`、`nch-wrong-way-unread-client`、`nch-early-unbounded`；`nch-diffreset-own-channel` 隨 C8 移出（X-7）。宣告的 `nch-unordered-no-dedup`、`nch-seq-reliable-not-resent` 第一版漏做，設計審查指出後補上（C1 多一句 `DecodeFailed == 0`） | 守實作後多出的路徑與審查找到的缺口 |
| X-12 | 4.5、4.11（RC-NT26）：保留沒有上限；4.3：沒人讀的半邊不計數 | 審查後：`early` 每個 Peer 最多 `inboxCapacity` 則（超過計 `StaleEpoch`，C10c）；Client 的 resync 被拒送時下一幀再送；對方送到自己只送不收的通道照樣讀出計 `Malformed`（C5b）；`SequencedUnreliable` 組裝滿時讓出最舊的（C1） | 純淨 Code Review H1、L3、M2：其他緩衝都有上限；合法 Client 的 resync 被拒送時訊息會無聲堆積；沒人讀的半邊會讓整條通道卡住；較新的完整訊息不該被較舊的碎片擋住 |
