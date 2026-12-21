<!-- batch: v2-gyo2-to-master -->
# 事前宣告：gyo2 搬到 master 的準備（`v8-arch-gyo2-to-master`）

更新：2026-12-17（修訂 1，已核准）。Owner：GYO2 主會話開的「任務卡」gyo2 搬 master 準備。**狀態：使用者 2026-12-17 核准（HANDOFF `v8-arch-gyo2-1217-approve-529`，原話「核准」；7.2 原話「照建議」＝A 照常發布）。搬遷等第 4.0 節閘門五條都成立才開始；合併進 master 只認使用者明說「合併」**。
來源：HANDOFF `v8-arch-gyo2-1216-week-close-out`、`-1216-merge-when-done`、`-1217-mutation-principle`、`-1217-review-inputs`、`-1217-mutation-decoupled`、`-1217-529-self-judge`。

修訂 1（2026-12-17）：使用者「#529 選A」——第 7 節的 13 項改成本卡自判、經敵對檢查後整份交使用者看，公開 snapshot（第 4 項）仍由使用者定、單獨列在 7.2；第 4 節加搬遷前的閘門（`-1217-mutation-decoupled`：突變和合併脫鉤，佇列清空、存活分好類才搬）；開著的 PR 照 `origin/gyo2` `db506362d` 重查；收尾 PR 和 A 表重疊的地方列在第 5.1 節。敵對檢查（第 9 節）的 blocker 1、should 7、nit 9 都照改，改法寫在各節。

這張卡只寫計畫，不改程式、不改 CI、不開跑 Linux。harness 調整（AGENTS、`agents/`、`.claude/agents/`、HANDOFF／dev_log 結構、突變選取邏輯）在另一張「任務卡」harness 調整。

## 0. 分段、時間、模型

- 程式：`origin/gyo2` `9e303c809`（2026-12-17 取）；審查文件的基準是 `87eb6df75`（12-14），兩者之間 210 個 commit（不含合併 171；HANDOFF `-1217-review-inputs` 寫的 192 重算不出）。修訂 1 重查開著的 PR 時，`origin/gyo2` 在 `db506362d`（敵對檢查時已到 `acae64c75`，之間只有 docs）（之間合併了 #474、#520、#522～#526）；A 表的位置仍以 `9e303c809` 為準。
- **分段：上段**（搬遷改的是整個 repo 的主線與 CI 的整合對象，判斷不了是不是只算流程，照 navigator「判斷不了」歸上段）。
- 本卡：Opus／high。審查重查的子 agent：Opus／high × 3（照領域分）；C 項別家做法的調查：Opus／high × 1。
- 時間：準備（本宣告）約 4 h。搬遷本身與各批的估時在第 6 節。

## 1. 現況（git 與 GitHub 實查，2026-12-17）

| 項目 | 數據 | 怎麼查的 |
|---|---|---|
| merge-base | `08566260b`（2026-11-14 13:45，#222 合併） | `git merge-base origin/master origin/gyo2` |
| master 在凍結後多的 | 5 個 commit（#220、#223 兩個 PR，只有 docs），改 4 個檔、+583／−1 | `git log 08566260b..origin/master`、`git diff --stat` |
| gyo2 在凍結後多的 | 4721 個 commit（不含合併 3896），4162 個檔、+935379／−266496 | `git rev-list --count`、`git diff --shortstat` |
| 把 gyo2 合進 master | **沒有衝突**（`git merge-tree --write-tree` 得 tree `fd695c8f3`） | 同左 |
| 合併後和 gyo2 不同的地方 | 只有 master 那 4 個檔：`plans/entity-store/rereview.zh-Hant.md`（+504，gyo2 沒有）、`dev_logs/2026_11_14_arch_entity_store_rereview`（+48，gyo2 沒有）、`plans/entity-store/README.md`（±2）、`target/README.md`（+28：舊 AGENTS §1／§4／§13／§14.4 編號下的「基盤選項三欄」規則） | `git diff origin/gyo2 fd695c8f3` |
| 頂層目錄 | master 有、gyo2 沒有：`apps/`、`framework/`、`services/`、`spikes/`；gyo2 新加：`.claude/`、`config/`、`examples/`、`games/`、`plugins/` | `git ls-tree` |
| 文件 | `docs/` master 716 檔、gyo2 1243 檔；`target/v2/` 282 檔（只在 gyo2）；`dev_logs/` 305 → 565 | 同上 |
| 開著的 PR | 初稿時 13 張；修訂 1（`db506362d`）剩 8 張，**全部 base＝gyo2**、全是 draft：#429、#499、#510、#517、#518、#527、#528（harness 調整）、#529（本卡）。#474、#520、#522～#526 已在 12-17 合併 | `gh pr list`、`gh pr view` |
| 分支保護 | master：必要檢查 `CI gate`（strict 關）、0 個 review、禁 force push、禁刪除、`enforce_admins` 關。gyo2：**沒有保護**。rulesets：無 | `gh api …/branches/*/protection` |
| repo | **PUBLIC**；預設分支 master；允許 merge／squash／rebase 三種；不允許 auto-merge（記憶 `pr-merge-method`） | `gh repo view` |
| 最近的整合 run | master 最後一次 push run：`43561561653`（11-14，`3b411e218`，success）。gyo2 靠主會話 `workflow_dispatch`：`49912518440`（`9e303c809`，success） | `gh run list` |
| 公開的 snapshot | 最後一批是 11-14 的 `tools`、`object_fps_pvp` snapshot prerelease（`3b411e2`） | `gh release list` |

## 2. 搬法的選項

目標：搬完以後 master 的內容＝gyo2，之後所有卡片的 PR 都指向 master。共同的前提：AGENTS §4 不 rebase、不 force push；master 的保護禁 force push。

| 選項 | 怎麼做 | master 的歷史 | 搬完後 master 的內容 | 開著的 PR | 要動的規則或設定 |
|---|---|---|---|---|---|
| **M1 一般合併** | 開 PR `gyo2 → master`，GitHub「Create a merge commit」 | 保留兩邊（master 的 5 個 commit 在歷史裡） | gyo2 ＋ master 那 4 個檔（舊 entity-store 重審 504 行、舊 dev_log、`target/README.md` 多一節舊規則） | 開著的 PR 逐張 `gh pr edit --base master`；diff 只多出那 4 個檔以外的東西不會出現（PR 分支沒碰它們），不衝突 | 無 |
| **M2 合併但內容取 gyo2**（建議） | 從 gyo2 tip 開短命分支 `gyo2-to-master`，在上面 `git merge -s ours origin/master`（tree 和 gyo2 逐位元相同，用 `git diff origin/gyo2 HEAD` 為空來驗），開 PR → master，GitHub「Create a merge commit」 | 保留兩邊 | **＝gyo2**（master 那 4 個檔不帶進來；要看時 `git show 3b411e218:<路徑>`） | 同 M1；retarget 後 diff 只有各卡自己的改動 | 無 |
| M3 把 master 指到 gyo2 | `git push --force` 或在 GitHub 改分支名（master → `legacy-master`、gyo2 → master） | master 不再含那 5 個 commit（留在 `legacy-master` 或 tag） | ＝gyo2 | 改名時 GitHub 會自動把 base＝gyo2 的 PR 改指新的 master | force push 違反 AGENTS §4 與 master 的保護；改名雖不是 force push，效果一樣是 master 的 ref 非快轉移動，要使用者明說；保護規則要重設到新 master |
| M4 先把 master 併進 gyo2 再快轉 | gyo2 上 `merge -s ours origin/master`，master 快轉到 gyo2 | 保留兩邊 | ＝gyo2 | 同 M1 | 等於把 master 併進 gyo2（`v8-arch-gyo2-no-master-merge`：「master 不用放到 gyo2」；`-s ours` 不帶內容，但字面上是推翻）；GitHub 的合併按鈕不能快轉，要直接 push 到 master |

**建議 M2**。理由：

1. 搬完的內容和驗證過的 gyo2 逐位元相同：L1、Linux 健檢、各卡的核准都是對 gyo2 的 tree 做的；M1 會多出 4 個沒在 gyo2 驗過的檔，其中 `target/README.md` 那一節是舊 AGENTS 編號（§13、§14.4）的規則，gyo2 的 AGENTS 已經沒有那些節。
2. 不 force push、不改分支名、不推翻 `-no-master-merge`：`-s ours` 的合併 commit 落在短命分支上，gyo2 本身不收 master。
3. 經 PR 合併：master 的保護（`CI gate`）照常把關，合併方式照 `pr-merge-method`（`gh pr merge --merge`）。
4. 代價：master 那 4 個檔不在新的 tree 裡。內容是 11-14 對 master 舊 entity-store 的重審與舊規則；gyo2 之後另定了 `v8-arch-gyo2-use-entity-store`。要留的話（例如重審 504 行當參考）可以在 M2 之後另一個 PR 搬進 `docs/architecture/plans/entity-store/`——列在第 7.1 節第 1 項（判定：不搬）。

**搬完之後的 gyo2**：開著的 PR retarget 到 master 之後，gyo2 不再收合併。建議打 tag `gyo2-final`（指向搬遷前的 gyo2 tip），分支用 GitHub 的 lock branch 鎖住、留一週再刪（第 7.1 節第 2 項）。

**文件路徑**：搬遷這一步**不搬文件**。`docs/architecture/target/v2/` 有 282 檔，HANDOFF、記憶、卡片 brief、dev_log 都用這個路徑；搬遷 PR 只做歷史合併，路徑照舊，連結全部有效。master 上的舊文件（`docs/architecture/*.md` 頂層的 legacy、`plans/`）gyo2 本來就帶著，搬完一樣在。「target 變成現況」之後怎麼重排（`target/v2/` 升到 `docs/architecture/`、舊 legacy 退役、HANDOFF 拆檔），屬 harness 卡（HANDOFF 結構）與圖書管理員，搬完再開——第 7.1 節第 3 項。

## 3. CI 與分支設定

### 3.1 現在的觸發（`cross-platform.yml`）

- `push: branches: [master]`；`pull_request`（不分 base，交給 scope job 判）；`workflow_dispatch`。
- `scope` job（`build/ci/common/ci_scope.py`）：push 與 dispatch 都算「integration」（L1＋Quick 打包）；PR 看 draft 與是否只改 docs。**沒有任何地方寫死 gyo2 或 master 的名字**；寫死的是 `github.event.repository.default_branch`：
  - 編譯快取（sccache）只有預設分支的 push／dispatch 會寫（第 334 行）。gyo2 的 PR 讀的是 11-14 master 寫的快取（舊 tree，命中率低）。
  - snapshot 發布（`snapshot_plan`、`snapshot`，第 523、542 行）只在預設分支的 **push** 跑：把 Quick 的包發成公開的 prerelease，每個 release train 一個。
- gyo2 的整合現在靠主會話每次合併後手動 dispatch（`-1216-merge-when-done` 的合併步驟）。

### 3.2 搬遷前、搬遷時、搬遷後

| 時點 | 要改什麼 | 建議 |
|---|---|---|
| 搬遷前 | 加 `gyo2` 進 push 觸發，省掉手動 dispatch | **不改**。這週只收尾；手動 dispatch 運作正常；改 workflow 要連同 `tests/common/ci/test_workflow_gates.py` 的文字比對一起改，為一週的過渡不划算。 |
| 搬遷 PR | 搬遷 PR 本身（非 draft）在 master 的保護下跑完整的 L1＋`CI gate` | 不改。M2 的 tree 和 gyo2 tip 相同，L1 結果應和 gyo2 最後一次 dispatch 一樣；不同就停下查。 |
| 合併進 master 的那一刻 | push 觸發 integration run：L1、Quick 打包、**寫 master 的編譯快取**、**發布 3 個公開 snapshot prerelease**（`tools`、`object_fps_pvp`、`object_connect`——`object_connect` 是第一次發） | 發布是對外公開的動作，由使用者定——第 7.2 節，**已定 A 照常發布**。（未採用的 B：）不想在搬遷那一刻發布，要讓 `snapshot_plan` 這一次不跑（例如加一個 repository variable 開關），這要改 workflow。**改動不能放在搬遷 PR 裡**（M2 的前提是搬遷 PR 的 tree 和 gyo2 逐位元相同），要在健檢的 head 之前另開一張指向 gyo2 的小 PR（連同 `tests/common/ci/test_workflow_gates.py`）。發布時還會照保留數刪掉最舊的 snapshot（第 7.2 節）。**發布路徑從 11-14 起沒在 gyo2 的 tree 上跑過**（dispatch 只驗到 Quick），搬遷那一刻是第一次執行，會不會失敗或只發一部分**未確認**；失敗時 master 已經合併，不 revert 搬遷，開指向 master 的小 PR 修。 |
| 搬遷後 | `push: [master]` 照舊；開著的 PR 改指 master 後，`pull_request` 照舊判 | 不用改觸發。workflow 開頭的註解「Mainline development: only master pushes integrate」本來就對。 |
| 分支保護 | master 的保護照舊（`CI gate` 必要）；gyo2 lock | 加不加 review 數、strict 等屬 harness 卡的「合併等級」（harness 審核第 5 步），本卡不動。 |

CI workflow 檔由本卡持有；harness 卡要改 CI 時經主會話協調。這一節沒有要在搬遷前改 workflow 的項目（第 7.2 節已定 A 照常發布，不加開關）。

## 4. 搬遷前的閘門與 gyo2 健檢（`-1217-mutation-principle`、`-1217-mutation-decoupled`）

### 4.0 閘門（全部成立才開搬遷 PR）

使用者 12-17 把突變和合併脫鉤：各卡合併不等突變，該跑的突變交突變佇列卡（[突變佇列卡](#local_3c900a6b-64f5-464e-888a-1765b500bf48)）在 Linux 主機排；漏掉的測試缺口在搬 master 前收掉。所以搬遷前的閘門是：

1. **使用者的開工條件成立**（原話「完成現在的任務卡，還有後續任務之後」「等其他功能完成了再啟動遷移」；範圍照 HANDOFF `-1216-518-freeze-followups-a` 與現況的「方針」）。三項，由主會話照 HANDOFF 現況的「開著的卡」「計畫內的卡」與〈後續小事〉判，判完告知本卡與突變佇列卡：
   - (a) 開著的 PR 已合併，或經使用者決定延到搬遷後（#518、#429 已定；harness 卡 #528 的實作批在搬遷前還是搬遷後落地，照 `-1217-master-harness-cards`「落地時間和主會話約」，延後的就算這一類）；
   - (b) 計畫內已定的卡做完：第 1 波（loader 宣告引用、渲染 G、picking P5／P6、World 世代閘門＋換掉 `legsPlayed`、T4）、net 通道卡（等 #499、#510），第 2 波（T5、#462 後續可做的部分）——名單以閘門判定那天的 HANDOFF 為準；
   - (c) 範圍 A 的後續（這批卡自己留下的〈後續小事〉與各卡回報的「這條線還剩…」，例如 #474 回報的待開卡）已收，或已登記延到搬遷後。
2. **健檢 H 跑完**（第 4.1～4.3 節）：以第 1 條成立時的 gyo2 tip 為 head，跑改動檔案聯集上的全部突變。全部由突變佇列卡負責：Linux 的部分照 6 段（每段 2 CPU／4 GiB）排；本機的 54 條也由它跑、和 H 同一個 head——`darwin` 36 條在 Mac 本機，authority_scan 18 條用它自己的 runner（`tests/common/authority_scan/run_mutations.py`）。`win32` 65 條**不在閘門裡**（第 7.1 節第 5 項）。
3. **突變佇列清空**：H 的 head 之後到搬遷之間合併的程式改動，照新原則（改動行上的、新加或改過的、殺它的測試被改過的）各自交佇列；佇列裡沒有待跑或跑到一半的項目。這一條把 H 的 head 到搬遷 tip 之間補上。
4. **存活都已分類**：H 與佇列跑出的每條存活都分成三類——契約要補、誤用不補、逐欄細項不補。「契約要補」記進〈後續小事〉或開修正卡（第 6.1 節 F0），**不必在搬遷前修完**；分類本身要完成。
5. **沒有 stale**：H 之前修好 `find` 或寫明理由刪掉——render 的 4 條（〈後續小事〉已列），以及 `acae64c75` 新出現的 `tests/common/asset/mutations.json` 的 `as-store-untyped-unknown-skipped`（`find` 在 `AssetStore.cpp` 0 次）；H 報出新的 stale 也一樣處理。負責：**#529 卡（本卡）**；修好後本機逐條跑、確認都是 killed（2026-12-17 已做，見第 9 節）。H 報出新的 stale 交突變佇列卡轉該清單所屬的線。stale 是 Linux 上就修得好的清單維護問題，修了就能跑，所以擋；`win32` 要另一台機器，所以不擋（第 7.1 節第 5 項）。

**記成缺口、不擋搬遷的**：`win32` 65 條（Linux 跑不了；有 Windows 機器的空檔時可以另跑，不排進閘門）；`od-win-connreset-on` 的平台寫成 `"windows"`、在任何平台都不會跑（第 4.1 節；harness 卡 #528 已打算改成 `win32`，改好後歸入前一類）。兩者寫進搬遷 PR 的說明。


### 4.1 範圍（實算）

範圍定義：gyo2 自凍結以來改動檔案的聯集上的突變（D184 範圍 A，`linux-mutation-declaration` 第 3 節，base＝merge-base `08566260b`、head＝`9e303c809`）。

- **結果：87 份清單、5735 條——等於全部清單（`--scope all` 也是 5735）**。gyo2 是刪舊重建，凍結以來每份清單都是新加或改過，每條突變的 `file` 都在 diff 裡。所以「改動檔案的聯集」在這一次就是「全部」。
- 在 head 上先用 git 物件預查（不建置）：5713 條 `find` 在檔裡恰好一次；4 條 `find` 找不到（`render_mutations.json`，〈後續小事〉已登記的 render stale 4 條）；18 條在 `tests/common/authority_scan/mutations.json`（格式不同、用自己的 runner）。
- 不能在 Linux 跑的 102 條：`win32` 65、`darwin` 36、平台寫成 `"windows"` 的 1 條（`os-subsystem` 的 `od-win-connreset-on`：runner 用 `sys.platform` 的前綴比，`windows` 永遠比不到，這條在任何平台都不會跑）。
- **這是 `9e303c809` 的數字**：`origin/gyo2` 在 `acae64c75` 已是 93 份清單、5958 條；H 的 head 更晚，條數與 4.2 的成本都是下限。
- 可以沿用過去結果的很少：同一條突變、`file` 與清單都和某次 Linux 有效的 killed 結果逐位元相同的，只有 690 條；其餘 5045 條（2718 條從沒在 Linux 跑過、2327 條之後檔或清單改過）都要跑。所以不建議為了省 12% 去寫沿用邏輯。

工具問題（屬 harness 卡的選取邏輯，本卡不改，經主會話轉）：`container_run.py plan --scope changed-files` 在這個範圍會丟 `KeyError: 'target'`——`group()` 遇到 authority_scan 清單（沒有 `target` 也沒有 `command`）。繞法不改工具：用 `--only-file` 給「除 authority_scan 以外的全部」，那 18 條在本機用 `tests/common/authority_scan/run_mutations.py` 跑。

### 4.2 成本（實測秒數推估）

資料：主 checkout `build/evidence/*/summary.json` 中 `valid: true` 的 51 次 Linux 執行（本卡的腳本只掃到兩層目錄；全部 71 份裡 `valid: true` 的有 60 份，沒算進的 9 份會讓平均略變，沒重算），8906 個單條秒數（排除每份清單第一條，因為含基準）；平均 70.8 s、中位 67 s。每條取：自己的實測值（2842 條）→ 同一個 target 的平均（1972 條）→ 都沒有（921 條，多是 rollback、audio、state_machine、logging、text 等小模組）。

| 層 | 條數 | 推估（段·小時） |
|---|---|---|
| Engine（`docs/architecture/**`、`tests/common/**` 的 Engine 模組） | 4250 | 40.5～56.1 |
| Game（`games/object_fps_pvp`） | 1151 | 25.1 |
| Plugin | 116 | 0.5～1.5 |
| Tool | 218 | 0.5～0.6 |
| **合計** | **5735** | **66.6～83.2** |

下限把沒量過的 921 條當 6 s／條（小模組實測都在 2～9 s），上限當全體平均 70.8 s。最重的五組：`gyo_kernel_tests` 13.1、`object_fps_pvp_client` 12.6、`object_fps_pvp_world` 11.6、`orchestration` 8.1、`net` 5.6（段·小時）。

主機 16 CPU、約 30.6 GiB，每段 2 CPU／4 GiB：CPU 容 7 段、記憶體容 6 段，取 **6 段**（`linux-mutation-declaration` 2.4 的算法；主會話的上限 CPU 合計 ≤16）。

- **牆鐘：約 11～14 h**（66.6～83.2 ÷ 6），加種子建置約 1 h、`classify` 重跑存活的時間。
- 本機另跑（突變佇列卡，和 H 同一個 head）：`darwin` 36 條（Mac 本機，約 0.5 h＋建置）、authority_scan 18 條（它自己的 runner，幾分鐘）。`win32` 65 條要 Windows 機器——第 7.1 節第 5 項（判定：記成缺口、不擋搬遷）。

### 4.3 排程建議（交突變佇列卡）

一次跑完要佔主機 12～15 h。建議拆三個名稱、各自一個 seed，每個照 6 段（每段 2 CPU／4 GiB）跑，交突變佇列卡插在其他卡的項目之間（Linux 主機的限制照舊：一次一個 seed、`gyo-` CPU 合計 ≤16，只經 `docker --context gyo-linux`）：

| 名稱 | 內容 | 牆鐘（6 段） |
|---|---|---|
| `gyo2-health-game` | `games/object_fps_pvp/docs/mutations.json` 1151 條 | 約 4.2 h＋種子 |
| `gyo2-health-kernel` | Kernel 與編排（`plans/kernel`、`orchestration`、`authority`、`rollback`、`net`、`world_time`、`state_machine` 的清單）1741 條 | 約 5.1～5.6 h＋種子 |
| `gyo2-health-rest` | 其餘 Engine、Plugin、Tool（不含 authority_scan）2825 條 | 約 1.9～4.0 h＋種子 |

三個名稱都以同一個 head 跑（閘門第 1 條成立時的 gyo2 tip），不同時開兩個 seed。存活照 `-1217-mutation-decoupled` 分三類（契約要補、誤用不補、逐欄細項不補），「契約要補」記進〈後續小事〉或開修正卡（F0）；`classify` 分出的「基點就有」直接進修正卡、「這次改動造成」在這裡不會有（base 是 merge-base，舊 tree 沒有這些清單）——所以健檢的 `classify` 只跑「同 head 單段重跑」那一半，確認不是並行造成的假存活。

### 4.4 健檢和搬遷的先後

**健檢在搬遷 PR 之前跑完**（閘門第 2 條）。H 的 head 定在閘門第 1 條（使用者的開工條件）成立之後：一個 head 一份結果，修正卡對的是同一份程式；H 開跑之後若還有程式改動合併，靠閘門第 3 條（佇列清空）補上，不重跑 H。存活擋的是「分類」，不擋到「修完」（閘門第 4 條）：存活是測試沒守住，不是行為錯（行為由 L1 三平台守），修正卡排在搬遷之後、PR 直接指 master。

## 5. 純程式碼審查的處理

輸入：使用者的 Claude Docs「GYO-Engine gyo2 純程式碼審查」（2026-12-14，基準 `87eb6df75`）。每一條都對 `9e303c809` 重查過：Opus／high 子 agent 分三塊（ECS kernel 與 core；net、rollback、render、UI、plugins；遊戲端、建置、測試、跨層），本卡抽查證據。分類照主會話在 `-1217-review-inputs` 的定義：

- **A 確定缺陷**：讀程式就能證明，可以寫成一個會失敗的測試（或命令）來重現。
- **B 設計層級**：效能、資料佈局、結構、人體工學，要先比過別家再決定。
- **C 和使用者的既有決定衝突**：逐條交使用者定，本卡不推翻。

重查的總結：`87eb6df75..9e303c809` 之間，engine 只改了 `core/os`、`ecs/kernel`、`world_inspection` 與 `plugins/sdl_gpu`（GPU 驗證層）；net、rollback、render、ui、text、http、physics_3d 一行都沒動。**審查列的缺陷沒有一條被之後的 commit 修掉**（到 `9e303c809` 為止；修訂 1：A18 之後由 #526 處理，見 5.1）；`ApplySync` 從約 500 行長到約 716 行（`World.cpp:1073-1788`）。審查說錯或說得不精確的：被拒的 spawn 不是「靜默」（有 `RejectedSpawns` 計數與診斷）；`Spawn<Bundle<C...>>` 早就有（缺的是 Host 端的 bundle 與 required component）；sdl_window／sdl_gpu 啟動失敗兩邊都報啟動錯誤，不是「建空殼」；HTTP 的 HEAD 不會一直等（對端關閉後回 `Truncated`）；`MetalLayer.mm` 的 `opaque = NO` 是刻意的，而且 iOS 不是建置目標；`core/base`、`core/math` 是 header-only，警告在使用端開。數量類（突變 26 檔／1098 條、7339 個規格標籤、209 處 `.name`）用三種口徑都重算不出審查的數字，表裡寫的是現在重算的值。

### 5.1 A：確定缺陷（排修正批次）

每條都附「怎麼重現」；重現都是讀程式推出來的，**還沒寫成測試**（修正卡照 AGENTS §2 第 5 條：先重現、寫成會失敗的測試、再修）。「丟」＝失敗路徑丟掉並計數、不回到一致狀態（審查的第二種系統性偏差）。

**收尾 PR 和 A 表重疊**（修訂 1，`gh pr view --json files` 與 `git diff origin/gyo2...pull/<n>/head`）：位置以 `9e303c809` 為準，下面三張合併後會移動或改變，**每個修正批動工前對當時的 master 重查該批的條目**。

- #510（同步差分的寫入連番）改 `Params.hpp`、`World.hpp`、`World.cpp`、`Replication.cpp`：A5、A6、A10～A12 的位置。特別是 **A6**：#510 讓 `Mut::Get()` 除了 changed stamp 還取該欄的下一個寫入連番，非 const `operator->` 仍經 `Get()`——純讀 `m->x` 會同時讓 `Changed<T>` 和 #510 的直接寫入偵測都看到一次「寫」。這是 #510 那張卡該知道的事，經主會話轉（第 8 節）；A6 的修法仍在 F3，本卡不改它的分支。
- #517（離場過場的偶發）改 `Connection.hpp`、`Connection.cpp`（含 `Acknowledge`）、`Replication.*`：A7～A13 的位置。
- #527（World 世代閘門，目前只有宣告）會碰 `GenerationGate`：A1 的位置與內容。
- **已經合併的**（`git log 9e303c809..acae64c75 -- <檔>`）：`UiText.cpp`（#526，A18 已處理）、`RenderTargets.cpp`、`Pipeline2d.cpp`（R3 引用的位置）、`PvpWorld.cpp`（A22 的入口，5 個 commit）。

**A 表的三層**（修訂 1，敵對檢查指出「A＝讀程式就能證明、可寫成會失敗的測試」這個定義有幾條不符）：

- **確定缺陷**：A1～A3、A7～A14、A16、A17、A19、A23～A26。照表排批。
- **動到既有規格**（行為是寫明的規格，修就是改規格；**修正卡動工前交使用者定**，照 AGENTS §2 第 6 條）：A5（J-55、DI-KS 18；`SpawnRejectTests.cpp:701-713`）、A6（spec A.6／W-11「Get、非 const `->`、`*` 都算寫入」；`ResMut` 那一半是 DI-KS 28，`target/kernel.zh-Hant.md:119`，使用者 2026-11-23 合併前核准）、A15（rollback 放棄時誰處理）。
- **候選，先調查或先寫測試確認**：A4（只能故障注入）、A20（後果沒追）、A21（理論上）、A22（入口有沒有擋 NaN 沒確認）、A27（註解）。確認是缺陷才修，不是就關。

| 代號 | 缺陷 | 現在位置 | 重現 | 規模 | 批 |
|---|---|---|---|---|---|
| A1 | `noexcept` 函式裡有 `GYO_ASSERT`（違反 `Assert.hpp:26-27` 自己的規則）；`GenerationGate` 的 `if (before == 0) return;` 是死碼 | `engine/orchestration/src/GenerationGate.cpp:9-15`；`engine/orchestration/src/Product.cpp:1194-1205`（`WorldLease` 的 move assignment 與解構子） | 裝會 throw 的測試 handler，沒 Hold 就 `Release()` → `std::terminate`，不是可接的失敗 | 小 | F3 |
| A2 | `Base::Span` 從 const vector 建出可寫的 span | `engine/core/base/include/engine/base/Span.hpp:31-33`（`const_cast`） | `const std::vector<int> v{1}; Span<int> s(v); s[0] = 2;` 編得過 | 小～中（呼叫端跟著改） | F6 |
| A3 | Linux 的檔案監看遇到例外後只送一次 Rescan，執行緒就結束，監看靜默停止 | `engine/core/os/src/sys/linux/FileWatch.cpp:113-115` | 在 `Handle` 注入一個例外，之後不再收到任何變更 | 小（要先做注入點） | F6 |
| A4 | POSIX 的 `WriteFileAtomically` 只有 rename、沒有 fsync，斷電可能留下 0 byte 檔；和 Windows 的 `MOVEFILE_WRITE_THROUGH` 不一致 | `engine/core/os/src/sys/Files.cpp:246` | 只能用故障注入重現，寫不成一般單元測試 | 小 | F6 |
| A5 | Host 寫入不檢查配發器範圍；配發器之後發出同一個 id 時 `Spawn::New` 回 Ok、在同步點被拒，但同一個 System 對這個 id 的 `Commands::Insert` 照樣寫到 Host 的那個無關實體上 | `World.hpp:245-260`；`World.cpp:954-1058`（NetOf）、`:1348-1351` | 配發器範圍 100～101；Host 先 `Insert(100, Tag)`；System `Spawn::New` 得 Ok(100)，再 `Insert(100, X)` → X 落在 Host 的 100 上，新實體不存在 | 中。**動到 DI-KS 18 與 J-55 的規格**（「Insert 落到活著的實體」在 `SpawnRejectTests.cpp:701-713` 是明定行為，那個測試用的是 `SpawnWithId`）：修正卡的動工前核准要使用者定做法（Host 寫入檢查範圍，或作廢被拒 spawn 之後同一發出者的紀錄） | F3 |
| A6 | `Mut<T>` 的非 const `operator->` 經過會寫 changed stamp 的 `Get()`，純讀 `m->x` 也打標記，`Changed<T>` 假陽性；`ResMut` 同樣 | `engine/ecs/kernel/include/engine/kernel/Params.hpp:125-131`、`:490` | ForEach 的參數寫 `Mut<T> m`、只讀 `m->x`，下一次 `Changed<T>` 仍命中 | 小，但**是 Kernel 公開介面**（行為和標頭註解寫的契約一致，要改契約）；Bevy 的 `Mut` 只在 `DerefMut` 才打標記 | F3 |
| A7 | 第一個 RTT 樣本出現前，每次 Collect 都重送全部未 ack 的 piece（`resendMinDelay{0}`，全 repo 沒有地方覆寫） | `engine/modules/net/include/engine/net/Connection.hpp:61`；`Connection.cpp:454、474` | 送一則 reliable 後連續兩次 Collect、中間不 Receive，第二次又送同一個 piece | 小（初始 RTO 與退讓） | F1 |
| A8 | 任一 OrderedReliable entry 超出接收視窗，整個 datagram 在處理 ack **之前**就被拒收：對端的 ack 與其他 channel 的資料一起丟，對端因此更積極重送（丟） | `Connection.cpp:304-311`（refuse）在 `:323-326`（`Acknowledge`）之前 | 收端 inbox 設小、不 Pop，送端送超過 window＋inbox 的量，同時自己的 piece 等 ack → 送端的 piece 永遠收不到 ack | 小～中（先處理 ack，再以 entry 為單位丟） | F1 |
| A9 | 分片數由對端決定（上限約 14k，收到第一片就 `assign`）；reliable 分片沒有逾時，殘缺的分片永遠佔住 slot、channel 卡住 | `Connection.cpp:273-274、343-344`；`:247-259`（只清 unreliable） | 對 256 個 id 各送一片宣告上限片數的分片 → 配置 256×14k 個 slot 不釋放；送到只差一片就停 → channel 卡住 | 中（延遲配置、每連線重組位元組上限與逾時） | F1 |
| A10 | Replication 第一個 value part 不受預算限制：resource 與 deferred 全塞進 part 0，可遠超 `kValuePartBudget`（1100）而在 unreliable 上被分片；`static_cast<uint16_t>(deferred.size())` 超過 65535 截斷，解碼錯位 | `engine/modules/net/src/Replication.cpp:1032`、`:1109-1110`；解碼 `:1742-1747` | deferred 約 135 個實體以上 part 0 就超過 1100 bytes；65536 個 deferred 時 client 端讀錯 | 小（deferred 跨 part 分送）。**改 wire 格式** | F1 |
| A11 | Resync 沒有速率限制：每收到一則就清掉該 peer 的整個 ledger 並全量重送，也不看 generation | `Replication.cpp:225-249` | client 每 tick 送 N 次 Resync，server 每次都全量重送 | 小（冷卻或合併） | F1 |
| A12 | client 端 structure 解析失敗只丟掉計數；等 structure 的 value 一直堆在 `pendingValues`（沒有上限，只有換 generation 才清），也不發 Resync（丟） | `Replication.cpp:1315-1397、1504、1845、1967-1988` | 弄壞一則 structure 訊息，之後的 value 全部堆積 | 中（升級成 Resync 或斷線，加上限） | F2 |
| A13 | server 收 client input 不檢查 `Remaining() == 0`，也會先存一部分 slot 再回 Malformed | `engine/modules/net/include/engine/net/Replication.hpp:1231-1288` | 尾端多帶 bytes 的 input 照樣被接受 | 小 | F1 |
| A14 | HTTP 請求直接串接 method、target、host、header，沒擋 CR/LF；回應 parser 不知道 method（HEAD 帶 Content-Length 時回 `Truncated` 失敗） | `engine/modules/http/src/Http.cpp:58-66`；`:77-92、137-146` | header value 放 `"x\r\nEvil: 1"` → 編出的請求多一行 header | 小 | F6 |
| A15 | rollback 確認點超出 depth 時只 `Abandon`＋修剪 inbox，不套權威值（`Correct` 是空的）；`RollbackAbandoned` 在 rollback 模組外沒有讀者。延遲一直大於 depth 時 client 永遠停在錯的預測上（丟） | `engine/modules/rollback/src/StateRollbackStrategy.cpp:207-209、245-251、355`；`RollbackModule.cpp:120-141` | depth＝2，確認點一直落後超過 depth、值不同 → World 的值永遠不被修正 | 中。**做法要使用者定**：`errors-inform-not-prescribe`（異常只告訴外面發生了什麼，不替外面決定處理）下，是 Engine 直接 snap／Resync，還是保證作者收得到 `RollbackAbandoned` 並提供 Resync 的機制——修正卡的動工前核准定 | F2 |
| A16 | 拿不到 GPU command buffer 時（例：device lost），Texture／Mesh 的建立與更新 op 被清空、receipt 也不確認這幾類；資料端的快取已命中、不會重送，兩端永久不一致（丟） | `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:2943-2947`；`engine/modules/render/src/Render.cpp:386-393`；`RenderWorldModule.cpp:36-41` | 在 RenderTextures 層：Create 後用一份沒套用這個 op 的 receipt 跑 `EndFrame` → op 消失 | 中（receipt 逐筆確認或 op log）。**render 與 backend 之間的契約** | F4 |
| A17 | 字型圖集只增不減；glyph key 含字號，而 UI 字號＝pointSize×連續的 float scale，拖動視窗幾乎每幀一個新字號 | `engine/modules/text/src/GlyphAtlas.cpp:46-79、167`；`engine/modules/ui/src/UiLayout.cpp:455、754-755` | 用 N 種 viewport 寬度重排同一段文字，頁數與 glyph 數一直增加 | 中（量化字號、逐頁逐出；選哪種併 R3） | F4 |
| A18 | UI 沒有字型 fallback 鏈：text 支援多字型，ui 只傳一個 `FontId`，主字型缺字就是豆腐框 | `engine/modules/ui/src/UiText.cpp:46-50`；`TextStyle.hpp:38-39` | 主字型缺字、第二字型已載入，UI 照樣畫豆腐 | 中 | **已由 #526 處理**（`fe6137fa0` 加 `UiText::AddFallbackFont`）；F4 動工前確認後關 |
| A19 | 文字輸入的 Backspace 與游標移動以 code point 為單位（text 模組已有 grapheme 的 `Caret` API） | `engine/modules/ui/src/UiInteract.cpp` 約 127-147 | 對 `é`（組合字元）或 👍🏽 按 Backspace 留下殘片 | 小～中 | F4 |
| A20 | render target `Release` 不檢查依賴它的 `FollowTarget`（候選，後果沒追） | `Render.cpp:298-304` | 建 A、建 `FollowTarget{A}` 的 B、Release A，看 B 的尺寸解析 | 小；先寫測試確認是不是缺陷 | F4 |
| A21 | `uint32_t bytes = width * height * 4` 在 w×h ≥ 2^30 溢位（`MakeTexture` 通常先擋超過裝置上限的尺寸，實際上難觸發） | `GPUDevice.cpp:2987` | 理論上 | 小 | F6 |
| A22 | 網路、資料檔的值是否在入口就檢查 finite（C3 (a)）：`MoveAndSlide.cpp:27、110`、`Playhead.cpp:30` 用 `GYO_ASSERT` 檢查輸入；網路來的 NaN 能不能走到這裡**沒確認** | 同左；入口在 `games/object_fps_pvp/src/world/PvpWorld.cpp:466` 一帶與 net 的 decode | 先查：client input decode 有沒有拒 NaN；有就不是缺陷，沒有就在入口補 `Result` | 小～中（先調查） | F6 |
| A23 | 所有 preset、所有組態的產物寫到同一個 `${repo}/build/target/<product>/bin`（`GYO_OUTPUT_ROOT` 是 CACHE、不隨 binaryDir 變，沒有 preset 覆寫）；交替建置兩個 preset 互相覆蓋，ctest 用 `$<TARGET_FILE:…>` 可能跑到另一棵樹的 binary；並行建置 race | `build/cmake/GyoBuild.cmake:3`；`GyoRuntimeDeployment.cmake:47-51`；`GyoTools.cmake:118-121`；`GyoGameProject.cmake:208`；`GyoContent.cmake:215` | Apple Silicon 上 `ci-macos` 建置 → `ci-macos-x64` 建置（同一路徑被覆寫成 x86_64）→ 再建 `ci-macos` 不重連結 → `lipo -archs` 顯示 x86_64（照 Ninja 的 mtime 規則推論，**沒實跑**） | 小～中。**連帶**：打包、CI 的 artifact 路徑、寫死 `<build>/../../toolchain/bin` 的突變清單（`tests/audio_editor`、`tests/voxel_map_editor`） | F5 |
| A24 | 舊的 components 系統是死碼但仍接線（`GYO_ENABLE_*` 沒人讀、所有 project.json 都是 `"components": []`、SDL 安裝段永遠不跑）——〈後續小事〉已有一列 | `GyoComponents.cmake`；`GyoBuild.cmake:42`；`CMakePresets.json:50-52`；`tests/common/cmake/ComponentTests.cmake`；`GyoRuntimeDeployment.cmake:68-100` | `git grep 'GYO_ENABLE_\(SDL\|UFBX\|IMGUI\)'` 只命中它自己和它的測試 | 中（約 8 檔） | F5 |
| A25 | `core/io`、`os`、`threads`、`time` 是 STATIC library，沒有開警告選項 | `engine/core/{io,os,threads,time}/CMakeLists.txt` | 在 `gyo_io` 的 .cpp 加未使用變數，建置不出警告 | 小（開了可能冒出一批警告，要先量） | F5 |
| A26 | `examples/sdl_window` 的 `std::stoll(argv[2])` 沒有 catch | `examples/sdl_window/main.cpp:89` | `--frames abc` → `std::invalid_argument` → terminate | 小 | F6 |
| A27 | `tests/common/authority_scan/CMakeLists.txt:4-5` 的註解說 object_fps_pvp 會註冊產品掃描，實際上 `a8387b7a7`（r0b）刪了之後沒加回 | 同左 | 讀碼 | 小（註解；要不要加回產品掃描屬 B／R5） | F6 |

工具的兩個問題不在 A 表，屬 harness 卡（突變選取邏輯），經主會話轉：`container_run.py plan` 遇到 authority_scan 清單會 `KeyError`（第 4.1 節）；`os-subsystem` 的 `od-win-connreset-on` 平台寫成 `"windows"`，永遠不會跑。

**照 AGENTS §3 不處理的**（重查判成防誤用，不加守衛，留給每批的設計審查）：「sdl_gpu 只能一個 World」沒有在 Build 擋（`SDLGPUPlugin.cpp:43-48`；重查推論兩個 World 輪流 Submit 的後果可能是貼圖遺失、不只是重傳，沒有實跑）；`KernelSettings` 可以被 System 寫；`WorldLease::Return` 不檢查執行緒（標頭已規定要在 Product 的執行緒呼叫）。

### 5.2 B：設計層級（研究卡提案）

照批次表〈每批的設計審查〉第 5 項與記憶 `bevy-primary-reference`：ECS 相關以 Bevy 為主參考，至少再比兩家；`detection-before-evaluation`：效能類先量再定，不先排修正。每張研究卡都是「比較＋量測＋建議」，產出交使用者定，不直接改機制。

| 代號 | 研究卡 | 收的審查條目（重查都「仍成立」） | 參考（本機 `~/Code/GitHome`） | 先量什麼 |
|---|---|---|---|---|
| R1 | **ECS 熱路徑與資料佈局** | Query 每實體多次二分搜尋＋virtual＋TLS、`Entities()` 每次配置、沒有 merge-join（`Params.hpp:304-405`、`World.cpp:454-482`）；結構變更 O(N)（`EntityColumns.hpp:75-90`、`World.cpp:1292-1299`）；deferred command 成本（`ComponentIdOf` 線性、每 component 一次 `make_unique`）；`ApplySync` 716 行；MessageBuffer 滿載退化（`Storage.hpp:249-257`）；為錯誤訊息預付字串（`Executor.cpp`、`Product.cpp:606-616`）；byte snapshot 驗證；`Sync() const` 的 `const_cast`；Hasher 是序列化；**連同 C1（K2）與 K4** | Bevy（archetype table＋sparse set、`QueryState` 的快取、`Components` 用 Vec＋TypeIdHashMap）、flecs（table、query cache、`ecs_map_t`）、Unity Entities（chunk） | 照 kernel 的 RC 6（4,000 實體、1 ms p95）量 Query、結構變更、同步點；先建量測再比方案 |
| R2 | **Kernel 給作者的介面**（人體工學） | typed schedule／stage、system builder、名稱從 `&Fn` 推導（`SystemOptions` 70 處、`Mount` 29 處、object_fps_pvp 自寫 9 個註冊 helper）；Host 端 bundle 與 required component（`Screens.cpp:402-410` 連 8 次 Insert）；實體 ID 由遊戲手切數字空間（`PvpWorld.hpp:308-309`、`FrameEntities.hpp`）；欄位一次宣告導出 Hash／Codec／equality、穩定 wire id（`HashValue` 129 處、`kInSummary = false` 410 處）；同一個 Insert 多套語義；`WorldLease` 的 RAII 歸還；未解析的 order 是否預設報錯 | Bevy（`Bundle`、required components、`ScheduleLabel`／`SystemSet`、`IntoSystemConfigs`）、flecs（prefab、pipeline phase）、Unity Entities（baker、`IComponentData` 的程式碼生成） | 先數：一個典型功能要寫幾處（例：加一個同步元件要動幾個檔）；不量效能 |
| R3 | **render 的 prepared 層與資源生命週期** | extract／queue 每幀每實體重算（`MeshRenderModule.cpp:47-54`、`Material.cpp:117-127`）；資產貼圖永不釋放（`Pipeline2d.cpp:127-138`）；A17 圖集的做法（量化／SDF／LRU）；每相機中間貼圖跟整個 target（`RenderTargets.cpp:129`）；`ExtractedCamera` 是多系統共寫的大 struct；render 依賴 world_asset（方向）；shader ABI 實際是 SDL_GPU 的形狀；模型自帶材質沒接到渲染；`GPUDevice.cpp` 3213 行；UI 每幀全量 Sync／Layout／Compose | Bevy（`RenderAsset` 的 prepare、Extract／Prepare／Queue、specialized pipeline、`bevy_text` 的圖集）、Godot（`RenderingServer`、`TextServer` 的字型快取） | 每幀配置次數、extract／queue 的時間、長時間遊玩的顯存曲線 |
| R4 | **網路傳輸與複製的結構** | 擁塞控制、pacing、單訊息 16 MiB（A7 以外的部分）；Replication 2357 行、`ReplicateOut` 459 行、每 tick 全量掃描；以已 ack 的封包判定送達（delta）；net 依賴 rollback／authority（方向反）；握手 token 不檢查、以端點為 key；網路 parser 沒有 fuzz；網路 IO 在遊戲執行緒 | lightyear、bevy_replicon、Unity Netcode（本機都有） | 每 tick 的掃描成本與頻寬（RTT／tick 倍的重送） |
| R5 | **建置與測試的基礎設施**（含 C5 的守衛盤點） | registry CSV 在 CMake 逐字元解析、依賴寫兩處、54 個 GLOBAL property；不能以套件被外部使用（沒有 `install(EXPORT)`）；警告區塊複製 121 份、沒有 `-Werror`；CI 沒有 sanitizer、preset 全是 RelWithDebInfo；client 測試靠真實時間（`ClientTests.cpp` 8862 行、20 處 `sleep_for`）；`test_workflow_gates.py` 文字比對 YAML；12 支守衛以 ctest 存在（含 entity_store 的 W2／W3 與 K2／K3 重複）；SHA-256 golden、出貨數值的斷言、依批次分組的測試 | Bevy（`tools/ci`、`clippy.toml`、`[workspace.lints]`）、Godot（`misc/scripts`＋pre-commit）、flecs（編譯矩陣、`-Werror`） | sanitizer 一輪會抓到什麼（先在 Linux 主機跑一次 ASan／UBSan／TSan 看現況） |

遊戲端「自建平行的引擎」（`ClientWorld.cpp` 4496 行、繞過 AssetStore 直接 `FbxLoader`、三種錯誤處理並存、`main()` 重複且不用 shell 模組）是 R2 的消費端，等 R2 的結果再開產品卡，不另開研究卡。


### 5.3 C：和使用者既有決定衝突的五條（逐條交使用者定）

別家做法的出處都是 `~/Code/GitHome` 的原始碼（Opus／high 子 agent 調查、本卡引用）；EnTT、Unreal Mass、rustc 本機沒有原始碼，沒有列。

#### C1 Kernel 禁用 hash 容器（`kernel_guard.py` K2）

- **原決定的出處**：條文是 DI-KS 3「World、Scheduler、Executor 不用雜湊順序、指標比較、執行緒完成順序決定任何順序」（`target/kernel.zh-Hant.md:27`，系譜 W-10）。守衛 K2 是 `v8-arch-kernel-scaffold` 第 3.1 節訂的（2026-11-13，架構師核定），擋 `unordered_`、`std::hash`、`hash<` 這幾個字（`tests/common/kernel/kernel_guard.py:29`）。**K2 擋的範圍比條文寬**：條文禁的是「拿雜湊順序決定順序」，守衛連「從不迭代的查找表」也擋。我沒有找到使用者對 K2 這個寬度本身的決定。
- **審查的主張**：型別 id → ComponentId 是線性 `FindType`（`Registry.cpp:171-176`；`ComponentIdOf` 在 `World.cpp:425-430` 每次 Get／Insert 都走），根因之一是 K2 連不迭代的查找表也不准用。
- **別家**：Bevy 的型別查找用 `TypeIdHashMap`（`bevy_utils/src/map.rs:45`），順序全部來自 `Vec`（`Components` 的索引就是 ComponentId，`bevy_ecs/src/component/info.rs:385-387`）；它的 `HashMap` 預設是固定 seed（`bevy_platform/src/hash.rs:14-31`），沒有用 lint 禁止迭代，而是文件寫明 query 順序不可依賴。flecs 用自寫的 `ecs_map_t`，雜湊沒有隨機 seed（`src/datastructures/map.c:47-53`）。Godot 的 `HashMap` 照插入順序迭代（`core/templates/hash_map.h:42-46`）。三家的共同點：**雜湊表只拿來查找，順序走陣列**。
- **建議**：這一條現在不定，併進 B 的「ECS 熱路徑」研究卡一起比。理由：審查自己給的修法（每型別 `static inline` 快取）又會碰到 K4（Kernel 禁非 constexpr 的 static），單改 K2 解決不了，要在研究卡把 K2、K4 和查找的做法一起比過再定。要定的選項：(1) 維持 K2；(2) K2 收窄成「不准迭代雜湊容器」（照 Bevy／flecs：查找可以用，順序只走陣列）；(3) 交研究卡（建議）。

#### C2 禁 atomic，只有 Serial executor（K3、LIM-2）

- **原決定的出處**：DI-KS 15「Kernel 不擁有執行緒、不讀時鐘或亂數」（`target/kernel.zh-Hant.md:74`）；LIM-2「v1 只有 Serial：任何 Parallel 宣告是啟動錯誤 D-E17」（`target/limits.zh-Hant.md:12`，**使用者 2026-11-22 核准，`v8-arch-gyo2-authority-rollback`**），修改條件是「量到某個 schedule 的 tick 超出計畫預算時重看」，三條路（實作 Parallel、拆 World、葉子函式內的 job 並行）已經寫好。K3 的註解寫明「加 Parallel 的那一批改這支守衛」（`kernel_guard.py:30-34`）。
- **審查的主張**：access 推導、衝突分析、threadBound、byte snapshot 驗證都為平行化付了成本，executor 卻只有 Serial；`Sync() const` 用 `const_cast` 改內部表格（`World.cpp:73-75`），兩條執行緒讀同一個 const World 就是 data race，而守衛又禁 atomic。要嘛做平行 executor，要嘛承認永遠 Serial 並瘦身。
- **重查**：`const_cast` 屬實；data race 照現行契約走不到——`Product.hpp:28-30` 規定被借出的 World 以外一律單執行緒，被借出的 World 不能當 extract 來源（`Product.cpp:1166-1170`）。沒跑 TSan。
- **別家**：Bevy 的 `SingleThreadedExecutor` 和 `MultiThreadedExecutor` 實作同一個 trait，wasm 或關掉 `multi_threaded` 時用前者（`bevy_ecs/src/schedule/executor/mod.rs:29-64`）；它的 atomic 只用在 World 的全域 `change_tick`，各 component 的 tick 不是 atomic（`world/mod.rs:108`、`storage/table/column.rs:29-30`）。flecs 和 Unity Entities 的 system **排程本身是逐個執行**，平行發生在一個 system 內部（flecs `multi_threaded` 把實體分給 worker，`src/addons/system/system.c:99-100`；Unity 是 system 排出的 job，`ComponentSystemGroup.cs:698-723`）。本機原始碼裡沒有「只能 serial、也沒有 system 內並行」的成熟 ECS。三家都用讀寫集合推導衝突，所以 access 分析不只為了平行：GYO 也拿它做存取驗證（A.6）與歧義列出。
- **建議**：**維持 LIM-2 與 K3**。修改條件已經寫好，且沒有量到超預算；flecs、Unity 的做法（排程逐個、system 內並行）就是 LIM-2 的第 3 條路，不用改 Kernel。審查說的「儀式」不成立的部分：access 分析本來就服務驗證與歧義。`Sync() const` 的 `const_cast` 不靠 atomic 也能修（讓接版本不在 const 路徑上），放進 B 的 Kernel 清理，不擋搬遷。

#### C3 `GYO_ASSERT` 永遠開，且被拿來驗證輸入

- **原決定的出處**：AGENTS §1 第 9 條「Assert 只用在程式的錯誤」；`docs/architecture/error-handling.md`「`GYO_ASSERT` 在每種建置組態都一樣」；**使用者 2026-11-12 `v8-arch-kernel-break-hook`**：「一個事件只有一種性質」，照 Go 的做法（panic＝`GYO_ASSERT`），不分 debug／release；`v8-arch-kernel-verification-not-assert`（11-12）：`GYO_ASSERT` 不動（常開、abort）。
- **審查的主張**分三件：(a) 拿永遠開的 assert 驗證資料與玩家輸入（`MoveAndSlide.cpp:27、110` 檢查 finite），release 一個 NaN 速度就 abort，對 server 等於一個 client 能打掛整個服務；(b) 分成永遠開的 `GYO_ASSERT` 和開發期的 `GYO_DEBUG_CHECK`；(c) `IM_ASSERT` 接到 `GYO_ASSERT`（`plugins/imgui/include/plugins/imgui/ImguiConfig.hpp:18`），release 會 abort。
- **別家**：Godot 的 `ERR_FAIL_COND`（印錯後 return）和 `CRASH_COND` 在 release 也開著，只有 `DEV_ASSERT` 包在 `DEV_ENABLED` 裡，而且註解說多數情況不要用（`core/error/error_macros.h:828-867`）；資料檔錯誤回傳 `Error` enum（`core/io/image_loader.cpp:84`）。Bevy 的資料載入回 `Result`（`bevy_asset/src/loader.rs:38`），Rust 的 `assert!` 永遠開、`debug_assert!` release 關。flecs 的 `ecs_assert` 在 `NDEBUG` 下拿掉，但可以用 `FLECS_KEEP_ASSERT` 留著（`include/flecs/addons/log.h:470-479`）。Dear ImGui 要求保持 assert 開著（`imgui.cpp:213-214`），可恢復的錯誤另有 `IM_ASSERT_USER_ERROR` 與 error recovery 選項（`imgui.h:2283-2300`）。
- **建議**：三件分開判。
  - (a) **不是和決定衝突，是違反 AGENTS §1 第 9 條**：來自網路、資料檔、玩家的值在進來的地方（decode、載入）就要檢查並回 `Result`，內部函式才能用 assert 當前置條件。列進 A 類的修正批（先找出網路與資料的入口有沒有檢查 finite；有的話 `MoveAndSlide` 的 assert 是對的前置條件，沒有就補在入口）。
  - (b) **維持「常開、不分組態」**：和 Godot 的 `ERR_FAIL`／`CRASH_COND`、Rust 的 `assert!` 一致；審查擔心的每幀成本（`RequireRenderContracts`）是效能問題，放進 B。
  - (c) **維持 `IM_ASSERT` → `GYO_ASSERT`**：ImGui 自己的建議就是保持開著；ImGui 只在工具與開發用的畫面。
  - 要定的：(a)(b)(c) 是否照建議。

#### C4 規格編號寫進程式碼與錯誤碼

- **原決定的出處**：我**沒有找到**使用者明定「註解要寫規格編號」的決定。找得到的有三處，都是這個慣例的來源，但沒有直接規定註解：(1) **使用者 2026-11-11 `v8-arch-kernel-result-errors`**：`KernelError` 帶「規則代號」（`target/error-handling.md:14`「violated rule id」）；啟動錯誤碼（`D-E…`、`R-E…`）由 `kernel-app-boundary-declaration` 第 3.1 節訂；(2) DI 條文的「守衛」欄用含條號的測試名指向測試（例：`target/kernel.zh-Hant.md:27`「DI-KS 3: a second round …」）；(3) `tests/common/mutation/README.md` 第 9 項：突變的 `guards` 欄寫「文件名 條號」。另外 AGENTS §2 第 7 條只規定註解用英文。
- **審查的主張**：engine 與 plugins 有上千處「DI-KS xx」「spec F-13」「M1 of PR-2's review」之類的引用，錯誤碼叫 `DE14`、`RE5`；脫離當時的審查情境，這些註解不能自我解釋。方向：註解只寫「為什麼」，不變式交給斷言與型別，錯誤碼用可讀名稱。
- **別家**：三家的錯誤型別都以可讀名稱為主，數字只是附屬：Bevy 的錯誤是 enum variant 加可讀字串（`bevy_ecs/src/query/error.rs:11-23`），另有 9 個常見誤用的「編號＋說明頁」（`errors/B0001.md`～`B0009.md`，訊息附 URL，`world/mod.rs:2602`）；Godot 是 `enum Error` 的名字（`ERR_FILE_NOT_FOUND`，`core/error/error_list.h:46-58`）；flecs 的數字碼經 `ecs_strerror` 轉回名字（`src/addons/log.c:759-771`）。註解引用的是 issue（Bevy 用完整 URL、Godot 用 `GH-n`），不是規格條號。
- **建議**分三件：
  - 錯誤碼：**名字為主、代號為輔**（照 Bevy／Godot）。現在 `StartupCode` 的列舉值就是代號（`DE1`、`DE14`、`RE7`…，`engine/ecs/kernel/include/engine/kernel/KernelError.hpp:142-148`），`StartupError.rule` 也是 `"H-1"` 這類編號；改成可讀的列舉名，文字形式（`ToString`）附上原代號。代號保留，因為 DI 與 HANDOFF 用它找；`ToString` 的文字照註解所說是唯一進指紋與檔案的形式，所以文字不變、只改列舉名，不動指紋。
  - 測試名裡的條號：**維持**。它是 DI 守衛欄 → 測試、突變 `guards` → 條文的連結，拿掉這條鏈就斷了。
  - 註解：engine 與 plugins 的 C++ 現在有約 1650 處條號引用（1404 行；`RenderCommands.hpp` 794 行裡 362 行是註解）。之後的規則改成「註解先寫為什麼，條號只能跟在說明後面當索引」；舊的不集中改寫（改寫幾千處會碰到大量突變的 `find`），碰到時順手改。這條規則屬 AGENTS／harness，使用者同意的話轉 harness 卡寫。
  - 要定的：三件是否照建議；註解的規則交不交 harness 卡。

#### C5 AGENTS §3「不加防誤用的守衛」與現有守衛

- **原決定的出處**：AGENTS §3「誤用を防ぐためのガードは足さない」（2026-11-23 `v8-rules-core-agents`）；**使用者 2026-11-22 `v8-arch-gyo2-design-review-stage`**：「現在底層是那種『誤用、亂用不加守衛和突變』的設計（我個人是不想讓所有東西都卡死，會變成守衛過彌合狀態。後面我想改設計都會變成之前的形狀）」——改由每批的設計審查看；先例：`v8-arch-gyo2-audio-review-merge-approved` 拿掉 audio DI 4 的原始碼掃描守衛、`v8-arch-gyo2-sdl-t-guard-engine-only` 守衛只守 Engine 這一側。
- **審查的主張**：`kernel_guard.py`、`naming_guard.py`、`plugin_boundary_guard.py`、`retired_names.py` 本質是 lint，卻以 ctest 存在、各帶 selftest；K2、K3 把重要的設計決定藏在測試基礎設施裡；`test_workflow_gates.py` 用自寫 regex 切 YAML 做文字比對。方向：actionlint、clang-tidy，只留工具表達不了的守衛。
- **別家**：Bevy 的 CI 入口是 `tools/ci`（fmt＋clippy `-Dwarnings`），禁用 API 寫在 `clippy.toml` 的 `disallowed-methods`（理由是 libm 決定性，`clippy.toml:13-41`），自寫掃描只有一小段 inline bash（`ci.yml:555-570`）。Godot 的掃描腳本在 `misc/scripts/`，由 `.pre-commit-config.yaml` 登記、CI 對變更檔跑（檔頭授權、header guard、檔案格式、include 寫法）。flecs 幾乎全靠編譯器警告（`-Werror`）。三家都把掃描放在 CI 或 pre-commit，**不放在單元測試裡**。
- **建議**：**原則上不衝突**：§3 禁的是「防誤用」的守衛，K2、K3 等守的是寫明的 DI 條文（記憶 `no-guards-against-misuse`：守衛只守寫明的契約）。真正的問題有兩個：哪些守衛其實在防誤用（例如 C1 那種比條文寬的），以及守衛放在 ctest 還是 CI 的 lint 步驟。建議搬遷後開一張研究卡做守衛盤點：逐支對照它守的條文，比條文寬的部分列出來交使用者，放的位置照別家（CI／pre-commit）比。11-13 master 時代有一份 `plans/kernel/guards-inventory.zh-Hant.md`，gyo2 之後沒更新。現在不刪任何守衛。
  - 要定的：守衛盤點的研究卡要不要開、排在搬遷後。

## 6. 批次、順序與「模型／檔位」

使用者 2026-12-17：「現在先做準備工作，等其他功能完成了再啟動遷移」。所以下面全部是計畫；這週（`-1216-week-close-out`）只收尾現有卡片，修正批次與研究卡都排在搬遷之後。

```
gyo2 → master
├─ P  準備（本宣告）                     Opus／high      ← 現在
├─ H  健檢（Linux，3 個名稱）            突變佇列卡      ← 開工條件成立之後、搬遷之前
├─ M  搬遷（M2）                        Opus／medium    ← 健檢跑完、使用者說「合併」
├─ F  修正批次（A 表，PR 指 master）
│  ├─ F5 建置輸出目錄＋死碼＋警告        Opus／high      ← 搬遷後第一批
│  ├─ F1 網路傳輸的失敗路徑              Opus／high
│  ├─ F2 複製與回滾的一致性              Opus／high
│  ├─ F3 Kernel 的正確性                Opus／high
│  ├─ F4 render／UI／text               Opus／high
│  ├─ F6 小件                           Opus／high      ← 和上面不碰同檔，可並行
│  └─ F0 健檢存活的修正卡                依存活數再定
└─ R  研究卡（B 表）R1～R5               Opus／high      ← 搬遷後；R1、R2 先
```

### 6.1 每批

| 批 | 內容 | 段 | 實作者 | 純程式碼審查 | 檢證者 | 估時 | 先後的理由 |
|---|---|---|---|---|---|---|---|
| H | 健檢（第 4 節）＋閘門（第 4.0 節） | **上段**（結果決定搬遷的閘門） | 跑：突變佇列卡（Linux 6 段；本機的 `darwin`、authority_scan 也由它跑）；stale 修正：#529 卡（本卡，搬遷前已修）；**存活的三類分類：佇列卡 Opus／high**（分類直接決定閘門第 4 條） | — | 分類由主會話抽查 | 牆鐘 11～15 h（3 個名稱，下限）＋本機約 1 h（未量） | 搬遷前把「改動檔案的完整重跑」做完（`-1217-mutation-principle`），佇列清空、存活分類（`-1217-mutation-decoupled`） |
| M | 搬遷：開分支、`merge -s ours`、驗 tree、PR、L1、等「合併」、retarget 開著的 PR、tag／lock gyo2、HANDOFF、通知各卡 | 上段（主線與整合對象；判斷不了歸上段）；操作本身是 low 的定型作業 | Opus／medium（計畫寫明；定型作業但在上段，不用小模型） | 不需要（tree 和 gyo2 逐位元相同，用 `git diff` 驗） | — | 操作約 1.5 h＋L1 等待 | 閘門第 4.0 節五條都成立之後 |
| F5 | A23、A24、A25 | **上段**（A23 改產物位置，連帶打包、CI artifact 與突變清單的路徑） | Opus／high | Opus／high（建置，不是機制） | Opus／high（改到突變清單的 `command` 路徑時） | 約 8 h | 輸出目錄共用會讓本機交替建置時測到別棵樹的 binary，之後每一批的本機驗證都受影響，所以第一個做 |
| F1 | A7、A8、A9、A10、A11、A13 | **上段**（協議、wire 格式） | Opus／high | **Fable／high**（機制級別，`pure-review-fable-only-for-mechanism`） | Opus／high | 約 16 h | 審查認為「失敗路徑」是最該先修的一類；網路是 PvP 的主戰場（Windows Client＋Linux Match） |
| F2 | A12、A15 | **上段**（複製與回滾的一致性；A15 的做法要使用者定） | Opus／high | Fable／high | Opus／high | 約 10 h（不含做法的決定） | 接在 F1 後：A12 的 Resync 升級依賴 F1 的 A11（Resync 冷卻） |
| F3 | A1、A5、A6 | **上段**（Kernel 公開介面；A5 動 DI-KS 18 與 J-55，A6 動 A.6／W-11 與 DI-KS 28，兩條的做法動工前交使用者定） | Opus／high | Fable／high | Opus／high | 約 10 h | A6、A5 會改作者看得到的語義，排在 R2 之前讓研究卡以修好的行為為準 |
| F4 | A16、A17、A19、A20（A18 已由 #526 處理，動工前確認） | A16 **上段**（render 與 backend 的契約）；其餘下段 | Opus／high | A16 Fable／high；其餘 Opus／high | Opus／high | 約 16 h | A17 的做法（量化或逐出）可以先做最小版本（量化），完整方案等 R3 |
| F6 | A2、A3、A4、A14、A21、A22、A26、A27 | 下段 | Opus／high（A2 的呼叫端改動、A3／A4 的 OS 層要讀懂現有設計，不是逐字修改） | Opus／high | — | 約 8 h | 和 F1～F5 不碰同檔，可以並行；A22 先調查（網路 decode 有沒有擋 NaN），不是缺陷就關 |
| F0 | 健檢存活的修正卡 | 依存活內容判 | Opus／high | 依內容判 | 依內容判 | 依存活數 | 健檢後；和 F 批碰同檔的併進該批 |
| R1～R5 | 第 5.2 節 | 研究，不改機制 | Opus／high（每張先量再比） | — | — | 各約 6～10 h | R1、R2 先：Kernel 是所有東西的底；R3、R4 接著；R5 和 harness 卡的 CI 調整一起排 |

- 「純程式碼審查」照 navigator：Fable 只給機制級別（F1、F2、F3、F4 的 A16），其他 Opus（記憶 `fable-paused-use-opus`、`pure-review-fable-only-for-mechanism`，12-16 起「恢復但慎用」）。
- 每批照現行流程：事前宣告 → 動工前核准 → 重現測試 → 修 → 設計審查 → 突變（`-1217-mutation-principle`：(1) 只跑改動行上的、新加或改過的、殺它的測試被改過的；(2) 只跑自己這一層；(3) 不因碰到一個檔就跑整份清單；結果交突變佇列卡，`-1217-mutation-decoupled`）→ L1 → 合併前核准。
- 修正批次的 PR 指 master，合併仍照 `-1216-merge-when-done` 的常設授權（第 3 條已由 `-1217-mutation-decoupled` 改成「本批該跑的突變已交佇列卡，或是 0 條」）；搬遷 PR 本身不在常設授權裡，只認使用者說「合併」。

### 6.2 搬遷的步驟（M，核准後才做）

1. 前提：第 4.0 節的閘門五條都成立（開工條件；H 跑完；佇列清空；存活分類；沒有 stale）。
2. 從當時的 `origin/gyo2` tip 開 `gyo2-to-master`，`git merge -s ours origin/master`；`git diff origin/gyo2 HEAD` 必須為空，不為空就停。
3. 推送、開 PR → master（非 draft），PR 說明列 tree 相同的證據與健檢結果；`CI gate` 綠。
4. 使用者說「合併」→ `gh pr merge <n> --merge --match-head-commit <sha>`。
5. 合併後的 push run：L1、Quick、編譯快取、發布 3 個 snapshot（第 7.2 節 A）。確認 `tools`、`object_fps_pvp`、`object_connect` 三個 prerelease 都發出、兩個最舊的 snapshot 照保留數刪掉；發布失敗就開指向 master 的小 PR 修好重跑，不 revert 搬遷。
6. 開著的 PR 逐張 `gh pr edit <n> --base master`，逐張確認改動的檔案數與 retarget 前相同。`pull_request` 的 types 不含 `edited`（`cross-platform.yml:10-11`），retarget 不會重跑 CI，`CI gate` 沿用對 gyo2 的結果（tree 相同、影響不大）；下一次 push 才會對 master 跑。
7. 打 tag `gyo2-final`（搬遷前的 gyo2 tip），gyo2 照第 7.1 節第 2 項處理。
7a. 突變工具的預設 base：`tests/common/mutation/container_run.py:53` 寫死 `BASE_REF = "origin/gyo2"`（`:817` 的 `--base-ref` 預設用它；全 repo 非文件檔裡唯一寫死 gyo2 的地方）。搬遷後拿凍結的 gyo2 當 base 會多選、刪掉 gyo2 後 `plan` 會失敗。改成 `origin/master` 屬 harness 卡（突變選取工具）；改法**不放進搬遷 PR**（tree 要和 gyo2 相同），做成搬遷後第一張指向 master 的小 PR。改好之前，突變佇列卡每次明給 `--base-ref origin/master`，gyo2 不刪。
8. HANDOFF 一列；通知各卡與主會話：之後 `fetch`＋`merge origin/master`（不是 `origin/gyo2`），PR 的 base 是 master；主會話自己的工作樹改跟 master（記憶 `keep-own-worktree-current` 由主會話更新）。

## 7. 待決的判定（修訂 1：本卡自判，`-1217-529-self-judge`）

使用者 2026-12-17「#529 選A」：13 項由本卡先判、經敵對檢查（Opus／high，只給這份宣告與使用者原話），整份交使用者看。第 4 項（公開 snapshot）仍由使用者定，單獨列在 7.2。A5（DI-KS 18 與 J-55）、A6（A.6／W-11 與 DI-KS 28，使用者 11-23 核准）與 A15（rollback 放棄時誰處理）的做法不在這 13 項裡：在各自修正卡的動工前核准時交使用者定（第 5.1 節「動到既有規格」）。

### 7.1 本卡的判定（12 項）

| # | 題 | 判定 | 理由 | 證據的位置 |
|---|---|---|---|---|
| 1 | 搬法 | **M2**（短命分支上 `merge -s ours origin/master`、經 PR 合進 master）。master 那份 504 行的 entity-store 重審**不搬** | 搬完的 tree 和驗過的 gyo2 逐位元相同；不 force push、不改分支名、gyo2 本身不收 master（`-no-master-merge` 不動）；經 PR 讓 `CI gate` 把關。重審的對象是 master 的舊 entity-store，gyo2 之後另定了 `v8-arch-gyo2-use-entity-store`；歷史裡用 `git show 3b411e218:docs/architecture/plans/entity-store/rereview.zh-Hant.md` 查得到 | 第 1 節「合併後和 gyo2 不同的地方」列（`git diff origin/gyo2 fd695c8f3`）；第 2 節表；AGENTS §4；master 保護（`gh api repos/…/branches/master/protection`） |
| 2 | 搬完後的 gyo2 | 打 tag `gyo2-final`、lock branch；一週後、確認沒有 base＝gyo2 的 PR、且突變工具的預設 base 已改成 master（第 6.2 節 7a）再刪分支 | tag 保住 tip，刪分支之後仍可從 tag 復原；lock 擋住搬遷後誤推到 gyo2；一週讓各卡把 `merge origin/gyo2` 換成 `merge origin/master` | 第 6.2 節步驟 6～8 |
| 3 | 文件路徑的整理 | **搬遷後另開**，交 harness 卡（HANDOFF 結構）與圖書管理員；搬遷 PR 不動路徑 | `target/v2/` 282 檔被 HANDOFF、記憶、卡片 brief、dev_log 引用；搬遷和改路徑同一個 PR，L1 綠也證明不了連結沒斷；M2 的「tree＝gyo2」也會不成立 | 第 1 節「文件」列；第 2 節「文件路徑」段 |
| 5 | 健檢的 `win32` 65 條 | **記成缺口、不擋搬遷**；有 Windows 機器的空檔時可以另跑 | 閘門照使用者的原話與 D184 範圍 A 是「Linux 完整重跑」；使用者 12-17 的方向是突變不擋流程（`-1217-mutation-decoupled`），把另約一台機器放進閘門是本卡自己加的條件，所以不加。和 `od-win-connreset-on` 同樣處理。缺口寫進搬遷 PR 的說明 | 第 4.0 節「記成缺口」；這 65 條在主 checkout `build/evidence/` 的 71 份 `summary.json` 裡沒有一次 Windows 執行；`io_user_files_mutations.json`、`os-subsystem/scripts/mutations.json`、`target/v2/scripts/sdl_mutations.json` |
| 6 | 健檢的時機與拆法 | **搬遷前**；head 定在閘門第 1 條成立之後的 gyo2 tip；拆 3 個名稱交突變佇列卡排 | 一個 head 一份結果，修正卡對同一份程式；H 開跑後的程式改動由各 PR 的新原則進佇列，閘門「佇列清空」補上這一段，不用重跑 H；拆開讓佇列卡插在其他卡之間 | 第 4.0、4.3、4.4 節；HANDOFF `-1217-mutation-principle`、`-1217-mutation-decoupled` |
| 7 | A 表修正批次的順序 | F5 → F1 → F2 → F3 → F4，F6 並行；**全部在搬遷之後**；每批動工前對當時的 master 重查該批的條目；「動到既有規格」的 A5、A6、A15 在動工前核准時交使用者定，「候選」的 A4、A20～A22、A27 先確認 | F5（輸出目錄共用）影響之後每一批的本機驗證；F1 是網路的失敗路徑；F2 的 A12 依賴 F1 的 A11；F3 改作者看得到的語義、要在 R2 之前。#510、#517、#527 改到 A1、A5～A13 的檔，所以要重查 | 第 6.1 節「先後的理由」欄；第 5.1 節「收尾 PR 和 A 表重疊」 |
| 8 | B 表研究卡 | 搬遷後開 R1～R5，R1、R2 先；每張只產出「比較＋量測＋建議」，不直接改機制 | Kernel 是其他模組的底，R3、R4 的結論依賴 R1、R2；效能類先量再定 | 第 5.2 節；批次表〈每批的設計審查〉第 5 項（Bevy 為主、至少再比兩家） |
| 9 | C1 K2 禁 hash | **交 R1**；R1 要把「條文禁的是拿雜湊順序決定順序，K2 連不迭代的查找也擋」這個寬度差列出來 | 單改 K2 解決不了：審查的修法（每型別 `static inline` 快取）會碰到 K4（Kernel 禁非 constexpr 的 static），要和 K4、查找的做法一起比 | 第 5.3 節 C1；`target/kernel.zh-Hant.md:27`；`tests/common/kernel/kernel_guard.py` 的 K2、K4 |
| 10 | C2 K3 禁 atomic、只有 Serial | **維持 LIM-2 與 K3**；`Sync() const` 的 `const_cast` 放進 R1 | LIM-2 是使用者 11-22 核准、修改條件「量到超預算」沒有觸發；flecs、Unity 的「排程逐個、system 內並行」就是 LIM-2 寫好的第 3 條路；data race 照現行契約走不到 | 第 5.3 節 C2；`target/limits.zh-Hant.md:12`；`Product.hpp:28-30`、`Product.cpp:1166-1170` |
| 11 | C3 `GYO_ASSERT` | (a) 網路與資料的值在入口檢查、回 `Result`，進 F6 的 A22（先查有沒有缺口）；(b) **不加** debug 級的 assert；(c) `IM_ASSERT` → `GYO_ASSERT` **照舊** | (a) 是 AGENTS §1 第 9 條本來的要求，不是和決定衝突；(b)(c) 和使用者 11-12 `v8-arch-kernel-break-hook`（一個事件一種性質、不分組態）一致，Godot 的 `ERR_FAIL`／`CRASH_COND`、Rust 的 `assert!`、Dear ImGui 也都常開 | 第 5.3 節 C3 |
| 12 | C4 規格編號 | 錯誤碼：可讀名稱**交 R2**（Kernel 給作者的介面）一起比，不排進修正批。測試名裡的條號**維持**。註解的新規則（先寫為什麼、條號只當索引）**交 harness 卡**；舊註解不集中改寫，碰到時順手改 | 方向（名字為主、代號為輔）照 Bevy、Godot、flecs；但改列舉名的成本不小：`StartupCode::` 在 `9e303c809` 有 23 檔、159 處，其中 `plans/kernel/scripts/mutations.json` 38 處（`find`／`expect`），還有 DI-KS 15 的守衛列著這些值——和「改寫註解會碰到大量突變」同一個理由，所以不單獨開批，交 R2 和其他作者介面一起定。測試名的條號是 DI 守衛欄 → 測試、突變 `guards` → 條文的鏈 | 第 5.3 節 C4；`engine/ecs/kernel/include/engine/kernel/KernelError.hpp:136-148`；`Registry.cpp:120-127`（`ToString` 才是進指紋的文字） |
| 13 | C5 守衛 | 搬遷後做守衛盤點，**併進 R5**；現在不刪任何守衛 | 原則不衝突：§3 禁的是防誤用的守衛，K2、K3 守的是寫明的 DI 條文；真正要查的是比條文寬的部分（如 C1）與放在 ctest 還是 CI 的 lint 步驟（別家都放 CI／pre-commit），要逐支對照條文 | 第 5.3 節 C5；使用者 11-22 `v8-arch-gyo2-design-review-stage` |

### 7.2 第 4 項，搬遷那次的公開 snapshot（使用者定：**A 照常發布**）

合併進 master 的那次 push 會在 **PUBLIC** repo 發布 3 個公開的 snapshot prerelease：`tools`、`object_fps_pvp`（11-14 起已經有公開的舊版）、`object_connect`（**第一次發**）。內容是 Quick 打包的產物（第 3.1 節）。發布是對外公開的動作，本卡不判、不推薦；主會話推薦 A，使用者 2026-12-17 回「照建議」＝**A**（HANDOFF `v8-arch-gyo2-1217-approve-529`）。

| 選項 | 做法 | 要做的事 |
|---|---|---|
| **A 照常發布（採用）** | 不改任何東西 | 發 3 個新的；每個 train 只保留 5 個 snapshot（`build/ci/common/release_channels.py:46` `SNAPSHOT_KEEP = 5`），`tools`、`object_fps_pvp` 現在各有 5 個，所以**同時刪掉最舊的 `tools-snapshot-20261113-a631274` 與 `object_fps_pvp-snapshot-20261113-a631274`（release 與 tag）**。發布路徑在 gyo2 的 tree 上是第一次執行（第 3.2 節），失敗時開小 PR 修 |
| B 搬遷那次不發布 | 加一個 repository variable 開關，讓 `snapshot_plan` 這一次不跑 | 在 H 的 head 之前另開一張指向 gyo2 的小 PR 改 `cross-platform.yml` 與 `tests/common/ci/test_workflow_gates.py`（不能放進搬遷 PR，否則 tree 和 gyo2 不同）；之後要不要恢復發布再另定 |

採用 A，所以不用改 workflow。正式 release（`object_fps_pvp-v1.2.0`、`tools-v2026.10.1` 等）不受 snapshot 的保留數影響。

## 8. 交給別的卡的事（經主會話）

- **harness 卡**：`container_run.py plan` 遇到 authority_scan 清單會 `KeyError: 'target'`（第 4.1 節；健檢用 `--only-file` 繞過、不改工具）；`od-win-connreset-on` 的平台寫成 `"windows"`，永遠不會跑；C4 若採建議，「註解先寫為什麼」的規則屬 AGENTS；`container_run.py:53` 的 `BASE_REF = "origin/gyo2"` 搬遷後改成 `origin/master`（第 6.2 節 7a，搬遷後第一張指向 master 的小 PR）；審查第 7 節「突變沒有在 CI 跑」屬 harness 審核的範圍。
- **突變佇列卡**：健檢 H 的三個名稱（第 4.3 節，每個 6 段）排進佇列；本機的 54 條（`darwin` 36、authority_scan 18）和 H 同一個 head 跑；存活的三類分類（Opus／high）；閘門第 3、4 條的狀態由它回報。H 的 head 等閘門第 1 條成立後由主會話告知。搬遷後、`BASE_REF` 改好之前，明給 `--base-ref origin/master`（第 6.2 節 7a）。
- **#510 那張卡**：A6 和 #510 的互動（第 5.1 節開頭）：#510 之後，純讀 `m->x` 也會取寫入連番，直接寫入偵測可能看到假的寫入。修法在 F3，這裡只是讓它知道。
- **#517、#527 的卡**：它們改到 A7～A13、A1 的檔（第 5.1 節開頭），合併後 A 表的位置以修正卡動工前的重查為準；不要求它們順手修。
- **主會話**：搬遷後 HANDOFF、記憶 `keep-own-worktree-current`、各卡 brief 的「跟上 gyo2」改成 master；閘門第 1 條（開工條件）由主會話判。

## 9. 這份宣告的檢查

- 數據都是 2026-12-17 實查：git（`origin/gyo2` `9e303c809`，之後前進到 `909cf4b49`，只改 HANDOFF 一行）、`gh`（PR、分支保護、release、run）、選取清單與成本用 `container_run.py` 的 `select` 與主 checkout 的 `build/evidence/*/summary.json` 在本機算（暫存區腳本，不改工具）。
- 審查重查：三個 Opus／high 子 agent 只讀；本卡抽查了 `Params.hpp:131`、`GenerationGate.cpp:9-15`、`Span.hpp:31-33`、`World.hpp:245-252`、`FileWatch.cpp:113-115`、`Connection.hpp:61`、`Connection.cpp:300-327`、`Replication.cpp:1030-1033`、`StateRollbackStrategy.cpp:205-210`、`Http.cpp:56-66`、`GyoBuild.cmake:3`、`GyoRuntimeDeployment.cmake:47-51`、`KernelError.hpp:142-148`、`examples/sdl_window/main.cpp:87-90`，都和子 agent 的描述一致。
- **沒有做的**：沒有建置、沒有跑測試、沒有在 Linux 主機跑任何東西；A 表的重現都是讀程式推出來的。修訂 1 的敵對檢查：一個 Opus／high 的子 agent（general-purpose、只讀），只給這份宣告與使用者原話，不給本卡的推理（`-1217-529-self-judge`）。結果 blocker 1、should 7、nit 9，本卡抽查了其中的事實（HANDOFF 的開工範圍、#526 的 fallback、DI-KS 28、`BASE_REF`、`SNAPSHOT_KEEP` 與現有 release、210 個 commit、新的 stale），都成立，全部照改：
  - B1 閘門第 1 條只看開著的 PR → 改成使用者的開工條件三項（第 4.0 節）。
  - S1 A18 已由 #526 處理、已合併 PR 的重疊沒列 → 第 5.1 節。
  - S2 A 表的分法不符自己的定義、A6 動到使用者核准的 DI-KS 28 → A 表分三層，A6 加進「動工前交使用者定」。
  - S3 突變工具寫死 `origin/gyo2` → 第 6.2 節 7a、第 8 節。
  - S4 snapshot 選項 A 漏寫會刪舊 prerelease、發布路徑第一次執行 → 第 3.2、7.2 節。
  - S5 C4 改名的成本與理由對不上、沒排進批 → 第 7.1 節第 12 項改成交 R2。
  - S6 `win32` 放進閘門是本卡自加 → 第 7.1 節第 5 項改成缺口。
  - S7 H 沒有段別與分類者、stale 沒負責人 → 第 6.1 節 H 列、第 4.0 節第 5 條。
  - nit：過時的 13 張、192 個 commit、條數是下限、存活處理兩處不一致、突變原則只列一條、retarget 不重跑 CI、#528 的落地時間、51 次的口徑。
- **5 條 stale 的修正**（2026-12-17，主會話改派本卡）：只改突變清單的 `find`（`replace` 跟著 `find` 對齊），不改程式與測試。
  - `gp-world-no-forget`：`find` 換成 `ForgetTextures();` 接 `ForgetShaders();`（中間多了 `ForgetShaders`）。
  - `p2-filter-ignored`：建 texture 的地方改成先組 `desc` 再 `Create`，`find` 跟著換到 `desc = TextureDesc{…key.filter…}`。
  - `p2-new-life-kept`、`p3-mesh-old-life-kept`：條件多了 `revision`，突變改成只拿掉 `life` 的比較、保留 `revision`，所以只打壞「新的 life」這一件。
  - `as-store-untyped-unknown-skipped`：`found` 改成 `std::optional`，`found == byId_.end()` 換成 `!found`。
  
  本機（macOS arm64，`test` preset）用 `run_mutations.py --only` 逐條跑：**5／5 killed**，`expect` 沒改、原始碼跑完已還原。修完後 `render_mutations.json`、`tests/common/asset/mutations.json` 每條的 `find` 都恰好一次。
  同重量的檢查者可能和本卡有共同盲點；計畫沒有別的重量的檢查（navigator 第〈ultracode 的 workflow 的模型〉節承認這一點）。
