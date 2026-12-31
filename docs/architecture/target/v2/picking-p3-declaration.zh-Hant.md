<!-- batch: old-architecture-target-v2 -->
# 事前宣告：picking P3——UI backend（`v8-arch-gyo2-picking-p3`）

更新：2026-12-12（修訂 0，新頁）；2026-12-12（修訂 1：敵對式檢查的處置，第 15 節）。

屬上段：`gyo.ui` 的資料契約升版（v5 加 `pickable`），新增公開函式（指標換算），`world_ui` 新增對 `world_picking` 的依賴。所以先交宣告，動工前核准後才寫程式。

上層：
- picking 研究 #479 修訂 9（`research/picking-module-research.zh-Hant.md`）：第 4.1 節的分法（第 167～184 行）、第 4.3 節、第 5 節第 5 點（第 348 行「hover 用上一幀畫出來的版面」）、第 6.1～6.4 節、第 7 節遷移表（第 456～468 行）、第 8 節 P3 列（第 478 行）。
- picking P1（#485）、P2（#496）：`picking.zh-Hant.md` 第 2、4 節，PK-1～PK-10。
- UI 元素實體 #482（PR-1）、#491（PR-2）：`ui-node-entities-declaration.zh-Hant.md` 第 3.1、3.6、3.7、10 節，兩份合併前核准頁。

Q1～Q7、Q4-補已由使用者定，本頁不重開。開卡：使用者在主會話說「P3 開卡」（2026-12-12）。

**用詞**：「卡片判」＝本卡照命名規範、別家原始碼、已定的原則自己判的，可以推翻。「Bevy」＝`~/Code/GitHome/bevy` `6a911653f`；「Godot」＝`~/Code/GitHome/godot` `94fc09c`。

## 0. 根據與讀的版本、時間估計

- 程式：`origin/gyo2` `f76de99c0`（含 #485、#491、#496）。
  - `world_ui`：指標換算只在 `UpdateUi` 裡（`engine/modules/world_ui/src/WorldUiModule.cpp:313-319`：邏輯像素 × `scaleFactor` − 視區原點）。layout System `LayoutUi` 在 PostUpdate 把每個元素的版面寫進 `UiComputedNode{boundsPixels, clipPixels, drawOrder, shown}`，畫的順序寫進 `UiRootState::stack`（`:455-506`）；`ComposeUi` 畫完才把 `UiRootState::shown` 設成真（`:401-441`）。元素實體在 `SyncUiNodes`（PreUpdate，`ExclusiveWorld` 當場 spawn）生成（`:660-805`）。
  - `ui`：`UiComputedNode`（`engine/modules/ui/include/engine/ui/UiNode.hpp`）、`UiRootState`（`UiRoot.hpp`）；命中是半開區間 `ContainsUiPoint`（`UiLayout.hpp:47-49`、`src/UiLayout.cpp:761-764`）。`gyo.ui` 最新是 v4（`UiDocument.hpp:22-26`）；版本門檻寫在 `UiValidation.cpp`（v4 的例：`:166-203`、`:381-382`）。
  - `world_picking`：四個公開 Set（`PickingInputSet` → `PickingPostInputSet` → `PickingBackendSet` → `PickingHoverSet`），backend 讀 `PointerLocations`、寫 Message `PointerHits`（`WorldPickingModule.hpp`）；`Pickable` 由它登記，`StepPickingEvents` 經 `EntityLookup::pickableOf` 讀元件（`src/WorldPickingModule.cpp:323-345`）。
  - `picking`：`PointerHits{pointer, order, picks}`、`PickOrder{camera, layer, within}`、`HitData{camera, depth, position, normal}`；backend 不排序、不擋、不看 `Pickable`（`Hits.hpp`）。
  - 依賴：`config/modules.csv` 第 43 行 `world_ui` 依賴 `ui;input;window;camera;world_asset`；`default=no` 的 Module 由產品列出，World 缺依賴是 O-E3（`orchestration.zh-Hant.md` O-6）。
- Bevy：`crates/bevy_ui/src/picking_backend.rs`（全檔 297 行，下面第 3 節逐點對照）。
- **估時**：宣告約 3 h（本頁＋讀碼＋敵對式檢查的處置）；實作 **8 h**（研究估 5 h；加 v5 golden 與契約測試 +0.5 h、`world_ui` 依賴 `world_picking` 後產品與測試 World 補單位 +0.5 h、清單長出來的列也照 `pickable` 與它的測試 +0.5 h、設計審查與純淨 Code Review 及處置 +1.5 h）。停止線 **12 h**（1.5 倍）。

## 1. 先用遊戲講

背包打開，游標在口袋第 2 格（第 2 列，`UiListRow::index == 1`）上（P2 的例子，現在 backend 是真的）。

1. 上一幀 PostUpdate：`LayoutUi` 把每個元素實體的版面寫進 `UiComputedNode`，畫的順序寫進 `UiRootState::stack`；`ComposeUi` 畫出來。
2. 這一幀 PreUpdate：`world_picking` 把滑鼠寫成 `PointerInput`、記下 `PointerLocations`（視窗的邏輯像素）。
3. **P3 的 backend `PickUiNodes`**（`PickingBackendSet`）：滑鼠在主視窗上 → 找畫在主視窗的 UI 根 → 換成那台相機視區的實體像素 → 從畫在最上面的元素往下，看指標在不在元素的框與裁切框裡。命中：口袋第 2 格的字（`text`）、格子（`panel`，第 2 列的列實體底下）、清單、面板。寫一份 `PointerHits{order=(相機 order, 1, 根的 order)}`，字的 depth 0、格子 1、清單 2……
4. 拖著的框畫在最上面，它在 `gyo.ui` 寫了 `"pickable": false`：生成時它和它的子元素都掛 `Pickable{blocksLower=false, hoverable=false}`。backend 照樣報它（backend 不看 `Pickable`），`StepPicking` 跳過它、往下找到格子。
5. `StepPicking`：字沒寫 `pickable`，所以它是 hover 的目標、而且擋住下面（照 Bevy）。事件的 `target` 是字、`path` 是格子 → 列實體 → 清單的列容器 → 清單 → 面板 → 根。背包的 observer 掛在格子上就收得到（沿 `ChildOf` 傳播）；讀 Message 的 System 從 `path` 找 `UiListRow` 得到「第幾格」。
6. 按鈕、滑桿、文字框照舊走 `UpdateUi` 自己的命中（P4 才改）。

## 2. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| target 只有實體；UI 元素是實體（#482 B） | 使用者（Q1＝B，`-1210-482-ui-node-model-b`） | 整份 |
| 冒泡完全照 Bevy：Trigger 沿 `ChildOf`、Message 帶 `path` | 使用者（Q2＝C） | 第 1 節第 5 點；backend 只報實體，不報路徑 |
| UI backend 放進 `world_ui`，`world_ui` 依賴 `world_picking` | 研究修訂 1（使用者追加一般畫面範圍後）、第 4.1 節 | 第 4.1 節 |
| backend 讀上一幀畫出來的版面（研究第 5 節第 5 點，照 Bevy） | 研究卡判，研究收尾時使用者核准 | 第 4.3 節；#491 B3 的互動讀這一幀，P4 定互動用哪一幀 |
| 只報 `acceptsInput` 的根 | 研究第 6.1 節 P3 列 | 第 4.3 節 |
| `pickable: false`＝它和子元素都不被命中；只做 IGNORE 一種；生成時寫成 `Pickable` 元件 | 研究第 6.2 節（研究卡判；修訂 9） | 第 4.2 節 |
| `pickable` 要升 `gyo.ui` 版本；#472 已合併為 v4，所以是 v5 | 研究第 6.2 節的協調規則 | 第 4.2 節 |
| ECS 機制以 Bevy 為主參考，偏離寫衝突點與膠水 | 使用者（`bevy-primary-reference`） | 第 3 節 |
| `ui` 不依賴 `picking`（UI-1） | UI 頁 | 第 4.1 節：`ui` 只多一個布林欄位與一個換算函式 |
| 預設值放資料、程式不寫調校數字 | 使用者（研究修訂 6） | P3 沒有調校值（第 4.3 節的 depth 是名次、layer 1 是語意） |

**Engine 還是作者**：「UI 元素在指標下面嗎、誰在上面」只有 `world_ui` 知道（版面、畫的順序、裁切、哪個根畫在哪台相機），作者要自己做就得重寫一次版面的讀法；四家都由 UI 系統自己回答（Bevy `ui_picking`、Godot `_gui_find_control_at_pos`、uGUI `GraphicRaycaster`、瀏覽器的 hit testing）。所以放 Engine。拖到哪格要做什麼是遊戲的。

## 3. 別家對照

| 點 | Bevy `ui_picking`（主參考） | Godot | uGUI〔研究頁第 3 節，GitHub main〕 | 本份 |
|---|---|---|---|---|
| 指標 → 視區 | 位置 × `target_scaling_factor`，不在 `physical_viewport_rect` 裡就跳過，減視區原點（`picking_backend.rs:114-145`） | `Viewport` 的 final transform | `ScreenPointToLocalPointInRectangle`（公開函式） | 同 Bevy（視區的邊界半開，E7）；換算做成公開函式（uGUI 有公開的；Bevy 寫在 System 裡） |
| 哪個指標配哪台相機 | 指標的 render target ＝相機的 target（`:121-129`） | 每個 Viewport 自己的輸入 | 每個 Canvas 的 event camera | 同 Bevy：`PointerLocation::target` ＝根的相機的 `CameraTarget` |
| 走的順序 | `UiStack` 由上往下，每台相機一段（`:156-177`） | 子節點由後往前遞迴（`viewport.cpp:1863-1888`） | 依 depth 排序 | `UiRootState::stack`（Bevy `UiStack` 的對應）由上往下 |
| 跳過 | 大小為 0、`InheritedVisibility` 不是真（`:182-194`） | `is_visible()` 假、`clip_contents` 外（`:1864-1876`） | 不 active | 不在 `UiRootState::stack` 裡（隱藏、被略過、根沒排）；根的 `shown` 假（沒畫出來或失敗，E5b） |
| 框與裁切 | `contains_point` 且在 `CalculatedClip` 裡（`:205-208`） | `has_point`，`clip_contents` 的父擋住子 | `RectangleContainsScreenPoint`＋`RectMask2D` | `ContainsUiPoint(bounds)` 且 `ContainsUiPoint(clip)`（和 `HitTestUiLayout` 同一個半開規則） |
| 擋住 | backend 在第一個擋住的就停（`:243-266`） | `MOUSE_FILTER_STOP` | `blocksRaycasts` | **偏離**：報全部，`StepPicking` 擋（`Hits.hpp` 的契約：backend 不看 `Pickable`）。結果相同；Message 多幾筆（指標下通常 < 10 個元素） |
| depth | 0 起每個 +0.00001（`:247-265`） | — | depth | 由上往下的名次 0、1、2…（float 精確到 2^24） |
| order | 相機 order + 0.5（`:268-274`） | 先 GUI 再物理 | Canvas sortingOrder | `PickOrder{camera.order, 1, root.order}`（P1 的 D2）；同 `order` 的根合成一組、depth 接著算（第 4.3 節） |
| `position` | 相對元素的正規化座標，左上 (-0.5, -0.5)、右下 (0.5, 0.5)，沒有 normal（`:19-21`、`:235-236`） | 本地座標 | 世界座標 | 同 Bevy |
| 不收的元素 | `Pickable::IGNORE`，只管自己（`bevy_picking/src/lib.rs:236-256`） | `mouse_filter = IGNORE` 只管自己；`mouse_behavior_recursive = DISABLED` 連子孫（`control.h:97-99`、`control.cpp:2681-2712`；文件 `Control.xml:1178-1180`） | `CanvasGroup.blocksRaycasts = false` 連子孫 | `pickable: false` 連子孫（Godot 的 recursive、uGUI 的 CanvasGroup、CSS `pointer-events: none` 的繼承）。Bevy 只有逐個掛 |
| 預設 | 沒有 `Pickable`＝收、擋（每種 Node 都一樣） | `Control` 預設 STOP，`Container` PASS（`container.cpp:306`），`Label` IGNORE（`label.cpp:1679`） | 只有 Graphic 且 `raycastTarget` | 同 Bevy：每種元素都收、擋（第 4.2 節、第 11 節第 3 項） |
| 文字分段 | 文字節點逐 section 命中（`:209-222`、`:278-297`） | — | — | 不做：`gyo.ui` 的文字是一個元素，沒有 span |
| `require_markers` | 可選只看有標記的相機與實體（`:35-69`） | — | — | 不做：沒有點名需求；要時用 `acceptsInput` 與 `pickable` |

## 4. 設計

### 4.1 Module 位置、依賴、排程

- backend 是 `world_ui` 裡的一個 System `PickUiNodes`（卡片判名；Bevy `ui_picking`，GYO 的 System 名用動詞開頭：`MapUiInput`、`LayoutUi`）。
- `config/modules.csv`：`world_ui` 的 `depends` 加 `picking;world_picking`。`world_picking` 不依賴 `ui`（PK-10 不變），方向是 `world_ui → world_picking`。`ui` 不動依賴（UI-1）。
- **帶 `world_ui` 的 World 都要列 `world_picking`**（O-6：缺依賴是 O-E3）。要改的地方：
  - 產品：`games/object_fps_pvp/src/client/ClientWorld.cpp:4391`（`ClientFrameWorld`）與 `games/object_fps_pvp/CMakeLists.txt:153-154`（`gyo_product_units` 的 MODULES）。
  - Client 的測試執行檔：`tests/object_fps_pvp/CMakeLists.txt:109-110`（`gyo_product_units`；不補的話 configure 時 FATAL「depends on 'world_picking', which the product does not carry」，`build/cmake/GyoUnitRegistry.cmake:266-275`）。
  - 測試：`tests/common/ui/UiWorldSupport.hpp:318-323`、`tests/common/ui/WorldUiTests.cpp:163-194`、`tests/common/ui/UiNodeTests.cpp:80-85`、`tests/common/performance_overlay/PerformanceOverlayTests.cpp:110-171`。
  - 行為：`world_picking` 進 Client 的 Frame World 之後，滑鼠也寫成 `PointerInput`、每幀跑 `StepPicking`；沒有人掛 observer、讀 Message，`UpdateUi` 與遊戲照舊。Esc 照舊給 `world_ui`（拖時的 Esc 是 P4）。
- 排程：掛在 `PickingOptions::schedule`／`stage`（`world_ui` 從 `setup.Options<WorldPicking::PickingOptions>()` 讀，沒給是 Main／PreUpdate），在 `PickingBackendSet` 裡。目標：讀到的版面、畫的順序、相機與視區都是**同一次** `LayoutUi` 寫的（上一次畫出來的那一份）。和 `world_ui` 的 stage 的先後：
  - 和輸入的 stage（`UiOptions::inputSchedule`／`inputStage`）相同時（預設）：排在 `SyncUiNodes` 之後（這一幀重生的元素不會被報成已經不在的實體）、`UpdateUi` 之前（`UpdateUi` 每幀用這一幀的相機重寫 `UiRootState` 的 `camera`、`viewportPosition`、`viewport`、`scaleFactor`，找不到相機時清掉 `camera`，`WorldUiModule.cpp:307-312`；兩者都碰 `UiRootState`，沒有先後時 Kernel 照登記順序排）。三個 stage 都相同時也照這一條（`UpdateUi` 在 `LayoutUi` 之前，還沒排這一幀）。
  - 只和繪製的 stage（`composeSchedule`／`composeStage`）相同時：排在 `ComposeUi` 之後（讀剛畫出來的這一份）。
  - 都不同時不加先後：不同 stage 之間的先後由 stage 的順序決定；被 despawn 的實體在 Query 裡找不到，跳過。
- 依賴的連結守衛：`tests/common/ui/CMakeLists.txt:55` 的 `gyo_expect_links(gyo_world_ui …)` 加 `GYO::Picking GYO::WorldPicking`。

### 4.2 資料契約 `gyo.ui` v5：`pickable`

- **欄位**：每種元素都可以寫 `"pickable": false`。它和它所有的子孫（含清單的列容器、列、樣板展開的元素）都不被 picking 命中，也不擋住下面的東西。寫 `true` 等於沒寫；寫在 `false` 的子孫上不會讓它恢復（只做 IGNORE 一種，研究第 6.2 節；要 Godot 的 `MOUSE_BEHAVIOR_ENABLED` 那種「子孫再打開」時，把欄位換成字串列舉，舊的布林照讀）。
- **C++**：`UiElement::pickable` 是 `std::optional<bool>`（沒寫＝空；寫了就寫回，同 `text_overflow`、`line_break` 的先例）。
- **版本**：`kUiSchemaVersion` 4 → 5。v1～v4 文件寫了 `pickable`（不論值）→ `UnsupportedVersion`，指到 `/…/pickable`；不是布林 → 型別錯誤（JSON reader 既有的那一種）。`kUiSchemaMinimumVersion` 不動。合法的 v1～v4 文件讀出的值、畫出的結果不變。
- **生成**：`SyncUiNodes` 的 `Spawner` 走元素時帶一個「祖先寫了 false」的旗標；這個元素寫了 `false` 或祖先寫了，就在同一次 `Spawn` 帶 `Picking::Pickable{.blocksLower = false, .hoverable = false}`。其他元素不掛（沒有 `Pickable`＝收、擋，PK-3）。只掛在元素實體上：清單的列容器（`UiListItems`）與列（`UiListRow`）不是 `gyo.ui` 的元素、沒有 `UiComputedNode`，backend 不會報它們，不掛。
- **之後長出來的列**：binding 變長時，`SyncRows` 只拿得到清單自己的元素（`WorldUiModule.cpp:595-610`），不知道祖先寫了什麼。所以生成清單時把旗標記在它的列容器上：`UiListItems` 加一個欄位 `pickable`（清單或它的祖先寫了 `false` 時為假），`SyncRows` 長列時照它掛。這是 `ui` 的公開元件（`UiNode.hpp`）多一個欄位，只由 `world_ui` 寫。
- **作者在執行時改**：作者可以自己 insert／remove `Pickable`（Bevy 的寫法）。文件重載或換畫布時元素重生，作者掛的不保留（UI-9 的結構部分，既有）。
- **P4 要加的 `activate_on`、`hovered`、`hover_moves_focus` 不在 v5**：v5 合併之後就是一個已發出的版本，照研究第 6.2 節與 v2～v4 的先例，P4 的欄位是 v6（卡片判，第 11 節第 4 項）。

### 4.3 backend `PickUiNodes`

每幀，每個有位置的指標（`PointerLocations::All()`）：

1. 找所有「這一幀可以收指標」的根：`UiRoot::acceptsInput` 為真、`UiRootState::shown` 為真（上一次畫出來、而且沒有失敗）、`UiRootState::camera` 有值且那個實體還有 `Camera` 元件（沒有就跳過這個根：相機被 despawn 了）、那台相機的 `CameraTarget` 等於指標的 `location.target`（相機沒掛 `CameraTarget`＝目標 0，同 `world_ui` 的 `CameraOf`）。
2. 指標的位置換成那個根的視區實體像素：`Ui::ToViewportPixels(state, location.position)`（第 4.4 節）。不在 `[0, viewport.width) × [0, viewport.height)` 裡就跳過這個根（Bevy `:133-139`；Bevy 的 `Rect::contains` 含右緣、下緣，本份照 UI 的半開規則，E7）。元素超出視區時（設計畫布外的位置），視區外的那一塊不收指標。
3. 從 `UiRootState::stack` 的最後一個（畫在最上面）往前走：`ContainsUiPoint(boundsPixels, p) && ContainsUiPoint(clipPixels, p)` → 命中。找不到 `UiComputedNode` 的（這一幀被 despawn 的）跳過。不另查 `UiComputedNode::shown`：`stack` 與 `shown` 由 `LayoutUi` 在同一處寫，`stack` 裡的都排到了（`WorldUiModule.cpp:488-491`；`visible` 為假的元素不進 `stack`），另查是對作者改寫衍生元件的守衛（不加）。
4. 同一台相機、同一個 `UiRoot::order` 的根合成一組：照畫的順序（`(order, entity)` 大的在上，UI 頁第 4.6 節；`ui_render` 也這樣畫）由上往下排，depth 從 0 起、每個命中 +1，跨根接著數。每組寫一份 `PointerHits{pointer, order = {camera.order, 1, root.order}, picks}`。這樣同 `order` 的兩個根，上面那個的元素全部在下面那個之前；`PickOrder::within` 裝不下 entity，所以用 depth 表達。同一個 target 上兩台 `order` 相同的相機，兩組的 `PickOrder` 相同、元素會交錯：這是作者的歧義，照 Bevy 不處理。
5. `HitData`：`camera`＝根的相機實體；`depth` 如上；`position`＝相對元素框的正規化座標，左上 (-0.5, -0.5)、右下 (0.5, 0.5)、z 0（Bevy）；`normal` 沒有。

讀的是**上一幀**的 `UiComputedNode` 與 `stack`（PostUpdate 寫的；本幀的 PreUpdate 還沒改）。理由：玩家點的是畫面上看到的東西，看到的就是上一幀畫的（研究第 5 節第 5 點；Bevy `:97-100` 讀 `UiStack` 與 `ComputedNode`，也是上一幀 PostUpdate 的）。binding 在這一幀改了位置或 `visible`，這一幀的命中照舊、下一幀才跟上——#491 B3 的互動選這一幀，是為了不改既有測試的判定；P4 把互動接到 picking 時再定互動用哪一幀（#482 宣告第 10 節），P3 不動 `UpdateUi`。

`acceptsInput` 為假的根不報：它不擋下面的東西（例：HUD 在 3D 世界上面，P6 的 3D 命中照樣穿過 HUD）。要 HUD 擋住，作者把它設成 `acceptsInput`、元素自己決定 `pickable`。

### 4.4 公開函式：指標換算

`ui` 的 `UiRoot.hpp` 加：

```cpp
// A position in logical pixels of the root's camera's render target (input's CursorPosition, picking's
// PointerLocation) in physical pixels of its viewport, the space of UiComputedNode and UiInput (multiplied by
// state.scaleFactor, then state.viewportPosition taken off). Not clamped to the viewport.
[[nodiscard]] Math::Vec2 ToViewportPixels(const UiRootState& state, Math::Vec2 logicalPixels) noexcept;
```

- `UpdateUi` 改用它（行為不變，`[ui-world-*]` 的判定不動）；突變 `ui-pointer-not-scaled` 的 `find` 跟著搬到新函式。
- 名字卡片判（Unity `ScreenPointToLocalPointInRectangle` 是同一類公開函式；GYO 的動詞開頭）。放 `ui` 不放 `world_ui`：它只讀 `UiRootState`，`world_ui` 的 backend、`UpdateUi`、遊戲的診斷（`client_main.cpp` 的 `HitAt`）都能用；`ui` 不因此依賴 `picking`、`input`。
- 不夾在視區裡：`UpdateUi` 抓住的滑桿要讀視區外的 x（現在的行為）；夾不夾由呼叫的一方定（backend 第 4.3 節第 2 點自己判）。

### 4.5 偏離 Bevy 與接合點

| # | 偏離 | 理由 | 膠水 |
|---|---|---|---|
| E1 | backend 報全部命中，不在第一個擋住的停 | P1 的契約：backend 不看 `Pickable`，擋住只在 `StepPicking` 一處 | 0；Message 多幾筆 |
| E2 | depth 用名次（0、1、2…），不用 +0.00001 | float 的整數在 2^24 內精確；只在同一組內比 | 0 |
| E3 | `PickOrder` 三個整數、同 `order` 的根合成一組 | P1 D2；`within` 裝不下 entity | 第 4.3 節第 4 點 |
| E4 | `pickable: false` 連子孫 | 研究第 6.2 節（拖的框、tooltip 有子元素，逐個寫容易漏）；Godot、uGUI、CSS 都有連子孫的寫法 | 生成時的一個旗標 |
| E5 | 只報 `acceptsInput` 的根 | GYO 的根有 `acceptsInput`，Bevy 沒有 | 0 |
| E5b | 根的 `shown` 為假（上一次沒畫出來、或有失敗，例：字型不能用）時整個根不收指標 | 玩家看不到的不收；Bevy 沒有「根失敗」這個狀態（元素那一層的 `InheritedVisibility` 對應的是 `stack`，第 4.3 節第 3 點） | 0 |
| E6 | 不做文字分段、`require_markers` | 沒有 span；沒有點名需求 | 0 |
| E7 | 視區的邊界是半開區間 | 和元素的命中（`ContainsUiPoint`）同一條規則 | 0 |

## 5. Design Invariants（草稿；定稿在合併前核准時，寫進 `ui.zh-Hant.md`／`picking.zh-Hant.md`）

- **UI-12 UI 的命中**（`ui.zh-Hant.md`）：`world_ui` 的 backend 只報 `acceptsInput`、上一幀畫出來的根；指標要在那台相機的 render target 與視區裡；元素要在上一幀的版面裡排到（`shown`），指標在它的框與裁切框裡（半開區間）。同一台相機、同一個 `order` 的根是一組，畫在上面的元素 depth 小。
- **UI-13 `pickable`**（`ui.zh-Hant.md`）：v5 的 `pickable: false` 讓元素和它所有的子孫掛 `Pickable{blocksLower=false, hoverable=false}`；沒寫的元素不掛（收、擋）。v1～v4 寫了是 `UnsupportedVersion`。
- **UI-1 補一句**：`world_ui` 依賴 `world_picking`；`ui` 仍不依賴 `picking`。
- `picking.zh-Hant.md` 第 1 節的 backend 列寫上 `world_ui` 的 `PickUiNodes`，PK 系列不改。

## 6. 不在這一批（理由）

| 項目 | 給誰 | 理由 |
|---|---|---|
| 按鈕、滑桿、文字框的指標改收 picking；拿掉 `UiInput` 的五個指標欄位與 `UpdateUi` 自己的命中（`HitTestUiLayout`） | P4 | 研究第 6.4 節；P3 到 P4 之間兩套命中並存（研究第 7 節最後一段） |
| hover 外觀 `hovered`、`focusVisible`、按下給焦點、按鈕放開時觸發（Q7 的 `activate_on`）、`hover_moves_focus`（Q4-補） | P4 | 同上；欄位在 v6 |
| 根之間遮擋（UI-RC3，`[ui-world-broadcast]` 改判定） | P4 | 鍵盤照舊給每個 `acceptsInput` 的根；P3 只讓 picking 看得到遮擋 |
| 拖的時候 Esc 不當畫布的取消 | P4 | 研究第 4.2 節。**P3 到 P4 之間**：背包拖到一半按 Esc，picking 取消拖、`world_ui` 也收到取消（例：關背包）。I4-ui 第二段若在 P4 之前做，要知道這一點（第 10 節） |
| 互動的命中用哪一幀 | P4 | #482 宣告第 10 節；P3 的 backend 照 Bevy 用上一幀 |
| `world_ui/data/ui_pointer.defaults.json` | P4 | P3 沒有要從資料讀的值 |
| Client 診斷 `HitAt` 改讀 picking | 不排 | 遊戲層的診斷；新函式讓它可以改，要時由動 `client_main` 的卡做 |
| 2D、3D backend | P5、P6 | 研究第 8 節 |

## 7. 測試清單

新檔 `tests/common/ui/UiPickingTests.cpp`（`gyo_ui_tests`，標籤 `cpu`），經小 World（`world_ui`＋`world_picking`；`PickingOptions::defaultInputMapping` 關掉、測試寫 `PointerInput`；`UiOptions` 照預設），讀 `PointerHits` 與 `PickingMessage`：

| 標籤 | 判定 |
|---|---|
| `[ui-viewport-pixels]` | `ToViewportPixels`：`scaleFactor` 2、視區原點 (100, 50) 時 (60, 40) → (20, 30)；不夾在視區裡 |
| `[ui-pick-hit]` | 指標在按鈕上：一份 `PointerHits`，`order == {相機 order, 1, 根 order}`，picks 由上往下、depth 0、1、2…，`camera`＝根的相機，`position` 是正規化座標（框的中心 (0, 0)、左上 (-0.5, -0.5)） |
| `[ui-pick-scale]` | `scaleFactor` 2 與視區有原點時，邏輯像素的指標命中對的元素（換算錯就命中旁邊那個） |
| `[ui-pick-viewport]` | 文件有一個超出視區的元素（位置在設計畫布外）；指標在 render target 上、在這個元素的框裡、但在視區外：沒有 `PointerHits`（沒有視區檢查就會命中它） |
| `[ui-pick-target]` | 指標在另一個 `CameraTarget`：沒有 `PointerHits` |
| `[ui-pick-clip]` | 在框裡、在裁切框外（清單捲出去的部分、右緣與下緣）：不命中 |
| `[ui-pick-shown]` | `visible` 為假的元素不命中；根沒有相機、外觀沒讀好：沒有 `PointerHits`；版面排好之後才失敗的根（字型不能用：`AddFonts` 寫 `FontUnusable` 後仍排版，`WorldUiModule.cpp:476-479`；根的 `shown` 為假、`stack` 不空）：沒有 `PointerHits`；根的相機被 despawn：沒有 `PointerHits` |
| `[ui-pick-accepts-input]` | `acceptsInput` 為假的根：沒有 `PointerHits`；上面的根不擋，下面的根照常 |
| `[ui-pick-roots]` | 兩個根疊著：`order` 0、1 各一組，hover 是 `order` 1 那個根的元素；`order` 相同時合成一組，entity 大的根的元素 depth 小，hover 是它的 |
| `[ui-pick-list-rows]` | 清單三列：指標在第 2 列的格上 → `PointerEntered` 的 target 是第 2 列樣板展開的格（`UiNode::listItem == 1`），`path` 含第 2 列的列實體（`UiListRow::index == 1`）；從第 1 列拖到第 3 列放開 → `DragStarted` 的 target 是第 1 列的格、`Dropped` 的 target 是第 3 列的格、`dropped` 是第 1 列的格 |
| `[ui-pick-pickable]` | v5 文件：`pickable: false` 的框（有子元素）疊在格上 → 框和子元素都掛 `Pickable{false, false}`、其他元素沒有；backend 照樣報它們；hover 是下面的格。祖先寫了 `false` 的清單：binding 由 1 變 3 之後長出來的第 2、3 列的元素也掛 `Pickable{false, false}`；列容器與列不掛 |
| `[ui-pick-last-frame]` | 兩幀之間（backend 跑之前）改 binding 把元素移走：這一幀的命中還在舊位置（上一次畫出來的），下一幀在新位置（第 4.3 節的「上一幀」；backend 若自己用當下的 binding 重新排版，這一幀就會在新位置） |
| `[ui-pick-respawn]` | 同一幀換了文件（重生）：這一幀的 `PointerHits` 不含已經被 despawn 的實體；Over／Enter／Press 等新事件的 target 都存在。上一幀 hover 的舊實體照樣收到 `PointerWentOut`／`PointerLeft`（`StepPicking.cpp:241-260` 不查存不存在；照 Bevy `events.rs:846-933`） |
| `[ui-v5-pickable]`（`UiContractTests.cpp`） | `golden_v5.json` 讀出寫回、再讀出相同（`pickable` 寫了才寫回）；v4 文件寫 `pickable` → `UnsupportedVersion` 指到 `/canvases/0/children/…/pickable`；`"pickable": 1` → 型別錯誤 |

既有測試：
- `UiContractTests.cpp:200` 的 `"version": 5` 改成 `"version": 6`（**改判定**，第 8 節）。
- 帶 `world_ui` 的測試 World 補 `world_picking` 單位（四處，第 4.1 節），判定不動。
- Client 的測試（`object_fps_pvp.client.*`）不改，Frame World 多帶 `world_picking` 後照舊通過。

## 8. 突變、改判定的檢證、停止條件

**突變**（`docs/architecture/target/v2/scripts/ui_mutations.json`，D184 範圍 A）：新增約 15 條，每條只在預期失敗時算 killed：
- `ui-pick-not-converted`（backend 的呼叫點傳沒換算的位置；換算本身由搬過去的 `ui-pointer-not-scaled` 與新的 `ui-viewport-no-offset` 殺）；`ui-pick-no-viewport-check`；`ui-pick-any-target`（不比 render target）；`ui-pick-no-clip`；`ui-pick-ignores-root-shown`；`ui-pick-dead-camera`（不查相機還在）；`ui-pick-ignores-accepts-input`；`ui-pick-depth-reversed`；`ui-pick-within-zero`（`within` 不寫根的 order）；`ui-pick-same-order-entity`（同 order 不照 entity）；`ui-pick-layer-zero`；`ui-pickable-not-inherited`（子孫不掛）；`ui-pickable-not-on-grown-rows`（長出來的列不掛）；`ui-pickable-v4-accepted`（版本門檻拿掉）；`ui-pickable-not-written`（寫回漏掉）。
- 既有的 `ui-pointer-not-scaled` 的 `find` 改到 `ToViewportPixels`。
- 不設「不查 `UiComputedNode::shown`」那條：第 4.3 節第 3 點不查它（等價突變）。
- 每批重跑：新增的、`find` 在改動範圍裡的、殺它的測試被改的（`UiContractTests.cpp` 的版本那幾條）。
- 合併前完整重跑 `ui_mutations.json` 與 `world_picking` 的目錄：在 Linux 主機（`docker --context gyo-linux`）。主機在排隊，要用時先問主會話。

**改判定的檢證**（`UiContractTests.cpp:199-209`：註解「Versions 2 to 4」、拒絕的 `"version": 5`、接受的那一段）：
1. 守的性質：reader 拒絕比最新還新的版本、讀得進支援的版本。
2. 緩的面：「5 是不支援的版本」不再成立（5 變成最新）。
3. 緊的面：「6 是不支援的版本」；接受的那一段加「5 讀得進來」；註解改成「Versions 2 to 5」。
4. 之後由誰守：同一案（0、6、-1）；`UiValidationRuleTests.cpp:95` 用 `kUiSchemaVersion + 1`，跟著常數走。
5. 根據：本宣告第 4.2 節；v3 → v4（#472）時同一個測試的先例。

**停止條件**（碰到就停下回報主會話）：
1. 實作超過 12 h，或單一問題超過 2 h。
2. 要改 Kernel、`picking`（P1）、`world_picking`、`input`、`camera` 的公開介面。
3. 要改 `ui_render`。
4. `world_picking` 進 Client 的 Frame World 之後，`object_fps_pvp` 的測試行為變了（判定要改）。
5. 要改第 7 節以外的既有判定。

## 9. 分批、模型／檔位、估時

一個 PR、一批（`v8-arch-gyo2-picking-p3`）。上段（資料契約升版、新公開函式、Module 依賴）。

| 步 | 內容 | 模型／檔位 | 估時 |
|---|---|---|---|
| 1 | `gyo.ui` v5 `pickable`：`UiDocument.hpp`、codec、writer、驗證、`golden_v5*.json`、契約測試、改判定一處 | 實作 Opus／high（本卡） | 1.5 h |
| 2 | `ToViewportPixels`；`UpdateUi` 改用；`modules.csv` 與連結守衛；產品、Client 測試執行檔與測試 World 補 `world_picking` | 同上 | 1 h |
| 3 | `Spawner` 掛 `Pickable`（含 `UiListItems::pickable` 與長出來的列）；`PickUiNodes` 與排程 | 同上 | 1.5 h |
| 4 | 第 7 節的 World 測試 | 同上 | 1.5 h |
| 5 | 突變（本機，`find` 在範圍的與新增的）；`ui.zh-Hant.md` 第 4.1、4.3、4.6 節與 UI-1、UI-12、UI-13，`picking.zh-Hant.md` 第 1 節，`WorldUiModule.hpp` 的說明，`modules.csv` 的描述；dev_log | 同上 | 1 h |
| 6 | 設計審查；純淨 Code Review；處置；合併前核准頁 | 設計審查 Opus／high（唯讀，只給 git 範圍與本宣告）；純淨 Code Review Fable／high（機制級，`.claude/agents/pure-code-reviewer.md`，只給 git 範圍） | 1.5 h |

- 敵對式檢查（本宣告）：Opus／high，`general-purpose`，只給本宣告與使用者原話「P3 開卡」；結果與處置記在第 12 節。
- 子 agent 開之前在回報裡寫模型、檔位、類型、給的資料。
- 驗證：本機 macOS x86_64 `core` preset，`ctest -L cpu`；L1 三平台（linux-x64、windows-x64、macos-arm64）。

## 10. 和其他卡的關係

- **P4**：接在 P3 之後。P4 把 `UpdateUi` 的指標換成 picking 的事件，`UiInput` 的指標欄位、`HitTestUiLayout` 的使用退場；`gyo.ui` v6（`activate_on`、`hovered`、`hover_moves_focus`）。
- **I4-ui 第二段（#474）**：P3 合併後就能開始（研究第 7 節）。讀「哪一格」：target 或 `path` 上的 `UiListRow`／`UiNode::listItem`；拖的框寫 `pickable: false`（文件要 v5）。注意第 6 節「Esc」那一列：在 P4 之前，拖時按 Esc 會同時取消拖與觸發畫布的 `cancel_action`。
- **P5、P6**：不依賴 P3。P6 開卡時注意：`acceptsInput` 的根的元素（含全畫面的 `container`）預設擋住下面的 3D 命中（照 Bevy）；要穿過的寫 `pickable: false`。
- **工具線（`gyo2-tools-port`，進行中）**：若工具的 World 帶 `world_ui`，合併後要補 `world_picking`；後合的一方處理（gyo2 `f76de99c0` 的 `tools/` 沒有用到 `world_ui`）。

## 11. 卡片自己判的（隨動工前核准，可推翻）

1. 名字：`PickUiNodes`（System）、`ToViewportPixels`（函式）、`UiElement::pickable`、`golden_v5.json`。
2. 換算函式放 `ui`（第 4.4 節）。
3. 每種元素預設都收、擋（照 Bevy）。比過：Godot 的 `Container` PASS、`Label` IGNORE；uGUI 只有 Graphic。不照它們的理由：一條規則好記、照主參考；全畫面的容器會擋住下面，要穿過的寫 `pickable: false`（Bevy 使用者也這樣寫）。
4. P4 的欄位進 v6，不併進 v5（第 4.2 節）。比過：P3 和 P4 同一個 PR 一次升版——P4 估 12 h，I4-ui 第二段要等它，不採。
5. `world_ui` 在 P3 就依賴 `world_picking`（研究的方向；P4 本來就要）。比過：P3 只在 World 帶了 `world_picking` 時才掛 backend——那是兩種 World 形狀，P4 又要拿掉，不採。
6. backend 報全部命中（E1）；depth 用名次（E2）；同 order 的根合成一組（E3）。
7. 排程的三種情況（第 4.1 節）；`UiListItems` 加 `pickable` 欄位（第 4.2 節）。
8. `pickable: true` 寫在 `false` 的子孫上不恢復（第 4.2 節）。

## 12. 〈後續小事〉裡等這張卡的列（`rebuild-batch-plan.zh-Hant.md`，gyo2 `f76de99c0`）

| 列 | 這次做嗎 | 理由 |
|---|---|---|
| **UI 元素實體 PR-2 #491 帶到後續**（觸發：「下次動 `ui`／`ui_render` 的卡」；P4 開卡時定命中用哪一幀） | **不做**，全部 | P3 動的 `ui` 只有資料契約加一個欄位、`UiRoot.hpp` 加一個函式，只讀 `UiRootState`。(1) 拆 `UiRootState` 要動 `ui_render`（本卡停止條件 3）；P4 拿掉 `UiRootState` 的指標欄位（`pointer`、`pressed`、`captured` 的指標部分）時一起拆，內容最清楚。(2) `UiNodeReads` 改 variant、(3) `UiFrame::skipped`、驗證兩次、滑桿寬 ≤ 0、測試命名、`UiLayout.hpp` 的 include、H3 reducer、M7、L1：P3 都不碰。建議這一列的觸發改成「P4（`v8-arch-gyo2-picking-p4`）開卡時」。「命中用哪一幀」：P3 的 backend 照 Bevy 用上一幀，互動用哪一幀寫明交給 P4（第 4.3、6 節） |
| **picking P2 #496 留下的兩件**的 (2) 效率項（觸發之一：「P3／P4 的指標數、節點數明顯變大時」） | **不做** | P3 只有滑鼠一個指標；backend 每幀走每個根的 `stack` 一次（PvP 的選單幾十個元素），每份 `PointerHits` 只有指標下的元素（通常 < 10）。沒有變大到需要量。dev_log 記實際的元素數與命中數 |
| **「讀設定檔」整段複製到第三份**（觸發：P4 開卡之前） | **不做；P3 不讀作者設定檔** | P3 沒有調校值；`pickable` 在 `gyo.ui` 文件裡，不是設定檔。第四份是 P4 的 `ui_pointer.defaults.json` |
| 研究第 461 行：#472 拿掉的 pointer 那一半 | **做** | `pickable` 欄位，v5（#472 已合併為 v4，照研究第 6.2 節是 5）。#472 第 6 節第 6 項（位置由 binding 決定）不動 |
| （補）**gyo.ui 純淨 Code Review 的七條結構建議**的「版本門檻集中成表」（觸發：做縱向容器時；UI 節點 B 改寫繪製與文字框時） | **不做** | 觸發條件不成立；P3 照既有的寫法加一個門檻。集中成表是另一次整理，改所有門檻 |
| （補）**Kernel 在 stage 內沒有同步點** | 不觸發 | `Pickable` 跟著 `SyncUiNodes` 的當場 spawn 一起掛，沒有新的「同 stage 看見延遲指令」需求 |
| （補）**已合併、預設值寫在程式裡的 Module 搬進資料檔** | 不觸發 | P3 不加調校數字（depth 是名次、layer 1 是語意，同 P1 的 `PickOrder`） |

## 13. 待開卡清單（〈後續的觸發與開卡〉第 1 項）

| # | 項目 | 觸發條件 | 備註 |
|---|---|---|---|
| 1 | picking P4（一般 `gyo.ui` 走 picking） | P3 的 PR 合併後 | 已在功能線；宣告帶第 6 節的六列、`gyo.ui` v6、拆 `UiRootState`（第 12 節第 1 列的建議） |
| 2 | I4-ui 第二段（#474 背包拖放） | P3 的 PR 合併後 | 第 10 節的 Esc 注意事項寫進它的 brief |
| 3 | 〈後續小事〉#491 那一列的觸發改寫 | P3 的動工前核准時（主會話） | 改成「P4（`v8-arch-gyo2-picking-p4`）開卡時」 |

不開卡、只記錄：P6 開卡時查第 10 節「全畫面容器擋住 3D」那一點。

## 14. 要使用者定的

沒有新的題目。核准動工即可；第 11 節的卡片判可以推翻。

## 15. 敵對式檢查與處置（修訂 1）

Opus／high，`general-purpose`，只給本宣告（`ea28c1d45`）與使用者原話「P3 開卡」；讀了源碼、Bevy、Godot，沒有建置。報告：blocker 1、should 6、nit 8。行號抽查都和程式一致。全部採納：

| # | 等級 | 發現 | 處置 |
|---|---|---|---|
| 1 | blocker | `pickable: false` 只在第一次生成時傳給子孫；binding 變長後 `SyncRows` 長出來的列拿不到祖先的旗標（`WorldUiModule.cpp:567-575`、`:595-610`） | 第 4.2 節：旗標記在 `UiListItems::pickable`；測試與突變 `ui-pickable-not-on-grown-rows` |
| 2 | should | 沒寫和 `UpdateUi` 的先後；`UpdateUi` 同一幀重寫視區欄位、清掉 `camera`；相機被 despawn；和繪製同 stage 時無序 | 第 4.1 節的三種情況；第 4.3 節第 1 點查 `Camera` 元件；突變 `ui-pick-dead-camera` |
| 3 | should | 漏了 `tests/object_fps_pvp/CMakeLists.txt:109-110`（不補會 configure FATAL） | 第 4.1 節加上 |
| 4 | should | `[ui-pick-respawn]` 的判定照寫一定失敗：Out／Left 照 Bevy 送給舊實體 | 判定縮成「hits 不含不在的實體、新事件的 target 都存在」，寫明 Out／Left 照 Bevy |
| 5 | should | `[ui-pick-last-frame]` 分不出「讀上一幀」與「自己重排」 | 改成兩幀之間、backend 之前改 binding |
| 6 | should | `stack` 與 `shown` 同處寫，`ui-pick-ignores-shown` 是等價突變；根的 `shown` 只在「排好後才失敗」時分得出 | 第 4.3 節第 3 點不查 `shown`；拿掉那條突變；`[ui-pick-shown]` 指定字型不能用的情境 |
| 7 | should | 一般文件被 fit 進視區，視區檢查的突變殺不到 | `[ui-pick-viewport]` 放一個超出視區的元素 |
| 8～15 | nit | 視區邊界半開（偏離 Bevy 的閉區間）；同 order 的兩台相機；列號說法；換算的突變重疊；改判定沒寫齊；`defaultInputMapping` 是哪個；E5 拆兩句；列容器與列掛不掛 | E7；第 4.3 節第 4 點；第 1 節統一成「第 2 列（index 1）」；`ui-pick-not-converted`＋`ui-viewport-no-offset`；第 8 節改判定寫齊；第 7 節寫明；E5／E5b；第 4.2 節寫明不掛 |

估時 7.5 h → 8 h（第 1 點 +0.5 h），停止線 12 h。

## 修訂紀錄

- 修訂 0（2026-12-12）：新頁。
- 修訂 1（2026-12-12）：敵對式檢查的處置（第 15 節）。第 4.1、4.2、4.3、4.5、7、8、9、11 節照改；估時 8 h。
