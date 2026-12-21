<!-- batch: v8-arch-gyo2-harness-cold-store -->
# 合併前核准頁：冷庫（`v8-arch-gyo2-harness-cold-store`，#559）

宣告：`harness-cold-store-declaration.zh-Hant.md`（主會話 12-21 核准；實作時的修訂寫在 §2.1、§2.5、§3）。dev_log：`docs/dev_logs/2026_12_21_gyo2_harness_cold_store.zh-Hant.md`。
規則類 PR（`python3 tools/merge_step.py rule-class` 結束碼 3，檢證者 12-21 實跑）：使用者看過第 1 節兩樣、問「合併」前的敵對式檢查做完之後，使用者說「合併」才合併。

## 1. 給使用者看的兩樣（方案 10.9 完成條件）

試走在 master `d2b03cb9d` 的一次性 clone 上做，沒有進 repo：先用 `migrate.py mark` 替名單草稿的 938 份補標記並 commit，再用 `migrate.py move` 一次搬完。代號是草稿的暫定代號，正式的代號由圖書管理員定。輸出全文：主 checkout `build/evidence/v8-arch-gyo2-harness-cold-store/trial-lookup.txt`。圖書管理員定案後的名單（移 950）也試走過：`migrate.py` 直接讀得了，搬走的檔與代號都和名單一致（`trial-final-move.txt`）。

### 1.1 索引的格式：`docs/cold-index.tsv`

第一行是欄名，之後每份文件一列，欄位以 tab 分隔：批次代號、原路徑（repo 根目錄起）、移除前的 `HEAD`（40 字）。只由腳本追加，不手改。

```
batch	path	commit
old-architecture-plans-audio	docs/architecture/plans/audio/CONTROL.md	117a7442dff64fd24d8ef49056a08ea08a4c1c55
old-architecture-plans-audio	docs/architecture/plans/audio/PLAN.md	117a7442dff64fd24d8ef49056a08ea08a4c1c55
old-architecture-plans-big-map	docs/architecture/plans/big-map/engine-format.zh-Hant.md	117a7442dff64fd24d8ef49056a08ea08a4c1c55
v2-animation-profile	docs/architecture/target/v2/animation-profile-declaration.zh-Hant.md	117a7442dff64fd24d8ef49056a08ea08a4c1c55
2026_12_04_gyo2_unarmed_punch	docs/dev_logs/2026_12_04_gyo2_unarmed_punch.zh-Hant.md	117a7442dff64fd24d8ef49056a08ea08a4c1c55
```

試走的規模：938 列，123 KB，`move` 約 1 秒。

### 1.2 一次 `cold_lookup` 的實際輸出

```
$ python3 tools/cold_lookup.py docs/architecture/plans/audio/PLAN.md --lines 6
# old-architecture-plans-audio docs/architecture/plans/audio/PLAN.md @ 117a7442dff6
<!-- batch: old-architecture-plans-audio -->
# 音效（GYO::Audio）：批次計畫

更新：2026-10-31。**狀態：已核准（2026-10-30）。** 2026-10-31：範圍的「做」與「不做」各加註控制層重建（[CONTROL](CONTROL.md)）移入的項目；其餘不變。 標「待決定」的地方對應 [HANDOFF](HANDOFF.md) 的代號；6 項全部照建議核准（HANDOFF「決策紀錄」），本文依建議寫成，內容不變。

page 1/38
$ python3 tools/cold_lookup.py --check docs/architecture/plans/audio/PLAN.md docs/architecture/target/v2/card-flow.zh-Hant.md docs/architecture/plans/audio/no-such.md
docs/architecture/plans/audio/no-such.md
（結束碼 1：搬走的 PLAN.md 與工作樹的 card-flow 都算有效，只報出兩邊都沒有的路徑）
```

## 2. 驗收與突變

- 驗收 1～4：全部通過（dev_log〈驗收〉）。驗收 1 的讀法照宣告 Q3，主會話同意：獨有字串用 `rg`、`git grep` 找命中 0，檔名用 Glob 找命中 0，用 Grep 找檔名只命中索引那一列。這是把字面修正回方案原意，不是放寬。
- 條款突變 `tests/common/ci/cold_store_mutations.json`：**25/25 killed**（敵對式檢查處置後的第四輪，Mac；`mutations-run4.txt`）。
- 改判定的檢證（`merge_step cold-store`）：檢證者 Opus／high 確認五點全部成立，沒有放寬的面。

## 3. 審查與處置

報告（含檢證者）在主 checkout `build/evidence/v8-arch-gyo2-harness-cold-store/`（使用者定：合併前由主會話從本卡工作樹複製過去）。

### 3.1 設計審查（Opus／high；blocker 0、should 2、nit 7）

| # | 指出 | 處置 |
|---|---|---|
| D1 | 驗收 1 的測試沒守住「印出原內容」：讓 lookup 丟掉第一行，測試照樣全過 | **修**：新增測試，把全部頁接起來和原檔逐行比對；新增突變 `cs-lookup-drops-line` |
| D2 | `move` 開頭的索引格式檢查不在宣告裡，也沒有測試，是防手改的守衛 | **修**：拿掉（AGENTS §3）。壞掉的索引由讀取端報錯 |
| D3 | 寫入只擋 `\t`、`\n`，讀取卻用 `splitlines()`，另有 8 種字元也會被當成換行 | **修**：讀取改成只在 `\n` 切行、去掉行尾的 `\r`。新增測試與突變 `cs-index-splitlines` |
| D4 | 從工作樹讀標記，記下的卻是 `HEAD` 的 commit（和純淨 #4 同一件事） | **修**：用 `git grep … HEAD` 從 `HEAD` 讀標記。新增測試與突變 `cs-marker-from-worktree` |
| D5 | 用代號查時不列較早的 commit，用路徑查時會列 | **修**：兩種查法一致，都列。新增突變 `cs-batch-earlier-hidden` |
| D6 | `known()` 每檢查一條路徑就重讀一次索引（和純淨 #2 同一件事） | **修**：`--check` 只讀一次 |
| D7 | 去重是多餘的 | **修**：拿掉 |
| D8 | 宣告寫「驗收 3 用 fixture 的引用掃描」，測試卻是直接把路徑傳進去 | **修宣告**：改寫成「直接傳路徑」。從文件抽路徑的規則照 Q1 A 不做成工具 |
| D9 | 核准頁還沒寫；證據不在主 checkout | 本頁；證據位置等使用者定 |

### 3.2 純淨 Code Review（Opus／high，工具，不是機構級；blocker 0、should 2、nit 7）

| # | 指出 | 處置 |
|---|---|---|
| 1 | `merge_step cold-store` 只收一個代號，`move` 收多個 | **修**：參數改成 `nargs="+"` 原樣轉給 `move`，測試改用兩個代號 |
| 2 | `known()` 用 `exists()`：未追蹤的本機檔也算有效，跳出 root 的路徑也算有效；每條路徑重讀一次索引 | **修**：只算 tracked 的檔與資料夾，加上索引裡的路徑，結果和機器無關。跳出 root 的路徑本來就不在這個集合裡，不另寫檢查。新增測試與突變 `cs-known-untracked` |
| 3 | 測試把 40、41 與 `## 現況` 寫死 | **修**：改從 `local_check.SETTINGS` 讀 |
| 4 | 選檔、記下的 commit、內容一致性三者沒有綁在一起；寫入中途失敗會留下一半暫存的狀態 | 前半**修**（同 D4）。後半不改：`git rm` 之後還會失敗的只剩索引寫入與 `git add`，這時暫存區照樣看得到；另寫回滾就是替罕見的環境錯誤加守衛 |
| 5 | `cold_lookup` 的 CLI 是旗標加手寫的互斥判斷，`--check` 模式會默默忽略 `--page` | 不改：介面是方案 10.9 定的 `cold_lookup.py <代號或原路徑>`；改成子命令會讓已寫進 card-flow 與方案的呼叫方式變掉 |
| 6 | `INDEX` 與 `origin/master` 寫死 | 不改：兩者都是方案定的固定值。改成選項只會多一個能繞過「commit 在 master 上」的開關 |
| 7 | 測試的 git repo fixture 重複 | 不改：要動別批的測試檔，不在本批範圍；交後續的清理時再看 |
| 8 | `rg` 的斷言只在有 `rg` 的機器上跑 | **修**：拆成獨立測試，用 `skipUnless` 寫明理由。`rg` 的實測記在 dev_log（一次性 clone） |
| 9 | `cs-status-limit-off` 改的是 `local_check.py`，卻放在冷庫的清單裡 | 不改：清單以批次為單位（先例：`harness_hooks_mutations.json`），這條守的是本批的驗收 4 |

### 3.3 檢證者（Opus／high）

五點全部成立。附帶的觀察與處置：
- dev_log 寫「殺既有突變的測試 case 本批沒有改」說得太絕對（`test_a_missing_cold_store_is_skipped` 正是殺退役那條的 case）→ **修**。
- `harness-process-doc-declaration.zh-Hant.md:58` 還寫著舊行為（工具不存在就跳過、結束碼 0）→ 不改：那是已結束批次的歷史紀錄。交主會話與圖書管理員判斷要不要加註。
- `--root` 不存在時，`main()` 在同一個行程內會丟出例外而不是回 1（命令列結束碼仍是 1）→ 不改：符合「錯誤＝非 0」。

### 3.4 問「合併」前的敵對式檢查（Opus／high，只給成果物與元要求；blocker 1、should 4、nit 3）

| # | 指出（實跑） | 處置 |
|---|---|---|
| 1 blocker | `git rm` 把路徑當成 glob：有標記的 `a[1].md` 會連帶刪掉沒標記的 `a1.md`，而且索引沒有它的列 | **修**：改用 `git --literal-pathspecs rm`。新增測試與突變 `cs-rm-glob-pathspec`（repo 現有的 md 檔名沒有含 `[]*?` 的） |
| 2 should | sparse checkout 下 `git rm` 只刪一部分，結束碼 1，但已經動了東西 | 不改：repo 不用 sparse checkout；失敗時結束碼 1，`git status` 看得到。為一種不用的環境加檢查，等於守衛 |
| 3 should | 本機檢查的 `marker_pattern` 沒有結尾錨點，結尾有空白的標記檔過得了關卡，卻永遠不會被搬 | **修**：兩邊用同一個判準。`local_check.json` 的 pattern 加 `[ \t\r]*$`（收緊：`-->` 後面接其他文字的，改成報出來），`cold_store` 比對前去掉結尾的空白。新增測試與突變 `cs-marker-trailing-blank`、`cs-marker-pattern-unanchored`。repo 現有的標記全部符合新的 pattern |
| 4 should | 索引缺最後的換行時，追加的第一列會接到上一列後面，整份索引讀不回來 | **修**：追加前先補上換行。不恢復 D2 拿掉的格式檢查（補換行是寫入方的正確性問題，不是防手改）。新增測試與突變 `cs-append-unended` |
| 5 should | 「判斷不了 HEAD 在不在 origin/master 上」這個分支沒有測試與突變 | **修**：新增「沒有 origin/master」的測試與突變 `cs-cannot-tell-passes` |
| 6 nit | `--root` 指向子目錄時會搬錯檔 | 不改：合併步驟與預設 `--root` 都是 repo 根目錄；為誤用加守衛違反 AGENTS §3 |
| 7 nit | 讀 `git grep` 輸出用 `splitlines()`，無關的檔名含 U+2028 時任何批次都搬不了 | **修**：改成只在 `\n` 切行（和 D3 同一個定義）。新增測試與突變 `cs-grep-splitlines` |
| 8 nit | 非 UTF-8 的 locale 下，非 ASCII 檔名搬不動（失敗是安全的） | **修**：讀 git 輸出固定用 UTF-8（主平台有 Windows）。沒有測試：同一個行程裡換不了 locale |

## 4. 還沒做的事

- 本機檢查與 L1：`e4c0e3c36` 本機檢查（含 Linux 段）通過；L1 第 1 輪 run 50732477196 的 windows-x64 失敗 1 條，原因是測試 fixture 的換行（Windows 文字模式寫成 CRLF、runner 的 autocrlf 在 commit 時轉成 LF），不是工具的錯，已修（dev_log〈L1〉）。修正後的本機檢查與 L1 結果寫在 PR 留言。
- 一次性搬家：草稿的拿不準有 62 份，超過 20，停止條件觸發，交給圖書管理員。圖書管理員已定案（移 950、留 312）。本 PR 不執行搬家；#559 合併後由主會話排時間。

## 5. 要使用者決定的

- 第 1 節的兩樣（索引格式、`cold_lookup` 的輸出）。
