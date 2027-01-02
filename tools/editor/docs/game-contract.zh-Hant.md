<!-- spec -->
# 工具和遊戲之間的檔案（資料契約，version 1）

工具（`gyo_editor`）不連結遊戲。它要知道的、要請遊戲做的，都經過這裡的檔案。

```text
遊戲 ──說明檔──────→ 工具    有哪些東西能擺、每一種有哪些欄位
工具 ──問的檔──────→ 遊戲    這份還沒存的場景，讀得進去嗎
遊戲 ──答的檔──────→ 工具    哪幾個東西有什麼錯
工具 ──試玩的要求──→ 遊戲    從這張圖的這裡開始
遊戲 ──試玩的回答──→ 工具    開始了，站在哪裡
```

出處：[tools-level-objects-declaration.zh-Hant.md](../../../docs/architecture/target/v2/tools-level-objects-declaration.zh-Hant.md) 第 3～6 節。
範例檔：`tests/editor/contract/`。`cases.json` 列出每一份讀不讀得進、為什麼；工具與遊戲的測試用同一組。`links.json` 是工具接出來的線（場景檔的 `state` 與 `on`），`routes.json` 是工具會寫出來的怪物出現點，每一種畫法與勾法各一個：工具的測試查它寫得出這些，遊戲的測試查遊戲都收。

## 1. 每一種檔都一樣的規則

- UTF-8 的 JSON 物件，有 `schema`（哪一種）與 `version`（1）。兩者有一個不對就不讀。
- **不認得的成員略過**，所以加選填成員不必換版本。認得的成員型別寫錯，整份不讀。改已有成員的意思或型別，才把 `version` 加一。
- 內容檔的路徑（`path`、`index`、`maps`…）相對於內容根，用 `/`，不能有 `..`，不能是絕對路徑。
- `file`、`content`（問的檔裡）、`answer` 是這台電腦的絕對路徑。
- 長度是公尺，角度是弧度，繞 +Y 轉，0 朝 +Z。顏色是 `[r, g, b]`，各 0～1。
- **給人看的字**是 `{"ja": …, "en": …}`。寫的人兩種都要寫；讀的人遇到缺一種時顯示另一種，兩種都沒有就不讀。

## 2. 說明檔 `gyo.game_description`

放在 `<專案資料夾>/editor/description.json`。有這個檔的資料夾，就是工具打得開的遊戲。
由遊戲的程式寫，不手改：

```text
gyo_<product>-inspect describe <寫到哪個檔>
```

那個檔的資料夾還不存在時，由它建立。結束碼：0＝寫好了；1＝寫不出去，原因在 stderr；2＝參數不對。它不讀內容，所以說明檔裡沒有要讀內容才知道的值。

| 成員 | 意思 |
|---|---|
| `product`、`title` | 產品的代號（找 `bake.json` 用，所以是一個資料夾名，不能有 `/`）、畫面上的名字 |
| `content` | 內容根，相對於**專案資料夾**，可以有 `..` |
| `maps` | 地圖清單的檔 |
| `player` | 人的大小寫在哪：`file` 是檔，`height`、`radius` 是成員，用 `.` 走進裡面 |
| `lists` | 欄位能指到的東西，名字 → 清單（第 2.1 節）；沒有 `reference` 時是 `{}` |
| `placeable` | 能擺進地圖的每一種（第 2.2 節），名字不能重複 |
| `assets` | 選填：有哪幾種原始素材（第 2.4 節）。沒有時，工具不能匯入素材 |
| `new_map` | 選填：一張新地圖要寫哪些檔（第 2.5 節）。沒有時，工具不能開新地圖 |

`maps` 那個檔有一個陣列 `arenas`，每一筆是一個檔名（相對於 `maps` 所在的資料夾）。那個檔是一張圖，工具讀它的 `id`、`map`（catalog 裡 `voxel_map` 的 id）、`width` 與 `depth`（公尺）、`spawns`（出生點，每一筆有 `position` 與 `yaw`），還有選填的 `scene`（場景檔的 `path`）、`floor`（地面的高度；沒有時，地面是地圖自己的方塊）。這是遊戲本來的內容格式。工具只寫說明檔列出來的成員：地圖是一種資料時（`records` 裡 `files.index` 就是 `maps` 那個檔的那一種，見 [data-contract.zh-Hant.md](data-contract.zh-Hant.md) 第 1 節），作者改得了它的 `fields`；其他成員照原樣留著。沒有那一種時，工具只讀不寫。

### 2.1 清單

每一張都有 `label`。東西從哪裡來，二選一，不能兩個都寫：

- **一份清單檔**：`index` 是檔，`member` 是裡面的陣列，陣列的每一筆是一個檔名（相對於 `index` 所在的資料夾），那個檔的 `id` 成員是代號。
- **catalog 的一種**：`catalog_type`，catalog 裡這個 `type` 的每一筆的 `id`。選填的 `asset_kind` 再縮小：一個以上原始素材的種類（第 2.4 節的 `name`），只列路徑與 `id` 都照其中一種寫的。它是附加的條件，單獨寫、沒有 `catalog_type` 是錯；名字不在 `assets.kinds` 裡，或那一種放的（`holds`）登記起來不是這個 `type`（`sound` 是 `sound`，`model` 與 `clips` 是 `model`），也是錯。不認得 `asset_kind` 的舊工具會略過它，列出全部。

### 2.2 能擺的一種

| 成員 | 意思 |
|---|---|
| `kind` | 場景檔的 `set` |
| `label` | 名字 |
| `icon` | 選填：畫哪一個圖示，字串。工具有的在 `tools/editor/foundation/gui/include/editor/foundation/gui/Icons.hpp` 的 `kIcons`，能擺的東西用 `chest`、`door`、`switch`、`condition`、`monster`、`pickup`、`extract`、`spawn`、`prop`、`target`、`merchant`、`stash`、`deploy`、`quest_board`。沒寫，或寫了工具沒有的名字，畫成一個方塊，不是錯 |
| `first_id` | 編號從哪裡起，1～99,999（場景檔的編號範圍） |
| `at`、`yaw` | 位置與方向是哪一個欄位 |
| `box` | 3D 裡的盒子。`size`：一個 `size` 欄位的名字、三個 `number` 欄位的名字（寬、高、深），或固定的三個大於 0 的數。`pivot`：位置落在盒子的哪裡，三個 0～1。`color`：一個欄位的名字，或固定的顏色 |
| `against_wall` | 靠近牆時，背面（−Z）轉向牆 |
| `fields` | `data` 的每一個成員，照屬性欄要顯示的順序。沒有列出的成員，遊戲不收 |
| `events` | 選填：這一種會發生的事，每一筆有 `name`（場景檔 `on` 的鍵；不含 `.`、`[`、`]`，同一種裡不重複，`actions` 也一樣）與 `label`。沒寫＝沒有 |
| `actions` | 選填：這一種會做的動作，每一筆有 `name`（`on` 裡的 `action`）與 `label`；`used_only` 是 `true` 時，只能接在 `used` 上，而且一個 `used` 至多一個。沒寫＝沒有。第一個是 `on` 沒寫 `used` 時做的 |
| `state` | 選填，只寫 `true`：這一種有「開和關」，場景檔的物件可以用 `state` 和另一個有開和關的物件共用同一個狀態。`events` 的頭兩個（不算 `used`）是變開、變關；`actions` 的頭三個是切換、開、關，順序固定。沒寫＝沒有 |
| `starts` | 選填：`fields` 裡一個是非欄位的名稱，寫的是一開始是開還是關。這一欄沒寫時，和共用狀態的那一個相同；沒有共用時是關。工具只用它來顯示，不替作者改值。沒寫這個成員＝工具不知道是哪一欄，照一般欄位顯示 |
| `route` | 選填：這一種有一條可以在地圖上畫的路線，見下面。沒寫＝沒有 |

`route` 的成員都是路：從這一種的欄位開始，用 `.` 走，走法同 `data-contract` 第 2.2 節的 `when`。走不到時（例：那個東西沒有這個欄位），那個東西沒有這一項。

| 成員 | 意思 |
|---|---|
| `points` | 路線的點，一個 `list`；每一個是 `group`，裡面的 `position` 是那一點的位置。起點是這個東西自己的 `at`，不在裡面 |
| `loop`、`loop_value` | 一個 `choice`，和它的哪一個值表示最後一點接回起點；別的值是原路折返 |
| `on` | 一個 `boolean`：沒開時路線留著，但不走。在地圖上開始畫線時，工具把它一起打開（寫成 `true`） |
| `radius` | 一個 `number`：開著而沒有路線時，在起點周圍多遠內走動 |

### 2.3 欄位

共同的成員：`name`、`type`、`label`；選填 `help`（一句說明）、`unit`、`optional`（檔裡可以沒有）、`initial`（新放一個時填的值，要在自己的範圍內）。

| `type` | 檔裡是 | 自己的成員 |
|---|---|---|
| `number` | 數 | `min`、`max`（含）、`above`（不含）、`nonzero` |
| `integer` | 整數，**不寫小數點**：`150.0` 遊戲不收 | 同上 |
| `angle` | 弧度；畫面上是度 | 同上 |
| `boolean` | `true`／`false` | `unwritten`：選填，檔裡沒寫這一欄時等於 `true` 還是 `false`；只和 `optional` 一起出現。沒有時，沒寫就是沒寫 |
| `text` | 字串 | `min_bytes`、`max_bytes` |
| `id` | 字串，只有 a～z、0～9、`_`，至少一個字 | `max_bytes` |
| `choice` | 字串 | `choices`：`[{"value", "label"}]` |
| `position` | 三個數 | |
| `size` | 三個大於 0 的數 | |
| `color` | 三個 0～1 的數 | |
| `reference` | 清單裡一筆的代號 | `list` |
| `group` | 物件 | `fields`（同一套，再一層） |
| `raw` | 任何值；工具顯示原文、不改裡面 | |

- `number` 與 `angle` 可以多寫 `step`：一格多少，大於 0。有寫的欄位在屬性欄是左右兩個按鈕，不能打字也不能拖曳：按一下到那個方向的下一個倍數，按住連續動。`angle` 的是弧度，要能剛好分完一圈；沒有 `min`、`max`、`above` 時走完一圈接回 0，畫面上是 0 到 360 度，檔裡寫 −π 到 π。檔裡已經有的其他值照原樣，工具不改也不提醒；資料的表格裡照舊可以打字。
- 新放一個時：有 `initial` 就填它；`reference` 沒有 `initial`，填清單的第一筆；`position` 是放的地方；`optional` 的不寫。
- 必填而工具填不出來的（沒有 `initial` 的 `raw`），那一種**不能從盤子放新的**，只能複製已經有的。現在只有拾取物，它的 `content` 是物品或掉落表二選一。
- 不認得的 `type` 當成 `raw`。所以遊戲加了新型別，舊的工具照樣打得開；只有 `at`、`yaw`、`box` 指到的欄位，一定要是上表的型別。
- 跨欄位的規則不寫在這裡，只有遊戲知道，由 `check` 說。

### 2.4 原始素材：`assets`

`{"kinds": [...]}`，一筆說一種素材：檔放哪裡、登記成什麼。素材不寫「給誰用」。

| 成員 | 意思 |
|---|---|
| `name`、`label` | 種類的名字（不能重複）、給人看的名字 |
| `help` | 選填：寫在那一種每個素材旁邊的一句，例「遊戲還不播」 |
| `holds` | `model`（模型）、`clips`（只有骨架與動作）、`sound`（聲音）。**別的值：工具略過那一種**，之後加的種類（例：字型、介面的圖片）舊工具照樣打得開 |
| `owner` | 選填：好幾個檔合成一套時，那一套叫什麼，例「武器」。沒寫就是不分套 |
| `path`、`id` | 檔放哪裡、登記成什麼，都是樣板 |
| `new` | 選填，`false`：只能看和換，不能匯入新的 |
| `private` | 選填，`true`：不能放進公開的 repo。能匯入新的 `clips` 一定要寫，沒寫就整份不收 |
| `pictures` | 選填：模型的貼圖，`path` 與 `id` |
| `unscaled`、`bones`、`front` | 選填，`true`，`model` 用：節點的縮放都要是 1（差 0.0001 以內算 1）；要有骨頭；有正面（+Z），工具用箭頭標出來 |
| `ground_metres` | 選填，`model` 用：最低點離 0 多遠以內。超過只提醒；沒寫就不看 |
| `nodes` | 選填，`model` 用：應該要有的節點，`[{"name", "without"}]`。`without` 是少了會怎樣的一句，只提醒 |
| `moves` | 選填，`clips` 用：播在哪幾種模型上，全部一起播 |
| `markers` | 選填，`clips` 用：片段的記號（`gyo.anim_events`），一套一個檔。`path`、`id`、`events` |
| `sounds` | 選填，要先有 `markers`：哪一刻放哪個聲音（`gyo.event_sounds`），一套一個檔。`path`、`id`；`groups` 是音量的組；`events` 是不在片段上的時刻，例：開槍；`from` 見下。能選的聲音，是 `kinds` 裡第一個 `holds` 是 `sound` 的種類：音樂、環境音這些別的種類寫在它後面 |

- 樣板裡：`{owner}` 是那一套的名字，在路徑裡第一次出現時是一整個資料夾名，之後都要相同；`{file}` 是檔名，在路徑的最後；`{name}` 是代號裡分辨同一種的那一段。有 `owner` 的，每個路徑都要有 `{owner}`；沒有的，路徑和代號都不能有。一套一個檔的（`markers`、`sounds`），代號只能用 `{owner}`。
- 一個現有的檔，路徑與代號都合樣板才算那一種。貼圖（`pictures`）只看路徑，代號的樣板只用在新的圖。`.json` 是資料，在同一個資料夾裡也不算模型、動作、貼圖或聲音。`{file}` 與 `{name}` 各自比，不必對應。
- `moves`、`markers`、`sounds` 只有 `clips` 能寫。
- 貼圖的位置由模型的檔決定：FBX 裡寫的相對路徑，從 `path` 算過去，要剛好是 `pictures` 的樣板寫的位置。所以兩個樣板的資料夾要對得上，例 `x/models/{file}` 與 `x/textures/{file}`，FBX 裡寫 `../textures/skin.png`。
- 沒寫 `owner` 的 `model`，所有的模型共用一個貼圖資料夾：同名的圖內容相同就共用一份，內容不同就不能匯入。
- `events` 的一筆：`event`（檔裡寫的字，不能重複）、`label`、選填的 `help`，和選填的 `once`（一個片段裡最多一次）。`sounds` 的 `events` 另有選填的 `at`：遊戲的檔在哪個成員底下寫到某段動作，那個時刻就列在那段動作上，例 `"Shoot"`；沒寫就每一段都列。
- `from`：遊戲從哪個檔找到記號與配的聲音。`path` 是那個檔，`markers`、`sounds` 是它的哪兩個成員寫著代號。三個檔要一起寫進遊戲（`data-contract` 第 4 節）。
- 登記的 `type`：模型與動作 `model`，貼圖 `image`，聲音 `sound`，記號與配的聲音 `text`。`type` 不對的不算那一種。

**誰做的**：內容資料夾的 `LICENSES/sources.json`，由工具寫。不登記，遊戲不讀，沒有也可以。

```json
{
  "schema": "gyo.asset_credits",
  "version": 1,
  "assets": [
    { "id": "example.audio.step", "made_by": "Mika" },
    { "id": "example.audio.rain", "made_by": "Aki", "license": "CC0", "from": "https://example.com/rain" }
  ]
}
```

- `id` 是素材的代號，照代號排，不能重複；`made_by` 一定要寫。
- `license`（授權）與 `from`（網址）要嘛都寫，要嘛都不寫。都不寫：`made_by` 那個人自己做的。

### 2.5 一張新地圖：`new_map`

```json
"new_map": {
  "files": [
    { "path": "maps/{id}.json", "register": {"type": "text", "id": "example.arena.{id}"},
      "index": {"file": "maps/arenas.json", "member": "arenas"},
      "content": {"version": 5, "id": "{id}", "width": "{width}", "depth": "{depth}", "map": "example.map.{id}", "spawns": "{spawns}"} }
  ],
  "terrain": { "map": "example.map.{id}", "region": "example.map.{id}.{file}", "folder": "maps/{id}", "source": "maps-src/{id}", "cell": 0.5 }
}
```

- `files`：要寫的檔，照寫的順序，被指到的在前。`register` 是它在 catalog 的登記。`index` 選填：它的檔名加在哪張清單的最後面；`path` 要在那張清單的資料夾裡。**其中一個 `index` 就是 `maps` 那個檔**：不在那裡面的，工具當作還沒有這張地圖。
- `content` 是檔的內容。字串裡的 `{id}`、`{name}` 換成代號與名字，換進去的字不再換。整個字串就是 `"{width}"`、`"{depth}"`、`"{spawns}"` 時，換成數字（公尺）與一串出生點 `{"position": [x, y, z], "yaw"}`。
- `terrain`：`map` 是烘好的地形的登記 id；`region` 是其中一塊的，`{file}` 是那一塊的檔名（不含 `.json`，帶內容的 hash），換了內容就是另一個 id。`folder` 放烘好的，`source` 放烘之前的，`cell` 是一格幾公尺。
- 路徑與登記 id 都要有 `{id}`，`region` 還要有 `{file}`。少了就整份說明檔不收：第二張地圖會蓋掉第一張。

## 3. 只檢查

```text
gyo_<product>-inspect check <問的檔> <答的檔>
```

**問** `gyo.check_request`：`content` 是內容根；`replace` 是一串 `{"path", "file"}`：讀 `path` 時，改讀 `file`，照位元組讀（模型是二進位的檔；只有開頭的 UTF-8 BOM 會拿掉）；`file` 的檔名沒有意義。收哪些檔、沒有人提到的檔怎麼辦，見 `data-contract` 第 4 節。

**答** `gyo.check_answer`：

| 成員 | 意思 |
|---|---|
| `checked` | `replace` 裡真的讀到底、檢查過的 `path`。前面的檔壞了、輪不到的不在裡面 |
| `unread` | 選填：因為別的檔壞了，沒有查完的檔或物件（`data-contract` 第 4 節） |
| `unlisted` | 選填：`replace` 裡種類認得、但沒有任何總清單或地圖提到的 `path`，和遊戲在這裡從來不讀的素材的檔。沒有查，也不在 `checked` 裡 |
| `problems[].path` | 選填：哪個檔。場景的錯一定寫；其他檔的錯，認得出是哪個檔才寫，只認得出資料夾時寫資料夾。沒有時工具直接顯示 `detail` |
| `problems[].object` | 選填：場景裡那個東西的編號 |
| `problems[].member` | 選填：哪一欄。`group` 裡面用 `.`，例 `respawn.seconds`。可以是說明檔沒有的名字：遊戲說「不收這個成員」時，指的就是它 |
| `problems[].message` | 選填：給作者看的一句。沒有時由工具說一句通用的 |
| `problems[].detail` | 遊戲原本的英文訊息，不含檔名 |
| `warnings` | 選填：遊戲照樣讀得進、但結果大概不是作者要的，例：路線有一段走不到。每一筆的成員和 `problems` 相同，一個物件可以有好幾筆。路線的提醒指到那一段的終點：`route.points[N].at` 是走到那一點的那一段，`route.at_end` 是繞圈時從最後一點回到起點的那一段。不擋存檔。沒有提醒時不寫；有任何一個檔讀不進時也沒有，因為要整份內容讀得進才查得到 |

- 列出**每一個**讀不進的物件，但一個物件最多一條：讀到它的第一個錯就換下一個。修好之後再檢查，才看得到它的下一個錯。
- 物件之間的檢查（例：傳送門通往的房間在不在），要等場景的每個物件都讀得進才做，一次只說第一個。
- 場景檔本身壞了（不是 JSON、`version` 不對）也算檢查過：`checked` 裡有它，`problems` 有一條沒有 `object` 的。

結束碼：0＝檢查跑完了，有沒有問題看答的檔；1＝沒跑成，不寫答的檔，原因在 stderr；2＝參數或問的檔不對。

工具的用法：`checked` 有這個檔、`problems` 沒有它的錯，才寫進遊戲讀的那一份。`unread`、`unlisted` 裡的，和三處都沒有的，留成草稿。例外：素材的檔在 `unlisted` 時照樣寫入（`data-contract` 第 4 節）。

## 4. 從某處開始玩

```text
gyo_<product> --play <要求的檔>
```

**要求** `gyo.play_request`：`map` 是地圖的 `id`；`at` 是腳底的位置；`yaw` 是朝向；`answer` 是回答寫到哪裡；`time_left` 選填，是人可以動的那一刻，時限還剩幾秒（載入不算），要大於 0，不寫就是整個時限。

- 時限有多長由遊戲定，`time_left` 比它長時從頭開始。這張圖平常沒有時限時，由遊戲選一套有時限的規則來玩，選不到就是結束碼 1。例：Object_FPS_PVP 用 `stages.json` 裡第一個有時限的，其他規則也跟著它。
- 只有時間往前移：怪物和道具都和剛開局一樣。只影響這一次進遊戲，之後換到別的地圖不帶過去。結算如果寫玩了多久，可以把跳過的時間算進去。
- 還不認得 `time_left` 的遊戲會略過它，從頭開始；回答裡看不出來。

**回答** `gyo.play_answer`，開始玩的那一刻寫：`expedition` 是用了哪一條遠征；`at` 是真正站的位置；`moved` 是 `true` 時，要求的地方站不下，改在出生點。

- 站不下是指和牆、地面或場景裡擋人的物件（門、寶箱）重疊、在 `floor` 以下，或在地圖範圍外。怪物站在那裡不算。浮在空中算站得下：人會掉下去，`moved` 是 `false`。
- 沒有 `floor` 的地圖看 `kill_height`。所以那種地圖上，站在地形下面、還沒低於 `kill_height` 的地方，`moved` 仍是 `false`，人會掉下去。
- `at` 是遊戲用的 float 轉出來的，不要和要求的值逐位比；有沒有換位置看 `moved`。

結束碼：
- 0＝正常關掉。載入途中就關掉視窗，或在載入畫面按「中止」，也是 0，這時沒有回答；工具不當成錯誤。
- 1＝沒開起來：內容或地圖讀不進、沒有遠征用到這張 `map`、寫了 `time_left` 但沒有一套規則有時限，或回答寫不進去。不寫回答，原因在 stderr。
- 2＝要求的檔不對（格式）。不寫回答。

工具在啟動之前先刪掉舊的回答，免得把上一次的當成這一次的。

## 5. 遊戲的程式在哪裡

建置時寫的 `<建置目錄>/content/<product>/bake.json`（version 1，[asset.zh-Hant.md](../../../docs/architecture/target/v2/asset.zh-Hant.md) 第 10 節）多一個選填的成員：

```json
{"programs": {"main": "/…/gyo_object_fps_pvp", "inspect": "/…/gyo_object_fps_pvp-inspect"}}
```

名字是遊戲登記執行檔時的 role。工具用 `inspect` 跑第 2、3 節，用 `main` 跑第 4 節，用 `command` 在試玩前更新內容。沒有 `programs` 的 `bake.json` 當成那個遊戲還沒建置。路徑可以是相對的，從這份 `bake.json` 所在的資料夾算；沒有 `command` 就不更新內容，直接試玩。
