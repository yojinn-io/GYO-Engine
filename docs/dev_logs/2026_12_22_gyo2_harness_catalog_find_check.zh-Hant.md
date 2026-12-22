<!-- batch: v8-arch-gyo2-harness-catalog-find-check -->
# 2026-12-22 harness：突變清單的 `find` 在 HEAD 剛好一次的檢查（`v8-arch-gyo2-harness-catalog-find-check`）

宣告：`docs/architecture/target/v2/harness-catalog-find-check-declaration.zh-Hant.md`（使用者 12-22 核准動工，Q1-B、Q2-A；同日定 Q3-C、撤回 Q1-B；修訂見宣告第 18 節）。規則類。實作者：本卡 Opus／high。

證據目錄：主 checkout `build/evidence/v8-arch-gyo2-harness-catalog-find-check/`（工作樹會話寫不了主 checkout 的路徑，用 shell 寫）。

## 實作

- **檢查 `tests/common/mutation/catalog_finds.py`**（新）：讀 HEAD 的 blob（`rev-parse`、`ls-tree -r -z`、`catalogs.blobs_at` 讀清單、`catalogs.blobs_at` 讀被引用的檔，共 4 個 git 程序），每條條目照 runner 呼叫 `find_replace.mutate()`。不通過的種類：`find` 不是一次（寫出次數）、檔不在 HEAD、檔不是 UTF-8、缺 `file`／`find`／`replace`、清單不是 JSON。全部列完，依清單、id 排序；最後一行印 HEAD 的 sha 與統計。
- **CTest `mutation.catalogs_at_head`**（`tests/common/mutation/CMakeLists.txt`，`cpu`、TIMEOUT 120）。腳本不叫 `test_*.py`，`unittest discover` 不會收進去。
- **單元測試 `test_catalog_finds.py`**（17 條；CTest `mutation.catalog_finds`）：合成資料與暫存 git repo，不讀 repo 真的清單。
- **Q1-B `build/ci/common/ci_scope.py`**：`is_documentation` 對清單回 false；清單的判定用路徑載入 `tests/common/mutation/catalogs.py` 的 `is_catalog`（宣告 10.2 的 A）。`test_ci_scope.py` 加 3 個分類案例與 1 條 docs-increment 的測試。
- **Q2-A `tests/common/authority_scan/`**：`mutations.json` 18 條的 `file` 改成 repo 根目錄基準；`run_mutations.py` 改 `REPOSITORY / mutant["file"]`。
- **條款突變 `tests/common/mutation/catalog_finds_mutations.json`**（11 條，`cf-` 10、`cs-` 1）。命令都是單元測試（宣告 10.1.1 (b)）。
- **機制台帳**加一列。

### Q3-C（宣告修訂 5；使用者原話「照建議，Q3 選 C，撤回 Q1-B」，12-22）

- **`.github/workflows/cross-platform.yml`**：
  - 新 job `catalogs`：ubuntu-24.04；checkout `github.sha`、`persist-credentials: false`；先跑 `test_catalog_finds.py`，再跑 `catalog_finds.py`。沒有 `needs`、`if`、job 層的 `permissions`，每個事件都跑。
  - gate：`needs` 加 `catalogs`；env 加 `CATALOGS_RESULT`；不是 `success` 就失敗（L1／Quick 照常判完）。
- **`tests/common/ci/test_workflow_gates.py`**：
  - gate 的 `needs` 斷言兩處、env 斷言；
  - 實跑 gate script 的案例加 `catalogs` 維度（「選中且成功」「沒選、skipped」兩組各配四種結果）；
  - 新測試 `test_catalog_find_check_runs_on_every_event_at_the_tested_commit`。
- **撤回 Q1-B**：`ci_scope.py`、`test_ci_scope.py` 還原成 `c03511856`；上面那條 Q1-B 不再適用。
- **CTest `mutation.catalogs_at_head` 保留**：給本機檢查的 `ctest -L cpu` 用。
- **條款突變**：刪 `cs-catalog-is-docs`，加 `cw-` 6 條；共 18 條（`cf-` 12、`cw-` 6）。審查後再加 `cw-step-` 2 條，共 20 條。
- **Q3-C 的設計審查**（Opus／high，`review-design-q3c.md`）：沒有 blocker。處置見宣告修訂 6。
  - S1：step 層的 `if`／`continue-on-error` 沒被鎖，測試補上，並加 2 條突變。
  - N1～N4：改文件與 `catalog_finds.py` 的 docstring。
  - N5：不改。
- **問「合併」前的敵對式檢查**（Opus／high，只給成果物與原始要求；`review-adversarial.md`）：沒有 blocker。處置見宣告修訂 7。
  - S1（合併順序）：交主會話，宣告改寫〈限界〉。
  - S2、S3、N1：補測試與突變 4 條，24 條 24／24 killed（`clause-mac-adversarial.log`）。
  - S2 的重現：`red/adv-s2-dash-if-before-fix.txt` 通過、`red/adv-s2-dash-if-after-test.txt` 失敗。
  - N2：改 docstring。N3、N4：不改（N3 後來在修訂 8 改了）。N5：改數字。

### 合併步驟 `merge_step.py catalogs`（宣告修訂 8，主會話判 S1 選 (b)）

- `tools/merge_step.py catalogs --base origin/master --head <head>`：
  - 對 `git merge-tree --write-tree` 的樹，跑目標 repo 的 `catalog_finds.py --tree`；
  - 結束碼：3 判定、0 通過、1 出錯（含合併有衝突）。
- `catalog_finds.py`：加 `--tree`；不通過的結束碼從 1 改成 3。
- 流程文件 5.2 補「沿用的前提之一」與它守的缺口；5.3 第 1 步加這條命令。
- 先失敗的測試（`red/merge-step-catalogs-before.txt`）：
  - `test_merge_step` 新的 4 條：子命令不存在；
  - `test_catalog_finds` 的 6 條：`VERDICT` 不存在。
- 合成 repo 的情境：兩邊單獨檢查都通過，`catalogs` 是 3。
- 實際對 origin/master 跑（`merge-step-catalogs-real.txt`）：第一次抓到我自己重構弄舊的 3 條 `cf-`（宣告修訂 8）；改寫後 0 條，0.9 s。
- 條款突變 29 條，Mac 29／29 killed（`clause-mac-merge-step.log`）。

## 先失敗的測試（宣告：先寫測試，再寫檢查）

- `test_catalog_finds.py`：模組不存在，`ImportError`（`red/test_catalog_finds-before.txt`）。
- `test_ci_scope.py`：改 `ci_scope.py` 之前 3 條失敗（兩個分類案例、docs-increment 那條；`red/test_ci_scope-before.txt`）。
- Q3-C：`test_workflow_gates.py` 先改，workflow 還沒改時 3 條失敗：gate 的實跑測試、新的 job 測試、snapshot 測試裡 gate 的 `needs`（`red/test_workflow_gates-q3c-before.txt`）。
- docs-increment 那條的期望值第一次寫錯（以為不問任何 commit；實際上會先問 head 與它相同內容的那個 commit），在改 `ci_scope.py` 之前改正。

## 驗證

- **單元測試**（Mac）：`test_catalog_finds` 17 條 1.3 s（審查後 19 條）；`test_ci_scope` 28 條（`c03511856` 上 27 條，加 1 條；分類案例加在既有那條的子測試裡）通過。修訂 5 撤回 Q1-B 後回到 27 條。
- **真 repo**：本分支當時的 head（`6d54543ad`）98 份清單、6257 條、636 個檔，0 條不通過，0.8 s。`8b0b25792` 上是 98 份、6266 條、635 個檔。
- **修之前的 commit**（`check-old-commits.txt`）：`845071a7e`（#576 合併前）報出 #576 修的那 5 條；`d5f31762c`（#579 修 `find` 之前）報出 #579 修的那 4 條。兩者另外都報出 `authority_scan` 的 18 條：那些 commit 還沒有 Q2-A，`file` 是清單目錄基準（預期內）。`c03511856` 只報出這 18 條。
  - **這 18 條為什麼不算停止條件 1**（設計審查 N3）：停止條件 1 是「在 master 上找到別的批的清單不通過就停」。這 18 條是 `authority_scan` 的 `file` 以清單目錄為基準，正是本卡經使用者核准的 Q2-A 要改的；改了之後在本分支 0 條。不是別的批的清單過期。
  - 宣告第 12 節第 2 步列了 `7ec25a535`（#579 當時的 head）；實際沒有單獨跑，改在和更新的 `f43e56ab5` 合起來的樹上跑（下一條）。
- **和 Python 卡合起來的樹**（`merge-579-f43e56ab5.txt`）：臨時工作樹的臨時分支上，把本分支 `0203009dc` 與 Python 卡工作樹最新的 `f43e56ab5` merge（沒有衝突）。檢查 98 份、6285 條，0 條不通過；`test_catalog_finds`、`test_find_replace`、`test_catalogs`、`test_ci_scope`、`test_selection_python` 都通過。臨時工作樹先列出忽略與未追蹤的檔（沒有），再移除。
- **突變命令的掃描**（`scan_commands.py`、`scan-commands-implementation.txt`）：`c03511856`、`7ec25a535`、`f43e56ab5`、本分支 head、合起來的樹，跑得到 `mutation.catalogs_at_head` 的命令都是 0 條。
  - 掃描腳本第一版用子字串比對 `catalog_finds`，把 `cf-` 的 `-p test_catalog_finds.py` 也算進去（合起來的樹上誤報 10 條）。改成「命令裡有一段的檔名正好是 `catalog_finds.py`」，第一版保留為 `scan_commands-v1.py`。宣告修訂 1 時的掃描（`scan-commands-revision1.txt`）還沒有 `cf-` 條目，兩版結果相同。
- **條款突變**（Mac，`clause-mac.log`、`clause-mac.jsonl`）：11／11 killed。審查後改寫成 13 條，再跑 13／13 killed（`clause-mac-review1.log`、`.jsonl`）。
- **Q2-A**（Mac，`authority-scan-q2a.log`、`authority-scan-q2a.json`）：`authority_scan` 自己的 runner 18／18 killed。審查後改用 `catalogs.REPOSITORY`，再跑 18／18 killed（`authority-scan-review1.log`）。
- **Q3-C**（Mac）：
  - `tests/common/ci` 全部通過；只有 1 條 skip，是 `test_cold_store` 的 ripgrep，原本就有。
  - 條款突變 18／18 killed（`clause-mac-q3c.log`、`.jsonl`）。審查後 20 條再跑（`clause-mac-q3c-review.log`、`.jsonl`）。
  - 審查的 S1：在檢查的 step 加 `continue-on-error: true`，`test_workflow_gates` 照樣全過（`red/s1-step-continue-on-error-before-fix.txt`）；改了 job 測試之後，在同一個改法下失敗 1 條（`red/s1-step-continue-on-error-after-test.txt`）。
  - 突變命令的掃描（`scan-commands-q3c.txt`）。
  - `test_workflow_gates` 會以 `--help` 執行 `catalog_finds.py`，只確認 CLI 在。argparse 在讀任何東西之前結束，不做判定，所以不算「跑到檢查」（宣告 10.1.1 (a) 1）。
  - `/usr/bin/ruby` 的 YAML 解析得了 workflow；jobs 的順序是 `scope, catalogs, l1, quick, gate, …`。
- **宣告第 12 節第 8 步**（#579 合併後，在合起來的樹上對 `catalog_finds.py` 跑 change 選取）：#579 還沒合併，未做。

## 和宣告不同的地方（宣告修訂 3）

- git 程序是 4 個，不是 3 個：多一次 `rev-parse`，訊息才印得出 HEAD 的 sha。
- `ci_scope.py` 的 docs-increment 訊息「differs from the head outside docs/」沒改：現有測試斷言這段文字（宣告停止條件 5：現有的判定不改）。清單造成的不沿用也印這句，字面上不精確。（修訂 5 撤回 Q1-B 之後，這個不精確也不存在了。）
- 條款突變：加 `cf-field-unchecked`、`cf-not-utf8-unnamed`；不加 `cf-untracked-listed`（初稿已刪）。「未追蹤的清單不讀」由單元測試 `test_an_untracked_catalog_is_not_read` 守，沒有對應的突變：`ls-tree` 換成檔案系統的 glob 要改好幾行，不是一個好寫的單點突變。

## 審查（兩份都是 Opus／high；報告在證據目錄 `review-design-1.md`、`review-pure-1.md`）

- 設計審查（對照宣告）：沒有 blocker；核心設計（只走 `mutate`、讀 HEAD 的 blob、L1 的 CTest）對；守衛論證（宣告第 7 節）成立。
- 純淨 Code Review（只讀程式，pure-code-reviewer）：7 條，medium 2、low 5。
- 處置：
  - 純淨 2、6／設計 N1（`Check` 有狀態、清單層級的失敗分兩處）：**改**，`check()` 純函數＋frozen `Result`。
  - 純淨 5（`""` 當哨兵）：**改**，清單層級 `None`、沒有 id 的條目「`#N`」；加 2 條單元測試、2 條條款突變。
  - 純淨 7（`parents[2]`）：**改**，用 `catalogs.REPOSITORY`。
  - 設計（10.2 理由 3 的先例不成立）：**改**宣告（修訂 4）。
  - 設計 N3、N4：**改** dev_log（上面〈驗證〉）。
  - 純淨 1／設計 S2（不是 UTF-8 就不通過，比 runner 嚴；runner 處理位元組）：**不改**。主會話在宣告修訂 2 要求「不是 UTF-8 要失敗、寫出檔名」；要改成讀位元組得動 `catalogs.py`（Python 卡的檔，停止條件 2）。現在 0 個實例。登記後續（下面），寫明屆時整套拿掉。
  - 純淨 4／設計 N2（「`find` 一次」的判定三份）：**不改**，本卡沒有新增第四份；後續（下面）。
  - 純淨 3／設計 S1（`build/ci` 載入 `tests/`；放在 CI 的獨立 job 可以拿掉 Q1-B，並補上「條目的 `file` 在 `docs/` 底下」的缺口，現在 0 條）：推翻使用者定的 Q1-B，交主會話與使用者（Q3）。使用者定 C：**改**（宣告修訂 5，上面〈Q3-C〉）。
  - 設計（`catalogs.py` 檔頭的匯入者清單過時、清單的樣式有兩份）：**不改**（`catalogs.py` 屬 Python 卡；樣式兩份是既有的）；後續（下面）。

## 〈後續小事〉候選（主會話合併時登記）

- **「`find` 剛好一次」的判定有三份**：`find_replace.mutate`、`selection.span_of`（`selection.py:804-816`，自己重寫了一次 CRLF 處理）、`ledger.find_span`（`ledger.py:274-279`，文字版、沒有 CRLF 處理）。由 `find_replace` 提供一個定位函數（次數或範圍），三處共用；`selection.check_find` 與本檢查的「不在 commit／不是一次」訊息也共用一份。觸發條件：#579 合併後下次動 `selection.py` 或 `ledger.py`。
- **不是 UTF-8 的機制整套拿掉**：`catalogs.blobs_at` 有讀位元組的版本後（例：`decode=False`），本檢查改讀位元組，同一次拿掉 `Read.not_utf8`、`texts_at` 的逐檔重讀、清單層級的 UTF-8 失敗、`cf-not-utf8-skipped`、`cf-not-utf8-unnamed`、`cf-catalog-not-utf8-dropped`、對應的單元測試；只有清單本身（JSON）解碼。理由：runner 處理位元組，Latin-1 檔裡 ASCII 的 `find` runner 套得上，本檢查卻判不通過（兩份審查）。觸發條件：下次動 `catalogs.py`（和 :452 (c) 同一次）。
- **`catalogs.py` 檔頭的匯入者清單**：補上 `catalog_finds.py`；「只用標準庫與 git」的約束也保護 CI 的 job `catalogs`（它只有 checkout，不裝套件）。觸發條件：下次動 `catalogs.py`。
- **清單的樣式有兩份**：`tests/common/mutation/catalogs.py` 的 `CATALOG_NAME` 與 `tools/rule_paths.json` 的 `mutant_lists`（`tools/merge_step.py` 用）。統一成一個出處。觸發條件：下次動 `merge_step.py` 或 `catalogs.py`。
- ~~宣告第 12 節第 8 步：#579 合併後補跑（本卡未封存時由本卡做）。~~ **本卡已做**（下面〈#579 合併之後〉）。
- ~~**合併流程對這條檢查的例外**（敵對式檢查 S1，宣告修訂 7）：流程文件 5.2「master 新加的 commit 只動文件，可以沿用」對 find 檢查不成立。改 5.2，或在 `merge_step.py` 對 merge-tree 的結果跑 `catalog_finds.py`。~~ **本卡已做**（主會話判 (b)，宣告修訂 8、10.6）。

## #579 合併之後（宣告第 12 節第 8 步）

- 跟上 master：merge `origin/master` `8398ec92f` 一次（`1e284e260`），沒有衝突。
- change 選取（#579 的 `selection.py`，`8398ec92f..1e284e260`，build 目錄是本工作樹的 `localcheck-mac`）：選了 92 條（上限 63，條款條目 29 條不受上限）。
  - 逐條列出命令（`check_selected_commands.py`），沒有一條是 10.1.1 (a) 的 1、2。
  - `runner_mutations.json` 有 28 條，是以「殺它的測試改了：`catalog_finds.py`」被選到的。它們的命令是 `unittest discover -s tests/common/mutation -p test_*.py`，這個命令會跑到 `test_catalog_finds.py`，而它 import `catalog_finds.py`。這是 (a) 3：不執行 `main()`，不讀真的清單。
- 10.1.1 的掃描：本分支 762 條 command 型條目（`ctest` 命令 40 條），新 master 733 條，都是 0 條跑到 `mutation.catalogs_at_head`。
- 檢查本身（#579 新加的 `runner_mutations.json` 條目，現在 141 條）：
  - `ctest -R mutation.catalogs_at_head` 通過（0.80 s）。
  - `catalog_finds.py --commit HEAD` 通過：98 份清單，6305 條。
  - `merge_step.py catalogs --base origin/master --head HEAD` 通過，結束碼 0。
  - 新 master 自己（`--commit origin/master`）有 18 條不通過，都是 `authority_scan/mutations.json` 的條目：master 上它們的 `file` 以清單所在目錄為基準，Q2-A 把這 18 條改成 repo 根目錄基準（宣告第 2 節）。本分支合併後就沒有了。
- 證據：`select-after-579.txt`／`.json`／`-auto.json`、`select-after-579-commands.txt`、`check_selected_commands.py`、`scan-commands-after-579.txt`、`catalogs-after-579.txt`。

## change 選取的突變（Linux 主機，card-flow 4.3）

- 主會話判：第 12 節第 8 步選到的 92 條，合併前要跑（4.3 的三種：改動行、本批新加或改過的、殺它的測試被改過的）。宣告沒寫，不等於可以免跑。
- `container_run.py plan --scope change`（`db369e814..7a70950c6`）選了 92 條，和第 8 步的 92 條逐條相同（id 集合一樣，被上限切掉的 121 條也一樣）。
- 執行：seed 14 CPU，之後 6 段各 2.3 CPU；跑完 `clean`，`gyo-ccache` 留著。
- 被上限切掉的 121 條（上限 63，9 個程式檔；全是「殺它的測試被改過」這一層）：逐條列在證據 `cut-by-cap-7a70950c6.txt`。分布：`runner_mutations.json` 111、`harness_hooks_mutations.json` 8、`cold_store_mutations.json` 1、`r0b3_mutations.json` 1。
- 結果：VALID，92 條裡 killed 87、存活 5，wrong_failure 0，stale 0。證據在主 checkout `build/evidence/catalog-find-check/`（`summary.txt`、`plan.json`、各段 log），台帳在 `build/evidence/mutation-history/claude/harness-catalog-find-check-993d3e/catalog-find-check.jsonl`。
- 存活 5 條都是改動行上自動產生的，分類（已用 `ledger.py classify` 記進台帳；主會話同意，不在契約內的 2 條也不登記〈後續小事〉）：
  - `catalog_finds.py:86`（`+` → `-`，統計行的檔數）：**漏測，本卡條文內**（第 9 節：最後一行是統計）。沒有測試在有不是 UTF-8 的檔時斷言檔數。本 PR 補：`test_catalog_finds.py` 斷言 `files == 2`。
  - `merge_step.py:189`（`== VERDICT` → `!=`，「would leave a stale find」那一行）：**漏測，本卡條文內**（10.6 的輸出）。本 PR 補：`test_merge_step.py` 判定時斷言有這一行，通過時斷言沒有。
  - `merge_step.py:183`（`split("\n", 1)` → `split("\n", 0)`）：**等價**。合併成功時，`git merge-tree --write-tree` 只印一行（git 文件 OUTPUT 一節；實測輸出 `'3065123…\n'`），有衝突時在前一步就結束了。
  - `catalog_finds.py:141`（`--help` 的說明取 docstring 的第 2 段）：**漏測，不在契約內**。只改說明文字，判定、統計、結束碼都不受影響。不補。
  - `merge_step.py:216`（`--head` 改成非必填）：**漏測，不在契約內**。少了 `--head` 照樣是出錯、不是判定（argparse 的結束碼 2 變成 TypeError 的 1）；10.6 只分判定與出錯。不補。
- 補的兩條：把突變手動套上，新斷言都會失敗，原始檔已還原（證據 `red/survivor-28b2f64e2558-after-test.txt`、`red/survivor-dfcc5a4661d5-after-test.txt`）。

## L1

- **第一輪**（run 50929818102，head `8b0b25792`；不是最後一輪，#579 合併後跟上 master 再跑一次）：
  - 全部通過：CI gate、三個平台、新的 job「Mutation catalog finds」。
  - job 的耗時：8 s（`gh run view` 的 startedAt／completedAt，`23:55:01Z`～`23:55:09Z`）。
  - CTest 的耗時（主會話讀 L1 的 log）：

    ```
    平台      mutation.catalog_finds  mutation.catalogs_at_head
    Windows   4.25 s                  1.22 s
    Linux     0.30 s                  0.67 s
    macOS     0.66 s                  0.70 s
    ```

    都遠低於停止條件 3 的 30 s。宣告第 8 節估 Windows「5 s 內」，實際是 4.25 s。
  - 這一輪的 head 還沒有修訂 6～8 的改動（step 層的鎖、敵對式檢查的處置、`merge_step catalogs`）。

- **最後一輪**（run 50965040075，pull_request，head `dc631a2cd`，含修訂 6～8 與跟上 master `8398ec92f`）：
  - 全部通過：CI gate、Select CI scope、三個平台（linux 9m58s、macOS 13m10s、windows 17m22s；主會話讀的）。
  - job「Mutation catalog finds」10 s（`03:41:16Z`～`03:41:26Z`）。job 的 log：單元測試 `Ran 23 tests`、OK；檢查 `checked at a960b7973…: 98 catalogs, 6305 entries, 635 files`。
  - CTest 的耗時（我從三個 job 的 log 讀的）：

    ```
    平台      mutation.catalog_finds  mutation.catalogs_at_head
    Windows   15.69 s                 0.86 s
    Linux     0.27 s／0.16 s          0.51 s／0.37 s   （兩個 build 各跑一次）
    macOS     1.19 s                  0.77 s
    ```

    - 都低於停止條件 3 的 30 s。
    - Windows 的 `mutation.catalog_finds` 是第一輪（4.25 s）的 3.7 倍，到 30 s 的一半左右。
      - 已知的原因：`Main` 類別的測試從 5 條變成 9 條（敵對式檢查的 S3、N1，修訂 8 的 `--tree`、git 出錯），每條各建一個暫存 git repo；Windows 上 git 程序的啟動代價大（#576 量過）。
      - 條數加倍解釋不了全部。同一時間 ctest 平行跑著 `mutation.selection`（99.73 s）與 `mutation.selection_python`（32.61 s），負載的影響沒有查。
      - 再往上加 `Main` 的測試時要留意 30 s；可行的減法是一個類別共用一個暫存 repo（`setUpClass`）。沒有登記成〈後續小事〉，交主會話判斷。
      - **更正**（下一輪 `35b28d66d`）：同樣 9 條 `Main` 測試，Windows 是 4.05 s。所以 15.69 s 主要是那一輪的負載波動，不是條數；上面「已知的原因」不成立。
  - gate：
    - env 是 `CATALOGS_RESULT: success`，log 裡沒有 `##[error]`，結束碼 0。
    - 照 script，這種情況會在 summary 寫「Mutation catalog finds: passed.」。
    - summary 的文字本身沒有讀到：check run 的 `output` 是空的，run 的頁面要登入才顯示 job summary。所以第 12 節第 6 步的這一點，是從 env 與 script 推出來的，不是直接看到的。

- `4217cd7c6`、`7a70950c6` 的 run 都整輪重跑了 L1（base 不是「L1 通過的 commit」的祖先，`ci_scope.verified_increment`，`build/ci/common/ci_scope.py:84-115`），結果沒有等。
- **合併前的最後一輪**（run 50975443025，pull_request，head `35b28d66d`；含 change 選取補的兩條斷言；base `db369e814` 是它的祖先）：
  - 全部通過：CI gate、Select CI scope、三個平台（linux 10m50s、macOS 13m44s、windows 14m18s；主會話讀的）。
  - job「Mutation catalog finds」10 s（`04:50:11Z`～`04:50:21Z`）。job 的 log：單元測試 `Ran 23 tests`；檢查 `checked at 0e884293c…: 98 catalogs, 6305 entries, 635 files`。
  - CTest 的耗時（我從三個 job 的 log 讀的）：

    ```
    平台      mutation.catalog_finds  mutation.catalogs_at_head
    Windows   4.05 s                  0.65 s
    Linux     0.38 s／0.23 s          0.48 s／0.36 s   （兩個 build 各跑一次）
    macOS     1.08 s                  0.76 s
    ```

  - gate：env `CATALOGS_RESULT: success`，log 沒有 `##[error]`，結束碼 0。summary 的文字照樣沒有直接讀到（理由同上一輪）。
  - 之後這個 commit 只補本節（文件），ci_scope 應該沿用這一輪。

## 實際時數

- 量法：本卡會話紀錄（transcript）的時間戳。
  - 牆鐘：07:48～13:31（JST），5.7 h。
  - 其中等待：等 #579 合併 09:20～12:31（3.2 h）、等最後一輪 L1 12:40～13:30（約 0.8 h）。
  - 扣掉等待約 1.7 h，含兩份審查、敵對式檢查（子代理）、條款突變與 local_check 的執行時間。
- 對照估時：P8 估 8～12 h，修訂 5、8 加到 13.5～19 h；實際約 1.7 h，遠低於估時。
  - P8 的單位和這裡的量法（agent 會話的牆鐘扣等待）是不是同一種，我沒有核對；`tools/pr_timing.py` 在里程碑重算時會有正式的數字。
  - 停止條件 7 的判斷（主會話 12-22 繼續）建立在估時上，實際沒有接近 18 h。
