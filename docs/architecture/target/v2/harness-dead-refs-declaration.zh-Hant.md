<!-- batch: v8-arch-gyo2-harness-dead-refs -->
# 事前宣告：斷參照與規則文字（`harness-dead-refs`，2026-12-20）

批次代號：`v8-arch-gyo2-harness-dead-refs`。規格：`harness-adjustment-proposal.zh-Hant.md`（以下稱「方案」）第 2 節表 `harness-dead-refs` 列、第 3 節表最後一欄標 `dead-refs` 的各列、第 1 表 M3、第 4 節 D5。
基準：origin/master `907740ff9`（#528 合併後）。分支 `claude/harness-dead-refs-8089aa`，PR base master。

## 1. 開卡 brief 的固定項

| 項 | 內容 |
|---|---|
| 身分與回報 | 任務卡；回報主會話 `local_cb825af5-cff5-45d9-9c01-e92ad7a9e912`。卡片正體中文；文件照原語言（AGENTS、`agents/`、`tests/common/mutation/README.md` 日語；`.claude/agents/`、`docs/architecture/README.md`、程式註解英文；其他 zh-Hant）；commit／PR 日語 |
| 合併與分支 | **規則類 PR**（動 `AGENTS.md`、`agents/`、`.claude/agents/`；方案第 5 節的路徑清單）。常設授權不適用，等使用者說「合併」。合併前固定跑一次敵對式檢查（Opus／high，脈絡分開：只給 diff 與方案第 3 節的表）。不 rebase、不 force push；跟上 master 用 fetch＋merge |
| 模型／檔位 | 實作 Opus／medium（方案第 2 節）；審查者＝主會話讀 diff；敵對式檢查 Opus／high；U2 試行資料的整理用子 agent Opus／medium（唯讀） |
| 時間盒 | **不填**（實作批，靠停止條件） |
| 估時 | 2 h；超過 3 h 停下回報（方案第 2 節共通的 1.5 倍） |
| 停止條件 | 斷參照的正確指向要改規則的意思才寫得通（不是單純換節號）→ 那一處停，交主會話；要動 AGENTS §1、推翻使用者決定 → 停，問使用者；U2 試行結果不支持「機構級才 Fable」→ 不寫 `navigator.md:53-54`，交主會話 |
| 驗證 | dev_log 同一變更；L1：本批改了三個測試檔的註解，`ci_scope` 不會判成只改文件，照常跑三平台 |
| 突變 | 不跑：只改註解與文件，沒有改動行上的突變、沒有新加或改過的突變、沒有改過殺突變的測試的判定（`-1217-mutation-principle` 三種都是 0）。掃描手段：`git diff --stat` 只列文件與三個 `.cpp`／`.hpp` 的註解行 |
| 〈後續小事〉裡等這張卡的列 | 搜 `dead-refs`、`斷參照`：無 |
| 不碰 | hook 腳本、`.claude/settings.json`、CMake（`harness-hooks` 那張卡並行）；方案第 3 節標 `resident-trim`、`process-doc`、`handoff-split` 的列；歷史紀錄 |

## 2. 改動（方案第 3 節標 `dead-refs` 的列）

| # | 檔案 | 原文 → 新文 | 依據 |
|---|---|---|---|
| R1 | `AGENTS.md` §4 第 1 項 | 「ユーザーが『合併』と言ったときだけ合併する」→ 常設の許可を含める＋規則を変える PR は除く（方案第 3 節的新文，括號內的說明不進 AGENTS） | 方案第 3 節 U1 列；第 6 節 U1（使用者 12-19 定 A） |
| R2 | `agents/navigator.md:27` | 例 `~/.claude/agents/xhigh-reviewer.md` → `.claude/agents/pure-code-reviewer.md` | 方案第 3 節；D6 |
| R3 | `agents/navigator.md:53-54` | 「モデルは Fable」→ 機構の審査は Fable、それ以外は Opus、理由を報告に書く | 方案第 3 節 U2 列；D3；試行結果見第 4 節 |
| R4 | `.claude/agents/pure-code-reviewer.md` | 刪 `model: fable`；「Opus when the code in scope was written by Fable」→「The launcher picks your model (agents/navigator.md)」 | 方案第 3 節；M5 |
| R5 | `rebuild-batch-plan.zh-Hant.md:16` | 「換模型的檢查由純淨 Code Review（Fable）負責」→ 照 navigator（機構級 Fable，其他 Opus、沒有換模型的檢查） | 方案第 3 節；D3、S6 |
| R6 | `tests/common/mutation/README.md:3,53,57` | AGENTS §14.5／§14.2／§14.4 → `agents/navigator.md` 的検証者 | 方案第 3 節 |
| R7 | `tests/common/mutation/README.md:22` | 第 5 項整項刪除（編號不重排：第 7、8 項引用「(9)」「1〜4 と 9」，重排會讓其他文件引用的項號錯開） | 方案第 3 節；S5 |
| R8 | `tests/common/mutation/README.md:58` | 刪「（AGENTS §3）」 | 方案第 3 節 |
| R9 | `docs/checkup/README.md:13` | 刪「（AGENTS.md §11、§13）」 | 方案第 3 節 |

## 3. 斷參照的掃描（D5、F3 列、M3）

### 3.1 範圍與手段

- 範圍（D5）：`AGENTS.md`、`agents/`、`.claude/agents/`、`docs/architecture/README.md`、`docs/architecture/target/v2/README.md`、`tests/**/README.md`（5 份），加上 F3 列點名的 `docs/checkup/architecture/README.md`、`docs/checkup/documentation/README.md` 與三個測試檔。流程文件（D9）還不存在，不掃。
- 舊節號：`git grep -l -P 'AGENTS(\.md)?\s?§\s?(1[0-6]|[5-9])(?![0-9])'`，命中 322 檔（正例：`tests/common/mutation/README.md:3` 的 §14.5 有命中）。現行 AGENTS 只有 §1～§4。
- 路徑：範圍內每個反引號與 markdown 連結裡的路徑，對樹上的路徑與相對於該檔的路徑檢查存在（腳本放 scratchpad，不進 repo）。命中多數是相對名稱或範例（`games.csv`、`gyo.ui`、`YYYY_MM_DD_…`），逐條看過；真的斷的只有下表的 `docs/architecture/README.md` 三處，`apps/`、`engine/config` 等在健檢 README 裡是「檢查什麼」的說明，不是連結。
- 冷庫索引 `docs/cold-index.tsv`（方案 10.9）還不存在，不適用。
  - 2026-12-21 起（`harness-cold-store`）：引用的路徑在工作樹或在 `docs/cold-index.tsv` 裡都算有效，兩者都沒有才算斷參照；用 `python3 tools/cold_lookup.py --check <路徑>...` 判（印出兩邊都沒有的路徑）。抽取哪些字串算路徑，仍照上一項逐條看。
- **補掃（12-20 敵對式檢查 S1、S2）**：方案的掃描式漏兩種——`AGENTS.md` 與 `§` 之間有反引號（改用 `AGENTS(\.md)?`?\s*§`，正例 `checkup/documentation/README.md:17`），以及 §1～§4 的舊引用（節號仍存在、意思已換）。範圍內的檔逐條看過 §1～§4 的引用，補了 X10、X11。
- **範圍說明（敵對式檢查 S4）**：`docs/architecture/README.md` 那列在方案第 3 節標 `process-doc`，但第 1 表 M3 與本卡 brief 把它的斷參照交給本批。本批只改 `:5`、`:64`、`:75` 三處與「Updated」行；固定節的新增仍留 `process-doc`。檔案由圖書管理員持有，改動由主會話轉告。

### 3.2 原指向 → 新指向

| # | 位置 | 原指向 | 新指向 | 依據 |
|---|---|---|---|---|
| X1 | `docs/architecture/README.md:5-6` | 「AGENTS.md and agents/ point here by section name」（AGENTS、agents 都沒有指向這頁：`grep -n 'architecture/README' AGENTS.md agents/*.md` 0 件） | 「Other documents may link to the section names below」；固定節名仍不變（不寫節數：`process-doc` 會再加一個固定節） | 方案第 3 節 README 列「`:5` 改成不說 AGENTS 指過來」；D9（AGENTS 不加指標） |
| X2 | `docs/architecture/README.md:64` | AGENTS.md section 7（舊 §7 MUST「Product の追加・複製・削除は…登録データの変更で完結させる」，`9dbed417f^:AGENTS.md:458`） | 刪引用（方案寫「改 §1-8」，但 §1-8 只講刪除、不講複製；這句講的是複製，換成 §1-8 會改依據的意思。和 X9 同一個舊 §7，一致處理） | 方案第 3 節 README 列；12-20 敵對式檢查 S3 |
| X3 | `docs/architecture/README.md:75` | `plans/kernel/README.md` 寫成「The rework in progress」 | 「reference, finished」 | 方案第 3 節 README 列；C2 |
| X4 | `docs/checkup/architecture/README.md:8` | AGENTS.md §11、§13（舊 Refactoring、Code Review Rules） | 刪括號（規則已刪；「立案由使用者決定」本身留著） | F3 列；方案第 3 節 `docs/checkup/README.md:13` 同句同處理 |
| X5 | `docs/checkup/documentation/README.md:14` | AGENTS.md §15（舊 Before Completing） | `rebuild-batch-plan.zh-Hant.md`〈開卡 brief 的固定項〉「驗證」：每批 dev_log 同一變更（`rebuild-batch-plan.zh-Hant.md:34`） | F3 列；規則仍在，換到現在的出處 |
| X6 | `tests/common/mutation/README.md:19` | AGENTS §2（舊 §2＝Architecture Is Allowed to Evolve 的「観測された Pressure」；現行 §2 是「進め方」，意思不同） | 刪「、AGENTS §2」，「観測された Pressure」留著 | F3 列「規則已刪就刪引用」；D5 範圍（`tests/**/README.md`）的掃描多找到的一處 |
| X7 | `tests/common/audio/CharacterizationTests.cpp:20` | AGENTS §14（舊 Test and Defect Handling） | AGENTS §2-5（Test を通すために Test を変えない） | F3 列；同一條規則還在 |
| X8 | `tests/common/net/ReplicationTests.cpp:477` | AGENTS §14.3（舊 Defect の対応） | AGENTS §2-5（再現する → 失敗する Test にする → 直す） | F3 列；同一條規則還在 |
| X10 | `docs/checkup/documentation/README.md:17` | `AGENTS.md` §15（證據放固定位置） | `rebuild-batch-plan.zh-Hant.md`〈開卡 brief 的固定項〉「工具」（`:35`） | 敵對式檢查 S1：方案的掃描式不容許 `AGENTS.md` 與 `§` 之間有反引號，漏掉這行 |
| X11 | `docs/checkup/architecture/README.md:47-48` | 「不是 AGENTS.md §2：§2 自 PR #178 起允許基盤 Architecture 以予見為根據設計…」（舊 §2〈基盤 Architecture〉，`9dbed417f^:AGENTS.md:117`；現行 §2 是「進め方」） | 刪這段比較，依據只留 D78（OS 層的規則本身不變） | 敵對式檢查 S2；掃描式只抓 §5～§16，§1～§4 的舊引用要逐條看 |
| X9 | `tests/common/support/TestRangeAllotter.hpp:6` | AGENTS §7（舊「共通 Test は共通または合成の Test Data を使用する」，`9dbed417f^:AGENTS.md` §7 MUST） | 刪引用（現行 AGENTS 沒有這條；§1-8 是 Product 可刪，不是 Test Data） | F3 列「規則已刪就刪引用」 |

### 3.3 不改的命中（分類）

| 類 | 檔 | 處理 |
|---|---|---|
| 歷史紀錄 | `docs/dev_logs/`、各 `plans/`（含 `object_fps_pvp/plans/`、`tools/plans/`）、HANDOFF、宣告、核准頁、研究、`decision-record/`、健檢的日期報告、v2 的報告類（`global-audit`、`kernel-mutation-*-report`、`rebuild-r0*`、`rebuild-diagram-review`）、`rebuild-batch-plan.zh-Hant.md:151,304`（已完成批的列）、`v2/README.md:150`（dev_log 連結的說明） | 不改寫（方案第 7 節、F3 列） |
| 現行設計文件引用舊 AGENTS 節當依據 | `docs/architecture/` 的 `authority-sources.zh-Hant`、`determinism`、`entity-store`、`field-session`、`os`；`target/kernel.zh-Hant`、`target/runtime-composition.zh-Hant`；v2 的 `json`、`net`、`text`、`rebuild-concept`、`rebuild-naming`、`rebuild-vocabulary`；`rebuild-batch-plan.zh-Hant.md:536`；`docs/checkup/documentation/README.md:16`（第 7 項「規則的遵守」的例子全是舊節）；`docs/object_fps_pvp/` 的 `assets`、`entity-model`、`log-contract`、`network-architecture`、`protocol-v8`、`protocol-v9`、`target/entity-model`；`docs/voxel_map_editor/design.zh-Hant.md`。約 21 檔、55 行 | **停，交主會話**（停止條件）。多數引用舊 §6（Dependency and Product Boundaries）、§7、§9；現行 §1 有部分對應（§1-3、§1-4、§1-6、§1-8），但舊節的條目有些已刪，逐行要判「換成哪一項」或「刪引用」，換錯就改了依據的意思。另外 `docs/architecture/` 頂層幾份是搬 master 前的舊設計，該不該留在現行位置是圖書管理員的事。`checkup/documentation/README.md:16` 要照現行規則重寫檢查清單，屬規則內容的改動 |

## 4. U2 的試行結果（方案第 6 節 U2 的條件）

全表與讀法：[harness-dead-refs-u2-trial.zh-Hant.md](harness-dead-refs-u2-trial.zh-Hant.md)。

| 模型 | 輪數 | 指出 | 採 | 不採 | 誤報 |
|---|---|---|---|---|---|
| Fable | 37 | 495 | 375（76%） | 108 | 2（0.4%） |
| Opus | 30（一般 12、Fable 暫停期 12、未寫 6） | 298 | 218（73%） | 73 | 5（1.7%） |

**判定：寫 R3。** 條文改動的是「機構級以外改用 Opus」（原條文一律 Fable）；這一半有資料支持：Opus 在「一般」12 輪採 70%、誤報 3（2.4%，Fable 0.4%，件數少），抓到過真缺陷（#466、#477、#520、#512）。「機構級用 Fable」是原條文本來就有的部分，不是這次新寫的；它只有質化案例（#498 F-1、#499 B1、#527 S4 等），沒有同一批兩種模型都審的對照組。所以不碰停止條件，但把缺口寫明，交主會話與使用者在合併時看。

## 5. 主會話的判定（12-20）

1. 第 3.3 節「現行設計文件引用舊 AGENTS 節」：本 PR 不做，交圖書管理員；批次表〈後續小事〉加一列，觸發「#546 合併後，圖書管理員」。
2. `agents/navigator.md:64`：本 PR 補上，和 `:53-55` 一致（敵對式檢查 S6）。
3. 批次表〈開卡 brief 的固定項〉「合併與分支」：本 PR 改成指 AGENTS §4（常設授權、規則類除外），不留過渡期（敵對式檢查 S7）。規則類的路徑清單由主會話手動對方案第 5 節。
4. `docs/architecture/README.md` 的三處：主會話轉告圖書管理員。

## 6. 待開卡清單

- 第 3.3 節「現行設計文件引用舊 AGENTS 節」：已寫進批次表〈後續小事〉，觸發「#546 合併後，圖書管理員」。

## 8. 敵對式檢查（12-20，Opus／high，脈絡分開：只給 diff 與方案第 3 節的表）

結果：blocker 0、should 7、nit 7。

| # | 指出 | 處置 |
|---|---|---|
| S1 | `checkup/documentation/README.md:17` 的 `` `AGENTS.md` §15 `` 漏掃 | **修**（X10），補掃描式 |
| S2 | `checkup/architecture/README.md:47-48` 的舊 §2 | **修**（X11） |
| S3 | `README:64` 換成 §1-8 改了意思 | **修**：改成刪引用（X2） |
| S4 | README 那列標 `process-doc` | **說明**（第 3.1 節）：M3 與 brief 交給本批；「four」拿掉 |
| S5 | U2 子統計對不上表 | **修**：照表重算，判定段加誤報率對比 |
| S6 | `navigator.md:64` 和 R3 不一致 | **修**（主會話判，第 5 節） |
| S7 | AGENTS §4 和 brief 固定項 `:32` 衝突；「規則を変える PR」沒有現行定義 | **修** brief 固定項（主會話判，第 5 節）；清單由主會話手動對 |
| N1 | `navigator.md:27` 新例子的角色固定 | 不改：方案 D6 指定的新文 |
| N2 | 「AGENTS §2-5」的記法 | 不改：repo 內慣用（規則效果表）；`README:64` 已改成刪引用，不再有兩種記法 |
| N3 | 第 5 項刪除後 GitHub 渲染會重排 | 不改：原始碼的項號是引用的依據；重排會讓其他文件引用的項號錯開 |
| N4 | mutation README `:3` 沒寫「改判定的檢證」 | 不改：照方案第 3 節的新文（指 navigator 検証者）；名稱的定義屬 `process-doc` |
| N5 | `checkup/documentation/README.md:14` 括號後半不在批次表 | 不改：後半是健檢 README 自己的分工說明，不是引用 |
| N6 | navigator `:55`「報告」是誰的 | 不改：照方案第 3 節 U2 的新文 |
| N7 | 試行表 #521、#527 S4、#474 三列 | **修** |
