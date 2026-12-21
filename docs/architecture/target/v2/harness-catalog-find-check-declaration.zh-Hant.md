<!-- batch: v8-arch-gyo2-harness-catalog-find-check -->
# 事前宣告：突變清單的 `find` 在 head 剛好一次的檢查（`harness-catalog-find-check`，2026-12-22）

狀態：草稿，交主會話審。行號以 master `c03511856` 為準。改 L1 的判定，規則類（`tests/common/mutation/`、`build/ci/`、`tests/common/*/run_mutations.py`）：合併等使用者說「合併」。

## 0. 出處與核心

- **使用者的核心**（原話，12-22）：「照建議，開 find 檢查卡」。
- **起因**：改了程式卻沒改突變清單的 PR 照樣合併，CI 抓不到，要等之後某次選取碰到才報錯；連續兩批：
  - #576 修了 5 條（被 `f797235d3`、`ec0ac4808`、`fc88e011d` 弄舊）；
  - #579 修了 #576 的 4 條 `sel-` 條款（它改寫了那些條款指向的 `selection.py`）。
- **這張卡屬於機制**（harness 的檢查）：要回答它守的是什麼契約（第 3 節）、放在哪一層（第 4 節）。
- 起點：批次表 `rebuild-batch-plan.zh-Hant.md`〈後續小事〉:450。
- 讀過：流程文件 `card-flow.zh-Hant.md`；#576 dev_log `2026_12_21_gyo2_harness_mutation_select.zh-Hant.md`〈缺陷〉（Windows 的 120 s 與 git 程序數）、〈HEAD 上 `find` 對不到的清單條目〉；#579 宣告 `harness-mutation-python-declaration.zh-Hant.md`（`origin/pr-579` `7ec25a535`）第 6、8 節。

## 1. 分類、分工、估時

- **上段**：改 L1 的判定（新的必過檢查），也改 L1 的範圍判斷（Q1-B 時）。規則類。
- 模型／檔位（navigator、gearbox）：
  - 實作者：本卡 Opus／high。
  - 設計審查：Opus／high（對照本宣告）。
  - 純淨 Code Review：Opus／high。這是 Tool，不是 Engine 的機構（navigator〈純粋な Code Review〉）。
  - 檢證者：Opus／high（第 12 節的改判定檢證）。
  - 問「合併」前的敵對式檢查：Opus／high，只給成果物與原始要求。
  - 子代理都明示模型與檔位，不繼承。兩份審查排在最後一次 L1 之前（流程文件第 3 節）。
- **P8 估時**（實作＋測試＋審查與處置＋驗證，不含等 L1、等使用者）：**8～12 h**。
  - 檢查本體與 CLI 1 h；單元測試 1.5 h；CMake 0.2 h；Q1-B 的 `ci_scope.py` 與測試 1 h；Q2-A 的 `authority_scan` 0.7 h；條款突變與 Mac 執行 1 h；第 11 節的驗證（含 #579 的 head、修之前的兩個 commit）1 h；文件（dev_log、機制台帳一列、宣告修訂）1.5 h；兩份審查與處置 1.5～2.5 h；敵對式檢查 0.5 h；本機檢查與 L1 的處置 0.5 h。
  - Q1-A 減 1 h；Q2-B 減 0.5 h、Q2-C 減 0.7 h。
- **時間盒**（流程文件 4.4）：實作不填，靠停止條件。只有一項量測性質的工作：L1 的 Windows 上新的 CTest 若超過 30 s（停止條件 3），查原因的時間盒 1 h，超過 1.5 h 停下回報四件事。
- **不用 Linux 主機**：檢查與條款突變都是 Python（command 型），Mac 跑得了；Linux 由本機檢查的 Linux 段（`ctest -L cpu`）與 L1 跑到。

## 2. 現況（重算，不照主會話的數字）

腳本與輸出：主 checkout `build/evidence/v8-arch-gyo2-harness-catalog-find-check/recount.py`、`recount-declaration.txt`。讀法照 `catalogs.catalogs_at`（`ls-tree` 一次、`cat-file --batch` 一次），每條照 runner 的 `find_replace.mutate()` 判，`authority_scan` 的 `file` 以清單所在目錄為基準（它的 runner 是 `DIRECTORY / mutant["file"]`，`tests/common/authority_scan/run_mutations.py:53`）。

```
commit                          清單  帶 find 的條目  不是一次
c03511856（master）              97      6246            0
7ec25a535（#579 的 head）        97      6265            0
845071a7e（#576 合併前的 master） 97      6205            5   ← #576 修的那 5 條，一條不差
d5f31762c（#579 修 find 之前）    97      6265            4   ← #579 修的那 4 條 sel-，一條不差
```

- 每條條目都有 `file` 與 `find`（6246／6246）；command 型 703 條、帶 `platforms` 的 191 條，也都有 `find`。
- 主會話算到的 18 條，全是 `authority_scan` 的 `file`（`authority_scan.py`、`authority_scan_rules.json`）被當成 repo 根目錄下的路徑；照它自己的基準都剛好一次。主會話數 95 份清單、我數 97 份（`catalogs.is_catalog`：檔名 `*mutations*.json` 且有 `mutants` 列表）；差的 2 份沒有追。
- 所有被引用的 blob 都沒有 CRLF（`uses_crlf` 為假）；CRLF 只會出現在 Windows 的 checkout。
- 27 份清單在 `docs/` 底下（`docs/architecture/**/scripts/*mutations*.json` 等），`ci_scope.py` 把 `docs/` 當文件（`build/ci/common/ci_scope.py:21`、`:45-52`）。

## 3. 契約（(a)）

**每份清單的每條條目，runner 在這個 checkout 上做 `find_replace.mutate(檔案的位元組, find, replace)` 都不會 `Stale`，也找得到檔案。**

- 判定直接呼叫 `find_replace.mutate()`，和 runner（`tests/common/mutation/run_mutations.py:383-385`、`tests/common/authority_scan/run_mutations.py:53-56`）同一個呼叫，不另寫計數。CRLF 的處理因此和 runner 一字不差；以後 `mutate()` 改了語意，檢查自動跟著。
  - 不加 `occurrences()` 之類的函數：`find_replace.py` 的 `if uses_crlf(original):` 等三行是 #579 那份 `runner_mutations.json` 的 `find`（`mr-crlf-not-detected`、`mr-replace-not-translated`、`mr-mixed-as-crlf`），多寫一處就變成兩次。
- **讀 checkout 的檔，不讀 blob**（和 brief 寫的 `cat-file --batch` 不同，理由）：
  1. runner 讀的就是 checkout 的檔（`path.read_bytes()`）。L1 的 Windows 若是 CRLF 的 checkout，檢查會實際走 `mutate()` 的 CRLF 分支，不靠 `find_replace.py` 檔頭那段等價論證；檢查的輸出印出幾個檔是當 CRLF 讀的，L1 的 log 上看得到。
  2. 和其他測試一致：ctest 測的是工作樹裡的程式，不是 HEAD。本機改了清單還沒 commit，跑 ctest 看到的是改過的那份。
  3. 讀內容不開 git 程序（(d)）；只用一次 `git ls-files -z` 列出受追蹤的清單（`-z`：非 ASCII 路徑，#576 的 A2）。
  - 代價：工作樹上正在被突變的檔會被當成過期。所以檢查不能被任何突變命令跑到（第 10.1 節第 2 點）。
- 「head」：L1 在 PR 的 merge commit 上跑，就是合併後 master 的樣子；流程文件 5.2 要求最後一輪 L1 的 base 等於 master 的 tip。所以 #576、#579 那種「別的 PR 改了程式」的情形，在後合併的那個 PR 的 L1 上被抓到。
- 檔案不存在、條目缺 `file`／`find`／`replace`（runner 會 `KeyError`）、清單不是合法 JSON，也算不通過。

## 4. 放哪一層：L1（不放本機檢查的一段）

- **L1 的 CTest**（`mutation.` 前綴、標籤 `cpu`、TIMEOUT 120 s）。理由：
  1. 會出事的是「別的 PR 改了程式」。只有 L1 在 merge commit 上跑；本機檢查只看分支自己的 head，抓不到合併之後才過期的。
  2. 三個平台都跑，Windows 的 CRLF checkout 也驗到（第 3 節第 1 點）。
  3. 本機檢查的 Linux 段本來就跑 `ctest -L cpu`（`build/ci/local/local_check.py:473`），不用另加一段、不用另一份實作、機制台帳不用多一個本機檢查的列。
  4. master 的 push run 也跑，master 上有過期的會立刻看到。
- **本機檢查另加一段**：不做。抓的東西是 L1 的子集（只看分支 head、只在 Mac／Linux），又要改 `local_check.py`（hook 的規則程式）。
- L1 不跑的情形見第 6 節（Q1）。

## 5. 平台與自備 runner 的清單（(b)）

- **`platforms`**：不分平台，每條都查。`platforms` 限制的是 runner 在哪裡「跑」，條目的 `find` 仍要對得上：檔在每個平台的 checkout 都在，內容只差換行，`mutate()` 已經處理。不查的話，只在 Windows 跑的條目在 Linux／macOS 永遠沒人看。
- **command 型、`expect_build_failure`**：一樣查；runner 對它們也先 `mutate()`。
- **自備 runner 的清單（`tests/common/authority_scan/mutations.json`，18 條）**：它的 `file` 以清單目錄為基準，其他 96 份以 repo 根目錄為基準。**交 Q2**：

  > **Q2**：`authority_scan` 清單的路徑基準怎麼處理？
  > - **A（建議）**：改成 repo 根目錄基準。18 條的 `file` 前面加 `tests/common/authority_scan/`；它的 runner 改成 `REPOSITORY / mutant["file"]`（一行），檔頭說明跟著改。檢查不用特例。改完在 Mac 跑它的 runner，18 條都要 killed（〈後續小事〉:314 記的是 18/18）。
  > - B：檢查認得「自備 runner 的清單（`catalogs.own_runner`）以清單目錄為基準」。不動 `authority_scan`，但檢查裡寫死別支 runner 的慣例。
  > - C：不查自備 runner 的清單（和 `selection.py` 一樣跳過，列出來）。這 18 條沒人看。
  >
  > 建議 A：拿掉特例的原因，而不是在新的地方再記一次特例（AGENTS §2-2）。A 的弱點：沒有測試守它的 runner 用哪個基準；但基準錯了 runner 會在 `read_bytes()` 丟例外，不會靜默。這 18 條沒有 `guards`，改 `file` 只進主會話核對清單（流程文件 5.1），屬「跟著程式改寫」。

## 6. `docs/` 底下的清單與 L1 的範圍（Q1）

- `ci_scope.py` 判「只改 `docs/`」的 PR 不跑 L1，PR 內後來只改 `docs/` 的 commit 也沿用之前的 L1（`build/ci/common/ci_scope.py:45-52`、`:108`）。27 份清單在 `docs/` 底下：只改這些清單的 PR，檢查不會跑。
- 數字：2026-10-01 以來 master 上動到清單的 78 次合併，只改 `docs/` 的 0 次。這條缺口至今沒有實際發生過。

  > **Q1**：`docs/` 底下的清單，L1 要不要當成「不是文件」？
  > - A：不改 `ci_scope.py`。缺口登記到〈後續小事〉，觸發條件「第一個只改 `docs/` 底下清單的 PR」。
  > - **B（建議）**：`ci_scope.is_documentation` 對清單回 false（`catalogs.is_catalog`，用路徑載入 `tests/common/mutation/catalogs.py`，和 `authority_scan` 載入 `find_replace.py` 的做法一樣，不再寫一份 `*mutations*.json`）。只改這種清單的 PR 會跑一整輪 L1。
  >
  > 建議 B：清單是 runner 要執行的測試資料，不是文件；`ci_scope.py:20` 的註解「只碰這些目錄的改動不會影響任何原生建置」講的是建置；清單不進建置，卻是 L1 的檢查要讀的輸入。代價只落在很少見的 PR 上（近 78 次 0 次）。這是收緊（第 12 節）。

## 7. 和 AGENTS §3「誤用を防ぐためのガードは足さない」（(c)）

- **判斷：這是驗證測試資料本身是否有效，不是防誤用的守衛。**
  - 突變清單的每一條是一個測試：「把這段程式改成這樣，這個測試要失敗」。`find` 對不上時，這個測試根本沒有在測任何東西；runner 報 `stale`，選取報錯，但都要等有人去跑它。這和「測試檔編譯不過，L1 就紅」是同一類：檢查的是測試能不能成立，不是程式的使用方式。
  - 它不約束 Engine 的作者怎麼寫程式，也不擋任何 Engine 的 API 用法。§3 的守衛指的是在產品或 Engine 裡加「防止寫錯」的檢查，那會把設計鎖回舊形狀（流程文件第 3 節第 4 項）；這個檢查只要求「宣稱存在的測試要真的存在」。
  - 失敗的歸屬變對：現在是改程式的 PR 合併、下一張碰到的卡被擋（#576 被 3 個別人的 commit 擋、#579 被自己的改動擋）。檢查之後，擋在造成它的 PR 上。
- **反面的論點**（寫出來給審查看）：它抓的情形是「改程式的人忘了改清單」，可以說是在防人疏忽。我不採：被擋的不是錯的程式，而是失效的測試；同類的先例是 Bevy 的 CI 檢查每個 example 都有 metadata（`bevy/tools/build-templated-pages/src/examples.rs:56-60`，`.github/workflows/ci.yml:427-445`），失敗時告訴人跑哪個命令更新（`.github/workflows/ci-comment-failures.yml:82`）。那也是「repo 裡兩份資料要一致」的檢查，不是 API 的守衛。
- 兩份審查請照流程文件第 3 節第 4 項再看一次這個判斷。

## 8. 速度（(d)）

- git 程序：檢查本體 1 次（`git ls-files -z`）。內容全部讀檔，同一個檔只讀一次。
- 參考：用 `cat-file --batch` 的重算腳本在 Mac 上 1.1 s（含 6246 次 `mutate()`）。
- Windows：#576 量到的倍率約 4.6 倍（相對 Mac），估 5 s 內。單元測試用暫存目錄、不建 git repo，只有 CLI 的一條測試建一個暫存 repo（約 5 次 git）。
- 每個 CTest 各自 120 s（#576 拆成 `mutation.<module>` 之後）；新的檢查與它的單元測試是兩個 CTest，不和別的模組分時間。
- Windows 上新的 CTest 超過 30 s 就停（停止條件 3）。

## 9. 失敗訊息（(e)）

範例（實際文字在實作時定，項目不少於這些）：

```
2 mutation catalog entries cannot be applied to this checkout (find_replace.mutate):
  docs/architecture/target/v2/scripts/net_mutations.json  wg-pause-skipped:  find is in engine/modules/net/src/Replication.cpp 0 times, not once
  tests/common/mutation/runner_mutations.json  sel-x:  tests/common/mutation/gone.py is not in the checkout
Rewrite the entry's find and replace to the current code, or retire the entry, in this change.
checked 97 catalogs, 6246 entries, 1234 files (0 read as CRLF)
```

- 每列：清單的路徑、條目的 id、檔案、出現幾次（或「不在 checkout」「缺 `find`」「不是 JSON」）。
- 依清單、id 排序，所有不通過的一次列完，不在第一條就停。
- 最後一行是統計，通過時也印（L1 的 log 上看得到查了多少、幾個檔是 CRLF）。

## 10. 產出

### 10.1 檢查（`tests/common/mutation/`）

- `catalog_finds.py`（新）：
  - 純函數：給 `{清單路徑: 清單文字}` 與讀檔的函數，回傳不通過的條目；路徑基準照 Q2 的結果。
  - `main()`：`git ls-files -z` 列出受追蹤的清單，讀檔、判定、印第 9 節的訊息，不通過結束碼 1。
  - 清單的定義用 `catalogs.is_catalog`、`catalogs.catalogs_in`（只 import，不改 `catalogs.py`）。
- `test_catalog_finds.py`（新）：合成資料，不讀 repo 真的清單。LF、CRLF、混合換行；0 次、2 次；缺檔；缺欄位；壞 JSON；帶 `platforms` 的照查；command 型照查；訊息含清單、id、次數；全部列完不中途停；CLI 在暫存 git repo 上的結束碼與訊息。
- `CMakeLists.txt`：另加一條 `add_test(NAME mutation.catalogs_at_head COMMAND python -B catalog_finds.py)`，標籤 `cpu`、TIMEOUT 120。
  1. 檔名刻意不叫 `test_*.py`：`runner_mutations.json` 的 109 條命令是 `unittest discover -s tests/common/mutation -p test_*.py`。若讀真清單的檢查被它們跑到，每個突變都會讓自己的 `find` 消失，檢查跟著失敗，存活就被記成 `wrong_failure`（第 3 節的代價）。
  2. 同一個理由也維持 #579 宣告第 8 節的前提（「catalog 與 CMake 建置檔不算 command 型命令的 fixture，前提是沒有測試直接讀 repo 裡真的 catalog」）：真清單只被這條直接跑腳本的 CTest 讀，沒有突變命令會跑到它（現有的 `ctest` 型命令都帶 `-R` 指名，第 2 節的掃描裡沒有一條對得上 `mutation.catalogs_at_head`）。
- 不改：`find_replace.py`（第 3 節）、`catalogs.py`、`selection.py`、`runner_mutations.json`、`select.json`、`test_selection*.py`（Python 卡的檔）、`README.md`（#579 在改；檢查的說明寫在 `catalog_finds.py` 檔頭與 CMake 註解）。

### 10.2 Q1-B：`build/ci/common/ci_scope.py`

- `is_documentation(path)`：`docs/` 底下、且不是清單。
- `tests/common/ci/test_ci_scope.py`：只改 `docs/` 底下清單的改動是 L1；清單＋`.md` 一起也是 L1；只改 `.md` 照舊 docs-only。

### 10.3 Q2-A：`tests/common/authority_scan/`

- `mutations.json` 18 條的 `file` 改成 repo 根目錄基準；`run_mutations.py` 改 `REPOSITORY / mutant["file"]` 與檔頭的說明。

### 10.4 條款突變（新清單 `tests/common/mutation/catalog_finds_mutations.json`）

`runner_mutations.json` 由 Python 卡在改，不加進去，另開一份（先例：`tests/common/ci/cold_store_mutations.json`、`harness_hooks_mutations.json`）。前綴 `cf-`，`guards` 寫本宣告的節號。候選（實作時定 `find`）：

- `cf-stale-ignored`（3）：`Stale` 被吞掉 → 0 次、2 次的測試要失敗。
- `cf-missing-file-ignored`（3）：缺檔跳過。
- `cf-raw-count`（3）：不呼叫 `mutate()`、直接數原始位元組 → CRLF 檔的多行 `find` 的測試要失敗。
- `cf-platform-skipped`（5）：跳過帶 `platforms` 的條目。
- `cf-first-only`（9）：第一條不通過就停。
- `cf-no-count`（9）：訊息不含次數。
- `cf-untracked-listed`（10.1）：列清單不用 `ls-files`（改成檔案系統的 glob，會讀到未追蹤的檔）——實作時看寫不寫得出會被殺的形式，寫不出就不加，在 dev_log 寫理由。
- `cs-catalog-is-docs`（6，Q1-B）：`is_documentation` 不排除清單。
- Q2-A 不加突變：`authority_scan` 的 runner 沒有自己的測試，基準錯了會丟例外（第 5 節）；證據是改完的 18/18 killed。

### 10.5 文件

- dev_log `docs/dev_logs/2026_12_22_gyo2_harness_catalog_find_check.zh-Hant.md`（同一變更）。
- 機制台帳 `harness-mechanism-ledger.zh-Hant.md` 加一列（會擋的機制）：
  - 為什麼加：#576 的 5 條、#579 的 4 條。
  - 量什麼：L1 上這條 CTest 擋下的次數（PR 數）、其中不是清單過期的（誤擋）次數。
  - 退役條件：清單不再用文字 `find` 定位（例：改成由工具從程式產生）時。
- 批次表〈後續小事〉、HANDOFF 由主會話在合併時改（流程文件 5.3 第 8 步）；我在 dev_log 列出要改的列。

## 11. 和 Python 卡（#579）的分工與合併順序

- 不動的檔見 10.1。會碰同一個目錄（`tests/common/mutation/`）但不同檔；`CMakeLists.txt` #579 沒有改。
- **確認方法**：
  1. 現在：#579 的 head `7ec25a535` 上 0 條不通過（第 2 節）。
  2. 交合併前：在一個臨時工作樹上把本分支與 #579 當時的 head 合起來（`git merge --no-commit`，不 push、不留 commit），跑 `python3 -B tests/common/mutation/catalog_finds.py` 與本批的單元測試，輸出存證據目錄。臨時工作樹用完照教訓移除（先列出忽略檔）。
  3. **本卡先合併**：#579 跟上主線之後的 L1 會跑這條檢查（它也要照流程文件 5.2 跟上，因為本批改了程式）。
  4. **#579 先合併**：本卡跟上主線（fetch＋merge，只在最後一輪 L1 之前一次），L1 在合併後的樹上跑。
- 這條檢查讀真清單：#579 宣告第 8 節的前提仍成立（10.1 第 2 點）。我會把這一點寫在 dev_log，主會話視需要轉給 Python 卡。

## 12. 驗證（檢證者 Opus／high）

1. 單元測試：Mac 上 `mutation.*`、`build.ci.*`（Q1-B）、`authority_scan.selftest` 全過。
2. 檢查在四個 commit 上的結果和第 2 節相同：`c03511856`、`7ec25a535` 0 條；`845071a7e` 正好那 5 條；`d5f31762c` 正好那 4 條（在臨時工作樹上跑，輸出存證據目錄）。
3. 第 11 節第 2 點的合起來的樹。
4. 條款突變（10.4）在 Mac 全跑；存活逐條分類。不跑 Linux 主機。
5. Q2-A：Mac 上跑 `tests/common/authority_scan/run_mutations.py`，18/18 killed。
6. L1：三平台綠；Windows 上 `mutation.catalogs_at_head` 與 `mutation.catalog_finds` 的耗時記進 dev_log；檢查印出的 CRLF 檔數記進 dev_log（看 Windows 的 checkout 是不是 CRLF）。
7. **改判定的檢證**（五點，流程文件 4.4）：
   - 守的性質：每條清單條目在合併後的樹上可以被 runner 套用（第 3 節）。
   - 放寬的面：無。
   - 收緊的面：(a) L1 多一條必過的 CTest；(b) Q1-B 時，只改 `docs/` 底下清單的 PR 從不跑 L1 變成要跑；(c) Q2-A 時 `authority_scan` 的路徑寫法變了，runner 的行為不變（同一個檔）。
   - 放寬的性質由誰守：沒有放寬。
   - 證據：第 1～6 步的輸出，在主 checkout `build/evidence/v8-arch-gyo2-harness-catalog-find-check/`。

## 13. 〈後續小事〉裡等這張卡的列（行號照 `c03511856`）

- :450 find 剛好一次的檢查：**本卡**。
- :162 (a) render 的 4 條（`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`）：**已不存在，不必做**。`c03511856` 上 4 條都剛好一次；是 `8e88fa0c0`（12-17，`v8-arch-gyo2-to-master`「移行前の閘門の stale 5 条」）改寫的。(b) 已由 #576 處理。整列可標完成（主會話）。
- :196 render 突變目錄的三條基點問題：
  - `sm-linear-tonemapped`：`c03511856` 上 `find` 剛好一次，已不是 stale（條目自 `69c259daa` 沒改過，是哪個 commit 讓它又對上的沒追）。殺不殺得掉沒跑。
  - `tm-colour-space-encoded`：已由 D3 #480 解。
  - `rv-array-plane-bound` 在 Metal 是 `wrong_failure`、要不要加 `platforms`：**不做**。這是執行結果的判定（要在 Metal 上跑、附改判定的檢證），和 `find` 無關；觸發條件不變（下次動 render 突變目錄的卡）。
- :219 突變 runner 收斂：**只做路徑基準的統一（Q2-A），不併 runner**。觸發條件「`authority_scan` 的突變進台帳、或被 `container_run` 跑；或改 `plugin_removal.py`」都沒有成立；併 runner 要碰 `container_run.py`（流程文件第 10 節：不並行）與台帳。Q2-B／C 時這列完全不動。
- :210 runner 自身的突變 5 → 8：**不做**。和「收斂」同一次做，本批不併 runner。
- 順帶看到、沒有交給這張卡的：
  - :388「`authority_scan/mutations.json` 引用的檔案路徑已不存在」：記錄過時。路徑以清單目錄為基準，18 條的檔都在、`find` 都剛好一次（第 2 節；:314 也記了 18/18 killed）。Q2-A 之後兩種讀法都不會再誤會。請主會話合併時改列。
  - :176 (3) `authority_scan` 被選到時 plan 會 `KeyError`：不做（`container_run.py`）。
  - :452 (c) cat-file 解析等多份實作：本批不新增 cat-file 的解析（讀檔）。另外 `selection.span_of`（`selection.py:804-816`）自己重寫了一次 `mutate()` 的 CRLF 處理；候選後續：「`span_of` 改用 `find_replace`」，觸發條件 #579 合併後下次動 `selection.py`。

## 14. 停止條件（任一成立就停，回報主會話）

1. 合併前任何一次跑檢查，在 master、#579 的 head 或兩者合起來的樹上找到不通過的條目：不自己改那份清單（清單屬於別的批或卡），停下回報清單。
2. 需要改 Python 卡的檔（10.1 的「不改」）或 `find_replace.py`。
3. L1 的 Windows 上 `mutation.catalogs_at_head` 或 `mutation.catalog_finds` 超過 30 s（時間盒 1 h，第 1 節）。
4. 發現有突變命令會跑到讀真清單的檢查（10.1 第 1 點不成立）。
5. Q1-B 時，`test_ci_scope.py` 現有的判定有任何一條要改（新加的除外）。
6. Q2-A 時，`authority_scan` 的 runner 在 Mac 上不是 18/18 killed。
7. 估時超過 1.5 倍（18 h）。

## 15. PR 大小

`catalog_finds.py` 約 100、`test_catalog_finds.py` 約 200、CMake 約 10、條款突變約 150、Q1-B 約 40、Q2-A 約 40、文件（宣告、dev_log、台帳一列）約 450，合計約 1000 行，在 2000 行以下。不拆。

## 16. 待開卡

無。後續候選只有第 13 節的 `span_of` 一條（不開卡，進〈後續小事〉）。

## 17. 要使用者定的

- **Q1**（第 6 節）：A 不改 `ci_scope.py`、登記缺口；**B（建議）** 清單不算文件。
- **Q2**（第 5 節）：**A（建議）** `authority_scan` 改 repo 根目錄基準；B 檢查認得自備 runner 的基準；C 不查自備 runner 的清單。
- 第 3 節「讀 checkout 的檔，不讀 blob」偏離 brief 的 (d) 寫法，請主會話確認。
