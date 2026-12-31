<!-- batch: old-architecture-target-v2 -->
# 事前宣告：picking P2——World 端 `world_picking`（`v8-arch-gyo2-picking-p2`）

更新：2026-12-11（修訂 1：Q1 使用者定「B＋事件共用欄位改繼承」，HANDOFF `v8-arch-gyo2-1211-picking-p2-q1-inherit`；第 4.5 節、PK-4、W7、第 12 節改成已定，P1 `Events.hpp` 改繼承算進本卡）；2026-12-12（修訂 2：實作中審查提出的 Q2～Q5，使用者定四件都選 B，HANDOFF `v8-arch-gyo2-1212-496-p2-q2-q5-b`；第 12 節加 Q2～Q5，第 4.3、4.4 節的開關、對應、取消鍵、離開由第 12 節取代）。Owner：架構（GYO2 主會話開的任務卡，使用者 2026-12-11 在主會話說「picking P2 開卡」）。**狀態：使用者 2026-12-11 動工前核准（HANDOFF `v8-arch-gyo2-1211-picking-p2-start`，原話「核准動工，轉給主會話，下一件」），實作中。**
屬上段（新 Module 的公開介面、Message／Trigger 的登記、新的資料契約 `gyo.picking_settings`），所以先交宣告。

上層：picking 研究 #479 修訂 9（`research/picking-module-research.zh-Hant.md`）第 4.1～4.6、8 節的 P2 列；P1 宣告（`picking-p1-declaration.zh-Hant.md`，#485 `ad13ecc90`）第 4.5、4.6 節寫給 P2 的部分；Kernel 傳播 #481（`fc46b3666`）。Q1～Q7、Q4-補已由使用者定，本頁不重開。

**用詞**：「卡片判」＝本卡照命名規範、別家原始碼、已定的原則自己判的，可以推翻。「Bevy」＝`~/Code/GitHome/bevy` `6a911653f` 的 `crates/bevy_picking/src/`。

## 0. 根據與讀的版本、時間估計

- 程式：`origin/gyo2` `31b0bb85b`（含 #476、#491、#495）。
  - Kernel：`Registrar::Message<E>`／`Registrar::Event<E>`（`engine/ecs/kernel/include/engine/kernel/Registry.hpp:268-297`）；兩者都經 `ClaimType`，**一個 `TypeKey` 只能登記一種角色**，第二次登記是 R-6「type registered twice」（`engine/ecs/kernel/src/Registry.cpp:215-242`、`:449-480`）。`PropagateAlong`、`TriggerOptions::propagate`、`On<E>::OriginalTarget()`、`StopPropagation()`（`Params.hpp:205-218`、`:1493-1525`；`Declarations.hpp:58-64`）；`Commands::Trigger` 在同步點最後一步、依記錄先後送，傳播走「這個同步點套用完的階層」（`WorldExecutor.hpp:48-50`；#481 宣告第 149 行）。`SetOptions{before, after}`（`Declarations.hpp:134-139`）。
  - `input`：滑鼠、游標、鍵盤、失焦、丟事件是**分開的** Message 型別，每則帶 `Time::TimePoint time`（`engine/modules/input/include/engine/input/Input.hpp:83-157`）；`KeyCode` 是 HID 值的列舉，沒有名字 ↔ 值的表（`:31-45`；全庫 `git grep` 沒有）。
  - P1：`StepPicking(state, {inputs, hits, lookup, settings})`（`engine/modules/picking/include/engine/picking/StepPicking.hpp`）；`PickingState` 的指標位置在 `detail`、不公開；`PointerInput`、`Pickable`、`PickingState` 沒有 `kInSummary`（`Pointer.hpp`、`Hits.hpp:28-32`、`PickingState.hpp`）。
  - `world_asset`：資產是 executor 上的非同步工作（`engine/modules/world_asset/include/engine/world_asset/WorldAssetModule.hpp:38-62`）。作者那份檔**不保證第一幀前讀完**（研究頁第 4.6、10 節的未確認，到此確認）。
  - **同型先例**：`world_ui` 的 `UiAppearance`（#491 PR-2 B4，`9f6b87ab5`）——Engine 的 `data/ui_appearance.defaults.json` 嵌入程式、作者那份（資產類型 `ui_appearance`）讀完後逐欄套上、讀完前不收輸入也不畫（UI-11「不退回 Engine 的」）、重載再套一次、重載失敗留舊值並回報（`engine/modules/world_ui/include/engine/world_ui/WorldUiModule.hpp:9-13`、`:32-35`、`:50-71`；`src/WorldUiModule.cpp:820-860`；`ui.zh-Hant.md` 第 196、216、234 行；`engine/modules/ui/include/engine/ui/UiAppearance.hpp:60-95`、`UiAppearanceLoader.hpp`）。
- Bevy：事件型別同一個 struct 同時 derive `EntityEvent` 與 `Message`（`events.rs:170`、`:189`、`:229`、`:253`、`:293` 等）；`pointer_events` 先 `commands.trigger` 再 `MessageWriter::write`，16 個 `MessageWriter` 各寫各的（`:746-763`、`:873`）；`PickingSettings{is_enabled, is_input_enabled, is_hover_enabled, is_window_picking_enabled, multi_click_interval}` 與 run condition（`lib.rs:317-358`）；`PickingSystems` 的 Input → PostInput（First）、ProcessInput → Backend → Hover → PostHover → Last（PreUpdate）（`lib.rs:259-277`、`:394-411`）；`PointerInputPlugin` 讀單一的 `WindowEvent` 流（`input.rs:58-80`、`:102-150`）；`PointerInputSettings::is_mouse_enabled` 是 run condition（`input.rs:50-72`）；`PickingInteraction` 自動插在被 hover 的實體上，`Pressed`＝被 hover 且那個指標有鍵按著（`hover.rs:300-400`）。
- **估時**：宣告約 3 h（本頁）；實作 **16.5 h**（研究估 11 h；加第 4.7 節的公開介面補充與時間合併 1.5 h、設定照 UI 先例含重載 +1 h、`PickingInteraction` 照 Q3 A 改定義與測試 +0.5 h、審查與核准頁 +1 h；Q1＝B 本身 0；P1 `Events.hpp` 改繼承與 `StepPicking.cpp` 的 18 個建立處、P1 測試的讀法、P1 突變重跑 +1.5 h；第 9 節。修訂 0 是 15 h）。**停止條件**：實作超過 24.75 h（1.5 倍），或單一問題超過 2 h。

## 1. 先用遊戲講

背包打開（P3 的 UI backend 之後才有真的命中；P2 的測試用假 backend）。

1. 開 World：`world_picking` 讀 Engine 那份 `picking.settings.json`（嵌在程式裡）。作者在 `PickingOptions::settings` 給了自己的資產 id（門檻改成 6）→ 讀完之前 picking 不跑；讀完後 `PickingSettings` 是「Engine 那份＋作者改的欄位」，`PickingSettingsState::ready` 變真。
2. 玩家移動滑鼠、按左鍵：`input` 寫 `CursorMoved`、`MouseButtonInput`。`MapPointerInput` 依 `time` 合併成 `PointerInput{Move}`、`PointerInput{Press, Primary}`，寫成 Message；`UpdatePointerLocations` 記下滑鼠這一幀最後的位置。
3. backend（P3）讀 `PointerLocations`，寫 `PointerHits`。
4. `StepPicking` System：把 Query 包成 `EntityLookup`、呼叫 P1 的 `StepPicking`，照順序把每則事件 Trigger 到 target（會傳播的沿 `ChildOf` 往上），再寫成 Message。背包面板上掛一個 `Dropped` 的 observer，格子（子孫）被放下時它收到；遊戲的 System 讀 Message，一次看到這一幀的所有事件。
5. 拖到一半按 Esc：`MapPointerInput` 看到滑鼠正在拖，寫 `PointerInput{Cancel}` → `DragEnded{cancelled}`、`DragLeft`、`PointerCancelled`。游標移出視窗、視窗失焦也一樣。

## 2. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 兩路都發：Message 與 Trigger（沿 `ChildOf`），Entered／Left 不傳播（Q2＝C） | 使用者（`-1210-479-q2-c-and-kernel-propagation`） | 第 4.5 節、Q1 |
| Kernel 傳播是 P2 的前置、P2 兩路一起做（先後 B） | 使用者（`-1210-479-order-b-kernel-first`） | 第 4.5 節 |
| 傳播途中不改事件內容、順序承諾「目標 → 父 → 父的父」（#481 Q2 不可、Q3 承諾） | 使用者（`-1210-481-propagation-d-noedit-order`） | 第 4.5 節 |
| Message 路用一個 `PickingMessage{PickingEvent}`、Trigger 路用 16 個 struct 本身；共用欄位改繼承 `PointerEventHead`（本頁 Q1＝B＋繼承） | 使用者（`-1211-picking-p2-q1-inherit`） | 第 4.5 節、PK-4、W7、W8、P1 `Events.hpp` |
| pressed＝從它開始按、按住期間（Q3＝A） | 使用者（`-1210-479-q3-a-pressed`） | 第 4.6 節 `PickingInteraction` |
| 預設值全部在資料、Engine 帶預設資料檔、作者逐欄覆蓋、程式碼不寫數字；所有 Module | 使用者（`-1210-479-q5-a-defaults-in-data`、`-1210-defaults-in-data-all-modules`） | 第 4.3 節 |
| 作者那份有錯 → 回報錯誤、不退回 Engine 的值（研究頁第 4.6 節第 3 點；UI-11 同） | 研究 #479 修訂 6（使用者核准合併）；#491 UI-11 | 第 4.3 節 |
| 拖時 Esc、離開視窗、失焦 → `Cancel`；可關（研究頁第 4.2 節） | 研究 #479（使用者核准合併） | 第 4.4 節 |
| ECS 以 Bevy 為主參考，偏離寫衝突點與膠水量 | 使用者（`bevy-primary-reference`） | 第 4.7 節 |
| 測試保護機制、不防誤用 | 使用者（AGENTS §3） | 第 7、8 節 |

## 3. 別家對照（摘要）

| 項目 | Bevy（主參考） | Godot | Unity uGUI | DOM | 本批 |
|---|---|---|---|---|---|
| 輸入的來源 | 一個 `WindowEvent` 流，順序天然（`input.rs:121-180`） | `Viewport::push_input` 一則一則 | `BaseInput` 每幀輪詢 | 瀏覽器排好的事件 | `input` 是分開的 Message，依 `time` 合併（第 4.4 節） |
| 離開視窗、失焦 | 不取消滑鼠指標（只有觸控的 `Canceled`，`input.rs:268-272`） | 失焦丟掉 `mouse_focus`（`viewport.cpp:766-772`） | — | `pointercancel` | 照研究頁第 4.2 節：都送 `Cancel` |
| 拖時取消鍵 | 無 | `ui_cancel` 取消拖（`viewport.cpp:2310-2314`） | — | Esc 取消 HTML DnD | 資料檔的 `cancel_drag_key` |
| 設定 | `PickingSettings` Resource＋run condition，預設值寫在程式（`lib.rs:317-358`） | 專案設定 | 元件上序列化的欄位 | — | Resource＋run condition（照 Bevy），值只從資料（第 4.3 節） |
| 事件怎麼寫 | 同一個 struct 兩種 derive；每型別一個 Message（`events.rs:170`、`:746-763`） | 一條 `_gui_input(InputEvent)` 多型流 | `ExecuteEvents` 照 handler 介面直接呼叫，不排隊 | 一條事件流，`type` 區分 | Q1＝B：Message 一條有序的流（同 Godot／DOM），Trigger 照型別（同 Bevy） |
| 三值互動元件 | `PickingInteraction` 自動插、`Pressed`＝被 hover 且有鍵按著（`hover.rs:300-400`） | `Control` 的 hover／pressed 狀態 | `Selectable` 的狀態 | `:hover`／`:active` | 作者掛了才寫、`Pressed` 照 Q3 A（第 4.6 節） |

## 4. 設計

### 4.1 Module 位置、名字、依賴

| 項目 | 內容 |
|---|---|
| 名字 | `world_picking`；`config/modules.csv` 一列：`world_picking,modules/world_picking,GYO::WorldPicking,…,no,no,picking;input;asset;world_asset,json,GYO::Engine::WorldPicking::WorldPickingModule,engine/world_picking/WorldPickingModule.hpp` |
| 位置 | `engine/modules/world_picking/`：`include/engine/world_picking/WorldPickingModule.hpp`（Options、Set、Resource、Module）、`PickingSettings.hpp`（資料契約、Parse／Apply／Complete、loader）；`data/picking.settings.json`；`src/` |
| namespace | `GYO::Engine::WorldPicking`（同 `WorldUi`） |
| 種類 | `library_only=no`、`default=no`（研究頁第 4.1 節；帶 `world_ui` 的 World 之後由 P3／P4 依賴它） |
| 依賴 | `picking`、`input`、`asset`、`world_asset`；私有 `json`（同 `world_ui` 讀外觀檔）。不依賴 `ui`、`render`、`physics_3d`、`window`（游標離開視窗是 `input` 的 `CursorLeft`）。研究頁第 4.1 節寫的 `GYO::Window` 用不到，拿掉（卡片判） |
| 測試 | `tests/common/world_picking/`：`gyo_world_picking_tests`（doctest，ctest 標籤 `cpu`）；`mutations.json`（前綴 `wpk-`） |
| 文件 | `picking.zh-Hant.md` 加「World 端」一節與 DI（PK-7～）；`README.md` 一列；dev_log |

設定的編解碼放在 `world_picking`，不放 `picking`：`picking` 的 PK-6 不依賴 `json`、`asset`，而且設定裡的 `enabled`、`default_input_mapping`、`cancel_drag_key` 是 World 端的事（卡片判；UI 把外觀編解碼放在 `ui` 是因為 `ui` 本來就依賴 `json`／`asset`）。

### 4.2 公開型別（草稿）

```cpp
namespace GYO::Engine::WorldPicking {

// WorldDescription::options; none given: the default skeleton (Main / PreUpdate, after input's InputSet).
struct PickingOptions final {
    std::string schedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string stage = std::string(Orchestration::DefaultSchedules::preUpdate);
    // The asset id of the author's "gyo.picking_settings" file (asset type "picking_settings"): the fields it writes
    // replace the engine's. Empty: the engine's.
    std::string settings;
};

// The values picking runs with (Bevy's PickingSettings + PointerInputSettings). No defaults: filled from the
// engine's data/picking.settings.json, then the author's over it. The author may change it at any time.
struct PickingSettings final {
    static constexpr bool kInSummary = false;
    bool enabled;                              // off: picking reads and drops its inputs, writes no event
    bool defaultInputMapping;                  // off: MapPointerInput writes nothing; the author writes PointerInput
    Picking::GestureSettings gestures;         // drag_threshold, multi_click_interval
    std::optional<Input::KeyCode> cancelDragKey;  // null in the file: no key cancels a drag
};

// Whether PickingSettings is what picking runs with (as world_ui's UiAppearanceState).
struct PickingSettingsState final {
    static constexpr bool kInSummary = false;
    bool ready = false;                              // true without PickingOptions::settings; with it, once read
    std::optional<Asset::AssetLoadFailure> failure;  // why the author's file is not read, or why a reload failed
};

// Where each pointer is this frame, for the backends (Bevy's PointerLocation on the pointer entity).
struct PointerLocations final {
    static constexpr bool kInSummary = false;
    [[nodiscard]] std::optional<Picking::PointerLocation> Of(Picking::PointerId pointer) const;
    [[nodiscard]] std::span<const std::pair<Picking::PointerId, Picking::PointerLocation>> All() const;  // by id
    // ...
};

// Bevy's PickingInteraction, written only on entities that carry it, only when the value changes.
enum class PickingInteraction : std::uint8_t { None, Hovered, Pressed };  // a component (kInSummary = false)

// Public sets, chained in PickingOptions::schedule (Bevy's PickingSystems):
struct PickingInputSet final : Kernel::SetLabel { ... };    // MapPointerInput; an author's PointerInput writers
struct PickingBackendSet final : Kernel::SetLabel { ... };  // the backends write PointerHits
struct PickingHoverSet final : Kernel::SetLabel { ... };    // StepPicking, the events, PickingInteraction

class WorldPickingModule final : public Orchestration::Module { ... };
}

// engine/modules/picking/include/engine/picking/Events.hpp (P1, changed by this card; Q1 = B + inheritance)
namespace GYO::Engine::Picking {
struct PointerEventHead {  // no longer final: the 16 events derive from it
    PointerId pointer;
    PointerLocation location;
    Kernel::EntityId target = 0;
    std::vector<Kernel::EntityId> path;
};
struct Dropped final : PointerEventHead {  // was: PointerEventHead head;
    using PropagateAlong = Kernel::ChildOf;
    static constexpr bool kInSummary = false;
    PointerButton button = PointerButton::Primary;
    Kernel::EntityId dropped = 0;
    HitData hit;
};
// ... the other 15 the same way; PointerEntered and PointerLeft declare no PropagateAlong

// The Message road: one type, the events in StepPicking's order.
struct PickingMessage final {
    static constexpr bool kInSummary = false;
    PickingEvent event;
};
}
```

**登記**（每個帶它的 World）：Resource `PickingState`、`PickingSettings`、`PickingSettingsState`、`PointerLocations`；元件 `Pickable`、`PickingInteraction`；Message `PointerInput`、`PointerHits`、`PickingMessage`；事件：16 個事件 struct 各自登記成 Event（第 4.5 節）；三個 Set 依序 `after` `Input::InputSet`。

**System**（都在 `schedule`／`stage`）：

| System | Set／順序 | 做什麼 |
|---|---|---|
| `LoadPickingSettings` | `PickingInputSet` 之前；只在有 `settings` 時掛 | 照 `LoadUiAppearance`：讀到後 `PickingSettings = Apply(engine, author)`、`ready = true`；重載再套；重載失敗留舊值、`failure` 寫原因；讀失敗 `ready` 維持 false、`failure` 寫原因（不退回） |
| `MapPointerInput` | `PickingInputSet` | 第 4.4 節；run condition：`ready && enabled && defaultInputMapping` |
| `UpdatePointerLocations` | `PickingInputSet` 之後、`PickingBackendSet` 之前 | 讀這一幀所有 `PointerInput`（含作者寫的），每個指標記最後一則的位置；`CursorLeft` 造成的 `Cancel` 之後拿掉滑鼠的位置（第 4.4 節） |
| `StepPicking` | `PickingHoverSet` | 第 4.5、4.6 節；`ready` 前與 `enabled=false` 時讀掉輸入與命中、不處理 |

### 4.3 設定的資料檔 `gyo.picking_settings`（研究頁第 4.6 節）

```json
{ "schema": "gyo.picking_settings", "version": 1,
  "enabled": true,
  "default_input_mapping": true,
  "drag_threshold": 10,
  "multi_click_interval": 500,
  "cancel_drag_key": "Escape" }
```

| 欄位 | 型別、範圍 | Engine 的值（來源） |
|---|---|---|
| `enabled` | bool | `true`（Bevy `is_enabled`） |
| `default_input_mapping` | bool | `true`（Bevy `is_mouse_enabled`；研究頁第 4.2 節） |
| `drag_threshold` | 數字，有限、≥ 0，邏輯像素 | `10`（Q5 A） |
| `multi_click_interval` | 整數，≥ 0，毫秒 | `500`（Bevy `lib.rs:355`） |
| `cancel_drag_key` | `input` 的鍵名字串，或 `null`（不用鍵取消） | `"Escape"`（Godot `ui_cancel`） |

- **做法照 UI 外觀**（`UiAppearance.hpp:60-95`）：`ParsePickingSettings(json, source) → patch`（寫了哪些欄位）、`ApplyPickingSettings(base, patch)`、`CompletePickingSettings(patch)`（Engine 那份：缺欄位就是錯）。Engine 那份在建置時嵌入程式（同 `world_ui` 的 `AppearanceText.cpp.in`），`Build` 時讀，讀不了是 Programmer Error（Engine 自己的檔，測試保證）。
- **作者那份**：資產類型 `picking_settings`、格式 `json`，`PickingSettingsLoader`（給了 `settings` 的產品自己登記，同 `UiAppearanceLoader`）。錯誤說哪個檔、哪個欄位（JSON pointer）：不是 JSON、schema／version 不對、不認得的欄位、型別不對、超出範圍、不認得的鍵名（§1-9）。
- **讀完之前不跑**（研究頁第 4.6 節的未確認，卡片判 A：「等讀完才開始」）：理由是同一個 World 裡 `world_ui` 已經這樣做（UI-11，#491 合併時使用者核准），picking 走另一條（先用 Engine 的）會讓同一個畫面兩套做法；先用 Engine 的值就是研究頁比過、沒選的 c（備援值）。比過「Hold 住 World 生成」（`WorldGeneration::Hold`，`engine/orchestration/include/engine/orchestration/WorldGeneration.hpp:18-27`）：會讓整個 World 的遊戲邏輯等一個指標設定檔，UI 外觀也沒有這樣做，不採。
- **`hover_enabled` 拿掉**（卡片判，研究頁第 4.6 節的表有它）：Bevy 分 `is_input_enabled`／`is_hover_enabled`，是因為它的輸入處理（`PointerPressState`）和 hover 是兩個 System；P1 的 `StepPicking` 一次做 hover 與事件，`hover_enabled=false` 在這裡沒有能分開說清楚的意思（只停 hover 卻照樣發按、放，要另寫一套「沒有 hover 的 click」）。要停就 `enabled=false`。之後要分時加欄位，舊檔照讀。
- **`default_input_mapping` 是執行中的旗標**（run condition），不是「掛不掛 System」：資料是非同步讀的，`Build` 時還不知道值；Bevy 的 `is_mouse_enabled` 也是 run condition。`world_ui` 的 `defaultInputMapping` 在程式的 `UiOptions` 裡，是不同的做法（不在本批的範圍，不改）。

### 4.4 輸入的對應 `MapPointerInput`（研究頁第 4.2 節）

- **讀**：`input` 的 `CursorMoved`、`MouseButtonInput`、`CursorLeft`、`KeyboardFocusLost`、`InputEventsDropped`、`KeyboardInput`（各一個 reader）。
- **順序**：依 `time` 穩定合併（同一型別內照 Message 的順序）；`time` 相同時照固定的型別順序：`CursorMoved` → `MouseButtonInput` → `KeyboardInput` → `CursorLeft` → `KeyboardFocusLost` → `InputEventsDropped`（卡片判：先到位置、再按、再取消）。Bevy 不必做這一步（單一 `WindowEvent` 流）；GYO 的 `input` 每則都帶時間（SDL-3），合併是 `input` 已有欄位的直接用法，不改 `input` 的形狀。
- **寫** `PointerInput`（指標一律 `PointerId{Mouse, 0}`；`location.target = kMainTarget`，`input` 只有一個視窗）：

| `input` | `PointerInput` | 備註 |
|---|---|---|
| `CursorMoved` | `Move{delta = 位置 − 上一個位置}` | 第一次（沒有上一個位置）delta＝0，只建位置（P1：零 delta 的 Move 不吐事件）。按著時位置可在視窗外（`Input.hpp:117-121`），照原值傳 |
| `MouseButtonInput` | `Press`／`Release`，`Left→Primary`、`Right→Secondary`、`Middle→Middle`；`Back`／`Forward` 略過（同 Bevy `input.rs:172`） | 位置用這一則自己的 `position` |
| `CursorLeft` | `Cancel` | 之後滑鼠沒有位置，直到下一則 `CursorMoved`（同 `input` 的 `CursorPosition`） |
| `KeyboardFocusLost`、`InputEventsDropped` | `Cancel` | 丟事件時不知道丟了什麼，同 `input` 的 IN-3 當失焦處理（卡片判） |
| `KeyboardInput{keyCode = cancelDragKey, Pressed, !repeat}` | 滑鼠**正在拖**時 `Cancel`；沒在拖時不寫 | 「正在拖」讀上一幀的 `PickingState`（同一幀才開始的拖，這一則 Esc 不取消；卡片判，寫進 Module 頁） |

- `modifiers`：`MouseButtonInput`、`CursorMoved` 不帶修飾鍵；照最近一則 `KeyboardInput` 的 `modifiers`（`Input.hpp:83-92`）記著，填進每則 `PointerInput`（P1 D7 的接合點）。失焦時清掉。
- **Esc 同時被 `world_ui` 當「取消」**：P2 不處理（研究頁第 4.2 節「這個 Esc 不再給 `world_ui`」是 P4 讓 `world_ui` 讀同一幀的 `DragEnded{cancelled}`）。
- **作者寫的指標**（手把游標、測試）：在 `PickingInputSet` 裡寫 `PointerInput` Message（`Custom` 指標）；`defaultInputMapping=false` 時全部自己寫。

### 4.5 事件的兩路（Q2＝C；Q1＝B＋繼承，使用者 2026-12-11）

- `StepPicking` System：`EntityLookup{parentOf ← Query<const ChildOf>, pickableOf ← Query<const Pickable>}`（P1 D1 的膠水），`StepPicking(state, {這一幀的 PointerInput, 這一幀的 PointerHits, lookup, settings.gestures})`。
- 每則事件照 `StepPicking` 給的順序：先把**事件 struct 本身** `Commands::Trigger(事件, 事件.target)`，再寫一則 `PickingMessage{事件}`（照 Bevy `events.rs:873` 一帶：先 trigger 再 write）。送出是一個迴圈：`std::visit` 一個泛型 lambda 對每個型別做同一件事（`Trigger` 的 `E` 從具體型別推導，不經 base），沒有逐型別的程式。
  - **observer 那一路**：16 個 struct 各自登記成 Event。會傳播的 14 個型別宣告 `PropagateAlong = Kernel::ChildOf`（P1 已寫；**和 #481 合併後的名字一致**，`Params.hpp:205-218`，不必改），`PointerEntered`／`PointerLeft` 不宣告。Observer 在這個 stage 的同步點最後一步收到，依記錄先後；一則傳播完才送下一則（#481）。`OriginalTarget()`＝`target`；observer 可以 `StopPropagation()`。
  - **Message 那一路**：一個型別 `PickingMessage{PickingEvent event}`。讀的人用一個 reader，照 `StepPicking` 的先後看到這一幀所有指標的所有事件（`std::get_if<Dropped>(&m.event)`）。Message 與 Event 是不同型別，Kernel 不動，不碰 R-6（第 12 節 Q1）。
  - **`path` 與傳播走的階層**：`path` 是 `StepPicking` 那一刻的 `ChildOf`；傳播走同步點套用完的 `ChildOf`。同一個 stage 裡有人在 `StepPicking` 之前改了父子（Commands）才會不同；寫進 Module 頁，不另處理（Bevy 的 Message 沒有 `path`，沒有對照）。
- `ready` 前與 `enabled=false`：讀掉這一幀的 `PointerInput` 與 `PointerHits`、不呼叫 `StepPicking`、不寫事件；狀態凍結（Bevy 的 run condition 同樣讓狀態停在原地）。讀掉是為了重新開啟時不把關掉期間的輸入補送（卡片判）。

**事件 struct 的寫法：繼承（使用者定；P1 的 `Events.hpp` 由本卡改）**

- 16 個事件的共用欄位，從成員 `PointerEventHead head;`（組合）改成繼承：`struct Dropped final : PointerEventHead { using PropagateAlong = Kernel::ChildOf; …自己的欄位 };`。`PointerEventHead` 拿掉 `final`。讀的地方從 `e.head.target` 變成 `e.target`。
- 使用者要的性質：改共用欄位，只動 base；改一個事件，只動那個 struct；新增事件，只寫 struct、再加進 `PickingEvent` 的 variant。`PickingMessage`、送出迴圈、讀的人都不動。
- 對 Kernel 沒有影響：登記、Trigger 都照具體型別；`PropagateAlong`、`kInSummary` 各自寫在 struct 裡，base 沒有，所以 `PointerEntered`／`PointerLeft` 照舊不傳播。
- 已告知使用者的代價：位置式的 aggregate 初始化，base 要寫在最前（`Dropped{{head…}, …}`）；以值傳 base 會 slicing，所以一律傳具體型別或 `PickingEvent`。
- **補充的代價（C++20 的規則，修訂 1 查到）**：designated initializer 只能指名這個 class 自己的成員，不能指名 base 或 base 的欄位。P1 `StepPicking.cpp` 現在有 18 處 `E{.head = Head(…), .button = …}`，都要改寫。
  - 卡片判：不改成純位置式。例如 `Dragged{head, button, distance, delta}` 裡 `distance` 與 `delta` 都是 `Vec2`，寫反照樣編得過。
  - 改用 `StepPicking.cpp` 內的私有 helper `template <class E> E With(PointerEventHead head, E event)`，在 helper 裡設 base；自己的欄位照樣用名字寫：`With(Head(…), Dropped{.button = …, .dropped = …, .hit = …})`。base 在 designated 初始化裡不寫時是值初始化，接著由 helper 設好。這個 helper 只在 `StepPicking.cpp` 內，不進公開介面。
  - Apple clang 21 以 `-std=c++20 -Wall -Wextra -Wpedantic` 編過示意碼，沒有警告；指名 base 的欄位會報錯。示意碼在本卡 scratchpad，未入庫。
  - 未確認：GCC 14 與 MSVC `/W4` 對「designated 初始化省略 base」會不會警告。如果會，改成先 `E e{}` 再逐欄設值，同樣保留欄位名；L1 三平台會看到結果。
- **偏離 Bevy（W8）**：Bevy 用組合。每個事件有成員 `entity` 與 `pointer: Pointer`（`events.rs:74-84`、`:173-185`），共用的存取由 `impl_pointer_event!` 巨集補上（`:159-167`）。舊版 Bevy 的 `Pointer<E>` 包法在這個版本已經沒有了。偏離的只是寫法，膠水 0。

### 4.6 `PickingInteraction`（研究頁第 4.4 節；P1 宣告第 11 節第 10 項留給 P2）

- 值：`Pressed`＝`IsPressed(e)`（從它開始按、還按著，移出去也算；Q3 A）；否則 `Hovered`＝`IsDirectlyHovered(e)`；否則 `None`。
- **偏離 Bevy 兩處**：(1) Bevy 的 `Pressed` 是「被 hover 且那個指標有任一鍵按著」（`hover.rs:369-380`），在別處按下再移進來也算 Pressed、移出去就不算——和 Q3 A 正好相反；照 Q3 A。(2) Bevy 自動插到每個被 hover 的實體（`try_insert`，`hover.rs:347`）；這裡只寫已掛的（研究頁第 4.4 節；Bevy 新的 `Hovered`／`DirectlyHovered` 也是作者掛了才更新，`hover.rs:400-441`），避免 hover 一動就改實體的結構。
- 只在值變時寫（變更偵測照常用）。在 `PickingHoverSet` 裡、`StepPicking` 之後。

### 4.7 公開介面的補充（P1、`input`）

| 單位 | 加什麼 | 為什麼 |
|---|---|---|
| `picking` | `PointerInput`、`Pickable`、`PickingState` 加 `static constexpr bool kInSummary = false;` | 登記成 Message／元件／Resource 要嗎有 hash、要嗎宣告不在摘要（`Hash.hpp:33-41`）；指標是本機的輸入，同 `input` 的 IN-5；`PointerHits`、事件已是 `false` |
| `picking` | 16 個事件改繼承 `PointerEventHead`（base 拿掉 `final`）；加 `PickingMessage{PickingEvent event}`（和 `PointerInput`、`PointerHits` 這兩個 Message 放在同一個單位） | Q1＝B＋繼承（第 4.5 節）；放 `picking` 而不放 `world_picking`：P1 的 Message 型別都在 `picking`，讀的人只需要 `picking` 的 header（卡片判） |
| `picking` | `PickingState::IsDragging(PointerId) const` | `MapPointerInput` 判「正在拖才取消」；Bevy 是 `PointerButtonState::dragging` 非空、Godot `gui.dragging` |
| `input` | `KeyCodeFromName(std::string_view) → std::optional<KeyCode>`、`KeyCodeName(KeyCode) → std::string_view`；名字＝列舉的識別字（W3C UI Events 的 `code` 名，Bevy `KeyCode` 的 serde 名也是這套） | `cancel_drag_key` 要從資料讀鍵；之後任何「鍵寫在資料」都用同一張表，不各自寫一份（卡片判；比過「表放在 `world_picking` 私有」：第二個讀鍵的 Module 出現時就重複） |

### 4.8 偏離 Bevy 與接合點

| # | 偏離 | Bevy | 理由 | 衝突點 | 膠水 |
|---|---|---|---|---|---|
| W1 | 輸入依 `time` 合併 | 單一 `WindowEvent` 流 | GYO 的 `input` 是分開的 Message | 合併規則（第 4.4 節） | 約 40 行 |
| W2 | 離開視窗、失焦、丟事件、拖時取消鍵 → `Cancel` | 滑鼠不取消 | 研究頁第 4.2 節（Godot） | 無 | 0 |
| W3 | 指標的位置是 Resource `PointerLocations` | 指標是實體，`PointerLocation` 元件 | P1 D8：指標不是實體 | backend 讀 Resource 而不是 Query | 0 |
| W4 | 設定只從資料、作者那份讀完才跑 | `Default` 寫在程式 | 使用者規則；UI-11 | `ready` 這個 run condition | 約 30 行（照 UI） |
| W5 | 沒有 `is_hover_enabled`、`is_window_picking_enabled` | 有 | 第 4.3 節；GYO 沒有「視窗 backend」（研究頁第 4.4 節，視窗不是實體） | 無 | 0 |
| W6 | `PickingInteraction` 的 `Pressed` 照 Q3 A、不自動插 | 第 4.6 節 | 第 4.6 節 | 無 | 0 |
| W7 | Message 是一個 `PickingMessage{PickingEvent}`，不是每個事件型別本身（Q1＝B） | 同一 struct 兩種 derive、16 個 Message buffer | Kernel 一個型別一種角色（R-6）；一個 reader 看得到跨型別的先後 | 讀的人用 `std::get_if` | 0 |
| W8 | 事件的共用欄位用繼承（使用者定） | 組合：成員 `pointer: Pointer`＋`impl_pointer_event!`（`events.rs:74-84`、`:159-167`） | 改共用欄位只動 base（第 4.5 節） | 建立處不能用 designated initializer 指名 base（第 4.5 節的 helper） | 0（helper 約 5 行，在 P1 內部） |

## 5. Design Invariants（草稿；定稿在合併前核准時，寫進 `picking.zh-Hant.md`）

- **PK-4 改寫（Q1＝B＋繼承）**：「事件的 struct 兩路共用：Trigger 送 struct 本身；Message 是一個 `PickingMessage{PickingEvent}`，包著同一個 struct，照 `StepPicking` 的先後。16 個事件繼承 `PointerEventHead`，共用欄位只寫在 base；新增事件只寫 struct、加進 variant。」
- **PK-7 設定只從資料、不退回**：`PickingSettings` 沒有預設值；Engine 那份寫齊（測試）、作者那份逐欄覆蓋；作者那份讀不了時 picking 不跑並回報，不用 Engine 的值代替。
- **PK-8 一幀的先後**：`InputSet` → `PickingInputSet` → 指標位置 → `PickingBackendSet` → `PickingHoverSet`；同一幀的事件在 `Update` 讀得到，observer 在 `PickingHoverSet` 那個 stage 的同步點收到。
- **PK-9 兩路同序**：observer 收到的與 Message 讀到的，是同一串事件、同樣的先後。
- **PK-10 依賴**：`world_picking` 只依賴 `picking`、`input`、`asset`、`world_asset`、`json`；不依賴 `ui`、`render`、`physics_3d`、任何 backend。

## 6. 不在這一批（理由）

| 不做 | 在哪 |
|---|---|
| 任何 backend、`world_ui` 依賴 `world_picking`、`gyo.ui` 的 `pickable` | P3、P5、P6 |
| `world_ui` 改走 picking、Esc 不再當 UI 的「取消」、命中用哪一幀 | P4 |
| **拿掉指標**（P1 D8）：滑鼠只有一個、不會消失，P2 不需要；觸控加進 `input` 的那張卡補（批次表〈後續小事〉，約 1 h） | 觸控那張卡 |
| 滾輪、觸控、筆、多視窗（`input` 沒有視窗 id） | 沒有點名的需求 |
| 跑 Bevy 確認 D5（本機沒有 Rust 工具鏈，`which cargo` 無）；P2 的取消行為照 P1 已測的 GYO 行為，若實作中發現和 P1 宣告的推論衝突就停下升級 | 〈後續小事〉照舊 |
| 游標圖示 | 研究頁第 10 節 |

## 7. 測試清單

`tests/common/world_picking/`，doctest，標記 `[wpk-…]`；World 用 `TestWorld` 一類的最小組裝，backend 是測試裡的 System（在 `PickingBackendSet` 寫 `PointerHits`）。

| # | 案例 | 對照 |
|---|---|---|
| 1 | Engine 那份寫齊所有欄位、`Complete` 成功；值和第 4.3 節的表一致 | 研究頁第 4.6 節第 2 點 |
| 2 | 作者那份只寫 `drag_threshold`：其他欄位是 Engine 的 | 逐欄覆蓋 |
| 3 | 作者那份錯：不是 JSON、schema、版本、不認得的欄位、型別、負的門檻、負的間隔、不認得的鍵名——各回錯誤、帶檔名與欄位 | §1-9 |
| 4 | 作者那份讀完前沒有事件、`ready=false`；讀完後有；讀失敗時 `ready` 仍 false、`failure` 有原因、沒有事件 | UI-11 同型；PK-7 |
| 5 | 重載：套新值；重載失敗留舊值、`failure` 寫原因 | `LoadUiAppearance` 同型 |
| 6 | `CursorMoved` → `Move`（delta 正確、第一次 delta 0）；按鍵對應三鍵、`Back`／`Forward` 略過 | Bevy `input.rs:121-180` |
| 7 | 依 `time` 合併：移動、按、移動交錯寫在不同 Message 型別，`PointerInput` 照時間；同時間照型別順序 | W1 |
| 8 | `CursorLeft` → `Cancel`，之後 `PointerLocations` 沒有滑鼠、backend 看不到位置；下一則 `CursorMoved` 再有 | W2、W3 |
| 9 | `KeyboardFocusLost`、`InputEventsDropped` → `Cancel` | W2 |
| 10 | 拖著按取消鍵 → `DragEnded{cancelled}`、`PointerCancelled`；沒在拖時按 → 什麼都不寫；`repeat` 不算；`cancel_drag_key: null` 時不取消 | 研究頁第 4.2 節 |
| 11 | `modifiers` 照最近的 `KeyboardInput`，`DragStarted::modifiers` 帶 Shift | P1 D7 |
| 12 | `default_input_mapping=false`：`MapPointerInput` 不寫；作者在 `PickingInputSet` 寫的 `Custom` 指標照常有事件 | 研究頁第 4.5 節 |
| 13 | backend 在 `PickingBackendSet` 讀到這一幀的位置（同一幀的移動） | PK-8 |
| 14 | 父實體的 observer 收到子實體的 `PointerClicked`（傳播）、`OriginalTarget` 是子；中途 `StopPropagation` 父的父收不到；`PointerEntered` 不傳到父 | #481；PK-4 |
| 15 | 兩路同序：observer 記下的事件序列＝`Update` 讀 `PickingMessage` 的序列（型別、target、順序，跨型別交錯，例如 `DragLeft`、`Dropped`、`DragEnded` 在同一幀） | PK-9；Q1＝B |
| 16 | `Pickable` 元件與 `ChildOf` 經 Query 進到 `StepPicking`（`hoverable=false` 的子不收、`path` 有祖先） | P1 D1 |
| 17 | `PickingInteraction`：只寫已掛的；在上面 `Hovered`；按下 `Pressed`；按著移出去仍 `Pressed`；在別處按下再移進來是 `Hovered`；值不變時不寫（變更偵測不觸發） | Q3 A；W6 |
| 18 | `enabled=false` 期間的輸入，重新開啟後不補送 | 第 4.5 節 |
| 19 | 作者的 System 在 `PickingHoverSet` 之前 `Capture`：生效 | P1 抓住 |

P1 的 `tests/common/picking/StepPickingTests.cpp` 有 4 處讀 `e.head.*`，改成 `e.*`。這只改讀法，不改任何判定。

## 8. 突變、改判定的檢證、停止條件

- **突變**（`tests/common/world_picking/mutations.json`，前綴 `wpk-`；D184 範圍 A：新 Module 全部是新的，全跑；`picking` 與 `input` 只動到加的部分，跑 `find` 落在改動範圍的既有突變）：約 16～18 條，例：不依 `time` 合併、`CursorLeft` 不取消、失焦不取消、沒在拖也取消、`repeat` 也取消、作者欄位沒蓋上、負門檻收下、作者檔讀失敗退回 Engine、讀完前就跑、只寫 Message 不 Trigger、Entered 也傳播、Message 與 Trigger 順序不同、`PickingInteraction` 每幀都寫、`Pressed` 要求 hover、停用時不讀掉、`CursorLeft` 後位置還在、`Back` 鍵也對應。只在預期的測試失敗時算 killed。完整重跑在 Linux 主機（`docker --context gyo-linux`）。
- **P1 的突變**（`tests/common/picking/mutations.json`，33 條）：`StepPicking.cpp` 的 18 個建立處都改寫，所以 33 條全跑，不只挑 `find` 落在改動範圍的。其中 `pk-click-count-release` 的 `find`／`replace` 含 `PointerClicked{.head = …}`，要跟著改寫；只改文字，不改它變異的東西（multi-click 次數讀按下時的還是放開時的）。
- **改判定的檢證**：不改任何既有測試的判定。新 Module 的部分是新加的；`picking`、`input` 只加型別旗標與函式；P1 事件改繼承只改讀法（`e.head.x` → `e.x`）和一條突變的 `find` 文字。五點不適用。實作中若要改既有判定，停下照五點寫。
- **停止條件**：超過 24.75 h；單一問題超過 2 h；發現要改 Kernel、`input` 的既有介面、P1 已定的事件語意（改繼承不改語意：欄位、值、順序都照舊）；P1 宣告的 D5 推論在實作中和 GYO 的行為衝突。都停下回報主會話。

## 9. 分批、模型／檔位、估時

```text
picking P2（上段：新 Module 的公開介面、Message／Trigger 登記、資料契約）
├─ 第 0 步  high｜P1 事件改繼承：Events.hpp、StepPicking.cpp 18 個建立處（helper With）、P1 測試讀法、一條突變的 find；P1 突變 33 條重跑  1.5 h
├─ 第 1 步  high｜骨架：modules.csv、CMake、資料檔嵌入、Options、Set、登記、P1 的三個 kInSummary、IsDragging、PickingMessage  1.5 h
├─ 第 2 步  high｜設定：gyo.picking_settings 的 Parse／Apply／Complete、loader、LoadPickingSettings、input 的鍵名表（測試 1-5） 3.0 h
├─ 第 3 步  high｜輸入：MapPointerInput（時間合併、取消的四個來源、modifiers）、UpdatePointerLocations（測試 6-13）          2.5 h
├─ 第 4 步  high｜事件：StepPicking System、兩路（Q1＝B）、PickingInteraction、停用（測試 14-19）                               3.0 h
├─ 第 5 步  high｜Module 頁的 World 端一節與 DI、README、dev_log                                                              1.0 h
├─ 第 6 步  medium｜突變（約 17 條）全跑、Linux 主機完整重跑                                                                  1.0 h
└─ 第 7 步  high｜設計審查、純淨 Code Review、修正、合併前核准頁                                                              3.0 h
                                                                                                                       合計 16.5 h
（修訂 0 是 15.0 h；+1.5 h 是第 0 步。Q1＝B 本身 0 h。）
```

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus／high（本卡） | 上段；navigator：上段不用小模型 |
| 設計審查（批次表〈每批的設計審查〉） | Opus／high，唯讀 | 規則：和實作者同模型；要讀宣告與 Bevy |
| 純淨 Code Review | Fable／high（`pure-code-reviewer`） | 機制級：新 Module 的 World 端、Kernel 的 Trigger 與 Message 登記（`pure-review-fable-only-for-mechanism`） |
| 突變的執行 | Opus／medium | 執行與記錄 |
| 檢證者 | 不需要 | 沒有改判定 |

PR：本 draft PR（base `gyo2`），核准後實作接著推（`fewer-prs`）。L1 三平台（linux-x64、windows-x64、macos-arm64）。證據放主 checkout 的 `build/evidence/v8-arch-gyo2-picking-p2/`。

## 10. 完成條件

第 7 節全部通過；突變全跑、存活的逐條分類；本機 `ctest -L cpu` 通過；Linux 主機完整重跑；L1 三平台綠；設計審查與純淨 Code Review 的結論寫進合併前核准頁；Module 頁的 DI 定稿；dev_log 與實作同一變更。

## 11. 卡片自己判的（隨動工前核准，可推翻）

1. **作者設定讀完才跑、不先用 Engine 的**（第 4.3 節；照 UI-11）。研究頁第 4.6 節的未確認到此結案。
2. **拿掉 `hover_enabled`**（第 4.3 節）。
3. **`default_input_mapping` 是執行中的旗標**（第 4.3 節）。
4. **`cancel_drag_key` 可寫 `null`**：不想用鍵取消的作者不必挑一個用不到的鍵（AGENTS §1-10）。
5. **輸入依 `time` 合併、同時間的型別順序**（第 4.4 節）。
6. **丟事件也當取消**（第 4.4 節；`input` IN-3 同理）。
7. **取消鍵只看上一幀的「正在拖」**（第 4.4 節）。
8. **指標位置放 Resource `PointerLocations`**（W3）。
9. **`PickingInteraction` 照 Q3 A、只寫已掛的**（第 4.6 節）。
10. **停用時讀掉、不補送**（第 4.5 節）。
11. **設定編解碼放 `world_picking`**（第 4.1 節；保住 PK-6）。
12. **鍵名表放 `input`、名字照列舉識別字**（第 4.7 節）。
13. **不依賴 `window`**（第 4.1 節；研究頁第 4.1 節有寫，用不到）。
14. **三個公開 Set**（Input／Backend／Hover），照 Bevy `PickingSystems` 取用得到的三段；Bevy 的 PostInput、PostHover、Last 沒有使用者，不建（要時加）。
15. **`PickingMessage` 放 `picking`**（第 4.7 節）：P1 的 Message 型別（`PointerInput`、`PointerHits`）都在 `picking`。修訂 1 加。
16. **建立處用私有 helper `With` 設 base，不改純位置式**（第 4.5 節）：保住欄位名，同型別欄位寫反時才看得出來。修訂 1 加。

## 12. 要使用者定的

### Q1　Message 那一路，用什麼型別寫（**已定：B＋繼承**，使用者 2026-12-11，HANDOFF `v8-arch-gyo2-1211-picking-p2-q1-inherit`）

**決定**：Message 那一路用一個 `PickingMessage{PickingEvent event}`，Trigger 那一路用 16 個事件 struct 本身（B）。另外，事件的共用欄位改成繼承 `PointerEventHead`，取代 P1 的成員 `head`。寫法、代價與補充的代價都在第 4.5 節。

**情境**：背包頁讀拖放。同一幀裡可能有 `DragStarted`、`Dragged`、`PointerMoved`、`Dropped`、`DragEnded`、`DragLeft`。研究定了「兩種都發」（Q2＝C），P1 把每個事件做成一個 struct，打算讓「同一個型別」同時當 Message 與 Trigger 的事件（PK-4，照 Bevy）。**但 GYO 的 Kernel 一個型別只能登記一種角色**：`Registrar::Message<E>` 與 `Registrar::Event<E>` 都經 `ClaimType`，同一個 `TypeKey` 第二次登記會報 R-6「type registered twice」（`engine/ecs/kernel/src/Registry.cpp:215-242`、`:449-480`）。#479、P1、#481 的宣告都沒查到這一點。

**比過的選項**（修訂 0 交給使用者的內容）：
- A：Kernel 改成一個型別可以兼 Message 與 Event（完全照 Bevy）。要動 Kernel 公開規則，約 +4～6 h；讀的人看不到跨型別的先後。
- **B（選）**：一個 `PickingMessage`。Kernel 不動，膠水 0；一個 reader 照先後看到一幀全部事件。研究頁第 4.4 節、P1 宣告第 4.6 節要的就是這個，背包的拖放也需要跨型別的先後。
- C：每個事件型別一個包裝（+1 h）。同時有 A 與 B 的缺點，不推薦。
- 主會話另記了兩個沒選的：Message 路用 template `AsMessage<E>`（會失去跨型別的先後）；Trigger 自動登記（使用者說「不是自動登記」）。

**別家對照**：Bevy 同一個 struct 兩種 derive，16 個 Message buffer（`events.rs:746-763`），跨型別的先後看不到。Godot 的 GUI 輸入是一條 `_gui_input(InputEvent)` 的多型流。DOM 是一條事件流，用 `type` 區分。Unity uGUI 經 `ExecuteEvents` 直接呼叫。flecs 只有 observer。B 的 Message 那一路和 Godot、DOM 同型，observer 那一路和 Bevy、uGUI、flecs 同型。

**影響**（已改）：第 4.2、4.5、4.7、4.8（W7、W8）節，PK-4，測試 15，第 8 節（P1 突變），第 9 節（第 0 步，+1.5 h）。P3、P4、I4-ui 讀 `PickingMessage`。

### Q2～Q5　實作中審查提出、動到 P1 語意或本頁設計的四件（**已定：都選 B**，使用者 2026-12-12，HANDOFF `v8-arch-gyo2-1212-496-p2-q2-q5-b`）

實作後的設計審查（Opus／high）與純淨 Code Review（Fable／high）提出四件。每件都動到 P1 的語意或本頁已核准的設計，碰到第 8 節的停止條件，所以卡片停下、交使用者定。使用者在 side chat 選「A＝四件都選 B（建議）」（另一個選項是逐件討論），原話「A，下一件」。每件卡片原本另有「維持現狀、寫成限制」一個選項。合計 +5 h，總估約 22 h，在停止條件 24.75 h 內。

- **Q2 取消鍵 → P1 加 `CancelDrag`**。原本借用整個指標的 `Cancel`：hover 閃一幀、游標下的實體收到 `PointerCancelled`；「正在拖」讀上一幀的 `PickingState::IsDragging`，同一幀才開始的拖取消不到。改成 P1 的輸入動作 `CancelDrag`：`StepPicking` 照輸入順序判斷有沒有在拖，有就 `DragEnded{cancelled}`＋`DragLeft`，忘掉那個鍵的按下（之後放開不算 click）；hover 不動、不送 `PointerCancelled`。拿掉 `IsDragging`。對照：Godot `ui_cancel` 只收掉拖放（`viewport.cpp:2310-2314`）；Bevy 沒有取消鍵。
- **Q3 指標離開 → P1 加 `Leave`、公開 `PickingPostInputSet`**。原本只有滑鼠能離開（私有 `MouseState` 側通道告訴 `UpdatePointerLocations`），作者的 `Touch`／`Custom` 指標沒辦法說「不在了」；離開後的取消鍵、失焦還會用 (0,0) 的假位置送 `Cancel`，把滑鼠放回 (0,0)。改成 `PointerInput` 的 `Leave`，所有指標一視同仁：拖與按下收掉、這一幀 hover 離開、幀末沒有位置；不送 `PointerCancelled`（要的話先送 `Cancel` 或 `Release`，同 Bevy 觸控結束）。`UpdatePointerLocations` 遇到 `Leave` 拿掉位置，放進公開的 `PickingPostInputSet`。拿掉 `MouseState`（滑鼠的記憶改成 `MapPointerInput` 的 `Local`），滑鼠不在視窗上時不寫任何輸入。P1 加 `PickingState::Pointers()`（給 Q5 用；實作後的審查改成 `LocationOf` 與 `CancelPointers`，見修訂紀錄）。對照：Bevy `PointerLocation{location: Option<Location>}`（`pointer.rs:184-189`）、觸控結束移除指標（`input.rs:285-303`）、`PickingSystems::PostInput`。
- **Q4 開關搬出資料檔**。原本 `enabled`、`default_input_mapping` 寫在 `gyo.picking_settings`，作者的檔重載時整份蓋掉執行中改過的開關。改成：資料檔只留調校值（`drag_threshold`、`multi_click_interval`、`cancel_drag_key`），寫 `enabled` 或 `default_input_mapping` 是不認得的欄位；`enabled` 改成執行時的 Resource `PickingSwitch{enabled = true}`，重載不碰；`defaultInputMapping` 改成 `PickingOptions` 的掛載選項，false 時不掛 `MapPointerInput`（和 `world_ui` 的 `UiOptions::defaultInputMapping` 一致）。對照：Bevy `PickingSettings` 是執行時的 Resource（`lib.rs:308-351`）。名字 `PickingSwitch` 是卡片判（Engine 沒有執行時開關 Resource 的先例）。
- **Q5 停用與重新開啟的那一幀**。原本凍結：停用期間放開被丟，重新開啟後鍵卡在按下、hover 停在舊位置。改成：停用的那一幀，`StepPickingEvents` 對每個有位置的指標送一則 `Cancel`（拖照常收尾、按下清掉、hover 離開），不處理那一幀本來的輸入；重新開啟的那一幀，`MapPointerInput` 先補一則滑鼠現在位置的 `Move`（delta 0）。卡片補的一處：停用期間游標離開了視窗、picking 還記著滑鼠的位置時，補的是 `Leave`，不然 hover 會照舊位置重建。

**影響**（已改）：P1 的 `Pointer.hpp`、`PickingState`、`StepPicking`（`picking.zh-Hant.md` 第 2.1、2.4、2.5 節）；World 端的設定欄位、`PickingOptions`、`PickingSwitch`、`PickingPostInputSet`、`MapPointerInput`、`UpdatePointerLocations`、`StepPickingEvents`（`picking.zh-Hant.md` 第 4 節、PK-8）；P1 宣告的修訂紀錄。測試與突變記在 dev_log。

## 修訂紀錄

- 2026-12-11：新頁（修訂 0）。
- 2026-12-12：修訂 2。Q2～Q5 使用者定四件都選 B（主會話轉來，HANDOFF `v8-arch-gyo2-1212-496-p2-q2-q5-b`）。第 12 節加 Q2～Q5（含卡片補的「重新開啟時補 `Leave`」與名字 `PickingSwitch`）；第 4.3、4.4 節的開關、輸入對應、取消鍵、離開，以第 12 節為準。
- 2026-12-12：Q2～Q5 實作後的兩份審查（設計審查第二次、純粹 Code Review 第二次）改了做法，決定不變：`Pointers()` 改成 `LocationOf`；停用那一幀的取消改由 P1 的 `CancelPointers` 做（World 端不再捏造 `Cancel` 輸入）；跑不跑由 `UpdatePickingRun` 每幀判一次，兩個 System 不再各記一份；picking 不跑時 `UpdatePointerLocations` 也不寫；最後一則是 `Leave` 的指標幀末被忘掉；一幀任何位置有 `Cancel` 或 `Leave` 都不建 hover。細節在 dev_log 與合併前核准頁。
- 2026-12-11：修訂 1。Q1 使用者定「B＋事件共用欄位改繼承」（主會話轉來）。改第 4.2 節（`PickingMessage`、`Events.hpp` 示意）、第 4.5 節（兩路與繼承；補充 designated initializer 的代價與 helper，卡片判）、第 4.7 節、W7、新 W8、PK-4、測試 15、第 8 節（P1 突變 33 條全跑、一條 `find` 改寫）、第 9 節（第 0 步 +1.5 h，合計 16.5 h，停止 24.75 h）、第 12 節（Q1 已定）。Bevy 的組合寫法照 `6a911653f` 更正為成員 `pointer: Pointer`（`events.rs:74-84`）。
