<!-- batch: v8-product-pvp-container-on-object -->

# 物件互動第 2 批：格子與名字放在場景物件上（宣告）

Object_PvP，機制（遊戲層）。研究：`research/interaction-design-research.zh-Hant.md`（以下稱研究文件）。前一批：`v8-product-pvp-opened-target`。

使用者的核心（原話）：「這個東西不應該放在人身上而是應該放在場景物件身上（這個物件是否可以調查，內容物有什麼，會觸發什麼事件）。」

這一批處理「內容物有什麼」。「可以調查、按 E 做什麼」的提示與開畫面是第 3 批，事件綁定是第 4 批。

## 0. 結論

- 現在要知道一個物件有哪些格子，程式先問「你是屍體嗎」「你是寶箱嗎」，再各自算。多一種容器，就要多改幾處程式。
- 改成物件自己帶兩個 component：`Container`（有哪些格子）、`DisplayName`（叫什麼）。翻找、搬東西、背包頁只讀這兩個。
- 做完後，地圖上放一個冰箱只要寫資料：scene 的 `chests` 加一個物件並寫 `"name": "fridge"`，`ui/lines.json` 加一行 `{ "line": "holder.fridge", "text": "冷蔵庫" }`。
- 玩家看到的畫面不變：屍體仍是「死体」，寶箱仍是「宝箱」。
- 不改 `engine/**`、連線內容、存檔。
- 有一處和研究文件不同：物件存的是名字的**代號**，文字寫在 `lines.json`（J1）。

## 1. 現況核對

程式照 master `c69dad0e9` 核對。之後的 `4d46de30c`（尋路）沒有改到這個遊戲。研究照的是 `3e1312400`，兩者之間合併了 #617（屍體按 E）。

路徑省略 `games/object_fps_pvp/`。

| 研究文件寫的 | 現在的位置 | 差別 |
|---|---|---|
| `StandingSlots` 逐種判斷 | `include/object_fps_pvp/world/ItemTree.hpp:62` | 不變，`Corpse` 與 `LootChest` 各一個 `if` |
| `StandingHolders` 逐種 Query | 同檔 `:69` | 不變，兩個 Query |
| 寶箱的格子 | `include/object_fps_pvp/world/Fixtures.hpp:82`、`:92`；`src/world/Fixtures.cpp:61` | 不變 |
| 快照的 `corpse`、`chest` | `include/object_fps_pvp/client/InventoryView.hpp:76`、`:77`；填值在 `src/client/InventoryScreen.cpp:138` | 不變，仍是兩個 bool |
| 右欄標題 | `src/client/InventoryView.cpp:262` 選頁；文字在 `assets/object_fps_pvp/ui/pvp_inventory.json` | 仍是每種容器一個列舉值 |
| 屍體按 E 只開始翻找 | `src/client/InventoryScreen.cpp:541` 附近 | #617 後按 E 會打開畫面。屬於第 3 批的範圍 |

`v8-product-pvp-opened-target` 還沒合併。它加入 `Opened` 與 `HideSearched()`，後者會清掉 `corpse`、`chest`。第 2 批在它合併後的 master 上動工，開工時先重做本節的核對。

## 2. 做法

### 2.1 兩個 component

新檔 `include/object_fps_pvp/world/Containers.hpp`，不引入 scene 的讀取：

```cpp
// Slots numbered from 1, each taking any item.
struct NumberedSlots final { std::uint32_t count = 0; };
// The equipment slots of a character kind.
struct BodySlots final { std::uint32_t character = 0; };

// What a thing in the World holds, searched where it stands.
struct Container final { std::variant<NumberedSlots, BodySlots> slots; };

// What a thing is called: a name's id. Its text is the Client's (ui/lines.json holder.<id>).
struct DisplayName final { std::string id; };
```

- `StandingSlots(rules, holders, id)` 的簽名不變，內容改成只讀 `Container`。`StandingHolders` 剩一個 Query。呼叫它的翻找、搬東西、背包頁不用改寫法。
- 兩個 component 由遊戲核心登記，每個 World 都有，和現在的 `LootChest` 相同。它們不複製，所以連線的協議不變。
- 編號格的清單與上限 24（`kMaxChestSlots`）從 `Fixtures` 搬到這個檔。
- 只有兩種格子來源，用 `variant`，不做可擴充的登記表。

### 2.2 誰放上去

- **寶箱**：讀 scene 時放。`LootChest` 只留 `shape` 與 `table`，格數只存在 `Container` 一處。`FillChests` 改從 `Container` 讀格數。
- **屍體**：`PoseCorpses` 放，和 `Interactable` 同一處、同一步。Match 與 Client 各自從已經同步的 `Corpse::character` 推出來，所以不必多送資料。

屍體從生成到下一個固定步的 `First` 之間沒有 `Container`。同一段時間也沒有 `Interactable`，所以不能對它按 E。例外是 Client 重連：翻找狀態和屍體可能同一次收到，右欄會晚最多一個固定步出現。這是讀程式推得的，動工時用測試確認。

### 2.3 資料格式

scene 的 `chests` 多一個選填欄位：

```json
{ "at": [3, 0, 5], "yaw": 0, "size": [0.8, 1.8, 0.7], "color": [0.8, 0.8, 0.8],
  "slots": 8, "table": "food", "name": "fridge" }
```

上面的數值與表名是示意。`ui/lines.json` 對應一行：

```json
{ "line": "holder.fridge", "text": "冷蔵庫" }
```

- `name` 是 a 到 z、0 到 9、底線組成的代號，最長 32 字。省略時是 `chest`。
- 屍體的代號是 `corpse_<角色的資料夾名>`，玩家的是 `corpse_player`。
  （2026-12-30 起不用：使用者定屍體的名字和怪物資料放在一起，改寫在 `character.json` 的 `corpse_name`，見 [怪物掉落的宣告](pvp-monster-loot-declaration.zh-Hant.md)第 3.2 節。寶箱等 scene 物件照舊用代號。）
- 出貨的 `lines.json` 加兩行：`holder.chest`「宝箱」、`holder.corpse_player`「死体」。
- 選填欄位不升 scene 的版本（`games/object_fps_pvp/docs/scene-format.zh-Hant.md` 的規則）。該文件第 6.1 節補上 `name`。
- 正式地圖不加冰箱。冰箱只在測試用的 scene 裡。

**`sceneDigest`**：格數照舊要收，因為兩端格數不同時不能連線。格數搬到 `Container` 後，讀寶箱的程式要另外把它算進去。`name` 不收，因為它只影響畫面，和過場的 `cutscene` 相同。digest 的數值會變，但兩端用同一版，沒有影響。

### 2.4 背包頁

- `InventorySnapshot` 拿掉 `corpse`、`chest`。`searched` 那一塊多一個選填的「站著的容器」：名字代號，以及格子是不是照身體排。清掉 `searched` 就一起清掉，`HideSearched()` 不必再清兩個 bool。
- `stash` 保留。倉庫是存檔的頁，不是場景物件。
- `inv_page` 的值從 `worn、corpse、chest、ground、stash` 改成 `worn、standing、ground、stash`。
- 右欄標題在 `standing` 時改由新的 binding `inv_standing_name` 顯示文字；其他三種仍用 UI 文件裡的固定文字。位置、字級、顏色不變。名字太長時以省略號結束。
- 身體版面的條件從「是屍體」改成「格子是 `BodySlots`」。

### 2.5 錯誤情況

| 情況 | 結果 |
|---|---|
| `name` 不是字串、是空的、太長、有不允許的字元 | scene 讀取失敗，訊息指出是哪個物件與哪個欄位 |
| `lines.json` 沒有對應的 `holder.` 行 | 照常載入，啟動時記一筆 warning，右欄標題空白。和 `slot.` 行的現行做法相同 |
| 屍體的角色種類不在清單裡 | 空的格子清單，和現在相同 |
| 物件沒有 `Container` | 不能翻找，和現在「不是屍體也不是寶箱」相同 |

為了列出缺的行，scene 讀取結果（`SceneData`）多一份它用到的名字，做法和 `timelines` 相同。屍體只檢查有裝備格的角色。出貨內容不缺行，由測試確認。

## 3. 自己判的

- **J1：存代號，不直接存文字。** 研究文件寫的是文字直接放在 scene 與角色資料。比過三種：
  - A 直接寫文字：只改一個檔；但同一個名字每個物件都要寫一次，畫面文字會進 Match 的 World，換語言時要改 scene。
  - B 在 scene 寫 `{line, text}`：和物品名字的寫法相同；但仍要重複寫文字。
  - **C 代號，文字在 `lines.json`（採用）**：和格子名稱 `slot.` 的現行做法相同，也不必改 `character.json`，避開怪物本體的衝突。代價是新名字要寫兩個資料檔，代號打錯要看 log 才知道。
- **J2：`DisplayName` 不進 digest。** 名字不同只影響自己看到的字。
- **J3：只處理容器的名字。** 門、撤離點、地上物品的提示文字留給第 3 批。
- **J4：當上段處理。** 這一批動到 scene 的資料欄位與權威端的翻找判斷。

## 4. 不做

- 不收 `FixtureKind`，不動提示與開畫面的條件（第 3 批）。
- 不做 scene 的事件綁定（第 4 批）。
- 不改倉庫、身上背著的背包、地上物品的格子來源。
- 不改寶箱的填裝、重擲與戰利品表。
- 不加冰箱的模型，不改正式地圖。

## 5. 和別的分支重疊

第 2 批本身不改 `ClientExchange.hpp` 與 `FixtureView.cpp`，這兩個檔要到第 3 批才動。`ClientWorld.cpp` 預期不改。

| 分支 | 重疊的檔 | 處理 |
|---|---|---|
| 寶箱卡 `claude/pvp-opened-target` | `InventoryScreen.hpp`、`InventoryScreen.cpp`、`ClientTests.cpp`、`mutations.json` | 它先合併。`HideSearched()` 清兩個 bool 的部分由這一批拿掉 |
| 寶箱卡 `v8-product-pvp-own-drop-known` | 預期是 `MoveItems`、`Search`、測試、`mutations.json` | `StandingSlots` 簽名不變，誰先都可以，後到的解衝突 |
| 寶箱卡 `v8-product-pvp-hurt-closes-inventory` | 預期是 Client 關頁的程式、`ClientTests.cpp`、`mutations.json` | 同上 |
| 控制台 #603 `claude/pvp-settings-page-f8a414` | `ClientTests.cpp`、`mutations.json`、測試的 CMake | 都是各自加段落。和第 3 批另有 `ClientExchange.hpp` 的重疊 |
| 撤離 #596 `claude/pvp-extraction-survival` | `lines.json`、`UiLines.hpp`、`UiLines.cpp`、`ClientTests.cpp`、`mutations.json` | 兩邊都是加行，保留兩邊。`FixtureView.cpp` 的重疊在第 3 批 |
| 怪物本體 `claude/pvp-monster-body-match` | `SceneKinds.hpp`、`PvpWorld.cpp`、`scene-format.zh-Hant.md`、`CharacterKindTests.cpp`、`ClientTests.cpp`、`mutations.json` | 它加怪物出生點，這一批加名字清單，保留兩邊。文件的節號照先合併的 |
| 怪物本體 `claude/pvp-monster-body-client` | 上列各檔 | 同上。它新增的角色沒有裝備格，不會被報缺名字 |
| 背包 `claude/pvp-inventory-fullscreen` | `pvp_inventory.json` 整檔重新縮排，另有 `InventoryScreen.hpp`、`InventoryScreenTests.cpp`、`ClientTests.cpp`、`mutations.json` | **brief 沒列到。** 建議它先合併，這一批在新縮排上改；反過來它要整檔重做 |

`mutations.json` 用 `tools/merge_step.py catalogs` 核對。寶箱卡後兩個 PR 的檔案是照題目推測，還沒有分支可看。

## 6. 後面的卡撐不撐得住

- **怪物屍體（M4）**：撐得住。`research/monster-ai-research.zh-Hant.md` 第 6.2 節定了怪物和玩家用同一種屍體，所以它會自動得到 `Container` 與名字。M4 要在角色資料寫格子，並加一行 `holder.corpse_<種類>`。有兩件事要由 M4 處理：
  - `LeaveOnCorpse` 現在收玩家的身體，怪物用的是另一種 component。
  - 身體版面只畫玩家有位置的格子，其餘最多顯示 6 格。怪物的格子更多時，讓 `PoseCorpses` 改放 `NumberedSlots`，背包頁會用一般的格子排。
- **背包小視窗（`v8-product-pvp-pack-window`）**：撐得住。沒背著的背包是物品，格子來自物品定義，走 `ItemTree` 原本的路，不經過 `Container`。兩批都會改 `ItemTree.hpp`、`InventoryView`、`InventoryScreen.cpp`、`pvp_inventory.json`，它排在這一批之後，照新的寫法接。

## 7. 批次表的相關列

來源是 `rebuild-batch-plan.zh-Hant.md`（分支 `claude/handoff-1224` 的版本）。

〈後續小事〉：

| 列 | 判定 | 理由 |
|---|---|---|
| `LootChest` 與 `FixtureShape` 搬到不含 scene 讀取的 header，「開了什麼」改 enum | **這次做，做法不同** | 目的是 `ItemTree.hpp` 不再引入 scene 讀取。它改引入 `Containers.hpp` 就達成，不必搬那兩個型別。兩個 bool 由一個選填值取代，不需要 enum。`ClientExchange.hpp` 仍引入 `Fixtures.hpp`，由第 3 批處理 |
| `GameRules` 的角色複本改成每實體 | 不做 | 影響玩家的移動與數值，觸發條件是怪物本體合併後 |
| `CarriedIn` 和 `ItemTree` 重複 | 不做 | 那是存檔與連線清單的走訪，不讀站著的容器 |
| 同一個 Query 型別有兩個名字 | 不做 | 在 `Wielding.hpp`，與容器無關 |
| I4-search 測試的結構 | 不做 | 這一批只加測試，不改測試的共用工具 |
| 翻找「移動就停」 | 不做 | 是玩法，等試玩 |
| I4-death 剩下的怪物屍體 | 不做 | 屬於 M4，見第 6 節 |
| T2 屍體焦點卡的資訊行 | 不做 | 要先問使用者寫死者名字或固定字。這一批只搬右欄標題，字不變，不替這題作答 |
| I4-ui 的色塊與說明框字色 | 不做 | 不動說明框 |
| #474 剩下的幾項（中性名字、通用機制搬進 Engine、每份快照的成本） | 不做 | 會改 Engine 或整個背包頁的結構 |
| 倉庫格數上限 | 不做 | 要先由使用者決定 |
| Client 三份「最新值加序號」、倉庫頁與 Tab 的重複 | 不做 | 排在背包的「整理、重量」 |
| 背包新版面留下的四件 | 不做 | 拆檔會和三條分支衝突 |
| 換槍時 Client 早一個 frame | 不做 | 屬於武器的預測 |
| HUD 與結算文字搬進資料檔 | 不做 | 這一批只加容器的名字 |
| 屍體按 E 的 6 條測試缺口 | 不做 | 已排給 `v8-product-pvp-own-drop-known` |
| 四份 SplitMix64 | 不做 | 不動擲骰 |

〈觀察中〉：

| 列 | 判定 | 理由 |
|---|---|---|
| 過場 `seen late` 偶發失敗 | 不做 | 同在 `ClientTests.cpp`，但原因在輸入的時序 |
| 整頁改排成 `expand` | 不做 | 背包頁由 `v8-product-pvp-inventory-fullscreen` 處理 |
| 說明框翻到另一側的測試缺口 | 不做 | 不動說明框 |
| 寶箱的外觀 | 不做 | 條件是有模型時 |

## 8. 測試與突變

新的測試：

- 測試用 scene 放一個 `"name": "fridge"` 的箱子，在單機與連線都能按 E 翻找，右欄標題是「冷蔵庫」。沒寫 `name` 的是「宝箱」。
- 一個只帶 `Container` 的實體，不是寶箱也不是屍體，也能翻、拿、放，背包頁顯示它的格子。
- 兩種角色的屍體，格子與名字各自來自自己的種類；Match 與 Client 得到相同結果。
- 重連時翻找中的屍體，右欄在下一個固定步內出現。
- 格數不同時 `sceneDigest` 不同；只有 `name` 不同時相同。
- `name` 的每種錯誤都讀取失敗，並指出物件。
- 缺 `holder.` 行會被列出；出貨內容不缺。

要改判定的測試：

1. **守的性質**：打開屍體、寶箱、地上容器時，標題各自正確；格子來自物件自己。
2. **要改的**：`[pvp-chest-title]` 與屍體頁測試裡 `inv_page` 等於 `chest`、`corpse` 的判定，改成等於 `standing` 且標題文字是「宝箱」「死体」。`[mb-kind-corpse-slots]` 與 `[mb-kind-unknown]` 從呼叫 `CorpseSlots` 改成呼叫 `StandingSlots`。
3. **放寬的**：`inv_page` 不再分得出屍體與寶箱。
4. **收緊的**：改成比對玩家實際看到的文字；角色種類的測試走正式的路徑。
5. **放寬的部分由誰守**：標題文字的判定，以及身體版面的既有測試。檢證者照這五點用實際資料確認。

既有的突變一條都不刪，保留 id，只改寫找的字串與預期。預期改寫約 14 條，主要是 `pvp-chest-not-standing`、`pvp-chest-slots-*`、`pvp-chest-digest-no-slots`、`pvp-chest-title-ground`、`pvp-corpse-*`、`pvp-i4cs-*`。

新的突變約 7 條：屍體不放 `Container`、屍體都用第一種角色的格子、忽略 `name`、`name` 進 digest、不檢查 `name` 的字元、不列出缺的行、背包頁把身體格當一般格。

實機：不需要測試卡，因為畫面不變。右欄標題的位置與字由 CI 上的畫面測試確認。

## 9. 估計、停止條件、檔位

| 項目 | 行數（新增＋刪除） |
|---|---|
| 程式 | 約 230 |
| 資料與文件（不含這份宣告） | 約 90 |
| 測試 | 約 200 |
| 突變清單 | 約 180 |
| 合計 | 約 700 |

不到 2,000 行，一個 PR。

遇到下列任一項就停下回報：

- 要改 `engine/**`、連線內容或存檔。
- 合計超過 1,100 行。
- 第 8 節以外的既有測試要改判定。
- 必須刪掉既有的突變。
- 屍體的 `Container` 晚一步放，讓玩家看得到第 2.2 節以外的差別。

| 工作 | 模型／檔位 |
|---|---|
| 實作 | Opus／high |
| 設計審查 | Opus／high |
| 純淨 Code Review（遊戲層） | Opus／high |
| 改判定的檢證 | Opus／high |

段位是上段，理由見 J4。Mac 與 Linux 的建置和突變，動工後先向主會話要時段。

## 10. 要使用者決定的

沒有。J1 和研究文件不同，請主會話審的時候確認。

## 11. 待開卡

沒有新增。第 3 批（提示與開畫面，拿掉 `FixtureKind`）在這一批合併後寫宣告，第 4 批在第 3 批合併後。

## 12. 還沒確認的

沒有建置，也沒有跑測試。以下是讀程式推得的，動工時確認：

- 第 2.2 節重連時晚一步的說法。
- 右欄標題用兩個文字元素疊在同一位置，其中一個是空字串時畫面正常。UI 文件的檢查不擋空的 case。

## 13. 實作時和宣告不同的地方

- **第 2.2 節重連的說法，查證後玩家看不到差別。** 屍體還沒有 `Container` 的那一步，`InventoryOf` 給的「正在翻的內容」是空的，而背包頁要等內容不是空的才打開（`OpenInventory` 的 `Searches`）。所以最多晚一步打開，不會顯示錯的內容。測試只確認 Client 在屍體到達後一個固定步內有 `Container` 與名字，沒有另外做重連的情境。
- **只帶 `Container` 的實體在背包頁的測試**：這一批按 E 開畫面仍看種類（第 3 批才收），所以測試先用寶箱打開，再拿掉 `LootChest`，確認頁面不變；再拿掉名字，確認標題空白、格子還在。
- **編號格的名字從 `chest_N` 改成 `slot_N`**：它不只給寶箱用，這個名字會寫進操作的 log。
- **突變**：改寫 11 條，新增 8 條。「背包頁把身體格當一般格」由改寫後的 `pvp-corpse-unmarked`、`pvp-corpse-one-grid` 守，不另加。
- **角色資料夾名**可以有大寫或 `-`，`holder.` 的代號不行。這種角色的屍體標題會是空白，啟動時記 warning。現有的角色沒有這種名字，不加檢查，寫在 `CorpseNameId` 的註解。
- **第 8 節第 2 點漏列的改判定**：`[pvp-open-one-layout]`（兩處）、`[pvp-opened-again]`、`[pvp-opened-not-stopped]`，以及兩個沒有標籤的 REQUIRE（在 `ClientTests.cpp`，打開寶箱與屍體後確認頁面）。改法和已列的相同：`inv_page` 從 `chest`、`corpse` 改成 `standing` 加標題文字。
- **停止條件「第 8 節以外的既有測試要改判定」由主會話解除**（2026-12-26）：上一點漏列的六處碰到這一條。主會話把 `2c39eafb5` 和 master 逐條比過，改法都和第 8 節寫的一樣，從只比 `inv_page` 變成連標題文字一起比，沒有放寬。
- **第 8 節第 4 點的「玩家實際看到的文字」**：上面這些判定比的是 binding `inv_standing_name` 的值。另外加了兩個判定（寶箱、屍體各一），比對兩個標題元件排版後的文字，元件被拿掉、接錯或兩個同時有字都會失敗。標題的位置沒有測試，由整合版看畫面。
- **`pvp-corpse-unmarked` 的性質換了**：原本是「屍體被當成地上的容器」，現在是「身體被排成一般格子」。原本的性質由 `pvp-chest-title-ground` 破壞（屍體與寶箱現在是同一行程式），屍體那一側由 `[pvp-corpse-parts]` 與 `[pvp-open-one-layout]` 守。
- **`pvp-i4u-search-corpse-left-out`**：它指定的測試原本停在沒有訊息的 REQUIRE，對不上預期的訊息。先替「頁面打開」那個 REQUIRE 加了訊息，但 2026-12-28 的突變（`f07094c1f`）仍然停在它前一行、沒有訊息的「搜到釘子」：頁面沒開，Client 會停止搜尋，所以什麼都搜不出來。改成先確認頁面打開，再確認搜到釘子；兩個條件都不變。
- **2026-12-28 併入 master `1858f2347`**：衝突三個檔（`lines.json`、`UiLines.hpp`、`mutations.json`），兩邊新增的都留。另有兩個既有測試，git 沒有報衝突但合起來會失敗，因為它們還在等 `inv_page` 是 `chest`、`corpse`：`[pvp-hurt-chest]`（受傷關背包頁，兩處）與撤離測試共用的 `BesidePoint`（`[pvp-extract-searched-open]`、`[pvp-extract-searched-either]` 用它的版面名）。改法和第 8 節相同，改成 `standing` 加標題文字。這又碰到停止條件「第 8 節以外的既有測試要改判定」，已回報主會話。
- **受傷關背包頁加驗屍體**：使用者的原話列了「開箱子，調查屍體」，master 的測試只有寶箱。屍體和寶箱現在走同一條路，所以同一個測試也跑一次屍體，標籤不變。
- **`describe` 不用重跑**：說明檔目前只寫門、靶子、拾取物三種（`GameDescription.cpp`），寶箱的 `name` 不在裡面。之後寶箱換成欄位表時，要把 `name` 一起寫進去。
