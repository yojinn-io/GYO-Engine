# harness 調整提案（`v8-arch-gyo2-harness`）

「任務卡」harness 調整，2026-12-17。上層：GYO2 重建主會話（架構師）。
狀態：**提案，等使用者核准**。核准前不改任何規則檔與流程文件；本頁以外的改動都還沒做。

## 0. 出處與讀法

- 輸入：使用者 12-14 的「GYO-Engine gyo2 Harness Engineering 審核與整改方案」（Claude Docs，HANDOFF `v8-arch-gyo2-1217-review-inputs` 登記；以下稱「檢查文檔」，基準 `87eb6df75`）。
- 本頁的現況以 `origin/gyo2` `909cf4b49`（2026-12-17）重查。`87eb6df75..909cf4b49` 有 210 個 commit，其中碰 `AGENTS.md`、`agents/`、`.claude/` 的是 0 個：12-14 之後 harness 核心檔沒變，變的是 HANDOFF 的現況與兩條決定（`-1216-merge-when-done`、`-1217-mutation-principle`）。
- 分類：**已處理**／**部分處理**／**仍成立**／**不成立**。「移交」＝屬「任務卡」gyo2 搬 master 準備（`local_cd4b692d`，持有 `.github/workflows/` 與純代碼審查的 A／B／C 三類）。
- 使用者給的兩條方向是判準：AGENTS 只放設計思想、流程與指路，不寫現況；結構或規則不對時先問「該不該存在」，優先拿掉，不加條文去補。所以本頁對檢查文檔的「新增機制」類建議（hooks、生命週期、索引檔、範本）逐條先問該不該存在，多數建議不做或延後。

## 1. 逐條對照

### 1.1 發現（C／H／M／Low）

| # | 檢查文檔的主張 | 現況證據（`909cf4b49`） | 判定 | 處理建議 |
|---|---|---|---|---|
| C1 | HANDOFF 讀不了、現況停在一個月前 | 現況 12-16 已重寫（`HANDOFF.md:6-35`，3.6 KB），但已過時：表上 #505、#500、#504、#512 標「開著」，實際 12-16～17 已合併（`:1265`、`:1267`、`:1268`、`:1271`）。檔案 1,943,491 位元組、1,448 行、決定表 1,232 列、最長一行 6,227 字。「經過」（`:1273-1441`）停在 11-15；「下一步」（`:1442-1448`）是 11-15 的內容，還寫「照 AGENTS §14.4」。決定表沒有狀態欄。`v2/README.md:6` 仍寫「先讀 HANDOFF.md」 | **部分處理**（現況有寫，根因仍成立） | 批次 `harness-handoff-split`；拆法見待決 D1 |
| C2 | 驗收規則刪了、流程還在跑（幽靈規則） | navigator／gearbox 的 §14 引用 11-30 已拿掉（#391）；「改判定的檢證」五點現在在 `navigator.md:25`（検証者）與批次表 `:34`；`-rule-effectiveness-log`（`HANDOFF:598`）定停止條件與五點「暫定照做、等整理再定」。仍斷的現行規則檔：`tests/common/mutation/README.md:3,22,53,57,58`（§14.x、§3「ガードを立てる時期」）、`docs/checkup/README.md:13`（§11、§13）、`docs/architecture/README.md:5`（「AGENTS.md and agents/ point here」，實際沒有）、`:64`（「AGENTS.md section 7」）；`effort-gearbox.md:28,39` 指「事前宣言の停止条件」，repo 裡沒有格式。「§14.4」全 repo 962 處，v2 資料夾 287 處（HANDOFF 71），其餘在 `plans/`、`object_fps_pvp/plans/`、dev_log。11-30 之後新增的 v2 文件只有 1 份還寫 §14（`render-pipeline-f-declaration`，12-02） | **部分處理** | 現行規則檔的斷參照在 `harness-dead-refs` 修；歷史紀錄（dev_log、舊宣告、舊 HANDOFF）是當時的紀錄，**不改寫**（不採檢查文檔「腳本改 164 處」）；停止條件與五點的去留等 `harness-rule-log-review` |
| H1 | 所有關卡一樣重，使用者成了中斷處理器 | 常設合併授權 `-1216-merge-when-done`（`HANDOFF:1257`）拿掉逐張的「合併」；每日決定列 12-10 52、12-13 33、12-16 25、12-17 6。`navigator.md:73`、`effort-gearbox.md:33` 仍要求「計畫的模型／檔位要使用者確認」；AGENTS §4 仍寫「ユーザーが『合併』と言ったときだけ」，沒寫常設授權 | **部分處理** | 分級（檢查文檔第 5 步）是放權，交使用者（待決 D2）；AGENTS §4 的文字與常設授權對齊，見 `harness-dead-refs` 的草稿 |
| H2 | 合併進 gyo2 後沒有自動 CI | `cross-platform.yml:8-9` push 只有 master；合併後主會話手動 dispatch（`-1216-merge-when-done` 合併步驟） | **仍成立**；**移交** | 搬 master 卡持有。搬到 master 後開發回到 master，push 觸發自然恢復 |
| H3 | 突變與 guard 是本地手工流程，證據不進紀錄 | Linux 主機有可重現的工具 `tests/common/mutation/container_run.py`（Docker，`plan`／`start`／`collect`／`classify`）；`-1217-mutation-principle` 把每 PR 縮到改動處；證據仍在主 checkout 的 `build/evidence/`（git 不追蹤，批次表 `:35`），合併前核准頁記數字與 run 名 | **部分處理** | 選取邏輯照新原則做進工具：`harness-mutation-select`。CI 跑突變不建議（成本；新原則下每 PR 的量已小）。證據位置不改：核准頁已記可查的摘要 |
| H4 | 驗收驗「符合宣告」，不驗品質屬性 | workflows 沒有 sanitizer、fuzz（`grep -i asan .github/workflows/*` 0 筆）；舊 audio 計畫有 `mutations-asan.json`／`-tsan.json`，gyo2 沒接上 | **仍成立**；**移交** | 屬 CI 與純代碼審查 A 類，搬 master 卡持有 |
| H5 | AGENTS §3「不加 guard」和實務相反 | 11 支 guard（`tests/common/*/…_guard.py`）。它們掃的是寫明的邊界契約（Kernel、OS、plugin 邊界、命名等），不是擋誤用；§3 的原意與 12-01 起的做法是「守衛只守寫明的契約」（批次表 `:21` 設計審查第 4 項「守衛是在守設計的本質，還是在擋誤用」）。K2／K3 把設計決定藏在 guard 裡，是純代碼審查 C 類的議題 | **不成立**（規則與實務沒有相反）；K2／K3 **移交** | harness 端不改 §3 的文字；K2／K3 由搬 master 卡交使用者定 |
| H6 | harness 一半在 repo 外 | `~/.claude/CLAUDE.md` 是全域、不專屬 GYO 的規則（語言、side chat），不算 GYO harness；AGENTS.md 會被載入（本 session 的 context 就有它）——檢查文檔的這兩點**不成立**。真正在 repo 外的是：(1) 使用者的記憶檔（約 130 條，其中不少是 GYO 流程規則：合併方法、`gh run watch` 間隔、Linux 主機規則、卡片標題、突變範圍……）；(2) `~/.claude/agents/xhigh-reviewer.md`（`navigator.md:27` 舉例）；(3) `~/Code/GitHome`（AGENTS §2-1） | **部分成立** | 記憶裡屬「流程規則」的條目，建議收進 repo 的流程文件（`harness-process-doc`）；記憶檔是使用者的，改不改由使用者（待決 D7）。xhigh-reviewer 見待決 D6。參考原始碼的位置是指路，留在 AGENTS |
| H7 | 純淨審查與「規格編號進程式」互相抵消 | 非測試原始碼裡 `X-n` 形式的編號 1,263 處、`DE`／`E` 錯誤碼 319 處、`DI-…` 221 處；測試 1,980 處 | **仍成立**；**移交** | 程式碼層面的處置屬純代碼審查 C 類（「規格編號寫進程式與錯誤碼」），搬 master 卡交使用者 |
| M1 | 常駐內容 82% 是模型與檔位 | 常駐：`AGENTS.md` 3,100＋`effort-gearbox.md` 5,502＋`navigator.md` 8,260＝16,862 位元組，和 12-14 相同；AGENTS 沒有一行指到「現況在哪」或「流程在哪」 | **仍成立** | 加兩行指路（`harness-process-doc`）；navigator／gearbox 的瘦身等 `harness-rule-log-review` 的證據（`harness-resident-trim`） |
| M2 | 冷庫污染 | 23 份已結束線的 HANDOFF（最後更新 10-04～11-14，`docs/architecture/plans/`、`docs/object_fps_pvp/plans/`、`docs/tools/plans/`）；dev_log 565 份（12 月 112 份）無索引；v2 資料夾 247 檔（宣告 127、合併前核准 40、研究 13） | **仍成立** | 舊線封存：`harness-old-plans-archive`，和搬 master 同一時間（待決 D8）。dev_log 不建索引（id 就是檔名與 grep 鍵） |
| M3 | 沒有「程式碼 → 權威文件」對照 | `docs/architecture/README.md` 最後更新 11-23（`20a44a2b0`）；v2 README 是散文清單 | **仍成立** | 不建議現在做（`doc-owners.csv`＋每 Module 的 CLAUDE.md 是新增要維護的檔）。`harness-rule-log-review` 若查到「不知道要守哪份 DI」造成的錯，再提 |
| M4 | 定期健檢停了 | `docs/checkup/` 最後 commit 11-13（架構 11-04、文件 11-12） | **仍成立** | 是否續做交使用者（待決 D5）；`docs/checkup/README.md` 的斷參照照修 |
| M5 | 純淨審查者的模型規則自相矛盾 | `.claude/agents/pure-code-reviewer.md:5` `model: fable`；同檔末段又說「The launcher picks your model」；`navigator.md:53-54` 實作者是 Fable 時用 Opus、`:107` 定義的 model 視為指定。12-09／12-16 的做法（記憶）：只有機制級別／複雜功能用 Fable，其他 Opus——navigator 沒寫 | **仍成立** | 拿掉定義裡的 `model:`（啟動時一律明寫，navigator 已要求）；navigator 是否寫進 12-16 的做法交使用者（待決 D3） |
| L1 | AGENTS §3「定期的に」與每批做的實務不符 | AGENTS `:46`；實務是每批的設計審查（批次表 `:11-25`）＋需要時的純淨審查 | **仍成立** | 文字改法交使用者（待決 D4） |
| L2 | ultracode 在 repo 裡沒有定義 | ultracode 是 Claude Code 本身的多 Agent 模式；`navigator.md:57-70` 已寫它的模型 | **不成立** | 不處理 |
| L3 | 決定的 id 沒被用成索引 | id 可 grep，但同主題會撈到不同日期互相矛盾的列 | **仍成立** | 併入 `harness-handoff-split` |

### 1.2 「缺失的機制」與「整改方案」各步

| 檢查文檔 | 判定 | 處理 |
|---|---|---|
| 第 0 步 STATE.md＋凍結 HANDOFF＋舊線封存 | 仍成立 | `harness-handoff-split`（D1）、`harness-old-plans-archive`（D8） |
| 第 1 步 agents/acceptance.md、穩定錨點、範本、§3 改寫、模型矛盾 | 部分處理 | 「完成的定義」其實存在，只是散在批次表〈開卡 brief 的固定項〉（`:27-39`）、HANDOFF `-1210-merge-steps-…` 與 `-1216-merge-when-done`。不新增 acceptance.md，改成**搬到一處**：`harness-process-doc`。錨點腳本不做（歷史紀錄不改寫）；範本等 `harness-rule-log-review`；§3 不改（H5）；模型矛盾在 `harness-dead-refs` |
| 第 2 步 hooks | 建議不做 | 新增機制；檢查文檔想防的「寫入封存檔、STATE 超量」目前沒有發生紀錄。`harness-rule-log-review` 若查到「規則存在但沒被照做」且是機械可判的，再提 |
| 第 3 步 CI 補洞（push gyo2、突變、sanitizer、斷參照檢查、錯誤訊息附修法、文件園丁） | 部分處理 | push gyo2、sanitizer、fuzz **移交**；突變的「只跑改到的」已由 `-1217-mutation-principle` 定、這張卡做進工具；斷參照檢查與文件園丁＝M4 健檢的形式，併 D5 |
| 第 4 步 決定登記改成有狀態（index.csv） | 仍成立 | D1 的選項 A；本卡建議選項 B（不遷移 1,232 列） |
| 第 5 步 依風險分級核准 | 部分處理（`-1216-merge-when-done` 等於等級 0／1 的合併部分） | 待決 D2。檢查文檔寫「12-14 已決定先跑第 9 步再定等級」，HANDOFF 沒有這條（主會話 12-17 已查），以檢查文檔為唯一出處，請使用者確認 |
| 第 6 步 程式碼 → 權威文件對照、依路徑載入、規格編號 lint | 延後／移交 | 對照與路徑載入見 M3；規格編號移交（H7） |
| 第 7 步 repo 外的 harness 釘進 repo | 部分成立 | 見 H6、D6、D7 |
| 第 8 步 生命週期當關卡選擇器 | 建議不做 | 又一層分類要維護；新突變原則已讓驗收量跟改動量走 |
| 第 9 步 每條規則 A/B 量效果 | 改做觀察版 | 11-30 的 `-rule-effectiveness-log` 已經在記：決定表 302 列帶「規則對照」（224 列有內容），原定「累積一兩週後整理」，到今天 17 天還沒整理。先整理這份既有資料（`harness-rule-log-review`），比重放 diff 的 A/B 便宜得多；整理不出結論的規則再考慮 A/B |

## 2. 批次

上段／下段照 `agents/navigator.md`「上段と下段」。本卡的規則文字批不觸及 DI、協議、資料形式、公開介面，但改的是全專案的流程與驗收關卡，「判斷できない」→ 一律當**上段**，不用小模型。檔位照 `agents/effort-gearbox.md`。審查者依記憶 `pure-review-fable-only-for-mechanism`：工具與文件用 Opus，不用 Fable（D3 定了之後照新條文）。

```
harness 調整
├─ harness-rule-log-review     Opus／high   ｜整理 302 列規則對照 → 規則效果表（先做）
├─ harness-dead-refs           Opus／medium ｜現行規則檔斷參照、pure-code-reviewer 的 model、AGENTS §3／§4 文字
├─ harness-mutation-select     Opus／high   ｜突變選取照新原則（改動行、新改、殺它的測試被改）
├─ harness-handoff-split       Opus／medium ｜HANDOFF 拆開（照 D1；落地時間和主會話約）
├─ harness-process-doc         Opus／medium ｜流程規則收到一處＋AGENTS 指路兩行（依 rule-log-review 刪減）
├─ harness-resident-trim       Opus／high   ｜navigator／gearbox 瘦身（依 rule-log-review；可不做）
└─ harness-old-plans-archive   Opus／medium ｜23 份舊線封存（和搬 master 同時；D8）
```

| 代號 | 上／下段與根據 | 實作者 | 審查者 | 檢證者 | 估時 | 生效時間與對進行中卡片的影響 |
|---|---|---|---|---|---|---|
| `harness-rule-log-review` | 上段（計畫的偵察：結果決定刪哪些規則；navigator 規定上段偵察不用小模型） | 本卡 Opus／high | — （產出是表，交使用者看） | — | 3～4 h | 只產出文件，不改規則，無影響 |
| `harness-dead-refs` | 上段（判斷不了） | 本卡 Opus／medium | 主會話讀 diff（文字批） | — | 1.5 h | 合併即生效；只修指向與一致性，不改任何卡的判定 |
| `harness-mutation-select` | 上段（改驗收關卡的選取） | 本卡 Opus／high | 純淨 Code Review **Opus／high**（工具，非機制級別；記憶 12-09 試行規則） | Opus／high：拿已合併的 #510、#505、#521 重放，比舊選取與新選取（改判定的檢證：舊 `changed-files` 選到、新的不選的，逐類說明是否仍被別的判定守住） | 6～8 h | 合併後新開始的突變跑用新選取；已排好 plan 的卡照原 plan 跑完。`changed-files` 保留給搬 master 前的健檢（搬 master 卡用） |
| `harness-handoff-split` | 上段（判斷不了；改所有 session 的起點） | 本卡 Opus／medium（`git mv` 部分 low） | 主會話（它是 HANDOFF 的寫入者） | — | 2～3 h | **只在和主會話約好的時段落地**：主會話暫停寫 HANDOFF → 本卡跟上 gyo2、做切分、推 → 主會話立刻合併 → 之後的寫入進新檔。建議時段：本週收尾卡全部合併後、搬 master 之前。卡片照 id grep 決定，不受影響 |
| `harness-process-doc` | 上段（判斷不了） | 本卡 Opus／medium | 主會話 | — | 3～4 h | 合併後新開的卡用；已開的卡照它的 brief 與已核准宣告，不重寫。批次表的流程節搬走也要和主會話約時段（同上） |
| `harness-resident-trim` | 上段（改常駐規則） | 本卡 Opus／high | 主會話 | — | 2～3 h | 合併即生效；只刪條文，不加 |
| `harness-old-plans-archive` | 上段（判斷不了） | 本卡 Opus／medium | 主會話 | — | 1.5～2 h | 和搬 master 同一時間；搬 master 卡協調 |

先後：`rule-log-review` 先做（它決定 `process-doc`、`resident-trim` 刪什麼）；`dead-refs`、`mutation-select` 不依賴它，可以同時做；`handoff-split`、`process-doc`、`old-plans-archive` 依約好的時段落地。全部在同一張 PR（指向 gyo2），分 commit；`handoff-split` 與 `old-plans-archive` 若時段晚於其他批，拆第二張 PR。

### 2.1 `harness-mutation-select` 的做法（給核准用）

現在：`container_run.py:89` 的 `select()`，`changed-files` 取「檔案在 diff 裡」或「本批新加或改過」的突變——以檔案為單位，所以 #510 只在 `World.cpp` 加一行就選進 381 條 Kernel 突變（`-1217-mutation-principle`）。

改成新的 scope `change`（設為預設），取三種的聯集：
1. **改動行上的**：在 head 的 `file` 找到 `find` 的行範圍，和 `git diff -U0 base head -- file` 的 head 側改動行相交；只刪不加的 hunk 視為碰到刪除點的上下兩行。
2. **本批新加或改過的**：沿用現在的 `before.get(id) != m`。
3. **殺它的測試本批被改過的**：
   - 有 `cases` 的：從 diff 的測試檔找出被改行所在的 doctest 案例（`TEST_CASE`、`TEST_CASE_FIXTURE`、`SCENARIO` 的名字）；改在案例外（檔案層的 helper、fixture）就當成該檔所有案例都改了（多選比漏選安全）。案例名符合突變 `cases` 的任一個 glob 即選。
   - 沒有 `cases`、只有 `target` 的：`target` 的原始檔（從 `add_executable(target …)` 所在的 CMakeLists 讀）有改就選。
   - 有 `command` 的：`command` 裡指到的 repo 路徑（含 `-s 目錄`＋`-p 樣式`）有改就選。
- 「只跑自己這一層」不另外寫規則：上面三種都從這次的 diff 出發，沒動的層自然選不到。
- 選取函式抽成一個模組，`container_run.py plan` 與本機 `run_mutations.py` 共用（本機加 `--changed-since BASE`，印出選到的 id 與理由），不再由卡片手選。
- `changed-files`、`catalogs`、`all` 保留（健檢用）。
- 測試：`test_container_run.py` 補三種的單元測試（各一個選到、一個不該選到）；重放 #510、#505、#521 對照數量。

## 3. `harness-dead-refs` 的文字草稿（改規則文字前先給使用者看）

AGENTS 與 agents 的改動只在下列幾行；§1 不動。

| 檔案 | 現在 | 改成 |
|---|---|---|
| `AGENTS.md:46`（§3） | 定期的に、純粋な Code Review（…）を行う。 | 待決 D4 |
| `AGENTS.md`（§4 第 1 項） | 変更は PR で出す。ユーザーが「合併」と言ったときだけ合併する。rebase と force push はしない。 | 変更は PR で出す。合併はユーザーの許可（その都度の「合併」、または常設の許可）があるときだけ行う。rebase と force push はしない。（常設授權的內容不寫進 AGENTS，那是現況；寫在流程文件） |
| `AGENTS.md`（§4 新增指路兩行，`harness-process-doc` 合併時加） | — | 現況は `docs/architecture/target/v2/HANDOFF.md` の「現況」にある。作業の流れ（宣告、承認、合併、ミューテーションテスト）は `<流程文件>` にある。 |
| `agents/navigator.md:27` | `~/.claude/agents/xhigh-reviewer.md` のように定義にモデルがない Agent は… | 待決 D6（拿掉舉例，或把定義搬進 `.claude/agents/`） |
| `agents/navigator.md:53-54` | モデルは Fable、ギアは high…実装者が Fable のときは Opus | 待決 D3 |
| `.claude/agents/pure-code-reviewer.md:5` | `model: fable` | 刪掉這行（啟動時一律明寫 model，`navigator.md:107` 已要求明寫） |
| `tests/common/mutation/README.md:3,22,53,57,58` | AGENTS §14.5／§14.2／§14.4、§3「ガードを立てる時期」 | §14.x 改指「改判定的檢證」（`navigator.md` 検証者）；§3「ガードを立てる時期」這節不存在，`:22` 第 5 項整項是否留下，依 H5 的讀法（守衛守寫明的契約）改寫或刪 |
| `docs/checkup/README.md:13` | （AGENTS.md §11、§13） | 改指 AGENTS §2-6（覆す決定は先に尋ねる）或刪掉括號；依 D5 |
| `docs/architecture/README.md:5`、`:64` | AGENTS.md and agents/ point here；AGENTS.md section 7 | `:5` 改成實際的指向（`harness-process-doc` 的指路行加上後成立）；`:64` 改 AGENTS §1-7 |

## 4. 等使用者定的事

| # | 問題 | 選項 | 建議與理由 |
|---|---|---|---|
| D1 | HANDOFF 怎麼拆 | **A**（檢查文檔）：凍結舊檔＋新 `STATE.md`（上限 4 KB）＋`decisions/index.csv`（有效／被取代／結案），只遷移有效的決定。**B**：舊內容整份改名封存（`handoff-2026-11-14_2026-12-xx.zh-Hant.md`，檔頭寫「封存」）；`HANDOFF.md` 留作入口，只放「現況」（覆寫）與之後的新決定列；不遷移舊列；新決定推翻舊決定時在列裡寫舊 id（現在多數列已這樣寫）；合併紀錄不再寫進決定表，只在「經過」記一行（四條件的數字在合併前核准頁）；「經過」「下一步」兩節 11-15 起已死，拿掉。**C**：只拿掉兩個死節、把現況搬到另一檔，不凍結 | **B**。A 的遷移要逐列判 1,232 列的有效性，成本高且判錯會汙染；狀態欄要有人持續維護，是加機制。B 只拿掉東西：死節、合併列的重複（合併列 67 列、79 KB，資料已在核准頁），舊列原封保留、id 仍可 grep |
| D2 | 依風險分級核准（第 5 步）怎麼走；「12-14 先跑第 9 步再定等級」這個決定還算不算 | 1：照 12-14，先拿 `harness-rule-log-review` 的結果（觀察版的第 9 步）再定等級邊界。2：現在就定。3：不分級，維持現狀（常設合併授權＋逐件） | **1**。規則對照的資料已經有 17 天，整理完再定，邊界有證據；也確認一下 12-14 那個決定（HANDOFF 沒列） |
| D3 | 純淨審查用 Fable 的範圍寫不寫進 navigator | A：把 12-09／12-16 的做法（只有機制級別／複雜功能用 Fable，其他 Opus）寫進 `navigator.md:53-54`。B：維持現在條文（Fable），記憶繼續當試行 | **A**。實務已照記憶跑兩週，條文和實務不一致正是 C2 那類幽靈規則 |
| D4 | AGENTS §3「定期的に純粋な Code Review」 | A：改成實務（「每批合併前做設計審查；機制級別的批再加純淨審查」）。B：保留「定期」，並恢復定期健檢（併 D5）。C：刪掉這一項（每批設計審查已寫在流程文件） | **A** 或 **C**，請使用者選；傾向 C（AGENTS 只放思想，審查的時機是流程，進流程文件） |
| D5 | `docs/checkup/` 的定期健檢續不續 | A：搬 master 後跑一次文件健檢（抓斷參照），之後定期。B：退役，改由每批設計審查與合併步驟順手修。C：退役，加一支斷參照檢查進 CI（移交搬 master 卡） | 傾向 **A 的「搬 master 後一次」**，定期與否看那次抓到多少 |
| D6 | `xhigh-reviewer` | A：搬進 `.claude/agents/`（跟著 repo 走）。B：拿掉 `navigator.md:27` 的舉例（gyo2 的 HANDOFF 從沒用過它；記憶：xhigh 只在調查時用） | **B**（該不該存在：沒在用） |
| D7 | 記憶裡的 GYO 流程規則 | A：`harness-process-doc` 把屬「流程規則」的條目收進 repo 的流程文件，記憶留使用者偏好；記憶檔怎麼改由使用者（本卡只列清單，不碰記憶）。B：維持在記憶 | **A**。換機器、雲端 session 讀不到記憶 |
| D8 | 舊線（23 份 HANDOFF 與其 `plans/`）封存 | A：和搬 master 同時 `git mv` 到 `docs/archive/`，修現行文件指過去的連結。B：不搬，各舊 HANDOFF 檔頭加「已結束」一行。C：不動 | **A**，時間由搬 master 卡定；B 是加東西且 grep 照樣撈到 |
| D9 | 流程文件放哪 | A：`docs/architecture/target/v2/card-flow.zh-Hant.md`（和 HANDOFF 同處，中文）。B：`agents/` 下（常駐載入，會加大常駐量） | **A**。只在開卡、合併時讀，不必常駐；AGENTS 只留一行指路 |

## 5. 不做的事（與理由）

- 不改寫歷史紀錄裡的 §14 引用（dev_log、舊宣告、舊 HANDOFF 是當時的紀錄）。
- 不加 hooks、生命週期階段、`doc-owners.csv`、每 Module 的 CLAUDE.md、宣告範本——都是新增要維護的東西；`harness-rule-log-review` 查到具體的錯再個別提。
- 不碰 `.github/workflows/`、分支設定、純代碼審查的缺陷與 C 類衝突（搬 master 卡）。
- 不改 `~/.claude/` 與記憶檔；D7 只交清單。
- feature-lines（46 KB）結構不動：大小與分工都沒有問題被指出。
