<!-- spec -->
# 工具和遊戲之間的檔案：資料（資料契約，version 1）

[game-contract.zh-Hant.md](game-contract.zh-Hant.md) 說的是地圖上的東西。這一頁說武器、物品、掉落表這種**資料**：說明檔多一塊 `records`、多幾種欄位，「只檢查」多收資料檔。那一頁的規則（JSON、不認得的成員略過、給人看的字、路徑）在這裡都一樣。

出處：[tools-data-declaration.zh-Hant.md](../../../docs/architecture/target/v2/tools-data-declaration.zh-Hant.md) 第 4 節。
範例檔：`tests/editor/contract/data/`（第 5 節）。工具與遊戲的測試用同一組。

- **種類**：一類資料，例：掉落表。**一筆**：其中一個檔，例：`loot/crate.json`。**代號**：一筆的 id，例：`crate`。
- 說明檔仍是 version 1：`records` 是選填的成員，新的 `type` 舊工具當成 `raw`。

## 1. 資料的種類：說明檔的 `records`

選填，一個陣列。每一筆說一種：

| 成員 | 意思 |
|---|---|
| `name` | 種類的名字，不能重複。`reference` 的 `list` 用它指 |
| `label` | 給人看的名字 |
| `files` | `index`：總清單的檔。`member`：裡面的陣列，每一個是一個檔名，相對於 `index` 所在的資料夾。一筆一個檔。`new`：選填，新的一筆放在哪裡，例 `loot/{id}.json`，要在 `index` 的資料夾底下 |
| `id` | 選填：代號是哪一欄，那一欄的 `type` 是 `id`，必填。沒有時，這一種用檔案認（第 2.1 節的 `written`） |
| `title` | 選填：給人看的名字是哪一欄，`text` 或 `line` |
| `title_of` | 選填，和 `title` 二選一：`{"record", "field"}`，用指到它的那一筆的名字。例：武器用 `items` 裡 `weapon` 指到它的那一件 |
| `register` | 選填：`{"type", "id"}`，新的一筆在 `asset_catalog.json` 登記成什麼 |
| `order` | 選填，只有 `"referenced_first"`：同一種互相指到時，被指到的在總清單裡要排前面 |
| `fields` | 檔裡的每一個成員，照要顯示的順序 |

- `files.new`、`register.id`、`line` 裡的 `{id}` 換成那一筆的代號。
- **有 `files.new` 就能新增**；這時 `id` 與 `register` 都要有。沒有時工具只能改現有的。
- `version` 不列在 `fields`：工具不動它。沒有列出的其他成員，工具照原樣留著。
- `name` 可以和 `lists` 裡的一張同名，這時 `index`、`member` 要一樣。給能擺的東西用的清單仍寫在 `lists`，舊工具只看那裡。

## 2. 新的欄位型別

第 1 步的型別（game-contract 第 2.3 節）都能用，`placeable` 的欄位也能用這裡的，只有 `at`、`yaw`、`box` 指到的不行。

| `type` | 檔裡是 | 自己的成員 |
|---|---|---|
| `list` | 陣列 | `of`：每一個是什麼，寫法同欄位，但沒有 `name`、`optional`、`when`。`min`、`max`：最少、最多幾個。`unique`、`chances` 見下 |
| `one_of` | 物件：共同的欄位，加上恰好一種情況 | `fields`：共同的，可以是空的。`cases`：`[{"by", "label", "fields"}]` |
| `span` | `[最少, 最多]`，兩個整數，前面不大於後面 | `min`、`max`：兩個都要在裡面 |
| `line` | `{"line", "text"}`：台詞的代號與字 | `line`：代號的寫法，例 `item.{id}.name`。`max_bytes`：字最多幾個 byte。兩個都不能是空字串 |
| `mark` | 只有 `true` | |

舊型別多一個選填成員：`number` 的 `decimals`，最多幾位小數（十進位的寫法，例 `3` 收 16.125，不收 16.1255）。

- **`list` 的 `unique`**：`of` 是 `group` 時，裡面哪一欄不能重複。工具複製一列時給它下一個沒用過的名字（`pack_18` → `pack_19`）。
- **`list` 的 `chances`**：`of` 是 `one_of` 或 `group` 時，裡面哪一個 `integer` 是權重。一列被抽到的機率＝自己的權重 ÷ 整個清單的合計。工具拿它顯示與修改百分比。那一欄的 `min` 至少是 1，`max` 要有。
- **`one_of` 的情況**用 `by` 認：檔裡有哪一種的 `by`，就是哪一種。`by` 是那一種 `fields` 裡的一欄，必填、沒有 `when`，而且不在共同的欄位與別種情況裡。兩種都有，或都沒有，遊戲不收。
- 只有一個 `mark` 的情況就是「什麼都沒有」：機率可以從它扣。
- 新做一個：`list` 填 `min` 個；`one_of` 用第一種情況；`span`、`line` 沒有 `initial` 就是工具填不出來；`mark` 填 `true`。有 `initial` 時照它。

### 2.1 指到一筆資料

`reference` 的 `list` 可以是 `records` 的種類。選填的 `written` 說檔裡怎麼寫：

| `written` | 檔裡是 | 例 |
|---|---|---|
| `id`（預設） | 代號。那一種要有 `id` | `"item": "nails"` |
| `file` | 總清單裡寫的那個檔名 | `"weapon": "nailer/weapon.json"` |

### 2.2 看指到的那一筆：`when`

欄位選填的 `when` 是一條路，用 `.` 走。第一段是**同一個物件裡**的欄位，走到 `reference` 時，下一段是它指到的那一筆的欄位。

```text
"when": "item.stack"                    那件物品能疊時才有（例：count）
"when": "item.weapon.rules.magazine"    那件物品的武器有彈匣時才有（例：rounds）
```

- 路的盡頭有值：這一欄照平常（沒寫 `optional` 就是必填）。
- 沒有值：這一欄**不能寫**，寫了遊戲不收。
- 中間指到的那一筆找不到時，工具不判斷這一欄，因為錯在別處。
- 每一段都要是說明檔裡有的欄位，不穿過 `list` 與 `one_of`。

## 3. 欄位的路

`problems[].member` 走進清單時加 `[第幾個]`，從 0 起：`pools[0].entries[2].weight`。`one_of` 不多一段。

## 4. 只檢查：資料檔

指令、問與答的格式不變（game-contract 第 3 節），放寬的是 `replace` 收什麼：

- `path` 可以是任何一種 `records` 的一筆或總清單，也可以是**還不存在的檔**：由同一次問的總清單提到它。
- 沒有任何總清單或地圖提到的 `path`，不算問錯：它不在 `checked` 裡，其他照查。場景檔也一樣。
- 一個資料檔最多一條錯：讀到第一個就換下一個檔。沒有 `object`。
- 靠它的檔因此讀不到底時，那些檔不在 `checked` 裡。例：物品壞了，用到它的掉落表不算檢查過。其他的照查。
- 遊戲啟動時不讀、但屬於 `records` 的檔（商人），`check` 也讀。
- `problems` 也列**沒有**放在 `replace` 裡的檔的錯。工具拿它和磁碟上現在的結果比，才知道哪些是這次造成的。

跨檔的限制（一次給的個數不超過一疊、槍裡的發數不超過彈匣、掉落表最多給幾件、寶箱放不放得下）不寫在說明檔，只有遊戲知道，由 `check` 說。

## 5. 範例檔

`tests/editor/contract/data/`：

| 檔 | 是什麼 |
|---|---|
| `description.json` | 有四種資料與兩種能擺的東西的說明檔 |
| `content/` | 照那份說明檔寫的一小組資料，每一筆都讀得進。數值是這裡自己的，不是遊戲出貨的 |
| `cases.json` | `descriptions`：把 `description.json` 的一段字換掉，還讀不讀得進。`values`：把 `content/` 某個檔的一段字換掉，工具自己的檢查過不過（`tool`）、沒過時錯在哪一欄（`member`）、遊戲收不收（`game`）。`requests`、`answers`：多檔的問與答 |

`cases.json` 的 `written` 在那個檔裡恰好出現一次。`tool` 是 `true`、`game` 是 `false` 的，就是只有遊戲知道的限制。
