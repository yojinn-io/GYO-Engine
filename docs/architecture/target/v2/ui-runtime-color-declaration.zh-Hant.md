# 事前宣告：gyo.ui 的顏色可以在執行期由遊戲給（`v8-arch-gyo2-ui-runtime-color`）

更新：2026-12-13（新頁）。Owner：架構（GYO2 主會話開的任務卡）。**狀態：等動工前核准**。
屬上段（動到 `gyo.ui` 文件格式＝資料契約、`GYO::Engine::Ui` 的公開型別），所以先交宣告、核准後才實作。

上層決定：HANDOFF `v8-arch-gyo2-1213-ui-runtime-color-a`（使用者 2026-12-13，卡片 brief 轉述；寫這頁時 gyo2 的 HANDOFF 還沒有這一列，以主會話的記錄為準）：`gyo.ui` 要支援執行期給的顏色，做成 Engine 機制。不採用 C（把物品顏色抄進 UI 文件的調色盤）、不採用 B（不畫色塊）。

**用詞**：「卡片判」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可以推翻。

## 0. 根據與讀的版本、時間估計

- 讀的版本：gyo2 `3b35159a0`；Bevy `6a911653f`（`~/Code/GitHome/bevy`）；Godot `94fc09c`（`~/Code/GitHome/godot`）。Unity UI Toolkit 的 runtime binding 只憑一般知識〔知〕。
- 時間估計（實作段，含測試、突變、審查、文件）：Q2 選 S1 約 **26 h**，選 S2 約 **38 h**（第 7 節）。

### 0.1 前提表

| # | 前提 | 誰定的 | 掛在上面的決定 |
|---|---|---|---|
| P1 | 每個 UI 元素是一個實體（`UiNode`） | 使用者 2026-12-10 選 B（HANDOFF `-1210-482-ui-node-model-b`） | 路線 A 做得到（元件掛在元素實體上） |
| P2 | 遊戲和 UI 交換值走根上的 `UiBindings`；這是對 Bevy 已登記的偏離（`ui.zh-Hant.md` 第 3.1 節末：「binding 是根上的 `UiBindings`（Bevy 沒有，一個 System）」） | 架構（`ui.zh-Hant.md` 第 4.6 節） | 路線 B 的一致性 |
| P3 | 元素的顯示、位置由 binding 決定（v4 的 `visible`、`position` 值來源） | 使用者（HANDOFF `v8-research-ingame-info-q1-q5` Q5 A） | 「值從遊戲來就走 binding」已有先例 |
| P4 | UI 不是決定性狀態：`UiRoot`、`UiBindings`、`UiNode`、`UiNodeReads` 都是 `kInSummary = false`（`UiRoot.hpp:9-10`、`:39`、`:57`；`UiLayout.hpp:112`） | 架構（UI 宣告） | 兩條路都不影響 hash／summary |
| P5 | 版本規則：新欄位升一版；舊版文件寫了新欄位是 `UnsupportedVersion`（指到該欄位）；寫了才寫回（v3～v6 的慣例，UI-2、UI-15） | 架構（`ui.zh-Hant.md` 第 4.1 節） | 路線 B 要升 v7，既有文件不動 |
| P6 | `UiColor` 是 linear RGB＋linear alpha；文件寫的是 sRGB hex（`UiTypes.hpp:78-80`、`UiColor.cpp:34-58`） | 架構 | 遊戲給的值是 linear；文件裡的 preview 寫 sRGB hex |
| P7 | 本卡只做 Engine／Module 的機制；#474 的色塊由 #474 在本卡合併後接上 | 主會話（卡片 brief） | 不改遊戲 |

## 1. 先用遊戲講

背包的 hover tooltip：名字前面一個小方塊，畫這個物品自己的顏色（`items/*.json` 的 `look.color`，執行期在 `ItemLook.color`）。步槍是灰綠、醫療包是紅。

現在 `gyo.ui` 的顏色只有兩種寫法（`UiDocument.hpp:128-137`）：
- `{"color": "gray"}`：文件裡寫死一個具名色。
- `{"select": {"binding": "slot_state", "cases": {"empty": "gray", "full": "green"}}}`：用 boolean／enum binding 從具名色裡挑。

兩種都只能挑文件 `colors` 裡已有的名字。物品有幾百種顏色、由物品資料決定，文件裡不可能列；所以 tooltip 的色塊畫不出來（I4-ui #474 宣告第 4.5 節「顏色」一列停在這裡）。

背包格子（`fixed_step_list` 的一列）將來要畫物品色時是同一個問題，而且更難：`select` 只讀根上的 binding（`UiLayout.cpp:107-122` 的 `SelectionKey`），清單每一列不能有自己的顏色。

## 2. 別家對照（AGENTS §2.1）

| 項目 | Bevy（主參考） | Godot | GYO 現在 |
|---|---|---|---|
| 顏色放哪 | 每種顏色一個元件，掛在節點實體上：`BackgroundColor(pub Color)`（`bevy_ui/src/ui_node.rs:2561`）、`BorderColor`（`:2588-2593`）、`TextColor(pub Color)`（`bevy_text/src/text.rs:1492`）、圖片 tint `ImageNode::color`（`bevy_ui/src/widget/image.rs:23`） | 節點的屬性：`CanvasItem::set_modulate`（`scene/main/canvas_item.cpp:563-570`）、`ColorRect::set_color`（`scene/gui/color_rect.cpp:36-43`） | 文件的 `UiColorSource`，layout System 解析後寫進元素實體的 `UiNodeReads`（`UiLayout.hpp:111-119`），composition 照它畫 |
| 執行期誰寫 | 遊戲直接寫元件；渲染抽取看 `Changed<BackgroundColor>`（`bevy_ui_render/src/lib.rs:456`） | 遊戲直接呼叫 setter | 只有 layout System 寫 |
| 「主題色」與「值」 | feathers 用兩種**來源元件**，由 System 解析成同一個顏色元件：主題 token `ThemeBackgroundColor`（`bevy_feathers/src/theme.rs:192-196`）由 `update_theme` 寫進 `BackgroundColor`（`:233-262`）；色塊的值 `ColorSwatchValue(pub Color)`（`controls/color_swatch.rs:53-56`）由 `update_swatch_color` 寫進子節點的 `BackgroundColor`（`:111-127`） | 主題色是查表，每個節點可以蓋一層 override：`get_theme_color` 先看 `theme_color_override`（`scene/gui/control.cpp:3999-4004`），`add_theme_color_override` 寫進去（`:4303-4307`） | 具名色＋`select` ≈ Bevy 的主題 token；**沒有「值」這一種來源** |
| 清單每一項的顏色 | 每一項是實體，各自的元件 | `ItemList` 不用節點，逐項給色：`set_item_custom_bg_color`、`set_item_custom_fg_color`（`scene/gui/item_list.h:276`、`:279`） | 列的元素是實體，但顏色來源不收 `item_field` |
| 兩個來源寫同一個顏色時 | 沒有規則：`update_theme` 在主題換時覆蓋（`theme.rs:245-249`），遊戲先前寫的就沒了 | override 層固定優先於主題（`control.cpp:3999-4004`） | — |
| 資料綁定 | 沒有（ECS 本身就是） | 沒有 | Unity UI Toolkit 的 runtime binding 把 `style.backgroundColor` 綁到資料來源的 `Color` 屬性〔知〕：有型別的顏色 binding |

看到的事：
1. 兩家都讓**每一種**顏色在執行期可寫（Bevy：每種顏色是元件；Godot：每個主題色都能 override）。
2. Bevy 的形不是「遊戲直接寫最後的顏色」一種，而是「來源元件 → System → 顏色元件」：主題 token 和色塊值是兩種來源。GYO 的 `UiColorSource → layout System → UiNodeReads` 是同一個形，缺的是「值」這種來源。
3. 兩個寫者寫同一個顏色要有優先規則（Godot 的 override 層）；Bevy 沒定，feathers 自己會蓋掉。

## 3. 選項與推薦

### Q1　路線

**A．照 Bevy 字面：元素實體上加一個遊戲寫的顏色元件**（例如 `UiNodeColorOverride{fill, text}`，composition 有它就用它）。
- 格式不升版，`UiBindingValue` 不動。
- 一個顏色兩個寫者（文件的來源經 layout 寫 `UiNodeReads`，遊戲寫 override），要定 Godot 那樣的優先層；Bevy 本身沒有這層，是 GYO 自己加的。
- 跟 UI-9 衝突：換文件、換畫布時元素實體全部重生，作者掛在舊實體上的元件不保留。遊戲要偵測重生再寫一次。
- 清單的列：`UiRootState::nodes` 不收列裡的元素（列重複樣板的 id，`UiRoot.hpp:116-119`），遊戲要沿 `ChildOf` 找；列在 binding 變長時才生成，新列的第一幀沒有遊戲的顏色。
- 和 text、number、visible、position 的接法不一致：那些都是 `UiBindings.Set(id, 值)`，顏色變成另一套 API。文件看不出這個元素的顏色由遊戲給，驗證和工具的預覽都管不到。

**B．加一種值來源：`UiColorSourceKind::Value`，讀 `color` 型別的 binding 或清單的 `item_field`（推薦）**。
- 文件：`"color": {"value": {"binding": "item_color"}}`；清單樣板裡 `"color": {"value": {"item_field": "color"}}`。值來源的寫法和 `visible`、`position` 的一樣（`{"binding": …}` 或 `{"item_field": …}`，`UiDocumentCodec.cpp:309-323`）。
- binding 加一個型別 `color`：`UiBindingType::Color`、`UiScalarType::Color`（清單欄位），`UiBindingValue`、`UiScalarValue` 各多一個 `UiColor`。遊戲寫 `bindings.Set("item_color", Ui::UiColor{…})`，值是 linear（P6）。
- 和 Bevy 的對應：`ColorSwatchValue → update_swatch_color → BackgroundColor` 在 GYO 就是 `UiBindings → layout System → UiNodeReads`；值的通道用 GYO 已有的那一條（P2），不另開第二條。
- 一個顏色一個寫者（layout System），沒有優先層；重生、列的生成都照舊（binding 在根上，不跟著元素實體）；同一幀生效（UI-10 的同一函式）。
- 驗證管得到：型別錯是 `BindingTypeMismatch`；工具的預覽讀 binding 的 `preview`（寫 sRGB hex）。
- 要升 v7（P5）。

**B′．同 B，但不加型別：用 `string` binding 放 `"#RRGGBB"`，執行期解碼**。
- `UiBindingValue` 不動。
- 遊戲要把 linear 轉成 sRGB 8 位再編成字串，UI 再解回 linear：每幀字串解析、精度掉到 8 位；字串寫錯要到執行期才發現（元素被略過）。Bevy、Godot、Unity 都是有型別的顏色，沒有人用字串。不推薦。

**推薦 B**（卡片判）。理由：值從遊戲來就走 binding（P2、P3），一個顏色只有一個寫者，清單逐列的顏色自然成立（Godot `ItemList` 逐項給色的需求），換文件、重生不用遊戲補寫。A 省掉升版，但多出優先層與重生補寫，是 GYO 自己加的機制、Bevy 也沒有。

### Q2　範圍：哪些顏色欄位能用值來源

現在只有三處是 `UiColorSource`：panel 的 `color`、image 的 `tint`、文字樣式的 `text_color`（text、button、slider、text_field）。其餘顏色仍是**具名色字串**：button／text_field 的 `background`（`normal`、`focused`、`pressed`、`hovered`）、slider 的 `track_color`／`fill_color`／`thumb_color`、text_field 的 `placeholder_color`、canvas 的 `backdrop_color`（`UiDocument.hpp:157-164`、`:226-228`、`:239`、`:244`）。`gyo.ui` 沒有「邊框」這個屬性；「框」在 `gyo.ui` 是 panel，屬於第一類。

**S1．只做已是 `UiColorSource` 的三處**。
- 涵蓋 brief 點名的：色塊（panel）、文字顏色、框（panel）；另含 image tint。
- 按鈕底色、滑桿、placeholder、背景色仍不能由遊戲給，也仍不能用 `select`。`gyo.ui` 的顏色欄位分成兩種能力。

**S2．所有顏色欄位都收顏色來源（`color`／`select`／`value` 三種）（推薦）**。
- 上面那些具名色字串欄位，C++ 改成 `std::optional<UiColorSource>`（2026-12-05 panel `color` 與 `text_color` 已經這樣改過，`docs/dev_logs/2026_12_05_gyo2_ui_reader_defaults.zh-Hant.md`）。
- 文件：寫字串照舊是具名色（v1～v6 文件不變，寫回仍是字串）；v7 起也可以寫物件（`{"select": …}`、`{"value": …}`）。`background` 的退回鏈（`focused` ← `normal`、`pressed` ← `focused`、`hovered` ← `normal`）照舊，退回的是來源。
- canvas 的 `backdrop_color` 沒有清單項目，只收 binding。
- 公開型別 `UiButtonColors`、`UiElement::trackColor` 等改型別，既有測試約 10 處斷言要改寫法（比名字改成比來源；意思不變，第 6.3 節逐條列）。

**推薦 S2**（卡片判）。理由：Bevy、Godot 都是每一種顏色在執行期可寫（第 2 節第 1 點）；這一輪是建機制，只開一部分欄位，之後有人要按鈕底色跟著物品稀有度變時，又要升一次版。代價：多約 12 h、公開型別多改四個欄位。S1 也成立：brief 點名的三處都涵蓋，#474 只需要 S1。

## 4. 這一批做的（以 B＋S2 寫；S1 時去掉第 4.3 節）

### 4.1 binding 的 `color` 型別

- 宣告：`{"id": "item_color", "type": "color", "preview": "#7A8C5CFF"}`。`preview` 寫 `#RRGGBB` 或 `#RRGGBBAA`（sRGB，和 `colors` 同一種寫法，`DecodeSrgbHexColor`）；寫回用 `EncodeSrgbHexColor`（大寫 `#RRGGBBAA`，和 `colors` 的寫回一樣）。
- 清單欄位：`"item_fields": {"color": "color"}`。
- C++：`UiBindingType::Color`、`UiScalarType::Color`；`UiBindingValue = variant<string, int64_t, double, bool, UiList, UiColor>`、`UiScalarValue = variant<string, int64_t, double, bool, UiColor>`（加在最後，既有 index 不動）。
- 執行期給的值型別不符（宣告 `color`、給的不是 `UiColor`，或反過來）→ 照現行 `MatchesBinding`／`MatchesScalar` 的規則，該元素 `BindingTypeMismatch`、略過、列進 `skipped`（UI-3）。
- 只有顏色來源能讀 `color` 型別。文字的值來源、`compose` 的 placeholder、`select`、slider／list／text_field 的 `binding`、`visible`、`position` 讀到 `color` 型別 → 驗證 `BindingTypeMismatch`（卡片判：顏色當文字沒有點名的需求；Godot 的 `str(Color)` 是除錯用的字串）。

### 4.2 顏色來源 `value`

- `{"value": {"binding": "<color 型別的 binding>"}}`，或在 `fixed_step_list` 樣板裡 `{"value": {"item_field": "<color 型別的欄位>"}}`。
- C++：`UiColorSourceKind::Value`，`UiColorSource` 加 `UiValueReference value`。
- 解析：`EvaluateColor` 多收清單項目（現在不收，`UiLayout.cpp:187-207`），`Value` 時讀 binding 或欄位。其餘照舊：同一次 layout 解析、寫進 `UiNodeReads`，composition 照讀（UI-10）。

### 4.3 其餘顏色欄位收顏色來源（S2）

- `background.normal／focused／pressed／hovered`、`track_color`、`fill_color`、`thumb_color`、`placeholder_color`、canvas 的 `backdrop_color`：C++ 改 `std::optional<UiColorSource>`。
- 讀：字串＝`{"color": 名字}`；物件＝三種來源之一（v7）。寫：`Color` 種寫成字串（v1～v6 文件寫回逐位元組不變），其他寫成物件。
- 解析搬進 layout：`UiNodeReads` 加這些欄位的解析結果（按鈕四個狀態、滑桿三個、placeholder）；composition 不再用 `NamedColor` 查名字（定義在 `UiLayout.cpp:687-692`，`UiCompose.cpp` 用到 2 處）。`backdrop_color` 在根的層級解析（沒有清單項目）。
- 退回鏈照舊：沒寫的狀態退回前一個狀態的**來源**（reader 補，程式組出的文件執行期也照這個取，第 4.1 節既有規則）。

### 4.4 文件格式：版本 7

- `kUiSchemaVersion` 6 → 7，最舊照舊 1。
- v1～v6 文件寫了下列任一個 → `UnsupportedVersion`，指到該欄位：binding 或清單欄位的 `color` 型別、顏色來源的 `value`、（S2）原本是字串的顏色欄位寫成物件。
- v1～v6 文件讀出、寫回、再讀出的值不變；既有 golden（v1、v2、v4、v5、v6）與 `assets/`、`engine/modules/world_performance_overlay/data/` 的 `gyo.ui` 檔（都是 v1～v3）不動。
- 新增 `tests/common/ui/contract/golden_v7.json` 與它的 canonical。

### 4.5 放在哪一層

- 全部在 `ui` Module（`engine/modules/ui`）。`world_ui` 不改（它把 `UiBindings` 照表交給 layout；S2 若 `ComposeUi` 的呼叫因 `UiNodeReads` 擴充要動，只是接線）。`ui_render` 不改（繪製清單本來就是 RGBA）。Kernel 不改。
- 不改遊戲（P7）。

### 4.6 偏離 Bevy 與接合點

- 偏離：Bevy 的遊戲直接寫顏色元件；GYO 的遊戲寫 binding，由 layout System 寫進 `UiNodeReads`。這是 P2 已登記的偏離延伸到顏色，膠水 0（沿用既有的值來源與 binding 型別檢查）。
- 接合點：`UiColorSourceKind::Value` ≈ feathers 的 `ColorSwatchValue`；`Color`／`Select` ≈ `ThemeBackgroundColor` 這類主題 token；layout System ≈ `update_swatch_color`／`update_theme`。

## 5. 不在這一批（理由）

- 遊戲端：#474 的色塊接線、`ItemLook.color`（`Vec3`）轉 `UiColor` 時的色彩空間（P6、P7）。
- `select` 讀清單的 `item_field`：值來源已能逐列給色，沒有點名的需求。
- 顏色的漸變、動畫：遊戲每幀寫 binding 就做得到（同一幀生效）。
- 邊框、圓角、陰影：`gyo.ui` 沒有這些屬性，不是本卡的範圍。

## 6. 對既有使用者的影響

### 6.1 文件與 hash

- 既有 `gyo.ui` 檔（v1～v6）不用改，讀出與畫出的結果不變。
- hash／summary 不受影響（P4）。`UiBindings` 多一種值，不進 summary。

### 6.2 C++ 使用者

- `UiBindingValue`、`UiScalarValue` 多一個型別：用 `std::get`／`get_if`／`holds_alternative` 的程式不受影響；對它們做窮舉 `std::visit` 的要多處理一個型別。目前 repo 裡只有 `ui` Module 自己（`UiLayout.cpp:93`、`:667`、`UiSerialization.cpp:425-434`），`world_ui`、`world_performance_overlay`、遊戲沒有。
- S2：`UiButtonColors` 四個欄位、`UiElement::trackColor／fillColor／thumbColor／placeholderColor`、`UiCanvas::backdropColor` 從 `std::string` 改成 `std::optional<UiColorSource>`。repo 裡用到的只有 `ui` Module 與 `tests/common/ui/`（`RuntimeTests.cpp:512-513`、`:583-584`、`:598-599`；`TextFieldTests.cpp:173`；`UiContractTests.cpp:512-523`）。

### 6.3 既有測試要改寫法的地方（S2；「改判定的檢證」）

| 測試 | 現在 | 改成 | 守的性質 | 是否放寬 |
|---|---|---|---|---|
| `UiContractTests.cpp:512`、`TextFieldTests.cpp:173` | `placeholderColor == "gray"` | 來源是 `Color` 種、名字 `gray` | reader 讀到文件寫的名字 | 不放寬（同一件事，型別換了） |
| `UiContractTests.cpp:515`、`:521-523` | `background.* == "名字"` | 同上 | 退回鏈補的名字 | 不放寬 |
| `RuntimeTests.cpp:512-513` | `.empty()` | `!has_value()` | 沒寫＝空 | 不放寬 |
| `RuntimeTests.cpp:583-584`、`:598-599` | `.clear()`、`= "normal"` | `.reset()`、`= {Color, "normal"}` | 程式組出的文件留空時的退回 | 不放寬 |

實作時若發現別的斷言也要改，照同一張表補，並在合併前核准頁列出。

## 7. 測試、突變、時間、停止條件

### 7.1 測試（`tests/common/ui/`，標籤 `cpu`）

- 資料契約：`golden_v7` 讀出寫回再讀出相同；v6 文件寫了 `color` 型別、`value` 來源、（S2）物件形的顏色欄位 → `UnsupportedVersion` 且指到該欄位；`preview` 的 hex 讀寫。
- 驗證：`value` 讀非 `color` 型別 → `BindingTypeMismatch`；文字／`select`／`visible`／`position`／slider 讀 `color` 型別 → `BindingTypeMismatch`；`item_field` 在樣板外 → 拒。
- layout／composition：panel 填色、image tint、文字顏色由 binding 給；清單三列各給不同的 `item_field` 顏色，三列畫出三種；執行期給錯型別 → 該元素略過、其他照畫；（S2）按鈕四個狀態、退回鏈、滑桿三色、placeholder、backdrop 由 binding 給。
- `world_ui` 端到端：`UiBindings::Set` 一個顏色 → 同一幀繪製清單的那個 quad 是這個顏色；下一幀換值 → 跟著換；換文件後不用再寫一次。

### 7.2 突變（`docs/architecture/target/v2/scripts/ui_mutations.json`）

- 新增約 10～14 條（S1 約 10）：版本閘、型別比對、`Value` 解析、`item_field` 分支、寫回的字串／物件分流、退回鏈的來源。
- 依 D184：每批只跑相關突變；PR 合併前背景完整跑一次 `ui`。

### 7.3 時間（h）

| 項目 | S1 | S2 |
|---|---|---|
| 型別、codec、寫回、v7 版本閘 | 5 | 8 |
| 驗證 | 3 | 5 |
| layout 解析（`EvaluateColor` 收清單項目、`Value`；S2 搬進 `UiNodeReads`、composition 改讀） | 2 | 6 |
| 測試（含 golden_v7、端到端；S2 含第 6.3 節改寫） | 6 | 8 |
| 突變 | 3 | 4 |
| 文件（`ui.zh-Hant.md` 第 4.1、5、6 節，HANDOFF，dev_log） | 2 | 2 |
| 審查（設計＋純淨）與處置 | 4 | 4 |
| CI／L1 | 1 | 1 |
| **合計** | **26** | **38** |

### 7.4 停止條件（碰到就停下回報主會話）

1. 超過估計 1.5 倍（S1 39 h、S2 57 h），或單一問題超過 2 h。
2. 要改 Kernel、`ui_render`、`world_ui` 的排程或 System 的先後。
3. 既有 golden（v1～v6）或既有 `gyo.ui` 檔讀出、畫出的結果要變。
4. 第 6.3 節以外的既有測試期望值要改。
5. 要動 hash／summary（P4 不成立）。
6. 要改遊戲。

## 8. 審查

- 設計審查：Opus／high（作者同為 Opus，Fable 暫停）。看第 2 節的對照有沒有被實作偏掉（一個顏色一個寫者、值走 binding）。
- 純淨 Code Review：Opus／high（Fable 暫停，報告寫明）。範圍只給 git 範圍。

## 9. 完成條件

- 第 7.1 節的測試在本機通過；L1 三平台綠。
- 相關突變全殺；合併前完整重跑 `ui`。
- `ui.zh-Hant.md` 第 4.1 節（v7）、第 5 節（新 Design Invariant：見下）、第 6 節更新；HANDOFF、dev_log 與實作同一變更。
- 新 Design Invariant（草案）UI-16：一個元素的每個顏色只由 layout 從它的顏色來源解析（具名色、`select`、`value`）；`value` 只讀 `color` 型別；v1～v6 寫了 v7 的寫法是 `UnsupportedVersion`。
- 合併前核准頁。

## 10. 要使用者定的

### Q1　路線：A（元素實體上的顏色元件）／B（binding 的值來源，推薦）／B′（字串 hex）

第 3 節 Q1。

### Q2　範圍：S1（現有三處）／S2（所有顏色欄位，推薦）

第 3 節 Q2。S1 26 h、S2 38 h。

### 卡片判的（不是使用者的話，可以推翻）

1. `color` 型別只給顏色來源讀；文字等讀到是驗證錯誤（第 4.1 節）。
2. 新型別加在 variant 的最後，既有 index 不動（第 4.1 節）。
3. `preview` 與寫回用 sRGB hex，和 `colors` 一樣（第 4.1 節）。
4. S2 時字串照舊是具名色、寫回仍寫字串，v7 才收物件（第 4.3 節）。
5. `backdrop_color` 只收 binding（沒有清單項目，第 4.3 節）。
