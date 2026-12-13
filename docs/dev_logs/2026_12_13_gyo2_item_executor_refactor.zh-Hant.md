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
