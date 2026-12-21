<!-- batch: v8-arch-gyo2-harness-mutation-ledger -->
# 事前宣告：突變的結果台帳（`harness-mutation-ledger`，2026-12-21）

主會話 12-21 核准（使用者原話「兩份都照你的判斷回覆，讓它們開工」；第 6 節四件事的答覆、第 11 節的兩處修改照主會話）。行號以 master `ba22123fd` 為準。規則類：每次合併等使用者「合併」。

## 0. 出處與核心

- 方案 `docs/architecture/target/v2/harness-adjustment-proposal.zh-Hant.md`：
  - 10.8「突變的上限與結果台帳」（:817-925）：台帳的三個用途、誰來寫、格式與存放、欄位、量的估計、保留規則、停止條件；
  - 第 2 節的表（:77，檢證者的要求）與 12-21 重估（:103、:116，10～15 h）；
  - 10.5（:664、:677）：順序 `mutation-cost` → `mutation-ledger` → `mutation-select`。
- 研究 #538 `docs/architecture/target/v2/mutation-volume-research.zh-Hant.md` §2.1（PIT、Stryker、Dextool 的對照）、§2.5（`killed_by` 的來源與用法）。
- HANDOFF：`-1219-ledger-back-for-calibration`、`-1220-ledger-cap-supersede`（存放以 10.8 為準）。
- 流程文件 `card-flow.zh-Hant.md` 第 4.3 節（突變）、第 9 節（里程碑；`tools/milestones.json` 第一筆是 #539 `59df6e32c`）。
- **使用者的核心**（原話）：「我要的是快，全量作為里程碑收尾後才做的」（`-1219-process-global-plan`）；看了 10.7 之後，上限「這個提示很重要」，台帳「那要不要加回來？」「做一個csv？還是說RAG？還是SQLite來管理？」（`-1219-ledger-back-for-calibration`）。
  - 這張卡屬於**機制**（流程工具）：台帳不改任何突變的判定，只把每次跑的結果留下來。它有三個用途：讓 `mutation-select` 縮小選取（`killed_by`）、排運算子的先後（有用率），以及在里程碑時算漏抓率、校準上限。

## 1. 批次的分類與分工

- **上段**：資料格式。逐次的 JSONL、進 git 的快照 `snapshot.jsonl`／`summary.json` 的欄位，之後 `mutation-select` 與里程碑都依賴它。
- **規則類**：是（`tests/common/mutation/`）。每次合併等使用者「合併」。
- 實作者：本卡 Opus／high（gearbox：理解既有設計後的多檔實作）。
- 審查：
  - 設計審查 Opus／high。
  - 純淨 Code Review Opus／high：runner 與台帳是工具，不是 Engine 機制（navigator〈純粋な Code Review〉）。
  - 檢證者 Opus／high。
  - 問「合併」前的敵對式檢查 Opus／high（只給結果與原始要求）。
- 估時：10～15 h（方案 12-21 重估），**不含** Linux 主機的機器時間。第 5 節 2 的子集重跑約 3～4 h，時段先向主會話約。
- 時間盒（流程文件 4.4）：實作不填。第 5 節 2 的重跑與 #527 重放屬量測，估 4 h 機器時間＋2 h 整理；超過 1.5 倍就停下回報。

## 2. 現況（照程式，不照文件）

1. **runner 只留結果**：
   - `run_mutations.py` 的 `check()`（`tests/common/mutation/run_mutations.py:165-175`）先建置、再跑測試，回傳 `(status, output)`。
   - `main()` 用 `expect` 比對 `output` 判出結果（:236-244），之後只印 `id: outcome`（:245）。
   - 輸出全文、建置與測試各花幾秒，都沒有留下。
2. **結果的種類**：runner 實際印的是 `killed`、`survived`、`wrong_failure`、`build_failed`、`timeout`、`stale`、`no_case`、`skipped`（:200-245）。10.8 欄位表寫的 `killed／survived／invalid／timeout` 四種，和程式對不上（見 4.1）。
3. **Linux 的結果怎麼回來**：
   - 各段的 `segment()`（`tests/common/mutation/container_run.py:867-906`）把 runner 的每一行加上時間戳，寫進 `out/<清單>_<cpu|gpu>.log`。
   - `collect()`（:622-641）把各段的 `out/` 取回 `build/evidence/<名稱>/seg<i>/`。
   - `judge()`（:312-348）從 log 讀出每條的結果，以及兩行之間的秒數（`durations()`，:283-298，建置加測試合在一起）。
   - 結果只在 `summary.json` 的 `outcomes`／`seconds`，沒有逐條的 JSONL。
4. **健檢 H 留下的東西**（主 checkout `build/evidence/gyo2-health-kernel-rest/`、`gyo2-health-game/`、`gyo2-health-kernel-rest-rerun/`）：
   - 兩個 head：kernel-rest 是 `b910406cc`（4773 條，killed 4746），game 是 `58d772a68`（`58d772a68` 是 `b910406cc` 的祖先）。
   - 各段 log 每條一行 `[時間] id: outcome`。**沒有輸出全文，所以沒有 `killed_by`**；秒數只有建置加測試的合計。
   - H 收尾的核准頁（`health-h-close-merge-approval.zh-Hant.md`）記的是處置（退役、移位置、改寫），不是 10.8 的四種分類。
5. **`killed_by` 的來源**：doctest 的主控台報告。
   - 案例有失敗時，在分隔線後印 `TEST CASE:  <名字>`，下面是各層 subcase 名（`build/target/_build/localcheck-mac/_deps/doctest-src/doctest/doctest.h:6927-6957`，`logTestStart`）。
   - 斷言失敗（:7274-7287，`log_assert`）、crash 或例外（:7238-7250）都會印這一段。
   - 但成功的案例只要印了 `MESSAGE`／`WARN`，也會印同一段（:7289-7297，`log_message`）。**只看 `TEST CASE:` 行會把沒失敗的案例算進去**，要看那一段裡有沒有失敗。
   - 名字以 `  Scenario:` 開頭的不印 `TEST CASE:`（:6938）；`git grep 'SCENARIO('` 在 `*.cpp` 沒有命中。
6. **里程碑**：`tools/milestones.json` 只有一筆 #539（`59df6e32c`，12-19）。從那之後合併的 PR 跑的突變都沒有台帳。
7. **沒有台帳的 runner**：`tests/common/authority_scan/run_mutations.py` 是另一支 runner（〈後續小事〉「突變 runner 收斂」那一列），本批不碰（見第 7 節）。

## 3. 成熟方案的對照

本機 `~/Code/GitHome` 沒有突變工具的原始碼。下面引用研究 #538 §2.1、§2.5 查過的文件與原始碼位置；行號是研究卡當時手數的，本卡沒有重新下載核對。

- **Stryker**（JS／.NET）：每個突變在報告 JSON 裡存 `status`、`killedBy`、`coveredBy`，下一次拿它判斷能不能沿用（研究 §2.1：`packages/core/src/mutants/incremental-differ.ts` 約 L397-439、L420-429）。
  - 取它的概念：逐條記結果和殺手測試。
  - 不取：整份報告一個檔、每次覆寫。我們同時有很多張卡在跑，逐次各寫一個檔才不會衝突（10.8 的表）。
- **PIT history**：記每條結果和 killing test，只有被測 class 和殺手測試都沒變時才沿用。研究 §2.1 指出，它看不到殺手路徑上其他程式的改變。
  - 本批**不做沿用**：10.8 已拿掉 rolling，全量只在里程碑跑；`killed_by` 只給選取縮小用。
- **Dextool**：用 SQLite 存結果，看不到的變更靠定期重測補。10.8 比過 SQLite 當主資料，沒採用；只在要交叉查詢時，臨時從 JSONL 灌一份。
- **Google**（G-mut21，研究 §4、方案 10.7）：台帳的三個用途（運算子有用率、`killed_by`、可篩除的累積）照 10.8。
- **本批和它們的差別**：
  - 殺手測試的名字不靠 coverage 建置，直接從 doctest 的輸出解析（研究 §2.5）。
  - `command` 型與 `expect_build_failure` 型的突變，`killed_by` 留空（同研究 §2.5）。

## 4. 產出

### 4.1 runner 寫逐次的台帳（`run_mutations.py`）

- 每跑完一條（含 `skipped`、`stale`、`no_case`），追加一行 JSON。欄位照 10.8，加三個：
  - `head`：被測的 commit，40 字。
  - `catalog`、`catalog_sha256`、`id`、`file`。
  - `outcome`：**直接寫 runner 自己的結果字**（上面第 2 節 2 的八種），不換成 10.8 的四種。換過去會丟資訊，例如 `wrong_failure` 和 `stale` 的意思不一樣，`invalid` 也說不清是哪一種。10.8 的 `invalid` 就是 `build_failed`。
  - `killed_by`：只在 `killed`、而且是 doctest 型時才填（4.2）；其他留空陣列。
  - `build_seconds`、`test_seconds`：`check()` 拆成兩段計時；只有一段的（沒有 `target` 的 `command` 型）另一段寫 0。
  - `platform`：`linux-x64`、`macos-arm64` 這類，由 `sys.platform` 和 `platform.machine()` 得出。
  - `build`：用的是 `builds.json` 的哪一個建置（加的）。tsan 和 test 建置的結果要分得開（方案 10.5 :704）。
  - `operator`、`line_sha`：本批沒有自動產生的突變，一律留空；欄位先有，`mutation-select` 再填。
  - `time`：寫入的 UTC 時間（加的）。合成快照時「同一條只留最後一筆」靠它排先後；它不進快照。
  - `classification`：**不由 runner 寫**（4.4）。
- **寫到哪**：
  - 預設寫在主 checkout 的 `build/evidence/mutation-history/<分支名>/<UTC 時間>-<head 前 9 字>.jsonl`，主 checkout 由 `git rev-parse --git-common-dir` 找。
  - `--ledger <路徑>` 可以改寫到別處（Linux 的各段用它，見 4.3）。
  - **和 10.8 的不同**：10.8 寫的是 `<批次代號>/`。批次代號沒有機械的來源（突變的程式拿不到），分支名有，而且能由 `gh` 對回 PR（`headRefName`）。漏抓率要知道「哪些 PR 沒有台帳」，用分支名才算得出來（4.5）。
  - detached HEAD（容器裡）時，寫在 `detached/` 底下。
- **不改判定**：
  - 結果的判法、印出的 `id: outcome` 行、`X/Y killed` 總結行都不變。`container_run.py` 的 `read_run()` 照舊讀得懂。
  - 台帳只是多寫一個檔。寫失敗（例如沒有權限）就印一行警告，結果與結束碼不變：台帳是給統計用的，不能讓突變的判定跟著它失敗。

### 4.2 `killed_by` 的解析

- 把 doctest 的輸出按分隔線切成段。一段算「失敗的案例」的條件：
  - 有斷言失敗的那幾行：`ERROR:`、`FATAL ERROR:`，或 `test case CRASHED`、`test case THREW exception`；
  - 或案例結束時報成失敗的：逾時、`should_fail` 卻沒失敗、失敗次數不符、斷言太多而中止，在 `test_case_end` 印（doctest.h :7202-7236）。同一處印的「Failed as expected」「Allowed to fail」是標成**沒**失敗，不算。
- 取那一段的 `TEST CASE:` 名字。**只取案例名，不含 subcase**：`mutation-select` 比對的是「被改的案例」（`cases` 的 glob 也是對案例名）。
- 去重、排序。
- 只印了 `MESSAGE`／`WARN` 的成功案例**不算**（第 2 節 5）。這條用單元測試守，測試的輸入照 doctest.h 那幾段的實際格式寫。
- 取所有失敗的案例，**不限於和 `expect` 相符的那一段**。理由：選取時多選比漏選安全，研究 §2.5 的用法是取交集。
- `command` 型（含 `ctest -R …` 跑 doctest 的）不解析，留空（研究 §2.5）。

### 4.3 Linux 的結果自動帶回（`container_run.py`）

- plan 時記下呼叫者的分支名（`git rev-parse --abbrev-ref HEAD`），寫進 `plan.json`。
- 各段跑 runner 時加 `--ledger /work/out/<log 同名>.jsonl`。
- `collect()` 取回 `out/` 後，把各段的 JSONL 依序併成一個檔，放到 `build/evidence/mutation-history/<分支名>/<名稱>.jsonl`。
  - 10.8 的「佇列卡帶回」改成機械做（方案 8.1 O-N1 指出原本要手動）。
  - `classify` 單條重跑的結果也照寫，`time` 比較晚，合成時蓋過前面的。

### 4.4 分類與快照（新工具 `tests/common/mutation/ledger.py`）

- **分類**：
  - `ledger.py classify --catalog C --id I --head H --as <測試缺口|等價|可篩除|契約外> [--note …]`，追加到同一個分支目錄的 `classifications.jsonl`。
  - 分類是判斷，由卡片寫；核准頁照舊用文字寫理由，這裡是結構化的那一份（10.8「誰來寫」）。
  - `ledger.py unclassified [--branch B]`：列出這個分支最後一次跑的每條 `survived` 中，還沒分類的。
  - 把它接進合併的步驟（`tools/merge_step.py`），是流程的改動，見第 6 節 Q3。
- **快照**：`ledger.py snapshot --from <上次快照> --runs <JSONL…> --out tests/common/mutation/history/`。
  - 每個 (`catalog`, `id`) 只留 `time` 最晚的一筆，分類照 (`catalog`, `id`, `head`) 對上。
  - 只寫穩定欄位：`catalog`、`id`、`file`、`operator`、`outcome`、`killed_by`、`classification`。
  - 依 (`catalog`, `id`) 排序，原地覆寫。
  - **只收已合併進 master 的 head 跑出來的結果**（主會話 12-21）：輸入裡 head 不是 master 祖先的紀錄不收，印出來。否則還沒合併的分支的最新結果，會蓋掉 master 上的同一條。第一份快照的子集重跑（第 5 節 2）跑在本批的 head，本批合併後它就是 master 的祖先；所以第一份快照在合併前產生時，暫時把本批的 head 當成已合併（`--assume-merged <head>`），合併後用同一份輸入在 master 上重算一次，逐位元組相同才算數。
  - `summary.json` 記：來源的 head 與每份清單的 `catalog_sha256`（來源不只一個 head 時逐一列出）、各結果的計數、建置與測試秒數的中位數。
  - 快照寫出後檢查 10.8 的停止條件 1（單一檔 > 5 MB），超過就印出來並以非 0 結束。條件 2 是 diff 壓縮後的大小，要在提交之後才量得到，由里程碑的步驟量，`ledger.py` 只印出量法。
- **第一份快照**（10.8、第 2 節表的檢證項）：
  - 來源一：健檢 H 的三份 `summary.json`（kernel-rest、它的 rerun、game）。用一支一次性的轉換腳本轉成 JSONL，放 evidence，不進 repo：舊格式只會出現這一次。
    - `file` 從 H 的 head 上的清單取。
    - 兩個 head 照實記在 `summary.json`。
    - `killed_by` 空，分類空（第 2 節 4）。
  - 來源二：第 5 節 2 重跑的子集。它比 H 晚，`killed_by` 有值，蓋過 H 的同一條。
  - 量：H 的全部條目，約 6100 行、約 2 MB（10.8 的估計：每行約 310 bytes）。

### 4.5 漏抓率（`ledger.py miss-rate`）

- 照 10.8「校準」的算法：
  1. 從 `tools/milestones.json` 取上次里程碑的 commit，到這次的 head；
  2. 在全量的紀錄裡，找出 `survived` 而且分類為「測試缺口」、`find` 所在的行在這段期間被改過的；
  3. 拿它的 (`catalog`, `id`) 對這段期間各分支的台帳，哪一份都沒有的，就是漏抓。
- 「台帳缺 N 份」：
  - 這段期間 first-parent 的合併中，改了程式、但沒有任何一筆台帳的 `head` 落在該 PR 的 commit 範圍內（`<合併>^1..<合併>^2`）的 PR，算缺。
  - **不靠目錄名判斷**（主會話 12-21）：同一個分支會對到好幾個 PR（例：`claude/gyo2-master-prep-a3dc29` 對到 #529、#533、#534、#535）。目錄照樣用分支名，只用來存放。
  - 只被缺的那幾個 PR 改過的行上的缺口，不計入漏抓率，另外列出（10.8 的 should 8）。
  - 現在從 #539 到本批落地之間的 PR 都沒有台帳，第一次里程碑會照實列出來。
- 輸出：漏抓條數、缺的台帳份數、逐條明細。
- 檢證時用假的里程碑資料（暫時的 git repo、手寫的台帳與分類）算一次，結果要和手算的相同（第 2 節表的檢證項）。

### 4.6 條款突變（`tests/common/mutation/runner_mutations.json`，前綴 `ml-`）

每條要 killed，守的是「刪掉也沒有測試會失敗」的接線。暫定 8 條，實作時照實增減，數量寫進 dev_log：

- 不寫台帳；
- `killed_by` 把只印了 `MESSAGE` 的成功案例算進去；
- 建置與測試秒數對調或合併；
- `collect` 不帶回台帳；
- 快照沒排序；
- 快照寫進不穩定的欄位；
- 漏抓率把沒改過的行上的缺口算進去；
- 缺台帳的 PR 沒有排除。

## 5. 驗證

1. **runner 的結果不變**（本批不改判定，所以這一項是對照，不是「改判定的檢證」）：
   - 用 `tests/common/mutation/` 的單元測試，加上 Mac 跑一份小清單（`runner_mutations.json` 全部）：結果、印出的行、結束碼和本批之前相同；
   - 台帳的行數等於跑的條數。
2. **子集重跑**（Linux；時段先向主會話約；需要第 6 節 Q1 的答覆）：
   - 選法：#527（`25d74d810..2528e3ff5`）用 `select_proto.py` 選出的第 3 種（殺它的測試被改過的），約 650～750 條。
     - 只取兩邊內容相同的：#527 合併時與本批 head 上，條目的 JSON 相同，而且 `find` 仍只命中一次。
     - 確切清單在動工後的第 1 步機械產生，放 evidence。
   - 用本批的 runner 在本批的 head 上跑：
     - 結果和 H 逐條相同（像 mutation-cost 的檢證 1）；
     - 每條 `killed` 的 doctest 型突變都有 `killed_by`（空的逐條列出原因）。
3. **#527 重放**（第 2 節表的檢證項；檢證者 Opus／high 看實際資料）：
   - 舊：#527 的第 3 種，用 `cases` 的 glob 選。新：被改的案例和快照的 `killed_by` 有交集才選；沒有紀錄的退回 glob。案例外的 fixture 改動仍算整檔（研究 §2.5）。
   - **第 2 節表的原文是「選到的仍包含原本選到、且當時殺得掉的突變」**（主會話 12-21 判：下面是把字面修正成它原本要守的性質，**不是放寬**）。照字面，它在設計上不會成立：一條突變的 glob 碰到被改的案例，但真正殺它的案例沒改，它在 #527 時照樣殺得掉，新選法卻故意不選它。這正是 `killed_by` 要縮掉的部分。
   - 所以照它要守的性質改寫成兩件（第 6 節 Q4，主會話同意），檢證者照 Q4(a)、Q4(b) 判：
     - (a) 舊選、新不選的每一條，逐條列出它的 `killed_by` 和 #527 改過的案例，證明兩者沒有交集；
     - (b) 新選法沒有漏掉「`killed_by` 和 #527 改過的案例有交集」的任何一條，包括研究 §2.2 的 `pvp-stage-info-not-said`：它在 fixture 那條路徑上仍被選到。
   - 新舊的條數與差異逐條放 evidence。
   - 新的選法只寫在 evidence 的重放腳本裡，**不進** `container_run.py`：選取是 `mutation-select` 的範圍。
4. **漏抓率**：照 4.5 的假資料。
5. **快照**：
   - 只有穩定欄位、依 (`catalog`, `id`) 排序；
   - 同一份輸入重跑兩次，逐位元組相同；
   - 大小在 10.8 的停止條件內。
6. 單元測試、本機檢查、L1 三平台綠；條款突變 Mac 全部 killed。

## 6. 主會話的答覆（12-21）

- **Q1 第一份快照的 `killed_by` 從哪來 → A**：只重跑第 5 節 2 的子集，約 650～750 條。Linux 主機分給本批；開跑和跑完各告訴主會話一聲。cold-store 卡可能同時在主機上跑本機檢查（4 CPU），seed 用預設 12 CPU，合計 16，在上限內。快照的其他條目 `killed_by` 空，`mutation-select` 對它們退回 glob，等第一次里程碑的全量補上。
  - 比過：B 全部重跑（約 6100 條，Linux 約 28～30 h）；C 不重跑、#527 重放延到 `mutation-select`（本批的檢證項做不了，解析也沒在真實資料上驗過）。
- **Q2 逐次台帳的目錄用分支名 → 同意**，加上 4.5 的「不靠目錄名判斷 PR 有沒有台帳」。方案 10.8 的路徑加註指向本宣告。
- **Q3「每條存活都有分類」接進 `tools/merge_step.py` → 不在本批**，交 `mutation-select`（要分類的是「選到並跑過」的那一組，由它的 plan 決定）；本批先提供 `unclassified`。
- **Q4 第 5 節 3 的檢證項 → 同意用 5.3 的 (a)(b) 取代原文**，檢證者照 Q4(a)、Q4(b) 判。這是把字面修正成原本要守的性質，不是放寬。

## 7. 〈後續小事〉裡碰到本批範圍的（`rebuild-batch-plan.zh-Hant.md`，行號照 `ba22123fd`）

- :176 container_run #516 的三件：
  - (1) 改由 doctest 列案例：是選取與 GPU 判別的事，交 `mutation-select`；
  - (2) `estimate` 少估：本批不動估時；
  - (3) `authority_scan` 被選到時 KeyError：plan 的選取，交 `mutation-select`。
  - 三件本批都不做。
- :219「突變 runner 收斂」：`authority_scan` 的 runner 不寫台帳，它的 18 條突變不進台帳。本批不收斂，理由是兩支的差別（清 `__pycache__`）和台帳無關。在 dev_log 寫明這個缺口，里程碑的漏抓率也照實少這一份。
- :232「完整重跑變慢，原因沒查」：本批不查。之後的全量會留下逐條的建置與測試秒數，下次查時有資料。
- :162(b)（清單說明裡的 `python3 -I`）、:174（GPU 設定兩份）：不碰那些地方，不做。

## 8. 停止條件

1. 台帳的欄位要改 `-1217-mutation-principle` 以外的判定 → 停，交使用者（第 2 節表）。
2. 第 5 節 1 有任何一條結果和之前不同 → 停（本批不改判定）。第 5 節 2（主會話 12-21 改）：H 跑的是 `b910406cc`，這次在本批的 head 上跑，中間合了 #540、#541、#556 等。結果和 H 不同的每一條，都要對出中間哪個 commit 改了它 `find` 所在的檔、或殺它的測試；對出來的逐條列進 evidence，**對不出來的才停**。
3. 子集重跑裡，`killed` 的 doctest 型突變有 `killed_by` 是空的，而且不是 4.2 預期的情況（例：crash 的格式不同）→ 停，回報解析的前提錯在哪。
4. #527 重放時，舊選、新不選的突變中，有 `killed_by` 和 #527 改過的案例有交集的 → 停（照設計不該發生，表示選法或資料錯了）。
   - #527 之後若有測試案例改了名字，`killed_by`（本批 head 上的名字）會和 #527 改過的案例名對不上。碰到時照 git 對出改名的 commit，把新舊名字當成同一個案例判；判法與逐條結果寫進 dev_log（主會話 12-21）。
5. 快照超過 10.8 的停止條件（單一檔 > 5 MB）→ 停。
6. 實作要動 `container_run.py` 的選取（`select`／`plan` 選哪些突變）→ 停，那是 `mutation-select` 的範圍。
7. 估時超過 1.5 倍（15 h × 1.5）→ 停下回報。

## 9. PR 大小

- 第一份快照約 6100 行（一條突變一行，產生的資料），加上程式、測試與文件，additions 會超過 2000 行。
- **不拆**：快照必須和產生它的 `ledger.py` 同一個 PR，審查才對得上。快照由腳本產生，審查看產生它的程式與 5.5 的檢查，不逐行看。
- `.gitattributes` 把 `tests/common/mutation/history/*.jsonl` 標成 `linguist-generated`，GitHub 的 diff 預設摺起來。

## 10. 不做的

- rolling、沿用舊結果（10.8 已拿掉）。
- 選取改用 `killed_by`（`mutation-select`）。
- 運算子有用率的計算：本批沒有自動產生的突變，資料是空的。`operator` 欄位先有，算法留給 `mutation-select`（方案 10.8 上限的第 3 步）。
- 冷庫（`cold-store`）。

## 11. 核准時的修改（主會話 12-21）

- 停止條件 2：第 5 節 2 的結果和 H 不同時，先對出中間改了 `find` 所在檔或殺手測試的 commit，對不出來才停（第 8 節）。
- 漏抓率判斷「PR 有沒有台帳」看台帳的 `head` 是否落在該 PR 的 commit 範圍，不看目錄名（4.5）。
- 快照只收已合併進 master 的 head 的結果（4.4）。
- 測試案例改名時 `killed_by` 對不上的判法寫進 dev_log（第 8 節 4）。
- `harness-mechanism-ledger.zh-Hant.md` 要補的那一列，本批快合併時交主會話排時間，本批不改。

## 12. 實作時的修訂（本卡 12-21，主會話合併前看 diff）

- **`ledger.py snapshot --catalogs-at <commit>`（宣告外新加的選項，預設 `--master`）**：
  - 快照要拿掉「已退役」的突變：它的結果還在台帳裡，但清單裡已經沒有這條，留著就是一筆不對應任何突變的紀錄。判斷退役要看某個 commit 上的清單。
  - 原本固定看 `--master`。但第一份快照是在本批合併**之前**產生的（4.4 的 `--assume-merged`），本批新加的 `ml-` 條目還不在 master 的清單上，會被當成已退役拿掉；合併後在 master 上重算時它們又會出現，「同一份輸入重算逐位元組相同」就不成立。
  - 所以加這個選項，讓第一份快照看本批 head（已 merge master）的清單。合併後在 master 上重算時不給它（預設 master），master 的清單就是本批 head 的清單，兩次結果相同。
  - 它也是下一點「只收合規紀錄」比對條目、建置與平台時用的清單。
- **快照只收合規紀錄（收緊；審查 #4(b)，主會話 12-21 判斷）**：
  - 一筆紀錄要同時符合三件，才進快照；用 `--catalogs-at` 的清單比：
    - 條目：紀錄的 head 上的條目，和 `--catalogs-at` 上的條目相同（JSON 相等）。條目改過（find、cases、expect、platforms 等）的結果，說的是另一條突變。
    - 建置：紀錄的 `build` 等於清單要求的 build（`builds.json`；清單沒寫就是 `test`）。
    - 平台：突變有 `platforms` 時，紀錄的平台在其中。
  - 不合的只是不進快照，逐次台帳的原始紀錄一筆都不刪；排除的筆數依「結果：原因」記進 `summary.json` 的 `excluded`，產生時也印出。
  - 理由：健檢 H 在 Linux 用 test 建置跑了 tsan 清單（那時清單還沒有 `build` 與 `platforms`），5 條 survived 本身無效；照舊的規則，之後 Mac 的 killed 與 Linux 的 survived 誰進快照，看誰最後跑。H 也有 43 條描述的是之後改過的條目。
  - 這是收緊：第一份快照裡有 238 條突變沒有有效紀錄（本批 head 上 6194 條中的 5956 條有），`mutation-select` 對它們退回 glob，只會多選，不會少選，等第一次里程碑的全量補上。
  - 同一個 head 上不同平台的有效結果不同時，快照只留一筆；這些突變列進 `summary.json` 的 `platforms_differ`，產生時印出警告。「殺手隨平台不同」的風險交給里程碑的漏抓率去量（交 `mutation-select` 的清單）。
  - 條款突變：`ml-snapshot-admits-changed-entry`、`ml-snapshot-admits-other-build`、`ml-snapshot-admits-other-platform`、`ml-snapshot-keeps-excluded`、`ml-platforms-differ-unlisted`。
- **快照與 `unclassified` 選「最新一筆」的規則（卡片提出，主會話 12-21 同意）**：4.4 的原文是「每個 (`catalog`, `id`) 只留 `time` 最晚的一筆」。實作改成兩點：
  - 先比紀錄的 head 的 commit 時間，較新的 head 為準；同一個 head 再比 `time`。理由：`classify` 會在 base（較舊的 commit）上重跑，寫入時間比 head 的結果晚；只比 `time` 的話，舊程式的結果會蓋掉新程式的結果。審查也指出 `unclassified` 原本只比 `time`，會讓 head 的存活被 base 的重跑藏起來，已改成同一個規則（`ml-unclassified-by-time-only` 守）。
  - skipped（沒跑）的紀錄不蓋掉跑過的，上一份快照的結果也一樣（審查指出原本只在同一批 runs 之內有效，已補上，`ml-snapshot-skipped-replaces-previous` 守）。理由：沒跑不是任何結果；Linux 全量會把只在 Mac／Windows 跑的突變記成 skipped。
  - 已知的取捨（純粹的 Code Review #9）：commit 時間不是祖先關係，cherry-pick 或時鐘偏差可能排錯；兩條平行分支看 commit 時間，同秒看輸入順序。
- **條款突變 8 → 22 條**（4.6 寫「暫定 8 條，照實增減」）：多的 14 條是：
  - `ml-snapshot-takes-unmerged-heads`、`ml-miss-rate-ledger-by-any-head`：守第 11 節的修改（只收已合併的 head、依 head 判斷 PR 有沒有台帳）；
  - `ml-snapshot-latest-by-time-only`、`ml-unclassified-by-time-only`、`ml-snapshot-skipped-replaces-previous`：守上一點的排序與 skipped；
  - `ml-miss-rate-any-ledger-ran`：漏抓率的「跑過」只算改了那一行的 PR 自己的台帳（里程碑的全量也寫在同一個目錄，不限定的話 missed 永遠是 0）；
  - `ml-killed-by-counts-excused`：should_fail、may_fail、expected_failures 的案例照 doctest 標成沒失敗的，不算殺手（4.2 寫明不算）；
  - `ml-collect-ledger-failure-stops-judgement`、`ml-runner-crashes-without-git`：台帳寫不進去、沒有 git 時，判定照常（台帳不改判定）；
  - 上一點「只收合規紀錄」的 5 條。
- **分類的值用英文**：4.4 寫的四類，在 `classify --as` 與快照裡寫成 `test-gap`、`equivalent`、`filterable`、`out-of-contract`（資料是英文，和其他欄位一致）。
- **漏抓率的報告多兩類**：`selected`（改了那一行的 PR 的台帳跑過它）、`not_by_a_pull_request`（改它那行的是直接 commit），和 `missed`、`only_without_ledger` 並列，條數都列出。
- 快照的 CLI 參數名是 `--previous`（4.4 寫 `--from`）；`--classifications` 不給時讀 history 裡全部的 `classifications.jsonl`（和 `miss-rate` 一致）。
