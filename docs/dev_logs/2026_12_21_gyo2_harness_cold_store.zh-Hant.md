<!-- batch: v8-arch-gyo2-harness-cold-store -->
# 2026-12-21 harness 調整：冷庫（`v8-arch-gyo2-harness-cold-store`）

宣告：`docs/architecture/target/v2/harness-cold-store-declaration.zh-Hant.md`（主會話 12-21 核准；使用者原話「兩份都照你的判斷回覆，讓它們開工」；Q1 A、Q2 A＋補突變、Q3 同意、Q4 錯誤；追加「HEAD 在 origin/master 上」與「進行中的卡引用」的判法）。規則類。實作者：本卡 Opus／high。基準 master `d2b03cb9d`。

## 做了什麼

- `tools/cold_store.py move <批次代號>...`：從 `HEAD` 讀第一行（`git grep … HEAD`），第一行完全是 `<!-- batch: <代號> -->` 的 md 才搬；`git rm`（不加 `-f`）出工作樹，在 `docs/cold-index.tsv`（`batch	path	commit`，tab 分隔，第一行欄名）追加列，兩者只暫存。拒絕（結束碼 1、什麼都不動）：任一代號 0 份、`HEAD` 不在 `origin/master` 上、索引有未提交的改動、代號或路徑含 tab／換行；標記檔有未提交的改動由 `git rm` 本身拒絕。
- `tools/cold_lookup.py <代號或原路徑> [--page N] [--lines L]`：兩種查法都取最後一列並列出較早的 commit；每份前面 `# <代號> <路徑> @ <commit 12 字>`，每頁結尾 `page N/M`，預設 200 行。`--check <路徑>...` 印出既不是 tracked 的檔或資料夾、也不在索引裡的路徑（`known()`，dead-refs 用；索引只讀一次）。
- `tools/merge_step.py`：拿掉「落地前跳過」，工具不存在＝錯誤（Q2）；`cold-store` 收多個代號原樣轉給 `move`；docstring 改成「不 commit」。
- card-flow :22、:177 改成現況；dead-refs 宣告 :42 補一行指向 `--check`。
- 實作時的修訂（宣告 §2.1 已寫）：`move` 收多個代號（一次性搬家只能一次做完）；代號的字元限制改成「索引放不下的字元」（字元限制是誤用的守衛，0 份已擋下對不到標記的代號）；「標記檔有未提交改動」改由 `git rm` 拒絕（另寫一次是重複，條款突變存活證明了這點）。
- 審查後（核准頁第 3 節）：標記改從 `HEAD` 讀；拿掉 `move` 開頭的索引格式檢查（防手改的守衛）；索引只在 `\n` 切行；`known()` 只認 tracked 與索引；代號查詢也列較早的 commit。

## 驗收（宣告 §5）

1. `tests/common/ci/test_cold_store.py` 的 `LookupTests`（`git grep`、`rglob`、有 `rg` 時跑 `rg`）；另在 master `d2b03cb9d` 的一次性 clone 上搬 `v8-arch-gyo2-harness-hooks`（3 份）：獨有字串「修訂 1（12-20，主會話核准後、實作中）」用 `rg`（Grep 工具同一個實作；本會話沒有 Grep 工具，用 Bash 的 `rg`）、`git grep`、`grep -r` 都 0 命中；`rg --files`、`find -name` 找檔名 0 命中；`rg` 找檔名字串命中 8 份，其中 1 份是索引，其餘 7 份是原本就有的引用（`local_check.json` 等，參照不改寫）。讀法照宣告 Q3（主會話同意：字面修正回方案原意，不是放寬）。
2. `MoveTests`：標記檔離開工作樹、索引列、`git show <commit>:<路徑>` 與移除前位元組相同；`<!-- spec -->` 與別的代號留下；0 份、未提交改動（工作樹與暫存區）、索引的未提交改動、`HEAD` 不在 `origin/master` 上、tab，全都什麼都沒動且結束碼 1。
3. `KnownTests`：搬走的舊路徑與工作樹的路徑不報，兩邊都沒有的報出、結束碼 1；未追蹤的本機檔與跳出 repo 的路徑不算有效。
4. `tests/common/ci/test_local_check.py` 的 `DocumentTests`：HANDOFF〈現況〉40 行不報、41 行報（判定 `local_check.py:247-250` 本來就在；文件段在每個 tree 都跑，只改文件的 tree 也一樣）。

反例先失敗：工具不存在時整個測試模組 import 失敗（12-21 實跑）；各條反例由條款突變逐條證明會失敗（下節）。

## 突變

- 條款突變 `tests/common/ci/cold_store_mutations.json`，Mac 上跑（只跑 Python，不建置）：第一輪 12/13 → 第二輪 14/14 → 審查處置後第三輪 19/19 → 敵對式檢查處置後第四輪 **25/25 killed**（主 checkout `build/evidence/v8-arch-gyo2-harness-cold-store/mutations-run4.txt`）。
  - 第一輪存活 `cs-uncommitted-moved`（把狀態檢查整個關掉）：`git rm` 本身就拒絕有改動的檔，狀態檢查對標記檔是重複的。處置：拿掉重複，狀態檢查只看索引；突變改成「`git rm` 加 `-f`」，killed。
- 退役 `harness_hooks_mutations.json` 的 `ps-cold-store-missing-fails`（守「落地前跳過」，該行為已拿掉）；新行為由 `cs-merge-step-skips-missing-store` 守（主會話 Q2 的要求）。
- card-flow 4.3 的另兩種：(1) 改動行上的既有突變只有上面退役的那條（`merge_step.py` 其他行沒動；`local_check.py` 沒改）；(3) 除了上面退役的那條（殺它的 `test_a_missing_cold_store_is_skipped` 已改寫）以外，殺既有突變的測試 case 本批沒有改（`test_merge_step.py` 只改 `ColdStoreTests`、`test_local_check.py` 只加 case）。改動行的自動產生工具（`harness-mutation-select`）還沒落地，未跑。

## 改判定的檢證（`merge_step cold-store`，navigator 検証者的五點）

1. **守的性質**：合併步驟第 12 步不會在冷庫沒做事時回報成功。
2. **放寬的面**：無。
3. **收緊的面**：`tools/cold_store.py` 不存在時，原本印「跳過」回 0，現在回 1（`test_a_missing_cold_store_is_an_error`）；另補「工具回非 0 時 merge_step 回 1」的測試（`test_a_failing_cold_store_is_an_error`，原本只有成功路徑的測試）。
4. **放寬的性質由誰繼續守**：不適用（沒有放寬）。被刪的測試 `test_a_missing_cold_store_is_skipped` 守的是落地前的過渡行為，工具已落地，不再有要守的性質。
5. **證據**：本 dev_log 的突變節；`tests/common/ci/test_merge_step.py` `ColdStoreTests`。

## 改判定的檢證（`local_check.json` 的 `marker_pattern`，敵對式檢查 #3）

1. **守的性質**：本機檢查的文件段放行的批次標記，冷庫一定讀得到（兩邊同一個判準）。
2. **放寬的面**：無。
3. **收緊的面**：第一行是 `<!-- batch: x -->` 後面接其他文字（例：`<!-- batch: x --> more`）的新檔，原本放行，現在報出來。結尾只有空白的照樣放行，冷庫也改成會搬。
4. **放寬的性質由誰繼續守**：不適用。
5. **證據**：`test_local_check.py` `DocumentTests.test_findings_are_reported`（`trailing.md` 放行、`extra.md` 報出）；突變 `cs-marker-pattern-unanchored`；`git grep` 全 repo 現有的標記行都符合新的 pattern（12-21 實跑 0 份不符）。

## 一次性搬家的名單草稿（宣告 §2.5）

- 主 checkout 的 `build/evidence/` 寫入被 hook 擋下（Write 工具：不從本會話寫其他工作樹的檔），停下問主會話；使用者定（主會話轉，原話「維持原規則，合併前由你把證據複製到主 checkout」）：證據的位置照原規則是主 checkout `build/evidence/v8-arch-gyo2-harness-cold-store/`；卡片寫在自己工作樹的同名目錄（`.gitignore:13` `/build/*`，不進 commit），合併前由主會話複製過去。檔案：`migration_draft.py`、`migrate.py`、`migration-draft.tsv`、`migration-unsure.txt`、`migration-followup-keep.txt`、`migration-summary.txt`、`open-prs-2026-12-21T0354Z.json`、`trial-*.txt`、`mutations-run2.txt`、`mutations-run3.txt`。擋下之前，已用 Bash 在主 checkout 的同一個目錄寫了 `cold-demo.txt`（留著）。
- 圖書管理員的定案名單（主 checkout `build/evidence/v8-docs-cold-migration/migration-final.tsv`，移 950、留 312）：`migrate.py` 不用改就能直接讀（含代號欄）。一次性 clone 上試走：補標記 949 份（712 個代號；1 份已有相同標記），`move` 一次搬 950 份，和名單完全一致、代號全部對得上（`trial-final-move.txt`）。
- 結果與試走：見宣告 §2.5〈結果〉。**拿不準 62 > 20，停止條件觸發**，交圖書管理員與主會話。

## L1

- 第 1 輪 run 50732477196（head `e4c0e3c36`）：linux-x64、macos-arm64 綠；windows-x64 失敗 1 條 `build.ci.cold_store`（`test_marked_documents_leave_the_tree_and_are_indexed_at_the_commit_before_removal`：工作樹的位元組是 `\r\n`，`git show` 是 `\n`）。
  - 原因在測試，不在工具：fixture 用 Python 文字模式寫檔，Windows 寫成 CRLF；runner 的 git 開著 `core.autocrlf`，commit 時轉成 LF。工具讀的是 commit 的內容，這是對的。
  - 重現（Mac）：全域設定 `core.autocrlf=true`，舊測試的寫檔換成 CRLF → 失敗；新測試 → 通過（`build/evidence/v8-arch-gyo2-harness-cold-store/crlf-repro.txt`）。
  - 修：fixture 的 repo 設 `core.autocrlf false`，寫檔固定 `\n`。分類：平台其他（card-flow 第 7 節）。

## 審查與檢證

設計審查、純淨 Code Review、檢證者、問「合併」前的敵對式檢查（都是 Opus／high）的處置在核准頁 `harness-cold-store-merge-approval.zh-Hant.md` 第 3 節（逐條附處置與理由）；檢證者五點全部成立。

## 後續

- 一次性搬家的執行：圖書管理員定案名單後，主會話排時間（`migrate.py mark` → commit／合併 → `migrate.py move` → commit／合併）。
