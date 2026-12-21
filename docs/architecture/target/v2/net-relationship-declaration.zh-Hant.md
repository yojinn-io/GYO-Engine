<!-- batch: v2-net-relationship -->
# 事前宣告：關係的網路同步（`v8-arch-gyo2-net-relationship`）

更新：2026-11-30（修訂 9＋第 15 節實作紀錄）。Owner：net Module（GYO2 主會話開出的任務卡）。**狀態：動工前已核准（2026-11-30；修訂 7 的 Q-E 也已核准），實作完成，等合併前核准（第 15 節；替換的範圍已定 A，修訂 9）。**#387 已合併（2026-11-30，`gyo2` 的 merge commit 9037309f）。

經過：
- 修訂 0（5463c8c3）：照卡片寫。
- 修訂 1（22fdf48d）：反映使用者在 side chat 對 Q-A 的方向修正（主會話轉來，gyo2 HANDOFF 028effe1 的 `v8-arch-gyo2-net-relevance-not-line-of-sight`；**不是核准**，Q-B～Q-D 使用者還沒看）。原話（依序）：「首先，Client看不到，但是數據裡有嗎？」「這個核心問題不是AK應該如何，而是敵人應該如何，AK只是身上的物件，我看不到敵人，同樣我也看不到AK。」「但是這裡我得說一下，目前不要考慮作弊的事，這裡有個很麻煩的問題。如果我和敵人隔著一堵牆，那麼雙方的數據應該都下放到對應的client中。要不然，你無法判斷2個client什麼時候會越過這堵牆。後續我還有技能有加速。如果我的機器上感知不到（例如手臂露出牆角什麼的），我根本無法做戰術選擇，」「你先去交叉對比我的說法，看看成熟實作是怎麼做的（考慮防作弊是最麻煩的，而且更本無法杜絕，只能提高門檻，這個對於我們來說，成本就不可想像了）」「轉過去。」改動：(1) 「看不到」寫明是 net 的相關性過濾（`PeerVisibility`），不是視線；三家都沒有內建視線剔除（第 3.3 節查證）；(2) Q-A 改成「物品的可見性要不要跟著持有者、由誰做」，原本的四個選項降成邊角情況的子題 Q-A2；(3) 「三趟」重寫存在的理由（第 6.4 節），並發現修訂 0 漏的一種情況：關係的換目標走 Unreliable 的值、舊目標同一 tick 離開時 Client 會永久丟掉關係——改成關係來源的變更走結構更新（第 6.2 節）；(4) 補三家原始碼對照（第 3 節）。
- 修訂 2（ce1c383c）：記下使用者定的 Q-B（主會話轉來，gyo2 HANDOFF 1cf96e41 的 `v8-arch-gyo2-net-relationship-qb`；**不是核准**，Q-A 等使用者看修訂 1 的改寫，Q-C、Q-D 使用者還在看）。原話：「照建議，就是做個簡單的結構校驗。」Q-B 選 (A)：第 6.5 節、第 7 節、第 12 節標成已定；其他內容不變。
- 修訂 3（1a45738a）：記下使用者定的 Q-C（主會話轉來，gyo2 HANDOFF ee32f412 的 `v8-arch-gyo2-net-relationship-qc`；**不是核准**，Q-A（修訂 1 的改寫）與 Q-D、敵對式檢查使用者還在看）。原話：「照建議」。Q-C 選 (A)：第 3.4 節、第 6.3 節、第 6.9 節、第 12 節標成已定；其他內容不變。
- 修訂 4（4261e50a）：記下使用者定的 Q-D（主會話轉來，gyo2 HANDOFF d71fb43d 的 `v8-arch-gyo2-net-relationship-qd`；**不是核准**，Q-A（修訂 1 的改寫）與要不要做敵對式檢查使用者還沒定）。原話：「照建議，如果判斷重要性，可以局部用Fable」；side chat 問用法後選「B」。Q-D 選 (A)，另加一層局部的純粹 Code Review：第 10 節、第 12 節；其他內容不變。
- 修訂 5（bd4446fc）：使用者定敵對式檢查選 (A)（主會話轉來，gyo2 HANDOFF 1d627993 的 `v8-arch-gyo2-net-relationship-adversarial`；原話「照建議」；**不是核准**）。在修訂 4 上做了一次（Opus／high，脈絡分離）：blocker 2、should 9、nit 13，處理見第 14 節。最大的改動：(1) K3 的等目標加「目標的生成還沒決定過」（B1）；(2) 三趟的順序改成「生成 → 關係 → 刪除與其他」，並先完整解析再套用（B2、N9）；(3) Q-A2 加 (a′)「扣下整個來源實體」與 (a″)「每種關係由作者選」，建議 (a″) 預設 (a′)（S1，要使用者定）；(4) net 插入關係前先查目標（S4：Kernel 被拒時會拿掉原本的關係）；(5) 協議雜湊不收跟隨（S6）；(6) 測試與突變重寫（S9）。Q-A 仍未定。
- 修訂 5 補記（2026-11-30）：#387 合併進 `gyo2`（merge commit 9037309f，合併的 head 就是 a909f6ba）。對照合併後的程式：a909f6ba 到合併後的 `gyo2` 之間沒有改到 `engine/`、`tests/common/net/`、`tests/common/kernel/`、`tests/common/rollback/` 的程式（只有 CI 的警告閘門），第 6.10 節的介面都在，本宣告引用的 Kernel 與 net 的行號照舊。只改狀態，內容不變。
- 修訂 6（82660bf9）：使用者本人在主會話動工前核准（使用者 2026-11-30：「#390 #393 照推薦，核准」。gyo2 HANDOFF dda5a2e6 的 `v8-arch-gyo2-net-relationship-approved`）。照推薦定：**Q-A 選 A**、**Q-A1 選 (i)**、**Q-A2 選 (a″)**（預設 (a′)）；一併核准第 12.1 節自判的 S6（雜湊不收跟隨）、S8 部分採用（不遞迴，RC-NT10）。第 12 節標成已定；設計內容不變。
- 修訂 7（2bc5a9b9）：實作第 1 步先查三趟的前提，查到同一則結構更新裡同一個編號會有「刪＋生」（`Placed` 的路徑，第 6.11 節），照停止條件停下。使用者在 side chat 定方向（使用者在 side chat，主會話轉來；gyo2 HANDOFF 258a1713 的 `v8-arch-gyo2-net-tick-as-commit`；**不是核准**）：「我不想寫特例，如果 刪除有限成立，那麼 生+刪的順序就完全不可能實現了。」「喔對了，是一個tick內。」「其實也對，tick的時效很短。這個就是一次提交，類似 db的一次commit （crud）放在一起也是一個結果。」改動：(1) 三趟拿掉，改成「一則＝一次 commit」：伺服器每個編號一個淨結果（加「替換」），Client 先解析成結果再照一條規則套用（第 6.4 節）；(2) 第 6.11 節：伺服器現況的查證、替換的改法、和門那一批 `Placed` 契約的關係；(3) 第 3.5 節：兩家怎麼定義一包、有沒有替換；(4) 第 7、8、10、11、12 節跟著改；Q-E 交使用者定；估時 2 天半 → 3 天。
- 修訂 8：使用者本人在主會話核准修訂 7（使用者 2026-11-30：「#393 照推薦，核准」。gyo2 HANDOFF fb052422 的 `v8-arch-gyo2-net-relationship-qe-approved`）：Q-E 選 A（net 自己整則套用 C1～C5，不改 Kernel；替換 op 5、`kNetProtocolVersion` 5；限界多一對 OnRemove／OnAdd、RC-NT13）。第 12 節標成已定；設計內容不變。
- **修訂 9（這一份）**：替換的範圍（使用者 2026-11-30，side chat、主會話轉來；gyo2 HANDOFF 的 `v8-arch-gyo2-393-replace-scope`；**不是合併核准**）。原話：「先刪後加的問題？不是訂過了嗎？」看過推導後：「轉過去。」選 A，不是新的決定，是從 `-net-tick-as-commit`（一個 tick＝一次 commit，只送淨結果）推出來的：`Placed` 的同一個編號同一 tick 拿掉又放回，淨結果是同一扇門，是延續；替換只用在「先刪再生、換了一份」。修訂 5～8 寫的「新的那份生成或附上」範圍太寬，第 6.4、6.11、7 節照這兩點改寫；程式本來就照淨結果做（第 15.1 節偏離 2），沒改程式。

根據：
- HANDOFF `v8-arch-gyo2-kernel-relationship-q3`（使用者 2026-11-29「這個照推薦。」）：#387 Q3 選 (B)，關係的網路同步另開一批，排在 #387 與 I1 之間，I1 不必夾帶 net 的改動。
- `v8-arch-gyo2-kernel-relationship-q2`：關係要不要進握手的 hash，「等 Q3 定了再看」——本宣告第 6.5 節答。
- `v8-arch-gyo2-relationship-mechanism-only`：GYO 的關係不定義內容，只提供機制。
- `v8-arch-gyo2-inventory-u1`～`-u6`：物品＝實體；U4 只回滾每 tick 的值，撿起／丟下／搬動只在 Match 改、Client 照收到的寫；使用者附帶「這個地方是最容易出複製 bug 的地方」。
- `v8-arch-gyo2-authority-hash-not-fixed-needs`：hash 的機制要對任何內容都成立，不依賴當下的玩法需求。
- `v8-arch-gyo2-net-relevance-not-line-of-sight`（修訂 1 的根據，見上）。
- `v8-arch-gyo2-parallel-render-b1-net-relationship`：本卡先寫宣告、開 draft PR、停下等核准。

讀的版本：`origin/gyo2` 028effe1；#387 的 PR（yojinn-io/GYO-Engine#387，分支 `claude/gyo2-kernel-relationship-general`）head **a909f6ba**（寫宣告時未合併；2026-11-30 以這個 head 合併，merge commit 9037309f）——本宣告裡 Kernel 的介面都以這個 head 為準。參考實作：bevy_replicon 本機 `d80c849`；lightyear 本機 `736e1695`；Unity Netcode 本機 7.2.0（`c4cabf4`）。行號都是這些版本的。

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
| `ExclusiveWorld::Insert` 一個來源 | 當場套用；目標不活著 → 回 `false`、留 `RejectedRelationship{TargetNotAlive}`，**原本成立的關係被拿掉、跑 OnRemove**（修訂 5 改正，第 14 節 S4）；實體不在也回 `false` | #387 head 的 `Executor.cpp:629`、`:643-653`；`World.cpp:1160` |
| 目標被刪時 Client 的 Kernel | 照宣告處理來源：`Detach` 拿掉、`Despawn` 連帶刪 | #387 宣告第 6.4 節 |
| 結構與值 | 結構（生成、刪除、遮罩變化，變了的實體帶全部值）Ordered Reliable、整則套用；其他值 Unreliable、分則 | `net.zh-Hant.md` 第 8 節；`Replication.cpp:283-` |
| 結構更新的套用順序 | 伺服器寫的次序：帳本迴圈（刪除、`Hide`、`Placed` 的拿光，編號升冪）→ `goneHidden` → `placedGone` → 快照迴圈（生成、`Attach`、變更，編號升冪）；Client 照收到的次序一個 op 做完才下一個，邊讀邊套用 | `Replication.cpp:400-485`（伺服器）、`:775-951`（Client） |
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
| 物品跟著持有者 | Engine 提供機制，作者選哪種關係跟隨（Q-A 已定 A） | 第 6.4 節 |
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
| 一則結構更新＝一次 commit（第 6.4 節，Q-E） | 修訂 7：伺服器每個編號一個淨結果（加替換）；Client 先解析成結果，再照「連帶處理只碰到結果裡也不在的」套用 | 一包＝一個 tick 的結果，同 replicon、Unity（第 3.5 節）；替換是 GYO 自己要的（同號＋`Placed`） | 膠水：伺服器約 40 行（第 6.11 節）；`ApplyStructure` 改成解析＋C1～C5（約 150 行） |
| 協議雜湊收關係的宣告（Q-B） | 已定：收（不收跟隨） | 同 replicon「每種登記一個 part」 | 約 10 行；沒有關係的登記雜湊不變 |
| 目標側的順序跨端相同（Q-C） | 已定：不保證（Q-C (A)） | 同 Bevy／replicon | 無 |
| `sync_related_entities` 的值同一則 | 本批只對關係來源做（走結構）；相關實體的其他值不做 | lightyear 對跟隨的關係都開 | RC-NT11 |

### 3.5 一包的意思與「替換」（修訂 7，Q-E）

| 問題 | bevy_replicon（lightyear 的收送建在它上面，`lightyear/crates/replication/replication/Cargo.toml:64`） | Unity Netcode 7.2.0 |
|---|---|---|
| 一包是什麼 | 一個 tick 一則 update message，分段：對映 → 刪除 → 拿掉元件 → 改變（含生成），Client 照段套用（`src/client.rs:376-444`） | 一個 tick 一個 snapshot：先是刪除的 ghost 清單（`Runtime/Snapshot/GhostReceiveSystem.cs:498-558`），再是每個 ghost 的資料；生成與刪除排進佇列、之後的 System 做（`:547-551`，`GhostDespawnQueues`） |
| 送結果還是過程 | 結果：同一 tick 生了又刪的不送刪除（`src/server.rs:552-557`） | 結果（snapshot） |
| 同一個編號換了一份 | 不會發生：Bevy 的 `Entity` 帶世代，新的實體是不同的 `Entity`，Client 對映到另一個 Client 實體（`src/client.rs:672-700`） | 不會在同一包相遇：ghost id 等所有 Client 都確認了刪除才回收（`Runtime/Snapshot/GhostSendSystem.cs:2443-2452`）；身分是（ghost id，spawn tick）（`GhostReceiveSystem.cs:36-71`） |
| 有沒有「替換」 | 沒有（沒有需要） | 沒有（同上）；預先放好的 ghost（GYO 的 `Placed`）另有 `ServerDestroyedPrespawns` 記刪過的（`Runtime/Snapshot/GhostSendSystem.cs:677`），同 GYO 的 `placedGone` |
| 目標先刪、來源改掛到新目標同一包 | 刪除段先套用；Bevy 刪父時連帶刪子（`ChildOf` 的 linked spawn）。Client 的註解說實體「might have already been despawned because of hierarchy」（`src/client.rs:582-584`）。照程式推，改掛到新父的子會先被連帶刪掉；**沒跑、未確認**有沒有別處補 | — |

GYO 和兩家的差：GYO 兩端同號（NT-9）、`Placed` 的編號就是身分（門那一批 P1），所以同一個編號會在同一包裡「換一份」，兩家都碰不到這件事——替換是 GYO 自己要的結果種類。一包＝一個 tick 的結果，和兩家相同。

---

## 4. 場景 × 設計的驗證（Q-A 選 A、Q-A1 選 (i)、Q-A2 選 (a′) 時）

| 場景 | 關係 | Client 看到的 |
|---|---|---|
| 同一 tick 生成敵人與槍（槍的編號較小） | `ItemIn`（Detach，跟隨） | C2 先生成兩個（非關係元件），C4 設 `ItemIn` → 成立 |
| 箱子 → 敵人（兩者都相關） | 同上 | 槍的 `ItemIn` 變了 → 那一 tick 槍走結構；C4 `Insert` 換目標，一步完成 |
| 敵人離開相關範圍 | 同上 | 槍跟著敵人：同一則裡兩個都刪；敵人回來時兩個一起生成、`ItemIn` 在 |
| 槍從 A 交給 B、A 同一 tick 離開相關範圍（B 早就在） | 同上 | 槍跟著 B、留下；C1 就把槍改掛到 B（B 活著、不是離開的），C3 刪 A 時槍已不指向 A |
| 槍從 A 交給 B、A 同一 tick 離開、B 同一 tick 才進來 | 同上（或 `ChildOf`） | C1 先拿掉槍的關係（B 還不在）、C2 生成 B、C3 刪 A（槍不再指著 A，不被波及）、C4 槍掛到 B：`ChildOf` 的子不被連帶刪（第 14 節 B2） |
| 敵人死亡、同一 tick 生成屍體容器、物品搬進容器 | `ItemIn` | 同上：一步的搬動，沒有「掉在地上」的中間狀態 |
| 敵人被刪 | 同上 | 伺服器 Detach 已拿掉 `ItemIn`；C3 刪敵人時 Kernel 拿掉槍的 `ItemIn`（和 Match 一樣）；槍留下（伺服器的槍不再跟隨任何人，用自己的可見性；作者的規則要照常算它，第 6.4 節） |
| 箱子裡的子彈盒、箱子在敵人背包裡 | `ItemIn` 兩層 | 往上走到根（敵人）：根相關則三個都送 |
| 父子 | `ChildOf`（Despawn，作者選跟隨） | 子跟著父進出；父被刪時兩端都連帶刪，子的刪除 op 找不到實體 → 不改結果（`Params.hpp:1149-1154`） |
| 作者沒讓某種關係跟隨、目標不相關 | 作者的關係 | Q-A2 (a′)：整個來源實體不送（不會出現「物品到了、持有者沒到」） |
| 目標是伺服器自己的實體（沒有複製元件） | 作者的關係 | Client 永遠沒有它 → (a′) 整個來源不送；作者選 (a) 的關係只扣那一格 |
| 目標是 `Placed` | 作者的關係 | Client 一直有它 → 照送 |
| K3：槍在地上早就相關、敵人這一刻進入相關範圍並撿起 | `ItemIn` 不回滾 | 敵人要到確認點的回滾才進 World；`ItemIn` 在 `waitingDirect` 等 |
| K3：敵人退出還沒在確認點生效、下一 tick 又進來並撿起槍 | `ItemIn` 不回滾 | 舊的那份敵人還活著，但它的進入還沒決定過 → `ItemIn` 照樣等，不寫到舊的那份上（第 14 節 B1） |
| K3：作者把一種關係登記成會回滾 | 作者的關係 | 來源走入口，目標的進出也走入口，同一次確認點的回滾一起放回 |
| 門從 `Placed` 擺件變成一般實體（看得到或藏起中） | 指著門的作者的關係 | 一條替換：C1 保護結果裡還指著門的來源、C3 刪舊的門並生成新的、C4 掛回（第 6.11 節） |
| Object_PvP 開打後（全部都送） | — | 跟隨不改任何東西（`everything` 時每個實體都看得到）；持有者都是複製的玩家，(a′) 不扣任何東西 |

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

- 作者照舊寫 `net.Replicate<ItemIn>("ItemIn", ItemInCodec(), options)`，兩端同樣的順序；`R` 是不是關係的來源側，net 用 #387 的 `Kernel::kRelationshipSource<R>` 在編譯期判斷。跟隨（Q-A 的 A）與目標不在時的處理（Q-A2 選 (a″) 時才有）是 `ReplicateOptions` 的欄（暫名 `.visibility = RelationshipVisibility::FollowTarget`，預設 `Own`；`.whenTargetAbsent = WithholdEntity`／`WithholdComponent`，預設 `WithholdEntity`），只有關係來源能給（其他型別給了是 `GYO_ASSERT`，同 `Replicate` 的其他登記錯誤）。
- **目標側不能登記**：`Replicate<Kernel::RelationshipTarget<R>>`（含 `Children`）編譯期拒，訊息指向「複製來源側，目標側由 Kernel 維護」。負向編譯樣本守（`tests/common/net/` 現在沒有 `compile_fail/`，照 Kernel 的 `tests/common/kernel/compile_fail/` 與它的 CMake 寫法新建）。
- **來源側的改值走結構更新**（修訂 1）：一個實體的關係來源的值變了（換目標、或同目標新資料），那一 tick 對每個已有它的 Peer，這個實體算「結構有變」，它的全部複製元件的值併進那一則結構更新（現有規則，`net.zh-Hant.md` 第 8 節）。帳本每個實體多記一個戳記（上次可靠地送出關係來源時的 World 戳記），關係來源格的變更戳記比它新就重送結構。
  - 理由：值是 Unreliable、結構是 Reliable，兩條路互不等。槍從 A 換到 B、而 A 在同一 tick 離開這個 Client 時，A 的刪除走結構先到，Client 的 Kernel 因 `Detach` 拿掉槍的 `ItemIn{A}`；之後到的值 `ItemIn{B}` 是 `SetIfPresent`，槍已經沒有 `ItemIn` → `Missing`、丟掉；伺服器的帳本以為送過了、不會重送。走結構後兩件在同一則、照第 6.4 節的先後套用。
  - 代價：撿起／丟下／搬動那一 tick，那個物品的全部值走可靠的路。這些是少數的事件，U4 也要它們不能丟（防複製）。#387 的同目標同資料再插入也打 stamp：作者每 tick 都 `Insert` 同樣的值、或每 tick 換目標的關係（例：鎖定目標每 tick 改），會讓那個實體每 tick 走結構——寫進限界（RC-NT12）。
- **來源側的套用一律插入**：`ExclusiveWorld::Insert<R>`（換目標、或同目標新資料；#387 第 6.2 節：同目標再插入寫值並打 stamp）。CCR-8 照舊：bytes 相同就不寫。關係來源不再出現在值的訊息裡；萬一收到，照 `SetIfPresent` 先看有沒有、有才插入。
- **插入前先查目標**（第 14 節 S4、N3）：`ExclusiveWorld::Insert` 對「實體不在」與「關係不成立」都回 `false`（#387 head 的 `Executor.cpp:629`、`:652`），而且**目標不活著時 Kernel 會拿掉原本成立的關係、跑 OnRemove**（#387 head 的 `World.cpp:1160`）——被拒的插入會讓 Client 失去原本正確的關係，伺服器不會重送。所以 net 插入前先看目標活不活著：不活著就不呼叫 `Insert`、計 `ReplicaDrop::RelationshipRejected`（新的第 8 個理由），原本的關係留著。照第 6.4 節應為 0；不是 0 代表 net 的規則漏了一種情況，那個來源在 Client 上停在舊值，直到伺服器上它再變。

### 6.3 反向清單在 Client 端由誰維護

**Client 的 Kernel**，和 Match 一樣由來源推出（#387 DI-KS 30）。net 不送、不寫目標側。

- 清單的**集合**兩端相同（Client 有的來源都指向 Client 有的目標）。
- 清單的**順序**（附掛先後）**不保證**兩端相同（**已定：Q-C (A)**，使用者 2026-11-29「照建議」，gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qc`）：Match 依 (planPos, recSeq) 附掛，Client 依收到與套用的先後（同一則裡依實體編號）。要順序的遊戲用來源的資料欄（例：`slot`）。
- 目標側的 `HashValue` 含順序，所以作者 `authority.Mark<HeldItems>()` 會讓兩端 digest 對不上——寫進權威頁與 net 頁的限界，不加守衛（P11）；作者要比的是來源側（`Mark<ItemIn>()`）。

### 6.4 可見性跟隨（Q-A）、邊角（Q-A2）、一則結構更新裡的先後

**Q-A 建議 (A)：net 提供「可見性跟隨目標」的機制，作者選哪種關係要跟隨。**

伺服器的 `ReplicateOut` 裡**所有讀可見性的地方**都用「有效可見性」取代 `Sees(entity)`：快照迴圈的 `peerMask`（`Replication.cpp:379-390`）與帳本迴圈的 `Placed` 分支（`:412`，直接呼叫 `visibility->Sees`；不改的話，跟隨別人的 `Placed` 實體在根看不到時會送一個拿掉全部元件的 Change，而不是 Hide，第 14 節 S5）。
- 實體沒有任何「跟隨」的關係來源 → 照它自己的 `PeerVisibility`（現在的規則）。
- 實體有跟隨的關係來源 → 沿著跟隨的關係往上走到**根**（第一個沒有跟隨的關係來源的實體），有效可見性＝根的可見性**而且根在那個 Client 存在**（Q-A2 的「存在」）。Q-A1 (i) 下實體自己在 `PeerVisibility::entities` 裡有沒有都不看。一個實體有兩種以上跟隨的關係時，每一條路的根都要可見且存在。
- 往上走遇到環（`A` 在 `B` 裡、`B` 在 `A` 裡：Kernel 不擋，是遊戲規則）：環上的實體與掛在環上的實體（`X` 在 `A`、`A`↔`B`）都照各自的 `PeerVisibility`；`PeerLedger::followCycles` 在一個環**第一次被看到的那一 tick** 加一（不是每 tick 每格加）。
- `everything = true`（含沒有 `PeerVisibility` 的 Peer、Object_PvP 開打後）：每個實體都看得到，跟隨不改任何東西；Q-A2 的「存在」照樣檢查。
- 一 tick 每個 Peer 算一次、走過的結果記在那一 tick 的暫存（同一個根的多個成員不重走）。
- 不加元件、不推狀態（和 lightyear 的差）：成員隨時由 Kernel 的來源決定，撿起、丟下的那一 tick 有效可見性就跟著變。
- 私人元件（C-VIS2）照舊看自己的 `ShowPrivate`，不跟隨。
- **作者的規則要照常算跟隨中的實體**（第 14 節 S2）：物品一停止跟隨（丟下、持有者死亡）的那一 tick 就改看它自己的 `PeerVisibility`；作者的規則若只算持有者、沒算手上的物品，物品在 Client 上會被刪、下一 tick 再生成（K3 多一對 `Exited`／`Entered`）。寫進 net 頁：跟隨只是「暫時不看」作者對成員的判斷，作者仍要對每個實體給判斷，像沒有跟隨一樣。不另存上一 tick 的有效可見性（NT-1）。

**(B)**：Engine 不管，作者在自己填 `PeerVisibility` 的 System 裡，讀持有者的目標側（`HeldItems`）把物品一起 `Show`／`Hide`（多層要自己往下走）。**排程的要求**（第 14 節 S3）：那個 System 要排在所有改關係的 System 之後（例：PostUpdate）；排在撿起／丟下之前時，那一 tick 會錯——撿到看不到的人手上時物品被扣下一 tick（(a′) 下被刪、下一 tick 再刪一次無事；(a) 下鬆著一 tick），丟下時物品被刪、下一 tick 再生成。A 沒有這個要求（`ReplicateOut` 在 Main/Last 讀 Kernel 的來源）。

**Q-A1（只在 A 下）成員自己在 `PeerVisibility` 裡被明寫時**：
- **(i) 跟隨優先（建議）**：同 Unity（`ghost-groups.md:25`）。物品不會比持有者先到（P16）。限界：上面「作者的規則要照常算跟隨中的實體」。
- (ii) 明寫優先：同 lightyear `VisibilityOverridden`。作者可以讓某個物品單獨看得到，但會造成 Q-A2 的邊角。

**Q-A2（A、B 都要）來源可見、目標卻不在那個 Client**——A 下：作者沒讓那種關係跟隨、Q-A1 選 (ii)、目標是伺服器自己的實體（`everything = true` 時也會發生）；B 下：作者的規則寫錯或漏寫。

「目標在那個 Client **存在**」（三個 (a) 都用同一個定義，第 14 節 S8）：目標是伺服器上活著的 `Placed`（Client 一直有它），或目標的有效可見性為真、而且**這個 Peer 的**遮罩（`peerMask`，私人元件已濾掉）裡至少有一個不是關係來源的複製元件。不遞迴：只有關係來源可以複製的實體（例：除了 `ItemIn` 什麼都不複製的箱子）要當目標就得是 `Placed`，否則指向它的來源被當成目標不在——理由：遞迴要對關係圖做拓撲排序、處理環，而這種實體在 Client 上除了關係沒有任何資料；有點名的需要時是 RC-NT10。

- **(a′) 扣下整個來源實體（新；第 14 節 S1）**：來源的目標不在那個 Client 時，這個實體對那個 Peer 的遮罩是 0（不送；已送過的刪掉）；目標回來時整個實體一起生成。Client 上不會出現伺服器沒有過的狀態（「別人手上的槍躺在地上」）。代價：`ChildOf` 的父是伺服器自己的實體時（伺服器內部的父子，第 14 節 N10），子永遠不送。
- (a) 只扣下那一格：物品照送、沒有 `ItemIn`、看起來是鬆的（位置是被持有時的值）。修訂 1 的建議；敵對式檢查指出它等同視覺上的複製。
- **(a″) 每種關係由作者選 (a′) 或 (a)，預設 (a′)（建議）**：登記時的 `.whenTargetAbsent`（第 6.2 節）。物品類的關係用預設；`ChildOf` 這種「父可能是伺服器內部實體、子還是要送」的關係作者選 (a)。
- (b) Client 等（lightyear `PendingChildOf` 一般化）：目標**之後離開**時 Client 的 Kernel 自己拿掉或連帶刪來源，伺服器不重送；要補，Client 得存一份每個來源的伺服器值（違反 NT-1）或用 observer 認出不是 net 做的移除。lightyear 本身靠 `ReplicateLike` 避開，沒有處理（`hierarchy.rs:45-56`、`:364-405`）。
- (c) 不處理：Kernel 拒＋計數。#387 的 Kernel 被拒時還會拿掉原本成立的關係（`World.cpp:1160`）；目標回來時關係不會回來。
- (d) 佔位實體（replicon `ctx.rs:90-98`）：之後真的實體到時同號被 `SpawnWithId` 拒；lightyear 的註解說對關係不安全（`hierarchy.rs:47-52`）。

被扣下的計 `PeerLedger::relationshipsWithheld`：**從「送」變成「扣下」的那一刻加一**（不是每 tick 加）；(a′) 與 (a) 分開計。正常設定下是 0（`ChildOf` 選 (a) 而父是伺服器內部實體時不是 0，那是預期的）。目標回來時那個實體的遮罩改變，照現有規則走結構、值併進同一則。

**一則結構更新＝一次 commit（修訂 7，Q-E；使用者的方向 `v8-arch-gyo2-net-tick-as-commit`）**——A、B 都需要。修訂 5 的「三趟（生成 → 關係 → 刪除與其他）」拿掉：第 1 步的前提查證找到同一則裡同一個編號會有「刪＋生」（第 6.11 節），三趟會先生成（撞上活著的編號被丟，`-spawn-reject-drop-count-reason`）、再把它刪掉。

**伺服器：每個編號一個 tick 只送一個淨結果**（第 6.11 節查證）。結果只有四種：生成（`Spawn`，`Placed` 是 `Attach`）、刪除（`Despawn`；`Placed` 看不到時是 `Hide`）、改了（`Change`）、**替換**（新的 `Replace`＝5：舊的那份刪掉、新的那份整份生成）。「先生再刪」不送（快照裡沒有，帳本裡也沒有）；「刪生刪」只送刪除；「先刪再生、換了一份」（身分真的換了：`Placed` 擺件變成一般實體、`Placed` 刪掉後同號生成一般實體）送一條替換，不再送刪＋生兩條。`Placed` 的同一個編號拿掉又放回（淨結果是同一扇門）是延續，不送替換：Client 那份留著，它自己加的元件也在（修訂 9）。

**Client：先完整解析成「每個編號一個結果」，再整筆套進 World。** 任何一處 `Malformed` → 整則丟掉、計數，不套用任何 op（現在是邊讀邊套用，`Replication.cpp:782-946`，第 14 節 N9）。套用的規則只有一條：**Kernel 的連帶處理（目標被刪時拿掉或連帶刪來源，#387 第 6.4 節）只能碰到結果裡也不在的東西。** 照這條排出的順序：

| 步 | 做什麼 | 少了這一步、或順序反過來會怎樣 |
|---|---|---|
| C1 保護 | 這一則要刪或替換掉的實體（下稱「離開的」），凡是有複製的關係來源指著它、而結果裡那個來源還在、還有那種關係的：結果的目標現在就活著而且不是離開的 → 現在就 `Insert` 改掛；否則現在先 `Remove`，C4 再插 | 舊目標這一則被刪、來源改掛到這一則才生成的新目標（換手、屍體容器，第 14 節 B2）；或來源指著一個被替換的實體、結果還指著它（同號的新那份）：沒有這一步，C3 刪舊的時候 `ChildOf` 的子被連帶刪掉、`ItemIn` 被拿掉 |
| C2 生成 | `Spawn`：用第一個非關係元件 `SpawnWithId`（只有關係來源的實體留到 C4） | 敵人與槍同一 tick 進來、槍的編號較小（U6）：設 `ItemIn` 時敵人還沒生成 → 關係不成立 |
| C3 刪除與替換 | `Despawn`；`Replace`：刪掉舊的那份，再生成新的那份。這時 Kernel 的連帶處理只碰到結果裡也不在的（同一則裡也被刪的子、拿掉了關係的來源、Client 自己的實體） | — |
| C4 關係 | 結果裡拿掉的關係先拿掉；`One` 的關係換目標的先拿掉；再照 op 的順序設值（含 C1 留下的、只有關係來源的實體的 `SpawnWithId`）；插入前先查目標（第 6.2 節） | 設值在生成或替換之前：目標還不在。`One` 的兩個來源交換座位：不先拿掉會互相擠掉（`Displaced`） |
| C5 其他 | 非關係元件的加減與設值、`Placed` 的附上與藏起 | — |

- 這不是「同一個編號的例外」：一個編號只有一個結果，C1～C5 對所有實體用同一條規則；替換是一種結果，不是兩個 op 的組合。
- 目標被刪而來源的結果是「拿掉了關係」（`Detach`）時，Kernel 在 C3 拿掉它（OnRemove 時目標已不在，和 Match 一樣）；C4 的拿掉找不到、不改結果。
- 只有關係來源的實體在 C4 生成時，它的目標不會是同一步才生成的只有關係來源的實體（「存在」不遞迴，上面）。
- 為什麼不用 `ChangeStamp` 排先後：刪除沒有 stamp、同一步裡的操作 stamp 相同；而且使用者 11-15 說 stamp 只是機制、誰用誰判斷（`-stamp-order-spike`）。一包是結果，不是過程，不需要排過程的先後。
- 為什麼不把「刪除優先」當通用規則：「生＋刪」就無法表達（使用者否決）；照 tick＝commit，「生＋刪」本來就不送。

K3：
- 不回滾的來源（例 `ItemIn`，U4）照現在寫進 World 或進 `waitingDirect`；**加一個等的條件**（第 14 節 B1）：目標在 Client 的 World 還不活著，**或目標自己在 `waitingDirect` 裡還有一筆 `notBefore` 沒被決定過的生成**（目標退出還沒在確認點生效、又進來了：舊的那份還活著，但之後回到退出與進入之間的回滾會刪掉它，`net.zh-Hant.md:366`；Kernel 的 `Restore` 不展開 `Despawn`，刪掉的目標的來源只失去關係，#387 head 的 `World.cpp:987`），那一格留在 `waitingDirect`，條件不成立的那一幀再寫。`ApplyReplication` 寫 `waitingDirect` 的那一段（`Replication.cpp:1268-1290`）照同一個條件。拿掉照現在直接拿掉（C4）。K3 的刪除與替換的舊那份走入口（`Exited`），不在這一則裡刪，所以 C1 的保護只對 K1、K2 有作用；K3 上目標被回滾刪掉的窗口由這裡的等的條件擋。
- 等的只有關係那一格（第 14 節 N4）：`waitingDirect` 的一筆照現在是「這個實體的全部不回滾值一起等」（`Replication.cpp:893`、`:1060`），實作把關係來源的格分開記，其他不回滾的值照原本的條件寫，不跟著關係等一個 RTT。
- 會回滾的來源走入口（`RollbackInbox::Value`／`Removed`），目標的進出也走入口（`Entered`／`Exited`），在同一次確認點的回滾裡一起放回，由 Kernel 的 `Restore` 維護（#387 第 6.3 節）。跟隨與 (a′) 保證來源與目標在同一個 tick 進出；(a) 的關係也在同一個 tick 拿掉、加回。net 不需要另外等。
- K3 不回滾的關係在回滾重算的 tick 裡讀到的是「現在」的值（撿起前的 tick 也看到已撿起）：U4 (a) 的後果，不是本批的錯；寫進 net 頁，I1 寫換槍、開槍的預測時要知道（第 14 節 N13）。

### 6.5 進不進 consistency fingerprint 或握手 hash（#387 Q2 留下的）（Q-B）

**已定：(A) 進 net 的協議雜湊**（使用者 2026-11-29：「照建議，就是做個簡單的結構校驗。」gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qb`）。用途照使用者的話，只做簡單的結構校驗：兩端認得的型別與關係的宣告是不是同一套。`NetRegistry::Hash`：一個複製的元件是關係來源時，那一段寫成 `c:名字:版本:rel=<目標側名字>,<detach|despawn>,<many|one>;`（宣告取自 `R::kRelationship`；跟隨與 `.whenTargetAbsent` 只影響伺服器怎麼送，不收，第 14 節 S6）；不是關係的登記照舊 `c:名字:版本;`，前綴維持 `/3`。

- 兩端把 `ItemIn` 宣告成不同動作或來源數 → `ProtocolMismatch`（照現在只帶兩個雜湊值，`Handshake.cpp:33-35`；不另說明是哪一項，要說明得改握手格式，第 14 節 N2）。#387 S8 指出的「偵測不到」在 net 這一側補上。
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
- **pickup／drop 只在 Match**：遊戲規則（P5）。net 這一側保證：Client 上一個來源實體同一時刻只有一個 `R`（Kernel 的 Exclusive），搬動在 Client 是同一則結構更新裡的一次 `Insert`，沒有「先拿掉再加上」（第 6.4 節 C1、C4，含新目標同一則才生成、舊目標同一則離開的情況）。
- **防複製**：物品是實體，Client 上同一個物品只有一個實體、一個 `ItemIn`，不可能同時在兩處；Q-A2 (a′) 也不讓「別人手上的槍躺在地上」這種伺服器沒有過的狀態出現。第 8 節 `[nr-conservation]` 驗的是「Client 的每個（來源→目標）等於 Match 某個已套用的 tick 的值」，不是 Kernel 本來就保證的不變量（第 14 節 S9）。
- **K3 的風險點**（修訂 5 改寫，第 14 節 B1）：不回滾的來源在 Client 的 World 裡、目標卻被回滾的 `Restore` 刪掉時，Kernel 拿掉來源的關係（`World.cpp:987`）而伺服器不重送。會發生的窗口是「目標退出、還沒在確認點生效時又進來」（`net.zh-Hant.md:366`；修訂 4 寫的「照現在的保證不會發生」是錯的，`:363` 講的是進入生效之後）。第 6.4 節的等的條件把這個窗口擋在 net 裡；`[nr-k3-target-reenters-before-confirm]` 與突變 `nr-k3-wait-alive-only` 守。等的條件之外還有別的窗口、而原因在回滾 Module → 停（第 11 節）。

### 6.7 計數與診斷

- `ReplicaDrop::RelationshipRejected`：Client 要套用一個來源時目標不活著（net 先查、不呼叫 `Insert`，第 6.2 節）。`kReplicaDropCount` 7 → 8；`tests/common/net/ReplicationTests.cpp:96` 的 `names[]` 加一個名字（迴圈跑到 `kReplicaDropCount`，不加會越界讀，第 14 節 N1）。應為 0。
- `PeerLedger::relationshipsWithheld`（(a′)、(a) 分開）：從「送」變成「扣下」的那一刻加一（第 6.4 節）。
- `PeerLedger::followCycles`：一個環第一次被看到的那一 tick 加一。
- `NetReplicaState::replaces`：套用的替換（第 6.4 節 C3）。
- `NetReplicaState::relationshipsWaiting`：K3 因第 6.4 節的等的條件而留在 `waitingDirect` 的格數（進去的那一刻加一）。

### 6.8 目標被刪時的處理順序（彙整）

| 誰被刪 | Match | Client（K1、K2） | Client（K3） |
|---|---|---|---|
| 目標被刪，關係是 `Detach`（`ItemIn`） | Kernel：目標的子樹 → 每個來源的 OnRemove → 拿掉（#387 第 6.4 節） | 同一則：C3 刪目標時 Client 的 Kernel 拿掉來源（OnRemove 時目標已不在，和 Match 一樣） | 不回滾的來源 C4 直接拿掉；目標在確認點的回滾刪 |
| 目標被刪，關係是 `Despawn`（`ChildOf`） | Kernel 連帶刪來源（深度優先前序） | C3 刪目標，Client 的 Kernel 連帶刪來源；來源自己的刪除 op 找不到實體、不改結果 | 目標與來源都在確認點的回滾刪（`Restore` 不展開 `Despawn`，各自的 `Exited`） |
| 目標被刪，同一 tick 來源換到新目標（屍體容器、殘骸） | Kernel：本階段換了目標的來源不被連帶刪、不被拆開（#387 KR Q3） | C1 先拿掉（新目標還不在）、C2 生成新目標、C3 刪舊目標、C4 掛上：Client 上 OnRemove／OnAdd 各一次，Match 上沒有（限界） | 不回滾的來源：新目標的生成未決定前在 `waitingDirect` 等（第 6.4 節），舊目標退出生效時 Kernel 會先拆開它——K3 上從那次回滾的 `Restore` 到下一次寫 `waitingDirect` 之間物品不在任何地方（幾幀，實作第 1 步量；寫進限界） |
| 目標離開這個 Client 的相關範圍（跟隨） | 不變 | 來源跟著離開：同一則裡兩個都刪 | 兩個都在確認點退出 |
| 目標離開相關範圍（不跟隨，Q-A2 (a′)） | 不變 | 來源也被扣下：同一則裡兩個都刪 | 同左 |
| 目標離開相關範圍（不跟隨，Q-A2 (a)） | 不變 | C3 刪目標時 Kernel 拿掉來源的那一格；來源留著 | 同左；目標在確認點退出 |
| 來源自己被刪 | Kernel 從目標清單拿掉 | C3 刪來源，Kernel 拿掉 | 確認點 |
| 目標被替換（`Placed` 換了一份），來源的結果還指著它 | Kernel：刪舊的時拿掉或連帶刪來源；作者同一 tick 再插回去的不被拆開（#387 KR Q3） | C1 先拿掉、C3 替換、C4 插回：來源留著（OnRemove／OnAdd 各一次） | 替換走入口（`Exited`＋`Entered`）；不回滾的來源照第 6.4 節的等的條件等 |

**和 Match 的差**：結果相同，過程不一定相同——C1 先拿掉、C4 再插回的來源，在 Client 上多一對 OnRemove／OnAdd（Match 上是同一階段的改掛，#387 KR Q3）。寫進 net 頁的限界：Client 上的 hook 與 observer 讀到的是「這一則的結果在這個 Client 怎麼達成」，不是「伺服器做了什麼」。

### 6.9 範圍的限界（本批不做）

- 相關性的規則（距離、隊伍、視線）：作者的（P16）。Engine 不加視線剔除；三家也沒有（第 3.3 節）。
- 防作弊：目前不考慮（P16）。
- 只有關係來源可以複製的實體，要當目標就得是 `Placed`（「存在」不遞迴，第 6.4 節）。有點名的需要時是 RC-NT10。
- 目標側的順序不跨端（Q-C (A)，已定）。
- 同目標同資料每 tick 再插入、或每 tick 換目標的關係，會讓那個實體每 tick 走結構（第 6.2 節）；有點名的產品這樣用、而且結構更新的大小或可靠佇列成了問題時是 RC-NT12。
- 相關實體的**其他值**同一則到（replicon `sync_related_entities`、Unity「成員與根同一個 snapshot」）：本批只讓關係來源走結構；Unity 文件說的「手先動、槍後到」這類值的不同步，有點名的需要時是 RC-NT11。
- `Replicate<ChildOf>` 是全有或全無：伺服器上所有複製實體的 `ChildOf` 都送，包括伺服器內部的父子（父不複製時，(a′) 下子不送、(a) 下子送而沒有 `ChildOf`）。replicon 用 `replicate_filtered` 只送一部分（`bevy_replicon/src/lib.rs:259-261`）；本批不做，作者可以用自己的關係代替 `ChildOf`（第 14 節 N10）。
- K3 上「舊目標被刪、同一 tick 換到新目標」的不回滾來源，從回滾的 `Restore` 到下一次寫 `waitingDirect` 之間不在任何地方（第 6.8 節；幾幀，實作第 1 步量並寫進 dev_log）。要消掉得讓 net 改動回滾的 `Restore` 先後，不在本批。
- 每 tick 每玩家新增可見物品的預算（U4 追加的翻找）：I4 起，接 `PeerVisibility`；本批只量第 8.4 節的成本。
- 一般實體（不是 `Placed`）同一 tick 用同一個編號刪掉又生成：伺服器分不出換了一份（Kernel 不認世代，第 6.11 節），送一條改結構；Client 上那份留著它自己的元件。有點名的需要時是 RC-NT13（要 Kernel 給實體一個「這一份」的身分）。
- Client 自己插入或拿掉一個複製的來源：不擋（P11）；伺服器不會因此重送，Client 的改動留到伺服器上那個來源變了為止（第 14 節 S7）。寫進 net 頁。

### 6.10 和 #387 的介面依賴

本批只用 #387 head a909f6ba 的公開介面：`Kernel::kRelationshipSource<T>`、`kRelationshipTarget<T>`、`R::kRelationship`（`.target`、`.onTargetDespawn`、`.sources`）、`R::TargetOf`、`RelationshipTarget<R>`、`ExclusiveWorld::Insert`／`Remove`／`SpawnWithId`／`Despawn`／`ReadColumn`、`RejectedRelationship`。#387 合併前這些介面若改，回到本宣告改寫再交核准。（2026-11-30：#387 以這個 head 合併，這些介面都在合併後的 `gyo2` 裡，沒改。）

### 6.11 伺服器的淨結果與替換（修訂 7，第 1 步的前提查證）

**查證（讀程式＋本機探測）**：`ReplicateOut` 每 tick 拿快照和帳本比（`Replication.cpp:317`、`:400-485`），送的是結果、不是過程：
- 「先生再刪」不送：快照裡沒有、帳本裡也沒有 → 什麼都不寫。replicon 同（`bevy_replicon/src/server.rs:552-557`：「spawn and despawn could happen during the same tick」，沒送過的不送刪除）。
- 「刪生刪」只送刪除：帳本有、快照沒有 → 帳本迴圈寫一條刪除（`:438-441`）。
- 一般實體同一 tick 用同一個編號刪掉又生成（作者的 `SpawnWithId`，配發器範圍外）：快照裡還有它 → 帳本當成同一個實體，送一條改結構。預設的 `RangeAllotter` 不重用編號（EI-2，`engine/modules/entity_ids/include/engine/entity_ids/RangeAllotter.hpp:28-37`）；Kernel 只比整個 64 位元、不認世代（`Storage.hpp:40-42`），伺服器分不出「換了一份」——限界（第 6.9 節），`-nested-same-id-respawn-not-engine`。
- **例外在 `Placed` 的路徑**：帳本迴圈之後另有兩個迴圈寫刪除——藏起的 `Placed` 被伺服器拿掉（`goneHidden`，`:443-449`）、伺服器刪過的 `Placed` 對還沒送過的 Peer（`placedGone`，`:450-460`）——它們只看帳本，不看快照；同一個編號在快照裡還在、帳本裡沒有時，快照迴圈再寫一條生成或附上（`:461-484`）。**同一則就有刪＋生兩條**。會發生的情況：
  1. 藏起中的 `Placed` 實體被拿掉 `Placed`、實體還在（門從擺件變成一般實體），之後又看得到：刪＋生。本機探測：Client 的那份被刪掉又生成（它自己的元件 `Local` 不見了）；證據在主 checkout `build/evidence/gyo2-net-relationship/step1-id-reuse-probe.txt`（臨時案例，沒有提交）。
  2. `Placed` 的編號刪掉後同號再生：刪＋生或刪＋附上。門那一批定了 scene 物件的 `id` 不重用（`interact-door-declaration.zh-Hant.md:317`，使用者「id不能重用沒問題」），是作者工具的責任；Engine 不加守衛（P11）。
  3. 拿掉 `Placed` 又加回去、對一個沒收過它的 Peer：刪＋附上。`Placed` 是第一步之前放好的（`Replication.hpp:509`），執行期加回去不在門那一批的契約裡。
- 另一個查到的不一致：**看得到的時候**拿掉 `Placed`，伺服器什麼都不送（帳本迴圈 `:438` 跳過、快照迴圈遮罩沒變），Client 的那份留著它自己的 `Placed`；同一件事在藏起中發生卻是刪＋生。照 tick＝commit，兩者的結果都是「換了一份」。

**改法（A 選項，約 40 行）**：
- `StructureOp` 加 5＝替換（後面跟著新那份的整份值；新的那份是一般實體，只有生成，修訂 9）；`kNetProtocolVersion` 4 → 5（門那一批加附上、藏起時 3 → 4 的先例，`Handshake.hpp:26-29`）。
- `goneHidden`、`placedGone` 兩個迴圈：那個編號在快照裡、這個 Peer 的遮罩不是 0 → 不寫刪除，記成「替換」；快照迴圈寫它時用替換。
- 看得到的 `Placed` 實體失去 `Placed`（`NetPlacedRecord` 的 `live` 有、`placedNow` 沒有、帳本裡有）→ 這一 tick 送替換（新那份照一般實體生成）。
- 帳本照現有的寫法更新（替換後當一般實體記在 `entities`；`hidden`、`placedGoneSent` 照舊推進）。

**和門那一批（#375，`interact-door-declaration.zh-Hant.md` 第 4 節；`net.zh-Hant.md:394-399`）的 `Placed` 契約**：
- 不改既有的任何一條：附上不是生成、藏起照 `WhenHidden`、只有伺服器的刪除會刪掉 Client 的那份、刪過的對沒送過的 Peer 也送一次。
- 改的是 wire 的寫法：原本拆成刪＋生兩條的結果，改成一條替換；Client 上看到的結果和今天一樣（舊的那份刪掉、新的那份生成）。
- 多定一種情況：「`Placed` 實體在伺服器失去 `Placed`」原本沒有定義（看得到時不送、藏起時刪＋生），改成一律替換。`net.zh-Hant.md` 的 `Placed` 一條補一句；門那一批的宣告不改。

---

## 7. Design Invariants 與相關文件的改動（草稿；最終文字在合併前核准時定）

**net 頁（`net.zh-Hant.md`）**：
- **NT-9 補句**：「關係的來源側照一般元件複製，目標編號原樣上 wire；目標側不複製（`Replicate<RelationshipTarget<R>>` 編譯期拒），Client 的 Kernel 由來源推出。」
- **NT-11（新）關係的複製**：「(1) 收到的來源一律插入，不就地寫；來源的改值走結構更新；(2) 作者選了跟隨的關係，來源的有效可見性＝往上走到根的可見性，而且根在那個 Client 存在（Q-A；所有讀可見性的地方）；(3) 目標不在那個 Client 時扣下來源（Q-A2；net 插入前先查目標）；(4) 一則結構更新＝一次 commit：伺服器每個編號一個淨結果（生成、刪除、改了、替換），Client 先完整解析成結果，再套進 World，Kernel 的連帶處理只碰到結果裡也不在的；(5) K3 不回滾的來源等目標在 World 裡、而且目標的生成已決定過才寫；(6) 協議雜湊收複製的關係來源的宣告（Q-B (A)，已定；不收跟隨）。目標側的順序不跨端保證。」守衛：第 8 節的 `[nr-…]`；突變 `nr-…`。
- **NT-1 (3)**：「可見性」加「跟隨」。**NT-8**：理由加 `RelationshipRejected`。
- **第 8 節的限界**：拿掉「父子關係不在本線…K8 的待辦」那一條（`net.zh-Hant.md:276`），改指第 15 節（新節：關係的複製）。
- **第 14 節（相關性）**：寫明「相關性不是視線；規則由作者定；跟隨見第 15 節」。
- **RC-NT10（新）**：有點名的產品需要「只有關係來源的實體當目標」，或 Client 要知道不相關的目標（Q-A2 (b) 的情況）。
- **RC-NT11（新）**：有點名的產品需要相關實體的其他值同一則到。
- **RC-NT12（新）**：每 tick 換目標的關係讓結構更新的大小或可靠佇列成了問題。
- **RC-NT13（新）**：有點名的產品需要一般實體同號換一份時 Client 也換一份（要 Kernel 的「這一份」身分）。
- **`Placed` 一條（第 394-399 行）補一句**：「伺服器上 `Placed` 實體失去 `Placed`、或刪掉後同號再生，送 5＝替換（舊的那份刪掉、新的那份生成）；同號拿掉又放回 `Placed` 是延續，不送替換；`kNetProtocolVersion` 5。」門那一批的宣告不改（第 6.11 節）。

**其他文件**：
- `authority.zh-Hant.md`：限界加一句「目標側的順序不跨端，`Mark` 關係時 Mark 來源側」。
- `rollback.zh-Hant.md`：R-2 前提 8 後加一句「K3 Client 上會回滾的關係，來源與目標的進出都走入口」；不改條文。
- `kernel-relationship-general-declaration.zh-Hant.md` 第 6.9 節：#387 的檔，本批不改；#387 合併後在合併前核准時補一句指向本宣告。
- dev_log：實作那天的日期，和實作同一變更提交。
- `README.md`（v2 索引）：本宣告一行（修訂 0 已加）。

---

## 8. 判定、測試與突變

### 8.1 案例（`tests/common/net/RelationshipReplicationTests.cpp`，新的 `net.relationship` 組，`cpu` 標籤；標記 `[nr-…]`）

測試用的關係在測試檔裡宣告（`TestItemIn{holder, slot}`＝`Detach`、`ChildOf` 用 Kernel 的；`TestSeat`＝`One`），不放進 Engine。下表的「跟隨」指登記時選了 `FollowTarget`。Q-A、Q-A2 選定後，選不到的那一邊的案例拿掉（例：選 B 時 `[nr-follow-*]` 改成「作者的規則照第 6.4 節 (B) 寫」的同名案例）。

| 標記 | 做什麼 | 判定 |
|---|---|---|
| `[nr-basic]` | Match 生成持有者 H 與物品 I（`ItemIn{H}`） | Client 的 I 有 `ItemIn{H}`；H 的目標側＝[I]；`RejectedRelationship` 0、`RelationshipRejected` 0 |
| `[nr-same-update-order]` | I 的編號小於 H、同一 tick 生成 | 同上（C2 生成、C4 設） |
| `[nr-only-relationship]` | 實體只有一個複製元件、而且是關係來源 | C4 生成，關係成立 |
| `[nr-move]` | `ItemIn` 從 A 換到 B（都看得到），**那一 tick 的值訊息全部丟掉** | 結構套用的那一幀就看到 `ItemIn{B}`（不等值重送，第 14 節 N12）；任何一幀 I 只在一個清單 |
| `[nr-move-old-leaves]` | I 從 A 換到 B（B 早就在）、A 同一 tick 對 Peer 不相關；`TestItemIn` 與 `ChildOf` 各一次 | I 在 B、沒有 OnRemove；`ChildOf` 的子沒被連帶刪 |
| `[nr-move-to-new-old-leaves]` | 同上，但 B 同一 tick 才生成（或才進入相關範圍）；`TestItemIn`、`ChildOf` 各一次；另一組「H 死亡、同一 tick 生成容器 Q、物品搬進 Q」 | 子沒被連帶刪、物品沒有 OnRemove（第 14 節 B2）；這是 Q-E 的 B2 案例 |
| `[nr-seat-swap]` | `One`：S1 從 X 換到 Y、S2 從 Y 換到 X，同一則 | 兩端目標側相同、`Displaced` 0 |
| `[nr-follow-hidden]` | 跟隨：H 對 Peer 不相關 → 相關 | 不相關期間 Client 沒有 H 也沒有 I；回來時兩個一起、`ItemIn{H}` 在 |
| `[nr-follow-chain]` | 跟隨兩層：子彈盒在箱子、箱子在 H | 根 H 不相關時三個都不送，相關時三個都送 |
| `[nr-follow-two-kinds]` | 一個實體有兩種跟隨的關係，一個根看得到、一個看不到 | 不送（每個根都要可見且存在） |
| `[nr-follow-wins]` | 跟隨：I 在 `PeerVisibility::entities` 裡、H 不在 | Q-A1 (i)：I 不送 |
| `[nr-follow-everything]` | 跟隨，`everything = true` | 和沒有跟隨時逐項相同 |
| `[nr-follow-cycle]` | 跟隨：A 在 B、B 在 A，X 在 A | 各照自己的可見性；`followCycles` 只加一次；不當掉 |
| `[nr-follow-drop]` | 跟隨：H 丟下 I，作者的規則照常算 I（看得到／看不到各一次） | 丟下那一 tick 起 I 照自己的可見性；看得到時 Client 上 I 沒有被刪又生成（OnRemove／OnAdd 各 0） |
| `[nr-follow-placed]` | 跟隨別人的 `Placed` 實體，根看不到 | 送 `Hide`（`NotReceiving`，`WhenHidden` 照作者的規則），不是拿掉全部元件的 Change（第 14 節 S5） |
| `[nr-follow-private]` | 跟隨中的實體有私人元件 | 私人元件照它自己的 `ShowPrivate` |
| `[nr-withhold-entity]` | (a′)：不跟隨、H 不相關、I 相關；之後 H 相關 | Client 沒有 I；H 回來時 I 一起、`ItemIn{H}` 在；`relationshipsWithheld` 只加一次 |
| `[nr-withhold-component]` | (a)（作者選）：同上 | Client 的 I 沒有 `ItemIn`；H 回來時 `ItemIn{H}` 回來（不靠 I 的值改變） |
| `[nr-childof-parent-hidden]` | (a) 的 `ChildOf`：父不相關、子相關 | 子在 Client 留著、沒有 `ChildOf`；父回來時 `ChildOf` 回來 |
| `[nr-target-private-only]` | 目標的非關係元件全是私人元件、這個 Peer 看不到 | 目標算不在（用 `peerMask`，第 14 節 S8） |
| `[nr-target-despawn-detach]` | Match 刪 H | Client 的 I 留著、沒有 `ItemIn`；H 不在；計數 0 |
| `[nr-target-despawn-linked]` | `ChildOf`：Match 刪父 | 兩端子都被刪；`MissingTarget` 0 |
| `[nr-placed-target]` | 目標是 `Placed`、對 Peer 不相關 | 來源照送、關係成立 |
| `[nr-server-only-target]` | 目標沒有複製元件 | (a′)：Client 沒有來源實體；(a)：沒有那一格 |
| `[nr-rejected-keeps-old]` | 測試直接讓 Client 收到一個目標不活著的來源（手寫的結構訊息） | `RelationshipRejected` 加一；原本成立的關係還在（不呼叫 `Insert`，第 14 節 S4） |
| `[nr-malformed-whole]` | 一則結構更新的最後一個 op 讀不了 | 整則沒有套用任何 op（第 14 節 N9） |
| `[nr-no-resend-unchanged]` | 關係沒變的 tick | `structuresSent` 不增加（帳本的關係戳記有記） |
| `[nr-commit-spawn-despawn]` | 先生再刪：Match 同一 tick 生成 E（有複製元件）又刪掉 | 那一則沒有 E 的 op；Client 從來沒有 E（伺服器只送結果，第 6.11 節） |
| `[nr-commit-despawn-spawn-despawn]` | 刪生刪：Client 已有 E；Match 同一 tick 刪 E、同號 `SpawnWithId`、再刪 | 一條刪除；Client 沒有 E；`SpawnRejected` 0 |
| `[nr-commit-replace]` | 替換：`Placed` 的門 D 在藏起中、與看得到時各一次被拿掉 `Placed`、之後看得到 | 各收到一條替換（`replaces` 加一、`SpawnRejected` 0、`MissingTarget` 0）；Client 那份換成新的（它自己的元件不在）；兩次的結果相同（第 6.11 節） |
| `[nr-commit-replace-sources]` | 替換＋來源：`TestItemIn` 與 `ChildOf` 的來源指著 D，伺服器同一 tick 把 D 換成一般實體並把來源插回 | 來源留著、指著 D；`ChildOf` 的子沒被連帶刪（第 6.4 節 C1） |
| `[nr-protocol-hash]` | 兩端對同名關係宣告不同動作；另一組沒有關係的登記；另一組只有跟隨不同 | 第一組 `ProtocolMismatch`；第二組雜湊與改之前寫死的值相同；第三組照常連上（跟隨不進雜湊，第 14 節 S6） |
| `[nr-k3-direct-waits]` | K3，`ItemIn` 不回滾；I 早就相關，H 這一刻進入相關範圍並撿起 | `ItemIn` 等到 H 活著才寫；I 的其他不回滾值照原本的條件寫（不跟著等，第 14 節 N4）；`RelationshipRejected` 0 |
| `[nr-k3-target-reenters-before-confirm]` | K3：H 在 T1 退出、T2 回來並撿起 I；兩則結構同一幀套用，確認點落在 T1 | `ItemIn` 沒有寫到舊的那份 H 上；確認點到 T2 後 `ItemIn{H}` 在（第 14 節 B1） |
| `[nr-k3-holder-survives-rollback]` | K3，`[nr-k3-direct-waits]` 之後連續回滾 | `ItemIn` 一直在 |
| `[nr-k3-rolled-back]` | K3，作者把 `TestItemIn` 與目標側都登記成會回滾 | Client 第 P 步的 `Digest` 等於 Match 的（`net.k3` 的比法，只 Mark 來源側） |
| `[nr-conservation]` | 隨機的生成、搬動、相關性切換、刪除、換手、同 tick 生成新目標，跟隨與不跟隨各一組，丟包與亂序（固定種子三個）；**K1 與 K3 各跑一組** | 每一幀：Client 的每個（來源→目標）等於 Match 在 Client 已套用的某個結構 tick 的值（用 Match 每 tick 的紀錄比，不是 Kernel 的不變量）；Client 沒有 Match 從來沒有過的（實體、關係）組合；Client 上 OnRemove／OnAdd 的次數不超過 Match 的。最後在**最後一組隨機相關性**下（不強制全部相關）、停止丟包後：看得到的實體的來源和 Match 相同，被扣下的照規則不在；`RelationshipRejected` 0（第 14 節 S9） |

負向編譯樣本（`tests/common/net/compile_fail/`，新建，照 Kernel 的寫法）：`Replicate<Kernel::Children>`、`Replicate<RelationshipTarget<TestItemIn>>` 編譯期拒，訊息標記 `GYO_NET_REJECT_REPLICATE_RELATIONSHIP_TARGET`。

### 8.2 突變（`net_mutations.json`，前綴 `nr-`；D184：只跑相關的與新加的）

| 名字 | 改什麼 | 預期殺它的 |
|---|---|---|
| `nr-follow-ignored` | 有效可見性不看跟隨 | `[nr-follow-hidden]` |
| `nr-follow-one-level` | 只往上走一層 | `[nr-follow-chain]` |
| `nr-follow-any-root` | 兩種跟隨的關係「任一個根看得到」就算 | `[nr-follow-two-kinds]` |
| `nr-follow-own-wins` | 實體自己在清單裡就算看得到 | `[nr-follow-wins]` |
| `nr-follow-placed-own` | `Placed` 分支照舊呼叫 `Sees` | `[nr-follow-placed]` |
| `nr-follow-private` | 私人元件也跟隨 | `[nr-follow-private]` |
| `nr-withhold-cell-only` | (a′) 只扣那一格 | `[nr-withhold-entity]` |
| `nr-no-withhold` | 不看目標在不在 | `[nr-withhold-component]`、`[nr-server-only-target]` |
| `nr-withhold-placed` | `Placed` 目標也算不在 | `[nr-placed-target]` |
| `nr-exists-snapshot-mask` | 「存在」用快照的遮罩、不用 `peerMask` | `[nr-target-private-only]` |
| `nr-insert-without-check` | 不先查目標就 `Insert` | `[nr-rejected-keeps-old]` |
| `nr-relationship-as-value` | 關係來源的改值走值的路 | `[nr-move]`（那一 tick 的值全丟）、`[nr-move-old-leaves]` |
| `nr-relationship-stamp-unset` | 帳本的關係戳記沒記（每 tick 重送結構） | `[nr-no-resend-unchanged]` |
| `nr-commit-no-protect` | 拿掉 C1（不先改掛或拿掉指著離開的實體的來源） | `[nr-move-to-new-old-leaves]`、`[nr-commit-replace-sources]` |
| `nr-replace-as-two` | 伺服器照舊把替換寫成刪＋生兩條 | `[nr-commit-replace]` |
| `nr-replace-seen-skipped` | 看得到時失去 `Placed` 不送替換 | `[nr-commit-replace]`（看得到的那次） |
| `nr-spawn-before-despawn-same-id` | C3 的替換先生成再刪 | `[nr-commit-replace]` |
| `nr-set-before-spawn` | C4 排在 C2 之前 | `[nr-same-update-order]` |
| `nr-set-before-remove` | C4 裡設值排在拿掉之前 | `[nr-seat-swap]` |
| `nr-only-relationship-first-pass` | 只有關係來源的實體在 C2 生成 | `[nr-only-relationship]` |
| `nr-apply-while-parsing` | 邊讀邊套用 | `[nr-malformed-whole]` |
| `nr-hash-ignores-kind` | 雜湊不收動作 | `[nr-protocol-hash]` |
| `nr-hash-changes-plain` | 沒有關係的登記也多寫一段 | `[nr-protocol-hash]` |
| `nr-k3-no-target-wait` | `waitingDirect` 不等目標 | `[nr-k3-direct-waits]` |
| `nr-k3-wait-alive-only` | 等的條件只看 `Alive` | `[nr-k3-target-reenters-before-confirm]` |
| `nr-k3-wait-whole-entity` | 關係等的時候整個實體的不回滾值一起等 | `[nr-k3-direct-waits]` |
| `nr-cycle-counted-per-tick` | `followCycles` 每 tick 加 | `[nr-follow-cycle]` |

`net_mutations.json` 既有的 `nt-*` 裡 find 落在改動範圍的（`Replication.hpp:724-753` 的 apply、`ApplyStructure`、`peerMask`、帳本迴圈的 `Placed` 分支、`Hash`、`waitingDirect` 的寫入），照 D184 一起重跑；`expect` 不放寬。

### 8.3 判定的變更

- 預期不變：既有 `net.*` 全部；沒有關係的登記的協議雜湊；核心 PvP 的權威 digest 與 `report` 行（第 9 節）。
- 預期改變：`kNetProtocolVersion` 4 → 5（替換，第 6.11 節；`SessionTests.cpp:110` 用 `+ 1` 寫，不改）；`net.placed` 現有案例的判定不變（替換只用在新的情況）；`kReplicaDropCount` 7 → 8；`ReplicationTests.cpp:96` 的 `names[]` 加名字、`RollbackClientTests.cpp:553` 的輸出字串跟著變（只是訊息，不是判定）。**不改任何判定的值**；實作第 1 步把改到的測試行列出、交合併前核准。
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
├─ 第 1 步 net：插入、目標側拒、改值走結構、跟隨、扣下、一次 commit（淨結果＋替換、解析＋C1～C5）、K3 等目標、雜湊、計數 ｜Opus／high（Q-D (A)：全程 high，不用 xhigh）
├─ 第 2 步 測試 [nr-…]、負向樣本、突變 nr-                               ｜Opus／high
├─ 第 3 步 文件（net 頁 NT-9／NT-11／第 14、15 節／RC、權威與回滾頁的一句、dev_log）｜Opus／medium
├─ 第 4 步 設計審查（照批次表〈每批的設計審查〉）                          ｜Opus／high
├─ 第 1 步之後 局部的純粹 Code Review（一次 commit 與 K3 等目標的程式範圍） ｜Fable／high（Q-D；`pure-code-reviewer`）
└─ 純粋な Code Review（整批）                                            ｜Fable／high（navigator 的規則）
```

- 驗證者：計畫沒另指派時照實作者（Opus）。
- **第 1 步的時序邏輯（Q-D，已定）**（使用者 2026-11-29：「照建議，如果判斷重要性，可以局部用Fable」；side chat 問用法後選「B」：Fable 只對這段做純粹 Code Review，不當實作者。gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qd`）：
  - 第 1 步全程 Opus／high，不用 xhigh（使用者 11-19：xhigh 只在調查時用；這段是實作，後面有 CI、測試、突變把關）。
  - 寫完第 1 步後，另對這段跑一次局部的純粹 Code Review：Fable／high，用 `pure-code-reviewer`（定義有 model 與 effort），prompt 只給程式範圍——第 1 步的 commit 範圍，或檔案＋行號（`engine/modules/net/src/Replication.cpp` 的 `ApplyStructure`、`ReplicateOut`、`ApplyReplication` 改到的行）；不寫「commit」「保護」「替換」「等目標」「扣下」這類設計的說法，不給設計意圖、計畫、經過（navigator〈純粹な Code Review〉，第 14 節 N8）。
  - 本卡的判斷：**這段重要，會跑**——一則的套用順序與 K3 的等是時序邏輯（ギアボックスの xhigh の定義に当たる種類），也是使用者說「最容易出複製 bug」的地方（U4）。
  - 指出的問題照設計審查的處理：採用的改進、不採用的寫理由，記在宣告與 dev_log。
  - navigator 規則不改：Fable 照舊只用在純粹 Code Review；整批的純粹 Code Review 照常另跑。

**和其他卡碰不碰同一批檔**：

| 卡 | 它改的 | 本批改的 | 重疊 |
|---|---|---|---|
| #387 Kernel 通用 Relationship | `engine/ecs/kernel/**`、`tests/common/kernel/**`、`tests/common/rollback/StrategyTests.cpp`、kernel 的 `mutations.json`、`kernel.zh-Hant.md`、`rollback.zh-Hant.md`、`system-contract-page.zh-Hant.md`、v2 `README.md` | `engine/modules/net/**`、`tests/common/net/**`、`net_mutations.json`、`net.zh-Hant.md`、`authority.zh-Hant.md`（一句）、`rollback.zh-Hant.md`（一句）、v2 `README.md`（一行，已加）、新 dev_log | 程式不重疊。`rollback.zh-Hant.md` 與 `README.md` 兩邊都動：實作在 #387 合併後才開始，fetch＋merge `gyo2` 之後再改，不 rebase |
| I1 統合宣告（W1 卡，#390） | `games/object_fps_pvp/**`、`weapons/weapons.json`、`mode-config-declaration.zh-Hant.md`、I1 的宣告 | 不碰 `games/`、資料檔 | 無。I1 依賴本批的契約（另：K3 不回滾的關係在回滾重算的 tick 裡讀到的是現在的值，第 6.4 節）：(1) `ItemIn` 的 codec 由遊戲寫（目標欄原樣上 wire）；(2) Q-A 選 A 時 I1 登記 `ItemIn` 時選跟隨，選 B 時 I1 的相關性規則要把物品跟著持有者 Show／Hide；(3) 目標側順序不跨端，主／副武器用 `slot` 判；(4) `Mark<ItemIn>`、不要 `Mark<HeldItems>` |
| 換槍 #384 | `games/object_fps_pvp/**` | 不碰 | 無 |
| 渲染 B1 | render Module、shader | 不碰 | 無 |

---

## 11. 停止條件

- #387 合併時介面和第 6.10 節列的不同 → 停，改宣告。
- 要改 Kernel（`engine/ecs/kernel/**`）才做得到 → 停（RC-NT3）。
- 要在 Client 存一份伺服器的來源值、或用 observer 認出 Kernel 的移除才做得到 → 停（那是 Q-A2 的 (b)，換做法要使用者定）。
- ~~實作第 1 步查到伺服器會在同一 tick 刪掉一個實體又用同一個編號生成 → 停~~：2026-11-30 查到會（`Placed` 的路徑，第 6.11 節），已停；修訂 7 改成一次 commit，Q-E 等使用者定。
- C1～C5 之外還要按編號寫特例才過得了第 8 節的案例 → 停（使用者：「我不想寫特例」）。
- 替換要改門那一批的既有條文（第 6.11 節列的四條之外）才做得到 → 停。
- `[nr-k3-target-reenters-before-confirm]`、`[nr-k3-holder-survives-rollback]` 或 K3 的 `[nr-conservation]` 失敗、而原因不在第 6.4 節的等的條件、在回滾 Module → 停（第 6.6 節）。
- 核心 PvP 的 digest、`report` 行、既有 `net.*` 任何判定變了 → 停。
- J-4：沒有關係的情況下 `ReplicateOut` 時間增加超過 10%、或有關係的情況超過 2 倍 → 停，比做法。
- 時間：估計 3 天（第 1 步 1 天半（一次 commit 與替換多半天）、第 2 步 1 天（含 net 的負向編譯樣本的 CMake 設施）、第 3～4 步半天）；超過 1.5 倍、或單一問題卡超過 2 小時 → 停下回報（`time-box-and-decision-gate`）。

---

## 12. 要使用者定的（A/B/C 標）

**Q-A 物品（關係的來源）的可見性要不要跟著持有者（目標）、由誰做**（第 6.4 節）——**已定：A；Q-A1 已定：(i)**（使用者 2026-11-30：「#390 #393 照推薦，核准」。gyo2 HANDOFF dda5a2e6 的 `v8-arch-gyo2-net-relationship-approved`）
- **A（side chat 建議；本卡也建議）**：net 提供通用的「可見性跟隨目標」機制，作者在登記時選哪種關係要跟隨（例：`ItemIn`）；Engine 不知道什麼是物品。照 lightyear `HierarchySendPlugin<R>`（對關係型別泛型，`ChildOf` 與 `ActionOf<C>` 兩個用處）與 Unity `GhostGroup`（文件的例子就是玩家撿槍）；做法和 lightyear 不同：送的時候從 Kernel 的來源往上走到根，不加元件、不推狀態。作者的規則仍要照常算跟隨中的實體（丟下那一 tick 起就用它自己的判斷）。
  - **Q-A1 成員自己在 `PeerVisibility` 裡被明寫時**：**(i) 跟隨優先（建議，同 Unity）**／(ii) 明寫優先（同 lightyear `VisibilityOverridden`；會造成 Q-A2 的邊角）。
- B：Engine 不管，作者在 `PeerVisibility` 規則裡自己把物品一起 Show／Hide（讀持有者的目標側，多層自己走）。每個遊戲各寫一份；那個 System 要排在所有改關係的 System 之後，否則撿起／丟下那一 tick 會錯（第 6.4 節）。

| 比較 | A | B |
|---|---|---|
| 誰寫「物品跟著人」 | net（作者只選關係） | 每個遊戲自己寫 |
| 撿起／丟下那一 tick | 沒有落後（`ReplicateOut` 讀 Kernel 的來源） | 看作者 System 的排程 |
| 多層（箱子在背包裡） | net 往上走到根 | 作者自己走 |
| 作者對手上物品的判斷 | 跟隨時不看；丟下後照常用 | 作者全權 |

**Q-A2（A、B 都要）來源可見、目標卻不在那個 Client**（作者沒設跟隨、Q-A1 選 (ii)、目標是伺服器自己的實體、或 B 的規則寫錯）——**已定：(a″)，預設 (a′)**（使用者 2026-11-30：「#390 #393 照推薦，核准」。gyo2 HANDOFF dda5a2e6 的 `v8-arch-gyo2-net-relationship-approved`）；敵對式檢查（S1）指出修訂 4 建議的 (a) 等同視覺上的複製，選項改成：
- **(a″) 每種關係由作者選 (a′) 或 (a)，預設 (a′)（建議）**：物品類的關係用預設，不會出現「別人手上的槍躺在地上」；`ChildOf` 這種「父可能是伺服器內部實體、子還是要送」的關係作者選 (a)。
- (a′) 一律扣下整個來源實體：最簡單；伺服器內部父子的子永遠不送。
- (a) 一律只扣下那一格：物品照送、看起來是鬆的。
- (b) Client 等（lightyear）：目標之後離開時有洞，補洞要在 Client 存伺服器值的副本（違反 NT-1）。
- (c) 不處理：Kernel 拒時還會拿掉原本的關係；目標回來時關係不會回來。
- (d) 佔位實體（replicon）：之後真的實體同號被拒。

**Q-E 一則結構更新怎麼套用（修訂 7）**——**已定：A**（使用者 2026-11-30：「#393 照推薦，核准」。gyo2 HANDOFF fb052422 的 `v8-arch-gyo2-net-relationship-qe-approved`）；方向已定（使用者在 side chat，gyo2 HANDOFF 258a1713 的 `v8-arch-gyo2-net-tick-as-commit`：「其實也對，tick的時效很短。這個就是一次提交，類似 db的一次commit （crud）放在一起也是一個結果。」不寫特例；**不是核准**）。三個選項伺服器那一側相同：每個編號一個淨結果，加 5＝替換，看得到時失去 `Placed` 也送替換（第 6.11 節；`kNetProtocolVersion` 5；門那一批的既有條文不改）。差在 Client：
- **A（建議）net 自己整筆套用**：先解析成結果，照「Kernel 的連帶處理只碰到結果裡也不在的」排成 C1～C5（第 6.4 節）。不改 Kernel；約 150 行。代價：C1 先拿掉、C4 再插回的來源，Client 上多一對 OnRemove／OnAdd（寫進限界，第 6.8 節）。
- B Kernel 提供「一批變更在一個同步點套用」：net 把整則轉成一批紀錄交給 Kernel，Kernel 照它自己的同步點（分階段：刪除 → 拿掉 → 生成 → 加上；本階段改掛的來源不被拆開，#387 KR Q3）套用，net 不必做 C1。結果和 hook 次數都和 Kernel 自己的同步點一樣，最貼近「一次 commit」；但要改 Kernel（本批停止條件 RC-NT3），要另開一批 Kernel 的宣告，I1 往後排；K3 的刪除與生成本來就進回滾入口，這個入口只管 K1、K2 的那部分。
- C 伺服器送淨結果、Client 照修訂 5 的三趟、不做 C1：被替換的實體上「結果還指著它」的來源會被連帶刪或拿掉（B2 換個樣子），不建議。

| 比較 | A | B | C |
|---|---|---|---|
| 改 Kernel | 不改 | 改（新入口） | 不改 |
| B2、替換時的來源 | C1 保護 | Kernel 的同一階段保護 | 會丟 |
| Client 的 hook 次數 | 可能比 Match 多一對 | 和 Kernel 同步點一樣 | — |
| I1 什麼時候能開工 | 本批合併後 | Kernel 批＋本批合併後 | — |

「關係來源的改值走結構更新」（修訂 1）A、B、C 都需要，不是選項。

**Q-B 關係的宣告進哪個 hash**（第 6.5 節；#387 Q2 留下的）——**已定：A**（使用者 2026-11-29：「照建議，就是做個簡單的結構校驗。」gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qb`）
- **A（已選）**：net 的協議雜湊，只對複製的關係來源多寫一段；沒有關係的登記雜湊不變，核心 PvP 的 `report` 預期完全相同。用途是簡單的結構校驗。理由：和 bevy_replicon 的 `ProtocolHash` 同一類，接上 #387 Q2 的判斷。
  - 修訂 5 的調整（敵對式檢查 S6、N2，本卡照使用者的「簡單的結構校驗」自己判，有異議再改）：雜湊**不收「跟隨」**（跟隨只影響伺服器怎麼送，Client 收到的格式與套用方式不變，和 `PeerVisibility`、`NetPriority` 同類，都不在雜湊裡）；`ProtocolMismatch` 照現在只帶兩個雜湊值，不另說明是哪一項（要說明得改握手格式）。收的是目標側名字、`detach|despawn`、`many|one`。
- B：權威的 consistency fingerprint——它管「兩端算出同一個世界」，放進去會把格式和規則混在一起。
- C：都不收——版本不一致時握手照樣通過，要到解碼才出錯。

**Q-C 目標側的順序跨端相同嗎**（第 6.3 節）——**已定：A**（使用者 2026-11-29：「照建議」。gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qc`）
- **A（已選）**：不保證；反向清單（例：`HeldItems`）兩端只保證成員相同。要分主副武器時看 `ItemIn` 的 `slot`，不看清單順序。同 Bevy／replicon。理由：清單的順序本身沒有意義，順序由 `slot` 決定；I1 的統合宣告已照「用 `slot` 判，不用清單順序」寫。
- B：保證兩端順序相同——要改 Kernel 維護反向清單的方式（或把順序上 wire、Client 用 `RestoreSet::Column` 放回），會碰到 #387 與 Kernel 的契約（RC-NT3）。

**Q-D 第 1 步「三趟的先後」與「K3 等目標」用不用 xhigh**（第 10 節）——**已定：A，另加一層局部的純粹 Code Review**（使用者 2026-11-29：「照建議，如果判斷重要性，可以局部用Fable」；side chat 問用法後選「B」：Fable 只對這段做純粹 Code Review，不當實作者。gyo2 HANDOFF `v8-arch-gyo2-net-relationship-qd`）
- **A（已選）**：high，靠第 8 節的案例與突變；寫完後對這段另跑一次純粹 Code Review（Fable／high，`pure-code-reviewer`，prompt 只給程式範圍），見第 10 節。理由：xhigh 只在調查時用；想多一層不同模型的檢查，就用現有規則允許的純粹 Code Review。
- B：這兩段局部 xhigh，做完降回 high。

**敵對式檢查**——**已定：A**（使用者 2026-11-29：「照建議」。gyo2 HANDOFF `v8-arch-gyo2-net-relationship-adversarial`）：Q-A 改寫後對整份宣告做一次，Opus／high、脈絡分離；結果和宣告一起交使用者核准。已在修訂 4 上做完，處理見第 14 節。

### 12.1 本卡照原始碼、命名規範、職責清單自己判的（2026-11-30 隨動工前核准一併核准）

- 不做編號對照表（NT-9 已核准）。
- `Replicate<RelationshipTarget<R>>` 編譯期拒（DI-KS 29 的延伸，replicon 也只複製來源）。
- 跟隨往上走到根（同 lightyear 的「最外層的根」）；多種跟隨的關係要每個根都可見且存在；環照各自的可見性＋計數（第一次看到時加一）。
- 私人元件（C-VIS2）不跟隨。
- 新計數的名字（`RelationshipRejected`、`relationshipsWithheld`、`followCycles`、`relationshipsWaiting`）與加的時機（轉換的那一刻加一）。
- Q-A2 的「存在」用 `peerMask`、不遞迴（只有關係來源的實體要當目標就得是 `Placed`），RC-NT10。
- net 插入關係前先查目標（不讓 Kernel 拿掉原本的關係）。
- 一則結構更新先完整解析再套用。
- 相關實體的其他值同一則不做（RC-NT11）。
- 不提供 Engine 的 `ChildOf` codec（作者給；沒有點名的需要）。
- 協議雜湊不收「跟隨」（Q-B 的範圍內，上面）。

---

## 13. 檢查與核准

- 修訂 0（5463c8c3）→ 使用者在 side chat 修正 Q-A 的方向 → 修訂 1（22fdf48d）→ 使用者定 Q-B (A) → 修訂 2（ce1c383c）→ 使用者定 Q-C (A) → 修訂 3（1a45738a）→ 使用者定 Q-D (A)＋局部純粹 Code Review → 修訂 4（4261e50a）→ 使用者定敵對式檢查 (A) → 敵對式檢查（Opus／high，脈絡分離；blocker 2、should 9、nit 13）→ 修訂 5（bd4446fc）→ 使用者本人在主會話動工前核准，照推薦定 Q-A A、Q-A1 (i)、Q-A2 (a″) → 修訂 6（82660bf9）→ 實作第 1 步的前提查證：同一則有同號的刪＋生，停 → 使用者定方向（tick＝commit）→ 修訂 7（2bc5a9b9）→ 使用者核准 Q-E (A) → 修訂 8（本稿）→（#387 已合併，9037309f）→ 實作第 1～4 步（第 15 節）→ 使用者定替換的範圍 A → 修訂 9 → 合併前核准。

---

## 14. 敵對式檢查怎麼處理

檢查者：Opus／high，脈絡分離（只給本稿修訂 4 與使用者對這批的原話和決定：HANDOFF `-kernel-relationship-q3`、`-relationship-mechanism-only`、`-net-relevance-not-line-of-sight`、`-net-relationship-qb`／`-qc`／`-qd`／`-adversarial`），可讀程式與參考原始碼。沒有跑測試或建置，反例都是照程式碼推演。報告：主 checkout `build/evidence/gyo2-net-relationship/declaration-r4-adversarial-opus.md`；給檢查者的使用者要求：同目錄 `adversarial-input-user-requirements.md`。本卡在程式裡核對了 B1、B2、S4 的依據（#387 head 的 `World.cpp:987`、`:1160`；`Replication.cpp:432-437`、`:461-467`）。

| # | 級 | 問題（一句） | 處理 | 改在哪 |
|---|---|---|---|---|
| B1 | blocker | K3 的等目標只看 `Alive`：目標退出未生效又進來時，來源寫到舊的那份上，回滾後關係永久消失 | 採用：等的條件加「目標自己有未決定的生成」；寫入照同一條件；第 6.6 節的風險點改寫 | 6.4、6.6、7、8（`[nr-k3-target-reenters-before-confirm]`、`nr-k3-wait-alive-only`）、11 |
| B2 | blocker | 舊目標這一則離開、新目標這一則才生成時，先刪舊目標會連帶刪子／多一次拿掉 | 採用：順序改成「生成 → 關係 → 刪除與其他」；寫明帳本不會同一則刪又生成同一個實體，編號重用在第 1 步查。**修訂 7**：第 1 步查到會（第 6.11 節），三趟拿掉，改成一次 commit（第 6.4 節 C1～C5，Q-E） | 4、6.4、6.8、8（`[nr-move-to-new-old-leaves]`、`nr-despawn-before-relationships`）、11 |
| S1 | should（要使用者定） | Q-A2 (a) 只扣那一格，物品照送，等同視覺上的複製 | 採用：Q-A2 加 (a′)、(a″)，建議改成 (a″) 預設 (a′) | 4、6.2、6.4、12 |
| S2 | should | Q-A1 (i) 下物品停止跟隨那一 tick 就看自己的可見性 | 採用：寫明作者的規則要照常算跟隨中的實體；不另存上一 tick 的值（NT-1） | 6.4、12、8（`[nr-follow-drop]`） |
| S3 | should | B 沒寫排程要求 | 採用：寫進 B 與第 12 節的比較表 | 6.4、12 |
| S4 | should | 「Insert 被拒時舊值不動」是錯的：Kernel 會拿掉原本的關係 | 採用：第 1 節改正；net 插入前先查目標 | 1、6.2、6.4（(c)）、8（`[nr-rejected-keeps-old]`） |
| S5 | should | 有效可見性只寫了 `peerMask`，帳本迴圈的 `Placed` 分支直接呼叫 `Sees` | 採用：所有讀可見性的地方都換 | 6.4、8（`[nr-follow-placed]`） |
| S6 | should | 雜湊收「跟隨」超出「簡單的結構校驗」 | 採用：不收跟隨（本卡在 Q-B 的範圍內判，第 12 節寫明） | 6.5、7、8、12 |
| S7 | should | 「伺服器下一次的結構會蓋掉 Client 自己的改動」不成立 | 採用：改寫 | 6.9 |
| S8 | should | 「存在」沒說用哪個遮罩；不遞迴是自己加的限制 | 部分採用：寫明用 `peerMask`；不遞迴保留，寫清理由（遞迴要拓撲排序與環；這種實體在 Client 上除了關係沒有資料），RC-NT10 | 6.4、8（`[nr-target-private-only]`） |
| S9 | should | 測試抓不到要抓的錯 | 採用：`[nr-conservation]` 改判「等於 Match 某個已套用的 tick」與 hook 次數、最後一組隨機相關性下比、加 K3 版；補案例與突變 | 8 |
| N1 | nit | `names[]` 只有 7 個 | 採用 | 6.7、8.3 |
| N2 | nit | 握手只比雜湊值，做不到「說明哪一項」 | 採用：拿掉那一句 | 6.5、12 |
| N3 | nit | `Insert` 對兩種失敗都回 false | 採用（併入 S4） | 6.2 |
| N4 | nit | 等目標會擋住實體其他不回滾的值 | 採用：關係的格分開記 | 6.4、8（`nr-k3-wait-whole-entity`） |
| N5 | nit | 同值再插入也打 stamp，每 tick 走結構 | 採用：寫進限界與 RC-NT12 | 6.2、6.9 |
| N6 | nit | 第 1 節的 op 次序不準 | 採用：改正 | 1 |
| N7 | nit | 敵對式檢查還寫成「可選」 | 採用 | 12、13 |
| N8 | nit | 局部純粹 Code Review 的 prompt 帶了設計的說法 | 採用：只給檔案＋行號或 commit 範圍 | 10 |
| N9 | nit | 邊讀邊套用，Malformed 留半套 | 採用：先完整解析 | 6.4、8（`[nr-malformed-whole]`） |
| N10 | nit | `Replicate<ChildOf>` 全有或全無 | 採用：寫進限界；(a″) 讓 `ChildOf` 選 (a) | 6.4、6.9 |
| N11 | nit | 掛在環上的實體、計數的加法沒寫 | 採用 | 6.4、6.7 |
| N12 | nit | `[nr-move]` 沒寫怎麼觀察「走結構」 | 採用：那一 tick 的值全丟 | 8 |
| N13 | nit | K3 回滾重算時讀到的是現在的關係 | 採用：寫進 net 頁、交 I1 | 6.4、10 |

檢查帶出的新決定點：Q-A2 的選項（S1），已併進第 12 節。其他（S6 不收跟隨、S8 不遞迴等）是本卡在已定的範圍內判，列在第 12.1 節。

檢查者的「未確認」：回滾 Module 呼叫 `Restore` 的細節沒有逐行讀（B1 依據 Kernel 程式與 net 頁）；伺服器同一 tick 重用編號沒查（B2 的修法假設不會，本稿放進實作第 1 步與停止條件）；第 3.3 節的 grep 沒重跑（本卡修訂 1 時跑過）。

---

## 15. 實作紀錄（實作第 1～4 步；合併前核准用）

實作：cc040470（C1～C5、替換、跟隨、扣下、K3 的等）、cbd7236c（局部純粹 Code Review 的處理、`nr-` 突變）、32e50d64（突變存活與設計審查的處理）；合併 `origin/gyo2` 67fec4f4。模型／檔位：第 1～3 步 Opus／high（實際 Opus 5.5）；局部與整批的純粹 Code Review Fable／high（`pure-code-reviewer`）；設計審查 Opus／high（脈絡分離、唯讀）。

### 15.1 和本宣告字面的偏離

| # | 宣告 | 實作 | 理由 |
|---|---|---|---|
| 1 | 第 6.4 節：「存在」用 `peerMask` | 扣下也算進去，結果是最大不動點（先當每個實體整份都送，規則拿掉的拿掉到不再變為止） | 局部純粹 Code Review B1：照順序 memo 時互指的關係依求值順序而變，非跟隨的互指會每 tick 來回生刪；`[nr-cycle-own-stable]` |
| 2 | 修訂 8 第 6.11 節：替換是「生成或附上」，結果和今天一樣（修訂 9 已照實作改寫） | 替換只剩生成；`Placed` 同號再放（拿掉又放回）是延續（照 `Placed` 附上或改了，Client 留著自己那份） | 局部純粹 Code Review S3：`Replace(附上)` 在 K1／K2 先刪再查 `Placed` 必失敗；同一 tick 拿掉又放回在伺服器的 `Placed` 差分裡本來就不出現。舊的行為（沒送過的 Peer 刪了再附上→`MissingTarget`）因此改變。使用者定 A（修訂 9，第 15.5 節） |
| 3 | 第 6.2 節：關係來源在值的訊息裡用 `SetIfPresent` | 當 `Malformed` | 發送端一律不在值裡送來源（局部純粹 Code Review S7）；收到就是壞的 |
| 4 | 第 6.4 節：先完整解析 | 解析時另驗 wire 範圍、`Despawn`／`Hide` 不帶元件、來源的目標解得出；同一個編號出現兩次＝`Malformed` | 局部純粹 Code Review S3、S8 |
| 5 | 第 6.4 節 C4：`One` 的關係換目標的先拿掉 | 拿掉這一步 | Kernel 的插入（`World.cpp:1215-1235`，`ExclusiveWorld` 也走這段）把目標清單上原有的來源跑 OnRemove 並拿掉，不記 `Displaced`（`Displaced` 只給同一次套用新加的格）；突變 `nr-set-before-remove` 存活證明觀測上同等。也去掉 K3 會等時座位空幾幀的問題（設計審查 S2） |
| 6 | 第 6.4 節 K3 | 直接寫入時，同一格較舊的等待值丟掉 | `[nr-conservation]` K3 版抓到：較舊的等待值（目標是還沒決定的新容器）在較新的直接寫入之後才 flush；`nr-k3-older-waiting-kept` |
| 7 | 第 6.4 節 C1 | 結果裡拿掉的來源「現在拿掉」 | `Despawn` 的關係不會在 C3 把來源連帶刪 |
| 8 | 第 8.1 節 `[nr-conservation]` 判 hook 次數 | 不判 hook 次數 | 和已核准的限界（C1 先拿掉、C4 再插回多一對 OnRemove／OnAdd，修訂 8）矛盾 |
| 9 | 第 8.1 節 `[nr-k3-rolled-back]` | 比狀態，不比 digest | 會回滾的關係經入口，digest 含入口的歷史 |
| 10 | 第 6.7 節計數 | 多 `PeerLedger::componentsWithheld` | (a″) 的兩種扣法分開數 |
| 11 | （無） | C1 讀 Kernel 的反向清單 `RelationshipTarget<T>`（`ComponentEntry::Source::sourcesOf`），不掃整欄 | 設計審查 S3 |
| 12 | 第 6.4 節 C1 只處理結果裡改到的來源 | 這一則沒改到的來源（藏起的 `Placed`、不在這一則裡的）而目標被刪 → 現在拿掉 | 整批純粹 Code Review S1：藏起的 `Placed` 帶 `ChildOf`、父同一 tick 離開視線時，Kernel 在 C3 把 Client 的 `Placed` 那份連帶刪，之後再看到時 `Attach` 找不到（`MissingTarget`），永遠回不來；`[nr-placed-hidden-child]`、`nr-commit-no-protect-hidden` |
| 13 | 第 6.4 節：跟隨看實體的元件 | 看這個 Peer 收得到的元件（私人元件濾掉之後） | 整批純粹 Code Review S2：私人的跟隨關係沒對 Peer 顯示時，實體被當成跟隨、跳過自己的可見性，而那個關係又不在送的遮罩裡、目標從沒被查，看不到的實體被送出；`[nr-follow-private-source]`、`nr-follow-private-source` |

### 15.2 突變

- 宣告列的 `nr-follow-one-level`、`nr-follow-any-root` 在最大不動點下寫不成單點的改動，改成 `nr-follow-failure-ignored`（跟隨失敗不拿掉）；`nr-relationship-as-value` 改名 `nr-relationship-not-restructured`；`nr-spawn-before-despawn-same-id` 由 `nr-replace-old-kept` 代替。另加 `nr-commit-no-protect-replace`、`nr-replace-old-kept`、`nr-k3-older-waiting-kept`、`nr-follow-private-source`、`nr-commit-no-protect-hidden` 等（現在 `nr-` 28 條）。
- 刪掉：`nr-set-before-remove`、`nr-one-taken-off-when-refused`（程式跟著拿掉，偏離 5）；`nr-k3-wait-whole-entity`（同幀等價：實體其他不回滾的值進 `waitingDirect`，同一幀就在關係的等待之前 flush，外部分不出；要守的性質由構造保證）。
- 第一輪（cbd7236c，find 落在改動範圍的 `nt-` 78 條＋當時的 `nr-` 29 條）：100／107；存活的 7 條中 6 條是測試的問題（K3 的 `cases` 有逗號，doctest 切成兩個 filter、0 個案例；跟隨的判定窗一次都沒開；兩個根之一是 `ChildOf` 的父，連帶刪蓋掉差異），1 條是偏離 5。修正後重跑 `nr-` 27 條：25／27（`nt-` 的 78 條第一輪全殺，之後的改動不碰它們的 find），再刪 1 條等價的。
- **`nr-k3-wait-alive-only`（等的條件不看「目標的生成未決定」，修訂 5 的 B1）**：一度存活。使用者問（`v8-arch-gyo2-393-survivor-investigate`）：「現在沒有服務器裁剪，這個問題還成立嗎？而且這個應該關心的不是槍，而是敵人A吧。」查證：
  - 推論（照程式）：「目標活著、但生成未決定」只在目標同一個編號的退出還沒決定、又進來時出現（`MakeEntity` 寫 `waitingDirect.notBefore`，`Replication.cpp:1286-1294`；K3 在 First 不生不刪，舊的那份留到 Restore）。路徑有三條：(a) 作者用 `PeerVisibility` 裁剪讓 A 離開又回來；(b) 替換（`Placed` 變一般實體，同一則 `Exited`＋`Entered`）；(c) Resync（新世代清掉等待，不經這條）。跟隨的來源、`WithholdEntity` 的來源，A 不在時自己也被刪，回來時自己的生成也未決定（`waitingDirect.count(entity)`），不靠這半句；**靠這半句的是來源一直在**：`WithholdComponent` 的來源，或本來掛在別處、A 回來的那一 tick 才換到 A 的來源。現在的 Object_PvP 開打後全部都送（`games/object_fps_pvp/src/world/PvpWorld.cpp:755-766`），(a) 不會發生；作者自己裁剪時會。
  - 實際跑：(b) 加 `[nr-k3-replaced-target]`，正確的程式與突變都通過——同一 tick 的退出與進來在同一次 Restore 決定，門一直在，關係依編號留著。(a) 原本的 `[nr-k3-target-reenters-before-confirm]` 殺不到，是因為丟整個 datagram 時 tick 41 的結構也一起丟了（同一個 datagram），危險的順序沒發生；改成只讓 41 的值不算（值的訊息改成 tick 2），結構 41 照到：confirmed 停在 40（退出已決定、回來未決定），突變下關係寫在舊的那份上、被那次回滾拆掉、之後永遠不在（`item none` 到結束），正確的程式等到回來決定後寫入。重跑 `nr-k3-*` 3／3 killed。
  - 結論：路徑存在（作者裁剪＋來源一直在＋confirmed 落在退出與回來之間），半句保留，突變被殺。
- `[nr-replaced-placed-continues]`（偏離 2 的案例）沒有單點突變殺得了：延續在兩處決定（伺服器 `Placed` 差分不記同一 tick 拿掉又放回、`replace` 要求現在不是 `Placed`），只改一處結果相同。

### 15.3 審查的處理

| 審查 | 結論 | 採用 | 不採用 |
|---|---|---|---|
| 局部純粹 Code Review（第 1 步，cc040470，Fable／high） | blocker 1、should 8 | B1 最大不動點；S1 `One` 只在新目標會插入時先拿掉（之後偏離 5 整段拿掉）；S2 (a) 生成成功才算；S3 `placedGone` 去重、再成 `Placed` 不當消失、替換只剩生成；S7 當 `Malformed`；S8 解析時驗；世代切換清 `waitingRelationships` | S2 (b)（RC-NT10，已核准）；S4 重構 `ApplyStructure`（記成後續）；S5 三套換手機制統一（`movedNow` 避免多一對 hook；`One` 的先拿掉已在偏離 5 拿掉）；S6（第 6.2 節已核准的代價） |
| 設計審查（第 4 步，cbd7236c，Opus／high） | blocker 0、should 4、nit 6 | S1 文件＋`[nr-replaced-placed-continues]`；S2 `SourceWaits` 一個函式（後半由偏離 5 解決）；S3 `sourcesOf`；N1～N3 文件 | S4 compile_fail 的 CMake 驅動抽到 `tests/common/support/`（Kernel 那份是 #387 的檔，記成後續）；N4、N5（重複解碼、`PutBack` 的 encode 失敗不計數）不改 |
| 整批純粹 Code Review（32e50d64，Fable／high） | blocker 0、should 8、nit 13 | S1、S2（偏離 12、13；先寫失敗的案例再修） | S3 K1／K3 兩種寫入改 Strategy、S4 拆 `ApplyStructure`／`ReplicateOut`、S5 `ComponentEntry` 改型別抹除的類別、S6 `WriteSource` 回傳結果、S7 環與扣下的紀錄移出 `PeerLedger`、S8 固定點改 worklist（J-4 量過，第 15.4 節）：記成後續；nit 不改（N6 世代切換不清 `waitingDirect` 是之前那批的程式） |

### 15.4 判定

- J-1：`gyo_net_tests` 146 案全過（`net.relationship` 34 案）；本機 `ctest -LE gpu` 277／277（合併 `origin/gyo2` 67fec4f4 後）；負向編譯樣本控制組可編譯、兩個變體各以自己的標記失敗。三平台 L1：見 PR。
- J-2：最終 `nr-` 28 條全殺（`nr-k3-wait-alive-only` 補案例後被殺，第 15.2 節）；相關 `nt-` 78 條全殺。
- J-3：權威 digest（6305 行）與 `report` 行（93 行，含協議雜湊）逐位元組相同（base fb052422 vs 最終程式）。
- J-4：沒有關係 ReplicateOut 961.0 → 1013.8 µs（+5.5%，bytes 相同）；有關係 own 1001.4、follow 1003.3 µs，是 none（732.6 µs）的 1.37 倍；都在停止條件內。證據：主 checkout `build/evidence/gyo2-net-relationship/j4/summary.md`。
- 第 6.8 節「K3 上舊目標被刪、同一 tick 換到新目標時，物品不在任何地方的幀數」：**沒有量**。

### 15.5 使用者定的

- **替換的範圍**（偏離 2）：**定 A**（使用者 2026-11-30，`v8-arch-gyo2-393-replace-scope`，修訂 9）：替換只有生成（身分換了）；`Placed` 同號拿掉又放回是延續。從 `-net-tick-as-commit` 推出，不是新的決定；程式與 `[nr-replaced-placed-continues]`、`[nr-commit-replace]` 核對相符，沒改程式。
