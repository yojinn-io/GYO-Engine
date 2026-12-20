<!-- batch: v8-arch-gyo2-harness-process-doc -->
# 事前宣告：流程收到一處（`harness-process-doc`，2026-12-20）

批次代號：`v8-arch-gyo2-harness-process-doc`。規格：`harness-adjustment-proposal.zh-Hant.md`（以下稱「方案」）第 2 節表 `harness-process-doc` 列、第 3 節 `docs/architecture/README.md` 列、第 4 節 D7、D9、第 5 節、第 6 節 U4、10.2、10.5（`process-doc` 各點、里程碑）、10.6、10.7 補充 2～5、10.9「標記從哪裡來」。
**核准**（主會話 12-20）：估時 18～26 h 同意；P7 等前兩批合併後再做。Q1：P4（`pr_timing.py`）拆成另一個 PR，**不屬於規則類**，照常設授權合併（`rule_paths.json` 不收它；fewer-prs 管的是同一條功能線，P4 是獨立的工具）。Q2：`milestones.json` 第一筆用 #539 的 merge commit `59df6e32c`。U4 的記憶對照表做好就交主會話，記憶的刪改由主會話做。
基準：origin/master `d7c0a3238`。**依賴**：#548（`tests/common/ci/` 與 `harness_hooks_mutations.json` 同檔）、`harness-resident-trim`（文件段的兩條上限）、`harness-handoff-split`（新的 HANDOFF 形狀）都合併之後才動 `build/ci/local/local_check.json`（第 2 節 P7）；其他部分可以先做。

方案定這批是**主軸**：流程文件是之後每張卡開卡、合併時讀的那一份。

## 1. 開卡 brief 的固定項

| 項 | 內容 |
|---|---|
| 身分與回報 | 任務卡「harness 調整」（本卡）；回報主會話 `local_cb825af5-cff5-45d9-9c01-e92ad7a9e912`。卡片與流程文件正體中文；程式註解英文；commit／PR 日語 |
| 合併與分支 | **規則類 PR**（新流程文件、`tools/rule_paths.json`、`tools/merge_step.py`、`build/ci/local/local_check.json`、`tests/common/ci/`）。常設授權不適用，等使用者說「合併」。問「合併」前固定跑一次敵對式檢查（Opus／high，只給成果物與方案第 5 節、10.5 的元要求）。分支從最新的 origin/master 開；不 rebase、不 force push |
| 模型／檔位 | 實作 Opus／high（方案第 2 節；寫成所有會話照做的規則）；設計審查 Opus／high（`merge_step.py`、`pr_timing.py` 是工具）；純淨 Code Review Opus／high（工具，非機制級，D3）；審查者另加主會話、圖書管理員（`docs/architecture/README.md` 的固定節）；敵對式檢查 Opus／high |
| 時間盒 | **只有 P5「PR 大小門檻的計算」填**：1.5 h（量測類）。其他是實作，不填 |
| 估時 | **重估 18～26 h**（方案原本 4 h，10.5 已寫明不夠）：P1 流程文件 7～9 h、P2＋P3 規則路徑與合併步驟腳本 4～6 h、P4 里程碑重算工具（含 token）4～6 h、P5 1～1.5 h、P6～P8 1～2 h、審查與處置 1～2 h。超過 26 h 的 1.5 倍（39 h）前，每到一個 P 的估時上限就回報一次 |
| 停止條件 | (1) 搬來的條文之間互相矛盾、或和改過的 AGENTS 矛盾 → 停，列出交主會話（方案第 2 節）；(2) 搬記憶的流程條目時，記憶和 HANDOFF 的決定列寫法不同 → 照決定列寫，列出差異交主會話，不自己挑；(3) 要新寫規則（方案第 5 節「搬來，不新寫規則」）→ 停，交主會話；(4) P4 讀會話紀錄時，發現要複製紀錄內容才算得出來 → 停（10.6 只放彙總數字）；(5) P5 的資料算不出門檻（例：大小與 L1 失敗沒有關係）→ 照實寫「算不出」，不照抄 Google 的 100／1000 行 |
| 驗證 | dev_log 同一變更；`tests/common/ci` 全過；L1 三平台 |
| 突變 | 條款突變加進 `tests/common/ci/harness_hooks_mutations.json`（P3 至少 4 條、P4 至少 2 條，第 2 節）；`pr_timing.py`、`merge_step.py` 的其他行照 `-1217-mutation-principle` 只跑改動行上的 |
| 〈後續小事〉裡等這張卡的列 | 搜 `process-doc`、`流程文件`：動工時列；現在已知的是 `harness-mutation-select` 的「Python 改動行的自動產生」（不是本批）與 `harness-mutation-cost` 的「image tag 共用函式」（不是本批），本批只核對它們的觸發欄不空 |
| 不碰 | `AGENTS.md`（D9：AGENTS 不加指標）、`agents/`（`resident-trim`）；`.github/workflows/`；冷庫（`cold-store`，本批只留呼叫點）；記憶檔（U4 交主會話刪）；歷史紀錄 |

## 2. 產出

### P1 流程文件 `docs/architecture/target/v2/card-flow.zh-Hant.md`（D9）

第一行 `<!-- spec -->`（持續維護，不進冷庫）。**搬來，不新寫規則**；每一節附出處（決定 id、方案節號、記憶名）。四要素＋10.2 加的兩項：

1. **環節與關卡**：開卡（brief 固定項）→ 事前宣告 → 動工前核准 → 實作 → 本機檢查（`harness-hooks`）→ 設計審查與純淨審查（排在最後一次 L1 之前，10.2 第 6 點）→ 最後一輪 L1 之前跟上主線一次 → L1 → 突變（`-1217-mutation-principle`）→ 合併前核准頁 → 合併（常設授權四條件，或規則類等使用者說「合併」）→ 卡片做完（最後回報、可封存）→ 冷庫（`cold-store` 落地後）。每個環節寫產出與關卡（可以數的條件）。
2. **失敗退回表**：L1 失敗照 10.1 的 22 次分類各退回哪一環；「不穩定」一類退回去修，不靠重跑（10.7 補充 3）；本機檢查降級、時間盒超時、突變存活。
3. **風險 × 驗證器表**：上段／下段（navigator）× 核准關卡、審查的模型與輪數、敵對式檢查要不要加、人手清單（只給宣告的條款）與改動行的自動產生（10.3 合判「高」）。不決定拿掉哪種審查（10.2 第 6 點）。
4. **里程碑**：觸發（搬 master 這類大合併之前，或每合併 23 個改程式的 PR）；報告的關卡（快照 commit、校準數字、〈後續小事〉逐列清點成三種狀態之一）；退回（數字超過門檻 → 動作）；問使用者一次（這一輪哪裡最慢、最煩，10.7 補充 5）；時間盒提示的退役條件（10.5）。
5. **合併順序與相依**（10.2 漏了的）：同一檔的規則類 PR 不並行；突變三批的先後；改 `container_run.py` 的批不並行。
6. **里程碑重算的工具**：P4 的用法。

另外收進來的（方案第 5 節）：
- 批次表〈每批的設計審查〉（`rebuild-batch-plan.zh-Hant.md`，以節名為準），加 10.7 補充 4（「要精準、少報勝過誤報」；設計審查對照宣告審，純淨審查不變）。
- 批次表〈開卡 brief 的固定項〉，照方案第 5 節改：合併照 U1（四條件；規則類等「合併」）、時間盒欄位、流程文件的路徑、批次代號＝標記用的代號（10.9）、PR 大小門檻（P5）。
- 批次表〈後續的觸發與開卡〉。
- HANDOFF `-1210-merge-steps-followups-and-card-notice` 的合併步驟；`-1216-merge-when-done` 的四條件（第 3 條寫「突變已分類」）；「L1 綠」的定義；合併列一行的寫法（D1，配合 `handoff-split`）；主 checkout 與主會話工作樹在每次合併後跟上 origin/master（`-1220-main-checkout-ff`、`-1220-hook-reads-launcher-dir`）。
- 停止條件與改判定的檢證：照 `navigator.md` 検証者的五點，舉近期宣告的寫法，不另定格式。
- 記憶裡的流程條目（D7）：`pr-merge-method`、`ci-watch-interval`／`gh-watch-interval`、`draft-pr-l1-skip`、`close-loop-with-cards`、`archivable-means-card-done`、`check-running-before-sleep`、`probe-runs-need-timeout`、`subagent-no-polling`、`no-home-dir-evidence`、`time-box-and-decision-gate`、`card-title-format`、`dev-log-per-batch`、`linux-host-ssh-key` 的排隊規則、`build-tool-paths`、`mutation-rerun-scope`。本卡只讀記憶，不改。
- side chat 與卡片的上下層：寫「見使用者全域設定的 side chat 規則」，不複製。

批次表裡被搬走的三節，原處留一行指向流程文件（批次表留現況）。

### P2 `tools/rule_paths.json`（規則類路徑的單一來源）

方案第 5 節「規則類 PR」的清單：規則文字、執行規則的程式、`guards` 非空的突變條目被刪或 `expect` 被放寬。流程文件引用它，不重抄。`cold_store.py`、`cold_lookup.py` 這類還不存在的路徑照寫（`cold-store` 落地時就在清單裡）。

### P3 `tools/merge_step.py`（方案第 5 節「腳本由誰做」）

三個子命令，只讀，不合併、不寫 HANDOFF：
- `rule-class <PR>`：PR 改動的路徑對 `rule_paths.json`；再看 `mutations*.json` 的 diff 裡，`guards` 非空的條目有沒有被刪、`expect` 有沒有被放寬（放寬＝新的正規式能配到舊的配不到的字串；判斷不了就當作放寬）。對中就印出原因、結束碼 1：主會話不用常設授權合併。
- `milestone`：數上次里程碑以來合併的改程式 PR（改程式＝`ci_scope` 判成不只是文件）。上次里程碑記在 `tools/milestones.json`（快照 commit 與日期，里程碑報告完成時由主會話追加）。到 23 就印出「該開里程碑」。
- `cold-store <批次代號>`：呼叫 `tools/cold_store.py move`；檔案不存在時印出「cold-store 尚未落地，跳過」、結束碼 0。

條款突變（至少 4 條）：`rule-class-misses-guards-deletion`、`rule-class-misses-loosened-expect`、`milestone-counts-docs-only`、`cold-store-missing-fails`。

**落地之前**照方案：規則類由主會話手動對清單；里程碑由主會話手動數，記在 HANDOFF 現況。

### P4 里程碑重算工具 `tools/pr_timing.py`（10.1、10.6）

把 `build/evidence/v8-arch-gyo2-harness/pr-timing/` 的 `analyze.py`、`gaps.py` 收成 repo 裡的一支工具：
- 只讀既有資料（`gh pr list`、`gh run list`、`git log`），不新增手動紀錄；`gh` 呼叫有間隔，次數印在輸出。
- 環節的耗時（10.1）；L1 失敗的分類表格式照 `l1_failure_classes.tsv`（分類本身仍要人讀 log，工具只列出待分類的 run）。
- token（10.6）：掃本機 `~/.claude/projects/` 下 GYO 工作目錄的紀錄與子代理紀錄，按 `message.id` 去重，用 `gitBranch` 對 PR、用 `timestamp` 對環節；四種 token × 模型分開列；「審查 token ÷ 實作 token」（10.7 補充 5）。**只輸出彙總數字**到 `build/evidence/<批次>/token/`，不複製紀錄內容；量不到的（雲端、其他機器、已刪除的會話）列成「不在樣本內」。第一次跑先印最早的紀錄日期。
- 條款突變（至少 2 條）：`token-not-deduplicated`（同一 `message.id` 算兩次 → fixture 的總數要錯）、`main-branch-spread-into-prs`（`master` 分支的訊息被攤進 PR）。

### P5 PR 大小門檻（10.7 補充 2）

用 10.1 的 30 個 PR（`prs.json` 的 `additions`、`deletions`）與 22 次 L1 失敗，看「大小 × L1 失敗次數」的關係，定一個可以數的門檻寫進 brief 固定項。時間盒 1.5 h；算不出就照實寫（停止條件 5）。

### P6 `docs/architecture/README.md` 的固定節（圖書管理員持有，經主會話協調）

方案第 3 節那列：加一個固定節指到 HANDOFF 的現況與流程文件（名稱由圖書管理員定）；`:5` 不再說 AGENTS 指過來；`:64` 改 AGENTS §1-8；`:75` 改「參考、已結束」。本卡出草稿，圖書管理員定稿。

### P7 文件段改成擋（10.5 第 3 點）

`build/ci/local/local_check.json` 的 `documents.blocking` 改成 `true`。條件：`resident-trim`、`handoff-split` 都已合併，而且在本批 head 上跑文件段沒有任何 finding。**注意**：`gate.blocking` 仍是 false，所以這一步只讓文件段不過的 tree 算「不通過」，push 照樣放行並提示（和 `mac.blocking` 同理，`harness-hooks-merge-approval.zh-Hant.md` 1.2）。

### P8 收尾

- 方案第 2 節的樹與表照流程文件改（10.5 最後一點）；其餘各批（`mutation-cost`、`mutation-ledger`、`mutation-select`、`cold-store`）照 10.3 的數據重估，寫進方案第 2 節。
- U4：合併後，把「記憶名 → 流程文件的節」對照表交主會話，由主會話刪記憶、改 `MEMORY.md`。本卡不改記憶檔。

## 3. 動工前要主會話定的事

- **Q1 分不分 PR**：P4（`pr_timing.py`＋token）和其他部分沒有相依，只在第一次里程碑前要有。建議**分成兩個 PR**：A＝P1～P3、P5～P8（流程文件與合併步驟，規則類）；B＝P4（工具，規則類，因為 `rule_paths.json` 會收它）。理由：A 的 diff 以文件為主，B 以程式與測試為主，審查的人看的東西不同；合在一起超過 P5 可能算出的大小門檻。記憶 `fewer-prs` 傾向少開 PR，所以交主會話判。
- **Q2 `tools/milestones.json` 的第一筆**：搬 master（#539）當第一次里程碑，還是 12-19 的健檢 H？`milestone` 子命令從這一筆開始數。建議 #539 的 merge commit：健檢 H 是搬 master 之前的全量，兩者時間相近，取搬 master 比較好對 PR 號碼。

## 4. 完成條件

- P1～P8 照第 2 節做完；流程文件每節有出處；批次表三節改成指向流程文件。
- `merge_step.py` 在 #545、#546（規則類）上判成規則類，在一個只改程式的 PR 上判成不是；`milestone` 在 `d7c0a3238` 上的數字和主會話手動數的一致。
- `pr_timing.py` 在 10.1 的 30 個 PR 上，環節耗時和 `phases.json` 的結果一致（允許的差距寫在 dev_log）。
- 條款突變全 killed；設計審查、純淨審查、敵對式檢查都已處置。
- dev_log `docs/dev_logs/2026_12_xx_gyo2_harness_process_doc.zh-Hant.md`，第一行是批次標記。

## 6. 修訂 1（12-20，實作中，主會話的判定）

- **核准**：宣告整份核准。Q1：P4（`pr_timing.py`）拆成另一個 PR，**不屬於規則類**（`rule_paths.json` 不收它），照常設授權合併；第 1 節「規則類，因為 `rule_paths.json` 會收它」以這條為準。Q2：`milestones.json` 第一筆用 #539 的 `59df6e32c`。
- **P3 的規則類判定收窄**（HANDOFF `-1220-guards-expect-review`）：刪掉帶 `guards` 的突變、或拿掉 `guards` 的任何一條條款，算規則類；改其他欄位（`what` 以外）列進主會話核對清單，不影響結束碼。條款突變照改（`ps-*` 7 條）。
- **結束碼**（純淨審查 should 3）：判定用 3（規則類、該開里程碑），0 是否；其他非 0 是工具出錯。
- **門檻放進規則類的檔**（設計審查 should 9）：`milestone_every_code_prs` 從 `milestones.json` 移到 `rule_paths.json`，`milestones.json` 只留每次里程碑的紀錄，主會話追加時不必等「合併」。
- **失敗退回表的「本批定」三列、PR 大小門檻 2000 行、第 8 節的未定項**：主會話核可。
- **流程文件路徑**：`build/ci/local/hint_hook.json` 的 `process` 本批改指 `card-flow.zh-Hant.md`（`harness-hooks-declaration.zh-Hant.md:108` 交代本批改）。HANDOFF 現況加一行流程文件的路徑：`handoff-split` 合併後，和 P7 同時做（現況由主會話寫，避免和 `handoff-split` 衝突）。**12-21 實作改放 HANDOFF 的入口（檔頭）**：現況由主會話整段覆寫，放入口不會被蓋掉；流程文件第 1 段同步改。
- **〈後續小事〉「機制台帳的清點流程」**：(1) 逐列清點、(3) 碰到時補列寫進流程文件第 9 節；(2)「文件段檢查新加的機制有沒有台帳列」改期到 `harness-cold-store` 動工時（「新加的機制」從 diff 判不出來）。
- **依賴 #548**：流程文件引用的 `-1220-hook-reads-launcher-dir` 在 #548 裡；本批合併前 #548 要先合併。
- **敵對式檢查（12-20，Opus／high）的處置**：blocker 2、should 4、note 4。
  - 規則類清單補漏（blocker 1、2）：`.claude/` 整個目錄、`CLAUDE.md`、`*/CLAUDE.md`、`*/AGENTS.md`、`.mcp.json`；`build/ci/` 整個目錄、`.github/` 整個目錄、`tests/common/mutation/` 整個目錄、`tests/common/*/run_mutations.py`。近一個月 10 個合併裡，新加的路徑只碰過 #539、#545（本來就是規則類），一般 PR 不會因此變規則類。
  - 新增 `review_paths`（should 3、6）：`tests/common/CMakeLists.txt`、`tools/milestones.json` 改了就進核對清單、不影響結束碼；判成放寬就算規則類。
  - 清單從 merge base 讀（should 4）：`rule-class` 讀 merge base 的 `tools/rule_paths.json`，`milestone` 讀 `--head` 的；還沒落地時用工作樹的。
  - 合併步驟第 1 步改成跑 `rule-class`、判核對清單（should 5）；之後各步順延一號。
  - 重複的突變 id 報錯；`cold-store` 失敗一律結束碼 1（note 7、8）。
  - 不改：里程碑「改程式」的定義（note 9）。照 `ci_scope.docs_only`，`docs/` 下的突變清單與腳本算文件、`AGENTS.md` 算程式；在 10.1 的 30 個 PR 上和 `analyze.py` 的定義一樣都是 23 個，里程碑時用 `pr-timing` 重算再看。
  - 宣告第 4 節「和主會話手動數的一致」（note 10）：12-20 逐個看 `59df6e32c..origin/master` 的 9 個合併動到的頂層目錄，手數也是 #540 #541 #542 #545 #546 共 5 個，和工具一致。

## 7. 修訂 2（12-21，範圍追加：主會話的記憶併入流程文件）

主會話 12-21 轉來（使用者核准「照計畫做」：主會話的記憶整理，流程類的部分併進 harness）。和 P7 一起合併。

- 流程文件補進 18 條記憶的做法：13 條原本沒收（第 1、2、4.2、4.4、4.6、6、7、10、11 節），5 條補漏句。只收「怎麼做」，事故寫一句或指 HANDOFF id。`fewer-prs` 只搬「一條功能線一個 PR」，它的「push 前先 rebase」「四列 L1」已過時，不搬。
- 流程文件裡「記憶 `x`」的出處（15 處）改成 HANDOFF id 或一句理由；記憶不在 repo，讀者看不到。舊宣告與 dev_log 是歷史紀錄，不改。
- 批次表 `:33` 的「單一問題 >2 h」：master 上那一行在〈開卡 brief 的固定項〉裡，本批已把那一節換成指向流程文件的一行（流程文件第 4.4 節寫的是「每個問題各自一個時間盒，取代舊的單一問題超過 2 小時」），不必另改。
- 機制台帳加一列「主會話的記憶索引（`MEMORY.md`）大小」：上限 15 KB，里程碑時主會話量，連續兩個里程碑在上限內就退役。
- 增量另做一次敵對式檢查，只給增量的 diff 與主會話的那則訊息。
- 估時：多 2～3 h（併入 1.5 h、敵對式檢查與處置 1 h）。

## 8. 修訂 3（12-21，範圍追加：gearbox 切換原則第 1 項）

- **推翻 `harness-resident-trim-declaration.zh-Hant.md:40` 的判斷**（那裡寫「`:32` 不改：大而曖昧的要求先計畫，本身就是調查」），理由相反：計畫不是調查；調查的部分照原則 3 另外升 xhigh。:40 已加註指到這裡。
- 風紀委員核對 #550（resident-trim）後指出一處沒對齊：`agents/effort-gearbox.md`〈ギアの切り替えの原則〉第 1 項「まず ultracode か xhigh で計画し」→「まず ultracode で計画し（使わないときは high）」。理由：和同檔 :11「xhigh は調査が必要なときにだけ使う」與使用者 11-19 的話一致，計畫不是調查（主會話依 12-19 的方針判）。
- 規則文字：本 PR 是規則類，使用者說「合併」時主會話把這一句一起列出。
- 敵對式檢查和 P7 增量的敵對式檢查合在一起做。
- HANDOFF 的一句：`handoff-split` 正在動 HANDOFF，等它合併後跟上 master，在新的 `HANDOFF.md` 裡帶這一句（和 P7 同時）。

