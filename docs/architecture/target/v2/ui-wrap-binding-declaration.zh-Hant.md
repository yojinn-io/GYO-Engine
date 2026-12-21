<!-- batch: v2-ui-wrap-binding -->
# 事前宣告：gyo.ui 的文字換行，與元素的顯示、位置由 binding 決定（`v8-arch-gyo2-ui-wrap-binding`）

更新：2026-12-09（新頁）。Owner：架構（GYO2 主會話開的任務卡，研究 #471 第 6 節的「卡 2」）。**狀態：實作中（2026-12-10 使用者動工前核准修訂 5，原話「核准」，HANDOFF `v8-arch-gyo2-1210-approve-472-start`）**。
屬上段（動到 `gyo.ui` 文件格式＝資料契約、`GYO::Ui` 的公開型別），所以先交宣告、核准後才實作。

上層決定：HANDOFF `v8-research-ingame-info-q1-q5` 的 **Q5 A**（使用者 2026-12-09，原話「A，照建議」）：`gyo.ui` 只補兩個機制——文字換行（接 `text` 的 `maxWidth`）、元素的顯示與位置可以由 binding 決定；tooltip 的延遲、內容、翻邊由作者（I4-ui）用這兩個機制組。比過的 B（照 Godot 整套 tooltip 做進 Engine）、C（Engine 不動、遊戲用 HUD 那條路畫）沒選。

**用詞**：「卡片判」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可以推翻。

**修訂 1（2026-12-09，核准前）**：回應 I4-ui 宣告（#474）第 9.3 節經主會話轉來的兩件事。
1. I4-ui 的 Q1 選 A 時要的 `gyo.ui` 指標事件（游標下的元素與清單第幾列、拖的開始、放下）：評估寫在新的第 3.7 節（設計）、第 0 節（時數）、第 10 節 Q2（放進本份或另開，推薦放進本份）。**第 3.7 節只在 I4-ui 的 Q1 選 A、且 Q2 選 A 時做**；否則本份照原範圍。
2. 「位置由 binding 決定」能不能每幀跟著游標（拖的框、tooltip）：做得到，同一幀、不落後一幀；理由與接法寫在第 6 節第 6 項。

**修訂 2（2026-12-10，核准前）**：Q2 定案（第 10 節）——指標事件**不放進本份**，交給新開的「研究卡」指標交互（picking）Module。修訂 1 加的第 3.7 節、它在第 0、3.5、3.6、5、6、7 節的範圍、測試、突變、時數全部拿掉；換行、顯示、位置照原範圍。第 6 節第 6 項（位置每幀跟著游標）留著，只拿掉 `pickable` 的部分。HANDOFF `v8-arch-gyo2-1210-472-drop-pointer-half`（gyo2 `7cebae38c`）。

**修訂 3（2026-12-10，核准前）**：Q1 定案 A（第 10 節）；第 3.1 節的組合由「卡片建議」改為定案，內容不變。HANDOFF `v8-arch-gyo2-1210-472-wrap-ellipsis-a`（gyo2 `ad23d6498`）。

**修訂 4（2026-12-10，核准前）**：使用者擴大範圍——換行時框依內容自動長大，到作者設的上限才用「…」（side chat 轉交；原話與出處見第 10 節「範圍擴大」）。原本列在第 4 節「不做」的「依內容自動決定框的大小」移進範圍，新的第 3.7 節；文件格式和 v4 一起升一次；`EvaluateLayout` 要多收 `UiText&`（量字），呼叫處照改。動到第 0、1、2、3.4、3.5、3.6、4、5、6、7、10 節。

**修訂 5（2026-12-10，核准前；對齊交界，不是新的使用者決定）**：I4-ui 宣告修訂 9（`0223fbe29`）第 9.3 節要用自動大小的實際大小判斷翻邊。修訂 4 已涵蓋（`EvaluateLayout` 回傳排版後的框）；第 6 節第 3 項點名這個用途，寫明讀法、時點（同一幀）、單位，第 7 節加一條測試。估時不變（在第 3.7 節測試的 3 小時內）。

## 0. 根據與讀的版本、時間估計

- 程式：`origin/gyo2` `e487f7b13`。
  - 版本：`kUiSchemaVersion = 3`、最低 1（`UiDocument.hpp:23-24`）；v3 的 `text_overflow` 依版本擋（`UiValidation.cpp:250-251`）。
  - **換行**：`UiText::Layout` 不給 `LayoutOptions::maxWidth`，只在 `\n` 換行（`UiText.cpp:28-52`）；`text` Module 已有依寬換行（`TextStyle.hpp:77`；UAX #14 的換行機會，沒有機會就溢出、不硬切，`text.zh-Hant.md` TX-4，`TextContext.cpp:330`）。
  - **顯示**：`UiElement` 沒有可見性欄位（`UiDocument.hpp:162-203`）。版面只有一條走訪（`UiRuntime.cpp:491-529` 的 `ElementWalk`），`EvaluateLayout`、`Compose`、`Update` 共用：走訪略過的元素不畫、不參與命中、焦點、事件、編輯（`:1156-1160` 的 `present`、`:1284-1303` 的 Tab）。
  - **位置**：`UiRectTransform::position` 是文件裡的固定值（`UiDocument.hpp:75-81`）；binding 只能決定文字、顏色（select）、slider／清單／文字框的值。
  - 作者已能拿到的：`UiRuntime::EvaluateLayout`＋`HitTestUiLayout`（`interactiveOnly=false` 時連 panel、清單項目都回，帶 `listItemIndex` 與像素框；`UiRuntime.hpp:51-53`、`:131`；PvP 已這樣用，`client_main.cpp:167-171`）、`FitDesignCanvas`（`UiRuntime.hpp:41`）。
- 別家：Bevy `6a911653f`（`~/Code/GitHome/bevy`）、Godot `94fc09c`（`~/Code/GitHome/godot`）。
- **時間估計**：~~11 小時~~ → **22 小時**（修訂 4）。原本的 11 小時：文件格式、驗證、寫回 2.5；runtime 的顯示與位置 1.5；換行與省略號的組合 2.5；測試 2.5；文件與 dev_log 1；審查與 L1 1。第 3.7 節加 11 小時：格式、驗證、寫回 1.5；量內容與兩段排版 4.5；`EvaluateLayout` 的簽名與呼叫處 1；測試 3；突變 0.5；文件 0.5。超過 1.5 倍（33 小時）或單一問題超過 2 小時就停下回報。

## 1. 先用遊戲講

A 在安全屋按 Tab 打開背包，游標停在第 3 格的「釘子盒」上（I4-ui 的 tooltip，研究 Q4 A）：

- 背包文件裡有一個 `tooltip` panel，寫 `"visible": {"binding": "tooltip.open"}`、`"position": [{"binding": "tooltip.x"}, {"binding": "tooltip.y"}]`、`"fit_content": [true, true]`、`"max_width": 320`、`"max_height": 200`（修訂 4）；裡面的說明文字寫 `"line_break": "word_boundary"`、`"text_overflow": "ellipsis"`。
- I4-ui 的 System（遊戲層）：用 `EvaluateLayout`＋`HitTestUiLayout` 知道游標在第 3 格、它的框；計時到 0.4 秒；先寫內容的 binding、再 `EvaluateLayout` 拿到 tooltip 長成多大；格子右邊放得下就放右邊，否則翻到左邊；把 `tooltip.open`＝true、`tooltip.x`／`tooltip.y`＝算好的設計座標寫進 `UiBindings`。
- `gyo.ui` 這一幀：`tooltip` 出現在算好的位置；寬度照名字與說明需要的寬、最多 320；說明「長さ 5 cm の鉄釘。壁や床に打ち込める。…」在框寬裡換行，框跟著行數長高；長到 200 還放不下時，最後一條放得下的行的行尾變成「…」（Q1 A）。說明只有一行的物品，tooltip 就只有一行高。
- 游標離開：遊戲把 `tooltip.open` 寫成 false，`tooltip` 連同子元素不畫、不擋游標（它本來就不可互動）。
- 沒寫這三個鍵的文件（Object_PvP 的五份選單、效能 overlay）：讀出的值、畫出的像素都和現在一樣。

延遲、哪一側、跟不跟游標、手把選到時要不要立刻出現——全是 I4-ui 的規則；`gyo.ui` 只給「換行」「顯不顯示」「放在哪」。

## 2. 別家對照（AGENTS §2.1）

| 項目 | **Bevy**（主參考） | **Godot**（第二家） | GYO（本批） |
|---|---|---|---|
| 換行的選項 | `TextLayout.linebreak: LineBreak`（`bevy_text/src/text.rs:134-140`）：`WordBoundary`（預設，UAX #14）、`AnyCharacter`、`WordOrCharacter`、`NoWrap`（`:1540-1555`），交給 parley 的 `WordBreak`／`OverflowWrap`／`TextWrapMode`（`bevy_text/src/pipeline.rs:200-212`） | `Label.autowrap_mode`：`AUTOWRAP_OFF`（預設，`scene/gui/label.h:44`）、`ARBITRARY`、`WORD`、`WORD_SMART`（`servers/text/text_server.h:98-103`），換成 TextServer 的換行旗標（`label.cpp:278-294`） | `line_break`：`no_wrap`（不寫時）、`word_boundary` |
| 換行的寬 | UI 節點的內容框寬；`NoWrap` 時不設限（`bevy_ui/src/widget/text.rs:412-417`） | 控制項的寬（`label.cpp:294`） | 元素自己的框寬（像素，已乘 fit 倍率），同 `text_overflow` |
| 換行＋省略號 | 沒有省略號 | 換行開著時，只在「有行放不下（垂直）」時對**最後一條放得下的行**強制加省略號（`label.cpp:316-317`、`:343-345`、`:367-374`；放得下的行數 `:1127-1166`）；換行關著時每行各自截（`:377-403`） | 見第 3.1 節與第 10 節 Q1 |
| 隱藏 | 兩種：`Display::None`（不排版、不畫，子也一樣，`bevy_ui/src/ui_node.rs:1442-1454`）、`Visibility::Hidden`（排版照舊、不畫；子預設 `Inherited` 跟著隱藏，`bevy_camera/src/visibility/mod.rs:83-96`）。隱藏的節點不被 picking 命中（`bevy_ui/src/picking_backend.rs:182-194`）、Tab 導覽跳過整棵子樹（`bevy_input_focus/src/tab_navigation.rs:340-345`）；焦點只在實體被刪時清（`bevy_input_focus/src/lib.rs:412`），隱藏不清 | `CanvasItem.visible`；子跟著（`is_visible_in_tree`＝自己與父都可見，`scene/main/canvas_item.cpp:72-75`）。隱藏的不被命中（`scene/main/viewport.cpp:1863-1866`）、不能取得焦點（`scene/gui/control.cpp:3047-3049`），已有焦點時被釋放（`viewport.cpp:2334-2336`） | `visible`（boolean 的 binding 或清單項目欄位）；隱藏＝連同子元素與清單項目都不排、不畫、不命中、Tab 跳過 |
| 框依內容決定大小（修訂 4） | `Node.width`／`height` 寫 `Val::Auto`，加 `min_width`／`max_width`／`min_height`／`max_height`（`bevy_ui/src/ui_node.rs:555-580`）；文字經 `ContentSize` 的 `Measure` 回報需要的大小（`bevy_ui/src/measurement.rs:97-99`，文字的實作 `bevy_ui/src/widget/text.rs:202-240`）；taffy 先依內容量、再用 min／max 夾住，父節點 `Auto` 時依子節點長（flexbox） | 每個 Control 有「最小尺寸」（`get_combined_minimum_size`）：比錨點與 offset 算出的框大時，往 `grow_horizontal`／`grow_vertical` 的方向撐大（`scene/gui/control.cpp:2279-2310`）；`PanelContainer` 的最小尺寸＝子節點的最小尺寸＋樣式的邊距（`scene/gui/panel_container.cpp:35-42`）；`Label` 另有 `max_lines_visible`（`scene/gui/label.h:78`） | rect 每一軸可以寫 `fit_content`，大小＝內容量夾在 `min_*`／`max_*` 之間；往 pivot 的反方向長（第 3.7 節） |
| 位置由誰定 | 沒有資料綁定：System 每幀寫 `Node.left`／`top`（`ui_node.rs:529`、`:543`，`PositionType::Absolute` 相對父節點，`:1748-1753`）。選用 widget 的 `Popover` 在 `PostUpdate`、layout 之後挑沒被視窗裁到的候選位置，直接改 transform（`bevy_ui_widgets/src/popover.rs:64-92`、`:228-260`、`:315-321`） | 沒有資料綁定：腳本呼叫 `Control.set_position`（`scene/gui/control.cpp:1555-1567`）；tooltip 的翻邊做在 Viewport 裡（研究 3.2，`viewport.cpp:1714-1750`） | rect 的 `position` 每一軸可以寫數字或 binding／清單項目欄位（設計畫布單位，照原本的 anchor／pivot 算） |

**歸納**：兩家的換行都是文字上的一個列舉；隱藏時「不畫、不命中、子跟著、Tab 跳過」兩家相同；位置在兩家都是「程式改節點的欄位」。`gyo.ui` 是文件驅動（`ui.zh-Hant.md` 第 3.1 節：文件樹，不是實體），程式改不到文件裡的欄位，**「程式寫元件欄位」在 `gyo.ui` 的對應就是「程式寫 binding、文件的欄位讀 binding」**（文字、顏色已經這樣做）。

## 3. 這一批做的

### 3.1 文字換行：`line_break`

文字樣式加一個欄位 `line_break`：

| 值 | 行為 | 對應 |
|---|---|---|
| `no_wrap`（不寫時） | 現在的行為：只在 `\n` 換行 | Bevy `NoWrap`、Godot `AUTOWRAP_OFF` |
| `word_boundary` | 依元素框寬，在 UAX #14 的換行機會換行；一個沒有換行機會的長字串放不下時溢出、不硬切（`text` 的 TX-4） | Bevy `WordBoundary`、Godot `AUTOWRAP_WORD` |

- **適用的元素**：`text`、`button`（框裡一段自由的文字）。`horizontal_slider` 的標籤不收（和數值共用一行，換行會壓到滑桿）；`text_field` 不收（單行輸入，捲動是另一項）。鍵清單不收的元素寫了照舊被拒；程式組出的文件設了，驗證拒絕（同 `text_overflow` 對 `text_field` 的處理）。
- **對齊**：每一行在框寬裡照 `horizontal_align` 對齊（`LayoutOptions::align` 以 `maxWidth` 為基準）；整塊照 `vertical_align` 放。
- **和 `text_overflow` 的組合**（使用者定案 A，第 10 節 Q1）：
  - `clip`：換好的行全部照排，超出框高的部分被裁切矩形裁掉（現在的裁法）。
  - `ellipsis`：「被截掉的地方都看得到省略號」——(a) 換行後仍比框寬的行（沒有換行機會的長字串）照 v3 的規則各自截；(b) 行數超出框高時，放不下的行不畫，**最後一條放得下的行**截到「留下的字＋省略號」放得進框寬（Godot 換行開著時的做法）。一條都放不下時留第一行（照舊被裁）。
- **不改 `text` Module 的介面**：`UiText::Layout` 加一個可選的 `maxWidth`（快取的鍵跟著加），交給 `LayoutOptions::maxWidth`。

### 3.2 顯示：`visible`

元素加一個欄位 `visible`，值是一個值來源（和文字的 `{"binding": …}`／`{"item_field": …}` 同形）：

```json
"visible": {"binding": "tooltip.open"}
```

- 型別：binding 必須宣告成 `boolean`；`item_field` 只能在 `fixed_step_list` 的樣板裡、欄位型別必須是 `boolean`。不符 → `BindingTypeMismatch`（驗證時）。
- 不寫：一直顯示（現在的行為）。
- 值是 false：這個元素**連同子元素與清單項目**這一幀不排版、不畫、不參與命中、焦點（Tab 跳過）、事件；正在編輯的文字框被隱藏時編輯結束（UI-4）。走的是現有「走訪略過」的同一條路，所以「畫出來的就是能互動的」照舊成立。
- 隱藏**不是失敗**：不進 `UiFrame::skipped`／`UiLayout::skipped`（那是「沒做成」的清單）。binding 沒給或型別不符才是失敗，照現有規則列進 `skipped`。
- 焦點：隱藏的元素原本有焦點時，焦點 id 留著（Tab 從它往下找、確定鍵對它無效），再出現時焦點還在。照 Bevy（隱藏不清焦點，只在刪除時清）；Godot 會釋放焦點，不取。
- 子元素不能「父隱藏、子顯示」：不取 Bevy 的 `Visibility::Visible` 覆寫（Godot 也沒有）；要分開顯示就把它放在父的外面。
- `gyo.ui` 沒有流式排版（兄弟不會因為誰隱藏而移動），所以 Bevy 的 `Display::None` 與 `Visibility::Hidden` 在這裡效果相同，只做一個。

### 3.3 位置：rect 的 `position` 可以讀 binding

`rect.position` 的每一軸可以是數字（現在的寫法）或值來源：

```json
"rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0],
          "position": [{"binding": "tooltip.x"}, {"binding": "tooltip.y"}], "size_delta": [240, 96] }
```

- 單位：設計畫布單位，和寫死的數字一樣照 anchor、pivot 算（`ResolveDesignRect`）。一軸綁、另一軸寫數字也可以。
- 型別：binding 是 `number` 或 `integer`；`item_field` 同上（樣板裡、欄位 `number`／`integer`）。不符 → `BindingTypeMismatch`。
- 執行期讀到非有限值（NaN、inf）→ 那個元素照「單一元素失敗」略過、列進 `skipped`（`RuntimeState`），同負尺寸。
- 只開放 `position`。`size_delta`、`anchor`、`pivot` 不開放（第 4 節）。

### 3.4 文件格式：版本 4

- `kUiSchemaVersion` 3 → 4。`line_break`、`visible`、`position` 裡的值來源、（修訂 4）`fit_content` 與四個上下限只在 `version >= 4` 的文件裡允許；v1～v3 文件寫了 → `UnsupportedVersion`，指到該欄位的 JSON Pointer（照 v2、v3 的先例）。
- 不寫 → 現在的行為；v1～v3 文件讀出的值、畫出的結果不變；現有的 golden（`golden_v1`、`golden_v2`、`document_v1` 等）不動。
- writer：照讀到的寫回（寫了 `no_wrap` 就寫 `no_wrap`，沒寫就不寫；照 `text_overflow` 修訂 2 的「寫了就算」）。
- 不認得的值（例 `"line_break": "anywhere"`）→ `ValidationFailed`。
- C++（`GYO::Ui` 的公開型別）：
  - `enum class UiLineBreak : std::uint8_t { NoWrap, WordBoundary }`（`UiTypes.hpp`，和 `UiTextOverflow` 並排）；`UiTextStyle` 加 `std::optional<UiLineBreak> lineBreak`。
  - `UiElement` 加 `std::optional<UiValueReference> visible`。
  - `UiRectTransform` 加 `std::array<std::optional<UiValueReference>, 2> positionSources`（有值的那一軸讀它、`position` 的那一軸不用；沒值照舊用 `position`）。名字實作時照同一個 struct 的寫法定。
  - `UiText::Layout` 加 `std::optional<float> maxWidth = std::nullopt`。
  - （修訂 4）`UiRectTransform` 加 `std::array<bool, 2> fitContent`、`std::array<std::optional<float>, 2> minSize`、`maxSize`（JSON 是 `fit_content`、`min_width`、`max_width`、`min_height`、`max_height`，第 3.7 節）。
  - （修訂 4）`UiRuntime::EvaluateLayout`、`EvaluatePreviewLayout` 加 `UiText& text` 參數（量字要字型；同 `Update`、`Compose`）。
- 資料契約測試：加 `golden_v4.json`（含三個新鍵、一軸綁一軸寫死、清單樣板裡的 `item_field`；修訂 4 再加 `fit_content` 與四個上下限）與寫回後的 canonical，讀出寫回逐位元組相同。

### 3.5 放在哪一層

全部在 `ui`（函式庫）裡：codec、驗證、`ElementWalk`（顯示、位置、修訂 4 的量內容）、`AppendText`／`UiText`（換行）。`ui_render`、`text` 不改。
（修訂 4）`EvaluateLayout` 的簽名改了，呼叫處只加一個引數 `UiText&`：`world_performance_overlay`（`WorldPerformanceOverlayModule.cpp:261`，加 `ResMut<UiText>`）、`games/object_fps_pvp/src/client_main.cpp:167`、測試（`RuntimeTests.cpp`、`UiContractTests.cpp`、`PerformanceOverlayTests.cpp:500`、`tests/object_fps_pvp/client/ClientTests.cpp:4277`）。`world_ui` 不改（`UpdateUi`、`ComposeUi` 已經拿 `UiText`）。

### 3.6 偏離 Bevy 與接合點（批次表〈每批的設計審查〉第 5 項）

| 點 | 衝突點 | 膠水 |
|---|---|---|
| 換行的預設 | Bevy 預設 `WordBoundary`，`gyo.ui` 不寫＝`no_wrap`。理由：v1～v3 的文件要畫得和現在一樣（資料契約的相容），master 也不換行。Godot 也是預設不換行 | 0 |
| 換行只有一種 | Bevy 另有 `AnyCharacter`、`WordOrCharacter`；`text` 的 TX-4 只有 UAX #14 的機會（沒有機會就溢出），做這兩種要改 `text` 的斷行。日文、中文在 UAX #14 本來就幾乎每字可斷，tooltip 用不上 | 0（之後在列舉加值、`text` 加旗標） |
| 顯示與位置由 binding 決定 | Bevy 是程式改元件欄位，`gyo.ui` 是文件樹（第 3.1 節的 (甲)，UI-RC1），程式改不到文件，所以由文件讀 binding——和文字、顏色已經走的路一樣。Bevy 的兩種隱藏收成一種（沒有流式排版） | 作者那一側：寫 binding（`UiBindings::Set`）；要「跟著某個元素」時，從 `EvaluateLayout` 的像素框用 `FitDesignCanvas` 換回設計單位（兩行，第 6 節） |
| 省略號＋換行 | Bevy 沒有省略號；取 Godot 的組合 | 0 |
| （修訂 4）依內容決定大小的排版模型 | Bevy 是 flexbox（taffy），兄弟節點會互相推開；`gyo.ui` 是 RectTransform（錨點＋offset，UI-RC1），沒有流式排版。所以取 Bevy 的「`Auto`＋min／max、文字回報需要的大小」，套在 RectTransform 上：長的方向照 pivot（同 Godot 的 grow direction）；父節點的內容量＝讓每個子元素都放得下的最小大小 | 兄弟不互相推：名字和說明上下疊時，名字要固定高度（一行＋`ellipsis`），說明的 offset 寫死在名字下面。名字也要換行時，要縱向排列的容器（第 4 節，另開） |
| （修訂 4）上下限的形式 | 照 Bevy 的 `min_width`／`max_width`／`min_height`／`max_height`（設計畫布單位）；不做 Godot 的「最多幾行」（`max_lines_visible`） | 要「最多 N 行」時，作者用 N × 行高寫 `max_height`（一行算式） |
| （修訂 4）量字的時機 | Bevy 的量測在 layout system 裡、拿字型系統；`gyo.ui` 的 `EvaluateLayout` 原本不拿 `UiText`，改成要拿（同 `Update`、`Compose`） | 呼叫者多傳一個引數；`world_ui` 的使用者不受影響 |

### 3.7 框依內容決定大小，加上限（修訂 4）

使用者的核心（原話，第 10 節）：「…核心是要配合自動換行時的顯示框自動修正配合，到設定極限了才進行「...」」。所以順序是：**依內容量大小 → 用上限夾住 → 超過上限才截**（Bevy、Godot、Web 的 `height: auto`＋`max-height` 都是這個順序）。

```json
"rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0],
          "position": [{"binding": "tooltip.x"}, {"binding": "tooltip.y"}],
          "fit_content": [true, true], "max_width": 320, "max_height": 200 }
```

1. **`fit_content`**：`[x, y]` 兩個 boolean，不寫＝`[false, false]`。寫 true 的那一軸，大小＝元素的內容量，夾在 `min_*` 與 `max_*` 之間；那一軸的 `size_delta` 不用（同第 3.3 節「綁了 binding 的軸不用寫死的數字」）。
   - 那一軸的錨點要是一點（`anchor_min` 等於 `anchor_max`）；撐開的錨點和 `fit_content` 同時寫 → `ValidationFailed`。理由：撐開時大小由父決定，再由內容決定就互相矛盾。
   - 往哪邊長：照 pivot。pivot 0 往右／往下長，1 往左／往上，0.5 兩邊各一半。同 Godot 的 grow direction（`control.cpp:2279-2310`）。
2. **上下限**：`min_width`、`max_width`、`min_height`、`max_height`，設計畫布單位，不寫＝不限。照 Bevy，任何元素都能寫，沒有 `fit_content` 的軸也照樣夾（夾錨點算出的大小）。負數、非有限值、max 比 min 小 → `ValidationFailed`。
3. **內容量**（設計單位）：
   - `text`、`button`：文字排出來的大小，用和畫的時候同一個字級（`pointSize × fit 倍率` 的像素，再除回倍率）。
     - 寬：`no_wrap` 是最長一行；`word_boundary` 是在可用的寬（自己的 `max_width`，沒有就不限）裡換行後最長的一行。
     - 高：用定好的寬換行後的總高。
   - `panel`、`container`：讓每個排出來的子元素都放得下的最小大小（Godot `PanelContainer`，`panel_container.cpp:35-42`；Bevy 的 `Auto` 父節點）。每個子元素照它那一軸的錨點算：
     - 錨在起點（anchor 0）：需要 `position + (1 − pivot) × 子的大小`。
     - 撐滿（anchor 0～1）：需要「子的內容量 − `size_delta`」。`size_delta` 寫負的邊距時，父就多出那段邊距。子沒有內容量時不算。
     - 其他錨點（中央、終點、部分撐開）：不算，照父最後的大小擺。
     - `visible` false 與被略過的子元素：不算。
   - 其他種類（`image`、`horizontal_slider`、`text_field`、`fixed_step_list`）：內容量 0，只看 `min_*`。
4. **兩段排版，先寬後高**（Bevy／taffy 也是寬定了才量文字的高）：
   1. 由下往上量寬；
   2. 由上往下定寬；
   3. 用定好的寬由下往上量高；
   4. 由上往下擺位置（原本的 `ElementWalk`）。
   - 只有寫了 `fit_content` 或上下限的子樹要量，沒寫的照現在一次算完。
5. **超過上限**：框停在上限，裡面的文字照 `text_overflow` 處理。`ellipsis` 照 Q1 A：最後一條放得下的行以「…」結尾；`clip` 時被裁掉。
6. **畫的＝命中的**：`EvaluateLayout`、`Compose`、`Update` 走同一份排版、同一處量。`EvaluateLayout` 因此要拿 `UiText`（第 3.4、3.5 節）。
7. **清單樣板裡**：可以用，每一列各自量。`fixed_step_list` 的 `item_step` 是固定的，列不會因為內容長而互相推開（第 4 節「縱向排列的容器」）。
8. **字型不在 `UiText`**：內容量當 0、照 `min_*`。同現在「字型不在就不畫那段字」。

## 4. 不在這一批（理由）

| 項目 | 不做的理由 | 之後要做時 |
|---|---|---|
| tooltip 的延遲、內容、跟隨、翻邊 | Q5 A：作者的規則（I4-ui） | — |
| `size_delta`／`anchor`／`pivot` 由 binding 決定 | 範圍是「顯示與位置」；tooltip 的大小用固定框＋換行＋省略號就夠（研究 4.3.3「最多幾行由版面設定決定」） | 照第 3.3 節的形，在那個欄位開放值來源 |
| ~~依內容自動決定框的大小~~ | 修訂 4 移進範圍（第 3.7 節） | — |
| 縱向／橫向排列的容器（兄弟節點依序排、互相推開；Bevy 的 flex、Godot 的 `VBoxContainer`） | 是另一層排版（流式），範圍是「框依內容長、到上限才截」；tooltip 用固定 offset 疊就夠（第 3.6 節） | 有點名的需求時另開 |
| 「最多幾行」的上限（Godot `max_lines_visible`） | 照 Bevy 只有尺寸上限（第 3.6 節） | 在 text 加一個鍵 |
| `AnyCharacter`、`WordOrCharacter`、`WORD_SMART` | 第 3.6 節 | 改 `text` 的斷行 |
| `horizontal_slider` 標籤、`text_field` 的換行 | 第 3.1 節 | 文字框多行是 `ui.zh-Hant.md` 第 2.2 節的另一項 |
| 父隱藏、子顯示 | 第 3.2 節 | — |
| 隱藏時釋放焦點（Godot） | 照 Bevy 不清 | 作者要時自己把焦點移走（`UiRuntime` 的焦點 API 有需求再加） |
| 指標事件（游標下的元素與清單第幾列、拖的開始、放下） | Q2 定案（修訂 2）：做成獨立的 picking Module，不寫死在 `gyo.ui` | 「研究卡」指標交互（picking）Module |
| 動畫（淡入淡出、移動的補間） | 作者每幀寫 binding 就能做；顏色的 alpha 由 binding 決定是另一個欄位 | 有點名的需求時另開 |

## 5. 對既有使用者的影響

| 使用者 | 影響 | 這一批做什麼 |
|---|---|---|
| Object_PvP 的五份 `pvp_*.json`、`doors.json` 等 | 無（不寫＝現在的行為，版本照舊） | 不改 |
| 效能 overlay（`world_performance_overlay/data/performance_overlay.ui.json`，v3） | 無 | 不改 |
| `UiText::Layout` 的呼叫者（只有 `ui` 自己：`UiRuntime.cpp:60`、`:834`，`UiTextEllipsis.cpp:26`、`:68`、`:88`） | 加預設參數，不寫照舊 | 換行的路徑傳 `maxWidth` |
| 程式組出 `UiDocument` 的人（測試、工具） | 新欄位都有預設（空），不設照舊 | 不改 |
| `EvaluateLayout` 的呼叫者（修訂 4，第 3.5 節列的那幾處） | 要多傳 `UiText&`；沒寫 `fit_content` 的文件結果和現在相同 | 只加引數，不改別的 |
| 卡 1（`item.json`、`ClientWorld.cpp`） | 不碰同一批檔 | — |
| I4-ui | 用本批的三個鍵做 tooltip 與拖的框（第 6 節）；懸停與拖放的認定不在本份（第 10 節 Q2） | 介面定案後回報主會話轉告 |

## 6. 給 I4-ui 的接法（介面）

1. **文件**（`version: 4`）：tooltip 放在畫布的最上層、畫在背包格之後（文件順序後＝畫在上面），`anchor_min`／`anchor_max`／`pivot` 都 `[0, 0]`，`position` 兩軸綁 binding；（修訂 4）大小不寫死：`fit_content: [true, true]`＋`max_width`／`max_height`（要最小寬時加 `min_width`）；`visible` 綁一個 boolean。名字：x 方向撐滿（`anchor` x 0～1）、y 固定高度一行、`text_overflow: ellipsis`。說明：x、y 都撐滿、`position`／`size_delta` 讓出邊距和名字的高度、`line_break: word_boundary`＋`text_overflow: ellipsis`。框的寬＝名字與說明需要的寬（加邊距）、最多 `max_width`；高＝說明換好的行數（加邊距與名字）、最多 `max_height`，超過才「…」。tooltip 裡不要放可互動元素（panel、text 不擋命中，`HitTestUiLayout(..., interactiveOnly=true)` 只找可互動的）。
2. **hover 到哪一格**：`state.runtime->EvaluateLayout(bindings.Table(), state.viewport, text)` → `HitTestUiLayout(layout.elements, 指標像素)`（`interactiveOnly=false`）→ 元素 id、`listItemIndex`、`boundsPixels`。指標像素＝`CursorPosition × scaleFactor − viewportPosition`（同 `world_ui` 的換算）。
3. **換成設計單位**：`const UiCanvasFit fit = FitDesignCanvas(document.designCanvas.size, state.viewport)`；設計座標＝`(像素 − fit.offset) / fit.scale`。翻邊用 `document.designCanvas.size` 判斷放不放得下。
   **讀排版後的實際大小（修訂 4；修訂 5 點名用途：I4-ui 修訂 9 第 9.3 節的翻邊）**：tooltip 的大小由內容決定，翻邊要用自動大小算出的實際大小。
   - **讀法**：
     1. 先把這一幀的內容 binding 和 `tooltip.open = true` 寫進 `UiBindings`。`visible` 為 false 的元素不排版，就不在結果裡。
     2. 呼叫 `state.runtime->EvaluateLayout(bindings.Table(), state.viewport, text)`。
     3. 在 `UiLayout::elements` 裡找 tooltip 根元素的 id，讀它的 `boundsPixels`。
   - **時點：同一幀**。`EvaluateLayout` 當場用傳進去的 binding 排版、量字，不讀上一幀的結果。I4-ui 的 System 在 `Update` 寫內容、量、決定 `tooltip.x`／`tooltip.y`；`ComposeUi`（`PostUpdate`）用同一份 binding 畫，畫出來的大小就是量到的大小（第 3.7 節第 6 項）。位置不影響大小，所以一幀量一次就夠。
   - **單位**：`boundsPixels` 是 UI 排版區的像素（`UiViewport`，左上為原點、y 向下；不含 `world_ui` 的 `viewportPosition`）。換成設計畫布單位：大小＝`boundsPixels.width / fit.scale`、`boundsPixels.height / fit.scale`（排版本來就在設計單位算，`ToPixels` 只乘倍率、加位移，`UiRuntime.cpp` 的 `ToPixels`，所以除回去就是原值）。翻邊和 `document.designCanvas.size` 比，或直接用像素和 `state.viewport` 比，兩種都可以；寫回 `tooltip.x`／`tooltip.y` 用設計單位。
   - `UiText` 是 `world_ui` 的 Resource（`ResMut<Ui::UiText>`）。
4. **寫 binding**：在 `Update` 寫 `UiBindings`（`tooltip.open`、`tooltip.x`、`tooltip.y`、內容的字串）；`ComposeUi`（`PostUpdate`）同一幀就用新值畫。
5. 延遲與重新計時（Godot 的 0.5 s、移動 5 px）、真實時間、鍵盤選到時立刻出現，都在 I4-ui 的 System。
6. **每幀跟著游標（修訂 1，回應 #474 第 9.3 節）**：做得到，而且是同一幀、不落後一幀。一幀的順序：
   - `UpdateUi`（`Main`／`PreUpdate`，在 `input` 的 `InputSet` 之後，`WorldUiModule.hpp:7`、`:38-39`）；
   - I4-ui 的 System（`Update`）讀**這一幀**的 `CursorPosition`，換成設計單位（第 3 項），寫 `drag.x`／`drag.y`（或 `tooltip.x`／`tooltip.y`）；
   - `ComposeUi`（`PostUpdate`，`WorldUiModule.hpp:13`、`:40-41`）用剛寫的值排版、畫。

   `ElementWalk` 每次走訪都用 `ResolveElementReads` 重讀 binding（`UiRuntime.cpp:508`，沒有快取），本份的位置也在那裡讀，所以每幀寫就每幀動，不必另外通知。

   要注意的只有命中：跟著游標的框畫在最上層、就在游標下。`UpdateUi` 只對可互動元素命中（`UiRuntime.cpp:1213-1215`），框裡只有 panel、text 就不擋按鈕；但遊戲自己的 `HitTestUiLayout(..., false)` 會回到這個框，遊戲要略過它的 id，或者把框放在游標旁邊、不蓋住游標。之後 picking Module 的「不被命中」怎麼標，照那張研究卡定案。

## 7. 測試、突變、停止條件

**順序：重現 → 失敗的 Test → 修**（AGENTS §2.5）。

1. **重現**（先失敗）：一份 v4 文件，`text` 放一段比框寬的說明並寫 `line_break: word_boundary`——斷言「排出的行不只一行、每行都在框寬內」；一個 panel 的 `visible` 綁 false——斷言繪製清單裡沒有它；`position` 綁 (30, 40)——斷言它的框在那裡。改之前讀檔就失敗（不認得的鍵）。
2. ui 層（`tests/common/ui/`，標籤 `cpu`）：
   - 換行：依框寬換行；`\n` 仍硬換行；沒有換行機會的長字串溢出不切；對齊在框寬裡；`no_wrap` 與不寫畫出的字形和現在相同（以現有排字測試為準，不改它們）；`button` 也換。
   - 換行＋省略號：行數超過框高時最後一條放得下的行以 `…` 結尾、後面的行不畫；仍比框寬的長字串照 v3 截；`clip` 時超出的行照舊被裁。
   - 顯示：false 時不畫、子元素與清單項目也不畫；不命中、Tab 跳過；編輯中的文字框被隱藏時編輯結束；隱藏不進 `skipped`；binding 沒給 → 進 `skipped`；清單樣板裡的 `item_field` 逐項決定。
   - 位置：綁的軸用 binding 的值、另一軸用寫死的數字；anchor／pivot 照算；命中跟著走；`integer` 也可；NaN → 進 `skipped`。
   - （修訂 4）依內容決定大小：
     - text 的寬、高跟著字長；
     - 到 `max_*` 停住，文字照 Q1 A 截；
     - `min_*` 撐住短字；
     - pivot 0／0.5／1 的長法；
     - panel 依子元素長，撐滿的子用 `size_delta` 當邊距、起點錨的子用 `position + 大小`；
     - 隱藏的子不算；
     - 父依子長時，子的換行寬是父定下的寬；
     - 沒寫的文件結果和現在相同（現有測試不改）；
     - `EvaluateLayout` 的框等於 `Compose` 畫的框；
     - （修訂 5）同一幀：改了內容 binding 之後立刻 `EvaluateLayout`，拿到的就是新內容的大小（不是上一幀的），除以 `fit.scale` 等於設計單位的大小；
     - 清單裡每一列各自量；
     - 字型不在時照 `min_*`；
     - 驗證：撐開的錨點＋`fit_content` 拒、上下限負數／max<min 拒、v3 文件寫了拒。
   - codec：v4 讀寫往返（`golden_v4`）；v3 文件寫了三個鍵任一 → `UnsupportedVersion`、指到該欄位；型別不符 → `BindingTypeMismatch`；`item_field` 在樣板外 → 拒；不認得的 `line_break` 值 → `ValidationFailed`；`horizontal_slider`／`text_field` 寫 `line_break` → 拒；v1～v3 golden 寫回逐位元組相同（現有測試）。
3. **突變**（D184：突變所在檔在本 PR 的 diff 內的既有突變，加上本批新增的）：本批新增約 10 條，預期都 killed——`visible` 讀了不看值（永遠顯示）、隱藏時只略過自己不略過子元素、隱藏寫進 `skipped`、位置的 binding 被忽略（用寫死的數字）、x／y 對調、換行不傳 `maxWidth`、快取的鍵不含 `maxWidth`、換行＋省略號時不截最後一行、版本檢查拿掉、writer 把沒寫的 `line_break` 寫成 `no_wrap`。加進 `docs/architecture/target/v2/scripts/ui_mutations.json`。修訂 4 再加約 7 條：`fit_content` 不看（用 `size_delta`）、`max_*` 不夾、`min_*` 不夾、長的方向不看 pivot、撐滿的子的 `size_delta` 正負弄反、隱藏的子也算進內容量、量高時用沒換行的寬。
4. **不放寬既有判定**：現有測試的期望值一條都不改。「比最新版高就拒」那兩條測試的輸入跟著最新版改（v3 那批的修訂 1 第 1 項同形：判定不變、輸入改），會寫進修訂。其他要改時先停下回報。
5. **停止條件**：時間盒（第 0 節）；需要改 `text` Module 的介面、`world_ui`、`ui_render`、遊戲層；要放寬既有判定——任一項先停，回報主會話。例外（修訂 4）：`EvaluateLayout` 的呼叫處（第 3.5 節列的）只加 `UiText&` 引數；要改別的就停。`ClientTests.cpp` 若和卡 1 碰到同一段，先回報主會話。

## 8. 審查

- 設計審查：Opus／high（批次表〈每批的設計審查〉，唯讀，讀本宣告與第 2 節的對照）。
- 純淨 Code Review：Fable／high（機制級；`.claude/agents/pure-code-reviewer.md`，只給 git 範圍）。
- 報告放主 checkout 的 `build/evidence/v8-arch-gyo2-ui-wrap-binding/`。

## 9. 完成條件

PR 到 `gyo2`（標題 `feat(ui): …（v8-arch-gyo2-ui-wrap-binding）`）、L1 三平台綠、D184 突變全 killed、dev_log 同一變更、`ui.zh-Hant.md` 第 4.1、4.4、4.5 節補上三個鍵與版本 4、審查的 blocker 處理完、把合併前核准要看的項目回報主會話。合併只在使用者說「合併」時由主會話做。

## 10. 要使用者定的

### Q1　換行與省略號一起用時，省略號放哪——**定案：A**（修訂 3）

- **定案**：A（照 Godot `Label`）。沿用同一個 `ellipsis` 值，語意「被截掉的地方看得到 …」；內容見第 3.1 節。
- **使用者原話**（2026-12-10，side chat，主會話已核對 transcript）：「照建議，選 A」。
- **比過的**：下表的 B（Unreal 的 `multiline_ellipsis` 另一個值）、C（不組合）。
- 出處：HANDOFF `v8-arch-gyo2-1210-472-wrap-ellipsis-a`（gyo2 `ad23d6498`）。

以下是定案前的比較（保留）：

| | 選項 | 別家 | 取捨 |
|---|---|---|---|
| **A** | `ellipsis` 的意思是「被截掉的地方看得到省略號」：換行開著時，行數超出框高就把最後一條放得下的行截成「…」結尾，後面的行不畫；換行後仍比框寬的行照 v3 各自截 | Godot `Label`（`label.cpp:316-317`、`:343-345`、`:367-374`） | 不加新值；tooltip 的說明框只放得下兩行時，第二行看得出被截；多 1～1.5 小時 |
| B | 另加一個值 `multiline_ellipsis`（垂直截），`ellipsis` 只管每行的水平截 | Unreal `ETextOverflowPolicy::MultilineEllipsis`（只讀公開文件，未讀源碼；見 `ui-text-overflow-declaration.zh-Hant.md` 第 2 節） | 作者能分開選；換行開著時 `ellipsis` 幾乎不會發生（只有沒換行機會的長字串），兩個值容易選錯 |
| C | 換行與省略號不組合：換行開著時超出框高的行照舊被裁一半 | Bevy（沒有省略號） | 最省；tooltip 被截時看不出來（`text_overflow` 那一批要修的正是這個） |

**建議 A**。兩家分歧（Godot 合在同一個值、Unreal 分兩個值），且動到文件格式的語意，所以交使用者。證據：第 2 節「換行＋省略號」一列。

### Q2　指標事件放不放進本份——**定案：不放進本份**（修訂 2）

- **定案**：指標事件（游標下的元素與清單第幾列、拖的開始、放下）不放進 `gyo.ui`、不放進本份；交給新開的「研究卡」指標交互（picking）Module。本份照原範圍（換行、顯示、位置）。
- **使用者原話**（2026-12-10，side chat，主會話已核對）：「研究卡內容可以，#472 照你建議，轉給主會話」；方向：「…把picking 這個一系列的功能做成module，能讓2D遊戲也可以用，抽象出來，而不是寫死在遊戲或者引擎中…」。
- **比過的**：修訂 1 的 A（放進本份，`gyo.ui` 的 `Update` 認命中路徑、懸停、拖放，版本 4 加 `pickable`）、B（另開一份，仍做在 `gyo.ui`、升版本 5）。
- **理由**：做進 `gyo.ui` 等於把 picking 寫死在 UI 裡，和使用者「做成 Module、2D 遊戲也能用」的方向相反（Bevy 也是獨立的 `bevy_picking`，UI 只是它的一個 backend，`bevy_ui/src/picking_backend.rs`）。
- 出處：HANDOFF `v8-arch-gyo2-1210-472-drop-pointer-half`（gyo2 `7cebae38c`）。修訂 1 的評估（設計、Bevy／Godot 對照、時數）留在本檔的 git 歷史 `6ea5b0f72`，研究卡可以參考。

### 範圍擴大：框依內容決定大小，加上限——**使用者決定，併進本份**（修訂 4）

- **使用者原話**（2026-12-10，side chat `local_66358218` 轉交，主會話也收到同一份）：「這個「...」其實是一個優化，核心是要配合自動換行時的顯示框自動修正配合，到設定極限了才進行「...」」；「選 A，轉給主會話和卡 2（參考bevy）」。
- **內容**：換行時框依文字內容長大，長到作者設的上限才停；超過上限的部分才用 Q1 A 的「…」。上限的形式由卡片照 Bevy 定（第 3.7 節：`min_width`／`max_width`／`min_height`／`max_height`）。
- **原本的處理**：第 4 節把「依內容自動決定框的大小」列為不做、「有點名的需求時另開」。使用者這次點名，並選擇併進本卡，不另開。
- **side chat 給的參考**：Bevy `ui_node.rs:570-580`、`measurement.rs:99`；Godot `label.h:125`、`:78`、`:204`、`rich_text_label.h:781`；Web `height: auto`＋`max-height`、`line-clamp`。本份重查後引用的行號見第 2 節。
- 出處：side chat 轉交訊息；HANDOFF 由主會話記。

### 卡片判的（不是使用者的話，可以推翻）

- 批次代號 `v8-arch-gyo2-ui-wrap-binding`；版本升到 4。
- 欄位名：`line_break`（Bevy `LineBreak`；值 `no_wrap`／`word_boundary` 照 Bevy 的名字轉 snake_case）、`visible`（Godot `visible`、Bevy `Visibility`）、`position` 的值來源沿用 `{"binding"}`／`{"item_field"}`（文字已有的形，不新增 binding 型別）。
- 換行只做 `word_boundary`；預設不換行（相容）；只給 `text`、`button`。
- 隱藏只有一種、子跟著隱藏、不進 `skipped`、不清焦點（照 Bevy）。
- binding 只開放 `position`，不開放 `size_delta` 等。
- 位置用設計畫布單位，不另加「像素 ↔ 設計」的公開函式（作者用 `FitDesignCanvas` 兩行換算）。
- （修訂 4）鍵名：`fit_content`（`[x, y]` boolean，Godot `fit_content` 的詞、照 `size_delta` 的兩軸寫法）、`min_width`／`max_width`／`min_height`／`max_height`（Bevy 的名字）。上限只做尺寸、不做「最多幾行」。
- （修訂 4）`fit_content` 的軸要點錨點（撐開的錨點拒絕）；往哪邊長照 pivot；上下限任何元素都能寫。
- （修訂 4）panel／container 的內容量只算「起點錨」與「撐滿」的子；不做縱向排列的容器。
- （修訂 4）`EvaluateLayout` 改簽名加 `UiText&`（不留舊簽名：留著的話，寫了 `fit_content` 的文件在舊簽名下量不到，畫的和命中的會不一樣）。
