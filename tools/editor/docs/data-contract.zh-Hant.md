<!-- spec -->
# 工具和遊戲之間的檔案：資料（資料契約，version 1）

[game-contract.zh-Hant.md](game-contract.zh-Hant.md) 說的是地圖上的東西。這一頁說武器、物品、掉落表這種**資料**：說明檔多一塊 `records`、多幾種欄位，「只檢查」多收資料檔。那一頁的規則（JSON、不認得的成員略過、給人看的字、路徑）在這裡都一樣；那一頁第 3 節說「只收場景檔」的地方，以這一頁第 4 節為準。

出處：[tools-data-declaration.zh-Hant.md](../../../docs/architecture/target/v2/tools-data-declaration.zh-Hant.md) 第 4 節。
範例檔：`tests/editor/contract/data/`（第 5 節）。工具與遊戲的測試用同一組。

- **種類**：一類資料，例：掉落表。**一筆**：其中一個檔，例：`loot/crate.json`。**代號**：一筆的 id，例：`crate`。
- 說明檔仍是 version 1：`records` 是選填的成員，新的 `type` 舊工具當成 `raw`。
- **說明檔寫的範圍就是遊戲收的範圍**。遊戲原本收得比較寬的（代號有大寫、權重寫 `60.0`），由遊戲收緊到這裡寫的。

## 1. 資料的種類：說明檔的 `records`

選填，一個陣列。每一筆說一種：

| 成員 | 意思 |
|---|---|
| `name` | 種類的名字，不能重複。`reference` 的 `list` 用它指 |
| `label` | 給人看的名字 |
| `files` | `index`：總清單的檔。`member`：裡面的陣列，每一個是一個檔名，相對於 `index` 所在的資料夾。一筆一個檔。`new`：選填，新的一筆放在哪裡，例 `loot/{id}.json`，要在 `index` 的資料夾底下 |
| `id` | 選填：代號是哪一欄，那一欄的 `type` 是 `id`，必填。沒有時，這一種用檔案認（第 2.1 節的 `written`） |
| `title` | 選填：給人看的名字是哪一欄，`text` 或 `line`。沒有名字的顯示代號或檔名 |
| `title_of` | 選填，和 `title` 二選一：`{"record", "field"}`，用指到它的那一筆的名字。例：武器用 `items` 裡 `weapon` 指到它的那一件；有好幾件時用總清單裡的第一件，沒有時照沒有名字的 |
| `register` | 選填：`{"type", "id"}`，新的一筆在 `asset_catalog.json` 登記成什麼 |
| `order` | 選填，只有 `"referenced_first"`：同一種互相指到時，被指到的在總清單裡要排前面。指到自己或繞一圈時排不出來，照原本的順序，由遊戲說 |
| `fields` | 檔裡的每一個成員，照要顯示的順序 |

- `files.new`、`register.id`、`line` 裡的 `{id}` 換成那一筆的代號。
- **有 `files.new` 就能新增**；這時 `id` 與 `register` 都要有。沒有時工具只能改現有的。
- `version` 不列在 `fields`：工具不動它。沒有列出的其他成員，工具照原樣留著。
- `name` 可以和 `lists` 裡的一張同名，這時 `index`、`member` 要一樣。舊工具只看 `lists`，所以 `placeable` 裡，`one_of`、`list` 以外的 `reference` 指到的一定也要在 `lists`，而且不寫 `when` 與 `written`。
- 同一種裡代號不能重複。總清單裡同一個檔不能寫兩次。

**遇到不認得的**：之後會加別種寫法，舊工具要照樣打得開。
- `files` 沒有 `index`，或 `order` 是別的值：略過那一種資料，其他照讀。
- `written` 是別的值、`list` 指到被略過的種類（`lists` 也有同名的時候，照那一張讀）、`when` 走到被略過的種類或不認得的型別：那一欄當成 `raw`，也不判斷該不該有。
- `title` 指到不認得的型別，或 `title_of` 指到被略過的種類：當成沒有名字。

## 2. 新的欄位型別

第 1 步的型別（game-contract 第 2.3 節）都能用，`placeable` 的欄位也能用這裡的，只有 `at`、`yaw`、`box` 指到的不行。

| `type` | 檔裡是 | 自己的成員 |
|---|---|---|
| `list` | 陣列 | `of`：每一個是什麼，寫法同欄位，但沒有 `name`、`optional`、`when`。選填的 `min`、`max`：最少、最多幾個。`unique`、`chances` 見下 |
| `one_of` | 物件：共同的欄位，加上恰好一種情況 | `fields`：共同的，可以是空的。`cases`：`[{"by", "label", "fields"}]` |
| `span` | `[最少, 最多]`，兩個整數，前面不大於後面 | 選填的 `min`、`max`：兩個數都要在裡面 |
| `line` | `{"line", "text"}`：台詞的代號與字 | `line`：代號的寫法，例 `item.{id}.name`。選填的 `max_bytes`、`line_max_bytes`：字、代號最多幾個 byte。兩個都不能是空字串 |
| `mark` | 只有 `true` | |

舊型別多一個選填成員：`number` 的 `decimals`，最多幾位小數，0～9。看的是值，不是寫法：`round(v × 10ⁿ) ÷ 10ⁿ` 等於 `v`（都用 double 算）就收。例：`3` 收 16.1、16.125、`16.1250`，不收 16.1255。

- **`list` 的 `unique`**：`of` 是 `group` 時，裡面哪一欄不能重複；那一欄是 `id` 或 `text`，必填、沒有 `when`。後面那一列算錯。
- **`list` 的 `chances`**：`of` 是 `one_of` 或 `group` 時，裡面哪一個 `integer` 是權重；`one_of` 的要在共同的欄位。那一欄必填、沒有 `when`，`min` 至少是 1，`max` 要有。一列被抽到的機率＝自己的權重 ÷ 整個清單的合計。
- **`one_of` 的情況**用 `by` 認：檔裡有哪一種的 `by`，就是哪一種。`by` 是那一種 `fields` 裡的一欄，必填、沒有 `when`，而且不在共同的欄位與別種情況裡。兩種都有，或都沒有，遊戲不收。
- **只屬於別種情況的欄位不能寫**，寫了遊戲不收，錯在那一欄。換成另一種情況時，舊的那些要拿掉。
- **`line` 的代號**：新的一筆照寫法給，複製出來的也是。已經有的不合寫法不算錯，工具不改它。同一個代號在不同的地方要是同一句。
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

- 走得到盡頭：這一欄照平常（沒寫 `optional` 就是必填）。只看有沒有，不看值是什麼。
- 走不到，中途少了選填的也算：這一欄**不能寫**，寫了遊戲不收。例：釘不是武器，沒有 `weapon`，所以不能寫 `rounds`。
- 中間指到的那一筆找不到時，工具不判斷這一欄，因為錯在別處。
- 每一段都要是說明檔裡有的欄位，不穿過 `list` 與 `one_of`。

## 3. 欄位的路

`problems[].member` 走進清單時加 `[第幾個]`，從 0 起：`pools[0].entries[2].weight`。`one_of` 不多一段；`span` 的錯在那一欄自己；`line` 多一段（`name.text`、`name.line`）。總清單的是 `tables[2]`。

## 4. 只檢查：資料檔

指令、問與答的格式不變（game-contract 第 3 節），放寬的是 `replace` 收什麼：

- `path` 可以是任何一種 `records` 的一筆或總清單，也可以是**還不存在的檔**：由同一次問的總清單提到它。同一個 `path` 不能寫兩次。`replace` 可以是空的：查現在磁碟上的。
- 沒有任何總清單或地圖提到的 `path`，不算問錯：它不在 `checked` 裡，其他照查。場景檔也一樣。
- 遊戲啟動時不讀、但屬於 `records` 的檔（商人），`check` 也讀。
- `problems` 也列**沒有**放在 `replace` 裡的檔的錯。

**一個錯算在哪個檔**

- 資料檔的錯一定寫 `path`，沒有 `object`。一個檔最多一條：讀到第一個就換下一個檔。
- 總清單提到的檔不存在：算總清單的，`member` 是那一格，例 `tables[2]`。
- 兩筆同代號：算後面那個檔的。
- 檔自己壞了（不是 JSON、`version` 不對）也算檢查過：在 `checked` 裡，有一條錯。

**讀不到底的**：答案多一個選填的 `unread`，`[{"path", "because"}]`：這個檔因為 `because` 那個檔壞了，沒有查完。不限 `replace` 裡的。

- 不在 `checked` 裡，也沒有錯。例：物品壞了，用到它的掉落表。
- 同一種裡有檔壞到讀不出代號時，找不到的代號算讀不到底，不算錯。

**怎麼知道是不是這次造成的**：工具先問一次磁碟上現在的，再問放了新內容的，兩次比。

- 一個檔（場景是一個物件）現在就有錯，或現在就讀不到底：之後它不管說什麼，都不算這次造成。修好第一個錯，才看得到它的下一個。
- 其他的，新出現的錯與新的讀不到底都算這次造成。
- 這兩條說的是**沒改過**的檔。改過的檔有錯或讀不到底，都留草稿。

跨檔的限制（一次給的個數不超過一疊、槍裡的發數不超過彈匣、掉落表最多給幾件、寶箱放不放得下）不寫在說明檔，只有遊戲知道，由 `check` 說。

## 5. 範例檔

`tests/editor/contract/data/`：

| 檔 | 是什麼 |
|---|---|
| `description.json` | 有四種資料與兩種能擺的東西的說明檔 |
| `content/` | 照那份說明檔寫的一小組資料，每一筆都讀得進。數值是這裡自己的，不是遊戲出貨的 |
| `cases.json` | `descriptions`：把 `description.json` 的一段字換掉，還讀不讀得進。`values`：把 `content/` 某個檔的一段字換掉，工具自己的檢查過不過（`tool`）、沒過時錯在哪一欄（`member`）、遊戲收不收（`game`）；兩個都只說那一個檔。`requests`、`answers`：多檔的問與答 |

`cases.json` 的 `written` 在那個檔裡恰好出現一次。`tool` 是 `true`、`game` 是 `false` 的，就是只有遊戲知道的限制。
