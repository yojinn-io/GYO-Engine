<!-- batch: old-architecture-target-v2 -->
# #450 重構卡：物品漏斗的整理——事前宣告（`v8-arch-gyo2-item-funnel-refactor`）

任務卡 2026-12-10（主會話開；決定 HANDOFF `v8-arch-gyo2-1209-approve-450-merge`，使用者原話「#450 照建議，合併，轉給主會話」）。範圍＝#450（背包 I4-move，已合併）純淨 Code Review 的建議 #1、#3～#6、#8、#11，加 #2「`ActiveItem` 改由 `SwitchWeapons` 單獨寫」（動已核准的 I4-move 宣告 4.5 的 S6′，使用者同意），加「記下、不改」裡說要和 #1 一起拿掉的 #7。各項原文的摘要在 [I4-move dev_log](../../../dev_logs/2026_12_08_gyo2_inventory_i4_move.zh-Hant.md)「純粹 Code Review」一節；審查者的原始輸出沒有留存，本份的逐項對照是照 gyo2 現在的程式重新找的（第 1 節）。

本份只寫範圍、改法、怎麼證明行為不變、先後、分批與停止條件。作者 Opus 5.5／high。

**狀態：動工前已核准（2026-12-10，修訂 1 `ba98cd12d` 全部；Q1＝A、Q2＝A，第 10.1 節）。實作等 I4-death #476 與 I4-search #475 都合併、主會話通知後才開始。**

修訂 0（2026-12-10）：初稿。讀的現況：gyo2 `59cfd3e87`（含 #450、#469）；並行卡的分支 I4-death `claude/gyo2-inventory-i4-death-277fd2`（head `f6a39397b`）、I4-search `claude/gyo2-inventory-i4-search-115668`（head `a11416b99`），都只讀不改。

修訂 1（2026-12-10）：照主會話的排程判斷（HANDOFF `v8-arch-gyo2-1210-card1-before-refactor`）改先後：卡 1 #473 先走、不等本卡，本卡動工時 merge gyo2 吸收卡 1 在 `ClientWorld.cpp` 的改動。改第 2、10.3 節。

修訂 2（2026-12-10）：記下動工前核准與 Q1＝A、Q2＝A（HANDOFF `v8-arch-gyo2-1210-approve-483-start`）。只加狀態行與第 10.1 節的決定紀錄，內文不改。

修訂 3（2026-12-12，B5）：兩個使用者決定，和實作時發現的三件事。
- `Revealed` 的 pair 換成具名 struct `RevealedItem{holder, item}`（使用者選 A，HANDOFF `v8-arch-gyo2-1212-483-revealed-named`）。加進第 3.1 節，放 B5，估時 +0.5 h。
- 帳本拆不成三個 Resource。`MoveItems` 原本已有 16 個參數，Kernel 的上限是 16 個（`engine/ecs/kernel/include/engine/kernel/SystemTraits.hpp:296`），而且 Kernel 沒有把參數組合起來的機制。使用者選 A，之後再拆（HANDOFF `v8-arch-gyo2-1212-483-b5-a-and-systemparam-card`）：帳本仍是一個 Resource，內部分成三個有型別的部分。改第 4.5、10.2 節，加第 10.4 節。
- 實作時發現的三件事：Local World 的入列 System 放在 Main/PostUpdate（第 4.4 節）；Local World 的 `NoPlayer` 測試做不出來（第 7.3 節）；`--report` 實際沒有差別（第 7.1 節）。

---

## 0. 結論先講

例：玩家 A 手上拿著 Nailer、正在換彈，按 G 丟掉它。現在是 `MoveItems` 在丟的同一步裡順手把 A 的 `ActiveItem` 改成「換到預設武器」；改完之後是 `SwitchWeapons` 在下一步看到「手上那格空了」自己換到預設武器，`MoveItems` 只負責把東西搬走、停掉換彈。單人遊戲按 G 時，Client 不再自己把請求塞進 World 的 `inbox`，而是和連線時一樣送一個 `ItemRequest` 訊息，由 World 自己入列。I4-ui 之後要在拖放時提示「放得進去嗎」，直接呼叫純函式 `PlanMove`，不必起 World。

1. **規則與套用分開（#1、#6 後半、#7）**：搬／拆／丟改成 `PlanMove` 純函式（形照 `PlanPickup`：輸入樹與請求，輸出計畫或拒絕原因），`MoveItems` 只把計畫寫進 ECS。「能不能放進某格」只剩一個函式，`PlanPickup` 與 `PlanMove` 都用它。`PlanPickup` 的 `height = 1` 預設值拿掉，呼叫端都明寫。
2. **樹只有一種寫法（#4、#5、#6 前半）**：一個樹型別、一個走訪、一種深度慣例（照 flecs 的 `ecs_get_depth`：根 0、往上數 holder），`HeldEntry::in` 一律寫真的 holder id（不再用 0 當「根」的哨兵），子樹可以直接接到另一棵樹。
3. **`ActiveItem` 的「換武器」只由 `SwitchWeapons` 寫（#2）**：`LeaveHand` 拿掉；「手上那格沒有武器 → 換到預設武器」放回 `SwitchWeapons`，由狀態算出。空手撿到武器時自動拔出的那一段怎麼移，是 **Q1**（推薦 A：`MoveItems` 送訊息、`SwitchWeapons` 照訊息開始換）。重生與入場時設定 `ActiveItem` 的初值算不算「寫」，是 **Q2**（推薦 A：不動）。
4. **入列只有一條路（#3）**：Local World 也掛讀 `ItemRequest` 的入列 System；`inbox` 只存 `{user, peer, request, op}`，由 `MoveItems` 找玩家，`NoPlayer` 只剩一個產生點。Client 的 Sim 與 Solo 共用同一個送出 System。
5. **小型別與拆檔（#8、#11）**：frame↔fixed 的信箱寫成一個遊戲層小型別，`inbox` 與 `outbox` 都用它；帳本拆成「做過的請求紀錄」「待做」「待回」三個 Resource；`GroundItems` 檔拆成地上物品、樹、規劃、`MoveItems` 四份。
6. **行為不變的證據**：核心 PvP 改前改後逐行比對（一般輸出逐位元組相同、`--check` 通過、`--report` 只差事先列出的項）；既有測試的判定不改，**唯一預告要改的是時間相關的三個判定**（第 7.2 節，照五點）；新加 `PlanMove` 的純函式測試（不起 World）。
7. **先後**：實作排在 I4-death #476 與 I4-search #475 **都合併之後**（兩卡都改 `GroundItems.cpp` 的同一段，第 2 節）。估時 19 h（第 9 節）；模型／檔位全部 Opus／high（純淨 Code Review 也是 Opus，理由在第 9.3 節）。

---

## 1. 現況與逐項對照（gyo2 `59cfd3e87`，路徑以 `games/object_fps_pvp/` 起算）

九項都還成立。

| # | 指出（dev_log 的摘要） | 現在在哪裡 | 還成立嗎 |
| --- | --- | --- | --- |
| 1 | 搬／拆／丟的「檢查＋改 ECS」混在 `Carry`，沒有沿用 `PlanPickup` 的「純規劃再套用」；每個變更要同步改 `OwnTree`、指令、`MoveStep` 的四個集合 | `src/world/GroundItems.cpp:325-390`（`Carry`：檢查 344-351 與寫 ECS 357-389 交錯；`step.commands`、`tree`、`step.removed／made／counts` 每個分支各改一次）。對照 `PlanPickup`（68-126）是純的，套用在 `PickUp`（393-446） | 成立 |
| 2 | `ActiveItem` 由兩個 System 寫；`LeaveHand` 預判 `SwitchWeapons` 的取消分支 | 寫「換武器」的：`SwitchWeapons`（`src/world/PvpWorld.cpp:574-604`）、`MoveItems` 的 `LeaveHand`（`GroundItems.cpp:293-307`，300-303 行在模仿 `SwitchWeapons` 595-597 行「換到的格沒有武器就停在原處」）與 `PickUp` 的空手撿武器（427-438）。另有設初值的：`RespawnPlayers`（`PvpWorld.cpp:895-896`）、入場生成（1156、1569）、`PutCarried`（`src/world/Carried.cpp:155`） | 成立 |
| 3 | Client 的 Sim 與 Solo 走兩條路，`NoPlayer` 有兩個產生點 | Sim：`SendItemRequests` 送 `ItemRequest`（`src/client/ItemRequestsSent.cpp:54-78`）→ Match 的 `AskItemRequests` 找玩家入列（`src/world/ItemRequests.cpp:51-68`）。Solo：`AskLocalItemRequests` 自己找玩家、直接 `inbox.push_back`（`ItemRequestsSent.cpp:88-98`）。`NoPlayer`：`ItemRequests.cpp:61-63` 與 `GroundItems.cpp:479-480` | 成立 |
| 4 | 樹的走訪六種寫法 | 同一種「持有樹」在漏斗裡走了六種方式：① `HeldEntries` 往下遞迴 `HeldItems`（`include/object_fps_pvp/world/GroundItems.hpp:98-116`）；② `HeldHeight` 往下遞迴（120-127）；③ `PlacesInOrder` 在攤平的 entries 上用 `containersIn` 找子（`GroundItems.cpp:48-64`）；④ `OwnTree::HeightOf` 在 entries 上遞迴（193-199）；⑤ `OwnTree::Remove` 廣度展開（214-222）；⑥ `OwnTree::DepthOf`／`Within` 往上走（187-206）。另外 `RoundStacks`（`src/world/Wielding.hpp:84-97`）在 `PlacesInOrder` 的結果上再雙迴圈一次 | 成立 |
| 5 | 深度慣例五種 | ① `HeldPlace::depth`：1＝根自己的格（`GroundItems.hpp:54-59`，`PlacesInOrder` 從 2 開始數容器，`GroundItems.cpp:64`）；② `HeldEntries` 的 `depth`：1＝根的清單、`> kMaxCarriedDepth` 停（hpp 101-103）；③ `HeldHeight` 的 `depth` 參數與「最多 `kMaxCarriedDepth + 1`」（hpp 118-125）；④ `OwnTree::DepthOf`：根 0（cpp 186-191），判定 `DepthOf + HeightOf > kMax`（350）；⑤ `PlanPickup`：`place.depth + height - 1 > kMax`（76）。同一條規則（樹不能超過 8 層）寫成三種不等式 | 成立 |
| 6 | `HeldEntry::in == 0` 哨兵讓子樹不能直接嫁接；「能不能放進某格」兩種編碼 | 哨兵：`HeldEntry::in` 的 0＝根（hpp 45-51），所以 `PickUp` 把地上容器的內容接進玩家樹時要逐件改寫 `if (inside.in == 0) inside.in = target`（cpp 423-426）；I4-search 的 `HeldTree::Take`／`Place` 也要另外處理。兩種編碼：`PlanPickup` 的 `free`（種類、深度、空位一個 lambda，76-78）與 `Carry` 的 `NoSuchSlot → WrongKind → Cycle → TooDeep → SlotTaken` 一串（346-366） | 成立 |
| 7 | `PlanPickup` 的 `height = 1` 預設值讓 Client 提示與權威可能不同 | `GroundItems.hpp:90-91`；不傳的呼叫端是 Client 的提示 `src/client/GroundView.cpp:67`（權威傳 `HeldHeight`，cpp 404；`CarriedPlacer.cpp:54-56` 傳自己算的） | 成立 |
| 8 | frame↔fixed 的信箱兩端各刻一次 | 帳本的 `inbox`（frame → fixed）與 `outbox`（fixed → frame）是兩個裸 `std::vector`：寫入端直接 `push_back`（`ItemRequests.cpp:62、65`、`ItemRequestsSent.cpp:95`、`GroundItems.cpp:475、493`），讀取端各自清空（`GroundItems.cpp:464-466` 用 `std::exchange`、`ItemRequests.cpp:72-74` 用 `clear`） | 成立 |
| 11 | 帳本三種職責同一個公開 struct；`GroundItems` 檔已不只是地上物品 | `ItemRequestLedger`（`include/object_fps_pvp/world/ItemRequests.hpp:110-127`）＝做過的請求紀錄（`users`、`Find`、`Keep`）＋`inbox`＋`outbox`，全部公開。`GroundItems.*` 現在有：地上物品（姿勢、`PoseGroundItems`）、持有樹（`HeldEntry`、`HeldPlace`、`PlacesInOrder`、`HeldEntries`、`HeldHeight`）、規劃（`PlanPickup`）、`MoveItems` 與它的 `OwnTree`、`DropPlace` | 成立 |

**沒有在範圍裡、但同一類的**（第 3.2 節「不碰」，記在第 11 節）：存檔與 wire 的 `CarriedItem` 清單也各有走訪與深度檢查（`include/object_fps_pvp/world/Carried.hpp:151-177`、`src/world/Carried.cpp:9-19`、`src/client/Save.cpp:108`、`src/world/CarriedWire.cpp:71`），它們走的是資料格式的清單，不是 ECS 的持有樹。

---

## 2. 並行卡碰到同一處的地方（只讀，不改它們）

| 檔 | I4-death #476 | I4-search #475 | 本卡要動的 |
| --- | --- | --- | --- |
| `src/world/GroundItems.cpp` | `DropPlace` 改用 `GroundUnder`（243-253）；`MoveItems` 加進 `ItemMoveSet`、改用 `MoveItemsSystem` 名（510-517） | **`OwnTree` 改名 `HeldTree`**，加根自己的格（`own`）與根深度（`depth_`），`Remove` 改 `Take`（回傳子樹）；`Carry` 加第二棵樹（正在搜的 holder）、`Reach{Own, Revealed, Unrevealed, None}`、`NotRevealed`、寫 `Revealed`；`PickUp` 可以整個撿起正在搜的容器；`PlacesInOrder` 加 `own` 參數 | 全部（拆檔、樹、`Carry` → `PlanMove`、`LeaveHand`、`PickUp` 的自動拔出、入列） |
| `include/.../world/GroundItems.hpp` | 加 `ItemMoveSet` | `PlacesInOrder` 多一個多載 | 拆成數份 |
| `include/.../world/ItemRequests.hpp` | — | `ItemRefusal` 加 `NotRevealed = 11` | `ItemAsked`、帳本 |
| `src/world/PvpWorld.cpp` | `ShowPlayers` 認屍體、登記 `RegisterCorpses` | `MovePlayers` 查詢加 `Searching`／`Revealed`、`SearchItems` 登記 | `SwitchWeapons`（#2） |
| `src/client/GroundView.cpp` | — | 提示加「調べる」（67 行附近） | 67 行補 `height`（#7） |
| `tests/object_fps_pvp/world/ItemRequestTests.cpp` | — | `ItemMatch` 搬到新檔 `ItemTestSupport.hpp` | 測試的入列方式（`ItemAsked` 沒有 actor） |
| `tests/.../PickupTests.cpp`、`HandInTests.cpp` | 有改 | 有改 | 可能改（第 7.2 節） |
| `docs/mutations.json` | 加 162 行 | 加 209 行 | 移檔後改 `file`、`find` |

結論：I4-search 對 `Carry` 的改動正是 `PlanMove` 要吸收的形（兩棵樹、碰得到的四種情形），**本卡不能在它之前動工**；I4-death 的 `ItemMoveSet` 與 `DropPlace` 改動要保留。兩個寫者不碰同一處，所以：

- **本卡實作排在 #476 與 #475 都合併進 gyo2 之後**。兩卡合併後，本卡 `git merge origin/gyo2`（不 rebase）再動工；第 1 節的行號在那時重核一次，對不上的地方在 B0 的紀錄寫明。
- 若只有其中一張先合，本卡仍等另一張；不在兩卡之間插進來。
- **卡 1 焦點卡 #473 先走、不等本卡**（主會話判，HANDOFF `v8-arch-gyo2-1210-card1-before-refactor`）。兩卡都改 `src/client/ClientWorld.cpp`；本卡動工時 `git merge origin/gyo2` 一併吸收卡 1 在這個檔的改動（不 rebase），B0 重核行號時連它一起核。本卡在這個檔預計只動 Solo 的登記附近（現在 3347 行 `BuildSoloItemRequests` 一帶，數行）；`StepInputOf` 的 `dropAsked`（709-733）不改。

**等本卡的**：

| 卡 | 依賴本卡的什麼 |
| --- | --- |
| I4-ui #474 第一段 | ① `PlanMove`（第 4.1 節的介面）：拖放時提示放不放得進去、被拒的原因，Client 端直接算；② 樹的讀法（第 4.2 節的 `ItemTree::Of`，取代現在的 `HeldEntries`，I4-ui 宣告第 4 節「讀法同 `GroundView`」那一句要跟著改）；③ Client 的送出 System 只剩一個（第 4.4 節），I4-ui 要加的「UI 要送的 op 佇列」只加在一處 |

---

## 3. 範圍

### 3.1 做

#1～#8、#11 的改法（第 4 節）；對應的測試、突變、dev_log；`mutations.json` 因移檔而改的 `file`／`find`。

修訂 3 加：`Revealed`（`world/Search.hpp`）的 `std::pair<holder, item>` 換成具名 struct `RevealedItem{holder, item}`（使用者選 A，HANDOFF `v8-arch-gyo2-1212-483-revealed-named`），放 B5。codec 照原本的順序寫同樣兩個欄位（先 holder 後 item），排序也照原本（先比 holder 再比 item）。wire 與 protocol hash 不變；變了就停。

### 3.2 不碰

- 漏斗的規則本身：拒絕原因與順序（`ItemRefusal`、I4-search 加的 `NotRevealed`）、撿起的放法（Q1 B 的格序）、丟下的位置、`ItemRequest`／`ItemRequestResult` 的 wire（protocol hash 不變是第 7.1 節的判定之一）。
- 「記下、不改」的其餘項：#9、#12 其餘（`ItemOp` 改 variant 等）、#13 的 `recent`、#14～#18（I4-move dev_log）。
- I4-death 的 `LeaveCorpses`／`LeaveOnCorpse`／`LeaveAsDead` 的搬法（它們走自己的路把整棵樹交給屍體，不經 `Carry`）；`ItemMoveSet` 的成員與順序。
- 存檔與 wire 的 `CarriedItem` 清單的走訪與深度檢查（第 1 節末）。
- Engine：本卡全部在遊戲層（`games/object_fps_pvp`）。

---

## 4. 改法

### 4.1 `PlanMove`：規則與套用分開（#1、#6 後半、#7）

**參考的形**：`PlanPickup`（`GroundItems.cpp:68-126`）已經是「純規劃 → 套用」：輸入規則、樹、要放的東西，輸出 `PickupPlan{refused, merges, into, slot, left}`；`PickUp` 再把計畫寫進 ECS 與當步的樹。`PlanMove` 照同一個形。別家的對照：Bevy 的 `Commands` 把「決定」與「寫入」分開到同步點（`bevy_ecs/src/system/commands/mod.rs`），本卡的分法更前一步——決定本身是不碰 World 的純函式，套用才產生指令。

```cpp
// 碰得到的樹：自己的樹，和（I4-search）正在搜的 holder 的樹與翻給自己的件。
struct MoveReach final {
    const ItemTree& own;
    const ItemTree* searched = nullptr;  // none: searches nothing
    const Revealed* revealed = nullptr;
};
// 計畫：拒絕，或要做的事（照順序套用）。
struct MovePlan final {
    std::optional<ItemRefusal> refused;   // NotHeld: the item is in no tree reached (the caller tells Gone from OutOfReach)
    MoveEffect effect;                    // Place{item, holder, slot} | Merge{from, onto, count, emptied} |
                                          // SplitNew{from, holder, slot, count} | SplitMerge{from, onto, count} | Detach{item} | None
    std::uint32_t left = 0;
};
[[nodiscard]] MovePlan PlanMove(const GameRules& rules, const MoveReach& reach, const ItemOp& op);
// 計畫套到樹上（純的：MoveItems 的當步樹與 Client 的預覽都用它）。
void ApplyToTree(ItemTree& tree, ...);
```

- 「物品不在碰得到的樹裡」時，分辨 `Gone` 與 `OutOfReach` 要看 World（在別人手上、在地上、當步別人拆出來的、當步被移除的），留在 `MoveItems`，`PlanMove` 只回「不在」。拒絕的順序完全照現在（`ItemRequests.hpp:51-62` 的清單，加 I4-search 的 `NotRevealed`）。
- **「能不能放進某格」一個函式**：`CheckPlace(rules, tree, item, holder, slot) → optional<PlaceProblem>`，`PlaceProblem{NoSuchSlot, WrongKind, Cycle, TooDeep, Taken}` 照這個順序回第一個問題。`PlanMove` 把它對到 `ItemRefusal`（`Taken` 再看能不能疊）；`PlanPickup` 的 `free` 改成「`CheckPlace` 沒有問題」（地上的件不會是 `Cycle`）。
- `MoveItems` 只剩：收工作 → 每個 actor 建樹 → 每個請求 `PlanMove` → 把計畫寫成指令並 `ApplyToTree` → 回覆。`MoveStep` 的 `taken／removed／made／counts` 收進一個「當步的變更」小型別，套用只寫一處。
- `PlanPickup` 的 `height` 拿掉預設值（#7）。`GroundView.cpp:67` 明寫 `ItemTree` 算出的高度（Client 看不到地上容器的內容，算出來就是 1，結果和現在一樣，但不再是預設值替它決定）。
  - 修訂 3（設計審查 2 指出）：「算出來就是 1」不精確。I4-search 之後，Client 看得到搜出來的件，所以高度可能大於 1。這時提示的高度和權威端算的一樣，比原本的預設值 1 更接近權威端。

### 4.2 樹只有一種寫法（#4、#5、#6 前半）

**參考**：Bevy 的關係樹走訪集中在 `RelationshipQuery`（`bevy_ecs/src/relationship/relationship_query.rs:43` `root_ancestor`、`:101` `iter_descendants`、`:118` `iter_descendants_depth_first`、`:135` `iter_ancestors`），各處不自己寫遞迴；深度照 flecs `ecs_get_depth`（`include/flecs.h:3605-3619`，實作 `src/entity.c:2651`）：「往上數經過幾個 target」，根是 0。

- **一個型別 `ItemTree`**：根（玩家、屍體、地上的容器）、根自己的格（I4-search 的 `own`）、根的起始深度（I4-search 的地上容器是 1）、攤平的 entries（每件：id、格、物品、疊數、**holder 的真 id**）。
- **一個走訪**：`ItemTree::Of(held, items, stacks, root)` 照 `HeldItems` 前序讀一次，之後所有查詢（`Find`、`In(holder, slot)`、`ChildrenOf`、`DepthOf`、`HeightOf`、`Within`、`Take`、`Graft`、`PlacesInOrder`）都在它上面，不再各自遞迴。`HeldEntries`、`HeldHeight`、`OwnTree`／`HeldTree` 拿掉；`RoundStacks` 改成在 `PlacesInOrder` 上一次走完。
- **一種深度慣例**：根 0；放在根的格裡的件 1；`DepthOf(holder) + HeightOf(item) <= kMaxCarriedDepth` 是唯一的不等式。`HeldPlace::depth` 改存「holder 的深度」，`PlanPickup` 與 `CheckPlace` 用同一式。`kMaxCarriedDepth` 的意義（「最上層是 1」）不變。
- **沒有哨兵**：`in` 一律是 holder 的 EntityId（根就是根的 id）。子樹接到另一棵樹只改最上面那件的 holder 與格（`Graft`），內容不必逐件改寫。`CarriedPlacer`（`src/client/CarriedPlacer.cpp:14-43`）的合成 id 照樣：根用一個保留 id（0 以外），它本來就有自己的編號。

### 4.3 `ActiveItem` 的「換武器」只由 `SwitchWeapons` 寫（#2）

**參考**：Bevy 的狀態機只有一個套用者——任何 System 寫 `NextState<S>`（`bevy_state/src/state/resources.rs:181`），由狀態轉換的 System 取走並套用（`take_next_state`，同檔 218-235；呼叫處 `freely_mutable_state.rs:56`）。本卡照「別人提出、一個人套用」：手上的狀態由 `SwitchWeapons` 單獨決定。

- **拿掉 `LeaveHand`**（`GroundItems.cpp:293-307`）。`MoveItems` 對離開的件只做一件事：武器的換彈停掉（`StopReload`；換彈中的武器一定是手上的那把，所以和現在的條件等價），不碰 `ActiveItem`。`MovePlayers` 查詢的 `Write<ActiveItem>` 改 `Read` 或拿掉。
- **`SwitchWeapons` 加兩條由狀態算出的規則**（兩端都跑，Client 的預測也照它）：
  - (a) 沒在換、手上那格（非 0）沒有武器了 → 開始換到預設武器（`BeginChange(active, 0, now, 0)`）。同一步裡「放下」不用時間（手上沒東西），所以同一步就換好，`readyTick = now + 預設武器的 draw`。
  - (b) 正在換、放下的時間到了、要換到的格沒有武器：原本那格還有武器 → 停在原處（現在的規則，595-597 行）；原本那格也沒有 → 換到預設武器，`since = now`。
- **時間的差別**（第 7.2 節的判定預告）：現在 `LeaveHand` 在丟的那一步 N 就開始換（`since = N`），下一步 N+1 `SwitchWeapons` 完成，`readyTick = N+1+draw`；改後在 N+1 開始也在 N+1 完成，`since = N+1`，**`readyTick` 不變**（還是 `N+1+draw`）。差在 `since` 晚一步。
- **空手撿到武器的自動拔出**（`PickUp` 427-438）也是 `MoveItems` 寫 `ActiveItem`。它不能由狀態算出（「剛撿到」需要一個事件；「空手時第一格有武器就拔」會蓋掉玩家主動收槍），所以要有人把「撿到了」告訴 `SwitchWeapons` → **Q1**。
- **初值**（重生、入場、`PutCarried`）→ **Q2**。

### 4.4 入列只有一條路（#3）

- **`ItemAsked` 改成 `{user, peer, request, op}`**（拿掉 `actor`）。`MoveItems` 收工作時照 `Owner::userId` 找玩家；找不到就是 `NoPlayer`（照現在：不記進紀錄、同一個編號等有玩家後還會做）。`AskItemRequests` 不再找玩家，`ItemRequests.cpp:61-63` 的 `NoPlayer` 拿掉——`NoPlayer` 只剩 `MoveItems` 一處。
- **Local World 掛入列 System**：在 `RegisterItemRequests`（`ItemRequests.cpp:109-136`）裡，Local World 也掛一個讀 `MessageReader<ItemRequest>` 的入列 System（user 取 `LocalUser`，peer 0），和 Match 的 `AskItemRequests` 一樣只入列。兩者都在 Main/Update、`SendItemResults` 之前。
- **Client 只剩一個送出 System**：Solo 的 `AskLocalItemRequests`（`ItemRequestsSent.cpp:88-98`）拿掉，Solo 也用 `SendItemRequests`＋`NoteItemResults`（送 `ItemRequest` 訊息，讀 `ItemRequestResult`）；Sim 多的只有交接（`carried`、`ExchangeOut`），以登記時的選項區分。
- **修訂 3（B5 實作）**：Local 的入列 System（`AskLocalItemRequests`）放在 Main/PostUpdate，不是 Main/Update：Client 的送出在 Main/Update，入列排在它之後，請求就在同一幀入列、下一個固定步執行。`SendItemResults` 原本排在 `AskItemRequests` 之後，是為了讓 `NoPlayer` 的回覆在同一幀送出；`AskItemRequests` 不再回覆之後，這個順序已經沒有用，所以拿掉。
- **修訂 3（B5 實作）**：入列不再查玩家之後，同一個 user 送出已記下的編號時，`MoveItems` 先查紀錄、回記下的結果，再看有沒有玩家。以前 Match 先看有沒有玩家（`AskItemRequests` 回 `NoPlayer`），Local 先查紀錄，兩條路的順序不同；現在兩條路都先查紀錄。這只在「已記下的編號，玩家不在時再送一次」才看得出來；既有判定沒有改，核心 PvP 也沒有差別。
- **時間**：Solo 的入列要和現在一樣落在同一幀（Client 的送出 → World 的入列 → 下一個固定步的 `MoveItems`），所以入列 System 排在 Client 的送出之後（同 Main/Update 加順序，或放 Main/PostUpdate）；B5 用 `[pvp-i4m-drop-solo]` 確認判定不變。Match 的 `NoPlayer` 回覆由「同一幀」變成「下一個固定步」：判定不變（`[pvp-i4m-ask-noplayer]` 等 10 幀），列在第 7.1 節的預期差別。

### 4.5 小型別與拆檔（#8、#11）

- **frame↔fixed 信箱**：遊戲層小型別 `StepQueue<T>`（`Put(T)`、`TakeAll() → std::vector<T>`，內部一個 vector；`kInSummary = false`）。`inbox`（frame → fixed）與 `outbox`（fixed → frame）都用它，寫入與清空只有它一種寫法。放遊戲層、不進 Engine：GYO 目前只有這一處需要（`git grep` 只找到帳本這一組），先不做機制。
- ~~**帳本拆三個 Resource**：`ItemRequestRecord`、`ItemInbox`、`ItemOutbox`；各 System 只宣告自己碰的。~~ **修訂 3 改為**（使用者選 A，HANDOFF `v8-arch-gyo2-1212-483-b5-a-and-systemparam-card`）：帳本仍是一個 Resource `ItemRequestLedger`，內部分成三個有型別的部分：
  - `record`：`ItemRequestRecord`。每個 user 最近 `kItemRequestsKept` 個編號與結果；`Find`／`Keep`／`KeptOf` 公開，存放私有。
  - `inbox`：`StepQueue<ItemAsked>`。
  - `outbox`：`StepQueue<ItemRequestResult>`。
  
  **做不到的點**：原計畫要讓「各 System 只宣告自己碰的」，這一點做不到。原因是 `MoveItems` 原本已有 16 個參數，再多兩個 Resource 就到 18 個，超過 Kernel 的上限 16 個（`SystemTraits.hpp:296`）；Kernel 又沒有參數組合（Bevy 的上限也是 16 個，`bevy_ecs/src/system/function_system.rs:1126`，但它可以用 tuple 或 `#[derive(SystemParam)]` 組合，`system_param.rs:23`、`65`、`2314`）。為了不超過上限，玩家的 `Owner` 併進 `MovePlayers` 查詢，`MoveItems` 剛好 16 個參數。結果是 `AskItemRequests`、`AskLocalItemRequests`、`SendItemResults` 都宣告寫整個帳本，排程看到的衝突比實際碰的多。三個部分的寫法仍然各只有一種（`record` 只經 `Find`／`Keep`，兩個佇列只經 `Put`／`TakeAll`）。之後再拆：見第 10.4 節。
- **拆檔**（名字本卡自己定，第 10.2 節）：
  - `world/GroundItems.*`：地上物品（`GroundBox`、`GroundPose`、`PoseGroundItems`）與 `RegisterGroundItems`（照現在的順序呼叫下面各份的登記：**登記順序不變**，authority 編號與 wire id 不動）。
  - `world/ItemTree.*`：`ItemTree`、`HeldPlace`、`PlacesInOrder`。
  - `world/ItemPlans.*`：`CheckPlace`、`PlanPickup`、`PlanMove`、`ApplyToTree`（純函式，Client 也 include）。
  - `src/world/MoveItems.*`（不公開）：`MoveItems` 與它的套用、`DropPlace`。
  - `world/ItemRequests.*`：照舊放訊息、codec、帳本（修訂 3：一個 Resource，內分三部分）、`StepQueue`。

---

## 5. 別家對照（路徑相對 `~/Code/GitHome`）

| 題 | 參考 | 本卡怎麼用 |
| --- | --- | --- |
| 純規劃再套用 | 本 repo 的 `PlanPickup`；Bevy `Commands`（`bevy_ecs/src/system/commands/mod.rs`）把決定與寫入分到同步點 | `PlanMove` 照 `PlanPickup` 的形；本卡多一層「決定是純函式」，Client 能直接用 |
| 樹的走訪集中 | Bevy `RelationshipQuery`（`bevy_ecs/src/relationship/relationship_query.rs:43、101、118、135`） | 一個 `ItemTree`、一個走訪，其餘查詢在它上面 |
| 深度慣例 | flecs `ecs_get_depth`（`include/flecs.h:3605-3619`、`src/entity.c:2651`）：根 0、往上數 | 照它；Bevy 沒有深度 API（只有往上走），不衝突 |
| 單一套用者 | Bevy `NextState<S>`＋`take_next_state`（`bevy_state/src/state/resources.rs:181、218`；`freely_mutable_state.rs:56`） | `SwitchWeapons` 是 `ActiveItem` 換武器的唯一套用者；Q1 A 的訊息相當於 `NextState` |
| frame↔fixed 的訊息 | 本 repo 帳本的註解（`ItemRequests.hpp:13-14`：重跑的固定步不會再讀一次幀的訊息） | 維持「經 Resource 交接」的做法，只把交接收成一個小型別；不另做 Engine 機制 |

---

## 6. 前提表

| 前提 | 誰定的 | 掛在上面的決定 |
| --- | --- | --- |
| 漏斗的規則與順序不變（拒絕原因、撿的格序、丟的位置） | I4-move 宣告（已核准）、I4-search 修訂 7 | 第 3.2 節；行為不變的判定 |
| `ActiveItem` 換武器由 `SwitchWeapons` 單獨寫 | 使用者（`v8-arch-gyo2-1209-approve-450-merge`，動 S6′） | 第 4.3 節、Q1、Q2 |
| 實作在 I4-death、I4-search 合併之後 | 主會話的任務說明 | 第 2 節 |
| 測試保護機制、不防誤用 | 使用者（記憶 `tests-protect-mechanism-by-layer`） | `PlanMove` 的測試只測規則與套用，不加守衛 |
| 遊戲層重構，不動 Engine | 任務說明；第 4.5 節的判斷（只有一處需要信箱） | `StepQueue` 放遊戲層 |

---

## 7. 行為不變的證據

### 7.1 核心 PvP 改前改後

照 I4-move 的做法：`gyo_object_fps_pvp_core_script`（靜態連結），改前＝B0 merge 後的 gyo2 基點，改後＝每批結束與 PR 最後一次。

- 一般輸出逐位元組相同；`--check` 通過。核心 PvP 的換彈從 `RoundStacks` 拿子彈（`PlacesInOrder` 的格序），所以樹與格序的改動會被它照到。
- `--report` 預期只差：帳本拆成三個 Resource 的名字（若 report 列 Resource）、`MovePlayers` 查詢對 `ActiveItem` 的存取（若 report 列存取）、Local World 多一個入列 System（核心 PvP 若含 Local World）。protocol hash **不變**（訊息與 codec 都沒改）。**其他任何差別＝停**（第 9.2 節）。
- B4 補（使用者 2026-12-12 接受，HANDOFF `v8-arch-gyo2-1212-483-b4-report-accept`）：Q1 A 的決定訊息 `WeaponTaken` 經 authority 登記，三端的 dataset 清單最後各多一行 `message WeaponTaken`。登記排在最後，前面的序號與 digest 不動。B4 之後，`--report` 以 B4 結束時的輸出（`core_b4_report_accepted.txt`）為基準逐位元組比對；一般輸出仍以 B0 為基準。
- Match 的 `NoPlayer` 由同一幀回覆變成下一個固定步回覆（第 4.4 節）：時間差，不改判定。
- 修訂 3（設計審查 2 指出的 B4 邊角，核心 PvP 不受影響）：撿起武器的自動拔出，改在下一步用當時的 `ItemIn::slot` 判斷。同一步撿起又移進容器時，以前會有一小段「換武器中、不能開火」的時間，現在沒有；同一步撿起又移到自己的另一格時，現在從新的那一格拔出（B4 dev_log 已記）。前提：自動拔出只在空手時發生，也就是 `ActiveItem` 在 slot 0、而且不在換武器中（`PvpWorld.cpp:599-603`、`MoveItems.cpp:250-253`）。所以這項差別只出現在「空手撿起，又在同一步移動」的情況；手上已經有武器時，以前和現在都不會自動拔出（HANDOFF `v8-arch-gyo2-1212-483-merge-approval-3-5`）。
- 修訂 3（已知差別，使用者不修，HANDOFF `v8-arch-gyo2-1212-483-swap-same-step-known`）：同一步先把手上的槍移進背包、再把另一把同型槍放進同一格，新那把直接在手上，不用拔槍時間。規則 (a) 只看那格有沒有武器，不看是不是同一把。正常操作和出貨的 Client 都做不到，只有改過的 Client 從 wire 送 Move 才能觸發。第 10.4 節引用〈後續小事〉的那一列。
- 修訂 3（B5 實際結果）：B5 結束時，一般輸出和 B0 逐位元組相同，`--report` 和 `core_b4_report_accepted.txt` 逐位元組相同（`core_b5.txt`、`core_b5_report.txt`）。上面預告的三項都沒有出現：帳本的名字沒變（仍是 `ItemRequestLedger`），report 不列 System 的存取，核心 PvP 也沒有 Local World 的入列。protocol hash 不變，所以 `Revealed` 的 wire 也沒變。

### 7.2 既有測試：判定不改，預告要改的三個

既有測試的判定一律不改；測試的**寫法**會因介面改變而改（`ItemAsked` 沒有 actor → `ItemMatch` 的入列改傳 user；`HeldEntries` → `ItemTree::Of`；移檔後的 include），這些不改判定、照 diff 可查。

照第 4.3 節，下列判定的**觀察時間**要改，各附「改判定的檢證」五點，交使用者核准：

**(1) `[pvp-i4m-s6-draw]`**（`tests/object_fps_pvp/world/ItemRequestTests.cpp:362`）

1. 守的性質：手上的武器被搬走時，預設武器要花完整的 draw 才能用，不是立刻可用。
2. 緩的面：`readyTick == since + 1 + draw` 把 `since` 綁在 `MoveItems` 那一步；改後 `since` 晚一步（`SwitchWeapons` 那一步），式子變成 `readyTick == since + draw`。
3. 緊的面：另加絕對值的判定 `since == 搬走那一步 + 1` 與 `readyTick == 搬走那一步 + 1 + draw`——`readyTick` 的絕對值和現在相同，這條比原本的相對式更緊。
4. 緩的性質由誰守：同測試的 `[pvp-i4m-s6]`（`slot == 0`、`target == 0`、換彈停掉）判定不變；新規則 (a) 另有純的 `SwitchWeapons` 測試。
5. 證據：測試 diff；既有突變 `pvp-i4m-s6-no-draw` 仍由這條 killed。

**(2)、(3) `[ws-pickup-ak]`、`[ws-pickup-change]`**（`tests/object_fps_pvp/world/PickupTests.cpp:995`、`1043-1046`）——只在 **Q1 選 A 或 B** 時要改；選 C 不改。

1. 守的性質：空手撿到武器時，換武器從撿到的那一步開始（`since == picked`），先放下預設武器（hide）再拔出（draw）。
2. 緩的面：現在在撿起的同一步結束時就看到 `target == 2`；改後 `SwitchWeapons` 在下一步才開始，所以觀察往後一步（`PickAt` 之後多跑 1 步再看）。
3. 緊的面：`since == picked` 不變（Q1 A 的訊息帶著撿起的 tick）；另加「撿起那一步結束時 `ActiveItem` 還沒變」與「下一步 `== {0, 2, picked, 0}`」兩條，把新的時間點寫死。
4. 緩的性質由誰守：`[ws-pickup-change]` 後段的 hide＋draw 時刻（`ready == picked + hide + draw`，1049 行起）判定不變——因為 `since` 沒變，完成時刻與現在相同；`[pu-client-change-kept]`（`PickupTests.cpp:620-640`）守 Client 不會看到「換到一半就結束」。
5. 證據：測試 diff；既有突變 `pvp-pickup-holstered-kept` 等撿起相關的突變重跑。

### 7.3 新測試（標籤照檔案原本的 `cpu`）

- `PlanMove` 的純函式測試（不起 World）：每個拒絕原因一例（含 I4-search 的 `NotRevealed`）、搬／疊／拆到空格／拆到疊／丟、子樹深度、正在搜的樹。
- `CheckPlace` 一例對 `PlanPickup` 與 `PlanMove` 給同一答案（同一棵樹、同一格）。
- `ItemTree`：走訪、深度、高度、`Take`／`Graft` 後的子樹不必改寫內容。
- `SwitchWeapons` 新規則 (a)、(b)；Match＋Client：丟下手上武器時 Client 看到的 `ActiveItem` 序列沒有「停在空格」（照 `[pu-client-change-kept]` 的寫法）。
- Solo 經 `ItemRequest` 入列：`[pvp-i4m-drop-solo]` 判定不變；`NoPlayer` 只由 `MoveItems` 產生（Match 與 Local 各一例）。
  - 修訂 3：Local 的那一例做不出來。Local World 在處理第一個請求之前就已經生成本地玩家，所以本地 user 一定有玩家，從外面無法讓 `NoPlayer` 發生。`NoPlayer` 只剩 `MoveItems` 一處，由程式結構保證（入列 System 不再回覆）；Match 的例子 `[pvp-i4m-refuse]`、`[pvp-i4m-noplayer-unkept]`、`[pvp-i4m-ask-noplayer]` 照舊。Local 改測「經 `ItemRequest` 訊息入列、照同樣方式執行、記在本地 user 名下」（`ItemRequestTests.cpp` 的 Local 測試，標籤 `[pvp-i4m-local]`）。

### 7.4 突變（D184：只跑相關的）

- 每批：新突變（`PlanMove` 每個拒絕分支、`CheckPlace` 的順序、`SwitchWeapons` (a)(b)、入列的 user、`StepQueue::TakeAll` 不清空）＋`find` 落在改動範圍的既有突變＋殺它的測試被改的既有突變。
- B1 移檔是純搬移：只跑 `file`／`find` 受影響的（照記憶「純改名批不跑完整重跑」）。
- PR 合併前：背景完整跑一次（#450 時 475 條約 7 小時；加上 I4-death、I4-search 會更多），log 放主 checkout `build/evidence/gyo2-item-funnel-refactor/`。

---

## 8. 測試與 L1

- 本機 `test` preset：`ctest -L "cpu|shader"`，每批一次。
- L1 三平台（linux-x64、windows-x64、macos-arm64）：PR 推送後；`gh run watch --interval 60`，同時只開一個。

---

## 9. 分批、估時、停止條件、模型

一條線、一個 PR（本 draft PR 接著放實作）。每批與它的 dev_log 同一變更提交。

```
item-funnel-refactor
├─ B0  low   ｜merge gyo2（#476、#475 合併後）、重核行號、取核心 PvP 基準
├─ B1  medium｜拆檔（純搬移）＋ mutations.json 的 file／find
├─ B2  high  ｜ItemTree：一個走訪、一種深度、沒有哨兵（#4 #5 #6 前半 #7）
├─ B3  high  ｜PlanMove＋CheckPlace＋ApplyToTree，MoveItems 只套用（#1 #6 後半）
│        └─ 設計審查 1（樹＋計畫的形：I4-ui 要用的介面）
├─ B4  high  ｜SwitchWeapons 單獨寫 ActiveItem（#2、Q1、Q2）
├─ B5  high  ｜入列一條路、StepQueue、帳本拆三（#3 #8 #11）
│        └─ 設計審查 2（整條）
└─ B6  medium｜純淨 Code Review＋修正、完整突變（背景）、L1、dev_log 收尾
```

| 批 | 內容 | 模型／檔位 | 估時 |
| --- | --- | --- | --- |
| B0 | merge、重核第 1、2 節的行號、核心 PvP 改前輸出 | Opus／low | 0.5 h |
| B1 | 拆檔（行為零變化）；`mutations.json` 的 `file`／`find`；只跑受影響的突變 | Opus／medium | 1.5 h |
| B2 | `ItemTree` 與其查詢；`HeldEntries`／`HeldHeight`／`OwnTree`（`HeldTree`）拿掉；`RoundStacks`、`CarriedPlacer`、`GroundView` 改用；`PlanPickup` 去掉預設值 | Opus／high | 3 h |
| B3 | `CheckPlace`、`PlanMove`、`ApplyToTree`；`Carry` 拆成規劃＋套用；純函式測試；設計審查 1 與修正 | Opus／high | 4.5 h |
| B4 | `LeaveHand` 拿掉、`SwitchWeapons` 規則 (a)(b)、Q1 的做法；第 7.2 節的判定改（核准後） | Opus／high | 3 h |
| B5 | `ItemAsked`、入列、Client 送出合一、`StepQueue`、帳本拆三；設計審查 2 與修正 | Opus／high | 3.5 h |
| B6 | 純淨 Code Review 與修正、L1、dev_log；完整突變在背景跑（等待時間不計） | Opus／high（審查）、medium（收尾） | 3 h |
| 合計 | | | **19 h** |

B1 排在最前：移檔越晚，後面每批的 diff 越難讀（記憶「改名類工作排前面」）。B2 在 B3 之前：`PlanMove` 寫在新樹上，不寫兩次。

### 9.1 每批的設計審查

設計審查 Opus／high（子 Agent，唯讀）：給 diff 範圍與本宣告第 4 節，查四件——規則與套用是否真的分開（`PlanMove` 有沒有偷讀 World）、樹是否只剩一種走訪、`ActiveItem` 的寫者是否只剩 `SwitchWeapons`（加 Q2 定的初值寫者）、入列與 `NoPlayer` 是否只剩一處。

### 9.2 停止條件

- 整體超過估時 1.5 倍（28.5 h），或單一問題超過 2 h → 停下回報。
- 核心 PvP 一般輸出出現任何差別，或 `--report`／protocol hash 出現第 7.1 節沒列的差別 → 停。
- 第 7.2 節以外的既有判定必須改才能過 → 停，照五點交使用者，不自己改。
- B0 時發現 #476 或 #475 合併後的形和第 2 節差很多（例如 `Carry` 又多了一棵樹或一種拒絕）→ 先回報、修訂本宣告再動工。

### 9.3 模型／檔位與理由

- 上段（navigator 規則）：B4 動了已核准的 S6′（使用者同意），屬「Architecture 的判斷」；其餘批是重構，但要交出 I4-ui 用的介面。整條按上段處理：不用小模型。
- 實作 Opus／high、設計審查 Opus／high。
- **純淨 Code Review：Opus／high**（`pure-code-reviewer`，prompt 只給 git 範圍）。理由：全部在遊戲層（`games/object_fps_pvp`），沒有 Engine 機制的改動；照 2026-12-09 試行的分法（機制級別或複雜功能用 Fable、遊戲層用 Opus）屬遊戲層。實作者也是 Opus，同模型這件事寫進報告。

---

## 10. 決策點

### 10.1 要使用者決定的

**Q1：空手撿到武器的自動拔出，改成誰告訴 `SwitchWeapons`？**

背景：現在 `MoveItems` 撿起武器時直接 `BeginChange`（`GroundItems.cpp:427-438`）。「剛撿到」是一個事件，不能由狀態算出（第 4.3 節）。

- **A（推薦）訊息**：`MoveItems` 送一則固定步訊息 `WeaponTaken{actor, slot, tick}`；下一步 `SwitchWeapons` 讀到、而且玩家還是空手沒在換、那格還是那把武器時，`BeginChange(slot)`，`since = tick`（撿起那一步）。
  - 機制：相當於 Bevy 的 `NextState`（別人提出、`SwitchWeapons` 套用）。`MoveItems` 只在權威跑，Client 照舊由複製拿到 `ActiveItem`（現在也是）。
  - 代價：撿起那一步結束時 `ActiveItem` 還沒變，晚一步才開始（`since` 不變，所以完成時刻不變）；`[ws-pickup-ak]`、`[ws-pickup-change]` 的觀察往後一步（第 7.2 節）。要在 B4 確認 Kernel 的訊息在固定步之間留得住（`MessageReader` 是游標讀法，`engine/ecs/kernel/include/engine/kernel/Params.hpp:483-505`；保留多久未確認）。
- **B 擴充 `PickupRecord`**：`PickupRecord` 加 `slot`，`SwitchWeapons` 看「`record.tick == now - 1` 且 slot 有武器」。
  - 代價：`PickupRecord` 是複製的元件，codec 與 protocol hash 會變（資料格式）；靠「上一步」的 tick 算術，比訊息脆。
- **C 留在 `MoveItems`**：只把 `LeaveHand` 移走，撿起的自動拔出不動。
  - 代價：`ActiveItem` 仍有兩個寫者，使用者的「單獨寫」只做一半；判定不改。

**Q2：重生、入場時設定 `ActiveItem` 的初值，算不算「寫」？**

背景：除了「換武器」，`RespawnPlayers`（`PvpWorld.cpp:895-896`）、入場生成（1156、1569）、`PutCarried`（`Carried.cpp:155`）都把 `ActiveItem` 設成「第一個有武器的格」。#450 審查的 #2 說的「兩個 System」是 `SwitchWeapons` 與 `MoveItems`，沒有點到這幾處。

- **A（推薦）不動**：「單獨寫」指的是活著時換武器的狀態變化；生成與重生是生命週期的重設，留在做這件事的 System。
  - 別家：Bevy 生成時用 bundle 給初值（`commands.spawn(bundle)`），重設寫在生命週期的 System；`NextState` 的單一套用者只管轉換，不管實體生成。
- **B 也移到 `SwitchWeapons`**：`SwitchWeapons` 看到「剛重生」（`lifeTick == now`）時自己設第一格。
  - 代價：重生在 PostUpdate、`SwitchWeapons` 在下一步的 Update，中間一步的 `ActiveItem` 指著舊的格（I4-death 之後東西已經在屍體上）；入場生成時必須先有一個值（元件要先存在），初值還是生成的人給。

**決定紀錄**

- 2026-12-10 使用者（主會話轉，HANDOFF `v8-arch-gyo2-1210-approve-483-start`）。**原話**：「核准，照建議」（回答主會話的「#483 重構卡：核准動工，並選 Q1、Q2（推薦都選 A）」）。→ 動工前核准，範圍＝修訂 1（`ba98cd12d`）全部：九項、第 7.2 節的三個判定（`[pvp-i4m-s6-draw]`；因為 Q1 選 A，另有 `[ws-pickup-ak]`、`[ws-pickup-change]`）、估時 19 h（28.5 h 停）、實作／設計審查／純淨 Code Review 都用 Opus／high。**Q1＝A**（訊息 `WeaponTaken`，`SwitchWeapons` 照它開始換，`since` 是撿起那一步）；**Q2＝A**（重生、入場、`PutCarried` 設初值的地方不動）。先後照第 2 節。

### 10.2 本卡自己判的（隨本份核准）

1. 拆檔的檔名與歸屬（第 4.5 節）；`RegisterGroundItems` 仍是唯一入口、登記順序不變。
2. 深度慣例照 flecs（根 0）；`kMaxCarriedDepth` 的意義不變。
3. `HeldEntry::in` 改存真的 holder id；`CarriedPlacer` 的根用保留 id。
4. `StepQueue` 放遊戲層、不做 Engine 機制（只有一處需要）。
5. ~~帳本拆成三個 Resource（不是一個 Resource 裡三個私有成員）：讓每個 System 只宣告自己碰的。~~ 修訂 3：做不到，改由使用者決定（第 4.5 節、第 10.4 節）。
6. `dropAsked` 不改成信箱：它是一步一次的按鍵鎖存，不是佇列；I4-ui 加 op 佇列時再看。
7. `SwitchWeapons` 規則 (b) 換到預設武器時 `since = now`（新的換武器從這一步開始）。
8. 純淨 Code Review 用 Opus（第 9.3 節）。
9. 存檔與 wire 的 `CarriedItem` 清單的走訪與深度檢查不在本卡（第 3.2 節）。

### 10.3 要轉給其他卡的（主會話轉）

- I4-ui #474：第 2 節「等本卡的」三件介面；I4-ui 宣告第 4 節「讀法同 `GroundView` 的 `HeldEntries`」要改成 `ItemTree::Of`（本卡合併後）。
- 卡 1 #473：先走、不等本卡（主會話判，`v8-arch-gyo2-1210-card1-before-refactor`）；本卡動工時 merge gyo2 吸收它在 `ClientWorld.cpp` 的改動（第 2 節）。卡 1 不需要改什麼。
- I4-death #476、I4-search #475：不需要它們改什麼；請兩卡合併時通知（主會話轉即可）。

### 10.4 待開卡清單（修訂 3）

| 項目 | 觸發條件 | 決定 |
| --- | --- | --- |
| 防作弊：同一步換同型槍跳過拔槍時間（B4 帶進的已知差別，設計審查 2 找到）。記在批次表〈後續小事〉的同名一列，本份只引用 | 開「Match 不信任 Client 輸入（防作弊）」的卡時 | HANDOFF `v8-arch-gyo2-1212-483-swap-same-step-known`，使用者不修 |
| 帳本拆成三個 Resource（`ItemRequestRecord`、`StepQueue<ItemAsked>`、`StepQueue<ItemRequestResult>`），`MoveItems` 簽名整理（用參數組合把相關的參數收在一起） | 「任務卡」Kernel SystemParam 打包（照 Bevy 的 tuple、具名 struct、`ParamSet` 三種方式）合併後 | HANDOFF `v8-arch-gyo2-1212-483-b5-a-and-systemparam-card`，使用者原話「A＋之後拆，轉給主會話」 |
| 物品套用 executor 重構：純淨 Code Review #2、#4、#5，併入小項 #7、#9、#10、#13、#14、#15（合併前核准頁第 5 節）。記在 feature-lines.zh-Hant.md 背包線的「待開卡：物品套用 executor 重構」一列，本份只引用 | #506 合併後，而且本卡已合併；#5 的修法等研究卡 local_83da49c2 的結論 | HANDOFF `v8-arch-gyo2-1212-483-merge-approval-3-5`，使用者原話「開重構待開卡」 |

參考（設計審查 2 的建議，不是決定）：`MoveItems` 的 16 個參數裡，13 個是物品移動本身（同一步的順序與當步的變更），帳本、`MatchInfo`、`Tick` 加上 `Owner` 是請求的生命週期（查重、記錄、回覆、三道關）。審查者建議那張卡先用參數組合收成三組，例如樹的讀寫、效果、請求，再判要不要把生命週期拆成獨立的 System。拆的時候要守住兩件事：同一批重複的編號要看到稍早記下的結果；`NoPlayer` 不記進紀錄。

---

## 11. 沒查到、未確認的

- #450 審查者的原始輸出沒有留存；「六種走訪」「五種深度慣例」是本卡照現在的程式數的（第 1 節），和審查者原本數的可能不完全同一組。
- Kernel 訊息在固定步之間保留多久（Q1 A 要用）：只讀了 `MessageReader` 的游標讀法，保留策略未查，B4 開工時先確認。
- `--report` 是否列出 Resource 名與查詢存取：未跑，B0 取基準時確認，第 7.1 節的預期差別照實際改。
- Client 預測 `SwitchWeapons` 規則 (a) 時，`ItemIn`（不回滾）與 `ActiveItem`（回滾）是否在同一個快照到達：推定同一個；第 7.3 節的 Match＋Client 測試會看到。
- `CarriedItem` 那一側（存檔、wire）的深度寫法 `depth >= kMax`（`Save.cpp:108`）與 `depth > kMax`（`CarriedWire.cpp:71`）是否一致：沒有驗證，不在範圍；需要時另開。
