# 指標交互（picking）Module（`engine/modules/picking`）

更新：2026-12-10（`v8-arch-gyo2-picking-p1`：新建；照 [picking P1 的事前宣告](picking-p1-declaration.zh-Hant.md)，使用者 2026-12-10 動工前核准修訂 0、Q1＝A〔HANDOFF `v8-arch-gyo2-1210-approve-485-start-q1-a`〕；上層是 picking 研究 #479 修訂 9）；2026-12-11（`v8-arch-gyo2-picking-p2`：事件改繼承 `PointerEventHead`、加 `PickingMessage`、加第 4 節 World 端與 PK-7～PK-10、PK-4 改寫；照 [picking P2 的事前宣告](picking-p2-declaration.zh-Hant.md) 修訂 1，使用者 2026-12-11 動工前核准〔HANDOFF `v8-arch-gyo2-1211-picking-p2-start`〕）。**P2 部分的最終文字在合併前核准時定**。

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

- `engine/modules/picking/`，`GYO::Picking`，`library_only`（不在任何 World 裡）。World 端是 `world_picking`（第 4 節）；backend 是 `world_ui` 內的 UI backend（P3）、`sprite_picking`（P5）、`physics_picking`（P6）。
- 依賴：`GYO::Base`、`GYO::Math`、`GYO::Kernel`（`EntityId`、`ChildOf`）、`GYO::Time`；登記的 Module 依賴 `input`（`KeyModifiers`）、`camera`（`CameraTarget`）。不依賴 `ui`、`render`、`physics_3d`、任何 `world_*`（PK-6，連結由 `tests/common/picking/CMakeLists.txt` 的 `gyo_expect_links` 查）。
- 主參考：Bevy `bevy_picking`（`6a911653f`）。偏離與理由在宣告第 4.7 節（D1～D12）。

## 2. 型別與函式

### 2.1 指標（`Pointer.hpp`）

- `PointerId{kind: Mouse | Touch | Custom, index}`，有順序：`StepPicking` 依這個順序處理指標。
- `PointerButton{Primary, Secondary, Middle}`。
- `PointerLocation{target: CameraTarget, position}`：render target 與它的邏輯像素。
- `PointerInput{pointer, location（動作之後）, action: Press | Release | Move | Cancel, button, delta, modifiers, time}`，照發生的順序。時間來自輸入（backend 的時間戳），`StepPicking` 不讀時鐘。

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

1. 每個指標的位置＝這一幀它最後一則輸入的位置；從沒收過輸入的指標沒有位置，不建 hover，也沒有 hover 事件（先抓住也一樣）。
2. hover：這一幀有 `Release`／`Cancel` 的指標放掉抓住；有 `Cancel` 的指標，命中全部不算；其餘命中依 `PickOrder` 大的先、`depth` 小的先、同深度照回報的先後；`hoverable` 的進 hover，`blocksLower` 就停；抓住中的指標只 hover 抓住的那一個。記下 hover 實體的祖先兩份：給 Entered／Left 的（上一幀記過的沿用）、給 `IsHovered` 的（照這一幀的 `ChildOf`）。
3. hover 事件：所有指標先跑完 Out 段，再一起跑 Over 段（Bevy `events.rs:768-770`）；段內指標依 `PointerId`。Out 段，上一幀 hover、這一幀不 hover 的：`PointerWentOut` → 不再被 hover 的它與祖先各一則 `PointerLeft`（用上一幀記下的祖先，由內往外）→ 拖過它的各一則 `DragLeft`。Over 段，這一幀 hover 的：拖著東西時，新拖過的各一則 `DragEntered`，已拖過的換成這一幀的 hit；上一幀沒 hover 的：新進的它與祖先各一則 `PointerEntered`（由外往內）→ `PointerWentOver`。共同的祖先不收 Entered／Left。這一幀拖要結束的鍵（它的 `Release`，或指標的 `Cancel`）在這一步不動「拖過」：結束時的 `Dropped`／`DragLeft` 送給上一幀的目標，和 `Release`／`PointerClicked` 用上一幀 hover 一致（宣告 D9）。
4. 輸入事件（照輸入順序）：
   - `Press`：hover 的每個實體 `PointerPressed{count}`（連擊間隔內 +1），記下「從它開始按」與這個 `count`。
   - `Release`：上一幀 hover 的每個實體：從它開始按、而且沒有成為拖 → `PointerClicked{count}`（按下時定的 `count`，宣告 D10）；一律 `PointerReleased`。再來每個拖：拖過的各一則 `Dropped` → `DragEnded` → `DragLeft`。
   - `Move`（`delta` 非零）：從它開始按、離按下的位置**超過**門檻 → `DragStarted`（丟掉它的連擊紀錄）、hover 中的各一則 `DragEntered`；每個拖 `Dragged`、hover 中的各一則 `DraggedOver`；hover 的每個實體 `PointerMoved`。
   - `Cancel`：每個拖 `DragEnded{cancelled}` → 拖過的各一則 `DragLeft`；最後上一幀 hover 的每個實體 `PointerCancelled`（這次取消的最後一則）。
5. 被拖的實體本身從不收 `DragEntered`／`DraggedOver`／`DragLeft`／`Dropped`（Q1＝A）。「拖過」是每個鍵一份的成員集合；排除本身在每一則拖的事件上做。

所以拖的收尾在每條路上都是 `Dropped`（只有放開）→ `DragEnded` → `DragLeft`。

`GestureSettings{dragThreshold, multiClickInterval}` 沒有預設值，只從資料填（PK-5）：Engine 的預設資料檔與作者那份由 `world_picking` 讀、逐欄覆蓋（研究頁第 4.6 節，P2）。`StepPicking` 不讀檔、不檢查範圍。

### 2.5 狀態與查詢（`PickingState.hpp`）

`PickingState` 只由 `StepPicking`、`Capture`、`ReleaseCapture` 改。

- `Hovered(pointer)`：這一幀 hover 的實體與 hit，最上面的在前。
- `IsDirectlyHovered(e)`：某個指標 hover `e` 本身（Bevy `DirectlyHovered`；Bevy 只看滑鼠，這裡彙總所有指標，宣告 D11）。
- `IsHovered(e)`：`e` 或它的子孫被 hover，祖先照這一幀的 `ChildOf`（CSS `:hover`，Bevy `Hovered`）。
- `IsPressed(e)`：某個指標的某個鍵從 `e` 開始按、還按著，移出去也算（CSS `:active`，研究 Q3＝A）。
- `Capture(pointer, e, hit)`／`ReleaseCapture(pointer)`：抓住期間只 hover `e`；`Release`、`Cancel` 自動放（Bevy `PointerCaptureMap`）。

## 3. 不在本 Module

World 端（`world_picking`，第 4 節）；backend；`gyo.ui` 的焦點、hover 外觀、按鈕的觸發時點；滾輪、觸控、筆、拿掉指標；拖的資料、能不能放、拖的預覽（遊戲的）。

## 4. World 端 `world_picking`（`engine/modules/world_picking`）

`GYO::WorldPicking`，`default=no`；依賴 `picking`、`input`、`camera`（`kMainTarget`）、`asset`、`world_asset`，私有 `json`；不依賴 `ui`、`render`、`physics_3d`、`window`（PK-10，連結由 `tests/common/world_picking/CMakeLists.txt` 的 `gyo_expect_links` 查）。

**一幀**（`PickingOptions::schedule`／`stage`，預設 Main／PreUpdate；三個公開 Set 依序接在 `input` 的 `InputSet` 之後，PK-8）：

| System | 位置 | 做什麼 |
|---|---|---|
| `LoadPickingSettings` | `PickingInputSet` 之前；只在有 `PickingOptions::settings` 時掛 | 作者的檔讀完後逐欄蓋在 Engine 的上面；重載再套；重載失敗留舊值、`PickingSettingsState::failure` 寫原因；沒讀到時 `ready` 維持 false（PK-7） |
| `MapPointerInput` | `PickingInputSet` | `input` 的滑鼠 Message 依 `time` 合併（同時間：位置 → 按鍵 → 鍵盤 → 離開 → 失焦 → 丟事件），寫成滑鼠（`PointerId{Mouse, 0}`、`kMainTarget`）的 `PointerInput` |
| `UpdatePointerLocations` | `PickingInputSet` 之後、`PickingBackendSet` 之前 | 每個指標這一幀最後的位置寫進 `PointerLocations`（含作者寫的指標）；游標離開視窗後拿掉滑鼠的位置 |
| （backend） | `PickingBackendSet` | 讀 `PointerLocations`，寫 `PointerHits`（P3、P5、P6） |
| `StepPickingEvents` | `PickingHoverSet` | 呼叫 `Picking::StepPicking`；每則事件先 Trigger、再寫 `PickingMessage`，同一個順序（PK-9） |
| `UpdatePickingInteraction` | `PickingHoverSet`，`StepPickingEvents` 之後 | 只寫作者掛了 `PickingInteraction` 的實體，值變了才寫 |

- **輸入的對應**：`CursorMoved` → `Move`（第一次、或離開後第一次，delta 為 0）；`MouseButtonInput` 左、右、中 → `Press`／`Release` 的 Primary、Secondary、Middle，`Back`／`Forward` 略過（同 Bevy）；`CursorLeft`、`KeyboardFocusLost`、`InputEventsDropped` → `Cancel`；`PickingSettings::cancelDragKey` 的按下（不是 repeat）→ 滑鼠**正在拖**時 `Cancel`。「正在拖」讀上一幀的 `PickingState`：同一幀才開始的拖，這一則取消鍵不取消。修飾鍵照最近一則 `KeyboardInput`，失焦與丟事件時清掉。
- **作者寫的指標**：在 `PickingInputSet` 寫 `PointerInput`（`Custom` 指標）。`defaultInputMapping` 關掉時 `MapPointerInput` 什麼都不寫，指標全由作者寫。
- **停用與等待**：`PickingSettingsState::ready` 為 false（作者的檔還沒讀到）或 `PickingSettings::enabled` 為 false 時，`StepPicking` 讀掉這一幀的輸入與命中、不處理、狀態停在原地；重新開啟後不補送。`MapPointerInput` 每幀都讀，只在 picking 執行且 `defaultInputMapping` 開著時寫。這些判斷寫在 System 裡，不用 run condition：讀掉才不會在重新開啟時讀到關掉期間留下的 Message。
- **`path` 與傳播**：`path` 是 `StepPicking` 那一刻的 `ChildOf`；傳播走同步點套用完的 `ChildOf`。同一個 stage 裡有人在 `StepPicking` 之前用 Commands 改了父子，兩者才會不同。
- **`PickingInteraction`**：`Pressed`＝`IsPressed(e)`（從它開始按、還按著，移出去也算）；否則 `Hovered`＝`IsDirectlyHovered(e)`；否則 `None`。不自動插到被 hover 的實體上（Bevy 會插），只寫作者掛了的。是包著列舉的 struct：列舉不能宣告 `kInSummary`。

**設定 `gyo.picking_settings` v1**（`PickingSettings.hpp`）：Engine 那份是 `data/picking_settings.defaults.json`，建置時嵌進程式，寫齊所有欄位；作者那份（資產類型 `picking_settings`，`PickingSettingsLoader`，給了 `settings` 的產品自己登記）只寫要改的欄位。

| 欄位 | 型別、範圍 | Engine 的值 |
|---|---|---|
| `enabled` | bool | `true` |
| `default_input_mapping` | bool | `true` |
| `drag_threshold` | 數字，有限、≥ 0，邏輯像素 | `10` |
| `multi_click_interval` | 整數，≥ 0，毫秒 | `500` |
| `cancel_drag_key` | `input` 的鍵名（`KeyCodeName.hpp`，列舉的識別字；`Unidentified` 不能寫），或 `null`（不用鍵取消） | `"Escape"` |

錯誤說哪個檔、哪個欄位（JSON pointer）：不是 JSON、schema、version、不認得的欄位、型別、超出範圍、不認得的鍵名。`PickingSettings` 執行中可以直接改，下一幀生效。

## Design Invariants

- **PK-1 純**：`picking` 不開 World、不讀時鐘、不讀檔、不用全域狀態；同樣的狀態與輸入給同樣的事件與順序。
- **PK-2 target 只有實體**：命中、hover、事件的對象都是 `Kernel::EntityId`；事件不帶 payload、不問「能不能放」。
- **PK-3 合併與擋住照 Bevy**：`PickOrder` 大的先、同組 `depth` 小的先；`hoverable` 才進 hover，`blocksLower` 就停；沒有 `Pickable`＝兩者皆是。
- **PK-4 事件的 struct 兩路共用**：Trigger 送 struct 本身；Message 是一個 `PickingMessage{PickingEvent}`，包著同一個 struct，照 `StepPicking` 的先後。16 個事件繼承 `PointerEventHead`（`target` 與沿 `ChildOf` 的祖先 `path` 等共用欄位只寫在 base）；新增事件只寫 struct、加進 variant。`PointerEntered`／`PointerLeft` 不傳播，其他都傳播。
- **PK-5 規則值只從資料**：`GestureSettings` 沒有預設值；Engine 的程式碼不寫門檻與連擊間隔的數字。
- **PK-6 依賴**：`picking` 只依賴 `Base`、`Math`、`Kernel`、`Time`、`input`、`camera`；不依賴 `ui`、`render`、`physics_3d`、任何 `world_*`。
- **PK-7 設定只從資料、不退回**：`PickingSettings` 沒有預設值；Engine 那份寫齊（測試）、作者那份逐欄覆蓋；作者那份讀不了時 picking 不跑並回報，不用 Engine 的值代替。
- **PK-8 一幀的先後**：`InputSet` → `PickingInputSet` → 指標位置 → `PickingBackendSet` → `PickingHoverSet`；同一幀的事件在 `Update` 讀得到，observer 在 `PickingHoverSet` 那個 stage 的同步點收到。
- **PK-9 兩路同序**：observer 收到的與 `PickingMessage` 讀到的，是同一串事件、同樣的先後。
- **PK-10 依賴**：`world_picking` 只依賴 `picking`、`input`、`camera`、`asset`、`world_asset`、`json`；不依賴 `ui`、`render`、`physics_3d`、`window`、任何 backend。
