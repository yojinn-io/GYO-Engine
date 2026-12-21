<!-- batch: 2026_12_05_gyo2_ui_optional_entries -->
# 2026-12-05 ui：`focus_order` 不必列全、`preview` 選用（`v8-arch-gyo2-ui-optional-entries`，B3）

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-fix-engine`（PR B #436，開向 `gyo2`）。作者 Opus 5.5／high。宣告：`docs/architecture/target/v2/required-assets-fix-declaration.zh-Hant.md`（在 PR A #433 的分支上；第 4.3 節 M2、M3；第 6 節 B3 兩列）。

## 前提

1. 動工前核准：使用者在主會話說「#433 核准」（HANDOFF `v8-arch-gyo2-approve-433`）。B3 在核准範圍內。
2. 上段：`gyo.ui` 資料契約（Editor↔Runtime）的接受範圍，以及 `UiBindingDeclaration` 這個公開型別。
3. 順序：B3 在 B2 之後。`ComposePreview` 遇到沒有 preview 的 binding 時，靠 B2 的「只略過那個元素」。
4. preview 該不該留在 Engine：已轉工具移植卡（`local_b805c545`，宣告第 10 節）。本批照宣告把它改成選用，不搬。

## 做了什麼

### M2：`focus_order` 不必列全

- `UiValidation.cpp`：拿掉「數量相等」與「每個可互動元素都要在」兩個檢查，改成直接檢查「列的每個 id 都是可互動元素」。原本這一條由「數量相等＋每個都在」合起來保證；只拿掉前兩條會讓不存在的 id 也能通過，所以改成直接檢查。
- 保留：不准重複、`default_focus` 必須在 `focus_order` 裡、`focus_order` 這個鍵本身必填（可以是空陣列）。
- 錯誤碼與指標照舊（`ValidationFailed`、`/canvases/N/focus_order`）。
- 沒列的元素：滑鼠照常能按，鍵盤導覽跳過它。`UiRuntime` 的 Tab 只走 `focus_order`，不需要改。
- 系譜：Bevy 的 `TabIndex` 選用（`bevy_input_focus/src/tab_navigation.rs:55-66`）。Godot 自動算順序（`scene/gui/control.cpp:3183`）不採，那是替作者決定順序。

### M3：`preview` 選用

- `UiDocument.hpp`：`UiBindingDeclaration::preview` 從 `UiBindingValue`（預設空字串）改成 `std::optional<UiBindingValue>`。
- `UiDocumentCodec.cpp`：`preview` 從 `Required` 改成 `Find`，有才解析。
- `UiValidation.cpp`：型別、enum 值域、清單欄位的檢查都只在有 preview 時做；enum 的 `values` 不可為空、清單的 `item_fields` 不可為空，與 preview 無關，照舊檢查。
- `UiSerialization.cpp`：有才寫 `"preview"`。
- `UiRuntime.cpp`：`PreviewBindings` 只放有 preview 的 binding；用到其他 binding 的元素照 B2 略過、列進 `skipped`。
- 版本不升：只放寬讀的一方。今天合法的 v1／v2 文件，每個 binding 都有 preview，讀出與寫回都不變。三個 golden 照過，本批實際跑了測試確認（宣告第 10 節「M4 golden 不動是讀碼推論」的那一半，M2、M3 的部分由此確認）。

## 測試

- ui 44／44、contract 28／28（新增 1 案；golden_v1、golden_v2、document_v1 照過）。
- 全量建置：沒有 error、沒有 warning。object_fps_pvp client 130（排除 `network*`，2 skipped）、object_connect runtime 23 全過。
- 新增「a binding without a preview reads, writes without one, and is left out of the preview」（contract）：
  - 讀得進，`preview` 是空的（[ui-preview-optional]）。
  - 寫回：沒有 preview 的不寫，有的照寫（[ui-preview-written-when-there]）。
  - 有寫的型別不符照舊拒絕。
  - `ComposePreview`、`EvaluatePreviewLayout` 都把 `gamma_slider` 列進 `skipped`，原因是 `MissingBinding`（[ui-preview-absent-skipped]）。
- 測試支援：`UiBindingDeclaration::preview` 變成 optional，取清單的 `std::get<UiList>(...preview)` 改成解開後再取（`UiValidationRuleTests`、`UiContractTests` 各處）。語意不變。

## 改判定（宣告第 6 節 B3）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| `UiValidationRuleTests`「focus order misses an interactive element」（拒絕） | 焦點只在可互動元素之間移動 | 刪掉這列：少列不再拒絕 | 「names a non-interactive element」「duplicate」兩列照留 | 改後的表；`ui-focus-order-names-anything` |
| `UiContractTests`「incomplete focus order」（拒絕） | 同上 | 改成：少列讀得進（[ui-focus-order-partial]） | 新增兩列：列了不可互動的 `outcome`、不存在的 `nowhere` → 拒絕並指向 `focus_order`（[ui-focus-order-names-interactive]） | 改後的案例；突變 |
| `UiContractTests` text_field 文件的 focus_order 少列（拒絕） | 同上 | 改成讀得進 | — | 改後的列 |
| `TextFieldTests` 的 focus_order 少列（拒絕） | 同上 | 改成讀得進（「沒列的欄位只能用滑鼠按」） | — | 改後的列 |
| 新增：binding 沒有 `preview` | preview 只給預覽 | 缺 preview 不再拒絕 | 有寫的型別不符照舊拒絕（`UiValidationRuleTests` 的 preview 各列照過）；寫回不丟有的 preview；預覽略過用到它的元素 | 新案例；三個 golden；突變 |

## 突變

- 新增 4 個：
  - `ui-focus-order-names-anything`：拿掉「列的 id 必須是可互動元素」。
  - `ui-preview-required`：`preview` 改回 `Required`。
  - `ui-preview-absent-filled`：預覽替沒有 preview 的 binding 補一個值。
  - `ui-preview-written-dropped`：writer 丟掉存在的 preview（enum 的）。
- 加跑 `ui-skip-untold`、`ui-skip-ends-walk`（`PreviewBindings` 的程式在旁邊改過）。
- 結果：6／6 killed。
- 舊的 focus_order 檢查本來沒有突變守（清單裡沒有它的 `find`），所以沒有要刪的突變。

## 通知

- #428 tools-port（`local_b805c545`）：`preview` 可能沒有。本批推送後通知（宣告第 8 節「B3 之後」）。

## 未跑／未確認

- L1 三平台：推送後看。
- 順帶看到、不在本批：render 的兩份突變清單（`render_mutations.json` 5 個、`tests/common/render/shader_asset_mutations.json` 2 個）在這個分支上 `find` 對不上原始檔。不是本卡改的檔，只記錄。
