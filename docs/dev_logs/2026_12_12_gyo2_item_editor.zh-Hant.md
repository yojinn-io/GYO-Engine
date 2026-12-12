# 2026-12-12 物品編輯器（`v8-arch-gyo2-item-editor`）

Owner：「任務卡」物品編輯器（主會話 2026-12-12 開）。分支 `claude/gyo2-item-editor`（開向 `gyo2`，PR #502）。作者 Opus 5.5／high。宣告：[item-editor-declaration.zh-Hant.md](../architecture/target/v2/item-editor-declaration.zh-Hant.md)。

## 前提

1. 動工前核准：使用者 2026-12-12 在本卡會話說「核准動工」（範圍＝整份物品紀錄、Q1′＝A、Q2＝A；主會話記在 HANDOFF `v8-arch-gyo2-1212-502-item-editor-scope-and-start`）。
2. #497（shell 命令層）還是 draft：先做 S1、S1′、S2，S3 起等它合併。
3. 主會話 12-12 判「工具的對齊測試連結遊戲函式庫」不違反 AGENTS §1.7（依賴方向是「工具的對齊測試 → 遊戲」，只在選了遊戲時才建）。照它的要求，這個條款寫進 `tools-port-declaration.zh-Hant.md` 的 P6；要不要登記到跨組件規則頁列在宣告第 15 節 F-6。
4. S1′ 的 catalog 部分（插入、拿掉一行）等 Q-T3（catalog 登記搬成共用）定案、搬移合併後再做；主會話已把「物品編輯器是第三個使用者，還需要拿掉一條」併進 Q-T3。

## S1 核心

### 做了什麼

- `tools/item_editor`（`gyo_item_editor_core`，連 `Base`、`Json`、`IO`；不連遊戲）：
  - `ItemRecord`：一筆紀錄（`item.json` v4）。
    - 欄位表 9 個可改欄位（名稱、說明、槽、武器、疊數、口徑、容器、地上大小、顏色）；`id`、line id 不在表裡（只讀）。
    - 每欄的限制照遊戲（`ItemDefinition.hpp`、`JsonFields.cpp`）；`ground.size` 與顏色照遊戲用 float 判（`1e-50` 在 float 是 0、`1e39` 不是有限值）。
    - 跨欄位條件（彈藥要有 `stack`、武器不能有、容器不能有）由 `CheckRecord` 報，讀檔時不擋：壞的檔照樣開得起來，才能修。
    - 寫回：頂層成員一行一個，照檔案原順序；沒改的成員用 json Module 的 `WriteValue` 原樣寫回（數字照原文字，例 `0.10`）；新加的成員照 v4 的順序插入；`container` 一格一行。
  - `ItemDatabase`：一個內容資料夾。
    - 讀 `items/items.json`、`weapons/weapons.json`、角色檔的 `equipment_slots`；物品檔開不了的列在 `Failures`，其他照開。
    - `Set`、`Insert`／`Remove`／`Move`（清單欄位）各一步，可 undo／redo；值沒變不算一步。
    - `Check`：每筆的條件，加上遊戲整批讀時才查的（id 不重複、武器在武器表、同一 line id 不能兩種文字、每個槽種類要有地方放＝角色的或容器裡的）。
    - `Save`：有問題就整批不寫（`InvalidContent`，detail 列出每個問題）；只寫改過的檔，原子寫入。
- `config/tools.csv` 加一行（`default=true`、`release=false`；release 與打包在 S5）。
- `tests/item_editor`：`RecordTests`、`DatabaseTests`；fixture 從 `assets/object_fps_pvp`（`4f2596fcd`）複製，角色檔只留 `equipment_slots`（`fixtures/README.md`）。

### 卡片判

- 錯誤碼只分呼叫方會分支的：讀不到、寫不了、表不對、物品檔不對、沒這個物品、沒這個欄位、值不收、存檔被規則擋。
- `ammo` 遊戲只讀 `caliber`、不擋多餘成員：工具也收；沒改時原樣寫回，改了口徑就只寫 `caliber`。
- `look` 沒有 `color` 遊戲收：工具也收，沒改時原樣寫回。
- 給沒有說明的物品加說明時，line id 用 `item.<id>.description`（和出貨檔名稱的 `item.<id>.name` 同形）。

### 驗證

- 本機（Intel macOS，`-DGYO_TOOLS=item_editor -DGYO_TOOL_VARIANT=cli -DGYO_GAMES= -DGYO_PLUGINS= -DGYO_TEST_PROFILE=core -DBUILD_TESTING=ON`）：
  - doctest 25 案、415 條全過。
  - `cmake.*` 13 條、`naming.guard`、`plugin_boundary.guard`、`json.adapter_guard`、`os.boundary_guard`（含 selftest）共 22 條全過。
- 中途：一條測試期望寫錯（以為 `Writer::Double` 把 1 寫成 `1`，實際是 `1.0`），改的是期望值，不是程式。
- 突變、L1：還沒跑（S2 之後一起）。

## S1′ 新增／刪除紀錄（catalog 以外）

### 做了什麼

- `ItemDatabase::AddItem(id, from)`：新紀錄放在 `items.json` 的最後，檔案是 `<id>/item.json`。
  - 給 `from` 時複製那一筆，名稱與說明的 line id 換成新 id 的（`item.<id>.name`、`item.<id>.description`）。
  - 不給時是最小的一筆：名稱＝id、槽＝角色的第一個種類、地上大小 0.2 m。
  - 拒絕：id 不是 1～64 位元組的資料夾名（含 `/`、`\`、`:`，或是 `.`、`..`）、id 已有人用、`items.json` 已列那個路徑、磁碟上那個路徑已有檔。
- `ItemDatabase::RemoveItem(id)`：從 `items.json` 拿掉；存檔時刪檔。
- 存檔的順序：先寫改過或新的物品檔，再寫 `items.json`，最後刪檔。每一刻 `items.json` 列的檔都在。
- 開不了的物品檔留在 `items.json` 裡，不會因為改寫表而被丟掉。
- undo 從「每步存一個欄位的前後值」改成「每步存整個狀態」（memento：表＋全部紀錄）。新增、刪除才能一起退。紀錄數是幾十筆的量，整份複製的成本可以接受。
- 清單欄位的操作改名成 `InsertElement`／`RemoveElement`／`MoveElement`，和紀錄的 `AddItem`／`RemoveItem` 分開。

### 卡片判

- **刪除不列引用者**（宣告第 15 節 F-7）。
  - 先查了宣告要求的「存檔裡留著被刪的 id」：遊戲已處理。倉庫取出時拒絕（`client/Stash.cpp:71-72`）；隨身物品的計畫拒絕那一項（`world/Carried.cpp:85-88`）。
  - 另外查到：場景的拾取點（`scenes/pvp_arena.json`）和商人的貨單（`merchants/outfitter/merchant.json`）也引用物品 id。場景拾取點的 id 不存在時，那個場景讀不進（`world/Pickups.cpp:96-97`）。
  - Godot 的做法：刪除前列出依賴它的資源，讓作者選「仍然刪除」（`editor/file_system/dependency_editor.cpp:783`、`:795`）。
  - 要列出引用者，得在 OS 層加列目錄（改 Engine），或讓工具讀場景與商人的格式（超出範圍）。所以這次只照 Godot 允許刪除，不列引用者；在視窗與 CLI 寫明後果（S3、S4）。
- 同一個 id 刪了還沒存又想加回來：磁碟上的檔還在，所以拒絕；要的話用 undo。

### 驗證

- 本機（同 S1 的設定）：doctest 31 案、496 條全過。
- catalog 部分沒做（等 Q-T3）。
