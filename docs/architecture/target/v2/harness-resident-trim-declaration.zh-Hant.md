<!-- batch: v8-arch-gyo2-harness-resident-trim -->
# 事前宣告：常駐規則的修剪（`harness-resident-trim`，2026-12-20）

批次代號：`v8-arch-gyo2-harness-resident-trim`。規格：`harness-adjustment-proposal.zh-Hant.md`（以下稱「方案」）第 2 節表 `harness-resident-trim` 列、第 3 節表最後一欄標 `resident-trim` 的各列、第 4 節 D2、第 6 節 U5、10.9「cache 的上限」。
**核准**（主會話 12-20）：照宣告做；Q1 選 A（`:35` 改成「調査が必要な部分だけ」，對齊使用者 11-19 的原話，不算改意思）；T7 照寫（C4 的方向已在 to-master 宣告 7.1 第 12 項定案，句子由主會話先給使用者看過）。
基準：origin/master `d7c0a3238`（#545 合併後）。**依賴 #548**（push 關卡的重導向修正，未合併）：兩者都改 `build/ci/local/local_check.py`，但段落不同（#548 改 push 的判讀，本批改文件段）；動工時先 `merge origin/master`，#548 若還沒合併，就等它合併後再改 `local_check.py`，避免兩個規則類 PR 在同一檔上衝突。

## 1. 開卡 brief 的固定項

| 項 | 內容 |
|---|---|
| 身分與回報 | 任務卡「harness 調整」（本卡）；回報主會話 `local_cb825af5-cff5-45d9-9c01-e92ad7a9e912`。卡片正體中文；`AGENTS.md`、`agents/` 用日語，其他文件照原語言；commit／PR 日語 |
| 合併與分支 | **規則類 PR**（動 `AGENTS.md`、`agents/`、`build/ci/local/`、`tests/common/ci/`）。常設授權不適用，等使用者說「合併」。問「合併」之前固定跑一次敵對式檢查（Opus／high，只給 diff 與方案第 3 節的表）。改 `AGENTS.md` 與 `agents/` 的句子，動工前先給使用者看（第 4 節）。分支從最新的 origin/master 開，PR base master；不 rebase、不 force push |
| 模型／檔位 | 實作 Opus／medium（規則文字只合併、刪除，方案第 2 節）；文件段上限的程式修正 Opus／high（改判定，見第 3 節）；審查者＝主會話讀 diff；敵對式檢查 Opus／high |
| 時間盒 | **不填**（實作批，靠停止條件） |
| 估時 | 3 h（方案 1.5 h＋第 3 節的上限修正 1.5 h）；超過 4.5 h 停下回報 |
| 停止條件 | (1) 合併兩處時發現意思不同、要選一邊 → 停，交使用者（方案第 2 節）；(2) 刪過渡條款前查到仍有卡在用它 → 那一條不刪，交主會話；(3) 要動 AGENTS §1、或推翻使用者決定 → 停，問使用者；(4) 修剪後 AGENTS 本身超過 60 行 → 停，不靠縮短字句擠進去（10.9） |
| 驗證 | dev_log 同一變更；`tests/common/ci` 全過；L1 三平台（改了 `build/ci/local/` 與測試，`ci_scope` 不會判成只改文件） |
| 突變 | 第 3 節的上限修正加條款突變 2 條（`harness_hooks_mutations.json`）；規則文字的改動沒有程式行，不跑 |
| 〈後續小事〉裡等這張卡的列 | 搜 `resident-trim`、`常駐`：無 |
| 不碰 | 方案第 3 節標 `process-doc`、`handoff-split` 的列；`.github/workflows/`；歷史紀錄；`~/.claude/` 與記憶檔 |

## 2. 規則文字的改動（方案第 3 節標 `resident-trim` 的列）

行號以 `d7c0a3238` 為準（方案寫的是 `dead-refs` 之前的行號，已重新對過）。

| # | 檔案 | 原文 → 新文 | 依據 |
|---|---|---|---|
| T1 | `agents/navigator.md:75` | 「…『モデル／ギア』の形で書き、ユーザーの確認を得てから実行する。」→「…『モデル／ギア』の形で事前宣言（または計画）に書き、宣言（計画）の承認で確認を得る。」 | 方案第 3 節；D2 |
| T2 | `agents/effort-gearbox.md:33` | 「…計画がユーザーに確認されてから実行する。」→「…計画（事前宣言）の承認を得てから実行する。」 | 同上 |
| T3 | `agents/effort-gearbox.md:11` | 「xhigh（5 速）：局所的にだけ使う。タイミング、プロトコル、決定性など、気づかないうちに誤りやすいロジック。」→「xhigh（5 速）：調査が必要なときにだけ使う。」 | 方案第 3 節（主會話 12-19 F4）；使用者 11-19「xhigh 只在需要調查時用」 |
| T4 | `agents/effort-gearbox.md:17` | 「検査の対象がタイミング、決定性、…の敵対的検査者の起点は xhigh とする。」整行刪除（`:16` 已寫起点はすべて high） | 方案第 3 節 |
| T5 | `agents/navigator.md:88-89` | 「この規則より前に承認された計画は…ユーザーの確認を得る。」刪除（11-25 的過渡條款）。動工時先查 HANDOFF 現況的開著的卡，有 11-25 前核准、還沒做完的 → 停止條件 (2) | 方案第 3 節 |
| T6 | `agents/navigator.md`〈モデルを決める人〉與 `agents/effort-gearbox.md`〈ギアを決める人〉 | 兩處重複的「必ず指定する、fork など指定できない起動方式、定義の値、/tasks」合成一段放 navigator；gearbox 留「主会話のギアと ultracode の切り替えはユーザーだけが決める」與一句指向 navigator〈モデルを決める人〉。只合併，不改意思 | 方案第 3 節 |
| T7（條件式） | `AGENTS.md` §2 第 7 項句末 | 加一句：「コメントは、まず理由を書く。仕様の条番号は、説明の後に索引として付ける。」 | 方案第 6 節 U5；`gyo2-to-master-declaration.zh-Hant.md` 第 7.1 節第 12 項「註解的新規則交 harness 卡」（C4 的方向已定） |

**T3 帶出的矛盾（待決 Q1，交主會話；若判為改意思則交使用者）**：方案只列了 `:11` 與 `:17`，但同一份檔的〈ギアの切り替えの原則〉第 3 項（`:35`）寫「リスクのある部分だけ xhigh に上げ、終わったら下げる」。T3 之後，`:11` 說「只在需要調查時」，`:35` 說「有風險的部分」，兩處意思不同。
- A（建議）：`:35` 改成「調査が必要な部分だけ xhigh に上げ、終わったら下げる。」理由：使用者 11-19 的原話就是這個判準；不改的話 T3 只改了一半，會留下一條和它矛盾的舊條文（C2 那類幽靈規則）。
- B：`:35` 不改，等 `:11` 與 `:35` 的矛盾由使用者另定。
- `:32`「まず ultracode か xhigh で計画し」不改：大而曖昧的要求先計畫，本身就是調查。**12-21 推翻**：主會話依 12-19 方針判「計畫不是調查」，改成「まず ultracode で計画し（使わないときは high）」，見 `harness-process-doc-declaration.zh-Hant.md` 第 8 節（修訂 3）與 HANDOFF `-1221-gearbox-plan-gear`。

## 3. 文件段的上限照 10.9 改回兩條（改判定）

**事實**：#545 的文件段只有一條「AGENTS 連同 @ 匯入的檔 ≤60 行」（`local_check.json` 的 `resident_lines`；`local_check.py` 的 `resident_lines()` 把匯入的檔算進去）。方案 10.9 寫的是兩條：AGENTS 本身 ≤60 行；連同匯入的檔，總位元組 ≤ 本批做完後的實測值 × 1.1。現在 AGENTS 53 行＋`effort-gearbox.md` 58 行＋`navigator.md` 112 行＝223 行，`d7c0a3238` 上跑文件段，每個 tree 都報「223 lines > 60」。`documents.blocking` 是 false，所以沒有擋任何東西，但這一條在三批都合併、改成擋之前一定要修，否則會擋住所有卡。這是 #545 實作時把兩條併成一條，宣告也照錯的寫（`harness-hooks-declaration.zh-Hant.md:49`）。

**改法**：
- `local_check.json`：`resident_lines: 60` 留著，意思改成只算 `AGENTS.md` 本身；新加 `resident_bytes`，值＝本批做完後 `AGENTS.md` 加上它 @ 匯入的檔的總位元組 × 1.1（無條件進位到整數），寫死。
- `local_check.py`：拆成 `resident_lines`（只算 AGENTS）與 `resident_bytes`（連同匯入），各自報出超過的那一條。
- `harness-hooks-declaration.zh-Hant.md:49` 照實改，標「12-20 `resident-trim` 修正」；機制台帳的文件段那一列一起改。

**改判定的檢證**（五點）：
1. 守的性質：常駐內容（每個會話都載入的部分）不無限長大。
2. 放寬的面：AGENTS 匯入的兩份檔不再算進 60 行。
3. 收緊的面：新加總位元組的上限；匯入的檔長大超過 10% 就報出。
4. 放寬的性質由誰繼續守：總位元組的上限守住「匯入的檔不長大」；AGENTS 本身仍是 60 行。
5. 證據：在 `d7c0a3238` 與本批 head 各跑一次文件段，貼兩邊的 findings；反例兩個（AGENTS 寫到 61 行、匯入的檔加到超過上限）各自要報出。

**條款突變**（加進 `tests/common/ci/harness_hooks_mutations.json`）：`documents-resident-counts-imports`（行數又把匯入的檔算進去 → 只有 AGENTS 53 行的 fixture 要通過）、`documents-bytes-unchecked`（不比位元組 → 匯入的檔超過上限的 fixture 要報出）。

## 4. 動工前給使用者看的東西

`AGENTS.md` 與 `agents/` 的改動（T1～T7，Q1 定了之後含 `:35`）的實際句子，以 diff 的形式。AGENTS 只有 T7 一句，不動 §1。

## 5. 完成條件

- T1～T6（與 Q1 的結果）照第 2 節改完；T7 照使用者看過的句子。
- 第 3 節的改判定的檢證五點附證據；條款突變全 killed。
- 本批 head 上跑文件段，`resident_lines`、`resident_bytes` 兩條都不報。
- `resident_bytes` 的值寫進 `local_check.json` 與機制台帳。
- dev_log `docs/dev_logs/2026_12_xx_gyo2_harness_resident_trim.zh-Hant.md`，第一行是批次標記。

## 6. 第 3 節的結果（12-20）

- `resident_bytes`＝18655：本批做完後（含第 7 節的規則文字修正）`AGENTS.md`（54 行、3423 bytes）＋`agents/effort-gearbox.md`（3845）＋`agents/navigator.md`（9691）＝16959 bytes，× 1.1＝18654.9，進位。第一次實作時量的是 16752（→ 18428），第 7 節的修正讓 navigator 變長，重量後改。
- 五點的第 5 點（證據）：
  - `d7c0a3238` 上用當時的程式：「AGENTS.md with its imports: 223 lines > 60」（#549 的本機檢查紀錄 `806ca02d6` 也是這一條）。
  - 新程式：`d7c0a3238` 是 53 行、17507 bytes，本批 head 是 54 行、16959 bytes，兩邊都不報。
  - 反例兩個寫成測試（`test_local_check.py` 的 `ResidentTests`）：AGENTS 61 行報「61 lines > 60」；匯入的檔超過上限 1 byte 時報出位元組那一條，等於上限時不報。AGENTS 53 行＋匯入 200 行不報行數（舊判定會報）。
- 條款突變 `documents-resident-counts-imports`、`documents-bytes-unchecked` killed；`harness_hooks_mutations.json` 全部 21/21 killed。
- T5 的停止條件 (2)：12-20 動工時開著的 PR 是 #518（12-13 建）、#429（12-04 建）、#549、#550，都晚於這條過渡條款適用的時點，沒有卡在用它，照刪。條款的文字 `git blame` 是 2026-11-01（`a025af18d`）；第 2 節寫的「11-25」以 blame 為準。

## 7. 敵對式檢查（12-20，Opus／high）

blocker 0、should 4、note 6。

- 規則文字（主會話核可：都是把合併時放寬或縮窄的範圍找回原意，或去掉重複，不算新規則）：
  1. navigator〈モデルを決める人〉檔位的豁免改成「ユーザーが承認した計画（事前宣言）の指定」。T1 之後宣告可能由主會話核准，原文「改めて」的前提是使用者已確認過。
  2. 「起動前にモデル、ギア…を主会話に示す」拉回不限範圍的一項（原本 gearbox 的獨立項適用於所有子 Agent）。
  3. 「定義に model や effort を持つ Agent」改成分軸寫（`pure-code-reviewer` 只有 effort）。
  4. gearbox〈ギアを決める人〉的「主会話のギア」去掉，指向 navigator（兩處同義）。
- 文件段：匯入改成照 Claude Code 的讀法遞迴展開（行中的 `@` 也算、code 裡的不算、路徑相對於匯入它的檔、最多 5 層、每個檔只算一次），用原始 bytes 計數，找不到的匯入檔報出；補行數等於上限不報的測試；條款突變加 `documents-imports-one-level`。沒有巢狀匯入，數字不受影響；規則文字修正後重量是 54 行、16959 bytes，上限改成 18655（第 6 節）。
- 不在本批：`docs/checkup/documentation/README.md:16` 指向舊節名（主會話已轉圖書管理員）；repo 外 `~/.claude/agents/xhigh-reviewer.md` 的描述和 T3 矛盾（主會話問使用者）。

