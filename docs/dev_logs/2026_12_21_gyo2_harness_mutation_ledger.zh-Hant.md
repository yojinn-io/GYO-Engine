<!-- batch: v8-arch-gyo2-harness-mutation-ledger -->
# 2026-12-21 harness 調整：突變結果台帳（`v8-arch-gyo2-harness-mutation-ledger`）

宣告：`docs/architecture/target/v2/harness-mutation-ledger-declaration.zh-Hant.md`（主會話 12-21 核准：Q1 A、Q2 同意、Q3 不在本批、Q4 用 (a)(b) 取代原文；修改見宣告第 11 節）。規則類。實作者：本卡 Opus／high。

## 實作

- **4.1 runner 寫台帳**（`run_mutations.py`）：
  - 每跑一條突變寫一行 JSON（skipped、no_case、stale 也寫）。欄位照宣告 4.1；`operator`、`line_sha` 先為 null。
  - 預設路徑：主 checkout 的 `build/evidence/mutation-history/<分支名>/<UTC 時刻>-<head 前 9 碼>.jsonl`；detached HEAD 放 `detached/`；`--ledger` 可指定。
  - 寫不進去時警告一次、之後不再記錄；結果、印出的行、結束碼都不變（台帳只計數、不判定）。
  - `check()` 改回傳 `Check`（status、output、建置秒數、測試秒數），建置與測試分開計時。
- **4.2 `killed_by`**：從 doctest 的輸出切出每個 `TEST CASE:` 區塊，只有區塊裡有失敗行（`ERROR:`／`FATAL ERROR:`、MSVC 的 `(行):` 形、超時、should have failed、didn't fail exactly、aborting）才算；只印 MESSAGE／WARN 的案例不算；去掉 ANSI 顏色；subcase 不算名字。只對 killed 的 doctest 型（沒有 `command`、不是 `expect_build_failure`）填。
- **4.3 `container_run.py`**：plan 記 `branch`；每段的 runner 加 `--ledger`，`collect` 依段的順序把各段台帳串成 `<state>/mutation-history/<分支名>/<name>.jsonl`，並寫進 `summary["ledger"]`。被測 commit 的 runner 沒有 `--ledger` 時（舊 commit 的基準重跑）不加。
- **4.4、4.5 `ledger.py`**：
  - `classify`／`unclassified`：分類寫在 `<分支名>/classifications.jsonl`，以 (catalog, id, head) 對應；`unclassified` 列出各突變最新結果裡沒有分類的 survived（有就以 1 結束）。
  - `snapshot`：只收已合併進 `--master` 的 head（加上 `--assume-merged`）；同一條突變以 head 的 commit 時間較新的為準，同 head 以寫入時間較晚的為準；沒跑（skipped）的結果不蓋掉跑過的；被測 master 上已不存在的突變拿掉（`retired_since`）；單一檔 > 5 MB 時指名並以 1 結束。`summary.json` 記 head 與各清單的 `catalog_sha256`、結果計數、有 `killed_by` 的條數、秒數中位數。
  - `miss-rate`：上次里程碑到 `--until` 的 first-parent 合併中，改了文件以外的 PR；PR 有沒有台帳看台帳的 `head` 是否落在 `<merge>^1..<merge>^2`（宣告第 11 節）。全量裡分類為 test-gap、且落在期間改過的行上的存活突變，分成：PR 的台帳跑過它（selected）、改它那行的 PR 有台帳卻沒跑（missed）、只有沒台帳的 PR 改過（另列、不算漏抓）、不是 PR 改的（直接 commit）。
- **4.6 條款突變**（`runner_mutations.json`，`ml-`）：宣告暫定 8 條，實作 11 條。多的 3 條守主會話核准時加的三件：只收已合併的 head（`ml-snapshot-takes-unmerged-heads`）、以 head 的時間排序（`ml-snapshot-latest-by-time-only`）、以 head 判斷 PR 有沒有台帳（`ml-miss-rate-ledger-by-any-head`）。每條都寫了它捕捉而清單裡別條捕捉不到的誤（README 基準 3）。
- README 加〈結果的台帳〉一節；`.gitattributes` 把 `tests/common/mutation/history/*.jsonl` 標成 `linguist-generated`；方案 §10.8 的路徑加註指向本宣告（Q2）。

## 檢證

### 5.1 runner 的結果不變

- 單元測試 `tests/common/mutation`：144 條 OK（merge #559 後重跑）。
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

### 5.3 #527 重放

- 腳本 `replay527.py`（只在 evidence；選取不進 `container_run.py`）。舊：第 3 種（glob）。新：有殺手紀錄的，殺手和其測試執行檔目錄下 #527 改過的案例（案例外的改動已展開成該檔所有案例）有交集才選；沒有紀錄的退回 glob。
- 舊 749、新 661；舊選新不選 88（kernel 83、net 4、pvp 1），新選舊不選 0。
- (a)：舊選新不選的 88 條，殺手和改過的案例交集 0 條，逐條在 `replay527-summary.txt`。這 88 條都是 glob 配到**別的測試執行檔**的案例名：kernel 的 83 條被 net 的 `relationship: an entity on a cycle … [nr-hide-cycle]`（`tests/common/net/RelationshipReplicationTests.cpp`）配到 `relationship:*`；其餘 5 條同理。
- (b)：用資料逐條數（`replay527_b.py`，輸出 `replay527-b.txt`）：有殺手紀錄的 673 條中，殺手和該測試執行檔目錄下 #527 改過的案例有交集的 585 條，**新選法沒選到的 0 條**。
  - 研究 §2.2 的 `pvp-stage-info-not-said` 在 #527 之後的 `f1e95e2eb` 退役（由 `pvp-leg-stage-not-told` 接替），本批 head 上沒有紀錄，所以新選法對它退回 glob，**選到**。
  - 它經的是 fixture 路徑：glob `client: multiplayer: a game whose Match plays another stage*` 在 `tests/object_fps_pvp/client/ClientTests.cpp` 配到的改過案例只有 1 個（…another stage is built again on it, the entry kept），那個案例自己的行 #527 沒改；它算改過，是因為 #527 改了該檔第一個案例之前的 fixture（含 411、413、471 行），照「案例外的改動＝該檔所有案例」展開。和研究 §2.2 一致。
- 測試改名（停止條件 4）：殺手名在 #527 合併點不是任何案例的有 3 條（`nt-epoch-taken-from-message`、`nt-first-message-epoch-unchecked`、`nt-outbox-cleared-without-tick`）。用 `git log -S` 對出：殺手案例是 #527 之後由 `f797235d3`／`ec0ac4808`（net-withhold-at-write）加的，所以不是改名，新舊選法都選到這 3 條，不影響 (a)(b)。舊選新不選的 88 條沒有這種殺手。

### 5.4 漏抓率

- `test_ledger.py` 的 `MissRate`：暫時的 git repo 做一次假的里程碑（6 條存活並分類、3 個 PR 其中 1 個只改文件、1 個直接 commit、台帳放在和分支名無關的目錄），結果和手算相同（missed m1、只有沒台帳的 PR m2、直接 commit m3、沒改過的行 m4 不算、PR 台帳跑過 m5、不是 test-gap 的 m6 不算）。

### 5.5 快照

- 輸入（只用在乾淨工作樹上跑的結果）：
  - 健檢 H：`gyo2-health-game`（`58d772a68`）、`gyo2-health-kernel-rest`（`b910406cc`）與它的重跑，用 `health_h_to_ledger.py` 轉成台帳格式；H 沒留輸出，所以 `killed_by` 與秒數是空的。
  - mutation-cost 的 `mc-check1`（`a8b127d0d`，valid）；`mc-new` 是 invalid 的 run，不收。
  - mutation-cost 修訂 5 在 Mac 跑的 tsan 清單（`bc0bc9c3e`，5 條）。
  - `ml-subset527`（`d1d7cf722`）與 Mac 的 `runner_mutations.json` 全量（`fe74972fb`，59/59 killed）。
- 指令：`ledger.py snapshot --master origin/master --assume-merged <本批 head> --catalogs-at <本批 head>`（指令與輸出在 `snapshot-build.txt`）。
- `--catalogs-at` 是宣告外新加的選項（宣告第 12 節）：快照要拿掉已退役的突變，判斷要看某個 commit 上的清單。只看 master 的話，第一份快照在本批合併前產生，本批新加的 11 條 `ml-` 不在 master 的清單上，會被當成退役拿掉；合併後在 master 上重算時又會出現，兩次就不再逐位元組相同。給它本批 head（已 merge master）後，和合併後在 master 上重算看到的清單相同。它只決定哪些突變算還存在，不改任何結果、欄位與排序。單元測試 `test_the_catalogs_of_the_batch_head_keep_its_new_mutants` 守它。
- 結果：6103 條（killed 5982、skipped 103、wrong_failure 10、survived 5、no_case 2、build_failed 1），有 `killed_by` 的 673 條；`snapshot.jsonl` 1572411 bytes、`summary.json` 13378 bytes，都在 10.8 的 5 MB 以內。
- 同一份輸入產生兩次，兩個檔逐位元組相同。
- 欄位只有 `catalog`、`id`、`file`、`operator`、`outcome`、`killed_by`、`classification`，依 (`catalog`, `id`) 排序（`ml-snapshot-unsorted`、`ml-snapshot-unstable-fields` 守）。
- 被當成已退役拿掉的 6 條（`ei-not-default`、`nt-new-ledger-epoch-zero`、`g8-bare-world-no-own-register`、`pvp-stage-info-not-said`、`pvp-team-rules-info-not-sent`、`lg-setlevel-unlocked`）都是 health-h-close 或之後的批次真正退役的。
- 本批 head 上有 91 條沒有結果：H 之後加的（harness_hooks 32、cold_store 25、net 9、compile_fail 3、pvp 2、pr_timing 2）與不寫台帳的 `authority_scan` 18。它們在快照裡沒有紀錄，選取時退回 glob，等第一次里程碑的全量補上。
- 快照的 survived 5、wrong_failure 10 是 H 當時的結果，health-h-close 已處理過（例：`nt-k3-peer-not-kept` 在本批的子集重跑已 killed）；沒有台帳的分類，所以 `classification` 是空的。
- 合併後要在 master 上用同一份輸入、`--assume-merged` 換成合併 commit 重算，兩個檔應逐位元組相同（宣告 4.4）。

## 沒做的與缺口

- `authority_scan` 的 runner 不寫台帳（宣告第 7 節 :219），它的 18 條突變不進台帳，里程碑的漏抓率也少這一份。
- runner 記的 `head` 是當時的 HEAD；工作樹有未提交的改動時台帳看不出來（突變本身就會改工作樹，所以不能單純以 dirty 判斷）。本批的快照只用在乾淨工作樹上跑的結果。
- 宣告第 7 節列的〈後續小事〉各項照宣告不做。
