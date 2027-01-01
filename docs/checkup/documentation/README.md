# 文件健檢

Owner：文件整理。本資料夾只放文件健檢；架構漂移健檢由另一個會話負責，不在此處。

文件健檢找出「文件說的和目前狀態不一樣」的地方，整理成報告，再依使用者核准的範圍修正。不判斷架構問題。

## 檢查什麼

1. **與程式碼不符**：CMake target、選項、preset、函式與 API 名稱、檔案路徑、登錄 CSV、workflow 與腳本名稱、協議版本與欄位。
2. **狀態不符**：計畫 README 的進度表、HANDOFF 開頭、批次文件開頭、穩定基線的狀態行，和 `git log --merges` 的 PR 編號、合併 commit 是否一致；
   舊版本的入口頁是否指向新的穩定基線。
3. **斷鏈**：markdown 連結、圖片、錨點（GitHub slug 規則，全形標點會被去掉）、反引號中的 repo 路徑。
4. **各語言版本**：README 三語、`releasing`、`rendering_architecture`、`object_fps/acceptance` 的結構與反引號內容是否一致。
5. **已結束批次的收尾**（2026-12-22 起取代「dev_log 缺漏」；不再寫、也不補寫 dev_log，`docs/architecture/target/v2/card-flow.zh-Hant.md` 第 4.7 節）：第一行有批次標記、PR 已合併的文件有沒有搬進冷庫（同檔第 5.3 節第 12 步）；仍有效的結論有沒有登記到 HANDOFF 的合併列或〈後續小事〉。
6. **用字**：繁中檔案不混簡體字與日文字形，避免大陸用語（生命週期、資料、介面、滑鼠、預設、執行緒、記憶體、快取、伺服器、網路等）。
7. **規則的遵守**（2026-10-27 起；2026-12-20 例子改成現行規則）：抽查上一份報告以來的 PR（含說明），對照幾條可以從紀錄確認的規則，記下有沒有違反、違反的是 `AGENTS.md`、`agents/effort-gearbox.md`、`agents/navigator.md` 或 `docs/architecture/target/v2/card-flow.zh-Hant.md` 第 2 節〈開卡 brief 的固定項〉的哪一處。例如：PR 說明有沒有〈合併前核准頁〉一節（card-flow 第 4.7 節）、參考實作的比較有沒有附檔名與行號（`AGENTS.md` §2-1）、報告有沒有把沒跑的寫成沒跑、失敗附輸出（§2-4）、缺陷是否照「重現 → 失敗的 Test → 修」的順序、有沒有為了讓 Test 通過而改 Test（§2-5）、推翻使用者決定或動 §1 之前有沒有先問（§2-6）、有沒有為了防誤用加守衛（§3）、合併是否來自使用者的「合併」或常設授權、規則類 PR 有沒有等使用者（§4）、子 Agent 有沒有寫明模型與檔位（§4、`agents/navigator.md`〈モデルを決める人〉）、純粹 Code Review 的模型與給的範圍（`agents/navigator.md`〈純粋な Code Review〉）。另外記下兩條規則對同一個情境給出不同答案的地方。目的是累積「哪一條撐不住」的證據；只記錄，不改規則，要不要改由使用者決定。
8. **證據的所在**（2026-10-31 起）：`git grep -nE 'scratchpad|side-session-notes|/private/tmp|/tmp/|\.claude/worktrees/' -- '*.md' ':!docs/dev_logs/*'`。命中的分成兩種：把會消失的位置**當作證據的所在**，違反 `docs/architecture/target/v2/card-flow.zh-Hant.md` 第 11 節〈工具與環境〉第 3 點（證據放主 checkout `build/evidence/<批次>/`），報告後請負責的會話把證據移到固定位置並改寫所在，或補註「未保留」；**程序上的用法**（例如 `math-foundation/PLAN.md` 把 `<scratchpad>` 當輸出位置）和已標「未保留」「只作出處」的不算。dev_log 是歷史紀錄，不改寫。`.claude/worktrees/` 是 agent 的暫時工作樹，完成後會被清掉，同樣算會消失的位置。
9. **目標架構與現況分開**（2026-11-11 起）：規則在 `docs/architecture/target/README.md`。逐項核對：
   - `target/` 的每份部件文件，標題下第一行是兩種固定 Status 行之一（`target/README.md` 本身不算）。
   - 標 `implemented in <batch-id>` 的文件，對應批次合併後有沒有久留未搬回 `docs/architecture/`。
   - 搬回後，頂層與 `target/` 沒有同名文件並存；取代現況同名文件時舊檔已刪。
   - 頂層的現況文件沒有混入未實作的目標內容（未實作的 DI、頁首的 Status 行；`limits.zh-Hant.md` 各條自帶的狀態行不算）。
   - `limits.zh-Hant.md` 的 LIM 編號唯一、不重用、搬動不改號；解除的條目標 `Lifted in <batch-id>` 而沒有刪除。
   - 每條 LIM 的狀態和它所在的資料夾一致（`target, not implemented` 在 `target/`，`implemented in` 在頂層）。
   - 部件文件 Replacement Criteria 引用的 LIM 編號都存在，且附一句摘要。
   - 入口 `docs/architecture/README.md`（2026-11-13 起）：四個固定條目（`Design Invariants`、`Batch declaration checks`、`Layers and dependencies`、`Naming`）的名字沒變，連結與錨點都有效（錨點由中文標題產生，標題一改就斷）；條目指向的權威文件仍是 target 或已搬回的頂層檔，搬回後連結有跟著改。
   - legacy（2026-11-12 起，`v8-arch-docs-legacy`）：`target/README.md` 列的 legacy 檔，檔頭一行以 `> **Legacy**` 開頭；抽查上次以來對 legacy 檔的變更，只限「仍存在的程式的現況」與「仍有測試守衛的 Design Invariants」兩類（加上把被取代的條文標「已被取代（批次代號）」），新的設計決定寫在 legacy 檔就回報架構師。

不算問題的：既有的 dev_log 與帶日期的快照是歷史紀錄，本文不改寫，後續登記在 HANDOFF 的合併列或〈後續小事〉；明確標示為歷史的舊路徑；
`build/target/` 與本機日誌等不納入版控的證據路徑；範例佔位名稱（`my_game` 等）。

## 手動步驟

1. 以上一份報告的 commit 為基準，列出變更：`git log --first-parent <base>..HEAD`、`git diff --stat <base>..HEAD -- '*.md'`。
   內容沒變、但描述的程式碼變了的文件，最容易過時。
2. 機械檢查：連結與錨點、反引號路徑、cp950 無法編碼的字與假名、大陸用語、各語言版本的結構比對。
3. 依主題人工核對：Engine 與共通文件（README、`docs/architecture*`、建置與發佈指南），以及各產品的計畫文件（進度表、HANDOFF、批次文件開頭）。
4. 在本資料夾新增 `YYYY_MM_DD_documentation.zh-Hant.md`，並更新下方的報告列表。修正以另一個變更進行，報告本身不回頭改寫。

## 找冷庫裡的文件

- 知道原路徑：`python3 tools/cold_lookup.py <原路徑>`。
- 只知道批次名或檔名：用名字的一段搜 `docs/cold-index.tsv`（例：`grep os-user-data docs/cold-index.tsv`），再用查到的路徑讀。批次代號只有和索引第一欄相同時，才能直接交給 `cold_lookup.py`；舊文件多半登記成 `old-architecture-…` 這類代號。
- 2027-01 退役的文件，移進冷庫前在第一行加了批次標記。在那之前寫下的行號（例：「第 15 行」），在冷庫的版本裡要加 1。
- 只知道決定代號：先在 `docs/cold-decisions.tsv` 找到檔與行，再用上面的指令讀那個檔。表裡是 2027-01 退役的 HANDOFF 記下的決定；其他決定在 `docs/architecture/target/v2/` 的 `HANDOFF.md` 與 `handoff-*.zh-Hant.md`。

## 報告列表

| 日期 | 基準 commit | 報告 |
|---|---|---|
| 2026-10-15 | `0f0bc91` | 文件健檢（冷庫 `docs/checkup/documentation/2026_10_15_documentation.zh-Hant.md`） |
| 2026-10-21 | `5ee499a` | 文件健檢（冷庫 `docs/checkup/documentation/2026_10_21_documentation.zh-Hant.md`） |
| 2026-11-12 | `74e0eb07` | 文件健檢（冷庫 `docs/checkup/documentation/2026_11_12_documentation.zh-Hant.md`） |

## 交接（其他會話交來的整理事項）

| 日期 | 來源 | 檔 |
|---|---|---|
| 2026-11-12 | 架構師會話 | 交接（冷庫 `docs/checkup/documentation/2026_11_12_handoff_from_architect.zh-Hant.md`） |
