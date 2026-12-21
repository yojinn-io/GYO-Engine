<!-- batch: 2026_12_10_gyo2_ui_wrap_binding -->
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
4. （審查後）「放得下」以 `text` 的 26.6 定點比（兩邊四捨五入到 1/64 像素），v3 的 `EllipsizeLines` 一起改。只在差距小於 1/128 像素時結果不同，v3 文件畫出的結果實際上不變。
5. （審查後）`UiText::Layout` 把換行寬夾在 2^22 像素以內（`text` 的 26.6 定點上限 2^23 像素）；比這寬的框照 2^22 斷行。
6. （審查後）`fit_content` 改成 `std::optional<std::array<bool, 2>>`：寫了 `[false, false]` 也算寫了（v1～v3 拒、v4 寫回），照宣告第 3.4 節與 `text_overflow` 的先例。
7. 驗證訊息「text cannot directly format a list binding」改成「a list binding is not a single value」（`visible`、`position` 也走這條；錯誤碼不變）。
8. v1～v3 文件裡同時「尺寸為負」又「binding 沒給」的元素，`skipped` 的原因從負尺寸（`RuntimeState`）變成 binding 沒給（`MissingBinding`）：現在先讀 binding 再定大小。排版、繪製不變（設計審查 N1）。`position` 格式錯的訊息從「two-number array」變成「two-element array」（錯誤碼、Pointer 不變，N2）。

## 測試與突變

證據在主 checkout 的 `build/evidence/v8-arch-gyo2-ui-wrap-binding/`（git 不追蹤）。

- **測試**：`ui.*` 7 組（`gyo_ui_tests` 66 案例、`gyo_ui_contract_tests` 33 案例）、`performance_overlay.module`、`object_fps_pvp.client.1`～`4` 本機（Intel Mac，`test` preset）通過。本機 `ctest -L "cpu|shader"` 的結果見「結果」。
- **測試字型的行高**：初版期待值用「行高 1 em」，實際是 `text` 的預設行高（見卡片判 1）；改成量出來再算。
- **突變（D184）**：ui 目錄 96 條（新增 22 條、改寫 9 條）。相關的 76 條（`ui_render`、`world_ui` 的 20 條不在改動範圍）：75／76 killed（`mutations.log`）。存活的 `ui-fit-negative-child-held`：測試只放了撐滿的負尺寸子元素，補「錨在起點」的一個後 killed（`mutations-rerun.log`，3／3，含兩條會觸發 `text` assert 的 `ui-fit-height-at-negative-width`、`ui-text-break-width-unbounded`）。

## 審查

範圍 `48136ebbb..c0315e03c`。

- **設計審查**（general-purpose，Opus 5.5／high）：結論「先修 B1 才能合併」。
  - B1（blocker）：`fit_content` 的框，像素大小是 `(W/s)*s`，倍率不是 2 的冪次時比文字寬 `W` 小 1 ulp，「放得下」用 float 直接比會誤截（審查者的 float32 模擬：倍率 0.7115 時約 7～10%）→ **採納**，見卡片判 4；新測試對 viewport 寬 101～399（倍率 1.01～3.99）逐一確認單行、換行、撐滿的子元素都不出「…」、不掉行。
  - S1：`fit_content: [false, false]` 讓 v3 混進 v4 的鍵、v4 寫回時消失 → **採納**，見卡片判 6。
  - S2：突變 `ui-text-cache-key-no-max-width` 失敗在沒有標籤的 `REQUIRE` → **採納**，加上 `[ui-wrap-breaks]`。
  - S3：宣告第 3.2 節選的焦點行為（隱藏時保留焦點、確定鍵無效、再出現時焦點還在）沒有測試 → **採納**，加一案。
  - N1、N2：記在卡片判 8。N3：負尺寸的子元素不算進內容量 → 採納（和純淨 Code Review 第 1 條一起修）。N5：截斷前去掉的空白加 U+3000 → 採納。N6：`contentEnd + 1` 改成 `LastFit` 的明確參數 `wholeLine`（整行放得下時用行寬判斷）→ 採納。N4（每層重量子樹）、N7：見下。
- **純淨 Code Review**（`pure-code-reviewer`，Fable 5.2／high；機制級；prompt 只給工作樹與 git 範圍）：
  - 1（高）：合法文件能把負的或極大的換行寬交給 `text`，觸發 `GYO_ASSERT` 終止程式 → **採納**。先寫失敗的測試（寬算出負值的換行文字、被 `max_width` 壓窄的父的撐滿子、`max_width` 1e7），修法：寬為負時不量高、照負尺寸略過；負尺寸的子元素不算內容量；`UiText::Layout` 夾上限。突變 `ui-fit-height-at-negative-width`、`ui-text-break-width-unbounded` 證明拿掉修正就觸發 assert。
  - 2：浮點往返的精確比較 → 同設計審查 B1，採納。
  - 12：`static_cast<float>(double)` 在檢查有限之前（超出 float 範圍的轉型未定義）→ **採納**，先在 double 上檢查。
  - 13：`visible`／`position` 指到清單 binding 時沿用文字的訊息 → **採納**（卡片判 7）。14：`FitDocument()` 用字串替換補 binding → **採納**，直接寫進 JSON。
  - 5：`fit_content` 用在沒有內容的種類（image、slider、text_field、list）照 0 → **不採**：宣告第 3.7 節第 3 項明寫「內容量 0，只看 `min_*`」（照 Bevy 任何節點都能 `Auto`＋min）。
  - 3、4、7、8、9、10、11（量測做成一次 post-order 並快取、量與畫共用同一個文字請求、`EvaluateLayout` 只收窄的量測介面、`position` 用 `variant`、版本門檻集中成表、截斷收成一個函式或下沉到 `text`、Shape／Layout 兩層快取）→ **本批不採**，列為後續：都是結構重整，不改行為；tooltip 規模下成本可以接受（設計審查 N4 同意）。要做縱向排列的容器（宣告第 4 節，另開）時，量測會改成快取式（taffy 的做法），3、4、7 在那時一起處理。

## 結果

- 本機（Intel Mac，`test` preset，head `c16fae234` 的程式）：`ctest -L "cpu|shader"` 310／310 通過（`mac-ctest-cpu-shader.log`）。
- L1（draft，手動 dispatch）：
  - run 48524706334，head `c0315e03c`（審查前），linux-x64／windows-x64／macos-arm64 三平台 success。
  - run 48535883752，head `56398972a`（審查修正後），三平台 success。
- 時數：估 22 h，停止線 33 h；沒有碰到停止條件（`text`、`world_ui`、`ui_render`、遊戲層只在呼叫處加 `UiText&`；既有測試的期望值沒有改；`ClientTests.cpp` 只改 `ElementCentre` 的一行引數，沒碰卡 1 的檔案）。

## 合併前要核准的

1. 卡片判 4～8（審查後的修正與兩處行為差異）。
2. 純淨 Code Review 的結構建議（3、4、7、8、9、10、11）本批不採、列為後續，第 5 條照宣告不採。
