# I2 訓練圖地上的武器與子彈、撿起：事前宣告（`v8-arch-gyo2-inventory-i2`）

任務卡 2026-11-30（主會話開）。修訂 0（`e14f4fbb`）。修訂 1（2026-12-01）：**Q1 已定為 A**（HANDOFF `v8-arch-gyo2-inventory-i2-q1`；使用者在 side chat 的原話「照建議」，主會話轉告）；第 0、4.1、9.1 節標成已定，第 4.1 節加 side chat 網路查證的別家對照，第 9.2 節改成統合宣告 S8 的改前／改後 diff。修訂 2（同日）：**Q2 已定為 C**（HANDOFF `v8-arch-gyo2-inventory-i2-q2`；使用者在 side chat 的原話「我想選C，為何可互動不只這幾個，先把契約建立好。」，主會話轉告）：每個交互對象自帶距離，沒帶的用模式的預設距離；第 0、1、3、4.4、4.11、6、6.1、7、9、10 節照它改。修訂 3（同日）：**Q3 已定為 A**（HANDOFF `v8-arch-gyo2-inventory-i2-q3`；使用者在 side chat 的原話「照建議」，主會話轉告）；第 0、4.5、9.1 節標成已定，設計內容不變。修訂 4（同日）：**Q4 已定為 A**（HANDOFF `v8-arch-gyo2-inventory-i2-q4`；使用者在 side chat 的原話「先做撿起，但是丟棄得排上日程」，主會話轉告）：I2 只做撿起；丟棄排在批次表 `rebuild-batch-plan.zh-Hant.md` 的「背包／容器／搜屍（I4 起）」那段，和死亡掉落、撤離時的物品處理一起設計。第 0、3、9.1、10.1 節照它改。修訂 5（同日）：**Q5 已定為 A，擺放點要可配置**（HANDOFF `v8-arch-gyo2-inventory-i2-q5`；使用者在 side chat 的原話「選A，不貴這個生成點需要可配置。」，「不貴」是「不過」的錯字（side chat 的判讀），主會話轉告）：擺放點的資料改成「放什麼（`content`）＋要不要重生（`respawn`）」兩塊，契約留得下之後的配置（第 4.1.1 節）；第 0、3、4.1、4.9、4.11、6、7、9 節照它改；整份收尾檢查。修訂 6（同日）：**使用者本人動工前核准**（HANDOFF `v8-arch-gyo2-inventory-i2-approved`；使用者在主會話的原話「核准」，核准的是 head `b72a1b9d`）：Q1 A、Q2 C、Q3 A、Q4 A、Q5 A，第 9.4 節的卡片自判，第 9.2 節統合宣告 S8 的修改。同日 B1「三批接著合、中間不插別批」解除（`v8-arch-gyo2-i1-b-lifted`）：I2 只等 I1，I1 合併後換槍 #384 可能先合（第 8.2 節）；W 已由存檔批定為不寫回（`v8-arch-gyo2-save-loadout-d`，第 9.1 節）。設計內容不變。**實作等 I1（#390）合併進 `gyo2` 後，照主會話通知 fetch＋merge 再動工（不 rebase）。**修訂 7（2026-12-01，實作後）：實作紀錄與兩份審查的處理寫在第 11 節（和本份不同的地方都列在那裡）；第 4.8 節的離線物品依使用者的決定由 #406 做（`v8-arch-gyo2-i1-gap1-deferred`），I2 不做；第 6 節的登記清單照實作改。設計的決策點不變。作者 Opus 5.5／high。

**和統合宣告的關係**：共用的形狀（S1～S10）在 #390 的 `inventory-integration-declaration.zh-Hant.md`（分支 `claude/infallible-mayer-554ad2`；修訂 0 讀 head `de854432`，第 9.2 節的 diff 以 head `b1c9d8a7` 為底稿）。I2 是 S8「地上的物品」的定義者。**Q1 已定 A，要改 S8 的寫法與統合第 5 節的一條卡片自判**（第 4.1 節）；照統合宣告的規則「改共用形狀先改那一份、交使用者核准」，改前／改後的 diff 在第 9.2 節，由 I2 的 PR 在 I1 合併後改進統合宣告。

**讀過的程式**：`gyo2` head `82b0f9f2`；I1 的實作 commit `dcf9d274`（#390 分支，第 1～3 步，尚未合併；本份引用 I1 程式時寫「I1 `dcf9d274`」，行號以那個 commit 為準，合併時可能位移）。

出處：HANDOFF `v8-arch-gyo2-inventory-u1`～`-u6`、`-inventory-u4-search-budget`、`-weapon-data-b`、`-inventory-i1-a`～`-f`、`-inventory-settlement`、`-inventory-i1-approved`、`-inventory-i1-two-layer-confirmed`、`-inventory-i1-impl-q1-q2`、`-net-relevance-not-line-of-sight`、`-net-relationship-approved`、`-393-merged`、`-393-replace-scope`、`-authority-hash-not-fixed-needs`；#382 研究 `inventory-equipment-research.zh-Hant.md` 第 3.6、3.7、4.1～4.3、7.2、12.5、12.7 節；門宣告 `interact-door-declaration.zh-Hant.md`；#393 `net-relationship-declaration.zh-Hant.md`。

---

## 0. 結論先講

**前提：這是作者能處理的**（遊戲層的資料、component、System、玩法組；Engine 不改。Kernel 只用 #387 的關係入口，net 只用 #393 的跟隨與 `PeerVisibility`）。

1. **擺放（Q1，已定 A，`-inventory-i2-q1`）**：訓練圖的 scene 放「擺放點」（新玩法組 `pickups`：位置、朝向、放什麼 `content`、選填的 `respawn`，第 4.1.1 節）。擺放點本身是 scene 物件；**物品實體由 Match（單機是 Local World）生成**，Server 配號、照一般實體複製。不把物品本身做成 `Placed`。這是 U6「戰利品點＋Match 生成」的同一條路，只是內容固定、不擲骰；I7 只要加「擲骰」。
2. **地上的物品**：沒有 `ItemIn`、有 `OnGround{position, yaw}`。碰撞體與姿勢由兩端每步從 `OnGround`＋物品定義的 `ground.size` 算出（照門的 `PoseDoors`）。地上的物品**不擋人、不擋子彈**：`Walls` 加 `Without<OnGround>`；交互的射線改看全部碰撞體（照 avian：查詢看得到 sensor，移動自己濾掉）。
3. **撿起的交互**：同一套交互骨架——按 `E`（`kPressInteract`，`PlayerInput` 不改）、看準心（視線射線）。**距離（Q2，已定 C，`-inventory-i2-q2`）**：交互骨架立一個契約——每個交互對象可以帶自己的距離 `InteractionReach{metres}`，沒帶的用模式的 `interaction.reach`（預設距離，照舊 1.5 m）。門不帶（行為不變）；地上的物品帶 2.0 m（`pickups` 組的設定）：站著眼睛 1.6 m，1.5 m 碰不到地面。
4. **撿起只在 Match 做**（U4）：`PickUpItems`（authority）讀 `Interacted`，照 `PlanPickup` 決定放哪；同一步兩人撿同一件，照 actor 編號由小到大，後者因物品已不在地上被拒。拿掉 `OnGround`、插入 `ItemIn` 在同一個 System、同一次套用。
5. **口袋滿了（Q3，已定 A，`-inventory-i2-q3`）**：子彈先併進身上同種的疊（照裝備欄格序），剩下的放第一個空口袋，還剩就留在地上（地上那一疊數量變少）。武器放第一個能放的空格，沒有就不撿。撿起時空手（`ActiveItem{0}`）就拿到手上。
6. **範圍（Q4，已定 A，`-inventory-i2-q4`）**：只做撿起。丟棄（`G`）、死亡掉落、撤離時的物品處理排在批次表 `rebuild-batch-plan.zh-Hant.md` 的「背包／容器／搜屍（I4 起）」那段，一起設計。原推薦的理由之一：`G` 要改 `PlayerInput` 的位元，和換槍 #384 改同一個 codec。
7. **重生與擺放點的配置（Q5，已定 A，`-inventory-i2-q5`）**：重生是擺放點自己的資料（選填的 `respawn{seconds}`：它的物品被撿走後幾秒再生成一件；沒有＝這一局只生成一次）。擺放點要可配置：資料分「放什麼」（`content`）與「要不要重生」（`respawn`）兩塊，I2 只做固定內容；I7 的機率擲骰是 `content` 多一種寫法，不改契約（第 4.1.1 節）。
8. **訓練圖的數值（資料）**：1 把 Nailer（彈匣 12 發、滿的）、2 盒 `nail_ammo` 各 60 發；Nailer 重生 30 秒、子彈重生 15 秒。都寫在 scene 檔。
9. **I1 的缺口（給主會話轉 I1 卡）**：I1 `dcf9d274` 裡，連線結束時 `SeatPlayers` 刪掉玩家（`PvpWorld.cpp:894-895`），`ItemIn` 是 `Detach`，那個玩家的物品會留在 Match 上、沒有 `ItemIn`、也不在地上——不在任何地方。I2 的守恆測試會抓到它。建議 I1 就處理（第 4.8 節）；I1 沒處理的話，I2 第 1 步處理。
10. 訓練圖這局結果寫不寫回存檔：**已由存檔批定為不寫回**（`v8-arch-gyo2-save-loadout-d`，D2：這局不改存檔，結束時身上回到進場那一份）。和 I2 的程式沒有依賴（寫回是存檔批讀的設定）；Q5 的重生在不寫回時不會讓物品帶出訓練圖（第 9.1 節 W）。

---

## 1. 現況（讀程式得到的）

| 項目 | 現況 | 出處 |
|---|---|---|
| 交互骨架 | 按 `E` 的那一步，Match 對視線射線（`ViewRay`，眼睛＋視線方向）在 `reach` 內找第一個碰撞體，是 `Interactable` 就發 `Interacted{actor, target, tick}`；照 actor 的 `EntityId` 由小到大；各種類自己的 System 讀它 | `world/Interaction.hpp:3-7`、`:31-43`；`src/world/Interaction.cpp:29-59` |
| 射線看哪些碰撞體 | `FindInteraction` 對 `Walls` 做 `CastRay` | `Interaction.cpp:31-32` |
| `Walls` | `Query<Read<Collider>, Read<Transform>, Without<ChildOf>>`：所有碰撞體；移動、開槍、門、出生點都用它 | `world/Sight.hpp:21` |
| reach | 模式配置 `sets.interaction.reach`（公尺，從眼睛量）；sandbox 是 `{}`，用程式的 1.5 | `Interaction.hpp:26-28`；`Interaction.cpp:63-80`；`modes/sandbox.json:9-13` |
| 眼睛高度 | 站 1.6 m、蹲 1.0 m | `characters/player/character.json:10` |
| 門 | scene 物件；兩端放好形狀與狀態；`PoseDoors` 每步從狀態算姿勢；`OperateDoors`（authority）讀 `Interacted` | `world/Doors.hpp:3-11`；`src/world/Doors.cpp:62-132` |
| scene | 兩端讀同一份檔，物件放在 `SceneEntity(id)`＝3 100 000＋id；非 Local 的端再加 `N::Placed` | `world/Scene.hpp:3-7`、`:22-27`；`PvpWorld.cpp:1299-1304` |
| `Placed` | 兩端都放好、不經網路生成；Client 那份只會被「附上」、不會被生成；看不到時照 `WhenHidden` 拿掉複製的元件或保留；只有伺服器刪除才會刪 | `engine/net/Replication.hpp:551-570` |
| 玩法組 | 每個 World 都登記全部的組；模式關掉的組不跑、不放元件；組可以有 `readScene` | `world/GameplaySets.hpp:1-13`、`:43-60` |
| 訓練圖 | arena `pvp_training_v1`，scene `scenes/pvp_arena.json`（門 1、靶子 101～103）；出生點 4 個 | `maps/pvp_arena.json`；`scenes/pvp_arena.json` |
| 物品（I1） | `Item{definition}`、`Magazine`、`WeaponTiming`、`Stack`、`ItemIn{holder, slot}`（關係，`Detach`、`Many`）、`HeldItems`、`ActiveItem{slot}` | I1 `dcf9d274` `world/Components.hpp` 的 Items 段 |
| 物品的複製（I1） | `Item` 公開；`ItemIn` 跟隨持有者、持有者不在時扣下整個物品；`Magazine`、`WeaponTiming`、`Stack` 私人，`ShowPlayers` 只給持有者的連線看 | I1 `dcf9d274` `PvpWorld.cpp:1490-1498`、`:941-977` |
| 物品的權威（I1） | `Item` 不回滾；`ActiveItem`、`Magazine`、`WeaponTiming`、`Stack` 回滾；`ItemIn` 用 `Relationship<ItemIn>()` | I1 `dcf9d274` `PvpWorld.cpp:1446-1454` |
| 物品的生成（I1） | `SeatPlayers`／`SpawnLocalPlayer` 照 `CarriedAtEntry` 生成（`ItemSpawn = Spawn<Bundle<Item, ItemIn>>`＋命令插入狀態元件）；`PlanCarried` 驗清單 | I1 `dcf9d274` `PvpWorld.cpp:789-818`；`world/Carried.hpp` |
| 子彈扣到 0 | `RemoveEmptyStacks`（Match 與 Local）同一步刪掉 | I1 `dcf9d274` `PvpWorld.cpp:577-584` |
| 連線結束 | 沒有人接手的玩家被刪（`despawn.Entity(player)`）；物品的 `ItemIn` 被 Kernel 拿掉（`Detach`），物品留下 | I1 `dcf9d274` `PvpWorld.cpp:894-895`；統合 S4 |
| 互動提示（Client） | Sim World 用同一個 `FindInteraction` 算焦點（`FocusInteraction`），Frame World 的 `PromptDoors` 寫字 | `src/client/InteractionView.hpp:3-12`；`InteractionView.cpp:87-96` |
| 輸入的冪等 | 每 tick 的輸入照 tick 存一格；重複的格算 `duplicates`、已消耗的算 `late`；漏格時 `held` 清掉一次性的按鍵 | `engine/net/Replication.hpp` 的 `InputCounts`、`PeerInput`、`InputOptions::held` |

---

## 2. 前提表

### 2.1 已定的前提（本份不推翻）

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 每個物品一個實體；地上、身上是同一個實體換元件，編號與實例狀態不變 | 使用者（`-inventory-u1` (a)） | 第 4.3、4.5 節：撿起不生成新實體 |
| 撿、丟、搬只在 Match 改；Client 不預測、照收到的寫；防複製六條 | 使用者（`-inventory-u4` (a)＋附帶要求） | 第 4.5、4.6 節 |
| scene 放戰利品點、Match 生成；固定物品才用 `Placed` | 使用者（`-inventory-u6` (a)） | 第 4.1 節（Q1） |
| 只有訓練圖在地上擺武器；PvP 地圖不擺 | 使用者（`-weapon-data-b` (3)） | 第 4.11 節 |
| 子彈在 I1 就是物品；子彈來源是訓練圖地上擺放、和武器一樣撿 | 使用者（`-inventory-i1-d` D2） | 第 4.5、4.11 節 |
| ~~I1、I2、存檔批接著合，中間不插別批~~（2026-12-01 解除，`v8-arch-gyo2-i1-b-lifted`）：相依照舊——I2 用 I1 的裝備欄、存檔批第 2 步等 I2；中間可插別批，換槍 #384 只等 I1 | 使用者（`-inventory-i1-b` B1；`-i1-b-lifted`） | 第 8、8.2 節 |
| 物品的可見性跟著持有者（net 提供跟隨，作者選關係）；相關性不用視線 | 使用者（`-net-relevance-not-line-of-sight`、`-net-relationship-approved`） | 第 4.7 節 |
| 一個 tick＝一次 commit，Client 一則結構更新整筆套用 | 使用者（`-net-relationship-qe-approved`、`-393-replace-scope`） | 第 4.6 節第 3 條 |
| 權威 hash 不依賴固定的玩法需求 | 使用者（`-authority-hash-not-fixed-needs`） | 第 4.2、4.11、6 節 |
| 這局結果寫不寫回由地圖或模式定；訓練圖不寫回（D2） | 使用者（`-inventory-settlement`、`-save-loadout-d`） | 第 9.1 節 W |
| 統合 S8：地上的物品＝沒有 `ItemIn`、有 `OnGround`；撿起＝拿掉 `OnGround`、插入 `ItemIn` | 統合宣告（已核准，`-inventory-i1-approved`） | 第 4.3、4.5 節 |
| 統合 S8 與第 5 節卡片自判：「訓練圖的那一把是 scene 物件、不是開局生成」 | 統合宣告的卡片自判（隨統合宣告核准） | **Q1 已定 A，改它**（第 4.1、9.2 節） |

### 2.2 Engine 還是作者

| 問題 | 誰要解決 | 理由 |
|---|---|---|
| 物品在哪裡、搬動不留中間狀態 | Kernel 已提供（#387 的關係、只能插入或拿掉） | 不加東西 |
| 物品跟著持有者被看見 | net 已提供（#393 的 `FollowTarget`、`WithholdEntity`） | 不加東西 |
| 地上的物品不擋人、但打得到 | 作者 | physics 的查詢吃作者的 `Query`（`SpatialQuery.hpp:1-13`）；avian 的 `Sensor` 也是「查詢看得到、移動自己濾掉」（第 5 節），不用在 Engine 加碰撞圖層 |
| 撿起的規則（放哪一格、併疊、口袋滿了） | 作者 | 遊戲規則 |
| 同一步兩人撿同一件 | 作者 | 遊戲的漏斗 System（#382 第 3.7 節），Kernel 的延後套用是已有的機制 |
| 物品從哪裡出現（擺放點、重生） | 作者 | scene 資料＋遊戲的 System |
| 撿起的冪等 | net 已提供（每 tick 輸入照 tick 消耗一次） | 不加東西 |

---

## 3. 範圍

| 做 | 不做（誰做） |
|---|---|
| 統合 S8：`OnGround`、地上物品的姿勢與碰撞體、`Walls` 排除地上的物品 | 丟棄（`G` 鍵）、死亡掉落、撤離時的物品處理（Q4 已定 A：排在批次表「背包／容器／搜屍（I4 起）」那段，一起設計，`-inventory-i2-q4`） |
| 玩法組 `pickups`：scene 的擺放點（`content` 固定內容、選填的 `respawn`，Q5）、開局生成、重生 | `content` 的擲骰寫法（戰利品表，I7）；`respawn` 的其他欄位（第 4.1.1 節，有點名的需要時） |
| 物品定義 `item.json` 加 `ground`（地上的大小與顏色） | 地上的武器畫模型（表現層之後；I2 畫方塊，第 4.10 節） |
| 撿起：`PickUpItems`、`PlanPickup`、併疊、口袋滿了（Q3）、空手撿到武器就拿在手上 | 容器、翻找、搬動（I4 起） |
| 交互射線看全部碰撞體；交互對象自帶距離的契約 `InteractionReach`（Q2 C）、門的 scene 資料可選 `reach`、`pickups` 組的 `reach` | 改模式的預設距離（不改，照舊 1.5 m） |
| Client：地上物品的方塊、提示「E 撿起 …」與「放不下」 | 撿起的聲音、動畫 |
| 開打前看得到地上的物品；地上那一疊的 `Stack` 大家都看得到 | 防透視（目前不考慮，`-net-relevance-not-line-of-sight`） |
| 訓練圖 scene 的擺放點與數值（第 4.11 節）；sandbox 開 `pickups` 組 | PvP 地圖擺物品（不擺，`-weapon-data-b` (3)） |
| 守恆測試（從這一批開始）、同一步兩人撿、重送／晚到／亂序 | 存檔的防複製第 5 條（存檔批） |
| 離線時那個玩家的物品（若 I1 沒處理，第 4.8 節） | 這局結果寫不寫回（存檔批） |

**不碰**：Kernel、net、physics_3d、authority（Engine 全部不改）；`PlayerInput` 與它的 codec（#384）；武器規則表 `weapon.json`；角色資料 `character.json`；I1 的 `CarriedAtEntry` 入口。

---

## 4. 設計

### 4.1 擺放：scene 的擺放點，Match 生成物品（Q1）

**例子**：訓練圖的出生點旁邊地上有一把射釘槍、兩盒釘子。玩家 A 撿走槍；30 秒後同一個地方又出現一把。

**A（已定）擺放點是 scene 物件，物品由 Match 生成**：

```json
{ "id": 201, "set": "pickups",
  "data": { "at": [6.5, 0.0, 5.5], "yaw": 0.0,
            "content": { "item": "nailer_v2", "rounds": 12 },
            "respawn": { "seconds": 30.0 } } },
{ "id": 202, "set": "pickups",
  "data": { "at": [7.0, 0.0, 5.0], "yaw": 0.0,
            "content": { "item": "nail_ammo", "count": 60 },
            "respawn": { "seconds": 15.0 } } },
{ "id": 203, "set": "pickups",
  "data": { "at": [7.4, 0.0, 5.0], "yaw": 0.0,
            "content": { "item": "nail_ammo", "count": 60 },
            "respawn": { "seconds": 15.0 } } }
```

- 欄位與之後怎麼擴充見第 4.1.1 節（Q5 定案後的形狀）。
- 讀檔時物品定義表已讀好（`LoadGameContent` 讀完物品表再讀 scene）；不認得的 `content.item` 是讀檔錯誤。**實作第 1 步要先查** `ParseScene` 的 reader 拿不拿得到物品表（`SceneReader` 的參數只有 `data`、`error`，`GameplaySets.hpp:43-48`）；拿不到就在 reader 只存字串、在 `LoadGameContent` 讀完兩邊時對照（I1 對照物品 `slots` 與角色裝備欄也是這個時機，I1 宣告第 3.2 節）。這一條不動共用形狀。
- 擺放點放在 `SceneEntity(id)`（兩端都有，`Placed`）：元件 `PickupPoint`（上面的資料，不是決策資料，進 scene digest）與 `PickupSlot{item, readyTick}`（現在在這個點上的那一件與下一次生成的 tick；只有 authority 寫）。Client 上的擺放點什麼都不做。
- `SpawnPickups`（authority：Match 與 Local World；`FixedUpdate/Update`，在 `UseWeapons` 之前）：每個擺放點，`PickupSlot.item` 是 0 而且到了 `readyTick` → 用 `ResolvePickupContent` 把 `content` 換成**一件物品的實例**（物品定義、`rounds`、`count`；和 I1 `CarriedItem` 的實例部分同一個形），再生成那一件物品實體（`Item`、`OnGround{at, yaw}`；武器加 `WeaponTiming{}`，有彈匣的加 `Magazine{rounds}`；可堆疊的加 `Stack{count}`），記進 `PickupSlot.item`。開局的 `readyTick` 是 0（第一個 fixed step 就生成；Match 要等牆蓋好，`SeatPlayers` 的同一個條件）。
- `PickupSlot.item` 指的那一件不再 `OnGround`（被撿走）或不存在（被併掉）→ `item = 0`；有 `respawn` 時 `readyTick = 現在＋respawn.seconds 換成的 tick`，沒有就不再生成（`readyTick` 設成最大值）。只撿走一部分的子彈（Q3 的 A）還在地上，不算離開。
- 擺放點的 id 從 201 起（scene-format 第 3 節的手寫約定加一行；門 1 起、靶子 101 起）。

#### 4.1.1 擺放點的資料形狀（Q5 定案：擺放點要可配置）

**決定（2026-12-01）：Q5 選 A**（HANDOFF `v8-arch-gyo2-inventory-i2-q5`）。原話「選A，不貴這個生成點需要可配置。」（「不貴」是「不過」的錯字，side chat 的判讀）。重生秒數是擺放點自己的資料；使用者追加「擺放點本身要可配置」——side chat 的理解：至少要不要重生、重生秒數、放哪一種物品，數量與之後 I7 的機率擲骰也算在內；哪些欄位進 I2 由卡片照範圍判，**契約要留得下這些配置、不寫死**。和 Q2 選 C 同一個思路：規則放在對象的資料上。

**契約**：一個擺放點＝**在哪裡**（`at`、`yaw`）＋**放什麼**（`content`）＋**要不要重生**（`respawn`）。三塊各自是物件，各自往裡面加欄位、或加新的寫法；`SpawnPickups` 只認「`content` 換出來的一件物品實例」與「`respawn` 給的下一次 tick」，不知道 `content`、`respawn` 裡面怎麼寫。

| 塊 | I2 放的欄位 | 意思與讀檔錯誤 | 之後怎麼加（不改契約） |
|---|---|---|---|
| 位置 | `at`（必填，`[x, y, z]`，地面上的點）、`yaw`（必填，弧度） | 不是有限數 → 錯誤 | — |
| `content`（必填） | **固定內容**：`item`（物品定義的 `id`，必填）；`rounds`（有彈匣的武器必填、其他不能給，0～彈匣容量）；`count`（可堆疊的必填、1～`stack`，其他不能給） | 驗法和 I1 的 `PlanCarried` 同一個函式（不認得的 `id`、`rounds` 超過或給錯對象、`count` 為 0 或超過或給錯對象）；`content` 裡有不認得的鍵 → 錯誤（`OnlyMembers`） | **I7 的擲骰**：`content` 多一種寫法 `{ "table": "<戰利品表名>" }`（`item` 與 `table` 只能有一個），`ResolvePickupContent` 多一個分支（擲骰的種子與戰利品表由 I7 定、表進 `rulesDigest`、擲骰結果不進）；`SpawnPickups`、`PickupSlot`、網路、撿起都不改。「數量隨機」也放在戰利品表裡，不在擺放點加欄位 |
| `respawn`（選填） | `seconds`（必填，正的有限數） | 沒有 `respawn`＝這一局只生成一次；`seconds` 不合法、或有不認得的鍵 → 錯誤 | 有點名的需要時在 `respawn` 裡加欄位（例：第一次生成也延遲、最多重生幾次），`SpawnPickups` 算 `readyTick` 的函式跟著加；契約不變（RC-PU5） |

- **要不要重生**＝有沒有 `respawn`；**重生秒數**＝`respawn.seconds`；**放哪一種物品、數量**＝`content`。使用者點名的四項都在資料上，程式沒有預設的秒數或物品。
- 程式的形：`PickupPoint{at, yaw, content, std::optional<PickupRespawn> respawn}`；`content` 是 `PickupContent`（這一批只有固定內容一種；I7 加擲骰時加一種）；`ResolvePickupContent(content, rules) → 一件物品的實例` 是唯一把 `content` 換成物品的地方。I7 若要擲骰的種子，加在 `ResolvePickupContent` 的參數，呼叫它的 `SpawnPickups` 改一行。
- 和 Unreal Tournament 的對應（side chat 網路查證，第 4.1 節的表）：`PickupFactory`＝擺放點、`InventoryType`＝`content`、`RespawnTime`＝`respawn.seconds`；Halo Forge 的 Respawn Rate／Place at Start 是 `respawn` 之後可以加的那種欄位。
- scene 的格式：`pickups` 的 `data` 是這個組自己的資料（`scene-format.zh-Hant.md` 第 2 節），scene 檔的 `version` 不變；`content`、`respawn` 多一種寫法或多一個欄位時，舊的 scene 照樣讀得懂。

**B 物品本身是 scene 物件（`Placed`）**：統合 S8 的原文與第 5 節的卡片自判。兩端從 scene 放好那一件，撿起後同一個實體帶 `Placed` 進背包。

| | A 擺放點＋Match 生成（推薦，已定） | B 物品是 `Placed` |
|---|---|---|
| U4 第 1 條「只有 Server 生成物品」 | 符合 | Client 也從 scene 放出物品（第一幀前），字面不符 |
| 地上的物品有幾種 | 一種：全部是 Match 生成的一般實體（擺放點、之後的掉落、I7 的戰利品點都是） | 兩種：`Placed` 的、一般的；`Placed` 帶進背包後，持有者不在時 net 只能「隱藏」不能刪（`Replication.hpp:551-557`），和 `WithholdEntity`「整個不送、已送過的刪掉」的語意不同，要另外查 #393 的 `Placed` 路徑 |
| 重生、每局重置 | 擺放點再生成一件 | `Placed` 的編號就是身分，撿走後不能再放同一個 id；要重生還是得有 Match 生成的路 |
| I7（隨機戰利品） | 只加「擲骰」 | 另做一條 |
| 代價 | 物品編號由 Match 配，sandbox 裡玩家的編號會往後移（核心 PvP 不開 `pickups`，不受影響）；擺放點多兩個元件（`PickupPoint`、`PickupSlot`） | 少一個玩法 System |
| 別家 | Unity：prespawn 適合「長存、不常換」的東西，會被刪掉再換的建議改成 server 的 runtime spawner（`ghost-spawning.md:136-151`） | Unity：prespawn 的例子有 weapon pickups（`ghost-spawning.md:41`）；lightyear `PreSpawned`、replicon `Signature` 用 hash 配對兩端各自生成的實體（第 5 節） |

推薦 A。機制上 B 會讓「地上的物品」分成兩種、各走一條網路路徑，而且重生仍要 A 的那條路；A 和 U6、U4 第 1 條一致。**A 改的是已核准的統合 S8 與一條卡片自判**，所以交使用者。

**決定（2026-12-01）：A**（HANDOFF `v8-arch-gyo2-inventory-i2-q1`）。原話「照建議」；使用者先要 side chat「先去確認細節，可以上網查」，看過查證結果才回答。統合宣告 S8 照第 9.2 節的 diff 改。

**商業遊戲的對照（side chat 網路查證；本卡沒有重查，沒有源碼）**：

| 遊戲 | 做法 | 和 A 的對應 | 出處（side chat 列的） |
|---|---|---|---|
| DayZ | 生成點和 `types.xml` 的 `nominal`／`restock`／`lifetime` 分開，由 Server 生成並回收 | 擺放點＝生成點；數量與重生是資料 | DayZ 主機商指南 |
| Unreal Tournament | `PickupFactory` 帶 `InventoryType` 與 `RespawnTime`；玩家丟下的東西另用 `DroppedPickup` | `PickupFactory`＝擺放點，`RespawnTime`＝Q5 的 `respawn.seconds`；丟下的物品是另一條（Q4：丟棄排在「背包／容器／搜屍（I4 起）」那段） | beyondunreal wiki |
| Halo Forge | 擺放的物件帶 Respawn Rate／Place at Start，實際上是生成點 | 編輯器裡看起來在擺物品，存下來的是擺放點——之後的地圖工具可照這個形（工具產出 `pickups` 物件，AGENTS §1.7） | halopedia、forgehub |
| 逃離塔科夫 | 社群的 SPT 用每個位置的機率池；官方機制未確認 | I7 的戰利品點（擲骰）是同一條路 | SPT 2.3.0 release notes |

### 4.2 物品定義加 `ground`

`items/<i>/item.json` version 1 → 2，加必填的 `ground`：

```json
{ "version": 2, "id": "nailer_v2", "slots": ["primary"], "weapon": "nailer_v2/weapon.json",
  "ground": { "size": [0.5, 0.12, 0.2], "color": [0.35, 0.35, 0.4] } }
{ "version": 2, "id": "nail_ammo", "slots": ["pocket"], "stack": 60, "ammo": { "caliber": "nail" },
  "ground": { "size": [0.2, 0.12, 0.15], "color": [0.75, 0.6, 0.2] } }
```

- `size`：放在地上時的方塊（寬、高、深，公尺，都是正數）；撿起的射線打它。`color`：Client 畫方塊的顏色（0～1）。
- **必填**：每件物品都可能在地上（之後的丟下、掉落），沒有 `ground` 的物品沒有地方畫、也撿不到。
- `rulesDigest` 收 `size`（影響誰撿得到）；`color` 不收（只是畫面，照門的 `color`）。標籤 `rules/3` → `rules/4`。

### 4.3 地上的物品：`OnGround`、姿勢與碰撞體

| component | 在哪 | 內容 | 權威 | 複製 | 回滾 |
|---|---|---|---|---|---|
| `OnGround` | 地上的物品 | `position`（`Vec3`，方塊底面的中心）、`yaw` | Mark（不回滾） | 公開，Codec 1 | 不（只在 Match 改，U4） |
| `Collider`、`Transform`、`Interactable` | 地上的物品 | 從 `OnGround`＋`ground.size` 算出 | 不是決策資料（推導） | 不複製，兩端自己算 | — |

- `PoseGroundItems`（兩端，`FixedUpdate/First`，照 `PoseDoors`）：有 `OnGround` 的物品，`Transform`＝`position`＋半個高度、繞 +Y 轉 `yaw`；`Collider`＝`ground.size` 的方塊；加 `Interactable`。沒有 `OnGround`、卻還帶著這三個的（剛被撿走）→ 拿掉。所以 Client 不必等任何訊息就能讓射線打到它。
- **不擋人、不擋子彈**：`Walls` 改成 `Query<Read<Collider>, Read<Transform>, Without<ChildOf>, Without<OnGround>>`（`Sight.hpp:21`，遊戲的型別別名；移動、開槍、門、出生點全部跟著）。
- 物品進出 `OnGround` 只在 `SpawnPickups`、`PickUpItems`（以及第 4.8 節的離線處理）。

### 4.4 撿起的交互：E、準心、距離（Q2）

- **鍵**：`E`（`kPressInteract`），和門同一個鍵；`PlayerInput` 不改（不碰 #384 的 codec）。
- **看準心**（卡片自判）：用同一套骨架——視線射線打到的第一個碰撞體，是 `Interactable` 才算。理由：兩端同一條規則（Client 的提示用同一個函式）；地上有好幾件時，看哪一件就撿哪一件，不用另訂「最近的那一件」的規則；門已經這樣做。對照：lightyear 的範例用距離自動抓（`timeline_switch/src/server.rs:24-27`、`:54-136`），範例裡也沒有同一步兩人抓同一塊的防護（`:110-133`）。
- **射線看全部碰撞體**：`FindInteraction` 的第一個參數從 `Walls` 改成 `Colliders`（`Query<Read<Collider>, Read<Transform>, Without<ChildOf>>`，就是改之前的 `Walls`）。所以「第一個碰到的碰撞體」包含地上的物品，牆、門擋在前面時一樣擋住。門、牆的結果不變（它們本來就在裡面）。這是 avian 的做法：查詢預設看得到 sensor（`avian/src/spatial_query/query_filter.rs:35-54`、`:97-101`），移動自己濾掉（`avian/src/character_controller/move_and_slide.rs:81`）。
- **距離（Q2，已定 C）**：交互對象自帶距離。

**決定（2026-12-01）：C**（HANDOFF `v8-arch-gyo2-inventory-i2-q2`）。原話「我想選C，為何可互動不只這幾個，先把契約建立好。」理由：之後能互動的不只門和物品，建機制這一輪先把契約立好；卡片原推薦 A 的理由「現在只有兩種對象」被這一點蓋過。細節（預設值、門與物品怎麼填）交卡片判，照 AGENTS §1.10（預設方便、不綁作者）。

比過的（修訂 0 的表）：A sandbox 的 `interaction.reach` 改 2.0（門也跟著變遠）；B 維持 1.5（要蹲下才撿得到地上的）；C 每個目標自己的距離（選）。

**契約**（交互骨架，`world/Interaction.hpp`）：

```cpp
// How far a player reaches this target (metres from the eye), when it is not the mode's default (InteractionRules).
struct InteractionReach final {
    float metres = 0.0F;
};
```

- 交互對象（`Interactable`）可以帶 `InteractionReach`；沒帶的用 `InteractionRules::reach`（模式配置 `sets.interaction.reach`，意思改成「預設距離」；鍵名不改，資料格式不變）。`Interactable` 照舊是標記，距離另放一個元件——照 Bevy 的「選填元件＝覆寫」：沒有就用預設，作者想給才給。
- **判法**（`FindInteraction`）：射線打到 `max(預設距離, 世界裡 InteractionReach 的最大值)` 為止；**第一個**碰到的碰撞體是 `Interactable`，而且碰到的距離 ≤ **它自己的**距離（沒帶就是預設距離）→ 交互對象；否則沒有。地板平面在它前面時一樣擋住。
  - 第一個碰到的不是交互對象、或超過它自己的距離 → 沒有，不往後找（牆、門擋在前面時，後面的物品撿不到）。
  - **世界裡沒有任何 `InteractionReach` 時，射線長度＝預設距離，和現在逐步相同**：門的行為不變，這是第 6.1 節的接住點。
- Match 的 `JudgeInteractions` 與 Client 的 `FocusInteraction`（`InteractionView.cpp:39-42`）都只呼叫 `FindInteraction`，所以兩端同一條規則；兩個 System 的參數多一個 `Query<Read<InteractionReach>>`。
- 距離必須是正的有限數（讀檔錯誤，照 `ReadInteraction` 的判法，`Interaction.cpp:72-75`）。

**預設值：1.5 m 不改**。根據：現在 sandbox 的門就是用程式的 1.5（`Interaction.hpp:26-28`、`modes/sandbox.json` 的 `"interaction": {}`），門宣告的測試 `[pvp-door-reach]` 以它為準；改預設會改門的行為，卻沒有被點名的需要。需要更遠的對象自己帶。

**門**：scene 的門資料加**選填**的 `reach`（`ReadDoor`，`Doors.cpp:101-133`）；有就放 `InteractionReach`，沒有就用預設。訓練圖的門**不填**——行為不變，不用另證。加這一欄是讓「每種交互對象都能自帶距離」在第二種對象上也走得通（門宣告的 `DoorShape` 不變；`reach` 進門的 scene digest）。

**地上的物品**：`pickups` 組的模式設定加選填的 `reach`（`sets.pickups.reach`，公尺）；`PoseGroundItems` 給每件地上的物品放 `InteractionReach{reach}`（沒填就不放、用預設）。sandbox 填 **2.0**。根據：站著眼睛 1.6 m（`character.json:10`）、方塊頂約 0.12 m，2.0 m 時水平約 1.3 m 撿得到；1.5 m 站著碰不到地面。
- 距離放在組的設定、不放在 `item.json`：要多遠是「躺在地上」這件事決定的（眼睛到地面的高度），不是物品的種類；之後掉落的物品不經過擺放點，也一樣拿得到這個值。有點名的需要（某個擺放點放在桌上、要不同距離）時，擺放點資料再加選填的 `reach`（RC-PU4）。

| | 門 | 地上的物品 |
|---|---|---|
| 距離從哪來 | scene 資料選填 `reach`；訓練圖不填 → 預設 1.5 | `sets.pickups.reach`；sandbox 填 2.0 |
| 誰放 `InteractionReach` | `ReadDoor` 的 `put`（兩端） | `PoseGroundItems`（兩端，推導，不是決策資料） |

核心 PvP 不開 `interaction`、`pickups`，不受影響。

### 4.5 撿起的規則：`PlanPickup` 與 `PickUpItems`（Q3）

**`PlanPickup(rules, 持有者身上的物品, 地上那一件) → PickupPlan`**（純函式，Match 與 Client 的提示共用）：

- **不能堆疊的物品**（武器）：裝備欄裡第一個（照角色資料的格序）**空的、種類在物品 `slots` 裡**的格 → 整件放進去；沒有 → `Refused{NoSlot}`。
- **可堆疊的物品**（子彈，Q3）：
  - **A（已定）先併、再放、剩的留下**：先依格序加進身上**同一個物品定義**的疊（不是只看 `caliber`：之後同口徑可以有不同的彈），每疊加到 `stack` 為止；還有剩 → 整件（剩下的數量）放進第一個能放的空格；還有剩、而且沒有空格 → 地上那一件留著、`count` 減掉已併走的。一發都放不下 → `Refused{NoRoom}`。
  - **B 全部放得下才撿**：併疊＋空格容納不了整疊時，什麼都不動、`Refused{NoRoom}`。
  - A 的取捨：撿子彈「能拿多少拿多少」，地上不會多出新實體（剩下的就是原本那一件）；B 的取捨：規則更短，但口袋差一點裝不下時一發都拿不到。對照：flecs 的工廠範例照容量搬能放的、其餘留著（`flecs/examples/cpp/game_mechanics/factory/src/main.cpp:211-237`）；flecs 的背包範例併疊沒有上限（`inventory_system/src/main.cpp:133-155`）；塔科夫撿彈怎麼處理，未查證（沒有源碼）。
  - **決定（2026-12-01）：A**（HANDOFF `v8-arch-gyo2-inventory-i2-q3`）。原話「照建議」。先疊進身上同種的疊、再放空格，放不下的留在地上；留在地上的仍是原本那一件，只是數量變少，不產生新實體。side chat 提到 Minecraft、塔科夫也會合併同種的疊——**side chat 的記憶，未查證**（本卡沒有這兩款的源碼或可靠來源；可查證的對照只有上面 flecs 的兩個範例）。
- 回傳：要加到哪幾疊各多少、整件放哪一格（或不放）、地上剩多少、要不要設 `ActiveItem`。

**`PickUpItems`**（authority：Match 與 Local World；`FixedUpdate/PostUpdate`，在 `JudgeInteractions` 之後，`pickups` 組）：

1. 照 `Interacted` 的順序（actor 由小到大，`Interaction.hpp:31-37`）處理目標有 `Item`＋`OnGround` 的。
2. 這一步已經被拿走的（自己記一個集合）跳過——Kernel 的結構變更延後套用（#382 第 3.7 節），後到的人看到的還是「在地上」。
3. `PlanPickup`；拒絕就什麼都不做。
4. 併疊：直接寫那幾疊的 `Stack`（值的寫入立刻生效，同一步後面的人看到新的數量），地上那一件的 `Stack` 減掉；地上剩 0 → 刪掉那一件（Match 刪，U4 第 1 條）。
5. 整件放進一格：同一個命令批裡拿掉 `OnGround`、插入 `ItemIn{actor, slot}`（#387：再插入就是搬動）。武器的 `WeaponTiming` 歸零（地上不會在換彈）。
6. 撿到的是武器、而且 actor 的 `ActiveItem` 是 0（空手）→ 設成那一格（I1 的「第 1 個有武器的格」的同一條規則，`FirstWeaponSlot`）。`ActiveItem` 會回滾，Client 由 Match 的值修正。
7. 拒絕時發 `PickupRefused{actor, target, reason}`（決策訊息，照 `Interacted` 的登記；給 Client 的提示用，第 4.10 節）。

**實例狀態的驗法共用**：擺放點的 `rounds`／`count`（第 4.1 節）和 I1 的 `PlanCarried` 用同一個函式驗（不認得、`rounds` 大於彈匣、給沒彈匣的、`count` 為 0 或超過 `stack`、給不能堆疊的）。

### 4.6 防複製六條（U4）的對照

| # | 要求 | I2 怎麼做 | 驗證 |
|---|---|---|---|
| 1 | 只有 Server 生成、刪除物品 | `SpawnPickups`、`PickUpItems`、離線處理都是 authority System（網路端只在伺服器跑，`SetSystemMount::authority`，`GameplaySets.hpp`）；Client 的 Sim World 不登記它們的執行 | Client 的物品數只因收到的結構改變（[pu-client-never-spawns]）；突變：`PickUpItems` 在 Client 也跑 |
| 2 | 請求有編號、冪等 | 撿起走每 tick 的輸入：同一個 tick 只消耗一次，重複的格丟掉，漏格時一次性按鍵被清掉（`InputOptions::held`）；目標已不在地上的 `Interacted` 被拒 | 重送／晚到／亂序同一個 `E` → 只撿一次（[pu-input-replay]） |
| 3 | 搬動＝改一個值、沒有中間狀態 | 拿掉 `OnGround`＋插入 `ItemIn` 在同一個命令批；net 一個 tick 一次 commit，Client 一次套用 | 每一步、兩端，每件物品**恰好**有 `ItemIn`、`OnGround` 其中一個（守恆的不變式 a）；突變：拆成兩步 |
| 4 | 同一步兩人拿同一件，固定順序、後者被拒 | 第 4.5 節第 1、2 步 | [pu-same-step-two-players]（武器：只有一人拿到；子彈：總數守恆）；突變：拿掉「已被拿走」的集合 |
| 5 | 存檔與場上只有一個來源 | 不在 I2（存檔批） | — |
| 6 | 物品位置不進回滾 | `OnGround`、`ItemIn`、`Item` 都不回滾；回滾只改 `ActiveItem`、`Magazine`、`WeaponTiming`、`Stack` 的值 | Client 回滾跨過撿起的那一 tick 時物品不多、不少（[pu-rollback-across-pickup]） |

### 4.7 網路與可見性（照 #393）

- **地上**：沒有 `ItemIn`，不跟隨，照它自己的 `PeerVisibility`。開打後全部都送（`ShowPlayers`，I1 `dcf9d274` `PvpWorld.cpp:941-977`）。**開打前**：`ShowPlayers` 現在只給自己的玩家與 `Placed`；加上「有 `OnGround` 的物品」（卡片自判：地上的東西和擺設一樣不藏；統合第 6 節也提醒過這一點）。
- **地上那一疊的數量**：`Stack` 是私人元件；地上沒有持有者，`ShowPlayers` 對每個連線 `ShowPrivate<Stack>(地上的那一件)`，讓提示寫得出「釘子 ×60」、Client 的 `PlanPickup` 算得出放不放得下（卡片自判：私人是為了藏「別人身上有多少」，地上的不屬於任何人）。地上武器的 `Magazine` 不給看（要撿起來才知道剩幾發）。
- **撿起**：插入 `ItemIn` → 開始跟隨持有者（`FollowTarget`）；持有者不在那個 Client 時整件扣下（`WithholdEntity`），和 I1 身上的物品一樣。私人元件改成只給持有者的連線看（`ShowPlayers` 已照 `HeldItems` 做）。
- **同一 tick 的「拿掉 `OnGround`＋插入 `ItemIn`」**：tick＝commit，Client 一次套用（`-net-relationship-qe-approved`）；同號的「拿掉又放回」照淨結果處理（`-393-replace-scope`）。I2 不需要替換。
- **生成**：擺放點生成的物品是一般實體，照一般實體複製；`Placed` 只在擺放點上，擺放點沒有複製的元件，伺服器不送它任何東西。

### 4.8 離線的那個玩家的物品（I1 的缺口）

- **現況**：連線結束、沒有人接手時，`SeatPlayers` 刪掉玩家（I1 `dcf9d274` `PvpWorld.cpp:894-895`）。`ItemIn` 是 `Detach`（統合 S4），Kernel 拿掉物品的 `ItemIn`，物品留在 Match：沒有 `ItemIn`、沒有 `OnGround`。開打後照全送規則送到每個 Client（Client 的讀法不畫它）；Match 上永遠不會被清掉。
- 統合第 6 節寫「I1 沒有丟下，玩家也不被刪（重生不刪實體），所以 I1 不受影響」——重生不刪是對的，**離線會刪**這一點漏了。
- **建議**：I1 就處理——`SeatPlayers` 刪玩家的同一個命令批裡，把它 `HeldItems` 裡的物品一起刪（`聯機中途退出＝死亡＝全丟`，`-save-loadout-rules`；要不要改成「掉在地上」，在批次表「背包／容器／搜屍（I4 起）」那段和丟棄、死亡掉落一起定（`-inventory-i2-q4`））。不能把 `ItemIn` 改成 `Despawn`：統合 S4 選 `Detach` 是為了之後屍體掉落。
- I1 沒處理的話，I2 第 1 步做同一件事，並在第 8 節第 1 步做。這是 I1 的範圍內的缺口，所以不另交決定；主會話轉 I1 卡時，由 I1 卡判斷放 I1 或 I2。

### 4.9 重生（Q5）

| | A 擺放點可選重生秒數（已定，資料形狀見第 4.1.1 節） | B 不重生，每局固定 |
|---|---|---|
| 訓練圖 | 子彈打完、槍被拿走後，等一下又有；多人 sandbox 每個人都拿得到 | 一局裡第一個人拿走就沒了；Local（單機）每次進場會重新生成 |
| 防複製 | 生成是「生成規則」，守恆測試把它算進總數 | 不變 |
| 和寫回存檔（W）的關係 | 訓練圖若寫回，可以反覆撿 Nailer 帶走；商人本來就免費、可重複給 Nailer＋120 發（`-save-loadout-rules`），現在沒有經濟上的差別 | 沒有這個問題 |
| 別家 | 七家源碼都沒有計時重生的範例（偵察 grep `respawn|regrow|resupply|reappear`）；Unity 只建議「會長回來的東西關掉、不要刪」（`ghost-spawning.md:146`） | — |
| 同一張圖的前例 | 靶子 `reset_seconds`（`scenes/pvp_arena.json`；`world/Targets.hpp`） | — |

推薦 A：秒數是資料，不填就是 B 的行為；同一張圖的靶子已經用一樣的形。

**決定（2026-12-01）：A，擺放點要可配置**（HANDOFF `v8-arch-gyo2-inventory-i2-q5`，原話見第 4.1.1 節）。訓練圖的初值照第 4.11 節：槍 30 秒、子彈 15 秒。

### 4.10 Client：畫面與提示

- **畫面**：每件 `OnGround` 的物品畫成 `ground.size` 的方塊、`ground.color` 的顏色，照門與靶子的畫法（卡片自判：訓練圖現在是灰盒，門、靶子都是色塊；地上的武器畫模型要另外定擺姿、`world` 定義檔是手持用的，屬於表現層之後的批）。
- **提示**：焦點（`FocusInteraction`，同一個 `FindInteraction`）是地上的物品時，`PromptPickups` 寫「E 撿起 Nailer」「E 撿起 釘子 ×60」；Client 用同一個 `PlanPickup` 算出放不下時寫「放不下」。文字放 `ui/` 的資料檔（照門的提示）。
- 收到 `PickupRefused` 時不另外顯示（提示已經寫了放不下）；它是給測試與之後的 HUD 用的。若實作時發現 `PickupRefused` 沒有讀者，就照「在嗎？」拿掉它（第 8.1 節的停止條件不含它）。
- 撿起後 HUD 的備彈數照 I1（走 `HeldItems` 加 `Stack`）。

### 4.11 訓練圖的資料（數值都在資料）

| 項目 | 值 | 放哪 | 理由 |
|---|---|---|---|
| 武器 | 1 把 `nailer_v2`，`rounds` 12（滿的） | `scenes/pvp_arena.json` | 使用者：「在地圖上加一把武器」（`-weapon-data-b`） |
| 子彈 | 2 盒 `nail_ammo`，每盒 60 發 | 同上 | 一盒＝一疊上限（`item.json` 的 `stack` 60）；兩盒＝商人給的 120 發 |
| 重生 | Nailer 30 秒、子彈 15 秒 | 同上 | 卡片取的值；靶子是 3～5 秒，物品慢一點避免一直撿 |
| 位置 | 出生點 (5, 0, 5) 旁、門與靶子之間的空地（實作時在畫面上確認不和牆重疊） | 同上 | 進場就看得到 |
| 地上物品的距離 | 2.0 m（Q2 C） | `modes/sandbox.json` 的 `sets.pickups.reach` | 第 4.4 節；門不填、用預設 1.5 |
| 開 `pickups` 組 | sandbox 開、核心 PvP 不開 | `modes/sandbox.json` | 只有訓練圖擺物品 |

程式裡沒有「1 把」「2 盒」「60」這些常數；權威 digest 只多 `OnGround` 一種 per-component 的 `HashValue`，擺幾件都不改 hash 的程式（`-authority-hash-not-fixed-needs`）。

---

## 5. 成熟方案（源碼，偵察 Opus／high 讀的；路徑相對 `~/Code/GitHome`）

| 問題 | 別家 | GYO 怎麼取 |
|---|---|---|
| 不擋人的碰撞體、查詢看不看得到 | avian：`Sensor` 是標記元件，不產生碰撞回應（`avian/src/collision/collider/mod.rs:455-484`）；空間查詢**預設包含** sensor，濾法是圖層、排除實體或 predicate（`spatial_query/query_filter.rs:35-54`、`:97-101`；`system_param.rs:200`）；`move_and_slide` 自己 `Without<Sensor>`（`character_controller/move_and_slide.rs:81`）。rapier：預設也打得到 sensor，`QueryFilterFlags::EXCLUDE_SENSORS` 才濾（`rapier/src/pipeline/query_pipeline.rs:601-626`、`:678-691`）。Godot：射線預設**不**看 Area（`godot/scene/3d/physics/ray_cast_3d.h:70-71`）。Jolt：查詢不看 sensor 旗標，自己用圖層濾（`JoltPhysics/Docs/Architecture.md:400-414`） | 照 Bevy 生態（avian）：交互的射線看全部，`Walls`（移動、開槍）濾掉 `OnGround`。physics 的查詢本來就吃作者的 `Query`，不加碰撞圖層 |
| 撿起的方式 | lightyear `timeline_switch`：Server 決定、2.0 m 內最近的自動抓、按 E 丟下；抓的時候插入 `CarriedBy`、`ControlledBy`（`lightyear/examples/timeline_switch/src/server.rs:24-27`、`:54-136`） | 撿起由 Server 決定（同）；用看準心＋E（門的骨架），不自動抓（第 4.4 節） |
| 撿起時的同步 | Unity：撿槍把槍加進玩家的 `GhostGroup`，丟下拿掉；沒有 group 會「手先到、槍後到」（`com.unity.netcode/Documentation~/ghost-groups.md:21-33`、`:38-80`）；預測撿球會猜錯，建議等 Server 確認（`prediction-details.md:34-44`） | #393 的跟隨＋一個 tick 一次 commit 對應 GhostGroup；撿起不預測（U4） |
| 場景放好的 vs 執行時生成的 | Unity：prespawn 兩端都載入，適合長存的東西；會被刪掉再換的，建議改成 server 的 runtime spawner（`ghost-spawning.md:136-151`）；限制：同位置同旋轉不能兩個、編號照 subscene 的區段（`:160-197`）。lightyear `PreSpawned` 用 hash 配對兩端各自生成的（`crates/replication/replication/src/prespawn.rs:31-36`、`:180-260`）；replicon `Signature` 同理（`bevy_replicon/src/shared/replication/signature.rs:15-51`） | 擺放點（不會變的）是 scene 物件；物品（會被拿走、會重生的）由 Match 生成（Q1 的 A） |
| 同一步兩人撿同一件 | 七家源碼都沒有 Server 端的固定順序範例（偵察 grep `two clients|race|same time|conflict`）；lightyear 範例只看 `block_owner.is_some()`，走延後的 `Commands`，同一 tick 兩個人可能都抓到、後插入的贏（偵察的推論，`timeline_switch/src/server.rs:110-133`） | 漏斗 System 自己記「這一步已被拿走」（#382 第 3.7 節）；這是和別家不同之處：別家沒有寫，GYO 有測試與突變守它 |
| Client → Server「我要用這個實體」 | replicon `add_mapped_client_event`（`src/shared/message/client_event.rs:19-51`）；lightyear `register_event().add_map_entities()`（`crates/transport/messages/src/trigger.rs:37-55`）；Unity RPC 帶 `ghostMap`（`Runtime/Rpc/IRpcCommand.cs:135-141`） | 撿起不需要：視線射線在 Match 上算，Client 只送「這一 tick 按了 E」（每 tick 輸入，門已是這樣）。I4 的搬動才要可靠訊息 |
| 併疊 | flecs 背包：同種就加過去、刪掉來源，沒有上限（`flecs/examples/cpp/game_mechanics/inventory_system/src/main.cpp:107-155`）；flecs 工廠：照 `max_stack` 搬能放的、剩的留著（`factory/src/main.cpp:107`、`:211-237`） | Q3 的 A＝工廠的形＋背包的「同種併過去」 |
| 計時重生 | 都沒有（偵察 grep `respawn|regrow|resupply|reappear`） | 照同一張圖的靶子 `reset_seconds` |

**沒查到的**：bevy、avian、replicon、Godot 都沒有撿起的範例（偵察 grep `pickup|pick_up|PickUp`）；Unity 沒寫 prespawn 換擁有者時怎樣；lightyear 的 replication 沒有權限轉移的介面。塔科夫的撿起、撿彈、口袋滿了的行為未查證（沒有源碼）。

---

## 6. 判定與比對值

- `rulesDigest`：`rules/3` → `rules/4`；物品定義多收 `ground.size`；`pickups` 組的設定（`reach`）照組的 `readMode` 進 sandbox 的 `rulesDigest`（`GameplaySets.hpp` 的 `SetData::digest`）；`interaction.reach` 的值不變。值會變。
- 門的 scene digest：門的 `reach` 有填時才收（沒填時 digest 的組成照舊；訓練圖的門不填，值不變）。實作時照 `HashValue` 的寫法讓「沒有」和「有」分得開。
- `sceneDigest`：`pickups` 組的擺放點（`at`、`yaw`、`content` 的寫法與欄位、`respawn` 有沒有與 `seconds`）進 sandbox 的 scene digest（有沒有 `respawn` 要和 `seconds` 分得開）；核心 PvP 不開這一組，不受影響（`scene-format.zh-Hant.md` 第 4 節）。
- 每一步的權威 digest：多 `OnGround` 與 `PickupSlot` 的 per-component `HashValue`（`Collider`、`Transform`、`Interactable` 是推導的，不 Mark）。核心 PvP 沒有地上的物品、沒有擺放點，digest 的值不變。
- 協議雜湊與一致性指紋：多登記 `OnGround`（複製）、`PickupPoint`、`PickupSlot`、`Sensor`、`InteractionReach`，值會變（每個 World 都登記每個組，`GameplaySets.hpp:3-7`）。（修訂 0 列的 `PickupRefused` 實作時沒有做，第 11 節。）

### 6.1 改判定的檢證

| 改了的判定 | 守的性質 | 放寬的面 | 收緊的面 | 放寬的性質誰接住 | 證據 |
|---|---|---|---|---|---|
| `Walls` 加 `Without<OnGround>` | 牆擋人、擋子彈、擋門的轉動 | 有 `OnGround` 的碰撞體不擋 | — | 只有地上的物品帶 `OnGround`；牆、門、靶子、玩家都不帶 → [pu-ground-not-wall]（地上的物品不擋移動、不擋子彈）＋既有的牆、門、靶子測試照舊通過；核心 PvP A/B 逐位元相同（第 7.2 節） | 實作後在第 10 節記 |
| `FindInteraction` 從 `Walls` 改看全部碰撞體 | 交互打到「第一個碰到的碰撞體」 | 範圍多了地上的物品 | — | 門的交互測試照舊（門本來就在兩個集合裡）；[pu-wall-blocks-pickup]（牆在物品前面時撿不到） | 同上 |
| 交互距離從「模式一個值」改成「對象自己的，沒有用預設」（Q2 C） | 超過距離的對象不能交互 | 帶 `InteractionReach` 而且比預設遠的對象，超過預設也交互得到 | 帶得比預設近的對象，在預設內也可能交互不到 | 沒有任何 `InteractionReach` 時射線長度＝預設、判法和現在逐步相同 → 既有 `[pvp-door-reach]`、`[pvp-door-wall-between]` 不改判定照舊通過；`[pu-reach-own]`（自帶距離內外、自帶得比預設近、前面有牆或門時擋住） | 同上 |
| 物品定義 version 1 → 2、`ground` 必填 | 讀檔錯誤一種一案 | — | 少 `ground` 變成讀檔錯誤 | I1 的讀檔測試照新版本改資料（不改判定） | 同上 |
| `ShowPlayers` 開打前多送地上的物品 | 開打前只看得到自己與擺設 | 多了地上的物品 | — | 地上的物品沒有秘密（訓練圖的 scene 兩端都讀得到）；[pu-visible-before-start] | 同上 |

既有測試若因 sandbox 多了物品實體、編號位移而要改期望值，改之前照這張表補一列，不先改測試。

---

## 7. 測試、守恆、突變

### 7.1 新測試（本機＋L1 三平台；network 照檔案原本的標籤）

| 名字（暫定） | 驗什麼 |
|---|---|
| `[pu-read-*]` | 擺放點與 `ground` 的讀檔錯誤，一種一案（缺 `content`、`content` 有不認得的鍵、不認得的 `content.item`、`rounds`／`count` 的各種不合法、`respawn.seconds` 不是正數、`respawn` 有不認得的鍵、`size` 不是正數、`color` 超出範圍、缺 `ground`） |
| `[pu-plan-*]` | `PlanPickup`：武器放第一個能放的空格；沒有格被拒；子彈依格序併疊、剩的放空口袋、還剩留在地上（Q3 A）；只併同一個物品定義；不超過 `stack` |
| `[pu-local-pickup]` | Local World：走到槍前看著它按 E → 槍在主武器欄、`ActiveItem` 指它、地上沒有了；再撿子彈 → 進口袋；換彈從撿到的子彈扣 |
| `[pu-ground-not-wall]` | 地上的物品不擋移動、不擋子彈 |
| `[pu-wall-blocks-pickup]` | 牆或關著的門在物品前面時撿不到 |
| `[pu-reach-own]` | Q2 C 的契約：對象自帶距離內交互得到、外交互不到；帶得比預設近的在預設內交互不到；沒帶的用預設；第一個碰到的是牆、門或超過自己距離的對象時，後面的對象交互不到 |
| `[pu-reach-ground]` | 站著看著 2.0 m 內地上的物品撿得到（sandbox 的 `pickups.reach`） |
| `[pu-read-reach]` | `pickups.reach`、門的 `reach` 不是正的有限數 → 讀檔錯誤 |
| `[pu-same-step-two-players]` | Match：兩人同一步撿同一把 → 編號小的拿到、另一人什麼都沒有、`ActiveItem` 不變；同一盒子彈 → 總數守恆 |
| `[pu-respawn]` | 撿走後 `respawn.seconds` 那一步再生成一件（內容照 `content`）；只撿走一部分不重生；沒有 `respawn` 不再生成 |
| `[pu-leave-removes-items]` | 連線結束的玩家的物品被刪、沒有留下孤兒（第 4.8 節；I1 已處理時改成確認 I1 的測試在） |
| `[pu-visible-before-start]` | 開打前 Client 看得到地上的物品與地上那一疊的數量 |
| `[pu-client-never-spawns]` | Client 的物品實體只因收到的結構增減 |
| `[pu-input-replay]` | 同一個 `E` 重送、晚到、亂序 → 只撿一次 |
| `[pu-rollback-across-pickup]` | Client 回滾跨過撿起的那一 tick，物品不多不少、`ActiveItem` 收斂到 Match 的值 |
| `[pu-prompt]` | Client 的提示：「E 撿起 …」、「放不下」 |
| `[pu-conservation]` | 守恆（下面） |

**守恆測試 `[pu-conservation]`**：固定種子的隨機腳本，1 個 Match＋2 個 Client（loopback，`network` 標籤），sandbox 的測試 scene（擺放點多放幾件、重生秒數短），隨機移動、轉視角、按 E、開槍、換彈、斷線又連回，跑 N 步（N 實作時定，目標本機 1 分鐘內）。每一步檢查：

- (a) Match 上每件物品**恰好**有 `ItemIn`、`OnGround` 其中一個；
- (b) 沒有兩件物品在同一個 (holder, slot)，`slot` 的種類在物品的 `slots` 裡；
- (c) 子彈守恆：Σ 地上與身上的 `Stack.count`＋Σ `Magazine.rounds`＋已打出的發數＋離線時隨物品刪掉的發數＝擺放點生成過的總發數（含武器生成時的彈匣）；
- (d) 物品數只因：擺放點生成（＋1）、子彈疊被併掉或打到 0（−1）、離線（−那個人的件數）而變；
- (e) 每一疊 1～`stack`（Client 預測裡的 0 除外）；
- (f) Client 收斂後（停止輸入幾步）和 Match 的物品集合、每件的位置（`ItemIn`／`OnGround`）、看得到的狀態相同。

### 7.2 核心 PvP 不變的證明

核心 PvP 不開 `pickups`、`interaction`，沒有地上的物品；改到它的只有 `Walls` 的型別與 `FindInteraction` 的參數。照 I1 第 6 節的腳本（每人用入口拿一把 Nailer 與子彈）跑改前、改後，`res` 行與 coverage 行逐行相同、子彈守恆的行全部成立（Linux 主機）。`rulesDigest` 的值因物品表多 `ground` 而變（預期）。

### 7.3 突變（D184：新的、find 在改動範圍、殺它的測試被改）

| 突變 | 應該被誰殺 |
|---|---|
| 拿掉「這一步已被拿走」的集合 | `[pu-same-step-two-players]` |
| 拿掉 `OnGround` 與插入 `ItemIn` 拆到兩步 | `[pu-conservation]` (a) |
| 併疊時不減地上那一疊 | `[pu-conservation]` (c)、`[pu-plan-*]` |
| 併疊不看 `stack` 上限 | `[pu-plan-*]`、`[pu-conservation]` (e) |
| 放進種類不對的格 | `[pu-plan-*]`、`[pu-conservation]` (b) |
| 併疊只看 `caliber`、不看物品定義 | `[pu-plan-*]` |
| `PickUpItems` 在 Client 也跑 | `[pu-client-never-spawns]` |
| `Walls` 拿掉 `Without<OnGround>` | `[pu-ground-not-wall]` |
| `FindInteraction` 改回只看 `Walls` | `[pu-local-pickup]` |
| 撿到武器時不設 `ActiveItem` | `[pu-local-pickup]` |
| 重生在物品還在點上時也生成 | `[pu-respawn]` |
| 沒有 `respawn` 的擺放點也重生 | `[pu-respawn]` |
| `FindInteraction` 忽略 `InteractionReach`、一律用預設距離 | `[pu-reach-own]`、`[pu-reach-ground]` |
| 射線只打到預設距離（不取最大值） | `[pu-reach-own]`（比預設遠的對象） |
| 第一個碰到的對象超過自己距離時，改成往後找下一個 | `[pu-reach-own]`（後面的對象交互不到） |
| 開打前不送地上的物品 | `[pu-visible-before-start]` |
| 離線不刪物品（I2 處理時） | `[pu-leave-removes-items]`、`[pu-conservation]` (a) |

約 17 條。I1 的 `PlanCarried` 驗法共用後，I1 既有的突變若 find 落在改動範圍，照 D184 重跑。

---

## 8. 批次（一條線、一個 PR：本 draft PR 接著放實作）

```text
v8-arch-gyo2-inventory-i2（I1 合併後開工）
├─ 第 0 步 low｜merge origin/gyo2（含 I1）；查第 4.1 節的 reader 能不能拿到物品表、I1 有沒有處理離線（第 4.8 節）
├─ 第 1 步 high｜OnGround、ground、Walls／交互射線、PoseGroundItems；（I1 沒處理時）離線刪物品；讀檔測試
├─ 第 2 步 high｜pickups 組：擺放點、SpawnPickups、重生；PlanPickup、PickUpItems；Local 與 Match 的測試
├─ 第 3 步 high｜網路：OnGround 複製、ShowPlayers（開打前、地上的 Stack）；Client 畫面與提示；network 測試
├─ 第 4 步 high｜守恆測試、重送／回滾測試；突變；核心 PvP A/B（Linux 主機）
├─ 第 5 步 medium｜訓練圖資料、sandbox 模式資料、scene-format 的 id 約定、統合宣告 S8 的改寫（第 9.2 節的 diff）、dev_log
└─ 第 6 步 high｜純粹 Code Review（Fable／high）；設計審查；L1 三平台
```

- **上段**：權威判定（誰撿到、同一步的順序）、資料格式（`item.json` version 2、scene 的 `pickups`）、交換內容（`OnGround` 的 Codec）、改已核准的共用形狀（S8）。
- **模型／檔位**：實作者 Opus／high；審查者 Opus／high；檢證者（改判定的檢證）Opus／high；純粹 Code Review Fable／high（`pure-code-reviewer`，只給程式範圍）。第 0、5 步的定型工作照檔位，模型仍是 Opus（上段批次）。
- **跑在哪**：建置、測試、A/B、突變在 Linux 主機 `~/Workspace/inventory-i2`（SSH `-i ~/.ssh/id_ed25519_karasu_yomi -o IdentitiesOnly=yes`，不改主機設定）。
- **估時**：實作約 10～14 小時（第 1、2 步各 2～3 h，第 3 步 2 h，第 4 步 3～4 h 含突變，第 5、6 步 2 h）；超過 1.5 倍停下回報。

### 8.1 停止條件

1. 要動 Engine（Kernel、net、physics_3d、authority）的任何程式 → 停。
2. 第 0 步查到 I1 的形狀和統合 S1～S7 不同（例：`ItemIn`、`Stack`、`PlanCarried` 的介面改了）→ 停，先對統合宣告。
3. 核心 PvP A/B 有任何一行不同 → 停。
4. 守恆測試失敗、而且原因不在 I2 的程式（例：#393 的 commit 套用）→ 停，交主會話轉 net。
5. 要改 `PlayerInput` 或它的 codec → 停（#384 的範圍）。
6. 既有測試要改判定、而第 6.1 節沒有那一列 → 停，先補檢證。
7. 估時超過 1.5 倍、或單一問題超過 2 小時 → 停。

### 8.2 和其他批碰不碰到同一批檔

| 批 | 會碰到的檔 | 怎麼處理 |
|---|---|---|
| **I1 #390**（實作中） | `world/Components.hpp`、`PvpWorld.cpp`（`ShowPlayers`、`SeatPlayers`）、`Carried.*`（`PlanCarried` 的驗法共用）、`items/*.json`、`ContentHash.cpp`、`modes/sandbox.json`；統合宣告（照第 9.2 節改 S8） | I2 在 I1 合併後才實作，不並行改同一檔；第 4.8 節的缺口由 I1 卡決定放哪一批 |
| **Q2 C 對 I1／統合宣告的牽動** | 統合宣告 S1～S10 都沒寫交互距離（S8 只寫「交互（`Interacted`）」），**不用改 S 條**。I1 `dcf9d274` 沒改 `Interaction.*`、`Doors.cpp`、`InteractionView.cpp`；只改了 `tests/object_fps_pvp/world/InteractionTests.cpp`、`DoorTests.cpp` 的 `LoadModes` 參數與死亡規則表（`git diff origin/gyo2...b1c9d8a7`） | **I1 的 PR 不用改**。Q2 C 的程式（`Interaction.hpp/.cpp`、`Doors.cpp`、`InteractionView.cpp`）與那兩個測試檔，全部在 I2 的 PR、I1 合併後才改 |
| **存檔批**（#404） | I2 不碰存檔的檔；存檔批讀 `CarriedAtEntry` 與 S7 | 不衝突。W 已由存檔批定為不寫回（`-save-loadout-d`）；存檔批第 2 步等 I2（`-i1-b-lifted`） |
| **換槍 #384**（核准後未實作，PR 目前只有文件） | `PlayerInput` 與 codec、`ActiveItem`（加 `since`）、`ClientWorld.cpp` 的第一人稱切換、`weapons.json`／`items.json`（加 AK） | I2 不改 `PlayerInput`（Q4 A 的理由之一）。B1 解除後 #384 可能比 I2 先合：**#384 先合**時 AK 的 `item.json` 是 version 1，I2 把 `item.json` 升 version 2 時連 AK 一起加 `ground`（I2 的範圍，同一個 PR）；**I2 先合**時 #384 照 version 2 寫 `ground`。#384 卡要知道（第 9.3 節）。「空手撿到武器就拿在手上」動的是 `ActiveItem.slot`，#384 加的 `since` 由它決定撿起時要不要設 |
| **揮拳 #397**（宣告） | `ActiveItem{0}` 的意思改成「用預設武器（拳頭）」 | I2 的「`ActiveItem` 是 0 時撿到武器就拿在手上」在 #397 之後仍成立（從拳頭換成撿到的槍）；#397 卡要知道（第 9.3 節） |
| **#400 頭上 UI 後續** | `ClientWorld.cpp`、`ClientTests.cpp`、`mutations.json`、`CMakeLists.txt` | 同檔不同處；誰後合併誰 merge，不 rebase |

---

## 9. 決策點（Q1～Q5 全部已定）

### 9.1 選項與決定

| # | 問題 | 選項 | 推薦 | 證據 |
|---|---|---|---|---|
| **Q1**（**已定：A**，`-inventory-i2-q1`，原話「照建議」） | 地上的物品怎麼擺 | **A** scene 放擺放點、Match 生成物品（改已核准的統合 S8 與一條卡片自判） **B** 照統合 S8 原文：物品本身是 scene 物件（`Placed`） | **A**。地上的物品只有一種、一條網路路徑；重生與 I7 都要 A 的路；符合 U4 第 1 條與 U6。代價：sandbox 的編號由 Match 配、會位移；擺放點多兩個元件 | 第 4.1 節；`Replication.hpp:551-570`；Unity `ghost-spawning.md:136-151` |
| **Q2**（**已定：C**，`-inventory-i2-q2`，原話「我想選C，為何可互動不只這幾個，先把契約建立好。」） | 撿起的距離 | **A** sandbox 的 `interaction.reach` 改 2.0 m **B** 維持 1.5 m（要蹲下才撿得到地上的） **C** 每個交互對象自帶距離（改骨架） | 卡片原推薦 A（資料一行、骨架不變）；使用者選 C：之後能互動的不只門和物品，先立契約。細節見第 4.4 節：`InteractionReach` 選填、預設 1.5 不改、門不填、地上物品 2.0 | 第 4.4 節；`character.json:10`；`Interaction.hpp:3-7` |
| **Q3**（**已定：A**，`-inventory-i2-q3`，原話「照建議」） | 子彈撿起時放不下 | **A** 先併同種的疊、剩的放空口袋、還剩留在地上（地上那一疊變少） **B** 整疊放得下才撿，否則不撿 | **A**。能拿多少拿多少；地上不多出新實體 | 第 4.5 節；flecs `factory/src/main.cpp:211-237` |
| **Q4**（**已定：A**，`-inventory-i2-q4`，原話「先做撿起，但是丟棄得排上日程」；丟棄排在批次表 `rebuild-batch-plan.zh-Hant.md` 的「背包／容器／搜屍（I4 起）」那段，和死亡掉落、撤離時的物品處理一起設計） | I2 的範圍 | **A** 只做撿起（＋離線的物品，若 I1 沒處理） **B** 再加死亡掉落（模式規則） **C** 再加 `G` 丟下（改 `PlayerInput`） | **A**。B1 要的是縮短空窗；`G` 和 #384 改同一個 codec；死亡掉落沒有被點名的需求（核心 PvP 重生保留物品是現在的行為）。丟棄、死亡掉落排在批次表「背包／容器／搜屍（I4 起）」那段（`-inventory-i2-q4`） | 第 3 節；#382 第 4.3 節；`-inventory-i1-b` |
| **Q5**（**已定：A，擺放點要可配置**，`-inventory-i2-q5`，原話「選A，不貴這個生成點需要可配置。」） | 擺放點要不要重生 | **A** 擺放點自帶重生秒數，訓練圖填（槍 30 秒、子彈 15 秒） **B** 不重生 | **A**（照推薦）。使用者追加「擺放點本身要可配置」：資料分 `content`（放什麼）與 `respawn`（要不要重生、幾秒）兩塊，I7 的擲骰是 `content` 多一種寫法、不改契約（第 4.1.1 節） | 第 4.1.1、4.9 節 |
| **W**（**已定：A 不寫回**，存檔批 D2，`v8-arch-gyo2-save-loadout-d`；不擋 I2） | 訓練圖這局結果寫不寫回存檔 | **A** 不寫回：訓練圖只練習；核心 PvP 的第一把槍要等商人批 **B** 寫回：存檔批合併後空窗就結束；訓練圖可以反覆撿 Nailer 帶走（商人本來就免費給，現在沒有經濟差別） | 卡片建議存檔批開卡時定；存檔批 D2 定為不寫回（這局不改存檔，結束時身上回到進場那一份）。I2 的程式不依賴它；Q5 的重生在不寫回時不會讓物品帶出訓練圖 | `-inventory-settlement`；統合第 2.1 節末 |

### 9.2 統合宣告 S8 的改寫（Q1 已定 A；I2 的 PR 在 I1 合併後改）

統合宣告在 #390（I1）的分支上、還沒合併，所以這個修改放在 I2 的 PR：I1 合併、I2 merge `origin/gyo2` 之後，照下面的 diff 改 `docs/architecture/target/v2/inventory-integration-declaration.zh-Hant.md`。底稿是 #390 head `b1c9d8a7` 的統合宣告；I1 合併前那一份若再改到這三行（第 85、124、215 行），照合併時的內容重做 diff、交使用者看。動工前核准時連同這個 diff 一起看。

改的五處（片段）：

| 位置 | 改前 | 改後 |
|---|---|---|
| S8「長相」 | 訓練圖的那一把與子彈是 scene 物件（玩法組 `pickups`，…；scene 物件兩端用同一個 id 放好，`Scene.hpp:3-7`、`:22-27`） | 訓練圖的那一把與子彈由 scene 的**擺放點**指定（玩法組 `pickups`，…；擺放點的資料寫明放什麼（`content`）與要不要重生、幾秒（`respawn`），可配置（I2 Q5））；Match（單機是 Local World）開局**生成物品實體**、Server 配號、照一般實體複製；物品本身不是 scene 物件、不是 `Placed`（I2 宣告 Q1 選 A，`-inventory-i2-q1`）。I7 的戰利品點是同一條路加擲骰（U6） |
| S8「定義者」 | **撿起批（I2）** | **撿起批（I2）**（擺放點：I2 Q1） |
| S8「之後擴充」 | 死亡掉落（I2 的模式規則）、戰利品點（I7） | 丟棄、死亡掉落、撤離時的物品處理（批次表「背包／容器／搜屍（I4 起）」那段，I2 Q4）、戰利品點（I7） |
| 第 2.2 節 I2 那一列「提供」 | 訓練圖 scene 的那一把與子彈（D2，…；…口袋滿了怎樣（I2 定）；守恆測試從這一批開始；死亡掉落的模式規則。 | 訓練圖 scene 的擺放點與 Match 生成的那一把與子彈（I2 Q1 選 A；D2，…；…口袋滿了時剩的留在地上（I2 Q3 選 A）；守恆測試從這一批開始。死亡掉落、丟棄不在 I2（I2 Q4 選 A，排在批次表「背包／容器／搜屍（I4 起）」那段）。 |
| 第 5 節卡片自判 | **訓練圖的那一把是 scene 物件**、不是開局生成：位置固定、兩端同一個 id（`Scene.hpp:3-7`、`:22-27`），照 U6「固定物品用 `Placed`」。 | 刪除線保留原句，註明 2026-12-01 由 I2 宣告 Q1 改定為 A（`-inventory-i2-q1`，原話「照建議」）；改成「訓練圖的那一把與子彈由 scene 的擺放點指定、Match 開局生成物品實體，和 U6 的戰利品點同一條路；`Placed` 留給擺放點這種兩端都該有、不會被拿走的東西」。 |

- 「擺放點的資料寫明放什麼…可配置（I2 Q5）」這半句照 Q5 的定案（A、擺放點要可配置）寫。
- S8 的其他內容（`OnGround`、撿起＝拿掉 `OnGround`、插入 `ItemIn`、同一個實體；讀的人：交互、`Walls`、可見性）不改。Q2 C（交互對象自帶距離）不牽動任何 S 條（第 8.2 節）。

完整 diff（`-U0`，一行是一整列表格）：

```diff
--- a/inventory-integration-declaration.zh-Hant.md
+++ b/inventory-integration-declaration.zh-Hant.md
@@ -85 +85 @@
-| **S8** | 地上的物品 | 物品實體沒有 `ItemIn`、有 `OnGround{位置、朝向}`；撿起＝拿掉 `OnGround`、插入 `ItemIn`，同一個實體。訓練圖的那一把與子彈是 scene 物件（玩法組 `pickups`，照 `games/object_fps_pvp/docs/scene-format.zh-Hant.md`；scene 物件兩端用同一個 id 放好，`Scene.hpp:3-7`、`:22-27`） | **撿起批（I2）** | 交互（`Interacted`）、`Walls`、可見性 | 死亡掉落（I2 的模式規則）、戰利品點（I7） |
+| **S8** | 地上的物品 | 物品實體沒有 `ItemIn`、有 `OnGround{位置、朝向}`；撿起＝拿掉 `OnGround`、插入 `ItemIn`，同一個實體。訓練圖的那一把與子彈由 scene 的**擺放點**指定（玩法組 `pickups`，照 `games/object_fps_pvp/docs/scene-format.zh-Hant.md`；擺放點的資料寫明放什麼（`content`）與要不要重生、幾秒（`respawn`），可配置（I2 Q5））；Match（單機是 Local World）開局**生成物品實體**、Server 配號、照一般實體複製；物品本身不是 scene 物件、不是 `Placed`（I2 宣告 Q1 選 A，HANDOFF `v8-arch-gyo2-inventory-i2-q1`）。I7 的戰利品點是同一條路加擲骰（U6） | **撿起批（I2）**（擺放點：I2 Q1） | 交互（`Interacted`）、`Walls`、可見性 | 丟棄、死亡掉落、撤離時的物品處理（批次表「背包／容器／搜屍（I4 起）」那段，I2 宣告 Q4，`-inventory-i2-q4`）、戰利品點（I7） |
@@ -124 +124 @@
-| **撿起批 I2**（`v8-product-pvp-pickup-drop`，#382 第 7.2 節） | I1 的 S3、S4、S5；交互（`Interaction.hpp`，`Interacted`） | S8；訓練圖 scene 的那一把與子彈（D2，`-inventory-i1-d`；只在 `pvp_training_v1` 的 scene，玩法組只在 `sandbox` 模式開，`modes/sandbox.json:9-13`）；同一步兩人撿同一把的固定順序；撿子彈時併進身上同種的疊、放不下的進空口袋、口袋滿了怎樣（I2 定）；守恆測試從這一批開始；死亡掉落的模式規則。**訓練圖這局結果寫不寫回存檔，使用者還沒定**（`-inventory-settlement`）：寫不寫回是地圖或模式的設定，I2 不寫死 | PvP 地圖擺武器 | I1 之後、緊接著合（B1）；存檔批之前 |
+| **撿起批 I2**（`v8-product-pvp-pickup-drop`，#382 第 7.2 節） | I1 的 S3、S4、S5；交互（`Interaction.hpp`，`Interacted`） | S8；訓練圖 scene 的擺放點與 Match 生成的那一把與子彈（I2 Q1 選 A；D2，`-inventory-i1-d`；只在 `pvp_training_v1` 的 scene，玩法組只在 `sandbox` 模式開，`modes/sandbox.json:9-13`）；同一步兩人撿同一把的固定順序；撿子彈時併進身上同種的疊、放不下的進空口袋、口袋滿了時剩的留在地上（I2 Q3 選 A）；守恆測試從這一批開始。死亡掉落、丟棄不在 I2（I2 Q4 選 A，排在批次表「背包／容器／搜屍（I4 起）」那段）。**訓練圖這局結果寫不寫回存檔，使用者還沒定**（`-inventory-settlement`）：寫不寫回是地圖或模式的設定，I2 不寫死 | PvP 地圖擺武器 | I1 之後、緊接著合（B1）；存檔批之前 |
@@ -215 +215 @@
-- **訓練圖的那一把是 scene 物件**、不是開局生成：位置固定、兩端同一個 id（`Scene.hpp:3-7`、`:22-27`），照 U6「固定物品用 `Placed`」。
+- ~~訓練圖的那一把是 scene 物件、不是開局生成~~（2026-12-01 由 I2 宣告 Q1 改定為 A，HANDOFF `v8-arch-gyo2-inventory-i2-q1`，使用者原話「照建議」）：訓練圖的那一把與子彈由 scene 的擺放點指定、Match 開局生成物品實體，和 U6 的戰利品點同一條路；`Placed` 留給擺放點這種兩端都該有、不會被拿走的東西。
```

### 9.3 要轉給其他卡的（主會話轉）

1. **I1 卡（#390）**：第 4.8 節的離線孤兒物品（`PvpWorld.cpp:894-895` 刪玩家、`ItemIn` 是 `Detach`）。建議 I1 就在 `SeatPlayers` 一起刪那個玩家的物品；統合第 6 節「玩家也不被刪」那句要更正。
2. **換槍卡（#384）**：I2 先合時，`items.json` 加 AK 要照 `item.json` version 2 寫 `ground`；#384 先合時，I2 補 AK 的 `ground`（第 8.2 節）；「空手撿到武器就拿在手上」動 `ActiveItem.slot`，`since` 怎麼設由 #384 定。
3. **揮拳卡（#397）**：`ActiveItem{0}` 改成「用預設武器」之後，撿到武器仍會換到撿到的那一格（從拳頭換成槍）；有沒有拔槍時間由 #397／#384 定。

### 9.4 卡片自己判的（一併核准）

- 撿起用門的骨架：`E`、看準心（第 4.4 節）。
- Q2 C 的細節（使用者交卡片判）：距離另放選填元件 `InteractionReach`、`Interactable` 照舊是標記；預設距離 1.5 m 不改；門的 scene 資料加選填 `reach`、訓練圖不填；地上物品的距離放 `sets.pickups.reach`、sandbox 填 2.0（第 4.4 節）。
- 交互射線看全部碰撞體、`Walls` 加 `Without<OnGround>`（照 avian 的 `Sensor`，第 4.4、5 節）。
- 碰撞體與姿勢兩端從 `OnGround` 推導，不複製（照 `PoseDoors`，第 4.3 節）。
- `ground` 必填、`size` 進 `rulesDigest`、`color` 不進（第 4.2 節）。
- 開打前送地上的物品；地上那一疊的數量大家看得到，地上武器的彈匣看不到（第 4.7 節）。
- 只併同一個物品定義、不只看口徑（第 4.5 節）。
- 地上的物品先畫成色塊，武器模型之後（第 4.10 節）。
- 訓練圖的數值（第 4.11 節）；擺放點 id 從 201 起。
- Q5 的欄位（使用者交卡片照範圍判）：I2 放 `at`、`yaw`、`content`（固定內容：`item`、`rounds`、`count`）、`respawn{seconds}`；擲骰、`respawn` 的其他欄位不放，之後加不改契約（第 4.1.1 節）。
- 名字：`OnGround`（統合 S8 已用）、`pickups`（統合說由 I2 定）、`PickupPoint`、`PickupSlot`、`PickupRefused`、`PlanPickup`、`PickUpItems`、`SpawnPickups`、`PoseGroundItems`、`PromptPickups`、`Colliders`、`InteractionReach`、`PickupContent`、`PickupRespawn`、`ResolvePickupContent`。

---

## 11. 實作紀錄（修訂 7）

實作在 PR #401（head 見 dev_log `docs/dev_logs/2026_12_01_gyo2_inventory_i2.zh-Hant.md`）。和本份不同、或本份沒寫到的：

| 項目 | 本份寫的 | 實作 | 理由 |
|---|---|---|---|
| 離線的物品（第 4.8 節） | I1 沒處理就 I2 第 1 步處理 | **不做**；`SeatPlayers` 和 I1 相同 | 使用者定由 #406（斷線保留座位）修（`v8-arch-gyo2-i1-gap1-deferred`）；`[pu-leave-removes-items]` 與它的突變不做，守恆測試不玩離開 |
| `Walls` 排除地上的物品（第 4.3 節） | `Walls` 加 `Without<OnGround>` | `Walls` 加 `Without<Sensor>`；`Sensor` 是中性的標記，和碰撞體一起放上、一起拿掉 | 兩份審查：拿掉 `OnGround` 到下一步才拿掉碰撞體，中間那一下碰撞體會被當成牆；`Walls` 也不必認得玩法的元件。照 avian：濾的是和碰撞體一起的物理標記 |
| 撿起時的推導元件 | `PoseGroundItems` 下一步拿掉 | 權威端在撿起的同一批命令拿掉（姿勢、碰撞體、`Sensor`、`Interactable`、reach）；Client 收到後由 `PoseGroundItems` 拿掉；姿勢每步和 `OnGround` 對照、不同就重放 | 同上；不再借 `Interactable` 當「已處理」的旗標 |
| scene reader 的參數（第 4.1 節） | 第 0 步查 reader 拿不拿得到物品表 | `SceneReader` 收 `ItemTables`（只有武器表與物品表的 view）；scene 改在武器與物品表之後讀 | 拿不到；兩份審查指出先前傳只填一部分的 `GameRules` 是陷阱，改成窄的 view |
| 權威的兩個 System | 沒寫 | `SpawnPickups`、`PickUpItems` 用回滾 Module 的 `SkipDuringResimulation` | 權威模組的啟動檢查 AU-E6：可回滾 schedule 上寫不回滾的判定資料（`Item`、`OnGround`、`ItemIn`、`PickupSlot`）要標「重跑時不跑」；兩者確實不會重跑（Match 不回滾、Client 不跑） |
| `OnGround` 的權威登記 | 沒寫 | 放在核心登記的最後 | 放在 `ItemIn` 前面時核心 PvP 的權威 digest 變了（登記順序移動）；放最後之後核心 PvP 腳本的整份輸出逐位元組相同 |
| `PickupRefused`（第 4.10 節） | 沒有讀者就拿掉 | 不做 | 同左 |
| 提示的文字（第 4.10 節） | 「E 撿起 Nailer」、文字放 `ui/` | 「[E] 拾う nail_ammo ×60」「持ちきれない …」，寫在程式（和門的提示一樣） | 本份「照門的提示放 `ui/`」的前提不對：門的提示也寫在程式（`InteractionView.cpp`）；物品沒有顯示名稱。**使用者決定（2026-12-01）：選 A，I2 維持現狀**，顯示名稱與提示文字的資料化排進 UI 的批（批次表待辦；原話「同意」，HANDOFF `v8-arch-gyo2-i2-prompt-text-later`） |
| 擺放點 `content` 的顯式 0 | 「其他不能給」 | 有給就算錯（即使是 0） | 設計審查 N4 |
| 改名 | 沒寫 | `PvpWorld.cpp` 匿名 namespace 的 `OnGround(...)` 改名 `StandsOnGround` | 和元件名撞名 |
| 突變（第 7.3 節） | 約 17 條 | 18 條（第 11.1 節） | 「第一個碰到的對象超過自己距離時往後找」沒有單行寫法，不登記，由 `[pu-reach-own]` 的「螢幕在前」一案守；「`PickUpItems` 在 Client 也跑」是等價（Client 沒有 `Interacted`），改成 `SpawnPickups` 在 Client 跑；「拆成兩步」寫成「撿起時不拿掉 `OnGround`」 |

### 11.1 測試、突變、比對

- 新測試：world 15 案（pickups 13、Local World 1、網路上 E 只作用一次 1）、client 1 案。`[pu-input-replay]` 改成門（重送的 E 會把門關回去）＋確認 net 真的重送了（`duplicates > 0`）；晚到、亂序由 net 自己的輸入緩衝測試守。`[pu-rollback-across-pickup]` 只確認 Client 有回滾策略、預測中收到撿起後收斂；回滾 Module 沒有計數，「重跑確實跨過那一步」沒有直接觀測。守恆加 (d)（物品只從擺放點來、只以堆疊的形式消失）；(f) 只在最後比一次。
- 核心 PvP（Mac，同一台機器）：base＝`origin/gyo2`（含 I1），整份 23175 行逐位元組相同。
- 突變：見 dev_log。

### 11.2 兩份審查的處理

- 設計審查（Opus／high，`build/evidence/gyo2-inventory-i2/review-design-opus.md`）：B1（重送的檢查不會失敗）改；S1 補 Local World、回滾前提、守恆 (d)；S2 本節第一列；S3 改成 `Sensor`；S4 改成 `ItemTables`；S5 本節「提示的文字」；N1 第 6 節改；N2、N3 不改（物品不需要牆；重生晚一個 tick，1/60 秒）；N4 改；N5 合成一個 `HeldEntries`；N6 註解寫出 AU-E6、拿掉多餘的條件；N7 client 測試加姿勢；N8 不改（`Walls` 的突變由開槍那一半殺）；N9 本節突變一列；N10 統合宣告 I2 那一列與修訂順序改；N11 註解改。
- 純粹 Code Review（Fable／high，`review-pure-fable.md`）：高 1 改（`ItemTables`）；高 2 改（`Sensor`；`OnGround` 仍是核心的狀態，`PoseGroundItems` 仍在 `pickups` 組：撿起是這個組的功能）；中 3 改（姿勢每步對照、`Sensor` 當自己的標記）；中 4 部分（可堆疊卻沒有數量改成程式錯誤的斷言；結果的形狀不改成 variant，使用處兩個）；中 5 不改（設計審查確認順序與 `taken` 正確；計畫與套用分開是重寫）；中 6 部分（`HeldEntries` 合一；`PlannedItem`／`ItemInstance`、`Vec3` 的相等／雜湊在 Engine，不在本批）；低 7 改參數名 `defaultReach`；低 8 `fits` 只算焦點；低 9 不改（門的寫法是讓沒填 `reach` 的門雜湊不變）；低 10、11、命名、測試綁出貨內容：記錄、不改；測試的亂數改成只用引擎本身的輸出（distribution 各家不同）。
- 留給後續（交主會話）：物品的顯示名稱與提示文字資料化（已定排進 UI 的批，`v8-arch-gyo2-i2-prompt-text-later`）；`PlannedItem` 與 `ItemInstance` 合併；Engine 的 `Vec3` 相等、雜湊、codec 輔助。

## 10. 沒查到、未確認的

- `SceneReader` 拿不拿得到物品表（第 4.1 節）：只看了簽名（`GameplaySets.hpp:43-48`），第 0 步查；拿不到時的做法已寫，不動共用形狀。
- 擺放點的 `PickupSlot` 在 Client 上一直是初值：權威 digest 現在不在 Client 與 Match 之間比（`AuthorityStrategy.hpp:12-14`「Digest and OnMismatch wait for the network Module's declaration」），所以不影響；之後 net 宣告若加了兩端 digest 比對，`PickupSlot` 要改成只放在 authority 端（RC-PU1）。
- `PickupRefused` 有沒有讀者（第 4.10 節）：實作時若只有測試讀它，照「在嗎？」拿掉，提示照 `PlanPickup` 算。
- 塔科夫的撿起、撿彈、口袋滿了：未查證（沒有源碼，wiki 之前讀不到）。
- 物品數多時（例：一千件地上的物品）每 tick 的交互射線與 `PoseGroundItems` 的成本：訓練圖只有 3 件，沒有量；I7 擺大量戰利品時要量（RC-PU2，接 `-inventory-u1` 的附帶建議）。

### 10.1 DI／RC

- **DI-PU1**：每件物品在每一步恰好有 `ItemIn`、`OnGround` 其中一個（守恆測試 (a)）。
- **DI-PU2**：物品實體只由 authority 端生成、刪除（U4 第 1 條）。
- **DI-PU3**：地上的物品不在 `Walls` 裡；交互射線看得到它（第 4.3、4.4 節）。
- **DI-PU4**：撿起的放法只有一個函式（`PlanPickup`），Match 與 Client 的提示共用。
- **DI-PU5**：交互對象的距離＝它的 `InteractionReach`，沒有就是模式的預設距離；判法只有一個函式（`FindInteraction`），Match 與 Client 共用。
- **DI-PU6**：擺放點的「放什麼」只由 `ResolvePickupContent` 換成物品實例；`SpawnPickups` 不讀 `content` 的內部（I7 的擲骰只加 `content` 的寫法，第 4.1.1 節）。
- **RC-PU1**：net 加了 Client 與 Match 的權威 digest 比對 → `PickupSlot` 改成只在 authority 端。
- **RC-PU2**：一張圖的地上物品上百件 → 量交互射線與姿勢推導的成本，必要時改成空間索引。
- ~~RC-PU3~~（Q4 定案後不再是重新考慮的條件，已排程）：丟棄、死亡掉落、撤離時的物品處理排在批次表 `rebuild-batch-plan.zh-Hant.md` 的「背包／容器／搜屍（I4 起）」那段一起設計（`-inventory-i2-q4`）。給那一批的接點：`PlanPickup` 的反向（`PlanDrop`：放到地上時的位置與 `OnGround`）、`ground.size` 已在物品定義、地上的物品已能被撿起與複製；第 4.8 節的「離線＝物品刪除」是否改成掉在地上，也在那一批和死亡掉落一起定。
- **RC-PU4**：有點名的需要讓某個擺放點（或某件物品）的距離不同於 `pickups.reach` → 擺放點資料加選填 `reach`（或 `item.json` 的 `ground.reach`）。
- **RC-PU5**：有點名的需要讓重生更細（第一次生成也延遲、最多重生幾次…）→ 在擺放點的 `respawn` 裡加欄位（第 4.1.1 節），契約不變。
