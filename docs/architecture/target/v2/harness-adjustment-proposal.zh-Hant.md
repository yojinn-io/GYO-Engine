<!-- batch: v8-arch-gyo2-harness -->
# harness 調整方案（`v8-arch-gyo2-harness`）

「任務卡」harness 調整，2026-12-17。上層：GYO2 重建主會話（架構師）。

**狀態**：**修訂 3（12-19）：使用者否定逐項提問，改成主會話和本卡一起做全局的開發流程規劃（HANDOFF `v8-arch-gyo2-1219-process-global-plan`），見第 10 節；第 10 節和前面各節不一致時以第 10 節為準。** 之前：整體方案（修訂 2：U1～U5 改由本卡判定，第 6 節；修訂 1 已處置敵對式檢查，第 8 節）。D1～D9 由本卡判定（HANDOFF `v8-arch-gyo2-1217-harness-self-judge`：「你先自己判，完了交給一個subagent做對抗，我最後只看整體方案。」）；U1～U5 也由本卡判定（使用者 12-17：「你先自己訂」）。**實作在 gyo2 搬到 master 之後開動**（`v8-arch-gyo2-1217-harness-after-master`）；在那之前只做不改規則的準備，規則檔與流程文件都不動。第 6 節的判定，使用者看整體方案時可以推翻。第 9 節是整理時用的參考 case（未處理）。

## 0. 出處與讀法

- 輸入：使用者 12-14 的「GYO-Engine gyo2 Harness Engineering 審核與整改方案」（Claude Docs，`v8-arch-gyo2-1217-review-inputs`；以下稱「檢查文檔」，基準 `87eb6df75`）。
- 現況以 `origin/gyo2` `909cf4b49`（2026-12-17）重查。`87eb6df75..909cf4b49` 有 211 個 commit，碰 `AGENTS.md`、`agents/`、`.claude/` 的是 0 個：12-14 之後 harness 核心檔沒變，變的是 HANDOFF 的現況與兩條決定（`-1216-merge-when-done`、`-1217-mutation-principle`）。
- 分類：**已處理**／**部分處理**／**仍成立**／**不成立**。「移交」＝屬「任務卡」gyo2 搬 master 準備（`local_cd4b692d`，PR #529，持有 `.github/workflows/`、分支設定、純代碼審查的 A／B／C 三類）。
- 判準是使用者的兩條方向：AGENTS 只放設計思想、流程與指路，不寫現況；結構或規則不對時先問「該不該存在」，優先拿掉，不加條文去補。檢查文檔的「新增機制」類建議（hooks、生命週期、索引檔、範本）都照這條方向判不做；規則對照裡沒出現**不**當理由（[規則效果表](harness-rule-effect.zh-Hant.md)第 0 節限制 1）。
- 規則對照的整理（觀察版的「第 9 步」）：[harness-rule-effect.zh-Hant.md](harness-rule-effect.zh-Hant.md)。

## 1. 逐條對照

### 1.1 發現（C／H／M／Low）

| # | 檢查文檔的主張 | 現況證據（`909cf4b49`） | 判定 | 處理 |
|---|---|---|---|---|
| C1 | HANDOFF 讀不了、現況停在一個月前 | 現況 12-16 已重寫（`HANDOFF.md:6-35`，3.6 KB），但已過時：表上 #505、#500、#504、#512 標「開著」，實際 12-16～17 已合併（決定列 `-1216-merge-505`、`-1217-merge-500`、`-1217-merge-504`、`-1217-merge-512`）。檔案 1,944,770 位元組、1,449 行、決定表 1,233 列、最長一行 2,750 字。「經過」（`:1274-1442`）停在 11-15；「下一步」（`:1443-1449`）是 11-15 的內容，還寫「照 AGENTS §14.4」。決定表沒有狀態欄。`v2/README.md:6` 仍寫「先讀 HANDOFF.md」 | **部分處理**（現況有寫，根因仍成立） | `harness-handoff-split`（D1） |
| C2 | 驗收規則刪了、流程還在跑 | navigator／gearbox 的 §14 引用 11-30 已拿掉（#391）；「改判定的檢證」五點在 `navigator.md:25` 與批次表 `:34`；`-rule-effectiveness-log` 定停止條件與五點「暫定照做、等整理再定」。仍斷的現行規則檔：`tests/common/mutation/README.md:3,22,53,57,58`、`docs/checkup/README.md:13`、`docs/architecture/README.md:5`（「AGENTS.md and agents/ point here」，實際沒有）、`:64`（舊 AGENTS §7）、`:75`（把 `plans/kernel` 寫成「進行中」）；`effort-gearbox.md:28,39` 指「事前宣言の停止条件」，repo 裡沒有寫法說明。含「§14.4」的行：全 repo 962 行、v2 資料夾 287 行，其餘在 `plans/`、`object_fps_pvp/plans/`、dev_log。11-30 後新增的 v2 文件只有 1 份還寫 §14（`render-pipeline-f-declaration`，12-02） | **部分處理** | 現行規則檔在 `harness-dead-refs` 修；歷史紀錄**不改寫**；停止條件與五點整理後的結論是**留**（規則效果表 2.4） |
| H1 | 所有關卡一樣重 | 常設合併授權 `-1216-merge-when-done`；每日決定列 12-10 52、12-13 33、12-16 25、12-17 6。`navigator.md:73`、`effort-gearbox.md:33` 要求計畫另外確認；AGENTS §4 沒寫常設授權 | **部分處理** | D2 |
| H2 | 合併進 gyo2 後沒有自動 CI | `cross-platform.yml:8-9` push 只有 master | **仍成立**；**移交** | 搬到 master 後開發回到 master，push 觸發恢復 |
| H3 | 突變與 guard 是本地手工，證據不進紀錄 | Linux 主機有可重現工具 `tests/common/mutation/container_run.py`；`-1217-mutation-principle` 把每 PR 縮到改動處，但工具的 `select()`（`container_run.py:89`）仍以檔案為單位、本機靠卡片手選；證據在主 checkout `build/evidence/`（不追蹤），合併前核准頁記數字與 run 名 | **部分處理** | `harness-mutation-select`。突變不進 CI：每條要重建與重跑（PvP 每條 70～95 s，`-1217-mutation-principle`），幾百條就是數小時，超出 L1 的預算；留在 Linux 主機。證據位置不改 |
| H4 | 驗收不驗品質屬性 | workflows 無 sanitizer、fuzz | **仍成立**；**移交** | 搬 master 卡 |
| H5 | AGENTS §3「不加 guard」和實務相反 | 11 支 guard 掃的是寫明的邊界契約（Kernel、OS、plugin 邊界、命名等）；§3 寫的是「不加擋**誤用**的守衛」，設計審查第 4 項（批次表 `:21`）也這樣分。K2／K3 把設計決定藏在 guard 裡，是純代碼審查 C 類 | **不成立**；K2／K3 **移交** | §3 不改 |
| H6 | harness 一半在 repo 外 | AGENTS.md 會被載入（本 session 的 context 有它）——這點**不成立**。在外的：(1) `~/.claude/CLAUDE.md` 的 side chat 規則與架構師／圖書管理員會話的語言規則，是使用者的全域設定，但內容是 GYO 的卡片流程（起因是 GYO 的事件）；(2) 記憶檔裡的 GYO 流程規則；(3) `~/.claude/agents/xhigh-reviewer.md`（`navigator.md:27`）；(4) `~/Code/GitHome` | **部分成立** | (1) 流程文件按名字指過去、不複製（兩處各一份會分歧；全域設定是使用者的）；(2) D7；(3) D6；(4) 是指路，留 AGENTS |
| H7 | 規格編號進程式，抵消純淨審查 | 非測試原始碼 `X-n` 形式 1,263 處、錯誤碼 319 處；測試 1,980 處 | **仍成立**；**移交** | 純代碼審查 C 類；若使用者採納搬 master 宣告的 C4（編號寫進註解），「註解先寫為什麼」屬 AGENTS，由本方案承接（第 6 節 U5，文字在第 3 節） |
| M1 | 常駐內容 82% 是模型與檔位 | 常駐 16,862 位元組，和 12-14 相同；AGENTS 沒有指到現況與流程 | **仍成立** | AGENTS 加指路（經固定入口，D9）；navigator／gearbox 合併重複段 |
| M2 | 冷庫污染 | 23 份舊 HANDOFF 在 22 個目錄（`docs/architecture/plans/` 15、`docs/object_fps_pvp/plans/` 6、`docs/tools/plans/v8/` 2）；dev_log 565 份無索引；v2 資料夾頂層 247 項 | **仍成立**；~~不處理~~ → 依 10.9 處理（使用者 12-19 定） | 見 D8。dev_log 不建索引（檔名與 id 就是查找鍵） |
| M3 | 沒有程式碼 → 權威文件對照 | `docs/architecture/README.md` 最後更新 11-23 | **仍成立**；**不處理** | 新增要維護的對照檔，照使用者方向不加；`docs/architecture/README.md` 的斷參照在 `dead-refs` 修 |
| M4 | 定期健檢停了 | `docs/checkup/` 最後 commit 11-13 | **仍成立** | D5 |
| M5 | 純淨審查者的模型規則自相矛盾 | `.claude/agents/pure-code-reviewer.md:5` `model: fable`，同檔又說 launcher 選；`navigator.md:53-54`、`:107` | **仍成立** | 拿掉定義裡的 `model:`；D3 |
| L1 | AGENTS §3「定期的に」與實務不符 | 「定期」＝整棵樹的純淨審查，12-14 那份就是；每批的是設計審查（批次表 `:11-25`）與需要時的差分純淨審查，是另一層 | **不成立** | §3 不改；每批的審查寫進流程文件 |
| L2 | ultracode 在 repo 裡沒有定義 | `navigator.md:57-70` 已寫 ultracode workflow 的角色與模型；它是會話層的開關（使用者的指令與 Claude Code 的設定），不是 repo 要定義的東西 | **不成立** | — |
| L3 | 決定的 id 沒被用成索引 | id 可 grep，但同主題會撈到互相矛盾的列 | **仍成立**；**不處理** | 不加狀態欄（要逐列維護 1,233 列）。新決定推翻舊決定時在新列寫舊 id（現在多數列已這樣寫），讀者照 id grep 會同時看到兩列 |

### 1.2 「缺失的機制」與整改各步

| 檢查文檔 | 判定 | 處理 |
|---|---|---|
| 第 0 步 STATE＋凍結 HANDOFF＋舊線封存 | 仍成立 | D1；舊線封存不做（D8） |
| 第 1 步 acceptance.md、錨點、範本、§3、模型矛盾 | 部分處理 | 「完成的定義」其實存在，散在批次表〈開卡 brief 的固定項〉（`:27-39`）、HANDOFF `-1210-merge-steps-…`、`-1216-merge-when-done`、記憶。不新增，**搬到一處**（`harness-process-doc`）。錨點腳本、範本不做；§3 不改；模型矛盾在 `dead-refs` |
| 第 2 步 hooks | 不做 | 新增機制（使用者方向） |
| 第 3 步 CI 補洞 | 部分處理 | push、sanitizer、fuzz、斷參照檢查移交；突變選取做進工具；文件園丁＝D5 |
| 第 4 步 有狀態的決定登記 | 不做 | L3 |
| 第 5 步 依風險分級核准 | 部分處理 | D2 |
| 第 6 步 對照表、路徑載入、規格編號 lint | 不做／移交 | M3、H7 |
| 第 7 步 repo 外 harness 進 repo | 部分成立 | H6、D6、D7 |
| 第 8 步 生命週期關卡 | 不做 | 又一層分類要維護（使用者方向） |
| 第 9 步 每條規則 A/B 量效果 | 改做觀察版，**已完成** | 規則效果表；A/B 重放不做（成本高）。這換掉 12-14「先跑第 9 步再定等級」的做法（第 6 節 U3） |

## 2. 批次

上段／下段照 `agents/navigator.md`：本卡改的是全專案的流程與驗收關卡，「判斷できない」→ 全部當**上段**，不用小模型。檔位照 `agents/effort-gearbox.md`：寫成所有會話照做的規則用 high。

```
harness 調整（gyo2 搬到 master 後開動）
├─ harness-rule-log-review     Opus／high   ｜規則對照整理 → 已完成（準備）
├─ harness-dead-refs           Opus／medium ｜斷參照、模型矛盾、D3 條文、斷參照掃一次
├─ harness-mutation-select     Opus／high   ｜突變選取照新原則做進工具＋三件清單修正
├─ harness-mutation-cost       Opus／high   ｜分段按檔裝箱＋ccache＋編譯失敗樣本移出 configure＋建置設定傳遞（研究 #538 §3.3；§2.2；10.5）
├─ harness-mutation-ledger     Opus／high   ｜結果台帳＋killed_by＋校準用的快照（10.8；rolling 已拿掉）
├─ harness-resident-trim       Opus／medium ｜navigator／gearbox 合併重複段、刪過渡條款、D2 兩行
├─ harness-process-doc         Opus／high   ｜流程收到一處＋經固定入口指路
├─ harness-handoff-split       Opus／medium ｜HANDOFF 拆開（D1；和主會話約時段）
└─ harness-cold-store         Opus／high   ｜cache／熱庫／冷庫（冷庫＝git 歷史＋索引，10.9）
```

| 代號 | 實作者 | 審查者 | 檢證者 | 估時 | 停止條件 |
|---|---|---|---|---|---|
| `harness-rule-log-review` | 本卡 Opus／high | 敵對式檢查 Opus／high（第 8 節） | — | 已完成 | — |
| `harness-dead-refs` | 本卡 Opus／medium | 主會話讀 diff | — | 2 h | 斷參照的正確指向要改規則意思才能寫通（不是單純換節號）→ 停，交主會話 |
| `harness-mutation-select` | 本卡 Opus／high | 設計審查 Opus／high（批次表每批固定一步）＋純淨 Code Review Opus／high（工具，非機制級，D3） | Opus／high：重放 #510、#505、#521、#392，逐類說明舊選、新不選的突變仍被什麼守住（改判定的檢證）；必含 #392 的 `gh-linear-flag-not-pushed`、#505 的 4 條（`kr-restore-no-maintain` 等）；#474 的 `pvp-stash-placer-drops-contents`、`pvp-i4u-stash-slot` 在對不到的狀態下必須報錯；反例逐類各一（獨立 helper、golden／fixture、刪除或改名的案例、command 型、包裝函式定義的目標、沒有 target 的清單、`find` 對不到與對到兩處；`origin/HEAD` 不存在時 `plan` 報錯） | 8～10 h | (1) 重放時上面任一條已知該選的沒選到 → 停；(2) 新選取比舊的多出一半以上（#392 以外）→ 停，交主會話看取捨；(3) 要改 runner 的判定（killed／stale 的意思）→ 停（改判定） |
| `harness-mutation-cost` | 本卡 Opus／high | 設計審查 Opus／high＋純淨 Code Review Opus／high（工具，非機制級） | Opus／high：同一份子集（例：game 的 `PvpWorld.cpp`＋`ClientWorld.cpp`＋一個 header，約 100 條）新舊各跑一次，每條結果相同，記錄 segment-h | 3～4 h＋configure 重跑那一步 4～6 h（§2.2；換 linker 建議不評估，待使用者定） | 任何一條結果不同 → 停（這批不改判定；configure 那一步改 11 條突變的 `command`／`expect`，照改判定的檢證）；對照成熟方案後發現移到測試階段會改樣本的契約 → 停，交主會話；ccache 在 Linux 主機的快取 volume 要超出主會話排定的 CPU／磁碟 → 停，交主會話 |
| `harness-mutation-ledger` | 本卡 Opus／high | 設計審查 Opus／high＋純淨 Code Review Opus／high | Opus／high（12-20 照 10.8 改寫；原本的「因 key 失效被選到」屬 rolling，10.8 已拿掉，敵對式檢查第 2 次 B4）：用 `b910406cc` 的健檢結果寫出第一份快照，`snapshot.jsonl` 只有穩定欄位、依 (`catalog`, `id`) 排序；拿 #527 重放一次 select，第 3 種改用 `killed_by` 交集後，選到的仍包含原本選到、且當時殺得掉的突變（逐條列出差異）；漏抓率用一次假的里程碑資料算得出來 | 8～12 h | 台帳欄位要改 `-1217-mutation-principle` 以外的判定 → 停，交使用者；快照超過 10.8 的停止條件 → 停 |
| `harness-resident-trim` | 本卡 Opus／medium（只合併、刪除，不寫新規則） | 主會話 | — | 1.5 h | 合併時發現兩處意思不同、要選一邊 → 停，交使用者 |
| `harness-process-doc` | 本卡 Opus／high | 主會話；圖書管理員（固定入口） | — | ~~4 h~~ 18～26 h（12-20 重估，見下面「12-20 的現況與重估」） | 搬來的條文之間互相矛盾、或和改過的 AGENTS 矛盾 → 停，列出交主會話 |
| `harness-handoff-split` | 本卡 Opus／medium（`git mv` 部分 low） | 主會話（HANDOFF 的寫入者） | — | 2～3 h | 約好的時段內主會話仍有寫入、merge 有衝突 → 停，重約時段 |

**12-21 的現況與重估**（`harness-process-doc` P8；上面的樹與表是 12-19 的計畫，留作出處。之後以這裡為準：樹記實際進度，表照流程文件 `card-flow.zh-Hant.md` 第 8 節寫審查與驗證）：

```
harness 調整（先後照 10.5）
├─ harness-rule-log-review   已完成
├─ harness-dead-refs         已合併 #546
├─ harness-hooks             已合併 #545、#548（hook-redirect）
├─ harness-resident-trim     已合併 #550（12-21）
├─ harness-handoff-split     已合併 #551（12-21）
├─ harness-process-doc       已合併 #549（12-21；P1～P3、P5～P8）
│  └─ process-doc P4         pr_timing.py＋token，另一個 PR（不是規則類，常設授權）     4～6 h
├─ harness-mutation-cost     未開始，宣告先交主會話                                     12～18 h
├─ harness-mutation-ledger   未開始                                                     10～15 h
├─ harness-mutation-select   未開始                                                     14～20 h
└─ harness-cold-store        未開始                                                     8～12 h
```

| 代號 | 規則類 | 實作者 | 審查與驗證（流程文件第 8 節） | 估時 |
|---|---|---|---|---|
| process-doc P4 | 否（Q1） | 本卡 Opus／high | 設計審查 Opus／high；純淨 Code Review Opus／high（工具）；本機檢查；L1；條款突變 2 條 | 4～6 h |
| `harness-mutation-cost` | 是（`tests/common/mutation/`） | 本卡 Opus／high | 設計審查；純淨 Code Review Opus／high；檢證者 Opus／high（同一份子集新舊各跑一次、每條結果相同）；問「合併」前敵對式檢查 Opus／high | 12～18 h |
| `harness-mutation-ledger` | 是 | 本卡 Opus／high | 同上；檢證者照第 2 節的表（第一份快照、#527 重放） | 10～15 h |
| `harness-mutation-select` | 是 | 本卡 Opus／high | 同上；檢證者照第 2 節的表（重放 #510、#505、#521、#392，改判定的檢證） | 14～20 h |
| `harness-cold-store` | 是（`tools/cold_store.py`） | 本卡 Opus／high | 同上；一次性搬家的分類交圖書管理員 | 8～12 h |

停止條件照第 2 節的表與下面的共通條件；各批的宣告另寫。

**重估的依據**（12-21）：
- 已合併的三批（從第一個 commit 到合併的牆鐘，含等 L1、等 Linux 主機、等使用者說「合併」；實際工作時間要等 P4 的 `pr_timing.py` 才量得到）：
  - `resident-trim`：估 1.5 h → 3 h（12-20 重估），牆鐘約 18.5 h，5 個 commit。敵對式檢查 1 輪，改了 1 次判定的範圍。
  - `handoff-split`：估 2～3 h，時段內約 20 min（拆開、新入口、README、dev_log），牆鐘含 L1 約 22 min。
  - `process-doc`：估 18～26 h，牆鐘約 21 h，21 個 commit。範圍追加三次（記憶併入、gearbox 一句、合併步驟的文件段一行），敵對式檢查 3 輪，Linux 本機檢查 3 次（每次約 31 min），另外查出並修掉 Windows `build.ci` 逾時（拆成 18 個 CTest）。
- 共通的增量：規則類的批每批多 **2～3 h**——問「合併」前的敵對式檢查實際都要 1～2 輪才收斂、每輪處置約 1 h，改程式後本機檢查要重跑（Linux 每次約 31 min 機器時間，佔主機時段）。突變三批與 `cold-store` 都是規則類，各加這一段。
- `mutation-cost`：10～15 h＋2～3 h → **12～18 h**（Linux 的機器時間另計：新舊子集各一次、ccache 首次建置約 1 h）。
- `mutation-ledger`：8～12 h＋2～3 h → **10～15 h**。
- `mutation-select`：12～16 h＋2～3 h → **14～20 h**；10.3 合判「高」後選取以改動行的自動產生為主，人手只留給條款（12-20 已算進）。
- `cold-store`：6～10 h＋2～3 h → **8～12 h**；一次性搬家的分類交圖書管理員，等待時間不算。
- P4：原本含在 process-doc 的 18～26 h 裡，拆出來單獨估 **4～6 h**（`pr_timing.py`、token 的讀法、兩條條款突變、本機檢查、L1）。
- 未開始的合計 **48～71 h**（不含審查與 Linux 主機排隊的等待）。

全計畫共通的停止條件：要動 AGENTS §1、推翻使用者決定 → 停，問使用者；搬 master 卡改了 `docs/architecture/target/v2/` 的路徑 → 停，先改本方案的路徑；任何一批超出估時 1.5 倍 → 停，回報。

**先後**：搬到 master 之後，`dead-refs` 先做（D3 條文先生效，後面各批的審查照新條文）；`mutation-select`、`resident-trim` 接著；`mutation-cost`、`mutation-ledger` 依序排在 `mutation-select` 之後（三批都改 `container_run.py`，不並行）；`process-doc`、`handoff-split` 在和主會話約好的同一時段落地。~~全部同一張 PR（#528），分 commit~~（12-20：#528 只放方案；各批的先後與並行以 10.5 開頭為準，PR 怎麼拆由主會話排批次時定）。

**生效時間**（以「宣告核准的時點」為界）：
- 本方案的 PR 合併**之後核准的宣告**照新規則（含新突變選取、流程文件）。
- 合併時已核准、還在做的卡，照它已核准的宣告做完，包括突變的選法（同一張卡不前後混用兩套選取，合併條件 (3) 照宣告寫的那套判）。卡片的工作樹跟上 master 時會讀到新的 AGENTS 與 agents，但流程項目仍以已核准的宣告為準。
- 搬 master 前的 gyo2 健檢用舊的 `changed-files`（搬 master 卡），不受影響。

### 2.1 `harness-mutation-select` 的做法

現在：`container_run.py:89` 的 `select()`，`changed-files` 取「檔案在 diff 裡」或「新加或改過」的突變。

改成新的 scope `change`（預設），取三種的聯集：
1. **改動行上的**：在 head 的 `file` 找 `find` 的行範圍，和 `git diff -U0 base head -- file` 的 head 側改動行相交；只刪不加的 hunk 算碰到刪除點的上下兩行。**`find` 必須剛好對到一處，否則 `plan` 直接報錯、列出突變 id，不略過**（HANDOFF `-1217-merge-474`：#474 的舊挑選腳本遇到對不到的 `find` 就略過，`pvp-stash-placer-drops-contents`、`pvp-i4u-stash-slot` 因此靜默漏選；#474 的腳本已改成報錯）。檢查範圍：`file` 在這次 diff 裡（含被刪或改名）的突變，以及這次新加或改過的突變；沒動的檔案不檢查（上一次動它時已檢查過）。實作時先對全部清單掃一次，現有對不到的列出交主會話，不在這批改寫別線的清單。
2. **新加或改過的**：沿用 `before.get(id) != m`。清單改名時以 git 的 rename 偵測找 base 側的同一份清單，不把整份當成新加。
3. **殺它的測試被改過的**，先求「被改的案例」：
   - 測試原始檔裡被改行所在的 doctest 案例（`TEST_CASE`、`TEST_CASE_FIXTURE`、`SCENARIO`、`TEST_CASE_TEMPLATE`），**head 側與 base 側都算**（刪掉或改名的案例用 base 側的名字）。改在案例外（檔案層 helper、fixture）＝該檔所有案例。
   - 沒有案例的測試檔（共用 helper 標頭、golden、fixture、測試 shader 等）：測試目錄內 `#include` 它（遞移）的測試檔，所有案例都算；非原始碼（golden、fixture、shader）＝它所在測試目標的所有案例。
   - 測試目標的原始檔從 CMake 解析：`add_executable` 加上包裝函式（例：`tests/common/kernel/CMakeLists.txt:38` 的 `gyo_kernel_test_executable`）；**清單引用到、卻解析不出的目標，`plan` 直接報錯**（不默默放寬）。
   
   再選突變：
   - 有 `cases` 的：被改案例在該突變 `target` 的原始檔裡、且名字符合 `cases` 的任一 glob（逗號跳脫照 `run_mutations.py` 的 `case_filters`）。
   - 只有 `target` 的：`target` 有任一案例被改。
   - 有 `command` 的：`{exe:NAME}` 當作 target，`--test-case=`／`-tc=` 當作 cases；`ctest -R` 的樣式比對測試名稱；`command` 裡的 repo 路徑有改也選。
- 「只跑自己這一層」不另寫規則：三種都從這次的 diff 出發，沒動的層選不到。
- **限界**：殺它的測試所依賴的程式變了（`pvp-stage-info-not-said` 這一類），三種都不保證選到。#527 選得到，是因為它剛好改了 `ClientTests.cpp` 案例外的 `struct Setup`（`b18fcb5de`，:410、:470），第 3 種把整檔展開；這是巧合。~~結構上的保障由 `harness-mutation-ledger` 的 key 失效與 rolling 提供（研究 #538 §2.2）~~：rolling 已在 10.8 拿掉，這一類現在只靠里程碑全量抓。
- **限界（健檢 H 實例，主會話 12-19 轉來）**：`b910406cc` 的 kernel-rest 健檢有 10 條 wrong_failure／build_failed，全部屬清單維護（佇列卡證據 `build/evidence/v8-arch-gyo2-mutation-queue/gyo2-health-kernel-rest-rerun-classification.md`；Opus／high 子代理只讀程式推出，佇列卡抽查，多數標「推論未驗」）。其中兩類是每個 PR 的選取結構上抓不到的：
  1. **replace 那一邊用到的符號被刪掉**：`wg-unbound-inputs-newest` 的 replace 呼叫 `NewestGeneration`，`b69057fc5` 刪掉它之後在任何編譯器上都編不過（佇列卡在 `b910406cc` 的 `engine/` 內 `git grep NewestGeneration` 無命中）。select 只看 find 落在哪些改動行，不看 replace。
     - 候選做法（實作時再判）：plan 時把 replace 裡出現、find 裡沒有的識別字，在 head 做一次 `git grep -w`，找不到就報錯。它便宜，但只抓得到「名字消失」；改簽名、改型別抓不到，那些仍靠全量。
  2. **殺手之前多了新的失敗點**：5 條（`nt-resync-ignored`、`or-gi-error-ignored`、`g8-beforeswap-failure-swaps`、`g8s3-select-private-dep-unchecked`、`ur-default-needs-unlisted-allowed`）。後來的 commit（推論：`e29a4a77b`、`c361eb885`、`b69057fc5`、`ac1162f61`）在殺手前面加了斷言或先失敗的案例，結果從 killed 變成 wrong_failure。
     - 新的失敗點有三處落在被測程式（`World.cpp:393` 的斷言、`Product.cpp:1104`、Replication 的綁定條件），第 3 種（殺它的測試被改過）看不到。
     - 另兩條的新案例加在同一份測試腳本（`UnitRegistryTests.cmake:175`、`:225`），第 3 種**可能**選到，未驗證。
     - `killed_by` 也幫不上：它記的是上次殺掉它的案例，新的失敗點要重跑才會出現。這一類**只能靠全量**。
  - 這兩類是**里程碑全量存在的理由之一**：日常的選取只保證「這次改動有沒有被守住」，清單本身隨程式演進而過時，要靠全量定期收。
`harness-mutation-ledger` 落地後，第 3 種改成「被改的案例 ∩ 台帳的 `killed_by`」，沒有紀錄的突變照上面的 glob；案例外的 fixture 改動仍算整檔（研究 #538 §2.5）。
- 選取函式抽成一個模組，`container_run.py plan` 與本機 `run_mutations.py`（加 `--changed-since BASE`，印出選到的 id 與理由）共用，不再由卡片手選。`changed-files`、`catalogs`、`all` 保留。
- 測試：`test_container_run.py` 補三種各自的正例與反例（上表檢證者的清單）。
- 同批修四件（主會話轉自搬 master 卡，#529 宣告第 9 節；本卡已查證）：
  - (a) `tests/common/authority_scan/mutations.json` 18 條沒有 `target` 也沒有 `command`（它有自己的 runner），`container_run.py:180` 的 `group()` 會丟 `KeyError`：`container_run` 把這種格式的清單排除並在 plan 裡列出「用自己的 runner」。
  - (b) `od-win-connreset-on` 的 `platforms` 寫 `["windows"]`（`docs/architecture/plans/os-subsystem/scripts/mutations.json:2470-2472`），`sys.platform` 是 `win32`，所以哪裡都跳過：改成 `win32`，並掃全部清單的 `platforms` 值一次。
  - (c) `container_run.py:53` 寫死 `BASE_REF = "origin/gyo2"`（`plan` 的 `--base-ref` 預設，`:817`、`:854`）。搬遷後的 PR 都指向 master，這個預設會算錯 merge base。改成讀 `origin/HEAD` 指向的預設分支（`git symbolic-ref refs/remotes/origin/HEAD`），讀不到就報錯、要求給 `--base-ref`，不換成另一個寫死的分支名；PR 指向別的分支時照舊手動給 `--base-ref`。改好之前，佇列卡手動給 `--base-ref origin/master`，gyo2 先不刪（搬 master 卡的安排）。**12-20 更新**：#542 已把 `BASE_REF` 改成 `"origin/master"`（master `container_run.py:53`），寫死的分支名仍在；改讀 `origin/HEAD` 這件照舊留在本批。
  - (d) C4 的註解規則不屬這批，見第 6 節 U5（文字在第 3 節）。

**改動行的自動產生**（10.3 合判「高」後加，主會話 12-19）：日常的主要驗證器改成「改動行上自動產生的突變」，人手清單只留給宣告裡的條款（10.2 第 3 點）。上面三種照舊從既有清單選；這裡加第四個來源。
- **範圍**：這次 diff 的 head 側改動行，只看被測的原始檔（不看測試檔、CMake、腳本、清單）。
- **產生規則**：沿用 10.3 的五類，把對照組的產生器（主 checkout `build/evidence/v8-arch-gyo2-harness/control-group/gen.py`）收成選取模組的一部分。每行最多一條，`find` 用整行且必須剛好一處。對照組之後的兩項修正：
  1. 不對字串串接產生 `+`↔`-`（運算元一邊是字串字面值、`std::string(…)`、`std::to_string(…)`）。對照組無效 8 條裡有 7 條是這種。
  2. **降權**：排在同一行其他可套的運算子之後；整行只剩它時，排在上限取捨（10.8）的最後。
     - 常數 `0`↔`1` 套在宣告時的初值（`T x = 0;`、`bool f = false;`），之後一定會被覆寫的。「一定會被覆寫」機械上判不出，所以凡是帶初值的區域變數宣告都降權，但不刪。
     - `<`↔`<=`、`>`↔`>=` 套在「相等時寫入同一個值」的形狀：`if (A op B) A = B;`（或 `B = A;`）。
     - 依據：對照組存活 29 條裡等價＋到不了 13 條，主要是這兩種（`results.md`）。
- **身分與種子**（主會話 12-19 判，兩份審查都指出：種子帶 head，審查改一次程式就換一批突變，前一次的分類接不上）：
  - 一條自動產生的突變的身分是 (file, 該行內容的 hash, operator)，id 由它導出（例：`auto:<file>:<行內容 hash>:<operator>`）。行號不進身分。
  - 抽樣的種子取 (merge-base, file)，不取 head。同一張卡的各 commit 之間，沒改到的行抽到的是同一批。**日常其實不抽樣**（12-20 補，敵對式檢查第 2 次 should 7）：改動行上每行取 1 條、超過上限時照 10.8 的固定順序取，用不到隨機；種子只在需要抽樣時（例：對照組、里程碑抽查）用。身分與分類的沿用只看 (file, 行內容 hash, operator)，和 merge-base 無關，所以最後一輪 L1 之前跟上主線一次（第 5 節）也接得上。
  - **審查改了程式之後**：重算 plan。被改到的行，上面的結果作廢、重跑；沒改到的行，結果與分類沿用（身分相同就接得上）。人手清單的條目照同一條規則：`find` 所在的行沒被改到就沿用。審查改了測試而被第 3 種新選到的，照常跑。
- **要跑的 target**：先取同檔既有人手清單的 `target`；同檔沒有清單時，從 CMake 解析「原始檔所屬的 library → 連結它的測試目標」。兩者都取不到 → `plan` 報錯並列出檔案，不略過。實作時先在對照組三檔比對兩種來源是否一致。
- **判定**：`expect` 為空，目標任一失敗就算殺掉，和對照組相同。所以自動產生的沒有 wrong_failure；`killed_by` 照記。
- **不寫進清單檔**：每次在 plan 時產生，結果寫進台帳（10.8，`operator` 欄有值）。
  - 存活由卡片分類。分類成「契約內缺口」的，卡片補測試。
  - 那條缺口若屬宣告的條款，再寫成人手突變進清單。
- **上限**：計入上限（10.8）。人手的條款突變不計入。上限的檔數算原始檔加測試檔，只改測試的 PR 上限不是 0（10.8）。
- **既有清單不刪**：照舊由第 1～3 種選；其中不是條款的條目計入上限。條款以外的既有條目留不留，看里程碑的漏抓率（10.8 的定義）再判，不在這批刪。
- **檢證者加驗**：
  - 對照組三檔用工具重產：結果要等於 `gen.py` 的候選，只少字串串接那幾條。
  - 對照組 29 條存活裡，屬上面兩種形狀的都要落進降權。
- **估時**：這批加 4～6 h，在 process-doc 時重估。

**試算**（只讀 git 的原型，主 checkout `build/evidence/v8-arch-gyo2-harness/`）：

| PR | 舊 `changed-files` | 原型 v1 |
|---|---|---|
| #510 | 1,007 | 370 |
| #505 | 680 | 245 |
| #521 | 260 | 72 |
| #392 | 271 | 309 |

原型 v1 漏了上面第 3 種的 helper、base 側案例、command 型與包裝函式目標，數字偏低。12-19 用 `adversarial-scripts/proto_v4.py` 重跑 #510（`1c640ff95..f3813c7d0`）：

| 設定 | 選到 | 其中「改動行」 | 其中「測試被改」 |
|---|---|---|---|
| 不展開 helper | 394 | 72 | 322 |
| helper 所在目錄＝整個目標的所有案例（`HELPER=1`） | 1,367 | 72 | 1,295 |
| 只算 `#include` helper 的檔（`HELPER=1 INCL=1`） | 394 | 72 | 322（和不展開相同，include 比對可能沒生效，未查） |

先前表上的「759」是敵對式檢查當時的中間版本，現在重跑不出來，已拿掉。差距全在「測試被改」。原因不是「只寫 `target`」：kernel 清單 818 條裡只寫 `target` 的只有 25 條（`f3813c7d0` 查過；全部清單 6098 條裡 112 條，研究 #538）。可能的原因是 `cases` 的 glob 寬（kernel 最多的是 `relationship:*` 83 條、`J-55:*` 42 條），以及案例外的 fixture 改動算整檔；兩者在 proto_v4 上都未驗證。glob 寬的那部分由 `harness-mutation-ledger` 的 `killed_by` 縮，fixture 那部分縮不了（研究 #538 §2.5）。**正式的數字由檢證者在實作後重算**，本方案不用「降到多少」當理由：理由是新原則本身（使用者 12-17 定的）與 #392 那類漏選（規則效果表 2.5）。

### 2.2 `harness-mutation-cost` 的量測：compile 和 link 各佔多少

起因：使用者問「只編譯修改部分，再和之前已編好的部分 link」（主會話 12-19 轉）。runner 已經是增量建置：`run_mutations.py:136` 對每條突變只跑 `cmake --build <build> --target <target>`，只重編被改的檔和依賴它的目標，再重新 link。所以剩下要看的是 link 的成本。

- **量什麼**：每條突變的建置時間拆成 compile 和 link 兩段。在 Linux 主機（docker context `gyo-linux`，CPU 照主會話排的上限）取幾條來量：kernel 的 `.cpp` 突變、game 的 `PvpWorld.cpp` 突變，各約 5 條。
- **怎麼拆**：Ninja 的 `.ninja_log` 每個 edge 有起訖時間，依輸出分成物件檔（compile）和執行檔（link）兩類加總；不改 runner 的判定。
- **結果**（12-19 在 Linux 主機量，使用者：「量 compile／link 那步現在先在 Linux 上跑吧」）：head `7f1c663f8`，g++-14＋GNU ld、RelWithDebInfo；2 CPU／4 GiB、`-j 2`、無網路（和突變的段相同）；每條量「套用後建置」與「還原後重編」兩次，不跑測試、不判定。中位數（秒）：

  | 類 | 條數 | 套用後 wall | compile | link | link／wall | 物件檔 | 還原後重編 wall |
  |---|---|---|---|---|---|---|---|
  | kernel `.cpp`（World、Executor、Registry、Scheduler） | 5 | 14.5 | 13.2 | 1.2 | 8% | 1 | 15.1 |
  | `PvpWorld.cpp` | 5 | 98.0 | 93.6 | 4.8 | 5% | 1 | 97.7 |
  | `Params.hpp`（對照，成本最大的一類） | 3 | 330 | 446（31 個物件檔的 edge 合計，-j 2 並行） | 1.2 | 0.4% | 31 | 337 |

- **結論**：
  - link 每條 1～5 s、佔 wall 0.4～8%；時間在 compile。**建議不評估 lld／mold（待使用者定，主會話 12-19 轉交）**。
  - 還原後重編和套用後一樣長：換檔時多付一次整份建置，就是研究 #538 §3.2 的「換檔重編」。本批的按檔分段與 ccache 對的是這塊。
  - 新發現：`Params.hpp` 每次建置先重跑 CMake configure，約 100～110 s（見下面「configure 重跑」）。
- **限制**：和健檢 H 的 kernel-rest 5 段（10 CPU）同時跑，磁碟與記憶體頻寬有競爭，絕對秒數可能偏高，比例較可信；每類 3～5 條；configure 的 edge 在 `.ninja_log` 記到 102～218 s，和 wall 對不上，改以 wall − compile／2 − link 估約 105 s；只量 Linux／g++／GNU ld，lld、mold 沒試。不另補量（主會話 12-19 判）：configure 的秒數在本批「同一份子集新舊各跑一次」時一起量。
- **證據**：主 checkout `build/evidence/v8-arch-gyo2-harness/linkmeasure/`（`README.md`、`results.json` 每個 edge、`summary.tsv`、`configure_deps.txt`、`seed.sh`、`measure.py`、`mutants.json`）。

**configure 重跑：把編譯失敗樣本移出 configure**（本批內一個獨立步驟，主會話 12-19 判；同一張 PR、搬 master 之後）

- **現況**：5 個測試的 CMakeLists 在 configure 時用 `try_compile` 檢查編譯失敗樣本，並把 header 加進 `CMAKE_CONFIGURE_DEPENDS`：`tests/common/kernel/CMakeLists.txt:176-227`（:189-190 是 `engine/kernel/*.hpp` 全部）、`tests/common/net/CMakeLists.txt:61`、`tests/common/physics_3d/CMakeLists.txt:50`、`tests/common/world_asset/CMakeLists.txt:50`、`tests/common/world_logging/CMakeLists.txt:45`。這些 header 上的突變每次套用和還原都重跑整個 configure。
- **量**：全部清單 6092 條中 390 條的 `file` 在 configure 依賴裡（約 300 條是 header：`Params.hpp` 86、`Replication.hpp` 24、`SystemTraits.hpp` 16……；其餘是本來就屬 CMake 的 `GyoUnitRegistry.cmake` 等）。粗估 15～20 segment-h，**未實測**。
- **先對照成熟方案**（實作前寫進宣告，附檔名與行號）：
  - Bevy：compile-fail 是測試階段的 `cargo test`，不在建置設定裡（`crates/bevy_ecs/compile_fail/Cargo.toml:16` 的 `[[test]]`、`tests/ui.rs:3`；CI `tools/ci/src/commands/compile_fail.rs:25`）。
  - 至少一家 C++：例如 libc++ 的 `.verify.cpp`（lit 在測試階段編），或 CMake 的 `EXCLUDE_FROM_ALL` target＋`WILL_FAIL` 的 ctest。本機沒有這兩者的原始碼，實作時取得後補行號。
- **契約不變**：每個樣本「control 編得過、每個 rejected 變體以自己的 marker 失敗」照樣檢查（`ExpectStaticAssert.cmake` 的判定不改）；header 突變仍由測試抓到。現在靠 configure 失敗殺的突變有 ~~11 條（kernel 10、logging 1，`expect` 是 configure 的訊息）~~ **27 條**（kernel 16、world_asset 10、logging 1；`mutation-cost` 實作時依 `expect` 是樣本訊息機械判定，11 條是本卡少算，主會話 12-21 定在本批 PR 裡更正；另有 7 條 `expect_build_failure` 是一般編譯的 `static_assert`，不改），它們的 `command`／`expect` 要跟著改到測試階段；這是改判定的輸入，照改判定的檢證寫進宣告。
- **驗證**：同一份子集（含 `Params.hpp` 與上面 ~~11~~ 27 條）新舊各跑一次，每條結果相同；同時記下 configure 的秒數。
- **估時**：4～6 h（5 處同一種寫法改成測試階段＋~~11~~ 27 條突變的 command／expect＋驗證），另計在本批的 3～4 h 之外。

## 3. 規則文字的改動（實作時照此寫）

§1 不動。

| 檔案 | 現在 | 改成 | 批 |
|---|---|---|---|
| `AGENTS.md` §4 第 1 項 | 変更は PR で出す。ユーザーが「合併」と言ったときだけ合併する。rebase と force push はしない。 | 変更は PR で出す。合併は、ユーザーの許可（その都度の「合併」、またはユーザーが範囲を決めた常設の許可）があるときだけ行う。ただし、規則を変える PR は常設の許可に含めず、その都度の「合併」でだけ合併する。rebase と force push はしない。（使用者 12-19 定 A，第 6 節 U1。「規則を変える PR」＝動到規則文字或會降低驗證強度的檔的 PR；路徑清單寫在流程文件（第 5 節），不寫進 AGENTS：AGENTS 不放檔名與目錄） | dead-refs（U1） |
| `AGENTS.md` §2 第 7 項（**條件式**：搬 master 宣告的 C4 被採納才寫，U5） | 文書は、そのファイルの元の言語で書く。commit と PR は日本語、コードのコメントは英語で書く。 | 末尾に一文を足す：コメントは、まず理由を書く。仕様の条番号は、説明の後に索引として付ける。 | resident-trim |
| `docs/architecture/README.md` | `:5` 說 AGENTS 經節名指過來（實際沒有）；`:64` 舊 §7；`:75` `plans/kernel` 寫成進行中 | 加一個固定節（名稱由圖書管理員定，例：Current state and process）指到 HANDOFF 的現況與流程文件；`:5` 改成不說 AGENTS 指過來（AGENTS 不加入口指標，見 D9）；`:64` 改 AGENTS §1-8；`:75` 改成「參考、已結束」 | process-doc（圖書管理員持有，經主會話協調） |
| `agents/navigator.md:27` | `~/.claude/agents/xhigh-reviewer.md` のように… | 例を `.claude/agents/pure-code-reviewer.md` に換える（D6） | dead-refs |
| `agents/navigator.md:53-54` | モデルは Fable、ギアは high。… | モデルは、機構の審査（Engine の機構、またはそれに準じる複雑な Feature）では Fable、それ以外（ゲーム層の UI、Tool、走査など）では Opus とする。ギアは high。どちらにしたかと理由を報告に書く。Fable を用意できないとき、またはそのバッチの実装者が Fable のときは Opus で行う。 | dead-refs（U2） |
| `agents/navigator.md:73` | …「モデル／ギア」の形で書き、ユーザーの確認を得てから実行する。 | …「モデル／ギア」の形で事前宣言（または計画）に書き、宣言（計画）の承認で確認を得る。 | resident-trim |
| `agents/effort-gearbox.md:33` | 各バッチに推奨のギアと…を書き、計画がユーザーに確認されてから実行する。 | 同じ意味に揃える：…を書き、計画（事前宣言）の承認を得てから実行する。 | resident-trim |
| `agents/effort-gearbox.md:11`（主會話 12-19 F4） | - xhigh（5 速）：局所的にだけ使う。タイミング、プロトコル、決定性など、気づかないうちに誤りやすいロジック。 | - xhigh（5 速）：調査が必要なときにだけ使う。 | resident-trim |
| `agents/effort-gearbox.md:17`（主會話 12-19 F4） | 検査の対象がタイミング、決定性、またはナビゲーターの規則の上段に当たるときの敵対的検査者の起点は xhigh とする。 | 起點改成 high，和 navigator 現行的 Opus／high 一致。改完後和上一行（`:16`，起点はすべて high）同義，所以整行刪掉；意思等於「改成 high」 | resident-trim |
| 現行檔仍引用已不存在的 AGENTS § 號（主會話 12-19 F3） | `docs/checkup/architecture/README.md`、`docs/checkup/documentation/README.md`；`tests/common/audio/CharacterizationTests.cpp`、`tests/common/net/ReplicationTests.cpp`、`tests/common/support/TestRangeAllotter.hpp` 的註解 | 逐處改指現行的節或流程文件；指的規則已刪就刪引用，不換節號復活。用掃描找全：`git grep -P 'AGENTS(\.md)?\s?§\s?(1[0-6]\|[5-9])(?![0-9])'`（風紀委員在舊 master `c8c7dfb8` 用正例驗過，命中 154 檔）；命中裡的歷史紀錄（dev_log、HANDOFF 的決定列、已結束的宣告與核准頁）不改寫 | dead-refs |
| `agents/navigator.md:86-87` | この規則より前に承認された計画は…補い、ユーザーの確認を得る。 | 刪除（11-25 的過渡條款）。實作前先確認沒有仍在用它的卡 | resident-trim |
| `agents/navigator.md`「モデルを決める人」與 `agents/effort-gearbox.md`「ギアを決める人」 | 兩處各寫一遍「必ず指定、fork、定義の値、/tasks」 | 合成一段放 navigator，gearbox 留一句指過去（只合併、不改意思） | resident-trim |
| `.claude/agents/pure-code-reviewer.md` | `model: fable`；本文「Opus when the code in scope was written by Fable」 | 刪 `model:` 行；本文改成「The launcher picks your model (agents/navigator.md)」 | dead-refs |
| 批次表〈每批的設計審查〉`:16` | 換模型的檢查由純淨 Code Review（Fable）負責 | 改成照 navigator（機構級 Fable，其他 Opus；非機構級沒有換模型的檢查，見 D3） | dead-refs |
| `tests/common/mutation/README.md:3,53,57` | AGENTS §14.5／§14.2／§14.4 | 改指「改判定的檢證」（`navigator.md` 検証者；流程文件寫法） | dead-refs |
| `tests/common/mutation/README.md:22` | 5. 守衛とそのミュータントは、AGENTS §3「ガードを立てる時期」に従い、scenario test が通るまで立てない。 | 整項刪除（引用的是 11-23 前的舊 §3，那條規則已刪；不換節號復活） | dead-refs |
| `tests/common/mutation/README.md:58` | 守衛の規則そのものを立てる、分ける、延ばす場合（AGENTS §3）。 | 刪「（AGENTS §3）」（舊 §3＝Architecture Drift Control）；項目本身留在「尋ねるもの」 | dead-refs |
| `docs/checkup/README.md:13` | （AGENTS.md §11、§13） | 刪括號 | dead-refs |
| `v2/README.md:6` | 先讀 HANDOFF.md（現況、使用者的決定、經過、下一步） | 依 D1 改成新的入口說明 | handoff-split |

## 4. 本卡的判定（`-1217-harness-self-judge`）

| # | 問題 | 判定 | 理由 |
|---|---|---|---|
| D1 | HANDOFF 怎麼拆 | 舊內容整份改名封存（`handoff-2026-11-14_<封存日>.zh-Hant.md`，檔頭寫「封存，不再追加」）；`HANDOFF.md` 留作入口，只放「現況」（覆寫）與封存日之後的新決定列；不遷移舊列；「經過」「下一步」兩節拿掉；合併列照 `-1216-merge-when-done` 的步驟照寫（含規則對照），但只寫一行：merge commit、核准頁連結、四條件的結論、規則對照，數字留在核准頁 | 只拿掉死掉的東西。合併列保留是因為它是規則對照的資料來源（效果表 2.5、2.6 多半出自合併列），也不改使用者核准過的合併步驟。不採 STATE＋index.csv（要逐列判 1,233 列、狀態欄要持續維護） |
| D2 | 依風險分級核准 | 不建三級制。合併維持常設授權；上段宣告的動工前核准、方向、推翻決定、Engine 公開介面照舊交使用者；計畫的模型／檔位不再另外確認，**併進宣告的核准**（`navigator.md:73`、`effort-gearbox.md:33`） | 確認關卡有價值（`1212-approve-502-rev2-start` 在開工核准時抓到模型選錯；`1212-483-merge-approval-3-5` 在合併核准時抓到漏寫的前提），所以不拿掉確認，只把重複的那道併進宣告核准；使用者也在 `1213-main-judged-order` 明說上段宣告要自己定 |
| D3 | 純淨審查用 Fable 的範圍 | 寫進 navigator：機構級用 Fable，其他 Opus（第 6 節 U2） | 實務自 12-09 試行、12-16 `-1216-fable-resume-careful` 恢復後照此做；條文與實務不一致就是 C2 那類幽靈規則。**代價**：非機構級的程式沒有換模型的檢查（navigator ultracode 節「別の重みによる検査…純粋な Code Review が担う」），這是接受的取捨；Opus 版抓到過東西的證據只有一列（`1213-tools-path-helpers-engine-io`） |
| D4 | AGENTS §3「定期的に」 | 不改 | 見 L1 |
| D5 | 定期健檢 | 不恢復定期；搬到 master 後由 `dead-refs` 對現行規則與流程文件（AGENTS、agents、`.claude/agents`、`docs/architecture/README.md`、v2 README、流程文件、`tests/**/README.md`，以及第 3 節 F3 那列的檔與掃描式）掃一次斷參照並修；歷史紀錄不改寫 | 健檢的主要產物是斷參照，C2 證明它會發生；一次掃清，之後由每批設計審查與合併步驟順手修（使用者方向：不加定期機制） |
| D6 | xhigh-reviewer | navigator 的舉例改成 `pure-code-reviewer`；不搬進 repo | gyo2 的 HANDOFF 從沒用過它，該不該存在→不需要 |
| D7 | 記憶裡的 GYO 流程規則 | 流程文件收下記憶裡屬「怎麼做」的條目（第 5 節清單）；判斷原則類不搬（那是 AGENTS §1、§2 的換句話說）；`~/.claude/CLAUDE.md` 的 side chat 規則按名字指過去、不複製；記憶的刪除見 U4 | 規則效果表 2.6：流程規則放記憶與壓縮摘要會漏 |
| D8 | 舊線封存 | ~~不做~~ → **以 10.9 為準**（D8 漏看使用者 11-23 的冷熱庫設計；「`git grep` 照樣搜得到」正是 10.9 的 hook 要擋的） | 22 個目錄裡有活的東西：`plans/kernel/scripts/mutations.json` 12-16 還在改（#505、#510）；`tests/audio_editor/fixtures/make_reference.py:25` 引用 `plans/audio/scripts`；非 md 檔引用這些路徑的有 32 個。搬家要改程式與突變清單的路徑（清單改路徑會讓選取當成整份新加），而 `git grep` 照樣搜得到 `docs/archive/`，好處不抵成本。突變清單與 scripts 放在 `docs/…/plans/` 下是另一個結構問題，本方案不處理，記為觀察 |
| D9 | 流程文件放哪 | `docs/architecture/target/v2/card-flow.zh-Hant.md`（搬 master 後的路徑以那時為準），不常駐。**AGENTS 不加指標**（主會話 12-19 F1）：路徑寫在開卡 brief 的固定項與 HANDOFF 的現況；`docs/architecture/README.md` 的固定節照留（圖書管理員持有） | 只在開卡、合併時讀。原本寫「AGENTS 經固定節指過去」，但 11-23 修剪 #296 時使用者否決過在 AGENTS 加入口指標（「不該加這句」），AGENTS 只放核心 |

## 5. 流程文件收什麼（`harness-process-doc`）

搬來，不新寫規則：
- 批次表 `:11-47`：每批的設計審查、開卡 brief 的固定項、後續的觸發與開卡（批次表留現況）。brief 固定項「合併只在使用者明說『合併』時」照 U1 改（使用者 12-19 定 A）：常設合併授權適用 master 的卡，條件四條：核准頁沒有待決、L1 綠、突變已分類（條款突變與選取的突變都跑完，存活都已在核准頁分類；使用者 12-19 定，10.8）、merge-tree 乾淨，由主會話合併、事後通知。規則類 PR 不在授權內，仍等使用者說「合併」。
  - **規則類 PR**（主會話 12-19 判，兩份審查都指出原清單漏了執行規則的程式）：原則是**動到規則文字、或會降低驗證強度的檔**都算。路徑清單：
    - 規則文字：`AGENTS.md`、`agents/`、`.claude/settings.json`、`.claude/agents/`、流程文件（D9 的 `card-flow.zh-Hant.md`）。
    - 執行規則的程式：hook 腳本與它呼叫的範圍判斷（`build/ci/common/ci_scope.py`）、`tools/cold_store.py`、`tools/cold_lookup.py`、`tools/merge_step.py`、`tools/rule_paths.json`；`build/ci/common/warning_gate.py` 與 `build/ci/common/warning_baseline.json`；突變 runner（`tests/common/mutation/` 的 `.py` 與 `builds.json`）；`tests/common/ci/`；`CMakePresets.json` 與警告旗標的共用函式（收成共用函式之後）；`.github/workflows/`。
    - 可以機械判斷的條件（12-20 補，should 4；同日主會話收窄，`-1220-guards-expect-review`）：刪掉帶 `guards` 的突變條目、或拿掉它的 `guards`，算規則類。改了它的 `expect` 或 `find` 不自動算：合併腳本列成「主會話核對清單」，主會話合併前判收緊／跟著程式改寫／放寬，判成放寬的才改算規則類。實測（`tools/merge_step.py`，#539 之後的 5 個 PR）：原本的寫法（`expect` 改了就當放寬）讓 #541 這種跟著程式改 `expect` 的 PR 也成了規則類；收窄後 #540（刪了 3 條帶 guards 的突變）仍是規則類，#541 只列進核對清單。實例在流程文件第 5.1 節。
    - **怎麼守**（使用者 12-19：規則類的改動 hook 攔不住，靠 Agent 審查與對抗）：防線不是攔截，是合併權限。
      - 合併步驟的腳本拿 PR 改動的路徑對照上面的清單，對中就拒絕用常設授權合併，改等使用者說「合併」。這一步只判「是不是規則類」，可以機械判斷。
      - **腳本由誰做**（主會話 12-20 判，敵對式檢查第 2 次 B1：原本沒有任何一批負責）：`tools/merge_step.py` 由 `harness-process-doc` 那批做，負責三件：規則類的路徑判斷、里程碑計數（10.5）、呼叫 `cold_store`（10.9）。**落地之前**：規則類 PR 由主會話手動對清單；里程碑的 23 個 PR 由主會話手動數，數到就記在 HANDOFF 現況。
      - **清單的單一來源**（12-20 補，should 5）：清單放一個 JSON（例：`tools/rule_paths.json`），流程文件引用它、不重抄；合併腳本讀同一份。
      - 規則類 PR 在問使用者「合併」之前，固定先跑一次敵對式檢查（Opus／high，只給成果物與元要求），結果附在 PR 上。「會不會降低驗證強度」由這一步和使用者看，不寫成機械規則。
      - 清單漏掉的檔，由敵對式檢查與設計審查補抓；抓到就補進清單。
    - #528 這一系列都屬此類。清單只寫在這裡（搬進流程文件後只寫在流程文件）；第 6 節 U1 與第 3 節的 AGENTS 句子指過來，不重寫一份。
  - **「L1 綠」的定義**（主會話 12-19 判）：合併時，最新一次 `pull_request` run 測的 merge commit，它的 base 必須等於當下 master 的 tip。不等時：master 新加的 commit 只動文件，可以沿用；有動到程式，就跟上主線一次再讓 L1 重算。「跟上主線」的 merge **只在最後一輪 L1 之前做一次**，中途不跟（主會話 12-20 改判，敵對式檢查第 2 次 B2）。理由：`ci_scope.py` 的 docs-increment 沿用 L1 的條件是「base 是該 commit 的祖先」（master `build/ci/common/ci_scope.py:100-101`）；中途完全不跟的話，master 一動，之後只改文件的 commit（例：寫存活分類的核准頁）都會讓 L1 三平台整套重跑，次數不減反增。最後一輪之前跟一次，之後的文件 commit 仍可沿用。依據見 10.1 的「跟上 gyo2 的 merge」與它下面的讀法。merge queue 要改 repo 設定，這次不採用，記成之後可以交使用者的選項。
  - **修補不設輪數上限，看時間**（使用者 12-19：「我不處理輪數上限，但是會看處理時間（處理問題的開卡時間，到停止時間）」；主會話先前判的「最多 2 輪」撤回）：修補走下面的時間盒。
  - **時間盒欄位**（使用者 12-19 同意「時間盒放進 hook」的方向）：開卡 brief 與宣告加「時間盒」欄位，只有查問題、量測、修補的工作填，寫估時；實作不填（靠停止條件）。適不適用由宣告寫明、核准時看得到，不由 Agent 臨場判斷（起因：時間盒原本只對查問題，已有好幾次偏移到實作）。超過估時 1.5 倍就停下回報；計時從開卡到停止，只算 Agent 實際工作的時間（10.5 `harness-hooks` 的提示 hook）。「單一問題超過 2 小時」改成每個問題各開一個時間盒欄位。
  - brief 固定項另加流程文件的路徑（D9：AGENTS 不指過來）。
- HANDOFF `-1210-merge-steps-followups-and-card-notice` 的合併步驟；`-1216-merge-when-done` 的「做完」四條件（第 3 條統一寫成「突變已分類」，10.8；不再寫「交出」）。
- 停止條件與改判定的檢證：照現在的寫法收（`navigator.md:25` 的五點；停止條件照近期宣告的實際寫法舉例），不另定新格式。
- 記憶裡的流程條目（D7）：`pr-merge-method`、`ci-watch-interval`／`gh-watch-interval`、`draft-pr-l1-skip`、`close-loop-with-cards`、`archivable-means-card-done`、`check-running-before-sleep`、`probe-runs-need-timeout`、`subagent-no-polling`、`no-home-dir-evidence`、`time-box-and-decision-gate`、`card-title-format`、`dev-log-per-batch`、`linux-host-ssh-key` 的排隊規則、`build-tool-paths`、`mutation-rerun-scope`。
- side chat 與卡片的上下層規則：寫「見使用者全域設定的 side chat 規則」，不複製。

## 6. 原本要使用者定的事（本卡判定）

使用者 12-17：「你先自己訂」。下面五題由本卡判定，但 U1 於 12-19 改交使用者，使用者定 A（主會話 F2）；使用者看整體方案時可以推翻任何一題，推翻的照使用者的寫。

| # | 問題 | 判定 | 理由 |
|---|---|---|---|
| U1 | 常設合併授權（`-1216-merge-when-done`，範圍是 gyo2 的卡）搬到 master 之後是否延續到 master 的卡；本方案的 PR 本身怎麼合併（`handoff-split` 的「主會話立刻合併」靠這一題） | **使用者 12-19 定 A**（主會話轉，原話「1、2都選A」）：常設合併授權延伸到 master 的卡，條件四條（核准頁沒有待決、L1 綠、突變已分類、merge-tree 乾淨；第 3 條的寫法使用者 12-19 統一，10.8）。規則類 PR（動到規則文字或會降低驗證強度的檔；路徑清單見第 5 節）不在授權內，仍等使用者說「合併」；#528 這一系列都屬此類。比過的選項：B 不延伸 | 主會話 12-19 F2：延伸是在擴大使用者給的授權，所以交使用者定；改合併規則的 PR 不能用自己寫的新規則合併自己。（本卡原判定「延續、#528 也由主會話照四條合併」已撤回） |
| U2 | D3：把「機構級才用 Fable」從試行寫成 navigator 條文 | **寫**（第 3 節 `navigator.md:53-54`）。條件（主會話 12-19 F5）：寫成條文的 PR 要附試行結果：12-09 之後實際用 Fable 與用 Opus 的批次清單，各自抓到幾條、誤報幾條。使用者 12-09 的條件是「效果好再寫進 navigator」；結果不支持就不寫 | 12-09 試行、12-16 恢復後一直照此做；條文寫「Fable」而實務是「機構級才 Fable」，每次開審查都要靠記憶補判準。代價見 D3 |
| U3 | 12-14「先跑第 9 步再定等級」換成觀察版（規則效果表）並據此定 D2 | **接受** | A/B 重放要對每條規則重跑歷史批次，成本遠大於收益；規則對照 303 列已足夠看出哪些規則有用、哪些沒人用（規則效果表） |
| U4 | 流程文件收下記憶的流程條目之後，記憶要不要刪 | **刪**。`harness-process-doc` 合併後，本卡把第 5 節清單與流程文件的對應節交主會話，由主會話刪記憶並改 `MEMORY.md` 的索引；本卡不改記憶檔（開卡約束） | 兩處各一份會分歧，而記憶不經 PR、不被審查；留記憶當備份等於留第二份規則 |
| U5 | 若使用者採納搬 master 宣告的 C4（`gyo2-to-master-declaration.zh-Hant.md` 第 5.3 節 C4、第 7 節待決第 12 項），「註解先寫為什麼」放哪裡 | **放 AGENTS §2 第 7 項句末**，一句（第 3 節條件式那列），不新增項目；C4 沒被採納就不寫 | §2 第 7 項已經管「註解用什麼語言」，同一項補「先寫什麼」不多開位置；它是寫程式的原則而非現況，符合 AGENTS 只放思想與流程的方向。不放流程文件：流程文件管作業步驟，不管程式的寫法 |

## 7. 不做的事

- 不改寫歷史紀錄的 §14 引用。
- 不加 hooks、生命週期、`doc-owners.csv`、每 Module 的 CLAUDE.md、宣告範本、決定狀態欄。
- 不搬舊線目錄（D8）。
- 不碰 `.github/workflows/`、分支設定、純代碼審查的缺陷與 C 類（搬 master 卡）。
- 不改 `~/.claude/` 與記憶檔。
- feature-lines 結構不動。

## 8. 敵對式檢查與處置

檢查者：Opus／high，唯讀 general-purpose subagent；只給成果（本頁修訂 0、規則效果表修訂 0、原型）、元要求（本卡 brief、使用者 12-17 的三句話）與檢查文檔原文，不給本卡的推理。報告：blocker 2、should 11、nit 6；它的分析腳本在主 checkout `build/evidence/v8-arch-gyo2-harness/adversarial-scripts/`。本卡逐條查證後處置：

| # | 指出 | 處置 |
|---|---|---|
| B1 | D8 前提錯：舊線目錄裡有活的突變清單與被程式引用的 scripts；「grep 碰不到」不對 | **接受**，已查證（`make_reference.py:25`、`plans/kernel/scripts/mutations.json` 12-16、32 個非 md 引用）。D8 改成不做，批次 `harness-old-plans-archive` 拿掉 |
| B2 | 突變選取會漏：獨立 helper／golden／shader、刪改名的案例、command 型、包裝函式目標；試算撐不起比例 | **接受**。2.1 第 3 種補上 base 側案例、include 遞移、非原始碼檔、command 的 `--test-case`／`ctest -R`、包裝函式解析（解析不出就報錯）；清單改名用 rename 偵測；檢證者清單加這些反例；不再用比例當理由，H3 的理由改成成本 |
| S1 | D1 拿掉合併列會斷掉規則對照的來源、改了核准過的合併步驟；L3 沒處理 | **接受**。合併列保留（一行），L3 改判「不處理」並寫理由 |
| S2 | 效果表分類加不起來、跨類重複、`weapon-switch-after-i1` 不是自停 | **接受**。改成每列只歸一類，八類合計 303；`weapon-switch-after-i1` 移到 2.6 並寫成反例 |
| S3 | D2 證據選樣偏差；gearbox:33 沒改 | **接受**。理由改成「確認有價值，併進宣告核准」；§3 加 gearbox:33 |
| S4 | 「沒出現不等於沒用」只用一邊 | **接受**。不做的理由一律改用使用者方向；效果表第 0 節寫明 |
| S5 | §3 三處寫錯（README:64 是 §1-8；README:58 的 §3 是舊節；:22 復活舊規則） | **接受**，已查證（`20a44a2b0^` 的 §7＝Product Ownership and Removability；`:58` 寫於 11-19）。§3 表已改 |
| S6 | D3 的代價沒寫、批次表 `:16` 沒列、先後會讓審查用錯模型 | **接受**。D3 寫明代價；§3 加批次表；`dead-refs` 先做；D3 寫成條文改列 U2 |
| S7 | 生效時間不清 | **接受**。改成以宣告核准時點為界，同一張卡不混用兩套選取 |
| S8 | 缺「等使用者定的事」 | **接受**。加第 6 節 U1～U5（修訂 2 起由本卡判定） |
| S9 | 流程文件會帶入矛盾、停止條件新格式、檔位偏低、各批沒停止條件、mutation-select 沒設計審查與單元測試 | **接受**。brief 固定項的合併句同步改；停止條件不定新格式；process-doc 改 high；每批加停止條件；mutation-select 加設計審查與 `test_container_run.py` |
| S10 | `~/.claude/CLAUDE.md` 的 side chat 規則是 GYO 的卡片流程 | **部分接受**。H6 改判，(1) 列入；處置是流程文件按名字指過去、不複製（全域設定由使用者持有、兩處會分歧） |
| S11 | AGENTS 直接寫路徑繞過固定入口 | **接受**。改經 `docs/architecture/README.md` 的固定節，節名由圖書管理員定。→ 12-19 F1 再改：AGENTS 不加入口指標，路徑寫在開卡 brief 與 HANDOFF 的現況（D9） |
| Nit | HANDOFF 數字用錯 commit、211 不是 210、§14.4 是行數、247 是頂層項、`no-guards-against-misuse` 有被引用、HANDOFF 新增兩列 | **全部接受**，已改（第 0、1 節，效果表第 3 節） |

檢查者標明沒查的：H7 數字沒重算；「例行」類的精確歸屬沒重現；`navigator.md:86-87` 是否已無適用對象未確認（已寫進 `resident-trim` 實作前先確認）。

### 8.1 第 10 節的審查（12-19，使用者指定）

使用者 12-19 原話：「這個調整後的流程圖，和流程規劃，用fable跑一次純淨審核。在用opus跑一次對抗（參考其他的harness實作，來看我們的流程弱點在哪）。」

- 純淨審查：Fable／high，只讀本頁與流程圖的文字版，不給設計意圖與經過。報告：blocker 3、should 19、nit 10。
- 敵對式檢查：Opus／high，給本頁、流程圖文字版、原始需求，並讀 `~/Code/GitHome` 的 get-shit-done、beads、superpowers、Continuous-Claude-v3。不給純淨審查的結果。報告：blocker 5、should 22、nit 8。
- 報告：主 checkout `build/evidence/v8-arch-gyo2-harness/review/`（`pure-review-fable.md`、`adversarial-opus.md`；受檢的流程圖文字版 `flow.md` 照原樣留著）。下面以 F＝純淨審查、O＝敵對式檢查標記。
- 處置由主會話 12-19 判；本卡照判定改，不再追加修補輪。本卡抽查成立的三處：L1 的 `pull_request` checkout `github.sha`（`cross-platform.yml:45`）；`plugins/cvtt/CMakeLists.txt:12` 的 URL 含 `/archive/`；GSD `ARCHITECTURE.md:704` 的降級。

**照改的**
- Linux 主機是 push 的單點（F-B1、O-B4）→ 降級（10.2 第 2 點）。
- 耗時沒量就擋 push；LRU 刪掉後是從頭建，本卡原寫「跨分支增量」是錯的（F-B1）→ 照實改正；hook 擋 push 之前先在 4 CPU 量，從頭建超過 20 min 就先只提示（10.2、10.5）。
- 只改文件的 tree 豁免，文件類檢查實際沒人查（F-S1、O-B2）→ 本機檢查分文件段與建置段，文件段每個 tree 都跑（10.2、10.9）。
- 規則類 PR 的路徑漏了執行規則的程式（F-S9、O-B3）→ 第 5 節補清單與原則；U1、第 3 節指過去。
- 「L1 綠」沒定義 base；51 次跟上主線（F-B3、O-S2）→ 第 5 節定義；10.1 加讀法；merge queue 記成之後可以交使用者的選項。
- 審查改程式後突變結果怎麼算；種子帶 head（F-B2 的一部分、O-S11、O-S13）→ §2.1「身分與種子」、10.8 `line_sha`。
- 上限把「殺它的測試被改過的」擠掉；只改測試的 PR 上限是 0（O-B5、F-S6 的一部分）→ 10.8 檔數含測試檔、改排序。
- 實作順序和「L1 第一」相反（F-S2）→ `harness-hooks` 排在三批突變之前（10.5）。
- 修補輪數沒有上限（F-B2 的一部分、O-S14）→ ~~每批最多 2 輪~~ → 使用者 12-19 改：不設輪數，走時間盒欄位（第 5 節、8.2）。
- 冷庫 hook 字面比對誤擋（F-S11 第 2 點、O-S17 的一部分）→ 冷庫改成 git 歷史、不用 hook，誤擋不存在了（10.9、8.2）。
- hook 的退場條件指標錯、漏抓率量不到（F-S3、F-S10、O-S1 的一部分）→ 改成可量的定義（10.2、10.8、10.9）。
- 里程碑沒有觸發條件（F-S4 的一部分）→ 每 23 個改程式的 PR 或大合併之前（10.5）。

**交使用者**（使用者 12-19 在本卡直接回覆，主會話撤回提問；結果見 8.2）
- A. 合併條件第 3 項（F-B2 的一部分、O-B1）：要不要等突變分類完再合併。現在有「突變照原則交出」「存活已分類」「使用者 12-19 定 A」三種寫法；選「等分類」會動到 12-17「突變交出、不等結果」。
- B. 冷庫（F-S11 第 3 點、O-S16）：維持 hook 擋（10.9），還是把檔案搬出工作樹（放進另一個 ref，用 `git grep`／`git show` 讀），就不需要 hook。O-S17 的 `GYO_COLD_ACCESS` 傳不到 hook 也隨這題定。

**不處理**（主會話 12-19：should 只做上面列的，其他記理由）
- ~~context 壓縮後重新注入流程（O-S15）：不加第三個 hook~~ → 使用者 12-19 改：加，和時間盒提示寫成同一支只提示、不擋的 hook（10.5、8.2）。
- 本機檢查的淨收益沒估（O-S1 的其他部分）、「快」沒有預期值與撤回門檻（F-S16、O-S19）：hooks 第 1 步的實測與里程碑用 `pr-timing` 重算 10.1 時看，不先估。
- 每卡 volume 改成共用 ccache＋用完即丟的建置目錄（F-S5）：現在的磁碟只放得下 1 個 volume，實際上已接近這個形狀；從頭建的耗時由 hooks 第 1 步量，數字交主會話時一起看。
- 固定預留改 `--cpu-shares`、排隊改 `flock`（F-S13、O-S9）：`--cpu-shares` 只是競爭時的權重，守不住「CPU 合計 ≤16」這條主機規則；`flock` 要在主機上共用檔案，而主機只經 docker context、不 SSH、不 bind mount。同名容器在 docker daemon 上本身是互斥的。
- 本機檢查和突變的 segment 搶磁碟（O-S7）：`disk_count` 依當下可用空間算（10.2），本機檢查佔掉的空間會讓 segment 少開；預約檔是新機制，先不加。
- 上限改用時間預算（F-S6 的其他部分）：沿用 Google 的起始值，由漏抓率校準。
- 自動產生用整行唯一的 `find`；補查 universalmutator、Dextool（F-S7）：整行唯一是對照組用過的做法（無效 8／120，主要是已修的字串串接）；10.4 已寫 Mull 的障礙，其他工具不再查。
- 自動產生的 target 推法有歧義（O-S12）：§2.1 已寫實作時先在對照組三檔比對兩種來源。
- 台帳欄位與他處對不上（F-S8 的其他部分）、台帳由佇列卡帶回是手動（O-N1）：`mutation-ledger` 的設計審查處理。
- `builds.json` 重做了 CMake presets（F-S14）：`mutation-cost` 的設計審查時對照 presets 能不能表達 tsan／asan 的建置與執行環境。
- hook 的位置（F-S19、O-S4）、hook 擋 WIP／draft 推送（O-S5）、新 volume 的初始化與網路（O-S8）、Mac 解析不出目標時建全部（O-S21）：`harness-hooks` 的設計審查時判；F6 給使用者看的擋下／放行表要含 draft 推送與 Mac 建全部的情形。
- 本機檢查測分支的 tree、L1 測 merge 結果（O-S3）：分工不同。本機檢查負責提早抓平台類警告與全 ctest 的回歸；合併後的交互由 L1 擋（L1 本來就測 merge 結果）。
- 存活由寫程式的卡自己分類（O-S10）：分類是判斷，核准頁的分類由設計審查看；不另加檢查者（不加防誤用的守衛）。
- ~~批次標記的核對範圍與搬家的觸發（F-S12、O-N3）：研究、報告的標記由範本帶；搬家觸發維持 PR 合併~~ → **判錯了**（12-20，敵對式檢查第 2 次 B6、should 15 以實例指出）：搬家觸發改成「卡片整個任務做完＋PR 已合併」，核對範圍改成目錄內所有新加的 md（10.9）。已存在的檔仍由圖書管理員一次性決定。
- 卡片之間的等待沒有機制（O-S18）：這次只加「L1 綠」與「只在衝突時 merge」；合併順序與相依照 10.2 第 2 點寫進流程文件，指標用 10.1 的「跟上 merge 次數／PR」。
- 不穩定測試擋無關的 PR（O-S20）：10.7 補充 3 取 Google 的做法（要修）；隔離怎麼做在 process-doc 寫失敗退回表時定。
- token 量測（F-S18）、flow.md 缺要素（F-S17）：10.6 已寫第一次跑之前先查格式；flow.md 是給審查用的摘要，要素在流程文件寫。
- 九批放同一張 PR（O-S22、F-N7）：實作的 PR 怎麼拆，由主會話排批次時照「PR 以功能線為單位」定，本方案不定。
- nit（F-N1～N10、O-N2～N8）：不影響流程的判定；數字的出處、重複的合併條件（F-N5）、寫死的數字（F-N2）在 process-doc 把內容搬進流程文件時一併整理。

**本卡加的**（主會話 12-19 四項都確認）
- 磁碟不足也走降級（10.2）：主會話列的是連不上與排隊超過 20 min，本卡依同一理由加上磁碟。
- seed 上限落地前，本機檢查遇到 seed 在跑就排隊（10.2、10.5）：hooks 移到突變三批之前，seed 還沒有上限，不這樣做的話守不住 CPU 合計 ≤16。
- 漏抓率只數「行在兩次里程碑之間被改過」的缺口（10.8）：行沒改過的缺口原本就有，不是選取漏掉的。
- 上限的排序（10.8）：主會話列了三類；既有清單在改動行上的條目（含新加或改過的）本卡排在同一行的自動產生之前。
- Mac 段的 `-Wshadow`（F-S15、O-S6）：hooks 移到前面後，Mac 段開 `-Wshadow` 時，`PickupTests.cpp:812`、`SafehouseTests.cpp:512` 兩處既有警告會讓碰到那兩個目標的卡失敗；而修這兩處在〈後續小事〉的警告旗標那一批。選項：A 把那兩處的修正併進 hooks 第 0 步；B Mac 段只看這次改動行上的警告。**主會話 12-19 判 A**：併進第 0 步，和 SDL 修源頭同一個 PR；〈後續小事〉警告旗標那一列把這兩處從範圍拿掉（10.2、10.5 已改）。

### 8.2 使用者 12-19 對審查發現的逐條回覆

使用者看合成的流程圖後在本卡逐條回覆（主會話撤回它那邊的 A／B 提問）。最後一句：「同意這個方向，其他幾條照你的建議改。另外時間盒子需要標記退役條件。」

- **降級**：「這個需要處理，因為現在的環境是macbook，在我外出的時候linux不一定可以連得上。」→ 10.2 第 2 點已寫；合併條件第 3 項同樣降級（10.8）。
- **修補輪數**：「我不處理輪數上限，但是會看處理時間（處理問題的開卡時間，到停止時間）」→ 撤回「最多 2 輪」。
- **時間盒放進 hook**：「時間盒子本來就是針對查問題的，但是已經有好幾次偏移到實作了。…要不要把時間盒子放到hook中處理？」本卡建議：適不適用由 brief／宣告的「時間盒」欄位決定，hook 只計 Agent 實際工作的時間、超時提示、不擋；退役條件見 10.5。→ 第 5 節、10.5。
- **合併條件第 3 項（A）**：「統一寫法（標準化用詞）」。本卡說明這不只是用詞，而是合併要不要等突變結果；建議統一成「突變已分類」（等結果；主機不可用時降級）。→ 10.8。這取代 12-17「突變交佇列卡、不等結果」。
- **規則類 PR**：使用者的看法：規則類 hook 不了，用 Agent 跑審查與對抗，正常程序攔不住。本卡同意，補充：防線是合併權限，「是不是規則類」由合併腳本對路徑判斷；規則類 PR 問「合併」前固定跑一次敵對式檢查。→ 第 5 節。
- **文件檢查與殘留事項的閉環**：「這個需要形成閉環，之前的「殘留事項」也是，經常忘了，然後挖墳才發現有未處理的東西。」→ 文件段每個 tree 都跑（10.2）；〈後續小事〉進得去（觸發欄不得空）、出得來（里程碑逐列清點三種狀態）（10.5）。
- **冷庫（B）**：改成「冷庫＝git 歷史＋索引」，不用 hook；字面比對誤擋跟著消失。這改了 11-23「用 hook 解決」的做法，保留「不讓 Agent 撞到」的目的。→ 10.9。
- **里程碑**：觸發由合併腳本計數、關卡是有必備項的報告、退回是門檻對動作。→ 10.5。
- **壓縮後重新載入**：加，和時間盒提示同一支提示 hook；會擋人的 hook 只剩本機檢查一支。→ 10.5。
- **本機檢查與 L1 測的 tree 不同、hook 位置未定**：「現在就是在建立這個機制，在harness調整卡中，就是要讓機制“長起來”。」→ 在 `harness-hooks` 的設計審查判，不在方案先定。
- **存活由寫程式的卡自己分類**：「這個我感覺沒啥問題，只有做事的人，才知道詳細情況。也更好判斷。」→ 維持（8.1「不處理」）。
- **漏抓率**：使用者指出「不知道才漏，知道了就不會漏」的悖論。本卡說明：每個 PR 當下不知道，但里程碑的全量可以事後對答案，所以 10.8 的新定義量得到。

### 8.3 第 2 次敵對式檢查（12-20，規則類 PR 問「合併」前的固定一步）

- 依使用者 12-19 定的規則（第 5 節），對 head `f567ad7c8` 再跑一次。Opus／high，脈絡分開：只給本頁、使用者 12-19 要求審查的原話與一段需求摘要（本卡寫的，非原話）；不給前兩份審查與本卡的推論，也不讓它讀 `build/evidence/v8-arch-gyo2-harness/`。報告：`build/evidence/v8-arch-gyo2-harness/review/adversarial-opus-2.md`。blocker 8、should 18。
- 本卡抽查成立：B1（沒有一批負責合併腳本）、B2（`ci_scope.py:100-101`）、B4（第 2 節表的 ledger 列）。
- **blocker 的處置（主會話 12-20 判，已改）**：B1 → 第 5 節；B2 → 第 5 節、10.1、10.2；B3 → 10.8（#510 重算的結果帶出新的待判，見 10.8）；B4 → 第 2 節表；B5、B6 → 10.9；B7 → 10.2；B8 → 10.8。
- **should 的處置（本卡判；主會話 12-20：只有動到使用者決定的才轉）**：
  - 改了：1、2、3、16（10.2）；4、5（第 5 節）；7（§2.1）；8、18（10.8）；10（10.7）；11（第 2 節）；12（§2.1）；13、15（10.9）。
  - 6（時間盒算的是 Agent 實際工作的時間，使用者 12-19 原話是「開卡時間到停止時間」）：**使用者 12-20 確認：只算 Agent 實際工作時間（A），取代 12-19 原話『開卡時間到停止時間』**（主會話轉，原話「A，只算實際工作時間」）。
  - 不處理：9（全量只跑清單，刪條目後後盾變小）：條款以外條目的去留本來就在里程碑由主會話判，判的時候把這點一起看，不先加規則。
  - 14（HANDOFF `-1219-ledger-back-for-calibration` 仍寫「7 × 原始檔數」「JSONL 放 git 的 `history/`」）：主會話 12-20 判，在本 PR 的 HANDOFF 加一列取代紀錄 `-1220-ledger-cap-supersede`，舊列不改寫。
  - 17（`dead-refs` 合併之前，AGENTS §4 仍寫「只有使用者說『合併』才合併」，和已生效的 U1 不一致）：**已知空窗，使用者的明示決定優先，`dead-refs` 收口**（主會話 12-20）。12-16 起 gyo2 的常設授權就和同一段 AGENTS §4 並存，使用者知情；12-19 又明確延伸到 master。

## 9. 整理時的參考 case（未處理）

主會話 2026-12-18 轉來，搬 master 後整理 harness 時用；現在只記錄，不改規則、不定處置。

**使用者原話**：
1. 「其實這些我都不喜歡，有沒有綜合起來的方案而不局限於這個case，如果推翻過多決策其實就2點，1）那些決策是有問題的，只考慮功能實現，沒有考慮全局機制。2）目前的方案有問題，為了實現現在的功能在破壞架構」
2. 「你要找的不是單一方案，要處理的是全局決策」
3. 「這個問題不用現在，現在這個決策失誤交給harness卡，在做整理時是一個很好的參考case。」

**case：#527 World 世代閘門的補丁鏈**

| 步 | 為了解決 | 補上的東西 | 引出的新洞 |
|---|---|---|---|
| #530 | Client 的遊戲訊息比 `Resync` 先到 | `NetInbox::early` 保留區（NT-12 (7)） | — |
| #527【2】 | 首次加入的世代靠猜 | 每個 Client World 都明確送 `Resync` | 新連線在 `Resync` 前收到的訊息被丟掉 |
| #527 X-15 | 上一步的丟訊息 | `heldUntilAsked` 保留區 | B-1：保留的訊息隨舊 World 消失，換段前一刻連上的 Client 跟不上下一段 |
| 宣告第 6 節 | 告訴 Client 去哪一段 | 一次性事件 `LegMovesOn` | 事件一丟就跟不上（B-1、第 3 種情況） |
| 12-18 三題 | 上面這些 | `PeerReady`、照 `MatchInfo` 跟、拿掉兩個保留區 | 仍然是一個 case 補一個 |

HANDOFF 決定列：`-1217-527-stop-four`、`-1217-527-q2-explicit-resync`、`-1217-527-q3-no-send-unbound`、`-1218-527-q4-peer-ready`、`-1218-527-b1-follow-matchinfo`、`-1218-527-remove-early`（最後三條使用者事後表示都不喜歡）。

**主會話的分析**（轉述，本卡未查證）：
- 根源前提（推論，未逐行讀程式確認）：GYO2 把連線的狀態（帳本、outbox、要過哪個世代）放在 World 裡，換 World 時跟著重建或丟掉。
- 別家把連線放在 World 外，換地圖只暫停「在遊戲中」：Unity Netcode `NetworkStreamInGame`（`Documentation~/network-connection.md:12`）、replicon `AuthorizedClient`（`src/lib.rs:558-563`）。

**流程上的失誤**（主會話列的）：
1. 每輪設計審查與純淨 Code Review 都抓到具體的洞，但沒有任何環節問「這是第幾次為同一個前提打補丁」。
2. 主會話照「一個個來」逐題問，每題只給這個 case 的選項；第二、三次推翻已核准文字時沒有停下來往上找前提。
3. #527【4】最初建議 A 時沒查別家，問之前才查、改成建議 B。
4. 該抓到的規則沒發揮作用：記憶「同一元件反覆修補時交使用者決定修還是重建」（`repair-vs-rebuild`）、AGENTS §2-2「先問該不該存在」。

**相關**：使用者 12-18 另要一套決策紀錄（GYO 歷來的事故與推翻、換掉的邊界），在 [decision-record/](decision-record/README.zh-Hant.md)；#527 是其中的 D41。

**整理時要回答的**（本卡記下的題目，不是結論）：規則已在卻沒被用，和規則效果表的「規則在、沒用上」那一類（U1，46 列）同型；整理時判斷問題在規則的位置（記憶 vs repo）、觸發點（誰在哪一步數「第幾次推翻同一份已核准文字」），還是逐題提問的流程本身，照第 0 節的方向優先拿掉或移動，不先加條文。

## 10. 全局的開發流程規劃（修訂 3，12-19 起）

使用者否定逐項提問，改成由主會話和本卡一起做全局規劃（HANDOFF `v8-arch-gyo2-1219-process-global-plan`）。原話：「我要的是快，全量作為里程碑收尾後才做的，我想建立的是一套或半套開發流程，從宣告、實作、測試、突變/對抗的方法論突變算是驗證器分一環」「我要的是全局的規劃，而不單單是我要什麼你就給什麼」「你和harness卡一起看看，這個是我們已經驗證過的流程的改善，而不是我來定」。只有推翻使用者原本的決定（例：`-1217-mutation-principle`）或動 AGENTS §1 時才問使用者。

### 10.1 先量：最近 30 個合併進 gyo2 的 PR（2(a)）

只讀資料：`gh pr list`（30 個，#506～#538）、`gh run list`（Cross-platform CI，兩次呼叫）、`git log`。腳本與輸出在主 checkout `build/evidence/v8-arch-gyo2-harness/pr-timing/`（`analyze.py`、`gaps.py`、`phases.json`、`gaps.json`）。

| 量 | 值 |
|---|---|
| 30 個 PR 從第一個 commit 到合併的時間合計 | 739 h；改程式的 23 個中位數 18.1 h，只改文件的 7 個中位數不到 2 h |
| 其中兩個 commit 間隔超過 4 h 的時間 | 535 h（72%）：等待（核准、主機佇列、別張卡先合併、隔夜），不是工具在跑 |
| L1 | 改程式的 23 個 PR 共跑 90 次，失敗 22 次（24%）；12 個 PR 至少失敗一次。每個 PR 中位數 4 次、合計 251 分（約 4 h，是 18.1 h 中位數裡工具真的在跑的時間）。篩選條件：workflow「Cross-platform CI」、`headBranch` 等於 PR 的分支、`updatedAt − startedAt` 超過 10 分（排除只跑範圍判斷就 skip 的）、`startedAt` 早於合併。主會話照同一份資料不加最後兩個條件數到 93 次 |
| 跟上 gyo2 的 merge | 51 次（每個中位數 2 次）；這些 merge 之前的間隔合計 157 h |
| Linux 完整突變重跑 | 14 個 PR 需要；記錄結果的 commit 之前的間隔合計 68 h（中位數 5.4 h） |
| 記錄核准的 commit | 45 個；之前的間隔合計 57 h |
| 提到 L1 的 commit | 28 個；之前的間隔合計 120 h（含 #517 修 L1 回歸 69 h） |

讀法（推論）：瓶頸**不是**突變本身。等待占七成；看得出原因的，依量排是：L1（本身每 PR 約 4 h，加上失敗後修再跑）、等別張卡先合併再跟上、Linux 突變佇列、等核准。突變的成本主要以「排隊等 Linux」出現。

限制：commit 時間戳只告訴「下一個 commit 何時出現」，不告訴那段時間在等什麼；核准時刻、突變開始與結束、使用者何時回覆都不在 git 裡。commit 種類是用標題關鍵字分的（`gaps.py` 的 `KINDS`），會有誤分。不新增手動紀錄（10.2 第 1 點）；這些缺的時刻留在限制裡。

**22 次 L1 失敗的分類**（`pr-timing/l1_failure_classes.tsv` 每次附 run id、一行原因、出處）。14 次的原因 dev_log 或核准頁已寫，8 次用 `gh run view --log-failed` 補（16 次 API 呼叫，間隔數秒）：

| 類 | 次 | run（PR） | 原因 |
|---|---|---|---|
| 平台差異：警告閘 | 9 | GCC／clang：49006034777（#506）、48994628034（#509）、49793551178（#524）、49780089052（#512）、49820037039（#525）；MSVC：49803318683（#526）、50089131624（#527）、50263466807、50276415880（#527，同一處 C4458 兩次） | GCC `-Wmissing-field-initializers` ×3、`-Wstr…`、`-Wunused-function`；MSVC C4456（區域變數遮蔽區域變數）×2、C4458（遮蔽成員）×2。Mac 的 Apple clang 不開這些警告 |
| 平台差異：其他 | 3 | 49014522590（#510）、49132993946（#515）、49791495716（#525） | MSVC 對 lambda 裡的 `Kind::Before{}` 判語法錯；Windows CRT 文字模式；只在 Windows（DXIL）跑的 linkage 測試寫死 shader 數 |
| 回歸 | 4 | 48978285473（#508）、49711025604（#515）、49133470513（#517）、49786367409（#523） | `os.boundary_guard` ×2（第二次是「本機只跑相關測試、沒跑全 ctest」）；測試前提（19 案）；測試造法 |
| 跟上 gyo2 後的交互 | 2 | 49923994508、49980072984（#517） | 別張卡新加的案例讀到還沒定下的狀態 |
| 偶發 | 1 | 49916016081（#524） | macOS `sdl_audio.dummy` 的時序（和 PR 無關） |
| CI 本身 | 3 | 49831404203、49859661973（#526）、49843172897（#524） | CI gate：L1 結果是 `abandoned`，沒有判定 |

讀法：12／22 是平台差異，其中 9 次是警告閘。這 9 次的程式在 Mac 上編得過、測試也過，只差 Mac 的編譯器沒開那條警告。

**跟上主線的 merge 51 次的讀法**（「L1 綠」定義的依據，第 5 節；主會話 12-19 判）：
- L1 的 `pull_request` 事件 checkout 的是 `github.sha`（`.github/workflows/cross-platform.yml:45`），也就是 GitHub 把 PR 合到當時 base 的測試 merge commit。L1 本來就測合併後的結果，不需要卡片先把主線 merge 進來。
- 所以沒有衝突的 catch-up merge，對 L1 而言只是換一次 base、多觸發一輪 L1。10.1 的 51 次 merge（每 PR 中位數 2 次）與它們之前的 157 h 等待，大部分屬這一類；有衝突而必須 merge 的有幾次，git 資料分不出來，未量。
- 改成：中途不跟上，只在最後一輪 L1 之前跟上主線一次（12-20 改，原本寫「只在有衝突時」會讓 docs-increment 失效，見第 5 節）；合併前確認最新一輪 L1 的 base 是否等於當下 master 的 tip（第 5 節）。效果在里程碑用 `pr-timing` 重算時看「跟上 merge 次數／PR」。

### 10.2 對主會話框架的意見

**同意**：流程四要素（環節的產出與關卡、失敗退回、風險 × 驗證器、里程碑校準）；先量再加速；`harness-process-doc` 當主軸；拿掉 `harness-mutation-ledger`；建置設定掛點＋mold 先不做。`harness-hooks` 改判（見 10.2 第 2 點、10.5）。

**修改**：
1. **「快」要先定義成可量的數**：從動工前核准到合併的時間，再拆成各環節。**不新增手動紀錄**（主會話 12-19：手動記錄是新負擔，也會漏）：時刻從既有資料算（PR 事件、commit、CI run），`pr-timing/analyze.py`、`gaps.py` 收成里程碑校準用的工具，里程碑時跑一次。資料裡沒有的時刻（核准的時點等）列成限制。
2. **加速的順序照 10.1，不先做突變**：
   - 第一是 L1：本身每 PR 約 4 h，加上失敗的來回（24%）。流程文件的「失敗退回」要有一列「L1 失敗」，照 10.1 的分類各退回哪裡。L1 之前的本機檢查**依分類設計**，不預設做法；設計時要先驗證的候選：
     - **警告閘 9 次（最大的一類，排第一）**：量測在 Linux 主機（docker context `gyo-linux`）做，不用 Mac 本機 Docker（Mac 的 Docker 是 Linux 虛擬機，較慢、會讓 Mac 變重；突變本來就在 Linux 主機跑）。「L1 前的本機檢查」最後放在 Mac Docker 還是 Linux 主機，實測後再判。
       - GCC 那 5 次（49006034777、48994628034、49793551178、49780089052、49820037039）：在 L1 的 Linux image 用 g++-14＋`build/ci/common/warning_gate.py` 的基準，編那 5 次的 commit，看本地能不能抓到。
       - MSVC 的 C4456／C4458 那 4 次（49803318683、50089131624、50263466807、50276415880）：在 Mac 原生 Apple clang 加 `-Wshadow` 系列，只編出事的單一目標，看抓到幾次；同時記下現有程式碼因此多出幾條新警告（誤報的成本）。Mac 原生只編單一目標，不算重負載。
       - 排程：和 10.3 對照組同一個佇列，同時只建一個 seed；先對照組、再警告量測，主會話通知才開始。
       - **結果（12-19；證據 `build/evidence/v8-arch-gyo2-harness/warning-measure/`：`linux-results.md`、`mac-results.md`）**：
         - GCC：**5／5 抓到**，每次閘只列出 L1 點名的那一處（誤報 0）。做法：同一個建置目錄，照 commit 時間依序建（第一個從頭 928 s，其後增量 235～688 s，8 CPU），各用該 commit 自己的 `warning_gate.py` 與基準。
         - Apple clang：**4／4 抓到**，四次都由 `-Wshadow` 本身抓到（同一行）。`-Wshadow-all` 多開的 `-Wshadow-uncaptured-local`、`-Wshadow-field-in-constructor` 每個目標多出 6～22 條 MSVC 不報的警告；只開 `-Wshadow` 時多出 2 處（`PickupTests.cpp:812`、`SafehouseTests.cpp:512`，都是 structured binding；MSVC 沒報是從 L1 紀錄推定）。單一目標：全新目錄 configure 4～4.5 min、建置 1～3 min（`-j 6`）。
         - 腳本的錯（記下）：Mac 腳本原本用變數名比對，clang 的訊息不帶變數名，`results.json` 的 `caught` 全是 false；改用 file:line 判定。
         - **SDL3 增量建置失敗 3 次（主會話 12-19 要求查）**：不是隨機。對照 1（`8e1e9271e` 從頭建）成功；對照 2（`014d4fea4` 從頭建後增量到 `8e1e9271e`）在 `SDL_waylandvideo.c:513` 失敗，和實測相同。兩者之間 SDL 從 3.4.0 換成 3.4.22，增量建置裡 `wayland-generated-protocols/` 沒有重新產生（時間戳停在舊建置）。原因推定是 `plugins/sdl/CMakeLists.txt:46` 的 `DOWNLOAD_EXTRACT_TIMESTAMP TRUE`：保留壓縮檔的時間戳，CMake 的 CMP0135 寫明換 URL 後依賴它的東西可能不重建（3.24 起預設相反）。master 上 `plugins/sdl_gpu/shader_tool/cmake/Dependencies.cmake` 還有 5 處同樣寫法。
       - **據此對本機檢查與 hook 的設計**（主會話 12-19 判；讓位與建置目錄是本卡的設計，主會話 12-19 核准，磁碟上限照下面的實測改）：
         - **內容**：兩類都涵蓋。Mac 的 clang＋`-Wshadow` 守 MSVC 類（1～3 min）；Linux 主機的 GCC＋`warning_gate.py` 守 GCC 類（增量 4～11 min，這是 8 CPU 量的；4 CPU 下的耗時在 hook 擋 push 之前量，見下面「耗時」）。依據：#540（12-19）又被 GCC 的 `-Wmissing-field-initializers` 擋下，Mac 抓不到這類；MSVC 類 Mac 加上 `-Wshadow` 抓得到。hook 要求同一個 tree 兩邊都有通過紀錄。
         - **`-Wshadow`**：只加 `-Wshadow`，不加 `-Wshadow-all`。加旗標這件和下一點「警告旗標收成共用函式」同一批。那 2 處 structured binding 的修正併進 `harness-hooks` 第 0 步（主會話 12-19 判 A：hooks 移到前面後，Mac 段開 `-Wshadow` 時這兩處會讓碰到那兩個目標的卡失敗），不在警告旗標那批。L1 的 macOS 因此和 MSVC 報同一類，多一道防線。
         - **增量建置的可靠性：修源頭**，排進 `harness-hooks` 的第 0 步（hook 之前做，同一個 PR）。
           - 範圍：`plugins/sdl/CMakeLists.txt:46`，加上 `plugins/sdl_gpu/shader_tool/cmake/Dependencies.cmake` 的 5 處。
           - 做法：**拿掉** `DOWNLOAD_EXTRACT_TIMESTAMP TRUE`，不改寫成 FALSE。
             - 根 `CMakeLists.txt:1` 與 `shader_tool/CMakeLists.txt:7` 都是 `cmake_minimum_required(VERSION 3.30)`，CMP0135 因此是 NEW。
             - CMake 4.4 的 `ExternalProject.cmake`（DOWNLOAD_EXTRACT_TIMESTAMP 一節）寫明：沒給時預設是 false；除非檔案時間戳對專案有意義，否則用 false。
             - 寫成 FALSE 只是重複預設值。拿掉後，也沒有 TRUE 的寫法留下來讓人照抄。
           - 驗收：重做對照 2（`014d4fea4` 從頭建 → 增量到 `8e1e9271e`），要成功；這也驗證本卡「原因是時間戳」的推定。若仍失敗，就停下回報，不改 hook 去繞。
           - 修好之前的暫行判讀：本機檢查的建置失敗在 `_deps/` 裡，就記成「相依套件的增量建置」，只提示清掉該相依的建置目錄，不自動清。
         - **建置失敗不能當成通過**：這次 3 次建置不完整，照樣抓到只是因為出事的檔先編到。
         - **Linux 主機的讓位**（主機和突變佇列共用）：
           - 本機檢查的容器固定上限 4 CPU／8 GiB，名稱 `gyo-localcheck-run`、標籤 `gyo.localcheck=<卡>`。
           - 這份上限做成**常駐預留**：`container_run` 的 seed 加上限，並把預留從 segment 的預算裡扣掉（現在 seed 沒有上限：`container_run.py:16` 的「CPUs - 2 jobs and no cap」）。
           - 結果：caps 合計仍 ≤16，本機檢查和 seed、segment 同時跑也不超出，不必等 seed 建完。
           - 本機檢查同時只跑一個。容器名稱固定，docker 不允許同名，所以第二個要等第一個結束（`docker wait`）。
           - **主機不可用時降級，不硬擋**（主會話 12-19 判，兩份審查都指出 Linux 主機會成為所有卡 push 的單點）：
             - 連線先設逾時（12-20 補，should 16：主機連不上時 docker 經 context 可能卡很久）：`docker --context gyo-linux` 的第一個呼叫 10 s 內沒回應就算連不上。
             - 主機連不上、排隊超過 20 min、或下面的磁碟規則刪完仍不夠：記一筆「GCC 類未檢（主機不可用：<原因>）」，當作 GCC 類通過紀錄的替代，允許 push。
             - Mac 那一類照常要通過，不降級。
             - 核准頁要列出這筆缺口；L1 仍然是 gate（GCC 類警告照樣由 L1 的 linux-x64 擋）。
             - 依據：GSD 對缺少的外部工具降級、不硬失敗（`~/Code/GitHome/get-shit-done/docs/ARCHITECTURE.md:704`：「the system never hard-fails on a missing tool dependency」）。降級記錄在里程碑時計數（主機不可用的次數與原因）。
             - 磁碟不足也走降級，是本卡依同一個理由加的（主會話列的是連不上與排隊兩種）。
           - seed 的上限這一改要動 `container_run.py`，留在 `mutation-cost` 那幾批（`harness-hooks` 先做，10.5）。**在它落地之前**（主會話 12-20 改判，敵對式檢查第 2 次 B7：只等 seed 不夠，segment 排滿 16 CPU 時再加 4 就是 20）：本機檢查起容器前，把主機上 `gyo-` 開頭的突變容器（seed 與 segment）的 CPU 上限加總，加上自己的 4 超過 16 就排隊，計入上面的 20 min。**落地（`mutation-cost`，12-21）**：seed 預設的 `--cpus` 是「主機 CPU − 本機檢查的 4」（16 CPU 時 12），seed 在跑時本機檢查不再排隊；加總的規則留著，因為 segment 仍可能排滿主機。
         - **Linux 的增量建置目錄**：
           - 每張卡一個 volume：`gyo-localcheck-<卡的分支>`，同樣標籤。
             - 不共用一個：不同分支的卡輪流用同一個建置目錄，每次都等於跨分支增量（這次實測就是這種情形，每次 235～688 s，SDL 換版時還會壞）。
           - ~~上限 3 個 volume~~ → **上限依實際空間算**（主會話 12-19：留至少 30% 餘量）。
             - 實測（12-19，只經 `gyo-linux` context）：docker 根目錄 `/mnt/data`，`df` 92 G、已用 35 G、**可用 53 G**；`docker system df`：image 5 個 13.0 GB、容器 2 個 2.7 GB、volume 1 個、build cache 2.6 GB。
             - 每個建置樹的大小：`container_run` 歷次記錄的 built tree 是 10.8～16.3 GiB，取 16 GiB 計。
             - 規則：建新的本機檢查 volume 前，要「可用空間 − 16 GiB − ccache 上限」仍 ≥ 總量的 30%（約 28 G）。ccache 設 `CCACHE_MAXSIZE=5G`。
             - **照現在的數字只放得下 1 個**：53 − 16 − 5 = 32 ≥ 28；放 2 個時 53 − 32 − 5 = 16 < 28。設計上「每張卡一個 volume」保留，但實際同時只有 1 個。換卡時 LRU 刪掉前一張卡的 volume，新卡是**從頭建**（只有共用 ccache 幫得上），不是跨分支增量。~~等於跨分支增量（代價是 235～688 s 那一級）~~是本卡寫錯（純淨審查 B1 指出，主會話 12-19 判照實改）。從頭建在 8 CPU 是 928 s（10.2 實測），4 CPU 下未量；耗時見下面「耗時」。主機加大磁碟後依同一條式子自動變多，不改程式。
             - 空間不夠時：只照 LRU 刪最久沒用的**本機檢查 volume**（標籤 `gyo.localcheck`）。不刪別人的容器、volume、image（例：`gyo-perf-hud-restyle`、`ollama`），也不刪突變的 volume；刪完仍不夠就走上面的降級（記「GCC 類未檢（主機磁碟不足）」）。
             - 突變那邊不用另改：`container_run` 的 segment 數本來就依當下的可用空間算（`disk_count`，`container_run.py:122`），本機檢查佔掉的空間會讓它少開 segment。
           - 合併步驟裡刪該卡的 volume。
           - 第一次建置的成本：另設一個共用的 ccache volume 來降低。要不要和 `mutation-cost` 的 ccache 共用，在 `mutation-cost` 實作時判。
           - **主機使用規則**（主會話 12-19 要寫明）：現行規則是「主會話排順序、等通知才開、同時一個 seed、CPU 合計 ≤16」。hook 自動在主機上起容器，是這條規則之外**新增的一種用法**：本機檢查**不經主會話排程**，讓位靠固定預留（4 CPU／8 GiB 常駐預留、同名容器排隊、等 20 min 就降級）與上面的磁碟規則。這守得住 CPU 合計 ≤16，也不和 seed 搶（主會話判可以）。
           - 程式怎麼進去：不 bind mount（主機規則）。檢查時卡片還沒推送，所以用 `git bundle` 把 base 之後的 commit 經 stdin 送進容器，在 volume 裡的 clone fetch 後 checkout。
         - **Mac 的建置目錄**：用卡片工作樹自己的建置目錄（已有就增量）。只建這次 diff 涉及的目標，用 §2.1 的 CMake 解析找；解析不出就建全部，不略過。`-j 6`。
       - 實測決定要加哪些警告之後，同一批把警告旗標收成一個共用函式：現在 `-Wall -Wextra -Wpedantic`／`/W4 /permissive-` 在 132 個 CMakeLists／cmake 檔逐一複製，不收的話對齊一次要改 132 處（批次表〈後續小事〉，gyo2 `60e66ff9b`）。
     - 回歸 4 次中的 `os.boundary_guard`：本機跑全 `ctest -L cpu`，不只相關測試（49711025604 的教訓）。
     - 其他平台差異 3 次、跟上後的交互 2 次、偶發 1 次：本機抓不到，留給 L1；交互那 2 次歸到下一點的「合併順序與相依」。
     - CI 本身 3 次：不是程式的問題，從失敗率裡分開算。
     - **保證本機檢查一定被執行：hook**（主會話 12-19 改判；使用者問「hook不用嗎？給我一個理由」）。49711025604 就是「本機只跑相關測試、沒跑全 ctest」，而且當時已有對應的規則；依 [decision-record](decision-record/README.zh-Hant.md) 4.2／4.3，寫成判斷原則的規則常沒觸發，本機檢查只寫在流程文件裡會重演。hook 把可以數的關卡變成一定執行的手段，本身不加速，但本機檢查要靠它才有效。
       - 做法方向：hook 不在 push 時跑整套檢查（會阻塞數分鐘），只確認「這個 tree 已有通過本機檢查的紀錄」（以 tree hash 為 key），沒有紀錄就擋下並說明原因；不自動改寫指令。實作時對照成熟方案（例：git 的 pre-push hook、pre-commit 框架），附出處。
       - 位置二選一，實作時判：Claude Code 的 hook（repo 的 `.claude/settings.json`，跟著版本走）或 git hook（`core.hooksPath`，人和 agent 都適用）。
       - 每個 hook 附「該擋」與「不該擋」的測試輸入；擋下時寫 log，供里程碑校準。
       - **去留看檢查的效果，不看擋下次數**（主會話 12-19 判，兩份審查都指出：流程照做時 hook 本來就不擋，「長期沒擋過就拿掉」會把有效的 hook 拿掉）。里程碑時數三個：
         1. L1 失敗裡屬本機檢查該抓的類（警告閘、全 `ctest -L cpu` 的回歸）的次數，以及其中當時有通過紀錄的次數（＝檢查內容有洞）與沒有紀錄的次數（＝被繞過）；
         2. hook 擋下的次數、其中誤擋的次數（有紀錄卻被擋，或該 skip 的 tree 被擋）；
         3. 降級（GCC 類未檢）的次數與原因。
         沒有自動拿掉的條件；三個數交主會話判去留。
       - **完成條件**（主會話 12-19 F6）：合併前給使用者看三樣，使用者同意才算定案：`.claude/settings.json`（或 git hook 設定）的實際 diff；擋下／放行的測試輸入表（哪些指令被擋、哪些放行）；上面的**主機使用規則**（本機檢查不經主會話排程、讓位靠固定預留、磁碟上限），以及 **Mac 的負載**（每次推送在 MacBook 建這次涉及的目標、解析不出就建全部；12-20 補，should 3）。
       - 範圍：本機檢查分兩段，紀錄分開記（主會話 12-19 判，兩份審查都指出文件類檢查原本幾乎不會執行）。
         - **文件段**：每個 tree 都跑，不需要建置，數秒內跑完。`resident-trim`、`handoff-split`、`process-doc` 合併之前只提示、不擋（10.5 開頭）。內容：HANDOFF 現況 ≤40 行、AGENTS ≤60 行（含 @ 匯入的位元組上限，10.9）、新加的批次文件第一行有批次標記（10.9）。
         - **建置段**：L1 會 skip 的 tree（例：只改文件）豁免。通過紀錄也照 docs-increment 的道理沿用（12-20 補，should 2）：這個 tree 和某個有建置段通過紀錄的 tree 之間只差文件，就不重建。hook 直接呼叫 CI 用的那份範圍判斷，不在 hook 裡另寫一套（兩份會漸漸不一致）（主會話 12-19）。
       - 本機檢查的耗時（跟上 gyo2 後 tree 變了要重跑，所以耗時要和內容一起定）：**不在 Mac 實跑**（重負載要先取得使用者同意），先取既有資料：
         - 本機建置目錄的 `Testing/Temporary/CTestCostData.txt`（只讀）：`build/target/_build/test/` 那份停在 11-12、只有 153 個測試（現在約 339 個），**不夠用**。
         - L1 一次綠的 run（50001676289，#517）的步驟時間（1 次 API 呼叫）：macos-arm64「Run CPU, headless and shader tests」411 s、「Build the registered graph and its tests」2428 s（從頭建）；linux-x64 對應 116 s、1673 s。也就是說，測試本身約 2～7 分，成本主要在建置；本機若是增量建置，耗時取決於改了什麼，不是固定值。
         - 兩者合起來仍不知道「本機增量建置＋全 ctest -L cpu」的實際耗時。要量時寫清楚量什麼、預估多久，交主會話問使用者。
         - 本機檢查不一定放 Mac：放 Linux 主機更合適的話，Mac 的耗時就不是問題。和警告實測的結果一起判。
         - **hook 開始擋 push 之前先量**（主會話 12-19 判，純淨審查 B1：耗時沒量就擋 push）：在 Linux 主機以本機檢查的上限（4 CPU／8 GiB）量兩種耗時：從頭建（ccache 已有內容）＋全 `ctest -L cpu`，與增量建＋全 `ctest -L cpu`。從頭建超過 20 min 的話，hook 先以「只提示、不擋」上線，量到的數字交主會話判。同一步在 Mac 對全部目標開一次 `-Wshadow` 量既有警告（12-20 補，should 1：多出的 2 處只在出事的目標量過；Mac 重負載，事先取得使用者同意）；數量少就併進第 0 步修，多就改讓 Mac 段經 `warning_gate.py` 加 macOS 基準判。
       - 先後：警告實測 → 定出本機檢查的內容 → hook。之前討論過的其他 hook 候選（gh `--interval`、Linux 主機的範圍等）和瓶頸無關，不放進這一批。
   - 第二是卡片之間的等待（51 次跟上 merge）。流程文件要有一個要素講「合併順序與相依」：哪些卡會改同一批檔、誰先合、後面的怎麼跟。這是主會話框架沒列的。跟上主線的 merge 只在最後一輪 L1 之前做一次，「L1 綠」以最新一輪的 base 是否等於 master tip 判（第 5 節、10.1 的讀法）。
   - 第三才是突變：`mutation-select`（縮選取）與 `mutation-cost`（按檔分段、ccache、編譯失敗樣本移出 configure）。兩批都減少「排隊等 Linux」，先後照 10.1：先 `mutation-cost`（不改判定，風險低，直接縮每條的時間），再 `mutation-select`。
3. **人手清單與自動產生是兩種驗證器，不是二選一**（10.4）：人手清單的 `expect` 寫了「哪條測試、因為什麼失敗」，守的是宣告裡的契約條款；自動產生量的是測試夠不夠（adequacy）。流程文件的「風險 × 驗證器」表把兩者分開列：契約條款 → 人手清單（數量由宣告定）；改動行 → 自動產生（日常、少量）；全量 → 只在里程碑。
   - **10.3 合判「高」之後**（12-19）：日常的主要驗證器是改動行的自動產生（§2.1）。卡片不再為條款以外的行寫人手突變；宣告寫明「這條契約由突變 X 守」的才寫。
4. **核准關卡數也是驗證器的一種，依風險決定**：現在每張卡兩道核准（動工前、合併前；合併已有常設授權 `-1216-merge-when-done`）。下段的卡能不能只留動工前核准，放進「風險 × 驗證器」表一起定。這會改使用者的決定，到時要問。
5. **決策紀錄的發現要用上**（[decision-record](decision-record/README.zh-Hant.md) 4.2、4.3）：停得下來的，都是寫在宣告裡、可以數的條件；寫在記憶裡的判斷原則常沒觸發。流程文件的關卡與退回條件寫成可數的（第幾輪、哪個門檻、哪個檔），不寫成判斷原則。
6. **設計審查與純淨審查：兩者每批都留，排在最後一次 L1 之前**（使用者 12-19 問「調整後的審查階段去哪裡（設計+純淨）還是說效果不好？」）。
   - 效果：[規則效果表](harness-rule-effect.zh-Hant.md)第 1、2.3 節：審查層抓到 17 列；純淨審查與設計審查抓到的是不同種類（前者：同一集合兩種意思、重複表示、用狀態推事件；後者：超出宣告、偏離 Bevy、格式改了沒標修訂），兩者都留。10.1 裡審查後修改的 commit 之前的間隔合計 35 h（約 5%），不是瓶頸。沒有資料顯示效果不好。
   - 順序：實作＋測試 → 本機檢查 → 設計審查＋純淨審查（突變同時跑）→ 照審查改完 → L1 → 合併。審查會改程式，和 L1 並行會多一輪 L1，正好加重 10.1 的頭號瓶頸。
   - 審查修補不設輪數上限，走時間盒（第 5 節）。審查改了程式之後突變結果怎麼算，見 §2.1「身分與種子」。
   - 「風險 × 驗證器」表對審查只決定模型（純淨審查：機制級 Fable、其他 Opus，第 3 節 navigator 的改動）、輪數與敵對式檢查要不要加；不決定拿掉其中一種。

**漏了的**：上面 2 的「合併順序與相依」；L1 本身的耗時（每 PR 約 4 h，主會話 12-19 補）；以及里程碑校準的對象要包含**流程文件本身**（每個里程碑用 `pr-timing` 的腳本重算 10.1，看哪一環變快或變慢）。

### 10.3 對照組：自動產生的突變（2(b)，等主會話排 Linux 時段）

目的：量人手清單有沒有過擬合，也就是「人寫的突變都殺得死，但同一份程式隨手改一行就殺不死」。

- **檔案**：`engine/ecs/kernel/src/World.cpp`（2123 行，人手 282 條，`gyo_kernel_tests`）、`engine/modules/net/src/Replication.cpp`（3176 行，人手 182 條，`gyo_net_tests`）、`games/object_fps_pvp/src/world/PvpWorld.cpp`（2682 行，人手 210 條，`gyo_object_fps_pvp_world_tests`）。head 用排時段當下的 `origin/gyo2`。
- **產生規則**（固定、可重現；仿 Mull `cxx_default` 與 cargo-mutants 的運算子類，不用它們的工具）：只看非註解、非 `#include`、非 `assert` 的程式行；每行最多產生一條，運算子依序取第一個能套的：
  1. 關係：`<`↔`<=`、`>`↔`>=`、`==`↔`!=`
  2. 邏輯：`&&`↔`||`、去掉 `!`
  3. 算術：`+`↔`-`、`++`↔`--`
  4. 常數：`true`↔`false`、`0`↔`1`（只對獨立的字面值）
  5. 回傳：`return <expr>;` 改成 `return {};`（只在函式回傳型別能預設建構時；判斷不了就跳過）
  `find` 用整行（含縮排），在檔案裡必須剛好一處，否則跳過該行。用固定種子從候選裡每檔抽 40 條，共 120 條。
- **跑法**：沿用 `run_mutations.py`（只給 `target`、不給 `cases`，跑整個目標）；不加進任何清單、不補測試。編譯失敗的算「無效」，不計入存活率。
- **量**：每檔的存活率（存活／有效）；和人手清單同檔的存活率（應近 0）比較。存活的抽 20 條分類：等價突變／契約內的測試缺口／契約外（實作細節）／到不了的程式。
- **份量與估時**：每條約「建置＋跑整個目標」：kernel 約 15 s＋測試、PvpWorld 約 98 s＋測試（10.1 與 §2.2 的量測；測試時間未量）。三檔各一段（2 CPU／4 GiB），預估牆鐘 2.5～4 h，6 CPU。準備（產生器＋抽查）2 h；分類 2 h。
- **判讀的界線**（看結果之前定，12-19；每檔各自判，三檔都判完再合起來看）：
  - **低**：存活率（存活／有效）≤ 15%，而且抽樣的 20 條存活裡「契約內的測試缺口」≤ 3 條 → 人手清單沒有明顯過擬合，維持「契約條款用人手、改動行用自動」。
  - **高**：存活率 ≥ 30%，或「契約內的測試缺口」≥ 8／20 → 人手清單只守到人想到的地方；日常改以自動產生（改動行）為主，人手只留給宣告裡的條款。
  - 其他 → 交主會話一起判。
  - 另外用 Google 的角度一起看（10.7 補充 1）：存活的突變裡有多少落在「篩掉也不可惜」的行（log、時間、除錯輸出等）；若佔多數，人手的力氣改放在篩除規則，而不是產生清單。
  - 存活少於 20 條時全部分類，缺口的條數照比例換算（例：存活 10 條、缺口 2 條 ≈ 4／20）。
- **排程**：head 用 `origin/gyo2` `011735fe9`（程式和 §2.2 量測的 `7f1c663f8` 相同）。等佇列卡的單段重跑結束、主會話通知後才開；同時只建一個 seed。本卡不自己開始。

**結果（12-19 跑完；證據 `build/evidence/v8-arch-gyo2-harness/control-group/`，逐條分類在 `results.md`）**：
- 跑法照上面，計數規則在開跑前寫進同目錄 `README.md`（build_failed 算無效、timeout 算殺掉）。baseline 三個測試程式都通過；牆鐘 64 min（PvpWorld 那段最久），比預估的 2.5～4 h 短。
- 每檔（有效＝killed＋survived＋timeout；timeout 0、stale／no_case 0）：
  - `World.cpp`：有效 37、存活 6 → **16.2%**（無效 3）。人手清單同檔 0／289。
  - `Replication.cpp`：有效 39、存活 16 → **41.0%**（無效 1）。人手清單同檔約 0.6%。
  - `PvpWorld.cpp`：有效 36、存活 7 → **19.4%**（無效 4）。人手清單同檔約 0.5%。
  - 無效 8 條裡 7 條是字串串接的 `+`→`-`，產生器的已知缺點。
- 分類（存活都不到 20 條，全部分類；本卡讀原始碼判斷，沒寫測試驗證，標「推定」的沒追完所有路徑）：
  - `World.cpp` 6：等價 3、契約內缺口 1（observer 的 callSerial 改 `--` 後序號重複，過期 handle 檢查失效）、契約外且可篩除 2（只改錯誤訊息文字）→ 缺口約 3.3／20。
  - `Replication.cpp` 16：等價 7、到不了 1、契約外 3（可篩除 1）、契約內缺口 5（attach 時 wire 0、resource wire 上限的越界、等待關係寫入失敗不回傳錯誤、未換入仍送上行、握手樣本數的邊界）→ 約 6.3／20。
  - `PvpWorld.cpp` 7：等價 2、契約內缺口 5（站著不先確認腳下、出生點卡牆不拒、離開不拿掉 PeerControls、開局期限晚一 tick、攜帶彈數多算 1）→ 約 14.3／20。
- 依界線（沒改）：`World.cpp` **其他**（存活率 >15%、缺口 >3）；`Replication.cpp` **高**（存活率 ≥30%）；`PvpWorld.cpp` **高**（缺口 ≥8）。三檔合起來：兩檔高、一檔其他，交主會話合判；本卡的讀法偏「高」：人手清單守住宣告寫到的條款，同檔的錯誤路徑、邊界、初值、清理大多沒守到（三檔共 11 條契約內缺口）。
- Google 的角度：可篩除的 3／29，不是多數，人手的力氣不改放在篩除規則。
- 補充（不改判讀）：存活裡等價＋到不了 13／29，多數來自「常數 0↔1 套在會被覆寫的初值」和「相等時寫入同值的 `>`→`>=`」。從分母扣掉後約 9%／26%／15%。這是 10.8 運算子排序要用的資料：這兩種先降權。
- **合判：高**（主會話 12-19）。
  - 兩檔照界線就是高。`World.cpp` 是「其他」，但缺口 3.3／20 已超過「低」的上限 3／20，不能算低。
  - 三檔共 11 條契約內缺口，同檔的人手清單存活近 0：人手沒守到的正是錯誤路徑、邊界、初值、清理。
  - 扣掉等價後的數字不拿來改判。
  - 照「高」的分支改：日常以改動行的自動產生為主，人手只留給宣告裡的條款。改了 10.2 第 3 點、§2.1、10.5、10.8。
  - 11 條缺口的位置與建議測試列在 `results.md`。主會話在健檢 H 收尾後開卡處理，本卡不補。

### 10.4 業界做法（查證）

本機沒有 PIT、Stryker、Mull、cargo-mutants 的原始碼，以下依官方文件（12-19 讀；Opus 子代理讀取並逐字引用，本卡未逐條重讀）：

| 工具 | 突變從哪來 | 只對改動行 | 每條跑哪些測試 |
|---|---|---|---|
| PIT | 內建運算子作用在 bytecode（pitest.org basic_concepts、mutators） | 開源版只有 history 重用；git diff 限定是 arcmutate 的付費功能（maven 頁的 `+GIT(from[HEAD~1])`）；`scmMutationCoverage` 未查證 | 先跑行覆蓋，依覆蓋與測試時間挑測試 |
| Stryker | 內建 mutators；可排除、可忽略樣式，沒有手寫突變 | `--incremental` 比上次報告；`--mutate file:start-end` 可餵行範圍 | 預設 `perTest`：只跑覆蓋該突變的測試 |
| Mull（C/C++） | 內建運算子作用在 LLVM bitcode（`cxx_default` 等） | `gitDiffRef`＋`gitProjectRoot` | 每條跑整個測試程式；覆蓋只用來跳過沒覆蓋的行 |
| cargo-mutants | 內建規則（genres） | `--in-diff DIFF_FILE` | 依 package，不依覆蓋 |

結論：四家都**自動產生**、**不維護人手清單**；人只能排除或限定範圍。GYO 的人手清單（`find`／`replace`／`expect`）在業界沒有對應；它的 `expect`（哪條測試、因為什麼失敗）比較接近「契約條款的守衛」，不是 adequacy 量測。這是 10.2 第 3 點把兩者分開的理由。Mull 要 clang／LLVM，GYO 的 Linux 用 g++、Windows 用 MSVC，所以 10.3 只借運算子類，不借工具。

### 10.5 批次的改變

- **#528 合併後的順序**（主會話 12-19 判；使用者問 hook 什麼時候能跟上）：
  1. `harness-hooks` 排最前面，和 `harness-dead-refs` 並行：兩者改的檔不重疊、互不依賴。hooks 只依賴 `build/ci/common/warning_gate.py`（已在 master）與自己的第 0 步。
  2. 其餘照本節與第 2 節原本的先後（突變三批是 `mutation-cost` → `mutation-ledger` → `mutation-select`；`cold-store` 和 `handoff-split` 同一時段，10.9）。
  3. 本機檢查文件段的「現況 ≤40 行、AGENTS ≤60 行、批次標記、〈後續小事〉的觸發欄」，在 `resident-trim`、`handoff-split`、`process-doc` 都合併之前**只提示、不擋**：這些檔還沒整理成新的形狀，現在擋會擋住所有卡。三批都合併後才改成擋。
- **`harness-hooks` 的估時**（本卡粗估，未含審查的等待；process-doc 時和其他批一起重估）：
  - 第 0 步：拿掉 6 處 `DOWNLOAD_EXTRACT_TIMESTAMP TRUE`、修 `PickupTests.cpp:812`、`SafehouseTests.cpp:512` 兩處 `-Wshadow`、重做 SDL 對照 2（Linux 主機機器時間約 30 min：12-19 實測從頭建 987 s＋增量 755 s）→ **2～3 h**。
  - 第 1 步：在 Linux 主機以 4 CPU／8 GiB 量從頭建（ccache 有內容）與增量建，各加全 `ctest -L cpu`（機器時間約 1 h，4 CPU 下未量）→ **2～3 h**。
  - hook 本體 → **12～18 h**：
    - 本機檢查 hook（tree hash 紀錄、呼叫 CI 範圍判斷、文件段、Mac 段的目標解析、Linux 段的容器、`git bundle`、volume 與磁碟規則、降級、seed 排隊；「該擋／不該擋」的測試輸入）8～12 h；
    - 提示 hook（壓縮後重新載入、時間盒計時，含先驗證能否從會話紀錄算出實際工作時間）3～5 h；
    - F6 給使用者看的材料（設定的 diff、擋下／放行表、主機使用規則）約 1 h。
  - 合計 **16～24 h**。

- `harness-process-doc`：**主軸**。內容改成四要素＋10.2 加的兩項（合併順序與相依、里程碑重算 10.1 的工具）；產出一份流程文件（環節與關卡、失敗退回表、風險 × 驗證器表、里程碑清單）。估時要在 10.3 的數據出來後重估（現在的 4 h 不夠）。
- 里程碑全量保留的理由，加上 §2.1 限界的兩類（replace 的符號被刪、殺手前多了新的失敗點），這兩類每個 PR 的選取結構上抓不到。
- `harness-mutation-ledger`：**加回，用途改**（10.8）：不做 rolling，全量仍只在里程碑；改成給上限內的挑選、`killed_by`、篩除規則用。順序改成 `mutation-cost` → `mutation-ledger` → `mutation-select`（select 要用台帳）。估時在 process-doc 時重估。
- `harness-mutation-cost` 排在 `harness-mutation-select` 之前（10.2 第 2 點）。
- `harness-mutation-cost` 的驗收加一項（主會話 12-20，#545 第 6.1 節）：Linux 容器的 ccache 落地後，用本機檢查的 Linux 段（4 CPU／8 GiB）重量每張新卡的首次建置（#545 實測冷建置 1898 s），結果交主會話判本機檢查要不要從只提示改成擋（機制台帳）。
- 設計審查、純淨審查：每批都留，排在最後一次 L1 之前（10.2 第 6 點）。
- `harness-process-doc` 的里程碑重算工具加上 token（10.6）。
- `harness-process-doc` 加入 10.7 的補充 2～5（PR 大小門檻、不穩定測試的去處、審查的交代、審查 token 比例與里程碑時問使用者一次）。
- `harness-process-doc` 加入 10.9 的批次標記：建立時就寫；要改的地方含批次表〈開卡 brief 的固定項〉（`rebuild-batch-plan.zh-Hant.md:27`）。核對放在本機檢查的文件段（每個 tree 都跑，10.2 第 2 點）。
- **里程碑的觸發**（主會話 12-19 判，純淨審查 S4）：搬 master 這類大合併之前，或每合併 **23 個改程式的 PR**，先到者觸發。23 取自 10.1：最近 30 個 PR 裡改程式的是 23 個（約 7 天），這樣每次里程碑用 `pr-timing` 重算的 30 個 PR 和上次不重疊。
  - **誰觸發**（使用者 12-19 同意本卡建議）：合併步驟的腳本（`tools/merge_step.py`，`process-doc` 那批做）計數上次里程碑以來合併的改程式 PR，到 23 就通知主會話，不靠人記。腳本落地之前，主會話手動數，數到就記在 HANDOFF 現況（12-20）。
  - **關卡**：每次里程碑產出一份報告，下面幾項都要有才算完成：快照 commit（10.8）；校準的數字（漏抓率、本機檢查 hook 的三個數、降級次數、時間盒超時次數）；〈後續小事〉的清點（下一點）。
  - **〈後續小事〉的閉環**（使用者 12-19：「經常忘了，然後挖墳才發現有未處理的東西」）：
    - 進得去：每一列的「什麼時候做」欄必須寫由什麼事件或哪一批接手；本機檢查的文件段擋下這欄空著的列。
    - 出得來：里程碑逐列清點，每列只能是三種狀態之一：已完成（寫 commit）、改期（寫新的觸發條件）、不做（寫理由）。沒有狀態的列不算清點完成。
  - **退回**（數字超過門檻→動作，交主會話）：漏抓率 > 0 → 調高上限係數 7；L1 仍失敗在本機檢查該抓的類 → 查檢查內容的洞；降級次數多 → 檢討主機的可用性；時間盒超時多 → 看估時方法。
- 人手清單的去留（10.3 合判「高」，12-19）：日常以改動行的自動產生為主，人手只留給宣告裡的條款；既有清單不刪，條款以外的條目留不留看里程碑的漏抓率。
  - `harness-mutation-select` 加入自動產生（§2.1「改動行的自動產生」）：五類運算子、字串串接不產生、兩種降權、target 的推法、不寫進清單。估時加 4～6 h，檢證者加驗兩項。
  - 10.8 上限的第 3 步（運算子排序）從「取決於 10.3」改成適用。
- 建置設定掛點：**改判，收進 `harness-mutation-cost`**（主會話 12-19 轉來佇列卡查到的事實，本卡在 `b910406cc` 重看過：`tests/common/mutation/container_run.py` sha256 `d78574f5`）。mold 仍不做（§2.2：link 只佔 0.4～8%）。
  - **事實**：`PRESET = "test"`（:54）與 `BUILD_DIR`（:55）寫死；seed 固定跑 `cmake --preset test`、`cmake --build --preset test`（:646、:648），加不了 cache 變數；容器的環境變數只帶 `GOTOOLCHAIN` 和 `HOME`（:461）。`CMakePresets.json` 沒有 sanitizer 的 preset（只有 base、dev、test、core、ci-*）。結果：audio 的 tsan／asan 清單（6 條）在 runner 裡跑不了，佇列卡只好手動起容器、用 `run_mutations.py --build-dir` 跑。
  - **先前不做的理由不成立了**：當時把掛點只看成給 mold 用；現在至少有兩個實際用途，而且第一個本來就在 `mutation-cost` 裡：
    1. ccache 要設 `CMAKE_CXX_COMPILER_LAUNCHER`（cache 變數）和 `CCACHE_DIR`（環境變數）；
    2. sanitizer 清單要另外的 flags（`CMAKE_CXX_FLAGS` 等）和環境變數（`TSAN_OPTIONS`、`ASAN_OPTIONS`）。
    同一個傳遞機制同時解決兩件，分開做反而要改兩次 `container_run.py`（10.5 已寫明 cost、ledger、select 三批都改它、不並行）。
  - **做法**：runner 不寫死，只原樣傳遞。
    - 註（12-21）：實作時改了。`--preset`／`--cache`／`--env` 這組命令列參數沒有做，改成清單頂層的 `build` 欄位對到 `tests/common/mutation/builds.json`；建置目錄由建置名稱決定（`build/target/_build/<名稱>`），不從 `binaryDir` 推。理由見 `harness-mutation-cost-declaration.zh-Hant.md` 第 9 節（修訂 2）。下面「清單↔建置的對應」照原樣做了。
    - `--preset NAME`（預設 `test`，維持現況）、可重複的 `--cache VAR=VALUE`（接在 `cmake --preset` 後成為 `-DVAR=VALUE`）、可重複的 `--env NAME=VALUE`（成為容器的 `-e`）。
    - `BUILD_DIR` 從 `CMakePresets.json` 該 preset 的 `binaryDir` 推出，不再寫死 `test`。
    - 這三樣記進 plan 檔，seed 與之後的每段都用同一份；台帳的 `summary.json`（10.8）也記一次，不同建置設定的結果才分得開。
    - ~~不改突變清單的格式，由呼叫的人給設定~~（主會話 12-19 改：這會讓健檢 H 的錯再發生——tsan 那 5 條被當成 survived，就是全量的編排不知道這份清單要 sanitizer 建置；select 改到 `SPSCRing.hpp` 也會選到 tsan 清單，呼叫的人不會每次記得。照 A-best「每次都必須發生的事交給程式」，清單和建置的對應要能機械判斷。）
  - **清單↔建置的對應**（新增可省略欄位，屬資料格式的改動）：
    - 清單頂層加可省略的 `"build": "<名稱>"`，省略時等於 `test`。舊清單不必改。
    - 名稱對到設定（`preset`、`cache`、`env`）的表只放一處：`tests/common/mutation/builds.json`。例：`tsan` → `test` preset＋`CMAKE_CXX_FLAGS=-fsanitize=thread`＋`TSAN_OPTIONS=ignore_interceptors_accesses=0`；`asan` 照 asan 清單 description 寫的設定。現在這些只寫在兩份清單的 `description` 散文裡（`docs/architecture/plans/audio/scripts/mutations-tsan.json`、`mutations-asan.json`，`b910406cc`），改成欄位後散文只留說明。
    - **plan**：依 `build` 分組，不同建置用不同的 seed（照舊同時只建一個 seed），各組的段只複製自己那組的 seed。
    - **執行時的檢查放在 `run_mutations.py`**（容器和手動 `--build-dir` 兩條路都經過它）：讀 `<build-dir>/CMakeCache.txt`，清單要求的建置在 `builds.json` 裡的每個 cache 變數都要和 cache 一致；不一致就報錯、不跑，不靜默跑出假的 survived。環境變數也由 `run_mutations.py` 依 `builds.json` 自己設，不靠呼叫的人。
    - **不沿用 `environment` 欄位**：`segment.json`／`run.json` 的 `environment`（`cpu`／`gpu`）是同一份建置裡的**執行步驟**，由 `container_run.py` 依「檢查該突變的 CTest 測試有沒有 `gpu` 標籤」逐條推出（`:740`、`:769`；`gpu` 時加 Xvfb 與 Lavapipe 的環境，`:774`），對應 L1 Linux 的 CPU／GPU 兩步。`build` 是**編譯出來的東西不同**、要另一個 seed，按清單決定。兩者是兩個軸：一條 tsan 突變也可以是 `cpu` 步驟。結果檔另記 `build`，和 `environment` 並列。
    - 舊 runner 不會拒絕新欄位（`run_mutations.py` 和 `container_run.py` 都不檢查清單的 `version`，未知欄位直接忽略），所以 `version` 不升。runner 一律用被測 commit 自己的版本，新清單不會落到舊 runner 手上。
  - **改判定的檢證**（新增欄位會改判定的輸入）：
    1. 舊清單在新 runner 下，結果和原來一樣：用健檢 H 的 `b910406cc` 結果，抽每份清單一段重跑比對。
    2. tsan／asan 清單（6 條）在新 runner 下，和佇列卡手動跑的一致。
    3. 故意用 `test` 建置去跑 tsan 清單，要報錯、不跑（反例，確認不會再出假的 survived）。
  - **驗收**：見上面改判定的檢證三項。估時加 3～5 h（原本 1～2 h，加上清單欄位、`builds.json`、分組 seed、`CMakeCache` 檢查），在 process-doc 時和其他批一起重估。
- `harness-hooks`：從「不做」改成「L1 前本機檢查定案後做，用來保證檢查一定被執行」（主會話 12-19 改判，10.2 第 2 點）。範圍只限本機檢查這一個 hook。
  - **先後（主會話 12-19 判）**：`harness-hooks` 排在 `mutation-cost`、`mutation-ledger`、`mutation-select` **之前**。hooks 依賴的是 `warning_gate.py` 與第 0 步的 SDL 修正，不依賴突變那三批；這樣才符合 10.2 第 2 點「L1 第一、突變第三」。`container_run.py` 的 seed 上限仍留在突變那幾批；落地前本機檢查遇到 seed 在跑就排隊（10.2 第 2 點）。
  - 第 0 步（主會話 12-19）：拿掉 6 處 `DOWNLOAD_EXTRACT_TIMESTAMP TRUE`，重做 SDL 的對照 2 要成功；同一步修 `PickupTests.cpp:812`、`SafehouseTests.cpp:512` 兩處 structured binding 的 `-Wshadow` 警告（主會話 12-19 判 A），Mac 段開 `-Wshadow` 單一目標建置不再報這兩處。和 hook 同一個 PR，在 hook 之前做。
  - 第 1 步：在 4 CPU 下量從頭建與增量建的耗時；從頭建超過 20 min，hook 先「只提示、不擋」上線，數字交主會話（10.2 第 2 點）。
  - 本機檢查兩類都涵蓋（Mac clang `-Wshadow`、Linux GCC＋警告閘），分文件段與建置段；主機不可用時降級；Linux 主機的讓位與每張卡一個 volume 見 10.2 第 2 點。
  - **提示 hook（不擋，使用者 12-19 同意）**：一支腳本做兩件事，都只是往上下文塞一段話，不擋任何工具。
    1. **壓縮後重新載入**：SessionStart（壓縮後的那一次）注入 HANDOFF「現況」（≤40 行，10.9 的上限）與流程文件的路徑。三家參考實作都這樣做（敵對式檢查 O-S15）；記憶裡也不只一次記過「壓縮後要重讀紀錄」。
    2. **時間盒提示**：只在 brief 或宣告有「時間盒」欄位時計時（第 5 節）；累計 Agent 實際工作的時間（不算等使用者、等 L1、等 Linux 主機）；超過估時 1.5 倍時，每次工具呼叫後注入「已超過時間盒，停下回報」，並寫 log 供里程碑計數。
       - 不擋工具：查到一半被硬擋，可能留下做到一半的狀態。
       - 未確認：hook 能不能從 Claude Code 的會話紀錄算出「實際工作時間」，實作時先驗證；做不到就停下回報，不改用牆上時間（10.1：72% 的時間是等待，牆上時間會在大家都在等的時候響）。
       - **退役條件**（使用者 12-19：「時間盒子需要標記退役條件」）：連續兩個里程碑，填了時間盒的工作裡超過估時 1.5 倍的不到 10%（而且至少有 10 件樣本），時間盒提示這一部分退役；欄位與「超過就停下回報」的規則留在流程文件。理由：提示只在超時之後才響，不會讓工作在 1.5 倍之內結束；超時很少，表示問題本身已經不在，和本機檢查 hook「照做時本來就不擋」不同（10.2 第 2 點）。退役由主會話在里程碑報告裡提，使用者定。
    - 會擋人的 hook 只有本機檢查一支（冷庫不再用 hook，10.9）；這支只提示。
  - 對全部目標加 `-Wshadow` 旗標不在這批：和〈後續小事〉的「警告旗標收成共用函式」同一批（那兩處的修正在本批第 0 步）。完成條件加 F6：合併前給使用者看設定的實際 diff、擋下／放行的測試輸入表，以及 Linux 主機的使用規則（10.2 第 2 點），使用者同意才算定案。第 1.1 節「第 2 步 hooks：不做」與第 7 節「不加 hooks」以本條為準。
- §2 的樹與表在 process-doc 的內容定下來時一起改；這次先在本節記錄。

### 10.6 量 token（使用者 12-19：「把量 token 的方法也寫進方案」）

目的：調整前後每個 PR 用掉多少 token、花在哪個環節，和 10.1 的耗時並列。跟 10.1 一樣只讀既有資料，不新增手動紀錄；收進里程碑重算 10.1 的同一支工具。

**資料來源**（12-19 在本卡自己的紀錄上確認過欄位）：

- 本機每個會話的紀錄 `~/.claude/projects/<工作目錄>/<sessionId>.jsonl`；子代理在 `<sessionId>/subagents/agent-*.jsonl`（`isSidechain` 為 true）。
- 每則助理訊息有 `message.usage`（`input_tokens`、`cache_creation_input_tokens`、`cache_read_input_tokens`、`output_tokens`）、`message.model`、`message.id`、`gitBranch`、`timestamp`。
- 同一個 `message.id` 會出現在好幾列（本卡：284 個 id、522 列），每列帶同一份 usage。**要按 `message.id` 去重**，否則會重複計算。

**算法**：

1. 掃所有 GYO 工作目錄的紀錄與子代理紀錄，按 `message.id` 去重。
2. 用 `gitBranch` 對到 PR 的 `headRefName`（10.1 的 `prs.json`）。分支是 `gyo2` 或 `master` 的（主會話的合併、協調）另列「主會話」，不攤進各 PR。
3. 用 `timestamp` 對 10.1 的環節界線（第一個 commit、各次 L1、審查、合併），把每則訊息歸到環節。
4. 四種 token 分開列，再按模型分（Opus／Fable／Sonnet），不合成一個數字：cache 讀取和輸出的成本差很多，合成一個數字會看不出是哪一種在漲。
5. 輸出放主 checkout `build/evidence/<批次>/token/`，**只放彙總數字**，不複製紀錄內容。

**用法**：

- 里程碑時重算，比較調整前後同類 PR 的中位數；特別看 10.2 第 6 點擔心的兩項：L1 失敗後的來回，以及流程文件的固定成本（每個會話一開頭的 cache 建立）。
- 樣本：本卡主線（不含子代理，含壓縮前）：輸出 70 萬、cache 讀取 1.11 億、cache 建立 299 萬、未快取輸入 1196。cache 讀取的量是輸出的 150 倍，所以常駐內容和對話長度很可能是大頭（推論，未分環節）。

**量不到的**：雲端會話與其他機器上的會話（紀錄不在本機）；已刪除的會話；Claude Code 可能會清理舊紀錄（保留天數未確認，第一次跑時要先查最早的紀錄日期）。這些在報告裡列成「不在樣本內」，不估算。

### 10.7 和 Google、OpenAI、Anthropic 的對照（使用者 12-19：「調整後的方案，用來和google、open ai、claude 自己的方案做對比」）

來源只取第一手（公司的工程部落格、官方文件、自家工程師的論文、《Software Engineering at Google》）。由子代理（Opus／medium）讀原頁整理；下表每條都讀過原頁，只看到搜尋摘要的另列在「未確認」。**OpenAI 與 Anthropic 都沒找到公開提過突變測試**：這是沒找到（搜尋不算徹底），不是確認沒用。

**來源**

| 代號 | 頁面 |
|---|---|
| G-review | https://abseil.io/resources/swe-book/html/ch19.html （Critique 與 presubmit） |
| G-small | https://google.github.io/eng-practices/review/developer/small-cls.html |
| G-ci | https://abseil.io/resources/swe-book/html/ch23.html （presubmit／post-submit、TAP、發行候選版） |
| G-flaky | https://abseil.io/resources/swe-book/html/ch11.html |
| G-mut18 | https://research.google/pubs/state-of-mutation-testing-at-google/ |
| G-mut21 | https://ar5iv.labs.arxiv.org/html/2102.11378 （Practical Mutation Testing at Scale；只讀了前約 100k／131k 字） |
| G-mut21b | https://arxiv.org/abs/2103.07189 （Does mutation testing improve testing practices?） |
| G-prod | https://abseil.io/resources/swe-book/html/ch07.html |
| G-dora | https://dora.dev/guides/dora-metrics-four-keys/ |
| O-harness | https://openai.com/index/harness-engineering/ |
| O-review | https://openai.com/safety-alignment/scaling-code-verification/ |
| O-best | https://learn.chatgpt.com/guides/best-practices |
| A-best | https://code.claude.com/docs/en/best-practices |
| A-hooks | https://code.claude.com/docs/en/hooks-guide |
| A-long | https://www.anthropic.com/engineering/effective-harnesses-for-long-running-agents |
| A-context | https://www.anthropic.com/engineering/effective-context-engineering-for-ai-agents |
| A-multi | https://www.anthropic.com/engineering/multi-agent-research-system |

**未確認**（只看到搜尋摘要）：Google 一次只給開發者看一條突變（G-mut21b 的摘要）；Codex 審查「絕大多數」PR（https://openai.com/index/introducing-upgrades-to-codex/ ）；Anthropic 團隊用 GitHub Actions 自動留 PR 留言（https://claude.com/resources/articles/how-anthropic-teams-use-claude-code ）。

**對照**

| 面向 | 三家（出處） | 本方案（調整後） | 異同 |
|---|---|---|---|
| 改動前 | Anthropic：先寫規格、新會話實作（A-best）；OpenAI：複雜的先計畫（O-best） | 宣告＋動工前核准 | 一致；我們多了人的核准 |
| 改動大小 | Google：約 100 行合理、1000 行通常太大，每個改動都要測試（G-small） | 沒管 | **缺**→補充 2 |
| 本機／presubmit | Google：presubmit 只放快且穩的測試，過了 95%＋也會過其餘的（G-ci）；Anthropic：「每次都必須發生的事，就做成 hook」，強制的集合要小（A-best、A-hooks） | 本機檢查（警告＋全部 CPU 測試）＋只為它設一個會擋的 hook；去留看檢查的效果，不看擋下次數（10.2，12-20 改） | 一致 |
| 審查 | Google：分析器結果直接出現在審查畫面（G-review）；OpenAI：每個 PR 自動審查，寧可少報也要精準（O-review、O-best）；Anthropic：只讀審查子代理、對照規格、略過風格，要它找問題「總會找到一點什麼」（A-best） | 設計審查＋純淨審查，每批都留，排在最後一次 L1 前（10.2 第 6 點） | 形式一致；**精準與對照宣告沒寫**→補充 4 |
| CI | Google：TAP 平均約 11 分鐘可送出（G-ci）；OpenAI：合併關卡少，不穩就重跑（O-harness） | L1 三平台，每 PR 約 4 次、4 h | 比兩家都慢、都嚴；三平台是 Engine 的需要，保留 |
| 突變的範圍 | Google：只做改動且有覆蓋的行，每行最多 1 條（G-mut18、G-mut21） | 只跑改動行、新加或改過的、殺它的測試被改過的 | 方向一致；我們沒有每行上限 |
| 突變的篩除 | Google：100 多條人手的「無用行」規則（log、時間等）；每改動中位數 820 → 7 條（G-mut21） | 人手寫的是**產生**清單 | Google 的人手放在**篩除**那邊→補充 1 |
| 突變的上限 | Google：最多顯示「7 × 檔案數」條，中位數 2 條存活（G-mut21） | 沒有上限 | →補充 1、10.8 |
| 突變的呈現 | Google：當審查留言，有「請修／沒用」，預設不擋送出；82～89% 被評為有用（G-mut21） | 存活都要分類完才算做完（擋合併） | **使用者 12-19 定 A**（主會話轉，原話「1、2都選A」；寫法統一成「突變已分類」，10.8）：存活本身不擋合併，但每條存活都要在核准頁上分好類；宣告條款內的缺口在同一個 PR 補好，其他的登記到〈後續小事〉或交里程碑。比過的選項：B 只要有存活就擋（對照組存活率 16～41%，幾乎每個 PR 都會被擋）；C 完全不擋、只記台帳（條款缺口可能悄悄留下） |
| 突變種類 | Google：依歷史的存活率與有用率挑運算子，比隨機好約四到五成（G-mut21） | `mutation-select` 方向相近 | 台帳加回（10.8） |
| 說明文件 | OpenAI：AGENTS.md 約 100 行當目錄（O-harness）；Anthropic：CLAUDE.md 要短，主要放測試與 lint 指令（A-best） | resident-trim、AGENTS 只留核心 | 一致 |
| 結構守衛 | OpenAI：自訂 linter、結構測試守分層與依賴方向；背景 agent 定期掃偏離、開小 PR（O-harness） | 不加防誤用的守衛，只守寫明的契約；整理靠審查、圖書管理員、里程碑的模組級審查 | 不同，照使用者既有方向；我們的掃描是里程碑時做，不是持續 |
| 里程碑 | Google：發行候選版從全綠的版本切出，再重跑整套（G-ci） | 全量突變只在里程碑 | 一致 |
| 不穩定測試 | Google：要修，重跑只會延後修因；約 1% 時測試開始失去價值（G-flaky）；OpenAI：重跑（O-harness） | 失敗退回表沒寫 | **缺**→補充 3，取 Google 的做法 |
| 量速度 | Google／DORA：改動交付時間、改動失敗率等（G-dora）；Google 不用行數，系統 log 加問卷（G-prod） | 核准→合併的時間（10.1）、L1 失敗率 | 一致；缺主觀感受→補充 5 |
| 量 token | Anthropic：agent 約聊天的 4 倍、多代理約 15 倍，token 用量解釋 80% 的表現差異（A-multi）；子代理回傳 1000～2000 token 的摘要（A-context）；OpenAI：審查只用產生方 token 的一小部分（O-review） | 10.6 分模型、分環節量 | 缺「審查 ÷ 實作」比例→補充 5 |

**五項補充**（主會話 12-19 同意，括號是主會話的意見）

1. **每個改動的突變條數上限，以及人手的力氣放在篩除那一邊**：併進 10.3 的判讀（已加一條），對照組的結果用這個角度一起判。上限的數字等 10.3 後定。
2. **PR 大小**：寫成可以數的條件（改動行數的門檻）。門檻從 10.1 的 30 個 PR 算「大小 × L1 失敗次數」的關係得出，不照抄 Google 的 100／1000 行。由 `harness-process-doc` 用 10.1 的資料算，算出前不設門檻。
3. **不穩定的測試**：失敗退回表加一類「不穩定」→ 退回去修（找修因），不靠重跑通過；10.1 的 22 次失敗裡有 1 次屬此類（macOS `sdl_audio`）。
4. **審查的交代**：設計審查與純淨審查的 prompt 加上「要精準、少報勝過誤報」；設計審查對照宣告審（純淨審查照 navigator 只讀程式，不給宣告，不變）。
5. **量**：10.6 的工具加「審查 token ÷ 實作 token」；使用者的主觀感受只做最小版本：里程碑時問使用者一次（這一輪哪裡最慢、最煩），不做問卷系統。

**不改的**：動工前核准、L1 三平台。突變存活擋不擋合併：使用者 12-19 定 A，見上表「突變的呈現」那列。

### 10.8 突變的上限與結果台帳（使用者 12-19 看 10.7 後：上限「這個提示很重要」；台帳「那要不要加回來？」「做一個csv？還是說RAG？還是SQLite來管理？」）

**上限**

- 每個 PR 要跑、要分類的突變 ≤ **7 × 改動的檔數**，檔數算原始檔加測試檔（主會話 12-19 判；只算原始檔時，只改測試的 PR 上限是 0，「殺它的測試被改過的」全被切掉）。起始值取 Google 的數字（G-mut21）。
- **適用範圍**：上限只管「依改動選出來的」突變。宣告裡寫明「這條契約由突變 X 守」的人手突變**不算進上限**，數量由宣告定（10.2 第 3 點）；否則上限會把契約突變擠掉。
- Google 的上限是「顯示給審查者的」，產生和跑不設限，因為他們有批次的基礎設施。我們每條要建置一次（kernel 約 15 s、PvpWorld 約 98 s，§2.2），所以上限放在「跑」。
- 超過上限時怎麼取（主會話 12-19 改判，敵對式檢查 B5；12-20 再改，敵對式檢查第 2 次 B3：照 12-19 的順序，#510 的「殺它的測試被改過的」就超過上限，改動行一條都跑不到）：
  0. 條款突變：全取，不計入上限。**只限這次宣告的條款**（主會話 12-20 判 (b)）：宣告寫明的，以及這次 PR 新加的條目所帶的 `guards` 標籤。其他帶 `guards` 的（舊宣告的條款）照一般選取，計入上限。理由（主會話）：12-17 的原則是「只檢查這次改動有沒有被守住」；舊條款落在改動行上，照第 2 點排在同一行的自動產生之前；殺它的測試被改過，走 `killed_by` 那一類；兩條都沒選到的交給里程碑全量，用漏抓率衡量。
  1. **上限裡至少一半名額保留給改動行**（含自動產生的）；「殺它的測試被改過的」用其餘的名額（有 `killed_by` 時取交集，#538 §2.5）。哪一類用不完，名額給另一類。
  2. 改動行之內：既有清單的條目（含新加或改過的）先，再取自動產生的；每行最多 1 條。
  3. 自動產生的依運算子排序（10.3 合判「高」後適用，12-19）。人手清單沒有運算子類別，不排。
- **#510 照這條規則重算**（12-20，`1c640ff95..f3813c7d0`；腳本 `build/evidence/v8-arch-gyo2-harness/review/b3_recalc.py`，只讀 git，選取沿用 `proto_v4` 不展開 helper 的那一版，自動產生沿用對照組的 `gen.py`）：
  - 改動的程式檔 38（原始檔 22、測試檔 16）→ 上限 266，保留給改動行 133。
  - 選到的既有清單條目 394 條裡，`guards` 非空的 **300** 條算條款，不計入上限；其餘「殺它的測試被改過的」92 條、改動行上的 2 條。
  - 改動行上可以自動產生的 245 條。
  - 結果：跑改動行 174 條（被切掉 73 條）、殺它的測試被改過的 92 條，加上條款 300 條，**共 566 條**，比 12-19 的 394 條多。
  - 清單裡帶 `guards` 的條目佔大多數（敵對式檢查第 2 次：全部 6103 條裡 5073 條），「`guards` 非空＝條款、不計入上限」讓上限幾乎不作用在既有清單上。主會話 12-20 改判 (b)，見上面第 0 點。
- **#510 照 (b) 重算**（12-20；腳本 `review/b3b_recalc.py`，輸出 `review/b3b_510.json`）：
  - 「這次宣告」怎麼機械判斷：`guards` 標籤裡沒有批次代號（#510 的宣告是 `diff-write-detection-declaration`，標籤寫的是 `net-sync-diff-eb-declaration 7`、`kernel DI-KS 30` 這類被守的條款），所以取「這次 PR 新加的條目（56 條）所帶的標籤」，共 9 個標籤。帶這些標籤的條目 76 條不計入上限。
  - 上限 266，保留給改動行 133。
  - 改動行上：清單條目 13 條（其中舊條款 7 條）全部跑到，**沒有被切掉**；自動產生的 243 條跑 120 條、切掉 123 條。
  - 殺它的測試被改過的：305 條（其中舊條款 217 條）跑 133 條、切掉 172 條；被切的最多 172 條都可能是舊條款。
  - 合計跑 342 條（條款 76＋改動行 133＋測試被改 133）。
  - `killed_by` 縮小**量不到**：還沒有台帳；健檢 H 的結果檔（佇列卡 `gyo2-health-darwin.json`）只記每段的計數，沒有逐條的殺手案例。`mutation-ledger` 落地後，拿第一份快照重算這一類。
  - 主會話的停止條件「改動行上的舊條款仍被上限切掉」沒有成立（0 條）。被切掉的舊條款都在「殺它的測試被改過的」這一類，照主會話的理由交給里程碑全量與漏抓率。
     - 台帳還沒資料時用固定順序：關係 → 邏輯 → 算術 → 常數 → 回傳（10.3 的五類）。
     - §2.1 的兩種降權（帶初值的宣告上的 `0`↔`1`；「相等時寫入同一個值」的 `<`↔`<=`、`>`↔`>=`）一律排在最後。
     - 台帳有資料後改用各運算子的「有用率」（存活裡是契約內缺口的比例；等價、到不了算沒用）。
     - 依據是對照組：存活裡等價＋到不了 13／29，主要是這兩種。
- **合併條件第 3 項的標準寫法：「突變已分類」**（使用者 12-19：「統一寫法（標準化用詞）」，並同意本卡的建議）：條款突變與選取的突變都跑完，存活都已在核准頁分類。舊的「突變照 `-1217-mutation-principle` 交出」「存活已分類」都改成這一句。
  - 這表示合併**要等突變的結果**，取代 12-17「突變交佇列卡、不等結果」。成本：有上限之後每個 PR 只跑幾十條。
  - **只在主機連不上或磁碟不足時降級，排隊不算**（主會話 12-20 判，敵對式檢查第 2 次 B8：若排隊也算，佇列等待中位數 5.4 h，幾乎每個 PR 都會降級，「等結果」等於失效；使用者定降級時的原話是「我外出的時候 linux 不一定可以連得上」，講的是連不上）。代價：合併要等佇列（10.1 中位數 5.4 h），這是「等結果」本來就帶著的代價。
  - 降級時：核准頁記「突變未跑（主機不可用）」，可以合併；主機恢復後由佇列卡補跑，存活登記〈後續小事〉，里程碑核對有沒有沒補跑的。
  - 分類寫在核准頁；核准頁進冷庫後不再改（10.9），補跑的分類寫進台帳與〈後續小事〉。
  - 帶 `guards` 的條目存活（12-20 補，should 18）：它以前殺得掉，現在存活，表示這次改動弱化了某份宣告的條款。做事的卡照 `guards` 找到那份宣告的條款讀，當成條款缺口在同一個 PR 處理，不當成一般存活分類。
- 上限內存活的照舊要分類。存活擋不擋合併：**使用者 12-19 定 A**（主會話轉，原話「1、2都選A」）：存活本身不擋合併，但每條存活都要在核准頁上分好類；宣告條款內的缺口在同一個 PR 補好，其他的登記到〈後續小事〉或交里程碑。比過的選項：B 只要有存活就擋（對照組存活率 16～41%，幾乎每個 PR 都會被擋）；C 完全不擋、只記台帳（條款缺口可能悄悄留下）。
- **校準**：**漏抓率**＝里程碑全量抓到（存活、分類為契約內缺口）、但上次里程碑以來每次 PR 的選取都沒選到的突變條數（主會話 12-19 改判，兩份審查都指出原定義量不到）。
  - 怎麼數：全量的存活裡分類為契約內缺口、而且 `find` 所在的行在兩次里程碑之間被改過（`git diff <上次里程碑 head>..<這次 head>`）的，拿它的 (`catalog`, `id`) 對上次里程碑以來的逐 PR 台帳；沒出現在任何一份的，就是漏抓。行沒被改過的缺口是原本就有的，不算選取的漏抓。台帳記的是被選到並跑過的，所以這個數只用現有資料就算得出。
  - 限界：全量跑的是清單，自動產生的不在全量裡，漏抓率只量得到清單這一側。
  - 台帳缺漏（12-20 補，should 8）：逐 PR 的台帳只在本機，遺失的會被算成漏抓。所以只改過那幾個 PR 的行上的缺口不計入，報告另列「台帳缺 N 份」。
  - 用它調 7 這個係數，也用它判條款以外的既有條目留不留（§2.1）。和 10.3 一起看。

**台帳加回，用途改**

原本（#538 §2.4）是為了把全量拆成 rolling 的小份。全量只在里程碑之後，這個用途沒了。Google 的做法顯示台帳還有三個用途，三個都在日常線上：

1. **運算子的有用率**：決定上限內挑哪些（上面第 3 步）。
2. **`killed_by`**：縮小「殺它的測試被改」的選取（#538 §2.5）。
3. **存活的分類**：「可篩除」的累積起來，成為篩除規則的候選（Google 的 arid 規則，10.7 補充 1）。

**誰來寫**（A-best：「每次都必須發生的事，就做成 hook」）

- 台帳由 `run_mutations.py` 跑完自動寫，不靠規則文字要模型記。
- 存活的分類是判斷，由卡片寫進結構化欄位。由腳本檢查「每條存活都有分類」才算過。這是合併條件第 3 項（突變已分類）的機械化，條件本身不變。

**格式與存放**

| 選項 | 判斷 |
|---|---|
| RAG | 不用。RAG 是用語意找文字；這裡要的是「某運算子的存活率」這類計數，RAG 答不出來 |
| SQLite 當主資料 | 不用。二進位檔放進 git，兩張卡同時改會衝突且無法合併；放在 git 外又只有一台機器有 |
| 單一 CSV | 不用。`killed_by` 是清單、key 是巢狀，CSV 要自己編碼；兩張卡都往檔尾追加，合併時會衝突 |
| **每次跑一個 JSON Lines 檔** | **採用**。追加、不改；每個 PR 只新增自己的檔，不會衝突 |

- **逐 PR 的檔**：放主 checkout 的 `build/evidence/mutation-history/<批次代號>/<run>.jsonl`（不追蹤，和現在證據的放法一樣）；Linux 主機跑的由佇列卡帶回同一路徑。里程碑時併進快照後可以刪。
  - 實作時改成 `<分支名>/<時刻>-<head>.jsonl`（runner 不知道批次代號；主會話 12-21 同意）。判斷一個 PR 有沒有台帳，看台帳的 `head` 是否落在該 PR 的 commit 範圍，不看目錄名。見 `harness-mutation-ledger-declaration.zh-Hant.md` 第 4.1、4.5 節與第 6 節 Q2。
- **git 只放里程碑快照**（主會話 12-19 判：現在就採用，不等停止條件）：`tests/common/mutation/history/snapshot.jsonl`，每個突變一筆，依 (`catalog`, `id`) 排序，原地覆寫；另附計數彙總 `summary.json`。
  - 理由：逐 PR 的檔一旦進 git，歷史就縮不回來（一年約 40 MB）；它們的用途是里程碑校準，不需要在每個 PR 裡審。
  - `killed_by` 從快照取就夠：快照之後才改的測試，本來就會被 select 的第 3 種（殺它的測試被改過的）選到；快照之後新加的突變沒有紀錄，照舊用 glob。
  - **快照只放穩定的欄位**：`catalog`、`id`、`file`、`operator`、`outcome`、`killed_by`、`classification`。`head`、`catalog_sha256`、`build_seconds`、`test_seconds`、`platform` 每次全量都會變；放進每一行的話，排序加原地覆寫也會變成整檔都改。所以它們只放進 `summary.json`：`head`、`catalog_sha256` 記一次，秒數記中位數等彙總。這樣 diff 才會只剩實際改變的那些突變。
- 統計用腳本讀；要交叉查詢時臨時灌進 SQLite（衍生、可刪，不進 git）。
- **代價**：逐 PR 的資料只在本機，機器清掉就沒了。里程碑之前遺失的話，那一段的校準資料就缺了；計數可以從核准頁上的數字補回，逐筆資料補不回。

**每筆的欄位**（主會話 12-19 列的九項，加三項）

| 欄位 | 內容 |
|---|---|
| `head` | 跑的 commit（40 字） |
| `catalog` | 清單路徑（加的：突變 id 只在同一份清單內唯一） |
| `catalog_sha256` | 清單檔的 hash |
| `id` | 突變 id |
| `file` | 被突變的原始檔 |
| `outcome` | killed／survived／invalid（編譯失敗）／timeout |
| `killed_by` | 殺掉它的測試案例名（doctest 的 `TEST CASE:` 行；`command` 型與 `expect_build_failure` 型留空，#538 §2.5） |
| `build_seconds` | 建置秒數 |
| `test_seconds` | 測試秒數（和建置分開記：`mutation-cost` 的效果、里程碑重算耗時都要用） |
| `platform` | linux-x64／macos-arm64 等 |
| `operator` | 加的：10.3 的五類或「其他」；只有自動產生的才有，人手的留空（見上面第 3 步） |
| `line_sha` | 加的（12-19，§2.1「身分與種子」）：被突變那一行內容的 hash。自動產生的 `id` 由 (file, `line_sha`, operator) 導出；審查改程式後，`line_sha` 沒變的結果與分類沿用 |
| `classification` | 加的：存活的分類（測試缺口／等價／可篩除／契約外），卡片填；其他結果留空 |

**量的估計**（12-19 用一筆實際形狀的樣本量；未在正式資料上量過）

- 每筆約 **430～530 bytes**（有一個 `killed_by` 時約 530，沒有時約 430；`killed_by` 多個時再加每個約 100）。
- 一次全量約 6100 筆 → 約 **3.2 MB**（未壓縮）。
- 每個 PR 幾十筆（上限內）。10.1 的 30 個 PR 在 12-12～12-19 合併，約每天 4 個；若一年都這個速度、每 PR 50 筆 → 約 **1500 個 PR × 50 × 530 ≈ 40 MB／年**（未壓縮）。
- 里程碑若每月一次 → 全量約 **12 × 3.2 ≈ 38 MB／年**（未壓縮）。
- 以上合計約 **80 MB／年**，都在 `build/evidence/`（不進 git），里程碑後可刪。
- 進 git 的只有快照：只留穩定欄位，每筆約 **310 bytes**（同一樣本），6100 筆約 **2 MB**；每次里程碑的增量是實際改變的筆數。git 內的壓縮率**未量**。

**保留規則**

- 里程碑時：把上次以來 `build/evidence/mutation-history/` 的逐 PR 檔和這次的全量，併成新的快照（每個突變只留最後一筆，只留穩定欄位）與 `summary.json`，原地覆寫後提交。併完後逐 PR 檔可以刪。

**停止條件**（只看快照；任一成立就停，交主會話）

1. `snapshot.jsonl` 或 `summary.json` 單一檔 > **5 MB**。
2. 兩次里程碑之間，快照的 diff 壓縮後 > **2 MB**（`git diff <上次里程碑>..HEAD -- tests/common/mutation/history/ | gzip -c | wc -c`）。

### 10.9 cache／熱庫／冷庫（使用者 12-19：「之前我們談過的冷、熱庫呢？」→「好，冷庫用 hook 擋，寫進 10.9」→ 審查後改成「冷庫＝git 歷史」，不用 hook）

**來源**：使用者 11-23 的設計（主會話當天的對話，未進 HANDOFF）：

- cache：現況、下一步、AGENTS 核心。每個會話都載入，要有容量上限。整份重寫，不往下加；超過上限就拿掉東西，不靠縮短字句擠進去。
- 熱庫：當前批次的宣告、DI、按路徑載入的規則。每一項掛在一個批次底下，批次的 PR 一合併就整批移走。
- 冷庫：dev_log、已結束批次的宣告。只增不改，按代號查。**用 hook 解決，不能讓 Agent 去找。**

本方案先前沒有接住這個設計：M2 寫「不處理」，D8 寫「不做」（12-19 審查後冷庫改成 git 歷史，`git grep` 本來就碰不到，見下面「冷庫＝git 歷史」）。D8 的理由之一「`git grep` 照樣搜得到 `docs/archive/`」，正是使用者要用 hook 擋的問題。這是判 D8 前沒翻 11-23 紀錄造成的。M2、D8 已改成以本節為準。D8 的另一個理由仍成立：舊目錄裡有還在用的檔（`plans/kernel/scripts/mutations.json` 12-16 還在改、32 個非 md 引用），所以下面**只搬文件，不搬還在用的檔**。

**現況的量**（`origin/gyo2`，12-19）

- AGENTS.md 52 行；HANDOFF「現況」30 行、「決定」1310 行、「經過」169 行。
- `docs/architecture/target/v2/` 頂層 277 項：宣告 142、核准頁 52、研究 14、報告 3、其他 66（含權威文件）。進行中的和已結束的混在同一層。
- 舊 HANDOFF 23 份在 22 個目錄；dev_log 583 份。

**三層的定義與移動的時機**（都綁在已經會發生的事件上，由腳本做，不靠 Agent 記得）

| 層 | 放什麼 | 誰讀 | 何時移出 |
|---|---|---|---|
| cache | AGENTS.md（含 @ 匯入的檔）、HANDOFF「現況」 | 每個會話都載入 | 不移出；整份覆寫，有上限 |
| 熱庫 | 權威文件（現行設計，長期留在熱庫）；進行中批次的宣告、核准頁、研究、dev_log；**HANDOFF 的決定列（全部，含舊線的 HANDOFF）** | 碰到相關檔案才讀 | 批次文件：**卡片整個任務做完、而且 PR 已合併時**；決定列：**不移出** |
| 冷庫 | 已結束批次的宣告、核准頁、研究、dev_log；舊線的 md（不含 HANDOFF） | 不在工作樹，一般搜尋碰不到；按代號或原路徑查，需要時刻意用 `git log -S` 搜 | 只進不出 |

- **決定列不進冷庫**（主會話 12-20 判，敵對式檢查第 2 次 B5）：程式、工具、建置檔裡有 180 處引用決定 id，必須一直查得到。HANDOFF 太長的問題由 `handoff-split` 處理：決定表拆成獨立的檔，留在熱庫。`cold_lookup` 不收決定 id，不加機制。
- **批次文件何時搬**（主會話 12-20 判，敵對式檢查第 2 次 B6：同一個批次代號常跨好幾個 PR，例：`v8-arch-gyo2-to-master` 的 #529 是宣告、#539 才是搬遷；照「PR 合併時」，宣告會在卡片還沒做完時被搬走）：判準是**卡片整個任務做完，而且 PR 已合併**（記憶 `archivable-means-card-done` 的判準：標題的批次、最後回報、HANDOFF 的「停在／等」）。由主會話在卡片最後回報後呼叫 `cold_store`，不綁在每次 PR 合併上。
- **cache 的上限**（可以數；本機檢查的文件段核對，每個 tree 都跑，`harness-hooks` 保證檢查一定跑）：
  - AGENTS.md 本身 ≤ 60 行（現在 52）。
  - AGENTS.md 加上它 @ 匯入的檔，總位元組 ≤ `resident-trim` 做完後的實測值 × 1.1（數字在 resident-trim 落地時寫死）。
  - HANDOFF「現況」≤ 40 行（現在 30）。
  - 超過時不能靠縮短字句，要拿掉一項。這條是給寫的人的規定，檢查只看數字。
- **熱庫→冷庫**：
  - **搬的範圍只看標記，不靠判斷**（主會話 12-19）：第一行是 `<!-- batch: <批次代號> -->` 的檔才搬，其他一律不搬。
    - 標記只加在批次文件（宣告、核准頁、研究、報告、dev_log）上；新檔由各自的範本帶標記。
    - 持續維護的規格文件（例：`net.zh-Hant.md`、`orchestration.zh-Hant.md`）不加標記，被批次改過也不搬。
    - **標記從哪裡來**（主會話 12-19）：現在沒有任何文件有標記，以後靠建立時就寫上，不靠 Agent 記得：
      - `harness-process-doc` 的內容加一條：批次文件建立時第一行就寫標記。
      - 本機檢查的文件段加一項（每個 tree 都跑，含只改文件的）：這一批在 `docs/architecture/target/v2/` 與 `docs/dev_logs/` 新加的 md（以 `git diff --diff-filter=A <merge-base>..HEAD` 判斷）第一行都有批次標記，或第一行是 `<!-- spec -->`（持續維護的規格文件）；兩者都沒有就失敗（12-20 改，should 15：原本只看檔名含 declaration／approval，研究與報告永遠不會有標記）。
      - 批次表〈開卡 brief 的固定項〉（`rebuild-batch-plan.zh-Hant.md:27`）加一項「批次代號＝標記用的代號」，列為 `harness-process-doc` 要改的地方。
    - 現況：`origin/gyo2` `c25b4ab4b` 的 `docs/` 全量掃描，md 共 **1232** 份，第一行有標記的 **0** 份（檔內任何位置有標記的也是 0）；dev_log 583 份全在 `docs/dev_logs/`，同一個目錄、全是批次紀錄，一次性搬家時由腳本依目錄補上標記（代號取檔名）。其他已存在的檔，由圖書管理員一次性決定補不補標記（見下面「一次性的搬家」），之後就只看標記。
  - 卡片做完時（上面「批次文件何時搬」）加一步：由腳本把該批代號的文件從工作樹移除、寫進冷庫的索引（下面），和那次的 HANDOFF 列同一個 commit。這只是在既有步驟裡加一個腳本呼叫，不改合併條件。
  - dev_log 照「每批都寫」的規則寫在熱庫，隨批次一起進冷庫。（2026-12-22 起不再寫 dev_log，見 `card-flow.zh-Hant.md` 第 4.7 節）
- **冷庫＝git 歷史**（使用者 12-19 同意本卡建議；取代原本的「`archive/` 目錄＋hook 擋」）：
  - 起因：兩份審查都指出原設計的問題。字面比對會誤擋（`plugins/cvtt/CMakeLists.txt:12` 的 `…/archive/<sha>.tar.gz` URL、commit 訊息）；`git grep` 與從上層目錄的遞迴搜尋擋不到；`GYO_COLD_ACCESS` 傳不到 hook；冷庫完全搜不到，又和「判斷前先查歷史」衝突（純淨審查 F-S11 第 3 點、敵對式檢查 O-S16、O-S17）。
  - 做法：`tools/cold_store.py move <批次代號>` 把第一行標了該代號的檔 `git rm` 出工作樹，並在索引 `docs/cold-index.tsv` 追加一列：代號、原路徑、最後一版所在的 commit（移除之前的 `HEAD`）。內容留在 git 歷史裡；master 不改寫歷史（不 rebase、不 force push），所以那個 commit 一直找得到。
  - Agent 平常的搜尋（Grep、Glob、Read、`git grep`）只看工作樹，碰不到冷庫，**不需要 hook**。原設計「擋不住的地方」與誤擋都跟著消失。索引只有代號與路徑，被搜到也不會帶進內容。
- **查冷庫**：`tools/cold_lookup.py <代號或原路徑>`，查索引後用 `git show <commit>:<原路徑>` 印出。
  - 收原路徑：規格文件、HANDOFF 決定列、記憶裡指向舊路徑的引用，照樣查得到，不必改寫。
  - 內容有上限，用 `--page N` 分頁（敵對式檢查 O-N7：長宣告只看得到前段）。
  - 需要查歷史時可以刻意搜（`git log -S <字串>`）；這是主動的查詢，不是誤撞。使用者或圖書管理員整理冷庫時直接用 `git show`，不需要放行的設定。
- **代價**：`dead-refs` 的掃描要多看索引；GitHub 網頁上要從歷史裡找；索引由腳本產生與追加，不手改。不另開分支：多一個要和 master 保持同步的東西，沒有好處。

**一次性的搬家**

- 已結束批次的文件、舊線的 md（不含 HANDOFF，決定列不進冷庫）第一次搬進冷庫：分類交**圖書管理員**（docs 資料夾結構由他決定），本卡出腳本與名單草稿。
- 判準：代號對到的 PR 已合併、而且沒有其他進行中的卡引用，就移；拿不準的留在熱庫。
- 還在用的檔（`scripts/`、`mutations*.json`、被程式引用的）一律不搬。
- **參照不改寫**（主會話 12-19 改）：規格文件、HANDOFF 決定列、記憶裡指向批次文件舊路徑的引用照原樣留著，用 `cold_lookup <原路徑>` 查。
  - `harness-dead-refs` 的掃描規則：引用的路徑在樹上存在，或在冷庫索引 `docs/cold-index.tsv` 裡，都算有效；兩者都沒有才算斷參照。指向冷庫的引用不算斷。
  - 記憶在 repo 外，掃描不到；靠 `cold_lookup` 收原路徑來接。
- **時機**：搬到 master 之後、`handoff-split` 同一時段（兩者都動 HANDOFF 與 v2 資料夾，分開做會衝突兩次）。

**批次** `harness-cold-store`：本卡 Opus／high（索引是新的資料格式，用錯會讓 Agent 讀不到歷史），審查：設計審查 Opus／high＋純淨 Code Review Opus／high（工具，非機制級），估 6～10 h，在 process-doc 時和其他批一起重估。

**驗收**（反例要先失敗）：
1. 搬一個測試批次（檔內放獨有字串）進冷庫後：從 repo 根目錄用 Grep 工具、`git grep`、Glob 找該字串或檔名，命中 0；`cold_lookup <代號>`、`cold_lookup <原路徑>` 都讀得到，長檔用 `--page` 讀得到最後一頁。
2. `cold_store.py move <測試批次代號>`：第一行有標記的檔離開工作樹，索引多出對應的列，`git show <索引的 commit>:<原路徑>` 和移除前的內容相同；沒有標記的規格文件（即使被該批改過）留在原處。
3. 搬完後，`dead-refs` 掃描為 0：舊路徑的引用因為在索引裡而算有效。另外故意放一個兩邊都沒有的路徑，掃描要報出來。
4. cache 上限：故意讓「現況」寫到 41 行，在只改文件的 tree 上，本機檢查的文件段要失敗。

**完成條件**：冷庫不再用 hook，主會話 12-19 F6 對冷庫要求的「`.claude/settings.json` 的 diff、擋下／放行表」不再適用；改成合併前給使用者看兩樣：索引的格式（含幾列實際的例子），以及一次 `cold_lookup` 的實際輸出。

**停止條件**：
- 一次性搬家時，拿不準的檔超過 20 份，就停下交圖書管理員和主會話，不自己判。
- 任一驗收項做不到（例：搬出工作樹後，某種一般搜尋仍碰得到冷庫的內容），就停下回報，不加更多規則去補。
