<!-- batch: v8-arch-gyo2-harness-mutation-select -->
# 事前宣告：突變的選取（`harness-mutation-select`，2026-12-21）

使用者 2026-12-21 核准動工（`3b34b8844`；原話「照建議，Python 另開卡、刪掉的符號要報錯，核准動工」：Q1-B、Q2-A；主會話轉）。行號以 master `183ab3bd9` 為準。規則類（`tests/common/mutation/`）：每次合併等使用者說「合併」。

## 0. 出處與核心

- 方案 `docs/architecture/target/v2/harness-adjustment-proposal.zh-Hant.md`：
  - §2.1（:131-207）：scope `change` 的三種選取、限界、`killed_by` 交集、共用模組、同批修的 (a)(b)(c)、改動行的自動產生（範圍、產生規則、身分與種子、target、判定、上限、檢證者加驗）；
  - 第 2 節的表（:75，檢證者、停止條件 (1)(2)(3)）與 12-21 重估（:104，14～20 h）；
  - 10.2 第 2、3 點（:513-596）：先後、人手清單與自動產生是兩種驗證器；
  - 10.3（:603-645）：五類運算子、對照組的結果與「合判：高」；
  - 10.8（:817-925）：上限 7 × 改動檔數、取捨順序 0～3、漏抓率（校準）。
- #558 的交接：`docs/dev_logs/2026_12_21_gyo2_harness_mutation_ledger.zh-Hant.md`〈交給 `mutation-select` 的清單〉。
- 研究 #538 `mutation-volume-research.zh-Hant.md` §2.1（PIT history、StrykerJS incremental）、§2.5（`killed_by`）、§4（Google 只對改動行產生少量突變）。
- 流程文件 `card-flow.zh-Hant.md` 第 4.3 節（突變的三種與合併條件）。
- **使用者的核心**（原話）：「我要的是快，全量作為里程碑收尾後才做的」（`-1219-process-global-plan`）。
  - 每個 PR 只跑和這次改動有關的突變：選得準（該選的不漏，第 1～3 種＋自動產生）、跑得快（上限、沿用沒改到的結果）。完整清單的全量只在里程碑跑。
  - 這張卡屬於**機制**（流程工具）：選取規則以後每張卡都會用。所以規則寫在一個模組裡，`container_run.py plan` 與本機 `run_mutations.py` 共用；可調的數（係數 7、運算子的順序）放資料檔，不寫在程式裡。

## 1. 批次的分類與分工

- **上段**：改的是每張卡的驗收關卡（合併條件第 3 項「突變已分類」選哪些），也是規則類。
- **規則類**：是（`tests/common/mutation/`、各處的突變清單）。
- 模型／檔位（navigator、gearbox）：
  - 實作者：本卡 Opus／high（理解既有設計後的多檔實作）。
  - 設計審查：Opus／high（對照本宣告）。
  - 純淨 Code Review：Opus／high。突變工具是工具，不是 Engine 的機制（方案第 2 節的表、D3）。
  - 檢證者：Opus／high，照方案第 2 節的表（第 5 節）。
  - 問「合併」前的敵對式檢查：Opus／high，只給成果物與原始要求。
  - 子代理都明示模型與檔位，不繼承。
- 估時：14～20 h（方案 12-21 重估，含自動產生）；Q1 選 A 另加 5～7 h。不含 Linux 主機的排隊與機器時間。
- 時間盒（流程文件 4.4）：實作不填。第 5 節的重放屬量測，估 3 h（只讀 git），超過 1.5 倍就停下回報四件事。

## 2. 現況（照程式，不照文件）

- `tests/common/mutation/container_run.py`
  - `select()`（:99-114）：`changed-files`＝`file` 在 diff 裡，或 `before.get(id) != m`（新加或改過）。`SCOPES`（:67）只有 `changed-files`、`catalogs`、`all`；`plan` 預設 `changed-files`（:971）。
  - `BASE_REF = "origin/master"`（:60），寫死的分支名。本機 `git symbolic-ref refs/remotes/origin/HEAD` 回 `refs/remotes/origin/master`。
  - `group()`（:237-241）對沒有 `target` 也沒有 `command` 的突變丟 `KeyError`：`tests/common/authority_scan/mutations.json` 的 18 條（它有自己的 runner，`file` 相對於它自己的目錄）。
  - 段（`segment()`，:901-）從 clone 裡讀清單：`source / catalog`（:915）；`start` 用 `docker.put` 把工具與 `run.json` 放進 seed volume（:573-574）。
- `tests/common/mutation/run_mutations.py`：一次跑一份清單（`--catalog`），`--only` 手選 id；沒有依 diff 選取的入口。台帳的 `operator`、`line_sha` 固定寫 null（:284）。`expect` 為空字串時 `re.search("", …)` 一定成立，所以「目標失敗就算殺掉」不必改判定。
- `tests/common/mutation/ledger.py`：分類以 (catalog, id, head) 為鍵；快照只收 master 清單上還在的突變（`retired_since`）。
- 清單：97 份、6205 條（`command` 662、`cases` 5440、只有 `target` 85、都沒有 18）。`platforms` 的值：`darwin` 115、`linux` 82、`win32` 66、`windows` 1（`od-win-connreset-on`，`docs/architecture/plans/os-subsystem/scripts/mutations.json:2471`）。
- 現有 `find` 不是剛好一處的（`find_replace.mutate`，HEAD 上掃全部清單；`authority_scan` 的 18 條另算，見上）：5 條，都是 0 處。
  - `docs/architecture/target/v2/scripts/net_mutations.json`：`wg-pause-skipped`、`wg-peer-ready-before-asked`、`wt-f-refused-told-ready`、`wt-f-refused-sent`；
  - `docs/architecture/target/v2/scripts/orchestration_mutations.json`：`or-skeleton-after-units`。
  - 照 §2.1 第 1 點「列出交主會話，不在這批改寫別線的清單」。新規則下，碰到這兩個 `file` 的 PR，`plan` 會報錯（第 4.1 節）。
- CMake：測試執行檔由 `add_executable` 與包裝函式定義，例 `gyo_kernel_test_executable()`（`tests/common/kernel/CMakeLists.txt:39`）、`gyo_game_add_executable()`（`build/cmake/GyoGameProject.cmake`）。#558 的 `select_proto.py` 只認 `add_executable`，kernel 的同目錄過濾因此失效（#558 dev_log 5.3）。
- doctest 的 `-tc` 比對（doctest.h `wildcmp`）：只有 `*` 與 `?`，預設不分大小寫；逗號分隔、`\,` 跳脫（`run_mutations.case_filters`）。`fnmatch` 會把 `[...]` 當字元類，不同（#558 交接）。
- 原型（主 checkout `build/evidence/`）：`v8-arch-gyo2-harness/adversarial-scripts/proto_v4.py`、`v8-arch-gyo2-harness/control-group/gen.py`、`v8-arch-gyo2-harness/review/b3b_recalc.py`、`v8-arch-gyo2-harness-mutation-ledger/replay527.py`。只當參考，正式實作重寫進模組。

## 3. 成熟方案的對照

- **只對改動行**：Google（研究 #538 §4，方案 10.4、10.7 補充 1）在 review 時只對改動行產生突變、每檔有上限、篩掉 arid 行；cargo-mutants 的 `--in-diff` 也只突變 diff 碰到的函式。本批的第 1 種與自動產生照這個做；上限照 10.8 放在「跑」，因為我們每條要重建一次。
- **沿用上次的結果**：StrykerJS incremental（#538 §2.1，`incremental-differ.ts` 約 L397-439）在「突變的範圍沒被 diff 碰到、殺它的測試沒變」時沿用上次的結果；PIT history 也是同樣的條件。本批的「審查改了程式之後只重跑被改到的」（§2.1〈身分與種子〉）就是這個條件，把「上次」限定在同一條分支、已寫進台帳的結果（第 4.5 節）。
  - 兩者的限界（被測程式的依賴變了抓不到）和 §2.1 的限界相同，照方案交給里程碑全量。
- **誰殺了它**：PIT 的 killing test、Stryker 的 `killedBy`，本批用台帳的 `killed_by` 縮第 3 種（#538 §2.5）。
- **測試屬於哪個執行檔**：成熟工具問建置系統（cargo-mutants 用 `cargo metadata`、Mull 用 `compile_commands.json`）。~~本批的 `plan` 只讀 git（不 configure），所以照方案用文字解析 CMake~~（第 13 節 Q3-A：改用 CMake File API，第 4.2 節）。

## 4. 產出

### 4.1 選取模組（新檔 `tests/common/mutation/selection.py`；原寫 `select.py`，第 13 節）

- 新的 scope `change`，`container_run.py plan` 的預設改成它；`changed-files`、`catalogs`、`all` 保留（搬 master 前的健檢、里程碑的全量照舊用）。
- 輸入：base、head（commit），以及一個在 head configure 過的建置目錄（第 4.2 節）。程式與清單從 git 讀；測試目標的對應從建置目錄的 CMake File API 讀。
- 輸出：每條選到的突變帶「理由」（下面四種來源的哪一種、對到哪一行或哪個案例）與「是否計入上限」；另外輸出自動產生的清單（第 4.3 節）。
- **第 1 種：改動行上的**
  - 檢查的突變：`file` 在這次 diff 裡（含刪除、改名）的，與這次新加或改過的。
  - head 的 `file` 裡找 `find`（照 `find_replace` 的換行規則）。不是剛好一處 → `plan` 報錯並列出 id，不略過（#474）。
  - `find` 的行範圍和 `git diff -U0 base head -- file` 的 head 側改動行相交就選；只刪不加的 hunk 算刪除點的上下兩行。
  - `file` 被刪掉的突變：`plan` 報錯並列出（突變該跟著退役或改寫，同一個 PR 處理）。
- **第 2 種：新加或改過的**：新加，或會影響執行的欄位（`file`、`find`、`replace`、`target`、`cases`、`command`、`platforms`、`expect`、`guards`）有一個不同；只改 `what`、`description` 不算（第 12 節）。清單改名時用 `git diff -M --name-status` 找 base 側的同一份。
- **第 3 種：殺它的測試被改過的**
  - 先求「被改的案例」（head 側與 base 側都算）：
    - doctest 案例（`TEST_CASE`、`TEST_CASE_FIXTURE`、`SCENARIO`、`TEST_CASE_TEMPLATE`）裡的改動 → 那個案例；
    - 案例外的改動（檔案層的 helper、fixture，含兩個案例之間的）→ 該檔所有案例（#558 交接：原型只算給前一個案例）；
    - 沒有案例的測試原始檔（共用 helper 標頭）→ 測試目錄內遞移 `#include` 它的測試檔，所有案例（#558 交接：原型整個忽略）；
    - 非原始碼（golden、fixture、測試 shader）→ 它所在測試目標的所有案例。
  - 測試檔屬於哪個執行檔：第 4.2 節。
  - 再選突變：
    - 台帳快照有 `killed_by` 的（`tests/common/mutation/history/snapshot.jsonl`）：殺手 ∩ 被改的案例非空才選。
    - 沒有有效紀錄的：照 glob。有 `cases` 的，被改案例在該突變 `target` 的執行檔裡、名字符合任一篩選（doctest 的比對：`*`、`?`、不分大小寫、`\,` 跳脫，不用 `fnmatch`）；只有 `target` 的，該執行檔有任一案例被改。
    - `command` 型：`{exe:NAME}` 當 target、`--test-case=`／`-tc=` 當 cases；`ctest -R` 的樣式比對測試名稱；`command` 裡的 repo 路徑有改也選。
- **自動產生**：第 4.3 節。
- **上限**（10.8）：第 4.4 節。
- **沿用**：第 4.5 節。
- 「只跑自己這一層」不另寫規則：四種都從這次的 diff 出發。

### 4.2 測試目標的對應：CMake File API（第 13 節 Q3-A）

- ~~只讀 git 的文字解析~~（12-21 量測：沒有同檔清單的產品檔 608 個裡約兩成解不出，`cmake_probe.txt`；使用者定 Q3-A）。
- 來源：一個在 head configure 過的建置目錄（`--build-dir`；預設是清單的 `test` 建置）。plan 在它底下寫 `.cmake/api/v1/query/codemodel-v2`，重跑一次 `cmake <建置目錄>`，讀 reply：
  - 每個 target 的名字、種類、原始檔（`sources[].path`）、直接相依（`dependencies`）；
  - 測試執行檔＝CMake 寫給 ctest 的測試（`CTestTestfile.cmake`；原寫 `ctest --show-only=json-v1`，第 13 節）所跑的執行檔，加上清單引用的 target 與 `{exe:NAME}`；
  - 建置目錄的來源樹（`CMakeCache.txt` 的 `CMAKE_HOME_DIRECTORY`）的 `HEAD` 必須是這次的 head，且 CMake 檔沒有未提交的改動；否則報錯。
- 對應：
  - 測試原始檔 → 原始檔清單含它的測試執行檔；不在任何 target 的原始檔裡的（golden、fixture、刪掉的測試檔）→ 目錄最接近的測試執行檔（target 所在目錄是它的最長前綴）。
  - 產品原始檔 → 含它的 library → 直接相依它的測試執行檔；標頭不在原始檔清單時，改用遞移 `#include` 它、而且在某個 target 裡的檔。
- **限界**：只看得到這個平台 configure 進來的檔。沒有出現在 codemodel、也不是被 include 的檔，列成「本平台不編譯」。Linux 的 `plan` 在 Mac 上跑，所以只在 Linux 或 Windows 編的檔會落在這一類；這類檔的突變照舊由第 1、2 種從清單選（它們的 `target` 由清單寫明），自動產生與第 3 種的對應列出不跑。
- **報錯與列出**（第 13 節 Q4-B）：
  - 解析失敗 → `plan` 報錯：清單引用的 `target`（或 `{exe:NAME}`）在 codemodel 裡找不到、reply 讀不到、建置目錄不是這個 head。
  - 沒有測試會跑到 → 不報錯，列出：改動的產品檔所屬 library 沒有任何測試執行檔相依（或不屬任何 target，例：examples 的 `main.cpp`）。plan 的摘要與 `plan.json` 列出這些檔與改動行數，核准頁照列。

### 4.3 改動行的自動產生（`selection.py` 的一部分）

- **範圍**：head 側改動行；只看被測的 C/C++ 原始檔（`.cpp`、`.cc`、`.c`、`.hpp`、`.h`、`.inl`、`.mm`），不看測試檔（測試目錄與 `*Tests.cpp`）、CMake、腳本、清單、shader。Python 見 Q1。
- **產生規則**：照 10.3 的五類，把對照組 `gen.py` 的產生器收進模組。每行最多一條，`find` 用整行（含換行）且必須剛好一處，否則跳過該行（跳過的行數印在 plan 的摘要裡）。對照組之後的兩項修正：
  1. 不對字串串接產生 `+`↔`-`（運算元一邊是字串字面值、`std::string(…)`、`std::to_string(…)`）。
  2. 降權：帶初值的區域變數宣告上的 `0`↔`1`；`if (A op B) A = B;`（或 `B = A;`）上的 `<`↔`<=`、`>`↔`>=`。排在同一行其他可套的運算子之後；整行只剩它時，排在上限取捨的最後。
- **身分**：`id = auto:<file>:<行內容 sha256 前 12 碼>:<operator>`；`line_sha` 是行內容的 sha256。行號不進身分。日常不抽樣，所以不用種子。
- **要跑的 target**，依序：
  1. 同檔人手清單的 `target`（多個時取條目最多的；同數時取名字排序第一個，固定可重現）；
  2. 第 4.2 節的 File API 對應：原始檔所屬 library → 直接相依它的測試執行檔（多個時取遞移相依最少的，同數取名字排序第一個；第 13 節 Q5-A）；
  3. 都取不到 → 不報錯，列成「沒有測試會跑到」或「本平台不編譯」（第 4.2 節，第 13 節 Q4-B）。
  - `platforms`：同檔人手清單的條目都寫同一組 `platforms` 時沿用；否則不寫。
- **判定**：`expect` 為空，目標任一失敗就算殺掉（runner 不改）。
- **不寫進清單檔**：每次 plan 時產生一份暫時的清單，放在證據目錄（本機：主 checkout 的 `build/evidence/mutation-select/<分支名>/`；Linux：`<evidence>/<name>/`，`start` 用 `docker.put` 送進 seed 的 clone）。清單頂層帶 `"name": "auto"`，runner 的台帳以它當 `catalog`（第 4.6 節），快照的鍵因此穩定。
  - 結果寫進台帳（`operator`、`line_sha` 有值）。存活由卡片用 `ledger.py classify` 分類；屬宣告條款的缺口再寫成人手突變進清單（10.2 第 3 點）。
  - 快照照 #558 的規則只收 master 清單上的突變，所以自動產生的不進快照（10.8 的限界：漏抓率只量清單這一側）。運算子的有用率改從逐次台帳與分類檔算（第 4.4 節）。

### 4.4 上限與取捨（10.8）

- 上限 ＝ 係數 × 改動的檔數（原始檔＋測試檔）。係數 7 放在資料檔 `tests/common/mutation/select.json`（流程文件第 3 節第 6 項：預設值放資料），程式不寫數字。
- 取捨順序：
  - 0：條款突變全取、不計入上限。「這次宣告的條款」＝這次 PR 新加的條目所帶的 `guards` 標籤（10.8 的 (b)），加上 `--clause TAG`（可重複）給的；帶這些標籤的條目都算。其他帶 `guards` 的照一般選取、計入上限。
  - 1：上限的至少一半保留給改動行（第 1 種＋自動產生）；第 3 種用其餘名額；哪一類用不完，名額給另一類。
  - 2：改動行之內，既有清單的條目（含第 2 種）先，再取自動產生；每行最多 1 條。
  - 3：自動產生的依運算子排序。台帳沒資料時用固定順序（關係 → 邏輯 → 算術 → 常數 → 回傳，降權的兩種最後）；某運算子在逐次台帳裡已分類的存活達到 `select.json` 的門檻後，依「有用率」（存活裡 `test-gap` 的比例）排。門檻也放 `select.json`。
  - 同一層之內的先後固定（檔名、行號、id），同一份輸入兩次選出相同的集合。
- 第 2 種（新加或改過的）放在哪一層（10.8 沒寫，主會話 12-21 判，第 12 節）：在改動行上的歸第 1 層；不在改動行上的用第 3 層的名額，並在第 3 層裡排在「殺它的測試被改過的」前面。理由：它們是這次 PR 自己改的驗證，被切掉就等於清單的改動沒跑過就合併。
- plan 的摘要印出：上限、各層選到與被切掉的條數、被切掉的 id（存進 `plan.json`）。

### 4.5 沿用同一條分支已跑過的結果（§2.1〈身分與種子〉）

- `plan` 讀這條分支的逐次台帳（`build/evidence/mutation-history/<分支名>/`）：某條選到的突變在先前的 head P 上有結果（killed、survived 且已分類），而對 P..head 用同一套規則再選一次時**沒有**選到它（它的行沒被改、殺它的測試沒被改、條目沒變），就沿用 P 的結果，不重跑；plan 列出沿用了哪些、沿用自哪個 head。
- 沿用的存活，分類在 P 上，`ledger.py unclassified` 照現行規則看最新結果，所以不必改 `ledger.py`。
- 只沿用同一平台的結果（主會話 12-21，第 13 節 F2）；自動產生的突變，它要跑的測試執行檔在 P..head 有案例被改就重跑（第 13 節 F1）。
- `--no-reuse` 關掉沿用（例：跟上 master 之後想全部重跑）。
- 這對應 #558 交接第 1 項：「同一條突變在新 head 上是否仍算 equivalent，是選取的規則」。本卡的規則：沒被重選就沿用，被重選就重跑、重分類。

### 4.6 `run_mutations.py`

- 加 `--changed-since BASE`：用 `selection.py` 選這份 `--catalog` 的突變（取代 `--only` 手選），每條印出理由；`--catalog` 指向自動產生的清單時照常跑。（審查後改成 `--selection FILE`，第 13 節 Q8-A。）
- `selection.py` 自己的 CLI 印出這次每份清單要下的 runner 指令（含自動產生的那份與它需要的 build），卡片照著跑，不手選。
- 台帳：`operator`、`line_sha` 取自突變條目（沒有時 null）；清單頂層有 `name` 時以它當 `catalog`。判定不變。

### 4.7 `container_run.py`

- `plan` 改用 `selection.py`，預設 scope `change`；`--base-ref` 的預設改讀 `git symbolic-ref refs/remotes/origin/HEAD`，讀不到 → 報錯、要求給 `--base-ref`，不換成另一個寫死的分支名（(c)）。
- 自動產生的清單存進 `plan.json`，`start` 送進 seed，段照一般清單跑。
- (a)：沒有 `target` 也沒有 `command` 的清單（`authority_scan`）在 `plan` 排除，摘要列出「用自己的 runner：<清單>」；`group()` 不再丟 `KeyError`。

### 4.8 清單的修正

- (b)：`od-win-connreset-on` 的 `platforms` 改成 `["win32"]`。全部清單的 `platforms` 值掃過一次，只有這一條（第 2 節）。不加常駐的檢查（AGENTS §3：不加防誤用的守衛）。這條帶 `guards`，改的是 `platforms`：收緊（原本哪裡都跳過，改後在 Windows 跑），列進核對清單。
- 〈後續小事〉:162(b)：`docs/architecture/plans/kernel/scripts/mutations.json`、`docs/architecture/target/v2/scripts/base_mutations.json` 的 `description` 裡的 `python3 -I -B` 改成 `python3 -B`（只改說明文字）。

### 4.9 條款突變（`tests/common/mutation/runner_mutations.json`，前綴 `sel-`）

- 暫定 16 條（Q2-A 一條、Q4-B 兩條，第 13 節；實作 26 條，第 13 節），每條寫它捕捉、而清單裡別條捕捉不到的誤（README 基準 3）。在 Mac 上跑。
  - 第 1 種：`find` 不是一處時略過而不報錯；只刪不加的 hunk 不算上下兩行。
  - 第 3 種：案例外的改動只算前一個案例；`killed_by` 交集改成聯集（沒有縮）；沒有紀錄時不退回 glob；doctest 比對改回大小寫敏感或 `fnmatch`。
  - CMake：包裝函式定義的執行檔找不到時不報錯。
  - 自動產生：字串串接也產生 `+`↔`-`；降權的形狀排到前面。
  - 上限：改動行的保留名額拿掉；條款突變計入上限。
  - 沿用：行被改過仍沿用。
  - 第 2 種：只改 `description`／`what` 也算改過（把整份清單選進來）；新加或改過的排到「殺它的測試被改過的」後面。
  - Q2 選 A 時：判斷「head 已無」不排除突變清單與 `docs/`（清單裡的 replace 字串讓識別字看起來還在，永遠抓不到）。
- 實作時有增減，寫進宣告的修訂節並附理由。

### 4.10 文件

- `tests/common/mutation/README.md` 的〈完全な再実行〉改寫預設範圍，加〈選取〉一節（日語，照原檔語言）。
- dev_log `docs/dev_logs/2026_12_2x_gyo2_harness_mutation_select.zh-Hant.md`，和程式同一個變更。
- 流程文件第 4.3 節已寫好原則，本批不改流程文件。

## 5. 驗證（檢證者 Opus／high，照方案第 2 節的表）

1. 單元測試：`test_selection.py`（新）與 `test_container_run.py` 補正例與反例：獨立 helper、golden／fixture、刪除或改名的案例、command 型、包裝函式定義的目標、沒有 target 的清單、`find` 對不到與對到兩處、`origin/HEAD` 不存在時 `plan` 報錯、上限的四層、沿用。
2. 重放 #510（`1c640ff95..f88256cff`）、#505（`e433ee94d..7a97f489b`）、#521（`8fa37a653..3fe7fc9fe`）、#392（`0f403e0b8..3178a5d50`）（範圍是 merge base..head，第 13 節），舊 `changed-files` 與新 `change` 逐條比；舊選、新不選的逐類說明仍被什麼守住（改判定的檢證五點）。
   - 必含：#392 的 `gh-linear-flag-not-pushed`；#505 的 4 條 `kr-*`（`kr-restore-no-maintain` 等，`kernel-follow-target-merge-approval.zh-Hant.md:56`）。
   - 限界：重放用的是現在的快照（`killed_by` 是之後才記的），不是當時的資料；檢證者逐條標出因此而縮掉的。
3. #474（`9e303c809..91c747423`，第 13 節）：`pvp-stash-placer-drops-contents`、`pvp-i4u-stash-slot` 在 `find` 對不到的狀態下 `plan` 報錯。
4. 自動產生：對照組三檔用工具重產，等於 `gen.py` 的候選、只少字串串接那幾條；對照組 29 條存活裡屬兩種形狀的都落進降權。
5. 對照組三檔的 target 兩種來源（同檔清單、File API）比對一致。
6. Mac：`runner_mutations.json` 全部條目（含 `sel-`）跑一次，全 killed；本機用 `run_mutations.py --changed-since` 跑一個真的小 diff（一個測試目標；審查後改成 `--selection`，第 13 節 Q8-A）。
7. Linux：一次端到端的 `container_run`（plan → start → wait → collect，≤ 40 條，含自動產生的），確認自動產生的清單進得了段、台帳帶 `operator`／`line_sha`。時段向主會話申請。
8. 驗證 File API 的對應：用它重算 `cmake_probe` 的數字（解出幾個、沒有測試會跑到的幾個、本平台不編譯的幾個），並抽查清單引用的 target 都找得到（含包裝函式、`foreach`、game 的名字），寫進 dev_log。

## 6. 〈後續小事〉裡等這張卡的列（`rebuild-batch-plan.zh-Hant.md`，行號照 `183ab3bd9`）

- :162(b) `python3 -I`：**做**（第 4.8 節）。本批動 `run_mutations.py`。(a) 的 4 條 render 已不在 HEAD 的 stale 清單裡（第 2 節的掃描），不屬本列的觸發，不處理。
- :174 GPU 環境設定寫在兩處：**不做**。本批不動 `container_run.py` 的 GPU 段（`gpu_environment`，:794），觸發條件不成立；列保留。
- :176 #516 的三件：
  - (1) 用 `--list-test-cases` 取代萬用字元：**不做**。它要建好的執行檔，`plan` 只讀 git、在建置之前跑；本批改的是 plan 的 doctest 比對（第 4.1 節，照 doctest 的 `wildcmp`），段內的分組仍用現行比對。列保留，觸發條件不變。
  - (2) `estimate` 少估基準次數：**不做**。和選取無關，只影響估時；列保留。
  - (3) `authority_scan` 的 KeyError：**做**（(a)，第 4.7 節）。
- :180 分段容器以 root 跑：**不做**。有條件的觸發（有突變因此 survived，或修分段環境），本批都不碰；列保留。
- :196 render 的三條基點問題：**不做**。觸發是「和突變 runner 收斂同一次」或「動 render 突變目錄」，本批兩者都不做。`sm-linear-tonemapped` 在 HEAD 上不在 stale 的 5 條裡（第 2 節），寫進 dev_log 供主會話更新該列。
- :210 runner 自身的突變 5→8：**不做**。綁「突變 runner 收斂」；本批的條款突變另立（第 4.9 節），不改這三條的判斷。
- :219 突變 runner 收斂（`authority_scan` 的 runner 併進主 runner；`plugin_removal.py` 的 stderr）：**不做**。本批動 `run_mutations.py`，字面上觸發；但方案對 `authority_scan` 選的是「排除並列出」（(a)），併 runner 是另一個決定。觸發條件由主會話改成可搜的形式（「`authority_scan` 的突變要進台帳或被 `container_run` 跑時」），隨下一個 HANDOFF PR（主會話已處理）。
- :231 `ei-not-default`：**不需處理**。健檢 H 收尾（`v8-arch-gyo2-health-h-close`，12-19）已退役，列內已劃掉並注明；HEAD 的清單裡沒有這條。
- :446 Python 改動行的自動產生：**Q1**。

## 7. 停止條件（任一成立就停，回報主會話）

1. 重放時，第 5 節第 2、3 步裡任一條已知該選的沒選到，或該報錯的沒報錯。
2. 新選取（上限後、含自動產生、不含條款）比舊 `changed-files` 多出一半以上（#392 以外）。
3. 要改 runner 的判定（killed、stale、wrong_failure 的意思）。
4. 重放 #510、#505、#521、#392 時，`plan` 因解析失敗報錯（第 4.2 節；列成「沒有測試會跑到」的不算）。
5. 第 5 節第 5 步兩種 target 來源不一致，或第 8 步清單引用的 target 有 File API 找不到的。
6. 要改台帳的格式（`operator`、`line_sha` 填值以外），或改 `ledger.py` 的快照、分類規則。
7. 實作中發現方案的規則互相矛盾，或照方案做會改到流程文件第 4.3 節的原則。
8. 估時超過 1.5 倍（30 h；Q1-A 時 40 h）。
9. 被 hook 或權限擋下，或結果和本宣告的前提不同。

## 8. PR 大小

- 預估：`selection.py` 約 700 行、`test_selection.py` 約 700 行、`container_run.py`／`run_mutations.py`／測試的改動約 300 行、條款突變約 300 行、文件（宣告、dev_log、README）約 500 行，合計約 2500 行（Q1-A 再加約 600 行）。
- **超過 2000 行，不拆**：
  - 程式全是 Python。流程文件第 4.6 節的 ≥2000 行失敗率，大宗是 C++ 的平台警告（17 次裡 8 次），本批沒有這一類。
  - 拆成「選取」與「自動產生」兩個 PR，兩個都是規則類，使用者要說兩次「合併」，L1 也多一輪；而上限的取捨（第 4.4 節）同時用到兩者，分開時第一個 PR 的上限規則不完整。

## 9. 不做的

- 全量、清單瘦身、條款以外的既有條目刪除（留到里程碑看漏抓率，§2.1）。
- `ledger.py miss-rate` 的三處（`touched_by` 用 `--until` 的 find、`--until` 的預設、`gather_ledger` 不出聲；#558 交接第 3 項）：屬里程碑的校準工具，不是選取。登記〈後續小事〉，觸發條件「第一次里程碑報告之前」。
- 殺手隨平台不同（#558 交接第 2 項）：照 #558 的判斷由漏抓率量，`platforms_differ` 當線索；本批不改。
- `killed_by` 因 crash 截斷（#558 交接第 5 項）：選取這邊補不了（台帳不留輸出）；寫進限界。
- 快照裡沒有有效紀錄的 238 條（#558 交接第 6 項）：照設計退回 glob（第 4.1 節），不另處理。
- 現有 stale 的 5 條：列出交主會話，不改寫（§2.1）。（已由第 13 節〈HEAD 上 `find` 對不到的 5 條〉取代：主會話 12-22 判本批改寫。）
- C4 的註解規則（(d)）：不屬這批（方案第 6 節 U5）。

## 10. 要主會話定的

- **Q1：Python 改動行的自動產生（〈後續小事〉:446）在不在這批？**
  - 現況：Python 的被測檔（非 `test_*.py`、非 `docs/`）68 份；有人手清單的 30 份，清單裡的 `command` 都是 `{python} -B -m unittest discover -s <目錄> -p <樣式>`。
  - 難處：C++ 的 target 可以從 CMake 推；Python 沒有對應的建置描述。要另訂「這個 `.py` 由哪個測試指令守」：同檔清單的 `command` → 沒有時，找 import 它的 `test_*.py`（遞移）→ 都沒有就報錯。沒有清單的 38 份，選「報錯」的話，改這些檔的 PR 都會被 plan 擋下，要先補對應。
  - A：這批做。Python 的運算子表（比較、`and`／`or`、`not`、`+`／`-`、`True`／`False`、`0`／`1`、`return None`）＋上面的對應規則。加 5～7 h、約 600 行。
  - B：另開卡，觸發條件「本批（`v8-arch-gyo2-harness-mutation-select`）合併」。本批把產生器做成「依副檔名選運算子表與 target 解析」，之後加 Python 只加一組表與一個解析。
  - 本卡的看法：**B**。產生器的介面這批會定，Python 另一半的難處在「指令對應」，那是另一個要判的設計（報錯會擋多少 PR、要不要先補 38 份的對應），放進這批會讓本批的停止條件 4、5 多一個不熟的來源；#545 的改動行目前有 10 條條款突變守，不是沒守。
- **Q2：replace 那一邊用到的符號被刪掉（§2.1 限界 1 的候選做法）要不要做？**
  - 方案寫「實作時再判」。照方案的寫法（plan 時對**選到的**突變的 replace 識別字 `git grep -w`）抓不到 `wg-unbound-inputs-newest` 那一例：刪掉 `NewestGeneration` 的 PR 沒有碰到那條突變的 `file`，它不會被選到。
  - A：改成從 diff 出發：這次 diff 刪掉、而且 head 上已找不到的識別字，對**全部清單**的 replace 找用到它的條目 → `plan` 報錯並列出。判斷「head 已無」時排除突變清單（`*mutations*.json`、`runner_mutations.json`）與 `docs/` 底下的檔，否則清單裡的 replace 字串本身會讓識別字看起來還在，永遠抓不到（主會話 12-21）。便宜（一次 `git grep`＋掃清單），抓得到那一例；改簽名、改型別仍抓不到（交全量）。第 4.9 節加一條對應的條款突變。
  - B：不做，維持方案的限界，交里程碑全量。
  - 本卡的看法：**A**。它守的是「清單隨程式過時」裡最常見、而且一定編不過的那種；報錯會擋下刪符號的 PR，要求同一個 PR 改寫或退役那條突變，這和 README 基準 7（刪功能時同一個變更退役突變）一致。

## 11. 待開卡清單

- Q1 選 B 時：「Python 改動行的突變自動產生」，觸發條件：`v8-arch-gyo2-harness-mutation-select` 合併。
- 現有 stale 的 5 條（第 2 節）：觸發條件交主會話定（各清單的擁有線）。（已由第 13 節取代：本批改寫，不另開卡。）

## 12. 修訂（主會話 12-21 審查後）

- 第 2 節：`BASE_REF` 的行號 :56 → :60，`SCOPES` :61 → :67（主會話指出）。
- 第 4.1、4.4 節：第 2 種（新加或改過的）——10.8 沒寫，主會話 12-21 判：
  - (a) 不在改動行上的用第 3 層的名額，並在第 3 層裡排在「殺它的測試被改過的」前面。理由：它們是這次 PR 自己改的驗證，被切掉就等於清單的改動沒跑過就合併。
  - (b) 「改過」只算會影響執行的欄位（`file`、`find`、`replace`、`target`、`cases`、`command`、`platforms`、`expect`、`guards`）；只改 `description`（以及條目的 `what`）不算。理由：不然 :162(b) 這種只改說明的修正會把整份清單的條目都選進來。條目的 `what` 也只是說明文字、runner 不讀，同樣不算（本卡補，請主會話確認）。`guards` 照主會話的清單算改過：它不影響 runner，但決定條款突變是否計入上限（第 4.4 節第 0 層）。
- 第 10 節 Q2-A：判斷「head 已無」時排除突變清單與 `docs/`（主會話 12-21）；第 4.9 節加對應的條款突變。
- 第 4.9 節：條款突變暫定 12 → 14 條（第 2 種的 (a)(b) 一條、Q2-A 一條）。
- 第 6 節：:219 改成「主會話已處理」，:231 改成「不需處理」。

## 13. 實作時的修訂（使用者 12-21 定 Q3、Q4；本卡）

- **Q3-A**（使用者原話「照建議，用 File API，沒測試的檔列出不報錯」，主會話轉）：測試目標的對應改用 CMake File API（codemodel-v2），plan 要一個在 head configure 過的建置目錄（第 4.1、4.2 節）。比過的 B：留在只讀 git 的文字解析，補 function、macro、foreach、跨檔變數（+4～6 h，仍不完整）。依據：`build/evidence/v8-arch-gyo2-harness-mutation-select/cmake_probe.txt`（文字解析下，沒有同檔清單的 `.cpp` 114 個解不出 45、標頭 495 個解不出 82；清單引用的 target 有 6 個找不到）。
  - 限界：只看得到這個平台 configure 進來的檔；Linux 的 `plan` 在 Mac 上跑，只在 Linux／Windows 編的檔列成「本平台不編譯」（第 4.2 節）。
  - 停止條件 5 與第 5 節第 8 步照改。
- **Q4-B**：沒有測試會跑到的改動行不報錯，在 plan 摘要與 `plan.json` 列出，核准頁照列；只有解析失敗才報錯（第 4.2、4.3 節）。比過的 A：照方案 :178 報錯。條款突變照改（第 4.9 節）：「沒有測試會跑到時改成報錯」「解析失敗時改成只列出」各一條。
- **模組改名 `select.py` → `selection.py`**（本卡）：Python 標準庫有 `select`（`subprocess` 會匯入它），同目錄的 `select.py` 會蓋掉它，runner 一跑就壞。
- **上限的「改動的檔數」**（10.8 寫「原始檔加測試檔」，沒定副檔名；本卡）：改動、而且 head 上還在的檔，算三種：程式檔（副檔名清單放 `select.json`：C/C++、Python、CMake、shader；不在 `docs/` 下）、測試目錄下的任何檔（含 golden、fixture）、突變清單（含 `docs/` 下的）。只改 Python 的 PR（例：本批）上限因此不是 0。
  - 原本寫「不算突變清單」、測試檔也只算程式副檔名；單元測試寫出來才看到兩個洞：只改 fixture 的 PR 上限是 0，第 3 種的 fixture 規則選到的全被切掉；只改清單的 PR（例：:162(b) 那種修 `find` 的 PR）上限也是 0，第 2 種「改過的條目」一條都跑不到。10.8 算測試檔就是為了不讓「只改測試的 PR 上限是 0」，所以把 fixture 與清單算成測試檔。請主會話看這個判斷。
- **重放的範圍改用 merge base**（本卡）：第 5 節第 2、3 步原寫的範圍是「合併時 master 的那個 commit..PR 的 head」，兩點的 diff 會把 PR 分支沒有的 master 改動反向算進來（#510 449 個檔；從 merge base 算 56 個）。`plan` 本來就用 `--head` 與 `--base-ref` 的 merge base，重放照它：#510 `1c640ff95..f88256cff`、#505 `e433ee94d..7a97f489b`、#521 `8fa37a653..3fe7fc9fe`、#392 `0f403e0b8..3178a5d50`。10.8 的 #510 重算本來就用 `1c640ff95`。
  - #474：`find` 對不到的狀態在分支中途（`8e5be71cf` 合進 gyo2 之後到 `91c747423`），最後的 head `1fe1f6636` 已經修好。所以第 3 步改成在 `91c747423` 上重放（base `9e303c809`，它和當時 gyo2 的 merge base），兩條都報錯；`1fe1f6636` 上兩條都選到、不報錯。
  - 原範圍的 #510 會因 master 那邊的改動報 4 條 render 的 `find` 對不到（:162(a) 那 4 條），從 merge base 算不會；這也說明範圍要用 merge base。
- **Q5-A，主會話 12-21 判（10.8／宣告 4.3 規則（2）的取捨）**：規則（2）有多個候選時，取遞移相依的 target 數最少（最聚焦）的測試執行檔，同數再取名字排序第一個。原本寫「取名字排序第一個」。
  - 量到的：很多應用程式直接連 library，ctest 又把它們當 smoke test 跑，所以也算測試執行檔。照名字取，595 個檔裡有 378 個選到不在測試目錄下的執行檔（例：`Log.hpp` → `gyo_audio_editor`）；照 Q5-A 剩 37 個，多半是應用程式自己的 `main.cpp`、`Run*.cpp`（`build/evidence/v8-arch-gyo2-harness-mutation-select/target_choice.txt`）。
  - 比過的：Q5-B 只在測試目錄下取名字第一個（`Log.hpp` 仍選到 `gyo_audio_editor_gui_tests`）；Q5-C 照原文。
  - 仍然選到測試目錄以外的執行檔時，plan 的摘要與 `plan.json`（`outside_tests`）列出檔與執行檔，核准頁照列。
- **測試執行檔的來源改讀 CMake 寫的 `CTestTestfile.cmake`**（本卡，缺陷修正）：只 configure、還沒 build 的建置目錄，`ctest --show-only=json-v1` 會省略執行檔不存在的測試的 command（413 條裡 311 條），測試執行檔因此變成 0 個。改成順著 `subdirs` 讀 `CTestTestfile.cmake` 的 `add_test`，用 File API 的 `artifacts` 對到 target；引數裡出現的執行檔（`cmake -DPROBE=<probe> -P`）也算這個測試跑的。處理順序：先寫失敗的測試，再修。
- **規則（1）只取這個建置有定義的 target**（本卡）：同檔人手清單的 `target` 只在別的平台建（例：`gyo_io_unc_probe` 在 `if(WIN32)` 裡）時，不拿它當自動產生的 target，改走規則（2）；不然 plan 會排一條這個建置跑不了的突變。
- **降權的常數也含 `true`／`false`**（本卡）：第 4.3 節寫「帶初值的區域變數宣告上的 `0`↔`1`」，實作對宣告初值上的 `true`↔`false` 也降權。對照組同形狀的存活 `bool newTick = false;`（Replication 907，到不了）、`ledger.structureOwed = false;`（394，不是宣告，沒被降權）。代價：對照組 2 條契約內缺口（Replication 1996 `attachedWires = 0`、PvpWorld 2661 `rounds = 0`）也是宣告初值的形狀，一樣被降權；它們整行只剩這一個運算子，仍然會產生，只是上限吃緊時排最後。
- **條款突變 16 → 26 條**（本卡）：照第 4.9 節的基準逐項寫，多出的 10 條守實作時才定、或宣告沒細到條文的地方：`sel-ctest-subdirs-ignored`（CTest 檔的讀法）、`sel-target-by-name`（Q5-A）、`sel-missing-target-listed`（清單 target 不在建置是錯誤）、`sel-cap-sources-only`（上限算 fixture 與清單）、`sel-case-sensitive`、`sel-fnmatch`（doctest 比對的兩種錯）、`sel-killers-union`、`sel-no-glob-fallback`（`killed_by` 交集與退回）、`sel-generated-not-seeded`（seed 寫自動清單）、`sel-ledger-catalog-path`（台帳記清單名）。Mac 上 25／26 killed；存活的 `sel-edited-after-test` 是上限改算法後測試的條目數不再超過上限，收緊該測試後 killed（dev_log 5.6）。
- **共用的 helper 放在 `container_run.py`**（本卡；審查後由 Q7-A 取代，見下）：`catalogs_at`、doctest 的篩選拆分、`own_runner`、`default_base_ref`、`--clause`／`--no-reuse` 的選項定義放在 `container_run.py`，`selection.py` 與 `run_mutations.py` 從它匯入；`container_run.py` 只在 `plan` 裡匯入 `selection.py`，因為容器裡只送進 `container_run.py` 一個檔。doctest 的拆分改用照 `parseCommaSepArgs` 的版本（`\\` 也是跳脫），只在條目寫兩個反斜線時和原版不同，現有清單沒有這種寫法。

### 審查後的修訂（12-21，三份審查都是 Opus／high；主會話判，Q6、Q9 交使用者）

報告：證據目錄的 `review-pure.md`、`review-design.md`、`verifier.md`。

- **Q7-A，主會話判**（純審查 H1、設計審查 S3）：共用的 helper 移到新的葉模組 `tests/common/mutation/catalogs.py`（`is_catalog`、`catalogs_at`、`own_runner`、doctest 的篩選拆分、`default_base_ref`、`--clause`／`--no-reuse` 的選項定義、`DEFAULT_BUILD`），它只依賴標準庫與 git。`container_run.py`、`selection.py`、`run_mutations.py`、`ledger.py` 都從它匯入；`container_run.py start` 多送一個檔進 seed 的 volume（測試照工具的匯入敘述，確認同目錄被匯入的模組都送了）。理由：原本的位置讓選取規則與 runner 依賴容器編排器、編排器再回頭 lazy import 選取，依賴方向反了；原位置是本卡自定的，代價只多一次 `docker.put`。判斷「哪個檔是清單」只剩 `catalogs.is_catalog` 一處（`CATALOG_NAME` 也給 Q2-A 的 pathspec 用）。
- **Q8-A，主會話判**（純審查 M2、設計審查 S2）：第 4.6 節的 `run_mutations.py --changed-since BASE` 改成 `--selection FILE`。`selection.py` 的 CLI 選一次，寫出選取檔（預設主 checkout 的 `build/evidence/mutation-select/<分支名>/<head 前 12 碼>.json`，自動產生的清單在旁邊的 `-auto.json`），印出每份清單的 `run_mutations.py --catalog … --selection …`；runner 只讀選取檔裡這份清單的 id，不再重算。理由：單一出口（選一次、照著跑）。原本每份清單各自重算，印出的指令漏帶 `--clause`、`--no-reuse`，asan／tsan 的 build 不建 game 時選取會不同或報錯，前一份清單寫進台帳也可能讓後一份的切點變。runner 因此不再匯入 `selection.py`、`container_run.py`，「選不出來」也不再和 baseline 失敗共用結束碼 2。介面是 harness 工具的 CLI，不是 Engine 的公開介面。
- **Q10，主會話判**（設計審查問題 1）：照第 4.4 節第 0 層的字面，帶「這次的條款」標籤（這次新加的條目帶的 `guards`，加上 `--clause`）的條目**全部**取進條款層，diff 碰不到的也取，不計入上限；原本只把四種來源已選到的移出上限。自備 runner 的清單不取。條款層也交給沿用：條款條目在同一分支先前的 head 上 killed、而它依賴的東西沒變，就沿用、不重跑（第 4.5 節括號的條件；差異審查補記）。
- **Q11，主會話判**（設計審查問題 4）：有用率的門檻逐運算子判斷（照第 4.4 節第 3 層的字面）。達到門檻的運算子依「存活裡 `test-gap` 的比例」排，填回它們在固定順序裡的位置；沒達到的留在固定順序的位置。原本要所有運算子都達到才改排序。台帳改用 `ledger.py` 的 helper 讀（設計審查 S4）：分類取最新（依時間）；每條突變在整個台帳（所有分支、所有 head）只算最新的一筆，而且那一筆的 head 有分類才計入（取 `ledger.latest`；差異審查更正：原文寫「同一個 head 重跑只算一次」，程式比它嚴格）。
- **Q12，主會話判**（檢證者觀察）：Q2-A 刪掉的名字的檢查也排除自備 runner 的清單，和 (a)「所有 scope 都排除」一致。**限界**：`tests/common/authority_scan/mutations.json` 這類清單在 plan 裡完全看不到——四種來源、Q2-A 的檢查、條款層都不看，只在摘要列出名字。
- **F1，缺陷修正**（檢證者）：第 4.5 節的條件「殺它的測試沒被改」，自動產生的突變原本沒有套用（它的鍵只從 P..head 的改動行來）。改成：它要跑的測試執行檔在 P..head 有案例被改，就不沿用、重跑。處理順序：先寫失敗的測試（`test_a_generated_result_is_run_again_when_a_case_of_its_test_executable_changed`），再修。
- **F2／L6，主會話判**（純審查 L6、檢證者 F2）：沿用只取同一平台的結果。台帳的 `platform`（`linux-x64`、`macos-arm64` …）經 `ledger.system_of` 對到 `sys.platform` 的前綴，和選取的平台比。`container_run.py plan` 雖在 Mac 上選，跑的是 Linux 容器，所以傳 `linux`。理由（主會話）：#558 已確認殺手隨平台不同，用別的平台的結果蓋掉這個平台的，選取的語意會錯。第 4.5 節補這一句。
- **S1，缺陷修正**（設計審查）：第 4.2 節「清單引用的 `target`（或 `{exe:NAME}`）在 codemodel 裡找不到 → 報錯」，`{exe:NAME}` 原本沒做（command 型的突變會靜默不選）。改成：選到的條目、會在這個平台跑的，`target` 與 command 裡的每個 `{exe:NAME}` 都要在建置裡，否則報錯。
- **A1，dev_log 更正**（檢證者）：重放沒有用到 `killed_by`。選取讀的是 head commit 上的 `snapshot.jsonl`，五個 PR 的 head 都還沒有這個檔。重放腳本加 `--snapshot`，用 `183ab3bd9` 的快照正式補量一次；第 5 節第 2 步「逐條標出因快照而縮掉的」以那次為準（dev_log 5.2）。
- **已結案（主會話 12-21）**：第 12 節 (b)「`what` 不算改過」；本節「上限的檔數算 fixture 與清單」（fixture 是測試的輸入，清單是驗證本身）。
- **「改過」改用排除清單**（設計審查 nit 4）：第 12 節 (b) 列的是算的欄位；實作反過來列「runner 不讀的欄位」（`what`、`note`、`ran_as`），其餘都算。比列舉正確：`timeout`、`expect_build_failure` 會影響執行，也算改過。
- **往上一層找測試執行檔**（設計審查 nit 2）：規則（2）寫「直接相依」；沒有直接相依的測試執行檔時，實作沿著被相依的方向一層層往上找最近的。這會改變 Q4-B「沒有測試會跑到」的名單（變少）。
- **測試檔的判定**（設計審查 nit 3）：第 4.3 節寫「測試目錄與 `*Tests.cpp`」；實作是「有 doctest 案例，或只被測試執行檔建置（或被 include 進這種檔），或不屬任何 target 而且在測試目錄」。
- **移進 `select.json`**（設計審查 nit 5 與問題 5、純審查 H2(d)、L3）：保留給改動行的比例 `line_share`（0.5，10.8 的「至少一半」）、文件目錄 `document_directories`（`docs`，原本程式寫死 5 處）。程式裡的第二份預設值拿掉；載入時檢查每個值都在、型別對、運算子都是產生器認得的（拼錯的運算子原本會靜默停用一類）。只擋拼錯：`operator_order` 漏寫的類別等於停用，視為作者的選擇（AGENTS §1 第 1、10 條），不報錯（差異審查補記）。
- **其他整理**（純審查 M3、M4、M5、L1、L2，設計審查 nit 6、7、9，檢證者）：`Repository` 改 context manager、快取跟著實例；`changed_cases` 不再順手改狀態（改成回傳 `Touched`）；`read_model` 拆出純解析的 `parse_reply`（補成功路徑的測試；多個 configuration 時報錯）；`Selection` 用 keyword 參數；層名分成 `clause`／`line`／`entry`／`test`，摘要分層印出選到與切掉的條數；「用自己的 runner」只印一次；理由文字裡的路徑照排序（原本每次可能不同）；`container_run.py` 的 `ctest_tests` 改名 `ctest_listing`（和 `selection.py` 讀 CTest 檔的同名函式分開）。
- **不改**：純審查 M1（Linux 的 plan 在 Mac 上選，平台與建置以 host 為準）——第 4.2 節已寫成限界。F2 之後，容器的 plan 傳 `platform="linux"`：沿用（只用 linux 的結果）和 S1（`unbuilt_names` 篩選哪些選到的條目會在這個平台跑）都用 linux；target 是否存在仍看 Mac（host）的建置（差異審查更正：原文只寫沿用）。限界：選到一條 `platforms: ["linux"]`、target 只在 Linux 建置裡有的條目時，plan 會報錯（Mac 的建置沒有這個 target），方向是大聲停下、不會漏選；反過來，`platforms: ["darwin"]` 的條目在這次 plan 不檢查（容器裡也不跑）。現在 Mac 建置缺的 target 只有 2 個，都是 win32 專用（dev_log 5.5），還不會觸發。platform 改由 BuildModel 自己帶列進〈後續小事〉候選。
- **Q6-A，使用者 12-21 定**（使用者原話「照建議執行」，主會話轉；停止條件 7）：card-flow 第 4.3 節的合併條件「上面三種都跑完」，和 10.8 的上限會切掉第 3 種（#510 201／355、#505 77／140、#474 305／443）衝突。改成「三種在上限內跑；被切掉的在核准頁逐條列出」，上限照 10.8，本批條款不計入上限。比過的：B 上限不切第 3 種、只切自動產生的（#474 會超過停止條件 2）；C 上限只切自動產生的、第 3 種只用 `killed_by` 交集縮（交集本來就是 10.8 的規則）。理由（主會話）：上限出自使用者 12-19 的方向「我要的是快」，card-flow 只是落後於它。card-flow 的修改在本 PR，由主會話審。代價：漏抓率（`ledger.py miss-rate`）看不到被切掉的第 3 種，列為〈後續小事〉候選（dev_log）。
- **Q9-A 最小版，使用者 12-21 定**（同上原話）：Q1-B「依副檔名選、之後加 Python 只加一組」原本只做到一半（運算子表依副檔名，其他三處寫死 C++）。把語言會不同的四個點收成語言物件的介面：運算子表（`operators`）、程式行判定（`code_lines`）、測試檔判定（`is_test_source`）、自動產生的突變要跑的 target（`target_of`）。`selection.py` 的 `Cxx` 是唯一的實作，`LANGUAGES` 依副檔名找（`language_of`），自動產生這一側只經由它叫這四個點（差異審查更正：原文寫「選取只經由它」；測試來源、doctest 案例的比對、include 圖仍直接用 C++ 的規則，照下面的「不做」留給 Python 卡）。比過的：B 改寫 Q1-B 的描述，承認只做 C++。理由（主會話）：這四個點是 Python 一定要回答的地方，在這裡抽象不是猜。**不做**：不預設 Python 的形狀；Python 的測試怎麼對應到測試指令（測試來源、doctest 案例的比對、include 圖）仍留給 Python 卡。測試：用一個替身語言替換 `LANGUAGES`，確認它的檔照它的方式產生突變（`test_a_file_of_a_language_object_gets_its_mutants_its_way`），條款突變 `sel-language-fixed`。
- **HEAD 上 `find` 對不到的 5 條，本批改寫，主會話 12-22 判**（Linux 端到端時發現；和 §2.1 第 1 點「不在這批改寫別線的清單」不同）：選取遇到它們會報錯，本批合併後任何改到 net 或 orchestration 的 PR 都會卡住，所以本批照現在的程式改寫 `find`／`replace`。程式搬了位置或只改了註解，突變的意思不變（跟著程式改寫，不是放寬）。逐條的舊與新 `find`、讓它過期的 commit（f797235d3、ec0ac4808、fc88e011d）、Mac 的證據在 dev_log〈HEAD 上 `find` 對不到的清單條目〉。
- **補回 G12 `[wg-g12-not-sent]`，主會話 12-22 判**（上一條的 Mac 檢證中 `wg-pause-skipped` 存活）：這條斷言在 e04c572d8（world-generation-gate 修訂 2）改寫 G12 時跟著消失，修訂 2 的宣告沒有放掉這項保證。照現在的機制補回：Peer 還沒要求時，`valuePartsSent` 和 `structuresSent` 都是 0。只收緊。比過的：A 分類成漏測、補測試交給 net 的卡（net 那張卡已合併結束，這條會一直是已知存活）；C 不改寫這條（選取照樣報錯）。原程式通過，`wg-pause-skipped` killed（dev_log 同一節）。
- **加一項〈後續小事〉候選**：沒有檢查「每條清單條目的 `find` 在 head 剛好出現一次」，上面 5 條就是這樣過期的（dev_log）。
- **差異審查（`bd83d2ef7..fe980bb50`，主會話 12-22 判）**：審查之後加進來的程式（語言物件、5 條改寫、G12、`blobs_at`／`catalogs_in`、`Closing`、fixture 的跳脫、CTest 拆分）補做純淨 Code Review 與設計審查（Opus／high；`review-pure-2.md`、`review-design-2.md`）。改程式的兩項，各先寫失敗的測試：A1 條款層的條目落在改動行上也算涵蓋那一行，不再自動產生（條款突變 `sel-clause-line-not-covered`）；A2 `Repository._files` 加 `-z`，非 ASCII 路徑下的清單不再被略過（`sel-quoted-path-missed`）。條款突變 39 → 41 條。只改文件的：本節的 F2／S1、Q9-A、Q10、Q11 與 `operator_order` 的寫法，第 9、11 節的 5 條。處置全表在 dev_log〈審查〉。
