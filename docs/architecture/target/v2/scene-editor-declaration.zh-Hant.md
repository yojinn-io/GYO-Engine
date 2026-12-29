<!-- batch: v8-arch-gyo2-scene-editor -->
# 事前宣告：場景編輯器（`v8-arch-gyo2-scene-editor`）

> **已被取代**（2026-12-26）：工具整體設計定案後，改由 [tools-level-objects-declaration.zh-Hant.md](tools-level-objects-declaration.zh-Hant.md) 接手。本文的四題不用再答，留作操作研究與量測的出處。

2026-12-26。作者 Opus 5.6。基底 master `7d816b702`。只寫宣告與畫面示意圖；**動工前核准**由主會話交使用者，核准前不寫程式。
**上段**：有新的資料契約（工作檔 `gyo.scene_workspace`，第 4 節）。

**使用者原話**：2026-12-11「工具上再加一個場景編輯器。」；2026-12-26「我要準備做工具了，現在我們一個個來。首先我們的工具有多少了！」，看過盤點後「加一個場景編輯器」（HANDOFF `-1211-scene-editor-added`、`v8-arch-gyo2-scene-editor-card`）。

**核心**：作者在 3D 畫面看著地圖，把寶箱、撤離點、門、拾取物放上去、搬動、轉向、改數值、存檔，不必手寫座標。屬於**功能**（一個工具）；其中「工具怎麼知道遊戲有哪些種類」是**機制**，要能給第二個遊戲用。

**用詞**：「卡片判」＝這張卡照機制好壞與別家做法自己定的，不是使用者的話，可推翻（第 14 節）。「種類」＝場景檔的 `set`，例 `chests`。

---

## 1. 先用例子講

**搬寶箱**（第 1 批做完就能做）：`kiriyu_extraction_250m` 的寶箱 801 太靠門口。現在的做法是開 `scenes/kiriyu_extraction_250m.json`，猜 `"at": [103.65, 11.5, 84.0]` 在地圖哪裡，改數字，跑內容目標，進遊戲走過去看，不對再來。

有了編輯器：

1. 開工作檔，上方選 `kiriyu_extraction_250m`，看到地圖和 10 個盒子（2 個撤離點、8 個寶箱）。
2. 清單上點 801，鏡頭對過去；它在屋子裡，按 `C` 把屋頂切掉。點它，沿著地面拖到新位置；盒子底面貼著滑鼠下的地面，位置對到 0.05 m。
3. 按 `]` 轉 15°，或在右邊把 Yaw 改成 90。
4. Ctrl+S。git 只差 801 那一行。

**不開視窗**：`gyo_scene_editor set --workspace <檔> --scene kiriyu_extraction_250m --id 801 --field slots --value 16`。視窗、命令列、測試都走同一個操作。

**怪物生成點**：怪物卡合併後，它在工作檔的種類表加一段 `monsters`，編輯器不改程式、不重建就能擺。這是第 3 節 Q1 要換到的東西。

示意圖：主 checkout `build/evidence/v8-arch-gyo2-scene-editor/scene-editor-main.svg`（同名 PNG 是同一張）。

---

## 2. 前提

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 地圖＝幾何，場景＝放在幾何上的東西，兩者分開；場景編輯器不改方塊 | 使用者 2026-11-07、11-27（`v8-arch-map-scene-split`、`v8-arch-gyo2-map-scene-split`） | 範圍 |
| P2 | Tool 與 Game 只經資料格式往來；工具不連結遊戲；刪掉工具，遊戲照樣成立 | AGENTS §1.7、§1.8 | 第 3、4 節 |
| P3 | Engine 不承擔工具的職能，不為工具加描述或介面 | 使用者 2026-10-30 | 不改 Engine |
| P4 | 作者工具不知道內容根、catalog、asset id；引用寫成相對於文件所在資料夾的路徑，用 Engine IO 換算；壞的引用不擋開檔 | 使用者 2026-12-13「工具交互模式選 A」（`tools-port-declaration.zh-Hant.md` 第 5.0 節） | 工作檔的路徑 |
| P5 | 工具自己持有格式的知識，用對齊測試守 | 使用者（#508 Q-AB-1；`interact-door-declaration.zh-Hant.md` 第 356 行、`scene-format.zh-Hant.md` 第 7 節） | **Q1 建議偏離一部分** |
| P6 | 新工具輸出自己的中間文件，由 AssetBuilder 轉成遊戲資料 | 使用者 2026-12-12（物品編輯器，`v8-arch-gyo2-1212-502-item-editor-intermediate-doc`） | **Q2 建議偏離** |
| P7 | 操作走共用命令層 `shell`，一個操作只有一個入口；視窗用 `imgui_tool_window` | 使用者 2026-12-11 | 第 6 節 |
| P8 | 放物品只引用 id，不改物品定義。物品編輯器改「物品是什麼」，場景編輯器改「東西放在哪」 | 主會話 brief；`item-editor-declaration.zh-Hant.md` 第 6.4 節 | 第 5.4 節 |
| P9 | 預設值放資料，不寫死在程式 | `card-flow.zh-Hant.md` | 種類的預設值、格線 |
| P10 | 工具的介面文字用英文；相機操作和 `voxel_map_editor` 相同 | 現有工具的規則 | 第 5 節 |

---

## 3. Q1：工具怎麼知道有哪些種類和欄位

### 3.1 現況

遊戲有 8 種（`src/world/SceneKinds.cpp`）。每種的欄位只存在於手寫的 reader 裡：成員名在 `OnlyMembers(data, {...})`（`Fixtures.cpp:144`～`:195`、`Doors.cpp:109`、`Pickups.cpp:162`、`Targets.cpp:126`），範圍散在後面的 `if`。遊戲沒有反射，**現在沒有任何一處能直接輸出成 schema**。

種類一直在增加：怪物卡加 `monsters`，物件互動卡給寶箱加 `name`，之後還有開關、任務白板、商人的新欄位。

### 3.2 三種做法

| | A 遊戲擁有的種類表（資料檔）｜**建議** | B 遊戲的程式輸出 schema 檔 | C 工具內建 |
|---|---|---|---|
| 誰寫 | 加種類的人，寫在工作檔的 `kinds` | 加種類的人，寫一張 C++ 欄位表，再由命令輸出成檔 | 改工具的人，寫在工具的 C++ |
| 格式歸誰 | 工具 | 工具或另定 | 工具（不外露） |
| 別家 | Valve 的 FGD（Hammer、TrenchBroom 讀） | Godot `--dump-extension-api`；Bevy `registry.schema`；Blenvy 的 `registry.json` | 本 repo 的 `ui_editor`（種類是 Engine ui 的，不是遊戲的） |
| 加一種怪物生成點要做的事 | 工作檔加一段 JSON；工具不重建 | C++ 表加一段、重建遊戲、重跑輸出、提交產物 | 改工具、重建、發新版工具 |
| 第二個遊戲 | 寫自己的工作檔就能用 | 寫自己的輸出命令 | 工具要認識兩個遊戲，違反 P2 的精神 |
| 放得進「怎麼畫」（標籤、預設值、盒子從哪個欄位來） | 可以，本來就是給編輯用的 | 要在遊戲的 C++ 裡寫編輯用的資訊 | 可以 |
| 會不會走鐘 | 會；靠對齊測試（3.4） | 欄位名和 reader 若用同一張表就不會；忘了重新輸出仍會，要另一個檢查 | 會；靠對齊測試 |

**B 在有反射的引擎裡最好**：Bevy 的型別本來就登記在 registry，`registry.schema` 只是把它印出來（`bevy_remote/src/builtin_methods.rs:101`、`:1863`，`schemas/json_schema.rs:361`）；Godot 的 inspector 直接問物件有哪些屬性。那裡沒有「第二份」。我們的 reader 是手寫的，做 B 得先寫一張 C++ 表，仍然是第二份，只是換了位置，還多出「輸出、提交、檢查有沒有重新輸出」三個步驟。

**A 的代價有先例可看**：Source 的遊戲程式用 `DEFINE_KEYFIELD` 登記欄位（`ai_basenpc.cpp:10586`～`:10669`），FGD 是另外手寫的文字檔，兩份要人自己對齊〔一般知識，沒有找到官方說明〕。我們補上對齊測試，由測試承擔這個代價。

**C 是 P5 的做法**，適合種類很少變、而且屬於 Engine 的情形（UI 元素）。這裡種類屬於遊戲，現在就有兩張進行中的卡在加種類或欄位（第 11 節），用 C 會讓每張這樣的卡都要改工具。

**建議 A**。它保留 P5 的「工具持有格式的知識＋對齊測試」：場景檔的外形（`version`、`id`、`objects[].id/set/data`）仍是工具自己知道，只有「種類與欄位」移到資料。這部分偏離要使用者定（第 13 節 Q1）。

**什麼時候改成 B**：遊戲的 reader 改成由欄位表驅動時（同一張表既解析又檢查）。那時輸出成同一個 `kinds` 格式，工具不必改。

### 3.3 F-3（通用 schema 編輯器）一起判

F-3 是「遊戲發布 schema，一個工具照 schema 畫任何資料的欄位」（`item-editor-declaration.zh-Hant.md` 第 15 節）。

**判：不另開一個通用編輯器；欄位表的能力做在場景編輯器裡，寫成一塊不認得「場景」的程式。** 理由：

- 欄位編輯（數字、選單、顏色）能共用；但作者要的東西在欄位之外：場景要 3D 擺放，物品要一覽表。只有欄位的編輯器就是「有提示的 JSON 編輯器」，對搬寶箱沒有幫助。
- 現在只有場景一個使用者，抽成共用庫沒有第二個例子可以驗證邊界。`FieldTable`（欄位表＋一個 JSON 物件 → 檢查與改值）放在自己的檔、不 include 場景的標頭（判定 SE-9），第二個使用者出現時搬走即可。
- 觸發：第二種遊戲資料要用欄位表編輯時（第 12 節 F-S1）。F-3 這一列由它取代。

### 3.4 怎麼不走鐘

對齊測試 `gyo_scene_editor.alignment`，只在同時選了 `object_fps_pvp` 時建，連遊戲的 logic（先例 `tests/asset_builder/CMakeLists.txt` 的 `gyo_asset_builder_alignment_tests`；工具本身不連遊戲）：

1. 工作檔的種類名集合＝遊戲 `SceneKinds()` 的名字集合。
2. 每種的欄位名集合＝遊戲的 `SceneKind::members`。這是遊戲這邊唯一的改動：把各 reader 裡 `OnlyMembers` 的名單移到 `SceneKind`，由 `ParseScene` 統一檢查。名單仍是一份，只是看得到；漏寫的欄位遊戲自己就會拒收，所以名單不會變成第三份要對的東西。拒收時的說法從「a stash chest takes no 'merchant'」改成用種類名（「kind 'stash' takes no 'merchant'」），比對這段文字的既有測試與格式頁的例子在同一個 PR 改。
3. 照表用預設值造每種一個物件（沒寫預設值的位置與角度用 0；其他必填欄位必須有預設值，否則工作檔拒收），遊戲 `ParseScene` 收。
4. 拿掉任何一個必填欄位，遊戲拒收；拿掉任何一個選填欄位，遊戲照收。
5. 每個有界限的欄位（`min`、`max`、`above`、`nonzero`、`min_bytes`、`max_bytes`），給界外的值，遊戲拒收；給界內的邊緣值，照收。
6. 工作檔列的每個場景：工具判定 0 個錯誤、0 個警告；原樣存一次後遊戲的 `SceneDigest` 不變。
7. 有 `scene` 的每個 arena 都在工作檔裡，且 `map` 指到的檔＝catalog 裡那個 map asset 的檔、`floor` 和 arena 檔相同（工作檔和 arena 檔重複記了這兩件事，由這條守住）。

所以加種類或加欄位而沒改工作檔，CI 會失敗並說出缺哪一個。

**守不到的**：巢狀物件裡新加的選填欄位（`pickups` 的 `content`、`respawn` 內部）。`SceneKind::members` 只有第一層。出貨場景用到時第 6 條會抓到，沒用到時抓不到。跨欄位的規則也不在表裡（第 5.5 節）。

---

## 4. 讀寫什麼（資料契約）

### 4.1 Q2：直接讀寫 `scenes/*.json`

| | A 直接讀寫遊戲的場景檔｜**建議** | B 中間文件 `gyo.scene_source`＋AssetBuilder 轉換 |
|---|---|---|
| 搬一個寶箱 | 存檔，結束 | 存檔 → 跑 AssetBuilder → 兩個檔都要提交 |
| git 差異 | 一行 | 兩個檔各一行，加上 build manifest |
| 手寫的人（例：進行中的怪物卡就在手改 `pvp_arena.json`） | 照舊；工具打開就看到 | 手改會被下次轉換蓋掉；所有卡都要改成寫中間文件 |
| 轉換做了什麼 | 沒有轉換 | 幾乎是恆等：每個欄位原樣搬過去 |
| 以後需要衍生資料時 | 要改成 B | 已經有位置 |

P6 的先例有它的理由，逐項看這裡成不成立：

- 物品：一份中間文件轉成多個遊戲檔與清單檔。場景是一對一。
- `model_events`、`ui_source`：引用的是檔案路徑，要換成 asset id。場景引用的是遊戲資料的 id（`"table": "crate_common"`、`"item": "nailer_v2"`），兩邊都是同一個字串，沒有東西要換。唯一的例外是出發口的 `cutscene`，它是 asset id；工具當作文字，不查、不換（P4）。
- 烘焙：地圖要從方塊烘成面與碰撞盒。場景沒有烘焙。

另外，`voxel_map_editor` 本來就直接寫遊戲讀的 `gyo.voxel_map`，`scene-format.zh-Hant.md` 開頭寫的也是「之後的 scene 編輯工具只寫這個檔」。

Unity 把 authoring 與 runtime 分開（`com.unity.entities` `Documentation~/baking-overview.md`），理由是編輯用的資料有彈性但執行時太重；我們的場景檔幾百行 JSON，進場時讀一次，沒有這個壓力。Godot 的 `.tscn` 則是同一份檔編輯、同一份檔給遊戲讀。

**建議 A**。**什麼時候改成 B**：場景需要算出來的資料（例：每個物件烘好的光），或引用檔案路徑時（第 12 節 F-S5）。

### 4.2 原樣保留

- 檔案讀成 JSON 樹；改值只換那一個成員。成員順序、沒動過的數字的原文都留著（Engine `json` 的 `Document`＋`Writer`）。
- **種類表沒有的種類**：列在清單（灰色，標 unknown kind），屬性欄唯讀顯示原文；3D 畫面不猜位置、不畫；可以刪，不能搬、不能新增。
- **種類表沒有的欄位**、物件外層多的成員（之後物件互動第 4 批的 `on`）、檔案頂層多的成員：保留並警告。
- 先例：Godot 讀到不認得的型別時換成 `MissingNode`，存檔時原樣寫回（`scene/resources/packed_scene.cpp:297`～`:400`、`:562`、`:1132`）。Bevy 對未登記的型別直接報錯（`bevy_world_serialization/src/serde.rs:518` 起的 `TypeRegistrationDeserializer`），那是執行期載入，不是編輯器；遊戲自己的 reader 也該報錯，編輯器不該丟資料。
- **排版**：一個物件一行（`Writer` 的 `Layout{.indent = 2, .lines = 2}`）。用腳本模擬過：`kiriyu_extraction_250m.json`、`safehouse_team.json` 照這個排版重寫，和現在的檔逐位元組相同。`pvp_arena.json` 是多行排版，第一次用工具存會整份重排（數值不變）；這張卡不預先重排，避免和怪物卡（要在這個檔加 701）衝突。
- 寫檔：先寫暫存檔再換名；磁碟上的檔和開啟時不同就停下來問（`FileStamp`，照 `ui_editor`）。

### 4.3 工作檔 `gyo.scene_workspace` v1

一個遊戲一份，放 `games/object_fps_pvp/scenes-src/object_fps_pvp.scene_workspace.json`。和 `games/object_fps_pvp/maps-src/` 同一類：作者用的來源，不進內容根、不進 catalog、不部署，遊戲不讀。**格式歸工具，內容歸遊戲。**

```json
{
  "schema": "gyo.scene_workspace",
  "version": 1,
  "snap": {"move": 0.05, "turn_degrees": 15},
  "scenes": [
    {"scene": "../../../assets/object_fps_pvp/scenes/kiriyu_extraction_250m.json",
     "map": "../../../assets/object_fps_pvp/maps/kiriyu_extraction_250m/map.json"},
    {"scene": "../../../assets/object_fps_pvp/scenes/safehouse_team.json",
     "map": "../../../assets/object_fps_pvp/maps/safehouse_team/map.json", "floor": 0}
  ],
  "kinds": [
    {"name": "chests", "label": "Chest", "first_id": 801,
     "place": {"at": "at", "yaw": "yaw"},
     "box": {"size": "size", "pivot": [0.5, 0, 0.5], "color": "color"},
     "fields": [
       {"name": "at", "type": "vec3"},
       {"name": "yaw", "type": "angle"},
       {"name": "size", "type": "vec3", "above": 0, "default": [1.0, 0.6, 0.6]},
       {"name": "color", "type": "color", "default": [0.45, 0.32, 0.18]},
       {"name": "slots", "type": "integer", "min": 1, "max": 24, "default": 12},
       {"name": "table", "type": "string", "list": "loot_tables", "default": "crate_common"},
       {"name": "reach", "type": "number", "above": 0, "optional": true}
     ]}
  ]
}
```

| 成員 | 意思 |
|---|---|
| `snap` | 搬動與轉向的格線。0.05 m 是量出來的：三份出貨場景的每個座標都是 0.05 的倍數 |
| `scenes` | 場景檔與它的地圖，相對於工作檔的路徑；選填 `floor`：地圖檔沒有地面、由 arena 檔的 `floor` 給的那一種（`pvp_arena`、`safehouse_team` 都是 0），拖曳與貼地把它當成一片無限大的地面 |
| `kinds[].first_id` | 這一種的號段起點（`scene-format.zh-Hant.md` 第 3 節現在的約定） |
| `place` | 哪個成員是位置、哪個是繞 +Y 的角度。門的位置是 `hinge` |
| `box` | 畫在 3D 裡的盒子。`size` 是一個成員名、三個成員名（門：`["width", "height", "thickness"]`）或固定的三個數（拾取物沒有大小）；`pivot` 是位置落在盒子的哪裡（寶箱是底面中心，門是 `[0, 0, 0.5]`）；`color` 是成員名或固定值 |
| `fields[].type` | `number`、`integer`、`boolean`、`string`、`choice`（帶 `values`）、`vec3`、`color`、`angle`（檔裡是弧度，畫面顯示度）、`json`（第 1 批：只顯示原文；第 2 批加 `object`） |
| 其他 | `min`／`max`（含）、`above`（不含的下界）、`nonzero`（門的 `swing`：不是 0，且在 ±π 之內）、`min_bytes`／`max_bytes`（文字長度）、`optional`、`default`、`label`（省略＝成員名） |
| `list`（第 2 批） | 欄位指向一張 id 清單；清單由工作檔的 `lists` 說明：清單檔的路徑、清單的成員名、每檔的 id 成員。第 1 批的工具收下 `list`、當普通文字 |

讀不懂的工作檔（型別錯、種類重名、`place` 指到沒有的欄位）整份拒收並說出位置；某個場景或地圖檔不在，工作檔照開，那一項標出來（P4）。

---

## 5. 操作

### 5.1 地圖與物件的顯示

- 地圖：讀 `map.json` 與它的 region，用 Engine `voxel_map` 展開（`ExpandVoxelChunk`、`ExpandVoxelPalette`）；照鏡頭剔除區塊。切掉上層時，把區塊裡高過切面的面去掉、跨過的面截短，再交給 Engine 展開；不改 Engine 的 shader。最大的出貨圖是 7.0 MB、1,998 區塊、130,273 面、33,022 個碰撞盒。地圖唯讀。
- 物件：依種類表畫盒子、面向箭頭（+Z）、`種類 id` 標籤。撤離點這種「站進去」的也是盒子。
- 模型的顯示不在這張卡：現在的寶箱、撤離點、商人在遊戲裡也是盒子，畫面和遊戲一致（第 12 節 F-S3）。

### 5.2 第 1 批的手感

| 操作 | 做法 |
|---|---|
| 相機 | 和 `voxel_map_editor` 相同：中鍵轉、右鍵或 Shift＋中鍵平移、滾輪縮放、1／3／7／0 視角；`F` 對準選取的物件 |
| 點選 | 射線打物件的盒子，取最近的；地圖的牆擋在前面時選不到後面的物件。清單上點也可以，並對準 |
| 切掉上層 | `C`：把選取物件頂端 1 m 以上的地圖藏起來，再按一次復原；工具列也有開關與高度欄。藏起來的部分不擋點選、不當地面。**第 1 批必要**：正式地圖的 8 個寶箱全在屋頂或樓板底下（用碰撞盒算過，地板上方 4～7 m 就是），不切掉就看不到、點不到、拖不了 |
| 沿地面拖 | 按住物件拖：射線打地圖的碰撞盒，只取朝上的面（和相機之間隔著牆時以牆為準，不穿過去），打不到就用 `floor`；盒子放在打到的點上，x、z 對到格線、y 取那個面的高度 |
| 沿軸拖 | 選取後有 X、Y、Z 三支箭頭；位移量對到格線（從起點算，不強迫座標本身是倍數，照 Bevy `transform_gizmo.rs:521`～`:549`） |
| 轉向 | `[`、`]` 每次 15°；屬性欄直接輸入度數。只有 yaw（場景格式只有 yaw）。旋轉環在第 2 批 |
| 貼地 | `End`：盒子中心往下找最近的朝上的面，放上去；找不到就不動並說明（照 Godot `node_3d_editor_plugin.cpp:2174`～`:2300`，它也是有命中才建 undo） |
| 暫時不貼格線 | 按住 Alt |
| 復原重做 | Ctrl+Z／Ctrl+Y；一次拖曳是一步；Esc 取消拖曳 |
| 存檔 | Ctrl+S |

寫回的數字：位置取到小數 4 位、角度取到 7 位（和現在檔裡的 `-1.5707963` 一樣），所以轉 90° 再轉回來，檔案不變。

### 5.3 第 2 批的手感

新增（清單的 + 選種類，放在畫面中央的地面，用預設值）、複製（Ctrl+D）、刪除、多選一起搬、旋轉環、id 清單的下拉選單、`content`／`respawn` 的編輯。

### 5.4 id、改名、刪除、引用（F-7）

- **id 由工具給**：這一種的號段起點與「檔裡這一種最大的號＋1」取大的；撞到別種的號就往上找空的。超過 99 999 報錯。
- **id 不能改**。它是物件的穩定身分（`scene-format.zh-Hant.md` 第 3 節），遊戲用它算 `EntityId`；要的是「換一個」就複製再刪。
- **刪掉的 id 不再用**：刪掉的若是這一種最大的號，下次「最大號＋1」會重複用到它。所以場景檔頂層加一個選填成員 `"last_ids": {"chests": 808}`，只在這種情形寫。它跟著場景檔走，手寫的人和合併都看得到；放工作檔會和場景檔不同步。遊戲讀它、檢查它、不進 `sceneDigest`。這是遊戲格式的改動，屬第 2 批，格式版本維持 1（選填）。
- **刪除物件時的引用**：現在沒有物件指向別的物件。物件互動第 4 批加 `on.target` 之後才有；那時刪除前列出指向它的物件（照 Godot 的 `DependencyRemoveDialog`，`editor/file_system/dependency_editor.cpp:711`），由作者決定（第 12 節 F-S2）。
- **F-7（刪掉物品時，場景裡的引用怎麼辦）**：判成兩半。(a) 場景這半在第 2 批做：操作 `references --list items --id nail_ammo` 列出工作檔所有場景裡用到這個 id 的物件；場景裡指到不存在的 id 時標出來。(b) 物品編輯器那半（刪除前先問）要等物品編輯器接上遊戲（AB-adopt），現在它的文件和遊戲沒有連著。

### 5.5 存檔時檢查什麼

| 擋下（遊戲一定讀不進，或會丟資料） | 只警告（遊戲讀得進，或工具不能確定） |
|---|---|
| id 重複、不在 1～99 999 | 種類表沒有的種類、欄位、外層成員 |
| 必填欄位缺、型別不對、超出範圍 | 指到清單裡沒有的 id（第 2 批） |
| 場景 `id` 空或超過 64 bytes | 盒子底面離下方的地面超過 0.05 m（浮空），或盒子和地圖的碰撞盒重疊（埋進牆） |
| 磁碟上的檔被改過（先問） | 在地圖範圍外；和別的物件重疊 |

指到不存在的戰利品表，遊戲會整份場景讀不進。但清單可能正在另一張卡裡改，工具拿到的不一定是最新，所以是警告，不擋。種類表沒有的種類同理。

**存得進不等於遊戲一定收**：跨欄位的規則不在種類表裡，例如「戰利品表最多會出的件數不能比寶箱的格數多」、「有彈匣的武器才能寫 `rounds`」。這些由遊戲讀檔時說。不把它們做成表的語法：每一條都是遊戲的規則，寫進表就是把遊戲規則再抄一份。

擋下時不寫檔，錯誤列在畫面下方，點一下就選到那個物件。開檔不擋：檔裡已經有錯也能打開來改。

### 5.6 Q3：在遊戲裡看結果

現在：存檔 → 跑內容目標 → 開 Client → 選單 → 單人 → 按「マップ」輪流切到那張圖 → 開始。清單有七張圖，`kiriyu_extraction_250m` 排第五，要按四下。

建議 A（第 3 批）：編輯器一個 **Play** 按鈕。

- Client 加啟動參數 `--solo <expedition id>`：開場畫面之後直接進那張圖的單人局（`start.afterSplash` 已有位置，`src/client_main.cpp:827`；進場用同一個 `EnterSoloGame`，`SoloScreen.cpp:50`）。
- 工作檔的場景項目加 `"play": "kiriyu_extraction_250m"`，給命令用的字串。
- 要執行的命令（Client 在哪、要不要先跑內容目標）是每台機器不同的，存在工具的個人設定，不進 repo；命令裡用 `{play}` 代入。工具不寫死任何遊戲。照 TrenchBroom：引擎的路徑與參數存成個人的 engine profile，參數裡放變數；Godot 則是編輯器以 `--scene <檔>` 開另一個程序（`editor/run/editor_run.cpp:153`、`:191`）。
- 帶 `--profile scene_editor`，不動玩家自己的存檔。
- 命令在背景執行緒跑（`OS::Process::Run` 等到程式結束才返回），失敗時輸出列在畫面下方。

**未確認**：Client 的 `--content assets/object_fps_pvp` 能不能直接讀來源資料夾、省掉內容目標。第 3 批的第一步先試。

---

## 6. 程式的樣子與共用

```text
tools/scene_editor/
├─ include/scene_editor/   FieldTable、Workspace、SceneDocument、Placement、MapGround、Editor、Operations
├─ src/                    上面的實作、Main、FileAccess
└─ src/gui/                視窗、清單、屬性欄、3D 畫面
```

- 核心不含 ImGui，視窗、命令列、測試都經 `shell` 的操作（P7）。操作：`info`、`validate`、`list`、`get`、`set`、`place`、`snap_to_ground`；第 2 批加 `add`、`duplicate`、`remove`、`references`。
- Engine 已有、直接用：`voxel_map`、`json`、`shell`、`Math::Ray`／`Aabb`／`Frustum` 與 `Math::Intersect`、`render_world`、IO 的 `ResolveNativeReference`。不加 Engine 的介面。

| 能共用的 | 現在 | 判 | 理由 |
|---|---|---|---|
| `OrbitView`（相機） | `voxel_map_editor`、`model_viewer` 各一份，只差縮放函式與常數 | **第 1 批第 2 個 PR 抽**到 `plugins/imgui_tool_window`，兩個工具改用它 | 第三個使用者；差異已知；約 80 行，純搬移 |
| 3D 把手的算術 | 沒有（`ui_editor` 的 `GizmoMath` 是 2D） | 寫在工具裡 | 第一個使用者 |
| `Main` 的命令列骨架、`FileAccess` | 五個工具各一份 | **不抽，先多一份** | 已排「工具共用骨架卡」（觸發 `v8-product-pvp-extraction-coop` 合併後），那張卡看著六份一起收；這裡先抽會變成兩張卡改同一批檔 |
| 快照式的 undo（`DocumentHistory`） | `ui_editor` 一份，綁它的文件型別；`model_viewer` 另有一份 | **不抽**，照它的形寫 | 同上；登記進骨架卡 |
| 讀地圖資料夾、區塊轉成網格（`ReadMapFiles`、`ModelOf`） | `voxel_map_editor` 內，約 80 行 | **不抽** | 解析、檢查、展開都在 Engine Module，工具剩讀檔的迴圈。連結 `voxel_map_editor` 的函式庫會讓「刪掉它」弄壞場景編輯器（AGENTS §1.8） |

---

## 7. 別家怎麼做

本機原始碼在 `~/Code/GitHome`：Godot `94fc09c`、Bevy `6a911653f`、Goxel `33be5c8e`、`com.unity.entities` `4630ff5`、`source-sdk-2013`。

| 題 | 別家 | 我們取什麼 |
|---|---|---|
| 種類從哪來 | **Godot**：inspector 問物件的屬性；給外部程式用時由引擎輸出 `extension_api.json`（`main/main.cpp:1609`、`core/extension/extension_api_dump.cpp:1332`）。**Bevy**：`registry.schema`（第 3.2 節）。**Blenvy**：Bevy 程式每次啟動寫出 `registry.json`，Blender 外掛照它畫欄位；型別消失時資料留著、列出來讓人修。**Hammer／TrenchBroom**：讀 FGD 文字檔，含欄位型別、盒子大小、模型 | FGD 的分工（格式歸編輯器、內容歸遊戲），加上它沒有的對齊測試；Blenvy 的「不丟資料」 |
| 編輯檔與遊戲檔 | Godot 同一份 `.tscn`；Unity 分開並烘焙 | 同一份（第 4.1 節） |
| 不認得的型別 | Godot `MissingNode` 原樣寫回；Bevy 報錯 | Godot |
| 把手 | **Bevy** `bevy_gizmos/src/transform_gizmo.rs`：開始時記住起點（`:192`）、對含軸且最面向鏡頭的平面求交點（`:675`、`:685`）、命中用螢幕距離 35 px、貼齊算在位移量上。**Goxel** `src/gizmos.c`：依鏡頭縮放成螢幕上固定大小。**Godot** `node_3d_editor_viewport.cpp:1808`～`:1865` | Bevy 的算法 |
| 放到地面 | Godot 拖放時射線打碰撞體、讓包圍盒貼住打到的面（`node_3d_editor_viewport.cpp:5528`～），最遠 50 m；貼地往下找 500 m | 射線打碰撞盒。只取朝上的面，因為場景物件只有 yaw、都是立著的 |
| 執行 | Godot 以 `--scene` 開新程序；TrenchBroom 的編譯與 engine profile | 第 5.6 節 |

**偏離 Bevy 的地方**：(1) 種類表不由程式輸出（沒有反射，第 3.2 節）；(2) 不用 `bevy_scene`／Godot 那種「場景＝實體與 Component 的傾印」，場景檔維持每種自己的欄位——這是遊戲已定的格式，不在這張卡改；(3) 沒有遠端連進執行中的遊戲改數值（Bevy 的 BRP）。(3) 能省掉重開遊戲，但需要遊戲開一個協議，第 3 批看完 Play 的實際時間再說（第 12 節 F-S4）。

Goxel 是 GPL-3.0：只看做法，不抄程式。

網頁：[TrenchBroom 手冊](https://trenchbroom.github.io/manual/latest)（Entity Definitions、Compiling Maps、Launching Game Engines）、[Blenvy](https://github.com/kaosat-dev/Blenvy)（`tools/blenvy/README-components.md`）、[Valve FGD](https://developer.valvesoftware.com/wiki/FGD)。

**沒有讀到的**：Valve 的 FGD 頁拒絕自動讀取（403），FGD 的內容依搜尋摘要、TrenchBroom 手冊與本機的 Source SDK 程式；TrenchBroom 對定義檔沒有的 classname 怎麼處理，手冊沒寫。Unreal 沒查。

---

## 8. 範圍

**做**（三批）：第 9 節。會動到的既有檔案：

- 工具線：新的 `tools/scene_editor/`、`tests/scene_editor/`、`config/tools.csv` 加一行；`plugins/imgui_tool_window` 加 `OrbitView`，`voxel_map_editor` 與 `model_viewer` 改用它。
- 遊戲：`SceneKinds.hpp`、`Scene.cpp`、`Fixtures.cpp`、`Doors.cpp`、`Pickups.cpp`、`Targets.cpp`（成員名單移位）、`games/object_fps_pvp/scenes-src/`、`scene-format.zh-Hant.md` 第 3、7 節。第 2 批加 `last_ids`；第 3 批加 `--solo`。

**不碰**：地圖的方塊與 `gyo.voxel_map`；物品、戰利品表、商人的定義；arena 檔（玩家出生點、天空在那裡）；出貨場景的數值；Engine 的公開介面；AssetBuilder。

**先不做**：燈光——遊戲現在沒有燈光這種場景物件，有了之後加進種類表即可。玩家出生點在 arena 檔，不是場景物件（第 12 節 F-S6）。

---

## 9. 分批

模型／檔位（三批相同）：實作者 Opus／high；設計審查 Opus／high；純淨 Code Review 用 Opus／high（工具，不是 Engine 機構）；檢證者 Opus／high。不用小模型。打包與 CSV 之類的定型作業也由實作者做。

行數含測試、文件、工作檔。參考：`item_editor` 程式 2,792 行＋測試 1,445 行；`ui_editor` 5,660＋2,238。

### 第 1 批：搬動、轉向、改數值、存檔（`v8-arch-gyo2-scene-editor`）

做完，使用者就能打開 `kiriyu_extraction_250m`，搬動 8 個寶箱與 2 個撤離點，存檔。三份出貨場景、八種物件都能搬。不含新增與刪除。

| PR | 內容 | 上限 |
|---|---|---|
| 1 | 工作檔、欄位表、場景文件的讀寫與檢查、操作與命令列、出貨的工作檔、`SceneKind::members`、對齊測試 | 2,900 行 |
| 2 | 視窗：地圖、切掉上層、盒子、點選、拖曳、箭頭、貼地、屬性欄、undo；抽 `OrbitView`；打包 | 2,700 行 |

兩個 PR 都超過 2,000 行，已照「資料」與「畫面」拆開。再拆會出現沒有人用的半成品（例如能讀不能寫的命令列）。其中約 1,500 行是每個工具固定要有的（`Main`、檔案存取、CMake、命令列測試、打包），後兩批不再付。

PR 1 合併後就能用命令列搬寶箱；PR 2 是使用者看的版本，**看得到的畫面整套做完才給看**。

### 第 2 批：新增、刪除、複製（`v8-arch-gyo2-scene-editor-add-remove`）

第 5.3 節、第 5.4 節的 id 分配與 `last_ids`、`lists` 與下拉選單、`references`、`object` 型別。上限 2,600 行，一個 PR（操作與畫面要一起才看得出對錯）。

### 第 3 批：在遊戲裡看（`v8-arch-gyo2-scene-editor-play`）

第 5.6 節。上限 900 行，一個 PR。只在 Q3 選 A 時做；選 B 時只做 `--solo`，上限 250 行。

每批各自寫子宣告嗎：不寫。第 2、3 批動工前，主會話對照這份宣告核對當時的場景格式（物件互動、怪物卡可能已改），有變就在這份加修訂。

---

## 10. 判定、測試、突變

「出貨場景」＝工作檔列的三份：`kiriyu_extraction_250m`、`safehouse_team`、`pvp_arena`。

| # | 批 | 判定 | 怎麼確認 |
|---|---|---|---|
| SE-1 | 1 | 出貨場景用工具打開，0 錯誤、0 警告 | 對齊測試 |
| SE-2 | 1 | 對 `kiriyu_extraction_250m`、`safehouse_team`：打開後直接寫出，逐位元組相同；搬一個物件後，和原檔只差一行 | 核心測試（fixture 是出貨檔的複本） |
| SE-3 | 1 | 三份出貨場景寫出後，遊戲 `ParseScene` 收、`SceneDigest` 不變 | 對齊測試 |
| SE-4 | 1 | 種類名與第一層欄位名和遊戲完全相同；必填、選填、範圍和遊戲的行為相同（第 3.4 節 1～5） | 對齊測試 |
| SE-5 | 1 | 有不認得的種類、欄位、外層成員的場景：搬動另一個物件後存檔，這些內容逐位元組保留 | 核心測試 |
| SE-6 | 1 | 第 5.5 節左欄每一項都擋存檔、檔案不變；第 1 批的右欄每一項都只警告、能存 | 核心測試，一項一案 |
| SE-7 | 1 | 沿地面拖：盒子底面在打到的朝上的面上，x、z 是格線的倍數；打到牆的側面時物件停在上一個位置；切掉上層時，切面以上的碰撞盒不算；一次拖曳是一步 undo | 核心測試（小地圖 fixture），不靠視窗 |
| SE-8 | 1 | 視窗的每個改動都經同一個操作：視窗測試裡拖曳的結果和命令列 `place` 的檔案相同 | GUI 測試（無 backend） |
| SE-9 | 1 | 工具不連結遊戲；`FieldTable` 不 include 場景的標頭；工具的程式裡沒有出貨種類的名字 | 前兩項看 CMake 與 include；第三項審查時用 `git grep` 看，不做常設的守衛 |
| SE-10 | 1 | 只選工具、不選 `object_fps_pvp` 也能建置、測試通過；只選遊戲、不選工具也一樣 | L1 的現有組合；沒有這個組合時本機跑一次並附輸出 |
| SE-11 | 1 | `voxel_map_editor`、`model_viewer` 改用共用的 `OrbitView` 後，原有測試不改就通過（只改 include 與 namespace） | 原有測試；指到 `OrbitView` 的既有突變條目跟著改路徑 |
| SE-12 | 2 | 連續「新增、刪除最大的號、再新增」，不會拿到同一個 id；存檔重開後也一樣 | 核心測試、對齊測試（遊戲收 `last_ids`、digest 不變） |
| SE-13 | 2 | `references` 列出出貨場景中用到 `nail_ammo`、`crate_common` 的每一個物件 | 對齊測試，和直接掃 JSON 的結果比 |
| SE-14 | 3 | `--solo <id>` 進到那張圖的單人局；id 不存在時說出名字並結束，結束碼非 0 | 遊戲的 Client 測試 |

**突變**（人手條款，只列這份宣告的承諾；其餘由自動產生）：
(a) 不擋重複 id；(b) 丟掉不認得的欄位；(c) 改值時重寫沒動的數字；(d) 磁碟檔被改過仍覆寫；(e) 拖曳取到側面；(e2) 切掉上層後，藏起來的屋頂仍擋住射線；(f) 拖曳每一格各成一步 undo；(g) `above` 當成 `min`；(h) `ParseScene` 不檢查 `members`；(i) 第 2 批：不看 `last_ids`。

**L1**：Windows、Linux。遊戲的權威邏輯只動到成員名單的位置，`SceneDigest` 由 SE-3 守。

**使用者看的畫面**（交測試卡，一個案例一件事）：

- 第 1 批｜場景編輯器-1：打開正式地圖，找到寶箱 801，拖到另一面牆邊，存檔。看：在屋子裡找不找得到、拖起來順不順、貼地對不對。
- 第 1 批｜場景編輯器-2：把撤離點 602 轉向並改大小，復原、重做。看：屬性欄好不好用。
- 第 2 批｜場景編輯器-3：新增一個寶箱、選戰利品表、複製兩個。
- 第 3 批｜場景編輯器-4：按 Play，走到剛才搬的寶箱旁邊。

CI 做不到的原因：手感與畫面要人判斷。

---

## 11. 停止條件與先後

停下回報主會話：

1. PR 的行數超過第 9 節上限的 1.2 倍。
2. 出貨的八種裡，有任何一種的位置、朝向、盒子不能用 `place`／`box` 表達，要在工具裡為它寫特例。
3. 對齊測試要讓遊戲增加 `SceneKind::members` 以外的公開內容。
4. 要改 Engine 的公開介面。
5. SE-2 做不到逐位元組相同（表示 `json` 的 `Writer` 保不住原文）。
6. 正式地圖開圖超過 5 秒，或拖曳時低於 30 FPS（在使用者的 Mac 上，Release），而且原因不在工具自己的程式。

時間盒：不填（實作）。

**和進行中的卡**：

| 卡 | 碰到什麼 | 怎麼處理 |
|---|---|---|
| 怪物本體 `claude/pvp-monster-body-client` | 加 `monsters` 種類、改 `pvp_arena.json` | 誰後合併，誰在工作檔加 `monsters`（號段 701）。對齊測試會指出來 |
| 物件互動第 2 批 `claude/pvp-object-interaction-1f4db8` | 寶箱加選填 `name`，改 `ReadChest` 的成員名單 | 同上；和 `members` 的移位會改到同一行 |
| 物件互動第 4 批（未動工） | 物件外層加 `on`、遊戲拒收不認得的外層成員 | 工具原樣保留（SE-5）；編輯在 F-S2。若它也拒收頂層成員，要認得 `last_ids` |
| 天空 `claude/pvp-map-sky-aa6cd6` | 只改 arena 檔 | 不碰 |

**改變別張卡的做法**：這張卡的 PR 1 合併後，加場景種類或欄位的卡要同時改工作檔。寫進 `scene-format.zh-Hant.md` 第 7 節，主會話通知進行中的卡。

---

## 12. 待開卡清單

| # | 項目 | 觸發 |
|---|---|---|
| F-S1 | 欄位表搬成工具共用（取代 F-3） | 第二種遊戲資料要用欄位表編輯，開那張卡時 |
| F-S2 | 編輯物件之間的綁定（`on`：從開關拉線到門）、刪除前列出引用者 | 物件互動第 4 批合併，且 `v8-arch-gyo2-scene-editor-add-remove` 合併 |
| F-S3 | 用模型顯示物件 | 第一個有模型的場景種類合併 |
| F-S4 | 不重開遊戲就看到改動 | `v8-arch-gyo2-scene-editor-play` 合併，且使用者說重開太慢 |
| F-S5 | 改走中間文件＋AssetBuilder | 場景需要烘焙出來的資料，開那張卡時 |
| F-S6 | 編輯 arena 檔的玩家出生點 | `v8-arch-gyo2-scene-editor-add-remove` 合併後，問使用者 |
| F-7(b) | 物品編輯器刪除前先列場景的引用 | AB-adopt（物品編輯器接上遊戲）合併，且 `v8-arch-gyo2-scene-editor-add-remove` 合併 |

**〈後續小事〉裡碰到的列**（`rebuild-batch-plan.zh-Hant.md`，分支 `claude/handoff-1224` 2026-12-26 的內容）：

| 列 | 判 |
|---|---|
| shell #497 的待開卡（`CallCommandLine` 合一等 5 項） | 不併，等骨架卡；這張卡會多一份 `Command()`，要加進那張卡的清單 |
| #511 四件的 (3)「每個工具各包一份 `FileAccess`」 | 不併，同上 |
| #526 的 (4) 工具共用庫（`History`、`FileAccess`） | 不併，同上；多一份 `History` |
| #526 的 (10) 測試入口要能注入 ImGui 輸入 | 不併；SE-8 用現有的視窗測試做法，經操作驗證 |
| 工具 T2（#490）審查留下的 5 件 | 無關（方塊編輯） |
| Engine `ContentPath` 取資料夾底下的一段 | 無關（這個工具不用內容路徑） |

---

## 13. 要使用者決定的題

### Q1　種類與欄位的清單由誰寫

- **哪張卡、什麼時候**：場景編輯器，動工之前。
- **現在會怎樣**：遊戲有 8 種場景物件，每種能填哪些欄位只寫在遊戲的 C++ 裡，編輯器看不到。
- **為什麼要定**：之前工具的規矩是「工具自己內建這份知識」。但場景物件一直在加，例如怪物生成點快要合併。照舊規矩，每加一種都要改編輯器、重新建置。
- **選項**：
  - A 遊戲這邊放一份 JSON 清單，編輯器照它畫欄位。加怪物生成點＝加一段 JSON，編輯器不動。代價：C++ 和清單是兩份，靠測試比對，忘了改 CI 會擋。
  - B 遊戲的程式輸出這份清單。代價：遊戲沒有反射，得先在 C++ 另寫一張表，再多一個輸出步驟。
  - C 編輯器內建（舊規矩）。代價：每加一種就改編輯器；第二個遊戲不能用。
- **建議 A**：種類歸遊戲，就由遊戲的人寫；Hammer 與 TrenchBroom 的 FGD 是同樣的分工。
- **在哪**：第 3 節、第 4.3 節。

### Q2　編輯器直接改遊戲的場景檔，還是先存自己的檔再轉

- **哪張卡、什麼時候**：同上。
- **現在會怎樣**：場景檔 `scenes/*.json` 是手寫的，遊戲直接讀。
- **為什麼要定**：物品編輯器那次你定「自己做一個中間文檔，匯入交給 AssetsBuilder」。場景編輯器照做或不照做，要你點頭。
- **選項**：
  - A 直接讀寫場景檔。搬一個寶箱＝存檔，git 差一行；其他卡照樣可以手改。代價：和物品編輯器的做法不同；以後場景要烘焙資料時得再改。
  - B 存中間檔，由 AssetBuilder 轉。代價：每次多一步轉換、兩份內容幾乎相同的檔；手改場景檔會被蓋掉，進行中的卡都要改寫法。
- **建議 A**：中間檔的好處是「一份轉多份」「路徑換成 id」「烘焙」，場景三樣都沒有。
- **在哪**：第 4.1 節。

### Q3　改完之後，在遊戲裡看要做到多方便

- **哪張卡、什麼時候**：場景編輯器第 3 批，最後做；現在定，是為了知道要不要排。
- **現在會怎樣**：搬完寶箱，要跑一次內容目標、開遊戲、進單人、把地圖一張一張按到正式地圖、開始。
- **為什麼要定**：這要改到遊戲（多一個啟動參數），不只是工具。
- **選項**：
  - A 編輯器有 Play 按鈕，按下去直接開到這張圖。代價：約 900 行；每台電腦第一次要設定遊戲在哪。
  - B 只給遊戲加啟動參數，自己在終端機打。約 250 行。
  - C 不做，照現在。
- **建議 A**：擺東西要來回看很多次，每次省的步驟會累積。
- **在哪**：第 5.6 節。

### Q4　第 1 批先做到哪裡

- **哪張卡、什麼時候**：場景編輯器第 1 批。
- **現在會怎樣**：正式地圖有 8 個寶箱、2 個撤離點，位置還沒調過。
- **為什麼要定**：決定你第一次拿到的編輯器能做什麼。
- **選項**：
  - A 先能搬、轉、改數值、存檔；新增和刪除在第 2 批。代價：第 1 批還不能多放一個寶箱（要手寫一行，再用編輯器搬到位）。
  - B 第 1 批就含新增、刪除、複製。代價：多約 2,000 行，還要改遊戲的場景格式（記住刪掉的編號），你會晚一批才看到畫面。
- **建議 A**：先確認拖曳的手感，手感不對時要改的東西比較少。
- **在哪**：第 9 節。

---

## 14. 卡片判（可推翻）

1. 工具名 `scene_editor`，產品名 GYO Scene Editor，三平台打包（照工具宣告 Q3-A）。
2. 工作檔放 `games/object_fps_pvp/scenes-src/`，照 `maps-src/`。
3. 格線預設 0.05 m、15°，寫在工作檔。
4. 只取朝上的面；場景物件不傾斜。
5. id 不能改；刪掉的最大號記在場景檔的 `last_ids`。
6. 不認得的種類可以刪、不能搬。
7. 指到不存在的 id 是警告，不擋存檔。
8. F-3 不另做通用編輯器；F-7 分兩半。
9. 只抽 `OrbitView`，其餘等骨架卡。
10. 第 2、3 批不另寫子宣告，動工前對照修訂。
11. `pvp_arena.json` 不預先重排。
12. 操作的按鍵（第 5.2 節）。

---

## 15. 自查

- 判定 SE-1～SE-14 的對象都在第 8 節的「做」裡；沒有判定依賴不碰的檔。SE-1、SE-6 的「清單沒有的 id」警告是第 2 批的，第 1 批不判。
- 三份出貨場景、七張出貨地圖的數目與數值是 2026-12-26 在 `7d816b702` 上數的。
- SE-1 的「0 警告」先用腳本算過：三份出貨場景沒有浮空、埋進牆、互相重疊的盒子（拾取物用 0.3 m 的盒子算）。
- 推定、未確認：Client 直接讀來源資料夾（第 5.6 節）；正式地圖在編輯器裡的開圖時間（停止條件 6 的數字是目標，不是量測）；行數上限是照兩個既有工具估的。
