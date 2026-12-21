<!-- batch: v2-item-executor-refactor -->
# 動工前核准：物品套用 executor 重構（`v8-arch-gyo2-item-executor-refactor`）

日期：2026-12-13。事前宣告：[item-executor-refactor-declaration.zh-Hant.md](item-executor-refactor-declaration.zh-Hant.md)（修訂 0）。分支 `claude/gyo2-item-executor-refactor-fe8030`（draft PR，base `gyo2`）。來源：#483 合併前核准頁第 5 節，你 2026-12-12 決定開這張卡（HANDOFF `v8-arch-gyo2-1212-483-merge-approval-3-5`）。

**請你核准的**（兩段式的第一段）：宣告全部（範圍、改法、分批、估時、停止條件、模型），以及 **Q1**。核准之前不寫程式。

## 1. 要做什麼（一段話）

例：同一步按 E 撿起 60 發釘子，20 發併進口袋的疊、40 發放進背包。現在「口袋那疊幾發」在這一步裡同時存在三處（樹、`StepChanges::counts`、`Stack`），撿起也不走「計畫 → 套用」。改完：`MoveItems` 這一步碰到的樹全收進一個 `ItemStep`（Unit of Work），**步內的樹是唯一來源**；撿起與搬／拆／丟產生同一種計畫、走同一條套用；步尾 `Commit` 拿樹和步首的樣子比對，一次發出所有指令。順帶做 #7、#9、#10、#13、#14、#15 六個小項，以及 #483 宣告第 10.4 節的兩件（帳本拆三個 Resource、`MoveItems` 的參數用 #506 的具名 struct 收成三組，16 → 7 個）。

## 2. Q1：#5「同一步撿起又丟下」要回什麼？

現況（宣告第 2 節，本機實測）：暫時拿掉 `MoveItems.cpp:139-143` 的擋法後，同一步撿起又丟下會成功，背包只在地上，不會再「同時在手上和地上」（#498 的效果）；但另一個人在背包裡翻出的件**不會被忘掉**。所以這道擋法現在唯一的作用，是讓 I4-search「容器被撿走時，別人翻出的件要忘掉」這條規則成立。你 2026-12-11 決定這條規則留著當遊戲規則（`-1211-kernel-sync-net-result` Q4＝A，理由：拿掉要重解 `Revealed`）。所以剩下的是「東西在玩家手上，卻回『搆不到』」。

| 選項 | 做法 | 代價 |
| --- | --- | --- |
| **A（推薦）** | 規則留著，搬進 `PlanMove`，回新的拒絕 `TakenThisStep`（`ItemRefusal` 第 12 個值） | wire 多一個值（Match 與 Client 本來就同版本）；`[pvp-i4s-drop-taken]` 的判定改（宣告第 7.2 節，附五點）；`--report`／protocol hash 會不會變未確認，B0 先量，變了再回報你 |
| B | 拿掉規則，同一步撿起又丟下照做 | 推翻你的 Q4＝A；`Revealed` 要另定；判定改得較多；+2～3 h |
| C | 不改理由，只把 `OutOfReach` 的說明改成包含這種情形 | 零變動；但對玩家說的仍是「搆不到」，#5 沒有解決 |

## 3. 數字

- 估時 19 h，超過 28.5 h 停下回報；單一問題超過 2 h 停。
- 模型／檔位：B0 Opus／low，B1 Opus／medium，B2～B5 Opus／high，B6 審查 Opus／high、收尾 medium。設計審查兩次 Opus／high。**純淨 Code Review 用 Opus／high**（Fable 停用；和實作者同模型，報告會寫明）。
- 行為不變：核心 PvP 一般輸出與 `--report` 每批逐位元組比對，有差就停。既有判定只預告改一個（Q1＝A 時）。
- 合併前：L1 三平台、Linux 主機完整突變重跑（開跑前找主會話排時段）。

## 4. 本卡自己判的（隨本份核准）

見宣告第 10.2 節九點。要點：`ItemStep` 是 `MoveItems` 裡的區域物件，不做 Kernel 機制；換彈停掉、`WeaponTaken` 等「這一筆做了什麼」的效果仍在當下做，不經比對；請求的生命週期不拆成獨立 System。

## 5. 轉給其他卡

I4-ui #474：#483 公開的 `ApplyToTree` 在本卡併進 `ItemStep::Apply`、不再公開；`CheckPlace`／`PlanMove`／`PlanPickup` 少了 `rules` 參數（宣告第 10.3 節）。
