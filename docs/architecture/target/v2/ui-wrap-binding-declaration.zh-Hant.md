# 事前宣告：gyo.ui 的文字換行，與元素的顯示、位置由 binding 決定（`v8-arch-gyo2-ui-wrap-binding`）

更新：2026-12-09（新頁）。Owner：架構（GYO2 主會話開的任務卡，研究 #471 第 6 節的「卡 2」）。**狀態：等使用者動工前核准（修訂 1：加第 3.7 節與 Q2）**。
屬上段（動到 `gyo.ui` 文件格式＝資料契約、`GYO::Ui` 的公開型別），所以先交宣告、核准後才實作。

上層決定：HANDOFF `v8-research-ingame-info-q1-q5` 的 **Q5 A**（使用者 2026-12-09，原話「A，照建議」）：`gyo.ui` 只補兩個機制——文字換行（接 `text` 的 `maxWidth`）、元素的顯示與位置可以由 binding 決定；tooltip 的延遲、內容、翻邊由作者（I4-ui）用這兩個機制組。比過的 B（照 Godot 整套 tooltip 做進 Engine）、C（Engine 不動、遊戲用 HUD 那條路畫）沒選。

**用詞**：「卡片判」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可以推翻。

**修訂 1（2026-12-09，核准前）**：回應 I4-ui 宣告（#474）第 9.3 節經主會話轉來的兩件事。
1. I4-ui 的 Q1 選 A 時要的 `gyo.ui` 指標事件（游標下的元素與清單第幾列、拖的開始、放下）：評估寫在新的第 3.7 節（設計）、第 0 節（時數）、第 10 節 Q2（放進本份或另開，推薦放進本份）。**第 3.7 節只在 I4-ui 的 Q1 選 A、且 Q2 選 A 時做**；否則本份照原範圍。
2. 「位置由 binding 決定」能不能每幀跟著游標（拖的框、tooltip）：做得到，同一幀、不落後一幀；理由與接法寫在第 6 節第 6 項。

## 0. 根據與讀的版本、時間估計

- 程式：`origin/gyo2` `e487f7b13`。
  - 版本：`kUiSchemaVersion = 3`、最低 1（`UiDocument.hpp:23-24`）；v3 的 `text_overflow` 依版本擋（`UiValidation.cpp:250-251`）。
  - **換行**：`UiText::Layout` 不給 `LayoutOptions::maxWidth`，只在 `\n` 換行（`UiText.cpp:28-52`）；`text` Module 已有依寬換行（`TextStyle.hpp:77`；UAX #14 的換行機會，沒有機會就溢出、不硬切，`text.zh-Hant.md` TX-4，`TextContext.cpp:330`）。
  - **顯示**：`UiElement` 沒有可見性欄位（`UiDocument.hpp:162-203`）。版面只有一條走訪（`UiRuntime.cpp:491-529` 的 `ElementWalk`），`EvaluateLayout`、`Compose`、`Update` 共用：走訪略過的元素不畫、不參與命中、焦點、事件、編輯（`:1156-1160` 的 `present`、`:1284-1303` 的 Tab）。
  - **位置**：`UiRectTransform::position` 是文件裡的固定值（`UiDocument.hpp:75-81`）；binding 只能決定文字、顏色（select）、slider／清單／文字框的值。
  - 作者已能拿到的：`UiRuntime::EvaluateLayout`＋`HitTestUiLayout`（`interactiveOnly=false` 時連 panel、清單項目都回，帶 `listItemIndex` 與像素框；`UiRuntime.hpp:51-53`、`:131`；PvP 已這樣用，`client_main.cpp:167-171`）、`FitDesignCanvas`（`UiRuntime.hpp:41`）。
- 別家：Bevy `6a911653f`（`~/Code/GitHome/bevy`）、Godot `94fc09c`（`~/Code/GitHome/godot`）。
- **時間估計**：11 小時（文件格式、驗證、寫回 2.5；runtime 的顯示與位置 1.5；換行與省略號的組合 2.5；測試 2.5；文件與 dev_log 1；審查與 L1 1）。超過 1.5 倍（16.5 小時）或單一問題超過 2 小時就停下回報。
  - 加做第 3.7 節（指標事件）時：**+8 小時，合計 19 小時**（runtime 的命中路徑、懸停、拖與放 3；`pickable` 的格式與驗證 0.5；`world_ui` 轉成 Message 1；測試 2.5；突變 0.5；文件 0.5）；停在 1.5 倍＝28.5 小時。另開一份做的話約 +10 小時（另一份宣告、審查、L1，且要等本份合併後升到版本 5，或和本份搶同一批檔：`UiRuntime.cpp`、`RuntimeTests.cpp`、codec、驗證）。

## 1. 先用遊戲講

A 在安全屋按 Tab 打開背包，游標停在第 3 格的「釘子盒」上（I4-ui 的 tooltip，研究 Q4 A）：

- 背包文件裡有一個 `tooltip` panel，寫 `"visible": {"binding": "tooltip.open"}`、`"position": [{"binding": "tooltip.x"}, {"binding": "tooltip.y"}]`；裡面的說明文字寫 `"line_break": "word_boundary"`、`"text_overflow": "ellipsis"`。
- I4-ui 的 System（遊戲層）：用 `EvaluateLayout`＋`HitTestUiLayout` 知道游標在第 3 格、它的框；計時到 0.4 秒；格子右邊放得下就放右邊，否則翻到左邊；把 `tooltip.open`＝true、`tooltip.x`／`tooltip.y`＝算好的設計座標寫進 `UiBindings`。
- `gyo.ui` 這一幀：`tooltip` 出現在算好的位置；說明「長さ 5 cm の鉄釘。壁や床に打ち込める。…」照框寬自動換行；框只放得下兩行時，第二行的行尾變成「…」。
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
- **和 `text_overflow` 的組合**（卡片建議，第 10 節 Q1）：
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

- `kUiSchemaVersion` 3 → 4。`line_break`、`visible`、`position` 裡的值來源只在 `version >= 4` 的文件裡允許；v1～v3 文件寫了 → `UnsupportedVersion`，指到該欄位的 JSON Pointer（照 v2、v3 的先例）。
- 不寫 → 現在的行為；v1～v3 文件讀出的值、畫出的結果不變；現有的 golden（`golden_v1`、`golden_v2`、`document_v1` 等）不動。
- writer：照讀到的寫回（寫了 `no_wrap` 就寫 `no_wrap`，沒寫就不寫；照 `text_overflow` 修訂 2 的「寫了就算」）。
- 不認得的值（例 `"line_break": "anywhere"`）→ `ValidationFailed`。
- C++（`GYO::Ui` 的公開型別）：
  - `enum class UiLineBreak : std::uint8_t { NoWrap, WordBoundary }`（`UiTypes.hpp`，和 `UiTextOverflow` 並排）；`UiTextStyle` 加 `std::optional<UiLineBreak> lineBreak`。
  - `UiElement` 加 `std::optional<UiValueReference> visible`。
  - `UiRectTransform` 加 `std::array<std::optional<UiValueReference>, 2> positionSources`（有值的那一軸讀它、`position` 的那一軸不用；沒值照舊用 `position`）。名字實作時照同一個 struct 的寫法定。
  - `UiText::Layout` 加 `std::optional<float> maxWidth = std::nullopt`。
- 資料契約測試：加 `golden_v4.json`（含三個新鍵、一軸綁一軸寫死、清單樣板裡的 `item_field`）與寫回後的 canonical，讀出寫回逐位元組相同。

### 3.5 放在哪一層

全部在 `ui`（函式庫）裡：codec、驗證、`ElementWalk`（顯示與位置）、`AppendText`／`UiText`（換行）。`world_ui`、`ui_render`、`text` 不改。
加做第 3.7 節時：指標事件也在 `ui`；`world_ui` 只加一個 Message 型別、在 `UpdateUi` 裡轉送（同 `UiAction`，`WorldUiModule.cpp:304-305`、`:422`）。`ui_render`、`text` 仍不改。

### 3.6 偏離 Bevy 與接合點（批次表〈每批的設計審查〉第 5 項）

| 點 | 衝突點 | 膠水 |
|---|---|---|
| 換行的預設 | Bevy 預設 `WordBoundary`，`gyo.ui` 不寫＝`no_wrap`。理由：v1～v3 的文件要畫得和現在一樣（資料契約的相容），master 也不換行。Godot 也是預設不換行 | 0 |
| 換行只有一種 | Bevy 另有 `AnyCharacter`、`WordOrCharacter`；`text` 的 TX-4 只有 UAX #14 的機會（沒有機會就溢出），做這兩種要改 `text` 的斷行。日文、中文在 UAX #14 本來就幾乎每字可斷，tooltip 用不上 | 0（之後在列舉加值、`text` 加旗標） |
| 顯示與位置由 binding 決定 | Bevy 是程式改元件欄位，`gyo.ui` 是文件樹（第 3.1 節的 (甲)，UI-RC1），程式改不到文件，所以由文件讀 binding——和文字、顏色已經走的路一樣。Bevy 的兩種隱藏收成一種（沒有流式排版） | 作者那一側：寫 binding（`UiBindings::Set`）；要「跟著某個元素」時，從 `EvaluateLayout` 的像素框用 `FitDesignCanvas` 換回設計單位（兩行，第 6 節） |
| 省略號＋換行 | Bevy 沒有省略號；取 Godot 的組合 | 0 |
| （第 3.7 節）事件的目標 | Bevy 把事件沿父節點往上傳給 observer（`bevy_picking/src/events.rs:81-93` 的 `propagate`、`:121` `PointerTraversal`）；`gyo.ui` 沒有實體與 observer，改成事件帶「命中的元素到最上層的路徑」 | 遊戲在路徑裡找自己的格的 id（一個迴圈） |
| （第 3.7 節）懸停 | Bevy 有 `PointerOver`／`PointerOut` 事件（`events.rs:192`、`:256`）和 `HoverMap`；本份只給狀態（`hovered`），不給進出事件 | 遊戲和上一幀比（幾行）；有點名的需求再加事件 |
| （第 3.7 節）拖的門檻 | 照 Bevy：預設 0（第一次移動就開始，`events.rs:1175-1195`）；Godot 是 10 像素（`project_settings.cpp:1867`、`viewport.cpp:2072`） | 作者用 `SetDragThreshold` 設自己的值（I4-ui 放呈現檔） |
| （第 3.7 節）拖的預覽 | Godot 由引擎管預覽（`control.h:721` `set_drag_preview`）；Bevy 由 app 自己移節點並設 `Pickable::IGNORE`。照 Bevy | 作者用第 3.3 節的 `position` binding＋`"pickable": false`（第 6 節第 6 項） |

### 3.7 指標事件（修訂 1；只在 I4-ui 的 Q1＝A 且第 10 節 Q2＝A 時做）

**遊戲的例子**：背包開著，游標停在口袋第 2 格（釘子）→ 遊戲每幀讀到 `hovered` 的路徑裡有 `pocket_cell`、第 1 列，就開始算 tooltip 的延遲。按住左鍵往右拖超過門檻 → 收到 `DragStart{source=pocket_cell 第 1 列}`，遊戲把拖的框（`pickable: false`）跟著游標畫。在背包第 3 格放開 → 收到 `Drop{source=pocket_cell 第 1 列, target=pack_cell 第 2 列}`，遊戲送 `ItemRequest{Move}`。在三欄外放開 → `target` 是空的，遊戲送 `Drop`。拖到一半按 Esc → `DragCancel`，什麼都不送。

**前提（讀程式）**：格子在 `fixed_step_list` 的樣板裡，而樣板禁止可互動元素（`UiValidation.cpp:334-336`）；`Update` 只對可互動元素做命中（`UiRuntime.cpp:1213-1215`），焦點也只從那裡來（`:1218-1220`）；沒有拖——按鈕在按下時觸發（`:1231-1232`），只有滑桿會「抓住」（`:1245-1254`）。所以清單裡的格拿不到懸停，也沒有拖放。

**設計**：

1. **命中**：游標下最上層、而且自己和祖先都沒寫 `"pickable": false` 的元素，任何種類都算（panel、text、清單項目；同 `HitTestUiLayout(..., false)` 再濾掉 `pickable: false`）。可互動元素原本的命中（按鈕、滑桿、文字框）不變，只多濾掉 `pickable: false`。
2. **目標＝路徑**：`UiPointerTarget` 是「命中的元素 → 父 → … → 畫布最上層的子元素」的清單，每一項是元素 id＋清單第幾列（`listItemIndex`）。理由：格子是 panel、上面疊著 text，最上層命中的是 text；Bevy 靠事件往父節點傳（第 3.6 節），Godot 靠 `Label` 預設不接滑鼠（`label.cpp:1679` `MOUSE_FILTER_IGNORE`）。`gyo.ui` 給路徑，作者不必替每個 text 標「不接」。
3. **狀態**（`UiInteractionState` 加）：`hovered`（游標下的目標；游標不在、或沒有命中時是空的）、`dragging`（拖的來源，沒在拖時沒有值）。
4. **事件**（這一幀的，`UiRuntime::PointerEvents()` 回傳；每次 `Update` 先清空）：
   - `DragStart{source}`：在可命中的元素上按下（`source`＝按下那一刻的路徑），按住並離按下點的距離到門檻。Bevy `PointerDragStart`（`events.rs:396`，發出處 `:1175-1195`）；Godot `get_drag_data`（`control.h:718`，門檻 `viewport.cpp:2072`）。
   - `Drop{source, target}`：拖著時放開；`target`＝放開那一刻的命中路徑，空的＝放在沒有東西的地方。Bevy `PointerDragDrop`（`events.rs:521`）；Godot `drop_data`（`control.h:720`）。
   - `DragCancel{source}`：拖著時收到 cancel、游標不在了、來源元素這一幀沒排出（`visible` false、換了 canvas）。
   - 沒到門檻就放開：沒有指標事件（按鈕照現在在按下時觸發）。
   - 懸停只給狀態，不給進出事件（第 3.6 節）。
5. **門檻**：`UiRuntime::SetDragThreshold(float pixels)`，預設 0（照 Bevy）；單位是 `UiInput::pointerPixels` 的像素。
6. **文件格式（版本 4）**：任何元素可以寫 `"pickable": false`：它和子元素都不被命中（不懸停、不當放下的目標、不開始拖；裡面的按鈕也按不到）。不寫＝可命中。Bevy `Pickable::IGNORE`（`bevy_picking/src/lib.rs:199-256`；預設可懸停、會擋住下面），Godot `MOUSE_FILTER_IGNORE`＋`mouse_behavior_recursive`（`scene/gui/control.h:96`、`:290`）。要它的原因：拖的框與 tooltip 跟著游標、畫在最上層，不標的話放下的目標會是拖的框自己。C++：`UiElement` 加 `std::optional<bool> pickable`（照「寫了就算」寫回）。
7. **`world_ui`**：加 Message `UiPointer{root, event}`，`UpdateUi` 在 `Update` 之後轉送（同 `UiAction`）。遊戲在 `Update` 讀，同一幀。
8. **不變的**：清單樣板仍禁止可互動元素；焦點與 Tab 不受影響（格子拿不到焦點；鍵盤操作背包是 I4-ui 第 9.2 節第 11 條不做的）。在按鈕上按下後拖過門檻，按鈕照樣觸發、也會有 `DragStart`（同 Bevy：任何可命中的實體都有，`lib.rs:248-256`）；遊戲不理就好。
9. **不做**：右鍵與中鍵的拖、多指標與觸控、滾輪、懸停的進出事件、引擎管的拖的預覽、「能不能放」的詢問（Godot `can_drop_data`，`control.h:719`；遊戲看 `hovered` 的路徑自己決定、用 binding 換顏色）。

## 4. 不在這一批（理由）

| 項目 | 不做的理由 | 之後要做時 |
|---|---|---|
| tooltip 的延遲、內容、跟隨、翻邊 | Q5 A：作者的規則（I4-ui） | — |
| `size_delta`／`anchor`／`pivot` 由 binding 決定 | 範圍是「顯示與位置」；tooltip 的大小用固定框＋換行＋省略號就夠（研究 4.3.3「最多幾行由版面設定決定」） | 照第 3.3 節的形，在那個欄位開放值來源 |
| 依內容自動決定框的大小（Bevy 的 content size、Godot 的最小尺寸） | 是排版機制（要量字回寫框），`gyo.ui` 的 RectTransform 沒有這一層 | 有點名的需求時另開 |
| `AnyCharacter`、`WordOrCharacter`、`WORD_SMART` | 第 3.6 節 | 改 `text` 的斷行 |
| `horizontal_slider` 標籤、`text_field` 的換行 | 第 3.1 節 | 文字框多行是 `ui.zh-Hant.md` 第 2.2 節的另一項 |
| 父隱藏、子顯示 | 第 3.2 節 | — |
| 隱藏時釋放焦點（Godot） | 照 Bevy 不清 | 作者要時自己把焦點移走（`UiRuntime` 的焦點 API 有需求再加） |
| 動畫（淡入淡出、移動的補間） | 作者每幀寫 binding 就能做；顏色的 alpha 由 binding 決定是另一個欄位 | 有點名的需求時另開 |

## 5. 對既有使用者的影響

| 使用者 | 影響 | 這一批做什麼 |
|---|---|---|
| Object_PvP 的五份 `pvp_*.json`、`doors.json` 等 | 無（不寫＝現在的行為，版本照舊） | 不改 |
| 效能 overlay（`world_performance_overlay/data/performance_overlay.ui.json`，v3） | 無 | 不改 |
| `UiText::Layout` 的呼叫者（只有 `ui` 自己：`UiRuntime.cpp:60`、`:834`，`UiTextEllipsis.cpp:26`、`:68`、`:88`） | 加預設參數，不寫照舊 | 換行的路徑傳 `maxWidth` |
| 程式組出 `UiDocument` 的人（測試、工具） | 新欄位都有預設（空），不設照舊 | 不改 |
| 卡 1（`item.json`、`ClientWorld.cpp`） | 不碰同一批檔 | — |
| I4-ui | 用本批的三個鍵做 tooltip 與拖的框（第 6 節）；加做第 3.7 節時，用指標事件認懸停與拖放 | 介面定案後回報主會話轉告 |

## 6. 給 I4-ui 的接法（介面）

1. **文件**（`version: 4`）：tooltip 放在畫布的最上層、畫在背包格之後（文件順序後＝畫在上面），`anchor_min`／`anchor_max`／`pivot` 都 `[0, 0]`，`position` 兩軸綁 binding、`size_delta` 寫固定大小；`visible` 綁一個 boolean。說明文字 `line_break: word_boundary`＋`text_overflow: ellipsis`；名字一行 `text_overflow: ellipsis`。tooltip 裡不要放可互動元素（panel、text 不擋命中，`HitTestUiLayout(..., interactiveOnly=true)` 只找可互動的）。
2. **hover 到哪一格**：`state.runtime->EvaluateLayout(bindings.Table(), state.viewport)` → `HitTestUiLayout(layout.elements, 指標像素)`（`interactiveOnly=false`）→ 元素 id、`listItemIndex`、`boundsPixels`。指標像素＝`CursorPosition × scaleFactor − viewportPosition`（同 `world_ui` 的換算）。
3. **換成設計單位**：`const UiCanvasFit fit = FitDesignCanvas(document.designCanvas.size, state.viewport)`；設計座標＝`(像素 − fit.offset) / fit.scale`。翻邊用 `document.designCanvas.size` 判斷放不放得下。
4. **寫 binding**：在 `Update` 寫 `UiBindings`（`tooltip.open`、`tooltip.x`、`tooltip.y`、內容的字串）；`ComposeUi`（`PostUpdate`）同一幀就用新值畫。
5. 延遲與重新計時（Godot 的 0.5 s、移動 5 px）、真實時間、鍵盤選到時立刻出現，都在 I4-ui 的 System。
6. **每幀跟著游標（修訂 1，回應 #474 第 9.3 節）**：做得到，而且是同一幀、不落後一幀。一幀的順序：
   - `UpdateUi`（`Main`／`PreUpdate`，在 `input` 的 `InputSet` 之後，`WorldUiModule.hpp:7`、`:38-39`）；
   - I4-ui 的 System（`Update`）讀**這一幀**的 `CursorPosition`，換成設計單位（第 3 項），寫 `drag.x`／`drag.y`（或 `tooltip.x`／`tooltip.y`）；
   - `ComposeUi`（`PostUpdate`，`WorldUiModule.hpp:13`、`:40-41`）用剛寫的值排版、畫。

   `ElementWalk` 每次走訪都用 `ResolveElementReads` 重讀 binding（`UiRuntime.cpp:508`，沒有快取），本份的位置也在那裡讀，所以每幀寫就每幀動，不必另外通知。

   要注意的只有命中：`UpdateUi` 的命中用的是**上一幀**寫的位置，而且跟著游標的框畫在最上層、就在游標下，會擋住下面的格。
   - 有第 3.7 節時：拖的框與 tooltip 的根寫 `"pickable": false`，`hovered` 與 `Drop` 的目標就不會是它。
   - 沒有第 3.7 節時：遊戲自己的 `HitTestUiLayout(..., false)` 會回到拖的框，遊戲要略過它的 id。或者把框放在游標旁邊、不蓋住游標。
7. **有第 3.7 節時，第 2 項改成讀狀態與事件**：懸停讀 `InteractionState().hovered`；拖放讀 `world_ui` 的 `UiPointer` Message（`DragStart`／`Drop`／`DragCancel`）。在路徑裡找格子的元素 id，那一項的 `listItemIndex` 就是第幾格。門檻在初始化時用 `SetDragThreshold` 設（值放呈現檔）。第 3 項（換成設計單位）照舊，只有放拖的框時要用。

## 7. 測試、突變、停止條件

**順序：重現 → 失敗的 Test → 修**（AGENTS §2.5）。

1. **重現**（先失敗）：一份 v4 文件，`text` 放一段比框寬的說明並寫 `line_break: word_boundary`——斷言「排出的行不只一行、每行都在框寬內」；一個 panel 的 `visible` 綁 false——斷言繪製清單裡沒有它；`position` 綁 (30, 40)——斷言它的框在那裡。改之前讀檔就失敗（不認得的鍵）。
2. ui 層（`tests/common/ui/`，標籤 `cpu`）：
   - 換行：依框寬換行；`\n` 仍硬換行；沒有換行機會的長字串溢出不切；對齊在框寬裡；`no_wrap` 與不寫畫出的字形和現在相同（以現有排字測試為準，不改它們）；`button` 也換。
   - 換行＋省略號：行數超過框高時最後一條放得下的行以 `…` 結尾、後面的行不畫；仍比框寬的長字串照 v3 截；`clip` 時超出的行照舊被裁。
   - 顯示：false 時不畫、子元素與清單項目也不畫；不命中、Tab 跳過；編輯中的文字框被隱藏時編輯結束；隱藏不進 `skipped`；binding 沒給 → 進 `skipped`；清單樣板裡的 `item_field` 逐項決定。
   - 位置：綁的軸用 binding 的值、另一軸用寫死的數字；anchor／pivot 照算；命中跟著走；`integer` 也可；NaN → 進 `skipped`。
   - codec：v4 讀寫往返（`golden_v4`）；v3 文件寫了三個鍵任一 → `UnsupportedVersion`、指到該欄位；型別不符 → `BindingTypeMismatch`；`item_field` 在樣板外 → 拒；不認得的 `line_break` 值 → `ValidationFailed`；`horizontal_slider`／`text_field` 寫 `line_break` → 拒；v1～v3 golden 寫回逐位元組相同（現有測試）。
   - （第 3.7 節）指標事件：
     - 懸停：清單裡的格（panel＋text）被懸停時，路徑含 text、格、清單、列號；游標離開或不在 → 空。
     - `pickable: false`：它和子元素都不命中；裡面的按鈕按不到；下面的元素被命中。v3 文件寫了 → `UnsupportedVersion`；`golden_v4` 含它。
     - 拖：沒到門檻就放開 → 沒有事件；到了門檻 → 一次 `DragStart`，`source` 是按下時的路徑；放在別格 → `Drop` 的 `target` 是那一格；放在空處 → `target` 空；拖的框標 `pickable: false` 跟著游標時 `target` 不是它。
     - 取消：cancel、游標不在、來源被隱藏（`visible` false）→ `DragCancel`，之後放開沒有 `Drop`。
     - 門檻：預設 0 時第一次移動就開始；設 10 時移 9 像素不開始、移 10 開始。
     - 不變：按鈕在按下時照樣觸發；Tab 與焦點和現在相同。
     - `world_ui`（`tests/common/world_ui/` 或現有 `UiAction` 測試的同檔）：`UiPointer` 與 `UiAction` 一樣在 `UpdateUi` 後讀得到、帶 root。
3. **突變**（D184：突變所在檔在本 PR 的 diff 內的既有突變，加上本批新增的）：本批新增約 10 條，預期都 killed——`visible` 讀了不看值（永遠顯示）、隱藏時只略過自己不略過子元素、隱藏寫進 `skipped`、位置的 binding 被忽略（用寫死的數字）、x／y 對調、換行不傳 `maxWidth`、快取的鍵不含 `maxWidth`、換行＋省略號時不截最後一行、版本檢查拿掉、writer 把沒寫的 `line_break` 寫成 `no_wrap`。加進 `docs/architecture/target/v2/scripts/ui_mutations.json`。加做第 3.7 節時再加約 6 條：`pickable` 不看、`pickable` 不傳給子元素、門檻不比（按下就開始）、`Drop` 的目標用來源、來源隱藏時不發 `DragCancel`、路徑只有命中的元素（沒有祖先）。
4. **不放寬既有判定**：現有測試的期望值一條都不改。「比最新版高就拒」那兩條測試的輸入跟著最新版改（v3 那批的修訂 1 第 1 項同形：判定不變、輸入改），會寫進修訂。其他要改時先停下回報。
5. **停止條件**：時間盒（第 0 節）；需要改 `text` Module 的介面、`world_ui`、`ui_render`、遊戲層；要放寬既有判定——任一項先停，回報主會話。加做第 3.7 節時，`world_ui` 只允許加 `UiPointer` Message 與它的轉送，其他改動仍算停止條件。

## 8. 審查

- 設計審查：Opus／high（批次表〈每批的設計審查〉，唯讀，讀本宣告與第 2 節的對照）。
- 純淨 Code Review：Fable／high（機制級；`.claude/agents/pure-code-reviewer.md`，只給 git 範圍）。
- 報告放主 checkout 的 `build/evidence/v8-arch-gyo2-ui-wrap-binding/`。

## 9. 完成條件

PR 到 `gyo2`（標題 `feat(ui): …（v8-arch-gyo2-ui-wrap-binding）`）、L1 三平台綠、D184 突變全 killed、dev_log 同一變更、`ui.zh-Hant.md` 第 4.1、4.4、4.5 節補上三個鍵與版本 4、審查的 blocker 處理完、把合併前核准要看的項目回報主會話。合併只在使用者說「合併」時由主會話做。

## 10. 要使用者定的

### Q1　換行與省略號一起用時，省略號放哪

| | 選項 | 別家 | 取捨 |
|---|---|---|---|
| **A** | `ellipsis` 的意思是「被截掉的地方看得到省略號」：換行開著時，行數超出框高就把最後一條放得下的行截成「…」結尾，後面的行不畫；換行後仍比框寬的行照 v3 各自截 | Godot `Label`（`label.cpp:316-317`、`:343-345`、`:367-374`） | 不加新值；tooltip 的說明框只放得下兩行時，第二行看得出被截；多 1～1.5 小時 |
| B | 另加一個值 `multiline_ellipsis`（垂直截），`ellipsis` 只管每行的水平截 | Unreal `ETextOverflowPolicy::MultilineEllipsis`（只讀公開文件，未讀源碼；見 `ui-text-overflow-declaration.zh-Hant.md` 第 2 節） | 作者能分開選；換行開著時 `ellipsis` 幾乎不會發生（只有沒換行機會的長字串），兩個值容易選錯 |
| C | 換行與省略號不組合：換行開著時超出框高的行照舊被裁一半 | Bevy（沒有省略號） | 最省；tooltip 被截時看不出來（`text_overflow` 那一批要修的正是這個） |

**建議 A**。兩家分歧（Godot 合在同一個值、Unreal 分兩個值），且動到文件格式的語意，所以交使用者。證據：第 2 節「換行＋省略號」一列。

### Q2　I4-ui 的 Q1 選 A 時，指標事件放進本份還是另開（修訂 1）

| | 選項 | 取捨 |
|---|---|---|
| **A** | 放進本份（第 3.7 節），同一個 PR、一次升到版本 4 | `pickable` 是文件格式的鍵，和本份的三個鍵同一次升版；改的是同一批檔（`UiRuntime.cpp` 的 `Update`、`UiInteractionState`、codec、驗證、`RuntimeTests.cpp`），分開做會互相等或衝突；I4-ui 只等一份。本份 +8 小時（合計 19 小時），合併晚約一天 |
| B | 另開一份 | 本份照原範圍先合（tooltip 的機制早一天到）；指標事件那份要再寫宣告、審查、L1，並升到版本 5（或等本份合併後才動同一批檔），約 +10 小時；I4-ui 的拖放等兩份 |

**建議 A**（I4-ui 的 Q1 選 B 時，本題不用答，第 3.7 節不做）。理由：同一個文件格式的一次升版、同一批檔；I4-ui 的拖放與 tooltip 都要等本份，分兩份只是多一輪宣告與 L1。功能線上也是同一條（`gyo.ui` 給 I4-ui 的機制）。

### 卡片判的（不是使用者的話，可以推翻）

- 批次代號 `v8-arch-gyo2-ui-wrap-binding`；版本升到 4。
- 欄位名：`line_break`（Bevy `LineBreak`；值 `no_wrap`／`word_boundary` 照 Bevy 的名字轉 snake_case）、`visible`（Godot `visible`、Bevy `Visibility`）、`position` 的值來源沿用 `{"binding"}`／`{"item_field"}`（文字已有的形，不新增 binding 型別）。
- 換行只做 `word_boundary`；預設不換行（相容）；只給 `text`、`button`。
- 隱藏只有一種、子跟著隱藏、不進 `skipped`、不清焦點（照 Bevy）。
- binding 只開放 `position`，不開放 `size_delta` 等。
- 位置用設計畫布單位，不另加「像素 ↔ 設計」的公開函式（作者用 `FitDesignCanvas` 兩行換算）。
- （第 3.7 節）事件的目標用「命中元素到最上層的路徑」，不加 observer；懸停只給狀態、不給進出事件；拖的門檻預設 0（照 Bevy），作者用 `SetDragThreshold` 設；`pickable: false` 連子元素一起不命中（照 Godot 的 `mouse_behavior_recursive`，免得拖的框裡的 text 還被命中）；只做左鍵；`Update` 的回傳型別不改（呼叫處多），事件另用 `PointerEvents()` 取。
