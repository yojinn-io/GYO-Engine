# GYO2（`v8-arch-rebuild`）：交接

GYO2 線的入口：現況（停下時覆寫）與 2026-12-21 以後使用者的決定。2026-11-14～2026-12-21 的現況、決定、經過、下一步封存在 [handoff-2026-11-14_2026-12-21.zh-Hant.md](handoff-2026-11-14_2026-12-21.zh-Hant.md)（不再追加）；2026-11-14 以前 Kernel 研究線的記錄在 [plans/kernel/HANDOFF.md](../../plans/kernel/HANDOFF.md)。
找某個決定 id：`git grep -n -- '<id>' docs/architecture/target/v2/`（兩份都搜得到）。
合併列只寫一行：merge commit、核准頁連結、四條件的結論、規則對照（寫法見流程文件 [card-flow.zh-Hant.md](card-flow.zh-Hant.md) 第 5.3 節；開卡、合併的流程都在那份）。之後的經過寫在 dev_log 與合併列，不再寫進這份。

## 現況

（2026-12-21 主會話更新；master `6c15bfd05`）

- **方針**：harness 調整進行中（方案 #528 第 10.5 節的順序）。新功能延到 harness 之後：#518、尋路、任務白板、Boss、寶箱、解謎、場景編輯器、設定頁重整＋開發者模式、#429 門研究。12-16 列的卡在搬 master（#539）前都已合併；那時的現況在封存檔。
- **harness 已合併**：#545 hooks、#546 dead-refs、#548 push 關卡重導向、#550 resident-trim、#551 handoff-split。
- **harness 進行中**：#549 process-doc（任務卡 `local_df346455`）——跟上 master、搬列 → P7（文件段改成擋）→ 敵對式檢查 → 本機檢查 → L1 → 使用者「合併」（規則類）。之後：P4 `pr_timing` 另開 PR；mutation-cost → mutation-ledger → mutation-select。
- **記憶整理**（12-21 使用者核准）：衝突的 10 處已改；流程類併進 #549 的 card-flow；#549 合併後主會話把退役條目搬進 `memory/_archive/`、縮短索引（台帳上限 15 KB）。
- **等 #549 合併後通知**：圖書管理員（`docs/architecture/README.md` 固定節、`docs/checkup/documentation/README.md` :14、:16、:17）；風紀委員（gearbox 原則 1 的 xhigh）。
- **開著的 PR**：#549；#518、#429 延後。
- **push 關卡**：只提示、不擋（`gate.blocking=false`），等 mutation-cost 的 Linux ccache 讓冷建置 <20 min。
- **Linux 主機**：空；主會話排程。
- **合併**：常設授權四條件（`-1216-merge-when-done`，第 3 條 12-19 改「突變已分類」）；規則類每次等使用者「合併」；合併後主會話工作樹與主 checkout 都跟上 origin/master（`-1220-hook-reads-launcher-dir`）。
- **等使用者的**：目前沒有（#549 做完後請使用者說「合併」）。

## 決定（使用者）

| 代號 | 內容 |
|---|---|
| `v8-arch-gyo2-1220-handoff-split` | **HANDOFF 拆開**（2026-12-20 主會話核准宣告 `harness-handoff-split-declaration.zh-Hant.md`，方案 D1；2026-12-21 做）。舊的 `HANDOFF.md` 原樣封存成 `handoff-2026-11-14_2026-12-21.zh-Hant.md`（第一行 `<!-- spec -->`，留在熱庫，不進冷庫：10.9 決定列不進冷庫）；這份只留現況與之後的決定，「經過」「下一步」拿掉。決定 id 不改寫，用 `git grep` 找。 |
| `v8-arch-gyo2-1220-guards-expect-review` | **帶 guards 的突變：刪除算規則類，改 expect／find 交主會話核對**（2026-12-20，主會話定；收窄方案第 5 節 should 4，那條是主會話 12-20 定的，不是使用者的決定）。起因：harness 卡用 `tools/merge_step.py` 實跑 #539 之後的 5 個 PR，原本「`expect` 改了就當作放寬」讓 #541（跟著程式改 `expect`）也成了規則類；產品 PR 改程式時跟著改 `expect` 是常態，照舊寫法常設授權幾乎失效，不是使用者定常設授權的意思（使用者的原則：會降低驗證強度的才算）。**做法**：刪掉帶 `guards` 的條目或拿掉它的 `guards` → 規則類；改 `expect` 或 `find` → 列進「主會話核對清單」，不影響結束碼；主會話合併前逐條判收緊／跟著程式改寫／放寬，記在核准頁，放寬的那個 PR 改算規則類。實測：#540 規則類（刪 3 條）、#541 不是（核對 1 條）。出處：流程文件 `card-flow.zh-Hant.md` 第 5.1 節；`harness-process-doc` |
| `v8-arch-gyo2-1221-gearbox-plan-gear` | **計畫用 ultracode，不用時 high**（2026-12-21 主會話，依 12-19 方針；風紀委員核對 #550 時指出；使用者在主會話看過原文與新文字）：`agents/effort-gearbox.md`〈ギアの切り替えの原則〉第 1 項「まず ultracode か xhigh で計画し」→「まず ultracode で計画し（使わないときは high）」，和 :11「xhigh は調査が必要なときにだけ使う」一致；推翻 `harness-resident-trim-declaration.zh-Hant.md:40`「計畫本身就是調查」的判斷；隨 #549（`harness-process-doc` 宣告修訂 3）。 |
