# 動工前核准頁：UI 元素載入後每個一個實體（`v8-arch-gyo2-ui-node-entities`）

2026-12-10。宣告：[ui-node-entities-declaration.zh-Hant.md](ui-node-entities-declaration.zh-Hant.md)。研究：[research/ui-node-model-research.zh-Hant.md](research/ui-node-model-research.zh-Hant.md)（使用者選 B，HANDOFF `v8-arch-gyo2-1210-482-ui-node-model-b`）。上段（`GYO::Ui`／`GYO::WorldUi` 的公開型別、Design Invariants、節點模型）。

## 做什麼

1. `gyo.ui` 讀好後，畫布的每個元素（含清單的每一列與樣板展開的元素）spawn 成一個實體，`ChildOf` 照文件、`Children` 照文件順序；根是作者的 `UiRoot` 實體。`gyo.ui` 不改、版本不升。
2. 元件：`UiNode`（元素資料與身分）、`UiNodeReads`（解好的 binding）、`UiComputedNode`（框、裁切、順序、有沒有排到）、`UiListItems`（清單的項目容器）、`UiEditing`（編輯中的文字框）。`UiRootState` 拿掉 `runtime`，加 `shown`、id → 實體的表、焦點等存實體；`UiAction` 加 `node`（元素實體）。
3. System：生成（`SpawnUiNodes`）、binding（`ResolveUiNodes`）、layout（`LayoutUiNodes`，RectTransform＋#472 的規則）、互動（`UpdateUi` 改寫）、繪製清單（`ComposeUi` 改寫）。`ui_render` 不動。
4. 熱重載：整份 despawn 再 spawn（同 Bevy）；焦點與編輯中的欄位照元素 id 接回（現在全丟）；作者掛在元素上的元件不保留，建議用 `Add<UiNode>` 的 observer 掛。
5. 同一幀的版面查詢取代 `UiRuntime::EvaluateLayout`（layout System 也用它）；守 #472 給 I4-ui 的「同一幀讀 tooltip 大小」。
6. `UiRuntime` 類別退場；純函式留在 `ui`。呼叫處：`world_performance_overlay`、`object_fps_pvp`（4 處＋診斷）、測試。
7. 同一變更已改 `ui.zh-Hant.md`：第 3 節的 Bevy 引用（`Interaction` 已刪；`UiSystems::Focus` 的 label 還在、填它的 `focus.rs` 已刪）、第 3.1 節、UI-RC1。

## 行為

產品看得到的行為不變（焦點、按鈕、滑桿、文字框、繪製）。唯一的差：熱重載後焦點與編輯接回。指標的改動（hover、放開觸發、遮擋）留給 picking P4。

## 隨本頁核准的卡片判（宣告第 11 節，可推翻）

名字照 Bevy（`UiNode`、`UiComputedNode`）；元素資料複製進元件、作者可整個換掉；清單用項目容器、只在尾端加減（不碰 Kernel RC 27）；熱重載整份重建＋照 id 接回、不保留作者元件；同一幀查詢只有一份計算；`UiAction` 加 `node`、留 `element`；`UiRootState::runtime` 換 `shown`、不留相容；預覽改走小 World；排字快取不動；刪 misuse 測試一案；一個 PR 四批。

## 測試（宣告第 8 節）

- 新：`[ui-nodes-tree]`、`[ui-nodes-list]`、`[ui-nodes-reload]`、`[ui-layout-query]`、`[ui-action-node]`。
- 改判定的檢證（預告）：約 57 案＋約 15 處只換驅動方式、**期望值不改**；1 案刪（`RuntimeTests.cpp:281` misuse，API 消失；五點寫在宣告第 8.2 節 (c)）；其餘不受影響。
- 突變：既有約 50 條改 `find`、新約 10 條；PR 合併前背景完整跑一次。

## 執行設定

- 實作 Opus／high；設計審查 Opus／high（唯讀，B3 完成後）；純淨 Code Review Fable／high（機制級，`pure-code-reviewer`，只給 git 範圍）。
- 估時約 66 h（研究 60 h＋寫宣告時找到的呼叫處 6 h）：B1 16、B2 20、B3 22、B4 8。
- 停止：超過 99 h（1.5 倍）或任一批超過 1.5 倍；單一問題 >2 h；要改 Kernel、`gyo.ui`、`ui_render`；既有測試的期望值要改或要多刪；產品看得到的行為變了；呼叫處比宣告第 5.1 節多出產品或 Module。

## 先後

- **#472 合併後動工**（#472 不必改）。
- 和 picking P1、Kernel 傳播 #481、picking P2 並行。本份不依賴 #481；事件從元素沿 `ChildOf` 傳要等 #481＋P2＋P3。
- picking P3 等本份與 P2 都合併；P4 在 P3 之後。
- I4-ui #474 第一段不受影響（早合併就由 B2 改它的呼叫）；第二段等 P3。

## 要使用者答的

沒有選項題；核准本頁＝核准上面的設計、卡片判、測試預告與執行設定。
