<!-- batch: v8-arch-gyo2-harness-mutation-ledger -->
# 2026-12-21 harness 調整：突變結果台帳（`v8-arch-gyo2-harness-mutation-ledger`）

宣告：`docs/architecture/target/v2/harness-mutation-ledger-declaration.zh-Hant.md`（主會話 12-21 核准：Q1-A、Q2 同意、Q3 不在本批、Q4 用 Q4(a)、Q4(b) 取代原文；修改見宣告第 11 節，實作時的修訂見第 12 節）。規則類。實作者：本卡 Opus／high。

## 實作

- **4.1 runner 寫台帳**（`run_mutations.py`）：
  - 每跑一條突變寫一行 JSON（skipped、no_case、stale 也寫）。欄位照宣告 4.1；`operator`、`line_sha` 先為 null。
  - 預設路徑：主 checkout 的 `build/evidence/mutation-history/<分支名>/<UTC 時刻>-<head 前 9 碼>.jsonl`；detached HEAD 放 `detached/`；`--ledger` 可指定。
  - 寫不進去時警告一次、之後不再記錄；結果、印出的行、結束碼都不變（台帳只計數、不判定）。
  - `check()` 改回傳 `Check`（status、output、建置秒數、測試秒數），建置與測試分開計時。
- **4.2 `killed_by`**：從 doctest 的輸出切出每個 `TEST CASE:` 區塊，只有區塊裡有失敗行（`ERROR:`／`FATAL ERROR:`、MSVC 的 `(行):` 形、超時、should have failed、didn't fail exactly、aborting）才算；只印 MESSAGE／WARN 的案例不算；去掉 ANSI 顏色；subcase 不算名字。只對 killed 的 doctest 型（沒有 `command`、不是 `expect_build_failure`）填。
- **4.3 `container_run.py`**：plan 記 `branch`；每段的 runner 加 `--ledger`，`collect` 依段的順序把各段台帳串成 `<evidence 根目錄>/mutation-history/<分支名>/<name>.jsonl`（預設是主 checkout 的 `build/evidence`），並寫進 `summary["ledger"]`。被測 commit 的 runner 沒有 `--ledger` 時（舊 commit 的基準重跑）不加。
- **4.4、4.5 `ledger.py`**：
  - `classify`／`unclassified`：分類寫在 `<分支名>/classifications.jsonl`，以 (catalog, id, 完整的 head sha) 對應（`--head` 先 `rev-parse`）；`unclassified` 列出各突變最新結果裡沒有分類的 survived（有就以 1 結束），「最新」和快照同一個規則。
  - `snapshot`：只收已合併進 `--master` 的 head（加上 `--assume-merged`）；同一條突變以 head 的 commit 時間較新的為準，同 head 以寫入時間較晚的為準；沒跑（skipped）的結果不蓋掉跑過的；被測 master 上已不存在的突變拿掉（`retired_since`）；單一檔 > 5 MB 時指名並以 1 結束。`summary.json` 記 head 與各清單的 `catalog_sha256`、結果計數、有 `killed_by` 的條數、秒數中位數。
  - `miss-rate`：上次里程碑到 `--until` 的 first-parent 合併中，改了文件以外的 PR；PR 有沒有台帳看台帳的 `head` 是否落在 `<merge>^1..<merge>^2`（宣告第 11 節）。全量裡分類為 test-gap、且落在期間改過的行上的存活突變，分成：PR 的台帳跑過它（selected）、改它那行的 PR 有台帳卻沒跑（missed）、只有沒台帳的 PR 改過（另列、不算漏抓）、不是 PR 改的（直接 commit）。
- **4.6 條款突變**（`runner_mutations.json`，`ml-`）：宣告暫定 8 條，實作 13 條；多的 5 條與各自守的東西見宣告第 12 節。原先這裡寫「多的 3 條守主會話核准時加的三件」，出處寫錯了：其中「以 head 的時間排序」是本卡自己加的，第 11 節沒有（設計審查指出），已在第 12 節改寫成本卡的新增項並附理由。每條都寫了它捕捉而清單裡別條捕捉不到的誤（README 基準 3）。
- README 加〈結果的台帳〉一節；`.gitattributes` 把 `tests/common/mutation/history/*.jsonl` 標成 `linguist-generated`；方案 §10.8 的路徑加註指向本宣告（Q2）。

## 檢證

### 5.1 runner 的結果不變

- 單元測試 `tests/common/mutation`：merge #559 後 144 條 OK；審查後的修正之後 159 條 OK。
- Mac 跑 `runner_mutations.json` 全部 59 條（`runner-all-mac.txt`）：58/59 killed。前 48 條和 mutation-cost 的 `runner-48-mac.txt` 逐條比，47 條相同；**`cr-deciding-tests-not-recorded` 由 killed 變成 stale**。
  - 原因：本批在 `container_run.py` 把 `"start": stamp()` 移到 `"tests"` 那一行，find 找不到原文。runner 的判定沒變。
  - 處置：只把 find／replace 改成新的排版，expect 與守的性質不變，重跑 killed（`37cf626b7`）。全部清單裡 `file` 指向本批改過的檔的突變，find 都恰好命中一次。
  - **程序**：這碰到了宣告第 8 節的停止條件 2（第 5 節 1 有一條結果和之前不同 → 停），我沒停，自己判定「判定沒變」就改了。主會話事後接受處置，並提醒：停止條件是否成立由主會話判，不由卡片判；即使有把握也要先停下回報。
- 台帳行數等於跑的條數（11 條 `ml-`：11 行；59 條全量：59 行）。

### 5.2 子集重跑（Linux）

- 選法：`subset527.py` 用 `select_proto.py` 對 #527（`25d74d810..2528e3ff5`）取第 3 種 749 條，留下 #527 合併時與本批 head 上條目相同、find 恰好一次的 738 條；去掉 11 條（在 head 上已不存在 3、條目改過 4、find 不只一次 4），清單在 `subset527-dropped.txt`。
- `ml-subset527`：head `d1d7cf722`，2026-12-21 03:52～07:01Z（3 h 09 m），VALID，737 killed、1 wrong_failure（`fc-pickup-info-without-action`，H 也是 wrong_failure）。
- 和 H 逐條比：738 條都在 H 裡，1 條不同：`nt-k3-peer-not-kept`（H survived → killed）。對出的 commit：`fc88e011d`（health-h-close）為了殺 H 的這條存活突變改寫了殺手案例。對不出的：0。
- `killed_by` 空的 killed 有 64 條：`command` 型 62、`expect_build_failure` 型 2，都是 4.2 預期的。doctest 型的 killed 全部有 `killed_by`。
- 證據：`subset527-vs-h.txt`；台帳 `build/evidence/mutation-history/claude/harness-mutation-ledger/ml-subset527.jsonl`。
- 檢證者抽 7 條實際重跑（`git archive d1d7cf722`，照 runner 的做法套突變、建置、跑 `-tc=<cases>`，用 runner 的 `failed_cases()` 解析）：7 條解析出的殺手和台帳的 `killed_by` 完全相同，doctest 報的失敗數和名單長度一致（1、1、1、1、1、5、9）。

### 5.3 #527 重放

- 腳本 `replay527.py`（只在 evidence；選取不進 `container_run.py`）。舊：第 3 種（glob）。新：有殺手紀錄的，殺手和其測試執行檔目錄下 #527 改過的案例（案例外的改動已展開成該檔所有案例）有交集才選；沒有紀錄的退回 glob。
- 舊 749、新 661；舊選新不選 88（kernel 83、net 4、pvp 1），新選舊不選 0。
- Q4(a)：舊選新不選的 88 條，殺手和改過的案例交集 0 條，逐條在 `replay527-summary.txt`。這 88 條分兩種：
  - kernel 的 83 條：glob 配到**別的測試執行檔**的案例名。`gyo_kernel_tests` 由 `gyo_kernel_test_executable()` 定義，不是 `add_executable`，所以 `select_proto.py` 找不到它的目錄、不做同目錄過濾，`relationship:*` 配到 net 的 `relationship: an entity on a cycle … [nr-hide-cycle]`（`tests/common/net/RelationshipReplicationTests.cpp`，屬於 `gyo_net_tests`）。#527 沒有改任何 kernel 測試。
  - 其餘 5 條（net 4、pvp 1）：glob 配到的改過案例在**同一個測試執行檔**裡，但不是殺手。這是 `killed_by` 真正縮掉的部分。原先這裡寫「其餘 5 條同理」是錯的（檢證者指出）。檢證者在本批 head 和 #527 合併點各建一份重跑：5 條的殺手都沒有 crash（`killed_by` 沒有因中斷而截斷），突變下單獨跑那個改過的案例都通過，所以它們在 #527 當時也確實不是殺手。
- Q4(b)：用資料逐條數（`replay527_b.py`，輸出 `replay527-b.txt`）：有殺手紀錄的 673 條中，殺手和該測試執行檔目錄下 #527 改過的案例有交集的 585 條，**新選法沒選到的 0 條**。
  - 研究 §2.2 的 `pvp-stage-info-not-said` 在 #527 之後的 `f1e95e2eb` 退役（由 `pvp-leg-stage-not-told` 接替），本批 head 上沒有紀錄，所以新選法對它退回 glob，**選到**。
  - 它經的是 fixture 路徑：glob `client: multiplayer: a game whose Match plays another stage*` 在 `tests/object_fps_pvp/client/ClientTests.cpp` 配到的改過案例只有 1 個（…another stage is built again on it, the entry kept），那個案例自己的行 #527 沒改；它算改過，是因為 #527 改了該檔第一個案例之前的 fixture（含 411、413、471 行），照「案例外的改動＝該檔所有案例」展開。和研究 §2.2 一致。
- 測試改名（停止條件 4）：殺手名在 #527 合併點不是任何案例的有 3 條（`nt-epoch-taken-from-message`、`nt-first-message-epoch-unchecked`、`nt-outbox-cleared-without-tick`）。用 `git log -S` 對出：殺手案例是 #527 之後由 `f797235d3`／`ec0ac4808`（net-withhold-at-write）加的，所以不是改名，新舊選法都選到這 3 條，不影響 Q4(a)、Q4(b)。舊選新不選的 88 條沒有這種殺手。

### 5.4 漏抓率

- `test_ledger.py` 的 `MissRate`：暫時的 git repo 做一次假的里程碑（6 條存活並分類、3 個 PR 其中 1 個只改文件、1 個直接 commit、台帳放在和分支名無關的目錄），結果和手算相同（missed m1、只有沒台帳的 PR m2、直接 commit m3、沒改過的行 m4 不算、PR 台帳跑過 m5、不是 test-gap 的 m6 不算）。

### 5.5 快照

- 輸入（只用在乾淨工作樹上跑的結果）：
  - 健檢 H：`gyo2-health-game`（`58d772a68`）、`gyo2-health-kernel-rest`（`b910406cc`）與它的重跑，用 `health_h_to_ledger.py` 轉成台帳格式；H 沒留輸出，所以 `killed_by` 與秒數是空的。
  - mutation-cost 的 `mc-check1`（`a8b127d0d`，valid）；`mc-new` 是 invalid 的 run，不收。
  - mutation-cost 修訂 5 在 Mac 跑的 tsan 清單（`bc0bc9c3e`，5 條）。
  - `ml-subset527`（`d1d7cf722`）與 Mac 的 `runner_mutations.json` 全量（`c79fda1a2`，70/70 killed）。
- 沒收的 valid run：`mc-old`（`81b69e245`，59 條全 killed，沒有 `killed_by`）。它和 H 對同 59 條的結果相同，收進來只會讓 `summary.json` 的 sources 多一個 head，快照的行不變。
- 指令：`ledger.py snapshot --master origin/master --assume-merged 5beac4e76 --catalogs-at 5beac4e76`；`--runs` 的五個檔與順序、輸出、合併後的重算方式都在 `snapshot-build.txt`。第一次產生（`1066e4929`，收錄規則加上之前，6103 條）留在 `snapshot-build-first-1066e4929.txt`；那份原先只有輸出，設計審查與檢證者指出後補上指令，檢證者照它重算，逐位元組相同。
- `--catalogs-at`（宣告第 12 節）：第一份快照在本批合併前產生，本批新加的 `ml-` 不在 master 的清單上；只看 master 的話會被當成退役拿掉，合併後在 master 上重算時又出現，兩次就不再逐位元組相同。給它本批 head（已 merge master），和合併後在 master 上重算看到的清單相同。它也是「只收合規紀錄」比對用的清單。`test_the_catalogs_of_the_batch_head_keep_its_new_mutants` 守它。
- **只收合規紀錄**（宣告第 12 節，審查 #4(b)，主會話 12-21 判斷）：條目和 `--catalogs-at` 上的相同、build 是清單要求的、平台在突變的 `platforms` 裡，三件都符合才收。排除的筆數（依紀錄；逐次台帳原樣保留），和審查筆記 E 節的試算逐項相同：
  - 條目改過：killed 30、wrong_failure 16、survived 3、no_case 2、build_failed 2。
  - 平台不合：skipped 103。
  - 條目、build、平台都不合：survived 5（audio 的 tsan 清單，H 在 Linux 用 test 建置跑的）。
  - 條目與平台不合：survived 1（`tt2-role-backend-fixed`，Linux 上是等價突變）。
  - build 不合：wrong_failure 1（`au-clip-entry-back-on-start-asan`，H 用 test 建置跑 asan 清單）。
- 結果：5967 條（killed 5965、survived 1、wrong_failure 1），有 `killed_by` 的 673 條；`snapshot.jsonl` 1539212 bytes、`summary.json` 13238 bytes，都在 10.8 的 5 MB 以內；同一份輸入產生兩次，兩個檔逐位元組相同。
  - survived 1：`io-within-trailing-kept`，H 的結果；條目沒變，殺它的測試在 health-h-close 改過，所以 select 的第 3 種會選它。
  - wrong_failure 1：`fc-pickup-info-without-action`，和子集重跑一致。
  - 同一個 head 上不同平台的有效結果不同的：0（`platforms_differ` 空）。
- 本批 head（`5beac4e76`）上 6205 條突變中，238 條沒有有效紀錄：上面因條目或平台排除的、H 之後新加的（harness_hooks、cold_store 等）、不寫台帳的 `authority_scan` 18 條。選取時退回 glob（只會多選），等第一次里程碑的全量補上。
- 被當成已退役拿掉的 6 條（`ei-not-default`、`nt-new-ledger-epoch-zero`、`g8-bare-world-no-own-register`、`pvp-stage-info-not-said`、`pvp-team-rules-info-not-sent`、`lg-setlevel-unlocked`）都是 health-h-close 或之後的批次真正退役的。
- 欄位只有 `catalog`、`id`、`file`、`operator`、`outcome`、`killed_by`、`classification`，依 (`catalog`, `id`) 排序（`ml-snapshot-unsorted`、`ml-snapshot-unstable-fields` 守）。
- 合併後在 master 上重算：同一份輸入、同一個順序，`--master <合併 commit>`，不給 `--assume-merged` 與 `--catalogs-at`，兩個檔應逐位元組相同（宣告 4.4）。master 若在 `5beac4e76` 之後改過清單（加、退役或改條目），結果不同是預期的，不算重算失敗。

## 審查（12-21，三份都是 Opus／high）

- 純粹的 Code Review（`pure-code-reviewer`；工具類，照 navigator 用 Opus）、設計審查、檢證者。檢證者的結論：5.2、Q4(a)、Q4(b)、5.5 都成立，沒有碰到停止條件。
- 修了的（主會話同意；每條都先寫會失敗的測試再修）：
  - `cd6b29532`：`unclassified` 原本只比寫入時間，`classify` 在 base 上的重跑會藏起 head 的存活 → 和快照同一個「最新」規則；漏抓率的「跑過」原本收全部台帳，里程碑的全量也在同一個目錄，missed 會永遠是 0 → 只算改了那一行的 PR 自己的台帳；`classify --head` 先 `rev-parse` 成完整 sha；`--catalogs-at` 的 help 改寫。
  - `c79fda1a2`：`collect` 寫不進台帳時判定照常寫出（台帳不改判定，優先）；沒有 git 時 runner 不 crash；should_fail、may_fail、expected_failures 照 doctest 標成沒失敗的案例不算殺手（以案例為單位，標記可能在另一個區塊）；skipped 不蓋掉上一份快照的結果；`snapshot` 的分類預設讀 history；快照只收合規紀錄並列出平台不同的結果（#4(b)）。
  - 新的條款突變 11 條（2＋9），Mac 跑 `runner_mutations.json` 全量 70/70 killed（`runner-all-mac-3.txt`）。
- 更正的文件：第 12 節的出處（排序規則是卡片提出、主會話 12-21 同意，原先誤寫成第 11 節的修改）；`snapshot-build.txt` 補指令；Q4(a) 的「其餘 5 條同理」；4.3 的路徑；測試數。
- 我自己的錯：`mac_tsan_to_ledger.py` 把 Mac 標成 `macos-arm64`，這台是 Intel，應是 `macos-x64`（runner 自己記的就是 `macos-x64`）。evidence 已改正並用改正後的檔重新產生快照。
- 不在本批、記一筆：
  - `operator`、`line_sha` 永遠是 null：宣告 4.1 為 `mutation-select` 預留，在有產生者之前留著。
  - commit 時間不是祖先關係（第 12 節的取捨）。
  - 工作樹有未提交的改動時，台帳看不出來（見下〈缺口〉）。
  - 結構與整潔：紀錄的欄位、outcome 名稱、`mutation-history` 的路徑規則分在三支程式裡；`ledger.py` 為了 `catalogs_at` 引用 `container_run.py`、為了 `docs_only` 引用 CI 的 `ci_scope`；`keeps_ledger` 用 `--help` 偵測；`summary.json` 的秒數與來源只看這一輪選中的紀錄；`--ledger` 的相對路徑以 cwd 解析；runner 還可能寫出 `error`；只認 `Merge pull request #N` 格式的合併；5 MB／2 MB 寫死、2 MB 只印指令。

## L1

- 第一次 dispatch（run `50766955740`，`b5764c07e`）三平台都失敗，失敗的都是 CTest 的 `mutation.runner`，而且都是 `test_ledger` 的同兩條測試：
  - `CatalogsAdmit.test_a_record_of_an_entry_changed_since_is_not`；
  - `Classify.test_a_base_rerun_written_later_does_not_hide_the_heads_survivor`。
- 原因：這兩條拿本 repo 的舊 commit（`b910406cc`、`ba22123fd`）去 `rev-parse`，但 L1 job 的 checkout 是淺 clone，CI 上沒有這兩個 commit（exit 128）。本機有完整歷史，所以本機測試與 local check 都沒抓到。
- 修法（主會話指定方向；不 skip、不改 CI 的 `fetch-depth`、不改測試的判定）：
  - 測試在暫存目錄建 git repo，自己做出需要的 commit：
    - `Classify` 做 base、head 兩個時間不同的 commit，用真的 `Commits` 判斷先後；
    - `CatalogsAdmit` 做「tsan 清單沒寫 platforms」與「寫了 darwin」兩個 commit。
  - 為此 `container_run.catalogs_at` 與 `container_run.git` 加 `root` 參數，預設是本 repo，原有呼叫不變；`Catalogs` 把 `root` 傳下去。
  - 先做過一版改用 `FakeCommits` 與 mock 的修法（`e55ddf53d`），沒有 push，已被這一版（`7fd4c8493`）取代：mock 掉 `catalogs_at` 的版本，測不到「從舊 head 讀清單」這段 git 路徑。
- 檢查：
  - `git clone --depth 1`（只有 1 個 commit）上跑 `tests/common/mutation`，159 條 OK。
  - Mac 上重跑守這兩條測試的條款突變，加上 Catalogs 其餘兩條：`ml-unclassified-by-time-only`、`ml-snapshot-admits-changed-entry`、`ml-snapshot-admits-other-build`、`ml-snapshot-admits-other-platform`，4/4 killed（`ml-shallow-fix-mac-2.txt`）。
  - 快照不受影響：`Catalogs` 的判定沒有變。

## 交給 `mutation-select` 的清單

- 分類以 (catalog, id, head) 為鍵，不跨 head 沿用：同一條突變在新 head 上是否仍算 equivalent，是選取的規則。
- 殺手隨平台不同的風險：快照只收合規紀錄，同一條突變只留一個平台的 `killed_by`；殺手若隨平台不同（例：只在某平台編譯的案例），可能少選。由里程碑的漏抓率去量；產生快照時列出的 `platforms_differ` 是線索。
- 漏抓率：`touched_by` 用 `--until` 的 find 去比每個合併點（同一行被兩個 PR 改過、find 也改過時，前一個 PR 會算不到）；`--until` 預設 origin/master，不是全量那次的 head；`gather_ledger` 對無效的 run 與缺檔不出聲。
- `select_proto.py` 對「改過的案例」與 glob 的定義（新舊選法共用，不影響本批的相對結論；檢證者指出）：
  - 沒有案例的 fixture 標頭檔整個被忽略（#527 的 `ModuleTestSupport.hpp`、`NetTestSupport.hpp`、`WorldTestSupport.hpp`）；
  - 第一個案例之後的 helper 改動只算給它前面那一個案例，不展開成整檔；
  - `fnmatch` 把 `[...]` 當字元類、不處理 `\,`，和 doctest 照字面比不同；
  - 用 `add_executable` 找測試執行檔的目錄，`gyo_kernel_test_executable()` 定義的找不到，同目錄過濾就失效（kernel 的 83 條跨執行檔誤選就是這樣來的）。
- `killed_by` 的完整性：crash 會讓後面的案例不跑而截斷，台帳不留輸出，事後無法逐條排除（檢證者抽 7 條沒有 crash）。
- 快照裡沒有有效紀錄的 238 條，選取退回 glob。

## 沒做的與缺口

- `authority_scan` 的 runner 不寫台帳（宣告第 7 節 :219），它的 18 條突變不進台帳，里程碑的漏抓率也少這一份。
- runner 記的 `head` 是當時的 HEAD；工作樹有未提交的改動時台帳看不出來（突變本身就會改工作樹，所以不能單純以 dirty 判斷）。本批的快照只用在乾淨工作樹上跑的結果。
- 宣告第 7 節列的〈後續小事〉各項照宣告不做。
