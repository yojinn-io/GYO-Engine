# 2026-12-10 picking P1：`picking` 函式庫的事前宣告（`v8-arch-gyo2-picking-p1`）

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

## 測試與突變

這一步只有文件，沒有程式、沒有跑測試。

## 動工前核准

使用者 2026-12-10 原話「核准 #485，Q1 選 A；#482 選 B」（主會話轉交，HANDOFF `v8-arch-gyo2-1210-approve-485-start-q1-a`）：範圍＝宣告修訂 0 與核准頁全部；Q1＝A（被拖的實體本身不算拖過的目標）。主會話另請：D5 是讀碼推論，實作時能確認就順手確認並記下。宣告改為修訂 1（只記決定）；merge 最新 `gyo2`（`0f86bf595`）後實作。
