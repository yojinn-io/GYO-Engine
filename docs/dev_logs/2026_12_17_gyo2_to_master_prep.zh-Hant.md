<!-- batch: 2026_12_17_gyo2_to_master_prep -->
# 2026-12-17 gyo2 搬 master 的準備（`v8-arch-gyo2-to-master`）

Owner：架構（GYO2 主會話開的「任務卡」gyo2 搬 master 準備）。分支 `claude/gyo2-master-prep-a3dc29`（開向 `gyo2`，draft PR）。模型／檔位：本卡 Opus 5.5／high。

## 為什麼

使用者 2026-12-16 定這週只收尾、之後把 gyo2 搬到 master（HANDOFF `v8-arch-gyo2-1216-week-close-out`）；12-17 把它拆成兩張卡，本卡做搬遷的準備與純程式碼審查的處理（`-1217-review-inputs`），健檢照新的突變原則（`-1217-mutation-principle`）。12-17 使用者另說：「現在先做準備工作，等其他功能完成了再啟動遷移」。

## 做了什麼

- 宣告：[gyo2-to-master-declaration.zh-Hant.md](../architecture/target/v2/gyo2-to-master-declaration.zh-Hant.md)。
- git 與 GitHub 實查：merge-base `08566260b`；master 之後 5 個 docs commit，gyo2 4721 個；`git merge-tree` 無衝突，合併結果和 gyo2 只差 master 那 4 個 docs 檔；13 張開著的 PR 全指 gyo2；master 有保護（`CI gate`、禁 force push），gyo2 沒有；repo 是 PUBLIC，master 的 push 會發公開的 snapshot prerelease。
- 健檢範圍：`container_run.py` 的 `select` 在本機算（暫存區腳本，沒改工具）——凍結以來每份清單都是新加或改過，「改動檔案聯集」＝全部 87 份 5735 條。成本用主 checkout 51 次有效的 Linux `summary.json`（8906 個單條秒數）推估 66.6～83.2 段·小時，6 段牆鐘 11～14 h。
- 審查重查：三個 Opus／high 子 agent（ECS 與 core；net、rollback、render、UI、plugins；遊戲端、建置、測試）只讀對 `9e303c809` 重查；一個 Opus／high 子 agent 查 C 五條的別家做法（Bevy、flecs、Godot、Unity Entities、Dear ImGui 的原始碼）。本卡抽查 14 處證據，都一致。結論：審查列的缺陷沒有一條被 12-14 之後的 commit 修掉；A 27 條、B 歸成 5 張研究卡、C 5 條逐條附原決定出處與建議。

## 發現的工具問題（交 harness 卡）

- `container_run.py plan --scope changed-files` 在這個範圍丟 `KeyError: 'target'`：authority_scan 的清單沒有 `target` 也沒有 `command`。繞法：`--only-file`。
- `os-subsystem` 的突變 `od-win-connreset-on` 平台寫成 `"windows"`，runner 用 `sys.platform` 前綴比，永遠不會跑。

## 沒做的

沒有建置、沒有跑測試、沒有在 Linux 主機跑；A 表的重現是讀程式推的。搬遷、健檢、修正、研究都等使用者核准宣告後才排。

## 修訂 1（同日）：13 項自判＋敵對檢查

使用者「#529 選A」（HANDOFF `-1217-529-self-judge`）：第 7 節 13 項由本卡自判，交敵對檢查，整份交使用者；公開 snapshot 仍由使用者定（7.2）。同日 `-1217-mutation-decoupled` 加搬遷前的閘門（第 4.0 節）：開工條件、H 跑完、佇列清空、存活三類分好、沒有 stale。

敵對檢查：Opus／high 子 agent（general-purpose、只讀），只給宣告與使用者原話。blocker 1、should 7、nit 9；本卡抽查事實都成立，全部照改。主要的改動：閘門第 1 條改成使用者的開工條件三項（原本只看開著的 PR）；A18 已由 #526 處理；A 表分三層（確定／動到既有規格／候選），A6 動到使用者 11-23 核准的 DI-KS 28，加進動工前交使用者定；突變工具 `container_run.py:53` 寫死 `origin/gyo2`，搬遷後第一張小 PR 改（harness 卡）；snapshot 選項 A 會照保留數刪 2 個舊 prerelease；`win32` 65 條改成缺口、不擋；C4 錯誤碼改名交 R2。

## 5 條 stale 的修正與分工對齊（同日）

主會話把閘門第 5 條的 5 條 stale 改派本卡：render 4 條（`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`）、`as-store-untyped-unknown-skipped`。只改清單的 `find`（`replace` 跟著對齊），本機 macOS arm64 `test` preset 用 `run_mutations.py --only` 逐條跑，5／5 killed。宣告同時照主會話對齊分工：本機 54 條（`darwin` 36、authority_scan 18）由突變佇列卡和 H 同一個 head 跑；H 照 6 段（每段 2 CPU／4 GiB）排。

## 核准（同日）

使用者 2026-12-17 核准整份宣告（HANDOFF `v8-arch-gyo2-1217-approve-529`，原話「核准」）；7.2 公開 snapshot 原話「照建議」＝A 照常發布（主會話推薦 A）。宣告狀態改成已核准、7.2 寫成 A、搬遷步驟 5 補上發布後的確認。搬遷與健檢 H 都還沒開始：等主會話判閘門第 1 條（開工條件）成立後，和突變佇列卡一起定 H 的 head。

## Module 級審核的標準與規範（2026-12-18）

使用者在本卡直接交代：「搬到master後，做一個模塊級別的機制和設計審核，當然要以 Game Engine 為標準。目標是找到哪些膠水設計，以及硬編碼的地方、魔術數，特定的場景做的結構機制。你先做一套標準、和規範。我們商討之後在用這些標準和規範看看現在的GYO的設計。」

寫了 `docs/architecture/target/v2/module-audit-standard.zh-Hant.md`：從 Bevy、Godot、Unity Netcode、flecs、avian 的原始碼歸納五個做法 R1～R5（附檔名與行號），定四類問題的定義、信號、不算的情況，以及步驟、發現的格式、嚴重度。批次表〈每批的設計審查〉的 6 項沿用，不重新定義。

商討：使用者修正 D 類（為特定場景的結構，在遊戲層沒問題，在 Engine 是風險信號；場景指遊戲的功能 case，不是 ECS 那種遊戲通用的 case），我用例子表複述，使用者回「理解正確」；第 8 節 Q1～Q8 使用者回「照建議」。「預設帶的 Module 讓不用它的遊戲付成本」沒有給建議，本卡判這次不查。

只寫文件，沒有審 GYO 的程式、沒有建置或測試。審核在搬 master 後開始，先試審 `world_time`、`ui`＋`world_ui`、`net`。

## 全體構成圖與試審第一版（2026-12-18）

使用者：「先出一版，我會去看的。而且我們會圍繞這些設計進行套路。可以的話，給出一個整體架構圖（日文）。」照標準 Q6 先試審三個 Module（不等搬 master，主會話已知並在〈後續小事〉註記）。

- 全體構成圖 `diagrams/engine-module-map.ja.svg`：由 `config/modules.csv`、`config/plugins.csv` 生成（生成腳本放在主 checkout 的 `build/evidence/v8-arch-gyo2-module-audit-pilot/gen_map.py`）。這張圖的 commit `890b5885a` 晚於 #533 的合併 3 分鐘，所以沒有隨 #533 進 gyo2；主會話決定和試審總結放進同一張 PR。
- 試審：3 個 Opus／high 子 agent（general-purpose、只讀），各審一個 Module，報告放在 `build/evidence/v8-arch-gyo2-module-audit-pilot/`。本卡每份抽查 3～5 項事實，都成立；net 的 `if (rolling…)` 分支數，報告寫 24，本卡數到 20。總結寫在 `module-audit-pilot.zh-Hant.md`：發現 32 項（機制級 3），D 類 0；要使用者決定的 U1～U7；標準的校正 S1～S13。
- 沒有建置，也沒有跑測試；`mtu` 超過 2048 會丟包（MA-net-1）是讀程式推出來的，未實測。

## 健檢 H 前的 stale 預查（2026-12-19）

主會話通知 #527 合併（`2528e3ff5`），H 的 head 定為 `58d772a68`。本卡照宣告第 4.0 節第 5 條，在 head 上用 git 物件預查全部 93 份清單、6098 條的 `find`，比對方式和 runner 的 `find_replace.mutate` 相同；只讀 git 物件，沒有建置。

- 新出現 2 條 stale：`orchestration_mutations.json` 的 `or-skeleton-after-units`、`wg-skeleton-off-unregistered`。#527 的 `e04c572d8` 在 `Product.cpp` 的 `own0` 加了 `WorldSwap` 的登記，兩條的 `find` 都跨過這一處。修法：在 `find` 與 `replace` 兩邊都補上這一行，突變要驗的東西不變。本機 `run_mutations.py --only` 跑過，結果 2/2 killed。
- authority_scan 18 條的 `file` 是相對於自己目錄的路徑，換算之後全部只出現一次。
- 處理（主會話定 A′）：突變佇列卡在收到通知之前，已經在 `58d772a68` 開跑 `gyo2-health-game`，讓它照舊跑完；kernel 和 rest 等這張 PR 合併後，在新的 tip 跑。兩個 head 只差這份清單，game 的清單和它打的程式碼逐位元相同。
