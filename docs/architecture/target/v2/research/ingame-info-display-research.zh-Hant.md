<!-- batch: old-architecture-target-v2-research -->
# 遊戲內的情境資訊顯示：研究（`v8-research-ingame-info`）

研究卡，2026-12-09（主會話開，使用者要求）。只做研究、只改文件，不寫產品程式。作者 Opus 5.5／high；別家原始碼的偵察交一個子 agent（Opus／high），結論本文抽查過行號。

行號以 `gyo2` `29ae9e4b8` 為準（#450 I4-move 已合併）。別家：Bevy `6a911653f`（0.20.0-dev，`~/Code/GitHome/bevy`）、Godot 4.8 beta（`~/Code/GitHome/godot`）。

**使用者原話**（主會話轉來）：「開一張研究卡，看看遊戲內的顯示內容如何如何放，例如，把準心移動到門上顯示的提示，移動到item上顯示的信息。未來還有背包裡的物品和說明、價值等。」

**更正（2026-12-09，I4-ui 卡指出）**：本文原本寫「hover＝焦點已經在 `gyo.ui` 裡」，對背包的格子**不成立**。焦點與 hover 只給可互動元素（`HitTestUiLayout(..., interactiveOnly=true)`，`UiRuntime.cpp:1213-1219`），而 `fixed_step_list` 的樣板禁止可互動元素（`UiValidation.cpp:334-335`、`:358-359`、`:400-401`），格子放在清單裡就拿不到焦點、沒有 hover，鍵盤也選不到它。查證與受影響的結論見第 5 節 Q5 之後的〈更正：格子的 hover〉。

**查證等級**：**源碼**（附檔名與行號）；**〔知〕**＝一般知識或記憶，沒讀到源碼或官方文件，未確認。

---

## 0. 一個例子與結論

### 0.1 例子

A 在撤離圖裡：

1. 準心移到一扇關著的門，準心下方出現「[E] 開ける」。門上鎖時改成「施錠されている（鍵が必要）」。
2. 準心移到地上的一盒釘子，同一個位置出現兩行：第一行「[E] 拾う」，第二行「釘子 ×60」，名字的顏色是稀有度的顏色。身上放不下時第一行改成「持ちきれない」。
3. 準心移到遠處另一個玩家，頭頂出現名字（現有的頭頂 UI，準心停住才出現、離開後淡出）。
4. A 按 Tab 打開背包，游標移到一格停住約 0.4 秒，格子旁邊出現一個小框：名字、重量、價值、效果的數值、一兩行說明（Q4：簡化版只有這一層，不做詳細面板）。

這四件事的「資料」和「判斷」都在遊戲層，Engine 已有的機制（射線、相機投影、排字、`gyo.ui`、net 的可見性）夠做 1～3；4 的 tooltip 在 `gyo.ui` 有兩個缺口（文字換行、元素的顯示與位置由 binding 決定），要不要補進 Engine 是 Q5。

### 0.2 結論（一段話）

- **判定「準心對到什麼」不另寫新規則**：互動提示與地上物品的資訊都用現有的 `InteractionFocus`（Client 的 Sim World 呼叫和 Match 同一個 `FindInteraction`），名字類的標籤繼續用 Frame World 的 `AimedAt`。兩條路的職責分清楚寫下來（第 4.2 節）。
- **顯示層不另寫可見性**：只顯示 Client World 裡有的東西；別人容器裡的件 Match 根本不送（`PvpWorld.cpp:1504-1507`），所以畫面不可能洩漏。
- **「能不能」一律呼叫 Match 用的同一個函式**（撿起放不放得下 `PlanPickup`、碰不碰得到、翻出了沒）。
- **擺放**：準心下方一個固定位置的「焦點卡」（第一行是動作、下面幾行是資訊），世界空間的標籤只給不是焦點的東西（玩家名字、怪物血條）。
- **文字**：提示改成樣板＋line ID（#361 Q4 已定的約定），不再串接字串；物品是一份「種類的資料庫」：一種物品一份 `item.json`，規則用的欄位與給人看的欄位（名字、說明）合在同一個檔，Client 與 Match 共用；**規則與文字（名字、說明）進 `rulesDigest`，視覺表現（顏色、圖示）不進**；取出來怎麼顯示是另一回事（Q3，使用者已定）。
- **Engine**：互動提示與物品資訊不改 Engine。背包 tooltip 只補 `gyo.ui` 的兩個機制缺口，延遲、內容、何時顯示是作者的（照 Bevy；Godot 把整個 tooltip 放在引擎裡，是分歧點；Q5 A 已定）。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|
| Engine 只提供機制、替換得了的規則由作者選；Kernel 的職責是 ECS；ECS 相關以 Bevy 為主參考 | AGENTS §1；HANDOFF `v8-arch-gyo2-bevy-primary-reference` 一系 | 第 4.4 節分層、Q5 |
| 多人時輸入只送「按了交互」，Match 用同一步的視線自己打射線（#361 Q1 (a)） | 使用者 2026-11-26，HANDOFF `v8-arch-gyo2-interaction-dialogue-decisions` | 焦點在 Client 預測、結果由 Match 判（4.2） |
| 多語系：現在定 line ID 的約定，字串表等第二種語言再做（#361 Q4） | 同上 | 提示樣板、物品文字的形（4.3.4、Q3） |
| action map／改鍵等點名再做（#361 Q6） | 同上 | 提示裡的按鍵標籤先用佔位（4.3.4） |
| I2 撿起提示照現狀（顯示物品 id），**顯示名稱與提示文字的資料化排進 UI 的批，和門的提示一起改** | 使用者 2026-12-01，HANDOFF `v8-arch-gyo2-i2-prompt-text-later` | 第 6 節的卡 1 就是這一批 |
| 容器裡的件只給最外層 holder 是自己的 Peer 與已翻出給自己的 Peer；地上容器的內容誰都看不到 | I4 統合 S12、I4-move M7（HANDOFF `-inventory-u4-search-budget` 一系） | 顯示層不另寫可見性（4.2.3） |
| Tab 開關背包、開著時放開游標可拖放；框消失指標自動交回遊戲 | 使用者 2026-12-05、2026-12-06，HANDOFF `-i4-ui-tab-cursor-drag`、`-pointer-on-enter` 決定 (4) | tooltip 只在背包開著時（4.3.3） |
| 頭頂名字只在準心停住時顯示、離開後停留再淡出、遠處縮小；試玩回報「遠處的大名字反而是顯眼的提醒」 | `overhead-ui-declaration.zh-Hant.md`；HANDOFF `v8-arch-gyo2-playtest-1130-findings` | Q1（遠處要不要顯示物品名字） |
| 最終產品是有怪物的撤離射擊（塔科夫只是參考之一） | HANDOFF `v8-arch-gyo2-tarkov-is-reference` | 設計面的參考只取概念 |

---

## 2. 現況（照程式核對）

### 2.1 「準心對到什麼」：現在有兩條路

| | 互動焦點 `InteractionFocus` | 名字的瞄準 `AimedName` |
|---|---|---|
| 在哪個 World | Client 的 Sim World（Solo 時是 Solo World），經 `WorldSnapshot::focus` 交給 Frame（`ClientWorld.cpp:3007`） | Frame World |
| 怎麼判 | `FindInteraction`：從身體的眼睛沿視線打射線到 `Colliders`（含 `Sensor`，地上的物品也算）；**第一個碰到的 collider 決定**，它要是 `Interactable`、距離不超過它自己的 `InteractionReach`（沒有就用規則的 `interaction.reach`）；地板平面擋視線（`Interaction.cpp:25-42`） | `AimedAt`：從世界相機穿過畫面中心打射線，對 Frame 畫出來的牆、scene 物件的盒子、畫出來的身體；同距離時牆＞盒子＞身體（`Overhead.cpp:51-64`），最遠 `kFar` 150 m（`ClientWorld.cpp:153`、`:1573`） |
| 和 Match 的關係 | 同一個函式：Match 的 `JudgeInteractions` 也呼叫它（`Interaction.cpp:56`）；門卡宣告第 13.2 節 S1 選的，代價是提示照 Sim 的身體、最多晚一步 | 只是畫面，不影響規則 |
| 距離 | 門等：`rules/interaction_rules.json` 的 `reach` 1.5 m；地上的物品：`rules/ground_item_rules.json` 的 `reach` 2.0 m，放在物品自己的 `InteractionReach`（`ReachRules.hpp:9-16`） | 不限（150 m） |
| 用在哪 | 所有提示（門、撿起、商人、倉庫、出發門） | 其他玩家頭頂的名字 |

**同詞異義**：I4-move 的拒絕原因 `ItemRefusal::OutOfReach` 指「件或目標 holder 不在自己的樹裡」（`ItemRequests.hpp:56`、`GroundItems.cpp:332`、`:344`），**不是距離**。距離上的「碰得到」只有上面那條 `FindInteraction`。背包 UI 要的「這件能不能搬」是樹的判斷，地上撿起是距離的判斷，兩者不混。

### 2.2 提示：一個 Resource、各種類各寫各的

- `InteractionPrompt{target, text}`（Frame World 的 Resource，`ClientWorld.hpp:396-400`）：焦點換了目標時 `ApplyDoors` 寫 `target`、清掉 `text`（`InteractionView.cpp:149-153`）。
- 各種類自己的 System 只在焦點是自己的種類時寫字：
  - 門 `PromptDoors`：「[E] 閉める」「[E] 開ける」，Match 沒在送那扇門時不提示（`InteractionView.cpp:82-90`）。
  - 地上的物品 `PromptPickups`：`"[E] 拾う " + name`，放不下時 `"持ちきれない " + name`，有疊數加 `" ×" + count`（`GroundView.cpp:36-44`）。`name` 是**物品定義的 `id`**（例 `nail_ammo`，`GroundView.cpp:65`），「放得下」只對焦點那一件算 `PlanPickup`（`GroundView.cpp:67`）。
  - 出發門 `DeployPrompt`（「[E] 出発する（2/4 人）」，`FixtureView.cpp:24-27`）、商人「[E] 話しかける」、倉庫「[E] 倉庫を開く」（`FixtureView.hpp:50`、`:57`）。
- `ShowHud` 只顯示：有狀態字（連線中、死了）時不顯示提示（`ClientWorld.cpp:1306`）；位置是 HUD 畫布（1280×720）準心下方 60 px、置中（`ClientWorld.cpp:3627`）；28 px。
- HUD 的字不是 `gyo.ui`：遊戲用 `text` Module 排字、自己合成一張圖、掛在 HUD 相機上的 `Sprite`（`TextPicture`，`ClientWorld.cpp:463-490`）。暫停、商人、倉庫等「頁」才用 `gyo.ui`（`assets/object_fps_pvp/ui/pvp_game.json`）。
- 按鍵固定：E 是寫死的 `I::KeyCode::E`（`ClientWorld.cpp:655`），提示裡的「[E]」也是寫死的字。

### 2.3 資料：物品定義沒有給人看的欄位

- `ItemDefinition` 只有 `id`、`slots`、`weapon`、`stack`、`ammoCaliber`、`container`、`ground`（盒子與顏色）（`ItemDefinition.hpp:52-64`）。**沒有顯示名稱、說明、重量、價值、稀有度、耐久**。重量是 I5、護甲是 I6（I4 統合宣告第 227 行）。
- 物品表進 `rulesDigest`（`Rules.cpp:326-333`），但 digest 算的是解析出來的值、不是檔案的位元組（`ContentHash.hpp:3-5`）；`HashValue(ItemDefinition)` 只 hash 規則用的欄位，**同一個檔裡的 `ground.color` 不進 hash**（註解「顏色是畫面的」，`ContentHash.cpp:69-81`）。Q3 的決定保留這個分法：視覺表現不進 digest，名字與說明等文字算規則、進 digest。
- 已有的先例：商人的資料檔放 Client 讀的名字與台詞，台詞是 `{line, text}`（line ID＋文字，`assets/object_fps_pvp/merchants/outfitter/merchant.json`、`Merchants.cpp:39-40`）。
- 呈現用的設定已有一類檔：`assets/object_fps_pvp/ui/` 的 `doors.json`、`overhead.json`、`hit_feedback.json`（例：頭頂名字的停留與淡出秒數，`present/Overhead.hpp:24-35`）。
- 倉庫頁顯示的也是物品 id（`ItemText(item.item, …)`，`ClientWorld.cpp:2348-2350`）。

### 2.4 可見性：顯示層拿得到的只有 Match 送的

`ShowPlayers`（`PvpWorld.cpp:1495-1507`）：

- 地上的東西誰都看得到；地上的疊數誰都看得到（`ShowPrivate<Stack>`）；**地上的槍的彈匣到撿起前都看不到**（同處註解）。
- 在容器裡、最外層 holder 不是自己玩家的件：`Hide`（整個實體不送）。

所以「地上那把槍還有幾發」這種資訊，現在的資料流本來就送不到 Client；要顯示就得先改可見性，那是規則的決定，不是顯示的。

### 2.5 Engine 的 UI 與文字

| 機制 | 現況 | 出處 |
|---|---|---|
| `gyo.ui` 節點模型 | 文件樹、RectTransform、binding、`fixed_step_list`、焦點 | `ui.zh-Hant.md` 第 3.1、4.1 節 |
| hover | 指標移到**可互動元素**上就給它焦點（hover＝焦點）；**清單樣板不能放可互動元素，所以清單裡的列（背包的格子）沒有 hover 與焦點**（更正，見 Q5 後）。`HitTestUiLayout`（可不限可互動元素，回傳的元素帶 `listItemIndex`）、`EvaluateLayout` 公開 | `UiRuntime.cpp:1213-1219`；`UiValidation.cpp:334-335`；`UiRuntime.hpp:25-33`、`:52-53`、`:131` |
| 文字換行 | `text` Module 有（UAX #14、`maxWidth`）；**`gyo.ui` 不自動換行**（只認 `\n`） | `TextStyle.hpp:77`；`text.zh-Hant.md` TX-4；`ui.zh-Hant.md` 第 4.4 節 |
| 過長 | `text_overflow`：`clip`／`ellipsis`（v3） | `ui-text-overflow-declaration.zh-Hant.md` |
| 元素的顯示與位置由 binding 決定 | **沒有**：`UiElement` 的 `rect` 是固定值，沒有可見性欄位 | `UiDocument.hpp:162-203` |
| tooltip | 沒有 | — |
| 世界座標 → 畫面 | `Camera::WorldToViewport`、`ViewportToWorld2d`（頭頂 UI 用它們） | `Camera.hpp:217`、`:224`；`overhead-ui-declaration.zh-Hant.md` 第 0.2 節 |
| 多語系 | 沒有 | #361 第 1.6 節 |

---

## 3. 別家怎麼做

### 3.1 Bevy（主參考，源碼）

- **找目標是 Engine 的通用機制**：`bevy_picking` 的後端回報 `PointerHits{pointer, picks, order}`（`crates/bevy_picking/src/backend.rs:93-116`），依層（`order`）分組、依深度排序（`hover.rs:226-257`），`build_hover_map` 從最上層往下走，遇到 `should_block_lower` 就停（`hover.rs:265-290`）；`Pickable` 控制擋不擋、能不能 hover（`lib.rs:199-255`）。指標可以是自訂的 `PointerId::Custom`（`pointer.rs:30-39`），也可以直接用 `MeshRayCast`（`mesh_picking/ray_cast/mod.rs:175`）。**為什麼**：一條規則同時解決「UI 擋世界」「玻璃擋門」，後端彼此不必知道。
- **提示與 tooltip 不在核心**：`bevy_ui`、`bevy_ui_widgets`、`bevy_feathers` 都沒有 tooltip 元件或 hover 延遲；只有選用 widget crate 的 `Popover`，給一串候選位置，挑沒被視窗邊裁到（或裁最少）的那個（`crates/bevy_ui_widgets/src/popover.rs:64-92`、`:131-136`、`:228-238`）。**為什麼**：延遲、內容、何時出現是 app 或 widget 庫的規則；位置是共通的機制。
- **世界錨定**：`Camera::world_to_viewport`（`crates/bevy_camera/src/camera.rs:543-583`），在視錐外回錯誤；範例每幀把投影結果寫進 UI 節點的 `top/left`（`examples/3d/blend_modes.rs:324-328`）。核心沒有 billboard 的 3D 文字。
- **文字**：`LineBreak{WordBoundary, AnyCharacter, WordOrCharacter, NoWrap}`（`crates/bevy_text/src/text.rs:1540-1555`）；核心沒有多語系。

### 3.2 Godot（第二家，源碼）

- **tooltip 在引擎（Viewport）**：延遲 `gui/timers/tooltip_delay_sec` 預設 0.5 s（`core/config/project_settings.cpp:1862`）；滑鼠換了控制項或移動超過 5 px 才重新計時，計時器不受時間縮放影響（`scene/main/viewport.cpp:2155-2167`）——暫停或慢動作時 tooltip 照常。文字沿父節點往上找（`viewport.cpp:1585-1616`）；`Control::get_tooltip(pos)` 先問虛擬函式 `_get_tooltip(pos)`（`scene/gui/control.cpp:4641-4648`），一個控制項可以依位置給不同的 tooltip（例：背包格）；`_make_custom_tooltip` 讓遊戲換成自己的面板（`control.cpp:4657-4662`）。位置是游標加偏移，超出右或下邊就翻到另一側，還不行就貼邊（`viewport.cpp:1714-1750`）。
- **世界空間文字是引擎節點**：`Label3D` 有 `billboard`、`no_depth_test`、`fixed_size`（`scene/3d/label_3d.cpp:139-143`），編成材質旗標（`scene/resources/material.cpp:842-843`、`:1242-1248`、`:1341-1352`）。**為什麼**：提示在任何距離、隔著東西都要看得清。
- **FPS 的互動射線是遊戲的事**：游標被抓住（`MOUSE_MODE_CAPTURED`）時，Viewport 內建的物理 picking 直接跳過（`viewport.cpp:793-795`）；遊戲用 `RayCast3D`（`scene/3d/physics/ray_cast_3d.cpp:206-250`）。
- **多語系在引擎**：`tr()`／`atr()` 經 `TranslationServer`（`core/object/object.cpp:1799-1806`、`scene/main/node.h:834-836`），語言換了 Label 自動重譯（`scene/gui/label.cpp:800-801`）。

### 3.3 Source SDK 2013、Doom 3（本機鏡像缺檔，未確認）

本機的 `source-sdk-2013-files` 只有怪物研究抓的 6 個檔（`SOURCE.txt`），`doom3-files` 只有 5 個；這個題目要的 `player.cpp`、`hud_hintdisplay.cpp`、`Player.cpp` 等都不在。以下全部〔知〕：

- Source：`CBasePlayer::FindUseEntity` 在伺服器沿視線打 trace，打不到再在前方的錐形裡挑點積最大的（小東西不用瞄得很準）；候選依 `ObjectCaps()` 的旗標過濾。提示由伺服器送 `HintText` 使用者訊息（只帶 `#token`），Client 的 `CHudHintDisplay` 用本地化表翻譯、把 `%+use%` 換成玩家目前綁定的鍵——**伺服器只送 token，語言與按鍵綁定在 Client**。
- 源碼裡看得到的一小段：Server→Client 的文字目的地 `HUD_PRINTNOTIFY/CONSOLE/TALK/CENTER`（`src/game/shared/shareddefs.h:127-130`）、通用的 `USE_TYPE`（`shareddefs.h:557-562`）。
- Doom 3：NPC 有 `talkState_t`（`neo/game/ai/AI.h:85-90`），由實體資料決定（`AI.cpp:735-744`），死了或藏起來時覆寫（`AI.cpp:3590-3598`）——**目標只露一個可查的狀態，玩家那一側挑游標與提示**。玩家的 `UpdateFocus`、世界空間 GUI 的命中、`inv_name` 〔知〕。

要補源碼得下載上面列的檔案（約 10 個），需要使用者同意；本研究的結論不靠它們（第 7 節）。

### 3.4 撤離射擊類的設計概念（〔知〕，只取概念）

- 塔科夫一類：準心對到地上的物品時在準心附近顯示短名字；部分物品要先「檢視」才知道是什麼；開別人的容器逐件搜；背包裡 hover 顯示名字，另有「檢視」視窗看說明、重量、價值〔知，未確認；背包研究第 11 節已記 wiki 擋自動讀取〕。
- 共同點：**互動提示固定在準心附近**（讀的位置不跳）；**物品資訊分兩層**：瞄準或 hover 時的短資訊、主動打開的詳細面板。

### 3.5 比較

| 項目 | Bevy | Godot | Source〔知〕 | GYO 現況 |
|---|---|---|---|---|
| 找目標 | picking（Engine）或 `MeshRayCast` | `RayCast3D`（Engine 的基本件），挑誰是遊戲的 | 伺服器 trace＋錐形（SDK） | `CastRay`（Engine）＋`FindInteraction`（遊戲） |
| 多個目標 | 層→深度→`should_block_lower` | 第一個命中＋mask | 錐形裡點積最大 | 第一個 collider 決定 |
| 提示文字 | app | 遊戲＋`tr()` | 伺服器送 token、Client 翻譯並換按鍵 | 遊戲的 System 寫死日文 |
| 擺放 | UI 節點照投影擺 | `Label3D` 或投影 | 畫面固定的 HUD 元素 | 準心下方固定 |
| tooltip | 只有位置（選用 widget） | 整套在引擎 | — | 沒有 |
| 多語系 | 無 | 引擎 | SDK 的本地化 | 無（line ID 約定已定） |

**共同點**：引擎給「射線與排序」「世界→畫面」「排字」；**「什麼可以互動、提示寫什麼、讀條、何時顯示」在每一家都是遊戲或內容**。只有 tooltip 有分歧：Godot 放引擎、Bevy 只給位置。

---

## 4. 設計分析

### 4.1 資料從哪裡來

| 顯示的東西 | 來源 | 經網路？ | 進 `rulesDigest`？ | 現況 |
|---|---|---|---|---|
| 門開著還是關著 | `DoorState`（Match 權威） | 是（複製） | 否（狀態） | 有 |
| 門上鎖、要哪種鑰匙 | 之後：門的狀態加一欄（Match 權威） | 是 | 鎖的種類若是 scene 資料，照 scene 的比對 | 沒有（門卡第 191 行「之後（背包）」） |
| 「我有沒有鑰匙」 | Client 用和 Match 同一個函式看**自己的樹**（自己的件 Client 都有） | 否（自己算） | — | 沒有 |
| 物品名字、說明 | `item.json` 的文字欄位（Q3） | 否（兩端各有一份檔） | **是**（文字算規則，Q3） | 沒有（用 id 代替） |
| 稀有度的顏色、圖示 | `item.json` 的視覺欄位（Q3） | 否（兩端各有一份檔） | 否（視覺表現，同 `ground.color`） | 沒有 |
| 物品的重量、價值、最大耐久 | 規則用到的值放 `item.json`（I5 重量、交易價值） | 否（兩端各有一份，經 digest 比對） | 是 | 沒有 |
| 疊數 | `Stack`（地上的誰都看得到、容器裡的只給自己） | 是（私人資料） | 否 | 有 |
| 目前耐久、彈匣剩幾發 | 實體的私人 component（同 `Magazine`） | 是，只給看得到的人 | 否 | `Magazine` 有；地上的槍看不到（2.4） |
| 放不放得下 | `PlanPickup`（Client 用同一個函式算） | 否 | — | 有（`GroundView.cpp:67`） |
| 出發門人數 | `DeployState`（Match 權威） | 是 | 否 | 有 |
| 讀條（翻找、長按開門） | 之後：見 4.2.5 | 開始的時刻要送 | 時間長度是規則 | 沒有 |

**結構**（Q3 使用者已定：物品是一份種類的資料庫，檔案合在一起，取用顯示是另一回事）：

```text
地上那盒釘子＝實體 #812
├─ Item{definition: 3}   ← 指向「釘子」這一種
├─ Stack{60}             ← 這一件自己的狀態（Match 權威，經網路送）
└─ OnGround{位置, 朝向}

「釘子」這一種（definition 3）＝ items/nail_ammo/item.json，一份紀錄
├─ 規則：slots、stack、ammo、container、ground.size、（之後）重量、價值、效果、標籤 …  → 進 digest
├─ 文字：名字、說明（算規則）                                                    → 進 digest
└─ 視覺表現：ground.color、稀有度的顏色、圖示 …                                    → 不進 digest
   整個檔是 Client 與 Match 共用的同一份內容（Q3）
```

- 種類的資料一種一份、不掛到每個實體上（地上一千件就要存與送一千份，Match 也用不到說明）；實體只指向它（Bevy 的 `Mesh3d(Handle<Mesh>)` 同一種形）。每一件不同的才是實體的 component。
- 畫面從實體出發組資料：Frame World 已經這樣做，把名字、數量、放不放得下組好掛回同一個實體（`ShownGroundItem`，`GroundView.cpp:79-93`）。
- **進不進 digest**（Q3）：規則與文字改了就重算，視覺表現改了不重算。判準（使用者）：**文字是讓人看懂參數的，描述不一致會讓人誤會**，所以文字跟著規則走；視覺表現不承載參數的意思。文字算規則，是為了不讓兩端的描述不一致：效果改了、Match 的說明也改了，Client 卻還是舊說明，玩家不知道該以哪個為準。顏色、圖示只是畫面，不影響判定也不影響玩家對規則的理解，不進。hash 的是解析出來的每個欄位的值、不是檔案的位元組（`ContentHash.hpp:3-5`），只改縮排不算變（卡片照現有原則判）。
- **現況已符合**：物品的 `ground.color`、門的顏色、場景設施的顏色現在都不進 digest，各有測試守（`RuleLayerTests.cpp:243`、`DoorTests.cpp:183`、`SafehouseTests.cpp:479-482`），不用改。
- **程式裡的分法**（卡片建議，交卡 1 照源碼定）：同一個檔讀成兩個型別——進 digest 的（規則與文字，整個 hash）與不進的（視覺表現）。欄位放進哪個型別就決定進不進，不必逐欄記得要不要寫進 `HashValue`；現在 `ground.color` 是在 `ItemDefinition` 裡、靠 `HashValue` 跳過它（`ContentHash.cpp:80-81`），規則的欄位忘了 hash 時兩端會無聲地不一致。
- **多語系的例外**：第二種語言來時抽出的各語言文字表（例 `text/ja.json`）不進 digest：每個玩家的語言可能不同，進了就不能同場；它只有 Client 讀、Match 不載入。`item.json` 裡留的 line ID 與原文照常進 digest。同一種語言的翻譯版本不一致時，會回到「描述不一致」的問題——到時再定怎麼比（例：每種語言的表各一個 hash，同語言才比），本卡不定。
- 介面的字（「{key} 拾う」）屬於動作、不屬於物品，放 `ui/`；只有某種物品專屬的動作（例：藥品的「飲む」）才寫在那種物品的紀錄裡。

### 4.2 誰判「準心對到什麼」

#### 4.2.1 兩條路保留，職責寫清楚（卡片判）

- **焦點**（`InteractionFocus`）回答「按 E 會發生什麼」：提示的動作行、物品資訊卡都用它。理由：提示說「開ける」而按下去沒反應，是最壞的情況；它和 Match 用同一個函式（#361 Q1 (a) 讓 Match 自己打射線），所以提示和結果只差「最多晚一步的身體姿勢」（門卡 13.2 S1 已接受的代價）。
- **瞄準**（`AimedAt`）回答「我看著誰」：只給名字一類、不能操作的標籤，範圍不限。
- 不合併成一條：合併的話，要嘛名字被限在 2 m 內，要嘛提示改成看畫面的姿勢、和 Match 不一致。Bevy 也是讓不同用途各自取射線結果（picking 與直接的 `MeshRayCast` 並存，3.1）。

#### 4.2.2 多個目標

焦點只有一個：第一個碰到的 collider 決定（`Interaction.cpp:37-41`）。地上幾件疊在一起時，最近的那件是焦點，轉一下視角換下一件——不需要另寫優先序。Source 的錐形補救（〔知〕）是為了小東西好瞄；GYO 地上物品的 collider 是物品定義的盒子（`ItemDefinition.hpp:33-41`），小東西難瞄時先調盒子大小（資料），不加錐形（要加就是改 `FindInteraction`，兩端同改，屬規則）。

#### 4.2.3 可見性不另寫（卡片判）

顯示層只讀 Client World 裡有的實體與 component；看不到的東西 Match 不送（2.4），畫面不可能顯示。所以顯示層**不寫**「別人容器裡的不顯示」這種規則，否則會有兩份可見性規則、改一份忘一份。翻找（I4-search）上線後，翻出的件被送到搜的人那裡，畫面自然出現。

#### 4.2.4 「能不能」用 Match 的函式（卡片判）

| 顯示 | 函式 | 出處 |
|---|---|---|
| 地上物品放不放得下 | `PlanPickup` | `GroundView.cpp:67` |
| 背包裡這件能不能搬到那格 | I4-move 的「碰得到」與漏斗的檢查（`ItemRefusal` 的順序） | I4-move 宣告第 4.3 節、第 16 行 |
| 搜的人能不能拿 | I4-search 的「已翻出」 | I4 統合 S12 |
| 有沒有鑰匙 | 之後鑰匙批的函式 | — |

畫面先用同一個函式算出「會被拒」，拖放時就能預先顯示原因；Match 的結果（`ItemRequestResult`）回來再以它為準。不預測位置（I4 統合 P4：搬動不預測）。

#### 4.2.5 讀條（交 I4-search 與之後的長按）

翻找的狀態現在只在 Match（I4 統合第 86 行）。要顯示進度，推薦 Match 送「開始的步」給搜的人（私人資料），Client 用規則的時間長度自己算進度：一次送、不必每步送進度值，和 `DeployState` 一樣是狀態而非動畫。這是 I4-search 的 wire 形狀，由那張卡定；本研究只記建議。

### 4.3 顯示放哪裡、怎麼排

#### 4.3.1 互動提示與物品資訊：準心下方的「焦點卡」

- 位置：現在提示的位置（準心下方 60 px，`ClientWorld.cpp:3627`），擴成一塊：第一行動作（「[E] 拾う」），下面 0～2 行資訊（名字×數量、稀有度的顏色；門的「施錠されている」）。
- 理由：讀的位置固定，眼睛不必離開準心；FPS 的慣例（3.4、3.3 Source〔知〕）；一次只有一個焦點，不會擠。世界空間的標籤要處理遮擋、畫面外、縮放（頭頂 UI 已做過，`Overhead.cpp:68-90`），對「一次一個、就在準心上」的東西是多出來的成本。
- 世界空間的標籤留給不是焦點的東西：玩家名字（已有）、怪物血條（之後）、撤離點的方向標記（之後，S2）。
- 這是設計選擇，交 Q2。

#### 4.3.2 時機（卡片判）

- **動作行**：焦點一換就換、焦點沒了就消失，不停留。理由：停留期間按 E 不會有事（Match 照當下的視線判），提示與結果會不一致。頭頂名字的停留＋淡出（`present/Overhead.hpp:28-30`）適用於名字，因為名字不能操作。
- **資訊行**：跟動作行一起（同一個焦點）。
- 邊緣抖動（準心在兩件之間來回）：不加延遲；換目標的那一幀整塊換掉，不會出現舊名字配新動作（`ApplyDoors` 已經在換目標時清字，`InteractionView.cpp:149-153`）。
- 數值（字級、行距、顏色、tooltip 延遲）放 `ui/` 的呈現檔，同 `overhead.json`。

#### 4.3.3 背包裡的物品資訊（I4-ui）

- hover 延遲：Godot 預設 0.5 s，游標換格或移動超過 5 px 才重新計時（3.2）。延遲值是作者的（放呈現檔），重新計時的判法照 Godot。
- 計時用真實時間（Godot 的計時器不受時間縮放，`viewport.cpp:2165`）：背包可能在暫停或慢動作時開著。
- 位置：格子旁邊，放不下就翻到另一側（Godot `viewport.cpp:1714-1750`、Bevy `Popover` 同一個做法）。
- ~~鍵盤或手把選到一格時，不等延遲直接顯示（hover＝焦點的那條路已經在 `gyo.ui` 裡，`UiRuntime.cpp:1218`）。~~（更正：清單裡的格子拿不到焦點，鍵盤選不到格子；I4-ui 先只做游標 hover，見 Q5 後的更正。）
- 只有一層 hover tooltip，資訊全放在裡面；不做詳細面板（Q4 A，簡化版）。說明用寫資料的約定控制在一兩行，超過就換行，最多幾行由版面設定決定。

#### 4.3.4 文字長度與多語系（卡片照 #361 Q4、Q6 判）

- **樣板，不串接**：現在是 `"[E] 拾う " + name + " ×" + count`（`GroundView.cpp:40-41`），日文以外的語序會錯。改成每個提示一條 line ID＋樣板文字，例：`{"line": "prompt.pickup", "text": "{key} 拾う"}`、`{"line": "info.item_count", "text": "{name} ×{count}"}`。佔位符由遊戲填。
- **按鍵標籤**：樣板裡寫 `{key}`，現在由遊戲填「E」；action map（#361 Q6）來了改填綁定的鍵。Source 也是這樣在 Client 換 `%+use%`（3.3〔知〕）。
- **長名字**：一行的放 `ellipsis`（`text_overflow` 已有）；說明文字要換行（`gyo.ui` 缺，Q5；HUD 那條路的 `TextPicture` 可以直接給 `maxWidth`，`TextStyle.hpp:77`）。
- **字串表**：等第二種語言再做（#361 Q4）；現在 line ID 和文字寫在同一個檔，之後抽成表時只換讀法。

### 4.4 分層：Engine 的機制 vs 遊戲的內容與規則

前提欄：「只有 Engine 做得到」才放 Engine。

| 項目 | 層 | 只有 Engine 做得到？ | 現況 |
|---|---|---|---|
| 射線、碰撞查詢 | Engine（`physics_3d`） | 是 | 有 |
| 世界座標 → 畫面 | Engine（`camera`） | 是 | 有 |
| 排字、換行、省略號 | Engine（`text`、`ui`） | 是 | `text` 有換行；`gyo.ui` 沒有換行 |
| UI 文件、binding、hover＝焦點 | Engine（`ui`、`world_ui`） | 是 | 有，但只給可互動元素；清單裡的列沒有（更正） |
| 游標下是哪一個元素（含清單的第幾列） | Engine（`ui` 的 `EvaluateLayout`＋`HitTestUiLayout`） | 是 | 有（公開函式；runtime 不記住非可互動元素的 hover） |
| 元素的顯示與位置由 binding 決定 | Engine（`ui`） | 是（作者改不了文件的形；繞開就是在遊戲重寫一套 UI） | **沒有** |
| 可見性 | Engine（net 的 `PeerVisibility`）＋遊戲填 | 機制是 | 有 |
| 「可互動」、目標的種類、距離 | 遊戲 | 否 | 有 |
| 提示的樣板、物品的顯示資料 | 遊戲（資料） | 否 | 沒有（寫死） |
| 焦點卡的組合（哪幾行、什麼顏色） | 遊戲 | 否 | 部分 |
| tooltip 的延遲、內容、何時出現 | 遊戲（Bevy）／引擎（Godot） | 否：用上面兩個機制，作者自己組得出來 | 沒有 |
| 多語系字串表 | 先遊戲（#361 Q4） | 第二個產品也要時再看 | 沒有 |
| 讀條 | 遊戲 | 否 | 沒有 |

**偏離 Bevy 的地方**：無。Q5 若選 B（照 Godot 做整套 tooltip），就是偏離 Bevy：衝突點是「延遲與跟隨」變成 Engine 的規則，作者要別的行為（例：手把不等延遲、檢視鍵才開）得關掉再自己寫；膠水約一個 `world_ui` 的 System（計時、位置）加文件格式的 tooltip 欄位。

### 4.5 物品的標籤與效果（方向，使用者 2026-12-09）

**使用者原話**（本卡會話）：「另外這個item可能還會有tag，用於管理這個item可以有什麼效果。例如：可以恢復HP；可以是裝備，穿戴後+50防禦，30%移動速度。這樣的效果。你看如何？」；卡片回覆「標籤與效果分兩層」與「說明的數值從效果資料產生」後：「好，記進文件」。

**方向（記下、不在本卡定形狀）**：物品紀錄（`item.json`）帶資料決定它有什麼效果，分兩層：

| | 是什麼 | 例 | 用途 |
|---|---|---|---|
| **標籤**（tag） | 沒有數字的分類 | `medical`、`armor`、`heavy`、`key` | 查詢與條件：背包排序與篩選、「奔跑中不能用醫療品」、商人只收某類、戰利品表出某類 |
| **效果**（effect） | 種類＋數值；每種由遊戲的程式解讀 | 使用時 `{ "kind": "heal", "amount": 30 }`；穿戴時 `{ "stat": "defense", "add": 50 }`、`{ "stat": "move_speed", "permille": 300 }` | 使用時發生一次（`use`）；穿戴期間常駐（`equip`） |

- 「+50 防禦」帶數值，所以是效果、不是標籤。
- **接已有的決定**：物品統合 S10「只放基礎值、讀的地方經取最終值的函式、修正值另排一批」（`inventory-integration-declaration.zh-Hant.md:74`）——`equip` 是那一批的修正值來源之一。效果的種類與技能研究 #374 第 1.2 節共用：恢復 HP＝(E1) 瞬時、穿戴加成＝(E3) 常駐修飾、喝藥後幾秒加速＝(E2) 有時效的修飾；疊加照 #374 第 4.2 節推薦的 (S1) 加總式（順序無關）。物品、技能、場地是同一套效果與修飾的不同來源，不長兩套。
- **層**：全部是遊戲層，Engine 不加（同 #374 第 6 節）。
- **同步**：寫在 `item.json`，效果與標籤是規則，照 Q3 A′ 進 digest；穿戴的加成由「誰穿了什麼」算出、不另外送；有時效的效果才要送結束的步（#374 第 3.2 節）。
- **別家**：Unreal GAS 用 GameplayTag 做分類與條件、數值放在 GameplayEffect；Lyra 的物品用 fragment 帶各自的資料〔知，本機無源碼〕。
- **形狀何時定**：修正值那一批（S10 的「另排一批」）與技能線一起定；#374 停在研究（HANDOFF `-skill-cutscene-research-held`）。本卡只記方向。
- **未確認的讀法**：「30% 移動速度」卡片讀成「+30%」；若是「變成原本的 30%」，資料要能寫乘法，會影響疊加公式的選擇——在修正值那一批確認。

**顯示的規則（卡片照此判，本卡範圍）**：tooltip 上的數值文字（「防禦 +50」「移動速度 +30%」）**從效果資料配每種 stat 的樣板（line ID）產生**，不手寫在說明裡；手寫的說明只放敘事（「舊軍用急救包」）。理由：數值改了而說明沒改，畫面會說謊；資料只有一份。

---

## 5. 要使用者決定的問題（2026-12-09 全部定完）

### Q1　地上物品的資訊在多遠顯示（**已定：A**）

| | 選項 | 取捨 |
|---|---|---|
| **A** | 只在交互範圍內（地上物品 2.0 m），和提示同一個焦點 | 一條判定、提示和資訊不會不一致；遠處的東西要走近才知道是什麼（撤離射擊的「搜刮」感）。不會出現「遠處一堆名字」 |
| B | 範圍外也顯示名字（`AimedAt`，最遠 150 m，停留＋淡出，同頭頂名字） | 遠處就能挑要撿什麼；名字成了「那裡有好東西」的遠距離提醒，試玩已回報同類問題（HANDOFF `-playtest-1130-findings`）；兩條判定要協調 |
| C | 範圍外只顯示「有東西」的小標記，名字要走近 | 介於兩者；多一種標記要設計 |

**建議 A**。證據：第 2.1、4.2.1 節；試玩回報；塔科夫一類〔知〕。

**使用者的決定（2026-12-09，本卡會話）**：原話「A，照建議」。地上物品的資訊只在交互範圍內顯示（地上物品 2.0 m，`ground_item_rules.json` 的 `reach`），和提示用同一個焦點（`InteractionFocus`）。比過的：B 範圍外也顯示名字（`AimedAt`）、C 範圍外只顯示小標記。理由：同上表 A 列。

### Q2　提示與物品資訊放哪（**已定：A**）

| | 選項 | 取捨 |
|---|---|---|
| **A** | 準心下方固定位置的焦點卡（現在提示的位置擴成一塊） | 讀的位置不動；一次一個焦點；現有程式多半能用。看不出資訊屬於哪個東西時，靠「準心就在它上面」 |
| B | 世界空間，貼在物體上（用頭頂 UI 的投影） | 一眼知道是哪個；要處理遮擋、畫面外、縮放、大物件的錨點，近距離時字會蓋住東西 |
| C | 畫面下方中央 | 不擋視線；眼睛要離開準心，戰鬥中難讀 |

**建議 A**。證據：第 4.3.1 節；`ClientWorld.cpp:3627`；Source 的 HUD 提示〔知〕。

**使用者的決定（2026-12-09，本卡會話）**：原話「A，照建議」。準心下方固定位置的焦點卡：第一行動作、下面 0～2 行資訊；世界空間的標籤只給不是焦點的東西（玩家名字、之後的怪物血條、撤離點的方向標記）。比過的：B 世界空間貼在物體上、C 畫面下方中央。理由：同上表 A 列。

### Q3　物品的顯示資料（名字、說明、稀有度顏色）放哪個檔（**已定：A′**）

| | 選項 | 取捨 |
|---|---|---|
| A | 放 `item.json` | 一件物品一個檔；但進 `rulesDigest`，改錯字或改說明就讓舊 Client 和 Match 對不上（`Rules.cpp:326-333`） |
| **B** | 每件物品旁一份呈現檔（例 `items/nail_ammo/look.json`，Client 讀、不進 digest），文字寫成 `{line, text}` | 和商人的資料檔同寫法（`merchant.json`）；規則與呈現分開；物品的檔變成兩個 |
| C | 一張全遊戲的字串表（line ID → 文字），`item.json` 只寫 line ID | 多語系最順；但 #361 Q4 定了「字串表等第二種語言」，現在做是提前；line ID 進 `item.json` 仍然進 digest |

卡片原本建議 B，理由是「進 digest 會讓改錯字對不上」——**這個理由錯了**：digest 算的是解析後的規則值，`ground.color` 已經是同一個檔裡不進 hash 的顯示欄位（第 2.3 節）。A 的缺點因此不成立。

**使用者的決定（2026-12-09，本卡會話）**：原話「我的意思是，這些item其實就是一個類數據庫，取用顯示，是另一回事，文件就是何在一起的。」（「何在一起」應是「合在一起」。）
- **A′**：一種物品一份 `item.json`，規則用的與給人看的欄位合在一起，整個檔是 Client 與 Match 共用的；**規則與文字進 digest、視覺表現不進**；取出來怎麼顯示由畫面那一側決定。使用者補充的原話（依序）：「整個檔都是client和Match共用的。hash也一起算。如果item Edit改了這個檔案，整個hash重算。」→ 卡片列出 Q3-1（門與設施的顏色）後：「不不不，這個「兩端共用的檔，改了就重算」是規則，和物品，顯示沒必要重新弄。」→「不是，我的意思是，規則可以重新算，但是視覺表現沒必要。」→ 卡片問名字與說明算不算視覺表現：「文字描述算規則，這個是為了避免描述問題，例如：我改了效果，但是match改了描述，client沒改，玩家會迷茫，倒是是以什麼為準。」→ 使用者的總結：「簡單來說，文字是為了人能看懂這個參數。如果文字描述不一致，會讓人容易誤會。」文字照 #361 Q4 寫成 `{line, text}`，第二種語言來時把 `text` 抽成字串表、紀錄裡留 line ID。
- **比過的**：A（放 `item.json`，卡片當時以為會進 digest）、B（另一份呈現檔）、C（全遊戲字串表）。
- **理由**：物品是種類的資料庫，一種一份紀錄；顯示是取用的事，不該讓同一種物品的資料散在兩個檔。Client 與 Match 本來就從同一份內容出貨、內容不一致時進不了場，所以「改說明也要兩端一起更新」的代價小，換到「一個檔＝一個內容版本」。

**Q3-1（撤回）門與場景設施的顏色要不要也進 digest**：卡片誤把「整份進 digest」讀成連顏色也進才多出這題；使用者澄清「視覺表現沒必要」重算後，顏色照現狀不進，三處都不用改，這題不存在。

**Q3-2（已定：A）每種物品各一個 hash**

- **使用者原話**（2026-12-09，本卡會話）：「或者暴力一些，如果要做細節，那麼每一個item都有一個hash值。這樣也可以同步判斷，但是數量進不了hash」；卡片列出 A／B／C 後：「A，記進文件」。卡片把「數量進不了hash」讀成「每一件自己的狀態（疊數、耐久、剩幾發）不是內容、不進物品的 hash」，回覆時請使用者指正，使用者未指正。
- **決定 A（兩層）**：每種物品各算一個 hash（`item.json` 裡進 digest 的值：規則與文字）；`rulesDigest` 的物品部分由這些 hash 依 id 順序合成。進場只比總值（wire 上仍是一個數字，和現在一樣）；對不上時才交換每種的 hash，說出是哪一種不一致（現在的 `MismatchKind::Rules` 只說得出「規則不一致」，`PvpWorld.hpp:154`）。
- **範圍**：每種一個 hash、總值由它合成放進卡 1（只在本機算）；「對不上時交換明細」要多一則網路訊息，等有人需要這個診斷時再做。
- **狀態不進**：疊數等是狀態，Match 經網路送；要比對時走 World 的 Summary（`Stack` 有自己的 `HashValue`，`Components.hpp:297`），不是內容的 digest。
- **比過的**：B 每次進場都送每種的 hash（一千種約 8 KB，換到的「哪一種不同」只在對不上時有用）；C 維持一個總值（對不上時說不出是哪一種）。
- **理由**：判斷「能不能玩」一個值就夠；「哪一種不同」是診斷，只在對不上時要。之後內容熱更新、模組、DLC 要知道「哪幾種變了」時，每種的 hash 已經在。成熟做法：Bevy 的 asset processor 每個資產存一個 `hash`，另有把依賴一起算的 `full_hash`（`crates/bevy_asset/src/meta.rs:94-101`），用來判斷哪個資產變了。
- **出處**：本卡會話 2026-12-09。
- **出處**：本卡會話 2026-12-09，經使用者兩次說明後確認（前兩次卡片的回答把「存在哪」和「誰持有」講成要拆檔，被使用者指正）。

### Q4　背包裡的物品資訊用什麼形式（**已定：A**）

| | 選項 | 取捨 |
|---|---|---|
| A | 只有 hover tooltip（格子旁的小框） | 最簡單；說明一長就擋住格子 |
| B | 只有選取後的固定詳細面板（例：畫面右側） | 不擋格子；要多點一下才看得到名字 |
| **C** | 兩層：hover 顯示短資訊（名字、重量、價值），檢視鍵（或右鍵）開詳細面板（說明、耐久、彈藥相容） | 撤離射擊類的做法（3.4〔知〕）；I4-ui 先做 hover 那層，詳細面板等有說明文字與耐久（I6）時做 |

**建議 C**，分兩步。證據：第 3.2、3.4、4.3.3 節。

**使用者的決定（2026-12-09，本卡會話）**：卡片原建議 C（兩層），使用者：「我們不是完整的塔科夫（我們是簡化版）」；卡片改建議 A 後：「可以。」
- **A（一層）**：只有 hover tooltip，內容放名字（稀有度的顏色）、重量、價值、效果的數值（由效果資料產生，第 4.5 節）、一兩行說明；說明用寫資料的約定控制長度，超過換行。延遲、重新計時、翻邊、鍵盤選到直接顯示照第 4.3.3 節。
- **不做**：檢視鍵開的詳細面板；「先檢視才知道是什麼」的機制（3.4 只當參考，不採）。之後真要長說明時再加第二層，不影響這一層。
- **比過的**：B 選取後的固定面板（要多點一下才看得到名字；拖放時游標本來就停在格子上）、C 兩層（對簡化版太多）。
- **理由**：產品是撤離射擊的簡化版，不是完整的塔科夫。

### Q5　tooltip 要不要做成 Engine 機制（**已定：A**）

| | 選項 | 取捨 |
|---|---|---|
| **A** | `gyo.ui` 只補兩個機制缺口：**文字換行**、**元素的顯示與位置可以由 binding 決定**；延遲、內容、跟隨與翻邊由作者用這兩個機制組 | 照 Bevy（核心沒有 tooltip，位置是另外的基本件）；作者不被釘死；動到文件格式（升 v4），上段 |
| B | `gyo.ui` 做整套 tooltip（延遲、跟隨游標、夾在畫面內），照 Godot | 作者最省事；延遲與跟隨變成 Engine 的規則，偏離 Bevy（4.4 末）；文件格式加更多欄位 |
| C | Engine 不動，遊戲層用 HUD 那條路（`TextPicture`＋`Sprite`）畫 tooltip | 最快；背包頁用 `gyo.ui`、tooltip 卻用另一套，命中與排序要遊戲自己對（同 HANDOFF `v8-arch-gyo2-ui-input-set` 選項 B 被否的理由：在遊戲重做 Engine 已有的命中與座標換算） |

**建議 A**。這題是別家分歧（Godot 引擎內、Bevy 不在核心），且要改 `gyo.ui` 的格式，所以交使用者。證據：第 2.5、3.1、3.2、4.4 節。

**使用者的決定（2026-12-09，本卡會話）**：原話「A，照建議」。`gyo.ui` 只補兩個機制：文字換行（接 `text` 的 `maxWidth`）、元素的顯示與位置可以由 binding 決定；tooltip 的延遲、內容、翻邊由作者（I4-ui）用這兩個機制組。比過的：B 照 Godot 做整套 tooltip（偏離 Bevy、延遲與跟隨變成 Engine 的規則）、C Engine 不動、遊戲用 HUD 那條路畫（在遊戲重做 Engine 已有的命中與座標換算）。理由：換行與「位置由資料決定」是任何 UI 都用得到的機制，tooltip 何時、在哪一側出現是遊戲的規則（AGENTS §1-1、§1-10）。

**更正：格子的 hover（2026-12-09，I4-ui 卡指出，卡片查證）**

- **查證**：前提「hover＝焦點已經在 `gyo.ui` 裡」只對可互動元素成立。runtime 的命中只看可互動元素（`HitTestUiLayout(layouts, input.pointerPixels, true)`，`UiRuntime.cpp:1213-1219`）；`button`、`horizontal_slider`、`text_field` 放進清單樣板都會被驗證擋下（「interactive elements are forbidden in list templates」，`UiValidation.cpp:334-335`、`:358-359`、`:400-401`），大廳的房間清單因此改用 ▲▼＋按鈕選列（`game-flow-declaration.zh-Hant.md:225`）。背包的格子放在 `fixed_step_list` 裡，所以**拿不到焦點、沒有 hover，鍵盤也選不到**。本文 2.5、4.3.3、4.4 的寫法，以及卡片在會話裡向使用者說明 Q5 時的背景（「hover 本身已經有」），都錯了（本文已逐處標注；兩個 commit 的行號相同：`29ae9e4b8`、`f977cc4fe`）。
- **還在的機制**：`EvaluateLayout` 與 `HitTestUiLayout` 都是公開函式；`HitTestUiLayout` 不限可互動元素時，回傳游標下最上面的元素，帶 `listItemIndex`（清單的第幾列，`UiRuntime.hpp:25-33`、`:52-54`、`UiRuntime.cpp:966-982`）。遊戲用它就能知道游標在哪一格，命中與座標換算仍是 Engine 的；`client_main.cpp:161-176`（`HitAt`）已用同一組函式（以可互動元素）找游標下的元素。代價：遊戲每幀多算一次版面（`world_ui` 已經算過一次，`UiRootState` 不留版面，`UiRoot.hpp:80-100`）。
- **別家**：Bevy 的 UI 命中不限可互動元件，任何節點預設都會觸發 hover 事件並擋住下層，`Pickable` 只用來改這個行為（`crates/bevy_ui/src/picking_backend.rs:10-11`、`:256-261`）。GYO 把 hover 綁在焦點、只給可互動元素，是和 Bevy 不同的地方。
- **受影響的結論**：
  - **Q4 A（一層 hover tooltip）**：不受影響，形式照舊；但「游標在哪一格」要由 I4-ui 用上面的公開函式自己判，不是 runtime 給的。
  - **4.3.3「鍵盤選到一格直接顯示」**：撤回；格子拿不到焦點。I4-ui 先只做游標 hover。
  - **Q5 A 的兩個機制（換行、顯示與位置由 binding 決定）**：仍然是 tooltip 需要的；「游標在哪一格」靠公開函式可以組出來，所以 A 不缺第三個 Engine 機制也做得成。
  - **Q5 否掉 C 的理由**：原理由是「命中與排序要遊戲自己對，在遊戲重做 Engine 已有的命中與座標換算」。其中「命中」那一半變弱：A 和 C 都要遊戲自己呼叫 `HitTestUiLayout` 找格子，兩者一樣。**「排序與座標換算」那一半仍成立**：A 的小框在同一份 `gyo.ui` 文件裡，和格子同一套座標與先後；C 的小框走 HUD 的 `TextPicture`＋`Sprite`，要把 `gyo.ui` 的版面座標（`UiRootState` 的 viewport、scaleFactor）換到 HUD 畫布、自己對 `world_ui` 與 HUD 的先後、另外排字換行。所以否掉 C 的結論不變，理由收窄成後一半。
- **留下的問題（不在本卡定，交主會話）**：要不要讓 Engine 記住「游標下的元素（含非可互動元素與清單的列）」——照 Bevy，hover 不限可互動元素；做了，遊戲不必每幀多算一次版面，鍵盤選格也有了接點。這是 Engine 的機制，也是和 Bevy 的差距；不做，I4-ui 用公開函式就做得成。卡片的看法：先照公開函式做 I4-ui，等第二個需要「非可互動元素的 hover」的畫面出現（或量到多算版面的代價）再定。

**第 5 節的題目到此全部定完**（Q1 A、Q2 A、Q3 A′、Q3-1 撤回、Q3-2 A、Q4 A、Q5 A，另有第 4.5 節的方向）。

---

## 6. 建議的後續卡

```text
├─ 卡 1｜Opus/high｜上段（item.json 升版）｜互動提示與物品資訊的資料化（焦點卡）  ← Q1、Q2、Q3、Q3-2 已定
├─ 卡 2｜Opus/high｜上段（gyo.ui 格式 v4）｜gyo.ui 文字換行＋binding 決定顯示與位置  ← Q5 A 已定
└─ I4-ui（既有）｜背包的 hover tooltip（一層）  ← Q4 A，用卡 2
   之後跟著各自的批：鎖與鑰匙、讀條（I4-search）、撤離點的標記（S2）、怪物血條（M 線）
```

| 卡 | 範圍 | 不做 | 依賴與先後 | 估時 |
|---|---|---|---|---|
| **卡 1** 互動提示與物品資訊 | `HANDOFF -i2-prompt-text-later` 排定的「UI 批」：提示改成 line ID＋樣板（門、撿起、商人、倉庫、出發門）；`item.json` 加文字與視覺欄位（升版；文字進 digest、視覺不進，Q3 A′）與讀檔；每種物品一個 hash、`rulesDigest` 的物品部分由它合成（Q3-2 A；對不上時交換明細的訊息不做）；焦點卡（動作行＋資訊行，Q1、Q2）；倉庫頁與撿起提示改用顯示名稱；版面數值進 `ui/` 呈現檔；headless 的 Client 測試 | Engine；鎖與鑰匙；讀條；action map | #450 的重構卡與安全屋 E2 都改 `ClientWorld.cpp`：排在它們之後，或動工前互相告知要碰的行 | 1.5～2 天 |
| **卡 2** `gyo.ui` 的兩個機制 | 文字換行（接 `text` 的 `maxWidth`）、元素的顯示與位置由 binding 決定；文件版本 3 → 4；資料契約測試 | tooltip 的延遲與內容（作者） | 和卡 1 可以並行（不碰同一批檔）；在 I4-ui 的 tooltip 之前 | 1～1.5 天 |
| **I4-ui** | 加 hover tooltip（一層，Q4 A）：游標在哪一格由遊戲用 `EvaluateLayout`＋`HitTestUiLayout`（不限可互動元素、讀 `listItemIndex`）判（更正，Q5 後）；名字、重量、價值、效果數值、一兩行說明；延遲與重新計時照 Godot 的判法、位置翻邊照 `Popover`、值放呈現檔；有效果資料時，數值文字由效果資料產生（第 4.5 節） | 詳細面板（Q4 不做） | 卡 2；卡 1 的 `item.json` 顯示欄位 | 併進 I4-ui 原估時（約 +0.5 天） |

---

## 7. 範圍的限界

- Source SDK 與 Doom 3 的互動與提示源碼不在本機（3.3），寫的是〔知〕；結論只靠 Bevy、Godot 的源碼與 GYO 現況。要補驗證得下載約 10 個檔（需使用者同意），不影響 Q1～Q5 的決定。
- 塔科夫一類只憑記憶（3.4）。
- 沒跑任何程式、沒建置；現況全部照 `gyo2` `29ae9e4b8` 的源碼讀出。
- 鎖、鑰匙、撤離點、怪物都還沒有實體，對它們的建議只到「資料從哪來、放哪一層」。
