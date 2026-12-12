# 事前宣告：物品編輯器（`v8-arch-gyo2-item-editor`）

任務卡（物品編輯器，工具線）2026-12-12。作者 Opus 5.5／high。只寫宣告；**動工前核准**由使用者在主會話說，核准前不實作。

**使用者原話**（2026-12-10，HANDOFF `v8-arch-gyo2-1210-473-item-names-and-item-editor`）：「照提案用（先這樣，後續我會加一個物品編輯器來改（要等物品資訊資料化完成））」。開卡：2026-12-12「4張卡開了」（`-1212-open-four-followup-cards` (4)）。

**範圍的決定**（2026-12-12，使用者本人，本卡會話；修訂 1）：「首先，你要改的是整個物品的信息，包括文字，視覺表現，數值。而不是單一只改名字，你就是把item的文檔當成數據庫，你則是數據庫編輯器。」前一則：「有一個研究卡做過物品資訊資料化，你要處理的就是去編輯哪個資料」。→ 編的是研究 #471 Q3 A′ 定的整份物品紀錄（規則、文字、視覺表現合在一份 `item.json`；研究頁 `research/ingame-info-display-research.zh-Hant.md` 第 4.1 節、Q3），不是只改名字。初版的 Q1 推薦 A（只改顯示欄位）作廢；比過的 A／B／C 見第 13 節。卡片初版讀錯的原因：只看了 HANDOFF 的「改名」一句，沒先讀研究頁 Q3 的使用者補充（「如果item Edit改了這個檔案，整個hash重算」）。

**依據**：上面兩列 HANDOFF；`-1211-tool-shell-command-layer`、`-1211-imgui-tool-window`、`-1211-scene-editor-added`、`-1212-tools-t3-start`；工具移植宣告 `tools-port-declaration.zh-Hant.md`（P6、P13、P14、第 5.3 節、第 6 節、Q3＝A）；研究頁 `research/tool-ops-mcp-research.zh-Hant.md`（第 0、5.3、7 節與兩次修訂）；焦點卡宣告 `focus-card-declaration.zh-Hant.md`（`item.json` v4）。基底 `origin/gyo2` `ce40457c0`；shell 讀 PR #497 head `eee751276`（draft、等合併前核准）。

**用詞**：「**卡片判**」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可推翻。〔知〕＝一般知識、這次沒用本機原始碼查證。

---

## 0. 現況

（本節是這張卡的持續記錄；每步開始、里程碑、停下時更新。）

| 步 | 狀態 | 備註 |
|---|---|---|
| 宣告 | 修訂 1，等動工前核准 | 12-12 照主會話追加的 brief 加第 15 節「待開卡清單」；12-12 使用者定範圍＝整份物品紀錄（修訂 1，第 3 節）；12-12 使用者定 Q1′＝A（能新增、刪除紀錄）、Q2＝A（對齊測試連遊戲的讀法）；沒有待定的題（估 35～47 h，超過 62 h 停）。**2026-12-12 動工前核准**（使用者本人，本卡會話，原話「核准動工」；基底 `f1472aded` 之後的 `075adcbdc`） |
| S1 | 完成（12-12） | `ItemRecord`（欄位表、限制、讀寫）、`ItemDatabase`（開、改、清單加刪排序、undo、整批檢查、只寫改過的檔）；單元測試 25 案；dev_log `2026_12_12_gyo2_item_editor` |
| S1′ | catalog 以外完成（12-12） | `AddItem`（複製一筆或最小的一筆）、`RemoveItem`、存檔時寫新檔與 `items.json`、刪檔；undo 改成整個狀態的快照（memento）。catalog 部分不做，等使用者回覆：12-12 Q-T3 定 D1「工具不寫 catalog，只有 AssetBuilder 碰」（HANDOFF `v8-arch-gyo2-1212-t3-tools-no-catalog-d1`），和本卡 Q1′＝A 的 catalog 一行衝突，主會話已交使用者確認本卡是否照 D1。刪除不列引用者（卡片判，F-7） |
| S2 | 完成（12-12） | 讀回測試 `gyo_item_editor.alignment`（只在選了 `object_fps_pvp` 時建，連 `object_fps_pvp_logic`）6 案；5 個出貨檔用工具重排一次，遊戲的 `ParseItem`／`ParseItemLook` 前後 `==`（證據 `build/evidence/v8-arch-gyo2-item-editor/reformat.log`） |
| S3 | **停：等 #497 合併** | 12-12 S2 做完時 #497 仍是 draft（OPEN）。照第 9 節停下，回報主會話 |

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

整份紀錄都能改，就得在存之前擋住遊戲會拒的組合（例：彈藥沒有 `stack`）。三種做法：

| | 做法 | 取捨 |
|---|---|---|
| **採用（卡片判）** | 工具自己持有 v4 的每欄限制與跨欄位條件（欄位表），存前檢查；Q2＝A 的讀回測試用遊戲的 `ParseItem` 確認兩邊一致 | 編輯當下就說出錯在哪；兩份規則靠讀回測試抓漂移（遊戲改了讀法、工具沒跟上，測試紅） |
| 不採用 | 工具不檢查，存了由遊戲讀時判 | 錯的檔會寫出去，開遊戲才知道；違反「工具交出的資料要對」 |
| 不能 | 工具呼叫遊戲的 `ParseItem` | 工具會連結遊戲，AGENTS §1.7 不允許 |

所以 Q2 的 A 在這個範圍下是**必要的**：只用複製的 fixture（B），遊戲改了一條規則時沒有任何測試會紅（第 4.3 節）。

---

## 4. 經資料契約交接（P3）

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

**決定**（2026-12-12，使用者本人，本卡會話）：原話「Q1′ A，Q2 A」。→ 能新增、刪除紀錄（下表 A 的內容）；估時取 35～47 h（第 7 節），停止門檻 62 h（第 9 節）；〈後續小事〉第 327 列由這張卡做（第 10 節）；第 15 節 F-1 刪除。

| 選項 | 內容 | 估時影響 | 取捨 |
|---|---|---|---|
| **A（推薦）** 能 | 新增：輸入 id（1～64 位元組、不重複）→ 建 `items/<id>/item.json`（必填欄位給預設：名字＝id、`slots`＝`["pack"]`、`ground.size`＝[0.2, 0.2, 0.2]，line id 照 `item.<id>.name`）、`items.json` 加一項、catalog 插一行 `object_fps_pvp.item.<id>`（#428 Q4＝A）。刪除：`items.json` 與 catalog 拿掉、刪該資料夾的 `item.json`，刪前提示 | +5～7 h | 資料庫編輯器的完整形；不寫程式就能加物品。代價：要多懂 `items.json` 與 catalog 的寫法（catalog 格式歸 asset，用它的函式讀回對齊）。**未查**：存檔裡還有被刪的 id 時遊戲怎麼處理——S1 先查，寫進 README，必要時刪前提示改成說明這件事 |
| B 不能，只改既有紀錄 | 新增、刪除仍手改 | 0 | 範圍小；但「資料庫編輯器」不能加紀錄，加新物品仍要手改三個地方（資料夾、`items.json`、catalog） |

### Q2　對齊測試要不要連結遊戲的讀法？——**已定：A**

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
| F-4 | 存檔前比對磁碟內容是否被別人改過 | 等使用者提出多人同時編同一份資料（沒有可掛的 PR／批次） | 第 11 節 |
| F-7 | 刪除物品前列出引用它的檔（場景的拾取點、商人的貨單；照 Godot 的 `DependencyRemoveDialog`，`editor/file_system/dependency_editor.cpp:783`、`:795`：列出後讓作者選「仍然刪除」） | 場景編輯器開卡時和 F-3 一起判（`v8-arch-gyo2-1211-scene-editor-added`）；或使用者提出 | 要找引用者，得在 OS 層加列目錄（改 Engine），或讓物品編輯器讀場景與商人的格式（超出本卡範圍）。本卡的刪除照 Godot 允許刪除，但不列引用者；介面寫明「場景、商人若引用這個 id，遊戲載入那個場景或商人時會失敗」。存檔裡的未知 id 遊戲已處理：倉庫取出時拒絕（`client/Stash.cpp:71-72`）、隨身物品的計畫拒絕那一項（`world/Carried.cpp:85-88`）；場景拾取點的未知 id 會讓那個場景讀不進（`world/Pickups.cpp:96-97`） |
| F-6 | 判「工具的對齊測試連結遊戲函式庫」要不要登記到 `docs/cross-component-rules.md` | #502 合併後：圖書管理員判 | 主會話 2026-12-12 判不違反 AGENTS §1.7，條款寫進 `tools-port-declaration.zh-Hant.md` 的 P6；合併前核准頁的待開卡清單也列這一項 |

本卡內部的等待不是另開卡，不列在上表：S3 起等 #497 合併（第 6.3 節）。第 14 節的三件是交主會話判的事，也不是待開卡。
