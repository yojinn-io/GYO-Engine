<!-- batch: v8-arch-gyo2-tools-level-objects -->
# 事前宣告：工具第 1 步，關卡的物件（`v8-arch-gyo2-tools-level-objects`）

2026-12-26。作者 Opus 5.6。查證基底 master `8bcfdcda6`。只寫宣告；**動工前核准**由主會話交使用者，核准前不寫程式。
**上段**：有新的資料契約（說明檔、檢查的問與答、試玩的要求）。

**依據**：設計 `tools-design.zh-Hant.md`（分支 `claude/gyo2-tools-design-046933`，`5bc9f93dc`）第 3.1、4.1～4.3、4.8、5、7 節與附錄 A。下文寫「設計第 N 節」指它。
**取代**：`scene-editor-declaration.zh-Hant.md`（`c2cf0fb8c`）。那份的四題不用再答；它的操作研究與量測沿用，會標出來。

**使用者的核心（原話）**：

- 「圍繞遊戲做的工具」「雖然是專用，但是能抽象的✌️盡量抽象了」
- 「對tool有自己的格式build之後才會寫入到遊戲中」「直接讀改也不是不行」「這樣遊戲的資產結構也會更清晰」
- 「開第 1 步的卡，先寫動工宣告」「這個可以開並行來做嗎？」「工具介面用日語」

**層級**：底座（選取、復原、存檔、照說明檔長出畫面、試玩）是**機制**；擺寶箱和撤離點是**功能**。

**用詞**：「種類」＝場景檔的 `set`，例 `chests`。「說明檔」＝遊戲寫給工具看的檔，列出有哪些種類與欄位。「卡片判」＝這張卡自己定的，不是使用者的話，可推翻，集中在第 14 節。

---

## 0. 先回答：可以並行嗎

可以，分成**兩條線，兩張卡**。先用一個小 PR 定好兩邊之間的檔案格式，之後兩條線各做各的，最後由工具線的卡接起來。

```text
第 0 步  C   三份約定與範例檔（說明檔、檢查、試玩）
              │
       ┌──────┴─────────────────────────┐
線 1  工具（tools/editor/）         線 2  遊戲（games/object_fps_pvp/）
  T1  底座，不開視窗                   G1  欄位表＋寫說明檔（門、靶子、拾取物）
  T2  關卡的物件，不開視窗              G2  寶箱、撤離點等五種＋怪物點＋只檢查
  T3  視窗：看、選                      │    ← 等怪物本體第 2、3 個 PR 與 #628
  T4  視窗：拖、改、存                  G3  從指定位置開始玩
       │                               │    ← 等怪物本體第 2、3 個 PR
       └──────┬─────────────────────────┘
最後    T5  接起來：真的說明檔、真的檢查、真的試玩；交使用者試
```

**為什麼切得開**：工具不連結遊戲，兩邊只共用檔案格式。C 裡有手寫的範例檔，工具用它開發，不用等遊戲。

**兩條線會不會改到同一個檔**：不會。工具線只動 `tools/editor/`、`tests/editor/`、`config/tools.csv`；遊戲線只動 `games/object_fps_pvp/`、`tests/object_fps_pvp/` 與 `build/cmake/GyoContent.cmake`（加一個成員）。

**工具線裡面不再分**：T2 用 T1 的函式庫，T3、T4 改同一批視窗的檔。再分兩張卡會同時改同一個檔。

| | 說明 |
|---|---|
| 省到什麼 | 遊戲線（約 3,900 行）不用排在工具線（約 9,300 行）後面。遊戲線有一半時間在等別的功能卡合併，並行時這段等待不會擋住工具 |
| 多出什麼 | (a) C 要先做完，格式中途要改就得兩張卡一起改；(b) Mac 一次只跑一個大型建置，兩張卡要排隊；(c) 每個 PR 各要一次審查、突變與 L1；(d) T5 才第一次遇到真的遊戲，格式理解不同會在那時才發現——用第 9 節 K-1（遊戲寫出的檔要能被工具的讀檔測試讀進）把這個時間提前到 G1 |
| 總時間 | 沒有量測根據，不寫小時數 |

**合併**仍是一次一個，順序由主會話排。工具線的五個 PR 不碰遊戲層佇列的檔，任何時候都能插進去。C、T1～T4、G1 現在就能開始寫；G2、G3 可以先寫在本機，合併要等。

---

## 1. 做完之後，你能做什麼

1. 開工具，選 `games/object_fps_pvp` 資料夾（只有第一次），從左上選 `kiriyu_extraction_250m`。看得到地圖、8 個寶箱、2 個撤離點、4 個出生點。
2. 拉「屋根を隠す」的滑桿，屋內露出來。右鍵按住轉頭、WASD 飛進旅館。
3. 從左邊的盤子把「宝箱」拖進畫面。箱子跟著滑鼠貼在地上，靠近牆時自己把背面轉向牆，旁邊寫著離牆角多遠。放開，它是 809 號，已經選好，右邊是它的屬性。
4. 有一半在牆裡時變紅，寫「半分が壁の中です」；這時放開不會放進去。
5. 拖撤離點 602 到河邊，拖圓環轉 90°，把 804 按 Delete 刪掉。⌘Z 一步一步退回來，⇧⌘Z 重做。
6. 把寶箱的「戦利品表」換成 `crate_weapon`，「マス」打成 `4*2`。
7. ⌘S。GitHub 上只看得到動過的那幾行。
8. ⌘P。遊戲在你剛才看的那塊地上開始，走過去開箱。

工具的字用日語（使用者 2026-12-26，`v8-arch-gyo2-tools-ui-japanese`）；用詞跟遊戲一致，例如「宝箱」「撤離地点」。

**這一步不做**（各自在設計第 7 節的後面幾步）：

- 樣板、資料的表格、「誰用到它」、跳到掉落表再返回、⌘K 搜尋（第 2 步）。所以上面不擺 ← → 和搜尋。
- 模型與素材（第 3 步）；建築（第 4 步）；接線（第 5 步）；過場（第 6 步）；地形、新地圖（第 8 步）。
- **移動出生點**：看得到、不能改。它在 `maps/<圖>.json`，不在場景檔，也沒有自己的編號；改它要先讓工具能改第二種檔。觸發見第 12 節。
- **替還沒有場景檔的圖擺東西**（`biome_trial`、`kiriyu_town_graybox`、`kiriyu_incident_250m`、`pvp_corners_v1`）：打得開、看得到，盤子是灰的，寫明原因。理由同上：要在 `maps/<圖>.json` 加 `scene`。
- **備註**（設計圖 12 裡「旅館大廳」那一格）：場景檔沒有放它的地方，等樣板改場景檔版本時一起加（第 2 步）。

---

## 2. 前提

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 工具和遊戲只靠檔案往來，工具不連結遊戲；沒有工具遊戲照樣能跑 | `AGENTS.md` 第 1 節第 7、8 條；使用者 12-26「現在的方向就沒錯」 | 第 3～6 節 |
| P2 | 一個程式、四個工作區；第 1 步只有「關卡」 | `v8-arch-gyo2-tools-design-q1-q4`（Q1 是設計卡依使用者的話推定的，可推翻） | 第 7 節。推翻的話，底座與關卡的函式庫不變，只是各自有一個 `Main` |
| P3 | 遊戲本來就能讀的檔直接改，不經中間文件 | `v8-arch-gyo2-tools-for-the-game`；A.3 的「其他照建議」 | 第 8 節 |
| P4 | 工具打開的是整個專案，讀得到 catalog 與各種清單 | 同上 | 第 3.3 節 |
| P5 | 介面用日語，id 與命令名照舊英文 | `v8-arch-gyo2-tools-ui-japanese` | 第 3、4、7 節 |
| P6 | 場景檔格式維持 version 1；一個物件一列，種類決定欄位 | `scene-format.zh-Hant.md` | 第 8 節 |

**推翻的舊決定**：設計附錄 A.3 的七條，使用者 2026-12-26 已同意照設計改（第七條改成日語），這份宣告不再另問。落到這裡的是：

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
跨欄位     戰利品表最多會出的件數 > slots → throw …
```

其餘七種一樣：`ReadFixture`、`ReadMerchant`、`ReadStash`、`ReadExtract`、`ReadDeploy`（`Fixtures.cpp`）、`ReadDoor`（`Doors.cpp:104`）、`ReadPickupPoint`（`Pickups.cpp:159`）、`ReadTarget`（`Targets.cpp:123`）。

### 3.2 做法：一張欄位表，讀檔和說明檔都用它

每一種寫一張表。讀檔照它解析與檢查，說明檔照它寫出。跨欄位的規則也登記在表上，附一句日語。

```cpp
// The chest's file form: read by the table, written into the description by the same table.
struct ChestFields { FixtureFields box; std::uint32_t slots; std::string table; };

const FieldTable<ChestFields>& ChestTable() {
    static const auto table = FieldTable<ChestFields>("a loot chest")
        .Part(&ChestFields::box, FixtureTable())
        .Integer("slots", &ChestFields::slots, {.min = 1, .max = kMaxChestSlots, .initial = 12}, {.label = "マス"})
        .Reference("table", &ChestFields::table, "loot_tables", {.initial = "crate_common"}, {.label = "戦利品表"})
        .Rule("slots", "戦利品表から出る最大数より少ないマスにはできません", &ChestHoldsItsTable);
    return table;
}
```

`ReadChest` 剩下「`ChestTable().Read(data, tables)`，把讀到的值放進 Component、算 digest」。

- **守什麼不變**：場景檔照舊、`sceneDigest` 照舊、拒收的英文訊息照舊（表用的就是 `data/JsonFields.hpp` 的那些函式）。既有的 `SceneTests`、`LootTests`、`DoorTests`、`TargetTests`、`PickupTests` 不改判定就要通過。
- **加一個欄位只改一處**：表加一行，讀檔與說明檔同時有它。漏不掉，因為沒有登記的成員讀不進來。
- **拾取物的 `content`**（一件固定物品，或一張戰利品表）是兩選一的巢狀物件。第 1 步標成 `raw`：工具顯示原文、可以搬動與複製，不能改裡面。第 2 步做物品與戰利品表時再展開。

**別家怎麼做**：

| | 怎麼讓編輯器知道欄位 | 取捨 |
|---|---|---|
| Godot | 屬性登記時一起寫範圍與單位：`ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "light_temperature", PROPERTY_HINT_RANGE, "1000,15000.0,1.0,suffix:k"), …)`（`scene/3d/light_3d.cpp:415`） | **照它**：一次登記，存取與編輯器都用 |
| Bevy | `#[derive(Reflect)]` 加自訂屬性（`crates/bevy_reflect/src/attributes.rs:14`～`:39`），`bevy_remote` 再把 registry 寫成 JSON schema（`crates/bevy_remote/src/schemas/json_schema.rs`） | **方向相同**。偏離：C++20 沒有 derive，欄位要一行一行登記；登記的是檔案的欄位，不是 Component，因為場景檔的一欄不一定是一個 Component 成員（`table` 在檔裡是名字，進 World 是順位） |
| Hammer | 遊戲用 `DEFINE_KEYFIELD` 讀，編輯器讀另外手寫的 FGD | **不照**：兩份會走鐘。這是 `c2cf0fb8c` 原本的建議，已收回 |

### 3.3 說明檔的內容

第一版只寫能擺進地圖的東西。寶箱與撤離點的完整範例：

```json
{
  "schema": "gyo.game_description",
  "version": 1,
  "product": "object_fps_pvp",
  "title": "Object_PvP",
  "content": "../../assets/object_fps_pvp",
  "maps": "maps/arenas.json",
  "player": {"height": 1.8, "radius": 0.25},
  "lists": {
    "loot_tables": {"label": "戦利品表", "index": "loot/loot.json", "member": "tables", "id": "id"}
  },
  "placeable": [
    {
      "kind": "extracts", "label": "撤離地点", "first_id": 601,
      "at": "at", "yaw": "yaw",
      "box": {"size": "size", "pivot": [0.5, 0, 0.5], "color": "color"},
      "against_wall": false,
      "fields": [
        {"name": "at", "type": "position", "label": "位置", "unit": "m"},
        {"name": "yaw", "type": "angle", "label": "向き", "initial": 0},
        {"name": "size", "type": "size", "label": "大きさ", "unit": "m", "initial": [1.2, 2.4, 1.2]},
        {"name": "color", "type": "color", "label": "色", "initial": [0.2, 0.8, 0.9]},
        {"name": "reach", "type": "number", "label": "届く距離", "unit": "m", "above": 0, "optional": true,
         "help": "省くと、ルールの距離を使います"}
      ]
    },
    {
      "kind": "chests", "label": "宝箱", "first_id": 801,
      "at": "at", "yaw": "yaw",
      "box": {"size": "size", "pivot": [0.5, 0, 0.5], "color": "color"},
      "against_wall": true,
      "fields": [
        {"name": "at", "type": "position", "label": "位置", "unit": "m"},
        {"name": "yaw", "type": "angle", "label": "向き", "initial": 0},
        {"name": "size", "type": "size", "label": "大きさ", "unit": "m", "initial": [1.0, 0.6, 0.6]},
        {"name": "color", "type": "color", "label": "色", "initial": [0.45, 0.32, 0.18]},
        {"name": "reach", "type": "number", "label": "届く距離", "unit": "m", "above": 0, "optional": true,
         "help": "省くと、ルールの距離を使います"},
        {"name": "slots", "type": "integer", "label": "マス", "min": 1, "max": 24, "initial": 12},
        {"name": "table", "type": "reference", "label": "戦利品表", "list": "loot_tables", "initial": "crate_common",
         "help": "箱の中身を決める表"}
      ]
    }
  ]
}
```

| 成員 | 意思 |
|---|---|
| `content` | 內容根，相對於說明檔所在的資料夾 |
| `maps` | 地圖清單。工具照它讀每張 `maps/<圖>.json` 的 `id`、`map`、`scene`、`floor`、`width`、`depth`、`spawns`，再由 `map` 的 id 經 catalog 找到方塊檔（用 Engine 的 `asset` 讀 catalog） |
| `lists` | 欄位能指到的清單。工具照 `index` → `member` 的每個檔 → `id` 自己讀，所以清單永遠是現在的，不必重寫說明檔 |
| `box` | 畫在 3D 裡的盒子。`size` 是一個成員名，或三個（門：`["width", "height", "thickness"]`），或固定三個數（拾取物）；`pivot` 是位置落在盒子的哪裡（門是 `[0, 0, 0.5]`） |
| `against_wall` | 靠近牆時背面（−Z）轉向牆 |
| `type` | `number`、`integer`、`boolean`、`text`、`choice`、`position`、`size`、`angle`（檔裡是弧度，畫面是度）、`color`、`reference`、`raw` |
| 範圍 | `min`／`max`（含）、`above`（不含）、`nonzero`、`min_bytes`／`max_bytes` |
| `initial` | 新放一個時填的值。遊戲自己讀檔**不用它**：檔裡缺必填欄位照樣拒收 |

工具遇到不認得的 `type`：那一欄當 `raw` 顯示，不拒收整份。所以遊戲之後加新型別，舊的工具仍打得開。格式寫在 `tools/editor/docs/game-contract.zh-Hant.md`。

### 3.4 由哪個程式寫、放哪裡、怎麼知道過期

**程式**：遊戲多一個不開視窗的執行檔 `gyo_object_fps_pvp-content`，只連 `world` 函式庫，有兩個指令：`describe`、`check`。

| | A 新的小執行檔｜**採用** | B Client 加旗標 | C Match 加旗標 |
|---|---|---|---|
| 改 `src/client_main.cpp` | 不用（天空與 #628 正在改它） | 要 | 不用 |
| 啟動 | 不帶視窗、GPU、聲音 | 帶著，只是不用 | 不帶 |
| 進玩家的安裝檔 | 不進：不呼叫 `gyo_install_product_target` | 進 | 進 |
| 代價 | 多連結一個執行檔 | 沒有 | 伺服器程式多了作者用的功能 |

第 7 步（介面）要列出頁面的值時會需要 `client` 函式庫，那時這個執行檔再多連一個；介面不變。

**放哪裡**：

```text
games/object_fps_pvp/editor/description.json   進 GitHub。有它的資料夾，就是「可以打開的遊戲」
<使用者資料夾>/…/description.json               工具打開專案時請遊戲重寫的那一份（第 8.3 節）
```

- 平常用重寫的那份。遊戲還沒建置、或重寫失敗時，用進 GitHub 的那份，畫面上寫「ゲームがまだビルドされていないため、リポジトリの説明を使っています」。
- **過期**：遊戲的測試重寫一次，和進 GitHub 的那份逐位元組比，不同就失敗，訊息寫出要跑的指令。所以加了種類忘記重寫，CI 會說。

**工具怎麼找到遊戲的執行檔**：建置層本來就在 configure 時寫 `<建置目錄>/content/<產品>/bake.json`（怎麼更新內容，`build/cmake/GyoContent.cmake` 的 `_gyo_content_bake_file`）。加一個成員：

```json
"programs": {"main": "<Client 的絕對路徑>", "content": "<…-content 的絕對路徑>"}
```

工具在 repo 的 `build/target/_build/*/content/<product>/bake.json` 裡挑 `main` 最新的一份；也可以自己選，記在個人設定。`bake.json` 維持 version 1：現有的讀者（`tools/asset_builder/src/Bake.cpp` 的 `ReadBakeFile`）只取它要的成員。多設定的產生器用 `file(GENERATE … CONDITION)` 只寫 `command` 用的那個設定。

---

## 4. 只檢查

**例子**：寶箱設成 4 格，但 `crate_common` 最多會出的件數比 4 多。每一格單獨看都對，工具自己查不出來，遊戲會拒收。

```text
gyo_object_fps_pvp-content check <問的檔> <答的檔>
```

問：還沒存的場景檔放在工具的資料夾，請遊戲「當作它就是那個檔」來讀。

```json
{"schema": "gyo.check_request", "version": 1,
 "content": "/…/assets/object_fps_pvp",
 "replace": [{"path": "scenes/kiriyu_extraction_250m.json", "file": "/…/candidate.json"}]}
```

答：

```json
{"schema": "gyo.check_answer", "version": 1,
 "problems": [
   {"path": "scenes/kiriyu_extraction_250m.json", "object": 802, "member": "slots",
    "message": "戦利品表から出る最大数より少ないマスにはできません",
    "detail": "table 'crate_common' can give 6 items, the chest has 4 slots"}]}
```

- **指回地圖**：`object` 是物件的 id。點問題清單的那一列，畫面飛過去、選好它、右邊對到 `member`。沒有 `object` 的（例如整份 JSON 壞了、別的檔有錯）只列在清單。
- **一次列出全部物件的錯**，不是只有第一個。現在 `ParseScene` 遇第一個就停；改成內部逐個收集，`ParseScene` 回第一個、`check` 回全部，兩者走同一段程式。
- **日語與英文**：`message` 給作者看。跨欄位規則用表上登記的那一句；其他一律「ゲームはこの物を読めません」。`detail` 是遊戲原本的英文訊息，收在展開裡，供查問題用。
- **`replace` 只收 arena 引用的場景檔**；其他路徑回結束碼 2。第 2 步要檢查物品與戰利品表時再放寬，不先做。
- **結束碼**：0＝檢查跑完了（有沒有問題看答的檔）；1＝沒跑成（原因在 stderr，不寫答的檔）；2＝參數或問的檔不對。讀檔失敗在程式裡是 `Result`／`nullopt`＋`error`，照 `AGENTS.md` 第 1 節第 9 條，只說發生了什麼。
- **多久**：Client 在背後載入同一批內容，記錄是 0.65～0.99 秒（主 checkout `build/evidence/` 裡的 `content loaded in`，含這裡不讀的畫面資料）。`check` 本身**未量**。
- **逾時**：`OS::Process::Run` 等到程式結束才返回，不能中途停。工具在背景執行緒跑它，畫面不卡；超過 10 秒先放棄等答案，改寫「ゲームの検査が終わりません」，這次存成草稿；晚到的答案不採用。

**兩層檢查**：

| 誰查 | 什麼時候 | 查什麼 |
|---|---|---|
| 工具，照說明檔 | 邊改邊查 | 必填、型別、範圍、指到的東西在不在；半個在牆裡、浮在空中、出了地圖 |
| 遊戲 | 停手 1 秒後，與存檔時 | 其他全部。工具不抄遊戲的規則 |

**錯誤與提醒**：遊戲讀不了的是錯誤（紅），其他是提醒（黃）。半個在牆裡：放的當下擋（變紅、放開等於取消，設計第 4.2 節）；檔裡本來就有的，或在屬性欄打出來的，只提醒。

---

## 5. 從某處開始玩

**例子**：剛在旅館二樓放了寶箱，按 ⌘P，人就站在二樓。

```text
gyo_object_fps_pvp --profile tool_play --play <要求的檔>
```

```json
{"schema": "gyo.play_request", "version": 1,
 "map": "kiriyu_extraction_250m", "at": [128.5, 11.5, 204.0], "yaw": 1.57}
```

**工具按下試玩時做的事**：

```text
存檔（第 8 節）
  → 有錯？ 存成草稿，寫「下書きは試遊に入りません」，用上一次好的版本繼續
  → 跑 bake.json 的 command，把內容送到遊戲旁邊
  → 啟動 Client
  → 沒開起來？ 問題清單列出它最後的輸出
```

**能不能省掉「把內容送過去」，讓 Client 直接讀來源資料夾**（`c2cf0fb8c` 第 5.6 節與 brief 都標未確認，現在查清楚了）：

- 今天可以：把組裝腳本跑到暫存資料夾，結果和 `assets/object_fps_pvp` 逐位元組相同，只少了 `LICENSES` 與 `maps/.gitattributes`。
- 天空合併之後不行：`skies/kiriyu_mist_sky.ibl` 要先由處理器烘成貼圖，來源資料夾裡的是配方（分支 `claude/pvp-map-sky-aa6cd6` 的來源與部署比對過，catalog 與那個檔不同）。
- 所以走 `bake.json`。組裝腳本在 Mac 上重跑一次 0.33 秒；外面那層 `cmake --build` 的時間**未量**，T5 第一步先量。

**遊戲這邊**：

- 開場畫面照舊載入內容，載好之後不進選單，直接進單人局（`start.afterSplash` 已有位置，`src/client_main.cpp:826`～`:828`；離開開場的是 `src/client/Screens.cpp` 的 `LeaveSplash`）。
- **用哪條遠征**：先找第一段就是這張圖的，沒有再找任何一段是這張圖的，都照 `expeditions.json` 的順序。Kiriyu 撤離圖因此用 `kiriyu_extraction_250m`（關卡 `field`），不是安全屋那條的第二段。由遊戲決定，工具不讀遠征。沒有一條用到它就不開，說出原因。
- **站在哪裡**：`WorldOptions` 加一個選填的位置與朝向，`SpawnLocalPlayer`（`src/world/PvpWorld.cpp:1821`）有它就用它，沒有就照舊抽出生點。那裡站不下人時改用出生點，並記一行警告。只有單人局有這個，Match 與 Client 的連線局不收。
- **身上帶什麼**：你平常存檔裡帶著的東西的**副本**。`--profile tool_play` 讓試玩寫到另一個資料夾，所以試玩裡弄丟的、撿到的都不影響真的存檔，每次按試玩的起點也都一樣。沒有平常的存檔時是空手。
  - 還有一個理由要分開：開場畫面會先看存檔有沒有沒打完的連線局，有就先去接回（`Screens.cpp` 的 `EnterGame`），那會蓋掉試玩。
- 已經有一個試玩在跑時，再按一次是再開一個；工具不關掉別人的程式。

**工具這邊**：起點是畫面正中央打到的那塊地面，朝向照鏡頭。打不到地面，或那裡站不下 `player` 的大小時，往外 2 m 找最近站得下的地方；再沒有，就不開並寫「ここには立てません」。

照 Godot：編輯器以另一個程序開遊戲並用參數指定場景（`editor/run/editor_run.cpp:153` 的 `--scene`）。差別是要求寫成檔，不是一串參數：Windows 不必處理引號，之後加「打開某一頁」也只多一個成員。

---

## 6. 三份約定的歸屬

| 約定 | 誰寫 | 誰讀 | 誰的測試守 |
|---|---|---|---|
| 說明檔 `gyo.game_description` | 遊戲 `describe` | 工具 | 遊戲：寫出的＝進 GitHub 的。工具：讀得進那一份、每個種類至少能放一個 |
| 檢查 `gyo.check_request`／`gyo.check_answer` | 工具問、遊戲答 | 互相 | 兩邊都用 C 的同一組範例檔 |
| 試玩 `gyo.play_request` | 工具 | 遊戲 | 同上 |
| `bake.json` 的 `programs` | 建置層 | 工具 | `tests/common/cmake` |

範例檔放 `tests/editor/contract/`。遊戲的測試只在這個資料夾存在時讀它，所以刪掉工具，遊戲的測試照樣成立（`AGENTS.md` 第 1 節第 8 條）；刪掉遊戲，工具的測試用範例檔照樣成立。

---

## 7. 程式放哪裡

### 7.1 資料夾與函式庫

```text
tools/editor/
├─ foundation/        gyo_editor_foundation       共用底座，不開視窗
│   ├─ Description    讀說明檔；欄位的檢查；算式
│   ├─ Project        打開遊戲：說明檔、地圖清單、catalog、各種清單
│   ├─ History        復原與重做（一份文件一條）
│   ├─ Saving         候選檔、草稿、備份、外面改了檔
│   ├─ GameProgram    在背後跑 describe、check、試玩
│   ├─ Problems       錯誤與提醒
│   └─ Words          日語的字，集中一處
├─ foundation/gui/    gyo_editor_foundation_gui   視窗分區、鏡頭、把手、屬性欄、問題清單
├─ level/             gyo_editor_level            場景檔、放得下嗎、貼地、操作
├─ level/gui/         gyo_editor_level_gui        地圖、盤子、清單、選取與拖曳
├─ app/               gyo_editor                  Main；接上 sdl_window、sdl_gpu
└─ docs/              game-contract.zh-Hant.md
```

依賴只有一個方向：`app → level → foundation → Engine`。

**四個工作區互不依賴怎麼守**：各自一個函式庫，標頭放在自己的 include 資料夾，只連 `foundation`。`level` 要 include 之後的 `data`，不連結就編譯不過，連結就在 `CMakeLists.txt` 看得見。設計附錄 A.4 寫「用現有的依賴檢查守住」，查過現況：`tests/common/plugin_boundary` 只判 `engine/` 與 SDL，不看工具之間；不為此加新的檢查（`AGENTS.md` 第 3 節：不加防誤用的守衛）。

**產品的詞**：`tools/editor/` 裡沒有 `chests`、`loot` 這些字；它們只在說明檔裡。測試用的範例檔除外。

### 7.2 用 Engine 與現有的什麼

| 東西 | 用法 |
|---|---|
| `shell` | 每個操作登記一次，視窗、命令列、測試都走它：`level.list`、`level.get`、`level.add`、`level.set`、`level.move`、`level.remove`、`level.copy`、`project.check`、`project.save` |
| `imgui`、`imgui_tool_window`、`world_imgui`、`imgui_render` | 視窗、檔案選擇、關窗提問。提示的英文字（`Save`、`Don't Save`…）寫死在 plugin 裡；加一個由使用者傳入文字的選項，舊工具不傳就照舊。這是對 plugin 的唯一改動 |
| `voxel_map`、`mesh_render`、`asset`、`json`、`math`、`io`、`os` | 地圖展開、畫、catalog、讀寫 JSON、射線與盒子、原子寫檔、跑程式 |
| 日語字型 | 不用另帶：預設字型已含日文（`plugins/imgui/README`） |

**不從舊工具搬**：`voxel_map_editor` 的 `ChunkModel.cpp`（把一塊方塊轉成 `ModelData`，約 40 行）照抄一份進 `level/gui`。連結它的函式庫會讓「刪掉舊工具」弄壞新工具；抽成共用要改三個工具，已排「工具共用骨架」卡。`OrbitView` 不用：鏡頭改成會飛的。`DocumentHistory`（`tools/ui_editor`）照它的形寫成 template，不搬。

### 7.3 和現有六個工具並存

- `voxel_map_editor` **不改、不拆**。地形照舊在 Goxel 改、用它匯入；它寫 `maps/<圖>/`，新工具只讀，沒有兩邊都寫的檔。它存了新的地圖，新工具下次切回視窗時重讀。設計第 8 步做地形時才併進來。
- 另外五個也不動。打包維持現狀，多一個 `gyo_editor`；「只打包一個程式」等舊工具併完才成立。
- `config/tools.csv` 加一行 `editor`。T1～T4 時 `release` 是 `false`，T5 才改成 `true`，所以半成品不會進下載檔。

### 7.4 視窗（設計第 4.1 節，圖 20、21）

- **上**：遊戲名、「関卡」（只有一個工作區）、問題數、存檔狀態、試玩。
- **左**：選圖、盤子（說明檔的每一種）、這張圖裡的東西（照種類分組，可以打字過濾）。
- **中**：3D。滑桿「屋根を隠す」、對齊的大小、1.8 m 的人。
- **右**：選到的屬性。**下**：問題清單，點開才出現。**最底**：現在能按什麼。

操作照設計第 4.2 節，不重寫。這裡補它沒定到的：

| 題 | 定法 |
|---|---|
| 物件長什麼樣 | 照說明檔畫盒子，加面向的箭頭與名字。遊戲裡的寶箱、撤離點現在也是盒子（`src/client/FixtureView.cpp`、`BoxModel.cpp`），所以看到的和遊戲一樣。之後有模型時，說明檔加一個成員指到模型的 id，工具畫模型、盒子留給選取 |
| 對齊 0.5 m 與現有的位置 | 現有座標是 0.05 的倍數，靠牆的寶箱在 `x = 103.65` 這種地方，不在 0.5 m 的格線上。所以拖曳時沿地面的兩個方向各自對齊；`against_wall` 的種類離牆 0.3 m 內時，朝牆的那個方向改成**貼住牆面**，沿牆的方向照樣對 0.5 m。拖箭頭時對齊的是移動量，不是座標（照 Bevy `crates/bevy_gizmos/src/transform_gizmo.rs:521`～`:549`） |
| 沿地面 | 射線打地圖的碰撞盒，只取朝上的面，隔著牆不穿過去；打不到時用那張圖的 `floor`（`pvp_arena`、`safehouse_team` 的地圖檔沒有地面） |
| 切掉屋頂 | 正式地圖的 8 個寶箱上方 4～7 m 都有屋頂或樓板。滑桿高度以上的面不畫、也不擋點選與射線。拖滑桿時只重做跨過那個高度的區塊 |
| 寫回的小數 | 位置 4 位、角度 7 位（弧度，和現在檔裡的 `-1.5707963` 一樣），所以轉 90° 再轉回來，檔案不變 |
| 觸控板 | 兩指拖＝繞著看，捏合＝遠近。**未在實機確認**，列進 T5 的試用步驟 |

---

## 8. 存檔

### 8.1 不弄丟工具不認識的東西

讀進來的是整棵 JSON。改一個值只換那一個成員，其他的成員、順序、數字的原文都留著（Engine `json` 的 `Document`、`WriteValue`）。

- **說明檔沒有的欄位**（例如說明檔過期，遊戲剛加了一欄）：留著，屬性欄最下面列成「説明にない項目」，不能改。
- **說明檔沒有的種類**：清單裡是灰的，不畫、不能搬，可以刪；存檔原樣寫回。照 Godot 的 `MissingNode`（`scene/resources/packed_scene.cpp:297`～`:400`）。
- **外層多的成員**（之後物件互動第 4 批的 `on`）：留著。遊戲現在的 `ParseScene` 也不拒收它們。

**排版**：一個物件一行，`Layout{.indent = 2, .lines = 2}`。用腳本模擬過：`kiriyu_extraction_250m.json`、`safehouse_team.json` 重寫後逐位元組相同。`pvp_arena.json` 是多行排版，第一次用工具存會整份重排、數值不變。怪物本體的分支正在改這個檔，所以不預先重排；T5 時若怪物本體已合併，就在 T5 用工具存一次，讓之後的差異乾淨。

### 8.2 存檔的順序

```text
⌘S
 ├─ 1. 候選檔寫進工具的資料夾
 ├─ 2. 工具照說明檔檢查
 ├─ 3. 請遊戲 check（遊戲還沒建置：跳過，並提醒「ゲームでの検査はまだです」）
 ├─ 有錯誤 ──→ 候選檔留成草稿。遊戲讀的那份不動。上面寫「下書き 1」
 └─ 沒有錯誤
      ├─ 4. 磁碟上的檔和打開時不一樣嗎？ 不一樣就停下來問（8.4）
      └─ 5. 先寫暫存檔再換名，換上去；刪掉草稿
```

寫到一半斷電或磁碟滿了：第 5 步用 Engine 的 `WriteFileAtomically`，遊戲讀的那份要嘛是舊的、要嘛是新的。寫不進去時草稿還在，並說出原因。

「遊戲讀的那一整組永遠互相對得上」：第 1 步只有場景檔會被寫，`check` 又是拿它和其他現有的檔一起讀，所以通過就對得上。

### 8.3 草稿、備份放哪裡

```text
<使用者資料夾>/GYO/editor/projects/<產品>-<專案路徑的 hash>/
├─ description.json      遊戲重寫的說明檔
├─ drafts/<圖>.json      有錯、還不能進遊戲的
├─ backups/<圖>.json     每兩分鐘，有沒存的改動才寫；正常關掉就刪
└─ view.json             上次的圖與鏡頭、選的 bake.json
```

用 Engine 的 `OS::Files::UserDataDirectory`。不放 repo 的 `build/`：清建置就沒了。遊戲不讀這裡，GitHub 也看不到。路徑的 hash 讓兩個工作樹各有各的草稿。

**代價**：草稿只在這台電腦上。要給別人看，得先修到能存。

再打開時：有草稿就接著草稿，並寫「下書きを開いています」；有備份（代表上次是當掉的）就問要不要接回。

### 8.4 外面改了檔

每秒看一次開著的場景檔、它的 `maps/<圖>.json` 與指到的清單的大小與時間（`Files::Stat`）。不用 `FileWatch`，它只在開發的建置裡有。

- 我沒改過：換成新的，說一聲。那之前的復原步驟清掉，因為它們是對舊內容做的。
- 兩邊都改了：列出不一樣的物件，選「自分の変更を残す」或「外の変更を使う」。第 1 步是整份二選一，不逐個合併。

### 8.5 編號

- 新的號＝這一種「檔裡最大的號、記著的號、`first_id − 1`」取最大再加一；撞到別種的就往上找空的；超過 99,999 不給放。
- **刪掉的號不再用**（`scene-format.zh-Hant.md` 第 3 節）。只有刪掉的正好是最大號時，下一個才會重複用到，所以那時在場景檔頂層記一筆 `"last_ids": {"chests": 809}`。其他時候不寫，沒刪過東西的檔不會多出這一行。
- 它放在場景檔裡，不放工具的資料夾：換一台電腦、手改檔案的人都要看得到。遊戲不用改：頂層多的成員本來就不拒收，也不進 `sceneDigest`。格式頁第 2、3、7 節寫明。
- 編號不能改。復原「新增」會收回那個號，因為它還沒存過就不算用過；存過之後再刪才記。

### 8.6 復原

一張圖一條，步數不限。一步記整份物件的清單，沒動過的物件共用同一份資料，所以一步的成本是一串指標（最大的出貨場景不到 30 個物件）。一次拖曳、一次打完的欄位、一次多選的修改都是一步。存檔之後還能退；退到和檔案一樣時，存檔狀態回到「保存済み」。

---

## 9. 判定與測試

測試守機制的約定，不守畫面長相。C 的範例檔兩邊共用。

| # | 判定 | 在哪個 PR | 突變條款 |
|---|---|---|---|
| K-1 | 工具讀得進遊戲實際寫出的說明檔（進 GitHub 的那份），並用每一種的 `initial` 造出一個通過自己檢查的物件 | G1 起，T5 對真檔 | 有 |
| K-2 | 說明檔由程式重寫後，和進 GitHub 的逐位元組相同 | G1 | 有 |
| K-3 | 說明檔寫的範圍，就是遊戲收的範圍：每一欄給邊界值，遊戲收；給界外一步，遊戲拒收；拿掉必填，拒收；拿掉選填，照收。對**說明檔的每一欄**自動產生 | G1、G2 | 有 |
| K-4 | 三份出貨場景的 `sceneDigest`，改成欄位表前後相同 | G1、G2 | 既有測試 |
| K-5 | `check` 列出所有讀不進的物件，各帶 id 與成員；只有一個問題時，`detail` 和 `LoadGameContent` 拒收的是同一句 | G2 | 有 |
| K-6 | `check` 用 `replace` 的檔，不用磁碟上的；指到不是場景的路徑就拒絕 | G2 | 有 |
| K-7 | 有起點的單人局，第 1 步人就在那裡；站不下時在出生點；沒有起點時照舊 | G3 | 有 |
| K-8 | 試玩不改 `default` 的存檔，並帶著它的東西 | G3 | 有 |
| K-9 | 不認識的欄位、種類、外層成員、數字原文，改了別的物件之後逐位元組不變 | T2 | 有 |
| K-10 | 沒改就存，檔案不變；改一個寶箱的位置，只有那一行不同 | T2 | 有 |
| K-11 | 有錯誤時，遊戲讀的那份一個位元組都不動，草稿裡是我的修改 | T1 | 有 |
| K-12 | 換名那一步失敗時，原檔完整、草稿還在 | T1 | 有 |
| K-13 | 外面改了檔而我也改了，存檔不會直接蓋掉 | T1 | 有 |
| K-14 | 刪掉最大號、存檔、重開，新的號不會重複用到它 | T2 | 有 |
| K-15 | 任一串操作全部退回，文件和開始時相同；重做之後和退回前相同 | T1、T2 | 有 |
| K-16 | 半個在牆裡的位置放不進去；貼著牆、站在地上的放得進去 | T2 | 有 |
| K-17 | 視窗裡的新增、拖曳、改值，經過的是 `shell` 登記的那些操作 | T3、T4 | — |

- 視窗的測試沿用 `tests/item_editor` 的形：不帶後端，直接餵 ImGui 輸入。
- **CI 涵蓋**：以上都在 Windows 與 Linux 的 CPU 測試跑。CI 不涵蓋：真的開視窗、GPU 畫面、`bake.json` 的命令接真的 Client。這三件由 T5 的試用補。
- 人手寫的突變只有表上標「有」的那些；其餘照 card-flow 第 4.3 節自動選。

**T5 交你試的步驟**（測試卡，一次一個案例；每個都附一張設計圖對照）：

1. 第一次打開，選遊戲資料夾，走到 Kiriyu 撤離圖。
2. 放一個寶箱、讓它靠牆、放一個在牆裡看它拒絕、Shift 拖出一排。
3. 搬撤離點、刪一個寶箱、一路 ⌘Z 回到原樣。
4. 把寶箱改成 4 格，看問題清單，⌘S 看草稿；改回來再存。
5. ⌘P，從旅館裡開始，打開剛放的箱子；離開後確認平常的存檔沒變。
6. 關掉工具再開，回到同一個角度。

---

## 10. 拆 PR

模型／檔位（每個 PR 相同）：實作 Opus／high；設計審查 Opus／high；純淨 Code Review Opus／high（工具與遊戲層，不是 Engine 機構）；檢證者 Opus／high。不用小模型。
理由：上段；實作要先讀懂既有的讀檔與視窗程式，屬於 high；沒有需要 xhigh 的調查。

行數是改動行（增＋刪，含測試與文件）。參考：`tools/ui_editor` 程式 5,597＋測試 4,065；`tools/item_editor` 2,740＋1,934。

| PR | 內容 | 估計 | 上限 | 合併要等 |
|---|---|---|---|---|
| C | 格式頁、範例檔（說明檔、問、答、試玩，好的與壞的各一組） | 500 | 700 | — |
| T1 | 底座，不開視窗：說明檔、專案、檢查、復原、存檔、跑遊戲程式 | 2,100 | 2,500 | C |
| T2 | 關卡，不開視窗：場景檔、貼地、放得下嗎、編號、操作與命令列 | 1,900 | 2,300 | T1 |
| T3 | 視窗：分區、鏡頭、地圖、切屋頂、清單、選取、唯讀的屬性欄 | 1,900 | 2,300 | T2 |
| T4 | 視窗：盤子、拖曳、把手、改屬性、多選、問題清單、存檔狀態 | 2,100 | 2,500 | T3 |
| T5 | 接起來：重寫說明檔、試玩、外面改檔、接回備份、第一次打開、打包 | 1,300 | 1,700 | T4、G2、G3 |
| G1 | 欄位表、`describe`、新的執行檔、`bake.json` 的 `programs`；門、靶子、拾取物 | 1,900 | 2,300 | C |
| G2 | 商人、倉庫箱、出發口、撤離點、寶箱、怪物點改用欄位表；`check`；格式頁 | 1,400 | 1,800 | G1、怪物本體第 2、3 個 PR、#628 |
| G3 | `--play` | 600 | 800 | C、怪物本體第 2、3 個 PR |
| 合計 | | 13,700 | 16,900 | |

- **超過 2,000 行的（T1、T4）不再拆**：T1 的六塊彼此要用（存檔要檢查，檢查要說明檔），再拆會有一個 PR 沒有使用者；T4 是「拖得動」的一整套，少一塊就沒有東西可以試。其他的已經照「資料／畫面」「工具／遊戲」拆開。
- **T3、T4 不單獨交你看**：看得到的畫面整套做完才給（2026-12-26 使用者的做法）。T5 才交。
- **G1 先做門、靶子、拾取物**：佇列裡的分支都沒有改 `Doors.cpp`、`Targets.cpp`、`Pickups.cpp`；`Fixtures.cpp` 正由 #628 改。
- G1 時說明檔只有三種。這段期間工具用 C 的範例檔開發；範例檔的寶箱與撤離點照第 3.3 節。

**撞檔**（2026-12-26 用 `git diff origin/master...<分支>` 查）：

| PR | 會動到的既有檔 | 誰也在改 |
|---|---|---|
| G1 | `Doors.cpp`、`Targets.cpp`、`Pickups.cpp`；`SceneKinds.hpp`（加一個成員）；遊戲的 `CMakeLists.txt`；`GyoContent.cmake` | `SceneKinds.hpp`：怪物本體、#628。`CMakeLists.txt`：設定頁、結算頁、天空、怪物本體、#628、任務、多人撤離。都是加一兩行 |
| G2 | `Fixtures.cpp`、`Scene.cpp`、`PvpWorld.cpp` 的場景讀取段、怪物點的讀檔 | #628、怪物本體 → 排在它們後面 |
| G3 | `client_main.cpp` 的參數段、`Screens.cpp`／`.hpp`、`ClientWorld.cpp` 的 `ClientSoloWorld`、`PvpWorld.*` 的 `WorldOptions` 與 `SpawnLocalPlayer` | 天空、#628、設定頁、結算頁、多人撤離、怪物本體；每處幾行，誰後合併誰跟上 |

**建議開兩張卡**：這張卡做 C 與工具線；另開一張「遊戲線」做 G1～G3。核准後由主會話開。

---

## 11. 停止條件

碰到任何一條就停下回報，不自己換做法。

1. 任一 PR 超過它的上限。
2. 三份約定在 C 合併之後需要改到**已有成員的意思或型別**（加選填成員不算）。
3. 改成欄位表之後，任何一份出貨場景的 `sceneDigest` 變了，或要改既有測試的判定才過得了。
4. 有一種物件的欄位，用表寫不出來、又不能用 `raw` 帶過。
5. 工具需要 include 或連結 `games/` 底下的任何東西；或 Engine 的公開介面要改。
6. 打開 `kiriyu_extraction_250m` 到能操作超過 10 秒，或拖「屋根を隠す」時一次更新超過 0.5 秒（Mac，最佳化建置）。
7. `check` 在 Mac 上超過 3 秒，或按試玩到遊戲開出視窗超過 15 秒（內容沒有要重做的處理）。
8. 同一個缺陷修兩次還在。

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
| `against_wall`、對齊的手感調整 | T5 試用的結果 |

**碰到的既有列**（`rebuild-batch-plan.zh-Hant.md`〈後續小事〉、`feature-lines.zh-Hant.md` 第 7 節）

| 列 | 判 | 理由 |
|---|---|---|
| F-3 通用的 schema 編輯器 | **這次做掉它的基礎，該列可以結案** | 說明檔加照它長出來的屬性欄就是 F-3；「種類的一覽表」在設計第 2 步 |
| F-7 刪除前列出引用 | 不做，改掛設計第 2 步 | 現在沒有東西指到場景裡的物件 |
| `scene-format.zh-Hant.md` 第 7 節「加一個對齊測試」 | 做 | K-1～K-3、K-9 |
| shell #497 待開卡 (1) `Command()` 合一、(3)、(5) | 不做 | 新工具只有一個 `Main`，照現有的寫；合一要改另外五個工具 |
| shell #497 (2)、審查留下的 6 件 | 不做 | 是 `voxel_map_editor`、`audio_editor` 自己的 |
| #508 P8、#511 (3)、#526 T4 (4) 每個工具各包一份 `FileAccess`、`History` | 不抽，新工具的放在 `foundation` | 舊工具照設計會一個個併進來，併的時候改用 `foundation` 的。建議把「工具共用骨架」卡改成「併進 `gyo_editor` 時各自處理」，由主會話定 |
| #511 (2) 遊戲裡算內容根的程式有三份 | 不做 | `…-content` 的內容根由問的檔給，不多一份 |
| #526 T4 (10) 測試入口注入 ImGui 輸入 | 沿用現有的形，不動它 | — |
| T2 #490 審查留下的 5 件、`voxel_map_editor` 突變的 expect | 不做 | 不動舊工具 |
| 產品場景檔改經 asset store 載入（#523） | 不做 | 觸發寫的是「下一次改 `LoadGameContent` 的場景讀取段」，G2 會改到。G2 只把「讀一份、第一個錯就停」改成「收集所有錯」，讀的時機與同步與否不變；改成非同步是另一件事。觸發順延到設計第 8 步 |

---

## 13. 要使用者決定的

沒有另外要選的題。需要的是**動工核准**，範圍是：兩條線、九個 PR、第 10 節的上限與模型／檔位、第 3.4 節多一個遊戲執行檔、第 0 節開兩張卡。

---

## 14. 卡片判（可推翻）

| # | 判 | 比過的 | 理由 |
|---|---|---|---|
| J1 | 說明檔由讀檔用的同一張欄位表寫出 | 手寫的種類表＋對齊測試（`c2cf0fb8c` 的建議） | 設計定了由遊戲寫；一張表就沒有兩份要對 |
| J2 | 新的小執行檔做 `describe`、`check` | Client 或 Match 加旗標 | 第 3.4 節 |
| J3 | 說明檔也進 GitHub 一份 | 只在工具打開時產生 | 沒建置遊戲也打得開；審查時看得到欄位變了；CI 能抓忘記重寫 |
| J4 | 試玩帶平常存檔的副本，不寫回 | 空手；試玩專用、會累積的存檔 | 空手只有拳頭，試不出平常的感覺；會累積的，每次起點不同，不好比較 |
| J5 | 草稿放使用者資料夾 | repo 的 `build/` | 清建置會弄丟 |
| J6 | `last_ids` 放場景檔，只在需要時寫 | 工具的資料夾；每次都寫 | 換電腦也有效；沒刪過的檔不多一行 |
| J7 | 出生點只看不改 | 這一步就能搬 | 它在另一種檔；你要的第 1 步是寶箱和撤離點 |
| J8 | 遊戲還沒建置時，工具自己檢查過就能存 | 一律擋成草稿 | 沒檢查不等於有錯；會提醒 |
| J9 | 工作區互不依賴靠連結關係守，不加檢查 | 新的掃描 | `AGENTS.md` 第 3 節 |
| J10 | 遊戲給的英文 `detail` 收在展開裡 | 把遊戲所有讀檔訊息翻成日語 | 讀檔訊息也進記錄檔，那裡用英文；作者先看到的那一句是日語 |

---

## 15. 未確認

- `cmake --build … --target gyo_object_fps_pvp--content` 沒有東西要重做時的秒數；`check` 的秒數；新工具開 250 m 地圖的秒數。都在第 11 節有上限，由第一個用到的 PR 先量。
- Windows、Linux 上按試玩：`OS::Process::Run` 兩個平台都有，但沒有在那裡用它開過帶視窗的程式。
- 觸控板的手勢在 SDL 給的是什麼事件。
- 沒有建置、沒有跑測試、沒有開視窗；這份宣告的根據是讀程式、組裝腳本的實跑，與既有的記錄檔。
