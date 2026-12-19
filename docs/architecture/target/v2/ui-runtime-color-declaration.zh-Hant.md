# 事前宣告：gyo.ui 元素的屬性在執行期由遊戲給值（`v8-arch-gyo2-ui-runtime-color`）

更新：2026-12-14（修訂 1）。Owner：架構（GYO2 主會話開的任務卡）。**狀態：等動工前核准**。
屬上段（動到 `gyo.ui` 文件格式＝資料契約、`GYO::Engine::Ui` 的公開型別），所以先交宣告、核准後才實作。

上層決定：
- HANDOFF `v8-arch-gyo2-1213-ui-runtime-color-a`（使用者 2026-12-13，原話「照建議」，主會話的選項 A）：`gyo.ui` 要支援執行期給的顏色，做成 Engine 機制。不採用 C（把物品顏色抄進 UI 文件的調色盤）、不採用 B（不畫色塊）。
- 修訂 1 的方向（使用者 2026-12-13，主會話轉來的原話）：「這個機制不應該是單單為這個佔位色塊用而已，而是做成機制化，能提供功能。」主會話的理解：交付的是「UI 元素的屬性能在執行期從遊戲取值」這個機制，色塊只是其中一個用例；顏色的所有欄位都納入是下限（原 S2），不再提 S1。

**修訂 1（2026-12-14，核准前）**：照上面的方向重寫。原版只談顏色；現在先定「屬性的執行期來源」這個機制本身（第 3 節），列出所有屬性的現況與別家對照（第 4 節），顏色是第一個套用的型別，數值屬性一起納入（第 5 節推薦）。改了的地方：
- 文件寫法：顏色的值來源從 `{"value": {"binding": …}}` 改成 `{"binding": …}`，和文字、`visible`、`position` 的值來源同一個寫法。
- C++ 形：執行期來源放在元素上的一張表（`UiElement::sources`），原本的字面值欄位不動。原版打算把字串顏色欄位改型成 `std::optional<UiColorSource>`，這個做法撤回：要改的既有測試從約 10 處降到 10 行，都是 `positionSources` 搬進這張表造成的（第 8.3 節）。
- 按鈕底色等字串顏色欄位收 `select`：原版 S2 含這一項，現在拿掉。這是另一個能力（從調色盤挑），沒有點名的需求，見第 5.2 節。

**用詞**：「卡片判」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可以推翻。「屬性」＝元素在文件裡的一個欄位（顏色、尺寸、uv 等）。「來源」＝屬性的值從哪裡來：文件寫死（字面值），或執行期從 binding／清單欄位讀。

## 0. 根據與讀的版本、時間估計

- 讀的版本：gyo2 `95a3d1daa`；Bevy `6a911653f`（`~/Code/GitHome/bevy`）；Godot `94fc09c`（`~/Code/GitHome/godot`）。Unity UI Toolkit 的 runtime binding 只憑一般知識〔知〕。
- 時間估計（實作段，含測試、突變、審查、文件）：推薦範圍（N1）約 **53 h**；只做機制＋顏色（N0）約 **39 h**（第 8.4 節）。

### 0.1 前提表

| # | 前提 | 誰定的 | 掛在上面的決定 |
|---|---|---|---|
| P1 | 每個 UI 元素是一個實體（`UiNode`） | 使用者 2026-12-10 選 B（HANDOFF `-1210-482-ui-node-model-b`） | 路線 A 做得到（元件掛在元素實體上） |
| P2 | 遊戲和 UI 交換值走根上的 `UiBindings`；這是對 Bevy 已登記的偏離（`ui.zh-Hant.md` 第 3.1 節末：「binding 是根上的 `UiBindings`（Bevy 沒有，一個 System）」） | 架構（`ui.zh-Hant.md` 第 4.6 節） | 路線 B 的一致性 |
| P3 | 元素的顯示、位置由 binding 決定（v4 的 `visible`、`position` 值來源） | 使用者（HANDOFF `v8-research-ingame-info-q1-q5` Q5 A） | 「值從遊戲來就走 binding」已有先例；本卡把它變成通用規則 |
| P4 | UI 不是決定性狀態：`UiRoot`、`UiBindings`、`UiNode`、`UiNodeReads` 都是 `kInSummary = false`（`UiRoot.hpp:9-10`、`:39`、`:57`；`UiLayout.hpp:112`） | 架構（UI 宣告） | 兩條路都不影響 hash／summary |
| P5 | 版本規則：新寫法升一版；舊版文件寫了新寫法是 `UnsupportedVersion`（指到該欄位）；寫了才寫回（v3～v6 的慣例，UI-2、UI-15） | 架構（`ui.zh-Hant.md` 第 4.1 節） | 升 v7，既有文件不動 |
| P6 | `UiColor` 是 linear RGB＋linear alpha；文件寫的是 sRGB hex（`UiTypes.hpp:78-80`、`UiColor.cpp:34-58`） | 架構 | 遊戲給的值是 linear；preview 寫 sRGB hex |
| P7 | 本卡只做 Engine／Module 的機制；#474 的色塊由 #474 在本卡合併後接上 | 主會話（卡片 brief） | 不改遊戲 |
| P8 | 交付的是機制，色塊只是用例之一；顏色的所有欄位是下限 | 使用者（修訂 1 的原話，主會話轉） | 第 3 節先寫機制；第 5 節的範圍 |

## 1. 先用遊戲講

背包要做的三件事：
1. hover tooltip 的名字前面一個小方塊，畫這個物品自己的顏色（`items/*.json` 的 `look.color`，執行期在 `ItemLook.color`）。
2. 背包格子（`fixed_step_list` 的一列）每列的物品名用物品的顏色。
3. 拆分數量的滑桿，最大值是這一疊的數量。

現在的 `gyo.ui`，第 1、2 件做不到：顏色只能是文件裡的具名色，或用 `select` 從具名色裡挑（`UiDocument.hpp:128-137`），而 `select` 只讀根上的 binding（`UiLayout.cpp:107-122` 的 `SelectionKey`），清單每一列不能各自有顏色。第 3 件也做不到：滑桿的 `minimum`／`maximum` 只能寫死。

這三件是同一個缺口：**元素的屬性能不能在執行期從遊戲取值，是一項一項加的，沒有一條規則**。文字（v1）、位置與顯示（v4）、滑桿與清單的值可以；顏色、尺寸、uv、滑桿範圍不行。

## 2. 別家對照（AGENTS §2.1）：機制的形

| 項目 | Bevy（主參考） | Godot | GYO 現在 |
|---|---|---|---|
| 屬性放哪 | 每類屬性一個元件，掛在節點實體上：`Node`（版面：`left`、`width`、`min_width`…，`bevy_ui/src/ui_node.rs:486`、`:529`、`:555`、`:565`）、`BackgroundColor`（`:2561`）、`BorderColor`（`:2588-2593`）、`ImageNode`（`image`、`color`、`rect`，`bevy_ui/src/widget/image.rs:23`、`:27`、`:40`）、`TextColor`（`bevy_text/src/text.rs:1492`）、`TextFont::font_size`（`:758`、`:775`）、`TextLayout`（`:134-139`） | 節點的屬性，每個都有 setter：`set_anchor`、`set_size`、`set_pivot_offset`、`set_custom_minimum_size`（`scene/gui/control.cpp:860`、`:1608`、`:1757`、`:2020`）、`CanvasItem::set_modulate`（`scene/main/canvas_item.cpp:563-570`）、`TextureRect::set_texture`（`scene/gui/texture_rect.cpp:223`）、`Range::set_min／set_max／set_step`（`scene/gui/range.cpp:224`、`:241`、`:256`） | 文件的欄位；能讀執行期值的只有文字、`position`、`visible`、滑桿／清單／文字框的 `binding` |
| 執行期誰寫 | 遊戲直接寫元件；渲染抽取看 `Changed<…>`（`bevy_ui_render/src/lib.rs:456`） | 遊戲呼叫 setter | 只有 layout System 從文件與 binding 解析 |
| 「主題」與「值」 | feathers 用兩種**來源元件**，由 System 解析成同一個屬性元件：主題 token `ThemeBackgroundColor`（`bevy_feathers/src/theme.rs:192-196`）由 `update_theme` 寫進 `BackgroundColor`（`:233-262`）；色塊的值 `ColorSwatchValue(pub Color)`（`controls/color_swatch.rs:53-56`）由 `update_swatch_color` 寫進子節點的 `BackgroundColor`（`:111-127`） | 主題是查表，每個節點可以蓋一層 override：`get_theme_color` 先看 `theme_color_override`（`scene/gui/control.cpp:3999-4004`），`add_theme_color_override` 寫進去（`:4303-4307`）；字級也有 override（`:4297`） | 具名色＋`select` ≈ Bevy 的主題 token；**沒有「值」這種來源**（文字、位置、顯示除外） |
| 清單每一項 | 每一項是實體，各自的元件 | `ItemList` 不用節點，逐項給色：`set_item_custom_bg_color`、`set_item_custom_fg_color`（`scene/gui/item_list.h:276`、`:279`） | 列的元素是實體；`item_field` 只給文字、`position`、`visible` 用 |
| 兩個來源寫同一個屬性時 | 沒有規則：`update_theme` 在主題換時覆蓋（`theme.rs:245-249`） | override 層固定優先於主題（`control.cpp:3999-4004`） | — |
| 資料綁定 | 沒有（ECS 本身就是） | 沒有 | Unity UI Toolkit 的 runtime binding 可綁到任一個 style 屬性（含 `backgroundColor`），型別照屬性〔知〕 |

看到的事：
1. 兩家都讓呈現用的屬性在執行期可寫，不是挑幾項開放（Bevy 每類屬性是元件；Godot 每個屬性有 setter）。結構（加減節點）另走生成與刪除。
2. Bevy 的形是「來源 → System → 屬性」：主題 token 和值是兩種來源，由 System 解析成同一個屬性。GYO 的「文件的來源 → layout System → `UiNodeReads`」是同一個形，缺的是一條通用的「值」來源。
3. 兩個寫者寫同一個屬性要有優先規則（Godot 的 override 層）；Bevy 沒定，feathers 自己會蓋掉。

## 3. 機制本身（推薦 B 的形；Q1 在第 7 節）

### 3.1 一句話

**一個呈現用的屬性，可以寫字面值，也可以（v7）寫一個值來源；值來源讀一個 binding，或在清單樣板裡讀一個清單欄位，型別要和屬性相符；layout 在同一個地方解析，畫、互動、查詢都用解析後的值。** 顏色是第一個套用的型別，數值是第二個。

### 3.2 文件寫法

- 所有屬性的值來源都是同一個形：`{"binding": "<id>"}`，或在 `fixed_step_list` 的樣板裡寫 `{"item_field": "<欄位>"}`。這就是 v1 文字的值來源、v4 `visible` 與 `position` 已經在用的寫法（`UiDocumentCodec.cpp:309-323`）。
- 數值屬性：`"size_delta": [{"binding": "hp_width"}, 12]`，逐軸或逐分量寫，數字或值來源都可以。v4 的 `position` 就是這樣寫。
- 顏色屬性：
  - 原本是物件的（panel `color`、image `tint`、`text_color`），多收 `{"binding": …}`／`{"item_field": …}`。這兩個鍵和 `color`、`select` 不重疊。
  - 原本是字串的（`background.*`、slider 三色、`placeholder_color`、`backdrop_color`），可以寫字串（具名色，照舊），或寫值來源物件。
- 文字照舊（它的來源比較多：`literal`、`compose`、`select`、值），不在這個機制裡改。

### 3.3 binding 的型別

| 屬性的型別 | binding 收的型別 | 清單欄位收的型別 | 本卡 |
|---|---|---|---|
| 顏色 | `color`（新） | `color`（新） | 加 |
| 數值 | `number`、`integer` | `number`、`integer` | 已有（v4 `position` 用） |
| 布林 | `boolean` | `boolean` | 已有（v4 `visible` 用） |
| 素材參照（貼圖、字型） | — | — | 不在本卡（第 5.2 節） |

- `color` 型別：宣告寫 `{"id": "item_color", "type": "color", "preview": "#7A8C5CFF"}`，清單欄位寫 `"item_fields": {"color": "color"}`。C++ 加 `UiBindingType::Color`、`UiScalarType::Color`；`UiBindingValue`、`UiScalarValue` 的 variant 最後各加一個 `UiColor`，既有 index 不動。遊戲寫 `bindings.Set("item_color", Ui::UiColor{…})`，值是 linear（P6）。
- 新的型別都照這張表加一列：binding 型別、variant 的一個成員、preview 的讀寫。屬性那一側不用重新設計。

### 3.4 C++ 的形

- **字面值留在原欄位，不動**：`UiRectTransform::sizeDelta`、`UiElement::sourceUv`、`UiButtonColors::normal`……都照舊。`tests/`、`world_ui`、`world_performance_overlay` 直接用這些欄位的約 239 處（grep 估計）不受影響。
- **執行期來源放在元素上的一張表**：`UiElement::sources`，key 是 `UiPropertyKey`（列舉，一個分量一個值，例如 `SizeDeltaX`、`SourceUvWidth`、`BackgroundNormal`），value 是 `UiValueReference`。表裡有就讀來源，沒有就用字面值。
- **v4 的 `UiRectTransform::positionSources` 搬進這張表**（`PositionX`／`PositionY`）。格式不變，只有 C++ 的形變，所以不會出現兩種形並存。既有測試裡用到它的 10 行要改寫法（第 8.3 節）。
- **屬性表（一處）**：每個 `UiPropertyKey` 一列，寫它的 JSON 路徑、型別（顏色／數值）、最早的版本，以及在哪裡解析（版面／繪製／互動）。驗證、讀、寫、解析都查這張表，所以加一個屬性就是加一列，再接上它的解析點。
- `UiColorSource` 留著管文件裡那一側的顏色（`color`／`select`）。它的 `Value` 種不加，因為值來源都在 `sources` 表裡。

### 3.5 型別檢查放在哪

- **讀文件時**（驗證，`UiValidation.cpp`）：
  - 值來源的 binding 或清單欄位的宣告型別要符合屬性表的型別；不符 → `BindingTypeMismatch`。v4 `position` 已經用 `ValidateTypedReference`（`UiValidation.cpp:147-164`）做這件事，改成查屬性表。
  - `item_field` 寫在清單樣板外 → 拒。
  - v1～v6 寫了值來源 → `UnsupportedVersion`。
- **執行期**（layout 解析時）：
  - 給的值的型別不符宣告 → 照現行 `MatchesBinding`／`MatchesScalar`，該元素 `BindingTypeMismatch`、略過、列進 `skipped`（UI-3）。
  - 值本身不合法 → 該元素照單一元素的失敗略過（UI-3 既有的「解析出負的尺寸」規則延伸到這裡）。不合法包括：非有限、尺寸為負、滑桿 `minimum >= maximum` 或 `step <= 0`、上下限反了。
- **只有屬性能讀 `color` 型別**。文字的值來源、`compose` 的 placeholder、`select`、slider／list／text_field 的 `binding` 讀到 `color` → 驗證 `BindingTypeMismatch`（卡片判：顏色當文字沒有點名的需求）。

### 3.6 preview

- 照舊用 binding 宣告的 `preview`：工具的預覽（`PreviewBindings`）拿它當值，執行期不讀。
- `color` 的 preview 寫 `#RRGGBB` 或 `#RRGGBBAA`，用 `DecodeSrgbHexColor` 讀；寫回用 `EncodeSrgbHexColor`（大寫 `#RRGGBBAA`），和 `colors` 一樣。
- 沒寫 preview 的 binding：用到它的元素在預覽裡略過（既有規則）。

### 3.7 解析在哪（一個地方）

- layout 的 `ResolveElementReads` 一次解析，結果寫進元素實體的 `UiNodeReads`，加上解析後的顏色與數值。
- 版面用的數值在 layout 的同一次走訪裡取用；`position` 現在也是這樣做的。
- composition 照 `UiNodeReads` 畫，不再用 `NamedColor` 查名字（定義在 `UiLayout.cpp:687-692`，`UiCompose.cpp` 用到 2 處）。
- 互動（滑桿的範圍與步進，`UiInteract.cpp:29-31`、`:82`）也讀 `UiNodeReads`，不讀 `element.minimum`。同一幀的版面查詢與 layout System 是同一個函式（UI-10），所以畫的、互動的、查到的是同一個值。
- 按鈕底色的退回鏈（`focused` ← `normal`、`pressed` ← `focused`、`hovered` ← `normal`）照舊，在解析後的顏色上退回：`normal` 讀 binding 時，沒寫的 `focused` 也是那個顏色。
- `backdrop_color` 在根的層級解析：沒有清單項目，只收 binding。

### 3.8 文件格式：版本 7

- `kUiSchemaVersion` 6 → 7，最舊照舊 1。
- v1～v6 文件寫了下列任一個 → `UnsupportedVersion`，指到該欄位：`color` 型別的 binding 或清單欄位、v4 `position` 以外的任何值來源。
- v1～v6 文件讀出、寫回、再讀出的值不變。下列檔案都不動：既有 golden（v1、v2、v4、v5、v6），`assets/` 與 `engine/modules/world_performance_overlay/data/` 的 `gyo.ui` 檔（都是 v1～v3）。
- 新增 `tests/common/ui/contract/golden_v7.json` 與它的 canonical。

### 3.9 放在哪一層

- 全部在 `ui` Module（`engine/modules/ui`）。
- `world_ui` 原則上不改：它照表把 `UiBindings` 交給 layout。`UiNodeReads` 擴充後，若 `ComposeUi`／`UpdateUi` 的呼叫要動，只是接線。
- `ui_render` 不改：繪製清單本來就是 RGBA 與 uv。Kernel 不改。不改遊戲（P7）。

### 3.10 偏離 Bevy 與接合點

- 偏離：Bevy 的遊戲直接寫屬性元件；GYO 的遊戲寫 binding，由 layout System 寫進 `UiNodeReads`。這是 P2 已登記的偏離，延伸到所有呈現屬性；膠水是一張屬性表，沿用既有的值來源與 binding 型別檢查。
- 接合點：
  - 值來源 ≈ feathers 的 `ColorSwatchValue`。
  - 具名色、`select` ≈ `ThemeBackgroundColor` 這類主題 token。
  - layout System ≈ `update_swatch_color`／`update_theme`。
  - `UiNodeReads` ≈ `BackgroundColor`／`Node` 這些屬性元件（解析後的值）。

## 4. 全部屬性的現況表

「GYO 現在」：寫死＝只能寫在文件裡；可給值＝能讀 binding／清單欄位。「別家執行期」：✓＝能在執行期改（附位置）。「本卡」：推薦 N1 的範圍（第 5 節）。

### 4.1 呈現的屬性

| 屬性（元素） | 型別 | GYO 現在 | Bevy 執行期 | Godot 執行期 | 本卡（N1） |
|---|---|---|---|---|---|
| 文字（text、button、slider） | 文字 | 可給值（v1：值、`compose`、`select`） | ✓ `Text` | ✓ `Label::set_text` | 不動 |
| `visible`（全部） | 布林 | 可給值（v4） | ✓ `Visibility`／`Display` | ✓ `set_visible` | 不動 |
| `rect.position`（全部） | 數值×2 | 可給值（v4） | ✓ `Node::left` 等（`ui_node.rs:529`） | ✓ `set_position` | 搬進 `sources` 表（格式不變） |
| `rect.size_delta`（全部） | 數值×2 | 寫死 | ✓ `Node::width` 等（`:555`） | ✓ `set_size`（`control.cpp:1608`） | **加** |
| `rect.anchor_min`／`anchor_max`（全部） | 數值×4 | 寫死 | ✓（`Node` 的百分比 `Val`） | ✓ `set_anchor`（`:860`） | **加**（`fit_content` 的軸除外，第 5.3 節第 3 條） |
| `rect.pivot`（全部） | 數值×2 | 寫死 | —（Bevy 的節點沒有 pivot，變換用 `UiTransform`） | ✓ `set_pivot_offset`（`:1757`） | **加** |
| `rect.min_*`／`max_*`（全部，v4） | 數值×4 | 寫死 | ✓ `Node::min_width`、`max_width`（`:565`、`:575`） | ✓ `set_custom_minimum_size`（`:2020`） | **加** |
| panel `color` | 顏色 | `select` 可隨 binding；RGB 寫死 | ✓ `BackgroundColor`（`:2561`） | ✓ `ColorRect::set_color`（`color_rect.cpp:36-43`） | **加** |
| image `tint` | 顏色 | 同上 | ✓ `ImageNode::color`（`image.rs:23`） | ✓ `set_modulate`（`canvas_item.cpp:563`） | **加** |
| `text_color`（text、button、slider、text_field） | 顏色 | 同上 | ✓ `TextColor`（`text.rs:1492`） | ✓ theme override（`control.cpp:4303`） | **加** |
| `background.normal／focused／pressed／hovered`（button、text_field） | 顏色 | 寫死（字串） | ✓ `BackgroundColor`（按鈕也是節點） | ✓ theme override（StyleBox） | **加** |
| slider `track_color`／`fill_color`／`thumb_color` | 顏色 | 寫死（字串） | ✓（子節點的 `BackgroundColor`） | ✓ theme override | **加** |
| text_field `placeholder_color` | 顏色 | 寫死（字串） | ✓（`TextColor`） | ✓ theme override | **加** |
| canvas `backdrop_color` | 顏色 | 寫死（字串） | ✓（全螢幕節點的 `BackgroundColor`） | ✓ `set_color` | **加**（只收 binding） |
| image `source_uv` | 數值×4 | 寫死 | ✓ `ImageNode::rect`（`image.rs:40`） | ✓ `AtlasTexture::set_region`（`atlas_texture.cpp:95`） | **加** |
| fixed_step_list `item_step` | 數值×2 | 寫死 | ✓（`Node` 的 gap） | ✓（Container 的 separation） | **加** |
| slider `minimum`／`maximum`／`step` | 數值×3 | 寫死 | （Bevy 的 slider 範圍與步進是元件〔`bevy_ui_widgets`，未逐行引用〕） | ✓ `Range::set_min／set_max／set_step`（`range.cpp:224`、`:241`、`:256`） | **加** |
| image `texture` | 素材參照 | 寫死 | ✓ `ImageNode::image`（`image.rs:27`） | ✓ `TextureRect::set_texture`（`texture_rect.cpp:223`） | 下一批（第 5.2 節） |
| 文字樣式 `font` | 素材參照 | 寫死 | ✓ `TextFont::font` | ✓ theme override | 下一批（第 5.2 節） |
| 文字樣式 `point_size` | 數值 | 寫死 | ✓ `TextFont::font_size`（`text.rs:775`） | ✓ `add_theme_font_size_override`（`control.cpp:4297`） | 不在本卡（第 5.2 節） |
| 文字樣式 `horizontal_align`／`vertical_align`、`text_overflow`、`line_break` | 列舉 | 寫死 | ✓ `TextLayout::justify`、`linebreak`（`text.rs:137-139`） | ✓ `set_horizontal_alignment`、`set_autowrap_mode`、`set_text_overrun_behavior`（`label.cpp:1169`、`:41`、`:1424`） | 不在本卡（第 5.2 節） |
| `rect.fit_content` | 布林×2 | 寫死 | ✓（`Node` 的 `Val::Auto`） | ✓（size flags） | 不在本卡（第 5.2 節） |
| `pickable` | 布林 | 寫死 | ✓ `Pickable`（`bevy_picking/src/lib.rs:199`） | ✓ `set_mouse_filter`（`control.cpp:2659`） | 不在本卡（第 5.2 節） |

### 4.2 不是屬性值的欄位（不進這個機制）

| 欄位 | 為什麼不是 |
|---|---|
| `type`、`id`、`children`、清單的 `item_template`、`max_items` | 結構。兩家的結構改變都是生成與刪除，不是寫屬性；GYO 用 `visible` 與清單的列 |
| button／slider／text_field 的 `action`、`binding`，button 的 `activate_on`，text_field 的 `max_length`，canvas 的 `focus_order`、`default_focus`、`cancel_action`、`hover_moves_focus` | 行為的契約。驗證要對照 `actions`、`bindings` 的宣告；執行期改它是互動的設計，不是呈現 |
| `fonts`、`colors`、`design_canvas` | 文件層級的表與設定 |
| slider 的 `value_format` | 文字格式（同文字的 `format`，不是執行期值） |

## 5. 範圍與推薦

### 5.1 這一張做什麼

**N1（推薦）：機制＋顏色的所有欄位＋所有數值的呈現屬性（`point_size` 除外）**。約 53 h。
- 機制：屬性表、`sources` 表、`color` 型別、驗證與執行期的型別檢查、preview、v7。
- 顏色：第 4.1 節的 12 個顏色屬性。
- 數值：`size_delta`、`anchor_min`／`anchor_max`、`pivot`、上下限、`source_uv`、`item_step`、slider 的 `minimum`／`maximum`／`step`；`position` 搬進同一張表。
- 理由：
  - 這些屬性都在版面、繪製或滑桿互動時讀，型別都已有（數值是 v4 就有的）。接上它們不需要新的執行期服務，只是在屬性表加列，再接上解析點。
  - 開了顏色而不開數值，會留下「一種型別可以、另一種不行」的規則，和使用者「做成機制化」的方向不合。
  - 點名的用例都在裡面：tooltip 色塊、清單每列的物品色、血條寬度（`size_delta`）、同一張圖集裡依物品選圖示（`source_uv`）、拆分數量的滑桿上限（`maximum`）。

**N0：機制＋顏色的所有欄位**。約 39 h。數值屬性之後每個約 1～1.5 h：加一列屬性表、接上解析點、測試、突變，不用再設計。N0 也成立：#474 只需要顏色。

### 5.2 不在這一張的，與之後怎麼接

| 屬性 | 為什麼不在這一張 | 之後怎麼接 |
|---|---|---|
| image `texture`、文字的 `font`（素材參照） | **風險不同**，主要在素材的生命週期，不在讀值這一側。現在貼圖由 `world_ui` 從繪製清單請求，handle 只增加、不釋放（`WorldUiModule.cpp:504-511`）。執行期的 id 是幾百個物品圖示時，handle 會一直累積；還要決定載入中畫什麼、載入失敗怎麼算。Bevy 的 `ImageNode::image` 是遊戲持有的 `Handle`（`image.rs:27`），生命週期由遊戲管，這和「文件寫 id、UI 請求」是兩種設計，要先選。字型同理（`UiText::AddFont`） | 下一批「素材參照型別」：屬性表加 `TextureAsset` 一列、binding 加一個型別（id 字串，或遊戲給的 handle，那一批再選），再定 `world_ui` 的請求與釋放。本卡的機制不用改 |
| 文字樣式 `point_size` | **成本不同**：字形圖集沒有淘汰（`engine/modules/text/include/engine/text/GlyphAtlas.hpp:26-33`），每個新的字級都會點陣化一套字形。字級若隨遊戲動畫連續變化，圖集會無上限地長。要先定圖集的策略 | 定了圖集策略之後：屬性表加一列（數值型別已有） |
| 對齊、`text_overflow`、`line_break`（列舉） | 沒有點名的需求；列舉要一種新的來源形（binding 的 enum 值對到列舉值） | 加「列舉」型別：binding 的 `enum`＋值對照；屬性表加列 |
| `fit_content`（布林） | 沒有點名的需求；執行期切換會讓驗證裡「`fit_content` 的軸錨點要是一點」（`UiValidation.cpp:187-196`）也得搬到執行期 | 布林型別已有：屬性表加一列，再把那條檢查改成執行期 |
| `pickable` | `pickable: false` 是在生成時掛 `Pickable`（UI-13）；執行期改要 `world_ui` 每幀同步元件，屬於互動那一側 | 互動的批：屬性表加一列，再加 `world_ui` 的同步 |
| 字串顏色欄位收 `select` | 是另一種能力（從調色盤挑，不是執行期值），沒有點名的需求 | 欄位改型成 `UiColorSource`（原版 S2 的做法） |

### 5.3 卡片判（範圍內的細節）

1. 只有屬性能讀 `color` 型別（第 3.5 節）。
2. 新型別加在 variant 的最後，既有 index 不動（第 3.3 節）。
3. `fit_content` 為真的那一軸，錨點不收值來源，驗證拒絕。理由：保住「`fit_content` 的軸錨點是一點」這條靜態檢查（`UiValidation.cpp:187-196`）。
4. 上下限、滑桿範圍的合法性：寫死的照舊在驗證時檢查；有值來源的在執行期檢查，不合法時該元素略過（第 3.5 節）。
5. `backdrop_color` 只收 binding（沒有清單項目）。

## 6. 對既有使用者的影響

### 6.1 文件與 hash

- 既有 `gyo.ui` 檔（v1～v6）不用改，讀出與畫出的結果不變。
- hash／summary 不受影響（P4）。`UiBindings` 多一種值，不進 summary。

### 6.2 C++ 使用者

- `UiBindingValue`、`UiScalarValue` 多一個型別：用 `std::get`／`get_if`／`holds_alternative` 的程式不受影響；對它們做窮舉 `std::visit` 的要多處理一個型別。目前 repo 裡做窮舉 `std::visit` 的只有 `ui` Module 自己（`UiLayout.cpp:93`、`:667`、`UiSerialization.cpp:425-434`）。
- `UiRectTransform::positionSources` 拿掉，改成 `UiElement::sources` 的 `PositionX`／`PositionY`。repo 裡用到的只有 `ui` Module 與 `tests/common/ui/`。
- 其餘字面值欄位的型別都不變。

## 7. Q1　路線

**A．照 Bevy 字面：元素實體上加遊戲寫的屬性元件**（例如 `UiNodeColorOverride`，composition 有它就用它）。
- 格式不升版，`UiBindingValue` 不動。
- 一個屬性兩個寫者：文件的來源經 layout 寫 `UiNodeReads`，遊戲寫 override，要定 Godot 那樣的優先層。Bevy 本身沒有這層，是 GYO 自己加的。
- 跟 UI-9 衝突：換文件、換畫布時元素實體全部重生，作者掛在舊實體上的元件不保留，遊戲要偵測重生再寫一次。
- 清單的列：`UiRootState::nodes` 不收列裡的元素（`UiRoot.hpp:116-119`），遊戲要沿 `ChildOf` 找；新列的第一幀沒有遊戲的值。
- 和文字、`visible`、`position` 的接法不一致：那些是 `UiBindings.Set`，A 是另一套 API。文件看不出這個屬性由遊戲給，驗證和預覽都管不到。

**B．值來源讀 binding／清單欄位（第 3 節，推薦）**。
- 一個屬性一個寫者（layout System），沒有優先層；換文件、列的生成都照舊（binding 在根上）；同一幀生效（UI-10）；驗證與預覽管得到。
- 要升 v7。

**B′．同 B，但顏色不加型別，用 `string` binding 放 `"#RRGGBB"`**。精度掉到 8 位、每幀字串解析、型別錯要到執行期才發現；別家都是有型別的顏色。不推薦。

**多個屬性、多種型別時，B 仍然成立，而且差距更大**（卡片判）：
- B 的形是一張屬性表加上一組 binding 型別。加屬性是加一列，加型別是加一個 variant 成員與 preview 的讀寫，解析、驗證、版本閘都共用。
- A 要每類屬性一個 override 元件（Bevy 就是每類屬性一個元件，但在 Bevy 那是唯一的來源）。在 GYO，每一個 override 都和 layout 的解析爭寫同一個屬性；優先層、重生後補寫、清單列的查找，會隨屬性的數量一起增加。

**推薦 B**。

## 8. 測試、突變、時間、停止條件

### 8.1 測試（`tests/common/ui/`，標籤 `cpu`）

- 資料契約：`golden_v7` 讀出寫回再讀出相同；v6 文件寫了 `color` 型別或任何新的值來源 → `UnsupportedVersion` 且指到該欄位；`preview` 的 hex 讀寫；`position` 搬表後 v4 golden 不變。
- 屬性表：每一列的驗證（型別不符 → `BindingTypeMismatch`、`item_field` 在樣板外 → 拒）。用表驅動的測試逐列跑，加一列就多一個案例。
- 顏色：panel 填色、image tint、文字顏色、按鈕四個狀態與退回鏈、滑桿三色、placeholder、backdrop 由 binding 給；清單三列各給不同的 `item_field` 顏色，三列畫出三種。
- 數值：`size_delta`、錨點、pivot、上下限、`source_uv`、`item_step` 由 binding 給，版面跟著變；滑桿的 `maximum` 由 binding 給時，畫的填色比例、鍵盤調整、指標拖動的上限都跟著變；不合法的值 → 該元素略過、其他照畫。
- 執行期給錯型別 → 該元素略過、其他照畫。
- `world_ui` 端到端：`UiBindings::Set` 一個顏色與一個寬度 → 同一幀繪製清單跟著變；下一幀換值 → 跟著換；換文件後不用再寫一次。

### 8.2 突變（`docs/architecture/target/v2/scripts/ui_mutations.json`）

- 新增約 18～22 條（N0 約 12）：版本閘、屬性表的型別比對、`sources` 表的查找與退回到字面值、`item_field` 分支、寫回的字串／物件分流、退回鏈、執行期的合法性檢查、互動讀解析值。
- 依 D184：每批只跑相關突變；PR 合併前背景完整跑一次 `ui`。

### 8.3 既有測試要改寫法的地方（「改判定的檢證」）

| 測試 | 現在 | 改成 | 守的性質 | 是否放寬 |
|---|---|---|---|---|
| `UiContractTests.cpp:571-574`、`:582` | `rect.positionSources[i]` | `sources` 表的 `PositionX`／`PositionY` | reader 讀到 v4 的位置來源 | 不放寬（同一件事，存放處換了） |
| `UiValidationRuleTests.cpp:558`、`:560`、`:563`、`:566`、`:588` | 設 `rect.positionSources[i]` | 設 `sources` 表 | 型別不符、樣板外、v1 寫了的拒絕 | 不放寬 |

實作時若發現別的斷言也要改，照同一張表補，並在合併前核准頁列出。

### 8.4 時間（h）

| 項目 | N0 | N1 |
|---|---|---|
| 機制：屬性表、`sources` 表、codec 讀寫、驗證共用、`position` 搬表、v7 | 8 | 8 |
| `color` 型別（binding、清單欄位、variant、preview） | 4 | 4 |
| 顏色 12 個屬性接上解析點（`UiNodeReads`、composition 改讀、退回鏈、backdrop） | 6 | 6 |
| 數值屬性接上（版面讀解析值、`source_uv`、`item_step`、滑桿範圍進 `UiNodeReads` 給 composition 與互動、執行期合法性） | — | 7 |
| 測試（含 golden_v7、表驅動、端到端、第 8.3 節改寫） | 8 | 12 |
| 突變 | 4 | 6 |
| 文件（`ui.zh-Hant.md` 第 4.1、5、6 節，HANDOFF，dev_log） | 3 | 3 |
| 審查（設計＋純淨）與處置 | 5 | 6 |
| CI／L1 | 1 | 1 |
| **合計** | **39** | **53** |

### 8.5 停止條件（碰到就停下回報主會話）

1. 超過估計 1.5 倍（N0 59 h、N1 80 h），或單一問題超過 2 h。
2. 要改 Kernel、`ui_render`、`world_ui` 的排程或 System 的先後。
3. 既有 golden（v1～v6）或既有 `gyo.ui` 檔讀出、畫出的結果要變。
4. 第 8.3 節以外的既有測試期望值要改。
5. 要動 hash／summary（P4 不成立）。
6. 要改遊戲。
7. 屬性表撐不住某個屬性，那個屬性要另一套讀法或解析方式（＝機制的形不對）。

## 9. 審查

- 設計審查：Opus／high（作者同為 Opus，Fable 暫停）。看三件事：一個屬性只有一個寫者、值走 binding、加屬性真的只是加一列。
- 純淨 Code Review：Opus／high（Fable 暫停，報告寫明）。範圍只給 git 範圍。

## 10. 完成條件

- 第 8.1 節的測試在本機通過；L1 三平台綠。
- 相關突變全殺；合併前完整重跑 `ui`。
- 文件：
  - `ui.zh-Hant.md` 更新第 4.1 節（v7、屬性表）、第 5 節（新 Design Invariant，見下）、第 6 節。
  - HANDOFF、dev_log 與實作同一變更。
- 新 Design Invariant（草案）UI-16：
  - 元素的呈現屬性只由 layout 從它的來源解析：字面值，顏色另有具名色與 `select`，再加上值來源。畫、互動、同一幀查詢都用同一份解析結果。
  - 值來源的型別由屬性表決定，驗證與執行期都照它檢查。
  - v1～v6 寫了 v7 的寫法是 `UnsupportedVersion`。
- 合併前核准頁。

## 11. 要使用者定的

### Q1　路線：A（元素實體上的屬性元件）／B（值來源讀 binding，推薦）／B′（字串 hex）

第 7 節。

### Q2　範圍：N1（機制＋所有顏色＋數值屬性，推薦，約 53 h）／N0（機制＋所有顏色，約 39 h）

第 5.1 節。素材參照（貼圖、字型）兩案都不含，理由與之後的接法在第 5.2 節。

### 卡片判的（不是使用者的話，可以推翻）

第 5.3 節的五條，以及：
6. 執行期來源放在元素上的一張表，字面值欄位不動（第 3.4 節）。
7. 顏色的值來源寫成 `{"binding": …}`，和其他屬性同形，不用原版的 `{"value": …}` 包一層（第 3.2 節）。
