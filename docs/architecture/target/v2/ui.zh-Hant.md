# UI（`engine/modules/ui`）與 `world_ui`、`ui_render`

更新：2026-12-28（文件版本 11：圖片的值來源，第 4.1、4.2、4.5 節、UI-21、第 6.1、6.2、8 節；`v8-arch-gyo2-ui-image-source`，第 1 輪「受傷與用藥」宣告的 N）；2026-12-28（沒變的根沿用上一幀的版面與繪製清單，第 4.4、4.6 節、UI-20、第 6.1、8 節；`v8-arch-gyo2-ui-reuse-unchanged`，宣告（冷庫 `docs/architecture/target/v2/ui-reuse-unchanged-declaration.zh-Hant.md`））；2026-12-28（文件版本 10：錨點的值來源，第 4.1、4.5 節、UI-19、第 6.1、6.2 節；`v8-arch-gyo2-ui-anchor-source`，宣告（冷庫 `docs/architecture/target/v2/pvp-hud-declaration.zh-Hant.md`）第 3 節）；2026-12-26（文件版本 9：圓角、邊框、9-slice、滑軌的 `show_value`，第 4.1、4.5、4.7 節、UI-18、第 6.1、6.2、8 節；`v8-arch-gyo2-ui-frame`，宣告（冷庫 `docs/architecture/target/v2/ui-frame-declaration.zh-Hant.md`））；2026-12-25（文件版本 8：顏色屬性的值來源、`color` 型別、清單欄位挑色與挑字，第 4.1、4.5 節、UI-17、第 6.1、6.2 節；`v8-arch-gyo2-ui-runtime-color`，宣告（冷庫 `docs/architecture/target/v2/ui-runtime-color-declaration.zh-Hant.md`））；2026-12-23（`scale_mode` 加 `expand`：文件版本 7，第 4.1、4.3 節、第 4.6 節的 `PickUiNodes`、UI-16、第 6.1、6.2 節；`v8-arch-gyo2-ui-expand`）；2026-12-17（純粹審查後：`UiText` 快取鍵的 fallback 欄改成單調遞增的版本號，第 4.4 節、第 6.2 節；`v8-arch-gyo2-tools-ui`）；2026-12-17（`UiText` 的 fallback 字型 `AddFallbackFont`：第 4.4 節、第 6.1、6.2 節；`v8-arch-gyo2-tools-ui`）；2026-12-12（picking P4：一般 `gyo.ui` 的指標全部走 picking——文件版本 6（第 4.1 節：`background.hovered`、button 的 `activate_on`、canvas 的 `hover_moves_focus`）、新的第 4.9 節指標的預設資料 `ui_pointer`、第 4.5 節互動與繪製改讀 picking 的事件與狀態、`UiInput` 拿掉指標、`HitTestUiLayout` 拿掉、第 4.6 節 `UiRootState` 的互動欄位與 `CollectUiPointer`、讀設定檔收成 `world_asset` 的模板（宣告第 0 步）、第 3 節表「多個根之間的輸入」、UI-12 補一句、UI-14、UI-15、UI-RC3 改寫、第 6.1、6.2 節；`v8-arch-gyo2-picking-p4`，宣告（冷庫 `docs/architecture/target/v2/picking-p4-declaration.zh-Hant.md`））；2026-12-12（picking P3：文件版本 5 的 `pickable`（第 4.1 節）、指標換算的公開函式 `ToViewportPixels`（第 4.3 節）、`world_ui` 是 picking 的 UI backend `PickUiNodes`、依賴 `world_picking`、生成時掛 `Pickable`（第 4.6 節）、UI-1 補一句、UI-12、UI-13、第 6.1、6.2 節；`v8-arch-gyo2-picking-p3`，宣告（冷庫 `docs/architecture/target/v2/picking-p3-declaration.zh-Hant.md`））；2026-12-11（PR-2＝宣告的 B3～B5：第 4.5 節改成元素實體上的互動，`UiRuntime` 退場；第 4.6 節 `UiRootState` 的互動欄位、`UiEditing`、`UiAction::node`、`UpdateUi`；UI-3、UI-7；B4：外觀的預設值放進資料檔——新的第 4.8 節、第 4.5 節的函式多收 `UiAppearance`、第 4.6 節的 `UiAppearance`／`UiAppearanceState`／`UiOptions::appearance`／`LoadUiAppearance`、UI-11、UI-RC4；第 6.1、6.2 節；B5：審查處置——外觀改成「解析成 patch → 套用」、讀值保留「沒寫」、繪製時才套外觀（第 4.5、4.8 節）、沒讀好時也不排版、重載失敗回報、輸入與繪製同 stage 時的順序（第 4.6 節）、第 4.1、4.4 節的預設值指向外觀、第 5 節補 UI-8、UI-9、第 6.1、6.2、8 節；`v8-arch-gyo2-ui-node-entities`）；2026-12-11（PR-1＝宣告的 B1＋B2：第 4.5、4.6 節改成過渡狀態——元素實體、layout System、同一幀查詢、從實體繪製，互動仍走 `UiRuntime`；第 6.1 節加 `ui.nodes`、第 6.2 節加 PR-1 的突變；`v8-arch-gyo2-ui-node-entities`）；2026-12-10（節點模型改成每個元素一個實體：第 3 節表的節點模型、互動的時點、動作三列，第 3.1 節，UI-RC1，UI-RC4 照「預設值放在資料」改（`v8-arch-gyo2-1210-defaults-in-data-all-modules`）；照 [UI 節點模型研究](research/ui-node-model-research.zh-Hant.md)，使用者選 B，HANDOFF `v8-arch-gyo2-1210-482-ui-node-model-b`；實作照事前宣告（冷庫 `docs/architecture/target/v2/ui-node-entities-declaration.zh-Hant.md`），**PR-1 合併後第 4.5、4.6 節是過渡狀態（版面算兩次），其餘第 4～9 節到 PR-2 合併前仍是 `UiRuntime` 的程式**）；2026-12-10（文件版本 4：`line_break`、`visible`、`position` 的值來源、`fit_content` 與上下限，`v8-arch-gyo2-ui-wrap-binding`，[宣告](ui-wrap-binding-declaration.zh-Hant.md)）；2026-12-07（`text_overflow` 審查後：寫了就寫回、slider 數值不截）；2026-12-06（`text_overflow` 與文件版本 3，`v8-arch-gyo2-ui-text-overrun`，宣告（冷庫 `docs/architecture/target/v2/ui-text-overflow-declaration.zh-Hant.md`））；2026-11-24（組字游標改成位元組，`v8-arch-gyo2-sdl-u` 的後續小 PR）；2026-11-24（新頁，SDL 線子批 U `v8-arch-gyo2-sdl-u`）。由來：[SDL 總宣告](sdl-declaration.zh-Hant.md)修訂 21（使用者 2026-11-23 動工前核准「SDL 照建議核准」，HANDOFF `v8-arch-gyo2-sdl-declaration-approved`）第 3.2 節 `GYO::Ui`、`UiRenderer` 兩列、第 3.3 節 `ui`、`world_ui`、`ui_render` 三列、第 6.6 節「`gyo.ui` 的節點模型」一列、第 10.2 節 U 列；前提 P17（ui 留 Engine，使用者 2026-11-13）。新 AGENTS（#296）之後，事前宣告寫完就動手；Design Invariants 沒有推翻使用者決定的條文，不逐條核准（照 R2b 的先例）。

Owner：架構。程式：`engine/modules/ui/`（`GYO::Engine::Ui`，target `GYO::Ui`，函式庫）、`engine/modules/world_ui/`（`GYO::Engine::WorldUi`，登記單位 `WorldUiModule`，來源側）、`engine/modules/ui_render/`（`GYO::Engine::UiRender`，登記單位 `UiRenderModule`，渲染側）。行為測試：`tests/common/ui/`。

**用詞**：「卡片照 L17 判」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可以推翻。

## 一個例子

PvP 的大廳（`games/object_fps_pvp/docs/porting-inventory.zh-Hant.md` PV12，master 的 `assets/object_fps_pvp/ui/pvp_lobby.json`）：遊戲在客戶端 World 生一個實體，掛 `UiRoot`（文件＝`gyo.ui` 素材的 Handle、畫布 `lobby`）與 `UiBindings`（`address`＝`"127.0.0.1:8080"`、`room`、`status`、`hint`）。視窗 1280×720、Retina 的 2 倍：相機的視區是 2560×1440 個實體像素，設計畫布 1280×720 照 `fit` 放大 2 倍。

- 玩家按 Tab：焦點照 `focus_order` 從 `refresh` 移到 `create`，`create` 的底色換成 `focused`。
- 滑鼠點位址欄：開始編輯，游標落在點到的字之間（`text` 的 `HitTest`）；`world_ui` 把 `TextInputRequest` 設成開、候選窗的矩形是位址欄（換回視窗的邏輯像素）；`sdl_window` 下一幀開輸入法。
- 用日文輸入法打「がっこう」：組字中的字畫在游標處、底下畫一條線；確定之後字進到編輯中的文字。按 Enter：送出 `UiAction{"pvp.submit_address", "address", 字串}`（`Message`）；遊戲讀到、改寫 `address` 這個 binding。
- 按「Join Room」：送出 `UiAction{"pvp.join", "join"}`。
- 畫面：`world_ui` 在 `PostUpdate` 排好每個字形（字形進 `UiText` 的圖集）、產出這一幀的繪製清單；渲染 World 的 `ui_render` 經 Extract 讀它與圖集的變更，把圖集頁上傳成貼圖、在那台相機的 2D pass 之後加一個 UI 的 2D pass。

## 1. 位置與依賴

```text
GYO::Json、GYO::Text、GYO::Asset、GYO::Image（只取型別）◄── GYO::Ui（函式庫）
GYO::Ui、GYO::Input、GYO::Window、GYO::Camera、GYO::WorldAsset ◄── GYO::WorldUi（來源側）
GYO::Ui、GYO::Render、GYO::RenderWorld、GYO::CameraRender ◄── GYO::UiRender（渲染側）
```

- `ui`：`library_only=yes`；`depends=json;text;asset;image`。總宣告第 3.3 節寫 `json、text`；卡片照 L17 加 `asset`（`gyo.ui` 的 loader、對字型與圖片的引用）與 `image`（引用圖片時的型別 `ImageData`，只取型別）——第 3.3 節「子批可照規範微調」。**不依賴 `render`、`input`、SDL**（同 Bevy 的 `bevy_ui` 不依賴 `bevy_render`；總宣告第 3.2 節）。
- `world_ui`：來源側的單位，`default=no`；`depends=ui;input;window;camera;world_asset`。總宣告寫 `ui、input`；卡片照 L17 加 `camera`（UI 畫在哪台相機、它的視區與縮放，同 Bevy 的 `bevy_ui` → `bevy_camera`）、`window`（貼上讀 `window` 的剪貼簿鏡像）、`world_asset`（讀文件與字型）。這三個都是 `default=yes` 的單位，帶 `world_ui` 的 World 本來就有它們。
- `ui_render`：渲染側的單位，`default=no`；`depends=ui;render;render_world;camera_render`。總宣告寫 `ui、render、text、render_world`；`text` 經 `ui` 傳遞（ui_render 只讀圖集，型別在 `ui` 的公開標頭裡已經帶到）；卡片照 L17 加 `camera_render`（UI 的 pass 放進相機的槽，`CameraPasses` 由它清與合成；同 `sprite_render`）。
- 來源 World 要有 `world_ui`（它登記 `UiRoot` 等元件與 `UiText`），否則渲染側讀不到——Kernel 的 R-E4。

## 2. 範圍

### 2.1 這一批做的

| # | 內容 |
|---|---|
| U1 | `gyo.ui` v1／v2 的資料型別、codec（讀、驗證、寫）、資料契約測試。讀寫都經 JSON Module |
| U2 | `gyo.ui` 的 asset loader（型別 `"ui"`、格式 `json`），文件裡的字型、圖片以 id 宣告為引用 |
| U3 | layout：RectTransform（anchor、pivot、position、size_delta）、設計畫布 `fit`、裁切、`fixed_step_list` 的項目；文字同步量字（`text` 的 Shape／Layout）後照對齊放進框 |
| U4 | runtime：焦點（`focus_order`、`default_focus`、指標）、button、horizontal_slider、text_field（插入、刪除、移動、全選、組字、送出、取消、binding 被改時丟棄編輯）、`cancel_action`、binding 與型別檢查、文字過濾函式 |
| U5 | 繪製清單：矩形、圖片、字形（圖集頁＋矩形）；游標、選取、組字底線也是矩形 |
| U6 | `world_ui`：`UiRoot`、`UiBindings`、`UiRootState`、`UiAction`（`Message`）、`UiText`（Resource）、`UiInput`（Resource）；預設的輸入對應 System、互動 System、繪製清單 System、寫 `TextInputRequest` |
| U7 | `ui_render`：Extract UI 的繪製清單與圖集變更；圖集頁上傳成 `RenderTextures`；每台相機一個 UI 的 2D pass |
| U8 | 大廳（PV12）的情境測試：真的 `pvp_lobby.json`、真的字型、注入 `input` 的 `Message`，經整條 `world_ui` → Extract → `ui_render` 到 `RenderCommands` |

### 2.2 不在這一批

| 項目 | 去處 |
|---|---|
| 大廳的接線（`LobbyActions`、位址的字元過濾、按鈕對到網路） | PvP 移植卡（本頁第 9 節寫接法） |
| `ui_editor`（Editor 端） | 工具回來時；本批只守資料契約 |
| 文字框的捲動、多行、依字詞移動、復原 | 有點名的 Feature 時（master 也沒有；`max_length` 讓欄位放得下） |
| 文字框的滑鼠拖曳選取 | 同上（master 只有全選） |
| 手把的焦點移動 | 有點名的 Feature 時（`UiInput` 的欄位已經是中性的，作者可以自己寫） |
| `hit_feedback.json` | 不是 `gyo.ui`（PvP 自己的 JSON，盤點第 32 列） |

## 3. 別家怎麼做（Bevy 為主參考，P26 的判法）

Bevy 6a911653f（`~/Code/GitHome/bevy`）；第二家 Godot（`~/Code/GitHome/godot`）；Unity UI Toolkit 只憑一般知識〔知〕。

| 項目 | Bevy | 別家 | GYO（本批） | 衝突點與膠水 |
|---|---|---|---|---|
| **節點模型** | 每個節點是實體，階層是 `ChildOf`；根＝有 `Node`、沒有 `ChildOf`（`bevy_ui/src/layout/mod.rs:160-161`）；layout 用 taffy，直接讀元件（`layout/layout_tree.rs:107-118`；另一棵同步的 `UiSurface` 已拿掉，`2e26874eb`） | Godot：`.tscn` 載入後每個元素一個 `Control` 節點（`scene/resources/packed_scene.cpp:273-281`），位置用四個 anchor＋offset（`scene/gui/control.cpp:141-144`）；Unity：uGUI 是每個元素一個 GameObject＋`RectTransform`，UI Toolkit 是 UXML → 每個元素一個 `VisualElement`（不在 GameObject 裡）〔二手〕 | **每個元素一個實體**（使用者選 B，第 3.1 節）；實作合併前仍是文件樹 | 見第 3.1 節 |
| 進 ECS 的入口 | 根節點＋`UiTargetCamera` | Godot：`CanvasLayer` | 一份文件一個實體（`UiRoot`，可選 `camera`） | 接合點：`UiRoot` ≈ Bevy 的 UI 根節點；`UiRoot::camera` ≈ `UiTargetCamera` |
| 預設相機 | `DefaultUiCamera::get`：有 `IsDefaultUiCamera` 的那台，否則畫到主視窗的相機裡 `(order, entity)` 最大的（`bevy_ui/src/ui_node.rs:3471-3490`） | — | 同 Bevy：`camera` 沒給時，目標 0 的相機裡 `(order, entity)` 最大的 | 沒有 `IsDefaultUiCamera`（沒有點名的需求；要指定就給 `camera`） |
| 互動的時點 | picking 的 UI backend 在 `PreUpdate`（`bevy_ui/src/picking_backend.rs:79`）；`UiSystems::Focus` 這個 label 還在（`bevy_ui/src/lib.rs:91-95`），但填進它的 `focus.rs`／`Interaction` 已刪（`571276a75`），互動全走 picking | Godot：輸入事件即時分派 | `UpdateUi` 在 `PreUpdate`、排在 `input` 的 set 之後 | 同 Bevy：作者在 `Update` 讀得到同一幀的 `UiAction` |
| layout 與文字的時點 | `PostUpdate` 的 `UiSystems::Layout`、`text_system`（點陣化也在 main world，`bevy_ui/src/widget/text.rs:389`） | — | `ComposeUi` 在 `PostUpdate`；排字、點陣化進圖集都在來源 World | 同 Bevy |
| 渲染 | `bevy_ui_render` 在 `ExtractSchedule` 抽節點與字形（`bevy_ui_render/src/lib.rs:246`、`:1628`），每個 view 一個 `TransparentUi` phase，排在主 pass 之後 | — | `ui_render` 在 extract schedule 抽繪製清單與圖集變更；每台相機一個 UI 的 `Pass2D`，排在那台相機的 2D／3D pass 之後 | 同 Bevy 的分法；GYO 沒有 phase，用 `CameraPasses` 的槽（`sprite_render` 同形） |
| 動作 | picking 的 `PointerClick` 等實體事件（observer，沿 `ChildOf` 傳播，`bevy_picking/src/events.rs:121-157`）；`bevy_ui_widgets` 的 `Activate`。`Interaction` 元件已刪（`571276a75`） | Godot：`pressed` signal | `UiAction`（`Message`：根實體、action、元素 id、payload；B 實作後加元素實體） | 作者照 action 名分派（同 master）；元素層的事件傳播等 picking 與 Kernel 傳播（#479、#481） |
| 文字框與輸入法 | `bevy_ui_widgets` 的文字輸入、`Window.ime_enabled`／`ime_position` | Godot：`LineEdit` 有 `ime_text`、開關輸入法並設位置（`scene/gui/line_edit.cpp:129-150`） | `world_ui` 寫 `TextInputRequest`（W 的請求資料）、讀 `TextComposition`／`TextCommitted` | 同 Bevy／Godot：請求資料、後端下一幀套用 |
| 焦點 | `InputFocus` Resource、Tab 導覽（`bevy_input_focus`） | Godot：`focus_next`／`focus_neighbor_*` | 文件的 `focus_order`（資料契約）；每個根各有自己的焦點 | 照 master 的資料契約 |
| 多個根之間的輸入 | picking 擋住下層（`Pickable`／`FocusPolicy`）、鍵盤焦點只有一個 `InputFocus` | — | 指標照 picking（P4）：畫在上面的根先收，任何元素（含面板）都擋，`pickable: false` 穿過；鍵盤這一幀給每個 `acceptsInput` 的根（不遮擋）；`acceptsInput` 假的根兩者都不收 | 指標同 Bevy；「只有一個鍵盤焦點」沒有點名需求，不加（UI-RC3） |
| 輸入法組字游標的單位 | 單位是位元組（winit 給 Bevy 的 `PreeditCursor`，`bevy_text/src/text_edit.rs:21-25`） | Godot：平台層換成自己字串的索引（Wayland，`platform/linuxbsd/wayland/wayland_thread.cpp:3660`；反例 macOS 直接傳 NSRange 的 UTF-16，`platform/macos/godot_content_view.mm:220`） | 同 Bevy：`input` 的 `TextComposition.cursorByte` 是位元組，`sdl_window` 的 adapter 換算（2026-11-24 由平台的單位改過來，設計審查 S2） | — |

### 3.1 節點模型：每個元素一個實體（`v8-research-ui-node-model`，使用者 2026-12-10 選 B）

存儲格式和 runtime 結構分開看：`gyo.ui` 是 Editor↔Runtime 的資料契約（uGUI／Godot 型的 RectTransform：anchor＋pivot＋position＋size_delta、`focus_order` 用 id、`fixed_step_list` 用樣板），**載入後每個元素一個實體**、`ChildOf` 接成樹，根是 `UiRoot` 的實體。uGUI（prefab → GameObject＋`RectTransform`）、Godot（`.tscn` → `Control`，`scene/resources/packed_scene.cpp:273-281`）、Bevy（scene → 實體）、UI Toolkit（UXML → `VisualElement`〔二手〕）都是「每個元素一個 runtime 物件」。layout 照資料契約用 RectTransform，layout System 直接讀元件（Bevy 拿掉 `UiSurface` 後的做法，`2e26874eb`）；熱重載整份重建（Bevy `bevy_world_serialization/src/world_asset_spawner.rs:365-372`），焦點照元素 id 接回。

比過的（研究頁第 7 節）：

- **(a) 文件樹**（2026-11 U 批卡片照 L17 選的、2026-12-10 之前的現行程式）：一份文件一個實體＋一個 `UiRuntime`，元素只是資料、身分是 id 字串。原本的理由 1「`gyo.ui` 是 uGUI 型資料契約，走 (b) 是縫合怪」把存儲格式和 runtime 結構混在一起（使用者指出）；理由 3 的 UI Toolkit 先例其實是「每個元素一個物件」（研究頁第 4 節）。代價：元素拿不到元件、`ChildOf`，picking 的 Trigger 在 UI 只能從根傳。
- **鏡像**（文件與 `UiRuntime` 為真、元素實體當鏡像）：Bevy 拿掉 `UiSurface` 的那一種形（「實體樹＋另一棵要同步的樹」，`2e26874eb` 的說明寫它長期是 bug 的來源）。

偏離 Bevy 的地方：layout 演算法是 RectTransform（資料契約定的，膠水 0）；binding 是根上的 `UiBindings`（Bevy 沒有，一個 System）；`focus_order` 是 id 陣列（查根上的 id 表，同 Godot 的 NodePath）；排字快取照舊以內容為鍵（UI-RC2）。Kernel 沒有盯著某個實體的 observer，作者在單一元素上的寫法是「標記元件＋全域 observer 用 `Target()` 篩」（事前宣告（冷庫 `docs/architecture/target/v2/ui-node-entities-declaration.zh-Hant.md`）第 3.7 節）。

**實作合併前**，第 4～9 節描述的仍是 (a) 的現行程式；實作的 PR 同時改寫它們。

## 4. 設計（Contract）

### 4.1 資料契約 `gyo.ui`（v1～v11）

- 照 master（`engine/ui/include/engine/ui/UiDocument.hpp`、`UiDocumentCodec.cpp`、`UiValidation.cpp`、`UiSerialization.cpp`）：`schema`＝`"gyo.ui"`，`version` 1～11（v2 加 `text_field` 與字串 payload；v3 加 `text_overflow`，`v8-arch-gyo2-ui-text-overrun`；v4 加 `line_break`、`visible`、`position` 的值來源、`fit_content` 與上下限，`v8-arch-gyo2-ui-wrap-binding`；v5 加 `pickable`，`v8-arch-gyo2-picking-p3`；v6 加 `background.hovered`、button 的 `activate_on`（`press`／`release`）、canvas 的 `hover_moves_focus`，寫了才寫回、沒寫時見第 4.9 節，`v8-arch-gyo2-picking-p4`；v7 加 `scale_mode` 的 `expand`，`v8-arch-gyo2-ui-expand`；v8 加 `color` 型別、顏色的值來源、清單欄位挑色與挑字，`v8-arch-gyo2-ui-runtime-color`；v9 加 `radius`、`border`、`slice`、`show_value`，`v8-arch-gyo2-ui-frame`；v10 加 `anchor_min`、`anchor_max` 的值來源，`v8-arch-gyo2-ui-anchor-source`；v11 加 `texture_asset` 的值來源，`v8-arch-gyo2-ui-image-source`）；元素八種（container、panel、image、text、button、horizontal_slider、fixed_step_list、text_field）；顏色 `#RRGGBBAA`（sRGB）；文字來源 literal／binding／item_field／compose／select；顏色來源 color／select／值來源（v8）；binding 七種型別（v8 加 `color`）；`design_canvas` 的 `scale_mode` 必填，`fit` 或 `expand`（v7；第 4.3 節）。
- **讀**經 JSON Module 的 `Parse`（RFC 8259 嚴格：BOM、註解、重複鍵、數字溢位都拒）。master 用 nlohmann 時這些多半也拒或未定義；**版本不升**（卡片照 L17 判：合法的 v1／v2 文件讀出的值不變；只有本來就不合規的文件從「未定義」變成「拒」）。JSON 宣告第 452 行要求「各契約回到 gyo2 時寫明經 JSON Module 讀的行為、版本升不升，交使用者」——寫在這裡，回報主會話（第 10 節）。
- **寫**經 `Json::Writer`，排版 `Layout{.indent = 2}`：欄位順序固定、顏色大寫 `#RRGGBBAA`、兩格縮排、結尾一個換行——master（nlohmann `dump(2)`）的排版。master 寫的檔案寫回時，排版不變，改動在 diff 裡只出現在改到的行；唯一的差別是指數的寫法（master `1e+300`、`2.5e-07`，現在 `1e300`、`2.5e-7`，J-5 的數字文字），一般的 UI 檔沒有指數，`document_v1` 寫回逐位元組相同（`v8-arch-gyo2-json-pretty`；之前 JSON Module 只有緊湊一種，寫出的是一行）。排版不屬資料契約，版本維持 2。
- 驗證照 master 的規則（id 唯一、引用存在、binding 型別、`focus_order` 只列可互動元素等），錯誤帶 JSON Pointer。兩處比 master 寬（#433 寫死必填的修正 M2、M3；只放寬讀的一方，版本不升，合法的 v1／v2 文件結果相同、三個 golden 不動）：
  - `focus_order` 不必列出每個可互動元素。沒列的元素：鍵盤導覽跳過它，滑鼠照常能讓它取得焦點、按它。焦點在沒列的元素上（或沒有焦點）時，下一個是 `focus_order` 的第一個、上一個是最後一個（Bevy 的 `TabIndex` 選用，`bevy_input_focus/src/tab_navigation.rs:55-66`；不像 Godot 自動補順序）。列的 id 仍必須是可互動元素、不准重複，`default_focus` 仍必須在裡面；這個鍵本身仍必填（可以是空陣列）。
  - binding 的 `preview` 可以不寫（`UiBindingDeclaration::preview` 是 `std::optional`）。有寫的照舊檢查型別、enum 值域、清單欄位；writer 有才寫。`ComposePreview`／`EvaluatePreviewLayout` 遇到沒有 preview 的 binding，用到它的元素照單一元素的失敗略過、列進 `skipped`。執行期（`Compose`、`Update`）本來就不讀 preview。
  - 純呈現的欄位可以不寫，reader 給預設值（#433 寫死必填的修正 B5，M4 的 B；writer 照舊全寫有的值，沒寫的不寫回，版本不升、三個 golden 不動）：

    | 欄位 | 不寫時 | 根據 |
    |---|---|---|
    | `rect` 與它的五個欄位 | `anchor_min` (0, 0)、`anchor_max` (1, 1)、`pivot` (0.5, 0.5)、`position` (0, 0)、`size_delta` (0, 0)：填滿父元素（Godot 的 Full Rect）；寫了一部分時，其餘用這些值 | uGUI 新建是錨點置中＋100×100（要一個沒有根據的魔數），Godot `Control` 是左上角＋0×0（畫出來看不到） |
    | 填色類：panel `color`、`background`（整個物件，或其中的 `normal`）、slider 的 `track_color`／`fill_color`／`thumb_color` | 不畫那一層 | Bevy `BackgroundColor` 預設 `NONE`（`bevy_ui/src/ui_node.rs:2563-2572`） |
    | image `tint` | 外觀的 `image.tint`（第 4.8 節；Engine 那份是白：照貼圖原樣畫，tint 是乘上去的） | Bevy `ImageNode::color` 預設白（`bevy_ui/src/widget/image.rs:47-59`） |
    | `background` 的 `focused`／`pressed` | 前一個狀態（`focused` ← `normal`，`pressed` ← `focused`）。reader 照這個補；程式組出的文件留空時，執行期也照這個取，所以畫出來和寫出去再讀回來一樣 | 原本的規則（master） |
    | `text_color` | 外觀的 `text.color`（第 4.8 節；Engine 那份是白 (1, 1, 1, 1)） | Bevy `TextColor` 預設白（`bevy_text/src/text.rs:1492-1497`） |
    | `placeholder_color` | 這個 text_field 的文字顏色，alpha × 外觀的 `text_field.placeholder_alpha`（第 4.8 節；Engine 那份 0.6） | Godot LineEdit 的 `font_placeholder_color` 是 `font_color` 同色、alpha 0.6（`scene/theme/default_theme.cpp:101`、`:107`、`:425`） |

    照舊必填：根層級 `fonts`、`default_font`、`colors`，canvas 的 `backdrop_color`。寫了的照舊檢查（顏色名字必須在 `colors` 裡；寫了空字串拒絕：`colors` 不收空的名字。`v8-arch-gyo2-ui-runtime-color` 起，原本寫成名字的八個欄位在 C++ 也用 `std::optional` 表示沒寫，所以任何版本的文件寫了空字串，都由驗證的「名字不在 `colors`」拒絕，錯誤碼與指標和以前相同，reader 不另擋）。
- `text_overflow`（version 3；`text`、`button`、`horizontal_slider` 的文字樣式）：`clip` 或 `ellipsis`，不寫時畫成 `clip`，行為見第 4.4 節。C++ 是 `std::optional<UiTextOverflow>`（和 `color` 一樣，沒寫＝空）：v1／v2 文件寫了這個鍵（不論值，`clip` 也算）→ `UnsupportedVersion`（指到該欄位）；不認得的值 → `ValidationFailed`；`text_field` 不收（鍵清單不收；程式組出的文件設了，驗證拒絕）。writer 照讀到的寫回（寫了 `clip` 就寫 `clip`，沒寫就不寫），所以 v1／v2 文件寫回不變、三個 golden 不動。
- version 4 的欄位（[宣告](ui-wrap-binding-declaration.zh-Hant.md)第 3 節）。v1～v3 文件寫了任一個 → `UnsupportedVersion`，指到該欄位（`/rect/position/0`、`/rect/fit_content`、`/rect/min_width`、`/visible`、`/line_break` 等）；不寫時讀出的值、畫出的結果和 v3 相同。writer 照讀到的寫回（寫了才寫，`fit_content` 寫了 `[false, false]` 也照寫；v1～v3 寫了 `[false, false]` 同樣是 `UnsupportedVersion`）。
  - `line_break`（`text`、`button` 的文字樣式）：`no_wrap`（不寫時）或 `word_boundary`。C++ `std::optional<UiLineBreak>`。其他元素寫了：鍵清單不收；程式組出的文件設了，驗證拒絕。不認得的值 → `ValidationFailed`。
  - `visible`（每種元素）：值來源 `{"binding": …}` 或 `{"item_field": …}`（只在清單樣板裡），型別必須是 `boolean`，不符 → `BindingTypeMismatch`。C++ `UiElement::visible`。
  - rect 的 `position` 每一軸是數字或值來源，型別 `number`／`integer`。C++ `UiRectTransform::positionSources`（有值的那一軸讀它，`position` 的那一軸不用）。
  - rect 的 `fit_content`（`[x, y]` 兩個 boolean）與 `min_width`、`max_width`、`min_height`、`max_height`（設計單位）。C++ `fitContent`（`std::optional<std::array<bool, 2>>`，沒寫＝空）、`minSize`、`maxSize`。`fit_content` 的軸錨點要是一點（撐開 → `ValidationFailed`，指到 `/rect/fit_content`）；上下限負數、非有限值、max 比 min 小 → `ValidationFailed`（指到那個鍵；max 比 min 小時指到 max）。
- version 10 的錨點（宣告（冷庫 `docs/architecture/target/v2/pvp-hud-declaration.zh-Hant.md`）第 3 節）：rect 的 `anchor_min`、`anchor_max` 每一軸是數字或值來源，寫法與型別（`number`／`integer`）和 `position` 相同。C++ `UiRectTransform::anchorMinSources`、`anchorMaxSources`（有值的那一軸讀它，錨點的那一軸不用）。
  - v1～v9 文件寫了 → `UnsupportedVersion`，指到那一軸（`/rect/anchor_max/0`）。
  - 兩端都是數字的軸照舊要在 [0,1]、照順序；一端是值來源時，另一端的數字仍要在 [0,1]，順序到排版時才知道，驗證不擋（第 4.5 節）。值來源那一端的數字用不到，不檢查範圍與順序（仍要是有限值），也不寫回。
  - 有值來源的軸不能同時寫 `fit_content` → `ValidationFailed`，指到 `/rect/fit_content`：依內容決定大小的軸，錨點要是一點，讀來的錨點隨時可能分開。
- version 11 的圖片：`image` 的 `texture_asset` 是素材 id，或值來源 `{"binding": …}`、`{"item_field": …}`（只在清單樣板裡），型別必須是 `string`，不符 → `BindingTypeMismatch`。讀到的字串就是素材 id。C++ `UiElement::textureSource`；有值時 `textureAsset` 是空的，程式組出的文件兩個都給 → `ValidationFailed`（顏色也是一個屬性只有一份來源）。v1～v10 文件寫了 → `UnsupportedVersion`，指到 `/texture_asset`。寫死的 id 照舊不能是空字串；讀到空字串是「沒有圖」（第 4.5 節）。
- version 8 的顏色（宣告（冷庫 `docs/architecture/target/v2/ui-runtime-color-declaration.zh-Hant.md`）第 3 節）：
  - 每個顏色屬性的來源是三選一（C++ `UiColorSource` 的 `kind`：`Color`、`Select`、`Value`）：具名色、`select`、值來源。一個屬性只有一份來源，不會同時寫了名字又寫了來源。
  - 值來源寫 `{"binding": …}`，或在清單樣板裡寫 `{"item_field": …}`；讀的 binding 或清單欄位要宣告成 `color`，不符 → `BindingTypeMismatch`。
  - 顏色與文字的 `select` 的鍵可以寫 `{"item_field": …}`（只在清單樣板裡），清單欄位要是 `boolean`，`cases` 正好是 `false`、`true`；清單的每一列各自挑。C++ 兩者的鍵都是 `UiValueReference`（`UiColorSource::selection`、`UiTextSource::selection`）。`binding` 與 `item_field` 都寫或都沒寫時，reader 回「value source must contain exactly one of binding or item_field」（v1～v7 沒寫 `binding` 時原本是「missing required property 'binding'」，碼與 pointer 不變）。
  - 原本寫成名字的顏色（`background` 的四個狀態、slider 的 `track_color`／`fill_color`／`thumb_color`、`placeholder_color`）也收 `select` 與值來源，寫成物件；寫名字的照舊、寫回仍是名字。它們不收 `{"color": …}`（鍵清單拒）。C++ 是 `std::optional<UiColorSource>`（沒寫＝空）。`backdrop_color` 不在內（宣告第 5.4 節）。
  - `color` 型別：binding 寫 `{"id": …, "type": "color", "preview": "#RRGGBB[AA]"}`，清單欄位寫 `"color"`；值是 linear 的 `UiColor`（`UiBindingValue`、`UiScalarValue` 最後多一個成員，既有的 index 不動），preview 照 `colors` 讀成 linear、寫回大寫 `#RRGGBBAA`；程式組出的文件 preview 的顏色（含清單欄位）和 `colors` 一樣要有限、在 [0,1]，不符 → `ValidationFailed`。顏色屬性讀它；文字（值來源、`compose`）也讀得了，顯示成 `colors` 的寫法（`#RRGGBBAA`）。`select` 的鍵、slider／list／text_field 的 `binding`、`visible`、`position` 讀到 → `BindingTypeMismatch`。
  - v1～v7 的文件寫了任一個 → `UnsupportedVersion`，指到該欄位（`/bindings/0/type`、`/bindings/0/item_fields/<名>`、`/color`、`/tint`、`/text_color`、`/text_color/item_field`、`/text/item_field`、`/background/normal` 等）；只寫舊寫法的文件讀出、寫回、畫出的結果不變。
- version 5 的 `pickable`（每種元素；picking P3 宣告（冷庫 `docs/architecture/target/v2/picking-p3-declaration.zh-Hant.md`）第 4.2 節）：`false`＝這個元素和它所有的子孫（含清單的列容器、列、樣板展開的元素）不被 picking 命中，也不擋住下面的東西（只對 picking；P4 之前 `UpdateUi` 的互動不看它，第 8 節）；`true` 等於沒寫，寫在 `false` 的子孫上不會恢復（只做 Godot 的 IGNORE 一種；要「子孫再打開」時把欄位換成字串列舉，舊的布林照讀）。C++ `UiElement::pickable`（`std::optional<bool>`，沒寫＝空）；writer 寫了才寫回。v1～v4 文件寫了（不論值）→ `UnsupportedVersion`，指到 `/…/pickable`；不是布林 → 型別錯誤。不寫時讀出的值、畫出的結果和 v4 相同。生成時怎麼掛見第 4.6 節。
- 錯誤型別 `UiFailure`（N25：E2，這一份文件沒讀成，其他都健康），欄位 `code`、`message`、`detail`、`source`、`jsonPointer`。

- version 9 的框（宣告（冷庫 `docs/architecture/target/v2/ui-frame-declaration.zh-Hant.md`）第 4 節）：
  - `radius`（`panel`、`button`、`text_field`、`horizontal_slider`）：一個數，或 `[左上, 右上, 右下, 左下]`，設計單位。
  - `border`（同上）：`width` 必填，一個數或 `[左, 上, 右, 下]`，設計單位；顏色必填，`panel` 寫 `color`，其他寫 `colors`（和 `background` 相同的四個狀態，`normal` 必填；沒寫的狀態讀檔時不補、不寫回，畫的時候才退回）。
  - `slice`（`image`）：`insets` 必填，一個數或 `[左, 上, 右, 下]`，圖的像素、從 `source_uv` 選的那塊算起；`scale` 是圖的一個像素畫成幾個設計單位，不寫是 1。
  - `show_value`（`horizontal_slider`）：`false` 不畫數值，標籤用整行；不寫照畫。`value_format` 仍必填。
  - 數字有限、不是負的，`scale` 大於 0；不對是 `ValidationFailed`，指到那個欄位。v1～v8 寫了任何一個是 `UnsupportedVersion`。四個值相同寫回成一個數；沒寫的不寫回。

### 4.2 Loader

`UiDocumentLoader`：型別 `"ui"`（`AssetTypeName<UiAsset>`）、格式 `json`。輸出 `UiAsset{document, fonts, textures}`：文件，以及文件寫的每個字型、圖片 id 宣告成的引用（`LoadContext::ReferenceId`，`AssetRef<FontData>`、`AssetRef<ImageData>`）。所以「文件 Complete」＝字型與圖片都讀好了（asset 宣告 5.17）。用值來源讀的圖片（v11）讀檔時還不知道是哪一張，不在內：第一次畫到時 `world_ui` 才要（第 9 節第 9 步），載好之前那張不畫。不要第一次出現時空著的作者，自己先載好、留著 Handle。

### 4.3 座標與縮放

- UI 排在**相機視區的實體像素**裡（`ComputedCamera::viewport`，原點在視區左上、y 向下）。設計畫布照 `scale_mode` 放進視區，倍率都是一個等比的數：兩軸各自放得下的倍率取小（`FitDesignCanvas`，結果 `UiCanvasFit{scale, offset, size}`）。倍率裡已經含 DPI（Retina 上視區是 2 倍的像素），字照 `point_size × 倍率` 點陣化，所以 Retina 上字是清楚的。
- `fit`：畫布就是設計尺寸，置中；視區的形狀不同時兩側留空。`expand`（Godot 的 `content_scale_aspect` `expand`，`scene/main/window.cpp:1399-1429`）：畫布從視區左上角開始，較緊的一軸是設計尺寸，另一軸延伸到視區的邊。所以錨點錨在視區真正的邊，字與元素的大小和 `fit` 相同，畫布不會小於設計尺寸。兩種都不超出視區。不取整數（Godot 取）：取了右邊或下邊會差不到一個單位。效能 HUD 用 `expand`；左上角錨點排座標的整頁用 `fit`，換成 `expand` 會整頁移到角落。
- 指標：`input` 的 `CursorPosition`、picking 的 `PointerLocation` 是 render target（視窗）的邏輯像素 → 乘 `scaleFactor`、減視區原點：`ui` 的公開函式 `ToViewportPixels(state, logicalPixels)`（`UiRoot.hpp`；只讀 `UiRootState`，不夾在視區裡，夾不夾由呼叫的一方定：抓住的滑桿要讀視區外的 x）。`UpdateUi` 與 UI backend（第 4.6 節的 `PickUiNodes`）都用它。作者要把元素放在指標的位置（提示框、拖曳的圖）時用 `ToCanvasPoint(state, logicalPixels)`：同樣的輸入換到設計單位，從畫布左上角算起，兩種 `scale_mode` 都對（直接放在 canvas 下、錨點 `[0, 0]` 的元素可以拿來當 `position`；別的錨點從別處算起）；`CanvasFitOf(state)` 給根現在的 `UiCanvasFit`（畫布的大小是 `size`）。沒有文件或視區還不能用時，兩個都沒有值。
- `TextInputRequest` 的矩形：反過來，換回視窗的邏輯像素。
- **偏離 Bevy**：Bevy 的 UI 用邏輯像素＋`UiScale`，渲染時乘縮放；GYO 的 `gyo.ui` 有設計畫布，倍率由設計畫布決定，直接排在實體像素裡少一次換算（膠水：0；接合點：指標與 `TextInputRequest` 的兩個換算）。

### 4.4 文字

- `UiText`（`world_ui` 登記的 Resource；型別在 `ui`）：`TextContext`、一個 `GlyphAtlas`（Alpha8）、字型表（素材 id → `FontId`）、排字的快取（文字、字型、像素大小 → `TextLayout`；留最多 256 筆，超過時從最久沒用的丟，這一幀用過的不丟）。同 Bevy 的 `FontAtlasSet`／`CosmicFontSystem` 是 main world 的 Resource（總宣告第 6.6 節 `text` 列的傾向）。
- 字型的來源：`UiRoot` 的文件是素材時，`world_ui` 從 `AssetView` 讀引用的 `FontData` 加進去；作者也可以自己 `UiText::AddFont(id, data)`（測試、工具）。字型還沒到：那段文字不畫、互動照常（同 Bevy：字型沒讀好就不排）。
- fallback 字型（`v8-arch-gyo2-tools-ui`）：`UiText::AddFallbackFont(id, data, faceIndex)` 和 `AddFont` 一樣加字型（id 已經有就留原本的字型、回傳同型的 `Result`），再把它排到 fallback 順序的尾端（同一個只排一次）。每次 `Layout` 交給 `text` 的字型順序是「這段文字自己的字型，接著 fallback 順序」（`TextStyle::fonts`；自己的字型若也在清單裡不重複）：自己的字型沒有的字，取順序裡第一個有它的字型；都沒有時是自己字型的 `.notdef`（`text` 的規則）。快取的鍵含 fallback 清單的版本號（清單真的變動時才加一、只增不減；同一個字型再加一次不算變動）：加了之後同一段文字重排、用到新的字型；加之前交出去的 `TextLayout` 指標照舊到下一次 `EndFrame` 都有效（快取超過上限時才會丟）。`UiText` 自己不放字型檔、不選字型。12-17 起 Engine 的預設字型由 `world_default_fonts` 在建 World 時加成 fallback（[default-fonts.zh-Hant.md](default-fonts.zh-Hant.md)）；不帶那個 Module、改它的清單、或自己 `AddFallbackFont`，都是作者的選擇。`FontRevision()`：字型或 fallback 清單每次變動都變大，用來判斷排好的東西還能不能用。
  - 對照：Godot 的 fallback 掛在每個 `Font` 上（`scene/resources/font.h:94` 的 `fallbacks`；`font.cpp:111-130` `_update_rids_fb` 照「自己，再依序深度優先走 fallbacks」排出字型；`font.cpp:183-201` `set_fallbacks` 換清單時 `_invalidate_rids`（`font.cpp:132-137`）清掉排好的快取），編輯器把內建的各文字字型串成同一份 `fallbacks`、套到每個預設字型上（`editor/themes/editor_fonts.cpp:199-218`）。Bevy 的 `FontSource::List`（`crates/bevy_text/src/text.rs:300`，`flatten` 在 `text.rs:344-360` 深度優先攤平）讓一段文字指定有序的字型清單，清單外的字由 parley／fontique 依系統字型自動挑（`text.rs:274-286` 的說明），也可用 `set_generic_family` 指定某個通用字族用哪個字型（`crates/bevy_text/src/parley_context.rs:67-90`）。
  - 取法：順序（自己的字型在前、fallback 依加入順序）同兩家；清單放在 `UiText` 一份、所有文字共用，同 Godot 編輯器「一份清單套到每個字型」與 fontique 的整體 fallback——`gyo.ui` 文件以素材 id 指字型，缺字是執行環境（工具、Product 帶哪些字型）的事，不是文件的事，所以不像 Godot 的 `Font::fallbacks` 或 Bevy 的 `FontSource::List` 掛在每個字型或每段文字上（那要改 `gyo.ui` 的契約）。不做 Bevy／fontique 的系統字型自動選取：結果依機器而變，違反 `text` 的 TX-8（各平台同一結果），也會讓 Engine 替作者選字型。快取不照 Godot 整個清掉，而是把清單的版本號放進鍵（不用清單長度：長度只在「清單只會變長」時才能代表內容，版本號不靠這個前提）：`Layout` 交出的指標承諾到 `EndFrame` 前有效，清快取會讓同一幀先拿到的指標失效。
- 排字：`line_break` 不寫或 `no_wrap` 時不自動換行（同 master；`\n` 照硬換行）。`word_boundary` 時用元素框的像素寬當 `text` 的 `LayoutOptions::maxWidth`，在 UAX #14 的換行機會換行，沒有機會的長字串溢出（TX-4）；每一行在框寬裡照 `horizontal_align` 對齊。排好之後整塊照 `vertical_align` 放進框；字形原點取整數像素（`text` 的 TX-8、`GlyphPlacement` 的畫法）。`UiText::Layout` 多收一個可選的 `maxWidth`，快取的鍵含它；交給 `text` 前夾在 2^22 像素以內（`text` 的寬是 26.6 定點，上限 2^23 像素；沒有一行有那麼寬）。
- 比元素寬的行（`text_overflow`，宣告（冷庫 `docs/architecture/target/v2/ui-text-overflow-declaration.zh-Hant.md`））：「放得下」的判定（行寬對框寬、行底對框高）以 `text` 的 26.6 定點比：兩邊各四捨五入到 1/64 像素再比。依內容決定大小的框，大小經設計單位再換回像素，會和文字本身差一個 float 左右；用 float 直接比會在倍率不是 2 的冪次時誤截（`v8-arch-gyo2-ui-wrap-binding` 審查 B1）。換行（`word_boundary`）＋`ellipsis` 時，行數超出框高的話，放不下的行不畫，最後一條放得下的行截到「留下的字＋省略號」放得進框寬（一條都放不下時留第一行）；換行後仍比框寬的行照下面的規則各自截（[換行宣告](ui-wrap-binding-declaration.zh-Hant.md)第 3.1 節，使用者定案 A）。不換行時：`clip` 整行照排、超出元素框的部分被裁切矩形裁掉（master 的行為）。`ellipsis` 每一行各自看：比元素自己的框寬（不是祖先的裁切矩形）時，從行尾往前以字素為單位拿掉字，直到「留下的字＋省略號」放得進，再照原本的對齊放。`horizontal_slider` 只截標籤：數值整段顯示，標籤的可用寬＝框寬－數值寬。省略號是外觀的 `text.ellipsis`（第 4.8 節；Engine 那份是 `…` U+2026）；字型沒有它的字形（排出來是 `.notdef`）時用 `text.ellipsis_fallback`（Engine 那份是 `...`），兩個都沒有就只截。截好的字串在 ui 裡重新排一次再量（字距、連字可能讓它比估的寬），還寬就再退一個字素；框比省略號還窄時只畫省略號，超出的照舊被裁。截斷在 ui 層（`src/UiTextEllipsis.cpp`），用 `text` 的 `Layout`、字素邊界與 `CaretAt`，不改 `text` 的介面；只處理由左到右（`text` 還沒有 bidi）。Bevy 沒有省略號（換行＋節點 `Overflow`），概念取 Godot `TextServer::OverrunBehavior`、Unreal `ETextOverflowPolicy`、CSS `text-overflow` 的共同部分，對照在宣告第 2 節。
- 文字框：游標、選取、組字底線的位置用 `text` 的 `CaretAt`／`RangeRects`；滑鼠點用 `HitTest` 決定游標（**改進 master**：master 點下去游標一律在尾端）。編輯照 master 以 code point 為單位（`max_length` 數 code point）；畫游標時退到最近的字素邊界（`CaretAt` 只收字素邊界）。輸入法的組字游標是組字字串的位元組（`input` 的 `TextComposition.cursorByte`，`sdl_window` 換好）。
- 圖集滿了：`text` 開新頁（`GlyphAtlas` 的頁）；ui_render 每頁一張貼圖。

### 4.5 版面與互動

照 master 的 `UiRuntime` 的行為（Design Invariants 4～7）；PR-2 起沒有 runtime 物件，互動與繪製都讀寫根底下的元素實體（`UiRuntime` 類別退場，宣告第 3.8 節）。源碼：`UiLayout.cpp`（binding、版面、`ContainsUiPoint`）、`UiCompose.cpp`（繪製）、`UiInteract.cpp`（滑桿、文字編輯、互動），共用的在內部的 `UiDetail.hpp`。

- 顏色（v8）：每個顏色屬性在 layout 一次解析（具名色、所選 case 的顏色、binding 或這一列的清單欄位的值），寫進 `UiNodeReads`（`color`、`textColor`、`background` 的四個狀態、`border` 的四個狀態〔v9；`panel` 只有 `normal`〕、`trackColor`、`fillColor`、`thumbColor`、`placeholderColor`）；繪製只讀解析後的值，不再查名字（例外：畫布的 `backdrop_color` 不是元素的顏色，照舊在繪製時查名字）。`background` 沒寫的狀態在解析後的顏色上退回（`focused` ← `normal`、`pressed` ← `focused`、`hovered` ← `normal`）。執行期給的值型別不符：讀它的元素列進 `skipped`（`BindingTypeMismatch`），其他照畫。
- 圖片（v11）：每個 `image` 的素材 id（寫死的或讀來的）在 layout 解析一次，寫進 `UiNodeReads::textureAsset`，繪製只讀它。空字串：不畫、不要素材，**不是失敗**，元素照樣排版、命中。排版不看圖，所以換圖不會動到任何矩形。素材載不到：和寫死的一樣，那張不畫。但寫死的圖是文件宣告的引用，載不到會列在文件的 `AssetView::Ready(…).failures`；讀來的圖不在內，要看 `UiRootState::Texture(id)` 的 Handle 的 `AssetView::Failure`（不進 `skipped`）。資料裡的 id 對不對，由載入資料的一方檢查。
  - 參考：Bevy 的 `ImageNode::image`（`bevy_ui/src/widget/image.rs:27`，沒給時是全透明的圖）、Godot 的 `TextureRect::set_texture`（`scene/gui/texture_rect.cpp:223`，沒有貼圖就不畫，`:41`）都是執行時可換的屬性。GYO 的頁面檔是資料，所以多一個值的來源，不多一種元素。
- 框（v9）：畫在元素的矩形裡，不影響排版與 `fit_content`，不推開子元素。只有寫了 `radius`、`border`、`slice` 的元素把外邊取到整數像素（`ceil(邊 − 0.5)`，和 GPU 填矩形、裁切取整同一條）；邊框寬 × 倍率四捨五入，寫了大於 0 的至少 1 px，放不下照比例縮成整數。圓角放不下時四個角照同一比例縮（CSS 的規則），而且不伸到對面的邊框底下。取整後 0 px 的元素不畫。縮好的半徑在 layout 算一次（`UiComputedNode::radiusPixels`），繪製與命中（`ContainsUiPoint` 的圓角那一個，逐角判斷）都讀它；命中用沒取整的矩形，和畫面最多差半個像素。裁切仍是矩形。沒寫的元素照舊是 `UiQuadDraw`，位置不取整。
- 每個元素在走訪時依序：讀 `visible`（false → 連同子元素、清單項目都不排、不畫、不命中、Tab 跳過，正在編輯的文字框結束編輯；**不是失敗**，不進 `skipped`）→ 讀錨點（v10）與 `position` 的值來源（非有限值 → 單一元素的失敗，`RuntimeState`）→ 讀文字、顏色等 → 定大小 → 擺位置。
- 讀來的錨點（v10）：先夾在 [0,1]，`anchor_max` 比 `anchor_min` 小時提高到 `anchor_min`，那一軸的錨點距離就是 0。所以值超出範圍不是失敗：體力條的線把 `anchor_max` 的橫軸讀比例，資料檔決定線多長，C++ 只給比例。有負的 `size_delta`（四邊內縮）時，比例小到算出負的大小仍照負尺寸略過；要畫成沒有，寫 `min_width: 0`（直的寫 `min_height: 0`）。
  - 父元素那一軸是 `fit_content` 時，錨點用讀的子元素不算進內容量；算的話，比例剛好到 0 或 1 時父的大小會跳。
  - 參考：Bevy 的 `Val::Percent`（`bevy_ui/src/geometry.rs:49`）也是每幀換算成父的比例。Godot 另有 `ProgressBar`（`scene/gui/progress_bar.cpp:115-145`）；不照它，因為多一個值的來源就夠，不必多一種元素，直的、從右往左的、兩端都會動的也用同一條。
- 大小（[換行宣告](ui-wrap-binding-declaration.zh-Hant.md)第 3.7 節）：沒有 `fit_content` 的軸照錨點與 `size_delta` 算（RectTransform），再用上下限夾住（先 max 後 min）。`fit_content` 的軸＝內容量夾在上下限之間，照 pivot 往外長。先定寬、再用定好的寬量高。內容量：`text`、`button` 是文字排出來的大小（寬用自己的 `max_width` 換行或不換行的最長一行，高用定好的寬換行後的總高）；`panel`、`container` 是讓每個顯示中的子元素放得下的最小大小（錨在起點的子：`position + (1 − pivot) × 子的大小`；撐滿的子：子的內容量 − `size_delta`；其他錨點、讀來的錨點不算）；其他種類 0。字型不在或文字是空的 → 0。寬算出負值的元素不再量高，直接照負尺寸略過；負尺寸的子元素不算進父的內容量。沒寫 v4 鍵的元素和 v3 算出逐位元相同。
- **同一幀的版面查詢** `LayoutUiNodes(queries, root, document, bindings, viewport, text)` → `UiLayout`（每個元素帶它的實體 `node`）：走根底下的元素實體，用當下的 binding 算；layout System 與互動都呼叫它（UI-10），所以作者在 `Update` 改了 binding 之後問到的，就是這一幀稍後寫進 `UiComputedNode` 的。只排已經生成的列：清單變長的新列在下一個 `SyncUiNodes*` 才生成。
- **互動** `InteractUiNodes(queries, root, state, bindings, input, pointer, pointerDefaults, filter, appearance, text, edit)` → 這一幀的動作：先用同一幀查詢排一次（只有排進版面的元素參與焦點、事件、編輯），再照順序處理：編輯中的取消／輸入／確定、畫布的 `cancel_action`（拖時取消的那一幀不算，UI-14）、指標的事件（`pointer`：`CollectUiPointer` 從 picking 收的這個根的事件，依序——**按下**：結束別的欄位的編輯、給焦點並藏焦點框（合一的畫布不藏：指標下的選項照樣亮，同 Godot `PopupMenu`）、`activate_on: press` 的按鈕觸發、文字框開始編輯並把游標放在按下的地方、滑桿跳到指標的位置；**點擊**（picking 的 `PointerClicked`：按下與放開在同一個元素、中間沒有拖）：`release` 的按鈕觸發；**移動**：被按著的滑桿跟著指標（抓住時框外也跟，夾在上下限；上一幀被按著的滑桿，這一幀的放開也算一次移動，放開的位置是最後的值——picking 在同一幀先放掉抓住，放開前的移動不會到滑桿），合一的畫布在沒有編輯時把焦點搬到它並顯示焦點框（canvas 寫了 `hover_moves_focus` 用它的、按鈕寫了 `activate_on` 用它的，沒寫時讀 `pointerDefaults`：`HoverMovesFocus`／`ActivateOn`，`UiPointerDefaults.hpp`）；**按在別處**（主鍵按下、沒按在這個根的互動元素上；讀 picking 的 `PointerInput`，picking 關掉或設定沒讀好時也算）：結束編輯）、`focus_order` 的前後（從不在順序裡的元素出發時，下一個是第一個、上一個是最後一個）、滑桿的鍵盤調整、Enter。焦點鍵、調整、Enter 顯示焦點框。焦點、`focusVisible`、這一幀 Enter 觸發的按鈕在 `UiRootState`；被按著、抓住讀 picking（不另記）；編輯（文字、游標、全選、組字、開始時的值）是焦點文字框上的 `UiEditing`，`world_ui` 寫回實體。命中是 picking 的（UI backend `PickUiNodes`，上一次畫的版面）：binding 在同一幀把元素藏起時，那個元素這一幀不收事件（不在這一幀的版面）；把元素搬走或顯示時，這一幀仍照上一次畫的（玩家看到的），下一幀才照新的（P4 宣告（冷庫 `docs/architecture/target/v2/picking-p4-declaration.zh-Hant.md`）第 8 節 (5) 的改判定檢證）。滑桿的框寬 ≤ 0 時指標不改值（不是失敗）。
- **繪製** `ComposeUiNodes(state, elements, appearance, text)` → `UiFrame`：背景色，再照 `UiRootState::stack` 畫每個元素（框、裁切、`UiNodeReads`；`elements` 每個帶 `hovered`、`pressed`，由 `world_ui` 從 picking 填）。按鈕、滑桿、文字框的背景色與邊框色（v9）照優先序：按下（被按著且指標在上面、這一幀 Enter 觸發、編輯中的文字框）＞ 焦點（`focusVisible` 時）＞ hover（v6 的 `hovered`；合一的畫布不畫）＞ `normal`；沒寫的狀態退回：`hovered` ← `normal`、`focused` ← `normal`、`pressed` ← `focused`。
- 錯誤回 `UiFailure`，不斷言（E2）。單一元素的尺寸算出負值，或它讀的 binding 沒給、型別不符：版面與繪製照樣成功，那個元素（連同子元素）列進 `skipped`；互動只讓版面裡有的元素參與（同一個走訪，略過的是同一批）。整份的失敗（視區不能用、背景色不在）才回 `Err`。
- 工具的預覽：帶 `world_ui` 的小 World、binding 用 `PreviewBindings(document)`（每個 binding 的 preview 值；沒有 preview 的 binding 不填，讀它的元素列進 `skipped`）。同 Godot Editor 實例化真的節點，不留第二條走文件的路（宣告第 3.8 節）。
- `UiInput`（中性的一幀輸入，master 的 `UiInputFrame`）：焦點前／後、調整前／後、確定、取消、文字編輯（插入、組字、退格、刪除、左右、Home／End、全選）。指標不在這裡：走 picking（UI-14）。

### 4.6 `world_ui`

| 名字 | 種類 | 內容 |
|---|---|---|
| `UiRoot` | 元件（作者寫） | 文件（`Handle<UiAsset>` 或作者持有的 `shared_ptr<const UiDocument>`）、畫布 id、`camera`（可選的相機實體）、`order`（同一台相機上的先後）、`acceptsInput` |
| `UiBindings` | 元件（作者寫） | binding 值的表 |
| `UiRootState` | 元件（`world_ui` 寫，衍生） | `shown`（這一幀畫出、沒有失敗）、這一幀的繪製清單、畫在哪台相機、最後一次的 `UiFailure`、被略過的元素；生成時的文件與畫布（`spawnedDocument`、`spawnedCanvas`，驗證通過才記）、元素 id → 實體的表（`nodes`、`Node(id)`；清單的列不在表裡）、排進版面的元素（`stack`，繪製順序）；互動：焦點（元素實體）、`focusVisible`（畫不畫焦點：焦點鍵與換畫布設真、指標按下設假）、這一幀 Enter 觸發的按鈕 `activated`（畫成按下）。被按著、抓住的滑桿不記在這裡：讀 picking 的 `PickingState`（UI-14） |
| `UiNode` | 元件（`world_ui` 生成，`ChildOf` 掛在父元素或根下） | 所屬的根、元素（從文件複製的一份，不含子元素；清單保留它的樣板）、所在的列號（清單的列裡才有） |
| `UiNodeReads` | 元件（衍生，`LayoutUi` 寫） | 解好的 binding 值（顏色、文字、文字色、值、圖片的素材 id）：排版時量大小用的同一份（只解一次）。文件沒寫的文字色與圖片 tint 留成「沒寫」，繪製時才用外觀（第 4.8 節）。排進版面的元素才寫，只在改變時寫 |
| `UiComputedNode` | 元件（衍生，`LayoutUi` 寫） | 像素框、裁切、繪製順序、`shown`（這一幀排進版面）、縮好的圓角半徑 `radiusPixels`（v9）。只在改變時寫 |
| `UiListItems` | 元件（`world_ui` 生成） | 清單的列的容器：清單元素的第一個子實體，列掛在它下面；`pickable`（清單或它的祖先寫了 `pickable: false` 時為假：之後長出來的列照它掛 `Pickable`） |
| `Picking::Pickable` | 元件（picking 的，`world_picking` 登記；`world_ui` 生成時掛） | 寫了 `pickable: false` 的元素與它的子孫掛 `{blocksLower = false, hoverable = false}`；其他元素不掛（沒有＝收、擋，PK-3）；列容器與列不是元素，不掛。作者可以自己 insert／remove（Bevy 的寫法）；重生時不保留（UI-9） |
| `UiListRow` | 元件（`world_ui` 生成） | 列號；只在尾端加減，第 i 列一直是同一個實體 |
| `UiEditing` | 元件（`world_ui` 寫在焦點的文字框上） | 編輯中的文字、游標、全選、組字與它的游標、開始時的 binding 值；編輯結束（送出、取消、失焦、binding 被改、欄位不在版面裡）時拿掉 |
| `UiAction` | `Message` | 根實體、action、元素 id、payload、動作來自的元素實體 `node`（畫布的 `cancel_action` 沒有） |
| `UiInput` | Resource | 這一幀的中性輸入；預設由 `MapUiInput` 寫。**寫的一方每幀整個覆寫**（「按下」是這一幀的事；`UpdateUi` 不清它）。給每個 `acceptsInput` 的根（不遮擋，第 3 節）；沒有指標（走 picking） |
| `UiText` | Resource | 第 4.4 節 |
| `UiAppearance` | Resource（`ui` 的型別） | 文件沒寫的外觀（第 4.8 節）。開 World 時是 Engine 那份；有作者那份時讀好後換成「作者的蓋在 Engine 的上」；作者隨時可改，下一幀生效 |
| `UiAppearanceState` | Resource（`world_asset` 的 `AuthorOverlayState<UiAppearance>`） | `status`：`EngineOnly`（沒給作者那份）、`Waiting`、`Ready`、`ReloadFailed`（重載失敗，用之前讀好的）、`Failed`（讀不了，沒有值可用）；`Usable()`＝`EngineOnly`、`Ready`、`ReloadFailed`；`failure`（原因：`Asset::AssetLoadFailure`，detail 指到資產 id、路徑與欄位） |
| `UiPointerDefaults` | Resource（`ui` 的型別） | 文件沒寫的指標欄位（第 4.9 節）。同 `UiAppearance`：開 World 時是 Engine 那份；有作者那份時讀好後換成「作者的蓋在 Engine 的上」；作者隨時可改，下一幀生效 |
| `UiPointerDefaultsState` | Resource（`AuthorOverlayState<UiPointerDefaults>`） | 同 `UiAppearanceState` |
| `UiOptions` | `WorldDescription::options` | 各 System 的 schedule／stage、`defaultInputMapping`（預設 true）、`appearance`（作者外觀檔的資產 id；空＝Engine 那份）、`pointerDefaults`（作者指標預設檔的資產 id；空＝Engine 那份） |

System（都在公開的 set `UiSet`）：

0. `LoadUiAppearance`、`LoadUiPointerDefaults`（`PreUpdate`，`UpdateUi` 前；各自只在 `UiOptions::appearance`／`pointerDefaults` 有值時掛）：`world_asset` 的模板 `LoadAuthorOverlay<Value, Patch, Apply>`（宣告第 0 步把三份讀設定檔收成一份，`world_picking` 的設定同用）。要作者那份，讀好時把它的 patch 套在 Engine 那份上、寫進 Value；之後只在資產的 revision 變了（重載）才再套，中間作者自己改的值留著。讀不了：`Failed`、寫原因、不退回 Engine 的值。重載失敗（`AssetView::ReloadFailures` 有它）：`world_asset` 留著舊值，照舊用，`ReloadFailed`、寫這次的原因（每次嘗試報一次）；之後重載成功回 `Ready`（照 Bevy：重載失敗時舊的資產照用）。
1. `MapUiInput`（`PreUpdate`，`after` `input` 的 set）：把 `KeyboardInput`、`TextCommitted`、`TextComposition` 依時刻合併（兩種 `Message` 的先後不保證，用事件的 `time` 排），寫成 `UiInput`（指標不在這裡，走 picking）。預設的鍵：Tab／Shift+Tab＝焦點後／前，↑↓＝焦點前／後，←→＝調整（slider），Enter／小鍵盤 Enter＝確定，Escape＝取消；編輯中：Backspace、Delete、←→、Home、End、Ctrl 或 ⌘＋A＝全選、Ctrl 或 ⌘＋V＝貼上 `window` 的剪貼簿（含 OS 的按鍵重複）。作者可以關掉它、自己寫 `UiInput`（AGENTS §1.10：預設方便、不綁作者）。
2. `SyncUiNodes`（`PreUpdate`，`UpdateUi` 前）與 `SyncUiNodesForLayout`（`PostUpdate`，`LayoutUi` 前；作者把輸入與繪製設在同一個 stage 時，它也排在 `UpdateUi` 之後，一幀照「同步 → 互動 → 同步 → 排版 → 繪製」走）：同一份實作、兩個 System（同一個 System 不能掛兩處，D-E19）。每個根的畫布生成元素實體（文件驗證不過或畫布不在就不生成，UI-3）；文件或畫布換了就整個重生（舊的消失、作者加的元件不留，Bevy `world_asset_spawner.rs:365-372`）；不再是根的實體，它的元素消失；清單的列照 binding 的長度在尾端加減。換畫布時焦點給 `default_focus`（沒有就 `focus_order` 的第一個）；同一張畫布換了文件（熱重載）時，焦點照元素 id 接回（不在了就給預設），正在編輯的欄位仍是文字框、它的 binding 還是編輯開始時的值就接回編輯（UI-4）。每幀第一個（`SyncUiNodes`）清 `failure`。用 `ExclusiveWorld` 當場生成：stage 裡沒有同步點，同 stage 後面的 System 要讀到（Bevy 是 Kernel 自動插 `ApplyDeferred`；〈後續小事〉有這一列）。
3. `CollectUiPointer` 與 `UpdateUi`（`PreUpdate`）。`CollectUiPointer`（`after` `MapUiInput`、`SyncUiNodes`、讀檔；和 picking 同 stage 時——預設——再 `after` `PickingHoverSet`）：先讀掉這一幀的事件，外觀或指標預設不可用時就停（不留給之後，免得晚送）。讀 picking 這一幀的 `PickingMessage`：主鍵的 `PointerPressed`、`PointerClicked` 與所有 `PointerMoved`，沿 `target` 往上（`ChildOf`）找第一個互動元素，歸到它的根（`acceptsInput` 假的根不收），位置用 `ToViewportPixels` 換到那個根上一次畫的視區；按下的是滑桿、picking 跑完仍被按著（`IsPressed`）就 `Capture`（之後的移動在框外也只給它）；主鍵的 `PointerReleased` 落在上一幀被按著的滑桿上時，當成它最後一次移動（`UiPointerFrames` 記著上一幀被按著的滑桿）；`DragEnded{cancelled}` 記成「拖被取消」；主鍵按下但沒按在某個根的互動元素上，對那個根是「按在別處」。結果放在 `world_ui` 自己的 Resource `UiPointerFrames`（兩個 System 之間傳、不公開；拆成兩個 System 是因為 Kernel 的 System 參數上限 16）。`UpdateUi`（`after` `CollectUiPointer`）：run condition `UiDataUsable`——外觀或指標預設不可用時不跑（沒畫出的根不收輸入）；`CollectUiPointer`、`LayoutUi` 用同一個判斷。每個已生成畫布的 `UiRoot`：取它的 `UiPointerFrame`（沒有事件的根拿只帶「按在別處、拖被取消」的那份），輸入換到相機的視區，呼叫 `InteractUiNodes`；編輯寫回焦點文字框的 `UiEditing`（`Inserts`／`Removes`，stage 結束時套用，compose stage 讀得到），動作寫成 `UiAction`。
4. `LayoutUi`（`PostUpdate`，`after` 相機的 `UpdateSet`）：外觀或指標預設不可用（`Usable()` 假）時每個根都不排、相機記成沒有（元素的 `UiComputedNode` 寫成 `shown = false`、`stack` 是空的；沒畫的元素不在版面裡，第 9 節的命中也不會打到它）。每個根的相機與視區、字型加進 `UiText`、`Ui::LayoutUiNodes`（上面的同一幀查詢）的結果——位置寫進各元素的 `UiComputedNode`（沒排進的寫成 `shown = false`），讀值寫進 `UiNodeReads`（列裡的元素讀它那一列的項目），排進的元素照繪製順序寫進 `UiRootState::stack`，被略過的寫進 `UiRootState::skipped`。讀值只解一次：量大小與繪製用同一份（Bevy 的 text measure 與 text draw 讀同一個 `Text`）。
5. `ComposeUi`（`PostUpdate`，`after` `LayoutUi`）：`LayoutUi` 沒給相機的根不畫（`shown = false`、繪製清單是空的；外觀沒讀好也走這裡，把關只有 `LayoutUi` 一處）。照 `UiRootState::stack` 讀元素實體畫（`ComposeUiNodes`；每個元素帶 picking 的 hover 與「被按著且指標在上面」，合一的畫布不帶 hover），畫完 `shown = !failure`（字形在這裡點陣化進圖集）；有文字框在編輯時寫 `TextInputRequest`（開、矩形），編輯結束時寫一次關。
   **沿用**：輸入都沒變的根，`LayoutUi` 保留 `stack`、`skipped` 與元素的 `UiComputedNode`、`UiNodeReads`，`ComposeUi` 保留繪製清單（UI-20）。以一個根為單位，任一項不同就整個根重算；上次用的輸入記在 `world_ui` 自己的 Resource `UiReuse`（不公開）。
   - 版面看：文件、畫布、binding 的值（不看改動戳記，每幀寫同樣的值也沿用）、視區大小、`UiText` 與它的 `FontRevision()`、元素的樹（`SyncUiNodesForLayout` 記下的改動戳記與 `Children` 的寫入編號）；上一幀沒畫出來或失敗的根一律重排。
   - 繪製另外看：外觀、焦點與它顯不顯示、按下的元素、指標停在根裡、有元素在編輯、上次畫了停留／按住／編輯中的元素、`stack` 裡的元素少了元件或 `UiNode` 被改寫。這個根這一幀重排了也重畫。
   - 相機、視區的位置與倍率、字型的加入、貼圖的查詢照樣每幀做。清單的列只在 binding 的值或樹變了才對齊。`acceptsInput` 假、也沒有編輯中欄位的根，`UpdateUi` 不呼叫 `InteractUiNodes`。
6. 錯誤：分兩種，**System 都不回錯誤**（回錯誤會讓 World 壞，O-11；這只是「這份文件或這個元素沒做成」，E2）。
   - 整份的失敗（文件驗證不過、畫布不在、視區不能用、背景色不在）：寫進 `UiRootState::failure`，那一份文件這一幀不畫。
   - 單一元素的失敗（它讀的 binding 沒給或型別不符、清單項目缺欄位、尺寸算出負值）：只略過那個元素與它的清單項目、子元素，寫進 `UiFrame::skipped`／`UiRootState::skipped`（元素 id、清單位置、`UiFailure`），其餘照畫。被略過的元素這一幀不參與命中、焦點（Tab 跳過它）、事件；正在編輯的欄位被略過時，編輯結束（同 binding 被改，UI-4）。和缺字型、缺圖只略過那一個元素（4.4 節）同一個標準。

7. `PickUiNodes`（picking 的 UI backend，Bevy `ui_picking`；掛在 `PickingOptions::schedule`／`stage` 的 `PickingBackendSet`，不在 `UiSet`；picking P3 宣告（冷庫 `docs/architecture/target/v2/picking-p3-declaration.zh-Hant.md`）第 4.1、4.3 節）：每個有位置的指標（`PointerLocations`），找 `acceptsInput`、`shown`、相機還在（有 `Camera` 元件）、相機的 `CameraTarget`（沒掛＝目標 0）等於指標的 render target 的根；位置用 `ToViewportPixels` 換到視區，從 `stack` 的最後一個往前，框（扣掉圓角外側，v9）與裁切框都含這一點（半開區間）就命中。同一台相機、同一個 `order` 的根是一組（`(order, entity)` 大的畫在上面、排在前面），depth 是名次（0、1、2…，跨根接著數），每組寫一份 `PointerHits{order = {相機的 order, 1, 根的 order}}`；`HitData::camera` 是根的相機，`position` 是相對元素框的正規化座標（左上 (-0.5, -0.5)、右下 (0.5, 0.5)，Bevy）。報全部命中，不看 `Pickable`、不排序（擋住只在 `StepPicking` 一處）。讀的是上一次 `LayoutUi` 寫的版面與 `stack`（玩家看到的那一幀；這一幀改的 binding 下一幀才算）。和 `world_ui` 的先後：和輸入同 stage（預設）時排在 `SyncUiNodes` 之後（這一幀重生的元素不會被報成已經不在的實體）、`UpdateUi` 之前（它重寫根的相機與視區）；只和繪製同 stage 時排在 `ComposeUi` 之後（讀這一幀剛畫的）；都不同時不加（這時 `stack`、`UiComputedNode` 仍是上一次排的，相機與視區則可能是 `UpdateUi` 這一幀寫的：只在換相機時不同）。不另查視區：裁切從設計畫布起算，`fit` 與 `expand` 的畫布都不超出視區，視區外的點不在任何裁切框裡（宣告第 4.3 節第 2 點的檢查因此沒有寫，dev_log 記這個偏離；加了讓畫布超出視區的 `scale_mode` 時要把檢查加回來；`expand` 不超出，由 `[ui-expand-pick]` 守）。`SyncUiNodes` 生成元素時照 `pickable` 掛 `Pickable`（上面的表）。

`TextInputRequest` 兩個寫者（`world_ui`、ImGui）：照 IN-4，後跑的贏、作者排。`world_ui` 只在自己的意思改變時寫，不每幀蓋掉。

### 4.7 `ui_render`

- `ExtractUi`（extract schedule）：讀來源的 `UiRoot`＋`UiRootState`，抽成 `ExtractedUiRoots`（每份：相機實體、order、繪製清單的複本）；讀來源的 `UiText`（`ExtractRes`），照 `ChangesSince(上次的 revision)` 把圖集的變更寫成 `RenderTextures` 的 `Create`／`Update`（Alpha8 → RGBA：白色、alpha＝覆蓋率，`Nearest`）；圖片元素經 `RenderImages`（同 `sprite_render`）。
- `QueueUiPasses`（`PostUpdate`，在 `sprite_render`、`mesh_render` 的 `Update` 之後）：每台抽出的相機，把畫到它的 UI 照 `(order, entity)` 排好、做成一個 `Pass2D`（`viewport`＝相機的視區，`view`＝視區自己的像素），放進那台相機的 `CameraPasses` 槽的最後；`camera_render` 合成時就在那台相機的世界畫面之上。
- 圖集的身分：`UiText::Id()`（每個 `UiText` 不同、移動時跟著走）。換了一個 `UiText`（例：來源 World 被換掉，O-8，渲染 World 不重建）時，`ExtractUi` 放掉舊頁、整個重傳新的圖集，不拿舊的 revision 去讀新的圖集。
- 顏色：`UiColor` 是線性的（照 master，從 sRGB 的十六進位解出），寫進 `Vertex2D` 時編回 sRGB 的位元組（2D pass 照存的位元組混合，`render.zh-Hant.md` 第 2 節）。**和 master 的差**：master 在線性空間混合半透明，GYO2 的 2D pass 在 sRGB 位元組上混合（同 Dear ImGui），半透明的顏色會略有不同。
- 裁切：每個基本形的 `clip` 交給 `Draw2D::clip`；同一個貼圖、同一個裁切的連續基本形合成一個 draw。
- 框（`UiBoxDraw`）與 9-slice（v9，`UiShapes.cpp`）：在 CPU 變成三角形，`render` 與 shader 不動（同 Godot 的 `StyleBoxFlat`）。直邊在整數像素上；弧線切成直線（誤差不超過 0.1 px），沿線 1 px 由實到透明、內外各半；底在弧線處伸到邊框下約半個像素，不留縫。9-slice 的切邊超過圖、或角在元素裡放不下時，四個角照同一比例縮，畫出的切邊取整數像素、寫了的至少 1 px。

### 4.8 外觀（`UiAppearance`，宣告第 3.9 節）

文件沒寫的外觀不寫在程式裡，從資料來（UI-11；規則 `v8-arch-gyo2-1210-defaults-in-data-all-modules`）。型別 `UiAppearance`（`engine/ui/UiAppearance.hpp`）**沒有預設值**，只有「從資料填」一條路。

- **資料契約 `gyo.ui_appearance` 版本 1**：

  | 節 | 欄位 | Engine 的值 | 範圍 |
  |---|---|---|---|
  | `text_field` | `caret_width`、`composition_underline` | 0.08、0.06（像素／em） | ≥ 0 |
  | | `selection_alpha` | 0.35（× 文字的 alpha） | 0～1 |
  | | `inset` | 0.04（× 寬，左右各一） | 0～1 |
  | | `placeholder_alpha` | 0.6（沒寫 `placeholder_color` 時，× 文字色的 alpha） | 0～1 |
  | `text` | `color` | `#FFFFFF`（沒寫 `text_color` 時） | `#RRGGBB[AA]` |
  | | `ellipsis`、`ellipsis_fallback` | 「…」、「...」（字型缺前者的字形時用後者，都缺就只截） | 字串 |
  | `image` | `tint` | `#FFFFFF`（沒寫 `tint` 時） | `#RRGGBB[AA]` |
  | `slider` | `label`、`track` | 框的 [0.04, 0.08, 0.92, 0.48]、[0.04, 0.72, 0.92, 0.10] | 每個 0～1 |
  | | `track_min_height`、`thumb_min_width` | 2、6（像素） | ≥ 0 |
  | | `thumb_width`、`thumb_height` | 0.14（× 高）、3（× 軌道高；滑塊置中在軌道上） | ≥ 0 |

  不搬的（宣告第 3.9 節）：游標與底線「至少 1 像素」、置中的 0.5（演算法內部常數）；reader 給的結構性預設（換掉就是換 `gyo.ui`）。
- **讀法**：解析一次、再套用。`ParseUiAppearance(json, source)` → `UiAppearancePatch`（寫了哪些欄位與它們的值）；`ApplyUiAppearance(base, patch)` 把寫了的欄位換掉、其餘照 `base`（作者那份）；`CompleteUiAppearance(patch)` 要每個欄位都寫（Engine 那份，錯誤指到第一個沒寫的欄位）。錯誤回 `UiFailure`，`source` 是檔、`jsonPointer` 指到欄位：不是 JSON（帶 parser 的 detail）、別的 schema／版本、不認得的節或欄位、型別不對、超出範圍、字串裡有控制字元（換行會被排成硬換行）、Engine 那份缺欄位。欄位只有一張表（`UiAppearance.cpp` 的 `kFields`），讀、套用、寫齊的檢查、範圍都從它來。
- **Engine 那份**：`engine/modules/world_ui/data/ui_appearance.defaults.json`，建置時嵌入（同 `world_performance_overlay` 的文件）。`world_ui` 建 World 時解析並補齊，不成是程式的錯（斷言）。
- **作者那份**：資產類型 `ui_appearance`、格式 `json`，`ui` 的 `UiAppearanceLoader`（產品給 `UiOptions::appearance` 時自己登記，同 `UiDocumentLoader`）。loader 解析成 patch 留著（錯誤的 detail 帶資產 id、路徑、欄位與 parser 的 detail）；`LoadUiAppearance` 把它套在 Engine 那份上，不再讀第二次。**沒讀好或讀失敗時不畫任何根、不排版、也不收輸入，不先用 Engine 的值畫**（不退回，UI-11）。重載失敗時用之前讀好的外觀、回報原因（第 4.6 節的 System 0）。
- **用的地方**：`ComposeUiNodes`（文件沒寫的文字色與圖片 tint、游標、底線、選取、placeholder、slider 的幾何、省略號的排字）、`InteractUiNodes`（文字框的內縮：繪製與點擊放游標同一個值），都收 `UiAppearance` 當參數，不自己讀檔。版面（`LayoutUiNodes`、`ResolveUiNodeReads`）不收：外觀不移動任何框，讀值把沒寫的顏色留成「沒寫」（審查處置，dev_log B5）。執行中改 `UiAppearance` Resource，下一幀用新值（遊戲的設定選單）。
- 範圍：整個 World 一份（同 Godot 的專案主題）；逐根、逐元素的外觀見 UI-RC4。

### 4.9 指標的預設（`UiPointerDefaults`，picking P4）

文件沒寫的兩個指標欄位，值從資料來（同第 4.8 節；規則 `v8-arch-gyo2-1210-defaults-in-data-all-modules`）。型別 `UiPointerDefaults`（`engine/ui/UiPointerDefaults.hpp`）沒有預設值。

- **資料契約 `gyo.ui_pointer` 版本 1**：`hover_moves_focus`（布林；Engine 的值 `false`：一般畫面指標移動不搬焦點）、`activate_on`（`"press"`／`"release"`；Engine 的值 `"release"`：按下與放開在同一個按鈕上才觸發，同 Bevy 的 `Activate`、Godot 的 `ACTION_MODE_BUTTON_RELEASE`）。
- 讀法、Engine 那份（`engine/modules/world_ui/data/ui_pointer.defaults.json`，建置時用 `gyo_embed_text` 嵌入）、作者那份（資產類型 `ui_pointer`、`UiPointerDefaultsLoader`、`UiOptions::pointerDefaults`）、沒讀好時不排版也不收輸入、不退回、重載：都同第 4.8 節（同一個模板）。欄位只有一張表（`UiPointerDefaults.cpp` 的 `kFields`）。
- **用的地方**：`CollectUiPointer` 把它放進每個根的 `UiPointerFrame`（canvas 寫了 `hover_moves_focus` 用 canvas 的，按鈕寫了 `activate_on` 用按鈕的），`ComposeUi` 用它決定畫不畫 hover。執行中改 `UiPointerDefaults` 下一幀生效。

## 5. Design Invariants

| # | 條文 | 守的方式 |
|---|---|---|
| UI-1 | `ui` 不依賴 `render`、`input`、`window`、`picking`、任何 Plugin 與 SDL；`world_ui` 不依賴 `render`（依賴 `world_picking`：它是 picking 的 UI backend）；`ui_render` 不依賴 `input`、`window` | 連結的期待（`ExpectLinks`）、`naming`／`os` 守衛 |
| UI-2 | `gyo.ui` v1、v2 的文件讀出寫回、再讀出的值相同；master 的 golden 文件照讀 | 資料契約測試 |
| UI-3 | 驗證不過的文件不生成元素實體（`SyncUiNodes` 先驗證）；版面、互動、繪製的錯誤回 `UiFailure`，不斷言、不讓 World 壞 | 測試 |
| UI-4 | 編輯中的文字只活到送出、取消、失焦、或它的 binding 被改（master DI 4） | 測試 |
| UI-5 | 組字只畫、不進文字，確定才進（master DI 6）；Enter 在組字中不送出（組字由輸入法吃掉 Enter，`sdl_window` 不把它當 `KeyboardInput` 送；`world_ui` 這一側：有組字時的 Enter 不算確定） | 測試 |
| UI-6 | 哪個鍵是什麼操作是 `MapUiInput` 的預設、可關（master DI 7 的「產品的對應」→ 預設＋可換） | 測試 |
| UI-7 | 渲染 World 只讀：`ui_render` 不寫來源的任何東西，圖集只讀 `ChangesSince` | Kernel 的 `Extract<Read<…>>`（DI-KS 13）；`UiRootState` 只有值（元素實體的 id、繪製清單），const 會傳下去 |
| UI-8 | 畫布的每個元素（含清單的每一列與樣板展開的元素）在它顯示期間是一個實體，`ChildOf` 照文件的父子；`Children` 的順序是文件順序（清單：項目容器在前、列照列號）；根是 `UiRoot` 的實體（PR-1） | 測試 `[ui-nodes-tree]`、`[ui-nodes-list]` |
| UI-9 | 換文件、換畫布、拿掉 `UiRoot`：舊的元素實體全部消失、照新的重生；作者掛在舊實體上的元件不保留（PR-1）。同一張畫布換文件時焦點照元素 id 接回（不在了給預設），正在編輯的欄位仍是文字框、它的 binding 還是編輯開始時的值就接回編輯；換畫布時焦點照 `default_focus`（PR-2） | 測試 `[ui-nodes-reload]`、`[ui-reload-focus]`、`[ui-reload-edit]`、`[ui-reload-edit-binding-changed]` |
| UI-10 | 同一幀的版面查詢和 layout System 在同一棵元素實體樹、同一份 binding 上結果相同（同一個函式）；查詢只排已經生成的元素，清單在 `Update` 變長時新的列下一次生成後才在查詢裡（PR-1） | 測試 `[ui-layout-query]`、`[ui-layout-query-rows]` |
| UI-11 | 外觀的預設值（第 4.8 節的表）只從資料來：Engine 的預設資料檔寫齊、作者那份逐欄覆蓋；作者那份有錯時回報錯誤、不退回 Engine 的值（PR-2） | 測試 `[ui-appearance]`；程式碼不寫這些數字由設計審查看，不加掃描守衛 |
| UI-12 | UI 的命中（`PickUiNodes`）：只報 `acceptsInput`、上一次畫出來（`shown`）、相機還在的根；指標要在那台相機的 render target 上，換到視區後在元素的框與裁切框裡（半開區間），元素是上一次版面排進的（`stack`）。同一台相機、同一個 `order` 的根是一組，畫在上面的元素 depth 小（picking P3）。互動（`CollectUiPointer`）也用這份命中（P4） | 測試 `[ui-pick-*]`、`[ui-viewport-pixels]` |
| UI-13 | v5 的 `pickable: false` 讓元素和它所有的子孫（含之後長出來的列）掛 `Pickable{blocksLower = false, hoverable = false}`；沒寫的元素不掛（收、擋）；v1～v4 寫了是 `UnsupportedVersion`（picking P3） | 測試 `[ui-pick-pickable]`、`[ui-v5-pickable]` |
| UI-14 | 指標互動只走 picking：按鈕、滑桿、文字框、焦點只從 picking 的事件得知指標（沿 `target` 往上第一個這一幀排進版面的互動元素）；`UiInput` 沒有指標；picking 不跑時（`PickingSwitch` 關、設定沒讀好）UI 只有鍵盤。同一個根裡非互動元素也擋（`pickable` 決定）。被按著讀 picking 的 `IsPressed`。按鈕在 `activate_on` 觸發（沒寫時讀第 4.9 節）：`release` 要按下與放開在同一個元素、中間沒有拖，`press` 在按下。按下給焦點並藏焦點框（合一的畫布不藏）；焦點鍵與換畫布顯示焦點框。指標移動不給焦點，除非畫布合一（`hover_moves_focus`），那時只在 `PointerMoved` 搬、編輯中不搬。拖時的取消（picking 的 `CancelDrag`）不是畫布或編輯的取消（P4） | 測試 `[ui-press-*]`、`[ui-activate-on-press]`、`[ui-hover-*]`、`[ui-slider-capture]`、`[ui-slider-release-move]`、`[ui-world-press-other-root]`、`[ui-esc-drag]`、`[ui-pointer-*]`、`[ui-slider-zero-width]`、`[ui-hover-moves-focus-press]` |
| UI-15 | v6：`background.hovered`、button 的 `activate_on`、canvas 的 `hover_moves_focus`，寫了才寫回；v1～v5 寫了是 `UnsupportedVersion`（指到該欄位）；`activate_on` 只收 `press`／`release`、只在 button；`hovered` 的名字要在 `colors`。沒寫時 `hovered` 退回 `normal`，另兩個讀 `ui_pointer` 預設資料（Engine 那份寫齊、作者逐欄覆蓋、讀不了不退回，同 UI-11）（P4） | 測試 `[ui-v6-*]`、`[ui-pointer-defaults]` |
| UI-16 | v7 的 `scale_mode: expand`：倍率和 `fit` 相同，畫布從視區左上角延伸到視區的四邊、兩軸都不小於設計尺寸；命中、裁切、輸入法的矩形跟著畫出的位置，視區改變的下一幀就照新的排、元素不重生。v1～v6 寫了是 `UnsupportedVersion`；其他的值是 `ValidationFailed`，訊息列出可用的值 | 測試 `[ui-expand-*]`、`[ui-v7-*]`、`[ui-canvas-point]` |
| UI-17 | v8：顏色屬性的來源三選一（具名色、`select`、值來源），layout 一次解析，畫、互動、同一幀的查詢都用同一份結果；值來源只讀宣告為 `color` 的 binding 或清單欄位，`color` 不當 `select` 的鍵、不當數值與布林，驗證與執行期都檢查；顏色與文字的 `select` 可依這一列的 `boolean` 清單欄位挑；v1～v7 寫了 v8 的寫法是 `UnsupportedVersion`，原本寫成名字的欄位寫名字時寫回仍是名字 | 測試 `[ui-v8-*]` |
| UI-18 | v9 的框（`radius`、`border`）與 `slice` 畫在元素的矩形裡，不影響排版；外邊與邊框寬度是整數像素，寫了大於 0 的邊框，元素放得下時在任何倍率下至少 1 px、同寬的邊畫出來同寬；沒寫的元素畫法不變。命中照畫出來的圓角，裁切仍是矩形。v1～v8 寫了 v9 的欄位是 `UnsupportedVersion` | 測試 `[ui-v9-*]`、`[ui-frame-*]`、`[ui-slice*]`、`[ui-slider-value]`、`[gp-ui-*]` |
| UI-19 | v10 的錨點可以讀值來源：超出 [0,1] 的值夾回來、`anchor_max` 不小於 `anchor_min`，都不是失敗；非有限值只略過那個元素。依內容決定大小的軸，不計入在那一軸讀錨點的子元素。沒寫的元素排法不變；v1～v9 寫了是 `UnsupportedVersion` | 測試 `[ui-v10-*]`、`[ui-anchor-*]` |
| UI-20 | `UiComputedNode`、`UiNodeReads`、`UiRootState` 只有 `world_ui` 寫，元素的樹也沒有在 `SyncUiNodesForLayout` 與 `LayoutUi` 之間被改時，除了只差 `0` 與 `-0` 的 binding 值，沿用的一幀，`UiRootState` 的繪製清單與 `skipped`、每個元素的 `UiComputedNode` 與 `UiNodeReads`，和重算的結果相同 | 測試 `[ui-reuse-*]` |
| UI-21 | v11 的圖片可以讀值來源（`string`），讀到的就是素材 id，換了 id，那一幀就改用新的（已載好就畫；還沒載好，那張先不畫）；空字串不畫、不要素材、不是失敗，排版不變。一張圖不是寫死就是讀來的，不會兩者都有。v1～v10 寫了是 `UnsupportedVersion` | 測試 `[ui-v11-*]`、`[ui-image-*]` |

## Replacement Criteria

- **UI-RC1**（節點模型）：〔`v8-research-ui-node-model`〕元素是實體（第 3.1 節）。出現上千列、只需要選取的清單（Godot `ItemList` 的情境，`scene/gui/item_list.h:124`），或熱重載要保留作者掛在元素上的東西的點名需求時，重比「清單項目不做成實體」與「比對差異的重載」（後者先過 Kernel RC 27）。
- **UI-RC3**（根之間的輸入）：〔P4 改〕指標的遮擋已照 picking 做（畫在上面的根擋住下層，`pickable: false` 穿過）。剩「只有一個鍵盤焦點」：出現點名需求時照 Bevy 的 `InputFocus` 加。
- **UI-RC4**（外觀）：〔2026-12-10 改，規則 `v8-arch-gyo2-1210-defaults-in-data-all-modules`〕游標寬、組字底線粗、選取的透明度、文字框的內縮、slider 的幾何、`gyo.ui` 沒寫時的文字顏色／圖片 tint／placeholder 透明度、省略號，放在 Engine 的預設資料檔 `world_ui/data/ui_appearance.defaults.json`（建置時嵌入）；作者用 `UiOptions::appearance` 給自己的資產 id，逐欄覆蓋整個 World 的外觀（同 Godot 的專案主題 `gui/theme/custom`，`scene/theme/theme_db.cpp:57`）。實作在 UI 節點實體的宣告（冷庫 `docs/architecture/target/v2/ui-node-entities-declaration.zh-Hant.md`）第 3.9 節（B4，第 4.8 節）。換的條件：出現同一個 World 裡要每個根或每個元素用不同外觀的點名需求（例：同一畫面兩種游標）時，照 Godot 逐節點的 `theme` 往上找（`scene/theme/theme_owner.cpp:130`）或 Bevy 逐實體的 `TextCursorStyle`（`bevy_text/src/cursor.rs:14`）重比逐根／逐元素的覆蓋。
- **UI-RC2**（排字快取）：一幀的排字時間超過幀預算的 10%（量了才算）時，改成以元素為鍵的保留式快取。

## 6. 測試、突變

### 6.1 測試（`tests/common/ui/`，標籤 `cpu`）

| ctest | 內容 |
|---|---|
| `ui.contract` | master 的 golden 文件（v1、v2）與 `golden_v4`、`golden_v5`、`golden_v6`、`golden_v7`、`golden_v8`、`golden_v9`、`golden_v10`、`golden_v11` 讀、寫、再讀相同，v1～v3 寫了 v4 的鍵、v1～v4 寫了 `pickable`、v1～v5 寫了 v6 的欄位、v6 寫了 `expand`、v7 寫了 v8 的顏色寫法、v8 寫了 v9 的欄位、v9 寫了 v10 的錨點來源、v10 寫了 v11 的圖片來源被拒（指到該欄位），顏色只讀 `color`、`color` 不當鍵與數值、preview 的顏色在 [0,1]，`document_v1` 的寫出和 master 凍結的輸出逐位元組相同，`golden_v1` 只差指數的寫法；每條驗證規則的反例與 JSON Pointer；`pvp_lobby.json` 讀得進來 |
| `ui.runtime` | 焦點（Tab、Shift+Tab、指標、`default_focus`）、button、slider（指標拖曳、鍵盤調整、量化）、`fixed_step_list`、`cancel_action`、binding 錯誤；`visible`（不畫、不命中、Tab 跳過、編輯結束、不進 `skipped`、焦點留著且隱藏時確定鍵無效）、`position` 讀 binding 與 item_field（非有限值進 `skipped`）；`expand` 的倍率與大小（16:10、21:9、直向；設計形狀的視區和 `fit` 相同）、四角與拉滿的元素貼邊；`ToCanvasPoint`、`CanvasFitOf`；框（`FrameTests.cpp`，`PassPicture.hpp` 照 GPU 的規則在 CPU 上填像素）：224 個位置、五種視窗大小下四邊同寬且至少 1 px、蓋到的像素和同位置的 panel 相同，放不下時的縮法，狀態與 binding 的邊框色，`show_value` |
| `ui.text_field` | 插入、退格、刪除、移動、全選、`max_length`、過濾函式、組字只畫不進、確定、送出、取消、binding 被改時丟棄、點擊放游標；動作帶元素實體；熱重載時焦點與編輯照 id 接回（binding 改了丟棄；`Update` 裡的 System 換文件時，排版前的那次同步也丟棄、這一幀不畫） |
| `ui.layout` | anchor／pivot／`fit`、裁切、對齊、字形的精確位置（真的字型）；`UiText` 的 fallback 字型（`GyoTextTestLatin` 加 `GyoTextTestKana`、BIZ UDPGothic 子集：缺的字取第一個有它的 fallback、加了之後重排用到新的、先交出的排版不變）；`text_overflow` 的截斷、省略號與退路、每行各自截、重新排一次（BIZ UDPGothic 子集、`GyoTextTestKana`、`GyoTextTestLatin` 的字距、有 U+2026 的 `GyoTextTestEllipsis`）；換行、換行＋省略號、`fit_content` 與上下限、負寬與極大寬、倍率 1.01～3.99 下內容大小的框不誤截（`WrapBindingTests.cpp`）；錨點讀 binding 與 item_field：四個值、夾回範圍、順序、非有限值進 `skipped`、`fit_content` 的父不計入（`AnchorSourceTests.cpp`） |
| `ui.world` | `world_ui`：輸入 `Message` → `UiAction`；`TextInputRequest` 的開關與矩形；`expand` 的畫布跟著視窗改變形狀，編輯與輸入法的矩形接續；文件素材與字型經 `world_asset`；錯誤寫進 `UiRootState`、World 不壞 |
| `ui.render` | `ui_render`：繪製清單 → `Pass2D`（頂點、顏色、裁切、貼圖）；圖集變更 → `RenderTextures`；多台相機、預設相機；圓角框的每個像素和理想形狀比（9 種邊框 × 12 種圓角）；9-slice 的位置與 uv；200 個圓角框的 CPU 時間（只印出） |
| `ui.lobby` | 第 2.1 節 U8：大廳的整條路 |
| `ui.appearance` | 外觀（第 4.8 節）：Engine 那份寫齊且等於搬之前的值、缺任一欄位被拒；作者那份只換寫了的欄位（直接讀與經 `world_asset`）；錯誤指到檔與欄位、經 World 時不畫也不退回；作者那份沒讀好前不畫、不排版、不收輸入；重載套用、重載失敗時留著舊的並回報、之後成功就清掉；字串的控制字元與不是 JSON（帶 parser 的 detail）被拒；執行中改 `UiAppearance` 下一幀生效；輸入與繪製同 stage 時這一幀的按下畫在這一幀（`ui_world:` 那一案）。省略號用外觀的那一案在 `ui.layout` |
| `ui.nodes` | 元素實體：照文件順序掛在父下、清單容器在前、驗證不過不生成、列在尾端加減且第 i 列是同一個實體、列讀自己的項目、換文件／換畫布／不再是根時重生或消失、作者元件不留 |
| `ui.picking` | UI backend（`UiPickingTests.cpp`，`world_ui`＋`world_picking`，測試寫 `PointerInput`、讀 `PointerHits` 與 `PickingMessage`）：`ToViewportPixels`；命中的組、順序、depth、`HitData`；`scaleFactor` 與視區原點的換算、視區外不命中；`expand` 的畫布到視區的邊都命中；別的 render target；裁切；沒畫的不命中（`visible` 假、根沒有相機、相機被 despawn、外觀沒讀好）；`acceptsInput` 假的根不命中也不擋；兩個根的組與同 `order` 的先後；清單的列（hover、拖放的目標是列的元素）；`pickable: false` 的掛法與 hover 穿過、長出來的列；上一次畫的版面與相機（兩幀之間換相機）；picking 在繪製 stage 時讀這一幀畫的；重生那一幀不報已經不在的實體 |
| `ui.pointer` | 指標經 picking（`UiPointerTests.cpp`，`world_ui`＋`world_picking`，測試寫 `PointerInput`）：按下不觸發、放開在同一個按鈕上觸發、移出或拖過門檻不觸發、放開在別處或離開視窗後不卡在按下；`activate_on: press`；hover 的顏色、按著時的按下色；按下給焦點並藏焦點框、焦點鍵與換畫布顯示；合一畫布的焦點只在移動時搬、版面移動不搬、編輯中不搬；`ui_pointer` 的 Engine 那份寫齊、作者那份只換寫了的、壞了不收輸入且修好後不補送、執行中改；子元素上的點擊給按鈕；滑桿抓住、同一幀按下放開不留抓住、放開那一幀的移動算數、沒按著的滑桿放開不動；拖時 Esc；按在空白處結束編輯；這一幀藏起的不收；寬 0 的滑桿不失敗；面板擋住按鈕、`pickable: false` 穿過。根之間的遮擋、鍵盤給每個收輸入的根、按在別的根結束編輯在 `ui.world`（`[ui-pointer-occlusion]`、`[ui-world-keys-every-root]`、`[ui-world-press-other-root]`） |
| `ui.reuse` | UI-20（`ReuseTests.cpp`）：兩個 World 做同樣的操作，一個每幀被迫重算，每幀逐欄比；繪製清單尾端的記號分辨有沒有沿用。第 4.6 節列的每一項輸入各改一次；不收輸入的根 |
| `ui.text_cache` | `UiText` 的快取（獨立的執行檔，數記憶體配置）：隔幾幀再要不重排、有上限、從最久沒用的丟、這一幀用過的不丟 |

版面與繪製的測試（`ui.layout`、`ui.runtime` 的純繪製案、master 的逐位元 golden）PR-1 起、互動與文字框的測試 PR-2 起經小 World 跑（`UiWorldSupport.hpp`：`world_ui` 的全部 System；關掉預設的輸入對應，測試每幀寫 `UiInput` 與滑鼠的 `PointerInput`（P4；點擊是按下、放開兩幀）；建構時先跑一幀，相機的視區才算出）；`[ui-layout-query]` 驗同一幀查詢＝layout System 寫進 `UiComputedNode` 的。

測試用字型：`tests/common/text/` 已有的字型（T 批放的）。

### 6.2 突變（`docs/architecture/target/v2/scripts/ui_mutations.json`）

只對寫明的契約與行為下突變（「誤用」不加守衛）：焦點的前後與繞圈、slider 的量化、`max_length`、組字不進文字、Enter 在組字中不送出、binding 被改時丟棄、預設相機的 `(order, entity)`、指標換算的 `scaleFactor`、`TextInputRequest` 換回邏輯像素、sRGB 編碼、UI pass 排在相機槽的最後、圖集只上傳變更、codec 的版本檢查與欄位、驗證規則各一條。

`text_overflow`（`v8-arch-gyo2-ui-text-overrun`）的突變 `ui-overflow-*` 16 條：省略號、截到最多、重新排一次、有 `…` 時先用 `…`、`...` 退路、`.notdef` 不算有、硬換行留著、用元素自己的寬、預設 `clip`、版本（兩條：版本檢查、寫了 `clip` 也擋）、寫回（兩條：寫了的寫回、沒寫的不寫）、不認得的值、`text_field` 不收、slider 標籤讓出數值的寬；效能 overlay 的行用省略號是 `po-line-clipped`（`performance_overlay_mutations.json`）。除了 `ui-overflow-written-dropped`（寫了的寫回），這些突變已於 #674 刪除。

版本 4（`v8-arch-gyo2-ui-wrap-binding`）的突變 22 條：顯示（三條：false 照畫、只藏自己、隱藏進 `skipped`）、位置（兩條：不讀、兩軸讀反）、換行（三條：不給框寬、快取鍵不含寬、最後一條放得下的行沒有省略號）、版本與寫回（兩條：v3 讀 `line_break`、沒寫的寫成 `no_wrap`）、依內容決定大小（七條：不看 `fit_content`、不夾 max、不夾 min、不照 pivot 長、撐滿的子的邊距符號、隱藏的子也算、高不用定好的寬換行），審查後加的五條（「放得下」用 float 直接比、負尺寸的子元素算進內容量、寫了 `[false, false]` 不寫回、在負寬下量高、換行寬不夾上限）。改程式後 `find` 對不上的既有 9 條照原意改寫到新程式上（`ui-text-not-scaled`、`ui-master-layout-pivot`、`ui-skip-*` 四條、`ui-overflow-ellipsis-dropped`、`ui-overflow-cut-short`、`ui-overflow-not-shaped-again`）。

PR-1（`v8-arch-gyo2-ui-node-entities` B1＋B2）的突變 12 條：元素實體（五條：列不在尾端減、驗證不過也生成、不再是根時留著、換畫布不重生、重生時舊的留著）、版面與繪製（五條：沒排進的留著舊的 `UiComputedNode`、不照繪製順序畫、同一幀查詢排出超過長度的列、`skipped` 不先清、讀值沒寫進 `UiNodeReads`）；審查處置後加兩條（繪製順序清單不先清、拿掉根後再加回時留著舊的生成記錄）；排版走訪改成泛型後 `find` 對不上的既有 8 條照原意改寫（`ui-skip-ends-walk`、`ui-skip-untold`、`ui-world-skipped-unwritten`、`ui-visible-self-only`、`ui-visible-skipped`、`ui-fit-hidden-child-counted`、`ui-fit-negative-child-held`、`ui-fit-height-at-negative-width`）。

PR-2（`v8-arch-gyo2-ui-node-entities` B3～B5）的突變 15 條：B3 四條（熱重載不接回焦點、不接回編輯、binding 改了仍接回編輯、`UiAction::node` 給根）；B4 五條（Engine 那份缺欄位也通過、作者那份整份換掉、錯誤時退回 Engine、選取的 alpha 不用外觀、省略號寫死；「沒讀好也畫」在 B5 把關收成 `LayoutUi` 一處後併進下面的「沒讀好也排版」）；B5 審查處置六條（沒讀好也收輸入、沒讀好也排版與畫、重載不套用、重載失敗不回報、字串收控制字元、不是 JSON 時丟掉 detail）。「同 stage 時排版在互動之前」拿掉順序邊的突變是等價的（Kernel 的 Plan 照登記順序排沒有邊的 System，`UpdateUi` 先登記），不放進目錄；邊照留（寫明的契約，不靠登記順序），測試 `[ui-world-one-stage]` 照留。改程式後 `find` 對不上的既有條目照原意改寫：B3 的 `ui-press-caret-end`、`ui-skip-ends-walk`；B4 的 `ui-text-color-default-black`、`ui-placeholder-default-opaque`、`ui-image-tint-default-black`、`ui-overflow-fallback-dropped`、`ui-overflow-full-stops-first`、`ui-overflow-clip-width`；B5 的 `ui-skip-ends-walk`、`ui-text-color-default-black`、`ui-image-tint-default-black`（改到繪製）、`ui-layout-skipped-kept`、`ui-layout-stack-kept`、`ui-appearance-engine-missing-passes`、`ui-appearance-author-replaces-whole`（改到 patch 的補齊與套用）。B3 搬走的預覽那一案，`ui-preview-absent-filled` 的 `target`／`cases` 跟著改到 `gyo_ui_tests`；B4 改了 `FieldTextBounds` 的參數，`ui-edit-area-inset` 的 `replace` 跟著改。合併前整份目錄重跑（D184），結果在 dev_log B5。

picking P3（`v8-arch-gyo2-picking-p3`）的突變 16 條：換算（`ui-viewport-no-offset`；backend 不換算 `ui-pick-not-converted`）、根的條件（不比 render target、相機被 despawn 也報、不看 `acceptsInput`、不看 `shown`）、裁切、排程（不排在 `UpdateUi` 之前）、組與順序（depth 反了、`within` 不寫根的 order、`layer` 寫 0、同 order 不照 entity）、`pickable`（子孫不掛、長出來的列不掛、v4 也收、不寫回）。既有的 `ui-pointer-not-scaled` 的 `find` 搬到 `ToViewportPixels`。宣告列的「不查視區」沒有放：檢查沒有寫（第 4.6 節的 `PickUiNodes`）；`[ui-pick-viewport]` 用畫布外的元素守「裁切代替視區」。「`shown` 假而 `stack` 不空」在正常路徑上只發生在 `AddFonts` 加字型失敗（`FontData::FromBytes` 已用兩個 adapter 檢查過，剩記憶體不足），測試在兩幀之間直接把 `shown` 設成假來造。排程的另兩條邊（`SyncUiNodes` 之後、`ComposeUi` 之後）拿掉時 Kernel 照登記順序排出同樣的先後，突變是等價的，不放（同 PR-2 的先例）；繪製 stage 那一支由 `[ui-pick-compose-stage]` 測行為。


picking P4（`v8-arch-gyo2-picking-p4`）的突變 34 條：觸發（`activate_on` 的預設寫死、按鈕的不看）；焦點（按下不給、按下不藏、焦點鍵不顯示、換畫布不顯示）；合一畫布（不搬、用 `PointerWentOver` 搬、編輯中也搬、按下也藏焦點框）；收事件（只看 `target`、不查這一幀的版面、事件不分根）；滑桿（不抓住、同一幀放開也抓住、沒按著也跟、寬 0 照算、放開那一幀的移動不算、放開時不查上一幀有沒有按著）；拖時 Esc 也取消畫布；按在別處不結束編輯；外觀（不畫 hover、合一畫布也畫 hover、`hovered` 退回 `focused`、移出也畫按下、焦點框藏著也畫、編輯中不畫按下）；v6（三個欄位 v5 也收、`hovered` 不寫回）；`ui_pointer`（Engine 那份缺欄位也通過、作者那份整份換掉、沒讀好時也收輸入）。拿掉兩條等價的：`ui-skip-keeps-events`（沒讀好時不讀掉事件）——沒讀好時不排版、UI backend 沒有命中，沒有落在 UI 元素上的事件；`ui-update-before-picking`（拿掉 `after PickingHoverSet`）——`CollectUiPointer` 與 `StepPicking` 都寫 `PickingState`，Kernel 照登記序補邊（`Scheduler.cpp`），`world_ui` 依賴 `world_picking`、一定後登記，邊只寫明意圖。P3 的 `ui-pick-after-update-ui`（拿掉 UI backend 的 `before UpdateUi`）在 P4 之後也等價、拿掉：backend 在 `PickingBackendSet`、`CollectUiPointer` 在 `PickingHoverSet` 之後、`UpdateUi` 在 `CollectUiPointer` 之後，同一個 stage 時順序已經遞移成立（Linux 完整重跑與本機都存活）。第 0 步把 `ui-appearance-reload-ignored`、`ui-appearance-reload-failure-silent`、`ui-appearance-error-falls-back` 與 `world_picking` 的三條收進 `world_asset` 的 `author-overlay-*`（模板一處）。`ui-hit-closed-right` 的判定改在 `ContainsUiPoint` 的案（`[ui-half-open]`）。

`scale_mode` 的 `expand`（`v8-arch-gyo2-ui-expand`）的突變 6 條：畫布仍置中、延伸錯軸、版面仍從設計尺寸開始、v6 也收、寫出時固定是 `fit`、`ToCanvasPoint` 不乘 `scaleFactor`；效能 HUD 的文件改回 `fit` 的那一條在 `performance_overlay_mutations.json`（`po-document-fitted`）。這些突變已於 #674 刪除。

文件版本 8 的顏色（`v8-arch-gyo2-ui-runtime-color`）的突變 22 條（`ui-v8-*`，`guards` 是 UI-17）：版本閘五條（`color` 型別的 binding、`color` 的清單欄位、值來源、原本寫名字的欄位寫 `select`、以清單欄位 `select`）；型別兩條（值來源不比型別、`select` 的清單欄位不限 `boolean`）；寫回與 preview 五條（名字寫成物件、`color` 值寫成白、preview 不解碼、preview 與清單欄位的顏色超出 [0,1] 也通過）；解析與繪製七條（值來源畫成白、值來源與 `select` 不讀這一列、按鈕背景不解析、滑軌拿成滑塊的顏色、placeholder 的顏色不畫、文字讀 `color` 時什麼都不顯示）；文字以清單欄位 `select` 三條（驗證把鍵一律當 binding、繪製不讀這一列、寫回把 `item_field` 寫成 `binding`；版本閘與 `boolean` 和顏色共用 `ValidateCases`，由上面兩條守）。既有的 5 條（`ui-unwritten-written`、`ui-state-color-no-fallback`、`ui-hovered-fallback-focused`、`ui-editing-not-pressed`、`ui-v6-hovered-v5-accepted`）的 `find` 改到解析後的顏色上，突變與 `expect` 不變；`ui-color-name-empty-accepted` 改到驗證（reader 不再另擋空名字，第 4.1 節），`expect` 不變。

文件版本 9 的框（`v8-arch-gyo2-ui-frame`）的突變 8 條（`guards` 是 UI-18）：v8 收下 `border`、`radius` 不寫回、邊框沒有「至少 1 px」、外邊不取整、沒寫框的也走 `UiBoxDraw`、邊框顏色不看狀態、切線從整張圖算起、命中不看圓角。

文件版本 10 的錨點（`v8-arch-gyo2-ui-anchor-source`）與版本 11 的圖片（`v8-arch-gyo2-ui-image-source`）沒有加進目錄的突變：手寫的只跑一次，清單與結果不進 repo（`card-flow.zh-Hant.md` 第 4.3 節），逐條列在 PR 說明。

`UiText` 的 fallback 字型（`v8-arch-gyo2-tools-ui`）的突變 3 條：不試 fallback 字型（`ui-text-fallback-dropped`）、後加的排在前面（`ui-text-fallback-order-reversed`）、快取的鍵不含 fallback 的版本號（`ui-text-cache-key-no-fallbacks`）；鍵多了一欄，既有的 `ui-text-cache-key-no-max-width` 的 `find`／`replace` 照原意改寫。純粹審查後鍵的欄改成版本號，這兩條的 `find`／`replace` 跟著改寫，並加一條：同一個字型再加一次也加版本號（`ui-text-fallback-revision-unchanged`，`[ui-text-fallback-cache-kept]`：快取的排版照舊被拿到）。「自己的字型在清單裡時不重複」拿掉時行為相同（重複的字型不會被選到第二次），是等價的，不放。

## 7. 判定

- 大廳的情境測試在本機 `ctest -L "cpu|gpu"` 與 L1 三平台都過。
- 新突變全部 killed（存活的要分「契約要補／誤用不補」，照 classify-gaps 的分法寫進報告）。

## 7.1 設計審查（Opus／high；作者與審查者同為 Opus：Fable 暫停）

blocker 0、should 5、nit 8。報告在主 checkout `build/evidence/gyo2-sdl-u/design-review.md`。處置：

| # | 指摘 | 處置 |
|---|---|---|
| S1 | `UiRootState::runtime` 用 `shared_ptr`，Extract 拿到 const 也能改 runtime（UI-7 守不住） | 改成 `std::optional<UiRuntime>` |
| S2 | 組字游標的單位漏出 adapter | 主會話判改成位元組；另一個小 PR 改 `input` 的契約、`sdl_window` 的 adapter 換算，`ui` 拿掉 `UiUtf16Offset` |
| S3 | 圖集快取沒有身分，換掉來源 World 會錯 | `UiText::Id()`；`ExtractUi` 看到換了就放掉舊頁重傳；`ui.render` 加一案 |
| S4 | 多個根之間的輸入路由沒寫 | 第 3 節、第 4.6 節寫明「給每個 `acceptsInput` 的根、不遮擋」；`ui.world` 加兩個根的案；UI-RC3 |
| S5 | 第 9 節漏了 `window_camera`、大廳測試繞過它 | 第 9 節補 `window_camera`、`transform`；`ui.lobby` 改經 `WindowResized` → `window_camera`；寫明沒驗的範圍 |
| N1 | 外觀常數釘在 Engine | UI-RC4（Engine 的預設外觀，有作者要換時做成樣式）；2026-12-10 照「預設值放在資料」改成 Engine 的預設資料檔、作者逐欄覆蓋（UI-RC4 現行文字） |
| N2 | 沒有使用者的 API | 拿掉 `UiRuntime::Reset`、`UiText::CachedLayouts`；`HitTestUiLayout` 等照 master 留在公開介面（工具的預覽用） |
| N3 | 圖片有兩條路 | 第 9 節第 9 步寫明理由 |
| N4 | 字型加不進去用 `MissingReference`、每幀重試 | 新碼 `FontUnusable`；重試寫進限界 |
| N5 | `"ComposeCameraPasses"` 是字串 | `camera_render` 匯出 `kComposeCameraPasses` |
| N6 | `UiInput` 的「按下」沒人清 | 寫明「寫的一方每幀整個覆寫」與先後（第 4.6 節、第 9 節第 7 步） |
| N7 | 私有記憶放成 World 的 Resource | 改用 Kernel 的 `Local<T>` |
| N8 | 圖集無上限成長 | 寫進限界 |

## 8. 範囲の限界

- IME 只能實機驗；CI 驗的是 `TextComposition`／`TextCommitted` 的路徑（同總宣告第 15 節）。
- 一個根畫過的圖片，Handle 留在 `UiRootState::textures` 直到根消失。用值來源輪流顯示很多張不同圖片的根，那些圖都會留在記憶體；內容有限時（物品的圖案）沒有影響，也讓換回來的圖不用再載。`ui_render` 為它們做的貼圖在根消失後也留著，直到 render World 結束。被拒的 Handle 不會再要：先畫了那個 id、之後才 `AssetStore::Add` 的圖，這個根一直不畫（catalog 裡的 id 沒有這個問題）。
- GPU 的像素只有 Linux Lavapipe；本批的渲染測試讀 `RenderCommands`，不比像素（v9 的框另有兩例在 `plugins/sdl_gpu/tests/UiFrameTests.cpp` 比 GPU 畫出的像素）。
- 四邊寬度不同的圓角，內圈是橢圓弧；很扁的（例：半徑 4、上下 3 px、左右 0）弧上個別像素的覆蓋率和理想值差到約 0.38，其他情形不超過 0.3。邊框是半透明色時，角上會有一條約半個像素的較深色。
- 半透明的顏色和 master 略有不同（第 4.7 節）。
- 文字框不捲動、單行；游標以 code point 移動，組合字元的中間可以停（畫的時候退到字素邊界）。
- 組字字串裡有控制字元或不完整的序列時，`ui` 把它們去掉（`UiSingleLineText`），組字游標的位元組是對原字串的，會偏那幾個位元組（退到字素邊界、夾在範圍內，不會越界）；輸入法幾乎不送控制字元。
- 圖集只增不減：`fit` 的倍率是連續值，拖拉視窗大小時每個中間的字級都會點陣化一批字形，沒有清掉的方法（Bevy 有 `FontAtlasSet::clear`）；有量到的壓力時再加。
- 字型加不進去、文件驗證不過時，每幀重試一次（文件不可變，結果相同）；成本小，沒有記住失敗。
- 作者把輸入與繪製設在同一個 stage 時，開始或結束的編輯晚一幀畫出：`UiEditing` 用 `Inserts`／`Removes` 寫，Kernel 在 stage 結束才套用（Bevy 會在有順序的兩個 System 之間自動插 `ApplyDeferred`）。按下、焦點等 `UiRootState` 裡的狀態同一幀就畫。預設的兩個 stage（`PreUpdate`／`PostUpdate`）沒有這個差；沒有產品用同一個 stage。要同一幀，得 Kernel 有 stage 內的同步點（〈後續小事〉已有那一列）。
- 命中只有一套（P4）：互動也用 picking 的 UI backend（`PickUiNodes`，照 Bevy `bevy_ui/src/picking_backend.rs:101` 讀上一次畫的版面）。binding 在同一幀把元素搬走或顯示時，這一幀的點擊照上一次畫的（玩家看到的）；藏起的元素這一幀就不收（不在這一幀的版面）。改判定的檢證在 P4 宣告（冷庫 `docs/architecture/target/v2/picking-p4-declaration.zh-Hant.md`）第 8 節 (5)。
- 拖時按 Escape（picking 的 `CancelDrag`）之後，那個指標的抓住要到放開才放（picking 的 `Capture` 在 `Release`／`Cancel`／`Leave` 才放）：放開前別的元素不會 hover，滑桿也不再跟（不再被按著）。
- picking 和 UI 的輸入不在同一個 stage 時（作者的選擇），拖時按 Escape 的那一幀：picking 在較晚的 stage 才送 `DragEnded{cancelled}`，`UpdateUi` 這一幀還不知道，畫布的 `cancel_action` 和拖的取消同時發生。預設同 stage 沒有這個差。picking 的取消鍵和 UI 的 cancel 是兩個設定，作者設成不同的鍵時兩者各自作用。
- 同一份文件換畫布或重新生成時焦點框會顯示（`focusVisible` 設回真），用滑鼠的人熱重載也會看到焦點框。
- 按在這一幀被 binding 藏起的元素上：對那個根不是「按在別處」（它收到了按下），編輯不結束；P4 前會結束。
- 外觀的字串欄（`ellipsis`、`ellipsis_fallback`）只拒控制字元；空字串照收（畫出來的樣子沒有測試）。
- `SyncUiNodes*` 每幀仍掃一次所有元素，比改動戳記與 `Children` 的寫入編號（一份 UI 的元素數十個）；列只在 binding 的值或樹變了才對齊。
- 別的程式改了或拿掉 `UiComputedNode`、`UiNodeReads`、`UiRootState` 的內容，沿用的幀不會恢復（UI-20 的前提）。
- binding 比值時 `0` 和 `-0` 算相同，印出來是「0」和「-0」：只有這個差別的改動不重畫。
- 在 `SyncUiNodesForLayout` 之後、`LayoutUi` 之前（插在 `UiSet` 中間，或同一個 stage 沒有排順序）改元素的樹，版面下一幀才重排，會自己補上：刪掉的元素當幀就不畫；改寫了 `UiNode` 的當幀照舊版面重畫；搬動、加元素下一幀才看得到（那個根當幀因為別的輸入重排時，當幀就生效）。排在 `UiSet` 之前的（例如 `Update`）當幀生效。`LayoutUi` 與 `ComposeUi` 之間的刪除與改寫也畫在當幀，搬動在這裡本來就是下一幀。和 Bevy 相同（`bevy_ui/src/lib.rs:193-202`：排版的 System 依序跑，之後的改動等下一幀）；使用者 2026-12-28 核准，原話「照建議」。

## 9. 留給 PvP 卡的接法

大廳（PV12）的接線歸 PvP 移植卡。照下面接，`ui.lobby` 驗過的路：catalog → loader → 文件與字型 → `UiRoot`；`window` 的 `WindowResized` → `window_camera` → 相機；輸入 `Message` → `UiAction`、組字、送出；渲染 World 的 `RenderCommands`。沒驗的：`sdl_window`、`sdl_gpu`（真的視窗、IME、GPU），PvP 卡實機。

1. **產品的 Module 列**：客戶端的來源 World 帶 `world_ui`（它要的 `input`、`window`、`camera`、`world_asset` 與 `transform`、`window_camera` 都是 `default=yes`；明列 `units` 的產品要寫出來——漏了 `window_camera` 時相機一直拿不到目標大小，UI 安靜地不畫，`UiRootState::camera` 是空的），渲染 World 帶 `ui_render`（和 `render_world`、`camera_render` 一起；R2b 的形）。來源 World 也要有 `world_render`（`camera_render` 抽相機的清除設定）。
2. **loader**：`AssetLoaderRegistry::Register<Ui::UiDocumentLoader>()`、`Register<Text::FontLoader>()`。catalog 裡 `pvp_lobby.json` 的型別寫 `"ui"`、字型 `object_fps_pvp.font.ui` 的型別寫 `"font"`；文件讀好、引用的字型也讀好之後才畫（字型由 `world_ui` 從素材加進 `UiText`）。
3. **掛上去**：生一個實體，`UiRoot{document = AssetRequests::Load<Ui::UiAsset>(id), canvas = "lobby"}`、`UiBindings{address, room, status, hint}`。相機不必指定（目標 0 上 `(order, entity)` 最大的那台；3D 場景＋HUD 時可以用 `UiRoot::camera` 指 HUD 的相機）。大廳關掉＝拿掉實體或換掉 `canvas`。
4. **動作**：在 `Update`（或 `after` `WorldUi::UiSet`）讀 `MessageReader<Ui::UiAction>`，照 `action` 分派（`pvp.submit_address` 的 payload 是字串，`pvp.refresh` 等沒有 payload）；處理完改寫 `UiBindings`（例：送出後把新的位址寫回 `address`；binding 被改時，編輯中的文字會被丟棄，UI-4）。
5. **位址的字元過濾**（master 的 `Pvp/AddressText`）：放進 `UiRoot::filter`（`std::function<std::string(element, text)>`），只對確定的文字（打字、貼上、組字確定）作用。
6. **輸入法**：`world_ui` 在文字框編輯時寫 `TextInputRequest`（開、候選窗的矩形，視窗的邏輯像素），編輯結束時寫一次關；`sdl_window` 下一幀套用。同一個 World 還有 ImGui 時，照 IN-4 由作者排先後（`world_ui` 只在自己的意思改變時寫）。
7. **鍵的對應**：預設的 `MapUiInput` 就是大廳要的（Tab／Shift+Tab、Enter、Escape、編輯鍵、Ctrl 或 ⌘＋A／V）。要換手把或別的鍵：`UiOptions::defaultInputMapping = false`，自己寫 `Ui::UiInput` 這個 Resource——每幀整個覆寫，在 `PreUpdate`、`before` `WorldUi::UiSet`。指標不在 `UiInput`：換指標的來源是 picking 的事（`PickingOptions::defaultInputMapping = false`，在 `PickingInputSet` 寫 `PointerInput`，位置是視窗的邏輯像素；P4）。
9. **圖片元素**：文件是素材時，寫死的圖片已由 loader 宣告成引用（讀來的沒有，第 4.2 節）；`world_ui` 再以 id 經 `AssetRequests` 要一次 Handle（`ui_render` 用 Handle 找貼圖，和 `sprite_render` 同一條路），作者持有的文件也一樣自動要。字型則不同：作者持有的文件要自己 `UiText::AddFont`（字型要進 `UiText`，不是 Handle）。
8. **錯誤**：文件驗證不過等整份的失敗寫在 `UiRootState::failure`（那一份文件不畫，World 照跑）；缺 binding 等單一元素的失敗寫在 `UiRootState::skipped`（只略過那個元素，其餘照畫）。要顯示或記 log 由產品讀它們。

## 10. 回報主會話

- **設計審查 S2（組字游標的單位）**：主會話判「改成位元組、由 `sdl_window` 的 adapter 換算」（HANDOFF `v8-arch-gyo2-sdl-u-three-judgments` 第 3 件），另一個小 PR 做完；`ui` 的 `UiUtf16Offset` 拿掉。

- 節點模型照 L17 選了文件樹（第 3.1 節）；總宣告第 6.6 節寫的是「U 的宣告比、交使用者」——新 AGENTS 下卡片自己判，請主會話判要不要再交使用者。〔2026-12-10：使用者重比後選 B（每個元素一個實體），HANDOFF `v8-arch-gyo2-1210-482-ui-node-model-b`〕
- `gyo.ui` 經 JSON Module 讀的行為與版本不升（第 4.1 節）：JSON 宣告第 452 行寫「交使用者」，同上。
- 寫出是 master 的兩格縮排（第 4.1 節）；和 master 的差別只剩指數的寫法。
