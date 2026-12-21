<!-- batch: v2-ui-node-model-research -->
# UI 元素在 runtime 該不該是實體：研究（`v8-research-ui-node-model`）

2026-12-10 新建。Owner：研究卡（GYO2 重建主會話開出；HANDOFF `v8-arch-gyo2-1210-ui-node-model-research`）。作者 Opus 5.5／high。**只研究、不實作**；`gyo.ui` 的格式與程式碼都不改。給使用者的選項在第 7 節，推薦在第 8 節。

**決定（修訂 1，2026-12-10）：選 B。** 使用者原話：「選 B，我順便問一下，這樣做有什麼好處？」（side chat 轉交主會話、主會話核對 transcript；後半是提問，side chat 已回答，不影響決定；HANDOFF `v8-arch-gyo2-1210-482-ui-node-model-b`）。比過的：A 留 (甲)（改文件 1 h；Trigger 在 UI 只從根傳、元素拿不到元件）／C 文件為真、實體當鏡像（約 16 h；Bevy 拿掉 `UiSurface` 的形）。picking #479 的 Q1 跟著定 B。實作照[事前宣告](../ui-node-entities-declaration.zh-Hant.md)（`v8-arch-gyo2-ui-node-entities`）。

**修訂 1 的更正**（寫宣告時查到）：(1) 第 2.3 節漏了 `world_performance_overlay` 也呼叫 `UiRuntime::EvaluateLayout`（`WorldPerformanceOverlayModule.cpp:261`）；(2) 第 3.2 節第 2 點：`UiSystems::Focus` 這個 label 還在（`crates/bevy_ui/src/lib.rs:91-95`，`bevy_feathers` 等仍 `.after` 它），刪掉的是填進它的 `focus.rs` 與 `Interaction` 元件；(3) 第 0、7 節的「在按鈕上掛 observer」：GYO 的 observer 是全域的、沒有盯著某個實體的 observer（`Registry.hpp:284-307`；#481 研究頁第 5.3 節），實際寫法是「元素實體掛作者的標記元件＋全域 observer 用 `Target()` 篩」。結論不變；宣告估時因 (1) 與另外兩處呼叫處從 60 h 調成約 66 h（宣告第 6 節）。

**問題**：使用者在 side chat 質疑「但是這個有一個結構，資料驅動只是存儲方式而已，在runtime時的結構也是Engity嗎？」，決定「選 3，開研究卡」。`ui.zh-Hant.md` 第 3.1 節選 (甲) 文件樹的理由 1，把「`gyo.ui` 是 uGUI 型的資料契約」當成 runtime 不能是實體的理由；這張卡照新的前提「存儲格式 ≠ runtime 結構」重比：`gyo.ui` 照舊是 Editor↔Runtime 的資料契約，只比**載入之後**的結構。

查證等級分三種。**源碼**：本機 `~/Code/GitHome`，附檔名與行號，路徑從各 repo 的根算起；Bevy `6a911653f`、Godot `94fc09c`。Bevy、Godot 由子代理（Opus／high）讀源碼回報，主筆抽查過其中的關鍵行（第 3 節標〔抽查〕的）。**GYO 源碼**：本 worktree，`gyo2` `364be0557`；#472 讀分支 head `56398972a`，#479 讀研究頁修訂 4（分支 `claude/angry-proskuriakova-41be18`）。**二手**：Unity 本機沒有源碼，用官方 Manual／Scripting API（子代理讀網頁，Opus／high），標〔二手〕；沒有下載任何源碼。

---

## 0. 用遊戲的例子開頭

背包頁（I4-ui）：左欄是一張 `fixed_step_list`，每一列一格物品；右欄是倉庫。玩家把滑鼠移到第 3 列，格子要亮；按住拖到倉庫的第 5 列放開，遊戲要送 `Move`；作者還想在「丟棄」按鈕上掛一個 observer，按下時播一個音效。

- **(甲) 文件樹（現狀）**：整份背包頁是一個實體（`UiRoot`）。第 3 列不是實體，只是「元素 id `slot_row`＋清單第 3 列」這一對字串與數字。picking 的事件只能送到根實體，元素放在事件附帶的路徑裡；Kernel 的 Trigger 從根開始往上傳，到不了「第 3 列」或「丟棄」按鈕。作者要在「丟棄」上做事，只能讀 `UiAction` 照 action 名分派。
- **(乙) 每個元素一個實體**：載入後第 3 列是一個實體（`ChildOf` 清單元素，清單元素 `ChildOf` 左欄……一路到根）。picking 的 target 就是那個實體，Trigger 從它沿 `ChildOf` 往上傳，掛在左欄上的 observer 收得到；「丟棄」按鈕也是實體，作者可以在它身上掛 observer 或自己的元件。

存檔的形狀兩者完全相同：都是同一份 `gyo.ui` JSON。差的只是讀進來以後，記憶體裡長什麼樣子。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 存儲格式 ≠ runtime 結構；`gyo.ui` 照舊是 Editor↔Runtime 的資料契約，只比載入之後的結構 | 使用者（`-1210-ui-node-model-research`） | 整份；第 7 節三個選項都不改 `gyo.ui` |
| `ui.zh-Hant.md` 第 3.1 節選 (甲) 文件樹 | **卡片照 L17 判**（UI 頁第 7 行的定義：可以推翻），不是使用者的決定 | UI-RC1、picking Q1 的推薦 A、`UiAction` 照 action 名分派 |
| `gyo.ui` 的形是 uGUI／Godot 型（anchor＋pivot＋position＋size_delta、`focus_order` 用 id、`fixed_step_list` 用樣板），layout 用 RectTransform、不用 taffy | 總宣告第 3.2、6.6 節（使用者核准 SDL 總宣告修訂 21）；master 的資料契約 | 第 7 節三個選項的 layout 都照 RectTransform |
| ECS 機制以 Bevy 為主參考，至少比兩家；偏離寫衝突點與膠水量 | 使用者（`bevy-primary-reference`） | 第 3、5、7 節的每一列 |
| Engine 只提供機制、不把規則釘死；預設方便、不綁作者（AGENTS §1-1、§1-10） | AGENTS；使用者（`engine-not-rigid-for-authors`） | 第 6 節「(甲) 的代價」 |
| 建機制這一輪，保守的選項會被上層蓋住、沒人回頭改；不拿「之後可以放寬」當理由 | 使用者（`gyo2-mechanism-not-conservative`） | 第 8 節的推薦 |
| picking 做成 Module，2D、3D、UI 共用 | 使用者（`-1210-picking-module-research`） | 第 6.1 節 |
| picking Q2＝C：兩種都發——Message＋路徑，加上 Trigger 到 target 並沿 `ChildOf` 傳播；Kernel 補傳播 | 使用者（`-1210-479-q2-c-and-kernel-propagation`） | 第 6.1 節：(甲) 下傳播到不了元素 |
| 先後 B：Kernel 傳播卡合併後才開 picking P2 | 使用者（`-1210-479-order-b-kernel-first`） | 第 9 節排程 |
| `fixed_step_list` 的樣板禁止可互動元素（`UiValidation.cpp:334-336`）；picking 研究判「不必放寬」 | master 的資料契約；picking 研究第 6.2 節 | 第 5.4 節 |
| UI 在客戶端的 Frame World（表現用，不是 Sim），`UiRoot` 等不進摘要（`kInSummary = false`） | 現況（`ClientWorld.cpp:4205-4208`、`UiRoot.hpp:37`） | 第 5.8 節：(乙) 的實體不碰決定性 |
| 實體編號單調、不重用、範圍 2^32（EI-2） | 使用者核准（`v8-arch-gyo2-world-gen`） | 第 5.8 節：清單生滅消耗編號，量級無虞 |
| Kernel 的 `Children` 不能重排（RC 27 (a) 點名「T 或 U 要重排子的順序」時停下） | 使用者核准（`v8-arch-gyo2-kernel-relationship-general`） | 第 5.1、5.9 節：(乙) 的繪製順序不依賴 `Children` 的順序 |

**Engine 還是作者**（`premise-engine-or-author`）：「UI 元素有沒有自己的身分（能被指、能掛東西、事件能沿著它傳）」只有 Engine 做得到——作者拿不到 `UiRuntime` 內部的元素，自己做就是再寫一套 UI。所以這是 Engine 的機制問題，不是作者能處理的；底層機制不放鬆（`practical-standard-not-for-mechanism`）。

---

## 2. 現況：(甲) 實際提供什麼、哪裡寫死了「元素不是實體」

讀 `gyo2` `364be0557` 的 `engine/modules/ui`、`world_ui`、`ui_render` 與 `tests/common/ui`。

### 2.1 提供的

| 東西 | 位置 | 內容 |
|---|---|---|
| 資料契約 | `UiDocument.hpp`、`UiDocumentCodec.cpp`、`UiValidation.cpp`、`UiDocumentLoader.cpp` | `gyo.ui` v1～v3 的型別、讀寫、驗證、loader；和節點模型無關 |
| runtime | `UiRuntime.hpp:102-139`、`UiRuntime.cpp`（1361 行） | 一份文件一個 `UiRuntime`：`Initialize`、`ActivateCanvas`、`Update`（輸入 → 動作）、`Compose`（繪製清單）、`EvaluateLayout`。純函式庫，不開 World 就能測 |
| 走訪 | `UiRuntime.cpp:478-538`（`ElementWalk`） | 每次 `Update`／`Compose`／`EvaluateLayout` 都從畫布的根把整棵文件樹走一次：解 rect、交裁切、解 binding、展開 `fixed_step_list` 的樣板；略過的元素連子元素一起略過 |
| 互動狀態 | `UiRuntime.cpp:984-993`、`UiTypes.hpp:234-240` | 每份文件一組：`focusedElement`、`capturedElement`、`editingElement`（都是元素 id 字串）、`pressedElement`、`TextEdit` |
| World 端 | `WorldUiModule.cpp:278-309`（`UpdateUi`）、`:353` 起（`ComposeUi`） | 每個 `UiRoot` 實體跑一次 `Update`／`Compose`，動作寫成 `UiAction` Message |
| 渲染 | `UiRenderModule.cpp` | Extract 每個根的繪製清單（`UiRootState::drawList`），不看元素 |

### 2.2 寫死「元素不是實體」的地方

| # | 位置 | 寫死的內容 | (乙) 時 |
|---|---|---|---|
| H1 | `UiRoot.hpp:5-7` | 註解：「One document is one entity (section 3.1: the document is a tree of its own, not entities)」 | 改 |
| H2 | `UiRuntime.hpp:26-34` | `UiEvaluatedElement` 的身分是 `id` 字串＋`listItemIndex`，沒有實體、沒有父的索引（picking P3 本來就要加父索引） | 身分改成實體 |
| H3 | `UiTypes.hpp:234-240` | 焦點、抓住、編輯中的元素都存 id 字串 | 存實體（Bevy `InputFocus(Entity)`、Godot `Control*`） |
| H4 | `UiRuntime.cpp:1214-1227`、`:392-399` | 命中後用 `FindElement(canvas->children, hit->id)` 以 id 回文件找元素；清單樣板裡的元素同 id，靠「樣板禁止可互動元素」才不會找錯列 | 命中直接得到實體 |
| H5 | `UiRuntime.cpp:1155-1160` | 「這一幀有沒有排到」用 id 在版面裡線性找（`present`） | 實體上的元件 |
| H6 | `UiRoot.hpp:115-121` | `UiAction{root, action, element 字串, payload}`：事件的來源是根實體＋元素 id | 可以保留（見第 7 節），或加元素實體 |
| H7 | `WorldUiModule.cpp:239-263`（`Prepare`） | 文件換了（`shared_ptr` 不同，熱重載就是這樣）→ 整個 `UiRuntime` 重建，焦點、編輯中的文字都丟 | 熱重載策略要重定（第 5.1 節） |
| H8 | `WorldUiModule.cpp:294-297` | 指標換算只在 `UpdateUi` 裡、以根為單位 | picking P3 本來就要搬成公開函式 |
| H9 | `ui.zh-Hant.md` 第 3 節表的「動作」列、第 3.1 節、UI-RC1 | 文件 | 改寫（第 10 節） |

**沒有寫死的**：資料契約（codec、驗證、loader）、版面的數學（`ResolveDesignRect`、`FitDesignCanvas`、`AlignUiText`）、文字（`UiText`、排字快取、省略號）、文字編輯（`ApplyTextInput`）、滑桿量化、繪製清單的格式、`ui_render`。這些在 (乙) 都能原樣當純函式用。

### 2.3 用到 `UiRuntime` 的地方（改 (乙) 時要動的範圍）

- 測試：`RuntimeTests.cpp`（17 案）、`TextFieldTests.cpp`（10 案）、`TextPlacementTests.cpp`（10 案）、`UiContractTests.cpp` 的版面 golden（`UiLayoutGolden.hpp`）直接呼叫 `UiRuntime`；`WorldUiTests.cpp`（13 案）經 World。突變 `ui_mutations.json` 74 條，多數 `find` 指在 `UiRuntime.cpp`。
- 產品：`object_fps_pvp` 只經 `UiRoot`／`UiRootState`／`UiBindings`／`UiAction`。讀 `UiRootState::runtime.has_value()` 當「畫面出來了」（`ClientWorld.cpp:642-644`、`:1859`、`Screens.cpp:60`），診斷用 `runtime->EvaluateLayout`＋`HitTestUiLayout`（`client_main.cpp:161-176`）。
- 工具：沒有（`ui_editor` 還沒回來）。
- Engine 的 Module：`world_performance_overlay` 用 `runtime->EvaluateLayout` 找圖的框（`WorldPerformanceOverlayModule.cpp:261`）〔修訂 1 補〕。
- #472（未合併）：`EvaluateLayout` 多傳 `UiText&`、`visible`／位置的 binding、`fit_content`，都寫在 `UiRuntime` 的走訪裡（分支 26 檔、+2655／−150）。

---
## 3. 各家載入之後的結構

### 3.1 總表

| 項目 | Bevy | Godot | Unity uGUI〔二手〕 | Unity UI Toolkit〔二手〕 | GYO (甲)（現狀） |
|---|---|---|---|---|---|
| 存儲格式 | scene（`bevy_world_serialization`）／程式碼 | `.tscn`：`NodeData{parent 索引, type, properties…}` 的陣列（`scene/resources/packed_scene.h:59-74`） | prefab | UXML | `gyo.ui` JSON |
| 載入後 | 每筆實體資料 `spawn_empty` 再以 reflect 套元件（`crates/bevy_world_serialization/src/dynamic_world.rs:92-130`） | 每筆 `NodeData` 一個 `Node` 物件，照父索引 `add_child`（`packed_scene.cpp:273-281`、`:389`、`:619`、`:665`） | 每個元素一個 GameObject＋`RectTransform` | 每個元素一個 `VisualElement`（不是 GameObject、不是 Entities） | 一份文件一個實體＋一個 `UiRuntime`；元素只是文件裡的資料 |
| 元素的身分 | `Entity`；階層 `ChildOf`／`Children`；根＝有 `Node`、沒有 `ChildOf`（`crates/bevy_ui/src/layout/mod.rs:160-161`） | `Control : CanvasItem`（`scene/gui/control.h:45`），引擎通用的節點樹 | GameObject（引擎通用的物件） | `VisualElement`（UI 自己的樹） | 元素 id 字串＋清單第幾列（第 2.2 節 H2） |
| layout | 直接讀元件，taffy 的節點 id＝`entity.to_bits()`，**沒有另一棵樹**（`layout/layout_tree.rs:107-118`〔抽查〕） | 每個 `Control` 自己用 anchor＋offset 算四邊（`control.cpp:2265-2273`）；父是 Container 時由父排（`container.cpp:133`、`:175`） | `RectTransform`；Canvas 批次重建 | 自己的 layout（Yoga） | 每幀從根走整棵文件樹（`UiRuntime.cpp:478-538`） |
| 焦點存什麼 | `InputFocus{current_focus: Option<Entity>}`（`crates/bevy_input_focus/src/lib.rs:119-130`〔抽查〕） | `Viewport::gui.key_focus` 是 `Control*`（`scene/main/viewport.h:385`〔抽查〕） | `EventSystem` 的 selected GameObject | 元素物件 | 元素 id 字串（`UiTypes.hpp:234-240`） |
| Tab 順序 | `TabIndex` 元件＋沿 `Children` 前序收集（`crates/bevy_input_focus/src/tab_navigation.rs:66`、`:334-372`） | `focus_next` 的 NodePath 用 `get_node_or_null` 找（`control.cpp:3187-3194`） | Selectable 的 navigation | `tabIndex` | 文件的 `focus_order`（id 陣列） |
| 指標命中與 target | 照 `UiStack` 由上往下，target 是節點實體（文字命中到 span 時是 span 實體）（`crates/bevy_ui/src/picking_backend.rs:155-227`〔抽查〕） | `_gui_find_control_at_pos` 遞迴走 Control 樹（`viewport.cpp:1863-1888`） | Raycaster → GameObject | 元素物件 | 回最上面一個 `UiEvaluatedElement`（`UiRuntime.hpp:53-54`） |
| 事件冒泡 | `PointerTraversal`：沿 `ChildOf` 往父，最後到視窗（`crates/bevy_picking/src/events.rs:121-157`〔抽查〕）；傳播迴圈 `crates/bevy_ecs/src/event/trigger.rs:323-350` | 沿 `get_parent_item()` 往上，`mouse_filter` STOP／PASS／IGNORE、`accept_event` 停（`viewport.cpp:1772-1800`〔抽查〕） | `ExecuteEvents.ExecuteHierarchy` 沿父鏈 | trickle-down／bubble-up 沿父鏈 | 沒有；`UiAction` 只帶根與元素 id |
| 作者在單一元素上 | 加元件（`Pickable`、`TabIndex`）、掛 observer（`examples/ui/widgets/standard_widgets.rs:162-168`） | 掛腳本（`core/object/object.cpp:1049`）、接 signal（`scene/gui/base_button.cpp:657`） | 加 MonoBehaviour | 註冊 callback | 不行；照 action 名分派 |
| 裁切 | `CalculatedClip` 元件，從根遞迴往下寫（`crates/bevy_ui/src/layout/clipping.rs:23-50`、`:111-145`） | `clip_contents`，命中時剪掉整棵子樹（`viewport.cpp:1876`） | `RectMask2D` | `overflow` | 走訪時 `Intersection(parentClip, design)`（`UiRuntime.cpp:501`） |
| 排字快取 | 每個實體一份：`TextLayout` 帶 `ComputedTextBlock`、`TextLayoutInfo`（`crates/bevy_text/src/text.rs:133`、`:40-58`）；字形圖集以內容為鍵（`font_atlas.rs:36`） | 每個 `Label` 一份＋dirty 旗標（`scene/gui/label.h:53-64`） | 每個 Text 元件 | 每個元素 | 以內容為鍵的共用快取（`UiText`；UI 頁第 4.4 節），一幀沒用到就丟 |
| 資料寫進元素 | 沒有內建 binding（搜 `bevy_ui`、`bevy_ui_widgets`、`bevy_feathers`、`bevy_scene` 無結果）；widget 發 `ValueChange`，作者插入新的 `SliderValue`（`crates/bevy_ui_widgets/src/lib.rs:13-38`、`slider.rs:129-133`〔抽查〕） | 作者的腳本設屬性 | 作者的腳本 | Unity 6 的逐元素 runtime binding | 根上的 `UiBindings` 表，走訪時解 |
| 依資料長度生滅 | 沒有內建；作者整批 `despawn_related::<Children>()` 再生（`examples/diagnostics/log_diagnostics.rs:197`〔抽查〕、`examples/showcase/mines.rs:311`） | 大量同質項目**刻意不用節點**：`ItemList` 的 `Vector<Item>`（`scene/gui/item_list.h:124`〔抽查〕）、`TreeItem : Object`（`scene/gui/tree.h:48`〔抽查〕），一個 Control 自己畫、自己算命中；其餘作者 `add_child` | 作者生成／物件池；沒有內建虛擬化 | `ListView` 虛擬化、回收項目元素 | `fixed_step_list` 每次走訪照長度展開樣板 |
| 資產被改（熱重載） | **整份 despawn 再 spawn**，實體 id 全換（`crates/bevy_world_serialization/src/world_asset_spawner.rs:365-372`〔抽查〕、`:262-270`）；新的 BSN 沒找到已生成實體的重載 | Editor：整棵子樹重建再接回作者的改動（`editor/editor_node.cpp:7680-7716`〔抽查〕）；執行中的 live edit：照 NodePath 逐節點改（`scene/debugger/scene_debugger.cpp:968-1029`） | — | Live Reload：重建 | 整個 `UiRuntime` 重建，焦點丟（`WorldUiModule.cpp:239-263`） |

### 3.2 三個和舊印象不同的地方（影響 `ui.zh-Hant.md` 第 3 節的引用）

1. **Bevy 拿掉了 `UiSurface`**（`2e26874eb`，#25653〔抽查〕）。說明原文："has to be kept synchronised with the bevy ecs UI node hierarchy. This has been a long time source of bugs"。舊的 `layout/ui_surface.rs` 598 行、靠 `entity_to_taffy: EntityHashMap` 對應。換成 adapter 讓 taffy 直接讀元件。**教訓：「實體樹＋另一棵要同步的樹」是 Bevy 自己踩過、拿掉的形。**
2. **Bevy 刪了 `Interaction`、`FocusPolicy`、`focus.rs`**（`571276a75`〔抽查〕，360 行），互動全走 picking。`ui.zh-Hant.md` 第 3 節表「動作」列的 `Interaction` 元件已經不在這一版；`UiSystems::Focus` 這個 label 還在（`crates/bevy_ui/src/lib.rs:91-95`），只是原本填進它的 System 已刪〔修訂 1 更正〕。
3. **Bevy 沒有 `Pointer<E>` 泛型了**，改成一組獨立的事件型別（`PointerClick` 等），各自內含 `Pointer` 資料。picking 研究第 4.4 節的對照用的是新名字，不受影響。

### 3.3 讀出來的共同點

- **四家都是「每個元素一個 runtime 物件、排成樹」**。差的只是這個物件放在引擎的通用物件模型（Bevy 的實體、Godot 的 Node、uGUI 的 GameObject）還是 UI 自己的樹（UI Toolkit 的 `VisualElement`）。
- **沒有一家是「一份文件一個 runtime、元素只是資料」**——這是 GYO (甲) 獨有的形（來自 master）。
- 焦點、命中、冒泡、作者掛東西，四家都以「元素物件」為單位；GYO (甲) 以「元素 id 字串」為單位。
- 例外只有 Godot 的 `ItemList`／`Tree`：大量、同質、只要選取的項目不做成節點，由一個 Control 自己畫、自己命中。代價是項目沒有 `mouse_filter`、焦點、主題節點（第 5.4 節）。

### 3.4 Unity 的出處與 UI Toolkit 不進 GameObject 的理由〔二手〕

Unity 欄全部是公開文件（子代理 2026-12-10 讀；`docs.unity3d.com` 已轉址到 `docs.unity.com`）：

- UI Toolkit：`CloneTree`／`Instantiate`「建出一棵 VisualElement 樹」（[VisualTreeAsset](https://docs.unity.com/en-us/engine/6000.0/script-reference/unityengine/uielements/visualtreeasset)）；`VisualElement : Focusable : CallbackEventHandler`，不是 `UnityEngine.Object`（[VisualElement](https://docs.unity.com/en-us/engine/6000.0/script-reference/unityengine/uielements/visualelement)）；事件沿父鏈 trickle-down／bubble-up，target 是單一元素（[Dispatching](https://docs.unity.com/en-us/engine/6000.0/manual/uitoolkits/uielements/uie-events/dispatching)）；`FocusController.focusedElement` 是元素物件（[focusedElement](https://docs.unity.com/en-us/engine/6000.0/script-reference/unityengine/uielements/focuscontroller/focusedelement)）；`SetBinding` 掛在單一元素（[SetBinding](https://docs.unity.com/en-us/engine/6000.0/script-reference/unityengine/uielements/visualelement/setbinding)）；`ListView` 只替看得到的項目建元素、捲動時回收（[ListView](https://docs.unity.com/en-us/engine/6000.0/script-reference/unityengine/uielements/listview)）；Live Reload「recreates the entire UI」，狀態要自己存、重建後還原（[Live Reload](https://docs.unity.com/en-us/engine/current/manual/uitoolkits/uielements/uie-test-ui/ui-toolkit-live-reload)）。
- uGUI：每個元素一個 GameObject、`RectTransform` 用於所有 UI 元素（[Basic Layout](https://docs.unity3d.com/Packages/com.unity.ugui@2.0/manual/UIBasicLayout.html)）；`ExecuteEvents` 沿 `transform.parent` 往上找接收者（[ExecuteEvents](https://docs.unity3d.com/Packages/com.unity.ugui@2.0/api/UnityEngine.EventSystems.ExecuteEvents.html)）；大型清單官方建議自己做物件池，沒找到內建虛擬化（[UI optimization tips](https://unity.com/how-to/unity-ui-optimization-tips)）。

UI Toolkit 不用 GameObject 的理由，有出處的只有三條：(a) 省掉「每個 UI 元素一個 GameObject 的 overhead」（[遷移指南](https://docs.unity.com/en-us/engine/6000.0/manual/uitoolkits/uielements/uie-migration-guides/uie-transitioning-from-ugui)）；(b) 元素是短暫的 C# 物件、不持有遊戲狀態，保留日後自動 pool 的空間（論壇，Unity 員工 2021，[討論串](https://discussions.unity.com/t/does-uidocument-clear-contents-when-disabled/837983)）；(c) 有自己的 renderer，不走 DOTS rendering（論壇 2020，[討論串](https://discussions.unity.com/t/connection-between-dots-and-ui-what-is-the-plan/810656)）。Entities 手冊沒有 UI 的官方建議。

**對 GYO 的意思**：(a) 是 GameObject 重（每個帶 Transform、元件是 `UnityEngine.Object`）；ECS 的實體是編號＋表格裡的幾格，Bevy 正因為這樣把 UI 節點做成實體。(b) 的「元素不持有遊戲狀態」在 GYO 的 (乙) 也成立（遊戲狀態在 `UiBindings` 與遊戲的元件裡，元素實體只放衍生的東西）。(c) 和節點模型無關（GYO 的 `ui_render` 本來就是自己的 pass）。所以 UI Toolkit 的先例支持的是「每個元素一個輕的 runtime 物件」，在 ECS 裡這個物件就是實體；它不支持 (甲) 的「元素只是資料」。

---

## 4. (甲) 的理由逐條重看

`ui.zh-Hant.md` 第 3.1 節（76-90 行）的四條理由：

| # | 原理由 | 新前提下 | 證據 |
|---|---|---|---|
| 1 | `gyo.ui` 是 uGUI 型資料契約；走 (乙) 是「Bevy 的節點模型配 Unity 的 layout」＝縫合怪 | **不成立。** 存儲格式和 runtime 結構是兩件事：uGUI 自己就是「prefab 資料 → 每個元素一個 GameObject＋`RectTransform`」，Godot 是「`.tscn` → 每個元素一個 `Control`，anchor＋offset 排版」。「實體＋RectTransform」正是 uGUI／Godot 的 runtime 形放進 ECS，不是兩家拼湊。layout 用 RectTransform 不用 taffy，是 layout 演算法的選擇，和元素是不是實體無關（Bevy 自己也是讀元件跑 taffy，不靠節點模型綁 taffy） | 第 3.1 節「載入後」「layout」兩列 |
| 2 | (乙) 的膠水：同步層、id 找實體、binding 寫進節點、清單生滅、裁切沿階層傳；估「多一個同步層與五六個 System」 | **部分成立，要重估。** 「同步層」只在選「比對差異改實體」時才大；Bevy 與 Godot 執行期都用整份重建（第 5.1 節），不需要比對差異的同步層。其餘幾項逐項估在第 5 節，合計 (乙) 的新程式約 1,000～1,400 行、改寫既有約 1,000 行 | 第 5 節 |
| 3 | 成熟的先例：UI Toolkit 也是「文件 → 自己的元素樹」、不放進 GameObject；Godot 的 `Control` 在場景樹、不在 ECS | **不支持 (甲)。** UI Toolkit 載入後每個元素是一個 `VisualElement` 物件，有自己的事件冒泡、焦點、binding——是「每個元素一個物件」，只是不放在 GameObject 裡（第 3.1 節；不放的理由見第 3.4 節〔二手〕）。Godot 沒有 ECS，`Control` 放在引擎**通用**的節點樹裡，和 3D 節點同一種物件——對到 ECS 引擎就是實體。(甲) 的「元素只是資料、狀態以文件為單位」四家都沒有 | 第 3.1、3.3 節 |
| 4 | 進 ECS 的部分照 Bevy：根是實體、`UiTargetCamera`、時點、Extract | 照舊成立，和節點模型無關；(乙) 也這樣做 | — |

**(甲) 剩下的理由只有一條：現在已經做好、改 (乙) 要花工時。** 這是成本，不是設計理由；成本在第 7 節逐項列。

---

## 5. (乙) 的膠水逐項估量

估法：照 GYO 現有程式的寫法與 Kernel 已有的機制（`ChildOf`／`Children` 連帶刪除、`Changed`／`Added`、observer、`Commands`），每項列「(乙) 要什麼、別家怎麼做、GYO 怎麼做、多少」。行數是新程式的粗估，工時含測試。

### 5.1 熱重載與 Editor 改檔的同步

- **別家**：Bevy 執行期整份 despawn 再 spawn，實體 id 全換，註解寫「很重，但不這樣實體會留下來或關係壞掉」（`world_asset_spawner.rs:365-372`）。Godot 的 Editor 整棵子樹重建再接回作者的改動（`editor_node.cpp:7680-7716`）；只有「Editor 連著執行中的遊戲」的 live edit 才照 NodePath 逐節點改（`scene_debugger.cpp:968-1029`），那是另一條除錯用的通道。UI Toolkit 的 Live Reload 也是重建〔二手〕。
- **GYO 現在**：已經是整份重建（`UiRuntime` 換新、焦點丟，H7）。
- **(乙) 的做法**：照 Bevy——文件素材換了（`world_asset` 的 `AssetModified`，`AssetModified.hpp`；或 `UiRoot::document` 的 `shared_ptr` 換了）→ despawn 根底下的元素子樹、照新文件重新 spawn；焦點與編輯中的欄位**照元素 id 接回**（比現在好：現在全丟）。作者自己掛在元素實體上的元件會跟著消失，和 Bevy 相同，寫進限界。
- **不做比對差異**：比對差異要處理改父、改順序——Kernel 的 `Children` 不能重排（RC 27 (a) 點名 U），一做就要先改 Kernel。整份重建時子的順序就是 spawn 的順序（＝文件順序），不碰 RC 27。
- **量**：約 120 行、3 h。

### 5.2 `focus_order`／`default_focus` 從 id 找實體

- **別家**：Godot 用 NodePath `get_node_or_null`（`control.cpp:3187-3194`）；Bevy 用 `TabIndex` 元件、沿 `Children` 收集（`tab_navigation.rs:334-372`）。
- **(乙) 的做法**：spawn 時在根上建一張 `id → 實體` 的表（文件驗證過 id 在畫布內唯一；清單樣板裡的元素同 id，但樣板禁止可互動元素，不會出現在 `focus_order`，`UiValidation.cpp:334-336`）。焦點存實體（同 Bevy／Godot）；`focus_order` 照舊是資料，執行時查表。
- **量**：約 60 行、1.5 h。

### 5.3 binding 寫進節點

- **別家**：Bevy 沒有內建 binding，作者自己寫元件（`SliderValue` 是 immutable、整個換掉，`slider.rs:129-133`）；feathers 用 `Changed<SliderValue>` 的 System 走子孫改外觀（`bevy_feathers/src/controls/slider.rs:323-370`）。Unity 6 是逐元素 binding〔二手〕。
- **(乙) 的做法**：binding 照舊是根上的 `UiBindings` 表（資料契約不變）。一個 System 每幀（或 `Changed<UiBindings>` 時）走根的子樹，把每個元素讀的值解好寫進該實體的一個衍生元件（現在的 `ResolveElementReads`，`UiRuntime.cpp:413-476`，原樣當純函式用）。解不出來的元素標成略過（`UiFrame::skipped` 的語意不變）。
- **量**：約 120 行、3 h。

### 5.4 `fixed_step_list` 依長度生滅樣板

- **別家**：Bevy 沒有內建，作者整批清掉重生（`log_diagnostics.rs:197`）。Godot 對大量同質項目刻意不用節點（`ItemList`、`Tree`）。UI Toolkit 的 `ListView` 虛擬化回收〔二手〕。
- **(乙) 的做法**：清單元素下放一個內部的「項目容器」實體（讓項目永遠排在清單自己的子元素之前，保持現在的繪製順序，`UiRuntime.cpp:517-528`，不必重排）；每列一個項目實體、底下是樣板展開的實體。長度變了只在尾端加減（第 i 列永遠是第 i 個），不重排、不碰 RC 27。
- **為什麼不學 Godot 的 `ItemList`**：背包（I4-ui）要的正是「每一列能被指、能拖、能放」（#474 第 9.3 節），Godot 的項目做不到這些（沒有 `mouse_filter`、焦點）。GYO 的清單有 `max_items` 上限、目前最大的文件是 `assets/object_fps_pvp/ui/pvp_game.json`：7 張畫布共 44 個元素、樣板 3 個（一次只有一張畫布在畫面上），背包一頁幾十列，實體數在數百以內。出現上千列的清單時再比 Godot 的作法（第 10 節的 RC）。
- **量**：約 150 行、4 h。

### 5.5 裁切沿階層傳

- **別家**：Bevy `update_clipping_system` 從根遞迴，寫進每個實體的 `CalculatedClip`（`clipping.rs:23-50`、`:111-145`）；Godot 每個 `Control` 的 `clip_contents`。
- **(乙) 的做法**：layout System 從根前序走 `Children`，和現在的走訪同一個式子（`Intersection(parentClip, design)`，`UiRuntime.cpp:501`），結果寫進實體的 `UiComputedNode{bounds, clip, order}`。
- **量**：併在 layout System 裡，約 0.5 h。

### 5.6 排字快取

- **別家**：Bevy、Godot 都是每個元素一份（`text.rs:133`、`label.h:53-64`）；字形圖集以內容為鍵。
- **(乙) 的做法**：先**不改**——`UiText` 以內容為鍵的快取對任何節點模型都成立。UI-RC2（排字太慢時改成以元素為鍵）在 (乙) 下自然變成「每個文字實體一個 `TextLayout` 元件」，照 Bevy。
- **量**：0。

### 5.7 layout、繪製清單、互動

- **layout**：走 `Children` 前序算 rect、`fit`、裁切；#472 的 `visible`、位置 binding、`fit_content` 搬進同一個 System（`ResolveDesignRect`、`FitDesignCanvas`、`AlignUiText` 原樣用）。約 200 行、5 h（不含 #472 的搬移，見第 6.3 節）。
- **繪製清單**：照實體的順序產出每個根的 `UiDrawList`，寫進 `UiRootState::drawList`——**`ui_render` 不動**。`ComposeElement`（`UiRuntime.cpp:792` 起）原樣用。約 150 行、4 h。
- **互動**：焦點、Tab、按鈕、滑桿、文字框、`cancel_action` 從 `UiRuntime::Update`（`UiRuntime.cpp:1142-1332`）改成讀寫實體上的元件；`ApplyTextInput`、`QuantizeSlider`、`CaretFromPointer` 原樣用。Design Invariants UI-4、UI-5 的行為不變。約 350 行、10 h。

### 5.8 實體數與決定性

- UI 在 Frame World（`ClientWorld.cpp:4205-4208`），不是 Sim；UI 的元件都 `kInSummary = false`（`UiRoot.hpp:37`）。(乙) 的元素實體不進摘要、不碰回滾。
- 實體編號單調、2^32（EI-2）：清單每次變長消耗編號，一秒換 60 次、每次 100 個也要 8 天才用 1%，量級無虞。
- `transform` 的傳播只從有 `Transform` 的根開始（`engine/modules/transform/src/TransformModule.cpp:56`）；UI 實體沒有 `Transform`，不會被走到（同 Bevy 的 `UiTransform` 和 `Transform` 分開）。

### 5.9 合計

| 項目 | 新程式 | 工時 |
|---|---|---|
| 5.1 生成、整份重建、焦點照 id 接回 | 120 行 | 3 h |
| 5.2 id → 實體 | 60 行 | 1.5 h |
| 5.3 binding | 120 行 | 3 h |
| 5.4 清單 | 150 行 | 4 h |
| 5.5、5.7 layout（含裁切） | 200 行 | 5.5 h |
| 5.7 繪製清單 | 150 行 | 4 h |
| 5.7 互動 | 350 行 | 10 h |
| 小計（新程式） | 約 1,150 行 | 31 h |

另外的成本在第 7 節 B（測試搬家、產品、文件、審查）。原理由 2 的「多一個同步層與五六個 System」：同步層在整份重建下不存在；System 是四個（生成與重建、binding、layout、互動）加繪製清單。

---

## 6. 影響面

### 6.1 picking #479（Q1 與依賴它的 P1、P3、P4）

| | (甲) 留著 | (乙) |
|---|---|---|
| Q1 target 的身分 | A：`{實體, part}`，part＝元素 id＋清單列的路徑 | B：只有實體，完全照 Bevy（`picking_backend.rs:212-227`） |
| Q2＝C 的 observer 那一路 | Trigger 的 target 是 UI 的根；**傳播從根開始，到不了元素**；元素只在 Message 的 `path` 裡 | 從被指的元素開始沿 `ChildOf` 走完整條路，和 2D、3D 同一條 |
| `Pickable` | 跟著每個 pick 報（元素不是實體，掛不了元件；picking 研究第 4.3 節偏離 Bevy 的第 2 點） | 照 Bevy 讀元件；`gyo.ui` 的 `pickable` 在生成時寫成元件 |
| P1（`picking` 函式庫） | 照研究頁 11 h（含 `PickPart`） | 少 `PickPart` 與路徑的組、比較：約 −1 h |
| P3（UI backend） | 8 h：`UiEvaluatedElement` 加父索引、回所有命中、路徑 | 約 5 h：照 Bevy `ui_picking` 走實體的 `UiComputedNode`；**等 (乙) 合併** |
| P4（一般畫面走 picking） | 12 h：`world_ui` 把 picking 翻成 `UiPointerInput` 給 `UiRuntime` | 約 9 h：互動的 System 直接收 target 是元素實體的事件，沒有翻譯層；第 6.4.3 節的測試影響隨 (乙) 的測試搬家一起重算 |
| P2、P5、P6 | 不受影響 | 不受影響 |

### 6.2 已合併的 UI runtime

- **(甲)**：不動。
- **(乙)**：`ui` 的資料契約、版面數學、文字、繪製清單格式、`ui_render` 不動（第 2.2 節「沒有寫死的」）。`UiRuntime` 的 `Update`／`Compose`／`EvaluateLayout` 這條「走文件」的路換成 `world_ui` 的四個 System＋繪製清單（第 5 節），純函式（`ResolveElementReads`、`ResolveDesignRect`、`ComposeElement`、`ApplyTextInput`、`QuantizeSlider`）原樣留在 `ui`。`UiRoot`、`UiBindings`、`UiAction`（`action`＋元素 id＋payload 照舊，另加元素實體）的形不變，所以產品端只改三處讀 `UiRootState::runtime` 的地方與診斷的 `HitAt`（第 2.3 節）。
- 工具的預覽（`ComposePreview`、`EvaluatePreviewLayout`，現在只有測試在用）：(乙) 下照 Godot 的 Editor（實例化真的節點）用一個帶 `world_ui` 的小 World 預覽，不再留第二條走文件的路——兩條路就是第 3.2 節第 1 點 Bevy 拿掉的形。

### 6.3 卡 2 #472（`gyo.ui` v4、`EvaluateLayout` 多傳 `UiText&`、`fit_content`）

- **存儲（v4 的鍵、codec、驗證、golden）**：三個選項都不受影響。
- **排版（`visible`、位置的 binding、`fit_content`、換行）**：(甲)、C 不受影響。(乙) 下這些規則照搬進 layout System；`EvaluateLayout(…, UiText&)` 這個簽名會隨 `UiRuntime::EvaluateLayout` 一起退場（量字仍經 `UiText`）。搬移約 4 h，算在 B 裡。
- **建議**：#472 照現在的設計做完、合併（穩定版本先，`stable-version-first`），(乙) 從合併後的 `gyo2` 開始。#472 不必改。

### 6.4 I4-ui #474

- **第一段**（頁、Tab、tooltip 的純函式、存檔操作）：三個選項都不受影響。
- **第二段**（拖放、hover、倉庫頁拖放）：前置本來就是 P1、Kernel 傳播卡、P2、P3。(乙) 下 P3 還要等 (乙)；I4-ui 讀「哪一格」從 `path` 裡的 `listItem` 改成讀列實體上的元件（同一個資訊，寫法不同），工時不變。

---

## 7. 給使用者的選項

三個選項都不改 `gyo.ui`；layout 都照 RectTransform、不用 taffy。

### A　留 (甲)：一份文件一個實體，元素只是資料

- **機制**：照現狀。只改 `ui.zh-Hant.md` 第 3.1 節的理由與 UI-RC1（第 10 節的 A 版文字）。picking Q1 用 A（實體＋part 路徑）。
- **取捨**：現在零工時、在跑的卡都不受影響。代價是：UI 元素拿不到元件、observer、`ChildOf` 階層；Q2＝C 的 Trigger 在 UI 只能從根傳；`Pickable`、焦點、命中都要以「id＋清單列」另做一套身分（picking 研究第 4.3 節的兩處偏離 Bevy）；四家都沒有這個形（第 3.3 節）。而且 **UI-RC1 的第二個條件「要在單一 UI 元素上掛作者元件的點名需求」，在 Q2＝C 定案時其實已經出現**（使用者要的是沿 `ChildOf` 傳到被指的東西）——留 (甲) 等於知道條件成立、先不換。照 `gyo2-mechanism-not-conservative`，之後在它上面蓋的 picking、I4-ui、商人、倉庫都會用「id＋路徑」的寫法，越晚換越貴。
- **別家**：沒有對應（第 3.3 節）。最近的是 Godot `ItemList` 的「一個 Control 自己管項目」，但那只用於大量同質項目。
- **工時**：文件 1 h；picking 照研究頁 46 h。
- **影響的卡**：無。

### B　改 (乙)：載入後每個元素一個實體（推薦）

- **機制**：`world_ui` 在文件讀好、畫布啟用時，把畫布的元素照文件順序 spawn 成實體，`ChildOf` 接成樹、根是 `UiRoot` 那個實體；清單在內部容器下照長度加減列實體。每個元素實體帶：它的元素資料（從文件複製，作者可以讀、可以整個換掉——同 Bevy 的 immutable `SliderValue` 換值）、解好的 binding 值、`UiComputedNode{bounds, clip, order}`。四個 System：生成與整份重建（熱重載時照 Bevy 整份 despawn 再 spawn，焦點與編輯中的欄位照 id 接回）、binding、layout（含裁切與 #472 的規則）、互動（焦點存實體）；再加繪製清單（寫進 `UiRootState::drawList`，`ui_render` 不動）。picking Q1 用 B。
- **取捨**：
  - 得到：每個元素有身分——picking 的 target、Trigger 沿 `ChildOf` 從元素開始傳、作者在單一按鈕上掛元件（`Pickable`、自己的標記）、用全域 observer 篩 `Target()` 收它的事件（Kernel 沒有盯著某個實體的 observer，修訂 1）、焦點與命中直接用實體；`id＋路徑` 的第二套身分不需要；和 Bevy、Godot、uGUI 的 runtime 形一致。
  - 付出：約 60 h（下表）；`UiRuntime` 那條「走文件」的路退場，37 個直接呼叫它的測試案搬到 World 上（判定不變，只換寫法）；突變的 `find` 要跟著改。
  - **不做比對差異的同步層**：熱重載整份重建（Bevy、Godot Editor、UI Toolkit 都這樣），所以沒有「文件 ↔ 實體」的長期同步；子的順序＝spawn 的順序，不碰 Kernel RC 27。作者掛在元素實體上的東西在熱重載時會消失（同 Bevy），寫進限界。
  - **偏離 Bevy 的地方**：layout 用 RectTransform 不用 taffy（資料契約定的，膠水 0：layout System 直接讀元件，正是 Bevy 拿掉 `UiSurface` 後的做法）；binding 是 GYO 的資料契約（Bevy 沒有；一個 System，約 120 行）；`focus_order` 是文件的 id 陣列、不是 `TabIndex` 元件（查表，約 60 行）。
- **別家**：Bevy（`layout/mod.rs:160-161`、`layout_tree.rs:107-118`、`picking_backend.rs:155-227`、`events.rs:121-157`、`bevy_input_focus/src/lib.rs:119-130`、`world_asset_spawner.rs:365-372`）；Godot（`packed_scene.cpp:273-665`、`viewport.cpp:1772-1800`、`viewport.h:385`、`editor_node.cpp:7680-7716`）；uGUI、UI Toolkit〔二手〕。
- **工時**：

  | 項目 | 工時 |
  |---|---|
  | 新程式（第 5.9 節） | 31 h |
  | 測試搬家（`RuntimeTests` 17、`TextFieldTests` 10、`TextPlacementTests` 10 案與版面 golden，改走 World；判定不變） | 10 h |
  | 突變：`find` 改指新位置、照 D184 重跑受影響的 | 4 h |
  | #472 的排版規則搬進 layout System | 4 h |
  | 產品：讀 `UiRootState::runtime` 的三處、診斷 `HitAt` | 2 h |
  | 文件（`ui.zh-Hant.md` 第 3、4.5、4.6、5 節與 RC）、宣告、設計審查與純淨 Code Review 的處置 | 9 h |
  | 合計 | **約 60 h**（範圍 50～70 h） |
  | picking 省下（P1 −1、P3 −3、P4 −3） | −7 h |
  | 淨增（對 A） | **約 53 h** |

- **影響的卡**：#479 的 P3、P4 改寫並等 B；#472 不必改，B 在它合併後開始；#474 第二段晚開始（第 9 節）。

### C　混合：文件與 `UiRuntime` 照舊是真相，元素實體當鏡像

- **機制**：(甲) 不動；`world_ui` 另外替每個排到的元素（含清單列）維護一個實體，`ChildOf` 照文件樹，帶 `UiElement{root, id, listItem}` 與每幀從 `EvaluateLayout` 抄來的 `bounds／clip／order`。picking 的 target 用這些實體、Trigger 從元素傳；按鈕、滑桿、焦點的行為仍在 `UiRuntime`，picking 的事件照研究頁 P4 翻回 `id＋listItem` 給它。
- **取捨**：工時小、picking 的 target 與傳播有了。但它就是第 3.2 節第 1 點 Bevy 拿掉的形——「實體樹＋另一棵要保持同步的樹」，Bevy 的說明原文說那「長期是 bug 的來源」。兩棵樹的身分要每幀對齊（元素被略過、`visible` 變 false、清單變短、畫布換掉、熱重載）；作者在鏡像實體上改東西不會影響 UI（真相在文件與 `UiRuntime`），和 Bevy 的使用者預期相反。之後若要走到 B，鏡像的同步碼大半丟掉。
- **別家**：Bevy 舊版的 `UiSurface`（`entity_to_taffy`，598 行，已拿掉，`2e26874eb`）是反向的同一種形；沒有一家用「文件為真、實體為鏡像」。
- **工時**：約 16 h（鏡像的生成與對齊 8 h、查表與 API 3 h、測試 3 h、文件 2 h）；picking P3 −2 h、P4 不變。淨增約 14 h。
- **影響的卡**：#479 的 P3 等 C；#472、#474 第一段不受影響。

---

## 8. 推薦：B

1. **前提換了以後，(甲) 沒有設計上的理由**：理由 1 不成立、理由 3 反過來支持「每個元素一個物件」、理由 4 和節點模型無關；剩下的只有工時（第 4 節）。
2. **使用者已經定的 Q2＝C 需要它**：Trigger 沿 `ChildOf` 傳播是為了「掛在父上收得到子孫」（HANDOFF `-1210-479-q2-c-and-kernel-propagation`），(甲) 下 UI 這一段只到根，等於 UI 拿不到使用者要的那一半。
3. **四家的 runtime 形都是 B**（第 3.3 節），Bevy 是主參考；B 的偏離只有 layout 演算法與 binding，都是資料契約定的、膠水小。
4. **C 是 Bevy 自己拿掉的形**，工時小是借來的。
5. **時機**：現在 UI 只有大廳、選單、暫停、遊戲中的少數畫面（五份文件、共約 110 個元素），I4-ui、商人、倉庫還沒蓋上去；照 `gyo2-mechanism-not-conservative`，這是最便宜的一次。

**不推薦 A 的理由不是「A 錯」，而是它把已經成立的 UI-RC1 往後推**；如果使用者判斷 I4-ui 的時程比 UI 的身分重要，A 是可以接受的選擇，但 UI-RC1 要照第 10 節改寫成「已成立、排在某批之後換」，不能維持「沒有點名需求」的寫法。

---

## 9. B 的分批與排程（推薦 B 時）

| 批 | 內容 | 上段／下段 | 模型／檔位（實作、審查） | 估時 |
|---|---|---|---|---|
| B1 | 生成與整份重建、id 表、binding、清單、layout（含裁切、#472 的規則）、繪製清單；`ui_render` 不動；舊的走文件路徑暫留給互動用 | 上段（公開介面、Design Invariants） | Opus／high；純淨 Code Review（機制級，Fable／high） | 約 30 h |
| B2 | 互動搬到實體（焦點存實體、Tab 查表、按鈕、滑桿、文字框、`cancel_action`），`UiRuntime` 的走文件路徑退場；測試搬家、突變、產品三處 | 上段 | Opus／high；純淨 Code Review（Fable／high） | 約 30 h |

- 兩批同一條功能線、可以同一個 PR（`fewer-prs`）；B1 單獨合併也成立（畫面由實體畫、互動暫由舊路處理，同一份文件兩邊的身分都是 id，過渡期一批）。
- **先後**：#472 合併 → B1 → B2；B 與 picking P1、Kernel 傳播卡**並行**（B 只碰 `ui`／`world_ui`，P1 是新的函式庫，Kernel 卡碰 `engine/ecs`）。P3 在 B2 與 P2 都合併後開始；之後 P4。
- **對 I4-ui 第二段的影響**：第二段等 P3。A 時 P3 等「Kernel 傳播卡＋P2（9 h）」；B 時還要等 B（約 60 h）。B 比「Kernel 傳播卡＋P2」長多少，I4-ui 第二段就晚多少——Kernel 傳播卡的工時本卡不知道（另一張卡在估），請主會話對照。
- **停止條件**（宣告再細寫）：任一批超過估時 1.5 倍；或發現要改 Kernel（RC 27 的重排、或 `ChildOf` 以外的關係）；或互動的行為（UI-4、UI-5、焦點的判定）要改判定才能過——停下回報。

---

## 10. `ui.zh-Hant.md` 要改的文字（提案；本卡不改該檔）

### 10.1 UI-RC1：要照新前提重寫

現行（191 行）：「Editor 的 `gyo.ui` 不再是 Editor↔Runtime 的資料形式、或出現要在單一 UI 元素上掛作者元件的點名需求時，重比第 3.1 節的 (乙)。」

- 第一個條件建立在「存儲格式決定 runtime 結構」上，新前提下不成立，**拿掉**。
- 第二個條件在 Q2＝C 定案時已經出現（第 7 節 A）。

**選 B 時**：UI-RC1 改成「已換」，新的 RC：

> **UI-RC1**（節點模型）：〔`v8-research-ui-node-model`〕元素是實體（第 3.1 節 (乙)）。出現上千列、只需要選取的清單（Godot `ItemList` 的情境，`scene/gui/item_list.h:124`），或熱重載要保留作者掛在元素上的東西的點名需求時，重比「清單項目不做成實體」與「比對差異的重載」（後者先過 Kernel RC 27）。

**選 A 時**：

> **UI-RC1**（節點模型）：〔`v8-research-ui-node-model`〕(甲) 的已知缺口：事件沿 `ChildOf` 的傳播在 UI 只到根（picking Q2＝C 的 UI 段）、作者不能在單一元素上掛元件。這個條件已經成立（2026-12-10），使用者選擇先不換；排在〔某批〕之後重比 (乙)。

### 10.2 第 3.1 節

**選 B 時**，換成：

> ### 3.1 節點模型：每個元素一個實體（`v8-research-ui-node-model`，使用者〔日期〕選 B）
>
> 存儲格式和 runtime 結構分開看：`gyo.ui` 是 Editor↔Runtime 的資料契約（uGUI／Godot 型的 RectTransform），載入後每個元素一個實體、`ChildOf` 接成樹，根是 `UiRoot` 的實體。uGUI（prefab → GameObject＋`RectTransform`）、Godot（`.tscn` → `Control`）、Bevy（scene → 實體）、UI Toolkit（UXML → `VisualElement`）都是「每個元素一個 runtime 物件」。layout 照資料契約用 RectTransform，layout System 直接讀元件（Bevy 拿掉 `UiSurface` 後的做法，`2e26874eb`）；熱重載整份重建（Bevy `world_asset_spawner.rs:365-372`），焦點照元素 id 接回。比過的 (甲) 文件樹與「鏡像」見研究頁第 7 節。

並刪掉第 3 節表「節點模型」列的「卡片照 L17 判，第 3.1 節」與「動作」列的「文件樹沒有逐節點的實體」；`Interaction` 的引用換成 picking、`UiSystems::Focus` 註明「label 還在、`focus.rs` 已刪」（第 3.2 節第 2 點）。

**選 A 時**，理由 1、3 換成：

> 1. **成本**：(乙) 約 60 h（研究頁第 7 節 B），要搬 37 個測試案、改 picking 的 P3、P4。使用者〔日期〕選擇先不換。
> 2. 〔刪除原理由 1 與原理由 3：存儲格式不決定 runtime 結構；四家的 runtime 都是每個元素一個物件，研究頁第 3、4 節〕

代價段補一句：「Q2＝C 的 Trigger 在 UI 只從根傳播；UI-RC1 已成立。」

不論選哪一個，第 3 節表引的 Bevy 項目（`Interaction` 已刪、`UiSystems::Focus` 已空）都要更新——這是現行文件的錯，和選項無關。

---

## 11. 沒查到、未確認的

- Bevy 新的 BSN（`bevy_scene`）對已生成實體的重載：沒找到處理（`spawn.rs:589-620`、`:700-718` 只處理等待中的實體；`.bsn` 格式還沒提供，`lib.rs:886-888`）。第 5.1 節以 `bevy_world_serialization` 的整份重建為準。
- Godot 遊戲端「已 instantiate 的節點跟著場景檔重建」：沒找到（只有 Resource 的 `reload_from_file`）；Editor 端的重建與 live edit 有讀到。
- Unity 全部是公開文件與論壇（第 3.4 節）；uGUI 的 `CanvasUpdateRegistry` 只讀到成員名、沒有行號；UI Toolkit 不進 GameObject 的 2019 年部落格只讀到搜尋摘要。沒有下載 UnityCsReference。
- 第 5、7 節的行數與工時是照現有程式粗估，沒有寫出原型；B 的 37 個測試案「判定不變」是讀測試的判斷，沒有實際搬過。
- Kernel 傳播卡的工時本卡不知道，第 9 節對 I4-ui 的影響請主會話對照。
