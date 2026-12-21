<!-- batch: 2026_12_10_gyo2_picking_p1 -->
# 2026-12-10 picking P1：`picking` 函式庫（`v8-arch-gyo2-picking-p1`）

Owner：「任務卡」GYO2 主會話開的卡（HANDOFF `v8-arch-gyo2-1210-open-picking-p1`，使用者原話「開卡」）。分支 `claude/gyo2-picking-p1-112ac4`（開向 `gyo2`，draft PR）。作者 Opus 5.5／high。宣告：[picking-p1-declaration](../architecture/target/v2/picking-p1-declaration.zh-Hant.md)（修訂 1）。

## 前提

- 上層：picking 研究 #479 修訂 9（分支 `claude/angry-proskuriakova-41be18`，未合併）的收尾摘要與第 8 節 P1 列；Q1～Q7、Q4-補都已由使用者定。
- 上段（新 Module 的公開介面），所以先寫宣告、核准前不寫程式。
- 不開 World、不依賴 Kernel 傳播（#481）、不等 UI 節點 B（#482）。

## 這一步做了什麼

- 讀研究頁第 4.1～4.6、8、9 節與收尾摘要；讀 Bevy `6a911653f` 的 `bevy_picking`（`events.rs` 的 `pointer_events` 與 `enter_leave_events`、`hover.rs` 的合併排序、擋住、抓住與其測試、`lib.rs` 的 `Pickable`／`PickingSettings`）；讀 gyo2 `cb9023ae4` 的 Kernel（`EntityId`、`ChildOf`、`kInSummary`）、`input`、`camera`、`time`，以及 #481 宣告修訂 1 的 `PropagateAlong`／環的處理。
- 寫事前宣告：Module 位置與依賴、公開型別、`StepPicking` 的一幀步驟、查詢與抓住、`GestureSettings`（沒有預設值，資料由 P2 讀）與給 P2 的合併規則、兩路共用、和 Bevy 的偏離 D1～D8、DI 草稿 PK-1～PK-6、22 個測試（逐條對照 Bevy）、突變、分批與估時（實作 11 h，停在 16.5 h）、卡片判 12 項、要使用者定的 Q1。

## 讀碼時發現的

- **Bevy 的取消送不到**（〔讀碼推論，沒跑〕）：`generate_hovermap` 把這一幀有 `Cancel` 的指標的命中全部丟掉（`hover.rs:231-244`），`pointer_events` 的 `Cancel` 又只送給這一幀的 hover（`events.rs:1294-1311`），所以 `PointerCancel` 沒有對象；拖的狀態被 `clear` 掉，卻沒有 `PointerDragEnd`。本批改成送 `DragEnded{cancelled=true}`，最後送 `PointerCancelled` 給上一幀 hover（宣告 D5）。
- **Bevy 對「被拖的實體本身」前後不一**：拖開始時與 `DragOver` 排除本身（`events.rs:1197-1201`、`:1236-1240`），hover 迴圈沒有（`:955-972`），所以第一幀不收、之後收 `DragEnter`，放開時收 `DragDrop`。交使用者定（宣告 Q1，推薦照它明寫的排除）。
- Bevy 文件寫「`PointerCancel` 之後那個指標沒有別的事件」（`events.rs:786-787`）：本批取消時把 `PointerCancelled` 排在 `DragEnded` 之後。
- 研究頁引的 `events.rs:766-809`、`:1392-1521` 在 `6a911653f` 實際是 `:768-815`（順序說明）與 `:1384-1570`（`enter_leave_events`）；宣告用實際行號。

## 測試與突變（宣告那一步）

宣告那一步只有文件，沒有程式、沒有跑測試。

## 動工前核准

使用者 2026-12-10 原話「核准 #485，Q1 選 A；#482 選 B」（主會話轉交，HANDOFF `v8-arch-gyo2-1210-approve-485-start-q1-a`）：範圍＝宣告修訂 0 與核准頁全部；Q1＝A（被拖的實體本身不算拖過的目標）。主會話另請：D5 是讀碼推論，實作時能確認就順手確認並記下。宣告改為修訂 1（只記決定）；merge 最新 `gyo2`（`0f86bf595`）後實作。

## 實作（核准後）

- **新 Module `picking`**（`config/modules.csv` 一列，`library_only`，依賴 `input`、`camera`；`engine/modules/picking/`）：
  - `Pointer.hpp`（`PointerId`、`PointerButton`、`PointerLocation`、`PointerInput`）、`Hits.hpp`（`HitData`、`Pickable`、`PickOrder`、`PointerHits`、`Hover`）、`Events.hpp`（16 個事件型別＋`PickingEvent`；傳播的寫 `PropagateAlong = Kernel::ChildOf`，全部 `kInSummary = false`）、`PickingState.hpp`（狀態與查詢、抓住）、`StepPicking.hpp`（`GestureSettings`、`EntityLookup`、`StepInput`、`StepPicking`）。
  - `StepPicking.cpp`：照宣告第 4.3 節的四步（位置、hover、hover 事件、輸入事件）；狀態用照順序的 `vector`，不用雜湊（決定性）。
- **測試** `tests/common/picking/StepPickingTests.cpp`（ctest `gyo_picking_tests`，標籤 `cpu`）：宣告第 7 節 22 條，加 `[pk-leave-cached]`（被刪的實體離開時，祖先照上一幀記下的收到 Leave）、`[pk-capture-api]` 與 `[pk-capture-ends]` 分開寫，共 26 個案例。連結檢查 `gyo_expect_links`（PK-6）。
- **Module 頁** `picking.zh-Hant.md`（DI PK-1～6 草稿）、`README.md` 一列。

### 卡片判（實作時）

1. 宣告第 4.3 節第 1 步寫「從沒收過輸入的指標，它的命中不算」：起初只在 hover 事件那一步略過沒有位置的指標，hover 那一步不查。純粹審查 M3 指出：先 `Capture` 的指標會在沒有位置時就建出 hover，第一則輸入那一幀就補不到 `PointerEntered`／`PointerWentOver`，之後卻會收到 Out／Left。改成 hover 那一步也略過沒有位置的指標（修訂 2，測試 `[pk-capture-unseen]`）。
2. `Kernel::EntityId` 在 `GYO::Kernel`（不是 `GYO::Engine::Kernel`）；標頭在 `GYO::Engine::Picking` 裡寫 `Kernel::EntityId` 照常解析，測試寫 `namespace Kernel = GYO::Kernel;`。
3. 同一個實體在同一幀被回報兩次時取最上面那一次（Bevy 用雜湊表、後寫的蓋掉前面的 hit）；沒有測試（不是契約）。設計審查 N1 建議寫進 D 表，已寫成 D12。

### D5 的確認（主會話請託）

本機沒有 Rust 工具鏈（`cargo`、`rustc` 都沒有），沒辦法跑 Bevy 的測試或寫最小程式；**D5 仍是讀碼推論**。讀碼的依據：`hover.rs:231-244`（這一幀有 `Cancel` 的指標，命中被濾掉，`build_hover_map` 只留下空的項目）、`events.rs:1294-1311`（`Cancel` 只送給這一幀的 hover，接著 `pointer_state.clear`）。

### 突變（D184：新 Module，全部是新的、全跑）

`tests/common/picking/mutations.json` 26 條（`pk-`），本機 `core` preset：**26/26 killed**（證據 `build/evidence/v8-arch-gyo2-picking-p1/mutations-1.txt`）。審查後的結果見下一節。

## 審查與修正（修訂 2）

兩份審查都只讀碼，沒有建置或跑測試：

- 設計審查：Opus／high；blocker 0、should 2、nit 8。報告 `build/evidence/v8-arch-gyo2-picking-p1/design-review.zh-Hant.md`。
- 純粹 Code Review：Fable／high，機制級別，所以用 Fable；高 2、中 8、低 7、測試 3。報告 `pure-code-review.md`，子 agent 不能寫檔，由主會話存入。

### 改了的

| 審查意見 | 改法 | 測試 |
|---|---|---|
| 純粹 H1、M2，設計 N4：拖在放開或取消那一幀結束時，`Dropped` 用的是被這一幀 hover 剪過的「拖過」，觸控放開那一幀沒有命中就送不出 `Dropped`；`DragLeft` 與 `DragEnded` 的先後依路徑而變 | 結束中的鍵在 hover 事件那一步不動「拖過」，收尾一律 `Dropped` → `DragEnded` → `DragLeft`（宣告 D9）。Bevy 本身也這樣（`events.rs:916-931`、`:1128-1160`），是它和自己 `:805-809` 的理由不一致 | 新 `[pk-drop-previous]`；`[pk-cancel]` 的期望改成宣告 D5 本來寫的順序（原本的期望照實作寫成 `DragLeave` 在 `DragEnd` 前，和宣告不符） |
| 純粹 H2：「拖過」裡的 hit 停在進入那一刻 | 每幀換成這一幀的 hit（同 Bevy 每幀 `insert`，`events.rs:955-960`） | 新 `[pk-drop-hit]` |
| 設計 S1：多個指標時，一個指標跑完 Out 和 Over 才換下一個；Bevy 是所有指標先 Out 再 Over | `Run` 拆成兩個迴圈；宣告 D3 原本寫的「任何固定順序都相容」改掉 | 新 `[pk-out-before-over]` |
| 設計 S2 後半，純粹 M4：`IsHovered` 用的是開始 hover 時的祖先 | 另存一份照這一幀 `ChildOf` 走的（`hoverTree`）；Enter／Leave 仍用快取（Bevy 也是兩份） | 新 `[pk-hovered-reparent]` |
| 純粹 M5：第二下按住超過間隔才放，`PointerPressed` 是 2、`PointerClicked` 是 1 | 次數在 `Press` 定，存進按的紀錄（宣告 D10） | 新 `[pk-click-count-held]` |
| 純粹 M3 | 見上面卡片判第 1 項 | 新 `[pk-capture-unseen]` |
| 設計 N2，純粹 L7：`depth` 是 NaN 時排序不是嚴格弱序 | NaN 排最後（`DepthKey`） | 無（不是 picking 的規則） |
| 設計 N3，純粹 M1：「被拖的不算自己的目標」散在 6 處，兩條路對「拖過」含不含被拖的本身不一致 | 收成一個判斷 `IsDragPair`；「拖過」一律是成員集合（可含本身），排除在每一則事件上做（宣告 D6 改寫） | 加突變 `pk-drag-pair-any` |
| 設計 N6 | `StepRun` 移進 `detail` | — |
| 設計 N8：`[pk-deterministic]` 在同一個行程跑兩次必然相同 | 加一半：命中的組調換到達的先後，結果也一樣 | `[pk-deterministic]` |
| 純粹 L2 | `value_or(Pickable{})`、`std::exchange`、`Get` 用 `FindIn` | — |

### 沒改的（理由）

- 純粹 M6（`PropagateAlong` 沒有讀的人）：宣告第 4.6 節已核准，由 #481 的 Kernel 傳播來讀；P2 登記。`path` 給 Message 那一路用。
- 純粹 M7（`delta` 判斷有沒有動、位置判斷拖）、M8（三個鍵）：同 Bevy（`events.rs:1168`、`pointer.rs:165-172`）；`input` 的 `Back`／`Forward` 沒有點名的需求。
- 設計 S2 前半（Bevy 的 `Hovered` 只看滑鼠）：不改，寫進 D 表（D11）；只看滑鼠是寫死的產品規則。
- 純粹 M1 的狀態機重構、M4 的差集改寫、L1 header 耦合、L3 命名、L4、L5、L6、T1、T3：不影響正確性或契約，P1 不做；L5 的「幀粒度」與 Bevy 相同。
- 設計 N5：Module 頁和程式一致，在核准頁註明。N7：`HoversEntity` 兩個 .cpp 各一份，保留。

改法都照宣告修訂 2 與 Module 頁。D9、D10 是動工後才加的偏離，在合併前核准頁標出。

### 審查後的驗證（本機 macOS arm64，`core` preset）

- 測試：32 個案例全部通過（原本 26 個，加上面表裡 6 個新的）。
- `ctest -L cpu`：**288/288 通過**。
  - 證據：`build-core-2.txt`、`ctest-cpu-2.txt`，修正前那一次是 `ctest-cpu.txt`，也是 288/288。
- 突變：33 條。
  - 構成：原本 26 條裡，7 條的 `find` 跟著改寫的程式改字，守的性質不變；另外新增 7 條，`pk-drag-pair-any`、`pk-drag-end-prunes`、`pk-drop-hit-stale`、`pk-out-over-interleaved`、`pk-hovered-cached-tree`、`pk-click-count-release`、`pk-capture-builds-hover`。
  - 結果：全跑 **33/33 killed**（`mutations-2.txt`）。
- L1（三平台）：手動 dispatch，run 48570603161，對象 `8199a5d53`。
  - linux-x64、windows-x64、macos-arm64 皆 success，CI gate success。
- 合併前核准頁在主會話共享筆記：`picking-p1-merge-approval.zh-Hant.md`。
