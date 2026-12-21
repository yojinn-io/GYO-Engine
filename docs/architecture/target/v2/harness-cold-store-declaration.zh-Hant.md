<!-- batch: v8-arch-gyo2-harness-cold-store -->
# 事前宣告：冷庫（`harness-cold-store`，2026-12-21）

批次代號：`v8-arch-gyo2-harness-cold-store`。基準：origin/master `d2b03cb9d`（#557 合併後）。分支 `claude/harness-cold-store-50b38f`，PR base master。
狀態：**主會話 12-21 核准**（使用者原話：「兩份都照你的判斷回覆，讓它們開工」）。第 3 節 Q1～Q4 的答覆與兩處追加（第 2.1 節 HEAD 在 origin/master 上、第 2.5 節「進行中的卡引用」的判法）已寫進本版；修訂的 diff 由主會話在合併前看。

## 0. 出處

- 方案 `docs/architecture/target/v2/harness-adjustment-proposal.zh-Hant.md`（以下稱「方案」）10.9〈cache／熱庫／冷庫〉：「冷庫＝git 歷史」「查冷庫」「一次性的搬家」、驗收 1～4、完成條件、停止條件。
- 流程：`docs/architecture/target/v2/card-flow.zh-Hant.md`（以下稱 card-flow）。呼叫點已在：`tools/merge_step.py:171-177`（`run_cold_store`，落地前印「跳過」）、card-flow :22、:177。
- dead-refs 的掃描規則：`harness-dead-refs-declaration.zh-Hant.md:42`（「冷庫索引還不存在，不適用」）。
- 使用者原話（方案 10.9 引 11-23）：冷庫「只增不改，按代號查」「不能讓 Agent 去找」；12-19 同意改成「冷庫＝git 歷史」，不用 hook。

**核心**：已結束批次的文件離開工作樹，Agent 平常的搜尋碰不到；需要時按代號或原路徑查得回來，原路徑的引用不必改寫。屬**流程工具**（不是 Engine 機制）。

## 1. 分類、分工、估時

- **上段**：新的資料格式（`docs/cold-index.tsv`；用錯會讓 Agent 讀不到歷史，方案 10.9）。
- **規則類**：是（`tools/cold_store.py`、`tools/cold_lookup.py`、`tools/merge_step.py`、`tests/common/ci/`、card-flow，見 `tools/rule_paths.json`）。合併等使用者說「合併」，由主會話執行；問「合併」前固定跑一次敵對式檢查。
- 模型／檔位：
  ```
  實作者           Opus／high   上段（資料格式）；brief 指定
  設計審查         Opus／high   card-flow 第 3 節
  純淨 Code Review Opus／high   工具，非機構級（navigator〈純粋な Code Review〉）
  檢證者           Opus／high   改了 merge_step 的判定（第 3 節 Q2）
  敵對式檢查       Opus／high   規則類問「合併」前的固定一步
  ```
- 估時 8～12 h（brief，P8 重估）；超過 18 h 停下回報。**時間盒**：不填（實作批，靠停止條件）。一次性搬家的名單草稿是調查，時間盒 2 h。
- **PR 大小**：估 900～1300 行（程式約 300、測試約 400、文件），不到 2000 行，不拆。

## 2. 做什麼

### 2.1 `tools/cold_store.py move <批次代號>...`

**實作時的修訂**：`move` 一次收多個代號（同一個 `HEAD`、一次追加索引）。理由：`move` 只暫存，第二次 `move` 要等第一次 commit，而那個 commit 還不在 `origin/master` 上，會被「`HEAD` 在 `origin/master` 上」擋下；一次性搬家（710 個代號）只能一次做完。合併步驟照舊傳一個代號。任何一個代號對到 0 份，全部都不動。

**敵對式檢查後的修訂**：標記從 `HEAD` 讀，結尾的空白不算（和 `local_check.json` 的 `marker_pattern` 同一個判準，pattern 同時加上結尾錨點）；`git rm` 用 literal pathspec；索引缺最後的換行時先補上再追加。

1. 掃 `git ls-files '*.md'`，第一行完全是 `<!-- batch: <代號> -->` 的檔就是對象（只看標記，方案 10.9）。沒有標記、或標記是別的代號、或第一行是 `<!-- spec -->` 的檔不動。
2. 先檢查，任何一項不過就什麼都不做、結束碼 1：
   - 對象 0 份（每批都寫 dev_log，card-flow 第 2 節，0 份表示代號打錯）。
   - 對象有未提交的改動（工作樹或暫存區和 `HEAD` 不同）：記下的 commit 會和實際移除的內容不一致。實作時由 `git rm`（不加 `-f`）本身拒絕：它在移除任何一份之前先檢查全部；另寫一次狀態檢查是重複（條款突變 `cs-uncommitted-moved` 原本改的是那份重複的檢查，存活，改成加 `-f`）。
   - 索引檔有未提交的改動。
   - 代號或路徑含 tab 或換行（索引放不下；實作時把原寫的「代號只收 `[A-Za-z0-9_.-]`」改成這條：字元限制是誤用的守衛，對不到標記的代號已由「0 份」擋下，要守的只有索引格式本身）。
   - `HEAD` 不是 `origin/master` 的祖先（含相等）（主會話核准時追加）：方案 10.9「master 不改寫歷史，那個 commit 一直找得到」的前提是 commit 在 master 上；在還沒合併的分支上 move，記下的 commit 可能被 gc 掉，冷庫就讀不回來。有測試與條款突變。
3. 記下 `HEAD`（完整 40 字的 sha），`git rm` 每個對象，在 `docs/cold-index.tsv` 追加列，`git add` 索引。**不 commit**：主會話和 HANDOFF 列同一個 commit（方案 10.9「和那次的 HANDOFF 列同一個 commit」；card-flow 5.3 第 12 步）。
4. 印出搬了哪些檔與記下的 commit。

### 2.2 索引 `docs/cold-index.tsv`

```
batch	path	commit
v8-arch-gyo2-harness-hooks	docs/architecture/target/v2/harness-hooks-declaration.zh-Hant.md	<40 字 sha>
```

- 第一行是欄名；欄位以 tab 分隔，路徑是 repo 根目錄起的相對路徑。只增不改：由腳本追加，不手改（方案 10.9「代價」）。
- 同一路徑可能出現多次（檔被搬走後又以同路徑新建、再搬一次）；查的時候取最後一列，並列出較早的 commit。
- 實際例子（合併前給使用者看）：在主 checkout 外的一次性 clone 上搬一個已做完的批次產生，不 commit 進 repo。

### 2.3 `tools/cold_lookup.py <代號或原路徑> [--page N] [--lines L]`

- 參數是索引裡的路徑 → 印那一份；是代號 → 依索引順序印該批全部檔，每份前面一行 `# <代號> <路徑> @ <commit 前 12 字>`。內容用 `git show <commit>:<路徑>`。
- 兩者都對不到：結束碼 1，印「不在冷庫」；路徑在工作樹時附一句「在工作樹」。
- 分頁：輸出以行切頁，預設每頁 200 行（`--lines` 可改），`--page N` 從 1 起算；每頁結尾印 `page N/M`。超出頁數：結束碼 1。
- `known(path)`：路徑在工作樹裡是 tracked 的檔或資料夾，或在索引裡，就是 true（設計審查 D6／純淨審查 #2 後：未追蹤的本機檔不算，結果不依機器而變）。dead-refs 的掃描用它（第 3 節 Q1）。CLI 是 `cold_lookup.py --check <路徑>...`，印出兩邊都沒有的路徑，有就結束碼 1。
- 索引的讀寫只寫在 `cold_store.py` 一處，`cold_lookup.py` import 它（不加第三個檔：`rule_paths.json` 只列這兩個）。

### 2.4 呼叫點與文件

- card-flow :22 去掉「落地後」；:177 改成現況：`move` 暫存移除與索引、不 commit，和 HANDOFF 列同一個 commit；結束碼非 0 是工具出錯（0 份、未提交的改動）。
- `tools/merge_step.py`：docstring 去掉「once that tool exists」；拿掉「落地前跳過」的分支（第 3 節 Q2）。
- `harness-dead-refs-declaration.zh-Hant.md:42`：照 Q1 補一行。

### 2.5 一次性搬家（腳本與名單草稿；分類由圖書管理員定）

- **名單草稿**：主 checkout `build/evidence/v8-arch-gyo2-harness-cold-store/migration-draft.tsv`，欄位：路徑、建議代號、建議（移／留／拿不準）、理由。範圍：`docs/` 底下的 md，不含任何 HANDOFF（決定列不進冷庫）、不含 `harness-*`、不含 `scripts/`、`mutations*.json` 與非 md、不含被程式或建置檔引用的檔（`git grep` 程式與建置檔）、不含進行中的卡引用的檔。
  - **進行中的卡引用的檔**（主會話核准時定）：(a) 開著的 PR（核准時：#518、#429、#558、#559），以 `gh pr list` 取，以它們的批次代號和 PR 改到的檔為準；(b) HANDOFF〈現況〉提到的檔。這兩類建議「留」。名單草稿寫明 PR 清單取的時間點。
  - `rebuild-batch-plan.zh-Hant.md`〈後續小事〉裡還沒劃掉的列引用到的檔：標成「留」，另列一張清單，不算進「拿不準」。
  - 判準照方案 10.9：代號對到的 PR 已合併、而且沒有其他進行中的卡引用，才建議「移」；拿不準的留在熱庫。
  - dev_log：代號取檔名（方案 10.9「由腳本依目錄補上標記（代號取檔名）」）。
- **腳本**（也放在上面的 evidence 目錄，不進 repo：只用一次）：讀圖書管理員定案的名單，(1) 替名單上的檔補第一行標記，commit；(2) 依代號逐一呼叫 `tools/cold_store.py move`，移除與索引在下一個 commit。兩步都用 repo 的工具，搬的規則仍然只有「看標記」一條。
- **不在本 PR 執行搬家**：本 PR 只交工具、名單草稿與腳本。執行由圖書管理員定案後，主會話排時間（方案 10.9 的時機「和 `handoff-split` 同一時段」已過：#557 已合併）。
- **停止條件**：名單草稿裡「拿不準」超過 20 份 → 停，交圖書管理員和主會話，不自己判（方案 10.9）。照現況（dev_log 592 份、v2 頂層 md 288 份、各 `plans/` md 287 份）**預計會觸發**；觸發時交出的是有分類的草稿與拿不準的清單，不是空手。
- **結果（12-21，master `d2b03cb9d`，PR 清單取於 2026-12-21T03:54Z：#559、#558、#518、#429）**：`docs/` 的 md 1262 份：移 938（dev_log 581、舊線 `plans/` 230、v2 宣告／核准頁 127）、留 262、拿不準 62（architecture 的舊設計 32、v2 研究／審查／報告 18、舊線不在 `plans/` 的設計 12）。**拿不準 62 > 20，停止條件觸發**：交圖書管理員和主會話。〈後續小事〉未劃掉的列引用的 31 份另列清單，標「留」。
  - 試走（一次性 clone，不進 repo）：補標記 937 份（710 個代號；1 份 dev_log 已有標記，用它的代號），`move` 一次搬 938 份約 1 秒，搬走的檔和名單完全一致；索引 939 行、123 KB。
  - 草稿的已知限制：「被程式引用」用檔名比對，`README.md` 這類常見檔名一律判「留」（偏保守）；「進行中的卡」只看開著的 PR、HANDOFF〈現況〉，沒有看閒置中的會話。

## 3. 主會話定的事（12-21 核准時答覆）

- **Q1 dead-refs 的掃描放在哪**（**定：A**）：現在 repo 裡沒有 dead-refs 的掃描程式（`harness-dead-refs-declaration.zh-Hant.md:41`：腳本放 scratchpad、命中逐條人看）。
  - **A（建議）**：規則寫成一個函數 `cold_lookup.known()` 與 `--check`；dead-refs 宣告 :42 補一行「12-2x 起：路徑在工作樹或 `docs/cold-index.tsv` 裡算有效，用 `tools/cold_lookup.py --check` 判」。驗收 3 在測試裡做（直接把路徑傳給 `--check`；設計審查 D8 後改字面：抽取規則照 Q1 A 不做成工具）。理由：掃描的抽取規則（哪些反引號算路徑）在 dead-refs 時要人逐條看，寫成常駐工具會帶進大量誤報；要統一的只有「什麼算存在」這一條。
  - B：新增 `tools/dead_refs.py`（含抽取規則與範圍清單）。多一個規則類程式、要進 `rule_paths.json`，抽取規則的誤報要另外處理。
- **Q2 `merge_step.py` 的「落地前跳過」**（**定：A**，另補一條條款突變守「工具不存在時，`merge_step cold-store` 回非 0」：刪掉 `ps-cold-store-missing-fails` 後新行為也要有突變守著）：落地後這個分支永遠走不到（AGENTS §2-2）。
  - **A（建議）**：拿掉分支；工具不存在時和其他失敗一樣結束碼 1。同一變更改 `test_a_missing_cold_store_is_skipped` → 「不存在是錯誤」，刪 `harness_hooks_mutations.json` 的 `ps-cold-store-missing-fails`（帶 `guards: harness-process-doc-declaration P3`；刪帶 guards 的條目本身算規則類，本 PR 已是規則類）。改判定的檢證五點寫在 dev_log。
  - B：留著（不動 `test_merge_step.py` 與突變清單）。
- **Q3 驗收 1 的讀法**（**定：同意**。這是把驗收 1 的字面修正成方案原本的意思，不是放寬；依據是方案 10.9「索引只有代號與路徑，被搜到也不會帶進內容」）：10.9 驗收 1 寫「找該字串或檔名，命中 0」。索引列有原路徑（含檔名），所以用 Grep 找**檔名字串**會命中 `docs/cold-index.tsv`；10.9「冷庫＝git 歷史」也寫了「索引只有代號與路徑，被搜到也不會帶進內容」。本卡的讀法：獨有字串用 Grep 工具、`git grep` 找，命中 0；檔名用 Glob 找，命中 0；Grep 檔名只命中索引那一列，算合格。
- **Q4 `move` 0 份是錯誤**（**定：錯誤**）（第 2.1 節）：合併步驟碰到沒有標記檔的批（例：舊卡、標記漏寫）會停在第 12 步。替代是印出「0 份」、結束碼 0。建議錯誤：漏寫標記時才會被發現。

## 4. 〈後續小事〉裡等這張卡的列

- 批次表 :445「機制台帳的清點流程」(2)：「新加的機制從 diff 判不出來，`harness-cold-store` 動工時和文件段的其他檢查一起看，判不了就交主會話」。
  - **判：本批不做，交主會話**（主會話同意，那一列的觸發由主會話改）。 能做的只是代理指標：diff 動了 `.claude/settings.json` 的 hooks、`build/ci/local/local_check.json`、`build/ci/local/hint_hook.json` 而沒動台帳，就報。它本身又是一個會擋的新機制，判不出「改了既有機制的數字」和「新加機制」的差別；和冷庫無關。批次表我不能改（範圍限制），請主會話把這一列的「什麼時候做」改成新的觸發。
- 冷庫本身不擋也不提示，不加機制台帳的列（台帳「進」的條件）。

## 5. 驗收（反例先失敗）

測試放 `tests/common/ci/test_cold_store.py`（`tests/common/ci/CMakeLists.txt` 的 glob 自動收成 `build.ci.cold_store`，標籤 cpu），在暫存目錄建 git repo 跑；先寫測試、在工具不存在或錯誤實作時確認失敗，再實作。

1. 搬一個測試批次（檔內有獨有字串、檔名獨有）：之後 Grep 工具（ripgrep，從 repo 根目錄）、`git grep` 找字串命中 0；Glob 找檔名命中 0（讀法見 Q3）；`cold_lookup <代號>`、`cold_lookup <原路徑>` 都印出原內容；長檔用 `--page` 讀到最後一頁，內容等於原檔最後幾行。Grep 工具的部分在真 repo 的一次性 clone 上做一次，結果記 dev_log（單元測試用 `rg` 若裝了就跑、沒裝就 skip 並記下）。
2. `cold_store.py move <代號>`：標記檔離開工作樹、索引多出對應列、`git show <commit>:<路徑>` 和移除前位元組相同；沒有標記的規格文件（`<!-- spec -->`，同一批改過）、標了別的代號的檔留在原處。反例：有未提交改動、0 份、索引有未提交改動、`HEAD` 不在 `origin/master` 上時，什麼都沒動且結束碼 1。
3. dead-refs：fixture 文件引用搬走的舊路徑 → `--check` 不報；引用兩邊都沒有的路徑 → 報出來、結束碼 1。
4. cache 上限：fixture 的 HANDOFF「現況」40 行不報、41 行在只改文件的 tree 上 `document_findings` 報出（`tests/common/ci/test_local_check.py` 加一個測試；判定本身 `local_check.py:243-249` 已在，本批不改它）。

## 6. 突變

- 條款突變：新清單 `tests/common/ci/cold_store_mutations.json`（不在 `tests/common/mutation/` 底下；runner 以 `--catalog` 指定，`harness_hooks_mutations.json` 的 description 有同樣的跑法），每條帶 `guards: harness-cold-store-declaration §2.x`。至少：只看標記（拿掉第一行條件）、記下的是移除前的 `HEAD`、`HEAD` 不在 `origin/master` 上要拒絕、未提交改動要拒絕、0 份要拒絕、索引取最後一列、`known` 看索引、分頁的最後一頁、`merge_step cold-store` 在工具不存在時回非 0（Q2）。
- 改動行的自動產生：照 card-flow 4.3。
- 跑在 Mac 上（這兩份清單都不建置 target，只跑 Python），不用 Linux 主機。
- 風險：並行的 mutation-ledger（#558）改 `tests/common/mutation/` 的格式時，新清單照它合併後的格式；要改 `tests/common/mutation/` 才跑得了的話 → 停下回報。

## 7. 會改的檔案

```
新增  tools/cold_store.py
新增  tools/cold_lookup.py
新增  tests/common/ci/test_cold_store.py
新增  tests/common/ci/cold_store_mutations.json
改    tests/common/ci/test_local_check.py            驗收 4
改    tools/merge_step.py                             docstring；Q2
改    tests/common/ci/test_merge_step.py              Q2 選 A 時
改    tests/common/ci/harness_hooks_mutations.json    Q2 選 A 時（刪一條）
改    docs/architecture/target/v2/card-flow.zh-Hant.md            :22、:177
改    docs/architecture/target/v2/harness-dead-refs-declaration.zh-Hant.md  :42（Q1 選 A 時）
新增  docs/architecture/target/v2/harness-cold-store-declaration.zh-Hant.md（本檔）
新增  docs/architecture/target/v2/harness-cold-store-merge-approval.zh-Hant.md
新增  docs/dev_logs/2026_12_21_gyo2_harness_cold_store.zh-Hant.md
repo 外  主 checkout build/evidence/v8-arch-gyo2-harness-cold-store/（名單草稿、搬家腳本、審查報告、索引實例）
```

`docs/cold-index.tsv` 本 PR 不建立：第一次 `move` 時由腳本建（含欄名）；沒有這個檔時 `cold_lookup` 與 `known` 當成空索引。

**不碰**（brief 的範圍限制，並行的 mutation-ledger 卡）：`tests/common/mutation/` 底下任何檔、根目錄 `.gitattributes`、`harness-adjustment-proposal.zh-Hant.md`、`harness-mechanism-ledger.zh-Hant.md`、`HANDOFF.md`、`rebuild-batch-plan.zh-Hant.md`。需要改時寫進回報交主會話。合併後 HANDOFF 要記的（合併列、10.9 的狀態）由主會話寫。

## 8. 停止條件

- 任一驗收項做不到（例：搬出工作樹後，某種一般搜尋仍碰得到冷庫的內容）→ 停下回報，不加更多規則去補（方案 10.9）。
- 一次性搬家的名單草稿「拿不準」超過 20 份 → 停，交圖書管理員和主會話（方案 10.9）。
- 需要改第 7 節「不碰」的檔才做得完 → 停，寫進回報。
- 被任何檢查或 hook 擋下 → 先停下回報，不換方法完成同一件事。
- 估時超過 18 h（12 h 的 1.5 倍）→ 停下回報四件事（花了多少、得到什麼、還差什麼、值不值得繼續）。
- 名單草稿的時間盒 2 h 超過 1.5 倍 → 同上。

## 9. 驗證

- dev_log 同一變更。
- 本機檢查（push 前，背景跑）；L1 三平台（改了 `tools/`、`tests/common/ci/`，`ci_scope` 不會判成只改文件）。
- 合併前給使用者看兩樣（方案 10.9 完成條件）：索引格式與幾列實際例子、一次 `cold_lookup` 的實際輸出。這兩樣寫進合併前核准頁。

## 10. 待開卡清單

- 一次性搬家的執行：觸發「本 PR 合併、圖書管理員定案名單後」。
- 〈後續小事〉:445 (2) 的新觸發：主會話定。
