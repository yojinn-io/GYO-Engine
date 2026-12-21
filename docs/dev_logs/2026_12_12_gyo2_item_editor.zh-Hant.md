<!-- batch: 2026_12_12_gyo2_item_editor -->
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

## S2 讀回測試與重排出貨檔

### 做了什麼

- `tests/item_editor/AlignmentTests.cpp`（target `gyo_item_editor_alignment_tests`，ctest `gyo_item_editor.alignment`）：
  - 只在 `object_fps_pvp` 在 `GYO_ACTIVE_GAMES` 時建；連 `object_fps_pvp_logic`（`ParseItem`、`ParseItemLook`、`ParseItemList`、`LineWithTwoTexts`）。工具本體不連遊戲。
  - 出貨 5 檔：工具讀出的欄位＝遊戲讀出的；工具寫回後遊戲讀到的和原檔 `==`。
  - 逐欄改（IE-7 (a)）：5 檔 × 9 欄，加上一次拿掉全部選用欄位；遊戲讀到的就是工具的值（數字以 float 比）。違反紀錄內條件的組合跳過，由下一案檢查。
  - 收／拒一致（IE-7 (b)）：72 個記錄（每欄的邊界兩側與格式錯誤），工具「讀得進且 `CheckRecord` 沒問題」⇔ 遊戲「`ParseItem` 與 `ParseItemLook` 都收」；收 13、拒 59 也寫成判定，避免整組只剩一邊。跨欄位條件 7 組（收 3）。
  - line id 兩種文字：工具的 `Check` 與遊戲的 `LineWithTwoTexts` 一致（同文字不算、不同文字算）。
  - 工具寫的 `items.json`：遊戲的 `ParseItemList` 讀得進、順序就是工具的；每一筆遊戲都讀得進。
- 重排出貨檔（宣告第 4 節、IE-6）：
  - 用暫存的小程式（連 `gyo_item_editor_core` 與遊戲的 logic）把 `assets/object_fps_pvp/items/*/item.json` 5 檔用 `WriteItem` 寫一次；每檔寫之前比對遊戲的讀法前後 `==`。程式與輸出在 `build/evidence/v8-arch-gyo2-item-editor/`（`reformat.cpp`、`reformat.log`）。
  - 規則 digest 對讀出的值算（`world/ContentHash.cpp:74`、`:269-273`），重排不改 digest；沒有突變以出貨檔的文字當目標。
  - `tests/item_editor/fixtures` 保留舊排版（`4f2596fcd` 的複製），測的正好是「讀舊排版」。

### 驗證

- 本機（Intel macOS，`-DGYO_TOOLS=item_editor -DGYO_TOOL_VARIANT=cli -DGYO_GAMES=object_fps_pvp -DGYO_TEST_PROFILE=core -DBUILD_TESTING=ON`）：
  - `gyo_item_editor_alignment_tests` 6 案、1194 條全過；`gyo_item_editor_tests` 31 案、496 條全過。
  - 重排後遊戲的 `gyo_object_fps_pvp_logic_tests` 129 案全過；`naming.guard`、`plugin_boundary.guard`、`cmake.ToolRegistry`、`cmake.ProjectComposition` 過。
  - 對齊測試抓得到不一致（手動暫時改，跑完還原）：名稱上限改成 127 → 1 處紅；`ground.size` 允許 0 → 2 處紅。
- 中途：收／拒的計數判定第一版寫成收 22、拒 52，是我數錯；逐條數過是收 13、拒 59，改成正確的數。

## 停下（S2 之後）

- 12-12 S2 做完時 #497（shell 命令層）仍是 draft（OPEN）。照宣告第 9 節停下，回報主會話。
- 已做：S1、S1′（catalog 以外）、S2。等的：#497 合併（S3 起）、Q-T3 定案與搬移合併（S1′ 的 catalog）。
- 突變還沒跑。
- L1 第一次（run 48948266713，`c1e7d0981`）三平台 configure 失敗：`project.json` 的 gui 變體寫了 `packageable: true`，CI 開打包時要求工具登記執行檔（`GyoPackaging.cmake:59`），但執行檔要到 S3／S4 才有。本機建置沒開打包，所以沒抓到。改成兩個變體都 `packageable: false`，打包在 S5 再開；本機用 `-DGYO_ENABLE_PACKAGING=ON` 重跑 configure 通過。
- 12-12 主會話通知 Q-T3 定 D1（工具不寫 catalog，只有 AssetBuilder 碰），和本卡 Q1′＝A 的 catalog 一行衝突；主會話交使用者確認，回覆前 S1′ 的 catalog 部分不做。

## 修訂 2：輸出改成中間文件（12-12）

- 使用者決定（主會話轉，HANDOFF `v8-arch-gyo2-1212-502-item-editor-intermediate-doc`）：「和model_viewer的實現一樣。讓這個編輯器自己做一個中間文檔，匯入交給AssetsBuilder」。編輯器不寫 `item.json`／`items.json`、不碰 catalog；動工前核准失效。
- 主會話指示停下 S1、S2、不再提交程式。當時 L1 第二次（run 48950857043，`eda3cbb8e`）剛跑完：macos-arm64 綠；linux-x64、windows-x64 的測試全過（linux 322、12、29、278 案），紅在警告門檻各一個新警告——`ItemRecord.cpp:178` C4457（變數 `value` 遮住參數）、`DatabaseTests.cpp:320` `-Wdangling-reference`（範圍 for 接在暫時的 `optional` 上）。已在本機改好但沒提交，照指示還原；兩處都在要丟或改寫的程式裡，S1″ 照同樣的修法寫。
- 宣告加第 16 節（修訂 2）：中間格式 `gyo.item_db` v1（一份文件放整個資料庫、欄位攤平、line id 由 AssetBuilder 照 id 產生、`weapon` 用相對路徑；寫法對齊 T3 的 `gyo.model_events`）、到 `item.json`／`items.json` 的對應、檢查的分工（遊戲規則全歸 AssetBuilder）、S1／S2 程式的留與丟、重估（計 26～34 h，含已用約 2 h；停在 45 h）、上段。
- 工具宣告 P6 的「對齊測試可以連結遊戲函式庫」條款照主會話指示拿掉（回到原文）。

## S1″、S2″：改成中間文件（12-12）

- 動工前核准：使用者 12-12「核准動工，2a 一份，2b Opus/high…」（HANDOFF `v8-arch-gyo2-1212-approve-502-rev2-start`）；fetch＋merge `origin/gyo2`（`aa058502b`）後開始。#497 已合併。
- 先讀 T3（`claude/gyo2-tools-model-viewer` `bdd9e824e`，#501）的實作：`ModelEvents`（`Writer` 兩格縮排、只收版本 1 的成員）、`References`（相對路徑）、`Viewer` 的存檔（stamp 比對、`ChangedOnDisk`）、`Operations`（shell 操作表）、`Main`（命令經操作表）。照它的形寫，讓兩個工具長得一樣。
- 核心：
  - `ItemRecord`：欄位改成中間文件的（`caliber`、`ground_size`、`color` 攤平；`name`、`description` 只有文字；`container` 可以是空陣列）；`SetField` 只查型別與 `color` 在 [0, 1]，遊戲的上限與跨欄位條件都拿掉。
  - `ItemDocument`：`ParseItemDocument`（只收 `schema`、`version`、`items`，紀錄只收 `id` 與欄位表的成員、必填 `id`／`name`／`slots`／`ground_size`）、`CheckItemDocument`（id 非空不重複、每個值照 `SetField`、`weapon` 是相對路徑）、`ItemDocumentText`。
  - `References`：照搬 T3（F-10）。
  - `ItemDatabase`：一份文件；編輯時 `weapon` 是絕對路徑，存檔時寫成相對；`AddItem`、`RemoveItem`、新加 `MoveItem`；`MissingFiles`；`Save` 比對 stamp、`SaveAs`；新資料庫（沒有檔）。undo 仍是整份紀錄的快照。
  - L1 第二次的兩個警告：新程式裡沒有那兩種寫法（`ItemRecord.cpp` 不再有遮住參數的 `value`；測試的範圍 for 不接暫時物件）。
- 測試：`DocumentTests`（出貨 5 筆的文件讀了再寫逐位元組相同、每欄改後讀回、null 拿掉、空容器保留、拒絕的值與文件、遊戲會拒但文件收的值）、`DatabaseTests`（開、存只寫文件本身、undo／redo、拒絕不成步、清單欄位、新增複製移動刪除、引用不在、另存、磁碟被改過不覆寫、新資料庫）。19 案、550 條全過（本機 Intel macOS，`build/target/_build/item-editor`）。
- 拿掉：`AlignmentTests.cpp` 與條件式 target、`RecordTests.cpp`、`fixtures/content/`（遊戲資料的複製）；出貨的 5 個 `item.json` 還原成 `origin/gyo2` 的位元組。
- IE-6′（一次性證據，`build/evidence/v8-arch-gyo2-item-editor/ie6/`）：`map.py` 照宣告第 16.3 節把 fixture 轉回 `items.json` 與 5 個 `item.json`；`ie6.cpp`（暫時加進建置、跑完拿掉）用遊戲的 `ParseItemList`、`ParseItem`、`ParseItemLook` 讀轉出來的與出貨的，全部 `==`（`ie6.log`）。
- 宣告改的：第 16.2 節排版改成 `Writer` 的兩格縮排（照 T3）；F-4 由 S1″ 做掉；加 F-10（相對路徑兩份）。

## S3、S4：操作表、命令列、視窗（12-12）

- 照 T3 的 `Operations`／`Main`／`ViewerWindow` 寫，兩個工具同一個形。
- S3 操作表（`Operations.hpp/.cpp`，18 個操作，`item.` 開頭）：
  - 對檔案（給命令列）：`item.info`、`item.roundtrip`（只讀）、`item.file_set`、`item.file_add`、`item.file_remove`（開檔、改一處、存檔）。
  - 對資料庫：`item.open`、`item.new`、`item.save [path]`、`item.add id [from]`、`item.remove`、`item.move`、`item.set id field value`、`item.insert_element`／`remove_element`／`move_element`、`item.undo`／`redo`、`item.inspect [id]`。
  - 值一律用 JSON 文字給（`90`、`"\"釘\""`、`[0.2, 0.1, 0.1]`、`null` 拿掉）；不是 JSON 的回 `InvalidValue`。
  - 刪除的回覆與說明寫明「別處用這個 id 的不會改，做遊戲資料時才會看到」（F-7）。
- 命令列（`Main.cpp`，執行檔 `gyo_item_editor`）：`info`、`roundtrip`、`set`、`add [--from]`、`remove`；退出碼 0／2 用法／3 讀寫／4 文件、值、路徑無效或磁碟被改過。gui 變體沒有命令或只給一個 `.json` 時開視窗（照 T3 用副檔名判斷；第一版把任何單一參數都當文件，CLI 測試的 `play` 因此開了視窗、逾時，改掉）。
- S4 視窗（`src/gui/EditorWindow.cpp`、`RunEditor.cpp`，`imgui_tool_window`）：左邊紀錄清單（引用不在的標「file not found」）、新增／複製／上下移／刪除（刪除前確認，寫明後果）；右邊選中紀錄的文字、外觀（地面尺寸、顏色、武器檔用選檔對話框，存檔時寫相對路徑）、數值（stack、caliber）、slots、container。所有修改都經操作表；欄位在放開時才套用，一次編輯一步 undo。關窗時未存檔會問（`CloseGuard`）。gui 變體連 `sdl_window`、`sdl_gpu`。
- fixture 的換行：Windows 取出可能變 CRLF，逐位元組比較前測試先換成 LF（`TestSupport.hpp` 的 `ShippedText`、`CliTests.cmake`）。
- 測試：
  - `OperationsTests`（5 案）：經表開、改、undo、存；失敗是資料庫的錯誤、什麼都不變；檔案命令和開檔後操作寫出相同位元組；`info`／`roundtrip` 只讀；每個操作都有 JSON Schema。
  - `CliTests.cmake`：每個命令的退出碼、只寫文件本身、改完仍是編輯器的排版。
  - `GuiTests`（3 案，gui 變體，沒有 backend）：文件畫得出來、沒有未存時關窗會關、開不了的文件畫起來沒有 Programmer Error。第一版門檻（比空視窗多 4000 頂點）是我估錯，實際空視窗 552、5 筆 2812，改成多 1000。
  - 未存時關窗會問的那條路徑沒有在本卡測（測試碰不到視窗的狀態去造出未存）；`CloseGuard` 本身由 imgui_tool_window 測。
- 驗證（本機 Intel macOS，`build/target/_build/item-editor`，`GYO_TOOLS=item_editor`、gui 變體）：`gyo_item_editor_tests` 24 案 764 條、`gyo_item_editor.cli`、`gyo_item_editor.gui` 3 案 47 條全過；item_editor 自己的檔案零警告。cli 變體只把 `Main.cpp` 去掉 `GYO_ITEM_EDITOR_GUI` 單獨編過，沒有整個 cli 建置（交給 L1）。
- 中途：第一次建置沒指定目標，整個 repo（含 DXC 與全部測試）重編，跑了一段後停掉，改成只建 item_editor 的三個目標。

## S5：登記與打包（12-12）

- `config/tools.csv`：`item_editor` 的 `release` 改成 `true`（照 T1b／T3 的形）。
- `tools/item_editor/project.json`：gui 變體 `packageable: true`（S1 的 L1 第一次紅在這裡：當時還沒有執行檔；現在有了）。cli 變體維持 `false`。
- `build/acceptance/item_editor/`：`checks.json`（`--help`、`info`、`roundtrip`，不開視窗，三平台＋macos-x64）與 `sample.item_db.json`（1 筆，編輯器的排版）。本機執行檔對它跑 `info`、`roundtrip` 都是 0、逐位元組相同。
- `tools/item_editor/README.md`：照 T3 的 README 的節（建置、視窗、文件、命令列、退出碼）。範例文件取出來跑 `roundtrip` 逐位元組相同。
- 驗證：本機 `GYO_ENABLE_PACKAGING=ON` 重跑 configure 通過。打包本身還沒驗：要在 PR 貼 `package` label 跑一次。

## S6：突變、審查與修正（12-12）

- 突變（`fb456c535`）：宣告第 16.6 節的 9 個，本機 9/9 killed。`DocumentTests` 的 `Refused` 失敗時用 `CAPTURE` 記下文件，讓 `expect` 指得出是哪份文件被拒（判定沒變）。
- 兩份審查（Opus／high，證據 `build/evidence/v8-arch-gyo2-item-editor/s6/`）：
  - 純淨 Code Review（`pure-code-review.md`）：只給檔案範圍。**和實作者同模型（Opus）**：照 2b 的核准，這張卡的純淨 Code Review 用 Opus。
  - 設計審查（`design-review.md`）：對照 T3 最新版（`31943ab4b` 審查修正、`aa9b240ce` 修訂 4 (c)）。

### 處理

| 出處 | 發現 | 處理 |
|---|---|---|
| 設計 F1（blocker） | 路徑規則落後 T3 修訂 4 (c)：沒擋空名或 `.`、名字後的 `..`、超過根的 `..`；沒有 `NormalPath` | 照修：`References` 換成 T3 現在的版本（拿掉 `ModelEvents` 專用的兩個函式）；第 16.7 節寫明 T3 的中間格式寫法改了就照改，屬本卡範圍 |
| 設計 F2 | `roundtrip` 寫回不同時仍是退出碼 0（T3 回 `InvalidDocument`、退出碼 4） | 照修：回 `InvalidDocument`；CLI 測試加另一種排版的文件、退出碼 4 |
| 設計 F3／純淨 4 | 缺檔清單每次都查磁碟，回 `"id: path"` 字串，視窗再拆字串 | 照修：`MissingFile{id, path}`，`Refresh()` 在開檔、每步、undo、redo 後重算一次 |
| 設計 F4、F6／純淨 1、2、3 | 清單操作把元素轉成 JSON 文字再拼回去；值的檢查靠寫出再讀回；欄位的寫出有兩份 | 照修：`ItemRecord` 加型別化的 `InsertElement`／`RemoveElement`／`MoveElement`、`CheckField`；`SetField`＝套用＋`CheckField`；`WriteField`、`FieldText`、`HasField` 公開，`FieldWriting.hpp` 拿掉 |
| 設計 F5／純淨 7、設計 F8 | 選檔對話框的預設位置自己拆資料夾；新 slot 預設寫死 `"pocket"`；刪除說明列了產品的詞（scene、merchant、save） | 照修：`defaultLocation` 直接給檔案路徑（目前的 weapon 或資料庫的檔）；新 slot、容器格的 kind 預設空字串；說明改成中性 |
| 設計 F7 | 操作名、參數名散在各處；`Main` 沒查 `Find`；`ExitCode` 用 default；GUI 測不到「未存時關窗不關」 | 照修：`op::`／`key::`；`Find` 找不到回用法錯；`ExitCode` 逐一列出；`src/gui/EditorAccess.hpp` 的 `DatabaseOf`，GUI 測試加這一案 |
| 純淨 5 | weapon 的相對路徑以工作資料夾為基準 | 照修：相對路徑照文件的檔解析（`ResolveReference`）；資料庫還沒有檔時回 `InvalidReference`；絕對路徑走 `NormalPath`（同一個檔不同寫法不算改） |
| 純淨 9 | `SaveAs` 寫入成功但讀 stamp 失敗時，狀態沒更新 | 照修：寫入成功就換成新檔、清未存，再回報 stamp 的錯 |
| 純淨 12 | `Main` 沒檢查 `Find` | 同設計 F7 |
| 純淨 6 | 一張表混放兩種操作（`info`、`roundtrip`、`file_*` 不用資料庫）；`file_*` 重寫開檔＋改＋存；`Info` 與 `Inspect` 相近 | 不改：一張表是 #497 合併前核准第 3.1 項「照舊」的決定（`-1212-merge-497`）；`file_*` 共用 `EditFile`，T3 同形；`Info`／`Inspect` 已共用 `Listing`／`WriteListing` |
| 純淨 7（其餘） | 預設值 `slot_N`、stack 1、顏色白 | 不改：這些是新加一格時的起始值，作者接著改；不限制作者能填什麼（拖拉範圍與 `"pocket"` 已拿掉） |
| 純淨 8 | 錯誤碼：沒有檔就存回 `InvalidDocument`、路徑轉絕對失敗回 `ReadFailed`、回覆序列化失敗回 `WriteFailed` | 不改：和 T3 一致，改要兩個工具一起改（F-10） |
| 純淨 10 | undo 用整份紀錄的快照、歷史無上限 | 不改：紀錄數小，宣告 IE-4 沿用；量到壓力再換 |
| 純淨 12（其餘） | `Prepare` 的錯誤格式重複、`.ends_with(".json")`、`Read<T>` 別名、`Result<bool>` | 不改：和 T3 同形（`.json` 的判斷是 T3 的 gui 變體規則）；`Main` 的 `Find` 已修 |
| 純淨 13 | GUI 測試用全域可變狀態、頂點數門檻、沒涵蓋編輯路徑 | 部分修：加「未存時關窗不關」一案（經 `DatabaseOf` 改資料）；全域狀態與頂點門檻是 T3 的 GUI 測試同一寫法（沒有 backend 的視窗只能這樣觀察），不改；編輯的邏輯在操作表與資料庫的測試 |
| 純淨 11 | 跨工具重複（`References`、`FileAccess`、`InputString`） | 併進 F-10（宣告第 16.10 節，並記「已漂移過一次」） |
| 純淨（附帶） | `a:b.json` 被當成磁碟代號 | 和 T3 同一份規則，歸 F-10 |
| 設計 F9 | 欄位的 switch 分在幾處 | 不改：每處做的事不同（讀、寫、查），合成一張表要函式指標或 variant，沒有比較短 |

- Windows 的換行：受測與驗收的文件改用 `.gitattributes` 的 `-text`（`tests/item_editor/fixtures/`、`build/acceptance/item_editor/`，照 `tests/voxel_map_editor/fixtures/` 的前例），取出時不轉 CRLF。S3 加在測試裡的 LF 轉換（`WithLineFeeds`、`CliTests.cmake` 的改寫）是補丁，拿掉。`roundtrip` 改成不同就失敗後，驗收的 `roundtrip` 也靠這一條。
- README：路徑規則、`roundtrip` 的退出碼、拿掉產品詞。

### 突變

- 新加 7 個：`item-db-path-dot-kept`、`item-db-path-inner-up-kept`、`item-db-path-above-root`（find／replace 照 T3 的同名突變）、`item-db-path-not-normal`、`item-db-weapon-relative-to-cwd`、`item-db-missing-not-refreshed`、`item-db-roundtrip-layout-accepted`。`OperationsTests` 的 `HandlerError` 加 `CAPTURE(name)`，讓 `roundtrip` 的 `expect` 指得出是哪個操作（判定沒變）。
- 改 1 個：`item-db-path-absolute`。改判定的檢證：
  1. 守的性質：`weapon` 寫成絕對路徑（從根 `/…` 或磁碟代號 `C:…`）時拒絕。
  2. 放鬆的面：`expect` 從 `/weapons/w.json` 那筆改指 `C:/weapons/w.json` 那筆。
  3. 收緊的面：`replace` 從 `if (drive)`（只放過 `/…`）改成 `if (false && (…))`（兩種都放過，同 T3 的 `tools-model-path-absolute`）。
  4. 放鬆的性質是否仍被守：`/…` 現在也被「空名」那條拒絕（`/` 開頭切出空的第一段）。舊突變在新規則下實際跑過：存活（76 條全過），所以已經量不到東西；`/…` 的拒絕仍由 `Refused` 的那一行與 `item-db-path-dot-kept` 所在的段規則守著。
  5. 證據：舊突變在新規則下的輸出（`build/evidence/v8-arch-gyo2-item-editor/s6/old-path-absolute.log`）；新目錄 16/16 killed（`build/evidence/v8-arch-gyo2-item-editor/s6/mutations-16.log`）。
- 本機（Intel macOS，`build/target/_build/item-editor`）跑完整目錄 16/16 killed。

### 驗證

- 本機 gui 變體：`gyo_item_editor_tests` 26 案 768 條、`gyo_item_editor.cli`、`gyo_item_editor.gui` 4 案 62 條全過；item_editor 自己的檔案零警告。cli 變體交給 L1。
- 驗收的 `sample.item_db.json` 跑 `roundtrip` 退出碼 0。
- Linux 的完整突變重跑、打包（`package` label）還沒做。

### L1（S3、S4 的 head `c1639c676`，run 48971678986）

- macos-arm64、linux-x64 綠（linux 沒有 item_editor 的警告）；windows-x64 的測試全過，只因 `tests/item_editor/GuiTests.cpp` 的 `fopen`（MSVC C4996，警告當錯誤）紅。照 T3 `bf5902e51` 改成 `std::ofstream`（binary）。

### Linux 完整重跑突變（D184，合併前）

- 範圍：`container_run.py plan --scope changed-files`，head `ffad9330d`、base＝和 `origin/gyo2` 的 merge-base `a5a8c9cf5`，17 條：`tests/item_editor/mutations.json` 16 條、`tests/common/ci/r0b3_mutations.json` 1 條（S5 改了 `config/tools.csv`）。
- 資源（主會話 12-12 定）：1 段，和 #499 並行。`container_run.py start` 沒有 CPU、記憶體的參數，照 `docker info` 回報的主機大小分配（seed 的並行數＝CPU − 2、一段拿 CPU − 2 與記憶體 − 4 GB），照預設會吃掉整台主機（P3 踩過）。所以用一支 scratchpad 的包裝程式 `limited_container_run.py`：import `container_run`，只把 `docker info` 的回答換成 6 CPU／12 GiB；送進容器的 `container_run.py` 是 repo 原檔（`tool_sha256` 照記）。結果 seed 4 路並行、那一段 `--cpus 4.0 --memory 8g --network none`（`docker inspect` 確認過）。`start` 沒有上限參數由主會話登記成後續。
- 只經 `docker --context gyo-linux`、named volume，不 bind mount；seed 那一步的容器是工具的 `docker run --rm`，名字是 docker 隨機給的，帶 `gyo.mutation.name=item-editor-full` 的 label；那一段是 `gyo-mut-item-editor-full-0`。
- 時間：seed 13:01～13:38 UTC（4 路並行建置約 33 min），突變每條約 3 s（第一條連基準約 40 s）。
- 結果：`collect` 判 **VALID**，**17 條全 killed**（survived 0、wrong_failure 0、stale 0）。
- 跑完 `clean`，容器與 volume 都清掉。證據：主 checkout `build/evidence/item-editor-full/`（`summary.txt`、`run.json`、包裝程式與 start 的紀錄）。

### L1 與打包（head `ffad9330d`）

- L1：run 48977056280（手動 dispatch），三平台成功，CI gate 成功。第一次 `gh run watch` 因網路逾時（`read: operation timed out`）結束，不是 CI 失敗，重新 watch 同一個 run。
- 打包：PR 貼 `package` label，run 48977131065 全部 job 成功。toolchain 三平台（linux-x64、windows-x64、macos-arm64）的包都裝了 `gyo_item_editor`，驗收 `item_editor.help`／`info`／`roundtrip` 退出碼 0，`roundtrip` 逐位元組相同（Windows 也是：`.gitattributes` 讓取出不轉 CRLF）。
- 合併前核准頁：`docs/architecture/target/v2/item-editor-merge-approval.zh-Hant.md`。

## 修訂 3：路徑全交 Engine（12-13，宣告第 17 節）

- 12-13 使用者推翻 T3 修訂 4 (c) 的路徑規則（HANDOFF `v8-arch-gyo2-1213-tools-use-content-path`），再定工具不留自己的路徑演算法（`-1213-tools-paths-engine-only`）與 Engine 新介面 E1、E2 的形（`-1213-t3-rev5-e1-e2`）。主會話轉來對齊規格，本卡照 T3 修訂 5 寫宣告修訂 3。
- 合併前核准頁先標暫停（`a0d341386`）；這次改成 F-10 不做、指向修訂 3。
- 只改文件；程式等動工前核准與 T3 的 E1／E2 commit。
- 12-13 主會話判修訂 3 可以，並判宣告第 17.7 節的三件（`InputString` 這次換成 Dear ImGui 的 `imgui_stdlib`；`FileAccess` 逐一檢查；`item.set` 的 `weapon` 收宿主路徑）。

## S7-base、S7、S8：接 E1／E2，路徑改用 Engine（12-13）

### 做了什麼

- **S7-base**：一般 merge T3 的 `497fc559a`（E1 `Asset::ReferencePathTo`、E2 `IO::FS::NativePathWithin`），merge commit `196a16271`。只有 `config/tools.csv` 衝突（`item_editor` 與 `model_viewer` 各加一行），兩行都留。這個 commit 帶著 T3 的 model_viewer 全部程式，#501 合併前 PR 的 diff 會連 T3 一起顯示；審查與突變只算 `196a16271` 之後。
- **S7**：
  - `References`：自寫的路徑運算（`Split`、`Append`、`Join`、`SameName`、`MadeAbsolute`、`CheckReference`、`ReferenceTo`、`ResolveReference`、`NormalPath`）全刪，只留 `ContentPathOf(contentRoot, file)`：E2＋`IsRelativeContentPath`，三種失敗換成 `InvalidReference`，原因留在 `detail`。`ItemDatabase.cpp` 的 `IsAbsolute` 刪掉。
  - `ItemDatabase`：持有內容根；文件與武器都是內容路徑。讀中間文件用 `ResolveReferencePath`（`parentPath`＝文件的內容路徑），寫中間文件用 `ReferencePathTo`，讀寫與查檔在不在 `JoinContentRoot`。新增 `ContentRoot()`、`File()`、`Text()`。
  - `ItemDocument`：不再查 `weapon` 的寫法（只有對文件的內容路徑才判得了，交 `ItemDatabase`）。
  - 操作表：加 `item.content_root`（共 19 個）；`item.file_*`、`info`、`roundtrip` 加必填的 `content`；`roundtrip` 改成讀入中間文件後比「資料庫會寫的文字」（武器照 E1 寫回）。CLI 與視窗的 `--content`。
  - 視窗：「Content root...」（資料夾對話框）；武器顯示改用 E1；對話框的起點改用 `JoinContentRoot`。
  - `InputString`：`plugins/imgui/CMakeLists.txt` 的 `gyo_imgui` 加 `misc/cpp/imgui_stdlib.cpp`、公開 `misc/cpp`（Dear ImGui 的檔照樣關警告）。item_editor 與 audio_editor 的 `InputString`、`ResizeString` 刪掉，改用 `ImGui::InputText(label, &text)`／`InputTextMultiline`。
  - `gyo_item_editor_core`、`gyo_item_editor_gui` 連 `GYO::Asset`。
- **S8**：測試與 fixture 改成在內容根下（`fixtures/shipped/` 本來就是內容根的形）；`DocumentTests` 拿掉路徑寫法的逐例（屬 Engine）；`DatabaseTests` 加「內容路徑與根外拒絕」「武器以宿主路徑給、存成內容路徑」「引用照文件的內容路徑讀、各種寫法」；CLI 測試加 `--content`、根外、武器的宿主路徑；GUI 測試加根外的文件；打包驗收 `checks.json` 加 `--content`。README 改寫路徑與命令列。

### 卡片判

- 換內容根照 `item.open`、`item.new` 直接換掉資料庫，不另加未存提問（宣告第 17.2 節；三者一起加提問交主會話，第 17.7 節第 4 點）。
- `voxel_map_editor` 也有同一份 `InputString`：回報後主會話 12-13 判「這次一起換掉」（理由同上：ImGui 有的就用，不留第三份）。`tools/voxel_map_editor/src/gui/EditorWindow.cpp` 的 `InputString`、`ResizeString` 刪掉，改用 `ImGui::InputText(label, &text)`。`tests/voxel_map_editor/mutations.json` 沒有 find 落在這個檔的突變，Linux 重跑不加條數。

### 突變（本機，範圍 A）

- `tests/item_editor/mutations.json` 從 16 個改成 14 個；本機 14／14 killed（證據：主 checkout `build/evidence/v8-arch-gyo2-item-editor/s8/mutations.log`）。
- **拿掉 6 個**：`item-db-path-absolute`、`-path-backslash`、`-path-dot-kept`、`-path-inner-up-kept`、`-path-above-root`、`-path-not-normal`。
- **改寫 1 個並改名**：`item-db-weapon-relative-to-cwd` → `item-db-weapon-read-from-root`，判斷是「解析時的 `parentPath` 用錯」。
- **find 不變、殺它的案例換成新測試的 1 個**：`-missing-not-refreshed`。
- **find 換位置、判斷不變的 2 個**：`-missing-weapon-refused`、`-write-other-file`。
- **新加 4 個**：`item-db-outside-root-accepted`、`-host-name-accepted`、`-weapon-written-from-root`、`-missing-not-joined`。

**改判定的檢證**（拿掉 6 個路徑突變，並拿掉 `DocumentTests` 的路徑寫法逐例）：

1. **守著的性質**：工具自己判斷 `weapon` 的寫法（絕對、`\`、`.`、名字後面的 `..`、超過磁碟根的 `..`），以及讀中間文件時把路徑統一成一種寫法。
2. **放寬的地方**：`./x`、`a/../b` 這類寫法現在收（Engine 的 `ResolveReferencePath` 會把它們正規化）。工具不再自己判斷寫法。
3. **收緊的地方**：含 `:` 或控制字元的寫法拒絕；`..` 超過內容根也拒絕（原本只查到磁碟根）。
4. **放寬的性質由誰繼續守**：寫法的判斷由 Engine 的 `ContentPath` 守，有測試 `tests/common/asset/ContentPathTests.cpp`，也有突變 `tests/common/asset/mutations.json`：
   - `as-path-dotdot`、`as-path-backslash`
   - `ar-ref-above-root`、`ar-ref-absolute`、`ar-ref-parent-directory`、`ar-ref-dotdot`
   - E1 的 `ar-refto-*`

   工具這邊守的是「有沒有呼叫、`parentPath` 有沒有給對」：`-weapon-read-from-root`、`-weapon-written-from-root`、`-outside-root-accepted`、`-host-name-accepted`。
5. **證據**：本機 14／14 killed（上面的 log）。Engine 的突變屬 #501（T3），本卡不重跑。

### 驗證（本機，Intel macOS，`build/target/_build/item-editor`，gui 變體，`GYO_TOOLS=item_editor;audio_editor`）

- `gyo_item_editor_tests`：27 案 809 條。
- `gyo_item_editor.cli`、`gyo_item_editor.gui`（4 案 70 條）。
- audio_editor 的 `gyo_audio_editor_tests`、`.cli`、`.gui`。
- 以上全部通過。item_editor、audio_editor、plugins/imgui 自己的檔案零警告。
- 第一次跑時，`Open` 的錯誤訊息拿了已經 move 掉的路徑，`detail` 前面變成空的，被測試「a document that does not read is refused with its path」抓到；已修正。

## S9：兩份審查與修正（12-13）

- 範圍：`196a16271..64580ed1c`（merge `497fc559a` 之後；不審 T3 的檔）。
- 設計審查：Opus／high。
- 純淨 Code Review：Opus／high；報告寫明和實作者同模型、不是 Fable。
- 逐條處理寫在宣告第 17.8 節，大的有三件：
  1. **宿主路徑換內容路徑的地方移到操作層**：`ItemDatabase` 只收內容路徑（純淨 1）。
  2. **補測試與突變**：`item.set` 的 `weapon` 轉換、`item.new` 保留根、`item.content_root` 換新資料庫（設計 1、2）。
  3. **視窗參數改用 Shell 的命令列解析**（純淨 6、設計 8）。
- 不改的有四件：純淨 2、純淨 5／設計 12、設計 11、設計 6。設計 16 屬 E2 的契約，轉主會話。理由都在第 17.8 節。
- 修正中途 CLI 測試 `unknown_command play` 逾時：`ArgumentsFromCommandLine` 不查必填參數（必填是在 `CallText` 查），`play` 被當成視窗的文件，視窗就開起來了。改成沒有 `--content` 時報「unknown command」，並加兩個 CLI 檢查（`window_two_documents`、`window_content_without_value`）。
- 突變 14 → 17，新加 3 個：`item-op-weapon-held-as-given`、`item-op-new-drops-root`、`item-db-save-as-own-unchecked`。
  - `-weapon-read-from-root`、`-weapon-written-from-root` 的 find 跟著新程式換位置，判斷不變。
  - `-missing-not-refreshed` 的殺它案例改名。- 本機：突變 17／17 killed（主 checkout `build/evidence/v8-arch-gyo2-item-editor/s8/mutations-review.log`）。`GYO_TOOLS=item_editor;audio_editor;voxel_map_editor` 的 9 個測試全過（`gyo_item_editor_tests` 28 案 840 條），零警告。
- 主會話 12-13 判三件：
  1. E2 的大小寫轉 T3。本卡等 T3 的新 commit 再 merge，把那個錯誤換成 `InvalidReference` 並補測試。
  2. 未存變更時的提問不加。這件和 model_viewer 一起做，由主會話記在〈後續小事〉。「相同的根也清空」這次修：`item.content_root` 給目前的根（寫法不同也算，由 E2 判）時，資料庫不動。為此加了 `IsContentRoot`、測試，以及突變 `item-op-same-root-cleared`（計 18 條，本機 18／18 killed，`build/evidence/v8-arch-gyo2-item-editor/s8/mutations-same-root.log`）。
  3. Linux 重跑在排隊。
- **L1 run 49006170756（head `aa6283d86`）三平台失敗**：
  - 原因是 `os.boundary_guard` 擋下 `tests/item_editor/ReferenceTests.cpp:28` 的 `#if !defined(_WIN32)`（R2：平台巨集只在 OS 層）。
  - 這個巨集是 S8 寫進 DatabaseTests、S9 跟著搬過去的。S8 那次的 L1 被我取消，當時沒抓到。
  - 修法：拿掉巨集，`:` 那一例在各平台都只檢查「拒絕、`InvalidReference`」。
  - 教訓：推送前本機只跑了工具自己的測試。改成推送前跑完整的 `ctest -L "cpu|shader"`（這次本機 308 個全過）。
- **L1 run 49013624294（head `18428935e`）**：
  - 第一次跑，Linux、macOS 通過，Windows 失敗在 `ui.appearance`。
  - 失敗的是 `AppearanceTests.cpp:408` 的 `author.Until(...)`：作者的外觀檔被改寫後，測試在時限內等不到重新載入被套用。
  - 本卡沒有改 `engine/ui` 和檔案監看。最近 25 個失敗的 CI run 裡，只有這次掛在這個測試上。
  - 只重跑 Windows 那個失敗的 job 就通過，CI gate success。判為偶發，已轉主會話。
- **打包驗收 run 49013629738（head `18428935e`）**：toolchain、object_fps_pvp、object_connect 三平台的 job 全部 success（item_editor 的 `build/acceptance/item_editor/checks.json` 在 toolchain 的 job 裡跑）。
- **還沒做**：
  - Linux 完整重跑：主會話判等 E2 定案、T3 改完並 merge 之後再排。
  - 合併前核准頁重寫：等 E2 那次 merge 之後，連最後的程式一起看。

## 路徑部分暫停（12-13）

- 使用者決定 #501、#502 的路徑部分先停，不再等 T3 的 E2（HANDOFF `v8-arch-gyo2-1213-tools-interaction-research`，主會話轉）。
- 前提原話：「獨立的工具沒有Engine asset 管理的能力」。
- E2、`CaseMismatch`、內容根併進研究卡「工具與 Engine 的交互模式」。
- 停在 head `18428935e` 的程式（S7～S9 的路徑做法已實作，L1、打包通過）。路徑相關的程式不動。
- Linux 18 條突變、合併前核准頁重寫，等研究卡的結論。
- 用詞：工具這邊講「讀寫中間文件」，save／load 是遊戲那邊的詞。
- 主會話判（12-13）：
  - merge `origin/gyo2`（一般 merge，沒有衝突；本機 `ctest -L "cpu|shader"` 311 個全過）。
  - 用詞 (a)：宣告第 17 節、dev_log〈修訂 3〉以後的中文敘述，「開檔／存檔／另存」改寫成「讀中間文件／寫中間文件」。
  - 用詞 (b)：操作名 `item.save`、選單、程式註解這些介面上的詞，等研究卡。
  - 非路徑的突變不先跑。
- head `a8179b176`（merge gyo2 之後）：
  - L1 run 49057908686：三平台 success，CI gate success。
  - 打包 run 49057912294：toolchain、object_fps_pvp、object_connect 三平台全部 success。
  - 之後停下，等研究卡「工具與 Engine 的交互模式」的結論。

## 修訂 4：交互模式 A（12-13，宣告第 18 節）

- 使用者 12-13 選工具交互模式 A（HANDOFF `v8-arch-gyo2-1213-tools-mode-a-499-ea`），物品編輯器解除暫停（主會話轉）。
- 依據是研究卡 #511 `tools-interaction-research.zh-Hant.md` 第 7 節 #502 那一列：拿掉內容根，`weapon` 的引用改用 T3 修訂 6 的 IO 層相對化函式（不另寫）。
- 宣告修訂 4 寫在第 18 節，交主會話核對：
  - 突變 18 → 12（拿掉 6、改寫 2）。
  - 估時 7.5～9.5 h，卡片總計 42～55 h，上限 60 h 照舊。
- 程式等 T3 推出修訂 6 的 commit，merge 之後再動。
- 主會話 12-13 核對修訂 4，放行（在 A 已核准的範圍內）。
- 第 18.7 節由主會話判：操作名與選單照舊用 open／save；中文敘述照「讀寫中間文件」。

### S10-base、S10、S11（12-13）

- **S10-base**：一般 merge T3 修訂 6 兩次。
  - 第一次 `724de583e`，merge commit `5c5f1703f`。衝突只有 `plugins/imgui/CMakeLists.txt`：兩邊都加了 `imgui_stdlib`，取 T3 的版本；三個工具改成 `#include <misc/cpp/imgui_stdlib.h>`，和 model_viewer 一致。
  - 第二次是 T3 審查修正後的 head `c0aac5893`，merge commit `0fdfba957`，沒有衝突。
- **S10**：照第 18.2 節拿掉內容根。
  - 刪掉 `ContentPathOf`、`IsContentRoot`、`root_`、`item.content_root`、`--content` 與選單「Content root...」。操作表 19 → 18 個。
  - `References` 只剩 `AbsolutePath`，和 T3 同形。
  - `ItemDatabase` 持有文件的宿主路徑（`File()`）。
  - 讀 `weapon`：`RemoveDotSegments(<文件>/.. + "/" + 引用)`，絕對路徑或超過檔案系統根時拒絕。
  - 寫 `weapon`：`RelativeNativePath(武器, <文件>/..)`；算不出來回 `InvalidReference`，檔案不動。
  - 文件的資料夾照 T3 審查修正用 `<文件>/..`，不用 `Path::Parent`：文件放在根目錄時，讀和寫才一致（主會話 12-13 轉）。
  - core 改連 `GYO::OS`，不再連 `GYO::Asset`。
- **S11**：
  - 測試改成宿主路徑。
  - 新增：
    - 引用從文件的資料夾讀；
    - 絕對引用和超過根的引用被拒；
    - 內容根外的引用照讀，標成找不到；
    - 另一個磁碟寫入被拒（只在 Windows，執行時判斷，不寫巨集）；
    - 操作入口把 `.`、`..` 去掉；
    - `AbsolutePath`。
  - `ReferenceTests.cpp` 刪掉。
  - CLI 拿掉 `--content`。同一個武器檔用絕對路徑或相對路徑給，只算一次（`set_weapon_again`）。視窗多給 `--content` 被拒。
  - 打包驗收 `checks.json` 拿掉 `--content`。

**突變 18 → 16**（宣告第 18.5 節原估 12，實際 16，理由如下）：

- **拿掉 5 個**（判斷隨內容根拿掉）：`item-db-outside-root-accepted`、`-host-name-accepted`、`-missing-not-joined`、`item-op-new-drops-root`、`item-op-same-root-cleared`。
- **改寫 2 個並改名**：`-weapon-read-from-root` → `-weapon-read-from-cwd`，`-weapon-written-from-root` → `-weapon-written-as-host`。
- **保留 `item-op-weapon-held-as-given`**（宣告原列為拿掉）：`item.set` 仍然把宿主路徑轉成 `AbsolutePath`，「沒有轉」仍是一個獨立的錯判。
- **新加 3 個**，對齊 T3 在 model_viewer 對同一組判斷的突變（`tools-model-absolute-reference-taken`、`tools-model-given-not-absolute`），加上 T3 沒有的超過根：
  - `item-db-absolute-reference-taken`
  - `item-db-above-root-taken`
  - `item-ref-given-not-absolute`
- **find 換位置的 3 個**：`-missing-weapon-refused`、`-save-as-own-unchecked`、`-missing-not-refreshed`（換 case 名）。
- **缺口**：「算不出相對路徑時寫入被拒」只在 Windows 有測試，POSIX 殺不掉突變，所以不加突變（宣告第 18.5 節）。
- `-weapon-read-from-cwd` 第一次跑是 `wrong_failure`：`./../weapons/x/../w.json` 不接資料夾時，`..` 會超過根，改由 `REQUIRE(opened)` 失敗。把 expect 改成那一條，重跑 killed。

**改判定的檢證**（拿掉 5 個內容根突變；工具讀時拒絕的寫法改成照收）：

1. **守著的性質**：
   - 工具不收內容根外的檔，也不收不是內容路徑的名字（`:`、主機特有的名字）。
   - 武器檔在不在，接上內容根再看。
   - 同一個根不清空資料庫。
   - `new` 保留內容根。
2. **放寬的地方**：
   - 工具讀寫內容根外的文件與武器。
   - 讀時收含 `:`、`\`、控制字元的引用，以及 `..` 超過內容根（但不超過檔案系統根）的引用。
3. **收緊的地方**：
   - 引用超過檔案系統的根時拒絕。原本由內容根先擋，效果相同。
   - 寫入時，算不出相對路徑就拒絕。
4. **放寬的性質由誰繼續守**：
   - 引用合不合法、有沒有走出內容根，由 AssetBuilder 讀中間文件時用 Engine 的 `ResolveReferencePath` 判（研究卡第 6.1 節「判斷的歸屬」）。`tests/common/asset/mutations.json` 的 `ar-ref-above-root`、`ar-ref-absolute`、`ar-ref-parent-directory`、`ar-ref-dotdot`、`as-path-backslash` 在 merge 後的樹裡都還在。
   - AssetBuilder 讀 `gyo.item_db` 的那一段（AB-items）還沒開工；在那之前，這個性質只由 Engine 的函式守，沒有物品文件的端到端測試。
   - 「同一個根不清空」「new 保留根」沒有內容根以後就不存在，不需要別處守。
5. **證據**：本機 16／16 killed，在 `build/evidence/v8-arch-gyo2-item-editor/s11/mutations.log`（15 killed、1 wrong_failure）與 `mutations-read-from-cwd.log`（改 expect 後 killed）。

### 驗證（本機，Intel macOS，`build/target/_build/item-editor`，gui 變體）

- `gyo_item_editor_tests`：29 案 801 條。
- `gyo_item_editor.gui`：4 案 62 條。
- `gyo_item_editor.cli`：通過。
- 編譯沒有警告。
- 推送前的完整 `ctest -L "cpu|shader"`：311／311 通過。

### S12（12-13）：merge gyo2 與 T3、審查修正

- **merge origin/gyo2**（主會話判 A；`affbaef85`）：
  - 衝突 `config/tools.csv`：兩邊的工具都留下。
  - 衝突 `tools/audio_editor/src/gui/EditorWindow.cpp`：#508 改寫了 audio_editor，已不用 `InputString`，取 gyo2 的版本。
  - merge 後完整 ctest 311／311 通過。
- **merge T3 的新 head `47771167b`**（T3 也 merge 了 gyo2；`ce4586591`）：
  - `config/tools.csv` 照 T3 的解法：voxel_map_editor、audio_editor（gyo2 的說明）、model_viewer、asset_builder，item_editor 接在最後。這樣 #501 先合之後，這裡不會再衝突。
  - audio_editor 還原成 gyo2 的位元組。過時的那句註解，主會話已記進〈後續小事〉。
- **兩份審查**（設計審查與純淨 Code Review，都是 Opus／high，範圍 `0fdfba957..f0257c1ef`）：修正與不改的理由在宣告第 18.8 節。
- **突變 16 → 18**：
  - 加 `item-db-save-as-own-by-text`、`item-db-save-as-written-from-old-file`。
  - 改 `-weapon-read-from-cwd` 與 `-absolute-reference-taken` 的 expect，`-save-as-own-unchecked` 的 find 換位置。
  - 本機 18／18 killed，證據在 `build/evidence/v8-arch-gyo2-item-editor/s12/mutations.log`。
- **轉主會話**：和 T3、Engine 共有的五件（第 18.8 節「不改的」前四點與設計 12）。
- 推送前的完整 `ctest -L "cpu|shader"`（含兩次 merge 與審查修正）：311／311 通過。
- `f514e749c`：L1 run 49078388958（手動 dispatch）三平台都過；打包 run 49078391668 全部成功。

## 修訂 5：路徑換算收進 Engine IO（12-13，宣告第 19 節）

- 使用者 12-13 定：路徑換算收進 Engine IO（HANDOFF `v8-arch-gyo2-1213-tools-path-helpers-engine-io`，原話「照建議」），由 T3 修訂 7 做。
- 主會話對第 18.8 節轉交的 4 件判定：
  - 絕對路徑的判斷改成和平台無關；
  - 壞的引用不擋開檔；
  - 不做 `HostPath`；
  - 不補副檔名檢查。
- Linux 完整重跑照主會話的安排延到修訂 5 之後，排在 T3 後面。
- 宣告修訂 5 寫在第 19 節，交主會話核對。
  - 估時 7.5～10.5 h。卡片總計 49.5～65.5 h，上半估計超過 60 h 的上限，一起交判。
- 程式等 T3 推出修訂 7 的 commit，merge 之後再動。
- 主會話 12-13 核對修訂 5，放行（宣告第 19.5 節）：
  - Engine IO 的三個函式是 `AbsoluteNativePath`、`NativeReferenceTo`、`ResolveNativeReference`；
  - IE-8 只放寬引用這一層；
  - 卡片總計上限提高到 70 h（主會話判）。
- #514（container_run 的資源參數）、#513、#511 已合進 gyo2，下次 merge 時一起帶進來。
- Linux 用 `start` 的參數跑，資源上限是 seed 4 CPU／8 GiB、3 段、每段 2 CPU／4 GiB。

## S13～S15：路徑換算交給 Engine IO，壞的引用照開（2026-12-13）

- **merge**：T3 的 `65c4e5fda`（Engine IO 的三個函式），以及 origin/gyo2（#511、#513、#514）。沒有衝突。
- **S13：路徑換算交給 Engine IO**
  - 刪掉 `References.hpp/.cpp`。
  - 作者給的檔案經 `AbsoluteNativePath`，在 Operations 裡叫 `HostPath`，失敗回 InvalidReference。
  - 讀 weapon 用 `ResolveNativeReference(文件, 引用)`，寫 weapon 用 `NativeReferenceTo(目標, 文件)`。
  - 工具裡的 `FolderOf` 和 `IsAbsolutePath` 都拿掉了。
- **S14：壞的引用照開（IE-8）**
  - 每一步的狀態改成 `State{records, broken}`，`broken` 記紀錄 id 和原因，跟著 undo 走。
  - `BrokenReferences()` 列出壞引用（id、原文、原因）。`MissingFiles` 不列壞引用。
  - 存檔照原文寫回。`WeaponReference` 改成收紀錄 id。
  - `item.set` 設過 weapon 就清掉標記，新值和原文同一字串也算（宣告 19.6）。
  - 複製紀錄時帶走標記，刪除紀錄時拿掉。
  - 視窗：紀錄列表標「(broken reference)」，Weapon 欄紅字顯示原因，對話框不從壞路徑開始。
  - `info`：文字列出「broken reference」，資料加 `broken_references` 陣列。
  - 格式錯誤照舊讓開檔失敗。
- **S15：測試與突變**
  - 讀引用的測試改寫。新增一個 IE-8 測試：絕對路徑、`C:/`、超過根；寫回；undo；複製；刪除；選回同一字串。
  - `info` 的測試補上壞引用。
  - 拿掉 `AbsolutePath` 的測試，那部分由 Engine 自己測。
  - 突變 18 → 20：
    - 拿掉 absolute-reference-taken、above-root-taken、item-ref-given-not-absolute；
    - 改 read-from-cwd 的 find、cases、expect；
    - 新增 broken-refuses-open、broken-written-relative、broken-kept-after-set、broken-not-undone、broken-repaired-only-if-changed。
- **本機驗證**
  - item_editor 三項測試都過。
  - 突變 20/20 killed：`s15/mutations.log` 19/20 之後，修正 read-from-cwd 的 cases 和 expect，單獨重跑記在 `s15/mutations-read-from-cwd.log`。
  - 完整 `ctest -L "cpu|shader"`：311/311 通過（`s15/ctest.log`），沒有碰到主會話提過的負載逾時。
- **途中的狀況**
  - 第一次背景跑突變時，我中途改了 `ItemDatabase.cpp`，只好中止。
  - 中止後 `Operations.cpp` 留下一個突變（`if (false) {`），已改回原行，並逐條核對每條突變的 find 都只出現一次。
  - 之後的突變都在原始碼不動的情況下跑完。
- **規則對照**
  - 「突變執行中不動原始碼」沒有寫成規則，這次是我自己抓到的。
  - 原因是 runner 會原地改檔再還原；被中止時，就會留下突變。

## S16：兩份審查與修正（2026-12-13）

- **merge**：T3 的 `18d6b2dd4`（引用裡任何位置的 `\` 都無效），沒有衝突。補一個含 `\` 引用的測試（`a0efee1c4`）。
- **審查**：設計審查和純淨審查都用 Opus/high。Fable 停用中，所以純淨審查和實作者同模型。處置見宣告第 19.7 節。
- **主要修正**：
  - 壞的標記改放進紀錄本身（`ItemFields::brokenWeapon`），拿掉每一步狀態裡的 id 對照表。
  - 另存到別處時，壞引用從新位置會指到某個檔，就拒絕。
  - 只有 InvalidPath、PathEscapesRoot 算壞引用，其他錯誤讓開檔失敗。
  - `inspect` 標出壞引用。
  - 新加的判定原稱 IE-8，和第 8 節既有的 IE-8 重號，改稱 IE-11。前面各節照當時的寫法留著。
- **新測試**：
  - 壞引用跟著紀錄走過每一步：改名、插入元素、移動、刪除、undo、同 id 再加、設成 null、同字串修好時的 `Unsaved`、undo、redo。
  - 另存到別處。
  - `inspect` 和 `roundtrip` 遇到壞引用。
  - `item.open` 給空路徑。
  - CLI 的 `info_broken`。
  - GUI 開含壞引用的文件。
- **本機驗證**
  - 突變 21/21 killed（`s16/mutations.log`）。
  - 完整 `ctest -L "cpu|shader"` 311/311 通過（`s16/ctest.log`）。
- **沒有驗證的**：開檔時文件路徑本身出錯（不是 InvalidPath、PathEscapesRoot），本機觸發不了，沒有測試也沒有突變。
- **L1 run 49104143370（`c09307d51`）三個平台都失敗，都不是物品編輯器的問題**：
  - macOS：T3 的 `Viewer.cpp:33` 有沒用到的函式 `PathsOf`。
  - Windows：T3 的 `Commands.cpp` 有 C4457（區域變數遮住參數）。
  - Linux：apt 從 `packages.microsoft.com` 拿到 403。
  - 打包（run 49104137657）成功。
- **merge T3 的 `84c8ffc58`**：兩個警告已在 T3 那邊修好，沒有衝突，也沒有改到 engine 和 tests/common。
  - 完整 ctest：309/311。逾時的是 `gyo_os_tests`、`os.wake_fallback`（60 秒）。
  - 單獨重跑仍然逾時。當時負載平均 300～425，其他會話正在建置。
  - 從 `c09307d51` 起 engine 和 OS 的程式都沒改，那時是 311/311。
  - 主會話說過，這兩個在高負載下會逾時。照它的指示記在這裡，交給 L1 判斷（`s16/ctest-after-t3*.log`）。
- **L1 run 49114278890（`2acb35016`）**：windows-x64、linux-x64、macos-arm64 都成功，`gyo_os_tests` 和 `os.wake_fallback` 也都通過。本機的逾時是負載造成的。
- **打包 run 49114283833**：toolchain、object_connect、object_fps_pvp 在三個平台都成功，CI validation 也成功。

## Linux 完整重跑、跟上 gyo2、核准頁（2026-12-16）

- **Linux 完整重跑**：
  - 設定：`container_run.py`，名稱 `item-editor-rev5`，head `4416a6459`，`--scope changed-files`，base `354a4ed1c`。
  - 資源：seed 4 CPU／8 GiB、並行 4；3 段，每段 2 CPU／4 GiB。
  - 開跑前看過，主機上沒有其他 seed。
  - 時間：seed 12-13 15:59Z～16:24Z，tree 14.1 GiB，volume 剩 85.9 GiB；三段 16:24Z 開始。
  - `collect`：**VALID；執行 80 條，killed 79、survived 1、wrong_failure 0、stale 0；另有 5 條 skipped（只在 Windows 跑）。**
  - 存活的是 `io-within-trailing-kept`：
    - 原因是環境。殺它的測試要拿掉資料夾的權限，分段容器以 root 跑，權限擋不住。T3 那次也一樣。
    - 本卡沒有動這段程式。
    - 本機用非 root（uid 501）重跑同一條：1/1 killed（`item-editor-rev5/within-trailing-local.log`）。
  - x11：物品編輯器的 GUI 測試用 `DescribeEditor(file, false)` 建，不開視窗。
  - `clean`：三個容器、三個 volume 都刪了，確認主機上沒有 `item-editor-rev5` 的殘留。
- **跟上 gyo2**：
  - 一般 merge origin/gyo2 的 `42be5a1eb`（`fa220100c`），沒有衝突。帶進 25 個檔，主要是 SDL plugin，item_editor 沒有改。
  - 本機完整 ctest：311/311（`s16/ctest-after-gyo2.log`）。
- **核准頁重寫**：`item-editor-merge-approval.zh-Hant.md`。
  - 「沒有驗證的」寫進三條：開檔時文件路徑本身出錯、GUI 的標示文字、只在 Windows 跑的測試。
- **規則對照**：
  - 「靠權限的測試在 root 容器裡殺不到」：主會話先提醒過，〈後續小事〉`2758a02f5` 也有記，這次照做。
- **跟上 gyo2 之後的 CI**：
  - L1 run 49712362912（`a04db5b5e`）：三個平台都成功。
  - 打包 run 49712368413：成功。
- **殘留核對**：
  - 和 origin/gyo2（`337f0a491`）比，gyo2 多出的只有兩份 docs（HANDOFF、batch plan），沒有程式，PR 可以合併（MERGEABLE）。
  - 本卡沒有留下未提交的檔。主機上沒有 `item-editor-rev5` 的容器和 volume。

