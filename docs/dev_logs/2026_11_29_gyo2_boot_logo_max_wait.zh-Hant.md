<!-- batch: 2026_11_29_gyo2_boot_logo_max_wait -->
# 2026-11-29 啟動 Logo 最長等 30 秒（`v8-arch-gyo2-boot-logo-max-wait`）

Owner：「任務卡」啟動 Logo（由 GYO2 重建主會話開出）。分支 `claude/gyo2-boot-logo-max-wait`（開向 `gyo2`）。作者 Opus 5.5／high。前一批：[2026_11_28_gyo2_boot_logo](2026_11_28_gyo2_boot_logo.zh-Hant.md)（#383，已合進 `gyo2`）。

## 前提（使用者的決定，已轉主會話）

- #383 的回報寫「某個 World 失敗後一直 Hold、兩個 World 互相等對方，都會讓 Logo 一直不收起……碰到時再加『最長等多久』」。使用者：「現在就加上。最長30秒，其實World失敗了正常就直接退出了，根本就不會hold。」

## 做了什麼

- `kLongestWaitSeconds = 30.0`（`BootLogoModule.hpp`，和 `kFadeSeconds` 一樣是常數，不加選項欄位）。
- `BootLogoState::Advance`：最短時間沒到，或有 World 還在靠自己生成**而且**還沒等滿 30 秒，就保持不透明。等滿就淡出、淡完放開閘門。
- 還在載入的 World 自己繼續生成（它的 `AfterGenerating` 照樣等它讀完）；放開的只是閘門，其他 World 不再被擋。作者的最短時間比 30 秒長時，照最短時間。
- Module 頁：§2 時間、BL-3、§6 Replacement Criteria。「World 失敗一直 Hold」那條拿掉（使用者：失敗就退出）；跨 World 互等改成「最多等 30 秒」，需要時再讓作者指定等哪些 World；另加「載入正常就要超過 30 秒時改成可調」。

## 檢驗（macOS x64，本機）

- `boot_logo.module`：新增「it waits at most 30 s for a World that is still loading; that World still loads on its own after」（`[bl-longest-wait]`、`[bl-longest-wait-still-loading]`、`[bl-longest-wait-loaded]`），全部 13 案通過。
- 突變（D184：find 在改動範圍的與新的）：`boot_logo_mutations.json` 全部 24/24 killed。新增 `bl-longest-wait-none`（不設上限）、`bl-longest-wait-short`（20 秒）；`bl-loading-ignored` 的 find 跟著改。第一次 `bl-minimum-ignored` stale（它的 find 是被改的那一行），改 find 後重跑 killed。
- 全量 `ctest -L "cpu|gpu"`：282/282 通過。
- L1（手動 dispatch，`8046815f`，run 46230069241）：`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64` 都 success。
- Object_PvP 開給使用者看（這台 Mac，`8046815f`，`--verbose` 的日誌；使用者還沒給看法）：視窗 822 ms 打開就是 Logo，資料在 Logo 下面讀了 544 ms，之後進主菜單；使用者從主菜單結束。
