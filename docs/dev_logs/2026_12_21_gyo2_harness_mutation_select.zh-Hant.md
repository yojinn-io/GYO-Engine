<!-- batch: v8-arch-gyo2-harness-mutation-select -->
# 2026-12-21 harness 調整：依改動選突變（`v8-arch-gyo2-harness-mutation-select`）

宣告：`docs/architecture/target/v2/harness-mutation-select-declaration.zh-Hant.md`（使用者 12-21 核准動工：Q1-B、Q2-A；實作中使用者定 Q3-A、Q4-B，主會話判 Q5-A；修改見宣告第 12 節，實作時的修訂見第 13 節）。規則類。實作者：本卡 Opus／high。

證據目錄：本卡工作樹的 `build/evidence/v8-arch-gyo2-harness-mutation-select/`（合併前由主會話複製到主 checkout）。

## 實作

- **選取模組 `tests/common/mutation/selection.py`**（原寫 `select.py`，會蓋掉標準庫的 `select`，宣告第 13 節）：
  - 四種來源 line、entry、test、auto（宣告 4.1、4.3）；上限與四層取捨（4.4）；沿用（4.5）；Q2-A 刪掉的名字（只在 `docs/` 與突變清單以外找）。
  - 測試目標的對應（Q3-A）：在 head configure 過的建置目錄下寫 codemodel-v2 的 query、重跑一次 cmake、讀 reply；測試執行檔讀 CMake 寫的 `CTestTestfile.cmake`（見下面的缺陷）。
  - 預設值放 `tests/common/mutation/select.json`（係數 7、算進上限的副檔名、運算子順序、有用率門檻 20、自動產生的 timeout 900 s、測試目錄名）。
- **`container_run.py`**：`plan` 預設 scope `change`，加 `--build-dir`、`--cmake`、`--clause`、`--no-reuse`；`--base-ref` 預設讀 `refs/remotes/origin/HEAD`，沒設就停（(c)）；自動產生的清單放進 `plan.json` 的 `generated`，seed clone 之後寫進 `build/mutation-select/auto_mutations.json`，段照一般清單跑；`classify` 的重跑帶著它；自前 runner 的清單在所有 scope 都排除並列出（(a)）。
- **`run_mutations.py`**：`--selection FILE`（和 `--only` 互斥；審查前是 `--changed-since BASE`，Q8-A 改掉）只跑選取檔裡這份清單的 id，每條印出理由；台帳的 `operator`、`line_sha` 取自條目；清單頂層有 `name` 時台帳以它當 `catalog`。
- **共用的 helper** 放在葉模組 `tests/common/mutation/catalogs.py`（`is_catalog`、`catalogs_at`、doctest 的篩選拆分、`own_runner`、`default_base_ref`、選項定義）；`container_run.py start` 把它和 `container_run.py` 一起送進容器（審查前放在 `container_run.py`，Q7-A 改掉；宣告第 13 節）。
- **清單修正**：(b) `od-win-connreset-on` 的 `platforms` `windows` → `win32`（收緊：原本哪裡都跳過，改後在 Windows 跑；但 Windows 上未執行（沒有 Windows 本機），會不會被殺掉留待里程碑的全量執行確認）；〈後續小事〉:162(b) 兩份清單 `description` 的 `python3 -I -B` → `python3 -B`（只改說明）。
- **速度**：#510 的選取原本 240 s，其中 Q2-A 的逐名 `git grep` 152 s、逐檔 `git show` 20 s。改成一次 `git grep -l` 加一次 `cat-file --batch` 讀字、常駐一個 `cat-file --batch` 讀 blob、萬用字元的 regex 快取之後，重放每個 PR 8～18 s（含讀建置模型與舊選取，整支 20～30 s）。

## 實作中的停止與決定

- **Q3、Q4**（12-21，停止條件 9）：只讀 git 的 CMake 文字解析解不出約兩成的產品檔（`cmake_probe.txt`）。使用者定 Q3-A（File API）、Q4-B（沒測試的列出不報錯）。
- **Q5**（12-21，停止條件 9）：規則（2）「直接相依的測試執行檔取名字第一個」在 595 個檔裡有 378 個選到應用程式的 smoke test。主會話判 Q5-A：取遞移相依最少的，同數取名字。照 Q5-A 仍在測試目錄外的 37 個檔列在 `target_choice.txt`，plan 的摘要與 `plan.json` 的 `outside_tests` 會列出。

## 審查（三份都是 Opus／high；報告在證據目錄）

- 純粹的 Code Review（`review-pure.md`，`pure-code-reviewer`，只給範圍 `183ab3bd9..bd83d2ef7` 的 `tests/common/mutation/`）：Tool，不是 Engine 的機構，照 navigator 用 Opus。
- 設計審查（`review-design.md`）：對照宣告與方案 10.x。
- 檢證者（`verifier.md`、`verifier/`）：用實際資料確認判定變更的說明（第 5 節第 2、3 步的「舊選、新不選」與停止條件）。
- 索引：`review-index.md`（每條指摘的處置）。主會話 12-21 判 Q7-A、Q8-A、Q10、Q11、Q12，F1、F2、S1、A1 照提案修；Q6、Q9 交使用者，使用者 12-21 定 Q6-A（card-flow 第 4.3 節改在本 PR）、Q9-A 最小版（`selection.py` 的語言物件 `Cxx`）。處置都寫在宣告第 13 節〈審查後的修訂〉。
- 缺陷 F1、S1 與審查指出的行為差異（F2、Q10、Q11、Q12）都先寫失敗的測試（修之前在 `test_selection.py` 失敗：沿用不是空的、順序沒變、自備 runner 被報錯），再修。

### 第 2 輪：差異審查（`bd83d2ef7..fe980bb50`，主會話 12-22 要求；card-flow 第 3 節要審查排在最後一次 L1 之前）

- 範圍：第 1 輪之後加進來的程式（`e9cdd0611` 起的非 merge commit；merge `97ab7436e` 帶進來的 master 只有文件，不在範圍）。
- 純淨 Code Review（`review-pure-2.md`，`pure-code-reviewer`，Opus／high，prompt 只寫範圍與檔案清單）：Tool，不是 Engine 的機構，照 navigator 用 Opus。
- 設計審查（`review-design-2.md`，Opus／high）：對照宣告第 13 節的修訂與本 dev_log〈缺陷〉。
- 處置（主會話 12-22 判 Q1、Q2，其餘照提案）：
  - 改程式（各先寫失敗的測試，見〈缺陷〉）：A1 條款層的條目落在改動行上也算涵蓋那一行（兩份都指出）；A2 `ls-tree -z`（純淨審查；審查者說會丟 `TypeError`，查證後是靜默略過）。
  - 只改文件：宣告第 9、11 節的 5 條加註「已由第 13 節取代」；第 13 節 F2 那句照程式改寫（沿用與 S1 都用 linux，target 是否存在看 Mac 的建置；Q2：S1 維持用 linux，限界寫清楚）；Q9-A「選取只經由它」改成「自動產生這一側只經由它」；Q11 照程式改寫；Q10 補「條款層也交給沿用」；`operator_order` 註明只擋拼錯、漏寫＝停用；本 dev_log 5.6 補 `sel-base-ref-fallback`。
  - 不改，理由：
    - runner 不核對選取檔的 `head`（純淨審查列高，設計審查列不需處理）：AGENTS §3「不加防誤用的 guard」；台帳記的是在這個 head 實際跑的結果，結果本身不是假的。
    - `target_of` 移出語言物件（純淨審查）：「四個點」含 `target_of` 是使用者 12-21 的 Q9-A 決定。
    - G12 的 `unasked` 改成 `REQUIRE(!asked())`（純淨審查）：只是可讀性。
  - 列進〈後續小事〉候選：見下面〈後續小事〉的 8 條（platform 由 BuildModel 自己帶，與 7 條重構）。

## 缺陷（照「重現 → 失敗的測試 → 修」）

- **只 configure 的建置目錄沒有測試執行檔**：`ctest --show-only=json-v1` 省略執行檔還不存在的測試的 command（413 條裡 311 條），測試執行檔變成 0 個；重放時被「清單引用的 target 也算測試執行檔」蓋住，`file_api_check.py` 才看出來。先寫 `CTestFiles` 兩條失敗的測試，再改成順著 `subdirs` 讀 `CTestTestfile.cmake`、用 File API 的 `artifacts` 對 target（`e22a01708`）。
- **沿用的測試依賴執行它的機器**（push 前的 `local_check`，Linux 的 `mutation.runner` 失敗）：`Reuse` 的台帳寫死 `macos-arm64`，`test_a_result_of_an_earlier_head_stands_where_nothing_it_depends_on_changed_since` 的選取卻用預設的 `sys.platform`。F2（只沿用同一平台的結果）之後，在 Linux 上沒有東西可沿用。重現就是那次 Linux 的失敗（`build/evidence/local-check/logs/6f92e39941c2…/logs/ctest.log`，主 checkout）。這個測試要守的是「沒改到的才沿用」，和平台無關，所以兩次選取都明確傳 `platform="darwin"`，和 F1、F2 的測試一樣。判定不變，只是不再看是哪台機器在跑。
- **`mutation.runner` 在 Windows 的 L1 逾時**（#576 的 run 50839912524：Timeout 120.79 s；linux 和 macos 通過）：不是偶發，是本批讓測試變長。
  - 主會話比過耗時：master（push run 50817183572）Windows 83.53 s、macOS 9.83 s、Linux 4.48 s；#576 macOS 20.04 s（約 2 倍）、Linux 4.91 s。master 上 Windows 已用掉上限的七成。
  - 我量了每個模組開的 git 程序數（本機 Mac）：`test_selection` 864 次（新）；`test_container_run` 405 → 711 次；`test_ledger` 567 次（不變）。全部 229 條在本機 67 s，master 約 30 s。Windows 開程序慢，所以差最多。
  - 原因：`catalogs.catalogs_at` 對每份清單各開一次 `git show`（真的 repo 有 97 份），本批新增的 plan 測試又多叫了幾次。
  - 修法（治本，不提高 TIMEOUT）：
    - `catalogs_at` 改成 `ls-tree` 一次加 `cat-file --batch` 一次（`blobs_at`），解析抽成 `catalogs_in`。`test_container_run` 711 → 39 次（21.5 s → 1.9 s），`test_ledger` 567 → 183 次（16.9 s → 6.0 s）。
    - `selection.py` 的 `Repository._catalogs` 改用已經開著的檔案清單和 `cat-file --batch`，不再自己開 git。
    - `test_selection.py` 的暫存 repo 不再跑兩次 `git config`，作者改在 commit 時用 `-c` 給。`test_selection` 864 → 644 次（25 s → 19 s）。
  - 結果：全部 229 條在本機 30.6 s，回到 master 的水準。
  - 行為不變的檢查：新舊 `catalogs_at` 在 `HEAD`、`183ab3bd9`、`f88256cff`、`acae64c75` 的結果完全相同；#521、#510 重放（`--snapshot 183ab3bd9`）的輸出和之前完全相同（舊的在 `replay-before-speedup/`，這次的輸出 `replay521-speedup.txt`、`replay510-speedup.txt`）。
  - 失敗的測試：逾時本身就是失敗的 CTest（`mutation.runner`），沒有另寫計時的測試。
  - 重跑 L1（run 50852046230，`f9b34cc41`）：Windows 還是逾時（120.03 s），但被砍之前跑完的條數從 194 條增加到 223 條（共 229 條；上一輪的 log 是 `l1-windows-50839912524-failed.log`）。照下面兩條缺陷處理。
- **Windows 上 `test_selection` 有 2 條真的失敗，被逾時蓋住**（run 50852046230 的 `CTestFiles.test_every_add_test_reachable_through_subdirs_is_read_with_its_arguments_unescaped` 和 `Reply.test_targets_sources_dependencies_and_the_executables_tests_run_are_read`；run 50839912524 也有前一條，只是被砍時一起消失；主會話先指出，log 在主 checkout 的 `l1-windows-50852046230.log`）。
  - 原因在測試資料，不在實作：fixture 用 f-string 把暫存的建置目錄原樣寫進 CMake 的引號參數。Windows 上這個目錄是 `C:\Users\RUNNER~1\AppData\Local\Temp\tmpXXX`，`ctest_tests` 照 CMake 的規則解讀反斜線跳脫，`\U` 等的反斜線被吃掉，`\t` 變成 tab。CMake 自己寫的路徑是正斜線（同一份 log 裡 CMake 產生的路徑，如 `D:/a/GYO-Engine/GYO-Engine/build/target/_build/ci-windows`）；路徑裡真的有反斜線時，CMake 也會寫成 `\\`。所以實作的讀法是對的，fixture 寫了 CMake 不會寫的東西。
  - 重現（Mac）：`win-ctest-repro-mac.txt`（同一行不跳脫是錯的值，照 CMake 跳脫就對）；`win-ctest-repro-backslash-tmpdir.txt`（把 `TMPDIR` 設成名稱含反斜線的目錄，`f9b34cc41` 的這兩條在 Mac 上照樣失敗，改好之後通過）。
  - 修法：`test_selection.py` 加 `quoted`，照 CMake 寫引號參數的方式跳脫（`\`、`"`、`$`），兩個 fixture 都用它。`CTestFiles` 的 fixture 另外固定放一個 Windows 形式的參數（`-DW=C:\b\t$x`），所以 Mac 和 Linux 也會檢查到。判定（期望值）沒變；只把測試資料改成 CMake 實際會寫的樣子，再加一個參數。
- **`Repository.close()` 沒有關 `cat-file --batch` 的 stdout**（L1 的 `ResourceWarning: unclosed file` 在 `selection.py:146`；主會話指出）。Mac 上也重現得了（`python3 -B -m unittest test_selection.Cap` 印出同一個警告）。程序已經 `wait()` 過，沒有留下子程序；留下的是每個 Repository 一個讀端的 fd，要等垃圾回收才關。
  - 先寫失敗的測試 `Closing.test_a_closed_repository_leaves_no_pipe_of_its_git_open`（關閉後 `gc.collect()`，不能有 `ResourceWarning`；修之前失敗：`['unclosed file <_io.BufferedReader name=5>']`），再把 `close()` 改成 `communicate()`（關 stdin、讀完、等待、關 stdout）。修了之後整份 `test_selection` 沒有這個警告。
- **`mutation.runner` 一個 CTest 跑 8 個模組，共用 120 s**：上面那次加速之後，Windows 還是在第 223 條被砍，連實際耗時都看不到。
  - 估計：Windows 在 120 s 內跑完的部分，Mac 約 26 s（約 4.6 倍）；照這個倍率，Windows 上 `test_selection` 單獨約 88 s、`test_ledger` 約 28 s，其餘都在 10 s 內。`test_selection` 每條測試平均開 11.6 次 git（649 次：diff 112、ls-tree 107、rev-parse 103、add 101、commit 101、init 52、cat-file 52…），再刪幾次也只會從 88 s 降到 75 s 左右，不是根本的解法。
  - 修法：照 `tests/common/ci/CMakeLists.txt`（`d9506d702`，同樣的原因）改成每個測試模組一個 CTest（`mutation.<module>`，8 個），每個仍是 TIMEOUT 120 s、標籤 `cpu`，跑的內容和原本 discover 對那個檔跑的一樣。ctest 會平行跑，L1 的報告會直接列出每個模組的耗時。
  - 判定的變化（五點）：(a) 守的性質：卡住或失控的測試在 120 s 被砍。(b) 放寬的面：8 個模組加總不再有 120 s 的上限。(c) 收緊的面：每個模組各自受 120 s 限制（`test_selection` 不再和其他模組平分）。(d) 放寬的那一面沒有別的判定在守，也不需要：加總的上限原本就不是要守的性質，它守的是「卡住會被砍」，這一點每個模組仍然成立。(e) 證據：Mac 上 `ctest -R '^mutation\.'` 8 個都通過（`selection` 20.07 s、`ledger` 6.53 s，其他 3 s 內），條數加總 230 條，和 discover 一次跑的條數相同。
  - Windows 的實際耗時在下一輪 L1 看（下面 5.1）。

- **條款層的條目落在改動行上，同一行還會自動產生突變**（差異審查 A1，兩份審查都指出；主會話 12-22 定現在修）：`layered` 只把 line 層條目的行範圍加進 `covered`，帶本批條款標籤的條目分進條款層，它的行範圍就沒有加進去，和「清單突變涵蓋的行不再自動產生」（`test_a_line_a_catalog_mutant_covers_gets_no_generated_one`）不一致。結果是同一行被測兩次，自動產生的那條佔掉上限的一個名額；不會少選。
  - 先寫失敗的測試 `Generated.test_a_line_a_clause_entry_covers_gets_no_generated_one`（修之前多出一條 `relational` 的自動突變），再改成：條目只要有 line 的理由，不論進哪一層，都把行範圍加進 `covered`。
  - 新的條款突變 `sel-clause-line-not-covered`（只對條款層不加），Mac 上 killed（`review2-fix-mac.jsonl`）。

- **非 ASCII 路徑下的清單會被默默略過**（差異審查 A2，純淨審查指出；主會話 12-22 定現在修）：`Repository._files` 的 `ls-tree` 沒有 `-z`，git 把非 ASCII 的路徑加上引號再跳脫（`"donn\303\251es/mutations.json"`），`is_catalog` 對不上，這份清單就不會被讀。審查者說會丟 `TypeError`，查證後並非如此，實際是靜默略過。現在 repo 裡沒有非 ASCII 的檔名，所以還沒有發生過。
  - 先寫失敗的測試 `Lines.test_a_catalog_under_a_path_that_is_not_ascii_is_read`（修之前清單的條目沒被選到，改成自動產生了一條），再改成 `ls-tree -r -z`。`selection.py` 其他輸出路徑的 git 呼叫原本就用 `-z` 或 `core.quotePath=false`。
  - 新的條款突變 `sel-quoted-path-missed`（拿掉 `-z`），Mac 上 killed（`review2-fix-mac.jsonl`）。

## 檢證（宣告第 5 節；證據都在上面的證據目錄）

### 5.1 單元測試

- `test_selection.py`（新，45 條）：改動行、刪除點的上下兩行、`find` 不是一處、`file` 被刪；新加／改過／只改 `what`、清單改名；案例內外、helper 標頭、fixture、刪掉的案例、`killed_by` 交集與退回 glob、doctest 比對（大小寫、方括號、`\,`）、command 型；自動產生（身分、字串串接、降權、清單的 target 優先、這個建置沒有的 target、Q5-A、沒測試與本平台不編、測試目錄外的執行檔）；上限的四層與檔數；Q2-A；自前 runner；建置目錄不是這個 head；沿用；CTest 檔的讀法。
- `test_container_run.py` 補 5 條（自前 runner 排除並列出、`change` 的 plan 帶自動產生的清單、重跑帶著它、seed 寫進 checkout、`origin/HEAD` 有沒有設）；`test_run_ledger.py` 補 7 條（`operator`／`line_sha`、清單的 `name`、`--changed-since` 的挑選、選不出來時是 baseline 錯誤、和 `--only` 互斥、`changed_since` 本身兩條）。
- 審查後：`test_catalogs.py`（新：清單的判定、`catalogs_at`、自備 runner、doctest 篩選、`default_base_ref`）；`test_selection.py` 補 F1、F2、S1、Q10、Q11、Q12、`line_share`、settings 檢查、File API 回覆解析的測試；`test_run_ledger.py` 的選取改成讀真的選取檔；`test_container_run.py` 補「送進容器的模組」「容器的選取用 linux」，自備 runner 的測試不再依賴本 repo 的清單。
- 全部：`python3 -B -m unittest discover -s tests/common/mutation -p 'test_*.py'`，Mac 上 227 條通過；Q9-A 之後 229 條，merge master 之後在 Mac 上 229 條通過。上面的缺陷修好之後 230 條（多了 `Closing`），Mac 上通過；`TMPDIR` 設成名稱含反斜線的目錄也是 230 條通過。CTest 拆成每個模組一個（`mutation.<module>`）。差異審查的 A1、A2 之後 232 條，Mac 上通過。
- L1（run 50881744132，`018ac6670`，差異審查的修正之後；程式的最後一輪）：三個平台與 CI gate 都通過。Windows 388／388（`l1-windows-50881744132.log`）；`mutation.selection` 在 Windows 63.01 s、macOS 9.53 s、Linux 3.76 s；Windows 的 `ledger` 12.24 s，其餘都在 4 s 內。
- 差異審查修正（`fe980bb50..018ac6670`）的選取：41 條（條款 20 條、測試被改 21 條；`selection-018ac6670.json`、`this-branch-select-018ac6670.txt`），Mac 上 41／41 killed（`runner-mac-018ac6670.jsonl`、`.log`），含新的 `sel-clause-line-not-covered`、`sel-quoted-path-missed`。
- L1（run 50871677066，`fe980bb50`）：Windows 388／388 通過（log 是 `l1-windows-50871677066.log`），`mutation.<module>` 8 個都通過。各模組在 Windows 上的耗時：`selection` 61.54 s、`ledger` 15.89 s、`container_run` 4.56 s、`catalogs` 1.35 s、`builds` 1.15 s、`run_ledger` 0.95 s、`case_filters` 0.20 s、`find_replace` 0.16 s。最慢的 `selection` 約用掉上限 120 s 的一半；比上面估計的 88 s 快，差在哪裡沒有查。macOS 通過。通過的測試 ctest 不印輸出，所以 Windows 上 ResourceWarning 是否消失，L1 看不到；Mac 上已確認沒有。
  - 同一個 run 的 Linux 第 1 次嘗試失敗，失敗的只有 `build.ci.plugin_removal`（`test_copy_removes_the_family_and_the_products_that_carry_it` 裡 `git worktree add` 回傳 128；log 是主 checkout 的 `l1-linux-50871677066.log`）。本批沒有改 `plugin_removal` 和它的測試，同一條分支的前兩輪 L1（50839912524、50852046230）Linux 上這條都通過。主會話重跑失敗的 job，第 2 次嘗試通過（`build.ci.plugin_removal` Passed 1.12 s），CI gate 綠。判為偶發，原因未查明：`git` 的 stderr 被 `capture_output` 收走，沒有留下（見〈後續小事〉）。
- 這次改動（`f9b34cc41..fe980bb50`）的選取：21 條，全在測試層（`selection-fe980bb50.json`、`this-branch-select-fe980bb50.txt`），Mac 上 21／21 killed（`runner-mac-fe980bb50.jsonl`、`.log`）。上一次加速的改動（`980d8a736..f9b34cc41`）也是 21 條，Mac 上 21／21 killed（`runner-mac-f9b34cc41.*`）。

### 5.2、5.3 重放（`replay.py`，輸出 `replay*-snapshot.txt`、`replay-<base>-<head>-snapshot-183ab3bd9.json`）

- 範圍改用 merge base（宣告第 13 節）。建置模型用本工作樹在自己 head 上 configure 的 `test` 建置，不是各 PR head 的（限界）。
- **更正（檢證者 A1）**：審查前這裡寫「`killed_by` 用現在的快照」，不對。選取讀的是 head commit 上的 `tests/common/mutation/history/snapshot.jsonl`，五個 PR 的 head 都還沒有這個檔，所以那次的 test 來源全部退回 doctest 的 glob。`replay.py` 加了 `--snapshot COMMIT`，改用 `183ab3bd9` 的快照（5967 行，有 `killed_by` 的 killed 673 條）重放，下表以這次為準（審查後的程式：Q10、Q11、F1、F2、S1 之後）。審查前的輸出留在 `replay-before-review/`。
- 結果：

| PR | 舊 `changed-files` | 新：上限前選到（清單＋自動） | 新：跑 | 新：跑、不含條款 | 不含條款／舊 | 上限（檔數） | 切掉 |
|---|---|---|---|---|---|---|---|
| #510 `1c640ff95..f88256cff` | 1007 | 618（380＋238） | 384 | 308 | 0.31 | 308（44） | 232 |
| #505 `e433ee94d..7a97f489b` | 680 | 385（307＋78） | 263 | 133 | 0.20 | 133（19） | 101 |
| #521 `8fa37a653..3fe7fc9fe` | 260 | 75（71＋4） | 73 | 63 | 0.24 | 63（9） | 2 |
| #392 `0f403e0b8..3178a5d50` | 271 | 363（314＋49） | 344 | 315 | 1.16 | 315（45） | 15 |
| #474 `64eb3e2a5..1fe1f6636` | 513 | 729（490＋239） | 309 | 280 | 0.55 | 280（40） | 413 |

- 分層（條款不計入上限）：#510 條款 76、改動行 154（切 95）、測試被改 154（切 137）；#505 條款 130、改動行 67（切 24）、條目 3、測試被改 63（切 77）；#521 條款 10、改動行 4、測試被改 59（切 2）；#392 條款 29、改動行 58、測試被改 257（切 15）；#474 條款 29、改動行 140（切 108）、條目 2、測試被改 138（切 305）。
- **因快照而縮掉的**（同一份程式，不帶 `--snapshot` 的 `replay*-nosnapshot.txt` 相比）：#510 64 條、#521 1 條，其他 0；全是第 3 種（測試被改），縮掉的原因是 `killed_by` 裡的案例都沒被改。檢證者在審查前的程式上量到 #510 81 條；差的 17 條現在由 Q10 強制納入條款層（逐條比對 `verifier/withsnap.json`）。「跑」的條數兩者相同（縮掉的本來就在上限外）。
- **Q10 的影響**：條款層 #505 從 100 條增為 130 條（「跑」233 → 263）；其他 PR 不變。不含條款的「跑」各 PR 都不變。
- 必含：#392 `gh-linear-flag-not-pushed`（test：sdl_gpu hdr 的案例被改）跑到；#505 的 4 條 `kr-net-replace-as-same`、`kr-net-rewired-first-record`、`kr-restore-no-maintain`、`kr-same-parent-rewired` 都選到且跑到（帶快照時理由是 `killed_by` 裡的案例被改；`kr-restore-no-maintain` 另有 entry: edited）。
- #474：`find` 對不到的狀態在分支中途，`9e303c809..91c747423` 上 `plan` 報錯並列出 `pvp-i4u-stash-slot`、`pvp-stash-placer-drops-contents`；最後的 head 上兩條都選到、跑到。
- 停止條件 1、2、4 都不成立（2：#392 以外最大 0.55）。
- **舊選、新不選的**（`old_not_new.txt`，帶快照）：五個 PR 全部是同一類，「它的檔被改了，但 `find` 不在改動行上，殺它的測試也沒被改」：#510 814、#505 460、#521 237、#392 6、#474 234。另外新選到、被上限切掉的舊選條目：#510 104、#505 56、#521 2、#392 15、#474 232。
  - 這是 10.8 與使用者的原則刻意縮掉的（「我要的是快，全量作為里程碑收尾後才做的」）：改動行之外、測試沒改的條目交給里程碑全量，用漏抓率（`ledger.py miss-rate`）量選取漏了什麼。逐條的「仍被什麼守住」由檢證者照改判定的五點確認（`verifier.md`，審查前的 1719 條全數確認同一類）。
  - 上限切掉的第 3 種（測試被改）和 card-flow 第 4.3 節「三種都跑完」衝突（Q6）：使用者 12-21 定 Q6-A，card-flow 改成「三種在上限內跑；被切掉的在核准頁逐條列出」（本 PR）。

### 5.4 自動產生對照組（`control_compare.py`，輸出 `control_compare.json`）

- 對照組三檔在 `011735fe9` 上，`gen.py` 的候選與 `selection.py` 的產生器逐行比：World.cpp 353／324（相同 320）、Replication.cpp 657／651（650）、PvpWorld.cpp 393／368（366）。差的只有兩種：字串串接的行（32、6、26 行；其中幾行改產生別的運算子）與降權移到同行別的運算子（各 1 行：World 1957、Replication 2669、PvpWorld 479）。
- 29 條存活：屬兩種形狀的都落進降權。相等時寫入同值的 World 555 降權，Replication 2669、PvpWorld 479 改成同行的邏輯運算子；宣告初值的 Replication 175、423、429、2577 降權。代價：同形狀的契約內缺口 Replication 1996、PvpWorld 2661 也被降權（整行只剩它，仍會產生，上限吃緊時排最後）。`true`／`false` 的宣告初值也降權（Replication 907，宣告第 13 節）。

### 5.5、5.8 File API 的對應（`file_api_check.py`，輸出 `file_api_check.txt`）

- 對照組三檔：清單的 target（`gyo_kernel_tests` 等、`gyo_net_tests`、`gyo_object_fps_pvp_world_tests` 等）都在 File API 的候選裡，一致。
- cmake_probe 的同一群檔用 File API 重算（Mac、`65ab9a0ec`）：沒有同檔清單的產品 `.cpp` 114 個：解出 105、本平台不編 8（Windows 的 `sys/windows/*`、`FileWatchNone.cpp` 等、`MetalLayerNone.cpp`）、沒測試 1（`examples/orchestration/product_main.cpp`）；標頭 495 個：解出 491、本平台不編 4。文字解析時是 .cpp 解不出 45、標頭解不出 82。
- 清單引用的 target 與 `{exe:NAME}` 100 個，Mac 的建置裡沒有的 2 個，都是平台專用（讀 CMakeLists 的條件，不憑名字）：
  - `gyo_io_unc_probe`：`tests/common/core/CMakeLists.txt:20` 的 `if(WIN32)` 裡（:21 `add_executable`）。
  - `gyo_sdl_gpu_linkage_fixtures`：`plugins/sdl_gpu/tests/CMakeLists.txt:176` 的 `if("dxil" IN_LIST gyo_shader_formats)` 裡（:193 `add_executable`）；`gyo_shader_formats` 只在 `plugins/sdl_gpu/CMakeLists.txt:75-76`（`CMAKE_SYSTEM_NAME STREQUAL "Windows"`）含 `dxil`。
  - 用它們的 8 條（`os-f9-windows-unc-long-path`、`os-f10-windows-unc-passthrough`、`d3d12-*` 6 條）都是 `platforms: ["win32"]`，Mac／Linux 上選到也不報錯。
  - cmake_probe 找不到的 6 個（`gyo_kernel_tests`、`gyo_object_fps_pvp-match`、三個 `gyo_model_*_tests`、`gyo_shader_host_tools`）File API 都找得到。
- Q5-A：`target_choice.txt`。

### 5.6 Mac 的條款突變

- `sel-` 26 條（宣告暫定 16 條，增減見宣告第 13 節）：25／26 killed。存活的 `sel-edited-after-test`：上限改成算清單之後，該測試的條目數不再超過上限，看不出取捨順序；把條目數加到 20、加斷言上限 14 與切掉 7，重跑 killed（`891c52cfb`）。台帳 `sel-mac-891c52cfb.jsonl`、輸出 `sel-mac-891c52cfb.log`。
- 審查後 38 條，Q9-A 後 39 條（加 13 條：`sel-language-fixed`（Q9-A）、`sel-reuse-other-platform`、`sel-container-host-platform`（F2）、`sel-reuse-auto-test-ignored`（F1）、`sel-missing-exe-ignored`（S1）、`sel-clause-not-forced`（Q10）、`sel-threshold-all-or-nothing`、`sel-rerun-counted-twice`（Q11）、`sel-line-share-fixed`、`sel-settings-unchecked`、`sel-own-runner-deleted-names`（Q12）、`sel-selection-file-ignored`（Q8-A）、`sel-catalogs-not-shipped`（Q7-A）；搬了位置的 7 條改寫 `find`，另有 `sel-base-ref-fallback` 的 `file` 與 `command` 搬到 `catalogs.py`／`test_catalogs.py`（差異審查補記））：Mac 上 38／38 killed。台帳 `sel-mac.jsonl`、輸出 `sel-mac.log`；審查前那次改名 `sel-mac-891c52cfb.*`。
- 差異審查之後 41 條（加 `sel-clause-line-not-covered`（A1）、`sel-quoted-path-missed`（A2）），兩條在 Mac 上都 killed（`review2-fix-mac.jsonl`）。
- 本批自己的 `change` 選取（`183ab3bd9..891c52cfb`）：跑 95（條款 26、測試被改 69），上限 84（12 個檔）；改動行上的 26 條都是新加的 `sel-`，歸條款層。
- 宣告第 5 節第 6 步（Q9-A 之後，`a45b9306a`）：選取檔 `selection-a45b9306a.json`（`183ab3bd9..a45b9306a`，跑 108：條款 39、條目 1、測試被改 68；上限 105，15 個檔），用 `run_mutations.py --selection` 在 Mac 跑 runner 清單的 107 條（`od-win-connreset-on` 只在 win32 跑）：107／107 killed（`sel-` 39、`cr-` 25、`ml-` 22、`mc-` 16、`mr-` 5），12-21 22:58 到 12-22 00:28，約 1.5 小時。台帳 `runner-mac-a45b9306a.jsonl`、輸出 `runner-mac-a45b9306a.log`、選取的列印 `this-branch-select-a45b9306a.txt`。跑完工作樹還原（`git status` 只剩本來就沒 commit 的文件）。

### 5.7 Linux 端到端（`container_run`，證據在 `linux-e2e/`）

- 本分支沒有 C++ 改動，只用 `a45b9306a` 當 head 取不到自動產生的突變。把 base 往前移也不行：`9a1b90acd^1..a45b9306a` 裡唯一的 C++ 原始檔改動是改名，沒有可變的運算子（`dry-plans/dry1`）；再往前會包含 net 的改動，選取因下面〈HEAD 上 `find` 對不到的清單條目〉報錯。所以照主會話同意的做法，在臨時工作樹做一個 commit `c8de5bc87`（`a45b9306a` 加上 `PathUtils.cpp` 第 32 行 `>= 2` 改成 `> 1`，語意相同；第 10、44 行和 `Scheduler.cpp` 第 240 行只在行尾加註解），push 到臨時分支 `claude/harness-mutation-select-873759-e2e`，不進本分支（`temp-commit.txt`）。
- 先 dry plan：4 條（自動產生 3 條、kernel 清單 1 條），上限 14（2 個檔）（`dry-plans/dry5`、`plan.txt`）。
- `plan → start → wait → collect`：seed 14 CPU、2 段各 7 CPU、12 GiB；12-22 00:23 到 00:26。結果有效（VALID）：第 0 段跑自動產生的清單（0／3 killed），第 1 段跑 `ks-s3-declared-edge-as-stage`（killed）。台帳 `mutation-history/detached/sel-e2e.jsonl`：自動產生的 3 條都帶 `operator`（relational）和 `line_sha`；清單條目這兩欄是 null。`clean` 刪了這次的容器和 volume，`gyo-ccache` 保留（`clean.log`）。
- 存活的 3 條都是 `PathUtils.cpp` 上 master 原本就有的運算子（第 32 行的寫法是臨時 commit 改的，語意相同）：
  - `IsAlpha` 的 `c <= 'Z'` → `c < 'Z'`：漏測。`IsAlpha` 只在 `IsAbsoluteLike` 用到，測試裡沒有 `Z:`（磁碟代號只有 `C`、`c`、`s`）。
  - `IsAbsoluteLike` 的 `s.size() > 1` → `>= 1`：漏測，不是等價。`s` 是 `std::string_view`，size 為 1 時讀 `s[1]` 是越界，讀到的是呼叫方緩衝區的下一個 byte。公開的 `Path::Normalize`、`Path::Parse` 都收 `string_view`，`Normalize(std::string_view{"C:", 1})` 原程式回傳 `"C"`，突變後把它當絕對路徑拒絕。現有的呼叫方（`Uri.cpp`）切出的 view 後面一律是 `?`、`#` 或字串結尾，所以現有測試碰不到。本機的小 diff（`small-diff.jsonl`）也存活。
  - `ContainsTraversal` 的 `i >= s.size()` → `i > s.size()`：等價。`i == size` 時內層 `while` 先判斷 `j < s.size()`、不讀；`s.substr(size, 0)` 回傳空字串，不等於 `".."`；`i = j = size` 後外層迴圈結束，回傳 `false`，和 `break` 一樣。

## 〈後續小事〉候選（主會話合併時登記到批次表）

- **漏抓率看不到被上限切掉的第 3 種**（Q6-A 的代價）：`ledger.py miss-rate` 只比對跑過的，被上限切掉的「測試被改」突變，在里程碑全量裡殺不殺都不會回到這次選取的統計。觸發條件：下次動 `ledger.py`。
- **command 型突變的「測試被改」以目錄判定，非程式檔（`.md` 等）也會觸發**：命令點名的目錄下有任何檔被改就算，所以只改 `tests/common/mutation/README.md` 也會選到 runner 清單的全部 68 條（本批自己的選取，理由都印成「`README.md` changed」）。方向是過選、安全，本批不改。觸發條件：下次動 `selection.py`（原稿寫 `select.py`，已改名），或某個只改文件的 PR 因此被選到超過 30 條時。

- **`PathUtils.cpp` 的兩條漏測**（5.7）：磁碟代號 `Z`（`IsAlpha` 的上界），和長度 1、後面接著 `:` 的 `string_view`。觸發條件：下次動 `engine/core/io/src/path/`。
- **沒有檢查「每條清單條目的 `find` 在 head 剛好出現一次」**：改了程式卻沒改清單的 PR 照樣合併，要等下次選取碰到才報錯（下面那 5 條就是這樣過期的）。觸發條件：下次動清單的檢查（`find_replace.py` 或 L1 的清單驗證）。

- **`plugin_removal` 的 git 錯誤要把 stderr 印出來**（5.1 的 Linux 偶發）：`build/ci/common/plugin_removal.py:85` 的 `git()` 用 `capture_output=True` 加 `check=True`，失敗時 `CalledProcessError` 帶著 stderr 卻沒有印出，L1 的 log 只看得到「回傳 128」，偶發的原因查不到。觸發條件：下次動 `plugin_removal.py`，或這條再失敗一次時。

- **platform 由 BuildModel 自己帶**（差異審查，純淨審查 1；主會話 12-22 加）：容器的 plan 用 `linux` 選（沿用與 S1），target 是否存在卻看 Mac 的建置，兩邊的來源不一致；方向安全（只在 Linux 有的 target 會讓 plan 報錯），結構上仍是一處縫隙。觸發條件：下次動 `selection.py` 的平台判定，或容器以外也要用平台選取時。
- **選取理由用字串前綴編碼**（差異審查，純淨審查 6）：`layered` 用 `startswith` 分層；改成 `Reason(kind, detail)`。觸發條件：下次動 `selection.py` 或 `catalogs.py`（下面六條同）。
- **`OPERATORS` 和 `CxxOperators.CLASSES` 是兩份重複的清單**（純淨審查 3、設計審查 3）：合法的運算子改由語言物件推出。
- **cat-file 的解析、`git()`、`REPOSITORY` 各有兩份以上的實作，語意已經分歧**（純淨審查 5）：`blobs_at` 缺檔丟 `CalledProcessError`、`Repository._blob` 回 `None`；`git()` 一個 `strip` 一個不。
- **送進容器的檔案清單是手寫的**（純淨審查 4）：`catalogs.py` 若改成 import 同目錄的另一個檔，容器要到執行時才失敗；測試只掃 `container_run.py` 的頂層 import。
- **selection 在頂層 import ledger，因此依賴 `ci_scope`**（純淨審查 8）：把 selection 用到的純函數拆出不碰 `ci_scope` 的模組。
- **AUTO 的重用規則寫在 `reusable` 裡當特例**（純淨審查 7）：讓 Chooser 的「測試被改」來源也涵蓋自動產生的突變。
- **`checked_settings` 讓 bool 通過 int 的檢查**（純淨審查 10）：`cap_per_file: true` 會過。

## HEAD 上 `find` 對不到的清單條目（本批改寫；主會話 12-22 同意）

選取遇到 `find` 在 head 不是剛好一次的條目會報錯（`stale_at_head.txt`），所以合併後任何改到 net 或 orchestration 的 PR 都會卡在這 5 條。程式搬了位置或只改了註解，突變的意思不變，所以照現在的程式改寫 `find`／`replace`（跟著程式改寫，不是放寬）。改寫用 `fix_stale.py`，舊與新的 `find`／`replace` 全文在 `fix_stale.txt`。`authority_scan` 的條目有自己的 runner，不算在內。

- `wg-pause-skipped`、`wt-f-refused-sent`（`net_mutations.json`，`Replication.cpp`）：f797235d3 把 `ReplicateOut` 的閘門 `if (server->AskedGenerationOf(connectionId) != generation || server->RefusedOf(connectionId)) {` 改成 `const bool ready = Detail::ReadyFor(*server, connectionId, generation);`。新的 `find` 是這一行，`replace` 照原意改寫：
  - `wg-pause-skipped`：原本是「`(asked && asked != generation) || refused` 才不送」，也就是從沒要過的 Peer 算 ready。新的是 `(!asked && !refused) || ReadyFor(...)`，展開後和原本相同。
  - `wt-f-refused-sent`：原本拿掉 `|| refused`。新的是 `ready = asked == generation`。
  - 不突變 `ReadyFor` 本身：f797235d3 加的 `CollectServerMessage` 也呼叫它，改它會連那裡一起改，意思就不同了。
- `wg-peer-ready-before-asked`、`wt-f-refused-told-ready`（`net_mutations.json`，`NetModule.cpp`）：ec0ac4808 把 `if (server->AskedGenerationOf(id) != world.generation || server->RefusedOf(id)) continue;` 改成 `if (!Detail::ReadyFor(*server, id, world.generation)) continue;`。`find` 改成新的這一行，`replace` 一字不改。
- `or-skeleton-after-units`（`orchestration_mutations.json`，`Product.cpp`）：fc88e011d 只改了 `find` 範圍內兩行註解，程式沒動。`find` 和 `replace` 裡的註解換成現在的文字。
- Mac（`706651160` 加上這次的改寫，未 commit 時跑）：4／5 killed（`stale-fix-mac.jsonl`、`stale-fix-mac-net.log`、`stale-fix-mac-orch.log`）。殺手：`wt-f-refused-sent` 是 F3、`wg-peer-ready-before-asked` 是 G16、`wt-f-refused-told-ready` 是 F1、`or-skeleton-after-units` 是 O-4。
- `wg-pause-skipped` 存活：原本殺它的 G12 `[wg-g12-not-sent]`（e29a4a77b 加的，`world-generation-gate-merge-approval.zh-Hant.md` 第 258 行）在 e04c572d8（修訂 2）被拿掉。現在的 G12 只看伺服器訊息的計數；G1 的 `[wg-g1-no-values]` 只涵蓋「要的是舊世代」，沒有涵蓋「從沒要過」。補回斷言在下一個 commit。
- **補回 G12 `[wg-g12-not-sent]`**（主會話 12-22 選 B；獨立 commit）：
  - 經過：e29a4a77b 為了殺 `wg-pause-skipped` 加了這條斷言（「要之前什麼都沒送」，看 `valuePartsSent` 和 `serverMessagesSent`）。e04c572d8（修訂 2）把 G12 改寫成「ready 前寫的伺服器訊息丟掉並計數」，整個測試案例換掉，這條斷言跟著消失。修訂 2 的宣告只改了伺服器訊息的處理，沒有說值和結構可以送給還沒要過的 Peer（主會話查 `2aba71e9f^` 的 `world-generation-gate-declaration-r2.zh-Hant.md` 第 41、267 行）。所以這是改寫時順帶刪掉的保護，不是決定。
  - 補回的寫法照現在的機制：`heldUntilAsked` 已經不存在，改成在等 Peer 要求的迴圈裡，每一幀開始時只要 `AskedGenerationOf` 還是 nullopt，就檢查 `valuePartsSent` 和 `structuresSent` 都是 0。伺服器訊息那一半由 `[wg-g12-counted]` 守，不再放進這條。
  - 只收緊，沒有放寬：只加一條 CHECK（和一條 `REQUIRE(unasked > 0)`，確認真的有檢查到），原有的斷言一條都沒動；等待的條件和原本相同，只是從 `for` 的一行展開成迴圈本體。
  - 原程式通過：`gyo_net_tests` 的 G12 連跑 3 次都通過，整個 `gyo_net_tests` 313／313 通過。
  - 殺掉突變：`wg-pause-skipped` 在 Mac 上 killed（`g12-not-sent-mac.jsonl`、`g12-not-sent-mac.log`，head `ff4eeaa8c` 加上這次的測試，未 commit 時跑）。手動套上突變跑 G12，294 條斷言只有 `[wg-g12-not-sent]` 失敗（`g12-not-sent-mutant-output.txt`）。

<!-- 待補：L1 -->
