<!-- batch: 2026_12_05_gyo2_ui_reader_defaults -->
# 2026-12-05 ui：`gyo.ui` 的 reader 用預設值（`v8-arch-gyo2-ui-reader-defaults`，B5）

Owner：「任務卡」寫死必填的修正（GYO2 重建主會話 `local_cb825af5` 開）。分支 `claude/gyo2-required-fix-engine`（PR B #436，開向 `gyo2`）。作者 Opus 5.5／high。宣告：`docs/architecture/target/v2/required-assets-fix-declaration.zh-Hant.md`（在 PR A #433 的分支上；第 4.4 節 B5、第 6 節 B5 一列、第 9.3 節 M4）。

## 前提

1. 動工前核准：使用者在主會話說「#433 核准，#420 D3 核准」，核准修訂 2（HANDOFF `v8-arch-gyo2-approve-433-rev2-420-d3`）。B5 是修訂 1 加的批，修訂 2 定了 `placeholder_color` 的預設。
2. M4 選 B（使用者 side chat「B，下一個」，HANDOFF `v8-arch-gyo2-required-fix-m4-reader-defaults`）：只放寬 reader，writer 照舊全寫有的值，不出 v3。
3. 上段：`gyo.ui` 資料契約的接受範圍，以及 `UiDocument` 的公開型別（`UiRectTransform` 的預設、兩個 `std::optional`）。
4. 順序：B5 在 B3 之後（同改 `UiDocumentCodec.cpp`）。

## 做了什麼

### 資料模型（`UiDocument.hpp`）

- `UiRectTransform` 的成員預設改成「填滿父元素」：`anchorMax` (1, 1)、`pivot` (0.5, 0.5)，其餘 0。原本全為 0。reader 不寫的欄位就留這個預設，預設值只有一處。
- `UiElement::color`（panel 的顏色、image 的 tint）與 `UiTextStyle::color` 改成 `std::optional<UiColorSource>`。沒有：填色不畫、文字白。
- 用名字指的顏色（`background` 三個、slider 三個、`placeholderColor`）維持字串，空字串＝沒寫。`placeholderColor` 原本就這樣表示，宣告也這樣寫；其餘照它。

### reader（`UiDocumentCodec.cpp`）

- `rect` 與它的五個欄位改成 `Find`；寫了一部分時，其餘用預設。
- panel `color`、image `tint`、`text_color`、`background`、`background.normal`、slider 三色、`placeholder_color` 改成 `Find`。
- 照舊必填：根層級 `fonts`、`default_font`、`colors`，canvas `backdrop_color`。
- `placeholder_color` 沒有 `placeholder` 時照舊拒絕（「placeholder_color needs a placeholder」那一列照過）。

### 驗證（`UiValidation.cpp`）

- `ValidateColorSource` 收 `std::optional`，沒有就合法。
- `ValidateNamedColor`：空字串合法（＝沒寫）；寫了但 `colors` 裡沒有，照舊拒絕。
- `placeholderColor`：一律走 `ValidateNamedColor`，空字串＝用預設。

### writer（`UiSerialization.cpp`）

- 有的照舊全寫；`rect` 一律寫完整五個欄位（記憶體裡永遠有值）。
- 沒寫的不寫回：`WriteColorIfWritten`（`color`、`tint`、`text_color`）、`WriteNameIfWritten`（`background` 三個、slider 三色、`placeholder_color`）。`background` 三個都空時不寫這個鍵。寫出空字串會變成一個不存在的顏色名，下次讀就拒絕。

### 執行期（`UiRuntime.cpp`）

- `ElementReads::color` 改成 `std::optional<UiColor>`；panel、image 沒有就不畫。
- `ElementReads::textColor` 沒寫時是 `UiColor` 的預設（白）。
- `AppendFill`：名字是空字串就不畫。按鈕、slider、text_field 的底色與 slider 的軌道、填滿、把手都經它。
- placeholder：`placeholderColor` 空字串時，用這個欄位的文字顏色、alpha × `kPlaceholderAlpha`（0.6）。

## 本批自己判的

- **`background` 整個物件可以不寫**：宣告只列了 `background.normal`。只放寬 `normal` 而物件本身必填，作者就得寫 `"background": {}`。物件不寫＝三個都沒寫＝不畫底色，和 Bevy「沒有 `BackgroundColor` 元件＝不畫」一致。可以推翻。
- **writer 對 `focused`／`pressed` 的限制**：reader 在 `focused` 沒寫時用 `normal`、`pressed` 沒寫時用 `focused`（原本的規則，不改）。所以程式組出的文件若 `normal` 有值、`focused` 是空字串（「焦點時不畫」），寫回再讀會變成 `focused` = `normal`。手寫文件與 ui_editor 寫的文件不會出現這種組合（reader 不會產生它），只記錄。

## 測試

- ui 45／45（新增 1 案）、contract 28／28（golden_v1、golden_v2、document_v1 逐 byte 照過：B5 不動 golden 由此實測確認，宣告第 11 節那一項）。
- 全量建置：沒有 error、沒有 warning。object_fps_pvp client 130（排除 `network*`，2 skipped）、object_connect runtime 23 全過（產品的 ui 文件都寫滿欄位，結果不變）。
- 新增「a document that leaves presentation members out reads with their defaults」（`RuntimeTests`）：
  - 一份只寫必要欄位的文件讀得進（[ui-reader-defaults]）。
  - 沒寫 `rect` 的是填滿父元素；只寫 `size_delta` 的，其餘用預設（[ui-rect-default-fills]）。
  - 組成：panel、image、按鈕、slider 都沒有填色，只有 backdrop 與 text_field 的底色兩個 quad，沒有 image（[ui-fill-unwritten-not-drawn]）。
  - 文字沒寫顏色是白（標題與 slider 的值共 3 個字）；placeholder 是欄位的灰、alpha × 0.6（2 個字）（[ui-text-color-default-white]、[ui-placeholder-color-default]）。
  - 寫回：沒寫的不寫（沒有 `white`、`tint`、`track_color`、`placeholder_color`、空的 `normal`）；再讀一次狀態相同、再寫一次逐字相同（[ui-unwritten-not-written]）。
  - 寫了的照舊檢查：panel 的 `color` 指向不存在的顏色 → `MissingReference`，指標 `/canvases/0/children/0/color`。

## 改判定（宣告第 6 節 B5）

| 判定 | 守的性質 | 放寬 | 收緊 | 證據 |
|---|---|---|---|---|
| `UiValidationRuleTests`「text_field placeholder colour missing」（驗證規則，拒絕） | 寫了的要寫對 | 刪掉這列：空字串＝用預設 | 「placeholder colour unknown」照留（寫了不存在的名字照舊拒絕） | 改後的表；`ui-placeholder-default-opaque` |
| 讀取規則「element without rect」（拒絕） | 同上 | 刪掉：讀得進、填滿父元素 | 「rect key unknown」「rect not finite」「anchor outside [0,1]」等照留 | 新案例；`ui-rect-required`、`ui-rect-default-zero` |
| 讀取規則「button without background」「background without normal」（拒絕） | 同上 | 刪掉：讀得進、不畫那一層 | 「button normal colour unknown」「text_field focused colour unknown」照留 | 新案例；`ui-fill-unwritten-drawn` |
| 讀取規則「placeholder without colour」（拒絕） | 同上 | 刪掉：讀得進、用預設 | 「text colour without colour or select」照留（寫了空物件照舊拒絕） | 新案例 |
| 新增：presentation 欄位都不寫 | 缺的只影響畫面 | — | 寫回不寫出不存在的顏色名；寫了的照舊檢查 | 新案例；`ui-unwritten-written` |

## 突變

- 新增 6 個：`ui-rect-required`、`ui-rect-default-zero`、`ui-fill-unwritten-drawn`、`ui-text-color-default-black`、`ui-placeholder-default-opaque`、`ui-unwritten-written`。
- 改了 `UiDocument.hpp`、codec、驗證、writer、`UiRuntime.cpp`，所以整份 ui 清單重跑：53／53 killed。

## 未跑／未確認

- L1 三平台：推送後看。
- 最終文字（ui 頁的預設值表）在合併前給使用者看（宣告第 4.4 節）。
