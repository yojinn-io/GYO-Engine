<!-- batch: 2026_12_19_gyo2_mutation_volume_research -->
# 2026-12-19 突變量過大的研究（`v8-arch-gyo2-mutation-volume`）

Owner：架構（GYO2 主會話開的研究卡，和「任務卡」harness 調整 #528 一起做）。分支 `claude/gyo2-mutation-volume-research-c83726`（開向 `gyo2`，只改文件）。模型／檔位：本卡 Opus 5.5／high；讀外部文件的四個 web-fetch 子 agent 用 Opus／medium。

## 為什麼

使用者 2026-12-19：「這樣跑也不是辦法呀，量太恐怖了」「開張研究卡去處理這個突變過多的問題，也聯合harness卡做，這個也是我們修改harness的方向」。起因是健檢 H：game 1204 條約跑了 4.5 h，kernel＋其餘 4876 條外推還要約 18 h。

## 做了什麼

- 報告：[mutation-volume-research.zh-Hant.md](../architecture/target/v2/mutation-volume-research.zh-Hant.md)。
- 外部資料（讀公開文件，沒有 clone）：PIT history、StrykerJS incremental（`incremental-differ.ts`）、Stryker.NET since／baseline、Mull、Dextool、Google 的 TSE 2021 與 ICSE 2021 兩篇論文。
- 本機小量量測，在本卡的 worktree 進行：
  - `cmake --preset test` 一次，只建 `gyo_kernel_tests` 與 `gyo_object_fps_pvp_world_tests` 兩個 target。
  - 拆量 8 條突變（kernel 5、game 3），把編譯、連結、測試、還原後的建置分開計時。
  - 結果：建置佔 90%～99%。header 突變要重編 31 個 object。
- 從現有的 Linux log 算出換檔重編的成本：game 換檔 808 次，用了 15.1／21.5 segment-h。
- 用 git 試算台帳的失效數（三種 key，四個時間窗）。
- 清單分析：完全相同 26 組；同一段 `find` 有 430 組（共 950 條）。
- 腳本與原始輸出：主 checkout `build/evidence/v8-arch-gyo2-mutation-volume/`。
- 和 harness 卡對齊：harness 卡同意把台帳另開一批，放在 mutation-select 之後，並請本卡定下 `killed_by` 的格式（報告 2.5 節）。
- 雙方有一個事實不同：H3 第 3 種能不能選到 `pvp-stage-info-not-said`。我們的結論是能，但屬巧合，兩邊的看法都記在報告裡。
- 中途回報主會話：kernel-rest 要不要提前停。報告找不到「可以不跑」的依據。

## 沒做的

- 沒改工具、規則檔，也沒動 #528 的檔案。
- 沒碰 Linux 主機。
- 沒裝 ccache，所以 ccache 的效果沒有實測。
- header 突變在 Linux 上的拆量、段的記憶體峰值、主機的 storage driver，都還沒驗證。
