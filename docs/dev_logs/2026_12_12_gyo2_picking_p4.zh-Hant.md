# 2026-12-12 picking P4：一般 `gyo.ui` 的指標走 picking（`v8-arch-gyo2-picking-p4`）

Owner：「任務卡」picking P4（GYO2 主會話開的卡）。分支 `claude/gyo2-picking-p4-a0434a`（開向 `gyo2`，draft PR #509）。作者 Opus 5.5／high。宣告：[picking-p4-declaration](../architecture/target/v2/picking-p4-declaration.zh-Hant.md)（修訂 1）。

## 前提

- 上層：picking 研究 #479 的 P4 列；P1（#485）、P2（#496）、P3（#507，UI backend `PickUiNodes`）；UI 節點實體 #482／#491。
- 上段（資料契約 `gyo.ui` 升到 v6、新的資料契約 `gyo.ui_pointer`、`world_ui` 的互動語意），所以先寫宣告、核准前不寫程式。
- 目標：指標走 picking，鍵盤與手把走焦點；P3 留下的「兩套命中並存」收成一套。

## 使用者的決定

- **動工前核准**（主會話轉，HANDOFF `v8-arch-gyo2-1212-approve-509-start`，`ead531522`）：原話「核准 P4 動工，第 0 步放在 P4」。範圍＝宣告修訂 1 全部（含第 11 節卡片自判）；停止條件照宣告第 8 節；合併前的 Linux 完整重跑先問主會話排隊。

## 實作

照宣告第 9 節的先後。動工 22:41（merge `origin/gyo2` 後），第一個實作 commit `aa0a62ce2`。

1. **第 0 步：讀設定檔收成模板**（宣告第 4.0 節）。`world_asset` 加 `AuthorOverlay.hpp`：`AuthorOverlayStatus`（`EngineOnly`／`Waiting`／`Ready`／`ReloadFailed`／`Failed`）、`AuthorOverlayState<Value>`（`Usable()`）、`AuthorOverlaySource`、System 模板 `LoadAuthorOverlay<Value, Patch, Apply>`。`world_ui` 的外觀與 `world_picking` 的設定改用它（各自只剩欄位表與 `Apply`）；資料嵌入收成 CMake 的 `gyo_embed_text`（拿掉三個 `*.cpp.in`）；欄位表的 patch 改成「值的結構＋寫了哪些欄」，拿掉並行的 `Value` variant（`UiAppearance` 同形）。測試 `tests/common/world_asset/AuthorOverlayTests.cpp`（`overlay:*`，五個狀態與作者自己改的值留著）。
2. **`gyo.ui` v6**：`UiButtonColors::hovered`、`UiActivateOn`（`press`／`release`）與 `UiElement::activateOn`、`UiCanvas::hoverMovesFocus`；codec、寫回（寫了才寫）、驗證（v1～v5 寫了 → `UnsupportedVersion`、`activate_on` 只在 button、`hovered` 的名字要在 `colors`）；`kUiSchemaVersion` 6。`golden_v6.json`／`golden_v6_canonical.json`。
3. **`ui_pointer` 預設資料**：`UiPointerDefaults`（沒有預設值）、`UiPointerDefaultsPatch`、`Parse`／`Apply`／`Complete`、`UiPointerDefaultsLoader`（資產類型 `ui_pointer`）；Engine 那份 `world_ui/data/ui_pointer.defaults.json`（`hover_moves_focus: false`、`activate_on: "release"`），作者那份 `UiOptions::pointerDefaults`。
4. **互動**：`UiInput` 拿掉五個指標欄位；`UiRootState` 拿掉 `captured`／`pointer`，`pressed` 縮成 `activated`（Enter 觸發的那一幀），加 `focusVisible`。`InteractUiNodes` 多收 `UiPointerFrame`（這個根這一幀的按下／點擊／移動、按在別處、拖被取消、兩個預設）。`world_ui` 的 `CollectUiPointer` 讀 picking 的事件、分到各根、按下而仍被按著的滑桿 `Capture`；`UpdateUi` 讀它。
5. **外觀**：`UiLaidOutElement` 帶 `hovered`、`pressed`（`world_ui` 從 `PickingState` 填）；狀態色的優先序 pressed ＞ focused（`focusVisible` 時）＞ hovered（合一的畫布不畫）＞ normal。
6. **拿掉 `HitTestUiLayout`**；`client_main.cpp` 的診斷改讀 `PickingState` 的 hover。
7. **測試**：新的 `UiPointerTests.cpp`（ctest `ui.pointer`，14 案）、`WorldUiTests.cpp` 的遮擋案、契約測試兩案（v6）；既有測試改成寫 `PointerInput`（宣告第 7.2 節）。`ClientTests.cpp` 的 network-room 照第 7.3 節改成「按下、放開、再等」。
8. **文件**：`ui.zh-Hant.md`（第 3 節表、4.1、4.5、4.6、新的 4.9、第 5 節 UI-12 補句、UI-14、UI-15、UI-RC3、第 6.1、6.2、8、9 節）、`picking.zh-Hant.md`（讀事件的一方、`Capture`、`PickingSettingsState` 的狀態）、`config/modules.csv` 的 `world_ui`。

### 和宣告不同的地方（卡片判，合併前核准頁列出）

1. **沒有拆出 `PointUiNodes`**（宣告第 4.4 節、第 12 節 H3「部分」）：保留一個 `InteractUiNodes`，多收 `UiPointerFrame`。「編輯的取消／輸入／確定 → 畫布的取消 → 指標 → 焦點鍵 → 調整 → Enter」的順序在同一個函式裡最好守，拆開要在兩個函式之間傳編輯與焦點的中間狀態。
2. **指標的收集拆成另一個 System `CollectUiPointer`**：`UpdateUi` 加上 picking 的讀取要 22 個參數，超過 Kernel 的上限 16（`GYO_KERNEL_REJECT_TOO_MANY`），Kernel 也沒有把參數成組的機制（Bevy 的 `SystemParam` derive）。兩個 System 之間用 `world_ui` 自己的 Resource `UiPointerFrames` 傳。互動的順序仍在一個 System（`UpdateUi` → `InteractUiNodes`），不是宣告停止條件 6 說的「拆到 observer」。
3. **`UiPointerDefaults` 沒讀好也擋排版**（同外觀）：宣告只寫「不收輸入」。外觀沒讀好時已經不畫也不排（UI-11、B5 的把關收在 `LayoutUi` 一處），指標預設沒讀好時畫出來的 hover 與觸發時點會在讀好後變，照同一處把關。
4. **第 0 步的範圍**：三個 `*Text.hpp`（嵌入資料的宣告頭）留著，各 Module 一個；`UiAppearance` 一併改成「值的結構＋寫了哪些欄」（宣告只點名 picking 的設定）。
5. **拖時 Esc 之後的抓住**：picking 的 `CancelDrag` 清掉按下但不放 `Capture`（`Release`／`Cancel`／`Leave` 才放），所以放開前別的元素不 hover。宣告第 4.6 節只寫「滑桿停住、沒有 `cancel_action`」，這兩點成立；放開前不 hover 記進 `ui.zh-Hant.md` 第 8 節。改 `CancelDrag` 也放抓住要動 picking（停止條件 2），不做。
6. **未知的 `hovered` 顏色名**：回 `MissingReference`（和 `normal`、`focused` 寫了不存在的名字相同），宣告第 7.1 節只寫「被拒」。
7. **突變**：新增 30 條（宣告估約 34）。拿掉三條等價的：
   - `ui-event-other-root`（事件不分根）：`InteractUiNodes` 只處理自己的根排進版面的元素（`present`），事件給錯根也不會被處理。
   - `ui-skip-keeps-events`（沒讀好時不讀掉事件、之後晚送）：沒讀好時 `LayoutUi` 也不排任何根，UI backend 沒有命中，picking 不會產生落在 UI 元素上的事件；剩下的「按在別處」只結束編輯，而第一次讀好前不可能開始編輯。
   - `ui-update-before-picking`（拿掉 `after PickingHoverSet`）：`world_picking` 登記在 `world_ui` 之前，Kernel 照登記順序排出同樣的先後（同 P3 拿掉的兩條邊）。邊仍寫著，作者改 Module 順序時才有作用。
   跑突變時另外補了兩處判定：`ui-appearance-pending-input` 原本只靠指標（外觀沒讀好時根不排版，指標本來就點不到），改成也查鍵盤（預設焦點的按鈕在沒讀好時按 Enter 不觸發）；新增 `ui-pointer-defaults-pending-input`（指標預設沒讀好時鍵盤也不收）。`ui-hover-moves-focus-on-over` 的替換寫錯型別名，build_failed，改成 `PointerWentOver`。第 0 步拿掉的六條（`ui-appearance-reload-ignored`、`ui-appearance-reload-failure-silent`、`ui-appearance-error-falls-back`、`wpk-author-not-applied`、`wpk-reload-not-applied`、`wpk-fallback-engine`）：邏輯搬進模板，由 `world_asset` 的 `author-overlay-*` 六條守。`ui-hit-closed-right` 的 `[ui-half-open]` 原在拿掉的 `HitTestUiLayout` 案，改標在 `ContainsUiPoint` 的既有判定上（宣告第 8 節 (4)）。

### 寫測試時踩到的（測試的錯，不是實作的錯）

- 點擊一幀按下放開不行：picking 的 `Release`／`Click` 給**上一幀**的 hover（Bevy `events.rs:805-809`），測試的 `Click` 改成兩幀（按下一幀、放開一幀）。`ClientTests` 的 `ClickAt` 本來就是三幀，不必改。
- 預設焦點是 `focus_order` 的第一個（`DefaultFocus`）：測試文件的 `focus_order` 改成讓「hover 不搶焦點」「按下才給」看得出差別。
- 兩個元素疊在同一格時，量背景色要取最後畫的那個。
- 本來想加「picking 與 UI 都在 `PostUpdate`」的案：動作晚一幀，是測試記動作的 System 掛在 `Update`（`PostUpdate` 送出的動作下一幀才讀到），不是產品問題；預設設定已經同 stage，拿掉這一案。

## 驗證

- 本機 macOS x86_64，`core` preset：`gyo_ui_tests`（108 案）、`gyo_ui_contract_tests`（37 案）、`gyo_world_asset_tests`、`gyo_world_picking_tests` 全過。
- 突變（D184 範圍 A，47 條：ui 38、world_picking 3、world_asset 6）：第一次 world_picking 3/3、world_asset 6/6、ui 34/38（`mutations-scripts.log` 等）。沒殺的 4 條照上面第 7 點處理；修正後重跑 3/3（`mutations-scripts-2.log`）。
- 本機 `core` preset 全部建置，`ctest -L cpu` **297/297**（`ctest-cpu-1.txt`）。
- object_fps_pvp（`test` preset）：Client 測試 `ctest -R object_fps_pvp.client` **4/4**（`ctest-client-1.txt`）。改了輸入的 `network-room:` 案只在 network 標籤（Go 起整條服務）：`ctest -R object_fps_pvp.gateway_client` **通過**，`network:`、`network-room:` 兩案都過，A 的 ready 六輪都在 0.023～0.026 s 回應（`ctest-gateway-client-1.txt`）。
- **一幀的事件數**（宣告第 12 節，P2 留下的效率項）：在 `CollectUiPointer` 暫時加計數（量完還原，不進 commit），`UiPointerTests` 的畫面（6 個互動元素）上滑鼠橫掃 20 幀、點按鈕、拖滑桿 8 幀：每幀 0～5 則（越過元素邊界的那一幀 3～4 則、元素內移動 1 則、按下滑桿 5 則、拖曳 2 則）。宣告估「通常 < 10 則」成立，P2 的效率項不觸發。

## 審查與修正

**待補**（設計審查 Opus／high、純淨 Code Review Fable／high）。
