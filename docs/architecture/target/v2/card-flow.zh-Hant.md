<!-- spec -->
# 卡片的流程（開卡到收卡）

主會話開卡、卡片做事、主會話合併時照這份做。只收已經定過的規則，不在這裡新寫；每一節附出處（HANDOFF 的決定 id、「方案」的節號〔`harness-adjustment-proposal.zh-Hant.md`，在冷庫：`python3 tools/cold_lookup.py v8-arch-gyo2-harness`，「10.x」都是它的節號〕、搬來前的位置）。
這份屬規則類：改它的 PR 要等使用者說「合併」。規則類的路徑清單只放在 [`tools/rule_paths.json`](../../../../tools/rule_paths.json)，這裡不重抄。
AGENTS 不指到這裡（方案 D9）：路徑寫在開卡 brief 的固定項、HANDOFF 的入口（檔頭），以及提示 hook 壓縮後注入的內容（`build/ci/local/hint_hook.json` 的 `process`）。side chat 與卡片的上下層，見使用者全域設定的 side chat 規則，這裡不複製。

## 1. 環節與關卡

```
開卡（brief 固定項，第 2 節）
└─ 事前宣告 ── 關卡：動工前核准（上段與方向由使用者；模型／檔位併在宣告的核准裡）
   └─ 實作
      └─ 本機檢查（push 前；本機檢查 hook，第 4.1 節）
         └─ 設計審查＋純淨審查（第 3 節；排在最後一次 L1 之前）
         ├─ 突變（第 4.3 節；和審查同時跑）── 關卡：突變已分類
            └─ 跟上主線一次（只在最後一輪 L1 之前）
               └─ L1（Windows、Linux）── 關卡：L1 綠（第 5.2 節）
                  └─ 合併前核准頁（PR 說明的一節，第 4.7 節）── 關卡：沒有待決
                        └─ 合併（第 5 節：常設授權四條件，或規則類等「合併」）
                           └─ 卡片做完（最後回報、可封存，第 6 節）
                              └─ 冷庫（`tools/merge_step.py cold-store`）
```

| 環節 | 產出 | 關卡（可以數的條件） |
|---|---|---|
| 開卡 | brief（第 2 節的固定項全都有） | 〈後續小事〉裡等這張卡的列都列進 brief |
| 事前宣告 | 宣告（第一行是批次標記，第 4.5 節） | 動工前核准 |
| 實作 | commit、PR 說明 | 停止條件（第 4.4 節）沒有觸發 |
| 本機檢查 | `build/evidence/local-check/records.jsonl` 的一筆 | 這個 tree 有通過的紀錄 |
| 審查 | 報告在主 checkout `build/evidence/<批次>/`，結論進核准頁 | 每條發現都有處置 |
| L1 | run id | 第 5.2 節的定義 |
| 突變 | 結果與存活分類 | 條款突變與選取的突變都跑完，存活都已分類 |
| 核准頁 | PR 說明的〈合併前核准頁〉一節（第 4.7 節） | 沒有要使用者決定的項目 |
| 合併 | merge commit、HANDOFF 一列 | 第 5 節 |
| 卡片做完 | 最後回報 | 第 6 節 |

出處：方案 10.2（四要素；第 6 點：審查與突變排在最後一次 L1 之前、同時跑）、10.5、`-1216-merge-when-done`、`-1219-merge-waits-mutation`。

## 2. 開卡 brief 的固定項

搬自批次表〈開卡 brief 的固定項〉（2026-12-10 起，`-1210-merge-steps-followups-and-card-notice`）；12-20 照方案第 5 節改合併、加時間盒、流程文件路徑、批次標記與 PR 大小。每張卡的 brief 都帶上，卡片各自的範圍、決定、先後另寫。

- **身分與回報**：主會話是誰（session id）、回報給它；卡片全程正體中文；文件照原語言，commit／PR 用日語（標題 `type(scope): 說明（批次代號）`），commit 結尾 `Co-Authored-By`，PR 說明結尾 Claude Code 的署名。會話標題用「任務卡」xxx（實作、修正）或「研究卡」xxx（只研究、交決策點）（使用者 2026-11-27 定）。
- **標號格式**（2026-12-21 使用者，`-1221-label-format`）：用字母和數字，不用漢字標號（甲乙丙丁）；格式固定。要使用者定的問題 `Q1`、`Q2`…；每題的選項 `A`、`B`、`C`（大寫、不加括號，引用寫 `Q1-A`）；並列的條件、性質、情形 `(a)`、`(b)`、`(c)`（小寫、加括號，引用帶上層，例 `Q4(a)`）；程序的步驟「第 N 步」；批次與決定的代號用有意義的 ASCII 名字。回報、給主會話的訊息、宣告、PR 都照這個寫；轉述別處的標號也照這個寫。
- **使用者的核心**：用使用者的原話寫一句這件事的核心、為什麼要做，並寫這張卡屬於底層、機制還是功能（機制要想通用性，功能想怎麼實現）。brief 是職責與資訊，不是圍範圍；卡片轉述、寫宣告、主會話審宣告時，逐項對照這句核心（使用者 11-20、11-21，`v8-arch-gyo2-error-levels-shrink`）。
- **流程文件**：這份的路徑。
- **批次代號**：同時是批次文件第一行標記用的代號（`<!-- batch: <代號> -->`，第 4.5 節）。
- **合併與分支**：照 AGENTS §4。常設授權的範圍與條件見第 5 節；規則類 PR 每次等使用者說「合併」。不 rebase、不 force push；跟上 master 用 fetch＋merge（第 5.2 節：只在最後一輪 L1 之前跟一次）；merge 與 push 寫在同一條命令時用 `&&` 接，merge 衝突就不會 push。commit 訊息有「rebase」字樣會被權限擋，改用 `git commit -F <檔案>`；給卡片的訊息不用「rebase」當指示。
- **先後**：先寫事前宣告、動工前核准後才寫程式；模型／檔位照 navigator 與 gearbox 寫在宣告裡。
- **時間盒**：查問題、量測、修補的工作填估時；實作不填（靠停止條件）。適不適用寫在宣告裡；填了就附啟動與停止的指令（第 4.4 節）。
- **PR 大小**：改動（additions＋deletions，含文件）超過 2000 行時，宣告寫明拆不拆、為什麼（第 4.6 節）。
- **驗證**：不寫 dev_log，過程、數字與合併前核准頁寫在 PR 說明（第 4.7 節）；L1 是 Windows、Linux 兩個必過平台；改判定寫「改判定的檢證」五點；突變照第 4.3 節。
- **工具**：見第 11 節。
- **〈後續小事〉裡等這張卡的列**（2026-12-11 起）：開卡前搜〈後續小事〉的「什麼時候做」欄，凡觸發條件是「下一次動 X 的批」而這張卡會動 X、或寫明交給這張卡的，逐列列進 brief，請卡片在宣告裡判「這次做／明寫不做與理由」。
- **待開卡清單**（2026-12-12 起）：宣告與核准頁裡要「另開卡」的項目列成一節，每項寫觸發條件（PR 號碼或批次代號）。
- **最後回報**：見第 6 節。
- **測試包**（2026-12-11 起，`-1211-package-label`）：PR 貼 `package` label 時，`package-trial.yml` 自動出測試包（Actions artifacts，不是必過檢查，新推送取消同 PR 舊的那次）。每次推送都多跑一次打包、吃 API 額度，只在真的要拿包測的 PR 貼。

## 3. 每批的設計審查

搬自批次表〈每批的設計審查〉。使用者 2026-11-22（`v8-arch-gyo2-design-review-stage`）：「而是要有一個code review的階段。目的不是找bug，而是看這個設計是否合理。」底層刻意不替誤用、亂用加守衛和突變（守衛過多會把設計鎖回舊形狀），少掉的那層由這一步補上。

- **時機**：實作與測試都通過之後、最後一次 L1 之前（方案 10.2 第 6 點；原本寫「交使用者合併前核准之前」，12-19 起改排在最後一次 L1 之前，審查修正才不用多跑一輪 L1）。
- **誰做**：審查者 Opus／high，唯讀（和實作者同模型）。換模型的檢查照 `agents/navigator.md`〈純粋な Code Review〉：機構級的純淨 Code Review 用 Fable；其他用 Opus，沒有換模型的檢查（方案 D3）。這一步第 5 項要讀宣告和 Bevy 的對照，本身不是純淨審查。
- **交代**（方案 10.7 補充 4）：設計審查與純淨審查的 prompt 都寫「要精準、少報勝過誤報」；設計審查對照宣告審；純淨審查照 navigator 只讀程式，不給宣告。
- **看什麼**（設計合不合理，不是找 bug）：
  1. **機制有沒有分散在各個實現裡**：同一件事只該有一個公開出口，各實現注入自己的那一份；呼叫的一方只用公開介面，不用知道背後是哪個實現。例：os 只有一個對外介面，Linux、Windows、macOS 各自實作。
  2. 責任與依賴方向；有沒有用契約以外的 API、繞過連結去 include 別的單位（守衛不擋的部分在這裡看）。
  3. 有沒有更簡單的做法、有沒有堆屎山；能拿掉的是否拿掉。
  4. 會變的規則有沒有被釘死在 Engine 裡；守衛是在守設計的本質，還是在擋誤用。
  5. 和別家成熟設計的取捨是否合理。**主參考**（`v8-arch-gyo2-hierarchy-bevy-and-primary-reference`）：ECS 相關的機制以 Bevy（含 lightyear、bevy_replicon、avian、rapier）為主參考；偏離 Bevy 或改用別家做法時，宣告與審查要寫明碰到哪些衝突點、要寫多少膠水；GYO 自己的設計（編排層、權威策略、異常分級、Module／Plugin）寫清楚和 Bevy 的接合點；Unity、Godot、flecs 當對照與查證，不當混搭的來源。
  6. **預設值放在資料、Engine 帶預設資料檔**（`v8-arch-gyo2-1210-defaults-in-data-all-modules`）：作者可能想換的規則值與外觀值（門檻、時間、顏色、尺寸等）寫在資料檔，Engine 附預設資料檔，建置時嵌入、作者用資產 id 換成自己的（先例：`world_performance_overlay` 的 `data/performance_overlay.ui.json`）；作者沒寫用預設、寫了覆蓋；程式碼不寫這些數字。演算法內部常數（例：數學上的 epsilon）不算。新 Module 一開始就照做；已合併的寫死值列在〈後續小事〉，下次動到該 Module 時一起搬。
- **產出**：審查報告放主 checkout 的 `build/evidence/<批次>/`；結論寫進合併前核准頁的一節；要使用者定的設計問題在核准時一起交。

## 4. 驗證

### 4.1 本機檢查（push 前）

`build/ci/local/local_check.py`：文件段、Mac 段（clang `-Wshadow`＋警告閘）、Linux 段（`gyo-linux` 容器，GCC＋警告閘＋`ctest -L cpu`）。push 時由本機檢查 hook 查這個 tree 有沒有通過的紀錄；沒有時擋不擋看 `local_check.json` 的 `gate.blocking` 與各段的 `blocking`，退役條件在機制台帳（`harness-mechanism-ledger.zh-Hant.md`）。細節見該檔與 `local_check.json`；當初的宣告在冷庫（`python3 tools/cold_lookup.py v8-arch-gyo2-harness-hooks`）。

### 4.2 L1

- 必過的只有 linux-x64、windows-x64。macos-arm64 是選配：`macos.yml` 只在 master 有程式改動時跑（也可手動觸發），不擋任何必過的檢查；job 是 `cancelled` 算沒跑，`failure` 才是真的失敗（使用者 2026-12-22，`v8-arch-gyo2-1222-macos-optional`）。
- 看 L1：`gh run watch <id> --exit-status --interval 60`，同時只開一個；主會話已在看同一個 run，卡片不另開（12-05 預設 3 秒、多開，API 額度用光，gh 全部 403 約 13 分鐘）。
- draft PR 的推送只跑範圍判斷與 job `catalogs`，`L1 /` 開頭的 job 都是 skipped、run 本身仍顯示 success；回報 L1 前用 `gh run view <id> --json jobs` 確認 `L1 /` 的 job 是 success（run 的 success 不代表 L1 跑過）。
- 「L1 綠」的定義見第 5.2 節。
- **實機驗證**：驗收以 CI 為主。實機只排 CI 做不到的項目：要人操作、真實網路、主控台或 GPU、CI runner 量不準的時序、CI 不跑的突變；宣告與卡片寫明這一項為什麼 CI 做不到（D76 同時要求寫「結果會改變哪個決定」）。實機上重複 CI 已涵蓋的檢查只當參考，實機的環境類失敗不拿來推翻 CI（使用者 2026-10-28）。

### 4.3 突變

`-1217-mutation-principle`：突變只檢查「這次的改動有沒有被測試守住」，只跑自己這一層、只跑改動處——(1) 改動行上的突變，(2) 本批新加或改過的突變，(3) 殺它的測試本批被改過的突變；沒動的層不跑。不因碰到一個檔就跑整個檔或整份清單。

- 合併條件：上面三種在選取的上限內跑完、被上限切掉的在核准頁逐條列出、存活都在核准頁分好類（`-1219-merge-waits-mutation`）。上限（取捨的順序見 `tests/common/mutation/README.md`〈選択〉）：係數 × 改動的檔數（原始檔、測試檔、fixture、清單；係數在 `tests/common/mutation/select.json`，算法在 `tests/common/mutation/selection.py`）；本批條款的突變不計入上限、全部跑（使用者 12-21 Q6-A，`harness-mutation-select-declaration.zh-Hant.md` 第 13 節）。存活不擋合併（`-1219-survivors-do-not-block`）：宣告條文內的缺口在同一個 PR 補，帶 `guards` 的條目存活也算（不論是哪一份宣告的條文）；其餘登記到〈後續小事〉，或留到里程碑。
- Linux 主機不可用（連不上或磁碟不足；排隊不算）時記「突變未跑」，可以合併，主機恢復後補跑（`-1219-merge-waits-mutation` 的降級）。
- 日常以改動行的自動產生為主，新的人手條目只寫宣告裡的條款（方案 10.3 合判「高」）；既有的條目不刪，去留等里程碑看漏抓率再判。
- 全量只在里程碑跑（第 9 節；方案 10.2 第 3 點、10.8），每 PR 不再做「改動檔案上的既有突變」的完整重跑。
- 純改名的批只跑 `find`／`expect` 受影響的突變；發版時跑完整目錄（純改名：使用者 11-22 #269，`v8-arch-gyo2-naming-cleanup-merged`；發版：舊線的 D185，`docs/architecture/plans/os-subsystem/HANDOFF.md`）。

### 4.4 停止條件、時間盒、改判定的檢證

- **停止條件**：每份宣告都寫，寫成可以數的條件（例：「斷參照的正確指向要改規則的意思才寫得通 → 停，交主會話」「估時超過 1.5 倍 → 停下回報」）。觸發就停下回報，不自己換做法繼續。
- **時間盒**（`-1219-timebox-field-hint-hook`）：只有查問題、量測、修補的工作填，寫估時；實作不填。超過估時 1.5 倍就停下回報四件事：已花多少時間、得到什麼、還差什麼、值不值得繼續。計時只算 Agent 實際工作的時間（`-1220-timebox-active-time`），提示 hook 超時後每次工具呼叫都提示。**要先啟動才會計時**：brief 或宣告填了時間盒就附這兩條，在卡片的工作樹跑——開始時 `python3 -B build/ci/local/hint_hook.py timebox start --label <名> --hours <估時>`，結束時 `python3 -B build/ci/local/hint_hook.py timebox stop`；一個工作樹同時只有一個，再 `start` 就換掉舊的。修補不設輪數。每個問題各自一個時間盒（取代舊的「單一問題超過 2 小時」）。每個關卡先問「這一步的結果會改變哪個決定？」，答不出來就不做（舊線 D76 的「結果會改變哪個決定」，`docs/architecture/plans/os-subsystem/README.md`）。
- **宣告的自查**（寫完、送檢查前）：
  - 判定（門）裡提到的每個對象，都在「範圍」裡、不在「不碰」裡；門的數字用範圍內改得到的東西算，範圍外的殘留另列「交後批」（11-12 兩份宣告的門照原文不成立，都是執行者開工後才發現）。
  - 搬檔、目錄重組的批，逐支查守衛「用目錄 glob 定掃描範圍」的地方（`git grep -n "glob(\|rglob(\|SOURCE *=\|INCLUDE *=" tests/<owner>/*.py`），每個 glob 問「搬走的檔還在範圍內嗎」；守衛的改動寫進判定。檔搬出目錄後守衛靜默縮小覆蓋、測試照樣綠（11-12 `-zones`）。
  - 總宣告（多個子批）只寫方向、契約、要使用者同意的條文改前改後；突變編號、測試行號等細節留給子批宣告。窄複查只修 blocker 與方向、條文層級的 should，其餘記成「子批宣告定」；blocker 0、方向已定，就停在這一版交核准，不一輪輪修訂（11-23 一份宣告修訂到第 21 版，後幾版的意見多在自己加的細節上）。
- **改判定的檢證**：Test 或守衛的判定改變時，照 `agents/navigator.md` 検証者的五點寫：守的性質、放寬的面、收緊的面、放寬的性質由誰繼續守、證據的位置。不另定格式。
- **探測要有逾時**：一次性的探測、probe 測試一律加逾時（Python 的 subprocess timeout 或 CTest 的 TIMEOUT），結束後確認程序已經不在；卡住時先 `sample <pid>` 看堆疊（11-27 一個 probe 卡死約 3 小時，父程序先結束，沒人發現）。doctest 的 `*_MESSAGE` 不直接呼叫 `.error()`：`-s` 下成功的斷言也會把訊息字串化，在成功的 `Result` 上觸發 assert，接著 signal handler 死鎖；改用只在失敗時才取錯誤的 helper。

### 4.5 批次標記

批次文件（宣告、研究、報告）建立時第一行就寫 `<!-- batch: <批次代號> -->`；持續維護的規格文件第一行寫 `<!-- spec -->`。本機檢查的文件段擋下 `docs/architecture/target/v2/` 與 `docs/dev_logs/` 底下新加、第一行兩者都沒有的 md。卡片做完時，`cold-store` 只搬第一行標了該批代號的檔（方案 10.9）；HANDOFF 的決定列不進冷庫，指向已搬走檔案的引用不改寫，用 `tools/cold_lookup.py <原路徑>` 查。

### 4.6 PR 大小

改動（additions＋deletions，含文件）超過 **2000 行**時，宣告寫明拆不拆、為什麼。不擋，也不強制拆。

PR 以功能線為準、盡量少開：一條功能線一個 PR（量測、實作、測試、文件、狀態同步都在裡面）；合併後的狀態同步寫進同一條線的下一個 PR，不另開文件 PR。理由：每個 PR 合併到 master 都跑一次全量 CI（使用者 2026-10-05）。

依據（方案 10.7 補充 2，資料是 10.1 的 30 個 PR 與 22 次 L1 失敗，`build/evidence/v8-arch-gyo2-harness/pr-timing/`）：

```
改動 < 500 行     9 個 PR，L1 失敗 0 次
500～1999 行      9 個 PR，3 個有失敗（33%）
≥ 2000 行        12 個 PR，9 個有失敗（75%），失敗 17 次；其中平台警告 8 次
```

樣本只有 30 個，行數含文件；大的 PR 程式也多，所以這是相關、不是因果。里程碑時用 `tools/pr_timing.py` 重算，數字變了就改這裡。

### 4.7 合併前核准頁（PR 說明）

不寫 dev_log，也不另開核准頁的檔或共享筆記（使用者 2026-12-22，`v8-arch-gyo2-1222-no-dev-log`）。理由：過程與數字在合併後就是歷史，留在工作樹裡會被當成現況搜到。改 PR 說明不必 push，也不會重跑 L1。

**切換點**（主會話定，2026-12-22）：帶這條規則的 PR 合併進 master 的時刻，不設過渡期。看 PR 的合併時間，不看開卡時間：之後合併的都照這一節，包括切換前就開著的 #518、#429；之前合併的照舊規則，不回頭改寫，也不再補寫漏掉的 dev_log。

內容分開放：

- **PR 說明**：做了什麼、停止與決定、數字與事後更正，以及〈合併前核准頁〉一節。語言照 AGENTS §2 第 7 項。
- **原始輸出**：主 checkout 的 `build/evidence/<批次>/`。
- **合併後仍有效的結論**：HANDOFF 的合併列、〈後續小事〉、規格文件。只寫在 PR 說明裡的，等於沒有登記。

〈合併前核准頁〉一節寫：

- 要使用者決定的項目；沒有就寫「沒有」。
- 判定清單：相對 master 的收緊、放寬、跟著程式改寫。
- 審查發現的處置、突變結果與存活分類、被上限切掉的突變（第 3、4.3 節）、本機檢查降級沒檢到的部分，都逐條列在這一節；太長時用 `<details>` 收起來。
- **規則類 PR 必填：問「合併」前的敵對式檢查**（第 5.1 節）——對象 commit、結論、每條的處置；檢查之後又改了程式的，寫改了什麼、有沒有再看。沒有這一項，不可以問使用者「合併」。
- 後續的候選，每條帶觸發條件。
- 最後一輪 L1 的 run id 與結論、證據目錄。

## 5. 合併

### 5.1 誰合併

- **常設授權**（`-1216-merge-when-done`，12-19 延伸到 master，`-1219-merge-grant-to-master`）：卡片做完時主會話直接合併、事後通知使用者。「做完」＝四條同時成立：
  1. 合併前核准頁沒有要使用者決定的項目（有的話先問那些項目，定了再合併）；
  2. L1 綠（第 5.2 節）；
  3. 突變已分類（第 4.3 節）；
  4. `git merge-tree` 對當時的 master 乾淨。
- **規則類 PR** 不在常設授權內，每次等使用者說「合併」：`python3 tools/merge_step.py rule-class --base origin/master --head <PR 的 head>` 結束碼 3 的就是（0＝不是；其他結束碼是工具出錯，不是判定）。清單用 merge base 上的那一份，PR 改清單放寬不了自己的判定。問「合併」之前固定跑一次敵對式檢查（Opus／high，只給成果物與元要求），結果寫在核准頁（第 4.7 節）（`-1219-rule-pr-and-loop-close`）。清單漏掉的檔，由敵對式檢查與設計審查補抓，抓到就補進 `tools/rule_paths.json`（12-20 process-doc 的敵對式檢查補了 `.claude/` 整個目錄、巢狀的 `CLAUDE.md`／`AGENTS.md`、`.mcp.json`、`build/ci/` 整個目錄、`.github/` 整個目錄、各處的 `run_mutations.py`）。
  - **核對路徑**（`rule_paths.json` 的 `review_paths`：`tests/common/CMakeLists.txt`、`tools/milestones.json`）：改了就列進主會話核對清單，不影響結束碼；判成放寬的（例：拿掉 `add_subdirectory(ci)`、在 `milestones.json` 追加一筆不是里程碑的紀錄）改算規則類。理由：加測試目錄、主會話追加里程碑紀錄是常態，放寬與否程式判不了。
  - **帶 `guards` 的突變條目**（`-1220-guards-expect-review`）：
    - 刪掉它、或拿掉它的 `guards`：算規則類。刪除一定降低驗證強度。
    - 拿掉 `guards` 裡的任何一條條款：同上，算規則類（主會話 12-20）。
    - 改了它的其他欄位（`expect`、`find`、`replace`、`file`、`command`、`cases` 等；只有說明文字 `what` 不看，見 `tools/rule_paths.json` 的 `mutant_review_ignores`）：不自動算規則類。`rule-class` 把這些條目列成「主會話核對清單」，不影響結束碼。主會話合併前逐條判斷是收緊、跟著程式改寫、還是放寬，結果記在核准頁；判成放寬的，那個 PR 改算規則類。理由：產品 PR 改程式時跟著改 `expect` 是常態；收緊還是放寬程式判不了。
- **仍由使用者定或先問**（`v8-arch-gyo2-1223-standing-open-archive-mac`；開卡、封存、Mac 建置放手之後剩下的；另有第 9 節的退役、`agents/navigator.md`〈モデルを決める人〉的模型與檔位、`agents/effort-gearbox.md` 的 ultracode）：動工前核准、新方向或改已定的順序、推翻決定、Engine 公開介面、規則類的合併、看得到的畫面與操作、下載、起遊戲視窗、全量測試、重負載的本機量測（第 11 節）、刪 GitHub 上的其他東西（卡片自己已合併的分支除外）。

### 5.2 「L1 綠」的定義

合併時，最新一次 `pull_request` run 測的 merge commit，它的 base 必須等於當下 master 的 tip。不等時：master 新加的 commit 只動文件，可以沿用；有動到程式，就跟上主線一次再讓 L1 重算。「跟上主線」的 merge 只在最後一輪 L1 之前做一次，中途不跟（方案第 5 節，主會話 12-20）。理由：`ci_scope.py` 的 docs-increment 沿用 L1 的條件是「base 是該 commit 的祖先」；中途一跟，之後只改文件的 commit 都會讓 L1 整套重跑。

沿用的前提之一，是 `python3 tools/merge_step.py catalogs --base origin/master --head <head>` 通過（結束碼 0；3 是判定「合併後會有過期的 `find`」，其他非 0 是工具出錯）。它對 `git merge-tree --write-tree` 寫出的樹（合併後 master 的樣子）跑突變清單的 `find` 檢查（`tests/common/mutation/catalog_finds.py`，CI 的 job `catalogs` 跑的同一支）。

它守的缺口：
- 兩個 PR 各自的 merge commit 都通過 job `catalogs`，合併起來卻會留下過期的 `find`。
- 例：只改文件的 PR 在 `docs/` 底下的清單加一條條目，指向程式檔 X；另一個 PR 改了 X。
- 只改文件的 commit 照上面可以沿用 L1，所以沒有任何一次 CI 看過合併後的樹。
- 不擋的話，過期的 `find` 要等 master 的 push run 才抓到，在修好之前，之後每個 PR 的 job `catalogs` 都會紅（`v8-arch-gyo2-harness-catalog-find-check` 修訂 8）。

### 5.3 合併步驟（主會話）

`-1216-merge-when-done` 的步驟，加上 `-1210-merge-steps-followups-and-card-notice`、`-1212-followup-triggers`、`-1220-main-checkout-ff`、`-1220-hook-reads-launcher-dir`：

1. `python3 tools/merge_step.py rule-class --base origin/master --head <head>`（第 5.1 節）：結束碼 3 → 停，等使用者說「合併」；核對清單逐條判（收緊／跟著程式改寫／放寬），結果記在核准頁，有放寬的也停。
   - **突變清單 0 條過期**（`v8-arch-gyo2-harness-catalog-find-check` 修訂 8）：`python3 tools/merge_step.py catalogs --base origin/master --head <head>`，結束碼 3 → 停、退回卡片（第 5.2 節）。主會話自己的 PR 也跑。
   - **突變都有分類**：`python3 tools/merge_step.py unclassified --branch <PR 的分支> --head <PR 的 head>`（只列出、不擋）。0＝台帳裡的結果都分類了；3＝有存活，或沒有判定的結果（逾時、錯的失敗、`killed, not known to be of a clean checkout`）沒分類，是哪一種看它印的每一列（寫著 `survived` 的，不論有沒有後綴都是存活；`killed, not known…` 若是舊執行器寫的，是舊紀錄，由主會話判）：對照核准頁，真的沒分類就退回卡片；1＝沒有台帳或工具出錯，核對分支名，以及核准頁有沒有寫「沒有突變」或「突變未跑」。0 只代表台帳裡的結果都判過：最後一行列出最新有結果的 commit 之後，這個 PR 自己又改了哪些產品與測試檔，有列出的就對照核准頁；該跑的有沒有跑完，仍看核准頁。
   - **文件段 0 條**（主會話 12-21）：`python3 -B -c "import sys; sys.path.insert(0, 'build/ci/local'); import local_check as l; f = l.document_findings(l.Repository(l.Runner(l.Path('.'))), 'origin/master', '<head>'); print(*f, sep='\n'); sys.exit(bool(f))"`，有輸出就停、退回卡片。主會話自己的文件 PR 也跑。理由：文件段查的是整個 tree，L1 不跑它；master 帶著 finding 合併，之後跟上 master 的卡都會記成「不通過」。
2. PR 轉成 ready。
3. `gh pr merge <N> --merge --match-head-commit <head>`（`<head>` 和第 1 步同一個；repo 設定不允許 auto-merge）。
4. 取消 PR 那邊還在跑的 run。
5. HANDOFF 加一列合併列，**只寫一行**：merge commit、核准頁連結、四條件的結論、規則對照；數字留在核准頁（方案 D1）。代號寫成 `…-merge-<PR 號碼>`，第 13 步靠它對。
6. 主 checkout 與主會話的工作樹都跟上 origin/master：主 checkout `git -C <主 checkout> merge --ff-only origin/master`（在 master 上、沒有未提交的改動才做，不符合就跳過並記下，不 stash、不切分支）；主會話的工作樹 detach 到最新的 origin/master。每次都做，不分 PR 有沒有改到 hook：hook 從啟動該會話的 project 目錄讀（12-20 實測：由主會話開的卡讀主會話的工作樹；「`${CLAUDE_PROJECT_DIR}` 指向開卡會話的目錄」「從主 checkout 開的會話讀主 checkout」是推論，未直接證實；`-1220-hook-reads-launcher-dir`，隨 #548 進 master）。
7. master dispatch cross-platform。
   - 看 `macos.yml` 的 job `macOS / macos-arm64` 最近一次有結論（`success` 或 `failure`）的結果，看 job、不看 run：`failure` 就登記〈後續小事〉，不擋合併；沒跑到的不登記、不等。
   - 刪掉這張卡在 Linux 主機上的本機檢查 volume（`gyo-localcheck-<卡的分支>`；方案 10.2 第 2 點）。
8. **搬後續**：把合併前核准頁列的「後續」逐條對照〈後續小事〉：新的加、重複的併成一列、已處理的標 commit。
9. **列出觸發到的後續**：先看 `python3 tools/merge_step.py leftovers` 列出的列；它只認「`#N` 合併後」與「`<批次代號>` 合併後」，其他寫法照舊用 `#N` 搜〈後續小事〉的「什麼時候做」欄與 `feature-lines.zh-Hant.md` 的「待開卡」，觸發條件到齊、而且屬於這三類的由主會話直接開卡：使用者核准過的順序裡的下一張、已登記的小修正、harness／文件／流程的後續；開了哪些寫進合併通知（`v8-arch-gyo2-1223-standing-open-archive-mac`）。其他的、和那一列自己寫了先問的，先問（第 5.1 節）；沒有就寫「沒有觸發到的後續」。
10. **通知卡片**：告訴被合併的卡合併結果，請它對 origin/master 核對殘留再做最後回報。**也通知在等這次合併的卡**（feature-lines、各卡最後一則回報、Linux 主機排隊輪到的卡）動工。
11. `python3 tools/merge_step.py milestone`：結束碼 3 就開里程碑（第 9 節；其他非 0 是工具出錯）。
12. 卡片做完時（第 6 節），`python3 tools/merge_step.py cold-store <批次代號>`：第一行標了該代號的檔 `git rm` 出工作樹、`docs/cold-index.tsv` 追加列，兩者都只暫存，和那次的 HANDOFF 列同一個 commit（方案 10.9）。在 master 上跑：`HEAD` 不在 `origin/master` 上、對到 0 份、索引或標記檔有未提交的改動，都是結束碼 1，什麼都不動。該批沒有帶標記的檔（例：沒有宣告的小修）就跳過這一步。查冷庫用 `python3 tools/cold_lookup.py <代號或原路徑> [--page N]`。
13. **列出漏做的**（`v8-arch-gyo2-harness-merge-leftovers`）：上面的補記 commit 之後、push 之前，跑 `python3 tools/merge_step.py leftovers`。它列出沒有合併列的 PR、還沒搬冷庫的已合併批次、觸發已到卻沒處理的後續；只列出，不改檔、不擋合併。
    - 結束碼 3 → 補做；漏的是冷庫時，先回到 `origin/master` 上的 commit 做第 12 步並 commit，再併回補記分支（`docs/cold-index.tsv` 衝突時兩邊的列都留）。要留著的（例：卡片還沒做最後回報）在第 14 步的通知寫明理由。0＝認得出的部分沒有遺漏；其他是工具出錯。
    - 最後兩行印出沒有判的（在等哪些 PR 與批次、幾列認不出、哪幾批因為有未合併的 commit 而跳過），所以「none」不等於全部沒有遺漏。限界見 `merge_step.py --help`。
    - 決定延後的列改寫成新的觸發條件，不引用舊觸發的原文，否則每次都會列出。
    - 第 1 步的 `rule-class` 最後也會印出同一份：這一步忘了跑時，下一次合併前還看得到。它不影響那一步的判定與結束碼。
14. 合併後一則通知使用者（常設授權的合併）。

HANDOFF 的「現況」：每批開始、到里程碑（子批完成、PR 開或合併、驗收、決定）、停下時，和那件工作同一變更更新；停下等使用者或回報里程碑之前，先更新現況再回報。「等你決定」只列真的要使用者定的，定了就搬進決定列（使用者 2026-10-02「交接文件也是一個記錄器」；10-09 加現況節，因為 HANDOFF 一再落後於實際）。

主會話處理完卡片轉來的事，同一回合回覆那張卡：做了什麼、記在哪、它回報裡哪些已過時（使用者 12-10）。

## 6. 卡片做完與後續

- **最後回報**：PR 合併、主會話通知後，卡片先對 origin/master 核對自己列過的殘留與後續（已處理的寫 commit、在〈後續小事〉的寫列、都沒有的列出來），再回報「這張卡做完了，這條線還剩…」；不憑記得的狀態回報。
- **可封存**的判準是「這張卡的整個任務做完了」，不是「它的 PR 已合併」：卡片標題裡的批次是否全部合併、最後一則回報有沒有「之後還要做」、HANDOFF 有沒有寫「停在／等」（12-04、12-05、12-12 三次只看 PR 已合併就把分段的卡列成可封存）。分段的卡合併其中一段時，通知只說「這一段合併了，核對這一段的殘留」，不說「最後回報」；轉交來的指示（side chat、監看卡）照樣先查，不照抄。符合判準、做完最後回報、證據已在主 checkout → 主會話直接封存，並刪它已合併的遠端分支，事後通知（`v8-arch-gyo2-1223-standing-open-archive-mac`）；通知的同一句帶「這條線還剩…」。
- **後續的觸發與開卡**（搬自批次表，`-1212-followup-triggers`）：
  1. **核准時就排定待開卡**：宣告或核准頁裡寫「另開卡」的項目，主會話在記錄該次核准的同一個 commit，把它寫進 `feature-lines.zh-Hant.md` 所屬功能線的「待開卡」，附觸發條件；〈後續小事〉那一列的「什麼時候做」欄改指向那一行。
  2. **合併時列出觸發到的後續**：第 5.3 節第 9 步。
  3. **觸發條件寫成搜得到的形式**：寫 PR 號碼或批次代號（「#498 合併後」「P4 開卡前」），不寫「Kernel 那張做完後」。條件是「下一次動 X 的批」時，X 寫成檔名、目錄或 Module 名。
- **整條線先記下來**：會分成多張卡的功能線，開第一張卡時先在 `feature-lines.zh-Hant.md` 寫出整棵樹（已合併、進行中、排隊、更後面），合併後改狀態（使用者 12-09：單張卡被列成可封存，以為整條線做完了）。
- **機制缺口**：卡片或研究查出新的 Engine 機制缺口，同一變更加進批次表〈機制層總覽〉；合併後改狀態、不刪列；遊戲功能不放這裡；被問到機制現況時先讀這一節（使用者 12-02：「機制這邊，你先記下。要不然又忘了。」）。
- **〈後續小事〉的「什麼時候做」欄不可空**：本機檢查的文件段擋下這欄空著的列（`-1219-rule-pr-and-loop-close`）。

## 7. 失敗退回表

L1 失敗的分類取自 10.1 的 22 次（`pr-timing/l1_failure_classes.tsv`）：平台警告 9、回歸 4、平台其他 3、CI 本身 3、合併交互 2、不穩定 1。

| 失敗 | 退回到 | 做什麼 |
|---|---|---|
| L1：平台警告（GCC／MSVC 才有的警告） | 本機檢查 | 修；本機檢查的 Linux 段或 Mac 段該抓卻沒抓到時，查檢查內容的洞（里程碑的退回） |
| L1：回歸（測試失敗） | 實作 | 照 AGENTS §2 第 5 項：重現 → 失敗的 Test → 修 |
| L1：平台其他（只在某平台的行為差異） | 實作 | 修。本機抓不到，留給 L1（方案 10.2 第 2 點）；同類第二次出現時，考慮進本機檢查（本批定） |
| L1：CI 本身（runner、下載、配額、結果 `abandoned`） | 不退回 | 不是程式的問題，從失敗率裡分開算（方案 10.2 第 2 點）；重跑一次並記下 run id，同一原因第二次 → 交主會話（本批定） |
| L1：合併交互（跟上主線後才出現） | 跟上主線那一步 | 歸到合併順序與相依（第 10 節；方案 10.2 第 2 點）；在卡的分支上修，不改 master（本批定） |
| L1：不穩定 | 實作（找修因） | 要修，不靠重跑通過（方案 10.7 補充 3，Google 的做法）；修好前記進〈後續小事〉並寫觸發條件 |
| 本機檢查降級（主機不可用） | 不退回 | 照降級規則放行並記下；次數在里程碑看 |
| 權限擋下（做不到的操作） | 停下回報 | 不硬做、不叫使用者自己去跑；把擋下的經過、對象、推測的原因、還原紀錄回報主會話。轉述使用者的話給別的會話時，標明那句是對誰說的（12-17 branch 清理） |
| 時間盒超時 | 停下回報 | 回報四件事（第 4.4 節），由主會話或使用者定要不要繼續 |
| 突變存活 | 核准頁 | 照第 4.3 節分類 |
| 審查的發現 | 實作 | 每條處置寫進核准頁；不改的寫理由 |

方案 10.2 第 2 點要這張表「照 10.1 的分類各退回哪裡」。標「本批定」的是 `harness-process-doc` 在 10.2 第 2 點的處理之外補上的做法，在 L1：CI 本身、L1：平台其他、L1：合併交互三列（主會話 12-20 核可）；其餘照已有的規則。

## 8. 風險 × 驗證器

不另定分欄，各列引用原本的規則（上段／下段的判準在 `agents/navigator.md`〈上段と下段〉；規則類的判準在 `tools/rule_paths.json`）。

| 驗證器 | 規則 | 出處 |
|---|---|---|
| 動工前核准 | 使用者（上段宣告、方向、推翻決定、Engine 公開介面）；計畫的模型／檔位併在宣告的核准裡 | 方案 D2；`-1216-merge-when-done` |
| 模型 | 上段的批不用小模型；但上段批裡 low 的定型作業，計畫寫明就可以用小模型 | navigator〈計画が割り当てるモデル〉 |
| 設計審查 | 每批，Opus／high | 第 3 節 |
| 純淨 Code Review | 每批；機構級（Engine 的機構或準此的複雜 Feature）用 Fable，其他用 Opus | navigator〈純粋な Code Review〉 |
| ultracode | 上段、下段都適用；提案者、統合者、敵對式檢查者都是 Opus | navigator〈ultracode の workflow のモデル〉 |
| 敵對式檢查 | 規則類 PR 問「合併」前固定一次（Opus／high）；其他照宣告 | `-1219-rule-pr-and-loop-close` |
| 審查的輪數 | 不設上限，看時間盒 | `-1219-timebox-field-hint-hook` |
| 本機檢查 | 每個 tree | 第 4.1 節 |
| L1（Windows、Linux） | 每 PR | 第 4.2 節 |
| 突變 | 第 4.3 節的三種；人手清單只給宣告的條款（不分上段下段） | `-1217-mutation-principle`；方案 10.3 |
| 合併 | 常設授權四條件；規則類等使用者說「合併」 | 第 5.1 節 |

未定（方案 10.2 第 4 點）：下段的卡能不能只留動工前核准、不經合併前核准頁。現在兩道都留；里程碑時看數據再交使用者。

## 9. 里程碑

- **觸發**：搬 master 這類大合併之前，或每合併 **23 個改程式的 PR**，先到者觸發（方案 10.5；23 取自 10.1：最近 30 個 PR 裡改程式的是 23 個，約 7 天）。`tools/merge_step.py milestone` 數，從 `tools/milestones.json` 最後一筆的 commit 起算；第一筆是 #539（`59df6e32c`）。
- **報告**（下面都要有才算完成；完成時主會話在 `tools/milestones.json` 追加一筆）：
  - 快照 commit；
  - 校準的數字：漏抓率、本機檢查 hook 的三個數、降級次數、時間盒超時次數；`tools/pr_timing.py` 重算 10.1 的環節耗時與 token（10.6），比較調整前後同類 PR 的中位數；「審查 token ÷ 實作 token」；
  - 突變全量（方案 10.2 第 3 點、10.8；漏抓率靠它對答案），存活開修正卡；降級記「突變未跑」的 PR 核對有沒有補跑。先把全量的存活分類完再算漏抓率：`ledger.py miss-rate` 印出 `no rate` 時數字不算數（有漏抓時結束碼也是 1，那時數字有效）；產生快照（`ledger.py snapshot`）要帶 `--previous`；
  - 機制台帳逐列清點：每列只能是留、提退役、改條件（`-1220-mechanism-ledger`；〈後續小事〉「機制台帳的清點流程」第 (1) 件）。既有的規則或機制碰到時，補進台帳（同一列第 (3) 件）；
  - 〈後續小事〉逐列清點：每列只能是已完成（寫 commit）、改期（寫新的觸發條件）、不做（寫理由）；
  - 問使用者一次：這一輪哪裡最慢、最煩（10.7 補充 5，不做問卷系統）。
- **退回**（數字超過門檻 → 動作，交主會話）：漏抓率 > 0 → 調高上限係數；L1 仍失敗在本機檢查該抓的類 → 查檢查內容的洞；降級次數多 → 檢討主機的可用性；時間盒超時多 → 看估時方法。
- **退役**：機制台帳（`harness-mechanism-ledger.zh-Hant.md`）每列的退役條件在里程碑時看。例：時間盒提示連續兩個里程碑超時率 < 10%（樣本 ≥ 10）就退役提示的部分，欄位與規則留著；退役由主會話在報告裡提、使用者定。
- 流程文件本身也是校準的對象：每個里程碑看哪一環變慢，對應改這份。

## 10. 合併順序與相依

出處：方案第 2 節〈先後〉、10.2 第 2 點（「合併順序與相依」）、10.5 第 1 點。

- 改同一檔的規則類 PR 不並行。
- 改 `tests/common/mutation/container_run.py` 的批不並行（突變三批：`mutation-cost` → `mutation-ledger` → `mutation-select`）。
- **改名排前面**：命名、路徑、namespace 這類機械式的統一，排在會往上疊程式的批次之前；這類卡的 brief 要包含「立機械可判的規則或守衛」，並寫明規則放在哪（使用者 11-22：越晚影響範圍越大，只改名不立規則，之後的卡又會寫回舊樣子）。
- **大任務拆成幾份時先立統合**：先寫統合那一份（定層與歸屬、跨份的關聯表：每條寫哪份定、哪份等、會改到誰的介面；改基盤公開介面的項目一律在統合定）；子份以統合為準並發寫，發現新關聯回報統合；子份的宣告開頭引用統合的關聯表；最後所有份一起送檢查，專找「每份都說是別份負責」的縫（`v8-arch-gyo2-boundary-split-integrator-first`）。
- 一張卡要等另一個 PR 時，宣告寫「依賴 #N」；等的那個合併後，主會話照第 5.3 節第 10 步通知。

## 11. 工具與環境

- `cmake`、`ninja`、`gh` 不在 Claude 的 Bash 的 PATH 上，用絕對路徑（它們只經 `~/.zshrc` 加進 PATH，Claude 的 Bash 不載入）。
- 等背景任務不輪詢：不寫 `until`／`sleep` 迴圈；背景任務結束會自動通知。harness 通知不到的外部狀態，用一個有上限的等待（使用者 11-29）。派子代理時把這句寫進交代。
- 證據與本機產物放主 checkout 的 `build/evidence/<批次>/`（git 不追蹤），不放 home；正式文件只寫結論、數字與證據的所在（使用者 10-31：證據不上 GitHub，也不放 home）。
  - 工作樹會話裡，Write 工具寫主 checkout 的路徑會被 hook 擋，`build/evidence/` 這類未追蹤位置改用 shell 寫，並在 PR 說明註明。
  - 暫存區或 side-session-notes 裡的草稿、審查結果，只要正式文件拿它當出處，就先複製進 `build/evidence/<批次>/`，文件寫機器與路徑（可加 SHA-256），拿不到的原始輸出寫「未保存」；文件不寫「原稿在暫存區」。
- Linux 主機：只經 `docker --context gyo-linux`，不 SSH、不 bind mount、不 `--privileged`、不掛 docker.sock；映像、容器、volume 名稱以 `gyo-` 開頭；不碰使用者原有的映像、容器與 volume。突變重跑由主會話排順序，各卡等通知才開；同時只有一個 seed，開跑前當場確認沒有別的 seed、CPU 合計 ≤ 16（12-16 起的排隊規則）。本機檢查的 Linux 段另有自己的鎖與讓位規則（`build/ci/local/local_check.py` 的 `Host`）。
- 讓電腦休眠前，逐卡用 `get_session` 確認沒有在跑（11-17 把正在寫宣告的卡中途休眠；看清單的狀態或卡片上一則回報不夠）。
- **實機場次**（Windows、Linux 實機、LAN）：每台機器一支腳本，包辦啟動、探測、收 log 與打包；交出前每條命令都在本機實際跑過（127.0.0.1 或合成環境）。程式與資產事先放好，不假設現場有網路；伺服器公告的位址不自動選，列出所有網卡讓使用者確認和 Client 同網段（10-29 lan15：現場離線，缺包、命令當場失敗）。
- **重負載的本機量測**（吃滿 GPU 或大量記憶體）：開跑前告訴使用者要跑什麼、多久、機器會不會變慢，取得同意或請他選時段，宣告也寫明對機器的影響與時段；先用小量試出單位成本再定總量；失敗後不立刻重試同一個重負載（11-07 km² 預覽量測讓整台機器卡死）。
- **在 Mac 上建置**（`v8-arch-gyo2-1222-feature-card-mac-builds`，`-1223-standing-open-archive-mac` 擴大到所有卡）：核准動工就包含首次建置、增量建置、該卡動到的產品或工具的測試、push 前的本機檢查；同時最多一張卡做大型建置，由主會話排；使用者說「先停」就停。起遊戲視窗、全量測試、下載仍先問。建置時設 `CMAKE_BUILD_PARALLEL_LEVEL`：只給 `ninja -j` 時，DXC 的子建置會用滿全部核心。
