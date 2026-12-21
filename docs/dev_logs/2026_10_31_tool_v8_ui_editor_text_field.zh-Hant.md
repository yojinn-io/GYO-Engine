<!-- batch: 2026_10_31_tool_v8_ui_editor_text_field -->
# 工具 v8：v8-tool-ui-editor-text-field（ui_editor 編輯與預覽 text_field）

日期：2026-10-31。分支 `claude/v8-tool-ui-editor-text-field`（切自 master `80d14f22`）。檔位 high，引擎 Opus 5.5。估 8～12 h，實際約 6 分鐘（00:16～00:22，牆上時間）。

**狀態：** 完成（Mac 上的測試與突變）。GUI 上沒有手動操作過。

相關文件：[text_field 的 dev_log](2026_10_30_tool_v8_ui_text_field.zh-Hant.md)、[元素表的 dev_log](2026_10_30_tool_v8_ui_editor_element_schema.zh-Hant.md)、`tools/ui_editor/README.md`。

## 做了什麼

- **元素表（`ElementSchema`）**：
  - `ElementKind` 加 `styledText`（沒有文字來源、但有文字樣式）、`integers`（`ElementIntegerField`：標籤、鍵、上下限）、`strings`（`ElementStringField`）。
  - `text_field` 的整數欄位是 `max_length`（1～1024），文字欄位是 `placeholder`。
- **Inspector**：
  - 「Text style」改成有文字來源**或** `styledText` 時都顯示。`Literal` 只在有文字來源時顯示，所以 `text_field` 也能改字級與字型。
  - 新的「Fields」區塊依表畫出整數與文字欄位。
  - `placeholder_color` 沿用表上的顏色欄位。
- **預覽（`PreviewAdapter`）**：在 Preview interaction 模式，`text_field` 可以用鍵盤編輯：
  - 編輯中，ImGui 收到的字元變成 `Insert`；Backspace、Delete、←→、Home、End 變成對應的編輯動作；Ctrl+A（macOS 是 Cmd）是全選，Ctrl+V 是貼上剪貼簿。
  - 編輯中，←→ 不再調整滑桿，Space 不再觸發 activate。
  - 送出時，動作紀錄顯示文字（`payload:"…"`），預覽的 binding 也更新成送出的文字。
  - 要求文字輸入：寫入 ImGui 的 `PlatformImeData`（`WantTextInput`、`WantVisible`、輸入框位置）。ImGui 的 SDL3 後端看到後會打開 SDL 的文字輸入，並把輸入法的視窗放在輸入框下方。
  - 編輯器沒有打開 `imeComposition`，所以組字由作業系統畫；確定後的字才進輸入框。
  - 編輯中，`io.WantTextInput` 在下一幀變成 true，編輯器的快捷鍵（Ctrl+C／V／D、方向鍵微調）會照既有的判斷停用。

## 用到 ImGui 的內部 API

- ImGui 1.92 沒有公開的「不經過 ImGui 文字元件就要求文字輸入」的呼叫，所以 `PreviewAdapter.cpp` include 了 `imgui_internal.h`，寫入 `GetCurrentContext()->PlatformImeData`。只用在這一處，註解寫明原因。
- 風險：升級 ImGui 時，這個內部結構可能改名或改語意。
- 對照 ui_editor 的 Replacement Criteria（「需要的互動（在畫布上打字、輸入法組字）超出 ImGui 能做的」）：這次能做到，只是要用內部 API；組字顯示交給作業系統，沒有在畫布上畫。目前不算觸發條件，但已記在這裡。如果將來升級 ImGui 後做不到，或者需要在畫布上畫組字，就該停下來，請使用者決定要修補還是重建。

## 驗證

- `TestElementKindsMatchUi` 加三項檢查：每種元素的預設值帶著表列的整數與文字欄位、整數在範圍內、`styledText` 和「有 `text_color` 而沒有 `text`」一致。
- 新的 `TestElementFieldsAtTheirBounds`：整數欄位在上下限、文字欄位為空時，文件仍通過 GYO::Ui 的 codec。
- 新的 `TestPreviewTextFieldTyping`（`gyo_ui_editor.preview`）：用真的 ImGui 幀（無視窗的 SDL 軟體 renderer）依序做：
  - Enter 開始編輯，打 `ab`、Backspace、`c`，Enter 送出：動作的 string payload 是 `ac`。
  - 再編輯一次（加 `d`）送出 `acd`，證明預覽的 binding 已經更新。
- `ctest -R "gyo_ui_editor|^ui\.|gyo_ui_tests|^input|platform_sdl|os\."` 21/21 通過，沒有警告。
- 突變 7 個，全部被抓到：
  - 元素表 3 個：不設 `styledText`、`max_length` 下限改成 0、文字欄位的鍵打錯。
  - 預覽 4 個：不送打的字、不交出 `text`、不更新預覽的 binding、沒有 Backspace。

## 使用者試用時發現的缺陷（修正）

- 現象（2026-10-31，使用者）：在 `pvp_lobby.json` 按「+ Canvas」，出現 `MissingReference: unknown backdrop color 'transparent'`。
- 原因：新 canvas 的背景色寫死成 `transparent`，新元素的預設值也用到 `white`、`button_focused`、`button_pressed`、`track`。這些都是編輯器預設文件的顏色名，大廳沒有宣告。所以在大廳裡新增 canvas，或新增大部分種類的元素，都會出錯。這是本批之前就有的缺陷。
- Red：`TestDefaultsDeclareTheirColors` 用「只宣告 `panel`、`text` 兩種顏色」的文件，新增每種元素與一個 canvas，結果 7 項失敗（`container`、`panel` 沒失敗，因為它們用到的顏色剛好存在）。
- 修正：
  - 新元素與新 canvas 用到的顏色名，如果文件沒有宣告，就從編輯器預設文件的調色盤補上；已經宣告的顏色不動。做法和「新增元素時自動宣告 action、binding」一樣。
  - 「+ Canvas」改用 core 的 `MakeDefaultCanvas`。
- Green 之後跑突變 4 個，全部被抓到：
  - 元素不補顏色
  - canvas 不補背景色
  - 覆寫已宣告的顏色
  - 不看清單的 template
- 行為的變化：在大廳新增元素後，Named colors 會多出補上的顏色（例如 `white`）。

## 使用者要求：設計解析度（2026-10-31）

- 背景：使用者改了 panel 的大小後，看到「底色不夠」。實際上是元素超出了設計畫面，被裁掉；而新文件的背景是透明的，看不出畫面的邊界在哪。
- 使用者：「這個解析度請放在 Editor裡，可以編輯，但是默認是鎖定狀態（可以取消鎖定，就可以修改）在顯示區域內，做一個框表示，設定的解析度」。之前也確認過，解析度屬於各遊戲的文件（`design_canvas.size`），不由編輯器決定。
- 做了：
  - Inspector → Document 加「Design size」（寬、高，整數，限制在 1～16384），預設鎖定。取消勾選「Locked」才能改；鎖定狀態只存在編輯器裡，不寫進文件。改動會進 undo。
  - 畫布上照文件的 `design_canvas.size` 畫出設計畫面的框，左上角標出尺寸（例如 `1280 x 720`）；編輯與預覽模式都會畫。
- 驗證：建置沒有錯誤也沒有警告，相關測試全部通過。框與鎖定的操作只能在 GUI 上確認，沒有自動測試。
- 使用者試用時指出：元素超出設計畫面時，黃色的選取框也被裁掉了。原因是選取框與把手被裁在預覽的 viewport 內；縮放後，viewport 的邊剛好和設計畫面的邊重疊。改成只裁在 Canvas 視窗內：元素的內容仍照遊戲的規則裁掉，但選取框完整顯示。

## 未做

- GUI 上手動操作：Inspector 的欄位、預覽裡打字與輸入法視窗的位置。
- 預覽沒有畫組字（由作業系統畫）。
- 輸入框的寬度不會依 `max_length` 自動調整，作者要自己調大小（契約寫明不捲動）。
