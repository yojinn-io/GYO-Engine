# GYO2（`v8-arch-rebuild`）：交接

GYO2 線的入口：現況（停下時覆寫）與 2026-12-21 以後使用者的決定。2026-11-14～2026-12-21 的現況、決定、經過、下一步封存在 [handoff-2026-11-14_2026-12-21.zh-Hant.md](handoff-2026-11-14_2026-12-21.zh-Hant.md)（不再追加）；2026-11-14 以前 Kernel 研究線的記錄在 [plans/kernel/HANDOFF.md](../../plans/kernel/HANDOFF.md)。
找某個決定 id：`git grep -n -- '<id>' docs/architecture/target/v2/`（兩份都搜得到）。
合併列只寫一行：merge commit、核准頁連結、四條件的結論、規則對照（寫法見流程文件 [card-flow.zh-Hant.md](card-flow.zh-Hant.md) 第 5.3 節；開卡、合併的流程都在那份）。之後的經過寫在 dev_log 與合併列，不再寫進這份。

## 現況

（2026-12-21 主會話更新；master `151d772ba`）

- **方針**：harness 調整進行中（方案 #528 第 10.5 節的順序）。新功能延到 harness 之後：#518、尋路、任務白板、Boss、寶箱、解謎、場景編輯器、設定頁重整＋開發者模式、#429 門研究。12-16 列的卡在搬 master（#539）前都已合併；那時的現況在封存檔。
- **harness 已合併**：#545 hooks、#546 dead-refs、#548 push 關卡重導向、#549 process-doc（流程文件 `card-flow.zh-Hant.md`、`tools/merge_step.py`、文件段改成擋）、#550 resident-trim、#551 handoff-split、#555 P4 `pr_timing`（含 P8 重估）、#556 mutation-cost（按檔分段、共用 ccache volume `gyo-ccache`、編譯失敗樣本改成 CTest、`builds.json`；tsan 清單只在 Mac 跑，Mac 補跑 5/5 killed）、#559 cold-store（`tools/cold_store.py`、`tools/cold_lookup.py`、索引 `docs/cold-index.tsv`；冷庫＝git 歷史＋索引）、#558 mutation-ledger（逐次台帳 `build/evidence/mutation-history/`、`ledger.py` 的 classify／unclassified／snapshot／miss-rate、第一份快照 `tests/common/mutation/history/` 5967 條；快照只收合規紀錄，238 條沒有有效紀錄、選取退回 glob；合併後主會話在 master 上重算，兩個檔逐位元組相同；機制台帳已補列）。里程碑 13/23（`merge_step.py milestone`）。
- **harness 進行中**：mutation-select（任務卡 `local_941059d2`，12-21 開卡，12-21 動工前核准（`-1221-mutation-select-approved`）、實作中；Opus／high，P8 重估 14～20 h；brief 帶了 #558 dev_log〈交給 mutation-select〉的清單與〈後續小事〉:162、:174、:176、:180、:196、:210、:219、:231、:446）。
- **冷庫的一次性搬家**：**已完成**（使用者 12-21 定在 ledger 合併後，`-1221-cold-migration-after-ledger`）。名單是圖書管理員定案（移 950、留 312；主 checkout `build/evidence/v8-docs-cold-migration/migration-final.tsv`）。第 1 步 #567 標記 949 件（1 件原本已有同一個標記）；第 2 步 #568 `tools/cold_store.py move` 一次搬 950 件、712 個代號，索引 `docs/cold-index.tsv`（`commit` 欄都是 `2aba71e9f`）；#569 圖書管理員改 `docs/architecture/README.md` 那行。查舊文件用 `tools/cold_lookup.py <代號或原路徑>`。
- **記憶整理**（12-21 使用者核准）已完成：衝突 10 處已改；73 條搬進 `memory/_archive/`（已併進 repo 或過時）、6 組重複已合併；索引 35 KB → 13.7 KB（台帳上限 15 KB）。架構健檢會話的記憶檔（約 72 KB、大半過時）：使用者 12-21 指示由那個會話下次開工時自己整理，提示寫在它的記憶檔開頭。
- **等回報**：mutation-select 的實作；Linux 端到端時段到時由卡片申請。
- **開著的 PR**：#518、#429 延後。
- **其他已合併**：#561 Windows CRT 複製的競爭條件（同一產品的多個 target 平行寫同一個執行時檔；`GyoRuntimeDeployment.cmake` 的 CRT、`--native`、`--runtime` 三處加順序，測試 `cmake.RuntimeDeployment`）。起因：#556 合併後的 push run 50717992076 Windows 偶發失敗；同 run 的 macOS 失敗是 runner 連不上 codeload.github.com。 #563、#564、#565：標號格式（決定 `-1221-label-format`，本文在 `card-flow.zh-Hant.md` 第 2 節）。 #570：常駐文件的漢字標號換成固定格式。
- **push 關卡**：只提示、不擋（`gate.blocking=false`）。Linux 段有 ccache 後熱建置 283 s（冷建置 1844 s 只在快取清空時）；Mac 新工作樹首次建置還沒量，改擋與否見批次表〈後續小事〉「Mac 的 ccache base_dir」。文件段已改成會擋（記成不通過）。
- **Linux 主機**：空；只留常駐的 `gyo-ccache`。12-21 刪了已合併的 4 個分支的本機檢查 volume（各約 17.6 GB）；這些是本機檢查的快取，磁碟不夠時本來就會刪最久沒用的（`local_check.py` 的 `make_room`），合併後主會話可順手刪。主會話排程。
- **合併**：照 `card-flow.zh-Hant.md` 第 5 節（第 1 步：rule-class＋文件段 0 條）；規則類每次等使用者「合併」；合併後主會話工作樹與主 checkout 都跟上 origin/master。卡片工作樹裡的證據，合併前由主會話複製到主 checkout（`-1221-evidence-copy-before-merge`）。
- **等使用者的**：目前沒有。

## 決定（使用者）

| 代號 | 內容 |
|---|---|
| `v8-arch-gyo2-1220-handoff-split` | **HANDOFF 拆開**（2026-12-20 主會話核准宣告 `harness-handoff-split-declaration.zh-Hant.md`，方案 D1；2026-12-21 做）。舊的 `HANDOFF.md` 原樣封存成 `handoff-2026-11-14_2026-12-21.zh-Hant.md`（第一行 `<!-- spec -->`，留在熱庫，不進冷庫：10.9 決定列不進冷庫）；這份只留現況與之後的決定，「經過」「下一步」拿掉。決定 id 不改寫，用 `git grep` 找。 |
| `v8-arch-gyo2-1220-guards-expect-review` | **帶 guards 的突變：刪除算規則類，改 expect／find 交主會話核對**（2026-12-20，主會話定；收窄方案第 5 節 should 4，那條是主會話 12-20 定的，不是使用者的決定）。起因：harness 卡用 `tools/merge_step.py` 實跑 #539 之後的 5 個 PR，原本「`expect` 改了就當作放寬」讓 #541（跟著程式改 `expect`）也成了規則類；產品 PR 改程式時跟著改 `expect` 是常態，照舊寫法常設授權幾乎失效，不是使用者定常設授權的意思（使用者的原則：會降低驗證強度的才算）。**做法**：刪掉帶 `guards` 的條目或拿掉它的 `guards` → 規則類；改 `expect` 或 `find` → 列進「主會話核對清單」，不影響結束碼；主會話合併前逐條判收緊／跟著程式改寫／放寬，記在核准頁，放寬的那個 PR 改算規則類。實測：#540 規則類（刪 3 條）、#541 不是（核對 1 條）。出處：流程文件 `card-flow.zh-Hant.md` 第 5.1 節；`harness-process-doc` |
| `v8-arch-gyo2-1221-gearbox-plan-gear` | **計畫用 ultracode，不用時 high**（2026-12-21 主會話，依 12-19 方針；風紀委員核對 #550 時指出；使用者在主會話看過原文與新文字）：`agents/effort-gearbox.md`〈ギアの切り替えの原則〉第 1 項「まず ultracode か xhigh で計画し」→「まず ultracode で計画し（使わないときは high）」，和 :11「xhigh は調査が必要なときにだけ使う」一致；推翻 `harness-resident-trim-declaration.zh-Hant.md:40`「計畫本身就是調查」的判斷；隨 #549（`harness-process-doc` 宣告修訂 3）。 |
| `v8-arch-gyo2-1221-evidence-copy-before-merge` | **卡片的證據：維持「放主 checkout 的 `build/evidence/`」，合併前由主會話複製**（2026-12-21 使用者，原話「維持原規則，合併前由你把證據複製到主 checkout」）。起因：cold-store 卡（隔離的 worktree）寫主 checkout 的 `build/evidence/` 被 hook 擋下（「不寫其他 worktree 的檔」）；卡片照「被擋下就停」回報。做法：卡片把證據放自己工作樹的 `build/evidence/<批次代號>/`（`build/` 被 `.gitignore` 忽略），dev_log 與核准頁照舊寫主 checkout 的路徑；主會話在合併步驟前整個目錄複製過去、逐檔比對。比過的選項：B 改放各卡工作樹（卡片工作樹清掉就消失）、C repo 外另訂共用目錄（要改規則、要確認 hook）。主會話不替被擋的卡寫檔，除非使用者同意（不繞過 hook）。首例 #559。 |
| `v8-arch-gyo2-1221-cold-migration-after-ledger` | **冷庫的一次性搬家等 mutation-ledger 合併後再做**（2026-12-21 使用者，原話「等 ledger 合併後再搬家」）。比過的選項：現在做（近千份文件，ledger 卡合併前要 merge master，但不衝突）。名單：圖書管理員定案，主 checkout `build/evidence/v8-docs-cold-migration/`；步驟見 `migrate.py` 的 docstring（`build/evidence/v8-arch-gyo2-harness-cold-store/`）。 |
| `v8-arch-gyo2-1221-label-format` | **標號用字母和數字，不用漢字；格式固定**（2026-12-21 使用者，原話「你可以用字母和數字但是不用漢字」「你可以用標號，但是得固化格式」「照那套格式固定下來」「開這個規則類PR」）。格式本身寫在 `card-flow.zh-Hant.md` 第 2 節〈標號格式〉，以那裡為準。比過的：一律換成內容的名字（主會話的過度解讀，#563 已照這個改了 3 處，內容沒錯、不回退）。舊文件的漢字標號見批次表〈後續小事〉。 |
| `v8-arch-gyo2-1221-mutation-select-approved` | **mutation-select 事前宣告動工前核准；Q1-B（Python 改動行的自動產生另開卡）、Q2-A（刪掉的符號被清單的 replace 用到時 plan 報錯）**（2026-12-21 使用者，原話「照建議，Python 另開卡、刪掉的符號要報錯，核准動工」）。宣告 `harness-mutation-select-declaration.zh-Hant.md`（卡片分支 `claude/harness-mutation-select-873759`，`3b34b8844`）。比過的：Q1-A 這批做（+5～7 h、約 600 行）／Q1-B 另開卡←選；Q2-A 從 diff 找刪掉且 head 已無的識別字，對全部清單的 replace 查、報錯（排除突變清單與 `docs/`）←選／Q2-B 交里程碑全量。理由：Q1 的難處在 `.py` 對到測試指令，是另一個設計（38 份被測檔沒有清單）；Q2 便宜、抓得到 `wg-unbound-inputs-newest` 那一例、和 README 基準 7 一致。審查時主會話另判（10.8 沒寫）：新加或改過、不在改動行上的條目用第 3 層名額並排在前面；「改過」只算影響執行的欄位與 `guards`。出處：宣告第 10、12 節。 |
| `v8-arch-gyo2-1221-mutation-select-file-api` | **mutation-select 的 target 來源改用 CMake File API（Q3-A）；沒有測試會跑到的產品檔列出、不報錯（Q4-B）**（2026-12-21 使用者，原話「照建議，用 File API，沒測試的檔列出不報錯」）。起因：卡片動工後量到只讀 git 的 CMake 文字解析對 608 個沒有同檔清單的產品檔解不出 127 個（.cpp 45、標頭 82），清單引用的 6 個 target（`gyo_kernel_tests`、`gyo_model_*_tests` 等）也找不到；照原規則約兩成產品檔一改就被 plan 擋（證據：卡片工作樹 `build/evidence/v8-arch-gyo2-harness-mutation-select/cmake_probe.txt`）。比過的：Q3-A File API（codemodel-v2，plan 要一個在 head configure 過的建置目錄）←選／Q3-B 補文字解析的 function、foreach、跨檔變數（+4～6 h，仍不完整）；Q4-A 照方案 :178 報錯／Q4-B 在 plan 摘要、`plan.json`、核准頁列出「沒有測試會跑到的改動行」，只有解析失敗報錯←選。理由：問建置系統是成熟做法（cargo metadata、Mull 的 `compile_commands.json`）；「不略過」要的是漏選看得見，B 守住它又不擋本來沒有測試的檔。限界：只看得到該平台 configure 進來的檔，其他列「本平台不編譯」。改了方案 `harness-adjustment-proposal.zh-Hant.md` :141、:178 與宣告第 4.2、4.3 節。 |
