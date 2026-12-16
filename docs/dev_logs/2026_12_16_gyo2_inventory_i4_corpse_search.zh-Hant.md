# 2026-12-16 翻找認屍體（`v8-arch-gyo2-inventory-i4-corpse-search`）

Owner：「任務卡」翻找認屍體（GYO2 主會話開的卡）。分支 `claude/intelligent-bun-6820e6`（開向 `gyo2`，draft PR #504）。作者 Opus 5.5／high。宣告：[inventory-i4-corpse-search-declaration](../architecture/target/v2/inventory-i4-corpse-search-declaration.zh-Hant.md)（修訂 3）。

## 前提

- 範圍：批次表〈後續小事〉「I4-death 交出去的三件」的 (1)：翻找認得屍體、屍體有 `Interactable` 與碰撞盒（規則的 `interaction.reach`）、提示「調べている」（`prompt.searching`）。
- 下段：wire、protocol hash、屍體的複製形狀都不變。
- 先後：#483 → #503 → 本卡（HANDOFF `v8-arch-gyo2-1212-503-q2-a`）；I4-ui #474 先、本卡後（`-1213-approve-504-start`）。

## 使用者的決定

- **動工前核准**（主會話轉，HANDOFF `v8-arch-gyo2-1213-approve-504-start`）：原話「照建議」。對象＝宣告修訂 2（`53d9890bc`）。Q1＝A：等 Kernel SystemParam 卡（#506，12-13 合併）；和 #474 的先後：#474 先，最後合的一方解衝突；B0 在 #503 合併後開始。
- **開工通知**（主會話，HANDOFF `v8-arch-gyo2-1216-merge-503-502-515`）：#503 已合併（`127f1c2d6`）；同時合了 #502、#515，merge 後先跑建置與相關測試。

## B0：跟上 gyo2、縮 `pvp-character-not-shown` 的 `cases`

- merge `origin/gyo2`（`697ab943e`）→ `acf9c795d`，沒有衝突。
- 基準（只有 merge，本卡的程式還沒放進來）：`cmake --preset test` 全建置通過；`ctest -L "cpu|shader" -j6` 334 個中 332 個通過。`gyo_os_tests`、`os.wake_fallback` 在 -j6 下 60 秒逾時，單獨重跑兩個都通過（0.84 s 起）；Intel Mac 本機負載，和本卡無關。證據：`build/evidence/v8-arch-gyo2-inventory-i4-corpse-search/b0-ctest.log`、`b0-ctest-os-rerun.log`。
- 〈後續小事〉第 166 行：`pvp-character-not-shown` 的 `cases` 從 `client:*` 縮成 `client: it connects*`（殺它的 `ClientTests.cpp:561`，名字以這段開頭的只有這一案）。第一次寫成整個案名，doctest 的 `-tc` 把逗號當分隔，執行器回 `no_case`；改成不含逗號的前綴。基準上 killed，執行器全程 334.6 s（含突變前後兩次重建）。證據：`b0-mutation-character-not-shown.log`。
