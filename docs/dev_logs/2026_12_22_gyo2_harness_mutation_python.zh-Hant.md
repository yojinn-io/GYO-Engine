<!-- batch: v8-arch-gyo2-harness-mutation-python -->
# 2026-12-22 harness 調整：Python 改動行的突變自動產生（`v8-arch-gyo2-harness-mutation-python`）

宣告：`docs/architecture/target/v2/harness-mutation-python-declaration.zh-Hant.md`。
- 使用者 12-22 定 Q1-A，並核准動工。
- 實作中碰到停止條件 4，主會話定 Q2-A（宣告修訂 1）。
- 實作時的增減寫在修訂 2。
- 兩份審查之後，主會話定 Q3～Q9，寫在修訂 3（含撤回修訂 1 的 CMake 部分）。
- 第 2 輪審查之後，主會話定 D1～D3（D3 改判 Q8），寫在修訂 4。

規則類。實作者：本卡 Opus／high。證據：主 checkout 的 `build/evidence/v8-arch-gyo2-harness-mutation-python/`。

## 實作

- **`selection.py`**：
  - 加語言物件 `Python`（`.py`）與它的運算子表 `PythonOperators`（`ast`＋`tokenize`，只用標準庫）。
  - 介面照 Q1-A：`target_of` 回傳 `Run(fields, platforms, outside)`；加第五個點 `tests_run_by`。C++ 的 doctest 與 include 圖留在 Chooser。
  - command 型的「測試被改」改由 `test_changed` 判（:448）：
    - 某個語言的 `tests_run_by` 認得命令時，看它回傳的測試檔；
    - 沒有語言認得時，看命令點名的檔；
    - 再加上點名目錄下的 fixture。文件、catalog、讀這條命令的語言的程式碼不算 fixture；CMake 建置檔算（修訂 3 撤回修訂 1 的這一半）。
  - 〈後續小事〉:452 做 (a) `Reason`、(b) 運算子名由語言物件推出、(f) AUTO 的重用特例、(g) bool 不通過 int 的檢查。
- **`run_mutations.py`**：設 `PYTHONDONTWRITEBYTECODE=1`（宣告 4.3）。
- **修訂 3**：腳本命令的檢查（Q3）、CMake 回到 fixture（Q4-A）、`select.json` 的 `test_helpers`（Q5-B）、關鍵字引數與參數預設值的常數降權（Q8）、`not (` 保留括號、命令保留 CTest 的引數、`-k`、快取鍵、`first_kept` 等（宣告修訂 3）。`select.json` 加 `document_extensions`、`test_helpers` 兩個鍵。
- **測試**：
  - `test_selection_python.py` 24 條（修訂 3 新加 5 條、改 2 條，先寫、修法前 8 處失敗；修訂 4 新加 1 條、改 3 條，修法前 4 條失敗）；
  - `test_run_ledger.py` 1 條（bytecode）；
  - `test_selection.py` 1 條（雙斜線的回歸）、`StandIn` 跟著介面改。
- **條款突變**：`runner_mutations.json` 加 30 條 `sel-py-`（修訂 2 的 19 條，修訂 3 加 9 條、改 5 條，修訂 4 加 2 條、改 3 條）。
- **修訂 4**：一條命令的檢查＝載入的檔＋它們 import 的、在測試目錄下的模組，扣掉突變自己的 `file`（D1-A'）；`test_helpers` 只決定不產生自動突變；只降權參數預設值（D3-B）；discover 的參數用 argparse 讀。
- **README**〈選択〉補 Python 的規則（日語）。

## 實作中的停止與決定

- **停止條件 4**（12-22）：command 型收窄後，舊選、新不選的 40 條不在原本第 9 節 (d) 的兩類（產品檔、`.md`）裡。
  - #545 的 19 條：理由是另一份 catalog 被改。
  - #549 的 21 條：理由是 `tests/common/ci/CMakeLists.txt` 被改。
  - 主會話定 Q2-A：程式不改，宣告補寫（修訂 1）。查證的根據寫在宣告第 9 節 (d)。逐條清單在 `replay/lost.tsv`，判定清單標「放寬」。
- **同一次重放抓到的回歸**：
  - 現象：`relative()` 把「`<root>//assets/...`」去掉 root 後的 `/assets/...` 當成絕對路徑拒掉，#521 少選 2 條 C++ 突變（停止條件 3）。
  - 處理：先寫失敗的測試（撤掉修法時失敗，放回後通過），再修。

- **兩份審查之後**（主會話定 Q3～Q9，宣告修訂 3）：
  - Q3：直接跑 guard 的命令，guard 被改時一條也選不到（設計審查 H1）。改成腳本與它在測試目錄下 import 的模組都算命令的檢查。
  - Q4-A：修訂 1 的 CMake 查證錯了。`git show` 的迴圈加了 `2>/dev/null`，錯誤被吞成空輸出，被當成「沒有讀」；實際上 `test_workflow_gates.py:157` 讀 repo 的全部 CMake 檔。主會話的理由也沒查測試會不會讀。撤回，CMake 又算 fixture。
  - 教訓：判定用的查證不吞錯誤輸出；「零命中」要先確認指令本身成功。

## 審查（Opus／high，兩輪各兩份）

- 讀的是哪棵樹：兩位審查者讀的是 `d5f31762c` 的乾淨工作樹，不是突變執行時就地改檔的那棵（主會話問過，本卡確認）。證據 `review/`（transcript 兩份、設計審查用的腳本）。
- 純審查（`pure-code-reviewer`，只讀程式碼與測試）：H1、H2、M1～M7、L1～L8。設計審查（讀宣告與程式）：H1、M1～M6、L1～L5。處理由主會話定（Q3～Q9 與「四」），逐項寫在宣告修訂 3。
- 第 2 輪（修訂 3 的差異 `7ec25a535..f43e56ab5`，兩位審查者讀 `f43e56ab5` 的乾淨臨時工作樹；證據 `review2/`）：
  - 設計審查：可以進最後一次 L1，沒有程式回歸；它自己重放 8 個範圍、比對 `first_kept` 前後 570,432 行 0 差異、以簡化的 runner 跑條款 30/30 被殺。指出的是文件問題（中 1、低 10）。
  - 純審查：中 2（fixture 兩套定義、檢查的兩套規則）、中低 1（關鍵字常數降權）、低 7。
  - 要決定的 D1～D3 由主會話判（修訂 4）：D1-A'（檢查與「不產生突變」分開）、D2（`touched` 不動，寫成限界）、D3-B（只降權參數預設值）。其餘本卡處理或寫明不改的理由（宣告修訂 4）。

## 檢證（宣告第 5 節）

### 5.1 單元測試

- Mac：`tests/common/mutation` 252 條全過（37.9 s）；`test_selection_python.py` 單獨 4.8 s。
- L1（`7ec25a535`，修訂 3 之前；run 50912699350）：三個平台與 CI gate 都通過。各平台的耗時（CTest 的上限是每條 120 s）：
  - Windows：`mutation.selection_python` 15.75 s，`mutation.selection` 65.62 s（#576 時 61.54 s）；
  - macOS：4.17 s，13.70 s；
  - Linux：0.76 s，2.55 s。
- 最後一次 L1（`4c8f4907d`，修訂 4 之後；run 50929396968）：三個平台與 CI gate 都通過；macOS 前兩次因 GitHub runner 容量不足被取消，第三次重跑通過。耗時：
  - Windows：`mutation.selection_python` 20.42 s，`mutation.selection` 49.92 s；
  - macOS：5.49 s，12.64 s；
  - Linux：0.97 s，2.36 s。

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

- **修訂 3 之後的重放**（`revision3/replay/`，`README.txt` 寫每個範圍的意思）：
  - C++ 不變：#510、#521 的選取、執行清單、`cut`、各層和 master 相同。
  - CMake 的 21 條（#549）又選得到。
  - #539 本身在 master 與本分支都 Unresolved（那段範圍有 4 條過期的清單條目），改用合成範圍：
    - 只改兩個 guard（`a5cd4103b..73ba02873`）：master 選 112 條，修訂前的本分支 0 條，修訂後 16 條；
    - 那 16 條就是直接跑 guard 的突變；少的 96 條都是「點名目錄下的產品 `.py`」（`lost.tsv`）。
  - 上限的擠壓（Q6）：舊版會跑、新版被切的清單條目 #558 7、#549 20、#576 9，全在 `cut`。
  - 混合範圍（C++ 與 Python 各改 30 行，上限 14）：C++ 自動 9 條全跑，Python 選 8 跑 5。
  - `lost.tsv`：舊選、新不選的逐條列出舊版的全部理由並歸類，#545 19 條 catalog、guard 範圍 96 條產品 `.py`，沒有歸不進去的。

### 5.3 Mac 執行 #545 的自動突變（`mac545/`）

- `038a89583` 的臨時工作樹，本分支的 runner；40 條，30 條被殺，10 條存活。baseline 都通過，跑完來源已還原。
- 存活的分類（都是 #545 的程式，不是本卡的）：
  - 等價 2 條：`local_check.py:198`、`:551`；
  - 漏測 8 條：`local_check.py:99、212、215、343、366、529`，`hint_hook.py:138`，`workspace.py:13`（只在 Windows 走的路徑）。

### 5.4 Linux 端到端（`linux-e2e/`）

- `container_run`（名字 `hmp-e2e`，head `7ec25a535`，2 段各 7 CPU）：判定 VALID；20 條裡 9 條被殺、11 條存活，沒有 wrong_failure 與 stale。
  - `sel-py-` 條款突變 8 條：8/8 被殺。
  - 自動產生的 Python 突變（`selection.py`，跑 `-p test_selection.py`）12 條：1 條被殺。
  - 台帳每筆都有 `operator` 與 `line_sha`。
- 存活 11 條，在 `7ec25a535` 的臨時工作樹改跑 `-p test_selection_python.py`：9 條被殺，就是 Q7 的假漏測。剩下 2 條：
  - 等價：`selection.py:862`（`index < len` → `<=`，迴圈不會走到 `len`）；
  - 漏測：`selection.py:768`（`Cxx.target_of` 的平台判斷，#576 的邏輯）。
- 跑完刪了 `hmp-e2e` 的容器與 volume，也刪了本分支的 localcheck volume；Linux 主機只剩 `gyo-ccache`。

### 5.6 Mac 的條款突變（`clauses/`）

- 修訂 2（`d5f31762c`）：19 條 `sel-py-` 全部被殺。第一次跑 18/19：`sel-py-test-name-unknown` 存活，原因是測試的漏洞（修訂 2），補測試後被殺。
- 修訂 3（`468e1d8b3`）：全部 69 條 `sel-`（#576 的 41 條、`sel-py-` 28 條）全部被殺；`sel-demoted-first` 的 `find` 移進 `first_kept` 後，在 `f43e56ab5` 補跑也被殺。
- 第 2 輪的小修（`ef39dbae0`）：改寫與新增的 2 條被殺。
- **最終**（修訂 4，`5443cf5d4`）：全部 71 條 `sel-`（#576 的 41 條、`sel-py-` 30 條）71/71 被殺（`revision3/clauses/sel-final.*`）。
- 都在 Mac 的臨時工作樹跑，跑完來源已還原。

## 〈後續小事〉候選（主會話合併時登記到批次表）

- **C++ 測試側的不對稱**（Q1-A）：doctest 案例、include 圖、fixture 仍在 Chooser，Python 的在語言物件。另含 D2：`touched` 用 `fixture_ignored_*`、command 型的 `is_fixture` 用另一套規則，`CMakeLists.txt` 在兩條路徑上的判斷相反。觸發條件「下一個語言物件」或「下次動 `touched`／`touch_source`」。
- **catalog 不算 command 型的 fixture**（修訂 1；CMake 的一半由修訂 3 撤回）：前提是沒有被突變命令跑到的測試讀真的清單檔（find 檢查卡的 `mutation.catalogs_at_head` 讀 HEAD，不受突變影響）。觸發條件「新增讀 repo 真實清單檔的測試時」。
- **selection.py 的 Python 部分被 target_of 指向 test_selection.py，產生假的漏測**（Q7）：同一份檔分給兩個測試模組測時，`target_of` 只取一條（`test_<檔名>.py` 優先），另一個模組測的那一半記成存活。Linux 端到端 12 條裡 9 條是這類。觸發條件「台帳裡這類假漏測超過 20 條，或下次動 `target_of` 的排序時」。N 取 20 的理由：一次端到端就出了 9 條；20 條約是兩次改到 `selection.py` 的 Python 部分，表示這不是偶發，再來看要不要改排序（例：取所有直接 import 它的測試模組）。
- **降權的範圍**（D3-B）：里程碑全量時，看關鍵字常數與參數預設值的有用率，再決定降權範圍。觸發條件「下一次里程碑全量」。
- **上限不分語言公平分配**（Q6）：混合 PR 裡誰被切照 10.8 的分層與 `operator_order`，不保證每個語言都有突變跑到。觸發條件「台帳或選取檔出現某個語言的改動行全被切掉的 PR」。
- **:219 突變 runner 收斂**：本批不做。本批之後，`authority_scan.py` 的改動行會產生自動突變，經主 runner 跑它的 unittest；但 `tests/common/authority_scan/mutations.json` 仍由它自己的 runner 跑、不進台帳，觸發條件「`authority_scan` 的突變進台帳、或被 `container_run` 跑」不成立。供主會話判斷。
