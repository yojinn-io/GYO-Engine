<!-- batch: v2-inventory-integration -->
# 物品、裝備與武器規則表：統合宣告（`v8-arch-gyo2-inventory-integration`）

任務卡（原 W1 卡）2026-11-29。這一份只寫**各系統的邊界與關聯**：共用的形狀由誰定、各系統依賴什麼、提供什麼、先後。各批自己的實作細節不寫在這裡，寫在各批的宣告（I1 的在 [inventory-i1-declaration.zh-Hant.md](inventory-i1-declaration.zh-Hant.md)）。**改共用形狀（基盤介面）的工作只放在這一份**；其他各份只引用這裡的編號（S1～S9），要改形狀時先改這一份、交使用者核准。核准前不實作。作者 Opus 5.5／high。

修訂 1（同日）：反映 net 批 #393（`v8-arch-gyo2-net-relationship`，宣告 `net-relationship-declaration.zh-Hant.md` 修訂 0，head `5463c8c3`）給本份的四條契約（S4、S6、第 2.2 節）；#393 的 Q-A、Q-C 還沒定，本份寫成「依 #393 的決定」。

修訂 2（2026-11-30）：A 已定為 (A1)（HANDOFF `v8-arch-gyo2-inventory-i1-a`，第 5 節）；B～E 仍待使用者決定。

修訂 3（2026-11-30）：B 已定為 (B1)（HANDOFF `v8-arch-gyo2-inventory-i1-b`，第 5 節）；第 0.2 節的順序、第 2.1 節的總覽、第 2.2 節的關聯表照新順序改；第 2.1 節末寫明已知的空窗期。C～E 仍待使用者決定。

修訂 4（2026-11-30）：C 已定（HANDOFF `v8-arch-gyo2-inventory-settlement`，補充 `-save-loadout-rules`，第 5 節）：結算是遊戲層顯示這局成績的地方，寫不寫回存檔由地圖或模式定。第 0.1、0.2、0.4 節、S7、第 2 節、第 4 節、第 6 節照它改。D、E 仍待使用者決定。

修訂 5（2026-11-30）：D 已定為 (D2)（HANDOFF `v8-arch-gyo2-inventory-i1-d`，第 5 節）：子彈在 I1 就是物品實體，換彈從身上的子彈物品扣；子彈放在訓練圖上給玩家撿（I2）。S1、S2、S3、S5、S7、S8、S9、第 0 節、第 2 節、第 3 節、第 4 節照它改；彈藥數放在哪裡、怎麼進 digest 見 S3 與第 0.3 節。E 仍待使用者決定。

修訂 6（2026-11-30）：E 已定為 (E1)（HANDOFF `v8-arch-gyo2-inventory-i1-e`，第 5 節）；`:181`、`:265` 的新句子寫在 I1 宣告第 5 節。A～E 全部已定。

修訂 7（2026-11-30）：I1 宣告的 F 已定為「重看」（HANDOFF `v8-arch-gyo2-inventory-i1-f`）：數值分給武器、角色、模式三個擁有者，各自只放基礎值，讀的地方一律經「取最終值」的函式（基礎值＋修正值的形狀，修正值另排一批）。加 S10（數值的歸屬與最終值）；S1、S5、第 0 節、第 2 節、第 3 節、第 4 節、第 6 節照它改；使用者沒有明確回答的兩件列為新的核准項 G（`respawnSeconds`）、H（`CombatRules` 拆不拆），見第 5 節。背包完成後重新設計數值分布是待辦 `v8-arch-gyo2-stat-layout-redesign-after-inventory`。

修訂 8（2026-11-30）：使用者核准本份與 I1 宣告（HANDOFF `v8-arch-gyo2-inventory-i1-approved`；使用者在主會話的原話「#390 照推薦，核准」，head `9481047b`）。照推薦定案：G 選 (G1)、H 選 (H1)、`mode-config-declaration.zh-Hant.md:267` 選 A（併進 I1 的 PR、照 F 改成部位倍率跟著角色走）；第 5 節卡片自判的各項一起核准。I1 等 net 批 #393 合併後開工。

修訂 9（2026-11-30）：#393 的 Q-A、Q-C 已定（#393 已核准，HANDOFF `v8-arch-gyo2-net-relationship-approved`：Q-A 選 A、Q-A1 選 (i)、Q-A2 選 (a″)；Q-C 選 A，`-net-relationship-qc`），本份寫「依 #393 的決定」的地方改成定案（S4、第 2.2 節、第 6 節）：`ItemIn` 登記成**跟隨持有者**、持有者不在那個 Client 時**扣下整個物品實體**。G1、H1、`:267` 的 A 已在修訂 8 寫入。

修訂 11（2026-12-01）：B1「I1、I2、存檔批三批接著合、中間不插別批」已解除（使用者在主會話的原話「照建議」，HANDOFF `v8-arch-gyo2-i1-b-lifted`）：I1 合併後換槍 #384 可以先合；第 0.2 節、第 2.1、2.2 節、第 5 節照改。斷線後物品成為孤兒是 I1 的已知缺口，由 #406 修（HANDOFF `v8-arch-gyo2-i1-gap1-deferred`，第 6 節）。

修訂 10（2026-11-30）：揮拳批（#397）定了 A4（HANDOFF `v8-arch-gyo2-unarmed-punch-a4-holster`）：拳頭是武器圖鑑裡的一把預設武器 `weapons/fists/weapon.json`，不是物品；拳頭沒有彈匣、不換彈、沒有口徑。使用者選 J1（`-unarmed-punch-g-j`，原話「weapon.json 拆兩層的改動誰來做：照建議」）：I1 一開始就把 `weapon.json` 做成兩層。改 S1（`rules` 必填傷害、最大傷害、射程、冷卻、`body_action`；選填的 `rules.magazine` 放容量、換彈、口徑；`world` 改選填）、S3（`Magazine` 只在有彈匣的武器上）、S6 與 S1 的「之後擴充」、S10、第 2.1、2.2、2.3、4 節。`FinalWeaponRules` 的參數形狀不變。這是改已核准的形狀；使用者已確認修訂 10（HANDOFF `v8-arch-gyo2-inventory-i1-two-layer-confirmed`；使用者在 side chat 的原話「OK沒問題。」，head `bcab3b9c`，主會話轉告）：兩層形狀、第 6.2 節的兩處放寬與兩處收緊、第 9 節修訂 10 的卡片自判、突變約 33 個與時間多 1.5 小時一起確認。

修訂 12（2026-12-01）：照 I2 宣告（`inventory-i2-declaration.zh-Hant.md`，使用者核准 HANDOFF `v8-arch-gyo2-inventory-i2-approved`，原話「核准」）第 9.2 節的 diff 改 S8、第 2.2 節 I2 那一列與第 5 節一條卡片自判：訓練圖的物品由 scene 的擺放點指定、Match 生成（Q1 A），擺放點可配置（Q5 A），放不下的留在地上（Q3 A），丟棄與死亡掉落排在批次表「背包／容器／搜屍（I4 起）」那段（Q4 A）。I2 的 PR 裡改。

修訂 13（2026-12-02）：存檔批（`v8-arch-gyo2-save-loadout`）實作後，S7 的「定義者」欄補 Client 端與 wire 的實作位置（`save.json`、`HandInCarried`、`CarriedReceived`、`CarriedOut`）；不改形狀。實作狀態，最終文字在存檔批合併前核准定。

修訂 14（2026-12-05）：照商人宣告（`merchant-declaration.zh-Hant.md` 修訂 3，使用者核准 HANDOFF `v8-arch-gyo2-1204-approve-411-427`，原話「#411 修訂 3 核准」）第 8.2 節改 S9、第 2.2 節商人那一列、第 4 節最後一列與第 6 節商人那一條：商人是安全屋的 NPC，給的東西直接寫 Client 存檔的「身上」（全部放得進才給、不碰倉庫），不經 Match、不生成物品實體。商人批的 PR 裡改。

修訂 15（2026-12-04）：照 I4 統合宣告（[I4 統合](inventory-i4-integration-declaration.zh-Hant.md)，修訂 3 head `4467a3950`；使用者核准 HANDOFF `v8-arch-gyo2-1204-merge-410-approve-413-425`，原話「#413 核准」）第 2.3 節改 S2、S4、S5、S6、S7、S8、S9 的格、第 1 節末與第 2.1、2.2 節 I4 那一處。形狀的意思與欄位由 I4 統合定（S2′～S13、N1～N3），本份只指過去。

修訂 16（2026-12-05）：照 I4 統合修訂 5（HANDOFF `v8-arch-gyo2-i4-data-no-rig`）改 S5 的「之後擴充」：I4 只加背包一種穿戴格，不做胸掛格。

修訂 17（2026-12-05）：商人批（#411）先合併，S9 以它的版本為準（上面修訂 14）；I4 只在後面加「改「身上」時保留已有件的 `contents`、`PlanPickup` 的輸入是「身上」的樹」（I4 統合 S9′，修訂 6）。原本 I4 那一處的「之後擴充：倉庫」照商人拿掉（商人不碰倉庫、不經 Match）。merge `gyo2` 時解衝突改，修訂 15、16 是原本 I4 的修訂 14、15 改號。

修訂 16（2026-12-05）：I4-data（`v8-arch-gyo2-inventory-i4-data`）實作後，S7 的「定義者」欄補樹的實作位置（`contents`、存檔第 2 版、wire 第 2 版、前序編號）；不改形狀。實作狀態，最終文字在 I4-data 合併前核准定。

修訂 18（2026-12-08）：I4-move（`v8-arch-gyo2-inventory-i4-move`）實作後，S6、S8、S9 的「定義者」欄補實作位置（S6′ 的換槍、丟下與漏斗、`PlanPickup` 的樹）；不改形狀。實作狀態，最終文字在 I4-move 合併前核准定。

出處：HANDOFF `v8-arch-gyo2-inventory-integration`（本份的職責與寫法）、`-weapon-data-a`／`-b`／`-c`／`-merge-into-i1`、`-save-loadout-rules`、`-authority-hash-not-fixed-needs`、`-relationship-mechanism-only`、`-inventory-u1`～`-u6`、`-inventory-u4-search-budget`、`-kernel-relationship-q1`～`-q6`、`-weapon-switch-review-1`～`-7`、`-weapon-switch-l`、`-dialogue-not-shop`；批次表 `rebuild-batch-plan.zh-Hant.md` 的「Kernel 通用 Relationship」那一列（I1 起的順序）；#387（`claude/gyo2-kernel-relationship-general`，head `a909f6ba`）、#384（`claude/gyo2-weapon-switch`，head `b9dfeb4e`）、#382 背包研究 `inventory-equipment-research.zh-Hant.md`。

---

## 0. 前提、原則、結論

### 0.1 用遊戲的例子

新玩家第一次進遊戲，身上什麼都沒有。他進訓練圖，地上擺著一把射釘槍和幾盒釘子，按 E 撿起來，射釘槍掛到他的主武器欄，釘子各放進一個口袋。彈匣打空了按 R，換彈從口袋裡的釘子扣。他在訓練圖按 Esc 撤離，這局結束，結算畫面顯示這局帶出了什麼；訓練圖若設成寫回，存檔的「身上」寫進這把槍和彈匣裡的釘子（訓練圖寫不寫回，使用者還沒定）。之後他進 PvP，Client 把「身上」交給 Match，Match 在他的主武器欄生成一把射釘槍實體。他走到撤離點，這局結束，Match 把這局結果傳回，PvP 說要寫回，Client 寫回存檔；他死了或中途退出，也進結算，只是帶出的東西是空的。之後有了商人，他也可以找商人拿一把射釘槍和 120 發（同一種釘子物品）。

這段路上每一步都碰到同一組形狀：武器規則表（射釘槍的數值與兩個視角的檔）、物品實體（地上那一把、主武器欄那一把是同一個實體；一盒釘子也是一個實體，帶數量）、裝備欄（`ItemIn{holder, slot}`；口袋也是裝備欄的格）、拿著哪一把（`ActiveItem`）、進場的「身上」（存檔與 Match 之間交的那一份）。這一份把它們一次定好，讓 I1、存檔批、換槍、撿起、商人各自只做自己那一段。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 出處 | 掛在它上面的 |
|---|---|---|
| 每個物品一個實體；地上、背包、身上是同一個實體換 component，編號與實例狀態不變 | `-inventory-u1` (a) | S3、S4、第 3 節 |
| `ItemIn{holder, slot}` 建在 Kernel 通用 Relationship 上；角色本身是 holder，身上的格子（主／副武器…）＝裝備欄，也用 `ItemIn`，不另做 `Loadout` | `-inventory-u2-kernel-relationship` (1)(2) | S4、S5 |
| 核心 PvP 的射釘槍也是武器實體、掛裝備欄；彈藥與冷卻在武器上；開槍只有一條路。核心 PvP 的**結果**（位置、命中、血量）逐位元相同，digest 組成可以變 | `-inventory-u3` (a) | S3、第 3 節、I1 第 6 節 |
| 只回滾每 tick 輸入改的值（`ActiveItem`、`Magazine`、`WeaponTiming`）；撿、丟、搬只在 Match 改，Client 照收到的寫；防複製六條 | `-inventory-u4` (a)＋附帶要求 | S3、S4、S6 |
| `slot` 是 `ItemIn` 的資料（整數），格子版（I5）只改 `slot` 的編碼，不動 Kernel | `-inventory-u5` (a) | S4 |
| 武器規則表 `weapons/weapons.json`：遊戲裡有哪幾種武器、數值從哪裡讀；列幾把都可以，現在只有 Nailer；不管玩家帶什麼、不管模式能用什麼；模式設定不提武器 | `-weapon-data-b` (1) | S1、S9 |
| 不用過渡期寫法（沒有 `HeldWeapon()`、沒有「清單只准一把」）；這是整體設計 | `-weapon-data-b` (2) | 全部 |
| 只有訓練圖在地上擺一把武器讓玩家撿；PvP 地圖不這樣做 | `-weapon-data-b` (3) | S8、第 2 節 |
| W1 併進 I1，當 I1 的第一步（推翻 F1） | `-weapon-data-merge-into-i1` | 第 2 節 |
| 程式裡不留武器的預設數值 | `-weapon-data-a`（A1） | S1 |
| `weapon.json` 寫上第一人稱、第三人稱定義檔，Client 從 `weapon.json` 找到它們 | `-weapon-data-c`（C3） | S1 |
| 存檔放 Client，單機與聯機共用；分「身上」與「倉庫」，進場與結算只動「身上」；聯機進場時「身上」交給 Match、等 Match 回覆收到才從存檔刪；結算時 Match 傳回、Client 寫；中途退出＝死亡＝全丟；單機死亡、中途退出都不丟；Match 不留玩家資料、但有資料結構與 codec；新玩家沒有預設裝備，商人給射釘槍＋120 發（賣出價值 0、可重複領）；模式設定不放起始裝備、不限制能帶什麼；拿掉 Gateway D7 的存檔服務。補充（2026-11-30）：結算是遊戲層顯示這局成績（帶出的戰利品、擊殺怪物數、擊殺玩家數）的地方，內容由遊戲定義，不是 Engine 的機制、存檔批也不定義；這局怎樣算結束是遊戲或地圖的規則（死亡也進結算、帶出為空）；這局結果寫不寫回存檔、何時寫由地圖或模式定，存檔仍只有一份、屬於玩家 | `-save-loadout-rules`、`-inventory-settlement` | S7、第 2 節 |
| 換槍只依賴「裝備欄裡有 N 把武器實體」；`ActiveItem` 固定登記、一律存在；只有一把時 `select` 不理；不設玩法組 | `-weapon-switch-review-2a`、`-2b` | S6、第 2 節 |
| 順序：#387 → net 批 #393 → I1（含 W1）→ I2 → 存檔批 → 換槍 #384 → I4 起；I1、I2、存檔批三批接著合、中間不插別批（**已解除**：I1 合併後 #384 可以先合，HANDOFF `v8-arch-gyo2-i1-b-lifted`）；存檔批和換槍的先後沒另外指定（2026-11-30 起；原本的 I1 → 存檔批 → 換槍、I2 在 I4 一組，由 B1 改掉） | `-weapon-switch-review-7`、`-weapon-data-merge-into-i1`、`-inventory-i1-b` | 第 2 節 |
| 商店 NPC 的對話和商品是兩個系統；台本最多發事件 | `-dialogue-not-shop` | S9 |
| 數值分給擁有者、只放基礎值：武器 6 欄在 `weapon.json` 的 `rules`；部位倍率（頭、軀幹、腿）與生命上限跟著角色走（每個玩家可能因裝備而不同）；形狀是「基礎值＋修正值」，讀的地方一律經「取最終值」的函式，現在沒有修正值、函式原樣回傳；修正值系統另排一批；背包完成後重新設計數值分布 | `-inventory-i1-f`（選 A）、`-stat-layout-redesign-after-inventory` | S1、S5、S10、第 2 節 |
| 子彈在 I1 就是物品實體，換彈時從身上的子彈物品扣；子彈的來源是訓練圖上擺放、和地上的武器一樣撿（I2）；子彈物品的定義屬 I1；商人之後照同一個子彈物品給 120 發 | `-inventory-i1-d`（D2） | S2、S3、S5、S8、S9、第 2 節 |

### 0.3 兩條原則怎麼落到形狀上

- **權威 hash 不依賴固定需求**（`-authority-hash-not-fixed-needs`）：武器有幾種、裝備欄有幾格（含口袋幾格）、身上帶幾件、子彈分幾疊、一疊最多幾發，全部來自資料（S1、S2、S5、S7）。**彈藥數**只放在物品實體上——彈匣裡的在武器的 `Magazine{rounds}`，備彈在每一疊子彈的 `Stack{count}`；沒有「玩家的總備彈」這種彙總 component（總數是讀的時候走 `HeldItems` 加起來，HUD 也這樣算）。所以每一幀的權威 digest 只是多了 `Stack` 這一種 component 的 `HashValue`，疊數、格數變了都不用改 hash 的程式。**基礎值＋修正值**（F）也一樣：基礎值在內容表（進 `rulesDigest`／`characterDigest`），之後的修正值是物品實體上的 component，進 per-component 的 `HashValue`；最終值是讀的時候算出來的，不存成 component、不進 hash。程式裡沒有「兩把」「主／副」這種常數；每一幀的權威 digest 走過世界裡現有的實體與 component（`PvpWorld.cpp:60` 起的 `HashValue`），表的雜湊逐項走過（帶數量）。一格、N 格、零件都成立。
- **關係只提供機制**（`-relationship-mechanism-only`）：Kernel（#387）只提供「A 指向 B、B 上的反向清單、B 被刪時照宣告處理 A」（`Relationship.hpp:46-69`、`:169`，head `a909f6ba`）。`ItemIn`、`HeldItems`、「物品」「欄位」「能放什麼」全部在遊戲（`games/object_fps_pvp/`），由遊戲用 `Registrar::Relationship<ItemIn>()`（`Registry.hpp:225`）自己宣告。

### 0.4 結論

1. 共用的形狀有十個（S1～S10，第 1 節）。每一個寫明**誰定義**（第一個引入它的批）、**誰讀**、**誰之後會擴充**。
2. I1 提供 S1～S6 與 S7 的 Match 端入口；存檔批提供 S7 的 Client 端與 wire、照地圖或模式的設定寫回這局結果；撿起批提供 S8；商人批提供 S9；換槍只擴充 S6 與 S1 的欄位（第 2 節）。
3. 要使用者決定的有 A～E 五點（第 5 節）；A 已定為 (A1)、B 已定為 (B1)、C 已定（結算屬於遊戲層、寫不寫回由地圖或模式定）、D 已定為 (D2)（子彈在 I1 就是物品）、E 已定為 (E1)（`mode-config-declaration.zh-Hant.md:181`、`:265` 在 I1 的 PR 改）；I1 宣告的 F 已定（數值分給武器、角色、模式，經「取最終值」的函式讀，S10）。G 已定為 (G1)、H 已定為 (H1)；本份已核准（`-inventory-i1-approved`）。B 定的是 **I1 合併後到「有人拿得到槍」之間的空窗**：不用過渡期寫法，I1、I2、存檔批三批接著合；I1 合併到存檔批合併之間核心 PvP 不能實際遊玩，這是已知、使用者接受的空窗期（第 2.1 節末）。

---

## 1. 共用的形狀（S1～S10）

名字是本份定的；欄位的細節（JSON 鍵名、讀檔錯誤、Codec 位元組）由引入它的批定，改了形狀（多一種東西、少一個欄、意思變了）才回到這一份。

| # | 形狀 | 長相 | 定義者（引入的批） | 讀的 | 之後擴充 |
|---|---|---|---|---|---|
| **S1** | 武器規則表 | `weapons/weapons.json`（安裝清單，照 `maps/arenas.json`）列 `weapons/<w>/weapon.json`；`weapon.json` 有 `rules`，分兩層（修訂 10，`-unarmed-punch-g-j` J1）：**每一把都有的**——傷害、最大傷害、射程、冷卻、`body_action`（開槍時第三人稱上半身播哪一組，Match 算 hitbox 的姿勢看它；I1 只有 `shoot`）——全部必填；**選填的 `rules.magazine`**——容量、換彈時間、`caliber`（這把吃哪一種彈，字串）——有＝用彈匣（三個都必填），沒有＝不用彈藥、不能換彈（拳頭、之後的刀）。程式不留預設：沒有 `magazine` 是「這把沒有彈匣」，不是「用預設的彈匣」。另有 `viewmodel`（第一人稱定義檔，必填）、`world`（第三人稱定義檔，**選填**：沒有＝第三人稱手上不畫東西），路徑相對武器資料夾。`rules` 是**基礎值**；讀的地方經 S10 的 `FinalWeaponRules` 拿最終值，不直接讀表 | **I1 第 1 步（W1）**；`caliber`：I1 第 2 步（D2）；兩層：I1（J1） | `UseWeapons`（換彈找同 `caliber` 的子彈）、`JudgeShots`、重生補彈匣、HUD、Client 的第一人稱與第三人稱、`rulesDigest` | 換槍：`rules` 加 `hide_seconds`、`draw_seconds`、`automatic`；清單加 AK。揮拳批（#397）：清單加 `fists`（沒有 `magazine`、沒有 `world`）、`body_action` 加 `punch` 與 Match 的 hitbox 姿勢照它、角色資料的 `default_weapon` |
| **S2** | 物品定義表 | `items/items.json`（安裝清單）列 `items/<i>/item.json`；`item.json` 有穩定的 `id`（存檔用）、`slots`（能放哪種欄）、`weapon`（武器規則表裡的一把，選填）、`stack`（一疊最多幾個，選填；有＝可堆疊）、`ammo{caliber}`（這是哪一種彈，選填；有 `ammo` 的必須有 `stack`）、之後的 `container`、`armor` | **I1**（`stack`、`ammo`：D2） | 生成物品實體、放進欄時的檢查、換彈、存檔、商人、撿起 | I4：`container`＝格的清單（名字＋種類，同 S5），I4-data（I4 統合 S2′）；I6（`armor`） |
| **S3** | 物品實體 | 每件物品一個實體：`Item{definition}`（S2 的索引，決策資料、公開）；武器另有 `WeaponTiming{nextShotTick, reloadEndTick}`（公開、回滾：Match 算 hitbox 的姿勢與 Client 畫對手的換彈都讀它；I1 實作時已定 Q2 A，使用者在主會話的原話「照建議」，HANDOFF `v8-arch-gyo2-inventory-i1-impl-q1-q2`），**有彈匣的武器**（S1 的 `rules.magazine`）再有 `Magazine{rounds}`（私人、回滾；沒有彈匣的武器不帶它）；可堆疊的另有 `Stack{count}`（私人、回滾：換彈每 tick 會扣它，照 `-inventory-u4` (a) 與 #382 第 4.2 節）。**彈藥數**：彈匣裡的在武器的 `Magazine`，備彈在每一疊的 `Stack`，沒有彙總。換彈結束時從同 `caliber` 的各疊照 S5 的格序扣（不照 `HeldItems` 的順序）；扣到 0 的那一疊由 Match 刪掉，預測裡不刪（#382 第 4.2 節末段）。`PlayerCombat` 拿掉 `ammo`、`nextShotTick`、`reloadEndTick` | **I1**（`Stack`：D2） | `UseWeapons`、`JudgeShots`、HUD、存檔、撿起 | 撿起：`OnGround`、撿起時併疊（I2）；I6：`Durability` |
| **S4** | 物品在哪裡 | `ItemIn{holder, slot}`：遊戲宣告的關係（`kRelationship{.source="ItemIn", .target="HeldItems"}`，`OnTargetDespawn::Detach`、`SourcesPerTarget::Many`）；`using HeldItems = RelationshipTarget<ItemIn>;` 在 holder 上由 Kernel 維護。不回滾。搬動＝重新插入一個 `ItemIn`（#387 的「換目標或改資料欄＝再插入」）。**網路與權威（#393 的契約）**：`ItemIn` 的 Codec 由遊戲寫；權威只登記 `ItemIn`（`authority.Component<ItemIn>`：權威模組改用 Kernel 的 `Relationship<T>` 登記，I1 實作時已定 Q1 A，使用者在主會話的原話「照建議」，HANDOFF `v8-arch-gyo2-inventory-i1-impl-q1-q2`）、不登記 `HeldItems`；`HeldItems` 不複製，Client 的 Kernel 從收到的 `ItemIn` 推出。兩端 `HeldItems` 的成員相同、**順序不保證相同**（#393 Q-C 選 A），所以「哪一件在哪一格」只看 `ItemIn.slot`，不看清單順序。**可見性**（#393 Q-A 選 A）：I1 把 `ItemIn` 登記成跟隨持有者——物品的有效可見性＝持有者的（往上走到根）；Q-A1 (i)：遊戲的 `PeerVisibility` 規則和跟隨衝突時跟隨優先；Q-A2 (a″) 在 `ItemIn` 上選預設的「扣下整個來源實體」——持有者不在那個 Client 時，物品整個不送（已送過的刪掉），持有者回來時一起生成。所以 Client 上不會有「物品在、`ItemIn` 不在」的物品；沒有 `ItemIn` 的只有地上的物品（I2 的 `OnGround`）。私人元件（`Magazine`、`Stack`）不跟隨，照 `ShowPrivate` | **I1**（建在 #387 上；複製靠 net 批 #393） | 所有讀「誰身上有什麼」的 System | I4：holder＝角色／容器物品／屍體，`slot`＝holder 的格清單的第幾格（I4 統合 S4′）；內容的可見性照 I4 統合 S12、N1；I5：`slot` 的編碼 |
| **S5** | 裝備欄 | 角色資料 `characters/<c>/character.json` 加裝備欄的清單（每格一個名字與種類，例 `primary`、`secondary`，以及口袋 `pocket_1`～`pocket_4`，種類都是 `pocket`）；`ItemIn.slot`＝這個清單的第幾格（1 起算，0 不用）；物品定義的 `slots` 寫能放哪種格；一格放一件（一疊子彈算一件，flecs 也是一疊佔一格）。口袋幾格是角色資料，程式沒有常數。角色資料另有角色的**基礎數值**（生命上限、部位倍率，F；見 S10），與角色的**預設武器** `default_weapon`（武器表裡沒有彈匣那一層的一把；揮拳批 #397，A4） | **I1**（口袋：D2） | 生成物品實體、放進欄的檢查、`ActiveItem`、換彈扣子彈的順序、換槍的 `select`、撿起 | I4：角色加背包穿戴格（I4 統合 S5′）；容器裡的格在物品定義（S2′）；I6：護甲欄 |
| **S6** | 拿著哪一把 | `ActiveItem{slot}`，在玩家身上，固定登記、一律存在；生成與重生時＝第 1 個有武器的格（「第 1 個」照 S5 裝備欄的格序，不照 `HeldItems` 的順序），裝備欄沒有武器時＝0；**0＝用持有者角色的預設武器**（揮拳批 #397 起；之前叫空手），它不是物品，時序 `WeaponTiming` 在持有者身上；公開複製、回滾。I4：只指角色的格；拿著的被搬走＝空格＝預設武器（I4 統合 S6′） | **I1**（決策點 A）〔實作狀態，`v8-arch-gyo2-inventory-i4-move`：拿著的被搬走或丟下時，漏斗 `MoveItems` 呼叫 #384 的 `BeginChange` 換到預設武器（`world/GroundItems.cpp` 的 `LeaveHand`）；`ActiveItem` 只指角色的格，放進容器的武器不拿在手上〕 | `UseWeapons`、`JudgeShots`、HUD、第一人稱與第三人稱畫哪一把 | 換槍：加 `since` 與收槍、拔槍的目標（#384 第 4.2 節），`select` 輸入。揮拳批（#397，A4）：`ActiveItem{0}` 的意思從「空手」改成「用持有者角色的預設武器」，`FinalWeaponRules(world, 0, holder)` 回傳它 |
| **S7** | 進場的「身上」 | 一份清單，每件：物品 `id`（S2）、放在哪一格（S5 的名字）、實例狀態（武器的 `Magazine`、可堆疊的 `Stack`）。同一份資料有三個用處：存檔的「身上」、Client 交給 Match 的 wire、這局結束時 Match 傳回的結果。I4：每件可帶 `contents`（樹，I4 統合 S7′）；倉庫的一件也可以 | 形狀：**本份**；Match 端入口「照清單生成物品實體、掛進裝備欄」：**I1**；Client 端讀寫、wire、回覆、寫回：**存檔批**〔實作狀態，`v8-arch-gyo2-save-loadout`：Client 端＝`save.json` 的 `carried`（`client/Save.hpp`）；wire＝`HandInCarried`（Client → Match，net 的 `ClientMessage`）、`CarriedReceived`（收據）、`CarriedOut`（這局結束的結果；兩者 Match → Client，`ServerMessage`），codec 在 `world/CarriedWire.hpp`、兩端共用，清單的每件都是 S7 的一件；回覆的被拒件以清單裡的位置指（`CarriedRefusal::index`，加欄）；形狀不變〕〔實作狀態，`v8-arch-gyo2-inventory-i4-data`：`CarriedItem::contents`（`world/Carried.hpp`）；`save.json` 第 2 版，`carried` 與 `stash` 的件可帶 `contents`，第 1 版照讀（`client/Save.hpp`）；`HandInCarried`、`CarriedOut` 的 codec 第 2 版遞迴寫 `contents`；被拒件的 `index` 改成樹的前序編號（平的清單和以前相同）〕 | Match 的入場、單機的入場、存檔、測試與 A/B | 倉庫（存檔批，只在存檔裡、不進場）；格子（I5） |
| **S8** | 地上的物品 | 物品實體沒有 `ItemIn`、有 `OnGround{位置、朝向}`；撿起＝拿掉 `OnGround`、插入 `ItemIn`，同一個實體。訓練圖的那一把與子彈由 scene 的**擺放點**指定（玩法組 `pickups`，照 `games/object_fps_pvp/docs/scene-format.zh-Hant.md`；擺放點的資料寫明放什麼（`content`）與要不要重生、幾秒（`respawn`），可配置（I2 Q5））；Match（單機是 Local World）開局**生成物品實體**、Server 配號、照一般實體複製；物品本身不是 scene 物件、不是 `Placed`（I2 宣告 Q1 選 A，HANDOFF `v8-arch-gyo2-inventory-i2-q1`）。I7 的戰利品點是同一條路加擲骰（U6） | **撿起批（I2）**（擺放點：I2 Q1）〔實作狀態，`v8-arch-gyo2-inventory-i4-move`：撿起、搬、拆疊、丟下都由權威的 `MoveItems` 處理（`world/GroundItems.cpp`，取代 `PickUpItems`）；丟下＝同一批指令拿掉 `ItemIn`、放 `OnGround`，距離是 `ground_item_rules.json` 第 2 版的 `drop_distance`；Client 的請求 `ItemRequest`／`ItemRequestResult`（`world/ItemRequests.hpp`）〕 | 交互（`Interacted`）、`Walls`、可見性 | 丟下：I4-move；屍體：I4-death（I4 統合 S13）；帶出的清單含容器內容：I4-data（I2 宣告 Q4，`-inventory-i2-q4`）；戰利品點：I7 |
| **S10** | 數值的歸屬與最終值（F） | **三個擁有者，各放基礎值**：武器（`weapon.json` 的 `rules`：傷害、最大傷害、射程、冷卻；有彈匣的再有 `rules.magazine` 的容量、換彈、`caliber`）；角色（`character.json` 的 `health`：生命上限、頭／軀幹／腿的部位倍率）；模式（模式規則表：`movement`、`damage`，以及死亡後怎麼處理，見決策點 G）。**取最終值的函式**：`FinalWeaponRules(武器那一件, 持有者)`（武器那一件是 0：持有者角色的預設武器，揮拳批 #397）、`FinalCharacterStats(角色實體)`，參數是實體，所以之後修正值（裝備、配件上的 component）只改函式裡面，呼叫的地方不變；現在沒有修正值，原樣回傳基礎值。開槍、換彈、傷害、生命上限、HUD 一律經它們讀，不直接讀表（設計審查看，不加守衛）。最終值不存、不進 hash | 函式與基礎值的型別：**I1**；修正值的 component 與疊加順序：**修正值批**（另排）；哪個值歸誰：背包完成後重新設計（`-stat-layout-redesign-after-inventory`） | `UseWeapons`、`JudgeShots`（傷害讀**被打的人**的部位倍率）、`Die`／重生、HUD | 修正值批：修正值 component、疊加；I4 之後：數值分布重新設計（值可能換擁有者） |
| **S9** | 給物品的人（商人） | 商人的資料檔（`merchants/merchants.json` 列 `merchants/<m>/merchant.json`；每個交易列給的物品，每件＝物品 `id`＋實例狀態，和 S7 的一件去掉格名同形；不放價錢）；商人是**安全屋 scene 的 NPC**（`merchants` 組），按 E 先交流、再打開交易頁；給的東西**直接寫 Client 存檔**（不經 Match）：給之前照撿起的放法（`PlanPickup`）算，全部放得進「身上」才寫，放不下就什麼都不給、商人說台詞（`no_room`）；商人不碰「倉庫」；不生成物品實體，進遊戲一律經 S7 的進場清單；和對話台本分開（`-dialogue-not-shop`）：「打開交易頁」是遊戲畫面的頁面請求，交流頁的按鈕發它，台本之後發同一個請求；120 發＝`nail_ammo` 兩盒 60（S2 的 `stack`）。I4：改「身上」時原樣保留已有件的 `contents`，`PlanPickup` 的輸入是「身上」的樹（I4 統合 S9′） | **商人批**〔實作狀態，`v8-arch-gyo2-inventory-i4-move`：`PlanPickup` 的輸入是「身上」的樹（`HeldEntry::in`、`PlacesInOrder`：角色的格，再照前序走穿戴的容器，一個 holder 放完才輪到下一個），`CarriedPlacer` 改「身上」時保留已有件的 `contents`〕 | 交互（焦點）、交流頁與交易頁、存檔（讀改寫） | 代價（物品清單）、賣、對話、正式地圖裡的交易（[商人宣告](merchant-declaration.zh-Hant.md) RC-MC2） |

**刻意不放進共用形狀的**：`ActiveItem` 的換槍狀態（#384 自己的）、存檔檔案的外層格式（存檔批自己的，只要求「身上」的每件長得像 S7）、商店 UI。翻找的預算原列在這裡，I4 起改由 I4 統合 S12、N2 定。

**模式配置（#367）在這些形狀裡的位置**：模式**不**列武器、物品、起始裝備，也**不**限制能帶什麼（S1、S2 是遊戲內容，S7 來自存檔）。模式仍可以帶**規則**（例：死亡掉不掉、重生補不補彈匣），這些是「怎麼玩」，不是「能帶什麼」。`mode-config-declaration.zh-Hant.md:181`、`:265` 在 I1 的 PR 改（決策點 E 已定 E1；新句子見 I1 宣告第 5 節）。

---

## 2. 各系統：依賴、提供、先後

### 2.1 總覽

```text
物品與裝備（統合：本份）
├─ #387 Kernel 通用 Relationship｜提供 Registrar::Relationship<R>、RelationshipTarget<R>、Detach／Despawn、Many／One
├─ net 批｜提供 作者關係的複製（ItemIn 到 Client）、目標晚到時等
├─ I1（含 W1）｜提供 S1～S6、S10、S7 的 Match 端入口；核心 PvP 的射釘槍變成實體；子彈物品、口袋、換彈從身上扣（D2）
├─ 撿起批 I2｜提供 S8、訓練圖的那一把與子彈（原「緊接 I1」，B1 已解除）
├─ 存檔批｜提供 S7 的 Client 端、wire、回覆；收到這局結果＋地圖說要寫回 → 寫回；拿掉 D7（原「緊接 I2」，B1 已解除）
├─ 修正值批（另排）｜擴充 S10：修正值 component、疊加順序（F 選 A）
├─ 換槍 #384｜擴充 S1（hide/draw/automatic、AK）、S6（since、目標、select）
├─ 揮拳 #397｜擴充 S1（fists：沒有 magazine、沒有 world；body_action 的 punch）、S6（ActiveItem{0}＝預設武器）、角色資料的 default_weapon
├─ 商人批｜提供 S9（照 I1 的子彈物品給 120 發）
└─ I4 起（I4 的 6 個子批見 I4 統合第 3 節；I5 格子、I6 護甲、I7 戰利品照舊）；背包完成後重新設計數值分布（`-stat-layout-redesign-after-inventory`，批次表排在 I4 之後）
```

順序（B1，`-inventory-i1-b`；「三批接著合」**已解除**，HANDOFF `v8-arch-gyo2-i1-b-lifted`：I1 合併後換槍 #384 可以先合）：#387 → net 批 #393 → I1（含 W1）→ I2 → 存檔批 → 換槍 #384 → I4 起。原寫：I1、I2、存檔批三批接著合進 gyo2，中間不插別批；存檔批和換槍誰先，使用者沒有指定。

**已知的空窗期（使用者接受）**：I1 合併到存檔批合併之間，核心 PvP 不能實際遊玩——玩家進場時 S7 的清單沒有人填，所有人空手（I1 宣告第 3.4 節）。I1 合併到 I2 合併之間，訓練圖也拿不到槍；I2 合併後只有訓練圖撿得到。這段期間不做 PvP 實機試玩；測試與逐位元 A/B 直接給 S7 的清單，不受影響。空窗期靠三批接著合縮短，不靠過渡期寫法消掉（`-weapon-data-b` (2)）。空窗期什麼時候結束，還看訓練圖寫不寫回（C 已定為由地圖或模式決定，訓練圖怎麼設使用者還沒定）：訓練圖寫回，存檔批合併後在訓練圖撿的槍就帶得進核心 PvP；訓練圖不寫回，核心 PvP 的第一把槍要等商人批（第 6 節）。

### 2.2 關聯表

| 系統 | 依賴（形狀／前一批） | 提供 | 不做 | 先後 |
|---|---|---|---|---|
| **#387 Kernel 通用 Relationship** | — | `Registrar::Relationship<R>`（`Registry.hpp:225`）、`RelationshipTarget<R>`（`Relationship.hpp:169`）、`OnTargetDespawn`（`:46`）、`SourcesPerTarget`（`:54`）、`RejectedRelationship`（`:247`）；來源只能插入或拿掉、不能就地寫（`:219`） | 物品、欄位的概念（P15） | 已實作，等 L1 |
| **net 批 #393**（`v8-arch-gyo2-net-relationship`） | #387 | 作者宣告的關係在 Client 上照收到的寫（來源一律插入、目標側不複製）；目標還沒進 World 時等；給 I1 的契約：`ItemIn` 的 Codec 由遊戲寫、Mark `ItemIn` 不 Mark `HeldItems`、兩端目標側順序不保證相同（Q-C 選 A）、可見性跟隨目標由作者選（Q-A 選 A，Q-A1 跟隨優先）、目標不在時每種關係由作者選扣下整個實體或只扣那一格（Q-A2 (a″)，預設扣下整個實體）；I1 在 `ItemIn` 上選跟隨＋扣下整個實體 | 物品的規則、`ItemIn` 的 Codec | #387 之後、I1 之前 |
| **I1**（`v8-arch-gyo2-inventory-i1`） | #387、net 批 | S1（W1）、S2、S3、S4、S5、S6；S7 的 Match 端入口（單機與聯機同一條）；`UseWeapons`、`JudgeShots`、重生、HUD、第一人稱與第三人稱改讀物品實體；C3 的 Client 讀法；`rulesDigest` 收 S1、S2；**子彈物品**（`items/nail_ammo/item.json`、`Stack`、口袋）與換彈從身上扣、扣到 0 由 Match 刪（D2）；**S10**：角色資料的 `health`（生命上限、部位倍率）、`FinalWeaponRules`／`FinalCharacterStats`（原樣回傳）、`CombatRules` 拆掉與 `respawnSeconds` 的去處（決策點 G、H 的推薦） | Client 存檔、wire 上的「身上」、這局結果的寫回（存檔批）；結算的內容與這局怎樣算結束（遊戲與地圖）；`OnGround`、撿起與併疊、訓練圖擺子彈（I2）；商人；換槍的收槍拔槍與 `select`（#384）；修正值（修正值批）；數值分布的重新設計（I4 之後） | net 批之後 |
| **撿起批 I2**（`v8-product-pvp-pickup-drop`，#382 第 7.2 節） | I1 的 S3、S4、S5；交互（`Interaction.hpp`，`Interacted`） | S8；訓練圖 scene 的擺放點與 Match 生成的那一把與子彈（I2 Q1 選 A；D2，`-inventory-i1-d`；只在 `pvp_training_v1` 的 scene，玩法組只在 `sandbox` 模式開，`modes/sandbox.json:9-13`）；同一步兩人撿同一把的固定順序；撿子彈時併進身上同種的疊、放不下的進空口袋、口袋滿了時剩的留在地上（I2 Q3 選 A）；守恆測試從這一批開始。死亡掉落、丟棄不在 I2（I2 Q4 選 A，排在批次表「背包／容器／搜屍（I4 起）」那段）。訓練圖這局結果不寫回（存檔批 D2，HANDOFF `v8-arch-gyo2-save-loadout-d`）：寫不寫回是地圖或模式的設定，I2 不寫死 | PvP 地圖擺武器 | I1 之後（B1 的「接著合」已解除，`v8-arch-gyo2-i1-b-lifted`）；存檔批第 2 步等 I2 |
| **存檔批**（`v8-arch-gyo2-save-loadout`） | I1 的 S2、S7 入口 | Client 存檔的「身上」與「倉庫」；聯機進場時把「身上」交給 Match、等回覆才刪；單機進場讀；**收到這局結果＋地圖說要寫回 → 寫回**（聯機由 Match 傳回、單機在本機；決策點 C）；拿掉 `PlayerSave.hpp`、`SaveSync.hpp`、`MatchSaves`（Gateway D7） | 物品的形狀（照 S2、S7）；結算的內容與畫面（遊戲定義：帶出的戰利品、擊殺數…）；這局怎樣算結束（遊戲或地圖的規則）；寫不寫回（地圖或模式的設定） | I2 之後、緊接著合（B1）；和換槍的先後未指定 |
| **換槍 #384** | I1 的 S1、S5、S6（裝備欄有 N 把） | AK；S1 的 `hide_seconds`、`draw_seconds`、`automatic`；S6 的 `since` 與目標；`PlayerInput.select`、hold `Fire`；第一人稱多把切換、第三人稱 `sockets`／`grip`；`select` 指到沒有武器的格（空格、口袋）時不理 | 裝備從哪裡來（照 S7）；`ActiveItem` 的存在與初值（I1） | I1、I2 之後；和存檔批的先後未指定 |
| **揮拳 #397**（`v8-arch-gyo2-unarmed-punch`） | I1 的 S1（兩層形狀與「沒有 `magazine`」的讀法、J1）、S6；#384 的換槍流程（收槍） | `weapons/fists/weapon.json`（照 S1 的兩層，沒有 `magazine`、沒有 `world`）；角色資料的 `default_weapon`；`ActiveItem{0}`＝用預設武器、預設武器的 `WeaponTiming` 在玩家身上；`body_action` 的 `punch` 與 hitbox 姿勢；主動收槍 | S1 的兩層形狀本身（I1 定）；拳頭不是物品，不進 S2、S7 | 宣告依 I1 的兩層形狀；先後照批次表 |
| **商人批**（`v8-arch-gyo2-merchant`） | I1 的 S2、S5、`PlanInstance`；I2 的 `PlanPickup` 與交互的焦點；存檔批的 Client 存檔（`ReadSave`、`WriteSave`）；安全屋 S1 的 `merchants` 組 | S9；照 I1 的子彈物品（`nail_ammo`）給 120 發（決策點 D 已定 D2：子彈物品與扣除在 I1） | 對話台本、倉庫頁、`merchants` 組的讀檔與放置 | 安全屋 S1 之後 |
| **修正值批**（代號開卡時定） | I1 的 S10 函式；有修正值的來源（裝備、配件，I4／I6 起） | 修正值 component（在物品實體上，進 per-component hash）、疊加順序；只改 `FinalWeaponRules`／`FinalCharacterStats` 的裡面 | 基礎值放哪（S1、S5、模式） | 另排（批次表）；數值分布重新設計之前或之後，開卡時定 |
| **#367 模式配置** | — | 模式的規則表（`movement`、`damage`；G 選 G1 時加 `death`）與玩法組；**不列**武器、物品、起始裝備 | 能帶什麼 | `:181`、`:265` 的改寫在 I1 的 PR（E1）；#384 不改 `:265` |
| **I4 起** | 以上 | I4：容器、翻找、屍體（6 個子批，I4 統合第 3 節）；I5 格子、I6 護甲、I7 戰利品點照舊 | — | #384 之後（批次表）；I4 子批的先後見 I4 統合第 3.1 節 |
| **數值分布重新設計**（`v8-arch-gyo2-stat-layout-redesign-after-inventory`） | 背包完成（I4 起） | 哪些值屬於武器、角色、裝備、模式；修正值怎麼疊加；S10 的歸屬表改寫 | — | I4 之後（批次表） |

### 2.3 換槍 #384 的宣告要跟著改的地方（給 #384 卡，本卡不改它的分支）

- 第 2.2 節「模式規則表有 `weapons`（W1）與 `items`（I1）」→ 遊戲內容的兩張安裝清單（S1、S2），模式不列。
- 第 4.1 節「AK 的武器與物品定義放進 W1／I1 定的定義清單」→ AK 加進 `weapons/weapons.json` 與 `items/items.json`，兩個模式的 json 都不動；`rulesDigest` 因清單多一把而變。
- AK 的 `weapon.json` 照 S1 的兩層寫（修訂 10）：彈匣容量、換彈時間、口徑放進 `rules.magazine`；`body_action` 寫 `shoot`；`hide_seconds`、`draw_seconds`、`automatic` 放在 `rules` 那一層（不在 `magazine` 裡）。
- 第 4.1 節「裝備怎麼放」的 T1 → 用 I1 的 S7 入口；S2、S4（暫時的開發參數、I1 的暫時給法）不再需要：I1 沒有暫時給法。
- 第 4.2 節 `ActiveItem{slot, since}` → `ActiveItem{slot}` 由 I1 引入（決策點 A），#384 加 `since` 與目標。
- 第 4.3 節「`PresentationContent::viewmodels` 從 `weapon.json` 的視角索引讀、拿掉 `kViewmodelWeapon`」→ I1 已做（C3）；#384 只做多把同時載入後的切換顯示與收槍拔槍片段。
- 第 6 節「只拿 Nailer 的場次」→ 用 S7 入口給每個玩家一把 Nailer 與足夠的子彈（I1 第 6 節的同一個做法）。
- 裝備欄多了口袋（S5，D2）：`select` 的格號照 S5 的格序（含口袋）；指到沒有武器的格（空格、口袋裡的子彈）時不理，和「指到空欄時不理」同一條。換槍時換彈作廢的規則不變；換彈扣子彈照 I1。

---

## 3. 成熟方案（源碼）

本機版本：Bevy `6a911653f`、flecs `09790b5f7`（v4）。Bevy 是主參考（`v8-arch-gyo2-hierarchy-bevy-and-primary-reference`）。

| 問題 | Bevy | flecs | 其他 | GYO 怎麼取 |
|---|---|---|---|---|
| 物品在哪裡 | 來源側一個 component 存目標，目標側的集合由 hook 維護（`crates/bevy_ecs/src/relationship/mod.rs:150-215`、`:219-260`）；一個實體同一種關係只能指一個目標（`:32`） | `ContainedBy` 登記成 `flecs::Exclusive`（`examples/cpp/game_mechanics/inventory_system/src/main.cpp:279-281`），搬動＝重新 add、舊的 pair 被取代（`:153-154`） | — | S4：#387 照 Bevy 的形；一個 `ItemIn`＝天生 Exclusive |
| 關係帶資料（`slot`） | 可以：多欄時標出目標欄（`mod.rs:43-47`），但**其他欄必須 `Default`**、helper 會把它們填成預設（`macro_logic/src/component.rs:441-446`），而且 relationship component 一律 `Immutable`（`component.rs:310-312`），改值＝重新插入 | pair 的第一個元素是 component 時帶資料（`docs/Relationships.md:877-882`） | lightyear `ControlledBy` 也標 immutable（`crates/replication/replication/src/control.rs:52`） | S4：`slot` 是 `ItemIn` 的欄；#387 也是「只能插入或拿掉、不能就地寫」（`Relationship.hpp:219`），搬格子＝再插入，和 Bevy 一致 |
| 容器被刪時 | 預設拿掉來源上的關係、來源留下（`mod.rs:307-327`）；`linked_spawn` 才一起刪（`:82-94`） | `OnDeleteTarget` 的 `Remove`（預設）／`Delete`／`Panic`（`docs/ComponentTraits.md:319-333`） | — | S4：`Detach`（屍體、背包被刪時物品留下，#382 第 3.3 節） |
| 定義是資料、實例是實體 | 定義是 `Asset`，實體上放 `Handle<T>`（`examples/asset/custom_asset.rs:64-65`） | prefab＋`IsA`，實例預設複製值（`docs/ComponentTraits.md:1257-1269`）；實例反查種類（`main.cpp:40-88`） | Unity Entities 的 blob asset 由 component 引用（`com.unity.entities/Documentation~/blob-assets-concept.md:7-9`）；Mass 的 shared fragment（`MassSample/README.md:168`） | S2、S3：`Item{definition}` 指到內容表，數值不複製到實體上（同 Bevy 的 handle、Unity 的 blob）；實例自己的狀態（`Magazine`）才在實體上 |
| 「裝備中」 | 沒有範例 | `Active` tag，不限一件（`main.cpp:14`、`:332-335`），**沒有欄位編號** | Unity ghost group 只講撿、丟、帶三把（`com.unity.netcode/Documentation~/ghost-groups.md:40-41`） | S5：欄位編號放 `ItemIn.slot`，欄的清單放角色資料（#382 第 3.3、3.5 節） |
| 可堆疊的物品（子彈） | 沒有範例 | 一疊＝一個實體帶 `Amount{value}`（`main.cpp:16-18`），一疊佔一格、代表多個（`:255-256`）；搬進容器時有同種的就加到那一疊、刪掉來源（`:133-149`）；沒有上限 | 塔科夫：子彈有口徑、一疊佔一格、有上限（遊戲本身，沒有源碼）；Lyra 的備彈是 tag 數值：只讀文件、本機沒有源碼，未確認 | S2、S3：照 flecs，一疊一個實體、`Stack{count}`；加上 S2 的 `stack` 上限與 `ammo{caliber}`（塔科夫的口徑）；併疊是 I2 的撿起規則 |
| 「多件中拿著一件」 | 沒有 | 沒有 | 四家都沒有 | S6：`ActiveItem{slot}` 在玩家身上（#382 第 3.3 節）；不是關係，因為它指的是欄、不是實體（欄空了它還在） |

**和別家不同的地方**：

1. **欄位編號**：四家都沒有「關係上帶欄位編號」的範例。GYO 照 Bevy「關係帶資料」與 flecs「pair 帶資料」的能力放 `slot`，欄位的意思由遊戲定（P15）。膠水：`slot` 在 `ItemIn` 裡、不是 Bevy 那種 `Default` 填的欄——GYO 的入口是插入整個 `ItemIn`，沒有 Bevy `with_related` 那種只給目標的 helper，所以不會被填成 0。
2. **`ActiveItem` 不是關係**：Bevy 一對一關係（`mod.rs:67-80`）也能表示「唯一拿著的」，但它指向實體；換槍要的是「換到第 n 格」、格空了也要記得，所以放欄的編號。這是 #382 研究時的形，#384 已照它寫。

#382 引用的源碼行號核對結果（偵察，Opus／high）：大部分相符；兩處要更正、記在第 6 節。

---

## 4. 測試與驗收的分工

| 驗什麼 | 在哪一批 |
|---|---|
| S1、S2、S5 的讀檔（每種錯誤一案）、`rulesDigest` 收表 | I1 |
| S1 的兩層：沒有 `magazine` 的武器物品照規則（不扣彈、不換彈、沒有 `Magazine`）、`magazine` 三欄缺一是錯誤、沒有 `world` 時第三人稱不畫 | I1 |
| 預設武器（拳頭）、`ActiveItem{0}` 開一槍、`body_action` 的 `punch` | 揮拳 #397 |
| S10：傷害讀被打的人的部位倍率、生命上限讀角色資料、重生秒數讀模式（G1）、讀的地方都經最終值函式（設計審查） | I1 |
| 修正值怎麼疊、裝備改了最終值 | 修正值批 |
| 核心 PvP 結果逐位元相同（每個玩家用 S7 入口拿一把 Nailer 與夠用的子彈；I1 第 6 節） | I1 |
| 換彈從身上扣：同 `caliber` 照格序扣、不夠時裝多少算多少、沒有就不開始換彈、扣到 0 由 Match 刪、子彈守恆（彈匣多的＝疊少的） | I1 |
| 「身上」交給 Match、回覆、刪、地圖說要寫回時寫回（說不寫回時不寫）、中途退出＝全丟；單機不丟 | 存檔批 |
| 守恆（每件物品恰在一處）、同一步兩人撿同一把 | I2 起（#382 第 12.5 節） |
| 裝備欄有 0～3 把時的換槍 | #384（測試用 S7 入口給裝備，T1） |
| 撿子彈、併疊、口袋滿了 | I2 |
| 商人可重複給、給的東西寫進存檔的「身上」（全部放得進才給）、進場時照進場清單生成 | 商人批 |

---

## 5. 要使用者決定的點

| # | 問題 | 選項 | 推薦 | 證據 |
|---|---|---|---|---|
| **A**（**已定：A1**） | `ActiveItem` 由誰引入 | **(A1) I1 引入 `ActiveItem{slot}`**（固定登記、初值＝第 1 個有武器的格），I1 的開槍就讀它；#384 只加 `since`、目標與 `select` (A2) 照 #384 原稿由換槍引入，I1 的開槍讀「主武器欄」 | **(A1)**。機制：(A2) 的「讀主武器欄」就是一種 `HeldWeapon()`，換槍時再拿掉——`-weapon-data-b` (2) 不要過渡期寫法。(A1) 的 `ActiveItem` 和 #384 定的初值規則相同（#384 第 4.2 節「生成或重生時，`slot`＝第 1 個有武器的欄」），換槍只是讓它會變。取捨：I1 多一個回滾、複製的 component；#384 的宣告要改一處（第 2.3 節）。**決定**：使用者選 (A1)，原話「照建議」；理由照使用者原則「不要用臨時做法，這個是整體設計」（`-weapon-data-b`）：I1 一開始就是最終形狀，換槍 #384 只在上面加收槍、拔槍的時間與 `select`（HANDOFF `v8-arch-gyo2-inventory-i1-a`） | #384 第 4.2 節；#382 第 3.3 節；HANDOFF `-inventory-i1-a` |
| **B**（**已定：B1**；「三批接著合」2026-12-01 已解除，HANDOFF `v8-arch-gyo2-i1-b-lifted`） | I1 合併後「有人拿得到槍」之前的空窗 | **(B1) I1 → I2（撿起＋訓練圖那一把）→ 存檔批，三批緊接著合**；這段期間 gyo2 上只有訓練圖拿得到槍（I2 之後），PvP 要等存檔批把「身上」帶進場；測試與 A/B 一律用 S7 入口給裝備，不受影響 (B2) 存檔批先於 I2：存檔批合了以後，「身上」還是空的（沒有撿起、沒有商人），要手寫存檔才有槍 (B3) 把存檔批的「身上」交接併進 I1 | **(B1)**。機制：照使用者的「只有訓練圖擺武器」，拿到第一把槍的路是撿起；「身上」要有東西，就得先有撿起再有結算。三批之間沒有任何暫時程式，空窗只是 gyo2 上的玩法暫時玩不到。(B2) 讓存檔批的驗收只能靠手寫存檔；(B3) 讓 I1 變得更大（I1 已含 W1）。取捨：(B1) 改了使用者定的順序（原本 I1 → 存檔批 → 換槍，I2 在 I4 一組），I2 要提前；空窗期間不做 PvP 實機試玩。**決定**：使用者選 (B1)，原話「照建議。」；I1、I2、存檔批三批接著合進 gyo2、中間不插別批，改了原本的順序（`-weapon-switch-review-7`）；I1 合併到存檔批合併之間核心 PvP 不能實際遊玩，是已知、使用者接受的空窗期（第 2.1 節末）（HANDOFF `v8-arch-gyo2-inventory-i1-b`） | `-weapon-switch-review-7`；`-weapon-data-b` (3)；#382 第 7.1 節；HANDOFF `-inventory-i1-b` |
| **C**（**已定：重新定義，解讀 1**） | 「結算」是什麼（`-save-loadout-rules`「在遊戲結算（現在還沒有）時寫入」） | **(C1) 存檔批定一個「結算」事件**，誰發由遊戲流程與模式規則定；這一輪：訓練圖（單機與聯機）的 Esc「撤離」＝結算；核心 PvP 沒有局的結束，聯機離開＝死亡＝全丟（照規則） (C2) 訓練圖離開不結算，只有之後的撤離點、局結束才結算（訓練圖撿的槍帶不走，要等商人或撤離模式） | **(C1)**。機制：沒有結算，撿到的槍永遠進不了存檔，B 的那條路走不通。現在的「撤離」只是回選單（`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md:104`）。取捨：訓練圖聯機時 Esc 撤離就能把東西帶走，和「聯機中途退出＝死亡」的界線靠「撤離＝結算、斷線與強制關閉＝離開」分開——要使用者確認這條界線。**決定**：兩個選項都不照原樣用，使用者重新定義了結算。原話依序：「結算其實就是遊戲層顯示玩家這局的信息，收集到了什麼戰利品，擊殺了多少怪物，擊殺了多少玩家。」「我在想存檔要不要放在地圖裡。」（side chat 列出三種解讀後）「是的，我想的就是1.」——解讀 1＝寫不寫回由地圖決定（解讀 2 每張地圖各一份存檔、解讀 3 地圖狀態存進存檔，沒選）。結果：結算是遊戲層顯示這局成績的地方，內容由遊戲定義、不是 Engine 的機制、存檔批也不定義；這局怎樣算結束是遊戲或地圖的規則（訓練圖 Esc 撤離、PvP 撤離點；死亡也進結算、帶出為空），I1 與存檔批都不寫死；寫不寫回、何時寫由地圖或模式定，存檔仍只有一份、屬於玩家、單機與聯機共用；存檔批只負責「收到這局結果＋地圖說要寫回 → 寫回」。訓練圖寫不寫回，使用者還沒定。理由：結算是給玩家看的這局資訊，屬於遊戲；由地圖決定寫不寫回，訓練圖才不會變成反覆撿槍帶去 PvP 的地方（HANDOFF `v8-arch-gyo2-inventory-settlement`） | `-save-loadout-rules`；`game-flow-declaration.zh-Hant.md:104`；HANDOFF `-inventory-settlement` |
| **D**（**已定：D2**） | 120 發彈藥（備彈）什麼時候變成物品 | **(D1) 商人批**一起做：彈藥物品（`stack`）、換彈從身上扣；I1 照現行「備彈無限、換彈補滿彈匣」 (D2) I1 就做備彈物品與扣除 | **(D1)**。機制：I1 要證明核心 PvP 結果逐位元相同（U3），現在核心 PvP 是無限備彈；備彈一改，結果就不同，證明要另寫。商人是第一個給彈藥的來源，備彈物品和它一起才有使用者。取捨：商人批之前「120 發」這個數字沒有地方放；核心 PvP 要不要也從身上扣備彈，到商人批時再定（是規則，可以放模式配置）。**決定**：使用者選 (D2)（不是卡片推薦的 D1），原話「D2，子彈放在 訓練圖上。」；子彈在 I1 就做成物品實體，換彈時從身上的子彈物品扣；子彈的來源是訓練圖上擺放、和地上的武器一樣撿；子彈物品的定義屬 I1、訓練圖擺放與撿起屬 I2（I1、I2、存檔批接著合，`-inventory-i1-b`）；商人之後照同一個子彈物品給 120 發。理由：使用者的選擇；「還沒有商人時子彈從哪來」由訓練圖擺放解決，不需要測試專用或暫時的來源（HANDOFF `v8-arch-gyo2-inventory-i1-d`）。D1 推薦時擔心的「證明要另寫」：I1 第 6 節改成給每個玩家夠用的子彈，結果行照舊逐位元比，另比子彈守恆 | `-inventory-u3`；#382 第 4.2 節末段；HANDOFF `-inventory-i1-d` |
| **E**（**已定：E1**） | #367 `mode-config-declaration.zh-Hant.md:181`、`:265` 要不要改寫 | **(E1) 在 I1 的 PR 一起改**：`:181` 的「之後 W1 加 `weapons`」改成「武器與物品是遊戲內容的安裝清單（統合宣告 S1、S2），模式不列」；`:265` 的 W1 那一列改寫成 I1，W3 那句照 `-weapon-switch-review-3` 的原文 (E2) 不改，在兩行旁加註指向本份 | **(E1)**。機制：已核准的宣告寫著和現行決定相反的做法，之後的卡讀到會照它做（#384 就照 `:265` 寫了「放進模式的清單」）；文件與同一條線一起改（批次的慣例）。取捨：改已核准的宣告，所以交使用者。**決定**：使用者選 (E1)，原話「照建議」；`:181`、`:265` 都在 I1 的 PR 一起改，`:265` 用 `-weapon-switch-review-3` 定的句子，和 I1 的設計對不上處照 I1 改、寫出差異（I1 宣告第 5 節）；#384 不改 `:265`。理由：兩行的前提都已被推翻（`-weapon-data-b`、`-weapon-switch-review-2b`），在 I1 一次對上新設計，也不會兩張卡改同一行（HANDOFF `v8-arch-gyo2-inventory-i1-e`） | `mode-config-declaration.zh-Hant.md:181`、`:265`；`-weapon-data-b`；`-weapon-switch-review-3`；HANDOFF `-inventory-i1-e` |
| **G**（**已定：G1**） | `respawnSeconds`（死亡後幾秒重生）放哪裡 | **(G1) 從 `CombatRules` 拿掉，放進模式規則表的新種類 `death`**（`rules/death_rules.json`，version 1：`{ "version": 1, "after_death": { "respawn": { "seconds": 3 } } }`）：「死亡後怎麼處理」是模式的規則，值是「重生（帶秒數）」或之後的「進結算」；I1 只做 `respawn` 一種，「進結算」由帶來這局結束的那一批加（它要用遊戲層的結算，C）；核心 PvP 與 sandbox 都填重生 3 秒，行為不變；`death` 是必填的種類（死亡一定要有處理） (G2) 留在程式裡（`CombatRules` 或一個常數），等數值分布重新設計時再搬 (G3) 放角色資料 | **(G1)**。機制：使用者問「如果我的地圖沒有重生時間呢？例如，死亡直接進結算」——這是「這局怎麼玩」，照 `-inventory-settlement`「這局怎樣算結束是遊戲或地圖的規則」與第 1 節末「模式可以帶規則（死亡掉不掉、重生補不補彈匣）」，屬於模式；不屬於角色（同一個角色在練習場與戰場會不同）。(G2) 留著就是 H 的雜物箱，而且程式裡留一個預設值違反 A1。取捨：模式檔多一個種類、`rulesDigest` 多收一張表；「進結算」那一種留到之後，I1 的讀法只認 `respawn`，不認得的值是讀取失敗 **決定**：照推薦選 (G1)（HANDOFF `v8-arch-gyo2-inventory-i1-approved`；使用者在主會話的原話「#390 照推薦，核准」，head `9481047b`） | `-inventory-settlement`；`-weapon-data-a`（A1）；`mode-config-declaration.zh-Hant.md:181`（規則表的種類由遊戲程式認得）；HANDOFF `-inventory-i1-approved` |
| **H**（**已定：H1**） | `CombatRules` 整個拆掉嗎 | **(H1) 拆掉**：武器 6 欄 → `weapon.json`（S1）；`maximumHp`、`headPermille`、`bodyPermille`、`legPermille` → 角色資料的 `health`（S5、S10）；`respawnSeconds` → G 的去處；`GameRules::combat` 跟著拿掉；`CombatRules.hpp` 裡的函式（`ShotDamage`、`TicksFor`、`ChooseShotOutcome`…）留在原檔，只拿掉結構 (H2) 留一個只裝 `respawnSeconds` 的 `CombatRules`（G 選 G2 時） (H3) 留 `CombatRules` 當「最終值」的彙整型別（武器＋角色的值合在一起） | **(H1)**。機制：拆完以後三樣分屬角色、角色、模式，沒有一樣屬於「戰鬥規則」；留著就是雜物箱，下一個人會把不知道放哪的值丟進去（「它在嗎？」→ 不該在就拿掉，AGENTS §2.2）。(H3) 把兩個擁有者的值合成一個型別，修正值批要拆回去。取捨：`ShotDamage` 的參數改成 `(武器的最終值, 被打的人的最終值, 部位, 剩餘生命)`，突變的 find 要改寫；(H1) 要 G 選 G1 或 G3（`respawnSeconds` 要有去處），G 選 G2 時只能 (H2)。**決定**：照推薦選 (H1)（HANDOFF `v8-arch-gyo2-inventory-i1-approved`；使用者在主會話的原話「#390 照推薦，核准」，head `9481047b`） | AGENTS §2.2；`sim/CombatRules.hpp:20-32`；HANDOFF `-inventory-i1-approved` |

F 在 I1 宣告第 9 節（已定：重看，`-inventory-i1-f`）；它把數值分給三個擁有者（S10），G、H 是它帶出來、使用者沒有明確回答的兩件。

卡片自己判、不交決定的（已和本份一起核准（HANDOFF `v8-arch-gyo2-inventory-i1-approved`；使用者在主會話的原話「#390 照推薦，核准」，head `9481047b`））：

- **部位倍率讀被打的人的**（F）：倍率是「這個身體哪裡比較怕打」，裝備差別在被打的人身上（頭盔、護甲），所以 `JudgeShots` 用被打的人的 `FinalCharacterStats`；現在只有一種角色，值和現在相同。
- **`health` 的寫法**：`character.json` 的 `"health": { "maximum_hp": 100, "part_permille": { "head": 2000, "body": 1000, "leg": 750 } }`，生命寫點數、讀成 milli-points（照武器的傷害）；部位名照 `HitPart`，G6 的部位資料化 (1c) 再改成表。
- **S2 物品定義表另立**（不讓物品實體直接指武器）：商人給的彈藥不是武器、之後的護甲也不是，`Item` 要指到一張能放所有物品的表；武器規則表只回答武器的數值（`-weapon-data-b` (1)）。照 #382 第 3.1 節與 #384 第 4.1 節（`items/patchwood_ak/item.json`）。
- **`Item` 在 wire 上用表的索引、存檔用 `id`**：兩端的表由 `rulesDigest` 保證相同，索引短；存檔跨版本，表的順序可能變，所以用穩定的 `id`（照 #382 第 3.1 節「部位用表索引上 wire」）。
- **S4 用 `Detach`、`Many`**：一個玩家身上有多件（主、副…）；玩家實體被刪時物品留下（屍體掉落）。「一格只放一件」是遊戲的檢查（#387 Q6 (a)）。
- **重生時物品留在身上、彈匣補滿**：核心 PvP 現在的行為（`PvpWorld.cpp:599-602`、`:627`）；死亡掉落是 I2 的模式規則。D2 之後重生補彈匣仍不扣身上的子彈（核心 PvP 現在的行為，第 6 節的比對靠它）；要不要扣是模式規則，之後的模式配置再定。
- **子彈放口袋（S5 的格）**，不另做「身上、沒有格」的位置：口袋是最終的形（塔科夫也有固定口袋），I4 的胸掛、背包只是多了容器裡的格；「沒有格」的位置會讓扣子彈的順序沒有依據（`HeldItems` 的順序兩端不保證相同），I4 也得拿掉它。口袋 4 格照塔科夫，是角色資料。
- **彈種用 `caliber` 字串對上**（`weapon.json` 的 `rules.magazine.caliber` ＝ `item.json` 的 `ammo.caliber`；修訂 10 起口徑在 `magazine` 裡），不讓武器直接指一件子彈物品：之後同一口徑可以有多種子彈。
- **換彈在結束時扣**（現在也是結束時補滿，`PvpWorld.cpp:453-455`）；開始換彈要身上至少有 1 發同口徑的；結束時不夠就裝多少算多少。
- **對手看得到口袋裡的子彈實體（`Item`、`ItemIn`），看不到數量（`Stack` 私人）**：和武器的 `Magazine` 同一條規則；口袋內容整個不給別人看，是 I4 容器可見性那一批的規則（`PeerVisibility` 以實體為單位，`Replication.hpp:475-481`）。
- ~~訓練圖的那一把是 scene 物件、不是開局生成~~（2026-12-01 由 I2 宣告 Q1 改定為 A，HANDOFF `v8-arch-gyo2-inventory-i2-q1`，使用者原話「照建議」）：訓練圖的那一把與子彈由 scene 的擺放點指定、Match 開局生成物品實體，和 U6 的戰利品點同一條路；`Placed` 留給擺放點這種兩端都該有、不會被拿走的東西。
- 名字：`ItemIn`、`HeldItems`、`Item`、`Magazine`、`WeaponTiming`、`ActiveItem`、`Stack` 照 #382、#387 用過的；`nail_ammo`、`pocket`、`caliber` 是本份取的；`pickups` 這個玩法組名由 I2 定。

---

## 6. 沒查到、未確認的

- #382 的兩處引用要更正（偵察結果，沒跑範例）：第 12.2 節的 `main.cpp:279-281`「OnDelete」——範例沒有用 OnDelete，容器被刪的條件是 `OnDeleteTarget`（`docs/ComponentTraits.md:319-333`）；第 87 行「`Attack` 共用」——flecs v4 預設複製（`ComponentTraits.md:1265-1269`），範例沒給 `Attack` 登記 Inherit。不影響本份的形狀；由圖書管理員或下一次動 #382 的卡改。
- Bevy 生態有沒有背包、裝備欄的 crate：本機沒有，未查。Unity、Mass 沒有物品範例。
- net 批 #393 的 Q-A、Q-C 已定（#393 已核准，HANDOFF `v8-arch-gyo2-net-relationship-approved`：Q-A 選 A、Q-A1 選 (i)、Q-A2 選 (a″)；Q-C 選 A，`-net-relationship-qc`）；本份照它寫（S4）。I2 要注意：物品一停止跟隨（丟到地上、持有者被刪），就改看它自己的 `PeerVisibility`；`ShowPlayers`（開打前只給自己的玩家與 `Placed`）要把地上的物品算進去，不然開打前丟下的物品會在 Client 上被刪、下一 tick 再生成（#393 宣告第 6.4 節「作者的規則要照常算跟隨中的實體」）。I1 沒有丟下，重生也不刪實體；但**連線結束時 `SeatPlayers` 會刪掉玩家**，`ItemIn` 是 `Detach`，他身上的物品留在 Match 上成為孤兒（不在任何人身上、也不在地上）。這是 I1 的已知缺口（I2 卡與存檔批卡讀 I1 實作時發現），I1 不修，由斷線保留座位那一批修：斷線不刪玩家、同一個 userId 重連接回原本的實體，`ItemIn` 維持 `Detach`（#406，`v8-arch-gyo2-disconnect-keep-seat`；使用者在主會話的原話「照建議」，HANDOFF `v8-arch-gyo2-i1-gap1-deferred`）。
- 訓練圖上擺幾盒子彈、每盒幾發、撿起時口袋滿了怎麼辦：I2 定（是地圖與撿起的規則）。
- ~~商人放在哪張圖、怎麼觸發（NPC 實體、交互、商店 UI）：使用者只定了給什麼，商人批開卡時定。~~ 已定（#414 第 5.2 節、`-approve-414-phase1`）：安全屋 scene 的 NPC，按 E 交流、再打開交易頁（[商人宣告](merchant-declaration.zh-Hant.md)）。
- 這局結束時 Match 傳回的結果裡，除了「身上」還要不要給存檔別的（局數、死亡數：`-save-loadout-rules` 說「若還要，改放 Client 存檔」）：存檔批定。結算畫面顯示什麼（擊殺怪物數、擊殺玩家數等）由遊戲定義，不在本份。
- 基礎值＋修正值的別家做法（Unreal GAS 的 base value＋modifier、塔科夫的配件改數值）：side chat 憑記憶舉的；本機 `~/Code/GitHome` 沒有 Unreal、塔科夫的源碼，Bevy、flecs、Unity Entities、MassSample、Godot 裡也找不到屬性修正值的範例（`grep` `StatModifier`、`AttributeModifier`、`BaseValue` 零命中）。所以 S10 只定「基礎值在表、讀的地方經函式」這個形，修正值的疊加順序由修正值批對照別家時定。
- `mode-config-declaration.zh-Hant.md:267`（G6 那一列）寫「傷害表＝頭 2000‰、軀幹 1000‰、腿 750‰」，把部位倍率放在模式的 `damage` 表；F 定為跟著角色走，兩者相反。**已定：A**——併進 I1 的 PR 一起改，照 F 改成部位倍率跟著角色走（HANDOFF `v8-arch-gyo2-inventory-i1-approved`；使用者在主會話的原話「#390 照推薦，核准」，head `9481047b`）；新句子見 I1 宣告第 5 節。
- 訓練圖這局結果寫不寫回存檔，使用者還沒定（`-inventory-settlement`）。它決定 B1 的空窗期什麼時候結束：寫回＝存檔批合併後；不寫回＝核心 PvP 的第一把槍要等商人批（第 2.1 節末）。
