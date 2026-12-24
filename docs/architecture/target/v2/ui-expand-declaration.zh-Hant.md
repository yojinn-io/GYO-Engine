<!-- batch: v8-arch-gyo2-ui-expand -->
# 事前宣告：UI 版面延伸到螢幕邊緣（`v8-arch-gyo2-ui-expand`）

2026-12-23，任務卡，作者 Opus 5.6／high。上層：主會話（架構師）。基底 master `64d6c2023`。**狀態：動工前已核准（2026-12-23，見下）。** 寫宣告的那一回合只讀程式，沒有建置、沒有執行、沒有看畫面。

**動工前核准**（使用者 2026-12-23，由主會話轉達）：主會話問的是「HUD 保留 19 px 邊距，背包的滑鼠座標換算收進引擎」，使用者原話：「照建議，先合併 #592，倉庫版面接著改，#601 也合併，引擎 UI 動工」。即 **Q1-A、Q2-A**；核准含契約 version 7、名稱 `expand`、`FitDesignCanvas` 換參數、第 8 節的模型與檔位。主會話同時定：#592 合併前可以先寫不碰 `InventoryView.cpp`、`InventoryScreen.cpp` 的部分（B1、B2），只做語法檢查、不 push；倉庫新版面（`v8-product-pvp-stash-layout`）也動這兩個檔，誰後合併誰跟上。

種類：**機制**（Engine 的 `gyo.ui`）。段位：**上段**（資料契約升版、Engine 公開介面）。

使用者的核心（2026-12-23 試玩後原話）：「全屏後，有問題，性能HUD、命令行都沒到頂部。」主會話提案新增縮放方式後，使用者：「Q3:開卡」。

證據標記：〔讀〕讀過程式；〔算〕由讀到的公式算出；〔推定〕沒有直接確認。

## 1. 玩家會看到什麼

使用者的螢幕是 3072×1920（16:10），比 16:9 高一點。現在 UI 先排在一張 16:9 的畫布上，再把整張畫布置中放進螢幕，所以上下各空出一條，畫布上「貼著頂邊」的東西停在空條的下面。改完之後，效能 HUD 和控制台會排在整個螢幕上：

```
現在（fit）                               改後（expand）
┌──────────────────────────────┐        ┌──────────────────────────────┐
│ 空 96 px                      │        │                    ┌────────┐│← 離頂 19 px
│┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┌────────┐┄│← 115 px│                    │FPS 60.0││
│                    │FPS 60.0││        │                    │  ...   ││
│                    │  ...   ││        │                    └────────┘│
│                    └────────┘│        │                              │
│      16:9 的畫布              │        │      整個螢幕都是畫布          │
│┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄│        │                              │
│ 空 96 px                      │        │                              │
└──────────────────────────────┘        └──────────────────────────────┘

控制台：頂邊現在在 96 px 的位置（上面露出一條遊戲畫面），改後在 0，貼齊螢幕頂端。
```

〔算〕倍率 3072 ÷ 1280 = 2.4；畫布高 720 × 2.4 = 1728；(1920 − 1728) ÷ 2 = 96。HUD 的文件寫「離頂 8 單位」，8 × 2.4 ≈ 19，所以現在離頂 96 + 19 = 115 px。

- 字、按鈕、面板的大小不變（倍率算法相同）。
- 視窗模式的四種解析度都是 16:9（`games/object_fps_pvp/include/object_fps_pvp/client/Settings.hpp:31-32`），現在就沒有空條，改完畫面相同。只有全螢幕、而且螢幕不是 16:9 時看得出差別。
- 主選單、大廳、背包等其他頁不變。

## 2. 現況〔讀〕

- `design_canvas.scale_mode` 只收 `"fit"`，其他值拒絕，訊息是 `v1 supports only the fit scale mode`（`engine/modules/ui/src/UiDocumentCodec.cpp:852-856`）。writer 固定寫 `"fit"`，不看文件的值（`UiSerialization.cpp:457-458`）。
- `FitDesignCanvas(designSize, viewport)` 取兩軸倍率較小的，置中（`UiLayout.cpp:753-759`）。版面從「設計尺寸」的矩形開始排，根的裁切也是它（`UiLayout.cpp:549-551`）。錨點錨在這個矩形的邊，不是螢幕的邊。
- canvas 的背景色已經鋪滿整個視區（`UiCompose.cpp:285-286`），所以有底色的整頁看不出空條。
- HUD 的框錨在右上角（`performance_overlay.ui.json`：錨點 `[1, 0]`、`position [-8, 8]`），契約 version 3。控制台的四個元素都錨在左上角、寬度寫死 1280（分支 `claude/pvp-settings-page-f8a414` 的 `pvp_console.json`，version 5）。
- 直接呼叫 `FitDesignCanvas` 的地方：`UiLayout.cpp:694`（Engine 內部的 `MakeFit`，版面、繪製、互動都經過它）、`tools/ui_editor/src/gui/Canvas.cpp:82`、`:116`、`games/object_fps_pvp/src/client/InventoryView.cpp:178`、`InventoryScreen.cpp:359`；測試 `tests/common/ui/RuntimeTests.cpp:636`、`WrapBindingTests.cpp:608`。

## 3. 參考

| 參考 | 做法 | 取什麼 |
|---|---|---|
| **Godot** `94fc09c`，`scene/main/window.cpp:1399-1429` | `content_scale_aspect`：`KEEP` 留黑邊；`EXPAND` 時較緊的一軸維持設計尺寸，另一軸照螢幕比例放大，控制項錨在放大後的視區。說明在 `doc/classes/ProjectSettings.xml:1092`、`:1095` | 名字 `expand` 與整套語意。使用者要的「倍率不變、錨到真正的邊」就是它 |
| **Bevy** `6a911653f`（主參考），`crates/bevy_ui/src/update.rs:58-62`、`src/lib.rs:126` | UI 根直接排在相機的實體視區裡，沒有設計畫布、沒有空條；大小由作者改 `UiScale` | 取「根就是整個視區」。不取 `UiScale`：GYO 的倍率由設計畫布算出，字的大小才跟現在一樣 |
| **Bevy** `crates/bevy_camera/src/projection.rs:539-542`、`:696-707` | `ScalingMode::AutoMin`：維持比例，兩軸都不小於給定的最小值，多的那一軸放大 | 同一條公式的第二個出處，用來核對算法 |

- **偏離 Bevy**：GYO 有設計畫布（資料契約既有的決定，`ui.zh-Hant.md` 第 4.3 節）。這批不動這一點，`expand` 反而讓根的範圍變得和 Bevy 一樣。膠水 0。
- **偏離 Godot**：Godot 把放大後的尺寸取整數（`window.cpp:1435`），這裡不取。取整後右邊或下邊會差不到一個單位，貼邊就不準；字本來就對齊到整數像素（`UiLayout.cpp` 的 `PlaceText`）。
- Unity（`CanvasScaler` 的 Expand）、Unreal 的 DPI 規則：本機沒有原始碼，沒有核對，不當根據。

比過、不採用的做法：

- **把 `fit` 直接改成延伸**：現有的頁都用左上角錨點排座標（例：大廳面板在 `(80, 40)`），16:10 上整頁會往上移 96 px，下面空出一大塊。要重排所有頁。
- **單一元素加「錨到螢幕」的旗標**：同一張畫布會有兩套座標，父子的裁切、編輯器的把手、命中都要各處理兩種。以整份文件為單位只有一套。
- **只在 HUD 補一段位移**：每個要貼邊的畫面都得再補一次。

## 4. 設計

### 4.1 資料格式

```json
"version": 7,
"design_canvas": { "size": [1280, 720], "scale_mode": "expand" }
```

- `scale_mode`：`"fit"`（現在的行為）或 `"expand"`（新）。仍是必填，沒有新的預設值。
- `expand` 的意思：倍率和 `fit` 相同（兩軸取小）；畫布的左上角是視區的左上角；較緊的一軸是設計尺寸，另一軸延伸到視區的邊。所以**畫布永遠不小於設計尺寸**，在設計尺寸裡排得下的東西一定看得到。
- **契約升到 version 7**，照 v2～v6 的慣例：新的寫法要新版本，舊程式讀到時會在版本就停下，不會誤讀。

| 情況 | 結果 |
|---|---|
| 舊檔（v1～v6，`fit`） | 照讀，畫面不變；寫回時版本不變、逐位元組不變 |
| v7 寫 `fit` | 可以，和現在一樣 |
| v1～v6 寫 `expand` | 拒絕，`UnsupportedVersion`，指到 `/design_canvas/scale_mode`，訊息 `the expand scale mode needs gyo.ui version 7` |
| 其他值，例 `"fill"` | 拒絕，`ValidationFailed`（和現在相同），指到同一處，訊息 `scale_mode must be "fit" or "expand", not "fill"` |
| 舊的執行檔讀 v7 | 拒絕，`unsupported UI schema version 7`（現有行為） |

**和 #518 撞號**：#518（執行期顏色，延後中）的宣告也打算升 v7、新增 `golden_v7.json`（該分支 `ui-runtime-color-declaration.zh-Hant.md:128`、`:244`；程式目前仍是 v6）。這批先做，用 7；#518 恢復時改用 8。由主會話轉告 #518，並記在第 11 節。

### 4.2 Engine 公開介面的改動（`engine/modules/ui`）

```cpp
enum class UiScaleMode : std::uint8_t { Fit, Expand };

// size: the canvas in design units (the design size; expanded, no smaller on either axis).
struct UiCanvasFit final { float scale{1.0F}; Math::Vec2 offset{}; Math::Vec2 size{}; };

// Was (Math::Vec2 designSize, UiViewport): the mode is in UiDesignCanvas.
UiCanvasFit FitDesignCanvas(const UiDesignCanvas& canvas, UiViewport viewport) noexcept;

// Q2-A only (UiRoot.hpp):
std::optional<UiCanvasFit> CanvasFitOf(const UiRootState& state) noexcept;   // none: no document, or no viewport
// A position in logical pixels (the pointer's) in the root's design canvas; none as CanvasFitOf.
std::optional<Math::Vec2> ToCanvasPoint(const UiRootState& state, Math::Vec2 logicalPixels) noexcept;
```

- `FitDesignCanvas` 換掉參數而不是加一個多載：留著舊的，呼叫的人會漏掉縮放方式而編譯照過。
- `ToCanvasPoint` 直接收邏輯像素，把視窗縮放、視區原點、畫布位移一次換完。拆成兩步的話，遊戲漏掉一步時，在縮放 1 的螢幕上看不出來。
- 較緊的一軸直接用設計尺寸，不用「視區 ÷ 倍率」算回來。兩軸倍率相等時，倍率與尺寸和 `fit` 逐值相等；位移 `expand` 是 0，`fit` 在少數尺寸（例 3072×1728）有約 0.0001 px 的捨入差，看不出來。
- 版面的起點由「設計尺寸」改成 `fit.size`（`UiLayout.cpp:549`）。繪製與互動只讀倍率，不用改。
- 程式不寫任何比例或像素數字；要不要延伸由文件決定（AGENTS §1 第 1 條）。

### 4.3 各種情形的行為

| 項目 | 行為 | 要不要改程式 |
|---|---|---|
| **滑鼠命中** | 指標換成視區像素後，和上一次畫出的元素矩形比（`WorldUiModule.cpp:1057-1066`）。矩形已經是延伸後的，自動一致；原本的空條裡也點得到 | 不用，改註解 |
| **裁切** | 根的裁切從 16:9 的矩形變成整個視區。元素超出視區的部分照舊不畫、不收指標。延伸後的畫布不會超出視區，所以 P3 拿掉的視區檢查不必加回（第 7 節 ★A） | 不用 |
| **`world_ui` 用某台相機的視區**（分割畫面、編輯器預覽） | 延伸到那台相機的視區，不是整個視窗 | 不用 |
| **輸入法候選窗** | 位置由輸入框的視區像素加視區原點算出（`WorldUiModule.cpp:515-525`），跟著元素走 | 不用 |
| **頭頂標示、準星、遊戲 HUD 的字** | 不是 `gyo.ui`，由 HUD 相機的 2D 平面畫（`Overhead.cpp` 的 `PlaceOverhead`），不經過設計畫布，不受影響 | 不用 |
| **HUD 的曲線** | 讀 `graph` 元素排好後的矩形（`WorldPerformanceOverlayModule.cpp` 的 `PublishOverlayGraph`），跟著框移動 | 不用 |
| **中途換全螢幕或改視窗大小** | 每幀排版面前重新讀視區（`WorldUiModule.cpp:637`），換了的那一幀就照新的排。元素不重生，焦點與輸入中的字都留著。命中用上一次畫的版面，和現在相同 | 不用 |
| **超寬 21:9**（例 3440×1440） | 倍率 2，畫布 1720×720。HUD 在螢幕真正的右上角（現在離右邊多 440 px） | 不用 |
| **直向**（例 1080×1920） | 倍率 0.84，畫布 1280×2275.6。寬度剛好、往下延伸；字和現在一樣小 | 不用 |
| **瀏海、圓角（安全區）** | 不處理：`expand` 到視區的邊，和 Bevy、Godot 的縮放層一樣。列在第 11 節 | — |

### 4.4 UI 編輯器

- **讀寫**：編輯器用 Engine 的 codec，`scale_mode` 在「declarations」文字框裡改（`Fragments.hpp:39` 已含 `design_canvas`）。v6 以下的文件改成 `expand` 時，編輯器現有的「用讀得過的最低版本」會自動升到 7（`Fragments.cpp:128-154`）。
- **writer** 必須照文件寫出值；不改的話，編輯器存檔會把 `expand` 悄悄寫回 `fit`。
- **預覽與把手**：預覽就是 `world_ui`，自動延伸到面板大小，拉面板就能看不同比例。把手的畫布外框改用 `fit.size`（`Canvas.cpp:81-85`）。
- 文件資訊那一行加上縮放方式。新文件的預設維持 `fit`：現有的頁都用它，要貼邊的頁由作者選。
- 資產轉換、遊戲讀檔都經同一個 codec，不必另改。

### 4.5 換成 `expand` 的兩份文件

- **效能 HUD**（這批改）：`version` 3 → 7，`scale_mode` → `expand`，其餘不動（位置見 Q1）。作者用 `document` 選項換掉整份的，照他自己的文件。
- **控制台**：`version` 5 → 7、`expand`，而且四個元素改成橫向拉滿：`anchor_max` 的 x 改 1，寬度由 1280／1240 改成 `size_delta` 0／−40。不改寬度的話，3440×1440 上控制台會靠左、右邊空 880 px（440 單位 × 倍率 2），比現在的置中更怪。16:10 上兩種寫法相同。輸出 13 行的高度不變。
- 控制台檔案屬設定頁卡（`local_e1961310`）、還沒進 master，由誰改見第 8 節。

### 4.6 遊戲層的兩處換算（Q2）

背包頁把滑鼠位置換成畫布座標（拖曳中的圖、提示框的位置），自己寫了一份 `CanvasPoint`，另一處自己算提示框的大小。建議照 Q2-A 改用第 4.2 節的兩個函式，刪掉遊戲的 `CanvasPoint`；提示框翻面用的「頁面大小」改讀 `fit.size`。背包頁仍是 `fit`，畫面與操作不變。

## 5. 範圍

- **做**：第 4 節全部；`ui.zh-Hant.md`（第 4.1、4.3 節、第 4.6 節 `PickUiNodes` 那句「`scale_mode` 只有 `fit`」、驗證表）、`performance-overlay.zh-Hant.md`（預設文件的版本）；測試與突變。
- **不碰**：其他頁的文件與排法、`fit` 的行為、`world_ui` 的程式（只改一處註解）、`ui_render`、HUD 的外觀、安全區、`keep_width`／`keep_height` 等其他縮放方式（沒有使用者）。

## 6. 測試、突變、停止條件

### 6.1 測試

| 標記 | 性質 | 位置 |
|---|---|---|
| `[ui-expand-fit]` | 16:10、21:9、直向的倍率、位移 0、延伸後的尺寸；1280×720、1600×900、1920×1080、2560×1440 上和 `fit` 逐值相等（這四個尺寸的位移剛好是 0）；`fit` 的尺寸就是設計尺寸 | `RuntimeTests.cpp` |
| `[ui-expand-anchors]` | 錨在四角與拉滿的元素，像素矩形貼到視區的四邊；同一份改回 `fit` 就停在 16:9 的邊 | `RuntimeTests.cpp` |
| `[ui-expand-pick]` | 相機視區有位移、倍率 2：原本空條裡的按鈕點得到；視區外點不到 | `UiPickingTests.cpp` |
| `[ui-expand-resize]` | 執行中視區由 16:9 變 16:10：下一次排版貼到新的邊，元素實體不變 | `WorldUiTests.cpp` |
| `[ui-expand-ime]` | 空條位置的輸入框，要求的矩形等於畫出的位置 | `WorldUiTests.cpp` |
| `[ui-v7-*]` | 讀、寫回仍是 `expand`；v6 寫 `expand` 拒絕（碼、位置、訊息）；`"fill"` 拒絕（訊息列出可用的值）；`golden_v7` 逐位元組 | `UiContractTests.cpp`、`UiValidationRuleTests.cpp` |
| `[po-expand-top]` | Engine 的 HUD 在 16:10 的視區上，框的上緣與右緣離視區的邊都是 8 單位；曲線在框裡 | `PerformanceOverlayTests.cpp` |
| `[ui-canvas-point]`（Q2-A） | `ToCanvasPoint` 由邏輯像素換到畫布：視窗縮放 2、視區有原點，`fit` 與 `expand` 各一；沒有文件時兩個函式都沒有值 | `RuntimeTests.cpp` |
| 編輯器 | 把手與版面一致的既有測試加 `expand`；v6 文件改 `expand` 後版本是 7、存檔再開仍是 `expand` | `GuiTests.cpp`、`EditingTests.cpp` |

### 6.2 改到的判定（照 navigator 五點）

- `UiContractTests.cpp:199-200`「version 7 不支援」改成 8。守的性質：比最新版更新的版本要拒絕。放寬：7 可讀（契約升版本身）。收緊：無。由誰繼續守：同一條測試（用 8）與 `UiValidationRuleTests.cpp:95`（用 `kUiSchemaVersion + 1`，不必改）。證據：該測試的執行結果。
- `[pvp-i4u-canvas-point]`（`InventoryScreenTests.cpp:245-254`）隨遊戲的 `CanvasPoint` 刪除（Q2-A）。守的性質：邏輯像素換到畫布的整條換算。放寬、收緊：無，因為 `ToCanvasPoint` 收同樣的輸入。由誰繼續守：`[ui-canvas-point]` 用原本的數字（視區 2560×1080、縮放 2、同樣兩點）。`ClientTests.cpp` 的兩處只改呼叫，期望值不動，不算替代：提示框的測試在 1280×720、縮放 1 上跑，換算等於不變；`FirstCellAt`（#608、#611 帶進來的，背包與背包內容第一格的位置）改用文件自己的畫布大小，不再另寫 1920×1080。（位置在 #608、#611 合併後核對過，本頁其他地方的行號是寫宣告時的。）
- `RuntimeTests.cpp:636`、`WrapBindingTests.cpp:608` 只改呼叫的參數，期望值不動。
- `scale mode other than fit` 那一列照舊（`"fill"` 仍拒絕），只改名稱、加訊息的檢查（收緊）。

### 6.3 突變

- 人手條目 7 條（條款）：`expand` 仍置中；延伸到錯的軸；版面起點仍用設計尺寸；v6 接受 `expand`；writer 固定寫 `fit`；HUD 文件改回 `fit`；`ToCanvasPoint` 不乘視窗縮放（Q2-A）。
- `tests/ui_editor/mutations.json` 的 `tools-ui-gizmo-canvas-offset` 的 `find` 會過期，跟著改（這一條帶 `guards`，會進主會話核對清單；性質不變：把手的外框要在 `world_ui` 放畫布的地方）；`tools-ui-gizmo-design-scale` 若那一行有動也跟著改。
- 改動行的自動突變照 card-flow 第 4.3 節。

### 6.4 停止條件

任一條成立就停下回報主會話：

1. 現有頁面的任何 golden 或版面測試，在 `fit` 下的數值改變（第 6.2 節列的之外）。
2. 要改 `world_ui`、`ui_render`、`picking` 的程式（註解除外）才做得到第 4.3 節的行為。
3. 需要第 4.2 節之外的公開介面或資料欄位。
4. 產品程式（不含測試、文件、資料、突變清單）的增刪超過 250 行。
5. 同一個 L1 失敗原因修了兩次還在。

## 7. 〈後續小事〉逐列判

搜「ui」「fit」「縮放」「安全區」。「安全區」沒有任何一列。會被這批碰到觸發條件的：

| 列 | 判 |
|---|---|
| picking P3 #507 的 **★A**（加新的 `scale_mode` 時，要不要加回視區檢查） | **這次做完**：不必加回。前提是「畫布不超出視區」，`expand` 仍成立；由 `[ui-expand-pick]` 守。(1)～(4)、★2 觸發沒到 |
| **`CanvasPoint` 由遊戲自己重算座標** | **這次做**（Q2-A）。選 B 就留著 |
| #526 ui_editor 的 (1)(2)(3)（下一次動 world_ui／Engine ui 的批） | **不做**。(1) 輸入法位置差的是編輯器面板在視窗裡的位移，和縮放無關；(2) 整棵重建是生命週期的問題；(3) 是新的 API。觸發條件不變 |
| #509 picking P4 的 (1)（併進下一張動 `world_ui` 的卡） | **不做**。這批在 `world_ui` 只改註解；收回 System 會動排程，和本題無關 |
| #474 I4-ui 的 (1)(3)(4)（下一次動背包頁／背包畫面的批） | **不做**。這批只換兩處座標的呼叫，不動行為，也不動成本 |
| 「背包新版面審查留下的四件」的 (1)(4)（#592 帶進來的列；下一次動背包頁的批，和功能分開做） | **不做**。拆檔要搬約 470 行，會蓋過這批的差異；(3) 觸發是動 tooltip 的批，這批只換它讀的頁面大小，也不做 |
| performance_overlay「沒給字型＝啟動錯誤」（下一次動 `world_performance_overlay` 的批，已到） | **不做**。它改公開選項與啟動行為，這批在該 Module 只改資料檔兩個值。建議觸發改寫成「下一次改該 Module 的 `.cpp`／`.hpp` 時」 |
| 預設值寫在程式裡的 Module 搬進資料檔（動到該 Module 時由該卡查，已到） | **查了，不做**。效能 HUD 還有 `refreshNanoseconds`、`targetFps`、`minFps`、`kTargetSlack`、`kFastestOverTarget` 寫在 `PerformanceOverlay.hpp:41-57`；搬動要新的資料檔與讀取。登記在第 11 節 |
| gyo.ui 純淨審查的七條（版本門檻集中成表） | **不做**，觸發是縱向容器。這批照現有寫法多一個門檻 |
| `ui.appearance` 偶發、#491 的 `ExtractUi`、HUD 曲線的層級、HUD 文案搬資料檔、遊戲改用 Engine 字型、gyo.ui 執行期顏色、macOS 全螢幕 VSync、Engine 模組審核 | 觸發沒到，不做 |

其餘用關鍵字命中的列已完成，或觸發條件與這批無關。

## 8. 分批、模型、先後

**一個 PR**，三個 commit 段。估計（含測試、文件，不含本頁）：

| 段 | 內容 | 行數 | 模型／檔位 |
|---|---|---|---|
| B1 | 契約 v7、`FitDesignCanvas`、版面起點、codec、writer、ui 與 world_ui 的測試 | 約 350 | Opus／high |
| B2 | 效能 HUD 的文件、編輯器、它們的測試 | 約 120 | Opus／high |
| B3 | Q2-A 的兩個函式、背包頁改用、規格文件、突變清單 | 約 180 | Opus／high |

合計約 650 行，加本頁仍在 2000 行以內，不拆。分開的話，B1 單獨合併時沒有任何畫面用到它。

- 設計審查：Opus／high。純淨 Code Review：Fable／high（Engine 機構，navigator〈純粋な Code Review〉）。突變的分類、判定改動的檢證：Opus／high。
- 時間盒：這一回合的查證 2 h。實作不填，靠停止條件。
- **Mac 建置**：動工後要 `ui`、`world_ui`、`world_performance_overlay`、`ui_editor`、`object_fps_pvp` 的增量建置與測試，時段由主會話排。

**先後**

- **#592（背包 UI）合併後才動工**：Q2 選 A 或 B 都一樣，因為換參數就要改這兩個檔（`InventoryView.cpp`、`InventoryScreen.cpp`；那個分支上的呼叫在 `:300`、`:424`）。
- **設定頁卡的控制台檔**：由後合併的一方改。控制台先進 master，這批跟上主線時改；這批先合併，設定頁卡跟上主線時照第 4.5 節改。不互相等。**這批先合併時，控制台那一半還沒解決**：主會話把它列進設定頁卡的待辦，畫面由設定頁卡請使用者看；兩邊都合併後，使用者說的兩件事才算都修好。
- #596、寶箱、尋路：不碰相同的檔〔讀：遠端分支 2026-12-23 對 `origin/master` 的檔名〕。怪物本體疊在 #592 上，自己對 `InventoryScreen.cpp`、`InventoryView.cpp`／`.hpp` 合計只差 7 行，它排在 #592 之後；和這批誰後合併誰跟上。

**請使用者看畫面**：B1～B3 與測試都通過、設計審查之前，看一次（要起遊戲視窗，先問）。

1. 全螢幕進單人，打開效能顯示：框在螢幕右上角，離頂和離右一樣遠，字的大小沒變。
2. 控制台（若已在 master）：頂邊貼齊螢幕頂端。
3. 主選單、背包、提示框和拖曳：和之前一樣。
4. 切回視窗模式：HUD 還在右上角。

21:9 與直向沒有螢幕可看，只由測試守。

## 9. 使用者決定的（2026-12-23：Q1-A、Q2-A）

### Q1：效能 HUD 要離螢幕頂端留一點，還是完全貼齊？

- **現在**：HUD 的文件寫離頂、離右各 8 單位，在你的螢幕上約 19 px。加上全螢幕上面的空條 96 px，看起來離頂 115 px。空條這批會消失。
- **為什麼要決定**：你說的是「沒到頂部」。空條消失後還會剩 19 px 的留白，要確認這樣算不算到頂。
- **選項**
  - **A 留 19 px**：HUD 靠右上角，離頂和離右一樣遠，和你在 16:9 視窗模式看到的相同。代價：沒有真的碰到邊。
  - **B 完全貼齊**：HUD 的黑框碰到螢幕的上緣和右緣。代價：視窗模式的樣子也會一起變。
- **建議 A**：19 px 是當初設計的留白，不是這次的問題；要改也只是資料檔裡的兩個數字，看畫面時不滿意可以當場換 B。控制台不受這題影響，它會完全貼齊。
- 相關：第 1、4.5 節。

### Q2：背包頁自己寫的座標換算，要不要收進 Engine？

- **現在**：背包頁要知道「滑鼠在畫面設計座標的哪裡」，拖曳的圖和提示框才放得對。Engine 沒有提供，所以遊戲自己寫了一份換算。
- **為什麼要決定**：這批會改變換算的規則（多一種縮放方式），而且收進去會多兩個 Engine 公開函式，公開介面由你定。
- **選項**（玩家看到的都一樣，差在之後做畫面的人）
  - **A 收進 Engine**：之後任何要跟著滑鼠的畫面直接呼叫 Engine，兩種縮放方式都對。遊戲那份刪掉。代價：多兩個公開函式，這批多約 100 行。
  - **B 留在遊戲**：只改到能編譯。代價：下一個頁面要再抄一份；抄的人忘了延伸後的尺寸時，那一頁在 16:10 上提示框會翻錯邊。省下約 100 行，但一樣要等 #592（`FitDesignCanvas` 換參數，遊戲的呼叫一定要改）。
- **建議 A**：換算規則是 Engine 定的，由 Engine 給答案才不會有兩份。12-16 的審查也已經登記要這樣做。
- 相關：第 4.2、4.6 節。

**動工核准同時包含**（沒有另外要選的）：`gyo.ui` 升到 version 7、名稱 `expand`、`FitDesignCanvas` 換參數、第 8 節的模型與檔位。

## 10. 自查

- 判定提到的對象都在第 5 節的「做」裡。控制台檔案沒有這批的判定守著，因為它可能還不在 master；若動工時已在 master，加一條和 `[po-expand-top]` 同樣的測試（四個元素在 16:10、21:9 上貼到頂邊與左右邊）。
- 沒有搬檔，沒有守衛的掃描範圍會變。
- 沒有執行過的：所有畫面與數字都是讀碼與計算；3072×1920 取自主會話的說明，沒有自己量。

## 11. 後續的候選

| 項目 | 觸發條件 |
|---|---|
| 控制台改用 `expand`（第 4.5 節），附貼邊的測試並請使用者看畫面 | 這批先合併時：設定頁卡（`v8-product-pvp-settings-page`）跟上 master 時 |
| #518 的契約版本改用 8、golden 檔名改 `golden_v8` | #518 恢復時 |
| 效能 HUD 的預設值（更新間隔、目標與最低 FPS、寬限）搬進資料檔 | 下一次改 `engine/modules/performance_overlay` 或 `world_performance_overlay` 的 `.cpp`／`.hpp` 時 |
| 安全區（瀏海、圓角）：`expand` 的內縮由 OS 層提供 | 要支援有瀏海或圓角的螢幕，或上手機平台時 |
| 主選單、背包等整頁改排成 `expand` | 使用者要某一頁拉滿時（要重排錨點，每頁各自做） |

## 12. 敵對式檢查

2026-12-23，Opus／high，唯讀；只給宣告（`c978a9d67`）與原始要求。結果：blocker 0、should 4、nit 6，全部採納。報告的摘錄在主 checkout 的 `build/evidence/v8-arch-gyo2-ui-expand/adversarial-check.md`。改完之後沒有再檢查一次。

| 條 | 內容 | 處置 |
|---|---|---|
| S1 | 刪掉的遊戲測試守整條換算，新函式只守後半 | `ToCanvasPoint` 改成直接收邏輯像素，舊數字原樣搬過去（第 4.2、6.1、6.2 節） |
| S2 | 漏判四列已到觸發的〈後續小事〉 | 補判（第 7 節），兩項進第 11 節或改觸發 |
| S3 | 21:9 控制台右邊空的是 880 px，不是 440 px | 改（第 4.5 節） |
| S4 | 規格第 4.6 節那句會變成錯的現況，卻不在範圍 | 加進範圍（第 5 節） |
| N1 | 漏列兩個測試的呼叫 | 補（第 2、6.2 節） |
| N2 | 「每個浮點數都相等」不是普遍成立 | 改寫，測試寫明尺寸（第 4.2、6.1 節） |
| N3 | #518 的宣告也要用 v7 | 寫明撞號與處理（第 4.1、11 節） |
| N4 | 選 Q2-B 時等不等 #592 說法不一 | 兩個選項都等（第 8、9 節） |
| N5 | 行號指到定義而不是呼叫 | 改（第 8 節） |
| N6 | 控制台沒有判定，也沒有登記 | 登記並指定誰改、誰請使用者看（第 8、10、11 節） |

## 13. 設計審查與純淨 Code Review

2026-12-24，對象 `4401d0a0e..f54fdcc8b`，都是唯讀。設計審查 Opus／high：blocker 0、should 0、nit 5。純淨審查 Fable／high：沒有擋合併的問題，中 2、低 3。報告的摘錄在 `build/evidence/v8-arch-gyo2-ui-expand/`（`design-review.md`、`pure-review.md`）。

| 內容 | 處置 |
|---|---|
| `ToCanvasPoint` 沒寫清楚結果從哪裡算起、哪種元素能直接用 | 補註解與規格第 4.3 節 |
| `MakeFit` 只剩轉呼叫 | 刪掉，四處直接用 `FitDesignCanvas` |
| 編輯器用自己的文件重算畫布，元素的位置卻來自上一次排版 | 改讀 `CanvasFitOf`，一次呼叫只算一次；突變 `tools-ui-gizmo-design-scale` 的 `find` 跟著改，性質不變 |
| 編輯器顯示縮放方式的名字是二選一 | 改成 `switch`，加第三種時編譯器會提醒 |
| `FitDesignCanvas` 沒寫前提 | 補註解（兩個尺寸都大於 0） |
| `[ui-expand-ime]` 的輸入框沒有整個落在空條裡 | 視窗改高（640×480），期望值跟著算 |
| `[ui-editor-expand]` 靠迴圈的順序找比較對象 | 在同一輪裡切回 `fit` 再比 |
| 縮放方式的名字做成一對公開函式，codec、writer、編輯器共用 | 不做：會多出第 4.2 節以外的公開介面；改成 `switch` 後，漏改已有編譯器提醒 |
| 像素與設計單位的換算做成 `UiCanvasFit` 的成員 | 不做：同上；Engine 以外要換算的只有背包頁一處和編輯器一處 |
| 版本門檻取名、版本測試改成迴圈 | 不做：整個契約既有的寫法，不是這批帶來的 |
| 視區右緣、下緣外第一個像素可能因捨入而命中 | 不做：`fit` 原本就有同樣等級的誤差（設計審查用小程式掃過尺寸），只影響剛好在邊界上的點 |
