# 事前宣告：商人批——房間裡的商人、免費可重複的射釘槍組、給的東西寫進 Client 存檔（`v8-arch-gyo2-merchant`）

任務卡（商人批）2026-12-02（主會話開，使用者原話「開商人批」，HANDOFF `v8-arch-gyo2-merchant-card`）。修訂 0。這一階段只寫事前宣告，交使用者核准；核准前不寫實作程式。**實作等存檔批 #404 合併進 `gyo2` 後才動工**（`v8-arch-gyo2-merchant-placement`：商人排在存檔批之後）。作者 Opus 5.5／high。

**讀過的程式**：`gyo2` `f135a30d`（宣告的分支點）；存檔批 #404 head `742ede16`（`claude/gyo2-save-loadout`，實作完、未合併）。本份引用存檔批的程式時寫「#404 `742ede16`」，行號以那個 commit 為準，合併時可能位移；**標「待 #404 合併後確認」的，動工前逐條對**（第 9 節停止條件 2）。

**和統合宣告的關係**：商人批是統合宣告 `inventory-integration-declaration.zh-Hant.md` S9「給物品的人（商人）」的定義者。本份推薦的 A1 要改 S9 的寫法（第 2.2 節關聯表商人那一列、第 4 節最後一列、第 6 節一條）；照統合宣告的規則「改共用形狀先改那一份、交使用者核准」，改前／改後的 diff 在第 8.2 節，核准後由本批的 PR 改進統合宣告。

出處：HANDOFF `v8-arch-gyo2-save-loadout-rules`（新玩家沒有預設裝備；商人給射釘槍＋120 發、賣出價值 0、可重複領）、`-inventory-settlement`、`-dialogue-not-shop`、`-merchant-placement`、`-merchant-card`、`-save-loadout-a`～`-g`、`-save-loadout-approved`、`-save-loadout-keep-seat-approved`、`-game-flow-and-gateway`（房間 World：商人交易、接任務）、`-inventory-i1-d`（子彈物品 `nail_ammo`）、`-inventory-i2-q3`（撿起的放法）、`-linux-hold-1202`；統合宣告 S2、S5、S7、S9、第 2.1 節末（空窗期）；存檔批宣告 `save-loadout-declaration.zh-Hant.md`（#404）第 6.1、6.2、6.9、12.1、13 節；遊戲流程宣告 `games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md` 3.1、3.3、3.7；ink 頁 `ink.zh-Hant.md` 第 1、4 節。

---

## 0. 結論先講

**前提：這是作者能處理的**（遊戲層的資料檔、Client 的畫面與存檔；Engine、Match、net 都不改）。理由見第 2.2 節。

1. **商人放在房間畫面（決策點 A，推薦 A1）**：單人房與多人房同一個畫面（`pvp_room.json` 的 `solo_room`、`room` 兩個 canvas，現在各有一塊「商人／準備中」的面板）。玩家在房間裡找商人拿東西，**給的東西直接寫進 Client 的存檔**；不經遊戲 World、不經 Match、不經網路。單機與聯機走同一條路（存檔本來就在 Client，單機聯機共用一份，`-save-loadout-rules`）。這是使用者的流程「進入房間（和商人交易、接任務）→ 開始遊戲」（`-game-flow-and-gateway`）。和統合 S9 現在的寫法（「生成物品實體、插入 `ItemIn`；這局結果寫回時才寫進『身上』」）不同，要改 S9（第 8.2 節）。
2. **給的東西寫進「身上」，放不下的進「倉庫」（決策點 B，推薦 B1）**：放法和 I2 的撿起同一條規則（`PlanPickup`，I2 Q3 A）：武器放第一個能放的空格；子彈先併進身上同種的疊、再放第一個空口袋；放不下的（格滿了、口袋滿了）**進倉庫**，不丟。所以新玩家拿一次就能直接開打，空窗期在本批合併時結束。
3. **對話與商店分開（決策點 C，推薦 C1）**：本批只做商店，不接 Ink。房間的商人面板按一下＝打開商店頁；「打開商店」是畫面的頁面請求（`state_machine`，遊戲流程宣告 3.7），之後的對話台本只要發同一個請求（`-dialogue-not-shop`：台本最多發「打開商店」事件）。商品是商人的資料檔，和台本分開。
4. **資料檔**：`assets/object_fps_pvp/merchants/merchants.json`（安裝清單，照 `items/items.json` 的形）列 `merchants/<m>/merchant.json`；每個商人有幾個「交易」（offer），每個交易列給的物品（每件＝物品 `id`＋實例狀態，和存檔的一件、scene 擺放點的 `content` 同一個形）。出貨：一個商人、一個交易＝Nailer（彈匣 12 發）＋ `nail_ammo` 60 發 × 2 盒（＝120 發；一盒最多 60，S2 的 `stack`）。**價錢（決策點 D，推薦 D1）**：本批不放價錢欄；沒有代價的交易＝免費；可重複＝不記次數。買賣那一批加代價時，代價是「物品的清單」（錢也是物品，第 3 節）。
5. **digest**：商人資料**不進** `rulesDigest`、不進權威 digest：它只改 Client 的存檔，從不進任何 World；給的東西進遊戲時一律經進場清單，由 Match 的 `PlanCarried` 對自己的表檢查（I1）。資料檔照其他內容檔登記進 `asset_catalog.json`（出貨打包用）。
6. **範圍**：Engine、Match、World、net 都不碰；不改物品定義、scene、模式。估時約 11～14 小時（第 9 節）。Linux 主機本批不用（第 10 節）。

---

## 1. 現況（讀程式與 git）

### 1.1 房間畫面裡的商人位置

- 遊戲流程宣告 3.3（修訂 6）：單人房和多人房同一個畫面（`assets/object_fps_pvp/ui/pvp_room.json`，canvas `room` 與 `solo_room`），商人與任務是「準備中」的面板；第 1 節「不做（只留位置與資料流）：商人、任務」。
- `pvp_room.json` 的 `room`（`merchant` 面板在 `:306`、`merchant_title` `:335`、`merchant_body` `:368`）、`solo_room`（`:925`、`:954`、`:987`）：`merchant` 面板、`merchant_title`「商人」、`merchant_body`「準備中」；沒有按鈕、沒有 action。
- 單人房：`games/object_fps_pvp/src/client/SoloScreen.cpp`（gyo2 `f135a30d`）；#404 `742ede16` 的版本按「開始」時 `ReadSave`，把 `carried` 經 `ScreenChange::carried` 帶進 `SoloGame`（`SoloScreen.cpp:46-53`）。多人房：`src/client/RoomScreen.cpp`（`RoomActions`，`pvp.ready`／`pvp.start`／`pvp.leave`，`:86` 起）；`BuildRoom` 拿 `GatewayContext{dataDirectory, gateway, modes}`（#404 `ScreenBuilds.hpp:63-69`）。
- 畫面跳轉兩層（遊戲流程宣告 3.7）：場景之間換 World（`ScreenRequest`）；同一個場景的頁面用 Engine 的 `state_machine`（`client/Pages.hpp`：現在有 `MenuPage`、`GamePage`）。房間現在只有一頁。

### 1.2 存檔（#404 `742ede16`，待 #404 合併後確認）

- `include/object_fps_pvp/client/Save.hpp`：`PlayerSave{carried, stash, record, entry}`；`carried` 的每件是 `world::CarriedItem{item, slot, rounds, count}`（S7），`stash` 的每件是 `StashedItem{item, rounds, count}`（沒有格）；`RewriteSave(path, change)`＝讀、改、整份寫，讀不了就不寫（`Save.hpp:102`）；`SaveText(failure)`＝玩家看的原因。
- 存檔層不檢查物品 `id` 認不認得、格放不放得下（存檔批 6.1）；進場時由 `PlanCarried` 判（I1）。讀不了的存檔擋下進場、不覆蓋（存檔批 6.1）。
- 進場：單人房按開始時讀（上面）；多人進 `MultiGame` 時讀、上繳（存檔批 6.3）。倉庫現在只會因「進場被拒」而有東西；「身上」↔「倉庫」搬東西的畫面不在存檔批（存檔批 6.9：「之後的批（商人批或整備批，開卡時定）」）。
- 空窗期：存檔批選 D2（訓練圖不寫回），核心 PvP 的第一把槍要從商人來（存檔批第 13 節第 3 點、`-save-loadout-d`）。

### 1.3 物品與裝備欄（gyo2 `f135a30d`）

- `assets/object_fps_pvp/items/items.json`：`nailer_v2`、`nail_ammo`。`nailer_v2/item.json`：`slots: ["primary"]`、`weapon`；`nail_ammo/item.json`：`slots: ["pocket"]`、`stack: 60`、`ammo{caliber: "nail"}`。
- `weapons/nailer_v2/weapon.json`：`rules.magazine.capacity` 12。
- `characters/player/character.json`：`equipment_slots` 六格——`primary`、`secondary`、`pocket_1`～`pocket_4`。
- 訓練圖的擺放點（`scenes/pvp_arena.json:19-27`）：Nailer `rounds: 12`、`nail_ammo` `count: 60` 兩盒——和商人要給的內容相同。
- `world/Carried.hpp:76-77` `PlanInstance`：一件物品＋狀態是否合規（`rounds` 不超過彈匣、`count` 不為 0 且不超過 `stack`…）；I1 的進場清單與 I2 的擺放點共用這一個檢查。
- `world/Pickups.hpp:87-114`、`src/world/Pickups.cpp:70-112` `PlanPickup(rules, held, item, count)`：撿起的放法（I2 宣告 4.5、Q3 A）——不能堆疊的放第一個能放的空格（照角色的格序），沒有就 `NoSlot`；能堆疊的先併進同一物品的疊（照格序、每疊到 `stack` 為止），剩下的整疊放第一個能放的空格，再剩就是 `left`（留在地上），一點都放不下是 `NoRoom`。它只讀 `GameRules` 的 `items`、`slots` 與傳進來的 `HeldEntry` 清單，**不讀 World**。

### 1.4 內容的載入（Client）

- `src/client_main.cpp:671-693`：Client 在啟動畫面後面載入內容——`LoadGameContent`（Match 也讀的那一份：地圖、模式、武器、物品、角色、scene）與 `LoadPresentation`（只有 Client 讀的：第一人稱、聲音…），放進 `ClientContent::Loaded{game, presentation, error}`（`include/object_fps_pvp/client/ClientWorld.hpp:178-189`）。載入失敗＝關窗、顯示原因（`BuildSplash`，`ScreenBuilds.hpp`）。
- 房間畫面拿到的是 `modes`（`ModeChoice` 的清單，從 `GameContent` 推出，`ScreenBuilds.hpp:53-62`）。

### 1.5 Ink

- `plugins/ink` 是 library_only 的 Plugin；**產品現在沒有辦法自己選 `ink`**（`ink.zh-Hant.md` 第 1 節「未解決」：`gyo_product_units` 只收放進 World 的 Plugin；第一個要用 ink 的遊戲開卡時要在「讓產品能選 library_only 的 Plugin」與「給 ink 一個放進 World 的單位」之間選一條）。
- 台本的正式管線（工具烘焙位元組、asset loader 讀）也還沒有（`ink.zh-Hant.md` 第 4 節末「等遊戲要用時再開卡」）。
- 商人台本只是測試資料（`plugins/ink/tests/data/merchant.ink`：`EXTERNAL give_item(item, count)`，台本裡直接扣 `gold`、給東西）。

---

## 2. 前提表

### 2.1 已定的前提（本份不推翻）

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 存檔放 Client，單機聯機共用一份；分「身上」「倉庫」；新玩家沒有預設裝備 | 使用者 `-save-loadout-rules` | 第 4.3 節（給的東西寫存檔） |
| P2 | 商人給一把射釘槍＋120 發，賣出價值 0、可重複領；內容是商人的資料 | 使用者 `-save-loadout-rules` (2)；統合 S9 | 第 4.2 節（資料檔與出貨值） |
| P3 | 商店 NPC 的對話和商品是兩個系統；台本最多發事件（例：打開商店） | 使用者 `-dialogue-not-shop` | 第 4.4 節、決策點 C |
| P4 | 流程：進入房間（和商人交易、接任務）→ 開始遊戲；World＝場景，房間與遊戲分開 | 使用者 `-game-flow-and-gateway`、`-net-connect-target-user` | 第 4.1 節、決策點 A |
| P5 | 120 發＝I1 定的子彈物品 `nail_ammo`，疊數照 S2 的 `stack` | 使用者 `-inventory-i1-d`（D2）；統合 S9 | 第 4.2 節 |
| P6 | 撿起的放法：併疊 → 空格 → 剩的不放 | 使用者 `-inventory-i2-q3`（Q3 A） | 第 4.3 節、決策點 B |
| P7 | 訓練圖這局不寫回；核心 PvP 第一把槍從商人來；商人排在存檔批之後 | 使用者 `-save-loadout-d`；主會話 `-merchant-placement` | 第 0 節第 2 點（空窗期何時結束） |
| P8 | 防作弊在原型階段不考慮；存檔在玩家電腦上可以手改 | 使用者 `-save-loadout-rules`（作弊風險接受） | 第 4.3 節（商人不經伺服器） |
| P9 | Engine 只提供機制；不加誤用的守衛 | AGENTS §1.1、§3；`-no-guards-against-misuse` | 第 2.2 節、第 4.3 節 |
| P10 | 權威 hash 不依賴固定的玩法需求；程式不留內容的預設值 | 使用者 `-authority-hash-not-fixed-needs`、`-weapon-data-a` | 第 4.2 節（數值都在資料） |
| P11 | Linux 主機的工作等使用者說可以 | 使用者 `-linux-hold-1202` | 第 10 節 |

### 2.2 Engine 還是作者

**作者能處理**。商人要的四樣都已經有：畫面（`world_ui` 的文件、`UiAction`、`state_machine` 的頁面，遊戲流程卡做好的）、內容檔的讀法（JSON Module，遊戲自己的 loader）、放法（I2 的 `PlanPickup`，遊戲的）、存檔的讀改寫（存檔批的 `RewriteSave`，遊戲的）。沒有一樣是「只有 Engine 做得到」：沒有新的 World 機制、沒有新的網路需求（A1 下商人不經 Match），也沒有平台差異。

例外：若決策點 C 選 C2（本批就接 Ink），產品要能選 `ink` 這個 library_only 的 Plugin——那是建置機制（`build/cmake/GyoUnitRegistry.cmake`），只有 Engine 側做得到（`ink.zh-Hant.md` 第 1 節），要另寫前提、另交核准（第 7 節 C）。

---

## 3. 成熟方案（源碼；路徑相對 `~/Code/GitHome`）

本機的參考引擎與 ECS 範例都**沒有商店或商人的程式**（`grep -rliE "merchant|shopkeeper|trader"` 在 bevy、flecs、godot、Unity Entities／Netcode、MassSample、lightyear、replicon 只命中無關的字，例 `vendor id`）。所以分三塊對照：「把一批物品放進持有者」「錢是什麼」「台本和遊戲的分界」。

| 問題 | 別家（源碼） | GYO 怎麼取 |
|---|---|---|
| 把一件物品給持有者 | flecs `examples/cpp/game_mechanics/inventory_system/src/main.cpp:133-155` `transfer_item`：有數量的物品，持有者已有同種的就加到那一疊、刪掉來源（`:134-149`），沒有就整件搬過去（`:153-154`）；沒有上限、沒有格子 | 照 flecs「同種併疊、否則整件放」，加上 GYO 已有的格子與 `stack` 上限——就是 I2 的 `PlanPickup`（第 1.3 節）。商人用同一條規則，不另寫一條 |
| 錢是什麼 | flecs 同檔：`Coin` 是一種物品（`:31` `struct Coin : Item`），一疊錢＝一個帶 `Amount` 的實體，放在同一個背包裡（`:304`、`:309`），轉移時照一般物品併疊 | D1／D2 都採「錢也是物品」：之後的代價是物品的清單，不另做存檔裡的餘額（決策點 D） |
| 台本和遊戲的分界 | inkcpp 的 Unreal 整合 `unreal/inkcpp/Source/inkcpp/Public/InkThread.h:179-182` `RegisterExternalEvent(functionName, delegate)`：台本呼叫的外部事件由遊戲綁一個 delegate 處理，台本不知道遊戲做什麼；`InkDelegates.h:40-52` 事件沒有回傳值 | 照它：台本只發事件，商店是遊戲自己的系統（`-dialogue-not-shop`）。GYO 的 ink Plugin 已是這個形（`Dialogue` 把 EXTERNAL 交成指令，作者變成自己的 Message，`ink.zh-Hant.md`「一個例子」）。本批先不接 Ink，打開商店的入口做成頁面請求，台本之後發同一個請求 |
| 按鈕到動作 | Bevy `examples/showcase/game_menu.rs:313` `enum MenuButtonAction`、`:764-775` 按下時照 action 換 state | GYO 的 `UiAction`（字串 id）＋`state_machine` 頁面（遊戲流程宣告 3.7）是同一個形；商店頁照用 |

**沒有源碼、憑公開知識的（未確認）**：塔科夫的商人在藏身處（不在戰局裡）交易，買到的東西進倉庫、要在角色畫面自己裝上身；盧布是倉庫裡的一種可堆疊物品，以物易物的交易收的也是物品。和本份的對照：「商人在戰局外」同 A1；「錢是物品」同 D 的方向；「買到的進倉庫」是 B2 的做法（本份推薦 B1，理由見第 7 節 B）。

**和別家不同的地方**：

1. **買到的東西先進「身上」**（B1）：塔科夫進倉庫。GYO 現在沒有整備畫面（「倉庫」→「身上」），照塔科夫做，玩家拿到槍也帶不進場；放不下的才進倉庫。整備畫面之後若做出來，商人的去處要不要改成倉庫，那時再定（第 7 節 B 的取捨）。
2. **商人不經伺服器**：塔科夫的交易在伺服器。GYO 的存檔在 Client、原型不防作弊（P8），商人只改 Client 的存檔。要防作弊時搬到 Gateway 後面的服務（RC-MC1）。

---

## 4. 設計

### 4.1 商人放在哪裡、怎麼互動（決策點 A，推薦 A1）

- **位置**：房間畫面（`Screen::SoloRoom`、`Screen::Room`）的商人面板。兩個 canvas 的面板各加一個按鈕（文字例「話しかける」），action `pvp.merchant`。
- **商店頁**：房間畫面加頁面 `RoomPage{Main, Shop}`（`client/Pages.hpp`，照 `MenuPage` 的寫法；單人房與多人房各自的 Frame World 都登記）。按 `pvp.merchant` → `RoomPageRequest::Request(Shop)`；商店頁的 canvas 列出這個商人的交易（`fixed_step_list`，一列一個交易，點一列＝拿這個交易；照大廳的房間列表「點一列＝加入」）、一行結果、「戻る」（回 `Main`）。
- **拿的時候**（`MerchantActions`，`Main/Update`、`InState<RoomPage::Shop>`）：照第 4.3 節寫一次存檔，結果寫在結果行。
- **多人房**：商店頁是 Client 自己的頁，和 Gateway 無關（輪詢照舊）；房主按開始、畫面換到 `MultiGame` 時，不管在哪一頁都照常離開（換場景是換 World）。
- **單機與聯機**：同一個頁、同一段程式、同一份存檔。之後進場：單人房按開始時 `ReadSave`（#404 `SoloScreen.cpp:46-53`）、多人進 `MultiGame` 時讀檔上繳（存檔批 6.3）——商人寫進「身上」的東西兩條路都會帶進去，本批不碰進場的程式。

**A1 之後東西怎麼走**（空窗期結束）：

| 路 | 商人之後 | 存檔 |
|---|---|---|
| 單人：房間拿 → 開始 → 撤離（`core_pvp`，`write_back` 真） | 進場時照「身上」生成 Nailer 與兩盒子彈；撤離時寫回 | 「身上」＝帶出來的 |
| 單人：同上但模式不寫回（`sandbox`） | 同上；撤離時不改 | 「身上」＝進場那份 |
| 聯機：房間拿 → 開始 → 上繳 → 遊戲 | 存檔批的上繳、收據照舊 | 收據時「身上」清空；之後離開＝死亡＝全丟（「這局結束」的規則還沒有，存檔批 G1） |
| 聯機死了或離開之後 | 回大廳、進房間再拿一次（可重複） | 照第 4.3 節 |

### 4.2 商人的資料檔

- **安裝清單**：`assets/object_fps_pvp/merchants/merchants.json`

```json
{ "version": 1, "merchants": ["outfitter/merchant.json"] }
```

- **商人**：`assets/object_fps_pvp/merchants/outfitter/merchant.json`

```json
{
  "version": 1,
  "id": "outfitter",
  "name": "商人",
  "offers": [
    {
      "id": "nailer_kit",
      "name": "ネイラー一式（無料）",
      "items": [
        { "item": "nailer_v2", "rounds": 12 },
        { "item": "nail_ammo", "count": 60 },
        { "item": "nail_ammo", "count": 60 }
      ]
    }
  ]
}
```

- **欄位**：`id`（穩定的名字；現在只用來在讀檔錯誤裡指出是哪一個）、`name`（玩家看的）、`offers`（至少一個）。每個交易：`id`（同一個商人裡不重複）、`name`（商店頁那一列的字）、`items`（至少一件）。每件＝物品 `id`、`rounds`（有彈匣的武器）、`count`（可堆疊的），0 的欄不寫——**和存檔「倉庫」的一件（`StashedItem`）、scene 擺放點的 `content` 同一個形**；一件＝一個實例（一盒子彈一件），所以 120 發寫成兩盒 60。
- **讀**（`LoadMerchants(root, const GameContent&)`，Client 的程式庫）：清單、商人檔讀不了或 JSON 壞了；`version` 不是 1；缺鍵、型別不對、多出不認得的鍵；`offers`、`items` 是空的；同一個商人裡交易 `id` 重複；兩個商人同 `id`；**物品 `id` 不在物品表**；**實例不合規**（照 `PlanInstance`：`rounds` 超過彈匣或給了沒有彈匣的、`count` 為 0 或超過 `stack` 或給了不能堆疊的）→ 讀取失敗，原因寫明檔名與哪一件。檢查物品要用物品表，所以在 `LoadGameContent` 之後讀。
- **放哪**：只有 Client 讀。`ClientContent::Loaded` 加 `merchants`（`std::shared_ptr<const MerchantContent>`），`client_main` 的 `content->load` 在 `LoadGameContent`、`LoadPresentation` 之後讀；讀不了＝內容載入失敗（和其他內容檔一樣關窗、顯示原因，`BuildSplash`）。房間畫面從 `ClientContent` 拿（`BuildSoloRoom`、`GatewayContext` 加一個欄，照 `modes` 的傳法）。Match 不讀。
- **digest**：不進 `rulesDigest`、不進 `characterDigest`、不進權威 digest。理由：商人資料只決定「Client 的存檔裡多了什麼」，從不進任何 World；給的東西要進遊戲，一律經進場清單，由 Match 對它自己的表做 `PlanCarried`（I1）——兩端商人資料不同，結果也只是各自的存檔不同，和「存檔可以手改」同一級（P8）。`asset_catalog.json` 照其他內容檔登記兩個檔（`type: text`），出貨打包才帶得到。
- **選哪個商人**：現在只有一個；房間的面板對到清單的第一個商人（之後多個商人時，面板與商人的對應由那一批定）。

### 4.3 給的東西怎麼進存檔（決策點 B，推薦 B1）

- **一次拿＝一次 `RewriteSave`**（#404 的讀、改、整份寫；`record`、`entry` 不動）。存檔讀不了 → 不寫（不覆蓋讀不了的檔，存檔批 6.1），結果行顯示 `SaveText` 的原因。
- **放法**（`GiveOffer(rules, save, offer) → GiveResult`，純函式）：交易的每件照清單順序：
  1. 存檔的 `carried` 轉成 `PlanPickup` 讀的 `HeldEntry`：格名 → 角色的格序；物品 `id` → 物品表的索引；`count` 照抄。**不認得的件**（物品 `id` 不在表、或格名不在角色的格裡）：認得格名的照樣算「這格有東西」，但不和任何一件併疊；格名不認得的不佔格（它進場時本來就會被 `PlanCarried` 拒掉）。
  2. `PlanPickup` 決定放哪：併進哪幾疊、放哪一格、剩多少。
  3. 照計畫改 `carried`：併疊的件加 `count`；放進空格的新增一件（格名、`rounds`、`count`）。
  4. **放不下的進倉庫**：`NoSlot`（武器沒有空格）、`NoRoom`（子彈一點都放不下）整件進 `stash`；`left`（剩的發數）成為倉庫裡的一件 `{item, count: 剩的}`。不丟、不複製。
- **結果**（`GiveResult`）：每件去了哪（格名，或倉庫）。結果行照它寫，例「ネイラー → 主武器、釘 60 → ポケット1、釘 60 → ポケット2」「ネイラー → 倉庫（主武器が埋まっています）」。
- **出貨值重複拿的樣子**（空存檔起算）：第 1 次 Nailer → `primary`、兩盒 → `pocket_1`、`pocket_2`；第 2 次 Nailer → 倉庫（`primary` 有了，Nailer 只能放 `primary`）、兩盒 → `pocket_3`、`pocket_4`；第 3 次起 Nailer、兩盒都進倉庫。身上已有 30 發的一盒時，60 發先補到 60、剩 30 放下一個空口袋。
- **可重複**：不記拿過幾次（P2）；存檔裡沒有商人的欄位。
- **`entry` 還在時**（聯機的上繳還沒收據）：照遊戲流程，有 `entry` 時啟動就進 `ResumeMatch`、進不了房間（存檔批 17.4）；只有同一個資料目錄同時開兩個 Client 才碰得到，那是存檔批已列的不支援（12.1「沒有檔案鎖」）。不加檢查（P9）。
- **不碰 World**：不生成物品實體、不插 `ItemIn`、不經 Match。物品實體只在進場時由 I1 的入口生成（S7），和存檔裡其他東西一樣。

### 4.4 對話與商店的分界（決策點 C，推薦 C1）

- **C1（推薦）**：本批只做商店。房間面板的按鈕 → 打開商店頁（`RoomPageRequest::Request(Shop)`）。商店頁只讀商人的資料檔、只寫存檔；它不知道是誰打開它的。
- **之後接對話時**（另一批）：面板的按鈕改成打開對話；台本的 EXTERNAL（例 `open_shop()`）由作者的 System 變成同一個 `RoomPageRequest::Request(Shop)`（inkcpp `RegisterExternalEvent` 的形，第 3 節）。商店頁、資料檔、`GiveOffer` 都不改；台本裡不寫商品、不扣錢、不直接給東西（`-dialogue-not-shop`；測試台本 `merchant.ink` 的 `give_item`／`gold` 是 spike 的示範，不是遊戲的寫法）。
- **取捨**：使用者原話是「可以和商人對話，對方會給一把射釘槍和 120 發彈藥」（`-save-loadout-rules` (2)）。C1 下本批沒有對話，只有「話しかける」按鈕直接進商店——字面上的「對話」留給之後。

### 4.5 價錢（決策點 D，推薦 D1）

- **D1（推薦）**：本批的交易沒有價錢欄；沒有代價＝免費。買賣那一批要收代價時，在交易加選填的 `cost`（物品的清單：錢也是物品，flecs 的 `Coin`、塔科夫的盧布），從存檔扣；這是加欄，現有的資料檔不必改。「賣出價值 0」見第 11 節（兩種讀法都和本批不衝突）。
- D2、D3 見第 7 節。

### 4.6 範圍的限界（本批不做）

- 「身上」↔「倉庫」的整備畫面（B2 才做）。
- 對話、Ink（C2 才做）。
- 價錢、買、賣、錢（D2 只做「代價」的格式與扣除）。
- 遊戲 World 裡的商人 NPC（A2 才做）。
- 任務（房間的另一塊面板）。
- 一個商人以外的對應（多商人時面板怎麼選）。

---

## 5. 場景 × 設計的驗證

| 場景 | 結果 | 存檔 |
|---|---|---|
| 新玩家（沒有存檔檔案）在單人房拿一次 | 結果行：三件都進身上 | 新建 `save.json`：`carried` 三件、`record` 0／0 |
| 同上，再按開始 | 進場生成 Nailer（主武器、12 發）與兩盒子彈 | 照存檔批（撤離時照模式寫不寫回） |
| 多人房拿一次，房主開始 | 上繳的清單裡有這三件 | 照存檔批（收據時清空「身上」） |
| 連拿三次 | 第 2 次 Nailer 進倉庫、子彈進口袋 3、4；第 3 次全部進倉庫 | 每次寫一次 |
| 身上已有不認得的物品（舊版存檔留下的）佔著 `primary` | Nailer 進倉庫；不認得的那件原樣留著 | 寫一次 |
| 存檔壞了（讀不了） | 結果行顯示原因 | 不寫 |
| 存檔寫失敗（磁碟滿、沒有資料目錄） | 結果行顯示原因 | 檔案還是舊的 |
| 商人資料檔壞了、或交易列了物品表裡沒有的物品 | 啟動時內容載入失敗，關窗、顯示原因 | — |
| 在商店頁時房主按開始（多人） | 照常進 `MultiGame` | 已拿的已在存檔裡 |

---

## 6. 層次歸屬

| 東西 | 層 | 說明 |
|---|---|---|
| 畫面（UI 文件、`UiAction`）、頁面（`state_machine`）、JSON 讀法、檔案寫入 | Engine／Module（不改） | 只用 |
| `PlanPickup`、`PlanInstance`、物品表、裝備欄 | 遊戲（I1、I2，不改行為） | 只呼叫 |
| `PlayerSave`、`RewriteSave`、`SaveText` | 遊戲（存檔批，不改） | 只呼叫 |
| 商人資料的形狀、`LoadMerchants`、`GiveOffer`、商店頁、`RoomPage` | 遊戲（本批新增） | 規則都在這裡 |
| 出貨的商人與交易（給什麼、幾發） | 遊戲內容（資料） | 程式不留內容的值（P10） |

---

## 7. 要使用者定的（A／B／C／D）

| # | 問題 | 選項 | 推薦與理由 |
|---|---|---|---|
| **A** | 商人放在哪裡（改統合 S9） | **(A1)** 房間畫面（單人房、多人房同一塊面板）；給的東西直接寫 Client 存檔，不經 World、Match、網路<br>(A2) 遊戲 World 裡的 NPC：scene 擺一個商人，按 E 交互；Match 生成物品實體、插 `ItemIn`；要等這局結果寫回才進存檔（S9 現在的寫法）<br>(A3) 兩處都做 | **(A1)**。機制：A1 照使用者的流程「進入房間（和商人交易、接任務）→ 開始遊戲」（`-game-flow-and-gateway`），房間畫面已經留了商人的面板（遊戲流程宣告 3.3）；存檔本來就在 Client，商人只是「改存檔」的另一個來源，單機聯機一條路，不改 Engine、Match、net。A2 的東西要靠「這局結果寫回」才進存檔：單人 `core_pvp` 撤離時會寫回，但**聯機現在沒有「這局結束」**（存檔批 G1）、`sandbox` 不寫回（D2）——聯機拿到的東西帶不出那一局，空窗期在聯機不會結束；還要做 NPC 實體、交互、Match 端的給法與權威判定。取捨：A1 改已核准的共用形狀 S9（「生成物品實體、插入 `ItemIn`；這局結果寫回時才寫進『身上』」→「寫 Client 存檔」，diff 在第 8.2 節）；S9 那段是統合卡的假設，統合第 6 節本來就寫「商人放在哪張圖、怎麼觸發…商人批開卡時定」。戰局裡的商人（撤離圖的交易點之類）之後要時走 A2，見 RC-MC2。證據：`pvp_room.json:306`、`:925`；遊戲流程宣告 3.3；統合 S9、第 6 節；存檔批 G1、D2 |
| **B** | 給的東西放「身上」還是「倉庫」 | **(B1)** 先放「身上」（和撿起同一條規則：武器第一個能放的空格；子彈先併疊、再空口袋），放不下的進倉庫<br>(B2) 一律進倉庫，本批一起做整備畫面（倉庫 ↔ 身上）<br>(B3) 一律進倉庫，整備畫面另開一批 | **(B1)**。機制：現在沒有整備畫面（存檔批 6.9），東西進了倉庫就帶不進場；B1 讓新玩家拿一次就能開打，空窗期在本批合併時結束。放法沿用 I2 的 `PlanPickup`（Q3 A），「身上怎麼收一件物品」只有一條規則；放不下的進倉庫，沒有東西消失。取捨：塔科夫是買了進倉庫、自己裝（B2 的形）；之後做了整備畫面，商人的去處要不要改成倉庫，那時再定（改的只是 `GiveOffer` 的一段）。B2 多約 1.5～2 天（倉庫列表、格子的選擇、搬動的規則與測試）。B3 讓空窗期延到整備批。證據：存檔批 6.9；`Pickups.cpp:70-112`；I2 宣告 4.5 |
| **C** | 要不要接 Ink（對話） | **(C1)** 本批只做商店；面板按鈕打開商店頁；「打開商店」是頁面請求，之後台本發同一個請求<br>(C2) 本批就接 Ink：面板打開對話，台本的 `open_shop()` 打開商店 | **(C1)**。機制：`-dialogue-not-shop` 定了兩者是不同系統，先做哪一個不影響另一個；C1 把兩者的接點（頁面請求）先立好，對話之後接上時商店不改。C2 要先解決「產品不能選 library_only 的 Plugin」（`ink.zh-Hant.md` 第 1 節「未解決」，建置機制，Engine 側的改動，要另寫前提與核准），還要台本的正式管線（同頁第 4 節）與對話畫面；約多 2～3 天。取捨：使用者原話「可以和商人對話…」的「對話」本批沒有，只有一個按鈕直接進商店。證據：`ink.zh-Hant.md` 第 1、4 節；inkcpp `InkThread.h:179-182` |
| **D** | 價錢放不放進資料檔 | **(D1)** 本批不放；沒有代價＝免費；買賣那一批加選填的 `cost`（物品的清單：錢也是物品）<br>(D2) 本批就加 `cost`（物品清單，從存檔扣、不夠就不給），出貨的交易填空<br>(D3) 存檔加一個金額（`money`），交易用數字的 `price` | **(D1)**。機制：現在沒有錢、沒有收錢的交易，`cost` 在出貨的資料裡永遠是空的，扣除的程式只有測試在用；之後加 `cost` 是加欄，不改現有的形。方向先記下：代價是物品清單（flecs `Coin`、塔科夫的盧布），不做 D3 的餘額——錢是物品，才能撿、搜、掉、放容器，和其他物品同一套規則。取捨：開卡交代寫「商人資料檔的格式（給什麼、價錢）」，D1 少了價錢欄，所以交使用者；D1 也意味著買賣那一批要補「付不起」的畫面路徑。D2 多約 2～3 小時（扣哪裡：倉庫先還是身上先、哪一疊先，是新的規則）。證據：flecs `main.cpp:31`、`:304`、`:309`；`-save-loadout-rules` (2) |

### 7.1 本卡照原始碼、命名規範自己判的（隨動工前核准一併核准）

- **資料檔的位置與形**：`merchants/merchants.json` 安裝清單＋`merchants/<m>/merchant.json`（照 `items/items.json`、`weapons/weapons.json`）；version 1；不認得的鍵是錯誤（照其他內容表）。
- **一件＝一個實例**（`{item, rounds, count}`，和倉庫的一件、擺放點的 `content` 同形），120 發寫成兩盒 60：檢查只用 `PlanInstance` 一個；不在讀檔時替作者拆疊。`stack` 改小時資料檔讀不過——和 scene 擺放點同一種失敗，作者改資料。
- **出貨的 Nailer 彈匣 12 發**（滿）：和訓練圖擺放點同值（`scenes/pvp_arena.json:19`）。使用者說的「120 發」指兩盒子彈，彈匣裡的算槍的一部分。是資料值，要改只改檔。
- **商人資料只有 Client 讀、不進任何 digest**（第 4.2 節）。
- **商人資料讀不了＝內容載入失敗**：和其他內容檔同一個處理，不另開「沒有商人也能玩」的路（不加守衛）。
- **不認得的件佔格但不併疊；格名不認得的不佔格**（第 4.3 節）：存檔照原樣保存不認得的件（存檔批 6.1），商人不改它們。
- **放不下的進倉庫**（B1 之下）：和存檔批「進場被拒的件移到倉庫」同一個精神，不丟、不複製。
- **`entry` 還在時不檢查**（第 4.3 節）。
- **商店頁是房間畫面的頁面**（`state_machine`），不是新的場景：換場景是換 World，房間的輪詢與狀態要留著（遊戲流程宣告 3.7）。
- **名字**：`MerchantContent`、`MerchantOffer`、`OfferedItem`、`LoadMerchants`、`GiveOffer`、`GiveResult`、`RoomPage`（`Main`、`Shop`）、action `pvp.merchant`／`pvp.offer`／`pvp.shop_back`、商人 `outfitter`、交易 `nailer_kit`。照 `MenuPage`、`GamePage`、`pvp.*` 的寫法。

---

## 8. Design Invariants、文件的改動

### 8.1 新的 DI 與 RC（草稿；最終文字在合併前核准時定）

- **DI-MC1 商人只改 Client 的存檔**：不生成實體、不經 Match、不經網路；給的東西進遊戲只走進場清單（S7）。守衛：測試 `[mc-give-*]`（只看存檔）、設計審查。
- **DI-MC2 收一件物品只有一條規則**：商人與撿起共用 `PlanPickup`。守衛：測試 `[mc-give-merge]`、`[mc-give-slot-kind]`；突變。
- **DI-MC3 給的東西不消失**：放不下的進倉庫。守衛：`[mc-give-overflow]`、突變。
- **DI-MC4 對話不碰商品**：商店只由頁面請求打開；交易內容只在商人資料檔。守衛：設計審查。
- **RC-MC1**：要防作弊、或錢有真實價值（玩家之間交易）→ 商人搬到 Gateway 後面的服務（伺服器權威），存檔的寫入改由服務回覆。
- **RC-MC2**：要在戰局裡交易（撤離圖的交易點）→ 走 A2 的路：NPC 實體、交互、Match 生成物品，經這局結果寫回進存檔。
- **RC-MC3**：要對話 → 接 Ink，台本發同一個頁面請求（第 4.4 節）。
- **RC-MC4**：有了整備畫面 → 重看 B（商人給的東西進身上還是倉庫）。

### 8.2 統合宣告的改寫（A1 之下；核准後本批的 PR 改）

底稿：`inventory-integration-declaration.zh-Hant.md`（gyo2 `f135a30d`）。

**S9 那一列**（第 91 行）：

- 改前：「商人的資料檔（給什麼、價錢）；和對話台本分開（`-dialogue-not-shop`）：對話最多發「打開商店」事件，交易由商店系統做；給的東西照 S7 的一件生成物品實體、插入 `ItemIn`；120 發＝I1 定的同一種子彈物品（`nail_ammo`），疊數照 S2 的 `stack`」｜讀的：「交互、商店 UI、存檔（這局結果寫回時才寫進「身上」）」｜之後擴充：「倉庫、買賣」
- 改後：「商人的資料檔（`merchants/merchants.json` 列 `merchants/<m>/merchant.json`；每個交易列給的物品，每件＝物品 `id`＋實例狀態，和 S7 的一件去掉格名同形；D 的決定〔價錢〕）；商人在**房間畫面**（不在遊戲 World），給的東西**直接寫 Client 存檔**：照撿起的放法（`PlanPickup`）放進「身上」，放不下的進「倉庫」（B 的決定）；不生成物品實體、不經 Match，進遊戲一律經 S7 的進場清單；和對話台本分開（`-dialogue-not-shop`）：「打開商店」是房間畫面的頁面請求，台本之後發同一個請求；120 發＝`nail_ammo` 兩盒 60（S2 的 `stack`）」｜讀的：「房間畫面（單人房、多人房）、存檔（讀改寫）」｜之後擴充：「代價（物品清單）、賣、整備畫面、戰局裡的商人（RC-MC2）」
- 依實際的 A～D 決定改字（例：B2 時「放進倉庫」、D2 時寫 `cost`）。

**第 2.2 節商人那一列**（第 132 行）：依賴「I1 的 S2、S3、S7；存檔批（這局結果寫回才進存檔）；交互」→「I1 的 S2、S5、`PlanInstance`；I2 的 `PlanPickup`；存檔批的 Client 存檔（`RewriteSave`）；遊戲流程的房間畫面」；提供「S9；照 I1 的子彈物品給 120 發」不變；不做「對話台本的內容」→「對話台本、遊戲 World 裡的商人、整備畫面」。代號「（代號開卡時定）」→ `v8-arch-gyo2-merchant`。

**第 4 節最後一列**（第 189 行）：「商人可重複給、給的東西在這局結果寫回後進存檔」→「商人可重複給、給的東西寫進存檔（身上，放不下進倉庫）、進場時照進場清單生成」。

**第 6 節**（第 230 行）：「商人放在哪張圖、怎麼觸發（NPC 實體、交互、商店 UI）：使用者只定了給什麼，商人批開卡時定」→ 標「已定（`v8-arch-gyo2-merchant` 的 A）：房間畫面」並指向本份。

**第 0.1 節**（第 37 行末句）「之後有了商人，他也可以找商人拿一把射釘槍和 120 發（同一種釘子物品）」：不衝突，不改。

### 8.3 其他文件

- 遊戲流程宣告 `games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md` 第 1 節「不做：商人」、3.3「商人與任務的『準備中』」：加註「商人：`v8-arch-gyo2-merchant`」（不改寫原文，照該檔的改名註記方式）。
- 新頁不開：商人的設計留在本宣告；遊戲的資料格式說明若需要，放 `games/object_fps_pvp/docs/`（實作時看 scene-format 那種說明是否需要一份 merchant-format；預設不開，宣告夠用）。
- dev_log：本批完成時同一變更寫。

---

## 9. 批次、停止條件

```text
v8-arch-gyo2-merchant（#404 合併後開工；一條線、一個 PR：本 draft PR 接著放實作）
├─ 第 0 步 low｜fetch＋merge origin/gyo2（含 #404）；逐條對第 1.2 節標「待 #404 合併後確認」的介面
├─ 第 1 步 high｜商人資料檔、LoadMerchants、ClientContent 接上；讀檔測試（每種錯誤一案）
├─ 第 2 步 high｜GiveOffer（PlanPickup 的轉接、放不下進倉庫）；純函式測試
├─ 第 3 步 high｜房間畫面：RoomPage、商店頁的 UI 文件（兩個 canvas）、MerchantActions、結果行；ClientTests（headless）
├─ 第 4 步 medium｜出貨資料、asset_catalog、統合宣告 S9 的改寫（第 8.2 節）、遊戲流程宣告的註、dev_log；突變（D184）
└─ 第 5 步 high｜設計審查（Opus／high）；純粹 Code Review（Fable／high）；L1 三平台
```

- **上段**：新的資料格式（商人資料檔）、物品進 Client 存檔、改已核准的共用形狀（S9）。
- **模型／檔位**：實作者 Opus／high；審查者（設計審查）Opus／high；純粹 Code Review Fable／high（`pure-code-reviewer`，prompt 只給程式範圍）；檢證者（若有改判定，第 10.3 節）Opus／high。第 0 步的定型工作檔位 low，模型仍是 Opus（上段批次）。
- **跑在哪**：建置、測試、突變在本機 Mac（主 checkout 外的本工作樹）；Linux 主機不用（第 10 節）。
- **估時**：約 11～14 小時（第 1 步 2～3 h、第 2 步 2～3 h、第 3 步 3～4 h、第 4 步 2 h、第 5 步 2 h）。B2 時多 1.5～2 天、C2 時多 2～3 天、D2 時多 2～3 小時。超過 1.5 倍停下回報。

### 9.1 停止條件

1. 要動 `engine/**`、`plugins/**`（含 ink、state_machine、ui）的任何程式 → 停。
2. 第 0 步對到 #404 合併後的介面和第 1.2 節不同（`PlayerSave`、`StashedItem`、`RewriteSave`、`SaveText`、`ScreenChange::carried`、`GatewayContext`、`ClientContent::Loaded`）→ 停，改宣告再交。
3. `PlanPickup` 要改行為才能給商人用（會改 I2 測試的判定）→ 停。轉接（把存檔清單轉成 `HeldEntry`）不算。
4. 要動 Match、遊戲 World（`PvpWorld.cpp`、`Carried.cpp` 的行為）、net 或進場的程式 → 停（範圍外）。
5. 既有測試要改判定、而第 10.3 節沒有那一列 → 停，先補檢證。
6. 要用 Linux 主機 → 停，等使用者說可以（`-linux-hold-1202`）。
7. 估時超過 1.5 倍、或單一問題超過 2 小時 → 停。

### 9.2 和其他批碰不碰到同一批檔

| 批 | 會碰到的檔 | 怎麼處理 |
|---|---|---|
| **存檔批 #404**（實作完、未合併） | `Save.hpp`、`SoloScreen.cpp`、`ScreenBuilds.hpp`、`Screens.cpp`、`client_main.cpp`、`ClientWorld.hpp`、`asset_catalog.json` | 本批在 #404 合併後才實作，不並行改；只呼叫它的介面 |
| **換槍 #384** | `items/items.json`（加 AK、`rifle_ammo`）、`asset_catalog.json`、`ClientWorld.hpp` | 商人資料只列 `nailer_v2`、`nail_ammo`，不依賴 AK；同檔不同處，誰後合併誰 merge（不 rebase） |
| #397、#403、#410 | 不碰本批的檔 | — |

---

## 10. 判定、測試、突變、驗收

### 10.1 新測試（本機＋L1 三平台；標籤 `cpu`）

| 測試 | 驗什麼 |
|---|---|
| `[mc-load-shipped]` | 出貨的商人資料讀得進來，內容＝一個商人、一個交易、三件 |
| `[mc-load-errors]` | 第 4.2 節「讀」的每種錯誤各一案：原因指出檔名與哪一件 |
| `[mc-give-empty]` | 空存檔拿一次：Nailer `primary` 12 發、兩盒 `pocket_1`、`pocket_2`；`stash`、`record`、`entry` 不變 |
| `[mc-give-repeat]` | 連拿三次：第 5 節的樣子；每次的 `GiveResult` 對 |
| `[mc-give-merge]` | 身上有 30 發一盒：補到 60、剩 30 進下一個空口袋 |
| `[mc-give-slot-kind]` | 武器不放進口袋、子彈不放進 `primary`／`secondary` |
| `[mc-give-overflow]` | 格滿、口袋滿：`NoSlot`、`NoRoom`、`left` 都進倉庫，件數與發數守恆（給的總發數＝身上增加的＋倉庫增加的） |
| `[mc-give-unknown]` | 存檔裡不認得的件：認得格名的佔格、不併疊；格名不認得的不佔格；兩者原樣留著 |
| `[mc-save-unreadable]` | 存檔讀不了：不寫（檔案位元組不變）、結果行有原因 |
| `[mc-room-shop]`（ClientTests，headless） | 單人房與多人房：按商人 → 商店頁；點交易 → 存檔寫入、結果行；「戻る」回主頁；單人房之後按開始，`ScreenChange::carried` 帶著這三件 |

### 10.2 突變（`games/object_fps_pvp/docs/mutations.json`；D184：只跑新的與相關的）

| 突變 | 應該被誰殺 |
|---|---|
| 放不下的武器丟掉、不進倉庫 | `[mc-give-overflow]`、`[mc-give-repeat]` |
| `left` 丟掉、不進倉庫 | `[mc-give-overflow]` |
| 不轉接身上的疊（併疊看不到現有的） | `[mc-give-merge]` |
| 不認得的件不算佔格 | `[mc-give-unknown]` |
| 讀不了的存檔照樣寫（當成空存檔） | `[mc-save-unreadable]` |
| 拿過一次就不再給（記住已給） | `[mc-give-repeat]` |
| 讀檔不檢查物品 `id` 在物品表 | `[mc-load-errors]` |
| 讀檔不經 `PlanInstance`（`count` 超過 `stack` 也收） | `[mc-load-errors]` |
| 讀檔收不認得的鍵 | `[mc-load-errors]` |
| 交易 `id` 重複也收 | `[mc-load-errors]` |
| 商店拿東西時改了 `record` | `[mc-give-empty]` |
| 結果寫回時把 `entry` 清掉 | `[mc-give-empty]` |

約 12 條。`PlanPickup`、`PlanInstance` 本身不改，它們的既有突變不重跑（find 不在改動範圍）。整批的完整重跑照 D184 在 PR 線合併前背景跑一次（本機）。

### 10.3 判定的變更

預期**沒有**既有測試改判定：本批不改進場、存檔格式、World。若 `pvp_room.json` 加按鈕讓 ClientTests 既有的「房間畫面元件數」之類的檢查要改，那是畫面的輸入資料、判定不變，實作時列出；判定真的要變就停（9.1 第 5 點）。

### 10.4 驗收

- **L1 三平台**（linux-x64、windows-x64、macos-arm64）：`cpu|shader` 標籤全過、建置沒有警告。
- **本機（Mac）**：上面的新測試、突變、`acceptance_macos.sh` 的流程能從單人房拿到東西再進場（headless）。
- **Linux 主機**：本批不用（沒有 network 測試、沒有核心 PvP A/B——商人不進 World，核心 PvP 的結果不變）。若實作中發現需要，照 `-linux-hold-1202` 停下、等使用者說可以。
- **使用者實機**（可選）：單人房拿一次、進場看到 Nailer 與子彈、撤離後再進單人房看到「身上」還在。

---

## 11. 沒查到、未確認的

- **「出售價值為 0」的讀法**（`-save-loadout-rules` (2) 原話「這把槍和彈藥出售價值為0，可以重複領取」）：(1) 商人賣給玩家的價錢是 0（＝免費）；(2) 玩家賣回給商人只值 0（不能靠重複領來刷錢）。本批兩種讀法都成立：交易免費（D1 沒有價錢欄）、沒有「賣」。賣的那一批開卡時要問清楚是哪一種（(2) 的話，賣價放物品定義或商人的收購表）。
- 塔科夫的商人、盧布、買到的進倉庫：憑公開知識，本機沒有源碼，未確認（第 3 節）。
- Bevy 生態有沒有商店的 crate：本機沒有，未查。
- #404 合併後的介面：以 `742ede16` 讀的，動工前對（9.1 第 2 點）。
- `fixed_step_list` 的一列能不能帶「點一列」以外的第二個動作：本批不需要（一列一個交易、點一列＝拿）；之後一列要有「詳細」「買 N 個」時再看 `ui` 頁。
- 多商人時面板與商人的對應：本批只有一個，不定。

---

## 12. 檢查與核准

- 敵對式檢查：決策點定完後，主會話安排（Opus／high，脈絡分離：只給本稿與使用者的原始要求）。
- 動工前核准：使用者本人；核准的範圍＝A～D 的決定、第 7.1 節的卡片自判、第 8.2 節統合宣告 S9 的改寫。
