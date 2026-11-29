# 事前宣告：關係的網路同步（`v8-arch-gyo2-net-relationship`）

更新：2026-11-29（修訂 0）。Owner：net Module（GYO2 主會話開出的任務卡）。**狀態：宣告，等動工前核准。** 核准前不實作；實作等 #387 合併後才開始。

根據：
- HANDOFF `v8-arch-gyo2-kernel-relationship-q3`（使用者 2026-11-29「這個照推薦。」）：#387 Q3 選 (B)，關係的網路同步另開一批，排在 #387 與 I1 之間，I1 不必夾帶 net 的改動。
- `v8-arch-gyo2-kernel-relationship-q2`：關係要不要進握手的 hash，「等 Q3 定了再看」——本宣告第 6.5 節答。
- `v8-arch-gyo2-relationship-mechanism-only`：GYO 的關係不定義內容，只提供機制。
- `v8-arch-gyo2-inventory-u1`～`-u6`：物品＝實體；U4 只回滾每 tick 的值，撿起／丟下／搬動只在 Match 改、Client 照收到的寫；使用者附帶「這個地方是最容易出複製 bug 的地方」。
- `v8-arch-gyo2-authority-hash-not-fixed-needs`：hash 的機制要對任何內容都成立，不依賴當下的玩法需求。
- `v8-arch-gyo2-parallel-render-b1-net-relationship`：本卡先寫宣告、開 draft PR、停下等核准。

讀的版本：`origin/gyo2` 837b923a；#387 的 PR（yojinn-io/GYO-Engine#387，分支 `claude/gyo2-kernel-relationship-general`）head **a909f6ba**（實作完成、等 L1、未合併）——本宣告裡 Kernel 的介面都以這個 head 為準。參考實作：bevy_replicon 本機 `d80c849`；lightyear 本機 `736e1695`；Unity Netcode 本機 7.2.0（`c4cabf4`）。行號都是這些版本的。

---

## 0. 先用遊戲講

撤離射擊裡，玩家 P（實體 80）身上背著一把射釘槍 N（實體 50）：Match 上 N 有 `ItemIn{holder = 80, slot = 主武器}`，Kernel 替 P 維護 `HeldItems = [50]`。

| 情境 | Client 上應該看到的 | 現在 |
|---|---|---|
| P 和 N 同一 tick 生成 | N 在 P 身上 | 複製不了：`ItemIn` 的套用走 `Modify`，編譯期就拒（第 1 節） |
| N 從箱子 B 搬到 P 身上 | N 從 B 的清單移到 P 的清單，任何時刻只在一處 | 同上 |
| P 跑出這個 Client 的可見範圍，N 還看得到（例：掉在地上前一刻） | N 不指向不存在的實體；P 再出現時 N 又在 P 身上 | 無 |
| P 被刪（死亡、離場） | N 留下、`ItemIn` 拿掉（`ItemIn` 是 `Detach`） | 無 |
| 父子（`ChildOf`，`Despawn`）：父看不到、子看得到 | 子留著，不被 Client 的 Kernel 連帶刪掉 | 無 |

這一批只做 net 這一側的機制：讓**任何**作者宣告的關係（`ItemIn`、`ChildOf`、作者的其他關係）能從 Match 複製到 Client。`ItemIn` 的型別、欄位、放置規則是 I1 的（統合宣告在定，P8）；本宣告裡的 `ItemIn`／`HeldItems` 都只是遊戲的例子。

---

## 1. 現況（讀程式與 git）

| 項目 | 現況 | 位置 |
|---|---|---|
| 編號 | 伺服器配的實體在 Client 用同一個編號；元件裡的 `EntityId` 原樣上 wire、不用對照表 | NT-9，`net.zh-Hant.md:446`；`Replication.hpp:741`（`SpawnWithId`） |
| 收到的值怎麼寫 | 已有的格用 `ExclusiveWorld::Modify<T>` 就地寫，沒有才 `Insert` | `engine/modules/net/include/engine/net/Replication.hpp:724-753` |
| 關係的來源側能不能就地寫 | 不能：`Modify<T>` 對來源與目標側都編譯期拒 | #387 head 的 `Params.hpp:1018-1021`（`GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_MODIFY`） |
| 結論 | **現在連 `ChildOf` 都複製不了**：`Replicate<ItemIn>` 一登記就編譯失敗 | #387 宣告第 3 節、第 6.9 節 |
| `ExclusiveWorld::Insert` 一個來源 | 當場套用；目標不活著 → 回 `false`、留 `RejectedRelationship{TargetNotAlive}`，舊值不動 | #387 head 的 `Executor.cpp:642-653`；`Relationship.hpp` 的 `RelationshipRejectReason` |
| `SpawnWithId` 帶一個來源 | 生成成功；目標在 5b 檢查，不活著 → 關係不成立＋紀錄 | #387 宣告第 6.3 節 |
| 結構更新的套用順序 | 一則裡的 op 照實體編號升冪，一個 op 做完才下一個（生成、加減元件、刪除） | `engine/modules/net/src/Replication.cpp:775-951`；伺服器照 id 走訪 `Replication.cpp:400-401` |
| 可見性 | 每個 Peer 的遮罩：看不到的實體遮罩是 0；私人元件只對 `ShowPrivate` 的 Peer | `Replication.cpp:379-390`（`peerMask`） |
| `Placed` 實體 | 兩端各自放；看不到時 Client 留著（`WhenHidden`），只有伺服器刪掉才刪 | `Replication.hpp:509-533`；`Replication.cpp:407-430` |
| K3 的直接寫 | 不回滾的複製元件在實體還不在 World 時留著（`waitingDirect`），實體出現後那一幀寫 | `Replication.cpp:705-714`、`:1268-1290` |
| 協議雜湊 | 名字、順序、編碼版本：`"gyo.net.registrations/3;"` 起頭，`c:名字:版本;` | `Replication.cpp:23-33`；握手 `Handshake.cpp:28`、`NetModule.cpp:34` |
| 一致性指紋 | 權威的 `ConsistencyFingerprintOf`，按名字判定型別與 System 的存取，不含關係的動作 | `NetModule.cpp:296-297`；#387 宣告第 6.8 節 |
| Registry 指紋 | 不收關係表（#387 Q2 (B)） | #387 宣告第 6.7 節 |
| 測試 | `tests/common/net/*.cpp`，`net.<group>` 都是 `cpu` 標籤（CI 會跑，MemoryLink）；突變在 `docs/architecture/target/v2/scripts/net_mutations.json` | `tests/common/net/CMakeLists.txt:21-22` |
| 核心 PvP | 沒有複製任何關係（第一人稱模型的 `ChildOf{kViewCamera}` 是 Client 自己的） | `games/object_fps_pvp/src/client/ClientWorld.cpp:970-988` |

---

## 2. 前提表

| # | 前提 | 誰定的／出處 | 掛在上面的決定 |
|---|---|---|---|
| P1 | Kernel 只負責「A 指向 B」、反向清單、B 被刪時照宣告處理 A；關係的內容由作者定義 | 使用者 2026-11-29（`-relationship-mechanism-only`） | 全部：net 不認得 `ItemIn` |
| P2 | 兩端同號，元件裡的 `EntityId` 原樣上 wire | 使用者核准（NT-9，Q1；照 LIM-7） | 第 6.1 節：不做對照表 |
| P3 | 目標側只有 Kernel 寫（`Restore` 放回除外），來源側只能插入或拿掉 | DI-KS 29（#387） | 第 6.2、6.3 節 |
| P4 | 一個 World 的 Kernel 狀態永遠兩邊一致：來源指著的目標一定活著 | DI-KS 30、31（#387） | 第 6.4 節：Client 也不能有指向不在的實體的來源 |
| P5 | `ItemIn` 不回滾；撿起／丟下／搬動只在 Match 改，Client 照收到的寫（慢一 RTT） | 使用者 2026-11-29（U4 (a)） | 第 6.6 節 |
| P6 | 防複製：搬動＝改 `ItemIn` 一個值、無中間狀態；守恆測試 | 使用者 2026-11-29（U4 附帶要求） | 第 6.3 節、第 8 節 `[nr-conservation]` |
| P7 | 物品只有 Server 生成 | 使用者 2026-11-29（U4、U6） | Client 不會出現自己生成的物品 |
| P8 | `ItemIn{holder, slot}` 的形狀、裝備欄、`weapons.json` 是 I1 統合宣告的 | 使用者 2026-11-29（`-inventory-integration`） | 第 10 節：本批不碰 |
| P9 | net 不存判定資料的副本 | NT-1 | 第 6.4 節不選「Client 存一份伺服器的值」 |
| P10 | 錯誤只告訴外面發生了什麼，丟棄都有理由、有計數 | `v8-arch-gyo2-errors-inform-not-prescribe`；NT-8 | 第 6.7 節 |
| P11 | 底層不替誤用加守衛 | 使用者 2026-11-21／22 | Client 自己插入複製的來源不擋（第 6.10 節） |
| P12 | 建機制這一輪，保守的選項會被上層蓋住 | `v8-arch-gyo2-mechanism-not-conservative` | 第 6.6 節：回滾與不回滾的關係都支援 |
| P13 | ECS 相關以 Bevy（含生態）為主參考，偏離寫衝突點與膠水量 | `v8-arch-gyo2-hierarchy-bevy-and-primary-reference` | 第 3 節 |
| P14 | hash 的機制對任何內容都成立 | 使用者 2026-11-29（`-authority-hash-not-fixed-needs`） | 第 6.5 節 |
| P15 | 核心 PvP 是回歸基準，用權威 digest 的 A/B 證明 | `v8-arch-gyo2-object-pvp-route-a` | 第 9 節 |

**誰要解決（Engine 還是作者）**：

| 問題 | 誰 | 理由 |
|---|---|---|
| 收到的來源怎麼寫進 Client 的 World（插入、不就地寫） | Engine（net） | 只有 net 寫收到的值；作者碰不到這條路 |
| 目標在 Client 不存在時怎麼辦 | Engine（net） | 只有 net 知道一個 Peer 看得到什麼、一則結構更新裡的先後；作者在 System 裡做，Kernel 的「目標不活著」已經在 net 套用時發生了 |
| 兩端的關係宣告不同 | Engine（net 的握手） | 只有握手能在連上前比兩端 |
| 物品能不能撿、誰能看見誰 | 作者 | 遊戲規則（`PeerVisibility` 由作者填） |
| 一格放幾把、清單的意義 | 作者 | #387 Q6；P1 |

---

## 3. 參考實作

### 3.1 三家怎麼做

| 問題 | bevy_replicon | lightyear（建在 replicon 上） | Unity Netcode 7.2.0 |
|---|---|---|---|
| 實體編號跨端 | 兩端不同，Client 收到時對映：`ServerEntityMap`（`src/lib.rs:138-140`；`src/shared/server_entity_map.rs:14-18`） | 同 replicon | ghost id＋spawn tick（`GhostSnapshotValueEntity…additionalfile:89-90` 寫、`:119-124` 讀） |
| 對映不到的目標 | **先生成一個空實體佔位**：`get_mapped` 的 `or_insert_with(spawn_empty)`（`src/shared/replication/registry/ctx.rs:90-98`） | 對關係**不用佔位**：`PendingChildOf` 記伺服器的父，父對映到了才插 `ChildOf`（`crates/replication/replication/src/hierarchy.rs:45-56`、`:364-379`、`:388-405`）。註解說佔位對關係不安全：插入關係會馬上跑 Bevy 的關係 hook（`:47-52`） | 「弱」參照：解不到就是 `Entity.Null`（`Runtime/SourceGenerators/Source~/Documentation/code-gen-spec.md:207-213`）；snapshot 留的是 ghost id，每次寫進元件時再解一次（`…additionalfile:49`），之後到的就解得到 |
| 目標側 | 只複製 `ChildOf`，`Children` 在 Client 由插入自動維護（`src/lib.rs:255-261`） | 同 | 沒有執行期的關係（Unity Entities 沒有 Relationship） |
| 關係的變更怎麼送 | Immutable 元件（Bevy 的關係來源都是）收到時一律**插入**、不就地寫（`receive_fns.rs:81-85`、`:144-152`）；第一次是可靠的 insertion，之後的改值是 mutation（`src/server.rs:893-944`、`:946-968`） | 同 | — |
| 父看不到、子看得到 | 作者自己保證（可用 `replicate_filtered` 只複製一部分，`src/lib.rs:259-261`） | `ReplicateLike`：子跟著根的可見性與複製設定（`hierarchy.rs:420-430`、`:545-620`） | prefab 內的子實體跟著 ghost（`LinkedEntityGroup`），不是執行期關係 |
| 相關實體同一則送 | `sync_related_entities::<C>()`：用關係圖把相關實體的 mutation 放進同一則（`src/server/related_entities.rs:20-53`） | 同 | — |
| 協議雜湊 | `ProtocolHasher`：每種登記一個 `ProtocolPart`＋型別名（`src/shared/protocol.rs:53-61`、`:122-125`、`:142-155`）；握手時 Client 送（`src/client.rs:246`） | 同 | `GhostCollectionSystem.cs:139-147`（#387 Q2 引過） |

### 3.2 GYO 取哪些、偏離哪些

| 項目 | 決定 | 和 Bevy 生態的關係 | 衝突點與膠水量 |
|---|---|---|---|
| 來源側收到時一律插入（第 6.2 節） | 取 | 同 replicon `default_insert_write` | 膠水：`Replicate<T>` 的 `apply` 對來源側換一條路（約 20 行） |
| 目標側不複製、Client 的 Kernel 維護（第 6.3 節） | 取 | 同 replicon（`lib.rs:255-261`） | 無 |
| 編號不對映（第 6.1 節） | 不取 replicon 的 `ServerEntityMap` | **偏離**（已核准的 NT-9） | 衝突點：replicon 的佔位、lightyear 的 `PendingChildOf` 都是為「Client 還沒對映到」而有的；GYO 同號，「還沒到」只剩兩種（第 6.4 節） |
| 目標不在 Client 時（第 6.4 節，Q-A） | 建議：伺服器照「目標在不在那個 Client」決定送不送來源（可見性的延伸） | **偏離**：replicon 佔位、lightyear 等、Unity 弱參照 | 衝突點與膠水見第 6.4 節的比較表 |
| 同一則結構更新裡的先後（第 6.4 節） | 自己判：拿掉關係 → 其他 → 設關係 | replicon 靠佔位不需要；lightyear 靠 `PendingChildOf` 不需要 | 膠水：`ApplyStructure` 分三趟（約 60 行） |
| 協議雜湊收關係的宣告（第 6.5 節，Q-B） | 建議收 | 同 replicon「每種登記一個 part」的做法 | 膠水：`Hash()` 對來源側多寫一段（約 10 行）；沒有關係的登記雜湊不變 |
| `sync_related_entities` | 本批不做 | — | 第 6.9 節：GYO 的目標側由 Kernel 推出，關係本身不需要跨實體同一則；有點名的需要時是 RC-NT11 |
| 目標側的順序跨端相同（第 6.3 節，Q-C） | 建議不保證 | 同 Bevy（replicon 不送 `Children`，Client 的順序是插入的先後） | 無 |

---

## 4. 場景 × 設計的驗證

| 場景 | 關係 | Q-A 建議的做法下 Client 看到的 |
|---|---|---|
| 同一 tick 生成玩家與槍（槍的編號較小） | `ItemIn`（Detach） | 第三趟才設 `ItemIn`，玩家已生成 → 成立 |
| 箱子 → 玩家（兩者都看得到） | 同上 | 值的路（Unreliable）送新的 `ItemIn`；Client `Insert` 換目標，一步完成、無中間狀態 |
| 玩家看不到、槍看得到 | 同上 | 伺服器對這個 Peer 把 `ItemIn` 當成沒有 → 結構更新拿掉；玩家再出現時同一則裡加回（第三趟） |
| 玩家被刪 | 同上 | 伺服器 Detach 已拿掉 `ItemIn`；同一則：第一趟拿掉 `ItemIn`、第二趟刪玩家 |
| 父看不到、子看得到 | `ChildOf`（Despawn） | 第一趟拿掉子的 `ChildOf`、第二趟刪父 → 子留著 |
| 父被刪 | 同上 | 伺服器連帶刪子；第二趟刪父時 Client 也連帶刪子，子的刪除 op 找不到實體 → 不改結果（`Despawn` 回 `false`，`Params.hpp:1149-1154`） |
| 目標是 `Placed`（門、場景物件）且看不到 | 作者的關係 | `Placed` 在 Client 一直在 → 來源照送 |
| 目標是伺服器自己的實體（沒有複製元件） | 作者的關係 | Client 永遠沒有它 → 來源不送 |
| K3：槍早就看得到、玩家這一刻才進可見範圍 | `ItemIn` 不回滾 | 玩家要到確認點的回滾才進 World；`ItemIn` 在 `waitingDirect` 等到玩家活著才寫 |
| K3：作者把一種關係登記成會回滾 | 作者的關係 | 來源走入口，目標的進出也走入口，同一次確認點的回滾一起放回（#387 第 6.3 節的 `Restore` 維護） |

---

## 5. 設計前的取捨（為什麼不是「Client 存一份再補」）

最直覺的做法是 lightyear 的 `PendingChildOf` 一般化：Client 收到來源時目標不在，就先記著，目標出現再插。問題是**目標「之後離開」**：Client 的 Kernel 在目標被刪（看不到、或 K3 的回滾 `Restore`）時自己會 Detach 或連帶刪來源，伺服器的帳本卻以為 Client 還有那個值、不會重送——玩家再出現時槍就永遠不在他身上（或子被 Client 連帶刪掉、伺服器以為 Client 還有）。要補這個洞，Client 得一直存著每個來源的伺服器值、或掛 observer 認出「不是 net 拿掉的」移除，前者違反 NT-1（不存判定資料的副本），後者讓 net 依賴 hook 的時機。lightyear 自己也沒有處理這種情況，而是用 `ReplicateLike` 讓子跟著根的可見性（`hierarchy.rs:545-620`）。

所以建議（Q-A 的 A）把判斷放在伺服器：帳本本來就在算「這個 Client 有什麼」，關係的來源只在目標也在那個 Client 時才算「有」。目標離開時那一則結構更新同時拿掉來源，帳本與 Client 一致，走可靠的路。

---

## 6. 設計（Contract）

### 6.1 目標的 `EntityId` 跨端怎麼對應

**不對應**：照 NT-9，伺服器的來源裡的目標編號原樣上 wire（作者的 codec 逐欄寫），Client 上同一個編號就是同一個實體。不加對照表、不加佔位實體。

剩下的問題只有「目標在不在 Client」，第 6.4 節。

### 6.2 登記與套用（net 的入口不變）

- 作者照舊寫 `net.Replicate<ItemIn>("ItemIn", ItemInCodec())`，兩端同樣的順序；`R` 是不是關係的來源側，net 用 #387 的 `Kernel::kRelationshipSource<R>` 在編譯期判斷（作者不多寫任何東西）。
- **目標側不能登記**：`Replicate<Kernel::RelationshipTarget<R>>`（含 `Children`）編譯期拒，訊息指向「複製來源側，目標側由 Kernel 維護」。理由：DI-KS 29，目標側只有 Kernel 寫；Client 收到也寫不進去。負向編譯樣本守。
- **來源側的套用一律插入**（`ApplyMode::Set`、`SetIfPresent`、`waitingDirect` 的寫入都是）：
  - `Set`：`ExclusiveWorld::Insert<R>`（換目標、或同目標新資料；#387 第 6.2 節：同目標再插入寫值並打 stamp）。
  - `SetIfPresent`（值的訊息）：先看實體有沒有 `R`，沒有就是 `Missing`（同現在），有才 `Insert`。不讓晚到的值把結構已拿掉的來源加回來。
  - `Spawn`（一個實體的第一個元件）：見第 6.4 節第三趟。
  - CCR-8 照舊：bytes 相同就不寫。
- `Insert` 被 Kernel 拒（目標不活著）：不寫、計 `ReplicaDrop::RelationshipRejected`（新的第 8 個理由）；Kernel 照常留 `RejectedRelationship`。照第 6.4 節，這只在 net 的契約破了時發生，判定以它為 0。

### 6.3 反向清單在 Client 端由誰維護

**Client 的 Kernel**，和 Match 一樣由來源推出（#387 DI-KS 30）。net 不送、不寫目標側。

- 清單的**集合**兩端相同（第 6.4 節的規則下，Client 有的來源都指向 Client 有的目標）。
- 清單的**順序**（附掛先後）**不保證**兩端相同（Q-C 建議 A）：Match 依 (planPos, recSeq) 附掛，Client 依收到與套用的先後（同一則裡依實體編號）。要順序的遊戲用來源的資料欄（例：`slot`），不用清單的位置。
- 目標側的 `HashValue` 含順序（`Relationship.hpp` 的 `HashValue(Hasher&, const RelationshipTarget<R>&)`），所以作者 `authority.Mark<HeldItems>()` 會讓兩端 digest 對不上——這一點寫進權威頁與 net 頁的限界，不加守衛（P11）；作者要比的是來源側（`Mark<ItemIn>()`）。

### 6.4 目標不在 Client 時；同一則結構更新裡的先後（Q-A）

GYO 同號、結構更新整則可靠有序，「目標不在」只會有兩種：

1. **同一則裡、目標的 op 排在來源後面**（目標的編號較大）。
2. **這個 Client 沒有目標**：看不到（`PeerVisibility`）、目標不是複製的實體、或目標這一刻被刪。

**建議 (A)：伺服器端的規則＋Client 端的三趟。**

伺服器（`ReplicateOut` 的 `peerMask`）：一個關係來源的格，只有目標**在那個 Client 存在**時才算進那個 Peer 的遮罩。「存在」＝下列之一：
- 目標是 `Placed`、而且伺服器上還活著（Client 一直有它，看不看得到都一樣）；
- 目標對這個 Peer 看得到（`Sees`），而且它的遮罩裡至少有一個**不是關係來源**的複製元件。

不遞迴：判斷目標時不看目標自己的關係（只有關係來源可以複製的實體，要當目標就得是 `Placed`；這一條寫進限界）。目標存在與否改變時，來源所在實體的遮罩改變，照現在的規則走結構更新（可靠、有序、整則套用），值併進同一則。

Client（`ApplyStructure`）把一則分三趟：
- **第一趟**：所有 op 裡「拿掉關係來源」的部分。
- **第二趟**：照現在的順序做生成、刪除、`Placed` 的附掛／隱藏、非關係元件的加減與設值。生成時第一個元件如果是關係來源，改用它的第一個非關係元件生成；全部都是關係來源的實體留到第三趟生成。
- **第三趟**：照 op 的順序（實體編號升冪、同一個實體依 wire）設關係來源（`Insert`；全是關係來源的實體在這裡 `SpawnWithId`）。

第一趟先拿掉，`ChildOf` 這種 `Despawn` 關係的子在父被刪（看不到）時才不會被 Client 的 Kernel 連帶刪掉；第三趟最後設，目標在同一則裡生成也來得及。

K3：
- 不回滾的來源（例 `ItemIn`，U4）照現在寫進 World 或進 `waitingDirect`；**加一個等的條件**：目標在 Client 的 World 還不活著（它的進入還在等確認點的回滾）時，那一格留在 `waitingDirect`，目標活著的那一幀再寫。拿掉照現在直接拿掉（第一趟）。
- 會回滾的來源走入口（`RollbackInbox::Value`／`Removed`），目標的進出也走入口（`Entered`／`Exited`），在同一次確認點的回滾裡一起放回，由 Kernel 的 `Restore` 維護（#387 第 6.3 節；`Restore` 不展開 `Despawn`、刪掉的目標留下的來源在同一步拿掉）。伺服器的規則保證來源與目標在同一個 tick 進出，所以不需要 net 另外等。

**比較**（使用者選）：

| 選項 | 做法 | 目標之後離開時 | 代價 | 參考 |
|---|---|---|---|---|
| **(A) 伺服器照「目標在不在」送來源＋Client 三趟（建議）** | 第 6.4 節 | 同一則結構更新拿掉來源，帳本與 Client 一致 | 伺服器每 tick 每 Peer 每個關係格多一次「目標在不在」的判斷（第 9 節量）；Client 看不出「這把槍被看不到的人拿著」——Client 上它就是沒有 `ItemIn`（遊戲通常也會把看不到的人身上的東西藏起來） | 可見性限到元件（C-VIS2，replicon 的元件範圍可見性）的自動延伸；lightyear `ReplicateLike` 的方向 |
| (B) Client 等（lightyear `PendingChildOf` 一般化） | 目標不在就把伺服器的目標記成 net 的本地元件 `PendingRelationship<R>`，目標出現再插 | Client 的 Kernel 自己拿掉或連帶刪來源，伺服器不重送 → 要嘛 Client 一直存一份每個來源的伺服器值（違反 NT-1），要嘛掛 observer 認出不是 net 做的移除（依賴 hook 的時機）；`Despawn` 關係的子仍會被連帶刪 | Client 端的狀態與每幀的對照；第 5 節的洞要另外補 | lightyear `hierarchy.rs:45-56`、`:364-405` |
| (C) 不處理：Kernel 拒＋紀錄 | 只做第 6.2 節的插入；目標不在 → `RejectedRelationship`、計數 | 同 (B) 的洞，且沒有補 | 最小；可見性不一致的責任全給作者，但作者在 net 套用之前沒有插手的地方 | Unity 弱參照（但 Unity 每次寫入都重解，GYO 的值不變就不重送） |
| (D) 佔位實體（replicon） | 目標不在就 `SpawnWithId` 一個空實體 | 佔位之後真的實體到時同號被拒；關係 hook 對空實體跑；同 (B) 的洞 | 最大 | replicon `ctx.rs:90-98`；lightyear 註解說對關係不安全（`hierarchy.rs:47-52`） |

### 6.5 進不進 consistency fingerprint 或握手 hash（#387 Q2 留下的）（Q-B）

**建議 (A)：進 net 的協議雜湊**（`NetRegistry::Hash`）。一個複製的元件是關係來源時，那一段寫成 `c:名字:版本:rel=<目標側名字>,<detach|despawn>,<many|one>;`（宣告取自 `R::kRelationship`）；不是關係的登記照舊 `c:名字:版本;`，前綴維持 `/3`。

- 兩端把 `ItemIn` 宣告成不同動作（一端 `Detach`、一端 `Despawn`）→ `ProtocolMismatch`，說明寫哪一項。#387 S8 指出的「偵測不到」在 net 這一側補上。
- **沒有關係的登記，雜湊的值不變**：核心 PvP 現在沒複製關係，它的 `report` 行（#387 宣告第 10 節，`CorePvpScript.cpp:503-516`）逐位元組相同（第 9 節的 A/B）。I1 開始複製 `ItemIn` 時雜湊改變是預期的。
- 照 P14：雜湊收的是「宣告的機制欄位」（動作、來源數），不收遊戲內容（欄位數、裝備欄格數）。
- Registry 指紋照 #387 Q2 (B) 不收。

| 選項 | 做法 | 理由與代價 |
|---|---|---|
| **(A) net 的協議雜湊（建議）** | 上面 | 同 replicon：每種登記一個 part＋型別（`protocol.rs:122-125`、`:142-155`）；只在有複製關係時出現，所有 net 的 World（K1、K2、K3，有沒有權威策略）都比得到 |
| (B) 權威的 consistency fingerprint | 在 `ConsistencyFingerprintOf` 收關係表 | 沒有權威策略的 World（K1）比不到；而且收的是「Kernel 登記了什麼」，不只複製的關係——權威 Module 的範圍，要另開卡 |
| (C) 都不收 | 兩端從同一份原始碼編，宣告在型別上 | 協議雜湊本來就是為「兩端的組建不同」而有的；名字、版本也都是編譯期的，卻收了 |

### 6.6 和回滾的關係（U4）

- **net 不決定回不回滾**：作者用回滾 Module 登記了那種關係（R-2 前提 8，#387 改寫：來源與目標側都登記）才走入口；沒登記就直接寫。兩條都支援（P12），第 6.4 節的 K3。
- **U4 下的 `ItemIn`**：不回滾 → 直接寫；Client 不預測撿起／丟下／搬動，照收到的寫（慢一 RTT）。換槍、開槍回滾的是 `ActiveItem`、`Magazine`、`WeaponTiming` 這類每 tick 的值，不是關係。
- **pickup／drop 只在 Match**：是遊戲規則（P5）。net 這一側保證的是：Client 上一個來源實體同一時刻只有一個 `R`（Kernel 的 Exclusive），搬動在 Client 是一次 `Insert` 換目標、沒有「先拿掉再加上」的中間狀態——除了第 6.4 節的可見性改變（那時 Client 本來就不該知道它在哪）。
- **防複製**：物品是實體，Client 上同一個物品只有一個實體、一個 `ItemIn`，不可能同時在兩處。第 8 節 `[nr-conservation]` 用隨機的搬動、可見性、刪除、丟包驗：任何時刻 Client 的每個來源至多在一個目標的清單裡；穩定後（全部看得到、不再丟包）Client 的每個來源與 Match 相同。
- **K3 的風險點**：不回滾的來源在 Client 的 World 裡，目標卻被回滾的 `Restore` 刪掉時，Kernel 會拿掉來源而伺服器不重送。確認點只往前走、伺服器生成的實體之後的回滾不會刪掉（`net.zh-Hant.md:363`），所以照現在的保證不會發生；第 8 節 `[nr-k3-holder-survives-rollback]` 守，破了就停（第 11 節）。

### 6.7 計數與診斷

- `ReplicaDrop::RelationshipRejected`：Client 套用一個來源時 Kernel 拒了（目標不活著）。`kReplicaDropCount` 7 → 8。照第 6.4 節的規則應為 0；不是 0 代表 net 的規則漏了一種情況。
- `PeerLedger` 加 `relationshipsWithheld`：伺服器因為目標不在那個 Client 而沒算進遮罩的來源格數（累計），給作者看可見性設定的效果。
- `NetReplicaState` 加 `relationshipsWaiting`：K3 因目標還不在 World 而留在 `waitingDirect` 的格數（累計）。

### 6.8 目標被刪時的處理順序（彙整）

| 誰被刪 | Match | Client（K1、K2） | Client（K3） |
|---|---|---|---|
| 目標被刪，關係是 `Detach`（`ItemIn`） | Kernel：目標的子樹 → 每個來源的 OnRemove → 拿掉（#387 第 6.4 節） | 同一則：第一趟拿掉來源（OnRemove 時目標還活著）、第二趟刪目標 | 不回滾的來源第一趟直接拿掉；目標在確認點的回滾刪 |
| 目標被刪，關係是 `Despawn`（`ChildOf`） | Kernel 連帶刪來源（深度優先前序） | 第二趟刪目標，Client 的 Kernel 連帶刪來源；來源自己的刪除 op 找不到實體、不改結果 | 目標與來源都在確認點的回滾刪（`Restore` 不展開 `Despawn`，各自的 `Exited`） |
| 目標只是這個 Client 看不到 | 不變 | 第一趟拿掉來源、第二趟刪目標（`WhileVisible`）或隱藏（`Placed` 不受影響，來源照留） | 同左；目標在確認點退出 |
| 來源自己被刪 | Kernel 從目標清單拿掉 | 第二趟刪來源，Kernel 拿掉 | 確認點 |

**和 Match 的差**：Client 上 `Detach` 來源的 OnRemove 跑的時候目標還活著（第一趟），Match 上跑的時候目標已不在。寫進 net 頁的限界：Client 上的 hook 與 observer 讀到的是「這個關係在這個 Client 不再成立」，不是「伺服器做了什麼」。

### 6.9 範圍的限界（本批不做）

- 只有關係來源可以複製的實體，要當目標就得是 `Placed`（第 6.4 節不遞迴）。有點名的需要時是 RC-NT10。
- 目標側的順序不跨端（Q-C）。
- `sync_related_entities`（相關實體的值同一則）：GYO 的目標側由 Kernel 推出，關係本身不需要；有點名的產品要「父子的值同一 tick 一起到」時是 RC-NT11。
- 每 tick 每玩家新增可見物品的預算（U4 追加的翻找）：I4 起，接 `PeerVisibility`；本批只量第 9 節的成本。
- Client 自己插入或拿掉一個複製的來源：不擋（P11），伺服器下一次的值或結構會蓋掉；寫進 net 頁。
- 連帶複製（replicon 讓子跟著父的可見性）：不做；可見性是作者的 `PeerVisibility`。

### 6.10 和 #387 的介面依賴

本批只用 #387 head a909f6ba 的公開介面：`Kernel::kRelationshipSource<T>`、`kRelationshipTarget<T>`、`R::kRelationship`（`.target`、`.onTargetDespawn`、`.sources`）、`R::TargetOf`、`RelationshipTarget<R>`、`ExclusiveWorld::Insert`／`Remove`／`SpawnWithId`／`Despawn`、`RejectedRelationship`。#387 合併前這些介面若改，回到本宣告改寫再交核准。

---

## 7. Design Invariants 與相關文件的改動（草稿；最終文字在合併前核准時定）

**net 頁（`net.zh-Hant.md`）**：
- **NT-9 補句**：「關係的來源側照一般元件複製，目標編號原樣上 wire；目標側不複製（`Replicate<RelationshipTarget<R>>` 編譯期拒），Client 的 Kernel 由來源推出。」
- **NT-11（新）關係的複製**：「(1) 收到的來源一律插入，不就地寫；(2) 伺服器只在目標在那個 Client 存在時（`Placed`，或看得到且有非關係的複製元件）把來源算進那個 Peer 的遮罩；(3) Client 一則結構更新分三趟：拿掉關係來源 → 其他 → 設關係來源；(4) K3 不回滾的來源等目標在 World 裡才寫；(5) 協議雜湊收複製的關係來源的宣告（Q-B (A)）。目標側的順序不跨端保證。」守衛：第 8 節的 `[nr-…]`；突變 `nr-…`。
- **NT-8**：理由加 `RelationshipRejected`（第 6.7 節）。
- **第 8 節的限界**：拿掉「父子關係不在本線…K8 的待辦」那一條（`net.zh-Hant.md:276`），改指第 15 節（新節：關係的複製）。
- **RC-NT10（新）**：有點名的產品需要「只有關係來源的實體當目標」或 Client 要知道看不到的目標（第 6.4 節 (B) 的情況）。
- **RC-NT11（新）**：有點名的產品需要相關實體的值同一則到（replicon `sync_related_entities`）。
- **RC-NT5** 不變；本設計沒有在 Client 放對映或狀態的副本。

**其他文件**：
- `authority.zh-Hant.md`：限界加一句「目標側的順序不跨端，`Mark` 關係時 Mark 來源側」（第 6.3 節）。
- `rollback.zh-Hant.md`：R-2 前提 8 後加一句「K3 Client 上會回滾的關係，來源與目標的進出都走入口」（第 6.6 節）；不改條文。
- `kernel-relationship-general-declaration.zh-Hant.md` 第 6.9 節：#387 的檔，本批不改（第 10 節）；#387 合併後由主會話或本卡在合併前核准時補一句指向本宣告。
- dev_log：`docs/dev_logs/2026_11_29_gyo2_net_relationship.zh-Hant.md`（或實作那天的日期），和實作同一變更提交。
- `README.md`（v2 索引）：加本宣告一行（放在最後，避開 #387 改的那一行）。

---

## 8. 判定、測試與突變

### 8.1 案例（`tests/common/net/RelationshipReplicationTests.cpp`，新的 `net.relationship` 組，`cpu` 標籤；標記 `[nr-…]`）

測試用的關係在測試檔裡宣告（`TestItemIn{holder, slot}`＝`Detach`、`ChildOf` 用 Kernel 的；`TestSeat`＝`One`），不放進 Engine。

| 標記 | 做什麼 | 判定 |
|---|---|---|
| `[nr-basic]` | Match 生成持有者 H 與物品 I（`ItemIn{H}`） | Client 的 I 有 `ItemIn{H}`；H 的目標側＝[I]；`RejectedRelationship` 0、`RelationshipRejected` 0 |
| `[nr-same-update-order]` | I 的編號小於 H、同一 tick 生成 | 同上（第三趟） |
| `[nr-only-relationship]` | 實體只有一個複製元件、而且是關係來源，目標看得到 | 第三趟生成，關係成立 |
| `[nr-move]` | `ItemIn` 從 A 換到 B（都看得到） | Client 一次 `Insert`：沒有 OnRemove／OnAdd 以外的中間狀態，任何一幀 I 只在一個清單 |
| `[nr-target-hidden]` | H 對 Peer 看不到、I 看得到；之後再看得到 | 看不到期間 Client 的 I 沒有 `ItemIn`、`relationshipsWithheld` 增加；再看得到時 `ItemIn{H}` 回來（不靠 I 的值改變） |
| `[nr-childof-parent-hidden]` | `ChildOf`：父看不到、子看得到 | 子在 Client 留著、沒有 `ChildOf`；父回來時 `ChildOf` 回來 |
| `[nr-target-despawn-detach]` | Match 刪 H | Client 的 I 留著、沒有 `ItemIn`；H 不在；計數 0 |
| `[nr-target-despawn-linked]` | `ChildOf`：Match 刪父 | 兩端子都被刪；`MissingTarget` 0 |
| `[nr-placed-target]` | 目標是 `Placed`、對 Peer 看不到 | 來源照送、關係成立 |
| `[nr-server-only-target]` | 目標沒有複製元件 | Client 沒有來源；`relationshipsWithheld` 增加 |
| `[nr-value-after-removal]` | 結構拿掉來源之後，較早的值才到 | 不加回（`SetIfPresent` → `Missing`） |
| `[nr-protocol-hash]` | 兩端對同名關係宣告不同動作；另一組沒有關係的登記 | 前者 `ProtocolMismatch`；後者雜湊與改之前寫死的值相同 |
| `[nr-k3-direct-waits]` | K3，`ItemIn` 不回滾；I 早就在，H 這一刻才進可見範圍 | `ItemIn` 等到 H 活著才寫；`RelationshipRejected` 0；`relationshipsWaiting` 增加 |
| `[nr-k3-holder-survives-rollback]` | K3，上一案之後連續回滾 | `ItemIn` 一直在（第 6.6 節的風險點） |
| `[nr-k3-rolled-back]` | K3，作者把 `TestItemIn` 與目標側都登記成會回滾 | Client 第 P 步的 `Digest` 等於 Match 的（`net.k3` 的比法，只 Mark 來源側） |
| `[nr-conservation]` | 隨機的生成、搬動、可見性切換、刪除，丟包與亂序（固定種子三個） | 每一幀：Client 每個來源至多在一個目標清單、每個來源指向的目標活著；最後全部看得到、停止丟包後：Client 的每個來源與 Match 相同；`RelationshipRejected` 0 |
| `[nr-seat-one]` | `One` 的關係：兩個來源先後指向同一個座位 | Client 的目標側最多一個，和 Match 的集合相同 |

負向編譯樣本（`tests/common/net/compile_fail/`，沿用 Kernel 的寫法）：`Replicate<Kernel::Children>`、`Replicate<RelationshipTarget<TestItemIn>>` 編譯期拒，訊息標記 `GYO_NET_REJECT_REPLICATE_RELATIONSHIP_TARGET`。

### 8.2 突變（`net_mutations.json`，前綴 `nr-`；D184：只跑相關的與新加的）

| 名字 | 改什麼 | 預期殺它的 |
|---|---|---|
| `nr-no-withhold` | `peerMask` 不看目標在不在 | `[nr-target-hidden]`、`[nr-server-only-target]` |
| `nr-withhold-placed` | `Placed` 目標也算不在 | `[nr-placed-target]` |
| `nr-remove-not-first` | 第一趟併回第二趟 | `[nr-childof-parent-hidden]` |
| `nr-set-not-last` | 第三趟併回第二趟 | `[nr-same-update-order]` |
| `nr-only-relationship-not-deferred` | 全是關係來源的實體在第二趟生成 | `[nr-only-relationship]` |
| `nr-set-if-present-inserts` | `SetIfPresent` 不看有沒有就插入 | `[nr-value-after-removal]` |
| `nr-hash-ignores-kind` | 雜湊不收動作 | `[nr-protocol-hash]` |
| `nr-hash-changes-plain` | 沒有關係的登記也多寫一段 | `[nr-protocol-hash]` |
| `nr-k3-no-target-wait` | `waitingDirect` 不等目標 | `[nr-k3-direct-waits]` |
| `nr-rejected-uncounted` | `RelationshipRejected` 不計 | `[nr-k3-direct-waits]`（等的條件拿掉時才有）— 實作時確認能殺，殺不掉就寫成等價、拿掉 |

`net_mutations.json` 既有的 `nt-*` 裡 find 落在改動範圍的（`Replication.hpp:724-753` 的 apply、`ApplyStructure`、`peerMask`、`Hash`），照 D184 一起重跑；`expect` 不放寬。

### 8.3 判定的變更

- 預期不變：既有 `net.*` 全部；`net.replication` 的協議雜湊相關判定（沒有關係的登記雜湊不變）；核心 PvP 的權威 digest 與 `report` 行（第 9 節）。
- 預期改變：`kReplicaDropCount` 7 → 8，讀 `drops` 陣列大小的測試（若有寫死 7 的）改成用常數——實作第 1 步列出、交合併前核准；**不改任何判定的值**。
- 變了就停（第 11 節）。

### 8.4 受け入れ判定

| # | 判定 | 怎麼看 |
|---|---|---|
| J-1 | 第 8.1 節全部通過，三平台 L1 | CI |
| J-2 | 第 8.2 節新突變全部被殺，相關 `nt-*` 照舊被殺 | 本機 `run_mutations`（背景、加逾時） |
| J-3 | 核心 PvP A/B：權威 digest 逐位元組相同、`report` 行（含協議雜湊）相同 | `CorePvpScript` 照 #387 第 10 節的比法；證據放主 checkout `build/evidence/gyo2-net-relationship/` |
| J-4 | 成本：一千個物品實體（`ItemIn` 指向 8 個持有者）、2 個 Peer，`ReplicateOut` 每 tick 時間與 bytes，有規則與沒規則各量 | `NetBudget.cpp` 的量法；只記錄、不設門檻（第 11 節超過 10% 停） |

---

## 9. 權威 A/B

核心 PvP 本批不複製任何關係：協議雜湊、權威 digest、`report` 行預期**完全相同**。比法照 #387 宣告第 10 節（gyo2 合併基準 vs 本分支，同一支腳本、同一個種子）。I1 開始複製 `ItemIn` 時的變化是 I1 的 A/B。

---

## 10. 子批、模型與檔位；和其他卡的檔案

**上段**（網路協議、公開介面、wire 的寫法）：小模型不用。

```
v8-arch-gyo2-net-relationship
├─ 宣告（本稿）                                         ｜Opus／high
├─ 第 1 步 net：套用一律插入、目標側拒、三趟、遮罩規則、K3 等目標、雜湊、計數 ｜Opus／high（三趟與 K3 的等：xhigh 的候選，見下）
├─ 第 2 步 測試 [nr-…]、負向樣本、突變 nr-                     ｜Opus／high
├─ 第 3 步 文件（net 頁 NT-9／NT-11／RC、權威與回滾頁的一句、dev_log）｜Opus／medium
├─ 第 4 步 設計審查（照批次表〈每批的設計審查〉）                ｜Opus／high
└─ 純粹な Code Review                                        ｜Fable／high（navigator 的規則）
```

- 實作者＝審查者以外的驗證者：計畫沒另指派時照實作者（Opus）。
- xhigh：第 1 步的「三趟的先後」與「K3 等目標」是時序邏輯（ギアボックスの xhigh の定義）；`xhigh-only-for-investigation` 下平常用 high，**要不要局部用 xhigh 交使用者**（Q-D）。

**和其他卡碰不碰同一批檔**：

| 卡 | 它改的 | 本批改的 | 重疊 |
|---|---|---|---|
| #387 Kernel 通用 Relationship | `engine/ecs/kernel/**`、`tests/common/kernel/**`、`tests/common/rollback/StrategyTests.cpp`、kernel 的 `mutations.json`、`kernel.zh-Hant.md`、`rollback.zh-Hant.md`、`system-contract-page.zh-Hant.md`、v2 `README.md` | `engine/modules/net/**`、`tests/common/net/**`、`net_mutations.json`、`net.zh-Hant.md`、`authority.zh-Hant.md`（一句）、`rollback.zh-Hant.md`（一句）、v2 `README.md`（一行）、新 dev_log | 程式不重疊。`rollback.zh-Hant.md` 與 `README.md` 兩邊都動：實作在 #387 合併後才開始，fetch＋merge `gyo2` 之後再改，不 rebase |
| I1 統合宣告（W1 卡，#390） | `games/object_fps_pvp/**`、`weapons/weapons.json`、`mode-config-declaration.zh-Hant.md`、I1 的宣告 | 不碰 `games/`、資料檔 | 無。I1 依賴本批的契約：(1) `ItemIn` 的 codec 由遊戲寫（目標欄原樣上 wire）；(2) 看不到的持有者 → Client 上物品沒有 `ItemIn`；(3) 目標側順序不跨端，主／副武器用 `slot` 判；(4) `Mark<ItemIn>`、不要 `Mark<HeldItems>` |
| 換槍 #384 | `games/object_fps_pvp/**` | 不碰 | 無 |
| 渲染 B1 | render Module、shader | 不碰 | 無 |

---

## 11. 停止條件

- #387 合併時介面和第 6.10 節列的不同 → 停，改宣告。
- 要改 Kernel（`engine/ecs/kernel/**`）才做得到 → 停（RC-NT3）。
- 要在 Client 存一份伺服器的來源值、或用 observer 認出 Kernel 的移除才做得到 → 停（那是 Q-A 的 (B)，換做法要使用者定）。
- `[nr-k3-holder-survives-rollback]` 或 `[nr-conservation]` 失敗、而原因是回滾刪掉了伺服器生成的目標 → 停（第 6.6 節的風險點成真，要和回滾 Module 一起看）。
- 核心 PvP 的 digest、`report` 行、既有 `net.*` 任何判定變了 → 停。
- J-4 的 `ReplicateOut` 時間在沒有關係的情況下增加超過 10%、或有關係的情況超過 2 倍 → 停，比做法。
- 時間：估計 1 天半（第 1 步半天、第 2 步半天、第 3～4 步半天）；超過 1.5 倍、或單一問題卡超過 2 小時 → 停下回報（`time-box-and-decision-gate`）。

---

## 12. 要使用者定的（A/B/C 標）

**Q-A 目標不在 Client 時怎麼辦**（第 6.4 節）
- **A（建議）**：伺服器只在目標在那個 Client 存在時送來源；Client 一則結構更新分三趟。理由：目標「之後離開」時帳本與 Client 一致，不在 Client 存伺服器值的副本（NT-1）；`Despawn` 關係的子不會被 Client 連帶刪。偏離 Bevy 生態（replicon 佔位、lightyear 等），衝突點與膠水在第 3.2 節、第 5 節。
- B：Client 等（lightyear `PendingChildOf` 一般化）。
- C：不處理，Kernel 拒＋計數。
- D：佔位實體（replicon）。

**Q-B 關係的宣告進哪個 hash**（第 6.5 節；#387 Q2 留下的）
- **A（建議）**：net 的協議雜湊，只對複製的關係來源多寫一段；沒有關係的登記雜湊不變。
- B：權威的 consistency fingerprint（另開權威卡）。
- C：都不收。

**Q-C 目標側的順序跨端相同嗎**（第 6.3 節）
- **A（建議）**：不保證；要順序用來源的資料欄（`slot`）。同 Bevy／replicon。
- B：保證：要把順序上 wire、Client 照伺服器的順序放回——目標側只有 Kernel 寫，Client 得用 `RestoreSet::Column` 放回，會碰 Kernel 的契約（RC-NT3），不建議。

**Q-D 第 1 步「三趟的先後」與「K3 等目標」用不用 xhigh**（第 10 節）
- **A（建議）**：high，靠第 8 節的案例與突變；`[nr-conservation]` 用三個種子＋丟包。
- B：這兩段局部 xhigh，做完降回 high。

另外可選：動工前核准前，要不要對本宣告跑一次敵對式檢查（Opus／high，脈絡分離：只給本稿與元的要求）。#387 的宣告跑過一次（blocker 3）。

### 12.1 本卡照原始碼、命名規範、職責清單自己判的（有異議再改）

- 不做編號對照表（NT-9 已核准）。
- `Replicate<RelationshipTarget<R>>` 編譯期拒（DI-KS 29 的延伸，replicon 也只複製來源）。
- `SetIfPresent` 對關係來源先看有沒有再插入（NT-3「新的蓋舊的」的延伸）。
- 新計數的名字（`RelationshipRejected`、`relationshipsWithheld`、`relationshipsWaiting`）。
- 遮罩規則不遞迴（只有關係來源的實體要當目標就得是 `Placed`），寫進限界與 RC-NT10。
- 不做 `sync_related_entities`（RC-NT11）。
- 不提供 Engine 的 `ChildOf` codec（作者給；沒有點名的需要）。

---

## 13. 檢查與核准

- 修訂 0（本稿）→（若使用者要）敵對式檢查 → 使用者定 Q-A～Q-D → 修訂 → 使用者本人在主會話動工前核准 → 等 #387 合併 → 實作第 1～4 步 → 合併前核准。
