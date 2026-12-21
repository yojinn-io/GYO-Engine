<!-- batch: v2-ui-node-entities -->
# 動工前核准頁：UI 元素載入後每個一個實體（`v8-arch-gyo2-ui-node-entities`）

2026-12-10（修訂 1：加第 8 點外觀預設值放資料、B4 批、78 h）。宣告：[ui-node-entities-declaration.zh-Hant.md](ui-node-entities-declaration.zh-Hant.md)。研究：[research/ui-node-model-research.zh-Hant.md](research/ui-node-model-research.zh-Hant.md)（使用者選 B，HANDOFF `v8-arch-gyo2-1210-482-ui-node-model-b`）。上段（`GYO::Ui`／`GYO::WorldUi` 的公開型別、Design Invariants、節點模型）。

- **2026-12-10 核准**：使用者「核准」（主會話轉交，HANDOFF `v8-arch-gyo2-1210-approve-482-start`）。
- **之後的變更（宣告修訂 2）**：使用者「#482 選 B」——拆兩個 PR（PR-1＝B1＋B2、PR-2＝B3～B5），推翻本頁核准的「一個 PR、五批」；審查兩個 PR 各跑一次、突變每個 PR 合併前完整重跑、B2 +2 h，合計約 80 h、停止門檻 120 h（HANDOFF `v8-arch-gyo2-1210-482-split-two-prs-b`）。下面保留核准時的文字，現行以宣告第 6 節為準。

## 做什麼

1. `gyo.ui` 讀好後，畫布的每個元素（含清單的每一列與樣板展開的元素）spawn 成一個實體，`ChildOf` 照文件、`Children` 照文件順序；根是作者的 `UiRoot` 實體。`gyo.ui` 不改、版本不升。
2. 元件：`UiNode`（元素資料與身分）、`UiNodeReads`（解好的 binding）、`UiComputedNode`（框、裁切、順序、有沒有排到）、`UiListItems`（清單的項目容器）、`UiEditing`（編輯中的文字框）。`UiRootState` 拿掉 `runtime`，加 `shown`、id → 實體的表、焦點等存實體；`UiAction` 加 `node`（元素實體）。
3. System：生成（`SpawnUiNodes`）、binding（`ResolveUiNodes`）、layout（`LayoutUiNodes`，RectTransform＋#472 的規則）、互動（`UpdateUi` 改寫）、繪製清單（`ComposeUi` 改寫）。`ui_render` 不動。
4. 熱重載：整份 despawn 再 spawn（同 Bevy）；焦點與編輯中的欄位照元素 id 接回（現在全丟）；作者掛在元素上的元件不保留，建議用 `Add<UiNode>` 的 observer 掛。
5. 同一幀的版面查詢取代 `UiRuntime::EvaluateLayout`（layout System 也用它）；守 #472 給 I4-ui 的「同一幀讀 tooltip 大小」。
6. `UiRuntime` 類別退場；純函式留在 `ui`。呼叫處：`world_performance_overlay`、`object_fps_pvp`（4 處＋診斷）、測試。
7. 同一變更已改 `ui.zh-Hant.md`：第 3 節的 Bevy 引用（`Interaction` 已刪；`UiSystems::Focus` 的 label 還在、填它的 `focus.rs` 已刪）、第 3.1 節、UI-RC1、UI-RC4。
8. 外觀的預設值放進資料檔（宣告第 3.9 節；規則 `-1210-defaults-in-data-all-modules`，「下次動到該 Module 時一起搬」——本份就是動到 `ui` 繪製的那一次）：游標寬、組字底線、選取透明度、文字框內縮、slider 幾何、`gyo.ui` 沒寫時的文字顏色／圖片 tint／placeholder 透明度、省略號，搬進 `world_ui/data/ui_appearance.defaults.json`（建置時嵌入）；作者用 `UiOptions::appearance` 逐欄覆蓋；Engine 那份寫齊、作者那份有錯回報不退回；作者那份沒讀好時不畫根。讀法和 picking #479 第 4.6 節相同。不搬：「至少 1 像素」這類下限、`gyo.ui` reader 的結構性預設（資料契約的意思）。新 DI：UI-11。

## 行為

產品看得到的行為不變（焦點、按鈕、滑桿、文字框、繪製；Engine 預設資料檔的值等於現在的常數，逐像素相同）。唯一的差：熱重載後焦點與編輯接回。指標的改動（hover、放開觸發、遮擋）留給 picking P4。

## 隨本頁核准的卡片判（宣告第 11 節，可推翻）

名字照 Bevy（`UiNode`、`UiComputedNode`）；元素資料複製進元件、作者可整個換掉；清單用項目容器、只在尾端加減（不碰 Kernel RC 27）；熱重載整份重建＋照 id 接回、不保留作者元件；同一幀查詢只有一份計算；`UiAction` 加 `node`、留 `element`；`UiRootState::runtime` 換 `shown`、不留相容；預覽改走小 World；排字快取不動；刪 misuse 測試一案；一個 PR 五批；外觀預設值放進本份、搬的範圍（含省略號與執行期套的三個沒寫時的值）、檔名與讀法照 picking 第 4.6 節、作者那份未讀好不畫根。

## 測試（宣告第 8 節）

- 新：`[ui-nodes-tree]`、`[ui-nodes-list]`、`[ui-nodes-reload]`、`[ui-layout-query]`、`[ui-action-node]`、`[ui-appearance]`。
- 改判定的檢證（預告）：約 57 案＋約 15 處只換驅動方式、**期望值不改**；1 案刪（`RuntimeTests.cpp:281` misuse，API 消失；五點寫在宣告第 8.2 節 (c)）；其餘不受影響。
- B4（外觀）不改任何既有判定：既有繪製案的期望值不變就是逐像素相同的證據。
- 突變：既有約 50 條改 `find`、新約 16 條（B4 約 6）；PR 合併前背景完整跑一次。

## 執行設定

- 實作 Opus／high；設計審查 Opus／high（唯讀，B4 完成後）；純淨 Code Review Fable／high（機制級，`pure-code-reviewer`，只給 git 範圍）。
- 估時約 78 h（研究 60 h＋寫宣告時找到的呼叫處 6 h＋外觀預設值放資料 12 h）：B1 16、B2 20、B3 22、B4 12、B5 8。
- 停止：超過 117 h（1.5 倍）或任一批超過 1.5 倍；單一問題 >2 h；要改 Kernel、`gyo.ui`、`ui_render`；既有測試的期望值要改或要多刪；產品看得到的行為變了；呼叫處比宣告第 5.1 節多出產品或 Module；外觀要先用 Engine 的值畫再換（備援）或要在 `gyo.ui` 裡寫外觀才做得到。

## 先後

- **#472 合併後動工**（#472 不必改）。
- 和 picking P1、Kernel 傳播 #481、picking P2 並行。本份不依賴 #481；事件從元素沿 `ChildOf` 傳要等 #481＋P2＋P3。
- picking P3 等本份與 P2 都合併；P4 在 P3 之後。
- I4-ui #474 第一段不受影響（早合併就由 B2 改它的呼叫）；第二段等 P3。

## 要使用者答的

沒有選項題；核准本頁＝核准上面的設計、卡片判、測試預告與執行設定。
