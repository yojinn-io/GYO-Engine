# 指標交互（picking）Module（`engine/modules/picking`）

更新：2026-12-16（`v8-arch-gyo2-picking-p5-p6`：backend `sprite_picking`（P5）與 `physics_picking`（P6），新第 5 節；`world_picking` 加共用的指標射線 `PointerRays` 與 backend 的掛載 `BackendMount`、`PickingOptionsOf`（第 4 節），`picking` 加 `kMousePointer`（第 2.1 節）；PK-11～PK-14 新增、PK-10 加 `transform`，使用者 2026-12-17 合併前核准〔HANDOFF `v8-arch-gyo2-1217-approve-526-524-517`，[核准頁](picking-p5-p6-merge-approval.zh-Hant.md)〕；照 picking P5、P6 的事前宣告（冷庫 `docs/architecture/target/v2/picking-p5-p6-declaration.zh-Hant.md`） 修訂 1，使用者 2026-12-16 動工前核准 Q1＝A、Q3＝A〔HANDOFF `v8-arch-gyo2-1216-approve-wave1`〕）；2026-12-12（`v8-arch-gyo2-picking-p4`：`world_ui` 的 `CollectUiPointer` 讀 `PickingMessage`、抓住被按著的滑桿（第 3、4 節），一般 `gyo.ui` 的指標只走 picking（[UI 頁](ui.zh-Hant.md) UI-14）；作者設定檔的讀法收成 `world_asset` 的模板 `LoadAuthorOverlay`，`PickingSettingsState` 改成 `status`／`Usable()`（第 4 節）；PK 系列不改；照 picking P4 的事前宣告（冷庫 `docs/architecture/target/v2/picking-p4-declaration.zh-Hant.md`））；2026-12-12（`v8-arch-gyo2-picking-p3`：第 1 節與第 4 節的 backend 寫上 `world_ui` 的 `PickUiNodes`，PK 系列不改；照 picking P3 的事前宣告（冷庫 `docs/architecture/target/v2/picking-p3-declaration.zh-Hant.md`） 修訂 1，使用者 2026-12-12 動工前核准〔HANDOFF `v8-arch-gyo2-1212-approve-507-start`〕；UI 那一側的契約在 [UI 頁](ui.zh-Hant.md)第 4.6 節、UI-12、UI-13）；2026-12-10（`v8-arch-gyo2-picking-p1`：新建；照 picking P1 的事前宣告（冷庫 `docs/architecture/target/v2/picking-p1-declaration.zh-Hant.md`），使用者 2026-12-10 動工前核准修訂 0、Q1＝A〔HANDOFF `v8-arch-gyo2-1210-approve-485-start-q1-a`〕；上層是 picking 研究 #479 修訂 9）；2026-12-11（`v8-arch-gyo2-picking-p2`：事件改繼承 `PointerEventHead`、加 `PickingMessage`、加第 4 節 World 端與 PK-7～PK-10、PK-4 改寫；照 picking P2 的事前宣告（冷庫 `docs/architecture/target/v2/picking-p2-declaration.zh-Hant.md`） 修訂 1，使用者 2026-12-11 動工前核准〔HANDOFF `v8-arch-gyo2-1211-picking-p2-start`〕）；2026-12-12（`v8-arch-gyo2-picking-p2`：P1 加 `CancelDrag`、`Leave`、`PickingState::LocationOf`、`CancelPointers`，拿掉 `IsDragging`；World 端加 `PickingSwitch`、`PickingPostInputSet`、`UpdatePickingRun`，`defaultInputMapping` 改成掛載選項、資料檔只留調校值，停用與重新開啟的那一幀收尾與補位置；使用者定 Q2～Q5＝B〔HANDOFF `v8-arch-gyo2-1212-496-p2-q2-q5-b`〕，宣告第 12 節）。**P2 部分的最終文字在合併前核准時定**。

## 一個例子

背包打開，游標在口袋第 2 格上。backend 說「滑鼠下面有字（深度 0）、格子（深度 1）」，字寫了 `pickable: false`。`StepPicking` 合併、排序、照 `Pickable` 擋住，這一幀 hover 的是格子；上一幀是第 1 格，所以吐出第 1 格的 `PointerWentOut`、`PointerLeft`，第 2 格的 `PointerEntered`、`PointerWentOver`。按住、移超過門檻：`DragStarted`、`Dragged`；在第 3 格放開：`PointerReleased`、`Dropped{dropped＝第 2 格}`、`DragEnded`、`DragLeft`，沒有 `PointerClicked`。

```cpp
using namespace GYO::Engine::Picking;
PickingState state;                                         // 每個 World 一份（world_picking 的 Resource）
const EntityLookup lookup{.parentOf = ..., .pickableOf = ...};   // 讀 ChildOf、Pickable
const GestureSettings gestures = ...;                       // 只從資料填（world_picking 讀設定檔）
std::vector<PickingEvent> events =
    StepPicking(state, {.inputs = inputs, .hits = hits, .lookup = lookup, .settings = gestures});
for (const PickingEvent& e : events) { /* world_picking：照順序 Trigger 到 target，再寫成 PickingMessage */ }
bool active = state.IsPressed(button) && state.IsDirectlyHovered(button);   // 按著且在上面
```

這個 Module 不知道背包、格子，也不知道 UI、2D、3D：它只看實體、命中、`Pickable`、`ChildOf` 與指標的輸入。誰提供命中（backend）、事件寫到哪（Message、observer）是 World 端的事。

## 1. 位置與依賴

- `engine/modules/picking/`，`GYO::Picking`，`library_only`（不在任何 World 裡）。World 端是 `world_picking`（第 4 節）；backend 是 `world_ui` 內的 UI backend `PickUiNodes`（P3，[UI 頁](ui.zh-Hant.md)第 4.6 節；`world_ui` 依賴 `world_picking`，方向是 `world_ui → world_picking`）、`sprite_picking`（P5）、`physics_picking`（P6）（第 5 節）。
- 依賴：`GYO::Base`、`GYO::Math`、`GYO::Kernel`（`EntityId`、`ChildOf`）、`GYO::Time`；登記的 Module 依賴 `input`（`KeyModifiers`）、`camera`（`CameraTarget`）。不依賴 `ui`、`render`、`physics_3d`、任何 `world_*`（PK-6，連結由 `tests/common/picking/CMakeLists.txt` 的 `gyo_expect_links` 查）。
- 主參考：Bevy `bevy_picking`（`6a911653f`）。偏離與理由在宣告第 4.7 節（D1～D12）。

## 2. 型別與函式

### 2.1 指標（`Pointer.hpp`）

- `PointerId{kind: Mouse | Touch | Custom, index}`，有順序：`StepPicking` 依這個順序處理指標。`kMousePointer`＝`{Mouse, 0}`（Bevy `PointerId::Mouse`），`world_picking` 的滑鼠。
- `PointerButton{Primary, Secondary, Middle}`。
- `PointerLocation{target: CameraTarget, position}`：render target 與它的邏輯像素。
- `PointerInput{pointer, location（動作之後；Leave 是離開的地方）, action: Press | Release | Move | Cancel | CancelDrag | Leave, button, delta, modifiers, time}`，照發生的順序。時間來自輸入（backend 的時間戳），`StepPicking` 不讀時鐘。
  - `Cancel`：整個指標取消（Bevy `PointerAction::Cancel`）。
  - `CancelDrag`：只取消拖（Godot `ui_cancel`，`viewport.cpp:2310-2314`）；hover 不動。
  - `Leave`：指標不在任何地方了（游標離開視窗、觸控結束；Bevy 的 `PointerLocation` 為 `None`，`pointer.rs:184-189`；觸控指標被移除，`input.rs:285-303`）。不送 `PointerCancelled`：要的話，寫的人在它前面送 `Cancel`（或 `Release`），和 Bevy 觸控結束時先送 Release／Cancel 一樣。所有指標一視同仁。這一幀最後一則是 `Leave` 的指標，幀末被忘掉（和從沒見過一樣，連擊的紀錄也沒了；Bevy 移除觸控指標）。

### 2.2 命中（`Hits.hpp`）

- `PointerHits{pointer, order: PickOrder, picks: [(實體, HitData)]}`：backend 每個指標、每個排序組寫一份，不排序、不看 `Pickable`。
- `PickOrder{camera, layer, within}`：逐欄比，大的在上（Bevy 的 `f32` order 加 0.5 改成三個整數，D2）。
- `HitData{camera, depth, position?, normal?}`；`depth` 只在同一個 `PickOrder` 內比。
- `Pickable{blocksLower, hoverable}`：實體上的元件（P2 登記）。沒有它＝可 hover、擋住。
- `Hover{entity, hit}`：一個指標所在的實體。

### 2.3 事件（`Events.hpp`）

16 個型別，名字是 Bevy 的過去式（N22）：`PointerWentOver`、`PointerWentOut`、`PointerEntered`、`PointerLeft`、`PointerPressed{count}`、`PointerReleased`、`PointerClicked{duration, count}`、`PointerMoved`、`DragStarted{modifiers}`、`Dragged{distance, delta}`、`DragEnded{distance, cancelled}`、`DragEntered`、`DraggedOver`、`DragLeft`（三者帶 `dragged`）、`Dropped{dropped}`、`PointerCancelled`；`PickingEvent` 是它們的 `variant`。

- 每個事件繼承 `PointerEventHead{pointer, location, target, path}`（共用欄位只寫在 base；P2 由成員 `head` 改成繼承，使用者定）；`path` 是 `target` 沿 `ChildOf` 的祖先（父在前、根在後），走到重複的祖先就停（`ChildOf` 可以有環，和 Kernel 的傳播停在同一處），`target` 不存在時是空的。
- 兩路（PK-4）：事件的 struct 本身 Trigger 到 `target`；Message 是一個 `PickingMessage{PickingEvent event}`，包著同一個 struct（Kernel 一個型別只能登記一種角色，P2 宣告 Q1＝B）。以值傳 `PointerEventHead` 只會複製 base：一律傳具體型別或 `PickingEvent`。`PointerEntered`／`PointerLeft` 不宣告 `PropagateAlong`（不傳播；要傳給哪些祖先已由 `StepPicking` 算好），其他都宣告 `PropagateAlong = ChildOf`。`kInSummary = false` 寫在 base，所有事件都是。每個事件帶 `kName`（登記的名字）：`world_picking` 照 `PickingEvent` 的 variant 逐一登記，加進 variant 的事件就會登記。

### 2.4 `StepPicking`（`StepPicking.hpp`）

`StepPicking(state, {inputs, hits, lookup, settings}) → 有序的事件`。一幀：

1. 每個指標的位置＝這一幀它最後一則輸入的位置；從沒收過輸入的指標沒有位置，不建 hover，也沒有 hover 事件（先抓住也一樣）。這一幀最後一則輸入是 `Leave` 的指標，這一幀還在離開的地方（送得出 Out 段的事件），幀末被忘掉，直到下一則輸入。每個指標這一幀的輸入在這一步讀一次（有沒有 `Cancel`／`Leave`、放開了哪些鍵、最後一則是不是 `Leave`），後面各步只讀這份摘要。
2. hover：這一幀有 `Release`／`Cancel`／`Leave` 的指標放掉抓住；這一幀任何位置有 `Cancel` 或 `Leave` 的指標，命中全部不算（`Leave` 之後又移動也一樣，下一幀才照命中重建，和 `Cancel` 相同）；其餘命中依 `PickOrder` 大的先、`depth` 小的先、同深度照回報的先後；`hoverable` 的進 hover，`blocksLower` 就停；抓住中的指標只 hover 抓住的那一個。記下 hover 實體的祖先兩份：給 Entered／Left 的（上一幀記過的沿用）、給 `IsHovered` 的（照這一幀的 `ChildOf`）。
3. hover 事件：所有指標先跑完 Out 段，再一起跑 Over 段（Bevy `events.rs:768-770`）；段內指標依 `PointerId`。Out 段，上一幀 hover、這一幀不 hover 的：`PointerWentOut` → 不再被 hover 的它與祖先各一則 `PointerLeft`（用上一幀記下的祖先，由內往外）→ 拖過它的各一則 `DragLeft`。Over 段，這一幀 hover 的：拖著東西時，新拖過的各一則 `DragEntered`，已拖過的換成這一幀的 hit；上一幀沒 hover 的：新進的它與祖先各一則 `PointerEntered`（由外往內）→ `PointerWentOver`。共同的祖先不收 Entered／Left。這一幀拖要結束的鍵（它的 `Release`，或指標的 `Cancel`、`CancelDrag`、`Leave`）在這一步不動「拖過」：結束時的 `Dropped`／`DragLeft` 送給上一幀的目標，和 `Release`／`PointerClicked` 用上一幀 hover 一致（宣告 D9）。
4. 輸入事件（照輸入順序）：
   - `Press`：hover 的每個實體 `PointerPressed{count}`（連擊間隔內 +1），記下「從它開始按」與這個 `count`。
   - `Release`：上一幀 hover 的每個實體：從它開始按、而且沒有成為拖 → `PointerClicked{count}`（按下時定的 `count`，宣告 D10）；一律 `PointerReleased`。再來每個拖：拖過的各一則 `Dropped` → `DragEnded` → `DragLeft`。
   - `Move`（`delta` 非零）：從它開始按、離按下的位置**超過**門檻 → `DragStarted`（丟掉它的連擊紀錄）、hover 中的各一則 `DragEntered`；每個拖 `Dragged`、hover 中的各一則 `DraggedOver`；hover 的每個實體 `PointerMoved`。
   - `Cancel`：每個拖 `DragEnded{cancelled}` → 拖過的各一則 `DragLeft`，忘掉所有按下；最後上一幀 hover 的每個實體 `PointerCancelled`（這次取消的最後一則）。
   - `CancelDrag`：照輸入順序，這一則之前已在拖的鍵：每個拖 `DragEnded{cancelled}` → 拖過的各一則 `DragLeft`，忘掉這個鍵的按下（之後放開不算 click）；沒在拖的鍵與 hover 不動，不送 `PointerCancelled`。同一幀在它之後才開始的拖不受影響。
   - `Leave`：和 `Cancel` 一樣收掉拖與按下，不送 `PointerCancelled`。
5. 被拖的實體本身從不收 `DragEntered`／`DraggedOver`／`DragLeft`／`Dropped`（Q1＝A）。「拖過」是每個鍵一份的成員集合；排除本身在每一則拖的事件上做。

所以拖的收尾在每條路上都是 `Dropped`（只有放開）→ `DragEnded` → `DragLeft`。

`GestureSettings{dragThreshold, multiClickInterval}` 沒有預設值，只從資料填（PK-5）：Engine 的預設資料檔與作者那份由 `world_picking` 讀、逐欄覆蓋（研究頁第 4.6 節，P2）。`StepPicking` 不讀檔、不檢查範圍。

### 2.5 狀態與查詢（`PickingState.hpp`）

`PickingState` 只由 `StepPicking`、`Capture`、`ReleaseCapture` 改。

- `Hovered(pointer)`：這一幀 hover 的實體與 hit，最上面的在前。
- `IsDirectlyHovered(e)`：某個指標 hover `e` 本身（Bevy `DirectlyHovered`；Bevy 只看滑鼠，這裡彙總所有指標，宣告 D11）。
- `IsHovered(e)`：`e` 或它的子孫被 hover，祖先照這一幀的 `ChildOf`（CSS `:hover`，Bevy `Hovered`）。
- `IsPressed(e)`：某個指標的某個鍵從 `e` 開始按、還按著，移出去也算（CSS `:active`，研究 Q3＝A）。
- `LocationOf(pointer)`：指標在哪；從沒見過、或 `Leave` 之後被忘掉的指標沒有（Bevy 的 `PointerLocation`）。
- `CancelPointers(state, lookup)`（`StepPicking.hpp`）：每個有位置的指標依 `PointerId` 取消，等於一幀每個指標一則 `Cancel`、沒有命中：拖照常收尾、按下清掉、hover 離開、`PointerCancelled` 送給它 hover 的實體。`world_picking` 停用的那一幀用它。
- `Capture(pointer, e, hit)`／`ReleaseCapture(pointer)`：抓住期間只 hover `e`；`Release`、`Cancel`、`Leave` 自動放（Bevy `PointerCaptureMap`）；`CancelDrag` 不放（按下清掉，被抓住的不再被按著）。`world_ui` 用它抓住被按著的滑桿（P4）。

## 3. 不在本 Module

World 端（`world_picking`，第 4 節）；backend；`gyo.ui` 的焦點、hover 外觀、按鈕的觸發時點；滾輪、觸控、筆（觸控由作者寫 `PointerInput`，結束時送 `Release` 或 `Cancel` 再送 `Leave`）；拖的資料、能不能放、拖的預覽（遊戲的）。

## 4. World 端 `world_picking`（`engine/modules/world_picking`）

`GYO::WorldPicking`，`default=no`；依賴 `picking`、`input`、`camera`（`kMainTarget`、相機與射線）、`transform`（相機的 `GlobalTransform`，P5、P6 起）、`asset`、`world_asset`，私有 `json`；不依賴 `ui`、`render`、`physics_3d`、`window`（PK-10，連結由 `tests/common/world_picking/CMakeLists.txt` 的 `gyo_expect_links` 查）。

**一幀**（`PickingOptions::schedule`／`stage`，預設 Main／PreUpdate；四個公開 Set 依序接在 `input` 的 `InputSet` 之後，同 Bevy `PickingSystems` 的 Input、PostInput、Backend、Hover，PK-8）：

| System | 位置 | 做什麼 |
|---|---|---|
| `LoadPickingSettings` | `PickingInputSet`、`UpdatePickingRun` 之前；只在有 `PickingOptions::settings` 時掛 | 作者的檔讀完後逐欄蓋在 Engine 的上面；重載再套；重載失敗留舊值、`PickingSettingsState::failure` 寫原因；沒讀到或讀不了時 `PickingSettingsState::Usable()` 為假（`Waiting`／`Failed`）（PK-7）。P4 起是 `world_asset` 的模板 `LoadAuthorOverlay`（同 `world_ui` 的外觀與指標預設） |
| `UpdatePickingRun` | `PickingInputSet` 之前 | 這一幀 picking 跑不跑（`PickingSettingsState::Usable()` 且 `PickingSwitch::enabled`）、是不是開始或停下的那一幀，寫進私有的 `PickingRun`；這一幀其他 System 都讀這一份 |
| `MapPointerInput` | `PickingInputSet`；只在 `PickingOptions::defaultInputMapping`（預設 true）時掛 | `input` 的滑鼠 Message 依 `time` 合併（同時間：位置 → 按鍵 → 鍵盤 → 離開 → 失焦 → 丟事件），寫成滑鼠（`PointerId{Mouse, 0}`、`kMainTarget`）的 `PointerInput` |
| `UpdatePointerLocations` | `PickingPostInputSet` | 照順序把每則 `PointerInput` 的位置寫進 `PointerLocations`（含作者寫的指標）；`Leave` 拿掉那個指標的位置；picking 不跑時讀掉不寫，位置停在 picking 記著的 |
| `UpdatePointerRays` | `PickingPostInputSet`，`UpdatePointerLocations` 之後 | 清空 `PointerRays`，為每個有位置的指標 × 每台相機算一條射線（下面「指標射線」）；picking 不跑時是空的（PK-11） |
| （backend） | `PickingBackendSet`（`BackendMount`） | 讀 `PointerLocations` 或 `PointerRays`，寫 `PointerHits`（P3：`world_ui` 的 `PickUiNodes`；P5 `PickSprites`、P6 `PickColliders`，第 5 節） |
| `StepPickingEvents` | `PickingHoverSet` | 呼叫 `Picking::StepPicking`；每則事件先 Trigger、再寫 `PickingMessage`，同一個順序（PK-9） |
| `UpdatePickingInteraction` | `PickingHoverSet`，`StepPickingEvents` 之後 | 只寫作者掛了 `PickingInteraction` 的實體，值變了才寫 |

- **輸入的對應**：`CursorMoved` → `Move`（第一次、或離開後第一次，delta 為 0）；`MouseButtonInput` 左、右、中 → `Press`／`Release` 的 Primary、Secondary、Middle，`Back`／`Forward` 略過（同 Bevy）；`CursorLeft` → `Leave`；`KeyboardFocusLost`、`InputEventsDropped` → `Cancel`；`PickingSettings::cancelDragKey` 的按下（不是 repeat）→ `CancelDrag`（有沒有在拖由 `StepPicking` 照輸入順序判斷）。滑鼠不在視窗上時（還沒進來、或離開了）`Cancel`、`CancelDrag` 都不寫：它的 `Leave` 已收掉拖與按下，沒有可取消的，也就沒有假的位置。修飾鍵照最近一則 `KeyboardInput`，失焦與丟事件時清掉。滑鼠的位置、修飾鍵是 `MapPointerInput` 自己的 `Local`，不是 Resource。
- **讀事件的一方**：`world_ui` 的 `CollectUiPointer`（P4）和 picking 同 stage 時排在 `PickingHoverSet` 之後，讀這一幀的 `PickingMessage`；一般 `gyo.ui` 的指標只從這裡來（[UI 頁](ui.zh-Hant.md) UI-14、第 4.6 節）。
- **指標射線 `PointerRays`**（Bevy `RayMap`，`backend.rs:284-344`）：每個 `(pointer, camera)` 一筆 `Entry{pointer, camera, ray, length}`：`ray` 是世界座標的 `Math::Ray`，起點在近平面、方向正規化；`length` 是沿它到遠平面的距離（`Camera::ViewportToWorld` 的方向就是近到遠，正規化前的長度；Bevy 只存正規化的射線，sprite backend 再從正交投影算回長度，所以只收正交的 2D 相機。這裡留著長度，backend 不必看投影，宣告第 16 節 F11）。相機要 `Camera::active`、`ComputedCamera::valid`、`CameraTarget` 等於指標的 target、指標在它的邏輯視區裡（左、上含，右、下不含，邏輯像素＝實體像素 ÷ scale factor；Bevy 的 `Rect::contains` 含右、下，宣告 F10）；`ViewportToWorld` 失敗的相機沒有。讀的是上一幀畫出來的相機（`ComputedCamera`、`GlobalTransform` 在 PostUpdate 寫）。不分 2D、3D：backend 自己挑相機。**picking 不跑時是空的**：Bevy 留著最後一次的（`repopulate` 掛在有 run condition 的 `ProcessInput`、backend 照跑），但這裡的 backend 會回錯誤（`physics_picking`），而那時的命中本來就被丟掉（宣告第 16 節 F12）。介面：`All()`（依 `(pointer, camera)` 排序）、`Set(pointer, camera, ray, length＝無限)`（方向在這裡正規化，不能是零）、`Clear`。**作者的射線**（遊戲裡的監視器、工具的預覽面板：畫進貼圖的相機）在 `PickingPostInputSet` 之後、`PickingBackendSet` 之前 `Set`，同樣的契約；和 `UpdatePointerRays` 算的同一個 `(pointer, camera)` 時蓋過它；下一幀會被清掉，每幀自己放。
- **backend 的掛載**：`BackendMount(setup)` 給 `PickingOptions` 的 schedule、stage，放進 `PickingBackendSet`（Bevy `.in_set(PickingSystems::Backend)`），呼叫的一方可以再加 before／after；`PickingOptionsOf(setup)` 是 World 拿到的 `PickingOptions`，沒給就是預設。`world_ui` 的 `PickUiNodes`、`sprite_picking`、`physics_picking` 都用它。
- **作者寫的指標**：在 `PickingInputSet` 寫 `PointerInput`（`Custom`、`Touch` 指標）。`PickingOptions::defaultInputMapping` 為 false 時不掛 `MapPointerInput`，指標全由作者寫（和 `world_ui` 的 `UiOptions::defaultInputMapping` 一致）。要讀這一幀位置的作者 System 排在 `PickingPostInputSet` 之後。
- **停用與等待**：`PickingSettingsState::Usable()` 為假（作者的檔還沒讀到或讀不了）或 `PickingSwitch::enabled` 為 false 時，`StepPicking`、`UpdatePointerLocations` 讀掉這一幀的輸入與命中、不處理、狀態停在原地；重新開啟後不補送。跑不跑由 `UpdatePickingRun` 在 `PickingInputSet` 之前判一次，這一幀所有 System 看到的一樣；在那之後才改的 `PickingSwitch` 從下一幀算。`PickingSwitch` 是執行時的 Resource，沒有檔寫它，重載設定不會把它改回去（Bevy `PickingSettings::is_enabled`，`lib.rs:308-351`）。
  - **停用的那一幀**：`StepPickingEvents` 不處理這一幀的輸入，改為呼叫 `Picking::CancelPointers`，每個有位置的指標都取消：拖照常收尾、按下清掉、hover 離開。停用期間不會有東西卡在按下或 hover。
  - **重新開啟的那一幀**：`MapPointerInput` 先補一則滑鼠現在位置的 `Move`（delta 0），hover 照現在的位置重建；停用期間游標離開了視窗、而 picking 還記著滑鼠的位置時，改補一則 `Leave`（在 picking 記著的位置）。補的這一則帶最後一則 Message 的時間（picking 不讀時鐘）。作者的檔第一次讀到的那一幀也算開始，一樣補。作者的指標由作者自己補。
  - `MapPointerInput` 每幀都讀，只在 picking 執行時寫。這些判斷寫在 System 裡，不用 run condition（run condition 為假時 System 不跑，也就不讀）：讀掉才不會在重新開啟時讀到關掉期間留下的 Message（Kernel 的 Message 留到讀了為止）。
- **`path` 與傳播**：`path` 是 `StepPicking` 那一刻的 `ChildOf`；傳播走同步點套用完的 `ChildOf`。同一個 stage 裡有人在 `StepPicking` 之前用 Commands 改了父子，兩者才會不同。
- **`PickingInteraction`**：`Pressed`＝`IsPressed(e)`（從它開始按、還按著，移出去也算）；否則 `Hovered`＝`IsDirectlyHovered(e)`；否則 `None`。不自動插到被 hover 的實體上（Bevy 會插），只寫作者掛了的。是包著列舉的 struct：列舉不能宣告 `kInSummary`。

**設定 `gyo.picking_settings` v1**（`PickingSettings.hpp`）：只寫調校值。開關（`PickingSwitch`）與輸入對應（`PickingOptions::defaultInputMapping`）不在檔裡，寫了是不認得的欄位。Engine 那份是 `data/picking_settings.defaults.json`，建置時嵌進程式，寫齊所有欄位；作者那份（資產類型 `picking_settings`，`PickingSettingsLoader`，給了 `settings` 的產品自己登記）只寫要改的欄位。

| 欄位 | 型別、範圍 | Engine 的值 |
|---|---|---|
| `drag_threshold` | 數字，有限、≥ 0，邏輯像素 | `10` |
| `multi_click_interval` | 整數，≥ 0，毫秒 | `500` |
| `cancel_drag_key` | `input` 的鍵名（`KeyCodeName.hpp`，列舉的識別字；`Unidentified` 不能寫），或 `null`（不用鍵取消） | `"Escape"` |

錯誤說哪個檔、哪個欄位（JSON pointer）：不是 JSON、schema、version、不認得的欄位、型別、超出範圍、不認得的鍵名。`PickingSettings` 執行中可以直接改，下一幀生效；作者那份重載時再被檔的值蓋過。

## 5. backend：`sprite_picking`（P5）、`physics_picking`（P6）

兩個都 `default=no`，只在要用指標點 2D sprite 或 3D 物件的 World 掛。都用 `BackendMount` 掛進 `PickingBackendSet`、讀 `PointerRays`；都不看 `Pickable`、不在第一個擋住的停（報全部，擋住在 `StepPicking`，PK-3）；沒有命中的不寫。和 UI 的上下：同一台相機的 `gyo.ui`（收輸入的根）在 `PickOrder{camera.order, 1, root.order}`，sprite、collider 在 `{camera.order, 0, 0}`：UI 永遠在上、預設擋住；要讓指標穿過畫布打到世界，那個元素寫 `pickable: false`（P3 第 10 節）。**2D 與 3D 的相機不要同一個 `order`**：兩邊的命中會落在同一個 `PickOrder`，用不同空間的 depth（2D 是邏輯像素、3D 是公尺）互比（Bevy 同樣以 order 分組）。偏離 Bevy 與理由在宣告第 4.7 節（F0～F10）與第 16 節（F11、F12）。

**`sprite_picking`**（`engine/modules/sprite_picking`；Bevy `bevy_sprite/src/picking_backend.rs`）：依賴 `picking`、`world_picking`、`image`、`render`、`world_render`、`camera`、`transform`、`world_asset`（PK-14）。`PickSprites`：只用掛 `Camera2d` 的相機的射線，不論投影（`render` 在 2D 相機畫 sprite、不看投影；Bevy 只收正交的）；射線從近平面到 `length`（遠平面）那一段交 sprite 的平面（它的 `GlobalTransform` 的 z=0），交點在 `render` 的 `SpriteBounds`（畫的和點的同一個矩形；左、下含，右、上不含）裡、`RenderLayers` 和相機的相交（沒掛＝layer 0）、圖畫得出來（圖的資產還沒讀好的不點，Bevy 當 1×1 照算；沒有圖＝1×1；圖是另一個相機的畫面〔`CameraTarget`〕時照 `CameraTargetSizes` 裡那個 target 的大小，沒有大小的不點）就中。`HitData`：depth＝沿射線離近平面的距離，position＝世界座標的交點，normal＝sprite 的 +Z 轉到世界。回報順序照畫的先後由上往下：z 大的先、同 z 實體 id 大的先（`Queue2d` 同 z 照 id 小的先畫）；`StepPicking` 只用它分同深度的。3D 旋轉的 sprite（翻牌）照射線算；`Shape2d` 不點。畫與點不同的三個邊角（Bevy 相同或沒有這種圖）：`Queue2d` 以物件的原點決定整個 sprite 在不在近遠平面之間，picking 看交點，所以斜放的 sprite 跨在近、遠平面上時，畫出來的與點得到的範圍不同；有像素資料、但 `sprite_render` 不建貼圖的圖（cube 形狀、不支援的格式）不畫，picking 仍照圖的大小點；圖是另一個相機的畫面、但這個相機這一幀還看不到（[render 頁](render.zh-Hant.md) RD-35）時不畫，picking 仍照那個 target 的大小點。

**`physics_picking`**（`engine/modules/physics_picking`；avian、bevy_rapier 的 picking）：依賴 `picking`、`world_picking`、`physics_3d`、`camera`、`transform`（PK-14）。`PickColliders`：只用掛 `Camera3d` 的相機的射線，射線無限長，`physics_3d` 的 `RayHits` 報穿過的每個 collider（一個 collider 一筆；BoxSet 是最近的那一格；依 EntityId），姿態規則照 `physics_3d`（讀這一幀的 `Transform`、只看沒有 `ChildOf` 的實體、縮放要恰好 1）。`HitData`：depth＝離近平面的距離，position＝交點，normal＝表面的法線。作者要知道的：

- **縮放不是 1 的 collider**：`RayHits` 回 `UnsupportedScale`，`PickColliders` 回 `KernelError{SystemFailed}`，World 中斷、要重建（`WorldExecutor`）。縮放在射線測試之前、對每個 collider 查，所以 World 裡只要有一個、只要有一條射線就中斷，不論射線打不打得到它；和作者自己呼叫 `CastRay` 的後果一樣（`physics_3d` 把縮放的 collider 當成不支援的資料）。
- **相機在 collider 裡面**：射線起點在形狀內時，那個 collider 在 depth 0 命中、法線為零，預設擋住後面全部（avian、bevy_rapier 相同）。第一人稱的相機在玩家自己的 capsule 裡：給自己的身體掛 `Pickable{blocksLower = false, hoverable = false}`。
- **子實體上的 collider** 不在 Query 裡，點不到；所以 3D 的事件實際上沒有冒泡（點箱蓋傳不到箱子），等 `physics_3d` 支援子實體上的 collider。
- 打的是 collider，不是畫出來的 mesh：可點的東西要掛 `Collider`。mesh 射線的 backend 是待開卡（宣告第 13 節）。

**Esc**：`world_picking` 把 `cancel_drag_key`（Engine 那份 `"Escape"`）的按下寫成 `CancelDrag`，拖 sprite 或 3D 物件時按 Esc 會取消拖（P2 定的行為）。遊戲自己也用 Esc（關選單、暫停）時，在同一幀看 `DragEnded{cancelled}` 決定吃不吃這個 Esc（`world_ui` 的做法，[UI 頁](ui.zh-Hant.md) UI-14），或把 `cancel_drag_key` 設成別的鍵、`null`。picking 不知道遊戲的鍵，不替它決定。

## Design Invariants

- **PK-1 純**：`picking` 不開 World、不讀時鐘、不讀檔、不用全域狀態；同樣的狀態與輸入給同樣的事件與順序。
- **PK-2 target 只有實體**：命中、hover、事件的對象都是 `Kernel::EntityId`；事件不帶 payload、不問「能不能放」。
- **PK-3 合併與擋住照 Bevy**：`PickOrder` 大的先、同組 `depth` 小的先；`hoverable` 才進 hover，`blocksLower` 就停；沒有 `Pickable`＝兩者皆是。
- **PK-4 事件的 struct 兩路共用**：Trigger 送 struct 本身；Message 是一個 `PickingMessage{PickingEvent}`，包著同一個 struct，照 `StepPicking` 的先後。16 個事件繼承 `PointerEventHead`（`target` 與沿 `ChildOf` 的祖先 `path` 等共用欄位只寫在 base）；新增事件只寫 struct、加進 variant。`PointerEntered`／`PointerLeft` 不傳播，其他都傳播。
- **PK-5 規則值只從資料**：`GestureSettings` 沒有預設值；Engine 的程式碼不寫門檻與連擊間隔的數字。
- **PK-6 依賴**：`picking` 只依賴 `Base`、`Math`、`Kernel`、`Time`、`input`、`camera`；不依賴 `ui`、`render`、`physics_3d`、任何 `world_*`。
- **PK-7 設定只從資料、不退回**：`PickingSettings` 沒有預設值；Engine 那份寫齊（測試）、作者那份逐欄覆蓋；作者那份讀不了時 picking 不跑並回報，不用 Engine 的值代替。
- **PK-8 一幀的先後**：`InputSet` → `PickingInputSet` → `PickingPostInputSet`（指標位置）→ `PickingBackendSet` → `PickingHoverSet`；同一幀的事件在 `Update` 讀得到，observer 在 `PickingHoverSet` 那個 stage 的同步點收到。
- **PK-9 兩路同序**：observer 收到的與 `PickingMessage` 讀到的，是同一串事件、同樣的先後。
- **PK-10 依賴**：`world_picking` 只依賴 `picking`、`input`、`camera`、`transform`（P5、P6 起，相機的 `GlobalTransform`）、`asset`、`world_asset`、`json`；不依賴 `ui`、`render`、`physics_3d`、`window`、任何 backend。
- **PK-11 指標射線**：`PointerRays` 由 `world_picking` 在 `PickingPostInputSet`、`UpdatePointerLocations` 之後每幀重算：每個有位置的指標 × 每台 `active`、`valid`、`CameraTarget` 等於指標的 target、指標在它邏輯視區裡（半開）的相機，一條起點在近平面、方向正規化的射線（`ViewportToWorld`）和它到遠平面的長度；轉換失敗的沒有；picking 不跑時是空的。作者在 `PickingPostInputSet` 之後、`PickingBackendSet` 之前加的射線，backend 一樣用（方向在 `Set` 正規化）。
- **PK-12 sprite 的命中**（`sprite_picking`）：只用掛 `Camera2d` 的相機的射線（不論投影）；命中＝射線在近平面與它的長度（遠平面）之間交 sprite 平面，交點在 `SpriteBounds` 裡（左下含、右上不含），`RenderLayers` 相交，圖可畫；depth＝交點離近平面的距離；回報順序照畫的先後由上往下（z 大、id 大的先）；`PickOrder{camera.order, 0, 0}`。
- **PK-13 collider 的命中**（`physics_picking`）：只用掛 `Camera3d` 的相機的射線；從近平面出發穿過的每個 collider 各一筆（`RayHits`，姿態規則與錯誤照 `physics_3d`；起點在形狀內的 depth 0）；depth＝離近平面的距離；`PickOrder{camera.order, 0, 0}`；錯誤回給 System（World 中斷），不略過。
- **PK-14 依賴**：`sprite_picking` 只依賴 `picking`、`world_picking`、`image`、`render`、`world_render`、`camera`、`transform`、`world_asset`；`physics_picking` 只依賴 `picking`、`world_picking`、`physics_3d`、`camera`、`transform`；`world_picking` 不依賴任何 backend（PK-10 不變）；`physics_3d` 不依賴 picking。連結由各自測試目錄的 `gyo_expect_links` 查。
