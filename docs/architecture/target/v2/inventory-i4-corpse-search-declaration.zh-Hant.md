# 翻找認屍體：事前宣告（`v8-arch-gyo2-inventory-i4-corpse-search`）

任務卡 2026-12-12（使用者「4張卡開了」，HANDOFF `v8-arch-gyo2-1212-open-four-followup-cards`；提案卡 task_362cb6a0）。範圍是批次表〈後續小事〉「I4-death 交出去的三件」的 (1)（`rebuild-batch-plan.zh-Hant.md` 第 168 行）。翻找的規則照 [I4-search 宣告](inventory-i4-search-declaration.zh-Hant.md)（以下稱「I4-search」）；屍體的形狀照 [I4-death 宣告](inventory-i4-death-declaration.zh-Hant.md)（以下稱「I4-death」）；提示的 line 照 焦點卡宣告（冷庫 `docs/architecture/target/v2/focus-card-declaration.zh-Hant.md`） 第 3.8 節。

本份寫範圍、做法、驗法、和其他卡的重疊。核准前不實作；實作要等 #483、#503（player bundle）依序合併、主會話通知之後才開始（使用者定的順序 #483 → #503 → 本卡，HANDOFF `v8-arch-gyo2-1212-503-q2-a`）。作者 Opus 5.5／high。

修訂 0（2026-12-12）：初稿。讀的現況：gyo2 `ce40457c0`（含 #475 I4-search、#476 I4-death、#473 焦點卡）；#483 重構卡的分支 `claude/gyo2-item-funnel-refactor-28935b` head `2abe9bfa0`（B0～B4；只讀不改）。

修訂 1（2026-12-12）：照主會話轉來的 brief 追加（使用者核准，gyo2 `9aacfaa95`；批次表〈後續的觸發與開卡〉第 1、3 項），加第 11.4 節「待開卡清單」，每項寫觸發條件（PR 號碼或檔名）。第 0、10 節原本寫「請主會話登記」的，改成指向那一節。內容沒有改。

修訂 2（2026-12-12）：照主會話通知改寫。(1) 先後已定 #483 → #503 → 本卡（HANDOFF `-1212-503-q2-a`）：本卡的測試直接用 #503 改好的 `PlayedMatch`（玩家的 12 個 component 從 `world/Player.hpp` 一處來），不補 component；寫到 `CorpseMatch` 的第 3.2、7.1、9、11.2、11.3 節照這個改。#503 合併後 `CorpseMatch` 已有 `Searching`／`Revealed`，所以 `CorpseTests.cpp` 加一條從死亡走到翻找的案例（B1 +0.5 h，合計 12 h，停 18 h）。(2) 主會話已為 #483 開「任務卡」Kernel SystemParam 打包（HANDOFF `-1212-483-b5-a-and-systemparam-card`），涵蓋本卡 Q1 A 要的：Q1 A 改成「等那張卡合併」，第 11.4 節的 T1 撤掉。#483 B5 選 A 後 `MoveItems` 正好 16 個參數，Q1 仍成立。讀的現況：gyo2 `8213e114c`；#503 分支 `claude/gyo2-player-bundle`（只有宣告）。

修訂 3（2026-12-13）：**動工前核准**（使用者「照建議」，HANDOFF `v8-arch-gyo2-1213-approve-504-start`；對象是修訂 2 `53d9890bc`）。(1) **Q1＝A**：等 Kernel SystemParam 卡；#506 已在 12-13 合併（`d2580329e`），條件已滿足，B1 不必再等。(2) **和 I4-ui #474 的先後**：#474 已在 12-13 動工，實際順序是 #474 先、本卡後，不照原本推薦的「本卡先」。本卡 merge gyo2 時 #474 已合，就照它改（`CorpseSlots` 用它的函式與名字）；還沒合，兩邊各自做，最後合的一方解衝突。(3) **開始時點**：B0 在 #503 合併、主會話通知之後開始；在那之前不動程式。第 0、8、9、11.1、11.3、12 節照這三點改。

---

## 0. 結論先講

例：A 在訓練圖把 B 打死，B 倒下的地方留下屍體（I4-death），身上的槍和背包都在屍體上。A 走到屍體旁看著它，焦點卡寫「[E] 調べる」。A 按 E 開始搜：屍體上的件照 B 的格序，每 0.5 秒翻出一件，翻出的才送到 A 的 Client。這時焦點卡改寫「調べている」，不寫鍵，因為屍體再按 E 什麼都不會發生。A 翻出槍以後，照 I4-move 的請求把它拖到自己的格。C 站在旁邊：看得到屍體，看不到屍體上的東西。A 走出交互距離，搜就停；回來再按 E，已翻出的不必再翻。

1. **搜的對象加上屍體**：`Searchable` 認「地上的容器」或「有 `Corpse` 的實體」。屍體不能撿：`EStartsSearch` 對屍體永遠是「搜」，正在搜它時按 E 不做事。
2. **屍體的格清單**：新函式 `CorpseSlots(rules, corpse)`，照 `Corpse::character` 取格清單。現在只有 0（玩家的角色，`rules.slots`）。屍體的樹從深度 0 算，和玩家一樣，因為屍體不會被撿起。I4-ui 畫屍體的格也用這個函式（重疊見第 9 節）。
3. **屍體的交互**：新 System `PoseCorpses`（兩端，FixedUpdate/First，照 `PoseGroundItems` 的做法）給每具屍體 `Transform`、碰撞盒 `Collider`＋`Sensor`、`Interactable`。不放自己的 `InteractionReach`，用規則的 `interaction.reach`。碰撞盒照死者角色的身體大小（`rules.body`）平躺在 `at`、朝 `yaw`。
4. **提示**：焦點是屍體時，自己沒在搜它寫 `prompt.search`「[E] 調べる」；正在搜它寫 `prompt.searching`「調べている」。`prompt.searching` 由本批加進 `UiLine`、`UiLines.cpp` 的表與 `ui/lines.json`（焦點卡第 3.8 節）。資訊行本批不寫（第 4.5 節）。
5. **可見性不改**：`ShowPlayers` 已經把屍體當成「最外層 holder 不是玩家」，只給 `Revealed` 有它的連線（`PvpWorld.cpp:1553-1597`，I4-death 修訂 9）。
6. **wire 與 protocol hash 不變**：不加複製的 component，`Corpse` 的形狀與複製不改，不加規則種類，`rulesDigest` 不變。所以是下段。World 的 summary digest 從第一次留下屍體那一步起會不同（屍體多了推導出來的 component），第 6 節寫比對法。
7. **Q1（第 11 節，已定＝A，`-1213-approve-504-start`）**：`MoveItems` 要讀 `Corpse`，但 #483 之後它已經是 16 個參數（Kernel 上限，`SystemTraits.hpp:296`）。推薦 **A：等已開的「任務卡」Kernel SystemParam 打包合併**（使用者 2026-12-12 為 #483 開，照 Bevy 三種），本卡不必另開卡；B1 等它，B0 不必等。
8. **〈後續小事〉**（第 10 節）：第 166 行做（開工先縮 `cases`）；第 172 行做（屍體的 Client 可見性測試順便補）；第 216 行不做、不擋路；第 244 行已由 #473 做完，建議主會話結掉，只剩屍體的資訊行（列在第 11.4 節的待開卡清單）。

下段：遊戲層功能，wire／protocol hash 與屍體的複製形狀都不變。Q1 選 A 時，Kernel 那一件是已開的另一張上段卡，不在本卡。模型／檔位：實作 Opus／high、設計審查 Opus／high、純淨 Code Review **Opus／high**（普通功能，照 2026-12-09 試行的分法，不用 Fable；實作者也是 Opus，同模型寫進報告）。估時 **12 h**（停止門檻 18 h）。

---

## 1. 現況（讀程式得到的，gyo2 `ce40457c0`；#483 分支 `2abe9bfa0`）

| 處 | 現在 | 證據 |
|---|---|---|
| 屍體 | `Corpse{character, user, at, yaw, tick}`，權威寫、不回滾、複製給所有人；`LeaveCorpses` 在 `ItemMoveSet`、`MoveItems` 之前；`character` 永遠是 0 | `include/object_fps_pvp/world/Components.hpp:318-336`；`src/world/Corpses.cpp:38`、`:84-96` |
| 屍體的交互 | 沒有：屍體沒有 `Transform`、`Collider`、`Interactable`，`FindInteraction` 碰不到 | `Corpses.cpp` 全檔；`src/world/Interaction.cpp:25-43` |
| 地上物品的交互 | `PoseGroundItems`（兩端，FixedUpdate/First）：放 pose、`Collider`、`Sensor`、`Interactable`、`InteractionReach` | `src/world/GroundItems.cpp:149-165` |
| 搜的對象 | `Searchable`＝地上、定義有 `container` 的物品；`EStartsSearch`＝容器、自己沒在搜它 | `include/object_fps_pvp/world/Search.hpp:61-72` |
| 翻找 | `SearchItems`（FixedUpdate/Last）：`OrderOf` 用 `ground.Get<Item>(holder)` 的定義取格清單；距離用 holder 的碰撞盒 | `src/world/Search.cpp:91-95`、`:130-182` |
| 漏斗 | `MoveItems`：`PickUp` 在 `!ground.Contains(target)` 時直接 return（屍體 E 沒反應）；`SearchedTree` 用 `ground.Get<Item>(holder)` 取格清單、深度 1 | `GroundItems.cpp:300-310`、`:473-480`；#483 分支 `src/world/MoveItems.cpp:106-116`、`:190-199` |
| 漏斗的參數 | gyo2 15 個；**#483 B4 加 `MessageWriter<WeaponTaken>` 後是 16 個**（Kernel 上限）；B5 選 A 把 `Owner` 併進 `MovePlayers` 後仍正好 16 個（HANDOFF `-1212-483-b5-a-and-systemparam-card`） | gyo2 `GroundItems.cpp:543-548`；#483 `MoveItems.cpp:253-257`；`engine/ecs/kernel/include/engine/kernel/SystemTraits.hpp:296` |
| 可見性 | `ShowPlayers` 已認屍體：最外層是屍體或地上的件，只給 `Revealed` 有它的連線 | `src/world/PvpWorld.cpp:1553-1597` |
| Client 的屍體 | Sim World 收到 `Corpse`（複製）；畫面 World 照 `WorldSnapshot::corpses` 放（`CorpseSnapshot{id, corpse}`），`PoseCharacters` 照死亡動畫畫 | `src/client/ClientExchange.hpp:115-126`；`src/client/ClientWorld.cpp:3164-3166`、`:3298-3304`、`:1014-1027` |
| 提示 | `PromptPickups` 照 `ShownGroundItem.search`／`fits` 選 line；`prompt.search` 已在表與 `lines.json`；**`prompt.searching` 還沒有** | `src/client/GroundView.cpp:39-56`；`include/object_fps_pvp/present/UiLines.hpp:23-36`；`src/present/UiLines.cpp:28-40`；`assets/object_fps_pvp/ui/lines.json:7` |

---

## 2. 前提表

### 2.1 已定的前提（本份不推翻）

| # | 前提 | 誰定的 | 掛在上面的 |
|---|---|---|---|
| R1 | 搜的對象＝不是玩家的 holder；地上的容器與屍體；屍體的 `Interactable`、碰撞盒由 I4-search 這一線加，用規則的 `interaction.reach` | I4-search 修訂 1、第 4.1 節；I4-death 核准頁第 5 節 | 4.1、4.3 |
| R2 | Q1 C：E 開始搜；正在搜地上的容器時再按 E 整個撿起；**屍體再按 E 不做事** | 使用者 `-1210-475-i4-search-q1-c` | 4.1 |
| R3 | Q2 A：只有打斷會停（死亡、holder 不再是搜的對象、離開距離、開始搜別的） | 使用者 `-1210-475-i4-search-q2-a` | 4.2 |
| R4 | 屍體搜中提示「調べている」、不寫鍵；line 由加行為的那一批加 | 焦點卡第 3.8 節（#473 已核准） | 4.5 |
| R5 | 屍體的格清單照 `Corpse::character`（死者的角色資料）；怪物線 M1 改角色表時一起改「照 `character` 取格清單」 | I4 統合 S13；I4-death 核准頁第 5 節 | 4.1 |
| R6 | 改物品位置的 System 都在 `ItemMoveSet`；漏斗是一個 System（要在同一刻看到彼此、不可打斷才合成一個） | 使用者 `-1210-476-i4-death-q2-d-item-move-set`、`-1210-476-s11-rewrite-approved` | 11（Q1） |
| R7 | `Revealed` 不送到 Client（I4-ui Q4 A，I4-ui 第 5 步做） | 使用者 `-1211-i4ui-q4-revealed-not-sent` | 4.5（Client 只讀 `Searching`） |
| R8 | 核心 PvP 的結果逐位元相同；digest 的組成可以變 | 使用者 `-inventory-u3` | 6 |

### 2.2 Engine 還是作者

本份做的全是作者（`games/object_fps_pvp`）。只有 Q1 碰到 Engine：漏斗需要第 17 個參數，作者在遊戲層沒有合理的辦法（第 11 節比過）。Kernel 要不要讓 System 把參數組合起來，是只有 Engine 能做的事，所以交使用者決定。

---

## 3. 範圍

### 3.1 做

- **認屍體**：`Searchable`、`EStartsSearch` 認 `Corpse`；`CorpseSlots`；`SearchItems` 的 `OrderOf` 與漏斗的 `SearchedTree` 用 holder 的種類取格清單與深度（地上的容器：定義的 `container`、深度 1；屍體：`CorpseSlots`、深度 0）。`PickUp` 在 E 指到屍體、自己沒在搜它時寫 `Searching{屍體, 0}`。
- **屍體的交互**：`PoseCorpses`（兩端，FixedUpdate/First），登記放在 `RegisterCorpses`。
- **提示**：`prompt.searching`（`UiLine::Searching`、表的一列、`lines.json` 一行）；Client 的屍體提示 System `PromptCorpses`；`CorpseSnapshot` 加「自己正在搜它」一欄。
- **測試**（第 7 節）、相關突變、dev_log、核心 PvP 改前改後、設計審查、純淨 Code Review、L1 三平台、合併前核准頁。
- **〈後續小事〉**第 166 行（縮 `cases`）、第 172 行（Client 可見性的測試缺口），第 10 節。

### 3.2 不碰

- `Corpse` 的形狀、複製、生成（I4-death）；`ShowPlayers`（已照規則寫好）；`Revealed` 送不送（I4-ui Q4 A）。
- 背包畫面與屍體的格清單在畫面上怎麼畫（I4-ui，第 168 行 (2)）；本批只提供 `CorpseSlots` 給它用。
- 怪物屍體（第 168 行 (3)，怪物線 M1／M4）。`CorpseSlots` 現在只認 0，其他值是 M1 的事。
- 玩家的生成、`world/Player.hpp`、`PlayedMatch` 與 `CorpseMatch` 本身（#503，在本卡之前合併）。本批只在 `CorpseTests.cpp` 加一條案例（第 7.1 節），用 #503 改好的 fixture，不補 component。
- 翻找的規則（`search_rules.json`）、選項 D（第 216 行）。
- Engine、Kernel、net Module（Q1 選 A 時，Kernel 那一件是另一張卡）。

---

## 4. 設計

### 4.1 搜的對象與開始

- `Searchable(rules, ground, corpses, id)`：(a) 地上、定義有 `container` 的物品（照舊）；(b) 有 `Corpse` 的實體。沒有東西的屍體也是搜的對象（翻不出東西，`next` 立刻是 0；I4-search 4.1）。
- `EStartsSearch`：屍體時，自己的 `Searching.holder` 不是它 → 搜；是它 → 不做事（不撿）。地上的容器照舊。函式的形狀：照 #483 合併後的寫法，把「target 是哪一種 holder」當參數帶進來，伺服器（`MoveItems`）與 Client（提示）共用同一個判斷（I4-search 修訂 8 (7) 的原則：「E 做什麼」只判一次）。
- `PickUp`：target 是屍體 → 照 `EStartsSearch` 寫 `Searching{屍體, 0}` 或什麼都不做；不走 `PlanPickup`。
- **holder 的格清單與深度**：一個小函式 `SearchedSlots(rules, ground, corpses, holder) → {own, depth}`，`SearchItems` 的 `OrderOf` 與漏斗的 `SearchedTree` 共用。屍體的深度是 0：屍體的樹就是死者原本的樹，翻出來放回自己身上時，深度規則照玩家算，不會因為「多算一層」而放不進去。
- `CorpseSlots(rules, corpse)`：`character == 0` → `rules.slots`。其他值是讀檔錯誤以外的程式錯誤（現在沒有任何路徑寫出非 0）：照 AGENTS §1.9 用 Assert，等 M1 加角色表時改成查表。

### 4.2 打斷與停止

照 I4-search 4.4，不加新條件。屍體相關的兩點：

- 「holder 不再是搜的對象」：屍體不會被撿起。之後如果有屍體消失的規則（例：時間到就清掉），照這一條停。
- 「離開」：眼睛到屍體碰撞盒最近點的距離超過 `interaction.reach` 就停（`WithinReach` 不改，碰撞盒由 4.3 放）。

### 4.3 屍體的碰撞盒（`PoseCorpses`）

- 每具屍體第一次被看到時放：`Transform`（位置 `at`＋向上半個厚度、朝 `yaw`）、`Collider{Cuboid}`、`Sensor`、`Interactable`。`Corpse` 寫一次、之後不變，所以不需要像地上物品那樣每步比對 pose。
- 大小：長＝`rules.body.height`（沿身體方向），寬與厚＝`2 × rules.body.radius`。這是「站著的膠囊放倒」，和死者用的是同一份身體資料（`BodySize` 是碰撞、射擊、相機的唯一出處，`sim/BodySize.hpp:9-11`）。
- 沿身體方向的中心：實作第 1 步讀死亡動畫最後一個姿勢的骨盆位置，決定盒子要不要往倒下的方向偏（照 `rules.character` 的 rig，兩端都有）。讀不到 rig、或花超過 1 h：以 `at` 為中心，記進 dev_log。
- `Sensor`：不擋身體、不擋子彈（`Walls` 排除 Sensor，`world/Sight.hpp:30-33`），只讓視線碰得到；同 avian 的 Sensor（地上物品已經這樣用）。
- 後果：屍體的盒子進了 `Colliders`，視線會先碰到屍體，壓在屍體下面的地上物品要換個角度才看得到（地上物品之間本來也是這樣互相擋）。

### 4.4 可見性與複製

- 不改。`ShowPlayers` 已經把屍體上的件只給翻出的人；`Searching` 照舊 `ShowPrivate` 給自己。
- 推導出來的 component（`Transform`、`Collider`、`Sensor`、`Interactable`）兩端各自放，不複製。Client 的 Sim World 收到 `Corpse` 後由自己的 `PoseCorpses` 放，焦點（`FocusInteraction`）就找得到屍體。
- wire、protocol hash、`rulesDigest` 都不變。

### 4.5 Client 的提示

- `CorpseSnapshot` 加 `bool searching`（自己的 `Searching.holder` 是這具屍體），在 `ClientWorld.cpp` 做 snapshot 的地方填（`:3164-3166`，照 `GroundItemsOf` 填 `search` 的做法）。畫面 World 放屍體時一起放 `ShownCorpse{searching}`。
- 新 System `PromptCorpses`（新檔 `src/client/CorpseView.{hpp,cpp}`，畫面 World，Main/Update，排在 `PromptPickups` 之後、`ShowHud` 之前）：焦點是屍體時寫焦點卡。動作行：沒在搜 → `prompt.search`（`{key}`）；在搜 → `prompt.searching`（沒有佔位符）。焦點卡第 3.4 節的結構：「各種類的 System 只在焦點是自己的種類時寫」。
- **資訊行本批不寫**：焦點卡第 3.8 節的表把屍體的資訊行留給 I4-death 定，I4-death 沒有定。可以寫的候選有死者的顯示名稱（`display-name` 宣告的名字）或固定字「死体」，但這是新的介面文字，不在本卡的交出範圍。本卡不寫，列在第 11.4 節的待開卡清單。
- `prompt.searching`：`UiLine::Searching`（放在 `Search` 之後），表的一列 `{"prompt.searching", {}, 0}`，`lines.json` 加 `{ "line": "prompt.searching", "text": "調べている" }`。`lines.json` 不進 digest（焦點卡第 3.3 節）。
- 地上的容器搜中照舊顯示「[E] 拾う」（Q1 C）；本批不改。

---

## 5. 別家對照（路徑相對 `~/Code/GitHome`；Bevy `6a911653f`）

| 問題 | Bevy／avian（主） | 其他 | GYO 怎麼取 |
|---|---|---|---|
| 看得到、不擋路的交互體 | avian 的 `Sensor`：查詢看得到，`move_and_slide` 濾掉（`world/Sight.hpp:22-27` 已引用） | — | 屍體的盒子同地上物品，用 `Sensor` |
| 推導出來的 component 兩端各自放 | Bevy 的 required components／`Added` 後補 | lightyear 預測端自己補非複製的 component | 照 `PoseGroundItems`：權威只複製 `Corpse`，兩端各自放碰撞盒 |
| 屍體可翻找 | 沒有範例 | 塔科夫：死後的身體可搜（**憑記憶，未確認**，同 I4-search 第 11 節） | 只取概念；規則照 I4-search |
| System 的參數超過上限（Q1） | Bevy 的函式 System 也只到 16 個（`crates/bevy_ecs/src/system/function_system.rs:1126` `all_tuples!(impl_system_function, 0, 16, F)`），但 tuple 本身是 SystemParam，可以巢狀（`crates/bevy_ecs/src/system/system_param.rs:2314-2320`），也可以 `#[derive(SystemParam)]` 把一組參數包成一個（同檔 `:60-70` 的例子） | flecs：System 是一個 query，term 上限 32（`flecs/include/flecs.h:339` `FLECS_TERM_COUNT_MAX`），資源走 singleton，不占函式參數 | Q1 推薦照 Bevy 的形：Kernel 讓參數可以組合 |

偏離：無。膠水量：一個推導 System、一個提示 System、`Searchable` 等三個函式各加一個分支、`CorpseSnapshot` 一欄。

---

## 6. 判定與比對值

- **既有測試的判定不改**。地上的容器的翻找、撿起、提示照舊；屍體原本碰不到，現在碰得到是新行為，用新測試守。
- **核心 PvP**（`object_fps_pvp_core_script`）：腳本裡沒有人翻找，但有死亡、會留下屍體（I4-death 合併前後的比對：每個 session 的第一個差異＝第一次死亡那一步）。本批讓屍體多了推導出來的 component，World 的 summary digest 從第一次留下屍體的那一步起會不同。比法照 I4-death merge 後的做法：
  - (a′) `on_death = keep` 的三個 arena 整場逐位元相同（沒有屍體）。
  - (b′) 拿掉 digest 之後 `res` 行與 coverage 行逐行相同（屍體的交互不改任何玩法結果）；digest 的第一個差異不早於第一次留下屍體那一步。
  - `--report` 只多 `PoseCorpses`（和 `PromptCorpses` 屬 Client，不在報告）的登記；protocol hash 與 `rulesDigest` 相同。和這些不同 → 停（第 8.2 節）。
- 比法照「一台機器上比改前改後」，用這台 Mac。證據放主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-corpse-search/`。

---

## 7. 測試、突變

### 7.1 新測試（本機＋L1 三平台；標籤照檔案原本的）

| 檔 | 測什麼 |
|---|---|
| `tests/object_fps_pvp/world/SearchTests.cpp` | 屍體一組（在 `SearchMatch` 加 `LayCorpse`：直接放一個 `Corpse` 與它身上的件，同 `Lay` 放地上物品的做法。`SearchMatch` 經 `ItemMatch` 是 `PlayedMatch` 的子類，玩家的 component 由 #503 的單一出處放，本卡不補）：E 開始搜屍體、照死者的格序翻（背包裡的在背包格之後）；搜中再按 E 不撿、不停；沒有東西的屍體也能開始搜、立刻沒有下一件；打斷：死亡、離開距離、開始搜別的；翻出的可以搬、拆、丟，沒翻出的 `NotRevealed`；放進屍體，放的人看得到；翻出的放回自己身上時深度照玩家算（背包裡的背包放得進來） |
| 同上（Local World） | Local World 搜屍體走同一條路 |
| 同上（可見性段，Match＋兩個 Client） | A 搜屍體：翻出的件只到 A 的 Client；C 收不到；**第 172 行的缺口**：A 放進屍體的件 A 的 Client 收得到、C 收不到；A 把翻出的件拿到自己身上後，照 I4-move 的可見性只到 A |
| `SearchTests.cpp`（屍體的交互段） | 屍體兩端都有 `Interactable`、`Sensor`、碰撞盒，沒有 `InteractionReach`；不擋身體與子彈（站在屍體上走過、隔著屍體開槍打得到） |
| `tests/object_fps_pvp/world/CorpseTests.cpp`（#503 改好的 `CorpseMatch : PlayedMatch`） | 一條從死亡走到翻找：B 帶槍與背包死亡，A 走到屍體旁按 E，照 B 的格序翻出第一件（A 的 `Revealed` 有它）。守「`LayCorpse` 放的屍體和 `LeaveOnCorpse` 真的留下的一致」：`LayCorpse` 是本卡仿的，兩者不一致時世界段的案例會假性通過 |
| `tests/object_fps_pvp/client/ClientTests.cpp` | 焦點是屍體：沒在搜「[E] 調べる」、搜中「調べている」、沒有資訊行；`lines.json` 沒寫 `prompt.searching` 時搜中不顯示（`leftOut`） |
| `tests/object_fps_pvp/FocusCardTests.cpp`（`UiLines` 的既有測試） | `prompt.searching` 讀得到、不收佔位符 |

`CorpseTests.cpp` 只加上面一條；`CorpseMatch` 本身（#503 的）不改。

### 7.2 突變（D184：只跑相關的）

新突變（ids `pvp-i4cs-`）：

| id | 改什麼 | 該被誰抓 |
|---|---|---|
| `pvp-i4cs-corpse-not-searchable` | `Searchable` 不認屍體 | E 開始搜屍體 |
| `pvp-i4cs-corpse-picked` | 搜中按 E 對屍體走撿起 | 搜中再按 E 不撿 |
| `pvp-i4cs-corpse-depth-one` | 屍體的樹從深度 1 算 | 背包裡的背包放得回自己身上 |
| `pvp-i4cs-no-pose` | `PoseCorpses` 不放 `Interactable` | 兩端都有 `Interactable` |
| `pvp-i4cs-not-sensor` | 屍體的盒子不加 `Sensor` | 不擋身體與子彈 |
| `pvp-i4cs-own-reach` | 屍體放 `InteractionReach`（地上物品的距離） | 沒有 `InteractionReach`；離開的距離照規則 |
| `pvp-i4cs-searching-key` | 搜中寫 `prompt.search` | 搜中「調べている」 |

另外跑 `find` 落在改動範圍、或殺它的測試被改到的既有突變（`Search.cpp`、`MoveItems.cpp`、`Corpses.cpp`、`GroundView.cpp`、`UiLines.cpp`、`ClientWorld.cpp` 的；實作時照 `run_mutations.py` 列出）。**`pvp-character-not-shown` 開工時先把 `cases` 縮到殺它的那一案**（`ClientTests.cpp:561` 的 TEST_CASE；第 166 行），在基準上確認 300 秒內 killed 再開始。完整重跑（範圍 A）在合併前背景跑一次，只經 `docker --context gyo-linux`，不 bind mount，跑完清容器與 volume。

---

## 8. 批次、估時、停止條件

一條線、一個 PR（本 draft PR 接著放實作）。

```text
翻找認屍體（Opus／high｜12 h，停 18 h）
├─ B0  跟上 gyo2（#483、#503 合併後）＋縮 pvp-character-not-shown 的 cases    low ｜0.5 h
├─ B1  世界：認屍體、CorpseSlots、PoseCorpses、漏斗與 SearchItems、世界測試       high｜4.5 h
├─ B2  Client：CorpseSnapshot、PromptCorpses、prompt.searching、Client 測試        high｜3 h
└─ B3  突變、核心 PvP 比對、設計審查、純淨 Code Review、dev_log、L1、完整重跑、核准頁 high｜4 h
```

| 批 | 內容 | 模型／檔位 | 估時 |
|---|---|---|---|
| B0 | merge gyo2（不 rebase）；`pvp-character-not-shown` 的 `cases` 縮小並在基準確認 killed | Opus／low | 0.5 h |
| B1 | 第 4.1～4.4 節；`SearchTests` 世界段與 Local World；屍體交互的世界測試；`CorpseTests` 的一條 | Opus／high | 4.5 h |
| B2 | 第 4.5 節；`SearchTests` 可見性段（含第 172 行）；`ClientTests`；`UiLines` 測試 | Opus／high | 3 h |
| B3 | 第 6、7.2 節；設計審查（Opus／high，子 Agent，只給 diff 與本份）；純淨 Code Review（Opus／high，`pure-code-reviewer`，只給 git 範圍）；dev_log `2026_12_12_gyo2_inventory_i4_corpse_search`；L1 三平台（自己 dispatch、`gh run watch <id> --exit-status --interval 60`、同時只開一個）；合併前核准頁 | Opus／high | 4 h |
| | 合計 | | 12 h |

Q1＝A（修訂 3）：Kernel SystemParam 卡 #506 已在 12-13 合併，不在這 12 h 裡；本卡 B0 在 #503 合併、主會話通知之後開始，B1 接著做，不必再等。

### 8.1 每批的設計審查

B2 之後一次（批次表〈每批的設計審查〉）：只給程式與本份，看有沒有加守衛、加特例、繞過機制；特別看「屍體」的分支是不是散在多處（應該只在 `Searchable`／`EStartsSearch`／`SearchedSlots` 三個函式裡）。

### 8.2 停止條件

1. 要改 wire、protocol hash、`Corpse` 的形狀或複製 → 上段：停，寫明回報。
2. 既有測試要改判定才過 → 停，照「改判定的檢證」五點寫明再交。
3. 核心 PvP 的比對不合第 6 節的預期 → 停，查原因。
4. 要動 Engine、Kernel、net Module（Q1 的 Kernel 卡以外）→ 停，交使用者。
5. 任一批超過自己估時的 1.5 倍、合計超過 18 h，或單一問題查超過 2 小時 → 停，回報。
6. #483、#503 合併後的形狀和第 9 節的對照不同，讓本份的做法要改 → 停，修訂本份再交。
7. 需要 Linux 主機的步驟 → 只經 `docker --context gyo-linux`。

---

## 9. 和其他卡碰到的檔

| 卡 | 碰到的 | 怎麼辦 |
|---|---|---|
| #483 重構卡（local_cc1f257c，分支 `claude/gyo2-item-funnel-refactor-28935b`） | `MoveItems.cpp`（`SearchedTree`、`PickUp`、參數表）、`Search.{hpp,cpp}`（`SearchOrderOf(rules, ItemTree)`、`OrderOf`）、`ItemTree`；B5 預定把 `Revealed` 改成具名 struct（`-1212-483-revealed-named`）。**`MoveItems` 在 B4 後已經 16 個參數，B5 選 A 後仍正好 16 個**（Q1） | 本卡實作等它合併；B0 merge gyo2，照它的 `ItemTree::Of(…, own, depth)` 寫 4.1 的 `SearchedSlots`。Q1 選 B 時讓出參數的事見第 11.1 節 |
| I4-ui #474（local_83d2c4ed） | (1) 第 168 行 (2)「屍體的格清單照 `Corpse::character`」：本卡的 `CorpseSlots` 就是這個函式；(2) `Search.cpp` 的 `RegisterSearch`（Q4 A：拿掉 `Revealed` 的複製與 codec）；(3) `ui/lines.json`、`UiLines.{hpp,cpp}`（它加 `refusal.item.*`、`item.left`、`slot.*`；本卡加 `prompt.searching`）；(4) `ClientWorld.cpp`（`ShowHud` 加「背包開著不顯示焦點卡」） | (1) 誰先合誰定義：本卡先合 → I4-ui 直接用 `CorpseSlots`；I4-ui 先合 → 本卡改用它的函式（名字照它）。(2)～(4) 只是文字上的合併，後合的一方 merge gyo2 照對方的寫法改。**先後（修訂 3，`-1213-approve-504-start`）：#474 先、本卡後**（#474 已在 12-13 動工；原本推薦本卡先）。本卡 merge gyo2 時 #474 已合 → 照它改，`CorpseSlots` 用它的函式與名字；還沒合 → 兩邊各自做，最後合的一方解衝突 |
| #503 player bundle 卡（local_49c46cc6，分支 `claude/gyo2-player-bundle`，目前只有宣告） | 玩家 component 的生成（`PvpWorld.cpp:1169`、`:1637` 兩處）與新的 `world/Player.hpp`；`CorpseMatch` 改成 `PlayedMatch` 的子類；`LoneMatch`、`InventoryTests` 的 `ItemMatch` 也改用 `PlayedMatch` | **先後已定 #483 → #503 → 本卡**（HANDOFF `-1212-503-q2-a`）。本卡 B0 在 #503 合併後 merge gyo2；測試直接用它改好的 `PlayedMatch`（12 個 component，含 `Searching`、`Revealed`），不自己補 component。本卡不改玩家的生成與 fixture 本身，只在 `CorpseTests.cpp` 加一條案例（第 7.1 節） |
| 焦點卡 #473（已合併） | `WriteCard`、焦點卡的註冊在 `InteractionView`（〈後續小事〉第 163 行 (2) 的整理候選） | 本卡只呼叫 `WriteCard`，不搬它 |

---

## 10. 〈後續小事〉的判斷（宣告時重搜一次：第 153～384 行）

| 行 | 項目 | 判斷 |
|---|---|---|
| 166 | `pvp-character-not-shown` 基準超過 300 秒 | **做**：本卡改 `ClientWorld.cpp`（`CorpseSnapshot` 的填法），B0 先縮 `cases` 到 `ClientTests.cpp:561` 那一案，確認基準 killed |
| 168 (1) | 翻找認屍體 | 本卡本體 |
| 168 (2) | I4-ui：屍體的格清單照 `Corpse::character` | **部分**：本卡提供 `CorpseSlots`（權威端也要用）；畫面仍是 I4-ui 的（第 9 節） |
| 172 | I4-search 的測試缺口（Client 層看自己放進去的件、拿走後的可見性） | **做**：屍體的可見性測試本來就要 Match＋兩個 Client，同一個情境加這兩項，約多 0.5 h（已算進 B2）。屍體和地上的容器在 `ShowPlayers` 走同一條判斷，所以補的是同一個缺口 |
| 216 | 選項 D「移動就停」 | **不做**。確認不擋路：D 只在 `SearchItems` 的停止條件加一條、`search` 表加一個鍵；屍體與地上的容器走同一個停止條件，本卡不改那一段 |
| 244 | 互動提示的顯示名稱與文字資料化 | **已由 #473 做完**：門、撿起、商人、倉庫、出發門的提示都在 `ui/lines.json`，物品名在 `item.json` 的 `name`（`GroundView.cpp:39-56` 用 `ItemLabel`）。建議主會話把這一列結掉。剩下的只有屍體的資訊行（下一列，新） |
| 新 | 屍體的資訊行（死者的名字或「死体」） | **不做**，列在第 11.4 節的待開卡清單（觸發條件在那裡）：焦點卡第 3.8 節留給 I4-death，I4-death 沒定；要哪一種是介面文字的決定 |
| 163 (2)(3) | 焦點卡的註冊與 `WriteCard` 搬家、`{{ }}` 跳脫 | 不做：本卡只加一個寫焦點卡的 System，不動組字 |
| 164 | `departure cutscene: multiplayer: seen late` 偶發 | 不做（不相關）。L1 出現時照那一列的紀錄判讀、只重跑失敗的 job |
| 174 | Kernel 同步點的套用順序 | 不受影響：屍體不會被撿起，沒有「同一步撿起又丟下」 |

---

## 11. 決策點

### 11.1 要使用者決定的（修訂 3：Q1＝A，已核准）

| # | 問題 | 選項 | 推薦與理由 |
|---|---|---|---|
| **Q1** | 漏斗 `MoveItems` 要讀 `Corpse`（認屍體、取屍體的格清單），但 #483 B4 加了 `MessageWriter<WeaponTaken>` 後它已經是 16 個參數，B5 選 A 後仍正好 16 個，Kernel 的上限（`SystemTraits.hpp:296`；規格 `plans/kernel/spec.zh-Hant.md:286` 為了編譯器的 constexpr 深度定 16）。例：A 從屍體翻出槍、拖到自己的格，漏斗要知道 A 正在搜的那個 holder 是屍體、用玩家的格清單去建它的樹；不讀 `Corpse` 就分不出來 | **(A)** 等已開的「任務卡」Kernel SystemParam 打包合併（使用者 2026-12-12 為 #483 開，照 Bevy 三種：tuple 打包、具名 struct、`ParamSet`；`system_param.rs:2314-2320`、`:60-70`；HANDOFF `-1212-483-b5-a-and-systemparam-card`）。本卡不必另開卡；B0 照順序在 #503 之後做，B1 等它合併<br>**(B)** 不等 Kernel 卡，本卡 B1 先讓出一個參數：例如把撿起時重設 `WeaponTiming`、換手時停換彈也搬到 `SwitchWeapons`（和 #483 B4「手上的事只由 `SwitchWeapons` 寫」同方向），`MoveItems` 就不必帶 `timings`。#483 那時已合併，由本卡改；會動 #483 定好的分工，做法未細查<br>**(C)** 遊戲層繞過：`MoveItems` 不讀 `Corpse`，把「holder 不在地上」當作屍體、格清單寫死成玩家的。**不推薦**：怪物線 M1 一加角色表就錯（R5），而且是推測、不是認 | **推薦 (A)**。前提：這是 Engine 才做得到的事（作者沒有辦法讓一個 System 多一個參數），而那張 Kernel 卡已經開了。理由：(1) 這是第四次碰到 16 的上限——焦點卡 `ShowHud`（`focus-card-declaration.zh-Hant.md:332`）、#482 的 overlay 偏離（HANDOFF `-1211-merge-475-487-482`）、I4-death Q2 的分析，現在是漏斗；每次都在遊戲層繞，繞法各不同。(2) 漏斗依使用者的判準就該是一個 System（R6：搶件要在同一刻看到彼此），它會隨物品功能長大，參數多不是設計錯。(3) Bevy 的函式 System 也只到 16 個，但它從來不靠「少用參數」解決，而是讓參數可以組合；flecs 把資源當 singleton，不占參數。成熟的做法都是在 ECS 層讓參數可以組合。(4) #483 也排在 Kernel 卡之後整理 `MoveItems` 的簽名（它的待開卡），本卡在同一時點加 `Corpse`，`MoveItems` 不必在整理前後各改一次。代價：本卡 B1 的開工＝#503 與 Kernel 卡兩者都合併之後，要等多久看那張卡的宣告（本份沒估）。(B) 不必等，但只讓出一格，下一個要讀新東西的物品功能又會碰到；停換彈搬家會動到 #483 剛定好的分工；Kernel 卡合併後還可能要收回，等於做兩次。(C) 是猜測，違反 R5 |

### 11.2 本卡自己判的（隨本份核准）

1. **屍體的樹深度從 0 算**：屍體的樹就是死者的樹（I4-death 照原樣搬過去），深度照玩家算才不會讓「原本放得下的東西放不回自己身上」。屍體不會被撿起，所以沒有「撿起後變深一層」的問題（地上的容器是 1，就是因為它會被撿起）。
2. **碰撞盒用身體資料放倒，不用死亡動畫算每一幀**：屍體寫一次就不動；盒子只用來讓視線碰得到、算離開的距離，不需要貼合模型。偏移量只在實作時讀一次動畫決定（4.3）。
3. **屍體的盒子是 `Sensor`**：照地上物品的做法，不擋身體、不擋子彈。擋的話，屍體會變成掩體，是新玩法，沒有人定過。
4. **`PoseCorpses` 只在第一次放**：`Corpse` 寫一次就不變（I4-death），不需要每步比對 pose。
5. **屍體的提示放自己的 System `PromptCorpses`**：照焦點卡第 3.4 節「各種類的 System 只在焦點是自己的種類時寫」，不塞進 `PromptPickups`。
6. **屍體的資訊行不寫**（4.5）：沒有人定過要寫什麼。
7. **世界段的測試自己放屍體（`LayCorpse`），另有一條經死亡**：屍體怎麼生成是 I4-death 的測試守的；翻找只需要「有一具屍體、身上有東西」，自己放也好控制屍體身上有什麼。另在 `CorpseTests.cpp` 用 #503 改好的 `CorpseMatch` 走一條「死亡→翻找」，守 `LayCorpse` 和真的屍體一致。玩家都用 `PlayedMatch` 的單一出處，不補 component。
8. **第 172 行這次補**：同一個測試情境，多兩個斷言。

### 11.3 要轉給其他卡的（主會話轉）

- **#483**：Q1 的結果。選 A 時不必它做事：它的待開卡已有「Kernel SystemParam 卡合併後整理簽名」，本卡在 Kernel 卡之後才加 `Corpse`，照整理後的寫法。選 B 時，告訴它本卡讓出了哪個參數。
- **Kernel SystemParam 卡**：#506 已合併，不必轉。本卡 B1 照它的打包寫法給 `MoveItems` 加 `Corpse`。
- **I4-ui**：`CorpseSlots` 由誰定義（第 9 節，看先後）；本卡加 `UiLine::Searching`，它加的 line 照同一張表接上。
- **#503**：本卡在它之後合併，用它的 `PlayedMatch`；不改玩家的生成與 fixture 本身。

### 11.4 待開卡清單

本卡要「另開卡」的項目。觸發條件照批次表〈後續的觸發與開卡〉第 3 項，寫 PR 號碼或檔名，主會話合併時可以用號碼搜到。

| # | 要開的卡 | 觸發條件 | 範圍與出處 |
|---|---|---|---|
| T2 | 屍體的焦點卡資訊行（死者的名字或固定字「死体」，先由使用者選） | **#504 與 #474 都合併後**（屍體搜得到、屍體的格畫在背包畫面上，資訊行要寫什麼才看得出來）；或在那之前，下一次動 `assets/object_fps_pvp/ui/lines.json` 或 `src/client/CorpseView.cpp` 的批 | 範圍：`PromptCorpses` 的資訊行、`ui/lines.json` 一行；用名字時要讀 `display-name` 宣告的名字來源。第 4.5 節、第 10 節「新」列 |

原 T1（Kernel：System 參數的組合）撤掉（修訂 2）：主會話 2026-12-12 已開「任務卡」Kernel SystemParam 打包（HANDOFF `-1212-483-b5-a-and-systemparam-card`），範圍涵蓋本卡要的。T2 沿用原編號。

不在清單裡的：Q1 選 B 時讓出參數是本卡 B1 的改動，不是新卡；第 244 行建議結掉，也不是新卡。

---

## 12. 沒查到、未確認的

- 死亡動畫最後一個姿勢的骨盆偏多遠：沒讀，實作第 1 步讀（4.3）。
- #506（Kernel SystemParam 打包）合併後的寫法：還沒讀程式，B0 merge gyo2 時讀；和 #483 待開卡「整理 `MoveItems` 簽名」誰先動 `MoveItems`，看那時的 gyo2。
- #483 B5 之後 `MoveItems` 的參數數量：照 HANDOFF `-1212-483-b5-a-and-systemparam-card` 是正好 16 個，#483 分支上的程式沒再讀。
- 塔科夫屍體翻找的細節：憑記憶，未確認。
