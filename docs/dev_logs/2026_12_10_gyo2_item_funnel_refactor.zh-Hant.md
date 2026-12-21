<!-- batch: 2026_12_10_gyo2_item_funnel_refactor -->
# 2026-12-10 物品漏斗的整理：事前宣告（`v8-arch-gyo2-item-funnel-refactor`）

Owner：Object_FPS_PVP（GYO2 主會話開的 #450 重構卡）。分支 `claude/gyo2-item-funnel-refactor-28935b`（開向 `gyo2`，draft PR）。模型／檔位：宣告 Opus 5.5／high。

## 為什麼

#450（背包 I4-move）合併時，使用者決定把純淨 Code Review 的建議 #1、#3～#6、#8、#11，加上 #2「`ActiveItem` 改由 `SwitchWeapons` 單獨寫」集中成一張重構卡，在 I4-ui 之前做（HANDOFF `v8-arch-gyo2-1209-approve-450-merge`，原話「#450 照建議，合併，轉給主會話」）。「記下、不改」的 #7（`PlanPickup` 的 `height = 1` 預設值）也一起拿掉。

## 本次（宣告，未實作）

宣告：[item-funnel-refactor-declaration.zh-Hant.md](../architecture/target/v2/item-funnel-refactor-declaration.zh-Hant.md)（修訂 2）。

- 讀 gyo2 `59cfd3e87` 的漏斗（`GroundItems.*`、`ItemRequests.*`、`Wielding.hpp`、`PvpWorld.cpp` 的 `SwitchWeapons`、Client 的 `ItemRequestsSent.*`、`GroundView.cpp`、`CarriedPlacer.cpp`），逐項對照：九項都還成立，行號在宣告第 1 節。審查者的原始輸出沒有留存，「六種走訪」「五種深度慣例」是照程式重新數的。
- 讀並行卡的分支（只讀）：I4-search 把 `OwnTree` 改成 `HeldTree`、`Carry` 加第二棵樹與 `NotRevealed`，正好是 `PlanMove` 要吸收的形；I4-death 加 `ItemMoveSet`、`DropPlace` 改用 `GroundUnder`。所以實作排在兩卡都合併之後（宣告第 2 節）。
- 別家對照：Bevy `RelationshipQuery`（樹的走訪集中）、flecs `ecs_get_depth`（根 0 的深度慣例）、Bevy `NextState`＋`take_next_state`（單一套用者）、Bevy `Commands`。
- 預告要改的判定三個（`[pvp-i4m-s6-draw]`；Q1 選 A 或 B 時另有 `[ws-pickup-ak]`、`[ws-pickup-change]`），五點在宣告第 7.2 節。
- 修訂 1：主會話判卡 1 #473 先走、不等本卡（`v8-arch-gyo2-1210-card1-before-refactor`），本卡動工時 merge gyo2 吸收它在 `ClientWorld.cpp` 的改動。
- 要使用者決定：Q1（空手撿到武器的自動拔出改由誰告訴 `SwitchWeapons`，推薦 A 訊息）、Q2（重生與入場設 `ActiveItem` 初值算不算「寫」，推薦 A 不動）。
- 動工前核准（2026-12-10，`v8-arch-gyo2-1210-approve-483-start`，使用者原話「核准，照建議」）：範圍是修訂 1 全部，Q1＝A、Q2＝A。

## 驗證

宣告階段沒有改程式。B0 的建置與測試見下面 B0 一節。

## B0（2026-12-11）：merge gyo2、重核行號、核心 PvP 基準

主會話通知 #475、#476（`5306448d2`）都已合併（HANDOFF `v8-arch-gyo2-1211-refactor-450-start`）。`git merge origin/gyo2`（`dda1308d4`）→ `e7dc8a56d`，沒有衝突。之後主會話通知卡 1 焦點卡 #473 已合併（`5c2293bbd`），以它之後的 gyo2 為準再 merge 一次（`ffed5c8c2`）→ `6187f497c`，也沒有衝突；基準在這個點上重取。模型／檔位 Opus 5.5／low（重核行號用 high 讀）。

### 重核第 1 節（gyo2 `ffed5c8c2`，路徑以 `games/object_fps_pvp/` 起算）

九項都還成立。I4-search 合併後的形和宣告第 2 節預期的一致（`HeldTree`、`ItemAccess{Own, Revealed, Unrevealed, None}`、`NotRevealed`、`Place`／`Take`），沒有「差很多」的情形，不停。新行號：

| # | 現在在哪裡 |
| --- | --- |
| 1 | `Carry`：`src/world/GroundItems.cpp:379-470`（檢查與寫 ECS 交錯，現在多了第二棵樹與 `Revealed` 的寫入）；`PlanPickup` 73-130；`PickUp` 473-532 |
| 2 | `SwitchWeapons` `src/world/PvpWorld.cpp:576-604`；`LeaveHand` `GroundItems.cpp:321-335`（`Carry` 的 Drop 413、Move 438 呼叫）；`PickUp` 的空手自動拔出 517-527；`BeginChange` `src/world/Wielding.hpp:74-79`。初值寫者（Q2＝A 不動）：`PvpWorld.cpp:897`、`1169`、`1637`，`Carried.cpp:140` |
| 3 | `SendItemRequests` `src/client/ItemRequestsSent.cpp:54-78`；`AskLocalItemRequests` 88-98（95 直接 `inbox.push_back`）；`AskItemRequests` `src/world/ItemRequests.cpp:51-68`；`NoPlayer`：`ItemRequests.cpp:62` 與 `GroundItems.cpp:568-570`。登記：`ItemRequestsSent.cpp:107`（Sim）、`126`（Solo），`ClientWorld.cpp:3421`、`3462` 呼叫 |
| 4 | `HeldEntries` `include/object_fps_pvp/world/GroundItems.hpp:110-127`；`HeldHeight` 130-138；`PlacesInOrder` `GroundItems.cpp:45-71`（多了帶 `own` 的多載）；`HeldTree::HeightOf`／`Take`／`DepthOf`／`Within` 173-245；`RoundStacks` `Wielding.hpp:84-97`。**新增的同類**：`SearchOrderOf`（`src/world/Search.cpp:42-54`，和 `RoundStacks` 一樣在 `PlacesInOrder` 的結果上再找一次）、`Search.cpp:93` 與 `SearchedTree`（`GroundItems.cpp:300-309`）的 `HeldEntries`。B2 一起改用 `ItemTree` |
| 5 | ① `HeldPlace::depth`（hpp 63-68，`PlacesInOrder` 從 2 數容器，cpp 70）；② `HeldEntries` 的 depth（hpp 114）；③ `HeldHeight`（hpp 132-138）；④ `HeldTree::DepthOf`（cpp 207-211，現在帶 `depth_`：玩家 0、地上容器 1），判定 `DepthOf + HeightOf > kMax`（425）；⑤ `PlanPickup`：`place.depth + height - 1 > kMax`（81） |
| 6 | 哨兵：`HeldEntry::in` 的 0（hpp 50-59），`HeldTree::InOf`／`HolderOf`（cpp 188-189）、`PickUp` 的 `if (inside.in == 0) inside.in = target`（513）、`Place` 的 `into.InOf(holder)`（362、367）。兩種編碼：`PlanPickup` 的 `free`（cpp 80-84）與 `Carry` 的 `NoSuchSlot → WrongKind → Cycle → TooDeep → BadCount → NotRevealed → SlotTaken`（421-433） |
| 7 | `GroundItems.hpp:101-102`；不傳的是 `src/client/GroundView.cpp:79` |
| 8 | `inbox`／`outbox`：寫入 `ItemRequests.cpp:62、65`、`ItemRequestsSent.cpp:95`、`GroundItems.cpp:561、580、582`；讀取 `GroundItems.cpp:552`（`std::exchange`）、`ItemRequests.cpp:72-74`（`clear`） |
| 11 | `ItemRequestLedger` `include/object_fps_pvp/world/ItemRequests.hpp:115-128`；`GroundItems.*` 仍混著地上物品、持有樹、規劃、`MoveItems`、`DropPlace` |

第 7.2 節的判定位置：`[pvp-i4m-s6-draw]` `tests/object_fps_pvp/world/ItemRequestTests.cpp:281`（判定 297）；`[ws-pickup-ak]` `PickupTests.cpp:1005`（1015）；`[ws-pickup-change]` `PickupTests.cpp:1052`（1064-1066，`ready` 1069）；`[pu-client-change-kept]` `PickupTests.cpp:609-641`。測試的入列：`ItemTestSupport.hpp:64`（`ItemMatch`）、`ItemRequestTests.cpp:486、552`。

### 卡 1 焦點卡 #473（已合併 `5c2293bbd`）和本卡的重疊

第二次 merge 帶進來的、在本卡範圍附近的改動（`git diff e7dc8a56d 6187f497c`）：本卡的 world 檔（`GroundItems.*`、`ItemRequests.*`、`Wielding.hpp`、`Search.*`、`Carried.*`）與 `ItemRequestsSent.cpp`、`CarriedPlacer.cpp` 都沒變。和本卡會碰的地方：

- `src/client/GroundView.cpp`：卡 1 改 `PromptPickups`（35-53）與 `GroundItemsOf` 的 `shown.item`／`shown.name`（67-68）；本卡改 79 行（`PlanPickup` 補高度、讀法換 `ItemTree`）。已合併，之後由本卡在它上面改，不會衝突。
- `src/client/ClientWorld.cpp`：卡 1 改很多處，但不碰登記呼叫（現 3421、3462）與 `StepInputOf`（現 740）。Sim／Solo 的登記函式現在在 `ItemRequestsSent.cpp`，本卡預計不改 `ClientWorld.cpp`。
- `include/object_fps_pvp/sim/ItemDefinition.hpp`：卡 1 把 `GroundLook` 改名 `GroundShape`（拿掉 `color`）、加 `name`；本卡只讀 `ground.size`、`container`、`slots`、`stack`，不碰。
- `docs/mutations.json`：卡 1 的條目已在 gyo2；本卡 B1 改 `GroundItems.cpp` 那些條目的 `file`／`find` 時照現在的檔改。
- `PvpWorld.cpp`（卡 1 只在 `LoadItems` 加一行，1866 附近；`SwitchWeapons` 與初值寫者的行號不變）、`Rules.cpp` 的 digest 標籤（現 `rules/14`；本卡不改規則資料，不動它）、`ContentHash.*`、`ui/lines.json`、`UiLines`、`InventoryTests.cpp`、`RuleLayerTests.cpp`：不重疊。

### 核心 PvP 改前基準

`gyo_object_fps_pvp_core_script`（`test` preset，本機 Intel Mac），輸出在主 checkout `build/evidence/gyo2-item-funnel-refactor/`：

- 一般輸出 `core_before.txt`：exit 0，`res` 16868 行。
- `--report --check` `core_before_report.txt`：exit 0，protocol `9b164f167dd51f9c`。
- 兩次 merge 的點（`e7dc8a56d`、`6187f497c`）各取一次，`res` 行數與 protocol 相同；留下的是 `6187f497c` 的。
- 第 11 節的未確認項查到了：`--report` 只列複製的 component／resource（`r MatchInfo`）／訊息與「寫決策資料的 System」（`dataset system`），**不列 `ItemRequestLedger`、也不列查詢的存取**。所以第 7.1 節預期的「帳本改名、`ActiveItem` 存取」不會出現在 report；入列 System 不寫決策資料，也不會出現。改後的 `--report` 預期**完全相同**；出現任何差別就照第 9.2 節停。

### ctest（`6187f497c`，`-L "cpu|shader" -j4`）

315/318 通過；3 個逾時：`gyo_os_tests`、`os.wake_fallback`、`object_fps_pvp.world`（`b0_ctest.log`）。單獨重跑（`-j1`，`b0_ctest_rerun.log`）：`os.wake_fallback` 43 秒、`object_fps_pvp.world` 61 秒，都通過；`gyo_os_tests` 仍在 60 秒上限逾時，不設上限直接跑是 88/88 通過、96.5 秒。所以是這台 Intel Mac 在 60 秒上限內跑不完，不是失敗；本卡沒有改 Engine OS。之後每批照這個基準比。

### Kernel 訊息的保留（第 11 節，Q1 A 要用）

`World::TrimMessages`（`engine/ecs/kernel/src/World.cpp:1548-1560`）只剪掉每個讀者的游標都讀過的紀錄；緩衝滿時才丟最舊的（`DroppedMessages`）。所以 `MoveItems`（PostUpdate）送的 `WeaponTaken` 會留到下一步 `SwitchWeapons`（Update）讀。Client 不跑 `MoveItems`、不會有這則訊息，照舊由複製拿到 `ActiveItem`。

### 批次表〈後續小事〉交給本卡的三列（主會話 2026-12-11 問）

| 列 | 項 | 處理 |
| --- | --- | --- |
| 158 | 焦點卡 (2) 註冊與 `WriteCard` 搬成自己的單元 | **不做**：本卡不碰焦點卡（`GroundView.cpp` 只改 `PlanPickup` 那一行）。交 I4-ui（它動焦點卡） |
| 158 | 焦點卡 (3) lines 的 `{{ }}` 跳脫與 gyo.ui Compose 對齊 | **不做**：文字組字，和物品漏斗無關。交 I4-ui 或動組字的卡 |
| 160 | held tree 獨立成最下層 | **已在範圍**（B1 拆檔、B2 `ItemTree`）；Search 的 `SearchOrderOf`、`HeldEntries` 一起換 |
| 160 | `Carry` 拆開 | **已在範圍**（B3 `PlanMove`） |
| 160 | `Revealed` 具名 struct | **提議併進 B3**（`Carry` 寫它）：pair 換成具名的 `{holder, item}`，codec 照同順序寫同兩個欄，wire 位元組與 protocol hash 不變（變了就停）。約 +0.5 h。是範圍擴大，等使用者決定 |
| 160 | player bundle 的單一出處 | **不做**：審查原文就說「另開」；牽動所有玩家 component、兩個生成點（`PvpWorld.cpp:1169`、`1637`）與四個測試 fixture。建議和下一列的 `CorpseMatch` 併成一張卡 |
| 162 | Client 畫面交換拆檔、`PoseCharacters` 產出「要畫的身體」 | **不做**：Client 畫面，不是漏斗；`ClientWorld.cpp` 又是 #473 大改的檔。交下次動 Client 畫面交換的卡 |
| 162 | `CorpseMatch` 改用 `PlayedMatch` | **不做**：測試 fixture 的整理，和 player bundle 同一類，建議併同一張卡 |

## B1（2026-12-11）：拆檔（純搬移）

模型／檔位 Opus 5.5／medium。行為零變化：只搬程式、改 include 與 `mutations.json` 的 `file`。

| 新檔 | 從哪裡搬來 |
| --- | --- |
| `include/object_fps_pvp/world/ItemTree.hpp` | `GroundItems.hpp` 的 `HeldEntry`、`HeldPlace`、`PlacesInOrder` 宣告、`PickupHeldQuery`／`PickupInQuery`、`HeldEntries`、`HeldHeight` |
| `src/world/ItemTree.cpp` | `GroundItems.cpp` 的 `PlacesInOrder`（兩個多載） |
| `include/object_fps_pvp/world/ItemPlans.hpp` | `GroundItems.hpp` 的 `PickupRefusal`、`PickupPlan`、`PlanPickup` 宣告 |
| `src/world/ItemPlans.cpp` | `GroundItems.cpp` 的 `PlanPickup` |
| `src/world/MoveItems.hpp`／`.cpp`（不公開） | `GroundItems.cpp` 匿名 namespace 裡 `HeldTree` 到 `MoveItems` 的全部（含 `DropPlace`）；登記抽成 `RegisterMoveItems`（`ItemMoveSet` 的 `Set` 與 `MoveItems` 的 `AddSystem`，原樣） |
| `src/world/GroundDerived.hpp`（不公開） | `GroundDerived` 與 `TakeGroundDerived`（`PoseGroundItems` 與 `PickUp` 共用） |

- `GroundItems.*` 只留 `GroundBox`、`GroundPose`、`ItemMoveSet`、`PoseGroundItems`、`RegisterGroundItems`。`RegisterGroundItems` 仍是唯一入口，順序不變：`RegisterItemRequests` → `PoseGroundItems` → `RegisterMoveItems`。
- 第 4.5 節列的 `CheckPlace`、`PlanMove`、`ApplyToTree`、`ItemTree` 本體分別在 B2、B3 才寫，B1 只把現有的東西放進這些檔。
- include 照「用什麼就 include 什麼」改：`Search.hpp`、`Wielding.hpp` 改 include `ItemTree.hpp`；`CarriedPlacer.hpp`、`Merchants.hpp`、`GroundView.cpp`、`Stash.cpp`、`MerchantTests.cpp`、`PickupTests.cpp` 改 include 或補 include `ItemPlans.hpp`。`Search.hpp` 原本借用 `GroundItems.hpp` 的 `O` 別名，改寫全名。依賴方向變成 `ItemTree` ← `ItemPlans` ← `MoveItems`，`Search` 只依賴 `ItemTree`（#475 純淨 Code Review 指出的 GroundItems 與 Search 互相依賴，這裡斷開）。
- `mutations.json`：42 條原本指 `GroundItems.*` 的，41 條改 `file`（`MoveItems.cpp` 36、`ItemPlans.cpp` 3、`ItemTree.cpp` 1、`ItemTree.hpp` 1），1 條留在 `GroundItems.cpp`；`find` 一字未改。全部 1092 條的 `find` 都在各自檔裡恰好出現一次（腳本檢查）。
- 守衛與腳本沒有用目錄 glob 指這些檔（`git grep`）。`Fixtures.cpp:253` 的註解改指 `world/MoveItems.cpp`。

### 驗證

- 建置（`test` preset，`-k 0`）：沒有錯誤與警告。
- 核心 PvP：一般輸出與 `--report --check` 都和 B0 基準**逐位元組相同**（`core_b1.txt`、`core_b1_report.txt`）。
- `ctest -L "cpu|shader" -j4`：318/318（`b1_ctest.log`；這次沒有逾時）。
- 突變（D184：純搬檔批只跑 `file` 變了的）：41/41 killed（`b1_mut.log`）。

## B2（2026-12-11）：`ItemTree`（一個走訪、一種深度、沒有哨兵）

模型／檔位 Opus 5.5／high。處理純淨 Code Review 的 #4、#5、#6 前半與 #7。

| 改了什麼 | 前 | 後 |
| --- | --- | --- |
| 走訪 | `HeldEntries`（列出）、`HeldHeight`（高度）、`PlacesInOrder`（位置）各走一次 `HeldItems`；`MoveItems.cpp` 的 `HeldTree` 再包一層 | `ItemTree::Of` 走一次，`Places`／`InPlaceOrder`／`DepthOf`／`HeightOf`／`Within` 都讀同一份 `entries_`；`HeldTree` 拿掉 |
| `HeldEntry::in` | 根上的件寫 `0`（哨兵），`HeldTree::InOf` 在 0 與真 id 之間換 | 一律寫 holder 的真 id，根也一樣 |
| 深度 | `PlacesInOrder` 的 depth 是「放進這格的件的深度」，從 1 起；地上容器另算相對深度 | flecs 式：根的深度給定（玩家 0、地上容器 1），`HeldPlace::depth` 存 holder 的深度；判定一律 `DepthOf(holder) + HeightOf(item) <= kMaxCarriedDepth` |
| 跨樹移動 | 子樹的件逐件改 `in`（哨兵要換） | `Take` 取出（件在前）、`Graft` 接上：只改最上面那件的 holder 與 slot，裡面的件不必改寫 |
| `PlanPickup` | `(rules, span<const HeldEntry>, item, count, height = 1)` | `(rules, const ItemTree&, item, count, height)`，height 沒有預設值（#7） |

- 呼叫端全部改讀 `ItemTree`：`MoveItems.cpp`（`PickUp` 的子樹也用 `Graft` 接上）、`Search.cpp`（`SearchOrderOf(rules, tree)`）、`Wielding.hpp`（`RoundStacks`）、`GroundView.cpp`、`CarriedPlacer.*`（沒有 Kernel 實體，根用 `kRoot = EntityId 最大值`）。
- `GroundView` 的「放得下」：height 改成照地上那件的樹算（`lying.HeightOf(id)`），包含翻給自己看的內容。這是 #7 要的修正；之前一律當 1。

### 宣告第 7.2 節「介面改變導致寫法改變」（判定沒變）

| 測試 | 前 | 後 |
| --- | --- | --- |
| `PickupTests` 三個 `PlanPickup` 的 TEST_CASE | `PlanPickup(rules, entries, item, count)` | 測試自己的根 `kWearer`，`Worn(rules, entries)` 建 `ItemTree` 傳入；height 明寫 `1`（原本吃預設值，同值） |
| 同上 | `HeldEntry{id, slot, item, count}`（根上的件 `in` 省略＝0） | 明寫 `in = kWearer` |
| 同上 | `plan.into == 0` | `plan.into == kWearer` |
| `[i4m-places]` | `places[6].in == 0 … depth == 1`、`places[7].in == kPack … depth == 2` | `places[6].holder == kWearer … depth == 0`、`places[7].holder == kPack … depth == 1`（depth 改存 holder 的深度，同一個位置差 1） |

斷言的對象（哪個位置、哪個 holder、哪一格、排在第幾）都沒變；`[i4m-plan-depth]` 的深度鏈（上限 8、height 1／2）一字未改仍然通過。

### 行為上的差別（都在不正常資料或極端深度，核心 PvP 不受影響）

1. 搜地上容器的順序：`Places` 用絕對深度（地上容器是 1），所以地上容器裡巢狀到第 8 層的容器，它的格子不再列入搜的順序（以前地上容器另算相對深度，多列一層）。那一層的件本來就撿不起來（撿起來會超過 `kMaxCarriedDepth`），所以搜的範圍和撿得到的範圍現在一致。
2. `HeightOf` 只算樹裡有的件；`HeldHeight` 直接讀 `HeldItems`，會把沒有 `Item` 或 `ItemIn` 的件也算進去。差別只在這種不正常資料。

### 這批抓到的錯

`Wielding.hpp` 第一版寫成 `for (const HeldEntry* entry : ItemTree::Of(...).InPlaceOrder())`：暫時的 `ItemTree` 在迴圈開始前就解構，指標懸空（C++20 的 range-for 只延長最外層回傳值的壽命）。單元測試沒抓到，核心 PvP 比對抓到（`lone` 在 t=260 換彈讀到垃圾，`held=0,259,356` 變成 `0,259,0`，`--report --check` 報「did not go through reload」）。改成先把樹存進區域變數。其他呼叫端用 `git grep` 查過，沒有同樣的寫法。

### 突變

- 15 條既有突變的 `find` 對不上新程式，改成在新程式上做同一個變異（`what` 與 `expect` 不變）：`pvp-reload-caliber-ignored`、`pvp-reload-held-order`、`pu-merge-no-cap`、`pu-merge-by-caliber`、`pu-prompt-fits-ignored`、`mc-give-unseen-stacks`、`mc-give-contents-dropped`、`pvp-i4m-no-ledger`、`pvp-i4m-place-order`、`pvp-i4m-plan-flat`、`pvp-i4m-wield-in-pack`、`pvp-i4s-order`、`pvp-i4s-take-unrevealed`、`pvp-i4s-put-unrevealed`、`pvp-i4s-put-on-unrevealed`。
- 新增 5 條（新測試 `ItemTreeTests.cpp` 與深度判定）：`i4t-depth-root-zero`（根深度不照給定的）、`i4t-graft-keeps-holder`（`Graft` 不改最上面那件的 holder）、`i4t-of-root-sentinel`（根上的件又寫回 0）、`i4t-place-item-depth`（位置存件的深度而不是 holder 的）、`i4t-plan-depth-strict`（深度判定差一）。
- 全部 1097 條的 `find` 在各自檔裡恰好出現一次（腳本檢查）。

### 驗證

- 建置（`test` preset，`-k 0`）：沒有錯誤與警告。
- 新測試 `ItemTreeTests.cpp` 兩個 TEST_CASE：`Of` 走訪（真 holder、深度從給定的根深度起算、高度、`Within`、`Places` 的 depth、`InPlaceOrder`、地上容器根深度 1），以及 `Take`／`Graft`（件在前、只改最上面那件、裡面的件原樣）。
- 核心 PvP：一般輸出與 `--report --check` 都和 B0 基準**逐位元組相同**（`core_b2.txt`、`core_b2_report.txt`）。
- `ctest -L "cpu|shader" -j4`：318/318（`b2_ctest.log`）。
- 突變（D184：新增、`find` 落在改過的檔、殺它的測試被改）：69/69 killed（`b2_mutations.log`、`b2_mutations_rerun.log`）。第一輪 67/69：`i4t-graft-keeps-holder`、`i4t-of-root-sentinel` 逾時（突變後的樹有找不到的 holder，後面的 `DepthOf` 對 `nullptr` 解參照而卡住）。新測試的那三處斷言改成 `REQUIRE_MESSAGE`，判定失敗就停在那個 TEST_CASE，重跑 2/2 killed，兩個 TEST_CASE 仍通過。逾時不算 killed。

## B3（2026-12-11）：`CheckPlace`＋`PlanMove`＋`ApplyToTree`，`MoveItems` 只套用

模型／檔位 Opus 5.5／high。處理純淨 Code Review 的 #1、#6 後半。

| 改了什麼 | 前 | 後 |
| --- | --- | --- |
| 「能不能放進某格」 | `Carry` 裡五個 if，`PlanPickup` 的 `free` 另寫一份 | `CheckPlace(rules, tree, Placing, holder, slot)` 依序回第一個 `PlaceProblem`（`NoSuchSlot`→`WrongKind`→`Cycle`→`TooDeep`→`Taken`）；`PlanPickup` 的 `free` 就是「`CheckPlace` 沒有問題」 |
| 規則 | `MoveItems.cpp` 的 `Carry` 邊判定邊寫指令、邊改樹 | `PlanMove(rules, MoveReach, op) → MoveDecision`（`NotHeld`／`ItemRefusal`／`MovePlan`），純函式，不讀 World |
| 套到樹上 | `Place`、`Merge`、`SetCount` 散在 `Carry` 各分支 | `ApplyToTree(plan, from, into, made)`，回傳新加入 `into` 的件（給 `Revealed` 用） |
| `MoveItems` 的 `Carry` | 判定＋套用 | 只剩 World 才知道的：`Gone`／`OutOfReach` 的分辨、當步撿起的件不能丟、丟的射線；然後寫指令 → `ApplyToTree` → 從樹讀數量 → `Revealed` → `LeaveHand` |
| 當步的變更 | `MoveStep` 的 `taken`／`removed`／`made`／`counts` 四個欄位，各處自己改 | `StepChanges`（`Count`、`Remove`），`MoveStep::changes` |

### 和宣告第 4.1 節草圖的差別

| 草圖 | 實作 | 理由 |
| --- | --- | --- |
| `MovePlan{refused, effect, left}`，「不在」放在 `refused` 裡 | `MoveDecision = variant<NotHeld, ItemRefusal, MovePlan>` | 設計審查 1 S2：「不在」和「拒絕」同時有值的狀態寫不出來 |
| `MoveReach{own, searched*, revealed*}` | `MoveReach{own, optional<SearchedReach{tree, revealed}>}` | 設計審查 1 S3：有搜的樹卻沒有 `Revealed` 的狀態寫不出來（Client 預覽不會因此解參照 null） |
| `Merge{…, emptied}` 與 `SplitMerge` 兩種 | 一種 `MoveCount{from, onto, count}` | 套到樹上做的事一樣；疊到 0 就離開樹，由 `ApplyToTree` 決定，不另帶 `emptied` |
| （沒寫） | `MovePlan::from`／`into` 是 `Reached::Own`／`Searched` | 呼叫端要知道計畫的兩端在哪棵樹 |
| `CheckPlace(rules, tree, item, holder, slot)` | `Placing{item, id, height}` | `Cycle` 要件的 id、`TooDeep` 要件的高度；地上的件沒有 id（`nullopt`） |

拒絕的順序和之前完全相同（設計審查 1 逐步對照 `565a73316` 的 `Carry`）：`Cycle` 拿掉了 `&into == &source` 的條件，結果不變，因為另一棵樹的件不可能在 `Within` 的路上。

### 設計審查 1（Opus／high，唯讀子 Agent）

範圍 `565a73316` 到工作樹，四件檢查：(1) 規則與套用分開、(2) 樹只有一種走訪、(3) 拒絕順序不變、(4) 計畫的形適合 I4-ui 的預覽。四件都通過，沒有 blocker。

| 編號 | 指出 | 處理 |
| --- | --- | --- |
| S1 should | `Carry` 自己再算一次數量，也自己判斷「疊到 0 要刪」，和 `ApplyToTree` 重複 | 改：先 spawn，再 `ApplyToTree`，數量與「還在不在」從樹讀回來 |
| S2 should | `notHeld` 和 `refused` 可以同時有值 | 改：`MoveDecision` variant |
| S3 should | 有 `searched` 卻沒有 `revealed` 時會解參照 null | 改：`SearchedReach` 把兩者綁在一起 |
| S4 should（未確認） | GroundView 的高度會讀到翻開的內容，和宣告第 4.1 節「算出來就是 1、結果和現在一樣」不符 | 查了：`ShowPlayers`（`PvpWorld.cpp:1540-1600`）只把翻給自己的內容送給 Client，GroundView 的註解是對的。宣告那句寫在 I4-search 之前；現在翻開的內容裡有巢狀容器時，高度大於 1，提示更接近權威的判定（B2 已記）。核心 PvP 不受影響 |
| N1 nit | `HeldPlace::depth`／`kind` 只剩測試在讀 | 不改：拿掉會刪 `[i4m-places]` 的斷言（第 7.2 節以外的判定改動），而且 I4-ui 列位置時要用 kind；留給 I4-ui 決定 |
| N2 nit | `DepthOf`／`Within` 對不在樹裡的 holder 是未定義行為 | 改：註解寫明前提（holder 是根或樹裡的件）；不加 assert（不加防誤用的守衛） |
| N3 nit | `PickUp` 子樹最上面那件寫 `slot 0`、`in 0`，看起來像哨兵 | 改：直接寫 `plan.slot`、`plan.into` |
| N4 nit | `made` 非拆疊時也要傳；撿起沒有對應的 `ApplyToTree` | 不改：預覽拆疊本來就要一個暫用 id；撿起的套用要不要共用，等 I4-ui 真的要預覽撿起時再看 |

### 測試與突變

- 新測試 `ItemPlanTests.cpp`（不起 World）四個 TEST_CASE：`PlanMove` 每個拒絕原因（含 `NotRevealed` 三種、`NotHeld`、沒在搜時地上的容器碰不到）；`TooDeep` 用整棵子樹的高度、`Cycle` 先於 `TooDeep`；四種效果與 `ApplyToTree`（同一棵樹、兩棵樹、疊到 0 離開、拆疊、丟掉整棵子樹、子樹在兩棵樹間移動）；`CheckPlace` 對 `PlanPickup` 與 `PlanMove` 給同一答案。
- `mutations.json`：14 條既有突變的 `find` 改到新程式的同一處（`pu-taken-set-dropped`、`pu-merge-ground-kept`、`pu-slot-kind-ignored`、`pvp-i4m-drop-two-steps`、`pvp-i4m-no-ledger`、`pvp-i4m-no-cycle`、`pvp-i4m-no-depth`、`i4t-plan-depth-strict`、`pvp-i4m-split-whole`、`pvp-i4m-ground-gone`、`pvp-i4s-take-unrevealed`、`pvp-i4s-put-unrevealed`、`pvp-i4s-drop-taken`、`pvp-i4s-put-on-unrevealed`），`what` 與 `expect` 不變；`pu-slot-kind-ignored`、`pvp-i4m-no-ledger`、`pvp-i4m-no-cycle`、`pvp-i4m-no-depth` 等的 `file` 跟著規則搬到 `ItemPlans.cpp`。新增 8 條：`i4p-check-order`、`i4p-merge-uncapped`、`i4p-not-held-as-gone`、`i4p-split-onto-itself`、`i4p-into-always-own`、`i4p-apply-empty-kept`、`i4p-apply-split-whole`、`i4p-apply-joined-none`。全部 1105 條的 `find` 都恰好出現一次。

### 驗證

- 建置（`test` preset，`-k 0`）：沒有錯誤與警告。
- 核心 PvP：一般輸出與 `--report --check` 都和 B0 基準**逐位元組相同**（`core_b3.txt`、`core_b3_report.txt`）。
- `ctest -L "cpu|shader" -j4`：318/318（`b3_ctest.log`，設計審查修正後）。修正前那一輪 `os.file_watch` 失敗一次（0.43 秒，OS 的檔案監看，和本卡無關），修正後重跑通過。
- 突變（D184：`file` 是 `MoveItems.cpp`／`ItemPlans.*`，或殺它的是 `ItemPlanTests`）：48/48 killed（`b3_mutations.log`，設計審查修正後）。

## B4（2026-12-11～12）：`ActiveItem` 的「換武器」只由 `SwitchWeapons` 寫

模型／檔位 Opus 5.5／high。

### 做了什麼

- `MoveItems` 拿掉 `LeaveHand`，`MovePlayers` 查詢不再有 `ActiveItem`；離開自己樹的件只停換彈（`LeavesTree` → `StopReload`）。
- `SwitchWeapons` 加三條，全部從讀到的狀態算：
  - 撿起（Q1 A）：`MoveItems` 撿到武器就送 `WeaponTaken{actor, item, tick}`。下一步，玩家仍空手、沒在換，而且那把武器在玩家自己的格（`ItemIn::holder == actor`），就換到那一格，`since` 是撿起那一步。
  - (a)：沒在換、手上那格（非 0）沒有武器了 → 換到預設武器，同一步完成。
  - (b)：換的途中放下時間到了，要去的格沒有武器，原本那格也沒有 → 換到預設武器，`since = now`。
- `WeaponTaken` 用 `AuthorityEntry::Message` 登記，位置在 `RegisterSearch` 之後，照 `PvpWorld.cpp` 這一段的慣例「新的加在後面，前面的編號不動」。
- 測試：
  - `[pvp-i4m-s6-draw]` 照第 7.2 節 (1) 改：`readyTick == since + draw`，另加 `since == 搬走那一步 + 1`、`readyTick == 搬走那一步 + 1 + draw`，以及「搬走那一步的 `ActiveItem` 不變」。實測：搬走 6、`since` 7、`readyTick` 14。`WT::Tick` 在每一步開頭加一（`FixedStep.hpp:43`），所以幀結束後讀到的 Tick 就是那一步的值。
  - `[ws-pickup-ak]`、`[ws-pickup-change]`：**不必改**。`PickAt` 按完那一步後還會 `Run(3)`，觀察本來就在幾步之後。第 7.2 節 (2)(3) 用不到。
  - 新增：`[sw-empty-hand]`、`[sw-both-ends-gone]`（測試直接改 World，證明規則從狀態算）、`[sw-client-no-stuck]`（Match＋Client，丟下手上武器，Client 看不到停在空格）、`[ws-taken-next-step]`（撿起那一步不變，下一步才開始，`since == picked`）、`[ws-taken-moved]`（同一步撿起又放進背包，下一步不拔出）。
  - world 測試 324／324；全建置沒有錯誤與警告；`ctest -L "cpu|shader" -j4` 318／318（`b4_ctest.log`，拿掉 `slot` 之後）。

### `WeaponTaken` 的欄位

宣告的草圖是 `{actor, slot, tick}`。第一版加了 `item`，`MoveItems` 只在「放進玩家自己的格」時送，`SwitchWeapons` 再查「那格還是那把武器」。

突變 `pvp-i4m-wield-in-pack`（拿掉 `MoveItems` 的「自己的格」條件）存活，原因是 `SwitchWeapons` 的查核已經擋下放進背包的情形，兩處在判斷同一件事。改成只留 `SwitchWeapons` 一處：訊息只說「誰在哪一步撿到哪把武器」，在不在自己的格、在哪一格，由 `SwitchWeapons` 從 `ItemIn` 讀。`slot` 因此拿掉。

行為上的一個邊角：同一步撿起、又搬到自己的另一格，下一步會從新的那一格拔出。沒有測試涵蓋這個情形。

（2026-12-12 補，HANDOFF `v8-arch-gyo2-1212-483-merge-approval-3-5`）前提：自動拔出只在空手時發生，也就是 `ActiveItem` 在 slot 0、而且不在換武器中（`PvpWorld.cpp:599-603`、`MoveItems.cpp:250-253`）。所以這項差別只出現在「空手撿起，又在同一步移動」的情況；手上已經有武器時，以前和現在都不會自動拔出。

### 核心 PvP（第 9.2 節停過一次，使用者已接受）

- 一般輸出：和 B0 基準逐位元組相同。
- `--report`：match、client、local 三端的 dataset 清單最後各多一行 `type 22 message WeaponTaken capacity=1024`。protocol hash 不變（`9b164f167dd51f9c`），其他行都相同。

第 7.1 節沒有列這一行，所以停下回報。它來自 Q1 A 核准的新決定訊息：要經 authority 登記，才能是決定資料。使用者選 A，接受（HANDOFF `v8-arch-gyo2-1212-483-b4-report-accept`）。之後各批的比對標準：一般輸出和 B0 逐位元組相同；`--report` 和 `core_b4_report_accepted.txt` 逐位元組相同。

第一版把登記放在 `SwitchWeapons` 旁邊，結果插在 `Interacted` 前面，後面每個型別的序號都加一。`CellDigest`（`engine/modules/authority/src/Registrations.cpp:74`）會把序號一起 hash，所以每一步的 digest 都變了，World 的內容本身沒變（`res`／`held`／`input` 這些不是 digest 的行全部相同）。改到最後登記之後，digest 回到原樣。

拿掉 `slot` 之後再比一次：一般輸出和 `--report` 都和上面的基準逐位元組相同（`core_b4b.txt`、`core_b4b_report.txt`）。

### 突變

- 9 條的 `find` 改到新程式的同一處，其中 5 條（`pvp-k3-pickup-not-holding`、`pvp-pickup-changing-replaced`、`pvp-pickup-held-at-once`、`pvp-pickup-since-kept`、`pvp-pickup-holstered-kept`）拿掉 `slot` 後又改了一次。
- 新增 `i4w-empty-hand-kept`。
- 第一次跑 44 條，42 條 killed，存活 2 條：
  - `pvp-i4m-wield-in-pack`：等價突變，見上一小節。改成指到 `SwitchWeapons` 的 `in->holder != id`。
  - `pvp-i4m-change-both-gone`：舊測試只看 5 步後的結果，現在 (a) 在下一步也會換到預設武器，所以殺不了。改由 `[sw-both-ends-gone]` 殺（它看 `since`）。
- 我新加的 `i4w-taken-other-item`、`i4w-both-ends-stay` 和上面兩條改的是同一處、同樣的替換，刪掉。
- 重跑 42 條，全部 killed（`b4_mutations.log`）。現在共 1106 條，`find` 全部對得上。

## B5（2026-12-12）：入列一條路、`StepQueue`、帳本分三部分、`Revealed` 具名 struct

模型／檔位 Opus 5.5／high。宣告修訂 3 記下這批的兩個使用者決定和實作時發現的事。

### 做了什麼

- `ItemAsked` 拿掉 `actor`，改成 `{user, peer, request, op}`。入列不再查玩家：
  - Match 的 `AskItemRequests` 只把請求和連線的 user 放進 `inbox`。
  - Local World 新增 `AskLocalItemRequests`（Main/PostUpdate）：讀自己 Client 送的 `ItemRequest`，和本地 user 一起放進 `inbox`。
  - `MoveItems` 收工作時，從 `MovePlayers`（加了 `Read<Owner>`）建出 user→玩家的對照，找不到就是玩家 0，走原本的 `NoPlayer` 路徑。`NoPlayer` 只剩這一處。
- Client：Solo 的 `AskLocalItemRequests` 拿掉，`BuildSimItemRequests` 和 `BuildSoloItemRequests` 合成 `BuildItemRequests(setup, exchange)`。Solo 傳 nullptr，表示沒有交接。Solo 和 Sim 都經 `SendItemRequests` 送 `ItemRequest`、經 `NoteItemResults` 讀結果。
- `StepQueue<T>`（`Put`／`TakeAll`／`Empty`）：`inbox` 和 `outbox` 都用它。
- 帳本：照使用者的選擇 A（下一小節），仍是一個 Resource，分成 `record`（`ItemRequestRecord`：`Find`／`Keep`／`KeptOf`，存放私有）、`inbox`、`outbox` 三部分。
- `SendItemResults` 拿掉「排在 `AskItemRequests` 之後」：那個順序是為了讓 `NoPlayer` 的回覆在同一幀送出，入列不再回覆之後就沒有用了。
- `Revealed`：pair 換成 `RevealedItem{holder, item}`，排序用預設的 `<=>`（先比 holder 再比 item）；hash 和 codec 照原本順序寫同樣兩個欄位。

### 帳本拆不成三個 Resource（使用者選 A）

宣告第 4.5 節原本要把帳本拆成三個 Resource，讓每個 System 只宣告自己碰的。動手後發現 `MoveItems` 原本已有 16 個參數，再多兩個 Resource 就到 18 個，超過 Kernel 的上限 16 個（`SystemTraits.hpp:296`）。Kernel 也沒有把參數組合起來的機制。Bevy 的上限同樣是 16 個，但它可以用 tuple 或 `#[derive(SystemParam)]` 把參數組合起來，所以不會卡在這裡。

停下問主會話，使用者選 A，之後再拆（HANDOFF `v8-arch-gyo2-1212-483-b5-a-and-systemparam-card`，原話「A＋之後拆，轉給主會話」）：

- 帳本仍是一個 Resource，內部分成三個有型別的部分。
- `Owner` 併進 `MovePlayers`，`MoveItems` 剛好 16 個參數。
- 「各 System 只宣告自己碰的」做不到，寫成宣告修訂 3。
- Kernel 另開「任務卡」Kernel SystemParam 打包。那張卡合併後，再做「帳本拆成三個 Resource、`MoveItems` 簽名整理」（宣告第 10.4 節的待開卡清單）。

### 和宣告的差別

- Local 的入列放 Main/PostUpdate：Client 的送出在 Main/Update，入列在它之後，請求在同一幀入列、下一個固定步執行，和以前的時間相同。`[pvp-i4m-drop-solo]` 判定不變。
- 已記下的編號、玩家不在時再送一次：以前 Match 先回 `NoPlayer`，Local 先回記下的結果；現在兩條路都先回記下的結果。既有判定沒有改，核心 PvP 也沒有差別。
- Local World 的 `NoPlayer` 測試做不出來：Local World 在處理第一個請求前就生成本地玩家。Local 的測試改成經 `ItemRequest` 訊息入列，並確認結果記在本地 user 名下（`[pvp-i4m-local]`）。

### 測試

- 寫法因介面改變而改，判定不變：`ItemAsked` 去掉第一個參數；`inbox.push_back` → `inbox.Put`；`ledger->Find` → `ledger->record.Find`；`ItemsOf` 改讀 `entry.item`；保留測試的型別改成 `ItemRequestRecord`。
- 新增：
  - `[i4q-step-queue]`：照放入的順序取出，取完就空，不會取第二次。
  - `[pvp-i4s-wire-sorted] by holder, then item`：`{1,3},{2,1}` 可以讀。先比 item 的話，這組會被當成沒排好。
  - `[pvp-i4m-local] kept for the local user`。

### 突變

- 4 條的 `find` 對不上，改到新程式的同一處：
  - `pvp-i4m-no-idempotency`、`pvp-i4m-noplayer-kept`：改用 `record`。
  - `pvp-i4m-ask-user`：從 `AskItemRequests` 的找玩家，移到 `MoveItems` 的 `owned.find(request.user)`（改成 `owned.begin()`）。
  - `pvp-i4m-solo-not-asked`：從 Client 的 Solo 入列，移到 World 的 `AskLocalItemRequests`。
- `pvp-i4s-reach-any-search` 的 `replace` 用了 pair 的 `.first`，改成 `.holder`（`find` 沒變，不改的話這條會編不過）。
- 新增 4 條：`i4q-ask-peer-as-user`、`i4q-local-user-dropped`、`i4q-take-all-kept`、`i4q-revealed-item-first`。現在共 1110 條，`find` 全部恰好出現一次。
- 相關的突變（D184：新增或改過的、`find` 落在改動範圍的、殺它的測試被改到的）共 23 條，23／23 killed（`b5_mutations.log`）。

### 驗證

- 建置：沒有錯誤也沒有警告。world 測試 325／325，client 測試 215／215。
- 核心 PvP：一般輸出和 B0 逐位元組相同，`--report` 和 `core_b4_report_accepted.txt` 逐位元組相同（`core_b5.txt`、`core_b5_report.txt`）。宣告第 7.1 節預告的三項差別都沒有出現。protocol hash 不變，`Revealed` 的 wire 也沒變。

### 設計審查 2（Opus 5.5／high，唯讀子 Agent）

給的資料：`git diff 565a73316`（含 B5 未提交的改動）和宣告第 4 節。只讀程式碼，沒有建置。

- 第 9.1 節的四件：
  - 規則與套用分開：成立。`PlanMove` 等只讀傳進來的資料；`MoveItems` 留下的判斷（`Gone`／`OutOfReach`、`NoPlayer`、`NotPlaying`、`NotAlive`）都要看 World，宣告允許。
  - 樹只有一種走訪：大致成立，有兩個 nit（見下）。
  - `ActiveItem` 的換武器只由 `SwitchWeapons` 寫：成立。其他寫者都是設初值（重生、入場、`PutCarried`）。
  - 入列與 `NoPlayer` 各只有一處：成立。
- 我另加的一題「`MoveItems` 的 16 個參數是不是同一個職責」：
  - 13 個是物品移動本身，共用同一步的順序和當步的變更，應該留在同一個 System。
  - 3 個（帳本，以及只用來算 `playing` 的 `info`、`tick`）加上 `Owner`，是「請求的生命週期」：查重、記錄、回覆、三道關。
  - 拆成獨立的 System 會動到順序的語意（同一批重複的編號要看到稍早記下的結果、`NoPlayer` 不記），不在本批做。
  - 建議 Kernel SystemParam 卡合併後，先用參數組合收成三組，再判要不要拆。我把這個建議記進宣告第 10.4 節那一項的參考。
- **should（B4 帶進來的行為差別）**：同一步先把手上的武器移走、再把另一把放進同一格，新放進的那把直接在手上，不用拔槍時間。原因：規則 (a) 只看「那格有沒有武器」，不看是不是同一把。B4 之前的 `LeaveHand`（`2a814ee49` 的 `MoveItems.cpp:127-141`）在移走那一步就開始換到預設武器。
  - 已寫測試重現：`[sw-swap-same-step]` 失敗，`ActiveItem` 是 `slot 1, target 1`，預期 `slot 0`。
  - 出貨的 Client 只送 Drop，但 Match 從 wire 接受 Move，改過的 Client 可以用它跳過拔槍時間。
  - 修法要動使用者核准過的第 4.3 節，所以停下問主會話。
  - **使用者決定：不修，記成已知差別**（HANDOFF `v8-arch-gyo2-1212-483-swap-same-step-known`）。原話「問題不成立。人類的操作做不到。你自己想想這個流程」；side chat 說明「只有改過的 Client 才做得到」之後，又答「原型先不考慮這麼複雜」。宣告第 4.3 節不動，重現測試不提交。
  - 誰能觸發：正常操作做不到，因為 UI 一次只拖一件；出貨的 Client 也做不到，因為它只送 Drop。只有改過的 Client 在同一步從 wire 送兩個 Move 才會觸發。核心 PvP 與既有判定都不受影響。
  - 比過的選項：A 加決定訊息 `HeldItemLeft`，恢復「一離手就換」（+1.5 h，本卡和主會話原本推薦）；B `ActiveItem` 記住手上的件（改 wire 與 digest）；C 不修。
  - 規則對照：我推薦 A 時沒先問「誰能觸發」。只有假造 wire 的請求才觸發，而原型不防作弊，這個前提應該先列出來。
  - 之後在批次表〈後續小事〉的「防作弊：同一步換同型槍跳過拔槍時間」一列處理，觸發條件是開「Match 不信任 Client 輸入（防作弊）」的卡時。
- nit，本批做了：兩處過時註解（`Wielding.hpp` 的 `BeginChange` 還寫 `MoveItems` 會開始換武器；`SearchRules.hpp` 還引用 `PlacesInOrder`）；宣告第 4.1 節「`GroundView` 算出來就是 1」改成精確的說法；撿起武器自動拔出的邊角補進宣告第 7.1 節。
- nit，留到 B6 和純淨 Code Review 一起看：
  - `PickUp` 把撿起的計畫套到樹上時沒有經 `ApplyToTree`，套用的寫法有兩條。
  - 深度上限：`ItemTree::Of` 用相對深度截斷，`Places`／`CheckPlace` 用絕對深度。地上容器的根深度是 1，所以兩者差一層。照現在的放入規則做不出那麼深的樹，只是不一致。
  - `HeldPlace::depth`／`kind` 在產品程式碼裡沒人讀，只剩測試在讀。
- 漏斗以外不經 `ItemTree` 的走訪（`PvpWorld.cpp` 三處、`Search.cpp` 的 `rootOf`）：不在宣告 #4 的範圍，只記下。

## B6（2026-12-12）：純淨 Code Review 與修正

### 純淨 Code Review

- 審查者：`pure-code-reviewer`，Opus 5.5／high。宣告第 9.3 節核准用 Opus，和實作者**同模型**。
- 給的資料只有範圍：`git diff 565a73316..HEAD`。
- 結果：沒有正確性錯誤，提了 16 項建議。我照「契約要補／該拿掉／只記下」自己分類。

### 本批修了

- **#1 每種 effect 都要處理到**：
  - `Carry` 和 `ApplyToTree` 的 `get_if` 連鎖改成 `std::visit`，加小型別 `EachEffect`（`ItemPlans.hpp`）。新增一種 effect 時，沒處理到的地方編譯不過。
  - `Carry` 分成兩次 visit：先寫 commands（與新疊的 entity），再寫步內留下的東西（數量、`made`、停止換彈）。
  - `PlaceProblem` 轉成 `ItemRefusal` 改用 `RefusalOf` 的 `switch`。
  - 只做窮舉這一層，沒有改成一個 executor（見 #2、#4）。
- **#3 建樹的慣例只寫一次**：
  - `ItemTree::Of` 改成私有，對外只有 `OfPlayer`（根 0）和 `OfGround`（根 1，取定義的容器格）。六個呼叫處都改用它們。
  - 截斷改用絕對深度（`depth + 1` 起算，超過 `kMaxCarriedDepth` 就停），和 `Places`、`CheckPlace` 用同一條不等式。設計審查 2 也指出過這一點。
  - 行為差別只在地上容器底下第 8 層：以前會進樹，現在不會。照放入規則做不出這麼深的樹，核心 PvP 也沒有差別。
  - 新判定 `[tree-max-depth]`。
- **#6 `LeavesTree`**：名字和行為不符（在自己的樹裡移動也會呼叫），而且只包了一行，所以拿掉，直接在 visit 裡呼叫 `StopReload`。
- **#11 重複的 builder**：拿掉 B5 新加的 `InFrame`，`FrameSystem` 加不帶條件的版本。
- **#16 殘留**：`MoveItems.cpp` 沒用到的 `<algorithm>`、`<limits>`、`Quaternion.hpp`，以及 `ItemRequests.cpp` 的 `<string_view>`。
  - 沒照做的部分：`SendItemResults` 的 `Empty()` 檢查保留。它先用 `Read()` 看，空的時候就不經 `->` 寫入，也就不留變更標記，和 `MoveItems` 的寫法一樣。審查者把它看成多餘，是因為只看程式碼看不出變更偵測的作用。
  - 沒照做的部分：查詢型別的名字 `PickupHeldQuery`／`PickupInQuery` 沒改。

### 查過，不成立

- **#12「非網路 World 一律假設有 `LocalUser`」**：`RegisterItemRequests` 只經 `RegisterGroundItems`，由 `PvpWorld` 的建置呼叫，而那裡的 `Prepare` 對每個 World 都設 `LocalUser`（`PvpWorld.cpp:2379`）。「非網路＝Local World」也是 `GameSystems.hpp:35-37` 既有的慣例。

### 記下、不改（寫進合併前核准頁，由使用者決定要不要開卡）

- **#2** 撿起不走 plan→apply：`PickupPlan` 用哨兵欄位（`slot == 0`、`left` 有兩種意思），`MovePlan` 用 variant，同一個檔案裡有兩種風格；`CarriedPlacer` 也有自己的合併迴圈。
- **#4** 步內的數量有三份：樹、`StepChanges::counts`、`Stack`。撿起整個搜尋中的容器後，`searched` 裡那份樹還留著，只靠 `taken` 擋住。審查者建議把步內的樹當成唯一來源（Unit of Work）。
- 以上兩項會重寫套用的架構，超出本卡核准的範圍（宣告第 4.1 節只要求「規則與套用分開」）。#5、#6 也會隨之變簡單。
- **#5** 同一步撿起又丟下的件回 `OutOfReach`，是因為同步點先做所有 remove 再做 insert。理由對玩家不實；要改就要讓 commands 按 entity 合併，或給專用的拒絕原因。
- **#7** 規則層的函式另收一份 `rules`，和樹持有的那份可能不是同一份；未知定義的防衛只在樹裡有。
- **#8** `DepthOf`／`Within` 的前提（holder 在樹裡）只靠 `CheckPlace` 的檢查順序保證。照 AGENTS §3「誤用不加守衛」，沒有加 Assert。
- **#9** `ItemPlans.hpp` 經 `ItemRequests.hpp` 帶進 net 與 orchestration 的 header；純型別可以拆到沒有依賴的 header。
- **#10** 沒有玩家的請求用 actor 0 走一般流程，而且替 entity 0 建一棵空樹。
- **#13** `BuildItemRequests` 用可為 null 的指標區分 Sim 和 Solo。
- **#14** `SwitchWeapons` 退回預設武器的分支，重複了「拿出武器」的計算。
- **#15** `ItemTree` 用平面的 vector，`HeightOf` 約 O(n²)；`SlotItem`、`rootOf` 還是自己走。背包很小，目前不構成問題。

### 測試與突變

- 新判定 `[tree-max-depth]`（`ItemTreeTests.cpp`）。
- 突變：
  - `find` 對不上的 6 條，改到新程式的同一處：`pvp-i4m-drop-two-steps`、`pvp-i4m-no-ledger`、`pvp-i4m-plan-flat`、`pvp-i4s-drop-taken`、`i4p-apply-empty-kept`、`i4p-apply-split-whole`。
  - 新增 3 條：`i4t-of-relative-depth`、`i4p-refusal-cycle-told-deep`、`i4p-move-keeps-reload`。現在共 1113 條。
  - 相關的 12 條（D184：新增或改過的、`find` 落在改動範圍的、殺它的測試被改到的）：12／12 killed（`b6_mutations.log`）。

### 驗證

- 建置：沒有錯誤也沒有警告。world 測試 325／325，client 測試 215／215；`ctest -L "cpu|shader" -j4` 318／318（`b6_ctest.log`）。
- 核心 PvP：一般輸出和 B0 逐位元組相同，`--report --check` 和 `core_b4_report_accepted.txt` 逐位元組相同（`core_b6.txt`、`core_b6_report.txt`）。

### L1 與完整突變

- L1：`2f94a7c1b` 手動 dispatch（draft PR 的推送不跑 L1），run 48959141176，linux-x64、windows-x64、macos-arm64 與 CI gate 全部通過。
- 完整突變（範圍 A）：照 `linux-mutation-declaration` 用 `container_run.py` 在 `docker --context gyo-linux` 上跑。`plan` 已做：`ifr-2f94a7c1b`，`ffed5c8c2..2f94a7c1b` 的 508 條，其中 `mutations.json` 507 條、`performance_overlay` 1 條。
  - 主機要排隊，不和其他卡並行（主會話排程：#499 → #498 → 本卡 → #488）。
  - 我一開始在本機起了全部 1113 條的重跑，發現不符合核准的做法（範圍 A、在 Linux 上跑）就停掉了。停的時候確認過原始碼沒有留下突變，也刪掉了不完整的 log。
- 合併前核准頁：[item-funnel-refactor-merge-approval.zh-Hant.md](../architecture/target/v2/item-funnel-refactor-merge-approval.zh-Hant.md)。

### 合併前核准頁第 3、4、5 節（使用者決定）

- 第 3 節第 3、4、7 列（實作中自己定的）：使用者確認（HANDOFF `v8-arch-gyo2-1212-483-merge-approval-3-5`，原話「3 件都確認，開重構待開卡，第 4 節補前提」）。
- 第 5 節：開待開卡「物品套用 executor 重構」（#2、#4、#5，併入 #7、#9、#10、#13、#14、#15），觸發是 #506 合併後；#5 等研究卡 local_83da49c2。登記在 feature-lines.zh-Hant.md 背包線的「待開卡：物品套用 executor 重構」一列，宣告第 10.4 節引用。
- 第 4 節第 2 列補前提：自動拔出只在空手（slot 0、不在換武器中）時發生；本 dev_log B4 那段、宣告第 7.1 節修訂 3 也一起補。

### 完整突變（範圍 A，2026-12-13）

- plan 在新的 HEAD 重做：`ifr-bfacb9ff5`，`ffed5c8c2..bfacb9ff5` 的 508 條（`bfacb9ff5` 只多了文件，條數和 `ifr-2f94a7c1b` 相同；舊的 plan 沒有跑）。
- **用了包裝程式**：`container_run.py start` 沒有資源上限的參數，照 `docker info` 吃滿整台主機（16 CPU／30.6 GiB）。主會話要留餘裕給並行的卡（這次 AssetBuilder 卡 4 CPU／8 GiB 一起跑），所以照 #498 的做法寫了包裝程式：import `container_run`，把 `docker info` 的回答換成最多 12 CPU／24 GiB，`wait` 加 `GYO_WAIT_HOURS` 上限（6 h，超過就停掉所有段）。送進容器的工具是 repo 原本的檔案。`classify` 也經它跑。包裝程式的副本在證據目錄 `limited_container_run.py`。
- 資源：seed 建置 10 個 job；5 段，每段 `--cpus 2.0 --memory 4g`，`--network none`。seed 後磁碟剩 87.9 GiB。
- 時間：01:17 開跑，04:12 全部結束（約 2.9 h）。每 10 分鐘完成 21～43 條，沒有 OOM，並行時也沒有明顯變慢。
- 結果：VALID，507 killed、1 `wrong_failure`（`fc-pickup-info-without-action`，焦點卡的突變，目標 `GroundView.cpp`）。
  - classify：單獨在 head 重跑是 `wrong_failure`，單獨在 base `ffed5c8c2` 重跑也是 `wrong_failure` → 類別 `base`，gyo2 上原本就這樣，不是本卡帶進的。
  - Mac 本機重現（套用突變、只跑 `client: without the interface*`）：兩個 CHECK 失敗，輸出含 `[pvp-focus-card-no-lines]`，照 `run_mutations` 的判法會算 killed（`fc_pickup_mac_repro.log`）。Linux 上的輸出沒有留下，為什麼對不上 `expect` 未確認。
- `clean` 後主機上沒有 `gyo-mut-ifr-` 的容器與 volume；兩個已停的容器（`gyo-perf-hud-restyle`、`ollama`）沒有碰。
- 證據：主 checkout `build/evidence/ifr-bfacb9ff5/`。

## 下一步

等使用者核准並說「合併」，由主會話合併。`fc-pickup-info-without-action` 在 Linux 上的 `wrong_failure` 是 gyo2 原本就有的，交主會話決定由誰查。
