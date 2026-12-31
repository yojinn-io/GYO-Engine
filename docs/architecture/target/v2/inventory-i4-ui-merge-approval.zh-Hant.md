<!-- batch: old-architecture-target-v2 -->
# 合併前核准：背包畫面（`v8-arch-gyo2-inventory-i4-ui`）

日期：2026-12-16。

- 分支：`claude/gyo2-inventory-i4-ui-c8c61e`（draft PR #474，base `gyo2`，已 merge 跟上 gyo2）。
- 事前宣告：[inventory-i4-ui-declaration.zh-Hant.md](inventory-i4-ui-declaration.zh-Hant.md)（修訂 12 核准，Q1～Q4 定案）。
- 經過與證據：[dev_log](../../../dev_logs/2026_12_13_gyo2_inventory_i4_ui.zh-Hant.md)。

**狀態：無待使用者項。** 使用者 2026-12-17 核准第 3～5 節（兩段式的第二段），原話：「#474 背包 I4-ui 的合併前核准，OK全部核准」（主會話轉達；HANDOFF `v8-arch-gyo2-1217-approve-474`，gyo2 `8e6946bed`）。核准的範圍：

- 第 3 節：和宣告不同的地方（含第 13 條，屍體欄沒有欄頭）。
- 第 4 節：改判定，含不在宣告第 6 節範圍內的 `[pvp-pause-tab]`。
- 第 5 節：沒做、交出去的事，以及待開卡清單。

合併由主會話照常設授權做。

## 1. 判定的結果

| 項目 | 結果 | 證據 |
|---|---|---|
| 本機測試（macOS x86_64，`test` preset） | 審查修正後（`71161cbc9`）：logic 134／134、world 325／325（1 skip）、client 233／233；之後補的 Solo 案例單獨跑也通過 | dev_log「驗證（審查修正後）」 |
| 核心 PvP 改前改後（宣告第 6 節） | Match 的 digest 和 `res`、`coverage`、`own`、`land`、`fall`、`lone`、`local`、`input` 都逐行相同。不同的只有 Client World 的 digest（Q4：Client 不再有 `Revealed`）。協議 hash `9b164f167dd51f9c` → `047ba0d6ec420899`，登記少了 `c Revealed v1` | 主 checkout `build/evidence/v8-arch-gyo2-inventory-i4-ui/ab/core_ab.md` |
| 相關突變（D184，本機） | 第一段 34／34 → 第二段 54／54 → 審查修正後 61／61 killed | dev_log 各段「驗證」 |
| 完整突變重跑（Linux 主機，`06053ecf2`） | 504 條：killed 503、survived 0、no_case 1。no_case 是 `pvp-focus-loss-kept`（第一段改了案例名，突變沒跟著改），改指新案例名後本機單跑 killed | 主 checkout `build/evidence/i4u-06053ecf2/`；dev_log「驗證（L1 與完整突變）」 |
| L1 三平台 | 第一段（run 49121769465）三平台通過。審查修正後兩次被 linux-x64 的警告門檻擋下（gcc-14 `-Wmissing-field-initializers`，測試都通過），修正後 run 49745062582（`06053ecf2`）三平台與 CI gate 通過；跟上 #504 之後 run 49875859387（`47063f40c`）、跟上 #512 之後 run 49921447057（`49043f1dd`）、跟上 #524・#520 之後 run 49954684925（`2fe0b3da9`）、跟上 #522・#523 之後 run 49966948597（`6f2fc058d`）三平台與 CI gate 通過 | GitHub Actions；dev_log「驗證（L1 與完整突變）」 |
| 跟上 gyo2（#521 滑鼠靈敏度 `151e7ac3b`、#504 翻找認屍體 `db6b179f2`） | 衝突已解（mutations.json；#521 的靈敏度案例改用點擊取指標；屍體改用 #504 的 `CorpsesOf`／`ApplyCorpses`）。翻找欄接上屍體（`f7d088611`）。本機 logic 135／135、world 334／334（1 skip）、client 238／238；相關突變 33／33、30／30 killed | dev_log「跟上 gyo2」兩節 |
| 跟上 gyo2（#512 物品套用 executor 重構 `8e5be71cf`） | 沒有文字衝突；`CarriedPlacer::PlaceIn` 照 #512 的 `CheckPlace` 新簽名改。#512 沒有留下 `TakenThisStep`，原本要加的 `refusal.item.taken_this_step` 不做。本機 logic 135／135、world 339／339（1 skip）、client 238／238；相關突變（12-17 的三種）71／71 killed | dev_log「跟上 gyo2：#512」節 |
| 跟上 gyo2（#524 picking P5・P6、#520 開始 → 載入畫面，`ea13b23ac`） | 沒有文字衝突。補修 #512 合併後 `find` 對不到的兩條突變（`pvp-stash-placer-drops-contents`、`pvp-i4u-stash-slot`）。本機 logic 135／135、world 339／339（1 skip）、client 248／248；相關突變（12-17 的三種）25／25 killed | dev_log「合併前核准與跟上 gyo2：#524、#520」節 |
| 跟上 gyo2（#522 AB-items、#523 loader 引用宣告，`47835298b`） | 沒有文字衝突。本機 logic 135／135、world 339／339（1 skip）、client 248／248；本層三種突變都是 0 條，不跑 | dev_log「跟上 gyo2：#522、#523」節 |
| 設計審查（Opus／high） | 1 個 blocker（拖曳後放回原來的元素，物品會被丟掉），已修；S1～S3、S5 的後半與 nit 1～3 也修了 | dev_log「第 7 步 審查與修正」 |
| 純淨 Code Review（Opus 5.5／high，`pure-code-reviewer`，只給 git 範圍） | 沒有 blocker。照改 S1、S2、S3、S5、S6、N3、N7；S7 查過不成立；其餘列為後續。遊戲層 UI，照主會話指定用 Opus，和實作同模型 | 同上 |

## 2. 做了什麼（摘要）

- Tab 開關背包，三欄：自己、身上的容器、正在翻的或倉庫。
- 拖放：
  - 放到格＝`Move`；Shift 拖＝數量框，確定後送 `Split`；放到頁外＝`Drop`。
  - 不預測：等權威的結果，等的期間件留在原格並標成等待。
- tooltip：照真實時間計時、會翻邊；設定放在 `ui/inventory.json`。
- 翻找欄：跟著 `Searching.holder` 開關。Match 只畫收到的件；Solo 用 `Revealed` 過濾。
- 倉庫頁換成同一個畫面、同一套拖放（Q2＝A）。
- Q4：不再複製 `Revealed`。

## 3. 和宣告不同的地方

| # | 宣告 | 實際 | 理由 |
|---|---|---|---|
| 1 | 測試全部放新檔 | headless 的頁面測試放 `ClientTests.cpp` | harness 在那裡 |
| 2 | 4.6「不讀 `Revealed`」 | Solo 用 `Revealed` 過濾 | Solo World 是權威，整棵樹都在 |
| 3 | 4.3「三欄以外」丟 | 放到**頁外**才丟；在頁上（標題、欄與欄之間、放回原處）什麼都不做 | 設計審查 S1。第二段曾寫成「所有清單外」，審查指出放在標題上也會丟 |
| 4 | — | 放開的位置讀 `PointerReleased`，不讀 `Dropped` | 設計審查 B1：picking 不對被拖的元素本身發 `Dropped`。這一點和 Bevy 不同，已交主會話 |
| 5 | — | 拖曳中按 Esc 只結束拖曳；關頁的判斷排在 picking 事件之前 | 設計審查 nit 1；按 Esc 的那一幀 picking 會自己取消拖曳 |
| 6 | — | `pvp_game.json` 升到 v5 | `pickable` 要 v5 |
| 7 | — | 數量框的 slider 用 0～1 再換算 | gyo.ui 的 slider 範圍寫死在文件裡 |
| 8 | 4.5 tooltip 名字與說明分開 | 合成一個 text | 字色與色塊等「gyo.ui 執行期顏色」卡（#518） |
| 9 | 4.5 色塊 | 沒畫 | 使用者決定 A（HANDOFF `v8-arch-gyo2-1213-ui-runtime-color-a`） |
| 10 | 4.7 倉庫頁 | 關頁只有 Esc；倉庫 → 身上只有「放到指定格」；沒有數量框；格的拒絕用 `refusal.item.*`，存檔自己的拒絕照舊寫死 | dev_log 偏離第 13 條與「第 7 步」 |
| 11 | — | `GameOrigin` 搬到 `client/GameOrigin.hpp` | 倉庫頁直接讀，不再複製一份（純淨審查 S2） |
| 12 | — | `CanvasPoint` 在遊戲裡換算座標 | world_ui 還沒提供；已交主會話（設計審查 S4） |
| 13 | 第 37、187 行：右欄是正在搜的屍體 | 屍體的欄沒有欄頭，只列它的格（`CorpseSlots`）與翻出的件 | 屍體不是 item，沒有現成的名字。欄頭要寫什麼（死者的名字或固定字「死体」）和 #504 的後續 T2（屍體焦點卡的資訊行）是同一個選擇，等使用者在 T2 定 |

## 4. 改判定（五點的檢證在 dev_log）

- **`[pvp-pause-tab]`（宣告第 6 節沒列，請確認）**
  - 改了什麼：暫停案例的最後一段，從「Tab 交出指標 → 暫停」改成「Tab 開背包、再按 Tab 關」。
  - 為什麼：Q3／宣告第 4.1 節「Tab 不再放開游標」的直接後果。
  - 「交出指標就暫停」這個性質，由失焦（`[pvp-pause-focus]`）與 Esc 的案例繼續守。
- 倉庫頁的測試：從按鈕改成拖放（宣告第 6 節有列）。
- `[pvp-i4u-drop]`：放到標題改成「不動」，「丟」改成放到頁外（第 3 節第 3 列）。
- 倉庫頁的結果文字改用格的標籤與 `refusal.item.*`；`StashTests` 的「放進自己」從 `NoSuchSlot` 改成 `Cycle`。
- 退役的突變：
  - `pvp-pause-tab-ignored`
  - `i4q-revealed-item-first`
  - `pvp-stash-pick-ignored`

## 5. 沒做、交出去的事

### 交主會話（已登記進批次表〈後續小事〉，gyo2 `337f0a491`）

- picking 的 `IsDragPair` 不對被拖的元素本身發 drop 事件，和 Bevy 不同。
- `CanvasPoint` 應由 world_ui 提供。
- 按 Esc 的那一幀，picking 會自己取消拖曳。

### 觸發後由本線處理

- 色塊：等「gyo.ui 執行期顏色」卡（#518）合併後接上。已由主會話登記進 gyo2 的〈後續小事〉（`25265bd11`），觸發條件是那張卡合併。
- ~~#512 合併後：`CarriedPlacer::PlaceIn` 的 `CheckPlace` 呼叫跟著改，並加 `refusal.item.taken_this_step`~~：#512 已併進本線（`8e5be71cf`），呼叫已照新簽名改；#512 沒有留下 `TakenThisStep`，那個拒絕不加（dev_log「跟上 gyo2：#512」節）。

### 待開卡清單（審查列為後續的）

| # | 內容 | 出處 |
|---|---|---|
| 1 | 第三欄的名字（`searched`、`inv_search`）在倉庫頁被拿來放倉庫：改成中性的名字；只有背包頁用的 search binding 拆出去 | 純淨審查 S4 |
| 2 | 通用的 UI 機制寫在遊戲層：tooltip 計時、picking 目標 → 清單列的反查 | 純淨審查 S8 |
| 3 | 成本：`PlaceOf`／`RowsOf` 每幀重算各欄的列；每份 snapshot 都建背包樹，頁沒開也一樣 | 純淨審查 N1、N2 |
| 4 | 小整理：<br>• `Takeable` 用 variant，改成 `Result`<br>• `slotOf` 的兩段迴圈合併<br>• binding 名字集中成常數<br>• `slot.` 前綴的攔截會遮住以 `slot.` 開頭的其他行 | 純淨審查 N5、N6、N10、N8 |
| 5 | 倉庫頁：存檔被外部改過時，路徑可能指到別的件 → 核對件是否相同；存檔自己的拒絕文字（`NoEntry` 等）改走 UiLines | 純淨審查 N9、設計審查 nit 4 |
| 6 | `pauseAsked` 的 `before && !Captured()` 還該不該存在（Tab 不再交出指標後，沒有測試殺得了它） | 設計審查 nit 5、dev_log 偏離第 4 條 |
| 7 | 送出請求到標成「等結果」之間有 1～2 幀空檔，可以重複拖同一件（最後由權威判） | 設計審查 nit 6 |

`swatch` 還沒用到（純淨審查 N4），等色塊的卡一起處理，不另開卡。

## 6. 合併前還要做的

- ~~L1 三平台（審查修正後）~~：已完成，見第 1 節。
- ~~完整突變重跑~~：已完成，見第 1 節。開跑前確認了沒有 seed 在跑、CPU 合計 4＋4 ≤ 16。
- ~~跟上 #504 之後的 L1 三平台~~：run 49875859387（`47063f40c`）通過，見第 1 節。
- ~~跟上 #512 之後的 L1 三平台~~：run 49921447057（`49043f1dd`）通過，見第 1 節。
- ~~跟上 #524、#520 之後的 L1 三平台~~：run 49954684925（`2fe0b3da9`）通過。
- ~~跟上 #522、#523 之後的 L1 三平台~~：run 49966948597（`6f2fc058d`）通過。之後 gyo2 的 #525 只改 Engine 的渲染，merge-tree 乾淨，不再合併（dev_log 同節）。
