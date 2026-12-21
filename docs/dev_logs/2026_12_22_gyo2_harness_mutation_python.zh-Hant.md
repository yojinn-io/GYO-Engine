<!-- batch: v8-arch-gyo2-harness-mutation-python -->
# 2026-12-22 harness 調整：Python 改動行的突變自動產生（`v8-arch-gyo2-harness-mutation-python`）

宣告：`docs/architecture/target/v2/harness-mutation-python-declaration.zh-Hant.md`。
- 使用者 12-22 定 Q1-A，並核准動工。
- 實作中碰到停止條件 4，主會話定 Q2-A（宣告修訂 1）。
- 實作時的增減寫在修訂 2。

規則類。實作者：本卡 Opus／high。證據：主 checkout 的 `build/evidence/v8-arch-gyo2-harness-mutation-python/`。

## 實作

- **`selection.py`**：
  - 加語言物件 `Python`（`.py`）與它的運算子表 `PythonOperators`（`ast`＋`tokenize`，只用標準庫）。
  - 介面照 Q1-A：`target_of` 回傳 `Run(fields, platforms, outside)`；加第五個點 `tests_run_by`。C++ 的 doctest 與 include 圖留在 Chooser。
  - command 型的「測試被改」改由 `test_changed` 判（:448）：
    - 某個語言的 `tests_run_by` 認得命令時，看它回傳的測試檔；
    - 沒有語言認得時，看命令點名的檔；
    - 再加上點名目錄下的 fixture。catalog、CMake 建置檔、文件不算 fixture（修訂 1）。
  - 〈後續小事〉:452 做 (a) `Reason`、(b) 運算子名由語言物件推出、(f) AUTO 的重用特例、(g) bool 不通過 int 的檢查。
- **`run_mutations.py`**：設 `PYTHONDONTWRITEBYTECODE=1`（宣告 4.3）。
- **測試**：
  - `test_selection_python.py` 18 條；
  - `test_run_ledger.py` 1 條（bytecode）；
  - `test_selection.py` 1 條（雙斜線的回歸）、`StandIn` 跟著介面改。
- **條款突變**：`runner_mutations.json` 加 19 條 `sel-py-`（修訂 2）。
- **README**〈選択〉補 Python 的規則（日語）。

## 實作中的停止與決定

- **停止條件 4**（12-22）：command 型收窄後，舊選、新不選的 40 條不在原本第 9 節 (d) 的兩類（產品檔、`.md`）裡。
  - #545 的 19 條：理由是另一份 catalog 被改。
  - #549 的 21 條：理由是 `tests/common/ci/CMakeLists.txt` 被改。
  - 主會話定 Q2-A：程式不改，宣告補寫（修訂 1）。查證的根據寫在宣告第 9 節 (d)。逐條清單在 `replay/lost.tsv`，判定清單標「放寬」。
- **同一次重放抓到的回歸**：
  - 現象：`relative()` 把「`<root>//assets/...`」去掉 root 後的 `/assets/...` 當成絕對路徑拒掉，#521 少選 2 條 C++ 突變（停止條件 3）。
  - 處理：先寫失敗的測試（撤掉修法時失敗，放回後通過），再修。

## 檢證（宣告第 5 節）

### 5.1 單元測試

- Mac：`tests/common/mutation` 252 條全過（37.9 s）；`test_selection_python.py` 單獨 4.8 s。

### 5.2 重放（`replay/`；old＝master `a5cd4103b` 的 `selection.py`，new＝本分支）

- C++ 不變（停止條件 3）：#510、#521 的選取集合、上限後的執行清單、cap、各層都和 master 相同，只有理由的文字不同（`replay/r510-*.json`、`r521-*.json`）。
- #545 必含（停止條件 2）：`local_check.py`、`hint_hook.py`、`ci_scope.py` 的改動行都產生突變，分別對到 `-p test_local_check.py`、`-p test_hint_hook.py`、`-p test_ci_scope.py`（都在 `build.ci` 的 `unittest discover` 測試裡）。`support.py` 對到 `test_hint_hook.py`，`build/workspace.py` 對到 `test_archive_package.py`。
- 各 PR 的數字（new）：

  | PR | 舊選 | 新選（其中自動） | 舊選、新不選 |
  |---|---|---|---|
  | #545 | 38 | 212（193） | 19（catalog） |
  | #558 | 68 | 189（121） | 0 |
  | #549 | 52 | 72（41） | 21（`CMakeLists.txt`） |
  | #576 | 116 | 515（399） | 0 |
  | #510 | 682 | 682（238） | 0 |
  | #521 | 76 | 76（4） | 0 |

  「選」是上限前的候選數；上限後要跑的數字在 `replay/summary-new.txt`（#545：107 條，其中改動行 88 條）。

### 5.6 Mac 的條款突變（`clauses/`）

- 19 條 `sel-py-` 全部被殺。
- 第一次跑 18/19：`sel-py-test-name-unknown` 存活，原因是測試的漏洞（修訂 2），補測試後被殺。

## 〈後續小事〉候選（主會話合併時登記到批次表）

- **C++ 測試側的不對稱**（Q1-A）：doctest 案例、include 圖、fixture 仍在 Chooser，Python 的在語言物件。觸發條件「下一個語言物件」或「下次動 `touched`／`touch_source`」。
- **catalog、CMake 建置檔不算 command 型的 fixture**（修訂 1）：前提是沒有測試讀 repo 裡真的清單檔或 CMake 檔。觸發條件「新增讀 repo 真實清單檔的測試時」。
- **:219 突變 runner 收斂**：本批不做。本批之後，`authority_scan.py` 的改動行會產生自動突變，經主 runner 跑它的 unittest；但 `tests/common/authority_scan/mutations.json` 仍由它自己的 runner 跑、不進台帳，觸發條件「`authority_scan` 的突變進台帳、或被 `container_run` 跑」不成立。供主會話判斷。
