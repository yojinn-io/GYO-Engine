<!-- batch: v8-arch-gyo2-harness-mutation-tool-fixes -->
# 事前宣告：突變工具的修補（`harness-mutation-tool-fixes`，2026-12-22）

**狀態**：**已核准動工**（2026-12-22，依據 `62c8b4733` 的宣告）。

- 使用者原話「照建議，核准突變工具修補卡動工」，由主會話轉達。
- 主會話判：**Q1-A**（一個 PR，內部分 commit）、**Q2-A**（加 `then`）、**Q3** 重掃不實跑，#541 的 16 條 C++ 也不補（里程碑的全量會查清單突變）。停止條件、第 6 節的判定、第 7 節的檢證同意。
- 合併順序：#590 → #587 → 本卡 → #591 → 背包 UI。第 8 節的流程文字提案放進 #590 之後的小卡。

12 條全部重現，沒有不成立的。行號以 master `658acc078` 為準。證據在主 checkout `build/evidence/v8-arch-gyo2-harness-mutation-tool-fixes/repro/`，以下只寫檔名。

## 0. 核心與範圍

- **核心**（開卡 brief）：突變工具不可以讓「沒檢查過」看起來像「守住了」。使用者 2026-12-22 核准開卡，原話「照建議，封存並刪遠端分支，現在開突變工具修補卡」。
- **層**：底層（harness）。上段：改的是所有卡用來判斷「有沒有被測試守住」的工具，並改台帳的資料格式。規則類，合併等使用者說「合併」。
- **範圍**：`tests/common/mutation/` 的 `selection.py`、`run_mutations.py`、`ledger.py`、`container_run.py`（只有 `checked_tests` 與分組）、它們的測試、`runner_mutations.json`、`README.md`、`history/summary.json`；〈後續小事〉本卡處理的各列。
- **不碰**：`tools/merge_step.py`、`build/ci/local/`、`.github/`、card-flow、`catalogs.py`、上限係數與分層（`select.json`）、`history/snapshot.jsonl` 的內容。

## 1. 要主會話判的

- **Q1：分幾個 PR**
  - **Q1-A（建議）**：一個 PR，內部分 commit。理由：一條功能線一個 PR（card-flow 4.6）；規則類每次合併都要使用者說「合併」，還要各做一次敵對式檢查與 L1；第 8、9 條必須趕在里程碑產生快照之前，拆出去就多一次趕不上的風險。估 900～1200 行（含測試、本宣告），不到 2000。
  - **Q1-B**：照 brief 的建議分兩個（1、2、5、6、7 先，其餘後）。好處是會誤導判斷的先進 master；代價是 `ledger.py` 的 `snapshot` 與 `miss-rate` 改兩輪，里程碑計數也多 1。
- **Q2：Python 檔由多個測試模組測時（〈後續小事〉Q7）**
  - **Q2-A（建議）**：最佳指令通過後，接著跑其他「只經過測試目錄的檔就到得了它」的模組，第一個失敗就停。條目多一個欄位 `then`。
  - **Q2-B**：維持只跑一個模組，存活時在輸出標明「另有模組沒跑」。改動小，但每張卡仍要人工判假存活。
  - 不採用：「所有直接 import 它的模組」抓不到 `merge-leftovers` 的實例（`test_merge_leftovers.py` 是經由 `test_merge_step.py` 拿到 `merge_step`）；把多個模組併成一個 `unittest` 指令，選取要多解析一種指令形狀，也會載入不相干的模組。
- **Q3：重掃要不要實跑**：建議不跑，理由在第 4 節。

## 2. 選取的修法

### 第 1 條（blocker）：產品檔被當成測試碼

- **重現**（`r1.txt`）：26 檔、670 行可突變的產品碼。改 `client_main.cpp`：自動突變 0 條，任何警告清單都沒有這個檔名。
- **原因**：`Cxx.is_test_source`（:748）用「建它的 target 全是測試執行檔」判定，而 CTest 直接跑的應用程式也算測試執行檔。
- **修法**：測試碼＝有 doctest 案例，或在測試目錄下。
- **修後的樣子**：`client_main.cpp`、`match_main.cpp`、各工具的 `Main.cpp` 列在 `untested`，不產生突變。**沒有測試守它們，修法只是讓這件事看得到。** `Intersection.hpp` 這類有測試的檔會產生突變。
- **先失敗的測試**（`test_selection.py` 的 `Generated`）：`test_a_product_only_a_smoke_run_builds_is_listed_as_untested`、`test_a_product_header_only_tests_include_gets_mutants`。

### 第 2 條：`target_of` 配錯

- **重現 (a)**（`r2.txt`）：40 檔配到不帶參數就跑不起來的 target，例 `gyo_asset_builder` 17 檔、`gyo_os_console_probe` 16 檔。runner 遇到基準失敗就結束碼 2，同批其他正常的突變也沒跑。
- **重現 (b)**（`r2b.txt`、`r2c.txt`）：以人手清單的 target 為正解（462 檔、5304 條），逐檔比對：

  ```
  現行：最近一層、依賴最少                       235／462（51%）
  共同目錄數 → 案例數                            412（89%）
  共同目錄數 → include 距離 → 案例數  ← 採用     441（95.5%）
  include 距離 → 共同目錄數 → 案例數             405（88%）
  ```

  這個比率是在同一批資料上挑規則得到的，不是對新檔的保證。
- **修法（C++）**
  - 候選：依賴該檔（遞移全部，不只最近一層）的測試執行檔，且有 doctest 案例，或 CTest 不帶參數直接跑它。後者保留 `gyo_object_connect_logic_tests` 這種合法的自製測試。
  - 排序：共同目錄數 → include 距離 → 案例數 → 名稱。
  - 從清單學 target 時，不看 `command` 型與 `expect_build_failure` 的條目。
  - 沒有候選就列 `untested`。摘要與選取檔列出每個檔配到哪個執行檔，配錯時看得到。
- **修法（Python）**：Q2-A。`then` 由 runner 的 `check`／`check_key`、`container_run.checked_tests`、選取的 `test_reason` 一起支援；基準也要每個指令都通過。不設模組數上限：70 個 Python 產品檔裡 18 個有兩個以上的模組，最多 16 個（`build/workspace.py`），而且只有存活的突變才會跑完全部。
- **實例的結果**
  - `merge-leftovers` 的 19 條存活：17 條被 `test_merge_leftovers.py` 殺，2 條是真的存活（`025e752d2ab1`、`85384b6efacf`）（`r2q.txt`，獨立的 clone；和第一次的 `r2q-first.txt` 逐條相同）。
  - `limb-damage` 的錯配：新規則改掉的正好是該卡手動改計畫檔的 7 條。
- **先失敗的測試**
  - `test_selection.py`：`test_a_program_that_needs_arguments_is_no_target`、`test_a_test_run_without_arguments_or_cases_is_one`、`test_the_executable_of_the_files_own_directory_is_chosen`、`test_an_include_breaks_the_tie_of_directories`、`test_a_command_entry_teaches_no_target`。
  - `test_selection_python.py`：`test_modules_that_reach_a_file_through_test_files_follow_the_best`。
  - `test_run_ledger.py`：`test_the_next_command_runs_only_when_the_first_passed`。

### 第 3 條：測試改名後 `killed_by` 過期

- **重現**（`r3.txt`）：`kr-drop-before-onremove`，殺它的測試改名後被掏空，不選也不列；沒有改名或不用快照時會選到。
- **修法**：紀錄的 killer 只要有一個不在該執行檔 head 的案例裡，也不是這次碰到的案例，就當作沒有 killer 紀錄，退回條目的 `cases` 過濾。方向是多選，安全。
- **先失敗的測試**（`Tests`）：`test_a_killer_renamed_since_falls_back_to_the_entrys_cases`。

### 第 4 條：只改資料檔的 PR 上限是 0

- **重現**（`r4.txt`、`cap.txt`）：13 個資料檔有 49 條突變。只改 `animation_profile.json` 或 `config/modules.csv`，上限 0，全部被切。
- **修法**：改動檔是某條清單條目的 `file` 時也計入檔數（自備 runner 的清單除外，它們不走這個選取）。係數不變。
- **影響**：功能卡的檔數 limb 42→43、extraction 51→53、inventory 44→47；近期 PR 最多 +3 檔（#586 14→17）。
- **先失敗的測試**（`Cap`）：`test_a_data_file_with_catalog_mutants_counts`。

### 第 5 條：`--selection` 不核對

- **重現**（`r5.txt`）：head 不符、id 不在清單、選取檔沒有這份清單，三種都印 `0/0 killed` 或照跑，結束碼 0。`--only` 打錯 id 也一樣。
- **修法**：四種都印原因、結束碼 2。
- **邊界**：選取檔有列這份清單、但選中 0 條，是正常結果，維持結束碼 0，並印「選取檔對這份清單選了 0 條」。
- **先失敗的測試**（`test_run_ledger.py` 的 `MainWritesTheLedger`）：四種各一條，另一條守上面的邊界。

## 3. 台帳的修法

### 第 6 條（blocker）：`miss-rate` 略過未分類的存活

- **重現**（`r-ledger.txt` E3）：全量有 1 條未分類的存活，印 `missed 0`、結束碼 0；分類後才變成 `missed 1`。
- **修法**
  - 先印全量筆數與存活數，再分列：漏抓、未分類、沒有結論的（stale、no_case、逾時等）、找不到位置的條目。
  - 有漏抓、未分類、沒有結論或找不到位置的 → 結束碼非 0。未分類不是 0 時不印漏抓率，只印「還不能算」。
  - 全量是空的，或含非乾淨的紀錄 → 結束碼 2。
  - PR 的 `stale`、`no_case` 不算「跑過」（報告沒列，重現時發現，`r-ledger.txt` E7）。
- **先失敗的測試**（`MissRate`）：`test_an_unclassified_survivor_gives_no_rate`、`test_an_empty_full_run_is_an_error`、`test_a_result_without_a_verdict_is_listed`、`test_a_stale_record_of_a_pull_request_did_not_run`。

### 第 7 條（blocker）：未提交的改動被記成 HEAD 的結果

- **重現**（`r-ledger2.txt`）：同一條突變在 HEAD 是存活；加一行未提交的斷言後是 killed，紀錄的 `head` 相同，並進了快照。
- **修法**：每筆紀錄多一個欄位 `clean`。runner 在套用每條突變之前看 `git status --porcelain`（含未追蹤的檔，不含忽略的）與 HEAD；兩者都沒變才是 `true`，有改動是 `false`，git 問不到是 `null`。一次約 0.05～0.2 s。
  - 每條都量，不只在開始時量：跑到一半有人改檔也要抓到。
  - 有未提交的改動時照跑（開發中本來就會這樣用），開頭印一行警告。
- **舊紀錄**：沒有 `clean` 就是**未知，一律不當乾淨**，也不回填；事後無法證明當時的工作樹。各處的行為：

  ```
  reusable（沿用結果）   不沿用，重跑
  snapshot               不收，印排除的筆數
  unclassified           不可以蓋掉同一條的乾淨結果，另外列出筆數
  miss-rate 的全量       結束碼 2
  miss-rate 的 PR 台帳   算「選到過」，另列筆數
  ```

  最後一項的理由：漏抓率問的是「當時有沒有選到它」，不是當時的結果，所以髒的紀錄仍能回答。
- **已知的 26 筆**（清單與 head 不符，全在 `harness-mutation-python-7388aa`；`real.txt`）：沒有 `clean`，照上面排除。不另外刪。
- **現有的正式快照**：5967 行不含乾淨與否。照用，只由第 8 條檢查條目有沒有改過；里程碑的全量會用乾淨的紀錄逐條換掉。
- **先失敗的測試**：`test_run_ledger.py` 的 `test_an_uncommitted_change_is_not_clean`、`test_a_change_made_during_the_run_is_not_clean`；`test_ledger.py` 的 `test_a_record_not_known_clean_is_left_out`；`test_selection.py` 的 `Reuse`：`test_a_result_not_known_clean_is_run_again`。

### 第 8 條：條目改過，快照仍留舊結果

- **重現**（`r-ledger.txt` E1）：條目的 `replace` 改過，舊的 killed 與 `killed_by` 照留。真實快照有 8 行條目已變，都沒有 killer。
- **修法**：`summary.json` 記 `catalogs_at`（這份快照的清單是哪個 commit）。下次產生時，條目在那個 commit 與現在不同的行就丟掉並計數。選取讀快照時，也忽略條目已變的 killer。另印「清單裡沒有結果的條數」。
- **現有檔**：手動補 `catalogs_at`＝`360dadbb3`；已驗過 5967 行在那個 commit 都找得到條目。
- **先失敗的測試**：`test_an_entry_edited_since_loses_its_previous_result`（`Snapshot`）、`test_the_killers_of_an_edited_entry_are_not_used`（`Tests`）。

### 第 9 條：`snapshot` 用殘缺的內容覆寫

- **重現**（`r-ledger.txt` E2）：3 行的正式快照變 1 行，再變 0 bytes，兩次結束碼都是 0。
- **修法**：`--out` 已有快照卻沒給 `--previous` → 結束碼 2、不寫；第一份要明寫 `--first`；結果 0 行 → 結束碼 2、不寫。
- **先失敗的測試**（`CommandLine`）：`test_an_existing_snapshot_needs_the_previous_one`、`test_an_empty_snapshot_is_not_written`。

### 第 10 條：`unclassified` 誤報 0

- **重現**（`r-ledger.txt` E4）：分支名打錯、同一條在另一個平台通過、後來的 `no_case` 蓋掉存活，三種都印 `0 survivors`、結束碼 0。
- **修法**：沒有任何紀錄或讀不懂 → 結束碼 2；最新結果依（條目，平台）取；`stale`、`no_case` 不蓋掉跑過的結果。輸出印讀了幾個檔、幾筆紀錄。結束碼：0＝有紀錄且全部分類、1＝有未分類、2＝沒東西可判。
- 接進 `merge_step.py` 由之後的小卡做，它可以直接用這三個結束碼。
- **先失敗的測試**（`CommandLine`、`Classify`）：`test_a_branch_without_records_is_an_error`、`test_a_survivor_on_one_platform_is_listed`、`test_a_result_without_a_check_does_not_hide_a_survivor`。

### 第 11 條（nit）：自動突變混進退役數

- **重現**（`r-ledger.txt` E8）：一條自動突變讓 `retired_since` 變 1，時間中位數也混入。
- **修法**：`snapshot` 先濾掉自動突變，另外計數。
- **先失敗的測試**（`Snapshot`）：`test_a_generated_mutant_is_not_counted_as_retired`。

## 4. 重放與重掃

以原型（`prototype.diff`）重放，實作後以正式程式重跑。

- **#539 之後的 19 個改程式的 PR**（`replay-539.txt`）：完整 `select` 新舊完全相同。**因第 1、2(C++) 條漏掉的改動行是 0**，因為這段期間幾乎只有 Python 與流程的改動。唯一的 `untested` 是 #581 的 1 行，當時已列出。
- **#539 之前的 19 個 C++ PR，加上進行中的三條分支**（`replay-cxx.txt`；這次只比自動突變）：

  ```
  自動突變總數         2752 → 2718
  改配執行檔           100
  消失                 34    全是測試目錄的 helper（例 WorldTestSupport.hpp），本來就不該有
  新增                 0
  靜默漏掉的檔         13 → 0
  列為 untested 的行   0 → 57  （match_main.cpp、兩個編輯器的 Main.cpp、RunEditor.cpp）
  ```

- **重掃的估算**
  - 缺陷造成的漏抓：0 條，沒有可補的。
  - 工具出現之前就合併的 PR 本來就沒有自動突變，這不是本卡的缺陷。全補是 Python 約 602 條（每條中位約 2.1 s，約 21 分）、C++ 16 條（每條約 31 s，約 8 分）；算上 Q2-A 與長尾約 50 分，另加建置。
  - 建議不跑（Q3）：里程碑的全量會檢查清單突變；真要補，只補 #541 的 16 條 C++。
- **實作後的重放檢證**：對上面全部 PR 跑**完整** `select`（含清單的測試層，因為 `is_test_source` 也影響它），新舊每一條差異要歸到第 1～4 條之一或 Q2；Q2 的 `then` 單獨列，不混進差異。

## 5. 對進行中的卡的影響與合併時機

- 選取結果的變動：limb（#587）自動突變 90→88、改配 5；extraction（#591）168→167、改配 2；inventory 129→129、改配 3，多列一個沒有測試的檔。四條分支都沒有動 `tests/common/mutation/`，合併不會衝突。
- **已經選好的計畫檔不受影響**，工具只在重新選取時才用新規則。
- **會讓人重來的是沿用**：舊紀錄沒有 `clean`，合併後若重新選取，舊的自動突變結果不沿用、要重跑。
- **建議的順序**：#590 → #587 → 本卡 → 其他。#587 的突變已跑完，不需要重選。#591 與 inventory 之後的突變用新工具跑；它們若在本卡合併前已跑完，跟上 master 之後不要重選，照舊計畫檔的結果寫核准頁。
- **里程碑**：現在 19；#590、#587、#591 合併後是 22，本卡自己是第 23 個。所以第 6～9 條一定要在產生里程碑快照之前合併。

## 6. 〈後續小事〉各列

觸發條件是下次動 `selection.py`、`ledger.py`、`target_of` 的各列。

**這次做**

- Python 由兩個測試模組測時的假漏測（Q7）：Q2-A。
- 突變的測試缺口（9 條）裡 `selection.py:768` 那一條：補測試。其他 8 條不在本卡的檔，留著。
- `selection.py:158` 的 `ValueError`：改回 `None`，補測試。
- `selection.py` 的 5 個測試缺口（主會話 `1078c0f2c` 登記）：patch diff 的 `-M`、沿用時的 `commits.merged`、commit 時間的排序、檔案不在 commit 時讀工作樹、import 圖的快取鍵。只補測試，各配一條條款突變。

**這次不做**

- 漏抓率看不到被上限切掉的突變：要把各 PR 被切的清單存進台帳，是新功能。第 6 條已讓輸出不再假裝有答案。觸發條件不變。
- command 型的「測試被改」以目錄判定：方向是多選，安全。留後半的觸發條件（選到超過 30 條時）。
- 七項重構：(a)(b)(f)(g) 讀程式已經不在；剩 (c)(d)(e)，是重構，沒有錯誤的結果。更新該列。
- C++ 測試側的不對稱：重構。觸發條件「下一個語言物件」不變。
- 「`find` 剛好一次」有三份：三份現在的行為一致，合併要動 `find_replace.py` 與檢查的訊息。觸發條件改成「其中一份的判定要改時」。

**沒有觸發**：platform 由 BuildModel 帶、常數降權、上限不分語言，以及 `catalogs.py` 的三列（不是 UTF-8 的機制、檔頭的匯入者、樣式有兩份）；本卡不動 `catalogs.py`。

## 7. 改判定的檢證

1. **守的性質**：製品程式碼的每個改動行，要嘛有在這個平台上跑的突變，要嘛出現在 `cut`、`untested`、`not_built`、`other_platform`、`no_mutant`、`no_language` 其中一個清單（範圍見第 10 節 Q7、第 12 節）；結果只歸給實際跑過的那個 commit；沒有結論時不印成功。
2. **放寬的面**
   - 測試目錄裡沒有 doctest 案例的 C++ 檔不再產生自動突變（重放裡 34 條：探針程式 24、helper 10）。它們是測試碼，和 Python 的 `test_helpers` 一致。它們改動時改算「測試被改」，會選到靠它的突變（舊工具把 helper 當製品，不算）；大多被上限切掉，切掉的都有列。例：#587 改了 `WorldTestSupport.hpp`，新選取多列 775 條，全部被切，舊選取沒有提到它們。
   - 改配執行檔之後，原本配對的執行檔不再跑那條突變。原配對在 49% 的檔上和人手清單不同。
   - Q4 之後，改同名標頭不再選到其他目錄的突變（重放裡少選 916 條）。這些測試沒有 include 那個同名標頭。
   - 被第 1 條改判成製品的標頭（26 個檔）改動時，不再重選 include 它的測試所殺的突變，只選它自己的行。逐檔比較，只有 `AdoptValue.hpp` 少 74 條、另外 4 檔各少 1 條。
   - Q5：只經由 helper 選到的突變先被切。
   - 退役 4 條帶 `guards` 的條目：`sel-reuse-reselected`、`sel-reuse-other-platform`、`sel-reuse-auto-test-ignored`、`sel-py-generated-reused-after-test-change`。它們守的是沿用，沿用已拿掉（第 11 節），行為變成一律重跑。
3. **收緊的面**：第 5、6、9、10 條的結束碼從 0 變成非 0；沒有 `clean` 的結果不進快照（沿用已拿掉，第 11 節）。
4. **由誰繼續守**：每條修法至少一條條款突變進 `runner_mutations.json`（估約 25 條，含 5 個測試缺口；實際新增 77 條，因為每個決定各配一條，審查與檢證又補了 22 條）；既有 141 條改 18 條、退役 4 條。新增與改過的 95 條在 Mac 重跑，其餘由 Linux 那次的選取決定。
5. **證據**：`build/evidence/v8-arch-gyo2-harness-mutation-tool-fixes/`。

## 8. 步驟、驗證、停止條件

- 第 1 步：每條先寫失敗的測試並存下失敗輸出，再改。順序：7 → 6、10、9、8、11 → 5 → 1、2 → 3、4 → 小事。
- 第 2 步：`README.md`（日語）更新；條款突變；完整 `select` 重放。
- 第 3 步：設計審查、純淨審查各一次，處置發現。
- 第 4 步：檢證者用真實資料核對第 7 節；跟上 master、開 PR、L1。Windows 上 `mutation.selection` 與 `mutation.selection_python` 的耗時寫進 PR 說明。
- 第 5 步：敵對式檢查（只給成果物與開卡 brief），對象 commit、結論與處置寫進核准頁，再回報。

**停止條件**（任一成立就停下回報）

1. 完整重放有一條差異歸不到第 1～4 條、第 8 條、Q2、Q4、Q5、Q7(a) 或第 12 節 (a)（第 8 條的 killer 改過即不用，也會動選取；Q4、Q5 見第 9 節，Q7 見第 10 節）。
2. 正式程式的 C++ target 準確度低於 90%（同一批 462 檔）。
3. L1 的 Windows 上 `mutation.selection` 單次超過 60 s（#588 後的 L1 是 31.85、35.05 s）。
4. 需要動範圍以外的檔。
5. PR 超過 3150 行（增＋刪，含文件；2000 → 2800 是 Q6-A，→ 3000 是 Q9-A，→ 3150 是 Q12-A，都是主會話判的）。3150 是最後一次放寬，再碰到就把剩下的拆到後續。
6. 要改既有測試的期望值，而理由不是上面列出的判定改變。

**要主會話安排的**

- Mac 的一次 configure（完整重放要有建置目錄的 File API；不必編譯）。
- Linux 主機一次：條款與自動突變合計估 80 條上下，多為 Python，約數分鐘，另加 seed 的建置。
- `container_run.py` 不和其他批並行改（card-flow 第 10 節）。
- 流程文字的提案（本卡不改）：card-flow 第 9 節寫明「先把全量的存活分類完，再算漏抓率；`miss-rate` 結束碼非 0 時數字不算數」，以及產生快照要帶 `--previous`。

**時間盒**：重現階段 2 h，已結束、沒有超過。實作不用。

**模型／檔位**：實作者為本卡（Opus／high）；設計審查、純淨審查、檢證者、敵對式檢查都是 Opus／high。突變工具是 Tool，不是 Engine 的機構，純淨審查不用 Fable。上段，不用小模型。

## 9. 修訂 1：重放碰到停止條件 1（2026-12-22，主會話判 Q4、Q5）

**起因**：第 1 條修好後，測試目錄的 helper 改動會讓 include 它的案例都算「測試被改」。這在第 7 節寫過，但量比預期大，帶出兩件宣告沒寫的事。

- **Q4：同名標頭的 include 解析**
  - 舊的解析把 `#include "X.hpp"` 對到全 repo 每個同名檔。改 PvP 的 `WorldTestSupport.hpp`，會把 kernel 的 684 條突變一起選進來。
  - **Q4-A**←選：引號 include 先找同目錄的檔，找到就只算那一個，和編譯器一致。
  - Q4-B：不改。
  - 後果：#546、#526、#502 共少選 916 條。主會話要求用編譯器的紀錄證明沒有少算。
  - 證明（`replay-final/deps_cmp.txt`、`deps_916.txt`）：撤離樹 `5a4ea8bcc` 的 968 個編譯單元逐個比對 `ninja -t deps`。新解析丟掉的 385 條 include 關係，沒有一條造成新的少算；916 條用到的關係全在這 385 條之內。多算由 8061 降到 844。
  - 既有的少算 20 個，新舊相同：`ImguiConfig.hpp`（16）、經由它的 `Assert.hpp`（3）、`gyo_ftoption.h`（1）。它們由外部函式庫用巨集 include，repo 裡沒有那一行。登記〈後續小事〉。
  - 限制：只證明 Mac 會編譯的檔。主要依據是撤離樹；背包 UI 樹有未提交的檔，只當旁證。
- **Q5：test 層裡誰先被切**
  - 只因 helper 選到的突變照檔名排序，會擠掉「案例本身被改」的突變：limb 153 條、extraction 86 條。
  - **Q5-A**←選：同一層內，案例本身被改的在前，只經由 helper 或 fixture 才碰到的在後。層與係數不變。
  - Q5-B：不改，寫成限界。
  - 選取檔的 `cut` 對後者附上 `through`（哪個 helper 或 fixture），核准頁依它分組。
  - 改動行的突變被切時，摘要第一行寫出條數。上限係數等里程碑的漏抓率再看，不在本卡。
- **#587 已選好的計畫照舊，不重選。**

**實作和前面各節不同的地方**

- `clean` 在每條突變的**前後都量**，不只套用前：檢查進行中改了檔，也不算乾淨。
- C++ 的排序多一條：include 得到該檔的測試裡，沒有案例的排最後。否則 `gyo_kernel_thread_bound_probe` 會勝過 `gyo_kernel_tests`（準確度 434，加上後 441／462）。
- 建置模型取自別的工作樹既有的 File API 回覆（唯讀），不是本卡的 configure：那一次事前沒放 query，沒有產生模型。重放用部位傷害工作樹 `f4bae43b8`（12-22 17:53 configure），準確度用合併後漏做檢查工作樹 `354c7a5d0`（17:47 configure）。

## 10. 修訂 2：兩份審查之後（2026-12-22，主會話判 Q6、Q7）

**起因**：設計審查與純淨審查（對象 `74a450402`）找到還沒關上的洞；同時 PR 到了 2031 行，碰到停止條件 5。

- **Q6：拆不拆 PR**
  - **Q6-A**←選：不拆，上限改 2800 行。理由：選取和台帳共用 `clean`、快照與條目比對的規則，審查找到的洞也常同時動到兩邊；拆開要多一次使用者「合併」、敵對式檢查與 L1，也較可能趕不上里程碑的快照。
  - Q6-B：拆成台帳＋runner、選取兩個 PR。
- **Q7：兩個既有的靜默漏檢**（審查的重現腳本 `review/design-repro.py`）
  - (a) 改動行上有一條只在別平台跑的清單突變，就不產生自動突變，也不列出。改成只有會在這個平台跑的清單突變才算蓋住那一行。
  - (b) 沒有測試的檔改一行不能突變的程式、只刪行、改 `.go` 檔，都沒有提示。
  - **Q7-A**←選：(a) 修；(b) 只加列出，不改選取。`untested`、`not_built` 列全部改動的程式碼行，不只能突變的；新增 `no_mutant`（有測試、但沒有突變的行）與 `no_language`（自動突變處理不了的檔）。
  - Q7-B：(a) 修；(b) 只改文件的句子。
  - 不算在內：註解與空行、文件、清單、測試檔與測試目錄的資料、整個刪掉的檔。只刪程式碼的地方，列它前後的行。

**台帳補上的判定**

- `unclassified`：逾時、跑不起來、`stale`、`no_case` 也算未判定，回 1；全部是 `skipped` 時回 2。不乾淨但已分類的存活，不再蓋掉另一個 commit 上乾淨的存活。
- `miss-rate`：全量要是 `--until` 那個 commit、乾淨、而且清單裡每條突變都有結果，否則回 2。任一平台沒有結論，就算別的平台殺了也要列出。
- 快照：比對條目時不看 `what`、`note`、`ran_as`，但要看清單的 `build`；`--out` 已有快照時，只有把它自己給 `--previous` 才會覆寫。
- 以換行結尾的 `find` 不再多算一行（既有清單 6371 條裡有 1791 條）。
- runner 結尾印出「不是乾淨 checkout 的結果有幾筆」。

**不修、登記或寫成限界的**

- 分類的鍵不含平台：同一個 commit 上兩個平台都存活時，分類一次就算兩邊都看過。
- 結構整理（拆 `selection.py`、共用 diff 與 span 的程式等）登記〈後續小事〉。

## 11. 修訂 3：拿掉「沿用舊結果」（2026-12-22，使用者定 Q8）

**這是收回 #576 時使用者同意的放寬。** 使用者原話「照建議，合併 #590」，回答的問題包含「突變工具的『沿用舊結果』：A 拿掉（建議）」。

**起因**：審查找到第三個同類的洞（B1）：殺某條突變的測試刪掉後，工具改配另一個執行檔，卻沿用舊的「已殺」，新執行檔沒跑過它。前兩個是未提交的改動、快照條目改過。主會話要求列出沿用要成立的全部前提，列不出保證方式的就不沿用。

- **已保證**：平台、`clean`＋`head`、舊 commit 在現在的歷史裡、清單突變的內容、殺它的 C++ 案例與它的 helper、fixture。
- **沒保證，可以補**（6 項）：用哪個執行檔或指令、自動突變的內容（id 不含 `replace`）、建置名稱與 cache 變數、runner 的版本、工具鏈、被改的檔的其他行。
- **保證不了**（2 項）
  - 測試執行檔裡的其他產品碼：include 圖和 `ninja -t deps` 比對會少算。
  - 測試執行時才讀的檔（assets、設定、清單）：沒有任何紀錄。

**選項**

- **Q8-A**←選：拿掉。同一張卡重跑時，選到的突變全部再跑。
- Q8-B：只在兩個 commit 除文件外相同時沿用。目前唯一用過的卡兩輪都不符合。
- Q8-C：補 6 項，2 項寫成限界。

**代價**（`review/reuse_cost.txt`；只有部位傷害卡用過沿用）

- 第二輪沿用 218 條，舊紀錄合計 10168 s；第三輪 258 條，15468 s。分 4 段跑，估每輪多約 40～60 分的 Linux 時間。
- 存活的分類只算它自己的 commit，所以等價的存活每輪要重新分類一次。

**一起拿掉的**：`--no-reuse` 選項、選取檔的 `reused` 欄、7 條條款突變和它們的測試。

## 12. 修訂 4：檢證者找到的（2026-12-22）

檢證者用真實變更逐行核對第 7 節，「守的性質」不成立。重現後修正，它寫的檢查器留在 `verify/`：

- **(a) 自動突變照抄清單突變的 `platforms`，在別的平台會被略過，卻算成「要跑」**。#515 選 Linux 時 133 條裡有 44 條，還佔了上限。修法：這個平台不跑的不選，行列在新的清單 `other_platform`，不和「沒建置」混在一起。原本為 Q7(a) 寫的測試，選到的正是一條會被略過的突變，所以沒看到；測試已補強。
  - 這會改變選取，不在原本停止條件 1 允許的來源裡。主會話判 **Q10-A**：加進去，因為它是 Q7(a)「改動行要有在這個平台跑的突變」的另一半。
- **(b) 刪掉的程式碼前後是空行或註解時，哪裡都不列**（真實變更 20 處）；把程式碼改成註解也一樣。修法：逐個 diff 區塊看，列兩側最近的程式碼行。
- **(c) 解析不了的 Python 檔，哪裡都不列**。修法：列在 `no_language`。
- **(d) 有自己 `main` 的整套測試被當成探針**。`gyo_object_connect_logic_tests` 有 13 個原始檔、沒有 doctest 案例，18 個檔因此改配到別的執行檔。修法：只有一個原始檔的才算探針。
  - 第 2 條的準確度看不到這個錯，因為它排除了沒有案例的執行檔。
  - 另用「`<檔名>Tests.cpp` 在哪個執行檔」當標準（不看人手清單）：修前 244／277，修後 261／277；人手清單的標準不變。
  - 沒對上的 16 個，8 個是這個標準不準（別的模組有同名的測試檔，或那個測試沒有 include 它）：`json/Document.hpp`、`render/Material.cpp`、`rollback/Runtime.hpp`、`orchestration/Module.hpp`、`WorldGeneration.hpp`／`.cpp`、`world/Rules.hpp`／`.cpp`。
  - 另外 8 個是工具配錯：兩個測試離得一樣近時，選了案例多的那個。`Fnv1a.hpp`、`macos/FileWatch.cpp`、`AdmissionToken.hpp`／`.cpp`、`HitFeedback.hpp`／`.cpp`、`world/Config.hpp`／`.cpp`。後三個 `.cpp` 有清單突變，實際照清單配，所以受影響的是其餘 5 個檔。後果是假存活，不是漏列；登記〈後續小事〉。
- **(e) `unclassified` 在結果全都不知是否乾淨時回 0**。主會話判 **Q11-A**：一條突變在一個平台上只有這種結果時，算沒有結論，回 1。舊執行器寫的台帳沒有 `clean`，用新工具查都會回 1。

**第二次檢證**（只看上面這些修改；34 個真實變更、三個平台，漏列 0 行）又找到：

- **修**：舊 commit 上乾淨的「已殺」，加上新 commit 上不乾淨的「已殺」，會蓋掉新 commit 上不乾淨的存活。現在不乾淨的「已殺」蓋不掉任何結果（第一次只修了「已有乾淨結果」的情形，敵對式檢查指出全部不乾淨時仍會蓋掉，已補）。
- **已知限制，不在本卡修**（登記〈後續小事〉）
  - 清單突變的 `platforms` 不一致或沒寫時，這個平台沒編譯的檔也會選到自動突變，例：在 Mac 上改 `linux/FileWatch.cpp`。後果是假存活。
  - 反過來，清單突變全限同一個平台時，在這裡有編譯的檔也列在 `other_platform`，例：`engine/os/Files.hpp`。行有列出。
  - 哪裡都不列的：用獨立成行的 `/*`、`*/` 或 docstring 包住程式碼；測試目錄下解析不了的 Python 工具。前者在 master 最近 315 個 commit 裡 0 次；後者沒有掃歷史，目前 repo 裡沒有這種檔。
- **`unclassified` 回 0 的意思**（敵對式檢查，2026-12-22）：台帳裡的結果都有判定，**不是**這個 commit 都跑過。舊 commit 乾淨的「已殺」，加上現在的 commit 沒跑或只有不乾淨的「已殺」，仍回 0；清單的基準失敗而沒跑到的條目，台帳裡也沒有。現在會印出每個 commit 各有幾筆。要確認「選到的都在這個 commit 跑過」，需要拿選取檔來對，由接進 `merge_step` 的卡做。
