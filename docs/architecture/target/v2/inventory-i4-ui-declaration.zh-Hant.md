<!-- batch: old-architecture-target-v2 -->
# I4-ui 背包畫面：事前宣告（`v8-arch-gyo2-inventory-i4-ui`）

任務卡 2026-12-09（主會話開卡，使用者說「全部開」）。範圍照 [I4 統合宣告](inventory-i4-integration-declaration.zh-Hant.md)（以下稱「I4 統合」）第 3.2 節 I4-ui 一列，加上研究 #471（[遊戲內的情境資訊顯示](research/ingame-info-display-research.zh-Hant.md)，draft，以下稱「研究」）Q4 A 的一層 hover tooltip。形狀（S4′、S6′、S11、S12、S13）由 I4 統合定，本份不改，要改就照 I4 統合第 4.2 節回去改。

本份只寫 I4-ui 的範圍、怎麼做、怎麼驗。核准前不實作；核准後也先停下，等前置合併（第 8 節）。作者 Opus 5.5／high。

修訂 0（2026-12-09）：初稿。讀的現況：gyo2 `e487f7b13`（含 #450 I4-move、#448 倉庫頁、#432 I4-data）；研究讀 PR #471 的分支 `claude/gyo2-ingame-info-research-fa1065`。

修訂 1（2026-12-09）：卡 1（焦點卡，#473）回覆第 9.3 節，tooltip 的欄位與拒絕原因的 line ID 照 #473 宣告第 3.7 節（`6ab7a0898`，卡 1 核准前可修訂）改寫：第 4.4、4.5 節，第 7 節加一個測試與一個突變，第 8.2 節加 `ui/lines.json`、`present/UiLines`，第 9.2 節加第 14、15 條，第 9.3 節卡 1 一條結案。

修訂 2（2026-12-09）：I4-search（#475 宣告修訂 2，`e0ba99a85`，第 4.2、4.5、4.8 節）回覆第 9.3 節，翻找欄照它改寫：第 4.3 節翻找欄一列、第 4.4 節 `NotRevealed`、第 4.6 節、第 7 節加一個測試列與一個突變、第 8.2 節、第 9.2 節加第 16 條、第 9.3 節 I4-search 一條結案。

修訂 3（2026-12-10）：主會話通知 I4-search Q1 定為 C（HANDOFF `v8-arch-gyo2-1210-475-i4-search-q1-c`）。前提表加一列；第 9.2 節第 16 條改引用定案，加第 17 條（背包開著時不顯示互動提示）；第 8.2 節加焦點卡的提示。

修訂 4（2026-12-10）：卡 1（#473 第 3.8 節，`540771ea0`）指出焦點卡的提示不是 `gyo.ui` 的 canvas，是 HUD 的 `TextPicture` sprite（`ShowHud`，gyo2 `ClientWorld.cpp:1305-1306`，已讀源碼確認）。第 9.2 節第 17 條的做法、第 8.2 節改寫；第 16 條的提示照卡 1 判不加；前提表的兩段提示照卡 1 定案。

修訂 5（2026-12-10）：主會話通知 I4-search Q2 定為 A（HANDOFF `v8-arch-gyo2-1210-475-i4-search-q2-a`）：翻找只在打斷時停，關背包不送請求。第 4.6 節、第 7.1 節、第 8.2 節、第 9.3 節、第 10 節的「Q2 選 B 時送 `StopSearch`」拿掉。

修訂 6（2026-12-10）：Q1 定案（HANDOFF `v8-arch-gyo2-1210-474-i4-ui-q1-picking-module`，gyo2 `7cebae38c`）：方向 A，做成獨立的 picking Module，形狀由「研究卡」指標交互（picking）Module 定；B 不採用。拖放、「游標下是哪一格」、hover 改成「依 picking Module」；本批分成不依賴 picking 的第一段與依賴的第二段，估時、前置、停止條件、測試與突變照分段改。

修訂 7（2026-12-10）：Q2 定為 A（HANDOFF `v8-arch-gyo2-1210-474-i4-ui-q2-a-stash-drag`，gyo2 `3856ce503`）：倉庫頁本批一起改成同一套拖放；倉庫頁的拖放也等 picking，不先做臨時的拖放。「選 B」的分支與估時拿掉。

修訂 8（2026-12-10）：Q3 定為 B（改判；交出時推薦 A。HANDOFF `v8-arch-gyo2-1210-474-i4-ui-q3-b-no-input`，gyo2 `e8e7eef3b`）：背包開著時所有遊戲輸入都停。A 的分支（Controls 的「只通移動」、它的測試與突變）拿掉，第 1 步估時 0.5 → 0.4 天；第 5 節、第 9.1 節的別家對照照查到的更正（「塔科夫、Rust 能走」沒查到，不當慣例）。至此 Q1～Q3 全部定案。

修訂 9（2026-12-10）：主會話通知卡 2 #472 範圍擴大（HANDOFF `v8-arch-gyo2-1210-472-content-size-a`）：`gyo.ui` 的框依內容自動決定大小、加 min／max 上下限、到上限才用「…」截斷，和 v4 一起升版。tooltip 改用自動大小加上限，不用固定框（第 4.5 節）；欄位名以卡 2 修訂後的宣告為準。前置仍是卡 2，動工前核准頁其餘不變。

修訂 10（2026-12-10）：**修訂 9（`0223fbe29`）動工前核准**，含第 9.2 節 17 條；PR 選 A（兩段同一個 PR，第一段不先合）。使用者原話：「格名翻譯一起補上，核准 #474 動工，PR 選 A」（side chat 2026-12-10，主會話核對；HANDOFF `v8-arch-gyo2-1210-approve-474-start`）。補上格名翻譯（使用者已定的補充，不再交核准）：第 4.2、4.4 節、第 7 節加一個測試列與一個突變、第 2 步 0.75 → 0.85 天；加第 9.4 節（後續，不擋動工）。

修訂 11（2026-12-11）：I4-search #475 已合併（gyo2 `58fa26f0a`）。它交給 I4-ui 的兩件：(1) `Searching` 每個玩家都有、`holder == 0`＝沒在搜，第 4.6 節本來就照這個讀，不改；(2) `Revealed` 要不要繼續送到 Client，判在新的第 9.1 節 Q4（推薦 A：不送），要使用者決定（改 I4-search 已合併的 wire 與一條測試的判定）。Q4 選 A 時第 5 步 0.5 → 0.75 天。

修訂 12（2026-12-11）：Q4 定為 A（HANDOFF `v8-arch-gyo2-1211-i4ui-q4-revealed-not-sent`，gyo2 `3ec6e80e5`）：`Revealed` 不送到 Client，codec 一起刪，做在第 5 步。「Q4 選 A 時」的分支改成定案的值：第 5 步 0.75 天、第一段 2.75 天、合計 5 天、停止條件的上限 7.5 天；第 6 節的改判定與 net 協議 hash 的變動改成定案（PR 說明與 dev_log 寫明 hash 變動）；第 0 節、第 4.6 節跟著改。

---

## 0. 結論先講

**遊戲的例子**：撤離中按 Tab，畫面中間打開背包，游標出現。左邊是自己的 7 格（主武器、副武器、口袋 4 格、背包格），中間是背著的背包的 6 格，右邊是正在搜的屍體（翻出來的件才出現，旁邊有「搜索中」）。把口袋的釘子拖到背包的第 3 格放開 → Client 送 `ItemRequest{Move}`；Match 做完、結果複製回來，釘子才從口袋消失、出現在背包。按住 Shift 拖一疊 → 跳出數量框（滑桿，預設一半）→ 確認後送 `Split`。拖到格子外面放開 → 送 `Drop`。游標停在一格上 0.5 秒，旁邊出現小框：名字、數量、一兩行說明（重量、價值、效果數值這幾行等資料有了才出現）。被拒絕時畫面下方一行字說原因（「その枠には入らない」）。再按 Tab 或 Esc 關掉，游標自動回到瞄準。

**結論**：

1. **全部在遊戲層**（`games/object_fps_pvp/src/client/` 新檔＋`ClientWorld.cpp` 只加登記與 Tab 的接線），不改 S11 的 wire、不改 `PlayerInput` 的 Codec、不改漏斗。
2. **要使用者決定的**（第 9.1 節）：Q1～Q4 全部定案。
   - **Q1（定案）**　拖放與「游標下是哪一格」：方向 A，做成獨立的 picking Module（2D 遊戲也能用，不寫死在遊戲或 Engine 的 UI 裡），形狀由 picking 研究卡定；遊戲自己做命中測試（B）不採用。本批的拖放與 hover 都接 picking Module。
   - **Q2（定案 A）**　倉庫頁（#448 的 ▲▼＋按鈕）本批一起改成同一套拖放（同一個畫面元件，右欄是倉庫、讀存檔的樹；加存檔操作「放到指定格」）。倉庫頁的拖放也等 picking，不先做臨時的拖放。
   - **Q3（定案 B）**　背包開著時所有遊戲輸入都停（不能移動、不能射擊），和倉庫頁、商人一致；`present::Controls` 不加新狀態。
   - **Q4（定案 A）**　`Revealed`（I4-search 加的，權威端記「翻給誰哪些件」）不送到 Client，codec 一起刪；Client 沒有讀的人。改 I4-search 已合併的 wire，net 協議 hash 會變。做在第 5 步。
3. **不預測**：照 I4-move 第 4.7 節，物品等 Match 的結果才動；等的時候那格變暗。
4. **分兩段**（第 8 節）：
   - **第一段（不依賴 picking）**：頁與輸入、三欄畫面與 binding、等結果與拒絕文字、翻找欄與進度、背包開著時藏互動提示、tooltip 的純函式與內容、存檔的「放到指定格」。前置：#450 的重構卡、卡 1、卡 2 合併；翻找欄另等 I4-search。
   - **第二段（依賴 picking）**：拖放、Shift 拖的數量框、拖出去丟、拖著的框、tooltip 接上 hover、倉庫頁換成同一套拖放。前置：picking Module 的研究卡定形狀、實作合併。
   - 屍體的案例等 I4-death。
5. 粗估 5 天（第一段 2.75、第二段 2.25；PR 選 A，兩段同一個 PR）；第二段的估時等 picking 的形狀出來再核一次。
6. **動工前核准**：修訂 9 已核准（修訂 10 記錄）；PR 選 A。核准時看的：
   - 第 9.2 節本卡自己判的 17 條（隨本份核准；重點：Tab 不再放開游標、Esc 在背包裡只關背包；開著不暫停；Shift 拖跳數量框；不在 Client 對調；不預測；常體；`ItemLook.color` 當色塊；按 E 不自動開背包；背包開著藏互動提示）。
   - 既有測試只有一處改判定：`ControlsTests` 的 Tab 放開指標（第 6 節，照「改判定的檢證」五點）。修訂 12 的 Q4 定案另加一處：`SearchTests` 的 `[pvp-i4s-public-state]`（第 6 節）。
   - 純淨 Code Review 用 Opus／high（普通功能，照 2026-12-09 的試行），和 I4 統合第 3.2 節的「一律 Fable」不同（第 8 節）。
   - 主會話定：兩段同一個 PR（預設），或 picking 晚很多時第一段先合（第 8 節）。
   - 對齊卡 2（修訂 9）：tooltip 用 `gyo.ui` 的自動大小加上限，不用固定框；前置仍是卡 2。
   - 核准後先停下：第一段等 #450 的重構卡、卡 1、卡 2 合併（翻找欄另等 I4-search）；第二段等 picking 研究卡的形狀與實作。

---

## 1. 現況（讀程式得到的，gyo2 `e487f7b13`）

| 項目 | 現況 | 出處 |
|---|---|---|
| Tab | 現在是「放開／拿回指標」：`Controls::Apply` 裡 `frame.tab` 切換 `captured_`；放開會被 `PauseOnRelease` 當成要暫停 | `present/Controls.cpp:71-76`；`ClientWorld.cpp:674`、`:2097-2101` |
| 暫停的判定 | `pauseAsked = (before && !Captured()) \|\| escape \|\| focusLost`；`PauseOnRelease` 只在 `GamePage::Playing` 跑，所以先換頁、下一幀框出現才放開指標，不會觸發暫停（倉庫頁、商人都是這樣） | `ClientWorld.cpp:674`、`:3451` |
| 框與指標 | 有可輸入、已顯示的 UI root 時 `uiHasPointer`，Controls 放開指標；進 `Playing` 時 `EnterPlaying` 要指標＝框消失就自動交回（`-cursor-return-after-ui`、`-pointer-on-enter` 已做） | `ClientWorld.cpp:633-646`、`:2093-2096`；`Controls.cpp:65-67` |
| 頁 | `GamePage { Loading, Playing, Paused, Leaving, Talk, Shop, Stash }`；出發時關掉 Talk、Shop、Stash | `client/Pages.hpp:24-30` |
| 倉庫頁 | 兩張清單（存檔的「身上」、倉庫），▲▼ 選、預ける／取り出す按鈕；直接改存檔，不經 Match | `ClientWorld.cpp:2293-2440`；`client/Stash.cpp` |
| 物品請求 | `ClientItemRequests`：編號、待結果的請求、最近 16 筆結果（`recent`）；現在只有 G 鍵送 `Drop` | `client/ItemRequestsSent.hpp:28-46`、`.cpp:33-75` |
| S11 | `ItemOp{Move, Split, Drop}`、11 種拒絕；`OutOfReach`＝不在自己的樹裡（不是距離） | `world/ItemRequests.hpp:37-74` |
| 格 | 角色 7 格（`primary`、`secondary`、`pocket_1..4`、`backpack`）；出貨背包 `pack_basic` 6 格（種類 `pack`） | `assets/object_fps_pvp/characters/player/character.json:13-21`；`items/pack_basic/item.json` |
| `gyo.ui` 的指標 | `UiInput` 有按下、按住、放開；按鈕在**按下**時觸發；只有滑桿會「抓住」（`capturedElement`）；指標移到可互動元素上就給它焦點 | `ui/include/engine/ui/UiTypes.hpp:173-188`；`ui/src/UiRuntime.cpp:1213-1282` |
| 清單裡的互動 | `fixed_step_list` 的樣板**禁止可互動元素**；排版結果有 `listItemIndex`，`HitTestUiLayout(..., interactiveOnly=false)` 公開 | `ui/src/UiValidation.cpp:335`、`:359`、`:401`；`UiRuntime.hpp:26-34`、`:52-53` |
| 游標換算 | `world_ui` 把視窗的邏輯像素換成 root 的視窗像素（乘 `scaleFactor`、減 `viewportPosition`），只在 `UpdateUi` 內部做 | `world_ui/src/WorldUiModule.cpp:294-297` |
| `world_ui` 的預設鍵 | Tab／Shift+Tab 是 UI 的焦點前後 | `world_ui/include/engine/world_ui/WorldUiModule.hpp:7-10` |
| 安全屋 | 場地規則 `entry_empty`：World 裡的玩家空手進場；倉庫頁改的是存檔 | `assets/object_fps_pvp/stages/safehouse.json` |

---

## 2. 前提表

| 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|
| Tab 開關背包；開著時游標放開、可拖放 | 使用者（HANDOFF `v8-arch-gyo2-i4-ui-tab-cursor-drag`） | 第 4.1 節；Tab 不再放開指標 |
| UI 框關掉後游標自動交回 | 使用者（`-cursor-return-after-ui`、`-pointer-on-enter` (4)） | 關背包走 `EnterPlaying` 的路 |
| S11 的形狀（Move／Split／Drop、拒絕只說發生什麼） | I4 統合、I4-move | UI 只送這三種；沒有「對調」（第 9.2 節第 7 條） |
| 不預測（M3） | I4-move 第 4.7 節 | 等結果才動，第 4.4 節 |
| 只有一層 hover tooltip、不做詳細面板 | 使用者（研究 Q4 A） | 第 4.5 節 |
| `gyo.ui` 只補換行與 binding 決定顯示、位置；tooltip 的延遲與內容由作者組 | 使用者（研究 Q5 A） | tooltip 用卡 2 的機制；Q1 是另一件事（拖放），不推翻 Q5 |
| 顯示名稱、說明放 `item.json` 並進 digest，顏色不進 | 使用者（研究 Q3 A′） | tooltip 讀卡 1 定的欄位（#473 第 3.7 節） |
| 遊戲介面的 line 全放 `ui/lines.json`，前綴分 `prompt.*`／`item.*`／`refusal.*`；拒絕原因每個 `ItemRefusal` 值一條、`refusal.item.<列舉名 snake_case>`、沒有佔位符、只說發生什麼、沒寫的不顯示並記 `leftOut`；常體、不加句號 | 卡 1（#473 第 3.7 節，核准前可修訂） | 第 4.4 節；拒絕原因的 line 由本批加 |
| tooltip 的數值文字從效果資料產生 | 使用者（研究第 4.5 節「好，記進文件」） | 效果的形狀在修正值批；本批留那幾行的位置 |
| E 開始搜；搜這個背包時再按一次 E 整個撿起，屍體再按 E 不做事；提示：地上的容器搜之前「[E] 調べる」、搜中「[E] 拾う」或「持ちきれない」；屍體搜中「調べている」、不寫鍵（卡 1 #473 第 3.8 節；line 由 I4-search 與卡 1 後合的一方加） | 使用者（I4-search #475 Q1 C，「照建議，選 C，操作上實際和B差不多，但是成本卻低了好多。」；HANDOFF `v8-arch-gyo2-1210-475-i4-search-q1-c`） | 按 E 不自動開背包、背包開著不讀 E 也不顯示提示（第 9.2 節第 16、17 條）；兩段提示本身是焦點卡（卡 1）的 `prompt.*`，本批不畫 |
| 拖放、hover 這一系列做成獨立的 picking Module（2D 也能用），不寫死在遊戲或 Engine 的 UI；參考 web `<a>` 的狀態 | 使用者（HANDOFF `v8-arch-gyo2-1210-picking-module-research`、`-1210-474-i4-ui-q1-picking-module`） | Q1 定案；第二段等 picking；本批不做 picking 本身 |
| 「Engine 只提供機制」；「多家開源都這樣就別頭鐵」 | AGENTS §1-1；使用者（`engine-not-rigid-for-authors`） | Q1 推薦 A |

**Engine 還是作者**：拖放與 hover 的**手勢辨認**（按在哪、移了多少算拖、放在哪）任何 UI 都用得到，Bevy、Godot 都放引擎（第 5 節）——這是 Q1。拖放的**意思**（送哪一種請求、哪格收什麼、畫面怎麼排）是遊戲的，本批做。

---

## 3. 範圍

### 3.1 做

1. 新頁 `GamePage::Inventory`：Playing 時 Tab 開、Tab 或 Esc 關；開著不暫停（World 照跑，單機也一樣）；關上游標自動交回；出發時與自己死亡時關掉。
2. `present::Controls` 拿掉 Tab 放開指標那條（Tab 的意思改成背包，由頁處理）。背包開著時遊戲輸入全停，照現有「框拿著指標就不讀遊戲輸入」的路（Q3 定案 B），Controls 不加狀態。
3. 背包畫面：自己的格、穿戴的容器（沿樹往下，每個容器一區，不寫死層數）、正在搜的 holder（翻出的件與進度，照 I4-search）。
4. 操作 → S11（第二段，接 picking Module）：拖放＝`Move`；Shift＋拖放＝數量框 → `Split`；拖到格外＝`Drop`。
5. 等結果時的顯示、拒絕原因的文字、疊只併了一部分時的「N 個残り」。
6. hover tooltip（研究 Q4 A；純函式與內容在第一段，接上 hover 在第二段）：延遲與重新計時照 Godot、位置翻邊照 Godot／Bevy `Popover`、值放呈現檔；名字與說明讀卡 1 的欄位；重量、價值、效果數值的行留位置（沒有資料就不顯示）。
7. 倉庫頁改用同一個畫面元件與拖放（存檔操作在第一段，拖放在第二段）。
8. 測試、D184 突變、dev_log、物品統合與 I4 統合的實作狀態欄。

### 3.2 不碰

漏斗與規則（I4-move）；S11 的 wire（照 S11）；`PlayerInput` 的 Codec；第三人稱的畫法；詳細面板（Q4）；tooltip 的 Engine 機制（卡 2）；picking Module 本身（研究卡定形狀，另一份實作；第 9.3 節列本批要用的）；物品圖示（沒有美術）；手把與鍵盤操作背包（第 9.2 節第 11 條）；翻找的規則與「能不能從屍體拿」（I4-search）；屍體怎麼來（I4-death）。

---

## 4. 設計

### 4.1 頁與輸入

- **開**：`GamePage::Playing` 時 Tab 按下 → 請求 `GamePage::Inventory`（死了、出發中不開）。框出現的下一幀 Controls 因 `uiHasPointer` 放開指標；`PauseOnRelease` 只在 Playing 跑，不會暫停（同倉庫頁）。
- **關**：Inventory 時 Tab 或 Esc → `GamePage::Playing`；`EnterPlaying` 要指標，框消失那一幀拿回（自動交回）。Esc 在背包裡只關背包，不開暫停。
- **失焦**：背包開著時視窗失焦，背包照開；回來時指標還是框的（不暫停）。
- **`world_ui` 的 Tab**：預設對應會把 Tab 也當成「焦點下一個」。關背包那一幀框就要消失，焦點移動沒有可見的後果；不關掉預設對應（Engine 的預設不動）。
- **Controls 的 Tab**：`Controls.cpp:71-76` 那條拿掉，`ControlsFrame::tab` 不再進 Controls。Tab 放開指標原是 master 的規則，`-pointer-on-enter` (3) 已寫明留給 I4-ui 改。
- **遊戲輸入**（Q3 定案 B）：背包開著時框拿著指標，Controls 照現有的路不讀任何遊戲輸入（移動、視角、射擊、跳、互動、換槍、丟）。開背包＝停下、沒有防備，要先找掩體。所以「邊開背包邊走出 2 公尺」不會發生；翻找照 I4-search Q2 A 只在打斷時停（第 4.6 節）。

### 4.2 畫面

- **一個 canvas `inventory`**（放在 `ui/pvp_game.json`，和倉庫頁同一份文件；版本照卡 2 升過的）。三欄：自己、穿戴的容器、正在搜的 holder；沒穿背包時中欄寫「背包なし」，沒在搜時右欄不顯示。
- **格＝`fixed_step_list` 的一列**（面板＋文字；顏色由 binding 選：空、有、等結果、拖的來源、可放／不可放）。每一區的 binding 由遊戲沿 `ItemIn` 的樹算：holder 的格清單（角色資料的裝備欄、物品的 `container`）逐格填。格的標籤不直接顯示內部格名（`pocket_1`、`backpack`），經 `ui/lines.json` 翻成畫面文字（第 4.4 節的 `slot.*`）。
- **讀哪個 World**：Client 的 Sim World 是 Match 複製來的（自己的容器內容看得到，I4-move 第 4.6 節）；單機是 Solo World。讀法同 `GroundView` 的「放不放得下」（`HeldEntries`）。
- **拖著的東西**（第二段）：一個跟著游標的小框（拖的位置來自 picking Module，畫在卡 2 的「位置由 binding 決定」），拖的時候 tooltip 不顯示。

### 4.3 操作 → 請求（第二段，依 picking Module）

手勢的辨認（游標下是哪個元素、清單的第幾列；拖的開始、門檻、放下、取消）由 picking Module 給，形狀照研究卡的定案；本批只把它的結果翻成 S11 的請求。下表寫的是「意思」，不綁 picking 的事件名。

| 手勢 | 送什麼 | 備註 |
|---|---|---|
| 從格 A 拖到格 B 放開 | `Move{item=A 的件, holder=B 的 holder, slot=B 的格號}` | B 有同種的疊：Match 併；有別的件：Match 回 `SlotTaken`（不在 Client 對調） |
| Shift＋拖到格 B 放開 | 數量框（`horizontal_slider`，1～疊數−1，預設一半，確定／取消；Esc 取消）→ `Split{item, holder, slot, count}` | 不是疊（或疊數 1）時照一般拖放 |
| 拖到三欄以外放開 | `Drop{item}` | 容器連內容一起（S8′） |
| 拖了又放回原格、或沒成為拖（門檻） | 不送 | 門檻與「拖取消」照 picking Module，本批不另設 |
| 翻找欄與自己之間拖放 | 同一套請求：右欄 → 自己的格送 `Move{item, 自己或自己樹裡的容器, slot}`；Shift 拖送 `Split`；拖到格外送 `Drop`；自己 → 右欄送 `Move{item, 正在搜的 holder 或它樹裡已翻出的容器, slot}` | I4-search #475 第 4.2 節：不加新 op，Match 把「碰得到」放寬為「自己的樹，或自己正在搜的 holder 底下且已翻給自己」 |

G 鍵照 I4-move（丟手上那件）；背包開著時不讀 G（4.1）。

### 4.4 等結果、顯示結果

- 送出後，那件的格標「等結果」（變暗），直到該請求的結果到（`ClientItemRequests::pending` 拿掉它）。樹由複製或 Solo 的執行改，畫面每幀照樹重算，不自己搬。
- 被拒絕：畫面下方一行，`ItemRefusal` → line `refusal.item.<列舉名 snake_case>`（例 `refusal.item.slot_taken`「その枠は埋まっている」）。沒有佔位符；line 沒寫就不顯示，記 `leftOut`（照卡 1 的規則）。成功但 `left > 0`：`item.left`「{count} 個残り」。只顯示最近一筆（讀 `ClientItemRequests::recent` 的最後一筆，關掉背包時不清）。
- **格名**：line ID＝`slot.<格名>`（格名照 holder 的資料原樣：角色資料的 `equipment_slots[].name`、物品的 `container[].name`），沒有佔位符；line 沒寫就不顯示標籤、記 `leftOut`（照卡 1 的規則）。現在要的 13 條：`slot.primary`「メイン武器」、`slot.secondary`「サブ武器」、`slot.pocket_1`～`_4`「ポケット 1」～「ポケット 4」、`slot.backpack`「バックパック」、`slot.pack_1`～`_6`「バッグ 1」～「バッグ 6」。比過的：照種類＋序號用樣板（`slot.pocket`「ポケット {n}」）。理由：格名是 holder 資料裡的識別，序號要從名字拆出來＝在遊戲裡解析作者的命名；照卡 1「每個值一條、沒有佔位符」最直接。I6 加護甲、頭盔格時只補 line。
- 這 25 條（`refusal.item.*` 11 條＋`item.left`＋`slot.*` 13 條）由本批加進 `ui/lines.json` 與 `present/UiLines` 的表；文字用卡 1 第 3.7 節的提案，常體、不加句號。卡 1 先改檔名（`ui/prompts.json` → `ui/lines.json`）並把 `ItemText` 搬進 `present/UiLines`，本批排在它之後。
- `NotRevealed`：gyo2 現在沒有這個值（`ItemRequests.hpp:63-76` 只有 11 個），I4-search 加（enum 值 11，#475 第 4.2 節）。照卡 1 的規則由 I4-search 加 `refusal.item.not_revealed`，本批不加；本批的拒絕文字照列舉逐個查表，不寫死 11 個。
- 結果到得比複製早或晚都可以：格子顯示的是樹，「等結果」只看 `pending`。

### 4.5 hover tooltip（研究 Q4 A）

| 項目 | 做法 | 依據 |
|---|---|---|
| 何時出現 | 游標停在有物品的格上（「游標下是哪一格」由 picking Module 給，第二段接上），延遲到了才出現；延遲值放呈現檔（預設 0.5 s） | Godot `gui/timers/tooltip_delay_sec`（`core/config/project_settings.cpp:1862`） |
| 重新計時 | 換了格、或游標移動超過 5 px 才重新計時；用真實時間（暫停、慢動作照常） | Godot `scene/main/viewport.cpp:2155-2167`（研究 3.2） |
| 位置 | 游標＋偏移；超出右或下邊就翻到另一側，還不行就貼邊（翻邊用的框大小是 `gyo.ui` 自動大小算出的實際大小，不是常數） | Godot `viewport.cpp:1714-1750`；Bevy `bevy_ui_widgets/src/popover.rs:64-92`、`:228-238`（研究 3.1） |
| 內容 | 名字：`GameRules.items[Item.definition].name.text`（必填）；疊數或彈數：用 `present/UiLines` 的 `ItemText`（`item.count`「{name} ×{count}」、`item.rounds`「{name}（{rounds}）」，和倉庫頁、焦點卡共用）；說明：`description.text`（選填，沒有就不顯示那行；卡 2 的換行）；重量、價值、效果數值的行：資料沒有就不顯示（I5、修正值批來了接上） | 研究 Q4 A、第 4.5 節；卡 1（#473 第 3.7 節） |
| 大小 | 框依內容自動決定大小（卡 2 #472 的自動大小），寬、高的上限（與下限）放呈現檔；超過上限才由卡 2 用「…」截斷。不用固定框、不在遊戲算字寬。欄位名以卡 2 修訂後的宣告為準 | 卡 2（HANDOFF `v8-arch-gyo2-1210-472-content-size-a`，參考 Bevy `min_height`／`max_width`／`max_height` 與 `ContentSize`） |
| 顏色 | 字色放本批的呈現檔；名字前一個小色塊用 `PresentationContent` 的 `ItemLook.color`（用物品 id 找；沒寫是卡 1 定的中灰）。它是地上模型的顏色，不當字色。**色塊等「gyo.ui 執行期顏色」卡合併後接上**（`gyo.ui` 只有具名色與 `Select`，執行期給不了 RGB；使用者 2026-12-13 選 A，HANDOFF `v8-arch-gyo2-1213-ui-runtime-color-a`）；本卡先不畫，`TooltipOf` 已算好顏色 | 卡 1 的建議；第 9.2 節第 15 條 |
| 拖的時候 | 不顯示 | 拖的框跟著游標，擋住 tooltip 的位置 |

延遲計時、重新計時、翻邊、內容的組字是純函式（`present/` 的新檔，同 `Controls`），在第一段寫好、單元測試直接測；第二段只把 picking 的 hover 結果接進來。

### 4.6 翻找的欄（等 I4-search）

照 I4-search #475 第 4.2、4.5、4.8 節：

- **開關**：右欄跟著自己玩家的 `Searching.holder`：不是 0 才畫，`Searching` 不見就收起來。搜停了以後件還看得到（Match 那份 `Revealed` 還在），但已經拿不到，所以開關只看 `Searching`（`Revealed` 不送到 Client，Q4 定案 A）。
- **畫什麼**：holder 底下 Client 有的件就是翻出的件與自己放進去的件（照一般的複製）；沒翻出的件 Client 上沒有，所以不讀 `Revealed`、不畫佔位。
- **進度**：讀 `Searching{holder, next}`；`per = sim::TicksFor(search.seconds, 一步的長度)`（共通規則，Client 有同一份）。`next != 0`：進度＝clamp((t − (next − per)) ÷ per, 0, 1)，第一件也照這條；`next == 0`：翻完了，進度條收起、「搜索中」不顯示。「還有東西」只看 `next != 0`（剩幾件不送）。
- **t**：Local 用 `ClientView::tick`；Match 用 `ClientView::remoteTick − rttTicks / 2`（`Replication.hpp:1359-1364`，Client 這時能收到的最新 Match 狀態），不用 Sim World 的 tick（預測的時間線比 Match 快）。進度是純函式（輸入 `Searching`、`per`、t），放 `client/InventoryScreen`，單元測試直接測。
- **關背包**：什麼都不送。I4-search Q2 定為 A（HANDOFF `v8-arch-gyo2-1210-475-i4-search-q2-a`）：翻找只在打斷時停（死亡、離開 2 公尺、holder 沒了、搜別的），轉頭、開關背包都照樣翻；沒有 `StopSearch`。背包關著時進度照走，再開時右欄照 `Searching` 畫。
- 屍體的格清單照 S13 的「死者的角色資料」。地上的背包先當案例，屍體等 I4-death。

### 4.7 倉庫頁（Q2 定案 A）

- 倉庫頁＝同一個畫面元件，右欄換成「倉庫」。左、中欄讀存檔的「身上」樹（不是 World 的；安全屋的 World 玩家空手進場，`entry_empty`）。拖放的意思：身上 → 倉庫＝`PutAway`；倉庫 → 身上的某格＝新的存檔操作「放到指定格」（`Stash.cpp` 加一個，放不放得下仍用 `CarriedPlacer` 的檢查）；身上 ↔ 身上＝存檔裡搬。結果文字照現在的 `StashMoveText`。▲▼ 與兩個按鈕拿掉。不經 Match 照舊。存檔操作「放到指定格」在第一段（不依賴 picking），換畫面與拖放在第二段；第二段合併前倉庫頁照現在的 ▲▼。

### 4.8 程式放哪

- 新檔：`client/InventoryScreen.{hpp,cpp}`（頁、binding、手勢 → 請求、結果文字）、`present/InventoryTooltip.{hpp,cpp}`（計時、翻邊、內容組字的純函式）。拖放的手勢不在遊戲寫（picking Module）。
- `ClientWorld.cpp` 只加：登記、Tab 開頁、`ClosesOnDeparture` 加 Inventory。#450 的重構卡也改這個檔，本批排在它之後（第 8 節）。
- `ClientItemRequests` 加一個「UI 要送的 op」佇列（現在只有 `dropAsked`）；送與重送照 I4-move 的同一條路。

---

## 5. 別家對照（路徑相對 `~/Code/GitHome`；Bevy `6a911653f`）

| 問題 | Bevy | Godot | 撤離射擊類〔知〕 | 本份 |
|---|---|---|---|---|
| 拖放的手勢由誰認 | 引擎：`bevy_picking` 的 `PointerDragStart`、`PointerDragDrop`（`crates/bevy_picking/src/events.rs:396`、`:521`），拖的開始在 `:1187` 發出；UI 節點經 picking 拿到 | 引擎：`Control::get_drag_data`／`can_drop_data`／`drop_data`／`set_drag_preview`（`scene/gui/control.h:718-721`），門檻 `gui.drag_threshold`（`scene/main/viewport.cpp:2072`） | — | Q1 |
| 拖放的意思 | app 的 observer | 遊戲覆寫 `_drop_data` | 遊戲 | 遊戲（4.3） |
| tooltip | 核心沒有；`Popover` 只管位置 | 引擎整套 | 格旁小框 | 作者用卡 2 的機制組（研究 Q5 A） |
| 拆疊 | — | — | 塔科夫 Shift＋拖出數量框〔知〕；Minecraft 右鍵拿一半〔知〕 | Shift＋拖出數量框（第 9.2 節第 6 條） |
| 開背包時能不能走 | — | — | 不能：Minecraft（官方 feedback 有人請求開介面時移動、mod open-gui-movement 補上）；ABI 攻略「開地圖或背包時毫無防備，要先找掩體」（GameWith）。能：DayZ（BI 追蹤器 T88591、T162975）。Tarkov、Rust、Delta Force 沒查到 | 不能走（Q3 定案 B） |
| 對調兩格 | — | — | 塔科夫可以〔知〕 | 不做（S11 沒有對調；兩個請求不是原子的） |

撤離射擊類只憑記憶（I4 統合第 2.1 節已記 wiki 擋自動讀取），只取概念。

---

## 6. 判定與比對值

- **不改既有測試的判定**，除了 Tab：`ControlsTests.cpp` 裡「Tab 放開／拿回指標」的案例要改成「Tab 不動指標」——這是使用者改了 Tab 的意思（`-i4-ui-tab-cursor-drag`），照「改判定的檢證」五點寫在實作 PR：①原本守的性質（Tab 能放開指標）②緩的面（Tab 不再放開）③緊的面（背包頁測 Tab 開關）④放開指標的性質仍由 Esc、失焦、框的案例守住 ⑤證據的測試名。
- **（Q4 定案 A，HANDOFF `v8-arch-gyo2-1211-i4ui-q4-revealed-not-sent`）** `SearchTests.cpp` 的 `[pvp-i4s-public-state]` 裡 `CHECK(seesA.Get<PW::Revealed>(a) != nullptr)` 改成 `== nullptr`。改判定的檢證：(1) 原本守的性質：自己的搜尋狀態只送給自己的連線、別人的 Client 沒有；(2) 緩的面：自己的 Client 不再有 `Revealed`；(3) 緊的面：無；(4) 原性質由同一案例的其餘行繼續守（自己的 Client 有 `Searching`、別人的 Client 兩樣都沒有），「翻出的件送到、沒翻出的不送」由 `[pvp-i4s-show-revealed]`、`[pvp-i4s-show-all]` 守；(5) 證據：Client 端沒有讀 `Revealed` 的程式（第 9.1 節 Q4）。`HandInTests.cpp` 的 wire round-trip 拿掉 Revealed 那段（codec 刪了，沒有對象）。net 的協議 hash 會變（少一個複製的元件），這是 Q4 本身的後果；實作 PR 的說明與 dev_log 寫明改前改後的值。
- `StashTests.cpp` 現有的 `PutAway`／`TakeOut` 案例照舊要過（存檔操作不改）；▲▼ 的 action 拿掉，若有測 action id 的案例照上面五點寫。
- **核心 PvP**（`object_fps_pvp_core_script`）：腳本不按 Tab、不開背包；`res` 行與 coverage 行改前改後逐行相同。`rulesDigest` 不變（本批不加規則）；net 的協議 hash 只因 Q4 改變（少複製 `Revealed`），本批其餘不加訊息。

---

## 7. 測試與突變

### 7.1 新測試（本機＋L1 三平台；標籤照檔案原本的）

| 檔 | 測什麼 |
|---|---|
| `tests/object_fps_pvp/ControlsTests.cpp` | Tab 不動指標 |
| `tests/object_fps_pvp/InventoryTooltipTests.cpp`（新） | 延遲到了才出現；換格、移動超過 5 px 重新計時，沒超過不重來；翻右、翻下、兩邊都放不下貼邊；內容（沒有說明、沒有重量資料時那行不出現） |
| `tests/object_fps_pvp/client/InventoryScreenTests.cpp`（新，headless Client、Solo World） | Tab 開、Tab／Esc 關、開著不暫停、關了指標交回；死亡與出發時關；三欄的 binding 照樹（穿背包／沒穿、背包裡有件）；格名經 `slot.*` 翻譯、line 沒寫時標籤空白並記 `leftOut`；等結果的標記；開著時互動提示不顯示、關了回來；拒絕的文字（`ItemRefusal` 的每個值都對到 `ui/lines.json` 裡的 `refusal.item.*`）、`left` 的文字；（以上第一段）／（第二段，接 picking）拖放送 `Move`、Shift 拖送 `Split`（數量）、拖出去送 `Drop`、放回原格與拖取消不送；hover 一格到延遲後 tooltip 出現、拖的時候不出現 |
| 同上（翻找段，I4-search 之後） | 搜地上的背包：右欄跟著 `Searching.holder` 開關（搜停了就收起，即使件還看得到）；右欄只出現翻出的件；右欄 → 自己送 `Move`、自己 → 右欄送 `Move`（holder＝正在搜的）；進度的純函式（第一件、中間、`next == 0`、Local 與 Match 的 t 各一）；`NotRevealed` 的拒絕顯示 `refusal.item.not_revealed`；關背包不送請求、再開時翻找照常（右欄還在、進度往前） |
| `tests/object_fps_pvp/client/StashTests.cpp` | 存檔的「放到指定格」：放得下、格的種類不對、格有件、層數超過 |

### 7.2 突變（D184：只跑相關的）

新突變（ids `pvp-i4u-`，加在 `games/object_fps_pvp/docs/mutations.json`），每個寫明殺它的測試與預期訊息：

| id | 改什麼 | 該被誰抓 |
|---|---|---|
| `pvp-i4u-tab-pauses` | 開背包時暫停 | 開著不暫停 |
| `pvp-i4u-no-return` | 關背包不要指標 | 關了指標交回 |
| `pvp-i4u-move-slot-off`（第二段） | 送的格號差 1 | 拖放送 `Move` |
| `pvp-i4u-split-whole`（第二段） | 數量框的上限是疊數 | `Split` 的數量 |
| `pvp-i4u-drop-inside`（第二段） | 拖到格外不送 `Drop` | 拖出去送 `Drop` |
| `pvp-i4u-predict`（第二段） | 送出時先在畫面上搬 | 等結果的標記、binding 照樹 |
| `pvp-i4u-slot-raw-name` | 格的標籤直接用內部格名、不查 `slot.*` | 格名經 `slot.*` 翻譯 |
| `pvp-i4u-refusal-line` | 列舉名轉 snake_case 時漏掉底線（`slot_taken` → `slottaken`） | 拒絕的文字 |
| `pvp-i4u-search-sim-tick` | Match 時進度用 Sim World 的 tick | 進度的純函式（Match 的 t） |
| `pvp-i4u-tip-no-rearm` | 移動超過 5 px 不重新計時 | `InventoryTooltipTests` |
| `pvp-i4u-tip-no-flip` | 超出右邊不翻 | `InventoryTooltipTests` |
| `pvp-i4u-stash-slot` | 「放到指定格」不查格的種類 | `StashTests` |

改到的既有檔若有既有突變的 `find`，照 D184 一起跑；合併前在背景完整跑一次。

---

## 8. 批次（一條線，預設一個 PR：本 draft PR 接著放實作）

**前置（核准後停下，等主會話通知）**：
- 第一段：#450 的重構卡（純淨 Code Review #1–6、#8、#11，改 `ClientWorld.cpp`）、卡 1（`item.json` 顯示欄位、`ui/lines.json`）、卡 2（`gyo.ui` 換行與 binding 位置）合併；第 5 步另等 I4-search 合併（屍體的案例等 I4-death）。
- 第二段：picking Module（研究卡定形狀、實作合併）。

**PR**：選 A，兩段同一個 PR，第一段不先合（使用者 2026-12-10，HANDOFF `v8-arch-gyo2-1210-approve-474-start`）。比過 B（picking 晚很多時第一段先合，+0.5 天）；之後若 picking 確定拖很久，再提出改 B。

| 步 | 內容 | 模型／檔位 | 估時 |
|---|---|---|---|
| | **第一段（不依賴 picking）** | | |
| 1 | 頁與輸入：`GamePage::Inventory`、Tab／Esc、Controls 拿掉 Tab、開著時遊戲輸入全停（現有的路）、不暫停、指標交回；ControlsTests、InventoryScreenTests 的頁段 | Opus／high | 0.4 天 |
| 2 | 畫面：canvas、三欄的 binding（樹 → 格）、格名翻譯（`slot.*`）、等結果、結果與拒絕文字（`ui/lines.json`）、背包開著藏互動提示 | Opus／high | 0.85 天 |
| 4a | tooltip：計時、翻邊、內容組字的純函式，呈現檔的值 | Opus／high | 0.25 天 |
| 5 | 翻找的欄與進度（I4-search 已合併）；`Revealed` 不送到 Client（Q4 定案 A） | Opus／high | 0.75 天 |
| 6a | 存檔操作「放到指定格」、StashTests | Opus／high | 0.5 天 |
| | 第一段小計 | | 2.75 天 |
| | **第二段（依賴 picking）** | | |
| 3 | 操作：接 picking Module 的結果 → 拖放、Shift 拖的數量框、拖出去丟、拖著的框；`ClientItemRequests` 的 op 佇列 | Opus／high | 0.75 天 |
| 4b | tooltip 接上 picking 的 hover | Opus／high | 0.25 天 |
| 6b | 倉庫頁換成同一個元件與拖放 | Opus／high | 0.5 天 |
| 7 | 突變、核心 PvP 改前改後、設計審查、純淨 Code Review、dev_log、實作狀態欄；L1 三平台（自己 dispatch、`gh run watch --interval 60`、只開一個）；合併前完整突變重跑 | 同左 | 0.75 天 |
| | 第二段小計 | | 2.25 天 |
| | 合計 | | 5 天（PR 選 A：兩段同一個 PR） |

第二段的 0.75＋0.25＋0.5 假設 picking Module 給得出「游標下的元素＋清單的第幾列」「拖的開始、放下（含放在任何元素之外）、取消」「hover」；研究卡的形狀出來後重核，不合就照停止條件 5。

**下段**（UI；讀的資料由 I4-move、I4-search、卡 1 定）。實作 Opus／high；設計審查 Opus／high（第一段完成時、第 7 步各一次，只給程式與本份，看有沒有加守衛、加特例、繞過機制）；純淨 Code Review 用 `pure-code-reviewer`、Opus／high（普通功能，照 2026-12-09 的試行：機制級才用 Fable；起動時以 model 參數指定 opus，報告寫明與實作同模型），prompt 只給 git 範圍。I4 統合第 3.2 節寫的是「純粹 Code Review 一律 Fable」，本份照主會話開卡時的指定，差異寫在這裡。

### 8.1 停止條件

1. 要改 S4′、S6′、S11、S12、S13 的形狀（例：要「對調」、要一種新 op）→ 停，回 I4 統合，交使用者核准。
2. 要動 Engine（`gyo.ui`、`world_ui`、`window`）或 picking Module → 停，交使用者（picking 的形狀是研究卡的，本批不改）。
3. 既有測試要改判定才過（第 6 節列的以外）→ 停，照「改判定的檢證」寫明再交。
4. 核心 PvP 的 `res` 行或 coverage 行改前改後不同 → 停，查原因。
5. 卡 1、卡 2、I4-search、picking 研究卡的定案和本份引用的不合（例：卡 2 的位置 binding 不能跟游標；picking 認不出清單的第幾列）→ 停，交主會話。
6. 任一步超過自己估時的 1.5 倍，或合計超過 7.5 天（5 × 1.5），或單一問題查超過 2 小時 → 停，回報（`time-box-and-decision-gate`）。
7. 需要 Linux 主機的步驟 → 等使用者說可以。

### 8.2 和其他卡碰不碰到同一批檔

- `ClientWorld.cpp`：#450 的重構卡、卡 1、安全屋 E2（#469）都改它。本批排在它們之後，只加登記與 Tab 的接線；新邏輯放新檔。
- `ui/pvp_game.json`：卡 1（倉庫頁顯示名稱）、卡 2（文件版本）會改；本批在它們之後加 canvas。
- `client/ItemRequestsSent.*`：I4-search 不加新 op（#475 第 4.2 節），只在 Match 端放寬碰得到的範圍；I4-search Q2 定為 A，沒有 `StopSearch`，本批關背包不送請求。後合的一方 merge gyo2（不 rebase）。
- `Stash.cpp`：卡 1 改倉庫頁的顯示名稱；本批在卡 1 之後。
- `ClientWorld.cpp` 的 `ShowHud`（焦點卡的提示）：本批只在顯示條件加「背包沒開」（第 9.2 節第 17 條），排在卡 1 之後。
- `ui/lines.json`、`present/UiLines.{hpp,cpp}`：卡 1 建立（改名、搬 `ItemText`）；本批在卡 1 之後加 `refusal.item.*` 與 `item.left`。

---

## 9. 決策點

### 9.1 要使用者決定的

**Q1　拖放與「游標下是哪一格」由誰認——定案**

**定案（2026-12-10）**：方向 A，但做成獨立的 picking Module，形狀由「研究卡」指標交互（picking）Module 定；B 不採用。使用者原話：「picking 這個機能是沒錯了，但是我想的是，吧picking 這個一系列的功能做成module，能讓2D遊戲也可以用，抽象出來，而不是寫死在遊戲或者引擎中，這個應該是一個系列機制，如果超出卡片範圍，就去看一個研究卡。我覺得，web 開發中的 a標籤的狀態，是非常好的參考。」（side chat 2026-12-10，主會話核對；HANDOFF `v8-arch-gyo2-1210-474-i4-ui-q1-picking-module`）。下面是交出時的比較，留作紀錄。

前提：格子要放在 `fixed_step_list` 裡（格數由資料決定），而清單樣板禁止可互動元素（`UiValidation.cpp:335`），所以格子拿不到焦點、也拿不到 hover；`gyo.ui` 也沒有拖放（按鈕在按下時觸發，只有滑桿會「抓住」，`UiRuntime.cpp:1228-1282`）。研究 4.3.3 寫的「hover＝焦點已在 `gyo.ui`」對清單裡的格不成立。

| | 選項 | 取捨 |
|---|---|---|
| **A** | `gyo.ui` 加通用的指標事件：游標下的元素（含清單的第幾列）、拖的開始（按下的元素＋列、移動超過門檻）、放下（放開時游標下的元素＋列）；遊戲只把事件翻成請求 | 照 Bevy（`bevy_picking/src/events.rs:396`、`:521`）與 Godot（`control.h:718-721`、`viewport.cpp:2072`），兩家都在引擎；任何 UI 都用得到（地圖編輯器之後也會要）；要另一份 Engine 工作（上段：`gyo.ui` 的文件格式要能標「可拖、可放」，或放寬清單樣板的規則），最好和卡 2 的 v4 併成一次升版；I4-ui 多等一份 |
| B | Engine 不動；遊戲讀 root 的 `UiRootState::runtime`，每幀 `EvaluateLayout`＋`HitTestUiLayout(..., false)` 找游標下的格，自己認拖的開始與放下 | 不等 Engine；但要在遊戲重做 `world_ui` 內部的游標換算（`WorldUiModule.cpp:294-297`）與「抓住」——研究 Q5 否掉 C 的理由（在遊戲重做 Engine 已有的命中與座標換算）同樣適用；之後別的畫面要拖放時再寫一次，或那時再搬進 Engine（保守的選項通常就留著了） |

交出時推薦 A。理由：兩家成熟方案都把拖放的手勢放在引擎、意思交給遊戲，和 AGENTS §1-1 的分法一致；B 的膠水正是研究 Q5 不要的那種。使用者再抽一層：不放進 `gyo.ui`，做成獨立的 picking Module（卡 2 #472 的 pointer 那一半也拿掉、交給研究卡，HANDOFF `-1210-472-drop-pointer-half`）。

**Q2　倉庫頁（#448）改不改成同一套拖放——定案 A**

**定案（2026-12-10）**：A。使用者原話：「照建議，選 A」（side chat 2026-12-10，主會話核對 transcript，緊接在建議 Q2 選 A 之後；HANDOFF `v8-arch-gyo2-1210-474-i4-ui-q2-a-stash-drag`）。附帶：倉庫頁的拖放也依賴 picking Module，和背包的拖放一起等 picking 研究卡，不先做臨時的拖放（第二段合併前倉庫頁照現在的 ▲▼）。下面是交出時的比較，留作紀錄。

| | 選項 | 取捨 |
|---|---|---|
| **A** | 本批一起改：倉庫頁＝同一個畫面元件（右欄是倉庫），讀存檔的樹；加一個存檔操作「放到指定格」；▲▼ 與按鈕拿掉 | 一套操作（Tab 背包與倉庫一樣）；I4 統合 3.3 已預期共用；少開一個 PR；+1 天，排在卡 1 之後（卡 1 也改倉庫頁） |
| B | 本批不動，元件做成不依賴 World，之後另一批接 | 本批小；有一段時間兩種操作並存；後續批容易被往後排 |
| C | 倉庫頁一直用 ▲▼ | 最省；操作不一致 |

交出時推薦 A。理由：使用者要的是「打開、拖過去」這一套操作，倉庫頁是同一件事換資料來源；元件反正要做，接上存檔只多一個存檔操作。

**Q3　背包開著時能不能走——定案 B（改判）**

**定案（2026-12-10）**：B，背包開著時所有遊戲輸入都停。使用者原話：「我的看法是開著就不能移動，和射擊什麼的。「開背包時毫無防備，要先找掩體」就是來自於此，另外，你射擊瞄準都用鼠標，你如何分辨游標狀態，這個邏輯就不通。」（side chat 2026-12-10，主會話核對 transcript；HANDOFF `v8-arch-gyo2-1210-474-i4-ui-q3-b-no-input`）。交出時推薦 A，被改判；A 寫的「撤離射擊類的慣例〔塔科夫、Rust〕」是記憶、沒查到，不成立。查到的別家：不能走——Minecraft（官方 feedback 有人請求、mod open-gui-movement 補上）、ABI 攻略「開地圖或背包時毫無防備，要先找掩體」（GameWith）；能走——DayZ（BI 追蹤器 T88591、T162975）；Tarkov、Rust、Delta Force 沒查到。下面是交出時的比較，留作紀錄。

| | 選項 | 取捨 |
|---|---|---|
| **A** | WASD 與蹲照常；視角、射擊、跳、互動、換槍、G 不讀 | PvP 裡開背包不會變成站著挨打；（交出時寫「撤離射擊類的慣例〔塔科夫、Rust〕」，是記憶、沒查到，已更正見上）；Controls 多一個「只通移動」的狀態 |
| B | 背包開著時所有遊戲輸入停（現在任何框都是這樣） | 最簡單、和倉庫頁與商人一致；開背包＝停下 |

交出時推薦 A（已改判）。當時的理由：撤離射擊的背包是在戰場上開的（倉庫頁、商人在安全屋）；成本只在 `present::Controls`，`PlayerInput` 不變。這題是手感的取捨、別家只有記憶可查，所以交使用者。

**Q4　`Revealed` 要不要繼續送到 Client——定案 A**

**定案（2026-12-11）**：A，不送。使用者原話：「A，不送」（side chat 2026-12-11，主會話核對 transcript；HANDOFF `v8-arch-gyo2-1211-i4ui-q4-revealed-not-sent`，gyo2 `3ec6e80e5`）。`[pvp-i4s-public-state]` 那一行照第 6 節的「改判定的檢證」改；net 協議 hash 的變動在實作 PR 的說明與 dev_log 寫明。下面是交出時的比較，留作紀錄（I4-search 交來的，2026-12-11）。

現況（gyo2 `ab62079b6`）：
- `Revealed`（每個玩家一份：翻給它的件，每件記當時的最外層 holder，排序的 `(holder, item)` 清單）是權威端的決定資料。Match 用 `ShowPrivate<Revealed>` 只送給自己的連線（`PvpWorld.cpp:1546`、`Search.cpp:193`），每次變動整份重送（`RevealedCodec`，每筆 16 bytes，`Search.cpp:64-80`）。
- Match 決定「誰看得到地上容器裡的哪一件」時讀的是 Match 自己的 `Revealed`（`PvpWorld.cpp:1533-1543`）；這條不受影響。
- Client 端沒有任何程式讀 `Revealed`：`src/client`、`include/object_fps_pvp/client` 只讀 `Searching`（`GroundView.cpp:71`）。I4-ui 的右欄也不讀（第 4.6 節：沒翻出的件 Client 上根本沒有，Client 有的就是翻出的件與自己放進去的件）。
- 清單會隨一場裡搜過的容器變長（holder 被撿走或不再可搜才忘），每翻出一件就整份重送一次。

別家：
- Bevy 生態 bevy_replicon：同步的單位是元件，預設變了就送整個值；集合型的元件可以選 `Diffable`，送差分、補不上時退回整份（`bevy_replicon/src/shared/replication/diff.rs:18-37`、`:319-345`）；看不看得到可以按實體或按元件決定（`visibility.rs:424-435`）。lightyear 也有同樣的 `Diffable`（`lightyear_replication::diffable`，`crates/tests/src/protocol.rs:18`）。兩家都是「Client 要用的才送，大集合才考慮差分」，沒有替沒人讀的資料做差分的例子。
- 塔科夫類：閉源，查不到。記憶裡塔科夫沒搜的格顯示成灰色輪廓加「?」〔知，未確認〕，也就是 Client 知道格被佔、不知道是什麼——和我們的 N1（沒翻出的件整個不送）不同，不能直接對照。

| | 選項 | 取捨 |
|---|---|---|
| **A** | 不送：拿掉 `net.Replicate<Revealed>` 與 `ShowPrivate<Revealed>`，`RevealedCodec` 跟著刪；權威端的 `Revealed` 照舊 | Client 沒有讀的人，送了只是頻寬；「翻出了什麼」Client 從件有沒有送來就知道。改 I4-search 已合併的 wire（少一個複製的元件）；`SearchTests` 的 `[pvp-i4s-public-state]` 裡「自己的 Client 有 `Revealed`」那行要改判定（照「改判定的檢證」五點）；I4-search 的 wire round-trip 測試與相關突變跟著拿掉 Revealed 那段 |
| B | 照舊送整份 | 不動已合併的東西；頻寬隨搜過的容器數變大，換來的是沒人讀的資料 |
| C | 改成差分（bevy_replicon 的 `Diffable` 那種） | 要在 Engine 的複製機制加差分（上段工作）；為一個沒人讀的元件做，不划算 |

**推薦 A**。理由：別家的做法都是「Client 用得到才送」；我們的 Client 現在、I4-ui 之後都不讀它，「翻出了什麼」已經由件本身的複製表達（Match 讀自己的 `Revealed` 決定送哪些件）。之後若 Client 要顯示「這個容器搜過了」之類，再看那時要的是什麼（每個 holder 一個旗標，還是整份），不先為它送整份。
- 做在哪：本批第 5 步（翻找欄）一起做，+0.25 天（已計入第 8 節）；改的是 `Search.cpp`、`PvpWorld.cpp`、`SearchTests.cpp`、`HandInTests.cpp` 與 `mutations.json` 的 I4-search 段。
- 選 B 或 C：本批不動；C 要另開 Engine 的卡。

### 9.2 本卡自己判的（隨本份核准）

1. Tab 不再放開指標（`-pointer-on-enter` (3) 已留給 I4-ui）；Esc 在背包裡只關背包。
2. 背包是新的一頁 `GamePage::Inventory`（同倉庫頁的做法），不是疊在 Playing 上的框；出發時與自己死亡時關掉。
3. 背包開著不暫停，單機也不暫停（World 照跑，同倉庫頁）。
4. 三欄；穿戴的容器沿樹往下，每個容器一區（現在的資料只有一層：背包不能進背包），不寫死層數。
5. 拖放的意思只有 S11 的三種；拖回原格、移動不到門檻不送。
6. 拆疊：Shift＋拖 → 數量框（`gyo.ui` 已有的 `horizontal_slider`，預設一半）。比過的：Shift＋拖直接拆一半（不能選數量）、右鍵拖拿一半〔Minecraft，知〕。理由：子彈的疊常要拿特定數量。
7. 不在 Client 對調兩格（放到有別的件的格＝Match 回 `SlotTaken`，顯示原因）。對調要兩個請求、不是原子的；真要對調得改 S11（I4 統合），本批不提。
8. 不預測：等結果時變暗，畫面照樹。
9. 拒絕原因只顯示最近一筆，一行；文字格式照卡 1 的 line ID＋樣板。
10. tooltip：延遲預設 0.5 s、5 px 重新計時、真實時間、翻邊，值放呈現檔；拖的時候不顯示。
11. 手把與鍵盤操作背包不做（清單裡的格拿不到焦點；picking 研究卡的範圍含手把虛擬游標與焦點的分工，出來後再看）。
12. 物品用文字顯示（顯示名稱＋數量），沒有圖示（沒有美術）。
13. Tab 在安全屋也開背包，顯示 World 的樹（安全屋空手進場，所以多半是空的）；存檔的「身上」在倉庫頁看（Q2）。
14. 介面文字用常體、不加句號，照卡 1。比過的：改成敬體（卡 1 的 `prompt.*` 也要一起改）。理由：卡 1 已寫的全是常體，跟著它就不必改別人的檔；撤離射擊的介面短句常體也不突兀。初稿第 0 節的例子是敬體，已改。
15. `ItemLook.color` 當名字前的色塊，不當字色。比過的：不用（只有文字）、當字色（中灰或深色會看不清）。理由：沒有圖示時色塊是唯一能一眼分辨物品的東西，又和地上模型的顏色一致；字色要保證讀得清，放本批的呈現檔。
16. 按 E 開始搜時不自動打開背包，要看內容按 Tab。比過的：自動打開。理由：背包開著時不讀 E（第 4.1 節），自動打開會讓 I4-search Q1 C（已定）的「搜這個背包時再按一次 E 整個撿起」按不到。「Tab で中身を見る」這類提示不加（卡 1 判：焦點卡的動作行只放「這時按互動鍵會發生什麼」，Tab 不管看著什麼都開背包，不是對焦點的互動）。
17. 背包開著時不顯示互動提示（「調べる」「拾う」）。比過的：照常顯示。理由：背包開著時不讀 E，提示「拾う」卻按不到，會誤導；關背包那一幀提示回來，正在搜的背包就顯示「拾う」。做法：焦點卡的提示是 HUD 的 `TextPicture` sprite，在 `ShowHud` 畫，現在的條件是「有身體、而且沒有狀態字」（`ClientWorld.cpp:1306`）；本批在這個條件加一項「背包沒開」，不改焦點卡選哪一段提示的判斷。

### 9.3 要轉給其他卡的（主會話轉）

- **給卡 2**：「位置由 binding 決定」要能每幀跟著游標（拖的框、tooltip 用）；翻邊要讀得到框自動大小算出的實際大小（遊戲用它判斷超不超出邊）。指標事件那一半已從卡 2 拿掉、交 picking 研究卡。
- **給 picking 研究卡**（本批第二段要用的，給它當一個使用案例，不是指定形狀）：(1) 清單（`fixed_step_list`）裡的列也要認得出「游標下是哪個元素、第幾列」，現在清單樣板禁止可互動元素（`UiValidation.cpp:335`）；(2) hover（對應 `<a>` 的 :hover）給 tooltip，要能知道換了哪一格；(3) 拖：開始（按下的元素＋列、超過門檻）、拖的位置（每幀）、放下（放開時游標下的元素＋列，或不在任何元素上＝丟出去）、取消（Esc、失焦）；(4) Shift 等修飾鍵在拖開始時的狀態（拆疊）；(5) UI 的指標座標換算現在只在 `world_ui` 內部（`WorldUiModule.cpp:294-297`）。
- ~~**給 I4-search**：請求的形狀與進度~~ → I4-search 已回覆（#475 宣告修訂 2，`e0ba99a85`），修訂 2 已照改；不自動開背包已記為第 9.2 節第 16 條。I4-search Q2 定為 A，關背包不送請求（修訂 5）。
- ~~**給卡 1**：tooltip 讀的欄位與拒絕原因的 line ID 樣板~~ → 卡 1 已回覆（#473 宣告第 3.7 節，`6ab7a0898`），修訂 1 已照改；常體的統一照卡 1（第 9.2 節第 14 條），卡 1 不必改。
- **給研究 #471**：4.3.3「鍵盤或手把選到一格時…hover＝焦點已在 `gyo.ui`」對清單裡的格不成立（第 9.1 節 Q1 的前提）。

### 9.4 後續（只記錄，不擋動工）

- 左欄是直的清單，I6 加護甲、頭盔等裝備欄後會變長；超出畫面要捲動還是截斷、`fixed_step_list` 的列數上限都未定，等 I6 再處理（主會話 2026-12-10）。

---

## 10. 沒查到、未確認的

- macOS 在視窗有焦點但沒點擊時能不能直接重新鎖住游標（`-cursor-return-after-ui` 留下的未確認）；本批的 headless 測試看不到，要 L3 實機看。
- 撤離射擊類的操作（Shift 拖、對調）只憑記憶；開背包能不能走已照查到的更正（第 9.1 節 Q3）。
- 卡 2 的「位置由 binding 決定」能不能做到每幀跟著游標，要看卡 2 的定案（停止條件 5）。
- picking Module 的形狀與時程未定；第二段的接法與估時照它的定案重核。
- I4-search 的請求與進度照 #475 修訂 2（核准前可能再改）；它的 Q1 定 C、Q2 定 A。
- 卡 1 第 3.7 節在卡 1 核准前可能再改；本份照 `6ab7a0898` 寫，卡 1 定案若不同，實作時照定案（不算停止條件，只是 line 文字與欄位名）。
- 沒跑任何程式、沒建置；現況全部照 gyo2 `e487f7b13` 的源碼讀出。
