# 事前宣告：關係的網路同步（`v8-arch-gyo2-net-relationship`）

更新：2026-11-29（修訂 4）。Owner：net Module（GYO2 主會話開出的任務卡）。**狀態：宣告，等動工前核准。** 核准前不實作；實作等 #387 合併後才開始。

經過：
- 修訂 0（5463c8c3）：照卡片寫。
- 修訂 1（22fdf48d）：反映使用者在 side chat 對 Q-A 的方向修正（主會話轉來，gyo2 HANDOFF 028effe1 的 `v8-arch-gyo2-net-relevance-not-line-of-sight`；**不是核准**，Q-B～Q-D 使用者還沒看）。原話（依序）：「首先，Client看不到，但是數據裡有嗎？」「這個核心問題不是AK應該如何，而是敵人應該如何，AK只是身上的物件，我看不到敵人，同樣我也看不到AK。」「但是這裡我得說一下，目前不要考慮作弊的事，這裡有個很麻煩的問題。如果我和敵人隔著一堵牆，那麼雙方的數據應該都下放到對應的client中。要不然，你無法判斷2個client什麼時候會越過這堵牆。後續我還有技能有加速。如果我的機器上感知不到（例如手臂露出牆角什麼的），我根本無法做戰術選擇，」「你先去交叉對比我的說法，看看成熟實作是怎麼做的（考慮防作弊是最麻煩的，而且更本無法杜絕，只能提高門檻，這個對於我們來說，成本就不可想像了）」「轉過去。」改動：(1) 「看不到」寫明是 net 的相關性過濾（`PeerVisibility`），不是視線；三家都沒有內建視線剔除（第 3.3 節查證）；(2) Q-A 改成「物品的可見性要不要跟著持有者、由誰做」，原本的四個選項降成邊角情況的子題 Q-A2；(3) 「三趟」重寫存在的理由（第 6.4 節），並發現修訂 0 漏的一種情況：關係的換目標走 Unreliable 的值、舊目標同一 tick 離開時 Client 會永久丟掉關係——改成關係來源的變更走結構更新（第 6.2 節）；(4) 補三家原始碼對照（第 3 節）。
- 修訂 2（ce1c383c）：記下使用者定的 Q-B（主會話轉來，gyo2 HANDOFF 1cf96e41 的 `v8-arch-gyo2-net-relationship-qb`；**不是核准**，Q-A 等使用者看修訂 1 的改寫，Q-C、Q-D 使用者還在看）。原話：「照建議，就是做個簡單的結構校驗。」Q-B 選 (A)：第 6.5 節、第 7 節、第 12 節標成已定；其他內容不變。
- 修訂 3（1a45738a）：記下使用者定的 Q-C（主會話轉來，gyo2 HANDOFF ee32f412 的 `v8-arch-gyo2-net-relationship-qc`；**不是核准**，Q-A（修訂 1 的改寫）與 Q-D、敵對式檢查使用者還在看）。原話：「照建議」。Q-C 選 (A)：第 3.4 節、第 6.3 節、第 6.9 節、第 12 節標成已定；其他內容不變。
- **修訂 4（這一份）**：記下使用者定的 Q-D（主會話轉來，gyo2 HANDOFF d71fb43d 的 `v8-arch-gyo2-net-relationship-qd`；**不是核准**，Q-A（修訂 1 的改寫）與要不要做敵對式檢查使用者還沒定）。原話：「照建議，如果判斷重要性，可以局部用Fable」；side chat 問用法後選「B」。Q-D 選 (A)，另加一層局部的純粹 Code Review：第 10 節、第 12 節；其他內容不變。

根據：
- HANDOFF `v8-arch-gyo2-kernel-relationship-q3`（使用者 2026-11-29「這個照推薦。」）：#387 Q3 選 (B)，關係的網路同步另開一批，排在 #387 與 I1 之間，I1 不必夾帶 net 的改動。
- `v8-arch-gyo2-kernel-relationship-q2`：關係要不要進握手的 hash，「等 Q3 定了再看」——本宣告第 6.5 節答。
- `v8-arch-gyo2-relationship-mechanism-only`：GYO 的關係不定義內容，只提供機制。
- `v8-arch-gyo2-inventory-u1`～`-u6`：物品＝實體；U4 只回滾每 tick 的值，撿起／丟下／搬動只在 Match 改、Client 照收到的寫；使用者附帶「這個地方是最容易出複製 bug 的地方」。
- `v8-arch-gyo2-authority-hash-not-fixed-needs`：hash 的機制要對任何內容都成立，不依賴當下的玩法需求。
- `v8-arch-gyo2-net-relevance-not-line-of-sight`（修訂 1 的根據，見上）。
- `v8-arch-gyo2-parallel-render-b1-net-relationship`：本卡先寫宣告、開 draft PR、停下等核准。

讀的版本：`origin/gyo2` 028effe1；#387 的 PR（yojinn-io/GYO-Engine#387，分支 `claude/gyo2-kernel-relationship-general`）head **a909f6ba**（實作完成、等 L1、未合併）——本宣告裡 Kernel 的介面都以這個 head 為準。參考實作：bevy_replicon 本機 `d80c849`；lightyear 本機 `736e1695`；Unity Netcode 本機 7.2.0（`c4cabf4`）。行號都是這些版本的。

---

## 0. 先用遊戲講

撤離射擊裡，敵人 P（實體 80）身上背著一把 AK（實體 50）：Match 上 AK 有 `ItemIn{holder = 80, slot = 主武器}`，Kernel 替 P 維護 `HeldItems = [50]`。

**「看得到」是什麼**：net 的相關性（`PeerVisibility`，`engine/modules/net/include/engine/net/Replication.hpp:471-506`）——伺服器要不要把一個實體的資料送給這個 Client。**不是視線**：隔著牆的敵人照樣送（Client 才能預測他什麼時候越過牆、看到手臂露出牆角、加速技能也來得及反應）。目前不考慮防作弊。判斷標準由作者寫（Engine 只提供 `PeerVisibility`）；Object_PvP 開打後全部都送（`games/object_fps_pvp/src/world/PvpWorld.cpp:756-762`），不改。

| 情境 | Client 上應該看到的 | 現在 |
|---|---|---|
| P 和 AK 同一 tick 生成 | AK 在 P 身上 | 複製不了：`ItemIn` 的套用走 `Modify`，編譯期就拒（第 1 節） |
| AK 從箱子搬到 P 身上 | AK 從箱子的清單移到 P 的清單，任何時刻只在一處 | 同上 |
| P 不在這個 Client 的相關範圍（作者的規則，例：開打前、或距離） | P 不送，**AK 也不送**（AK 只是 P 身上的東西）；P 進來時 AK 一起進來 | 無 |
| P 被刪（死亡、離場） | AK 留下、`ItemIn` 拿掉（`ItemIn` 是 `Detach`） | 無 |
| 父子（`ChildOf`，`Despawn`） | 子跟著父進出 | 無 |

這一批只做 net 這一側的機制：讓**任何**作者宣告的關係（`ItemIn`、`ChildOf`、作者的其他關係）能從 Match 複製到 Client。`ItemIn` 的型別、欄位、放置規則是 I1 的（統合宣告在定，P8）；本宣告裡的 `ItemIn`／`HeldItems` 都只是遊戲的例子。

---

## 1. 現況（讀程式與 git）

| 項目 | 現況 | 位置 |
|---|---|---|
| 編號 | 伺服器配的實體在 Client 用同一個編號；元件裡的 `EntityId` 原樣上 wire、不用對照表 | NT-9，`net.zh-Hant.md:446`；`Replication.hpp:741`（`SpawnWithId`） |
| 收到的值怎麼寫 | 已有的格用 `ExclusiveWorld::Modify<T>` 就地寫，沒有才 `Insert` | `Replication.hpp:724-753` |
| 關係的來源側能不能就地寫 | 不能：`Modify<T>` 對來源與目標側都編譯期拒 | #387 head 的 `Params.hpp:1018-1021`（`GYO_KERNEL_REJECT_RELATIONSHIP_EXCLUSIVE_MODIFY`） |
| 結論 | **現在連 `ChildOf` 都複製不了**：`Replicate<ItemIn>` 一登記就編譯失敗 | #387 宣告第 3 節、第 6.9 節 |
| `ExclusiveWorld::Insert` 一個來源 | 當場套用；目標不活著 → 回 `false`、留 `RejectedRelationship{TargetNotAlive}`，舊值不動 | #387 head 的 `Executor.cpp:643-653` |
| 目標被刪時 Client 的 Kernel | 照宣告處理來源：`Detach` 拿掉、`Despawn` 連帶刪 | #387 宣告第 6.4 節 |
| 結構與值 | 結構（生成、刪除、遮罩變化，變了的實體帶全部值）Ordered Reliable、整則套用；其他值 Unreliable、分則 | `net.zh-Hant.md` 第 8 節；`Replication.cpp:283-` |
| 結構更新的套用順序 | 一則裡的 op 照實體編號升冪，一個 op 做完才下一個 | `engine/modules/net/src/Replication.cpp:775-951`；伺服器照 id 走訪 `:400-401` |
| 相關性 | 每個 Peer 的遮罩：`PeerVisibility::Sees` 看不到的實體遮罩是 0；私人元件只對 `ShowPrivate` 的 Peer；沒有「跟著另一個實體」的做法 | `Replication.cpp:379-390`（`peerMask`）；`Replication.hpp:471-506` |
| `Placed` 實體 | 兩端各自放；看不到時 Client 留著（`WhenHidden`），只有伺服器刪掉才刪 | `Replication.hpp:509-533`；`Replication.cpp:407-430` |
| K3 的直接寫 | 不回滾的複製元件在實體還不在 World 時留著（`waitingDirect`），實體出現後那一幀寫 | `Replication.cpp:705-714`、`:1268-1290` |
| 協議雜湊 | `"gyo.net.registrations/3;"` 起頭，`c:名字:版本;` | `Replication.cpp:23-33`；`NetModule.cpp:34`；`Handshake.cpp:28` |
| 一致性指紋 | 權威的 `ConsistencyFingerprintOf`，不含關係的動作 | `NetModule.cpp:296-297`；#387 宣告第 6.8 節 |
| 測試 | `net.<group>` 都是 `cpu` 標籤（CI 會跑，MemoryLink）；突變在 `docs/architecture/target/v2/scripts/net_mutations.json` | `tests/common/net/CMakeLists.txt:21-22` |
| 核心 PvP | 沒有複製任何關係（第一人稱模型的 `ChildOf{kViewCamera}` 是 Client 自己的）；開打前每個連線只看得到自己控制的玩家與 `Placed`，開打後全部 | `games/object_fps_pvp/src/client/ClientWorld.cpp:970-988`；`PvpWorld.cpp:756-762` |

---

## 2. 前提表

| # | 前提 | 誰定的／出處 | 掛在上面的決定 |
|---|---|---|---|
| P1 | Kernel 只負責「A 指向 B」、反向清單、B 被刪時照宣告處理 A；關係的內容由作者定義 | 使用者 2026-11-29（`-relationship-mechanism-only`） | 全部：net 不認得 `ItemIn`、不知道什麼是物品 |
| P2 | 兩端同號，元件裡的 `EntityId` 原樣上 wire | 使用者核准（NT-9） | 第 6.1 節：不做對照表 |
| P3 | 目標側只有 Kernel 寫（`Restore` 放回除外），來源側只能插入或拿掉 | DI-KS 29（#387） | 第 6.2、6.3 節 |
| P4 | 一個 World 的 Kernel 狀態永遠兩邊一致：來源指著的目標一定活著 | DI-KS 30、31（#387） | 第 6.4 節：Client 也不能有指向不在的實體的來源 |
| P5 | `ItemIn` 不回滾；撿起／丟下／搬動只在 Match 改，Client 照收到的寫（慢一 RTT） | 使用者 2026-11-29（U4 (a)） | 第 6.6 節 |
| P6 | 防複製：搬動＝改 `ItemIn` 一個值、無中間狀態；守恆測試 | 使用者 2026-11-29（U4 附帶要求） | 第 6.2 節（走結構）、第 8 節 `[nr-conservation]` |
| P7 | 物品只有 Server 生成 | 使用者 2026-11-29（U4、U6） | Client 不會有自己生成的物品 |
| P8 | `ItemIn{holder, slot}` 的形狀、裝備欄、`weapons.json` 是 I1 統合宣告的 | 使用者 2026-11-29（`-inventory-integration`） | 第 10 節：本批不碰 |
| P9 | net 不存判定資料的副本 | NT-1 | Q-A2 不建議「Client 存一份伺服器的值」 |
| P10 | 錯誤只告訴外面發生了什麼，丟棄都有理由、有計數 | `v8-arch-gyo2-errors-inform-not-prescribe`；NT-8 | 第 6.7 節 |
| P11 | 底層不替誤用加守衛 | 使用者 2026-11-21／22 | 第 6.9 節 |
| P12 | 建機制這一輪，保守的選項會被上層蓋住 | `v8-arch-gyo2-mechanism-not-conservative` | 第 6.6 節：回滾與不回滾的關係都支援 |
| P13 | ECS 相關以 Bevy（含生態）為主參考，偏離寫衝突點與膠水量 | `v8-arch-gyo2-hierarchy-bevy-and-primary-reference` | 第 3 節 |
| P14 | hash 的機制對任何內容都成立 | 使用者 2026-11-29（`-authority-hash-not-fixed-needs`） | 第 6.5 節 |
| P15 | 核心 PvP 是回歸基準，用權威 digest 的 A/B 證明 | `v8-arch-gyo2-object-pvp-route-a` | 第 9 節 |
| P16 | 「看不到」＝相關性過濾，不是視線；隔牆的雙方資料都送；目前不考慮防作弊；相關性的標準由作者定；Object_PvP 開打後全送不改；物品的可見性跟著持有者 | 使用者 2026-11-29（`-net-relevance-not-line-of-sight`） | Q-A；第 6.4 節 |

**誰要解決（Engine 還是作者）**：

| 問題 | 誰 | 理由 |
|---|---|---|
| 收到的來源怎麼寫進 Client 的 World（插入、不就地寫） | Engine（net） | 只有 net 寫收到的值；作者碰不到這條路 |
| 一則結構更新裡的先後（持有者較晚生成、舊目標同一 tick 離開） | Engine（net） | 只有 net 知道一則裡的 op 與先後；作者在 System 裡做時，Kernel 的「目標不活著」已經在 net 套用時發生了 |
| 哪些實體和這個 Client 相關（距離、隊伍、開打前） | 作者 | 遊戲規則（`PeerVisibility`）；P16 |
| 物品跟著持有者 | Q-A：Engine 提供機制（A）或作者寫進規則（B） | 第 6.4 節 |
| 兩端的關係宣告不同 | Engine（net 的握手） | 只有握手能在連上前比兩端 |
| 一格放幾把、清單的意義 | 作者 | #387 Q6；P1 |

---

## 3. 參考實作

### 3.1 相關性與「跟隨」

| 問題 | bevy_replicon | lightyear（建在 replicon 上） | Unity Netcode 7.2.0 |
|---|---|---|---|
| 相關性由誰定 | 作者：`ClientVisibility` 是每個 client 一份的遮罩（`src/server/visibility/client_visibility.rs:9-33`），由作者登記的 `VisibilityFilter` 自動更新或手動設（`:53-60`）；filter 的範圍可以是整個實體或幾個元件（`src/shared/replication/visibility.rs:12`、`:62`、`:33`） | 作者：`gain_visibility`／`lose_visibility`（`crates/replication/replication/src/visibility/immediate.rs:120-160`），另有 rooms（`visibility/room.rs`） | 作者：預設 `GhostRelevancyMode.Disabled`＝全部都送；`SetIsRelevant`／`SetIsIrrelevant` 時由作者填相關集合（`Runtime/Snapshot/GhostRelevancy.cs:13-31`） |
| 有沒有「跟著另一個實體」 | **沒有**：visibility 的程式裡沒有關係、父子的處理（`src/server/visibility.rs`、`src/server/visibility/*.rs`、`src/shared/replication/visibility.rs` 都不認得 `Relationship`）；只有「相關實體的值同一則送」（`src/server/related_entities.rs:20-53`），不管可見性 | **有，對關係型別泛型**：`HierarchySendPlugin<R: Relationship>`（`crates/replication/replication/src/hierarchy.rs:470-534`）讓 R 的來源帶 `ReplicateLike{root}`（`:412-429`），可見性往下推（`immediate.rs:273-320`）、新加入的成員拉根的狀態（`:322-345`）；預設登記 `ChildOf`（`lib.rs:277`），`input_bei` 另登記 `ActionOf<C>`（`crates/inputs/input_bei/src/plugin.rs:122`）——作者選哪種關係要跟隨 | **有，執行期由作者加減**：`GhostGroup`（`Runtime/Snapshot/GhostGroup.cs:6-24`）；成員跟根的相關性、成員自己的相關性設定無效（`Documentation~/ghost-groups.md:18`、`:25`）；文件的例子正是「玩家撿槍」：撿起時把槍加進玩家的 `GhostGroup`、丟下時拿掉（`ghost-groups.md:37-80`） |
| 成員自己設可見性時 | — | 成員明寫的優先，記 `VisibilityOverridden`，之後根的變化不再推給它（`immediate.rs:128-131`、`:212-223`、`:298-305`）；測試 `crates/tests/src/client_server/hierarchy.rs:404`（`test_hierarchy_visibility_child_override`） | 無效（`ghost-groups.md:25`） |
| 多層 | — | 以「最外層的根」為準（`immediate.rs:131`、`:218-220`） | 不支援巢狀（`ghost-groups.md:24`） |
| 測試 | — | 父失去可見性推給子：`hierarchy.rs:234-310`（`test_hierarchy_visibility_propagates_to_children`）；晚加的子也隱藏：`:312`；rooms 跟父：`:608`（`test_hierarchy_rooms_propagate_to_children`） | — |
| 已知的洞 | — | — | 根從相關變成不相關時，成員「被留下」（`ghost-groups.md:28`，2025-03 的已知問題） |
| 依距離 | — | — | `GhostDistanceImportance`：只決定**先後**（importance），不決定送不送（`Runtime/Snapshot/GhostDistanceImportance.cs:11-40`） |

### 3.2 關係本身怎麼複製

| 問題 | bevy_replicon | lightyear | Unity Netcode |
|---|---|---|---|
| 實體編號跨端 | 兩端不同，Client 收到時對映：`ServerEntityMap`（`src/lib.rs:138-140`；`src/shared/server_entity_map.rs:14-18`） | 同 replicon | ghost id＋spawn tick（`Runtime/SourceGenerators/Templates/DefaultTypes/GhostSnapshotValueEntity.NetCodeSourceGenerator.additionalfile:89-90` 寫、`:119-124` 讀） |
| 對映不到的目標 | 先生成一個空實體佔位：`get_mapped` 的 `or_insert_with(spawn_empty)`（`src/shared/replication/registry/ctx.rs:90-98`） | 對 `ChildOf` 不用佔位：`PendingChildOf` 記伺服器的父，父對映到了才插（`hierarchy.rs:45-56`、`:364-379`、`:388-405`）；註解說佔位對關係不安全（`:47-52`） | 弱參照：解不到是 `Entity.Null`（`Runtime/SourceGenerators/Source~/Documentation/code-gen-spec.md:207-213`），每次寫進元件時再解（`…additionalfile:49`） |
| 目標側 | 只複製 `ChildOf`，`Children` 在 Client 由插入維護（`src/lib.rs:255-261`） | 同 | 沒有執行期的關係 |
| 收到時 | Immutable 元件（Bevy 的關係來源都是）一律插入（`src/shared/replication/registry/receive_fns.rs:81-85`、`:144-152`） | 同 | — |
| 改值走哪條路 | 第一次是可靠的 insertion，之後的改值是 mutation（`src/server.rs:893-944`、`:946-968`） | 同；`HierarchySendPlugin` 另叫 `sync_related_entities::<R>()`（`hierarchy.rs:525`） | 成員與根同一個 snapshot（`ghost-groups.md:18`） |
| 協議雜湊 | 每種登記一個 `ProtocolPart`＋型別名（`src/shared/protocol.rs:53-61`、`:122-125`、`:142-155`）；握手時 Client 送（`src/client.rs:246`） | 同 | `GhostCollectionSystem.cs:139-147`（#387 Q2 引過） |

### 3.3 視線剔除

三家**都沒有**內建依視線剔除。查法：三個 repo 用 `grep -rIil "line.of.sight\|occlusion\|raycast"`（排除 `.git`），命中的只有 lightyear 的預測章節的射線範例（`book/src/concepts/advanced_replication/prediction.md:71-88`）、示範的命中判定（`demos/projectiles/src/hit_detection/client_reported.rs`）與 Unity 的物理射線說明（`ClientServerTickRate.cs:469`、`:681`；`GameObjectLayer/Netcode.cs:23`），都和相關性無關。Unity 只有距離的 importance（排先後）；replicon、lightyear 只有作者的過濾。Unreal 的 `NetCullDistanceSquared`、Valorant／CS:GO 的伺服器端遮擋、塔科夫整局全送，是 side chat 憑記憶的說法，**未讀原始碼、未確認**。

### 3.4 GYO 取哪些、偏離哪些

| 項目 | 決定 | 和 Bevy 生態的關係 | 衝突點與膠水量 |
|---|---|---|---|
| 來源側收到時一律插入（第 6.2 節） | 取 | 同 replicon `default_insert_write` | 膠水：`Replicate<T>` 的 `apply` 對來源側換一條路（約 20 行） |
| 目標側不複製、Client 的 Kernel 維護（第 6.3 節） | 取 | 同 replicon（`lib.rs:255-261`） | 無 |
| 編號不對映（第 6.1 節） | 不取 `ServerEntityMap` | **偏離**（已核准的 NT-9） | replicon 的佔位、lightyear 的 `PendingChildOf` 都是為「Client 還沒對映到」而有的；GYO 同號，「還沒到」只剩一則結構更新裡的先後（第 6.4 節） |
| 可見性跟隨（Q-A 的 A） | 取 lightyear 的**概念**：作者選哪種關係要跟隨 | 同 lightyear `HierarchySendPlugin<R>` | 偏離做法：lightyear 用另一個關係 `ReplicateLike` 與 observer 推狀態；GYO 在送的時候從 Kernel 的來源直接往上走到根（不加元件、不推狀態，第 6.4 節）。膠水：`peerMask` 的可見性換成「有效可見性」（約 50 行） |
| 成員明寫的可見性（Q-A1） | 建議跟隨優先 | **偏離** lightyear（明寫優先）、同 Unity | 使用者的原則「不會出現物品到了、持有者沒到」 |
| 關係來源的改值走結構（第 6.2 節） | 取 Unity「成員與根同一個 snapshot」的保證 | **偏離** replicon（mutation） | 衝突點：GYO 的值 Unreliable、結構 Reliable 分兩條路，換目標與舊目標離開同一 tick 時會丟關係（第 6.2 節）。膠水：帳本每個實體多一個戳記（約 30 行） |
| 同一則結構更新裡的先後（第 6.4 節） | 自己判：三趟 | replicon 靠佔位、lightyear 靠 `PendingChildOf` 不需要 | 膠水：`ApplyStructure` 分三趟（約 60 行） |
| 協議雜湊收關係的宣告（Q-B） | 建議收 | 同 replicon「每種登記一個 part」 | 約 10 行；沒有關係的登記雜湊不變 |
| 目標側的順序跨端相同（Q-C） | 已定：不保證（Q-C (A)） | 同 Bevy／replicon | 無 |
| `sync_related_entities` 的值同一則 | 本批只對關係來源做（走結構）；相關實體的其他值不做 | lightyear 對跟隨的關係都開 | RC-NT11 |

---

## 4. 場景 × 設計的驗證（Q-A 選 A、Q-A1 選 (i)、Q-A2 選 (a) 時）

| 場景 | 關係 | Client 看到的 |
|---|---|---|
| 同一 tick 生成敵人與槍（槍的編號較小） | `ItemIn`（Detach，跟隨） | 第三趟才設 `ItemIn`，敵人已生成 → 成立 |
| 箱子 → 敵人（兩者都相關） | 同上 | 槍的 `ItemIn` 變了 → 那一 tick 槍走結構；第一趟 `Insert` 換目標，一步完成 |
| 敵人離開相關範圍 | 同上 | 槍跟著敵人：同一則裡兩個都刪；敵人回來時兩個一起生成、`ItemIn` 在 |
| 槍從 A 交給 B、A 同一 tick 離開相關範圍 | 同上 | 槍跟著 B、留下；第一趟換目標（B 已在），第二趟刪 A 時槍已不指向 A |
| 敵人被刪 | 同上 | 伺服器 Detach 已拿掉 `ItemIn`；第一趟拿掉、第二趟刪敵人；槍留下（伺服器的槍不再跟隨任何人，用自己的可見性） |
| 箱子裡的子彈盒、箱子在敵人背包裡 | `ItemIn` 兩層 | 往上走到根（敵人）：根相關則三個都送 |
| 父子 | `ChildOf`（Despawn，作者選跟隨） | 子跟著父進出；父被刪時兩端都連帶刪，子的刪除 op 找不到實體 → 不改結果（`Params.hpp:1149-1154`） |
| 作者沒讓某種關係跟隨、目標不相關 | 作者的關係 | Q-A2 的邊角：(a) 伺服器不送那個來源 |
| 目標是伺服器自己的實體（沒有複製元件） | 作者的關係 | Client 永遠沒有它 → Q-A2 (a) 不送來源 |
| 目標是 `Placed` | 作者的關係 | Client 一直有它 → 照送 |
| K3：槍在地上早就相關、敵人這一刻進入相關範圍並撿起 | `ItemIn` 不回滾 | 敵人要到確認點的回滾才進 World；`ItemIn` 在 `waitingDirect` 等到敵人活著才寫 |
| K3：作者把一種關係登記成會回滾 | 作者的關係 | 來源走入口，目標的進出也走入口，同一次確認點的回滾一起放回 |
| Object_PvP 開打後（全部都送） | — | 跟隨不改任何東西（`everything` 時每個實體都看得到） |

---

## 5. 這一題問的是什麼

修訂 0 把 Q-A 問成「AK 到了、持有者沒到時 Client 怎麼辦」。使用者指出問錯對象：該問的是**敵人**——看不到敵人，就同樣看不到他身上的 AK；AK 只是身上的物件。成熟的實作也是這樣分的（第 3.1 節）：送不送一個實體由作者的相關性決定；「身上的東西跟著人」是 lightyear `ReplicateLike` 與 Unity `GhostGroup` 的事，Unity 的文件就拿「玩家撿槍」當例子，列出不跟著時的毛病——遠處的玩家看起來空手、槍的 `HoldingPlayer` 參照指向已刪的實體（`ghost-groups.md:55-62`）。

所以：
- **Q-A**：物品（關係的來源）的可見性要不要跟著持有者（目標），由誰做。
- **Q-A2**：剩下的邊角——作者沒設跟隨、或規則寫成物品相關而持有者不相關——還是要有一條路不讓 Client 的 Kernel 收到指向不在的實體的來源。修訂 0 的四個選項移到這裡。

---

## 6. 設計（Contract）

### 6.1 目標的 `EntityId` 跨端怎麼對應

**不對應**：照 NT-9，伺服器的來源裡的目標編號原樣上 wire（作者的 codec 逐欄寫），Client 上同一個編號就是同一個實體。不加對照表、不加佔位實體。

### 6.2 登記與套用

- 作者照舊寫 `net.Replicate<ItemIn>("ItemIn", ItemInCodec(), options)`，兩端同樣的順序；`R` 是不是關係的來源側，net 用 #387 的 `Kernel::kRelationshipSource<R>` 在編譯期判斷。跟隨（Q-A 的 A）是 `ReplicateOptions` 的一欄（暫名 `.visibility = RelationshipVisibility::FollowTarget`，預設 `Own`），只有關係來源能給（其他型別給了是 `GYO_ASSERT`，同 `Replicate` 的其他登記錯誤）。
- **目標側不能登記**：`Replicate<Kernel::RelationshipTarget<R>>`（含 `Children`）編譯期拒，訊息指向「複製來源側，目標側由 Kernel 維護」。負向編譯樣本守。
- **來源側的改值走結構更新**（新；修訂 0 漏的）：一個實體的關係來源的值變了（換目標、或同目標新資料），那一 tick 對每個已有它的 Peer，這個實體算「結構有變」，它的全部複製元件的值併進那一則結構更新（現有規則，`net.zh-Hant.md` 第 8 節）。帳本每個實體多記一個戳記（上次可靠地送出關係來源時的 World 戳記），關係來源格的變更戳記比它新就重送結構。
  - 理由：值是 Unreliable、結構是 Reliable，兩條路互不等。槍從 A 換到 B、而 A 在同一 tick 離開這個 Client 時，A 的刪除走結構先到，Client 的 Kernel 因 `Detach` 拿掉槍的 `ItemIn{A}`；之後到的值 `ItemIn{B}` 是 `SetIfPresent`，槍已經沒有 `ItemIn` → `Missing`、丟掉；伺服器的帳本以為送過了、不會重送——槍在 Client 上永遠不在 B 身上。`Despawn` 關係更糟（子被連帶刪）。走結構後兩件在同一則、照第 6.4 節的先後套用。
  - 代價：撿起／丟下／搬動那一 tick，那個物品的全部值走可靠的路。這些是少數的事件，U4 也要它們不能丟（防複製）。每 tick 都換目標的關係（例：鎖定目標每 tick 改）會讓結構更新每 tick 都有它——寫進限界（RC-NT12 的候選）。
- **來源側的套用一律插入**：`ExclusiveWorld::Insert<R>`（換目標、或同目標新資料；#387 第 6.2 節：同目標再插入寫值並打 stamp）。CCR-8 照舊：bytes 相同就不寫。關係來源不再出現在值的訊息裡；萬一收到（舊版的伺服器不會連上：協議雜湊不同），照 `SetIfPresent` 先看有沒有、有才插入。
- `Insert` 被 Kernel 拒（目標不活著）：不寫、計 `ReplicaDrop::RelationshipRejected`（新的第 8 個理由）；Kernel 照常留 `RejectedRelationship`。照第 6.4 節應為 0。

### 6.3 反向清單在 Client 端由誰維護

**Client 的 Kernel**，和 Match 一樣由來源推出（#387 DI-KS 30）。net 不送、不寫目標側。

- 清單的**集合**兩端相同（Client 有的來源都指向 Client 有的目標）。
- 清單的**順序**（附掛先後）**不保證**兩端相同（**已定：Q-C (A)**，使用者 2026-11-29「照建議」，gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qc`）：Match 依 (planPos, recSeq) 附掛，Client 依收到與套用的先後（同一則裡依實體編號）。要順序的遊戲用來源的資料欄（例：`slot`）。
- 目標側的 `HashValue` 含順序，所以作者 `authority.Mark<HeldItems>()` 會讓兩端 digest 對不上——寫進權威頁與 net 頁的限界，不加守衛（P11）；作者要比的是來源側（`Mark<ItemIn>()`）。

### 6.4 可見性跟隨（Q-A）、邊角（Q-A2）、一則結構更新裡的先後

**Q-A 建議 (A)：net 提供「可見性跟隨目標」的機制，作者選哪種關係要跟隨。**

伺服器（`ReplicateOut` 的 `peerMask`）用「有效可見性」取代 `Sees(entity)`：
- 實體沒有任何「跟隨」的關係來源 → 照它自己的 `PeerVisibility`（現在的規則）。
- 實體有跟隨的關係來源 → 沿著跟隨的關係往上走到**根**（第一個沒有跟隨的關係來源的實體），有效可見性＝根的可見性（Q-A1 (i)：實體自己在 `PeerVisibility::entities` 裡有沒有都不看）。一個實體有兩種以上跟隨的關係（例：同時 `ItemIn` 與 `ChildOf` 都跟隨）時，每一條路的根都看得到才算看得到（每個目標都要在 Client 上，P4）。
- 往上走遇到環（`A` 在 `B` 裡、`B` 在 `A` 裡：Kernel 不擋，是遊戲規則）：環上的實體照各自的 `PeerVisibility`，計 `PeerLedger::followCycles`。
- `everything = true`（含沒有 `PeerVisibility` 的 Peer、Object_PvP 開打後）：每個實體都看得到，跟隨不改任何東西。
- 一 tick 每個 Peer 算一次、走過的結果記在那一 tick 的暫存（同一個根的多個成員不重走）。
- 不加元件、不推狀態（和 lightyear 的差）：成員隨時由 Kernel 的來源決定，撿起、丟下的那一 tick 有效可見性就跟著變。
- 私人元件（C-VIS2）照舊看自己的 `ShowPrivate`，不跟隨。

**(B)**：Engine 不管，作者在自己填 `PeerVisibility` 的 System 裡，讀持有者的目標側（`HeldItems`）把物品一起 `Show`／`Hide`（多層要自己往下走）。

**Q-A1（只在 A 下）成員自己在 `PeerVisibility` 裡被明寫時**：
- **(i) 跟隨優先（建議）**：同 Unity（`ghost-groups.md:25`）。物品不會比持有者先到（P16）。
- (ii) 明寫優先：同 lightyear `VisibilityOverridden`。作者可以讓某個物品單獨看得到，但會造成 Q-A2 的邊角。

**Q-A2（A、B 都要）來源看得到、目標卻不在那個 Client**——A 下：作者沒讓那種關係跟隨、Q-A1 選 (ii)、目標是伺服器自己的實體；B 下：作者的規則寫錯或漏寫：
- **(a) 伺服器不送那個來源（建議）**：一個關係來源的格，只有目標**在那個 Client 存在**時才算進那個 Peer 的遮罩。「存在」＝目標是伺服器上活著的 `Placed`（Client 一直有它），或目標的有效可見性為真、而且它的遮罩裡至少有一個不是關係來源的複製元件（不遞迴；只有關係來源可以複製的實體要當目標就得是 `Placed`，寫進限界）。被扣下的格計 `PeerLedger::relationshipsWithheld`——正常設定下是 0，不是 0 就告訴作者「你的相關性讓來源到了、目標沒到」（P10）。目標回來時那個實體的遮罩改變，照現有規則走結構、值併進同一則。
- (b) Client 等（lightyear `PendingChildOf` 一般化）：目標不在就記成 net 的本地元件，目標出現再插。問題：目標**之後離開**時 Client 的 Kernel 自己拿掉或連帶刪來源，伺服器不重送；要補，Client 得存一份每個來源的伺服器值（違反 NT-1）或用 observer 認出不是 net 做的移除。lightyear 本身靠 `ReplicateLike` 避開這種情況，沒有處理（`hierarchy.rs:45-56`、`:364-405`）。
- (c) 不處理：Kernel 拒＋計數。同 (b) 的洞，且沒有補；目標回來時關係不會回來。
- (d) 佔位實體（replicon `ctx.rs:90-98`）：之後真的實體到時同號被 `SpawnWithId` 拒；lightyear 的註解說對關係不安全（`hierarchy.rs:47-52`）。

**Client（`ApplyStructure`）一則結構更新分三趟**——跟隨之下仍然需要，理由（A、B 都一樣）：

| 趟 | 做什麼 | 沒有這一趟會怎樣（跟隨、(a) 都設好時仍會發生） |
|---|---|---|
| 第一趟 | 所有 op 裡關係來源的**拿掉**，以及**新目標在這一則之前就在 Client** 的關係來源的設值（換目標） | 槍從 A 交給 B、A 同一 tick 離開（第 4 節）：若先刪 A，Client 的 Kernel 先 `Detach` 掉 `ItemIn{A}`（多一次 OnRemove／OnAdd，不是一步的搬動）；`ChildOf` 的子從 A 換到 B 時更會被連帶刪掉 |
| 第二趟 | 照現在的順序做生成、刪除、`Placed` 的附掛／隱藏、非關係元件的加減與設值。生成時第一個元件如果是關係來源，改用第一個非關係元件生成；全部都是關係來源的實體留到第三趟生成 | — |
| 第三趟 | 其他關係來源的設值（新目標在這一則裡才生成的），照 op 的順序（實體編號升冪、同一個實體依 wire） | 敵人與槍同一 tick 進入相關範圍、槍的編號較小（槍在開局的戰利品點生成、敵人後來才連上；U6）：若照編號順序，設 `ItemIn` 時敵人還沒生成 → Kernel 拒，關係不成立 |

K3：
- 不回滾的來源（例 `ItemIn`，U4）照現在寫進 World 或進 `waitingDirect`；**加一個等的條件**：目標在 Client 的 World 還不活著（它的進入還在等確認點的回滾）時，那一格留在 `waitingDirect`，目標活著的那一幀再寫。拿掉照現在直接拿掉（第一趟）。例：槍在地上早就相關、敵人這一刻進入相關範圍並撿起（第 4 節）。
- 會回滾的來源走入口（`RollbackInbox::Value`／`Removed`），目標的進出也走入口（`Entered`／`Exited`），在同一次確認點的回滾裡一起放回，由 Kernel 的 `Restore` 維護（#387 第 6.3 節）。跟隨與 (a) 保證來源與目標在同一個 tick 進出，net 不需要另外等。

### 6.5 進不進 consistency fingerprint 或握手 hash（#387 Q2 留下的）（Q-B）

**已定：(A) 進 net 的協議雜湊**（使用者 2026-11-29：「照建議，就是做個簡單的結構校驗。」gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qb`）。用途照使用者的話，只做簡單的結構校驗：兩端認得的型別與關係的宣告是不是同一套。`NetRegistry::Hash`：一個複製的元件是關係來源時，那一段寫成 `c:名字:版本:rel=<目標側名字>,<detach|despawn>,<many|one>,<follow|own>;`（宣告取自 `R::kRelationship`，跟隨取自登記）；不是關係的登記照舊 `c:名字:版本;`，前綴維持 `/3`。

- 兩端把 `ItemIn` 宣告成不同動作、或一端跟隨一端不跟隨 → `ProtocolMismatch`，說明寫哪一項。#387 S8 指出的「偵測不到」在 net 這一側補上。
- **沒有關係的登記，雜湊的值不變**：核心 PvP 現在沒複製關係，它的 `report` 行（`tests/object_fps_pvp/script/CorePvpScript.cpp:503-516`）逐位元組相同（第 9 節）。I1 開始複製 `ItemIn` 時雜湊改變是預期的。
- 照 P14：雜湊收的是宣告的機制欄位，不收遊戲內容。
- Registry 指紋照 #387 Q2 (B) 不收。

| 選項 | 做法 | 理由與代價 |
|---|---|---|
| **(A) net 的協議雜湊（已選）** | 上面 | 同 replicon：每種登記一個 part＋型別（`protocol.rs:122-125`、`:142-155`）；所有 net 的 World（K1、K2、K3，有沒有權威策略）都比得到 |
| (B) 權威的 consistency fingerprint | 在 `ConsistencyFingerprintOf` 收關係表 | 它管「兩端算出同一個世界」，放進去會把格式和規則混在一起（主會話轉來的比較）；沒有權威策略的 World（K1）比不到 |
| (C) 都不收 | 兩端從同一份原始碼編 | 版本不一致時握手照樣通過，要到解碼才出錯（主會話轉來的比較） |

### 6.6 和回滾的關係（U4）

- **net 不決定回不回滾**：作者用回滾 Module 登記了那種關係（R-2 前提 8，#387 改寫）才走入口；沒登記就直接寫。兩條都支援（P12）。
- **U4 下的 `ItemIn`**：不回滾 → 直接寫；Client 不預測撿起／丟下／搬動。換槍、開槍回滾的是 `ActiveItem`、`Magazine`、`WeaponTiming` 這類每 tick 的值，不是關係。
- **pickup／drop 只在 Match**：遊戲規則（P5）。net 這一側保證：Client 上一個來源實體同一時刻只有一個 `R`（Kernel 的 Exclusive），搬動在 Client 是同一則結構更新裡的一次 `Insert`，沒有「先拿掉再加上」（第 6.4 節第一趟）。
- **防複製**：物品是實體，Client 上同一個物品只有一個實體、一個 `ItemIn`，不可能同時在兩處。第 8 節 `[nr-conservation]` 用隨機的搬動、相關性切換、刪除、丟包驗。
- **K3 的風險點**：不回滾的來源在 Client 的 World 裡，目標卻被回滾的 `Restore` 刪掉時，Kernel 會拿掉來源而伺服器不重送。確認點只往前走、伺服器生成的實體之後的回滾不會刪掉（`net.zh-Hant.md:363`），所以照現在的保證不會發生；`[nr-k3-holder-survives-rollback]` 守，破了就停（第 11 節）。

### 6.7 計數與診斷

- `ReplicaDrop::RelationshipRejected`：Client 套用一個來源時 Kernel 拒了。`kReplicaDropCount` 7 → 8。應為 0。
- `PeerLedger::relationshipsWithheld`：Q-A2 (a) 扣下的來源格數（累計）。
- `PeerLedger::followCycles`：跟隨遇到環的次數（累計）。
- `NetReplicaState::relationshipsWaiting`：K3 因目標還不在 World 而留在 `waitingDirect` 的格數（累計）。

### 6.8 目標被刪時的處理順序（彙整）

| 誰被刪 | Match | Client（K1、K2） | Client（K3） |
|---|---|---|---|
| 目標被刪，關係是 `Detach`（`ItemIn`） | Kernel：目標的子樹 → 每個來源的 OnRemove → 拿掉（#387 第 6.4 節） | 同一則：第一趟拿掉來源（OnRemove 時目標還活著）、第二趟刪目標 | 不回滾的來源第一趟直接拿掉；目標在確認點的回滾刪 |
| 目標被刪，關係是 `Despawn`（`ChildOf`） | Kernel 連帶刪來源（深度優先前序） | 第二趟刪目標，Client 的 Kernel 連帶刪來源；來源自己的刪除 op 找不到實體、不改結果 | 目標與來源都在確認點的回滾刪（`Restore` 不展開 `Despawn`，各自的 `Exited`） |
| 目標離開這個 Client 的相關範圍（跟隨） | 不變 | 來源跟著離開：同一則裡兩個都刪（`Despawn` 關係由連帶刪、另一個 op 不改結果） | 兩個都在確認點退出 |
| 目標離開相關範圍（不跟隨，Q-A2 (a)） | 不變 | 第一趟拿掉來源、第二趟刪目標；來源留著 | 同左；目標在確認點退出 |
| 來源自己被刪 | Kernel 從目標清單拿掉 | 第二趟刪來源，Kernel 拿掉 | 確認點 |

**和 Match 的差**：Client 上 `Detach` 來源的 OnRemove 跑的時候目標還活著（第一趟），Match 上跑的時候目標已不在。寫進 net 頁的限界：Client 上的 hook 與 observer 讀到的是「這個關係在這個 Client 不再成立」，不是「伺服器做了什麼」。

### 6.9 範圍的限界（本批不做）

- 相關性的規則（距離、隊伍、視線）：作者的（P16）。Engine 不加視線剔除；三家也沒有（第 3.3 節）。
- 防作弊：目前不考慮（P16）。
- 只有關係來源可以複製的實體，要當目標就得是 `Placed`（Q-A2 (a) 不遞迴）。有點名的需要時是 RC-NT10。
- 目標側的順序不跨端（Q-C (A)，已定）。
- 每 tick 都換目標的關係會讓那個實體每 tick 走結構（第 6.2 節）；有點名的產品這樣用、而且結構更新的大小或可靠佇列成了問題時是 RC-NT12。
- 相關實體的**其他值**同一則到（replicon `sync_related_entities`、Unity「成員與根同一個 snapshot」）：本批只讓關係來源走結構；Unity 文件說的「手先動、槍後到」這類值的不同步，有點名的需要時是 RC-NT11。
- 每 tick 每玩家新增可見物品的預算（U4 追加的翻找）：I4 起，接 `PeerVisibility`；本批只量第 8.4 節的成本。
- Client 自己插入或拿掉一個複製的來源：不擋（P11），伺服器下一次的結構會蓋掉；寫進 net 頁。

### 6.10 和 #387 的介面依賴

本批只用 #387 head a909f6ba 的公開介面：`Kernel::kRelationshipSource<T>`、`kRelationshipTarget<T>`、`R::kRelationship`（`.target`、`.onTargetDespawn`、`.sources`）、`R::TargetOf`、`RelationshipTarget<R>`、`ExclusiveWorld::Insert`／`Remove`／`SpawnWithId`／`Despawn`／`ReadColumn`、`RejectedRelationship`。#387 合併前這些介面若改，回到本宣告改寫再交核准。

---

## 7. Design Invariants 與相關文件的改動（草稿；最終文字在合併前核准時定）

**net 頁（`net.zh-Hant.md`）**：
- **NT-9 補句**：「關係的來源側照一般元件複製，目標編號原樣上 wire；目標側不複製（`Replicate<RelationshipTarget<R>>` 編譯期拒），Client 的 Kernel 由來源推出。」
- **NT-11（新）關係的複製**：「(1) 收到的來源一律插入，不就地寫；來源的改值走結構更新；(2) 作者選了跟隨的關係，來源的有效可見性＝往上走到根的可見性（Q-A）；(3) 伺服器只在目標在那個 Client 存在時把來源算進那個 Peer 的遮罩（Q-A2 (a)）；(4) Client 一則結構更新分三趟；(5) K3 不回滾的來源等目標在 World 裡才寫；(6) 協議雜湊收複製的關係來源的宣告與跟隨（Q-B (A)，已定）。目標側的順序不跨端保證。」守衛：第 8 節的 `[nr-…]`；突變 `nr-…`。
- **NT-1 (3)**：「可見性」加「跟隨」。**NT-8**：理由加 `RelationshipRejected`。
- **第 8 節的限界**：拿掉「父子關係不在本線…K8 的待辦」那一條（`net.zh-Hant.md:276`），改指第 15 節（新節：關係的複製）。
- **第 14 節（相關性）**：寫明「相關性不是視線；規則由作者定；跟隨見第 15 節」。
- **RC-NT10（新）**：有點名的產品需要「只有關係來源的實體當目標」，或 Client 要知道不相關的目標（Q-A2 (b) 的情況）。
- **RC-NT11（新）**：有點名的產品需要相關實體的其他值同一則到。
- **RC-NT12（新）**：每 tick 換目標的關係讓結構更新的大小或可靠佇列成了問題。

**其他文件**：
- `authority.zh-Hant.md`：限界加一句「目標側的順序不跨端，`Mark` 關係時 Mark 來源側」。
- `rollback.zh-Hant.md`：R-2 前提 8 後加一句「K3 Client 上會回滾的關係，來源與目標的進出都走入口」；不改條文。
- `kernel-relationship-general-declaration.zh-Hant.md` 第 6.9 節：#387 的檔，本批不改；#387 合併後在合併前核准時補一句指向本宣告。
- dev_log：實作那天的日期，和實作同一變更提交。
- `README.md`（v2 索引）：本宣告一行（修訂 0 已加）。

---

## 8. 判定、測試與突變

### 8.1 案例（`tests/common/net/RelationshipReplicationTests.cpp`，新的 `net.relationship` 組，`cpu` 標籤；標記 `[nr-…]`）

測試用的關係在測試檔裡宣告（`TestItemIn{holder, slot}`＝`Detach`、`ChildOf` 用 Kernel 的；`TestSeat`＝`One`），不放進 Engine。下表的「跟隨」指登記時選了 `FollowTarget`。

| 標記 | 做什麼 | 判定 |
|---|---|---|
| `[nr-basic]` | Match 生成持有者 H 與物品 I（`ItemIn{H}`） | Client 的 I 有 `ItemIn{H}`；H 的目標側＝[I]；`RejectedRelationship` 0、`RelationshipRejected` 0 |
| `[nr-same-update-order]` | I 的編號小於 H、同一 tick 生成 | 同上（第三趟） |
| `[nr-only-relationship]` | 實體只有一個複製元件、而且是關係來源 | 第三趟生成，關係成立 |
| `[nr-move]` | `ItemIn` 從 A 換到 B（都看得到），丟包 | 換目標走結構（值的則丟了也照樣到）；任何一幀 I 只在一個清單 |
| `[nr-move-old-leaves]` | I 從 A 換到 B、A 同一 tick 對 Peer 不相關；`TestItemIn` 與 `ChildOf` 各一次 | I 在 B、沒有 OnRemove（第一趟）；`ChildOf` 的子沒被連帶刪 |
| `[nr-follow-hidden]` | 跟隨：H 對 Peer 不相關 → 相關 | 不相關期間 Client 沒有 H 也沒有 I；回來時兩個一起、`ItemIn{H}` 在 |
| `[nr-follow-chain]` | 跟隨兩層：子彈盒在箱子、箱子在 H | 根 H 不相關時三個都不送，相關時三個都送 |
| `[nr-follow-wins]` | 跟隨：I 在 `PeerVisibility::entities` 裡、H 不在 | Q-A1 (i)：I 不送 |
| `[nr-follow-everything]` | 跟隨，`everything = true` | 和沒有跟隨時逐項相同 |
| `[nr-follow-cycle]` | 跟隨：A 在 B、B 在 A | 各照自己的可見性；`followCycles` 增加；不當掉 |
| `[nr-follow-drop]` | 跟隨：H 丟下 I（I 的 `ItemIn` 拿掉），I 自己相關／不相關各一次 | 丟下那一 tick 起 I 照自己的可見性 |
| `[nr-withhold]` | 不跟隨：H 不相關、I 相關；之後 H 相關 | Q-A2 (a)：Client 的 I 沒有 `ItemIn`、`relationshipsWithheld` 增加；H 回來時 `ItemIn{H}` 回來（不靠 I 的值改變） |
| `[nr-childof-parent-hidden]` | 不跟隨的 `ChildOf`：父不相關、子相關 | 子在 Client 留著、沒有 `ChildOf`（第一趟）；父回來時 `ChildOf` 回來 |
| `[nr-target-despawn-detach]` | Match 刪 H | Client 的 I 留著、沒有 `ItemIn`；H 不在；計數 0 |
| `[nr-target-despawn-linked]` | `ChildOf`：Match 刪父 | 兩端子都被刪；`MissingTarget` 0 |
| `[nr-placed-target]` | 目標是 `Placed`、對 Peer 不相關 | 來源照送、關係成立 |
| `[nr-server-only-target]` | 目標沒有複製元件 | Client 沒有來源；`relationshipsWithheld` 增加 |
| `[nr-protocol-hash]` | 兩端對同名關係宣告不同動作；一端跟隨一端不跟隨；另一組沒有關係的登記 | 前兩者 `ProtocolMismatch`；後者雜湊與改之前寫死的值相同 |
| `[nr-k3-direct-waits]` | K3，`ItemIn` 不回滾；I 早就相關，H 這一刻進入相關範圍並撿起 | `ItemIn` 等到 H 活著才寫；`RelationshipRejected` 0；`relationshipsWaiting` 增加 |
| `[nr-k3-holder-survives-rollback]` | K3，上一案之後連續回滾 | `ItemIn` 一直在 |
| `[nr-k3-rolled-back]` | K3，作者把 `TestItemIn` 與目標側都登記成會回滾 | Client 第 P 步的 `Digest` 等於 Match 的（`net.k3` 的比法，只 Mark 來源側） |
| `[nr-conservation]` | 隨機的生成、搬動、相關性切換、刪除，跟隨與不跟隨各一組，丟包與亂序（固定種子三個） | 每一幀：Client 每個來源至多在一個目標清單、每個來源指向的目標活著；最後全部相關、停止丟包後：Client 的每個來源與 Match 相同；`RelationshipRejected` 0 |
| `[nr-seat-one]` | `One` 的關係：兩個來源先後指向同一個座位 | Client 的目標側最多一個，和 Match 的集合相同 |

負向編譯樣本（`tests/common/net/compile_fail/`，沿用 Kernel 的寫法）：`Replicate<Kernel::Children>`、`Replicate<RelationshipTarget<TestItemIn>>` 編譯期拒，訊息標記 `GYO_NET_REJECT_REPLICATE_RELATIONSHIP_TARGET`。

### 8.2 突變（`net_mutations.json`，前綴 `nr-`；D184：只跑相關的與新加的）

| 名字 | 改什麼 | 預期殺它的 |
|---|---|---|
| `nr-follow-ignored` | 有效可見性不看跟隨 | `[nr-follow-hidden]` |
| `nr-follow-one-level` | 只往上走一層 | `[nr-follow-chain]` |
| `nr-follow-own-wins` | 實體自己在清單裡就算看得到 | `[nr-follow-wins]` |
| `nr-no-withhold` | `peerMask` 不看目標在不在 | `[nr-withhold]`、`[nr-server-only-target]` |
| `nr-withhold-placed` | `Placed` 目標也算不在 | `[nr-placed-target]` |
| `nr-relationship-as-value` | 關係來源的改值走值的路 | `[nr-move]`、`[nr-move-old-leaves]` |
| `nr-move-not-first` | 換目標（新目標已在）留到第三趟 | `[nr-move-old-leaves]` |
| `nr-remove-not-first` | 第一趟的拿掉併回第二趟 | `[nr-childof-parent-hidden]` |
| `nr-set-not-last` | 第三趟併回第二趟 | `[nr-same-update-order]` |
| `nr-only-relationship-not-deferred` | 全是關係來源的實體在第二趟生成 | `[nr-only-relationship]` |
| `nr-hash-ignores-kind` | 雜湊不收動作 | `[nr-protocol-hash]` |
| `nr-hash-ignores-follow` | 雜湊不收跟隨 | `[nr-protocol-hash]` |
| `nr-hash-changes-plain` | 沒有關係的登記也多寫一段 | `[nr-protocol-hash]` |
| `nr-k3-no-target-wait` | `waitingDirect` 不等目標 | `[nr-k3-direct-waits]` |

`net_mutations.json` 既有的 `nt-*` 裡 find 落在改動範圍的（`Replication.hpp:724-753` 的 apply、`ApplyStructure`、`peerMask`、`Hash`），照 D184 一起重跑；`expect` 不放寬。

### 8.3 判定的變更

- 預期不變：既有 `net.*` 全部；沒有關係的登記的協議雜湊；核心 PvP 的權威 digest 與 `report` 行（第 9 節）。
- 預期改變：`kReplicaDropCount` 7 → 8，讀 `drops` 陣列大小的測試（若有寫死 7 的）改成用常數——實作第 1 步列出、交合併前核准；**不改任何判定的值**。
- 變了就停（第 11 節）。

### 8.4 受け入れ判定

| # | 判定 | 怎麼看 |
|---|---|---|
| J-1 | 第 8.1 節全部通過，三平台 L1 | CI |
| J-2 | 第 8.2 節新突變全部被殺，相關 `nt-*` 照舊被殺 | 本機 `run_mutations`（背景、加逾時） |
| J-3 | 核心 PvP A/B：權威 digest 逐位元組相同、`report` 行（含協議雜湊）相同 | `CorePvpScript` 照 #387 第 10 節的比法；證據放主 checkout `build/evidence/gyo2-net-relationship/` |
| J-4 | 成本：一千個物品實體（`ItemIn` 指向 8 個持有者，跟隨與不跟隨各一次，`PeerVisibility` 只看得到一半）、2 個 Peer，`ReplicateOut` 每 tick 時間與 bytes；改之前與改之後各量 | `NetBudget.cpp` 的量法；只記錄、不設門檻（第 11 節超過就停） |

---

## 9. 權威 A/B

核心 PvP 本批不複製任何關係、開打後全部都送：協議雜湊、權威 digest、`report` 行預期**完全相同**。比法照 #387 宣告第 10 節（gyo2 合併基準 vs 本分支，同一支腳本、同一個種子）。I1 開始複製 `ItemIn` 時的變化是 I1 的 A/B。

---

## 10. 子批、模型與檔位；和其他卡的檔案

**上段**（網路協議、公開介面、wire 的寫法）：小模型不用。

```
v8-arch-gyo2-net-relationship
├─ 宣告（本稿）                                                   ｜Opus／high
├─ 第 1 步 net：插入、目標側拒、改值走結構、跟隨、扣下、三趟、K3 等目標、雜湊、計數 ｜Opus／high（Q-D (A)：全程 high，不用 xhigh）
├─ 第 2 步 測試 [nr-…]、負向樣本、突變 nr-                               ｜Opus／high
├─ 第 3 步 文件（net 頁 NT-9／NT-11／第 14、15 節／RC、權威與回滾頁的一句、dev_log）｜Opus／medium
├─ 第 4 步 設計審查（照批次表〈每批的設計審查〉）                          ｜Opus／high
├─ 第 1 步之後 局部的純粹 Code Review（三趟與 K3 等目標的程式範圍）     ｜Fable／high（Q-D；`pure-code-reviewer`）
└─ 純粋な Code Review（整批）                                            ｜Fable／high（navigator 的規則）
```

- 驗證者：計畫沒另指派時照實作者（Opus）。
- **第 1 步的時序邏輯（Q-D，已定）**（使用者 2026-11-29：「照建議，如果判斷重要性，可以局部用Fable」；side chat 問用法後選「B」：Fable 只對這段做純粹 Code Review，不當實作者。gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qd`）：
  - 第 1 步全程 Opus／high，不用 xhigh（使用者 11-19：xhigh 只在調查時用；這段是實作，後面有 CI、測試、突變把關）。
  - 寫完第 1 步後，另對這段跑一次局部的純粹 Code Review：Fable／high，用 `pure-code-reviewer`（定義有 model 與 effort），prompt 只給程式範圍（`ApplyStructure` 的三趟、`waitingDirect` 等目標的部分、`peerMask` 的有效可見性與扣下；以 commit 範圍或檔案＋行號給），不給設計意圖、計畫、經過（navigator〈純粹な Code Review〉）。
  - 本卡的判斷：**這段重要，會跑**——三趟的先後與 K3 的等是時序邏輯（ギアボックスの xhigh の定義に当たる種類），也是使用者說「最容易出複製 bug」的地方（U4）。
  - 指出的問題照設計審查的處理：採用的改進、不採用的寫理由，記在宣告與 dev_log。
  - navigator 規則不改：Fable 照舊只用在純粹 Code Review；整批的純粹 Code Review 照常另跑。

**和其他卡碰不碰同一批檔**：

| 卡 | 它改的 | 本批改的 | 重疊 |
|---|---|---|---|
| #387 Kernel 通用 Relationship | `engine/ecs/kernel/**`、`tests/common/kernel/**`、`tests/common/rollback/StrategyTests.cpp`、kernel 的 `mutations.json`、`kernel.zh-Hant.md`、`rollback.zh-Hant.md`、`system-contract-page.zh-Hant.md`、v2 `README.md` | `engine/modules/net/**`、`tests/common/net/**`、`net_mutations.json`、`net.zh-Hant.md`、`authority.zh-Hant.md`（一句）、`rollback.zh-Hant.md`（一句）、v2 `README.md`（一行，已加）、新 dev_log | 程式不重疊。`rollback.zh-Hant.md` 與 `README.md` 兩邊都動：實作在 #387 合併後才開始，fetch＋merge `gyo2` 之後再改，不 rebase |
| I1 統合宣告（W1 卡，#390） | `games/object_fps_pvp/**`、`weapons/weapons.json`、`mode-config-declaration.zh-Hant.md`、I1 的宣告 | 不碰 `games/`、資料檔 | 無。I1 依賴本批的契約：(1) `ItemIn` 的 codec 由遊戲寫（目標欄原樣上 wire）；(2) Q-A 選 A 時 I1 登記 `ItemIn` 時選跟隨，選 B 時 I1 的相關性規則要把物品跟著持有者 Show／Hide；(3) 目標側順序不跨端，主／副武器用 `slot` 判；(4) `Mark<ItemIn>`、不要 `Mark<HeldItems>` |
| 換槍 #384 | `games/object_fps_pvp/**` | 不碰 | 無 |
| 渲染 B1 | render Module、shader | 不碰 | 無 |

---

## 11. 停止條件

- #387 合併時介面和第 6.10 節列的不同 → 停，改宣告。
- 要改 Kernel（`engine/ecs/kernel/**`）才做得到 → 停（RC-NT3）。
- 要在 Client 存一份伺服器的來源值、或用 observer 認出 Kernel 的移除才做得到 → 停（那是 Q-A2 的 (b)，換做法要使用者定）。
- `[nr-k3-holder-survives-rollback]` 或 `[nr-conservation]` 失敗、而原因是回滾刪掉了伺服器生成的目標 → 停（第 6.6 節的風險點成真，要和回滾 Module 一起看）。
- 核心 PvP 的 digest、`report` 行、既有 `net.*` 任何判定變了 → 停。
- J-4：沒有關係的情況下 `ReplicateOut` 時間增加超過 10%、或有關係的情況超過 2 倍 → 停，比做法。
- 時間：估計 2 天（第 1 步 1 天、第 2 步半天、第 3～4 步半天）；超過 1.5 倍、或單一問題卡超過 2 小時 → 停下回報（`time-box-and-decision-gate`）。

---

## 12. 要使用者定的（A/B/C 標）

**Q-A 物品（關係的來源）的可見性要不要跟著持有者（目標）、由誰做**（第 6.4 節）
- **A（side chat 建議；本卡也建議）**：net 提供通用的「可見性跟隨目標」機制，作者在登記時選哪種關係要跟隨（例：`ItemIn`）；Engine 不知道什麼是物品。照 lightyear `HierarchySendPlugin<R>`（對關係型別泛型，`ChildOf` 與 `ActionOf<C>` 兩個用處）與 Unity `GhostGroup`（文件的例子就是玩家撿槍）；做法和 lightyear 不同：送的時候從 Kernel 的來源往上走到根，不加元件、不推狀態。
  - **Q-A1 成員自己在 `PeerVisibility` 裡被明寫時**：**(i) 跟隨優先（建議，同 Unity）**／(ii) 明寫優先（同 lightyear `VisibilityOverridden`；會造成 Q-A2 的邊角）。
- B：Engine 不管，作者在 `PeerVisibility` 規則裡自己把物品一起 Show／Hide（讀持有者的目標側，多層自己走）。每個遊戲各寫一份。

**Q-A2（A、B 都要）來源看得到、目標卻不在那個 Client**（作者沒設跟隨、Q-A1 選 (ii)、目標是伺服器自己的實體、或 B 的規則寫錯）
- **(a) 伺服器不送那個來源（建議）**：計 `relationshipsWithheld`，正常設定下是 0。目標回來時來源跟著回來。
- (b) Client 等（lightyear `PendingChildOf`）：目標之後離開時有洞，補洞要在 Client 存伺服器值的副本（違反 NT-1）。
- (c) 不處理：Kernel 拒＋計數；目標回來時關係不會回來。
- (d) 佔位實體（replicon）：之後真的實體同號被拒。

**三趟**不是選項：A、B 都需要（第 6.4 節的表：換目標時舊目標同一 tick 離開、新目標在同一則裡較晚生成）。修訂 1 另加「關係來源的改值走結構更新」（第 6.2 節），是修訂 0 漏的情況，A、B 都需要；有異議請提。

**Q-B 關係的宣告進哪個 hash**（第 6.5 節；#387 Q2 留下的）——**已定：A**（使用者 2026-11-29：「照建議，就是做個簡單的結構校驗。」gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qb`）
- **A（已選）**：net 的協議雜湊，只對複製的關係來源多寫一段（含跟隨）；沒有關係的登記雜湊不變，核心 PvP 的 `report` 預期完全相同。用途是簡單的結構校驗。理由：和 bevy_replicon 的 `ProtocolHash` 同一類，接上 #387 Q2 的判斷。
- B：權威的 consistency fingerprint——它管「兩端算出同一個世界」，放進去會把格式和規則混在一起。
- C：都不收——版本不一致時握手照樣通過，要到解碼才出錯。

**Q-C 目標側的順序跨端相同嗎**（第 6.3 節）——**已定：A**（使用者 2026-11-29：「照建議」。gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qc`）
- **A（已選）**：不保證；反向清單（例：`HeldItems`）兩端只保證成員相同。要分主副武器時看 `ItemIn` 的 `slot`，不看清單順序。同 Bevy／replicon。理由：清單的順序本身沒有意義，順序由 `slot` 決定；I1 的統合宣告已照「用 `slot` 判，不用清單順序」寫。
- B：保證兩端順序相同——要改 Kernel 維護反向清單的方式（或把順序上 wire、Client 用 `RestoreSet::Column` 放回），會碰到 #387 與 Kernel 的契約（RC-NT3）。

**Q-D 第 1 步「三趟的先後」與「K3 等目標」用不用 xhigh**（第 10 節）——**已定：A，另加一層局部的純粹 Code Review**（使用者 2026-11-29：「照建議，如果判斷重要性，可以局部用Fable」；side chat 問用法後選「B」：Fable 只對這段做純粹 Code Review，不當實作者。gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qd`）
- **A（已選）**：high，靠第 8 節的案例與突變；寫完後對這段另跑一次純粹 Code Review（Fable／high，`pure-code-reviewer`，prompt 只給程式範圍），見第 10 節。理由：xhigh 只在調查時用；想多一層不同模型的檢查，就用現有規則允許的純粹 Code Review。
- B：這兩段局部 xhigh，做完降回 high。

另外可選：動工前核准前，要不要對本宣告跑一次敵對式檢查（Opus／high，脈絡分離：只給本稿與元的要求）。

### 12.1 本卡照原始碼、命名規範、職責清單自己判的（有異議再改）

- 不做編號對照表（NT-9 已核准）。
- `Replicate<RelationshipTarget<R>>` 編譯期拒（DI-KS 29 的延伸，replicon 也只複製來源）。
- 跟隨往上走到根（同 lightyear 的「最外層的根」）；多種跟隨的關係要每個根都看得到；環照各自的可見性＋計數。
- 私人元件（C-VIS2）不跟隨。
- 新計數的名字（`RelationshipRejected`、`relationshipsWithheld`、`followCycles`、`relationshipsWaiting`）。
- Q-A2 (a) 的「存在」不遞迴（只有關係來源的實體要當目標就得是 `Placed`），RC-NT10。
- 相關實體的其他值同一則不做（RC-NT11）。
- 不提供 Engine 的 `ChildOf` codec（作者給；沒有點名的需要）。

---

## 13. 檢查與核准

- 修訂 0（5463c8c3）→ 使用者在 side chat 修正 Q-A 的方向 → 修訂 1（22fdf48d）→ 使用者定 Q-B (A) → 修訂 2（ce1c383c）→ 使用者定 Q-C (A) → 修訂 3（1a45738a）→ 使用者定 Q-D (A)＋局部純粹 Code Review → 修訂 4（本稿）→（若使用者要）敵對式檢查 → 使用者定 Q-A → 修訂 → 使用者本人在主會話動工前核准 → 等 #387 合併 → 實作第 1～4 步 → 合併前核准。
