<!-- batch: 2026_12_06_gyo2_ui_text_overrun -->
# 2026-12-06 gyo.ui 文字超出元素寬時的處理（`v8-arch-gyo2-ui-text-overrun`）

Owner：GYO2 主會話開的任務卡。分支 `claude/gyo2-ui-text-overrun-86a83d`（從 `gyo2`），PR 見完成條件。作者 Opus 5.5／high。宣告：[ui-text-overflow-declaration](../architecture/target/v2/ui-text-overflow-declaration.zh-Hant.md)。

## 前提

- 由來：#449 的效能 HUD 在 Windows 實機上，GPU 名稱太長時被硬裁掉（使用者原話「只有一個問題就是如果GPU 名字太長，那個（顯示模式）會被截掉。」）。#449 做了選項 A（驅動另起一行），選項 C（gyo.ui 加過長文字的處理）開這張卡（HANDOFF `v8-arch-gyo2-hud-gpu-line-split`）。
- 使用者 2026-12-06 動工前核准宣告（977da8ffb，主會話轉達，原話「核准」）：範圍只做 `clip`＋`ellipsis`（中間省略、縮字不做）；效能 overlay 這一批就改用省略號。
- 屬上段（動到 `gyo.ui` 文件格式＝資料契約）。

## 做了什麼

- **文件格式**：`gyo.ui` version 3；`text`、`button`、`horizontal_slider` 的文字樣式加 `text_overflow`（`clip`／`ellipsis`，不寫時畫成 `clip`）。v1／v2 寫了這個鍵 → `UnsupportedVersion`；不認得的值 → `ValidationFailed`；`text_field` 不收。C++ 是 `UiTextStyle::overflow`（`std::optional<UiTextOverflow>`），writer 照讀到的寫回。
- **截斷**（`engine/modules/ui/src/UiTextEllipsis.{hpp,cpp}`）：每行各自看；比元素自己的框寬時，以字素為單位從行尾往前退（量法用 `Text::CaretAt`），直到「前段＋省略號」放得進；省略號 `…` → `...` → 不加（`.notdef` 判定）；前段＋省略號重新排一次再量，仍寬就再退一個字素。用元素自己的對齊排（和畫的時候是同一個排字快取的鍵）。
- **runtime**（`UiRuntime.cpp`）：`FitWidth` 依 `text_overflow` 給要截的寬；`text`、`button` 用元素框寬；`horizontal_slider` 只截標籤，數值整段顯示，標籤的可用寬＝框寬－數值寬。`SnapToGrapheme` 移到 `UiTextEllipsis.hpp`，文字框和截斷共用。
- **效能 overlay**：預設文件 `engine/modules/world_performance_overlay/data/performance_overlay.ui.json` 升 version 3，行的範本 `line_label`、`line_value` 加 `"text_overflow": "ellipsis"`。（本分支起自 #449 合併前的 gyo2，原本改的是舊的 `OverlayDocument.cpp`；跟上 gyo2 時 #449 已把外觀搬進這份 gyo.ui 文件，改動在新文件上重做，見「跟上 gyo2」。）

## 卡片判（偏離宣告的地方）

逐條在宣告第 9 節，摘要：

1. 兩條既有測試的輸入跟著最新版本改（期望值不變）。
2. 既有突變 `ui-text-not-scaled` 的 `find` 改寫（同一個改動、新位置）。
3. slider：數值不截、標籤讓出數值的寬（修訂 1 原本讓數值也截，審查後改）。
4. `text_field` 程式組出的文件設了 `text_overflow` → 驗證拒絕。
5. 含 `…` 的測試字型另外產一個 `GyoTextTestEllipsis.ttf`（見「`…` 的測試字型」）。
6. `std::optional`：寫了就算（v1／v2 寫了 `clip` 也拒），writer 照讀到的寫回（宣告 3.3 原寫「不是 `clip` 時才寫」）。

## 跟上 gyo2

- `git merge origin/gyo2`（`cd539042f`，不 rebase）。#449（效能 HUD 改版）在這期間合進 gyo2，三個檔衝突：
  - `OverlayDocument.cpp`：取 gyo2 的（外觀已搬到 `data/performance_overlay.ui.json`），省略號改在那份文件上加。
  - `performance-overlay.zh-Hant.md`：取 gyo2 的條文，再補「行的兩個文字元素用 `ellipsis`」與下面的限制。
  - `performance_overlay_mutations.json`：兩邊都留；`po-line-clipped` 的 `file`／`find` 改指新文件的 `line_label`。
- overlay 的新案跟著行的新型別改：行是 `{label, value}`，GPU 名稱放 `label`、`value` 空（同 `object_fps_pvp` 的 `OverlayLines.cpp`），元素是 `line_label`。
- **限制**（記在 performance-overlay 頁）：`line_label`、`line_value` 是同一行的兩個元素，各自量整行的框寬；兩者都長時仍會重疊。slider 那樣「標籤讓出數值的寬」在一個元素內做得到，跨兩個元素要版面的概念（兄弟元素互讓寬度），不在這一批。

## 審查

證據在主 checkout 的 `build/evidence/v8-arch-gyo2-ui-text-overrun/`（`design-review.zh-Hant.md`、`pure-code-review.zh-Hant.md`）。

| 來源 | 指出 | 處置 |
|---|---|---|
| 設計審查（Opus／high）B1 | v2 文件寫 `"text_overflow": "clip"` 會被收下 | 改：`std::optional`，版本擋鍵（宣告第 9 節第 6 項）；測試加 v2＋`clip`，突變 `ui-overflow-clip-accepted-old` |
| 設計審查 N1／純淨審查 #4 | 整份 `TextLayout` 被複製 | 改：用參照（`UiText` 的排字在 `EndFrame` 前都有效） |
| 純淨審查 #4 | 量的時候用 Left、畫的時候用元素的對齊，同一段字排兩次 | 改：截斷用元素自己的對齊排 |
| 設計審查 N2 | 字素邊界的量法自己算 `penX`；`PreviousBoundary` 和 `SnapToGrapheme` 重複 | 改：用 `Text::CaretAt`，`SnapToGrapheme` 共用 |
| 設計審查 N3／純淨審查 #2 | slider 標籤和數值共用框，截過的標籤仍壓在數值下 | 改：數值不截、標籤可用寬＝框寬－數值寬（宣告第 9 節第 3 項） |
| 設計審查 N4 | ui 文件 4.1 的段落放錯位置 | 改 |
| 設計審查 N5 | `…` 那條路徑沒有測試 | 改：新測試字型＋`[ui-overflow-u2026]`＋突變 `ui-overflow-full-stops-first`（見下） |
| 純淨審查 #1 | 截斷放在 ui，不在 text Module | 不改：搬進 text 要改 text Module 的公開介面，是宣告的停止條件；宣告第 3.4 節寫了何時搬 |
| 純淨審查 #3 | 省略號的字元與退路寫死 | 不改：自訂省略號字元在核准範圍外（宣告第 3.2 節）；只截不加照 Godot |
| 純淨審查 #4 | 沒有 memoization | 不改：沒量到需要 |
| 純淨審查 #5、#6 | 版本擋值不擋鍵；writer 不對稱 | 改：同 B1 |
| 純淨審查 #7 | 測試用代理（「最後三個字形相同」、依繪製順序取字形） | 改：和同字型排出的 `.` 比；overlay 的字形先依 x 排；`GlyphsOf` 改名 `GlyphsClippedTo` |
| 純淨審查 #8 | 命名 | 改：檔名 `UiTextEllipsis`、`ChosenEllipsis` |

## 測試與突變

- 新案：`ui_layout` 6 案（截斷、對齊與每行、有 `…` 的字型、無 `…` 也無 `.` 的字型、字距重排、slider），`ui_contract` 1 案（版本 3 的讀、驗證、寫回，含 v2＋`clip`），驗證規則 3 條、讀取規則 1 條，`performance_overlay` 1 案。
- 突變：`ui_mutations.json` 的 `ui-overflow-*` 16 條＋改寫 `ui-text-not-scaled`；`performance_overlay_mutations.json` 的 `po-line-clipped` 1 條。數量的理由：宣告第 3 節每一條行為一條（截斷 7、寬與對齊 2、文件格式 6、slider 1），沒有逐欄的細項。

## 驗證

- 修正前先重現：overlay 的新案在改 `OverlayDocument.cpp` 前失敗（行右緣 1799 > 框右緣 1581，沒有省略號），改完通過。
- 本機（macOS arm64，preset core）：ctest `ui.*`、`performance_overlay.*`、`text.*` 10/10 過；`gyo_ui_tests` 53 案、`gyo_ui_contract_tests` 29 案、`gyo_performance_overlay_tests` 10 案全過。
- 突變（審查修正後重跑本批全部）：`ui-overflow-*` 15＋`ui-text-not-scaled` 16/16 killed，`po-line-clipped` 1/1 killed。紀錄在主 checkout 的 `build/evidence/v8-arch-gyo2-ui-text-overrun/mutations-after-review.log`。審查前的一輪中，`ui-overflow-version-unchecked` 曾是 wrong_failure（`REQUIRE_FALSE` 在帶標籤的檢查之前就中止），改成 `REQUIRE_FALSE_MESSAGE` 帶標籤後 killed。
- 跟上 gyo2 後：ctest `ui.*`、`performance_overlay.*`、`text.*` 10/10 過；`po-line-clipped` 重跑 1/1 killed（`mutations-after-merge.log`）。ui 與 text 的程式在 gyo2 這段沒有變動，`ui-overflow-*` 不重跑。
- L1（PR #454，head `99f2393a1`，Cross-platform CI run 47669556026）：linux-x64、windows-x64、macos-arm64 三平台 success，CI gate success。

## `…` 的測試字型

- 使用者 2026-12-07 選 A（主會話轉達，原話「照建議」）；下載在本卡會話由使用者直接同意（「可以下載」）。
- 下載 `fonttools-4.68.0-py3-none-any.whl`（PyPI 官方，SHA-256 `d76f8fdc…3104` 和 PyPI 公布的相同），只裝在卡片暫存區的 venv，不進 repo。
- 先用原本的腳本重產：`GyoTextTestLatin.ttf`、`GyoTextTestKana.otf`、`GyoTextTestPair.ttc` 和 repo 的逐位元組相同。
- `generate_test_fonts.py` 加 `build_ellipsis`：`GyoTextTestEllipsis.ttf`（ASCII 每字 512、U+2026 1024 寬、沒有 feature）；連產兩次相同；既有三個字型仍逐位元組不變。`README.md` 的表加 SHA-256 `6c386844…5140`。
- 測試「ui_layout: text_overflow ellipsis is U+2026 when the font has it…」：80 像素的框放 11 個字＋`…`（66＋12），最後一個字形是 `…`（`[ui-overflow-u2026]`）。突變 `ui-overflow-full-stops-first`（候選順序對調）、和同一段的 `fallback-dropped`、`notdef-accepted` 重跑 3/3 killed（`mutations-u2026.log`）；ctest `ui.*`、`performance_overlay.*`、`text.*` 10/10 過。
