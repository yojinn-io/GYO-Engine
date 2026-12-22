<!-- batch: v8-arch-gyo2-harness-catalog-find-check -->
# 事前宣告：突變清單的 `find` 在 head 剛好一次的檢查（`harness-catalog-find-check`，2026-12-22）

使用者 2026-12-22 核准動工並定 Q1-B、Q2-A（原話「照建議，Q1 選 B、Q2 選 A，核准動工」；主會話轉，依據修訂 2 `7199446ec`）；同日定 Q3-C、撤回 Q1-B（原話「照建議，Q3 選 C，撤回 Q1-B」，修訂 5）。修訂見第 18 節。行號以 master `c03511856` 為準。改 CI 的必過判定（`cross-platform.yml` 的新 job 與 gate、L1 的 CTest），規則類（`tests/common/mutation/`、`.github/workflows/`、`tests/common/ci/`、`tests/common/*/run_mutations.py`）：合併等使用者說「合併」。

## 0. 出處與核心

- **使用者的核心**（原話，12-22）：「照建議，開 find 檢查卡」。
- **起因**：改了程式卻沒改突變清單的 PR 照樣合併，CI 抓不到，要等之後某次選取碰到才報錯；連續兩批：
  - #576 修了 5 條（被 `f797235d3`、`ec0ac4808`、`fc88e011d` 弄舊）；
  - #579 修了 #576 的 4 條 `sel-` 條款（它改寫了那些條款指向的 `selection.py`）。
- **這張卡屬於機制**（harness 的檢查）：要回答它守的是什麼契約（第 3 節）、放在哪一層（第 4 節）。
- 起點：批次表 `rebuild-batch-plan.zh-Hant.md`〈後續小事〉:450。
- 讀過：流程文件 `card-flow.zh-Hant.md`；#576 dev_log `2026_12_21_gyo2_harness_mutation_select.zh-Hant.md`〈缺陷〉（Windows 的 120 s 與 git 程序數）、〈HEAD 上 `find` 對不到的清單條目〉；#579 宣告 `harness-mutation-python-declaration.zh-Hant.md`（`origin/pr-579` `7ec25a535`）第 6、8 節。

## 1. 分類、分工、估時

- **上段**：改 CI 的必過判定（新的必過檢查）；修訂 5 起也改 `cross-platform.yml` 的 gate（Q3-C），不再改 L1 的範圍判斷（撤回 Q1-B）。規則類。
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
  - 修訂 5（Q3-C）：另加約 3.5～4.5 h（job、gate、`test_workflow_gates.py`、撤回 Q1-B、條款突變、文件、對 Q3-C 的 diff 的設計審查），合計 11.5～16.5 h，在停止條件 7（18 h）之內。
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

**每份清單的每條條目，對 HEAD 上的檔做 `find_replace.mutate(檔案的位元組, find, replace)` 都不會 `Stale`，也找得到檔案。**（修訂 1：初稿寫「這個 checkout 上」，改成 HEAD，理由見下面〈讀 HEAD 的 blob〉。）

- 判定直接呼叫 `find_replace.mutate()`，和 runner（`tests/common/mutation/run_mutations.py:383-385`、`tests/common/authority_scan/run_mutations.py:53-56`）同一個呼叫，不另寫計數。CRLF 的處理因此和 runner 一字不差；以後 `mutate()` 改了語意，檢查自動跟著。
  - 不加 `occurrences()` 之類的函數：`find_replace.py` 的 `if uses_crlf(original):` 等三行是 #579 那份 `runner_mutations.json` 的 `find`（`mr-crlf-not-detected`、`mr-replace-not-translated`、`mr-mixed-as-crlf`），多寫一處就變成兩次。
- **讀 HEAD 的 blob，不讀工作樹**（修訂 1 改回 brief 的寫法；初稿讀工作樹，主會話已同意，這裡推翻自己的初稿，理由）：
  1. **假的 killed**（主會話審初稿時指出）：讀工作樹時，任何一條突變的命令只要跑到這條檢查，突變本身就會讓自己的 `find` 從工作樹消失，檢查一定失敗。`expect` 寫得寬時記成 killed、蓋掉真正的漏測；寫得窄時記成 `wrong_failure`。突變只改工作樹、不 commit（runner 寫檔、跑完還原，`run_mutations.py:381-394`），讀 HEAD 的檢查看不到它，所以檢查不會因為「別的突變」失敗。這是從原因拿掉風險，不靠「哪些命令不准跑它」的約定（第 10.1 節）。
  2. 讀 HEAD 之後，這條檢查還能殺的突變，只剩改到檢查自己（`catalog_finds.py`）或它 import 的 `find_replace.py`、`catalogs.py` 的：那是檢查真的變了，殺得合理。
  3. 和選取一致：`selection.py` 的 `check_find` 讀的也是 head 的 blob（`selection.py:953-965`）。
  4. 讀法照 brief 的 (d)：`git ls-tree -r -z --name-only HEAD` 一次、`catalogs.blobs_at` 讀清單一次、讀被引用的檔一次，共 3 個 git 程序（第 8 節）。不新寫 `cat-file` 的解析（〈後續小事〉:452 (c) 已經嫌多份）。
  - 代價 (i)：Windows 的 CRLF checkout 不再被實際走到；靠 `find_replace.py` 檔頭的等價論證（Windows 的 autocrlf 只在 blob 沒有 CR 時把每個 LF 轉成 CRLF，`mutate()` 對 CRLF 檔把 `find` 轉成 CRLF 再數，次數相同），它由 `test_find_replace.py` 守。現在 634 個被引用的 blob 都沒有 CRLF（第 2 節）。
  - 代價 (ii)：本機改了清單還沒 commit，檢查看的是 HEAD。訊息第一行印出 HEAD 的 sha，不會誤會成檢查了工作樹。L1 與本機檢查的 Linux 段都在 checkout 好的 commit 上跑，兩者沒有差別。
  - 代價 (iii)：`catalogs.blobs_at` 用 UTF-8 解碼（嚴格）。現在 634 個都能解碼；`mutate()` 收位元組，所以把文字照 UTF-8 編回去，和原本的位元組相同。
  - **不是 UTF-8 的 blob**（修訂 2，主會話要求）：算不通過，訊息寫出是哪個檔、哪些條目引用它，不跳過。`blobs_at` 一次讀全部，解碼失敗時的例外不帶路徑；所以只在這種失敗時，改成逐檔再讀一次，找出是哪幾個檔（正常時仍是一次 `cat-file --batch`）。其他檔照常判定，所有不通過的一起列出。
- 「head」：L1 在 PR 的 merge commit 上跑，就是合併後 master 的樣子；流程文件 5.2 要求最後一輪 L1 的 base 等於 master 的 tip。所以 #576、#579 那種「別的 PR 改了程式」的情形，在後合併的那個 PR 的 L1 上被抓到。
- 檔案不存在、條目缺 `file`／`find`／`replace`（runner 會 `KeyError`）、清單不是合法 JSON，也算不通過。

## 4. 放哪一層：CI 的獨立 job＋L1 的 CTest（修訂 5；不放本機檢查的一段）

- **修訂 5（Q3-C）：主要的關卡是 `cross-platform.yml` 的獨立 job `catalogs`**（10.2）：
  - ubuntu-24.04；checkout `github.sha`（pull_request 是 merge commit），`persist-credentials: false`；先跑 `test_catalog_finds.py`，再跑 `catalog_finds.py`。
  - 沒有 `needs`、沒有 `if`：每個事件都跑，包括 `ci_scope` 判成不跑 L1 的四種 PR 事件：`draft`、`docs-only`、`docs-increment`（PR 內之後只改文件的 commit，沿用之前的 L1）、`head-verified`（同一個 head 的 L1 在別次 run 跑過）；`build/ci/common/ci_scope.py:178-193`。
  - gate 的 `needs` 加上它，只接受 `success`（`failure`、`cancelled`、`skipped` 都不過）。
  - 理由：L1 不跑的事件也可能讓 `find` 過期（第 6 節）；放進 scope job（Q3-B）會讓分類 job 多一個無關的責任，失敗時 gate 只印「no tier can be judged」，又跑在較寬的權限裡（`pull-requests: read`、`checks: read`）。出處：設計審查 S1、純淨審查 3。
  - 不寫 job 層的 `permissions:`，沿用 workflow 層的 `contents: read`。
- **L1 的 CTest 保留**（使用者 Q3-C 時定）：給本機檢查 Linux 段的 `ctest -L cpu` 用，push 前就抓得到；L1 上多跑一次，約 1 s。
- 下面 1～4 是修訂 5 之前放在 L1 的理由。1、4 現在也適用於 job（merge commit、master 的 push run 都跑；1 的例外見第 12 節第 9 步〈限界〉，修訂 7）；2 的三平台只剩 L1 的 CTest；3 仍是保留 CTest 的理由。
- **L1 的 CTest**（`mutation.` 前綴、標籤 `cpu`、TIMEOUT 120 s）。理由：
  1. 會出事的是「別的 PR 改了程式」。只有 L1 在 merge commit 上跑；本機檢查只看分支自己的 head，抓不到合併之後才過期的。
  2. 三個平台都跑（修訂 1：讀 HEAD 的 blob 之後，三個平台讀到的內容相同；多平台的意義在 Windows 上 git 與 Python 的行為，例：路徑與程序）。
  3. 本機檢查的 Linux 段本來就跑 `ctest -L cpu`（`build/ci/local/local_check.py:473`），不用另加一段、不用另一份實作、機制台帳不用多一個本機檢查的列。
  4. master 的 push run 也跑，master 上有過期的會立刻看到。
- **本機檢查另加一段**：不做。抓的東西是 L1 的子集（只看分支 head、只在 Mac／Linux），又要改 `local_check.py`（hook 的規則程式）。
- L1 不跑的情形見第 6 節（Q1）；修訂 5 起由 job `catalogs` 補上。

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

- **Q2-A 不影響台帳與選取的根據**（修訂 1，主會話查、我核對過）：
  - 台帳快照 `tests/common/mutation/history/snapshot.jsonl` 裡沒有 `authority_scan` 的條目（`grep -c authority_scan` 為 0）。
  - `selection.py` 對自備 runner 的清單一律跳過：`:970-972`（`catalog_sources`，列進 `own_runner` 後 `continue`）、`:1088-1089`（`continue`）。
  - 所以改路徑基準只影響它自己的 runner；改完的 18/18 killed 就是證據（第 12 節第 5 步）。

## 6. `docs/` 底下的清單與 L1 的範圍（Q1）

- `ci_scope.py` 判「只改 `docs/`」的 PR 不跑 L1，PR 內後來只改 `docs/` 的 commit 也沿用之前的 L1（`build/ci/common/ci_scope.py:45-52`、`:108`）。27 份清單在 `docs/` 底下：只改這些清單的 PR，檢查不會跑。
- 數字：2026-10-01 以來 master 上動到清單的 78 次合併，只改 `docs/` 的 0 次。這條缺口至今沒有實際發生過。

  > **Q1**：`docs/` 底下的清單，L1 要不要當成「不是文件」？
  > - A：不改 `ci_scope.py`。缺口登記到〈後續小事〉，觸發條件「第一個只改 `docs/` 底下清單的 PR」。
  > - **B（建議）**：`ci_scope.is_documentation` 對清單回 false（`catalogs.is_catalog`，用路徑載入 `tests/common/mutation/catalogs.py`，和 `authority_scan` 載入 `find_replace.py` 的做法一樣，不再寫一份 `*mutations*.json`）。只改這種清單的 PR 會跑一整輪 L1。
  >
  > 建議 B：清單是 runner 要執行的測試資料，不是文件；`ci_scope.py:20` 的註解「只碰這些目錄的改動不會影響任何原生建置」講的是建置；清單不進建置，卻是 L1 的檢查要讀的輸入。代價只落在很少見的 PR 上（近 78 次 0 次）。這是收緊（第 12 節）。

- **修訂 5（Q3-C）：撤回 Q1-B**。`ci_scope.py` 與 `test_ci_scope.py` 照 master，不改。只改 `docs/` 底下清單的 PR 仍然不跑 L1，但 job `catalogs` 每個事件都跑，清單照樣被查。
- Q1-B 沒補到、job 補到的缺口：條目的 `file` 指向 `docs/` 底下任何檔時（不只 `.py`；修訂 6），只改那個檔的 PR 被判成只改文件、L1 跳過。現在 0 條這種條目；`docs/` 底下除了 `.md` 和清單，有 12 個 `.py`、7 個 `.txt`、6 個 `.tsv`、6 個 `.svg` 等。Q1-B 只把清單排除在文件之外，這種 PR 照樣跳過 L1；job 不看範圍，所以補得到。
- 撤回之後，`build/ci` 也不再依賴 `tests/`（10.2 原本的代價）。

## 7. 和 AGENTS §3「誤用を防ぐためのガードは足さない」（(c)）

- **判斷：這是驗證測試資料本身是否有效，不是防誤用的守衛。**
  - 突變清單的每一條是一個測試：「把這段程式改成這樣，這個測試要失敗」。`find` 對不上時，這個測試根本沒有在測任何東西；runner 報 `stale`，選取報錯，但都要等有人去跑它。這和「測試檔編譯不過，L1 就紅」是同一類：檢查的是測試能不能成立，不是程式的使用方式。
  - 它不約束 Engine 的作者怎麼寫程式，也不擋任何 Engine 的 API 用法。§3 的守衛指的是在產品或 Engine 裡加「防止寫錯」的檢查，那會把設計鎖回舊形狀（流程文件第 3 節第 4 項）；這個檢查只要求「宣稱存在的測試要真的存在」。
  - 失敗的歸屬變對：現在是改程式的 PR 合併、下一張碰到的卡被擋（#576 被 3 個別人的 commit 擋、#579 被自己的改動擋）。檢查之後，擋在造成它的 PR 上。
- **反面的論點**（寫出來給審查看）：它抓的情形是「改程式的人忘了改清單」，可以說是在防人疏忽。我不採：被擋的不是錯的程式，而是失效的測試；同類的先例是 Bevy 的 CI 檢查每個 example 都有 metadata（`bevy/tools/build-templated-pages/src/examples.rs:56-60`，`.github/workflows/ci.yml:427-445`），失敗時告訴人跑哪個命令更新（`.github/workflows/ci-comment-failures.yml:82`）。那也是「repo 裡兩份資料要一致」的檢查，不是 API 的守衛。
- 兩份審查請照流程文件第 3 節第 4 項再看一次這個判斷。

## 8. 速度（(d)）

- git 程序：檢查本體 3 次（修訂 1）：`ls-tree -r -z --name-only HEAD`、`catalogs.blobs_at` 讀清單、`catalogs.blobs_at` 讀被引用的檔。同一個檔只讀一次（現在 634 個）。
- 參考：同樣讀法的重算腳本在 Mac 上 1.1 s（含 6246 次 `mutate()`）。
- Windows：#576 量到的倍率約 4.6 倍（相對 Mac），估 5 s 內。單元測試用暫存目錄、不建 git repo，只有 CLI 的一條測試建一個暫存 repo（約 5 次 git）。（修訂 7：實際是 `Main` 類別的每條測試各建一個暫存 repo，現在 7 條。）
- 每個 CTest 各自 120 s（#576 拆成 `mutation.<module>` 之後）；新的檢查與它的單元測試是兩個 CTest，不和別的模組分時間。
- Windows 上新的 CTest 超過 30 s 就停（停止條件 3）。

## 9. 失敗訊息（(e)）

範例（實際文字在實作時定，項目不少於這些）：

```
2 mutation catalog entries cannot be applied at HEAD 1a2b3c4d5 (find_replace.mutate):
  docs/architecture/target/v2/scripts/net_mutations.json  wg-pause-skipped:  find is in engine/modules/net/src/Replication.cpp 0 times, not once
  tests/common/mutation/runner_mutations.json  sel-x:  tests/common/mutation/gone.py is not at HEAD
Rewrite the entry's find and replace to the current code, or retire the entry, in this change.
checked 97 catalogs, 6246 entries, 634 files (0 with CRLF)
```

- 第一行印 HEAD 的 sha（修訂 1：讀的是 HEAD，不是工作樹）。
- 每列：清單的路徑、條目的 id、檔案、出現幾次（或「不在 HEAD」「缺 `find`」「不是 JSON」「不是 UTF-8」）。
- 依清單、id 排序，所有不通過的一次列完，不在第一條就停。
- 最後一行是統計，通過時也印（L1 的 log 上看得到查了多少）。
- 結束碼（修訂 8）：0 通過；3 有不通過的條目（判定，同 `tools/merge_step.py` 的慣例）；其他非 0 是檢查本身出錯（1 是沒接住的例外，例：git 失敗；2 是參數錯）。修訂 8 之前，不通過是 1，和出錯分不開。

## 10. 產出

### 10.1 檢查（`tests/common/mutation/`）

- `catalog_finds.py`（新）：
  - 純函數：給 `{清單路徑: 清單文字}`、HEAD 上有的路徑、`{路徑: 內容}`，回傳不通過的條目；路徑基準照 Q2 的結果。
  - `main()`：讀 HEAD（第 3 節，3 個 git 程序）、判定、印第 9 節的訊息，不通過結束碼 1（修訂 8 改成 3，第 9 節）。
  - 清單的定義與讀法用 `catalogs.is_catalog`、`catalogs.catalogs_in`、`catalogs.blobs_at`（只 import，不改 `catalogs.py`）。
- `test_catalog_finds.py`（新）：合成資料，不讀 repo 真的清單。LF、CRLF、混合換行；0 次、2 次；不在 HEAD；不是 UTF-8 的 blob（失敗、訊息含檔名與引用它的條目，其他條目照常判定）；缺欄位；壞 JSON；帶 `platforms` 的照查；command 型照查；訊息含清單、id、次數；全部列完不中途停；CLI 在暫存 git repo 上的結束碼與訊息，以及「工作樹改了、沒 commit，結果照 HEAD」。
- `CMakeLists.txt`：另加一條 `add_test(NAME mutation.catalogs_at_head COMMAND python -B catalog_finds.py)`，標籤 `cpu`、TIMEOUT 120。檔名不叫 `test_*.py`，不讓 `unittest discover` 收進去：讀真 repo 的那一次只該由這條 CTest 跑。

#### 10.1.1 突變的命令與這條 CTest（修訂 1，主會話要求 (a)～(d)）

- **風險**：突變的命令跑到 `mutation.catalogs_at_head` 時，檢查若因「別的突變」失敗，會造成假的 killed（`expect` 寬）或 `wrong_failure`（`expect` 窄），漏測被蓋掉。
- **根上的處置**：檢查讀 HEAD 的 blob（第 3 節）。runner 的突變只在工作樹、不 commit，檢查看不到，所以不會因為別的突變失敗。讀 HEAD 之後，這條 CTest 還能讓失敗的突變只有三種檔上的：`catalog_finds.py`、`find_replace.py`、`catalogs.py`（檢查自己真的變了）。
- **(a) 哪些命令會跑到這條 CTest**（有了上面的處置，跑到也不會造成假 kill，但仍不拿它當殺突變的命令，理由是它不聚焦：它的失敗只說「某條清單對不上」，說不出是哪個性質被測到）：
  1. 直接跑腳本：`{python} … tests/common/mutation/catalog_finds.py`。修訂 5：`test_workflow_gates.py` 以 `--help` 執行它，只確認 job 指名的 CLI 在；argparse 在讀任何東西之前就結束，不做判定，所以不算；
  2. `ctest` 不帶 `-R`、帶 `-L`（例：`-L cpu`），或 `-R` 的樣式對得上 `mutation.catalogs_at_head`；
  3. `unittest discover` 不會跑到：`catalog_finds.py` 不符合 `test*.py`，`main()` 只在當腳本執行時跑。
- **(b) `cf-` 條款的命令一律是 `test_catalog_finds.py` 的單元測試**（`{python} -B -m unittest discover -s tests/common/mutation -p test_catalog_finds.py`），不是這條 CTest。
- **(c) 和 #579 選取的關係**（#579 的檔不動，做法交主會話與 Python 卡協調）：
  - 現況（`f43e56ab5`，修訂 3）：自動突變的 `target_of` 只取 `unittest discover` 型的 CTest（4.1 第 5 點：直接跑腳本的 CTest 不當候選），所以 `catalog_finds.py` 的自動突變會跑 `mutation.catalog_finds`（單元測試），不會跑這條。`tests_run_by` 認得腳本命令（4.1，Q3），但只影響「清單條目的命令跑這支腳本」的情形，現在 0 條。
  - 4.1 第 5 點寫的是「先不做」的限界，將來可能取消。我的建議：**不必另加排除**，因為讀 HEAD 之後跑到也不會假 kill（上面）；只靠聚焦排序就不會選它（單元測試模組 `test_catalog_finds.py` 直接 import `catalog_finds.py`，照 4.1 第 2 點優先）。
  - 若主會話或 Python 卡仍要明文排除，做法：`select.json` 加 `not_killers`（CTest 名稱的 fnmatch 樣式，現在一條 `mutation.catalogs_at_head`），`target_of` 跳過這些 CTest，`tests_run_by` 對跑到它們的命令回 None。這要改 `select.json` 與 `selection.py`，屬 Python 卡或之後動 `selection.py` 的卡。
- **(d) 驗證**：第 12 節第 8 步。
- **掃描**（證據 `scan_commands.py`、`scan-commands-revision1.txt`）：`c03511856`、`7ec25a535`、`f43e56ab5`（Python 卡工作樹的最新 commit）上，所有 command 型條目（703／722／731 條，其中 `ctest` 命令 40 條）沒有一條符合 (a) 的 1、2。`ctest` 命令都帶 `-R`，指名 `kernel.compile_fail_sample`、`sdl_gpu.linkage_refuses_*` 等。

- 不改：`find_replace.py`（第 3 節）、`catalogs.py`、`selection.py`、`runner_mutations.json`、`select.json`、`test_selection*.py`（Python 卡的檔）、`README.md`（#579 在改；檢查的說明寫在 `catalog_finds.py` 檔頭與 CMake 註解）。

### 10.2 CI 的 job `catalogs` 與 gate（修訂 5，Q3-C；原本的 Q1-B 撤回）

- `.github/workflows/cross-platform.yml`：
  - 新 job `catalogs`，放在 `scope` 之後、`l1` 之前；內容見第 4 節。
  - gate：`needs: [scope, catalogs, l1, quick]`；env 加 `CATALOGS_RESULT: ${{ needs.catalogs.result }}`。script 在 scope 的判斷之後、L1／Quick 的迴圈之前判 `CATALOGS_RESULT`：不是 `success` 就記錯誤、`status=1`；L1／Quick 照常判完，一起回失敗。
- `tests/common/ci/test_workflow_gates.py`：
  - gate 的 `needs` 斷言兩處（gate 的測試、snapshot 的測試）都加上 `catalogs`。
  - gate 的 env 斷言加 `CATALOGS_RESULT`。
  - 實跑 gate script 的測試，案例多一個維度 `catalogs`。現有案例配 `success`；另加兩組：L1、Quick「選中且成功」，以及「沒選、skipped」（只改文件的事件）。每組各配 catalogs 的四種結果；期望值加上 `catalogs == "success"`。
  - 新測試 `test_catalog_find_check_runs_on_every_event_at_the_tested_commit`：
    - job 沒有 `needs`、`permissions`；job 和它的 step 都沒有 `if`、`continue-on-error`（修訂 6：step 層也鎖），`runs-on: ubuntu-24.04`；
    - checkout 是 `github.sha`、`persist-credentials: false`；
    - 單元測試的 step 排在檢查的 step 之前，兩個 step 的命令逐字比對；
    - `catalog_finds.py --help` 的結束碼是 0。
  - 不用改：權限表的測試（沒有 job 層的 `permissions:`）、action 固定 sha 的測試（checkout 用同一個 sha）。
- 撤回 Q1-B：`build/ci/common/ci_scope.py`、`tests/common/ci/test_ci_scope.py` 還原成 `c03511856`（`git diff c03511856` 為空）。原本的內容（`ci_scope` 用路徑載入 `catalogs.is_catalog`，A／B／C 的比較）見 `88aa33b7b` 的這一節。

### 10.3 Q2-A：`tests/common/authority_scan/`

- `mutations.json` 18 條的 `file` 改成 repo 根目錄基準；`run_mutations.py` 改 `REPOSITORY / mutant["file"]` 與檔頭的說明。

### 10.4 條款突變（新清單 `tests/common/mutation/catalog_finds_mutations.json`）

`runner_mutations.json` 由 Python 卡在改，不加進去，另開一份（先例：`tests/common/ci/cold_store_mutations.json`、`harness_hooks_mutations.json`）。前綴 `cf-`（檢查本體）、`cw-`（workflow，修訂 5），`guards` 寫本宣告的節號。命令一律是單元測試（10.1.1 (b)）：`cf-` 用 `test_catalog_finds.py`，`cw-` 用 `tests/common/ci` 的 `test_workflow_gates.py`。候選（實作時定 `find`）：

- `cf-stale-ignored`（3）：`Stale` 被吞掉 → 0 次、2 次的測試要失敗。
- `cf-missing-file-ignored`（3）：不在 HEAD 的檔跳過。
- `cf-not-utf8-skipped`（3，修訂 2）：不是 UTF-8 的檔被跳過 → 上面那條單元測試要失敗。
- `cf-worktree-read`（3，修訂 1）：讀工作樹而不讀 HEAD → 「工作樹改了、沒 commit」的測試要失敗。
- `cf-raw-count`（3）：不呼叫 `mutate()`、直接數原始位元組 → CRLF 檔的多行 `find` 的測試要失敗。
- `cf-platform-skipped`（5）：跳過帶 `platforms` 的條目。
- `cf-first-only`（9）：第一條不通過就停。
- `cf-no-count`（9）：訊息不含次數。
- ~~`cs-catalog-is-docs`（6，Q1-B）：`is_documentation` 不排除清單。~~（修訂 5：隨 Q1-B 撤回，刪掉。）
- 修訂 5（Q3-C）的 `cw-`，file 都是 `.github/workflows/cross-platform.yml`：
  - `cw-gate-ignores-catalogs`（4、10.2）：gate 不管 catalogs 的結果都過。
  - `cw-gate-skip-passes`（4、10.2）：gate 只擋 `failure`，`skipped`、`cancelled` 也過。
  - `cw-gate-not-wired`（4、10.2）：gate 的 env 沒有 `CATALOGS_RESULT`。
  - `cw-gate-not-waiting`（4、10.2）：gate 的 `needs` 沒有 `catalogs`。
  - `cw-job-follows-l1`（4、6、10.2）：job 加上 `needs: scope` 與 L1 的 `if`，L1 跳過時它也跳過。
  - `cw-job-check-dropped`（4、10.2）：job 不再跑檢查（改成 `--help`）。
  - 修訂 6（Q3-C 的設計審查 S1）：
    - `cw-step-check-softened`（4、10.2）：檢查的 step 加 `continue-on-error: true`，檢查失敗時 job 照樣 success。
    - `cw-step-check-conditional`（4、10.2）：檢查的 step 加 `if`，只在 push 跑。
  - 修訂 7（敵對式檢查）：
    - `cw-step-check-conditional-first-key`（4、10.2）：檢查的 step 以 `- if:` 開頭（S2）。
    - `cw-step-check-shell-noop`（4、10.2）：檢查的 step 加 `shell: true {0}`，命令不執行，結束碼 0（S2 的 nit）。
    - `cf-docs-catalogs-dropped`（3、6）：不查 `docs/` 底下的清單（S3）。
    - `cf-commit-ignored`（9）：`--commit` 被忽略，一律查 HEAD（N1）。
- Q2-A 不加突變：`authority_scan` 的 runner 沒有自己的測試，基準錯了會丟例外（第 5 節）；證據是改完的 18/18 killed。

### 10.5 文件

- dev_log `docs/dev_logs/2026_12_22_gyo2_harness_catalog_find_check.zh-Hant.md`（同一變更）。
- 機制台帳 `harness-mechanism-ledger.zh-Hant.md` 加一列（會擋的機制）：
  - 為什麼加：#576 的 5 條、#579 的 4 條。
  - 量什麼：job `catalogs` 擋下的 PR 數（其中 L1 沒跑的事件幾次）、其中不是清單過期的（誤擋）次數（修訂 6，和台帳一致；修訂 5 之前是 L1 上這條 CTest 擋下的次數）。
  - 退役條件：清單不再用文字 `find` 定位（例：改成由工具從程式產生）時。
- 批次表〈後續小事〉、HANDOFF 由主會話在合併時改（流程文件 5.3 第 8 步）；我在 dev_log 列出要改的列。

### 10.6 合併步驟：`tools/merge_step.py catalogs`（修訂 8）

- 守的缺口：第 12 節第 9 步〈限界〉。兩個 PR 各自的 merge commit 都通過，合併起來卻會留下過期的 `find`；只改文件的 commit 照流程文件 5.2 可以沿用 L1，沒有任何一次 CI 看過合併後的樹。
- 做法：
  - `merge_step.py catalogs --base origin/master --head <head>`：
    - 先跑 `git merge-tree --write-tree`。不乾淨（衝突或 git 出錯）就結束碼 1：那是合併條件 4 的事，不是這一步的判定。
    - 再對寫出的樹跑目標 repo 自己的 `tests/common/mutation/catalog_finds.py --tree <tree>`，和 CI 的 job 是同一支、同一種格式的訊息。
    - 結束碼：3（判定）照傳；0 通過；其他都是 1（工具出錯）。
  - 用子程序呼叫，不 import：比照 `cold-store` 呼叫 `tools/cold_store.py`。`tools/` 也不因此依賴 `tests/`（設計審查 S1 的顧慮）。
  - `catalog_finds.py` 加 `--tree`，和 `--commit` 二選一；訊息寫「at tree <id>」。
  - 不通過的結束碼改成 3（第 9 節），`merge_step` 才分得出「有過期的條目」和「檢查跑不起來」（Python 沒接住的例外，結束碼也是 1）。
- 流程文件：5.2 補「沿用的前提之一是這一步通過」與它守的缺口；5.3 第 1 步加這一條命令。
- 測試（`tests/common/ci/test_merge_step.py` 的 `CatalogsTests`，合成 repo；檢查的三支檔在建好分支之後才複製進去，不進任何 commit）：
  - 情境：程式 PR 在文件 PR 之前分出去、改了 X；文件 PR 在 `docs/scripts/` 的清單加了指向 X 的條目，先合併。
    - 兩邊單獨檢查都通過。
    - `catalogs` 結束碼 3，訊息有那一列。
  - 每條都剛好一次 → 0。
  - 合併有衝突 → 1。
  - 檢查跑不起來（少了 `catalogs.py`）→ 1。
  - `test_catalog_finds.py`：`--tree` 讀指定的樹；git 出錯是例外，不是判定。
- 條款突變（修訂 8）：
  - `cf-tree-ignored`；
  - `cf-verdict-is-one`；
  - `ms-catalogs-head-only`（只查 head，不查合併後的樹）；
  - `ms-catalogs-error-is-verdict`；
  - `ms-catalogs-conflict-passes`。
  - 另有 3 條 `cf-` 跟著程式改寫：`cf-commit-ignored`、`cf-docs-catalogs-dropped`、`cf-worktree-read`。

## 11. 和 Python 卡（#579）的分工與合併順序

- 不動的檔見 10.1。會碰同一個目錄（`tests/common/mutation/`）但不同檔；`CMakeLists.txt` #579 沒有改。
- **確認方法**：
  1. 現在：#579 的 head `7ec25a535` 上 0 條不通過（第 2 節）。
  2. 交合併前：在一個臨時工作樹的臨時分支上，把本分支與 #579 當時的 head merge 起來（檢查讀 HEAD，所以要有這個 merge commit；不 push，用完刪掉分支），跑 `python3 -B tests/common/mutation/catalog_finds.py` 與本批的單元測試，輸出存證據目錄。臨時工作樹用完照教訓移除（先列出忽略檔）。
  3. **本卡先合併**：#579 跟上主線之後的 L1 會跑這條檢查（它也要照流程文件 5.2 跟上，因為本批改了程式）。
  4. **#579 先合併**：本卡跟上主線（fetch＋merge，只在最後一輪 L1 之前一次），L1 在合併後的樹上跑。
- #579 宣告第 8 節的前提（「catalog 不算 command 型命令的 fixture，前提是沒有測試直接讀 repo 裡真的 catalog」）：這條檢查就是讀真 catalog 的測試，但它只由 `mutation.catalogs_at_head` 跑、讀的是 HEAD，沒有突變的命令會跑到它（10.1.1 的掃描）；catalog 被改時重跑「命令會跑到它的突變」不會多抓到什麼。所以那條前提在實質上仍成立，字面上不成立。建議 Python 卡把那條限界改寫成「沒有被突變命令跑到的測試讀真 catalog」，由主會話轉。

## 12. 驗證（檢證者 Opus／high）

1. 單元測試：Mac 上 `mutation.*`、`build.ci.*`（修訂 5：`test_workflow_gates.py`；`test_ci_scope.py` 照 master）、`authority_scan.selftest` 全過。
2. 檢查在四個 commit 上的結果和第 2 節相同：`c03511856`、`7ec25a535` 0 條；`845071a7e` 正好那 5 條；`d5f31762c` 正好那 4 條（在臨時工作樹上跑，輸出存證據目錄）。
3. 第 11 節第 2 點的合起來的樹。
4. 條款突變（10.4）在 Mac 全跑；存活逐條分類。不跑 Linux 主機。
5. Q2-A：Mac 上跑 `tests/common/authority_scan/run_mutations.py`，18/18 killed。
6. L1：三平台綠；Windows 上 `mutation.catalogs_at_head` 與 `mutation.catalog_finds` 的耗時記進 dev_log。修訂 5：job `catalogs` 綠、它的耗時，以及 gate 的 summary 有「Mutation catalog finds: passed.」，也記進 dev_log。
7. 讀 HEAD 的證據：在 Mac 上把一條條目指向的檔改掉、不 commit，檢查照樣通過；commit 之後才失敗（單元測試也守這一點，`cf-worktree-read`）。
8. **#579 合併之後**（主會話要求 (d)）：在合起來的樹上對 `catalog_finds.py` 跑一次 change 選取（`selection.py`，範圍是本批的改動），列出每條選到的突變的命令，確認沒有一條是 10.1.1 (a) 的 1、2；同時重跑 10.1.1 的掃描。輸出存證據目錄。#579 晚於本卡合併時，這一步改在 #579 合併後由我補跑（本卡尚未封存時）或交主會話記成後續。
9. **改判定的檢證**（五點，流程文件 4.4；修訂 5 重寫，比較對象是 master `c03511856`）：
   - **守的性質**：每條清單條目，在 CI 測的 commit 上都能被 runner 套用（第 3 節）。CI 測的 commit：PR 是 merge commit，master 是 push 的 commit，手動 run 是被選的 ref。
   - **放寬的面**：相對 master，無。`ci_scope.py`、`test_ci_scope.py` 和 master 相同，L1 的範圍判斷沒有變。
     - 相對修訂 4 的本分支：撤回了「只改 `docs/` 底下清單的 PR 要跑 L1」。它守的性質（這種 PR 的清單會被查）改由 job `catalogs` 守，範圍更大（下面 (a)）。
   - **收緊的面**：
     - (a) 新的必過 job `catalogs`，每個事件都跑，gate 只接受它的 `success`。L1 不跑的四種 PR 事件（`draft`、`docs-only`、`docs-increment`、`head-verified`，第 4 節）現在也會被擋。修訂 5 之前（Q1-B），只有「只改 `docs/` 底下清單」的 PR，以及 PR 內之後只改這種清單的 commit 會被擋，而且 draft 時不擋（修訂 6）。
     - (b) L1 多一條必過的 CTest `mutation.catalogs_at_head`（三平台）。
     - (c) Q2-A：`authority_scan` 的路徑寫法變了，runner 的行為不變（同一個檔）。
   - **放寬的性質由誰守**：沒有放寬。`docs/` 底下的缺口現在由 job `catalogs` 守：條目的 `file` 指向 `docs/` 底下任何檔時（現在 0 條；`docs/` 底下有 12 個 `.py` 等），只改那個檔的 PR 被判成只改文件、L1 跳過；job 不看範圍，照樣跑，gate 擋下。
     - 守「過期的 find 被放行」的：gate 的實跑測試（catalogs 不是 `success` 就失敗，含「沒選、skipped」的組）、`test_catalog_find_check_runs_on_every_event_at_the_tested_commit`（job 和 step 都沒有 `if`、`continue-on-error`，檢查的命令逐字比對）。突變：`cw-gate-*`、`cw-step-*`、`cw-job-check-dropped`。
     - 守「只改文件的 PR 被誤擋」的（修訂 6，設計審查 N1：job 跟著 L1 跳過時，gate 會擋而不是放行）：同一條 job 測試（job 沒有 `needs`、`if`）。突變：`cw-job-follows-l1`。
   - **限界**（修訂 7 改寫，敵對式檢查 S1）：
     - pull_request 的 merge commit 是事件發生當時的。master 之後又前進，要到 PR 的下一個事件或 master 的 push run 才會再查。
     - 對 L1，流程文件 5.2 補上了這一點：master 新加的 commit 動到程式，就要跟上主線再跑一次。
     - 對這條檢查，5.2 的例外「master 新加的 commit 只動文件，可以沿用」**不成立**。
       - 情境：只改文件的 PR 在 `docs/` 底下的清單加條目，指向程式檔 X（`docs/` 底下有 27 份清單）；同時另一個程式 PR 改了 X。兩個 PR 各自的 merge commit 都通過。文件 PR 先合併，程式 PR 照 5.2 沿用、直接合併後，master 上就有過期的 `find`。
       - 反過來也一樣：只改文件的 PR 改了某條條目指向的 `docs/` 底下的檔。
       - 敵對式檢查在合成的 repo 上重現過：兩個 merge commit 都通過，兩個都合併之後不通過。
     - 後果：master 的 push run 會抓到。但在修好之前，之後每個 PR 的 job `catalogs` 都會紅，包括無關的 PR。
     - branch protection 是 `strict: false`，GitHub 不要求 PR 在合併前跟上 master。
     - 處置：修訂 7 交主會話；主會話判 (b)，由本卡做（修訂 8、10.6）。合併前 `merge_step.py catalogs` 對合併後的樹跑同一個檢查，流程文件 5.2 把它列為沿用 L1 的前提之一。
   - **證據**：第 1～8 步的輸出，在主 checkout `build/evidence/v8-arch-gyo2-harness-catalog-find-check/`。修訂 5 的部分：`red/test_workflow_gates-q3c-before.txt`（先失敗的 3 條）、`clause-mac-q3c.log`／`.jsonl`（18/18）、`scan-commands-q3c.txt`。修訂 6 的部分：`red/s1-step-continue-on-error-before-fix.txt`（step 層的 `continue-on-error` 改法下，測試照樣通過）、`red/s1-step-continue-on-error-after-test.txt`（改了測試之後失敗）、`clause-mac-q3c-review.log`／`.jsonl`。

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
4. 發現有突變的命令會跑到 `mutation.catalogs_at_head`（10.1.1 (a) 的 1、2），或第 12 節第 8 步選到這種命令。
5. ~~Q1-B 時，`test_ci_scope.py` 現有的判定有任何一條要改（新加的除外）。~~ 修訂 5：`test_workflow_gates.py` 現有的判定，除了 gate 的 `needs`、env 與案例要加上 catalogs 以外，有任何一條要改。
6. Q2-A 時，`authority_scan` 的 runner 在 Mac 上不是 18/18 killed。
7. 估時超過 1.5 倍（18 h）。
   - 修訂 8 時估上限可能超過（合計約 13.5～19 h），已回報。
   - 主會話 12-22 判斷繼續，理由：
     - 超出的部分來自使用者定的 Q3-C 與主會話加的 (b)，都是範圍擴大，不是做錯重來；
     - 剩下的工作範圍是定的：跟上 master、第 12 節第 8 步、local_check、最後一次 L1、合併前報告。
   - 之後若又有新的範圍擴大，就停下回報。實際時數記在 dev_log。

## 15. PR 大小

`catalog_finds.py` 約 100、`test_catalog_finds.py` 約 200、CMake 約 10、條款突變約 150、Q1-B 約 40、Q2-A 約 40、文件（宣告、dev_log、台帳一列）約 450，合計約 1000 行，在 2000 行以下。不拆。修訂 5：Q1-B 的 40 行拿掉；workflow 與 `test_workflow_gates.py` 約 70、`cw-` 突變約 120、宣告與 dev_log 約 100，合計仍在 1500 行以下。

## 16. 待開卡

無。後續候選（不開卡，進〈後續小事〉）：
- 第 13 節的 `span_of` 一條。
- `catalogs.blobs_at` 回傳文字（UTF-8 解碼）；檢查要位元組，現在照 UTF-8 編回去（第 3 節代價 (iii)）。觸發條件：下次動 `catalogs.py`（和 :452 (c) 同一次）。
- 10.1.1 (c) 的 `not_killers`，只在主會話或 Python 卡要明文排除時。

## 17. 要使用者定的

- **Q1**（第 6 節）：A 不改 `ci_scope.py`、登記缺口；**B（建議）** 清單不算文件。（修訂 5：Q3-C 撤回 B。）
- **Q3**（修訂 5）：A 維持 L1 的 CTest＋Q1-B；B 在 scope job 加一步；**C（建議）** 獨立 job＋gate、撤回 Q1-B。使用者定 C。
- **Q2**（第 5 節）：**A（建議）** `authority_scan` 改 repo 根目錄基準；B 檢查認得自備 runner 的基準；C 不查自備 runner 的清單。
- 主會話：第 3 節修訂 1 推翻了初稿「讀工作樹」（主會話已同意的那一點），改回 brief 的「讀 HEAD 的 blob」，請確認。

## 18. 修訂

### 修訂 1（2026-12-22，主會話審初稿之後）

主會話同意結構、契約與放在 L1；Q1-B、Q2-A 照建議交使用者。要求補四點，處理如下：

1. **檢查被拿來當殺突變的命令、造成假 killed**：
   - 第 3 節：改成讀 HEAD 的 blob。突變只在工作樹，檢查看不到，假 kill 從原因拿掉。這推翻初稿的「讀工作樹」，代價寫在第 3 節。
   - 第 10.1.1 節：(a) 會跑到它的命令；(b) `cf-` 用單元測試；(c) 和 #579 選取的關係與 `not_killers` 的做法（建議不必加）；掃描 0 條。
   - 第 10.4 節加 `cf-worktree-read`；第 12 節加第 7、8 步；停止條件 4 改寫。
   - 第 11 節：#579 宣告第 8 節的前提，字面上不成立、實質上成立，建議 Python 卡改寫那條限界。
2. **Q2-A 的根據**：第 5 節加台帳快照與 `selection.py:970-972`、`:1088-1089`。
3. **Q1-B 的依賴方向**：第 10.2 節寫出 A／B／C 的比較與選 A 的理由，請設計審查看。
4. **第 13 節**：主會話同意；:162(a)、:388 由主會話合併時改。

其他跟著改的：第 8 節（git 程序 3 次）、第 9 節（訊息印 HEAD 的 sha）、第 16 節（後續候選）。估時不變（8～12 h）。

主會話 12-22 同意修訂 1：確認推翻初稿的「讀工作樹」；(c) 不加 `not_killers`；#579 那條限界的改寫由主會話轉給 Python 卡。

### 修訂 2（2026-12-22，主會話）

- 不是 UTF-8 的 blob 要失敗、寫出檔名，不跳過：第 3 節代價 (iii) 之後加一段；10.1 的單元測試加一條；10.4 加 `cf-not-utf8-skipped`。估時不變。

### 動工前核准（2026-12-22）

- 使用者原話：「照建議，Q1 選 B、Q2 選 A，核准動工」（主會話轉）。依據：修訂 2（`7199446ec`）。
- Q1-B：`ci_scope` 不把清單當文件（第 6 節、10.2）。Q2-A：`authority_scan` 改 repo 根目錄基準（第 5 節、10.3）。

### 修訂 3（2026-12-22，實作時的增減；詳細在 dev_log〈和宣告不同的地方〉）

- 第 8 節：git 程序 4 個（多一次 `rev-parse`，訊息才印得出 HEAD 的 sha）。
- 第 10.2 節：`ci_scope.py` docs-increment 的訊息「outside docs/」不改（現有測試斷言這段文字，停止條件 5）；登記〈後續小事〉候選。
- 第 10.4 節：條款突變 11 條（加 `cf-field-unchecked`、`cf-not-utf8-unnamed`）；「未追蹤的清單不讀」由單元測試守，沒有突變。
- 第 10.1.1 節的掃描：第一版腳本把 `test_catalog_finds.py` 也當成跑檢查本體，誤報 10 條；改成比對檔名，結果 0 條。

### 修訂 4（2026-12-22，兩份審查之後；處置見 dev_log〈審查〉）

- 10.1：`Check` 類別改成純函數 `check()`，回傳 frozen 的 `Result`；清單層級的失敗（不是 JSON、不是 UTF-8）在同一處產生（純淨審查 2、6，設計審查 N1）。
- 第 9 節：清單層級的失敗 `mutant` 為 `None`；沒有 `id` 的條目以「`#N`」（第 N 條）表示（純淨審查 5）。
- 10.3：`authority_scan` 的 runner 用 `catalogs.REPOSITORY`，不再自己寫 `parents[2]`（純淨審查 7）。
- 10.4：條款突變 13 條（加 `cf-catalog-not-utf8-dropped`、`cf-no-id-unnamed`）。
- 10.2 理由 3 的先例寫錯，改正（設計審查）。
- 設計審查 S1（在 CI 的獨立 job 跑，可拿掉 Q1-B）推翻使用者定的 Q1-B，交主會話與使用者（Q3）；定了之前照現行（Q1-B）。

### 修訂 5（2026-12-22，Q3）

- 使用者原話：「照建議，Q3 選 C，撤回 Q1-B」（2026-12-22，主會話轉）。Q3 出自設計審查 S1 與純淨審查 3（dev_log〈審查〉）。
- 主會話指示：
  - 檢查改成獨立的 CI job（ubuntu、checkout `github.sha`、跑 `catalog_finds.py`）；
  - gate 的 `needs` 加上它，並檢查它的結果；
  - 拿掉 Q1-B 的 `ci_scope` 改動、它的測試，以及 `cs-catalog-is-docs`；
  - CTest 保留，給本機檢查的 `ctest -L cpu` 用；
  - 改判定的檢證五點重寫；
  - 補條款突變：gate 不檢查這個 job 的結果時，`test_workflow_gates` 要失敗。
- 改的節：
  - 檔頭；
  - 第 1 節（上段的說明、估時另加 3.5～4.5 h）；
  - 第 4 節（job 為主、CTest 保留）；
  - 第 6 節（撤回 Q1-B、`docs/` 底下 `.py` 的缺口）；
  - 10.1.1 (a) 1（`--help` 不算）；
  - 10.2（整節改寫）；
  - 10.4（刪掉 `cs-`、加 `cw-` 6 條）；
  - 第 12 節第 1、6、9 步；
  - 停止條件 5；
  - 第 15、17 節。
- 我在 Q3 的建議之外多做的：
  - job 先跑檢查自己的單元測試。理由：只改文件的事件沒有別的地方跑這些測試，壞掉的檢查不能靜默通過；比照 scope job 先跑 `tests/common/ci` 再分類。
  - `cw-` 除了「gate 不檢查結果」（`cw-gate-ignores-catalogs`、`cw-gate-not-wired`、`cw-gate-not-waiting`），還加了「skipped 也過」與 job 的兩條（`cw-job-follows-l1`、`cw-job-check-dropped`）。

### 修訂 6（2026-12-22，Q3-C 的設計審查之後；Opus／high，報告在證據目錄 `review-design-q3c.md`）

- 結論：沒有 blocker。
- S1（should）：`test_workflow_gates.py` 只鎖 job 層的 `if`、`continue-on-error`；step 層加上它們，檢查失敗或被跳過時 job 仍是 success、gate 放行，測試卻照樣通過。我在本機重現過（證據 `red/s1-step-continue-on-error-before-fix.txt`）。
  - **改**：job 測試對整個 job 禁止任何縮排的 `if:` 與 `continue-on-error`（10.2）。
  - 10.4 加 `cw-step-check-softened`、`cw-step-check-conditional`。
- N1：`cw-job-follows-l1` 守的是「誤擋」，不是「放行」。**改**第 12 節第 9 步的說法。
- N2：`docs/` 底下的缺口不只 `.py`。**改**第 6 節、第 12 節第 9 步。
- N3：Q1-B 也擋 docs-increment 裡的清單改動。**改**第 12 節第 9 步 (a)。
- N4：
  - 10.5「量什麼」**改**成和台帳一致；
  - `catalog_finds.py` 檔頭的 docstring **改**成寫出 CI job 與 CTest 兩處。
- N5（scope 失敗時，summary 不記 catalogs 的結果）：**不改**。gate 的判定照樣正確；scope 失敗時，既有的寫法也不判 L1、Quick。

### 修訂 7（2026-12-22，問「合併」前的敵對式檢查之後；Opus／high，只給成果物與原始要求，報告在證據目錄 `review-adversarial.md`）

- 結論：沒有 blocker。漏抓方向上，判定和 runner 一致。
- S1（合併順序）：流程文件 5.2 的「只動文件可以沿用」，對這條檢查不成立（第 12 節第 9 步〈限界〉）。
  - **改**宣告的說法。原本寫「和 L1 相同」，不精確。
  - 規則本身不在本卡的檔裡，**交主會話**。建議二選一：
    - 5.2 寫明「master 新加的 commit 動到 `*mutations*.json`，或動到任何條目指向的檔，就不能沿用」；
    - 或在 `merge_step.py` 合併前，對 `git merge-tree` 的結果跑一次 `catalog_finds.py --commit`（約 1 s）。
- S2：job 的測試沒鎖住 `- if:` 開頭的 step 與 `shell:`。我在本機重現過：用 `- if:` 改法，測試照樣通過。**改**：
  - `(?m)^\s+(?:-\s+)?(?:if|shell):` 都不准；
  - job 的 step 必須正好是 checkout、單元測試、檢查三個，中間不能插 step（例：`git checkout` 到別的 commit）。
  - 補突變 2 條。
- S3：沒有測試確保 `docs/` 底下的清單被查。**改**：`Main` 加一條 `docs/` 深處的清單；補突變 `cf-docs-catalogs-dropped`。
- N1（`--commit` 沒有測試）：**改**，加測試與突變 `cf-commit-ignored`。
- N2：比 runner 嚴的兩處（不是 UTF-8、`./` 開頭的路徑），現在都是 0 個實例。**改** `catalog_finds.py` 的 docstring 寫明；不改行為。不是 UTF-8 的那處，已有〈後續小事〉候選。
- N3（git 出錯時 traceback，結束碼和「有過期條目」一樣是 1）：**不改**。（修訂 8 推翻：`merge_step` 要分得出兩者，不通過改成 3。）
  - traceback 寫出了是哪個 git 指令失敗，CI log 上分得出來。
  - 對 gate 來說，兩者都該擋。
  - 台帳已經把「讀檔或 git 的錯誤」算成誤擋來量。
- N4（CTest `mutation.catalogs_at_head` 沒有測試或突變守）：**不改**。主要的關卡是 CI job，CTest 只是讓本機檢查在 push 前先抓到。
- N5：dev_log 的數字補上是哪個 commit 的、第 8 節的說法：**改**。dev_log 的「待補：L1」在最後一輪 L1 後補。
- 條款突變 24 條（`cf-` 14、`cw-` 10），Mac 24/24 killed（`clause-mac-adversarial.log`）。

### 修訂 8（2026-12-22，主會話判 S1 的改法）

- 主會話的判斷：選 (b)，在本卡做。主會話說明這是流程改善，沒有推翻使用者的決定，由主會話判。
- 主會話的理由：
  - (a) 要人判斷「新加的 commit 是否動到條目指向的檔」，這本來就要讀清單才判得出來，容易漏；
  - (b) 在合併前的樹上跑同一個檢查，和本卡的機制是同一套，契約「master 上每條都剛好一次」才補得完整；
  - 放在本卡，機制和它在合併步驟上的那一段在同一個 PR 裡，審查一次看完。
- 主會話的要求：
  1. `merge_step.py` 加一步，對 `git merge-tree --write-tree origin/master <head>` 的結果跑檢查，不通過時結束碼非 0，訊息和 CI 同一種格式；`--commit` 只吃 commit 的話，加 `--tree`。
  2. 先寫失敗的測試，用合成 repo 重現情境，並補條款突變。
  3. 流程文件 5.2 補一句。
  4. 本修訂；〈後續小事〉候選那一列改成「本卡已做」。
  5. 估加的時數。
- 做法見 10.6。和要求不同或多做的：
  - 結束碼：不通過從 1 改成 3（第 9 節），修訂 7 的 N3 也因此推翻。理由：Python 沒接住的例外也是 1，`merge_step` 要分得出來。
  - 流程文件 5.3 第 1 步也加了這條命令。5.2 只寫前提的話，合併步驟裡沒有地方實際去跑它。
- 用新的步驟對真 repo 跑（`merge-step-catalogs-real.txt`）：
  - 第一次跑，抓到我這次的重構弄舊了自己清單裡的 3 條（`cf-commit-ignored`、`cf-docs-catalogs-dropped`、`cf-worktree-read`），已跟著程式改寫；
  - 改寫後 0 條，約 0.9 s。
- 條款突變 29 條（`cf-` 16、`cw-` 10、`ms-` 3），Mac 29/29 killed（`clause-mac-merge-step.log`）。先失敗的測試：`red/merge-step-catalogs-before.txt`。
- 估時：(b) 另加約 2～2.5 h：實作與測試 1.5 h、文件 0.5 h，加上 local_check 的處理。合計約 13.5～19 h；上限可能超過停止條件 7 的 18 h，回報主會話。
