<!-- batch: 2026_12_13_gyo2_item_executor_refactor -->
# 2026-12-13 物品套用 executor 重構（`v8-arch-gyo2-item-executor-refactor`）

Owner：Object_FPS_PVP（GYO2 主會話開的任務卡「物品套用 executor 重構」）。分支 `claude/gyo2-item-executor-refactor-fe8030`（draft PR #512，base `gyo2`）。宣告：[item-executor-refactor-declaration.zh-Hant.md](../architecture/target/v2/item-executor-refactor-declaration.zh-Hant.md)。

## 為什麼

#483（物品漏斗純函式化）的純淨 Code Review 指出套用層的結構問題：#2 撿起不走 plan→apply，#4 步內的數量存了三份，#5 同一步撿起又丟下回 `OutOfReach`。使用者 2026-12-12 決定把它們連同小項 #7、#9、#10、#13、#14、#15 開成這張卡（HANDOFF `v8-arch-gyo2-1212-483-merge-approval-3-5`），觸發條件是 #506 合併。#483 宣告第 10.4 節的兩件（帳本拆三個 Resource、`MoveItems` 簽名整理）也等 #506，一起做。

## 宣告（2026-12-13，修訂 0 `9dce2c1b9`）

- 讀 gyo2 `5794f272c` 的套用層（`MoveItems.cpp`、`ItemPlans.*`、`ItemTree.*`、`ItemRequests.*`、`Wielding.hpp`、`Search.cpp`、`PvpWorld.cpp` 的 `SwitchWeapons`、Client 的 `ItemRequestsSent.*`、`CarriedPlacer.cpp`），逐項對照：十一項都還成立，行號在宣告第 1 節。
- #5 的現況在本機實測（宣告第 2 節）：暫時拿掉 `MoveItems.cpp:139-143` 的擋法後，同一步撿起又丟下會成功，背包只在地上（#498 之後沒有雙重狀態）；但另一個人翻出的件不會被忘掉。擋法現在唯一的作用是 I4-search 的 `Revealed` 規則。暫時的改動跑完就還原，沒有提交。
- 別家對照：Bevy `CommandQueue::apply`、`SystemBuffer`／`Deferred`、`#[derive(SystemParam)]`、`Children`；flecs 物品範例的 `stage.merge()` 與只存在物品上的 `Amount`。
- 動工前核准（2026-12-13，HANDOFF `v8-arch-gyo2-1213-approve-512-q1a`，使用者原話「照建議」）：範圍＝修訂 0 全部，**Q1＝A**（擋法搬進 `PlanMove`，回 `TakenThisStep`）。宣告改成修訂 1，只記下核准。

## B0（2026-12-13）：merge gyo2、重核行號、核心 PvP 基準、Q1＝A 的暫時量測

模型／檔位 Opus 5.5／low。

- `git merge origin/gyo2`（`354a4ed1c`，含 #511、#513、#514）→ `b164f6513`，沒有衝突。`git diff --stat 5794f272c HEAD -- games/object_fps_pvp tests/object_fps_pvp` 為空：宣告第 1 節的行號都不變。
- **核心 PvP 改前基準**（`gyo_object_fps_pvp_core_script`，`test` preset，本機 Intel Mac；主 checkout `build/evidence/gyo2-item-executor-refactor/`）：一般輸出 `core_b0.txt`（exit 0，26885 行）；`--report --check` `core_b0_report.txt`（exit 0，27090 行，match／client protocol `9b164f167dd51f9c`）。之後每批照這兩份逐位元組比對。
  - 和 #483 的 `core_b6*.txt` 不同（行數不同）：#483 合併後 gyo2 又合了別的卡。本卡以 B0 為準。
- **Q1＝A 的暫時量測**（宣告第 7.1 節的未確認項）：`ItemRefusal` 暫時加 `TakenThisStep = 12`、`kItemRefusals` 改成 13，重建後一般輸出與 `--report --check` 都和 B0 **逐位元組相同**，protocol hash 不變（`core_b0_q1a_probe*.txt`）。protocol hash 只算登記名與 codec 的版本（`engine/modules/net/src/Replication.cpp:23-45`），不算 enum 的值。codec 的版本照 #475 加 `NotRevealed` 的前例維持 1（升版本會改 protocol hash，就是第 9.2 節的停止條件）；舊版 Client 收到不認識的原因會把那則結果當壞資料丟掉（`ItemRequests.cpp:95`），Match 與 Client 本來就要同版本。暫時改動已還原。
- **ctest**（`-L "cpu|shader" -j4`）：`b164f6513`，328/328 通過（`b0_ctest.log`）。

## B1（2026-12-13）：移檔與小項（#9、#7、#13、#14）

模型／檔位 Opus 5.5／medium。

- **#9**：`ItemOpKind`、`ItemOp`、`ItemRefusal`（含說明）、兩個常數搬到新的 `world/ItemOps.hpp`（只 include `engine/kernel/Kernel.hpp`）；`ItemRequests.hpp` include 它，`ItemPlans.hpp` 改 include 它。
  - **和宣告不同**：`ItemPlans.hpp` 還經 `Search.hpp` 帶進 `engine/net/Codec.hpp` 與 orchestration（`Search.hpp` 把 `Revealed` 和它的 codec、登記放在一起），只搬 `ItemOps.hpp` 的話 #9 沒有真的解決。`ItemPlans.hpp` 只經參考用到 `Revealed`，所以改成前置宣告 `struct Revealed;`，`Search.hpp` 只在 `ItemPlans.cpp` include。不另拆 `Search.hpp`（前置宣告就夠，拆檔是多出來的結構）。
- **#7**：`CheckPlace`、`PlanPickup`、`PlanMove` 拿掉 `const GameRules&` 參數，從樹讀。`ItemTree` 加 `Rules()` 與 `DefinitionOf(const Item&)`（未知定義回 nullptr），`SlotsOf`、`Places`、`RoundStacks` 都經它判未知定義。`CheckPlace`、`PlanPickup`、`PlanMove` 讀「要放的件」與「被併的疊」的定義時直接解參考：這些件一定是規則認識的（地上的件、權威端樹裡的件；未知定義只會出現在 `CarriedPlacer` 讀的存檔樹裡，而它不經 `PlanMove`，被放進去的也是 `FindItem` 找到的件）。照 AGENTS §3 不為誤用加分支。
  - 呼叫端：`CarriedPlacer.cpp`、`GroundView.cpp`、`MoveItems.cpp`，測試 `ItemPlanTests.cpp`（6 處）、`PickupTests.cpp`（17 處，`PlanPickup(rules, Worn(rules, …))` → `PlanPickup(Worn(rules, …))`）：只拿掉第一個參數，判定不變。
- **#13**：`BuildItemRequests(setup)`（資源、兩個 System，Sim 與 Solo 都呼叫）與 `HandOverItemRequests(setup, ClientExchange&)`（Sim 才呼叫：Prepare 時接手、`ExchangeOut` 時交出）。Prepare 照登記順序執行（`Setup.hpp:267-268`、`Product.cpp:500-502`），交接的 Prepare 讀得到已設定的資源。`ClientWorld.cpp` 的兩個呼叫端照改。
- **#14**：`TakeOut(active, slot, weapon, now, step)`（`slot = target = 那格`、`readyTick = now + draw`），換到目標格與退回預設武器兩個分支都呼叫；退回預設武器另設 `since = now`。寫入的值和以前逐欄相同。
- **突變的 `find` 改寫**（守的性質不變，README「尋ねずに行い、事後に報告するもの」）：`pvp-reload-caliber-ignored`（`RoundStacks` 改經 `DefinitionOf`）、`pu-prompt-fits-ignored`、`mc-give-unseen-stacks`（少 `rules` 參數）、`pvp-ws-no-draw-time`（`readyTick` 移進 `TakeOut`；`what` 改寫：現在兩個分支都會被它打到）、`pvp-k3-put-away-not-changed`（`find` 改成 `TakeOut` 那一行，`replace` 不變）。新突變：0 條（四項都是移動或收斂，沒有新的決定）。
  - `pu-merge-by-caliber`：`replace` 裡用到被拿掉的 `rules` 參數，第一輪 build_failed。`replace` 改成 `tree.DefinitionOf(entry->item)->ammoCaliber`（突變的內容不變：照口徑併疊），重跑 killed。

驗證：
- 核心 PvP：一般輸出與 `--report --check` 都和 B0 **逐位元組相同**（`core_b1.txt`、`core_b1_report.txt`）。
- ctest（`-L "cpu|shader" -j4`）：328/328（`b1_ctest.log`；最後一處修改後重建再跑一次）。
- 相關突變（D184）：`find` 落在改動的檔（`ItemPlans.*`、`ItemTree.*`、`Wielding.hpp`、`CarriedPlacer.cpp`、`ItemRequestsSent.cpp`、`ItemRequests.hpp`，`PvpWorld.cpp` 的 `TakeOut`～`SwitchWeapons`、`GroundView.cpp` 改的那一條）共 57 條：第一輪 56 killed、1 build_failed（上面那條），改後 1/1 killed → **57/57**（`b1_mutations.log`、`b1_mutations_rerun.log`）。

## B2（2026-12-13）：ItemTree 索引、InSlot／RootOf（#15）

模型／檔位 Opus 5.5／high。

- **兩個索引**（宣告第 4.3 節）：`at_`（id → entries 的位置）與 `children_`（holder → 子件，照格排序；同格照放進來的先後，`upper_bound`）。權威掃描 ZS7 不准 `unordered_*`，用 `std::map`。建構時 `Index()` 建一次。
  - `Find` 查 `at_`；`In` 只看 holder 的子件；`HeightOf` 沿子件遞迴（O(子樹大小)）；`Places` 從根沿子件走（跳過未知定義、不是容器、超過 `kMaxCarriedDepth` 的件，和以前同一個判法）；`Take` 沿子件收子樹、刪掉後 `Index()` 重建（刪除會移動位置，重建比逐筆修正簡單）；`Graft` 改成逐件 `Add`。
  - entries 的順序和以前一樣（`Add`／`Graft` 接在尾端、`Take` 保持其餘的先後）。唯一不同：`Take` 回傳的子樹裡，兄弟件的先後從「讀進來的順序」變成「格的順序」；它只影響接到另一棵樹後 entries 的排列，不影響任何讀法（`In`、`Places`、`InPlaceOrder` 都照格）。
- **可改的 `Find`／`In` 拿掉**：外面改樹只能經 `Add`、`Move`（換 holder 與格）、`SetCount`、`Take`、`Graft`，索引不會被繞過。呼叫端：`ApplyToTree`（同一棵樹的 PlaceItem → `Move`；MoveCount、SplitNew → `SetCount`）、`MoveItems.cpp` 的 PickUp 併疊（`SetCount`）。
- **ECS 上的走訪集中到 `ItemTree.hpp`**：`ItemTree::InSlot(held, items, holder, slot)`（原 `Wielding.hpp` 的 `SlotItem`）、`ItemTree::RootOf(items, item)`（原 `Search.cpp` 的 `rootOf`，以 `kMaxCarriedDepth` 為上限）。呼叫端：`Wielding.hpp`（`WeaponInSlot`）、`Search.cpp`、`PvpWorld.cpp`（`ItemInSlot`）、`ItemRequestsSent.cpp`。
- **新測試**「world: item tree: after its changes a tree answers as one read anew from its entries」（`[tree-index]`）：同一個 holder 的件讀進來的順序和格序相反，`Move`、`SetCount`、`Add`、`Take`、`Graft` 之後，每一步都和「用同樣的 entries 重新讀一棵樹」比：`InPlaceOrder`、`Places`、每件的 `In`／`HeightOf`／`DepthOf`。
- **突變**：
  - `find` 改寫（守的性質不變）：`pvp-held-not-active-slot`（`file` 改成 `ItemTree.hpp`）、`pvp-i4m-no-ledger`（`find` 改成 `Move` 那一行）、`pvp-i4m-place-order`、`i4p-apply-empty-kept`、`i4p-apply-split-whole`。
  - 新增 4 條（索引的維護，都由 `[tree-index]` 殺）：`pvp-tree-move-no-unlink`、`pvp-tree-link-as-read`、`pvp-tree-take-no-reindex`、`pvp-tree-add-no-link`。

驗證：
- 核心 PvP：一般輸出與 `--report --check` 都和 B0 **逐位元組相同**（`core_b2.txt`、`core_b2_report.txt`）。
- ctest（`-L "cpu|shader" -j4`）：328/328（`b2_ctest.log`）。
- 相關突變（D184）：`find` 落在 `ItemTree.*`、`ItemPlans.cpp`、`Wielding.hpp`、`Search.cpp` 的全部，`MoveItems.cpp`、`PvpWorld.cpp`、`ItemRequestsSent.cpp` 落在改動行的，加上 4 條新的，共 44 條：**44/44 killed**（`b2_mutations.log`）。

## B3（2026-12-13）：PlanPickup 回效果序列（#2）

模型／檔位 Opus 5.5／high。

- **`PickupPlan{refused, effects, left}`**（宣告第 4.2 節）：併進已有的疊各是一個 `MoveCount{from = 撿的件, onto, count}`（照格序），整件放進空格是一個 `PlaceItem{item, holder, slot}`，排在最後。`merges`／`into`／`slot` 三個欄位與「`slot == 0` 表示沒放進去」的哨兵拿掉。`PickupPlan` 的宣告移到 `MoveEffect` 之後。
  - **和宣告不同（補一個參數）**：效果要寫出「撿的是哪一件」，`PlanPickup` 多一個 `id` 參數（`PlanPickup(tree, id, item, count, height)`）。權威端與 Client 的提示傳地上那件的 entity；`CarriedPlacer` 給的件還不在任何清單裡，傳一個樹裡沒有的號碼（`paths_.size() + 1`，它的效果不讀這個號碼）。
- **讀效果的三處**都用 `std::visit(EachEffect{...})`：`MoveItems.cpp` 的 `PickUp`（`MoveCount` → 那一疊加數，`PlaceItem` → 記下放到哪裡；撿起不會有別種效果，其餘一個空的泛型分支）、`CarriedPlacer::Place`（原本的合併迴圈拿掉）、`GroundView` 只讀 `refused`（只補 `id`）。`PickupRecord` 的條件從「`merged != 0 || slot != 0`」改成「效果不是空的」：併疊的數量一定大於 0，兩者相同。
- **測試**：`tests/object_fps_pvp/world/PickupPlanSupport.hpp` 的 `Spread(plan)` 把效果攤成「併了哪些、放到哪裡（slot 0：沒放）」。`PickupTests.cpp` 的 17 處呼叫補 `kLying`（地上的件，不在任何樹裡），讀 `merges`／`slot`／`into` 的地方改讀 `Spread(plan)`；`ItemPlanTests.cpp` 的 `[check-place]` 一處同樣。判定的值不變。新增一條判定 `[pu-plan-effects]`：先併、後放，每個效果都寫著撿的那一件。
- **突變**：
  - `find` 改寫（守的性質不變）：`pu-prompt-fits-ignored`、`mc-give-unseen-stacks`（補 `id` 參數）、`pvp-pickup-record-merge-silent`（`find` 改成「效果不是空的」、`replace` 改成「有放進格子」）。
  - 新增 2 條（由 `[pu-plan-effects]` 殺）：`pu-plan-merge-unnamed`、`pu-plan-place-unnamed`。

驗證：
- 核心 PvP：一般輸出與 `--report --check` 都和 B0 **逐位元組相同**（`core_b3.txt`、`core_b3_report.txt`）。
- ctest（`-L "cpu|shader" -j4`）：328/328（`b3_ctest.log`）。
- 相關突變（D184）：`find` 落在 `PlanPickup`、`PickUp`、`CarriedPlacer.cpp`、`GroundView.cpp` 改的那一行，或殺它的測試是撿起計畫／`[check-place]` 的，加上 2 條新的，共 22 條：**22/22 killed**（`b3_mutations.log`）。

## B4（2026-12-13）：ItemStep（UoW）與 Commit、StepChanges 拿掉、#10

模型／檔位 Opus 5.5／high。

- **`ItemStep`**（`include/object_fps_pvp/world/ItemStep.hpp`，宣告第 4.1 節）：一步裡碰到的樹都在它身上，第一次讀時記下「步首的樣子」（`ItemState`：`ItemIn` 或 `OnGround`、數量）。
  - 玩家的樹：`PlayerTree(player)`，第一次要時讀。
  - 地上的件：`OnGroundNow(id)` 讀成 `LyingItem{item, count, on, inside}`（`inside` 是 `OfGround` 的樹，根深度 1）；被搜的容器的樹就是它的 `inside`（`SearchedTree(holder)`）。被撿走或併光 → 不在 `lying_`，`OnGroundNow` 回 none；丟下 → 成為新的 `LyingItem`（帶 `DropPlace` 的位置）。`StepChanges::taken`／`removed`／`made` 與 `step.searched` 由此拿掉。
  - **一條 `Apply(effect, into, WorldSays)`**：撿起的效果（`PlanPickup`）與請求的效果（`PlanMove`）都走它；效果指名的那一件，`ItemStep` 從它現在所在的地方拿（某棵樹，或地上）。`ApplyToTree` 併進來後拿掉（第 10.3 節記給 I4-ui 的那一條照舊）。
  - **`Changes()`**：把每一件的步首和步尾比對，只回有變的（每件一筆，照 id 排序）；`MoveItems.cpp` 的 `Commit` 把它寫成指令：位置變了 → `ItemIn`／`OnGround` 的 insert、remove，離開地上時 `TakeGroundDerived`；拆出來的 → `Insert Stack`；其他數量變了 → 寫 `Stack`；不在了 → `Despawn`。
  - **例外照宣告**：`SplitNew` 的 `Spawn` 仍在套用之前（`Carry` 裡，同一個時間點、同一個 bundle），新 id 經 `WorldSays.made` 交給 `Apply`；它的「步首」是 spawn 時的 `ItemIn` 與數量，`Changes` 一律回它（`made`）。換彈停掉、`WeaponTaken`、`PickupRecord`、`Revealed`、`Searching` 留在 `Carry`／`PickUp` 當下。
  - **和宣告不同的形（兩處）**：
    1. 宣告寫 `ItemStep(rules, ItemReads&)` 與 `Commit(ItemWrites&)`。實作成讀取來源的 class template（`ItemStep<Held, Items, Stacks, Ground>`，和 `ItemTree::Of` 同一種讀法：System 的 Query 或 World），`Changes()` 只回比對結果，寫成指令的 `Commit` 在 `MoveItems.cpp`。理由：比對（純）和寫 Kernel 指令分開，不經 System 就能直接測比對（`ItemStepTests.cpp` 用 World 當四個來源讀 `Changes()`）；對應 Bevy `SystemBuffer` 的資料／apply 二分。寫位置與數量的指令仍只有 `Commit` 一處。`ItemReads`／`ItemWrites` 的打包照計畫在 B5。宣告記為修訂 2（第 4.1 節末）。
    2. 宣告寫 `Apply(const MovePlan&, ...)`；實作吃一個 `MoveEffect`（撿起的計畫有多個效果、請求的計畫一個，兩者都逐個給它）。
  - `TakenThisStep(id)`（步首在地上、現在不在地上）取代 `changes.taken`；B4 先給 `Carry` 的舊守衛用，B5 照 Q1＝A 搬進 `PlanMove`。`Exists(id)`（步讀過的看樹與地上，沒讀過的看 World）取代 `NotHeld` 時的 `items／ground／made／removed` 判斷。
- **#10**：分派時，user 沒有玩家的請求不進 `work`：有紀錄 → 回記下的結果，沒有 → 回 `NoPlayer`、不記。迴圈裡的 `!players.Contains(actor)` 分支與 `outcome.refused != NoPlayer` 的條件拿掉（請求只會分給有玩家的 actor）。回覆的順序：以前 actor 0 排在 `std::map` 最前，現在在分派時就進 `outbox`，仍在所有有玩家的回覆之前。
- **測試**：
  - 新檔 `ItemStepTests.cpp`（用 World 當讀取來源，不經 `MoveItems`）：`ItemPlanTests` 原本經 `ApplyToTree` 的判定（`[apply-place]`、`[apply-merge]`、`[apply-split-new]`、`[apply-drop]`）照原意搬過來；新增 `[apply-drop]` 丟下後在地上、`[step-ground]`（撿起：先併、剩下的整件放進去，不再在地上）、`[step-changes]`（撿起、拆出再併回、丟下之後，每件一筆，步首與步尾）。
  - `ItemPlanTests` 的「PlanMove's effects」只留計畫的判定；「已經在那一格」改用 `ItemTree::Move` 造出（判定不變）。
  - `ItemRequestTests` 新增「moves in one step … end where each would as a step of its own」（`[pvp-step-commit]`）：E 併疊＋剩下的放口袋，同一步的請求把兩疊搬進背包；E 把整箱併光；E 撿起正在搜的背包，同一步把裡面的件搬出來；拆出再併回、另一個拆出的保留 `Stack`。請求若早於 E 會被拒（不在手上、未揭露），沒被拒就證明它們在 E 之後的同一步。
- **突變**：
  - `find` 搬到新位置（守的性質不變）16 條：`pu-taken-set-dropped`、`pu-pickup-ground-kept`、`pu-merge-ground-kept`、`pu-no-active-on-pickup`、`pvp-i4m-drop-two-steps`、`pvp-i4m-no-ledger`、`pvp-i4m-reach-any`、`pvp-i4m-ground-gone`、`pvp-i4m-noplayer-kept`（改成「沒有玩家時也記下」）、`pvp-i4m-ask-user`、`pvp-i4s-reach-any-search`、`pvp-i4s-drop-taken`、`i4p-apply-empty-kept`、`i4p-apply-split-whole`、`i4p-apply-joined-none`（後三條的 `cases` 改成 `ItemStepTests`）、`i4p-move-keeps-reload`。
  - 新增 10 條（`pvp-step-*`）：`Commit` 的每一種（新疊沒有 `Stack`、數量沒寫、併光的沒 despawn、丟下的留著 `ItemIn`）、`Changes` 的比對（新疊沒變就略過、新疊沒記）、落地件的維護（併光的留在地上、整件撿走的還在地上）、`Exists`、#10（沒有玩家時不回記下的結果）。

驗證：
- 核心 PvP：一般輸出與 `--report --check` 都和 B0 **逐位元組相同**（`core_b4.txt`、`core_b4_report.txt`；設計審查後的修正之後再跑一次，仍相同）。發指令的時間點移到步尾，`--report` 沒有變。
- ctest（`-L "cpu|shader" -j4`）：
  - 設計審查前：328/328。
  - 設計審查後的修正之後：326/328。逾時 2 條：`gyo_os_tests`、`os.wake_fallback`，各 60 s，都是 Engine 的 OS 測試、和物品無關。單獨重跑 2/2 通過，各約 1 s（`b4_ctest.log`、`b4_ctest_os_rerun.log`）。判為偶發，未追。
- 相關突變（D184）：`MoveItems.cpp`、`ItemStep.hpp` 全部，加上殺它的測試是「PlanMove's effects」或 `ItemStepTests` 的，共 39 條。
  - 第一輪：34 killed，1 build_failed，4 survived。
    - build_failed：`pvp-pickup-record-merge-silent` 的 `replace` 用到已不存在的變數，`replace` 改成「最後一個效果是 PlaceItem」。
    - 在 World 層等價：`pu-taken-set-dropped`、`pvp-step-lying-kept-on-place`（`Changes` 取先讀到的那棵樹）、`pvp-step-ground-emptied-kept`（Match 本來就會移除歸 0 的疊）。改由 `ItemStepTests` 的 `[step-ground]` 殺，並加一例「整箱併光」。
    - 測試缺口：`pvp-step-noplayer-kept-unread`（沒有玩家的 user、紀錄裡已有的編號，回記下的結果）。這是既有缺口，`[pvp-i4m-noplayer-kept-result]` 補上。
  - 這 5 條重跑：5/5 killed。設計審查後的修正之後，39 條全部重跑：**39/39 killed**（`b4_mutations.log`、`b4_mutations_rerun.log`、`b4_mutations_final.log`）。
  - 另外記一件：第一次整理 id 清單時腳本出錯，`--only` 變成空的，執行器改跑全部條目的基準線。基準線在 `client: departure cutscene: multiplayer*` 失敗一次，單獨重跑 3/3 通過，判為偶發（`b4_mutations_emptyonly.log`）。之後開跑前都先確認清單不是空的。
- **設計審查 1**（Opus 5.5／high，子 Agent，唯讀）：結論「修正後可以提交」。宣告第 9.1 節四件中，(a)、(b)、(c) 成立；(d) 見下面第 2 點。
  1. 修正：`SearchedTree` 與丟下時讀容器的格，改經 `ItemTree::SlotsOf`（也就是 `DefinitionOf`），不直接索引 `rules.items`。
  2. 交設計審查 2：`ItemTree.hpp` 以外還在走持有關係的程式（`PvpWorld.cpp`、`Corpses.cpp`、`Carried.hpp`）。宣告的盤點已在修訂 2 更正。
  3. 修正：`into` 與 `WorldSays::made` 的註解補上約定；`MoveStep::items`／區域變數 `moved` 統一成 `itemStep`。
  4. 修正：dev_log 寫的偏離理由改對；偏離本身記進宣告修訂 2。
  5. 不改：「從 `Stack` 讀數量」有兩份寫法（`ItemStep.hpp`、`ItemTree.hpp`）。審查者也說可以不改。

## B5（2026-12-16）：#5 照 Q1＝A（`TakenThisStep`）、帳本拆三、`MoveItems` 打包

模型／檔位 Opus 5.5／high。開工前 merge `origin/gyo2`（`42be5a1eb`，含 #488、#501、#516；沒有碰物品的檔，沒有衝突）。

- **#5（Q1＝A，宣告第 4.6 節）**：
  - `ItemRefusal::TakenThisStep = 12`，加在最後；`kItemRefusals` 從它推出（13）。說明寫使用者的理由：別人在容器裡翻出的件，容器被撿走時要忘掉（I4-search），所以這件到下一步前留在手上。
  - `ItemStep` 在「步首在地上的件被接進樹」時記進 `taken_`；`TakenThisStep()` 回這個集合。和 B4 的 `TakenThisStep(id)`（步首在地上、現在不在地上）對「在樹裡的件」相同：件只會經 `PlaceItem` 從地上進樹；併光的件已不在任何樹，Drop 先回 `NotHeld`。
  - `MoveReach` 多一個 `takenThisStep`（預設空集合 `kNoneTaken`），`PlanMove` 對其中的件的 Drop 回 `TakenThisStep`，排在 `NotRevealed` 之後。`Carry` 的特例與過時的註解（「同步點先 Remove 後 Insert」）拿掉。
- **帳本拆三（宣告第 4.5 節）**：`ItemRequestLedger` 拿掉；`ItemRequestRecord`（加 `kInSummary = false`）、`ItemInbox`、`ItemOutbox` 三個 Resource。**和宣告不同**：後兩個不是各包一個 `StepQueue` 的新型別，而是 `StepQueue<ItemAsked>`、`StepQueue<ItemRequestResult>` 的別名，`StepQueue` 加 `kInSummary = false`（Resource 由 payload 型別區分，同 Bevy `Messages<M>`；宣告修訂 3）。登記名 `object_fps_pvp.ItemRequestRecord`／`.ItemInbox`／`.ItemOutbox`。`AskItemRequests`／`AskLocalItemRequests` 只寫 `ItemInbox`，`SendItemResults` 只寫 `ItemOutbox`，`MoveItems` 三個都寫。
- **`MoveItems` 打包**：16 個參數收成 7 個：`interacted`、`players`、`walls`、`rules` 與具名 struct `ItemReads`（`ground`、`held`、`items`、`stacks`）、`ItemWrites`、`ItemRequestsAt`（`record`、`inbox`、`outbox`、`info`、`tick`）。寫法照 #506（`using ParamFields = K::TypeList<...>`，以值收）。
  - **和宣告不同（設計審查 2 之後）**：`ItemWrites` 再分成兩個巢狀 pack：`ItemCommit{commands, despawn}` 只給 `Commit`；`ItemEffects{spawn, timings, weapons}` 給 `MoveStep`（`Carry`／`PickUp` 只拿得到這一組）。「只有 `Commit` 發位置與數量的指令」由結構守。
  - **和宣告不同：`ItemStep` 不拿整組 `ItemReads`**（自己判，設計審查 2 補強理由）：`ItemReads` 是 `MoveItems.cpp` 裡一個 System 的參數形狀，`ItemStep.hpp` 是公開 header，收了依賴方向就反了；`ItemStep` 把四個來源原樣交給 `ItemTree::Of`，`Of` 本來就分開收。另外 Kernel 的 handle 只有 `Fetch` 建得出來，`ItemStepTests` 也不能直接建 `ItemReads`。
- **`ShowPlayers` 改用 `ItemTree::RootOf`**（設計審查 2 第 2 點，宣告第 4.3 節修訂 3）：沿 `ItemIn` 往上找最外層 holder 的迴圈和 `RootOf` 是同一段知識，改成呼叫它（合法的樹結果相同，深度上限也只剩一份）。其餘走持有關係的程式逐處判為留著，理由記在宣告修訂 3。
- **測試**：
  - `[pvp-i4s-drop-taken]`（`SearchTests.cpp`）的判定照宣告第 7.2 節改成 `== TakenThisStep`，測試名稱的理由一併改；同一案 208 行（在撿的人手上、不在地上）、`[pvp-i4s-no-gone-stop]`、`[pvp-i4s-keep-root]` 不變。
  - 第 7.2 節第 3 點「同一步撿起後移到自己的另一格仍成功」：規則現在在 `PlanMove`，加在 `ItemPlanTests` 的計畫層（`[plan-taken-this-step]`：Drop 被拒、排在 `NotRevealed` 之後、沒撿的件照丟、Move 與 Split 不被拒）。World 層的同一件事，B4 的 `[pvp-step-commit]` 第一個情境已在驗：同一步從地上撿起的箱子，用請求移進背包。
  - `HandInTests`：拒絕原因的邊界 12／13 → 13／14；來回加 `TakenThisStep`；固定值 `TakenThisStep == 12`（`[pvp-step-wire-taken]`）。「the ledger keeps…」的測試名改成「the record keeps…」（型別已拿掉；標籤 `[pvp-i4m-ledger-keep]` 留著），突變 `pvp-i4m-ledger-unbounded` 的 `cases` 跟著改。
  - 帳本拆三之後的寫法（入列 `ItemInbox`、讀 `ItemRequestRecord`）：`ItemTestSupport.hpp`、`ItemRequestTests.cpp`、`PickupTests.cpp`、`SearchTests.cpp`、`ClientTests.cpp`，判定不變。`ItemStepTests` 的 `[step-ground]` 改讀 `TakenThisStep().contains(...)`。
- **突變**：
  - `find` 跟著改寫 9 條：`pu-no-active-on-pickup`、`pvp-i4m-no-idempotency`、`pvp-step-noplayer-kept-unread`、`pvp-i4m-noplayer-kept`、`pvp-i4m-solo-not-asked`、`i4q-ask-peer-as-user`、`i4q-local-user-dropped`、`i4p-move-keeps-reload`，以及 `pvp-i4s-drop-taken`（改成拿掉 `PlanMove` 的那一條檢查）。
  - 新增 5 條：`pvp-step-taken-unrecorded`（`ItemStep` 不記）、`pvp-step-taken-unpassed`（`MoveItems` 不傳）、`plan-taken-every-op`（Move／Split 也擋）、`plan-taken-before-not-revealed`（順序對調）、`pvp-step-wire-taken-unknown`（codec 不認）。
- 突變另改 `find` 2 條（`pu-no-active-on-pickup`、`i4p-move-keeps-reload`：`step.effects.`）；`pvp-i4m-ledger-unbounded` 的 `what`／`cases` 跟著測試名改。

驗證：

- 核心 PvP：一般輸出與 `--report --check` 都和 B0 **逐位元組相同**（`core_b5.txt`、`core_b5_report.txt`）。`ItemRefusal` 多一個值、帳本拆成三個 Resource，`--report` 都沒有變；和 B0 的暫時量測一致。
- ctest（`-L "cpu|shader" -j4`，審查後的修正之後）：**331/331**（`b5_ctest.log`）。
  - 審查前跑過一次：329/331。`object_fps_pvp.world` 逾時 120 s；`object_fps_pvp.client.4` 失敗，跑了 242 s。當時機器負載平均約 200（其他會話在建置）。
  - 單獨重跑都通過：world 直接跑 50.8 s；ctest `-j2` 下 world 103.6 s、client.4 138.6 s（`b5_world_direct.log`、`b5_client4.log`、`b5_ctest_rerun.log`）。前幾批 world 的時間隨負載在 42～112 s 之間，判為負載所致。
  - client.4 是 gyo2 已記的偶發 `[pvp-depart-shot-plays]` 所在的分片，但那次沒有輸出，是哪一個測試案例失敗：未確認。
- 相關突變（D184）：60 條，**60/60 killed**（`b5_mutations.log`）。範圍：
  - 新增的 5 條，`find` 改寫過的。
  - `find` 在 `MoveItems.cpp`、`ItemRequests.cpp`／`.hpp`、`ItemStep.hpp`、`ItemOps.hpp` 的。
  - 殺它的測試在本批被改過的。
  - `ShowPlayers` 附近的 4 條。
  - 另外記一件：第一次跑時，清單裡有一條 `cases` 是 `client:*` 的（`pvp-character-not-shown`）。它是因為 `ClientTests` 只改了寫法才被挑進來，和本批無關；它的基準線（整套 client 測試）在高負載下超過 300 s，執行器中止，一條都沒跑（log 已被下一次覆寫）。拿掉它之後重跑。
- **設計審查 2**（Opus 5.5／high，子 Agent，唯讀快照）：結論「修正後可以提交」，沒有 must。
  1. should：`MoveStep` 帶整個 `ItemWrites&`，`Carry`／`PickUp` 拿得到 `commands`／`despawn` → 已修，拆成 `ItemCommit`／`ItemEffects`。
  2. should：`ShowPlayers` 的找根迴圈漏盤點 → 已改用 `RootOf`。
  3. should：B5 和宣告不同的兩處沒有標出 → 已在本節標出，宣告修訂 3。
  4. nit：`ItemReads` 裡有寫入的 `stacks` → 不改；註解已寫「the counts (which only Commit writes)」。
  5. nit：`StepQueue` 的 `kInSummary` 註解 → 已改成「As a Resource, never decision data」。
  6. nit：`kNoneTaken` 沒有註解 → 已補。
  7. nit：測試名的 ledger → 已改。
  8. nit：`HeldQuery`／`ItemQuery` 和 `PickupHeldQuery`／`PickupInQuery` 是同一型別、兩個名字 → 既有問題，不在本卡範圍，轉主會話。
  - 第 3 點（`ItemTree.hpp` 以外的持有關係走訪）逐處的判斷記在宣告第 4.3 節修訂 3。`Carried.hpp` `CarriedIn` 和 `ItemTree` 重複最多，但第 3.2 節排除，轉主會話判要不要記成後續。
  - Q1＝A 的語意，審查逐路徑對過，和 B4 相同。

## B6（2026-12-16）：純淨 Code Review 與修正、L1、Linux 完整重跑

**純淨 Code Review**：
- 執行：`pure-code-reviewer`，Opus 5.5／high，prompt 只給 git 範圍 `42be5a1eb..5624c05d7`（本線 B1～B5）。
- 同模型：navigator 規定純淨審查用 Fable。主會話 12-16 指示這張卡只碰遊戲層，照原計畫用 Opus，所以審查者和實作者同一個模型。
- 審查者沒有讀文件、設定、註解，也沒有建置。

| # | 指摘 | 處理 |
| --- | --- | --- |
| 1 | `TakenThisStep` 是補洞：真正的缺口是 `SearchItems` 輪詢狀態，看不到同一步「撿起又丟回」；應改用事件 | **交使用者**（推翻 Q4＝A／Q1＝A），見下 |
| 2 | `PlanPickup` 要 id，`CarriedPlacer` 編一個 `size()+1` | 不改：`CarriedPlacer` 的樹用自己的 id 空間（`paths_` 的編號），`size()+1` 在那個空間裡就是一件新的。效果序列讓權威與 Client 讀同一份計畫，是宣告 #2 的目的 |
| 3 | `DefinitionOf` 回 nullable，計畫卻直接解引用；`Rules()` 沒有呼叫者 | `Rules()` 刪掉。解引用不改：計畫的前提是「規則認得的件」，三處都有寫；#7 之前也是直接索引 `rules.items` |
| 4 | `Apply` 要呼叫者給 `into`，其實推得出來（設計審查 1 也提過） | 改：`Apply(effect, says)` 從效果的 holder／onto 自己找目的樹（`HolderOf`、`Holding`）；`Carry` 的 `into` 只剩揭露時要的根 |
| 5 | `HandOverItemRequests` 靠 prepare 的登記順序 | 不改：Engine 保證 prepare 照登記順序（`Setup.hpp:267-268`），宣告第 4.4 節 #13 已寫 |
| 6 | `InSlot`／`RootOf` 是 class 裡的 static；`RootOf` 超過上限時截斷 | 不改：放在 `ItemTree.hpp`、和 `Of` 一起，是宣告第 4.3 節核准的「讀法集中」。上限由規則保證（`TooDeep`），`ShowPlayers` 只在資料錯時會有差 |
| 7 | 回覆記下的結果組了兩次 | 改：`AnswerOf(request, kept)`。`MoveOutcome`／`Kept`／wire 的結果不合成一個型別（wire 訊息另有 peer、request） |
| 8 | `ItemTree` 的 `Take` 整個重建索引、`At` 用 `at_.at()` 丟例外、`Unlink` 找不到時是 UB | `At`、`Unlink` 改成 `GYO_ASSERT`（和 `Holding` 一致，守的是索引的不變式）。`Take` 不改：`entries_` 是 vector，刪掉後位置會位移，位置索引本來就要重建 |
| 9 | 小處 | 改：`CarriedPlacer` 明列每一種效果（不用 catch-all）；揭露的條件提到迴圈外；`kItemOpKinds` 從最後一個值推出。不改：`ItemReads` 的名字（設計審查 2 第 4 點同）、同一個 userId 兩個玩家（Match 不會有） |

**第 1 點的決定：B′（使用者 2026-12-16，HANDOFF `v8-arch-gyo2-1216-512-taken-by-message`）**。原話：「這個照建議，為何用輪詢，Engine明明有提供事件支持，輪詢對於一個不確定的何時發生的需求，本身就是很"笨"的方案。」推翻 12-11 Q4＝A 與 12-13 Q1＝A；宣告修訂 4（第 0、3、4.6、7.1、7.2、10.1、10.4 節）。

改法：
- 拿掉 `ItemRefusal::TakenThisStep`、`MoveReach::takenThisStep`、`kNoneTaken`、`PlanMove` 的那一行。`ItemPlans.*`、`ItemPlanTests.cpp` 取回 B4（`de9292e1b`）的版本；`ItemOps.hpp`、`HandInTests.cpp` 只還原 `TakenThisStep` 的部分（`kItemOpKinds` 與「record keeps」的測試名是 B5／B6 的，留著）。wire 回到 B4 的形。
- `ItemStep` 照舊記「步首在地上、這一步被接進樹的件」，改名 `TakenOffGround()`。Commit 只比步首步尾，撿起又丟回在比對裡是「地上→地上」，只有套用當下知道。
- `Commit(itemStep, commit, stacks)` 發完指令後，依 id 升冪對每一件發 `TakenOffGround{item}`（`ItemCommit` 加 `MessageWriter<TakenOffGround>`）。每一件都發，不只容器：message 只寫發生了什麼，是不是 holder、有沒有人在搜，由讀的人判。
- 登記：`A::AuthorityEntry(setup).Message<TakenOffGround>`，接在 `WeaponTaken` 之後（`PvpWorld.cpp`），既有的 authority 編號不變。
- `SearchItems` 多一個 `MessageReader<TakenOffGround>`。Kernel 的 message 是直接 append、reader 以 cursor 讀（`Params.hpp:491-548`），同一步 PostUpdate 寫的，Last 讀得到。holder 在裡面 → 停掉對它的搜尋、忘掉其下翻出的件。
- 參考：Bevy 的 `Messages<M>`／`MessageWriter`／`MessageReader`（`crates/bevy_ecs/src/message/` 的 `messages.rs`、`message_writer.rs`、`message_reader.rs`、`message_cursor.rs`）也是「寫者 append、讀者各自 cursor」；做法相同，沒有偏離。

`stale` 輪詢的判斷（主會話轉的問題：有了 message，「被撿走」這一半還要不要輪詢）：
- `stale` 原本是兩半：`!Searchable(entry.holder)`（holder 不在地上或不是容器）與 `RootOf(item) != holder`（件的最外層 holder 變了）。
- 「被撿走」是一次性的事件。撿起又丟回之後，步尾的狀態看不出它發生過：容器在地上、根沒變、仍可搜。所以**輪詢在原理上就判不出**，不只是笨。這一半交給 message，`!Searchable(entry.holder)` 拿掉。
- 拿掉後的覆蓋：
  - 撿起後拿在手上：message 判得出；件的根變成撿的人，`RootOf` 那一半也判得出。
  - 撿起又丟回：只有 message 判得出。
  - holder 被 despawn：裡面的件也一起 despawn（`DespawnHeld` 由深到淺；Commit 只 despawn 併掉的疊），`RootOf(件)` 回件自己，不等於 holder。
  - 地上的容器只有 `MoveItems` 會讓它離開地面：`Remove<OnGround>` 只在 `MoveItems.cpp` 的 Commit。
- `RootOf(item) != holder` 留著：「翻出的件現在還在不在那個 holder 底下」是一個狀態，任何寫者（另一個玩家把它搬走、併掉）都會改它，而現在看就是真的。這和「活著、在範圍內、容器還可搜」（`stays`）一樣是持續狀態，照舊每步檢查。
- 「件被搬出 holder」也可以做成事件，但寫者不只一處，要每個寫者都發，漏一個就錯；而狀態本身就能讀出來。所以不換。

順帶確認：
- `Search.hpp` 開頭寫「`MoveItems` 對被撿起的容器停掉所有搜尋並讓大家忘掉」，`Search.cpp` 也寫「MoveItems forgot it already」。這兩句是 `8651345d7`（I4-search 的審查修正）寫下的，`MoveItems` 從來沒做這件事，忘掉一直是 `SearchItems` 的輪詢在做。兩處註解照現在的分工改寫。
- Commit 的分支沒改：撿起又丟回時是「地上→地上」，仍會拿掉地上衍生元件，下一步的 `PoseGroundItems`（FixedUpdate/First）補回。這和一般的丟下（ItemIn→OnGround，也等下一步補）一樣，從外部看不出差別，改了也沒有突變殺得掉，所以不加分支。宣告第 4.6 節（Q1＝B 的說明）寫「只發一筆 `Insert OnGround`」不準確；修訂 4 第 6 點照實寫。

改判定：`[pvp-i4s-drop-taken]` 照宣告第 7.2 節修訂 4 的五點。測試改名為「a pack picked up and dropped in the same step lies on the ground; every search of it stops」。

**驗證（B′ 之後）**：
- 建置 OK。`world: search:*`、`item plans`、`item step`、`item requests`、`pickups` 共 61 案 pass。
- 核心 PvP（`core_b6m.txt`、`core_b6m_report.txt`）：plain 和 B0 相同。`--report` 多三行 `report {match,client,local} dataset type 23 message TakenOffGround capacity=1024`，既有的 0～22 號不變。這是 B′ 登記新 message 的直接結果，記在宣告第 7.1 節，**交使用者在合併前核准頁確認**。
- 全量 ctest（`-j4 --timeout 600`）367/367 pass（`b6m_ctest.log`）。這次跑在補「原地丟回」測試之前；補之後只跑 `world: search:*` 11/11 pass，全量交 L1。
- 相關突變（D184）：82 條，**82/82 killed**（`b6m_mutations.log` 69 條、`b6m_mutations_rest.log` 14 條）。範圍：`find` 在本批改過的檔（`PvpWorld.cpp`、`Components.hpp` 只加行，不算），加上殺它的測試在本批被改過的。
  - 中途主會話要求暫停本機（使用者要用機器）：以 SIGINT 停執行器，finally 還原了當時的突變檔（`ItemTree.cpp`），確認工作樹只剩 B6 的改動。恢復後只跑剩下的 13 條，加上下面那條重跑。限 `CMAKE_BUILD_PARALLEL_LEVEL=4`。
  - 第一輪 `pvp-i4s-taken-not-stopped`（`stays` 不看 `takenOff`）**存活**。原因：撿起又丟到**別處**時，Commit 拿掉地上衍生元件，這一步 `WithinReach` 找不到 Collider，回 false，搜尋本來就停。這是附帶效果，不是「被撿起」這個規則在起作用。`takenOff` 只有在丟回的 `OnGround` 和原本**完全相同**時才是唯一的判據（Commit 比對相等，什麼都不動，Collider 還在）。
  - 補測試「a pack picked up and dropped back where it lay in the same step: every search of it stops」：撿的人站在背包正後方丟下距離處、yaw 0（和 `Lay` 相同），丟下落在原處；`REQUIRE` 丟下後的 `OnGround` 與原本相等，確定走的是這條路。重跑後 killed。兩個同一步撿起又丟下的測試共用 `TakeAndDropInOneStep`。
- L1（`8e1e9271e`，run 49780089052，手動 dispatch）：
  - windows-x64 通過。
  - linux-x64 的測試全部通過（331、12、30、283），但警告基準擋下一條新的 GCC 14 `-Wstringop-overflow`：`ItemTree::Take` 的 `gone.insert(gone.end(), inside.begin(), inside.end())`（`ItemTree.cpp:141`，`std::copy` 的 `memmove`「寫進大小 0 的區域」）。
  - `Take` 本身 B6 沒改。B6 把 `At` 移到 cpp 並加 assert，這個 TU 的 inline 變了，警告才浮出來。對同一個 vector 邊走邊 range insert，前面先 `ChildrenOf` 取的參照指向 `children_`、不是 `gone`，沒有別名問題；判為 GCC 的誤報。
  - 改成逐個 `push_back`（語意相同）。沒有突變落在這一行，Linux 完整重跑（`8e1e9271e`）的結果不受影響。本機沒有 GCC 14，無法重現，交下一次 L1 確認。
  - macos-arm64 沒分配到 runner（沒有 step、沒有 runner 名），排隊 15 分鐘後 cancelled。
- L1（`e8bb085a2`，run 49793212487，手動 dispatch）：linux-x64、windows-x64、macos-arm64 全部 success，警告基準通過。
- Linux 完整重跑 `item-exec-b6`（head `8e1e9271e`、base `42be5a1eb`，changed-files 500 條）：
  - 開跑前照主會話的兩條確認：kernel-follow-target 的 seed 用 `docker wait` 等到結束；之後主機上 gyo- 容器合計 10 CPU，加上本卡 4 CPU 為 14 ≤ 16。seed 4 CPU／8 GiB、2 段各 2 CPU／4 GiB。
  - 結果 **VALID**：499 killed、0 survived、1 `wrong_failure`（`fc-pickup-info-without-action`）。每條約 109 秒。
  - 那 1 條照宣告第 97 行分類為 `base`：突變的 `GroundView.cpp` 第 49～52 行本卡沒改（只改第 84 行），#483 已在 gyo2 的 base 單獨跑確認同樣是 `wrong_failure`。沒再跑 classify。Linux 上為什麼對不上，仍未確認。
  - `e8bb085a2` 是重跑之後的 commit，只改 `ItemTree::Take` 的迴圈，沒有突變落在那裡。
  - 證據：主 checkout `build/evidence/item-exec-b6/`（`summary.txt`、`seg*/out/`）。

**合併 gyo2（2026-12-17）**：
- 填完核准頁後查 `git merge-tree origin/gyo2 HEAD`，不乾淨：gyo2 合了 #504（翻找屍體），和本卡在 `Search.cpp`、`Search.hpp`、`MoveItems.cpp`、`mutations.json` 衝突。照「merge，不 rebase」把 `origin/gyo2`（`24a2dc793`）合進本分支。
- 解法（以本卡的 `ItemStep` 為主，把 #504 的機能接上）：
  - `ItemStep` 加第五個來源 `Corpses`（讀 `Corpse`）。屍體的樹和玩家的樹一樣是「沒有人持有的根」，放進同一張表 `rooted_`（原 `players_`）；`SearchedTree` 遇到屍體讀 `ItemTree::OfCorpse`，否則照舊讀地上的容器。`MoveItems` 的 `ItemReads` 改讀 #504 的 `SearchHolders`（地上物＋屍體）。
  - #504 的 `Interact`（`InteractKindOf`：屍體可搜、搜尋中的屍體按 E 什麼都不做）改經 `ItemStep`：`lying` 用 `OnGroundNow`，「可搜」用 `SearchedTree(target) != nullptr`（照這一步留下的狀態）。#504 的 `step.changes.taken.contains(target)` 由 `OnGroundNow` 取代。
  - `SearchItems`：`stale` 照 B′ 的判法（`takenOff` 或 `RootOf` 變了），不加回 `!Searchable`。屍體目前不會被移除（`LeaveAsDead` 只 despawn 玩家），所以不需要它。`stays` 改讀 `SearchHolders`。
  - `mutations.json` 的三處衝突取本卡的版本（`find` 指向 `ItemStep`／B′ 的寫法）。
  - #504 新測試用的 `ItemRequestLedger` 改成 B5 拆出的 `ItemInbox`（`SearchTests.cpp` 兩處）；`ItemStepTests` 的 `WorldStep` 多一個 `K::World`。
  - 補突變 `pvp-step-corpse-not-searched`：`SearchedTree` 的屍體分支（`Get<Corpse>(holder)` → `Get<Corpse>(0)`）。
- 驗證：
  - 1150 條突變的 `find` 在合併後都剛好出現一次（腳本檢查）。
  - 建置 -j4 OK；全量 ctest（`-j4 --timeout 600`）**373/373 pass**（`merge504_ctest.log`）。
  - 核心 PvP 改前換成 gyo2 tip `24a2dc793`（evidence 下另開 detached 工作樹 `trees/gyo2-24a2dc793`，`test` preset，只建 core_script）：一般輸出逐位元組相同；`--report` 的差別正好是已核准的三行 `TakenOffGround`（`core_gyo2_24a2dc793*.txt`、`core_merge504*.txt`）。
  - 相關突變：`find` 落在合併後相對本分支改動的行上的 4 條，加上新補的 1 條，**5/5 killed**（`merge504_mutations.log`）。完整重跑不再做：12-17 gyo2 已把 PR 單位的完整重跑移到 gyo2 的定期健檢（`baf39ec2e`）；`item-exec-b6` 的結果（合併前 head `8e1e9271e`）照舊記在核准頁。
  - L1（`4af540acc`，run 49898104750，手動 dispatch）：linux-x64、windows-x64、macos-arm64 全部 success。

