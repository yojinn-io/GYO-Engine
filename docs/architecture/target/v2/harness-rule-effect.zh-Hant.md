<!-- batch: v8-arch-gyo2-harness -->
# 規則對照的整理（`v8-arch-gyo2-harness` 的 `harness-rule-log-review`）

2026-12-17，「任務卡」harness 調整。這是 HANDOFF `v8-arch-gyo2-rule-effectiveness-log`（11-30）約定的「累積一兩週後整理」：哪些規則抓到東西、哪些存在但沒被用上、哪些地方沒有規則。也當作 harness 檢查文檔第 9 步（逐條規則量效果）的觀察版。

## 0. 資料與做法

- 來源：`origin/gyo2` `909cf4b49` 的 `HANDOFF.md` 決定表中帶「規則對照」的列，共 303 列（11-30～12-17）。
- 抽取與分類：抽「規則對照：」之後的文字（`rule-log.tsv`），本卡逐列讀後把每列**只歸一類**（`classify.py` 裡的 id 清單；沒列名的，照文字判成空白或例行）。都在主 checkout `build/evidence/v8-arch-gyo2-harness/`。
- 一列有多個抓到者時，歸到**實際最早抓到的那一個**；規則是否存在另寫在說明裡。
- 限制：(1) 只記了「被糾正或審查抓到」的事；規則在背後默默防住的事不會出現，而有些錯（例如文件斷參照）根本不會產生這種列，所以「沒出現」不能當成規則沒用、或沒有問題的證據。(2) 同一件事有時記兩列（例：`1210-479-q2-c-…` 與 `1210-481-…`），按列數計。(3) 11-30 之前沒有這欄。

## 1. 總數

| 類別 | 列數 |
|---|---|
| 空白（「—」「無」「不適用」「無規則該抓的事項」） | 140 |
| 例行：規則有照做、沒抓到錯（四條件核對、四樣轉交、原話核對、照規則交使用者定） | 40 |
| **規則存在、沒用上，由使用者或 side chat 抓到** | 46 |
| 沒有規則，使用者帶來新資訊或新原則 | 16 |
| 審查層抓到（設計審查、純淨審查、敵對式檢查） | 17 |
| 宣告的停止條件、或「推翻決定先問」讓卡片自己停下 | 16 |
| 機械程序抓到（合併步驟、完整突變重跑、〈後續小事〉觸發） | 8 |
| 主會話、其他卡抓到，或流程規則再犯 | 20 |
| **合計** | **303** |

## 2. 各類

### 2.1 規則存在、沒用上（46 列）

| 該抓到的原則 | 列（省略 `v8-arch-gyo2-`） | 規則所在 |
|---|---|---|
| 機制不保守、不拿「現在的需求／成本」擋機制 | `render-b3-q1`、`cutscene-product-u5`、`1212-505-q1-c-q3-a-q2-back`、`1213-net-channels-card`、`1213-diff-write-detection-card`、`1213-499-hold`、`inventory-i2-q2` | 記憶 `gyo2-mechanism-not-conservative`、`practical-standard-not-for-mechanism`；AGENTS §1-1 |
| 講現況、下判斷前先查程式、git、決定表 | `registry-fingerprint-q1`、`disconnect-keep-seat`、`linux-disk-claim-wrong`、`mechanism-cards-1202`、`pointer-on-enter`、`1210-479-q2-c-and-kernel-propagation`、`1210-481-propagation-d-noedit-order` | AGENTS §2-3；記憶 `verify-before-premise`、`check-history-before-judging` |
| 先看成熟實作、比別家（含自己的 Engine） | `monster-u1-rejected`、`cutscene-gate-stop`、`1210-474-i4-ui-q3-b-no-input`、`effect-material-ownership`、`approve-462`（side chat 抓到）、`1213-tools-use-content-path`、`1213-tools-paths-engine-only`、`1213-499-p1p2-evaluate-e`、`1213-tools-interaction-research` | AGENTS §2-1；記憶 `copy-mature-solutions-first`、`questions-with-others-designs`、`tools-use-engine-base`；批次表設計審查第 5 項 |
| 先問該不該存在、不疊補丁 | `i4-rev2-q3-q4`、`1213-tools-mode-a-499-ea` | AGENTS §2-2；記憶 `no-shit-mountain`、`repair-vs-rebuild` |
| 交設計前列前提、分清機制與功能 | `cutscene-premise-next-level`、`cutscene-assets-follow-scene`、`1212-483-swap-same-step-known`、`inventory-i4-q1-q3`、`1210-476-departure-four-states`、`seat-hold-until-round-end`、`1210-ui-node-model-research`、`1210-482-ui-node-model-b` | 記憶 `premises-before-decisions`、`premise-engine-or-author` |
| 對照使用者的核心、逐個轉手點 | `keep-seat-q1-q3-q6`、`keep-seat-voluntary-leave`、`render-b3-q3` | 記憶 `check-direction-not-scope`、`engine-not-rigid-for-authors` |
| 轉述保留原意與前提 | `safehouse-414-rev4-answers`、`1212-483-merge-approval-3-5` | 記憶 `side-chat-handoff-four-things` |
| 交給使用者定的事要交 | `1211-license-missing-warns`、`1213-main-judged-order`、`1212-approve-502-rev2-start`（模型選擇） | 記憶 `decision-points-for-learning`、`pure-review-fable-only-for-mechanism` |
| 其他（範圍與原話、遊戲例子、模板、改判定的檢證） | `linux-scope-remote`、`linux-docker-only`、`1204-cards-tools-portals`、`1214-win-lan-kit-copy-not-framework`、`1210-469-s0h-assert-rewrite`（side chat 抓到） | 記憶各條；navigator 検証者 |

**讀法**：
- 46 列都有可用的原則，寫在 AGENTS §1、§2、批次表或記憶裡；記憶裡的多條是 AGENTS §1-1、§2-1～§2-3 的換句話說。
- 錯多半出在「推薦的那一刻」：卡片寫選項、side chat 整理、主會話轉述時，沿用了上一手的前提或推薦（`monster-u1-rejected`、`safehouse-414-rev4-answers`、`cutscene-assets-follow-scene`、`1213-diff-write-detection-card`、`1213-499-hold`、`1212-483-merge-approval-3-5` 都寫明「照抄」「照轉」）。
- 所以這一類**不靠加條文改善**；本卡的調整案不為它新增規則（理由是使用者的方向「不加條文去補」，加上這裡顯示規則本來就在）。

### 2.2 沒有規則、使用者帶來新東西（16 列）

`playtest-1130-findings`、`map-is-map`、`target-hit-marker-fix`（試玩）、`i1-client-test-gaps`（「按層級分」當時沒成文，12-01 起成為記憶 `tests-protect-mechanism-by-layer`）、`shot-sound-sync-offset`、`cursor-frame-rule`、`client-flicker-fix-in-adapter`、`client-flicker-approve-r1`、`1206-decisions`、`1210-472-content-size-a`、`1212-t3-tools-no-catalog-d1`、`1212-t3-model-viewer-intermediate-doc`、`1210-merge-steps-followups-and-card-notice`、`1212-open-four-followup-cards`、`1212-followup-triggers`、`1212-483-b5-a-and-systemparam-card`（後四列促成 12-10、12-12 的流程規則）。

### 2.3 審查層抓到（17 列）

| 抓到者 | 列 |
|---|---|
| 純淨 Code Review | `cutscene-hold-policy`（Fable）、`cutscene-review-round3`、`cutscene-r1-b`（Fable；同列設計審查也抓到另一件）、`map-is-map-review-step23`、`1210-469-world-generation-a2`、`1214-ab-bake-review-two`、`1216-512-taken-by-message`（使用者隨後指出原則）、`1213-tools-path-helpers-engine-io`（工具，Opus） |
| 設計審查 | `render-b2-s5`、`1212-t3-rev4-approved`、`1214-505-replaced-target-notice-a`（第 5 項 Bevy）、`1211-482-merge-resolve-into-layout-a` |
| 兩份審查（未分） | `render-b2-mid-impl`、`world-inspection-q7`、`world-inspection-q7-prime` |
| 敵對式檢查 | `tools-port-adversarial-result`、`1213-approve-net-channels` |

純淨審查與設計審查抓到的是不同種類（前者：同一集合兩種意思、重複表示、用狀態推事件；後者：超出宣告、偏離 Bevy、格式改了沒標修訂），兩者都留。

### 2.4 卡片自己停下（16 列）

停止條件：`net-tick-as-commit`、`render-b4-mutations-32`、`inventory-i1-impl-q1-q2`、`render-c1-copy-f1-cvtt`、`sound-required-only-version-row`、`457-sdl-forward-f1`、`1210-render-d3-taa-reference-a`、`1211-tools-t1b-license-notice-a`、`1212-483-b4-report-accept`、`1212-496-p2-q2-q5-b`、`1213-505-retarget-498-tests-a`、`1213-ui-runtime-color-a`、`1216-517-direction-1`。推翻決定、改公開介面、方向先問：`1213-499-eb-a`、`1216-499-diffable-split-pending`、`1210-468-c3-s2-a`。

**讀法**：停止條件與「先問」是這段期間由卡片自己觸發次數最多的關卡。反例也有：`weapon-switch-after-i1` 是宣告的停止條件過時（決定改了沒同步），由動工前對照抓到（歸 2.6）。11-30 把停止條件與「改判定的檢證」定為「暫定照做、等整理再定」：**整理的結論是留**。改判定的檢證：`1210-approve-478-e3`、`1213-505-retarget-498-tests-a` 照用；`1210-469-s0h-assert-rewrite` 沒照用而漏。

### 2.5 機械程序抓到（8 列）

- 合併步驟：`1206-merge-448`（兩個 PR 改到同檔）、`1210-merge-478-462-477-470-471`、`1210-merge-466`（L1 在 draft 被跳過）、`1213-merge-498-483-509`（PR 間衝突）。
- 完整突變重跑或突變執行：`392-merged`（**殺它的測試被改**那一類：卡片只照「find 在改動範圍」選，完整重跑才抓到；同列 C4458 由 CI 警告計數抓到）、`393-survivor-investigate`、`1208-merge-443-455`（catalog 的 expect 跟著清單漂移，Mac 補跑才露出）。`-1217-mutation-principle` 記的 #505 四條也屬此類。
- 〈後續小事〉觸發：`1213-depart-shot-fix-ab`。

`392-merged` 說明新突變原則的第 3 種（殺它的測試被改）不能省，而且要由工具選。

### 2.6 主會話、其他卡抓到，或流程規則再犯（20 列）

`pause-resume-1201`、`required-review-routing`、`1204-merge-427-416`、`performance-overlay-restyle-approve`、`450-full-mutation-a`、`1211-refactor-450-start`、`1212-merge-507`、`1213-missed-wake-after-merge`、`1216-518-freeze-followups-a`、`1216-start-to-loading-approved`、`1213-t3-rev5-e1-e2`、`weapon-switch-after-i1`、`i1-gaps-from-i2-save`、`d3d12-windows-lead`、`approve-d3d12-pipeline`、`d3d12-revision3`、`d3d12-rev4-no-fable`、`1213-498-f1-fix-in-card`、`1213-508-catalog-write-a`、`tp-client-lowered-flaky`。

其中 10 列是記憶裡的流程規則再犯（`close-loop-with-cards`、`check-running-before-sleep`、`archivable-means-card-done`、`probe-runs-need-timeout`……）；`1213-missed-wake-after-merge` 寫明原因是主會話上下文壓縮後摘要漏了一步。流程規則放在記憶與壓縮摘要裡會漏，這是把它們收進 repo 一份流程文件的理由。

## 3. 引用到的規則

被引用的：AGENTS §1-1、§1-3、§1-10、§2-1、§2-2、§2-3、§2-5、§2-6、§4（合併）；navigator 的「Fable 只給純淨審查」與「實作者 Fable → 審查 Opus」（`cutscene-rebuild-b`、`navigator-fable-rebuild`、`cutscene-rebuild-review`、`cutscene-product-approve-r2`、`1212-approve-502-rev2-start`）；「上段至少一個不用小模型的敵對檢查者」（`tools-port-adversarial-result`）；記憶 `no-guards-against-misuse`（`i1-client-test-gaps`，對應 AGENTS §3 的「不加擋誤用的守衛」）。

沒出現的：`effort-gearbox.md` 的「失敗の判定」、「切り替えの原則」第 4 項、xhigh／max／ultracode 的起點；`navigator.md` 的「失敗したとき」、xhigh-reviewer。依第 0 節限制 1，**不據此刪條文**。

## 4. 對調整案的結論

1. 停止條件、改判定的檢證、設計審查、純淨審查、敵對式檢查、合併步驟：**都留**，收進流程文件。
2. 2.1 的錯不靠新規則處理。
3. 流程規則從記憶搬進 repo 的流程文件（2.6）。
4. 突變第 3 種要做進工具（2.5）。
5. 確認關卡：開工核准、合併核准的列多數空白，但不是全無用——`1212-483-merge-approval-3-5`（合併核准時使用者問出漏寫的前提）、`1212-approve-502-rev2-start`（開工核准時使用者抓到模型選錯）都是確認列抓到的；使用者也在 `1213-main-judged-order` 明說上段宣告要自己定。所以結論是**保留宣告的核准，把另外的「模型／檔位確認」併進宣告核准**（不是拿掉確認），合併維持常設授權。
