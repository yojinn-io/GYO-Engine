<!-- batch: old-architecture-target-v2 -->
# 事前宣告：picking P4——一般 `gyo.ui` 的指標互動改走 picking（`v8-arch-gyo2-picking-p4`）

更新：2026-12-13（修訂 2：canvas 合一時按下不藏焦點框，主會話判）；2026-12-12（修訂 1：敵對式檢查的處置）。

屬上段：`gyo.ui` 的資料契約升版（v6）、UI 的互動機制（指標改收 picking、按鈕觸發時點、hover 與焦點分開）、UI-RC3 的判定（根之間遮擋）；第 0 步另動 `world_asset` 的公開介面與 `world_picking`、`world_ui` 的設定狀態型別。所以先交宣告，動工前核准後才寫程式。

上層：
- picking 研究 #479 修訂 9（`research/picking-module-research.zh-Hant.md`）：第 4.2 節（第 222 行，拖時 Esc）、第 4.6 節（第 315～336 行，`ui_pointer.defaults.json`）、第 6.1～6.4 節（第 354～452 行）、第 7 節遷移表（第 456～468 行）、第 8 節 P4 列（第 479 行）、第 9 節 Q3、Q4、Q4-補、Q7。
- picking P1（#485）、P2（#496）、P3（#507）：`picking.zh-Hant.md`（PK-1～PK-10）、`ui.zh-Hant.md`（第 4.5、4.6、8 節，UI-12、UI-13）、P3 宣告第 6 節（交給本卡的六列）、P3 dev_log。
- UI 元素實體 #482（PR-1）、#491（PR-2）：`ui-node-entities-declaration.zh-Hant.md` 第 10 節（互動用哪一幀交給 P4）、#491 合併前核准頁第 4 節（帶到後續）。

Q1～Q7、Q4-補已由使用者定，本頁不重開。開卡：使用者在主會話說「P4 開卡」（2026-12-12）。

**用詞**：「卡片判」＝本卡照命名規範、別家原始碼、已定的原則自己判的，可以推翻。「Bevy」＝`~/Code/GitHome/bevy` `6a911653f`；「Godot」＝`~/Code/GitHome/godot` `94fc09c`。「互動元素」＝`IsInteractive` 為真的三種：button、horizontal_slider、text_field。

## 0. 根據與讀的版本、時間估計

- 程式：`origin/gyo2` `ed665e4ca`（含 #485、#491、#496、#507）。
  - `world_ui`（`engine/modules/world_ui/src/WorldUiModule.cpp`）：`MapUiInput` 把滑鼠左鍵與游標寫進 `UiInput` 的五個指標欄位（`:223-227`）；`UpdateUi` 每個根把指標換到視區（`ToViewportPixels`，`:322-326`），呼叫 `InteractUiNodes`（`:300-346`）；`PickUiNodes`（P3 的 backend，`:964-980`）排在 `SyncUiNodes` 之後、`UpdateUi` 之前（`:1050-1064`）。`UpdateUi` **沒有**排在 `PickingHoverSet` 之後（目前不讀 picking）。
  - `ui`：`UiInput` 的指標欄位 `pointerAvailable`、`pointerPixels`、`pointerPrimaryPressed`／`Held`／`Released`（`engine/modules/ui/include/engine/ui/UiTypes.hpp:184-188`）；`InteractUiNodes` 的指標段（`engine/modules/ui/src/UiInteract.cpp:312-367`：`HitTestUiLayout` 用這一幀的版面、移動給焦點、按下觸發按鈕、文字框放游標、滑桿抓住）；`UiRootState` 的互動欄位 `focused`、`captured`、`pressed`、`pointer`（`UiRoot.hpp:123-130`）；繪製的狀態色 `UiCompose.cpp:145-159`（`pressed ← focused ← normal`）、`:269`。
  - `HitTestUiLayout`（`UiLayout.hpp:63`）的呼叫者：`UiInteract.cpp:312`、`games/object_fps_pvp/src/client_main.cpp:178`（診斷 `HitAt`）、測試 `RuntimeTests.cpp:224`、`:350`、`:355`、`:681`、`WrapBindingTests.cpp:393`。
  - `gyo.ui` 最新是 v5（`UiDocument.hpp:25`）；`UiButtonColors{normal, focused, pressed}`（`:155-159`，button、slider、text_field 的 `background`）；`UiCanvas{defaultFocus, cancelAction, focusOrder}`（`:225-232`）。
  - `world_picking`：`PickingState::Capture`／`ReleaseCapture`、`IsHovered`、`IsPressed`、`LocationOf`（`engine/modules/picking/include/engine/picking/PickingState.hpp:73-90`）；抓住時 hover 只有它（`StepPicking.cpp:182-183`）；`CancelDrag` 不放抓住（`PickingState.hpp:87-88`）；取消鍵 → `CancelDrag`（`picking.zh-Hant.md` 第 4 節）。事件經 Message `PickingMessage` 在 `PickingHoverSet` 寫出，observer 在那個 stage 的同步點才收到（PK-8）。
  - 讀設定檔的三份：`world_performance_overlay`、`world_ui`（`UiAppearance`：`CMakeLists.txt` 的 hex 嵌入、`LoadUiAppearance` `WorldUiModule.cpp:838-874`、`UiAppearanceState{ready, failure}`）、`world_picking`（`PickingSettings.cpp` 201 行、`LoadPickingSettings`、`PickingSettingsState{ready, failure}`）。
- Bevy：`crates/bevy_ui_widgets/src/button.rs`、`slider.rs`，`crates/bevy_input_focus/src/pointer_focus.rs`、`lib.rs`、`tab_navigation.rs`，`crates/bevy_picking/src/events.rs`。Godot：`scene/gui/base_button.{h,cpp}`、`scene/main/viewport.cpp`。行號在第 3 節。
- **估時**：宣告約 4 h（本頁＋讀碼＋敵對式檢查的處置）；實作 **16.5 h**＝第 0 步（讀設定檔收斂）5 h＋P4 本體 11.5 h（研究估 12 h：沒有翻譯層 −3 h 已含；加 Client 與 ui 測試的改寫量 +1 h、`HitAt` 改讀 picking 與滑桿寬 ≤ 0 +0.5 h、設計審查與純淨 Code Review 及處置 1.5 h；`ui_pointer.defaults.json` 用第 0 步的模板，只剩 0.5 h）。停止線 **25 h**（1.5 倍）。第 0 步若改成另開卡（第 14 節），本卡 11.5 h、停止線 17 h。

## 1. 先用遊戲講

暫停選單（`pause` canvas，`acceptsInput`）疊在 HUD（`acceptsInput = false`）與 3D 世界上。按 Esc 叫出來時，焦點在「続ける」、焦點框亮著（鍵盤叫出來的）。

1. 滑鼠移到「設定」上：picking 說 hover 的是「設定」這個按鈕實體。「設定」畫 `hovered` 外觀（文件沒寫 `hovered` 就畫 `normal`），焦點仍在「続ける」、框照舊亮（Q4＝A）。
2. 在「設定」上按下：`PointerPressed` 的 `path` 有「設定」→ 焦點給「設定」、焦點框藏起來（滑鼠用的人不需要框，Bevy `InputFocusVisible`）；「設定」畫 `pressed`。**還沒觸發**。
3. 按著移到「続ける」上：「設定」不再畫 `pressed`（按著但不在上面；Godot `pressing_inside`），「続ける」畫 `hovered`（它被 hover，只是不是被按的那個）。放開：`PointerClicked` 只在「按下與放開在同一個實體」時才有，這裡沒有 → 什麼都不觸發（Q7＝A，可以反悔）。
4. 再按一次「設定」並在上面放開：`PointerClicked` → `UiAction{"pause.settings"}`（同一幀，遊戲在 `Update` 讀到）。
5. 換到設定頁（canvas `settings`），在音量滑桿上按下：值跳到指標的位置、滑桿被抓住（picking 的 `Capture`）；按著往右拖出滑桿外，值一直跟著；拖超過 10 像素之後按 Esc：拖被取消（`DragEnded{cancelled}`），滑桿停住，**這個 Esc 不關設定頁**（研究第 4.2 節）。沒在拖的時候按 Esc：設定頁的 `cancel_action`（回上一頁）。
6. 主選單的 canvas 寫了 `"hover_moves_focus": true`：滑鼠移到哪個選項，焦點（框）就到哪；之後按 ↓ 從那裡接著走；滑鼠不動、用手把捲動清單時，焦點不會被靜止的游標搶回去（Q4-補 第 1 點）。
7. 兩份文件疊著：暫停選單底下有另一份 `acceptsInput` 的文件，點在暫停選單的面板上（不是按鈕），下面那份文件的按鈕**不會**收到（UI-RC3：上層擋住下層）。鍵盤照舊給每個 `acceptsInput` 的根。

## 2. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 一般 `gyo.ui` 畫面全部走 picking；指標走 picking、鍵盤與手把走焦點 | 使用者（研究修訂 1 的範圍追加）；研究第 6.4 節 | 整份 |
| pressed＝從它開始按、按住期間（`:active`） | 使用者（Q3＝A） | 第 4.4、4.5 節讀 `PickingState::IsPressed` |
| hover 與焦點分開：移動不給焦點、按下才給、`hovered` 外觀、`focusVisible` | 使用者（Q4＝A） | 第 4.4、4.5 節 |
| 選單可合一：canvas 的 `hover_moves_focus`，沒寫時 `false`，值在資料；混用四點細節 | 使用者（Q4-補＝A）；四點細節是研究卡判 | 第 4.4 節 |
| 按鈕預設放開時觸發（`"release"` 在資料），逐個可改 `"press"` | 使用者（Q7＝A） | 第 4.4 節 |
| 預設值都放在資料：Engine 附預設資料檔、作者逐欄覆蓋、程式不寫數字 | 使用者（研究修訂 6；擴到所有 Module `-1210-defaults-in-data-all-modules`） | 第 4.3 節、第 0 步 |
| 拖時 Esc 取消拖、這個 Esc 不給 `world_ui` | 研究第 4.2 節（研究卡判，隨研究核准）；P2 宣告第 199 行把「讀同一幀的 `DragEnded{cancelled}`」交給 P4 | 第 4.6 節 |
| UI backend 讀上一次畫出來的版面（照 Bevy） | 研究第 5 節第 5 點；P3 已實作 | 第 4.7 節（互動也用它） |
| `ui` 不依賴 `picking`（UI-1） | UI 頁 | 互動 System 在 `world_ui`；`ui` 只收已解好的旗標 |
| ECS 機制以 Bevy 為主參考，偏離寫衝突點與膠水 | 使用者（`bevy-primary-reference`） | 第 3、4.10 節 |
| 一般畫面的 `gyo.ui` 檔不必改、遊戲讀的 `UiAction` 不變 | 研究第 7 節 | 第 7.4 節 |

**Engine 還是作者**：「按鈕什麼時候算按到、滑桿跟著誰、焦點什麼時候顯示」是每個用 `gyo.ui` 的遊戲都要的互動機制，四家都放在 UI 系統裡（Bevy `bevy_ui_widgets`、Godot `BaseButton`、uGUI `Selectable`、瀏覽器）。哪張 canvas 要選單式合一、哪個按鈕按下就觸發，是作者在資料裡選（AGENTS.md §1 第 1、10 條）。

## 3. 別家對照

| 點 | Bevy（主參考） | Godot | 本份 |
|---|---|---|---|
| 指標事件的接法 | widget 掛 observer：`button_on_pointer_down`／`_click`／`_up`／`_drag_end`／`_cancel`（`bevy_ui_widgets/src/button.rs:62-141`）；事件沿 `ChildOf` 傳上來，按鈕 `propagate(false)` | `BaseButton::_gui_input` 收 Viewport 分派的事件（`base_button.cpp:245-290`） | `UpdateUi` 讀這一幀的 `PickingMessage`，沿 `target`＋`path` 找第一個互動元素（等同 Bevy 傳到按鈕再停）。**偏離**：不用 observer（第 4.10 節 E1） |
| 按鈕的「被按著」 | widget 自己的 `Pressed` 標記：按下時加、放開／拖結束／取消時拿掉（`button.rs:96`、`:112`、`:125`、`:138`） | `status.press_attempt` | 不另記：讀 picking 的 `PickingState::IsPressed`（按下時 hover 的實體，到放開、取消、離開為止，`PickingState.hpp:83-84`）（E4） |
| 觸發時點 | 預設 click（放開，`button.rs:62-78`）；`ActivateOnPress` 在按下（`:37`、`:96-99`） | `action_mode` 預設 `ACTION_MODE_BUTTON_RELEASE`（`base_button.h:67`），在 `base_button.cpp:257-262` 判 | 同：預設由資料 `"release"`，按鈕寫 `activate_on: "press"` 改按下 |
| pressed 外觀 | 範例讀 `Pressed`＋`Hovered`（作者決定） | `get_draw_mode`：按著時只在 `pressing_inside` 才畫 pressed（`base_button.cpp:396-420`） | 同 Godot：被按著（它或子孫 `IsPressed`）而且被 hover 才畫 `pressed`（第 4.5 節） |
| 滑桿 | 按下設值、插 `Pressed`（`slider.rs:266-308`）；拖開始時 `capture_map.capture`（`:382-402`）；拖結束（含取消）放掉（`:447-492`） | `Slider::gui_input` 按下開始拖、`mouse_focus` 隱含抓住 | 按下時設值並 `Capture`；之後這個指標的每次移動都改值；放開、取消、拖被取消時停。**偏離**：抓住在按下而不是拖開始（E2） |
| 按下給焦點 | `click_to_focus`：按下就藏焦點框、對被按的實體發可冒泡的 `AcquireFocus`，找到可聚焦的祖先，找不到就清成視窗（`bevy_input_focus/src/pointer_focus.rs:29-51`） | `Control` 按下時 `grab_focus(true)`（隱藏焦點框，`viewport.cpp:2004`） | 按下時沿 `path` 找互動元素：有就焦點給它、`focusVisible = false`。**偏離**：按在非互動處不清焦點（E3） |
| 焦點框顯示 | `InputFocusVisible`（`lib.rs:192`，預設 false）；Tab 設成 true（`tab_navigation.rs:392-401`） | `hide_focus`；程式的 `grab_focus()` 預設顯示 | `UiRootState::focusVisible`：canvas 啟用時 true（同 Godot 的程式給焦點）、指標按下 false、焦點鍵（前後、調整、確定）true |
| 拖時取消 | 沒有取消鍵 | `gui.dragging` 時 `ui_cancel` 取消並吃掉輸入（`viewport.cpp:2311`） | `world_picking` 已把取消鍵寫成 `CancelDrag`；`UpdateUi` 看到同一幀有 `DragEnded{cancelled}` 就不把 Esc 當畫布的取消（第 4.6 節） |
| 選單 hover 搬焦點 | 沒有 | `PopupMenu` 的 `_mouse_over_update` 只在滑鼠移動時改索引（`popup_menu.cpp:916-952`；研究 Q4-補） | canvas 的 `hover_moves_focus`，只讀 `PointerMoved`（研究 Q4-補 的四點） |
| 互動用哪一幀 | 上一幀 `PostUpdate` 的版面（`ui_picking` 在 `PreUpdate` 讀 `UiStack`、`ComputedNode`，`bevy_ui/src/picking_backend.rs:101`） | 即時 | 上一次畫出來的（同 Bevy、同 P3 的 backend）；第 4.7 節 |

## 4. 設計

### 4.0 第 0 步：讀設定檔收斂（〈後續小事〉「讀設定檔整段複製到第三份」，觸發「P4 開卡之前」）

P4 要加的 `ui_pointer.defaults.json` 會是第四份「Engine 值＋作者檔＋重載」。先把三份收成一份再加，第四份只剩資料型別與欄位表（卡片判，第 11 節第 1 項；另開卡的選項在第 14 節）。

1. **CMake 函式 `gyo_embed_text(<target> <檔> <C++ 名字>)`**（`build/cmake/`）：讀檔、轉成位元組、產生一個 `.cpp` 定義 `std::string_view <名字>()`、加進 target、檔改了重新 configure。三份的 `file(READ … HEX)`＋`configure_file(*.cpp.in)` 換成它，`*Text.cpp.in` 與 `*Text.hpp` 拿掉。
2. **`world_asset` 的模板 System**（新標頭 `engine/world_asset/AuthorOverlay.hpp`，名字卡片判）：

   ```cpp
   // What a Value read from the engine's file and the author's (an asset of type Patch) is: the author's applied over
   // the engine's once loaded, again after each reload; a reload that failed keeps the value read before.
   enum class AuthorOverlayStatus : std::uint8_t { EngineOnly, Waiting, Ready, ReloadFailed, Failed };
   template <class Value> struct AuthorOverlayState { AuthorOverlayStatus status; std::optional<Asset::AssetLoadFailure> failure; };
   template <class Value, class Patch, auto Apply> SystemResult LoadAuthorOverlay(/* Res<source>, AssetRequests, AssetView, Local, ResMut<Value>, ResMut<AuthorOverlayState<Value>> */);
   ```

   - 行為照現在的 `LoadUiAppearance`（`WorldUiModule.cpp:838-874`）與 `LoadPickingSettings`：第一次讀到 → `Ready`；沒讀到 → `Waiting`；讀失敗 → `Failed`（帶原因，不退回 Engine 的值，UI-11、PK-7）；重載失敗 → `ReloadFailed`（留舊值、帶原因）；重載成功 → `Ready`、清原因；沒給作者檔 → `EngineOnly`。`{ready, failure}` 的四種組合都有用到（`ready` 而且有 `failure`＝重載失敗，`WorldUiModule.cpp:852-856`），但意思要從兩欄組出來、讀的地方各自組；改成列舉讓每個狀態有名字（#496 dev_log 純粹 1）。
   - `UiAppearanceState`、`PickingSettingsState` 換成 `AuthorOverlayState<UiAppearance>`、`AuthorOverlayState<PickingSettings>`；讀它的地方（`UpdateUi`、`LayoutUi` 的「沒讀好不排」、`UpdatePickingRun`）改讀 `status`（`Ready`、`ReloadFailed`、`EngineOnly` 算讀好）。
   - Bevy 沒有對應（作者的設定是 asset＋自己寫 System 同步到 Resource）；Godot 的 `ProjectSettings` 有 `override.cfg` 疊在專案設定上（`core/config/project_settings.cpp:716`、`:771-772`）。這是 GYO「預設值放在資料」規則的機制，膠水＝每個 Module 一行 `AddSystem<&LoadAuthorOverlay<…>>`。
   - 模板收的是 `world_ui` 外觀、`world_picking` 設定與本卡的 `ui_pointer` 三份；`world_performance_overlay` 是作者的文件整份取代 Engine 的（沒有 patch 與狀態），只用 `gyo_embed_text`。
3. **`PickingSettings.cpp` 的兩個平行 variant** 合成一張欄位表（同 `UiAppearance.cpp` 的 `kFields`，#496 dev_log 純粹 9）。
4. 行為不變：`[ui-appearance]`、`world_picking` 設定的測試判定不動，只改讀狀態的寫法（第 7.3 節）；突變 `find` 跟著搬。

### 4.1 一幀的路

```text
PreUpdate（預設）：
  InputSet ─► MapUiInput（只剩鍵盤、文字）─► UiInput
           └► PickingInputSet（MapPointerInput：滑鼠 → PointerInput；取消鍵 → CancelDrag）
              ─► PickingPostInputSet ─► PickingBackendSet（PickUiNodes：上一次畫的版面）
              ─► PickingHoverSet（StepPickingEvents → PickingMessage、PickingState）
                 ─► UpdateUi（新：排在 PickingHoverSet 之後；讀 UiInput＋這一幀的 PickingMessage）─► UiAction
PostUpdate：SyncUiNodesForLayout ─► LayoutUi ─► ComposeUi（讀 PickingState 畫 hovered／pressed）
```

- **排程**：`UpdateUi` 加一條 `after PickingHoverSet`（和 picking 同 stage 時）。picking 的 stage 和 UI 的輸入 stage 不同時不加邊：picking 的 stage 在前，`UpdateUi` 讀到同一幀的事件；在後，讀到上一幀的（Message 留到讀了為止；寫進 `WorldUiModule.hpp` 的說明）。`PickUiNodes` 的三種情況（P3）不變。
- **讀事件**：`UpdateUi` 多一個 `MessageReader<Picking::PickingMessage>`（`world_picking` 登記；多個讀者各自讀，背包頁等遊戲的讀者不受影響）與 `MessageReader<Picking::PointerInput>`（只看 `Press`，第 4.4 節「在別處按下」），`ResMut<Picking::PickingState>`（滑桿的 `Capture`／`ReleaseCapture`）。只處理 `PointerButton::Primary`（現在也只有左鍵）。
- **分給根**：每則事件的 `target` 與 `path` 裡第一個有 `UiNode` 的實體決定它屬於哪個根（`UiNode::root`）；不屬於任何根的（3D、2D 的 target）不看。每個根照事件的先後處理自己的。

### 4.2 資料契約 `gyo.ui` v6

| 欄位 | 在哪 | 值 | 沒寫時 |
|---|---|---|---|
| `background.hovered` | button、horizontal_slider、text_field（有 `background` 的三種） | 顏色名 | 退回 `normal`（研究第 7 節；同 `focused ← normal` 的規則） |
| `activate_on` | button | `"press"`、`"release"` | `ui_pointer` 預設資料的 `activate_on`（Engine 那份 `"release"`，Q7） |
| `hover_moves_focus` | canvas | 布林 | `ui_pointer` 預設資料的 `hover_moves_focus`（Engine 那份 `false`，Q4-補） |

- C++：`UiButtonColors::hovered`（`std::string`，空＝沒寫，同其他三個）、`UiElement::activateOn`（`std::optional<UiActivateOn>`）、`UiCanvas::hoverMovesFocus`（`std::optional<bool>`）。沒寫＝空；writer 寫了才寫回（同 `text_overflow`、`pickable` 的先例）。
- `kUiSchemaVersion` 5 → 6。v1～v5 文件寫了任一個（不論值）→ `UnsupportedVersion`，指到該欄位；`activate_on` 不認得的值 → `ValidationFailed`；`activate_on` 寫在 button 以外 → 鍵清單不收（程式組出的文件設了，驗證拒絕）；`hover_moves_focus` 不是布林 → 型別錯誤。`hovered` 顏色名要在 `colors` 裡（同其他狀態色）。合法的 v1～v5 文件讀出的值、畫出的結果不變（`hovered` 沒寫＝`normal`；觸發時點與焦點的改變是行為，不是資料，見第 4.4 節）。
- 一般畫面的 `gyo.ui` 檔不改（研究第 7 節）：主選單是否寫 `hover_moves_focus: true` 是遊戲的選擇，不在本卡（第 6 節）。

### 4.3 `ui_pointer` 預設資料

- **Engine 那份**：`engine/modules/world_ui/data/ui_pointer.defaults.json`，`gyo_embed_text` 嵌入：

  ```json
  { "schema": "gyo.ui_pointer", "version": 1, "hover_moves_focus": false, "activate_on": "release" }
  ```

- **型別**（`ui`，`engine/ui/UiPointerDefaults.hpp`，同 `UiAppearance` 放 `ui`：`ui` 依賴 `json`／`asset`）：`UiPointerDefaults{hoverMovesFocus, activateOn}` 沒有預設值；`ParseUiPointerDefaults` → patch、`ApplyUiPointerDefaults`、`CompleteUiPointerDefaults`（Engine 那份寫齊）；`UiPointerDefaultsLoader`（資產類型 `ui_pointer`）。欄位只有一張表（`UiAppearance.cpp` 的 `kFields` 寫法）。
- **作者那份**：`UiOptions::pointerDefaults`（資產 id，空＝只用 Engine 那份），由 `LoadAuthorOverlay<UiPointerDefaults, …>` 讀；沒讀好時 `UpdateUi` 整個跳過（同外觀：不收輸入、不退回）。執行中改 `UiPointerDefaults` Resource，下一幀生效。
- **用的地方**：`UpdateUi`（`activate_on`、`hover_moves_focus` 沒寫時）。`ComposeUi` 讀 canvas 有沒有合一（決定畫不畫 `hovered`），也用它。
- 名字卡片判（`gyo.ui_pointer`；研究的暫名是檔名 `ui_pointer.defaults.json`，照用）。

### 4.4 互動規則（`UpdateUi` 一個根一幀；取代 `InteractUiNodes` 的指標段）

順序照現在的 `InteractUiNodes`：編輯中的取消／輸入／確定 → 畫布的 `cancel_action` → **指標（這一幀的 picking 事件，照事件的先後）** → `focus_order` 前後 → 滑桿的鍵盤調整 → Enter。指標段：

| 事件（`Primary`） | 找誰（沿 `target`＋`path` 的第一個互動元素，而且這一幀排進版面） | 做什麼 |
|---|---|---|
| `PointerPressed` | 有：X | 焦點給 X、`focusVisible = false`（Bevy `click_to_focus`）；canvas 合一（`hover_moves_focus`）時不藏，`focusVisible = true`（修訂 2）；正在編輯別的欄位 → 結束編輯。X 是 button 且 `activate_on == press` → `UiAction`。X 是 text_field → 開始編輯（還沒在編）、游標放在按下的字之間（照現在）。X 是 slider → 值照指標的 x（上一次畫的框）跳過去；**這一幀的 picking 跑完後 X 仍被按著**（`IsPressed`；同一幀內按下又放開時已經不是）才 `PickingState::Capture(指標, X)` |
| `PointerPressed` | 沒有（按在面板、文字上） | 焦點不動（E3）；正在編輯 → 結束編輯 |
| 這一幀有 `PointerInput{Press, Primary}`，但沒有落在這個根的任何元素上 | — | 正在編輯 → 結束編輯（「在別處按下結束編輯」照現在；按在畫布空白處沒有元素可命中，要讀原始的按下） |
| `PointerClicked` | button X、`activate_on == release` | `UiAction`（picking 只在按下與放開在同一個實體、而且沒成為拖時發 click，Q5；`button.rs:62-78` 的「要有 `Pressed`」由這條保證，不另記） |
| `PointerMoved` | slider X 被按著（`IsPressed`，它或子孫） | 值照指標的 x 改（抓住中，hover 只有 X，所以移出框也收得到） |
| `PointerMoved` | 有：X，canvas 合一（`hover_moves_focus`），沒有在編輯 | 焦點給 X、`focusVisible = true`（研究 Q4-補 第 1 點：只在移動時；第 3 點：合一的 canvas 只亮一個） |

- **找互動元素**：沿 `path` 往上（Bevy 的傳播到按鈕再 `propagate(false)`），所以按在按鈕的子元素上也算按到按鈕；子元素擋不擋由 `pickable` 決定（P3）。限界（同 Bevy）：click 以實體配對（`StepPicking.cpp:379-381`），在子元素上按下、移到按鈕本身的地方放開，不觸發（DOM 給共同的祖先）；現在的遊戲檔沒有帶子元素的互動元素。
- **被按著不另記**：按下的狀態（pressed 外觀、滑桿跟著）讀 `PickingState::IsPressed`，放開、取消、離開視窗都由 picking 清（`StepPicking.cpp:136-140`）。不在 `UiRootState` 記「被按著的元素」：那樣要自己處理每一條清除的路（在沒有 hover 的地方放開不發 `PointerReleased`、`Leave` 兩個都不發、在別的根放開、事件被提早 return 的段落丟掉），漏一條就卡住（AGENTS §2.2；E4）。
- **同一個根裡的遮擋**：現在的命中只看互動元素，會穿過面板與文字（`UiInteract.cpp:312` 傳 `true`）；P4 之後照 picking，非互動元素預設也擋（P3 的 `pickable` 預設 `true`），疊在按鈕上的面板要寫 `pickable: false` 才穿過。這是性質的改變，見第 8 節改判定的檢證 (6)。object_fps_pvp 的畫面檔沒有疊在互動元素上的元素（敵對式檢查的掃描；實作時再用測試確認）。
- **這一幀排進版面**：事件的元素若這一幀不在版面裡（binding 在兩幀之間把它藏了、或略過），不處理（不觸發、不給焦點）。命中是上一次畫的（第 4.7 節），這一條防的是「看到了但已經不在」的那一幀。
- **滑鼠離開清單捲動時的焦點**（Q4-補 第 1、2 點）：版面變了而游標下換了元素時沒有 `PointerMoved`，不搬焦點；滑鼠離開 canvas 時焦點留在最後一個。
- **鍵盤**：Tab／Shift+Tab、↑↓、←→、Enter 照舊；做了任一個 → `focusVisible = true`（Bevy `tab_navigation.rs:392-401`）。canvas 啟用（生成、換畫布）時 `focusVisible = true`（同 Godot 程式的 `grab_focus()`；鍵盤叫出的選單要看得到焦點在哪，卡片判）。
- **滑桿寬 ≤ 0**：抓住的滑桿這一次排成寬 ≤ 0 時不改值（現在是整個根失敗，#491 帶到後續的一件；這次改寫同一段，順手改：這不是文件的失敗）。
- **滑桿寬 ≤ 0**：抓住的滑桿這一次排成寬 ≤ 0 時不改值（現在是整個根失敗，#491 帶到後續的一件；這次改寫同一段，順手改：這不是文件的失敗）。
- **沒讀好時也讀掉事件**：`ui_pointer` 預設資料或外觀沒讀好而跳過時，這一幀的 `PickingMessage` 仍讀掉再丟（`MessageReader` 用 cursor，不讀會留到讀為止，`Params.hpp:504-518`；修好後一次送出過時的 `UiAction`）。
- **換 canvas、元素重生**：`SyncUiNodes` 重生元素時（`WorldUiModule.cpp:713-717`、`:806-810`）`focusVisible` 照第 4.4 節「canvas 啟用」設成 true；`activated` 清掉。滑桿被抓住時換 canvas（例：還沒拖過門檻就按 Esc 回上一頁），抓住留在已刪除的實體上直到放開：這段期間新 canvas 的元素不被 hover、事件的 target 找不到 `UiNode` 而不處理；不會觸發錯的動作。不另外放掉（`PickingState` 不公開「誰抓住」，限界寫進 ui 頁）。
- **沒有 picking 時**：`PickingSwitch` 關掉或 picking 設定還沒讀好時，沒有事件，UI 只剩鍵盤（`WorldPickingModule.hpp:14-26`）；寫進 UI-14。
### 4.5 外觀（`ComposeUiNodes`）

- `ui` 不讀 picking：`world_ui` 的 `ComposeUi` 讀 `PickingState`，把每個元素的 `hovered`（`IsHovered`：它或子孫被 hover，CSS `:hover`）放進 `UiLaidOutElement`。
- 優先序（uGUI 的 Pressed＞Selected＞Highlighted＞Normal〔公開原文，研究 Q4-補 所引〕）：
  1. `pressed`：它（或子孫）被按著而且 `hovered`（Godot `pressing_inside`）；文字框正在編輯（照現在，`UiCompose.cpp:217`）；或這一幀被 Enter 觸發（`activated`，照現在的一幀閃一下）。world_ui 把「被按著」也放進 `UiLaidOutElement`（逐元素查 `IsPressed`，對到它的互動祖先）。
  2. `focused`：焦點是它而且 `focusVisible`。
  3. `hovered`：`hovered`，而且 canvas **沒有**合一（合一的只亮焦點，研究 Q4-補 第 3 點）。
  4. `normal`。
- 退回：`hovered ← normal`、`focused ← normal`、`pressed ← focused`（照現在）。
- 文字框編輯中的游標、選取照舊（不看 `focusVisible`：在編輯就是在編輯）。

### 4.6 拖時 Esc

- `world_picking` 已把取消鍵（資料 `cancel_drag_key`，Engine 那份 `Escape`）寫成 `CancelDrag`，正在拖時 `StepPicking` 發 `DragEnded{cancelled = true}`（P2）。
- `UpdateUi`：這一幀的 `PickingMessage` 有任何 `DragEnded{cancelled = true}` 時，這一幀的 `UiInput::cancelPressed` 不當畫布的 `cancel_action`、也不取消編輯。
- 限界（寫進 ui 頁）：picking 的 stage 排在 UI 輸入的 stage 之後時，`DragEnded` 晚一幀才讀到，那一次 Esc 會同時關掉畫布並取消拖（預設兩者都在 `PreUpdate`，不會）。同一幀因失焦或游標離開視窗而取消的拖，也會讓同一幀的 Esc 不關畫布（`Cancel`／`Leave` 也發 `DragEnded{cancelled}`；兩件事同一幀發生的機會小，後果是 Esc 要再按一次）。`cancel_drag_key` 改成別的鍵時，Esc 仍照舊（不在拖的那一幀）。
- 比過：讓 `world_picking` 公開「這一幀被拖取消吃掉的鍵」——改 `world_picking` 的公開介面、而且 picking 要知道鍵盤以外的 UI；Godot 有「輸入已處理」的機制，GYO 的輸入是 Message，沒有吃掉的概念。不採（卡片判）。

### 4.7 互動用哪一幀

- **上一次畫出來的**（同 Bevy `ui_picking` 與 P3 的 backend）：互動的命中就是 picking 的命中，只有一套。玩家點的是看到的東西。
- 後果：作者在 `Update` 改了 binding（藏起、移走一個按鈕），**下一幀**的點擊仍照畫面上的位置；第 4.4 節「這一幀排進版面」擋掉已經不在的元素。滑桿的值與文字框的游標也用上一次畫的框（和命中同一份）。
- 改判定：`ui.zh-Hant.md` 第 4.5 節「命中用這一幀的版面」與第 8 節的過渡說明改寫；受影響的測試在第 7.2 節（只改輸入的幀數或改判定，逐案寫）。

### 4.8 拿掉與改名

- `UiInput` 拿掉五個指標欄位；`MapUiInput` 拿掉 `ButtonInput<MouseButton>`、`CursorPosition` 兩個參數與寫指標的五行。
- `UiRootState`：拿掉 `pointer`（移動由 `PointerMoved` 給）、`captured`（被按著讀 `IsPressed`，路由由 picking 的 `Capture`）；`pressed` 改名 `activated`（只剩鍵盤 Enter 的一幀閃）；加 `focusVisible`。
- `InteractUiNodes` 的指標段拿掉；改成兩個函式：`InteractUiNodes`（鍵盤段，照舊）＋`PointUiNodes`（指標段，收已分好的事件，名字卡片判）。`ui` 不依賴 picking：事件在 `world_ui` 翻成 `ui` 的小型別 `UiPointerEvent{kind: Pressed|Clicked|Moved, element, viewportPixels, held}`（`held`＝這一幀 picking 跑完後仍被按著；只有這一層，研究修訂 9 說的「沒有翻譯層」指的是沒有 `UiPointerInput` 那種「把指標當成 UI 的輸入」；這裡翻的是「事件」，因為 UI-1 不准 `ui` 看到 picking 的型別）。抓住（`Capture`）在 `world_ui` 做。
- `HitTestUiLayout` 拿掉（沒有 Engine 的呼叫者）；`client_main.cpp` 的診斷 `HitAt` 改讀 `PickingState::Hovered(滑鼠)`（診斷要報的是 Engine 實際命中的那個）；`RuntimeTests.cpp:681` 那一案（測函式本身）拿掉——半開區間與裁切由 P3 的 `[ui-pick-clip]` 守；`RuntimeTests.cpp:326`、`WrapBindingTests.cpp:393` 改經 picking 驗（第 7.2 節）。`IsInteractive` 留著。

### 4.9 依賴

不加 Module 依賴（`world_ui` 已依賴 `picking`、`world_picking`，P3）。`world_asset` 的新標頭不加依賴。`ui` 仍不依賴 `picking`（UI-1）。

### 4.10 偏離 Bevy 與接合點

| # | 偏離 | 理由 | 膠水 |
|---|---|---|---|
| E1 | 互動讀 Message，不掛 observer | PK-8：observer 在 picking 那個 stage 的同步點才收到；`UpdateUi` 要在同一個 stage 照「編輯 → 取消 → 指標 → 焦點鍵」的固定順序處理、同一幀送出 `UiAction`。一個 System 依序讀，比分散的 observer 好守順序 | 沿 `path` 找互動元素（一個迴圈） |
| E2 | 滑桿按下就抓住（Bevy 在拖開始） | GYO 有 10 像素門檻（Q5），拖開始前的移動 Bevy 沒有；按下就抓住才能「按著就跟著」（現在的行為） | 0 |
| E3 | 按在非互動處不清焦點（Bevy 清成視窗），也不藏焦點框（Bevy 任何按下都藏，`pointer_focus.rs:35-42`） | 每個根各有焦點、沒有「視窗」可給；選單清掉焦點後手把沒有起點（研究 Q4-補 第 2 點同理）。uGUI 清（可關），Godot 只在可聚焦時拿 | 0 |
| E4 | 「被按著」讀 picking 的 `IsPressed`，不在 widget 上掛 `Pressed` 標記 | Bevy 的標記要四個 observer 各自清（`button.rs:104-141`）；GYO 的 picking 已有同樣的狀態（`:active`），自己再記一份就要自己處理每一條清除的路（第 4.4 節）；改成元件還要 Commands，同 stage 的繪製讀不到（Kernel 沒有 stage 內同步點） | 0 |
| E5 | 拖時 Esc 讀 `DragEnded{cancelled}` | Bevy 沒有取消鍵；Godot 用「輸入已處理」 | 第 4.6 節 |

## 5. Design Invariants（草稿；定稿在合併前核准時，寫進 `ui.zh-Hant.md`）

- **UI-14 指標互動只走 picking**：`world_ui` 的按鈕、滑桿、文字框、焦點只從 picking 的事件得知指標（沿 `target` 與 `path` 的第一個這一幀排進版面的互動元素）；`UiInput` 沒有指標；沒有 picking（`PickingSwitch` 關、設定沒讀好）時 UI 只有鍵盤。同一個根裡非互動元素也擋（`pickable` 決定）。被按著讀 picking 的 `IsPressed`。按鈕在 `activate_on`（沒寫時資料的預設）觸發：`release` 要按下與放開在同一個元素；`press` 在按下。按下給焦點並藏焦點框；焦點鍵顯示焦點框。指標移動不給焦點，除非 canvas 合一（`hover_moves_focus`），那時只在 `PointerMoved` 搬、編輯中不搬。
- **UI-15 v6**：`background.hovered`、`activate_on`（button）、`hover_moves_focus`（canvas）；v1～v5 寫了是 `UnsupportedVersion`；沒寫時 `hovered ← normal`，另兩個讀 `ui_pointer` 預設資料（Engine 那份寫齊、作者逐欄覆蓋、讀不了不退回）。
- **UI-RC3 改寫**：指標的遮擋已照 picking 做（上層的根擋住下層，`pickable: false` 穿過）；剩「只有一個鍵盤焦點」的條件：出現點名需求時照 Bevy `InputFocus` 加。第 3 節表「多個根之間的輸入」列改寫。
- UI-12 補一句：互動也用這份命中（上一次畫的）。

## 6. 不在這一批（理由）

| 項目 | 給誰 | 理由 |
|---|---|---|
| 主選單等遊戲的 `gyo.ui` 寫 `hover_moves_focus: true`、`hovered` 顏色 | 遊戲（object_fps_pvp）有需要時 | 研究第 7 節：檔案不必改；寫不寫是作者的選擇 |
| 背包的拖放、格子的 hover、tooltip | #474 I4-ui 第二段 | 第 10 節 |
| 滾輪、右鍵、觸控 | 有點名需求時 | 研究第 4.4 節；現在 UI 只用左鍵 |
| 停用的按鈕（`disabled`） | 有點名需求時 | `gyo.ui` 沒有這個欄位；Bevy 的 `InteractionDisabled` 對應 |
| 拆 `UiRootState`（#491 H1）、`UiNodeReads` 改 variant 等 | 第 12 節 | 和指標無關 |

## 7. 測試清單

### 7.1 新增（`tests/common/ui/UiPointerTests.cpp`，`gyo_ui_tests`，標籤 `cpu`；小 World 帶 `world_ui`＋`world_picking`，`PickingOptions::defaultInputMapping` 關、測試寫 `PointerInput`；另有幾案走預設對應，在 `WorldUiTests.cpp`）

| 標籤 | 判定 |
|---|---|
| `[ui-press-release-click]` | 按下不觸發；同一個按鈕上放開 → 一則 `UiAction`（`node` 是按鈕）；按下、移出、放開 → 沒有；按下、拖超過門檻、回到按鈕上放開 → 沒有（拖後沒有 click，Q5）；在沒有 hover 任何東西的地方放開、游標離開視窗（`Leave`）→ 之後游標回到按鈕上不畫 `pressed`（不卡住） |
| `[ui-activate-on-press]` | v6 按鈕寫 `"press"`：按下就觸發，放開不再觸發；同一份文件沒寫的按鈕照預設在放開時 |
| `[ui-pointer-defaults]` | Engine 那份寫齊（每個欄位都有）；作者那份寫 `activate_on: "press"` → 沒寫的按鈕都在按下觸發；作者那份壞了（不認得的欄位、值不對）→ 狀態 `Failed`、帶檔與欄位、不收輸入、不退回 Engine 的值，**壞的期間點擊的，修好後不送出**；執行中改 `UiPointerDefaults` 下一幀生效 |
| `[ui-hover-look]` | 指標停在按鈕上：畫 `hovered` 色、焦點不動；沒寫 `hovered` → `normal` 色；按著且在上面畫 `pressed`，按著移出畫 `normal`（或 `hovered` 給它現在指著的） |
| `[ui-hover-not-focus]` | 指標移過另一個按鈕：焦點不動（取代 `RuntimeTests.cpp:310` 的判定，第 8 節） |
| `[ui-press-focus]` | 在互動元素上按下 → 焦點給它、`focusVisible` 假、不畫 `focused`；按在面板上 → 焦點不動；按 Tab → `focusVisible` 真、畫 `focused`；換 canvas → 真；正在編輯的文字框畫 `pressed` 色（照現在） |
| `[ui-hover-moves-focus]` | 合一的 canvas：移到按鈕 → 焦點給它、畫 `focused`、不畫 `hovered`；指標不動、binding 把另一個按鈕移到游標下 → 焦點不動；離開 canvas → 焦點留著；之後 ↓ 從那裡走；編輯中移動 → 不搬 |
| `[ui-press-child]` | 按鈕底下有子元素（沒寫 `pickable`）：在子元素上按下放開 → 按鈕觸發（沿 `path`）；在子元素上按下、移到按鈕本身放開 → 不觸發（限界，同 Bevy） |
| `[ui-slider-capture]` | 按下 → 值跳到指標的 x；按著移出滑桿框外 → 值繼續跟（到上下限）；放開 → 停；按著時別的按鈕不 hover（抓住）；**同一幀內按下又放開** → 值跳過去、沒有留下抓住（下一次按在別的按鈕上，按鈕收到、滑桿不動） |
| `[ui-esc-drag]` | 按住滑桿拖過門檻、按 Esc → 拖取消、滑桿停住、**沒有** `cancel_action` 的 `UiAction`；沒在拖時按 Esc → 有 |
| `[ui-press-elsewhere-ends-edit]` | 編輯中按在畫布空白處（沒有元素）→ 編輯結束 |
| `[ui-pointer-last-frame]` | 兩幀之間 binding 把按鈕藏起：這一幀在原位置按下放開 → 不觸發（這一幀不在版面）；移走（位置 binding）：這一幀在舊位置按下 → 命中舊位置（上一次畫的），下一幀才在新位置 |
| `[ui-slider-zero-width]` | 抓住中的滑桿排成寬 0：不改值、根沒有 `failure` |
| `[ui-pointer-occlusion]`（`WorldUiTests.cpp`，預設對應） | 兩個根疊著：點在上面那個根的面板（非互動）→ 下面的根的按鈕沒有 `UiAction`；上面的根寫 `pickable: false` → 下面的收到；鍵盤照舊給兩個根（取代 `[ui-world-broadcast]`，第 8 節） |
| `[ui-pointer-panel-blocks]` | 同一個根裡，面板疊在按鈕上：點擊不到按鈕；面板寫 `pickable: false` → 按鈕觸發（第 8 節 (6)） |
| `[ui-v6-*]`（`UiContractTests.cpp`） | `golden_v6.json` 讀出寫回、再讀出相同（三個欄位寫了才寫回）；v5 文件寫任一個 → `UnsupportedVersion` 指到該欄位；`activate_on: "hold"` → `ValidationFailed`；`activate_on` 寫在 panel → 被拒；`hovered` 寫了不在 `colors` 的名字 → 被拒 |
| 第 0 步 `[author-overlay-*]`（`tests/common/world_asset/`） | 模板的五個狀態：沒給作者檔 `EngineOnly`；讀到前 `Waiting`；讀好 `Ready`（只換寫了的欄位）；讀失敗 `Failed`（不退回）；重載失敗 `ReloadFailed`（留舊值）、之後成功回 `Ready` |

### 7.2 既有測試（ui）：照研究第 6.4.3 節，行號照 `ed665e4ca` 重列

| 測試 | 影響 | 種類 |
|---|---|---|
| `RuntimeTests.cpp:310`「static pointer does not steal keyboard focus」 | 現在驗「移動把焦點移到另一個按鈕」；Q4＝A 後不移 | **改判定**（第 8 節）；由 `[ui-hover-not-focus]` 取代 |
| `RuntimeTests.cpp:326`「reverse hit test honors the nested clip rectangle」 | 按下在裁切外／內（`:338-342` 只送按下就期待 `"one"`）；輸入改寫 `PointerInput`、加放開 | 改輸入的寫法與加放開；判定不變 |
| `RuntimeTests.cpp:345`「shared evaluated layout exposes draw order, clipping, and list instances」 | `:350`、`:355` 用 `HitTestUiLayout` 驗裁切外不中、裁切內中 `button_one` | 這兩個判定改經 picking（兩幀：先畫、再按，讀 `PickingState::Hovered`）；判定不變（裁切外沒有、裁切內是 `button_one`）；其他判定不動 |
| `RuntimeTests.cpp:374`「wraps focus and quantizes typed slider actions」 | 滑桿後半：按下跳到 1.5、放開放掉；`ui.Captured()` 改讀 picking 的抓住（`PickingState::Hovered` 只剩滑桿） | 改輸入的寫法；判定不變 |
| `RuntimeTests.cpp:654`「from an element the focus order does not list…」 | 按下給焦點、放開；輸入改寫 | 改輸入的寫法；判定不變 |
| `RuntimeTests.cpp:681`「HitTestUiLayout uses half-open bounds and clip rectangles」 | 函式拿掉 | **拿掉**（半開與裁切由 `[ui-pick-clip]`、`ContainsUiPoint` 的測試守；第 8 節「之後由誰守」） |
| `TextFieldTests.cpp:287`「discards its edit when the binding changes or the pointer leaves」 | 移過別的元素不結束編輯照舊；最後「在按鈕上按下結束編輯並觸發 go」——go 要等放開 | 加一個放開；判定不變 |
| `TextFieldTests.cpp:355`「a field whose binding is gone is left out: no edit, no hit, no focus」 | 輸入改寫；binding 在按下的前一個 `Update` 就沒了，上一次畫的版面裡也沒有它，命中不到 | 改輸入的寫法；判定不變（binding 不是在按下的同一幀變的） |
| `TextPlacementTests.cpp:70` 的輔助（「a press puts the caret between the glyphs」等） | 文字框仍在按下時放游標 | 改輸入的寫法；判定不變 |
| `AppearanceTests.cpp:337`「no root is drawn until the author's file is read」、`:431`「input in composition's stage…」 | 按下文字框的那一步改寫 `PointerInput`；`:431` 的 UI 輸入在 `PostUpdate`，picking 在預設的 `PreUpdate`，讀到同一幀的事件 | 改輸入的寫法；判定不變 |
| `WrapBindingTests.cpp:320`「an element hidden takes no hit…」 | `[ui-visible-no-hit]` 前半不變；後半在 binding 變成顯示的**同一幀**按下並期待命中（`:326-330`）——上一次畫的版面裡它還藏著 | **改判定**（第 8 節 (5)）：同一幀不中、下一幀起中 |
| `WrapBindingTests.cpp:346`「an element hidden keeps its focus…」 | 按下給焦點那一步改寫；之後是 Enter | 改輸入的寫法；判定不變 |
| `WrapBindingTests.cpp:393`「Hits follow the element where it is placed」 | `HitTestUiLayout` 對這一次排的版面 | **改判定**（第 8 節 (5)）：改經 picking，位置 binding 改了之後要畫過一次才照新位置命中 |
| `WorldUiTests.cpp:329`「a click in logical pixels hits the button…」 | `Click()` 只送按下；加 `Release()` | 改輔助的呼叫；判定不變 |
| `WorldUiTests.cpp:344`、`:369`、`:398`（點文字框開始編輯） | 按下開始編輯照舊；`Click()` 照用 | 不改（先確認） |
| `WorldUiTests.cpp:597`「the frame's input goes to every root…do not occlude」 | **判定反過來**：點擊只到上面的根；同一案的 `[ui-world-accepts-input]`（Tab）照舊，但它讀的「下面的根的焦點是 two」來自那次點擊，改成「Tab 前後下面的根焦點不變」 | **改判定**（第 8 節）；由 `[ui-pointer-occlusion]` 取代 |
| `WorldUiTests.cpp:639`「the lobby … keys, clicks and the input method drive it」 | join 那一步已經有 `Release`（`:687-690`） | 不改（先確認） |
| `UiPickingTests.cpp`（P3） | 不改（backend 不變） | — |
| 第 0 步：`AppearanceTests.cpp` 讀 `UiAppearanceState{ready, failure}` 的兩處、`WorldPickingTests.cpp` 一處 | 改讀 `status` | 改讀法；判定不變 |

### 7.3 Client 測試（`tests/object_fps_pvp/client/ClientTests.cpp`），逐個

| 測試 | 指標怎麼用 | 影響 |
|---|---|---|
| `:4449`「the pause comes when the window loses its focus…until 続ける」 | `ClickAt`（移、按、放三幀）點「続ける」與畫面角 | 不改：放開那幀觸發，之後的 `FramesUntil` 照等 |
| `:4607`「the pause's switch shows or hides the engine's performance overlay」 | `ClickAt` 兩次 | 不改（同上） |
| `:6533`「resume: the pause's leave clicked with the mouse」 | `ClickAt` 三次（`[ui-click-not-game]`） | 不改（同上）；「點在確認框底下、按鈕外」在 P4 後是上層擋住（同結果） |
| `:5550`「network-room: A plays alone on the big map, then B joins…」 | `Mouse(…, true)` 按下後**等 ready 呼叫**，之後才放開（`:5613`、`:5627`） | **要改輸入**：放開才觸發，等呼叫的地方要移到放開之後（按下、放開連著送，再等）。`[pvp-room-ready-quick]` 量的是 gateway 呼叫本身的 `waited + took`，判定不變。`network` 標籤，只在本機跑 |
| `:4496`「the game takes the pointer as the loading screen goes, without a click」 | 讀取畫面時按住左鍵 | 不改：「框擋住遊戲的左鍵」是 `games/object_fps_pvp/src/client/ClientWorld.cpp` 的 `boxShown`（`:680-688`），不是 `world_ui` |
| `:4778`「settings: the resolution is physical pixels」 | 游標移到 (1, 1)（避免舊的「指標搶焦點」）、用 Tab／Enter | 不改：P4 後指標不搶焦點，更不會 |
| `:561`、`:668`、`:863`、`:1375`、`:2014`、`:2501`、`:5309`、`:5841`（`:5829` 那案）、`:6847`（`:6827`）、`:6928`（`:6912`）的左鍵 | 射擊（遊戲的指標鎖定，研究第 449 行） | 不改：HUD 是 `acceptsInput = false`，沒有命中 |

`object_fps_pvp` 的 `gyo.ui` 檔都是 v1～v5，不改（第 6 節）。

## 8. 突變、改判定的檢證、停止條件

**突變**（`docs/architecture/target/v2/scripts/ui_mutations.json`、`world_asset`／`world_picking` 的目錄；D184 範圍 A）：新增約 34 條（下面列的），每條只在預期失敗時算 killed；實作時有等價的就拿掉並記理由：
- 互動：`ui-activate-on-press-default`（程式寫死按下）、`ui-activate-on-ignored`（按鈕的 `press` 不看）、`ui-press-no-focus`、`ui-press-focus-visible-kept`、`ui-key-focus-not-visible`、`ui-canvas-focus-not-visible`、`ui-hover-moves-focus-ignored`、`ui-hover-moves-focus-on-over`（用 `PointerWentOver` 不用 `PointerMoved`）、`ui-hover-moves-focus-while-editing`、`ui-path-not-walked`（只看 `target`）、`ui-hidden-target-acts`（不查這一幀的版面）、`ui-slider-not-captured`、`ui-slider-captured-after-release`（不查 `IsPressed` 就抓住）、`ui-slider-follows-unpressed`（移動不查被按著）、`ui-esc-drag-cancels-canvas`、`ui-press-elsewhere-keeps-edit`、`ui-slider-zero-width-fails`、`ui-event-other-root`（不分根）、`ui-skip-keeps-events`（跳過時不讀掉）、`ui-update-before-picking`（拿掉 `after PickingHoverSet`；同 stage 時 Kernel 照登記順序可能排在前面——實作時確認非等價）。
- 外觀：`ui-hovered-not-drawn`、`ui-hovered-in-merged-canvas`、`ui-hovered-fallback-focused`（退回錯）、`ui-pressed-outside`（按著移出也畫 `pressed`）、`ui-focused-drawn-hidden`（不看 `focusVisible`）、`ui-editing-not-pressed`。
- v6：`ui-v6-hovered-v5-accepted`、`ui-v6-activate-on-v5-accepted`、`ui-v6-hover-moves-focus-v5-accepted`、`ui-v6-not-written`；`ui-pointer-defaults-engine-missing-passes`。
- 第 0 步：`author-overlay-replaces-whole`、`author-overlay-falls-back`、`author-overlay-reload-not-applied`、`author-overlay-reload-failure-untold`；既有 `ui-appearance-*`、`world_picking` 設定那幾條的 `find` 搬到模板或欄位表上（照原意改寫）。
- `find` 在改動範圍的既有條目照原意改寫：`ui-pointer-not-scaled`（`ToViewportPixels`，不動就不改）、`ui-press-caret-end`、文字框游標那條、滑桿抓住與量化那幾條、`ui-world-*` 的輸入那幾條。拿掉的：`HitTestUiLayout` 上的條目（函式拿掉；半開由 `ContainsUiPoint` 的突變守，實作時查有沒有）。
- 合併前完整重跑 `ui_mutations.json`、`world_picking`、`world_asset` 的目錄與改動檔上的其他目錄：在 Linux 主機（`docker --context gyo-linux`，先問主會話排隊，報條數、段數、資源；`container_run.py start` 先限住資源）。

**改判定的檢證**

(1) `RuntimeTests.cpp:310`「static pointer does not steal keyboard focus」：
1. 守的性質：指標停著不搶鍵盤焦點（仍守）；指標移動把焦點給它指著的互動元素。
2. 緩的面：「移動給焦點」不再成立（一般 canvas）。
3. 緊的面：移動畫 `hovered`、焦點不動；合一的 canvas 才移動給焦點，而且只在 `PointerMoved`、編輯中不搬。
4. 之後由誰守：`[ui-hover-not-focus]`、`[ui-hover-look]`、`[ui-hover-moves-focus]`；靜止不搶由 `[ui-hover-moves-focus]` 的「指標不動、版面變」守。
5. 根據：使用者 Q4＝A、Q4-補＝A（研究第 9 節）；研究第 6.4.3 節第 442 行。

(2) `WorldUiTests.cpp:597`「the frame's input goes to every root…roots do not occlude each other」（`[ui-world-broadcast]`）：
1. 守的性質：這一幀的輸入給每個 `acceptsInput` 的根（指標與鍵盤），根之間不遮擋；`acceptsInput` 假的根不收。
2. 緩的面：指標不再給每個根——被上層的根（任何元素，含面板）擋住的點擊，下層收不到。
3. 緊的面：點在上層的面板上，下層的按鈕不觸發；`pickable: false` 的上層讓點擊穿過；鍵盤照舊給每個 `acceptsInput` 的根。
4. 之後由誰守：`[ui-pointer-occlusion]`、P3 的 `[ui-pick-roots]`／`[ui-pick-accepts-input]`；鍵盤那半由同一案的 `[ui-world-accepts-input]`（讀法改成「Tab 前後的焦點」）。
5. 根據：UI-RC3 寫的條件「上層的 UI 要擋住下層」由使用者的研究追加範圍點名（研究第 6.4.2 節第 432 行、第 7 節第 462 行）。

(3) `UiContractTests.cpp:199-209`（版本）：
1. 守的性質：reader 拒絕比最新還新的版本、讀得進支援的版本。
2. 緩的面：「6 是不支援的版本」不再成立。
3. 緊的面：「7 是不支援的版本」；接受的那段加「6 讀得進來」；註解「Versions 2 to 5」→「2 to 6」。
4. 之後由誰守：同一案；`UiValidationRuleTests.cpp:95` 用 `kUiSchemaVersion + 1`。
5. 根據：本宣告第 4.2 節；v4 → v5（P3）同一個測試的先例。

(4) 拿掉 `RuntimeTests.cpp:681`（`HitTestUiLayout` 本身）：
1. 守的性質：命中用半開區間與裁切框。
2. 緩的面：這個函式不再存在，不再有它的判定。
3. 緊的面：無（性質沒變，只是換地方守）。
4. 之後由誰守：P3 的 `[ui-pick-clip]`（含右緣、下緣）、`ContainsUiPoint` 的既有判定（實作時確認；沒有就把這一案改寫成 `ContainsUiPoint` 的案，不拿掉）。
5. 根據：第 4.8 節（兩套命中收成一套）。

(5) `WrapBindingTests.cpp:320` 後半（`[ui-visible-no-hit]`）、`:393`（命中跟著位置）：「binding 改變的同一幀就照新版面命中」
1. 守的性質：藏起的元素收不到點擊、顯示的收得到；命中跟著元素被放的位置。#491 的 B3 為了這一點選「這一幀的版面」：舊的 `UiRuntime::Update` 先用這一幀的 binding 排版再命中，用上一幀會讓 `visible` 由假變真的那一幀差一幀，違反那張卡的停止條件 6（產品看得到的行為不變；`dev_logs/2026_12_10_gyo2_ui_node_entities.zh-Hant.md` 和宣告不同的地方第 1 點）。`ui.zh-Hant.md:319` 寫了選上一幀時要寫這份檢證。
2. 緩的面：binding 改變的**那一幀**，命中照的是上一次畫的（顯示的那一幀還點不到、移走的那一幀仍點在舊位置）。
3. 緊的面：命中只有一套（picking），而且就是玩家看到的那一幀：`visible` 變真的那一幀，按鈕還沒畫出來，玩家看不到它；那一幀點到它才是不一致。藏起或略過的元素在藏起的那一幀就不處理（第 4.4 節「這一幀排進版面」），所以「藏起來的不收」沒有差一幀。
4. 之後由誰守：`[ui-visible-no-hit]` 改成「同一幀不中、下一幀中」；`[ui-pointer-last-frame]`；P3 的 `[ui-pick-*]`。
5. 根據：研究第 5 節第 5 點（backend 讀上一次畫的，照 Bevy `picking_backend.rs:101`）；#482 宣告第 10 節把「互動用哪一幀」交給 P4；本卡第 4.7 節。B3 的停止條件屬那張卡（不改行為的重構），P4 本來就是改互動行為的卡。

(6) 同一個根裡，非互動元素擋住下面的互動元素（現在沒有測試直接守「穿過」，但它是現在的性質：`UiInteract.cpp:312` 的命中只看互動元素）：
1. 守的性質：點擊到得了畫面上看得到的互動元素。
2. 緩的面：疊在按鈕上的面板、文字（沒寫 `pickable: false`）會擋住按鈕。
3. 緊的面：和根之間一致（P3：誰畫在上面誰先收）；作者用 `pickable: false` 明白地讓它穿過。
4. 之後由誰守：`[ui-pointer-panel-blocks]`、P3 的 `[ui-pick-*]`（`pickable`）。
5. 根據：P3 宣告（`pickable` 預設擋，第 69、239 行）；研究第 6.4 節「一般畫面全部走 picking」。遊戲檔不必改的前提由停止條件 7 守。

**停止條件**（碰到就停下回報主會話）：
1. 實作超過 25 h（第 0 步另開卡時 17 h），或單一問題超過 2 h。
2. 要改 Kernel、`picking`（P1）的公開介面，或 `world_picking` 第 0 步以外的公開介面。
3. 要改 `ui_render`。
4. Client 測試要改第 7.3 節以外的輸入或任何判定。
5. 要改第 7.2 節以外的既有判定。
6. 互動的順序（第 4.4 節）放不進一個 System、要拆到 observer。
7. 第 8 節 (6) 的掃描錯了：遊戲畫面檔裡有疊在互動元素上的非互動元素（要改遊戲檔，第 6 節說不改）。

## 9. 分批、模型／檔位、估時

一個 PR（`v8-arch-gyo2-picking-p4`）。上段（資料契約升版、互動機制、UI-RC3、`world_asset` 公開介面）。

```text
P4
├─ 0  high｜讀設定檔收斂：gyo_embed_text、LoadAuthorOverlay、狀態列舉、PickingSettings 欄位表   5 h
├─ 1  high｜gyo.ui v6：三個欄位、codec、驗證、golden_v6、契約測試、改判定 (3)                  1.5 h
├─ 2  high｜ui_pointer 預設資料：型別、Engine 檔、loader、UiOptions、模板掛上                     0.5 h
├─ 3  high｜互動改收 picking：UiInput／MapUiInput、UiRootState 欄位、排程、事件分根、第 4.4 節、Esc  3.5 h
├─ 4  high｜外觀與拿掉的：ComposeUi 讀 PickingState、第 4.5 節、HitTestUiLayout、client_main HitAt  1 h
├─ 5  high｜測試：support 的 PointerInput 輔助、第 7.1 新增、第 7.2 改寫、第 7.3 Client            2.5 h
├─ 6  medium｜突變（本機）、ui 頁與 picking 頁、WorldUiModule.hpp、modules.csv 描述、dev_log      1 h
└─ 7  high｜設計審查、純淨 Code Review、處置、合併前核准頁                                     1.5 h
```

| 步 | 模型／檔位 | 種類、給的資料 |
|---|---|---|
| 0～6 | 實作 Opus／high（本卡；第 6 步文件與突變照變速箱 medium，由本卡做） | — |
| 7 設計審查 | Opus／high | `general-purpose`，唯讀；只給 git 範圍與本宣告 |
| 7 純淨 Code Review | Fable／high（Engine 機制級：互動機制與 `world_asset` 的模板） | `.claude/agents/pure-code-reviewer.md`；只給 git 範圍 |
| 本宣告的敵對式檢查 | Opus／high | `general-purpose`；只給本宣告與使用者原話「P4 開卡」；結果與處置記在第 15 節 |

- 子 agent 開之前在回報裡寫模型、檔位、類型、給的資料。
- 驗證：本機 macOS x86_64 `core` preset，`ctest -L cpu`；`test` preset 的 `object_fps_pvp.client.*`（含本機的 `network-room` 那一案）；L1 三平台（linux-x64、windows-x64、macos-arm64）。

## 10. 和其他卡的關係

- **I4-ui 第二段（#474 背包拖放，等 #483）**：
  - 分界：P4 只動一般互動（按鈕、滑桿、文字框、焦點、外觀）與「拖時 Esc 不當畫布的取消」。背包的格是 panel＋text 的列實體（不是互動元素），P4 的互動不碰它們：格子的 hover、拖放、tooltip 由 #474 讀 `PickingMessage`／`PickingState` 自己做（它是另一個讀者，互不影響）。
  - P4 對 #474 的好處：P3 留下的「拖到一半按 Esc 同時關背包」在 P4 合併後解掉；#474 的 brief 裡那條注意事項在 P4 合併後可以拿掉。
  - 會碰同一處的：`engine/modules/world_ui/src/WorldUiModule.cpp`（P4 大改 `UpdateUi`、`MapUiInput`）。#474 若要改 `world_ui`，後合的一方處理衝突；#474 的程式主要在遊戲（`games/object_fps_pvp`），預期不碰。
  - 背包頁如果有按鈕（例：整理），P4 之後它們在放開時觸發。
- **P5、P6**：不依賴 P4。P6 開卡時查「全畫面容器擋住 3D」（P3 已記）；P4 之後同一件事也決定「點在 UI 上的左鍵會不會穿到 3D 的物件」。
- **工具線**：若工具的 World 帶 `world_ui`，P4 之後按鈕在放開時觸發；`UiOptions` 多一個 `pointerDefaults`（可不給）。

## 11. 卡片自己判的（隨動工前核准，可推翻）

1. **讀設定檔收斂放在 P4 的第 0 步**（同一個 PR、自己的 commit）。比過：另開卡先做（P4 晚約一天：宣告、核准、合併）；P4 先寫第四份、之後另開卡收四份（和審查的建議相反、改的地方多一份）。第 14 節列給使用者看。
2. 名字：`LoadAuthorOverlay`、`AuthorOverlayState`／`AuthorOverlayStatus`、`gyo_embed_text`、`gyo.ui_pointer`、`UiPointerDefaults`、`UiOptions::pointerDefaults`、`UiActivateOn`、`PointUiNodes`、`UiPointerEvent`、`UiRootState::activated`／`focusVisible`。
3. 互動讀 Message 不掛 observer（E1）；滑桿按下就抓住（E2）；按在非互動處焦點不動（E3）；被按著讀 `IsPressed`、不另記（E4）；Esc 讀 `DragEnded{cancelled}`（E5）。
4. 互動用上一次畫的版面，再擋掉這一幀不在版面裡的元素（第 4.4、4.7 節）。
5. pressed 外觀要「按著而且在上面」（Godot）；合一的 canvas 不畫 `hovered`；canvas 啟用時焦點框顯示。
6. 「在別處按下結束編輯」讀原始的 `PointerInput{Press}`（第 4.4 節）。
7. 滑桿寬 ≤ 0 不再讓根失敗（#491 帶到後續的一件，同一段程式）。
8. `HitTestUiLayout` 拿掉、`client_main` 的 `HitAt` 改讀 picking。
9. `activate_on` 只給 button；`hovered` 給有 `background` 的三種。

## 12. 〈後續小事〉裡等這張卡的列（`rebuild-batch-plan.zh-Hant.md`，gyo2 `ed665e4ca`）

| 列 | 這次做嗎 | 理由 |
|---|---|---|
| **UI 元素實體 PR-2 #491 帶到後續**（觸發：P4 開卡時） | (1) 拆 `UiRootState`：**部分**——指標的欄位（`pointer`、`captured`）拿掉、`pressed` 縮成 `activated`、加 `focusVisible`（被按著讀 picking，不另記）；**整個拆（H1：生成記錄／版面／繪製／焦點四份）不做**。理由：H1 的切線是繪製與版面（`ui_render` 經 Extract 讀、遊戲在 `Screens.cpp:129-161`、`ResumeScreen.cpp:183-197`、`client/ClientWorld.cpp:2136-2150` 自己 insert／remove `UiRootState`），和指標無關；只把焦點拆成另一個元件，遊戲移除 `UiRoot`＋`UiRootState` 時它會留下舊焦點（`InitialValue` 只在第一次出現時填），要另加生命週期同步。(2) `UiNodeReads` 改 variant：不做（不碰讀值）。(3) `UiFrame::skipped`：不做。滑桿寬 ≤ 0 整個根失敗：**做**（第 4.4 節，同一段程式）。驗證兩次、測試命名、`UiLayout.hpp` 的 include、M7、L1：不做（不碰）。H3（`InteractUiNodes` 改寫成 reducer）：**部分**——指標段拆成 `PointUiNodes`、收事件；鍵盤段照舊。同一個 stage 時編輯晚一幀：不做（Kernel 同步點那一列）。命中用哪一幀：**做**，上一次畫的（第 4.7 節）。剩下的建議觸發改成「下一次動 `engine/modules/ui_render/src/UiRenderModule.cpp` 的 `ExtractUi`，或動遊戲 insert／remove `UiRootState` 那幾處的卡」 |
| **「讀設定檔」整段複製到第三份**（觸發：P4 開卡之前） | **做**，第 0 步（第 4.0 節；第 11 節第 1 項、第 14 節） | P4 會是第四份；三份的寫法收成模板後，第四份只剩欄位表 |
| **picking P3 #507 留下的四件** | ★2「子孫再打開」：**不觸發**——P4 的互動只看 `path` 上的互動元素，沒有「父寫 `pickable: false`、子要收」的點名畫面（按鈕的子元素要穿過時是寫子元素 `pickable: false`，方向相反）。(1) ★1 拆橋接 Module：不觸發（沒有「只要 HUD 不要指標」的 World）；**但 P4 之後 `world_ui` 的互動本身需要 picking**，★1 的拆法要改成「沒有 picking 時 UI 只有鍵盤」，估時要重算——寫進那一列。(2)(3) P5 開卡時：不動。(4) 測試 World 的 Module 清單：不觸發（P4 不加依賴） |
| **picking P2 #496 留下的兩件** 的 (2) 效率項（觸發：P3／P4 的指標數、節點數明顯變大時） | **不觸發** | P4 不加指標（仍是滑鼠一個）、不加節點；`UpdateUi` 每幀多讀一次這一幀的事件（通常 < 10 則）。dev_log 記一般畫面一幀的事件數 |
| **gyo.ui 純淨 Code Review 的七條結構建議** | **不做** | 觸發（做縱向容器、UI 節點 B 改寫繪製與文字框）不成立；P4 照既有的寫法加三個版本門檻。「版本門檻集中成表」是改所有門檻的另一次整理 |
| （補）**Kernel 在 stage 內沒有同步點** | 不觸發 | P4 不用 Commands 改元件給同 stage 讀（`focusVisible` 在 `UiRootState`；被按著讀 picking，E4）；`Capture` 是 Resource 的直接寫入 |
| （補）**已合併、預設值寫在程式裡的 Module 搬進資料檔** | 不觸發 | P4 的新值（`activate_on`、`hover_moves_focus`）一開始就在資料 |
| （補）**焦點卡（#473）的三件整理候選** (2)(3) | 不觸發 | 觸發是 I4-ui；P4 不碰焦點卡與 lines |
| （補）**picking 沒有拿掉指標的方法**（觸控） | 不觸發 | P4 不加觸控 |

## 13. 待開卡清單（〈後續的觸發與開卡〉第 1 項）

| # | 項目 | 觸發條件 | 備註 |
|---|---|---|---|
| 1 | I4-ui 第二段（#474）的 brief 拿掉「拖時 Esc」注意事項 | P4（`v8-arch-gyo2-picking-p4`）的 PR 合併後、#474 開工前 | 主會話改 brief／#474 卡的 HANDOFF；不另開卡 |
| 2 | 〈後續小事〉#491 那一列的觸發改寫 | P4 的動工前核准時（主會話） | 改成第 12 節第 1 列寫的觸發 |
| 3 | 〈後續小事〉P3 #507 那一列 ★1 的估時註記 | P4 的 PR 合併時（主會話） | 「P4 後互動需要 picking，拆橋接要重算」 |

不開卡、只記錄：遊戲的主選單要不要寫 `hover_moves_focus: true`、`hovered` 顏色，是遊戲的選擇（第 6 節），有人要改選單手感時再說。

## 14. 要使用者定的

**沒有新的題目**（Q1～Q7、Q4-補已定）。核准動工即可；第 11 節的卡片判可以推翻。其中影響估時最大的是第 1 項：

- **★ 讀設定檔收斂放 P4 第 0 步**（卡片判，+5 h，P4 合計 16.5 h、停止線 25 h）。不要的話兩條路：
  - **另開卡、P4 等它**：P4 11.5 h、停止線 17 h；P4 晚約一天開工。
  - **P4 先寫第四份、之後另開卡收四份**：P4 13 h；和 #496 兩份審查「排在 P4 前」的建議相反。

## 15. 敵對式檢查與處置

Opus／high，`general-purpose`（唯讀），只給本宣告與使用者原話「P4 開卡」；它讀了程式、研究與 UI 頁、Bevy 與 Godot 驗證。16 項，處置如下（全部在修訂 1 改進本頁）：

| # | 等級 | 指出 | 處置 |
|---|---|---|---|
| 1 | blocker | `WrapBindingTests.cpp:320` 後半在顯示的同一幀按下，不是「只改幀數、判定不變」；B3 的理由沒回應；`:393` 同類 | 採納：兩案改成**改判定**，第 8 節加 (5)（回應 B3）；`TextFieldTests.cpp:355` 核對後不同類（binding 在前一個 `Update` 就沒了），判定不變並寫明 |
| 2 | blocker | 同一幀內按下又放開：picking 已先放掉抓住，`UpdateUi` 之後才 `Capture`，抓住殘留 | 採納：picking 跑完後仍 `IsPressed` 才抓住（第 4.4 節）；`[ui-slider-capture]` 加這一案；突變 `ui-slider-captured-after-release` |
| 3 | should | `held` 有多條路會卡住（沒 hover 處放開、`Leave`、別的根放開、提早 return） | 採納，照建議的第二條：`held` 拿掉，被按著讀 `PickingState::IsPressed`（AGENTS §2.2；E4 改寫）；`[ui-press-release-click]` 加不卡住的案 |
| 4 | should | 子元素按下、按鈕本身放開不觸發 | 寫成限界（Bevy 同樣以實體配對 click）；`[ui-press-child]` 加這一案 |
| 5 | should | 編輯中的文字框畫 `pressed` 色被漏掉 | 採納：第 4.5 節優先序加回；`[ui-press-focus]`、突變 `ui-editing-not-pressed`。`:focus-visible` 比照瀏覽器：不採（編輯中已畫 `pressed`，另有游標） |
| 6 | should | 同一個根裡非互動元素會擋住按鈕，沒寫 | 採納：第 4.4 節、UI-14、第 8 節 (6)、`[ui-pointer-panel-blocks]`、停止條件 7 |
| 7 | should | 跳過時事件堆積、修好後送出過時的動作 | 採納：跳過時也讀掉（第 4.4 節）；`[ui-pointer-defaults]`、突變 `ui-skip-keeps-events` |
| 8 | should | `RuntimeTests.cpp:350`、`:355` 屬 `:345`；`:326` 要加放開 | 採納：第 7.2 節改正、`:345` 一列 |
| 9 | should | Esc 在 picking 排在後面的 stage 時的限界；沒有 picking 時只剩鍵盤 | 採納：第 4.6 節、第 4.4 節、UI-14 |
| 10 | should | 元素重生時新欄位怎麼重設；換 canvas 時抓住 | 採納：第 4.4 節寫重設；抓住寫成限界（不觸發錯的動作，`PickingState` 不公開誰抓住） |
| 11 | nit | `AppearanceTests:431` 的註記和第 4.1 節矛盾 | 採納：改正 |
| 12 | nit | `WorldUiTests:639` 已有 `Release` | 採納：改成不改 |
| 13 | nit | 漏三個射擊測試 | 採納：第 7.3 節補上 |
| 14 | nit | 突變條數不符、`ui-click-without-held` 可能等價 | 採納：條數改成約 34、該條隨 `held` 拿掉 |
| 15 | nit | `{ready, failure}` 四種都用到；performance overlay 不是 patch | 採納：第 4.0 節改寫理由、寫明模板收三份 |
| 16 | nit | `MapUiInput` 行號、第 2 節的引用不清、Bevy 任何按下都藏焦點框 | 採納：改正；E3 補上 |

估時不變（`held` 拿掉省下的與第 (5)(6) 案、新增的測試相抵）。

## 修訂紀錄

- 修訂 0（2026-12-12）：新頁。
- 修訂 1（2026-12-12）：敵對式檢查的處置（第 15 節）：拿掉 `held` 改讀 `IsPressed`、滑桿同一幀按放不留抓住、改判定的檢證加 (5)(6)、同一根內遮擋、跳過時讀掉事件、測試對應改正。
- 修訂 1→2（2026-12-13）：主會話判，照 Godot `PopupMenu`。第 4.4 節表的 `PointerPressed`：canvas 合一時按下不藏焦點框。原因：設計審查 S2 指出「按下藏焦點框」（本節）與「合一的 canvas 不畫 hover、只亮焦點」（第 4.5 節）合起來，按下放開後指標下的選項什麼都不亮；Godot `PopupMenu` 按下後游標下的項目照樣亮。測試 `[ui-hover-moves-focus-press]`、突變 `ui-hover-moves-focus-press-hides`。
