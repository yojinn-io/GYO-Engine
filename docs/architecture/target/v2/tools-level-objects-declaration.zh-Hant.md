<!-- batch: v8-arch-gyo2-tools-level-objects -->
# 事前宣告：工具第 1 步，關卡的物件（`v8-arch-gyo2-tools-level-objects`）

2026-12-26。作者 Opus 5.6。查證基底 master `ed1be2762`（#635）。**動工前已核准**：使用者 2026-12-26「核准動工，兩條線並行開」，問的是 `db85ab1b4` 與第 13 節的範圍。之後的改動都列在第 17 節。
**上段**：有新的資料契約（說明檔、檢查的問與答、試玩的要求與回答）。
**已用 Fable／high 審過一遍**，逐條處置在第 16 節。

**依據**：[tools-design.zh-Hant.md](tools-design.zh-Hant.md)（#635）第 3.1、4.1～4.3、4.8、5、7 節與附錄 A、E。下文寫「設計第 N 節」指它。
**取代**：[scene-editor-declaration.zh-Hant.md](scene-editor-declaration.zh-Hant.md)。那份的四題不用再答；它的操作研究與量測沿用，會標出來。

**使用者的核心（原話）**：

- 「圍繞遊戲做的工具」「雖然是專用，但是能抽象的✌️盡量抽象了」
- 「對tool有自己的格式build之後才會寫入到遊戲中」「直接讀改也不是不行」「這樣遊戲的資產結構也會更清晰」
- 「開第 1 步的卡，先寫動工宣告」「這個可以開並行來做嗎？」「工具介面用日語」「我想了想工具加一個語言切換把，英文和日文」「但是注意這個切換是針對工具UI，和遊戲中的元素和Ui無關」

**層級**：底座（選取、復原、存檔、照說明檔長出畫面、試玩）是**機制**；擺寶箱和撤離點是**功能**。

**用詞**：「種類」＝場景檔的 `set`，例 `chests`。「說明檔」＝遊戲寫給工具看的檔，列出有哪些種類與欄位。「卡片判」＝這張卡自己定的，不是使用者的話，可推翻，集中在第 14 節。

---

## 0. 先回答：可以並行嗎

可以，分成**兩條線，兩張卡**。先用一個小 PR 定好兩邊之間的檔案格式，之後兩條線各做各的，最後由工具線的卡接起來。

```text
C   三份約定與範例檔（說明檔、檢查、試玩）
 │
 ├─ 線 1  工具                            ├─ 線 2  遊戲
 │   T1a、T1b  底座，不開視窗              │   G1  欄位表＋寫說明檔（門、靶子、拾取物）
 │   T2  關卡的物件，不開視窗               │       ← 等 T1a（工具的讀檔測試要先在）
 │   T3  視窗：看、選                      │   G2a 寶箱、撤離點等五種＋怪物點　G2b 只檢查
 │   T4a 視窗：拖、改、存；交使用者試一次     │       ← 等怪物本體第 2、3 個 PR 與 #628
 │   T4b 視窗：把手、多選、備份              │   G3  從指定位置開始玩
 │                                       │       ← 等怪物本體第 2、3 個 PR
 └──────────────┬────────────────────────┘
T5  接起來：真的說明檔、真的檢查、真的試玩；交使用者試「試玩」
```

「等」是指**合併**要等；程式都可以先寫在本機。

**為什麼切得開**：工具不連結遊戲，兩邊只共用檔案格式。C 裡有手寫的範例檔，工具用它開發，不用等遊戲。

**兩條線會動到的地方，沒有重疊**（C 另外動 `tests/editor/contract/`、`tools/editor/docs/`、場景格式頁與 `.gitattributes`，在兩條線開始之前合併）：

| 線 | 會動的 |
|---|---|
| 工具 | `tools/editor/`、`tests/editor/`、`config/tools.csv`；`plugins/imgui_tool_window`（T3，提示文字改成可以傳入） |
| 遊戲 | `games/object_fps_pvp/`、`tests/object_fps_pvp/`；`build/cmake/GyoContent.cmake`、`GyoGameProject.cmake`、`tests/common/cmake`、`asset.zh-Hant.md` 第 10 節（G1，`bake.json` 多一個成員） |

**工具線裡面不再分**：T2 用 T1a、T1b 的函式庫，T3、T4 改同一批視窗的檔。再分兩張卡會同時改同一個檔。

| | 說明 |
|---|---|
| 省到什麼 | 遊戲線（約 4,700 行）不用排在工具線（約 13,700 行）後面。遊戲線有一段時間在等別的功能卡合併，並行時這段等待不會擋住工具 |
| 多出什麼 | (a) C 要先做完，格式中途要改就得兩張卡一起改；(b) Mac 一次只跑一個大型建置，兩張卡要排隊；(c) 每個 PR 各要一次審查、突變與 L1；(d) T5 才第一次把真的工具和真的遊戲接在一起。格式理解不同這一種問題，由第 9 節 K-1 提前到 G1 發現 |
| 總時間 | 沒有量測根據，不寫小時數 |

**合併**仍是一次一個，順序由主會話排。工具線的 PR 不碰遊戲層佇列的檔，任何時候都能插進去。
**G1 合併之後，其他遊戲卡多一件事**：改了場景檔某一種的欄位，要重跑一次 `describe` 並一起 commit，不然 CI 會說。請主會話那時通知怪物本體、物件互動等卡。

## 1. 做完之後，你能做什麼

1. 開工具，選 `games/object_fps_pvp` 資料夾（只有第一次），從左上選 `kiriyu_extraction_250m`。看得到地圖、8 個寶箱、2 個撤離點、4 個出生點。
2. 拉「屋根を隠す高さ」的滑桿，屋內露出來。右鍵按住轉頭、WASD 飛進旅館。
3. 從左邊的盤子把「宝箱」拖進畫面。箱子跟著滑鼠貼在地上，靠近牆時自己把背面轉向牆，旁邊寫著離牆角多遠。放開，它是 809 號，已經選好，右邊是它的屬性。
4. 有一半在牆裡時變紅，寫「一部が壁にめり込んでいます」；這時放開不會放進去。
5. 拖撤離點 602 到河邊，拖圓環轉 90°，把 804 按 Delete 刪掉。⌘Z 一步一步退回來，⇧⌘Z 重做。
6. 把寶箱的「ドロップ表」換成 `crate_weapon`，「枠」改成 8。
7. ⌘S。GitHub 上只看得到動過的那幾行。
8. ⌘P。遊戲在你剛才看的那塊地上開始，走過去開箱。
9. 點左上的遊戲名，最下面「言語 / Language」選 English：工具的字馬上變英文。遊戲、遊戲資料裡的名字都不變。

畫面上的字有日文和英文，預設日文；用詞照設計附錄 E，日文跟遊戲畫面一致，例如「宝箱」「撤離地点」。

**這一步不做**（各自在設計第 7 節的後面幾步）：

- 樣板、資料的表格、「誰用到它」、跳到掉落表再返回、⌘K 搜尋（第 2 步）。所以上面不擺 ← → 和搜尋。
- 模型與素材（第 3 步）；建築（第 4 步）；接線（第 5 步）；過場（第 6 步）；地形、新地圖（第 8 步）。
- **移動出生點**：看得到、不能改。它在 `maps/<圖>.json`，不在場景檔，也沒有自己的編號；改它要先讓工具能改第二種檔。觸發見第 12 節。
- **替還沒有場景檔的圖擺東西**（`biome_trial`、`kiriyu_town_graybox`、`kiriyu_incident_250m`、`pvp_corners_v1`）：打得開、看得到，盤子是灰的，寫明原因。理由同上：要在 `maps/<圖>.json` 加 `scene`。
- **備註**（設計圖 12 裡「旅館大廳」那一格）：場景檔沒有放它的地方，等樣板改場景檔版本時一起加（第 2 步）。
- **屬性欄打算式**、觸控板手勢、放進下載檔：這一步的目標用不到。算式在第 2 步做表格時加，觸控板看 T4 試用的結果，下載檔見第 12 節。
- **改 `pvp_arena`、`safehouse_team`**：工具打得開也改得了，但**推上去 CI 會失敗**。門、靶子、拾取物的位置與數值，安全屋三件東西的順序，都寫死在測試裡（`DoorTests`、`TargetTests`、`PickupTests`、`LootTests`、`ClientTests`、`SafehouseTests.cpp:358`～`:360`）。這一步的目標是 Kiriyu 撤離圖，它只被一個測試判：每個寶箱和撤離點都要從每個出生點走得到（`ExtractionTests.cpp:212`～`:262`），不寫死數量與位置。放在走不到的地方時，工具這一步不會說，CI 會說。兩件都列進第 12 節。

---

## 2. 前提

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 工具和遊戲只靠檔案往來，工具不連結遊戲；沒有工具遊戲照樣能跑 | `AGENTS.md` 第 1 節第 7、8 條；使用者 12-26「現在的方向就沒錯」 | 第 3～6 節 |
| P2 | 一個程式、四個工作區；第 1 步只有「關卡」 | `v8-arch-gyo2-tools-design-q1-q4`（Q1 是設計卡依使用者的話推定的，可推翻） | 第 7 節。推翻的話，底座與關卡的函式庫不變，只是各自有一個 `Main` |
| P3 | 遊戲本來就能讀的檔直接改，不經中間文件 | `v8-arch-gyo2-tools-for-the-game`；A.3 的「其他照建議」 | 第 8 節 |
| P4 | 工具打開的是整個專案，讀得到 catalog 與各種清單 | 同上 | 第 3.3 節 |
| P5 | 介面有日文和英文，可以切換，預設日文；只換工具的字，不碰遊戲內容。id 與命令名照舊英文 | 使用者 2026-12-26（設計第 4 節）；「說明檔裡種類與欄位的名稱算工具的字」是設計卡的解讀 | 第 3、4、7 節 |
| P6 | 場景檔格式維持 version 1；一個物件一列，種類決定欄位 | `scene-format.zh-Hant.md` | 第 8 節 |

**推翻的舊決定**：設計附錄 A.3 的七條，使用者 2026-12-26 已同意照設計改（第七條改成日文和英文），這份宣告不再另問。落到這裡的是：

| 舊決定 | 原本 | 這份宣告改成 |
|---|---|---|
| `v8-arch-map-scene-split`（「另一個工具」那半） | 場景編輯器是單獨的程式 | 一個程式裡的「關卡」。檔案照舊分開 |
| `v8-arch-gyo2-1212-t3-tools-no-catalog-d1`、`v8-arch-gyo2-1213-tools-mode-a-499-ea` | 作者的工具不知道內容根與 catalog | 工具讀它們。**寫** catalog 仍只有 AssetBuilder；第 1 步沒有要寫的 |
| `v8-arch-gyo2-1212-502-item-editor-intermediate-doc` 一類 | 先寫中間文件再轉 | 直接寫 `scenes/*.json` |
| T2「照 Goxel」 | 右鍵平移 | 右鍵轉頭（設計第 4.2 節）。舊工具自己的按鍵不動 |
| 「工具自己持有格式的知識」（#508 Q-AB-1；`scene-format.zh-Hant.md` 第 7 節） | 種類與欄位寫在工具裡，用對齊測試守 | 種類與欄位由遊戲寫出。工具自己只知道場景檔的外層（`version`、`id`、`objects[].id/set/data`） |

---

## 3. 說明檔從哪裡來

### 3.1 現在的問題

遊戲沒有一個地方能列出「寶箱有哪些欄位」。寶箱的欄位散在一個函式裡（`games/object_fps_pvp/src/world/Fixtures.cpp` 的 `ReadChest`）：

```text
成員名單   OnlyMembers(data, {"at", "yaw", "size", "color", "reach", "slots", "table"}, "a loot chest")
型別       data::Unsigned32(...)、data::String(...)
範圍       if (slots == 0 || slots > kMaxChestSlots) throw …
指到什麼   FindLootTable(tables.loot, id)
跨欄位     掉落表最多會出的件數 > slots → throw …
```

其餘七種一樣：`ReadFixture`、`ReadMerchant`、`ReadStash`、`ReadExtract`、`ReadDeploy`（`Fixtures.cpp`）、`ReadDoor`（`Doors.cpp:104`）、`ReadPickupPoint`（`Pickups.cpp:159`）、`ReadTarget`（`Targets.cpp:123`）。

### 3.2 做法：一張欄位表，讀檔和說明檔都用它

每一種寫一張表。讀檔照它解析與檢查，說明檔照它寫出。跨欄位的規則也登記在表上，附日文與英文各一句。

```cpp
// The chest's file form: read by the table, written into the description by the same table.
struct ChestFields { FixtureFields box; std::uint32_t slots; std::string table; };

const FieldTable<ChestFields>& ChestTable() {
    static const auto table = FieldTable<ChestFields>("a loot chest")
        .Part(&ChestFields::box, FixtureTable())
        .Integer("slots", &ChestFields::slots, {.min = 1, .max = kMaxChestSlots, .initial = 12}, {"枠の数", "Slots"})
        .Reference("table", &ChestFields::table, "loot_tables", {"ドロップ表", "Loot table"})
        .Rule("slots", {"枠が足りません。ドロップ表から出る数が入りません", "Too few slots for what the loot table can give"},
              &ChestHoldsItsTable);
    return table;
}
```

`.Rule` 與它的日文、英文兩句在 G2b 和 `check` 一起做，因為只有 `check` 會用到。G2a 的讀檔照舊拒收，英文訊息不變。

`ReadChest` 剩下「`ChestTable().Read(data, tables)`，把讀到的值放進 Component、算 digest」。

- **守什麼不變**：場景檔照舊、`sceneDigest` 照舊、拒收的英文訊息照舊。訊息有兩種來源：`data/JsonFields.hpp` 的共用函式，和各 reader 自己寫的句子（例 `Doors.cpp:116` 的 `swing is not 0 < |swing| <= pi`），所以表要能帶自己的英文句子。既有測試不改判定就要通過。
- **加一個欄位只改一處**：表加一行，讀檔與說明檔同時有它。漏不掉，因為沒有登記的成員讀不進來。
- **全部的種類都改**，不只寶箱和撤離點：一半用表、一半用舊寫法，之後每個人都要先查是哪一種；而且說明檔缺哪幾種沒有東西會說。G2a 之後，沒有表的種類編譯不過。

**別家怎麼做**：

| | 怎麼讓編輯器知道欄位 | 取捨 |
|---|---|---|
| Godot | 屬性登記時一起寫範圍與單位：`ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "light_temperature", PROPERTY_HINT_RANGE, "1000,15000.0,1.0,suffix:k"), …)`（`scene/3d/light_3d.cpp:415`） | **照它**：一次登記，存取與編輯器都用 |
| Bevy | `#[derive(Reflect)]` 加自訂屬性（`crates/bevy_reflect/src/attributes.rs:14`～`:39`），`bevy_remote` 再把 registry 寫成 JSON schema（`crates/bevy_remote/src/schemas/json_schema.rs`） | **方向相同**。偏離：C++20 沒有 derive，欄位要一行一行登記；登記的是檔案的欄位，不是 Component，因為場景檔的一欄不一定是一個 Component 成員（`table` 在檔裡是名字，進 World 是順位） |
| Hammer | 遊戲用 `DEFINE_KEYFIELD` 讀，編輯器讀另外手寫的 FGD | **不照**：兩份會走鐘。這是 `c2cf0fb8c` 原本的建議，已收回 |

### 3.3 說明檔的內容

第一版只寫能擺進地圖的東西。寶箱與撤離點的完整範例（撤離點的 `reach` 和寶箱相同，省略）：

```json
{
  "schema": "gyo.game_description",
  "version": 1,
  "product": "object_fps_pvp",
  "title": "Object_FPS_PVP",
  "content": "../../assets/object_fps_pvp",
  "maps": "maps/arenas.json",
  "player": {"file": "characters/player/character.json", "height": "body.height", "radius": "body.radius"},
  "lists": {
    "loot_tables": {"label": {"ja": "ドロップ表", "en": "Loot tables"},
                    "index": "loot/loot.json", "member": "tables"},
    "timelines": {"label": {"ja": "カットシーン", "en": "Cutscenes"}, "catalog_type": "timeline"}
  },
  "placeable": [
    {
      "kind": "extracts", "label": {"ja": "撤離地点", "en": "Extraction point"}, "first_id": 601,
      "at": "at", "yaw": "yaw",
      "box": {"size": "size", "pivot": [0.5, 0, 0.5], "color": "color"},
      "against_wall": false,
      "fields": [
        {"name": "at", "type": "position", "label": {"ja": "位置", "en": "Position"}, "unit": "m"},
        {"name": "yaw", "type": "angle", "label": {"ja": "向き", "en": "Direction"}, "initial": 0},
        {"name": "size", "type": "size", "label": {"ja": "大きさ", "en": "Size"}, "unit": "m", "initial": [1.2, 2.4, 1.2]},
        {"name": "color", "type": "color", "label": {"ja": "色", "en": "Color"}, "initial": [0.2, 0.8, 0.9]}
      ]
    },
    {
      "kind": "chests", "label": {"ja": "宝箱", "en": "Chest"}, "first_id": 801,
      "at": "at", "yaw": "yaw",
      "box": {"size": "size", "pivot": [0.5, 0, 0.5], "color": "color"},
      "against_wall": true,
      "fields": [
        {"name": "at", "type": "position", "label": {"ja": "位置", "en": "Position"}, "unit": "m"},
        {"name": "yaw", "type": "angle", "label": {"ja": "向き", "en": "Direction"}, "initial": 0},
        {"name": "size", "type": "size", "label": {"ja": "大きさ", "en": "Size"}, "unit": "m", "initial": [1.0, 0.6, 0.6]},
        {"name": "color", "type": "color", "label": {"ja": "色", "en": "Color"}, "initial": [0.45, 0.32, 0.18]},
        {"name": "reach", "type": "number", "label": {"ja": "操作できる距離", "en": "Use distance"}, "unit": "m", "above": 0, "optional": true,
         "help": {"ja": "未入力なら、ルールの距離を使います", "en": "If empty, the distance in the rules is used"}},
        {"name": "slots", "type": "integer", "label": {"ja": "枠の数", "en": "Slots"}, "min": 1, "max": 24, "initial": 12},
        {"name": "table", "type": "reference", "label": {"ja": "ドロップ表", "en": "Loot table"}, "list": "loot_tables",
         "help": {"ja": "箱の中身を決める表", "en": "What the chest holds"}}
      ]
    }
  ]
}
```

| 成員 | 意思 |
|---|---|
| `label`、`help` | 給人看的字，一定是 `ja` 與 `en` 兩種。工具讀到缺一種時顯示另一種，不拒收；遊戲的測試說出缺的是哪一個（K-18） |
| `icon` | 選填：盤子與清單畫哪一個圖示，寫工具的圖示的名字（第 7.5 節）。沒寫或工具沒有那個名字，畫 `unknown` |
| `content` | 內容根，相對於**專案資料夾**（使用者選的 `games/object_fps_pvp`），不是相對於說明檔。其他路徑都相對於內容根 |
| `maps` | 地圖清單。工具照它讀每張 `maps/<圖>.json` 的 `id`、`map`、`scene`、`floor`、`width`、`depth`、`spawns`，再由 `map` 的 id 經 catalog 找到方塊檔（用 Engine 的 `asset` 讀 catalog） |
| `player` | 人的大小寫在哪個檔的哪個成員。說明檔不抄 1.8 這個數字，否則改角色資料就會讓說明檔過期 |
| `lists` | 欄位能指到的東西，有兩種來源：一份清單檔（`index` → `member` 的每個檔 → `id`），或 catalog 裡某一型別的全部 id。工具自己讀，所以永遠是現在的 |
| `box` | 畫在 3D 裡的盒子。`size` 是一個成員名，或三個（門：`["width", "height", "thickness"]`），或固定三個數（拾取物、怪物點）；`pivot` 是位置落在盒子的哪裡（門是 `[0, 0, 0.5]`） |
| `against_wall` | 靠近牆時背面（−Z）轉向牆 |
| `initial` | 新放一個時填的值。`reference` 沒有 `initial`：填清單的第一筆，所以 `crate_common` 這種資料的名字不會寫進 C++。遊戲自己讀檔**不用 `initial`**：檔裡缺必填欄位照樣拒收 |

`type`：`number`、`integer`、`boolean`、`text`、`id`（a～z、0～9、`_`）、`choice`、`position`、`size`、`angle`（檔裡是弧度，畫面是度）、`color`、`reference`、`group`（底下再一組 `fields`）、`raw`（顯示原文，不能改裡面）。
範圍：`min`／`max`（含）、`above`（不含）、`nonzero`、`min_bytes`／`max_bytes`。

**拿現有的與排隊中的欄位對過一次**（2026-12-26）：

| 欄位 | 用什麼表示 |
|---|---|
| 門的 `swing`（不是 0，絕對值 ≤ π）、靶子的 `overhead`（兩選一） | `angle`＋`nonzero`＋`min`／`max`；`choice` |
| 商人的 `merchant` | `reference`，清單檔 `merchants/merchants.json` |
| 出發口的 `cutscene` | `reference`，catalog 的 `timeline` |
| 拾取物與怪物點的 `respawn: {"seconds": …}` | 選填的 `group` |
| 怪物點的 `spawn`（怪物本體分支） | `reference`，清單 `spawns/spawns.json` |
| 寶箱的 `name`（#628） | 選填的 `id`＋`max_bytes` |
| 拾取物的 `content`（一件物品，或一張表） | `raw`。唯一一個；工具不能從盤子放新的拾取物，只能複製現有的。第 2 步做物品與表時再展開 |

工具遇到不認得的 `type`：那一欄當 `raw` 顯示，不拒收整份。所以遊戲之後加新型別，舊的工具仍打得開。格式寫在 `tools/editor/docs/game-contract.zh-Hant.md`。

### 3.4 由哪個程式寫、放哪裡、怎麼知道過期

**程式**：遊戲多一個不開視窗的執行檔 `gyo_object_fps_pvp-inspect`，只連 `world` 函式庫，有兩個指令：

```text
gyo_object_fps_pvp-inspect describe <寫到哪個檔>
gyo_object_fps_pvp-inspect check <問的檔> <答的檔>
```

`describe` 不讀內容，所以不必知道內容根在哪。

| | A 新的小執行檔｜**採用** | B Client 加旗標 | C Match 加旗標 |
|---|---|---|---|
| 改 `src/client_main.cpp` | 不用（天空與 #628 正在改它） | 要 | 不用 |
| 啟動 | 不帶視窗、GPU、聲音 | 帶著，只是不用 | 不帶 |
| 進玩家的安裝檔 | 不進：不呼叫 `gyo_install_product_target` | 進 | 進 |
| 代價 | 多連結一個執行檔 | 玩家的程式多了作者用的指令 | 伺服器多了作者用的指令 |

欄位表本身在 `world`，所以那些日文與英文的字會跟著進 Client 與 Match（約幾 KB）；分出去的是指令，不是字。第 7 步（介面）要列出頁面的值時會需要 `client` 函式庫，那時這個執行檔再多連一個，介面不變。

**放哪裡**：只有一份，`games/object_fps_pvp/editor/description.json`，進 GitHub。有它的資料夾，就是「可以打開的遊戲」。

- **過期**：遊戲的測試重跑 `describe`，和進 GitHub 的逐位元組比，不同就失敗，訊息寫出要跑的指令。所以加了種類忘記重寫，CI 會說。
- **和設計第 5 節不同的地方**：設計寫「打開專案時，工具請遊戲重寫一次」。這裡改成**打開時只比對、不重寫**：在背後跑一次 `describe` 到暫存檔，和 GitHub 的那份不同，就提醒「ゲームのビルドと説明ファイルが合っていません。ビルドし直してください」。理由：有了上面那個測試，那份檔就是準的；會不同只有「抄下新的程式、還沒重新建置」這種情形，這時用舊的執行檔重寫，反而把新的蓋成舊的。

**工具怎麼找到遊戲的執行檔**：建置層本來就在 configure 時寫 `<建置目錄>/content/<產品>/bake.json`（怎麼更新內容，`build/cmake/GyoContent.cmake` 的 `_gyo_content_bake_file`）。加一個成員，列出這個產品用 `gyo_game_add_executable` 登記過的每一個執行檔，建置層不必認得 `inspect` 這個名字：

```json
"programs": {"main": "<絕對路徑>", "match": "<絕對路徑>", "inspect": "<絕對路徑>"}
```

- 工具從專案資料夾往上找到有 `build/target/_build/` 的那一層（到 repo 的根為止，也就是有 `.git` 的那一層），在底下每個 `*/content/<product>/bake.json` 裡挑 `inspect` 檔案時間最新的。不能用 `main` 挑：每一種建置的 Client 都輸出到同一個位置（`build/cmake/GyoRuntimeDeployment.cmake:47`）。也可以自己選建置資料夾，記在這台電腦。
- 這個排版只寫在 `foundation` 的一個函式裡。
- `bake.json` 維持 version 1：現有的讀者（`tools/asset_builder/src/Bake.cpp` 的 `ReadBakeFile`）只取它要的成員。多設定的產生器用 `file(GENERATE … CONDITION)` 只寫 `command` 用的那個設定。

---

## 4. 只檢查

**例子**：寶箱設成 4 格，但那張表最多會出的件數比 4 多。每一格單獨看都對，工具自己查不出來，遊戲會拒收。

問：還沒存的場景檔放在工具的資料夾，請遊戲「當作它就是那個檔」來讀。

```json
{"schema": "gyo.check_request", "version": 1,
 "content": "/…/assets/object_fps_pvp",
 "replace": [{"path": "scenes/kiriyu_extraction_250m.json", "file": "/…/candidate.json"}]}
```

答：

```json
{"schema": "gyo.check_answer", "version": 1,
 "checked": ["scenes/kiriyu_extraction_250m.json"],
 "problems": [
   {"path": "scenes/kiriyu_extraction_250m.json", "object": 802, "member": "slots",
    "message": {"ja": "枠が足りません。ドロップ表から出る数が入りません", "en": "Too few slots for what the loot table can give"},
    "detail": "object 1 (id 802): kind 'chests': …"}]}
```

- **指回地圖**：`object` 是物件的 id。點問題清單的那一列，畫面飛過去、選好它、右邊對到 `member`。沒有 `object` 的（整份 JSON 壞了）只列在清單。
- **一次列出全部物件的錯**，不是只有第一個。現在 `ParseScene` 遇第一個就停；改成內部逐個收集，`ParseScene` 回第一個、`check` 回全部，兩者走同一段程式。
- **`checked`**：真的讀到、檢查過的檔。場景要等武器、角色、物品、掉落表都讀好才讀得了（`PvpWorld.cpp` 的 `LoadGameContent`），所以 `loot.json` 有錯時，答的是「`loot.json` 有這個錯，場景沒有檢查到」。
- **`message` 可以沒有**：跨欄位規則用表上登記的那一句；其他由工具說「ゲームがこの物を読み込めません／The game cannot read this」。`detail` 是遊戲原本的英文訊息（不含檔名，因為候選檔的檔名不同），收在展開裡，供查問題用。
- **`replace` 只收 arena 引用的場景檔**；其他路徑回結束碼 2。第 2 步要檢查物品與掉落表時再放寬，不先做。
- **結束碼**：0＝檢查跑完了（有沒有問題看答的檔）；1＝沒跑成（原因在 stderr，不寫答的檔）；2＝參數或問的檔不對。程式裡讀檔失敗照 `AGENTS.md` 第 1 節第 9 條用回傳值交回，只說發生了什麼。
- **多久**：Client 在背後載入同一批內容，記錄是 0.65～0.99 秒（主 checkout `build/evidence/` 裡的 `content loaded in`，含這裡不讀的畫面資料）。`check` 本身**未量**；G2b 量「開程式、問一次、拿到答案」並把數字寫進 PR，設計第 2 步的換算靠它。
- **逾時**：`OS::Process::Run` 等到程式結束才返回，不能中途停。工具在背景執行緒跑它，畫面不卡；超過 10 秒就當作沒檢查到，晚到的答案不採用。關工具時不等它。

**兩層檢查**：

| 誰查 | 什麼時候 | 查什麼 |
|---|---|---|
| 工具，照說明檔 | 邊改邊查 | 必填、型別、範圍、**指到的東西在不在**；半個在牆裡、浮在空中、出了地圖 |
| 遊戲 | 停手 1 秒後，與存檔時 | 其他全部。工具不抄遊戲的規則 |

商人與過場的 id，遊戲讀場景時不查它們在不在（只有 Client 之後用到時才知道），所以 `check` 不會說；由工具照 `lists` 查，找不到就是錯誤。

**錯誤與提醒**：遊戲讀不了的、指到不存在的，是錯誤（紅）；其他是提醒（黃）。半個在牆裡：放的當下擋（變紅、放開等於取消，設計第 4.2 節）；檔裡本來就有的，或在屬性欄打出來的，只提醒。

---

## 5. 從某處開始玩

**例子**：剛在旅館二樓放了寶箱，按 ⌘P，人就站在二樓。

```text
gyo_object_fps_pvp --play <要求的檔>
```

```json
{"schema": "gyo.play_request", "version": 1,
 "map": "kiriyu_extraction_250m", "at": [128.5, 11.5, 204.0], "yaw": 1.57,
 "answer": "/…/play_answer.json"}
```

遊戲開始玩的那一刻，把結果寫到 `answer`：

```json
{"schema": "gyo.play_answer", "version": 1, "expedition": "kiriyu_extraction_250m", "at": [128.5, 11.5, 204.0], "moved": false}
```

`moved` 是 `true` 表示那裡站不下，改在出生點開始；工具照它說「そこには立てないので、出現位置から始めました」。
結束碼：0＝玩過、正常關掉；1＝沒開起來（沒有遠征用到這張圖、內容讀不進）；2＝要求的檔不對。所以「沒有答的檔又不是 0」就是沒開起來，工具把最後的輸出放進問題清單。

**工具按下試玩時做的事**：

```text
存檔（第 8 節）
  → 有草稿？ 說出哪一份，讓你選「先に直す」或「反映済みの内容で始める」
  → 跑 bake.json 的 command，把內容送到遊戲旁邊；失敗時照樣開，並把原因列進問題清單
  → 啟動 Client（programs.main），在背景執行緒等它
```

**能不能省掉「把內容送過去」，讓 Client 直接讀來源資料夾**（`c2cf0fb8c` 第 5.6 節與 brief 都標未確認，現在查清楚了）：

- 今天可以：把組裝腳本跑到暫存資料夾，結果和 `assets/object_fps_pvp` 逐位元組相同，只少了 `LICENSES` 與 `maps/.gitattributes`。
- 天空合併之後不行：`skies/kiriyu_mist_sky.ibl` 要先由處理器烘成貼圖，來源資料夾裡的是配方（分支 `claude/pvp-map-sky-aa6cd6` 的來源與部署比對過，catalog 與那個檔不同）。
- 所以走 `bake.json`。組裝腳本在 Mac 上重跑一次 0.33 秒；外面那層 `cmake --build` 的時間**未量**，T5 第一步先量。

**遊戲這邊**：

- 開場畫面照舊載入內容，載好之後不進選單，直接進單人局（`start.afterSplash` 已有位置，`src/client_main.cpp:826`～`:828`；離開開場的是 `src/client/Screens.cpp` 的 `LeaveSplash`）。
- **用哪條遠征**：先找第一段就是這張圖的，沒有再找任何一段是這張圖的，都照 `expeditions.json` 的順序。Kiriyu 撤離圖因此用 `kiriyu_extraction_250m`（關卡 `field`），不是安全屋那條的第二段。由遊戲決定，工具不讀遠征。沒有一條用到它就不開，說出原因。
- **站在哪裡**：`WorldOptions` 加一個選填的位置與朝向，`SpawnLocalPlayer`（`src/world/PvpWorld.cpp:1821`）有它就用它，沒有就照舊抽出生點。只有單人局有這個，Match 與連線局不收。
- **身上帶什麼**：你平常存檔裡**帶著的東西**（`carried`）的副本。遊戲看到 `--play` 就自己換到另一個 profile（`tool_play`），每次開始前把那裡的存檔重寫成「只有這份 `carried`」。所以試玩裡弄丟的、撿到的都不影響真的存檔，每次的起點也都一樣。沒有平常的存檔，或讀不進時，是空手。
  - 不能整份複製：存檔裡還有「沒打完的連線局」（`entry`，`Save.hpp`），開場畫面看到它就會先去接回（`Screens.cpp` 的 `EnterGame`），那會蓋掉試玩。
  - 由遊戲決定 profile，工具不必知道有這回事。
- 已經有一個試玩在跑時，再按一次是再開一個；工具不關掉別人的程式。

**工具這邊**：

- 起點是畫面正中央打到的那塊地面，朝向照鏡頭。打不到地面，或那裡站不下 `player` 的大小時，往外 2 m 找最近站得下的地方；再沒有，就不開並寫「ここには立てません」。站不下包括和場景裡的物件重疊：剛放的寶箱常常就在畫面正中央，站在它上面的話，遊戲會改到出生點。「最近」連高度差一起算，免得從高處的邊緣選到下面一層。已知限制：一開始就開著的門，工具照關著的位置避開，遊戲照開著的位置算，站在門扇轉到的地方時仍會改到出生點。
- **試玩中關掉工具**：視窗先關，工具的程序等遊戲結束才退出。`OS::Process::Run` 接著遊戲的輸出，工具先退出的話，遊戲下次寫記錄時管道已斷，在 Mac 與 Linux 上可能跟著結束（未確認）。這樣就不必在 Engine 加「開了就不管」的介面。

照 Godot：編輯器以另一個程序開遊戲並用參數指定場景（`editor/run/editor_run.cpp:153` 的 `--scene`）。差別是要求寫成檔，不是一串參數：Windows 不必處理引號，之後加「打開某一頁」也只多一個成員。

---

## 6. 三份約定的歸屬

| 約定 | 誰寫 | 誰讀 | 誰的測試守 |
|---|---|---|---|
| 說明檔 `gyo.game_description` | 遊戲 `describe` | 工具 | 遊戲線：寫出的＝進 GitHub 的（K-2）。**工具線**：讀得進那一份、每一種至少能放一個（K-1） |
| 檢查 `gyo.check_request`／`gyo.check_answer` | 工具問、遊戲答 | 互相 | 兩邊都用 C 的同一組範例檔 |
| 試玩 `gyo.play_request`／`gyo.play_answer` | 工具問、遊戲答 | 互相 | 同上 |
| `bake.json` 的 `programs` | 建置層 | 工具 | `tests/common/cmake`（遊戲線） |

- 範例檔放 `tests/editor/contract/`。遊戲的測試在 configure 時看這個資料夾在不在，不在就不登記那幾條並印出來；所以刪掉工具，遊戲的測試照樣成立（`AGENTS.md` 第 1 節第 8 條）。反過來，K-1 在 configure 時看說明檔在不在；刪掉遊戲，工具的測試用範例檔照樣成立。
- K-1 由 T1a 寫好，G1 排在 T1a 之後合併。說明檔一進來，K-1 就自動開始判它，不用誰回頭補。

---

## 7. 程式放哪裡

### 7.1 資料夾與函式庫

```text
tools/editor/
├─ foundation/        gyo_editor_foundation       共用底座，不開視窗
│   ├─ Description    讀說明檔；欄位的檢查
│   ├─ Project        打開遊戲：說明檔、地圖清單、catalog、各種清單
│   ├─ History        復原與重做（一份文件一條）
│   ├─ Saving         候選檔、草稿、備份、外面改了檔
│   ├─ GameProgram    在背後跑 describe、check、試玩
│   ├─ Problems       錯誤與提醒
│   └─ Words          工具自己的字：日文與英文
├─ foundation/gui/    gyo_editor_foundation_gui   外觀、鏡頭、把手、屬性欄、問題清單
├─ level/             gyo_editor_level            場景檔、放得下嗎、貼地、操作
├─ level/gui/         gyo_editor_level_gui
│   ├─ LevelWindow    盤子、清單、屬性、問題；所有改動都經過操作表
│   ├─ MapView        鏡頭、切屋頂、地圖的畫面
│   └─ Hand           滑鼠拖著的東西（一個或好幾個），放開之前不寫進文件
├─ app/               gyo_editor                  Main；接上 sdl_window、sdl_gpu
├─ app/gui/           gyo_editor_window           視窗本身，不含 sdl_*，測試連的是它
└─ docs/              game-contract.zh-Hant.md
```

依賴只有一個方向：`app → level → foundation → Engine`。

**四個工作區互不依賴怎麼守**：各自一個函式庫，標頭放在自己的 include 資料夾，只連 `foundation`。`level` 要 include 之後的 `data`，不連結就編譯不過，連結就在 `CMakeLists.txt` 看得見。設計附錄 A.4 寫「用現有的依賴檢查守住」，查過現況：`tests/common/plugin_boundary` 只判 `engine/` 與 SDL，不看工具之間；不為此加新的檢查（`AGENTS.md` 第 3 節：不加防誤用的守衛）。

**工具自己的字**放資料檔，不散在 C++ 裡：`foundation/words.json` 與 `level/words.json`，一筆一行，兩種語言並排，用現有的 `gyo_embed_text` 帶進程式。

```json
{"word": "save.done", "ja": "保存済み", "en": "Saved"}
```

- C++ 裡只寫 `save.done`。用詞照設計附錄 E。
- 切換在左上遊戲名的選單最下面，馬上換；記在這台電腦（第 8.3 節），不是專案的設定，也不進復原。
- 命令列的輸出照舊英文，和其他工具一樣。

**產品的詞**：`tools/editor/` 裡沒有 `chests`、`loot` 這些字；它們只在說明檔裡。測試用的範例檔除外。

### 7.2 用 Engine 與現有的什麼

| 東西 | 用法 |
|---|---|
| `shell` | 每個操作登記一次，視窗、命令列、測試都走它：`level.list`、`level.get`、`level.add`、`level.set`、`level.move`、`level.remove`、`level.copy`、`project.check`、`project.save` |
| `imgui`、`imgui_tool_window`、`world_imgui`、`imgui_render` | 視窗、檔案選擇、關窗提問。提示的英文字（`Save`、`Don't Save`…）寫死在 plugin 裡；加一個由工具傳入文字的選項，舊工具不傳就照舊。這是對 plugin 的唯一改動，在 T3 |
| `voxel_map`、`mesh_render`、`asset`、`json`、`math`、`io`、`os` | 地圖展開、畫、catalog、讀寫 JSON、射線與盒子、原子寫檔、跑程式 |
| 字型 | 不新增、不下載：預設字型已含日文與英文（`engine/modules/default_fonts`，BIZ UDPGothic）。`↺ ⌥ ⌫ ▸ ▾ ✕ ⠿ ⌕` 八個記號字型裡沒有，用到的畫成小圖示（第 7.5 節） |

**不從舊工具搬**：`voxel_map_editor` 的 `ChunkModel.cpp`（把一塊方塊轉成 `ModelData`，約 40 行）照抄一份進 `level/gui`。連結它的函式庫會讓「刪掉舊工具」弄壞新工具；抽成共用要改三個工具，已排「工具共用骨架」卡。`OrbitView` 不用：鏡頭改成會飛的。`DocumentHistory`（`tools/ui_editor`）照它的形寫成 template，不搬。

### 7.3 和現有六個工具並存

- `voxel_map_editor` **不改、不拆**。地形照舊在 Goxel 改、用它匯入；它寫 `maps/<圖>/`，新工具只讀，沒有兩邊都寫的檔。它存了新的地圖，新工具下次切回視窗時重讀。設計第 8 步做地形時才併進來。
- 另外五個也不動。打包維持現狀，多一個 `gyo_editor`；「只打包一個程式」等舊工具併完才成立。
- `config/tools.csv` 加一行 `editor`。`release` 是 `false`：第 1 步從自己的建置打開。放進下載檔見第 12 節。

### 7.4 視窗（設計第 4.1 節，圖 20、21）

- **上**：遊戲名（點開是最近的遊戲與語言）、「マップ」（設計的「關卡」，只有這一個工作區）、問題數、存檔狀態、試玩。
- **左**：選圖、盤子（說明檔的每一種）、這張圖裡的東西（照種類分組，可以打字過濾）。
- **中**：3D。滑桿「屋根を隠す高さ」、對齊的大小、一個和 `player` 一樣大的人。
- **右**：選到的屬性。**下**：問題清單，點開才出現。**最底**：現在能按什麼。

顏色、間距、字型盡量照設計圖：在 ImGui 的樣式裡集中設一次，不用它預設的外觀。視窗繼續用 ImGui 是使用者 2026-12-26 確認的（「繼續用 ImGui」）。

操作照設計第 4.2 節，不重寫。這裡補它沒定到的：

| 題 | 定法 |
|---|---|
| 物件長什麼樣 | 照說明檔畫盒子，加面向的箭頭與名字。遊戲裡的寶箱、撤離點現在也是盒子（`src/client/FixtureView.cpp`、`BoxModel.cpp`），所以看到的和遊戲一樣。之後有模型時，說明檔加一個成員指到模型的 id，工具畫模型、盒子留給選取 |
| 對齊 0.5 m 與現有的位置 | 現有座標是 0.05 的倍數，靠牆的寶箱在 `x = 103.65` 這種地方，不在 0.5 m 的格線上。所以拖曳時沿地面的兩個方向各自對齊；`against_wall` 的種類離牆 0.3 m 內時，朝牆的那個方向改成**貼住牆面**，沿牆的方向照樣對 0.5 m。拖箭頭時對齊的是移動量，不是座標（照 Bevy `crates/bevy_gizmos/src/transform_gizmo.rs:521`～`:549`） |
| 沿地面 | 射線打地圖的碰撞盒，只取朝上的面，隔著牆不穿過去；打不到時用那張圖的 `floor`（`pvp_arena`、`safehouse_team` 的地圖檔沒有地面） |
| 切掉屋頂 | 正式地圖的 8 個寶箱上方 4～7 m 都有屋頂或樓板。滑桿高度以上的面不畫、也不擋點選與射線。拖滑桿時只重做跨過那個高度的區塊 |
| 箭頭與圓環 | 站在選到的東西的位置上，好幾個時站在它們的正中間；大小跟著距離變，畫面上看起來一樣大。箭頭是地圖的 X、Y、Z，圓環只繞垂直軸轉（檔裡只有 `yaw`），每 15° 一格，按 ⌘ 不對齊 |
| 好幾個一起拖 | 滑鼠底下的那一個照上面對齊，其他的保持和它的距離；不會被牆轉向。有一個放不下就全部不放，紅的是放不下的那些。拖圓環時繞正中間轉。放開是一步 |
| 框選 | 盒子的中心在框裡就算，被屋頂的滑桿藏起來的不算；隔著牆的也會選到，左邊清單同時亮起來看得出來 |
| 好幾個的屬性 | 同一種才能一起改；不同種只寫有幾個。值不一樣的格子寫「複数の値」，點進去打字就全部變成一樣，刪光就各自變回原來的；不能從那裡左右拖，因為沒有可以開始的數字。位置與大小的三格各自算 |
| 寫回的小數 | 位置 4 位、角度 7 位（弧度，和現在檔裡的 `-1.5707963` 一樣），所以轉 90° 再轉回來，檔案不變 |
| 兩種語言的長度 | 英文通常比日文長。寬度從現在的字量出來，不照某一種語言寫死。放不下時：按鈕、操作提示與上方那一列的警告不折行也不截斷，整個移到下一行；標籤太長時，值放在它下面；句子才折行。底下的高度照「選了一個東西」時最多的行數留，選不選東西，3D 的大小都不變。日文、英文在視窗寬 1280、1440、1920 各測一次 |
| 滾輪 | 照原本的地圖編輯器（`tools/voxel_map_editor/src/gui/EditorWindow.cpp:762`、`src/Visibility.cpp:58`）：繞著注視點，拉近一格是距離乘 0.9，拉遠是除以 0.9，所以同樣的格數會回到原處；最近兩格，最遠看得到整張圖。注視點是畫面正中間看到的地方，平移時跟著走，轉頭或飛過之後重新量。選到的東西在畫面裡時，改繞著它，它在畫面上的位置不變，最近是離它的外緣兩格；繞著哪一個在開始滾時決定，滾到一半不換。照原本編輯器是使用者直接指定的，不同的地方記在第 17 節 |
| `0` 鍵 | 回到看得到整張圖，和剛打開時一樣；人留在原位。原本的地圖編輯器就有 |

---

### 7.5 圖示

起因：使用者 2026-12-27 問「icon可以加嗎？設計圖裡的icon都很不錯，但是我卻沒有在試用版裡看到。」

**素材**：[Bootstrap Icons](https://icons.getbootstrap.com) 1.13.2 的字型，MIT 授權。使用者 2026-12-28 決定整套換成它；原本是設計卡自己畫的折線，已拿掉。放兩個檔到 `tools/editor/foundation/icons/`：
- `bootstrap-icons.ttf`：整套，沒有刪減，加一個圖示只要在表裡加一列。從 npm 官方套件 `bootstrap-icons` 1.13.2 的 `.woff` 解開而成，字形沒有動（sha256 `c02575ff14372dbe0673975d0f5c593217eac90c8f8208ac71f6fec75d1a283c`）。
- `bootstrap-icons-LICENSE.txt`：用 `gyo_third_party_license` 登記，打包時會進授權清單。

**怎麼畫**：當成一個獨立的字型，交給 ImGui 畫。
- 工具的圖示名對到字型的哪一個字，寫在 `Icons.hpp` 的 `kIcons`。圖示名和以前一樣，遊戲的說明檔不用改。
- 字型用現有的 `gyo_embed_text` 嵌進程式，第一次畫圖示時加進 ImGui。
- 不併進文字的字型：它從 U+F900 起和漢字相容區重疊。工具的圖示不用那一段的字，由測試擋住。
- 顏色用當時的文字色，灰掉的按鈕跟著變淡。高密度螢幕上，和文字一樣細。

**哪一種用哪個圖示**：遊戲的說明檔寫，工具不寫死。
- `placeable` 加選填成員 `icon`，字串，值是 `kIcons` 裡的名字。
- 沒寫、或名字不認得：畫 `unknown`，不報錯。不是字串：整份不讀（既有規則）。
- 遊戲這邊由遊戲線在 `describe` 加（PR #655）。在那之前，正式的說明檔沒有 `icon`，畫出來都是 `unknown`。
- 加選填成員不必換 `version`（`tools/editor/docs/game-contract.zh-Hant.md` 第 1 節）。可用的名字列在同一份文件的第 2.2 節。

**用在哪裡**

- 盤子：三欄，圖示 22 px 在上、名字在下。名字放不下一行就折成兩行；有任何一個折成兩行還放不下，全部改成兩欄，再不行一欄。每一格一樣高。三欄時格子間距 5、左右留白 3，英文最長的字（「Departure」80 px）才放得下。
- 「這張圖裡的東西」：每一組的名字前面，16 px。
- 過濾的格子：前面放 `search`。英文的提示改成「Name or number」，原來的字被圖示擠掉尾巴。
- 「問題なし」：前面放 `check`。
- 屬性的「元の値に戻す」與「クリア」：換成 `reset` 與 `close`，滑鼠停上去出現原來的字。
- 「試玩」的 `play`：T5b 做那個按鈕時放。

**這一步用不到的**
- `back`、`forward`，和上方的 ⌘K 搜尋：第 1 步沒有這兩個功能，第 1 節已寫「上面不擺 ← → 和搜尋」，是第 2 步的事。
- `collapsed`、`expanded`：清單與下拉格子的三角形是 ImGui 自己畫的，不靠字型，現在就看得到，不必換。
- `grip`：第 1 步沒有拖曳排順序。
- `key_option`、`key_delete`：操作提示現在寫 Alt、Delete，兩種系統都看得懂，不換。

**測試**（視窗測試，不開視窗）
- 說明檔寫了 `icon` 的種類畫那個圖示；沒寫、不認得的畫 `unknown`；不是字串的不讀。
- 每一個圖示畫出來都在自己的格子裡（抗鋸齒的邊最多多 1 px），而且不是空的。
- 日文與英文各一次：盤子每一個名字都完整、在自己的格子裡、不互相蓋住。用八種的名字試，包括最長的。
- 按圖示的「元の値に戻す」「クリア」，結果和現在一樣；停上去看得到字。
- 突變約 12 條。
- 補上 T4a 留下的：用滑鼠拖「屋根を切る」的滑桿。
- 離屏截圖兩種語言各一張，看 22 px 清不清楚。日文、英文與暗掉的按鈕都看。

### 7.6 T5a 會出現的畫面與字

沒有新的視窗。都放在現有的三個地方，樣式不變。`{ }` 是工具填進去的。

**(a) 左上的遊戲名點開，在「言語 / Language」上面多一段：選建置資料夾**（第 3.4 節）

| 什麼時候 | 日文 | 英文 |
|---|---|---|
| 這一段的標題 | ゲームのビルド | Build of the game |
| 滑鼠停在標題上 | 保存する前の検査に使います。ふつうは自動のままで使えます | It checks what you save. Automatic is fine in most cases |
| 第一個選項，預設 | 最新のビルド（自動） | Latest build (automatic) |
| 第二個選項，打開系統選資料夾的視窗 | ビルドのフォルダーを選択… | Select a build folder… |
| 選項下面，灰字 | 使用中：{folder} | In use: {folder} |
| 同一個位置，一個都找不到時 | ビルドが見つかりません | No build was found |

- 選的是一個建置目錄（底下有 `content/<產品>/bake.json`）。記在這個專案的 `view.json`，命令列也用同一個。
- 選到的資料夾不能用時，留著原本的，並在上方那一列寫下面第一句。選好的後來不見時，上方那一列下面多一條，寫第二句，旁邊直接放「最新のビルド（自動）」和「ビルドのフォルダーを選択…」兩個按鈕。**不自動換成別的**：用另一個版本的遊戲檢查，通過了也不算數。

| 什麼時候 | 日文 | 英文 |
|---|---|---|
| 選到的資料夾裡沒有 | このフォルダーには、このゲームのビルドがありません | This folder has no build of this game |
| 選好的後來不能用 | 選択したビルドが使えません | The selected build cannot be used |
| 兩句共用，滑鼠停在上面 | {folder}（下一行是原因） | {folder} |

**(b) 問題清單多一條警告：比對說明檔**（第 3.4 節）

| 什麼時候 | 日文 | 英文 |
|---|---|---|
| 遊戲寫的和進 GitHub 的不同 | ゲームのビルドと説明ファイルが合っていません。ビルドし直してください | The game's build and its description do not match. Build the game again |
| 遊戲的程式沒寫出來 | ゲームのビルドと説明ファイルを比べられませんでした | The game's build could not be compared with its description |

還沒建置時不寫：「ゲームがまだビルドされていない」已經有別的地方會說。

**(c) 畫面上方中間的提示框：外面改了檔**（第 8.4 節）

| 什麼時候 | 日文 | 英文 |
|---|---|---|
| 我沒改過，換成新的了 | エディターの外で変更されたので、新しい内容を読み込みました。元に戻せるのは、これ以降の変更だけです | This file changed outside the editor, so the new version is shown. Only changes from here on can be undone |
| 改過的檔讀不懂 | エディターの外で変更されましたが、読み込めません。前の内容を表示しています | This file changed outside the editor but cannot be read. The earlier version is shown |
| 檔案不見了 | このマップのファイルがなくなりました。前の内容を表示しています | This map's file is gone. The earlier version is shown |
| 地圖檔裡這張圖的設定（地形、場景、地面高度、大小）改了，而我有沒存的修改 | マップの設定がエディターの外で変更されました。保存すると、マップを読み直します | The map's settings changed outside the editor. The map is reloaded when you save |
| 兩邊都改了：現有的那句問題下面，多一份清單的標題 | 違う所 | Differences |
| 清單的一行 | {thing}：値が違う | {thing}: different values |
| 清單的一行 | {thing}：自分の変更だけにある | {thing}: only in mine |
| 清單的一行 | {thing}：外の変更だけにある | {thing}: only in the other |
| 超過 8 行時的最後一行 | ほか {count} 個 | and {count} more |
| 物件都一樣，不同的是別的 | 物は同じです。並び順か、ほかの項目が違います | The objects are the same; their order or something else differs |

「保存すると、マップを読み直します」那一列的做法（存好就自動重讀）是使用者 2026-12-28 核准的改動。

`{thing}` 是清單上的叫法，例如「宝箱 803」。問題的兩句（このファイルは、エディターの外で変更されています／エディターの外で、別の下書きが保存されています）和兩個按鈕（自分の変更を残す、外の変更を使う）是原本就有的。

### 7.7 T5b 會出現的畫面與字

沒有新的視窗。

**(a) 上方那一列的最右邊多一顆按鈕**，綠字，圖示是塗滿的三角形。沒有開著的地圖、讀圖中、正在準備另一個試玩時灰掉。鍵是 ⌘P（Windows、Linux 是 Ctrl+P）。

| 什麼時候 | 日文 | 英文 |
|---|---|---|
| 按鈕 | テストプレイ | Playtest |
| 滑鼠停在按鈕上 | 画面の中央に見えている場所からゲームを始めます（{key}） | Starts the game from the place in the middle of the view ({key}) |
| 按下去到遊戲回答之間，寫在「保存済み」的位置 | ゲームを準備中… | Starting the game… |

**(b) 上方那一列的下面多一條**，有話要說時才出現，位置和「選択したビルドが使えません」那一條相同

| 什麼時候 | 日文 | 英文 |
|---|---|---|
| 站不下，附近也沒有（旁邊有關掉的按鈕） | ここには立てません。立てる地面が画面の中央に来るように、視点を動かしてください | Nobody can stand here. Move the view until there is ground to stand on in the middle |
| 遊戲改在出生點開始（旁邊有關掉的按鈕） | そこには立てないので、出現位置から始めました | There is no room to stand there, so the game started at a spawn point |
| 存了，但有檔案沒進遊戲 | まだゲームに反映されていないファイルがあります：{files} | These files are not in the game yet: {files} |
| 上一句的第一個按鈕：不開遊戲，打開問題清單 | 先に直す | Fix them first |
| 上一句的第二個按鈕 | 反映済みの内容で始める | Play without them |
| 關掉的按鈕，滑鼠停在上面 | 閉じる | Close |

**(c) 問題清單**：試玩出問題時列一條警告，下面附遊戲或建置最後印出的內容，並自動打開清單。下一次試玩時清掉。

| 什麼時候 | 日文 | 英文 |
|---|---|---|
| `command` 失敗 | ゲームの内容を更新できませんでした。前の内容で始めます | The game's content could not be updated. The game starts with the earlier content |
| 沒有建置，或沒有 `main` | テストプレイを始められません。ゲームがまだビルドされていません | The playtest cannot start. The game is not built yet |
| 沒開起來 | テストプレイを始められませんでした | The playtest did not start |
| 開始之後異常結束 | テストプレイが異常終了しました | The playtest ended unexpectedly |

載入途中關掉遊戲不算錯誤，什麼都不寫。

## 8. 存檔

### 8.1 不弄丟工具不認識的東西

讀進來的是整棵 JSON。改一個值只換那一個成員，其他的成員、順序、數字的原文都留著（Engine `json` 的 `Document`、`WriteValue`）。

- **說明檔沒有的欄位**（例如說明檔過期，遊戲剛加了一欄）：留著，屬性欄最下面列成「説明にない項目」，不能改。
- **說明檔沒有的種類**：清單裡是灰的，不畫、不能搬，可以刪；存檔原樣寫回。照 Godot 的 `MissingNode`（`scene/resources/packed_scene.cpp:297`～`:400`）。
- **外層多的成員**（之後物件互動第 4 批的 `on`）：留著。遊戲現在的 `ParseScene` 也不拒收它們。

**換行**：`assets/object_fps_pvp/scenes/*.json` 與說明檔在 `.gitattributes` 寫 `text eol=lf`（C），免得 Windows 上 git 換成 CRLF，「沒改就存、檔案不變」就不成立。

**排版**：一個物件一行，`Layout{.indent = 2, .lines = 2}`。用腳本模擬過：`kiriyu_extraction_250m.json`、`safehouse_team.json` 重寫後逐位元組相同。`pvp_arena.json` 是多行排版，第一次用工具存會整份重排、數值不變。怪物本體的分支正在改這個檔，所以不預先重排；這一步也不用工具改它（第 1 節）。

### 8.2 存檔的順序

一條規則：**遊戲檢查過、沒有錯的，才寫進遊戲讀的那一份；其他都是草稿。**

```text
⌘S
 ├─ 1. 候選檔寫進工具的資料夾
 ├─ 2. 工具照說明檔檢查
 ├─ 3. 請遊戲 check
 ├─ 這張圖有錯誤，或沒檢查到 ──→ 候選檔留成草稿。遊戲讀的那份不動。上面寫「下書き 1」和原因
 └─ 檢查過、沒有錯誤
      ├─ 4. 磁碟上的檔還是我開始改的那一版嗎？ 不是就停下來問（8.4）
      └─ 5. 先寫暫存檔再換名，換上去；刪掉草稿
```

- **沒檢查到**是指遊戲還沒建置、檢查逾時、或別的檔壞了所以輪不到這張圖。這時也留草稿，並說怎麼解：「ゲームがまだビルドされていません」「`loot/loot.json` を直すと、検査できます」。不直接存的理由：萬一寫進去的那份遊戲讀不了，遊戲整個打不開；草稿不會弄丟東西，解決之後再按一次 ⌘S 就進去。
- **別的檔有錯，但這張圖檢查到了**：照存。那個錯列在清單，不擋。
- 寫到一半斷電或磁碟滿了：第 5 步用 Engine 的 `WriteFileAtomically`，遊戲讀的那份要嘛是舊的、要嘛是新的。寫不進去時草稿還在，並說出原因。
- 「遊戲讀的那一整組永遠互相對得上」：第 1 步只有場景檔會被寫，`check` 又是拿它和其他現有的檔一起讀，所以通過就對得上。

### 8.3 草稿、備份放哪裡

```text
<使用者資料夾>/GYO/editor/
├─ settings.json                          語言、最近的遊戲
├─ settings.unread.json                   讀不懂的 settings.json，換掉之前留的一份
└─ projects/<產品>-<專案路徑的 hash>/
   ├─ backups/scenes/<場景檔>.<編號>.json  每兩分鐘，有沒存的改動才寫；每個視窗各一個，正常關掉就刪
   ├─ work/                               問遊戲時的暫存檔
   └─ view.json                           上次的圖與鏡頭、選的建置資料夾

<內容資料夾>/_editor/                      例：assets/object_fps_pvp/_editor/
├─ drafts/scenes/<場景檔>.json             還不能進遊戲的
└─ set_aside/scenes/<場景檔>.<hash>        二選一時沒選的那一份
```

人做的東西（草稿、沒選的那一份）跟著內容走，只對這台電腦有意義的（備份、暫存檔、鏡頭）放使用者資料夾，用 Engine 的 `OS::Files::UserDataDirectory`（`v8-arch-gyo2-tools-handoff`，2026-12-31；在那之前草稿也在使用者資料夾）。都不放 repo 的 `build/`：清建置就沒了。遊戲不讀這兩處，GitHub 也看不到（`.gitignore` 的 `/assets/*/_editor/`）。兩個工作樹各有各的草稿：草稿在各自的 `assets/`，使用者資料夾那邊靠路徑的 hash 分開。檔名用場景檔的路徑，不用圖的 id：兩者可以不同（`pvp_training_v1` 用的是 `scenes/pvp_arena.json`）。

**草稿和備份各記一筆「從哪一版開始改的」**（那時正式檔的 hash）。例：寶箱改壞了留成草稿，關掉工具；之後 Claude 在同一個場景檔加了兩個撤離點；再打開工具接著草稿改好、存檔。沒有這一筆，那兩個撤離點會不聲不響消失。有了它，第 4 步會停下來問。切換分支、當掉後接回也是同一條路。

**代價**：草稿不進 GitHub；把 `assets/` 給別人時才會一起過去。刪工作樹或 `git clean -x` 會連草稿一起刪，所以清工作樹前先看 `_editor/`。

再打開時：有草稿就接著草稿，並寫「下書きを開いています」；有備份（上次當掉了，或別的視窗正開著同一張圖）就一份一份問要不要接回。接回是換掉整份，復原步驟清掉；正在看的內容如果正式檔裡沒有，先另存到 `set_aside/`。

### 8.4 外面改了檔

每秒看一次開著的場景檔、它的 `maps/<圖>.json` 與指到的清單的大小與時間（`Files::Stat`）；存檔前與接回草稿時比 hash。不用 `FileWatch`，它只在開發的建置裡有。

- 我沒改過：換成新的，說一聲。那之前的復原步驟清掉，因為它們是對舊內容做的。
- 兩邊都改了：列出不一樣的物件，選「自分の変更を残す」或「外の変更を使う」。第 1 步是整份二選一，不逐個合併；沒選的那一份留一份在 `set_aside/`。
- **草稿也算「外面改了」**：視窗開著的時候，命令列（或另一個視窗）可能在同一張圖留下草稿。每秒看的檔加上草稿；存檔前發現磁碟上的草稿不是自己寫的那一份，就照上面兩條處理，不直接蓋掉。這一條在 T4 做，交使用者試之前要做完。
- **正在拖、正在打字、正在存檔時先不換**，結束之後再看。
- `maps/<圖>.json` 或清單改了：重讀專案，文件與復原步驟留著，問題重新檢查。這張圖自己的設定改了時，沒有沒存的修改就重開這張圖；有就說一聲，等存好再自動重開（第 7.6 節；使用者 2026-12-28 核准，原本是存檔後自己重開）。
- 說明檔也一起看。遊戲重新建置之後，會自己再比對一次說明檔，不必重開工具。

### 8.5 編號

- 新的號＝這一種「檔裡最大的號、記著的號、`first_id − 1`」取最大再加一；撞到別種在用的、或**任何一種記著的**，就往上找空的；超過 99,999 不給放。
- **刪掉的號不再用**（`scene-format.zh-Hant.md` 第 3 節）。只有刪掉的正好是最大號時，下一個才會重複用到，所以那時在場景檔頂層記一筆 `"last_ids": {"chests": 809}`。其他時候不寫，沒刪過東西的檔不會多出這一行。
- **什麼時候算用過**：存進正式檔的那一刻。存檔時拿新的內容和上一次的正式檔比，少掉的號比剩下的最大號還大，就記。所以「新增、存檔、⌘Z 退過存檔點、再存」也會記到；沒存過就退掉的不算用過，號會收回。
- 它放在場景檔裡，不放工具的資料夾：換一台電腦、手改檔案的人都要看得到。遊戲不用改：頂層多的成員本來就不拒收，也不進 `sceneDigest`。格式頁在 C 就加上這一句，因為 T2 就會寫它。
- 編號不能改。

### 8.6 復原

一張圖一條，步數不限。一步記整份物件的清單，沒動過的物件共用同一份資料，所以一步的成本是一串指標（最大的出貨場景是 12 個物件）。一次拖曳、一次打完的欄位、一次多選的修改都是一步。存檔之後還能退；退到和檔案一樣時，存檔狀態回到「保存済み」。

---

## 9. 判定與測試

測試守機制的約定，不守畫面長相。C 的範例檔兩邊共用。**測試不寫死出貨的場景**：使用者用這個工具改的就是它們。

| # | 判定 | 在哪個 PR | 突變條款 |
|---|---|---|---|
| K-1 | 工具讀得進遊戲進 GitHub 的說明檔，並用每一種的 `initial` 造出一個通過自己檢查的物件（`reference` 填清單第一筆；有必填 `raw` 的種類略過，它本來就不能從盤子放） | T1a 寫，G1 合併起生效 | 有 |
| K-2 | 說明檔由程式重寫後，和進 GitHub 的逐位元組相同 | G1 | 有 |
| K-3 | 說明檔寫的範圍，就是遊戲收的範圍：給邊界值，遊戲收；給界外一步，拒收；拿掉必填，拒收；拿掉選填，照收。對說明檔的**每一欄**自動產生，`group` 進到裡面，`raw` 只驗必填與否 | G1、G2a | 有 |
| K-4 | 改成欄位表前後 `sceneDigest` 相同：每一種在自己改用欄位表**之前**的程式上，用測試自己的場景（每種至少一個，選填欄位有寫與沒寫各一）記下數值，之後不准動它。G1 的第一個 commit 記門、靶子、拾取物；G2a 的第一個 commit 記其餘。三份出貨場景的前後數值另外寫進 PR，不進測試 | G1、G2a | 有 |
| K-5 | `check` 列出這張圖所有讀不進的物件，各帶 id 與成員；第一條的 `detail` 和 `ParseScene` 給的是同一句；前面的檔壞掉時，`checked` 裡沒有這張圖 | G2b | 有 |
| K-6 | `check` 用 `replace` 的檔，不用磁碟上的；指到不是場景的路徑就拒絕 | G2b | 有 |
| K-7 | 有起點的單人局，第 1 步人就在那裡；站不下時在出生點，而且答的檔說 `moved`；沒有起點時照舊；用的遠征照第 5 節的順序 | G3 | 有 |
| K-8 | 試玩不改平常的存檔；帶著它的 `carried`；`entry` 不帶過去，所以不會去接回連線局 | G3 | 有 |
| K-9 | 不認識的欄位、種類、外層成員、數字原文，改了別的物件之後逐位元組不變 | T2 | 有 |
| K-10 | 沒改就存，檔案不變；改一個寶箱的位置，只有那一行不同 | T2 | 有 |
| K-11 | 有錯誤、或沒檢查到時，遊戲讀的那份一個位元組都不動，草稿裡是我的修改 | T1b | 有 |
| K-12 | 換名那一步失敗時，原檔完整、草稿還在 | T1b | 有 |
| K-13 | 外面改了檔而我也改了，存檔不會直接蓋掉。三種情形：工具開著時、關掉後接回草稿、當掉後接回備份 | T1b | 有 |
| K-14 | 用過的號不再出現：刪掉最大號、存檔、重開；別種溢進來的號刪掉後；新增、存檔、退過存檔點、再存 | T2 | 有 |
| K-15 | 任一串操作全部退回，文件和開始時相同；重做之後和退回前相同 | T1b、T2 | 有 |
| K-16 | 半個在牆裡的位置放不進去；貼著牆、站在地上的放得進去 | T2 | 有 |
| K-17 | 視窗裡的新增、拖曳、改值，經過的是 `shell` 登記的那些操作 | T3、T4 | — |
| K-18 | 兩種語言都有：說明檔的每個 `label`、`help`、規則的句子（遊戲線），`words.json` 的每一筆（工具線）。缺的時候說出是哪一個；切換語言之後，文件、復原與檔案都沒變 | G1、T1a、T3 | 有 |

- 視窗的測試沿用 `tests/item_editor` 的形：不帶後端，直接餵 ImGui 輸入。
- **CI 涵蓋**：以上都在 Windows 與 Linux 的 CPU 測試跑。CI 不涵蓋：真的開視窗、GPU 畫面、`bake.json` 的命令接真的 Client。前兩件由 T4 的試用補，第三件由 T5 的補。
- 人手寫的突變只有表上標「有」的那些；其餘照 card-flow 第 4.3 節自動選。

**交你試兩次**（測試卡，一次一個案例；每個都附一張設計圖對照；都在 Kiriyu 撤離圖）。都在那個 PR 審查完、最後一次 L1 之前，所以手感不對還改得到。

**兩次改成一次，在 T5**（使用者 2026-12-26：「不用管試用先繼續。按設計走」）：T4a、T4b 不等試用的回答，下面第一次的案例併進 T5 那一次。使用者中途想試時由主會話安排，用已備好的複本。

**第一次（原定 T4a）**：能放、能搬、能改、能存。還沒有的寫在試用說明的開頭：箭頭與圓環把手、多選、每兩分鐘備份與當掉後接回（所以當掉會丟掉沒存的修改）、左右欄收起來；這些在 T4b，和第二次一起試。

1. 第一次打開，選遊戲資料夾，走到 Kiriyu 撤離圖。切成 English 再切回來。
2. 放一個寶箱、讓它靠牆、放一個在牆裡看它拒絕、Shift 拖出一排。
3. 搬撤離點、刪一個寶箱、一路 ⌘Z 回到原樣。
4. 把寶箱的「枠」改成 99，看問題清單，⌘S 看草稿；關掉再開，草稿還在；改回來再存。
5. 關掉工具再開，回到同一個角度。

- **用專案的複本**，不動正式的檔。存檔會真的寫進複本的 `scenes/kiriyu_extraction_250m.json`，試完丟掉。
- **那時遊戲的「只檢查」（G2b）可能還沒好**，而沒檢查過的一律留草稿（第 8.2 節）。所以這次用測試的替身：一個照 C 的格式回答「檢查過、沒有問題」的小程式，放在 `tests/editor/`，由複本的 `bake.json` 指過去。說明檔也用 C 的範例。替身只在測試裡，工具沒有「跳過檢查」的開關。
- 步驟開頭先告訴你：「這次遊戲的檢查是替身，存進去的檔只丟棄、不進 master」。T4a 試用時 G2b 已經合併的話，就用真的 `check`，不用替身。
- 因此第一次試的是工具自己查得出來的錯（枠最多 24）；遊戲才查得出來的，在第二次試。

**第二次在 T5**：用真的遊戲。

1. 把寶箱改成 4 格、掉落表裝不下，看遊戲說的那一句；改回來再存。
2. ⌘P，從旅館裡開始，打開剛放的箱子；離開後確認平常的存檔沒變。
3. 試玩中關掉工具，遊戲繼續。

---

## 10. 拆 PR

模型／檔位：實作 Opus／high；設計審查 Opus／high；檢證者 Opus／high。不用小模型。
理由：上段；實作要先讀懂既有的讀檔與視窗程式，屬於 high；沒有需要 xhigh 的調查。
**純淨 Code Review**：T1a、T1b 與 G1 用 **Fable／high**，因為底座與欄位表是之後每一步都站在上面的機制，照 `agents/navigator.md` 當成「準じる複雑な Feature」；其他用 Opus／high（工具與遊戲層）。C 只有文件與範例檔，不做。

行數是改動行（增＋刪，含測試與文件）。參考：`tools/ui_editor` 程式 5,597＋測試 4,065；`tools/item_editor` 2,740＋1,934。

| PR | 內容 | 估計 | 上限 | 合併要等 |
|---|---|---|---|---|
| C | 格式頁、範例檔（說明檔、檢查與試玩的問與答，好的與壞的各一組）；場景格式頁加 `last_ids`；換行設定 | 480（實際） | 800 | — |
| T1a | 底座，不開視窗：說明檔、欄位的檢查、打開專案、兩種語言的字、`gyo_editor info` | 2,446（實際） | 2,500 | C |
| T1b | 底座，不開視窗：復原、存檔與草稿、請遊戲檢查 | 1,739（實際） | 1,800 | T1a |
| T2 | 關卡，不開視窗：場景檔、貼地、放得下嗎、編號、操作與命令列 | 2,641（實際） | 2,800 | T1b |
| T3a | 不開視窗就能判定的：會飛的鏡頭、切屋頂、滑鼠底下是哪一個、設定檔與上次的角度、plugin 的提示文字 | 1,342（實際） | 1,350 | T2 |
| T3b | 視窗：第一次打開、分區、地圖、清單、選取、唯讀的屬性欄、語言選單 | 3,836（實際） | 3,600 | T3a |
| T4a | 視窗：盤子、拖曳、複製、刪、復原、改屬性、問題清單、存檔與草稿、不蓋掉別人的草稿；檢查的替身。**交使用者試** | 4,349（實際） | 4,000 | T3b |
| T4b | 視窗：箭頭與圓環把手、多選與框選、每兩分鐘備份與接回、左右欄收起來、顯示外層成員、清 `work/`、窄視窗放不下的操作提示不畫（後來改成換行，第 7.4 節〈兩種語言的長度〉）；圖示（第 7.5 節） | 4,600（實際） | 5,000 | T4a |
| T5a | 外面改檔（第 8.4 節）、比對說明檔與自己選建置資料夾（第 3.4 節）；字在第 7.6 節 | 1,850 | 1,900 | T4b、G1 |
| T5b | 試玩（第 5 節）。**交使用者試** | 1,600 | 1,900 | T5a、G3；交試要等 G2a、G2b |
| G1 | 欄位表、`describe`、新的執行檔、`bake.json` 的 `programs`；門、靶子、拾取物 | 1,804（實際，含圖示 #655 的 50） | 2,500 | C、T1a |
| G2a | 商人、倉庫箱、出發口、撤離點、寶箱、怪物點改用欄位表；格式頁 | 1,000 | 1,300 | G1、怪物本體第 2、3 個 PR、#628 |
| G2b | `check` | 1,000 | 1,300 | G1、怪物本體第 2、3 個 PR、#628 |
| G3 | `--play` | 930 | 1,100 | C、怪物本體第 2、3 個 PR |
| 合計 | | 約 29,000（已合併的 23,237） | **33,000** | |

- **行數由主會話管**：功能沒有增減，多的是測試、突變或審查指出的修正時，超過上限 15% 以內就繼續做，回報時寫一句原因；超過 15% 或功能有變，停下來告訴主會話。合計 33,000 是硬上限。功能增減、做法和核准的不同，仍要先問使用者（2026-12-26）。
- **T4、T5 動工前把測試與突變算進去重估一次**，告訴主會話；T4 重估超過 3,000 就先提出怎麼切（主會話 2026-12-26）。
- **T3 動工前看過，拆成 T3a、T3b**：照「算的」和「畫的」切，和 T1、T2 同一種切法。T3a 不開視窗、每一件都有測試判。
- **T4 拆成 T4a、T4b**：重估含測試與突變約 5,000 行。切法是「少了就沒有東西可以試」的留在 T4a，其餘到 T4b。G1 不拆：欄位表要有真的種類用它，才知道形狀對不對。T1a 超過 2,000 行，約三分之一是測試與突變清單。
- **T3 不單獨交你看**：看得到的畫面整套做完才給（2026-12-26 使用者的做法）。T4a 做完就交；只等 T5 的話，前面約一萬行你都看不到，手感不對也太晚。
- **G1 先做門、靶子、拾取物**：佇列裡的分支都沒有改 `Doors.cpp`、`Targets.cpp`、`Pickups.cpp`；`Fixtures.cpp` 正由 #628 改。它們也是最難用表寫的三種，先做就先知道 C 的型別夠不夠。
- G1 到 G2a 之間，說明檔只有三種。這段期間工具用 C 的範例檔開發，範例檔有寶箱與撤離點。

**撞檔**（2026-12-26 用 `git diff origin/master...<分支>` 查）：

| PR | 會動到的既有檔 | 誰也在改 |
|---|---|---|
| G1 | `Doors.cpp`、`Targets.cpp`、`Pickups.cpp`；遊戲的 `CMakeLists.txt`；`GyoContent.cmake`、`GyoGameProject.cmake` | `CMakeLists.txt`：設定頁、結算頁、天空、怪物本體、#628、任務、多人撤離。都是加一兩行 |
| G2a、G2b | G2a：`Fixtures.cpp`、怪物點的讀檔、`SceneKinds.hpp`／`.cpp`。G2b：`Scene.cpp`、`PvpWorld.cpp` 的 `LoadGameContent`、G1 新增的 `inspect_main.cpp` | #628、怪物本體 → 排在它們後面 |
| G3 | `client_main.cpp` 的參數段、`Screens.cpp`／`.hpp`、`ClientWorld.cpp` 的 `ClientSoloWorld`、`PvpWorld.*` 的 `WorldOptions` 與 `SpawnLocalPlayer` | 天空、#628、設定頁、結算頁、多人撤離、怪物本體；每處幾行，誰後合併誰跟上 |

**建議開兩張卡**：這張卡做 C 與工具線；另開一張「遊戲線」做 G1～G3。核准後由主會話開。

---

## 11. 停止條件

碰到任何一條就停下回報，不自己換做法。

1. 任一 PR 超過它的上限（第 10 節寫了 15% 以內可以繼續的情況），或合計會超過 33,000 行。
2. 三份約定在 C 合併之後需要改到**已有成員的意思或型別**（加選填成員、加新的 `type` 不算）。
3. 改成欄位表之後，K-4 記下的數值或任何一份出貨場景的 `sceneDigest` 變了，或要改既有測試的判定才過得了。
4. 有一種物件的欄位，用表寫不出來、又不能用 `raw` 帶過。
5. 工具需要 include 或連結 `games/` 底下的任何東西；或 Engine 的公開介面要改（例如第 5 節「關掉工具」的做法行不通）。
6. 打開 `kiriyu_extraction_250m` 到能操作超過 10 秒，或拖「屋根を隠す高さ」時一次更新超過 0.5 秒（Mac，最佳化建置）。
7. `check` 在 Mac 上超過 3 秒，或按試玩到遊戲開出視窗超過 15 秒（內容沒有要重做的處理）。
8. 同一個缺陷修兩次還在。
9. T5a 合併時，G3 還沒進 master：T5b 不寫，回報後等它，不先用替身寫（主會話 2026-12-28）。原本這一條是「T4b 合併時，G2a 要等的 PR（怪物本體第 2、3 個、#628）還有任何一個沒合併」，在 T4b 合併時碰到，處置是把 T5 拆成 T5a、T5b（第 17 節）。

時間盒：不適用，這張是實作（card-flow 第 4.4 節）。

---

## 12. 待開卡與〈後續小事〉

**待開卡**

| 項目 | 觸發 |
|---|---|
| 移動出生點、替沒有場景檔的圖建一份 | 設計第 8 步（新地圖）的宣告；或使用者先提出 |
| 備註、樣板、`raw` 的 `content` 展開 | 設計第 2 步的宣告 |
| 說明檔加模型的 id，畫面改畫模型 | 設計第 3 步的宣告，或遊戲的寶箱改用模型時 |
| 外面與我都改了檔時，逐個物件合併 | 使用者在一週內第二次遇到二選一 |
| `against_wall`、對齊的手感、觸控板手勢 | T4 試用的結果 |
| 讓 `check` 也說「從出生點走不到」（把 `ExtractionTests` 的走法搬進遊戲程式） | 第一次因為它推上去才紅 |
| 把寫死 `pvp_arena`、`safehouse_team` 數值的測試，改成讀測試自己的場景 | 第一次要用工具改這兩張圖，或設計第 2 步開工（樣板會動到每一份場景），先到的那個 |
| 把 `gyo_editor` 放進下載檔 | 使用者要在沒有這個 repo 建置的電腦上用它 |
| 屬性欄打算式 | 設計第 2 步的宣告 |
| 鎖住滾輪、縮放滑桿、`1`／`3`／`7` 切到正面、右面、上面（原本的地圖編輯器有） | 使用者試用後提出，或設計把地形編輯併進來的那一步的宣告 |
| Engine 的 `OS::Process` 能中途停止程式。現在遊戲的檢查程式卡死時，工具只能不再等它，停不掉；試玩前更新內容的命令卡死時，「ゲームを準備中…」不會結束，要重開編輯器，舊的程序會留著 | `v8-arch-gyo2-tools-level-objects` 合併後 |
| 刪掉的編號可能被另一種重用。會發生的資料：某一種的編號排進另一種的號段（例：撤離點用到 804 與 810、寶箱最大是 803；刪掉撤離點 804 再存檔，下一個寶箱會拿到 804，因為 `last_ids` 只記每一種的最大號）。後果：用編號認東西的存檔或引用，會指到別的物件 | 出貨場景第一次出現跨號段的編號，或設計第 8 步整理資料格式，先到的為準 |
| 把 `LevelWindow` 的滑鼠狀態（`pressed_`、`hand_`、`picked_`、`trayPressed_`）拆成自己的類別 | 先到的那個：(a) 有一個 PR 要改 `UseMouse`、`TakeHold`、`LetGo`、`PickAt`、`ChooseIn` 任何一個的行為（例如試用後要改手勢）；(b) 設計第 4 步（建築）的宣告開工 |
| 把備份（每兩分鐘寫、列出留下的、丟掉）從 `Level` 抽到 `foundation` | 第一次有場景檔以外的檔要備份。預期是設計第 2 步的表格 |

**碰到的既有列**（`rebuild-batch-plan.zh-Hant.md`〈後續小事〉、`feature-lines.zh-Hant.md` 第 7 節）

| 列 | 判 | 理由 |
|---|---|---|
| F-3 通用的 schema 編輯器 | **這次做掉它的基礎，該列可以結案** | 說明檔加照它長出來的屬性欄就是 F-3；「種類的一覽表」在設計第 2 步 |
| F-7 刪除前列出引用 | 不做，改掛設計第 2 步 | 現在沒有東西指到場景裡的物件 |
| `scene-format.zh-Hant.md` 第 7 節「加一個對齊測試」 | 做 | K-1～K-3、K-9 |
| shell #497 待開卡 (1) `Command()` 合一、(3)、(5) | 不做 | 新工具只有一個 `Main`，照現有的寫；合一要改另外五個工具 |
| shell #497 (2)、審查留下的 6 件 | 不做 | 是 `voxel_map_editor`、`audio_editor` 自己的 |
| #508 P8、#511 (3)、#526 T4 (4) 每個工具各包一份 `FileAccess`、`History` | 不抽，新工具的放在 `foundation` | 舊工具照設計會一個個併進來，併的時候改用 `foundation` 的。「工具共用骨架」卡因此改成「舊工具併進 `gyo_editor` 時各自處理」（主會話 2026-12-26 同意，批次表由主會話改） |
| #511 (2) 遊戲裡算內容根的程式有三份 | 不做 | `inspect` 的內容根由問的檔給，不多一份 |
| #526 T4 (10) 測試入口注入 ImGui 輸入 | 沿用現有的形，不動它 | — |
| T2 #490 審查留下的 5 件、`voxel_map_editor` 突變的 expect | 不做 | 不動舊工具 |
| 產品場景檔改經 asset store 載入（#523） | 不做 | 觸發寫的是「下一次改 `LoadGameContent` 的場景讀取段」，G2b 會改到。G2b 只把「讀一份、第一個錯就停」改成「收集所有錯」，讀的時機與同步與否不變；改成非同步是另一件事。**建議**把觸發順延到設計第 8 步，隨這份宣告一起請使用者核准 |

---

## 13. 要使用者決定的

沒有另外要選的題。需要的是**動工核准**，範圍是：

1. 兩條線、九個 PR、第 10 節的上限與模型／檔位；另開一張「遊戲線」的卡。
2. 遊戲多一個不進安裝檔的執行檔 `inspect`；多一個進 GitHub 的說明檔與守它的測試。G1 之後，每張改場景欄位的卡都要重寫它。
3. 資料形式多兩樣：場景檔頂層的 `last_ids`（需要時才有）、`bake.json` 的 `programs`。
4. `plugins/imgui_tool_window` 多一個傳入文字的選項。
5. 和設計不同的三處：打開專案時只比對說明檔、不重寫（第 3.4 節）；遊戲沒檢查過的一律先留草稿（第 8.2 節，設計只寫有錯的）；屬性欄的算式延到第 2 步。
6. 「產品場景檔改經 asset store 載入」（#523）的觸發順延到設計第 8 步（第 12 節）。

---

## 14. 卡片判（可推翻）

| # | 判 | 比過的 | 理由 |
|---|---|---|---|
| J1 | 說明檔由讀檔用的同一張欄位表寫出 | 手寫的種類表＋對齊測試（`c2cf0fb8c` 的建議） | 設計定了由遊戲寫；一張表就沒有兩份要對 |
| J2 | 新的小執行檔做 `describe`、`check` | Client 或 Match 加旗標 | 第 3.4 節 |
| J3 | 說明檔進 GitHub | 只在工具打開時產生 | 沒建置遊戲也打得開；審查時看得到欄位變了；CI 能抓忘記重寫 |
| J4 | 試玩帶平常存檔裡 `carried` 的副本，不寫回 | 空手；試玩專用、會累積的存檔 | 空手只有拳頭，試不出平常的感覺；會累積的，每次起點不同，不好比較 |
| J5 | 草稿放使用者資料夾（2026-12-31 改放內容資料夾，見第 8.3 節） | repo 的 `build/` | 清建置會弄丟 |
| J6 | `last_ids` 放場景檔，只在需要時寫 | 工具的資料夾；每次都寫 | 換電腦也有效；沒刪過的檔不多一行 |
| J7 | 出生點只看不改 | 這一步就能搬 | 它在另一種檔；你要的第 1 步是寶箱和撤離點 |
| J8 | 遊戲沒檢查過的，一律先留草稿 | 工具自己檢查過就能存，另外提醒 | 寫進去的那份遊戲讀不了時，遊戲整個打不開；草稿不會弄丟東西。原本判的是後者，Fable 指出和設計第 4.2 節相反，改掉 |
| J9 | 工作區互不依賴靠連結關係守，不加檢查 | 新的掃描 | `AGENTS.md` 第 3 節 |
| J10 | 遊戲給的英文 `detail` 收在展開裡 | 把遊戲所有讀檔訊息翻成兩種語言 | 讀檔訊息也進記錄檔，那裡用英文；作者先看到的那一句照介面語言 |
| J11 | 說明檔只有進 GitHub 的那一份，打開時只比對 | 照設計重寫一份到使用者資料夾 | 第 3.4 節 |
| J12 | 全部的種類都改用欄位表 | 只做寶箱和撤離點，其他在工具裡是灰的 | 第 3.2 節；代價是遊戲線多約 700 行（粗估） |

---

## 15. 未確認

- `cmake --build … --target gyo_object_fps_pvp--content` 沒有東西要重做時的秒數；`check` 的秒數；新工具開 250 m 地圖的秒數。都在第 11 節有上限，由第一個用到的 PR 先量。
- Windows、Linux 上按試玩：`OS::Process::Run` 兩個平台都有，但沒有在那裡用它開過帶視窗的程式。
- 試玩中先退出工具，遊戲會不會跟著結束；第 5 節的做法（視窗先關、程序等遊戲結束）在 Mac 上看起來如何。T5 第一步先試。
- `ClientTests`、`SafehouseTests` 裡讀出貨場景的判定，只查了和物件有關的，沒有逐條列完。
- 沒有建置、沒有跑測試、沒有開視窗；這份宣告的根據是讀程式、組裝腳本的實跑，與既有的記錄檔。

---

## 16. Fable 審查的處置

2026-12-26，使用者原話「後面你把方案用fable審一邊把」。審的是 `fc3c02fa9`；審查者 Fable／high、唯讀，只拿到宣告、設計文件與圖、`AGENTS.md`、原始要求和程式碼，沒有拿到推論過程。結論是「還不能拿去請使用者核准」：2 條 blocker、15 條 should、8 條 nit，三個主幹（兩條線、欄位表、走 `bake.json`）沒有找到推翻的理由。改完之後沒有再審第二次。

| # | 它說的 | 處置 |
|---|---|---|
| B1 | 依據的設計版本過期：現在是日文和英文 | 改。`label`、`help`、`message` 都是兩種語言，從 C 起（第 3.3、4、7.1 節，K-18）。主會話已確認切換是現行決定 |
| B2 | `content` 的相對路徑解出來不存在；`describe` 沒寫參數 | 改。相對於專案資料夾；寫明命令列（第 3.3、3.4 節） |
| S1 | 草稿、備份沒記從哪一版開始改，接回後存檔會蓋掉外面的修改 | 改。這是會弄丟東西的洞（第 8.3 節，K-13） |
| S2 | 有測試在判出貨場景，工具不知道 | 查過，寫明哪些圖能改、哪些會讓 CI 失敗（第 1、12 節） |
| S3 | `sceneDigest` 沒有測試釘住數值 | 改。用測試自己的場景記，不記出貨的：使用者會改它們（K-4） |
| S4 | K-1 沒說誰寫 | 改。工具線寫，G1 排在 T1 之後（第 6、10 節） |
| S5 | 挑不出最新的執行檔；repo 排版寫死；建置過期 | 改。用 `inspect` 的時間挑；排版只在一個函式；過期會提醒；`programs` 由登記產生（第 3.4 節） |
| S6 | 別的檔有錯時擋不擋存檔沒定義 | 改。加 `checked`；只有這張圖的錯、或沒檢查到才留草稿（第 4、8.2 節） |
| S7 | 試玩沒有結果那一半；存檔不能整份複製 | 改。加答的檔、結束碼；由遊戲換 profile、只帶 `carried`（第 5 節） |
| S8 | 說明檔混進資料的值 | 改。`player` 寫指向；`reference` 用清單第一筆（第 3.3 節） |
| S9 | 型別蓋不住排隊中的種類 | 改。加 `id`、`group`、catalog 來源，並逐欄對過（第 3.3 節） |
| S10 | `last_ids` 有兩個洞，格式頁太晚改 | 改（第 8.5 節，K-14；格式頁提前到 C） |
| S11 | 兩條線會動的檔沒列全 | 改（第 0 節） |
| S12 | 程序只有「跑到結束」 | 寫明逾時與試玩中關工具的行為；不加 Engine 介面，行不通就停（第 4、5、11 節） |
| S13 | 沒有「等不到」的停止條件 | 加第 11 節第 9 條 |
| S14 | 有草稿時的試玩、遊戲沒建置時的存檔，和設計不同 | 前者照設計改成讓你選；後者改成留草稿（第 5、8.2 節） |
| S15 | 核准範圍少列；純淨審查該不該用 Fable | 改（第 13 節；T1、G1 用 Fable） |
| N1～N8 | 用詞、執行檔名字只差一個連字號、訊息來源、理由矛盾、草稿檔名、換行、靜默略過、命令列 | 全部改 |
| 可拿掉的 | 打開時重寫說明檔、算式、打包、觸控板 | 全部拿掉 |
| 可拿掉的 | 門、靶子、拾取物；只做寶箱那一組 | **不照改**，理由見第 3.2 節最後一條與 J12。它自己也標明是提出來判斷，不是結論 |

---

## 17. 核准之後的改動

| 日期 | 改了什麼 | 為什麼 |
|---|---|---|
| 2026-12-26 | 「ドロップ表」的英文改成 Loot table（第 3 節） | 照設計附錄 E |
| 2026-12-26 | T4 試用開頭要說檢查是替身；G2 先合併就用真的（第 9 節） | 主會話的條件 |
| 2026-12-26 | 拾取物不能從盤子放新的，只能複製（第 3.3 節、K-1） | 寫 C 時發現：它必填的 `content` 要有預設值，就得把物品的代號寫進 C++，和 S8 的處置矛盾 |
| 2026-12-26 | 這份宣告和被取代的那份放進 C 的 PR；C 的上限 800 行只算約定頁、範例檔、場景格式頁與換行設定（第 10 節） | 主會話要求同一個 PR；card-flow 第 4.6 節不另開文件 PR |
| 2026-12-26 | 約定補幾處：`problems[].path` 選填、`member` 在 `group` 裡用 `.`、`integer` 不寫小數點、`lists` 可以是空的、`describe` 的結束碼、一個物件最多一條錯、載入途中關窗不算錯誤 | 遊戲線的卡在 C 合併前對過程式後提出 |
| 2026-12-26 | K-4 分兩次記；G1 不改 `SceneKinds.hpp`（第 9、10 節） | 同上。#628 會改變寶箱的 `sceneDigest`，G1 就記下的話，#628 得去改「不准動」的數字；怪物點在 master 也還沒有 |
| 2026-12-26 | 外觀盡量照設計圖（第 7.4 節） | 主會話向使用者說明 ImGui 的取捨時講過 |
| 2026-12-26 | T1 拆成 T1a、T1b，PR 從 9 個變 10 個；G1 改成等 T1a。設定檔（第 8.3 節的 `settings.json`）移到 T3，比對說明檔（第 3.4 節）移到 T5 | 寫完量到 2,784 行，超過 T1 的上限 2,600（停止條件第 1 條）。主會話決定 |
| 2026-12-26 | 約定頁寫明 `maps` 的檔裡工具讀哪些成員 | 原本漏寫；不改已有的成員 |
| 2026-12-26 | 合計上限 17,650 改成 20,000 行；各 PR 的估計與上限照第 10 節的表；之後行數由主會話管 | T1 實際約是原估的 1.5 倍（少估了測試與突變清單），功能沒有增加。使用者同意，原話「可以，照這樣分工，上限改成 20,000 行」 |
| 2026-12-26 | G2 拆成 G2a（其餘種類改用欄位表）與 G2b（`check`）；T5 等 G2b | 主會話決定，隨同一次重估 |
| 2026-12-26 | 約定頁寫清楚原本就該拒收的：認得的成員型別寫錯；`first_id`、固定 `size`、`pivot`、固定 `color` 的範圍；`product` 是一個資料夾名；清單的來源二選一。清單的 `id` 從範例拿掉 | T1a 的設計審查。意思沒變；遊戲線逐條核對過，G1 產生的說明檔不用改 |
| 2026-12-26 | 找遊戲的建置時，到 repo 的根就停（第 3.4 節） | T1b 的設計審查：工作樹多半放在主 checkout 底下。還沒建置的工作樹會一路找到主 checkout 的建置，用另一個版本的遊戲檢查，通過就存進去 |
| 2026-12-26 | T3 拆成 T3a、T3b（第 10 節）。其他節寫的「T3」，設定檔與 plugin 的提示文字是 T3a，其餘是 T3b | 主會話要求動工前再看一次能不能切小 |
| 2026-12-26 | 內容和遊戲的檔一樣時，存檔不問遊戲，並把草稿丟掉；沒有自己的修改的草稿不接起來（第 8.2、8.3 節） | T2 的設計審查：遊戲沒建置時按存檔、再 ⌘Z 退回，草稿還留著，下次打開會把退掉的修改帶回來 |
| 2026-12-26 | 存檔進行中，正要寫進去的號也算用過（第 8.5 節） | 同上：等遊戲回答的那幾秒退回再新增，會把已經進檔的號給另一個東西 |
| 2026-12-26 | 「浮在空中」的判準：往下移 0.1 m 還是碰不到東西。中心在 `width`、`depth` 之外就是「出了地圖」（第 4 節） | 原本沒寫數字。出貨場景的物件離地都是 0，不會誤報 |
| 2026-12-26 | 工具不改 `raw` 的欄位，整個換掉也不行；複製只帶 `data`，外圍的成員（例如之後的接線）不帶 | 前者照約定頁第 2.3 節；後者因為指到原件的東西不是指到複製品 |
| 2026-12-26 | 草稿也納入「外面改了檔」的檢查（第 8.4 節），在 T4 做。T2 先做到：沒有修改時按存檔，不刪別人留下的草稿 | T2 的複查：視窗有修改時按存檔，會蓋掉命令列留下的草稿。主會話要求交使用者試之前做完 |
| 2026-12-26 | 已經在遊戲的檔裡、或沒有自己的修改的草稿，打開時順手刪掉（第 8.3 節） | 同上：留著的話，遊戲的檔之後一變，它會被當成新的草稿接回來 |
| 2026-12-26 | `.Rule`（跨欄位規則的兩句）從 G2a 移到 G2b（第 3.2 節），K-18 的「規則的句子」跟著在 G2b 守 | 只有 `check` 會用到那兩句。主會話同意 |
| 2026-12-26 | 切屋頂：從切面高度開始往上的都不在；樓板剛好在切面時，樓板和站在上面的物件都在。更高的物件不畫、也點不到。眼睛在裡面的物件與牆不擋點選。地圖的面兩面都畫（第 7.4 節） | 第 7.4 節只講了面。更高的物件沒有地板可站，畫出來會浮著；眼睛在裡面還擋的話，大的撤離區會搶走點選，飛進牆裡會什麼都點不到；只畫正面時，會看得到被切開的牆擋住而點不到的東西 |
| 2026-12-26 | T3a 上限 1,350、T3b 1,850（第 10 節），合計不變；跨號段的編號重用登記到第 12 節，這一步不補 | T3a 的審查補了測試與突變，到 1,291 行。主會話決定 |
| 2026-12-26 | T3b 的上限 1,850 改成 2,750，合計上限 20,000 改成 22,500（第 10、11 節） | 原本的估計只算了程式，漏了測試與突變；功能沒有增加。主會話決定，並由主會話告訴使用者 |
| 2026-12-26 | 視窗本身放在 `app/gui/`，自成函式庫 `gyo_editor_window`（第 7.1 節） | 測試要跑整個視窗而不帶 `sdl_*`，執行檔的 `Main` 不能連進測試 |
| 2026-12-26 | T3b 和設計圖不同的地方：選圖顯示的是地圖的 id；把資料夾拖進來打開、左右欄收起來都還沒有 | 說明檔與地圖檔裡沒有地圖的名稱；Engine 的 `window` 沒有「拖檔案進來」的訊息；收起來排在 T4，和盤子、屬性欄一起定 |
| 2026-12-26 | 名牌只畫 60 m 內、沒被牆擋住的；會疊在一起時只留近的，選到的那個一定畫（第 7.4 節） | 拾取物排得很近，全部畫出來時一個也讀不到 |
| 2026-12-26 | T1b 的上限 1,450 改成 1,800（第 10 節） | T1b 的審查修正，和補上 T1a 突變找到的 13 個測試缺口；功能沒有增加。主會話決定 |
| 2026-12-26 | T3b 的上限改成 3,600；第 10 節已寫完的列改成實際的「增＋刪」，合計約 21,000（先前的約 22,100 用錯了算法） | T3b 的兩份審查指出的修正，和守住它們的測試與突變；功能沒有增加。主會話決定 |
| 2026-12-26 | 讀不懂的 `settings.json`，寫入新的之前先留一份 `settings.unread.json`；留不下就不寫 | T3b 的審查：原本會直接換成預設值，語言與最近的遊戲就沒了 |
| 2026-12-26 | T4 拆成 T4a（上限 3,200）、T4b（上限 1,900），合計上限 22,500 改成 25,000（第 9、10、11 節）。其他節寫的「T4」，把手、多選、備份與接回、左右欄收起來是 T4b，其餘是 T4a | 重估時把測試與突變算進去，約 5,000 行；功能沒有增減。主會話決定，並由主會話告訴使用者 |
| 2026-12-26 | T4a 的上限 3,200 改成 4,000，合計不變 | 兩份審查指出的缺陷與它們的測試、突變，加上補回宣告有寫而漏做的三項（第 4 節點問題對到欄位、第 7.4 節對齊的大小、第 8.3 與 8.4 節打開草稿時說明並比 hash）。主會話決定 |
| 2026-12-26 | 存檔時碰到別人的草稿或改過的檔，選了一邊之後，沒選的那一份各留一個檔，檔名加上內容的 hash，不蓋掉前一次的（第 8.4 節） | 審查指出：連續兩次衝突時，只留一份會把第一次留下的蓋掉，那份修改就找不回來。衝突很少發生，檔案不會長很多 |
| 2026-12-26 | 搬動時滑鼠離開地面（例如移到牆面上），東西停在最後看得到的地方，放開就在那裡；從盤子拖出來的則不放（第 7.4 節） | 看到哪裡就放在哪裡；新的東西沒有原位可以停 |
| 2026-12-26 | 圓環每 15° 一格（第 7.4 節） | 設計只定了長度的 0.5 m。照 Godot 的預設（`editor/scene/3d/node_3d_editor_plugin.cpp:3054`）；90°、45°、30° 都轉得到。手感在試用時看 |
| 2026-12-26 | 留下的備份：接回是換掉整份，和「外の変更を使う」同一個做法（第 8.4 節）；選「使わない」時另存一份並說在哪裡，不直接刪。讀不懂的備份不動，說出位置（第 8.3 節） | 原本寫成一步、可以退，審查指出退回去之後，兩份內容各從不同的版本開始改，「從哪一版開始改的」只記得住一個，存檔會蓋掉外面的修改。沒存過的修改只有備份這一份，所以兩邊都要留得下來。說明檔以外的錯誤（視窗的程式失敗而結束）也走這條，因為只有正常關窗才刪備份 |
| 2026-12-26 | 備份檔每個視窗各一個，只寫、只刪自己的（第 8.3 節） | 兩個視窗可能開同一張圖。共用一個位置時，要在寫之前分辨是誰的，中間仍有空隙；各寫各的就沒有這件事，兩個都當掉也都問得到。另一個視窗的備份被接走時，它下一次會再寫一份 |
| 2026-12-26 | 多選與手勢的細節：清單裡按著 Ctrl、⌘ 或 Shift 點是加選；按著 Shift 框選是加上去；按著 Shift 拖箭頭或圓環是複製，拖回原位就不複製；打字中按 Esc 退回打字前的值（第 7.4 節） | 宣告沒有寫到，照同類工具的做法。多選時沒有值的物件，打進去的值也給它；位置與大小例外，因為只打一軸時它沒有另外兩軸 |
| 2026-12-26 | T4b 的上限 1,900 改成 2,700，合計不變 | 寫完是 2,279 行：多選讓屬性欄、拖曳、清單都要從一個改成好幾個，舊測試與 16 條舊突變跟著改寫；另留審查修正的量。功能沒有增減。主會話決定 |
| 2026-12-26 | 工具打開遊戲時，清掉 `work/` 裡超過一小時的檔 | 當掉時來不及刪的檔。一次詢問最多 10 秒，一小時前的不會是別的視窗正在用的 |
| 2026-12-26 | T4a 的試用挪到 T5 一起看，T4a、T4b 不等它（第 9 節） | 使用者的原話：「不用管試用先繼續。按設計走」（代號 `v8-arch-gyo2-tools-trial-not-blocking`） |
| 2026-12-26 | 關窗時選「保存する」，沒進正式檔（留成草稿、外面改過、寫不進去）就不關，把原因留在畫面上；再關一次就關（第 8.3 節） | 直接關的話看不到原因，下次打開才知道遊戲沒有拿到。換到別張圖時照舊：留成草稿也走 |
| 2026-12-26 | 存檔還沒結束就關窗，先問，不直接關（第 4、8.3 節） | 第 4 節「關工具時不等它」說的是單純的檢查。存檔也不等的話，只留下草稿，按過存檔的人不會知道 |
| 2026-12-27 | 加圖示（第 7.5 節），放在 T4b 最前面；說明檔的 `placeable` 加選填的 `icon`；`↺`、`✕` 以外的記號不換，`← →` 與上方的搜尋仍不放 | 使用者的原話：「我問一下，icon可以加嗎？設計圖裡的icon都很不錯，但是我卻沒有在試用版裡看到。」做法是主會話核准的 |
| 2026-12-27 | T4b 的上限 2,700 改成 4,000，合計不變 | 圖示約 880 行。主會話決定。合計用實際行數重算是約 26,800（已開的 PR 含 G1 共 18,587，T4b 3,950，還沒做的四個 4,230），超過 25,000；T5 動工前重估時決定 |
| 2026-12-27 | 箭頭正對視線、圓環從側面看時，那一個不畫也抓不到 | 縮成一點的箭頭會搶走物件本身的拖曳，滑鼠動一點就跑很遠。審查指出；從別的角度看就會回來 |
| 2026-12-27 | 回答備份的那一刻重讀一次，用或另存的是最後的內容 | 開著的時候讀到的可能是舊的，對方之後又寫過再當掉，照檔名刪會丟掉那一段。審查指出 |
| 2026-12-27 | 拖數字時按 Esc 是放棄這次的修改，選取留著；框選到的每一種在清單都展開；右欄收著時點問題清單，右欄會打開 | 審查指出；前兩項是第 7.4 節寫的沒有做到 |
| 2026-12-27 | T4b 的上限 4,000 改成 5,000 | 審查指出的修正，和補上 Linux 突變留下的測試缺口；功能沒有增減。主會話決定 |
| 2026-12-28 | T5 拆成 T5a（上限 1,400）、T5b（上限 1,900），停止條件第 9 條跟著改（第 10、11 節）。其他節寫的「T5」，外面改檔、比對說明檔與選建置資料夾是 T5a，其餘是 T5b | T4b 合併時碰到停止條件第 9 條：怪物本體第 2、3 個與 #628 都還沒合併，G3 也等前兩個，試玩接不起來。T5a 只用已合併的東西。主會話決定 |
| 2026-12-28 | 合計上限 25,000 改成 30,000 | 當初的估計漏了測試與突變；功能沒有增加。已合併的實際是 23,237。遊戲線剩下的 2,930 不是定稿，G2a 動工前由遊戲線再報一次。主會話決定 |
| 2026-12-28 | 兩項重構延後，觸發登記到第 12 節 | T4b 的審查建議。現在沒有因此留下的缺陷，T5 也不改那兩段。主會話決定 |
| 2026-12-28 | T5a 的畫面與字先列出來（第 7.6 節）；選好的建置不見時不自動換成別的；拖、打字、存檔中先不換成外面的新內容（第 8.4 節） | 主會話要先看字。後兩項是第 3.4、8.4 節沒寫到的細節 |
| 2026-12-28 | T5a 的上限 1,400 改成 1,900（第 10 節） | 設計審查與純粹審查找到會丟修改、會關掉開著的圖等缺陷，要補 11 項測試與突變；功能沒有增加。另留約 100 行給編譯後的修正。主會話決定 |
| 2026-12-28 | 地圖自己的設定在外面改了，而有沒存的修改時：存好就自動重讀，不用自己重開（第 7.6、8.4 節） | 原本寫的是存檔後自己重開。使用者在監控卡同意，原話「轉給主會話，前四件都照建議」，主會話核對過 |
| 2026-12-28 | 滾輪改成原本地圖編輯器的做法，加 `0` 鍵；版面的寬度從字量出來，操作提示放不下就換行，不再省略（第 7.4 節）。另成一個 PR `v8-arch-gyo2-tools-editor-trial-1`，上限 1,500 行（原訂 700，加上使用者同意的用詞、審查找到的缺陷與它們的測試），疊在 T5a 上 | 使用者試用後的原話：「第一是翻譯問題，第二，你沒考慮英文的size。第三，參考原先地圖編輯器的鼠標滾輪操作，這個版本一沒限制，二沒還原。」和原本編輯器不同的地方：(a) 它拉遠一格是乘 1.1，來回各十格會差一成，這裡用倒數；(b) 它永遠繞著注視點，這裡選到的東西在畫面裡時繞著它；(c) 飛出範圍時它會拉回來，這裡只是不能再更遠或更近；(d) `0` 鍵的角度照這個編輯器剛打開時的。看得到整張圖的距離改用對角線算，原本近的兩個角在畫面外。批次與上限是主會話決定 |
| 2026-12-28 | 圖示整套換成 Bootstrap Icons 1.13.2，怪物用 `bug`，出發口用 `signpost-split`（第 7.5 節）。獨立的 PR `v8-arch-gyo2-tools-editor-icons`，上限 900 行（原訂 700；多的 200 只給 #669 的自動突變留下的缺口補測試）；合計上限 30,000 改成 33,000 | 使用者的原話：「可以，整套換成 Bootstrap，出發口改成路標」。合計多的是使用者試用後要的修正與這次換圖示，已核准的功能沒有增加。上限是主會話決定 |
| 2026-12-28 | 畫面用詞統一：工具 85 條、遊戲說明檔 13 條，日文用一般編輯軟體的說法，英文同一件事只用一個字。清單外照同一套標準改的 15 條寫在 PR 說明。欄位的鍵名與數值不變 | 使用者看過清單後說「用詞同意」 |
| 2026-12-29 | T5b 的畫面與字先列出來（第 7.7 節）。第二個按鈕的字從「前の良い版で遊ぶ」改成「反映済みの内容で始める」；起點也避開場景裡的物件；`command` 失敗時照樣開遊戲（第 5 節） | 用詞照 12-28 統一的標準，改成一般軟體的說法。避開物件是因為遊戲把寶箱、門算成站不下。`command` 失敗時的做法是 `tools-design.zh-Hant.md` 第 5 節已寫的 |
| 2026-12-29 | T5b 交使用者試之前，除了 G2b 也要等 G2a（第 10 節） | 說明檔有寶箱與撤離點之後，工具才會避開它們；沒有的話，對著寶箱按試玩會改到出生點。主會話同意 |
