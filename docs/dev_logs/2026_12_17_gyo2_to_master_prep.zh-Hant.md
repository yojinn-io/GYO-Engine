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
