# 寫死必填的修正：事前宣告（`v8-arch-gyo2-required-assets-fix`）

把「寫死必填、缺一個就整個起不來，但其實可以遺棄或選用」的地方（審查報告的 (b) 類）改成「有就用、沒有就遺棄並告知」。另外整理三個要推翻既有決定的問題交使用者（第 9 節）。

## 0. 狀態與根據

- **狀態**：
  - A1～A3、B2～B4：使用者 2026-12-04 在主會話說「#433 核准」（head `9fa5b9037`，HANDOFF `v8-arch-gyo2-approve-433`），已動工。
  - **修訂 1（2026-12-05）**：第 9 節三題使用者在 side chat 決定（E3「C，下一個」、E2「D，留清單，下一個」、M4「B，下一個」；主會話轉述，HANDOFF `v8-arch-gyo2-required-fix-e3-summary-exclude`、`-e2-typed-targets`、`-m4-reader-defaults`）。本修訂：拿掉 B1（併入 E2 的 D）、新增 PR C（C1、C2）、PR B 加 B5（4.4 節）。
  - **修訂 2（2026-12-05）**：使用者看過修訂 1 後在 side chat 說「A，下一個」（主會話轉述，HANDOFF `v8-arch-gyo2-required-fix-rev1-review`）：照修訂 1，改兩點——C2「宣告排除又寫了雜湊函式」現在就定成登記時 `static_assert` 擋下（不留到子宣告）；B5 `placeholder_color` 不寫改成給預設顏色（文字顏色降低 alpha，照 Godot）。另兩點照本卡的做法：C1 的 `ApplyInput<T>` 模板標籤（名字常數由 `"ApplyInput:"` 加 T 的名字常數在編譯期組成；要改元件登記的形狀時動工時停下來問）、B5 的 `rect` 預設填滿父元素。
  - **C1、C2、B5 等使用者本人在主會話核准修訂 2 後才動工**；side chat 的決定不等於動工前核准。
  - 作者 Opus 5.5／high（任務卡，GYO2 重建主會話 `local_cb825af5` 開出）。
- **使用者原話**（主會話轉述）：「審查結果，開一張新卡處理。如果對應的功能還有活動的任務卡的話，只是通知就好。」
- **審查報告**：`build/evidence/gyo2-required-assets-review/report-2026-12-04.zh-Hant.md`（主 checkout，git 不追蹤；審查卡 `local_69286633`，基準 `origin/gyo2` `71fe5b46d`）；gyo2 HANDOFF `v8-arch-gyo2-hardcoded-required-review-result`。
- **讀的版本**：`origin/gyo2` `3abb93aa9`。審查之後 gyo2 前進了 60 個 commit，本宣告的行號都照這個版本重驗過（審查報告的行號有位移，內容屬實）。
- **上段／下段**：分批寫在第 5 節。Engine 那條線全是上段（Kernel、`gyo.ui` 資料契約、公開介面、boot_logo 的 Design Invariant BL-5）。

## 1. 先用遊戲講

- 美術還沒做好命中回饋的設定檔 `ui/hit_feedback.json`：今天 Client 開不起來（`client_main` 關窗、以錯誤結束）。改後：Client 照常開，命中時沒有閃光、沒有震動，載入時 log 記一行「hit_feedback.json 沒有，命中回饋不出」。
- 某把武器的第三人稱持握點（grip socket）寫了角色身上沒有的名字：今天整個 Client World 中斷。改後：別的玩家手上看不到那把槍的模型，載入時記一次；身體、hitbox 照常。
- object_connect 的一張游標圖檔不見了：今天遊戲起不來。改後：遊戲照常，畫面上用系統游標，載入時記一次。
- Engine 的 UI：HUD 文件裡某個元素要的 binding 這一幀沒給：今天整份 HUD 消失。改後：只有那個元素不畫，失敗留在 `UiRootState` 讓產品讀。

## 2. 原則（每一處都拿這兩句對照）

1. **錯誤只告訴外面發生了什麼，不替外面決定怎麼處理**（AGENTS §1.9）。
2. **遺棄＝那個效果不出，告知一次**：
   - 遊戲層：載入時 `Base::Log` 記 Warning，每個物件（檔、段落、武器、圖）一次，不每幀記。
   - Engine 層：Engine 的 Module 不寫 log（目前 `engine/`、`plugins/` 沒有一處呼叫 `Base::Log`）。失敗放在作者讀得到的狀態裡，照現成的範本 `sdl_audio` 的 `AudioOutput::Failure()`（`plugins/sdl_audio/include/plugins/sdl_audio/AudioOutput.hpp:91`）與 `UiRootState::failure`。要不要記 log、怎麼顯示，由產品決定。
3. **沒寫＝不要這個效果；寫了就要寫對**：這次只放寬「缺」。欄位或段落有寫、但型別或範圍錯，照舊拒絕（那是資料契約，屬 (a)）。

不加防誤用的守衛；不改 `Result` 的機制。

## 3. 範圍

| 做 | 不做（原因） |
|---|---|
| G5、G6、G7、G8（object_fps_pvp） | G1、G2、G3、G11：已通知 #397 空手揮拳（`local_b96a35f4`） |
| C1、C2（object_connect） | G4、E4：已通知音效卡 #427（`local_81a33a27`），#427 合併後由它的下一批做 |
| E1、M1、M2、M3、M5（Engine） | G9：已通知背包 I4（`local_4ea58a15`） |
| 第 9 節三題的整理與推薦 | E2、E3、M4 的實作：等使用者決定；決定要改時，本卡加一批並寫修訂 |
| | (c) 類全部（等資訊）；G10 的 17 個角色片段回退規則（(c)） |
| | G5 裡 `sfx.json` **檔內**的 cue：音效卡的範圍；本卡只做**檔案層級**（檔不在） |

## 4. 逐處設計

### 4.1 遊戲 object_fps_pvp

**G5：四個呈現設定檔**（`games/object_fps_pvp/src/client/ClientWorld.cpp:3328-3372`，`LoadPresentation`）
- 現況：`audio/sfx.json`、`ui/doors.json`、`ui/hit_feedback.json`、`ui/overhead.json` 讀不到任何一個，`LoadPresentation` 回 `nullopt`，`client_main` 以錯誤結束。
- 改：檔不在 → 那個檔管的效果全部不出（對應的 settings 是「沒有」），記一次。檔在但內容不合法 → 照舊回錯誤（原則 3）。
- 形：`PresentationContent` 的 `doors`、`hitFeedback`、`overhead` 變成「可能沒有」（`std::optional` 或各 settings 內的空狀態，實作時照讀的一方哪個少改選）；`sound` **不變成 optional**：`sfx.json` 不在＝預設建構的 `SoundSettings`（0 個 cue）＋清單一筆（檔案層級），和音效卡「缺 cue＝那個 cue 不出聲」同一個語意，`LoadViewmodel(..., content.sound)` 不用改（2026-12-04 與音效卡對齊）；`LoadPresentation` 回內容與「遺棄清單」（檔名＋原因），呼叫的一方逐筆 `Base::Log` Warning。
- 讀的一方：`RequestAssets`（`:578-605`）、`PlaySounds`、命中回饋、頭頂名牌、門的畫法，沒有 settings 時不做。
- 不在範圍：`weapons/` 的部分（`LoadViewmodel`，G1～G3，#397）。

**G6：效果段落整段必填**（`present/HitFeedback.cpp:50-94`、`present/Overhead.cpp`、`present/DoorPicture.cpp:16-20`）
- 現況：`flash`、`hp_highlight`、`direction`、`shake`、`hit_marker`（含 `kill`）以及 Overhead、門的各段都用 `data::Member` 取，缺一段整檔讀不進。
- 改：每一段可以不寫；不寫＝那個效果不出，記一次（每檔每段一次）。段落有寫，段內的數字照舊必填、照舊檢查範圍（原則 3）。
- 形：各段在 settings 結構裡變成「可能沒有」；用到的地方沒有就跳過。
- Overhead 的 `head_clearance_metres` 不是效果，是名字與血條的擺放高度：寫了 `name` 或 `bar` 時必填（缺了報錯並點名），兩段都沒寫時可以不寫、不告知（PR A 純粹審查第 6 項，主會話裁定，HANDOFF `v8-arch-gyo2-required-fix-overhead-clearance`）。
- 版本：不升（只放寬讀的一方；這些檔沒有別的讀者，也沒有工具寫）。

**G7：第三人稱的 shoot／reload 片段**（`character/CharacterRig.cpp:185-188`，`WeaponSet`）
- 現況：武器與角色都沒有 shoot 片段，或有彈匣卻沒有 reload 片段，就 throw，Client 與 Match 都起不來。
- 執行期已經有回退：`RoleClip` 回 `nullptr`（`:390-396`），`ComposeBody` 改播 idle 的動作（`:450-466`），由 [tp-compose-no-shot]（`tests/object_fps_pvp/world/HoldingTests.cpp:206`）鎖著。
- 改：只拿掉這兩個載入時的 throw。不加遺棄 log：這不是「效果不出」，是規則已經寫好的決定性回退；兩端讀同一份資料、有 digest 對齊（`ContentHash.cpp`），姿勢與 hitbox 兩端相同。
- 這個姿勢影響 hitbox（`PvpWorld.cpp` 的 `PoseBody`→`PlaceHitShapes`），所以列上段（第 5 節）。
- 不碰：`:170-176` 的角色限制（G13）、17 個角色片段（G10）、`clipFor` 的 dereference（只有 G10 拿掉角色片段檢查時才要改）。
- 對齊 #397：已去問（第 8 節）。

**G8：grip socket 找不到**（`ClientWorld.cpp:586-592`，`RequestAssets`）
- 現況：註解寫「told here, once」，實際 `return Failed(...)`，Client World 中斷。
- 使用端已經能處理沒有 socket：`:960-963` 遇到 `!socket` 就 `continue`（不畫那把武器）。
- 改：找不到 → `heldSockets` 推 `nullopt`、記一次（每把武器一次），其餘照跑。第三人稱手上的武器模型只影響畫面，不影響 hitbox。

### 4.2 object_connect

**C1：游標圖**（`games/object_connect/src/runtime/RuntimeWorld.cpp:73-88`）
- 現況：三張游標圖和 levels、nodes、字型放在同一組 `Ready`，缺一張就 `Failed`。同一個函式裡音效已經是「缺了就 warn、保持安靜」（`:97-107`），這就是範本。
- 改：游標圖移出必要的那組，照音效的寫法等它們都結束（`allFinished`），失敗的記一次。
- 連帶：游標圖缺了的時候，系統游標也會被藏起來（`:323-325`，`window->cursorVisible = !next.custom`），畫面會完全沒有游標。改成：那個圖示的圖沒有時，`custom` 為 false、系統游標照常顯示。
- 繪圖端本來就能處理（`Drawing.cpp:186-190`、`:251`）。

**C2：地圖與節點的 texture_path**（`GameData.cpp:88-123` 的 `MapTableLoader`、`NodeTableLoader`）
- 現況：貼圖用 `ReferencePath` 掛成表的依存，`view->Ready` 把依存的失敗算進 `failures`、`complete` 變 false，`LoadGameData` 回 `Failed`。
- 改：分開「圖的依存」和「地圖的依存」。地圖 CSV 與表本身仍是必要的（(a)）。只有圖會是 node 表與 map 表的依存（這是這個遊戲自己的 loader 定的），所以 `parent` 是 node 表或 map 表的失敗＝圖的失敗：記一次、那張圖不用。必要的那組改看「表本身都 Loaded、依存都結束」（`dependenciesFinished`），不看 `complete`。
- 繪圖端本來就能處理缺圖：`PuzzleDrawing.cpp:197-200` 沒有圖時改畫程序生成的圖。
- 實作時若 `AssetReadyFailure` 的資訊不足以分開，先停下回報，不在 Engine 加欄位。

### 4.3 Engine

**E1：排序指向「已宣告但沒有成員」的 set**〔修訂 1：B1 拿掉，E1 併進 C1（E2 的 D），4.4 節；下面是原設計，留作紀錄〕（`engine/ecs/kernel/src/Scheduler.cpp:214-218`、`:244-248`、`:261-268`、`:284-291`）
- 現況：`Exists` 只看 `setMembers_`（有成員的 set）。同一個函式判斷「加入 set」時用的 `knownSets` 已經知道這個 set 宣告過，判斷排序目標時卻沒用，所以宣告過的空 set 被當成「名字不存在」報 D-E4。
- 改：`Exists` 也認這個 schedule 宣告過的 set。`Resolve` 對空 set 回空清單＝不加任何邊。名字真的不存在時，D-E4 照舊（那是 E2，第 9 節）。
- 系譜：Bevy 的空 set 是正常節點，flatten 時把經過它的邊接起來（`bevy_ecs/src/schedule/schedule.rs:1198-1219`、`graph/dag.rs:585-591`）。GYO 的空 set 不加邊，「A before 空 set before B」的遞移不保留——和 Bevy 不同。宣告過的空 set 的遞移要不要保留，本卡判「不保留」：今天空 set 根本建不起來，沒有人依賴這個遞移；要保留得在 Scheduler 加虛擬節點，是機制的擴大。寫進第 10 節。
- 連帶：transform、camera 的三個突變（`tf-set-membership-missing`、`tf-default-stage-last` 的 expect、`cm-update-set-missing`）之前是靠「空 set 在啟動報 D-E4」殺的（`docs/dev_logs/2026_11_23_gyo2_sdl_transform_camera.zh-Hant.md:20`）。E1 之後要由行為案例（讀 set 之後的 System 讀到舊值）殺；存活的話補行為案例，不改回啟動錯誤。

**M1：缺 binding 整個 root 不畫**（`engine/modules/ui/src/UiRuntime.cpp:972-1011`、`:1029-1056`；`engine/modules/world_ui/src/WorldUiModule.cpp:289-292`、`:362-366`）
- 現況：`WalkElements` 裡任一元素求值失敗，`Compose`／`Update` 整個回 `Err`；world_ui 把它寫進 `state.failure` 後 return，整份文件不畫。同一個 Module 裡缺字型、缺圖只略過那一個元素（`docs/architecture/target/v2/ui.zh-Hant.md:116`）——標準不一致。
- 改：**單一元素**的求值失敗（`MissingBinding`、binding 值型別不符、清單項目缺欄位）只略過那個元素與它的子元素；其餘照畫。
  - `Compose`：`UiFrame` 加 `skipped`（元素 id＋`UiFailure`）。
  - `Update`：被略過的元素這一幀不參與命中與焦點、不產生事件；簽名不變（回報由 `Compose` 擔，兩者每幀都跑）。正在編輯的欄位的 binding 不見時，結束編輯（同「binding 被改時丟棄編輯」，UI-4）。
  - world_ui：`UiRootState` 加 `skipped`，每幀照 `Compose` 的結果寫。
  - **整份**的失敗（文件還沒到或驗證不過、viewport 不合法、canvas 的 backdrop 顏色不在）照舊：`state.failure`、這一份不畫。
- 公開介面（`UiFrame`、`UiRootState`）多一個欄位：上段。
- 文件：`ui.zh-Hant.md` 第 147 行第 4 點、第 245 行第 8 點改寫（最終文字在合併前核准）。

**M2：`focus_order` 必須列全**（`engine/modules/ui/src/UiValidation.cpp:590-606`）
- 改：拿掉「必須含每個可互動元素」（`:596-603`）。保留：不准重複、列的每個 id 必須是可互動元素（引用完整性，原本由「數量相等＋每個都在」合起來保證，改成直接檢查）、`default_focus` 必須在 `focus_order` 裡。沒列的元素：滑鼠照常能按，鍵盤導覽跳過它。
- 系譜：Bevy 的 `TabIndex` 選用，沒有的不進 Tab 導覽（`bevy_input_focus/src/tab_navigation.rs:55-66`）——照這個。Godot 自動算順序（`godot/scene/gui/control.cpp:3183`）不採：那是替作者決定順序。
- `focus_order` 這個鍵本身仍必填（可以是空陣列）。改鍵是格式問題，歸 M4。

**M3：每個 binding 都必須有 `preview`**（`UiDocumentCodec.cpp:677`、`:640-644`；`UiValidation.cpp:528-560`）
- 現況：`preview` 是設計期給工具的樣本，執行期只有 `ComposePreview`／`EvaluatePreviewLayout`（`UiRuntime.cpp:1307-1335`，編輯器預覽）用，`Compose`／`Update` 不用（[ui-no-preview-fallback]）。
- 改：`preview` 可以不寫。`UiBindingDeclaration::preview` 變成「可能沒有」；有寫的照舊檢查型別、enum 值域、清單欄位。`ComposePreview` 遇到沒有 preview 的 binding：那個 binding 不放進表，用到它的元素照 M1 略過、列進 `skipped`。
- writer：有才寫。
- 對齊 tools-port（#428 T4 ui_editor 之後用 world_ui 畫預覽）：會通知它「preview 可能沒有」。preview 該不該留在 Engine 已轉工具移植卡（第 10 節）。

**M2、M3 都不升 `gyo.ui` 版本**：只放寬讀的一方，今天合法的 v1、v2 文件結果相同，writer 對它們輸出不變，三個 golden 不動（M4 的子 agent 讀碼推論，實作時以測試為準）。gyo2 只有一個 reader（Engine 的 `UiDocumentCodec`，工具也呼叫它）。

**M5：作者的開機圖讀不到**（`engine/modules/boot_logo/src/BootLogoModule.cpp:122-141`、`:152-165`）
- 現況：`setup.Report(BL-E1～E3)`，Product 起不來。這是 BL-5（`boot-logo.zh-Hant.md:43`），使用者 2026-11-28 照建議核准整份宣告時定的。
- 改：讀不到 → 不畫圖，只畫背景，時間與閘門照常（`seconds`、生成閘門、淡出都不變）；失敗放在 Product buffer 的公開物件，照 `AudioOutput::Failure()` 的形（暫名 `BootLogoPicture::Failure()`，碼仍是 BL-E1～E3，`PictureFailureCode` 移到公開標頭）。「Engine 不拿自己的 logo 代替作者的圖」照留。
- BL-5 改寫成「讀不到是告知，不是啟動錯誤」：**這是改 Design Invariant**。使用者 2026-12-04 在 side chat 選 A 時已含 B4 改 BL-5（HANDOFF `v8-arch-gyo2-required-fix-bl5-preview`）；最終文字在合併前核准。
- 系譜：Godot 記錄後改用預設的 splash（`godot/main/main.cpp:3994-4000`）；本卡不換成 Engine 的圖，只畫背景。

### 4.4 第 9 節的決定帶來的批次（修訂 1、修訂 2）

這三批推翻既有決定，最終文字在合併前核准。細節（命名、介面形狀）在各批動工時照命名規範與別家源碼自己判；碰到下面「要先問」的才停下來問。

**C1：排序目標改成型別標籤（E2 的 D，取代 B1）**
- 使用者原話（主會話轉述）：「D，留清單，下一個」；過程中：「能不能改？這個問題我認為是機制問題。rust 在編譯器就處理掉了，其實這種問題不應該帶到執行期來處理的。」「我是說 bevy 和 unity 在編譯期就處理了。」
- 改：
  - `Mount::before`／`after`／`sets` 與 `SetOptions::before`／`after` 的目標，從字串改成**型別標籤**。標籤帶顯式名字常數，例：`struct UpdateCameras { static constexpr std::string_view name = "UpdateCameras"; };`，寫法 `mount.After<Camera::UpdateCameras>()`。拼錯是編譯錯誤。
  - 名字仍是顯式常數，不用編譯器產生的名字（kernel spec `docs/architecture/plans/kernel/spec.zh-Hant.md:228`、B.6 風險 1 `:314`）。邊的比對與 `FrozenRegistry` 裡的紀錄都用這個常數。
  - 當作目標的 System、set、sync point 都要有標籤；登記時帶上它（`AddSystem` 的形狀在 C1 動工時定）。
  - 目標所屬的 Module 這一次沒有載入（執行期找不到）＝這條排序不存在，啟動照常、不是錯誤。
  - 沒對到的排序列在 `FrozenRegistry` 的清單（暫名「未解析的排序」：誰、哪個 schedule、before／after、目標名），只供診斷，作者的測試可以讀、可以斷言它是空的。Kernel 不寫 log。
  - E1（指向宣告過但沒有成員的 set）同一條規則：不加邊、不報錯；空 set 是宣告過的名字，不進「未解析」清單。
- 推翻：kernel spec 決定表第 4 列（D-E4，`spec.zh-Hant.md:484`、`:552`）。`StartupCode::DE4` 拿掉（`Registry.cpp:124`；測試直接用到的 5 處：`tests/common/kernel/` 的 Coverage、RegistrationRound、Registry、Scheduler，加上 camera、transform 的守衛各 1 處，逐一改判定）。
- 改寫：DI-KS 15（啟動錯誤清單少 D-E4；`docs/architecture/target/kernel.zh-Hant.md:73`）、DI-KS 25（`FrozenRegistry` 多「未解析的排序」；`:109`）。`RemoveSystem` 的「引用者必須顯式改」（`kernel-subtract-structure-declaration.zh-Hant.md:122`）跟著改：被拿掉的 System 是目標時，那條排序列進清單。
- Kernel 公開介面改了（`Registry.hpp:151-159` 的 `Mount`、`Declarations.hpp:64-69` 的 `SetOptions`）：上段。
- 依賴方向（AGENTS §1.3）：排在別的 Module 前後要 include 對方宣告標籤的 header。Engine 現有跨 Module 的排序 9 處，**全部已經 include 對方的 header**（今天要拿名字常數），方向不變：
  - camera → transform（`CameraModule.cpp:129`）
  - visibility → transform、camera（`VisibilityModule.cpp:86-87`）
  - window_camera → window（`WindowCameraModule.cpp:41`）
  - world_render → camera（`WorldRenderModule.cpp:122`）
  - world_timeline → transform、camera（`WorldTimelineModule.cpp:365`）
  - ui_render → camera_render（`UiRenderModule.cpp:249`）
  - net → rollback（`NetModule.cpp:264` 的 `"RunRollback"`；`NetModule.cpp:15-16` 已 include rollback）
  - 直接寫字串、要改成標籤的：`NetModule.cpp:225-264`（7 處）、`BootLogoModule.cpp:186`（1 處）。
- 呼叫點（`git grep` 寫 `before`／`after`／`sets`／`r.Set` 的行，含少量雜訊，動工時列實際清單）：engine 約 41、plugins 23、games 107、tests 203、tools 9、examples 3。
- **動工時要先定、可能要問的**：名字由執行期組出來的目標——`Replication.hpp:1228` 的 `"ApplyInput:" + name`（`ClientWorld.cpp:2713` 排在它前面）、`SDLWindowPlugin.cpp:213-219` 與 `WorldUiModule.cpp:385-393`、`RuntimeWorld.cpp:342-343` 這類把目標當參數傳的輔助函式。參數化的輔助函式改成收標籤（模板或標籤值）是機械式的；`ApplyInput:<元件名>` 這種「每個型別一個 System」要一個模板標籤（例 `Net::ApplyInput<PlayerInput>`），它的名字常數怎麼組（元件的名字今天是登記時的執行期字串）會碰到「名字一律顯式」。本卡的建議：模板標籤的名字常數由元件型別自己的顯式名字常數組成；若要動元件登記的形狀，就停下來問。〔修訂 2：使用者同意照這個做法——`ApplyInput<T>` 的名字常數在編譯期由 `"ApplyInput:"` 加 T 的名字常數組成；要改元件登記的形狀時，動工時停下來問〕
- stage、schedule 的名字照舊是字串（不在 E2 的範圍）。
- 系譜：
  - Bevy：`SystemSet` 是型別（`bevy_ecs/src/schedule/set.rs:59-75` 的 `define_label!`），`before`／`after` 收 `IntoSystemSet`（`schedule/config.rs:376`、`:403`），system fn 本身也可當目標（`set.rs:265-290`，`SystemTypeSet` `:184`）。目標不存在時自動建空 set、順序靜默消失（`schedule.rs:1198-1219`）。
  - Unity Entities：`[UpdateBefore(typeof(X))]`／`[UpdateAfter(typeof(X))]`／`[UpdateInGroup(typeof(G))]` 收 `Type`（`Unity.Entities/ScriptBehaviourUpdateOrder.cs:22-41`、`:50`、`:143`）；目標不在時 `LogWarning` 後忽略（`ComponentSystemSorter.cs:553-562`）。
  - 和兩家不同處：名字是顯式常數（不用型別名，B.6 風險 1）；沒對到的排序交成清單、不寫 log（同 E3 的「作者用測試守」）。

**C2：登記時可宣告「不進摘要」（E3 的 C）**
- 使用者原話（主會話轉述）：「C，下一個」。
- 改：
  - 登記元件、Resource、訊息時可以宣告「不進摘要」（暫名 `summary = false`，正式名稱照命名規範定）。宣告了的型別不進 `World::Summary`。
  - 宣告做成**編譯期**的（型別上的常數或登記的模板參數，形狀在 C2 動工時照命名規範與 Bevy、lightyear 定），不做成執行期選項。
  - 宣告了的型別不能有雜湊函式：登記處 `static_assert(!(宣告排除 && Hashable<T>))`（`Hashable` 是 `engine/ecs/kernel/include/engine/kernel/Hash.hpp:89` 現有的 concept），編譯錯誤的訊息點名型別。〔修訂 2〕
  - 理由（使用者，修訂 2）：同一個雜湊函式同時給 `World::Summary` 和權威 digest 用；權威同步的型別一定是模擬狀態、一定要進摘要，所以「排除但又有函式」本身就是矛盾，不該留到執行期。
  - 權威 `authority.Component<T>` 在編譯期查「有沒有雜湊函式」（DI-A 12）：排除的型別沒有函式，登記給權威會編譯不過——這個檢查重新有效。
  - 沒宣告、也沒有雜湊函式、在 World 裡有值的型別：照 (d) 在 `Summary` 回 `HashMissing`。
  - 現有 218 個空的 `HashValue(...) {}`（9.1 節的數法）改成宣告、刪掉空函式。
- 改寫：DI-KS 27（`kernel.zh-Hant.md:115`：排除的型別不雜湊）、DI-KS 25（`FrozenRegistry` 列出每個型別在不在摘要裡）。摘要格式 `gyo.kernel.world-summary` 要不要升版：排除的型別今天是空函式（雜湊不寫任何位元組），改成不呼叫，結果相同；C2 動工時以 J-32 golden 實測，結果不同才升。
- ~~動工時要先定的：宣告了又寫了雜湊函式時怎麼辦~~〔修訂 2：已定，登記時 `static_assert` 擋下，見上〕。
- **動工時要先定、可能要問的**：宣告放在型別上還是登記處。放在型別上，218 處空函式就地換成宣告；放在登記處，宣告搬到各個登記的地方（和型別分開）。兩者都能 `static_assert`；若要改元件登記的形狀，同 C1 的規則，停下來問。
- 系譜：Unity `[ChunkSerializable]`（作者宣告的出口，`Serialization/SerializeUtility.cs:2213-2229`）；lightyear 逐型別 opt-in（9.1 節表）。

**B5：`gyo.ui` 的 reader 用預設值（M4 的 B）**
- 使用者原話（主會話轉述）：先要求「核對一下」，核對完：「B，下一個」。side chat 核對過的出處：Bevy `ui_node.rs:479-486`、`:2561-2572`，`bevy_text/src/text.rs:1492-1497`、`:845-857`；Godot `packed_scene.cpp:1064-1078`、`theme_owner.cpp:228-240`、`theme_db.h:84-88`。
- 改（只改 reader，`UiDocumentCodec.cpp`）：
  - `rect` 與它的五個欄位可以不寫（`:206-214`、`:474`），用預設值（下表）。
  - 填色類不寫＝不畫那一層：panel `color`（`:484`）、`background.normal`（`:366`）、slider 三色（`:511-513`）、image `tint`（`:491`）。
  - `text_color` 不寫＝白（`:383-384`）。
  - `placeholder_color`（`:540-541`）不寫＝**文字顏色降低 alpha**（下表）。依 M4 B 的分類 placeholder 屬文字類，不屬填色類：文字類不寫給預設顏色，填色類不寫不畫。〔修訂 2；修訂 1 原本是「不寫＝不畫 placeholder」〕
    - 讀進來時 `placeholderColor` 留空字串；執行期（`UiRuntime.cpp:824-829`）在空字串時用「這個 text_field 的文字顏色，alpha 乘 0.6」。
    - 驗證（`UiValidation.cpp:421-422`）：空字串改成合法（＝用預設）；寫了名字但調色盤裡沒有，照舊拒絕。`UiValidationRuleTests.cpp:364`「placeholder colour missing」那一列逐條改判定。
    - writer（`UiSerialization.cpp:302-306`）：`placeholderColor` 是空字串時不寫 `placeholder_color` 這個鍵（寫出空字串會變成一個不存在的顏色名）。三個 golden 都寫了值，不受影響。
  - 照舊必填：根層級 `fonts`、`default_font`、`colors`（`:738-747`），canvas `backdrop_color`（`:686`）。
  - writer 照舊全寫，三個 golden 不動，不升版本（不出 v3）。「golden 不動」以實際測試確認。
- `rect` 預設值（草案；本卡判「填滿父元素」，最終在合併前給使用者看）：

  | 欄位 | 預設 | 理由 |
  |---|---|---|
  | `anchor_min` | (0, 0) | 和 `anchor_max` 一起＝四邊貼齊父元素 |
  | `anchor_max` | (1, 1) | 同上 |
  | `pivot` | (0.5, 0.5) | 置中；填滿時 pivot 不影響位置 |
  | `position` | (0, 0) | 不偏移 |
  | `size_delta` | (0, 0) | 和父元素同大 |

  - 修訂 2：使用者同意「填滿父元素」（相當於 Godot 的 Full Rect）。對照：Godot `Control` 預設零大小（`scene/gui/control.h:231-232`），Bevy 預設 auto（`ui_node.rs:816` 起的 `Node::DEFAULT`）。
  - 比過的另一型：uGUI 新建 `RectTransform` 是錨點置中＋100×100、Godot `Control` 是左上角＋0×0。前者要一個沒有根據的魔數，後者畫出來看不到；「填滿父元素」兩個問題都沒有，只寫一行字的 HUD 文件不寫 `rect` 也看得到。
- 文字類的預設值（修訂 2，給使用者看）：

  | 欄位 | 不寫時 | 根據 |
  |---|---|---|
  | `text_color` | 白 (1, 1, 1, 1) | Bevy `TextColor` 預設白（`bevy_text/src/text.rs:1492-1497`） |
  | `placeholder_color` | 這個 text_field 的文字顏色，alpha × 0.6（`text_color` 也沒寫時＝(1, 1, 1, 0.6)） | Godot LineEdit 的 `font_placeholder_color` 是 `font_color` 同色、alpha 0.6（`scene/theme/default_theme.cpp:101`、`:107`、`:425`）。Godot 的 `font_color` 是淺灰 0.875；我們的文字預設是白，所以只照「同色、alpha 0.6」的比例，不照它的灰階值 |

- 上段：`gyo.ui` 資料契約（Editor↔Runtime）的接受範圍。
- 文件：`ui.zh-Hant.md` 寫預設值表（最終文字在合併前核准）。

## 5. 批次與模型／檔位

```
v8-arch-gyo2-required-assets-fix（三個 PR；修訂 1）
├─ PR A 遊戲層
│  ├─ A1 v8-product-optional-presentation   ｜G5 G6 G8：呈現檔與段落可缺、grip 不中斷 ··· 下段 Opus／high
│  ├─ A2 v8-product-tp-clip-load-check      ｜G7：拿掉 shoot／reload 的載入檢查 ········· 上段 Opus／high
│  └─ A3 v8-product-connect-optional-images ｜C1 C2：游標圖與貼圖可缺 ··················· 下段 Opus／high
├─ PR B Engine（UI、boot_logo）
│  ├─ （B1 拿掉：併入 C1）
│  ├─ B2 v8-arch-gyo2-ui-skip-element       ｜M1：只略過失敗的元素 ························ 上段 Opus／high
│  ├─ B3 v8-arch-gyo2-ui-optional-entries   ｜M2 M3：focus_order 不必列全、preview 選用 ···· 上段 Opus／high
│  ├─ B4 v8-arch-gyo2-boot-logo-told        ｜M5：開機圖讀不到改成告知 ··················· 上段 Opus／high
│  └─ B5 v8-arch-gyo2-ui-reader-defaults    ｜M4：gyo.ui 的 reader 用預設值 ················ 上段 Opus／high〔修訂 1，待核准〕
└─ PR C Kernel〔修訂 1，待核准〕
   ├─ C1 v8-arch-gyo2-typed-order-targets   ｜E2 E1：排序目標改型別標籤、沒對到的列清單 ··· 上段 Opus／high
   └─ C2 v8-arch-gyo2-summary-exclude       ｜E3：登記時宣告不進摘要、218 個空函式換掉 ···· 上段 Opus／high
```

| 批 | 上段／下段與根據 | 實作者 | 改判定的檢證者 | 估時 |
|---|---|---|---|---|
| A1 | 下段：只動 Client 的呈現；這些檔沒有工具、不上網、不進 digest | Opus／high | Opus／high | 3～4 h |
| A2 | 上段：Match 接受的內容（資料格式）變寬；姿勢進 hitbox | Opus／high | Opus／high | 1 h |
| A3 | 下段：遊戲自己的 loader 與畫面 | Opus／high | Opus／high | 2 h |
| ~~B1~~ | 拿掉（修訂 1：併入 C1） | — | — | — |
| B2 | 上段：`ui` 與 `world_ui` 的公開介面、ui 頁的條文 | Opus／high | Opus／high | 3～4 h |
| B3 | 上段：`gyo.ui` 資料契約（Editor↔Runtime）的接受範圍 | Opus／high | Opus／high | 2 h |
| B4 | 上段：Design Invariant BL-5 | Opus／high | Opus／high | 1.5 h |
| B5 | 上段：`gyo.ui` 資料契約的接受範圍 | Opus／high | Opus／high | 2～3 h |
| C1 | 上段：Kernel 公開介面、推翻 D-E4、DI-KS 15、25 | Opus／high | Opus／high | 8～12 h |
| C2 | 上段：Kernel 登記選項、DI-KS 25、27、摘要格式 | Opus／high | Opus／high | 4～6 h |

- 實作者：照 navigator「ultracode 與純粹 Code Review 以外的實作是 Opus」；檔位照 gearbox「既存設計を理解してからの実装は high」。C1 改的是名字怎麼寫與找不到時怎麼辦，不碰排序演算法、平手鍵與決定性的推導，不升 xhigh。
- 審查：每個 PR 做完各一次**純粹 Code Review**（`pure-code-reviewer`，Fable／high；prompt 只寫 git 範圍）。檢證者不用小模型（navigator：緩的性質由別的判定守時）。
- 每批：相關突變（新加的、find 在改動範圍的、殺它的測試被改的）、dev_log 與該批同一個 commit；每個 PR 的 L1 三平台。PR 線合併前背景跑一次完整突變。
- 順序：A1 → A2 → A3、B2 → B3 → B4 → B5、C1 → C2，三條線互不依賴。B3 在 B2 之後（`ComposePreview` 沒有 preview 時靠 M1 的略過）；B5 在 B3 之後（同改 `UiDocumentCodec.cpp`）。C1、C2 同在 Kernel 的登記介面，依序做。
- 合計：原本約 14～16 h，拿掉 B1（1.5 h），加 B5、C1、C2（14～21 h），約 27～35 h（不含等 CI）。超過 1.5 倍或單一問題超過 2 小時就停下回報。

## 6. 改判定（逐條；動工時對照實際的測試列補行號）

| 批 | 判定 | 守的性質 | 放寬的面 | 收緊的面 | 證據 |
|---|---|---|---|---|---|
| A1 | `HitFeedbackTests.cpp:213`「reject a missing number」 | 寫了的段落要寫對 | 不改：只改「缺整段」，這一列缺的是段內的數字，照舊拒絕 | — | 跑過的測試輸出 |
| A1 | 新增：缺 `hit_feedback.json`／缺 `flash` 段 → 載入成功、那個效果不出、遺棄清單有一筆 | Client 不因呈現缺件而起不來 | 缺檔、缺段不再是錯誤 | 遺棄必須出現在清單（不靜默） | 新案例＋突變「遺棄清單不記」 |
| A1 | 新增：grip socket 不在 → World 不中斷、那把武器 `heldSockets` 為空、記一次 | 第三人稱武器只影響畫面 | 不再 `SystemFailed` | 記一次 | 新案例 |
| A2 | [tp-table-refused] 的 "no shoot clip"×2、"no reload clip"（`HoldingTests.cpp:245-247`） | 姿勢由資料決定、兩端相同 | 載入時不再拒絕 | 改成：接受，且 `Shoot`／`Reload` 時的姿勢＝idle 的動作（同 [tp-compose-no-shot]） | 改後的案例；[tp-compose-no-shot] 照留；突變「回退不播 idle」 |
| A3 | 新增：缺一張游標圖／一張貼圖 → 遊戲照常、記一次、系統游標顯示 | 遊戲不因圖缺件而起不來 | 圖的失敗不再是 `Failed` | 地圖 CSV 與表缺了照舊 `Failed`（新案例鎖住） | 新案例 |
| ~~B1~~ | （拿掉，判定移到 C1） | | | | |
| B2 | [ui-world-failure-not-drawn]（`WorldUiTests.cpp:403-418`） | 失敗留在狀態、World 照跑 | 缺 binding 時其他元素照畫 | `skipped` 必須列出那個元素與 `MissingBinding`；整份失敗（文件未到）照舊不畫（新案例） | 改後的案例 |
| B2 | [ui-no-preview-fallback]（`RuntimeTests.cpp:409-411`） | 執行期不拿 preview 頂替 | `Compose` 不再回 `Err` | 改成：成功、用到該 binding 的元素都在 `skipped`、繪製清單裡沒有它們 | 改後的案例 |
| B3 | `UiValidationRuleTests.cpp:149-150`（「misses an interactive element」；`:145-148` 的重複、非互動兩列照留）、`UiContractTests.cpp:119`、`:523-524`、`TextFieldTests.cpp:217-218`（focus_order 少列） | 焦點只在可互動元素之間移動 | 少列不再拒絕 | 列了不可互動或不存在的 id 照舊拒絕（保留或新增列）；重複照舊拒絕 | 改後的列 |
| B3 | 新增：binding 沒有 `preview` → 讀得進；`ComposePreview` 略過用到它的元素 | preview 只給預覽 | 缺 preview 不再拒絕 | 有寫的 preview 型別不符照舊拒絕（`:113-125` 照過） | 新案例；三個 golden 照過 |
| C1 | `StartupCode::DE4` 的 5 處（`tests/common/kernel/` Coverage、RegistrationRound、Registry、Scheduler；`SchedulerTests.cpp:553`、`CoverageTests.cpp:92,103` 等，動工時補行號） | 排序只在兩端都在時成立 | 目標不在不再是啟動錯誤 | 改成：啟動成功、那條排序不在 Plan 裡、`FrozenRegistry` 的「未解析的排序」正好列出它（誰、before／after、目標名）；拼錯變成編譯錯誤（不寫執行期案例，編譯期的拒絕由「型別才能當目標」保證） | 改後的案例；突變「未解析的不列入清單」「找不到的目標當成已解析」 |
| C1 | camera、transform 的守衛（`CameraTests.cpp`、`TransformTests.cpp` 各 1 處 D-E4）與突變 `tf-set-membership-missing`、`cm-update-set-missing`、`tf-default-stage-last` 的殺法 | TF-1、CM-1：set 之後的 System 讀到這一幀的值 | 不再靠啟動錯誤殺 | 由行為案例殺（讀 set 之後的 System 讀到舊值）；存活就補行為案例，不改回啟動錯誤 | 突變重跑結果 |
| C1 | 新增：排序指向宣告過的空 set（E1） | 宣告過的名字是名字 | 不加邊、不報錯 | 不進「未解析的排序」清單（同一案例鎖住） | 新案例 |
| C2 | 新增：宣告「不進摘要」的型別有值 → `Summary` 成功、不含它；沒宣告也沒函式的照舊 `HashMissing` | 比摘要的測試對模擬狀態不盲 | 宣告了的不再要空函式 | 沒宣告的照舊報（同一案例鎖住）；J-32 golden 照過 | 新案例＋突變「宣告了仍雜湊」「沒宣告也略過」 |
| B5 | 新增：`rect`／填色類／`text_color`／`placeholder_color` 不寫 → 讀得進；`rect`、文字類用預設值，填色類不畫那一層（修訂 2：`placeholder_color` 改成預設＝文字顏色 alpha × 0.6）。`UiValidationRuleTests.cpp:364` 的「placeholder colour missing」：空字串不再拒絕，改成用預設 | 寫了的要寫對 | 缺這些欄位不再拒絕 | 寫了但型別錯照舊拒絕（保留或新增列）；根層級 `fonts`、`default_font`、`colors` 與 `backdrop_color` 缺了照舊拒絕；三個 golden 逐 byte 照過 | 新案例；golden 測試輸出 |
| B4 | [bl-e1-path]、[bl-e1-root]、[bl-e2]、[bl-e3]（`tests/common/boot_logo/`） | 作者的圖讀不到要讓作者知道、不換成 Engine 的圖 | Product 不再起不來 | 改成：Product 起得來、`Failure()` 帶對的碼、畫面只有背景（沒有 Engine 的圖）、時間與閘門照常 | 改後的案例＋突變「讀不到時換成 Engine 的圖」 |

## 7. 驗證

- 每批：`ctest` 相關標籤本機跑過、相關突變（只算預期的失敗為 killed）、L1 三平台（linux-x64／windows-x64／macos-arm64）。
- A1、A3 另外在本機實際開一次 Client／object_connect，拿掉一個檔確認起得來、log 有一行（本機能開窗才做；做不到就寫「沒跑」）。
- dev_log 每批一份或併入當天，與該批同一個 commit。

## 8. 對齊

- **#397 空手揮拳**（`local_b96a35f4`，同檔 `CharacterRig.cpp`、`ClientWorld.cpp`、`HoldingTests.cpp`、`ClientTests.cpp`）：2026-12-04 已傳訊問它會不會改 `WeaponSet` 的兩個 throw 與 [tp-table-refused]（它目前的 diff 只改 `CharacterRig.cpp:287`、`:296`）。重疊時以 #397 為準。**#397 回覆（2026-12-04）**：不改 `WeaponSet` 的兩個 throw，也不改 [tp-table-refused]；它在 `CharacterRig.cpp` 只改 character.json 版本與 `default_weapon`，在 `HoldingTests.cpp` 只改「the shipped character reads its own set and one per weapon…」那個案例（拳頭的組只給 shoot、[tp-fists-set]、[tp-shot-seconds]），沒碰 [tp-table-refused]（它的分支上在 `:249-251`）；之後要動這一段會先通知本卡。拳頭的第三人稱表只有 shoot、沒有彈匣，放寬 throw 不影響它。A2 照本宣告做。`ClientWorld.cpp` 裡 #397 改的是 `LoadViewmodel` 與姿勢，本卡改 `LoadPresentation` 前半與 `RequestAssets` 的 socket，不同段。
- **#427 音效**（同檔 `ClientWorld.cpp` 的 `LoadPresentation:3380`、`SoundCues.cpp`）：本卡只改 `sfx.json` 不在時的處理；檔內的 cue 與 `groups`、`spatial`、`footsteps` 三段歸音效卡的下一批（G4、E4）。2026-12-04 對齊：`sfx.json` 不在＝預設建構的 `SoundSettings`（0 個 cue）＋遺棄清單一筆；`ParseSoundSettings` 回 settings＋它自己的遺棄清單（每 cue／段一筆），`LoadPresentation` 把它併進同一份清單回傳，由呼叫的一方逐筆 `Base::Log`（`LoadPresentation` 自己不記）。兩邊誰後合併，誰在合併 gyo2 時接上。2026-12-05 #435 審查後改形：parser 只回 settings，沒寫的東西由純函式 `present::LeftOut(const XSettings&)` 推出，欄位叫 `leftOut`；本卡的三個 parser 同一天跟進（dev_log `2026_12_05_gyo2_required_assets_fix_review`），檔不在時只寫檔那一筆。
- **#431 安全屋 T**（同檔 `ClientWorld.cpp`，改的是規則層與 BuildGame）：不同段。
- **#428 tools-port**：B3 之後通知它 `preview` 可能沒有。
- 跟上 gyo2 一律 fetch＋merge，不 rebase、不強推。

## 9. 交使用者的三題（推翻既有決定）

三題互不依賴，也不擋第 5 節的批次。決定要改的，本卡加一批（上段，Opus／high）並寫修訂。

### 9.1 E3：`World::Summary` 遇到沒有雜湊函式的型別就整個回 `HashMissing`

**例子**：Client 的 World 裡有 `ClientAssets`（素材的 handle）這種不是模擬狀態的 Resource。測試一比 `World::Summary`，就因為它沒有雜湊函式而失敗。現在的做法是替它寫一個空函式 `void HashValue(K::Hasher&, const ClientAssets&) {}`（`ClientWorld.cpp:182`）。

**原決定**：authority-rollback 宣告 3.3 與第 12 節第 1 件，使用者 2026-11-20 選 (d)：「選d就好，執行到報錯，這個問題需用作者自己用測試來守」。當時已知 lightyear 是「略過」（(b)）。DI-KS 27 照此寫。

**之後的新事實**：repo 裡已有 **218 個空的 `HashValue(...) {}`**（`git grep -nE 'HashValue\(' -- ':!docs' | grep -E '\{ *\}'`；engine 110、games 80、tests 24、plugins 2、examples 2；跨行的不算）。例：`plugins/sdl_gpu/src/SDLGPUPlugin.cpp:120`、`engine/modules/input/Input.hpp` 17 個、`render/Drawables.hpp` 17 個。
- 空函式讀起來和「漏寫」分不出來。
- 同一個函式也給權威 digest 用（DI-A 12），權威在 `authority.Component<T>` 登記時是**編譯期**檢查「有沒有函式」——空函式會讓這個檢查通過，那個元件的差異 digest 永遠看不到。

**別家**（同一種技術＝執行期 state checksum，本機只有 lightyear 有）：

| 實作 | 範圍 | 怎麼加入 | 沒有雜湊／序列化器的型別 | 出處 |
|---|---|---|---|---|
| GYO | 整個 World | 預設全部 | 有值就整個回 `HashMissing` | `World.cpp:1606-1628` |
| lightyear checksum | 有 marker 的 entity × 登記了 hash fn 的元件 | 逐型別 opt-in | 略過 | `deterministic_replication/src/archetypes.rs:51-54,66-73`；`registry/deterministic.rs:50-52,75-91` |
| bevy_replicon（複製） | `Replicated` × 登記的元件 | opt-in | 不複製；登記時型別不符編譯失敗 | `src/shared/replication/rules.rs:17-27` |
| Bevy world 序列化 | 登記了 reflect 的型別 | 登記即入，可 allow／deny | 靜默略過 | `bevy_world_serialization/src/dynamic_world_builder.rs:22-34,324-328` |
| flecs JSON | 整個 world | 預設全部 | 值寫 `null` | `serialize_iter_result_table.c:255-271` |
| Unity `SerializeWorld` | 整個 world | 預設全部 | 含指標的丟例外；`[ChunkSerializable]` 是作者宣告的出口 | `Serialization/SerializeUtility.cs:2183-2188,2213-2229` |
| Unity Netcode ghost | 有 `[GhostField]`／`[GhostComponent]` 的 | opt-in | 不處理 | `ComponentFactory.cs:36-41` |

多數是「opt-in 或沒有就略過」；「全部、缺了就失敗」只有 Unity `SerializeWorld`，而且附「作者宣告排除」的出口。

**選項**：
- **A 維持 (d)**。代價：空函式繼續長；空函式讓權威的編譯期檢查失效。
- **B 改 lightyear 型**：沒有雜湊函式的型別不進摘要，`FrozenRegistry` 列出「不在摘要裡的型別」。代價：比摘要的測試對沒寫函式的模擬狀態是盲的（除非去看清單）——這正是 11-20 不選 (b) 的理由。
- **C (d)＋明示排除**（建議）：登記元件／Resource／訊息時可以宣告「不進摘要」（暫名 `summary = false`，照命名規範定名）。宣告了的不進摘要、也不能寫雜湊函式給權威用；沒宣告也沒函式的，照 (d) 在 `Summary` 回 `HashMissing`。218 個空函式改成宣告。系譜：Unity 的 `[ChunkSerializable]`（作者宣告的出口）。

**決定（修訂 1）**：C。使用者 2026-12-05 side chat：「C，下一個」（主會話轉述，HANDOFF `v8-arch-gyo2-required-fix-e3-summary-exclude`）→ C2（4.4 節）。

**推薦 C**。理由：保留使用者 (d) 的「執行到報錯、作者用測試守」；把「有意不比」從假的雜湊函式變成看得見的宣告；排除的型別沒有函式，權威的編譯期檢查重新有效。代價：Kernel 的登記選項多一欄（DI-KS 25、27 改寫），218 處機械式替換（一批，約 4～6 h）。

### 9.2 E2：before／after 指向不存在的名字就報 D-E4

**例子**：音效 Module 的某個 System 寫了 `after("UpdateCameras")`。產品拿掉 camera Module（不需要相機的伺服器）之後，音效 Module 也起不來——即使它跟相機沒有資料上的依賴，只是想排在它後面。

**原決定**：kernel spec 決定表第 4 列「D-E4。不靜默忽略：被引用的 System 所屬 plugin 被刪時，引用者必須顯式改」（`docs/architecture/plans/kernel/spec.zh-Hant.md:484`、`:552` 採提案 2）；`RemoveSystem` 也照這條（`kernel-subtract-structure-declaration.zh-Hant.md:122`，DI-KS 26 那一批）。審查報告把它記成「DI-KS 26」；DI-KS 26 的條文本身沒寫 D-E4，來源是上面兩處。

**別家**：

| 引擎 | 目標怎麼寫 | 目標不存在時 | 嚴格度設定 | 出處 |
|---|---|---|---|---|
| GYO | 字串 | 啟動錯誤 D-E4 | 無 | `Scheduler.cpp:261-268,284-291` |
| Bevy | 型別（`SystemSet`、system fn） | 自動建一個空 set，順序靜默消失（保留遞移） | 無（`LogLevel` 只管 ambiguity／hierarchy） | `schedule.rs:1198-1219`；`node.rs:769-775`；`graph/dag.rs:585-591` |
| flecs | entity（phase） | 靜默：system 不進 pipeline | 未見 | `pipeline/pipeline.c:1016-1022` |
| Unity Entities | 型別（attribute 的 `Type`） | `LogWarning` 後忽略那個 attribute | 未見 | `ComponentSystemSorter.cs:553-562,469-476` |
| Unreal Mass | 名字（FName） | 未確認（本機沒有 solver 的原始碼） | 未確認 | — |

讀到的三家都不讓啟動失敗；三家讓啟動失敗的都是結構矛盾（環、衝突），不是「目標不在」。但 Bevy 與 Unity 用型別寫目標，拼錯在編譯期就抓到；GYO 用字串，拼錯只能在執行期抓——這是 spec 選 D-E4 的另一半理由，別家沒有這個問題。

**選項**：
- **A 維持 D-E4**。代價：拿掉一個 Module，排在它前後的 Module 跟著起不來。
- **B Bevy 型**：目標不存在＝那條排序不存在，不告知。代價：字串拼錯完全靜默。
- **C 啟動照常、排序略過、告知**（建議）：未解析的目標列在 `FrozenRegistry`（暫名「未解析的排序」，名字照規範），作者的測試可以斷言它是空的。系譜：Unity 的「警告後忽略」，改成 GYO 的「Kernel 不寫 log、交出清單」（同 E3 (d) 的「作者用測試守」）。

**決定（修訂 1）**：D（本節原本沒有列的選項）——目標改成型別標籤、拼錯在編譯期擋；目標所屬 Module 沒載入時排序不存在、啟動照常；沒對到的排序留清單。使用者 2026-12-05 side chat：「D，留清單，下一個」，過程中說「這個問題我認為是機制問題……不應該帶到執行期來處理的」（主會話轉述，HANDOFF `v8-arch-gyo2-required-fix-e2-typed-targets`）→ C1（4.4 節），取代 B1。

**推薦 C**（原推薦，未採）。理由：錯誤只告知、不替作者決定「整個不起來」；拿掉一個 Module 不連帶別人；GYO 用字串，所以不能像 Bevy 那樣靜默——清單讓拼錯查得到。代價：拼錯不再擋啟動，要作者的測試看清單；DI-KS 15（啟動錯誤表）與 25（登記表內容）改寫；E1 併進 C 的同一條規則。

### 9.3 M4：`gyo.ui` 的純呈現欄位必填

**例子**：手寫一個只有一行字的 HUD 文件，也得寫滿 `rect` 的五個欄位（`anchor_min`、`anchor_max`、`pivot`、`position`、`size_delta`）、`text_color`、panel 的 `color`，少一個整份讀不進。

**原決定**：格式照 master 移植（ui 頁第 85、99 行、UI-2「master 的 golden 文件照讀」），三個 golden 逐 byte 鎖住。審查報告寫「改了等於出 v3」。

**更正審查報告的前提**（M4 子 agent 讀碼，未跑測試）：三個 golden 的 canonical 檔已經是 writer 的完整輸出。**只放寬 reader、writer 照舊全寫**時，golden 一個 byte 都不用動、今天的 v1／v2 文件結果相同，**不必出 v3**。v3 只在「writer 開始省略預設值」時才需要。還有一件事要先定：元素上的顏色是指向文件自己 `colors` 表的名字，沒有內建調色盤，「預設顏色」要先定指向什麼。

現在必填的呈現欄位（`UiDocumentCodec.cpp`）：`rect` 與它的五個欄位（`:474`、`:210-214`）、panel `color`（`:484`）、image `tint`（`:491`）、`text_color`（`:383-384`）、`background.normal`（`:366`）、slider 三色（`:511-513`）、`placeholder_color`（`:540-541`）、canvas `backdrop_color`（`:686`）、根層級 `fonts`／`default_font`／`colors`（`:738-747`）。已經選用的：`font`、`point_size`、兩個 align、`background.focused`／`pressed`、`source_uv`、`format`。

**別家**：

| 引擎 | 缺少呈現欄位時 | 存檔時 | 字型與顏色的退路 | 出處 |
|---|---|---|---|---|
| GYO | 多數必填，缺一個整份失敗 | 幾乎全寫 | 只有元素 `font` 退回 `default_font` | 上列 |
| Bevy | 用型別的 `Default` 補 | reflect 全寫；scene patch 只寫有設的 | `BackgroundColor` 預設 `NONE`、`TextColor` 預設白、內建字型 | `bevy_ui/src/ui_node.rs:479-485,816-860,2563-2572`；`bevy_text/src/text.rs:845-857,1494-1497` |
| Godot | 用類別預設補 | 等於預設值的不存 | theme 鏈＋fallback theme、fallback font、字級 16 | `scene/resources/packed_scene.cpp:1064-1078`；`scene/theme/theme_owner.cpp:228-261`；`theme_db.h:86` |
| Unity UI Toolkit | 使用端的 UXML 不寫 rect 與顏色，交給 USS | 只寫有設的 | 本體原始碼不在本機，未確認 | `com.unity.netcode/Editor/Tracing/UI/Templates/playback-controls.uxml:7-18` |

**選項**：
- **A 維持必填**（照 master）。代價：手寫文件與測試文件冗長；缺一欄整份失敗。實際上 `gyo.ui` 主要由 ui_editor 寫（tools-port T4），它會寫滿，所以痛點主要在手寫。
- **B 只放寬 reader**（建議）：`rect` 的五個欄位與元素上的顏色可以不寫，用預設（填色類——panel `color`、`background.normal`、slider 三色、`tint`——不寫＝不畫那一層，照 Bevy `BackgroundColor::NONE`；`text_color` 不寫＝白，照 Bevy `TextColor`；`rect` 的預設照 uGUI／Godot 那一型，實作時寫成表給使用者看）。writer 照舊全寫，golden 不動，不出 v3。根層級的 `fonts`、`default_font`、`colors` 與 canvas 的 `backdrop_color` 照舊必填（字型的退路是 C3，等資訊）。
- **C B＋writer 省略預設值**（Godot 型）：出 v3、三個 golden 重產。代價：版本與 golden 都動；向前相容（舊 reader 讀新文件）本來就不是 gyo2 的需求，換到的只是檔案變短。

**決定（修訂 1）**：B。使用者 2026-12-05 side chat 先要求「核對一下」，核對完說「B，下一個」（主會話轉述，HANDOFF `v8-arch-gyo2-required-fix-m4-reader-defaults`）→ B5（4.4 節）。

**推薦 B**。理由：去掉「缺一欄整份失敗」，又不動 master 的 golden（UI-2 照守）、不出新版本；Bevy、Godot 都是「缺了用預設」。代價：Engine 要定幾個預設值（`rect` 與兩種顏色），寫進 ui 頁；優先度低（ui_editor 寫的文件本來就是滿的）。

## 10. 本卡自己判的、可以推翻的

- E1：空 set 的遞移不保留（和 Bevy 不同），理由見 4.3。〔修訂 1：E1 併進 C1，這一條照舊適用於 C1 的空 set〕
- B5：`rect` 預設「填滿父元素」（4.4 節表）。〔修訂 2：使用者同意；`placeholder_color` 改由使用者定為預設顏色，不再是本卡自判〕
- C1：模板標籤的名字常數由元件型別自己的顯式名字組成（4.4 節）；要動元件登記的形狀時先問。
- M1：`Update` 簽名不變，回報只放在 `Compose` 的 `skipped`。
- M2：沒列進 `focus_order` 的元素不進鍵盤導覽（Bevy 型），不自動補順序（Godot 型）。
- G5、G6：檔或段落「在但不合法」照舊是錯誤，只放寬「缺」。
- **preview 搬到工具：已轉工具移植卡（`local_b805c545`），在 T4 子批宣告時判斷**（使用者 2026-12-04 side chat，主會話轉述，HANDOFF `v8-arch-gyo2-required-fix-bl5-preview`）。原觀點：`preview` 與 `ComposePreview`／`EvaluatePreviewLayout` 是編輯器的功能，卻在 Engine 的 `ui` 裡（「Engine 不承擔工具職能」）。本卡的 B3 照做（preview 改成選用），不搬。

## 11. 未確認

- M4「golden 不動」是讀碼推論，沒跑測試；B3 會以實際測試確認 M2、M3 不動 golden，B5 確認 M4 不動 golden。
- C1 的呼叫點數是 `git grep` 的粗數（含雜訊）；實際清單在 C1 動工時列。
- C2 摘要格式要不要升版：讀碼推論「結果相同、不升」，以 J-32 golden 實測為準。
- 跨行寫的空 `HashValue` 沒算進 218。
- Unreal Mass 目標不存在時的行為：本機沒有原始碼。
