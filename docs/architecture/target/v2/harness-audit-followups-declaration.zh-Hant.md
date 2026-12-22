<!-- batch: v8-arch-gyo2-harness-audit-followups -->
# 事前宣告：harness 審核的後續（`harness-audit-followups`，2026-12-22）

狀態：**已核准動工**（主會話 2026-12-22，依據 `7d45441fd`，Q1-A）。master `8c56e1784`。規則類：合併等使用者說「合併」。屬底層（harness）。

**核心**：做成程式的都對得上，出問題的都是靠記得去做的。讓該做的事有地方寫、有東西提醒，過時的文件不留在工作樹裡。

## 1. 要改的

| # | 改什麼 | 改在哪 |
|---|---|---|
| 1 | 核准頁加必填的一項：規則類 PR 的敵對式檢查，寫對象 commit、結論、處置；檢查後又改了程式的，寫改了什麼、有沒有再看。沒有這一項不可以問「合併」 | card-flow 4.7；5.1 的「結果附在 PR 上」改成指到 4.7 |
| 2 | 合併前印出沒有分類的突變結果（第 2 節） | `tools/merge_step.py`；card-flow 5.3 第 1 步加一句 |
| 3 | 時間盒的啟動步驟：填了時間盒的 brief 或宣告附 `start`、`stop` 兩條指令，在卡片的工作樹跑；只限查問題、量測、修補，實作不用 | card-flow 2 只指到 4.4，指令寫在 4.4；機制台帳那一列加「啟動過幾件」 |
| 4 | 方案搬冷庫的準備（第 3 節） | card-flow :4、:94、4.3、4.5；`tools/pr_timing.py` 檔頭；方案第一行加標記 |
| 5 | HANDOFF :37「改了方案 :141、:178」旁加更正：當時沒有改到，現行做法見 `tests/common/mutation/README.md`〈選択〉。原句不動 | HANDOFF |
| 6 | `Records.built()` 的檢證五點（dev_log 已寫過，在冷庫） | 機制台帳文件段那一列；程式不改 |
| 7 | 先把全量的存活分類完再算漏抓率，~~`miss-rate` 結束碼非 0 時數字不算數~~ → 印出 `no rate` 時不算數（修訂 1）；產生快照要帶 `--previous` | card-flow 9 |
| 8 | `leftovers` 結尾印出因為有未合併 commit 而跳過的批次代號；`rule-class` 改讀 master 的紀錄時，註明讀的是哪一版、工作樹沒有含它。結束碼都不變 | `tools/merge_step.py`；card-flow 5.3 第 13 步補「漏的是冷庫時」那一句 |
| 9 | 功能卡在 Mac 上建置的通則，加上設 `CMAKE_BUILD_PARALLEL_LEVEL`（只給 `ninja -j` 時，DXC 的子建置會用滿核心；背包 UI 卡實測，本卡沒有重量） | card-flow 11 |
| 10 | **已經做了**：帳本拆三個 Resource 在 #512（`5624c05d7`），現行程式是 `ItemRequestRecord`、`ItemInbox`、`ItemOutbox`。不拆列，在批次表 :195 標完成 | 批次表 |
| 11 | 低項 37 條：這次改 3、隨方案搬走 7、交別處 4、不改 23 | 見下 |

第 11 項要改的三條：刪掉 card-flow 5.1 的 5 個 PR 實例（已過時，規則本文不靠它）；card-flow :86 補上 draft 也跑 job `catalogs`；機制台帳 Linux 段補上已量的熱 283 s、冷 1844 s。

審核的中項 H-M1 沒有列進那 5 項，這次一起改：card-flow :80 寫本機檢查「由 hook 保證一定被跑」，實際上關卡只提示、不擋。

## 2. 突變分類的檢查怎麼接

新的子指令 `python3 tools/merge_step.py unclassified --branch <PR 的分支>`，呼叫 `ledger.py unclassified --branch`，原樣印出它的輸出。

| `ledger.py` 的結束碼 | `merge_step.py` | 主會話做什麼 |
|---|---|---|
| 0 全部分類 | 0 | 繼續 |
| 1 有未分類，而且 stderr 是空的 | 3 | 對照核准頁；真的沒分類就退回卡片 |
| 2 沒有台帳或讀不懂 | 1，印出原因 | 看分支名對不對、核准頁有沒有寫「沒有突變」或「突變未跑」；都對得上才繼續 |
| 1 而且 stderr 有字（工具壞掉也是 1） | 1 | 工具出錯，不是判定 |

- **只印出、不擋，和 `rule-class` 分開**，同主會話的傾向。用新版 `ledger.py` 對現有 8 個台帳分支實跑：5 個 0、3 個 1，其中 2 個是已合併的 #558（1 條）與 #579（11 條）。只改文件的 PR 本來就沒有台帳。現在就擋會擋到這些；合併條件「突變已分類」照舊，由主會話判。
- **抓不到的**：它看的是台帳裡最新的結果，不知道該跑的有沒有跑完，也不知道結果是不是 PR 最後的 commit。這兩件照舊看核准頁。
- **依賴 `mutation-tool-fixes` 先合併**：現在 master 的 `ledger.py` 分支名打錯也回 0。單元測試用假的 `ledger.py`，可以先寫；合併後再實跑。

## 3. 方案（`harness-adjustment-proposal`）

全部引用逐處列在證據目錄 `proposal-references.md`。card-flow 有 30 行引用它，28 行只是出處，不用改：把 :4 對「方案」的定義改成冷庫的查法，節號就都還查得到。

仍有效、但只寫在方案裡的規則有四條（修訂 1 再加三條），搬到現行文件：
1. 突變只在主機連不上或磁碟不足時可以記「未跑」，排隊不算（4.3）。
2. 帶 `guards` 的條目存活，不論哪一份宣告的，都當條款缺口在同一個 PR 補（4.3）。
3. HANDOFF 的決定列不進冷庫；指向已搬走檔案的引用不改寫（4.5）。
4. 常駐文件超過上限時拿掉一項，不靠縮短字句（機制台帳）。

`tests/common/mutation/` 的註解也引用方案的節號，那裡不能動；數字都已在程式與 `select.json`，不影響執行，登記一列〈後續小事〉。合併後由主會話跑 `cold-store v8-arch-gyo2-harness`。

## 4. 要主會話判的

**Q1**：`harness-rule-effect.zh-Hant.md`（規則對照的整理）是同一批的報告，也沒有標記。A：一起標、一起搬。B：留著。**建議 A**：它是 12-17 的統計，沒有規則；引用它的只有方案、決策紀錄與封存的 HANDOFF。

## 5. 分工、驗證、停止條件

- **上段**（動到驗收的流程）。實作是本卡，Opus 5.6／high；設計審查、純淨審查（Tool，用 Opus）、問「合併」前的敵對式檢查各一次，Opus／high。
- **先寫會失敗的測試**：`leftovers` 印出跳過的批次、`rule-class` 註明讀的版本，加在 `test_merge_leftovers.py`；`unclassified` 的四種對應加在 `test_merge_step.py`。每項至少一條條款突變，加在 `tests/common/ci/` 的清單。判定沒有放寬。
- **card-flow 不變長**：現在 306 行、41803 bytes。加的約 5 行，刪掉實例 9 行；改前改後的數字寫進 PR 說明。
- **不碰**：`tests/common/mutation/`、`.github/`、AGENTS.md、`agents/`、`build/ci/local/` 的程式。
- **停止條件**：增刪超過 800 行（預估 400～500，含本宣告）；card-flow 改完比 306 行長；要動「不碰」的檔；`mutation-tool-fixes` 合併時 `unclassified` 的結束碼和第 2 節不同。

## 6. 修訂 1（2026-12-22，審查與主會話的追加）

- **第 7 項原文是錯的**（設計審查 blocker）：有漏抓時 `miss-rate` 也回 1，照原文做，漏抓率大於 0 的數字會全部作廢。改成看有沒有印出 `no rate`。
- **方案裡再搬三條**（設計審查）：本機檢查降級沒檢到的部分要列在核准頁；「突變未跑」的 PR 在里程碑核對有沒有補跑；既有的人手突變條目不刪，等里程碑看漏抓率再判。
- **主會話追加：`leftovers` 與 `rule-class` 的測試太鬆，有六種改壞測不出來**。六種都補測試，各加一條突變：`git grep` 失敗、結尾印的 commit、併進別的 PR 的 PR、封存檔的樣式、`--head` 的預設值、錯誤訊息的原因（主會話靠它知道要修哪份文件，所以也守）。一列記多個 PR 的代號只認第一個號碼，寫進 `merge_step.py` 的說明，不改程式。
- **`unclassified` 用真的 `ledger.py` 再測一次**（純淨審查）：現在的測試用假的，分支沒有台帳時真的 `ledger.py` 在 master 上仍回 0。等 `mutation-tool-fixes` 合併、跟上之後加，順序錯了測試就會失敗。
- **`ledger.py` 的 1 變寬**（主會話 2026-12-22 轉告，`mutation-tool-fixes` 還沒合併）：只有「不知是否乾淨」的結果時也回 1，舊執行器寫的台帳都會這樣。第 2 節的對應不變，`merge_step.py` 照它的輸出原樣印、不自己再判；合併後用真的程式實跑，確認分得出是存活還是不知是否乾淨。
- **`unclassified` 再印「跑完突變之後又改了什麼」**（主會話 Q13-A）：回 0 只代表台帳裡的結果都判過，不代表要合併的 commit 跑過。加必填的 `--head`；每個 commit 的筆數照 `ledger.py` 轉印，再印最新有結果的 commit 到 head 之間，這個 PR 自己改的產品與測試檔（列名），跟上 master 帶進來的只報件數。只印出、不影響結束碼，也不要求 head 上每條都有結果。舊紀錄沒有 `clean`，寫一句說明，不遷移、不加例外。限界：最後一次只補跑幾條時，也算「最新」，要看上面各 commit 的筆數。
- **使用者的新常設授權寫進 card-flow**（`v8-arch-gyo2-1223-standing-open-archive-mac`，2026-12-23，原話「等等現在開卡為何都需要我確認了」「照建議，封存、刪分支和 Mac 建置都放手」）：第 5.3 節第 9 步（直接開卡）、第 6 節（直接封存、刪已合併的遠端分支）、第 11 節（Mac 建置擴大到所有卡）。這是放寬使用者自己的關卡；仍要問的集中列在第 5.1 節最後一項，原本那句「封存仍由使用者定」一起改掉。全量測試保留先問：原通則有這一項，新決定沒有說要放掉。
- 不在這次做：`ledger.py` 改用專屬的結束碼、`merge_step.py` 原有的三個小問題，登記〈後續小事〉。

證據：主 checkout `build/evidence/v8-arch-gyo2-harness-audit-followups/`（`low-items.md`、`proposal-references.md`、`unclassified-probe.txt`）。查證用了時間盒 2 h，沒有超時。
