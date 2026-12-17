# harness 調整方案（`v8-arch-gyo2-harness`）

「任務卡」harness 調整，2026-12-17。上層：GYO2 重建主會話（架構師）。

**狀態**：整體方案。待決事項 D1～D9 由本卡判定（使用者 12-17：「你先自己判，完了交給一個subagent做對抗，我最後只看整體方案。」），經敵對式檢查（第 7 節）後交使用者看。**實作在 gyo2 搬到 master 之後開動**（使用者 12-17：「你現在做準備工作等gyo2分支合併到master後開動」）；在那之前只做不改規則的準備（規則對照的整理、突變選取的試算），規則檔與流程文件都不動。

## 0. 出處與讀法

- 輸入：使用者 12-14 的「GYO-Engine gyo2 Harness Engineering 審核與整改方案」（Claude Docs，HANDOFF `v8-arch-gyo2-1217-review-inputs` 登記；以下稱「檢查文檔」，基準 `87eb6df75`）。
- 現況以 `origin/gyo2` `909cf4b49`（2026-12-17）重查。`87eb6df75..909cf4b49` 有 210 個 commit，碰 `AGENTS.md`、`agents/`、`.claude/` 的是 0 個：12-14 之後 harness 核心檔沒變，變的是 HANDOFF 的現況與兩條決定（`-1216-merge-when-done`、`-1217-mutation-principle`）。
- 分類：**已處理**／**部分處理**／**仍成立**／**不成立**。「移交」＝屬「任務卡」gyo2 搬 master 準備（`local_cd4b692d`，持有 `.github/workflows/`、分支設定、純代碼審查的 A／B／C 三類）。
- 判準是使用者的兩條方向：AGENTS 只放設計思想、流程與指路，不寫現況；結構或規則不對時先問「該不該存在」，優先拿掉，不加條文去補。所以檢查文檔的「新增機制」類建議（hooks、生命週期、索引檔、範本）都先問該不該存在，多數不做。
- 規則對照的整理（觀察版的「第 9 步」）在 [harness-rule-effect.zh-Hant.md](harness-rule-effect.zh-Hant.md)，本頁的判定引用它。

## 1. 逐條對照

### 1.1 發現（C／H／M／Low）

| # | 檢查文檔的主張 | 現況證據（`909cf4b49`） | 判定 | 處理 |
|---|---|---|---|---|
| C1 | HANDOFF 讀不了、現況停在一個月前 | 現況 12-16 已重寫（`HANDOFF.md:6-35`，3.6 KB），但已過時：表上 #505、#500、#504、#512 標「開著」，實際 12-16～17 已合併（`:1265`、`:1267`、`:1268`、`:1271`）。檔案 1,943,491 位元組、1,448 行、決定表 1,232 列、最長一行 6,227 字。「經過」（`:1273-1441`）停在 11-15；「下一步」（`:1442-1448`）是 11-15 的內容，還寫「照 AGENTS §14.4」。決定表沒有狀態欄。`v2/README.md:6` 仍寫「先讀 HANDOFF.md」 | **部分處理**（現況有寫，根因仍成立） | `harness-handoff-split`（D1） |
| C2 | 驗收規則刪了、流程還在跑（幽靈規則） | navigator／gearbox 的 §14 引用 11-30 已拿掉（#391）；「改判定的檢證」五點在 `navigator.md:25` 與批次表 `:34`；`-rule-effectiveness-log`（`HANDOFF:598`）定停止條件與五點「暫定照做、等整理再定」。仍斷的現行規則檔：`tests/common/mutation/README.md:3,22,53,57,58`、`docs/checkup/README.md:13`、`docs/architecture/README.md:5,64`；`effort-gearbox.md:28,39` 指「事前宣言の停止条件」，repo 裡沒有格式。「§14.4」全 repo 962 處，v2 資料夾 287 處，其餘在 `plans/`、`object_fps_pvp/plans/`、dev_log。11-30 後新增的 v2 文件只有 1 份還寫 §14（`render-pipeline-f-declaration`，12-02） | **部分處理** | 現行規則檔在 `harness-dead-refs` 修；歷史紀錄**不改寫**（不採「腳本改 164 處」）；停止條件與五點整理後的結論是**留**（`harness-rule-effect` 2.4），格式寫進流程文件 |
| H1 | 所有關卡一樣重 | 常設合併授權 `-1216-merge-when-done`（`HANDOFF:1257`）；每日決定列 12-10 52、12-13 33、12-16 25、12-17 6。`navigator.md:73` 要求計畫的模型／檔位另外確認；AGENTS §4 沒寫常設授權。規則對照：68 列開工／合併／開卡紀錄列全是空白，使用者的糾正都在方向問題列 | **部分處理** | D2 |
| H2 | 合併進 gyo2 後沒有自動 CI | `cross-platform.yml:8-9` push 只有 master | **仍成立**；**移交** | 搬到 master 後開發回到 master，push 觸發自然恢復 |
| H3 | 突變與 guard 是本地手工，證據不進紀錄 | Linux 主機有可重現工具 `tests/common/mutation/container_run.py`；`-1217-mutation-principle` 把每 PR 縮到改動處，但工具的 `select()`（`container_run.py:89`）仍以檔案為單位、本機靠卡片手選；證據在主 checkout `build/evidence/`（不追蹤），合併前核准頁記數字與 run 名 | **部分處理** | `harness-mutation-select`；突變不進 CI（新原則下每 PR 的量已小，見 2.1 試算）；證據位置不改 |
| H4 | 驗收不驗品質屬性 | workflows 無 sanitizer、fuzz | **仍成立**；**移交** | 搬 master 卡 |
| H5 | AGENTS §3「不加 guard」和實務相反 | 11 支 guard 掃的是寫明的邊界契約（Kernel、OS、plugin 邊界、命名等），符合「守衛只守寫明的契約」；設計審查第 4 項（批次表 `:21`）也這樣看。K2／K3 把設計決定藏在 guard 裡，是純代碼審查 C 類 | **不成立**；K2／K3 **移交** | §3 不改。`tests/common/mutation/README.md:22` 引用不存在的「ガードを立てる時期」，照 §3 的讀法改寫（第 3 節） |
| H6 | harness 一半在 repo 外 | `~/.claude/CLAUDE.md` 是全域規則（語言、side chat），不屬 GYO；AGENTS.md 會被載入（本 session 的 context 有它）——這兩點**不成立**。真正在外的：記憶檔裡的 GYO 流程規則；`~/.claude/agents/xhigh-reviewer.md`（`navigator.md:27`）；`~/Code/GitHome` | **部分成立** | D6、D7；參考原始碼的位置是指路，留 AGENTS |
| H7 | 規格編號進程式，抵消純淨審查 | 非測試原始碼 `X-n` 形式 1,263 處、錯誤碼 319 處；測試 1,980 處 | **仍成立**；**移交** | 純代碼審查 C 類 |
| M1 | 常駐內容 82% 是模型與檔位 | 常駐 16,862 位元組，和 12-14 相同；AGENTS 沒有指到現況與流程 | **仍成立** | AGENTS 加指路（`harness-process-doc`）；navigator／gearbox 合併重複段（`harness-resident-trim`） |
| M2 | 冷庫污染 | 23 份已結束線的 HANDOFF（最後更新 10-04～11-14）；dev_log 565 份無索引；v2 資料夾 247 檔 | **仍成立** | 舊線封存（D8）；dev_log 不建索引（檔名與 id 就是查找鍵） |
| M3 | 沒有程式碼 → 權威文件對照 | `docs/architecture/README.md` 最後更新 11-23 | **仍成立** | 不做：規則對照 303 列沒有一列的錯是「不知道要守哪份 DI」（`harness-rule-effect` 第 2 節） |
| M4 | 定期健檢停了 | `docs/checkup/` 最後 commit 11-13 | **仍成立** | D5 |
| M5 | 純淨審查者的模型規則自相矛盾 | `.claude/agents/pure-code-reviewer.md:5` `model: fable`，同檔又說 launcher 選；`navigator.md:53-54`、`:107` | **仍成立** | 拿掉定義裡的 `model:`；navigator 寫進 12-09 起的做法（D3） |
| L1 | AGENTS §3「定期的に」與每批做的實務不符 | 「定期」指的是整棵樹的純淨審查，12-14 那份就是；每批的是設計審查（批次表 `:11-25`）與需要時的差分純淨審查，是另一層 | **不成立** | §3 不改；每批的審查寫進流程文件（D4） |
| L2 | ultracode 在 repo 裡沒有定義 | ultracode 是 Claude Code 本身的模式；`navigator.md:57-70` 已寫它的模型 | **不成立** | — |
| L3 | 決定的 id 沒被用成索引 | id 可 grep，但同主題會撈到互相矛盾的列 | **仍成立** | 併入 D1 |

### 1.2 「缺失的機制」與整改各步

| 檢查文檔 | 判定 | 處理 |
|---|---|---|
| 第 0 步 STATE＋凍結 HANDOFF＋舊線封存 | 仍成立 | D1、D8 |
| 第 1 步 acceptance.md、錨點、範本、§3、模型矛盾 | 部分處理 | 「完成的定義」其實存在，散在批次表〈開卡 brief 的固定項〉（`:27-39`）、HANDOFF `-1210-merge-steps-…`、`-1216-merge-when-done`、記憶。不新增，改成**搬到一處**（`harness-process-doc`）。錨點腳本不做；範本不做（規則對照沒有格式造成的錯）；§3 不改；模型矛盾在 `harness-dead-refs` |
| 第 2 步 hooks | 不做 | 新增機制；規則對照裡沒有「機械可判、卻沒照做」的錯 |
| 第 3 步 CI 補洞 | 部分處理 | push、sanitizer、fuzz、斷參照檢查移交；突變選取做進工具；文件園丁＝D5 |
| 第 4 步 有狀態的決定登記 | 仍成立 | D1 不採（不遷移 1,232 列） |
| 第 5 步 依風險分級核准 | 部分處理 | D2 |
| 第 6 步 對照表、路徑載入、規格編號 lint | 不做／移交 | M3、H7 |
| 第 7 步 repo 外 harness 進 repo | 部分成立 | D6、D7 |
| 第 8 步 生命週期關卡 | 不做 | 又一層分類要維護；新突變原則已讓驗收量跟改動量走 |
| 第 9 步 每條規則 A/B 量效果 | 改做觀察版，**已完成** | [harness-rule-effect.zh-Hant.md](harness-rule-effect.zh-Hant.md)；A/B 重放不做（成本高，觀察資料已足以定 D2） |

## 2. 批次

上段／下段照 `agents/navigator.md`：本卡改的是全專案的流程與驗收關卡，「判斷できない」→ 全部當**上段**，不用小模型。檔位照 `agents/effort-gearbox.md`。審查者照 D3 的新條文：工具與文件用 Opus。

```
harness 調整（gyo2 搬到 master 後開動）
├─ harness-rule-log-review     Opus／high   ｜規則對照整理 → 已完成（準備）
├─ harness-dead-refs           Opus／medium ｜現行規則檔斷參照、模型矛盾、AGENTS §4 一行
├─ harness-mutation-select     Opus／high   ｜突變選取照新原則做進工具
├─ harness-handoff-split       Opus／medium ｜HANDOFF 拆開（D1；時段和主會話約）
├─ harness-process-doc         Opus／medium ｜流程收到一處＋AGENTS 指路
├─ harness-resident-trim       Opus／medium ｜navigator／gearbox 合併重複段、刪過渡條款
└─ harness-old-plans-archive   Opus／medium ｜舊線封存＋斷參照掃一次（D5、D8）
```

| 代號 | 上段的根據 | 實作者 | 審查者 | 檢證者 | 估時 | 生效 |
|---|---|---|---|---|---|---|
| `harness-rule-log-review` | 計畫的偵察（navigator：上段偵察不用小模型） | 本卡 Opus／high | 敵對式檢查（第 7 節） | — | 已完成 | 只產出文件 |
| `harness-dead-refs` | 判斷不了 | 本卡 Opus／medium | 主會話讀 diff | — | 1.5 h | 合併即生效；只修指向與一致性 |
| `harness-mutation-select` | 改驗收關卡的選取 | 本卡 Opus／high | 純淨 Code Review Opus／high（工具，非機制級，D3） | Opus／high：重放 #510、#505、#521、#392，逐類說明舊選、新不選的突變仍被什麼守住（改判定的檢證）；確認 #392 完整重跑抓到的那條、#505 那 4 條在新選取裡 | 6～8 h | 合併後新開始的突變跑用新選取；`changed-files` 留給搬 master 前的健檢（搬 master 卡） |
| `harness-handoff-split` | 改所有 session 的起點 | 本卡 Opus／medium（`git mv` 部分 low） | 主會話（HANDOFF 的寫入者） | — | 2～3 h | **只在和主會話約好的時段**：主會話暫停寫 → 本卡跟上、切分、推 → 主會話立刻合併 → 之後寫新檔 |
| `harness-process-doc` | 判斷不了 | 本卡 Opus／medium | 主會話 | — | 3～4 h | 合併後新開的卡照用；批次表的流程節搬走也在同一時段 |
| `harness-resident-trim` | 改常駐規則 | 本卡 Opus／medium（只合併、刪除，不寫新規則） | 主會話 | — | 1.5 h | 合併即生效 |
| `harness-old-plans-archive` | 判斷不了 | 本卡 Opus／medium | 主會話 | — | 2 h | 和搬 master 卡協調 |

先後：搬到 master 之後，`dead-refs`、`mutation-select`、`resident-trim` 先做（不依賴時段）；`handoff-split`、`process-doc` 在約好的同一時段落地；`old-plans-archive` 依搬 master 卡的時間。PR #528 目前指向 gyo2，搬到 master 後改指 master。

### 2.1 `harness-mutation-select` 的做法與試算

現在：`container_run.py:89` 的 `select()`，`changed-files` 取「檔案在 diff 裡」或「新加或改過」的突變。

改成新的 scope `change`（預設），取三種的聯集：
1. **改動行上的**：在 head 的 `file` 找 `find` 的行範圍，和 `git diff -U0 base head -- file` 的 head 側改動行相交；只刪不加的 hunk 算碰到刪除點的上下兩行。改動檔裡 `find` 找不到或不只一處的（stale）也選，讓 runner 報出來。
2. **新加或改過的**：沿用 `before.get(id) != m`。
3. **殺它的測試被改過的**：
   - 有 `cases` 的：從 diff 的測試檔找出被改行所在的 doctest 案例（`TEST_CASE`、`TEST_CASE_FIXTURE`、`SCENARIO`）；改在案例外（檔案層的 helper、fixture）就當該檔所有案例都改了。案例名符合 `cases` 的任一 glob、**而且該測試檔在突變 `target` 的目錄下**才選。
   - 只有 `target` 的：`add_executable(target …)` 所在目錄有改就選。
   - 有 `command` 的：`command` 指到的 repo 路徑有改就選。
- 「只跑自己這一層」不另寫規則：三種都從這次的 diff 出發，沒動的層選不到。
- 選取函式抽成一個模組，`container_run.py plan` 與本機 `run_mutations.py`（加 `--changed-since BASE`，印出選到的 id 與理由）共用，不再由卡片手選。`changed-files`、`catalogs`、`all` 保留。

**試算**（原型在本卡 scratchpad，只讀 git；正式版的檢證照上表重跑）：

| PR | 改動檔 | 舊 `changed-files` | 新 `change` | 新的組成（行／新改／測試） |
|---|---|---|---|---|
| #510（`f3813c7d0`，未合併） | 56 | 1,007 | 370 | 72／0／298 |
| #505 | 25 | 680 | 245 | 76／3／166 |
| #521 | 14 | 260 | 72 | 11／0／61 |
| #392 | 48 | 271 | 309 | 37／1／271 |

#392 是新選取**比舊的多**的一張：它就是 11-30 完整重跑抓到「殺它的測試被改」漏選的那張（`harness-rule-effect` 2.5），新選取把那一類補進來。其他三張降到 27%～37%。第 3 種佔多數，主因是測試檔層的 helper 一改就算全檔案例；這是寧多勿漏的取捨，實作時若要再收緊，要走改判定的檢證。

## 3. 規則文字的改動（實作時照此寫）

§1 不動。AGENTS 只改 §4 一行、加指路兩行。

| 檔案 | 現在 | 改成 |
|---|---|---|
| `AGENTS.md` §4 第 1 項 | 変更は PR で出す。ユーザーが「合併」と言ったときだけ合併する。rebase と force push はしない。 | 変更は PR で出す。合併は、ユーザーの許可（その都度の「合併」、またはユーザーが範囲を決めた常設の許可）があるときだけ行う。rebase と force push はしない。 |
| `AGENTS.md` §4 新增 | — | 現況と決定は `<HANDOFF のパス>`、作業の流れ（事前宣言、承認、合併、ミューテーションテスト）は `<流程文件のパス>` にある。（路徑以搬 master 後為準） |
| `agents/navigator.md:27` | `~/.claude/agents/xhigh-reviewer.md` のように定義にモデルがない Agent は… | 例を `.claude/agents/pure-code-reviewer.md` に換える（D6） |
| `agents/navigator.md:53-54` | モデルは Fable、ギアは high。Fable を用意できないとき、またはそのバッチの実装者が Fable のときは Opus… | モデルは、機構の審査（Engine の機構、またはそれに準じる複雑な Feature）では Fable、それ以外（ゲーム層の UI、Tool、走査など）では Opus とする。ギアは high。どちらにしたかと理由を報告に書く。Fable を用意できないとき、またはそのバッチの実装者が Fable のときは Opus で行う（D3） |
| `agents/navigator.md:73` | …「モデル／ギア」の形で書き、ユーザーの確認を得てから実行する。 | …「モデル／ギア」の形で事前宣言（または計画）に書く。確認は宣言（計画）の承認に含める（D2） |
| `agents/navigator.md:86-87` | この規則より前に承認された計画は…補い、ユーザーの確認を得る。 | 刪除（11-25 的過渡條款，對象已不存在） |
| `agents/navigator.md`「モデルを決める人」與 `agents/effort-gearbox.md`「ギアを決める人」 | 兩處各寫一遍「必ず指定、fork、定義の値、/tasks」 | 合成一段放 navigator，gearbox 留一句指過去（`harness-resident-trim`；只合併、不改意思） |
| `.claude/agents/pure-code-reviewer.md` | `model: fable`；本文「Opus when the code in scope was written by Fable」 | 刪 `model:` 行；本文改成「The launcher picks your model (agents/navigator.md)」 |
| `tests/common/mutation/README.md:3,53,57` | AGENTS §14.5／§14.2／§14.4 | 改指「改判定的檢證」（`navigator.md` 検証者，流程文件寫格式） |
| `tests/common/mutation/README.md:22` | 守衛とそのミュータントは、AGENTS §3「ガードを立てる時期」に従い、scenario test が通るまで立てない。 | 守衛は、書かれた契約を守るものだけを立てる（AGENTS §3）。scenario test が通るまで立てない。 |
| `tests/common/mutation/README.md:58` | 守衛の規則そのものを立てる、分ける、延ばす場合（AGENTS §3）。 | 不改（§3 存在） |
| `docs/checkup/README.md:13` | （AGENTS.md §11、§13） | 刪括號 |
| `docs/architecture/README.md:5`、`:64` | AGENTS.md and agents/ point here；AGENTS.md section 7 | `:5` 指路行加上後成立，改寫成實際的指向；`:64` 改 AGENTS §1-7 |
| `v2/README.md:6` | 先讀 HANDOFF.md（現況、使用者的決定、經過、下一步） | 依 D1 改成新的入口說明 |

## 4. 本卡的判定（使用者 12-17「你先自己判」）

| # | 問題 | 判定 | 理由 |
|---|---|---|---|
| D1 | HANDOFF 怎麼拆 | 舊內容整份改名封存（`handoff-2026-11-14_<封存日>.zh-Hant.md`，檔頭寫「封存」）；`HANDOFF.md` 留作入口，只放「現況」（覆寫，不追加）與封存日之後的新決定列；不遷移舊列；新決定推翻舊決定時在列裡寫舊 id（現在多數列已這樣寫）；合併紀錄不再進決定表，只在「現況」或 dev_log 記一行（四條件的數字在合併前核准頁）；「經過」「下一步」兩節拿掉 | 只拿掉東西：死節、合併列的重複（67 列、79 KB，資料已在核准頁）。不採 STATE＋index.csv：遷移要逐列判 1,232 列，狀態欄要有人持續維護，是加機制。舊列原封保留、id 仍可 grep |
| D2 | 依風險分級核准 | 不建三級制。合併維持常設授權；上段宣告的動工前核准、方向、推翻決定、Engine 公開介面照舊交使用者；計畫的模型／檔位不再另外確認，併進宣告的核准（`navigator.md:73`）。12-14「先跑第 9 步再定」以觀察版完成 | 規則對照：68 列開工／合併紀錄列全空白，使用者的糾正都在方向問題列；但使用者在 `1213-main-judged-order` 明說上段宣告要自己定。拿掉的是沒有帶來資訊的那道確認，不是加一套分級 |
| D3 | 純淨審查用 Fable 的範圍 | 寫進 navigator：機構級用 Fable，其他 Opus | 實務照記憶跑了一週以上；條文與實務不一致就是 C2 那類幽靈規則。Opus 版也抓到東西（`1213-tools-path-helpers-engine-io`） |
| D4 | AGENTS §3「定期的に」 | 不改 | 「定期」＝整棵樹的審查（12-14 那份），每批的審查是另一層，寫進流程文件 |
| D5 | 定期健檢 | 不恢復定期；搬到 master 後由 `harness-old-plans-archive` 掃一次斷參照並修 | 規則對照裡沒有健檢會抓到的錯造成的事故；斷參照在搬家時一次清 |
| D6 | xhigh-reviewer | navigator 的舉例改成 `pure-code-reviewer`；不搬進 repo | gyo2 沒用過（規則對照 0、v2 HANDOFF 0）；該不該存在→不需要 |
| D7 | 記憶裡的 GYO 流程規則 | 流程文件收下記憶裡屬「怎麼做」的條目（見第 5 節清單）；記憶怎麼改由使用者；判斷原則類（機制不保守、先查現況、先看別家……）不搬，那是 AGENTS §1、§2 的換句話說 | 規則對照 2.6：流程規則放記憶與壓縮摘要會漏；2.1：判斷原則都已在 AGENTS，加條文沒用 |
| D8 | 舊線封存 | 和搬 master 同時，把 23 份舊線的 `plans/` 目錄 `git mv` 到 `docs/archive/`，修現行文件指過去的連結 | grep 預設碰不到；不加「已結束」標記（加東西且照樣撈到） |
| D9 | 流程文件放哪 | `docs/architecture/target/v2/card-flow.zh-Hant.md`（搬 master 後的路徑以那時為準），不常駐；AGENTS 一行指路 | 只在開卡、合併時讀，不必每個 session 載入 |

## 5. 流程文件收什麼（`harness-process-doc`）

搬來，不新寫規則：
- 批次表 `:11-47`：每批的設計審查、開卡 brief 的固定項、後續的觸發與開卡（批次表留現況）。
- HANDOFF `-1210-merge-steps-followups-and-card-notice` 的合併步驟；`-1216-merge-when-done` 的「做完」四條件（第 3 條照 `-1217-mutation-principle`）。
- 停止條件與改判定的檢證五點：照 11-30 以來實際寫法（`navigator.md:25` 的五點；停止條件寫「什麼情況停、停了交誰」）。
- 記憶裡的流程條目（D7）：`pr-merge-method`、`ci-watch-interval`／`gh-watch-interval`、`draft-pr-l1-skip`、`close-loop-with-cards`、`archivable-means-card-done`、`check-running-before-sleep`、`probe-runs-need-timeout`、`subagent-no-polling`、`no-home-dir-evidence`、`time-box-and-decision-gate`、`card-title-format`、`dev-log-per-batch`、`linux-host-ssh-key` 的排隊規則、`build-tool-paths`、`mutation-rerun-scope`。搬完後列給使用者，記憶要不要刪由使用者。

## 6. 不做的事

- 不改寫歷史紀錄的 §14 引用。
- 不加 hooks、生命週期、`doc-owners.csv`、每 Module 的 CLAUDE.md、宣告範本、決定狀態欄。
- 不碰 `.github/workflows/`、分支設定、純代碼審查的缺陷與 C 類（搬 master 卡）。
- 不改 `~/.claude/` 與記憶檔。
- feature-lines 結構不動。

## 7. 敵對式檢查

（檢查後填：檢查者的設定、指出的問題、本卡的處置。）
