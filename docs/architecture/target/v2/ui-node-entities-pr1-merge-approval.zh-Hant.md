<!-- batch: v2-ui-node-entities-pr1 -->
# 合併前核准頁：UI 元素實體 PR-1（`v8-arch-gyo2-ui-node-entities` B1＋B2）

更新：2026-12-11（新頁）。**狀態：等使用者核准。合併要使用者另外說「合併」。** PR [yojinn-io/GYO-Engine#482](https://github.com/yojinn-io/GYO-Engine/pull/482)。宣告：[ui-node-entities-declaration.zh-Hant.md](ui-node-entities-declaration.zh-Hant.md)（修訂 2 第 6 節：PR-1＝B1＋B2）。dev_log：[2026_12_10_gyo2_ui_node_entities.zh-Hant.md](../../../dev_logs/2026_12_10_gyo2_ui_node_entities.zh-Hant.md)。

要你看的有四件。

## 1. Design Invariants 的最終文字（PR-1 的部分，宣告第 6 節）

- **UI-3**：驗證不過的文件不生成任何元素實體；錯誤寫進 `UiRootState::failure`，不斷言、不讓 World 壞。`[ui-nodes-invalid]`。
- **UI-8**：畫布的每個元素（含清單的每一列與樣板展開的元素）在它顯示期間是一個實體，`ChildOf` 照文件的父子；`Children` 的順序是文件順序（清單：項目容器在前、列照列號）；根是 `UiRoot` 的實體。`[ui-nodes-tree]`、`[ui-nodes-list-*]`。
- **UI-9 的結構部分**：換文件、換畫布、拿掉 `UiRoot`：舊的元素實體全部消失、照新的重生；作者掛在舊實體上的元件不保留。審查後補上「拿掉 `UiRoot` 再加回同一份文件也重生」（`[ui-nodes-rooted-again]`，原本是 bug，見第 3 件）。焦點與編輯照 id 接回在 PR-2 核准。
- **UI-10（審查後改了文字）**：同一幀的版面查詢和 layout System 在同一棵元素實體樹、同一份 binding 上結果相同（同一個函式）；查詢只排已經生成的元素，清單在 `Update` 變長時新的列下一次生成後才在查詢裡。`[ui-layout-query]`、`[ui-layout-query-rows]`。原文「結果相同」沒寫這個限定，設計審查 E 指出字面和行為不一致。

## 2. 第 8.2 節的實際結果

既有測試只改驅動方式（經小 World），期望值一個字都沒改；逐案與兩處驅動差異（一案的 viewport 改成整數像素、fit 相同；一案改成同一個 World 換文件、atlas 照樣共用）寫在 dev_log〈第 8.2 節 (a) 的實際結果〉。互動與預覽的案留 PR-2（清單同處）。

## 3. 審查的處置

設計審查（Opus／high）與純淨 Code Review（Fable 5.2／high）各一次，報告在主 checkout 的 `build/evidence/v8-arch-gyo2-ui-node-entities-pr1/`。處置的全表在 dev_log〈PR-1 的審查與處置〉。要你知道的：

- **bug**：`UiRoot` 拿掉後再加回同一份文件，元素不重生（純淨 H2）。先寫失敗的判定再修。
- **讀值只解一次**（設計 B、純淨 H3）：偏離宣告第 3.6 節「binding System 與 layout System 分開」，主會話判 A（HANDOFF `v8-arch-gyo2-1211-482-merge-resolve-into-layout-a`）。分開時，作者在 `PostUpdate` 夾一個沒排序的 System 改 binding，會讓繪製解參考空值。
- **繪製順序清單** `UiRootState::stack`（Bevy `UiStack`）與公開的 `IsInteractive`：原本有三處各自「掃實體、排順序、判可互動」。
- 留 PR-2 的：互動與繪製兩套模型（PR-1 的過渡本身）、同步每幀全掃、列容器的共用存取、`UiRootState` 拆職責、命名等 nit。

## 4. 和宣告的出入（主會話已看過的標 ✓）

- ✓ 生成用 `ExclusiveWorld` 當場 spawn（Kernel 沒有 stage 內同步點；〈後續小事〉gyo2 `2d0133110`）。
- ✓ `UiListRow` 記列號；測試夾具的 id 範圍。
- ✓ 讀值併進 layout（上面第 3 件）。
- overlay 的 `PublishOverlayGraph` 與 `client_main` 的診斷 `HitAt` 讀 layout 的結果（`UiComputedNode`／`stack`），沒有呼叫同一幀查詢：前者在 `Last` 跑、layout 之後；後者若加四個 Query 會超過 Kernel 的 16 個參數上限（〈後續小事〉已登記 SystemParam 打包）。

## 驗證

- 本機 macOS arm64（preset `test`）：`ctest -R "^(ui\.|performance_overlay\.|object_fps_pvp\.client)"` 13/13。
- 突變：PR-1 的相關突變全部 killed；合併前的 `ui` 完整重跑 108/108 killed。
- L1 三平台綠（run 48590963118，`8e425c661`；之後的 commit 只改文件）。
