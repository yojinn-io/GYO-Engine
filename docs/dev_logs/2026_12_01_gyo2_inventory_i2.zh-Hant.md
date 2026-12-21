<!-- batch: 2026_12_01_gyo2_inventory_i2 -->
# 2026-12-01 I2 訓練圖地上的武器與子彈、撿起（`v8-arch-gyo2-inventory-i2`）

Owner：任務卡（主會話開）。分支 `claude/gyo2-inventory-i2`（PR #401，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[inventory-i2-declaration.zh-Hant.md](../architecture/target/v2/inventory-i2-declaration.zh-Hant.md)（修訂 6）；統合宣告 S8 照它第 9.2 節改。

## 前提（使用者的決定，經主會話轉達）

1. 動工前核准：「核准」（HANDOFF `v8-arch-gyo2-inventory-i2-approved`，head `b72a1b9d`）。Q1 A、Q2 C、Q3 A、Q4 A、Q5 A（`-inventory-i2-q1`～`-q5`），第 9.4 節的卡片自判，第 9.2 節統合宣告 S8 的修改。
2. 開工條件：I1（#390）合併進 `gyo2`（merge `6edddf26`）。開工時 `git merge origin/gyo2`（`0180d99e`）。B1 已解除（`v8-arch-gyo2-i1-b-lifted`）。
3. 算力：Linux 主機這次不能用（使用者外出），建置、測試、A/B、突變都在 Mac（Intel，`test` preset）；gcc-14 與 Lavapipe 只由 L1 的 linux-x64 驗。所有命令都加了逾時（`run_to.py`：自己的 process group，逾時整組 kill），結束後確認沒有留下程序。

## 做了什麼

- **資料**：`items/*/item.json` version 2（必填 `ground`：地上的方塊與顏色）；`modes/sandbox.json` 開 `pickups`（`reach` 2.0）；`scenes/pvp_arena.json` 加擺放點 201～203（Nailer 12 發、重生 30 秒；釘子 60 發 ×2、重生 15 秒）。`scene-format.zh-Hant.md` 加 id 約定（擺放點從 201 起）。
- **交互骨架（Q2 C）**：`InteractionReach{metres}`（選填，沒帶用模式的預設 1.5 m）。`FindInteraction` 看全部碰撞體（`Colliders`）、射線長到最大的 reach、第一個碰到的要在它自己的距離內。門的 scene 資料加選填 `reach`（訓練圖不填）。
- **地上的物品**：`OnGround{position, yaw}`（權威 Mark、不回滾、公開複製）；`Walls` 加 `Without<OnGround>`（照 avian 的 `Sensor`：查詢看得到、移動自己濾掉）。
- **pickups 組**（`world/Pickups.hpp/.cpp`）：`PickupPoint{at, yaw, content, respawn}`、`PickupSlot`、`PickupRules`；`PoseGroundItems`（兩端，從 `OnGround` 推出碰撞體、姿勢、`Interactable`、`InteractionReach`）、`SpawnPickups`、`PickUpItems`（權威端）；`PlanPickup`（Match 與 Client 提示共用）、`ResolvePickupContent`。
- **共用驗法**：`PlanCarried` 的實例檢查抽成 `PlanInstance`／`FindItem`（擺放點與進場清單同一個函式；拒收理由字串不變）。
- **讀檔順序**：`LoadGameContent` 先讀武器與物品表，再讀 scene；`SceneReader` 多一個參數（遊戲內容表），擺放點在讀檔時就驗 `content.item`。
- **網路**：`ShowPlayers` 開打前也送地上的物品；地上那一疊的 `Stack` 給每個連線看（地上武器的 `Magazine` 不給看）。
- **Client**：`GroundView`（地上物品畫成色塊、`PromptPickups`：「[E] 拾う …」「持ちきれない …」）。
- **統合宣告**：S8、第 2.2 節 I2 那一列、第 5 節一條卡片自判照 I2 宣告第 9.2 節的 diff 改（修訂 12）。

## 和宣告不同的地方（實作時的判斷）

- **離線的物品（宣告第 4.8 節）不在 I2 做**：宣告寫「I1 沒處理的話 I2 第 1 步處理」；之後使用者定了由斷線保留座位那一批（#406）修（HANDOFF `v8-arch-gyo2-i1-gap1-deferred`，統合宣告修訂 11）。I2 一度寫了（`SeatPlayers` 發訊息、另一個 System 連物品一起刪），發現這個決定後拿掉，`SeatPlayers` 和 I1 相同。`[pu-leave-removes-items]` 與它的突變不做；守恆測試不玩「Client 離開」。
- **權威的兩個 System 標成「重跑時不跑」**：`SpawnPickups`、`PickUpItems` 在可回滾的 FixedUpdate 寫不回滾的判定資料（`Item`、`OnGround`、`ItemIn`、`PickupSlot`），權威模組的啟動檢查 AU-E6 擋下。兩者只在權威端跑（Match 不重跑、Client 不跑），所以用回滾 Module 既有的 `SkipDuringResimulation`（Client 已有前例 `ClientWorld.cpp` 的 `WriteStepInput`）。Engine 不改。
- **`PickupRefused` 不做**：宣告第 4.10 節「只有測試讀它就拿掉」；提示照 `PlanPickup` 算。
- **改名**：`PvpWorld.cpp` 匿名 namespace 的 `OnGround(...)`（身體是否站在地上）改名 `StandsOnGround`，和統合 S8 定的元件名 `OnGround` 撞名。
- **提示的名字**是物品的 `id`（`item.json` 沒有顯示名稱；顯示名稱是之後 UI 的事）。
- **`OnGround` 的權威登記放在核心最後**：放在 `ItemIn` 前面時，核心 PvP 每一幀的權威 digest 變了（`ItemIn` 的登記順序移動）；移到最後後逐位元組相同（下面的 A/B）。
- **突變**：宣告列的「第一個碰到的對象超過自己距離時往後找」沒有單行的寫法，沒登記；行為由 `[pu-reach-own]` 的「螢幕在前」一案守。宣告的「拿掉 `OnGround` 與插入 `ItemIn` 拆到兩步」登記成「撿起時不拿掉 `OnGround`」（同時在兩處）。

## 核心 PvP 不變的證明（宣告第 7.2 節）

- Mac（同一台機器、同一個 build 目錄），base＝`origin/gyo2`（含 I1，`2711c750`，和本分支的合併點只差文件），head＝`df96a5ae`。`gyo_object_fps_pvp_core_script --check` 兩邊都通過。
- **整份輸出 23175 行逐位元組相同**（含每一幀的權威 digest 行）；I1 的 `ab_res.py`：res／input／coverage 16869 行相同、子彈守恆 1960 行成立。證據：主 checkout `build/evidence/gyo2-inventory-i2/`（`ab-base.txt`、`ab-head2.txt`、`ab-diff2.txt`（空））。
- 第一次比（`OnGround` 登記在 `ItemIn` 前）res 行相同、digest 行不同：見上面「和宣告不同的地方」。

## 測試

- 新測試：world 15 案（`PickupTests.cpp`：地上物品的生成、撿起與換彈、距離與遮擋、Q2 C 的距離契約、不擋人與子彈、`PlanPickup`、同一步兩人、重生、讀檔、開打前看得到、網路上一次撿起、Local World、網路上 E 只作用一次、守恆），client 1 案（地上物品的畫面與提示）。
- 既有測試的改動都是介面或資料：`ParseScene` 多一個參數（門、靶子、scene 測試）、item.json 第 2 版（物品讀檔測試）；判定沒有改（宣告第 6.1 節）。
- Mac（`test` preset）：全部建置沒有編譯器警告（只有第三方 dxc 原本就有的 4 條 `ld` 重複程式庫提示）；`cpu|shader`（不含 gpu）**273/273 通過**（審查修正前）；審查修正後 object_fps_pvp 的 10 個 CTest 全過。守恆測試（1 個 Match＋2 個 Client、900 幀、固定種子）每一步檢查 (a)～(e)，(f) 在最後。
- 守恆在第一次跑時抓到差 1 發：是 I1 的既有規則「重生補滿彈匣、不扣口袋的子彈」，不是複製；測試把重生補進的發數算進「放出的」。

## 突變（D184）

- 選法：新登記的 `pu-` 18 個；find 落在本批改動行的既有突變 2 個（`pvp-interact-dead`、`pvp-show-no-placed`）；find 因本批改寫而過時、改 find 的 3 個（`pvp-interact-reach-ignored` 改在 Match 傳進的預設距離上乘 10（距離的比較搬到每個目標之後，原寫法變成等價）、`pvp-interact-through-walls`、`pvp-scene-not-read`；expect 不改）；殺它的測試案例本批改過（`ParseScene` 的參數、item.json 版本）且所在檔案也改過的 28 個（門、靶子、item 讀檔、Client 的門提示一帶）。共 51 個。
- 結果（Mac，`run_mutations.py --only`）：第一次 48/51 killed；3 個 `wrong_failure`（`pu-merge-no-cap`、`pu-respawn-while-there`、`pu-ground-stack-private`）——都是測試有失敗，但失敗在沒有標籤的 `REQUIRE`（或測試用了已不在地上的物品而崩潰）。照「改測試讓突變被正確的判定抓到」補標籤（不改 expect）：三處 `REQUIRE` 加訊息、重生測試開頭先確認擺放點持有它的物品、`TopOf` 先 `REQUIRE` 物品在地上（避免崩潰）。重跑 3/3 killed。合計 **51/51 killed**。證據：`mutations.log`、`mutations-retag.log`、`mutations-retag2.log`。

- 審查修正後，find 或殺它的測試又改到的 20 個（全部 `pu-` 18 個＋`pvp-interact-reach-ignored`、`pvp-interact-through-walls`）重跑：**20/20 killed**（`mutations-2.log`）。

## 審查

- 設計審查（Opus／high，`general-purpose`，只經 git 讀範圍 `dfda7765..df96a5ae`）：blocker 1（`[pu-input-replay]` 不會失敗）、should 5、nit 11；撿起的邏輯沒有找到錯。證據 `build/evidence/gyo2-inventory-i2/review-design-opus.md`。
- 純粹 Code Review（Fable／high，`pure-code-reviewer`，只給 git 範圍）：沒有確定的 bug；高 2、中 4、低 9。證據 `review-pure-fable.md`。
- 處理（逐條在宣告第 11.2 節）：重送測試改成門＋net 的重送計數；Local World 測試；守恆加 (d)、亂數只用引擎輸出；`Walls` 改濾中性的 `Sensor` 標記、撿起的同一批拿掉推導元件、姿勢每步對照；scene reader 收 `ItemTables`；擺放點的顯式 0 也擋；`HeldEntries` 合一；`fits` 只算焦點；`defaultReach`；AU-E6 寫進註解、拿掉多餘的條件；client 測試加姿勢；統合宣告 I2 那一列更新。修正後核心 PvP 腳本的整份輸出仍和 base 逐位元組相同（`ab-diff3.txt` 空）。
- 留給後續（交主會話）：物品的顯示名稱與提示文字資料化；`PlannedItem` 與 `ItemInstance` 合併；Engine 的 `Vec3` 相等、雜湊、codec 輔助。
