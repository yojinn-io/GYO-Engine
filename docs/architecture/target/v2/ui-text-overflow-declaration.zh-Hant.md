<!-- batch: old-architecture-target-v2 -->
# 事前宣告：gyo.ui 文字超出元素寬時的處理（`v8-arch-gyo2-ui-text-overrun`）

更新：2026-12-07（修訂 2：審查後的差異，第 9 節第 3、6 項）。Owner：架構（GYO2 主會話開的任務卡）。**狀態：使用者 2026-12-06 動工前核准（主會話轉達，原話「核准」；範圍只做 `clip`＋`ellipsis`、效能 overlay 這一批改用省略號），實作中**。
屬上段（動到 `gyo.ui` 文件格式＝資料契約），所以先交宣告、核准後才實作。

上層決定：HANDOFF `v8-arch-gyo2-hud-gpu-line-split`（#449 做選項 A「驅動另起一行」；選項 C「gyo.ui 加過長文字的處理」另開這張卡）。
使用者原話：「只有一個問題就是如果GPU 名字太長，那個（顯示模式）會被截掉。」

## 0. 根據與讀的版本、時間估計

- 程式：`origin/gyo2` `b23f61095`。
  - 現在的行為：`UiRuntime.cpp` 的 `AppendText`（`:720-729`）用 `UiText::Layout` 排整段文字（`UiText.cpp:30-52`，`LayoutOptions` 不給 `maxWidth`，只在 `\n` 換行），照對齊放進元素的框，字形帶著裁切矩形畫（`:65-80`）；裁切矩形是元素框與祖先框的交集（`:508`、清單項目 `:528`）。所以超出元素寬的字被**硬裁**，常常裁在一個字的中間。
  - text Module 已有 `LayoutOptions::maxWidth`（依寬換行，`TextStyle.hpp`），ui 沒用；沒有省略號。
  - 文件版本：`kUiSchemaVersion = 2`、最低 1（`UiDocument.hpp:23-24`）；v2 的新東西（`text_field`、字串 payload）在驗證裡依版本擋（`UiValidation.cpp:394-395`、`:515-516`）。writer 永遠寫 `horizontal_align`／`vertical_align`（`UiSerialization.cpp:220-222`）。
- **時間估計**：7 小時（文件格式與驗證、寫回 1.5；排字截斷 2；測試 2；效能 overlay 0.5；文件與 dev_log 0.5；審查與 L1 0.5）。超過 1.5 倍（10.5 小時）或單一問題超過 2 小時就停下回報。

## 1. 先用遊戲講

Windows 實機開效能 HUD，GPU 名稱 `NVIDIA GeForce RTX 4070 Laptop GPU` 比 HUD 的行框（228）寬。

- 現在：畫到 `NVIDIA GeForce RTX 4070 La` 時，`p` 被切掉一半，看不出是被截掉的。
- 做完：HUD 的行選 `"text_overflow": "ellipsis"`，畫成 `NVIDIA GeForce RTX 4070 Lap…`，最後一個字是完整的「…」，讀的人知道後面還有字。
- 沒寫 `text_overflow` 的文件（Object_PvP 的五份選單）照舊裁掉，畫出來的像素和現在一樣。

## 2. 別家對照（AGENTS §2.1）

| 家 | 怎麼處理超出寬度的文字 | 預設 | 出處 |
|---|---|---|---|
| **Bevy**（主參考） | 只有**換行**：`TextLayout.linebreak`（`WordBoundary` 預設、`AnyCharacter`、`WordOrCharacter`、`NoWrap`）。UI 文字依節點寬換行，`NoWrap` 時寬度不設限。超出節點的部分由節點的 `Overflow`（`Visible` 預設、`Clip`、`Hidden`、`Scroll`）決定畫不畫。**沒有省略號、沒有縮小字級**（`crates/bevy_text`、`crates/bevy_ui` 內搜 `ellips` 零命中） | 換行＋不裁 | `bevy_text/src/text.rs:131-140`（`TextLayout`）、`:1540-1555`（`LineBreak`）；`bevy_text/src/bounds.rs:5-12`（`TextBounds`：只丟掉完全在界外的字）；`bevy_ui/src/widget/text.rs:412-417`（`NoWrap` → `UNBOUNDED`，否則節點寬）；`bevy_ui/src/ui_node.rs:1642-1654`（`OverflowAxis`，預設 `Visible`）。Bevy 版本 `6a911653f` |
| **Godot** | `TextServer::OverrunBehavior`：不截、按字截、按詞截、省略號、詞＋省略號、強制省略號（兩種）。由 TextServer 對一行做（`shaped_text_overrun_trim_to_width`），Label／Button 只選模式、傳寬度。省略號字元可設，預設 `…`；字型沒有 `…` 時改用三個 `.`，連 `.` 都沒有就只截不加。非強制的省略號模式下，截到少於 6 個字時改成只截不加。**縮小字級**是另一個獨立開關 `resize_font_to_fit`（在最小、最大字級之間二分搜尋） | Label、Button：不截；ItemList：省略號 | `servers/text/text_server.h:124-132`（列舉）、`text_server.cpp:2418-2448`（模式 → 旗標）；`modules/text_server_adv/text_server_adv.cpp:6246` 起（實作；`…`／`.` 的退路約 `:6296-6351`、`ell_min_characters = 6` 在 `:6360`、`:6385-6388`）；`scene/gui/label.h:48-49`（`el_char = U"…"`、預設不截）、`:81-83`（`resize_font_to_fit`、最小 10、最大 60）；`label.cpp:335`、`:368-374`、`:397-403`（每行套用）、`:194-208`（二分搜尋字級）；`button.h:49`、`item_list.h:131`、`tree.h:133`。LineEdit 沒有 overrun（捲動）。Godot 版本 `94fc09c` |
| Unity TextMeshPro | `TextOverflowModes`：Overflow、Ellipsis、Masking、Truncate、ScrollRect、Page、Linked；另有自動字級（auto size） | — | **未讀源碼**（本機沒有）。列舉名來自公開 API 文件 [TMPro.TextOverflowModes](https://docs.unity3d.com/Packages/com.unity.textmeshpro@4.0/api/TMPro.TextOverflowModes.html)；auto size 是卡片的記憶、未查證 |
| Unity UI Toolkit | `TextOverflow`：Clip、Ellipsis；省略號位置 Start／Middle／End | — | **未讀源碼**。[UIElements.TextOverflow](https://docs.unity3d.com/Packages/com.unity.ui@1.0/api/UnityEngine.UIElements.TextOverflow.html)；位置那一項是卡片的記憶、未查證 |
| Unreal UMG | `ETextOverflowPolicy`：Clip、Ellipsis、MultilineEllipsis、MiddleEllipsis（MiddleEllipsis 不支援多行） | Clip | **未讀源碼**（本機拿不到）。[ETextOverflowPolicy](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/SlateCore/ETextOverflowPolicy)、[Python TextOverflowPolicy](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/TextOverflowPolicy)（只讀了搜尋摘要） |

**歸納**：各家都把「超出時怎麼辦」做成元素上的一個列舉，作者選；**預設都是裁掉**（Godot Label、Unreal），或不處理（Bevy 換行＋不裁）。省略號是除了 Bevy 之外每家都有的；中間省略號只有 Unreal、Unity UI Toolkit 有；縮小字級在 Godot 是和截斷分開的另一個開關。

## 3. 取什麼、不取什麼

### 3.1 這一批做的

文字樣式加一個欄位 `text_overflow`，兩個值：

| 值 | 行為 | 對應 |
|---|---|---|
| `clip`（預設） | 現在的行為：整段排好、超出元素框的部分裁掉 | Unreal `Clip`、Godot `OVERRUN_NO_TRIMMING`＋clip、Unity UITK `Clip` |
| `ellipsis` | 一行比元素寬時，從行尾往前以**字素**為單位拿掉字，直到「留下的字＋省略號」放得進元素寬；行比元素窄時不動 | Godot `OVERRUN_TRIM_ELLIPSIS`、Unreal `Ellipsis`、Unity UITK `Ellipsis`（End）、CSS `text-overflow: ellipsis` |

- **以「行」為單位**：文字裡有 `\n` 時，每一行各自判斷、各自截（Godot 自動換行關閉時就是每行套用，`label.cpp:397-403`）。垂直方向超出照舊裁掉。
- **寬度**＝元素自己的框寬（像素，已乘 fit 倍率），不是祖先的裁切矩形（Godot 用控制項的寬；祖先的裁切仍照舊作用）。
- **對齊**：截好的行照原本的 `horizontal_align` 放（靠右的文字，省略號貼著右邊）。
- **適用的元素**：`text`、`button`、`horizontal_slider` 的標籤（這三種都有文字樣式）。
- **省略號的字元**：`…`（U+2026，Godot、CSS 的預設）。字型沒有 `…` 時改用 `...`（三個 U+002E），連 `.` 都沒有就只截、不加（同 Godot 的退路，`text_server_adv.cpp` 約 `:6296-6351`）。「字型沒有」＝用元素的字型排出來是 `.notdef`（glyph 0）。
- **連一個字都放不下**（框比省略號還窄）：畫省略號本身，超出的部分照舊被裁切矩形裁掉。
- **不取** Godot 的「少於 6 個字就不加省略號」：那是為了避免 `A…` 這種沒資訊的結果，但會讓「被截掉」又看不出來，正好是這次要修的問題。作者要避免時可以加寬元素。

### 3.2 不在這一批（理由）

| 項目 | 不做的理由 | 之後要做時 |
|---|---|---|
| 中間省略號（保留後綴） | 沒有點名的需求；GPU 名稱反而是保留前段（型號）較有用。Godot、Bevy 都沒有 | Unreal `MiddleEllipsis`、Unity UITK 的位置可對照；在列舉加一個值，截斷從兩端拿字，文件版本照 3.3 的方式處理 |
| 縮小字級（shrink to fit） | 是另一個機制（要最小字級等參數，Godot 也是獨立開關），會讓同一張表的行字級不一致，HUD 用不上 | 另開欄位（例 `min_point_size`），照 Godot `resize_font_to_fit` 的二分搜尋 |
| 依寬換行（Bevy 的做法） | 換行把橫向超出變成縱向超出，固定行高的 HUD 仍然被裁；而且要改的是排版而不是超出處理 | text Module 已有 `maxWidth`，要時另加欄位 |
| 按詞截（Godot `TRIM_WORD`） | 名稱、數字類文字按詞截會多留空白；沒有需求 | 列舉加值 |
| 自訂省略號字元 | 沒有需求；預設 `…`＋退路已涵蓋 | 加 `ellipsis` 字串欄位（Godot `ellipsis_char`、CSS `<string>`） |
| 多行省略號（Unreal `MultilineEllipsis`） | 現在不自動換行，沒有「下一行被裁一半」的情況 | 有換行之後再看 |
| text_field | 輸入中的欄位要看得到游標與組字；Godot LineEdit 是捲動而不是截斷。`text_field` 的鍵清單不收 `text_overflow`（寫了照舊被拒），組字、游標、選取完全不受影響 | 捲動是 ui 文件第 53 行的另一項 |

### 3.3 文件格式

- **版本升到 3**（照 v2 加 `text_field` 的先例：新欄位依版本擋，`UiValidation.cpp:394-395`）。`text_overflow` 只在 `version >= 3` 的文件裡允許；v1／v2 文件寫了它 → `UnsupportedVersion`，指到該欄位的 JSON Pointer。理由：舊版程式讀到新文件時，回報「版本不支援」比「不認得的鍵」清楚。
- 不寫 → `clip`。v1／v2 文件讀出的值、畫出的結果都不變；三個 golden（`golden_v1`、`golden_v2`、`document_v1`）不動。
- writer：`text_overflow` 不是 `clip` 時才寫（`clip` 不寫回，所以 v1／v2 文件寫回逐位元組相同）。
- 不認得的值（例 `"fade"`）→ `ValidationFailed`，指到該欄位。
- C++：`UiTextStyle` 加 `UiTextOverflow textOverflow{UiTextOverflow::Clip}`（`enum class UiTextOverflow : std::uint8_t { Clip, Ellipsis }`），和 `horizontalAlign`／`verticalAlign` 並排。

### 3.4 放在哪一層

在 **ui Module** 裡做（`AppendText` 前，用 text Module 現有的 `Layout`、`graphemeBoundaries`、`lines`、`PositionedGlyph::penX` 找截斷點，把「前段＋省略號」當一段新字串再排一次），**不改 text Module 的介面**。

- 理由：截斷後的字串仍是一段真的字串，`TextLayout` 的不變量（叢集覆蓋每個位元組一次，TX-3）不受影響；排字的快取照字串為鍵，不用新增鍵。
- 偏離 Godot：Godot 在 TextServer 裡截（省略號字形另存一份 `ellipsis_glyph_buf`，`label.cpp:904-908` 另畫）。照搬要改 text Module 的 `TextLayout` 資料形狀與 Rasterize，是公開介面的改動，這一批的需求用不上。之後有別的 text 使用者也要截斷時，再把這段搬進 text Module。
- 重新排「前段＋省略號」時，字距與連字可能讓寬度和估的不同：排完再量一次，仍超出就再往前退一個字素（有上限：最多退到空字串）。
- 方向：text Module 目前不做雙向文字（bidi），截斷只處理由左到右；之後加 bidi 時要一起看。

### 3.5 偏離 Bevy 與接合點（批次表〈每批的設計審查〉第 5 項）

- Bevy 沒有省略號，處理超出靠換行＋節點 `Overflow`。gyo.ui 的預設本來就偏離 Bevy（不換行、裁掉，master 的行為），這一批不改預設。
- 省略號的概念取 Godot／Unreal／CSS 的共同部分（列舉、預設裁掉、`…` 與退路）。**衝突點**：無——gyo.ui 是文件驅動，不是 Bevy 的元件組合，這個欄位不需要和 Bevy 的 `TextLayout`、`Overflow` 對接。**膠水**：0。之後若 gyo.ui 加換行，名字照 Bevy 的 `LineBreak`，和 `text_overflow` 是兩個獨立欄位（同 Godot `autowrap_mode` 與 `overrun_behavior` 分開）。

## 4. 對既有使用者的影響

| 使用者 | 影響 | 這一批做什麼 |
|---|---|---|
| Engine 的效能 overlay（`world_performance_overlay/src/OverlayDocument.cpp`，#449 的 HUD） | 不改則照舊裁 | **順便改**（建議）：文件升到 version 3，清單項目的行（`line`）與摘要（`summary`）加 `"text_overflow": "ellipsis"`。這是使用者回報的那個畫面，只改 Engine 自己的預設文件；不改這一處，使用者的問題仍在。#449 的「驅動另起一行」保留（省略號會吃掉行尾，驅動在自己那一行才看得到） |
| Object_PvP 的五份 UI 文件（`assets/object_fps_pvp/ui/pvp_*.json`） | 無（不寫＝`clip`，版本 2 照舊） | 不改：沒有看到過長的回報，要不要用由遊戲作者決定 |
| 測試的 golden 與 contract 文件 | 無 | 不改 |

## 5. 測試、突變、停止條件

**順序：重現 → 失敗的 Test → 修**（AGENTS §2.5）。

1. **重現**（先失敗）：效能 overlay 的行放一個比行框寬的 GPU 名稱，`Compose` 出的字形，最右一個字形的右緣超出行框（現在被裁切矩形蓋住）——斷言「每個字形都在元素框內、最後一個是省略號」。改之前失敗。
2. ui 層（`tests/common/ui/`）：
   - `ellipsis`：長字串截到放得下、最後是 `…`；短字串不動（不加省略號）；靠右對齊時省略號貼右邊；`\n` 的兩行各自截。
   - 退路：字型沒有 `…`（`BIZUDPGothic-Subset.ttf`、`GyoTextTestLatin.ttf` 都只有 `.`）→ `...`；連 `.` 都沒有（`GyoTextTestKana.otf`）→ 只截。有 `…` 的情況要一個含 `…` 的測試字型：在 `generate_test_fonts.py` 的 Latin 字型**另產一個新檔**（既有字型的位元組與 SHA 不動，README 加一列）。
   - `clip`（預設）：畫出的字形與現在相同（以現有的排字測試為準，不改它們）。
   - codec：v3 讀寫往返；v2 寫 `text_overflow` → `UnsupportedVersion`；不認得的值 → `ValidationFailed`；`text_field` 寫了 → 照舊拒；v1／v2 golden 寫回逐位元組相同（現有測試）。
3. **突變**（D184，只跑相關的）：省略號不加、截斷點多留一個字素、退路（`…` → `...`）拿掉、writer 把 `clip` 也寫出、版本檢查拿掉、預設改成 `ellipsis`。各一條，預期都 killed。
4. **不放寬既有判定**：現有測試的期望值一條都不改。要改時先停下回報。
5. **停止條件**：時間盒（第 0 節）；需要改 Engine 以外的層（遊戲、工具）；需要改 text Module 的公開介面；要放寬既有判定——任一項先停，回報主會話。

## 6. 審查

- 設計審查：Opus／high（批次表〈每批的設計審查〉，唯讀，讀本宣告與第 2 節的對照）。
- 純淨 Code Review：Fable／high（`.claude/agents/pure-code-reviewer.md`，只給 git 範圍）。
- 報告放主 checkout 的 `build/evidence/v8-arch-gyo2-ui-text-overrun/`。

## 7. 完成條件

PR 到 `gyo2`（標題 `feat(ui): …（v8-arch-gyo2-ui-text-overrun）`）、L1 三平台綠、dev_log 同一變更、`ui.zh-Hant.md` 第 4.1、4.4 節補上 `text_overflow` 與版本 3、審查的 blocker 處理完、回報主會話。合併只在使用者說「合併」時由主會話做。

## 8. 要使用者定的

1. **範圍**：只做 `clip`＋`ellipsis`（卡片建議）？或也做中間省略號（約多 1.5 小時；Unreal、Unity UI Toolkit 有，Godot、Bevy 沒有）、縮小字級（另一個機制，約多 3 小時）？
2. **效能 overlay 這一批順便改成 `ellipsis`**（卡片建議）？或留給之後。

卡片自己判的（不是使用者的話，可以推翻）：版本升到 3；欄位名 `text_overflow`（CSS、Unity UITK、Unreal 都叫 overflow；Godot 叫 overrun）；預設 `clip`；省略號 `…` 與退路；不取 Godot 的 6 字下限；在 ui 層做、不改 text Module。

## 9. 實作時和本宣告的差異（修訂 1）

1. **兩條既有測試的輸入跟著版本改**（判定本身不變，不是放寬）：`UiContractTests.cpp`「an unsupported schema or version is rejected」原本拿 `"version": 3` 當不支援的例子，改成 `4`，並加「3 讀得進」；`UiValidationRuleTests.cpp`「version above 2」改名「version above the newest」、值改 `kUiSchemaVersion + 1`。兩條守的都是「比最新版高就拒」，最新版從 2 變 3 是這一批核准的事。第 5 節第 4 項寫「期望值一條都不改」：期望（`UnsupportedVersion`、指到 `/version`）沒改，改的是輸入。
2. **既有突變 `ui-text-not-scaled` 的 `find` 改寫**：`AppendText` 先算 `sizePx` 再交給截斷與 `PlaceText`，原本的 `find` 對不到了。改寫成同一個改動（字級不乘 fit 倍率）在新位置；守的性質、`expect` 不變（突變 README「尋ねずに行い、事後に報告するもの」）。
3. **slider 的數值不截，標籤讓出數值的寬**（修訂 2，審查 N3／純淨審查 #2）：修訂 1 讓數值也照 `text_overflow`，標籤和數值卻共用同一個框量寬——標籤截到框寬仍會壓在靠右的數值下面。改成：數值整段顯示（它是 slider 的狀態，截掉就看不出值），標籤的可用寬＝框寬－數值寬（第 3.1 節「`horizontal_slider` 的標籤」照原文）。測試 `[ui-overflow-slider-value]`／`[ui-overflow-slider-label]`，突變 `ui-overflow-slider-label-whole-width`。
4. **`text_field` 程式組出的文件設了 `text_overflow`**：鍵清單已經不收，但程式組出的 `UiDocument` 可以設，writer 會寫出 reader 拒絕的鍵；驗證加一條「`text_field does not take text_overflow`」（`ValidationFailed`，指到該欄位），讓「驗證過的文件寫出去讀得回來」成立。
5. **含 `…` 的測試字型另外產一個**（修訂 2）：本機原本沒有 fontTools。使用者 2026-12-07 選 A（主會話轉達原話「照建議」；下載在本卡會話由使用者直接同意），下載 fontTools 4.68.0（PyPI 官方 wheel，SHA-256 對過）只裝在卡片暫存區。`generate_test_fonts.py` 加 `GyoTextTestEllipsis.ttf`（ASCII 512、U+2026 1024 寬，無 feature）；既有三個字型重產後逐位元組不變。測試 `[ui-overflow-u2026]`，突變 `ui-overflow-full-stops-first`。
6. **「寫了就算」：`text_overflow` 存成 `std::optional`**（修訂 2，設計審查 B1／純淨審查 #5、#6）：第 3.3 節原寫 C++ 欄位是預設 `Clip` 的列舉、writer「不是 `clip` 時才寫」。這樣 v1／v2 文件寫了 `"text_overflow": "clip"` 會讀進來（版本擋的是值、不是鍵），而且寫回時這個鍵消失。改成 `std::optional<UiTextOverflow> overflow`（和同一個 struct 的 `color` 一樣：沒寫＝空），版本擋「寫了這個鍵」，writer 照讀到的寫回；畫的時候空＝`clip`。第 3.3 節的其餘（版本 3、不寫＝`clip`、golden 不動、不認得的值被拒）不變。新增突變 `ui-overflow-clip-accepted-old`、`ui-overflow-written-dropped`；`ui-overflow-clip-written` 改成 `ui-overflow-unwritten-written`（沒寫的不被寫成 `clip`）。
7. **效能 overlay 改在 gyo.ui 文件上**：第 4 節寫的是 `OverlayDocument.cpp`；跟上 gyo2 時 #449 已把外觀搬進 `world_performance_overlay/data/performance_overlay.ui.json`，改成在那份文件的行範本（`line_label`、`line_value`）加 `ellipsis`、升 version 3。兩個元素共用一行的框，都長時仍會重疊（記在 performance-overlay 頁）。
