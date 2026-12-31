<!-- batch: old-architecture-target-v2 -->
# 事前宣告：UI 元素載入後每個一個實體（`v8-arch-gyo2-ui-node-entities`）

更新：2026-12-10（修訂 2：拆兩個 PR——PR-1＝B1＋B2、PR-2＝B3～B5，第 6 節、第 8.4 節、第 10～12 節；B2 加 PR-1 審查的處置 2 h，約 78 → 80 h；使用者「#482 選 B」，主會話轉交，HANDOFF `v8-arch-gyo2-1210-482-split-two-prs-b`。同日 B1 實作時的兩處修正記在第 3.2、3.4 節）；2026-12-10（修訂 1：外觀預設值放資料——新增第 3.9 節、UI-11、B4 批，舊 B4 改 B5，約 66 → 78 h；照使用者 2026-12-10「選 B」的「預設值放在資料、Engine 帶預設資料檔」適用所有 Module，HANDOFF `v8-arch-gyo2-1210-defaults-in-data-all-modules`，批次表〈每批的設計審查〉第 6 項）；2026-12-10（新頁）。Owner：UI（GYO2 主會話開出的研究卡接著寫）。**狀態：動工前已核准（使用者「核准」，HANDOFF `v8-arch-gyo2-1210-approve-482-start`），B1 實作中**。作者 Opus 5.5／high。上段：`GYO::Ui`／`GYO::WorldUi` 的公開型別、Design Invariants、節點模型（Architecture 的判斷）。

- 決定：使用者 2026-12-10「選 B，我順便問一下，這樣做有什麼好處？」（side chat 轉交主會話、主會話核對 transcript；HANDOFF `v8-arch-gyo2-1210-482-ui-node-model-b`）。B＝[研究頁](research/ui-node-model-research.zh-Hant.md)第 7 節的 B。picking #479 的 Q1 跟著定 B。
- 讀的程式：`gyo2` `6d6d0f550`（修訂 1 加讀 `f5c53c4c6` 的 `UiRuntime.cpp`、`UiTextEllipsis.cpp` 與 #479 分支 `316d4ed13` 研究頁第 4.6 節）；#472（卡 2，未合併）分支 head `56398972a`；#481（Kernel 傳播研究，未定）研究頁修訂 0；#479 研究頁修訂 4。
- **動工的前提**：#472 合併到 `gyo2`（第 10 節）。本宣告的工時與測試清單照「#472 已合併」寫。

---

## 0. 用遊戲講（只是例子，不是理由）

背包頁打開時，`world_ui` 把它的畫布照 `gyo.ui` 生成一棵實體：根是作者的 `UiRoot` 實體，底下「左欄」「左欄的清單」「第 1～20 列」「每列的圖示與名字」「丟棄按鈕」各是一個實體，`ChildOf` 接起來。玩家按 Tab，焦點是「丟棄按鈕」那個實體；作者想讓丟棄按鈕發音效，就在 `UiNode` 加進來時（`Add<UiNode>` 的 observer）照 id 找到它、掛上自己的標記元件，再寫一個 observer 收按鈕的事件、用 `Target()` 篩有標記的。改了 `inventory.json` 存檔，畫面整份重建，焦點仍在「丟棄按鈕」（照 id 接回），作者的標記由同一個 observer 重新掛上。

理由是機制本身（研究頁第 4、8 節）：載入後的結構和存儲格式分開，四家的 runtime 都是每個元素一個物件；元素有身分，picking 的 target、`ChildOf` 的傳播、作者的元件才落得下去。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 節點模型選 B：載入後每個元素一個實體 | 使用者（`-1210-482-ui-node-model-b`） | 整份 |
| `gyo.ui` 不改；排版照 RectTransform、不用 taffy | 使用者（研究前提 `-1210-ui-node-model-research`）；總宣告第 3.2、6.6 節 | 第 3 節；版本不升 |
| 熱重載整份重建、焦點照元素 id 接回；`ui_render` 不動 | 研究頁 B 的機制（使用者選 B 時一起定） | 第 3.5 節、UI-7 不變 |
| picking Q1＝B：target 只剩實體、`Pickable` 讀元件、`PickPart` 拿掉；P3 等本份與 P2 | 使用者（同上） | 第 10 節 |
| picking Q2＝C：Message＋Trigger 沿 `ChildOf` 傳播；Kernel 補傳播 | 使用者（`-1210-479-q2-c-and-kernel-propagation`） | 第 10 節：元素層的傳播靠 #481＋picking |
| Kernel 的 observer 是**全域**的，沒有盯著某個實體的 observer；#481 把它列為缺口、不收 | 現況（`Registry.hpp:284-307`）；#481 研究頁第 5.3 節（未定） | 第 3.7 節：作者在單一元素上的寫法是「標記元件＋全域 observer 篩 `Target()`」 |
| Kernel 的 `Children` 不能重排（RC 27 (a) 點名 U） | 使用者核准（`v8-arch-gyo2-kernel-relationship-general`） | 第 3.2、3.4 節：順序只靠 spawn 的順序 |
| `Spawn` 當場配發 id、同步點照 id 排序生成（`Params.hpp:648-651`） | Kernel 現況 | 第 3.2 節：前序 spawn ＝ `Children` 的順序＝文件順序 |
| UI 在 Frame World、不進摘要 | 現況（`ClientWorld.cpp:4205-4208`、`UiRoot.hpp:37`） | 第 3.1 節：新元件都 `kInSummary = false` |
| #472 給 I4-ui 的承諾：寫內容 binding 後同一幀讀得到 tooltip 的實際大小 | #472 動工前核准（I4-ui 修訂 9 依賴它） | 第 3.6 節：同一幀的版面查詢 |
| Engine 只提供機制；預設方便、不綁作者（AGENTS §1-1、§1-10）；誤用不加守衛（§3） | AGENTS | 第 3.7 節；第 8.3 節刪掉的 misuse 測試 |
| 預設值放在資料：作者可能想換的規則值與外觀值寫在資料檔，Engine 附預設資料檔（建置時嵌入），作者用資產 id 換、逐欄覆蓋；程式碼不寫這些數字；演算法內部常數不算；已合併的寫死值下次動到該 Module 時搬 | 使用者（`-1210-479-q5-a-defaults-in-data`、`-1210-defaults-in-data-all-modules`）；批次表〈每批的設計審查〉第 6 項 | 第 3.9 節、UI-11、B4 |
| 驗收主要看 CI；測試保護機制、分層 | 使用者（`ci-is-primary-standard`、`tests-protect-mechanism-by-layer`） | 第 8 節 |

---

## 2. 參考實作（細節在研究頁第 3 節）

| 項目 | Bevy（主參考，`6a911653f`） | 第二家 | 本份 |
|---|---|---|---|
| 元素＝實體、`ChildOf` 樹、根＝沒有 `ChildOf` 的節點 | `crates/bevy_ui/src/layout/mod.rs:160-161` | Godot：`.tscn` → 每筆一個 `Control`（`scene/resources/packed_scene.cpp:273-281`、`:619`） | 同；根是作者的 `UiRoot` 實體 |
| layout 直接讀元件、沒有第二棵樹 | `layout/layout_tree.rs:107-118`；拿掉 `UiSurface`（`2e26874eb`） | Godot：每個 `Control` 自己算（`control.cpp:2265-2273`） | layout System 讀元件，演算法是 RectTransform |
| 裁切沿階層寫進元件 | `layout/clipping.rs:23-50`、`:111-145` | Godot `clip_contents`（`viewport.cpp:1876`） | `UiComputedNode::clip` |
| 焦點存實體；Tab 走實體 | `bevy_input_focus/src/lib.rs:119-130`、`tab_navigation.rs:334-372` | Godot `gui.key_focus` 是 `Control*`（`viewport.h:385`）；`focus_next` 用 NodePath 找（`control.cpp:3187-3194`） | 焦點存實體；`focus_order` 是 id 陣列，查根上的表（同 Godot 的 NodePath） |
| 資產被改 | `bevy_world_serialization/src/world_asset_spawner.rs:365-372` 整份 despawn 再 spawn | Godot Editor 整棵子樹重建（`editor/editor_node.cpp:7680-7716`）；UI Toolkit Live Reload「recreates the entire UI」〔二手〕 | 同 Bevy；焦點與編輯照 id 接回（Bevy 不接，UI Toolkit 要作者自己存） |
| 依長度生滅 | 沒有內建；作者 `despawn_related::<Children>()` 再生（`examples/diagnostics/log_diagnostics.rs:197`） | Godot `ItemList` 不用節點（`scene/gui/item_list.h:124`） | 清單的項目容器下尾端加減（第 3.4 節） |
| 排字快取 | 每個實體一份（`bevy_text/src/text.rs:133`） | Godot 每個 `Label` 一份（`label.h:53-64`） | **偏離**：照舊以內容為鍵的共用快取（`UiText`），UI-RC2 寫換的條件 |
| binding | 沒有 | Unity 6 逐元素 binding〔二手〕 | **偏離**：根上的 `UiBindings`（資料契約），一個 System 解進元素實體 |
| 外觀的預設值 | 寫在程式：`TextCursorStyle` 的 `Default`（`bevy_text/src/cursor.rs:32-40`），逐實體換元件 | Godot：預設主題寫在程式（`scene/theme/default_theme.cpp:107`、`:425-434`）；整個專案換一份主題檔（`gui/theme/custom`，`scene/theme/theme_db.cpp:57`），主題沒寫的項目退回預設主題；逐節點的 `theme` 往上找（`scene/theme/theme_owner.cpp:130`） | **偏離兩家的「預設寫在程式」**（使用者的規則）：預設寫在 Engine 的資料檔；換的方式同 Godot 的專案主題——整個 World 換一份、逐欄覆蓋。逐根／逐元素覆蓋不做（UI-RC4） |

偏離與膠水：layout 演算法（資料契約定的，膠水 0）；binding（約 120 行）；`focus_order` 查表（約 60 行）；排字快取不動（膠水 0）；外觀預設值的資料檔（讀檔與逐欄覆蓋約 150 行，第 3.9 節）。

---

## 3. 設計（Contract）

### 3.1 元件與 Resource（`ui` 的公開標頭，同 `UiRoot.hpp`；`world_ui` 登記）

| 名字 | 種類 | 誰寫 | 內容 |
|---|---|---|---|
| `UiRoot`、`UiBindings` | 元件（作者寫） | 作者 | **不變** |
| `UiNode` | 元件 | `world_ui`（生成時）；作者可以整個換掉 | 這個元素的根實體、元素資料（文件的 `UiElement` 複製，不含子元素與樣板）、清單列（清單項目裡的元素才有）。id 是 `element.id`。對應 Bevy `Node` |
| `UiNodeReads` | 元件（衍生） | layout System（B2 審查後由 binding System 併入，第 3.6 節） | 解好的 binding 值（現在的 `ElementReads`，`UiRuntime.cpp:405-411`）；排進版面的元素才寫，解不出的元素列在 `UiRootState::skipped` |
| `UiComputedNode` | 元件（衍生） | layout System | `bounds`、`clip`（視區像素）、`order`（繪製順序）、`shown`（這一幀有排到：沒被略過、沒被 `visible` 藏起）。對應 Bevy `ComputedNode`＋`CalculatedClip`＋`ComputedStackIndex` |
| `UiListItems` | 元件（標記） | `world_ui` | 清單元素下的內部容器（第 3.4 節） |
| `UiListRow` | 元件 | `world_ui` | 清單的一列（容器的子）：列號。B1 實作時加——列不是文件的元素、沒有 `UiNode`；樣板展開的元素的 `UiNode::listItem` 是同一個列號 |
| `UiEditing` | 元件 | 互動 System | 正在編輯的文字框上：編輯中的文字、游標、選取、組字（現在的 `TextEdit`，`UiRuntime.cpp:606-628`） |
| `UiRootState` | 元件（衍生，**改**） | `world_ui` | 拿掉 `runtime`；加 `shown`（文件讀好、畫布已生成、這一幀畫了）、`nodes`（id → 實體的表，第 3.3 節）、`spawnedDocument`／`spawnedCanvas`（現在的元素是照哪份文件、哪個畫布生的；B1 實作時加，判斷要不要重生）、`focused`／`captured`／`pressed`（實體）；`drawList`、`camera`、`viewport`、`failure`、`skipped`、`textures`、`editArea` 照舊 |
| `UiAction` | `Message`（**改**） | 互動 System | 照舊 `root`、`action`、`element`（id）、`payload`；加 `node`（元素實體） |

都 `kInSummary = false`（UI 不是決定的狀態，`UiRoot.hpp:9-10` 的理由）。

### 3.2 生成（`SpawnUiNodes`，`PreUpdate`，`UiSet` 內、`UpdateUi` 之前）

- 每個 `UiRoot`：文件讀好、驗證過（UI-3）、畫布已定 → 照文件順序**前序** spawn 畫布的元素，每個帶 `UiNode` 與 `ChildOf{父}`；畫布最上層的元素 `ChildOf{根}`。同一個 System 內 `Spawn::New` 當場拿到 id，所以父先 spawn、子帶父的 id；同步點照 id 生成，`Children` 的順序就是文件順序。
- **實作時的修正（B1，2026-12-10）**：生成改用 `ExclusiveWorld` 的即時 spawn（System 名 `SyncUiNodes`，掛兩處：`UpdateUi` 之前、`ResolveUiNodes` 之前）。原因：GYO 的 stage 內沒有同步點（`ScheduleOptions::syncPoints` 沒有 Module 在用，預設骨架只有 stage 結束），延遲的 `Spawn` 要到 stage 結束才出現——清單在 `Update` 變長時，`PostUpdate` 的 layout 看不到新列，畫面會晚一幀（第 9 節第 6 條）；文件剛讀好的那一幀，`UpdateUi` 也看不到元素。即時 spawn 每一筆當場套用，父先活、子再指它，`Children` 照套用順序＝文件順序（`kr-order`）。Kernel 不改；Bevy 在有 `Commands` 的 System 之後自動插 `apply_deferred` 是同一件事。
- 換畫布（`UiRoot::canvas` 改了）、拿掉 `UiRoot`、換文件：despawn 根底下的元素子樹（`ChildOf` 的 `Despawn` 連帶刪除），照新畫布重生。焦點照新畫布的 `default_focus`（現在的行為）。
- 根實體不是元素（同現在的 `UiRoot` ≈ Bevy 的根節點）；根自己不帶 `UiNode`。

### 3.3 id 表與焦點

- `UiRootState::nodes`：生成時建的 `id → 實體` 表，只收畫布裡的元素（清單項目裡的元素同 id，不收；它們從清單項目的實體往下找）。`focus_order`、`default_focus` 在執行時查這張表（驗證保證可互動元素不在清單樣板裡，`UiValidation.cpp:334-336`）。
- 作者照 id 找元素實體：讀 `UiRootState::nodes`（公開的查找函式）。

### 3.4 清單（`fixed_step_list`）

- 清單元素下第一個子是 `UiListItems` 容器實體，其後才是清單自己的子元素——所以項目永遠畫在清單的子元素之前（現在的順序，`UiRuntime.cpp:517-528`）。
- 每一列一個實體（`UiListRow` 的列號，`ChildOf{容器}`），底下是樣板展開的實體（`UiNode::listItem`＝列號）。binding 的清單長度（取 `max_items` 上限）變了：只在尾端加或刪列——第 i 列永遠是第 i 個子，不重排、不碰 RC 27。
- 列的內容照舊由 `item_field` 讀清單項目；列實體不因內容改變而重生。

### 3.5 熱重載與作者掛的東西

- 文件素材被改（`UiRoot::document` 的文件換了：`AssetView` 給的 `shared_ptr` 不同，或作者換了自己持有的文件）→ 整份 despawn 再 spawn（同 Bevy `world_asset_spawner.rs:365-372`）。
- 接回：焦點照元素 id 找新實體；正在編輯的欄位若新文件裡同 id 的仍是文字框，編輯接回（UI-4：它的 binding 沒被改就接回；改了照舊丟棄）。現在是全丟（`WorldUiModule.cpp:239-263`），這是改進。
- 作者自己 insert 在元素實體上的元件**不保留**（實體換新，同 Bevy）。建議的寫法：作者用 `Add<UiNode>` 的 observer 照 id 掛自己的元件——生成與重生都會觸發，熱重載後自動回來。寫進限界。
- 不做比對差異（研究頁第 5.1 節：會碰到改父、改順序，先要 Kernel RC 27）。

### 3.6 layout、繪製清單、同一幀的查詢

- **binding System**（`ResolveUiNodes`，`PostUpdate`，`ComposeUi` 前）：根的 `UiBindings` 改了、或子樹有新實體時，走子樹把每個元素的讀值解進 `UiNodeReads`（`ResolveElementReads`，`UiRuntime.cpp:413-476`，原樣用）。
- **實作時的修正（B2 審查後，2026-12-11）**：binding System 併進 layout System——排版的走訪本來就為了量大小解一次讀值，layout System 把那一份同時寫進 `UiNodeReads`（只在改變時寫），`ResolveUiNodes` 拿掉。理由：分開時讀值解兩次（量的一份、畫的一份），作者在 `PostUpdate` 夾一個沒排序的 System 改 binding 時，會「`shown` 但讀值解不出」而在繪製時解參考空值；設計審查 B 與純淨 Code Review H3 都指出。Bevy 的 `measure_text_system`（`bevy_ui/src/widget/text.rs:286`）與 `text_system`（`:389`）讀同一個 `Text`，單一來源。主會話判 A：HANDOFF `v8-arch-gyo2-1211-482-merge-resolve-into-layout-a`（gyo2 `84514abae`）。代價：沒有相機的根不解讀值（也不畫）；`UiNodeReads` 不再帶 `failure`（略過的元素照舊列在 `UiRootState::skipped`）。
- **layout System**（`LayoutUiNodes`）：從根前序走 `Children`，算 `ResolveDesignRect`、`fit`、裁切（`Intersection(parentClip, design)`）、#472 的 `visible`、位置 binding、`fit_content`、換行，寫 `UiComputedNode`。略過的元素連子樹一起 `shown = false`，列進 `UiRootState::skipped`（語意同現在）。
- **繪製清單**（`ComposeUi` 改寫）：照 `order` 走實體，用 `ComposeElement`（`UiRuntime.cpp:792` 起，原樣用）產出每個根的 `UiDrawList` 寫進 `UiRootState::drawList`。**`ui_render` 不動**。
- **同一幀的版面查詢**（取代 `UiRuntime::EvaluateLayout`）：一個 `ui` 的函式，參數是呼叫的 System 已有的 Query 與 `UiText`，對一個根「現在」跑一次和 layout System 相同的計算，回傳 `UiLayout`（現在的型別：`UiEvaluatedElement` 加 `node` 實體）。layout System 自己也呼叫它——只有一份計算。用途：#472 承諾 I4-ui 的「同一幀讀 tooltip 的實際大小」、`world_performance_overlay` 找圖的框、`client_main.cpp` 的診斷 `HitAt`。`HitTestUiLayout`（純函式）照留。

### 3.7 互動（`UpdateUi` 改寫，`PreUpdate`）

- 照現在 `UiRuntime::Update`（`UiRuntime.cpp:1142-1332`）的順序與規則，讀寫實體上的元件與 `UiRootState`：編輯中的取消／輸入／確定、畫布的 `cancel_action`、指標命中（`HitTestUiLayout` 對上一幀的 `UiComputedNode`）、按下給焦點、按鈕、滑桿抓住與拖、文字框開始編輯與放游標、`focus_order` 的前後、滑桿的鍵盤調整、Enter。`ApplyTextInput`、`QuantizeSlider`、`CaretFromPointer` 原樣用。
- 行為不變：UI-4、UI-5、焦點與指標的現行規則（指標移過給焦點等，picking P4 才改，Q4、Q7）。
- **實作時的修正（B3，2026-12-11）**：命中用**這一幀**的版面——`InteractUiNodes` 開頭用同一幀查詢（`LayoutUiNodes`，UI-10）排一次再命中，不讀上一幀的 `UiComputedNode`。理由：`UiRuntime::Update` 是先用這一幀的 binding 排版再命中；讀上一幀時，binding 在同一幀改變（例：`visible` 由 false 變 true）的那一幀命中會差一幀，違反第 9 節停止條件 6。另外：`UiRootState` 多一個 `pointer`（指標靜止不搶焦點要記上一幀的位置）；`failure` 改在 `SyncUiNodes` 清（`UpdateUi` 在沒有生成畫布時跳過）；`spawnedDocument` 只在驗證通過時記；不再是根之後再當根時焦點回預設（舊 runtime 留著；作者端的邊界）；`UiRootState` 不拆（`ui_render` 經 Extract 讀它，拆要動 `ui_render`，停止條件 4）。dev_log B3 有逐項說明。
- **作者在單一元素上**：可以 insert 自己的元件（例：`Pickable`、自己的標記）、讀 `UiComputedNode`、換掉 `UiNode`。Kernel 沒有盯著某個實體的 observer（前提表），所以「在按鈕上掛 observer」的寫法是**標記元件＋全域 observer 用 `Target()` 篩**（#481 研究頁第 5.3 節，Bevy 自己的測試也這樣寫）。事件沿 `ChildOf` 從元素往上傳要等 #481 與 picking（第 10 節）；本份的 `UiAction` 仍是 Message。

### 3.8 退場的東西

- `UiRuntime` 類別、`UiInteractionState`（id 字串的焦點）、`UiRuntime::Update`／`Compose`／`EvaluateLayout`／`ComposePreview`／`EvaluatePreviewLayout`。純函式（版面數學、`ResolveElementReads`、`ComposeElement`、文字編輯、量化、`HitTestUiLayout`、`FitDesignCanvas`、`AlignUiText`）留在 `ui`。
- 工具的預覽（現在只有測試用 `ComposePreview`／`EvaluatePreviewLayout`）：用一個帶 `world_ui` 的小 World、binding 填 preview 值（同 Godot Editor 實例化真的節點）。不留第二條走文件的路（研究頁第 3.2 節第 1 點）。

### 3.9 外觀的預設值放進資料檔（修訂 1）

**判斷：搬，放進本份。** 規則是「已合併的寫死值，下次動到該 Module 時一起搬」；本份改寫 `ui` 的繪製（`ComposeUi`）、文字框與互動，這些值所在的程式（`UiRuntime.cpp:28-39`、`:740-770`、`:820-880`）都在本份的改動範圍裡。分開做的話，下一張卡要再改一次同一批函式的參數、再跑一次同一批繪製測試。

**搬的值**（`ui` Module 逐檔查過，`UiRuntime.cpp`、`UiTextEllipsis.cpp`；`world_ui`、`ui_render` 沒有這類值）：

| 欄位（暫名） | 現在寫在 | 值（照現在，畫出來逐像素相同） |
|---|---|---|
| `text_field.caret_width` | `kCaretWidth`（`UiRuntime.cpp:29`） | 0.08 em |
| `text_field.composition_underline` | `kUnderlineThickness`（`:28`） | 0.06 em |
| `text_field.selection_alpha` | `kSelectionAlpha`（`:31`） | 文字 alpha × 0.35 |
| `text_field.inset` | `kFieldInset`（`:39`） | 寬 × 0.04 |
| `text_field.placeholder_alpha` | `kPlaceholderAlpha`（`:34`；`gyo.ui` 沒寫 `placeholder_color` 時） | 文字 alpha × 0.6 |
| `text.color` | `kUnwrittenColor`（`:37`；沒寫 `text_color` 時） | 白 |
| `image.tint` | 同上（沒寫 `tint` 時） | 白 |
| `slider.label` | `:826-829` | 框的 (0.04, 0.08, 0.92, 0.48) |
| `slider.track`、`slider.track_min_height` | `:842-845` | 框的 (0.04, 0.72, 0.92, 0.10)；至少 2 像素 |
| `slider.thumb_width`、`slider.thumb_min_width`、`slider.thumb_height` | `:850-853` | 高 × 0.14、至少 6 像素；軌道高 × 3 |
| `text.ellipsis`、`text.ellipsis_fallback` | `kEllipsis`、`kFullStops`（`UiTextEllipsis.cpp:13-14`） | 「…」；字型沒有它時「...」（Godot `Label` 的 `ellipsis_char` 也可換，`scene/gui/label.h:198`） |

**不搬的值與理由**：
- 游標、底線「至少 1 像素」（`:751`、`:767` 的 `Max(1, round(…))`）與滑塊置中的 0.5：畫得出來的下限與幾何，不是外觀的選擇（演算法內部常數）。
- `gyo.ui` reader 給的結構性預設——`rect` 沒寫時填滿父元素、填色類沒寫時不畫、`background` 狀態往前一個取、`text_overflow` 沒寫時 `clip`（`ui.zh-Hant.md` 第 4.1 節）：它們定的是「沒寫」在格式裡的意思，換掉就是換資料契約（UI-2），不是外觀值；而且在 reader 裡套用，寫回不寫，改它要改 codec。`text.color`、`image.tint`、`placeholder_alpha` 不同：在執行期才套（`ResolveElementReads`、`ComposeElement`），reader 留空，所以搬了資料契約不變。

**怎麼讀**（照 picking #479 研究頁第 4.6 節的五點，兩邊同一種讀法）：
1. 檔：`engine/modules/world_ui/data/ui_appearance.defaults.json`（`world_ui` 擁有；和 picking 的 `world_ui/data/ui_pointer.defaults.json` 同目錄同命名）。帶 `schema`、`version`（新的資料契約，版本 1）。建置時嵌入，同 `world_performance_overlay`（`CMakeLists.txt:4-8`）。
2. 作者的：`UiOptions::appearance`（資產 id；空＝沒有），經 `world_asset` 讀。作者寫了的欄位蓋掉 Engine 的，只寫要改的。
3. Engine 那份必須寫齊；寫齊由測試查。程式裡的型別（`UiAppearance`，`ui` 的公開標頭）**沒有預設值**，只有「從資料填」一條路。
4. 作者那份有不認得的欄位、型別不對、值超出範圍（負的寬度、alpha 不在 0～1）：回 `Result` 的錯誤，說哪個檔哪個欄位，寫進 `UiAppearanceState::failure`；不偷偷退回 Engine 的值。
5. 讀好的值放進 `UiAppearance` Resource；執行中可以改（遊戲的設定選單），下一次 `ComposeUi` 用新值。`ComposeElement`、文字框的繪製、`ResolveElementReads`、省略的排字收它當參數，不自己讀檔。

**作者那份還沒讀好、或讀失敗時**：不畫任何根（同「根的文件還沒讀好」的現行處理），不先用 Engine 的值畫一段——那等於多一段備援值（picking 第 4.6 節「未確認」的同一題）。沒給作者那份時，開 World 就用 Engine 那份，第一幀照常畫。

- **實作時的修正（B4，2026-12-11）**：作者那份的載入是 `ui` 的 `UiAppearanceLoader`（資產類型 `ui_appearance`，產品給 `UiOptions::appearance` 時自己登記，同 `UiDocumentLoader`）；loader 先用同一個讀法查一遍，錯誤經 `world_asset` 回來，所以 `UiAppearanceState::failure` 是 `Asset::AssetLoadFailure`（detail 帶資產 id、路徑、欄位），另有 `ready`。沒讀好時 `UpdateUi` 也跳過（沒畫出的根不收輸入，原文只寫不畫）。重載照資產的 revision 再讀，中間作者自己改的 `UiAppearance` 留著。滑塊的縱向寫成「置中在軌道上」（`track.y − track.height × (thumb_height − 1) × 0.5`，0.5 是不搬的置中），值等於原來的 `track.y − track.height`。`LayoutUiNodes`、`ResolveUiNodeReads`、`InteractUiNodes`、`ComposeUiNodes` 的公開簽名多收 `const UiAppearance&`。dev_log B4 有逐項說明。
- **審查處置（B5，2026-12-11）**：讀法改成「解析成 patch → 套用」（`ParseUiAppearance`／`ApplyUiAppearance`／`CompleteUiAppearance`），loader 直接留 patch，不讀兩次、不再有斷言。`UiNodeReads` 的文字色與圖片 tint 留成「沒寫」、繪製時才套外觀，所以 `LayoutUiNodes`、`ResolveUiNodeReads` 不再收外觀（只剩 `InteractUiNodes` 的內縮與 `ComposeUiNodes`；P3、I4-ui 開始用這兩個簽名之前改）。沒讀好時 `LayoutUi` 也不排（`UiComputedNode.shown = false`）。重載失敗時照 Bevy 留著舊的外觀，`failure` 寫原因、`ready` 留 true（第 4 點的錯誤回報在重載這條路也做到）。字串欄拒收控制字元。dev_log B5 有處置表。

---

## 4. Design Invariants（草案；最終文字在合併前核准定稿）

| # | 條文 | 守的方式 |
|---|---|---|
| UI-1 | 不變（`ui` 不依賴 `render`、`input`、`window`、Plugin、SDL；`world_ui` 不依賴 `render`；`ui_render` 不依賴 `input`、`window`） | 照舊 |
| UI-2 | 不變（資料契約） | 照舊 |
| UI-3 | 驗證不過的文件不生成任何元素實體；錯誤寫進 `UiRootState::failure`，不斷言、不讓 World 壞 | 測試（改寫驅動方式） |
| UI-4、UI-5、UI-6 | 行為不變 | 測試（改寫驅動方式） |
| UI-7 | 不變（渲染 World 只讀；`ui_render` 不動） | 照舊 |
| **UI-8**（新） | 畫布的每個元素（含清單的每一列與樣板展開的元素）在它顯示期間是一個實體，`ChildOf` 照文件的父子；`Children` 的順序是文件順序（清單：項目容器在前、列照列號）；根是 `UiRoot` 的實體 | 測試 `[ui-nodes-tree]`、`[ui-nodes-list]` |
| **UI-9**（新） | 換文件、換畫布、拿掉 `UiRoot`：舊的元素實體全部消失、照新的重生；焦點與編輯照元素 id 接回（換畫布時照 `default_focus`）；作者掛在舊實體上的元件不保留 | 測試 `[ui-nodes-reload]` |
| **UI-10**（新） | 同一幀的版面查詢和 layout System 在同一棵元素實體樹、同一份 binding 上結果相同（同一個函式）；查詢只排已經生成的元素，清單在 `Update` 變長時新的列下一次生成後才在查詢裡（PR-1 審查 E 後的最終文字，PR-1 合併前核准） | 測試 `[ui-layout-query]`、`[ui-layout-query-rows]` |
| **UI-11**（新） | 外觀的預設值（第 3.9 節的表）只從資料來：Engine 的預設資料檔寫齊、作者那份逐欄覆蓋；作者那份有錯時回報錯誤、不退回 Engine 的值 | 測試 `[ui-appearance]`；程式碼不寫這些數字由設計審查看（批次表〈每批的設計審查〉第 6 項），不加掃描守衛 |

---

## 5. 範圍

### 5.1 這一份做的

`ui`：新元件型別、同一幀的版面查詢、`UiAction::node`、`UiRootState` 的改動、拿掉 `UiRuntime`、`UiAppearance` 型別（第 3.9 節）。`world_ui`：`SpawnUiNodes`、`ResolveUiNodes`、`LayoutUiNodes`、`UpdateUi`／`ComposeUi` 改寫；`ui_appearance.defaults.json`、它的讀法、`UiOptions::appearance`、`UiAppearance`／`UiAppearanceState` Resource。呼叫處：`world_performance_overlay`（`WorldPerformanceOverlayModule.cpp:261`）、`object_fps_pvp`（`client_main.cpp:161-176`；讀 `UiRootState::runtime` 的 `ClientWorld.cpp:642-644`、`:1859`、`Screens.cpp:60`），以及動工時 `gyo2` 上其他呼叫 `EvaluateLayout`／`UiRootState::runtime` 的地方（I4-ui 第一段若已合併）。文件：`ui.zh-Hant.md` 第 3.1、4.1（沒寫時的值的表）、4.5、4.6、5 節與 RC，外觀資料檔的新一節。

### 5.2 不在這一份

| 項目 | 去處 |
|---|---|
| 指標改走 picking、hover 與焦點分開、按鈕放開時觸發、根之間遮擋 | picking P3、P4（Q4、Q7、UI-RC3） |
| 事件沿 `ChildOf` 從元素往上傳 | Kernel 傳播 #481＋picking P2 |
| 盯著某個實體的 observer | Kernel 的缺口（#481 第 5.3 節），另一張卡 |
| 以元素為鍵的排字快取 | UI-RC2 |
| 熱重載保留作者的元件、比對差異 | 新 UI-RC1（Kernel RC 27 先） |
| 作者用程式碼直接 spawn UI 元素（不經 `gyo.ui`） | 沒有點名的需求；`UiNode` 是公開型別，這一份不擋也不保證 |
| `gyo.ui` 的任何改動 | 不做 |
| 逐根、逐元素換外觀（`gyo.ui` 裡寫外觀、或 `UiRoot` 指定另一份） | UI-RC4 的換的條件 |
| `gyo.ui` 的結構性預設（`rect` 填滿、填色不畫、狀態往前取、`clip`）放資料 | 不做：是資料契約的意思（第 3.9 節） |
| picking 的 `ui_pointer.defaults.json` | picking P4（照本份第 3.9 節的讀法；要不要併成一份由 P4 判） |

---

## 6. 分批、模型與檔位、估時

一條功能線、**兩個 PR**（修訂 2；使用者「#482 選 B」，HANDOFF `v8-arch-gyo2-1210-482-split-two-prs-b`）。每批一個以上的 commit，PR 內中途的 commit 可以新舊路並存，合併的是每個 PR 最後的狀態。

- **PR-1＝B1＋B2**（#482 這條分支）：畫面由元素實體排版與繪製；互動暫時仍走 `UiRuntime`，行為不變。picking P3 等 PR-1 與 P2 合併後開工（第 10 節）。
- **PR-2＝B3～B5**（PR-1 合併後從 `gyo2` 開新分支）：互動搬到實體、`UiRuntime` 退場、外觀預設值放資料、突變與文件收尾。
- **PR-1 的過渡狀態**（合併進 `gyo2`、到 PR-2 合併為止）：版面算兩次——`UiRuntime` 照舊算一份給互動（命中、焦點、文字框），layout System 算一份寫在元素實體上給繪製與查詢。兩份用同一套排版函式、同一幀的同一份輸入，結果相同（`[ui-layout-query]` 驗查詢與 layout System 相同；繪製的既有測試照第 8.2 節驗像素不變）。代價只在 CPU（UI 版面每幀多算一次）；產品看得到的行為不變（第 9 節第 6 條照守）。`UiRootState::runtime` 在 PR-1 照留，`shown` 在 PR-2 才換。
- **每個 PR 各自的合併前核准**：PR-1 核准 UI-3、UI-8、UI-9 的結構部分（舊的消失、照新的重生、作者元件不留）、UI-10 的最終文字與 B1、B2 的第 8.2 節結果；PR-2 核准 UI-9 的焦點與編輯接回、UI-4～6（測試搬家後）、UI-11。
- **設計審查與純淨 Code Review 兩個 PR 各跑一次**（PR-1 在 B2 結束後、PR-2 照原 B5）。理由：PR-1 合併後，元素實體、`UiComputedNode`、同一幀查詢就是 picking P3 與 I4-ui 依賴的公開介面；只在 PR-2 最後審，審查發現的介面問題要改時，P3 已經寫在上面，等於兩條線一起改。PR-2 的審查只給 PR-2 的 git 範圍（B3～B5），範圍比一次審五批小，審得較細。代價：多一輪審查與處置，約 2 h，加在 B2。模型與檔位照原 B5：設計審查 Opus／high（唯讀），純淨 Code Review Fable／high（機制級，`pure-code-reviewer`，只給 git 範圍）。
- **突變照 D184**：每批只跑相關的（新的、`find` 在改動範圍、殺它的測試被改）；**每個 PR 合併前**背景完整跑一次 `ui` 的突變（第 8.4 節）。B1、B2 新加的突變在 PR-1 寫進 `ui_mutations.json`，不等 B5。
- **L1**：兩個 PR 各自跑三平台 L1，合併照使用者說「合併」。

```text
UI 節點實體（v8-arch-gyo2-ui-node-entities）約 80 h
├─ PR-1（約 38 h）
│  ├─ B1 high｜生成、id 表、清單列、熱重載、binding System（16 h）
│  └─ B2 high｜layout System、同一幀查詢、繪製清單、呼叫處改到查詢；PR-1 的突變、設計審查與純淨 Code Review 的處置（22 h）
└─ PR-2（約 42 h）
   ├─ B3 high｜互動搬到實體、UiRuntime 退場、UiAction::node、產品與測試的 readiness（22 h）
   ├─ B4 high｜外觀預設值放進資料檔（12 h）
   └─ B5 high｜突變、文件、設計審查與純淨 Code Review 的處置、dev_log（8 h）
```

| 批 | 內容 | 上段／下段（根據） | 模型／檔位 | 估時 |
|---|---|---|---|---|
| B1 | 第 3.1～3.5 節、3.6 的 binding System；新測試 `[ui-nodes-tree]`、`[ui-nodes-list]`、`[ui-nodes-reload]` | 上段（公開型別、DI） | 實作 Opus／high | 16 h |
| B2 | 第 3.6 節其餘；#472 的規則搬進 layout；`world_performance_overlay`、`HitAt` 改用查詢；版面與繪製的測試改驅動方式（第 8 節）；`[ui-layout-query]`；PR-1 的相關突變與完整重跑、`ui.zh-Hant.md` 的 PR-1 部分；設計審查與純淨 Code Review 的處置（修訂 2，+2 h） | 上段 | 實作 Opus／high；**設計審查 Opus／high**（唯讀）；**純淨 Code Review Fable／high**（機制級，只給 PR-1 的 git 範圍） | 22 h |
| B3 | 第 3.7、3.8 節；互動、文字框的測試改驅動方式；`UiRootState::runtime` → `shown` 的呼叫處（產品 4 處、`ClientTests.cpp` 約 12 處、`PerformanceOverlayTests.cpp`） | 上段（行為的承載換位置） | 實作 Opus／high | 22 h |
| B4 | 第 3.9 節：資料檔與嵌入（1 h）、讀法與逐欄覆蓋與錯誤（3 h）、`UiAppearance` 接進繪製、文字框、`ResolveElementReads`、省略（2 h）、`UiOptions::appearance` 與作者那份的載入、未讀好不畫（2 h）、`[ui-appearance]`（3 h）、`ui.zh-Hant.md` 的新一節（1 h） | 上段（新資料契約、公開型別） | 實作 Opus／high | 12 h |
| B5 | 突變（第 8.4 節）、`ui.zh-Hant.md`、dev_log；設計審查（B4 完成後）、純淨 Code Review（B5 前半）的處置 | 上段 | 實作 Opus／high；**設計審查 Opus／high**（唯讀）；**純淨 Code Review Fable／high**（機制級，`pure-code-reviewer`，只給 PR-2 的 git 範圍） | 8 h |

**估時和研究頁的差**：研究頁 B 約 60 h；寫宣告時多找到三件——`world_performance_overlay` 也呼叫 `EvaluateLayout`（研究頁第 2.3 節漏了，已更正）、#472 的 `WrapBindingTests.cpp` 12 案（29 處呼叫）要改驅動方式、`ClientTests.cpp` 約 12 處讀 `UiRootState::runtime`——加同一幀查詢共 +6 h，合計約 66 h。修訂 1 加 B4（外觀預設值放資料）12 h，合計約 78 h。修訂 2 拆兩個 PR，PR-1 多一輪審查與處置 +2 h，合計約 80 h。B4 放在 B3 後：繪製與文字框的程式先在 B2、B3 搬到新位置，B4 只換參數，既有繪製測試在 B3 結束時是綠的，B4 用它們證明逐像素相同。

---

## 7. 要改的文件（和實作同一個 PR）

- `ui.zh-Hant.md`：第 3.1 節與 UI-RC1 已在本宣告的同一變更改好（研究頁第 10 節的 B 版）；實作時改第 4.1 節（`text_color`、`placeholder_color`、image `tint` 沒寫時的值改成「外觀資料檔的值」）、第 4.5 節（`UiRuntime` → 純函式＋System）、第 4.6 節（元件表、System 表、`UiOptions::appearance`）、新一節「外觀資料檔」（欄位、讀法、錯誤）、第 5 節（UI-3、UI-8～11）、第 6 節（測試表）、第 9 節（PvP 接法的 `runtime` 改 `shown`）。
- `world-inspection` 等有列 UI 元件的文件：實作時查。
- dev_log：每批同一變更。

---

## 8. 判定、測試與突變

### 8.1 新測試（`tests/common/ui/`，標籤 `cpu`）

| 標籤 | 內容 |
|---|---|
| `[ui-nodes-tree]` | 每個元素一個實體、`ChildOf` 照文件、`Children` 照文件順序；根的 `nodes` 表；驗證不過的文件不生成任何實體 |
| `[ui-nodes-list]` | 清單長度 3 → 5 → 2：列實體只在尾端加減、第 i 列不換實體；項目容器在清單子元素之前；列的內容跟著 `item_field` |
| `[ui-nodes-reload]` | 換文件：舊實體全消失、新實體照新文件；焦點照 id 接回；編輯中的欄位接回（binding 沒改）／丟棄（改了）；作者 insert 的元件消失、`Add<UiNode>` observer 掛的回來；換畫布照 `default_focus` |
| `[ui-layout-query]` | 寫 binding 後同一幀查詢的結果＝下一次 layout System 寫的 `UiComputedNode`；tooltip 的 `fit_content` 大小同一幀讀得到 |
| `[ui-action-node]` | `UiAction::node` 是按下的那個元素實體 |
| `[ui-appearance]` | Engine 那份寫齊（每個欄位都有）；作者那份只寫一欄時只換那一欄；不認得的欄位、型別錯、超出範圍各回錯誤且指到檔與欄位、不退回 Engine 的值；作者那份沒讀好時不畫根；執行中改 `UiAppearance` 下一幀生效 |

### 8.2 既有測試：改判定的檢證（預告）

照「改判定的檢證」五點（守的性質／放寬的面／收緊的面／放寬的性質是否由別的判定守住／根據與證據的位置）。B2、B3 的 commit 逐案寫實際結果；與預告不同就停下回報（第 9 節）。

**(a) 判定不變，只換驅動方式**（`UiRuntime` → 帶 `world_ui` 的小 World 或同一幀查詢；期望值一個字都不改）：

| 檔 | 案 | 數 |
|---|---|---|
| `RuntimeTests.cpp` | 252、290、309、325、344、373、407、438、477、539、622、658、840、851 行的案 | 14 |
| `TextFieldTests.cpp` | 217、243、260、295、330、363、402 行的案 | 7 |
| `TextPlacementTests.cpp` | 全部 10 案 | 10 |
| `UiContractTests.cpp` | 148 行起的預覽版面（`UiLayoutGolden.hpp` 的表，數字不變） | 1 |
| `WrapBindingTests.cpp`（#472） | 12 案 | 12 |
| `WorldUiTests.cpp` | 13 案（已經經 World；只有讀 `runtime`、`InteractionState()` 的寫法改成讀實體） | 13 |
| `PerformanceOverlayTests.cpp`、`ClientTests.cpp` | 讀 `UiRootState::runtime` 當「畫面出來了」與 `EvaluateLayout` 的地方 | 約 15 處 |

五點（整組相同）：守的性質＝各案原本的行為；放寬的面＝無；收緊的面＝無；放寬的性質由別的判定守住＝不適用；證據＝每案期望值不變，diff 只動「怎麼跑到那個狀態」與「怎麼讀結果」（`InteractionState().focusedElement == "x"` 改成「焦點實體的 id 是 x」：同一個性質）。

**B4（外觀預設值）**：不改任何既有判定。Engine 那份的值等於現在的常數，所以 (a) 的繪製案（`RuntimeTests`、`TextFieldTests`、`TextPlacementTests`、省略號的測試）在 B4 前後期望值都不變——它們就是「逐像素相同」的證據。要改期望值才過＝第 9 節第 5 條。

**(b) 不受影響**：`RuntimeTests.cpp` 685（`HitTestUiLayout`）、738（版面規則的純函式）；`TextFieldTests.cpp` 155（UTF-8 輔助）、168、189（codec）；`UiValidationRuleTests.cpp`、`UiPassTests.cpp`、`UiContractTests.cpp` 的 codec 部分。

**(c) 刪除：`RuntimeTests.cpp:281`「UiRuntime API misuse is a Programmer Error」**。
- 守的性質：在 `Initialize`／`ActivateCanvas` 之前呼叫 `UiRuntime` 是程式的誤用、會斷言。
- 放寬的面：這個 API 不存在了（`UiRuntime` 退場），沒有「之前呼叫」這件事。
- 收緊的面：無。
- 放寬的性質由別的判定守住：不需要——對應的狀態（文件沒讀好、畫布沒定）在新設計裡是「還沒有實體」，由 `[ui-nodes-tree]`（驗證不過不生成）與 `WorldUiTests` 的「整份的失敗寫進 `UiRootState`」守；新的程式不加誤用的守衛（AGENTS §3）。
- 證據：本節；B3 的 commit。

### 8.3 不改的判定

指標的行為（移過給焦點、按下觸發、根之間不遮擋 `[ui-world-broadcast]`）本份不改，留給 picking P4（它的第 6.4.3 節列的兩個改判定）。

### 8.4 突變（`ui_mutations.json`；D184）

- `find` 指在 `UiRuntime.cpp` 的既有突變：改指新位置，expect 照舊；只重跑 `find` 在改動範圍的。估約 50 條。
- 新突變約 10 條：生成順序反了、清單在中間插入而不是尾端、熱重載不接回焦點、作者元件被保留（應消失）、`UiAction::node` 給根、查詢與 layout 不同一份、項目容器排在子元素之後、略過的元素子樹仍 `shown`、換畫布不刪舊實體、`nodes` 收了清單裡的元素。預期全 killed。
- B4 新突變約 6 條：讀 Engine 那份時漏一欄仍通過、作者那份整份取代（而不是逐欄覆蓋）、錯誤時退回 Engine 的值、未讀好時照畫、`selection_alpha` 沒乘上去、省略號讀成固定字串。既有指在 `kCaretWidth` 等常數上的突變改指資料的讀取處。
- **每個 PR 合併前**背景完整跑一次 `ui` 的突變（修訂 2：PR-1、PR-2 各一次）。

---

## 9. 停止條件

任一條成立就停下、回報主會話（L17 的形式：出現就停）：

1. 總工時超過 120 h（80 h 的 1.5 倍），或任一批超過它的 1.5 倍。
2. 單一問題查超過 2 小時。
3. 要改 Kernel（`Children` 重排＝RC 27、盯著某個實體的 observer、新的關係）。
4. 要改 `gyo.ui` 的格式或 `ui_render`。
5. 第 8.2 節 (a) 的任一案期望值要改才能過，或 (c) 以外還要刪測試。
6. 產品看得到的行為（焦點、按鈕、滑桿、文字框、繪製的像素）有任何不同——熱重載後焦點接回這一項除外（第 3.5 節寫明的改進）。
7. 外觀資料檔要先用 Engine 的值畫、再換成作者的（即第 3.9 節不收的備援），或要在 `gyo.ui` 裡寫外觀才做得到。
8. 動工時 `gyo2` 上呼叫 `EvaluateLayout`／`UiRootState::runtime` 的地方，比第 5.1 節列的多出一個以上的產品或 Module（I4-ui 第一段除外）。

---

## 10. 和其他卡的關係

| 卡 | 關係 |
|---|---|
| #472 卡 2（`gyo.ui` v4、換行、`visible`、位置 binding、`fit_content`；合併前核准等使用者） | **本份在它合併後動工。** #472 不必改；它的排版規則與 `WrapBindingTests` 由 B2 搬。v4 的資料契約不受影響 |
| #481 Kernel 傳播（使用者未定，推薦 D） | 本份**不依賴**它：本份的互動是 System、`UiAction` 是 Message。依賴它的是「事件從元素沿 `ChildOf` 往上傳」：#481 做完、picking P2 接上之後，P3 的 UI 事件的 target 是元素實體（本份給的），傳播自然從元素開始。選 D 時預設沿 `ChildOf`，和本份的樹一致；選 B（只 `ChildOf`）也一致 |
| picking P1（`picking` 函式庫） | **並行**，不碰同一批檔案。P1 照 Q1＝B 拿掉 `PickPart` |
| picking P2（`world_picking`，在 #481 之後） | 並行（不碰 `ui`／`world_ui`） |
| picking P3（UI backend） | **等本份的 PR-1（B1＋B2）與 P2 都合併**（修訂 2；P3 要的元素實體與 `UiComputedNode` 在 PR-1 就有）。 backend 照 Bevy `ui_picking` 走實體的 `UiComputedNode`、讀 `Pickable` 元件；`gyo.ui` 的 `pickable` 在生成時寫成元件（`pickable` 鍵本身由 P3 加，版本照 #472 之後的號） |
| picking P4（一般畫面走 picking） | 在 P3 之後。它改的是本份 B3 的互動 System（指標那一半），不再有翻譯層。B3 的指標部分不等 P3，照舊在實體上寫、行為不變（主會話 2026-12-10 同意）。它的 `world_ui/data/ui_pointer.defaults.json` 照本份 B4 的讀法（同目錄、同五點）；和 `ui_appearance.defaults.json` 要不要併成一份由 P4 判。B3 的命中用這一幀的版面（偏離 Bevy `ui_picking` 讀上一幀，理由在 dev_log B3）；P4 改成走 picking 時要自己定命中用哪一幀，選上一幀時 `[ui-visible-*]` 等判定要寫改判定的檢證（`ui.zh-Hant.md` 第 8 節） |
| I4-ui #474 第一段 | 不受影響。若比本份早合併，它的 `EvaluateLayout`／`HitTestUiLayout` 呼叫由 B2 改成同一幀查詢（語意不變，#472 的承諾照守）；若比本份晚，直接用查詢 |
| I4-ui #474 第二段 | 等 picking P3（因此也等本份的 PR-1）。讀「哪一格」改成讀列實體的 `UiListRow` |
| `world_performance_overlay` | B2 改呼叫處；行為不變 |

**排程**（第 9 節的停止條件之外；修訂 2）：#472 合併 → PR-1（B1＋B2）→ PR-2（B3～B5）；PR-1 與 PR-2 都和 picking P1、#481、P2 並行；P3 在 PR-1 與 P2 合併後開始，和 PR-2 並行（P3 只碰 `world_ui` 的新 backend 與 `gyo.ui` 的 `pickable`，B3 碰互動 System，同一個 Module 裡不同的檔案與 System，合併時由後合的一方 merge）→ P4 在 P3 與 PR-2 之後。I4-ui 第二段比「一個 PR」時約提早 B3＋B4＋B5（約 42 h）。

---

## 11. 本卡照源碼、命名規範、職責清單自己判的（隨核准定案，可推翻）

1. 名字照 Bevy：`UiNode`（`Node`）、`UiComputedNode`（`ComputedNode`）；`UiNodeReads`、`UiListItems`、`UiEditing` 照 GYO 現有的 `ElementReads`、`TextEdit` 改名。
2. 元素資料從文件**複製**進 `UiNode`、作者可以整個換掉（同 Bevy 的 immutable 元件換值，`bevy_ui_widgets/src/slider.rs:129-133`）；不放文件的指標。
3. 清單用內部的項目容器保持順序（不用排序欄位、不碰 RC 27）；列實體只在尾端加減。
4. 熱重載整份重建、焦點與編輯照 id 接回；不保留作者的元件，給 `Add<UiNode>` 的寫法。
5. 同一幀的版面查詢取代 `EvaluateLayout`，layout System 也用它（只有一份計算）；守 #472 給 I4-ui 的同一幀承諾。
6. `UiAction` 加 `node`、`element`（id）照留（遊戲照 action 名分派的寫法不變）。
7. `UiRootState::runtime` 換成 `shown`；不留相容的 `runtime`。
8. 工具的預覽改走小 World，`ComposePreview`／`EvaluatePreviewLayout` 退場（現在只有測試在用）。
9. 排字快取照舊以內容為鍵（UI-RC2 寫換的條件）。
10. 刪 `RuntimeTests.cpp:281` 的 misuse 測試（第 8.2 節 (c)），新程式不加誤用守衛。
11. 兩個 PR、五批（修訂 2，使用者「#482 選 B」推翻原本的「一個 PR、五批」：PR-1＝B1＋B2、PR-2＝B3～B5；過渡狀態、合併前核准、審查、突變、L1 見第 6 節）。
12. 外觀預設值放進本份（第 3.9 節）：動到同一批函式，分開做要改兩次。
13. 搬的範圍：`ui` Module 裡作者可能想換的外觀值全搬，含 `gyo.ui` 沒寫時在執行期才套的文字顏色、圖片 tint、placeholder 透明度，與省略號；不搬「至少 1 像素」這類下限、`gyo.ui` reader 的結構性預設（資料契約的意思）。
14. 檔名、位置、讀法照 picking #479 第 4.6 節（`world_ui/data/*.defaults.json`、逐欄覆蓋、Engine 那份寫齊、錯誤不退回），兩邊同一種做法。
15. 作者那份未讀好或讀失敗時不畫根，不先用 Engine 的值。

---

## 12. 檢查與核准

- 動工前核准：本頁＋[動工前核准頁](ui-node-entities-start-approval.zh-Hant.md)。核准後、#472 合併後動工。
- 合併前核准（修訂 2：每個 PR 一次，分法見第 6 節）：Design Invariants 的最終文字、第 8.2 節的實際結果、審查的處置。合併只在使用者說「合併」時由主會話做。
