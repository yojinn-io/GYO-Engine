<!-- batch: v2-net-sync-diff-research -->
# Engine 的同步差分機制：研究（`v8-arch-gyo2-net-sync-diff`）

2026-12-11 新建。Owner：研究卡「同步差分」（GYO2 重建主會話開出；HANDOFF `v8-arch-gyo2-1211-i4ui-q4-revealed-not-sent` 的補充）。作者 Opus 5.5／high。**只研究、不改程式。** 要使用者決定的在第 8 節，推薦在第 7 節。

**使用者的核心**（原話依序）：「第 5 件：I4-ui 的 Q4，我想改成C，我的理由是，我想通過這個Case來建立engine的同步機制和差分功能，這個核心不是為了這個case，而是把底層機制建立起來。你認為呢？」→「A'，另開同步差分研究卡」。所以本份研究的是**底層機制**；`Revealed` 照 Q4＝A 不送，不是本份的對象。

查證等級分三種。**源碼**：本機 `~/Code/GitHome`，附檔名與行號，路徑從各 repo 的根算起；bevy_replicon `0.45.5`（`d80c849`，2026-11-01）、lightyear `0.31.0`（`736e1695`，2026-11-05）、Unity Netcode for Entities `7.2.0`（`c4cabf4c`）。這三家由子代理（各一個，Opus／high、只讀）讀源碼回報，主筆抽查過關鍵行（標〔抽查〕）。**文件**：Unreal 沒有源碼可讀，子代理（Opus／high）只讀官方文件與公開資料，**全部未讀源碼**。**GYO 源碼**：主筆自己讀，`gyo2` `d9223c522`。子代理的完整筆記在主 checkout `build/evidence/gyo2-net-sync-diff/ref-*.md`（git 不追蹤）。

---

## 0. 用遊戲的例子開頭

玩家 A 這一命被打了三次：第 100 tick 被 B 打頭、第 103 tick 被 C 打左臂、第 104 tick 又被 B 打胸。Client 要在畫面上畫三個方向的受擊提示，播三次受擊音效。

- **現在**：Match 上的 `HitRecord` 只有「最後一次的 tick、這一命被打幾次、最後的攻擊者、最後的部位」（`games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:108-116`）。它整份送；第 103 tick 的那份如果丟了，第 104 tick 的那份把它蓋掉——Client 只知道「被打了 3 次、最後是 B 打胸」，C 的方向永遠看不到。
- **如果它是「這一命的命中清單」**：整份送的話，第 10 次被打時要重送 10 筆，而且在 Client 確認之前每 tick 都重送（GYO 現在的補法，第 3.2 節）。
- **差分**：只送「第 104 tick 加了一筆 (B, 胸)」。丟了就補送「從 Client 確認的那一筆之後的所有新增」；太久沒確認（超過歷史長度）就退回整份。

這就是本份要建的機制：**一個元件內部只送變化的部分**，丟包、重連、回滾時都還原成和整份送相同的值。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 目的是建底層的同步差分機制，不是為了某一個 case | 使用者（上面的原話） | 整份；第一個使用者只用來驗證機制 |
| `Revealed` 不送 Client（Q4＝A） | 使用者（`-1211-i4ui-q4-revealed-not-sent`） | 第 6 節不選 `Revealed` |
| **這是 Engine 要解決的，不是作者能處理的**：每個 Peer 確認到哪裡、wire 怎麼分 part、丟包怎麼補，全在 net 裡面（`PeerLedger`，`Replication.hpp:285-355`），作者碰不到。作者能做的只有「把資料拆小」（拆成多個元件或多個實體），那是建模，不是差分 | 本卡判斷（`premise-engine-or-author`） | 第 5 節三個選項都放在 net Module |
| 底層機制不放鬆；機制就是壓力（不拿「現在沒觀測到頻寬問題」擋機制） | 使用者（`gyo2-mechanism-not-conservative`、`os-layer-original-intent` 12-01） | 不把「先不做」當推薦（選項 A 列出來作對照） |
| ECS 以 Bevy 生態為主參考，網路主參考 bevy_replicon；偏離要寫衝突點與膠水量 | 使用者（`bevy-primary-reference`） | 第 5 節每個選項的「和 Bevy 生態」列 |
| 不參考 master 的網路算法、常數、數據；09-25 dev_log 不引用 | 使用者（`gyo2-no-master-algorithms-data`） | 本份沒有引用 master |
| net 的結構／值分流、帳本、應用層確認照 replicon（D-5）；D-5 **退掉了 Unity 的 snapshot＋baseline delta**（「每連線每 chunk 32 份 history，記憶體與複雜度高；GYO 沒有 chunk 的佈局可以利用」，`net-module-declaration.zh-Hant.md:294`） | 使用者核准 net 宣告（`-net-module-declaration-approved`） | 第 5 節的退掉選項 D；選了 C 會部分重開 D-5 (a) |
| 兩端實體同號（配發器不重用、編號只由權威端給，P16／LIM-7） | 使用者（net 宣告 Q1） | replicon「差分裡的實體不對映」的坑在 GYO 不存在（第 2.1 節） |
| Client 處理完一個值 part 才回確認，封包層的 ack 不推帳本 | net 宣告 D-5（`Replication.hpp:21-23`） | replicon 為「收到就 ack」補的 `DiffBuffer` 競態在 GYO 不存在（第 5.2 節） |

---

## 2. 別家怎麼做

### 2.1 bevy_replicon（主參考）

有**兩套**：預設是整個元件；選用的 `Diffable` 是作者定義的操作記錄。

簡寫：`server.rs`＝`src/server.rs`，`diff.rs`＝`src/shared/replication/diff.rs`，`rule_fns.rs`＝`src/shared/replication/registry/rule_fns.rs`，`client_ticks.rs`＝`src/shared/replication/client_ticks.rs`，`client.rs`＝`src/client.rs`，`lib.rs`＝`src/lib.rs`。

- **差分的單位**
  - 預設：整個元件，對每 Client 每實體的確認點（`src/server.rs:899` 〔抽查〕）。wire 上不拆一個實體（`src/server/replication_messages/mutations.rs:137-139`）。
  - `Diffable`：`type Diff`、`const HISTORY_LEN = 64`、`fn apply_diff(&mut self, &Diff)`（`src/shared/replication/diff.rs:101-117` 〔抽查〕）。註解寫理由：Bevy 的變更偵測只到元件，看不出哪個欄位或元素變了，而且對集合算 diff 很貴，所以要作者定義 `Diff`、用 `apply_diff` 改（`diff.rs:20-29` 〔抽查〕）。例子是 `Trail(VecDeque)` 的 `PushBack`／`PopFront`（`diff.rs:45-99`）。
  - **函式庫從不比較新舊值**：差分是改的時候記下來的操作。作者直接改元件也可以，但會被 change tick 偵測到、清掉歷史、下次送整份（`diff.rs:40-41` 〔抽查〕、`:220-239`、`:262-278`）。
  - 沒有欄位級差分；要欄位級就自己拆元件或用 `replicate_as`／自訂 serialize（`src/shared/replication/rules.rs:60-160`、`:320-410`）。
  - 實體參照：整份會對映 server→client 的實體，**差分裡的實體不對映**（`src/shared/replication/registry/rule_fns.rs:364-371` 〔抽查〕）。
- **怎麼追蹤變化**：change tick 對每 Client 的確認 tick（`server.rs:899`）。每 Client 一個 `ClientTicks`，每實體一個 `EntityTicks{server_tick, system_tick, components, diff_cursors}`（`src/shared/replication/client_ticks.rs:24-46`、`:109-140`）：確認點每實體一個，**差分游標每元件一個**；伺服器每個 (實體, 元件) 只存一份共用的操作歷史，每個 Client 只是一個游標（`client_ticks.rs:128-139`）。
- **結構與值**：結構走 Updates（可靠有序），值走 Mutations（不可靠），確認走 MutationAcks（可靠有序）；理由「全可靠會重送舊值、全不可靠會壞掉實體參照與原子性」（`src/shared/backend/channels.rs:93-120` 〔抽查〕）。同一 tick 有結構變更的實體，那一 tick 的值併進可靠訊息、確認點立刻前推（`server.rs:992-1010` 〔抽查〕、`:1078-1105`）。
- **丟包怎麼補**：確認的是每則值訊息的 `MutateIndex`（`src/shared/replication/mutate_index.rs:12-24`）；確認點沒動，下一 tick 就**重送目前的值**，不重送舊包（`server.rs:904-906` 〔抽查〕）。`Diffable` 送「確認游標之後的所有操作」，游標掉出 `HISTORY_LEN` 就送整份（`diff.rs:286-290` 〔抽查〕）。
- **Client 端的順序**：**收到就 ack、不是套用完才 ack**（`src/client.rs:131-133`、`:490-492`），所以伺服器可能在 Client 套用第 N 筆之前就送第 N+1 筆；`DiffBuffer` 去重、等前一筆、照順序套（`diff.rs:380-522`；註解 `:382-392` 說這是修 0.44.3 的 bug）。
- **新加入／重連／可見性**：沒有獨立的 snapshot 訊息。新 Client 的 `ClientTicks` 是空的，每個實體都當新實體，元件整份走可靠的 Updates；`Diffable` 送 `ComponentDelta::Snapshot{index, component}`，因為可靠，游標立刻設好（`src/server.rs:946-970`、`:1100-1101`；`registry/rule_fns.rs:298-303`）。`WhileVisible` 失去可見＝despawn＋刪 `EntityTicks`，再看到＝整份（`src/server.rs:576-588`）。
- **決定性與 hash**：沒有狀態 checksum，只有協議 hash（`src/shared/protocol.rs:156-162`）。預測與回滾不內建，只給 `ConfirmHistory`、`ServerMutateTicks`（`src/lib.rs:604-632`）。訊息只帶一個 server tick，「套用 tick T 的任何訊息，就得到伺服器在 T 時那些元件的值」——最終一致（`src/lib.rs:238-243`、`:713-714`）。
- **作者寫什麼**：`replicate::<C>()` 或 `replicate_diff::<C>()`（`rules.rs:38-58`）；`Diffable` 的 `Diff`、`apply_diff`、`HISTORY_LEN`；**改值一律經 `apply_diff`**；優先度、可見性。**函式庫負責**：變更偵測、每 Client 的確認點與游標、操作歷史、退回整份、Client 的排序與緩衝、序列化快取（整份才快取，差分每 Client 各寫，`server.rs:929-940`）。

### 2.2 lightyear

**lightyear 在 0.31 拿掉了自己的 delta，改用 replicon 的 `Diffable`。** 這是本份最重要的證據之一。

- `f71ce1c0`（2026-07-23，#1611「remove legacy delta compression」）刪掉 `crates/replication/replication/src/delta.rs` 211 行 〔抽查〕；`crates/replication/replication/src/REPLICON_INTEGRATION.md:140`：「The old `DeltaManager`, component history, and `add_delta_compression` API were removed. Network diffs now use Replicon's `Diffable` trait」〔抽查〕。
- 舊的設計是**狀態式**：`diff(old, new)` 對過去某 tick 的值或 `base_value()`，送的一側每 tick 存一份值、所有連線共用、全部確認後才丟。移除前 `DeltaManager::store` 與 `receive_ack` 已經是 `unimplemented!()`（子代理讀舊 `delta.rs:123-197`）。lightyear 自己的 `Diffable` 現在只用在預測修正（`crates/replication/replication/src/diffable.rs:1-19`），不上網路。
- **它在 replicon 上面加的**：回滾要「某個確認 tick 的完整值」，而 replicon 的 `DiffBuffer` 只有一個游標、會越過可能晚到的 tick，所以 lightyear 另寫 `HistoryDiffReceiver`：從 `ConfirmedHistory` 取基準 tick 的值、套差分、記下新游標（`crates/replication/replication/src/diff_history.rs:43-48` 〔抽查〕；`crates/replication/prediction/src/registry.rs:1476-1523`），留 12 tick 的餘裕給晚到的差分（`crates/replication/prediction/src/predicted_history.rs:38-45`）；回滾點夾在「還在等基準的最早差分」之前（`crates/replication/prediction/src/rollback.rs:498-542`）。
- 其他：有預測時每 tick 都送值訊息（即使空），否則「沒變」時錯誤預測得不到修正（`crates/replication/replication/src/lib.rs:262-271`）——GYO 的 C-RP4 已經這樣做（`Replication.cpp:1115-1116`）。Checksum 只在決定性模式、XOR seahash、不一致只記 log，和 delta 無關（`crates/deterministic/deterministic_replication/src/checksum.rs:313-352`、`:503-516`）。
- **作者寫什麼**：replicon 的 `Diffable`＋`app.component::<C>().replicate_diff().predict_diff()`（`crates/replication/replication/src/registry/replication.rs:213-231`）；改值經 `apply_diff`。

### 2.3 Unity Netcode for Entities（7.2.0）

**狀態式、欄位級、對已確認 baseline**，D-5 退掉的就是這一套。

- **差分的單位**：排程以 (連線, chunk) 為單位；編碼以**欄位**為單位：每個 `[GhostField]` 一個 change bit＝`snapshot.F != baseline.F`，有 bit 才寫 `WritePackedIntDelta`（`Runtime/SourceGenerators/Templates/DefaultTypes/GhostSnapshotValueFloat` 23-40、77-85）。浮點量化成整數以利 delta。
- **集合（DynamicBuffer）**：長度不變時逐元素對 baseline 同 index 的元素比；**長度一變就把 baseline 設空、全部元素重送**（`Runtime/SerializationHelpers/DefaultBufferSerializationStrategy.cs:76-97` 〔抽查〕；那裡的 FIXME 講的是遮罩位元的寫法）。沒有插入／刪除差分；buffer 只用一個 baseline。
- **怎麼追蹤變化**：每連線每 chunk 一個 history ring，預設 32 格，「為 60 Hz、RTT 約 500 ms 設計」（`Runtime/Snapshot/GhostSendSystem.cs:48-56` 〔抽查〕）。Client **收到就 ack**，32 位元 ack mask 跟著每個 command 包回去；伺服器的 baseline＝最新的已確認格，最多三個 baseline 做線性外插預測（`GhostDeltaPredictor.cs:30-68`），等速運動的變更位元為 0。
- **丟包**：丟的 tick 拿不到 ack、不會被當 baseline；下一次對最新的已確認格做 delta。Client 找不到 baseline 就清空 ack、全部從零 baseline 重送（`GhostReceiveSystem.cs:605-619`）。
- **新加入／相關性**：沒有獨立 snapshot；沒有已確認 baseline 的 ghost 對「全零」做 delta，確認後才換成真的 baseline（`GhostChunkSerializer.cs:1223-1239`）。離開相關性＝despawn＋清 history。
- **決定性與 hash**：沒有狀態 checksum；hash 只管 schema。delta 預測要兩端位元相同，所以只用整數（量化後）。
- **作者寫什麼**：`[GhostField]`（量化、Composite、Smoothing）、`[GhostComponent]`、prefab 的 Importance／SnapshotHistorySize／Static 或 Dynamic；**source generator** 產生每個元件的 change mask、序列化、預測。runtime 負責 history、ack、baseline 選擇。

### 2.4 Unreal（未讀源碼，只有文件）

**全部未讀源碼。** API 頁是 JS 渲染、子代理只拿到搜尋摘要的標「API 摘要」；URL 在 `build/evidence/gyo2-net-sync-diff/ref-unreal.md`。

- **Classic（RepLayout）**：單位是 property。伺服器每個物件一份 shadow state＋changelist 歷史、**所有連線共用**；每連線只記「送到哪一格」與自己的 ack（`FReplicationChangelistMgr`、`FRepState`，API 摘要）。丟包（NAK）時把那份 changelist 併進下次要送的 property，**重送最新值、不重放舊包**（`FObjectReplicator::ReceivedNak`，API 摘要）。
- **`FFastArraySerializer`**：每個 item 有穩定的 `ReplicationID`，`MarkItemDirty` 讓 item 的 `ReplicationKey` 遞增；陣列有自己的 `ArrayReplicationKey`，沒變就跳過。伺服器拿**每連線的 base state（ID→Key map）**和現在比：不見的 ID 寫成刪除，新增或 key 變的 item **整個重送**（item 內不再 delta）。Client 用 ID→本地 index 對應，**順序不保證和伺服器相同**（header 註解原文「List order is also not guaranteed to be preserved」；Epic staff 說不保證順序正是刪除時不必重送整個陣列的原因）。**作者要自己 `MarkItemDirty`／`MarkArrayDirty`**，並寫 `NetDeltaSerialize`＋`WithNetDeltaSerializer` trait 的樣板。
- **Iris**：保留整份 state 的量化副本（量化在連線之間共用），每個成員一個 change mask，原則上是 push（作者標髒）。delta 的基準是**已確認的量化資料**（`FNetSerializeDeltaArgs::Prev`「pointer to acked quantized data」）。Iris 的 FastArray 用 64 位元 change mask；是 index 還是 ID 追蹤，官方沒說（社群說 index，未確認）。
- **決定性**：沒有用狀態 hash 做同步判定（`net.DoPropertyChecksum` 只在除錯編譯）；最終一致。GAS 的 `ActiveGameplayEffects` 是 FastArray，預測鍵只給發起的 Client。
- **元素級 change mask 的代價**（官方 cvar 說明）：`net.iris.UseChangeMaskForTArray` 丟包時 Client 收到的陣列「可能永遠不等於伺服器曾經有過的狀態」。

### 2.5 對照表

| | bevy_replicon（預設） | bevy_replicon `Diffable` | lightyear 0.31 | Unity 7.2.0 | Unreal FastArray（未讀源碼） |
|---|---|---|---|---|---|
| 單位 | 整個元件 | 作者定義的操作（集合元素、任意） | 同 replicon（自己的 delta 已移除） | 欄位（change bit）；buffer 長度一變全送 | 陣列元素（item 整個） |
| 怎麼知道變了 | change tick vs 每 Client 確認 tick | 改的時候記操作；直接寫被偵測→整份 | 同 replicon | 比對 baseline 的值 | 作者 `MarkItemDirty`＋key 比對 |
| 每 Client 存什麼 | 每實體確認點 | ＋每元件游標（歷史共用一份） | 同 replicon；回滾另存確認值歷史 | 每 chunk 32 格的值 history＋ack mask | 每連線 ID→Key map |
| 確認時機 | 收到就 ack | 同左（所以要 `DiffBuffer`） | 同左 | 收到就 ack | 封包 ack／NAK |
| 丟包 | 重送現值 | 重送游標後全部操作；超窗退整份 | 同左 | 對最新已確認 baseline | 重送現值（item 整個） |
| 新加入／再可見 | 可靠的整份，確認點立刻設 | 可靠的 Snapshot，游標立刻設 | 同左 | 對全零 delta，確認後才有 baseline | initial bunch（可靠） |
| 決定性／hash | 只有協議 hash | 同左 | 決定性模式另有 checksum（不管 delta） | 只有 schema hash | 只有除錯 checksum |
| 作者寫 | 註冊 | `Diff`、`apply_diff`、經 `apply_diff` 改 | 同 replicon | 屬性標註（generator 產碼） | 樣板＋標髒 |

**看得出的共通點**（找「1+1=3」的前提用）：

1. 五家都是**最終一致**：丟包時重送「目前的值／確認點之後的全部」，沒有一家重放舊包。
2. **Bevy 生態（replicon、lightyear）明確選了「操作記錄」而不是「比對新舊值」**，理由是 Bevy 的變更偵測只到元件；lightyear 把狀態式的實作刪掉、合流到 replicon。GYO 的 Kernel 變更偵測同樣只到元件（`ChangeStamp`，第 3.2 節）。
3. 狀態式（Unity、Unreal Classic／Iris）都要伺服器保留「每連線或共用的值歷史」；Unity 對集合長度改變沒有差分，Unreal 的元素級 mask 會讓 Client 出現伺服器沒有過的陣列。
4. 「集合的元素各自是一個 Actor／實體」在 Unreal 是 FastArray 之外的另一條路；在 Bevy 生態是 relationship（replicon `ChildOf`→`Children` 在 Client 重建，`src/lib.rs:253-263`）。

---

## 3. GYO 現狀（讀程式與 git；gyo2 `d9223c522`）

### 3.1 怎麼送 Component

送的一側是 `ReplicateOut`（`engine/modules/net/src/Replication.cpp`），每 tick、每個 Peer 一次。檔頭的總說明在 `Replication.hpp:16-23`。

| 項目 | 現在的做法 | 出處 |
|---|---|---|
| 結構與值分流 | 結構（spawn／despawn／加減元件、關係來源的改值）走 Ordered Reliable，一則套用完整；值走 Unreliable，分成多個 part | `Replication.hpp:16-23`；`Replication.cpp:69-78`（訊息種類、通道、結構操作） |
| 結構更新裡帶什麼 | 結構有變的實體，帶**它全部的複製元件**（不只變的那個） | `Replication.cpp:916-925`（註解「all of its components」） |
| 值訊息裡帶什麼 | 每個實體只帶「伺服器端 changed stamp 晚於這個 Peer 確認點」的元件；**元件整份**由作者的 codec 編碼 | `Replication.cpp:1044-1064`（`changedMask`）、`:190-206`（`Components`：wire u16＋長度 u32＋bytes） |
| 一個實體拆不拆 | 不拆：一個實體的資料一定在同一個 part；part 上限 1100 bytes | `Replication.cpp:81`、`:1108` |
| 編碼 | 作者的 `Codec<T>`（encode／decode／version），沒有 byte copy、沒有反射；預設 codec 只有數字與列舉 | `Codec.hpp:104-125`；`Replication.hpp:914-931` |
| 關係 | 來源元件（例 `ItemIn`）只走結構、不走值；目標側（`HeldItems`）不送，Client 的 Kernel 從來源重建 | `Replication.hpp:102-119`、`:924-930`；`Replication.cpp:1052-1054` |
| 頻寬 | 每 Peer 每 tick 的值預算（`ValueBytesPerTick`，超過的按累積優先度延後）；新實體預算（`SpawnBytesPerTick`，I4-net N2） | `Replication.hpp:916-923`；`Replication.cpp:1065-1101` |
| 可見性 | `PeerVisibility`（每 Peer、三態；私有元件到 (實體, 型別)，I4-net N1）；看不到＝在 Client 刪掉，再看到＝整份重送 | `Replication.hpp:574-626` |

**結論：差分的單位是「一個實體的一個元件，整份」。** 沒有欄位級、元素級，也沒有「對基準值」的差分。例：`Revealed`（`Search.hpp:44-58`，`std::vector<pair>`）每加一件就整份重送，codec 是 `count u32＋16 bytes × count`（`Search.cpp:64-83`）。

### 3.2 有沒有 ack 或基準 tick

有，但它是「確認點」，不是「差分的基準值」。

- 帳本 `PeerLedger` 掛在 Peer 實體上（`Replication.hpp:285-355`）。每個實體一筆 `LedgerEntity{mask, confirmedStamp, relationshipStamp}`（`:287-295`）：記的是**伺服器 World 的 change stamp**，不是值的副本（註解「it is not a copy of the game's state」，`:285-286`）。**確認點每實體一個**，和 replicon 的 `EntityTicks` 同形。
- 每個送出的值 part 記成 `pending[(tick<<16)|part] = {stamp=now, entities}`（`Replication.cpp:1128`）；超過 256 tick 沒確認的丟掉（`:83`、`:1132-1134`），裡面的實體下次再送。
- Client **處理完**一個值 part 才用 Ordered Reliable 回 `Confirm(tick, part)`（`Replication.cpp:2057` 一帶）；伺服器收到才把那些實體的 `confirmedStamp` 前推到那個 part 的 stamp（`:252-291`）。封包層的 ack 不推帳本（`Replication.hpp:22-23`）。
- **丟包的補法**：part 沒被確認 → `confirmedStamp` 不動 → 下一 tick `changedMask` 仍然包含那些元件 → **重送目前的值**（和五家相同）。
- Client 端的順序：每個 (實體, wire) 記最後寫入的 tick，較舊的值丟掉、計 `StaleValue`（`Replication.hpp:275-276`、`:395-396`；`Replication.cpp:1724`、`:1805`）。值 part 要等它需要的結構 tick 套用完才寫（`Replication.cpp:219`）。
- Client 寫值前用 codec 的 bytes 比現值，相同就不寫（CCR-8，`ApplyOutcome::Unchanged`，`Replication.hpp:68-71`、`:986-996`）。
- 重連、換 World、resync：帳本清空、整份重送（`Replication.cpp:235-251`）。

### 3.3 hash 怎麼算

| hash | 做什麼 | 和差分的關係 | 出處 |
|---|---|---|---|
| 協議 hash | 名字、順序、codec version（關係來源加宣告），FNV-1a 64；握手比對，不同就不連 | 差分的格式要進 hash，否則兩端格式不同還連得上 | `Replication.cpp:23-46`；`Codec.hpp:104-108` |
| 權威 digest | 每個決策元件／Resource 的值 hash × 登記號，加總 mod 2^64；沒有順序、沒有實體 id | 只算**完整的值**；不上 wire，只在測試與 A/B 比對用 | `engine/modules/authority/include/engine/authority/Consistency.hpp:7-12`；用處例 `tests/common/net/RollbackClientTests.cpp:352` |
| 一致性指紋 | System／hook 的集合 | 無關 | `Consistency.hpp:13-16` |

wire 上沒有狀態 checksum。

### 3.4 回滾（K3）

- 可回滾的元件：值寫 `RollbackInbox::Value<T>(entity, tick, value)`，要**完整的 T**（`Replication.hpp:97-99`、`:1024-1031`）。回滾的比較用 `operator==`／`HashValue`，也是完整值（例 `PlayerBody`，`Components.hpp:54-63`）。
- Inbox 的「一個實體部分元件的值」是 `NotImplemented`（`engine/modules/rollback/include/engine/rollback/Inbox.hpp:26-28`、`:206-209`）。那是「元件的子集」，不是「元件內的差分」：差分只要在 net 裡先還原成完整的 T 再寫 Inbox，就不碰它。
- 未寫 `NoRollback` 的決策元件預設會回滾（`engine/modules/authority/include/engine/authority/Registrations.hpp:55-57`、`:76`），例 `HitRecord`（`PvpWorld.cpp:2114`）。

### 3.5 集合在 GYO 現在怎麼表示

- **容器內容不是一個集合元件**：每件物品是一個實體，`ItemIn{holder, slot}` 是關係來源（`Components.hpp:265-275`）；容器的清單 `HeldItems = RelationshipTarget<ItemIn>` 不送，Client 的 Kernel 從來源重建。放進／拿出一件＝那一件物品的一個結構操作（Change／Spawn／Despawn），只動那一件。
- 搜索「翻出來的件」對 Client 也是「元素＝實體」：Match 只把翻出的件放進那個 Peer 的可見性（`PvpWorld.cpp:1533-1543`）。
- 現在複製的型別裡，含 `std::vector` 的元件只有 `Revealed`；含字串的有 `PlayerName`、Resource `MatchInfo`。

**所以：以「元素＝實體＋關係」表示的集合，元素級的增減已經由結構通道做了**（每個元素自己的 spawn／change／despawn、每個元素自己的可見性）。GYO 缺的是**一個元件內部**的差分：大元件改一小部分、或不適合拆成實體的序列（例第 0 節的命中清單）。這也是 replicon 的分法：元素是實體時用 relationship，元件內才用 `Diffable`。

### 3.6 順便看到的（不屬於本份的選項）

- 結構有變的實體帶**全部**複製元件（`Replication.cpp:916-925`）；replicon 只把那一 tick **有變的**值併進可靠訊息（`server.rs:992-1010`）。例：物品換格（`ItemIn` 改值）時，`Item`、`Stack`、`Magazine`、`WeaponTiming` 等沒變的也一起走可靠通道。是否有意（例 net-relationship 6.11「一則＝一次 commit」）**未查**，列為後續小事候選，不併進本份的選項。

---

## 4. 機制要回答的問題（三個選項共用的評分軸）

1. **單位**：元件內的什麼（欄位、元素、作者的操作）。
2. **伺服器怎麼知道變了**：比對新舊值（要存舊值）還是改的時候記下（要經過某個入口）。
3. **每 Peer 多存什麼**：GYO 現在每實體一個 stamp。
4. **丟包、亂序、重連、再可見、resync**：都要還原成「和整份送相同的值」。
5. **K3**：Inbox 要完整的 T；Client 要保留「伺服器確認過的值」（不能拿預測中的 World 值當基準，lightyear `HistoryDiffReceiver` 的教訓）。
6. **協議 hash、digest、存檔、回放**的影響。
7. **單機不增複雜度**（`gyo2-rebuild-branch`）：沒有 net 的 World 不付代價。

---

## 5. 機制與介面的選項

三個都放在 **net Module**（`engine/modules/net`），依賴方向不變：net → kernel、authority、rollback；遊戲 → net。Kernel 不加網路專用的東西（net 宣告 RC-NT3）。

### 5.1 選項 A：不加元件內差分；把「集合＝實體＋關係」寫成正式做法

- **內容**：net 頁寫明「集合元素用實體＋關係；元件只放小的值」；元件內的差分不做。可附帶做第 3.6 節的元件級修正（結構更新只帶有變的元件），那是另一件小事。
- **作者介面**：不變。
- **協議／hash／存檔／回放**：不變。
- **工時與風險**：文件約 1 h。風險：命中清單這種「一筆一筆累積、拆成實體不自然」的序列沒有路（每筆一個實體＝每筆一次可靠的 spawn，還要決定何時 despawn）；**沒有建出機制**，和使用者的核心不合。
- **和 Bevy 生態**：和 replicon 預設＋relationship 一致；但 replicon 本身也提供 `Diffable`，只做 A 等於只取了一半。膠水 0。

### 5.2 選項 B：replicon 型的操作記錄（`Diffable`），接在 GYO 現有的帳本上〔推薦〕

**單位**是作者定義的操作；**伺服器不比較新舊值**，改的時候記下操作；每 Peer 多存「每 (實體, 元件) 的確認游標」。

- **放哪、叫什麼**：net Module。名字照 replicon 對應（`naming`：照源碼可答的細節自己判，宣告時定）：
  - 作者的型別：`T` 帶 `using Diff = …;`、`static void ApplyDiff(T&, const Diff&)`、可選 `static constexpr std::uint16_t kHistoryLength = 64;`（概念 `Net::Diffable<T>`）。
  - 登記：`NetEntry(setup).ReplicateDiff<T>(name, codec, diffCodec, options)`；`diffCodec` 是 `Codec<T::Diff>`（C++ 沒有 serde，作者給，照 `Codec<T>` 的形）。
  - 伺服器的歷史：`Net::DiffHistory<T>`（伺服器上掛在實體的元件，`kInSummary = false`）：`{next index, 最後寫入的 ChangeStamp, ring<Diff>}`。
  - 寫入的入口：`Net::ApplyDiff(T&, DiffHistory<T>*, const Diff&)`——套到值上、有歷史就記一筆。直接寫 `T`（不經入口）時，伺服器看到 `T` 的 stamp 和歷史記的不同 → 清歷史、下次送整份（照 replicon `diff.rs:40-41`）。
- **送的一側**（`ReplicateOut`）：`changedMask` 的判定不變（stamp > 確認點）。對 diff 型元件多一步選形式：Peer 的游標在歷史窗內 → 送 `Diffs{from, to, ops}`；沒有游標、掉出窗、或被直接寫過 → 送 `Snapshot{index, 整份}`。結構更新（spawn／attach／replace／再可見／resync）一律 Snapshot，可靠送出成功就把游標設好（照 GYO 現在 `restructuredAs` 立刻前推確認點的做法，`Replication.cpp:947`）。整份的 bytes 照舊在一幀內共用，差分每 Peer 各寫（replicon `server.rs:929-940` 同）。
- **帳本**：`LedgerEntity` 加「每個 diff 型 wire 的游標」；`PendingPart` 記這個 part 送到的游標；`Confirm` 時取 max 前推（和 `confirmedStamp` 同一處、同一規則，`Replication.cpp:276-290`）。
- **收的一側**：Client 為每個 diff 型 (實體, wire) 存一份「伺服器確認過的值＋游標」（net 私有，不是 World 的值）。`Diffs{from, to}`：`from ≤ 我的游標 < to` 就略過已套用的前段、套剩下的；`to ≤ 我的游標` 丟掉（計 `StaleValue`）；`from > 我的游標` 是不可能的狀態（伺服器的游標只在 Client 確認後前推），計 `Malformed`。套完把**完整的 T**：K1／不回滾 → 寫 World（照 CCR-8 先比）；K3 可回滾 → `RollbackInbox::Value<T>(tick, 完整值)`。
- **GYO 比 replicon 簡單的地方**：Client 處理完才確認（第 1 節前提），所以伺服器的游標永遠不超過 Client 已套用的游標，不需要 replicon 的 `DiffBuffer` 等前一筆；每則差分訊息從確認游標起算、是累積的，最新的一則就夠，較舊的照現有的 `StaleValue` 規則丟。兩端同號，差分裡的實體不必對映（replicon 的坑不存在）。
- **作者介面（例）**：

  ```cpp
  struct HitLog final {
      std::vector<Hit> hits;                       // 這一命被打的每一次
      struct Diff { enum class Op : std::uint8_t { Add, Clear } op; Hit hit; };
      static void ApplyDiff(HitLog& log, const Diff& d) {
          if (d.op == Diff::Op::Clear) log.hits.clear(); else log.hits.push_back(d.hit);
      }
  };
  // 登記（兩端）
  net.ReplicateDiff<HitLog>("HitLog", HitLogCodec(), HitLogDiffCodec());
  // Match 的 JudgeShots
  Net::ApplyDiff(*hits, history, HitLog::Diff{HitLog::Diff::Op::Add, hit});
  ```

- **協議 hash**：diff 型元件的那一段多寫 `:diff=<diffCodec version>,<歷史長度>`；沒有 diff 型元件的登記，hash 不變（照 save-loadout 加 `cm:` 前綴時的做法，`Replication.cpp:40-42`）。值 part 裡元件的 bytes 本來就有長度前綴（`Replication.cpp:190-206`），形式標記放在那段 bytes 的第一個位元組，**`kProtocolVersion` 不變**。
- **digest**：不變（比完整的值）。**存檔**：不受影響（存檔是產品的資料，不經 net）。**回放**：GYO 現在沒有回放機制；將來若錄 wire，要在錄的起點補一份 Snapshot（照 resync 的路），若錄輸入或 World，不受影響。
- **工時**（含測試、相關突變、net 頁、dev_log）：
  - 登記、形式標記、協議 hash：4 h
  - 伺服器歷史、直接寫偵測、帳本游標、退回整份、結構更新設游標：8 h
  - Client 確認值的存放、套用與 stale、K3 還原寫 Inbox、K3 的 waitingDirect 路徑：8 h
  - 測試（MemoryLink 的丟包／重複、亂序、重連、resync、再可見、超窗、直接寫、K3）＋突變：8 h
  - 文件：2 h
  - **net 機制合計約 30 h**；第一個使用者（第 6 節 `HitLog`）另約 8 h。合計約 38 h（停止門檻 57 h）。
- **風險**：
  1. **寫入的入口**：GYO 的 Query 用到未登記的型別是 R-E4 錯誤（`engine/ecs/kernel/include/engine/kernel/Access.hpp:11`、`:38`）。如果作者的 System 要寫 `Write<DiffHistory<T>>`，`DiffHistory<T>` 就得在每個登記了 `T` 的 World（含單機）都登記；單機 World 不掛它就不付記憶體，但 System 的形狀要多一個參數。另一條路是把歷史放進 net 自己的 Resource、入口查表，代價是多一次查找。**宣告時定**，本份不替它選。
  2. 作者忘了經入口：只會退回整份（正確但不省），不會錯值；但「機制在、沒被用到」不容易看出來 → 需要計數（每 Peer 送了幾次 Snapshot／Diffs、幾次因直接寫退回）。
  3. 歷史長度：預設 64 照 replicon；GYO 的 `kPendingTicks` 是 256（`Replication.cpp:83`），兩者的關係要在宣告寫清楚（游標掉出歷史窗時退整份，和 pending 過期無關）。
- **和 Bevy 生態**：**一對一對應 replicon 的 `Diffable`**（`Diff`、`apply_diff`、`HISTORY_LEN`、每元件游標、共用歷史、超窗退整份、直接寫偵測），lightyear 也合流到這一套。偏離只有三處，都是 GYO 既有前提帶來的、膠水是減少：不需要 `DiffBuffer`（處理完才確認）、不需要實體對映（兩端同號）、Client 為 K3 存確認值（lightyear `HistoryDiffReceiver` 的簡化版：GYO 的 Inbox 收「某 tick 的完整值」，不必自己維護多 tick 的歷史）。膠水：`Codec<Diff>`（C++ 沒有 serde）＋寫入入口（上面風險 1）。

### 5.3 選項 C：Engine 提供帶元素版本的集合容器（Unreal FastArray 型）

**單位**是集合的元素；作者不寫 `Diff`，改用 Engine 的容器型別，容器自己記每個元素的版本。

- **放哪、叫什麼**：net Module 的 `Net::ReplicatedList<Key, Value>`（元素帶穩定的 key 與版本號；刪除留 tombstone）。登記 `NetEntry::Replicate<T>`，`T` 的欄位是這個容器時自動走元素級差分；或 `ReplicateList<T>(name, keyCodec, valueCodec)`。
- **每 Peer 存什麼**：兩種做法——(i) 照 Unreal 存每 Peer 的 key→版本 map（記憶體隨元素數×Peer 數）；(ii) 容器的版本號單調遞增，每 Peer 只存「確認到的容器版本」（和 GYO 的 stamp 帳本同形），刪除靠 tombstone 窗，Peer 落後超過窗就送整份。(ii) 較合 GYO。
- **作者介面**：`hits.list.Push(key, hit)`、`list.Set(key, v)`、`list.Erase(key)`；不用寫 `ApplyDiff`、不用 `Codec<Diff>`。
- **順序**：Unreal 不保證順序；要保證就得在 wire 上帶位置、刪除時位移，工作量與 bytes 都多。
- **協議／hash／存檔／回放**：容器要自己的 `HashValue`（digest 比完整的值，但 tombstone、版本號不能進 digest，否則兩端不同）；容器要在 `NetWriter` 外再定一套元素層的編碼；存檔若直接存含容器的元件，要定容器的存檔形。回放同 B。
- **工時**：容器（版本、tombstone、順序規則、HashValue）12 h＋net 的元素級送收與帳本 14 h＋K3 還原 8 h＋測試與突變 10 h＋文件 2 h ≈ **46 h**；第一個使用者另約 8 h。合計約 54 h（停止門檻 81 h）。
- **風險**：網路的型別進到遊戲資料的結構裡（每個用它的元件、digest、存檔都看得到 net 的容器）；`Engine 不把規則釘死`——順序要不要保證、刪除策略都是 Engine 替作者決定；只解決「集合」，大元件改一個欄位的情況沒有路。
- **和 Bevy 生態**：**Bevy 生態沒有對應**（replicon、lightyear 都沒有元素版本容器）；是 Unreal 的形。照 `bevy-primary-reference` 要寫衝突點：Bevy 的變更偵測只到元件，容器自己維護版本＝在元件內另造一層變更偵測，正是 replicon 註解說要避免的。膠水大（容器型別＋編碼＋HashValue＋存檔形）。

### 5.4 退掉的選項 D：狀態式差分（對每 Peer 已確認的值比對）

lightyear 舊的 `DeltaManager`、Unity 的 baseline、Unreal Classic 的 shadow state 都是這一類：伺服器存舊值、比新舊、對已確認的基準送差。**退掉的理由**：(1) lightyear 已刪掉這一套、合流到 replicon（`f71ce1c0`）；(2) Unity 要每連線 32 格 history，D-5 已因同樣理由退過（`net-module-declaration.zh-Hant.md:294`）；(3) 集合的插入／刪除用「比對」做不好（Unity 長度一變就全送；Unreal 元素 mask 會讓 Client 出現伺服器沒有過的陣列）。

### 5.5 選項比較

| | A 不做元件內差分 | B 操作記錄（replicon `Diffable`） | C 元素版本容器（FastArray 型） |
|---|---|---|---|
| 建出機制 | 否 | 是 | 是（只限集合） |
| 適用 | — | 任何元件（集合、大結構） | 集合 |
| 作者寫 | — | `Diff`＋`ApplyDiff`＋`Codec<Diff>`；改值經入口 | 用容器型別 |
| 每 Peer 多存 | — | 每 (實體, diff 型 wire) 一個游標 | (ii) 每 (實體, wire) 一個版本 |
| 伺服器多存 | — | 每個 diff 型元件一份共用歷史（預設 64 筆） | tombstone 窗 |
| K3 | — | net 還原完整值寫 Inbox | 同左 |
| 協議 hash | 不變 | diff 型那段多寫一節 | 容器型那段多寫一節 |
| digest／存檔 | 不變 | 不變 | 容器要 HashValue、存檔形 |
| 和 Bevy 生態 | 一致（只取一半） | 一對一 | 無對應（Unreal） |
| 工時（機制＋第一個使用者） | 1 h | 約 38 h | 約 54 h |

---

## 6. 第一個使用者

條件（brief）：Client 真的會讀、會變長；而且**錯了看得出來**。

| 候選 | Client 讀嗎 | 會變長嗎 | 能驗到的機制 | 判斷 |
|---|---|---|---|---|
| `ItemIn`（容器內容） | 讀（I4-ui） | 會 | 每件物品是實體，增減已經是結構通道的元素級操作（第 3.5 節）；**驗不到新機制** | 不選 |
| `Revealed` | **不讀**（Q4＝A，Client 只讀 `Searching`） | 會 | 錯了看不出來 | 不選（Q4 已定不送） |
| **`HitRecord` → `HitLog`（這一命的命中清單）** | 讀：受擊回饋、命中標記、動畫（`present/HitFeedback.cpp:115`、`client/HitMarks.cpp:6`、`PvpWorld.cpp:728`） | 會（每次被打加一筆，新的一命清空） | 追加、清空、丟包補齊、超窗退整份、重連、再可見、**K3**（`HitRecord` 預設回滾） | **推薦** |
| G6 部位血池（資料決定長度的陣列） | 讀（HUD） | 長度固定、部分改 | 部分改值、K3 | 之後（G6 未排） |
| 只用 Engine 測試型別 | 測試讀 | 測試決定 | 全部 | 一定要有，但不算「Client 真的讀」 |

**為什麼 `HitLog` 驗證得了**：

- 它同時有「追加」與「清空」兩種操作、會在一命之內長到十幾筆，會碰到歷史窗；它會回滾，會走 K3 的「還原完整值寫 Inbox」；玩家在 Client 上直接看得到它（每一次受擊的方向提示）。
- 第 0 節的缺口是真的：現在的 `HitRecord` 只留最後一次，同一個 RTT 內被兩個人打時，Client 少畫一個方向。差分讓「每一筆都送到」在頻寬上合理。

**錯了怎麼被看出來**：

1. **測試（主要）**：MemoryLink 加丟包與重複（`MemoryLink.hpp:24`、`:61`），每個確認 tick 比「Client 還原的完整值」和「伺服器的值」逐位元組相同；同一劇本跑「整份送」與「差分」兩次，Client 的 `HitLog` 序列與 digest 要相同（A/B）。
2. **計數**：每 Peer 的 Snapshot／Diffs 次數、退回整份的原因（無游標／超窗／直接寫）、Client 的 stale 與 malformed；差分機制沒被用到時，Diffs 次數是 0。
3. **遊戲畫面**：漏一筆＝少一個受擊方向；多一筆＝多一次音效；順序錯＝方向對不上攻擊者——比對 Match 的 log 就看得出。
4. **K3**：回滾比對的是完整值（`operator==`），還原錯了會在確認點觸發不該有的回滾，回滾計數看得到。

**注意**：`HitRecord` 改成 `HitLog` 是遊戲層的改動（受擊回饋的讀法要跟著改），不只是換同步方式；這是第 8 節 Q2 要使用者決定的原因。

---

## 7. 推薦與理由

**推薦 B（replicon 型的操作記錄，接在 GYO 現有的帳本上），第一個使用者 `HitLog`，並配一個 Engine 測試型別。**

1. **Bevy 生態的主參考就是這一套，而且第二參考已經合流**：replicon 提供 `Diffable`，lightyear 刪掉自己的狀態式 delta 改用它（`f71ce1c0`、`REPLICON_INTEGRATION.md:140`）。照 `bevy-primary-reference`，B 不必寫偏離理由。
2. **前提和 GYO 一樣**：Kernel 的變更偵測只到元件（`ChangeStamp`），正是 replicon 選「操作記錄、不比對」的理由（`diff.rs:20-29`）。
3. **接得上現有的帳本**：確認點、pending、Confirm 的前推規則都不變，只多一個每 (實體, wire) 的游標；丟包補法和現在一樣是「從確認點起重送」。GYO 的「處理完才確認」與「兩端同號」讓 B 比 replicon 還少兩塊膠水。
4. **不重開 D-5**：不存每 Peer 的值歷史（D-5 退掉 Unity 的理由）；伺服器每元件一份共用歷史，有上限。
5. **通用**：集合與大結構都能用；C 只解集合，而且把 net 的型別放進遊戲資料。
6. **單機不付代價**：沒有 net 的 World 不掛歷史，`ApplyDiff` 退化成直接套用（入口的形狀宣告時定，第 5.2 節風險 1）。

**如果推薦錯了，最可能錯在哪裡**：

1. **操作記錄的前提不成立**：如果之後大部分集合是「整份重算」（排序、重建、從規則表重新產生）而不是「一筆一筆改」，每次都會退回整份，B 等於沒用；那時狀態式（D）或 C 比較合適。檢查方法：第一個使用者之外，下一個想用差分的元件是不是也是「追加／改一筆」型。
2. **寫入入口的負擔**：R-E4 讓 `DiffHistory<T>` 要進作者的 System 形狀；如果作者覺得每次改值都要經入口太重、常常直接寫，退回整份的計數會一直高——機制正確但沒被用。
3. **第一個使用者選錯**：`HitLog` 需要改受擊回饋的讀法；如果使用者不想改遊戲層，或認為命中清單不需要（現在的「最後一次＋次數」就夠），就要換第一個使用者（G6 部位血池或只用測試型別），驗證力會弱一些。

### 7.1 給〈機制層總覽〉的一列（研究結論，由主會話決定是否補進 `rebuild-batch-plan.zh-Hant.md`）

```text
├─ net
│  ├─ high｜同步差分（元件內差分：作者定義的操作記錄＋每 Peer 每元件確認游標＋超窗退回整份；照 replicon `Diffable`；第一個使用者 HitLog）··· 研究 v8-arch-gyo2-net-sync-diff，等使用者定 Q1～Q2
```

另一件後續小事候選：第 3.6 節（結構更新帶全部複製元件，replicon 只帶有變的；是否有意未查）。

---

## 8. 要使用者決定的問題

**Q1 機制的形**
- **A** 不做元件內差分，把「集合＝實體＋關係」寫成正式做法（約 1 h；沒有建出機制）。
- **B** replicon 型的操作記錄（`Diffable`），接在現有帳本上（機制約 30 h）。**推薦。**
- **C** Engine 的元素版本容器（Unreal FastArray 型）（機制約 46 h；Bevy 生態沒有對應）。

**Q2 第一個使用者**（Q1 選 B 或 C 時）
- **A** `HitRecord` 改成 `HitLog`（這一命的命中清單；受擊回饋改讀清單；約 8 h）。**推薦。**
- **B** 等 G6 部位血池（G6 未排；在那之前只有 Engine 測試型別）。
- **C** 先只用 Engine 測試型別做機制，遊戲的使用者之後再說（驗證力最弱：沒有 Client 真的讀）。

不論 Q2 選哪個，Engine 測試型別都會做（第 6 節「錯了怎麼被看出來」第 1 點）。寫入入口的形狀（第 5.2 節風險 1）與名字在宣告時定，不在這裡問。

---

## 修訂 1（2026-12-11）：使用者已定 Q1 B、Q2 A

研究原文（第 0～8 節）不改寫，決定記在這裡。

- **原話**：「照建議」（使用者在 side chat 回應第 8 節的 Q1、Q2 與推薦；主會話讀 side chat transcript 核對過原話）。
- **決定**：
  - Q1＝**B**：照 bevy_replicon `Diffable` 的作者定義操作記錄，接在現有帳本上（機制約 30 h）。
  - Q2＝**A**：第一個使用者是 `HitRecord` → `HitLog`（約 8 h）；Engine 測試型別照做。
  - 合計約 38 h，停止門檻 57 h。
- **比過的選項**：第 8 節 Q1 A／B／C、Q2 A／B／C；第 5.4 節退掉的 D（狀態式差分，D-5）不重開。
- **理由與風險**：見第 7 節（推薦與「推薦錯了最可能錯在哪裡」）。寫入入口的形狀與名字仍在實作宣告時定。
- **出處**：HANDOFF `v8-arch-gyo2-1211-sync-diff-q1b-q2a`；〈機制層總覽〉net 下的同步差分列已更新（gyo2 `bea1f0a45`）。
- **未決**：實作要不要開卡，由使用者另外決定。
