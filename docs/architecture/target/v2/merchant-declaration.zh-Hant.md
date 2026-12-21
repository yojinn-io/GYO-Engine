<!-- batch: v2-merchant -->
# 事前宣告：商人批——安全屋的商人 NPC、按 E 交流再打開交易頁、免費可重複的射釘槍組、給的東西寫進 Client 存檔（`v8-arch-gyo2-merchant`）

任務卡（商人批）2026-12-02 開卡（主會話開，使用者原話「開商人批」，HANDOFF `v8-arch-gyo2-merchant-card`）。**修訂 3**（2026-12-04）。這一階段只寫事前宣告，交使用者核准；核准前不寫實作程式。**實作等安全屋第一期的 S1（`-safehouse-base`）合併進 `gyo2` 後才動工**（S1 依賴 #404 存檔批、T、E1，所以這些也都已合併）。作者 Opus 5.5／high。

**修訂 3 改了什麼**：使用者 2026-12-04 看過修訂 2（`bcb39a99`）後定了兩件事（HANDOFF `v8-arch-gyo2-merchant-rev2-e1-b1`，side chat 轉主會話、主會話轉來）。原話依序：「東西先放進「身上」，放不下的掉出來，不要動玩家的倉庫，倉庫的操作只有玩家自己能處理。」；side chat 指出「掉出來」會碰到 D6 A、D5 A 之後：「如果是這樣，給之前就讓商人說，容量不足了，先去整理一下在回來。」；「E1，核准，下一個」。

- **推翻 B1**（放不下的進倉庫；#414 第 7.3 節 S3 列、隨第一期核准）→ 本份叫 **B3**：給之前先用撿起的放法（`PlanPickup`）算一次，**全部放得進「身上」才寫存檔**（寫一次）；放不下就什麼都不給，身上與倉庫都不動，交易頁顯示商人的台詞「容量不足了，先去整理一下再回來」（商人資料的新欄 `no_room`，帶 line ID，和 `greeting` 同寫法）；**商人永遠不碰倉庫**，倉庫的操作只有玩家自己能做（P15）。改了第 0、2、3、4.1～4.3、5、6、7.1、8.1（DI-MC3、RC-MC4）、8.2（S9 的 diff）、9、10、12 節。
- **E 選 E1**：交流頁是固定的一頁（說話者、`greeting`、「取引する」「さようなら」），本批不接 Ink，接點只有 `GamePageRequest(Shop)`。原第 7.0 節併進第 7.1 節「已定」。
- **修訂 3 卡片另加的判斷**（不在上面兩點裡）列在第 7.3 節，等使用者確認。
- 估時不變（拿掉進倉庫的一段、加放不下的台詞與不寫，約相抵）。

**修訂 2 改了什麼**：使用者對骨骼動畫盤點 #423 的 Q4（商人）說：「B，但是可以交流，然後打開交易頁」（HANDOFF `v8-research-anim-inventory-q1-q5`，主會話轉來）。意思：外觀維持盒子，不做佔位模型與動畫；功能上按 E 先和商人**交流**，再從交流**打開交易頁**。修訂 1 是按 E 直接進商店，沒有交流這一步。修訂 2 加上**交流頁**（`GamePage::Talk`）：按 E → 交流頁（商人的名字、一句招呼、「取引する」「さようなら」）→「取引する」→ 交易頁（`GamePage::Shop`，就是修訂 1 的商店頁）。交流頁的內容怎麼來是新的決策點 **E**（推薦 E1：本批用商人資料檔裡的一句招呼，不接 Ink；修訂 3：使用者選 E1）。和交互骨架（門的 E 鍵）、對話研究（#375 `interaction-dialogue-research.zh-Hant.md`）、ink Plugin 的關係寫在第 4.4 節。商人的圖維持盒子（第 4.1 節，原本就是）。

**修訂 1 改了什麼**：修訂 0 暫停過（主會話 2026-12-02：使用者說「商人要重新設計（不光是商人，準備階段都需要重新設計）」，宣告不核准）。安全屋研究 #414 第一期核准後（使用者原話「#414 第一期核准」，HANDOFF `v8-arch-gyo2-approve-414-phase1`），本批成為 #414 第 7.3 節的 **S3**，照它重寫：

- **入口**：修訂 0 的決策點 A（A1 房間畫面／A2 遊戲 World 的 NPC／A3 兩處）整個換掉。商人是**安全屋 scene 裡 `merchants` 組的物件**，玩家看著它按 E，打開**遊戲畫面的商店頁**；和 I2 的門、撿起用同一套 `Interactable`（#414 第 5.2 節）。房間畫面的商人面板拿掉。
- **照原樣**：資料檔（`merchants/merchants.json`、`merchants/outfitter/merchant.json`、交易 `nailer_kit`）、B1（進「身上」，放不下進倉庫；修訂 3 推翻，改 B3）、C1（只做商店）、D1（不放價錢欄）、digest 的判斷（只有 Client 讀、不進任何 digest）。#414 第 7.3 節 S3 列與第 8 節 #411 列寫明照原樣，隨第一期核准。
- **已定**：D5 A——買賣不經 Match，直接改 Client 存檔（HANDOFF `v8-arch-gyo2-safehouse-d5-a`）；D6 A——安全屋裡手上空的、沒有物品實體。
- **單人與多人**：兩邊的安全屋都要能用（Match 的共用安全屋在 Client 的 `Sim` World，單人在 `Solo` World；同一份 scene、同一個商店頁）。
- 依賴從「#404 合併」改成「S1 合併」；第 9 節的批次、停止條件、檔案表與第 10 節的測試、突變照新的入口重寫。修訂 0 的全文在 #411 的 commit `47d599ca` 裡。

**讀過的程式**：`gyo2` `05ec2ede5`（本分支在 `25f913a8c` merge 進來）；存檔批 #404 head `2d1fcc61`（`claude/gyo2-save-loadout`，未合併；`Save.hpp` 和修訂 0 讀的 `742ede16` 相同）；安全屋研究 #414 `ce824fe24`（`claude/gyo2-safehouse-research-3e0811`）第 5.2、6.1、6.2、7.2、7.3、8、9 節。修訂 3 另讀 #404 `87644faef` 的 `games/object_fps_pvp/src/client/Save.cpp:212-220`（`RewriteSave`）、`include/object_fps_pvp/client/Save.hpp:97-103`（`ReadSave`、`WriteSave`、`RewriteSave`）；本分支在 `7408820c8` merge 進 gyo2 `8c6c72c9f`。行號以這幾個 commit 為準。**S1 還沒有宣告、也沒有分支**：本份用到的 S1 介面寫成假設（第 1.6 節），動工前逐條對（第 9.1 節停止條件 2）。

**和統合宣告的關係**：商人批是統合宣告 `inventory-integration-declaration.zh-Hant.md` S9「給物品的人（商人）」的定義者。本份要改 S9 的寫法（第 2.2 節關聯表商人那一列、第 4 節最後一列、第 6 節一條）。照統合宣告的規則「改共用形狀先改那一份、交使用者核准」，改前／改後的 diff 在第 8.2 節，核准後由本批的 PR 改進統合宣告。#414 第 8 節寫明：S9 的 diff 只改「入口在哪」。

出處：HANDOFF `v8-arch-gyo2-save-loadout-rules`（新玩家沒有預設裝備；商人給射釘槍＋120 發、賣出價值 0、可重複領）、`-inventory-settlement`、`-dialogue-not-shop`、`-merchant-card`、`-save-loadout-a`～`-g`、`-save-loadout-approved`、`-inventory-i1-d`（子彈物品 `nail_ammo`）、`-inventory-i2-q3`（撿起的放法）、`-linux-hold-1202`、`-game-flow-spec-1202`、`-game-flow-spec-shared-and-composable`、`-safehouse-414-rev4-answers`、`-safehouse-d5-a`、`-core-first-training-safehouse`、`-approve-414-phase1`、`v8-research-anim-inventory-q1-q5`、`-merchant-rev2-e1-b1`；統合宣告 S2、S5、S7、S9；存檔批宣告 `save-loadout-declaration.zh-Hant.md`（#404）第 6.1、6.9、12.1 節；安全屋研究 `research/safehouse-prep-phase-research.zh-Hant.md`（#414）；遊戲流程宣告 `games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md` 3.3、3.7；scene 格式 `games/object_fps_pvp/docs/scene-format.zh-Hant.md` 第 3～5 節；ink 頁 `ink.zh-Hant.md` 第 1、4 節。

---

## 0. 結論先講

**前提：這是作者能處理的**（遊戲層的 scene 組的 Client 端、Client 的畫面與存檔、資料檔；Engine、Match、net 都不改）。理由見第 2.2 節。

1. **商人站在安全屋裡**（#414 第 5.2 節，已定）：S1 在安全屋的 scene 放 `merchants` 組的物件（兩端都放，同一個 `EntityId`），物件帶 `Interactable` 與碰撞體。Client 的 `Sim`／`Solo` World 本來就用 `FindInteraction` 算「現在看著什麼」（`FocusInteraction`）；**焦點是商人時，HUD 顯示「[E] 話しかける」，按 E 先打開交流頁，從交流頁再打開交易頁**（使用者 #423 Q4）。打開頁面不是權威的狀態變化，所以不經 Match（#414 第 11.4 節）。單人（Local 端）與多人（`Sim`）是同一段程式。
2. **交流頁與交易頁都是遊戲畫面的頁**：`GamePage` 加 `Talk` 與 `Shop`（Engine 的 `state_machine`，和 `Paused` 同一種掛法；遊戲流程宣告 3.7）。交流頁顯示商人的名字與一句招呼，按鈕「取引する」（→ 交易頁）、「さようなら」（→ 回遊戲）。交易頁列出這個商人的交易，點一列＝拿這個交易；`戻る` 回交流頁。兩頁的 Esc 都直接回 `Playing`。打開時放開滑鼠，世界照常跑（安全屋不會受傷，單人也不停）。
3. **給的東西只進「身上」，全部放得進才給（B3，使用者 12-04 推翻 B1）**：給之前用 I2 撿起的同一條規則（`PlanPickup`）把交易的每件算一次；全部放得進才寫存檔（一次，#404 的讀、改、整份寫）；有一件放不下就什麼都不給、存檔不寫，交易頁顯示商人的台詞「持ちきれないな。整理してから、また来い。」（資料的 `no_room`；意思是「容量不足了，先去整理一下再回來」）。**商人永遠不碰倉庫**（倉庫的操作只有玩家自己能做）。不生成物品實體、不插 `ItemIn`、不經 Match（D5 A、D6 A）。
4. **對話與商店分開（C1 照原樣；E 選 E1，使用者 12-04）**：本批不接 Ink。交流頁是固定的一頁：一句招呼來自商人資料檔（帶 line ID，照 ink 頁的約定），兩個按鈕。「取引する」發 `GamePageRequest(Shop)`；之後接 Ink 時，台本換掉交流頁的內容，台本的「打開商店」發**同一個**請求（`-dialogue-not-shop`）。交易頁不知道是誰打開它的。
5. **資料檔（照原樣，加一欄）**：`assets/object_fps_pvp/merchants/merchants.json` 列 `merchants/outfitter/merchant.json`；交易 `nailer_kit`＝Nailer（彈匣 12 發）＋`nail_ammo` 60 發 × 2 盒。修訂 2 加 `greeting`（交流頁的那一句，`{line, text}`）；修訂 3 加 `no_room`（放不下時商人的那一句，同形）。**價錢（D1）**：不放價錢欄；沒有代價＝免費；可重複＝不記次數。scene 只說「這裡站著商人 `outfitter`」；商品在商人的資料檔，和 scene 分開（#414 第 5.2 節）。
6. **digest（照原樣）**：商人資料**不進** `rulesDigest`、不進權威 digest，只有 Client 讀。scene 的 `merchants` 物件照 scene 格式進 `sceneDigest`（那是 S1 的組，兩端比對 scene 本來就這樣做）。
7. **範圍**：Engine、Match、net 不碰；`merchants` 組的讀檔與放置屬 S1，本批做它的 Client 端（圖＝盒子、提示、按 E）、交流頁、交易頁、商人資料、給法；拿掉房間畫面的商人面板。估時約 11.5～14.5 小時（第 9 節）。Linux 主機本批不用（第 10 節）。

**沒有新的決策點**：入口、C、D 已由 #414 第一期的核准帶定；「交流 → 交易頁」由 #423 Q4 定；B（改 B3）與 E（E1）由使用者 12-04 定（第 7.1 節）。卡片照源碼自己判的列在第 7.2 節，隨動工前核准一併核准；**修訂 3 卡片另加的判斷列在第 7.3 節，等使用者確認**。

---

## 1. 現況（讀程式與 git）

### 1.1 交互：焦點、提示、各種類的 Client 端

- `world/Interaction.hpp:24` `Interactable`：交互的目標；是哪一種看同一個實體上的其他元件（門是 `DoorState`）。`FindInteraction`（`:55`，`src/world/Interaction.cpp:31`）：視線碰到的第一個碰撞體、是 `Interactable`、在可及距離內。Match 的 `JudgeInteractions`（`Interaction.cpp:53-62`）按 E 時寫 `Interacted`，各種類自己的 System 讀它。
- Client：`src/client/InteractionView.cpp:39-58` `FocusInteraction` 在 `Sim`（或 `Solo`）World 的 Main/Update，用**同一個** `FindInteraction` 算自己玩家的焦點，寫 `InteractionFocus`；`WorldSnapshot::focus`（`src/client/ClientExchange.hpp:90-103`）帶到 Frame World。
- 各種類在 Frame 有自己的「圖＋提示」：門 `ShowDoors`／`PromptDoors`（`InteractionView.cpp:63-97`，提示「[E] 開ける／閉める」）、地上物品 `PromptPickups`（`src/client/GroundView.cpp:38`，「[E] 拾う …」）。`ShowHud` 排在它們後面（`ClientWorld.cpp:2316`）。快照裡每一種各一個清單（`doors`、`targets`、`ground`）。
- 按鍵：Frame 的 `ReadControls`（`ClientWorld.cpp:578` 起）每一幀讀 `E`（`frame.interact = keys->JustPressed(E)`，`:607`）→ `present::Controls` 合進下一步的 `StepInput::interact` → `Sim` 的 `PlayerInput::kPressInteract` → Match。

### 1.2 遊戲畫面的頁

- `src/client/Pages.hpp:22` `enum class GamePage { Loading, Playing, Paused }`：遊戲畫面的疊層。
- `Paused` 的掛法（`ClientWorld.cpp:2340-2359`）：進頁 `EnterPaused` 放 `pvp_game.json` 的 `pause` canvas（`assets/object_fps_pvp/ui/pvp_game.json:241`）、出頁 `TakeOverlay` 拿掉；`PauseOnRelease`（`:1796-1798`）只在 `Playing` 跑；`Resume` 讀 `pvp.resume`。單人在 `Paused` 時 `Solo` World 停（`:2484`）。

### 1.3 存檔（#404 `2d1fcc61`，待 #404 合併後確認）

- `include/object_fps_pvp/client/Save.hpp`：`PlayerSave{carried, stash, record, entry}`（`:88`）；`carried` 的每件是 `world::CarriedItem{item, slot, rounds, count}`（S7），`stash` 的每件是 `StashedItem{item, rounds, count}`（`:50`，沒有格）；`RewriteSave(path, change)`＝讀、改、整份寫，讀不了就不寫（`:102`）；`SaveText(failure)`（`:139`）；`SavePath(dataDirectory)`（`Screens.hpp:194`，單人多人同一份）。
- 存檔層不檢查物品 `id` 認不認得、格放不放得下（存檔批 6.1）；進場時由 `PlanCarried` 判（I1）。
- 「身上」↔「倉庫」的搬動不在存檔批（存檔批 6.9），由 #414 的 S4 倉庫頁接手。
- gyo2 現在的 `GameOrigin`（`ClientWorld.cpp:2365`）只在 `SoloGame` 帶存檔路徑（`SoloSavePath`）；#404 合併後改成 `SavePath`。交易頁用哪一個，動工前對（第 9.1 節第 2 點）。

### 1.4 物品與裝備欄（gyo2 `05ec2ede5`）

- `assets/object_fps_pvp/items/items.json`：`nailer_v2`、`nail_ammo`。`nailer_v2/item.json`：`slots: ["primary"]`；`nail_ammo/item.json`：`slots: ["pocket"]`、`stack: 60`、`ammo{caliber: "nail"}`。`weapons/nailer_v2/weapon.json`：彈匣 12。
- `characters/player/character.json`：六格——`primary`、`secondary`、`pocket_1`～`pocket_4`。
- `world/Carried.hpp:76-77` `PlanInstance`：一件物品＋狀態是否合規；I1 的進場清單與 I2 的擺放點共用。
- `src/world/Pickups.cpp:70-112` `PlanPickup(rules, held, item, count)`：併疊 → 第一個能放的空格 → 剩的（`NoSlot`、`NoRoom`、`left`）。只讀 `GameRules` 與傳進來的 `HeldEntry`，**不讀 World**。

### 1.5 內容的載入（Client）、Ink

- `src/client_main.cpp:671-693`：`LoadGameContent`（兩端都讀）與 `LoadPresentation`（只有 Client）放進 `ClientContent::Loaded`（`ClientWorld.hpp:178-189`）；載入失敗＝關窗、顯示原因。
- `plugins/ink` 是 library_only，產品現在不能自己選（`ink.zh-Hant.md` 第 1 節「未解決」）；台本的正式管線也還沒有（同頁第 4 節）。C1 不碰。

### 1.6 S1 給的（本份的假設；S1 還沒有宣告）

#414 第 6.1、7.3 節寫的 S1 範圍：安全屋模式（`modes/safehouses.json`）、`merchants`／`stash`／`deploy` 三組的讀檔與放置、不受傷、`entry.carried: false`、加工 Goxel 圖。本批用到 `merchants` 組的這幾點：

| # | 假設 | 出處 | 不成立時 |
|---|---|---|---|
| H1 | scene 有 `merchants` 組（`GameplaySet`，`needs: [interaction]`），物件的 `data` 帶商人 id（例 `"merchant": "outfitter"`）與位置、朝向；安全屋模式開它 | #414 第 5.2、6.1、6.2 節 | 停，改宣告 |
| H2 | 放進 World 的實體帶 `Interactable`、碰撞體、一個帶商人 id 的元件（不經網路；兩端從同一份 scene 放，`Scene.hpp` 的 `SceneEntity`） | 同上；門的寫法 `Doors.cpp:102-145` | 停，改宣告 |
| H3 | 畫面的「圖」（Client 怎麼畫出商人）**不在 S1**，由本批做（像門的圖屬於門的 Client 端 `ShowDoors`）。若 S1 已畫，本批照用、不另畫 | 本卡判（#414 只寫 S1「讀檔與放置」） | 照用，估時減 |
| H4 | 安全屋是 `MultiGame`（多人，`Sim`）與 `SoloGame`（單人，`Solo`）的一段；兩者都掛 `GamePage` | #414 第 3.1、3.4 節 | 停，改宣告 |
| H5 | 安全屋段沒有上繳（`entry.carried: false`），存檔沒有 `entry`，「身上」可以自由改 | #414 第 4.1 節 | 停 |

H3 是本卡和 S1 卡（[任務卡 安全屋第一期](#local_afe8f7de)）之間的邊界，回報時請主會話轉給 S1 對齊。

---

## 2. 前提表

### 2.1 已定的前提（本份不推翻）

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 存檔放 Client，單機聯機共用一份；分「身上」「倉庫」；新玩家沒有預設裝備 | 使用者 `-save-loadout-rules` | 第 4.3 節 |
| P2 | 商人給一把射釘槍＋120 發，賣出價值 0、可重複領；內容是商人的資料 | 使用者 `-save-loadout-rules` (2)；統合 S9 | 第 4.2 節 |
| P3 | 商店 NPC 的對話和商品是兩個系統；台本最多發「打開商店」 | 使用者 `-dialogue-not-shop` | 第 4.4 節 |
| P4 | 安全屋：不會受傷，有商人、倉庫、任務白板、地圖進入點；生存與合作在同一個安全屋 | 使用者 `-game-flow-spec-1202`、`-game-flow-spec-shared-and-composable` | 第 4.1 節 |
| P5 | 商人是安全屋 scene 的 NPC，按 E 打開商店頁，和門、撿起同一套 `Interactable` | #414 第 5.2 節；使用者「#414 第一期核准」 | 第 4.1 節 |
| P5′ | 按 E 先和商人交流，再從交流打開交易頁；商人外觀維持盒子，不做佔位模型與動畫 | 使用者 #423 Q4「B，但是可以交流，然後打開交易頁」（`v8-research-anim-inventory-q1-q5`） | 第 4.1、4.4 節；E（E1，第 7.1 節） |
| P6 | D5 A：跟商人買賣不經 Match 權威，直接改 Client 存檔 | 使用者 `-safehouse-d5-a` | 第 4.3 節 |
| P7 | D6 A：安全屋裡手上空的、沒有物品實體；裝備在倉庫頁與商店頁看 | 使用者 `-safehouse-414-rev4-answers` | 第 4.3 節（不生成實體） |
| P8 | 120 發＝I1 的子彈物品 `nail_ammo`，疊數照 S2 的 `stack` | 使用者 `-inventory-i1-d` | 第 4.2 節 |
| P9 | 撿起的放法：併疊 → 空格 → 剩的不放 | 使用者 `-inventory-i2-q3` | 第 4.3 節 |
| P10 | 原型階段不考慮防作弊；存檔可以手改 | 使用者 `-save-loadout-rules`；#414 P14 | 第 4.3 節 |
| P11 | Engine 只提供機制；不加誤用的守衛 | AGENTS §1.1、§3 | 第 2.2、4.3 節 |
| P12 | 程式不留內容的預設值 | 使用者 `-weapon-data-a` | 第 4.2 節 |
| P13 | 第一期：安全屋做成能單獨進去、測互動的一段；第一把槍在商人拿到，但第一期沒有地方帶進去用（空窗期使用者已決定不補） | 使用者 `-core-first-training-safehouse`；#414 P4、第 7.2 節 | 第 4.6 節、第 5 節 |
| P14 | Linux 主機的工作等使用者說可以 | 使用者 `-linux-hold-1202` | 第 10 節 |
| P15 | 不動玩家的倉庫：倉庫的操作只有玩家自己能做；商人給的東西放不下時，給之前就讓商人說「容量不足了，先去整理一下再回來」 | 使用者 2026-12-04（`-merchant-rev2-e1-b1`） | 第 4.3 節（B3）、DI-MC3 |

### 2.2 Engine 還是作者

**作者能處理**。要的都已經有：交互的焦點（I2 的 `FindInteraction`，遊戲的）、頁面（Engine 的 `state_machine`，已在用）、UI 文件與 `UiAction`、內容檔的讀法（JSON Module）、放法（I2 的 `PlanPickup`）、存檔的讀與寫（存檔批的 `ReadSave`、`WriteSave`）。商人只改存檔的「身上」，倉庫只由玩家在倉庫頁（S4）動（P15），這是遊戲的規則。沒有一樣是「只有 Engine 做得到」：沒有新的 World 機制、沒有網路需求（打開頁面與交易都不經 Match）、沒有平台差異。#414 第 9 節的層次表「商人 NPC、門、E 互動：作者」「倉庫頁、商店頁：作者」是同一個結論。

E2（本批就接 Ink）才要動建置機制（產品選 library_only Plugin）；使用者選了 E1，不在本份。

---

## 3. 成熟方案（源碼；路徑相對 `~/Code/GitHome`）

本機的參考引擎與 ECS 範例都**沒有商店或商人的程式**（`grep -rliE "merchant|shopkeeper|trader"` 只命中無關的字）。所以分四塊對照：

| 問題 | 別家（源碼） | GYO 怎麼取 |
|---|---|---|
| 看著什麼、按下去做什麼 | Bevy `crates/bevy_picking/src/hover.rs:64` `HoverMap`：一份權威的「指標懸停在哪個實體上」，所有點擊事件建在它上面（`events.rs:74` `Pointer<E>` 帶目標實體），各作者的 System 看目標身上的元件決定做什麼 | 同形：`InteractionFocus` 是那一份，門、撿起各看自己的元件。商人的 Client 端只看「焦點身上有沒有商人元件」，不另算一條視線 |
| 把一件物品給持有者 | flecs `examples/cpp/game_mechanics/inventory_system/src/main.cpp:133-155` `transfer_item`：同種的併到那一疊（`:134-149`），沒有就整件搬（`:153-154`）；沒有上限、沒有格 | 照 flecs，加上 GYO 的格與 `stack` 上限＝I2 的 `PlanPickup`。商人用同一條規則 |
| 錢是什麼 | flecs 同檔：`Coin` 是一種物品（`:31`），一疊錢＝帶 `Amount` 的實體，放同一個背包（`:304`、`:309`） | D1：之後的代價是物品的清單，不另做存檔裡的餘額 |
| 台本和遊戲的分界 | inkcpp `unreal/inkcpp/Source/inkcpp/Public/InkThread.h:179-182` `RegisterExternalEvent`：台本呼叫的外部事件由遊戲綁 delegate 處理 | C1：台本之後只發「打開商店」，商店是遊戲的系統 |

**憑公開知識（未確認）**：塔科夫的商人在藏身處（戰局外）交易，買到的進倉庫、自己裝；盧布是倉庫裡的可堆疊物品。和本份的對照：「商人在戰局外」＝安全屋；「錢是物品」＝D1 的方向；「買到的進倉庫」是 B2（本份用 B3：只進身上、放不下就不給）。

**和別家不同的地方**：

1. **商人站在 3D 場景裡、但交易不經伺服器**：塔科夫的藏身處是選單、交易在伺服器。GYO 的商人是安全屋 World 的 NPC（P5），交易只改 Client 存檔（P6、P10）。要防作弊時搬到 Gateway 後面的服務（RC-MC1）。
2. **給的只進「身上」，放不下就不給**（B3）：塔科夫進倉庫。理由：倉庫的操作只有玩家自己能做（P15），見第 7.1 節 B。

---

## 4. 設計

### 4.1 入口：看著商人按 E

**Sim／Solo World（多人與單人同一段程式）**

- `merchants` 組的實體由 S1 放（H1、H2）。本批不加 System 到 `Sim`／`Solo` World；焦點照舊由 `FocusInteraction` 算。
- 快照（`WorldSnapshot`）加 `merchants`：每個帶商人元件的實體一筆（`id`、商人 id、位置、朝向、大小、顏色——S1 的 `data` 有什麼帶什麼），照 `id` 排序；寫法照 `targets`、`ground`。

**Frame World（遊戲畫面）**

- **圖**（H3）：`ShowMerchants` 把每個商人畫成一個盒子（`BoxModel`，照靶子、地上物品的畫法）。**維持盒子，不做佔位模型、不做動畫**（使用者 #423 Q4「B」，HANDOFF `v8-research-anim-inventory-q1-q5`）；換成正式模型由之後拿到素材的那一批定。
- **提示**：`PromptMerchants`（Main/Update，排在 `ShowHud` 前面，和 `PromptDoors`、`PromptPickups` 並列）：焦點是商人時寫「[E] 話しかける」。
- **按 E**：`OpenTalk`（`InState<GamePage::Playing>`）：這一幀按了 E、焦點是商人 → 記下商人 id（Frame 的 Resource `MerchantVisit{merchant}`）、`GamePageRequest(Talk)`。E 照舊也進 `StepInput`、送到 Match：Match 的 `JudgeInteractions` 寫一筆 `Interacted`，沒有任何種類讀它，沒有效果。不另做過濾（一條規則兩端用，P11）。
- **焦點和頁面的時間差**：焦點是 `Sim` 上一個快照的值，Frame 按 E 的那一幀用的是它。差一兩幀時打開的是剛看過的那個商人，或剛好轉開而沒打開；兩者都不改任何權威狀態，不另處理。

**頁面的流程**

```text
Playing ──E（焦點是商人）──▶ Talk ──「取引する」──▶ Shop
   ▲                         │  ▲                     │
   └──「さようなら」／Esc ──┘  └────「戻る」────────┘
   ▲                                                   │
   └────────────────────── Esc ────────────────────────┘
```

- `Pages.hpp`：`GamePage { Loading, Playing, Paused, Talk, Shop }`；Traits 加兩列。

**交流頁**（`GamePage::Talk`）

- 進頁 `EnterTalk`：放 `pvp_game.json` 的新 canvas `talk`（照 `pause` 的寫法）：說話者＝商人的 `name`、一句招呼＝商人資料的 `greeting.text`（第 4.2 節）、按鈕「取引する」（action `pvp.trade`）、「さようなら」（`pvp.talk_end`），放開滑鼠。出頁 `TakeOverlay`。
- 頁內（`InState<GamePage::Talk>`）：`TalkActions`：`pvp.trade` → `GamePageRequest(Shop)`；`pvp.talk_end`、Esc → `GamePageRequest(Playing)`，遊戲把滑鼠拿回（照 `Resume`）。
- 交流頁**不寫存檔、不改任何東西**：它只是「交流」這一步與「打開交易頁」這個請求的發出處。內容是 E1（使用者 12-04 定）：本批是固定的一頁；之後接 Ink 時換成台本，見第 4.4 節。

**交易頁**（`GamePage::Shop`，修訂 1 的商店頁）

- 進頁 `EnterShop`：放 `pvp_game.json` 的新 canvas `shop`（照 `pause` 的寫法：標題＝商人的 `name`、交易列表 `fixed_step_list`（一列一個交易，點一列＝拿；照大廳房間列表「點一列＝加入」）、結果行、`戻る`），放開滑鼠。出頁 `TakeOverlay`。
- 頁內（`InState<GamePage::Shop>`）：`ShopActions` 讀 `pvp.offer`（帶交易的位置）→ 照第 4.3 節：全部放得進就寫一次存檔、結果行寫每件去了哪；放不下就不寫、結果行顯示商人的 `no_room.text`；`pvp.shop_back` → `GamePageRequest(Talk)`（回到交流）；Esc → `GamePageRequest(Playing)`。
- 交易頁只讀 `MerchantVisit` 與商人資料、只寫存檔的「身上」；它不知道是誰打開它的（交流頁的按鈕，或之後台本的事件）。

**兩頁共通**

- **世界照常跑**：單人也不停（只有 `Paused` 讓 `Solo` 停，`ClientWorld.cpp:2484` 不改）。安全屋不會受傷（S1），多人時 Match 本來就不等任何人。玩家在交流頁、交易頁時角色站著不動：滑鼠放開時的輸入照現在的規則（沒有捕捉就不動）。
- **商人 id 對不到資料**（scene 寫了資料檔裡沒有的商人）：交流頁照開，說話者寫商人 id、招呼寫原因（例「商人 `xxx` の資料がありません」），「取引する」打開的交易頁列表空。scene 由兩端讀、商人資料只有 Client 讀，scene 的讀檔看不到商人資料，所以讀檔時擋不下來；出貨資料的一致由測試 `[mc-scene-merchants]` 對齊（第 10.1 節，照「工具與資料經契約交接、自己持有對齊測試」）。

**離開安全屋時**：換場景是換 World（`ScreenRequest`），不管在哪一頁都照常離開。第一期的「全員開門 → 回大廳」、中途「離開」都走 S1 的路。

### 4.2 商人的資料檔（照原樣，加 `greeting`、`no_room`）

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
  "greeting": { "line": "outfitter.greeting", "text": "手ぶらか。ネイラーなら持っていけ。" },
  "no_room": { "line": "outfitter.no_room", "text": "持ちきれないな。整理してから、また来い。" },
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

- **欄位**：`id`（scene 的 `merchants` 物件用它指這個商人）、`name`（交流頁的說話者、交易頁的標題）、`greeting`（交流頁的那一句：`line`＝line ID，`text`＝字；修訂 2 加，E1 之下才有）、`no_room`（交易放不下時商人在交易頁說的那一句，同形；修訂 3 加，P15）、`offers`（至少一個）。`greeting.line`、`no_room.line` 照 ink 頁第 5 節的 line ID 約定（研究 #375 Q4：「每行都有 ID」從第一行起），之後換成 Ink 台本或加字串表時同一個 ID 沿用；line ID 的格式本批只要求非空、同一份商人資料裡不重複，`<商人 id>.<名>` 是寫法的例子。每個交易：`id`（同一個商人裡不重複）、`name`（那一列的字）、`items`（至少一件）。每件＝物品 `id`、`rounds`（有彈匣的武器）、`count`（可堆疊的），0 的欄不寫。**和存檔「倉庫」的一件（`StashedItem`）、scene 擺放點的 `content` 同一個形**；一件＝一個實例，120 發寫成兩盒 60。
- **讀**（`LoadMerchants(root, const GameContent&)`，Client 的程式庫）：清單或商人檔讀不了、JSON 壞了；`version` 不是 1；缺鍵、型別不對、多出不認得的鍵；`greeting`、`no_room` 的 `line` 或 `text` 是空的；兩句的 `line` 相同；`offers`、`items` 是空的；交易 `id` 重複；兩個商人同 `id`；**物品 `id` 不在物品表**；**實例不合規**（照 `PlanInstance`）→ 讀取失敗，原因寫明檔名與哪一件。在 `LoadGameContent` 之後讀。
- **放哪**：只有 Client 讀。`ClientContent::Loaded` 加 `merchants`（`std::shared_ptr<const MerchantContent>`）；`client_main` 的內容載入在 `LoadGameContent`、`LoadPresentation` 之後讀；讀不了＝內容載入失敗（關窗、顯示原因）。遊戲畫面的 Frame World 從 `ClientContent` 拿（照 `GameOrigin` 拿 `content->game` 的傳法）。Match 不讀。
- **digest**：不進 `rulesDigest`、`characterDigest`、權威 digest。商人資料只決定「Client 的存檔裡多了什麼」，從不進任何 World；給的東西要進遊戲，一律經進場清單，由 Match 對自己的表做 `PlanCarried`（I1）。兩端商人資料不同，結果只是各自的存檔不同，和「存檔可以手改」同一級（P10）。`asset_catalog.json` 登記兩個檔（`type: text`）。
- **scene 和商品分開**：scene 只說「這裡站著商人 `outfitter`」，`sceneDigest` 收的是這個名字與位置（S1）；改商品不改 scene、不影響兩端比對。

### 4.3 給的東西怎麼進存檔（B3：全部放得進「身上」才給；使用者 12-04 推翻 B1）

- **先算、再寫**：點一個交易 → `ReadSave` → `GiveOffer` 在讀到的存檔上算 → **全部放得進**才 `WriteSave` 一次；放不下就不寫（第 7.3 節 (1)：#404 的 `RewriteSave` 的 change 不能中止，`Save.cpp:212-220`，所以用它的兩半）。`record`、`entry`、`stash` 都不動。存檔讀不了 → 不寫（不覆蓋讀不了的檔，存檔批 6.1），結果行顯示 `SaveText` 的原因。
- **放法**（`GiveOffer(rules, save, offer) → GiveResult`，純函式，不改傳進來的存檔）：在 `carried` 的副本上照交易清單的順序逐件算（前一件放下後，下一件看得到它）：
  1. 存檔的 `carried` 轉成 `PlanPickup` 讀的 `HeldEntry`：格名 → 角色的格序；物品 `id` → 物品表的索引；`count` 照抄。**不認得的件**：認得格名的照樣算「這格有東西」，但不和任何一件併疊；格名不認得的不佔格。
  2. `PlanPickup` 決定放哪：併進哪幾疊、放哪一格、剩多少。
  3. 照計畫改副本：併疊的件加 `count`；放進空格的新增一件（格名、`rounds`、`count`）。
  4. **有一件放不下**（`NoSlot`、`NoRoom`，或併疊、放格之後 `left > 0`）→ 整個交易不給：`GiveResult` 是「放不下」（帶第一件放不下的件與原因，給測試看），副本丟掉。第 7.3 節 (2)。
  5. 全部放得下 → `GiveResult` 帶改好的 `carried` 與每件去了哪（格名）。
- **商人不碰倉庫**（P15）：`GiveOffer` 不讀也不寫 `stash`；放不下時不放進倉庫、不丟在地上（地上會碰到 D6 A：安全屋沒有物品實體；給大家看得到會碰到 D5 A：不經 Match）。玩家要再拿，自己去倉庫頁（S4）把身上的東西搬進倉庫。
- **規則表從哪來**：`PlanPickup` 要 `GameRules` 的 `items`、`slots`。Frame World 從 `ClientContent` 的 `GameContent` 拿這一場的規則（物品表、角色的格）；不讀 `Sim`／`Solo` World（第 9.1 節第 2 點對介面）。
- **結果行**：給了 → 每件去了哪，例「ネイラー → 主武器、釘 60 → ポケット1、釘 60 → ポケット2」；放不下 → 商人的 `no_room.text`「持ちきれないな。整理してから、また来い。」（第 7.3 節 (3)：只顯示台詞，不另列哪一件放不下）。
- **重複拿的樣子**（空存檔起算）：第 1 次 Nailer → `primary`、兩盒 → `pocket_1`、`pocket_2`；第 2 次 `primary` 已有 Nailer → 整個不給、顯示台詞、存檔不寫；玩家在倉庫頁把 Nailer 搬進倉庫後，第 3 次 Nailer → `primary`、兩盒 → `pocket_3`、`pocket_4`。身上已有 30 發的一盒時，60 發先補到 60、剩 30 放下一個空口袋。
- **可重複**：不記拿過幾次（P2）；放不下時不給，是容量的結果，不是次數的限制。S4 還沒合併時，第一期只能手改存檔騰出位置（P10），本批不另做。
- **不碰 World**：不生成物品實體、不插 `ItemIn`、不經 Match（P6、P7）。安全屋裡手上照舊是空的；拿到的東西在交易頁的結果行、S4 的頁看得到。
- **`entry`**：安全屋段沒有上繳，存檔沒有 `entry`（H5）。同一個資料目錄同時開兩個 Client 是存檔批已列的不支援（12.1「沒有檔案鎖」）；不加檢查（P11）。
- **和 S4 倉庫頁同時改存檔**：兩頁都在 Frame World、同一個執行緒；商人的讀、算、寫在同一個 System 的一次呼叫裡做完，S4 每次搬動也是一次完整的讀改寫，不會交錯。
- **I4-data 先合時**（統合 S9′，#414 第 8 節 #413 列）：存檔的一件可能帶 `contents`。`GiveOffer` 只在最外層新增或併疊，已有件的 `contents` 原樣保留；動工時照合進來的形寫（第 9.2 節）。

### 4.4 交流與交易的分界；和交互骨架、對話研究、ink Plugin 的關係

**本批（E1）**：交流頁是固定的一頁（第 4.1 節），內容來自商人資料的 `greeting`；不接 Ink（C1 照原樣：「本批不接對話台本」）。交易頁只讀商人資料、只寫存檔；它不知道是誰打開它的。

**和交互骨架（門的 E 鍵，`interact-door-declaration`、I2）的關係**：對話研究 #375 第 1.1 節把交互拆成四步。商人和門共用前兩步，後兩步不同：

| 步驟（#375 1.1） | 門 | 商人（本批） |
|---|---|---|
| A. 找目標 | `FindInteraction`（Match 的 `JudgeInteractions` 與 Client 的 `FocusInteraction` 同一條規則） | **同一個**：商人實體帶 `Interactable`（S1），焦點照舊算 |
| B. 顯示提示 | `PromptDoors` 寫「[E] 開ける／閉める」 | `PromptMerchants` 寫「[E] 話しかける」；同一個 `InteractionPrompt`、同一個 HUD |
| C. 按鍵 → 動作 | E 進 `PlayerInput::kPressInteract`；Match 寫 `Interacted`，`OperateDoors`（`authority = true`）改 `DoorState` | E **也照舊**送到 Match（`Interacted` 沒有任何種類讀，無效果）；**動作在 Client 的 Frame**：`OpenTalk` 讀焦點，打開交流頁 |
| D. 多人判定 | Match 權威、`DoorState` 經網路複製（#375 Q1 (a)） | **不經 Match**：打開頁面與交易都不是權威的狀態變化（#414 第 11.4 節、D5 A）；每個玩家各自的頁、各自的存檔 |

所以「交流」不是門那種權威的交互，而是 Client 的頁面流程；骨架（`Interactable`、焦點、提示、E 鍵）不改，也不為商人加種類 System 到 Match。

**和對話研究 #375、ink Plugin 的關係**：

- #375 的決定（2026-11-26）：台本用 Ink＋inkcpp（Q3）、當 Plugin 接（Q5）、line ID 從第一行起（Q4）；第 4.2 節與第 2.6 節第 4 點推薦「台本只在權威端跑（Match，單機在本地 World），Client 只拿台詞與選項」。ink Plugin（`plugins/ink`，`ink.zh-Hant.md`）已做好，但**產品現在不能選 library_only 的 Plugin**（同頁第 1 節「未解決」），台本的正式管線也還沒有（第 4 節）。
- **E1 和它不衝突**：本批沒有台本；`greeting.line` 照 Q4 的約定先帶 line ID。
- **之後接 Ink 時**（另一批，RC-MC3）：交流頁的內容換成台本（台詞、選項）；台本的 EXTERNAL `open_shop()` 由作者的 System 變成同一個 `GamePageRequest(Shop)`（inkcpp `RegisterExternalEvent` 的形）；「さようなら」換成台本的結束。交易頁、資料檔的 `offers`、`GiveOffer` 都不改；台本裡不寫商品、不扣錢、不直接給東西（`-dialogue-not-shop`）。
- **到時要定的一件事**（不是本批的決策點，先寫明）：#375 推薦「台本在權威端跑」，理由是台本的效果會改 World、要在多人時一致。商人的台本若只做「打開交易頁」，它的效果只在自己的 Client（頁面與存檔，D5 A），在 Client 跑也不會讓兩端不一致；但這是偏離 #375 第 4.2 節的寫法，接 Ink 的那一批要寫明理由、交使用者。台本若之後要改 World（任務旗標、給東西進 World），就照 #375 在權威端跑，「打開交易頁」改成 Match → Client 的通知。
- **取捨**：使用者原話「可以和商人對話，對方會給一把射釘槍和 120 發彈藥」（`-save-loadout-rules` (2)）、「可以交流，然後打開交易頁」（#423 Q4）。E1 的「交流」只有一句固定的招呼與兩個按鈕，沒有選項分支；有分支的對話等 Ink。

### 4.5 價錢（D1，照原樣）

本批的交易沒有價錢欄；沒有代價＝免費。買賣那一批要收代價時，在交易加選填的 `cost`（物品的清單：錢也是物品），從存檔扣；加欄，現有的資料檔不必改。「賣出價值 0」的兩種讀法見第 11 節。

### 4.6 範圍的限界（本批不做）

- `merchants` 組的讀檔、放置、`sceneDigest`（S1）。
- 倉庫頁、「身上」↔「倉庫」的搬動（S4）。
- Ink 台本、有選項分支的對話（E1 之下交流頁是固定的一頁）；價錢、買、賣、錢。
- 安全屋裡顯示裝備（D6 A：第一版不顯示）。
- 商人的模型、動畫（維持盒子，#423 Q4 B）。
- 任務白板（#414 第 12 節）。
- 把第一期拿到的東西帶進地圖：第一期沒有這條路（訓練圖不讀存檔、正式地圖在第二期；P13）。

---

## 5. 場景 × 設計的驗證

| 場景 | 結果 | 存檔 |
|---|---|---|
| 新玩家（沒有存檔檔案）單人進安全屋，看著商人按 E，點「取引する」，再點「ネイラー一式」 | 提示「[E] 話しかける」→ 交流頁（「商人」「手ぶらか。…」）→ 交易頁 → 結果行：三件都進身上 | 新建 `save.json`：`carried` 三件 |
| 同上，多人（三個人在 Match 的共用安全屋） | 每個人各自打開自己的交流頁、交易頁，各自寫自己的存檔；其他人看不到誰打開了頁（不經 Match） | 各自一次 |
| 連拿兩次 | 第 2 次 `primary` 已有 Nailer → 什麼都不給，交易頁顯示「持ちきれないな。整理してから、また来い。」；倉庫不動 | 不寫 |
| 在倉庫頁把 Nailer 搬進倉庫（S4）後再拿 | Nailer → `primary`、兩盒 → `pocket_3`、`pocket_4` | 寫一次 |
| Nailer 放得進、子彈只放得下一盒 | 整個不給（不給一部分），顯示台詞 | 不寫 |
| 身上有不認得的物品佔著 `primary` | 不給，顯示台詞；不認得的那件原樣留著 | 不寫 |
| 存檔壞了 | 結果行顯示原因 | 不寫 |
| 存檔寫失敗（磁碟滿、沒有資料目錄） | 結果行顯示原因 | 檔案還是舊的 |
| 商人資料檔壞了、或交易列了物品表裡沒有的物品 | 啟動時內容載入失敗，關窗、顯示原因 | — |
| scene 的商人 id 在商人資料裡沒有 | 交流頁照開、招呼寫原因；交易頁列表空 | — |
| 在交流頁或交易頁時，所有人都開了門（第一期：回大廳） | 照常換場景 | 已拿的已在存檔裡 |
| 在交流頁按「さようなら」或 Esc；在交易頁按 Esc | 回遊戲，滑鼠拿回 | — |
| 在交易頁按「戻る」 | 回交流頁 | — |
| 只打開交流頁就離開 | 什麼都沒改 | 不寫 |
| 從商人拿了東西，再進訓練圖 | 訓練圖不讀存檔（D13 B），空手；存檔不變 | 不變 |
| 合作或生存的正式地圖（第二期） | 安全屋拿的東西在出發時照上繳帶進去（#404、S2）；本批不碰 | — |

---

## 6. 層次歸屬

| 東西 | 層 | 說明 |
|---|---|---|
| 頁面（`state_machine`）、UI 文件、`UiAction`、JSON 讀法、檔案寫入 | Engine／Module（不改） | 只用 |
| `Interactable`、`FindInteraction`、`FocusInteraction`、`PlanPickup`、`PlanInstance` | 遊戲（I2、I1，不改行為） | 只呼叫 |
| `merchants` 組的讀檔與放置、`sceneDigest` | 遊戲（S1） | 只用 |
| `PlayerSave`、`ReadSave`、`WriteSave`、`SaveText`、`SavePath` | 遊戲（存檔批，不改） | 只呼叫 |
| 商人資料的形狀、`LoadMerchants`、`GiveOffer`、`GamePage::Talk`／`Shop`、商人的圖與提示、按 E 打開交流頁 | 遊戲（本批新增） | 規則都在這裡 |
| 出貨的商人與交易（給什麼、幾發） | 遊戲內容（資料） | 程式不留內容的值（P12） |

---

## 7. 決策點

### 7.1 已定的（列出出處）

| # | 問題 | 定的內容 | 出處 |
|---|---|---|---|
| 入口（原 A） | 商人放在哪裡 | 安全屋 scene 的 NPC（`merchants` 組），按 E 打開交流頁，再打開交易頁（#423 Q4）；和門、撿起同一套 `Interactable`；單人與多人的安全屋都能用 | #414 第 5.2 節、第 7.3 節 S3 列；使用者「#414 第一期核准」（`-approve-414-phase1`）；交流這一步：#423 Q4「B，但是可以交流，然後打開交易頁」（`v8-research-anim-inventory-q1-q5`） |
| 商人的外觀 | 佔位模型、動畫 | 維持盒子，不做佔位模型與動畫 | #423 Q4「B」 |
| B | 給的東西放「身上」還是「倉庫」 | **B3**：給之前用撿起的放法算，全部放得進「身上」才給（寫一次）；放不下就什麼都不給，身上與倉庫都不動，商人說 `no_room` 的台詞；商人永遠不碰倉庫。原 B1（放不下的進倉庫）推翻 | 使用者 2026-12-04（`-merchant-rev2-e1-b1`）：「東西先放進「身上」，放不下的掉出來，不要動玩家的倉庫，倉庫的操作只有玩家自己能處理。」；「如果是這樣，給之前就讓商人說，容量不足了，先去整理一下在回來。」。比過：A 掉在地上只有自己看得到（推翻 D6 A）、B 掉在地上大家看得到（推翻 D5 A、D6 A，範圍加 Match 與 net）、C 不給並請玩家整理（採用）。原 B1 的出處：#414 第 7.3 節 S3 列 |
| C | 要不要接 Ink | **C1**：本批不接 Ink；「打開商店」是頁面請求 | #414 第 7.3 節 S3 列；使用者「#414 第一期核准」 |
| D | 價錢放不放進資料檔 | **D1**：不放；之後 `cost`＝物品清單 | 同上 |
| E | 交流頁的內容從哪來 | **E1**：固定的一頁：說話者＋商人資料的 `greeting`（帶 line ID）＋「取引する」「さようなら」；本批不接 Ink；交流頁與交易頁的接點只有 `GamePageRequest(Shop)`。E2（本批就接 Ink：要解產品選 library_only Plugin、台本管線、台本在哪一端跑，多 2～3 天，推翻 C1）不採用 | 使用者 2026-12-04「E1，核准，下一個」（`-merchant-rev2-e1-b1`）；修訂 2 的比較見 commit `bcb39a99` 第 7.0 節 |
| D5 | 聯機的交易要不要經 Match 權威 | **A**：不經，直接改 Client 存檔 | 使用者 `-safehouse-d5-a` |

**B3 和第二期**：B3 的根是「倉庫的操作只有玩家自己能做」（P15），不是「第一期帶不進場」，所以第二期正式地圖接上時不用重看「進身上還是倉庫」；要讓商人碰倉庫（例：放不下的直接進倉庫、代價從倉庫扣），得先推翻 P15，交使用者（RC-MC4）。

### 7.2 本卡照原始碼、命名規範自己判的（隨動工前核准一併核准）

- **交流頁與交易頁是遊戲畫面的頁**（`GamePage::Talk`、`GamePage::Shop`），不是新的場景、也不是房間畫面的頁：安全屋是遊戲畫面（H4）；換場景是換 World，安全屋的 World 要留著。
- **打開頁面走 Client 的焦點**（`InteractionFocus`），不走 Match 的 `Interacted`：打開頁面不是權威的狀態變化（#414 第 11.4 節）。E 照舊送到 Match，不另過濾。
- **交流頁、交易頁不停單人的 `Solo` World**：安全屋不會受傷；和多人同一個行為。
- **商人的圖由本批畫**（H3），盒子（#423 Q4）。
- **交易頁的「戻る」回交流頁**，Esc 從兩頁都直接回遊戲：照「先交流、再交易」的順序退回一步；Esc 是現有的「離開疊層」鍵（`ReadControls` 的 `escape`）。
- **交流頁不寫存檔**：只有交易頁的 `pvp.offer` 寫。
- **scene 的商人 id 對不到資料時不擋載入**：交流頁照開、寫原因；出貨資料由測試對齊（第 4.1 節）。
- **資料檔的位置與形、一件＝一個實例、出貨的 Nailer 12 發、只有 Client 讀、讀不了＝內容載入失敗、不認得的件佔格但不併疊**：照修訂 0 第 7.1 節，不變（「放不下進倉庫」修訂 3 拿掉，改 B3）。
- **拿掉房間畫面的商人面板**（`pvp_room.json` 的 `merchant`、`merchant_title`、`merchant_body`，`room` 的 `:306`／`:335`／`:368`、`solo_room` 的 `:925`／`:954`／`:987`）：#414 第 3.4、8 節。任務面板不動。
- **名字**：`MerchantContent`、`MerchantOffer`、`OfferedItem`、`LoadMerchants`、`GiveOffer`、`GiveResult`、`MerchantSnapshot`、`ShowMerchants`、`PromptMerchants`、`OpenTalk`、`MerchantVisit`、`EnterTalk`、`TalkActions`、`EnterShop`、`ShopActions`、`GamePage::Talk`／`Shop`、action `pvp.trade`／`pvp.talk_end`／`pvp.offer`／`pvp.shop_back`、canvas `talk`／`shop`、資料欄 `greeting{line, text}`、商人 `outfitter`、交易 `nailer_kit`。照 `PromptDoors`、`ShowDoors`、`EnterPaused`、`pvp.*` 的寫法。商人元件的名字照 S1 定的。

### 7.3 修訂 3 卡片另加的判斷（使用者 12-04 的兩點以外；等使用者確認）

1. **放不下時不寫檔，用 `ReadSave` → `GiveOffer` → `WriteSave`，不用 `RewriteSave`**：`RewriteSave` 的 change 是 `void(PlayerSave&)`，不能中止，讀、改之後一定寫（#404 `Save.cpp:212-220`）；照用的話，放不下時會把沒改的內容再寫一次。用它的兩半，放得下時的「讀、改、整份寫」和 `RewriteSave` 相同；#404 的介面不改。另一條路：#404 的 `RewriteSave` 加「不寫」的回傳——改存檔批的介面，不取。
2. **「全部放得進」的算法**：照交易清單的順序在副本上逐件 `PlanPickup`（前一件放下後，下一件看得到它）；任何一件 `NoSlot`、`NoRoom`，或併疊與放格之後 `left > 0`，就整個交易不給（不給一部分）。依據：使用者「放不下就什麼都不給」。
3. **放不下時結果行只顯示台詞**，不另列哪一件、為什麼放不下；`GiveResult` 帶第一件放不下的件與原因，只給測試看。依據：使用者「給之前就讓商人說」。若要顯示原因，加一行即可，不改 `GiveResult`。
4. **欄位名 `no_room`、出貨的日語台詞「持ちきれないな。整理してから、また来い。」、line ID `outfitter.no_room`**：使用者的原話是中文；遊戲的 UI 是日語，字是本卡譯的。讀檔時和 `greeting` 一樣必填、不能空，兩句的 line ID 不能相同。
5. **代號 B3**：side chat 的 A／B／C 與宣告原有的 B1／B2 撞名，本份把採用的 C 叫 B3（第 7.1 節 B 列）。

---

## 8. Design Invariants、文件的改動

### 8.1 新的 DI 與 RC（草稿；最終文字在合併前核准時定）

- **DI-MC1 商人只改 Client 的存檔**：不生成實體、不經 Match、不經網路；給的東西進遊戲只走進場清單（S7）。守衛：測試 `[mc-give-*]`（只看存檔）、設計審查。
- **DI-MC2 收一件物品只有一條規則**：商人與撿起共用 `PlanPickup`。守衛：`[mc-give-merge]`、`[mc-give-slot-kind]`；突變。
- **DI-MC3 給就全給、不給就全不動；商人不碰倉庫**：交易的每件都放得進「身上」才寫存檔；有一件放不下就不寫，身上與倉庫都不變。守衛：`[mc-give-no-room]`、`[mc-give-repeat]`、突變。
- **DI-MC4 打開交易頁只有一個請求**：交流頁的「取引する」（之後的台本）都發 `GamePageRequest(Shop)`；交易頁不知道是誰打開的；交易內容只在商人資料檔，scene 只指商人 id。守衛：設計審查。
- **RC-MC1**：要防作弊、或錢有真實價值（玩家之間交易）→ 交易搬到 Gateway 後面的服務（伺服器權威），存檔的寫入改由服務回覆。
- **RC-MC2**：要在正式地圖裡交易（撤離圖的交易點）→ 那時物品在 Match 的記憶體裡（#414 P9），交易要經 Match：NPC 的交互由 Match 判、生成物品，經撤離時的寫回進存檔。
- **RC-MC3**：要有選項分支的對話 → 接 Ink，台本換掉交流頁的內容、發同一個頁面請求（第 4.4 節）；那一批要定台本在哪一端跑（#375 推薦權威端）。
- **RC-MC4**：要讓商人碰倉庫（放不下的直接進倉庫、買賣的代價從倉庫扣、賣倉庫裡的東西）→ 先推翻 P15（使用者 12-04「倉庫的操作只有玩家自己能處理」），交使用者；在那之前代價只能從「身上」扣。

### 8.2 統合宣告的改寫（核准後本批的 PR 改）

底稿：`inventory-integration-declaration.zh-Hant.md`（gyo2 `05ec2ede5`）。

**S9 那一列**（第 91 行）：

- 改前：「商人的資料檔（給什麼、價錢）；和對話台本分開（`-dialogue-not-shop`）：對話最多發「打開商店」事件，交易由商店系統做；給的東西照 S7 的一件生成物品實體、插入 `ItemIn`；120 發＝I1 定的同一種子彈物品（`nail_ammo`），疊數照 S2 的 `stack`」｜讀的：「交互、商店 UI、存檔（這局結果寫回時才寫進「身上」）」｜之後擴充：「倉庫、買賣」
- 改後：「商人的資料檔（`merchants/merchants.json` 列 `merchants/<m>/merchant.json`；每個交易列給的物品，每件＝物品 `id`＋實例狀態，和 S7 的一件去掉格名同形；不放價錢）；商人是**安全屋 scene 的 NPC**（`merchants` 組），按 E 先交流、再打開交易頁；給的東西**直接寫 Client 存檔**（不經 Match）：給之前照撿起的放法（`PlanPickup`）算，全部放得進「身上」才寫，放不下就什麼都不給、商人說台詞（`no_room`）；商人不碰「倉庫」；不生成物品實體，進遊戲一律經 S7 的進場清單；和對話台本分開（`-dialogue-not-shop`）：「打開交易頁」是遊戲畫面的頁面請求，交流頁的按鈕發它，台本之後發同一個請求；120 發＝`nail_ammo` 兩盒 60（S2 的 `stack`）」｜讀的：「交互（焦點）、交流頁與交易頁、存檔（讀改寫）」｜之後擴充：「代價（物品清單）、賣、對話、正式地圖裡的交易（RC-MC2）」
- #413 I4 的 S9′（「只把東西放進存檔的最外層或倉庫，保留已有件的 `contents`」）由 I4 卡改；本批後合的話照 S9′ 的字併進來（merge，不 rebase）。B3 之後商人不放進倉庫，S9′ 的「或倉庫」對商人不再成立；本批後合時把那兩字拿掉，先合時寫給 I4 卡對齊。

**第 2.2 節商人那一列**（第 132 行）：依賴「I1 的 S2、S3、S7；存檔批（這局結果寫回才進存檔）；交互」→「I1 的 S2、S5、`PlanInstance`；I2 的 `PlanPickup` 與交互的焦點；存檔批的 Client 存檔（`ReadSave`、`WriteSave`）；安全屋 S1 的 `merchants` 組」；提供「S9；照 I1 的子彈物品給 120 發」不變；不做「對話台本的內容」→「對話台本、倉庫頁、`merchants` 組的讀檔與放置」；開工「存檔批之後」→「安全屋 S1 之後」。代號「（代號開卡時定）」→ `v8-arch-gyo2-merchant`。

**第 4 節最後一列**（第 189 行）：「商人可重複給、給的東西在這局結果寫回後進存檔」→「商人可重複給、給的東西寫進存檔的「身上」（全部放得進才給）、進場時照進場清單生成」。

**第 6 節**（第 230 行）：「商人放在哪張圖、怎麼觸發（NPC 實體、交互、商店 UI）：使用者只定了給什麼，商人批開卡時定」→ 標「已定（#414 第 5.2 節、`-approve-414-phase1`）：安全屋 scene 的 NPC，按 E 交流、再打開交易頁」並指向本份。

**第 0.1 節**（第 37 行末句）、第 2.1 節末與第 6 節第 234 行的空窗期：空窗期由 #414 的分期與 D13 B 改寫，屬於 T（`-training-no-save`）或主會話的整理；本批不改那幾句。

### 8.3 其他文件

- 遊戲流程宣告 `games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md`：3.3 的「商人與任務的『準備中』」拿掉商人（加註「商人在安全屋：`v8-arch-gyo2-merchant`」）；3.7 的頁面表加 `GamePage::Shop`。3.4 的遠征、多人換段由 E1、E2、S2 改，本批不碰。
- scene 格式 `scene-format.zh-Hant.md`：`merchants` 組的說明由 S1 寫；本批只在它的 `data` 說明加「商人 id 對到 `merchants/merchants.json` 的 `id`；對不到時交流頁寫原因」一句（若 S1 已寫則不加）。
- dev_log：本批完成時同一變更寫。

---

## 9. 批次、停止條件

```text
v8-arch-gyo2-merchant（S1 合併後開工；一條線、一個 PR：#411 接著放實作）
├─ 第 0 步 low｜fetch＋merge origin/gyo2（含 #404、T、E1、S1）；逐條對第 1.6 節的 H1～H5、第 1.3 節標「待 #404 合併後確認」的介面
├─ 第 1 步 high｜商人資料檔、LoadMerchants、ClientContent 接上；讀檔測試（每種錯誤一案）
├─ 第 2 步 high｜GiveOffer（PlanPickup 的轉接、全部放得進才給）；純函式測試
├─ 第 3 步 high｜快照的 merchants、ShowMerchants、PromptMerchants、OpenTalk；GamePage::Talk／Shop、talk／shop canvas、TalkActions、ShopActions、結果行；ClientTests（headless，單人與多人）
├─ 第 4 步 medium｜出貨資料、asset_catalog、拿掉房間的商人面板、統合 S9 的改寫（第 8.2 節）、遊戲流程宣告與 scene 格式的註、dev_log；突變（D184）
└─ 第 5 步 high｜設計審查（Opus／high）；純粹 Code Review（Fable／high）；L1 三平台
```

- **上段**（根據）：新的資料格式（商人資料檔）、改 Client 存檔、改已核准的共用形狀（S9）。
- **模型／檔位**：實作者 Opus／high；審查者（設計審查）Opus／high；純粹 Code Review Fable／high（`pure-code-reviewer`，prompt 只給程式範圍）；檢證者（若有改判定，第 10.3 節）Opus／high。第 0 步的定型工作檔位 low，模型仍是 Opus（上段批次）。和 #414 第 7.3 節 S3 列的「Opus／high；Opus／high；Opus／high；Fable／high」相同。
- **跑在哪**：建置、測試、突變在本機 Mac（本工作樹）；Linux 主機不用（第 10 節）。
- **估時**：約 11.5～14.5 小時（第 1 步 2～3 h、第 2 步 2～3 h、第 3 步 4～5 h、第 4 步 1.5 h、第 5 步 2 h）。#414 的粗估 10～13 h 加交流頁（頁、canvas、`greeting` 的讀檔與測試）約 1.5 h。E2 時另多 2～3 天。修訂 3 不變（拿掉進倉庫的一段、加 `no_room` 與放不下不寫，約相抵）。H3 不成立（S1 已畫商人）時減約 0.5 h。超過 1.5 倍停下回報。

### 9.1 停止條件

1. 要動 `engine/**`、`plugins/**`（含 ink、state_machine、ui）的任何程式 → 停。
2. 第 0 步對到的介面和本份不同：H1～H5（S1 的 `merchants` 組、安全屋所在的畫面、`entry`），或 #404 的 `PlayerSave`、`ReadSave`、`WriteSave`、`SaveText`、`SavePath`、`GameOrigin` 的存檔路徑、`ClientContent::Loaded` → 停，改宣告再交。
3. `PlanPickup`、`FindInteraction`、`FocusInteraction` 要改行為才能給商人用（會改 I2 測試的判定）→ 停。轉接（存檔清單轉成 `HeldEntry`）不算。
4. 要動 Match、`Sim`／`Solo` World 的權威 System、net、進場或上繳的程式 → 停（範圍外）。
5. 要改 `merchants` 組的讀檔、放置或 `sceneDigest`（S1 的範圍）→ 停，交主會話和 S1 對齊。
6. 既有測試要改判定、而第 10.3 節沒有那一列 → 停，先補檢證。
7. 要用 Linux 主機 → 停，等使用者說可以（`-linux-hold-1202`）。
8. 估時超過 1.5 倍、或單一問題超過 2 小時 → 停。

### 9.2 和其他批碰不碰到同一批檔

| 批 | 會碰到的檔 | 怎麼處理 |
|---|---|---|
| **S1 安全屋基礎**（[任務卡 安全屋第一期](#local_afe8f7de)） | scene 的 `merchants` 組、安全屋的 scene／模式、`Pages.hpp`（若 S1 也加頁）、`ClientExchange.hpp`、`pvp_game.json` | 本批在 S1 合併後才實作，不並行改；`merchants` 組只用不改（9.1 第 5 點） |
| **S4 倉庫頁**（第一期，和本批可以並行） | `Pages.hpp`（`GamePage` 加 `Stash`）、`pvp_game.json`、`ClientExchange.hpp`（快照加 `stash`）、`ClientWorld.cpp` 的頁面登記、存檔的讀改寫 | 同檔不同處（兩個頁值、兩個 canvas、兩個快照清單）；誰後合併誰 merge（不 rebase）。兩批共用的「從存檔讀、轉成 `HeldEntry`」若兩邊都要，後合的那一批改成呼叫先合的那一份，不留兩份 |
| **#404 存檔批** | `Save.hpp`、`Screens.hpp`、`ClientWorld.cpp`、`client_main.cpp` | S1 之前已合併；只呼叫它的介面 |
| **#413 背包 I4** | `Carried.hpp`（`CarriedItem` 加 `contents`）、存檔的一件、統合 S9′ | 先合的話照樹形寫（第 4.3 節末）；後合的話 I4 照 S9′ 改 `GiveOffer` 的那一段 |
| **#384 換槍** | `items/items.json`、`asset_catalog.json` | 商人資料只列 `nailer_v2`、`nail_ammo`；同檔不同處，誰後合併誰 merge |

---

## 10. 判定、測試、突變、驗收

### 10.1 新測試（本機＋L1 三平台；標籤 `cpu`）

| 測試 | 驗什麼 |
|---|---|
| `[mc-load-shipped]` | 出貨的商人資料讀得進來，內容＝一個商人、一個交易、三件 |
| `[mc-load-errors]` | 第 4.2 節「讀」的每種錯誤各一案：原因指出檔名與哪一件 |
| `[mc-scene-merchants]` | 出貨的每份 scene 裡 `merchants` 組的商人 id，都在出貨的商人資料裡（資料對齊） |
| `[mc-give-empty]` | 空存檔拿一次：Nailer `primary` 12 發、兩盒 `pocket_1`、`pocket_2`；`stash`、`record`、`entry` 不變 |
| `[mc-give-repeat]` | 第 5 節的樣子：第 1 次給；第 2 次放不下、整個不給；把 Nailer 從 `carried` 移到 `stash`（測試直接改存檔，代替 S4）後第 3 次給到 `primary`、`pocket_3`、`pocket_4`；每次的 `GiveResult` 對 |
| `[mc-give-merge]` | 身上有 30 發一盒：補到 60、剩 30 進下一個空口袋 |
| `[mc-give-slot-kind]` | 武器不放進口袋、子彈不放進 `primary`／`secondary` |
| `[mc-give-no-room]` | 三種放不下：武器格滿（`NoSlot`）、口袋全滿（`NoRoom`）、Nailer 放得進但子彈只放得下一盒（`left > 0`）：`GiveResult` 是「放不下」；存檔位元組不變（測試先寫一份空白排版不同於 `WriteSave` 的存檔，重寫就會變）；`carried`、`stash` 都不動 |
| `[mc-give-unknown]` | 存檔裡不認得的件：認得格名的佔格、不併疊；格名不認得的不佔格；兩者原樣留著 |
| `[mc-save-unreadable]` | 存檔讀不了：不寫（檔案位元組不變）、結果行有原因 |
| `[mc-load-shipped]` 的一部分 | 出貨的 `no_room` 有 line ID 與字 |
| `[mc-focus-prompt]`（ClientTests，headless） | 安全屋裡看著商人：提示「[E] 話しかける」；轉開：提示消失；看著門、地上物品時照舊是它們的提示 |
| `[mc-talk-solo]`（ClientTests，headless） | 單人安全屋：看著商人按 E → `GamePage::Talk`、`talk` canvas 有說話者與招呼；「さようなら」、Esc 回 `Playing`；只開交流頁時存檔位元組不變 |
| `[mc-shop-solo]`（ClientTests，headless） | 單人安全屋：交流頁「取引する」→ `GamePage::Shop`、`shop` canvas；點交易 → 存檔寫入、結果行；身上滿時點交易 → 存檔位元組不變、結果行是 `no_room.text`；「戻る」回 `Talk`；Esc 回 `Playing`；`Solo` World 在兩頁時照常走步 |
| `[mc-shop-multi]`（ClientTests，headless，本機的 Match 與 Client） | 多人安全屋：同上；Match 收到的 E 沒有改任何權威狀態（`Interacted` 之外沒有變化）；另一個 Client 的存檔不變 |
| `[mc-shop-unknown-merchant]`（ClientTests） | scene 指的商人不在資料裡：交流頁照開、招呼有原因；交易頁列表空 |

`[mc-shop-multi]` 若要 network 標籤（本機才跑），照 CI 的規則只在本機跑；L1 由 `[mc-shop-solo]` 與純函式測試擋（第 10.4 節）。

### 10.2 突變（`games/object_fps_pvp/docs/mutations.json`；D184：只跑新的與相關的）

| 突變 | 應該被誰殺 |
|---|---|
| 放不下時只給放得下的幾件（給一部分） | `[mc-give-no-room]`、`[mc-give-repeat]` |
| 放不下的件寫進倉庫 | `[mc-give-no-room]` |
| `left > 0` 不算放不下（剩的丟掉、其餘照給） | `[mc-give-no-room]` |
| 放不下時照樣寫檔（內容沒變也寫） | `[mc-give-no-room]`、`[mc-shop-solo]` |
| 不轉接身上的疊（併疊看不到現有的） | `[mc-give-merge]` |
| 不認得的件不算佔格 | `[mc-give-unknown]` |
| 讀不了的存檔照樣寫（當成空存檔） | `[mc-save-unreadable]` |
| 拿過一次就不再給 | `[mc-give-repeat]` |
| 讀檔不檢查物品 `id` 在物品表 | `[mc-load-errors]` |
| 讀檔不經 `PlanInstance` | `[mc-load-errors]` |
| 讀檔收不認得的鍵 | `[mc-load-errors]` |
| 交易 `id` 重複也收 | `[mc-load-errors]` |
| 給東西時改了 `record` 或清掉 `entry` | `[mc-give-empty]` |
| 焦點不是商人也打開交流頁（`OpenTalk` 不看焦點） | `[mc-talk-solo]`、`[mc-focus-prompt]` |
| 按 E 直接進交易頁、跳過交流頁 | `[mc-talk-solo]`、`[mc-shop-solo]` |
| 交易頁的「戻る」回 `Playing`（不回交流頁） | `[mc-shop-solo]` |
| 讀檔收空的 `greeting.line` | `[mc-load-errors]` |
| 讀檔收空的 `no_room.text` | `[mc-load-errors]` |
| 提示不看焦點（一直顯示「話しかける」） | `[mc-focus-prompt]` |
| 交易頁的 Esc 不回 `Playing` | `[mc-shop-solo]` |

約 20 條（修訂 3：拿掉進倉庫的 2 條，加放不下的 4 條與 `no_room` 的 1 條）。`PlanPickup`、`PlanInstance`、`FindInteraction` 本身不改，它們的既有突變不重跑（find 不在改動範圍）。整批的完整重跑照 D184 在 PR 線合併前背景跑一次（本機）。

### 10.3 判定的變更

預期**沒有**既有測試改判定：本批不改進場、存檔格式、權威的 World。拿掉房間的商人面板若讓 ClientTests 既有的房間畫面檢查要改，那是畫面的輸入資料、判定不變，實作時列出；判定真的要變就停（9.1 第 6 點）。

### 10.4 驗收

- **L1 三平台**（linux-x64、windows-x64、macos-arm64）：`cpu|shader` 標籤全過、建置沒有警告。
- **本機（Mac）**：上面的新測試（含只在本機跑的多人）、突變、`acceptance_macos.sh` 的流程能在單人安全屋拿到東西、存檔重開後還在（headless）。
- **Linux 主機**：本批不用（商人不進權威的 World，核心 PvP 的結果不變）。若實作中發現需要，照 `-linux-hold-1202` 停下、等使用者說可以。
- **使用者實機**（可選）：單人與多人的安全屋各拿一次，看提示、交流頁、交易頁、結果行；重開遊戲後東西還在「身上」（S4 已合併時在它的頁看）；身上滿時再拿，看到商人的台詞、倉庫沒變。

---

## 11. 沒查到、未確認的

- **「出售價值為 0」的讀法**：(1) 商人賣給玩家的價錢是 0（＝免費）；(2) 玩家賣回只值 0（不能靠重複領刷錢）。本批兩種讀法都成立；賣的那一批開卡時要問清楚。
- **S1 的介面**（H1～H5）：S1 還沒有宣告，動工前對（9.1 第 2 點）。
- **焦點的時間差在多人時的體感**（第 4.1 節）：讀碼推的，`[mc-shop-multi]` 與使用者實機看。
- 塔科夫的商人、盧布、買到的進倉庫：憑公開知識，未確認（第 3 節）。
- #404 合併後的介面：以 `2d1fcc61` 讀的，動工前對。
- `fixed_step_list` 的一列能不能帶第二個動作：本批不需要。
- 多商人時：scene 的每個 `merchants` 物件各指一個商人 id，本批照 id 打開那一個商人的商店，數量不限。

---

## 12. 檢查與核准

- 敵對式檢查：主會話安排（Opus／high，脈絡分離：只給本稿與使用者的原始要求）。
- 動工前核准：使用者本人，在主會話（使用者 12-04 在 side chat 說「E1，核准，下一個」；照「動工前核准要在主會話」，主會話請使用者確認一句後才動工）。範圍＝修訂 2＋B3（第 4.3 節，使用者 12-04）＋E1＋第 7.2 節的卡片自判＋第 7.3 節修訂 3 另加的判斷（要使用者確認）＋第 8.2 節統合宣告 S9 的改寫＋第 1.6 節的 S1 邊界（尤其 H3：商人的圖歸本批）。實作等 S1 合併進 gyo2 後開始。

---

## 13. 實作時的記錄（2026-12-05，S1 #441 合併後）

和上面的設計不同、或設計沒寫到的地方（判斷照第 9.1 節沒有碰到停止條件）：

1. **第 0 步核對 H1～H5**：H1、H2、H4、H5 照假設成立。H3：S1 已經把三種擺設畫成盒子（`WorldSnapshot::fixtures` 的 `FixtureSnapshot`、Frame 的 `ShownFixture`、`ApplyFixtures`，`client/FixtureView.cpp`），所以第 4.1 節的快照 `merchants` 與 `ShowMerchants` 不做；`PromptMerchants`（排在 `PromptDeploy` 同一處）與 `OpenTalk` 讀 `ShownFixture` 的 `FixtureKind::Merchant`。圖的工作量照第 1.6 節的預期減掉。
2. **交易列表**：`fixed_step_list` 的一列不能放能按的元素（`gyo.ui` 的驗證，`UiValidation.cpp:327`），「點一列＝拿」做不到。改照大廳房間列表的另一半作法（`LobbyScreen.cpp` 的 `RoomRows`）：選中的一列標「▶」，`▲`／`▼`（`pvp.offer_prev`／`pvp.offer_next`）換選、`受け取る`（`pvp.offer`）拿選中的那一個；動作都不帶資料。
3. **結果行**：物品還沒有顯示用的名字，寫物品 `id`、疊數與去的格名（例 `nailer_v2 → primary、nail_ammo 60 → pocket_1`）；讀不了的存檔與寫不成時寫 `SaveText` 的原因。
4. **物品的讀法**：交易的每件和擺放點的 `content` 同形，把 `ReadPickupPoint` 裡讀 `content` 的那段抽成 `world::ReadItemContent`（`world/Pickups.hpp`），兩邊共用；擺放點的錯誤訊息不變。突變 `pu-point-content-unchecked` 的 `find` 跟著改字面（意思不變）。`PlanPickup`、`PlanInstance`、`FindInteraction` 的行為沒有改。
5. **頁面**：gyo2 的 `GamePage` 已有 `Leaving`，本批加在後面：`{ Loading, Playing, Paused, Leaving, Talk, Shop }`。
6. **測試的放法**：`[mc-give-*]` 是 `GiveOffer` 的純函式測試（`tests/object_fps_pvp/client/MerchantTests.cpp`）。存檔那一層（倉庫、戰績、`entry` 不變；放不下時位元組不變；讀不了的存檔不寫）在 ClientTests 的 `[mc-shop-solo]`、`[mc-save-unreadable]` 驗：放不下的檢查先把存檔改成 `WriteSave` 以外的排版，重寫就會變。`[mc-shop-multi]` 用記憶體連線（標籤 `cpu`，L1 跑）；Setup 的另一個 Client 沒有存檔目錄，「另一個 Client 的存檔不變」改驗「Match 上自己的玩家身上不變」。
7. **突變**：第 10.2 節的表逐條一條（20 條），審查後加 3 條（下面第 8 點），共 23 條。「給東西時改了 `record`」由存檔那一層的測試殺，不是 `[mc-give-empty]`：`GiveOffer` 不碰存檔的其他部分。
8. **審查之後（設計審查 Opus／high、純淨 Code Review Fable／high；兩份都沒有 blocker）**：
   - **卡片判斷（要使用者確認）**：場地收「身上」（`GameOrigin::takesCarried`，例 `field`）時，這局結束會用整局的結果覆寫存檔的「身上」，商人在那裡給的東西會無聲消失（兩份審查都指出）。改成：那種場地的交易頁「受け取る」不給、結果行寫「ここでは受け取れません」、不寫存檔。現在出貨的商人只在安全屋（不收「身上」），行為不變；正式地圖裡的交易照 RC-MC2 經 Match。測試 `[mc-shop-carried-stage]`、突變 `mc-shop-carried-stage-given`。
   - 交易的那一段抽成 `GiveOfferToSave`（`client/Merchants.hpp`：讀存檔 → `GiveOffer` → 給了才寫一次），交易頁只把結果轉成字；存檔那一層的不寫、只改「身上」由純函式測試 `[mc-give-to-save]` 直接驗。`RewriteSave` 的註解「每次寫存檔都走它」改成寫明商人的例外。
   - Esc 和按鈕同一幀到時，Esc 優先（`TalkActions`、`ShopActions` 處理 Esc 後就返回）；`Resume` 和商人頁共用 `BackToGame`。
   - 商人的 `id` 上限改用 scene 那一端的 `world::kMaxMerchantIdBytes`（同一個值的兩端用同一個常數）；讀檔改用既有的 `world::ReadContentText`。
   - `ReadItemContent` 的 `rounds`／`count` 型別錯時，訊息帶位置（`offers[0].items[0].rounds`；擺放點的訊息從 `rounds …` 變成 `content.rounds …`，既有測試只比子字串、不受影響）。
   - 測試加強：兩個交易時 ▲▼ 換選、拿的是選中的那個（`[mc-shop-offers]`、突變 `mc-shop-offer-picked-ignored`）；看著倉庫箱按 E 不開交流頁（`[mc-talk-solo]`、突變 `mc-talk-any-fixture`）；多人時 Match 的 `Departures` 與出發口的 `DeployState` 不變（`[mc-shop-multi]`）；`[mc-load-errors]` 補清單裡的檔不在、不是 JSON、別的版本、缺 `no_room`、`offers` 不是陣列、`greeting` 不是物件、`id` 過長、`rounds` 型別錯；邊界的情境各自一個測試案例（讀不了的存檔、資料裡沒有的商人、兩個交易、收「身上」的場地）。
   - **沒採的（列給之後）**：`PlanPickup` 的輸入改成不借用 `EntityId`（第 9.1 節：本批不改 `PlanPickup`）；`PickupContent` 改名並搬到物品那一邊；`ClientWorld.cpp`、`ClientTests.cpp` 過大、商人頁拆成自己的檔（要把 overlay 的共用函式移出匿名 namespace，屬於另一次整理）；`RewriteSave` 的回呼能表示「不寫」；資料裡沒有的商人照第 4.1 節照開交流頁（已核准的設計）；台詞的 line id 與交易的 `id` 現在沒有讀者（第 4.2 節：line id 是對話的、交易 `id` 是資料的鍵）；畫面文字與後備文字寫在程式裡、結果行顯示物品 `id`（既有的寫法）；機制測試用出貨資料（第 10.1 節照出貨的商人寫）。

---

## 修訂紀錄

- **修訂 3**（2026-12-04）：照使用者 12-04（`-merchant-rev2-e1-b1`）推翻 B1、改 B3：給之前用 `PlanPickup` 算，全部放得進「身上」才寫一次；放不下就不給、身上與倉庫都不動，交易頁顯示商人資料的 `no_room` 台詞；商人永遠不碰倉庫（P15）。E 定 E1（原第 7.0 節併入第 7.1 節）。加第 7.3 節：修訂 3 卡片另加的判斷 5 條（等使用者確認）。改 DI-MC3、RC-MC4、S9 的 diff；測試 `[mc-give-overflow]` → `[mc-give-no-room]`、`[mc-give-repeat]` 改寫；突變 17 → 約 20；估時不變。
- **修訂 2**（2026-12-03）：照使用者 #423 Q4「B，但是可以交流，然後打開交易頁」加交流頁：按 E → `GamePage::Talk`（說話者、`greeting`、「取引する」「さようなら」）→ `GamePage::Shop`；商人資料加 `greeting{line, text}`；新決策點 E（推薦 E1：不接 Ink）；第 4.4 節寫明和交互骨架（#375 的四步）、對話研究、ink Plugin 的關係（含之後接 Ink 時「台本在哪一端跑」要定）；商人外觀維持盒子；測試加 `[mc-talk-solo]`、突變 14 → 17；估時 10～13 h → 11.5～14.5 h。
- **修訂 1**（2026-12-03）：照 #414 第一期（S3）重寫。入口從房間畫面改成安全屋 scene 的 NPC＋按 E 打開 `GamePage::Shop`；原決策點 A 撤掉（由 #414 定）；B1、C1、D1、資料檔、digest 照原樣、改標「已定」；加 D5 A、D6 A；依賴改成 S1；加第 1.6 節 S1 的假設；第 9、10 節照新入口重寫（測試加焦點、商店頁單人與多人、scene 對齊；突變 12 → 14）；估時 11～14 h → 10～13 h；拿掉房間畫面的商人面板。
- **修訂 0**（2026-12-02）：初稿（入口推薦 A1 房間畫面）。2026-12-02 暫停、不核准（準備階段要重新設計）。全文在 commit `47d599ca`。
