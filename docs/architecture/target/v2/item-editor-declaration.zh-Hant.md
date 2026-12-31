<!-- batch: old-architecture-target-v2 -->
# 事前宣告：物品編輯器（`v8-arch-gyo2-item-editor`）

任務卡（物品編輯器，工具線）2026-12-12。作者 Opus 5.5／high。只寫宣告；**動工前核准**由使用者在主會話說，核准前不實作。

**修訂 3（2026-12-13，上段；待動工前核准）**：路徑全交 Engine，工具不留自己的路徑演算法（HANDOFF `v8-arch-gyo2-1213-tools-use-content-path`、`-1213-tools-paths-engine-only`、`-1213-t3-rev5-e1-e2`；第 17 節）。內容根由外面給（`--content`、資料夾對話框），讀用 `ResolveReferencePath`、寫用 E1 `ReferencePathTo`、開檔用 `JoinContentRoot`、宿主路徑只經 E2 `NativePathWithin`＋`IsRelativeContentPath` 進來（E1、E2 在 T3 `497fc559a`）。**第 17 節取代**第 16.2、16.4、16.6 節的路徑部分與第 16.10 節 F-10。基礎 E1、E2 在 #501，#502 在 #501 之後合併。

**修訂 2（2026-12-12，上段）**：使用者定「和model_viewer的實現一樣。讓這個編輯器自己做一個中間文檔，匯入交給AssetsBuilder」（HANDOFF `v8-arch-gyo2-1212-502-item-editor-intermediate-doc`）。編輯器不讀寫遊戲的 `item.json`／`items.json`、不碰 catalog，只輸出自己的中間文件 `gyo.item_db`；轉成遊戲資料由 AssetBuilder（未開卡）做。**第 16 節取代**第 3.2、4、7～9 節與第 13 節 Q1′ 的 catalog、Q2、第 15 節 F-6；其他節照舊。動工前核准失效，修訂 2 再交核准。

**使用者原話**（2026-12-10，HANDOFF `v8-arch-gyo2-1210-473-item-names-and-item-editor`）：「照提案用（先這樣，後續我會加一個物品編輯器來改（要等物品資訊資料化完成））」。開卡：2026-12-12「4張卡開了」（`-1212-open-four-followup-cards` (4)）。

**範圍的決定**（2026-12-12，使用者本人，本卡會話；修訂 1）：「首先，你要改的是整個物品的信息，包括文字，視覺表現，數值。而不是單一只改名字，你就是把item的文檔當成數據庫，你則是數據庫編輯器。」前一則：「有一個研究卡做過物品資訊資料化，你要處理的就是去編輯哪個資料」。→ 編的是研究 #471 Q3 A′ 定的整份物品紀錄（規則、文字、視覺表現合在一份 `item.json`；研究頁 `research/ingame-info-display-research.zh-Hant.md` 第 4.1 節、Q3），不是只改名字。初版的 Q1 推薦 A（只改顯示欄位）作廢；比過的 A／B／C 見第 13 節。卡片初版讀錯的原因：只看了 HANDOFF 的「改名」一句，沒先讀研究頁 Q3 的使用者補充（「如果item Edit改了這個檔案，整個hash重算」）。

**依據**：上面兩列 HANDOFF；`-1211-tool-shell-command-layer`、`-1211-imgui-tool-window`、`-1211-scene-editor-added`、`-1212-tools-t3-start`；工具移植宣告 `tools-port-declaration.zh-Hant.md`（P6、P13、P14、第 5.3 節、第 6 節、Q3＝A）；研究頁 `research/tool-ops-mcp-research.zh-Hant.md`（第 0、5.3、7 節與兩次修訂）；焦點卡宣告 `focus-card-declaration.zh-Hant.md`（`item.json` v4）。基底 `origin/gyo2` `ce40457c0`；shell 讀 PR #497 head `eee751276`（draft、等合併前核准）。

**用詞**：「**卡片判**」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可推翻。〔知〕＝一般知識、這次沒用本機原始碼查證。

---

## 0. 現況

（本節是這張卡的持續記錄；每步開始、里程碑、停下時更新。）

| 步 | 狀態 | 備註 |
|---|---|---|
| 宣告 | 修訂 2（第 16 節）。**2026-12-12 動工前核准**（使用者本人，side chat 轉主會話，HANDOFF `v8-arch-gyo2-1212-approve-502-rev2-start`；第 16.9 節）；修訂 1 的核准已失效 | 12-12 照主會話追加的 brief 加第 15 節「待開卡清單」；12-12 使用者定範圍＝整份物品紀錄（修訂 1，第 3 節）；12-12 使用者定 Q1′＝A（能新增、刪除紀錄）、Q2＝A（對齊測試連遊戲的讀法）；沒有待定的題（估 35～47 h，超過 62 h 停）。**2026-12-12 動工前核准**（使用者本人，本卡會話，原話「核准動工」；基底 `f1472aded` 之後的 `075adcbdc`） |
| S1 | 完成（12-12） | `ItemRecord`（欄位表、限制、讀寫）、`ItemDatabase`（開、改、清單加刪排序、undo、整批檢查、只寫改過的檔）；單元測試 25 案；dev_log `2026_12_12_gyo2_item_editor` |
| S1′ | catalog 以外完成（12-12） | `AddItem`（複製一筆或最小的一筆）、`RemoveItem`、存檔時寫新檔與 `items.json`、刪檔；undo 改成整個狀態的快照（memento）。catalog 部分不做，等使用者回覆：12-12 Q-T3 定 D1「工具不寫 catalog，只有 AssetBuilder 碰」（HANDOFF `v8-arch-gyo2-1212-t3-tools-no-catalog-d1`），和本卡 Q1′＝A 的 catalog 一行衝突，主會話已交使用者確認本卡是否照 D1。刪除不列引用者（卡片判，F-7） |
| S2 | 完成（12-12） | 讀回測試 `gyo_item_editor.alignment`（只在選了 `object_fps_pvp` 時建，連 `object_fps_pvp_logic`）6 案；5 個出貨檔用工具重排一次，遊戲的 `ParseItem`／`ParseItemLook` 前後 `==`（證據 `build/evidence/v8-arch-gyo2-item-editor/reformat.log`） |
| S3 | 等的 #497 已合併（主會話 12-12 通知） | 12-12 S2 做完時 #497 仍是 draft（OPEN），照第 9 節停下過 |
| 修訂 2 | 核准（12-12，第 16.9 節）；S1″ 起動工 |
| S3～S6 | 完成（12-12） | 合併前核准頁 `item-editor-merge-approval.zh-Hant.md`；L1、打包、Linux 完整重跑都過 |
| 修訂 3 | 12-13 主會話判可以；S7-base、S7、S8 完成（12-13） | merge `497fc559a`（`196a16271`）；路徑改用 Engine、`InputString` 換 `imgui_stdlib`；本機測試全過、突變 14／14 killed（dev_log〈S7-base、S7、S8〉）。S9：兩份審查修正、L1、打包完成（head `18428935e`，突變 18 條）。**12-13 使用者決定路徑部分先停**（HANDOFF `v8-arch-gyo2-1213-tools-interaction-research`）：E2、`CaseMismatch`、內容根併進研究卡「工具與 Engine 的交互模式」；Linux 完整重跑、合併前核准頁重寫等研究卡的結論 |
| 修訂 4 | **12-13 主會話核對放行**（`866e40cec`，在 A 已核准的範圍內）；S10-base、S10、S11、S12 的審查修正完成（12-13，`f514e749c`，L1 與打包都過）；Linux 完整重跑與核准頁重寫等修訂 5 | 12-13 使用者選工具交互模式 A（HANDOFF `v8-arch-gyo2-1213-tools-mode-a-499-ea`），解除暫停：拿掉內容根，`weapon` 引用改用 T3 修訂 6 的 IO 層相對化函式 |
| 修訂 5 | **12-13 主會話核對放行**（`db7ad23f3`；上限提高到 70 h）；程式等 T3 修訂 7 的 commit | 12-13 使用者定路徑換算收進 Engine IO（HANDOFF `v8-arch-gyo2-1213-tools-path-helpers-engine-io`，原話「照建議」）；壞的引用不擋開檔 |
| S1″ | 完成（12-12） | 中間文件 `gyo.item_db` 的讀寫與檢查（`ItemDocument`）、欄位表改寫（`ItemRecord`）、相對路徑（`References`，照 T3）、`ItemDatabase` 改成一份文件（undo 沿用、新增複製移動刪除紀錄、引用不在的標示、存檔前比對磁碟、另存）；v4 的讀寫、多檔存檔、讀遊戲的表全部拿掉。L1 第二次的兩個警告照修法寫進新程式（不再有遮住參數的變數、範圍 for 不接暫時物件） |
| S2″ | 完成（12-12） | 測試 19 案、550 條（`DocumentTests`、`DatabaseTests`）；fixture 換成出貨 5 筆改寫的中間文件；對齊 target 與複製的遊戲資料拿掉；出貨的 5 個 `item.json` 還原成 `origin/gyo2` 的位元組；IE-6′ 證據 `build/evidence/v8-arch-gyo2-item-editor/ie6/`（5 筆 `ParseItem`／`ParseItemLook` 與 `ParseItemList` 都 `==`） | 主會話轉使用者決定：輸出改成中間文件（第 16 節）。S1、S2 的程式停在 `eda3cbb8e`，不再提交程式；留與丟見第 16.5 節。L1 第二次（run 48950857043）linux、windows 各一個新警告（都在要丟或改寫的程式裡，第 16.5 節末列），測試三平台都過、macos 綠 |

---

## 1. 先用例子講

物品的 `item.json` 是一種「資料庫」：一種物品一筆紀錄，欄位有規則（能放哪些格、一疊幾個、彈藥口徑、容器的格、地上的大小）、文字（名字、說明）、視覺表現（顏色）。物品編輯器就是這個資料庫的編輯器。

- **改名**：使用者想把「釘」改成「釘弾」。開物品編輯器 → 選內容資料夾 `assets/object_fps_pvp` → 左邊清單選「nail_ammo　釘」→ 右邊把名稱改成「釘弾」→ Ctrl+S。
- **改數值**：把釘子一疊從 60 改成 90、地上的盒子放大一點、背包多兩格——同一個檢視器裡改 `stack`、`ground.size`、`container`。
- **擋錯**：給彈藥拿掉 `stack`（遊戲規定彈藥一定能疊，`ItemDefinition.cpp:99`）、名字留空、顏色超過 1——存不了，說出哪個物品哪個欄位、為什麼。
- **不開視窗**：`gyo_item_editor set --content assets/object_fps_pvp --id nail_ammo --field stack --value 90`（命令層 shell 的操作；之後接 MCP 也是同一個操作）。

現在沒有編輯器時，這些都要手改 JSON：要知道檔在哪、別碰壞旁邊的欄位，存了、開遊戲才知道讀不讀得進。

注意：規則與文字在遊戲的規則 digest 裡（`games/object_fps_pvp/src/world/ContentHash.cpp:69`），研究 Q3 A′ 的使用者原話是「如果item Edit改了這個檔案，整個hash重算」。改了之後 Client 與 Match 要出同一份資料，否則進場時內容比對會擋——這是遊戲既有的行為，編輯器不改它，README 寫一句。視覺表現（`look.color`）不進 digest。

---

## 2. 前提

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 物品編輯器＝物品資料庫（`item.json`）的編輯器：整份紀錄的文字、視覺表現、數值都能改，不是只改名字 | 使用者 12-12（本卡會話，修訂 1）；12-10 的原話是起點 | 範圍（第 3 節） |
| P1b | 物品是種類的資料庫，一種一份紀錄；規則、文字、視覺表現合在一份檔；規則與文字進 digest、視覺表現不進 | 使用者 12-09（研究 #471 Q3 A′） | 第 3 節的欄位分類 |
| P2 | 前置：物品資訊資料化（#473）已合併 `5c2293bbd`（2026-12-11） | 主會話 brief | 讀的格式＝`item.json` v4 |
| P3 | Engine 不承擔工具職能；工具經資料契約交接，自己持有知識＋對齊測試，可隨時更換 | 使用者（AGENTS §1.7、§1.8；記憶 `engine-not-tool-duties`；工具宣告 P6） | 第 4 節、Q2 |
| P4 | 工具之間可以共用函式庫；GUI 外殼＝`plugins/imgui_tool_window`（`GYO::ImguiToolWindow`） | 使用者 12-11（`-1211-tool-shell-command-layer` (a)、`-1211-imgui-tool-window`） | 第 6.2 節 |
| P5 | 命令層＝Engine 選用 Module `shell`（`engine/modules/shell`）；每個操作登記一次，鍵盤、CLI、測試、之後的 MCP 都經它 | 使用者 12-11（同上 (c)(d)(e)） | 第 6.3 節、第 7 節 S3 |
| P6 | 新工具 release、三平台打包（工具宣告 Q3＝A `-tools-port-q3-release-all`） | 使用者 12-04 | 第 7 節 S5 |
| P7 | 工具的操作照 master 的工具與 Goxel 的習慣 | 主會話 brief；記憶 `goxel-reference` | 第 6.5 節 |
| P8 | `item.json` 的格式 owner 是遊戲 `object_fps_pvp`（讀法 `sim::ParseItem`／`ParseItemLook`／`ParseItemList`，`games/object_fps_pvp/src/sim/ItemDefinition.cpp`） | 焦點卡 #473、I1 宣告 | 第 4 節 |

---

## 3. 範圍

### 3.1 `item.json` v4 的欄位與這張卡的處理（使用者 12-12 定：整份紀錄）

`item.json` v4 的成員（`ItemDefinition.cpp:26`，`OnlyMembers` 的清單），照研究 Q3 A′ 的三層：

| 層 | 欄位 | 進 digest | 這張卡 | 限制（工具自己檢查，和遊戲的讀法對齊） |
|---|---|---|---|---|
| 文字 | `name.text` | 是 | **改** | 1～128 位元組 |
| 文字 | `description`（`line`＋`text`，選用） | 是 | **改**：加、改、拿掉 | `text` 1～1024 位元組；加的時候 `line` 取 `item.<id>.description`（L-2）；同一 line id 不能有兩種文字（`LineWithTwoTexts`） |
| 視覺表現 | `look.color`（選用） | 否 | **改**：設、拿掉（拿掉＝中灰） | 三個 0～1 |
| 規則 | `slots` | 是 | **改**：加、刪、排序 | 至少一個；每個 1～32 位元組 |
| 規則 | `weapon`（選用） | 是 | **改**：從 `weapons/weapons.json` 列的武器選、或拿掉 | 內容裡的路徑；不能和 `stack` 同時有 |
| 規則 | `stack`（選用） | 是 | **改**：設、拿掉 | 1～2³²−1；`ammo` 要有它；`weapon`、`container` 不能有它 |
| 規則 | `ammo.caliber`（選用） | 是 | **改**：設、拿掉 | 1～32 位元組；要有 `stack` |
| 規則 | `container`（選用） | 是 | **改**：加、刪、改每格的 `name`、`kind`、排序 | 至少一格；每格 1～32 位元組；格名不重複；不能有 `stack` |
| 規則 | `ground.size` | 是 | **改** | 三個正數 |
| 鍵 | `id` | 是 | **只讀** | 跨版本穩定，存檔與清單用它（`ItemDefinition.hpp:15`）；改 id＝另一種物品（見 Q1′） |
| 鍵 | `name.line`、`description.line` | 是 | **只讀** | line id 是翻譯表的鍵（`ItemDefinition.hpp:16-17`），改它等於換一條文字 |
| — | `version` | — | **只讀** | 不是 4 就不開那個檔，說出版本 |

- 物品清單照 `items/items.json`（version 1）的順序。新增、刪除紀錄見 Q1′。
- **欄位表**（卡片判）：每個可改欄位一列（路徑、型別、限制、跨欄位的條件），檢查、CLI、視窗都照這張表。研究頁第 4.1、4.5 節列的「之後」欄位（重量、價值、標籤、效果、稀有度顏色、圖示）等遊戲把 `item.json` 升版後，編輯器加列就能編；不在這張卡做，因為格式還沒有（第 9 節停止條件最後一點）。
- **槽的種類**（`slots`、`container[].kind`）：輸入框＋從內容裡已用過的種類提示（各物品的 `slots` 與 `container`）。不讀角色檔的 `equipment_slots`（卡片判：多讀一種檔，換到的只是提示多幾個）。
- 武器本身的數值在 `weapons/<w>/weapon.json`（v2）。這張卡只改物品指向哪把武器，不開、不改武器檔（第 15 節 F-2）。
- 不碰 `ui/lines.json`（介面的字，研究第 4.1 節：屬於動作、不屬於物品）與商人檔（第 10 節第 163 列）。

### 3.2 規則欄位的檢查放哪

> **修訂 2**：本節由第 16 節取代（輸出改成中間文件）。下文是修訂 1 的紀錄。

整份紀錄都能改，就得在存之前擋住遊戲會拒的組合（例：彈藥沒有 `stack`）。三種做法：

| | 做法 | 取捨 |
|---|---|---|
| **採用（卡片判）** | 工具自己持有 v4 的每欄限制與跨欄位條件（欄位表），存前檢查；Q2＝A 的讀回測試用遊戲的 `ParseItem` 確認兩邊一致 | 編輯當下就說出錯在哪；兩份規則靠讀回測試抓漂移（遊戲改了讀法、工具沒跟上，測試紅） |
| 不採用 | 工具不檢查，存了由遊戲讀時判 | 錯的檔會寫出去，開遊戲才知道；違反「工具交出的資料要對」 |
| 不能 | 工具呼叫遊戲的 `ParseItem` | 工具會連結遊戲，AGENTS §1.7 不允許 |

所以 Q2 的 A 在這個範圍下是**必要的**：只用複製的 fixture（B），遊戲改了一條規則時沒有任何測試會紅（第 4.3 節）。

---

## 4. 經資料契約交接（P3）

> **修訂 2**：本節由第 16 節取代（輸出改成中間文件）。下文是修訂 1 的紀錄。

### 4.1 工具持有什麼知識

持有 `item.json` v4 整份紀錄的知識：檔案清單（`items.json`、`weapons/weapons.json` 的形）、每個欄位的形與限制、跨欄位的條件、line id 的慣例（第 3.1 節的欄位表）。v4 以外的成員（未來的版本才有的）不會出現：不是 v4 的檔不開。不連結遊戲的程式（AGENTS §1.7）；`tools/item_editor/project.json` 的 `requires_games` 留空——遊戲刪掉，工具照樣建得起來、它自己的測試照樣過（AGENTS §1.8）。

### 4.2 讀與寫

- **讀**：`json` Module 的 `Parse`。
- **寫（卡片判）**：用 `json` Module 的 `Writer` 重寫整個檔，**頂層成員照原順序**（新加的成員照 v4 的欄位順序插在該在的位置）；改過的值寫新值，沒改的成員用 `WriteValue` 原樣寫回（數字照原文字，`Writer.hpp:101`、`:126`）——例：武器的 `cooldown_seconds` 一類的長小數不會因為讀寫一次就變形（Godot `MissingResource` 的想法：沒動的照原樣）。排版是工具的知識：一個頂層成員一行、巢狀值單行、`container` 一格一行。
  - 比過的：只替換那個字串在原文中的位置（diff 最小、保留手排的版面）。`json` Module 的 `Value` 不帶原文位置，要工具自己再掃一次 token，容易錯；而且之後加欄位（例：加 `description`）還是得插入新文字。不採用。
  - 後果：第一次存會改排版。**本卡在同一 PR 用工具把 5 個出貨的 `item.json` 重排一次**，內容不變（遊戲的 `ParseItem`／`ParseItemLook` 前後相等，第 8 節 IE-6），之後改一個欄位的 diff 只有一行。不加「出貨檔必須是工具排版」的檢查（手改仍可以，下一次工具存時再重排）。
- **只寫改過的檔**；寫入照工具既有的原子寫法（`engine/io`，audio_editor `FileAccess` 的同一做法）。

### 4.3 對齊測試（Q2，推薦 A；在修訂 1 的範圍下是必要的，第 3.2 節）

| | A（推薦）：工具測試＋**有遊戲時**的讀回測試 | B：照 T3 只用複製的 fixture |
|---|---|---|
| 工具自己的測試 | fixture **複製**到 `tests/item_editor/fixtures/`（註明來源與 commit），讀→改→寫→讀 | 同左 |
| 遊戲的讀法 | `tests/item_editor/` 加一個 target，**只在 `object_fps_pvp` 被選進建置時**才建（`GYO_ACTIVE_GAMES`，`build/cmake/GyoBuild.cmake:95-118`：工具的測試在遊戲之後加入）；它連結 `object_fps_pvp_logic`，拿出貨的 5 個檔：工具讀→逐一改每個可改欄位（文字、顏色、規則）→寫→遊戲的 `ParseItem`／`ParseItemLook`／`LineWithTwoTexts` 讀回，改的欄位等於工具寫的、沒改的等於原檔讀出的；另外把工具判「不能存」的每一種組合強行寫出，遊戲也必須拒（兩邊的規則一致，第 3.2 節） | 沒有；格式改版由改遊戲讀法的卡在同一變更更新工具與 fixture（工具宣告第 5.3 節的分工） |
| 遊戲改了讀法（例：升 v5、加必填成員） | 讀回測試紅 | 抓不到（工具宣告第 5.3 節自己寫了：「對齊測試只抓得到 fixture 沒更新，抓不到遊戲改了讀法」） |
| 遊戲刪掉 | 讀回 target 不建，工具與它的其他測試照樣過 | 同左 |
| 和 AGENTS §1.7 | 工具本身不連遊戲；只有對齊測試連——它就是 P3 說的「對齊測試」。**新先例**：工具的測試第一次連結遊戲的函式庫 | 不碰 |

- T3 用 B 是因為遊戲讀 `gyo.anim_events` 的程式寫在 `ClientWorld.cpp` 裡、不是可呼叫的函式（工具宣告第 5.3 節）。`item.json` 的讀法是公開的函式（`ItemDefinition.hpp:97-114`），A 做得到。
- A 的代價：多一個條件式 target 與「工具拒的遊戲也拒」的案例（約 2 h）；CI 的 L1 有選遊戲，所以會跑。
- 這題問使用者，因為 A 是「工具的測試連遊戲」的第一例，屬 AGENTS §1.7 的讀法（AGENTS §2.6）。選 B 時，規則欄位的兩份規則沒有測試守，卡片建議那就把規則欄位改回只讀（範圍縮小，要再問使用者）。

---

## 5. 別家怎麼讓資料編輯器和遊戲資料交接

| 家 | 怎麼知道有哪些欄位 | 改怎麼進資料 | 存檔與不懂的資料 | 出處 |
|---|---|---|---|---|
| **Godot**（Resource inspector） | 物件自己報屬性清單（反射）：`EditorInspector::update_tree` 呼叫 `object->get_property_list` | 經 undo 管理器：`_edit_set` 建一個動作、`add_do_property`／`add_undo_property`；沒有 undo 時直接 `object->set` | 編輯器呼叫 `ResourceSaver::save`；文字格式只存標 `PROPERTY_USAGE_STORAGE` 的屬性；讀到不認得的類別，用 `MissingResource` 把屬性原樣留著、存檔時寫回 | `editor/inspector/editor_inspector.cpp:4409`、`:4505`；`:5736`、`:5763`、`:5780-5781`；`editor/editor_node.cpp:1813`、`:1827`；`scene/resources/resource_format_text.cpp:565-698`、`:1636`、`:1949`；`core/io/missing_resource.h` |
| **Bevy**（`bevy_inspector`＋`bevy_reflect`） | 型別登記（反射）；欄位的顯示名、唯讀、範圍、單位寫在型別的屬性上（`FieldAnnotations::from_attributes`） | 編輯變成一個事件，`write_field_edit` 經反射寫進元件；**遠端來源（經 Bevy Remote Protocol 看另一個行程）只讀，改的請求直接丟掉** | 遠端看別的行程時，型別資訊經協議傳：`registry.schema` 把型別登記匯出成 JSON Schema。檔案層：`AssetSaver` 宣告 `OutputLoader`——寫出的東西由哪個讀者讀回，型別上就綁定 | `crates/bevy_inspector/src/lib.rs:1-11`；`details_panel.rs:308`、`:880`、`:887`；`crates/bevy_remote/src/builtin_methods.rs:101`、`:1863`；`crates/bevy_asset/src/saver.rs:41-61` |
| master 的 ui_editor | 程式寫死的欄位（`ElementSchema`） | `UndoStack` | nlohmann 可變 JSON 樹整份寫回 | `M:tools/ui_editor/src/EditorAppHierarchy.cpp`、`EditorAppInspector.cpp`、`UndoStack.cpp`（工具宣告第 5.4 節） |

**取什麼（卡片判）**：

1. 兩家都是編輯器和遊戲在**同一個行程、同一套型別**裡，所以能用反射做成通用的 inspector。GYO 的工具和遊戲只經資料交接（AGENTS §1.7），沒有共同的型別；Bevy 跨行程時也退回「協議＋JSON Schema」，而且遠端只讀。所以這張卡不做通用 inspector，**工具自己持有欄位表**（第 3.1 節）。之後若有很多種資料檔要編，「遊戲發布 JSON Schema、工具照 schema 畫欄位」是 Bevy `registry.schema` 的路，屬資料契約（上段），另開卡（第 15 節 F-3）。
2. **不懂的原樣留著**（Godot `MissingResource`）：第 4.2 節的「其他成員原樣寫回」。
3. **寫的人綁定讀的人**（Bevy `AssetSaver::OutputLoader`）：第 4.3 節 A 的讀回測試是同一個想法，只是在測試裡綁，不在型別上綁。
4. **每次改一個欄位＝一步 undo**（Godot `_edit_set` 的 `create_action`／`add_do_property`）：工具自己的歷史；連續打字合成一步（Godot 用 `MERGE_ENDS`，`:5780`），照 ImGui 的「輸入框失去焦點或按 Enter 才提交」做（卡片判）。

---

## 6. 和其他線的關係

### 6.1 工具線 T3～T5（`feature-lines.zh-Hant.md` 第 7 節）

- 這張卡**不在 T 編號裡**，不依賴 T3（model_viewer，工具卡 local_b805c545 進行中）、T4（ui_editor）、T5（地圖編輯器之後的）；它們也不依賴這張。工具宣告第 6 節：T2 合併後 T3、T4、T5 可並行，各卡一個 PR——這張卡比照，並行。
- **會碰的共用檔只有 `config/tools.csv`（加一行）**。CI 的 workflow 不逐一列工具（`git grep audio_editor .github` 無命中），`build/acceptance/` 每個工具一個資料夾。和 T3 同時改 `tools.csv` 時，後合併的那一張 fetch＋merge 解衝突。
- 不改 `plugins/imgui_tool_window/`。需要它沒有的東西時停下，交工具卡（它是 T2 建的、由工具線維護），不在這張卡改。
- T2 審查留下的 5 件（批次表第 160 列）是 voxel_map_editor 的事，和這張卡無關。

### 6.2 `imgui_tool_window`：用

視窗用 `DescribeToolProduct`（`ToolProduct.hpp`：文件 World＋渲染 World、headless 可測）、關窗提示（`CloseGuard.hpp`）、開資料夾的對話框（`Dialogs.hpp`、`DialogWidgets.hpp`）。這是 P4 定的共用外殼，照用、不另做。

### 6.3 命令層 `shell`（PR #497）：用；S3 起等它合併

- 研究頁第 7 節：「`operation`（即 `shell`）合併後，每個工具開工就寫表」。這張卡是 shell 合併後第一個從零開始的工具，**一開始就照它的形寫操作表**（第 7 節 S3），不先寫一套自己的 CLI 分派再搬。
- #497 現況（2026-12-12）：draft，合併前核准頁已交（`shell-merge-approval.zh-Hant.md`，PR 分支上），等使用者。
- **順序**：S1、S2（核心與對齊，不靠 shell）核准後就做；S3 起用 shell 的 API。S2 做完時 #497 還沒合併，就停下回報、等，不先用自己的分派頂著（那就是之後要拆的東西）。
- 操作照 shell 合併時的名字與形寫；#497 的 API 在合併前若再改，以合併的為準。
- MCP 不做（使用者 12-11 Q3＝C）；操作的參數描述照 shell 的形，之後接 MCP 不改這張卡的程式。
- 研究頁的工具操作層與 MCP 研究（`tool-ops-mcp-research.zh-Hant.md`）：這張卡照它的結論（第 0 節第 2～4 點、第 5.3 節「不是所有 GUI 互動都是操作」）：清單捲動、選哪一個物品是介面狀態，不登記；改值、存檔、undo 是操作。
- 操作照欄位表做成**一個通用的 `item.set`（物品 id、欄位路徑、值）＋清單欄位的 `item.list_insert`／`item.list_remove`／`item.list_move`**，不每個欄位一個操作（卡片判）：欄位表加列時不必加操作；參數的檢查由欄位表的限制推出。

### 6.4 場景編輯器（`-1211-scene-editor-added`，未開卡）

分界（卡片判）：**物品編輯器改「物品是什麼」（定義檔 `items/<i>/item.json`）；場景編輯器改「東西放在哪」（地圖或場景裡的實例：地上的物品、門、商人的位置）**。場景編輯器放一個物品時只引用物品 id，不改物品定義；物品編輯器不知道哪裡放了物品。兩者共用的只有 `imgui_tool_window`。場景編輯器的範圍未定，開卡時以這條為起點再判。

### 6.5 操作習慣（P7）

master 沒有物品編輯器；照 master ui_editor 的「左清單、右檢視器」（`EditorAppHierarchy`／`EditorAppInspector`）與 T1b、T2 已合併工具的選單和鍵：開資料夾、存（Ctrl+S／⌘S）、復原（Ctrl+Z）、重做（Ctrl+Shift+Z、Ctrl+Y）、未存關窗提示。Goxel 在這裡用得上的只有面板式布局與同樣的快捷鍵（Goxel 的操作大多是體素編輯，不適用）。

---

## 7. 拆步與估時

> **修訂 2**：本節由第 16 節取代（輸出改成中間文件）。下文是修訂 1 的紀錄。

```text
v8-arch-gyo2-item-editor（一個 PR）
├─ S1 核心 ············ 物品資料庫：讀 items.json／item.json v4、欄位表（文字、視覺、規則）、改、檢查、寫、undo ··· Opus／high
├─ S2 對齊 ············ 工具測試（複製的 fixture）；Q2＝A 的讀回 target（含「工具拒的遊戲也拒」）；5 個出貨檔重排一次 ··· Opus／high
├─ S1′ 新增／刪除紀錄 ··· 資料夾與檔、items.json、catalog 一行（Q1′＝A） ················································ Opus／high
├─ S3 操作表＋CLI ······ shell 的操作表（list、show、add、remove、set、list_insert／remove／move、undo、redo、save）與 CLI ··· Opus／high（等 #497 合併）
├─ S4 視窗 ············ imgui_tool_window：清單、檢視器（文字、顏色、數字、清單欄位、武器下拉）、存、undo、關窗提示 ··· Opus／high
├─ S5 登記與打包 ······ tools.csv、project.json（gui 預設、cli）、release、checks.json、README ················ Opus／high
└─ S6 審查與收尾 ······ 設計審查、純淨 Code Review、突變（範圍 A）、dev_log、合併前核准頁 ····················· Opus／high
```

| 步 | 內容 | 估時 |
|---|---|---|
| S1 | `tools/item_editor` 的核心函式庫（`gyo_item_editor_core`，只連 `Base`、`Json`、`IO`、`OS`）；`ItemDatabase`（一個內容資料夾的全部紀錄）、欄位表（第 3.1 節 12 列）、每欄限制與跨欄位條件、清單欄位的加刪排序、寫回、undo／redo | 9～12 h |
| S2 | `tests/item_editor`：fixture 複製、讀→改→寫→讀、每欄邊界兩側、每條跨欄位條件、不是 v4、缺檔；Q2＝A 的讀回 target（逐欄改＋工具拒的組合遊戲也拒）；用工具重排 5 個出貨檔並以遊戲讀法確認內容不變 | 4～6 h |
| S3 | 操作表、CLI 經 shell 的命令列轉換、測試 | 3～4 h |
| S4 | 視窗：清單、檢視器的各種欄位元件、存、undo、關窗提示；headless 跑幾幀確認經表改值 | 7～9 h |
| S5 | 登記（`release=true`，照工具宣告第 6.1 節 T1b 的形）、`build/acceptance/item_editor/checks.json`（安裝後跑一個不開視窗的 CLI 檢查）、`package` label 驗一次打包、README | 2～3 h |
| S6 | 設計審查（批次表〈每批的設計審查〉）、純淨 Code Review、處理、突變、dev_log、核准頁 | 5～6 h |
| S1′ | 新增／刪除紀錄（Q1′＝A）：建資料夾與檔、`items.json`、catalog 插入／拿掉一行並用 asset 的 `ParseCatalog`／`ValidateCatalog` 讀回；先查存檔裡留著被刪的 id 時遊戲怎麼處理 | 5～7 h |
| **計** | | **35～47 h**（中間值 41 h） |

- **上段／下段：下段**。只讀寫既有的 `item.json` v4 契約（整份紀錄），不改格式、不改遊戲。新工具登記與打包照 T1b 已定的形，不是新機制。唯一要看的是 Q2＝A 的「工具測試連結遊戲」先例——所以交使用者定（Q2），不靠上下段判斷帶過。
- **模型／檔位**：實作者 Opus／high；設計審查 Opus／high；檢驗者跟實作者；**純淨 Code Review Opus／high**（工具類普通功能，記憶 `pure-review-fable-only-for-mechanism` 試行；報告寫明不是 Fable）。
- 開子 agent 前在這張卡寫明模型、檔位、類型、資料。
- 一個 PR（記憶 `fewer-prs`）；dev_log 與每步同一變更（記憶 `dev-log-per-batch`）。

---

## 8. 判定、測試、突變

> **修訂 2**：本節由第 16 節取代（輸出改成中間文件）。下文是修訂 1 的紀錄。

| # | 判定 | 怎麼量 |
|---|---|---|
| IE-1 | 改一個欄位只改那個值：寫出的檔用工具讀回，那個欄位是新值，其餘每個頂層成員的 JSON 值和原檔相同（數字照原文字） | 單元測試，每個可改欄位各一次 |
| IE-2 | 驗不過的值不寫：每欄限制的邊界兩側（名稱 0／129 位元組、說明 1025 位元組、顏色 <0／>1、`stack` 0、`slots` 空、`ground.size` 有 0、格名重複…）與每條跨欄位條件（彈藥沒 `stack`、武器有 `stack`、容器有 `stack`、line id 撞）——操作回錯誤、說出哪個物品哪個欄位為什麼，檔案位元組不變 | 單元測試 |
| IE-3 | 不是 v4、`items.json` 列的檔不存在：開不了那個檔，錯誤說出路徑與原因；其他檔照常 | 單元測試 |
| IE-4 | undo／redo：改兩次 undo 兩次回原值，再 redo；清單欄位的加刪排序也能退；存檔後未存標記清掉 | 單元測試 |
| IE-5 | 只寫改過的檔：改一個物品、存，其他 4 個檔的位元組不變 | 單元測試（暫存資料夾） |
| IE-6 | 重排 5 個出貨檔內容不變：遊戲的 `ParseItem`／`ParseItemLook` 前後 `==` | S2 時跑一次，證據放 `build/evidence/v8-arch-gyo2-item-editor/` |
| IE-7 | （Q2＝A）兩邊的規則一致：(a) 出貨 5 檔逐欄改，遊戲讀得進、改的等於工具的值、沒改的等於原檔；(b) IE-2 的每個「工具拒」的組合強行寫出，遊戲的 `ParseItem` 也拒 | 條件式 target，L1 會跑 |
| IE-8 | CLI 與操作表同一條路：`set` 經 CLI 和經表的結果位元組相同；未知操作、未知欄位、缺參數回 shell 的錯誤 | 單元測試 |
| IE-9 | 視窗經表改值：headless 跑幾幀，模擬輸入框提交 → 紀錄的值變、未存標記亮；未存時關窗出提示 | headless 測試 |
| IE-10 | 打包：安裝後跑 `gyo_item_editor list --content <fixture>` 成功 | `checks.json`（`package` label 時） |

- **突變（D184 範圍 A）**：只跑這張卡新加的（`tests/item_editor/mutations.json`，例：寫回時漏帶其他成員、長度上限差一、顏色範圍、少一條跨欄位條件、只寫改過的檔、undo 少退一步）。完整重跑在 Linux 主機，只經 `docker --context gyo-linux`；需要 GPU 的突變（視窗）在本機 Mac 跑（批次表第 170 列：主機分段沒包 xvfb-run，未修）。
- 不加防誤用的守衛（AGENTS §3）。不改任何既有判定，所以沒有「改判定的檢證」。
- L1 只有三個平台。

---

## 9. 停止條件

> **修訂 2**：本節由第 16 節取代（輸出改成中間文件）。下文是修訂 1 的紀錄。

- 超過估時 1.5 倍（**62 h**，以中間值 41 h 算），或單一問題超過 2 小時 → 停下回報。
- S2 做完時 #497 還沒合併 → 停下回報、等（第 6.3 節）。
- 要改 `plugins/imgui_tool_window`、`engine/modules/shell`、`engine/modules/json` 或遊戲的程式才做得下去 → 停，交負責的卡或主會話（不在這張卡改別人的東西）。
- `json` Module 的 `WriteValue` 做不到「原樣寫回」（例：某種數字或字串跳脫讀寫後位元組不同）→ 停，帶例子回報（第 4.2 節的寫法要重判）。
- 遊戲的讀法和這份宣告讀到的不同（`origin/gyo2` 上 `item.json` 升版或欄位變，例：研究第 4.5 節的標籤與效果先到了）→ 停，重判範圍（新欄位要不要併進這張卡交使用者）。

---

## 10. 〈後續小事〉裡等這張卡的列（`rebuild-batch-plan.zh-Hant.md` 行號照 `ce40457c0`）

| 列 | 內容 | 判斷 |
|---|---|---|
| 第 163 列 (1) | `ItemLine` 與 `MerchantLine` 合成一個型別（要改商人檔的讀法） | **不做**。這張卡不讀寫商人檔（第 3.1 節）。而且那是遊戲內部的型別整理，工具不連遊戲、自己持有 `{line, text}` 的知識，合不合併都不影響工具。觸發條件「下次動商人檔的卡」不變 |
| 第 186 列 | 「同一個檔案」的判定要 `core/os` 提供檔案身分比對 | **不做**。觸發條件是「別的 Module 也要判同一檔時」；這張卡只寫它從 `items.json` 讀到路徑的那些檔，沒有「兩個路徑是不是同一檔」的判斷（沒有另存新檔、沒有開兩份）。觸發條件不變 |
| 第 245 列 | 給工具引用的 Data Contract 常數（第一個讀維修通道的工具出現時） | **不是這張卡**。物品編輯器讀內容資料夾的檔，不讀維修通道（`world_inspection`） |
| 第 327 列 | catalog 工具搬回時照新的契約 | **這次做**（Q1′＝A）。只改既有紀錄不寫 catalog（5 個物品檔已登記，`asset_catalog.json:150-152`、`:176-178`）。Q1′ 選做新增／刪除時寫，照 #428 Q4＝A 只插入（或拿掉）那一行，寫完用 asset 的 `ParseCatalog`／`ValidateCatalog` 讀回 |
| 補：第 244 列 | 互動提示的顯示名稱與文字資料化（「UI 的批」） | **不是這張卡；看起來已由 #473 做完**：物品名在 `item.json` 的 `name`、提示在 `ui/lines.json`（`prompt.pickup` 等）。建議主會話核對後把這列標完成 |
| 補：第 160 列 | 工具 T2 審查留下的 5 件 | 不是這張卡（voxel_map_editor；第 6.1 節） |
| 補：第 184 列 | 素材授權不進包 | 不是這張卡：物品編輯器不帶素材（字型是 imgui 嵌入的，已在 T1b 的告示機制內） |

---

## 11. 不做

- 改 id（不做：改 id＝另一種物品，存檔裡的舊 id 會對不上）。
- `item.json` 還沒有的欄位（重量、價值、標籤、效果、稀有度、圖示）：等遊戲升版。
- 武器檔、商人檔、`ui/lines.json`、角色檔的編輯。
- 通用的 schema 驅動編輯器（第 5 節取捨第 1 點）。
- 物品的 3D 預覽（物品目前只有地上的方塊與顏色；顏色用色塊顯示就夠）。
- 存檔前比對磁碟內容有沒有被別人改過（單人用；之後多人同時編再加，第 15 節 F-4）。
- MCP（使用者 12-11 Q3＝C）。
- 改 `item.json` 的格式（上段；由改遊戲讀法的卡做，不是這張卡的後續）。

---

## 12. 卡片判（可推翻）

| # | 判斷 | 理由 |
|---|---|---|
| L-1 | 工具名 `item_editor`（`tools/item_editor`、執行檔 `gyo_item_editor`、`config/tools.csv` 一行） | 照既有 `audio_editor`、`voxel_map_editor` 的寫法（記憶 `name-style-consistent`） |
| L-2 | 加說明時 line id 取 `item.<id>.description` | 照出貨資料的慣例（`item.<id>.name`）；遊戲不強制，這是工具的知識 |
| L-3 | 寫法＝重寫整檔、其他成員原樣、工具定排版；本卡把 5 個出貨檔重排一次 | 第 4.2 節 |
| L-4 | 工具自己持有 v4 的每欄限制與跨欄位條件，存前檢查；靠 Q2＝A 的讀回測試確認和遊戲一致 | 第 3.2 節（修訂 1：初版是「工具不驗不改的欄位」，範圍改成整份紀錄後不成立） |
| L-8 | 操作＝通用的 `item.set`＋清單欄位三個操作，不每欄一個 | 第 6.3 節 |
| L-9 | 槽的種類只從內容裡已用過的提示，不讀角色檔 | 第 3.1 節 |
| L-5 | 輸入框提交才算一步 undo | 第 5 節取捨第 4 點 |
| L-6 | release 登記 | 工具宣告 Q3＝A（使用者 12-04）；不另問 |
| L-7 | 場景編輯器的分界＝定義 vs 放置 | 第 6.4 節 |

---

## 13. 待使用者定

### Q1　物品編輯器這次改哪些欄位？——**已定：整份紀錄**

**決定**（2026-12-12，使用者本人，本卡會話）：「首先，你要改的是整個物品的信息，包括文字，視覺表現，數值。而不是單一只改名字，你就是把item的文檔當成數據庫，你則是數據庫編輯器。」→ v4 的文字、視覺表現、規則欄位都能改（第 3.1 節）。**比過的**：A 只改顯示欄位（卡片初版推薦，作廢）、B 顯示＋數值欄位（≈這次的決定）、C 再加新增／刪除（拆成 Q1′）。**卡片初版讀錯的原因**：只看 HANDOFF 的「改名」，沒先讀研究 #471 Q3 的使用者補充。

### Q1′　資料庫的紀錄能不能新增、刪除？——**已定：A**

> **修訂 2**：新增、刪除照舊，改在中間文件裡做；catalog 插入／拿掉一行取消（D1；第 16 節）。

**決定**（2026-12-12，使用者本人，本卡會話）：原話「Q1′ A，Q2 A」。→ 能新增、刪除紀錄（下表 A 的內容）；估時取 35～47 h（第 7 節），停止門檻 62 h（第 9 節）；〈後續小事〉第 327 列由這張卡做（第 10 節）；第 15 節 F-1 刪除。

| 選項 | 內容 | 估時影響 | 取捨 |
|---|---|---|---|
| **A（推薦）** 能 | 新增：輸入 id（1～64 位元組、不重複）→ 建 `items/<id>/item.json`（必填欄位給預設：名字＝id、`slots`＝`["pack"]`、`ground.size`＝[0.2, 0.2, 0.2]，line id 照 `item.<id>.name`）、`items.json` 加一項、catalog 插一行 `object_fps_pvp.item.<id>`（#428 Q4＝A）。刪除：`items.json` 與 catalog 拿掉、刪該資料夾的 `item.json`，刪前提示 | +5～7 h | 資料庫編輯器的完整形；不寫程式就能加物品。代價：要多懂 `items.json` 與 catalog 的寫法（catalog 格式歸 asset，用它的函式讀回對齊）。**未查**：存檔裡還有被刪的 id 時遊戲怎麼處理——S1 先查，寫進 README，必要時刪前提示改成說明這件事 |
| B 不能，只改既有紀錄 | 新增、刪除仍手改 | 0 | 範圍小；但「資料庫編輯器」不能加紀錄，加新物品仍要手改三個地方（資料夾、`items.json`、catalog） |

### Q2　對齊測試要不要連結遊戲的讀法？——**已定：A**

> **修訂 2**：前提不在（工具不寫遊戲讀的檔），讀回測試移到 AssetBuilder（第 16.4 節）。

**決定**（2026-12-12，使用者本人，本卡會話）：原話「Q1′ A，Q2 A」。→ `tests/item_editor` 加只在選了 `object_fps_pvp` 時才建的讀回 target（第 4.3 節、第 8 節 IE-7）；工具本身不連遊戲。這是「工具的測試連結遊戲的讀法」的第一例，要不要寫進工具宣告 P6 或跨組件規則頁交主會話（第 14 節第 2 點）。

| 選項 | 內容 | 取捨 |
|---|---|---|
| **A（推薦；整份紀錄的範圍下必要）** 要，只在選了 `object_fps_pvp` 時建 | `tests/item_editor` 加一個條件式 target，連 `object_fps_pvp_logic`，用遊戲的 `ParseItem` 讀回工具寫的，並確認工具拒的組合遊戲也拒 | 工具和遊戲各有一份規則，這是唯一會抓到兩份漂開的測試；遊戲改讀法時測試會紅；遊戲刪掉時這個 target 不建、工具不受影響。工具本身仍不連遊戲。**新先例**：工具的測試第一次連遊戲的函式庫 |
| B 不要，照 T3 | 只用複製的 fixture；遊戲改格式時由那張卡同時更新工具 | 不開先例；但遊戲改了一條規則、忘了更新工具時，沒有測試會紅——工具會放行遊戲拒的檔，或擋掉遊戲收的檔。選 B 時卡片建議規則欄位改回只讀（等於縮小 Q1 的決定，要再問你） |

---

## 14. 交回主會話的事

1. 批次表第 244 列（互動提示的顯示名稱與文字資料化）看起來已由 #473 做完，請核對後標完成（第 10 節）。
2. Q2＝A（使用者 12-12 定）：「工具的測試可以在遊戲被選進建置時連結遊戲的讀法當對齊測試」要不要寫進工具宣告的 P6 或跨組件規則頁，由主會話／圖書管理員判。
3. 改規則與文字會改規則 digest（第 1 節末；使用者 12-09 研究 Q3 A′ 已定「整個hash重算」）：README 會寫；不是這張卡要另做的事。
4. **使用者 12-12 的範圍決定**（Q1，原話在第 13 節）請記進 HANDOFF；`feature-lines.zh-Hant.md` 第 7 節「物品編輯器」那一行的「改物品名等顯示資料」也要改成「物品資料庫（`item.json` 整份紀錄：文字、視覺表現、數值）的編輯器」。

---

## 15. 待開卡清單

（2026-12-12 主會話追加的 brief；批次表〈後續的觸發與開卡〉第 1、3 項。觸發條件寫 PR 號碼或批次代號；沒有可掛的 PR／批次的，照實寫「等使用者提出」，不硬掛。）

| # | 另開卡的項目 | 觸發條件 | 備註 |
|---|---|---|---|
| F-5 | 編輯器跟上 `item.json` 的新欄位（重量、價值、標籤、效果、稀有度、圖示；研究 #471 第 4.1、4.5 節） | 讓 `item.json` 升版的那張卡（修正值那一批、技能線；尚無批次代號）合併後；或那張卡在同一變更裡一起改編輯器（照工具宣告第 5.3 節的分工） | Q2＝A 時，遊戲升版會讓讀回測試紅，自然觸發 |
| F-2 | 武器編輯（`weapons/<w>/weapon.json` v2 的數值） | 等使用者提出（沒有已開的卡或批次可掛）；最早在 #502 合併後 | 可沿用本卡的核心（欄位表、原樣寫回）；格式 owner 是遊戲的 `WeaponRules` |
| F-3 | 通用的 schema 驅動資料編輯器（遊戲發布 JSON Schema、工具照它畫欄位；上段，新的資料契約） | 場景編輯器開卡時一起判（`v8-arch-gyo2-1211-scene-editor-added`） | 第 5 節取捨第 1 點；那時會有第二、第三種要編的資料檔，才值得判 |
| F-4 | ~~存檔前比對磁碟內容是否被別人改過~~ **S1″ 已做**（照 T3 的 `ChangedOnDisk`：開檔或存檔時記下檔案的 stamp，存前比對，不同就不寫；卡片判，和 T3 走同一條路，約 20 行） | 等使用者提出多人同時編同一份資料（沒有可掛的 PR／批次） | 第 11 節 |
| F-7 | 刪除物品前列出引用它的檔（場景的拾取點、商人的貨單；照 Godot 的 `DependencyRemoveDialog`，`editor/file_system/dependency_editor.cpp:783`、`:795`：列出後讓作者選「仍然刪除」） | 場景編輯器開卡時和 F-3 一起判（`v8-arch-gyo2-1211-scene-editor-added`）；或使用者提出 | 要找引用者，得在 OS 層加列目錄（改 Engine），或讓物品編輯器讀場景與商人的格式（超出本卡範圍）。本卡的刪除照 Godot 允許刪除，但不列引用者；介面寫明「場景、商人若引用這個 id，遊戲載入那個場景或商人時會失敗」。存檔裡的未知 id 遊戲已處理：倉庫取出時拒絕（`client/Stash.cpp:71-72`）、隨身物品的計畫拒絕那一項（`world/Carried.cpp:85-88`）；場景拾取點的未知 id 會讓那個場景讀不進（`world/Pickups.cpp:96-97`） |
| F-6 | 判「工具的對齊測試連結遊戲函式庫」要不要登記到 `docs/cross-component-rules.md` | #502 合併後：圖書管理員判 | 主會話 2026-12-12 判不違反 AGENTS §1.7，條款寫進 `tools-port-declaration.zh-Hant.md` 的 P6；合併前核准頁的待開卡清單也列這一項 |

本卡內部的等待不是另開卡，不列在上表：S3 起等 #497 合併（第 6.3 節）。第 14 節的三件是交主會話判的事，也不是待開卡。

---

## 16. 修訂 2：輸出改成中間文件（2026-12-12；**上段：新的資料格式**）

**使用者原話**（2026-12-12，side chat 轉主會話，HANDOFF `v8-arch-gyo2-1212-502-item-editor-intermediate-doc`，gyo2 `ebf3c7ec4`）：「和model_viewer的實現一樣。讓這個編輯器自己做一個中間文檔，匯入交給AssetsBuilder」。前一則決定：工具不碰 catalog，只有 AssetBuilder 碰（`-1212-t3-tools-no-catalog-d1`）；model_viewer 輸出自己的中間文件（`-1212-t3-model-viewer-intermediate-doc`）。

**這一節取代的**：第 3.2 節（檢查全由工具持有）、第 4 節（直接讀寫 `item.json`、對齊測試）、第 7～9 節的步驟、估時與停止條件、第 10 節第 327 列（catalog）、第 13 節 Q1′ 的 catalog 一行與 Q2、第 15 節 F-6。動工前核准（第 0 節）失效，這一節隨修訂一起再交核准。**不變的**：要編的內容（第 3.1 節的文字、視覺表現、數值）、能新增與刪除紀錄、`id` 建立後不能改、操作表的形（第 6.3 節）、視窗（第 6.2、6.5 節）、和場景編輯器的分界（第 6.4 節）。

### 16.1 前提（修訂 2 加的）

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P9 | 工具各自獨立，只管自己的輸入輸出；轉成遊戲資料、id 化、catalog 登記是 AssetBuilder（未開卡）的事 | 使用者 12-12（`-1212-t3-tools-no-catalog-d1`、`-1212-t3-model-viewer-intermediate-doc`） | 第 16.2～16.4 節 |
| P10 | 物品編輯器和 model_viewer 走同一條路：輸出自己的中間文件，匯入交 AssetBuilder | 使用者 12-12（`-1212-502-item-editor-intermediate-doc`） | 格式寫法對齊 T3 的 `gyo.model_events`（`tools-port-declaration.zh-Hant.md` 第 7.7.3、7.7.4 節，工具卡分支 `claude/gyo2-tools-model-viewer` `adc1a046a`） |
| P11 | 中間格式的 owner 是物品編輯器；AssetBuilder 是讀者 | 工具宣告 P6、P14 的同一讀法（T3 也這樣寫） | 第 16.3 節的對應表由這張卡持有 |

P8（`item.json` 的格式 owner 是遊戲）不變；改的是：物品編輯器不再寫 `item.json`，所以不再需要持有 v4 的規則。

### 16.2 中間文件 `gyo.item_db`（提案；新格式，上段）

**一份文件＝一個物品資料庫的全部紀錄**（卡片判 IR-1，下面比過）。副檔名 `.item_db.json`，UTF-8，存檔照 T1／T2 的原子替換。下例是出貨的 5 個物品改寫成中間文件、放在內容資料夾的 `items/` 底下時的樣子：

```json
{
  "schema": "gyo.item_db",
  "version": 1,
  "items": [
    {
      "id": "nailer_v2",
      "name": "ネイラー",
      "slots": ["primary", "pack"],
      "weapon": "../weapons/nailer_v2/weapon.json",
      "ground_size": [0.5, 0.12, 0.2],
      "color": [0.35, 0.35, 0.4]
    },
    {
      "id": "nail_ammo",
      "name": "釘",
      "slots": ["pocket", "pack"],
      "stack": 60,
      "caliber": "nail",
      "ground_size": [0.2, 0.12, 0.15],
      "color": [0.75, 0.6, 0.2]
    },
    {
      "id": "pack_basic",
      "name": "バックパック",
      "slots": ["backpack"],
      "container": [
        { "name": "pack_1", "kind": "pack" },
        { "name": "pack_2", "kind": "pack" }
      ],
      "ground_size": [0.4, 0.5, 0.25],
      "color": [0.3, 0.35, 0.25]
    }
  ]
}
```

（`patchwood_ak`、`rifle_ammo` 與 `pack_basic` 的另外 4 格同形，例子省略。）

| 欄位 | 型別與規則（中間文件自己的） | 對應遊戲（AssetBuilder 做；第 16.3 節） |
|---|---|---|
| `schema`、`version` | `"gyo.item_db"`、整數 1；別的拒絕 | 輸出 `items/items.json` v1 一份＋每筆紀錄一份 `items/<id>/item.json` v4 |
| `items[]` | 陣列，可空；順序＝作者排的順序 | `items.json` 的 `items` 照同一順序 |
| `items[].id` | 非空字串；整份文件內不重複；建立後工具不讓改（第 11 節） | `id`；也是輸出資料夾名 `<id>` |
| `items[].name` | 字串，必填 | `name: { "line": "item.<id>.name", "text": <name> }` |
| `items[].description` | 可省略；有寫就是字串 | `description: { "line": "item.<id>.description", "text": … }`；省略就省略 |
| `items[].slots` | 字串陣列，可空 | `slots` 原樣 |
| `items[].weapon` | 可省略；路徑（規則同 T3：相對於這份文件的資料夾、分隔符 `/`；一個檔只有一種寫法：不收空名或 `.`、名字後面的 `..`、超過根的 `..`——S6 對齊 T3 修訂 4 (c)） | 換成相對於 `weapons/` 的路徑（例 `nailer_v2/weapon.json`），要列在 `weapons/weapons.json` |
| `items[].stack` | 可省略；非負整數 | `stack` 原樣 |
| `items[].caliber` | 可省略；字串 | `ammo: { "caliber": … }` |
| `items[].container` | 可省略；陣列，每格 `{ "name": 字串, "kind": 字串 }`，只有這兩個成員 | `container` 原樣 |
| `items[].ground_size` | 三個數，必填 | `ground: { "size": … }` |
| `items[].color` | 可省略；三個數，各在 [0, 1]（色塊與取色器要用，同 T3 的 `gain` 留給試聽用的那一條） | `look: { "color": … }`；省略就省略（遊戲讀成中灰 0.5） |
| （無） | — | 每個 `item.json` 的 `"version": 4`；line id；兩種輸出的路徑：AssetBuilder 產生 |

- **攤平**（卡片判 IR-2）：遊戲把 `caliber`、`size`、`color` 包在 `ammo`、`ground`、`look` 裡，中間文件寫成一層，欄位名就是作者在檢視器看到的那一格（第 3.1 節的欄位表）。包法是遊戲的結構，留在對應表；遊戲改包法時只改對應表。
- **line id 不寫進中間文件**（卡片判 IR-3）：出貨資料全照 `item.<id>.name` 的慣例（L-2），AssetBuilder 照 id 產生。因為 id 不重複，產生的 line id 不會撞，遊戲的 `LineWithTwoTexts`（`ItemDefinition.cpp:140`）自然成立。代價：兩個物品共用一條文字（同一 line id）寫不出來——現在沒有這種資料；要時升版加欄位。
- **路徑、引用的檔不在、不認得的欄位**：照 T3 第 7.7.3 節同樣三條（相對路徑、`/`；檔不在照樣開、標出、不拒存；不認得的欄位拒絕，要加欄位就升版本）。物品只有 `weapon` 一個路徑。
- **排版**（工具的知識）：`json` Module `Writer` 的兩格縮排（`Layout{.indent = 2}`，和 T3 的 `ModelEventsText` 同一寫法），紀錄的成員照 `id` 再照欄位表的順序，沒有的選用欄位不寫，數字寫成讀回同一個 double 的最短形。手寫成這個排版的檔，讀了再寫逐位元組相同（第 16.6 節 IE-1′）。（S1″ 實作時改：原本寫「陣列寫在一行」，那要工具自己排版；照 T3 用 `Writer` 的縮排，少一套排版程式。）
- **格式的 owner 是物品編輯器**（P11）：版本與對應表以本節與第 16.3 節為準；AssetBuilder 開卡時從這裡抄去它的宣告，之後改中間格式的卡同一變更更新對應表。

**IR-1 一份文件放整個資料庫，還是一筆一份**：

| | 一份放全部（採用） | 一筆一份（照遊戲的 `items/<id>/item.json`） |
|---|---|---|
| 新增、刪除紀錄 | 改一份文件；不建資料夾、不刪檔 | 建資料夾與檔、刪檔，還要一份清單記順序（＝再做一次 `items.json`） |
| 存檔 | 一次原子替換，整個資料庫一致 | 多個檔，中途失敗會一半新一半舊（S1′ 的存檔順序就是在處理這個） |
| 「資料庫編輯器」（使用者 12-12 原話） | 文件就是資料庫 | 資料庫散在多個檔 |
| 版本控制的 diff | 一個欄位一行，改一格只有一行 | 同左 |
| 多人同時改不同物品 | 同一個檔，可能要合併（目前單人用，F-4） | 不同檔，不衝突 |
| 別家 | Unreal 的 DataTable：一個資產多列、列名是鍵，從 CSV／JSON 匯入〔知〕 | Godot、Unity 的一個資源一個檔（`ScriptableObject`）〔知〕 |

### 16.3 到 `item.json`／`items.json` 的對應（給 AssetBuilder）

1. 讀中間文件，照第 16.4 節右欄檢查；有一項不過就不輸出（說出哪筆紀錄、哪個欄位、為什麼）。
2. `items/items.json` ＝ `{ "version": 1, "items": ["<id>/item.json", …] }`，順序照 `items[]`。
3. 每筆紀錄寫 `items/<id>/item.json`：`version` 4、`id`、`name`、`description`（有才寫）、`slots`、`weapon`（有才寫，第 16.2 節的換法）、`stack`、`ammo`、`container`、`ground`、`look`（`color` 有才寫；沒有就不寫 `look`）。成員照遊戲 `OnlyMembers` 的順序（`ItemDefinition.cpp:26`）。
4. 中間文件拿掉的紀錄，輸出裡也沒有那個資料夾（怎麼清舊輸出是 AssetBuilder 的事）。
5. catalog：`object_fps_pvp.item.<id>` 這一類條目的登記與拿掉，是 AssetBuilder 的事（D1）。
6. 數字照讀到的值寫；遊戲把 `ground.size`、`look.color` 讀成 float（`ItemDefinition.cpp:108`、`:129`）。

### 16.4 檢查的分工（照 T3 第 7.7.4 節的分法）

| 檢查 | 中間文件（物品編輯器，開檔與存檔時） | AssetBuilder | 遊戲的出處 |
|---|---|---|---|
| `schema`、`version`、型別、不認得的欄位 | ✔ | 讀中間文件時同樣查 | — |
| `id` 非空、文件內不重複 | ✔（id 是清單與操作的鍵） | ✔ | `PvpWorld.cpp:1859-1861` |
| `color` 三個、各在 [0, 1] | ✔（色塊與取色器要用） | ✔（照 float 判） | `ItemDefinition.cpp:129-131` |
| `stack` 是非負整數、`ground_size` 是三個數 | ✔（型別） | — | — |
| `weapon` 是相對路徑、用 `/`、一種寫法（第 16.2 節） | ✔（開檔與存檔時） | — | — |
| `weapon` 指的檔存在 | 只標出，不拒絕 | ✔ 拒絕；還要列在 `weapons/weapons.json` | `PvpWorld.cpp:1862-1866` |
| `id` 1～64 位元組、能當資料夾名 | — | ✔ | `ItemDefinition.cpp:28` |
| 名稱 1～128、說明 1～1024、槽與口徑 1～32 位元組；`slots` 至少一個 | — | ✔ | `ItemDefinition.cpp:77-83`、`:96` |
| `stack` 1～2³²−1 | — | ✔ | `ItemDefinition.cpp:90` |
| 彈藥要有 `stack`；武器、容器不能有 `stack`；`container` 至少一格 | — | ✔ | `ItemDefinition.cpp:99-104` |
| `ground_size` 三個正數（照 float 判） | — | ✔ | `ItemDefinition.cpp:108-110` |
| 每個槽種類有地方放（角色的槽或某個容器的格） | — | ✔（要讀角色檔） | `PvpWorld.cpp:1871-1882` |
| 容器的格名不重複 | — | ✔ | `EquipmentSlotsJson.cpp:25-27`（`ItemDefinition.cpp:102` 呼叫） |

- 左欄只留「文件本身有意義、工具用得了」的；遊戲的值域與跨欄位規則全歸 AssetBuilder（T3 的 M-2 同一分法）。**後果**：作者在編輯器裡能存遊戲會拒的組合（例：彈藥沒有 `stack`），要到 AssetBuilder 匯入時才知道。這是使用者選「所有工具走同一條路」的代價，Godot 的匯入錯誤也在匯入時報〔知〕。
- 比過的：編輯器另外把遊戲規則當「提醒」顯示（不擋存檔）——工具和 AssetBuilder 各持一份遊戲規則，又回到第 3.2 節要靠對齊測試守的兩份規則。不採用。
- **對齊**（原 Q2）：工具不再寫遊戲讀的檔，「工具寫的遊戲讀不讀得進」這個問題整個移到 AssetBuilder——它的輸出要用遊戲的 `ParseItem` 讀回才算對齊。那個測試連不連遊戲的函式庫，是 AssetBuilder 開卡時判（第 16.8 節 F-6′）。這張卡的工具測試只管中間文件自己：讀→寫→讀一致、手寫檔逐位元組寫回、左欄的每個拒絕。
- 主會話 12-12 請寫進工具宣告 P6 的「對齊測試可以連結格式 owner（遊戲）的函式庫」條款：照主會話 12-12 修訂後的指示**先不寫**，這次的修訂把已寫的那段拿掉（P6 回到原文）。

### 16.5 S1、S2 已寫的程式：留與丟

已提交的 4 個 commit（`dd1c2a0fd` S1、`dde25e802` S1′、`c1e7d0981` S2、`eda3cbb8e` 關掉 packageable）。核准後的第一步（S1″）照下表處理；核准前不動程式。

| 檔 | 處理 | 理由 |
|---|---|---|
| `tools/item_editor/include/item_editor/Error.hpp` | **留**；錯誤碼改名對齊中間文件（`InvalidTable`→`InvalidDocument` 一類，`ReadFailed`、`WriteFailed`、`UnknownItem`、`UnknownField`、`InvalidValue` 留） | 錯誤的形不變 |
| `tools/item_editor/src/FileAccess.hpp/.cpp` | **留**（`ReadText`、`WriteTextReplacing`）；`RemoveFile`、`Exists` 的用處變了：不再刪檔，`Exists` 改給「引用的檔不在」的標示用 | 原子替換照舊 |
| `ItemRecord.hpp/.cpp` 的欄位表（`Field`、`FieldInfo`、`Fields()`、`FindField`、`SetField`、`FieldText`、`ItemFields`） | **留，改寫**：欄位名改成中間文件的（`caliber`、`ground_size`、`color`）；每欄的檢查只留第 16.4 節左欄 | 欄位表是操作表與檢視器的骨架（第 6.3 節） |
| `ItemRecord.cpp` 的 v4 讀寫（`ReadItem`、`WriteItem`、`RawMember`、`ItemFile`、`kMemberOrder`、`OnlyMembers` 一類的成員檢查、`kMax*` 上限、float 判法、跨欄位條件） | **丟** | 工具不讀寫 `item.json`；這些規則搬到第 16.4 節右欄，給 AssetBuilder |
| `ItemDatabase.hpp/.cpp`：狀態快照的 undo／redo（`State`、`Step`、`states_`、`done_`）、`Set`、`InsertElement`／`RemoveElement`／`MoveElement`、`AddItem`（複製一筆或空白一筆）、`RemoveItem`、`Unsaved`、`Check` | **留，改寫**：`State` 從「表＋紀錄」變成「一份文件的紀錄」；新增空白紀錄的預設改成名稱＝id、其他欄位空（不再讀角色檔拿第一個槽種類）；`AddItem` 的「磁碟上已有檔」檢查拿掉 | memento undo、清單操作、複製一筆都和格式無關 |
| `ItemDatabase` 的 `ReadPathTable`、`WriteTable`、`ReadCharacterKinds`、`Weapons`（讀 `weapons.json`）、`savedFiles_`、多檔存檔順序、刪檔、`FolderName` | **丟** | 一份文件一次存（IR-1）；不讀遊戲的檔（P9）；武器改成選檔（第 16.2 節） |
| `tests/item_editor/RecordTests.cpp`、`DatabaseTests.cpp`（31 案） | **改寫**：undo、清單操作、新增刪除、未存標記的案例照留（換成中間文件的 fixture）；v4 的上限、跨欄位條件、成員順序的案例丟 | 第 16.6 節 |
| `tests/item_editor/AlignmentTests.cpp`、`CMakeLists.txt` 的條件式 target `gyo_item_editor.alignment`（連 `object_fps_pvp_logic`） | **丟** | 對齊移到 AssetBuilder（第 16.4 節） |
| `tests/item_editor/fixtures/content/`（從出貨複製的 `item.json`、`items.json`、`weapons.json`、角色檔） | **丟**；換成手寫的中間文件 fixture，含一份「出貨 5 筆改寫成中間文件」給 AssetBuilder 當對照例（T3 的 M-1 同一做法） | 工具只讀自己的格式 |
| `assets/object_fps_pvp/items/*/item.json` 的重排（`c1e7d0981`） | **還原**成 `origin/gyo2` 的位元組 | 工具不再寫它們，重排沒有用處；不留無關的 diff |
| `config/tools.csv` 的一行、`tools/item_editor/project.json` | **留**；說明文字改成「物品資料庫的中間文件」；`packageable` 在 S5 有執行檔後打開 | 登記的形不變 |
| `docs/architecture/target/v2/tools-port-declaration.zh-Hant.md` 的 P6 條款 | **拿掉**（這次的 docs commit 就做） | 主會話 12-12 修訂後的指示 |
| dev_log `2026_12_12_gyo2_item_editor` | **留**，加修訂 2 一段 | 紀錄 |
| L1 第二次（run 48950857043，`eda3cbb8e`）的兩個新警告：`ItemRecord.cpp:178` C4457（`value` 遮住參數）、`DatabaseTests.cpp:320` `-Wdangling-reference`（範圍 for 迴圈接在暫時的 `optional` 上） | **不修**：兩處都在要丟或改寫的程式裡；修法已記下（S1″ 改寫時照修：換變數名、先把 `AsArray()` 存進變數） | 主會話指示停下、不提交新程式；測試三平台都過（linux 322＋278 案全過、macos 綠），紅的只是警告門檻 |

粗算：S1、S2 寫的約 3,000 行裡，留下（含改寫）的約四成——欄位表、undo、清單與新增刪除、檔案存取；丟的是 v4 的讀寫與規則、多檔存檔、對齊測試、複製的 fixture。

### 16.6 判定（取代第 8 節的 IE-1～IE-7；IE-8～IE-10 不變）

| # | 判定 | 怎麼量 |
|---|---|---|
| IE-1′ | 讀→寫→讀一致：每個欄位改一次，寫出的文件讀回，那個欄位是新值、其他紀錄與欄位不變；照第 16.2 節排版手寫的 fixture 讀了再寫逐位元組相同 | 單元測試 |
| IE-2′ | 第 16.4 節左欄每一項的拒絕：拒絕時說出哪筆紀錄、哪個欄位、為什麼，檔案位元組不變 | 單元測試 |
| IE-3′ | `weapon` 指的檔不在：照樣開、能存、被標出；改成存在的檔後標示消失 | 單元測試 |
| IE-4 | undo／redo（含新增、刪除紀錄、清單操作）；存檔後未存標記清掉 | 單元測試（沿用） |
| IE-5′ | 存檔只寫這一份文件（T3 的「存檔只寫這一個檔」同一條）：內容資料夾的其他檔位元組不變 | 單元測試 |
| IE-6′ | 出貨 5 筆改寫成的中間文件 fixture，照第 16.3 節對應回去，遊戲的 `ParseItem`／`ParseItemLook` 讀出的值和出貨檔相同 | **一次性證據**（不進 repo 的測試；`build/evidence/v8-arch-gyo2-item-editor/`），證明對應表寫得出出貨的資料；AssetBuilder 開卡時接手成測試 |

- 突變（D184 範圍 A）：`item-db-version`、`item-db-unknown-field-kept`、`item-db-id-duplicate`、`item-db-color-range`、`item-db-path-absolute`、`item-db-path-backslash`、`item-db-missing-weapon-refused`（「不在就拒存」的突變要被殺）、`item-db-undo-short`、`item-db-write-other-file`。
- S6 審查後加（`tests/item_editor/mutations.json`，共 16 個）：`item-db-path-dot-kept`、`item-db-path-inner-up-kept`、`item-db-path-above-root`、`item-db-path-not-normal`、`item-db-weapon-relative-to-cwd`、`item-db-missing-not-refreshed`、`item-db-roundtrip-layout-accepted`。
- S6 改了一個既有突變 `item-db-path-absolute`，「改判定的檢證」在 dev_log 的「S6 審查與修正」節。

### 16.7 拆步與重估（取代第 7 節的表）

```text
v8-arch-gyo2-item-editor（一個 PR，#502）
├─ ✔ S1、S1′、S2（舊格式；第 16.5 節處理）···················· 已用約 2 h
├─ S1″ 核心改寫 ······ 中間文件的讀寫與檢查、路徑規則、引用不在的標示、新增刪除改在文件裡、undo 沿用 ··· Opus／high
├─ S2″ 測試與收拾 ···· 測試改寫、手寫 fixture＋出貨改寫的對照例、丟對齊 target、還原出貨檔、IE-6′ 證據 ··· Opus／high
├─ S3 操作表＋CLI ···· 同第 7 節（等 #497 合併）；CLI 的 `add`／`remove` 說明刪除的後果（F-7） ··· Opus／high
├─ S4 視窗 ··········· 同第 7 節；武器改成選檔對話框、引用不在的標示 ································ Opus／high
├─ S5 登記與打包 ····· 同第 7 節 ································································· Opus／high
└─ S6 審查與收尾 ····· 同第 7 節；設計審查加「中間格式和 T3 的寫法一致」一項 ························ 見下
```

| 步 | 估時 | 和第 7 節比 |
|---|---|---|
| S1″ | 4～6 h | 原 S1＋S1′ 14～19 h 已做；改寫比從零寫少，但檢查與存檔的形要重做 |
| S2″ | 2～3 h | 原 S2 4～6 h；少了對齊 target，多了對照例與證據 |
| S3 | 3～4 h | 不變 |
| S4 | 8～10 h | +1 h（選檔對話框、引用不在的標示） |
| S5 | 2～3 h | 不變 |
| S6 | 5～6 h | 不變 |
| **剩下** | **24～32 h** | |
| **計（含已用約 2 h）** | **26～34 h**（中間值 30 h） | 原 35～47 h：少了 v4 的規則與對齊、catalog、多檔存檔；多了中間格式的設計與路徑 |

- **停止條件**（取代第 9 節第 1 點；第 9 節其他點照舊，`item.json` 升版那一點改成「不影響這張卡，交 AssetBuilder 的對應表」）：超過 **45 h**（中間值 30 h 的 1.5 倍）或單一問題超過 2 小時；S2″ 做完時 #497 還沒合併 → 停下回報；中間文件寫不出出貨的資料（IE-6′ 不相等）→ 停、回報；T3 的中間格式寫法（路徑、版本、不認得的欄位）在核准時改了 → 照改，影響超過 2 h 就停下回報。
- **上段／下段：上段**（原判下段，第 7 節）。根據：定一個新的資料格式（navigator 的上段第 1 條「資料形式」）。
- **模型／檔位**：實作者 Opus／high；設計審查 Opus／high；檢驗者跟實作者。**純淨 Code Review：提 Fable／high**——brief 原定 Opus／high（記憶 `pure-review-fable-only-for-mechanism` 的「普通功能」），但修訂 2 起這張卡定新的資料格式、屬上段，T3 同一性質用 Fable／high（工具宣告第 6 節的表）。要不要換交主會話與使用者定；不換就照 brief 用 Opus，報告寫明不是 Fable。
- 這次的修訂只提交文件（這份宣告、dev_log、P6 還原），不提交程式。

### 16.8 待開卡清單的變動（第 15 節）

| # | 變動 |
|---|---|
| F-6 | **改成 F-6′**：「AssetBuilder 的對齊測試（輸出用遊戲的 `ParseItem` 讀回）連不連遊戲的函式庫；要不要登記到 `docs/cross-component-rules.md`」——觸發：AssetBuilder 開卡時。原本的「#502 合併後圖書管理員判」不再需要：這張卡不再連遊戲。**12-12 已定**（`-1212-approve-508-ab-core-start`）：AssetBuilder 的對齊測試只在選了遊戲時建、連 `object_fps_pvp_logic`、不登記 CCR |
| F-5 | 觸發改成：讓 `item.json` 升版的卡合併後，先改第 16.3 節的對應表與 AssetBuilder；中間文件要不要加欄位（升 `gyo.item_db` 版本）由那時判。工具不再有會自然變紅的讀回測試 |
| F-7 | 不變（刪除不列引用者）。補：引用者壞掉的時機從「存檔後」變成「AssetBuilder 匯入後」 |
| F-8（新） | AssetBuilder 開卡時把第 16.2～16.4 節抄進它的宣告（對應表、檢查右欄、IE-6′ 的對照例）——觸發：AssetBuilder 開卡（已在 feature-lines 的待開卡；這一項是提醒那張卡要帶的東西） |
| F-9（新） | ~~作者的中間文件放哪~~ **已定**（使用者 12-12，AssetBuilder Q-AB-2＝A，HANDOFF `v8-arch-gyo2-1212-approve-508-ab-core-start`）：中間文件放在它產生的遊戲資料旁，也就是 `assets/<遊戲>/`，部署時由組裝排除；T3 的 `.model_events.json` 同一條。物品的就是 `assets/object_fps_pvp/items/` 底下、和 `items.json` 並排（第 16.2 節的例子正是這個位置，`weapon` 寫 `../weapons/…`）。**這張卡仍不放出貨的中間文件**：把出貨資料改成中間文件、改由 AssetBuilder 產生遊戲資料，是 AssetBuilder 的 AB-adopt（等 #501、#502 合併）；這張卡只交 fixture 裡的對照例（第 16.5 節）。在 AB-adopt 之前出貨的 `item.json` 仍由作者手改，不會有兩個出處 |

### 16.9 修訂 2 的核准（2026-12-12）

**使用者原話**（side chat 轉主會話，HANDOFF `v8-arch-gyo2-1212-approve-502-rev2-start`）：「核准動工，2a 一份，2b Opus/high，這個夠用了，首先數據類型和格式都是通用的，就是單純的json，甚至，json的CRUD都有專門lib來做，為何要Fable來跑？」

1. **動工前核准**：第 16 節（修訂 2）。估 26～34 h（含已用約 2 h），超過 45 h 停（第 16.7 節）。中間文件放 `assets/<遊戲>/`（AssetBuilder Q-AB-2＝A，`-1212-approve-508-ab-core-start`；第 16.8 節 F-9）。
2. **2a**：一份文件放整個資料庫（IR-1，第 16.2 節）。
3. **2b**：純淨 Code Review **Opus／high**，不用 Fable（維持 brief）。報告寫明和實作者同模型。理由（使用者）：資料類型與格式是通用的 JSON，判準是「格式本身是不是通用的」，不是「有沒有新定一份格式」。第 16.7 節「提 Fable／high」那一點作廢。

照第 16.7 節的先後做 S1″～S6；動工前已 fetch 並 merge `origin/gyo2`（`aa058502b`）。S3 等的 #497 已合併。

### 16.10 實作時加的待開卡（S1″）

| # | 另開卡的項目 | 觸發條件 | 備註 |
|---|---|---|---|
| F-10 | **修訂 3 起不做（第 17.6 節）。** 工具共用的相對路徑函式庫：`tools/item_editor/src/References.cpp` 是從 T3 `tools/model_viewer/src/References.cpp`（#501）照搬的（`CheckReference`、`ReferenceTo`、`ResolveReference`、`NormalPath`），兩份相同（T3 多 `ModelEvents` 專用的兩個函式）。同樣兩份的還有 `FileAccess`（讀寫、原子替換、stamp）與視窗的 `InputString`（S6 純淨 Code Review 第 11 點） | #501 與 #502 都合併後；或 AssetBuilder 也要同一套解析時（它的宣告寫用 Engine 的 `ResolveReferencePath`，要不要讓兩個工具也改用它一起判） | 兩張卡並行、都沒合併，現在抽出來會讓兩個 PR 互相依賴；先各一份，F-10 收。**已漂移過一次**：T3 修訂 4 (c)（`aa9b240ce`）加了三條段規則與 `NormalPath`，本卡 S6 才跟上；`a:b.json` 被當成磁碟代號也是同一份規則，一起歸 F-10 |

## 17. 修訂 3：路徑全交 Engine（2026-12-13；**上段：資料形式的判定改變**；待動工前核准）

> **12-13 暫停**：使用者決定 #501、#502 的路徑部分先停（HANDOFF `v8-arch-gyo2-1213-tools-interaction-research`；前提原話「獨立的工具沒有Engine asset 管理的能力」）。E1、E2、`CaseMismatch`、內容根都等研究卡「工具與 Engine 的交互模式」的結論；本節寫的路徑做法（已在 `18428935e` 實作）可能隨結論改。

**使用者原話**（HANDOFF `v8-arch-gyo2-1213-tools-use-content-path`、`-1213-tools-paths-engine-only`、`-1213-t3-rev5-e1-e2`）：「可以就照這樣做。」；「媽的，路徑問題Engine都能處理的，tool也是用的Engine的文件載入過程為何會不一致？tool雖然是獨立的，但是基礎功能也是Engine提供的。Engine有就用呀。」；E1、E2 的形：「這裡不用所有都參考，看看那一個做法適合我們」→「可以。」。主會話 12-13 轉來對齊規格：照 T3 修訂 5（工具宣告 `tools-port-declaration.zh-Hant.md` 第 7.7 節修訂 5，T3 分支 `claude/gyo2-tools-model-viewer`），**工具裡不留自己的路徑演算法**。

**這一節取代的**：第 16.2 節表中 `weapon` 列的路徑規則與「路徑、引用的檔不在、不認得的欄位」一點的路徑部分、第 16.4 節「`weapon` 是相對路徑、用 `/`、一種寫法」一列、第 16.6 節突變清單裡的路徑突變、第 16.10 節 F-10。S6 對齊 T3 修訂 4 (c) 的路徑規則（合併前核准頁第 1 節的第一項出入）作廢。**不變的**：中間文件的其他欄位與排版、`roundtrip` 寫回不同時報錯（退出碼 4）、引用的檔不在照樣開與存、`.gitattributes`、操作表的形。動工前核准（第 16.9 節）的範圍改變，修訂 3 再交核准；**核准前不動程式**。

### 17.1 工具只在內容路徑裡運作

資料庫文件與 `weapon` 指的檔，在工具裡都是「內容根＋內容路徑」（`engine/modules/asset/include/engine/asset/ContentPath.hpp` 的內容路徑：相對、`/` 分隔、逐位元組比）。

| 用到路徑的地方 | 用的 Engine 函式 | 現在的程式（拿掉） |
|---|---|---|
| **宿主路徑進來（唯一一處）**：讀中間文件、寫到另一個路徑、選武器檔時作者給的檔（對話框或命令列） | **E2** `GYO::Engine::IO::FS::NativePathWithin(utf8Candidate, utf8Root) -> IOResult<std::string>`（`engine/core/io/include/engine/io/fs/NativeFileSystem.hpp`，T3 `497fc559a`；`IsNativePathWithin` 抽出的同一份解析），再過 `IsRelativeContentPath` | `NormalPath`、`ItemDatabase.cpp` 的 `IsAbsolute` |
| 讀：文件裡的 `weapon` 換成內容路徑（`parentPath`＝文件的內容路徑） | `ResolveReferencePath` | `ResolveReference`、`CheckReference`（`ItemDocument.cpp:78` 的呼叫也拿掉） |
| 寫：內容路徑換成文件裡的 `weapon` | **E1** `ReferencePathTo` | `ReferenceTo` |
| 讀寫檔、查檔在不在（`MissingFile`） | `JoinContentRoot` | 直接用宿主路徑 |
| 判斷是不是同一個檔（未存標記、undo 的比較） | 比內容路徑（逐位元組） | 比 `NormalPath` 的結果 |

- **E2 的結果與錯誤**（`497fc559a` 的契約）：在根下回傳 `/` 串起的名字；根本身回傳空字串，由 `IsRelativeContentPath` 擋掉；根外回 `IOErrorCode::PathEscapesRoot`；空路徑、命名空間前綴、沒有 UTF-8 形的名字回 `InvalidPath`。工具把三種都換成 `InvalidReference` 並說明（「不在內容根下」「不是路徑」「名字不是內容路徑或是內容根本身」），原因保留在 `detail`（AGENTS §1.9：只說發生了什麼）。
- **`References` 留下的**只有格式知識與內容根的取得，不是路徑演算法：`WithWeapons`（把每筆紀錄的 `weapon` 交給 `ResolveReferencePath`／E1，錯誤加上紀錄 id 與欄位名；「哪些欄位是路徑」是中間文件格式的知識，owner 是本工具，P11）；把作者給的宿主路徑交 E2＋`IsRelativeContentPath`、失敗時說明的一個入口函式（只組合 Engine 的兩個呼叫）。（S7：`WithWeapons` 放在 `ItemDatabase.cpp`；S9 審查後拆成讀的 `ResolvedWeapons` 與寫的 `ReferenceFrom`，第 17.8 節。）`Split`、`Append`、`Join`、`SameName`、`MadeAbsolute`、`CheckReference`、`ReferenceTo`、`ResolveReference`、`NormalPath` 全刪。
- `gyo_item_editor_core` 連 Engine 的 asset 與 io 函式庫（AssetBuilder 已這樣用；工具依賴 Engine 不違反層方向，AGENTS §1.3）。

### 17.2 內容根由外面給

照 audio_editor（`tools/audio_editor/src/Operations.cpp:127`、`src/Editor.cpp:130`、`:190-191`）與 T3 修訂 5：**不往上找 `content.json`**。

- **CLI**：`info`、`roundtrip`、`set`、`add`、`remove`（`item.file_*`）加必填參數 `--content <內容根>`；和 AssetBuilder 的 `--content` 是同一個資料夾。
- **視窗**：「File」選單加「Content root...」（資料夾對話框）；啟動時也收 `--content`。換內容根等於換一個新的資料庫（卡片判 IR-4：內容路徑只在同一個根下有意義，留著舊資料庫換根會讓 `weapon` 指到別處）。**S7 實作時改**：原寫「未存時先問，同關窗」；但 `item.open`、`item.new` 現在未存時也不問（`imgui_tool_window` 只有關窗的提問），只給換根加提問會讓三個「換掉資料庫」的操作不一致，所以照 `item.open`、`item.new` 直接換。三者一起加提問列為後續（第 17.7 節）。
- 操作表加 `item.content_root`（GUI 與測試用，`content` 必填；S9 審查後從 `path` 改名，和檔案命令的 `--content`、`item.inspect` 輸出的鍵一致）；`item.open`、`item.save`（給 `path` 時）、`item.set` 的 `weapon` 在沒有內容根時拒絕。
- **沒有內容根，或檔不在內容根底下：讀中間文件、選武器檔、寫中間文件都拒絕並說明**（`InvalidReference`）。名字不是內容路徑的（含 `:`、`\`、控制字元；macOS、Linux 上存在得了）也拒絕。
- **`item.set` 的 `weapon` 值改成宿主路徑**（對話框給的、或命令列相對於工作資料夾的檔），照 T3 `model.set_sound` 的 `sound` 參數。原本相對路徑當「相對於文件」、絕對路徑當宿主路徑，要靠 `IsAbsolute` 分辨，那是工具自寫的路徑規則；改成只收宿主路徑，進來的地方只剩一處。新資料庫還沒有檔時也能選武器（內容路徑只要有根）。
- 視窗顯示 `weapon`：有檔時顯示 E1 寫出的引用（文件裡的樣子），沒有檔時顯示內容路徑。

### 17.3 格式的變更（`gyo.item_db` 的 `weapon`）

左：修訂 2／S6（T3 修訂 4 (c)）；右：修訂 3（Engine `ResolveReferencePath`）。`version` 不升：S6 的規則沒有出貨的文件（#502、AssetBuilder 都未合併）。

| 變化 | 寫法的例子（文件在 `items/items.item_db.json`） |
|---|---|
| **拒 → 收** | `./x.json`、`../weapons/./a.json`（`.` 去掉）；`../weapons/x/../a.json`、`../x/../weapons/a.json`（`..` 退一段） |
| **收 → 拒** | 含 `:` 的：`../weapons/a:b.json`（S6 只把第二個字元是 `:` 的當磁碟代號；F-10 記的那件）；含控制字元（0x00–0x1F）的；`..` 超過**內容根**的：`../../outside.json`（S6 只查到磁碟的根） |
| **收 → 拒** | 解析成內容根本身的：`..`（S6 收、解析成內容根資料夾，之後當「檔不在」標出；Engine 解析成空，拒） |
| **不變（都拒）** | 空字串、以 `/` 開頭、含 `\`、有空段（`a//b`、結尾 `/`）、`C:/…` |
| **寫出的形式不變** | 開頭的 `..` 加名字（現在由 E1 算），例 `../weapons/nailer_v2/weapon.json` |
| **寫中間文件時新拒絕的** | 文件或武器檔在內容根外；名字不是內容路徑的檔 |
| **CLI 寫法的變更**（不是格式） | `info`、`roundtrip`、`set`、`add`、`remove` 都要 `--content <內容根>`；`set <文件> <id> weapon <值>` 的值改成**宿主路徑**（絕對、或相對於工作資料夾），原本的相對路徑是「相對於文件」——例：工作資料夾是內容根時，原本寫 `'"../weapons/a/weapon.json"'`，現在寫 `'"weapons/a/weapon.json"'`；文件裡寫出的仍是 `../weapons/a/weapon.json`。視窗啟動改成 `gyo_item_editor [[<文件>] --content <內容根>]`（S9：照命令的方式解析，`--content` 位置不拘） |

- 同一個檔現在可以有幾種寫法（`../weapons/a.json` 與 `../weapons/./a.json`）。工具讀中間文件時就解析成內容路徑，寫中間文件時一律寫 E1 的最短形，所以 `roundtrip` 對非最短形的手寫檔報「寫回不同」（退出碼 4），這是預期的（照第 16.2 節排版手寫的檔仍逐位元組相同）。
- 第 16.4 節表的路徑一列改成：「`weapon` 由 `ResolveReferencePath` 解析（`parentPath`＝文件的內容路徑）｜✔（讀寫中間文件時）｜✔（同一個函式、同一個 `parentPath`；內容根＝`--content`）」。AssetBuilder 讀中間文件時用同一個函式（F-8 抄過去時一起帶）。

### 17.4 判定、測試、突變

- **判定**：IE-1′～IE-5′ 不變，fixture 與測試放在一個內容根底下；加 **IE-7″**：讀中間文件、寫到另一個路徑、選武器檔，檔在內容根外或名字不是內容路徑時拒絕，檔案位元組不變；文件放在內容根下不同層，`weapon` 都照文件的內容路徑解析與寫出。
- **測試**：`tests/item_editor/fixtures/shipped/` 已是內容根的形（`items/`、`weapons/`），當內容根用；CLI 測試、打包驗收 `build/acceptance/item_editor/checks.json` 加 `--content`；GUI 測試先設內容根。只解析文字的 `DocumentTests` 不受影響。路徑寫法本身的逐例測試在 Engine（`ContentPath`、E1、E2 的測試屬 T3／#501），工具不重測。
- **突變**（`tests/item_editor/mutations.json`，D184 範圍 A）：
  - **拿掉 6 個**（判斷搬到 Engine、程式刪掉）：`item-db-path-absolute`、`item-db-path-backslash`、`item-db-path-dot-kept`、`item-db-path-inner-up-kept`、`item-db-path-above-root`、`item-db-path-not-normal`。
  - **改寫 2 個**（find 換到新程式）：`item-db-weapon-relative-to-cwd` → 解析時 `parentPath` 用錯（給內容根而不是文件的內容路徑）；`item-db-missing-not-refreshed` 照舊判斷、find 換位置。（S8 實作：前者改名 `item-db-weapon-read-from-root`，舊名說的「工作資料夾」已不存在；後者 find 不變、殺它的案例換成新測試。）
  - **新加 4 個**（工具自己的判斷）：`item-db-outside-root-accepted`（入口不擋根外的檔）、`item-db-host-name-accepted`（入口不過 `IsRelativeContentPath`）、`item-db-weapon-written-from-root`（寫中間文件時寫內容路徑而不是 E1）、`item-db-missing-not-joined`（查檔在不在時不接內容根）。
  - **不變 8 個**（S8 實作：其中 `-missing-weapon-refused`、`-write-other-file` 的 find 跟著 `Write` 的新程式換位置，判斷不變）：`item-db-version`、`-unknown-field-kept`、`-id-duplicate`、`-color-range`、`-roundtrip-layout-accepted`、`-missing-weapon-refused`、`-undo-short`、`-write-other-file`（測試換成內容根下的 fixture，find 不變也重跑）。
  - 計 14 個，本機全跑。拿掉的 6 個與改寫的 2 個照「改判定的檢證」五點寫進 dev_log。（S9 審查後加 3 個，計 17 個，第 17.8 節。）
  - **Linux 完整重跑**（合併前）：範圍從 merge `497fc559a` 之後的 diff 判（第 17.5 節），E1／E2 的突變屬 #501；條數到時算出，**開跑前先問主會話**（條數、段數、資源）。
- **重跑**：L1、打包（`package` label）、Linux 完整重跑都在修正後重跑；合併前核准頁第 2、3 節連改好的程式重看。審查：設計審查與純淨 Code Review（Opus／high，同 2b）只看修訂 3 的 diff。

### 17.5 拆步、估時、停止條件

```text
v8-arch-gyo2-item-editor 修訂 3（同一個 PR，#502；在 #501 之後合併）
├─ S7-base 接基礎 ······ fetch＋一般 merge T3 的 `497fc559a`（E1／E2） ···································· Opus／high
├─ S7 路徑改寫 ········· 內容根、入口、讀寫改用 Engine、References 刪路徑演算法、CLI／操作表／視窗 ··· Opus／high
├─ S8 測試與突變 ······· fixture 當內容根、CLI 與 GUI 測試、打包驗收、突變 6 刪 2 改 4 加 ············ Opus／high
└─ S9 審查與重驗 ······· 兩份審查（diff）、L1、打包、Linux 完整重跑、合併前核准頁重寫 ················ Opus／high
```

| 步 | 估時 |
|---|---|
| S7-base | 0.5 h（試合：只有 `config/tools.csv` 衝突，`item_editor` 與 `model_viewer` 兩行都留） |
| S7 | 3～4 h |
| S8 | 2～3 h |
| S9 | 3～4 h（含等 CI 與 Linux） |
| **修訂 3 計** | **8.5～11.5 h** |
| **卡片總計** | 修訂 2 的 26～34 h ＋ 修訂 3 ＝ **34.5～45.5 h**（中間值 40 h）；實際牆鐘至今約 10 h（12-12 15:06～12-13 01:00，含等 CI） |

- **停止條件**：卡片總計超過 **60 h**（中間值的 1.5 倍）或單一問題超過 2 小時；E1／E2 以外還要改 Engine 的公開介面 → 停、回報（同 T3 第 8 節）；merge `497fc559a` 除了 `config/tools.csv` 還有衝突，或衝突在 item_editor 以外要判內容 → 停、回報。
- **上段／下段：上段**。根據：資料形式（中間文件 `weapon` 收與拒的寫法改變）、用到 Engine 新公開介面。
- **模型／檔位**：實作者、設計審查、純淨 Code Review 都是 Opus／high（2b）；純淨 Code Review 報告寫明和實作者同模型。
- **先後**：基礎（E1、E2）在 #501 的 `497fc559a`（主會話 12-13 轉）；S7-base 用一般 merge 接（不 rebase、不 cherry-pick）。這個 commit 帶著 T3 的 model_viewer 全部程式，**#501 合併前 #502 的 diff 會連 T3 一起顯示**；#501 合併後再 merge 一次 `origin/gyo2`，diff 只剩本卡。**#502 在 #501 之後合併。**
- **審查與突變的範圍**：一律從 merge `497fc559a` 之後算（`git diff <merge commit>..HEAD`），不審 T3 的檔；本機突變只跑 `tests/item_editor/mutations.json`。Linux 完整重跑的選入範圍也以 merge 之後的 diff 判（E1／E2 的突變屬 #501），條數到時算出、開跑前先問主會話。

### 17.6 待開卡清單的變動

| # | 變動 |
|---|---|
| F-10 | **不做了**（修訂 3）：路徑由 Engine 提供，兩個工具都不留自己的路徑演算法，沒有「工具共用路徑函式庫」要抽。原本一起列的 `FileAccess`（讀寫、原子替換、stamp）與視窗的 `InputString` 兩份重複，不在這次的指示內；是否另立一項交主會話判（第 17.7 節） |
| F-8 | 補：AssetBuilder 讀中間文件的 `weapon` 用 `ResolveReferencePath`，`parentPath`＝文件的內容路徑（第 17.3 節） |

### 17.7 交主會話判的（12-13 主會話已判）

依據：使用者的原則「工具的基礎功能用 Engine 的；Engine 有就用，缺的補進 Engine；工具之間不另建共用函式庫」（HANDOFF `-1213-tools-paths-engine-only`）。

1. **`InputString`：這次換掉，不開待開卡**。Dear ImGui 自己有 `misc/cpp/imgui_stdlib.h/.cpp`（`ImGui::InputText(label, std::string*)`、`InputTextMultiline`，內部同樣用 `CallbackResize`）。`plugins/imgui/CMakeLists.txt` 的 `gyo_imgui` 加 `imgui_stdlib.cpp` 並公開它的 header 路徑；item_editor 與 audio_editor 的 `InputString`、`ResizeString` 刪掉，改用 `ImGui::InputText(label, &text)`。model_viewer（T3）由主會話通知 T3 自己換。**voxel_map_editor**（`tools/voxel_map_editor/src/gui/EditorWindow.cpp:115-127`）也有同一份：回報後主會話 12-13 判這次一起換掉（它的突變沒有落在這個檔的）。
2. **`FileAccess`：不開待開卡**。逐一檢查（`tools/item_editor/src/FileAccess.cpp`）：

   | 函式 | 內容 | 判 |
   |---|---|---|
   | `ReadText` | `NativeFileUri` 把路徑換成 URI，`Helpers::ReadAllBytes`（帶 16 MiB 上限）讀，錯誤換成 `ReadFailed` | 一個 engine/io 呼叫＋錯誤轉接（`NativeFileUri` 是呼叫 engine/io 的必要形式，不是工具的判斷）；上限是工具對自己文件大小的設定。**留** |
   | `WriteTextReplacing` | `NativeFileUri`＋`Helpers::WriteFileAtomically`（`createParentDirectories`），錯誤換成 `WriteFailed` | 原子替換是 engine/io 的，工具只傳選項。**留** |
   | `StampOf` | `NativeFileUri`＋`Helpers::ProbeFileStamp`，錯誤換成 `ReadFailed` | 同上。**留** |
   | `Exists` | `NativeFileUri`＋`NativeFileSystem::Exists`，錯誤換成 `ReadFailed` | 同上。**留** |

   四個都沒有超過「呼叫 engine/io＋換錯誤」的邏輯（沒有組合多個檔案操作、沒有自己判斷檔案狀態），是工具自己的錯誤轉接，不搬、不改 Engine 公開介面。
3. **`item.set` 的 `weapon` 改收宿主路徑**：照 T3 `model.set_sound` 對齊；宿主路徑只從這一處進來，不保留「相對於文件」的寫法。CLI 寫法的變更列在第 17.3 節。
4. （S7 實作時加，待判）`item.open`、`item.new`、`item.content_root` 在未存時都直接換掉資料庫，視窗沒有提問（第 17.2 節）。是否三者一起加「未存時先問」，交主會話判；不在本卡做。選了和目前相同的內容根也一樣清空（S9 設計審查指出比 open／new 更容易誤觸）。
   **主會話 12-13 判**：提問這次不加。model_viewer（T3）也有同樣的問題，兩個工具一起做，由主會話記在〈後續小事〉（觸發：下一次改任一工具的檔案操作 UI）。「相同的根也清空」這次修：根相同時（E2 給空的名字，寫法不同也算）資料庫不動，補測試與突變 `item-op-same-root-cleared`。

### 17.8 S9 審查後的修正（12-13）

設計審查與純淨 Code Review（都是 Opus／high；純淨審查和實作者同模型）看 `196a16271..64580ed1c`。修正：

| 審查的指出 | 改了什麼 |
|---|---|
| 純淨 1：`weapon` 在資料庫裡依方向有三種意思（`Set` 收宿主路徑、讀出是內容路徑） | **宿主路徑換成內容路徑的地方移到操作層**（`Operations.cpp` 的 `OpenFile`、`Open`、`Save`、`HeldValue`）。`ItemDatabase` 只收內容路徑：`Open(root, path)`、`SaveAs(path)`、`Set` 的 `weapon`。這仍是「宿主路徑只從 `ContentPathOf` 一處進來」，位置從資料庫移到邊界 |
| 純淨 3：寫的方向（E1）失敗其實到不了 | `ReferenceFrom` 對 E1 的結果 `GYO_ASSERT`（兩邊都是內容路徑，一定有引用）；讀的方向保留 `InvalidReference` |
| 純淨 4／設計 9 的一部分：鍵名 `path` 與 `content` 不一致 | `item.content_root` 的參數改 `content` |
| 純淨 6／設計 8：視窗參數手寫解析 | 視窗的字照命令的方式解析（`Shell::ArgumentsFromCommandLine`，文件是可省的位置參數、`--content` 必填）；第一個字不是命令又沒有 `--content` 時，照舊報「unknown command」 |
| 純淨 7／設計 4：根本身的訊息不對 | `ContentPathOf` 對根本身另給「the content root itself」；名字不是內容路徑時 `detail` 附上算出的名字 |
| 純淨 8：多行輸入兩份、`80` 兩次；GUI 自己算引用 | GUI 加 `TextInput`；資料庫加 `WeaponReference`（有檔時是 E1 的引用、沒檔時是內容路徑），GUI 改用它 |
| 純淨 9：`NoFile` 重複 | 抽成 `NoFile()` |
| 純淨 10：`ContentPathOf` 的測試放在資料庫測試；GUI 測試用 `.string()` | 拆成 `tests/item_editor/ReferenceTests.cpp`；GUI 測試改 `Utf8()` |
| 設計 1：`item.set` 的 `weapon` 轉換沒有突變守 | 加 `item-op-weapon-held-as-given` |
| 設計 2：`item.new` 保留根、`item.content_root` 換新資料庫，都沒測試 | OperationsTests 加一案；加 `item-op-new-drops-root` |
| 設計 3：core 還連 `GYO::OS` | 拿掉（core 已不用 OS 層） |
| 設計 5：`Open` 註解說 `detail` 都以內容路徑開頭 | 改成只說 `InvalidDocument`、`InvalidReference` |
| 設計 7：兩處重測 Engine 規則 | `./a/../b` 與三種寫法的迴圈拿掉，只留一種寫法與「超過根、錯誤帶紀錄 id」 |
| 設計 10：寫到指定路徑、而那就是自己的檔時不查磁碟上的變更 | `SaveAs` 給自己的內容路徑時走 `Save`；加 `item-db-save-as-own-unchecked` |
| 設計 13：用 `--content` 啟動但沒給文件時狀態列文字不準 | 有根、沒根各給一句 |
| 設計 14、15：dev_log 的分類、README | 照指出改 |

不改的（理由）：

- **純淨 2（格式層再檢查 `weapon` 的寫法）**：使用者的決定是「工具裡不留自己的路徑演算法」，寫法的判斷只在 Engine 一份（第 17.1 節）。非最短形的手寫檔再寫出時改寫成最短形、`roundtrip` 報不同，已在第 17.3 節寫明是預期。
- **純淨 5／設計 12（`roundtrip` 讀兩次檔）**：`roundtrip` 是「讀檔→寫回→比位元組」的檢查，第二次讀是比較的基準；兩次之間被改只會讓它報不同，不會寫壞檔。
- **純淨 4 的其餘部分／設計 11（`item.content_root` 不檢查資料夾在不在）**：AGENTS §3 不加防誤用的守衛；給錯的根，讀寫中間文件時由 `ContentPathOf` 或讀寫報錯。和 audio_editor 不一致的地方記在這裡。
- **設計 6（`-missing-not-joined` 靠工作資料夾不是內容根）**：unit test 在 build 目錄跑，穩定殺掉。
- **設計 16（E2 對最後一個名字不解析大小寫）**：屬 E2 的契約（#501），轉主會話。主會話 12-13 判：轉 T3，照 Godot（`file_access_windows.cpp:192`、`file_access_unix.cpp:112`）在大小寫和磁碟不同時報錯、不自動改正；等使用者定 E2 的 A／B 後 T3 改。本卡等 T3 的新 commit 出來再 merge，把那個錯誤換成 `InvalidReference` 並補測試。

## 18. 修訂 4：交互模式 A，拿掉內容根（2026-12-13；**上段：資料形式的判定改變**；12-13 主會話核對放行）

### 18.1 依據

- **使用者的決定**：12-13 選工具交互模式 A，原話「工具交互模式選 A」。HANDOFF `v8-arch-gyo2-1213-tools-mode-a-499-ea`（gyo2 `7ec182f42`）。
- **研究卡**：#511 的 `tools-interaction-research.zh-Hant.md` 第 6.1、7、8 節。
- **前提**：使用者原話「獨立的工具沒有Engine asset 管理的能力」。素材管理（內容根、catalog、id、引用合不合法）只在 AssetBuilder 一處；其他工具只讀寫自己的中間文件，不知道內容根。
- **核准的範圍**（主會話轉）：Engine 新增的公開介面只有兩個，IO 層的「宿主路徑相對化」與 OS 層的「取得磁碟上實際檔名」，後者歸 AssetBuilder 卡；撤回 E1、E2。本卡只用前者，**不另寫一份**。修訂 3（第 17 節）的路徑做法全部作廢；非路徑的部分保留（第 18.3 節）。

### 18.2 改成什麼

| 地方 | 修訂 3（`a8179b176`，拿掉） | 修訂 4 |
|---|---|---|
| 內容根 | CLI `--content`、選單「Content root...」、`item.content_root`、`ItemDatabase` 的 `root_`／`ContentRoot()`、`References.hpp/.cpp`（`ContentPathOf`、`IsContentRoot`） | **全部拿掉**。`References.hpp/.cpp` 與 `tests/item_editor/ReferenceTests.cpp` 刪掉 |
| 文件 | 內容路徑；宿主路徑經 E2 換成內容路徑 | **宿主路徑**（作者從對話框或命令列給的檔）。`ItemDatabase` 持有文件的宿主檔，`Path()` 與 `File()` 合成一個 |
| 讀 `weapon` | `ResolveReferencePath(文件的內容路徑, 引用)` | 文件所在的資料夾接上引用，用 Engine 既有的 `IO::Path::Parent`、`RemoveDotSegments`（`engine/core/io/include/engine/io/path/PathUtils.hpp:26`、`:30`）解析成宿主路徑。**和 T3 修訂 6 的 `ResolveReferences` 用同一組函式、同一種接法**；T3 推出後照它對齊 |
| 寫 `weapon` | E1 `ReferencePathTo` | **T3 修訂 6 的 IO 層相對化函式**（研究卡暫名 `RelativeNativePath`）：從文件所在的資料夾到武器檔。算不出相對路徑時（例：Windows 上不同磁碟），寫中間文件被拒（`InvalidReference`，帶紀錄 id），檔案不動。S9 的 `GYO_ASSERT` 改回 `Result`：當時兩邊都是內容路徑、一定算得出，現在不是 |
| `item.set` 的 `weapon` | 宿主路徑，經 `ContentPathOf` 換成內容路徑 | 宿主路徑（絕對、或相對於工作資料夾），**照收不換**。和 T3 `model.set_sound` 對齊（第 17.7 節第 3 點照舊）。如果相對化函式要求絕對路徑，入口用 T3 修訂 6 的同一種方式補成絕對路徑；那要用到 Engine 已有的函式以外的東西時，停下回報 |
| 檔在不在 | `Exists(JoinContentRoot(根, 內容路徑))` | `Exists(宿主路徑)` |
| 是不是同一個檔 | 比內容路徑 | 比解析後的宿主路徑，照 T3 修訂 6 的比較 |
| 引用合不合法（`:`、`\`、走出內容根） | 工具讀寫時拒絕 | **工具不判**，交 AssetBuilder（研究卡第 6.1 節「判斷的歸屬」）。工具照接；接出的檔不在時，照 IE-3′ 標出、不拒。`..` 超過檔案系統的根（`RemoveDotSegments` 的 `escapedAboveRoot`）的照 T3 修訂 6 處理 |
| 操作表 | 19 個，含 `item.content_root`；檔案命令與 `item.inspect` 有 `content` | **18 個**：拿掉 `item.content_root`；檔案命令與 `item.inspect` 拿掉 `content`；`item.new` 是一個沒有檔的新資料庫 |
| 視窗 | 選單有「Content root...」；`gyo_item_editor [[<文件>] --content <內容根>]` | 選單拿掉「Content root...」；啟動 `gyo_item_editor [<文件>]`（仍用 Shell 的命令列解析，S9 的做法）。`weapon` 欄位旁顯示寫出的引用文字：有檔時是相對於文件的引用，沒檔時是宿主路徑。這是研究卡第 6.1 節對「錯誤晚發現」的減輕 |
| 對話框的起始位置 | `JoinContentRoot` | 文件的宿主檔、武器的宿主檔、文件所在的資料夾 |

- **Engine 依賴**：只用 T3 修訂 6 的相對化函式，加上既有的 `Parent`、`RemoveDotSegments`、`Exists` 與讀寫。**不新增 Engine 介面**。E1、E2 的撤回隨 merge T3 修訂 6 進來，本卡不另外 revert。
- **`gyo_item_editor_core` 的連結**：不再用 `GYO::Asset`。core 只連 Base、Json、IO、Shell；如果相對化函式在 IO 以外，照它所在的層連。

### 18.3 保留的（非路徑，S9 的修正）

- 視窗參數照舊用 Shell 的命令列解析：文件是可省的位置參數，多給的字照樣拒。拿掉 `--content` 之後，「第一個字沒有 `--content` 就報 unknown command」的判斷，改回修訂 2 與 audio_editor 的判法：第一個字不是命令時，以 `.json` 結尾才當文件，否則報 unknown command（`tools/audio_editor/src/Main.cpp:85` 的 `ClassifyPath` 同類）。CLI 的 `unknown_command` 檢查保留。
- 寫到指定路徑、而那就是自己的檔時，走 `Save` 的磁碟變更檢查（`item-db-save-as-own-unchecked`）。
- `NoFile()`、`TextInput`、`imgui_stdlib`（三個工具），以及讀寫兩個方向分開。
- 「相同的根不清空」（`IsContentRoot`）隨內容根一起拿掉。

### 18.4 格式的變更（`gyo.item_db` 的 `weapon`）

`version` 不升：修訂 3 的規則沒有出貨的文件。

| 變化 | 說明 |
|---|---|
| **寫出的文字** | 文件和武器檔都在同一個資料夾樹下時，和修訂 3（E1）**逐字相同**，例 `../weapons/nailer_v2/weapon.json`。研究卡第 6.1 節：AssetBuilder 照舊用 `ResolveReferencePath` 解析 |
| **工具讀時：拒 → 收** | 修訂 3 在工具裡拒絕的寫法（含 `:`、`\`、控制字元、`..` 超過內容根、指到內容根本身），工具不再判，交 AssetBuilder。接出的檔不在，就照 IE-3′ 標出 |
| **工具寫時：新拒絕的** | 只有「算不出相對路徑」 |
| **CLI 寫法** | 所有命令拿掉 `--content`。`set` 的 `weapon` 值仍是宿主路徑（同修訂 3）。視窗啟動 `gyo_item_editor [<文件>]` |

### 18.5 判定、測試、突變

- **判定**：撤 IE-7″（內容根）。改成 **IE-7‴**：`weapon` 的引用相對於文件本身。讀時以文件所在的資料夾解析；寫時從文件所在的資料夾相對化；寫到另一個位置時，引用跟著重算；算不出相對路徑時拒絕，檔案不動。IE-1′～IE-5′ 不變。
- **測試**：
  - fixture 不必是內容根的形（`shipped/` 的 `items/`、`weapons/` 照舊可用）。
  - CLI 測試與打包驗收（`build/acceptance/item_editor/checks.json`）拿掉 `--content`；GUI 測試拿掉根。
  - 刪 `ReferenceTests.cpp`。
  - 相對化與解析的逐例屬 T3 修訂 6 的 Engine 測試，工具不重測。工具只測「有沒有呼叫、文件的資料夾有沒有給對、寫到別處時有沒有重算」。
- **突變**（`tests/item_editor/mutations.json`，18 → 12）：
  - **拿掉 6 個**（判斷隨內容根拿掉）：`item-db-outside-root-accepted`、`-host-name-accepted`、`-missing-not-joined`、`item-op-weapon-held-as-given`、`item-op-new-drops-root`、`item-op-same-root-cleared`。
  - **改寫 2 個並改名**：
    - `-weapon-read-from-root` → `item-db-weapon-read-from-cwd`：讀時不接文件的資料夾。
    - `-weapon-written-from-root` → `item-db-weapon-written-as-host`：寫出宿主路徑，不相對化。
  - **不變 10 個**（find 跟著程式換位置的照換）：`-version`、`-unknown-field-kept`、`-id-duplicate`、`-color-range`、`-missing-not-refreshed`、`-roundtrip-layout-accepted`、`-missing-weapon-refused`、`-undo-short`、`-write-other-file`、`-save-as-own-unchecked`。
  - **算不出相對路徑**：要看 T3 函式在 POSIX 上有沒有失敗的例子。沒有的話測不到，不加突變，記為缺口（測試裡不寫平台巨集，S9 的教訓）。
  - **改判定的檢證**照五點寫進 dev_log。「引用不走出內容根」改由兩處守：Engine `ResolveReferencePath` 的測試與突變（`tests/common/asset/mutations.json` 的 `ar-ref-above-root`、`ar-ref-absolute`），以及 AssetBuilder 讀 `gyo.item_db` 時（AB-items，未開工）。
- **實作時的偏離**（12-13，dev_log〈S10-base、S10、S11〉）：
  - 突變實際是 18 → **16**：
    - `item-op-weapon-held-as-given` 保留，因為 `item.set` 仍然把宿主路徑轉成 `AbsolutePath`；
    - 照 T3 加 `item-db-absolute-reference-taken`、`item-db-above-root-taken`、`item-ref-given-not-absolute`；
    - `-missing-not-joined` 拿掉。
  - 文件的資料夾照 T3 審查修正用 `<文件>/..`（交給 `RemoveDotSegments`），不用 `Path::Parent`。
  - 兩件都沒有用到新的 Engine 介面。
  - 設計審查補出的四件：
    - `References.hpp/.cpp` 沒有刪，改成只放 `AbsolutePath`，和 T3 同形；
    - core 多連 `PRIVATE GYO::OS`（`AbsolutePath` 與讀時判斷絕對路徑用 `OS::Files`）；
    - `AbsolutePath` 的測試放在 `OperationsTests`；
    - 「算不出相對路徑」照 T3 加了只在 Windows 跑的測試（執行時判斷），宣告原寫「記為缺口」。突變仍不加，因為 POSIX 殺不掉。
- **重跑**：
  - 本機：推送前跑完整的 `ctest -L "cpu|shader"`。
  - L1、打包。
  - Linux 完整重跑：範圍從 merge T3 修訂 6 之後的 diff 判，**開跑前先問主會話**。
  - 審查：設計審查與純淨 Code Review（都是 Opus／high）只看修訂 4 的 diff，不審 T3 的檔。
  - 合併前核准頁：用最後的程式重寫第 2、3 節。

### 18.6 拆步、估時、停止條件

```text
v8-arch-gyo2-item-editor 修訂 4（同一個 PR，#502；在 #501 之後合併）
├─ S10-base 接 T3 ······ fetch＋一般 merge T3 修訂 6 的 commit（帶 E1／E2 撤回、相對化函式） ············· Opus／high
├─ S10 拿掉內容根 ······ 第 18.2 節：References 刪、ItemDatabase 改宿主路徑、讀寫接相對化、操作表／CLI／視窗 ··· Opus／high
├─ S11 測試與突變 ······ 第 18.5 節：測試改宿主路徑、CLI 與驗收拿掉 --content、突變 6 刪 2 改 ··················· Opus／high
└─ S12 審查與重驗 ······ 兩份審查（diff）、本機全測、L1、打包、Linux 完整重跑（先問）、核准頁重寫 ·········· Opus／high
```

| 步 | 估時 |
|---|---|
| S10-base | 0.5 h（衝突預期只在 T3 撤回 E1／E2 的地方；本卡沒改 Engine） |
| S10 | 2～3 h |
| S11 | 2 h |
| S12 | 3～4 h（含等 CI 與 Linux） |
| **修訂 4 計** | **7.5～9.5 h** |
| **卡片總計** | 修訂 3 為止的 34.5～45.5 h ＋ 修訂 4 ＝ **42～55 h**（中間值 48.5 h）；牆鐘至今約 24 h（12-12 15:06～12-13 14:53，含等 CI 與暫停） |

- **停止條件**：
  - 卡片總計超過 **60 h**（修訂 3 定的上限，照舊），或單一問題超過 2 小時。
  - 要用到 T3 修訂 6 的相對化函式以外的新 Engine 介面。
  - T3 的函式契約和第 18.2 節的接法對不上，要改格式或改 IE-7‴。
  - merge T3 修訂 6 時，在 item_editor 以外有要判內容的衝突。
- **上段／下段：上段**。根據：資料形式（工具讀 `weapon` 時收與拒的寫法改變）、CLI 介面改變、用到 Engine 的新公開介面。
- **模型／檔位**：實作者、設計審查、純淨 Code Review 都是 Opus／high；純淨審查報告寫明和實作者同模型。
- **先後**：程式等 T3 推出修訂 6 的 commit（主會話通知），merge 之後才動。#502 在 #501 之後合併。

### 18.7 交主會話判的

1. **用詞 (b)**：介面上的 save／open 字樣，目前有操作名 `item.open`、`item.save`、`item.new`，選單 Open、Save、Save as，以及程式註解。研究卡沒有談這件事。
   - 卡片的建議：操作名與選單照舊。它們是編輯器對作者的介面，Blender、Godot 編輯器、audio_editor 都用 Open／Save。
   - 中文文件與回報的敘述，照「讀寫中間文件」寫。
   - 要不要改名，或交給 T3／工具宣告的共同條款一起定？
   - **主會話 12-13 判：照舊**。操作名 `item.open`、`item.save`、`item.new`，選單 Open／Save／Save as 都不改，也不必等工具宣告的共同條款。理由：這是工具介面的名字，Blender、Godot 編輯器、audio_editor 都用 open／save；使用者說的「讀寫中間文件」指中文敘述的用詞，不是操作名。中文文件照「讀寫中間文件」寫。

### 18.8 S12 審查後的修正（12-13）

設計審查與純淨 Code Review（都是 Opus／high；純淨審查和實作者同模型）看 `0fdfba957..f0257c1ef`。

修正：

| 審查的指出 | 改了什麼 |
|---|---|
| 設計 1／純淨 3 的一部分：`SaveAs` 用字面比對判斷「存回自己的檔」，同一個檔換一種寫法（大小寫、連結、`..`）就繞過磁碟變更檢查 | 改用 Engine 既有的 `IO::FS::IsNativePathWithin(file, file_)`，它照 OS 解析名字。測試加一種寫法（`items/../items/`），突變加 `item-db-save-as-own-by-text` |
| 設計 3：武器對話框在沒有武器時，起始位置是文件檔本身 | 改成文件所在的資料夾（`IO::Path::Parent(File())`），照第 18.2 節 |
| 設計 4：缺「寫到別處時引用沒重算」的突變 | 加 `item-db-save-as-written-from-old-file` |
| 設計 5：偏離沒記全 | 補進第 18.5 節「實作時的偏離」 |
| 設計 6／純淨 4：算不出相對路徑時，畫面默默顯示宿主路徑，存檔才被拒 | `WeaponReference` 改回 `Result`，和寫檔用同一個 `ReferenceFrom`；視窗在這種情況把武器標成「no path from the document's folder」 |
| 設計 7：`-weapon-read-from-cwd` 其實是被「超過根」殺掉的 | 測試加同資料夾的引用 `w.json`，expect 改成比對解析出的值 |
| 設計 8：`-absolute-reference-taken` 的 expect 只在 POSIX 成立 | 改成 `([A-Za-z]:)?/` |
| 設計 11：help 範例和 README 的說法 | help 範例改 `weapons/a/weapon.json`；README 改成「拒的是不能當相對於文件資料夾的路徑的寫法」 |
| 純淨 8 的一部分：`info`、`roundtrip`、`set` 等回報用原始參數 | 改用正規化後的 `File()` |

不改的，以及理由：

- **純淨 1／設計 13：`AbsolutePath`、`FolderOf`、讀寫的換算和 model_viewer 逐字重複，應該是 Engine 的一組公開函式。** 要新增 Engine 介面，超出 A 核准的範圍（第 18.1 節），兩個工具也要一起改。轉主會話。
- **純淨 2／設計 2：讀時用 `OS::Files::IsAbsolutePath`，判斷依執行的平台而不同。** 例：`/x` 在 Windows 不算絕對路徑，`C:/x` 在 POSIX 不算。讀和寫也不是同一個核心（寫走 `RelativeNativePath` 的 `Lexical`）。這是 T3 的寫法，兩個工具共有。改法（和平台無關的格式規則，或完全不判、交 AssetBuilder）要一起定，轉主會話。
- **設計 10：一筆引用是絕對路徑或超過根，整份文件就打不開。** 和 T3 共有，轉主會話。
- **純淨 3 的其餘部分：用值型別（例 `HostPath`）讓 `ItemDatabase` 只收正規化過的路徑。** 正規化在操作層一處做，和 T3 同形；改型別要兩個工具一起，轉主會話一併看。
- **純淨 5：用 `.json` 分辨命令和文件。** 這是第 18.3 節照修訂 2 與 audio_editor 定的。改成「不是命令就當文件」的話，打錯的命令會被當成要開的文件。
- **純淨 6：只在 Windows 跑的測試，在其他平台算成通過。** doctest 沒有執行時的 skip；照 T3 的寫法在執行時判斷（AGENTS 不准在測試寫平台巨集）。
- **純淨 7：`<misc/cpp/imgui_stdlib.h>` 綁 Dear ImGui 的目錄。** 主會話 12-13 定以 T3 的寫法為準。
- **純淨 8 的其餘部分：輸出鍵 `path` 和 `File()` 名字不同。** `path` 是操作參數的鍵，`inspect` 的輸出沿用；不改名。
- **設計 9：`Exists` 對資料夾也是真。** 引用指到資料夾屬於 AssetBuilder 要判的寫法。
- **設計 12：`item.save` 不查副檔名，model_viewer 會查。** 修訂 4 之前就是這樣；要不要補（AGENTS §3 不加防誤用的守衛）一起轉主會話。

## 19. 修訂 5：路徑換算用 Engine IO 的函式，壞的引用不擋開檔（2026-12-13；**上段：資料形式的判定改變**；12-13 主會話核對放行）

### 19.1 依據

- 使用者 12-13 定：兩個工具逐字重複的路徑換算，收進 Engine IO，做成一組公開函式。原話「照建議」，HANDOFF `v8-arch-gyo2-1213-tools-path-helpers-engine-io`。
- 函式由 T3 在 #501 的修訂 7 寫並加測試。本卡只用，**不另寫**。
- 主會話對第 18.8 節轉交的 4 件的判定：
  - (1) 引用是不是絕對路徑，改成和平台無關：以 `/`、`\`、磁碟代號開頭的，在所有平台上都不合法。這條規則放進 Engine 那組函式。
  - (2) 有一筆引用壞掉時，整份文件仍要能打開：壞的引用保留原文並標出來。
  - (3) 不做 `HostPath`。
  - (4) 不補副檔名檢查。

### 19.2 改成什麼

| 地方 | 修訂 4（`f514e749c`） | 修訂 5 |
|---|---|---|
| 作者給的檔 → 宿主路徑 | 工具的 `AbsolutePath`（`References.cpp`） | Engine IO 的函式。`References.hpp/.cpp` 刪掉 |
| 文件的資料夾、讀引用 | 工具的 `FolderOf`、`ResolvedWeapons` 裡的 `IsAbsolutePath`＋`RemoveDotSegments` | Engine IO 的函式。絕對路徑的判斷和平台無關（照 (1)） |
| 寫引用 | `RelativeNativePath(武器, FolderOf(文件))` | Engine IO 那組函式裡寫的方向；照 T3 修訂 7 的簽名 |
| 壞的引用（絕對、`\` 或磁碟代號開頭、超過根） | 整份文件 `InvalidReference`，打不開 | **文件照開**。那筆的 `weapon` **保留原文**，列在「壞的引用」清單：紀錄 id、原文、原因，和 `MissingFiles` 並列。視窗標出來，`info` 列出來。寫中間文件時原文照寫，`roundtrip` 照樣逐位元組相同。作者用 `item.set` 換掉（或設 `null`）之後，就從清單拿掉 |
| `item.save` 的副檔名、`HostPath` | 沒有 | 照舊沒有（(3)、(4)） |

- **壞的引用怎麼存**：照 T3 修訂 7 對 model_viewer 的做法對齊（同一個概念、同一種標法）。T3 推出後，對到這裡；兩邊對不上時停下回報。
  - 卡片的初案：`ItemFields` 不改。`ItemDatabase` 每一步的狀態裡，除了紀錄，另存「哪些 id 的 `weapon` 是原文」，和紀錄一起被 undo。
  - 理由：狀態是 memento，標記也要跟著 undo、redo 走。
- **格式**：`gyo.item_db` v1 不變。寫出的文字只在「壞的引用」那幾筆不同，從「打不開」變成「照原文寫回」。
- **Engine**：不新增本卡自己的介面。只用 T3 修訂 7 的函式，加上既有的 `IsNativePathWithin`、`Exists`、讀寫。

### 19.3 判定、測試、突變

- **判定**：
  - IE-7‴ 改成「讀、寫、判斷絕對路徑都經 Engine IO 那組函式」。
  - 新增 **IE-11**：一筆引用壞掉，文件照開、原文保留並標出、照原文寫回；換掉後清單清空。
    - 12-13 審查前稱 IE-8，和第 8 節既有的 IE-8（CLI 與操作表同一條路）重號，改稱 IE-11。
- **測試**：
  - 拿掉工具自己的換算逐例，這些交 T3 的 Engine 測試：`AbsolutePath` 的逐例、絕對與超過根的拒絕、Windows 不同磁碟。
  - 工具只測「有沒有呼叫、文件給得對不對、寫到別處時有沒有重算」（同修訂 4），加上 IE-11。
- **突變**（18 → 約 16，照 T3 的函式落點再定）：
  - **拿掉 3 個**（邏輯移到 Engine）：`item-db-absolute-reference-taken`、`item-db-above-root-taken`、`item-ref-given-not-absolute`。
  - **改寫 find**：`-weapon-read-from-cwd`、`-weapon-written-as-host`、`-save-as-written-from-old-file`、`item-op-weapon-held-as-given`。
  - **新加約 3 個**（IE-11）：
    - 壞的引用讓整份文件打不開；
    - 壞的引用不照原文寫回；
    - 換掉之後仍標成壞的。
  - **改判定的檢證**照五點寫進 dev_log：
    - 放寬的地方：壞的引用從拒絕變成照開。
    - 由誰守：AssetBuilder 讀 `gyo.item_db` 時用 `ResolveReferencePath` 判；Engine IO 那組函式的測試。

### 19.4 拆步、估時、停止條件

```text
v8-arch-gyo2-item-editor 修訂 5（同一個 PR，#502）
├─ S13 接 T3 修訂 7 ·········· 一般 merge；References 刪、換算改用 Engine IO 的函式 ················· Opus／high
├─ S14 壞的引用 ··············· 第 19.2 節：照開、保留原文、標出、照原文寫回、換掉清空；視窗與 info ··· Opus／high
├─ S15 測試與突變 ············· 第 19.3 節 ······································································ Opus／high
└─ S16 審查與重驗 ············· 兩份審查（diff）、本機全測、L1、打包、Linux 完整重跑（T3 之後）、核准頁重寫 ··· Opus／high
```

| 步 | 估時 |
|---|---|
| S13 | 1～1.5 h |
| S14 | 2～3 h |
| S15 | 1.5～2 h |
| S16 | 3～4 h（含等 CI 與 Linux） |
| **修訂 5 計** | **7.5～10.5 h** |
| **卡片總計** | 修訂 4 為止的 42～55 h ＋ 修訂 5 ＝ **49.5～65.5 h**（中間值 57.5 h） |

- **停止條件**：
  - **卡片總計的上限 60 h**（修訂 3 定）。修訂 5 的上半估計會超過，所以這次一起交主會話判：
    - 提高到 70 h；
    - 或照舊 60 h，到了就停下回報。
    - 牆鐘：12-12 15:06 起至 12-13 19:32，含等 CI、等 T3、暫停。
  - 要用 T3 修訂 7 以外的新 Engine 介面。
  - T3 對「壞的引用」的做法和第 19.2 節的初案對不上，要改格式或 IE-11。
  - 單一問題超過 2 小時。
- **上段／下段：上段**。依據：資料形式的判定改變（壞的引用從拒絕變成照開）、用到 Engine 的新公開介面。
- **模型／檔位**：實作者、設計審查、純淨 Code Review 都是 Opus／high；純淨審查報告寫明和實作者同模型。
- **先後**：
  - 程式等 T3 推出修訂 7 的 commit（主會話通知），一般 merge 之後才動。
  - Linux 完整重跑排在 T3 之後。
  - 核准頁最後重寫。
  - #502 在 #501 之後合併。

### 19.5 主會話的核對（12-13）

- **放行**：修訂 5（`db7ad23f3`）在已核准的範圍內。
- **Engine IO 的三個函式**（T3 修訂 7，已放行）：`AbsoluteNativePath`、`NativeReferenceTo`、`ResolveNativeReference`。
  - 「文件的資料夾」不另外成為公開函式，三個函式都直接收文件路徑。本卡照這三個函式對齊，`FolderOf` 跟著拿掉。
- **IE-11 的範圍**：和 T3 對 model_viewer 一致，只放寬引用這一層。JSON、欄位這類格式錯誤，照舊讓開檔失敗（`InvalidDocument`）。
- **上限**：主會話判 A，卡片總計提高到 **70 h**，仍是硬上限，到了就停下回報。
  - 理由：超出的部分來自使用者 12-13 新定的兩件事，不是返工，和定 60 h 時的範圍不同。
  - 主會話會告訴使用者。

### 19.6 IE-11 的存法：按紀錄 id，不用文字比對（12-13 主會話判）

- **和 T3 的差異**：T3 在 model_viewer（`07eeda017`）用文字比對認出壞引用：路徑文字等於開檔時的壞引用原文，就當成壞的。
- **文字比對的兩個問題**（主會話讀程式確認）：
  - 作者選回和原文同一字串的宿主路徑（例如手寫的 `/Users/me/w.json`，對話框選回同一個檔），仍被當成壞的，照原文寫回絕對路徑。
  - 另一筆好引用解析後的宿主路徑剛好等於某個壞引用的原文（壞的 `/a/w.glb`、好的 `../a/w.glb`），也會被誤判成壞的。
- **本卡的做法**：
  - 每一步的狀態記下「哪些紀錄 id 的 weapon 是壞的、原因是什麼」，跟著 undo 走。
  - `item.set` 設過 weapon 就清掉標記，新值和原文同一字串也算，記成一步。
  - 複製紀錄時帶走，刪除紀錄時拿掉。
- **主會話判**：保留按紀錄 id 記錄的做法；model_viewer 轉給 T3，照「按位置記錄＋設定過就清掉」修正。

### 19.7 S16 兩份審查的處置（12-13）

設計審查和純淨審查都用 Opus/high。Fable 停用中，所以純淨審查和實作者同模型。

| 來源 | 指出 | 處置 |
|---|---|---|
| 純淨 1 | 壞的標記放在每一步狀態裡、和紀錄分開的 id 對照表，每個修改都要手動同步；`inspect` 看不出壞引用 | 改放進紀錄本身：`ItemFields::brokenWeapon`（原因）。`SetField` 設 weapon 時清掉；複製、刪除、移動、undo、`Unsaved` 都不必另寫程式。`State`、`weaponSet` 參數拿掉。`inspect` 加 `broken reference` 行與 `broken_reference` 鍵。仍是「按位置記錄＋設定過就清掉」（19.6） |
| 純淨 2、設計 4 | 另存到別的資料夾時，超過根的壞引用照原文寫出，可能從那裡指到沒人選過的檔 | 寫入前用 `ResolveNativeReference(新文件, 原文)` 檢查：解得出來就拒絕（InvalidReference，什麼都不寫）；解不出來就照原文寫。絕對路徑、`\`、磁碟代號的壞引用在哪都解不出來，照寫 |
| 純淨 3 | `ResolveNativeReference` 的任何錯誤都當成壞引用 | 只有 InvalidPath、PathEscapesRoot 算壞引用；其他錯誤（文件路徑本身的問題）讓開檔失敗（ReadFailed）。觸發不了，沒有測試也沒有突變 |
| 純淨 4 | 壞引用的兩種形式、GUI 線性查找 | 隨純淨 1 解決：GUI 直接讀紀錄的 `brokenWeapon` |
| 純淨 5 | 拿掉操作層級的空路徑測試 | 補 `item.open` 空路徑回 InvalidReference |
| 設計 1～3 | 其他欄位的編輯、刪除後同 id 再加、同字串修好後的 `Unsaved`、undo、redo 沒有測試 | 新測試「a broken reference goes with its record through every step…」，另加突變 `item-rec-broken-cleared-by-any-field` |
| 設計 5 | README 說空字串的引用算壞引用，實際上空的 weapon 是格式錯誤 | 改 README：空的 weapon 照舊讓開檔失敗 |
| 設計 6 | 新的 IE-8 和第 8 節既有的 IE-8 重號 | 改稱 **IE-11**（第 19 節、mutations.json） |
| 設計 7 | `roundtrip`（壞引用逐位元組）、CLI、GUI、設成 null、redo 沒有測試 | 都補上：OperationsTests 的 `roundtrip`，CliTests 的 `info_broken`，GuiTests 的開檔繪製（只驗證沒有 Programmer Error、有畫出來；看不到文字），DatabaseTests 的 null 與 redo |
| 設計 8 | `inspect` 沒有標出壞引用 | 同純淨 1 |
| 設計 9 | Operations.hpp 還寫 RelativeNativePath；行太長 | 改成 NativeReferenceTo，並重新折行 |

- **突變**：20 → 21 條。
  - 拿掉 `broken-not-undone`、`broken-repaired-only-if-changed`：標記放進紀錄以後，這兩條守的地方已經不存在。
  - 改 3 條的 find。
  - 新加 `item-rec-broken-cleared-by-any-field`、`item-db-broken-saved-elsewhere-unchecked`、`item-op-inspect-broken-unmarked`。
- **IE-11 的存法有變**：19.6 寫的是「每一步的狀態記 id」，現在改成放在紀錄本身。判準（按位置記錄，設定過就清掉）不變。T3 對齊時以這一節為準。

