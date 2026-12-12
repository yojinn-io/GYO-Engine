# 事前宣告：物品編輯器（`v8-arch-gyo2-item-editor`）

任務卡（物品編輯器，工具線）2026-12-12。作者 Opus 5.5／high。只寫宣告；**動工前核准**由使用者在主會話說，核准前不實作。

**使用者原話**（2026-12-10，HANDOFF `v8-arch-gyo2-1210-473-item-names-and-item-editor`）：「照提案用（先這樣，後續我會加一個物品編輯器來改（要等物品資訊資料化完成））」。開卡：2026-12-12「4張卡開了」（`-1212-open-four-followup-cards` (4)）。

**依據**：上面兩列 HANDOFF；`-1211-tool-shell-command-layer`、`-1211-imgui-tool-window`、`-1211-scene-editor-added`、`-1212-tools-t3-start`；工具移植宣告 `tools-port-declaration.zh-Hant.md`（P6、P13、P14、第 5.3 節、第 6 節、Q3＝A）；研究頁 `research/tool-ops-mcp-research.zh-Hant.md`（第 0、5.3、7 節與兩次修訂）；焦點卡宣告 `focus-card-declaration.zh-Hant.md`（`item.json` v4）。基底 `origin/gyo2` `ce40457c0`；shell 讀 PR #497 head `eee751276`（draft、等合併前核准）。

**用詞**：「**卡片判**」＝這張卡照命名規範、別家原始碼、已定的原則自己判的，不是使用者的話，可推翻。〔知〕＝一般知識、這次沒用本機原始碼查證。

---

## 0. 現況

（本節是這張卡的持續記錄；每步開始、里程碑、停下時更新。）

| 步 | 狀態 | 備註 |
|---|---|---|
| 宣告 | 初版，等動工前核准 | 待使用者定：Q1（範圍）、Q2（對齊測試的形）；第 13 節。2026-12-12 照主會話追加的 brief 加第 15 節「待開卡清單」 |

---

## 1. 先用例子講

使用者想把「釘」改成「釘弾」：

- **現在**：開 `assets/object_fps_pvp/items/nail_ammo/item.json`，手改 `"text": "釘"`。要知道檔在哪、別碰壞旁邊的 `slots`、`stack`，存了才知道遊戲讀不讀得進。
- **這張卡做完**：開物品編輯器 → 選內容資料夾 `assets/object_fps_pvp` → 左邊清單選「nail_ammo　釘」→ 右邊把名稱改成「釘弾」→ Ctrl+S。工具只寫回那一個檔、只改那一個值；改錯了（空字串、超過 128 位元組）存不了，並說哪裡錯。
- 同一件事也能不開視窗做：`gyo_item_editor set-name --content assets/object_fps_pvp --id nail_ammo --text 釘弾`（命令層 shell 的操作；之後接 MCP 也是同一個操作）。

注意：名稱與說明在遊戲的規則 digest 裡（`games/object_fps_pvp/src/world/ContentHash.cpp:69`，`HashValue(ItemLine)`）。改名後 Client 與 Match 要出同一份資料，舊版 Client 連新版 Match 會在內容比對時被擋——這是遊戲既有的行為，編輯器不改它，README 寫一句。

---

## 2. 前提

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 用途：改物品名稱等顯示資料，之後改名只動資料、不動程式 | 使用者 12-10（原話） | 範圍（第 3 節、Q1） |
| P2 | 前置：物品資訊資料化（#473）已合併 `5c2293bbd`（2026-12-11） | 主會話 brief | 讀的格式＝`item.json` v4 |
| P3 | Engine 不承擔工具職能；工具經資料契約交接，自己持有知識＋對齊測試，可隨時更換 | 使用者（AGENTS §1.7、§1.8；記憶 `engine-not-tool-duties`；工具宣告 P6） | 第 4 節、Q2 |
| P4 | 工具之間可以共用函式庫；GUI 外殼＝`plugins/imgui_tool_window`（`GYO::ImguiToolWindow`） | 使用者 12-11（`-1211-tool-shell-command-layer` (a)、`-1211-imgui-tool-window`） | 第 6.2 節 |
| P5 | 命令層＝Engine 選用 Module `shell`（`engine/modules/shell`）；每個操作登記一次，鍵盤、CLI、測試、之後的 MCP 都經它 | 使用者 12-11（同上 (c)(d)(e)） | 第 6.3 節、第 7 節 S3 |
| P6 | 新工具 release、三平台打包（工具宣告 Q3＝A `-tools-port-q3-release-all`） | 使用者 12-04 | 第 7 節 S5 |
| P7 | 工具的操作照 master 的工具與 Goxel 的習慣 | 主會話 brief；記憶 `goxel-reference` | 第 6.5 節 |
| P8 | `item.json` 的格式 owner 是遊戲 `object_fps_pvp`（讀法 `sim::ParseItem`／`ParseItemLook`／`ParseItemList`，`games/object_fps_pvp/src/sim/ItemDefinition.cpp`） | 焦點卡 #473、I1 宣告 | 第 4 節 |

---

## 3. 範圍

### 3.1 `item.json` v4 的欄位與這張卡的處理（推薦＝Q1 的 A）

`item.json` v4 的成員（`ItemDefinition.cpp:26`，`OnlyMembers` 的清單）分三類：

| 欄位 | 誰讀 | 進規則 digest | 這張卡 |
|---|---|---|---|
| `name.text` | 兩端（`ItemDefinition::name`） | 是 | **改**（1～128 位元組） |
| `description`（`line`＋`text`，選用） | 兩端 | 是 | **改**：加、改 `text`（1～1024 位元組）、拿掉；加的時候 `line` 照既有慣例取 `item.<id>.description`（卡片判） |
| `look.color` | 只有 Client（`ItemLook`） | 否 | **改**（三個 0～1；沒寫＝中灰，工具照樣顯示中灰、存時不補寫） |
| `name.line`、`description.line` | 兩端 | 是 | **只讀**：line id 是翻譯表的鍵（`ItemDefinition.hpp:16-17`），改它等於換一條文字，不是改名 |
| `id` | 兩端、存檔、清單 | 是 | **只讀**：跨版本穩定（`ItemDefinition.hpp:15`） |
| `version` | — | — | **只讀**；不是 4 就不開那個檔，說出版本 |
| `slots`、`weapon`、`stack`、`ammo`、`container`、`ground` | 兩端 | 是 | **只顯示、原樣寫回**（工具不懂它們的規則，第 4.2 節） |

- 物品清單照 `items/items.json`（version 1）的順序；**不新增、不刪除物品**（要動 `items.json`、catalog 與資料夾，見 Q1 的 C）。
- 武器數值在 `weapons/<w>/weapon.json`（v2，W1 已資料化，`rebuild-batch-plan.zh-Hant.md:233`），由 `weapon` 引用。這張卡只顯示引用的路徑，不開、不改武器檔。武器編輯另開卡（第 15 節 F-2）。
- 不碰 `ui/lines.json`（提示文字表）與商人檔：不是物品資料（第 10 節第 163 列）。

### 3.2 為什麼推薦只改顯示欄位

- 使用者說的用途是改名（P1）。數值欄位（`stack`、`ground.size`、`slots`…）是規則，改了要懂它們之間的限制（例：`ammo` 必有 `stack`、`weapon` 不能 `stack`、`container` 不能 `stack`，`ItemDefinition.cpp:99-104`）。工具要嘛複製一份規則（兩份會漂），要嘛只當 JSON 欄位改、存了才由遊戲判。現在沒有實際要改數值的人和場景，先不做。
- 編輯模型照「欄位表」寫（每個可改欄位一列：路徑、型別、限制），之後加數值欄位只加列，不改結構（卡片判）。

---

## 4. 經資料契約交接（P3）

### 4.1 工具持有什麼知識

只持有它**改的那些欄位**的知識：檔案清單（`items.json` 的形）、`version`、`id`、`name`、`description`、`look` 的形與長度限制、line id 的慣例。其餘成員不解讀、原樣帶過（第 4.2 節）。不連結遊戲的程式（AGENTS §1.7）；`tools/item_editor/project.json` 的 `requires_games` 留空——遊戲刪掉，工具照樣建得起來、它自己的測試照樣過（AGENTS §1.8）。

### 4.2 讀與寫

- **讀**：`json` Module 的 `Parse`。
- **寫（卡片判）**：用 `json` Module 的 `Writer` 重寫整個檔，**頂層成員照原順序**；改過的值寫新值，其他成員用 `WriteValue` 原樣寫回（數字照原文字，`Writer.hpp:101`、`:126`）。排版是工具的知識：一個頂層成員一行、巢狀值單行。
  - 比過的：只替換那個字串在原文中的位置（diff 最小、保留手排的版面）。`json` Module 的 `Value` 不帶原文位置，要工具自己再掃一次 token，容易錯；而且之後加欄位（例：加 `description`）還是得插入新文字。不採用。
  - 後果：第一次存會改排版。**本卡在同一 PR 用工具把 5 個出貨的 `item.json` 重排一次**，內容不變（遊戲的 `ParseItem`／`ParseItemLook` 前後相等，第 8 節 IE-6），之後改一個名字的 diff 只有一行。不加「出貨檔必須是工具排版」的檢查（手改仍可以，下一次工具存時再重排）。
- **只寫改過的檔**；寫入照工具既有的原子寫法（`engine/io`，audio_editor `FileAccess` 的同一做法）。

### 4.3 對齊測試（Q2，推薦 A）

| | A（推薦）：工具測試＋**有遊戲時**的讀回測試 | B：照 T3 只用複製的 fixture |
|---|---|---|
| 工具自己的測試 | fixture **複製**到 `tests/item_editor/fixtures/`（註明來源與 commit），讀→改→寫→讀 | 同左 |
| 遊戲的讀法 | `tests/item_editor/` 加一個 target，**只在 `object_fps_pvp` 被選進建置時**才建（`GYO_ACTIVE_GAMES`，`build/cmake/GyoBuild.cmake:95-118`：工具的測試在遊戲之後加入）；它連結 `object_fps_pvp_logic`，拿出貨的 5 個檔：工具讀→改名稱、說明、顏色→寫→遊戲的 `ParseItem`／`ParseItemLook`／`LineWithTwoTexts` 讀回，改的欄位等於工具寫的、沒改的等於原檔讀出的 | 沒有；格式改版由改遊戲讀法的卡在同一變更更新工具與 fixture（工具宣告第 5.3 節的分工） |
| 遊戲改了讀法（例：升 v5、加必填成員） | 讀回測試紅 | 抓不到（工具宣告第 5.3 節自己寫了：「對齊測試只抓得到 fixture 沒更新，抓不到遊戲改了讀法」） |
| 遊戲刪掉 | 讀回 target 不建，工具與它的其他測試照樣過 | 同左 |
| 和 AGENTS §1.7 | 工具本身不連遊戲；只有對齊測試連——它就是 P3 說的「對齊測試」。**新先例**：工具的測試第一次連結遊戲的函式庫 | 不碰 |

- T3 用 B 是因為遊戲讀 `gyo.anim_events` 的程式寫在 `ClientWorld.cpp` 裡、不是可呼叫的函式（工具宣告第 5.3 節）。`item.json` 的讀法是公開的函式（`ItemDefinition.hpp:97-114`），A 做得到。
- A 的代價：多一個條件式 target（約 1 h）；CI 的 L1 有選遊戲，所以會跑。
- 這題問使用者，因為 A 是「工具的測試連遊戲」的第一例，屬 AGENTS §1.7 的讀法（AGENTS §2.6）。選 B 時估時 −1 h，第 8 節 IE-7 拿掉。

---

## 5. 別家怎麼讓資料編輯器和遊戲資料交接

| 家 | 怎麼知道有哪些欄位 | 改怎麼進資料 | 存檔與不懂的資料 | 出處 |
|---|---|---|---|---|
| **Godot**（Resource inspector） | 物件自己報屬性清單（反射）：`EditorInspector::update_tree` 呼叫 `object->get_property_list` | 經 undo 管理器：`_edit_set` 建一個動作、`add_do_property`／`add_undo_property`；沒有 undo 時直接 `object->set` | 編輯器呼叫 `ResourceSaver::save`；文字格式只存標 `PROPERTY_USAGE_STORAGE` 的屬性；讀到不認得的類別，用 `MissingResource` 把屬性原樣留著、存檔時寫回 | `editor/inspector/editor_inspector.cpp:4409`、`:4505`；`:5736`、`:5763`、`:5780-5781`；`editor/editor_node.cpp:1813`、`:1827`；`scene/resources/resource_format_text.cpp:565-698`、`:1636`、`:1949`；`core/io/missing_resource.h` |
| **Bevy**（`bevy_inspector`＋`bevy_reflect`） | 型別登記（反射）；欄位的顯示名、唯讀、範圍、單位寫在型別的屬性上（`FieldAnnotations::from_attributes`） | 編輯變成一個事件，`write_field_edit` 經反射寫進元件；**遠端來源（經 Bevy Remote Protocol 看另一個行程）只讀，改的請求直接丟掉** | 遠端看別的行程時，型別資訊經協議傳：`registry.schema` 把型別登記匯出成 JSON Schema。檔案層：`AssetSaver` 宣告 `OutputLoader`——寫出的東西由哪個讀者讀回，型別上就綁定 | `crates/bevy_inspector/src/lib.rs:1-11`；`details_panel.rs:308`、`:880`、`:887`；`crates/bevy_remote/src/builtin_methods.rs:101`、`:1863`；`crates/bevy_asset/src/saver.rs:41-61` |
| master 的 ui_editor | 程式寫死的欄位（`ElementSchema`） | `UndoStack` | nlohmann 可變 JSON 樹整份寫回 | `M:tools/ui_editor/src/EditorAppHierarchy.cpp`、`EditorAppInspector.cpp`、`UndoStack.cpp`（工具宣告第 5.4 節） |

**取什麼（卡片判）**：

1. 兩家都是編輯器和遊戲在**同一個行程、同一套型別**裡，所以能用反射做成通用的 inspector。GYO 的工具和遊戲只經資料交接（AGENTS §1.7），沒有共同的型別；Bevy 跨行程時也退回「協議＋JSON Schema」，而且遠端只讀。所以這張卡不做通用 inspector，**工具自己持有欄位表**（第 3.2 節）。之後若有很多種資料檔要編，「遊戲發布 JSON Schema、工具照 schema 畫欄位」是 Bevy `registry.schema` 的路，屬資料契約（上段），另開卡（第 15 節 F-3）。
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

### 6.4 場景編輯器（`-1211-scene-editor-added`，未開卡）

分界（卡片判）：**物品編輯器改「物品是什麼」（定義檔 `items/<i>/item.json`）；場景編輯器改「東西放在哪」（地圖或場景裡的實例：地上的物品、門、商人的位置）**。場景編輯器放一個物品時只引用物品 id，不改物品定義；物品編輯器不知道哪裡放了物品。兩者共用的只有 `imgui_tool_window`。場景編輯器的範圍未定，開卡時以這條為起點再判。

### 6.5 操作習慣（P7）

master 沒有物品編輯器；照 master ui_editor 的「左清單、右檢視器」（`EditorAppHierarchy`／`EditorAppInspector`）與 T1b、T2 已合併工具的選單和鍵：開資料夾、存（Ctrl+S／⌘S）、復原（Ctrl+Z）、重做（Ctrl+Shift+Z、Ctrl+Y）、未存關窗提示。Goxel 在這裡用得上的只有面板式布局與同樣的快捷鍵（Goxel 的操作大多是體素編輯，不適用）。

---

## 7. 拆步與估時

```text
v8-arch-gyo2-item-editor（一個 PR）
├─ S1 核心 ············ 物品文件：讀 items.json／item.json v4、欄位表、改、驗、寫（原樣帶過其他成員）、undo ····· Opus／high
├─ S2 對齊 ············ 工具測試（複製的 fixture）；Q2＝A 時加讀回 target；5 個出貨檔重排一次 ··············· Opus／high
├─ S3 操作表＋CLI ······ shell 的操作表；CLI 子命令（list、show、set-name、set-description、set-color）···· Opus／high（等 #497 合併）
├─ S4 視窗 ············ imgui_tool_window：清單、檢視器、顏色、存、undo、關窗提示；headless 測試 ············· Opus／high
├─ S5 登記與打包 ······ tools.csv、project.json（gui 預設、cli）、release、checks.json、README ················ Opus／high
└─ S6 審查與收尾 ······ 設計審查、純淨 Code Review、突變（範圍 A）、dev_log、合併前核准頁 ····················· Opus／high
```

| 步 | 內容 | 估時 |
|---|---|---|
| S1 | `tools/item_editor` 的核心函式庫（`gyo_item_editor_core`，只連 `Base`、`Json`、`IO`、`OS`）；`ItemDocument`（一個內容資料夾的全部物品）、欄位表、驗證（長度、顏色範圍、line id 不撞——同一 line id 兩種文字，遊戲會拒，`LineWithTwoTexts`）、寫回、undo／redo | 6～8 h |
| S2 | `tests/item_editor`：fixture 複製、讀→改→寫→讀、邊界（128／129 位元組、顏色 0／1／範圍外、不是 v4、缺檔）；Q2＝A 的讀回 target；用工具重排 5 個出貨檔並以遊戲讀法確認內容不變 | 3～4 h（B：2～3 h） |
| S3 | 操作表（`item.open`、`item.list`、`item.show`、`item.set_name`、`item.set_description`、`item.set_color`、`item.undo`、`item.redo`、`item.save`；名字照 shell 合併時的慣例）、CLI 經 shell 的命令列轉換、測試 | 3～4 h |
| S4 | 視窗；headless 跑幾幀確認經表改值、存檔、未存提示 | 5～7 h |
| S5 | 登記（`release=true`，照工具宣告第 6.1 節 T1b 的形）、`build/acceptance/item_editor/checks.json`（安裝後跑一個不開視窗的 CLI 檢查）、`package` label 驗一次打包、README | 2～3 h |
| S6 | 設計審查（批次表〈每批的設計審查〉）、純淨 Code Review、處理、突變、dev_log、核准頁 | 4～5 h |
| **計** | | **23～31 h**（中間值 27 h；Q2＝B：22～30 h） |

- **上段／下段：下段**。只讀寫既有的 `item.json` v4 契約，不改格式、不改遊戲。新工具登記與打包照 T1b 已定的形，不是新機制。唯一要看的是 Q2＝A 的「工具測試連結遊戲」先例——所以交使用者定（Q2），不靠上下段判斷帶過。
- **模型／檔位**：實作者 Opus／high；設計審查 Opus／high；檢驗者跟實作者；**純淨 Code Review Opus／high**（工具類普通功能，記憶 `pure-review-fable-only-for-mechanism` 試行；報告寫明不是 Fable）。
- 開子 agent 前在這張卡寫明模型、檔位、類型、資料。
- 一個 PR（記憶 `fewer-prs`）；dev_log 與每步同一變更（記憶 `dev-log-per-batch`）。

---

## 8. 判定、測試、突變

| # | 判定 | 怎麼量 |
|---|---|---|
| IE-1 | 改名稱只改那個值：寫出的檔用工具讀回，`name.text` 是新值，其餘每個頂層成員的 JSON 值和原檔相同（數字照原文字） | 單元測試，5 個 fixture 各一次 |
| IE-2 | 驗不過的值不寫：名稱 0 或 129 位元組、說明 1025 位元組、顏色通道 <0 或 >1、加說明時 line id 已被另一種文字用——操作回錯誤、說出哪個物品哪個欄位，檔案位元組不變 | 單元測試（邊界兩側各一） |
| IE-3 | 不是 v4、`items.json` 列的檔不存在：開不了那個檔，錯誤說出路徑與原因；其他檔照常 | 單元測試 |
| IE-4 | undo／redo：改兩次 undo 兩次回原值，再 redo；存檔後未存標記清掉 | 單元測試 |
| IE-5 | 只寫改過的檔：改一個物品、存，其他 4 個檔的修改時間與位元組不變 | 單元測試（暫存資料夾） |
| IE-6 | 重排 5 個出貨檔內容不變：遊戲的 `ParseItem`／`ParseItemLook` 前後 `==` | S2 時跑一次，證據放 `build/evidence/v8-arch-gyo2-item-editor/` |
| IE-7 | （Q2＝A）遊戲讀得進工具寫的：出貨 5 檔各改名稱、說明、顏色，`ParseItem`／`ParseItemLook` 成功、改的欄位等於工具的值、沒改的等於原檔讀出的、`LineWithTwoTexts` 為 nullopt | 條件式 target，L1 會跑 |
| IE-8 | CLI 與操作表同一條路：`set-name` 經 CLI 和經表的結果位元組相同；未知操作、缺參數回 shell 的錯誤 | 單元測試 |
| IE-9 | 視窗經表改值：headless 跑幾幀，模擬輸入框提交 → 文件值變、未存標記亮；未存時關窗出提示 | headless 測試 |
| IE-10 | 打包：安裝後跑 `gyo_item_editor list --content <fixture>` 成功 | `checks.json`（`package` label 時） |

- **突變（D184 範圍 A）**：只跑這張卡新加的（`tests/item_editor/mutations.json`，例：寫回時漏帶其他成員、長度上限差一、顏色範圍、只寫改過的檔、undo 少退一步）。完整重跑在 Linux 主機，只經 `docker --context gyo-linux`；需要 GPU 的突變（視窗）在本機 Mac 跑（批次表第 170 列：主機分段沒包 xvfb-run，未修）。
- 不加防誤用的守衛（AGENTS §3）。不改任何既有判定，所以沒有「改判定的檢證」。
- L1 只有三個平台。

---

## 9. 停止條件

- 超過估時 1.5 倍（**40 h**，以中間值 27 h 算），或單一問題超過 2 小時 → 停下回報。
- S2 做完時 #497 還沒合併 → 停下回報、等（第 6.3 節）。
- 要改 `plugins/imgui_tool_window`、`engine/modules/shell`、`engine/modules/json` 或遊戲的程式才做得下去 → 停，交負責的卡或主會話（不在這張卡改別人的東西）。
- `json` Module 的 `WriteValue` 做不到「原樣寫回」（例：某種數字或字串跳脫讀寫後位元組不同）→ 停，帶例子回報（第 4.2 節的寫法要重判）。
- 遊戲的讀法和這份宣告讀到的不同（`origin/gyo2` 上 `item.json` 升版或欄位變）→ 停，重判範圍。

---

## 10. 〈後續小事〉裡等這張卡的列（`rebuild-batch-plan.zh-Hant.md` 行號照 `ce40457c0`）

| 列 | 內容 | 判斷 |
|---|---|---|
| 第 163 列 (1) | `ItemLine` 與 `MerchantLine` 合成一個型別（要改商人檔的讀法） | **不做**。這張卡不讀寫商人檔（第 3.1 節）。而且那是遊戲內部的型別整理，工具不連遊戲、自己持有 `{line, text}` 的知識，合不合併都不影響工具。觸發條件「下次動商人檔的卡」不變 |
| 第 186 列 | 「同一個檔案」的判定要 `core/os` 提供檔案身分比對 | **不做**。觸發條件是「別的 Module 也要判同一檔時」；這張卡只寫它從 `items.json` 讀到路徑的那些檔，沒有「兩個路徑是不是同一檔」的判斷（沒有另存新檔、沒有開兩份）。觸發條件不變 |
| 第 245 列 | 給工具引用的 Data Contract 常數（第一個讀維修通道的工具出現時） | **不是這張卡**。物品編輯器讀內容資料夾的檔，不讀維修通道（`world_inspection`） |
| 第 327 列 | catalog 工具搬回時照新的契約 | **不做**。照推薦範圍（Q1＝A）不新增物品，不寫 catalog（5 個物品檔已登記，`asset_catalog.json:150-152`、`:176-178`）。Q1 選 C 時才寫，照 #428 Q4＝A 只插入那一行，S1 加 2～3 h |
| 補：第 244 列 | 互動提示的顯示名稱與文字資料化（「UI 的批」） | **不是這張卡；看起來已由 #473 做完**：物品名在 `item.json` 的 `name`、提示在 `ui/lines.json`（`prompt.pickup` 等）。建議主會話核對後把這列標完成 |
| 補：第 160 列 | 工具 T2 審查留下的 5 件 | 不是這張卡（voxel_map_editor；第 6.1 節） |
| 補：第 184 列 | 素材授權不進包 | 不是這張卡：物品編輯器不帶素材（字型是 imgui 嵌入的，已在 T1b 的告示機制內） |

---

## 11. 不做

- 新增、刪除、改 id 的物品操作（Q1＝C 才做）。
- 數值欄位的編輯（Q1＝B 才做）。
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
| L-4 | 工具不驗不改的欄位 | 不複製遊戲的規則；遊戲讀回時判（Q2＝A 時測試會先紅） |
| L-5 | 輸入框提交才算一步 undo | 第 5 節取捨第 4 點 |
| L-6 | release 登記 | 工具宣告 Q3＝A（使用者 12-04）；不另問 |
| L-7 | 場景編輯器的分界＝定義 vs 放置 | 第 6.4 節 |

---

## 13. 待使用者定

### Q1　物品編輯器這次改哪些欄位？

| 選項 | 內容 | 估時影響 | 取捨 |
|---|---|---|---|
| **A（推薦）** 只改顯示欄位 | 名稱、說明、顏色；其他只顯示 | 基準（23～31 h） | 對上你說的用途（改名）；工具不複製遊戲的規則 |
| B 顯示欄位＋`item.json` 的數值欄位 | 加 `stack`、`ground.size`、`slots`、`ammo`、`container` | +6～9 h | 要嘛工具複製規則（兩份會漂），要嘛存了才由遊戲判（對齊測試只在測試時跑，平常用工具時不會跑）；現在沒有要改數值的場景 |
| C A＋新增／刪除物品 | 建資料夾、寫 `items.json`、插 catalog 一行（#428 Q4＝A） | +5～7 h | 可以不寫程式就加新物品；但新物品要有地上的方塊、武器引用等，光有名字遊戲不一定用得上 |

### Q2　對齊測試要不要連結遊戲的讀法？

| 選項 | 內容 | 取捨 |
|---|---|---|
| **A（推薦）** 要，只在選了 `object_fps_pvp` 時建 | `tests/item_editor` 加一個條件式 target，連 `object_fps_pvp_logic`，用遊戲的 `ParseItem` 讀回工具寫的 | 遊戲改讀法時測試會紅；遊戲刪掉時這個 target 不建、工具不受影響。工具本身仍不連遊戲。**新先例**：工具的測試第一次連遊戲的函式庫 |
| B 不要，照 T3 | 只用複製的 fixture；遊戲改格式時由那張卡同時更新工具 | 不開先例；但遊戲改了讀法、忘了更新工具時，沒有測試會紅 |

---

## 14. 交回主會話的事

1. 批次表第 244 列（互動提示的顯示名稱與文字資料化）看起來已由 #473 做完，請核對後標完成（第 10 節）。
2. Q2 若選 A：「工具的測試可以在遊戲被選進建置時連結遊戲的讀法當對齊測試」要不要寫進工具宣告的 P6 或跨組件規則頁，由主會話／圖書管理員判。
3. 改名會改規則 digest（第 1 節末）：這是遊戲的既有行為，README 會寫；要不要在遊戲側另做什麼，不是這張卡的事，只提出。

---

## 15. 待開卡清單

（2026-12-12 主會話追加的 brief；批次表〈後續的觸發與開卡〉第 1、3 項。觸發條件寫 PR 號碼或批次代號；沒有可掛的 PR／批次的，照實寫「等使用者提出」，不硬掛。）

| # | 另開卡的項目 | 觸發條件 | 備註 |
|---|---|---|---|
| F-1 | Q1 沒選的範圍：數值欄位（B）、新增／刪除物品（C） | `v8-arch-gyo2-item-editor`（本卡 PR #502）合併後，且使用者提出要改數值或加物品 | Q1 這次就選 B 或 C 時，這列刪掉、併進本卡 |
| F-2 | 武器編輯（`weapons/<w>/weapon.json` v2 的數值） | 等使用者提出（沒有已開的卡或批次可掛）；最早在 #502 合併後 | 可沿用本卡的核心（欄位表、原樣寫回）；格式 owner 是遊戲的 `WeaponRules` |
| F-3 | 通用的 schema 驅動資料編輯器（遊戲發布 JSON Schema、工具照它畫欄位；上段，新的資料契約） | 場景編輯器開卡時一起判（`v8-arch-gyo2-1211-scene-editor-added`） | 第 5 節取捨第 1 點；那時會有第二、第三種要編的資料檔，才值得判 |
| F-4 | 存檔前比對磁碟內容是否被別人改過 | 等使用者提出多人同時編同一份資料（沒有可掛的 PR／批次） | 第 11 節 |

本卡內部的等待不是另開卡，不列在上表：S3 起等 #497 合併（第 6.3 節）。第 14 節的三件是交主會話判的事，也不是待開卡。
