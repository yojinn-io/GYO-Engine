# I4-search 翻找：事前宣告（`v8-arch-gyo2-inventory-i4-search`）

任務卡 2026-12-09（使用者在主會話說「全部開」，同時開 I4-death、I4-search、I4-ui、卡 1、卡 2）。範圍照 [I4 統合宣告](inventory-i4-integration-declaration.zh-Hant.md)（以下稱「I4 統合」）第 3.2 節 I4-search 一列；形狀（S4′、S8′、S11、S12、S13、N2）由 I4 統合定。本份只定 S12 的欄位細節與做法；Q1、Q2 已定（第 10.1 節）；要改 I4 統合的只有 §0.1 的例子（Q1 C；Q2 定 A，S11 不改），核准後在本 PR 一起改。

本份只寫 I4-search 的範圍、怎麼做、怎麼驗、怎麼量。核准前不實作。作者 Opus 5.5／high。

修訂 0（2026-12-09）：初稿。讀的現況：gyo2 `e487f7b13`（含 #450 I4-move、#415 I4-net、#432 I4-data、#471 遊戲內資訊研究的決定 `v8-research-ingame-info-q1-q5`）。

修訂 1（2026-12-09）：照 I4-death 卡的回覆（draft #476 修訂 1，head `9dd64f4be`，未核准）改屍體的交界：屍體的 component 是 `Corpse{character, user, at, yaw, tick}`；**屍體的 `Interactable`、碰撞盒、交互距離由本批加**（照 `Corpse` 認），I4-death 不加；I4-death 的 `ShowPlayers` 先把「最外層 holder 是屍體的件」對所有 Peer 藏起來（沒有空窗），本批的「root 不是玩家時只給已翻出的人」蓋過它。改第 3.1、3.2、4.1、4.6、9、9.3、10.2 節。

修訂 2（2026-12-09）：回 I4-ui 卡兩題（draft #474 第 9.3 節，主會話轉），並依它關背包的時機重看 Q2。(1) 從正在搜的 holder 拿東西，用 I4-move 原有的 `Move`／`Split`／`Drop`，請求形狀不變，只是「碰得到」變大（4.5 新增一段）。(2) 進度＝自己的 `Searching{holder, next}`＋共通規則的 `seconds`；Match 拿 `ClientView::remoteTick − rttTicks / 2` 當「現在」（4.2）。**Q2 改推薦 A**，原因是 B 和 I4-ui 的時機對不上：I4-ui 的背包開著時不讀 E，E 只在背包關著時按得到。所以玩家沒開背包就在翻時，「關背包送 `StopSearch`」永遠不會送，B 想要的緊張感做不到；改成按 E 一開始搜就自動打開背包，Q1 C 的「再按 E」又按不到。Q2 另加 (C)「焦點離開就停」並列。10.2 第 8 條的理由改正：背包開著時視角不讀，視線不會因為開畫面而斷。改第 0、4.2、4.4、4.5、4.8、8.1、9.3、10.1、10.2、10.3 節。

修訂 3（2026-12-09）：I4-ui 卡回覆已照修訂 2 改（#474 修訂 2，`304b1bc22`），沒有對不上的地方。補一條：`NotRevealed` 的拒絕文字 `refusal.item.not_revealed`，照卡 1 的規則由加這個列舉值的本批加（I4-ui 照列舉逐個查表）。改第 4.8、9.3、10.3 節。

修訂 4（2026-12-10）：**Q1 定案 C**（使用者 side chat 2026-12-10「照建議，選 C，操作上實際和B差不多，但是成本卻低了好多。」，主會話轉、HANDOFF `v8-arch-gyo2-1210-475-i4-search-q1-c`）。內文「（Q1 選 C）」的段照做，A、B 的分支不做。記下 I4-death Q2 定 D 的預告（新 set `ItemMoveSet`，待它核准後通知）。改第 0、9.3、10.1 節。

修訂 5（2026-12-10）：對齊卡 1（焦點卡 #473）第 3.8 節的定案：正在搜屍體時，焦點卡顯示「調べている」（不寫鍵：屍體再按 E 不做事）。翻找的提示（`prompt.search`、`prompt.searching`）由本批和卡 1 之中後合併的一方加成 line。不是新的使用者決定。改第 4.8、8.1 節。

修訂 6（2026-12-10）：**Q2 定案 A**（使用者 side chat 2026-12-10「選 A，把 Minecraft 對照和 D 一起轉過去」，side chat 轉）：只有打斷會停，不加 `StopSearch`、不看焦點；I4-ui 關背包時不送東西。別家對照加 Minecraft 與塔科夫查到的部分（side chat 查的），選項 D「移動就停」記在決定紀錄。Q2 B、C 的段拿掉。改第 0、3.1、4.4、4.5、4.8、5、8.1、8.2、9、9.3、10.1、10.2、10.3、11 節。

修訂 7（2026-12-10）：I4-death 通知 #476 Q2 定 D（#476 修訂 4，`f3e1aa54e`，I4 統合 S11 已照使用者核准的稿改）：新 set `ItemMoveSet`，label 在 `GroundItems.hpp`；成員 `LeaveCorpses` → `MoveItems`。本批的拿與放都在 `MoveItems` 裡，所以已經在這個 set 裡；`SearchItems` 不改物品位置，不入 set。另記：屍體在死亡那一步的同步點才出現，翻找從下一步起才能開始。改第 9.3 節。

修訂 8（2026-12-10）：實作與第 5 步審查之後（設計審查 Opus／high、純淨 Code Review Fable／high；不是新的使用者決定，合併前核准時確認）。(1) `SearchItems` 放在 FixedUpdate 的 `Last`，不是 PostUpdate：Kernel 的指令在 stage 結尾才套用，同在 PostUpdate 會讀到 `MoveItems` 還沒套用的 `ItemIn`，把放的人剛翻出的件清掉；「在 `MoveItems` 之後」的意思不變。(2) 設計審查第 1 點：同一步「整個撿起再丟下」時，`SearchItems` 看不到中間狀態，別人的 `Revealed` 不會被忘掉。查下去是 I4-move 起就有的缺陷：Kernel 的同步點先套所有 Remove、再套所有 Insert（`engine/ecs/kernel/src/World.cpp:1000`、`:1120`），同一步「E 撿起（拿掉 `OnGround`、插 `ItemIn`）再 `Drop`（拿掉 `ItemIn`、插 `OnGround`）」的件最後兩個都有（任何件都會，本批的測試抓到）。漏斗拒絕「這一步才從地上撿起的件」的 `Drop`（`OutOfReach`：它還不在手上）；這一步就不會出現，撿起後由 `SearchItems` 照 4.4 第 2 條停、照 4.2 忘（4.5）。(3) 設計審查第 2 點：放進去的格裡原本有件、而且還沒翻給自己 → `NotRevealed`（不合併、不回 `SlotTaken`；看不到的件不能碰，也不透露那格有東西），排在 `BadCount` 之後、`SlotTaken` 之前（4.5）。(4) 第 7 節照實際：宣告預期的改判定在 `ItemRequestTests.cpp`；另有兩處超出第 7 節（`HandInTests` 拒絕原因的邊界、`PickupTests` 守恆 (f)），使用者已確認（HANDOFF `v8-arch-gyo2-1210-475-judgment-b-c`）。(5) 量測程式的執行檔照同組名字叫 `gyo_object_fps_pvp_search_budget`；T3 沒有直接量（要量每 tick 新實體的位元組得動 net Module，第 9.2 節第 5 條），N2 的逐 tick 上限由 net 的測試守。(6) 4.8 的拒絕文字：gyo2 還沒有 Client 的物品拒絕文字表，本批沒加，交卡 1／I4-ui。(7) 純淨 Code Review 第 1 點：「這個 E 是搜還是撿」原本 `MoveItems` 與 `SearchItems` 各判一次（Client 的提示再判一次），改成共用的 `EStartsSearch`，而且 E 只由 `MoveItems` 處理——E 對沒在搜的地上容器時寫 `Searching{holder, 0}`，`SearchItems` 不讀 `Interacted`，照 `next == 0` 的路徑在同一步設 `next = now + 一件的 tick 數`（時間和原本相同）。不這樣改時，`MoveItems` 撿起的那個 E，`SearchItems` 在下一個 stage 又讀一次（本機測試抓到）。改第 3.1、4.1、4.4、4.5、6、7 節。

---

## 0. 結論先講

例：A 在訓練圖看著地上的背包（裡面有槍與兩盒釘子），焦點卡寫「[E] 調べる 背包」，A 按 E：Match 讓 A 開始搜這個背包，背包裡的件照格序每 0.5 秒翻出一件，翻出的才送給 A 的 Client。B 站在旁邊：看得到地上的背包，看不到裡面。A 翻出槍之後送 `ItemRequest{Move: 槍 → A 的 primary}`，槍到 A 手邊；還沒翻出的釘子 A 送請求去拿，回 `NotRevealed`。A 走出 2 公尺，搜被打斷，東西原地不動；A 回來再按 E，已翻出的不必再翻（槍已經拿走了，剩下的照順序接著翻）。B 也按 E 搜同一個背包：B 從頭翻，A 翻過的對 B 沒有作用。（Q1 選 C 時）A 正在搜這個背包時再按一次 E，整個背包連內容撿起來（照 I2 的放法）。

1. **搜的對象＝不是玩家的 holder**：地上有 `container` 的物品（S8′）；I4-death 的屍體（S13）在它合併後加一行認進來。開始＝E 的 `Interacted` 指到它（焦點與距離照 `InteractionFocus`／`FindInteraction`，研究 Q1 A）。
2. **狀態在搜的人身上**：`Searching{holder, next}`（正在搜誰、下一件幾時翻出）與 `Revealed`（已翻給自己的件，記在哪個 holder 下翻出的）。Match 與 Local 決定；Match 只把這兩個私下送給這個玩家自己的連線（給 I4-ui 讀「正在搜的 holder、翻出的進度」）。
3. **共通規則的新種類 `search`**：`rules/search_rules.json` `{ "version": 1, "seconds": 0.5, "order": "slots" }`——每件幾秒、照什麼順序（現在只有一種：holder 的格序，容器照前序往下）。進 `rulesDigest`。
4. **打斷**：死了、holder 不在了或不再是搜的對象（被撿起）、離開 holder 超過交互距離、開始搜別的（Q2 定 A：只有這些會停）。打斷只停 `Searching`，物品不動、`Revealed` 留著。（已被取代：冷庫 `docs/architecture/target/v2/pvp-corpse-open-declaration.zh-Hant.md` 第 1.5 節，沒翻完就打斷的，下一次從第一件重新翻）
5. **只能拿翻出的**：I4-move 的「碰得到」擴成「在自己的樹裡，或在正在搜的 holder 下而且已翻給自己」；放進正在搜的 holder 也可以（放進去的件算翻給放的人）。新拒絕原因 `NotRevealed`。
6. **可見性**：容器或屍體裡的件，最外層 holder 是玩家時只給那個玩家（I4-move 已做）；最外層 holder 不是玩家（地上的容器、屍體）時只給 `Revealed` 有它的玩家。用 N1 的 `Hide`。
7. **N2 的上限**：`match/match.json` 加 `replication.spawn_bytes_per_tick`，出貨 2048（每 Peer 每 tick 新開始送的位元組，約 1 Mbps）。只有 Match 讀、不進 `rulesDigest`。
8. **量測**：一支手動跑的量測程式（照 `gyo_net_budget` 的做法，不是 ctest）量「N 人同時翻找」與「一千個物品實體」每 tick 的時間與每 Peer 下行；門檻在第 6.3 節，超過就停下比較做法（P5 (3)）。
9. **要使用者決定的兩題**（第 10.1 節）：Q1 地上的容器按 E 是搜還是撿（**定案 C**，修訂 4）；Q2 除了打斷之外，翻找還在什麼時候停（**定案 A**：不另加，修訂 6）。

上段（可見性、預算）。模型／檔位：實作 Opus／high、設計審查 Opus／high、純淨 Code Review Fable／high（機制級：可見性與 net 預算）。估時 3.75 天（3.5～4；I4 統合粗估 2.5～3，多的是量測程式與 Client 的提示；Q2 定 A 省下停止的請求約 1 小時，估時不改，第 9 節）。

---

## 1. 現況（讀程式得到的，gyo2 `e487f7b13`）

| 處 | 現在 | 證據 |
|---|---|---|
| 交互 | `JudgeInteractions`（FixedUpdate/PostUpdate，Match 與 Local）：按 E、活著的玩家照 id 由小到大，`FindInteraction` 找到的寫 `Interacted{actor, target, tick}` | `src/world/Interaction.cpp:46-60` |
| 交互的距離 | 目標自己的 `InteractionReach`，沒有就用規則的 `interaction.reach`；地上的件放 `ground_items.reach`（出貨 2.0 m） | `Interaction.cpp:24-41`；`GroundItems.cpp:153-157`；`assets/object_fps_pvp/rules/ground_item_rules.json` |
| Client 的焦點 | `InteractionFocus`（Sim 與 Solo World）問自己玩家的 `FindInteraction`；提示照焦點寫 | `src/client/InteractionView.cpp:37-133`；`GroundView.cpp:36-44`（「[E] 拾う」） |
| 漏斗 | `MoveItems`（FixedUpdate/PostUpdate，在 `JudgeInteractions` 之後，權威）：E 撿地上的件、請求的搬拆丟；15 個參數（Kernel 上限 16） | `src/world/GroundItems.cpp:454-506`、`:518` |
| E 撿地上的容器 | 整個連內容撿起（`PickUp`，`PlanPickup` 收子樹高度） | `GroundItems.cpp:397-446` |
| 「碰得到」 | 件不在自己的樹＝`OutOfReach`（在別人手上、在地上）或 `Gone`；目標 holder 要在自己的樹 | `GroundItems.cpp:326-344` |
| 拒絕原因 | 11 種，`BadCount` 最後；codec 0＝成功、其餘＝原因＋1 | `include/.../world/ItemRequests.hpp:49-75`；I4-move 修訂 5 |
| 可見性 | `ShowPlayers`（Match，Main/Update）：開打後 `everything = true`；holder 是物品的件，最外層 holder 不是這個 Peer 的玩家就 `Hide`；**holder 不是物品的件不算「容器裡」**（`:1484`） | `src/world/PvpWorld.cpp:1475-1530` |
| N2 | `NetEntry::SpawnBytesPerTick(bytes)`：每 Peer 每 tick 新開始送的實體的位元組，0＝不限（預設）；超過的照累積優先度等下一 tick，連同它的關係指到的新實體 | `engine/modules/net/include/engine/net/Replication.hpp:919-923` |
| N2 在遊戲裡 | 沒有設（`ValueBytesPerTick` 也沒有設） | `git grep SpawnBytesPerTick games` 沒有結果 |
| 規則種類 | `kRuleKinds`（`Rules.cpp`）：每種一列，名字、哪一端必填、讀檔、取用、hash；digest 的格式標籤 `rules/11` | `src/world/Rules.cpp:28`、`:66-77` |
| 一端自己的設定 | `match/match.json`（`hand_in`、`net`），只有 Match 讀、不進 `rulesDigest` | `include/.../world/Config.hpp:1-60`；`assets/object_fps_pvp/match/match.json` |
| net 的量測程式 | `gyo_net_budget`：手動跑、不是 ctest；trace 量每個 System 的時間、`ServerHost::BytesSentTo` 量下行 | `tests/common/net/NetBudget.cpp:1-27` |

---

## 2. 前提表

### 2.1 已定的前提（本份不推翻）

| # | 前提 | 誰定的 | 掛在上面的 |
|---|---|---|---|
| R1 | 逐件翻出、翻出才看得到；時間與順序是規則；Engine 只給每 tick 每玩家新增可見的上限；量 N 人同時翻找，超門檻就停下比較 | 使用者 `-inventory-u4-search-budget` | 4.3、4.7、6 |
| R2 | 「已翻出」只管看不看得到、不改位置；打斷時原地不動、沒有中間狀態 | 同上 (4) | 4.4、4.5 |
| R3 | S12：`Searching{holder}` 在玩家身上（Match 的）、每件對每個搜的人有「已翻出」、`search` 在共通規則、可見性只給最外層是自己與已翻給自己的 Peer、沒翻出的不能拿 | I4 統合 S12、第 6.1 節第 10 條（使用者核准 #413） | 4 全部 |
| R4 | 所有改物品位置的事經同一個漏斗（S11）；固定順序 | I4 統合 S11；I4-move | 4.5 |
| R5 | 地上物品的資訊只在交互範圍內顯示，和提示共用 `InteractionFocus`；開始搜的判定照這條 | 使用者 `v8-research-ingame-info-q1-q5` Q1 A | 4.1、4.8 |
| R6 | 屍體怎麼來是 I4-death；UI 畫面是 I4-ui | I4 統合第 3.2 節 | 3.2 |
| R7 | N2 的介面與單位（位元組）由 I4-net 定 | 使用者 `-i4-net-q1-q3`；#415 | 4.7 |
| R8 | 核心 PvP 的結果逐位元相同，digest 組成可以變 | 使用者 `-inventory-u3` | 7 |
| R9 | 防作弊在原型階段不考慮 | #404 P14 | 4.2（Client 看得到自己 `Revealed`） |

### 2.2 Engine 還是作者

全部是作者（遊戲層 `games/object_fps_pvp`）。用到的 Engine 機制都照現有介面：`PeerVisibility::Hide`／`ShowPrivate`（#415 N1）、`NetEntry::SpawnBytesPerTick`（#415 N2）、`ClientMessage`／`ServerMessage`。不碰 Engine、Kernel、net Module；要碰就停（第 9.2 節）。

---

## 3. 範圍

### 3.1 做

- 規則：`search` 種類（共通、兩端必填）、`sim::SearchRules` 與讀檔、`rules/search_rules.json`、`rulesDigest`（格式標籤加一）。
- 狀態：`Searching`、`Revealed` 兩個 component（權威寫、不回滾、私下送給自己的連線）與 codec。
- System `SearchItems`（Match 與 Local，FixedUpdate/Last，在 `MoveItems` 那個 stage 結尾的同步點之後；修訂 8）：開始、照順序與時間翻出、打斷、整理 `Revealed`。
- 漏斗 `MoveItems` 的擴充：「碰得到」、`NotRevealed`、放進正在搜的 holder、（Q1 C）正在搜時再按 E 撿起整個。
- 可見性：`ShowPlayers` 加「最外層 holder 不是玩家時只給 `Revealed` 有它的」；自己的 `Searching`、`Revealed` 私下送。
- N2：`match/match.json` 的 `replication.spawn_bytes_per_tick` → `WorldOptions` → `NetEntry::SpawnBytesPerTick`。
- Client：焦點是搜的對象時提示「[E] 調べる」（Q1 選 C 時正在搜它是「[E] 拾う」）；不做畫面。
- 量測程式與量測（第 6 節）；測試、相關突變；dev_log；物品統合 S12 的實作狀態一格；I4 統合的修訂（Q1 C 寫回 §0.1 的例子；Q2 定 A，S11 不改）。
- 屍體的案例：等 I4-death 合併後補，同一個 PR：「搜的對象」認 `Corpse`；屍體的交互——照 `Corpse` 在兩端放 `Interactable`、碰撞盒（死者角色資料的身體大小，躺在 `at`、朝 `yaw`）、不放自己的 `InteractionReach`（用規則的 `interaction.reach`；照地上物品的 `PoseGroundItems` 的做法，修訂 1）；`ShowPlayers` 把 I4-death 的「屍體上的件全部藏」換成本批的規則；測試加屍體一案。I4-death 還沒合併時本批先交，屍體一案列為後續（第 9.3 節）。

### 3.2 不碰

- 屍體怎麼來、`Corpse` 的形狀與複製、屍體的畫法（I4-death）。
- 背包畫面、拖放、進度條的畫法（I4-ui；本批只提供它讀的資料）。
- 世界裡的箱子（I7；箱子當 holder 時照本份的「搜的對象」加一行）。
- 已翻出的件在畫面上怎麼顯示（I4-ui）；「沒翻出的有幾件」不送（第 10.2 節第 6 條）。
- 搜的時間依物品或技能變化（數值分布重設計 `-stat-layout-redesign-after-inventory`）。
- Engine、Kernel、net Module；`ItemIn` 的登記。

---

## 4. 設計

### 4.1 搜的對象與開始

- **搜的對象**：不是玩家的 holder——(a) 地上（`OnGround`）的物品、定義有 `container`；(b) I4-death 的屍體（有 `Corpse` 的實體；I4-death 合併後加一行，交互所需的 component 由本批放，3.1）。沒有內容也是搜的對象（翻不出東西、立刻沒有下一件）。
- **開始**：`Interacted{actor, target}` 的 target 是搜的對象，而且 actor 沒有正在搜它 → `Searching{target, next}`，next＝這一 tick＋`seconds` 換成的 tick 數（`sim::TicksFor`）。正在搜別的 → 換成搜這個（原來的停下）。修訂 8：這一步由 `MoveItems` 做（寫 `Searching{target, 0}`，同一步的 `SearchItems` 照 `next == 0` 設成這一 tick＋`seconds`），判斷是共用的 `EStartsSearch`。焦點與距離就是 `FindInteraction` 的（研究 Q1 A：和提示共用同一個判定），不另寫一套。
- **E 在地上的容器上不再直接撿**：`MoveItems` 的 `PickUp` 碰到搜的對象時不撿（Q1 選 C：actor 正在搜它時才撿；選 A：一律不撿；選 B：照舊撿，搜改由長按 E 開始）。

### 4.2 狀態（S12 的欄位細節）

```cpp
// On the player: the holder it is searching and when the next item of it is revealed (0: none waits now).
struct Searching final { K::EntityId holder = 0; std::uint64_t next = 0; };
// On the player: the items revealed to it, each with the holder it was revealed under (that holder's tree's root:
// the item on the ground, the corpse). Sorted by (root, item).
struct Revealed final { std::vector<std::pair<K::EntityId, K::EntityId>> items; };
```

- **誰寫**：只有權威（Match、Local）的 `SearchItems` 與 `MoveItems` 寫；登記成權威的 component、`NoRollback`（同 `ItemIn`），`SearchItems` 照 `MoveItems` 標 `SkipDuringResimulation`。
- **誰收得到**：Match 用 `ShowPrivate<Searching>`、`ShowPrivate<Revealed>` 只給這個玩家自己的連線（同 `Magazine`、`Stack` 的做法）。I4-ui 讀這兩個就有「正在搜的 holder」「翻出了哪些」「下一件幾時」（進度的算法見下一條）。Local 的 World 本身就有。兩端讀同一個 component，I4-ui 不分 Match 或 Local。
- **進度（給 I4-ui 畫）**：
  - 一件的 tick 數 `per = sim::TicksFor(search.seconds, 一步的長度)`。這是共通規則，Client 有同一份。
  - `Searching.holder != 0` 而且 `next != 0` 時：進度＝clamp((t − (next − per)) ÷ per, 0, 1)。第一件也照這條算，因為開始時 next＝開始的 tick＋per。
  - `next == 0`：現在沒有要翻的（已經翻完）。
  - t 是「現在」：
    - Local：World 自己的 tick（`ClientView::tick`）。
    - Match：`ClientView::remoteTick − rttTicks / 2`，也就是 Client 這時最新能收到的 Match 狀態（`Replication.hpp:1359-1364` 的註解、`ClientWorld.hpp:340-343`）。這樣進度條滿的時候，翻出的件也差不多送到了。不用 Sim World 的 `tick`：預測的時間線比 Match 快。
  - `Searching` 不見了，就是搜停了（被打斷，或 holder 被撿起）。
- **`Revealed` 留著**：打斷、走開再回來不必重翻（第 10.2 節第 3 條）。（已被取代：冷庫 `docs/architecture/target/v2/pvp-corpse-open-declaration.zh-Hant.md` 第 1.5 節，只有全部翻完的不必重翻；自己丟的背包見 `pvp-own-drop-known-declaration.zh-Hant.md` 第 1 節）整理：每 tick `SearchItems` 拿掉「件現在不在那個 root 下」或「root 不再是搜的對象」的項——所以背包被撿起、件被拿走，記錄就消失；同一個背包再被丟到地上，大家要重翻。
- **一件記在哪個 root 下**：`(root, item)` 而不是只記 item：件被拿進別人的背包時，root 變了，舊記錄不再讓它可見（第 4.6 節）。

### 4.3 翻出（`search` 規則）

```text
rules/search_rules.json   { "version": 1, "seconds": 0.5, "order": "slots" }
```

- `seconds`：每翻出一件要幾秒（有限正數；必填，程式不留預設）。`order`：翻出的順序，現在只有 `"slots"`——holder 的格序，碰到容器先翻容器、再照它的格序翻它裡面（前序；同 I4-move 的 `PlacesInOrder` 的走法）。其他值是讀檔錯誤；之後要別的順序（例：隨機）時加值。
- 放在共通規則 `rules/rules.json`（I4 統合第 6.1 節第 10 條），兩端必填；整張表進 `rulesDigest`（格式標籤 `rules/11` → `rules/12`）。
- **每一步**（`SearchItems`，搜的人照 id 由小到大）：`next != 0` 且 `now >= next` → 照順序找第一件「還沒翻給自己」的件，加進 `Revealed`；後面還有沒翻的 → `next += 一件的 tick 數`，沒有了 → `next = 0`。`next == 0` 時有人放了新的件進去 → `next = now + 一件的 tick 數`（新放進去的照樣要翻）。一步最多翻一件。
- 翻出只改 `Revealed`，不改任何物品的 component（R2）。

### 4.4 打斷與停止

每一步 `SearchItems` 先檢查，下列任一成立就拿掉 `Searching`（物品不動、`Revealed` 留著）：

1. 搜的人不是活著（`PlayerCombat.life`）。
2. holder 不在了，或不再是搜的對象（被撿起：有了 `ItemIn`、沒了 `OnGround`）。同一步撿起又丟下不會發生（修訂 8：漏斗拒絕這一步才撿起的件的 `Drop`），所以 `SearchItems` 一定看得到「被撿起」。
3. 離開：眼睛（`ViewRay` 的起點）到 holder 的碰撞盒最近點，超過 holder 的交互距離（`InteractionReach`，沒有就用規則的 `interaction.reach`）——和開始時同一個距離。不看視線方向：開著畫面時不瞄準（I4-ui 放開游標）。
4. 開始搜別的（4.1）。

Q2 定 A（修訂 6）：除了這四條沒有別的停法——不加 `StopSearch`、不看焦點、關背包不停。

比過：死亡與離開是使用者定的打斷（`-inventory-u4-search-budget` (4)「死亡、離開」）；2 是 holder 自己沒了。開槍、受傷不打斷（沒有人定過，加了就是多一條規則）。

### 4.5 拿與放（漏斗的擴充，S11）

- **碰得到**（I4-move 第 9.2 節第 5 條交本批擴）：件在自己的樹裡；**或**件在 actor 正在搜的 holder 的樹裡、而且 `Revealed` 有 `(那個 root, 件)`。目標 holder：自己或自己樹裡的容器；**或**正在搜的 holder 本身、或它樹裡已翻給自己的容器。
- **請求的形狀不變**（回 I4-ui 第 9.3 節 (1)）：從正在搜的 holder 拿東西，用的就是 I4-move 的 op，不加新的 op。
  - 拖到自己的格：`ItemRequest{Move, item＝翻出的件, holder＝自己或自己樹裡的容器, slot}`。按住 Shift 拖：`Split{item, holder, slot, count}`。拖到格外：`Drop{item}`。
  - 從自己拖到正在搜的 holder：`Move{item, holder＝正在搜的 holder，或它樹裡已翻給自己的容器, slot}`。
  - 拒絕：還沒翻出的回 `NotRevealed`。不在正在搜的 holder 下，或搜已經停了，回 `OutOfReach`。搜停了以後 `Revealed` 還在、件也還看得到，但拿不到；所以 I4-ui 的右欄跟著 `Searching.holder` 開關（4.8）。
- **拒絕原因加一種 `NotRevealed`**（件在正在搜的 holder 下、還沒翻給自己），排在 `OutOfReach` 之後、`NoSuchSlot` 之前；不在正在搜的 holder 下的照舊 `OutOfReach`。enum 的值 11（加在最後，codec 的「0＝成功」不動，I4-move 修訂 5）。
- **放進正在搜的 holder**：照 I4-move 的搬、拆疊（格的種類、環、層數照舊檢查）；放進去的件同一步加進放的人的 `Revealed`（自己放的自己知道），別人照樣要翻。目標格裡原本有件、還沒翻給自己 → `NotRevealed`（修訂 8；排在 `BadCount` 之後、`SlotTaken` 之前）。
- **丟下**：已翻出的件可以直接丟到腳前（同 I4-move 的 `Drop`）。這一步才從地上撿起的件不能在同一步丟下 → `OutOfReach`（修訂 8）。
- **（Q1 選 C）再按 E**：actor 正在搜這個地上的容器時，它的 `Interacted` 照 I2 的撿起處理（整個連內容、`PlanPickup`）；撿起後 holder 不再是搜的對象，下一步 `SearchItems` 照 4.4 第 2 條停下。屍體不能撿：再按 E 什麼都不做。
- 讀 `Searching`、`Revealed` 放進 `MovePlayers` 這個 Query（不加參數：`MoveItems` 已有 15 個，上限 16）。「這一步已經動過的」照 I4-move 的帳本：同一步先拿走的件，後面的人看到 `OutOfReach` 或 `Gone`。
- 同一步兩人搶同一件（兩人都翻出了）：照 I4-move 的固定順序（id 小的拿到），防複製第 4 條不另寫。

### 4.6 可見性（S12 的另一半）

`ShowPlayers` 對每個 Peer：

- 件的 holder 是物品或屍體（「在容器或屍體裡」；現在只認物品，`PvpWorld.cpp:1484`，改成「holder 不是玩家」），沿 `ItemIn` 往上找最外層 holder（root）：
  - root 是玩家：不是這個 Peer 的玩家就 `Hide`（I4-move 已做，不改）。
  - root 不是玩家（地上的容器、屍體）：這個 Peer 的玩家的 `Revealed` 沒有 `(root, 件)` 就 `Hide`。
- N1 逐層算：沒翻出的容器下面的件跟著藏，即使下面的件記錄還在（例：別人搬動造成的）。
- 自己的 `Searching`、`Revealed`：`ShowPrivate` 給自己的連線。
- 屍體上的件（holder 是屍體、不是物品）：照 root 不是玩家這一條藏起來。I4-death 的 `ShowPlayers` 先對所有 Peer 藏屍體上的件（修訂 1），所以哪一批先合都沒有空窗；本批後合時把那一段換成這條，先合時 I4-death 照這條只接上屍體。
- 開打前（`everything = false`）照舊；開打前不能交互，沒有翻找。

比過：Unity 的 relevancy 是每個連線一個集合，「設成不相關」的不送（`com.unity.netcode/Runtime/Snapshot/GhostRelevancy.cs:13-30` `SetIsIrrelevant`）；replicon 每個 client 只記「有藏東西的實體」（`bevy_replicon/src/server/visibility/client_visibility.rs:15-28`）；lightyear 有「看到過一次就一直在」的位元（`lightyear/crates/replication/replication/src/visibility/immediate.rs:71-75` `after_first_visibility`）——「已翻出留著」是同一個概念，只是由遊戲記、遊戲決定何時忘（root 變了）。GYO 用 N1 的 `Hide`（「預設看得到、藏起來的列出來」，同 replicon 的形）。

### 4.7 N2 的上限

- `match/match.json` 升到第 2 版，加必填的 `"replication": { "spawn_bytes_per_tick": 2048 }`（正整數；0 不收：不設上限就不寫這個鍵是錯的，要不限得改 net 的預設，作者自己的檔不該藏一個「關掉」）。讀進 `MatchConfig` → `WorldOptions::spawnBytesPerTick` → Match World 的 `NetEntry::SpawnBytesPerTick`。Client 的 `client.json` 不變。
- 為什麼放 `match.json`：只有 Match 用、兩端不必一致（`Config.hpp:1-5` 的分法）；不是玩法規則，不進 `rulesDigest`。
- 出貨值 2048 B（64 Hz 約 1 Mbps）的根據：網路卡 Q7 的兩個候選是約 2.5 Mbps 與約 450 kbps（HANDOFF `-net-bandwidth-q7-deferred`，未定）；G-12 最壞情境每 Client 每 tick 約 9.7 KB。翻出的件一件約幾十 bytes，一步最多翻一件，翻找本身遠低於這個值；上限要攤平的是「很多實體同時變成看得到」（進場、一千個地上的件、很多人同時翻完）。量測（第 6 節）確認進場要幾 tick 才送完；若讓核心 PvP 的腳本改變，照第 7 節停。

### 4.8 Client

- **提示**（`GroundView.cpp` 的 `PromptPickups`；照卡 1 #473 第 3.8 節的對照表）：
  - 焦點是搜的對象，自己沒在搜它 → 「[E] 調べる 名字」（`prompt.search`）。
  - 焦點是地上的容器，自己的 `Searching.holder` 就是它 → 照現在的「[E] 拾う 名字」／「持ちきれない 名字」（Q1 C：再按 E 整個撿起）。
  - 焦點是屍體，自己正在搜它 → 「調べている」（`prompt.searching`，不寫鍵：屍體再按 E 不做事，寫鍵會誤導；修訂 5）。屍體的名字那一行由 I4-death 定。
  - 誰加 line：卡 1 先合，本批把 `prompt.search`、`prompt.searching` 加進 `ui/lines.json` 與 `present/UiLines`；本批先合，先寫死字串，卡 1 後合時改成 line（卡 1 第 3.7、3.8 節）。Client 看不到容器的內容，「放不放得下」照它自己的子樹高度算（同 I4-move）。
- 給 I4-ui 讀的：自己玩家的 `Searching`、`Revealed`（4.2）；翻出的件本身照一般的複製出現在 Client 上（`ItemIn` 指到 holder）。
- **右欄什麼時候有**（給 I4-ui）：自己的 `Searching.holder != 0` 時，畫那個 holder。翻出的件和自己放進去的件，照一般的複製出現在 Client 上；沒翻出的件 Client 上根本沒有。`Searching` 不見就收起右欄。`Revealed` 留著只是讓人回來時不必重翻，不代表還拿得到。
- **關背包時不送任何東西**（Q2 定案 A）。按 E 開始搜時也不能自動打開背包：背包開著時 E 不讀（I4-ui 第 4.1 節），自動打開會讓 Q1 C 的「再按 E 撿起」按不到。I4-ui 若要自動打開，撿起整個就得改成在畫面上做（另議）。要不要加「Tab で中身を見る」這類提示，由 I4-ui 和卡 1 決定。
- 卡 1（提示 line ID＋樣板）會改同一段提示；後合的一方 merge gyo2 照它的樣板寫（第 9.3 節）。
- **拒絕文字**：`NotRevealed` 的文字 `refusal.item.not_revealed`（例：「まだ見つけていません」）由本批加，照卡 1 的規則（加列舉值的那一批加它的文字；修訂 3）。卡 1 還沒合併時，本批先照現在的寫法加，後合的一方照對方的寫法改。

---

## 5. 別家對照（路徑相對 `~/Code/GitHome`；Bevy `6a911653f`、bevy_replicon `d80c849`、lightyear `736e1695`、flecs `09790b5f7`、Unity Netcode 鏡像）

| 問題 | Bevy／replicon（主） | Unity Netcode | lightyear、flecs | 塔科夫類 | GYO 怎麼取 |
|---|---|---|---|---|---|
| 每個 client 看得到的不同 | replicon：client 上的 `ClientVisibility` 只記有藏東西的實體（`client_visibility.rs:15-28`）；`set(entity, bit, visible)`（`:153`） | 每連線一個 relevancy 集合＋模式（`GhostRelevancy.cs:13-30`） | lightyear：rooms、`after_first_visibility`（`immediate.rs:71-75`） | 開別人的容器逐件出現（**憑記憶，未確認**） | N1 的 `Hide`；翻出記在玩家的 `Revealed`（4.6） |
| 新看到的實體的流量 | replicon：沒有新實體的上限（I4 統合第 9 節：沒讀到三家有） | 重要度與快照大小上限，不分新舊 | lightyear 的累積優先度（值） | — | N2（#415），本批設值（4.7） |
| 翻找、屍體 | 沒有範例 | 沒有範例 | flecs 的背包範例沒有翻找（`examples/cpp/game_mechanics/inventory_system/src/main.cpp`） | 搜索中逐件、死後屍體可搜、地上的背包可搜可拿（**憑記憶，未確認**） | 只取概念；時間與順序是規則（R1） |
| 拿還沒看到的東西 | — | — | — | 不能（**憑記憶**） | `NotRevealed`（4.5） |

**Q2「什麼時候停」的對照**（side chat 2026-12-10 查、轉來；本卡沒有重讀出處）：
- Minecraft：容器畫面的 `stillValid` 每 tick 檢查方塊實體還在不在、玩家在不在交互距離內，不符合就關掉（Fabric docs 的 container-menus）。距離是玩家屬性 `block_interaction_range`（NeoForge docs；MC-268945、MC-267380）。不看視線。熔爐的進度存在世界狀態裡，關掉畫面照樣燒（一般認識，**未逐字查證**）。和 A 同一個結構：停不停只看世界裡發生的事。
- 塔科夫：Wikipedia 只寫「搜的時候角色不能移動」；「關上就停」仍**未確認**。

偏離：Bevy 生態沒有翻找可抄；可見性照 replicon 的形（N1，已核准）。膠水量＝兩個 component、一個 System、`ShowPlayers` 一段、漏斗的「碰得到」一個函式。

---

## 6. 量測（P5 (3)、U1 的附帶建議）

### 6.1 量測程式

`tests/object_fps_pvp/SearchBudget.cpp` → 執行檔 `object_fps_pvp_search_budget`，手動跑、不是 ctest（同 `gyo_net_budget`，`NetBudget.cpp:1-3`：CPU 門檻不在 CI 跑）。一個 Match＋N 個 Client，記憶體連線不丟包，一幀一 tick，牆鐘照 64 Hz 前進；用 `WorldTestSupport.hpp` 的 `Session`。trace 量 Match 上每個 System 的時間（照 `NetBudget.cpp` 的做法），`ServerHost::BytesSentTo` 量每 Peer 每 tick 的下行。暖機後印平均、p50、p99、最大值。

### 6.2 情境

| # | 情境 | 量什麼 |
|---|---|---|
| S-a | 基準：N＝8 個玩家站著，不翻找；地上 8 個背包、每個 40 件（背包研究的 40 件） | 對照用 |
| S-b | N＝1、2、4、8 人**同時**搜**同一個**背包（`seconds` 改成 1 tick，讓翻出最密） | `SearchItems`＋`MoveItems`＋`ShowPlayers` 每 tick 的時間；`ReplicateOut` 的時間；每 Peer 每 tick 的下行與其中新實體的位元組 |
| S-c | N＝8 人同時各搜**不同**的背包（同上的 `seconds`） | 同上 |
| S-d | 一千個物品實體：地上 1000 件（散件與背包混合），8 個玩家；進場那段與穩定之後分開算 | 每 tick 時間（同上）；每 Peer 下行；進場時新實體送完要幾 tick（N2 有設與沒設各一次） |
| S-e | S-b、S-d 各在 N2＝0（不限）時再跑一次 | N2 有沒有把尖峰攤平 |

### 6.3 門檻（超過任一條就停，比較做法再交）

| # | 門檻 | 根據 |
|---|---|---|
| T1 | S-b～S-d：`SearchItems`、`MoveItems`、`ShowPlayers` 三個加起來每 tick p99 ≤ 1.56 ms（64 Hz 一步 15.6 ms 的 10%） | 自定；net Module 的上限是一步的 25%（G-12 ≤ 3.9 ms），遊戲的一個功能用它的四成 |
| T2 | 同上情境：`ReplicateOut` 平均 ≤ 3.9 ms | G-12（HANDOFF `-net-bandwidth-q7-deferred`） |
| T3 | N2 有設時：每 Peer 每 tick 新實體的位元組 ≤ 2048＋最大的一個實體（單一實體超過上限時照 #415 單獨送） | N2 的契約（#415） |
| T4 | S-b、S-c：每 Peer 每 tick 下行的 p99 ≤ S-a 的 p99＋2048 B | 翻找的流量要被 N2 管住 |
| T5 | S-d：進場時新實體送完的 tick 數 ≤ ⌈進場新實體總位元組 ÷ 2048⌉＋2 | N2 照預期攤平、沒有卡住 |

T1、T2 是時間，量在這台 Mac（Intel，與 G-12 不同機器時兩者都印改前的對照）；T3～T5 是位元組，和機器無關。超過時比較的方向（現在不做，只列）：`ShowPlayers` 改成只在有變化時重算、`Revealed` 改成 Match 的資源以 root 分組、N2 改值。

### 6.4 對機器的影響

只有 CPU、單執行緒、記憶體連線；不開視窗、不用 GPU。估計每個情境 2000 幀，全部約 10 分鐘以內、記憶體數百 MB 以內。不需要 Linux 主機。結果存主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-search/`。

---

## 7. 判定與比對值

- 修訂 8：實際的位置與超出本節的兩處見開頭修訂 8 第 (4) 點與 dev_log `2026_12_10_gyo2_inventory_i4_search` 的「改判定的檢證」。
- **既有測試的判定**：Q1 選 A 或 C 時，`PickupTests.cpp` 裡「E 撿起地上的背包（空的、帶內容的）」要改成先 E 開始搜、再撿（C：再按一次 E；A：送 `Move` 請求）。這是改判定：①守的性質：地上的容器整個連內容到撿的人的樹、內容的 `ItemIn` 不動、放法照 `PlanPickup`；②緩的面：第一次 E 不再撿（改成開始搜）；③緊的面：新增「第一次 E 只開始搜、背包還在地上」；④緩的部分由新的 `SearchTests` 的「第一次 E 開始搜」與原案（第二次 E 之後的判定逐字不變）守；⑤證據：實作時附 diff 與本機結果。照「改判定的檢證」交使用者確認。Q1 選 B 時不改。其他既有判定不改（不搜的時候行為不變）。
- **核心 PvP**（`object_fps_pvp_core_script`）：沒有人翻找、地上沒有容器；`res` 行與 coverage 行改前改後逐行相同。`rulesDigest` 因 `search` 而變、net 的協議 hash 因新的兩個複製 component 而變（預期）。N2＝2048 若改變了腳本的行 → 停（第 9.2 節）。照「一台機器上比改前改後」，用這台 Mac。

---

## 8. 測試、突變

### 8.1 新測試（本機＋L1 三平台；標籤照檔案原本的）

| 檔 | 測什麼 |
|---|---|
| `tests/object_fps_pvp/world/SearchTests.cpp`（新） | E 開始搜（地上的背包、空的背包）；照 `seconds` 逐件翻出、照格序與前序（容器裡的容器）；一步最多一件；翻出不改任何物品的 component；打斷：死亡、holder 被別人撿起、離開距離、開始搜別的；打斷後物品原地、`Revealed` 留著，回來接著翻；別人放進去的新件接著翻；`Revealed` 在背包被撿起後消失、再丟下要重翻；兩人搜同一個各自從頭翻；拿：翻出的可以搬、拆、丟，沒翻出的 `NotRevealed`，不在搜的 `OutOfReach`；放進正在搜的背包，放的人看得到、別人看不到；同一步兩人拿同一件（id 小的拿到）；（Q1 C）正在搜時再按 E 整個撿起、沒在搜時第一次 E 只開始搜；Local World 走同一條路 |
| `SearchTests.cpp`（可見性段） | Match＋兩個 Client：A 搜、翻出的件 A 的 Client 收得到、B 收不到；沒翻出的 A 也收不到；A 的 `Searching`、`Revealed` 只到 A 的 Client；A 拿走後在 A 的樹裡照 I4-move 的可見性 |
| `SearchTests.cpp`（N2 段） | Match 的 `SpawnBytesPerTick` 照 `match.json` 的值；地上很多件時進場分幾 tick 送完（接線，不重測 net 的機制：`tests-protect-mechanism-by-layer`） |
| `tests/object_fps_pvp/InventoryRulesTests.cpp`、`world/RuleLayerTests.cpp` | `search_rules.json`：缺 `seconds`、非正數、`order` 不認得、多的鍵、版本不對都是讀檔錯誤；兩端必填；進 `rulesDigest` |
| `tests/object_fps_pvp/ConfigTests.cpp` | `match.json` 第 2 版：缺 `replication`、`spawn_bytes_per_tick` 非正整數、第 1 版都是讀檔錯誤 |
| `tests/object_fps_pvp/world/HandInTests.cpp`（codec 段） | `NotRevealed` 的來回；`Searching`、`Revealed` 的 codec 來回 |
| `tests/object_fps_pvp/client/ClientTests.cpp` | 焦點是地上的背包時提示「[E] 調べる」；（Q1 C）正在搜它時提示「[E] 拾う」；（屍體一案，I4-death 合併後）正在搜屍體時提示「調べている」、沒有鍵 |
| `PickupTests.cpp` | Q1 選 A／C 時照第 7 節改；守恆（`[pu-conservation]`）的隨機操作加搜、搜中拿 |

### 8.2 突變（D184：只跑相關的）

新突變（ids `pvp-i4s-`，加在 `games/object_fps_pvp/docs/mutations.json`），每個寫明殺它的測試與預期訊息：

| id | 改什麼 | 該被誰抓 |
|---|---|---|
| `pvp-i4s-reveal-all` | 開始時整棵一次翻完 | 逐件、一步一件 |
| `pvp-i4s-order` | 順序倒過來 | 格序與前序 |
| `pvp-i4s-no-death-stop` | 死了不打斷 | 打斷：死亡 |
| `pvp-i4s-no-reach-stop` | 離開不打斷 | 打斷：離開 |
| `pvp-i4s-no-gone-stop` | holder 被撿起不打斷 | 打斷：holder |
| `pvp-i4s-forget` | 打斷時清掉 `Revealed` | 回來接著翻 |
| `pvp-i4s-keep-root` | 整理時不看 root（被撿起後記錄留著） | 再丟下要重翻；可見性（拿進別人背包後不洩漏） |
| `pvp-i4s-take-unrevealed` | 不查 `Revealed` | `NotRevealed` |
| `pvp-i4s-reach-any-search` | 「碰得到」不看是不是正在搜的 holder | `OutOfReach` |
| `pvp-i4s-show-all` | root 不是玩家時不藏 | 可見性：B 收不到 |
| `pvp-i4s-reveal-shared` | 看任一玩家的 `Revealed` | 可見性：B 收不到、兩人各自從頭翻 |
| `pvp-i4s-public-state` | `Searching`、`Revealed` 不私下送 | 只到 A 的 Client |
| `pvp-i4s-no-spawn-budget` | 不設 `SpawnBytesPerTick` | N2 段 |
| `pvp-i4s-put-unrevealed` | 放進去的件不加進放的人的 `Revealed` | 放進去自己看得到 |
| （Q1 C）`pvp-i4s-e-picks` | 沒在搜時第一次 E 就撿 | 第一次 E 只開始搜 |

另外跑 `find` 落在改動範圍、或殺它的測試被改到的既有突變（`GroundItems.cpp` 的 `pvp-i4m-*`、`ShowPlayers` 的、`Rules.cpp`、`Config.cpp` 的；實作時照 `run_mutations.py` 列出）。完整重跑在合併前背景跑一次（D184），可交 Linux（只經 `docker --context gyo-linux`，不 bind mount，跑完清容器）。

---

## 9. 批次（一條線、一個 PR：本 draft PR 接著放實作）

| 步 | 內容 | 模型／檔位 | 估時 |
|---|---|---|---|
| 1 | `search` 規則與讀檔、digest；`Searching`、`Revealed` 與 codec、登記；`match.json` 第 2 版與 N2 接線 | Opus／high | 0.5 天 |
| 2 | `SearchItems`（開始、翻出、打斷、整理）；漏斗的擴充（碰得到、`NotRevealed`、放進、Q1 C）；SearchTests 的世界段 | Opus／high | 1 天 |
| 3 | 可見性、私下送；Client 提示；SearchTests 的可見性段與 N2 段；守恆擴充；（Q1 A／C）`PickupTests` 的改判定 | Opus／high | 0.75 天 |
| 4 | 量測程式與量測（第 6 節）；超過門檻 → 停 | Opus／high | 0.75 天 |
| 5 | 突變、核心 PvP 改前改後、設計審查（Opus／high）、純淨 Code Review（Fable／high）、dev_log、物品統合 S12 的狀態、I4 統合的修訂；L1 三平台（自己 dispatch、`gh run watch <id> --exit-status --interval 60`、只開一個）；合併前完整突變重跑 | 同左 | 0.75 天 |
| | 合計 | | 3.75 天（3.5～4） |
| （後） | I4-death 合併後：搜的對象認 `Corpse`、屍體的交互（`Interactable`、碰撞盒）、可見性換成本批的規則、屍體一案的測試 | Opus／high | 0.5 天 |

### 9.1 每批的設計審查

第 3 步後與第 5 步各一次 Opus／high 的設計審查（只給程式與本份，看有沒有加守衛、加特例、繞過機制）；第 5 步的純淨 Code Review 只給 git 範圍（`agents/navigator.md`，機制級用 Fable）。

### 9.2 停止條件

1. 要改 S4′、S8′、S11、S12、S13 或 N1、N2 的形狀超出第 10.1 節核准的範圍 → 停，回 I4 統合改，交使用者核准。
2. 既有測試要改判定才過（第 7 節以外的）→ 停，照「改判定的檢證」寫明再交。
3. 量測超過第 6.3 節任一門檻 → 停，比較做法再交（P5 (3)）。
4. 核心 PvP 的 `res` 行或 coverage 行改前改後不同（含 N2＝2048 造成的）→ 停，查原因。
5. 要動 Engine、Kernel、net Module → 停，交使用者。
6. 任一步超過自己估時的 1.5 倍，或合計超過 5.6 天（3.75 × 1.5），或單一問題查超過 2 小時 → 停，回報（`time-box-and-decision-gate`）。
7. 需要 Linux 主機的步驟 → 只經 `docker --context gyo-linux`。

### 9.3 和其他卡碰不碰到同一批檔

| 卡 | 碰到的 | 怎麼辦 |
|---|---|---|
| I4-death（`local_78be620d`，draft #476） | `PvpWorld.cpp`（權威登記與 net 的尾端加 `Corpse`、`ShowPlayers`、`Depart`／`DepartVacant`／`SettleRounds`）、`Rules.cpp`（只改 digest 的格式標籤 `rules/11`：`death` 升第 2 版、不加種類；我加 `search` 種類也改它）、`WorldTestSupport.hpp` 的 `RulesFolder`／`kShippedStageFiles`；`MoveItems` 看它的 Q2（推薦 C：死亡用獨立的 `LeaveCorpses`、不動 `MoveItems`；選 A 時死亡進 `MoveItems` 開頭、佔第 16 個參數——本批的 `Searching`、`Revealed` 放進 `MovePlayers` 這個 Query，不需要新參數，兩種都不衝突） | 動工前互傳行號；後合的一方 merge gyo2（不 rebase）；digest 標籤後合的一方再加一。已對齊（修訂 1）：屍體的交互由本批加；屍體上的件 I4-death 先全部藏、本批換成「只給已翻出的人」。修訂 7 確定（#476 修訂 4）：I4-death 的 Q2 定 D。<br>・新開 set `ItemMoveSet`：label 放在 `GroundItems.hpp`，在 Fixed schedule 宣告，排在 `JudgeShots` 之後；成員 `LeaveCorpses` → `MoveItems`，`MoveItems` 照舊排在 `JudgeInteractions` 之後。<br>・`MoveItems` 的簽名不動，只在登記時多加 `mount.sets`。<br>・新 S11：Match 上改物品位置的 System 都要進這個 set。本批的拿、放、Q1 C 的整個撿起都在 `MoveItems` 裡，所以已經在 set 裡。`SearchItems` 只寫 `Searching`、`Revealed`，不改物品位置，所以不入 set，照舊排在 `MoveItems` 之後。<br>・I4-death 也改 `GroundItems.cpp` 的 `RegisterGroundItems`（約 :508-521）和 `GroundItems.hpp`。本批會在同一處加 `SearchItems` 的登記，動工前互傳行號。<br>・屍體在死亡那一步 PostUpdate 結尾的同步點才出現，所以翻找從下一步起才能開始（屍體一案的測試照這個寫）。 |
| I4-ui | 不碰同一批檔 | 它讀 `Searching`（右欄開關與進度，4.2、4.8）、`ItemRefusal::NotRevealed`；拿與放用 I4-move 原有的請求（4.5）；Q2 定 A：關背包不送東西；開始搜時不自動開背包（4.8，修訂 2） |
| 卡 1（提示 line ID＋樣板） | `GroundView.cpp` 的 `PromptPickups`；拒絕文字表（本批加 `refusal.item.not_revealed`） | 後合的一方 merge gyo2，照對方的寫法改 |
| 卡 2（`gyo.ui` 的兩個機制） | 不碰 | — |

---

## 10. 決策點

### 10.1 要使用者決定的

| # | 問題 | 選項 | 推薦與理由 |
|---|---|---|---|
| **Q1**（**定案 C**，2026-12-10，修訂 4） | 看著地上的背包按 E，是**搜**還是**撿**？I4 統合已核准的兩處說法不一致：§0.1 的例子「A 撿到一個背包…按 E，背包掛到他的背包欄」（I4-move 照這條做了），第 3.2 節 I4-search 一列「E 對地上的容器或屍體開始搜」。例：B 已經背著背包，看到地上另一個背包——現在按 E 會「放不下」（背包只能進背包格），B 沒有辦法拿裡面的東西 | **(A)** E＝開始搜；整個背包只能在搜的時候送 `Move` 請求拿（I4-ui 的拖放）。I4-ui 合併前，遊戲裡撿不起背包<br>**(B)** E＝撿起照舊；搜改成長按 E——`PlayerInput` 加一個 `HoldKey`，輸入的 codec 與 net 的協議變<br>**(C)** E＝開始搜；**正在搜這個背包時再按一次 E＝整個撿起**（照 I2 的放法）。屍體再按 E 不做事 | **推薦 (C)**。機制：E 一直是「對看著的東西做它的交互」，做什麼看狀態（沒在搜→搜、正在搜→撿），狀態由 Match 決定、Client 從自己的 `Searching` 知道，提示寫得出下一按是什麼（4.8）；不動 `PlayerInput` 的 codec（I4-ui 的交代）；沒有畫面也能撿背包（兩下 E）。塔科夫地上的背包可以搜也可以拿（**憑記憶，未確認**）。(A) 讓「撿背包」依賴 I4-ui，而且 I4-ui 合併前遊戲裡少一個功能。(B) 多一個輸入位元與協議變更，只為了區分兩種交互；屍體又是按一下搜，兩種 holder 操作不同。取捨：(A)、(C) 都改 `PickupTests` 兩案的判定（第 7 節的五點），也改 I4 統合 §0.1 的例子（「按兩次 E」）。成本：(C) 比 (A) 多約 1 小時 |
| **Q2**（**定案 A**，2026-12-10，修訂 6） | 除了打斷（死亡、離開 2 公尺、holder 沒了、開始搜別的），翻找還在什麼時候停？例：A 按 E 開始搜地上的背包，然後轉頭警戒，或打開背包畫面看一下又關上——要不要繼續翻？前提（修訂 2，I4-ui #474 第 4.1 節）：E 只在背包關著時按得到（背包開著時不讀互動），背包開著時也不讀視角 | **(A)** 不另加：只有打斷會停。人還在 2 公尺內時，轉頭、開關背包都照樣翻<br>**(B)** S11 加一種 op `StopSearch`（改 I4 統合 S11），I4-ui 關背包時送<br>**(C)** 焦點離開就停：每步用開始時同一個 `FindInteraction`（視線＋距離），焦點不再是這個 holder 就停；不加請求 | **推薦 (A)**（修訂 2 由 B 改過來）。機制：「停」只由世界裡發生的事決定，畫面開關是 Client 的呈現，不進規則。使用者定的打斷是「死亡、離開」兩種（`-inventory-u4-search-budget` (4)）。(B) 對不上 I4-ui 的時機：E 在背包關著時按，玩家不開背包就在翻時，`StopSearch` 永遠不會送，原本想要的「轉頭警戒就不翻」做不到。要做到，就得在開始搜時自動打開背包；但背包開著時 E 不讀，Q1 C 的「再按 E 撿起」就按不到。(C) 做得到「轉頭就停」，也不需要請求；代價是容易斷：別的玩家從中間走過、有件掉在背包上、背包開著時走路或蹲下讓視線偏掉，都會停；而且這是使用者沒定過的打斷。緊張感在 (A) 也有一部分：翻的時候要待在 2 公尺內（地上物品的交互距離，`ground_item_rules.json` 的 `reach` 2.0）。塔科夫關上就停（**憑記憶，未確認**）。取捨：(A) 不改形狀，I4-ui 不送東西。(B) 改 S11 的 op 種類，codec 多一個值，約多 1 小時。(C) `SearchItems` 每步替每個搜的人多打一條射線（量測 S-b 一起量），約多 1 小時 |

**決定紀錄**

- Q1＝C（2026-12-10，side chat，主會話轉，HANDOFF `v8-arch-gyo2-1210-475-i4-search-q1-c`）：原話「照建議，選 C，操作上實際和B差不多，但是成本卻低了好多。」附帶：`PickupTests` 兩案照五點改判定；I4 統合 §0.1 的例子改成「按兩次 E」（改前先給使用者看）。
- Q2＝A（2026-12-10，side chat 轉）：原話「選 A，把 Minecraft 對照和 D 一起轉過去」。Minecraft 與塔科夫的對照記在第 5 節。
- 選項 D「移動就停」（side chat 新提，沒評估過）：不在本次範圍。之後要硬核風格時，可以在 `search` 表加這一條：S11、S12 的形狀不改；要改的是 `search` 表（加一個鍵、表升版）與 `SearchItems` 的一條檢查。

### 10.2 本卡自己判的（隨本份核准）

1. **狀態放在搜的人身上**（`Searching`、`Revealed`），不放在物品上：一個玩家要知道自己翻出了什麼（I4-ui 讀），放物品上要每件記一串玩家；可見性每個 Peer 讀自己玩家的一個 component。
2. **兩個 component 私下送給自己的連線**：S12 寫「Match 的」，決定仍只在 Match；送給自己是讓 I4-ui 不分 Match 與 Local 讀同一份（Local 的 World 本來就有）。Client 因此知道自己翻出了哪些（本來就收得到那些件），沒有多洩漏。
3. **`Revealed` 打斷後留著，root 變了才忘**：走開再回來不必重翻（lightyear 的 `after_first_visibility` 同一概念）；被撿起或件被拿走時記錄消失，避免「拿進別人背包後還看得到」。
4. **翻出的順序現在只有 `"slots"`**：使用者定順序是規則（R1），所以有這個欄；只有一種值是因為現在沒有第二種的需求，加值不改形狀。
5. **一步最多翻一件**、第一件也要等 `seconds`：時間就是規則的值；`seconds` 小於一 tick 時每 tick 一件（量測 S-b 用這個當最密的情況）。
6. **不送「還沒翻出的有幾件」**：S12 只說翻出才看得到；送件數就多一種情報，I4-ui 要顯示「還有東西」時用 `Searching.next != 0`（有下一件）。
7. **開槍、受傷不打斷**：使用者定的打斷是「死亡、離開」；加別的條件是新規則，之後要時加在 `search` 表。
8. **「離開」用距離**：使用者定的打斷是「離開」；距離和開始時用同一個值（holder 的交互距離）。用視線（焦點）判斷是 Q2 的 (C)，使用者選了 A、不採用。修訂 2 改正：原本的理由「用視線會一開畫面就斷」不對——I4-ui 的背包開著時不讀視角，視線會停在原處。
9. **可以放進正在搜的 holder**：「碰得到」本來就要為翻找擴一次（I4-move 9.2 第 5 條），目標 holder 一起擴；屍體與地上的背包能放東西是塔科夫類的常態（**憑記憶**）。放進去的件只有放的人看得到。
10. **N2 的值放 `match/match.json`、出貨 2048、不收 0**：只有 Match 用的設定放這裡（`Config.hpp` 的分法）；不進 `rulesDigest`。
11. **門檻 T1 的 1.56 ms 是自定**（一步的 10%）：沒有既有的遊戲 System 預算；超過就停下比較，不自己調門檻。
12. **屍體的案例同一個 PR 補**（I4-death 合併後），屍體的交互（`Interactable`、碰撞盒）也在本批（修訂 1）：只有翻找要用屍體的交互，放在用它的那一批，I4-death 只管屍體的生成；I4-death 還沒合併時本批先交，屍體一案記在 HANDOFF 的後續。

### 10.3 要轉給其他卡的（主會話轉、或直接 SendMessage）

- **I4-death**：已對齊（修訂 1）；動工前互相告知行號。
- **I4-ui**（修訂 2 已直接回）：
  - 讀 `Searching{holder, next}`：右欄的開關看 4.8，進度的算法看 4.2。另外讀 `ItemRefusal::NotRevealed`。
  - 拿與放用 I4-move 原有的 `Move`／`Split`／`Drop`（4.5）。
  - Q2 定 A：關背包不送東西。
  - 按 E 開始搜時自動打開背包，會讓 Q1 C 按不到（4.8）。
  - （Q1 C）提示有兩段：調べる、拾う。
- **卡 1**：`PromptPickups` 多一種提示（調べる），樣板化時一起收；`refusal.item.not_revealed` 由本批照卡 1 的規則加（修訂 3）。

---

## 11. 沒查到、未確認的

- 塔科夫的翻找（每件時間、順序、關畫面停不停、地上的背包可不可以搜、屍體可不可以放東西）：憑記憶，**未確認**；side chat 查到 Wikipedia 只寫「搜的時候角色不能移動」（2026-12-10）（wiki 擋自動讀取，背包研究第 11 節）。本份只取概念。
- `seconds` 0.5：沒有依據，40 件約 20 秒；使用者試過再改資料。
- N2 2048 B：見 4.7；Q7（頻寬預算）還沒定，定了之後照它改資料。
- T1 的 1.56 ms：自定（10.2 第 11 條）。
- 這台 Mac 與 G-12 量的機器是否同一台：量測時照實記錄。
