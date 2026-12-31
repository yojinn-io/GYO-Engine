<!-- batch: old-architecture-target-v2 -->
# 事前宣告：picking P1——`picking` 函式庫（型別與 `StepPicking` 純函式）（`v8-arch-gyo2-picking-p1`）

更新：2026-12-10（新頁）。Owner：架構（GYO2 主會話開的任務卡，HANDOFF `v8-arch-gyo2-1210-open-picking-p1`，使用者原話「開卡」）。**狀態：實作完成、待合併前核准（修訂 2 照兩份審查改了實作與本頁，改動見修訂紀錄與第 4.7 節 D9～D12）。動工前核准：2026-12-10 使用者核准修訂 0，Q1＝A；原話「核准 #485，Q1 選 A；#482 選 B」，主會話轉交，HANDOFF `v8-arch-gyo2-1210-approve-485-start-q1-a`）**。
屬上段（新 Module 的公開介面：指標、命中、事件型別、`StepPicking` 的契約），所以先交宣告、核准後才寫程式。

上層：picking 研究 #479 修訂 9（分支 `claude/angry-proskuriakova-41be18`，`docs/architecture/target/v2/research/picking-module-research.zh-Hant.md`）的收尾摘要與第 8 節 P1 列。Q1～Q7、Q4-補都已由使用者定（研究頁第 9 節；HANDOFF `v8-arch-gyo2-1210-479-*`），本頁不重開。

**用詞**：「卡片判」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可以推翻。「Bevy」＝`~/Code/GitHome/bevy` `6a911653f` 的 `crates/bevy_picking`，路徑從該 crate 的 `src/` 算起。

## 0. 根據與讀的版本、時間估計

- 程式：`origin/gyo2` `cb9023ae4`。
  - Kernel：`EntityId` 是 `std::uint64_t`（`engine/ecs/entity_store/include/engine/entity_store/EntityId.hpp:11`）；`ChildOf{parent}`（`engine/ecs/kernel/include/engine/kernel/Relationship.hpp:193-198`）；Message 型別的 `kInSummary`（`Hash.hpp:102-106`）。
  - `input`：`KeyModifiers`（`engine/modules/input/include/engine/input/Input.hpp:70-76`）；滑鼠事件帶 `Time::TimePoint time`（`:107-114`、`:120-124`）。
  - `camera`：`CameraTarget`（`kMainTarget`＝0 是主視窗，`engine/modules/camera/include/engine/camera/Camera.hpp:53-64`）。
  - 時間：`Time::TimePoint`、`Time::Duration`（`engine/core/time/include/engine/time/MonotonicClock.hpp:18-20`）。
  - 同型的「純函式庫＋World 端」：`ui`／`world_ui`、`timeline`／`world_timeline`（`config/modules.csv:10`、`:28`、`:40-41`）；新 Module 的檔案組照 `animation` 的首次提交 `69ad18fa5`（`modules.csv` 一列、`README.md` 一列、Module 頁、`engine/modules/<名>/`、`tests/common/<名>/`、`mutations.json`）。
- Kernel 傳播 #481 的宣告修訂 1（分支 `claude/gyo2-kernel-event-propagation-9241d9` `6b1a7be55`）：事件型別上的 `using PropagateAlong = ChildOf;`（第 5.1 節）、`OriginalTarget()`、`StopPropagation()`、環的處理（第 5.7 節：走過的實體再出現就停）。
- Bevy：`events.rs`（事件型別 `:173-560`、`PointerButtonState` `:619-640`、`pointer_events` 的順序說明 `:768-815`、本體 `:816-1312`、測試 `enter_leave_events` `:1384-1570`）；`hover.rs`（`generate_hovermap` `:141-170`、抓住 `:85-110`、`:172-195`、合併排序 `:226-262`、擋住 `:265-299`、`PickingInteraction` `:304-312`、`Hovered`／`DirectlyHovered` `:417-441`、測試 `:519-866`）；`lib.rs`（`Pickable` `:199-256`、`PickingSettings` `:317-360`）。
- **估時**：宣告 3～4 h（本頁）；實作 **11 h**（研究估 10 h，加第 4.7 節兩處偏離與 Q1 約 1 h；分步見第 9 節）。**停止條件**：實作超過 16.5 h（1.5 倍），或單一問題超過 2 h，停下回報。

## 1. 先用遊戲講

背包打開，游標在口袋第 2 格上。

1. backend（P3，不在本批）說：「滑鼠下面有 `pocket_label`（深度 0）、`pocket_cell`（深度 1）」。`StepPicking` 合併、排序，`pocket_label` 是 `pickable: false`（不可 hover、不擋）、`pocket_cell` 擋住 → 這一幀滑鼠 hover 的是 `pocket_cell`。上一幀 hover 的是第 1 格 → 依序吐出：第 1 格 `PointerWentOut`、`PointerLeft`；第 2 格 `PointerEntered`、`PointerWentOver`。清單和背包面板是兩格共同的祖先，收不到 Entered／Left，但 Over／Out 的 `path` 裡有它們（要冒泡的人沿 `path` 找）。
2. 按住左鍵：`PointerPressed{count=1}`。往右移 6 px：什麼都不吐（沒超過門檻）。再移到 14 px：`DragStarted`、`Dragged{distance=(14,0)}`、`PointerMoved`。
3. 移到背包第 3 格上：`PointerWentOut`／`PointerLeft`（第 2 格）、`DragEntered{目標＝第 3 格, dragged＝第 2 格}`、`PointerEntered`、`PointerWentOver`（第 3 格）。
4. 放開：`PointerReleased`、`Dropped{目標＝第 3 格, dropped＝第 2 格}`、`DragEnded`、`DragLeft`。沒有 `PointerClicked`（拖過了，Q5 A）。
5. 如果是拖到一半按 Esc（P2 把它變成 `Cancel`）：`DragEnded{cancelled=true}`、`PointerCancelled`，沒有 `Dropped`；遊戲什麼都不送。

`StepPicking` 不知道「背包」「格子」，只看實體、深度、`Pickable`、`ChildOf` 與指標的輸入；2D 卡牌、3D 物件換一個 backend 就是同一套。

## 2. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| picking 做成 Module，2D、3D、UI 共用；P1 是純函式庫，不開 World、不等 #481／#482 | 使用者（研究 #479、HANDOFF `-1210-open-picking-p1`） | 整份 |
| target 只有實體（Q1＝B） | 使用者（`-1210-482-ui-node-model-b`） | 第 4.2 節 `HitData`、事件的 `target` |
| 兩路都發：Message 帶 `ChildOf` 祖先 `path`、Trigger 沿 `ChildOf` 傳播；Entered／Left 不傳播（Q2＝C） | 使用者（`-1210-479-q2-c-and-kernel-propagation`） | 第 4.6 節 |
| pressed＝從它開始按、按住期間（Q3＝A） | 使用者（`-1210-479-q3-a-pressed`） | 第 4.4 節 `IsPressed` |
| 拖的門檻（Engine 預設 10 邏輯 px，在資料）、拖後不發 click（Q5＝A） | 使用者（`-1210-479-q5-a-defaults-in-data`） | 第 4.3 節第 4 步、第 4.5 節 |
| 預設值全部寫在資料，Engine 附預設資料檔、作者逐欄覆蓋、程式碼不寫數字；所有 Module 適用 | 使用者（`-1210-479-q5-a-defaults-in-data`、`-1210-defaults-in-data-all-modules`；批次表〈每批的設計審查〉第 6 項） | 第 4.5 節 |
| ECS 以 Bevy 為主參考，偏離寫衝突點與膠水量 | 使用者（`bevy-primary-reference`；批次表〈每批的設計審查〉第 5 項） | 第 4.7 節 |
| 事件名用過去式（N22）；名字照研究頁第 4.4 節的對照表 | 使用者（N22）；研究頁 | 第 4.2 節 |
| 測試保護機制、不防誤用；不加擋誤用的守衛 | 使用者（AGENTS §3、`tests-protect-mechanism-by-layer`） | 第 7、8 節 |
| Kernel 允許 `ChildOf` 有環（DI-KS 31），傳播遇到走過的實體就停（#481 第 5.7 節） | Kernel 宣告；#481 | 第 4.3 節 `path` 的走法 |

## 3. 別家對照（摘要；細節在研究頁第 3 節）

| 項目 | Bevy（主參考） | Godot | uGUI | DOM | 本批 |
|---|---|---|---|---|---|
| 狀態機在哪 | `pointer_events` 是 System（`events.rs:816`），測它要開 App | `Viewport` 內部 | `EventSystem` 每幀 | 瀏覽器 | 純函式 `StepPicking`；P2 用 System 包 |
| 合併與擋住 | `order` 大的先、同組 `depth` 小的先、`Pickable` 擋住（`hover.rs:226-299`） | GUI 先、物理後 | 一個 comparator，取第一個 | DOM 樹 | 照 Bevy，`order` 改三個整數（第 4.7 節） |
| Enter／Leave | 只給沒和上一幀共用的節點（`events.rs:876-915`、`:983-1023`） | `_SELF` 與含祖先兩種 | 到共同祖先為止 | enter/leave 不冒泡 | 照 Bevy；順序定為 DOM 的（外→內、內→外，第 4.7 節） |
| click | 放開時、上一幀 hover、這個指標按過（`events.rs:1085-1112`） | 放開送 `mouse_focus` | 同一物件、`eligibleForClick` | down／up 的共同祖先 | 照 Bevy，加「沒成為拖」（Q5） |
| 拖的門檻 | 無（第一次移動，`events.rs:1167-1195`） | `len > drag_threshold`（`scene/main/viewport.cpp:2072`，Godot `94fc09c`） | `>=`〔研究頁引 GitHub〕 | 瀏覽器的值 | 照 Godot 的 `>`，值從資料（Q5） |
| 取消 | `Cancel` 送給當下 hover，但同一幀的 hover 已把被取消的指標清空（`hover.rs:231-244`），所以 `PointerCancel` 送不到任何實體、拖的狀態被清掉卻沒有 `DragEnd`（`events.rs:1294-1311`）〔讀碼推論，沒跑〕 | 拖時 `ui_cancel` 取消 | 觸控 Canceled 給空命中 | `pointercancel`、`dragend` | `DragEnded{cancelled}`、無 `Dropped`，最後 `PointerCancelled` 給上一幀 hover（第 4.7 節） |
| 抓住 | `PointerCaptureMap`，放開或取消自動放（`hover.rs:85-110`、`:172-195`） | `mouse_focus` 隱含 | `pointerPress` 期間 | `setPointerCapture` | 照 Bevy |

## 4. 設計

### 4.1 Module 位置、名字、依賴

| 項目 | 內容 |
|---|---|
| 名字 | `picking`（研究頁第 4.1 節）；`config/modules.csv` 一列：`picking,modules/picking,GYO::Picking,…,yes,no,input;camera,,,` |
| 位置 | `engine/modules/picking/`：`include/engine/picking/Pointer.hpp`（指標與輸入）、`Hits.hpp`（命中、`Pickable`、`PickOrder`）、`Events.hpp`（事件型別）、`PickingState.hpp`（狀態、查詢、抓住）、`StepPicking.hpp`（設定型別與 `StepPicking`）；`src/` 放實作 |
| namespace | `GYO::Engine::Picking`（同 `GYO::Engine::Ui`） |
| 種類 | `library_only=yes`、`default=no`（同 `ui`、`timeline`）；不在任何 World 裡，P2 的 `world_picking` 是它的 World 端 |
| 依賴 | `GYO::Base`、`GYO::Math`、`GYO::Kernel`（`EntityId`、`ChildOf`）、`GYO::Time`；登記的 Module 依賴：`input`（只取 `KeyModifiers`）、`camera`（只取 `CameraTarget`）。**不依賴** `ui`、`render`、`physics_3d`、任何 `world_*`（研究頁第 4.1 節） |
| 測試 | `tests/common/picking/`：`gyo_picking_tests`（doctest，ctest 標籤 `cpu`）；`mutations.json` |
| 文件 | 新 Module 頁 `docs/architecture/target/v2/picking.zh-Hant.md`（Design Invariants 定稿、作者看的契約）；`README.md` 一列；dev_log |

### 4.2 公開型別

```cpp
namespace GYO::Engine::Picking {

// ---- Pointer.hpp
struct PointerId final {                         // Bevy PointerId (pointer.rs:30)
    enum class Kind : std::uint8_t { Mouse, Touch, Custom };
    Kind kind = Kind::Mouse;
    std::uint64_t index = 0;                     // Touch: the platform's finger id; Custom: the author's number
    friend auto operator<=>(const PointerId&, const PointerId&) = default;
};
enum class PointerButton : std::uint8_t { Primary, Secondary, Middle };   // Bevy PointerButton (pointer.rs:165)

struct PointerLocation final {                   // Bevy Location (pointer.rs:216)
    Camera::CameraTarget target{};               // the render target the position is in (kMainTarget: the main window)
    Math::Vec2 position{};                       // logical pixels of that target
};

struct PointerInput final {                      // Bevy PointerInput (pointer.rs:284); in order per pointer
    enum class Action : std::uint8_t { Press, Release, Move, Cancel };  // P2 修訂 3 加 CancelDrag、Leave（見修訂紀錄）
    PointerId pointer;
    PointerLocation location;                    // after the action
    Action action = Action::Move;
    PointerButton button = PointerButton::Primary;   // Press, Release
    Math::Vec2 delta{};                          // Move
    Input::KeyModifiers modifiers{};             // held at the action (Shift-drag splits a stack, #474)
    Time::TimePoint time{};                      // when it happened (the backend's stamp), for multi-click
};

// ---- Hits.hpp
struct HitData final {                           // Bevy HitData (backend.rs)
    Kernel::EntityId camera = 0;
    float depth = 0.0F;                          // compared only within one PickOrder
    std::optional<Math::Vec3> position;
    std::optional<Math::Vec3> normal;
};
struct Pickable final {                          // Bevy Pickable (lib.rs:199); a component on the entity (P2)
    bool blocksLower = true;
    bool hoverable = true;
};
struct PickOrder final {                         // compared lexicographically, the larger first (4.7)
    std::int32_t camera = 0;
    std::int32_t layer = 0;                      // 0: the camera's world; 1: UI drawn over it
    std::int32_t within = 0;                     // UI: the root's order
    friend auto operator<=>(const PickOrder&, const PickOrder&) = default;
};
struct PointerHits final {                       // Bevy PointerHits (backend.rs:93-116); a Message in P2
    static constexpr bool kInSummary = false;
    PointerId pointer;
    PickOrder order;
    std::vector<std::pair<Kernel::EntityId, HitData>> picks;   // unordered
};

// ---- Events.hpp: one type serves both roads (Message and Trigger, 4.6)
struct PointerEventHead final {
    PointerId pointer;
    PointerLocation location;
    Kernel::EntityId target = 0;                 // the entity the event is about
    std::vector<Kernel::EntityId> path;          // target's ancestors along ChildOf: parent first, root last
};
struct PointerWentOver  { using PropagateAlong = Kernel::ChildOf; static constexpr bool kInSummary = false;
                          PointerEventHead head; HitData hit; };
struct PointerWentOut   { /* same as PointerWentOver */ };
struct PointerEntered   { static constexpr bool kInSummary = false;      // no PropagateAlong (Q2 C)
                          PointerEventHead head; HitData hit; bool directlyHovered; };  // Bevy is_in_bounds
struct PointerLeft      { /* as PointerEntered; directlyHovered = was directly hovered (Bevy was_in_bounds) */ };
struct PointerPressed   { /* propagates */ PointerEventHead head; PointerButton button; HitData hit; std::uint8_t count; };
struct PointerReleased  { /* propagates */ PointerEventHead head; PointerButton button; HitData hit; };
struct PointerClicked   { /* propagates */ PointerEventHead head; PointerButton button; HitData hit;
                          Time::Duration duration; std::uint8_t count; };
struct PointerMoved     { /* propagates */ PointerEventHead head; HitData hit; Math::Vec2 delta; };
struct DragStarted      { /* propagates */ PointerEventHead head; PointerButton button; HitData hit;
                          Input::KeyModifiers modifiers; };            // the modifiers at the move that started it
struct Dragged          { /* propagates */ PointerEventHead head; PointerButton button;
                          Math::Vec2 distance; Math::Vec2 delta; };     // distance: from the press point
struct DragEnded        { /* propagates */ PointerEventHead head; PointerButton button;
                          Math::Vec2 distance; bool cancelled; };
struct DragEntered      { /* propagates */ PointerEventHead head; PointerButton button; Kernel::EntityId dragged; HitData hit; };
struct DraggedOver      { /* as DragEntered */ };
struct DragLeft         { /* as DragEntered */ };
struct Dropped          { /* propagates */ PointerEventHead head; PointerButton button; Kernel::EntityId dropped; HitData hit; };
struct PointerCancelled { /* propagates */ PointerEventHead head; HitData hit; };

using PickingEvent = std::variant<PointerWentOver, PointerWentOut, PointerEntered, PointerLeft, PointerPressed,
    PointerReleased, PointerClicked, PointerMoved, DragStarted, Dragged, DragEnded, DragEntered, DraggedOver,
    DragLeft, Dropped, PointerCancelled>;
}
```

- 名字一對一照研究頁第 4.4 節的對照表（Bevy `PointerOver` → `PointerWentOver` …）。欄位照 Bevy 各型別（`events.rs:173-560`）；多的只有 `path`（Q2 C 的 Message 那一路）、`DragStarted::modifiers`（研究頁第 4.2 節）、`DragEnded::cancelled`（第 4.7 節）。
- `PointerEventHead` 用組合、不用繼承：事件型別保持聚合（aggregate），P2 拿它當 Kernel 的 Message 與 Trigger 事件時不必處理基底類別。
- 滾輪（`PointerScroll`）不在本批（研究頁第 4.4 節：沒有點名的需求）。

### 4.3 `StepPicking` 的契約

```cpp
// What StepPicking reads of the World. P2 fills it from Query<ChildOf> and Query<Pickable>.
struct EntityLookup final {
    std::function<std::optional<Kernel::EntityId>(Kernel::EntityId)> parentOf;   // nullopt: no parent / gone
    std::function<std::optional<Pickable>(Kernel::EntityId)> pickableOf;          // nullopt: no component
};

struct StepInput final {
    std::span<const PointerInput> inputs;        // this frame's, in the order they happened
    std::span<const PointerHits> hits;           // this frame's, from every backend
    const EntityLookup& lookup;
    const GestureSettings& settings;             // 4.5
};

// One frame (Bevy's generate_hovermap followed by pointer_events). Updates state, returns the events in the order
// they are to be delivered.
[[nodiscard]] std::vector<PickingEvent> StepPicking(PickingState& state, const StepInput& input);
```

**純**：不讀時鐘（時間只來自 `PointerInput::time`）、不讀檔、不開 World、不用全域；同樣的 `state` 與輸入，吐出同樣的事件、同樣的順序。這是 Bevy 沒有、GYO 要的（雜湊順序在 Bevy 裡會讓多個 hover 實體的事件順序不固定，第 4.7 節）。

**一幀的步驟**（照 Bevy；括號是出處）：

1. **位置**：每個指標的位置＝這一幀它最後一則 `PointerInput` 的 `location`，沒有就沿用狀態裡的。從沒收過輸入的指標沒有位置，它的命中不算（Bevy 取不到位置時 `continue`，`events.rs:857-863`、`:941-947`）。
2. **hover**（`hover.rs:141-170`）：
   1. 上一幀的 hover 移到「上一幀」，這一幀的清空（`reset_maps`）。
   2. 這一幀有 `Release` 或 `Cancel` 的指標放掉抓住（`:172-185`）。
   3. 這一幀有 `Cancel` 的指標，它的命中全部不算（`:231-244`）。
   4. 同一指標的命中依 `PickOrder` 分組（相同的併在一起），組內依 `depth` 由小到大、相同時照輸入的先後（穩定排序）（`:242-262`）。
   5. 從 `PickOrder` 最大的組往下走：`pickableOf` 給 `nullopt` 的實體算 hover、擋住；有 `Pickable` 的，`hoverable` 才進 hover，`blocksLower` 就停（`:265-299`）。hover 的結果照走的順序存（最上面的在前）。
   6. 抓住中的指標，hover 換成只有抓住的那一個（`:188-195`）。
   7. 記下這一幀每個 hover 實體的祖先集合（沿 `parentOf`；上一幀已記的沿用，`events.rs:644-690` 的 `HoveredEntityAncestors`）；另記一份照這一幀 `ChildOf` 走的，給 `IsHovered`（第 4.4 節）。
   還沒收過輸入的指標（只有抓住）不建 hover（修訂 2）。
3. **hover 事件**（`events.rs:846-1043`）。所有指標先跑完第 1 段，再一起跑第 2 段（`events.rs:768-770`，修訂 2）；同一段裡指標依 `PointerId` 由小到大。這一幀拖要結束的鍵（它的 `Release`，或這個指標的 `Cancel`）在這一步不動「拖過」，留給結束時送 `Dropped`／`DragLeft`（D9）：
   1. 上一幀 hover、這一幀不 hover 的每個實體（照上一幀的順序）：`PointerWentOut` → 它與它的祖先中、這一幀不再被 hover 也不是這一幀 hover 實體之祖先的，各一則 `PointerLeft`（祖先用**上一幀**記下的集合；由內往外；同一幀同一指標不重複）→ 每個鍵：若它在「拖過」裡，每個被拖的實體一則 `DragLeft`，並從「拖過」移除（Bevy 不看「拖過」一律送，`events.rs:916-931`；D6 之下被拖的本身不收 `DragLeft`）。
   2. 這一幀 hover 的每個實體（照 hover 的順序）：若有拖：已在「拖過」裡的只換成這一幀的 hit（Bevy 每幀 `insert`，`events.rs:955-960`）；不在的加進「拖過」，每個被拖的實體一則 `DragEntered`，被拖的實體本身除外（Q1，第 12 節）。「拖過」是每個鍵一份的成員集合，可以含被拖的實體本身；排除本身是在每一則拖的事件上做（D6）。若上一幀沒 hover 它 → 它與它的祖先中、上一幀不被 hover 也不是上一幀 hover 實體之祖先的，各一則 `PointerEntered`（由外往內；不重複）→ `PointerWentOver`。
4. **輸入事件**（`events.rs:1044-1312`），照輸入的順序：
   - `Press`：先丟掉超過連擊間隔的連擊紀錄；對這一幀 hover 的每個實體：`count`＝它的連擊紀錄＋1（沒有就 1），寫回紀錄，`PointerPressed{count}`，記下「從它開始按」（位置、時間、hit）。
   - `Release`：先丟掉超過連擊間隔的連擊紀錄；對**上一幀** hover 的每個實體（Bevy 的理由：觸控放開那一幀已經沒有 hover，`events.rs:805-809`）：若它是「從它開始按」的、**而且它沒有成為拖**（Q5 A）→ `PointerClicked{count, duration}`；然後一律 `PointerReleased`。接著每個被拖的實體：對「拖過」的每個實體一則 `Dropped` → `DragEnded{cancelled=false}` → 對「拖過」的每個實體一則 `DragLeft`。最後清掉這個鍵的按、拖、拖過。
   - `Move`：`delta` 為零就略過（`events.rs:1168-1170`）。每個鍵：對每個「從它開始按」而還沒成為拖的實體，若這一則的位置離按下的位置**超過**門檻（`> dragThreshold`，Godot `viewport.cpp:2072`）→ 成為拖：起點＝按下的位置，`DragStarted{modifiers＝這一則的}`，丟掉它的連擊紀錄，對這一幀 hover 中不是它本身的實體各一則 `DragEntered` 並加進「拖過」。接著對每個被拖的實體：位置相對上次沒變就略過，否則 `Dragged{distance＝離起點, delta＝離上次}`，再對 hover 中不是它本身的實體各一則 `DraggedOver`。最後對 hover 的每個實體一則 `PointerMoved`。
   - `Cancel`：每個鍵、每個被拖的實體一則 `DragEnded{cancelled=true}`，再對「拖過」的每個實體一則 `DragLeft`（第 3 步不動結束中的鍵的「拖過」，所以 `DragLeft` 都在這裡送，順序和 `Release` 一樣是 `DragEnded` → `DragLeft`）；最後對**上一幀** hover 的每個實體一則 `PointerCancelled`——這一則是這次取消的最後一則（Bevy：「`PointerCancel` 之後那個指標沒有別的事件」，`events.rs:786-787`）；清掉這個指標所有鍵的按、拖、拖過。之後的輸入照常處理（下一則 `Press` 是新的手勢；Bevy 的程式也照常處理）。
5. 每則事件的 `path`：從 `target` 沿 `parentOf` 往上到沒有父為止，走到已經走過的實體就停（`ChildOf` 有環時，和 #481 的傳播走同一條路，第 5.7 節）；`target` 已不存在時 `parentOf` 給 `nullopt`，`path` 是空的。

**Bevy 的跨幀順序**（`events.rs:776-787`）由上面的規則自然成立：Over → Entered → Moved → Left → Out；Pressed → Clicked → Released；DragStarted → Dragged → DragEnded；DragEntered → DraggedOver → Dropped → DragLeft。

### 4.4 狀態、查詢、抓住

`PickingState` 是 class：內容只由 `StepPicking`、`Capture`、`ReleaseCapture` 改，外面只讀。

| 內容 | 對照 |
|---|---|
| 每個指標：位置、這一幀與上一幀的 hover（照順序，含 hit）、祖先集合、抓住 | Bevy `HoverMap`、`PreviousHoverMap`、`PointerCaptureMap`、`PointerLocation` |
| 每個指標每個鍵：從它開始按（位置、時間、hit）、連擊紀錄（時間、次數）、拖（起點、上次位置）、拖過（hit） | Bevy `PointerButtonState`（`events.rs:619-640`） |

查詢（UI、2D、3D 一樣用；全部指標彙總，Bevy 的 `Hovered`／`DirectlyHovered` 只看滑鼠，D11）：

| 查詢 | 意思 | 對照 |
|---|---|---|
| `IsDirectlyHovered(state, e)` | 某個指標這一幀直接 hover `e` | Bevy `DirectlyHovered`（`hover.rs:428-441`） |
| `IsHovered(state, e)` | `e` 或它的子孫被直接 hover（CSS `:hover`）；祖先照這一幀的 `ChildOf`（修訂 2） | Bevy `Hovered`（`hover.rs:400-421`） |
| `IsPressed(state, e)` | 某個指標的某個鍵從 `e` 開始按、還按著（移出去也算；Q3 A，`:active`） | Bevy widget 的 `Pressed`；不是 `PickingInteraction::Pressed` |
| `Hovered(state, pointer)` | 這個指標這一幀 hover 的實體與 hit（最上面的在前） | Bevy `HoverMap` |

按鈕要分「按著且在上面」「按著但移出去」：`IsPressed && IsDirectlyHovered` 與 `IsPressed && !IsDirectlyHovered`。三值的 `PickingInteraction` 元件是 P2 的（從上面兩個查詢算）。

抓住：`Capture(state, pointer, e, hit)`、`ReleaseCapture(state, pointer)`；抓住期間 hover 只有 `e`，`Release`／`Cancel` 自動放（`hover.rs:85-110`、`:172-195`）。

### 4.5 設定型別「只從資料填」

```cpp
// The values StepPicking uses. Filled only from data: P2 reads the Engine's default file and the author's
// (picking.settings.json, research 4.6) into PickingSettings, whose gesture part is this. No default values here.
struct GestureSettings final {
    float dragThreshold;                 // logical pixels; a press becomes a drag once it moves further than this
    Time::Duration multiClickInterval;   // presses closer than this count up
};
```

- **沒有預設值**：成員沒有初始值，Engine 的程式碼（P1、P2）不寫 10、500 這兩個數字。唯一的值來源是資料檔；測試自己寫值（測試不是 Engine 的程式碼）。
- **P1 只定這個型別**。檔名、放哪、怎麼讀是 P2：Engine 的預設資料檔 `world_picking/data/picking.settings.json`（研究頁第 4.6 節：`drag_threshold` 10、`multi_click_interval` 500 ms，以及 P2 自己用的 `enabled`、`hover_enabled`、`default_input_mapping`、`cancel_drag_key`）。
- **合併規則（寫給 P2，P1 不寫程式）**，照研究頁第 4.6 節：
  1. Engine 那份必須寫齊所有欄位（有測試查）。
  2. 作者那份逐欄覆蓋，只寫要改的。
  3. 作者那份有不認得的欄位、型別不對、值超出範圍（例：門檻是負的、間隔是負的）→ 回 `Result` 的錯誤，說哪個檔哪個欄位；不偷偷退回 Engine 的值。
  4. 讀進來的 `GestureSettings` 交給 `StepPicking` 當參數；`StepPicking` 不讀檔，也不檢查範圍（範圍由讀的一方檢查，§1-9）。
- `Pickable` 的「沒掛元件＝可 hover、擋住」不是資料值（第 11 節第 3 項）。

### 4.6 兩路共用

- **Message 那一路**（P2）：`StepPicking` 吐出的順序就是寫的順序；每則的 `path` 讓讀的人自己找誰處理（`for (e : head.path)`）。`PointerHits` 與所有事件型別寫 `kInSummary = false`（同 `input` 的 Message，`Input.hpp:84`）。
- **observer 那一路**（P2，等 #481）：每則照順序 `Trigger(事件, head.target)`；會傳播的型別寫 `using PropagateAlong = Kernel::ChildOf;`（#481 第 5.1 節），Kernel 沿 `ChildOf` 往父送；`PointerEntered`／`PointerLeft` 不寫（Bevy `without_propagate`，`events.rs:97-104`、`:904`）。`path` 與傳播走同一條路（第 4.3 節第 5 步）。
- P1 就把 `PropagateAlong` 寫上：現在的 Kernel 不讀它（只是型別別名，編譯得過），#481 合併後由 P2 登記並測試。#481 若在合併前改名，P2 照改（第 11 節第 6 項）。

### 4.7 偏離 Bevy 與接合點（批次表〈每批的設計審查〉第 5 項）

| # | 偏離 | Bevy | 理由 | 衝突點 | 膠水 |
|---|---|---|---|---|---|
| D1 | 狀態機是純函式 | System（`events.rs:816`） | GYO 的 `ui`／`timeline` 都是「純函式庫＋World 端」；不開 World 就能測每個順序 | P2 要把 Query 包成 `EntityLookup` | P2 約 20 行 |
| D2 | `PickOrder` 三個整數 | `f32`，UI 加 0.5（`backend.rs:110-115`） | 研究頁第 4.3 節：同一台相機上多份 UI 的先後裝不進 0.5 | backend 填三個數 | 0 |
| D3 | 事件順序固定：指標依 `PointerId`、hover 實體依排序、Entered 由外往內、Left 由內往外 | `HashMap` 的順序（`hover.rs:64`、`events.rs:861-916`） | 決定性；Entered／Left 的方向照 DOM（`pointerenter` 從祖先往下、`pointerleave` 從目標往上） | 無。Bevy 有固定的只是段落：所有指標的 Out 段在前、Over 段在後（`events.rs:768-770`），這裡照做（修訂 2；修訂 0 寫「任何固定順序都相容」不對，設計審查 S1）；段內的順序 Bevy 不保證 | 0 |
| D4 | 拖有門檻、拖後不發 click、拖開始時丟掉連擊紀錄 | 無門檻、照樣 click（`events.rs:1091-1112`、`:1167-1195`） | Q5 A（使用者）；連擊紀錄不丟的話，拖完立刻再按會算成第 2 次 | 無 | 0 |
| D5 | 取消時送 `DragEnded{cancelled=true}` 與 `DragLeft`，最後送 `PointerCancelled` 給**上一幀** hover | 送給當下 hover（同一幀已清空，送不到），拖被清掉卻沒有 `DragEnd`（`hover.rs:231-244`、`events.rs:1294-1311`）〔讀碼推論〕 | 研究頁第 4.4 節要「拖著時另送 `DragEnded`、沒有 `Dropped`」，I4-ui 要分「放在外面」和「取消」（#474 第 4.3 節）；目標用上一幀 hover，理由同 `Release` | 多一個 `cancelled` 欄位 | 0 |
| D6 | 被拖的實體本身不收 `DragEntered`／`DraggedOver`／`Dropped`／`DragLeft`（Q1，第 12 節）；排除在每一則事件上做（一個判斷 `IsDragPair`），「拖過」本身不排除 | 拖開始時與 `DragOver` 排除本身（`events.rs:1197-1201`、`:1236-1240`），但 hover 迴圈不排除（`:955-972`），下一幀起本身會收 `DragEnter`、放開時收 `DragDrop` | Bevy 自己前後不一；照它明寫的兩處排除。連帶：hover 離開時的 `DragLeft` 只送給在「拖過」裡的（Bevy 一律送，`events.rs:916-931`） | 無 | 0 |
| D7 | `PointerInput` 帶 `modifiers`、`time` | 沒有；時間用 `Instant::now()`（`events.rs:835`） | `modifiers`：研究頁第 4.2 節（Shift 拖）；`time`：D1 的「純」，連擊用輸入的時間 | P2 從 `input` 的事件填 | P2 幾行 |
| D8 | 指標由第一則輸入產生，P1 沒有「拿掉指標」 | 指標是實體，despawn 時清掉（`hover.rs:197-224`） | 現在只有滑鼠；觸控加進 `input` 時再加（研究頁第 4.2 節） | 觸控那張卡要加一個動作或清除函式 | 那時約 1 h |
| D9 | 拖在某一幀結束（`Release` 或 `Cancel`）時，`Dropped`／`DragLeft` 送給**上一幀**的「拖過」：那個鍵在第 3 步不剪「拖過」；順序一律 `Dropped` → `DragEnded` → `DragLeft` | 第 3 步先照這一幀 hover 剪「拖過」，`Release` 再對剩下的送 `DragDrop`（`events.rs:916-931`、`:1128-1160`） | Bevy 自己說觸控放開那一幀沒有 hover（`:805-809`），所以 `Release`／`Click` 用上一幀；`DragDrop` 卻用這一幀，觸控拖放就永遠送不出 `DragDrop`，而且同一則 `Release` 用了兩個幀。取消時 Bevy 的順序也因此變成 `DragLeave` 在 `DragEnd` 前（純粹審查 H1、M2；設計審查 N4） | 無 | 0 |
| D10 | 連擊次數在 `Press` 定，`PointerClicked::count` 用那一次按的 | `Release` 時再算，第二下按超過間隔才放，`PointerPress` 是 2、`PointerClick` 是 1（`events.rs:1087-1100`） | 同一個手勢兩個數字不一致；系統的雙擊看的是兩次按下的間隔（Windows 在第二次按下時就送 `WM_LBUTTONDBLCLK`）〔未逐字確認文件〕（純粹審查 M5） | 無 | 0 |
| D11 | `IsHovered`／`IsDirectlyHovered` 彙總所有指標 | 只看滑鼠（`hover.rs:470`、`:500`） | 只看滑鼠是寫死的產品規則；要只看某個指標，用 `Hovered(state, pointer)`（設計審查 S2） | 無 | 0 |
| D12 | 同一個實體在一幀裡被命中多次，留排序最前面的那一次 | 後寫的蓋掉前面的（`hover.rs:265-299` 的 `insert`） | hover 的 hit 應該是最上面那一次的；零膠水（設計審查 N1） | 無 | 0 |

合起來：P1 本身沒有膠水；P2 的接合點是 `EntityLookup`（D1）與 `PointerInput` 的兩個欄位（D7）。

## 5. Design Invariants（草稿；定稿在合併前核准時，寫進 `picking.zh-Hant.md`）

- **PK-1 純**：`picking` 不開 World、不讀時鐘、不讀檔、不用全域狀態；同樣的狀態與輸入給同樣的事件與順序。
- **PK-2 target 只有實體**：命中、hover、事件的對象都是 `Kernel::EntityId`；事件不帶 payload、不問「能不能放」（研究頁第 5 節第 6 項）。
- **PK-3 合併與擋住照 Bevy**：`PickOrder` 大的先、同組 `depth` 小的先；`hoverable` 才進 hover，`blocksLower` 就停；沒有 `Pickable`＝兩者皆是。
- **PK-4 一個事件型別兩路共用**：每則有 `target` 與沿 `ChildOf` 的祖先 `path`；`PointerEntered`／`PointerLeft` 是獨立型別、不傳播，其他都傳播。
- **PK-5 規則值只從資料**：`GestureSettings` 沒有預設值；Engine 的程式碼不寫門檻與連擊間隔的數字。
- **PK-6 依賴**：`picking` 只依賴 `Base`、`Math`、`Kernel`、`Time`、`input`、`camera`；不依賴 `ui`、`render`、`physics_3d`、任何 `world_*`。

## 6. 不在這一批（理由）

| 不做 | 在哪 |
|---|---|
| World 端：`world_picking`、`MapPointerInput`、`PickingSet`、Message 與 Trigger 的登記、`Pickable`／`PickingInteraction` 元件、`PickingSettings` 與設定資料檔的讀法 | P2（等 #481 合併） |
| 任何 backend（UI、2D、3D） | P3、P5、P6 |
| `gyo.ui` 的改動、焦點、hover 外觀、`activate_on`、`hover_moves_focus` | P3、P4 |
| 滾輪、觸控、筆、拿掉指標 | 沒有點名的需求；觸控加進 `input` 時（D8） |
| 拖的資料、能不能放、拖的預覽 | 遊戲（研究頁第 5 節第 6 項） |

## 7. 測試清單（逐條對照 Bevy）

`tests/common/picking/StepPickingTests.cpp` 等，doctest，標記 `[pk-…]`；ctest `picking.*` 標籤 `cpu`。實體用數字，`EntityLookup` 用測試裡的表；`GestureSettings` 測試自己寫值。

| # | 案例 | 對照 |
|---|---|---|
| 1 | **Enter／Leave 六步**：子 1、子 2、父；照 Bevy 的六步改 hover，每步比 `PointerEntered`／`PointerLeft` 的目標與 `directlyHovered` 計數 | Bevy `enter_leave_events`（`events.rs:1384-1570`）逐步照抄期待值 |
| 2 | 兄弟之間移動：父收不到 Entered／Left，但兩則 Over／Out 的 `path` 都有父 | `events.rs:794-804` 的說明 |
| 3 | 一幀內 hover 事件的順序：`PointerWentOut` → `PointerLeft` → `DragLeft`；`DragEntered` → `PointerEntered` → `PointerWentOver` | `events.rs:769-770` |
| 4 | 每次移動：`DragStarted` → `Dragged` → `DraggedOver` → `PointerMoved` | `events.rs:772` |
| 5 | 每次按放：`PointerPressed`；`PointerClicked` → `PointerReleased`；拖時 `PointerReleased` → `Dropped` → `DragEnded` → `DragLeft` | `events.rs:773` |
| 6 | `PointerClicked`／`PointerReleased` 給上一幀 hover：放開那一幀 hover 已空，仍收到 | `events.rs:805-809` |
| 7 | 連擊：間隔內第二次按 `count=2`（`PointerPressed` 與 `PointerClicked` 都是），超過間隔回 1；間隔用輸入的 `time` | `events.rs:1055-1066`、`:1098-1101`；`lib.rs:355` |
| 8 | 門檻：移動剛好等於門檻不成為拖、放開有 click；超過門檻 `DragStarted`，放開沒有 click（Q5 A）；門檻 0 時第一次移動就成為拖（＝Bevy） | `events.rs:1167-1195`；Godot `viewport.cpp:2072` |
| 9 | 拖完立刻再按：`count=1`（D4） | — |
| 10 | `delta` 為零的 `Move` 什麼都不吐 | `events.rs:1168-1170` |
| 11 | 合併排序：兩組 `PickOrder`（比 `camera`、再 `layer`、再 `within`）、組內 `depth`、同深度照輸入先後 | `hover.rs:226-262` |
| 12 | 擋住：`blocksLower=false` 讓下面也 hover；`hoverable=false` 不進 hover 但擋住；沒有 `Pickable`＝hover＋擋住 | `hover.rs:265-299` |
| 13 | 抓住：hover 換成只有抓住的；不影響別的指標；沒 hover 的指標也建得出來；`Release`、`Cancel` 自動放；`ReleaseCapture` 回傳放掉的 | `hover.rs` 測試 `capture_overrides_hover_map`、`capture_does_not_affect_uncaptured_pointers`、`capture_creates_entry_for_pointer_absent_from_hover_map`、`pointer_capture_map_api`、`release_action_releases_capture`、`cancel_action_releases_capture`（`:690-840`） |
| 14 | 取消：那一幀的命中不算 → Out／Left；拖著時 `DragEnded{cancelled=true}`、沒有 `Dropped`；`PointerCancelled` 給上一幀 hover，是這次取消的最後一則；之後的 `Release` 沒有 click | D5；`events.rs:786-787`（Bevy 的測試沒有涵蓋取消） |
| 15 | `IsPressed`：按下後移出去仍為真、放開後為假；在別處按下再移進來為假（Q3 A） | Q3；Bevy widget `button.rs` |
| 16 | `IsHovered` 含子孫、`IsDirectlyHovered` 只算自己 | `hover.rs` 測試 `update_is_hovered_direct_self`、`update_is_hovered_direct_child`（`:578-678`） |
| 17 | `path`：父在前、根在後；`ChildOf` 有環時走到走過的就停；`target` 不存在時是空的 | 第 4.3 節第 5 步；#481 第 5.7 節 |
| 18 | Entered 由外往內、Left 由內往外；多個指標依 `PointerId` 排 | D3 |
| 19 | 被拖的實體本身不收 `DragEntered`／`DraggedOver`／`Dropped`，連續幾幀都一樣 | D6（Q1） |
| 20 | `DragStarted::modifiers` 是讓它成為拖的那一則移動的 | D7 |
| 21 | 從沒收過輸入的指標，命中不算 | `events.rs:858-864` |
| 22 | 同樣的狀態與輸入跑兩次，事件逐則相同；命中的組調換到達的先後也一樣（決定性；修訂 2 加後半，設計審查 N8） | PK-1 |
| 23 | 觸控拖到某處，放開那一幀沒有命中：仍送 `Dropped` 給上一幀的目標；`DragEnded` 在 `DragLeft` 前 | D9 |
| 24 | `Dropped`／`DragLeft` 的 hit 是上一幀的，不是進入時的 | D9；`events.rs:955-960` |
| 25 | 兩個指標一出一進同一個實體：所有指標的 Out 在 Over 前 | D3；`events.rs:768-770` |
| 26 | hover 中換了父：`IsHovered` 照這一幀的 `ChildOf` | `hover.rs:470-474` |
| 27 | 第二下按住超過間隔才放：`PointerClicked::count` 仍是 2 | D10 |
| 28 | 收輸入前就抓住的指標：第一則輸入那一幀才有 hover，`PointerEntered`／`PointerWentOver` 成對 | 純粹審查 M3 |

## 8. 突變、改判定的檢證、停止條件

- **突變**（`tests/common/picking/mutations.json`，前綴 `pk-`；D184：新 Module 全部都是新突變，全跑）：每條規則一條，約 20～24 條，例：Leave 改用這一幀的祖先、Entered 不排除共同祖先、`>` 改 `>=`、拖後仍發 click、連擊不看間隔、`Release` 改用這一幀 hover、取消不送 `DragEnded`、`blocksLower` 不停、`hoverable` 被忽略、`PickOrder` 只比 `camera`、組內不排序、抓住不在 `Release` 放、`path` 不停在環、被拖的本身收 `DragEntered`、零 `delta` 不略過、`IsHovered` 不看子孫。每條只在預期的測試失敗時算 killed（`portable-verification`）。
- **改判定的檢證**：不改任何既有測試的判定（新 Module，既有測試只多一個 `modules.csv` 列），五點不適用。若實作中發現要改既有判定，停下照五點寫。
- **停止條件**：超過 16.5 h；單一問題超過 2 h；發現要改 Kernel、`input`、`camera` 的公開介面；發現研究已定的事件語意（Q2～Q5）在實作上做不到。都停下回報主會話。

## 9. 分批、模型／檔位、估時

```text
picking P1（上段：新 Module 的公開介面）
├─ 第 1 步  high｜骨架：modules.csv、CMake、五個標頭的型別、空的 StepPicking、測試骨架        1.0 h
├─ 第 2 步  high｜hover：合併排序、擋住、抓住、祖先集合、Over／Out／Entered／Left（測試 1-3、11-13、16、18、21） 3.0 h
├─ 第 3 步  high｜輸入：按、放、click、連擊、門檻、拖、拖過、放下、取消（測試 4-10、14、15、19、20）     3.0 h
├─ 第 4 步  high｜path 與環、決定性（測試 17、22）、Module 頁、README、dev_log                    1.0 h
├─ 第 5 步  medium｜突變（約 22 條）全跑                                                         1.0 h
└─ 第 6 步  high｜設計審查、純淨 Code Review、修正、合併前核准頁                                  2.0 h
                                                                                     合計 11.0 h
```

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus／high | 上段（公開介面），navigator：上段不用小模型；狀態機的順序靠測試對照 Bevy，不需要 xhigh |
| 設計審查（批次表〈每批的設計審查〉） | Opus／high | 讀宣告與 Bevy 對照；和實作者同模型（規則如此） |
| 純淨 Code Review | Fable／high | 機制級（新 Module 的狀態機，`pure-review-fable-only-for-mechanism`）；Fable 用不了時 Opus，報告寫明 |
| 突變的執行 | Opus／medium | 執行與記錄（gearbox medium） |
| 檢證者 | 不需要 | 沒有改判定 |

PR：本 draft PR（base `gyo2`）同一條線；核准後實作接著推。#481 合併得早時 P2 可以併進同一個 PR（研究頁第 8 節、`fewer-prs`），由主會話定。L1 三平台（linux-x64、windows-x64、macos-arm64）。

## 10. 審查與完成條件

- **完成條件**：第 7 節 22 個案例通過；突變全跑、存活的逐條分類（契約要補／不補）；本機 `ctest -L cpu` 通過；L1 三平台綠；設計審查與純淨 Code Review 的結論寫進合併前核准頁；Module 頁的 DI 定稿；dev_log 與實作同一變更。
- 證據放主 checkout 的 `build/evidence/v8-arch-gyo2-picking-p1/`。

## 11. 卡片自己判的（隨動工前核准，可推翻）

1. **檔案切成五個標頭**（`Pointer`、`Hits`、`Events`、`PickingState`、`StepPicking`），一個 Module、一個 namespace。照研究頁第 4.2～4.4 節的三層。
2. **`EntityLookup` 用兩個 `std::function`**：純函式要讀 `ChildOf` 與 `Pickable`，又不能開 World；先例 `animation_model` 的 `ResolveClip`（`Binding.hpp:83`）。比過「P2 先把所有命中的祖先算好傳進來」：要先算所有命中（含被擋住的）的整條祖先，多算；Bevy 也是在需要時查 `Query<&ChildOf>`。
3. **`Pickable` 的「沒掛＝可 hover、擋住」寫在程式碼**：它是「這個實體參不參與」的語意，不是作者想調的門檻或外觀值；作者要改就掛元件（逐個實體），同 Bevy（`hover.rs:284-287`）。批次表第 6 項的「演算法內部常數不算」同類。
4. **`path` 不含 `target`**：`target` 另有欄位，`path` 只放祖先，兩者不重複。
5. **`PointerEventHead` 用組合**（第 4.2 節）。
6. **P1 就寫 `PropagateAlong = Kernel::ChildOf`、`kInSummary = false`**：事件型別一開始就兩路共用（任務卡的指示）；`PropagateAlong` 在 #481 合併前只是型別別名。
7. **門檻用 `>`（Godot）而不是 `>=`（uGUI）**：Godot 讀過本機源碼；`>` 時門檻 0 等於 Bevy（任何非零的移動都成為拖）。
8. **門檻量的是「離按下的位置」**，不是累積的移動距離（Godot 累加的是 `relative` 向量，結果也是位移，`viewport.cpp:2070-2071`）。
9. **`DragEnded` 帶 `cancelled`**（D5），比過「讀的人看同一幀有沒有 `PointerCancelled`」：observer 那一路一則一則送，跨事件判斷要自己記狀態。
10. **查詢只給 `IsDirectlyHovered`、`IsHovered`、`IsPressed`、`Hovered`**，三值的 `PickingInteraction` 留給 P2：單一個三值會丟掉「按著但移出去」（Q3 A 要分）。
11. **`PointerLocation::target` 用 `camera` 的 `CameraTarget`**，所以 `picking` 依賴 `camera`：Bevy 的 `Location` 也用 `bevy_camera` 的 `NormalizedRenderTarget`（`pointer.rs:216-222`）。比過「自己定一個數字」：和 `CameraTarget` 一一對應的另一個型別是重複。
12. **`HitData::camera` 用 `Kernel::EntityId`**（GYO 的相機是實體，同 Bevy）。

## 12. 要使用者定的

### Q1　被拖的實體本身，算不算拖過的目標——**定案：A**（修訂 1）

使用者 2026-12-10 原話「核准 #485，Q1 選 A；#482 選 B」（主會話轉交，HANDOFF `v8-arch-gyo2-1210-approve-485-start-q1-a`）。被拖的實體本身不收 `DragEntered`、`DraggedOver`、`Dropped`、`DragLeft`。下面保留決定前的選項。

情境：把背包第 2 格拖起來，還沒移出第 2 格（或移出去又移回來）就放開。

- **A（推薦）：不算**。被拖的實體本身永遠不收 `DragEntered`、`DraggedOver`、`Dropped`。放回原格時只有 `DragEnded{cancelled=false}`；遊戲要分「放回原格」和「放在外面」，就在 `DragEnded` 時看 `IsDirectlyHovered(來源)`。
- **B：算**（照 DOM）。本身也收 `DragEntered`／`DraggedOver`／`Dropped{dropped＝自己}`；遊戲收到「放在自己身上」就當沒事。
- **對照**：Bevy 拖開始時與 `DragOver` 都明寫排除本身（`events.rs:1197-1201`、`:1236-1240`），但 hover 迴圈漏了（`:955-972`），結果是第一幀不收、之後收，前後不一（D6）。DOM 的 `dragenter`／`drop` 可以落在來源元素本身（HTML DnD〔研究頁 3.1 節的摘要，未逐字確認這一點〕）。Godot 由 `can_drop_data` 決定，來源自己回 true 就能放在自己身上（`scene/gui/control.h:718-725`）。uGUI 的 `IDropHandler` 送給指標下的物件，被拖的物件通常用 `CanvasGroup.blocksRaycasts=false` 讓開〔未確認〕。
- **取捨**：A 照 Bevy 明寫的意圖，讀的人寫「收到 `Dropped` 就把 `dropped` 放進 `target`」不會把東西放進自己（例：資料夾拖進自己）；代價是「放回原格」要多查一次 hover。B 資訊多一點，但每個讀的人都要記得排除自己。I4-ui 兩種都做得到（拖的框是 `pickable: false`，放開時 hover 的就是游標下的格）。
- **影響**：D6、測試第 19 條、第 4.3 節第 3、4 步的「不是被拖的實體本身」。選 B 時改成「本身也算」，估時不變。

## 修訂紀錄

- 2026-12-10：新頁（修訂 0）。
- 2026-12-10 修訂 1：動工前核准（範圍＝修訂 0 全部），Q1＝A 定案；狀態改為實作中。內容不變。
- 2026-12-10 修訂 2：照設計審查（Opus／high）與純粹 Code Review（Fable／high）改實作與本頁：第 4.3 節第 2 步（只有抓住的指標不建 hover、另記當下的祖先）、第 3 步（所有指標先 Out 再 Over；結束中的鍵不剪「拖過」；已在「拖過」的換新 hit）、取消的 `DragLeft` 順序；第 4.4 節 `IsHovered` 照當下的 `ChildOf`；第 4.7 節 D3 改寫、D6 補 `DragLeft` 與做法、加 D9～D12；第 7 節加第 23～28 條、第 22 條加後半。沒改的審查意見與理由在合併前核准頁。
- 2026-12-12 修訂 3（P2 卡，`v8-arch-gyo2-picking-p2`；本頁已合併，只補紀錄）：使用者定 P2 宣告的 Q2、Q3＝B（HANDOFF `v8-arch-gyo2-1212-496-p2-q2-q5-b`），P1 的公開介面跟著改。`PointerInput::Action` 加 `CancelDrag`（只取消拖，hover 不動、不送 `PointerCancelled`，之後放開不算 click）與 `Leave`（指標不在了：收掉拖與按下、這一幀 hover 離開、最後一則是 `Leave` 的指標幀末被忘掉，不送 `PointerCancelled`）；`DragEnds` 與放掉抓住都加上它們；一幀任何位置有 `Cancel` 或 `Leave`，那一幀的命中都不算；`PickingState` 拿掉 P2 加的 `IsDragging`、加 `LocationOf`；加 `CancelPointers`（world_picking 停用那一幀用）。第 4.2～4.4 節以 `picking.zh-Hant.md` 第 2.1、2.4、2.5 節為準；理由與別家對照在 P2 宣告第 12 節。
