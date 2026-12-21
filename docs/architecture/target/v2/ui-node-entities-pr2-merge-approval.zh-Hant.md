<!-- batch: v2-ui-node-entities-pr2 -->
# 合併前核准頁：UI 元素實體 PR-2（`v8-arch-gyo2-ui-node-entities` B3～B5）

更新：2026-12-11（新頁）。

**狀態：等使用者核准。合併要使用者另外說「合併」。**

- PR：[yojinn-io/GYO-Engine#491](https://github.com/yojinn-io/GYO-Engine/pull/491)
- 宣告：[ui-node-entities-declaration.zh-Hant.md](ui-node-entities-declaration.zh-Hant.md)（修訂 2 第 6 節：PR-2＝B3～B5）。
- dev_log：[2026_12_10_gyo2_ui_node_entities.zh-Hant.md](../../../dev_logs/2026_12_10_gyo2_ui_node_entities.zh-Hant.md)。

要你看的有五件。

## 1. Design Invariants 的最終文字（PR-2 的部分，宣告第 12 節）

- **UI-9 的接回部分**：同一張畫布換了文件（熱重載）時，焦點照元素 id 接回；元素不在了，就給預設。正在編輯的欄位，如果仍是文字框、它的 binding 也還是編輯開始時的值，編輯就接回。換畫布時，焦點照 `default_focus`。
  - 測試：`[ui-reload-focus]`、`[ui-reload-edit]`、`[ui-reload-edit-binding-changed]`。
  - B5 審查後補了一案：由 `Update` 裡的 System 換文件並改 binding，這一幀不畫出編輯。
- **UI-4～6（測試搬家後）**：
  - UI-4：編輯中的文字只活到送出、取消、失焦，或它的 binding 被改。
  - UI-5：組字只畫，不進文字。
  - UI-6：哪個鍵做什麼，是 `MapUiInput` 的預設，可以關掉。
  - 條文和 master 相同。測試改成經小 World 驅動，期望值沒改（第 2 件）。
- **UI-11**：外觀的預設值只從資料來。Engine 的預設資料檔寫齊每個欄位，作者那份逐欄覆蓋。作者那份有錯時回報錯誤，不退回 Engine 的值。B5 補了三點：
  - 沒讀好時不畫，也不排版、不收輸入。
  - 重載失敗時，繼續用之前讀好的外觀，並回報原因（照 Bevy）。
  - 字串欄拒收控制字元。
  - 測試：`[ui-appearance-*]`。
- `ui.zh-Hant.md` 第 5 節補上了 UI-8、UI-9 的全文。

## 2. 第 8.2 節的實際結果

- 既有測試只改了驅動方式與讀法，期望值一個字都沒改。逐案記在 dev_log B3〈第 8.2 節 (a) 的實際結果〉。
- 刪掉一案：「UiRuntime API misuse」，屬第 8.2 節 (c)，因為 API 已經拿掉。
- 另有一案是 B1 自己寫的判定，B3 隨設計改了：清單的 `UiNode` 保留 `itemTemplate`。改判定的檢證在 dev_log B5。

## 3. 產品看得到的差別：請你判（停止條件 6）

`runtime.has_value()` 換成 `shown`，意思不完全相同。產品有三處讀它：`ClientWorld.cpp` 兩處、`Screens.cpp` 一處。

- 舊：「文件讀好」。在 PreUpdate 就成立，沒有相機也成立。
- 新：「上一幀畫出來，而且沒有失敗」。

差在兩點：

1. UI 框出現的那一幀，`uiHasPointer` 晚一幀才變成 true。
2. 沒有相機時，變成 false。

我的判斷：

- 第 2 點：沒有相機時畫面上本來就沒有框，所以這是修正。
- 第 1 點：只差首幀的一幀。PvP client 的三個測試都通過。

我判為「同一個性質，邊界上差一幀」。若你認為這算產品行為的改變，可以改回去：讓這三處讀 `spawnedDocument != nullptr`。改動很小，但「沒有相機也算」那個問題會回來。細節在 dev_log B5〈`shown` 的意思〉。

## 4. 審查的處置

設計審查（Opus／high）與純淨 Code Review（Fable 5.2／high）各做了一次。報告放在主 checkout 的 `build/evidence/v8-arch-gyo2-ui-node-entities-pr2/`。處置的全表在 dev_log B5。要你知道的有下面幾項。

**在這個 PR 修了**

- 外觀改成先解析成 patch，再套到底上；不再讀兩次，也拿掉了斷言。
- `UiNodeReads` 的文字色與 tint 保留「沒寫」，繪製時才套外觀。所以版面查詢（`LayoutUiNodes`）不再收外觀。
  - 這個公開簽名 P3、I4-ui 會用，所以趁它們開始用之前改。
- 沒讀好時 `LayoutUi` 也不排版。原本 `UiComputedNode` 會顯示一個沒畫出的元素，P3 照 Bevy 讀它時會命中看不見的東西。
- 重載失敗原本不會回報，現在會。
- 互動在失敗的出口也記錄指標。
- 輸入與繪製設在同一個 stage 時，補上順序邊。

**新發現的限界**

- 同一個 stage 時，編輯晚一幀才畫出來。原因是 `UiEditing` 走 Commands，要到 stage 結束才套用。
- 預設的兩個 stage 沒有這個差別，也沒有產品用同一個 stage。
- 要在同一幀畫出來，得讓 Kernel 在 stage 內有同步點。這件事〈後續小事〉已經有一列。

**帶到後續**

- 拆 `UiRootState`：要動 `ui_render`，會踩停止條件 4。
- `UiNodeReads` 改成 variant，連同五處型別 switch。
- `UiFrame::skipped`：第 8.2 節 (a) 的測試在讀它。
- 不合法的文件每幀驗證兩次。
- 抓住的滑桿寬度 ≤ 0 時，整個根失敗（從舊程式搬來的行為）。
- 測試命名的殘留。
- `UiLayout.hpp` 的 include：`Kernel::EntityId` 只在 Kernel 的 detail 標頭裡，要縮得改 Kernel。

**主會話判維持**

- 純淨 H2：`ui` 直接綁在 `Kernel::Query` 上。主會話判維持（2026-12-11）。
  - 理由：B 的前提就是 UI 元素是實體；`ui` 的 System 直接拿 `Kernel::Query`，是 ECS 原生 Module 的形狀。
  - Bevy 的 `ui_layout_system` 也直接取 `Query`（`bevy_ui/src/layout/mod.rs:350-354`）。
  - PR-1 核准的分層不重開。

## 5. 和宣告的出入

- B3：命中用這一幀的版面。
  - 宣告原本寫用上一幀的 `UiComputedNode`。
  - 用上一幀的話，binding 在同一幀改變時會差一幀。
  - 這個偏離 Bevy `ui_picking` 的做法。P4 走 picking 時，要自己決定用哪一幀（宣告第 10 節）。
- B3：`UiRootState` 多了 `pointer`；`failure` 改在 `SyncUiNodes` 清；一個根不再是根、之後又當根時，焦點回到 `default_focus`。
- B4：
  - 作者那份由 `UiAppearanceLoader` 經 `world_asset` 載入，失敗時是 `Asset::AssetLoadFailure`。
  - 沒讀好時也不收輸入。
  - 滑塊縱向的公式改成「置中」的寫法，值相同。
- B5：見第 4 件「在這個 PR 修了」（宣告第 3.9 節加了一段說明）。

## 驗證

- 本機 macOS arm64（preset `test`）：
  - `ctest -R "^(ui\.|performance_overlay\.|object_fps_pvp\.client|world_ui|asset)"` 22/22。
  - `gyo_ui_tests` 82 例全過。
- 突變：
  - 各批的相關突變全部 killed（B3 9/9、B4 14/14）。
  - 合併前 `ui` 完整重跑：125 條中 121 條 killed，另有 4 條沒殺死：1 條建置失敗、1 條指向搬走的測試、2 條是等價突變。逐條原因與處置在 dev_log B5〈完整重跑〉。
  - 處置後目錄共 123 條。重跑受影響的 30 條，30/30 killed。
- L1 三平台綠（linux-x64、windows-x64、macos-arm64；手動 dispatch，run 48652384104，`a85e7a59e`；之後只加文件）。
- 工時：
  - B3：沒有記錄。
  - B4：約 7 h（估 12 h）。
  - B5：約 4 h（估 8 h）。
  - 都沒有精確計時。
