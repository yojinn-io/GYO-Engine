# 2026-12-10 gyo.ui 的文字換行，元素的顯示、位置由 binding 決定，框依內容決定大小（`v8-arch-gyo2-ui-wrap-binding`）

Owner：「任務卡」GYO2 主會話開的卡（#471 第 6 節的「卡 2」）。分支 `claude/gyo2-ui-wrap-binding-a584e2`（開向 `gyo2`，PR #472）。實作 Opus 5.5／high。宣告：[ui-wrap-binding-declaration](../architecture/target/v2/ui-wrap-binding-declaration.zh-Hant.md)（修訂 5）。

## 前提

- 上層決定：HANDOFF `v8-research-ingame-info-q1-q5` 的 Q5 A（`gyo.ui` 只補文字換行、顯示與位置由 binding 決定兩個機制；tooltip 由 I4-ui 用它們組）。
- 使用者 2026-12-10 動工前核准宣告修訂 5（主會話轉達，原話「核准」，HANDOFF `v8-arch-gyo2-1210-approve-472-start`）：Q1 A（換行＋省略號：最後一條放得下的行以「…」結尾）、Q2（指標事件交 picking 研究卡）、範圍擴大（`fit_content`＋上下限）。文件格式 v4。估 22 h、超過 33 h 停。
- 屬上段（`gyo.ui` 文件格式＝資料契約、`GYO::Ui` 的公開型別）。本卡是 #474 I4-ui 與 #473 卡 1 的前置。

## 做了什麼

- **文件格式 v4**（`UiDocument.hpp`、`UiTypes.hpp`、`UiDocumentCodec.cpp`、`UiValidation.cpp`、`UiSerialization.cpp`）：
  - `line_break`（`text`、`button`）：`no_wrap`／`word_boundary`，C++ `std::optional<UiLineBreak>`。
  - `visible`（每種元素）：`{"binding"}`／`{"item_field"}`，型別 boolean。
  - rect 的 `position` 每一軸是數字或值來源（number／integer），C++ `UiRectTransform::positionSources`。
  - rect 的 `fit_content [x, y]`、`min_width`、`max_width`、`min_height`、`max_height`，C++ `fitContent`、`minSize`、`maxSize`。
  - v1～v3 寫了任一個 → `UnsupportedVersion`（指到該欄位）；writer 寫了才寫，v1～v3 的輸出逐位元組不變。
- **換行**：`UiText::Layout` 多收一個可選的 `maxWidth`（快取鍵含它，交給 `text` 的 `LayoutOptions::maxWidth`，`text` 的介面不改）。換行時每行在框寬裡對齊（`PlaceText` 的 `wrapWidth`）。
- **換行＋省略號（Q1 A）**：`UiTextEllipsis.cpp` 的 `EllipsizeWrapped`：放得下的行數之外不畫，最後一條放得下的行截到「留下的字＋…」放得進框寬；換行後仍比框寬的行照 v3 截；截好的行用 `\n` 接起來，重新排版時斷在同一處。v3 的 `EllipsizeLines` 改用共用的 `AppendCut`（行為不變）。
- **顯示、位置**（`UiRuntime.cpp` 的 `ResolveElement`）：先讀 `visible`（false → 子樹不排、不畫、不命中、Tab 跳過、編輯結束，不進 `skipped`），再讀位置（非有限值 → `RuntimeState`，進 `skipped`），再讀文字等。
- **依內容決定大小**（`ElementSizer`）：先寬後高；text／button 的內容量是排出來的大小；panel／container 是讓顯示中的子元素放得下的最小大小；上下限先夾 max 再夾 min；照 pivot 往外長。`EvaluateLayout`／`EvaluatePreviewLayout` 多收 `UiText&`，`Update`、`Compose` 同一個走訪。
- **呼叫處只加引數**：`WorldPerformanceOverlayModule.cpp`（`ResMut<UiText>`）、`client_main.cpp`（`HitAt`、`WatchFrame`）、測試（`RuntimeTests.cpp`、`UiContractTests.cpp`、`PerformanceOverlayTests.cpp`、`ClientTests.cpp` 的 `ElementCentre`）。`world_ui`、`ui_render`、`text` 不改。

## 卡片判

1. 測試字型 `GyoTextTestEllipsis` 的行高不是 1 em，是 `text` 的預設行高（12 px 時 14.40625 px）；測試從字型量出行高（`LinePixels()`）再算期待值，「兩行高」的框寫成 15 設計單位。
2. 既有突變 6 條的 `find` 跟著程式改寫（同一個改動、新位置）：`ui-text-not-scaled`、`ui-master-layout-pivot`、`ui-skip-ends-walk`、`ui-skip-untold`、`ui-skip-list-item-untold`、`ui-overflow-ellipsis-dropped`。
3. 版本測試的輸入跟著最新版改（拒 0、5、−1；期望值不變）。

## 測試與突變

（待填）

## 審查

（待填）

## 結果

（待填）
