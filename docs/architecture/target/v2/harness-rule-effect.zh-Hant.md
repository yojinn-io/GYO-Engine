# 規則對照的整理（`v8-arch-gyo2-harness` 的 `harness-rule-log-review`）

2026-12-17，「任務卡」harness 調整。這是 HANDOFF `v8-arch-gyo2-rule-effectiveness-log`（11-30）約定的「累積一兩週後整理」：哪些規則抓到東西、哪些存在但沒被用上、哪些地方沒有規則。也當作 harness 檢查文檔第 9 步（逐條規則量效果）的觀察版。

## 0. 資料與做法

- 來源：`origin/gyo2` `909cf4b49` 的 `HANDOFF.md` 決定表，所有帶「規則對照」的列，共 303 列（11-30～12-17）。抽取腳本只取「規則對照：」之後的文字；分類是本卡逐列讀後人工判，下面每類都列決定表的 id，可逐列回查。
- 限制：(1) 只記了「被糾正或審查抓到」的事；規則在背後默默防住的事不會出現，所以「沒被引用」不等於沒用。(2) 一列可能有多個抓到者，歸到最早抓到的那一個。(3) 11-30 之前沒有這欄。

## 1. 總數

| 類別 | 列數 | 說明 |
|---|---|---|
| 空白（「—」「無」「不適用」「無規則該抓的事項」） | 140 | 其中 68 列是動工前核准、合併、開卡的紀錄列 |
| 照規則例行完成（四條件核對、四樣轉交、原話核對） | 約 20 | 規則有被照做，沒有抓到錯 |
| **使用者抓到，規則其實存在**（卡片、side chat、主會話都沒用上） | 41 | 見 2.1 |
| 使用者抓到，沒有規則（使用者帶來新資訊或新原則） | 13 | 見 2.2 |
| 審查層抓到（設計審查、純淨審查、敵對式檢查） | 17 | 見 2.3 |
| 宣告的停止條件、或「推翻決定先問」讓卡片自己停下 | 16 | 見 2.4 |
| 機械程序抓到（合併步驟、完整突變重跑、CI 警告計數、試玩） | 10 | 見 2.5 |
| 主會話或其他卡的流程漏失（記憶裡的流程規則再犯，由別人抓到） | 10 | 見 2.6 |

## 2. 各類

### 2.1 規則存在、沒用上，使用者抓到（41 列）

按「該抓到的規則」歸，同一列可算進兩條：

| 該抓到的原則 | 列（id 省略 `v8-arch-gyo2-` 前綴） | 規則所在 |
|---|---|---|
| 機制不保守、不拿「現在的需求／成本」擋機制 | `render-b3-q1`、`render-b2-s5`、`cutscene-product-u5`、`1212-505-q1-c-q3-a-q2-back`、`1213-net-channels-card`、`1213-diff-write-detection-card`、`1213-499-hold`、`inventory-i2-q2` | 記憶 `gyo2-mechanism-not-conservative`、`practical-standard-not-for-mechanism`；AGENTS §1-1 |
| 講現況、下判斷前先查程式、git、決定表 | `registry-fingerprint-q1`、`disconnect-keep-seat`、`world-inspection-q7-prime`、`linux-disk-claim-wrong`、`mechanism-cards-1202`、`pointer-on-enter`、`1210-479-q2-c-and-kernel-propagation`、`1213-499-hold` | AGENTS §2-3；記憶 `verify-before-premise`、`check-history-before-judging` |
| 先看成熟實作、比別家（含自己的 Engine） | `monster-u1-rejected`、`cutscene-gate-stop`、`1210-474-i4-ui-q3-b-no-input`、`effect-material-ownership`、`1213-tools-use-content-path`、`1213-tools-paths-engine-only`、`1213-499-p1p2-evaluate-e`、`1213-tools-interaction-research` | AGENTS §2-1；記憶 `copy-mature-solutions-first`、`questions-with-others-designs`、`tools-use-engine-base` |
| 先問該不該存在、不疊補丁 | `i4-rev2-q3-q4`、`1213-tools-paths-engine-only`、`1213-tools-mode-a-499-ea`、`1213-499-p1p2-evaluate-e` | AGENTS §2-2；記憶 `no-shit-mountain`、`repair-vs-rebuild` |
| 交設計前列前提、分清機制與功能 | `cutscene-premise-next-level`、`cutscene-assets-follow-scene`、`1212-483-swap-same-step-known`、`inventory-i4-q1-q3`、`1210-476-departure-four-states`、`seat-hold-until-round-end` | 記憶 `premises-before-decisions`、`premise-engine-or-author` |
| 對照使用者的核心、逐個轉手點 | `keep-seat-q1-q3-q6`、`keep-seat-voluntary-leave`、`disconnect-keep-seat`、`render-b3-q3` | 記憶 `check-direction-not-scope`、`engine-not-rigid-for-authors` |
| 轉述保留原意與前提 | `safehouse-414-rev4-answers`、`1212-483-merge-approval-3-5` | 記憶 `side-chat-handoff-four-things` |
| 其他（範圍與原話、遊戲例子、模型、模板） | `linux-scope-remote`、`linux-docker-only`、`1204-cards-tools-portals`、`1212-approve-502-rev2-start`、`1214-win-lan-kit-copy-not-framework`、`1213-main-judged-order`、`1210-ui-node-model-research`、`1210-472-content-size-a` | 記憶各條 |

**讀法**：
- 41 列裡，每一條該用的原則**都已經寫在 AGENTS §1、§2 或記憶裡**；沒有一列是「缺規則」。記憶裡的多條是 AGENTS §1-1、§2-1～§2-3 的換句話說。
- 錯多半出在「推薦的那一刻」：卡片寫選項、side chat 整理、主會話轉述時，沿用了上一手的前提或推薦（`monster-u1-rejected`、`safehouse-414-rev4-answers`、`cutscene-assets-follow-scene`、`1213-diff-write-detection-card`、`1213-499-hold`、`1212-483-merge-approval-3-5` 都寫明「照抄」「照轉」）。
- 所以**再加條文不會改善**（規則都在），這和使用者的方向（優先拿掉、不加條文）一致。有效的是外部檢查：見 2.3、2.4。

### 2.2 沒有規則、使用者帶來新東西（13 列）

`playtest-1130-findings`、`map-is-map`、`target-hit-marker-fix`（試玩才看得到）、`i1-client-test-gaps`（「按層級分」當時沒成文，12-01 起成為記憶 `tests-protect-mechanism-by-layer`）、`shot-sound-sync-offset`、`cursor-frame-rule`、`client-flicker-fix-in-adapter`、`client-flicker-approve-r1`、`1206-decisions`、`1210-472-content-size-a`、`1212-t3-tools-no-catalog-d1`、`1212-t3-model-viewer-intermediate-doc`、`1216-512-taken-by-message`。這類是使用者的設計判斷，不是 harness 能補的。

### 2.3 審查層抓到（17 列）

| 抓到者 | 列 |
|---|---|
| 純淨 Code Review | `cutscene-hold-policy`（Fable）、`cutscene-review-round3`、`cutscene-r1-b`（Fable）、`map-is-map-review-step23`、`1210-469-world-generation-a2`、`1214-ab-bake-review-two`、`1216-512-taken-by-message`、`1213-tools-path-helpers-engine-io`（工具，Opus） |
| 設計審查（每批固定一步） | `render-b2-s5`（S-5）、`map-is-map-review-step23`、`cutscene-r1-b`（Opus）、`1212-t3-rev4-approved`、`1214-505-replaced-target-notice-a`（第 5 項 Bevy）、`1211-482-merge-resolve-into-layout-a` |
| 兩份審查（未分） | `render-b2-mid-impl`、`world-inspection-q7`、`world-inspection-q7-prime` |
| 敵對式檢查 | `tools-port-adversarial-result`、`1213-approve-net-channels` |

純淨審查與設計審查抓到的是不同種類（前者：同一集合兩種意思、重複表示、用狀態推事件；後者：超出宣告、偏離 Bevy、格式改了沒標修訂），兩者都留。純淨審查的 Opus 版（工具）也抓到東西（`1213-tools-path-helpers-engine-io`）。

### 2.4 停止條件、「推翻決定先問」讓卡片自己停下（16 列）

`net-tick-as-commit`、`render-b4-mutations-32`、`inventory-i1-impl-q1-q2`、`weapon-switch-after-i1`、`render-c1-copy-f1-cvtt`、`sound-required-only-version-row`、`457-sdl-forward-f1`、`1210-render-d3-taa-reference-a`、`1211-tools-t1b-license-notice-a`、`1212-483-b4-report-accept`、`1212-496-p2-q2-q5-b`、`1213-505-retarget-498-tests-a`、`1213-ui-runtime-color-a`、`1216-517-direction-1`、`1213-499-eb-a`、`1216-499-diffable-split-pending`。

**讀法**：宣告的停止條件是這段期間**唯一一個每次都由卡片自己觸發**的關卡，16 次都是卡片自停、交使用者或主會話。11-30 把它和「改判定的檢證」定為「暫定照做、等整理再定」：**整理的結論是留**。改判定的檢證：`1210-approve-478-e3` 照五點走完、`1213-505-retarget-498-tests-a` 照用；`1210-469-s0h-assert-rewrite` 是沒照用而漏。也留。

### 2.5 機械程序抓到（10 列）

- 合併步驟：`1206-merge-448`（兩個 PR 改到同檔）、`1210-merge-478-462-477-470-471`、`1210-merge-466`（L1 在 draft 被跳過）、`1213-merge-498-483-509`（PR 間衝突）。
- 完整突變重跑：`392-merged`（**「殺它的測試被改」那一類**：卡片只照「find 在改動範圍」選，完整重跑才抓到）、`393-survivor-investigate`；`-1217-mutation-principle` 記的 #505 四條也屬此類。
- CI 警告計數：`392-merged`（C4458）。
- 試玩：見 2.2。

`392-merged` 說明新突變原則的第 3 種（殺它的測試被改）不能省，而且要由工具選，不能靠卡片手選。

### 2.6 流程漏失（10 列）

`pause-resume-1201`、`required-review-routing`、`1204-merge-427-416`、`performance-overlay-restyle-approve`、`450-full-mutation-a`、`1211-refactor-450-start`、`1212-merge-507`、`1213-missed-wake-after-merge`、`1216-518-freeze-followups-a`、`1216-start-to-loading-approved`。都是記憶裡的流程規則（`close-loop-with-cards`、`check-running-before-sleep`、`archivable-means-card-done`、`probe-runs-need-timeout`……）再犯；`1213-missed-wake-after-merge` 寫明原因是主會話的上下文壓縮後摘要漏了一步。**流程規則放在記憶與壓縮摘要裡，會漏**；放進 repo 的一份流程文件、合併時照文件逐步做，是 `harness-process-doc` 的理由。

## 3. 沒被引用的規則

303 列裡從沒出現過的：AGENTS §3「誤用を防ぐガードは足さない」；`effort-gearbox.md` 的「失敗の判定」、「切り替えの原則」第 4 項、xhigh／max／ultracode 的起點；`navigator.md` 的「失敗したとき」、xhigh-reviewer。被引用的：AGENTS §1-1、§1-3、§1-10、§2-1、§2-2、§2-3、§2-5、§2-6、§4（合併）；navigator 的「Fable 只給純淨審查」與「實作者 Fable → 審查 Opus」（`cutscene-rebuild-b`、`navigator-fable-rebuild`、`cutscene-rebuild-review`、`cutscene-product-approve-r2`、`1212-approve-502-rev2-start`）；「上段至少一個不用小模型的敵對檢查者」（`tools-port-adversarial-result`）。

沒被引用不等於沒用（第 0 節限制 1），所以本卡**不據此刪條文**；只在 `harness-resident-trim` 合併重複的段落。

## 4. 對調整案的結論

1. 停止條件、改判定的檢證、設計審查、純淨審查、敵對式檢查、合併步驟：**都留**，收進流程文件。
2. 不新增規則：2.1 的 41 列都有規則。
3. 流程規則從記憶搬進 repo 的流程文件（2.6）。
4. 突變第 3 種要做進工具（2.5）。
5. 核准關卡：68 列動工前核准／合併／開卡的紀錄列，規則對照都是空白；使用者的糾正都出現在方向與選項的問題列，不在「開始」「合併」這種確認列。但使用者在 `1213-main-judged-order` 明說上段宣告的動工前核准要自己定。所以：合併已有常設授權；上段宣告的動工前核准**留給使用者**；計畫的「模型／檔位」不再另外問，併進宣告的核准（見提案 D2）。
