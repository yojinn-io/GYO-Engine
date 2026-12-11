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
  - `PickingSettings.hpp`／`.cpp`：`gyo.picking_settings` v1 的解析、逐欄覆蓋、補齊檢查、`PickingSettingsLoader`。Engine 那份 `data/picking.settings.json` 用 `.cpp.in` 嵌進程式（照 `world_ui` 的外觀檔）。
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

### 本機驗證

- macOS x86_64，`core` preset，全部建置（沒有新警告）後 `ctest -L cpu`：**293/293 通過**（`build/evidence/v8-arch-gyo2-picking-p2/ctest-cpu-1.txt`）。
