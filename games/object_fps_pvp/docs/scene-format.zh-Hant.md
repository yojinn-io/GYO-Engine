# Scene 檔的格式（資料契約，version 1）

Scene 檔是 arena 的「裝修」：門之類放在地圖上的東西。地圖（`map`）是毛坯房的牆，scene 是擺在裡面的物件。
Game 只讀這個檔；之後的 scene 編輯工具只寫這個檔，兩邊只經這個格式交接（AGENTS §1.7）。Game 沒有工具也能跑：手寫的 JSON 就能玩。

出處：`v8-arch-gyo2-interact-door` 宣告第 5 節（`docs/architecture/target/v2/interact-door-declaration.zh-Hant.md`）；物件照地圖放、不看模式：`v8-arch-gyo2-map-is-map` 宣告第 3 節（`docs/architecture/target/v2/map-is-map-declaration.zh-Hant.md`）。
讀的程式：`games/object_fps_pvp/src/world/Scene.cpp`（`ParseScene`）。

## 1. 位置

- `assets/object_fps_pvp/scenes/<名字>.json`。
- 由 arena 檔（`maps/*.json`，version 5）的選填欄位 `scene` 引用：相對 content 根的路徑，例 `"scene": "scenes/pvp_arena.json"`。
- arena 沒有 `scene` 欄＝沒有裝修。

## 2. 格式

```json
{
  "version": 1,
  "id": "pvp_arena",
  "objects": [
    { "id": 1, "set": "doors", "data": { "...": "那一種物件自己的欄位" } }
  ]
}
```

| 欄位 | 意思 | 讀取失敗 |
|---|---|---|
| `version` | 1 | 不是 1 |
| `id` | scene 的名字，1～64 bytes | 缺、空、超過 64 |
| `objects` | 物件的陣列，照檔內順序放進 World | 不是陣列 |
| `objects[].id` | 物件的**穩定身分**：正整數 1～99 999，scene 內唯一 | 0、超過範圍、和另一個物件相同 |
| `objects[].set` | 物件的種類（scene 的種類 `SceneKind` 的名字：`doors`、`targets`、`pickups`、`merchants`、`stash`、`deploy`、`extracts`、`chests`、`monsters`、`portal_shells`、`portal_rooms`、`switches`、`areas`、`sounds`、`sound_areas`、`props`）。欄位名沿用 `set`，意思是「物件的種類」（map-is-map 宣告 3.2：改名要重寫出貨 scene 與測試，卡片判不改） | 遊戲沒有這一種 |
| `objects[].data` | 那一種物件自己的資料（物件），由種類的 `readScene` 解析 | 不是物件、或種類的 reader 說的 |
| `objects[].on` | 選填：這個物件發生什麼事時，要哪些物件做什麼（第 3.1 節） | 第 3.1 節 |
| `objects[].state` | 選填：和哪個物件共用同一個「開或關」（第 3.2 節） | 第 3.2 節 |

- 物件的最外層只收這五個成員，多的讀取失敗（例 `an object takes no 'On'`）。

- 錯誤訊息寫出是第幾個物件、它的 `id`、哪一欄：例 `object 2 (id 7): kind 'doors': width is not positive`。
- 每個物件都讀完之後，再把整份檔檢查一次（`LinkScene`；種類的 `link`）：只看一個物件看不出來的事，例如指到的另一個物件在不在。錯誤的寫法相同。
- scene 讀不到、解析失敗或這次檢查不通過，引用它的 arena 讀取失敗（整份內容不載入）。

## 3. 物件的 `id`

- 物件的 `EntityId`＝`3 100 000`＋`id`（`world::SceneEntity`）。兩端讀同一份 scene，所以兩端同號；物件不經網路生成，每一端在第一幀前自己放。
- **刪掉的 `id` 不再重用**（像資料庫的 id）：一個 `id` 一直指同一個物件。由寫檔的人（之後是工具）負責，reader 只查唯一。
- **手寫期間的分配約定**（只是寫檔的人之間的約定；格式不規定，reader 也不檢查）：
  - 門（`doors`）從 1 起。
  - 靶子（`targets`，頭頂 UI 卡 #372）從 101 起。
  - 擺放點（`pickups`，I2 宣告 `inventory-i2-declaration.zh-Hant.md` 第 4.1 節）從 201 起。`content` 寫一件固定的物品，或 `{ "table": "<戰利品表的 id>" }`（`loot/`，格式見 `include/object_fps_pvp/world/Loot.hpp`）：每次重生重擲，表最多只能給 1 件；擲到空就等下一次重生。
  - 安全屋的商人（`merchants`）從 301 起、倉庫箱（`stash`）從 401 起、出發口（`deploy`）從 501 起（安全屋第一期宣告 S1-J4）。
  - 撤離點（`extracts`）從 601 起（撤離與回程宣告）。
  - 怪物的生成點（`monsters`）從 701 起（怪物本體宣告第 3.4 節）。
  - 寶箱（`chests`）從 801 起（寶箱與戰利品表宣告；701 起是怪物）。
  - 傳送門的外殼（`portal_shells`）從 901 起、房間（`portal_rooms`）從 951 起（傳送門宣告第 6.1 節）。
  - 開關（`switches`）從 1001 起（場景綁定宣告）。
  - 區域（`areas`）從 1101 起（Boss 宣告第 6.1 節）。
  - 聲音（`sounds`）從 1201 起（定點的聲音宣告）。
  - 聲音的區域（`sound_areas`）從 1301 起（同上）。
  - 擺設（`props`）從 2001 起：可能有幾千個，所以放在其他種類的後面（擺設宣告第 3.1 節）。
  - 之後由工具負責分配。
- **`last_ids`**：檔案頂層的選填成員，例 `"last_ids": { "chests": 809 }`：這一種曾經用到幾號。只有刪掉的正好是這一種最大的號時才寫，否則看現有的物件就知道。寫檔的人（工具或手寫）分配新號時要跳過它。Game 不讀它，也不進 `sceneDigest`（[tools-level-objects-declaration.zh-Hant.md](../../../docs/architecture/target/v2/tools-level-objects-declaration.zh-Hant.md) 第 8.5 節）。

### 3.1 `on`：發生什麼事時，要哪些物件做什麼

[場景綁定宣告](../../../docs/architecture/target/v2/pvp-scene-binding-declaration.zh-Hant.md)第 3 節。物件會「發生事件」，也會「做動作」；`on` 把兩邊接起來。按 E 只是讓看著的物件發生 `used`，會怎麼樣由它接到的動作決定。

```json
{ "id": 1, "set": "doors", "data": { "...": "門自己的欄位" },
  "on": { "opened": [{ "target": 2, "action": "close" }] } }
```

例子是「打開 1 號門，2 號門就關上」。`on` 是**發生一次，做一件事**；兩個東西要**一直相同**（開關和它的門）時用 `state`（第 3.2 節）。

- 鍵是**這個物件自己的種類**的事件；值是一串，每一筆是「要哪個物件（同一份 scene 的 `id`）做它的哪個動作」。
- **沒寫 `used`**：按 E 就做這個物件自己的第一個動作（門：開關門；寶箱：翻找……）。**寫了就取代它**：要保留原來的反應，就把自己也列進去。寫成空的 `[]`，按 E 沒有反應、也沒有提示。
- 別的事件沒寫就是沒有事會跟著發生。

| 種類 | 事件 | 動作（第一個是沒寫 `used` 時做的） |
|---|---|---|
| `doors` | `used`、`opened`、`closed` | `toggle`（開著就關、關著就開）、`open`、`close` |
| `switches` | `used`、`turned_on`、`turned_off` | `toggle`、`turn_on`、`turn_off` |
| `chests` | `used` | `search`※ |
| `merchants` | `used` | `talk`※ |
| `stash` | `used` | `open_stash`※ |
| `deploy` | `used` | `deploy`※ |
| `extracts` | `used` | `extract`※ |
| `targets`、`pickups`、`monsters`、`portal_shells`、`portal_rooms`、`areas`、`sounds`、`sound_areas`、`props` | 無 | 無 |

※ 要有人按：只能接在 `used`，一個 `used` 最多一個。

執行（權威端）：

- 事件引發的事在**下一步**才發生：這一步門開了，下一步另一扇門才動。接成一圈（A 開 B、B 開 A）時每步轉一次，不會卡住。
- 同一步裡，同一個人（或沒有人）對同一個物件的同一個動作只做一次，算在第一次出現的位置。
- 門要轉的位置有活著的玩家時不動。`open`、`close` 會**記住**，等人走開就轉；`toggle` 不記，再按一次就好。後來的 `open`、`close` 取代先前記住的。
- 同一步有好幾個動作時，先算玩家按的，再算上一步的事件引發的。`toggle` 是「變成和現在相反」：兩個人同一步按同一個開關，等於沒按。
- `turned_on`、`turned_off`、`opened`、`closed` 只在狀態真的變了的時候發生；`starts_on` 與門的 `open` 是一開始的樣子，不算發生。門被人擋住時，等真的打開才發生 `opened`。
- 兩扇門互寫 `opened` → 對方 `close` 時：同一步各開一扇，下一步兩扇都關上，之後不再變。
- 碰得到的距離算的是**按的那個物件**，不是被要求的那個。所以把開關的 `used` 接到遠處寶箱的 `search` 時，人站得離寶箱太遠，翻找馬上就停；這種接法不檢查。

讀取失敗的情形：`on` 不是物件；這一種沒有那個事件（`'chests' has no event 'opened'`）；值不是一串；`target` 不是 1～99 999 或這份 scene 沒有那個物件（`no object 99`）；`target` 的種類沒有那個動作；※ 接在 `used` 以外；一個 `used` 有兩個以上的※；要共用同一個狀態的另一個物件開或關（第 3.2 節）。

### 3.2 `state`：和另一個物件共用同一個「開或關」

[狀態連動宣告](../../../docs/architecture/target/v2/pvp-linked-state-declaration.zh-Hant.md)第 3 節。只有 `doors` 與 `switches` 有開和關。

```json
{ "id": 1, "set": "doors", "data": { "...": "門自己的欄位" } },
{ "id": 1001, "set": "switches", "data": { "...": "開關自己的欄位" }, "state": { "of": 1 } },
{ "id": 1002, "set": "switches", "data": { "...": "開關自己的欄位" }, "state": { "of": 1 } }
```

- `of` 是同一份 scene 裡另一個有開和關的物件，通常是被控制的門。寫了之後，用哪一個都一樣：按開關，門開；用手關門，開關也變成關。幾個開關指同一扇門、幾扇門指同一個東西都可以。
- 被指到的物件自己不能再寫 `state`：大家指同一個。
- **一開始的樣子**（`starts_on`、門的 `open`）可以省略：寫了 `state` 時照被指到的物件；沒寫 `state` 時是關。
- `state` 和 `on` 可以寫在同一個物件上：例如連著門的開關，再加 `turned_on` → 別的物件。
- 兩個東西要一直相同時，不要用兩條 `on` 互接：相隔一步各按一次時會來回變。寫成同一個 `state`。

執行（權威端）：

- 共用狀態的物件在**同一步**一起變。各自送自己的事件（開關 `turned_on`，門 `opened`）。
- 門口有活著的玩家時，開關馬上變，門等人走開再轉。等的時候再按一次開關就取消。用手推等著的門，什麼都不變。
- 同一步裡互相衝突時，最後的算數（順序見第 3.1 節）。

| 寫錯 | 訊息的例子 |
|---|---|
| `of` 缺、不是 1～99 999；有別的成員 | `missing member of`；`of is not 1 to 99999`；`takes no 'inverted'` |
| 自己沒有開和關 | `state: 'chests' is not on or off` |
| 沒有那個物件；指到自己 | `state.of: no object 99`；`state.of: it is the object itself` |
| 對方沒有開和關 | `state.of: 'chests' is not on or off` |
| 對方也寫了 `state` | `state.of: object 1002 has object 1's state: name 1` |
| 兩邊都寫了一開始的樣子，而且不同 | `state: starts on, object 1 starts off` |
| `on` 要共用狀態的**另一個**物件開或關（多餘的線） | `on.turned_on[0].target: object 1 has the same state already` |

## 4. 比對（兩端是否讀同一份）

- `MatchInfo::sceneDigest`：這一場的 scene 的**全部物件**，每個物件的 `id`、種類名、種類的 reader 讀到的值（用 Kernel 的 Hasher，不 hash 檔案位元組；照 `id` 排序，檔內順序不算），和有寫時的 `state` 與 `on`。不看這一場的規則：同一張圖、不同的規則，值相同。
- Client 的值和 Match 不同：`ContentMismatch{Scene}`，帶原因回大廳。
- arena 沒有 scene、或 scene 沒有物件：空集合的值，兩端相同。

## 5. 放進 World

- 全部物件都放（種類的 reader 給的 `put`），不看這一場的規則：scene 物件是地圖的內容，和牆一樣。
- 放的時機：World 的 `Prepare`（第一幀前），每一端都放。

## 6. 版本

- version 1：本頁。
- 改格式（加必填欄位、改意思）時版本加一，舊版本讀取失敗（Client 與 Match 從同一個 commit 建，沒有舊檔要讀）。
- 各種類 `data` 的欄位由那一種定，寫在那一種的說明（門：宣告 5.1「門的 `data`」；靶子 `targets`：頭頂 UI 宣告 3.5，欄位名照 11.2 第 1 列的 `reset_seconds`；商人、倉庫箱、出發口、撤離點、寶箱、開關：下面第 6.1 節；怪物的生成點：第 6.2 節；傳送門的外殼與房間：第 6.3 節；區域：第 6.4 節；聲音：第 6.5 節）。

### 6.1 商人、倉庫箱、出發口、撤離點、寶箱、開關的 `data`

[安全屋第一期宣告](../../../docs/architecture/target/v2/safehouse-phase1-declaration.zh-Hant.md)第 3 節 S1-J4；撤離點見[撤離與回程宣告](../../../docs/architecture/target/v2/pvp-extraction-loop-declaration.zh-Hant.md)第 2 節；寶箱見[寶箱與戰利品表宣告](../../../docs/architecture/target/v2/pvp-loot-tables-declaration.zh-Hant.md)第 2.4 節；開關見[場景綁定宣告](../../../docs/architecture/target/v2/pvp-scene-binding-declaration.zh-Hant.md)第 4.3 節。六種同一個形：一個立在地上的盒子，視線碰得到（`Interactable`、碰撞體）。

| 欄位 | 種類 | 意思 | 讀不進的情形 |
|---|---|---|---|
| `at` | 六種 | 盒子底面中心 `[x, y, z]`（公尺） | 缺、不是三個有限數 |
| `yaw` | 六種 | 繞 +Y 轉的角度（和 `PlayerBody` 的 yaw 同義） | 缺、不是有限數 |
| `size` | 六種 | 寬、高、深 `[x, y, z]`（公尺） | 缺、有一個不是正數 |
| `color` | 六種 | 畫面的顏色 `[r, g, b]`，各 0～1；**不進** `sceneDigest`（只是畫面，和門的顏色一樣） | 缺、有一個不在 0～1 |
| `reach` | 六種，可省略 | 從眼睛起算能用到它的距離（公尺）；省略＝規則的 `interaction.reach` | 不是正數 |
| `cutscene` | 只有 `deploy`，可省略 | 從這個出發口出發時 Client 播的過場：timeline 的 asset id（[過場宣告 product-deploy-shot](../../../docs/architecture/target/v2/cutscene-product-deploy-shot-declaration.zh-Hant.md) J3、修訂 3 第 8.4 節）。權威端不讀 timeline、不檢查 id；id 錯了（catalog 裡沒有、不是 timeline、讀不了）是那個 Client 不播，照沒有過場處理。省略＝沒有過場 | 不是字串 |
| `merchant` | 只有 `merchants` | 哪一位商人（商人資料的 id，1～64 bytes）；scene 不檢查它存不存在，由 Client 的商人頁讀：對到 `merchants/merchants.json` 所列商人的 `id`；對不到時交流頁寫原因、交易頁沒有交易（[商人宣告](../../../docs/architecture/target/v2/merchant-declaration.zh-Hant.md)第 4.2 節） | 缺、空、超過 64 bytes |
| `slots` | 只有 `chests` | 幾格，1～24；每一格什麼物品都放得下。放在身上物品是存檔的階段（安全屋）時，按 E 只開畫面、不會開始翻找 | 缺、不在 1～24 |
| `table` | 只有 `chests` | 裝什麼：戰利品表的 id（`loot/`）。權威端在每個 World 的第一個固定步擲一次，從第 1 格往後放，之後不補 | 缺、沒有這張表、表最多會出的件數比 `slots` 多 |
| `name` | 只有 `chests`，可省略 | 叫什麼：名字的代號，翻找時右欄的標題。文字寫在 `assets/object_fps_pvp/ui/lines.json` 的 `holder.<代號>`；沒有那一行時標題空白，Client 啟動時記一筆 warning。省略＝`chest`（「宝箱」）。例：`"name": "fridge"` 加一行 `{ "line": "holder.fridge", "text": "冷蔵庫" }` 就是冰箱 | 不是字串、不是 1～32 個 `a`～`z`、`0`～`9`、`_` |
| `color_on` | 只有 `switches` | 開著時的顏色（關著是 `color`）；**不進** `sceneDigest` | 缺、有一個不在 0～1 |
| `starts_on` | 只有 `switches`，可省略 | 一開始是不是開著；省略時照 `state` 指到的物件，沒有 `state` 是關（門的 `open` 相同） | 不是 `true`／`false`；和 `state` 指到的物件不同 |

- 每一種只收自己的欄位，多的欄位讀取失敗（例 `a stash chest takes no 'merchant'`）。
- `sceneDigest` 收：種類、盒子（`at`、`yaw`、`size`）、`merchant`、`slots`、`table`（表在清單裡的順位；表的內容由 `rulesDigest` 收）、`starts_on`（省略和 `false` 相同）、有寫時的 `reach`；出發口的 `cutscene` 與寶箱的 `name` **不進**（只是畫面，權威端不看它）。
- 出發口另外帶一個「幾人出發了／幾人要出發」（`DeployState`），由權威端（Match、Local World）算、送到 Client；全員出發，這一段就結束（宣告 S1-J5）。出發的玩家拿到的出發紀錄（`DepartureRecord`）只寫出發口；Client 播那個出發口的 `cutscene`，過場結束而且下一處載好時說「好了」，Match 等那個玩家說「好了」（或他在保留座位中）才結束他的這一局（過場宣告修訂 3 第 8.5 節）。

### 6.2 怪物的生成點（`monsters`）的 `data`

[怪物本體宣告](../../../docs/architecture/target/v2/pvp-monster-body-declaration.zh-Hant.md)第 3.4 節。生成點本身看不到、打不到；一個點同時只有一隻。

| 欄位 | 意思 | 讀不進的情形 |
|---|---|---|
| `at` | 怪物腳底的位置 `[x, y, z]`（公尺） | 缺、不是三個有限數 |
| `yaw` | 怪物面向的角度（和 `PlayerBody` 的 yaw 同義；0 是 +Z） | 缺、不是有限數 |
| `spawn` | 生出什麼：生成表 `spawns/spawns.json` 所列的一筆的 `id`（不是檔名，也不是角色名） | 缺、不在生成表 |
| `respawn` | 可省略；`{ "seconds": 秒數 }`，從上一隻死亡的那一步起算。上一隻的身體還在時，等牠消失才生。省略＝死了就不再生 | `seconds` 缺、不是正數、有別的欄位；生成表那一筆有 `loot` 而沒有寫 `seconds`（屍體會一直堆）；那種角色寫了 `solid_part`（下一隻會出現在站在那裡的人身上） |
| `patrol`、`investigate`、`search` | 可省略；`true`／`false`：見回る（巡邏）、音を聞きつける（聽到槍聲去看）、見失ったら探す（跟丟後去找）。省略＝行為表的預設，現在三個都是開。`patrol` 關掉就站在原地守著 | 不是 `true`／`false`；寫了 `true`，而那種怪物的大腦沒有這個行為（`behaviours`）。寫 `false` 照樣讀得進 |
| `route` | 可省略；巡邏的路線，見下面。省略＝在附近隨意走，範圍寫在大腦的 `wander` | 那種怪物的大腦沒有 `patrol`；裡面的欄位不對；`at` 在一個區域（第 6.4 節）裡而有一點不在同一個區域裡。`patrol` 關著時也照樣檢查 |

```json
"route": { "points": [{ "at": [17, 0, 8] }, { "at": [16, 0, 6] }], "at_end": "back", "rest_seconds": 2, "rest_to_seconds": 5 }
```

| `route` 的欄位 | 意思 | 讀不進的情形 |
|---|---|---|
| `points` | 依序要去的點，每點一個物件，`at` 是地圖上的位置。出現的地方是起點，不用寫 | 缺、不是 1～16 個 |
| `at_end` | 走到最後一點：`back` 原路折返，`loop` 走回出現的地方再來一圈 | 缺、是別的字 |
| `rest_seconds`、`rest_to_seconds` | 可省略；每到一處停多久，每次在兩個數之間抽。省略＝大腦的 `rest` 的秒數 | 只寫一個、不在 0.5～60、後者比前者小 |

- 走不到的點讀得進：牠走到能走的盡頭，停一下，換下一處。`check` 會用 `warnings` 提醒（[工具和遊戲之間的檔案](../../../tools/editor/docs/game-contract.zh-Hant.md)第 3 節）。

- `sceneDigest` 收 `at`、`yaw`、`spawn`、`respawn`，加上那一筆生成表指到的角色與它的 `loot`。三個行為與 `route` **不進**：只有權威端用，Client 拿的不同也不會算錯，和大腦的內容一樣。
- 那種角色的血條畫在畫面上方時（`character.json` 的 `health_bar` 是 `screen`），`at` 要在一個區域（第 6.4 節）裡，否則讀取失敗：那條血條只給同一個區域裡的人看。

### 6.3 傳送門的外殼（`portal_shells`）與房間（`portal_rooms`）的 `data`

[傳送門宣告](../../../docs/architecture/target/v2/portal-declaration.zh-Hant.md)第 5、6.1 節。外殼是地圖上的箱子，正面有門洞；走進門洞就站在房間裡，房間比箱子大、放在地圖外面。

```json
{ "id": 901, "set": "portal_shells", "data": {
    "at": [5, 0, 10], "yaw": 0, "size": [1.6, 2.7, 1.6], "opening": [0.9, 2.1],
    "color": [0.16, 0.27, 0.45], "to": 951 } },
{ "id": 951, "set": "portal_rooms", "data": {
    "at": [400, 0, 0], "yaw": 0, "size": [16, 6, 16],
    "floor_color": [0.32, 0.34, 0.38], "wall_color": [0.55, 0.60, 0.66], "ceiling_color": [0.75, 0.78, 0.82] } }
```

| 欄位 | 種類 | 意思 | 讀不進的情形 |
|---|---|---|---|
| `at` | 兩種 | **門口地面的中點** `[x, y, z]`（公尺）；箱子與房間都從這裡往門的後面長 | 缺、不是三個有限數；房間另見下面 |
| `yaw` | 兩種 | 門朝哪一邊開（和 `PlayerBody` 的 yaw 同義；0 是 +Z）。外殼與房間同值時，走過去視線不轉 | 缺、不是有限數 |
| `size` | 兩種 | 寬、高、深 `[x, y, z]`（公尺）：外殼是外側，房間是內側。牆厚 0.1 m | 缺、有一個不是正數；外殼的深度小於玩家直徑加 0.2（現在是 0.7）：身體的一半會先到門後 |
| `opening` | 只有外殼 | 門洞的寬、高 `[w, h]`；房間照它開同樣大的洞 | 缺、有一個不是正數；放不下玩家（寬 0.5、高 1.8）；不小於外殼的正面（扣掉牆）或房間的牆 |
| `to` | 只有外殼 | 通到哪個房間：房間物件的 `id` | 缺、不是這份 scene 的房間；別的外殼已經通到它 |
| `color` | 只有外殼 | 畫面的顏色 | 缺、有一個不在 0～1 |
| `floor_color`、`wall_color`、`ceiling_color` | 只有房間 | 畫面的顏色 | 同上 |

- 一個房間最多被一個外殼通到。沒有外殼通到的房間不建出來，也不算錯：看不到也走不到，先放房間、或只刪掉外殼時，地圖照樣打得開。它的欄位照上表檢查；位置不檢查，也不進 `sceneDigest`。
- 房間的地板要高於 arena 的 `kill_height`、不低於 `floor`；房間的牆離地圖與其他房間都要 200 m 以上（主相機看不到那麼遠）。
- `sceneDigest` 收 `at`、`yaw`、`size`、`opening`、`to`；顏色不收。
- 兩種都不能立在別的東西裡面，這一點不檢查；外殼沒有自己的地板，踩的是地圖的地面。

### 6.4 區域（`areas`）的 `data`

[Boss 的宣告](../../../docs/architecture/target/v2/pvp-boss-declaration.zh-Hant.md)第 6.1 節。一個看不到、碰不到的盒子，例如一個房間。生成點在裡面的怪物只管這個區域：外面的人牠看不到、聽不到、不對準；血條畫在畫面上方的怪物，只有同一個區域裡的人看得到那條血條。生成點不在任何區域裡的怪物不受影響。

```json
{ "id": 1101, "set": "areas", "data": { "at": [122, 11, 204.25], "yaw": 0, "size": [18, 7.5, 13.5] } }
```

| 欄位 | 意思 | 讀不進的情形 |
|---|---|---|
| `at` | 盒子底面中心 `[x, y, z]`（公尺）。比地面低一點，腳站在地面上時才確實在裡面 | 缺、不是三個有限數 |
| `yaw` | 繞 +Y 轉的角度 | 缺、不是有限數 |
| `size` | 寬、高、深 `[x, y, z]`（公尺） | 缺、有一個不是正數 |

- 算不算在裡面，看腳的中心；邊上算在裡面。
- 兩個區域不能重疊，重疊時讀取失敗；只有邊碰在一起可以。
- `sceneDigest` 收全部三欄。

### 6.5 擺設（`props`）的 `data`

[擺設的宣告](../../../docs/architecture/target/v2/pvp-props-declaration.zh-Hant.md)第 3.1 節。放在地圖上、不會動也不會變的模型，例如木箱、桌子。每一個都會擋住人、子彈和視線。

```json
{ "id": 2001, "set": "props", "data": { "model": "object_fps_pvp.model.prop.crate", "at": [12.5, 0, 8], "yaw": 0 } }
```

| 欄位 | 意思 | 讀不進的情形 |
|---|---|---|
| `model` | `asset_catalog.json` 裡一個擺設的模型：放在 `props/models/`，代號是 `object_fps_pvp.model.prop.<名字>` | 缺、沒有登記、不是擺設的模型、模型檔讀不進（大小不對、沒有面等） |
| `at` | 模型的原點放在哪裡 `[x, y, z]`（公尺）。模型的原點建議在底面正中央 | 缺、不是三個有限數 |
| `yaw` | 繞 +Y 轉的角度 | 缺、不是有限數 |

- 沒有大小：模型做多大就是多大。兩種大小就是兩個模型。
- 擋的形狀由兩端各自從模型算出來（`physics_3d` 的 `BoxesOfMesh`），不寫在任何檔裡。
- 角度相同、或差 90° 的倍數的擺設，在 World 裡是同一個碰撞體，放在編號最小的那個物件上；其他物件沒有元件。
- `sceneDigest` 收全部三欄，加上模型算出來的形狀：同一個代號、兩端的模型檔不同時，連不上。

### 6.6 聲音（`sounds`）的 `data`

[定點的聲音宣告](../../../docs/architecture/target/v2/pvp-placed-sound-declaration.zh-Hant.md)。地圖上一個位置一直在響的聲音，例如收音機、火堆、滴水；越靠近越大聲。看不到、碰不到，只有 Client 用得到。

```json
{ "id": 1201, "set": "sounds", "data": { "at": [12, 1.2, 8], "yaw": 0, "clip": "object_fps_pvp.ambience.radio", "volume": 1, "near": 2, "far": 15 } }
```

| 欄位 | 意思 | 讀不進的情形 |
|---|---|---|
| `at` | 聲音的位置 `[x, y, z]`（公尺） | 缺、不是三個有限數 |
| `yaw` | 對聲音沒有作用：往每個方向都一樣。編輯器擺的每一種都有這一欄 | 缺、不是有限數 |
| `clip` | 放哪一段：環境音的 asset id。頭尾要接得起來，用單聲道的檔。catalog 裡沒有或讀不了時那個聲音不響，Client 記一行紀錄 | 缺、不是字串、空的 |
| `volume` | 只在這裡放時的大小，1＝原來的大小。還會乘上 `audio/sfx.json` 的 `ambience.volume` | 缺、不在 0～4 |
| `near` | 離這麼近以內是原來的大小（公尺） | 缺、小於 0 |
| `far` | 到這裡漸漸變小，從這裡起聽不到（公尺） | 缺、不大於 0、不大於 `near` |

- 中間隔著牆時乘上 `audio/sfx.json` 的 `spatial.occluded_gain`。
- 一次最多放 `audio/sfx.json` 的 `ambience.placed_voices` 個，從聽起來最大聲的開始。沒有輪到的不響，時間照樣走：再聽到時接在那時該在的地方。
- `audio/sfx.json` 沒有 `ambience` 或 `spatial` 時都不響。
- `sceneDigest` 只收「有這一個物件」，**六欄都不進**：換聲音、調大小、搬位置，不必同時換 Match 的檔。

### 6.7 聲音的區域（`sound_areas`）的 `data`

[定點的聲音宣告](../../../docs/architecture/target/v2/pvp-placed-sound-declaration.zh-Hant.md)。一個看不到、碰不到的盒子，在裡面時聽到的環境音和外面不同，例如小屋裡風聲變小、山洞裡是滴水聲。和 `areas` 是兩回事：`areas` 管怪物知不知道外面有人，這裡只管聲音。

```json
{ "id": 1301, "set": "sound_areas", "data": { "at": [10, 0, 8], "yaw": 0, "size": [6, 3, 4], "ambience": { "clip": "object_fps_pvp.ambience.wind", "volume": 0.3 } } }
```

| 欄位 | 意思 | 讀不進的情形 |
|---|---|---|
| `at`、`yaw`、`size` | 盒子，和 `areas` 一樣 | 和 `areas` 一樣 |
| `ambience` | 在裡面聽到的：`clip` 與 `volume`，和地圖的環境音同一種寫法。`volume` 是 0 時裡面是安靜的 | 缺，或 `clip`、`volume` 讀不進 |

- 看的是耳朵（眼睛的高度）在不在裡面。出來要離開盒子 0.5 公尺才換回去，站在門口不會來回換。
- 可以重疊：在好幾個裡面時用體積最小的，一樣大時用 id 小的。都不在裡面時是地圖的環境音。
- 和現在放的是同一段時只變大小，不重頭；不同時在 `audio/sfx.json` 的 `ambience.fade_seconds` 內換過去。同一張圖裡換回來時，接在那時該在的地方。
- 不影響 `sounds`。
- `sceneDigest` 只收「有這一個物件」，內容都不進，和 `sounds` 一樣。

## 7. 工具

工具（`gyo_editor`）不自己寫一份種類與欄位的知識，兩件事都問遊戲（檔案的形式見 [game-contract.zh-Hant.md](../../../tools/editor/docs/game-contract.zh-Hant.md)）：

- **有哪些種類、每一種有哪些欄位與範圍**：`games/object_fps_pvp/editor/description.json`，由 `gyo_object_fps_pvp-inspect describe` 照讀檔用的同一張欄位表寫出。改了欄位就要重寫這個檔；沒重寫時 `object_fps_pvp.description` 測試會失敗。
- **還沒存的場景讀不讀得進**：`gyo_object_fps_pvp-inspect check` 用和遊戲相同的程式讀，列出每一個讀不進的物件（`id`、哪一欄、為什麼；一個物件只寫第一個錯）。物件之間的檢查（`on` 與 `state` 指到的物件，第 3.1、3.2 節；外殼與房間，第 6 節）要等每個物件都讀得進才做，一次只寫第一個錯。遊戲自己讀檔時，遇到的第一個錯就是清單的第一條。
