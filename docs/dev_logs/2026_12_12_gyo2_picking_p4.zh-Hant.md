<!-- batch: 2026_12_12_gyo2_picking_p4 -->
# 2026-12-12 picking P4：一般 `gyo.ui` 的指標走 picking（`v8-arch-gyo2-picking-p4`）

Owner：「任務卡」picking P4（GYO2 主會話開的卡）。分支 `claude/gyo2-picking-p4-a0434a`（開向 `gyo2`，draft PR #509）。作者 Opus 5.5／high。宣告：[picking-p4-declaration](../architecture/target/v2/picking-p4-declaration.zh-Hant.md)（修訂 1）。

## 前提

- 上層：picking 研究 #479 的 P4 列；P1（#485）、P2（#496）、P3（#507，UI backend `PickUiNodes`）；UI 節點實體 #482／#491。
- 上段（資料契約 `gyo.ui` 升到 v6、新的資料契約 `gyo.ui_pointer`、`world_ui` 的互動語意），所以先寫宣告、核准前不寫程式。
- 目標：指標走 picking，鍵盤與手把走焦點；P3 留下的「兩套命中並存」收成一套。

## 使用者的決定

- **動工前核准**（主會話轉，HANDOFF `v8-arch-gyo2-1212-approve-509-start`，`ead531522`）：原話「核准 P4 動工，第 0 步放在 P4」。範圍＝宣告修訂 1 全部（含第 11 節卡片自判）；停止條件照宣告第 8 節；合併前的 Linux 完整重跑先問主會話排隊。
- **合併前核准頁的處置**（主會話判，2026-12-13）：核准頁 ★1（設計 S2）採「合一的畫布按下不藏焦點框」（照 Godot `PopupMenu`，屬照別家能定的細節，不交使用者），宣告修訂 1→2；★A（拆出 `CollectUiPointer`）可以，後續加「#506（SystemParam 打包）合併後，看 `CollectUiPointer`＋`UiPointerFrames` 能不能收回 `UpdateUi`」；審查沒修的另三件（Patch 泛型、picking 關掉時的「按在別處」、跨 stage 的 Esc）列後續、不在本 PR；Linux 完整重跑的範圍照卡片預定、object_fps_pvp 照 P3 排除，主機空出後由主會話通知開跑。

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
7. **突變**：第一版新增 31 條（宣告估約 34），跑過後拿掉兩條等價的；審查後放回一條、加兩條，最後 33 條：
   - `ui-skip-keeps-events`（沒讀好時不讀掉事件、之後晚送）：等價。沒讀好時 `LayoutUi` 也不排任何根，UI backend 沒有命中，picking 不會產生落在 UI 元素上的事件；剩下的「按在別處」只結束編輯，而第一次讀好前不可能開始編輯。
   - `ui-update-before-picking`（拿掉 `after PickingHoverSet`）：等價。`CollectUiPointer` 與 `StepPicking` 都寫 `PickingState`，Kernel 對同寫的兩個 System 照登記序補一條邊（`Scheduler.cpp:17-21`、`:400-410`）；`world_ui` 依賴 `world_picking`，一定後登記，作者也不能調換 Module 順序（O-E3，`Product.cpp:226-228`）。邊只寫明意圖（設計審查 N1 更正了第一版的理由）。
   - `ui-event-other-root`（事件不分根）：第一版判成等價（只看了 `present`），**不成立**（設計審查 S3）：事件給錯根也會讓收到的根算成「按在這裡」，別的根的編輯不結束。改寫成「每個根都拿第一個根的 frame」，由新案 `[ui-world-press-other-root]` 殺。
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

兩份都只讀碼，範圍 `c2677361c..7026d9b59`；子 agent 不能寫檔，由卡片照原文的結論存入主 checkout `build/evidence/v8-arch-gyo2-picking-p4/`（`design-review.zh-Hant.md`、`pure-code-review.md`）。

- 設計審查：general-purpose，Opus／high。
- 純淨 Code Review：`pure-code-reviewer`，**以 Opus／high 執行（Fable 停用，2026-12-13）**。原本以 Fable／high 啟動，使用者因 token 量不足停用 Fable（主會話轉，原話「token量不足，fable先停用。」），中途停掉、改用 Opus 重跑；照 navigator.md，Fable 不能用時以 Opus 進行並寫明。

- 設計審查：blocker 0、should 5、nit 6。
- 純淨 Code Review：高 0、中 5、低 8。

### 修了

- 設計 S1：放開那一幀的最後一段拖動，滑桿收不到。原因是同一幀有 Release 時，picking 先放掉抓住，放開前的移動送到指標下的別的元素；P4 前在放開那一幀會更新。`UiPointerFrames` 記住上一幀被按著的滑桿，這一幀主鍵的 `PointerReleased` 落在它上面時，當成最後一次移動（值是放開的位置）。沒用 picking 的 `Dragged`，因為它要超過 `drag_threshold` 才開始，小幅拖動會不跟（Bevy 沒有門檻）。加案 `[ui-slider-release-move]`，突變兩條。
- 設計 S2：合一的畫布（`hover_moves_focus: true`）按下放開後，指標下的選項畫成 `normal`：按下藏焦點框（宣告第 4.4 節，Bevy `click_to_focus`）與合一的畫布不畫 hover（第 4.5 節）合起來沒被檢查。先寫進核准頁交上去，**主會話判**（照別家能定的細節，不必交使用者）：採「合一的畫布按下不藏焦點框」，同 Godot `PopupMenu`（按下後游標下的項目照樣亮）。宣告修訂 1→2（第 4.4 節的表與修訂紀錄）。加判定 `[ui-hover-moves-focus-press]`、突變 `ui-hover-moves-focus-press-hides`；`ui-press-no-focus`、`ui-press-focus-visible-kept` 的 `find` 跟著改。
- 設計 S3：「B 編輯中、點 A 的按鈕，B 結束編輯」加兩根的案 `[ui-world-press-other-root]`（`WorldUiTests.cpp`，新的 `Bar` 根），`ui-event-other-root` 放回目錄。
- 設計 S4：同一案先按 Tab，兩個收輸入的根的焦點都移動（`[ui-world-keys-every-root]`）。
- 設計 S5、N1：`ui.zh-Hant.md` 第 6.2 節的突變段與 dev_log 第 7 點照目錄改。
- 設計 N2、純淨 M3：指標預設改在 `ui` 一層解析。`UiPointerFrame` 拿掉 `hoverMovesFocus`、`activateOn`，`none` 不再帶假的值。`InteractUiNodes` 多收 `const UiPointerDefaults&`，用 `ui` 的公開函式 `HoverMovesFocus(canvas, defaults)`、`ActivateOn(button, defaults)`；`world_ui` 的繪製也用同一個。`UpdateUi` 因此 16 個參數（上限）。
- 純淨 M4：「能不能用」收成一個判斷 `DataUsable`。`UpdateUi` 改用 run condition `UiDataUsable`（Bevy 的 `run_if`），不再讀 `CollectUiPointer` 寫的旗標；`CollectUiPointer`（要讀掉事件，照跑）與 `LayoutUi` 呼叫同一個函式。順帶改正 `picking.zh-Hant.md` 裡「Kernel 沒有 run condition」的舊說法：Kernel 現在有，那裡不用是因為不跑的 System 也不讀。
- 純淨 M2、L8：`world_asset` 加 `RegisterAuthorOverlay`（登記 Value、State；有作者檔時登記 Source 並掛 System）與 `PutAuthorOverlay`（Prepare：Value、State 的 `EngineOnly`／`Waiting`、Source）。`world_ui` 兩份、`world_picking`、`AuthorOverlayTests` 改用它們。`AuthorOverlaySource` 拿掉只當型別標籤的 `Patch` 參數。
- 純淨 L2：`UiActivateOnName` 在 switch 之後改成 assert（程式的錯）。
- 純淨 L4：`UpdateUi` 選 frame 時不再每個根複製一份。
- 純淨 L6（部分）：`WorldUiModule.cpp`、`WorldPickingModule.cpp` 刪掉的宣告留下的註解與連續空行。
- 設計 N3、純淨 L7（部分）：測試輔助 `Captured()` 改名 `HeldSlider()`。它判的是「按著、而且只 hover 那個滑桿」，不是抓住；抓住由「框外也跟」「別的按鈕不 hover」守。
- 設計 N4、N5、N6，純淨 M5：寫進 `ui.zh-Hant.md`（第 4.5 節「按在別處」讀 `PointerInput`；第 8 節：跨 stage 時拖時 Esc 的那一幀、重新生成時焦點框顯示、按在這一幀藏起的元素上編輯不結束）。

### 修正後的突變

- 相關的突變（D184 範圍 A，以 `7026d9b59` 為基準：新的 3 條、`find` 在改動處的 12 條、`AuthorOverlayTests` 接線改了的 `author-overlay-*` 6 條）。改動後 `find` 過時的 7 條（`usable` 旗標、`UiPointerFrame` 的兩個欄位）先照新程式改寫，四個目錄都沒有過時的 `find`。
- 第一次：ui 14/15、world_asset 6/6（`mutations-review-ui.log`、`mutations-review-asset.log`）。`ui-slider-release-move-not-held` 是 `wrong_failure`：被「同一幀按下放開」那段殺，新寫的「沒按著的滑桿放開不動」反而通過。原因是測試的放開位置 x = 25 換算成 0.5，正好是 binding 的值，值沒變就不送動作。同樣的空判定還有兩處（「放開後就停」用的也是 x = 25），一起改成 x = 40（0.8）。
- 改測試後滑桿相關的 5 條 5/5（`mutations-review-ui-2.log`）。
- 設計 S2 的修正（宣告修訂 2）：新的 1 條、`find` 改了的 2 條、殺它的測試改了的 4 條（`[ui-hover-moves-focus]` 那一案），7/7（`mutations-s2.log`）。`gyo_ui_tests` 109/109。

### 修正後的驗證

- 本機 `core` preset 全部建置；`ctest -L cpu` **297/297**（`ctest-cpu-2.txt`）。
- `test` preset：`object_fps_pvp.client` 4 段、`gateway_client`（`network:`、`network-room:`）**5/5**（`ctest-client-2.txt`）。
- L1 第一次（手動 dispatch，run 48994628034，`7026d9b59`）：三個平台的建置與測試都通過。但 linux-x64 與 macos-arm64 的 warning gate 擋下一個新警告：`UiContractTests.cpp:157` 的 `-Wmissing-field-initializers`，`UiButtonColors` 多了 `hovered`，測試的大括號初始化只給三個欄位。本機的 Apple clang 不開這個警告，沒看到。改成指定初始化子。
- L1 第二次（手動 dispatch，run 49003720312，`c3459777c`）：linux-x64、windows-x64、macos-arm64、CI gate **都通過**。
- 設計 S2 的修正（`2b2aaca56`）後，L1 第三次（run 49011728022）：三平台、CI gate **都通過**。
- **Linux 完整重跑**（D184，主會話排隊；`container_run.py`，`docker info` 由包裝程式回報 10 CPU／20 GiB：4 段，每段 2 CPU／4 GiB、`--network none`，seed 8 個 job；head `2b2aaca56`，scope changed-files，base `ead531522`）：189 條、11 個目錄，**VALID**，殺 186。object_fps_pvp 的目錄沒被選到（照 P3 的例子本來就排除）。沒殺的 3 條：
  - `ui-pick-after-update-ui`（P3 的突變，拿掉 UI backend 的 `before UpdateUi`）：**存活，等價**，本機重跑也存活。P4 加的 `CollectUiPointer` 排在 `PickingHoverSet`（在 `PickingBackendSet` 之後）之後、`UpdateUi` 排在 `CollectUiPointer` 之後，同一個 stage 時 backend 在 `UpdateUi` 之前已經遞移成立。從目錄拿掉（ui 頁第 6.2 節寫了理由）；程式的邊留著寫明意圖，同 `ui-update-before-picking`。
  - `sdlp-every-plugin-added`：**wrong_failure，和 P4 無關**。P4 改了 `GyoBuild.cmake`（接上 `GyoEmbedText`）才第一次被選進 Linux 重跑。在同一個容器（`--network none`）重現：突變有被抓到，輸出是「Plugins added with none selected: [」後換行列出 `"sdl"`（cmake 3.31 把 JSON 展開成多行），expect 寫的 `\[ "sdl"` 只認一個空格，對不上。本機 cmake 4.4 則在更早就因 inkcpp 沒有 source（`FETCHCONTENT_FULLY_DISCONNECTED`）失敗，碰巧對上 expect 的另一半「did not configure」。expect 的寫法是 `sdl_mutations.json` 原本就有的，記為後續（改成 `\[\s*"sdl"`），不在本 PR。證據 `sdlp-linux-mutated.txt`、`sdlp-mutated.txt`。
  - `ei-not-default`：build_failed，P3 的完整重跑同樣，已在〈後續小事〉。
  - 記錄在主 checkout 的 `build/evidence/picking-p4-full/`（`summary.txt`）與 `build/evidence/v8-arch-gyo2-picking-p4/`（`container-*.txt`、`container-inspect.txt`）。

### 不修，有理由（合併前核准頁列出）

- 純淨 M1、L1：三個 Patch 型別同形（欄位表、`Apply`、`Complete`、`Copy`、Loader）；建議做成欄位表驅動的泛型 partial record。要動 `world_picking` 的公開型別 `PickingSettingsPatch`，並把三個 Module 的讀檔重寫一次，記為後續。觸發：第四份「作者可覆蓋的資料」出現時。L1 的成員指標併在同一件。
- 純淨 L3：`HeldElements` 在 `CollectUiPointer`（picking 跑完）與 `ComposeUi`（繪製時）各算一次，兩次讀的是不同時點的 `PickingState`，不能共用。`InteractiveOf` 的 set 每個事件配一次；一幀事件最多 5 則（上面的量測），不改。
- 純淨 L5：滑鼠的 `PointerId{Mouse, 0}` 由 picking 公開是動 picking 的公開介面（宣告停止條件 2），記為後續。
- 純淨 L6（其餘）：`UiPointerDefaultsLoader` 和型別同一個頭，跟著 `UiAppearanceLoader` 拆開時 M1 一起整理。
- 純淨 L7（其餘）：測試 World 兩個作者檔不能同時給——現在沒有案需要。
- Linux 完整重跑的 `sdlp-every-plugin-added`：expect 不認多行的 JSON（見上），`sdl_mutations.json` 原本的寫法，記為後續。
