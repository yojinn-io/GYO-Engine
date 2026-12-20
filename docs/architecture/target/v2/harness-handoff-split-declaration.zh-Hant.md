<!-- batch: v8-arch-gyo2-harness-handoff-split -->
# 事前宣告：HANDOFF 拆開（`harness-handoff-split`，2026-12-20）

批次代號：`v8-arch-gyo2-harness-handoff-split`。規格：`harness-adjustment-proposal.zh-Hant.md`（以下稱「方案」）第 2 節表 `harness-handoff-split` 列、第 3 節 `v2/README.md:6` 列、第 4 節 D1、10.9「決定列不進冷庫」。
**核准**（主會話 12-20）：照宣告做；不和 `cold-store` 綁在一起、本批在 `process-doc` 之前合併、封存檔標 `<!-- spec -->` 都同意。時段：本卡開始動 HANDOFF 時傳訊息給主會話，主會話停止合併所有會動到 HANDOFF 的 PR，直到本卡回報「時段結束」；時段內的工作 ≤1 h。
基準：origin/master `d7c0a3238`。不依賴 #548（本批不碰 `build/ci/`）。

## 1. 開卡 brief 的固定項

| 項 | 內容 |
|---|---|
| 身分與回報 | 任務卡「harness 調整」（本卡）；回報主會話 `local_cb825af5-cff5-45d9-9c01-e92ad7a9e912`。卡片與文件正體中文；commit／PR 日語 |
| 合併與分支 | **不是規則類**：只動 `docs/architecture/target/v2/HANDOFF.md`、新加封存檔、`v2/README.md`，都不在方案第 5 節的路徑清單裡。照常設授權（方案第 6 節 U1），由主會話在四條件成立時合併、事後通知。分支從最新的 origin/master 開；不 rebase、不 force push |
| 模型／檔位 | 實作 Opus／medium（`git mv` 與複製現況是 low 的定型作業）；審查者＝主會話（HANDOFF 的寫入者）讀 diff；沒有敵對式檢查（不是規則類） |
| 時段 | **和主會話約時段**：主會話在約好的時段內不寫 HANDOFF。本卡在時段開始時從最新的 origin/master 開分支、做完、推上去；主會話核對後合併，時段結束 |
| 時間盒 | **不填**（實作批） |
| 估時 | 2～3 h（方案第 2 節）；其中時段內的部分 ≤1 h（拆開、新入口、README），其餘（查證、dev_log）可在時段外做 |
| 停止條件 | (1) 約好的時段內主會話仍有寫入、或 merge 有衝突 → 停，重約時段（方案第 2 節）；(2) 「現況」超過 40 行 → 不自己刪，交主會話（現況由主會話寫）；(3) 發現程式或工具用行號、錨點讀 HANDOFF 的「決定」「經過」（不只是路徑）→ 停，交主會話 |
| 驗證 | dev_log 同一變更；本機檢查的文件段在本批 head 上不報 HANDOFF 的現況；提示 hook 的 `session-start` 在新的 HANDOFF 上讀得到「現況」；L1：只改文件，`ci_scope` 判成只改文件 |
| 突變 | 不跑：只改文件 |
| 〈後續小事〉裡等這張卡的列 | 搜 `handoff-split`、`HANDOFF 拆`：無 |
| 不碰 | 決定列的內容（不改寫、不遷移）；`build/ci/`；冷庫（`harness-cold-store`）；流程文件（`process-doc`） |

## 2. 做法（D1）

1. `git mv docs/architecture/target/v2/HANDOFF.md docs/architecture/target/v2/handoff-2026-11-14_<封存日>.zh-Hant.md`。
   - 封存檔第一行加 `<!-- spec -->`，第二行起是檔頭「封存，不再追加。2026-11-14～<封存日> 的現況、決定、經過、下一步；之後的決定在 `HANDOFF.md`」，再接原內容，原內容不改。
   - **為什麼是 `spec` 而不是批次標記**：本機檢查的文件段要求 v2 底下新加的 md 第一行有標記（`marker_pattern`）。若標成本批的代號，`harness-cold-store` 在本卡做完時會把它搬進冷庫，而 10.9 定了決定列不進冷庫（程式與工具裡 180 處引用決定 id）。`spec` 標記讓它留在熱庫。
2. 新的 `HANDOFF.md`（入口）：
   - 檔頭幾行：這份是什麼；封存日以前的決定在封存檔；找某個決定 id 用 `git grep -- '<id>' docs/architecture/target/v2/`（兩份都搜到）；合併列只寫一行（merge commit、核准頁連結、四條件的結論、規則對照），寫法見流程文件（`process-doc` 落地後的 `card-flow.zh-Hant.md`；落地前照 `-1216-merge-when-done`）。
   - `## 現況`：拆開那一刻的現況原樣搬過來（覆寫用，≤40 行）。
   - `## 決定（使用者）`：表頭照舊，加一列本批的決定 `v8-arch-gyo2-1220-handoff-split`（封存檔名、封存日、決定 id 怎麼找）。
   - 「經過」「下一步」兩節拿掉（D1）。之後的經過寫在 dev_log 與合併列，不再寫進 HANDOFF。
3. `v2/README.md:6`：「先讀 HANDOFF.md（現況、使用者的決定、經過、下一步）」→「先讀 HANDOFF.md（現況與封存日之後的決定）；封存日以前的決定在 `handoff-2026-11-14_<封存日>.zh-Hant.md`」。

**路徑不變**：`HANDOFF.md` 的路徑不變，所以 `build/ci/local/hint_hook.json`、`local_check.json` 與 106 份連到這份 `HANDOFF.md` 的文件都不必改。指向某個決定 id 的引用（文件裡的「HANDOFF `-1216-merge-when-done`」、突變清單 `guards` 裡的「HANDOFF v8-arch-gyo2-…」）不改寫，用上面的 `git grep` 找。`HANDOFF.md#…` 形式的錨點連結只出現在 `plans/` 與 2026-10 的 dev_log（舊線各自的 HANDOFF，不是這一份），不受影響（`d7c0a3238` 上查過，動工時再查一次）。

## 3. 和方案的差別（本卡判，主會話可推翻）

- **不和 `harness-cold-store` 綁在同一時段**（方案 10.5 第 2 點、10.9「時機」）。當時綁在一起的理由是「兩者都動 HANDOFF 與 v2 資料夾，分開做會衝突兩次」。10.9 B5 定了決定列不進冷庫之後，`cold-store` 不再搬 HANDOFF 的內容，每次搬冷庫只在 HANDOFF 加一列合併列；一次性搬家動的是已結束批次的文件，不是 HANDOFF 與 `v2/README.md`。重疊只剩 `v2/README.md` 的連結（README 列的多半是規格文件，不搬）。本批先做，`cold-store` 照自己的排程。
- **合併的先後**：本批在 `process-doc` 之前合併。`process-doc` 的流程文件要寫新的 HANDOFF 形狀（合併列一行、沒有「經過」），並在同一個 PR 把 `documents.blocking` 改成 true（方案 10.5 第 3 點：三批都合併後才擋）。本批的入口先寫「流程文件落地前照 `-1216-merge-when-done`」，`process-doc` 落地時改成連結。

## 4. 完成條件

- 封存檔與原 `HANDOFF.md` 在本批 base 上的內容逐位元組相同（除了加的前兩行）；用 `git show <base>:…HANDOFF.md` 與封存檔去掉前兩行比對，貼結果。
- 新 `HANDOFF.md` 的「現況」與拆開前一字不差、≤40 行；「經過」「下一步」不存在。
- 在本批 head 上：`local_check.py` 的文件段不報 HANDOFF 與新加檔的標記；`hint_hook.py session-start` 注入的「現況」和新檔一致。
- `git grep -- '-1216-merge-when-done' docs/architecture/target/v2/` 找得到封存檔裡的那一列（抽三個決定 id 做同樣的確認）。
- dev_log `docs/dev_logs/2026_12_xx_gyo2_harness_handoff_split.zh-Hant.md`，第一行是批次標記。
