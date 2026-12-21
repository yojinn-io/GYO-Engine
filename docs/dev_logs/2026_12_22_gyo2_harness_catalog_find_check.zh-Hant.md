<!-- batch: v8-arch-gyo2-harness-catalog-find-check -->
# 2026-12-22 harness：突變清單的 `find` 在 HEAD 剛好一次的檢查（`v8-arch-gyo2-harness-catalog-find-check`）

宣告：`docs/architecture/target/v2/harness-catalog-find-check-declaration.zh-Hant.md`（使用者 12-22 核准動工，Q1-B、Q2-A；修訂見宣告第 18 節）。規則類。實作者：本卡 Opus／high。

證據目錄：主 checkout `build/evidence/v8-arch-gyo2-harness-catalog-find-check/`（工作樹會話寫不了主 checkout 的路徑，用 shell 寫）。

## 實作

- **檢查 `tests/common/mutation/catalog_finds.py`**（新）：讀 HEAD 的 blob（`rev-parse`、`ls-tree -r -z`、`catalogs.blobs_at` 讀清單、`catalogs.blobs_at` 讀被引用的檔，共 4 個 git 程序），每條條目照 runner 呼叫 `find_replace.mutate()`。不通過的種類：`find` 不是一次（寫出次數）、檔不在 HEAD、檔不是 UTF-8、缺 `file`／`find`／`replace`、清單不是 JSON。全部列完，依清單、id 排序；最後一行印 HEAD 的 sha 與統計。
- **CTest `mutation.catalogs_at_head`**（`tests/common/mutation/CMakeLists.txt`，`cpu`、TIMEOUT 120）。腳本不叫 `test_*.py`，`unittest discover` 不會收進去。
- **單元測試 `test_catalog_finds.py`**（17 條；CTest `mutation.catalog_finds`）：合成資料與暫存 git repo，不讀 repo 真的清單。
- **Q1-B `build/ci/common/ci_scope.py`**：`is_documentation` 對清單回 false；清單的判定用路徑載入 `tests/common/mutation/catalogs.py` 的 `is_catalog`（宣告 10.2 的 A）。`test_ci_scope.py` 加 3 個分類案例與 1 條 docs-increment 的測試。
- **Q2-A `tests/common/authority_scan/`**：`mutations.json` 18 條的 `file` 改成 repo 根目錄基準；`run_mutations.py` 改 `REPOSITORY / mutant["file"]`。
- **條款突變 `tests/common/mutation/catalog_finds_mutations.json`**（11 條，`cf-` 10、`cs-` 1）。命令都是單元測試（宣告 10.1.1 (b)）。
- **機制台帳**加一列。

## 先失敗的測試（宣告：先寫測試，再寫檢查）

- `test_catalog_finds.py`：模組不存在，`ImportError`（`red/test_catalog_finds-before.txt`）。
- `test_ci_scope.py`：改 `ci_scope.py` 之前 3 條失敗（兩個分類案例、docs-increment 那條；`red/test_ci_scope-before.txt`）。
- docs-increment 那條的期望值第一次寫錯（以為不問任何 commit；實際上會先問 head 與它相同內容的那個 commit），在改 `ci_scope.py` 之前改正。

## 驗證

- **單元測試**（Mac）：`test_catalog_finds` 17 條 1.3 s；`test_ci_scope` 29 條（含新加的）通過。
- **真 repo**：本分支的 head 98 份清單、6257 條、636 個檔，0 條不通過，0.8 s。
- **修之前的 commit**（`check-old-commits.txt`）：`845071a7e`（#576 合併前）報出 #576 修的那 5 條；`d5f31762c`（#579 修 `find` 之前）報出 #579 修的那 4 條。兩者另外都報出 `authority_scan` 的 18 條：那些 commit 還沒有 Q2-A，`file` 是清單目錄基準（預期內）。`c03511856` 只報出這 18 條。
- **和 Python 卡合起來的樹**（`merge-579-f43e56ab5.txt`）：臨時工作樹的臨時分支上，把本分支 `0203009dc` 與 Python 卡工作樹最新的 `f43e56ab5` merge（沒有衝突）。檢查 98 份、6285 條，0 條不通過；`test_catalog_finds`、`test_find_replace`、`test_catalogs`、`test_ci_scope`、`test_selection_python` 都通過。臨時工作樹先列出忽略與未追蹤的檔（沒有），再移除。
- **突變命令的掃描**（`scan_commands.py`、`scan-commands-implementation.txt`）：`c03511856`、`7ec25a535`、`f43e56ab5`、本分支 head、合起來的樹，跑得到 `mutation.catalogs_at_head` 的命令都是 0 條。
  - 掃描腳本第一版用子字串比對 `catalog_finds`，把 `cf-` 的 `-p test_catalog_finds.py` 也算進去（合起來的樹上誤報 10 條）。改成「命令裡有一段的檔名正好是 `catalog_finds.py`」，第一版保留為 `scan_commands-v1.py`。宣告修訂 1 時的掃描（`scan-commands-revision1.txt`）還沒有 `cf-` 條目，兩版結果相同。
- **條款突變**（Mac，`clause-mac.log`、`clause-mac.jsonl`）：11／11 killed。
- **Q2-A**（Mac，`authority-scan-q2a.log`、`authority-scan-q2a.json`）：`authority_scan` 自己的 runner 18／18 killed。
- **宣告第 12 節第 8 步**（#579 合併後，在合起來的樹上對 `catalog_finds.py` 跑 change 選取）：#579 還沒合併，未做。

## 和宣告不同的地方（宣告修訂 3）

- git 程序是 4 個，不是 3 個：多一次 `rev-parse`，訊息才印得出 HEAD 的 sha。
- `ci_scope.py` 的 docs-increment 訊息「differs from the head outside docs/」沒改：現有測試斷言這段文字（宣告停止條件 5：現有的判定不改）。清單造成的不沿用也印這句，字面上不精確。
- 條款突變：加 `cf-field-unchecked`、`cf-not-utf8-unnamed`；不加 `cf-untracked-listed`（初稿已刪）。「未追蹤的清單不讀」由單元測試 `test_an_untracked_catalog_is_not_read` 守，沒有對應的突變：`ls-tree` 換成檔案系統的 glob 要改好幾行，不是一個好寫的單點突變。

## 〈後續小事〉候選（主會話合併時登記）

- `selection.span_of`（`selection.py:804-816`）自己重寫了一次 `mutate()` 的 CRLF 處理；改用 `find_replace`。觸發條件：#579 合併後下次動 `selection.py`。
- `catalogs.blobs_at` 回傳文字；檢查要位元組，現在照 UTF-8 編回去。觸發條件：下次動 `catalogs.py`（和 :452 (c) 同一次）。
- `ci_scope.py` docs-increment 的訊息「outside docs/」：清單造成的不沿用也印這句。觸發條件：下次動 `ci_scope.py`。
- 宣告第 12 節第 8 步：#579 合併後補跑（本卡未封存時由本卡做）。

<!-- 待補：審查、L1 -->
