# I4-move 物品的搬動：事前宣告（`v8-arch-gyo2-inventory-i4-move`）

任務卡 2026-12-06（HANDOFF `v8-arch-gyo2-open-i4-move-and-game-flow-commit`，使用者在主會話說「開卡」）。範圍照 [I4 統合宣告](inventory-i4-integration-declaration.zh-Hant.md)（#413，已合併 `cc3245ef1`，以下稱「I4 統合」）第 3.2 節 I4-move 一列；形狀（S4′、S6′、S8′、S9′、S11、S12、N1）由 I4 統合定，本份不改，要改就照 I4 統合第 7 節第 1 條停下。

本份只寫 I4-move 的範圍、怎麼做、怎麼驗。核准前不實作。作者 Opus 5.5／high。

修訂 0（2026-12-06）：初稿。讀的現況：gyo2 `adb177f54`（含 #432 I4-data `4323a55ce`、#448 倉庫頁 `2275e05b4`、#411 商人、#415 I4-net）。

修訂 1（2026-12-08）：使用者在本卡答第 9.1 節兩題，原話「照建議」：**Q1＝B**（換彈先拿角色的格、再拿穿戴的容器，順序同撿起的放法）、**Q2＝A**（全部 high，第 3 步後的設計審查專看漏斗）。第 0、3.1、4.8、7.1、8、9.1 節的「Q1 選 B 時」改成已定。

修訂 2（2026-12-08，實作第 1 步時卡片自查）：第 4.4 節疊的放法原寫「先照順序補**每個**同種的疊、再找空位」，會讓口袋還有空位時釘子先補進背包裡的疊——和 I4 統合 S11、第 3.2 節「口袋滿了往穿戴的容器放」不一致，也會讓商人與倉庫頁兩個既有測試（背包內容維持原樣）改判定。改成**一個 holder 一個 holder 來**：角色的格先補同種的疊、再放空位，放不完才輪到下一個容器。不改形狀、不改 Q1 的答案（拿子彈照同一個順序）；既有判定不用改。

修訂 3（2026-12-08，實作第 2～4 步時卡片自查，跑測試時碰到的）：
- **請求與結果經帳本跨 Main 與 Fixed，不用 `ItemAsked` 訊息**（第 4.1、4.2、9.2 節第 14 條）：Match 的 World 掛著 rollback Module，它的開場檢查 RB-E8 拒絕「在重演的排程裡讀、卻在重演範圍外寫」的訊息（`engine/modules/rollback/src/StateRollbackStrategy.cpp:112-142`：重演時不會再有那筆）。漏斗因為併了 I2 的撿起，必須在 FixedUpdate；所以 `ItemRequestLedger` 加 `inbox`（等著做的請求）與 `outbox`（等著送的結果）：Match 的 `AskItemRequests`（Main/Update，和上繳的 `TakeHandIns` 同一段）與 Local 的 Client 放進 `inbox`，漏斗在下一個 fixed step 整批取走；結果放 `outbox`，`SendItemResults`（Main/Update，每個 World 都掛；Match 排在 `AskItemRequests` 之後）送出。Fixed 裡不寫任何訊息。既有的按鍵也是經資源（step input）進 Fixed，同一個做法。`ItemAsked` 留作 `inbox` 的元素型別，不再是訊息。
- **`MoveItems` 的參數**：Kernel 的 System 最多 16 個參數，玩家的四個 Query 合成一個，剛好 15 個。
- **拒絕原因的順序**（第 4.3 節補明）：共同檢查（`NoPlayer`→`NotPlaying`→`NotAlive`→`Gone`→`OutOfReach`→`NoSuchSlot`→`WrongKind`→`Cycle`→`TooDeep`）之後才是各 op 自己的：Split 的 `BadCount`，再來搬或拆時的 `SlotTaken`。
- **拆疊放到有別的件、又不能併的格＝`SlotTaken`**（第 4.3.2 節原本沒寫這種情況，照搬的規則）。
- **丟下時場地邊界也當牆**（第 4.3.4 節）：前方那一點超出場地的寬深，放腳下。
- **既有測試的輸入隨地上物品表升版而改**（第 6 節的「改判定的檢證」，交使用者確認）：`InteractionTests` 原本拿第 1 版 `{"version":1,"reach":2.5}` 當「讀得進」的例子，`RuleLayerTests` 拿第 1 版當出貨表的鏡像。第 4.3.4 節定了第 2 版、第 1 版不再讀，所以這兩處改成第 2 版。①守的性質：讀檔把表裡的 `reach` 照原值讀進來、壞資料是讀檔錯誤、`rulesDigest` 跟著每個值變。②緩的面：沒有（「讀得進」的例子仍檢查 `reach` 的值，另加 `dropDistance`）。③緊的面：第 1 版從「讀得進」變成讀檔錯誤（新加的壞資料迴圈 `[pvp-i4m-ground-items-read-drop]` 檢查）。④原本的壞資料迴圈（`[pvp-ground-items-read-reach]`，全是第 1 版的壞樣本）照舊全部讀不進，判定沒動。⑤證據：`tests/object_fps_pvp/world/InteractionTests.cpp` 與 `RuleLayerTests.cpp` 的 diff、本機 `object_fps_pvp.world` 通過。
- 重送照第 9.2 節第 13 條：Sim World 換掉時把還沒收到結果的請求交給 `ClientExchange`，下一個 Sim World 以 match id 對上同一場、等自己的玩家出現後照原編號送。

修訂 4（2026-12-08，第 5 步的設計審查〔Opus／high〕指出、卡片照改）：
- **正在換、兩端的武器同一步都被搬走**（第 4.5 節補一條）：原本 `SwitchWeapons` 會照「目標格不再有武器＝換槍取消」停回起點的格，而起點的格也空了，`ActiveItem` 停在空格上。改成：漏斗搬走的件是這次換槍的一端、另一端也空了，就照 4.5 第一條開始換到預設武器。只有一端被搬走時照舊（第 4.5 節第二條）。
- **漏斗裡的 `NoPlayer` 也不記進帳本**（第 4.2 節補明）：`AskItemRequests` 的 `NoPlayer` 本來就不記；漏斗裡（Local 的請求、或請求到了而玩家這一步沒了）的 `NoPlayer` 原本會記，兩條路不一致。`NoPlayer` 不是「做過的請求」，不記；同一個編號在使用者有玩家後照常執行。
- `Gone` 與 `OutOfReach` 照第 4.2 節的定義判（地上的件是「不在自己的樹裡」＝`OutOfReach`，不是 `Gone`）：實作原本只認 held 的件，已改，不動宣告。

修訂 5（2026-12-08，第 5 步的純粹 Code Review〔Fable／high〕指出、卡片照改）：
- **放腳下時也往下找面**（第 4.3.4 節）：原本被擋住（碰牆或超出場地）時直接放在腳的位置，玩家在空中（跳起）時物品會停在半空，和沒被擋的那支不一致。改成先決定水平位置（前方或腳下），再一律往下找第一個面。
- **`ItemRequestResult` 的拒絕原因位元組**（第 4.2 節 codec）：原本「成功」寫成拒絕原因的個數（11），I4-search 加原因時這個值會跟著變。改成 0＝成功、其餘＝原因＋1；加原因不動「成功」的值。仍是版本 1（還沒有出貨的資料）。

---

## 0. 結論先講

例：A 在訓練圖撿起一個背包（E），背包掛到 `backpack` 格。口袋四格都有東西了，A 再撿一盒釘子：釘子先補進身上同種的疊，補不完的放進背包的第一個空格。A 按 G，手上的 AK 掉在腳前的地上，手上換成拳頭（拳頭的拔槍時間）。B 從旁邊看：看得到 A 背著背包，看不到背包裡有什麼。A 的 Client 送 `ItemRequest{request 7, 拆疊：釘子 30 個 → 背包第 4 格}`，Match 生成一個新的釘子實體，回 `ItemRequestResult{request 7, 成功}`；Client 斷線重連後把 request 7 再送一次，Match 照記錄回同一個結果、不再拆一次。

1. **一個漏斗 System `MoveItems`**：取代 I2 的 `PickUpItems`；E 撿起（`Interacted`）與請求（`ItemRequest`）都從這裡改物品的位置。每一步照「玩家 EntityId 由小到大；同一人先 E、再照請求到達的順序」處理，自己記這一步已經動過的。
2. **請求與回覆（S11）**：`ItemRequest{request, op}`（Client → Match，`ClientMessage`）；op 三種：搬（物品 → holder 的第幾格）、拆疊（拿出 n 個放到某格）、丟下（腳前的地上）。`ItemRequestResult{request, 拒絕的原因或成功, left}`（Match → 送的人，`ServerMessage`）。Local（沒有 Match）走同一個漏斗。
3. **冪等**：Match 對每個使用者記最近 256 個執行過的請求編號與結果；重送、晚到、亂序的同一個編號只執行一次，回原來的結果。
4. **`PlanPickup` 的輸入是樹**：放的順序＝先角色的格，再照前序走穿戴的容器；世界裡的撿起、商人（S9′）、倉庫頁（#448）同一個函式。
5. **S6′**：拿在手上的武器被搬走或丟下＝它的格空了，照 #384 的換槍規則換到預設武器：收槍時間 0（槍已經不在手上）、拳頭的拔槍時間照算；換彈中止、彈藥不補。
6. **可見性**：容器裡的件只給「最外層 holder 是自己的玩家」的 Peer（用 I4-net 的 N1 `Hide`）；地上的容器的內容誰都看不到（翻出給搜的人是 I4-search）。自己的 `Magazine`、`Stack` 私人資料走到容器裡。
7. **使用者已定的**兩點（第 9.1 節，修訂 1）：Q1＝B，換彈先拿身上格子裡的、再拿背包裡的；Q2＝A，全部 high。

上段（wire 新訊息、決定性、可見性）。模型／檔位：實作 Opus／high、設計審查 Opus／high、檢證 Opus／high、純淨 Code Review Fable／high。估時 3.5～4 天（I4 統合粗估 3～3.5 天；多了 `PlanPickup` 的樹與倉庫頁、商人的對齊，約多 0.5 天）。

---

## 1. 現況（讀程式得到的，gyo2 `adb177f54`）

| 處 | 現在 | 證據 |
|---|---|---|
| 撿起 | `PickUpItems`（Match 與 Local，FixedUpdate/PostUpdate，在 `JudgeInteractions` 之後）：每個 `Interacted` 照 actor 由小到大；`PlanPickup` 只看**角色的直屬件**；`taken` 記這一步拿走的；空手撿到武器時 `BeginChange` | `src/world/GroundItems.cpp:118-173` |
| 放法 | `PlanPickup(rules, held, item, count)`：同種的疊照格序補、剩下的放第一個空格（角色的格序）；`HeldEntry{id, slot, item, count}` 沒有「在哪個容器」 | `GroundItems.cpp:40-80`；`include/.../world/GroundItems.hpp:38-84` |
| 呼叫 `PlanPickup` 的 | 撿起；Client 的提示（`GroundView.cpp:67`）；商人與倉庫頁經 `CarriedPlacer`（只看「身上」的最外層，`CarriedPlacer.cpp:9-50`；放進去時帶 `contents`，`:44`） | 各行 |
| 換彈的子彈 | `RoundStacks`：只看角色的直屬件，照格序 | `src/world/Wielding.hpp:80-99`；`PvpWorld.cpp:630` |
| 換槍 | `SwitchWeapons`：目標格不再有武器＝這次換槍取消；手上的格沒有武器＝收槍時間 0（`hide` 為空） | `PvpWorld.cpp:562-597` |
| 可見性 | `ShowPlayers`：開打後 `everything = true`；私人資料只給自己角色的**直屬件** | `PvpWorld.cpp:1435-1476` |
| N1 | `PeerVisibility::Hide`：跟隨中的實體也藏得住，逐層算 | `engine/modules/net/include/engine/net/Replication.hpp:575-626` |
| Client → Match 訊息 | `ClientMessage<M>` 在 Main/PreUpdate 寫 `FromPeer<M>`（`Replication.hpp:1164-1181`）；可靠通道（`NetModule.hpp:78-81`）；先例 `LeaveMatch`、`HandInCarried` | `CarriedWire.hpp:1-102` |
| 實體的 id | Client 上的複製實體和 Match 同一個 id（`Replication.hpp:577`） | — |
| 離場 | `Depart` 遞迴刪除（I4-data） | `PvpWorld.cpp:926-945` |
| 守恆 | 撿起的隨機守恆（`PickupTests.cpp:675-800`）；進場→離場（`HandInTests.cpp:902-905`） | — |
| G 鍵 | 沒有用（`ClientWorld.cpp:669-689`；F 是長按收槍） | — |

---

## 2. 前提表

### 2.1 已定的前提（本份不推翻）

| # | 前提 | 誰定的 | 掛在上面的 |
|---|---|---|---|
| M1 | 所有改物品位置的事經同一個漏斗；固定順序（玩家 EntityId 由小到大、同一人照請求順序）；自己記這一步已經動過的 | I4 統合 S11（使用者核准 #413） | 4.1、4.3 |
| M2 | 請求有編號、冪等（防複製第 2 條）；同一步兩人拿同一件照固定順序（第 4 條）；搬動＝改一個 `ItemIn`，沒有中間狀態（第 3 條） | 使用者 `-inventory-u4` | 4.2、4.3、7 |
| M3 | 搬、撿、丟只在 Match 改，Client 不預測；`ItemIn` 不回滾 | 使用者 `-inventory-u4` | 4.3 |
| M4 | 拒絕只說發生了什麼，不替 Client 決定怎麼處理 | I4 統合 S11；AGENTS §1.9 | 4.2 |
| M5 | 「放不放得下、放哪一格」只有 `PlanPickup` 一個函式；撿起、商人、倉庫頁都呼叫它；撿起時口袋滿了往穿戴的容器放，順序由本批定 | I4 統合 6.1 第 11 條、S9′ | 4.4 |
| M6 | `ActiveItem` 只指角色的格；拿著的被搬走＝空格＝預設武器；收槍、換彈照 #384，不改 #384 的形狀 | I4 統合 S6′；#384、#397 | 4.5 |
| M7 | 容器裡的件只給最外層 holder 是自己的玩家、與已翻出給自己的 Peer；地上的容器的內容照 S12 看不到 | I4 統合 S8′、S12；Q1＝A（N1） | 4.6 |
| M8 | 屍體、翻找、UI 畫面不在本批 | I4 統合第 3.2 節 | 3.2 |
| M9 | 層數上限 `kMaxCarriedDepth = 8` 是存檔與 wire 的安全上限，漏斗要擋 | I4-data 4.4、4.7 | 4.3 |
| M10 | 防作弊在原型階段不考慮（P13） | #404 P14 | 4.2 的上限 |

### 2.2 Engine 還是作者

全部是作者（遊戲層 `games/object_fps_pvp`）。用到的 Engine 機制都照現有介面：`ClientMessage`／`ServerMessage`（#404）、`PeerVisibility::Hide`（#415 N1）、Kernel 的 `Relationship` 與保留訊息的游標。不碰 Engine、Kernel、net Module；要碰就停（第 8.2 節）。

---

## 3. 範圍

### 3.1 做

- S11：`ItemRequest`、`ItemRequestResult` 與 codec；Match 把 `FromPeer<ItemRequest>` 對到玩家；冪等的記錄（4.2）。
- 漏斗 `MoveItems`：I2 的撿起併進來；搬、拆疊、丟下；環、層數、「碰得到」的檢查（4.1、4.3）。
- `PlanPickup` 的輸入擴成樹、放的順序；`HeldEntries` 遞迴；`CarriedPlacer`（商人、倉庫頁）照樹（4.4）。
- S6′：拿著的武器被搬走、丟下（4.5）。
- S12 的「自己看得到、別人看不到」；`ShowPlayers` 的私人資料走到容器裡（4.6）。
- Client：G 鍵丟下手上的武器（送請求）、請求的編號與重連後重送、收到的結果記在一個資源裡給之後的 I4-ui 讀（4.7）。
- `ground_item_rules.json` 加丟下的距離（4.3.4）。
- 守恆測試擴到容器與請求；相關突變；dev_log；物品統合 S6、S8、S9 的實作狀態一格。
- `RoundStacks` 照同一個順序走到穿戴的容器（4.8，Q1＝B）。

### 3.2 不碰

- 屍體、死亡與離場的轉移（I4-death；`Depart` 照 I4-data 的遞迴刪除不動）。
- 翻找、「已翻出」、搜的人看得到、N2 的上限（I4-search）。
- 背包畫面、拖放（I4-ui；本批只給 G 鍵一條送請求的路）。
- 搬到別人的容器、從地上的容器裡拿（要翻找，I4-search 擴「碰得到」）。
- 口袋轉到背包（第 9.3 節）。
- Engine、Kernel、net Module；`ItemIn` 的登記。

---

## 4. 設計

### 4.1 漏斗 `MoveItems`

- 取代 `PickUpItems`，同一個位置：FixedUpdate/PostUpdate，在 `JudgeInteractions` 之後；Match 與 Local World；`SkipDuringResimulation` 照舊（不回滾的決定資料只在權威寫）。
- 讀兩種輸入：`Interacted` 訊息（E，這一步的）與帳本 `inbox` 裡的 `ItemAsked`（請求，Match 由 `FromPeer<ItemRequest>` 轉來，Local 由 Client 放；4.2，修訂 3），`inbox` 每步整批取走。
- **順序**：這一步所有的 actor 照 EntityId 由小到大；同一個 actor 先處理它的 E，再照 `ItemAsked` 放進 `inbox` 的順序處理請求。順序只看 World 裡的值，所以重播同一串輸入得到同一個結果。
- **這一步已經動過的（帳本）**：Kernel 的指令在 System 之後才套用（Bevy 的 `Commands` 同樣延後，`bevy_ecs/src/system/commands/mod.rs:45`、`:1267-1273`），漏斗自己記：每件被搬的件的新位置（holder、格）、被刪的件、拆疊新生成的件、疊的數量（照 `PickUpItems` 的做法當場寫 `Stack`）。後面的操作讀位置一律經帳本，再退到 Query。這是 I4 統合 S11「自己記這一步已經動過的」。
- 搬動一律是同一批指令裡「插入新的 `ItemIn`」或「拿掉 `ItemIn`＋放 `OnGround`」，沒有中間狀態（M2）。

### 4.2 請求、回覆、冪等（S11）

```cpp
enum class ItemOpKind : std::uint8_t { Move = 0, Split = 1, Drop = 2 };
struct ItemOp final {
    ItemOpKind kind = ItemOpKind::Move;
    K::EntityId item = 0;       // 要動的件
    K::EntityId holder = 0;     // Move、Split：放到哪個 holder（自己的玩家或自己樹裡的容器）
    std::uint32_t slot = 0;     // Move、Split：holder 的格清單的第幾格（1 起算）
    std::uint32_t count = 0;    // Split：拿出幾個
};
struct ItemRequest final { std::uint64_t request = 0; ItemOp op; };          // Client -> Match
struct ItemRequestResult final {                                              // Match -> 送的人
    K::EntityId peer = 0;                       // 不在 wire 上（照 CarriedReceived）
    std::uint64_t request = 0;
    std::optional<ItemRefusal> refused;         // 沒有＝做了
    std::uint32_t left = 0;                     // 疊沒搬完的數量（併到同種的疊時）
};
```

- **拒絕的原因**（`ItemRefusal`，只說發生了什麼）：`NoPlayer`（這個使用者沒有玩家）、`NotPlaying`（還沒開打）、`NotAlive`、`Gone`（件不存在或不是物品）、`OutOfReach`（件或目標 holder 不在自己的樹裡）、`NoSuchSlot`、`WrongKind`（格不收這種）、`SlotTaken`（格裡有別的件、也不能併）、`Cycle`（會放進自己或自己的下層）、`TooDeep`（超過 `kMaxCarriedDepth`）、`BadCount`（拆的數量不是 1～疊數−1，或拆的不是疊）。「還沒翻出」由 I4-search 加。
- **Match**（修訂 3）：Main/Update，`AskItemRequests` 照 `userId` 找玩家（`Owner`），把 `ItemAsked{actor, user, peer, request, op}` 放進帳本的 `inbox`；找不到玩家就把 `NoPlayer` 放進 `outbox`（`NoPlayer` 不記進帳本，漏斗裡的也一樣；修訂 4）。漏斗在下一個 fixed step 取走 `inbox`，結果放 `outbox`；`SendItemResults`（Main/Update）把 `outbox` 送成 `ItemRequestResult`。不用訊息跨 Main 與 Fixed：rollback 的 RB-E8 擋（修訂 3）。
- **Local**：Client 的 World 就是權威，請求直接放進 `inbox`（actor＝本機玩家、peer＝0），結果在同一個 World 收到。
- **冪等**：`ItemRequestLedger`（權威的資源，不進 summary，照 `SeatedPlayers`）每個使用者記最近 256 個執行過的 `request` 與它的結果（先進先出）。同一個編號再來：不執行，回記下的結果。亂序沒關係（不靠編號遞增）。限制：被擠出 256 個之外的舊編號再送會再執行一次——要在那之後送了 256 個新請求才可能，寫明、不處理。
- **編號**：Client 每一局開始時抽一個 64 位元的亂數當起點，之後每個請求 +1。Client 程式重開後重新抽，所以不會撞到上一個程式的編號。
- **codec**：`ItemRequest`、`ItemRequestResult` 各一個，版本 1；每個欄位定長寫（`EntityId` 8 bytes、`slot` 與 `count` 4 bytes、`kind` 1 byte）；拒絕的原因 1 byte：0＝成功，其餘＝原因＋1（修訂 5）；`kind` 或拒絕的原因不認得＝`decode` 回 false（net 丟掉並計數）。加了一個 Client 訊息與一個 Server 訊息，net 的協議 hash 會變（預期：舊 Client 連不上新 Match）。

### 4.3 每種操作

共同的檢查（照這個順序，第一個不過就拒絕）：actor 有、開打了、活著 → 件存在、是物品 → **碰得到**：件的最外層 holder（經帳本沿 `ItemIn` 往上走）是 actor。Move、Split 再加：目標 holder 是 actor 或 actor 樹裡的容器（同樣往上走到 actor）→ 格號在 holder 的格清單裡 → 物品的 `slots` 有這一格的種類 → **環**：從目標 holder 往上走不會碰到件自己（含 holder 就是件自己）→ **層數**：目標 holder 的深度＋件的子樹高度 ≤ `kMaxCarriedDepth`。

#### 4.3.1 搬（Move）

- 目標格空著：整件搬過去（容器連內容，內容的 `ItemIn` 不動），插入新的 `ItemIn`。
- 目標格是同一種、可疊的疊，而且件也是疊：能併多少併多少（到物品的疊上限），來源剩下的留在原處，`left` 是剩下的數；全部併完就刪掉來源。一個都併不進去＝`SlotTaken`。
- 目標格有別的件＝`SlotTaken`。不做「兩件對調」（拖放時要不要對調是 UI 的規則，等 I4-ui 有需要再加一種 op）。
- 搬到原來的格＝什麼都不動、回成功。

#### 4.3.2 拆疊（Split）

- 件要是疊，`count` 在 1～疊數−1，否則 `BadCount`。
- 目標格空著：Match 生成一個新的物品實體（`Item`、`Stack{count}`、`ItemIn{holder, slot}`），來源減 `count`。新實體只在權威生成（防複製第 1 條）。
- 目標格是同種的疊：照搬的併法，只併 `count` 個；併不完的留在來源。
- 目標格有別的件、又不能併＝`SlotTaken`（修訂 3）。
- flecs 的 `transfer_item` 是同一個意思：同種的疊加上去、刪來源，否則搬整件（`flecs/examples/cpp/game_mechanics/inventory_system/src/main.cpp:132-155`）；拆疊在 flecs 範例沒有，塔科夫類的伺服器拆疊時由伺服器給新件 id（**憑記憶，未確認**）。

#### 4.3.3 撿起（E，I2 的路併進來）

- 照 I2：`Interacted` 的目標是地上的件才處理；用 `PlanPickup`（4.4）決定放哪；這一步已被前面的 actor 整件拿走的不再處理（帳本）。
- 地上的容器連內容一起撿（內容的 `ItemIn` 不動）；`PlanPickup` 收件的子樹高度，放不進層數內的位置就當放不下。
- 空手撿到武器直接換上（I2 第 4 節第 6 條）**只在放進角色的格時**；放進背包的武器不拿在手上（S6′：`ActiveItem` 只指角色的格）。
- E 沒有請求編號，不回 `ItemRequestResult`（照 I2：放不下就原地不動，Client 的提示已經說了放不放得下）。

#### 4.3.4 丟下（Drop）

- 整件丟（疊整疊丟、容器連內容丟）；同一批指令拿掉 `ItemIn`、放 `OnGround`。
- 位置：玩家腳的位置往面向的水平方向 `drop_distance` 公尺，朝向＝玩家的朝向。玩家腳到那一點之間碰到牆（照開槍用的同一組牆），或那一點超出場地的寬深（修訂 3），就放在腳下。高度（前方或腳下都一樣，修訂 5）：從那一點往下找第一個面（牆盒的頂或地板平面）；找不到就放在腳的高度。
- `drop_distance` 是規則資料：`rules/ground_item_rules.json` 升到第 2 版，加 `drop_distance`（出貨 0.6；必填，程式不留預設），進 `rulesDigest`。地上物品的規則本來就在這張表（`reach`），丟下屬同一類。
- lightyear 的範例同一個形：丟下在 Server 的 System 裡同一批指令拿掉持有的關係、加上地上的物理（`lightyear/examples/timeline_switch/src/server.rs:91-103`）。

### 4.4 `PlanPickup` 的樹與放的順序（S9′、M5）

```cpp
struct HeldEntry final {
    K::EntityId id = 0;
    K::EntityId in = 0;      // 新增：裝著它的容器（0：holder 本身，即角色的格）
    std::uint32_t slot = 0;  // in 的格清單的第幾格
    Item item;
    std::optional<std::uint32_t> count;
};
struct PickupPlan final {
    std::optional<PickupRefusal> refused;
    std::vector<std::pair<K::EntityId, std::uint32_t>> merges;
    K::EntityId into = 0;    // 新增：件放進的容器（0：角色的格）
    std::uint32_t slot = 0;
    std::uint32_t left = 0;
};
PickupPlan PlanPickup(const GameRules&, std::span<const HeldEntry> held, const Item&, std::optional<std::uint32_t> count,
                      std::uint32_t height = 1);  // 新增：件的子樹高度（容器連內容）
```

- **放的位置的順序**（一個函式 `PlacesInOrder`，`PlanPickup` 與 4.8 都用）：先角色的格（格序）；再照前序走 held 裡的容器——每一層照格序，容器自己的格接在它的位置之後；每個容器照它的 `container` 的格序。出貨的資料：角色 1～7 格，再背包的 `pack_1`～`pack_6`。
- 疊（修訂 2）：一個 holder 一個 holder 照順序來——先補這個 holder 同種的疊（照格序），剩下的整件放進它第一個種類對得上、層數放得下的空格；放不完才輪到下一個 holder。例：口袋有空位時不補背包裡的疊；口袋滿了才補背包的疊、放背包的空格。全部放不完的留在地上。不疊的件：照順序第一個空位。held 裡沒有容器時，結果和 I2 逐件相同（既有測試不改判定）。
- `HeldEntries`：從角色的 `HeldItems` 往下遞迴，每件記 `in`。
- **`CarriedPlacer`**（商人、倉庫頁）：把「身上」的樹攤成 `HeldEntry`（id＝前序位置＋1，`in`＝父那件的 id）；`into != 0` 時把件加進那一件的 `contents`。商人的「全部放得下才給」、倉庫頁的「整件搬」都不改，只是放得進背包了。
- 層數：位置的深度＋`height` > `kMaxCarriedDepth` 的位置跳過。存檔超過這個深度會讀不回來（I4-data 4.4），所以三個呼叫的地方都要擋，放在 `PlanPickup` 一處。

### 4.5 拿著的武器被搬走（S6′）

- 漏斗搬走或丟下某件時，若它在 actor 的 `ActiveItem.slot`（且 `slot != 0`）：照 #384 開始一次換到預設武器（`BeginChange(active, 0, now, 那把武器, timings)`：換彈中止、彈匣與子彈不動）。下一步 `SwitchWeapons` 看到手上的格沒有武器，收槍時間是 0（`PvpWorld.cpp:584`：`hide` 為空），當步換成 0，再照拳頭的 `drawSeconds` 拔出來。不加新的轉換：#384 原有的「手上沒有武器＝立刻收完」直接接上。
- 正在換、目標格的武器被搬走：#384 原有的「目標格不再有武器＝這次換槍取消」（`PvpWorld.cpp:589-592`），不改。
- 正在換、起點與目標兩格的武器同一步都被搬走（修訂 4）：取消會停回空的起點格，所以改成開始換到預設武器（同第一條）。
- 武器從角色的一格搬到角色的另一格：照格算——原來那格空了就換到預設武器，不跟著搬（出貨的資料裡武器格的種類不同，走不到）。
- 搬進手上那一格（例：從背包搬進 `primary`）：不自動拿在手上；只有 E 撿起照 I2 的規則。

### 4.6 可見性（S12 的一半）、私人資料

- `ShowPlayers` 對每個 Peer：在容器裡的件（holder 本身是物品），最外層 holder 不是這個 Peer 控制的玩家 → `Hide`。N1 逐層算，所以只要藏容器的直屬件，更深的跟著藏；地上的容器最外層是它自己（不是玩家），內容誰都看不到（S8′）。
- 自己的樹（遞迴）每件 `ShowPrivate<Magazine>`、`ShowPrivate<Stack>`。
- 開打前（`everything = false`）照舊：只 `Show` 自己的玩家、場景物件、地上的件；容器的內容跟著持有者，同一條規則照樣藏。
- 比過：replicon 的過濾也是「預設看得到、有過濾才藏」（`bevy_replicon/src/server/visibility/client_visibility.rs:15`）；Unity 的 GhostGroup 子項目不能單獨藏（`com.unity.netcode/Documentation~/ghost-groups.md:25`），所以 I4 統合 Q1 選了 N1。

### 4.7 Client

- **G 鍵**：開打後、活著、手上是物品（`ActiveItem.slot != 0`）時，送 `Drop{手上那件}`。手上是拳頭時不送（沒有東西可丟）。不預測（M3）：武器等 Match 的結果複製回來才從手上消失。
- **編號與重送**：Sim World 的資源記起點、下一個編號、還沒收到結果的請求；重新入座（和上繳重送同一條路）時把還沒收到結果的請求照原編號再送一次。收到結果就從待送拿掉，記在「最近的結果」給 I4-ui 讀。
- 「放不放得下」的提示（`GroundView.cpp:67`）經新的 `HeldEntries` 讀樹；Client 看得到自己容器的內容（4.6），所以和 Match 算的一樣。

### 4.8 換彈從哪裡拿子彈（Q1＝B，修訂 1）

`RoundStacks` 改成照 `PlacesInOrder` 的順序走：先角色的格，再穿戴的容器。Match 判定與 Client 預測同一段；Client 看得到自己容器裡的疊（4.6），兩端一樣。

---

## 5. 別家對照（路徑相對 `~/Code/GitHome`；Bevy `6a911653f`、bevy_replicon `d80c849`、lightyear `736e1695`、flecs `09790b5f7`）

| 問題 | Bevy／replicon（主） | Unity Netcode | lightyear、flecs | 塔科夫類 | GYO 怎麼取 |
|---|---|---|---|---|---|
| Client 送請求給 Server | replicon `FromClient<T>{client_id, message}`，Server 端是一般的訊息（`bevy_replicon/src/shared/message/client_message.rs:458-470`）；註冊時選通道，可靠有序（`src/shared/backend/channels.rs:187-194`、`client_message.rs:87`）；**沒有請求編號、沒有冪等**，交遊戲 | RPC 是可靠封包（`com.unity.netcode/Documentation~/rpcs.md:31`）；收到的是一個帶 `ReceiveRpcCommandRequest.SourceConnection` 的實體（`Runtime/Rpc/RpcCommandRequest.cs:74-79`）；也沒有冪等 | lightyear 範例不用請求，撿丟直接看輸入（`examples/timeline_switch/src/server.rs:54-135`） | 送「搬、拆、併、丟」一串操作，伺服器回結果（**憑記憶，未確認**） | `ClientMessage`＋`FromPeer`（同 replicon 的形）；編號與冪等放在遊戲的訊息裡（#404 第 5.2 節「不做」，I4 統合 S11） |
| 誰改位置、Client 預不預測 | — | 撿起這類跟非預測物件的互動，文件建議等 Server 確認、用動畫遮延遲（`Documentation~/prediction-details.md:38`） | lightyear：Server 的 System 決定撿誰（最近的一個）、丟下同一批指令（`server.rs:91-131`） | Server 權威（**憑記憶**） | 只在權威改，不預測（M3） |
| 一步裡的指令延後套用 | `Commands` 在 `ApplyDeferred` 才套用（`bevy_ecs/src/system/commands/mod.rs:45`、`:1267-1273`） | — | flecs 整箱搬時先 defer（`main.cpp:157-171`） | — | 漏斗自己記帳本（4.1） |
| 放進自己 | Bevy 擋自己指自己（`bevy_ecs/src/relationship/mod.rs:168-178`）；更深的環不擋，`iter_ancestors` 遇環會無限走（`relationship/relationship_query.rs:127-135`），交使用者 | — | flecs `ContainedBy` 是 Exclusive（`main.cpp:279-281`），不擋環 | — | Kernel 不擋（I4 統合第 1.2 節），漏斗擋（4.3） |
| 疊的併與拆 | — | — | flecs：同種的疊加上去、刪來源（`main.cpp:132-155`） | 拆疊時伺服器給新件（**憑記憶**） | 4.3.1、4.3.2 |

偏離：Bevy 生態沒有現成的背包 crate（本機沒有，未查；I4 統合第 9 節）。冪等是我們加的：replicon 與 Unity 都交遊戲，GYO 照 U4 在遊戲層做；膠水量＝一個資源（每使用者 256 筆）。

---

## 6. 判定與比對值

- **不改既有測試的判定**。held 裡沒有容器時 `PlanPickup` 逐件相同；I2 的撿起測試、商人、倉庫頁、存檔、上繳的既有測試照舊要過。若實作時發現哪個既有判定非改不可（例：某個商人測試的存檔帶了背包、原本判「放不下」），照「改判定的檢證」寫明守的性質、緩的面、緊的面，停下回報。
- **核心 PvP**（`object_fps_pvp_core_script`）：沒有人帶容器、沒有人送請求；`res` 行與 coverage 行改前改後逐行相同。`rulesDigest` 因 `ground_item_rules.json` 加 `drop_distance` 而變；net 的協議 hash 因多兩個訊息而變（兩者預期）。照「一台機器上比改前改後」，用這台 Mac。

---

## 7. 測試、守恆、突變

### 7.1 新測試（本機＋L1 三平台；標籤照檔案原本的）

| 檔 | 測什麼 |
|---|---|
| `tests/object_fps_pvp/world/PickupTests.cpp` | `PlanPickup` 照樹：口袋滿了放進背包、同種的疊先補身上再補背包、背包也滿＝拒絕；held 沒有容器時和現在相同；`height` 超過層數的位置跳過；E 撿起背包（空的、帶內容的）；放進背包的武器不拿在手上；同一步兩人撿同一件（小的 id 拿到） |
| `tests/object_fps_pvp/world/ItemRequestTests.cpp`（新） | 搬、拆疊、丟下的每種成功；每種拒絕一案（`NoPlayer` 到 `BadCount`）；冪等：重送、晚到（隔幾步）、亂序（先 8 再 7）結果相同、只執行一次；同一步兩人搬同一件、拆同一疊（照 id 順序，後的拿到 `Gone` 或 `OutOfReach`）；同一人同一步兩個請求，後一個看到前一個的結果（帳本）；環被擋（背包放進自己、放進自己裡面的容器）；層數被擋；丟下的位置（前方、碰牆放腳下）；S6′：手上的武器被搬進背包、被丟下 → 收槍時間 0、拳頭的拔槍時間、換彈中止；Local World 走同一條路 |
| `tests/object_fps_pvp/world/ItemRequestTests.cpp`（可見性段） | Match＋兩個 Client：A 背包裡的件 A 的 Client 收得到（含 `Stack`）、B 的 Client 收不到；A 把背包丟下 → A 的 Client 也收不到內容；B 撿起 → B 收得到 |
| `tests/object_fps_pvp/world/HandInTests.cpp` | 請求的 codec 來回；不認得的 `kind`、拒絕原因 `decode` 回 false |
| `tests/object_fps_pvp/client/MerchantTests.cpp`、`StashTests.cpp` | 口袋滿了，商人給的釘子放進背包；倉庫頁拿出來時放進背包；背包也滿＝照舊什麼都不給；容器整件拿出來時層數超過＝放不下 |
| `tests/object_fps_pvp/client/ClientTests.cpp` | G 鍵送 `Drop`、手上是拳頭不送；重連後照原編號重送沒收到結果的請求 |
| `tests/object_fps_pvp/RulesTests.cpp` 或 `InventoryRulesTests.cpp` | `ground_item_rules.json` 第 2 版：缺 `drop_distance`、非正數、第 1 版都是讀檔錯誤；進 `rulesDigest` |
| （Q1＝B）`tests/object_fps_pvp/world/InventoryTests.cpp` | 口袋沒子彈、背包有：換彈從背包拿；兩處都有：先拿身上的 |

### 7.2 守恆

`PickupTests.cpp` 的隨機守恆（`[pu-conservation]`）擴成：隨機的撿、搬、拆、丟（含容器、含同一步多人）之後，每件物品恰好有 `ItemIn` 或 `OnGround` 之一；holder 都存在；沒有環；深度 ≤ 8；種類對得上；疊在範圍內；每種物品的總數只因拆疊（件數多一、總數不變）與換彈改變。Match 與兩個 Client 都檢查（Client 看得到的那部分）。

### 7.3 突變（D184：只跑相關的）

新突變（ids `pvp-i4m-`，加在 `games/object_fps_pvp/docs/mutations.json`）約 14 個，每個寫明殺它的測試與預期訊息：

| id | 改什麼 | 該被誰抓 |
|---|---|---|
| `pvp-i4m-no-idempotency` | 不查帳，同一個編號再執行一次 | `ItemRequestTests`（冪等） |
| `pvp-i4m-drop-two-steps` | 丟下時 `OnGround` 晚一步才放（拆成兩步） | 守恆 |
| `pvp-i4m-actor-order` | actor 照 id 由大到小 | 同一步搶同一件 |
| `pvp-i4m-no-ledger` | 位置不經帳本、只讀 Query | 同一人兩個請求、同一步搶同一件 |
| `pvp-i4m-no-cycle` | 不擋環 | 環 |
| `pvp-i4m-no-depth` | 不擋層數 | 層數 |
| `pvp-i4m-reach-any` | 「碰得到」不看最外層 holder | `OutOfReach` |
| `pvp-i4m-split-whole` | 拆疊允許 `count` 等於疊數 | `BadCount` |
| `pvp-i4m-place-order` | 放的順序先容器再角色 | `PlanPickup` 照樹 |
| `pvp-i4m-plan-flat` | `HeldEntries` 不遞迴 | `PlanPickup`、商人、倉庫頁 |
| `pvp-i4m-wield-in-pack` | 放進背包的武器也拿在手上 | E 撿起 |
| `pvp-i4m-s6-keep` | 手上的武器被搬走時不開始換槍 | S6′ |
| `pvp-i4m-show-contents` | 容器的內容不藏 | 可見性 |
| `pvp-i4m-private-flat` | 私人資料只給直屬件 | 可見性（`Stack`） |

另外跑 `find` 落在改動範圍、或殺它的測試被改到的既有突變（`GroundItems.cpp`、`CarriedPlacer.cpp`、`GroundView.cpp`、`ShowPlayers` 的；實作時照 `run_mutations.py` 列出）。完整重跑在合併前背景跑一次（D184）。

---

## 8. 批次（一條線、一個 PR：本 draft PR 接著放實作）

| 步 | 內容 | 模型／檔位 | 估時 |
|---|---|---|---|
| 1 | `PlanPickup` 的樹與順序、`height`、`HeldEntries` 遞迴、`CarriedPlacer`；PickupTests、MerchantTests、StashTests | Opus／high | 0.75 天 |
| 2 | `ItemRequest`／`ItemRequestResult`、codec、`ItemAsked`、帳、`ground_item_rules` 第 2 版；Client 的 G 鍵、編號與重送 | Opus／high | 0.75 天 |
| 3 | 漏斗 `MoveItems`（撿起併入、搬、拆、丟、檢查、帳本）、S6′；ItemRequestTests | Opus／high | 1 天 |
| 4 | 可見性、私人資料；（Q1＝B）`RoundStacks`；守恆擴充 | Opus／high | 0.5 天 |
| 5 | 突變、核心 PvP 改前改後、設計審查（Opus／high）、純淨 Code Review（Fable／high）、dev_log、物品統合 S6／S8／S9 的實作狀態；L1 三平台（自己 dispatch、`gh run watch --interval 60`、只開一個）；合併前完整突變重跑 | 同左 | 0.75 天 |
| | 合計 | | 3.75 天（3.5～4） |

### 8.1 每批的設計審查

第 3 步後與第 5 步各一次 Opus／high 的設計審查（只給程式與本份，看有沒有加守衛、加特例、繞過機制）；第 5 步的純淨 Code Review 只給 git 範圍（`agents/navigator.md`）。

### 8.2 停止條件

1. 要改 S4′、S6′、S8′、S9′、S11、S12 或 N1 的形狀（例：S11 的 op 不夠、要對調一種）→ 停，回 I4 統合改，交使用者核准。
2. 既有測試要改判定才過 → 停，照「改判定的檢證」寫明再交。
3. 核心 PvP 的 `res` 行或 coverage 行改前改後不同 → 停，查原因。
4. 要動 Engine、Kernel、net Module（例：保留訊息的容量、`PeerVisibility` 的介面）→ 停，交使用者。
5. 倉庫頁、商人的既有行為（全部放得下才給、整件搬）因 `PlanPickup` 改了而變 → 停，交主會話。
6. 任一步超過自己估時的 1.5 倍，或合計超過 5.6 天（3.75 × 1.5），或單一問題查超過 2 小時 → 停，回報（`time-box-and-decision-gate`）。
7. 需要 Linux 主機的步驟 → 等使用者說可以（只經 `docker --context gyo-linux`）。

### 8.3 和其他卡碰不碰到同一批檔

- I4-death、I4-search 還沒開卡；它們之後也碰 `PvpWorld.cpp` 與漏斗，照 I4 統合第 3.1 節後合的一方 merge gyo2。
- 過場卡（`gyo2-cutscene`）、靶的命中表示卡（`gyo2-target-hit-marker`）正在做：可能碰 `ClientWorld.cpp`；後合的一方 merge gyo2（不 rebase）。

---

## 9. 決策點

### 9.1 要使用者決定的（修訂 1：已定，原話「照建議」）

| # | 問題 | 選項 | 推薦與理由 |
|---|---|---|---|
| **Q1**（**已定：B**） | 換彈要不要從穿戴的容器（背包）拿子彈？（I4-data 第 4.12 節第 3 點轉來）例：口袋沒有釘子、背包裡有一盒，按 R 會不會換彈？ | **(A)** 只從角色的格拿（現在的做法；背包裡的子彈要先搬到口袋）<br>**(B)** 先角色的格、再穿戴的容器，順序和撿起的放法同一個（`PlacesInOrder`）<br>**(C)** 做成規則資料（例：換彈規則加一欄「從容器拿」），出貨值另定 | **推薦 (B)**。機制：放與拿用同一個順序，「身上有沒有這種子彈」只有一個答案；使用者定過「口袋留著（等背包做完了，轉去放背包）」，口袋之後轉到背包時，(A) 會讓背包裡的子彈換不了彈，那時又要回頭改。取捨：(B) 讓背包等於一個大口袋，少了「整理彈藥」的玩法（塔科夫類要先放到胸掛或口袋才快換，**憑記憶，未確認**）；要那種玩法時，換彈時間按來源不同是另一條規則，屬數值分布重設計（`-stat-layout-redesign-after-inventory`）。(C) 多一欄規則、多一個 `rulesDigest` 欄，現在沒有兩種值的需求。成本：(B) 約 1 小時（`RoundStacks` 換成走 `PlacesInOrder`＋兩個測試） |
| **Q2**（**已定：A**） | 漏斗的決定性（同一步搶同一件、帳本）這一局部要不要升 xhigh？（任務卡交代先問） | **(A)** 全部 high；第 3 步後的設計審查專看漏斗<br>**(B)** 第 3 步的漏斗實作與它的審查用 xhigh，其他 high | **推薦 (A)**。這一局部沒有時間或網路的不確定：順序只看 World 裡的值（actor id、訊息寫入順序），帳本是單一 System 內的資料，錯了會被「同一步兩人搶同一件」「同一人兩個請求」與隨機守恆抓到；使用者 2026-11-19 定過 xhigh 只在要調查時用。(B) 的時機：第 3 步的測試出現解釋不了的失敗時，照停止條件停下再問 |

### 9.2 本卡自己判的（隨本份核准）

1. **漏斗取代 `PickUpItems`、名字 `MoveItems`**，同一個排程位置；E 與請求共用帳本與順序（M1）。
2. **同一個 actor 先 E 再請求**：E 是這一步輸入裡的動作，請求是之前到的訊息；固定下來即可，哪個先都不影響防複製。
3. **op 只做三種（搬、拆疊、丟下）**，搬到有別的件的格＝`SlotTaken`，不做對調；要對調等 I4-ui 有需要時改 I4 統合 S11。
4. **拆疊與併疊共用一條路**：搬疊到同種的疊＝能併多少併多少；拆疊＝只拿 `count` 個的搬。
5. **「碰得到」＝件與目標 holder 都在自己的樹裡**：本批只有自己的東西能經請求動；地上的件只能用 E（I2 的射線與距離），不另寫第二套距離判定；從地上的容器、屍體裡拿等 I4-search 擴這個函式。
6. **冪等用「每使用者最近 256 筆」的先進先出帳**，不靠編號遞增（亂序也對）；編號起點每局亂數抽。256 是安全上限，不是玩法值。
7. **放的順序：先角色的格，再照前序走穿戴的容器**（M5 交本批定）：held 沒有容器時和 I2 完全相同；出貨的背包在第 7 格，前序和「先身上再背包」一致。
8. **`PlanPickup` 收件的子樹高度**，層數在 `PlanPickup` 一處擋：存檔超過 8 層讀不回來，商人、倉庫頁、撿起三處都要擋。
9. **S6′ 不加新轉換**：漏斗呼叫 #384 的 `BeginChange`，`SwitchWeapons` 原有的「手上沒有武器＝收槍時間 0」接上；拳頭的拔槍時間照算。武器在角色的格之間搬不跟著（出貨資料走不到）。
10. **放進背包的武器、從背包搬進武器格的武器都不自動拿在手上**；只有 E 撿進角色的格照 I2。
11. **丟下的距離是規則資料**（`ground_item_rules.json` 第 2 版 `drop_distance`，出貨 0.6 m，必填）；碰牆放腳下、往下找第一個面。
12. **G 鍵只丟手上的件**；手上是拳頭不送。背包裡的件怎麼丟由 I4-ui 的畫面送同一個 `Drop`。
13. **Client 重新入座時重送沒收到結果的請求**（照上繳重送的那條路），冪等在這裡才真正用得到。
14. **Match 的請求先轉成遊戲的 `ItemAsked` 再進漏斗**：Local World 直接放 `ItemAsked`，漏斗不分 Match 或 Local。修訂 3：`ItemAsked` 經帳本的 `inbox` 交給漏斗，不是訊息。

### 9.3 要轉給其他卡的（主會話轉）

- **I4-search**：「碰得到」由本批的一個函式判（4.3），翻找時擴成「正在搜的 holder 裡已翻出的件」；可見性由本批的 `ShowPlayers` 藏，翻出給搜的人那一半照 S12 加在同一處。
- **I4-death**：死亡與離場的轉移照 I4 統合 S11 走漏斗；本批的漏斗只收 E 與請求，I4-death 加第三種來源。
- **I4-ui**：送 `ItemRequest`；結果在 Client 的「最近的結果」資源；拖到有東西的格要不要對調，需要時回 I4 統合改 S11。
- **口袋轉到背包**（I4-data 修訂 3 轉來的待辦，使用者原話「口袋留著（等背包做完了，轉去放背包）」）：本批不做。建議時機：I4-ui 合併後（玩家能在畫面上整理背包時），一張小卡改角色資料，交主會話記進〈後續小事〉。

---

## 10. 沒查到、未確認的

- 塔科夫類伺服器的請求形狀（一串操作、拆疊給新 id）、換彈時從哪裡拿彈匣：憑記憶，**未確認**。
- 請求的帳 256 筆：沒有依據，只是遠大於一個玩家幾秒內會送的數量；量不到壓力，不調。
- `drop_distance` 0.6 m：沒有依據，讓丟下的件在腳前、低頭看得到；使用者試過再改資料。
- 保留訊息的預設容量 1024（`Declarations.hpp:42-49`）：大量請求灌滿時最舊的會被丟、Client 收不到結果；原型不防作弊（P13），不處理。
