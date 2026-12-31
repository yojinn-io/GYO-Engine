<!-- batch: old-architecture-target-v2 -->
# 事前宣告：互動提示與物品資訊的資料化（焦點卡）（`v8-arch-gyo2-focus-card`）

更新：2026-12-09（初版；同日修訂：回應 I4-ui #474 第 9.3 節，`ui/prompts.json` 改名 `ui/lines.json`，加第 3.7 節；2026-12-10 修訂：對齊 I4-search #475 Q1 C，加第 3.8 節；同日 Q1 定 A、物品名照提案定案，加第 9 節動工前核准頁；同日動工前核准）。Owner：架構（GYO2 主會話開的任務卡，研究 #471 第 6 節的卡 1）。**狀態：動工前已核准（2026-12-10，第 9 節）；實作與審查處理完成（第 10 節），L1 三平台綠，合併前完整重跑 477/477 killed（第 11 節）；2026-12-11 跟上 gyo2（merge `40acc24b0`）後 L1 三平台綠（run 48739614988），等合併前核准**。E2 #469 已合併（`9093e8aec`）；#450 的重構卡（#483）排在 I4-death、I4-search 之後，主會話判本卡不等它（HANDOFF `v8-arch-gyo2-1210-card1-before-refactor`），重構卡動工時 merge gyo2 吸收本卡的改動。

屬上段：動到資料格式（`item.json` 升版、新的 `ui/` 呈現檔）與 `rulesDigest` 的組成。

上層決定：

- HANDOFF `v8-arch-gyo2-i2-prompt-text-later`（2026-12-01）：顯示名稱與提示文字的資料化排進 UI 的批，門的提示一起改。本卡就是這一批。
- HANDOFF `v8-research-ingame-info-q1-q5`（2026-12-09）：Q1 A（物品資訊只在交互範圍內、共用 `InteractionFocus`）、Q2 A（準心下方焦點卡）、Q3 A′（一種物品一份 `item.json`；規則與文字進 `rulesDigest`，視覺不進）、Q3-2 A（每種物品一個 hash，物品部分由它合成；疊數等狀態不進；對不上時交換明細的訊息不做）。
- 研究文件：#471 `research/ingame-info-display-research.zh-Hant.md`（第 4.1、4.3、5、6 節）。

## 0. 根據與讀的版本、時間估計

- 程式：`origin/gyo2` `e487f7b13`（#450 I4-move 已合併；#469 E2 未合併）。
- 現況（照程式核對）：
  - 物品定義 `ItemDefinition`（`ItemDefinition.hpp:52-64`）：`id`、`slots`、`weapon`、`stack`、`ammoCaliber`、`container`、`ground{size, color}`。沒有顯示名稱與說明。讀檔接受版本 2、3（`ItemDefinition.cpp:47`）。
  - digest：`HashValue(ItemDefinition)` 逐欄 hash，**靠不寫 `ground.color` 把顏色排除**（`ContentHash.cpp:69-81`）；`RulesDigest` 的物品部分＝件數＋每種的 `HashValue`，照表的順序（`Rules.cpp:332-333`），tag `gyo.object_fps_pvp.rules/11`（`Rules.cpp:29`）。
  - 顏色怎麼到畫面：Sim World 的 `GameRules.items[i].ground.color` → `GroundItemSnapshot.color`（`GroundView.cpp:64`）→ Frame World 的 `Mesh3d`（`GroundView.cpp:87`）。也就是說，**Match 也載入了只有畫面用的顏色**。
  - 提示：`InteractionPrompt{target, text}`（`ClientWorld.hpp:396-400`），每種各寫各的日文字串：門 `InteractionView.cpp:88`、撿起 `GroundView.cpp:40-41`（`"[E] 拾う " + id + " ×" + count`，名字是物品 id）、出發門 `FixtureView.cpp:24-27`、商人 `FixtureView.hpp:50`、倉庫 `FixtureView.hpp:57`。HUD 一個 sprite，準心下方 60 px、28 px（`ClientWorld.cpp:1306`、`:3627`）。
  - 倉庫頁：`ItemText(item.item, …)` 顯示物品 id（`ClientWorld.cpp:2312-2316`、`:2348-2350`、`:2371`）。
  - 呈現檔的讀法：`LoadPresentation`（`ClientWorld.cpp:4060-4100`），檔案不在＝那部分不顯示並記一行 `leftOut`；武器的 `viewmodel` 也是只有 Client 在這裡讀（`WeaponRules.hpp` 標頭「only a Client reads them」）。
  - 按鍵與標籤成對的先例：`kCutsceneSkipKey{Space, "Space"}`（`Departure.hpp:59-61`）。互動鍵現在是寫死的 `I::KeyCode::E`（`ClientWorld.cpp:655`）。
- **時間估計**：17.5 小時（`item.json` v4 讀檔與兩個型別 3；每種物品 hash 與 digest 1.5；`ui/` 兩份檔與讀檔 2；焦點卡（System 與 HUD）3；倉庫頁 1；內容檔 0.5；測試 3；D184 突變 1.5；審查處理 1.5；文件與 dev_log 0.5）。超過 1.5 倍（26 小時）或單一問題超過 2 小時就停下回報。

## 1. 先用遊戲講

A 在撤離圖裡，準心移到地上的一盒釘子（2.0 m 內）：

- 現在：準心下方一行「[E] 拾う nail_ammo ×60」（物品 id）。
- 做完：準心下方兩行。第一行「[E] 拾う」（字從 `ui/lines.json` 來），第二行「釘 ×60」（名字從 `nail_ammo/item.json` 的 `name` 來，格式從 `ui/lines.json` 的 `item.count` 來）。放不下時第一行「持ちきれない」。版面（離準心多遠、字級、行距、顏色）在 `ui/focus_card.json`。
- 門只有第一行「[E] 開ける」；商人「[E] 話しかける」；出發門「[E] 出発する（2/4 人）」。
- 倉庫頁的列：「primary: ネイラー（12）」「釘 ×60」，不再是 id。
- 改了某種物品的名字或說明：`rulesDigest` 變，舊 Client 進不了場（同改規則）。改了顏色：digest 不變。

## 2. 範圍

| 代號 | 內容 |
|---|---|
| F1 | `item.json` 版本 4：加 `name`、`description`（文字，進 digest），顏色移到 `look`（視覺，不進 digest）。程式讀成兩個型別（第 3.1 節） |
| F2 | 每種物品一個 hash `ItemDigest`；`RulesDigest` 的物品部分改由它合成（第 3.2 節） |
| F3 | `ui/lines.json`：提示與物品資訊行的 line ID＋樣板（門、撿起、商人、倉庫、出發門；物品的「名字×數量」「名字（發數）」）；讀檔與組字放 `present/UiLines`，I4-ui 沿用（第 3.7 節） |
| F4 | 焦點卡：`InteractionPrompt` 換成 `FocusCard{target, action, info[0..2]}`；HUD 畫動作行＋資訊行；版面數值進 `ui/focus_card.json` |
| F5 | 倉庫頁與撿起提示改用顯示名稱 |
| F6 | 內容檔：五個 `item.json` 升到 4、寫名字；新增兩份 `ui/` 檔 |
| F7 | 測試：讀檔、digest、headless 的 Client 測試（第 5 節） |

**不做**：Engine（換行與 binding 位置是卡 2 `gyo2-ui-wrap-binding` 的）；物品的標籤與效果（研究第 4.5 節只是方向，形狀留給修正值批 S10）；鎖與鑰匙、讀條、action map；背包 tooltip（I4-ui）；對不上時交換每種 hash 的網路訊息（Q3-2 A 定的「之後」）；物品圖示（第 3.1 節）；稀有度與名字的顏色（第 3.1 節）；過場的「[Space] スキップ」（不是互動焦點的提示）；倉庫頁的拒絕訊息等其他日文字串。

## 3. 設計

### 3.1 `item.json` 版本 4 與兩個型別（F1，卡片照源碼判）

```json
{ "version": 4, "id": "nail_ammo",
  "name": { "line": "item.nail_ammo.name", "text": "釘" },
  "slots": ["pocket", "pack"], "stack": 60, "ammo": { "caliber": "nail" },
  "ground": { "size": [0.2, 0.12, 0.15] },
  "look": { "color": [0.75, 0.6, 0.2] } }
```

- `name`（必填）、`description`（選填）：`{line, text}`，照 #361 Q4 的 line ID 約定與 `merchant.json` 的寫法（`Merchants.cpp:36-40`）。整個進 digest（line 與 text 都進）。同一個 line ID 在物品表裡寫了兩種不同的 text，讀檔失敗（line ID 只對一段文字是約定本身）。長度上限照 `kMaxItemIdBytes` 一類常數，實作時定並寫進標頭。
- `look`（選填）：只有視覺。這一批只有 `color`（原 `ground.color`，沒寫時照舊是中灰）。
- **程式的分法**：
  - `ItemDefinition`（規則＋文字）：現有欄位去掉 `ground.color`，加 `name`、`description`。**整個型別都進 hash**，`HashValue` 不再有「這欄不寫」的例外。Match 與 Client 都從 `GameContent` 載入，放在 `GameRules.items`（和現在一樣）。
  - `ItemLook`（視覺）：`color`。**只有 Client 讀**，在 `LoadPresentation` 讀進 `PresentationContent`（同武器的 `viewmodel`：那裡另讀一次武器表，`ClientWorld.cpp:4090-4100`），用物品 id 對應，不靠兩次讀表的順序一致。Match 不再載入顏色。地上物品的畫面照 id 取顏色，`GroundItemSnapshot` 不再帶顏色。
  - `ParseItem` 讀 `look` 以外的部分；新的 `ParseItemLook` 只讀 `look`。檔案裡的一個區塊對應一個型別，看檔就知道哪些不進 digest。
- 比過的分法：

| | 做法 | 為什麼不選 |
|---|---|---|
| X | 照武器：`ItemDefinition{ItemRules rules; ItemLook look;}`，只 hash `.rules`（`WeaponRules.hpp:59-66`） | 所有讀物品欄位的地方都要改成 `.rules.slots` 等，`mutations.json` 的 find 大量失效；Match 仍載入視覺 |
| Y | 照現狀：同一個型別，`HashValue` 逐欄跳過視覺欄位 | 研究第 4.1 節指出的問題：規則欄位忘了寫進 `HashValue` 時兩端無聲不一致，而且看型別看不出哪些不進 |
| **Z** | 兩個型別、兩張表（規則表在 `GameRules`，視覺表在 Client 的呈現） | 選這個：欄位放在哪個型別就決定進不進；Match 只有規則；改動集中在顏色的那條路 |

  別家：Unity Netcode 以型別上的標記決定哪些欄位上網路、序列化器各自算 hash 再組合（`com.unity.netcode/Runtime/Snapshot/GhostCollectionSystem.cs:135-152`）——同樣是「欄位屬於哪一組由定義決定、不靠記得跳過」；Bevy 的資產與它的處理設定分開存（`.meta`），處理器只對資產本身與依賴算 hash（`crates/bevy_asset/src/meta.rs:304-314`）。
- **版本 2、3 不再讀**：五個檔在本 PR 一起升到 4；物品檔只隨遊戲出貨，存檔與名單只寫物品 id（`ItemDefinition.hpp` 標頭），沒有外部產生舊版物品檔的東西。留著舊版讀法就是留著「`ground.color` 在規則區塊裡」的那條路。
- **不加圖示**：研究資產盤點 Q2 已定 A「物品、武器維持文字，到正式地圖再看圖示」（`asset-inventory-research.zh-Hant.md:393-399`、`:452`）。之後加時放進 `look`，不動 digest。
- **不加名字的顏色（稀有度）**：還沒有稀有度；稀有度若之後是標籤（研究第 4.5 節），顏色會是「稀有度→顏色」的一張呈現對照，而不是每種物品各寫一個顏色。焦點卡的資訊行用 `ui/focus_card.json` 的顏色。

### 3.2 每種物品一個 hash（F2）

- `ItemDigest(const ItemDefinition&) -> std::uint64_t`（`ContentHash.hpp`）：自己的 tag（`gyo.object_fps_pvp.item/1`）＋`HashValue(item)`，經 `Digest64`。
- `RulesDigest` 的物品部分：件數＋每種的 `ItemDigest`，**照表的順序**（見 Q1）；tag 升到 `rules/12`。
- 每種的 hash 不另外存（還沒有讀的人：交換明細的訊息之後才做）；要用時對同一張表再算即可。
- 疊數、耐久、剩幾發是狀態，不在 `ItemDefinition`，不進（Q3-2 A）。
- 別家：Unity Netcode 每個序列化器一個 hash，照決定 wire 上索引的順序（先排序）組合，註解 R0「元件不同或順序不同，hash 都要變」（`GhostCollectionSystem.cs:51-65`、`:135-152`、`:1134`）；Bevy 的 `full_hash`＝自己的 hash 依序接上每個依賴的 hash（`meta.rs:304-314`）。

### 3.3 `ui/lines.json`（F3）

```json
{ "version": 1,
  "lines": [
    { "line": "prompt.door.open", "text": "[{key}] 開ける" },
    { "line": "prompt.door.close", "text": "[{key}] 閉める" },
    { "line": "prompt.pickup", "text": "[{key}] 拾う" },
    { "line": "prompt.pickup.full", "text": "持ちきれない" },
    { "line": "prompt.merchant", "text": "[{key}] 話しかける" },
    { "line": "prompt.stash", "text": "[{key}] 倉庫を開く" },
    { "line": "prompt.deploy", "text": "[{key}] 出発する" },
    { "line": "prompt.deploy.together", "text": "[{key}] 出発する（{ready}/{needed} 人）" },
    { "line": "item.count", "text": "{name} ×{count}" },
    { "line": "item.rounds", "text": "{name}（{rounds}）" }
  ] }
```

- 遊戲的程式知道這組 line ID 與每條可用的佔位符；檔裡寫了不認識的 line ID、同一個 line ID 兩次、或用了那條沒有的佔位符：讀檔失敗。沒寫的 line：那個提示不顯示，記一行 `leftOut`（同其他呈現檔的約定，`ClientWorld.cpp:4062-4074`）；整個檔不在也一樣。
- `{key}` 由遊戲填：互動鍵改成和 `kCutsceneSkipKey` 同形的一對（鍵＋標籤 `"E"`），讀鍵與填字用同一個常數。action map（#361 Q6）來了改填綁定的鍵。
- **不進 digest**：介面的字屬於動作、不屬於物品（研究第 4.1 節末），只有 Client 讀。
- 和版面分成兩份檔：之後第二種語言把 `text` 抽成字串表時，換的只有這一份（#361 Q4）；版面數值不跟語言變。
- 檔名叫 `lines` 不叫 `prompts`：這份放的是遊戲介面的所有 line（提示、物品資訊行，I4-ui 再加拒絕原因），用 line ID 的前綴分：`prompt.*`、`item.*`、`refusal.*`。照 #361 Q4「一個 line ID 對一段文字」，一份檔就是之後換語言時的那張字串表。
- 讀檔、line ID 與佔位符的對照、組字放新檔 `present/UiLines.{hpp,cpp}`（純函式，不在 `ClientWorld.cpp`）。認得的 line ID 與每條的佔位符是一張表；之後的批加 line＝在這張表加一列、在檔裡加一行。

### 3.4 焦點卡（F4）

- `InteractionPrompt{target, text}` → `FocusCard{target, action, info}`（`info` 最多 2 行）。換目標時整張清掉（照 `ApplyDoors` 現在的做法，`InteractionView.cpp:149-153`），不會出現舊名字配新動作。
- 各種類的 System 只在焦點是自己的種類時寫（現在的結構不變）：

| 焦點 | 動作行 | 資訊行 |
|---|---|---|
| 門（Match 在送時） | `prompt.door.open`／`.close` | — |
| 地上的物品 | `prompt.pickup`／`prompt.pickup.full` | `item.count`（有疊數）或名字本身 |
| 商人 | `prompt.merchant` | — |
| 倉庫 | `prompt.stash` | — |
| 出發門（Match 在送時） | `prompt.deploy`／`prompt.deploy.together` | — |

  資訊行的第 2 行這一批沒有人寫（鎖的「施錠されている」之後用）；說明文字不放焦點卡（給 I4-ui 的 tooltip）。
- 物品資訊只在交互範圍內，因為焦點本身就是 `InteractionFocus`（Q1 A），不另寫判定。
- HUD：動作行一個 sprite、資訊行兩個 sprite，由上往下排在準心下方；有狀態字時整張不顯示（照 `ClientWorld.cpp:1306`）。資訊行給 `max_width_pixels` 當 text Module 的 `maxWidth`（`TextPicture` 現在傳空的 `LayoutOptions`，`ClientWorld.cpp:466`），長名字換行而不是跑出畫面；HUD 這條路沒有省略號，不在本卡加（Engine）。
- `ui/focus_card.json`：

```json
{ "version": 1, "below_crosshair_pixels": 60, "line_gap_pixels": 4, "max_width_pixels": 480,
  "action": { "text_pixels": 28, "color": [1.0, 1.0, 1.0] },
  "info": { "text_pixels": 22, "color": [0.85, 0.85, 0.85] } }
```

  檔不在：焦點卡不顯示（`leftOut` 一行）。

### 3.5 倉庫頁（F5）

`ItemText` 從物品 id 找物品表裡的 `name.text`，用 `item.count`／`item.rounds` 的樣板組字；表裡沒有那個 id（存檔裡的舊物品）照舊顯示 id。`ItemText` 從 `ClientWorld.cpp`（`:2312`）搬到 `present/UiLines`，倉庫頁、焦點卡、I4-ui 的 tooltip 共用一份。

### 3.6 內容（F6，名字**照提案定案**）

| id | `name.text`（提案） | 依據 |
|---|---|---|
| `nailer_v2` | ネイラー | 商人的台詞與商品名（`merchant.json`） |
| `nail_ammo` | 釘 | 研究第 0.1 節的例子 |
| `patchwood_ak` | パッチウッド AK | id |
| `rifle_ammo` | ライフル弾 | id |
| `pack_basic` | バックパック | id |

`description` 這一批不寫（選填；I4-ui 的 tooltip 有需要時再補內容）。line ID 一律 `item.<id>.name`。

**決定**：照上表。使用者 side chat 2026-12-10「照提案用（先這樣，後續我會加一個物品編輯器來改（要等物品資訊資料化完成））」（主會話核對 transcript 後轉交；HANDOFF `v8-arch-gyo2-1210-473-item-names-and-item-editor`，gyo2 `ac70210ef`）。

名字是資料（`item.json` 的 `name.text`），之後由物品編輯器改（使用者預定、未開卡，前置是本卡）。本卡不為編輯器加任何設計。

### 3.7 給 I4-ui（回應 #474 第 9.3 節）

**tooltip 讀的欄位**

| 要顯示的 | 從哪裡讀 | 沒有時 |
|---|---|---|
| 名字 | `GameRules.items[Item.definition].name.text`（`ItemDefinition`，Match 與 Client 都有） | 必填，不會沒有 |
| 說明 | 同上的 `description.text`（選填） | 那一行不顯示；本批不寫任何說明 |
| 疊數、彈數 | World 的元件（狀態，不在 `item.json`）；組字用 `ItemText`（`item.count`／`item.rounds`） | 不是疊、不是彈匣：只有名字 |
| 顏色 | `PresentationContent` 的 `ItemLook.color`，用物品 id 找（只有 Client） | 中灰 |
| 圖示、稀有度 | 不加（第 3.1 節） | — |

`look.color` 是地上模型的顏色，不是名字的字色。有些顏色在暗底上讀不清（例：釘的 `[0.75, 0.6, 0.2]` 還行，之後的深色物品不一定），所以卡片建議：tooltip 的字色放 I4-ui 自己的呈現檔，`look.color` 要用的話當格子旁的色塊。採不採由 I4-ui 定。

**拒絕原因的 line（I4-ui 在它的批加進 `ui/lines.json` 與 `present/UiLines` 的表）**

- 規則：`ItemRefusal` 每個值一條，line ID＝`refusal.item.` 加列舉名的 snake_case。之後有批加列舉值（例：I4-search 若加 `NotRevealed`，gyo2 現在沒有這個值，`ItemRequests.hpp:63-76` 只有 11 個），同一批照規則加 `refusal.item.not_revealed`。沒寫的 line：不顯示，記 `leftOut`（同第 3.3 節）。
- 字只說發生了什麼，不教玩家怎麼做（同 `ItemRefusal` 的註解，`ItemRequests.hpp:51`）。沒有佔位符。
- 本批不加，因為本批沒有顯示它們的畫面；先加只會留下沒人讀的列。下面的字是提案，I4-ui 動工時可以改（不進 digest）：

| `ItemRefusal` | line ID | text（提案） |
|---|---|---|
| `NoPlayer` | `refusal.item.no_player` | プレイヤーがいない |
| `NotPlaying` | `refusal.item.not_playing` | まだ始まっていない |
| `NotAlive` | `refusal.item.not_alive` | 倒れている |
| `Gone` | `refusal.item.gone` | その物はもうない |
| `OutOfReach` | `refusal.item.out_of_reach` | 手が届かない |
| `NoSuchSlot` | `refusal.item.no_such_slot` | その枠はない |
| `WrongKind` | `refusal.item.wrong_kind` | その枠には入らない |
| `Cycle` | `refusal.item.cycle` | それ自身の中には入らない |
| `TooDeep` | `refusal.item.too_deep` | これ以上深く入れられない |
| `SlotTaken` | `refusal.item.slot_taken` | その枠は埋まっている |
| `BadCount` | `refusal.item.bad_count` | その数には分けられない |

- 疊只併了一部分：`item.left`，text「{count} 個残り」，佔位符 `{count}`（I4-ui 第 4.4 節）。也由 I4-ui 加。
- 語氣照本批的「持ちきれない」：常體、不加句號。I4-ui 已照此修訂（#474 修訂 1，`e94b6dada`）；顏色由 I4-ui 定為名字前的小色塊、字色放它自己的呈現檔。

### 3.8 依狀態換下一按：翻找（對齊 I4-search #475 Q1 C）

上層決定：I4-search Q1 定 C（使用者「照建議，選 C，操作上實際和B差不多，但是成本卻低了好多。」，HANDOFF `v8-arch-gyo2-1210-475-i4-search-q1-c`）：E 開始搜；正在搜這個地上的背包時再按 E 整個撿起；屍體再按 E 不做事。I4-ui（#474 修訂 3）判定這兩段提示屬本卡的 `prompt.*`。

- **機制不加東西**：焦點卡本身不知道種類，也不知道狀態。「這一按會做什麼」由各種類的 System 讀它看得到的狀態來選 line，第 3.4 節的結構本來就是這樣：門讀開關選 `.open`／`.close`，出發門讀 Match 給的人數選 `prompt.deploy`／`.together`。翻找是同一種用法，讀的狀態是自己玩家的 `Searching`（I4-search 4.2：Match 用 `ShowPrivate` 只送給自己的連線，Local 的 World 本身就有）。Match 和 Local 讀同一個 component，提示的程式不分兩者。
- **對照表**（加在第 3.4 節的表後面；「搜的對象」照 I4-search 4.1：地上有 `container` 的物品、I4-death 的屍體）：

| 焦點 | 自己的 `Searching.holder` | 動作行 | 資訊行 |
|---|---|---|---|
| 地上的容器 | 不是它 | `prompt.search`「[{key}] 調べる」 | 名字（同地上物品） |
| 地上的容器 | 是它 | `prompt.pickup`／`prompt.pickup.full`（照現在的「放不放得下」，I4-search 4.8） | 名字 |
| 屍體 | 不是它 | `prompt.search` | 由 I4-death 定（本卡不寫） |
| 屍體 | 是它 | `prompt.searching`「調べている」（沒有 `{key}`：再按 E 不做事，寫鍵會誤導） | 同上 |

  比過的：屍體搜中照舊顯示「[E] 調べる」。不選：再按 E 什麼都不做，畫面卻叫人按。也比過搜中整張不顯示。不選：玩家看不出搜有沒有在進行；進度條是 I4-ui 的，焦點卡只說現在是什麼狀態。
- **誰加這兩條 line**：照第 3.7 節的規則，加行為的那一批加它的 line。本卡先合，`prompt.search`、`prompt.searching` 和表裡的列由 I4-search 加進 `ui/lines.json` 與 `present/UiLines`；I4-search 先合，本卡把它寫死的「[E] 調べる」改成 line。I4-search 第 9.3 節寫的「後合的一方 merge gyo2，照對方的寫法改」跟這條一致。
- **「Tab で中身を見る」不加**（I4-ui #474 第 9.2 節第 16 條交本卡判）：Tab 不論看著什麼都打開背包，它不是對焦點那個東西的互動。焦點卡的動作行只放「這時按互動鍵會發生什麼」，放了 Tab 就變成兩種鍵混在一張卡上。操作說明另找地方（例：之後的操作提示畫面），不在本卡。
- **背包開著時不顯示**（I4-ui #474 第 9.2 節第 17 條）：焦點卡不是 `gyo.ui` 的 canvas，是 HUD 的 `TextPicture` sprite，在 `ShowHud` 裡畫（`ClientWorld.cpp:1305-1306`：現在的條件是「有身體、沒有狀態字」）。「背包開著就不顯示」要在這個條件加一項，不是在 canvas 加 binding。本卡沒有背包畫面，不加；由 I4-ui 在它的批（排在本卡之後）加。已告訴 I4-ui 卡。

## 4. 要你定的

### Q1　物品部分的合成順序：「依 id 順序」怎麼讀（**定案 A**）

**決定**：A。使用者 side chat 2026-12-10「照建議，選 A」（主會話核對 transcript 後轉交；HANDOFF `v8-arch-gyo2-1210-473-focus-card-q1-a`，gyo2 `14a8a80d1`）。

**讀法**：`v8-research-ingame-info-q1-q5` 的「依 id 順序」讀作「依 `definition` 的編號」，也就是物品表的順序。所以 A 就是原決定的內容，不算推翻。第 3.2 節照這個讀法寫。

以下是決定前的說明，留著當理由。

HANDOFF `v8-research-ingame-info-q1-q5` 記的是「`rulesDigest` 的物品部分依 id 順序合成」。卡片照源碼看，這裡的順序必須是**表的順序**（`items/items.json` 的順序），理由：

- World 裡的件用表的索引指物品（`Item{definition}`，`Components.hpp:236-240`），而且這個索引經網路複製（`net.Replicate<Item>`，`PvpWorld.cpp:2133`）。兩端的表順序不同時，Match 送來的 `definition: 3` 在 Client 是另一種物品。
- 照物品 id 字串排序再合成，兩端順序不同時 digest 仍然相等，進得了場，但兩端對同一件是什麼物品看法不同——digest 該擋的正好沒擋到。

| | 選項 | 取捨 |
|---|---|---|
| **A** | 照表的順序（＝`definition` 索引的順序）合成每種的 hash | 和現在一樣是順序相依；順序本身是規則（決定索引）。Unity Netcode 也是照決定 wire 索引的順序組合（第 3.2 節） |
| B | 照 id 字串排序，另外把「id→索引」也 hash 進去 | 結果和 A 等價，多一段 hash；表的順序換了照樣會變 |
| C | 只照 id 字串排序 | 兩端表順序不同時擋不住（上面的問題） |

**建議 A**（已採用，見本節開頭）。

## 5. 測試

- 讀檔：版本 4 的 `name`／`description`／`look`；`name` 缺、line 或 text 為空、同 line ID 不同 text、版本 2／3 被拒；`ParseItemLook` 沒有 `look` 時是中灰。
- digest：改 `name.text`、`name.line`、`description` 都會讓那種物品的 `ItemDigest` 與 `RulesDigest` 變；只改一種時其他種的 `ItemDigest` 不變；換表順序 `RulesDigest` 會變；`look` 不在 `ItemDefinition`。
  - 現有測試 `[pvp-rules-digest-item] the colour is not a rule`（`RuleLayerTests.cpp:243`）的判定要改（顏色不在型別裡了）。照改判定的檢證：守的性質「顏色不進 digest」改由型別保證，新的測試確認 `ParseItem` 讀出的 `ItemDefinition` 不受 `look` 影響、`RulesDigest` 對只差 `look` 的兩份檔相等。
- 呈現檔：`lines.json` 未知 line、重複、未知佔位符被拒；缺的 line 記 `leftOut`；`focus_card.json` 的欄位檢查。
- headless 的 Client 測試（`tests/object_fps_pvp/client/ClientTests.cpp`，現有提示測試改寫）：門、地上物品（名字＋數量、放不下）、商人、倉庫、出發門的焦點卡內容；換目標時清掉；倉庫頁的列顯示名字；`lines.json` 不在時沒有提示。
- 內容：現有的整份內容載入測試照跑（五個 `item.json` 為版本 4）。
- 突變照 D184：突變所在檔在本 PR diff 內的，加上本線新增或改過的；`mutations.json` 裡 find 落在改動行的同一變更更新。重跑可交 Linux（`docker --context gyo-linux`）。
- L1 三平台（draft 手動 dispatch）。

## 6. 模型／檔位與審查

上段（資料格式、digest 組成）。

| 角色 | 模型／檔位 |
|---|---|
| 實作 | Opus／high（本卡） |
| 設計審查 | Opus／high（子 agent，給本宣告與 diff） |
| 純淨 Code Review | Fable／high（`pure-code-reviewer`，prompt 只給 git 範圍；digest 組成屬複雜功能） |

## 7. 先後與協調

- 動工：使用者核准本宣告後，主會話通知（2026-12-10「卡 1 可以動工了」）。E2 #469 已合併；#450 的重構卡（#483）不等，由它動工時 merge gyo2 吸收本卡（HANDOFF `v8-arch-gyo2-1210-card1-before-refactor`）。
- 會碰的 `ClientWorld.cpp` 範圍（照 `e487f7b13`）：`ShowHud` 的提示一行（`:1306`）、HUD 的 sprite 建立（`:3627` 附近）、倉庫頁 `ItemText` 與它的呼叫（`:2312-2371`）、`LoadPresentation`（`:4060-4100`）、互動鍵（`:655`）。另有 `ClientWorld.hpp` 的 `InteractionPrompt` 與 `PresentationContent`。提早動工的話先把這張表交給那兩張卡。
- I4-ui：tooltip 的欄位與拒絕原因的 line 見第 3.7 節（2026-12-09 已直接回 I4-ui 卡）。核准時若改了欄位，再回報主會話轉交。
- 卡 2（`gyo.ui` 換行與 binding 位置）：不碰同一批檔；焦點卡走 HUD 的 `TextPicture`，不用 `gyo.ui`。

## 8. 完成條件

宣告核准 → 前置合併 → 實作 F1～F7 → 測試、D184 突變、L1 三平台綠 → 設計審查與純淨 Code Review 處理完 → dev_log 與本批同一變更 → 把合併前核准要看的項目回報主會話。

## 9. 動工前核准頁

**核准**：使用者 side chat 2026-12-10「核准 #473 動工」（主會話核對 transcript 後轉交；HANDOFF `v8-arch-gyo2-1210-approve-473-start`，gyo2 `ac95be623`）。對象是本節（head `ffd3845c5`），自判的 8 條一條都沒有被否決。

同日 #474 I4-ui 核准，要求格名的翻譯也經 `ui/lines.json`：格名的 line（`slot.<格名>`）由 I4-ui 自己加，分法同 `refusal.item.*`，本卡範圍不變。本卡改的倉庫頁仍照舊顯示格名的原字（`ClientWorld.cpp:2348`），I4-ui Q2 A 會把倉庫頁換成同一套拖放畫面，到時一起換成 line。

**使用者的決定（已清完）**

| 題 | 決定 | 原話與出處 |
|---|---|---|
| Q1 物品部分的合成順序（第 4 節） | A：照物品表的順序（`definition` 編號）。原決定的「依 id 順序」讀作「依 `definition` 編號」，不算推翻 | 「照建議，選 A」（side chat 2026-12-10）；HANDOFF `v8-arch-gyo2-1210-473-focus-card-q1-a` |
| 五種物品的日語名（第 3.6 節） | 照提案：ネイラー、釘、パッチウッド AK、ライフル弾、バックパック；之後由物品編輯器改 | 「照提案用（先這樣，後續我會加一個物品編輯器來改（要等物品資訊資料化完成））」（side chat 2026-12-10）；HANDOFF `v8-arch-gyo2-1210-473-item-names-and-item-editor` |

**卡片照源碼自己判的（核准時可否決）**

1. `item.json` 版本 4：`name`（必填）、`description`（選填）是 `{line, text}`，進 digest；顏色移到 `look`，不進。程式讀成兩個型別 `ItemDefinition`（規則＋文字，整個 hash）與 `ItemLook`（只有 Client 讀，照 id 對應）；Match 不再載入顏色（第 3.1 節，比過 X、Y）。
2. 版本 2、3 不再讀，五個物品檔同一個 PR 升版。不加圖示、不加稀有度顏色（第 3.1 節）。
3. `ItemDigest` 每種一個 hash，`rulesDigest` 物品部分由它照表順序合成，tag 升 `rules/12`（第 3.2 節）。
4. 介面文字放 `ui/lines.json`（前綴 `prompt.*`／`item.*`／`refusal.*`），讀檔與組字、`ItemText` 放 `present/UiLines`；版面放 `ui/focus_card.json`；兩份都不進 digest（第 3.3、3.5 節）。
5. 焦點卡 `FocusCard{target, action, info[0..2]}`，走 HUD 的 `TextPicture`，資訊行用 `maxWidth` 換行（第 3.4 節）。
6. 給 I4-ui：tooltip 欄位與拒絕原因的 line 規則（`refusal.item.<snake_case>`，由 I4-ui 自己的批加）；常體、不加句號（第 3.7 節，I4-ui #474 已照改）。
7. 翻找兩段提示：各種類 System 讀自己的 `Searching` 選 line；屍體搜中「調べている」不寫鍵；line 由本卡與 I4-search 後合的一方加；「Tab で中身を見る」不加；背包開著不顯示的條件由 I4-ui 在 `ShowHud` 加（第 3.8 節，I4-ui #474 已照改）。
8. 既有測試 `RuleLayerTests.cpp:243`「顏色不是規則」要改判定（顏色改由型別保證不進 digest），照「改判定的檢證」附在實作 PR（第 5 節）。

**前置（核准後停下，等主會話通知）**

- 安全屋 E2 #469（`v8-product-expedition-legs`）合併：2026-12-10 已合併（`9093e8aec`）。
- #450 的重構卡（#483）：主會話判本卡不等它（HANDOFF `v8-arch-gyo2-1210-card1-before-refactor`）。
- 2026-12-10 主會話通知動工，merge gyo2（`167c1d5c0`）後動工，第 7 節的行號照 merge 後重讀。

**估時與停止**：17.5 小時（第 0 節）；3.7、3.8 節的增修不加時（拒絕原因與翻找的 line 由別批加；若 I4-search 先合，本卡把它寫死的提示改成 line，約 0.25 小時，在誤差內）。超過 26 小時或單一問題超過 2 小時就停下回報。

**模型／檔位**：上段。實作 Opus／high；設計審查 Opus／high；純淨 Code Review Fable／high（第 6 節）。

**完成時回報**：第 8 節的條件全部做完後，把合併前核准要看的項目回報主會話。

## 10. 審查處理（實作 `4f2596fcd` 之後）

設計審查：Opus 5.5／high（子 agent，給本宣告與 diff）。純淨 Code Review：`pure-code-reviewer`，Fable 5.2／high，範圍 `167c1d5c0..4f2596fcd`。兩份都沒有 blocker，也沒有確定的 bug。

**設計審查**

| 項 | 處理 |
|---|---|
| S1 缺 `prompt.pickup*` 時焦點卡仍寫資訊行 | 改：沒有動作行時整張不寫（第 3.3 節「沒寫的 line 不顯示」）。測試 `[pvp-focus-card-no-lines]`，突變 `fc-pickup-info-without-action` |
| S2 (a)(b) `lines.json`／`focus_card.json` 不在時的 Client 測試 | 加：同一個看著地上箱子的情境，三種呈現（照出貨、沒有 lines、沒有卡的設定）。`[pvp-focus-card-no-lines]`、`[pvp-focus-card-no-settings]`、`[pvp-focus-card-not-drawn]` |
| S2 (c) 物品直接換到別的目標 | 不加：`ApplyDoors` 只要目標變了就整張重設（一個敘述，不分目標種類），「物品→無目標」已測（`[pvp-focus-card-clear]`，突變 `fc-card-kept-on-other-target`）；擺出物品與門相鄰的幾何成本高 |
| S2 HUD 位置沒有直接測 | 不加：HUD 只用圖的數量確認畫了兩行；位置的計算由純淨審查 F5 的整理收窄 |
| S3 `ShowFocusCard` 先動快取才確認 sprite | 改：先取 sprite，沒有就跳過，不動快取 |
| nit `GivenText` 自己拼數量 | 改：走 `ItemLabel`（「釘 ×60」，和倉庫頁一致） |
| nit 根層級不拒絕未知成員 | 改：見純淨審查 F2 |
| nit `InterfaceLines` 是複本、`LineWithTwoTexts` O(n²)、倉庫的拒絕訊息仍是 id | 不改：見 F13、F12；拒絕訊息是 I4-ui 的 `refusal.*` |

**純淨 Code Review**

| 項 | 處理 |
|---|---|
| F1 名字與說明進 digest、`line` 沒有消費者、和 `MerchantLine` 同形 | 不改：「規則與文字進 `rulesDigest`、視覺不進」是使用者的 Q3 A′（HANDOFF `v8-research-ingame-info-q1-q5`）；`line` 是第 3.1 節為翻譯與物品編輯器定的 ID，唯一性就是它的契約。`ItemLine` 與 `MerchantLine` 合成一個型別要改商人檔的讀法，不在本卡範圍，列為後續 |
| F2 一個檔兩個讀法、根層級不拒絕未知成員 | 改一半：兩個讀法都照同一份 v4 成員表拒絕未知成員（`[pvp-item-unknown-member]`，突變 `fc-item-root-unknown-read`）。兩個型別、Client 另讀 `look`、Match 不驗 `look` 是第 9 節核准的第 1 條，不改 |
| F3 自製的佔位符、四處平行的表 | 改：`UiLine::Count` 定 `kUiLines`；行表改成 `constexpr`，`static_assert` 每一列都有 ID；`Say` 入口確認給的佔位符正好是那個 line 的（程式的錯，用 assert）。不改：`{{`／`}}` 的跳脫（出貨的文字沒有字面括號）；HUD 不走 `gyo.ui`（第 2 節，HUD 走 `TextPicture`） |
| F4 `FocusCard` 兼任焦點目標、放在門的 view 裡 | 不改：`FocusCard{target, …}` 是第 9 節核准的第 5 條，沿用 `InteractionPrompt` 的位置；把卡片的註冊與 `WriteCard` 搬成自己的單元列為後續 |
| F5 `ShowFocusCard` 的常數與控制流 | 改：三個 HUD 實體集中成 `kCardLines`，`static_assert` 它的長度＝1＋`kFocusCardInfoLines`。不改：`cardShows` 旗標（`ShowHud` 已到 16 個參數的上限）、`info` 用 vector＋assert |
| F6 文字資料化只做一半 | 改：`GivenText` 走 `ItemLabel`。不改：過場的「スキップ」、倉庫的固定字、按鍵讀 `controls.json`（第 2 節「不做」） |
| F7 快照同時帶 id 與名字 | 不改：名字在 Sim World 解出一次，Frame World 不必再查表；成本是每件一個字串 |
| F8 重複的小工具 | 改：`FocusCard.cpp` 用 `data::Positive`。顏色讀法與 float→byte 的重複是既有寫法，不在本卡收 |
| F9 `ItemDigest` 沒有第二個消費者、tag 是字面值 | 不改存在：每種物品一個 hash 是使用者的 Q3-2 A（之後交換明細用）。改：tag 改成具名常數 |
| F10 `ItemLabel` 兩個 `uint32`、F11 `ItemName` 放在 `present` | 不改：`present` 本來就依賴 `sim`（`HitFeedback.hpp`） |
| F12 `LineWithTwoTexts` O(n²) | 不改：每加一件就查，錯誤能指出是哪個檔；n＝5 |
| F13 呈現內容三條路 | 不改：`InterfaceLines` 讓 `FixtureView`／`GroundView` 的 System 不必依賴 `ClientScreen` |
| F14 小的不一致 | `LineId` 的 `noexcept` 隨 F3 成立（表是 `constexpr`，不再配置）；錯誤訊息的數字照舊 |
| F15 測試 | 不改：圖的數量差的判定承認它依賴其他 HUD 文字不變 |

## 11. 合併前完整重跑（D184 範圍 A）

2026-12-11 在 Linux 主機跑（`container_run.py plan --scope changed-files`，`docker --context gyo-linux`）：head `0dd604509`、base `640120209`，6 段，collect 判 VALID，**477/477 killed**，survived、wrong_failure、stale 都是 0，不必 classify。範圍原本是 478 條，排除 `pvp-character-not-shown`：它的 `client:*` 基準在 gyo2 上就超過 300 秒，#475、#476 也照同樣理由排除。容器與 volume 已清掉。結果在主 checkout 的 `build/evidence/focus-card-a/`。

跟上 gyo2（2026-12-11，merge `802cba616`）：digest 標籤 `rules/14`（gyo2 是 13，本卡後合再加一）；I4-search 寫死的翻找提示照第 3.8 節換成 `prompt.search`（`prompt.searching` 由屍體那一批加，翻找還不認屍體）。只重跑解衝突碰到的突變 3 條（新增 `fc-search-prompt-not-chosen`），3/3 killed；細節見 dev_log〈跟上 gyo2〉。L1：run 48739614988（head `40acc24b0`），`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64`、CI gate 都 success。
