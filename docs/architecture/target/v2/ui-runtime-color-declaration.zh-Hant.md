<!-- batch: v8-arch-gyo2-ui-runtime-color -->
# 事前宣告：gyo.ui 元素的屬性在執行期由遊戲給值（`v8-arch-gyo2-ui-runtime-color`）

更新：2026-12-25（修訂 2；同日核准動工）。Owner：架構（GYO2 主會話開的任務卡）。**狀態：已核准動工（Q1-C、Q2-B＋清單每一列各自 `select`）**。
屬上段：動到 `gyo.ui` 文件格式（資料契約）與 `GYO::Engine::Ui` 的公開型別，所以先交宣告，核准後才寫程式。流程照 `docs/architecture/target/v2/card-flow.zh-Hant.md`。

## 使用者的核心與上層決定

- **核心**（使用者 2026-12-13，主會話轉來的原話）：「這個機制不應該是單單為這個佔位色塊用而已，而是做成機制化，能提供功能。」這張卡屬於**機制**，要想通用性：交付的是「UI 元素的屬性能在執行期從遊戲取值」這條規則，色塊只是第一個用例。
- HANDOFF `v8-arch-gyo2-1213-ui-runtime-color-a`（使用者 2026-12-13，原話「照建議」）：
  - `gyo.ui` 要支援執行期給的顏色，做成 Engine 機制。
  - 不採用 C（把物品顏色抄進 UI 文件的調色盤），也不採用 B（不畫色塊）。
  - 理由點名了「資料驅動的顏色（稀有度、隊伍色、血條）在遊戲 UI 很常見」（`handoff-2026-11-14_2026-12-21.zh-Hant.md:1234`）。
- HANDOFF `v8-arch-gyo2-1216-518-freeze-followups-a`（使用者 2026-12-16）：凍結到搬 master 之後，「那時再定 N1 或 N0」（同檔 `:1247`）。N0、N1 都含所有顏色欄位。
- HANDOFF `v8-arch-gyo2-mechanism-not-conservative`（使用者，同檔 `:83`）：這一輪建機制時，保守的選項會被上層蓋住、沒人回頭改。
- 解凍（使用者 2026-12-25，主會話轉來的原話）：「現在可以解凍了。」主會話的要求有兩點：
  - 先只修訂宣告，等 Q1、Q2 核准後才寫程式；
  - 範圍照現在真正的需求與 FROSTLINE 設計稿判斷，不為用不到的屬性擴大。

## 動工前核准（2026-12-25）

使用者 2026-12-25 原話「照建議」，回答主會話的「這三份都照建議核准動工嗎？」。主會話問的時候重新編號，對應到本宣告：
- **Q1 → Q1-C**：遊戲寫 `bindings.Set("item_color", 顏色)`，格式升到 v8。沒選的：Q1-A、Q1-B（遊戲直接改元件）、Q1-D（`#RRGGBB` 字串）。
- **Q2 → Q2-B，加上清單每一列各自 `select`**（第 5.3 節的附帶選擇：`select` 的鍵收 `item_field`，進 v8）。主會話給使用者的行數約 1,400～1,800。沒選的：Q2-A、Q2-C。

主會話同時定了下列五項：
- **停止線**：2,100 行。會超過就停下回報。這條取代第 8.5 節的 Q2-B 停止線。
- **tooltip 字色**：和本卡脫鉤，由背包卡在之後的批次處理，主會話登記。第 12.1 節第一點已結。
- **色塊的遊戲端接線**：由卡片判。碰到正在排隊的背包頁程式就不做，只交付 Engine 與它的測試。卡片判：不做，見第 12.1 節。
- **`UiNodeReads`**：本卡先加欄位；Module 審核卡改 variant 時再一起整理。
- **流程**：照 `card-flow.zh-Hant.md`。審查（純淨 Code Review 用 Fable／high）、本機檢查、突變、L1 都在最後的 head。合併前核准頁要列出判定的變化。v1～v7 的文件不能變。

## 審查後的修正（2026-12-25，動工後）

設計審查（Opus／high）與純淨 Code Review（Fable／high）的報告在主 checkout 的 `build/evidence/v8-arch-gyo2-ui-runtime-color/design-review.md`、`pure-review.md`，兩份都是 blocker 0。卡片的處置：

- **推翻卡片判 1**（第 3.5 節「只有顏色屬性能讀 `color` 型別」）：文字（值來源、`compose`）讀得了 `color`，顯示成 `colors` 的寫法 `#RRGGBBAA`。理由：文字本來就讀得了每一種單值，拒絕它只是擋「沒有點名的用法」，是誤用守衛（AGENTS 第 3 節）；`FormatScalar` 本來就有 hex 的寫法。`select` 的鍵、slider／list／text_field 的 `binding`、`visible`、`position` 照舊拒絕：那些由欄位本身的型別決定（布林或列舉、數值），不是守衛。
- **preview 的顏色要在 [0,1]**：`colors` 表的合法性條件抽成共用的判斷，程式組出的文件 color 型別的 preview 與清單 preview 的 color 欄位也套用。執行期給的值不檢查（第 3.5 節的決定不變）。
- **小修**：`colors` 表改用 reader 的顏色讀法（和 preview 共用）、`EvaluateColor` 改成 `switch`、驗證的函式改名 `ValidateElementColors`、測試補 `REQUIRE`、規格補 `backdrop_color` 照舊查名字的例外與第 6.2 節的突變段落。
- **交使用者定（合併前核准頁）**：文字的 `select` 要不要也收 `item_field`。核准原話是「清單每一列各自挑顏色」，所以本卡只做顏色；v8 合併後再加，格式要升 v9。使用者已定：一起做，見下一節。
- **突變（`0ac626f4a`，152 條）的處置**：殺 147。
  - wrong_failure 2（preview 範圍兩條）：測試在 `REQUIRE_FALSE` 就停下、帶標籤的斷言沒跑到，改成 `REQUIRE_MESSAGE` 帶標籤。
  - 存活 `auto:UiSerialization.cpp:310`（`!normal &&` 改成 `||`）：只寫了 `pressed` 的背景寫回時被丟掉，沒有測試；補測試 `[ui-v8-written-back] a pressed colour alone`。
  - 存活 `auto:UiValidation.cpp:339`（`unknown color source kind` 改成通過）：`switch` 已列出每一種，走不到，等價。
  - 存活 `ui-color-name-empty-accepted`：見第 8.3 節。
- **登記到〈後續小事〉、本卡不做**：
  - `select` 驗證錯誤的 JSON Pointer 少一層 `/select`：v1 起的既有寫法，既有測試 5 處釘住它，本卡的 `item_field` 照同一個寫法。
  - 「原本寫成名字的欄位」用三個 bool 表示（`takesName`、`asName`、`writtenAsName`）、狀態色在五個檔各列一次。
  - `UiColorSource`／`UiTextSource` 改成 `std::variant`。文字的 `selectionBinding` 改成 `UiValueReference` 已由下一節做掉。
  - `MatchesScalar`／`MatchesBinding` 在驗證與 layout 各一份。

這四項都交給 Module 審核卡。

## 文字的 `select` 也收 `item_field`（2026-12-25，合併前核准頁之後）

- **決定**：使用者 2026-12-25 在主會話，原話「照建議，文字也一起加」，回答合併前核准頁的第 1 題。
  - 比過的選項：A 只做顏色，以後要用時格式再升一版（v9）；B 這次一起加（約 40～80 行）。
  - 理由（主會話轉述）：顏色和文字的寫法一致，畫面上的字都留在 UI 檔案裡。
  - 主會話同時定：停止線放寬到 2,250 行，超過就停下回報；寫法跟顏色的 `item_field` 一致，不另加機制；新改的部分補一份純淨 Code Review（Fable／high）。
- **格式**（v8）：文字的 `select` 的鍵和顏色的 `select` 一樣，寫 `{"binding": …}` 或（只在 `fixed_step_list` 的樣板裡）`{"item_field": …}`：
  ```
  "text": {"select": {"item_field": "selected", "cases": {"false": "…", "true": "…"}}}
  ```
  清單欄位要是 `boolean`，`cases` 正好是 `false`、`true`，清單的每一列各自挑。寫回照讀到的鍵（`binding` 或 `item_field`）。
- **C++**：`UiTextSource::selectionBinding`（字串）改成 `selection`（`UiValueReference`），和 `UiColorSource::selection` 同型。公開型別的改名，`tools/`、`games/` 沒有用到（`git grep selectionBinding`）。
- **共用的程式**：驗證走顏色已用的 `ValidateCases`（版本閘、`boolean`、`cases` 都在裡面），繪製走 `SelectionKey`（已經讀這一列）。不加新的判斷。
- **錯誤情況**（都和顏色的 `select` 相同的碼與 pointer 寫法；pointer 少一層 `/select` 是 v1 起的既有寫法，見上一節）：
  - v1～v7 寫 `item_field` → `UnsupportedVersion`，指到 `<text>/item_field`。
  - 寫在清單樣板外 → `ValidationFailed`「item_field is valid only inside a fixed_step_list template」，指到 `<text>/item_field`。
  - 清單欄位不是 `boolean` → `BindingTypeMismatch`；`cases` 不正好是 `false`、`true` → `ValidationFailed`，指到 `<text>/cases`。
  - `binding` 與 `item_field` 都寫或都沒寫 → reader 的「value source must contain exactly one of binding or item_field」，指到 `<text>/select`。**訊息有變**：v1～v7 沒寫 `binding` 時原本是「missing required property 'binding'」（同一個碼、同一個 pointer，仍然拒絕）。顏色的 `select` 在 v8 的實作已經是這樣，這次一併列出。沒有既有測試釘住這兩個訊息。
- **測試**：
  - `golden_v8.json` 的清單樣板加一個文字 `select`（`item_field`），讀寫回與 canonical 跟著重產；
  - v7 閘門加一案（文字以清單欄位 `select`）；
  - 型別規則加三案（樣板外、欄位不是 `boolean`、`cases` 不全），接受的清單加一案；
  - 執行期：清單三列各自挑出不同的字（`[ui-v8-text-select-by-item-field]`）。
- **改寫的既有測試**（判定不變，只換成新的型別，見第 8.3 節）：`UiContractTests.cpp:268`、`UiValidationRuleTests.cpp:254`。
- **突變**（條款，`guards` UI-17）加 3 條：
  - 驗證把文字的鍵一律當成 binding（`ui-v8-text-select-field-as-binding`）；
  - 繪製不讀這一列（`ui-v8-text-select-not-per-row`）；
  - 寫回把 `item_field` 寫成 `binding`（`ui-v8-text-select-field-written-as-binding`）。
  版本閘與 `boolean` 是 `ValidateCases` 的同一段程式，既有的 `ui-v8-select-item-field-v7-accepted`、`ui-v8-select-field-any-type` 守，測試加了文字的案例。
- **流程**：純淨 Code Review（Fable／high，只給這段的範圍）→ 跟上 master 一次 → 本機檢查 → 突變（跑前找主會話排 Linux 主機）→ L1，都在最後的 head。
- **純淨 Code Review**（Fable／high，範圍 `5381a4da0..5ed83becd`；主 checkout 的 `build/evidence/v8-arch-gyo2-ui-runtime-color/pure-review-text-select.md`）：blocker 0、should 3、nit 5。
  - 改了：S3（文字的案例從顏色的 TEST_CASE 拆成自己的一個，`cases` 寫成文字；執行期改用 `GlyphCountIn` 數字數）、N2（補 reader 的兩個反例：`binding` 與 `item_field` 都寫、都沒寫，`[ui-v8-select-key]`）。
  - 交 Module 審核卡（併進「審查後的修正」已登記的四項）：
    - S1 pointer 少 `/select`。審查補充：文字的 `/text/item_field` 字面上是 v7 合法的值來源位置，所以「需要 v8」的錯誤指向一個看起來合法的地方。
    - S2 文字與顏色的 select 逐欄相同，可抽成 `UiSelection{by, cases}`，`ValidateCases` 的 `valuesAreColors` 是 flag argument。和 variant 化一起做；在這裡做要改公開型別與大量測試，會超過停止線。
    - N1 訊息仍叫 binding（`selection cases must exactly cover the binding domain` 等），改了會動 v1 起的訊息。
    - N3 `UiTextSource` 沒有 `operator==`（variant 化時一起）。
  - 不改：N4（版本閘用裸數字，同檔 19 處的既有寫法）、N5（golden 用位置索引，既有寫法）、S3 的「內嵌整份文件」（共用的 `kDocument` 加元素會改動其他測試的版面）。

## 修訂 2 改了什麼（相對修訂 1，2026-12-14）

1. **基準**：從 gyo2 `95a3d1daa` 改成 master `49285792e`，所有引用都在 master 上重新核對過。
   - 文件格式已經由 #614 升到 v7（`scale_mode: expand`），本卡改用 **v8**，golden 用 `golden_v8`。
   - UI-16 已被 v7 用掉，本卡的新 Design Invariant 改叫 **UI-17**。
2. **需求重看**（新的第 1 節）：
   - 現在等著用的是 tooltip 色塊。
   - FROSTLINE 稿裡隨狀態變的顏色，多數是從調色盤挑，但有兩處現在做不乾淨：字串形的顏色欄位不能 `select`，清單每一列不能各自 `select`。
3. **C++ 的形改了**（第 3.4 節）：
   - 修訂 1 的「元素上一張 `sources` 表、`position` 搬進表」撤回，改成「每個屬性的型別本身是三選一：字面值、`select`、值來源」。
   - 原因是敵對式檢查指出兩件事：
     - `positionSources` 還被 `tools/ui_editor`（簽名、三個呼叫端、`GizmoTests`、兩條突變）和遊戲測試讀，搬表一開工就會觸發停止條件；
     - 一個屬性存兩處，會出現「同時寫了字面值和來源」這種模型上的歧義。
   - 新的形，`position` 不動。
4. **範圍重寫**：Q2 的 N0、N1 改成 Q2-A、Q2-B、Q2-C（第 5 節）。
   - 原 N0 大致是 Q2-B，但 `backdrop_color` 移出；原 N1 是 Q2-C；Q2-A 是新加的、最小的一案。
   - 推薦 **Q2-B**：換了 C++ 的形之後，八個字串形顏色欄位改型，會同時得到「給值」與 `select`。FROSTLINE 的按鈕、進度條狀態色正好用得到，所以這些欄位不是「用不到的屬性」。
5. **Q1 重寫**：補上「元素實體上的來源元件」一案（Bevy feathers `ColorSwatchValue` 真正的形）。
   - 標號照 card-flow 第 2 節改成 A／B／C／D；原 A＝Q1-A，原 B＝Q1-C，原 B′＝Q1-D。
   - 每案的行數改成同一個範圍來算。
6. **估計改成行數**（含測試、突變、文件），不再寫小時；寫出 PR 怎麼拆、每個 PR 的停止線（第 8 節）。
7. **流程照現行 card-flow**：
   - 第一行加批次標記；不寫 dev_log；過程與合併前核准頁寫在 PR 說明。
   - L1 只有 Windows、Linux 兩個必過平台；突變照第 4.3 節的三種選取。
   - 純淨 Code Review 是機構級，用 Fable／high。
8. 修訂 2 的草稿做過一次敵對式檢查（Opus／high，只給宣告與主會話這次的要求），結果：
   - 1 條 blocker：就是上面第 3 點；
   - 6 條 should：都已改進本版；
   - 5 條 nit：都已修。
   每條的處置寫在 PR 說明。

**用詞**：
- 「卡片判」：這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可以推翻。
- 「屬性」：元素在文件裡的一個欄位（顏色、尺寸、uv 等）。
- 「來源」：屬性的值從哪裡來。字面值寫在文件裡；`select` 依一個 binding 從調色盤挑；值來源（本卡新加）在執行期從 binding 或清單欄位讀。

## 0. 根據與讀的版本

- 讀的版本：master `49285792e`；Bevy `6a911653f`（`~/Code/GitHome/bevy`）；Godot `94fc09c`（`~/Code/GitHome/godot`）。Unity UI Toolkit 的 runtime binding 只憑一般知識〔知〕。
- 設計稿：FROSTLINE v5.3（主 checkout `build/evidence/ui-design-frostline-v5.3/`，19 頁的圖與 `pages/text.txt`；HANDOFF `v8-product-pvp-menu-design-v5-3`：採用畫面，規則照現在的）。
- 修訂 1 的 Bevy、Godot 引用：兩個 repo 的版本沒變，逐條核對過，行號照舊。
- 還沒合併、會動 UI 文件的 #603（控制台）、#596（撤離）：用 `gh pr diff --name-only` 查過，兩個都沒動 `engine/modules/ui`、`tests/common/ui`、`ui_mutations.json`、`tools/ui_editor`、`pvp_inventory.json`，和本卡沒有衝突，也不會搶 v8。

### 0.1 前提表

| # | 前提 | 誰定的 | 掛在上面的決定 |
|---|---|---|---|
| P1 | 每個 UI 元素是一個實體（`UiNode`） | 使用者 2026-12-10 選 B（HANDOFF `-1210-482-ui-node-model-b`） | Q1-A、Q1-B 做得到（元件掛在元素實體上） |
| P2 | 遊戲和 UI 交換值走根上的 `UiBindings`。這是對 Bevy 已登記的偏離（`ui.zh-Hant.md` 第 85 行：「binding 是根上的 `UiBindings`」） | 架構（`ui.zh-Hant.md` 第 4.6 節） | Q1-C 的一致性 |
| P3 | 元素的顯示與位置由 binding 決定（v4 的 `visible`、`position` 值來源） | 使用者（HANDOFF `v8-research-ingame-info-q1-q5` Q5 A） | 「值從遊戲來就走 binding」已有先例 |
| P4 | UI 不是決定性狀態：`UiRoot`、`UiBindings`、`UiNodeReads` 都是 `kInSummary = false`（`UiRoot.hpp:9-10` 寫理由、`:39`、`:57`；`UiLayout.hpp:116`） | 架構（UI 宣告） | 各案都不影響 hash／summary |
| P5 | 版本規則三條：新寫法升一版；舊版文件寫了新寫法是 `UnsupportedVersion`，指到該欄位；寫了才寫回（v3～v7 的慣例，UI-2、UI-15、UI-16；v7 的閘在 `UiValidation.cpp:602`） | 架構（`ui.zh-Hant.md` 第 4.1 節） | 升 v8，既有文件不動；同一版的格式要一次進 master |
| P6 | `UiColor` 是 linear RGB＋linear alpha，文件寫的是 sRGB hex（`UiTypes.hpp:78-87`、`UiColor.cpp:34`、`:60`）；`ui_render` 畫的時候量化成 sRGB 8 位（`engine/modules/ui_render/src/UiRenderModule.cpp:136-142`） | 架構 | 遊戲給 linear；preview 寫 sRGB hex |
| P7 | 本卡只做 Engine／Module 的機制。色塊由背包那條線在本卡合併後接上（批次表〈後續小事〉第 234 行那一列） | 主會話（卡片 brief） | 不改遊戲、不改遊戲的測試 |
| P8 | 交付的是機制，色塊只是用例之一 | 使用者（核心的原話） | 第 3 節先寫機制 |
| P9 | 範圍照現在的需求與 FROSTLINE 稿判斷，不為用不到的屬性擴大 | 主會話（解凍時的要求，2026-12-25） | 第 5 節每一案都對照用例 |
| P10 | FROSTLINE 只採畫面與版面，規則照現在的；「撤離改成站在區內倒數」還沒定 | 使用者（HANDOFF `v8-product-pvp-menu-design-v5-3`） | 第 1.2 節把撤離進度條的狀態色標成「規則未定」 |

## 1. 需求重看

### 1.1 現在等著用的：背包 tooltip 的色塊

**用遊戲講**：滑鼠停在背包的一格上，tooltip 的名字前面要有一個小方塊，畫這個物品自己的顏色。
- 物品的顏色寫在 `items/*.json` 的 `look.color`，執行期在 `ItemLook.color`。
- 遊戲已經把它算好了：`games/object_fps_pvp/include/object_fps_pvp/present/InventoryTooltip.hpp:121-126` 的 `TooltipContent::swatch`。

但這個顏色交不給 UI，原因有兩個：
- tooltip 是 `pvp_inventory.json:4990` 的一個 panel，它的 `color` 只能寫具名色，或用 `select` 從具名色裡挑（`UiDocument.hpp:140-145`）。
- 物品的顏色是資料，不在 UI 文件的調色盤裡，`select` 挑不到。抄進調色盤這條路，使用者已經不採用。

批次表〈後續小事〉那一列（`rebuild-batch-plan.zh-Hant.md:234`）另一半是「tooltip 字色、名字與說明合成一個 text」。卡片的判斷如下，交主會話確認（第 12.1 節）：
- **字色看起來不需要本卡**：
  - I4-ui 宣告第 4.5 節寫「字色放本批的呈現檔」（`inventory-i4-ui-declaration.zh-Hant.md:173`、`:390`），理由是「字色要保證讀得清」。這是固定的顏色，不是物品的顏色。
  - 同一節的尺寸上下限也寫「放呈現檔」，實際落在 `gyo.ui` 文件（`pvp_inventory.json` 的 `min_width`／`max_width`），所以「呈現檔」可以讀成 `gyo.ui` 的具名色。
  - 但 #474 核准頁第 3 節第 8 列（`inventory-i4-ui-merge-approval.zh-Hant.md:55`）與 `pvp-inventory-ui-layout-declaration.zh-Hant.md:288` 都寫「字色與色塊等 #518」，為什麼綁在一起沒有寫出來。
- **限制**：名字、說明拆成兩個 text 放進同一個 `fit_content` panel，只有名字固定一行時才不會重疊。
  - `gyo.ui` 沒有流式排列，說明的 y 位置是寫死的。
  - 現在的 `inv_tip_text` 用 `word_boundary` 折行（`pvp_inventory.json:5030` 起），名字一折行，就會和說明重疊。
  - 名字要改成單行（`text_overflow: ellipsis`），或接受固定兩行的高度。

### 1.2 FROSTLINE 稿裡隨狀態改變的顏色與數值

逐頁看過 19 頁的圖與 `text.txt`，列出所有「同一個元素，畫面上會變」的顏色與數值，以及現在怎麼接。排序是 HANDOFF `v8-product-pvp-menu-design-v5-3` 定的開卡順序：第 1 是結算頁，第 2 是設定頁，第 3 是主選單、暫停、確認框，第 4 是大廳、建房、準備、載入。

```
FROSTLINE v5.3
├─ 結算頁（第 14、15 頁；排序第 1）
│  ├─ 結果標題「撤離成功」綠／「陣亡」「未及撤離」橘 ················ text_color 的 select（已有）
│  └─ 「本局成果已記錄」綠／「未帶出任何物資」橘 ······················ text_color 的 select（已有）
├─ 房間準備（第 8、9 頁；排序第 4）
│  ├─ 名牌「已準備」綠勾／「尚未準備」灰圈 ·························· 兩個 text 用 visible 切換（已有）
│  ├─ 本機玩家的橘框 ················································· 一層 panel 用 visible（已有）
│  ├─ 「出發」鈕：可按橘底／不可按灰底 ································ 按鈕底色是字串，不能 select → 現在只能疊兩個元素切 visible
│  └─ 「準備」橘底／「取消準備」白底 ··································· 同上
├─ 大廳（第 6 頁；排序第 4）
│  ├─ 滿員的列「整列淡化」 ··········································· 列裡一層半透明 panel，visible 讀 item_field（已有）
│  └─ 選中的列：橘框，五欄文字也變橘 ································· 框：同上（背包的 selected 就是這樣做的，pvp_inventory.json:1877）
│                                                                     字：select 只讀根上的 binding（UiDocument.hpp:143、UiLayout.cpp:195），
│                                                                         列不能各自挑 → 現在只能每欄疊兩個 text（5 欄 × 2）
├─ 載入（第 4、10 頁）：進度 68% ······································ slider 的 binding（已有；HUD 的 progress：pvp_game.json:272）
├─ 設定（第 18 頁）：亮度 65% ········································· slider 的 binding（已有）
├─ 局內撤離提示（第 11 頁；規則未定，P10）
│  └─ 進度條填色：撤離中綠、中斷灰、時間不足橘 ························ slider 的 fill_color 是字串，不能 select → 只能疊三個 slider 切 visible
└─ 每一項不同的圖（還沒有圖檔；HANDOFF：圖檔要使用者提供）
   ├─ 結算頁物資清單的圖示（醫療包、零件）···························· 貼圖或 source_uv 隨列變（沒有，第 5.4 節）
   └─ 建房、房間資訊的地圖預覽 ······································· 貼圖隨選擇變（沒有；地圖少時可用 visible 切換）
```

結論：
1. FROSTLINE 的狀態色，都是**從設計的調色盤依狀態挑**，不是遊戲算出來的 RGB。Bevy feathers 也是這樣做：按鈕依狀態挑主題 token（`bevy_feathers/src/controls/button.rs:223-237` 的 `set_button_styles`）。Godot 依繪製模式挑 StyleBox（`scene/gui/button.cpp:107`、`:144-148`）。
2. 現有機制蓋得住的：
   - 根層級的物件形顏色，用 `select`；
   - 清單每一列的框與淡化，用 `visible` 疊層。
3. **做不乾淨的有兩處**，現在都靠疊元素繞過：
   - (a) 字串形的顏色欄位（按鈕底色、slider 三色、placeholder）不能 `select`；
   - (b) 清單每一列不能各自 `select`。
4. **遊戲算出來的值**只有物品的顏色。tooltip 色塊現在就要；〈後續小事〉第 78 行另記了一個未定的方向：「稀有度用同一張白框＋tint」，那時每一列的 tint 要從清單欄位讀。
5. FROSTLINE 會用到、本卡不做的：**每一項不同的圖**。現在沒有圖檔；就算要做，那也是「素材參照」這個型別（第 5.4 節）。

### 1.3 機制的缺口（不隨範圍改變）

**元素的屬性能不能在執行期從遊戲取值，現在是一項一項加的，沒有一條規則**：
- 能讀執行期值的：文字（v1）、`position` 與 `visible`（v4），以及 slider、list、text_field 的 `binding`；
- 不能讀的：顏色、尺寸、uv、slider 的範圍。

本卡交付的是這條規則（第 3 節）；範圍（第 5 節）只決定這次先讓哪些屬性的型別採用它。

## 2. 別家對照（AGENTS §2.1）：機制的形

| 項目 | Bevy（主參考） | Godot | GYO 現在 |
|---|---|---|---|
| 屬性放哪 | 每類屬性一個元件，掛在節點實體上：<br>• `Node`（版面：`left`、`width`、`min_width`…；`bevy_ui/src/ui_node.rs:486`、`:529`、`:555`、`:565`）<br>• `BackgroundColor`（`:2561`）、`BorderColor`（`:2588-2593`）<br>• `ImageNode`（`image`、`color`、`rect`；`bevy_ui/src/widget/image.rs:23`、`:27`、`:40`）<br>• `TextColor`（`bevy_text/src/text.rs:1492`）、`TextFont::font_size`（`:758`、`:775`） | 節點的屬性，每個都有 setter：<br>• `set_anchor`、`set_size`、`set_pivot_offset`、`set_custom_minimum_size`（`scene/gui/control.cpp:860`、`:1608`、`:1757`、`:2020`）<br>• `CanvasItem::set_modulate`（`scene/main/canvas_item.cpp:563-570`）<br>• `TextureRect::set_texture`（`scene/gui/texture_rect.cpp:223`）<br>• `Range::set_min`／`set_max`／`set_step`（`scene/gui/range.cpp:224`、`:241`、`:256`） | 文件的欄位。能讀執行期值的只有文字、`position`、`visible`，以及 slider、list、text_field 的 `binding` |
| 執行期誰寫 | 遊戲直接寫元件；渲染抽取看 `Changed<…>`（`bevy_ui_render/src/lib.rs:456`） | 遊戲呼叫 setter | 只有 layout System，從文件與 binding 解析 |
| 「依狀態挑」與「給值」 | 兩種**來源元件**，掛在節點實體上，由 System 解析成同一個屬性元件：<br>• 依狀態挑：主題 token `ThemeBackgroundColor`（`bevy_feathers/src/theme.rs:192-196`），由 `update_theme` 寫進 `BackgroundColor`（`:233-262`）；按鈕依狀態挑 token（`controls/button.rs:223-237`）<br>• 給值：`ColorSwatchValue(pub Color)`（`controls/color_swatch.rs:53-56`），遊戲寫在色塊實體上，由 `update_swatch_color` 寫進子節點的 `BackgroundColor`（`:111-127`） | • 依狀態挑：主題查表，按鈕依繪製模式挑 StyleBox（`scene/gui/button.cpp:107`、`:144-148`）<br>• 給值：每個節點可以蓋一層 override，`get_theme_color` 先看 `theme_color_override`（`scene/gui/control.cpp:3999-4004`），`add_theme_color_override` 寫進去（`:4303-4307`） | • 依狀態挑：具名色＋`select`（≈ 主題 token），只有物件形的三個顏色欄位有，`select` 只讀根上的 binding<br>• **沒有「給值」這種來源**（文字、位置、顯示除外） |
| 清單每一項 | 每一項是實體，各自有元件 | `ItemList` 不用節點，逐項給色：`set_item_custom_bg_color`、`set_item_custom_fg_color`（`scene/gui/item_list.h:276`、`:279`） | 列的元素是實體；`item_field` 只給文字、`position`、`visible` 用 |
| 兩個來源寫同一個屬性時 | 沒有規則：`update_theme` 在主題換時覆蓋（`theme.rs:245-249`） | override 層固定優先於主題（`control.cpp:3999-4004`） | — |
| 資料綁定 | 沒有（ECS 本身就是） | 沒有 | Unity UI Toolkit 的 runtime binding 可以綁到任一個 style 屬性（含 `backgroundColor`），型別照屬性〔知〕 |

看到的事：
1. 兩家都讓呈現用的屬性在執行期可寫，不是挑幾項開放：Bevy 每類屬性是一個元件，Godot 每個屬性有 setter。結構的改變（加減節點）另走生成與刪除。
2. Bevy 的形是「來源 → System → 屬性」：「依狀態挑」與「給值」是兩種來源，由 System 解析成同一個屬性；來源元件掛在**節點實體**上。
   - GYO 的「文件的來源 → layout System → `UiNodeReads`」是同一個形；GYO 的來源寫在文件裡，遊戲的值走根上的 binding（P2）。
   - 缺的是：一條通用的「給值」來源；讓「依狀態挑」也用到字串形的欄位與清單的列。
3. 兩個來源寫同一個屬性，就要有規則：Godot 用 override 層，Bevy 沒定，feathers 會自己蓋掉。GYO 選的是讓每個屬性的來源三選一（第 3.4 節），所以不會有兩個來源同時存在。

## 3. 機制本身（Q1-C 的形；Q1 在第 7 節）

### 3.1 一句話

**一個呈現用的屬性，它的來源是三選一：字面值、`select`（依一個 binding 從調色盤挑），或（v8）值來源（讀一個 binding，或在清單樣板裡讀一個清單欄位，型別要和屬性相符）。layout 在同一個地方解析，畫、互動、查詢都用解析後的值。** 屬性要採用這條規則，就把它的型別換成「來源型別」：顏色用 `UiColorSource`；讀、驗證、解析都共用那個型別的函式。

### 3.2 文件寫法

- 值來源的形，和 v1 文字的值來源、v4 `visible`／`position` 相同（`UiDocumentCodec.cpp:309`）：
  - 一般寫 `{"binding": "<id>"}`；
  - 在 `fixed_step_list` 的樣板裡，也可以寫 `{"item_field": "<欄位>"}`。
- 顏色屬性收的寫法：

```
具名色      "accent"                                   （只限原本是字串的欄位，照舊）
            {"color": "accent"}
select      {"select": {"binding": "state", "cases": {"ready": "green", "idle": "gray"}}}
值來源      {"binding": "item_color"}                  （v8）
            {"item_field": "color"}                    （v8，只在清單樣板裡）
```

- 原本是物件的欄位（panel `color`、image `tint`、`text_color`），v8 多收值來源。
- 原本是字串的欄位（Q2-B 起：按鈕底色、slider 三色、`placeholder_color`），v8 起也收物件，也就是 `select` 或值來源。寫字串的照舊，而且照舊寫回字串。
- 文字照舊（來源有 `literal`、`compose`、`select`、值），不在這個機制裡改。

例（tooltip 色塊，v8）：

```json
{ "id": "item_color", "type": "color", "preview": "#7A8C5CFF" }
{ "type": "panel", "id": "inv_tip_swatch", "color": { "binding": "item_color" }, "rect": { … } }
```

遊戲在每幀寫 tooltip 的 binding 時，多寫一行 `bindings.Set("item_color", Ui::UiColor{…})`，值是 linear（P6）。現在 `inv_tip_x`、`inv_tip_text` 就是這樣寫的（`games/object_fps_pvp/src/client/InventoryScreen.cpp:484-486`）。

### 3.3 binding 的型別

| 屬性的型別 | binding 收的型別 | 清單欄位收的型別 | 本卡 |
|---|---|---|---|
| 顏色 | `color`（新） | `color`（新） | 加 |
| 數值 | `number`、`integer` | `number`、`integer` | 已有（v4 `position` 在用） |
| 布林 | `boolean` | `boolean` | 已有（v4 `visible` 在用） |
| 素材參照（貼圖、字型） | — | — | 不在本卡（第 5.4 節） |

- `color` 型別：
  - 宣告寫 `{"id": …, "type": "color", "preview": "#RRGGBB[AA]"}`；清單欄位寫 `"item_fields": {"color": "color"}`。
  - C++ 加 `UiBindingType::Color`、`UiScalarType::Color`。
  - `UiBindingValue`、`UiScalarValue` 的 variant（`UiTypes.hpp:145`、`:131`）最後各加一個 `UiColor`，既有的 index 不動。
- 之後要加新型別（例：素材參照），都照這張表加一列：一個 binding 型別、一個 variant 成員、preview 的讀寫。

### 3.4 C++ 的形（卡片判 6）

- **`UiColorSource`（`UiDocument.hpp:140-145`）加第三種 `Value`**，帶一個 `UiValueReference`（`:88`）。這樣顏色屬性就是「具名色｜`select`｜值來源」三選一的 sum type。
  - 一個屬性只有一份來源，不會有「字面值和來源同時寫了」的狀態。
  - 讀、驗證、寫回、解析，都共用 `ParseColorSource`（`UiDocumentCodec.cpp:390`）、驗證的顏色檢查、`WriteColorSource`（`UiSerialization.cpp:150`）、`EvaluateColor`（`UiLayout.cpp:187`）。
- **Q2-B 起，字串形的顏色欄位改型成 `UiColorSource`**，也就是修訂 0 的 S2：`UiButtonColors` 的四個、slider 三色（`UiDocument.hpp:233-235`）、`placeholderColor`（`:246`）。
  - 改了型別，就同時得到 `select` 與值來源。
  - 寫字串的文件讀成 `Color` 種，寫回照舊寫字串。
- **`position` 不動**：v4 的 `positionSources`（`:103`）照舊。
  - 它是另一種形（字面值與來源分兩個陣列），`tools/ui_editor` 與遊戲測試都在讀它（第 6.2 節）。
  - 把它改成 variant，是〈後續小事〉第 173 行「`position` 改用 variant」那件事，交給 Module 審核卡（第 12.3 節）。
- 比過的另一種形：修訂 1 的「元素上一張 `sources` 表，鍵是屬性，字面值欄位不動」。
  - 好處：加屬性不用改欄位型別，不會牽動用到字面值欄位的程式。
  - 代價有兩個：
    - 一個屬性存兩處：讀取時要先查表；寫回時字面值被靜默丟掉，position 的先例就是這樣（`UiSerialization.cpp:68`）；驗證要另外拒「兩處都寫了」。
    - `position` 搬進表時，會牽動 `tools/ui_editor` 的簽名、三個呼叫端、`GizmoTests`、兩條突變，以及遊戲測試。
  - 選 sum type 的理由：
    - 和 Bevy、Godot 的「每個屬性自己的型別」同形；
    - 和文字的 `UiTextSource` 同形；
    - 字串欄位改型時，連 `select` 也一起得到。
  - 要付的代價：字串欄位改型，`tests/common/ui/` 有 23 行要改寫法（第 8.3 節）。

### 3.5 型別檢查放在哪

- **讀文件時**（驗證，`UiValidation.cpp`）：
  - 值來源讀的 binding 或清單欄位，宣告的型別要是 `color`，不是就報 `BindingTypeMismatch`。v4 `position` 已經用 `ValidateTypedReference`（`UiValidation.cpp:147`）做同一件事，本卡沿用它。
  - `item_field` 寫在清單樣板外 → 拒。
  - v1～v7 的文件寫了 v8 的寫法 → `UnsupportedVersion`。
- **執行期**（layout 解析時）：給的值型別不符宣告，就照現行 `MatchesBinding`／`MatchesScalar`（`UiLayout.cpp:33`、`:46`）處理：該元素記 `BindingTypeMismatch`、略過，列進 `skipped`（UI-3）。
- **只有顏色屬性能讀 `color` 型別**（卡片判 1；**審查後推翻**：文字讀得了，見「審查後的修正」）：下列地方讀到 `color`，驗證都報 `BindingTypeMismatch`。理由是「顏色當文字」沒有點名的需求。
  - 文字的值來源、`compose` 的 placeholder；
  - `select` 的鍵；
  - slider、list、text_field 的 `binding`。

### 3.6 preview

- 照舊用 binding 宣告的 `preview`：工具的預覽（`PreviewBindings`，`UiLayout.hpp:60`）拿它當值，執行期不讀。
- `color` 的 preview 寫 `#RRGGBB` 或 `#RRGGBBAA`：
  - 用 `DecodeSrgbHexColor`（`UiColor.cpp:34`）讀；
  - 用 `EncodeSrgbHexColor`（`:60`）寫回，大寫 `#RRGGBBAA`，和 `colors` 一樣。
- 沒寫 preview 的 binding：用到它的元素在預覽裡略過（既有規則）。

### 3.7 解析在哪（一個地方）

- layout 的 `ResolveElementReads`（`UiLayout.cpp:249`）一次解析，結果寫進元素實體的 `UiNodeReads`：
  - Q2-A 的三個欄位，用 `UiNodeReads` 已有的 `color`、`textColor`（`UiLayout.hpp:117`、`:119`）；
  - Q2-B 起，加上按鈕底色、slider 三色、placeholder 的解析值。
- `EvaluateColor`（`UiLayout.cpp:187`）多處理 `Value` 種：清單項目裡讀 `item_field`，其餘讀 binding。
- Q2-B 起，繪製改讀解析後的值，不再用 `NamedColor` 查名字：
  - 用到 `NamedColor` 的地方是 `UiCompose.cpp:138`、`:248`（定義在 `UiLayout.cpp:687-691`）；
  - 按鈕底色的退回鏈（`focused` ← `normal`、`pressed` ← `focused`、`hovered` ← `normal`）改成在解析後的顏色上退回。
- 同一幀的版面查詢和 layout System 是同一個函式（UI-10），所以畫的、查到的是同一個值。

### 3.8 文件格式：版本 8

- `kUiSchemaVersion` 從 7 改成 8（`UiDocument.hpp:27`），最舊的版本照舊是 1。
- v1～v7 的文件寫了下列任一個，就是 `UnsupportedVersion`，指到該欄位：
  - `color` 型別的 binding 或清單欄位；
  - 顏色屬性的值來源；
  - （Q2-B 起）原本是字串的顏色欄位寫成物件。
- v1～v7 文件讀出、寫回、再讀出的值不變。下列檔案都不動：
  - 既有 golden（v1、v2、v4、v5、v6、v7）；
  - `assets/` 與 `engine/modules/world_performance_overlay/data/` 的 `gyo.ui` 檔（v1～v5）。
- 新增 `tests/common/ui/contract/golden_v8.json` 與它的 canonical。
- 同一版的格式在同一個 PR 進 master（P5）：已經合併的 v8 之後再收新寫法，就要再升一版。

### 3.9 放在哪一層

- 全部在 `ui` Module（`engine/modules/ui`）。
- `world_ui` 不改：它照舊把 `UiBindings` 交給 layout。
- `ui_render` 不改：繪製清單本來就是 RGBA。
- Kernel 不改；遊戲與遊戲的測試不改（P7）；`tools/ui_editor` 不改（Q2-A、Q2-B）。

### 3.10 偏離 Bevy 與接合點

- **偏離**：Bevy 的來源元件（例：`ColorSwatchValue`）掛在節點實體上，由遊戲寫；GYO 的來源寫在文件裡，遊戲的值走根上的 binding，由 layout System 解析進 `UiNodeReads`。
  - 這是 P2 已登記的偏離，延伸到顏色屬性。
  - 膠水是 `UiColorSource` 的一個種，加上既有的值來源與 binding 型別檢查。
  - 碰到的衝突點：不能像 Bevy 那樣直接對單一實體寫值，要先在文件裡宣告 binding。好處是換畫布、列重生時不用補寫（UI-9），文件、驗證、預覽也看得到。
- **接合點**：

| GYO | Bevy |
|---|---|
| 值來源 | `ColorSwatchValue`（來源的一種；放的地方不同） |
| 具名色、`select` | `ThemeBackgroundColor`、`set_button_styles` 的依狀態挑 token |
| layout System | `update_swatch_color`、`update_theme` |
| `UiNodeReads` | `BackgroundColor`、`TextColor` 這些屬性元件（解析後的值） |

## 4. 全部屬性的現況表

欄位說明：
- 「GYO 現在」：寫死＝只能寫在文件裡；可給值＝能讀 binding 或清單欄位。
- 「需求」：現在＝有點名的用例；FROSTLINE＝稿子會用到（第 1.2 節）；—＝沒有。
- 「範圍」：Q2-A、Q2-B、Q2-C 各從哪一項開始接（第 5 節）。

### 4.1 呈現的屬性

| 屬性（元素） | 型別 | GYO 現在 | Bevy 執行期 | Godot 執行期 | 需求 | 範圍 |
|---|---|---|---|---|---|---|
| 文字（text、button、slider） | 文字 | 可給值（v1） | ✓ `Text` | ✓ `Label::set_text` | — | 不動 |
| `visible`（全部） | 布林 | 可給值（v4） | ✓ `Visibility`／`Display` | ✓ `set_visible` | — | 不動 |
| `rect.position`（全部） | 數值×2 | 可給值（v4） | ✓ `Node::left` 等（`ui_node.rs:529`） | ✓ `set_position` | — | 不動 |
| panel `color` | 顏色（物件） | `select` 可隨 binding；RGB 寫死 | ✓ `BackgroundColor`（`:2561`） | ✓ `ColorRect::set_color`（`color_rect.cpp:36-43`） | **現在**（tooltip 色塊） | **Q2-A** |
| image `tint` | 顏色（物件） | 同上 | ✓ `ImageNode::color`（`image.rs:23`） | ✓ `set_modulate`（`canvas_item.cpp:563`） | —（〈後續小事〉第 78 行的稀有度 tint，未定） | **Q2-A** |
| `text_color`（text、button、slider、text_field） | 顏色（物件） | 同上 | ✓ `TextColor`（`text.rs:1492`） | ✓ theme override（`control.cpp:4303`） | — | **Q2-A** |
| `background.normal`／`focused`／`pressed`／`hovered`（button、horizontal_slider、text_field；`UiDocument.hpp:221-223`） | 顏色（字串） | 寫死 | ✓ `BackgroundColor`；依狀態挑 token（`button.rs:223-237`） | ✓ theme override；依狀態挑 StyleBox（`button.cpp:144-148`） | FROSTLINE（「出發」「準備」鈕依狀態的底色，現在只能疊元素） | **Q2-B** |
| slider `track_color`／`fill_color`／`thumb_color` | 顏色（字串，`:233-235`） | 寫死 | ✓（子節點的 `BackgroundColor`） | ✓ theme override | FROSTLINE（撤離進度條的狀態色，規則未定）；HANDOFF 1213 點名的「血條」 | **Q2-B** |
| text_field `placeholder_color` | 顏色（字串，`:246`） | 寫死 | ✓（`TextColor`） | ✓ theme override | — | **Q2-B**（理由見第 5.2 節） |
| canvas `backdrop_color` | 顏色（字串，`:251`） | 寫死 | ✓（全螢幕節點的 `BackgroundColor`） | ✓ `set_color` | — | 不在本卡（第 5.4 節） |
| `rect.size_delta`、`anchor_min`／`anchor_max`、`pivot`、`min_*`／`max_*` | 數值 | 寫死 | ✓ `Node`（`:555`、`:565`、`:575`） | ✓ `set_size`、`set_anchor`、`set_pivot_offset`、`set_custom_minimum_size` | — | Q2-C |
| image `source_uv` | 數值×4 | 寫死（`:215`） | ✓ `ImageNode::rect`（`image.rs:40`） | ✓ `AtlasTexture::set_region`（`atlas_texture.cpp:95`） | —（圖示圖集還沒有） | Q2-C |
| fixed_step_list `item_step` | 數值×2 | 寫死（`:239`） | ✓（`Node` 的 gap） | ✓（Container 的 separation） | — | Q2-C |
| slider `minimum`／`maximum`／`step` | 數值×3 | 寫死（`:229-230`） | ✓（`bevy_ui_widgets` 的元件〔未逐行引用〕） | ✓ `Range::set_min`／`set_max`／`set_step`（`range.cpp:224`、`:241`、`:256`） | —（拆分數量框已改用 0～1 再換算，#474 核准頁第 3 節第 7 列） | Q2-C |
| image `texture`、文字的 `font` | 素材參照 | 寫死 | ✓ `ImageNode::image`（`image.rs:27`）、`TextFont::font` | ✓ `TextureRect::set_texture`（`texture_rect.cpp:223`）、theme override | FROSTLINE（物資圖示、地圖預覽；還沒有圖檔） | 不在本卡（第 5.4 節） |
| 文字樣式 `point_size` | 數值 | 寫死 | ✓ `TextFont::font_size`（`text.rs:775`） | ✓ `add_theme_font_size_override`（`control.cpp:4297`） | — | 不在本卡（第 5.4 節） |
| 對齊、`text_overflow`、`line_break` | 列舉 | 寫死 | ✓ `TextLayout`（`text.rs:137-139`） | ✓（`label.cpp:1169`、`:41`、`:1424`） | — | 不在本卡 |
| `rect.fit_content` | 布林×2 | 寫死 | ✓（`Val::Auto`） | ✓（size flags） | — | 不在本卡 |
| `pickable` | 布林 | 寫死 | ✓ `Pickable`（`bevy_picking/src/lib.rs:199`） | ✓ `set_mouse_filter`（`control.cpp:2659`） | — | 不在本卡 |

### 4.2 不是屬性值的欄位（不進這個機制）

| 欄位 | 為什麼不是 |
|---|---|
| `type`、`id`、`children`、清單的 `item_template`、`max_items` | 結構。兩家的結構改變都走生成與刪除，不是寫屬性；GYO 用 `visible` 與清單的列 |
| button、slider、text_field 的 `action`、`binding`；button 的 `activate_on`；text_field 的 `max_length`；canvas 的 `focus_order`、`default_focus`、`cancel_action`、`hover_moves_focus` | 行為的契約。驗證要對照 `actions`、`bindings` 的宣告；執行期改它屬於互動的設計，不是呈現 |
| `fonts`、`colors`、`design_canvas`（含 v7 的 `scale_mode`） | 文件層級的表與設定 |
| slider 的 `value_format` | 文字格式（同文字的 `format`），不是執行期值 |

## 5. 範圍（Q2）

### 5.1 三個選項

**Q2-A：機制＋`color` 型別＋物件形的三個顏色欄位**（panel `color`、image `tint`、`text_color`），約 **800～1100 行**，1 個 PR。
- 做的：`UiColorSource` 的 `Value` 種、`color` 型別、驗證與執行期的型別檢查、preview、v8。
- 點名的用例（tooltip 色塊）在裡面；「每一列各自的顏色」用 `item_field`，也在裡面。
- 只走 layout 解析這一條路，`UiNodeReads` 的形、繪製（`UiCompose.cpp`）都不用改。

**Q2-B（推薦）：Q2-A＋字串形的八個顏色欄位改型成 `UiColorSource`**（按鈕底色四個與退回鏈、slider 三色、`placeholder_color`），約 **1250～1650 行**，1 個 PR。
- 這八個欄位改型後，同時得到值來源與 `select`。
- 多做的：
  - `UiNodeReads` 加這些顏色；
  - 繪製改讀解析後的值；
  - 退回鏈改在解析後的顏色上退回；
  - 既有測試 23 行改寫法（第 8.3 節）。
- 會碰到〈後續小事〉第 150 行的「`UiNodeReads` 改成 variant」，那是 Module 審核卡的事。動工前要和主會話協調誰先改（第 12.3 節）。

**Q2-C：Q2-B＋數值的呈現屬性**（`point_size` 除外：`size_delta`、錨點、`pivot`、上下限、`source_uv`、`item_step`、slider 的範圍），約 **1900～2500 行**，2 個 PR。數值那個 PR 若在 Q2-B 之後才合併，文件升 v9（P5）。
- 多做的：
  - 版面、繪製、互動（`UiInteract.cpp:29-31`、`:82`）改讀解析後的值；
  - 執行期的合法性檢查：非有限、尺寸為負、`minimum >= maximum`、`step <= 0` 時，該元素略過；
  - `fit_content` 的軸錨點不收值來源（`UiValidation.cpp:187-196`）；
  - `tools/ui_editor` 的 `GizmoUnsupported`（`GizmoMath.cpp:290-298`）在這些屬性讀 binding 時不給拖。
- 數值的形照 `position` 現在的形（字面值與來源分兩個陣列），統一成 variant 交給〈後續小事〉第 173 行。

### 5.2 卡片的判斷：為什麼推薦 Q2-B

- **對照用例（P9）**：
  - Q2-B 多接的八個欄位，現在有 FROSTLINE 的用例：「出發」「準備」鈕依狀態的底色、撤離進度條的狀態色。HANDOFF 1213 點名的「血條」也是 slider 的 `fill_color`。
  - 這些用例要的是 `select`。在 sum type 的形下，欄位改型一次就同時得到 `select` 與值來源，不另外花成本。
  - 所以這些欄位不是「用不到的屬性」，而是現在靠疊元素繞過的屬性（第 1.2 節結論 3 (a)）。
- **對照機制原則**：
  - Q2-A 只走「layout 解析 → `UiNodeReads` 已有的欄位」這一條路，沒壓過「繪製改讀解析值」「退回鏈」這兩個解析點。
  - Q2-B 兩條都走過，機制的形在核准前就被各類顏色欄位試過，符合 HANDOFF `-mechanism-not-conservative`。
  - 使用者 1216 說「那時再定 N1 或 N0」，兩案都含所有顏色欄位；Q2-B 只少了 `backdrop_color`，理由見第 5.4 節。
- **`placeholder_color` 沒有點名的用例，為什麼還放進 Q2-B**：它和另外七個欄位同屬「字串形的顏色」。只留它一個字串欄位，就會留下「同類欄位寫法不同」的例外。它的成本是幾行：改型、驗證、繪製各一處。
- **Q2-C 不推薦**：數值屬性現在沒有用例；拆分數量框已經用 0～1 換算繞過。它還要改 `tools/ui_editor`，數值的形也還在等〈後續小事〉第 173 行的 variant 化。

### 5.3 不在本卡、但 FROSTLINE 會要的：清單每一列各自 `select`

- 大廳選中的那一列，五欄文字變橘（第 1.2 節結論 3 (b)）。
- 自然的寫法是讓 `select` 的鍵也能寫值來源的形：`{"select": {"item_field": "state", "cases": …}}`。這是本卡機制的小延伸，約 150～250 行（含 golden 與測試）；在 v8 之後才做，要升一版。
- 現在有替代：每欄疊兩個 text 切 `visible`。大廳是 FROSTLINE 排序第 4。
- 所以本卡不做，列進待開卡（第 12.2 節）。若使用者希望它進同一版（v8），可以在核准 Q2 時一起說，約加 150 行。

### 5.4 不在這一張的，與之後怎麼接

**之後要接的步驟都一樣**：把屬性的型別換成來源型別、接上它的解析點、文件升一版（P5）、補測試與突變。
- 一批的固定成本（升一版、golden、版本閘的測試）約 150～250 行。
- 同一版裡多接一個同類欄位，約 50 行；Q2-B 的八個欄位約 430 行，就是這樣算的。
- 所以同一時期要接的屬性，排在同一版接。

| 屬性 | 為什麼不在 | 之後怎麼接 |
|---|---|---|
| canvas `backdrop_color` | 沒有用例。它在根的層級、沒有清單項目；`tools/ui_editor` 把它當字串寫（`ElementKinds.cpp:305-306`、`Fragments.cpp:53`），改型會牽動工具 | 改型成 `UiColorSource`，同時改工具的那三行 |
| image `texture`、文字的 `font`（素材參照） | **風險不同**，主要在素材的生命週期，不在讀值：<br>• 現在貼圖由 `world_ui` 從繪製清單請求，handle 只增不放（`WorldUiModule.cpp:504-511`）；執行期的 id 若是幾百個物品圖示，handle 會一直累積<br>• 還要定：載入中畫什麼、載入失敗怎麼算<br>• Bevy 的 `ImageNode::image` 是遊戲持有的 `Handle`（`image.rs:27`），生命週期由遊戲管，這和「文件寫 id、UI 去請求」是兩種設計，要先選。字型同理<br>FROSTLINE 會用到（物資圖示、地圖預覽），但圖檔還沒有 | 另開一批「素材參照型別」：binding 加一個型別（id 字串，或遊戲給的 handle，那一批再選）；定 `world_ui` 的請求與釋放。本卡的機制不用改 |
| 文字樣式 `point_size` | **成本不同**：<br>• 字形圖集的設定（`engine/modules/text/include/engine/text/GlyphAtlas.hpp:26-33`）只有頁大小、留白、變更紀錄的上限，沒有淘汰；檔頭註解寫 renderer 只上傳、不清（`:9-13`）<br>• 每個新的字級都會點陣化一套字形，字級若隨動畫連續變化，圖集會無上限地長 | 先定圖集的策略 |
| 列舉（對齊等）、`fit_content`、`pickable` | 沒有點名的需求 | 同修訂 1：<br>• 列舉：加「列舉」型別<br>• `fit_content`：把 `UiValidation.cpp:187-196` 的靜態檢查改到執行期<br>• `pickable`：`world_ui` 每幀同步元件，UI-13 |

### 5.5 卡片判（範圍內的細節）

1. 只有顏色屬性能讀 `color` 型別（第 3.5 節）。
2. 新型別加在 variant 的最後，既有的 index 不動（第 3.3 節）。
3. （Q2-B）字串形欄位讀到字串時是 `Color` 種，寫回照舊寫字串；寫成物件的照物件寫回。v1～v7 的檔讀出、寫回、再讀出不變。
4. （Q2-B）按鈕底色的退回鏈在解析後的顏色上退回：`normal` 讀 binding 時，沒寫的 `focused` 也是那個顏色。
5. （Q2-C）`fit_content` 為真的那一軸，錨點不收值來源，驗證拒絕。
6. 屬性的來源是三選一的 sum type，不用「元素上一張來源表」（第 3.4 節）。
7. 值來源寫成 `{"binding": …}`，和其他屬性同形，不用修訂 0 的 `{"value": …}` 包一層（第 3.2 節）。

## 6. 對既有使用者的影響

### 6.1 文件與 hash

- 既有的 `gyo.ui` 檔（v1～v7）不用改，讀出與畫出的結果都不變。
- hash／summary 不受影響（P4）。`UiBindings` 多一種值，不進 summary。

### 6.2 C++ 使用者

- `UiBindingValue`、`UiScalarValue` 多一個型別：
  - 用 `std::get`、`get_if`、`holds_alternative` 的程式不受影響；
  - 對它們做窮舉 `std::visit` 的要多處理一個型別。repo 裡只有 `ui` Module 自己（`UiLayout.cpp:93`、`:667`；`UiSerialization.cpp:433`、`:442`）；
  - 遊戲用 `==` 比較 binding 的值（`InventoryScreen.cpp:516`），不受影響，因為 `UiColor` 有 `operator==`。
- `UiColorSource` 多一個種：
  - 對 `UiColorSourceKind` 做 switch 的地方都在 `ui` Module 內；
  - 用 `UiColorSourceKind` 或建構 `UiColorSource` 的，`ui` Module 以外沒有。
- （Q2-B）八個字串欄位改型成 `UiColorSource`：
  - `ui` Module 以外用到它們的，只有 `tests/common/ui/` 的 23 行（第 8.3 節）；
  - `world_ui`、`world_performance_overlay`、`tools/ui_editor`、遊戲都沒用到。
  - 遊戲的 `fillColor`（`Overhead.hpp:42`）是遊戲自己的頭頂血條設定，不是 gyo.ui 的欄位。
- `positionSources` 不動，所以讀它的 `tools/ui_editor`（`GizmoMath.hpp:98`、`GizmoMath.cpp:294`、`Canvas.cpp:106`、`:162`、`Inspector.cpp:105`；`tests/ui_editor/GizmoTests.cpp:194-212`；`tests/ui_editor/mutations.json:246`、`:259`）與遊戲測試（`tests/object_fps_pvp/client/InventoryScreenTests.cpp:423`）都不受影響。

## 7. Q1　路線

**用遊戲講**：tooltip 的色塊要畫物品的顏色，遊戲每幀都知道「現在 hover 的是哪個物品、它是什麼顏色」。四條路的差別，在遊戲把這個顏色交給 UI 的方式。下面的行數都用 Q2-A 的範圍算：三個物件形顏色欄位，含測試、突變、文件。

**A：在元素實體上加遊戲寫的 override 元件，繪製時有它就用它**，約 **250～350 行**。
- 遊戲的寫法：從 `UiRootState::nodes` 找到 `inv_tip_swatch` 的實體，每幀插入元件。
- 格式不升版，`UiBindingValue` 不動。
- 代價：
  - 一個屬性有兩個寫者：文件的來源經 layout 寫 `UiNodeReads`，遊戲寫 override。要定 Godot 那樣的優先層，而 Bevy 本身沒有這一層。
  - 另外三項同 Q1-B。

**B：在元素實體上加遊戲寫的來源元件，由 layout 解析進 `UiNodeReads`**（Bevy feathers `ColorSwatchValue` 的形），約 **350～500 行**。
- 遊戲的寫法同 A，但只有 layout 寫 `UiNodeReads`，寫者只有一個。規則是「實體上有來源元件，就蓋過文件的來源」。
- 格式不升版。
- 代價：
  - 和 UI-9 衝突：換文件、換畫布時，元素實體全部重生，掛在舊實體上的元件不保留，遊戲要偵測重生，再寫一次。
  - 清單的列不在 `UiRootState::nodes` 裡（`UiRoot.hpp:116-119`），遊戲要沿 `ChildOf` 找。tooltip 不是列，現在碰不到；稀有度 tint 那種每一列的顏色會碰到。
  - 和文字、`visible`、`position` 的接法不一致：那些都是 `UiBindings.Set`，這是另一套 API。文件看不出這個屬性由遊戲給，驗證和預覽都管不到。

**C：值來源讀 binding 或清單欄位（第 3 節，推薦）**，約 **800～1100 行**。
- 遊戲的寫法：`bindings.Set("item_color", Ui::UiColor{…})`，和現在寫 `inv_tip_text` 一樣。
- 優點：
  - 寫者只有 layout System；屬性的來源三選一，沒有疊在一起的情形；
  - 換文件、列的生成都照舊，因為 binding 在根上；
  - 每一列的顏色用 `item_field`，遊戲不用找實體；
  - 同一幀生效（UI-10）；
  - 驗證、預覽都管得到。
- 代價：要升 v8；行數多在格式、驗證、preview、golden 與它們的測試。

**D：同 C，但顏色不加型別，用 `string` binding 放 `"#RRGGBB"`**，約 **650～900 行**。
- 代價：
  - 每幀要解析字串；
  - 型別錯（給了一段不是顏色的文字）要到執行期才知道；
  - 驗證分不出「這個 string binding 是顏色還是文字」，「只有顏色屬性能讀顏色」這條守不住；
  - 別家都是有型別的顏色。
- 精度不算代價：畫的時候本來就量化成 sRGB 8 位（P6）。
- 不推薦。

**屬性與型別變多時**（卡片判）：
- C 的成本是：每種屬性型別一個來源型別，每種值型別一個 binding 型別與 variant 成員；解析、驗證、版本閘都共用。
- A、B 每類屬性要一個元件。重生後的補寫、清單列的查找、文件與驗證看不到，這些都隨屬性的數量增加。

**推薦 C**。

## 8. 測試、突變、行數、停止線

### 8.1 測試（`tests/common/ui/`，標籤 `cpu`）

**Q2-A**：
- 資料契約：
  - `golden_v8` 讀出、寫回、再讀出相同；
  - v7 文件寫了 `color` 型別、顏色的值來源 → `UnsupportedVersion`，指到該欄位；
  - `preview` 的 hex 讀寫。
- 驗證：
  - 值來源讀到非 `color` 的 binding 或清單欄位 → `BindingTypeMismatch`；
  - `item_field` 寫在樣板外 → 拒；
  - 文字、`compose`、`select` 的鍵、slider／list／text_field 的 `binding` 讀到 `color` → 拒。
- 執行期：
  - panel 填色、image tint、文字顏色由 binding 給；
  - 清單三列各給不同的 `item_field` 顏色，畫出三種顏色；
  - 執行期給錯型別 → 該元素略過，其他照畫。
- `world_ui` 端到端：
  - `UiBindings::Set` 一個顏色，同一幀的繪製清單跟著變；
  - 下一幀換值，跟著換；
  - 換文件後不用再寫一次。

**Q2-B 加**：
- 八個字串欄位都收 `select` 與值來源；寫字串的 v1～v7 檔讀出、寫回不變；
- 按鈕四個狀態的退回鏈在解析後的顏色上退回；
- slider 三色、placeholder 由 binding 給時，繪製跟著變。

**Q2-C 加**：
- 數值屬性由 binding 給時，版面跟著變；
- slider 的 `maximum` 由 binding 給時，畫的比例、鍵盤調整、指標拖動的上限都跟著變；
- 不合法的值 → 該元素略過；
- `GizmoUnsupported` 不給拖。

### 8.2 突變（`docs/architecture/target/v2/scripts/ui_mutations.json`，card-flow 第 4.3 節）

- **條款突變**：人手寫，不計入上限、全部跑；每條帶 `guards`，對到 UI-17 的條文。

  Q2-A 約 7 條：
  1. v8 的版本閘；
  2. 值來源的型別比對；
  3. 只有顏色屬性能讀 `color`；
  4. `item_field` 在樣板外被拒；
  5. 執行期給錯型別時略過；
  6. `Value` 種不讀具名色；
  7. `color` preview 的 sRGB 轉換。

  Q2-B 加約 3 條：
  1. 字串欄位寫回保持字串；
  2. 退回鏈在解析值上退回；
  3. 繪製讀解析值，不讀名字。

  Q2-C 加約 4 條：
  1. 數值的合法性；
  2. 互動讀解析值；
  3. `fit_content` 的軸拒值來源；
  4. gizmo 不給拖。

  動工後實際寫的（Q2-B＋清單每一列各自 `select`，審查修正後 19 條，`ui-v8-*`）：
  1. 版本閘 5 條：`color` 型別的 binding、`color` 的清單欄位、值來源、字串欄位寫 `select`、以清單欄位 `select`（`*-v7-accepted`）；
  2. 型別 2 條：值來源不比型別（`ui-v8-value-type-unchecked`）、`select` 的清單欄位不限 `boolean`（`ui-v8-select-field-any-type`）；
  3. 寫回與 preview 5 條：名字寫成物件、`color` 值寫成白、preview 不解碼、preview 與清單 preview 的顏色超出 [0,1] 也通過；
  4. 解析與繪製 7 條：值來源畫成白、值來源不讀這一列、`select` 不讀這一列、按鈕背景不解析、滑軌拿成滑塊的顏色、placeholder 的顏色不畫、文字讀 `color` 時什麼都不顯示。

  審查後拿掉 `ui-v8-text-reads-color`（卡片判 1 推翻，見「審查後的修正」）。

  文字的 `select` 收 `item_field` 之後加 3 條（共 22 條）：`ui-v8-text-select-field-as-binding`、`ui-v8-text-select-not-per-row`、`ui-v8-text-select-field-written-as-binding`。文字與顏色的 `select` 從此寫成同一行 `SelectionKey(…, source.selection, item)`，`ui-v8-select-not-per-row` 的 `find` 補上前一行 `case UiColorSourceKind::Select: {` 才唯一（同一個突變、同一個 `expect`）。

  計畫裡的「`item_field` 在樣板外被拒」由 v4 起既有的 `ValidateValueReference` 守（它的突變已在清單），不另寫；「執行期給錯型別時略過」的唯一寫法是讓型別比對一律通過，接著 `std::get<UiColor>` 丟例外、程式結束，`expect` 對不到，不寫成條款突變，由測試 `[ui-v8-runtime-type]` 守。
- **其餘**：照 card-flow 第 4.3 節的三種選取（改動行上的、本批新加或改過的、殺它的測試本批改過的），在上限內自動產生。被上限切掉的，逐條列在核准頁。

### 8.3 既有測試要改寫法的地方（改判定的檢證；只有 Q2-B 起才有）

八個字串欄位改型成 `UiColorSource`，斷言與設定要從「字串」改成「`UiColorSource` 的 `color`」。

| 測試 | 行 | 守的性質 | 放寬的面 | 收緊的面 | 放寬的性質由誰守 |
|---|---|---|---|---|---|
| `UiContractTests.cpp` | `:514`、`:517`、`:523-525`、`:735`、`:738`（7 行；動工後行號 `+2`） | reader 讀到的顏色名與退回鏈、v6 的 `hovered` 寫了才有 | 無（同一個值，換成讀 `.color`） | 無 | — |
| `UiContractTests.cpp`（動工後補） | `:157`（1 行 → 2 行） | 清單樣板裡的互動元素被拒（這一行只是把樣板元素設成按鈕的準備） | 無（同樣的三個名字，寫成 `UiColorSource`） | 無 | — |
| `UiContractTests.cpp`（動工後補，**改判定**） | `:200-201`、`:214`（版本表） | 不支援的版本被拒、支援的版本讀得進 | 8 從「拒」變成「收」（v8 是這張卡的版本） | 9 從沒測變成「拒」（`UnsupportedVersion`、`/version`） | v8 的內容由 `ColorContractTests.cpp` 的 golden 與 v7 閘門 12 案守；「不支援的版本被拒」由同一個測試的 0、9、-1 守 |
| `UiValidationRuleTests.cpp` | `:286`、`:288`、`:290`、`:316`、`:318`、`:320`、`:322`、`:368`、`:370`（9 行） | 不存在的顏色名被拒（`kMissing`） | 無 | 無 | — |
| `UiValidationRuleTests.cpp`（動工後補，核准帶來的） | `:268`（1 行） | 選的顏色名不存在被拒 | 無（`select` 的鍵從字串改成 `UiValueReference`，因為清單每一列各自 `select`） | 無 | — |
| `UiContractTests.cpp`、`UiValidationRuleTests.cpp`（文字的 `select` 收 `item_field` 帶來的） | `:268`、`:254`（各 1 行） | 文字的 `select` 的 binding 不是布林或列舉被拒（`BindingTypeMismatch`）、不存在被拒（`MissingReference`） | 無（`selectionBinding` 字串改成 `selection` 的 `UiValueReference`） | 無 | — |
| `RuntimeTests.cpp` | `:512-513`、`:583-584`、`:598-599`（6 行） | 程式組出的文件留空時，執行期照退回鏈取色 | 無 | 無 | — |
| `TextFieldTests.cpp` | `:173`（1 行） | placeholder 的顏色名 | 無 | 無 | — |

- 證據：改寫前後同一組案例的結果，放主 checkout 的 `build/evidence/v8-arch-gyo2-ui-runtime-color/`。
- 實作時若發現別的斷言也要改，照這張表補，並列在合併前核准頁。
- Q2-A 沒有要改的既有測試。
- 既有突變 5 條改錨到新程式（同一個突變、同一個 `expect`）：`ui-unwritten-written`、`ui-state-color-no-fallback`、`ui-hovered-fallback-focused`、`ui-editing-not-pressed`、`ui-v6-hovered-v5-accepted`。原本的 `find` 是名字（字串）的寫法，名字改成解析後的顏色後找不到。
- 突變跑完後再改錨 1 條：`ui-color-name-empty-accepted`（守 `[ui-color-name-empty-refused]`，`RuntimeTests.cpp` 不動）。v8 起「沒寫」是 `std::optional` 的空，空字串不再代表沒寫，reader 另擋空名字的判斷成了多餘（突變存活），所以拿掉，改由驗證的「名字不在 `colors`」拒絕；突變改成「驗證放過空名字」。設計審查補看（`ce81c54e8..4fa5dc316`，blocker 0、should 0）後，`RuntimeTests.cpp:562` 只改註解的理由，斷言不動。

### 8.4 行數估計（additions＋deletions，含測試、突變、文件）

| 項目 | Q2-A | Q2-B 加 | Q2-C 加 |
|---|---|---|---|
| 產品程式：`UiColorSource` 的 `Value` 種、codec、寫回、驗證、v8 | 105 | — | — |
| 產品程式：`color` 型別（binding、清單欄位、variant、preview、比對、「只有顏色屬性能讀」） | 110 | — | — |
| 產品程式：接上屬性的解析點 | 15（`EvaluateColor`） | 185（八個欄位改型、`UiNodeReads`、繪製、退回鏈） | 260（數值、互動、合法性、gizmo） |
| 測試（含 `golden_v8` 約 170 行） | 550 | 250（含第 8.3 節 23 行的改寫） | 350 |
| 突變（條款） | 60 | 30 | 40 |
| 文件（`ui.zh-Hant.md` 第 4.1、5、6 節，UI-17） | 50 | 10 | 15 |
| **合計** | **約 890**（區間 800～1100） | **+約 475**（累計 1250～1650） | **+約 665**（累計 1900～2500） |

校準：#614 的 v7（`git show --stat 34e347c2e`，一個列舉＋版面）是 566＋35＝601 行。其中產品程式 92、測試約 400（golden 159 加其他測試 246）、突變 78、文件 26。

### 8.5 PR 怎麼拆、停止線

```
本卡
├─ Q2-A：PR 1 ＝ 全部（就是 #518）            停止線：改動超過 1650 行
├─ Q2-B：PR 1 ＝ 全部（就是 #518）            停止線：改動超過 2475 行
│         不拆，理由：同一版的格式要一次進 master（P5）；拆成兩個，第二個就要升 v9。
│         落在 2000～2475 之間也不拆，照 card-flow 第 4.6 節寫明理由。
└─ Q2-C：PR 1 ＝ Q2-B 的全部（#518）          停止線同上
          PR 2 ＝ 數值屬性（升 v9；依賴 PR 1） 停止線：本 PR 改動超過 1000 行
```

停止線是各區間上限的 1.5 倍。PR 1 一合併，背包那條線就能接色塊。

### 8.6 停止條件（碰到就停下回報主會話）

1. 第 8.5 節的停止線。
2. 要改 Kernel、`ui_render`、`world_ui` 的排程或 System 的先後。
3. 既有 golden（v1～v7）或既有的 `gyo.ui` 檔，讀出或畫出的結果要變。
4. 第 8.3 節以外的既有測試，期望值或寫法要改。
5. 要動 hash／summary（P4 不成立）。
6. 要改遊戲、遊戲的測試，或（Q2-A、Q2-B）`tools/ui_editor`。
7. 某個顏色欄位要用 `ParseColorSource`、驗證的顏色檢查、`WriteColorSource`、`EvaluateColor` 以外的函式，才讀得了、驗得了、寫得回或解析得了（機制的形不對）。
8. 要改 `positionSources` 的型別。

時間盒：不適用。這是實作，靠停止條件（card-flow 第 4.4 節）。

## 9. 模型與檔位、審查

上段的批次，照 `agents/navigator.md`〈計画が割り当てるモデル〉，不用小模型。

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus／high | 上段；high 是既有設計之上的實作（gearbox） |
| 設計審查 | Opus／high | card-flow 第 3 節。看三件事：一個屬性只有一份來源、值走 binding、每個顏色欄位只用共用的四個函式 |
| 純淨 Code Review | Fable／high | Engine 的機構屬機構級（`agents/navigator.md`〈純粋な Code Review〉）；只給 git 範圍。Fable 不能用時改用 Opus，並寫進核准頁 |
| 檢證者（第 8.3 節的改寫） | Opus／high | 跟實作者；navigator：檢證者不用小模型 |
| 突變的執行 | 無模型（腳本） | — |

突變與審查同時跑，排在最後一輪 L1 之前（card-flow 第 1 節）。

## 10. 完成條件

- push 前的本機檢查有通過紀錄（card-flow 第 4.1 節）。
- L1 綠：Windows、Linux（card-flow 第 5.2 節）。
- 突變：條款突變全部跑完，選取的突變在上限內跑完，存活都已分類（card-flow 第 4.3 節）。
- 文件：
  - `ui.zh-Hant.md` 更新第 4.1 節（v8）、第 5 節（UI-17）、第 6 節；
  - 過程、數字、合併前核准頁寫在 PR 說明，不寫 dev_log。
- 新 Design Invariant 草案 UI-17：
  - 顏色屬性的來源三選一：具名色、`select`、值來源。layout 一次解析；畫、互動、同一幀的查詢都用同一份結果。
  - 值來源只讀宣告為 `color` 的 binding 或清單欄位；`color` 只有顏色屬性能讀。驗證與執行期都檢查。
  - v1～v7 的文件寫了 v8 的寫法，就是 `UnsupportedVersion`；寫字串的欄位照舊寫回字串。
- 合併前核准頁（PR 說明的一節）。

## 11. 要使用者定的

### Q1　怎麼把顏色從遊戲交給 UI：A（實體上的 override 元件）／B（實體上的來源元件）／C（值來源讀 binding，推薦）／D（字串 hex 的 binding）

(a) **哪張卡、什麼事**：「任務卡」gyo.ui 執行期取值（#518）解凍後的修訂 2（2026-12-25）要動工前核准。

(b) **現在會怎樣**：
- 背包 tooltip 的名字前面，沒有物品顏色的小方塊。
- 遊戲已經算好顏色（`InventoryTooltip.hpp:121-126`），但沒有路交給 UI：`gyo.ui` 的顏色只能寫具名色，或從具名色裡挑。

(c) **為什麼要決定**：選的是 Engine 對外的接法，也就是公開介面與資料契約。之後所有「遊戲給 UI 的值」都照這條路走。

(d) **差別與代價**（用 tooltip 色塊講；行數都是「三個顏色欄位，含測試」）：

| 選項 | 遊戲怎麼給 | 行數 | 代價 |
|---|---|---|---|
| A | 找到色塊的實體，每幀插一個 override 元件 | 250～350 | 一個屬性兩個寫者，要定優先層；另外同 B 的三項 |
| B | 同 A，但插的是「來源元件」，由 layout 讀（Bevy feathers 的形） | 350～500 | 換畫布時元件會消失，要補寫；清單每一列找不到實體；文件、驗證、預覽都看不出這個顏色由遊戲給 |
| C | `bindings.Set("item_color", 顏色)`，和現在寫 tooltip 的文字、位置一樣 | 800～1100 | 文件要升 v8；行數多在格式與驗證 |
| D | 同 C，但顏色寫成 `"#RRGGBB"` 字串 | 650～900 | 每幀解析字串；型別錯要到執行期才知道；驗證分不出顏色和文字 |

(e) **建議**：C。
- 和現在所有「遊戲給 UI 的值」同一條路（P2、P3）；換畫布、清單的列都不用特別處理。
- B 是 Bevy 字面的形，但 GYO 的元素會重生（UI-9），列也找不到實體，遊戲要多寫找實體與補寫的程式。
- C 多出來的行數換到的是：文件看得出、預覽看得到、錯了讀檔就報。

(f) **文件**：本宣告第 7 節（四條路）、第 3 節（C 的機制）、第 2 節（別家對照）。

### Q2　這次讓哪些屬性收值來源：A（三個物件形顏色）／B（再加八個字串形顏色，推薦）／C（再加數值）

(a) **哪張卡、什麼事**：同 Q1。修訂 1 的 N0、N1，在解凍後照現在的需求重寫成三案：
- 原 N0（所有顏色）大致是 Q2-B，`backdrop_color` 移出；
- 原 N1（所有顏色＋數值）是 Q2-C；
- Q2-A 是新加的最小一案。

(b) **現在會怎樣**：
- 等著用的是 tooltip 色塊（panel 的 `color`）。
- FROSTLINE 的「出發」「準備」鈕底色、撤離進度條的狀態色，按鈕底色和 slider 顏色是字串，不能依狀態挑，現在只能疊兩、三個元素切 `visible`（第 1.2 節）。

(c) **為什麼要決定**：使用者的核心是「做成機制化，能提供功能」；主會話要求「不為用不到的屬性擴大」；使用者 1216 說「那時再定 N1 或 N0」。三者要在一個範圍上對齊。

(d) **差別與代價**：

| 選項 | 收值來源的屬性 | 行數 | PR | 代價 |
|---|---|---|---|---|
| A | panel `color`、image `tint`、`text_color` | 800～1100 | 1 | 字串形的顏色欄位照舊不能給值、也不能 `select`；FROSTLINE 的按鈕、進度條狀態色繼續疊元素；機制只走過一個解析點；之後補要再升一版（約 150～250 行起） |
| B | A＋按鈕底色四個、slider 三色、`placeholder_color`（同時得到 `select`） | 1250～1650 | 1 | 既有測試 23 行改寫法；要和 Module 審核卡協調 `UiNodeReads`（〈後續小事〉第 150 行） |
| C | B＋尺寸、錨點、pivot、上下限、uv、列距、slider 範圍 | 1900～2500 | 2（數值的升 v9） | 數值現在沒有用例；要改 `tools/ui_editor`；數值的形還在等 variant 化（〈後續小事〉第 173 行） |

三案都不含：`backdrop_color`、貼圖與字型、清單每一列各自 `select`（第 5.3、5.4 節）。

(e) **建議**：B。
- 八個字串欄位有 FROSTLINE 的用例，也是 HANDOFF 1213 點名的「血條」；改型一次就同時得到 `select` 與值來源。
- 它同時走過 layout 與繪製兩個解析點，機制在核准前就被試過，符合使用者「保守的選項會被上層蓋住」的原則。
- 和 1216「N1 或 N0」的下限只差 `backdrop_color`，它沒有用例，又會牽動工具。
- 主會話要的「不擴大」，在 B 也成立：沒有點名用例的數值屬性與貼圖都沒有放進來。
- 附帶一個選擇：若希望大廳的「每一列各自 `select`」也進 v8，核准 B 時一起說，約加 150 行（第 5.3 節）。

(f) **文件**：本宣告第 5 節（三案、推薦的理由、不做的）、第 1.2 節（FROSTLINE 對照）、第 4 節（全部屬性的現況表）、第 8.4、8.5 節（行數與 PR）。

### 卡片判的（不是使用者的話，可以推翻）

第 5.5 節的七條，以及第 1.1 節「tooltip 字色看起來不需要本卡」（交主會話確認，第 12.1 節）。

## 12. 交主會話、待開卡、〈後續小事〉

### 12.1 交主會話

- （2026-12-25 核准時已結：字色由背包卡做，主會話登記。色塊的遊戲端接線本卡不做：`pvp_inventory.json` 與 `InventoryScreen.cpp` 是背包頁正在排隊的程式，本卡只交付 Engine 與它的測試。）
- **批次表〈後續小事〉第 234 行那一列，看起來可以拆成兩件**（第 1.1 節）：
  - tooltip 字色與「名字、說明分成兩個 text」不需要本卡，用具名色現在就能做。名字要固定一行，否則會和說明重疊。
  - 色塊等本卡 PR 1 合併，要做三件事：`pvp_inventory.json` 從 v5 升到 v8；加一個 `color` binding 與色塊 panel；遊戲多寫一行 `Set`。
  - 為什麼 #474 把字色綁在 #518，沒寫出來，請主會話向背包那條線確認後再拆。

### 12.2 待開卡清單

| 項目 | 觸發 |
|---|---|
| 背包 tooltip 色塊接上（背包線） | `v8-arch-gyo2-ui-runtime-color` 合併後 |
| 清單每一列各自 `select`（`select` 的鍵收 `item_field`） | 已併進 v8：顏色在動工前核准、文字在合併前核准頁之後（見「文字的 `select` 也收 `item_field`」）。不再開卡 |
| 素材參照型別（貼圖、字型的值來源；`world_ui` 的請求與釋放） | FROSTLINE 結算頁的卡（`v8-product-pvp-extraction-loop` 之後）或大廳的卡開卡時，若使用者已提供物資圖示或地圖圖檔 |
| 數值屬性、`backdrop_color` 收值來源（Q2 沒選 C 時） | 下一次發 release：清點有沒有點名的用例 |

### 12.3 〈後續小事〉裡和本卡有關的列（card-flow 第 2 節）

用批次代號，以及 `gyo.ui`、`engine/modules/ui`、`UiNodeReads`、`UiLayout`、`UiCompose`、`UiDocument`、`ui_editor` 搜過〈後續小事〉的整列：

| 列 | 判斷 |
|---|---|
| 第 234 行：I4-ui 的色塊與 tooltip 字色 | 本卡就是它在等的那張；本卡不做遊戲端（P7），見第 12.1 節 |
| 第 150 行：`UiNodeReads` 改成 variant 等（#491 帶到後續） | 明寫不做：屬於 Module 審核卡。Q2-A 不改 `UiNodeReads` 的形；Q2-B 會加欄位，動工前和主會話協調先後。若 Module 審核卡先做，本卡照它的新形加 |
| 第 173 行：gyo.ui 純淨 Code Review 的七條結構建議（含「`position` 改用 variant」「版本門檻集中成表」） | 明寫不做：屬於 Module 審核卡。本卡的 sum type 形和「改用 variant」同方向；`position` 不動，留給它。v8 的版本閘照現行寫法加，不集中成表 |
| 第 238 行：遊戲改用 Engine 預設字型（要改 ui loader 的引用規則） | 不做：是字型的引用規則，不是屬性的來源。和第 5.4 節的「素材參照型別」相鄰，那一批開卡時一起看 |
| 第 78 行：gyo.ui 框的繪製（9-slice 等，還不是決定） | 不做：是繪製指令的事。它提到的「稀有度用白框＋tint」若成真，會用到 Q2-A 起就有的 image `tint`＋`item_field` |
| 第 244 行：#526 ui_editor 的後續 | 不做：本卡（Q2-A、Q2-B）不改 `tools/ui_editor` |
