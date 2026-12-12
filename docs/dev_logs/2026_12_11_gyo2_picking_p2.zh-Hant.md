# 2026-12-11 picking P2：World 端 `world_picking`（`v8-arch-gyo2-picking-p2`）

Owner：「任務卡」GYO2 主會話開的卡（HANDOFF `v8-arch-gyo2-1211-merge-476-495-491` 一列裡的開卡）。分支 `claude/gyo2-picking-p2-12da5b`（開向 `gyo2`，draft PR #496）。作者 Opus 5.5／high。宣告：[picking-p2-declaration](../architecture/target/v2/picking-p2-declaration.zh-Hant.md)（修訂 1）。

## 前提

- 上層：picking 研究 #479 修訂 9 的 P2 列；P1 宣告（#485）寫給 P2 的部分；Kernel 傳播 #481。
- 上段（新 Module 的公開介面、Message／Trigger 的登記、新的資料契約），所以先寫宣告、核准前不寫程式。

## 宣告那一步

- 讀研究頁、P1 宣告、Kernel 的登記與 Trigger、`world_asset`、`world_ui` 的外觀檔（UI-11）、`input`，以及 Bevy `6a911653f` 的 `bevy_picking`（`events.rs`、`lib.rs`、`input.rs`、`hover.rs`）。
- 讀碼時發現：Kernel 一個型別只能登記一種角色（`Registrar::Message<E>` 與 `Registrar::Event<E>` 都經 `ClaimType`，第二次是 R-6），PK-4「同一個型別兩路共用」做不到；#479、P1、#481 的宣告都沒查到。交使用者定（Q1）。
- `world_asset` 是非同步讀的，作者的設定檔不保證第一幀前讀完：卡片判照 `world_ui` 的 UI-11（讀完才跑、不退回 Engine 的值）。
- 修訂 0：draft PR #496（`26d506dcb`）。

## 使用者的決定

- **Q1＝B＋繼承**（HANDOFF `v8-arch-gyo2-1211-picking-p2-q1-inherit`）：Message 路用一個 `PickingMessage{PickingEvent}`，Trigger 路用 16 個 struct 本身；事件的共用欄位改繼承 `PointerEventHead`。修訂 1（`d23d25be3`）補上 C++20 designated initializer 不能指名 base 的代價與 helper（卡片判）、估時 16.5 h。
- **動工前核准**（HANDOFF `v8-arch-gyo2-1211-picking-p2-start`）：原話「核准動工，轉給主會話，下一件」。範圍＝修訂 1、Q1、估時、16 條卡片判、不做的兩件。

## 實作

### 第 0 步：事件改繼承（`36314257b`）

- `Events.hpp`：`PointerEventHead` 拿掉 `final`；16 個事件寫成 `struct X final : PointerEventHead {…}`；加 `PickingMessage{PickingEvent event}`（`kInSummary = false`）。
- `StepPicking.cpp`：18 處建事件改用私有的 `With(head, Type{.欄位 = …})`（designated initializer 不能指名 base，宣告第 4.5 節）。Apple clang 21 `-Wall -Wextra -Wpedantic` 沒有警告；GCC 14、MSVC 由 L1 確認。
- P1 測試 `.head.target` → `.target`；P1 突變 4 條的 find 改寫成新程式（宣告寫的是 1 條，實際 4 條：`pk-dropped-on-itself`、`pk-cancel-to-current`、`pk-modifiers-dropped`、`pk-click-count-release`）。

### 第 1～4 步：`world_picking`

- **新 Module `world_picking`**（`config/modules.csv` 一列，`default=no`，依賴 `picking;input;asset;world_asset`，私有 `json`）：
  - `PickingSettings.hpp`／`.cpp`：`gyo.picking_settings` v1 的解析、逐欄覆蓋、補齊檢查、`PickingSettingsLoader`。Engine 那份 `data/picking_settings.defaults.json` 用 `.cpp.in` 嵌進程式（照 `world_ui` 的外觀檔）。
  - `WorldPickingModule.hpp`／`.cpp`：`PickingOptions`、`PickingSettingsState`、`PointerLocations`、`PickingInteraction`、三個公開 Set；System `LoadPickingSettings`、`MapPointerInput`、`UpdatePointerLocations`、`StepPicking`、`UpdatePickingInteraction`。
- **`picking` 加的**：`PointerInput`、`Pickable`、`PickingState` 加 `kInSummary = false`（Resource／Message／Component 要登記）；`PickingState::IsDragging(pointer)`（取消鍵只在拖時取消）。
- **`input` 加的**：`KeyCodeName.hpp`（`KeyCodeFromName`、`KeyCodeName`；119 個鍵，名字＝列舉的識別字）。設定檔的鍵名由 `input` 定，`world_picking` 不自己列鍵。
- **測試** `tests/common/world_picking/WorldPickingTests.cpp`（ctest `world_picking.module`，標籤 `cpu`）：19 個案例，一個 Game World 帶 `world_asset`、`input`、`world_picking` 與測試的 backend、observer。連結檢查 `gyo_expect_links`（PK-10）。

### 和宣告不同的地方（卡片判，合併前核准頁列出）

1. **`PickingInteraction` 是包著列舉的 struct**（宣告草稿是 `enum class`）：Kernel 的元件要宣告 `kInSummary`，列舉不能有成員。Bevy 是 enum。
2. **停用與等待在 System 裡判斷，不用 run condition**（宣告寫 run condition）：被跳過的 System 不讀 Message，重新開啟時會讀到關掉期間留下的輸入；在 System 裡讀掉再返回才符合「重新開啟後不補送」。
3. **滑鼠的位置記在私有 Resource `MouseState`**（宣告沒寫存在哪）：`MapPointerInput` 寫、`UpdatePointerLocations` 讀；同一幀「移動後離開」與「離開後移動」都照最後一則。
4. **P1 突變改 4 條 find，不是 1 條**（見第 0 步）。

### 寫測試時踩到的（測試的錯，不是實作的錯）

- Kernel 的 host `Insert(id, ChildOf{parent})` 在 `parent` 還沒活著時不成立（DI-KS 31，記一筆 `RejectedRelationship`）：測試要先讓父活著再插 `ChildOf`。
- 同一幀先 `Press` 再 `Move`：`StepPicking` 用這一幀最後的位置建 hover，所以按到的是移動後的實體（P1 第 4.3 節第 1 步）。「在別處按、移過來」要分兩幀。
- `Dropped` 要「拖過」先建立（下一幀的 Over 段），按、拖、放擠在一幀裡不會有 `Dropped`：兩路同序的測試改成跨幀累積。

### 突變（D184）

- **P1 的 `pk-` 33 條全跑**（第 0 步改了 `StepPicking.cpp` 的 18 處、4 條 find）：本機 `core` preset **33/33 killed**（`build/evidence/v8-arch-gyo2-picking-p2/mutations-pk-1.txt`）。
- **新的 `wpk-` 23 條**（`tests/common/world_picking/mutations.json`）：第一次 19/23，4 條沒殺到，都是測試的問題：
  - `wpk-left-no-cancel`、`wpk-focus-no-cancel`、`wpk-complete-missing` 是 `wrong_failure`：先失敗的是沒有標籤的 `REQUIRE`，改成帶標籤的 `REQUIRE_MESSAGE`。
  - `wpk-off-not-drained` 存活：停用時 `MapPointerInput` 本來就不寫，測試送的滑鼠輸入根本沒有進 `PointerInput`；改成停用期間由作者寫一則 `Custom` 指標的 `Press`（Kernel 的 Message 照 cursor 保留到被讀為止，所以不讀掉就會在重新開啟時被讀到）。
  - 改完單獨重跑 **23/23 killed**（`mutations-wpk-2.txt`；第一次那份和 P1 突變同時跑過，所以整份重跑）。
- 數量對照（README 第 8 項）：本批改的 DI 是 PK-4 與新的 PK-7～PK-10，共 5 條，上限 25；加 23 條。每條寫了 `guards`。宣告第 8 節的「不加」兩項寫在 catalog 的 `description`。

### Linux 主機的突變重跑（`docker --context gyo-linux`）

- head `8db7afd73`（merge gyo2 後、審查修正前），base `b2bb05446`，範圍 changed-files：62 條（`pk-` 33、`wpk-` 23，加上 find 落在 `config/modules.csv` 等改到的檔的 6 條）。**VALID，61 killed、1 build_failed**（`build/evidence/v8-arch-gyo2-picking-p2/p2-full/summary.txt`）。
- build_failed 的是 `ei-not-default`（`entity_ids_mutations.json`，find 在 `config/modules.csv`）。`classify` 在 head 單獨、在 base 單獨都 build_failed：**base 就已如此，不是本 PR 造成**（`p2-full-alone`、`p2-full-base`）。已記在批次表 `rebuild-batch-plan.zh-Hant.md`〈後續小事〉第 216 列（#462 的後續那一列，「剩 `ei-not-default`」），不在本卡處理。
- 容器與 volume 已清。
- 審查修正（`86cf6e6fe`）之後的 `wpk-`、`in-key-name-*` 在本機重跑（見「修正後的突變」）；Q2～Q5 決定後再跑一次完整重跑。

### 本機驗證

- macOS x86_64，`core` preset，全部建置（沒有新警告）後 `ctest -L cpu`：**293/293 通過**（`build/evidence/v8-arch-gyo2-picking-p2/ctest-cpu-1.txt`）。

## 審查與修正

兩份審查都只讀碼，沒有建置或跑測試（範圍 `b2bb05446..8db7afd73`）：

- 設計審查：Opus／high；blocker 0、should 4、nit 7。報告 `build/evidence/v8-arch-gyo2-picking-p2/design-review.zh-Hant.md`。
- 純粹 Code Review：`pure-code-reviewer`，Fable／high（機制級別的新 Module）；高 2、中 9、低 3。報告 `pure-code-review.md`。
- 子 agent 不能寫檔，兩份都由卡片存入（結論照原文，全文在卡片會話）。

### 交使用者定的（Q2～Q5，2026-12-11 轉主會話，等使用者）

動到 P1 已定的語意或已核准的宣告，碰到宣告第 8 節的停止條件：

- **Q2 取消鍵**：現在借用 P1 的整個指標 `Cancel`。後果：hover 閃一幀、游標下的實體收到 `PointerCancelled`；「正在拖」讀的是上一幀，所以同幀開始的拖不會被取消，同幀已放開的仍送 Cancel。推薦 P1 加 `CancelDrag`。
- **Q3 指標離開**：只有滑鼠能離開（私有 `MouseState` 側通道、(0,0) 假位置）；作者的 Touch／Custom 指標無法表示不在了。推薦 P1 加 `Leave`、加公開的 PostInput set。
- **Q4 執行時開關**：`enabled`、`default_input_mapping` 寫在資料檔，重載時整份蓋掉執行中的修改；`world_ui` 的 `defaultInputMapping` 是掛載選項。推薦搬出資料檔。
- **Q5 停用的邊緣**：凍結時放開被丟，重新開啟後鍵卡在 pressed。推薦停用那幀取消、開啟那幀補位置。

### 卡片自己改的

- S2：依賴加 `camera`（`modules.csv`、PK-10、`gyo_expect_links`）。
- S3：`input` 的測試守鍵名表（每個有名字的值讀回自己、名字不重複、數量＝列舉數減 1、未知名字與大小寫）；`input` 頁加「資料裡的鍵名」。鍵名的突變移到 `input` 的 catalog（`in-key-name-*` 3 條）；world_picking 這邊改守自己的錯誤路徑（`wpk-unknown-key-null`）。
- N1：`drag_threshold` 超過 float 上限、`multi_click_interval` 超過 `Time::Duration` 上限，都回「is too large」。
- N2：`Unidentified` 從資料用的鍵名表拿掉。
- N3：補「同一幀離開後又移動」的測試。「同一幀才開始的拖」等 Q2。
- N4：補 `wpk-modifiers-not-cleared`。
- N5：資料檔改名 `picking_settings.defaults.json`，和同組的 `*.defaults.json` 一致（宣告寫的是 `picking.settings.json`）。
- N6／純粹 13：System 統一叫 `StepPickingEvents`（函式、標籤、kName），避開 `Picking::StepPicking`；拿掉沒人呼叫的 `PickingSettingsPatch::Source()`。
- 純粹 6：每個事件帶 `kName`，`world_picking` 與測試照 `PickingEvent` 的 variant 展開登記，不再手寫 16 行。
- 純粹 7（部分）：`kInSummary` 收到 base 寫一次。繼承本身是使用者 Q1 定的，不改（主會話 2026-12-11 同意）。
- 純粹 8：`MapPointerInput` 改 `std::visit`＋overloaded（窮舉）；同時間的先後＝variant 的順序，拿掉 `rank`。沒對應的鍵（Back／Forward）也更新滑鼠位置。
- 純粹 12：`At()` 改用 designated initializer 的 `Place`（不再三個同型別的位置參數）；測試的 `Mounted` 同。
- 純粹 14：每個 `PickWorld` 建立時清空全域的 `pending`（前一個案例停在 REQUIRE 時留下的輸入不會流到下一個）；Entered 的檢查先數到 3 則，不會空轉通過。
- 寫錯的說明：`KeyCodeName.hpp` 原寫「名字是 W3C `code` 名」，但字母是 `"A"`（W3C `"KeyA"`）、`"SuperLeft"`（W3C `"MetaLeft"`）；已改。宣告第 4.7 節那句同錯，記在合併前核准頁。

### 記為後續（不在本 PR）

- 純粹 1／設計 S4：讀設定檔整段照抄 world_ui（第三份 hex 嵌入）。抽 `gyo_embed_text` 與 world_asset 的「Engine 值＋作者檔＋重載」模板 System，排在 P4 前；`{ready, failure}` 改成明確的狀態列舉一起做。主會話已登記進〈後續小事〉（gyo2 那一列，觸發：P4 開卡之前）。
- 純粹 9：`PickingSettings.cpp` 兩個平行 variant；和上一條一起整理。
- 純粹 10：`KeyCode` 與鍵名表用同一份清單產生（X-macro），改 `input` 的公開標頭。
- 純粹 12 的效率項（每幀深拷貝、`UpdatePickingInteraction` 的 O(N×P)）：目前量級小，沒量過。

### 修正後的突變（D184）

- `wpk-` 全跑（find 大多跟著改寫）：**24/24 killed**（`mutations-wpk-3.txt`）。
- `input` 的新突變 `in-key-name-*`：**3/3 killed**（`mutations-in-1.txt`）。
- P1 的 `pk-` 沒有 find 在 `Events.hpp`（本輪只改了它），不重跑。

## L1 第一次（`8db7afd73`，run 48753501234）

macos-arm64 通過，linux-x64、windows-x64 失敗：

- **linux-x64（GCC 14）**：警告基線擋下 18 個新的 `-Wmissing-field-initializers`，全在 `StepPicking.cpp`。原因是 `With(head, Type{.欄位 = …})` 的 designated initializer 沒初始化 base，GCC 會對跳過的 base 發警告。這是宣告第 4.5 節標「待 L1 確認」的那一項，Apple clang 不警告。
  - 修法照專案的先例 `render/src/Material.cpp:61-63`：成員逐一設定，不用 pragma。`With` 改成 `Make<E>(head, [&](E& event) { event.欄位 = …; })`：先值初始化，再設 head，最後由 lambda 逐一設自己的欄位。
  - 順帶解決純粹審查 7 的一半：head 變成必填參數，不會「忘了包 `With`、帶著 `target = 0` 送出」。
  - P1 的 4 條突變（`pk-dropped-on-itself`、`pk-cancel-to-current`、`pk-modifiers-dropped`、`pk-click-count-release`）的 find 跟著改寫。宣告第 4.5 節寫的 `With` 形狀，記在合併前核准頁。
- **windows-x64**：`[wpk-reload]` 失敗，重載 8 幀內沒生效。原因是 world_asset 用「修改時間＋大小」判斷檔案有沒有變（`asset/src/AssetStore.cpp:160-172`、`:838-848`）；測試把 `6` 改成 `7`，大小不變，Windows 上兩次寫入又落在同一個時間刻度，就被當成沒變。
  - 這是測試的錯，不是實作的錯：改成每次重寫時大小也不同（`7.5`、`8`），並在測試裡寫明原因。world_asset 的這個判斷是既有的機制，不在本卡範圍。
- 修正後的突變：P1 `pk-` 33 條全跑 **33/33 killed**（`mutations-pk-2.txt`）；`wpk-reload-not-applied`、`wpk-author-not-applied` **2/2 killed**（`mutations-wpk-4.txt`）。

## L1 第二次（`412d7144e`，run 48763987412）

macos-arm64、windows-x64 通過（Windows 的重載測試修好了）；linux-x64 的警告基線又擋下 9 個 `-Wmissing-field-initializers`：`Place`（模組裡 5 處、測試裡 4 處）用 `{.before = …}` 這類 designated initializer，省略的成員沒有預設初值。第一次沒出現，是因為那次 `StepPicking.cpp` 的錯誤先讓 build 停下來。

- 修法照 Kernel 的 `ResourceOptions`（`kernel/Declarations.hpp:33-39`，`{.name = …}` 省略的 `threadBound` 有 `= false`）：`Place` 的三個成員加上 `= {}`。GCC 對有預設初值的成員不警告。
- 行為不變，突變的 find 都還在，不重跑突變。

## L1 第三次（`ebae3f63b`，run 48774760755）

linux-x64、macos-arm64、windows-x64 全部通過，CI gate success。Q2～Q5 決定後的修改會再跑一次。

## Q2～Q5 的實作（2026-12-12）

使用者定四件都選 B（side chat 原話「A，下一件」，A＝四件都選 B；HANDOFF `v8-arch-gyo2-1212-496-p2-q2-q5-b`，主會話轉來）。宣告修訂 2（第 12 節）、`picking.zh-Hant.md`、P1 宣告修訂 3 一起改。

- **Q2**：P1 `PointerInput::Action` 加 `CancelDrag`。`StepPicking` 照輸入順序處理：已在拖的鍵 `DragEnded{cancelled}`＋`DragLeft`，清掉那個鍵的按下；hover 不動、不送 `PointerCancelled`。`DragEnds` 也算它，所以同一幀 hover 變了，`DragLeft` 仍送給上一幀的目標、排在 `DragEnded` 之後，和 Release／Cancel 一致。拿掉 `IsDragging`（P2 自己加的，`f1e7d2a35`）。取消鍵改寫 `CancelDrag`，不再讀上一幀的狀態。
- **Q3**：P1 加 `Leave`。這一幀最後一則是 `Leave` 的指標：命中不算、抓住放掉、hover 離開（Out 段照送），幀末沒有位置；`Leave` 本身照 `Cancel` 收掉拖與按下，但不送 `PointerCancelled`。`Leave` 之後同一幀又有輸入，指標就回來了（照命中建 hover）。P1 加 `PickingState::Pointers()`。World 端：`CursorLeft` → `Leave`（離開的地方）；`UpdatePointerLocations` 遇 `Leave` 拿掉位置，放進新的公開 `PickingPostInputSet`；`MouseState` Resource 改成 `MapPointerInput` 的 `Local<MouseMemory>`；滑鼠不在視窗上時 `Cancel`／`CancelDrag` 不寫，(0,0) 的假位置沒了。
- **Q4**：資料檔拿掉 `enabled`、`default_input_mapping`（寫了是不認得的欄位）。`PickingSwitch{enabled = true}` 是新的執行時 Resource；`PickingOptions::defaultInputMapping`（預設 true）為 false 時不掛 `MapPointerInput`。`PickingSettings` 只剩 `gestures`、`cancelDragKey`；`PickingSettingsPatch::Value` 拿掉 bool。順帶把 `PickingSettings.hpp` 裡拿掉 `Source()` 時留下的孤立註解移到 `source_` 上。
- **Q5**：`StepPickingEvents` 用 `Local<StepMemory>` 記上一幀有沒有跑。停用的那一幀丟掉本來的輸入與命中，改為 `PickingState::Pointers()` 每個指標一則 `Cancel`（時間用讀過的最新輸入時間；`Cancel` 不讀時間）。`MapPointerInput` 用 `MouseMemory::ran` 記上一幀有沒有寫；重新開啟的那一幀先補 `Move`（現在位置、delta 0），游標已離開而 picking 還記著滑鼠位置時補 `Leave`（卡片補：不然 hover 照舊位置重建）。
- **名字（卡片判）**：`PickingSwitch`（Engine 沒有執行時開關 Resource 的先例；Bevy 是 `PickingSettings::is_enabled`）、`PickingPostInputSet`（Bevy `PickingSystems::PostInput`）、`CancelDrag`、`Leave`、`Pointers`。

測試：P1 加 `[pk-cancel-drag]`、`[pk-cancel-drag-targets]`、`[pk-cancel-drag-no-drag]`、`[pk-cancel-drag-in-order]`（N3「同一幀才開始的拖」在這裡）、`[pk-leave]`、`[pk-leave-then-back]`、`[pk-pointers]`（39 個 case）。World 端改寫離開、取消鍵、對應關閉、停用的測試，加 `[wpk-out-sends-nothing]`、`[wpk-cancel-same-frame]`、`[wpk-switch-kept]`、停用那一幀（`[wpk-off-cancels]`）、重新開啟那一幀（`[wpk-on-resync]`、`[wpk-on-left-meanwhile]`），檔的錯誤加 `enabled`／`default_input_mapping` 兩列（21 個 case）。

突變（本機，`mutations-pk-3.txt`、`mutations-wpk-5.txt`）：新加 P1 12 條（`pk-cancel-drag-*` 5、`pk-leave-*` 6、`pk-pointers-nowhere`）、World 端 7 條（離開、離開後不寫、取消鍵、開關、停用那幀、重新開啟兩種），拿掉不再成立的 `wpk-left-no-cancel`、`wpk-cancel-not-dragging`，改寫 `find` 7 條。第一次全跑 P1 44／45、World 端 27／29，三條沒殺都是目錄的錯，不是測試的洞：
- `pk-drag-end-prunes` survived：`DragEnds` 改寫後，舊的 `find` 剛好落在形狀相同的新函式 `Did()`，突變打錯了地方（「`find` 只出現一次」的檢查抓不到）。改釘回 `DragEnds`。之後用「`find` 所在的函式，HEAD 與現在是否相同」比對全部既有突變，只有 `pk-cancel-no-drag-end`（`Cancel` → `EndGestures`）與 `wpk-mapping-off-ignored`（改成掛載條件）換了函式，兩者都是有意的。
- `wpk-off-not-drained` build_failed：`replace` 還在呼叫舊的 `Runs(*settings, …)`。
- `wpk-cancel-on-repeat` no_case：測試改名，`cases` 沒跟上。
修好後這三條重跑 **3／3 killed**（`mutations-pk-4.txt`、`mutations-wpk-6.txt`）。目錄共 P1 45 條、World 端 29 條。`guards` 指向宣告第 12 節。

本機 `ctest -L cpu`：**293／293 通過**（`ctest-cpu-2.txt`）。
