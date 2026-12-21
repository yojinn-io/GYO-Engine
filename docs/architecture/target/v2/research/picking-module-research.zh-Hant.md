<!-- batch: v2-picking-module-research -->
# 指標交互（picking）Module：研究（`v8-research-picking`）

2026-12-10 新建。Owner：研究卡（GYO2 重建主會話開出；HANDOFF `v8-arch-gyo2-1210-picking-module-research`、`-1210-474-i4-ui-q1-picking-module`、`-1210-472-drop-pointer-half`）。作者 Opus 5.5／high。**只研究、不實作**；要使用者決定的問題在第 9 節，分批與估時在第 8 節。

**修訂 1**（2026-12-10）：使用者追加範圍——一般 `gyo.ui` 畫面（主選單、暫停、設定、商人、倉庫）也要能用（原話在第 6.4 節；主會話轉交）。新增第 6.4 節：按鈕、滑桿、文字框全部改走 picking，指標與焦點分兩條路，Tab／Shift+Tab 留在焦點側，列出行為差異與既有測試的影響。因此 UI 的 backend 改放進 `world_ui`（所有 `gyo.ui` 畫面都要它，獨立成單位沒有好處），Q6 改寫；新增 Q7（按鈕在按下還是放開時觸發）；P4 估時 8 h → 12 h，合計約 42 h。

**修訂 2**（2026-12-10）：**Q1 暫停**。使用者在 side chat 質疑「但是這個有一個結構，資料驅動只是存儲方式而已，在runtime時的結構也是Engity嗎？」，決定「選 3，開研究卡」（主會話轉交，HANDOFF `v8-arch-gyo2-1210-ui-node-model-research`）。意思：UI 第 3.1 節 (甲) 的理由把存儲格式和 runtime 結構混在一起，另開「UI 節點模型研究卡」重新比較 (甲)／(乙)；Q1 等它的結果，推薦 A 先不採。本頁只標出隨 Q1 而定的地方（第 9 節開頭的依賴表），其他內容不改。

**修訂 3**（2026-12-10）：**Q2＝C，兩種都發**。使用者原話（side chat，主會話轉交並核對）：「Engine 和 Bevy 一樣的設計，2種都有，你去查一下文檔。這個是特別提過的。」「不是要完全抄，是看別人背後的取捨，再看我們自己。我們已經有了和Bevy的機制，那麼可以參考來完善設計。」「我選C，Kernel 要補「沿 ChildOf 傳播」」（HANDOFF `v8-arch-gyo2-1210-479-q2-c-and-kernel-propagation`）。picking 每則事件發 Message（帶路徑），也發 Trigger 到 target 並沿 `ChildOf` 傳播；Kernel 的傳播由主會話另開卡。第 4.4 節的冒泡改寫、新增「observer 那一路」；P2 加 observer 那一路（6 h → 9 h），P1 +1 h，合計約 46 h；第 8 節加「Kernel 傳播和 picking 的先後」與推薦。

**修訂 4**（2026-12-10）：**第 8 節的先後選 B**（Kernel 傳播當 picking 的前置）。使用者原話：「選 B」（side chat 問「A 還是 B」後的回覆，理由沒有說明；主會話轉交並核對，HANDOFF `v8-arch-gyo2-1210-479-order-b-kernel-first`）。先後改成 P1 與 Kernel 傳播卡並行 → Kernel 卡合併 → P2（含 observer 那一路，不拆）→ P3 → P4 → P5、P6；P2b 與「P4 以 P2b 已合併為開工條件」拿掉；A 留在第 8 節當比過的選項。I4-ui 第二段的前置多一張 Kernel 傳播卡。合計仍約 46 h。

**修訂 5**（2026-12-10）：Q3＝A、Q4＝A 記為已定（第 9 節），Q3 補記 Bevy 分兩層的原因。新增 **Q4-補**（選單的 hover 要不要移動焦點、規則放哪）：使用者原話「Q4 做法是A的，但是需要做交互優化，遊戲裡面的操作邏輯和menu的邏輯不太一樣。」「對，就是這個意思，但是交互方式，需要去查一下別人的做法。」（side chat，主會話轉交並核對，HANDOFF `v8-arch-gyo2-1210-479-q4-a-hover-focus-split`〈補充〉）。第 6.3 節「四家都不這樣」補上例外（Godot 的 `PopupMenu`、WAI-ARIA 的 menubar）。

**修訂 6**（2026-12-10）：**Q5＝A**，以及 **picking 的預設值都放在資料**。使用者原話：「注意這些預設不要寫死，都放在資料中。」「Q5 選 A，預設照 a」（side chat，主會話轉交並核對，HANDOFF `v8-arch-gyo2-1210-479-q5-a-defaults-in-data`）。a＝數值寫在資料檔，Engine 附一份預設資料檔，作者沒寫就用它、寫了就覆蓋，程式碼裡不寫數字；比過 b（沒寫就報錯）、c（程式碼留備援值）。範圍是 picking 的預設（擴大到其他 Module 由主會話另問）。新增第 4.6 節（設定的資料檔）；第 4.2、4.5 節、Q4-補、Q7、第 8 節照改；P2 +2 h、P4 +1 h，合計約 49 h。

**修訂 7**（2026-12-10）：**Q6＝A、Q7＝A**，Q2～Q7 全部定了。Q1 仍等 UI 節點模型研究（#482）；Q4-補（修訂 5 新增）仍待使用者決定。第 4.6 節的 `ui_pointer.defaults.json` 中 `activate_on` 的預設值定為 `"release"`。

**修訂 8**（2026-12-10）：**Q4-補＝A**（使用者在本卡直接回覆「Q4-補選 A」）。canvas 的選用欄位 `hover_moves_focus`，沒寫時的值來自 `world_ui` 的預設資料檔、定為 `false`；P4 13 h → 15 h，合計約 51 h。剩下只有 Q1（等 #482）。

**修訂 9**（2026-12-10）：**Q1＝B**（跟 UI 節點模型研究 #482）。使用者原話：#482「選 B，我順便問一下，這樣做有什麼好處？」（side chat，主會話轉交並核對，HANDOFF `v8-arch-gyo2-1210-482-ui-node-model-b`）——UI 載入後每個元素一個實體、`ChildOf` 接成樹。target 只剩實體、`Pickable` 讀元件；第 4.3 節拿掉 `PickPart`；第 6.1、6.4 節、第 7、8 節照 #482 改；P3 等 #482 的實作與 P2 都合併；P1 10 h、P3 5 h、P4 12 h，合計約 44 h。Q1～Q7 與 Q4-補全部定了，**收尾摘要在第 0 節之前**。

查證等級分三種。**源碼**：本機 `~/Code/GitHome`，附檔名與行號，路徑從各 repo 的根算起；Bevy `6a911653f`、Godot `94fc09c`。**GYO 源碼**：本 worktree，`gyo2` `7cebae38c`；兩張未合併的卡讀各自分支的 head：#474 `claude/gyo2-inventory-i4-ui-c8c61e`、#472 `claude/gyo2-ui-wrap-binding-a584e2`（修訂 1 的指標設計讀 `6ea5b0f72`）。**公開原文**：Unity uGUI 本機沒有，由子代理（Opus／medium）讀 GitHub `Unity-Technologies/uGUI` 的 `main`（2026-12-10 取得，無 commit；行號是數出來的，可能差 1），以及 W3C Pointer Events 3／4、WHATWG HTML；標〔摘要〕的是頁面太長、只讀到抓取工具的摘要，不是逐字讀過。**未確認**：憑記憶。

---

## 收尾摘要（修訂 9）

**決定**（全部由使用者定；出處在第 9 節各題）

| 題 | 決定 |
|---|---|
| Q1 target 的身分 | B：只有實體（UI 元素照 #482 B 是實體） |
| Q2 冒泡 | C：Message（帶 `ChildOf` 祖先鏈）與 Trigger（沿 `ChildOf` 傳播）都發；Kernel 的傳播由 #481 那條線做 |
| Q3 pressed | A：從它開始按、按住期間（`:active`） |
| Q4 hover 與焦點 | A：分開；按下才給焦點；`hovered` 外觀；`focusVisible` |
| Q4-補 選單 | A：canvas 的 `hover_moves_focus`（沒寫時 `false`，來自預設資料檔） |
| Q5 拖的門檻 | A：10 邏輯像素、拖後不發 click |
| 預設值 | 全部寫在資料；Engine 附預設資料檔，作者逐欄覆蓋；程式碼不寫數字（第 4.6 節） |
| Q6 2D／3D backend | A：`sprite_picking`、`physics_picking` 各自獨立，這條線做完 P1～P6 |
| Q7 按鈕觸發 | A：放開時（預設 `"release"` 在資料），逐個按鈕可改 `"press"` |
| 第 8 節先後 | B：Kernel 傳播合併後才開 P2 |

**分批與先後**（第 8 節）

```text
P1 picking 函式庫 10h ─────────────┐
#481 Kernel 傳播（實作約 15h）──────┼─► P2 world_picking 11h ─┐
#482 UI 節點 B：B1 30h → B2 30h ───┼────────────────────────┼─► P3 UI backend 5h ─► P4 一般畫面 12h
                                   │                        │        └─► #474 I4-ui 第二段
                                   │                        └─► P5 2D 3h、P6 3h（可並行，P2 後即可）
```

- picking 這條線合計約 **44 h**（P1 10、P2 11、P3 5、P4 12、P5 3、P6 3；不含 #481 約 15 h、#482 約 60 h、使用者核准與 CI 等待）。
- P1 不依賴任何卡，可以馬上開；P2 等 #481 的實作；P3 等 #482 的實作（基準是 B1＋B2）與 P2；P4 接 P3；P5、P6 只要 P2。
- **待協調的一點（交主會話與 #482）**：P3 只需要元素實體與它們的版面元件，#482 的 B1 就有；若 P3 改成等 B1＋P2，B2 的指標部分可以直接讀 picking（判定照舊），不必先把現在的指標命中搬到實體上、P4 再換一次。好處是 I4-ui 第二段提早約 B2 的時間（約 30 h）、指標命中只寫一次（估約 2～3 h，未和 #482 對過）；代價是 B2 要等 P2＋P3，#482 那條線不再和 picking 並行。第 8 節。

**下一步建議**

1. 開 **P1 的實作卡**（Opus／high；純淨 Code Review 機制級 Fable／high），先寫事前宣告：型別、`StepPicking` 的契約、事件順序的測試清單、設定型別「只從資料填」。P1 不碰 World、不等 #481、#482。
2. #481 Kernel 傳播的實作卡合併後開 P2；P2 的宣告先查 `world_asset` 的載入時點（第 4.6 節的未確認）。
3. 上面「待協調的一點」在 #482 寫宣告時一起定（#482 正在寫宣告）。
4. `ui.zh-Hant.md` 的 UI-RC3、焦點與 hover 的段落在 P4 一起改；本研究頁不改 UI 頁。

---

## 0. 用遊戲的例子開頭

**撤離射擊（3D＋UI）**：撤離中按 Tab，背包打開，游標出現。

1. 游標移到口袋第 2 格（釘子）。picking 說：滑鼠這個指標現在 hover 的是「背包那份 UI 文件 → `pocket_list` 第 1 列 → `pocket_cell` → `pocket_label`」這條路徑（最上層是格子上的字，往上是格子、清單）。遊戲看到 hover 換了格子，開始算 tooltip 的 0.5 秒。
2. 按住左鍵往右移。移不到 10 像素之前什麼都不算；超過門檻，picking 發 `DragStarted{來源＝pocket_cell 第 1 列}`。遊戲把一個跟著游標的小框畫在最上層（這個框標成不可命中，否則放下的目標會是它自己）。
3. 拖過背包第 3 格：`DragEntered{目標＝pack_cell 第 2 列, 被拖的＝pocket_cell 第 1 列}`，遊戲把那格染成「可放」。
4. 在那格放開：`Dropped{目標＝pack_cell 第 2 列, 被拖的＝pocket_cell 第 1 列}`、`DragEnded`。遊戲送 `ItemRequest{Move}`。在三欄外放開：沒有 `Dropped`，只有 `DragEnded`，遊戲看「放開時 hover 不在任何格」送 `Drop`。拖到一半按 Esc：`PointerCancelled`／拖取消，什麼都不送，Esc 也不會順便關掉背包。
5. 關掉背包回到瞄準。同一個 picking 換成 3D 的 backend 就能回答「準星下是哪個門」——但準星互動是焦點卡的事（#473），不必經過 picking（第 6.3 節）。

**另一款 2D 卡牌遊戲**（不用 `gyo.ui`）：牌是 2D sprite 實體，手牌區是父實體。游標移到一張牌上：這張牌 `PointerWentOver`、`PointerEntered`；牌被抬高（遊戲讀 hover 狀態）。按住拖到桌面上的格子實體放開：桌面格收到 `Dropped{被拖的＝那張牌}`。同一套 Pointer、同一套狀態與事件，只是 backend 換成 2D sprite 的。

這兩個例子就是使用者說的「做成 module，能讓 2D 遊戲也可以用，抽象出來，而不是寫死在遊戲或者引擎中」。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| picking 這一系列做成 Module（自己維護、介面是我們的），2D、3D、UI 共用，不寫死在遊戲或 Engine 的 UI 裡；web `<a>` 的狀態是好參考 | 使用者（`-1210-picking-module-research`） | 整份 |
| #474（I4-ui）Q1＝A，做成 picking Module；拖放、「游標下是哪一格」、hover 等本卡；B（遊戲自己做命中與拖放）不採用 | 使用者（`-1210-474-i4-ui-q1-picking-module`） | 第 7 節遷移、第 8 節分批的先後 |
| #472 拿掉 pointer 事件那一半，交本卡；換行、binding 照常 | 使用者（`-1210-472-drop-pointer-half`） | 第 6.2 節；`pickable` 欄位與 #472 的版本號協調（第 6.2 節） |
| Module＝自己維護、介面是我們的；Plugin＝第三方 | 使用者（`module-vs-plugin`） | 本份是 Module，沒有 Plugin |
| ECS 機制以 Bevy 為主參考；偏離寫衝突點與膠水量 | 使用者（`bevy-primary-reference`） | 第 3、5 節的每一列 |
| Engine 只提供機制；替得掉的規則作者選（AGENTS §1-1）；預設方便、不綁作者（§1-10） | AGENTS | 第 5 節；所有門檻、對應都可換 |
| 外部 Component 的型別只在 adapter 裡（§1-4）；依賴單向（§1-3）；刪掉一個 Product 其他照常（§1-8） | AGENTS | 第 4.1 節的切法：`picking` 不依賴 `ui`，backend 是獨立的小單位 |
| UI 載入後每個元素一個實體、`ChildOf` 接成樹（#482 B；原本 UI 第 3.1 節 (甲)「文件是一棵自己的樹、不是實體」，修訂 2 使用者質疑、修訂 9 定 B） | 使用者（HANDOFF `-1210-482-ui-node-model-b`） | 第 9 節 Q1＝B；第 4.3 節、第 6.1、6.4 節、P3／P4 |
| 根之間的輸入不遮擋，等「上層擋住下層」的點名需求再照 Bevy picking 加（UI-RC3） | 卡片（UI 頁） | 第 6.1 節：picking 就是這個時點 |
| 事件名用過去式（N22） | 使用者 | 第 4.4 節的事件名 |
| 「游標下是哪一格」與拖放的**意思**（送哪種請求、哪格收什麼）是遊戲的 | #474 第 3 節（Engine 還是作者） | 第 5.6 節：Module 不帶 payload、不詢問能不能放 |

**Engine 還是作者**（`premise-engine-or-author`）：手勢的辨認——指標在哪、下面是誰、誰在最上層、按下與放開是不是同一個、移了多少算拖、放在誰身上、取消——任何會被指的東西都用得到，四家（Bevy、Godot、Unity、瀏覽器）都放在引擎。作者自己做也做得到，但每一款都要重做一次排序、進出、拖的狀態機，而且 UI、2D、3D 各做一份就合不起來（UI 擋不住後面的 3D）。所以機制放 Engine 的 Module；意思（拖到哪格送什麼）留給遊戲。

---

## 2. 現況（GYO 源碼）

| 項目 | 現在的做法 | 出處 |
|---|---|---|
| 指標的來源 | `input` 有滑鼠：`CursorPosition`（視窗的邏輯像素）、`ButtonInput<MouseButton>`、`CursorMoved`／`CursorEntered`／`CursorLeft`、`MouseWheel`。**沒有觸控、筆、手把** | `engine/modules/input/include/engine/input/Input.hpp:107-232`；`git grep -i "touch\|gamepad" engine` 只有幾何的註解 |
| UI 的指標輸入 | `world_ui` 的 `MapUiInput` 把滑鼠左鍵與游標寫進 `UiInput` 的五個欄位（在不在、位置、主鍵按下／按住／放開） | `engine/modules/world_ui/src/WorldUiModule.cpp:175-179`；`engine/modules/ui/include/engine/ui/UiTypes.hpp:173-188` |
| 座標換算 | 只在 `world_ui` 內部：邏輯像素 × `scaleFactor` − 視區原點 | `WorldUiModule.cpp:294-297` |
| 命中 | `HitTestUiLayout`：走一遍版面，回**最上面的一個**（`drawOrder` 最大），半開區間＋裁切矩形；可只看可互動元素 | `engine/modules/ui/src/UiRuntime.cpp:966-982`；`UiRuntime.hpp:51-54` |
| hover | **沒有 hover 狀態**：指標移到可互動元素上就把焦點給它（hover＝焦點） | `UiRuntime.cpp:1214-1219` |
| 按 | 按鈕在**按下**時觸發；文字框按下開始編輯；只有滑桿會「抓住」（`capturedElement`），放開時清 | `UiRuntime.cpp:1231`、`:1245`、`:1282` |
| 清單 | `fixed_step_list` 的樣板禁止可互動元素（button、slider、text_field） | `engine/modules/ui/src/UiValidation.cpp:334-336`、`:358-360` |
| 根之間 | 這一幀的輸入給每個 `acceptsInput` 的根，不遮擋 | `WorldUiModule.hpp:17-20`；UI 頁第 3 節「多個根之間的輸入」列、UI-RC3 |
| 遊戲側的命中 | Client 的診斷用 `HitAt` 自己算一次版面與命中（和 `world_ui` 重複算） | `games/object_fps_pvp/src/client_main.cpp:157-176` |
| 世界的射線 | `camera` 有 `ViewportToWorld`（射線）、`ViewportToWorld2d`；`physics_3d` 有 `SpatialQuery::CastRay` | `engine/modules/camera/include/engine/camera/Camera.hpp:219-225`；`engine/modules/physics_3d/include/engine/physics_3d/SpatialQuery.hpp:107` |
| 2D 的東西 | `render` 的 `Sprite`（大小、anchor），來源 World 裡的元件 | `engine/modules/render/include/engine/render/Drawables.hpp:56-71` |
| Kernel 的事件 | 有 Message（有界的緩衝）與 Trigger／observer（`Trigger(event, target)`），**沒有沿 `ChildOf` 傳播**（無 Traversal） | `engine/ecs/kernel/include/engine/kernel/Declarations.hpp:51-63`；`Params.hpp:589`、`:1183`；`git grep -i "propagat\|Traversal" engine/ecs/kernel/include` 無結果 |

結論：GYO 現在沒有「指標」這個概念，只有「`UiInput` 裡的滑鼠左鍵」；hover 被折進焦點；拖放、清單裡的命中、根之間的遮擋都沒有。

---

## 3. 各家怎麼做

### 3.1 總表

| 項目 | Bevy `bevy_picking`（主參考） | Godot（GUI＋物理 picking） | Unity uGUI EventSystem | 瀏覽器（DOM） |
|---|---|---|---|---|
| **分層** | 三層：Pointer → backend → hover 與事件（`crates/bevy_picking/src/lib.rs:100-150`） | GUI 自己一套（`Viewport::_gui_input_event`），沒被 GUI 吃掉的再給物理 picking（`scene/main/viewport.cpp:3573`、`:3580`、`:3676`） | Input Module（指標）→ Raycaster（backend）→ `ExecuteEvents`（分派）（`EventSystem.cs:268-283`） | 規格層：Pointer Events 定指標與事件、HTML 定 `:hover`／`:active`、DnD 另一套 |
| **指標的身分** | `PointerId{Mouse, Touch(u64), Custom(Uuid)}`，每個指標是一個實體（`pointer.rs:30-40`） | 滑鼠一個；觸控是 `InputEventScreenTouch` 的 index〔未確認細節〕 | 滑鼠三個 id（左 −1、右 −2、中 −3），觸控用 `fingerId`（`PointerInputModule.cs:15-30`、`:97`） | `pointerId`、`pointerType`（mouse／pen／touch）、`isPrimary`（PE3 `#dom-pointerevent-pointerid`、`#dom-pointerevent-pointertype`） |
| **手把** | 沒內建，寫一個 `Custom` 指標（`lib.rs:28-30`、`pointer.rs:36-39`） | 沒有指標；手把走焦點 | 沒有指標；手把走 selection | 沒有 |
| **backend** | 只做一件事：讀指標位置，寫 `PointerHits{pointer, picks:[(Entity, HitData)], order: f32}`，不必排序、不必看 `Pickable`（`backend.rs:1-31`、`:93-116`） | GUI：`_gui_find_control_at_pos` 走 CanvasItem 樹；物理：`CollisionObject` 的 shape 查詢（`viewport.cpp:786-1010`、`:1863`） | `BaseRaycaster.Raycast(PointerEventData, List<RaycastResult>)`（`BaseRaycaster.cs:22`）；GraphicRaycaster、PhysicsRaycaster、Physics2DRaycaster | 瀏覽器內部 |
| **多個 backend 的排序** | 先比 `order`（通常是相機的 order；UI 是相機 order＋0.5，`bevy_ui/src/picking_backend.rs:268-274`），同 order 內比 `depth`（`hover.rs:226-262`） | 分層、不混排：GUI 先，GUI 沒吃掉才輪到物理（`viewport.cpp:3573-3580`） | 一個 comparator：相機 depth → `sortOrderPriority` → `renderOrderPriority` → sortingLayer → sortingOrder → depth → distance → index（`EventSystem.cs:204-259`） | 一棵 DOM 樹，z-order 由排版決定 |
| **擋住下面** | `Pickable{should_block_lower, is_hoverable}`；沒掛＝擋住＋可 hover；`IGNORE`＝兩者皆否（`lib.rs:199-256`、`hover.rs:265-299`） | `MouseFilter{STOP, PASS, IGNORE}`（`scene/gui/control.h:90-94`） | 只取第一個（`FindFirstRaycast`，`BaseInputModule.cs:147-158`）；`CanvasGroup.blocksRaycasts`〔未確認〕 | `pointer-events: none`〔知〕 |
| **hover 狀態** | `HoverMap`（每指標 → 被 hover 的實體）；`PickingInteraction{None, Hovered, Pressed}` 元件（`hover.rs:64`、`:304-312`）；`Hovered`＝自己或子孫被 hover（同 CSS `:hover`），`DirectlyHovered`＝只算自己（`hover.rs:400-441`） | `mouse_over` 與 `mouse_over_hierarchy`（`viewport.cpp:2628-2725`） | `pointerEnter` 與 `hovered` 清單（`BaseInputModule.cs:244-341`） | `:hover`：被指的元素**和它的祖先**（HTML `#selector-hover`） |
| **pressed** | `PickingInteraction::Pressed`＝被 hover **且**這個指標有任何鍵按著（`hover.rs:368-391`）；另外 widget 有自己的 `Pressed`（從它開始按）（`bevy_ui_widgets/src/button.rs:25`、`:63-90`） | `mouse_focus`：按下時游標下的 Control，放開前一直收事件（`viewport.cpp:1960`） | `pointerPress`（按下時處理 down 的那個物件）、`rawPointerPress`（`StandaloneInputModule.cs:378-380`） | `:active`：從按下到放開「被啟動」的元素與祖先；按鈕、連結用「formal activation state」（HTML `#selector-active`） |
| **進出事件** | Over/Out 沿祖先全部冒泡；Enter/Leave 只給「沒和上一幀共用」的祖先（`events.rs:184-310`），同 web 的 `mouseenter` | `NOTIFICATION_MOUSE_ENTER/EXIT`（含祖先）＋`_SELF`（`control.h:506-514`；`viewport.cpp:2641-2725`） | Enter/Exit 送到從目標到共同祖先（不含）的每一個（`BaseInputModule.cs:291-339`） | over/out 冒泡、enter/leave 不冒泡（PE3 `#attributes-and-default-actions`〔摘要〕） |
| **click** | 放開時，上一幀 hover 的實體裡、這個指標按過的那個（`events.rs:1085-1112`）；有 `count`（連擊間隔 500 ms，`lib.rs:355`） | 放開送給 `mouse_focus`；連擊是 `double_click` 旗標〔未確認〕 | 放開時游標下的 click handler 和按下時的同一個、而且 `eligibleForClick`（`StandaloneInputModule.cs:174-180`）；連擊 0.3 s（`:27`） | click 的目標是 down 與 up 目標的最近共同祖先（PE4 `#event-dispatch`〔摘要〕） |
| **冒泡** | 事件沿 `ChildOf` 到根、再到視窗；可 `propagate(false)` 停（`events.rs:115-155`） | `_gui_call_input` 沿父往上，直到 `MOUSE_FILTER_STOP` 或被 handled（`viewport.cpp:1759-1800`） | `ExecuteHierarchy`：沿 parent 找到第一個有 handler 的物件，只給它（`ExecuteEvents.cs:383-395`、`:458-471`） | 捕獲→目標→冒泡〔知〕 |
| **拖的門檻** | **沒有**：按著時第一次移動就 `PointerDragStart`（`events.rs:1167-1195`） | 10 像素（`viewport.h:415`；`core/config/project_settings.cpp:1867` `gui/common/drag_threshold`），判斷在 `viewport.cpp:2072` | 10 像素（`EventSystem.cs:75`、`:80`），`ShouldStartDrag`（`PointerInputModule.cs:397-403`） | 瀏覽器自己的值〔知〕 |
| **拖後還有 click 嗎** | 有：放開時照樣檢查按過的實體（`events.rs:1091-1112`，不看拖過沒） | 沒有：拖開始時 `mouse_focus` 清掉（`viewport.cpp:2080-2083`） | 沒有：拖開始時 `eligibleForClick=false`（`PointerInputModule.cs:438-445`） | 沒有：HTML 拖開始時 pointercancel（PE3 `#the-pointercancel-event`〔摘要〕） |
| **拖的資料** | 沒有：被拖的就是那個實體（`events.rs:483-534` 的 `dragged`／`dropped: Entity`） | `get_drag_data` 回一個 `Variant`；`can_drop_data` 問能不能放；`drop_data` 收（`control.h:718-725`）；沿父找願意給、願意收的（`viewport.cpp:2074-2105`、`:1907-1930`） | 沒有：`pointerDrag` 物件；放下送 `IDropHandler`（`StandaloneInputModule.cs:181-184`） | `DataTransfer`；`dragenter`／`dragover` 要取消才算願意收（HTML `#event-drag`、`#the-drag-data-store`） |
| **拖的預覽** | 沒有（作者自己畫） | `set_drag_preview(Control)`（`control.h:721`） | 沒有（作者自己畫） | `setDragImage`（`#dom-datatransfer-setdragimage`） |
| **取消** | `PointerAction::Cancel`（多半是觸控）；之後不再有那個指標的事件（`pointer.rs:278-279`；`events.rs:785-786`） | 拖時按 `ui_cancel` 取消並吃掉這個輸入（`viewport.cpp:2310-2314`）；視窗失焦丟掉 `mouse_focus`（`:766-772`） | 觸控 Canceled 給空的命中（`PointerInputModule.cs:116-118`） | pointercancel：開了對話框、裝置斷開、平移縮放、開始拖（PE3〔摘要〕） |
| **抓住（capture）** | `PointerCaptureMap`：抓住時 hover 只報那一個，放開或取消自動放（`hover.rs:70-110`、`:183-205`） | `mouse_focus` 就是隱含的抓住 | `pointerPress`／`pointerDrag` 期間事件照送給它 | `setPointerCapture`；觸控是隱含的抓住（PE3 `#implicit-pointer-capture`〔摘要〕） |
| **焦點** | 另一個 crate `bevy_input_focus`：picking 不知道焦點；焦點那邊**選用**依賴 picking，在 `PointerPress` 時發 `AcquireFocus`（`bevy_input_focus/src/pointer_focus.rs:1-49`；`Cargo.toml:78` optional） | key focus 與 mouse focus 分開；按下時另外 grab focus〔未確認行號〕 | selection 是全域一個，和指標狀態分開；按下時只「取消不相干的 selection」，選中由元件自己做（`EventSystem.cs:161-181`；`PointerInputModule.cs:502-510`） | `:focus` 另一層；`mousedown` 的預設動作給焦點〔知〕 |
| **排程** | Input 在 `First`；ProcessInput、Backend、Hover、事件在 `PreUpdate`（`lib.rs:259-275`、`:367-458`） | 輸入事件即時分派；物理 picking 在物理幀 | 每幀 `EventSystem.Update` | 事件循環 |

### 3.2 `<a>` 的狀態對到什麼（使用者點名）

| `<a>` | 意思（HTML `#pseudo-classes`） | Bevy | 本份 |
|---|---|---|---|
| `:hover` | 指標指著它，**或指著它的子孫** | `Hovered`（含子孫，`hover.rs:400-418`）；`DirectlyHovered`（只自己，`:428-436`） | `Hovered`（沿目標路徑含祖先）＋「直接 hover」的查詢（第 4.3 節） |
| `:active` | 從按下到放開「被啟動」；按鈕、連結用 formal activation（按下時開始、放開或動作做完結束） | `PickingInteraction::Pressed` 是「被 hover 且有鍵按著」——**不是** `:active`；`bevy_ui_widgets` 的 `Pressed` 才像 `:active` | 第 9 節 Q3（推薦照 `:active`：從它開始按的那個，按住期間） |
| `mouseover`／`mouseout` | 冒泡 | `PointerOver`／`PointerOut` | `PointerWentOver`／`PointerWentOut`（帶路徑） |
| `mouseenter`／`mouseleave` | 不冒泡；共用的祖先不收 | `PointerEnter`／`PointerLeave`（`events.rs:203-310`，註解直接說「同 web 的 `mouseenter`」） | `PointerEntered`／`PointerLeft`（每個新進／離開的節點各一則） |
| `:focus` | 另一層：焦點鏈 | 另一個 crate `bevy_input_focus` | 不在 picking；`gyo.ui` 的焦點照舊，按下時由消費端決定要不要給焦點（第 6.3 節、Q4） |
| `:visited` | 去過的連結；隱私限制 | 沒有 | 應用層（遊戲記「看過」），不在 Module |

---

## 4. Module 的形狀（提案）

### 4.1 切法與依賴

照 `ui`（函式庫）＋`world_ui`（World 端）的分法；UI 的 backend 放進 `world_ui`（修訂 1：所有 `gyo.ui` 畫面都走 picking，第 6.4 節），2D、3D 的 backend 各一個小單位：

```text
GYO::Math、GYO::Input（只取型別：KeyModifiers）◄── GYO::Picking（函式庫：型別＋純函式的狀態機）
GYO::Picking、GYO::Input、GYO::Window ◄── GYO::WorldPicking（來源側：指標、排程、Message）
GYO::Ui、GYO::Input、GYO::Window、GYO::Camera、GYO::WorldAsset、GYO::WorldPicking ◄── GYO::WorldUi（現有，加依賴 world_picking；內含 UI 的 backend）
GYO::WorldPicking、GYO::Render、GYO::Camera ◄── GYO::SpritePicking（2D 的 backend）
GYO::WorldPicking、GYO::Physics3d、GYO::Camera ◄── GYO::PhysicsPicking（3D 的 backend）
```

| 單位 | 內容 | 依據 |
|---|---|---|
| `picking`（`library_only=yes`） | `PointerId`、`PointerInput`、`PickTarget`、`HitData`、`PointerHits`、`Pickable`、事件型別；**純函式** `StepPicking(state, inputs, hits) → (state', events)`：合併排序、擋住、hover、進出、按、click、拖、取消 | Bevy 的 `PickingPlugin`＋`InteractionPlugin` 的內容；拆成純函式是為了不開 World 就能測（同 `ui` 的 `UiRuntime`） |
| `world_picking`（來源側，`default=no`） | 指標（預設：滑鼠一個）、`MapPointerInput`（`input` → `PointerInput`）、`PickingSet`（Input → Backend → Hover → Events）、`PickingState` Resource、事件的 Message、可選的 `PickingInteraction` 元件 | Bevy `PickingSystems`（`lib.rs:259-275`）、`PointerInputPlugin`（`input.rs:58-80`） |
| `world_ui` 內的 UI backend | 讀元素實體上一幀的版面元件（#482 的 `UiComputedNode`）、寫 `PointerHits`；元素實體上的互動 System（#482 B2）直接收 picking 的事件（修訂 9，第 6.4 節） | Bevy 的 UI backend 就在 `bevy_ui` 裡（`bevy_ui/src/picking_backend.rs`），`bevy_ui_widgets` 的按鈕、滑桿是 picking 的消費者 |
| `sprite_picking`、`physics_picking`（來源側，`default=no`） | 各自讀自己的東西、寫 `PointerHits` | Bevy 的 backend 在各 crate、用 feature 開關（`bevy_sprite/src/picking_backend.rs`、`bevy_picking/src/mesh_picking`）；GYO 沒有 feature，用小單位代替（第 9 節 Q6） |

`picking` 不依賴 `ui`、`render`、`physics_3d`；`ui` 不依賴 `picking`（UI-1 照舊：`world_ui` 翻成 `ui` 自己的型別）。`world_ui` 依賴 `world_picking`（帶 `world_ui` 的 World 一定帶 picking）；刪掉 `sprite_picking` 或 `physics_picking`，其他照常（§1-8）。

### 4.2 Pointer 層

```cpp
namespace GYO::Engine::Picking {

// A pointer's stable identity (Bevy's PointerId): the mouse, a touch, or one the author drives (a gamepad's
// virtual cursor, a test).
struct PointerId final {
    enum class Kind : std::uint8_t { Mouse, Touch, Custom };
    Kind kind = Kind::Mouse;
    std::uint64_t index = 0;   // Touch: the platform's finger id; Custom: the author's number
};

enum class PointerButton : std::uint8_t { Primary, Secondary, Middle };

// Where a pointer is: a window (render target) and a position in its logical pixels (input's CursorPosition).
struct PointerLocation final {
    Kernel::EntityId window{};
    Math::Vec2 position{};
};

// One input to a pointer (Bevy's PointerInput / PointerAction), in order per pointer.
struct PointerInput final {
    PointerId pointer;
    PointerLocation location;               // after the action
    enum class Action : std::uint8_t { Press, Release, Move, Cancel } action;
    PointerButton button = PointerButton::Primary;   // Press, Release
    Math::Vec2 delta{};                     // Move
    Input::KeyModifiers modifiers{};        // at the time of the action (I4-ui: Shift+drag splits a stack)
};
}
```

- **手把**：不內建。作者寫一個 `Custom` 指標的 `PointerInput`（Bevy 同，`lib.rs:28-30`）。
- **觸控、筆**：`input` 現在沒有觸控與筆；`input` 加上時，`MapPointerInput` 的預設對應加 `Touch`，形狀不變。筆在 SDL 與 Bevy 都當滑鼠或觸控送〔未確認 SDL 細節〕，先不另設 `Kind`（DOM 的 `pointerType`＝pen 要時再加一個列舉值，不改其他欄位）。
- **修飾鍵**：Bevy 的 `PointerInput` 沒有，作者讀 `ButtonInput<KeyCode>`；本份放進來，因為拖開始那一刻的 Shift 要和開始的事件綁在一起（#474 第 9.3 節 (4)）。小偏離，膠水 0。
- **預設對應** `MapPointerInput`：滑鼠 → `Mouse` 指標；`CursorLeft`、視窗失焦（`KeyboardFocusLost`）→ `Cancel`（Godot 失焦丟掉 `mouse_focus`，`viewport.cpp:766-772`）；**拖著時按 Esc → `Cancel`，而且這個 Esc 不再給 `world_ui` 當「取消」**（Godot 拖時 `ui_cancel` 取消並 `set_input_as_handled`，`viewport.cpp:2310-2314`；不吃掉的話 Esc 會同時取消拖與關掉背包）。可關（`defaultInputMapping`），同 `world_ui` 的 UI-6。修訂 6：開關與「拖時取消用哪個鍵」都是設定資料檔裡的值（第 4.6 節），程式碼裡不寫 Esc。

### 4.3 backend 層

```cpp
// What a pointer is on: an entity (Q1 = B; gyo.ui elements are entities, #482). Same as Bevy.
using PickTarget = Kernel::EntityId;

struct HitData final {
    Kernel::EntityId camera{};
    float depth = 0.0F;                    // only compared within one PointerHits group's order
    std::optional<Math::Vec3> position;    // the backend says which space
    std::optional<Math::Vec3> normal;
};

// How a target takes part (Bevy's Pickable): a component on the entity; the backend copies it into the pick (or the
// default when the entity has none). gyo.ui's "pickable": false is written as this component at spawn (#482).
struct Pickable final {
    bool blocksLower = true;
    bool hoverable = true;
};

// Sorting between groups: the larger first (Bevy's f32 order without its +0.5).
struct PickOrder final {
    std::int32_t camera = 0;   // the camera's order
    std::int32_t layer = 0;    // 0: the camera's world; 1: UI drawn over it
    std::int32_t within = 0;   // UI: the root's order
};

struct PointerHits final {   // a Message
    PointerId pointer;
    PickOrder order;
    std::vector<std::tuple<PickTarget, HitData, Pickable>> picks;   // unordered
};
```

- **合併排序**：照 Bevy：同一個指標的所有 `PointerHits`，先照 `order` 由大到小，同 `order` 內照 `depth` 由小到大；從最上面往下走，`hoverable` 的進 hover，遇到 `blocksLower` 就停（`hover.rs:226-299`）。
- **偏離 Bevy 的一處**：`order` 用三個整數，不用 `f32`。Bevy 的 `f32` 是為了讓 UI 排在同一台相機的世界之上而加 0.5，註解自己寫「目前最好的辦法」（`backend.rs:110-115`）。GYO 的 `UiRoot` 還有 `order`（同一台相機上多份 UI 的先後，UI 頁第 4.6 節），一個 0.5 裝不下，用 `(camera, layer, within)` 直接表達。膠水：0；接合點：backend 填三個數。
- **target 只有實體（Q1＝B，修訂 9）**：UI 元素照 #482 B 是實體，`ChildOf` 接到 `UiRoot` 那個實體，target 與冒泡完全照 Bevy（`backend.rs:93-99`；UI backend 照 `bevy_ui/src/picking_backend.rs`）。修訂 2 之前的「實體＋part（元素 id＋清單列的路徑）」與「`Pickable` 跟著每個 pick 報」都拿掉。清單裡的格是列實體，「哪一格」讀列實體上的元件。
- **射線**：Bevy 的 `RayMap` 每台相機每個指標算一條射線給射線類 backend 共用（`backend.rs:231-320`）。GYO 的 `camera` 已有 `ViewportToWorld`；3D、2D backend 各自呼叫即可。第二個射線類 backend 出現時再收成共用的 Resource（現在只有 physics 一個）。

### 4.4 狀態與事件層

**狀態**（`PickingState` Resource，每個指標一份）：

| 欄位 | 內容 | 對照 |
|---|---|---|
| `hovered` | 這一幀 hover 的 target（已排序、已擋住），通常一個；有 `blocksLower=false` 時可以多個 | Bevy `HoverMap`（`hover.rs:64`） |
| `previousHovered` | 上一幀的 | Bevy `PreviousHoverMap`（`hover.rs:69`） |
| `pressed[button]` | 這個鍵按下時 hover 的 target、按下的位置與時間；放開或取消時清 | Bevy `PointerButtonState::pressing`（`events.rs:622-640`）；uGUI `pointerPress`；Godot `mouse_focus` |
| `dragging[button]` | 拖的來源、起點、最後位置 | Bevy `DragEntry`（`events.rs:599-618`） |
| `dragOver[button]` | 正被拖過的 target | Bevy `dragging_over` |
| `captured` | 抓住的 target（抓住時 hover 只報它） | Bevy `PointerCaptureMap`（`hover.rs:70-110`） |

**查詢**（純函式，UI 與 2D、3D 一樣用）：`Interaction(state, target) → None | Hovered | Pressed`；`IsHovered(state, target)`（含子孫：沿 hover 的路徑往上比，同 `:hover`）；`IsDirectlyHovered`。實體想用一般的變更偵測的，掛可選的 `PickingInteraction` 元件，`world_picking` 只在值變時寫（Bevy `Hovered` 也是作者掛了才更新，`hover.rs:400-418`、`:445-480`）。

**事件**（Message；每則帶 `pointer`、`location`、`target`、`path`、`hit`）：

| 本份 | Bevy | DOM | 何時 |
|---|---|---|---|
| `PointerWentOver` / `PointerWentOut` | `PointerOver` / `PointerOut` | `pointerover` / `pointerout` | 最上層的 target 換了；`path` 是整條祖先鏈（冒泡） |
| `PointerEntered` / `PointerLeft` | `PointerEnter` / `PointerLeave` | `pointerenter` / `pointerleave` | 路徑上新進／離開的每個節點各一則；共用的祖先不收（`events.rs:203-310`） |
| `PointerPressed` / `PointerReleased` | `PointerPress` / `PointerRelease` | `pointerdown` / `pointerup` | 按、放；`Released` 給上一幀 hover 的（Bevy 的理由：觸控放開那幀 hover 已經沒有，`events.rs:805-809`） |
| `PointerClicked{count}` | `PointerClick{count}` | `click`（`detail`） | 放開時在按下的那個上、**而且沒有成為拖**（第 9 節 Q5） |
| `PointerMoved` | `PointerMove` | `pointermove` | 移動且 hover 著 |
| `DragStarted` / `Dragged{distance, delta}` / `DragEnded{distance}` | `PointerDragStart` / `PointerDrag` / `PointerDragEnd` | `dragstart` / `drag` / `dragend` | 按住、移超過門檻；之後每次移動；放開或取消 |
| `DragEntered` / `DraggedOver` / `DragLeft`（帶 `dragged`） | `PointerDragEnter` / `PointerDragOver` / `PointerDragLeave` | `dragenter` / `dragover` / `dragleave` | 拖著經過別的 target |
| `Dropped{dropped}` | `PointerDragDrop{dropped}` | `drop` | 拖著時放開，放在 hover 的 target 上（不在任何 target 上就沒有這則） |
| `PointerCancelled` | `PointerCancel` | `pointercancel` | 取消（失焦、離開視窗、拖時 Esc、觸控取消）；拖著時另送 `DragEnded`（沒有 `Dropped`） |

- **一幀內的順序**照 Bevy（`events.rs:766-786`）：Out → Left → DragLeft；DragEntered → Entered → Over；每次移動 DragStarted → Dragged → DraggedOver → Moved；每次按放 Pressed／Clicked → Released → Dropped → DragEnded → DragLeft；Cancelled 之後那個指標沒有別的事件。
- **冒泡：兩種都發（Q2＝C，修訂 3）**。同一個事件型別同時當 Message 與 Trigger 的事件，照 Bevy 的順序先 trigger、再寫 Message（`events.rs:1112-1113`，click 那一處；其他事件同）：
  - **Message 那一路**：每則帶 `path`＝「target 往上沿 `ChildOf` 的祖先」（Q1＝B：UI 元素也是實體，修訂 9）。讀的人一次看到這一幀所有指標的所有事件，自己沿 `path` 找誰處理（`for (step : event.path)`）。適合「每幀把所有事件掃一遍」的 System，例如背包頁的拖放。
  - **observer 那一路**：`Trigger(event, target 實體)`，Kernel 沿 `ChildOf` 往父送，observer 可以停止往上（Bevy `On::propagate(false)`，`bevy_ecs/src/observer/system_param.rs:130-139`；同一個實體上其餘的 observer 照跑）。適合「在一個面板或物件上掛一個 observer，子孫被點都收到」。
  - **哪些事件傳播**：照 Bevy 的 `PointerTraversal`（`events.rs:115-155`），Entered／Left 不傳播（`Pointer::without_propagate`，`:97-104`；同 DOM 的 enter/leave 不冒泡），其他都傳播。
  - **傳播的終點**：Bevy 走完 `ChildOf` 之後再送到指標所在的視窗實體（`events.rs:148-153`）。GYO 的視窗不是實體（`window` 的事件是 Message，`engine/modules/window/include/engine/window/Window.hpp:84-128`），所以停在 `ChildOf` 的最上層；要對整個視窗反應的，讀 Message。
  - **UI 也從被指的元素開始傳（Q1＝B，修訂 9）**：元素是實體，傳播從被指的元素沿 `ChildOf` 經過容器、畫布到 `UiRoot` 那個實體，和 2D、3D 同一條路。
  - **和 Kernel 傳播研究 #481 的對應**：#481 推薦的 D 讓事件型別宣告 `PropagateAlong = ChildOf`；`PointerEntered`／`PointerLeft` 是獨立型別、不宣告就不傳；observer 用 `StopPropagation()`；想知道最初被指的是誰用 `OriginalTarget()`（#481 第 4 節）。picking 的三項需求 #481 都對上了。
  - **picking 需要 Kernel 提供的**（Kernel 卡的範圍，不在本線）：Trigger 的事件型別能宣告「沿 `ChildOf` 傳播」與「這一則不傳播」；observer 能停止往上；Deferred 與 Immediate 的 Trigger 都要（`Params.hpp:589`、`WorldExecutor.hpp:126`）。picking 在 `PreUpdate` 的 System 裡用 `Commands` 的 Deferred Trigger（同 Bevy 的 `commands.trigger`）。
- **滾輪**（`PointerScroll`）：不在本次範圍（沒有點名的需求）；形狀和其他事件同，要時加一個 `Action::Scroll` 與一則事件。

**排程**（`world_picking` 的公開 set `PickingSet`，都在 `PreUpdate`、`input` 的 set 之後）：`Input`（`MapPointerInput`）→ `Backend`（各 backend）→ `Hover`＋`Events`（`StepPicking`）。`world_ui` 的 `UpdateUi` 排在 `PickingSet` 之後（第 6.1 節）。作者在 `Update` 讀得到同一幀的事件（同 `UiAction`）。

### 4.5 作者能換什麼

| 能換的 | 怎麼換 | 預設 |
|---|---|---|
| 指標從哪來（加手把游標、測試注入） | 寫 `PointerInput`；或關掉 `defaultInputMapping` 全部自己寫 | 滑鼠 |
| 用哪些 backend | 帶哪幾個 backend 單位；自己寫一個（讀位置、寫 `PointerHits`，Bevy 說約 100 行，`lib.rs:73-76`） | 不帶任何 backend（同 Bevy，`lib.rs:127-129`） |
| 誰擋誰、誰不收 | `Pickable`；UI 文件裡 `pickable: false`（第 6.2 節） | 擋住、可 hover |
| 拖的門檻、連擊間隔、開關、預設對應 | 作者的設定資料檔（第 4.6 節），只寫要改的欄位；執行中改 `PickingSettings` Resource | Engine 的預設資料檔：門檻 10 邏輯像素（Q5）、連擊 500 ms（照 Bevy `lib.rs:355`）、全開 |
| 拖放的意思、能不能放、拖的預覽 | 遊戲讀事件與狀態自己做 | —（第 5.6 節） |

### 4.6 設定的資料檔（修訂 6）

使用者的規則：picking 的預設值都放在資料；Engine 附一份預設資料檔，作者沒寫就用它、寫了就覆蓋；程式碼裡不寫數字（理由 AGENTS §1-10）。

**GYO 已有的同型做法**：`world_performance_overlay` 的 Engine 自己的文件 `data/performance_overlay.ui.json`，在建置時轉成位元組放進程式（`engine/modules/world_performance_overlay/CMakeLists.txt:4-9`）；作者在設定裡給自己的資產 id，空的就用 Engine 那份（`engine/modules/performance_overlay/include/engine/performance_overlay/PerformanceOverlay.hpp:30-32`）。picking 照這個做，不另發明。

**兩份檔，各歸各的 Module**（`ui` 不依賴 picking，第 4.1 節）：

| 檔（暫名） | 放在 | 內容 | 預設值 |
|---|---|---|---|
| `world_picking/data/picking.settings.json` | `world_picking` | `enabled`、`hover_enabled`、`default_input_mapping`、`drag_threshold`（邏輯像素）、`multi_click_interval`（毫秒）、`cancel_drag_key`（拖時取消的鍵） | `true`、`true`、`true`、10（Q5）、500（Bevy `lib.rs:355`）、`"Escape"`（Godot 的 `ui_cancel`） |
| `world_ui/data/ui_pointer.defaults.json` | `world_ui` | `gyo.ui` 裡和指標有關、文件沒寫時用的值：canvas 的 `hover_moves_focus`（Q4-補）、按鈕的 `activate_on`（Q7） | `hover_moves_focus` 為 `false`（Q4-補已定 A）；`activate_on` 為 `"release"`（Q7 已定） |

**怎麼讀**：

1. 開 World 時先讀 Engine 那份（在程式裡，一定讀得到），再讀作者那份（設定裡給資產 id；空的就沒有），作者寫了的欄位蓋掉 Engine 的。逐欄覆蓋，作者只寫要改的。
2. Engine 那份必須寫齊所有欄位；寫齊由測試檢查（讀 Engine 那份、每個欄位都有）。程式碼裡的設定型別沒有預設值，只有「從資料填」一條路，所以沒有 c 的備援值。
3. 作者那份有不認得的欄位、型別不對、值超出範圍（例如門檻是負的）：回 `Result` 的錯誤，說哪個檔哪個欄位（§1-9）；不偷偷退回 Engine 的值。
4. 讀進來之後放進 `PickingSettings` Resource；執行中要改（例如遊戲的設定選單）就寫這個 Resource。`picking` 函式庫的 `StepPicking` 收設定當參數，不自己讀檔。
5. `ui_pointer.defaults.json` 同樣的讀法；`gyo.ui` 文件的 canvas、元素沒寫那個欄位時，`world_ui` 用它的值。

**未確認**：作者那份走 `world_asset` 的資產時，第一幀之前是否一定讀完。performance overlay 的文件可以晚一點出現，picking 的設定在第一幀的 `PreUpdate` 就要用；P2 的宣告要先查 `world_asset` 的載入時點，讀不到時是「等讀完才開始 picking」還是「先用 Engine 的」（後者等於多一段備援，要交使用者看）。

---

## 5. 判斷與理由（卡片照 L17 判的部分）

「卡片照 L17 判」＝本卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可以推翻。

1. **三層照 Bevy**：Pointer → backend → 狀態與事件。四家裡只有 Bevy 與 uGUI 把 backend 抽成介面、可並存；Godot 是「GUI 一套＋物理一套」寫死在 Viewport 裡，加第三種要改引擎。使用者要「2D、3D、UI 共用」，就是 Bevy／uGUI 這一型。
2. **合併排序照 Bevy，不照 Godot 的分層**：Godot 的「GUI 先、沒吃掉再給物理」等於 UI 永遠在 3D 之上；Bevy 與 uGUI 用相機的 order 讓「畫在上面的先收」，畫中畫、多視窗也成立。
3. **事件名照 N22 改成過去式**，對照表在第 4.4 節；意思一對一照 Bevy。
4. **狀態機做成純函式**：Bevy 的 `pointer_events` 是 System，測它要開 App；GYO 的 `ui` 已經是「純 runtime＋World 端」的分法，照同一個分法，`picking` 不開 World 就能測每個事件順序。
5. **hover 用上一幀畫出來的版面**：Bevy 的 UI backend 讀 `UiStack` 與 `ComputedNode`，那是上一幀 `PostUpdate` 排版的結果（`bevy_ui/src/picking_backend.rs:99-106`）；玩家點的是看到的東西。GYO 照 #482 B 由 layout System 把上一幀的版面寫在元素實體的 `UiComputedNode` 上（修訂 9；修訂 9 前是 `UiRootState` 留一份），UI backend 讀它，不必像 `client_main.cpp:157-176` 那樣再算一次。
6. **拖放不帶資料、不詢問能不能放、不管預覽**：Bevy 與 uGUI 都這樣（被拖的就是那個 target，`events.rs:483-534`；`StandaloneInputModule.cs:181-184`）；Godot（`Variant`＋`can_drop_data`＋`set_drag_preview`）與 DOM（`DataTransfer`＋`dragover` 取消）帶資料，是因為它們的拖要跨 Control、跨程式（DOM 能拖檔案進來）。遊戲裡被拖的東西就在 World 裡，target 就是身分；「能不能放」是遊戲規則（#474 第 4.3 節：Match 才知道放不放得進），放在 Module 裡會變成第二套規則。主參考與 uGUI 一致，所以不列成問題；要改成 Godot 式時，加一個「詢問」的 observer 就好，不推翻其他形狀。
7. **抓住（capture）照 Bevy 做進來**：滑桿已經在用（`capturedElement`），拖的時候也要（游標出了格子，事件還是那個拖）。

---

## 6. 和現有東西的分界

### 6.1 `world_ui` 與 `HitTestUiLayout`

| 現在 | 之後 | 批 |
|---|---|---|
| `HitTestUiLayout` 回最上面一個（走文件的命中） | 隨 #482 B2 的「走文件路徑退場」一起退場或只留給純函式的測試；picking 之後命中由 UI backend 做 | #482 B2 |
| UI 的 backend 不存在 | `world_ui` 裡加一個 backend System：讀每個元素實體上一幀的版面元件（#482 B1 的 `UiComputedNode{bounds, clip, order}`）與 `UiRoot` 的視區、`scaleFactor` → 把指標換成視區像素（現在只在 `WorldUiModule.cpp:294-297`，搬成公開函式）→ 寫 `PointerHits{order=(相機 order, 1, root.order)}`；只報 `acceptsInput` 的根底下的元素；照 Bevy `bevy_ui/src/picking_backend.rs` | P3 |
| 輸入給每個 `acceptsInput` 的根，不遮擋（UI-RC3） | 指標只到 picking 說的最上層（擋住），鍵盤照舊給每個 `acceptsInput` 的根。這就是 UI-RC3 寫的「照 Bevy 的 picking 加」 | P4 |
| `UiRuntime::Update` 自己做命中（`UiRuntime.cpp:1213-1282`） | #482 B2 把互動搬到元素實體上的 System（焦點存實體、按鈕、滑桿、文字框）；P4 讓這些 System 的指標輸入改成 picking 的事件與狀態，行為照 Q3、Q4、Q4-補、Q7 | #482 B2、P4 |

### 6.2 `fixed_step_list` 禁互動規則（`UiValidation.cpp:334-336`）與 `pickable`

- **規則不動**。它禁的是「可互動元素」＝會拿焦點、有自己行為的 button／slider／text_field；picking 的 target 不必是可互動元素。清單裡的格是 panel＋text 的列實體（#482 B：清單照長度加減列實體），UI backend 一樣報它們。所以 #474 第 9.3 節 (1) 不必放寬這條規則。
- **`pickable` 欄位**：任何元素可以寫 `"pickable": false`＝它和子元素都不被命中（生成元素實體時寫成 `Pickable` 元件，修訂 9）（Bevy `Pickable::IGNORE`，`lib.rs:236-256`；Godot `MOUSE_FILTER_IGNORE`，`control.h:93`）。要它的原因：拖的框、tooltip 畫在最上層、跟著游標，不標的話放下的目標會是它自己（#472 修訂 1 第 3.7 節第 6 條已經推過同一件事，`6ea5b0f72`）。只做 IGNORE 一種；Bevy 的另兩種組合（擋住但不收、收但不擋）沒有點名的需求，要時把欄位換成物件、舊值照讀。
- **版本**：`gyo.ui` 的資料契約改了，照 v2、v3 的先例升版。#472 正在把版本升到 4（`ui-wrap-binding-declaration.zh-Hant.md` 第 101 行）。**協調事項（交主會話）**：`pickable` 若在 #472 合併前定案，可以併進 4；否則是 5。本卡不改 #472。

### 6.3 焦點（focus）

| 層 | 誰的 | 內容 |
|---|---|---|
| hover、pressed、拖 | `picking` | 指標的事 |
| 焦點（`focus_order`、Tab、方向鍵、Enter） | `ui`（每份文件一個，UI 頁第 4.1、4.5 節） | 鍵盤與手把的事；picking 不讀也不寫 |
| 「按下時給焦點」 | 消費端（`world_ui`） | 讀 picking 的 `PointerPressed`，在那份文件裡把焦點給被按的可互動元素 |
| 準星互動（看著門按 E） | 焦點卡（#473）與遊戲 | 不經 picking：它不是指標，是視線；Bevy 也沒有把準星做成指標 |

依據：四家都把焦點和指標分開——Bevy 是兩個 crate、方向是「焦點選用依賴 picking」（`bevy_input_focus/src/pointer_focus.rs:1-49`）；uGUI 的 selection 是全域一個、和指標狀態分開（`EventSystem.cs:161-181`）；Godot 的 key focus 和 mouse focus 是兩個欄位；DOM 的 `:focus` 和 `:hover` 是兩層。**GYO 現在的「指標移過去就給焦點」（`UiRuntime.cpp:1219`）是 master 的行為，四家的一般元件都不這樣**——第 9 節 Q4。例外是選單：Godot 的 `PopupMenu` 用同一個索引表示 hover 與鍵盤選中，WAI-ARIA 的 menubar 範例在選單已有焦點時讓 hover 搬動焦點（修訂 5，第 9 節 Q4-補）。

研究 #471 的 4.3.3「hover＝焦點已在 `gyo.ui`」：對清單裡的格本來就不成立（#474 第 9.3 節已指出）；picking 之後 hover 由 picking 給，這句改成「hover 由 picking 給，焦點由 `ui` 給」。

### 6.4 一般 `gyo.ui` 畫面全部走 picking（修訂 1，使用者追加範圍）

使用者原話：「對了剛才的那個picking Module，UI（例如：main menu之類的）是否可用也考慮在內。」（side chat 2026-12-10，主會話轉交並核對過 transcript）。範圍：主選單、暫停、設定、商人、倉庫這一類一般畫面的按鈕、滑桿、文字框、清單，能不能全部改走同一個 picking Module——`gyo.ui` 只當一個 backend，現在的「按下觸發」與滑桿的 `capturedElement`（`UiRuntime.cpp:1213-1282`）改接 picking 的狀態與事件。

**結論：可以，而且應該全部走同一條路。** 只讓背包的拖放走 picking、按鈕仍走 `UiRuntime` 自己的命中，會有兩套命中規則同時存在（同一個游標，背包的格說「在 A 上」，按鈕說「在 B 上」），「上層的 UI 擋住下層」（UI-RC3）也只對一半成立。Bevy 的 `bevy_ui_widgets` 的按鈕、滑桿都是 picking 事件的消費者（`bevy_ui_widgets/src/button.rs:63-90`；`slider.rs:267`、`:383`、`:405`、`:448`、`:560`），沒有第二條指標的路。

**Q1＝B 之後的做法（修訂 9）**：兩個結論（一般畫面全部走 picking；指標走 picking、鍵盤與手把走焦點）不變。做法改成：按鈕、滑桿、文字框的行為在 #482 B2 搬到元素實體上的互動 System（同 Bevy 的 `bevy_ui_widgets`），P4 讓它們直接收 picking 的事件與狀態——沒有「`world_ui` 翻成 `ui` 的型別」那一層，`UiPointerInput` 不需要。下表「誰處理」寫的「互動 System」就是 #482 B2 的那些 System。第 6.4.2 節的行為差異不變；第 6.4.3 節的測試在 #482 B2 先搬到 World 上（判定不變），P4 再在搬好的測試上改。

#### 6.4.1 拆成兩條路：指標走 picking，鍵盤與手把走焦點

主選單一類畫面同時要滑鼠與鍵盤／手把。兩條路各自獨立、同時存在（DOM 的 `:hover`／`:active` 與 `:focus` 可以同時成立）：

```text
滑鼠／觸控／手把游標 ─► world_picking ─► PointerHits（world_ui 的 UI backend）─► hover・pressed・事件（target＝元素實體）
                                                                                  │
                                                                                  ▼
鍵盤／手把方向鍵 ─► MapUiInput ─► UiInput（焦點前後、調整、確定、取消、文字編輯）──► 元素實體上的互動 System（#482 B2）─► UiAction
```

| 動作 | 走哪條路 | 誰處理 | 對照 |
|---|---|---|---|
| 游標移到按鈕上（hover） | picking | 互動 System 畫 `hovered` 外觀（Q4） | Bevy `Hovered`；`:hover` |
| 在按鈕上按下、放開 | picking | 互動 System 收 target 是按鈕實體的 Click → `UiAction`（觸發時點：Q7） | Bevy `button.rs:63-90`；Godot `BaseButton` |
| 在滑桿上按下、拖 | picking（按下時抓住，拖時一直給它） | 互動 System 照指標的 x 算值 → `UiAction` | Bevy `slider.rs:267-560`；現在的 `capturedElement` |
| 在文字框上按下 | picking | 互動 System 開始編輯、游標放在點到的字之間（照現在） | 瀏覽器的 `mousedown` 放游標〔知〕 |
| Tab／Shift+Tab、↑↓ | 焦點 | 互動 System 照 `focus_order`（#482：查表，焦點存實體） | Bevy `bevy_input_focus/src/tab_navigation.rs:388-401` |
| ←→ 調滑桿 | 焦點 | 互動 System（照現在） | — |
| Enter（確定） | 焦點 | 按下有焦點的按鈕、開始／送出編輯（照現在） | Bevy `button.rs:40` 的鍵盤路（`FocusedInput<KeyboardInput>`） |
| Escape | 焦點（畫布的 `cancel_action`）；**拖著時**是 picking 的取消、而且這個 Esc 不給焦點那邊 | 第 4.2 節 | Godot `viewport.cpp:2310-2314` |
| 手把方向鍵移焦點 | 焦點（`UiInput` 已是中性的，UI 頁第 2.2 節） | 作者的對應 | Bevy `directional_navigation` |
| 手把的虛擬游標 | picking（`Custom` 指標） | 作者寫 `PointerInput` | Bevy `lib.rs:28-30` |
| 按下時給焦點 | picking → 焦點 | 互動 System 收到「在可互動元素 X 上按下」→ 焦點給 X，並把焦點框藏起來 | Bevy `pointer_focus.rs:29-51`（按下發 `AcquireFocus`、`InputFocusVisible=false`）；Godot 點一下藏焦點（`viewport.cpp:1962-1966`） |

**`world_ui` 的 Tab／Shift+Tab（`WorldUiModule.hpp:7-10`）放在焦點那一邊，不搬進 picking。** Tab 是鍵盤導覽，和指標無關；四家都放在焦點側（Bevy 的 Tab 在 `bevy_input_focus`，不在 `bevy_picking`）。`MapUiInput` 的鍵盤對應整段照舊，只拿掉它寫指標的五行（`WorldUiModule.cpp:175-179`）。

**`ui` 仍不依賴 `picking`**（UI-1 照舊）：Q1＝B 之後互動 System 在 `world_ui`（#482 B2），`world_ui` 依賴 `world_picking`；`ui` 留下純函式（`ResolveElementReads`、`ApplyTextInput`、`QuantizeSlider` 等，#482 第 6.2 節），不碰 picking。`UiInput` 的五個指標欄位在 P4 拿掉（修訂 9 前的 `UiPointerInput` 不需要）。

**焦點框什麼時候畫**：照 Bevy `InputFocusVisible`（`bevy_input_focus/src/lib.rs:192`）與 Godot 的 `hide_focus`：指標按下時藏、焦點鍵（Tab、方向鍵）一按就顯示。焦點的狀態（#482 B2 起存在實體上）加一個 `focusVisible`；`focused` 外觀只在它為真時畫。這樣「鍵盤焦點在『開始』、滑鼠指著『設定』」時，滑鼠一按，焦點框就跟著消失，不會兩個標記並存造成混淆。

#### 6.4.2 遷移後的行為差異

| 行為 | 現在 | 之後 | 由誰定 |
|---|---|---|---|
| 指標移過按鈕 | 焦點移到它，畫 `focused` | 焦點不動，畫 `hovered`（沒寫就是 `normal`） | Q4 |
| 按鈕觸發 | 按下時 | 預設放開時（在同一個按鈕上放開才算），可逐個元素改成按下 | Q7 |
| 按下、移出按鈕、放開 | 已經觸發（按下時） | 不觸發（Q7＝A） | Q7 |
| 滑桿 | 按下時跳到點的位置並抓住，按住移動改值，放開放掉 | 同；抓住改用 picking 的抓住（第 4.4 節），游標移出滑桿仍一直改值 | 照現在 |
| 文字框 | 按下開始編輯、放游標；在別處按下結束編輯 | 同 | 照現在 |
| 兩份文件疊著（例：暫停選單蓋在 HUD 上，兩份都 `acceptsInput`） | 一次點擊兩份都收到 | 只有最上面那份收到（picking 的擋住）；鍵盤照舊給每個 `acceptsInput` 的根 | UI-RC3 的條件成立 |
| 清單裡的格 | 拿不到 hover、不能點 | 有 hover、點擊、拖放事件（picking 的 target）；仍不能拿焦點（禁互動規則不動，第 6.2 節） | 第 6.2 節 |
| 指標在畫面外、視窗失焦 | `pointerAvailable=false` | picking 的 `PointerCancelled`；抓住的滑桿放掉 | 第 4.2 節 |

#### 6.4.3 對既有測試的影響

照「改判定的檢證」五點，在 P4 的實作 PR 逐條寫；這裡先列範圍（讀 `gyo2` `7cebae38c` 的測試）。**Q1＝B（修訂 9）**：`RuntimeTests` 17、`TextFieldTests` 10、`TextPlacementTests` 10 案先在 #482 B2 搬到 World 上（判定不變，#482 第 7 節 B）；下表的影響在 P4 作用在搬好之後的測試上，「輸入改寫法」改成「測試注入 `PointerInput`、讀 picking 的事件」。行號是搬家前的，P4 宣告時照搬家後的重列。

| 測試 | 影響 | 種類 |
|---|---|---|
| `RuntimeTests.cpp:309`「static pointer does not steal keyboard focus」 | 現在驗「指標移動把焦點移到另一個按鈕」；Q4＝A 後指標移動不動焦點，**判定反過來** | 改判定（原本守的性質：指標停著不搶焦點——仍守；放寬的面：移動不再給焦點；收緊的面：hover 的外觀另測） |
| `RuntimeTests.cpp:373`「wraps focus and quantizes typed slider actions」的滑桿後半 | 判定不變（按下跳到最大值 1.5、放開放掉抓住），輸入改成注入 `PointerInput` | 只改輸入的寫法 |
| `TextFieldTests.cpp:295`「discards its edit when … the pointer leaves」 | 「指標移過別的元素不結束編輯」照舊成立（Q4＝A 下更是如此）；最後「在按鈕上按下結束編輯並觸發 go」——Q7＝A 時 go 要等放開 | 加一個放開；判定不變 |
| `TextPlacementTests.cpp:126`「a press puts the caret between the glyphs」 | 判定不變（文字框仍在按下時放游標），輸入改寫法 | 只改輸入的寫法 |
| `WorldUiTests.cpp:309`「a click in logical pixels hits the button」 | 縮放的判定不變；`Click()` 只送按下（`WorldUiTests.cpp:125-128`），Q7＝A 時要加 `Release()` | 改測試的輔助函式；判定不變 |
| `WorldUiTests.cpp:571`「the frame's input goes to every root … do not occlude」 | **判定反過來**：點擊只到最上面的根（`[ui-world-broadcast]` 改成驗遮擋）；鍵盤那半（`[ui-world-accepts-input]`）照舊 | 改判定（UI-RC3 寫明的條件成立） |
| `WorldUiTests.cpp:613`「the lobby … keys, clicks and the input method drive it」 | 點擊的部分 Q7＝A 時要放開 | 加放開；判定不變 |
| `object_fps_pvp` 的 `ClientTests.cpp:645`、`:669` 等的左鍵 | 是射擊（遊戲的指標鎖定），不是 UI；不受影響。其餘點 UI 的 Client 測試在 P4 宣告時逐個查 | 待 P4 宣告列全 |
| 突變 `ui-pointer-not-scaled`（`find` 指 `WorldUiModule.cpp:296`）、文字框游標的突變（`find` 指 `CaretFromPointer` 那行） | 程式搬家，`find` 要跟著改；照 D184 只重跑 find 在改動範圍的 | 改 `find` |

總數：改判定的 2 個、加放開或改輸入寫法的 5 個；其餘 `ui`／`world_ui` 的測試（版面、文字、繪製、資料契約、失敗）不碰指標，不受影響。

---

## 7. 遷移路徑

| 現在要等的 | 接上哪一批之後 | 怎麼接 |
|---|---|---|
| #474 I4-ui 第二段：拖放（`Move`／`Split`／`Drop`）、Shift 拖、拖著的框、tooltip 接 hover、倉庫頁拖放 | P1＋Kernel 傳播（#481 的實作）＋P2＋#482 的實作＋P3（修訂 4、9） | 背包頁讀 `DragStarted`／`Dropped`／`DragEnded`／`PointerCancelled` 與 `PickingState` 的 hover；格＝列實體（讀列實體上的元件，#482 第 6.4 節；修訂 9 前是路徑裡的 `listItem`）；Shift 讀事件的 `modifiers`；拖的框寫 `pickable: false`，位置用 #472 的「位置由 binding 決定」；門檻與取消照 picking，I4-ui 不另設（#474 第 4.3 節最後一列已這樣寫） |
| #472 拿掉的 pointer 那一半 | P3 | `pickable` 欄位與版本號照第 6.2 節協調；#472 第 6 節第 6 項（位置每幀跟著游標）不變 |
| UI-RC3（根之間遮擋） | P4 | 第 6.1 節；改 UI 頁的 UI-RC3 為「已照 picking 做」 |
| 一般畫面（主選單、暫停、設定、商人、倉庫）的按鈕、滑桿、文字框 | P4 | 第 6.4 節；畫面的 `gyo.ui` 檔不必改（`hovered` 沒寫就是 `normal`），遊戲讀的 `UiAction` 不變（#482 B 另加元素實體）；行為變的是觸發時點、焦點不跟指標、選單可合一（Q4、Q4-補、Q7） |
| hover 外觀（按鈕的 `background.hovered`） | P4，視 Q4 | Q4＝A 時加 `hovered` 狀態，`focused` 仍給鍵盤焦點；沒寫 `hovered` 時退回 `normal`（照「前一個狀態」的退回規則，UI 頁第 4.1 節） |
| Client 的診斷 `HitAt`（`client_main.cpp:157-176`） | #482 B2 | #482 B2 的「產品三處＋`HitAt`」處理；P3 之後也可以改讀 `PickingState` |
| 2D 遊戲、3D 物件被指 | P5、P6 | 帶 `sprite_picking`／`physics_picking` 就有；沒有點名的產品使用 |

**I4-ui 的時程**：第一段（頁、Tab、tooltip 的純函式、存檔操作）不依賴 picking，照現在做。第二段等 P3；P3 等 P2（P2 等 #481 的實作）與 #482 的實作。修訂 9 的基準是 P3 等 #482 的 B1＋B2（約 60 h），所以第二段的開始時點由 #482 那條線決定；改成只等 B1 的話可以提早約 30 h（第 8 節「待協調」）。P4 不擋 I4-ui（背包開著時只有背包那份文件收輸入；HUD 是 `acceptsInput=false`，不需要遮擋），可以和 I4-ui 第二段並行或排在它之後。P3 到 P4 之間有一段時間兩套命中並存（背包的格走 picking、按鈕仍走 #482 B2 的互動 System 自己的命中），P4 合併後只剩一套；建議 P4 緊接 P3。

---

## 8. 分批與估時

| 批 | 內容 | 上段／下段 | 模型／檔位（實作、審查） | 估時 |
|---|---|---|---|---|
| P1 | `picking` 函式庫：型別、`StepPicking` 純函式（合併排序、擋住、hover、Over/Out/Enter/Leave 的路徑差、按、click 與連擊、門檻、拖、拖過、放下、取消、抓住）；單元測試照 Bevy 的事件順序（`events.rs:766-809`、`:1392-1521` 的 enter/leave 測試）。事件型別一開始就做成兩路共用（每則有 target 實體、`ChildOf` 祖先的 `path`；Entered／Left 是獨立型別），設定型別只從資料填（第 4.6 節）；不開 World、不依賴 Kernel 的傳播。修訂 9：target 只有實體，拿掉 `PickPart`（−1 h） | 上段（公開介面） | Opus／high；純淨 Code Review（機制級，Fable／high） | 10 h |
| P2 | `world_picking`：`MapPointerInput`（滑鼠、失焦、離開視窗、拖時 Esc）、`PickingSet`、`PickingState`、Message、`Pickable`／`PickingInteraction` 元件、`PickingSettings`；設定資料檔（修訂 6，第 4.6 節：Engine 那份放進程式、讀作者那份逐欄覆蓋、錯誤回 `Result`、Engine 那份寫齊的測試）；World 的情境測試（假 backend）。修訂 3 加 **observer 那一路**（修訂 4：不拆，Kernel 傳播卡合併後才開 P2）：事件型別註冊成可傳播的 Trigger 事件、每則事件先 Trigger 再寫 Message、Entered／Left 不傳播；測試：父實體的 observer 收到子實體的事件、中途停止往上、兩路的順序與內容一致 | 上段 | Opus／high；Opus 審查 | 11 h（Message 6 h＋observer 3 h＋設定資料檔 2 h） |
| P3 | UI backend（在 `world_ui` 裡，照 Bevy `bevy_ui/src/picking_backend.rs`）：讀元素實體的 `UiComputedNode`（#482 B1）與 `UiRoot` 的視區、指標換算搬成公開函式、`gyo.ui` 的 `pickable` 寫成 `Pickable` 元件（升版）；測試含清單的列實體、`pickable: false` 的框、兩份文件的 `order`。修訂 9：不再需要父索引與「回所有命中＋路徑」（8 h → 5 h，#482 第 6.1 節）。**開工條件：#482 的實作與 P2 都合併** | 上段（資料契約） | Opus／high；Opus 審查 | 5 h |
| P4 | 所有 `gyo.ui` 的指標互動改走 picking（第 6.4 節）：#482 B2 的互動 System 改收 picking 的事件與狀態、拿掉 `UiInput` 的指標欄位與它們自己的指標命中、按鈕觸發時點（Q7）、滑桿用 picking 的抓住、文字框照舊在按下時放游標、hover 外觀與 `focusVisible`（Q4）、按下給焦點、根之間遮擋、拖時 Esc 不當取消；既有測試照第 6.4.3 節（改判定 2 個照「改判定的檢證」五點）、突變改 `find`；`world_ui` 的 `ui_pointer.defaults.json`（修訂 6）；canvas 的 `hover_moves_focus` 與混用的四點細節（Q4-補，修訂 8）。修訂 9：沒有翻譯層（−3 h，#482 第 6.1 節） | 上段（行為改變） | Opus／high；純淨 Code Review（Fable／high） | 12 h |
| P5 | `sprite_picking`（2D）：`Sprite` 的矩形＋`ViewportToWorld2d`，只做矩形（Bevy 預設是 alpha 門檻 0.1，`bevy_sprite/src/picking_backend.rs:44-80`；讀貼圖 alpha 要 CPU 端的像素，GYO 的圖在渲染側，不做） | 下段 | Opus／high | 3 h |
| P6 | `physics_picking`（3D）：`ViewportToWorld` 射線＋`SpatialQuery::CastRay` | 下段 | Opus／high | 3 h |

合計約 44 h（不含使用者核准與 CI 等待；不含 #481 Kernel 傳播的實作約 15 h、#482 UI 節點 B 的實作約 60 h）。沿革：修訂 0 42 h → 修訂 3 加 observer 46 h → 修訂 6 預設資料檔 49 h → 修訂 8 Q4-補 51 h → 修訂 9 Q1＝B 44 h（P1 −1、P3 −3、P4 −3）。上段的四批照「上段不用小模型」；P5、P6 判下段的根據：只是在已定的 backend 介面上加一個實作，不碰公開介面。

**Kernel 傳播和 picking 的先後（修訂 3 列選項，修訂 4 定 B）**：

- **B（已選，修訂 4）：Kernel 傳播當 picking 的前置**。P1 是純函式庫、不需要 Kernel，和 Kernel 傳播卡並行；Kernel 卡合併後才開 P2，P2 一次做 Message 與 observer 兩路（9 h）。使用者原話「選 B」，理由沒有說明。
- **A（比過、沒選）：picking 不等 Kernel**。P2 開工時 Kernel 卡還沒合併，就先做 Message 那一路（6 h），observer 那一路拆成 P2b（3 h）在 Kernel 卡合併後做，P4 以 P2b 已合併為開工條件。當時推薦 A 的理由：I4-ui 第二段只讀 Message、不需要 observer，B 讓它多等一張上段的 Kernel 卡；兩路共用同一個事件型別，先做 Message 不會讓型別長歪；UI 那一段本來就等 Q1。A 的風險：「之後再加」容易沒人回頭做（拆成固定的 P2b 是對策）。
- **B 的後果**：I4-ui 第二段的前置是 P1、Kernel 傳播卡、P2、P3；Kernel 卡的時程直接影響 I4-ui 第二段的開始時點。P2 開工時兩路一起寫、一起審查，沒有「只有 Message 的中間版本」。

**先後（修訂 9）**：

```text
P1 ──────────────────────────────┐（P1 不等任何卡）
#481 實作 ─► P2 ─────────────────┼─► P5、P6（P2 後即可，可並行）
#482 B1 ─► #482 B2 ──────────────┴─► P3（等 #482 的實作與 P2）─► P4
                                       └─► #474 I4-ui 第二段
```

- P1 可以馬上開，單獨一個 PR；#481 合併得早時 P1＋P2 同一個 PR（同一條功能線，`fewer-prs`）。P3 一個 PR；P4 一個 PR；P5＋P6 一個 PR。
- #482 的 B 與 P1、#481 並行（#482 碰 `ui`／`world_ui`，P1 是新的函式庫，#481 碰 `engine/ecs`，#482 第 9 節）。

**待協調（交主會話與 #482；本卡不定）**：P3 要的只是「元素是實體、有上一幀的版面元件」，#482 的 B1 就有（B1 是生成、binding、清單、layout、繪製清單，互動暫由舊路處理，#482 第 9 節）。兩種排法：

- **基準（主會話轉交）**：P3 等 #482 的 B1＋B2 與 P2。#482 那條線和 picking 互不等待；B2 要先把現在的指標命中搬到實體上（判定照舊），P4 再把它換成 picking。
- **提案**：P3 等 B1＋P2；B2 排在 P3 之後，B2 的指標部分直接讀 picking 的事件、照舊的判定（指標移動給焦點、按下觸發），P4 再照 Q4、Q7 改判定。好處：I4-ui 第二段提早約 B2 的時間（約 30 h）；指標命中只寫一次（估約 2～3 h，未和 #482 對過）。代價：B2 要等 #481、P2、P3，#482 那條線不再和 picking 並行；B2 的宣告要多寫「指標來自 picking」一段。
- 本卡偏向提案（I4-ui 是正在排隊的產品功能，指標命中寫兩次是可以避免的重工），但它改的是 #482 的批次先後，要 #482 寫宣告時一起看。

**停止條件**（每批的宣告再細寫）：任一批估時超過 1.5 倍、或發現要改 Kernel（傳播以外；傳播是 Kernel 卡的範圍）時，停下回報。

---

## 9. 要使用者決定的問題

**和 Q1 的依賴（修訂 2 列、修訂 9 解）**：Q1＝B 定了，下表「做法隨 Q1」的都照 B：做法在元素實體上的互動 System（#482 B2），傳播從元素開始。

| 問題 | 隨 Q1 而定？（修訂 2 時） | 說明（修訂 9：Q1＝B） |
|---|---|---|
| Q2 冒泡 | **已定 C（修訂 3）**；UI 那段隨 Q1 | 兩種都發；Q1＝B，UI 也從被指的元素開始沿 `ChildOf` 走完整條路，和 2D、3D 同一條 |
| Q3 pressed | 否（**已定 A**） | 語意（從它開始按、按住期間），和 target 是不是實體無關 |
| Q4 hover 與焦點分開 | 否（語意，**已定 A**）；做法隨 Q1 | 分不分開、`hovered` 外觀、`focusVisible` 不依賴 Q1；放在 `UiRuntime` 還是實體上的 System，隨 Q1 |
| Q4-補 選單的 hover 移動焦點 | 否（語意，**已定 A**）；做法隨 Q1 | 同 Q4 |
| Q5 拖的門檻 | 否（**已定 A**） | 純 `StepPicking` 的參數，值來自設定資料檔 |
| Q6 2D／3D backend 放哪 | 否（**已定 A**） | 2D、3D 的 target 本來就是實體 |
| Q7 按鈕觸發時點 | 否（語意，**已定 A**）；做法隨 Q1 | 同 Q4 |

### Q1　UI 元素被指時，target 的身分是什麼

**已定：B（修訂 9，2026-12-10）**。使用者在 #482 的原話：「選 B，我順便問一下，這樣做有什麼好處？」（side chat，主會話轉交並核對，HANDOFF `v8-arch-gyo2-1210-482-ui-node-model-b`）。UI 載入後每個元素一個實體、`ChildOf` 接成樹，target 只剩實體，完全照 Bevy；理由與工時在 #482 研究頁第 7、8 節。下面保留暫停時的說明與決定前的選項。

**暫停（修訂 2）**：使用者質疑 UI 第 3.1 節 (甲) 的前提（資料驅動只是存儲方式，runtime 結構可以是實體；uGUI、Bevy scene、Godot `.tscn` 載入後都是每個元素一個節點或實體），開 UI 節點模型研究卡重新比較 (甲)／(乙)。下面的推薦 A 先不採；B 的「推翻已合併的節點模型，遠超本線」是 (甲) 為前提的估計，也要等那張卡重算。

- **A（修訂 2 前的推薦，沒選）：實體＋part 路徑**。target＝`{實體, part}`；UI 的 part 是「元素 id＋清單第幾列」從命中的元素往上到畫布的路徑；sprite、collider 的 part 是空的。冒泡先走 part 的路徑、再走實體的 `ChildOf`。
- **B（已選）：把 UI 元素變成實體**（UI 第 3.1 節的 (乙)，UI-RC1；#482 B）。之後 target 只有實體，完全照 Bevy。
- **C：target 只到實體**。UI backend 只報根實體，元素放在附加資料裡；hover／進出／拖只到「這份文件」的粒度，元素那一層由 `gyo.ui` 自己再做一次。
- **對照**：Bevy 只有實體（`backend.rs:93-99`）；Godot GUI 是自己的樹、物理是物件（`viewport.cpp:1759-1800`、`:786-1010`）；uGUI 全是 GameObject；DOM 全是元素。
- **取捨**：A 多一個 `PickPart` 型別、事件帶路徑（膠水：路徑的組與比較，估 1～2 h，含在 P1、P3）。B 是 UI 的重寫（UI 第 3.1 節估「多一個同步層與五六個 System」），推翻已合併的節點模型，遠超本線。C 讓清單裡的格拿不到 hover 與拖放，#474 要的 (1)～(3) 都要在 `gyo.ui` 裡重做一次——就是使用者說不要的「寫死在 Engine 的 UI 裡」。
- **證據**：第 3.1 節、第 4.3 節；UI 頁第 3.1 節。

### Q2　事件怎麼沿父子冒泡

**已定：C（修訂 3，2026-12-10）**。使用者原話見開頭修訂 3；做法在第 4.4 節「冒泡」，Kernel 的「沿 `ChildOf` 傳播」由主會話另開卡，先後在第 8 節。下面保留決定前的選項與取捨。

- **A（原推薦）：事件是 Message，帶整條路徑；Kernel 不動**。消費者沿 `path` 自己找處理者、自己決定停在哪。
- **B：Kernel 的 Trigger 加傳播**（Bevy 的 `Traversal`＋`propagate(false)`，`events.rs:115-155`），picking 的事件用 observer 送到 target、自動往父傳。
- **C：兩者都做**（Bevy 現在就是兩者，`events.rs:1104-1113`）。
- **取捨**：B、C 改 Kernel（Kernel 的責務是 ECS，事件傳播屬於它，但這是 Kernel 的公開介面，上段＋要另一張卡）；而且 part 那一層（UI 元素不是實體）Kernel 的傳播走不到，還是要 picking 自己沿 part 走一段。A 現在就能做、不擋 I4-ui，之後要 observer 時再加（加 B 不必改 A 的 Message）。A 的代價：作者不能「在一個實體上掛 observer、子孫的事件自動上來」，要自己判斷 `path` 裡有沒有自己。
- **證據**：Kernel 沒有傳播（第 2 節最後一列）。
- **決定後的補記（修訂 3）**：原推薦 A 的理由是「改 Kernel 是另一張卡」與「part 那一層 Kernel 走不到」。使用者的判斷是：Kernel 已經有 Message 與 Trigger 兩種事件，和 Bevy 同一套機制，缺的只是傳播，應該補上；part 那一層的問題隨 Q1（UI 節點模型研究）處理。

### Q3　「pressed」（`<a>` 的 `:active`）是什麼意思

**已定：A（2026-12-10）**。使用者原話「選 A」（side chat，主會話轉交並核對，HANDOFF `v8-arch-gyo2-1210-479-q3-a-pressed`）；使用者沒有另外說明理由。side chat 給的理由：Bevy 的 `PickingInteraction` 只是通用旗標，按鈕元件另做 A 式的 Pressed；DOM、uGUI、Godot 都是 A；GYO 沒有 widget 層，picking 直接給 A。下面保留決定前的選項與取捨。

**補記：Bevy 為什麼分兩層**（使用者追問；side chat 查的結果，本卡讀源碼核對，Bevy `6a911653f`）：
- `PickingInteraction` 是每幀的摘要，把所有指標彙總成一個值、取優先序最高的（`bevy_picking/src/hover.rs:293-304` 的說明與定義）；`Pressed` 的判法是「hover 著、而且這個指標有任何鍵按著」（`merge_interaction_states`，`:369-391`，`is_any_pressed` 在 `pointer.rs:147-149`），不管是從哪裡開始按的。
- 按鈕的 `Pressed` 是 widget 自己的狀態（`bevy_ui/src/interaction_states.rs:49-54` 的標記元件），由 `bevy_ui_widgets/src/button.rs` 的 observer 在按下時加、放開或取消時拿掉（`:96`、`:112`、`:125`、`:138`），並在這裡處理停用（`InteractionDisabled`）、`ActivateOnPress` 與鍵盤觸發（`:41-55`）。
- picking 內部記著每個指標每個鍵從哪個實體開始按（`PointerButtonState::pressing`，`events.rs:624`；按下時寫入、放開時用來判 click，`:1080-1082`、`:1097-1098`）。**更正 side chat 的「沒公開」**：`PointerState` 是公開的 Resource、`pressing` 是公開欄位（`events.rs:697-699`、`:624`），但它是「驅動 `pointer_events` 的快取」（`:618-619` 的說明），以指標×鍵為鍵，沒有做成每個實體的狀態或查詢；Bevy 自己的按鈕也不讀它，另做了一份。
- 所以 Q3＝A 是把這份「從哪裡開始按」做成 picking 的正式狀態與查詢（`Interaction(state, target)`）；按鈕專屬的規則（停用、按下時觸發、鍵盤觸發）仍留在 `gyo.ui`，和 Bevy「picking 給指標狀態、widget 定按鈕規則」的分層一致。

- **A（已選）：從它開始按的那個，按住期間**。按下時 hover 的 target 進入 Pressed，直到放開或取消；指標移出去仍是 Pressed（但不是 Hovered），所以「按下、移出去、放開」不會觸發 click，按鈕的外觀可以分「按著且在上面」與「按著但移出去」。
- **B：照 Bevy 的 `PickingInteraction`：被 hover，且這個指標有任何鍵按著**。在別處按下再移進來也算 Pressed。
- **對照**：`:active` 是「被啟動」的那個，按鈕與連結從按下開始（HTML `#selector-active`）；uGUI `pointerPress`（`StandaloneInputModule.cs:378-380`）；Godot `mouse_focus`（`viewport.cpp:1960`）；Bevy 自己的 widget 也另外做了這種 `Pressed`（`bevy_ui_widgets/src/button.rs:25`、`:63-90`），因為 `PickingInteraction::Pressed`（`hover.rs:368-391`）不夠按鈕用。
- **取捨**：A 偏離 Bevy 的 `PickingInteraction`，但和 Bevy 的 widget、其他三家、使用者點名的 `<a>` 一致；GYO 沒有 widget 層，這個狀態只能放在 picking。B 的好處是照搬，但按鈕外觀要再做一層。
- **證據**：第 3.2 節。

### Q4　`gyo.ui` 的 hover 和焦點要不要分開

**已定：A（2026-12-10）**。使用者原話「選 A」（side chat，主會話轉交並核對，HANDOFF `v8-arch-gyo2-1210-479-q4-a-hover-focus-split`）；使用者沒有另外說明理由。side chat 給的理由：Bevy、Godot、uGUI、DOM 都分開（手把與鍵盤需要穩定的焦點）；B（`UiRuntime.cpp:1219`）是 master 留下的、沒有比較過；背包的格沒有焦點但要 hover，B 會讓同一個畫面有兩套規則。內容：指標移動不給焦點、按下才給；按鈕加 `hovered` 外觀；`focused` 只代表鍵盤／手把的焦點；用滑鼠時隱藏焦點框（`:focus-visible`／Bevy `InputFocusVisible`）。既有測試要改判定的，照「改判定的檢證」寫進 P4 的宣告（第 6.4.3 節）。下面保留決定前的選項與取捨。

- **A（已選）：分開**。指標移動不再給焦點，按下才給（`world_ui` 讀 picking 的 `PointerPressed`）；按鈕多一個 `hovered` 外觀（`background.hovered`，沒寫就用 `normal`）；`focused` 只表示鍵盤／手把的焦點。
- **B：照現在**：指標移到可互動元素上就給焦點（`UiRuntime.cpp:1219`），hover 的外觀就是 `focused`。
- **對照**：Bevy、Godot、uGUI、DOM 四家都分開（第 6.3 節）；現在的行為是 master 留下的。
- **取捨**：A 改變現有行為：滑鼠移過按鈕時，Tab 的起點不再跟著游標跑；鍵盤與滑鼠混用時兩個標記可能同時出現在不同按鈕上（瀏覽器用 `:focus-visible` 解這件事，Bevy 用 `InputFocusVisible`，`bevy_input_focus/src/lib.rs:192`：滑鼠按下時隱藏焦點框——A 照這個做）。要改的測試照「改判定的檢證」寫在 P4。B 不必改，但清單裡的格（不能拿焦點）和按鈕的 hover 會是兩套規則。
- **證據**：第 2 節「hover」列、第 6.3 節。

### Q4-補　選單的 hover 要不要移動焦點；規則放哪（修訂 5 新增）

使用者原話：「Q4 做法是A的，但是需要做交互優化，遊戲裡面的操作邏輯和menu的邏輯不太一樣。」side chat 用例子複述後使用者確認：「對，就是這個意思，但是交互方式，需要去查一下別人的做法。」使用者確認的理解：

- **選單**（主選單、暫停、設定）：畫面上只亮一個選項；滑鼠移到哪個選項，選中的就換成它，之後方向鍵從那裡接著走；不會同時出現「游標指著一個、焦點在另一個」。
- **遊戲中**（背包、商人、HUD）：hover 只代表「指著」（tooltip、可放的格子變色），不移動選中項（＝Q4 A）。

**別家怎麼做**

| 家 | 選單：hover 與選中合一？ | 一般元件／清單 | 出處 |
|---|---|---|---|
| Godot | **合一，內建在 `PopupMenu`**：hover 與鍵盤上下用同一個索引 `mouse_over`；滑鼠移動時 `_mouse_over_update` 改它（`scene/gui/popup_menu.cpp:916-952`），按 `ui_down` 從它的下一個找（`:542`）；沒有開關，是這個元件的固定行為 | **分開**：`ItemList` 的 hover 是 `hovered`（`item_list.cpp:768-770`），鍵盤導覽用 `current`（`:1007` 起）；`Control` 沒有「hover 就拿焦點」的選項，按下才拿（`viewport.cpp:2004` 的 `grab_focus(true)`，並隱藏焦點框） | 源碼 `94fc09c` |
| WAI-ARIA APG（DOM 的 menubar 範例） | **有條件合一**：每個 menuitem 掛 `pointerover`（`menubar-navigation.js:241-243`）；`onMenuitemPointerover` 只在 menubar 已有焦點時把焦點搬到滑鼠下的項目（`:709-722`，roving tabindex 在 `:256-266`）；沒有焦點時 hover 只開關子選單、不搶焦點 | 一般按鈕 hover 不移動焦點（瀏覽器的標準行為〔未確認，沒找到規範條文〕） | w3.org 的範例 JS，子代理逐行讀 |
| Unity uGUI | **不合一，沒有選項**：`Selectable.OnPointerEnter` 只設 `isPointerInside` 並重算外觀（`com.unity.ugui/Runtime/UGUI/UI/Core/Selectable.cs:1352-1356`）；外觀優先序 Disabled＞Pressed＞Selected＞Highlighted＞Normal（`:646-659`），hover 與 selection 可以落在不同按鈕上；按下才 select（`:1278-1288`）；點空白處清掉 selection（`PointerInputModule.cs:502-510`），Input System 版可用 `deselectOnBackgroundClick` 關掉〔docs 摘要〕；「hover 即 select」是社群自己寫元件〔未確認〕 | 同左 | GitHub `main`，子代理以 curl 取原檔數行號 |
| Unreal CommonUI | **反方向合一：焦點帶動 hover**。手把移動焦點時，把看不見的合成游標移到該 widget 中央，讓 hover 外觀跟著焦點〔docs 摘要〕；`UCommonButtonBase` 有 `bSelectable`、`bShouldSelectUponReceivingFocus`〔API 頁標題，未逐字讀〕；切到手把時隱藏游標出自論壇〔未確認〕 | UMG 的 `UButton` 被點時拿焦點、hover 不拿〔論壇，未確認〕 | 只有二手（本機沒有源碼） |
| Bevy | **不合一，沒有內建**：`bevy_input_focus` 只有「按下時給焦點並藏焦點框」（`pointer_focus.rs:25-49`）；方向導覽的範例也是點擊才算導覽到該按鈕（`examples/ui/navigation/directional_navigation.rs:84-101`） | 同左 | 源碼 `6a911653f` |

結論：一般元件五家都分開（＝Q4 A）。選單合一的有兩家，而且都不是全域規則：Godot 是**元件種類**決定（`PopupMenu` 合一、`ItemList` 分開），APG 是**這一組選單**的行為。這和使用者說的「選單和遊戲中不一樣」是同一個切法。CommonUI 是另一種合一（焦點帶動 hover），解的是手把，不解「滑鼠移過去要換選中」。

**混用的細節**（A、B、C 都適用，建議照這樣定）：

1. **什麼時候搬焦點：只在指標移動時**。指標不動、清單捲動或版面變了使游標下換了元素，不搬焦點（不然用手把捲動選單時，靜止的滑鼠會把焦點搶回去）。依據：Godot 的 `_mouse_over_update` 只在滑鼠移動與按鍵事件裡呼叫（`popup_menu.cpp:665`、`:675`、`:765`、`:794`、`:805`），捲動不呼叫。picking 的 hover 每幀重算、靜止時也會變，所以 `ui` 讀的是 `PointerMoved`（有移動才發），不是 `PointerWentOver`。
2. **滑鼠離開選單：焦點留在最後一個**。依據：uGUI 離開只清 Highlighted、selection 不變（`Selectable.cs:1381-1385`）；APG 沒有 pointerout 的處理。Godot 的 `PopupMenu` 會清成 -1（`popup_menu.cpp:1630-1634`），但它是彈出式選單、離開就要關；主選單整頁都是選單，清掉的話手把沒有起點。
3. **只亮一個**：合一的 canvas 裡不畫 `hovered` 外觀，只畫 `focused`。滑鼠移動把焦點搬過去時焦點框顯示（這時焦點就是滑鼠指的那個）；之後按方向鍵，焦點離開滑鼠下的元素，畫面上仍只有焦點一個標記，直到滑鼠再移動。依據：Godot `PopupMenu` 只有一個索引，畫的也只有它（`popup_menu.cpp:1019`）。
4. **用手把時藏游標**：不在本 Module。游標圖示本來就不在範圍（第 10 節），藏不藏是視窗與遊戲的事；CommonUI 這一項也只有論壇來源。

**已定：A（修訂 8，2026-12-10）**。使用者原話「Q4-補選 A」（在本卡直接回覆）。混用的四點細節照上面；沒寫時的值 `false` 寫在 `ui_pointer.defaults.json`（第 4.6 節）。下面保留決定前的選項與取捨。

**選項**

- **A（已選）：canvas 上的選用欄位（暫名 `hover_moves_focus`；沒寫時的值來自 `world_ui` 的預設資料檔，推薦 false，修訂 6、第 4.6 節）**。和 `default_focus`、`cancel_action`、`focus_order` 同一層（`UiDocument.hpp:205-211`）；選單的 canvas 寫 true，背包、商人不寫。行為照上面四點，由 `ui` 的焦點邏輯讀 `world_ui` 轉來的「指標移動到哪個可互動元素」；picking 不變。
- **B：逐個元素的欄位**（照 Godot 用元件種類分）。一個 canvas 裡可以混用，但選單的每個按鈕都要寫；目前想不到「同一張 canvas 有的按鈕合一、有的不合一」的實際畫面。
- 修訂 6：A、B 的「沒寫時」都讀 Engine 的預設資料檔，程式碼裡不寫 false。
- **C：不加資料欄位，作者寫 System**：讀 picking 的 `PointerMoved`，呼叫 `ui` 的焦點 API。要先公開設定焦點的 API（`UiRuntime` 現在只有 `ActivateCanvas`，`UiRuntime.hpp:115`），每個遊戲的選單都要寫一次，第 1～3 點的細節也要每個作者自己做對。

**取捨**：A 是「機制在 Engine、規則由作者選」：合一的做法（四點細節）是機制，哪張 canvas 合一由作者在資料裡選，預設 false 照 Q4 A。粒度選 canvas 而不是文件：一份文件可以有多張 canvas（例如設定頁裡的分頁），canvas 也已經是焦點設定所在的層。B 比 A 細，但沒有點名的需要。C 不動資料格式，但違反「預設方便」（§1-10），而且細節第 1 點（只在移動時搬）每家作者都容易做錯。A 的代價：`gyo.ui` 多一個欄位，和 `pickable`、`activate_on`（Q7）同一次升版；P4 約 +2 h（欄位、驗證、焦點邏輯、測試）。
**和 Q1**：語意不依賴 Q1；Q1＝B，做法在元素實體上的互動 System（修訂 9）。
**證據**：上表；第 6.3 節。

### Q5　拖的門檻預設多少；拖過之後還有沒有 click

**已定：A（修訂 6，2026-12-10）**。使用者原話「Q5 選 A，預設照 a」。門檻 10 邏輯像素寫在 Engine 的預設資料檔（第 4.6 節），作者的設定檔可以改，寫 0 就和 Bevy 一樣；開始拖之後放開不發 click。B 比過、沒選。下面保留決定前的選項與取捨。

- **A（已選）：預設 10 邏輯像素（可改，0＝照 Bevy）；開始拖之後，放開不發 click**。
- **B：照 Bevy：門檻 0；放開時照樣檢查 click**（`events.rs:1167-1195`、`:1091-1112`）。
- **對照**：Godot 10（`viewport.h:415`；`project_settings.cpp:1867`）、uGUI 10（`EventSystem.cs:75`）；拖後不發 click：Godot（`viewport.cpp:2080-2083`）、uGUI（`PointerInputModule.cs:438-445`）、HTML DnD（pointercancel〔摘要〕）。
- **取捨**：偏離主參考 Bevy，但另外三家一致。I4-ui 需要分「點一下」與「拖」（#474 第 4.3 節「沒成為拖（門檻）不送」）；門檻 0 時手抖一下就變拖、點擊會被吃掉。單位用邏輯像素（`CursorPosition` 的單位），Retina 上不會變一半。
- **證據**：第 3.1 節「拖的門檻」「拖後還有 click 嗎」兩列。

### Q6　2D、3D 的 backend 放在哪；這條線做到哪（修訂 1 改寫）

修訂 1 之後所有 `gyo.ui` 畫面都走 picking，`world_ui` 一定依賴 `world_picking`，UI 的 backend 放在 `world_ui` 裡（同 Bevy 的 `bevy_ui`）；這一點不再是選項。剩下的問題是 2D、3D：

**已定：A（2026-12-10）**。使用者原話「選 A」（side chat，主會話轉交並核對，HANDOFF `v8-arch-gyo2-1210-479-q6-a-backend-units`）；使用者沒有另外說明理由。side chat 給的理由：Bevy 放在提供者並用 feature 開關、uGUI 的 Raycaster 是元件，共同點是不用的人不付成本；GYO 沒有 feature 開關，B 會讓沒有指標的 Match 也帶 picking；A 用獨立單位達到同樣效果（AGENTS §1-8）；C 缺少 2D／3D／UI 共用的證據。下面保留決定前的選項與取捨。

- **A（已選）：`sprite_picking`、`physics_picking` 各一個獨立小單位；這條線做 P1～P6**，順序 P1～P3（解 I4-ui）→ P4（一般畫面）→ P5、P6。
- **B：放進各自的提供者**（2D 放進帶 `Sprite` 的那一側，3D 放進 `physics_3d` 的 World 端）。
- **C：只做 UI**（P1～P4），2D、3D 的 backend 等有點名的產品再做。
- **對照**：Bevy 的 backend 在各提供者的 crate 裡、用 feature 開關（`bevy_sprite/src/picking_backend.rs`、`bevy_picking/src/mesh_picking`），等於「放在提供者，但可關」；uGUI 的 Raycaster 是元件、掛了才有。GYO 的單位沒有 feature 開關。
- **取捨**：A 照 §1-8：不用 2D／3D picking 的 World 不付它的成本，`physics_3d` 不必知道 picking。B 少兩個單位，但每個帶 `physics_3d` 的 World（Match 也是）都要帶 picking，Match 沒有指標。C 省 6 h，但 2D、3D 的 backend 是驗證「介面真的共用」的唯一證據；只做 UI 的話，介面可能長成只適合 UI 的形狀（使用者要的是 2D、3D、UI 共用）。
- **證據**：第 4.1 節、第 8 節。

### Q7　按鈕在按下時觸發，還是放開時（修訂 1 新增）

**已定：A（修訂 7，2026-12-10）**。使用者原話「選 A」（side chat，主會話轉交並核對，HANDOFF `v8-arch-gyo2-1210-479-q7-a-activate-on-release`）；使用者沒有另外說明理由。side chat 給的理由：放開才觸發可以反悔；Godot、Bevy、DOM、uGUI 都是「預設放開、個別可改」；和 Q3 A 一致；B 是 master 留下的。照 Q5 的預設規則：「放開」寫在 Engine 的預設資料檔（`ui_pointer.defaults.json`，第 4.6 節），作者的預設資料檔可以改整個遊戲的預設，個別按鈕寫 `activate_on` 覆蓋。代價：既有測試的 `Click()` 補放開（判定不變）；`gyo.ui` 的選用欄位和 `pickable` 同一次升版。下面保留決定前的選項與取捨。

- **A（已選）：預設放開時**（在同一個按鈕上按下又放開才觸發；按下後移出去再放開不觸發）；`gyo.ui` 的按鈕可逐個寫成按下時觸發（暫名 `activate_on: "press"`，給選單列這一類）。修訂 6：沒寫時的值來自 `world_ui` 的預設資料檔（第 4.6 節），程式碼裡不寫。
- **B：照現在，按下時觸發**（master 的行為，`UiRuntime.cpp:1231`）。
- **對照**：Godot `BaseButton` 預設 `ACTION_MODE_BUTTON_RELEASE`（`scene/gui/base_button.h:67`），可改成按下；Bevy `bevy_ui_widgets` 的 `Button` 在放開時發 `Activate`（`button.rs:24-26`），`ActivateOnPress` 選用、註解說是給選單按鈕（`:34-37`）；uGUI `Button.onClick` 是 click（按下與放開在同一個 handler，`StandaloneInputModule.cs:174-180`）；DOM 的 `click` 在放開時。
- **取捨**：A 和四家一致，玩家按錯可以移開再放開來反悔；代價是一個按鍵改變：既有測試的 `Click()` 要補放開（第 6.4.3 節，判定不變），`gyo.ui` 加一個選用欄位（和 `pickable` 同一次升版）。B 不必改，但和 Q3 的 pressed（`:active`）組在一起時，「按著時顯示 pressed、其實早就觸發了」外觀與行為不一致。
- **證據**：第 6.4.2、6.4.3 節。

---

## 10. 沒查到、未確認的

- 第 8 節「待協調」的提案：B2 指標部分的工時（2～3 h）是本卡估的，沒有和 #482 對過；#482 的 B1 是否已經把 `UiComputedNode` 做成 P3 可以直接讀的形狀，要看 #482 的宣告。
- 作者那份設定檔走 `world_asset` 時第一幀前能否讀完（第 4.6 節）。

- Unity uGUI 讀的是 `main`（`2019.1` 分支的路徑 404），行號可能差 1；「按下時選中」在哪裡設定（推測是 `Selectable.OnPointerDown`）沒讀到。
- Pointer Events 3／4 與 HTML 規格的長頁只讀到前段，標〔摘要〕的是抓取工具的摘要：enter/leave 不冒泡、隱含抓住、pointercancel 的原因、click 的目標是共同祖先。
- `:active` 在指標移出元素時是否保持：HTML 原文沒有寫移出的條件（`#selector-active`）；瀏覽器的實際行為〔未確認〕。Q3 的 A 不依賴這一點。
- Godot 觸控指標的 index、連擊旗標的行號沒有查。
- SDL 的筆與觸控事件、`input` 要不要加觸控：本份沒查，加的時候另一張卡。
- 游標圖示（Bevy `cursor.rs` 的 `DefaultCursor`／`OverrideCursor`）：不在範圍。

---

## 11. 修訂紀錄

- 2026-12-10：新建。
- 2026-12-10 修訂 1：使用者追加「一般 UI（主選單等）也要能用」。新增第 6.4 節；UI backend 放進 `world_ui`（第 4.1 節、第 6.1 節）；Q6 改寫、新增 Q7；第 7 節加一般畫面一列；P4 改成「所有 `gyo.ui` 指標互動走 picking」、12 h，合計 42 h。
- 2026-12-10 修訂 2：Q1 暫停，等 UI 節點模型研究卡（使用者質疑 (甲) 的前提）。標出隨 Q1 而定的地方：第 1 節前提表、第 4.3 節、第 6.4 節、第 7 節、第 8 節、第 9 節開頭的依賴表；Q1 加暫停說明。其他內容不改。
- 2026-12-10 修訂 3：Q2＝C（兩種都發）。第 4.4 節冒泡改寫；P1 11 h、P2 9 h（可拆 P2b），合計 46 h；第 8 節加 Kernel 傳播與 picking 的先後（推薦 A：不等 Kernel，P2b 固定一批）；Q2 標已定；停止條件改成傳播以外的 Kernel 改動。
- 2026-12-10 修訂 4：第 8 節先後選 B（Kernel 傳播卡合併後才開 P2，P2 含 observer 那一路、不拆）；拿掉 P2b 與 P4 的開工條件；A 記為比過、沒選；第 7 節 I4-ui 第二段的前置加 Kernel 傳播卡。
- 2026-12-10 Q3＝A（從它開始按、按住期間）記為已定。
- 2026-12-10 Q4＝A（hover 與焦點分開）記為已定；Q3 補記 Bevy 分兩層的原因（讀源碼核對，更正「`pressing` 沒公開」為「公開的 Resource，但只是事件系統的快取」）。
- 2026-12-10 修訂 5：新增 Q4-補（選單 hover 移動焦點，推薦 A：canvas 欄位 `hover_moves_focus`），對照 Godot `PopupMenu`／`ItemList`、APG menubar、uGUI、CommonUI、Bevy；第 6.3 節補例外。（Q3、Q4 的決定與補記見上兩列，與本修訂一起推送。）
- 2026-12-10 修訂 6：Q5＝A 已定；picking 的預設值放在資料（新增第 4.6 節：`picking.settings.json`、`ui_pointer.defaults.json`，Engine 那份放進程式、作者逐欄覆蓋、程式碼不寫數字）；第 4.2、4.5 節、Q4-補、Q7、第 8 節照改；P2 11 h、P4 13 h，合計約 49 h。
- 2026-12-10 Q6＝A（`sprite_picking`、`physics_picking` 各自獨立，這條線做完 P1～P6）記為已定。
- 2026-12-10 修訂 7：Q7＝A 已定（`activate_on` 預設 `"release"`，寫在 `ui_pointer.defaults.json`）；與 Q6＝A（上一列）一起推送。Q2～Q7 全部定了；Q1 等 #482，Q4-補待決定。
- 2026-12-10 修訂 8：Q4-補＝A 已定（`hover_moves_focus` 沒寫時 `false`）；P4 15 h，合計約 51 h。剩下只有 Q1。
- 2026-12-10 修訂 9：Q1＝B（跟 #482）。target 只剩實體、`Pickable` 讀元件，第 4.3 節拿掉 `PickPart`；第 4.4 節的 `path` 改成 `ChildOf` 祖先、UI 從元素開始傳，加 #481 的對應；第 6.1、6.2、6.4 節照 #482 改（互動在元素實體的 System、沒有 `UiPointerInput`、測試先在 #482 B2 搬家）；第 7 節 I4-ui 第二段的前置加 #482；第 8 節 P1 10 h、P3 5 h（開工條件：#482 的實作與 P2 都合併）、P4 12 h，合計約 44 h，先後圖加 #481、#482，列「P3 只等 B1」的待協調提案；新增收尾摘要（第 0 節之前）。Q1～Q7、Q4-補全部定了。
