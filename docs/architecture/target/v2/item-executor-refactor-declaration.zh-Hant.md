<!-- batch: old-architecture-target-v2 -->
# 物品套用 executor 重構——事前宣告（`v8-arch-gyo2-item-executor-refactor`）

任務卡 2026-12-13（主會話開；上層與回報對象 `local_cb825af5`）。來源：#483（物品漏斗純函式化）合併前核准頁第 5 節「記下、不改」，使用者 2026-12-12 決定開這張卡（HANDOFF `v8-arch-gyo2-1212-483-merge-approval-3-5`，原話「3 件都確認，開重構待開卡，第 4 節補前提」）；觸發條件「#506 合併後，且 #483 已合併」2026-12-13 都已成立（`v8-arch-gyo2-1213-merge-498-483-509`、`v8-arch-gyo2-1213-merge-506`）。待開卡那一列在 [feature-lines.zh-Hant.md](feature-lines.zh-Hant.md) 背包線。

本份只寫範圍、改法、怎麼證明行為不變、先後、分批與停止條件。作者 Opus 5.5／high。讀的現況：gyo2 `5794f272c`（含 #483、#498、#506）。路徑沒寫根目錄的，以 `games/object_fps_pvp/` 起算。

**狀態：動工前已核准（2026-12-13，修訂 0 `9dce2c1b9` 全部；Q1＝A，第 10.1 節）。2026-12-16 Q1 改為 B′（修訂 4，第 10.1 節）。**

修訂 0（2026-12-13）：初稿。

修訂 1（2026-12-13）：記下動工前核准與 Q1＝A（HANDOFF `v8-arch-gyo2-1213-approve-512-q1a`）。只加狀態行與第 10.1 節的決定紀錄，內文不改。

修訂 2（2026-12-14，B4 設計審查 1 之後）：實作和核准的寫法不同的四處，記在第 4.1 節末與第 4.3 節末的「修訂 2」；內文不改。合併前核准頁會再列一次。

修訂 3（2026-12-16，B5 設計審查 2 之後）：第 4.5 節的實作和寫法不同的三處、第 4.3 節盤點的結論，記在兩節末的「修訂 3」；內文不改。合併前核准頁會再列一次。

修訂 4（2026-12-16，B6 純淨 Code Review 第 1 點之後）：使用者選 B′，推翻 12-11 的 Q4＝A 與 12-13 的 Q1＝A。「同一步才從地上撿起的件不能丟」這條規則拿掉，`TakenThisStep` 拿掉（wire 回到 B4 的形）；改由 `MoveItems` 對「步首在地上、這一步被接進樹的件」各發一則遊戲層 message `TakenOffGround`，`SearchItems` 讀它，停掉對該 holder 的搜尋、忘掉其下翻出的件。範圍擴到 `Search.cpp`（與 `Search.hpp`、`Components.hpp` 的 message 型別、`PvpWorld.cpp` 的登記）。記在第 0、3、4.6、7.1、7.2、10.1、10.4 節的「修訂 4」；舊的內文不改。合併前核准頁會再列一次。

---

## 0. 結論先講

例：玩家 A 在同一步按 E 撿起地上一疊 60 發的釘子。口袋裡已經有一疊 30 發（上限 50），所以 20 發併進口袋那疊，剩下 40 發整疊放進背包的空格。現在這一步裡，「口袋那疊現在幾發」同時存在三個地方：A 的樹（`HeldEntry::count`）、`StepChanges::counts`、ECS 的 `Stack`，步尾再由 `counts` 寫回 `Stack`。撿起又不走 `PlanMove` 那套「計畫 → 套用」：`PickUp` 自己讀 `PickupPlan` 的哨兵欄位（`slot == 0` 表示整件沒放進去），自己改樹、自己發指令。改完之後：

1. **一個 executor（Unit of Work）**：`MoveItems` 這一步碰到的每一棵樹（玩家的、正在搜的地上容器的、被撿起的地上物品的）都收在一個 `ItemStep` 裡，**步內的樹是位置與數量的唯一來源**。撿起與搬／拆／丟都產生同一種計畫，`ItemStep` 只把計畫套到樹上；步尾 `ItemStep::Commit` 拿樹和步首的樣子比對，一次發出所有指令（`ItemIn`、`OnGround`、地上衍生元件、`Stack`、刪除）。`StepChanges` 拿掉。（#4）
2. **計畫只有一種語彙**：`PlanPickup` 也回 `MovePlan` 用的效果（併疊＝`MoveCount`、整件放進去＝`PlaceItem`），不再有哨兵欄位；`CarriedPlacer` 照同一份效果改存檔清單，不再自己有一份合併迴圈。（#2）
3. **#5（同一步撿起又丟下回 `OutOfReach`）**：先確認現況（第 2 節）。#498 之後 Kernel 已照淨結果套用，「同時在手上和地上」不會再發生；但使用者 2026-12-11 決定這條規則留著當遊戲規則（`v8-arch-gyo2-1211-kernel-sync-net-result` Q4＝A）。所以要定的只剩「對玩家說什麼理由」→ **Q1**（推薦 A：規則留著，回一個新的、照實的理由）。
4. **小項**：規則層不另收 `rules`、未知定義只在一處判（#7）；`ItemOp`／`ItemRefusal` 搬到不帶 net 的 header（#9）；沒有玩家的請求不再走 actor 0（#10）；`BuildItemRequests` 拆成兩個入口（#13）；`SwitchWeapons` 的「拿出武器」只寫一次（#14）；`ItemTree` 加索引、ECS 上的兩個走訪收進 `ItemTree.hpp`（#15）。
5. **#483 宣告第 10.4 節的兩件**：帳本拆成三個 Resource；`MoveItems` 的參數用 #506 的具名 struct 打包成三組（讀樹、寫效果、請求），16 個 → 7 個。
   - **修訂 4（B′）**：Q1 改為 B′。規則拿掉、`TakenThisStep` 拿掉；「別人在容器裡翻出的件，在容器被撿走時要忘掉」改由事件 message `TakenOffGround`（`MoveItems` 寫、`SearchItems` 讀）保住，不再靠擋住丟下。使用者的理由：何時發生不確定的事，用輪詢是笨的方案，Engine 有事件支援（第 10.1 節）。
6. **行為不變的證據**：核心 PvP 一般輸出與 `--report` 都和改前逐位元組相同（`--report` 有差就停）；既有判定不改，**唯一預告要改的是 Q1 的那一個**（`[pvp-i4s-drop-taken]`，第 7.2 節，附五點）。估時 19 h（第 9 節，28.5 h 停）；模型／檔位全部 Opus（純淨 Code Review 也是 Opus，因為 Fable 停用）。

---

## 1. 現況與逐項對照（gyo2 `5794f272c`）

十一項都還成立。

| # | 指出 | 現在在哪裡 | 還成立嗎 |
| --- | --- | --- | --- |
| 2 | 撿起不走 plan→apply：`PickupPlan` 用哨兵欄位，`MovePlan` 用 variant，`CarriedPlacer` 另有一份合併迴圈 | `PickupPlan{refused, merges, slot, left, into}`：`slot == 0`＝整件沒放進去（`include/object_fps_pvp/world/ItemPlans.hpp:56-62`）。`MovePlan` 是 `MoveEffect` variant（同檔 85-121）。套用：`PickUp` 自己讀 `merges`／`slot` 改樹、發指令（`src/world/MoveItems.cpp:230-260`）；`Carry` 走 `ApplyToTree`（同檔 147-194）；`CarriedPlacer::Place` 自己再讀一次 `merges`／`slot` 改存檔清單（`src/client/CarriedPlacer.cpp:64-78`） | 成立 |
| 4 | 步內的數量有三份 | 樹的 `HeldEntry::count`（`ItemTree.hpp:31`）、`StepChanges::counts`（`MoveItems.cpp:70-81`）、ECS 的 `Stack`。`PickUp` 讀數量要先查 `counts` 再查 `Stack`（219-223）；`Carry` 改完樹再把樹上的數抄進 `counts`（177-190）；步尾由 `counts` 寫 `Stack`（320-326）。另外 `taken`／`removed`／`made` 三個集合記「樹以外」的狀態（地上的件被撿走、被併光、這步拆出來的） | 成立 |
| 5 | 同一步撿起又丟下回 `OutOfReach`，理由不實 | `MoveItems.cpp:139-143`；註解寫的理由是「同步點先套全部 Remove 再套全部 Insert」。#498（2026-12-13 合併）之後這個理由已經不成立；規則本身由使用者 Q4＝A 留下（第 2 節） | 成立（註解的理由已過時） |
| 7 | 規則層另收 `rules`；未知定義的防衛只在樹裡 | `CheckPlace`、`PlanPickup`、`PlanMove` 都收 `const GameRules&`（`ItemPlans.hpp:38、63、126`），但 `ItemTree` 本身已持有 `rules_`（`ItemTree.hpp:106`）。未知定義：`ItemTree::SlotsOf`、`Places` 判 `definition >= rules_->items.size()`（`src/world/ItemTree.cpp:22、64`），`CheckPlace`（`src/world/ItemPlans.cpp:16`）、`PlanPickup`（28）、`RoundStacks`（`src/world/Wielding.hpp:91`）各自直接索引或各自判 | 成立 |
| 9 | `ItemPlans.hpp` 經 `ItemRequests.hpp` 帶進 net／orchestration | `ItemPlans.hpp:7` include `ItemRequests.hpp`，後者 include `engine/net/Codec.hpp`、`engine/orchestration/Orchestration.hpp`（18-20）。純規則只需要 `ItemOp`、`ItemRefusal` 兩個型別；Client 的 `CarriedPlacer.hpp`、`Merchants.hpp`、`Stash.cpp`、`GroundView.cpp` 都經它帶進 net | 成立 |
| 10 | 沒有玩家的請求走 actor 0，並替 entity 0 建空樹 | `MoveItems.cpp:288`（`work[found == owned.end() ? 0 : ...]`）、295（每個 actor 都 `ItemTree::OfPlayer`，actor 0 也建）、303-304（`!players.Contains(actor)` 才回 `NoPlayer`） | 成立 |
| 13 | `BuildItemRequests` 用可為 null 的指標區分 Sim 與 Solo | `src/client/ItemRequestsSent.cpp:93-113`（`exchange != nullptr` 兩處）；呼叫端 `src/client/ClientWorld.cpp:3421`（Sim）、`3462`（Solo，傳 `nullptr`） | 成立 |
| 14 | `SwitchWeapons` 退回預設武器的分支重複了「拿出武器」 | `src/world/PvpWorld.cpp:616-618`（換到目標格：`slot = target`、`readyTick = now + draw`）與 `623-628`（兩端都沒武器：另取預設武器、`slot`／`target`／`since`／`readyTick` 各寫一次） | 成立 |
| 15 | `ItemTree` 平面 vector，`HeightOf` 約 O(n²)；`SlotItem`、`rootOf` 自己走樹 | `ItemTree.cpp:42-48`（每層掃全部 entries 再遞迴）；`Find`、`In` 也是線性掃（12-34）。`SlotItem`（`Wielding.hpp:29-38`，走 `HeldItems`）與 `rootOf`（`src/world/Search.cpp:132-139`，沿 `ItemIn` 往上）是 `ItemTree.hpp` 以外僅有的兩個走 ECS 持有關係的地方 | 成立 |
| 10.4-a | 帳本拆成三個 Resource | 一個 Resource `ItemRequestLedger{record, inbox, outbox}`（`include/object_fps_pvp/world/ItemRequests.hpp:151-156`）；`AskItemRequests`、`AskLocalItemRequests`、`SendItemResults` 都宣告寫整個帳本（`src/world/ItemRequests.cpp:55、63、69`） | 成立 |
| 10.4-b | `MoveItems` 簽名整理 | 16 個參數（`MoveItems.cpp:271-275`），剛好在 Kernel 的上限；#506 已提供 `ParamTuple`、具名 struct、`ParamSet`（`engine/ecs/kernel/include/engine/kernel/ParamPacks.hpp:13-28`） | 成立 |

**不做**（照 #483 核准頁第 5 節的決定）：#8 不加 Assert（AGENTS §3）；`HeldPlace::depth`／`kind` 的 nit 只記錄（`[i4m-places]` 在讀，拿掉要改判定）。

---

## 2. #5 的現況確認

本機（macOS x86_64，`test` preset，gyo2 `5794f272c`）用既有測試「a pack picked up is not dropped in the same step」（`tests/object_fps_pvp/world/SearchTests.cpp:177-218`）確認：先照原樣跑一次（通過），再暫時拿掉 `MoveItems.cpp:139-143` 的擋法、在測試裡暫時印出狀態再跑一次。兩處暫時的改動都沒有提交，跑完 `git checkout` 還原。

| 看的東西 | 有擋法（現況） | 拿掉擋法（#498 之後） |
| --- | --- | --- |
| 請求的結果 | `OutOfReach` | 成功（沒有拒絕原因） |
| 背包在哪裡 | 在撿的人手上（有 `ItemIn`、沒有 `OnGround`） | 只在地上：沒有 `ItemIn`、有 `OnGround`、不在撿的人的 `HeldItems` 裡；兩步後 `Transform` 已由 `PoseGroundItems` 補回 |
| 兩個人的搜尋 | 都停 | 都停（為什麼停沒有細查；推測是那一步的地上衍生元件被拿掉，`SearchItems` 判不在範圍） |
| 另一個人翻出的件 | 忘掉（`[pvp-i4s-keep-root]`） | **沒有忘掉**：容器回到地上、根沒變，`SearchItems` 的過期判斷（`Search.cpp:140-142`）不會觸發 |

結論：
1. #498 之後，Kernel 層的問題（同時在手上和地上）**已經不存在**。`MoveItems.cpp:139-140` 註解寫的理由已經過時。
2. 擋法現在只剩一個作用：讓「別人在容器裡翻出的件，在容器被撿走時要忘掉」這條 I4-search 的規則在「撿起又丟回」時仍然成立。這正是研究頁 Q-C3 (b) 第 (2) 點講的 `Revealed` 問題，實測對得上。
3. 所以使用者的 Q4＝A（留著當遊戲規則）有實際的作用，#5 要定的只剩「對玩家說什麼理由」→ Q1。

---

## 3. 範圍

### 3.1 做

第 1 節十一項的改法（第 4 節）；對應的測試、突變、dev_log；`games/object_fps_pvp/docs/mutations.json` 因移檔與改寫而改的 `file`／`find`。

### 3.2 不碰

- 漏斗的規則本身：拒絕原因與順序（Q1 加的那一個除外）、撿起的放法（Q1 B 的格序）、丟下的位置、`ItemRequest`／`ItemRequestResult` 的 wire 格式（Q1 A 只加一個值，第 10.1 節）。
- `ActiveItem` 的寫者（#483 的 `SwitchWeapons` 單獨寫、Q2 的初值）；`WeaponTaken` 的形狀。
- I4-death 的 `LeaveCorpses` 一路（整棵樹交給屍體，不經 `MoveItems`）；`ItemMoveSet` 的成員與順序。
- 存檔與 wire 的 `CarriedItem` 清單的走訪與深度檢查（#483 第 3.2 節同一條，仍不在範圍）。`CarriedPlacer` 只換「怎麼讀計畫」。
- Engine：全部在遊戲層。

**修訂 4（B′）**：第 3.1 節加上 `src/world/Search.cpp`（`SearchItems` 讀 `TakenOffGround`、`stale` 的判斷）、`include/object_fps_pvp/world/Search.hpp`（註解）、`Components.hpp`（`TakenOffGround` 型別）、`PvpWorld.cpp`（登記，接在 `WeaponTaken` 之後，既有的 authority 編號不變）。第 3.2 節「拒絕原因與順序（Q1 加的那一個除外）」改為：拒絕原因與順序**完全不變**（wire 回到 B4 的形）；「規則本身」裡只拿掉「同一步撿起的件不能丟」這一條。仍然不動 Engine 與 Kernel：用 Kernel 既有的 `MessageWriter`／`MessageReader`。

### 3.3 〈後續小事〉裡和本卡有關的列

| 列 | 判斷 |
| --- | --- |
| 防作弊：同一步換同型槍跳過拔槍時間（#483 B4 帶進） | **不做**。觸發是「開防作弊的卡時」，使用者 2026-12-12 不修（`-1212-483-swap-same-step-known`）。本卡動 `SwitchWeapons` 只到 #14 的「拿出武器」一處，規則 (a) 不動 |
| I4-search 測試的結構（`Session` 參數過多、`SearchBudget` 的情境分支） | **不做**。觸發是「下一次動 `WorldTestSupport.hpp` 的 `Session` 或 `SearchBudget.cpp`」；本卡只改測試的入列寫法（帳本拆三），不動 `Session`。若實作時非動不可，停下回報 |
| `fc-pickup-info-without-action` 在 Linux 是 wrong_failure | **不做**（焦點卡的突變，不是本卡的範圍）。本卡完整重跑時照樣會出現，分類照 #483 的處理（`base`） |

---

## 4. 改法

### 4.1 `ItemStep`：一步的 Unit of Work（#4、#10）

**參考的形**：Bevy 的延後寫入有兩層：`Commands` 把每一筆寫入排進 `CommandQueue`，同步點 `CommandQueue::apply` 照順序套（`bevy_ecs/src/world/command_queue.rs:42`、`181`）；System 自己的暫存則用 `Deferred<T: SystemBuffer>`，`SystemBuffer::apply` 在同步點一次套完（`bevy_ecs/src/system/system_param.rs:1268-1275`、`1400`）。flecs 的物品範例 `transfer_items` 也是在 stage 裡改、最後 `stage.merge()` 一次套（`flecs/examples/cpp/game_mechanics/inventory_system/src/main.cpp:158-171`），而且數量只存在物品自己的 `Amount` 上（同檔 133-155）。本卡照同一個想法，但 `ItemStep` 的生命只在 `MoveItems` 一次呼叫之內：它是 System 裡的區域物件，不是 Kernel 的參數，不需要 Engine 機制（只有這一處需要，和 #483 的 `StepQueue` 同一個判斷）。

```cpp
// The items one step of MoveItems moves: every tree it reaches, as the step has left them -- the one source of where an
// item is and how many it counts until Commit.
class ItemStep final {
public:
    ItemStep(const GameRules& rules, ItemReads& reads);      // ItemReads: the read side (第 4.5 節)
    ItemTree& PlayerTree(K::EntityId player);                 // made on first use
    ItemTree* SearchedTree(K::EntityId holder);               // none: no longer searchable, or taken in this step
    std::optional<GroundItem> OnGroundNow(K::EntityId item);  // an item on the ground as the step left it (none: not there)
    // A plan's effects on the trees (the trees only: no command). Returns what joined the tree it went into.
    std::vector<K::EntityId> Apply(const MovePlan& plan, ...);
    // Every item the step touched, compared with how the step found it: ItemIn, OnGround (and what a ground item derives),
    // Stack and despawns, each once.
    Base::Result<void, K::KernelError> Commit(ItemWrites& writes);  // ItemWrites: the write side (第 4.5 節)
};
```

- **步首的樣子**：每一件第一次被讀進某棵樹（或第一次以地上物品被讀到）時，`ItemStep` 記下它當時的位置（`ItemIn{holder, slot}` 或 `OnGround`）與數量。
- **地上的件也是樹**：被撿起的地上物品（含容器和裡面的東西）讀成一棵以它自己為根的樹（`ItemTree::OfGround`，根深度 1）；根自己的數量與 `OnGround` 也記在這棵樹上。撿起＝把這棵樹接進玩家的樹；丟下＝把子樹拿出來，成為一棵新的地上樹（帶 `DropPlace` 算出的 `OnGround`）。`StepChanges::taken`／`removed`／`made` 由此不需要：「被撿走」＝不再是地上樹的根，「被併光」＝數量 0 離開樹，「這步拆出來的」＝步首沒有樣子。
- **Commit 只看「步首 vs 步尾」**：位置變了 → `Insert ItemIn`／`Remove ItemIn`＋`Insert OnGround`／`Remove OnGround`＋`TakeGroundDerived`；數量變了 → 寫 `Stack`（這步拆出來的 → `Insert Stack`）；離開所有樹也不在地上 → `Despawn`。每一件最多一組指令，指令的種類和現在相同（`MoveCommands`、`GroundDerived` 的集合不變）。
- **例外（寫明）**：拆出新疊（`SplitNew`）需要新的 entity id 才能放進樹，`Spawn` 仍在 `Apply` 時呼叫（和現在同一個時間點、同一個 bundle `Item, ItemIn`），id 的順序因此不變；`Stack` 在 Commit 補上（和現在相同）。
- **位置與數量以外的效果**留在 `Apply` 當下、照現在的條件：換彈停掉（從自己的樹搬走或丟下）、`WeaponTaken`（撿起武器）、`PickupRecord`（撿到東西）、`Revealed`（放進正在搜的容器）、`Searching`（E 開始搜）。理由：這些是「這一筆請求做了什麼」，不是「這件東西最後在哪」；改成比對會讓「同一步搬走又搬回」的換彈停不下來，是行為差別。
- **#10**：分派工作時，user 沒有玩家的請求不進 `work`。它們在分派的迴圈裡直接處理：先查紀錄（有 → 回記下的結果，#483 核准頁第 3 節第 4 列的順序），沒有 → 回 `NoPlayer`、不記進紀錄。不再有 actor 0、不再替 entity 0 建樹。
  - 回覆的順序：現在 actor 0 的工作排在 `std::map` 最前面，`NoPlayer` 的回覆先進 `outbox`；改後在分派時就進 `outbox`，仍然在所有有玩家的回覆之前。同一個 peer 的回覆順序不變。
- 審查者在 #483 宣告第 10.4 節末提過「再判要不要把請求的生命週期拆成獨立的 System」。**本卡不拆**（第 10.2 節第 4 點）：同一批重複的編號要看到稍早記下的結果，查紀錄必須和執行交錯；拆成兩個 System 要多一輪，換來的只是排程上的分開。

- **修訂 2（實作的形，B4）**：
  1. `ItemStep` 做成讀取來源的 class template（`ItemStep<Held, Items, Stacks, Ground>`，和 `ItemTree::Of` 同一種讀法：System 的 Query 或 World），放在 `include/object_fps_pvp/world/ItemStep.hpp`。`Changes()` 只回「步首 vs 步尾」的比對結果（每件一筆）；把它寫成指令的 `Commit` 在 `MoveItems.cpp`，寫位置與數量的指令仍只有這一處。理由：比對（純）和寫 Kernel 指令分開，不經 System 就能直接測比對（`ItemStepTests.cpp`）；對應 Bevy `SystemBuffer` 的資料／apply 二分（`bevy_ecs/src/system/system_param.rs:1268-1277`）。`ItemReads`／`ItemWrites` 的打包仍在 B5。
  2. `Apply` 吃一個 `MoveEffect`（撿起的計畫有多個效果、請求的計畫一個，都逐個給它），新疊的 id 與丟下的落點經 `WorldSays` 給。效果指名的那一件由 `ItemStep` 從它現在所在的地方拿（某棵樹或地上），`into` 由呼叫者給（持有效果的 holder 的那棵樹）。
  3. 地上的件是 `LyingItem{item, count, on, inside}`：根的數量與 `OnGround` 放在樹外（根不是自己 `inside` 的 entry），每件仍只存一處。
  4. （B3）`PlanPickup` 多一個 `id` 參數，效果用它指名撿的那一件。

### 4.2 計畫一種語彙（#2）

- **`PlanPickup` 回 `PickupPlan{std::optional<PickupRefusal> refused; std::vector<MoveEffect> effects; std::uint32_t left;}`**：併進已有的疊各是一個 `MoveCount{from = 地上的件, onto, count}`（照格序），整件放進空格是一個 `PlaceItem{item, holder, slot}`，排在最後。`slot`／`into`／`merges` 三個欄位與「`slot == 0` 表示沒放進去」的哨兵拿掉。
- **`MovePlan` 用同一個 `MoveEffect`**（現在的 variant 不變）；`ItemStep::Apply` 吃的是效果的序列，撿起與搬／拆／丟同一條路。`ApplyToTree` 併進 `ItemStep::Apply`（Client 的預覽要用時，I4-ui 再看要不要把純樹的那一半公開，第 10.3 節）。
- **`CarriedPlacer::Place`** 改成 `std::visit(EachEffect{...})` 走同一份效果：`MoveCount` → 那一疊加數，`PlaceItem` → 清單加一件。合併迴圈（`CarriedPlacer.cpp:64-70`）拿掉。它仍改自己的 `CarriedItem` 清單（存檔格式，第 3.2 節），不經 `ItemStep`。
- 測試的寫法：`PickupTests.cpp` 讀 `plan.merges`／`plan.slot`／`plan.into` 的地方改讀效果（測試支援加一個小函式把效果攤成「併了哪些、放到哪裡」），判定的值不變。

### 4.3 樹的索引與讀法集中（#15）

**參考**：Bevy 的 `Children` 是父實體上的子清單（關係的反向索引），走子樹不必掃全部實體（`bevy_ecs/src/hierarchy.rs:152` 的 `Children`；走訪在 `relationship/relationship_query.rs:101` `iter_descendants`）。

- `ItemTree` 加兩個索引：id → entries 的位置、holder → 它的子件（照格排序）。`Find`、`In`、`HeightOf`、`Places`、`Take` 都改用索引；`HeightOf` 一次走子樹，O(子樹大小)。`Add`／`Take`／`Graft` 維護索引。entries 的順序（前序）不變，`InPlaceOrder` 的結果不變。
- **ECS 上的走訪也只在 `ItemTree.hpp`**：`SlotItem`（`Wielding.hpp`）與 `rootOf`（`Search.cpp`）不建整棵樹（每步每個玩家都要讀手上那件，建樹太貴），改成 `ItemTree.hpp` 的兩個靜態讀法 `ItemTree::InSlot(held, items, holder, slot)`、`ItemTree::RootOf(items, item)`，和 `Of` 放在一起。`Wielding.hpp` 與 `Search.cpp` 呼叫它們。「持有關係怎麼讀」只剩一個檔。

- **修訂 2（盤點的更正，B4 設計審查 1）**：`ItemTree.hpp` 以外在 ECS 上走持有關係的，除了 `SlotItem`、`rootOf` 還有：`PvpWorld.cpp` 的 `DespawnHeld`（遞迴）與玩家全部件的廣度走訪、只讀一層的 `PvpWorld.cpp` 兩處與 `Corpses.cpp` 一處，以及第 3.2 節排除的 `Carried.hpp` `CarriedIn`。第 1 節 #15 與上面「只剩一個檔」的說法不成立。要不要收進 `ItemTree.hpp`，B5 的設計審查 2 判。
- **修訂 3（設計審查 2 的結論，B5）**：逐處判過，只收一處：`PvpWorld.cpp` `ShowPlayers` 沿 `ItemIn` 往上找最外層 holder 的迴圈（審查 1 沒列）和 `ItemTree::RootOf` 是同一段知識，改成呼叫它。其餘留著：`DespawnHeld`（連帶刪除，是寫入，且 `Of` 的過濾與深度上限會漏刪）、`ShowPlayers` 的全部後代走訪（隱私要蓋到所有後代，不能套 `Of` 的過濾）、只讀一層的兩處（讀 `HeldItems` 一層就是規則的形狀）、`Corpses.cpp`（寫入，第 3.2 節排除）。`Carried.hpp` `CarriedIn` 和 `ItemTree` 重複最多（過濾、深度上限、照格排序），但第 3.2 節排除，交主會話判要不要記成後續。

### 4.4 小項（#7、#9、#13、#14）

- **#7**：`CheckPlace`、`PlanPickup`、`PlanMove` 拿掉 `rules` 參數，從樹讀（`ItemTree::Rules()`）。「物品的定義」只有一個讀法 `DefinitionOf(rules, item) → const sim::ItemDefinition*`（未知定義回 nullptr），樹、計畫、`RoundStacks` 都用它；未知定義的件：沒有格、放不進任何格、不是彈藥（和現在樹裡的判法相同）。
  - 備註：`PlanMove` 的 `MoveReach` 有兩棵樹，兩棵的 `rules` 是同一份（同一個 World 的 `GameRules`），從 `own` 讀。
- **#9**：`ItemOpKind`、`ItemOp`、`ItemRefusal`、`kItemRefusals` 搬到新的 `world/ItemOps.hpp`（只 include `engine/kernel/Kernel.hpp` 與標準庫）。`ItemRequests.hpp` include 它，訊息、codec、帳本留在原處；`ItemPlans.hpp` 改 include `ItemOps.hpp`。
- **#13**：拆成兩個入口：`BuildItemRequests(setup)`（資源、兩個 System，Solo 與 Sim 都呼叫）與 `HandOverItemRequests(setup, ClientExchange&)`（Sim 才呼叫：Prepare 時接手上一個 Sim World 留下的、`ExchangeOut` 時交出）。參考：Bevy 用 Plugin 組合而不是在一個 Plugin 裡判 null（`bevy_app/src/plugin_group.rs` 的 `PluginGroup`），本卡只是兩個函式，不做 Plugin。兩個 Prepare 的先後：`WorldSetup::Prepare` 照登記順序執行（`engine/orchestration/include/engine/orchestration/Setup.hpp:267-268`「after the earlier units' ones」；`engine/orchestration/src/Product.cpp:500-502` 照順序呼叫），所以 `HandOverItemRequests` 在 `BuildItemRequests` 之後登記，它的 Prepare 讀得到已設定的資源。
- **#14**：「拿出某格的武器」寫成一個函式 `TakeOut(ActiveItem&, slot, const Wielded&, now, step)`（`slot = target = 那格`、`readyTick = now + draw`），換到目標格與退回預設武器兩個分支都呼叫它；退回預設武器另外設 `since = now`（現在的規則 (b)，#483 第 10.2 節第 7 點）。寫入的值和現在逐欄相同。

### 4.5 帳本三個 Resource 與 `MoveItems` 的打包（#483 第 10.4 節）

**參考**：Bevy `#[derive(SystemParam)]` 把一組參數收成具名 struct（`bevy_ecs/src/system/system_param.rs:65-99` 的例子）；GYO 的對應是 #506 的具名 struct（`ParamPacks.hpp:17-19`，`using ParamFields = TypeList<...>`）。

- **帳本**：`ItemRequestLedger` 拆成 `ItemRequestRecord`（已是類別）、`ItemInbox`、`ItemOutbox` 三個 Resource（後兩個各包一個 `StepQueue`，`kInSummary = false`）。各 System 只宣告自己碰的：`AskItemRequests`／`AskLocalItemRequests` 寫 `ItemInbox`；`SendItemResults` 寫 `ItemOutbox`；`MoveItems` 三個都寫。登記名照 `object_fps_pvp.ItemRequestRecord` 等。
- **`MoveItems` 的參數收成三組**（具名 struct；不用 `ParamTuple`，因為欄位要有名字，`ItemStep` 直接拿整組）：
  - `ItemReads`：`ground`、`held`、`items`、`stacks`（讀樹與地上的件）
  - `ItemWrites`：`commands`、`spawn`、`despawn`、`timings`、`weapons`（`ItemStep::Commit` 與當下的效果）
  - `ItemRequestsAt`：`record`、`inbox`、`outbox`、`info`、`tick`（請求的生命週期：查重、記錄、回覆、三道關）
  - 加上 `interacted`、`players`、`walls`、`rules`，共 7 個參數。`stacks` 是寫（`Write<Stack>`），放在 `ItemReads` 是因為建樹要讀它；`ItemStep` 只在 Commit 經它寫。三組之間沒有重疊，不需要 `ParamSet`。
- 交給排程的存取：和現在相同，只多了「三個帳本 Resource 各自的寫」取代「整個帳本的寫」。
- **修訂 3（實作的形，B5）**：
  1. `ItemInbox`／`ItemOutbox` 不是各包一個 `StepQueue` 的新型別，而是 `StepQueue<ItemAsked>`、`StepQueue<ItemRequestResult>` 的別名（`StepQueue` 加 `kInSummary = false`）。Resource 的身分由 payload 型別決定，和 Bevy `Messages<M>` 同一種模式（`bevy_ecs/src/message/messages.rs:93-95`）；包一層只會多出轉發。
  2. `ItemStep` 不拿整組 `ItemReads`，仍收四個讀取來源（修訂 2 第 1 點的 template）。理由：`ItemReads` 是 `MoveItems.cpp` 裡一個 System 的參數形狀，`ItemStep.hpp` 是公開 header，收了依賴方向就反了；`ItemStep` 把四個來源原樣交給 `ItemTree::Of`，`Of` 本來就分開收。
  3. `ItemWrites` 再分成兩個巢狀 pack：`ItemCommit{commands, despawn}`（只有 `Commit` 拿）與 `ItemEffects{spawn, timings, weapons}`（`MoveStep` 只帶這一組）。這樣「只有 `Commit` 發位置與數量的指令」由結構守，不靠慣例（設計審查 2 第 1 點）。參數數仍是 7。

### 4.6 #5（照 Q1）

- **Q1＝A（推薦）**：規則留著（使用者 Q4＝A），但放在計畫裡、照實說：`ItemStep` 知道哪些件是「這一步才從地上接進樹的」（步首在地上），`PlanMove` 的 `MoveReach` 帶這份集合，對它們的 `Drop` 回新的拒絕 **`TakenThisStep`**（加在 `ItemRefusal` 最後，值 12；codec 的位元組照「原因＋1」，`kItemRefusals` 變 13）。拒絕的順序：排在 `NotRevealed` 之後、`NoSuchSlot` 之前（只對 Drop，Drop 不走後面的格檢查）。`MoveItems.cpp:139-143` 的特例拿掉；過時的註解（「同步點先 Remove 後 Insert」）跟著拿掉，新註解寫使用者的理由（I4-search：別人翻出的件在容器被撿走時要忘掉）。
- **Q1＝B**：拿掉這條規則，同一步撿起又丟下照做。`ItemStep` 的 Commit 只比步首步尾，這件從「地上（舊位置）」變「地上（新位置）」只發一筆 `Insert OnGround`，Kernel 的淨結果也不再是問題。但要推翻使用者 Q4＝A，並重新定 `Revealed`：容器的根沒變、又能搜，別人翻出的件不會被忘掉（研究頁 `research/kernel-sync-apply-order-decision.zh-Hant.md` Q-C3 (b) 第 (2) 點）。
- **Q1＝C**：規則與 `OutOfReach` 都不變，只把 `OutOfReach` 的定義（`ItemRequests.hpp:57-58`）改成包含「這一步才從地上撿起的件不能丟」，並把特例移進 `PlanMove`。wire 完全不變。
- **修訂 4（B′，2026-12-16 使用者選定，實作在 B6）**：
  1. 拿掉：`ItemRefusal::TakenThisStep`（`kItemRefusals` 回到 12）、`MoveReach::takenThisStep`、`kNoneTaken`、`PlanMove` 的那一行。`ItemPlans.*` 回到 B4 的形。
  2. `ItemStep` 仍記「步首在地上、這一步被接進樹的件」（`TakenOffGround()`；B5 的 `taken_` 照舊，只改名）。理由：Commit 只比步首步尾，撿起又丟回地上在比對裡看不出來（地上→地上），只有套用當下知道。
  3. `Commit` 發完指令後，對這些件依 id 升冪各發一則 `TakenOffGround{item}`（`ItemCommit` 多一個 `MessageWriter<TakenOffGround>`）。message 寫「發生了什麼」（這件被撿離地面），不寫「誰該怎麼做」：每一件都發，不只容器；是不是 holder、有沒有人在搜，由讀的人判。
  4. `SearchItems`（同一步的 FixedUpdate/Last，Kernel 的 message 以 cursor 讀，同一步 PostUpdate 寫的讀得到）：holder 在 message 裡 → 停掉對它的搜尋、忘掉其下翻出的件。之後丟回地上，從第一件重新搜。
  5. `stale` 輪詢的判斷（使用者要求一起看，判斷寫進 dev_log）：「被撿走」那一半（`!Searchable(entry.holder)`）拿掉，交給 message；「件的最外層 holder 還是不是它」（`RootOf(item) != holder`）留著，因為那是一個現在的狀態（任何寫者把件搬出去都會改它，現在看就是真的），不是只發生一次、事後看不出來的事件。`stays` 的「活著、在範圍內、容器還可搜」也是狀態，照舊每步檢查。
  6. Commit 的分支（地上的件離開地面時拿掉衍生元件）不改：撿起又丟回時，衍生元件在下一步由 `PoseGroundItems` 補回，和一般的丟下一樣，從外部看不出差別。

---

## 5. 別家對照（路徑相對 `~/Code/GitHome`）

| 題 | 參考 | 本卡怎麼用 |
| --- | --- | --- |
| 一步的寫入收在一起、最後一次套 | Bevy `CommandQueue`（`bevy_ecs/src/world/command_queue.rs:42`、`apply` 181）、`SystemBuffer`／`Deferred`（`bevy_ecs/src/system/system_param.rs:1268`、`1400`）；flecs 物品範例在 stage 裡搬、`stage.merge()`（`flecs/examples/cpp/game_mechanics/inventory_system/src/main.cpp:158-171`） | `ItemStep` 是 System 內的區域 UoW，`Commit` 一次發出指令；指令仍經 Kernel 的同步點套用。不需要 Kernel 的新參數（第 4.1 節） |
| 數量只存一處 | flecs 範例的 `Amount` 只在物品上，`transfer_item` 直接加在目的那件、刪掉來源（`main.cpp:133-155`） | 步內只存在樹上，步尾寫回 `Stack` |
| 參數打包 | Bevy `#[derive(SystemParam)]`（`system_param.rs:65-99`）、16 個的上限（`bevy_ecs/src/system/function_system.rs:1126`）；GYO #506 `ParamPacks.hpp` | 具名 struct 三組（第 4.5 節） |
| 子件索引 | Bevy `Children`（`bevy_ecs/src/hierarchy.rs:152`）、`iter_descendants`（`relationship/relationship_query.rs:101`） | `ItemTree` 的 holder → 子件索引（第 4.3 節） |
| 計畫與套用分開 | #483 已做（`PlanMove`）；Bevy `Commands` 把決定與寫入分到同步點 | 撿起也照做（第 4.2 節） |

和 Bevy 的接合點：`ItemStep` 不是 Bevy 的機制，是遊戲層的 UoW；它產生的是一般的 Kernel 指令（Bevy 的 `Commands` 對應），不另開寫入路徑，所以沒有膠水。

---

## 6. 前提表

| 前提 | 誰定的 | 掛在上面的決定 |
| --- | --- | --- |
| 漏斗的規則與順序不變（拒絕原因、撿的格序、丟的位置） | I4-move、I4-search 宣告（已核准）；#483 | 第 3.2 節；行為不變的判定 |
| 同一步撿起又丟下的件不能丟（遊戲規則） | 使用者 2026-12-11 Q4＝A（`-1211-kernel-sync-net-result`） | Q1 的 A、C；B 要推翻它 |
| Kernel 同步點照淨結果套用（同一格依記錄先後取最後一筆） | 使用者 2026-12-11 Q1＝C，#498 實作、2026-12-13 合併 | 第 2 節的確認；Q1 B 可行 |
| `ActiveItem` 的換武器只由 `SwitchWeapons` 寫 | 使用者（#483，`-1209-approve-450-merge`） | #14 只動拿出武器的寫法，不動寫者 |
| 測試保護機制、不防誤用；#8 不加 Assert | 使用者（記憶 `tests-protect-mechanism-by-layer`；AGENTS §3） | 第 7.3 節只測規則與套用 |
| Kernel 有參數打包 | #506（2026-12-13 合併） | 第 4.5 節 |

---

## 7. 行為不變的證據

### 7.1 核心 PvP 改前改後

照 #483：`gyo_object_fps_pvp_core_script`（靜態連結），改前＝B0 的 gyo2 基點，改後＝每批結束與 PR 最後一次。

- 一般輸出逐位元組相同；`--check` 通過；`--report` **逐位元組相同**（任務說明的條件）。protocol hash 不變。
- Q1＝A 會在 `ItemRefusal` 加一個值。`--report` 與 protocol hash 是否因此改變：**未確認**（#475 加 `NotRevealed` 時同批還有新登記，分不出是哪一個造成的）。B0 用一個暫時的改動先量；若會變，回報主會話，由你決定接受（照 #483 B4 的前例，以後以新的輸出為基準）或改選 C。
- 帳本拆三：`--report` 若列 Resource 名就會變。#483 B5 的實際結果是「report 不列 Resource、不列 System 的存取」（#483 宣告第 7.1 節修訂 3），預期不變；B5 實測，變了就停。
- `ItemStep::Commit` 發指令的順序和現在不同（現在是每筆請求當下發）。指令依 (planPos, recSeq) 取淨結果，不同件的指令順序不影響結果；但若權威 digest 或複製的訊息順序因此改變，`--report` 會看到 → 停。
- **修訂 4（B′）**：一般輸出仍與 B0 逐位元組相同。`--report` 多三行，各在 match、client、local 的 authority 資料表最後：`dataset type 23 message TakenOffGround capacity=1024`。這是 B′ 新登記一個 authority message 必然的結果：既有的編號（0～22）與其他每一行都不變，digest 的行也不變。照第 9.2 節「你已接受的除外」交使用者確認；確認前，B6 以後的比對以 B0 加這三行為準。

### 7.2 既有測試：判定不改，預告要改的一個

既有測試的判定一律不改；**寫法**會因介面改變而改（`PickupPlan` 的欄位、帳本拆三後的入列、`rules` 參數拿掉、`ItemOps.hpp` 的 include），這些不改判定、照 diff 可查。

**只在 Q1 選 A 時要改：`[pvp-i4s-drop-taken]`**（`tests/object_fps_pvp/world/SearchTests.cpp:205`）。改判定的檢證：

1. 守的性質：同一步才從地上撿起的件，同一步不能丟下；丟不下時這件留在玩家手上、不同時在地上。
2. 緩的面：拒絕原因由 `OutOfReach` 改成 `TakenThisStep`；原本的判定把「是哪個原因」和「有沒有被拒絕」綁在一起。
3. 緊的面：判定改成 `== TakenThisStep`（同樣是等於一個值，不是放寬成「有被拒絕」）；另加一條：同一步撿起後**移到自己的另一格**仍然成功（規則只擋 Drop，這條把範圍寫死）。
4. 緩的性質由誰守：同一案的第二條（208 行，`ItemIn` 是撿的人、沒有 `OnGround`）判定不變；`[pvp-i4s-no-gone-stop]`、`[pvp-i4s-keep-root]` 不變。
5. 證據：測試 diff；既有突變 `pvp-i4s-drop-taken` 改 `find`（特例移進 `PlanMove`）後仍由這條 killed；新突變「`TakenThisStep` 不擋」由它 killed。

選 B 時要改的判定較多（同一案的 205、208 行，`[pvp-i4s-no-gone-stop]`、`[pvp-i4s-keep-root]` 的情境要重寫），B 被選時再照五點交核准，本份不預寫。選 C 不改判定。

**修訂 4（B′）：`[pvp-i4s-drop-taken]` 改判定的檢證**（`tests/object_fps_pvp/world/SearchTests.cpp` 的「a pack picked up and dropped in the same step lies on the ground; every search of it stops」，原名「…is not dropped in the same step (TakenThisStep)…」）：

1. 守的性質：容器被撿離地面，別人對它的搜尋就停、在它裡面翻出的件就忘掉，**就算同一步又丟回地上**（I4-search 的規則；使用者 Q4＝A 留下擋法，要保住的就是這一條）。另一個性質：丟下照做時，這件只在一個地方。
2. 緩的面：「同一步才從地上撿起的件不能丟」這條規則拿掉。判定 `refused == TakenThisStep` 改成 `!refused`（照做）；同案第二條「在撿的人手上、不在地上」改成「在地上（有 `OnGround`、沒有 `ItemIn`），裡面的件仍在它裡面」。
3. 緊的面：同案的 `[pvp-i4s-no-gone-stop]`、`[pvp-i4s-keep-root]` 判定不變，但情境變嚴：以前容器停在撿的人手上，輪詢（不可搜、根變了）就判得出；現在容器回到地上、根沒變、仍可搜，輪詢判不出，只有 `TakenOffGround` 判得出。新突變 `pvp-i4s-taken-not-forgotten`、`pvp-i4s-taken-not-stopped`（`SearchItems` 不看 message）與改指向的 `pvp-i4s-drop-taken`（`MoveItems` 不發 message）、`pvp-step-taken-unrecorded`（`ItemStep` 不記）都由這兩條殺。第二條另加「裡面的件仍在它裡面」。
   - 實作時補的一點：丟到**別處**時，Commit 拿掉地上衍生元件，那一步 `WithinReach` 找不到 Collider，搜尋本來就停，所以 `pvp-i4s-taken-not-stopped` 在這一案存活。`TakenOffGround` 是唯一判據的，是丟回的 `OnGround` 與原本**完全相同**的情形。為此加一案「a pack picked up and dropped back where it lay in the same step: every search of it stops」（`REQUIRE` 丟下後的 `OnGround` 和原本相等），判定與這一案相同的兩條，由它殺掉 `pvp-i4s-taken-not-stopped`。
4. 緩的性質由誰守：「被撿走就忘掉」由同案的 `[pvp-i4s-no-gone-stop]`、`[pvp-i4s-keep-root]` 守（第 3 點）；「不同時在手上和地上」由同案第二條（改成只在地上、沒有 `ItemIn`）與 #498 的 Kernel 淨結果測試守；一般的撿起（不丟回）由前一案（`[pvp-i4s-e-picks-whole]`、同名的兩條）守，判定不變。
5. 證據：測試 diff；上面四條突變的結果在 dev_log B6 節（`b6m_mutations.log`、`b6m_mutations_rest.log`；82/82 killed，`pvp-i4s-taken-not-stopped` 在補案後重跑）。

### 7.3 新測試（標籤照檔案原本的 `cpu`）

- `ItemStep`（不起 World 的部分用假的讀寫來源；起 World 的部分照 `ItemRequestTests.cpp` 的寫法）：同一步「撿起併疊＋搬走那疊」、「拆出新疊再併回」、「撿起容器再把裡面的件搬出來」，Commit 後 ECS 的 `Stack`／`ItemIn`／`OnGround` 和照順序一筆一筆做的結果相同；每一件最多一組指令。
- `PlanPickup` 的效果序列：併疊照格序、整件放進去排最後、`left`。
- `CarriedPlacer` 與權威對同一棵樹、同一件給同一個結果（現有 `MerchantTests`、`StashTests` 的判定不變，另加一例：併疊之後再整件放）。
- `ItemTree` 索引：`Take`／`Graft` 之後 `In`、`HeightOf`、`Places` 和重新讀一次的樹相同。
- #10：沒有玩家的 user 的請求：`NoPlayer`、不記；已記下的編號回記下的結果（`[pvp-i4m-noplayer-unkept]`、`[pvp-i4m-ask-noplayer]` 等既有判定照舊）。
- #13：Solo 只呼叫 `BuildItemRequests`、Sim 另呼叫交接（既有的交接判定照舊）。
- Q1＝A：`TakenThisStep` 的 codec 來回一例（`HandInTests` 的拒絕原因邊界 12／13 → 13／14，加 `TakenThisStep == 12` 固定值，照 #475 的前例）。

### 7.4 突變（D184：只跑相關的）

- 每批：新突變（`ItemStep::Commit` 每一種差異、`PlanPickup` 效果的順序、索引的維護、`TakeOut`、#10 的分派、Q1 的新規則）＋`find` 落在改動範圍的既有突變＋殺它的測試被改的既有突變。現在落在本卡要動的檔的既有突變約 80 條（`MoveItems.cpp` 23、`ItemPlans.cpp` 19、`GroundView.cpp` 7、`Search.cpp` 7、`ItemRequests.cpp` 5、`Wielding.hpp` 5、`ItemTree.*` 7、`CarriedPlacer.cpp` 4 等），加 `PvpWorld.cpp` 裡 `SwitchWeapons` 的幾條。
- B1 的移檔（`ItemOps.hpp`）是純搬移：只跑 `file`／`find` 受影響的。
- PR 合併前：Linux 主機完整重跑（`docker --context gyo-linux`，開跑前找主會話排時段），證據放主 checkout `build/evidence/gyo2-item-executor-refactor/`。

---

## 8. 測試與 L1

- 本機 `test` preset：`ctest -L "cpu|shader"`，每批一次。
- L1 三平台（linux-x64、windows-x64、macos-arm64）：PR 推送後；`gh run watch --interval 60`，同時只開一個。

---

## 9. 分批、估時、停止條件、模型

一條線、一個 PR（本 draft PR 接著放實作）。每批與它的 dev_log（`docs/dev_logs/2026_12_13_gyo2_item_executor_refactor.zh-Hant.md`）同一變更提交。

```
item-executor-refactor
├─ B0  low   ｜重核行號、核心 PvP 基準、Q1＝A 對 --report／protocol hash 的暫時量測
├─ B1  medium｜移檔與小項：ItemOps.hpp（#9）、rules 參數與 DefinitionOf（#7）、BuildItemRequests 拆兩個（#13）、TakeOut（#14）
├─ B2  high  ｜ItemTree 索引、InSlot／RootOf（#15）
├─ B3  high  ｜PlanPickup 回效果序列、CarriedPlacer 走同一份效果（#2）
├─ B4  high  ｜ItemStep（UoW）與 Commit、StepChanges 拿掉、#10
│        └─ 設計審查 1（ItemStep 的形：唯一來源、Commit 的比對、例外）
├─ B5  high  ｜#5（照 Q1）、帳本拆三、MoveItems 打包
│        └─ 設計審查 2（整條）
└─ B6  medium｜純淨 Code Review＋修正、完整突變（Linux，背景）、L1、dev_log 收尾
```

| 批 | 內容 | 模型／檔位 | 估時 |
| --- | --- | --- | --- |
| B0 | 第 1 節行號重核、核心 PvP 改前輸出、Q1＝A 的暫時量測（不提交） | Opus／low | 0.5 h |
| B1 | `ItemOps.hpp`（純搬移）；`rules` 參數拿掉、`DefinitionOf`；`BuildItemRequests`／`HandOverItemRequests`；`TakeOut`；只跑受影響的突變 | Opus／medium | 2.5 h |
| B2 | `ItemTree` 兩個索引；`InSlot`、`RootOf`；`SlotItem`、`rootOf` 改用 | Opus／high | 2 h |
| B3 | `PickupPlan` 效果序列；`PickUp`、`CarriedPlacer`、`GroundView` 改讀；測試寫法 | Opus／high | 3 h |
| B4 | `ItemStep`、`Commit`；`Carry`／`PickUp` 改經 `ItemStep`；`StepChanges` 拿掉；#10；新測試；設計審查 1 與修正 | Opus／high | 5 h |
| B5 | Q1 的做法（A：`TakenThisStep`＋第 7.2 節的判定改）；三個 Resource；具名 struct 三組；設計審查 2 與修正 | Opus／high | 3 h |
| B6 | 純淨 Code Review 與修正、L1、dev_log；完整突變在背景跑（等待時間不計） | Opus／high（審查）、medium（收尾） | 3 h |
| 合計 | | | **19 h** |

先後的理由：B1 的移檔排最前（記憶「改名類工作排前面」）；B2 的索引在 B4 之前，`ItemStep` 寫在新的樹上；B3 在 B4 之前，`ItemStep::Apply` 只吃一種效果，不寫兩次。

### 9.1 每批的設計審查

設計審查 Opus／high（子 Agent，唯讀）：給 diff 範圍與本宣告第 4 節，照批次表〈每批的設計審查〉六項，另查四件：步內的位置與數量是否只剩樹一份（有沒有偷讀 `Stack` 或另存一份）；`Commit` 是否是唯一發位置／數量指令的地方（例外只有 `SplitNew` 的 `Spawn`）；撿起與搬／拆／丟是否走同一條 `Apply`；`ItemTree.hpp` 以外還有沒有走持有關係的程式。

### 9.2 停止條件

- 整體超過估時 1.5 倍（28.5 h），或單一問題超過 2 h → 停下回報。
- 核心 PvP 一般輸出或 `--report`、protocol hash 出現任何差別（B0 量到、你已接受的除外）→ 停。
- 第 7.2 節以外的既有判定必須改才能過 → 停，照五點交你，不自己改。
- `ItemStep::Commit` 的比對做不出和現在相同的指令結果（例：某種效果的順序有意義、比對會丟掉）→ 停，回報並修訂第 4.1 節。
- 要動 Kernel（例：發現需要 `SystemBuffer` 那種 Kernel 參數）→ 停，交主會話。

### 9.3 模型／檔位與理由

- 上段（navigator 規則）：Q1＝A 改 wire 的 `ItemRefusal`（資料格式）；`ItemStep` 是遊戲層套用的架構判斷。整條按上段處理，不用小模型。
- 實作 Opus／high；B0 是確認與量測（low），B1 是範圍明確的小修正（medium）。
- 設計審查 Opus／high（批次表的規定）。
- **純淨 Code Review：Opus／high**（`pure-code-reviewer`，prompt 只給 git 範圍）。理由：Fable 目前停用（記憶 `fable-paused-use-opus`，2026-12-13 起純淨審查也用 Opus）；本卡也全在遊戲層。和實作者同模型，這件事寫進報告。

---

## 10. 決策點

### 10.1 要使用者決定的

**Q1：#5「同一步撿起又丟下」要回什麼？**

背景：#498 之後 Kernel 已照淨結果套用，這件不會再「同時在手上和地上」（第 2 節）；但你 2026-12-11 決定這條規則留著當遊戲規則（Q4＝A，理由：拿掉要重解 `Revealed`——別人在容器裡翻出的件，在容器被撿走時要忘掉）。所以剩下的問題是「現在回 `OutOfReach`（不在手可及的範圍），但東西明明在玩家手上」。

- **A（推薦）規則留著，回新的理由 `TakenThisStep`**：
  - 機制：`ItemStep` 知道哪些件是這一步才從地上接進樹的，`PlanMove` 照它拒絕 Drop。特例從套用層搬進規則層。
  - 代價：`ItemRefusal` 多一個值（wire 的 codec 位元組照「原因＋1」，舊的讀者會拒收未知的原因；Match 與 Client 本來就要同版本）；`[pvp-i4s-drop-taken]` 的判定改（第 7.2 節，五點）；`--report`／protocol hash 是否變未確認，B0 量。+0.5 h（已含在估時）。
- **B 拿掉規則，照做**：
  - 機制：`ItemStep` 的比對讓「撿起又丟下」只剩一筆 `Insert OnGround`，Kernel 也不再有雙重狀態。
  - 代價：推翻你的 Q4＝A；`Revealed` 要另定（容器被撿起又丟回地上，別人翻出的件要不要忘），I4-search 宣告 4.5 要改；判定改得較多。+2～3 h（不在估時內）。
- **C 不改理由，只改定義**：`OutOfReach` 的說明加上「這一步才從地上撿起的件不能丟」，特例照樣搬進 `PlanMove`。
  - 代價：零 wire 變動、零判定變動；但對玩家說的仍是「搆不到」，#5 指出的問題沒有解決，只是寫明了。

**決定紀錄**

- 2026-12-13 使用者（主會話轉，HANDOFF `v8-arch-gyo2-1213-approve-512-q1a`）。**原話**：「照建議」（回答主會話的「核准＋Q1 選 A」推薦）。→ 動工前核准，範圍＝修訂 0 全部：十一項、第 7.2 節的一個判定（`[pvp-i4s-drop-taken]`）、估時 19 h（28.5 h 停）、各批模型／檔位照第 9 節。**Q1＝A**（擋法搬進 `PlanMove`，回 `TakenThisStep`；Q4＝A 的 `Revealed` 照舊）。另：開工前 merge `origin/gyo2`（含 #511、#513、#514），不 rebase；Linux 完整重跑開跑前找主會話排時段。
- 2026-12-16 使用者（主會話轉，HANDOFF `v8-arch-gyo2-1216-512-taken-by-message`）。B6 純淨 Code Review 第 1 點（`TakenThisStep` 是在補 `SearchItems` 輪詢看不到的洞）的三個選項：A 留著、B′ 拿掉規則改發 message（推薦）、C 在 Commit 清掉。**原話**：「這個照建議，為何用輪詢，Engine明明有提供事件支持，輪詢對於一個不確定的何時發生的需求，本身就是很"笨"的方案。」→ **Q1 改為 B′**，推翻 12-11 Q4＝A 與 12-13 Q1＝A；在 B6 裡做；`stale` 輪詢的「被撿走」那一半一起判（修訂 4，第 4.6 節）。

### 10.2 本卡自己判的（隨本份核准）

1. `ItemStep` 是 `MoveItems` 裡的區域物件，不做 Kernel 參數（第 4.1 節；只有一處需要）。
2. 位置與數量以外的效果（換彈、`WeaponTaken`、`PickupRecord`、`Revealed`、`Searching`）留在 `Apply` 當下，不經比對（第 4.1 節，避免行為差別）。
3. `SplitNew` 的 `Spawn` 仍在 `Apply` 時呼叫（id 的順序不變）。
4. 請求的生命週期不拆成獨立的 System（第 4.1 節末）。
5. `ApplyToTree` 併進 `ItemStep::Apply`，不再公開；I4-ui 要用時再公開純樹的那一半（第 10.3 節）。
6. `SlotItem`／`rootOf` 不建整棵樹，改成 `ItemTree.hpp` 的靜態讀法（第 4.3 節）。
7. `MoveItems` 用具名 struct 三組，不用 `ParamTuple`（第 4.5 節）。
8. 新檔名 `world/ItemOps.hpp`；三個 Resource 的型別名與登記名（第 4.5 節）。
9. 純淨 Code Review 用 Opus（第 9.3 節）。

### 10.3 要轉給其他卡的（主會話轉）

- **I4-ui #474**：#483 交出的 `ApplyToTree` 在本卡併進 `ItemStep::Apply`、不再公開（第 10.2 節第 5 點）。I4-ui 若要在 Client 預覽「放下之後樹變怎樣」，請在它的宣告裡提出，本卡或之後的卡再把純樹的套用公開。`PlanMove` 與 `ItemTree::OfPlayer`／`OfGround` 不變；`CheckPlace`／`PlanMove`／`PlanPickup` 少了 `rules` 參數（第 4.4 節）。
- 其他卡不需要改什麼。

### 10.4 待開卡清單

| 項目 | 觸發條件 | 決定 |
| --- | --- | --- |
| （Q1 選 B 時）`Revealed` 在容器「撿起又丟回地上」時怎麼處理 | Q1＝B 被選時，本卡 B5 一起做或另開，由你定 | **修訂 4**：B′ 被選，本卡 B6 做（`TakenOffGround`，第 4.6 節） |
| `HeldPlace::depth`／`kind` 的 nit（只記錄） | 下一次改 `[i4m-places]` 所在測試的批 | #483 核准頁第 5 節「只記下」，本卡照舊 |

---

## 11. 沒查到、未確認的

- 第 2 節的確認是在本機 macOS（x86_64）跑的，只跑了一個案例；三平台沒有分別跑。搜尋為什麼停也沒有細查。
- Q1＝A 對 `--report`／protocol hash 的影響：未確認，B0 量（第 7.1 節）。
- `ItemStep::Commit` 改了指令的記錄順序，權威 digest 是否只看狀態：推定是，B4 由核心 PvP 的 `--report` 照到。
