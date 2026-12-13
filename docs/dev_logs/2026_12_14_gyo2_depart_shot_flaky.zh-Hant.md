# 2026-12-14 離場過場偶發：clock sync 在 World 不走 step 時離開同步、handshake（`v8-arch-gyo2-depart-shot-flaky`）

Owner：「任務卡」離場過場偶發（GYO2 重建主會話開出，回報主會話）。分支 `claude/mystifying-elbakyan-b19e45`，PR #517（draft，開向 `gyo2`）。宣告：[depart-shot-flaky-declaration.zh-Hant.md](../architecture/target/v2/depart-shot-flaky-declaration.zh-Hant.md)（2026-12-13 核准 A＋B，使用者「照建議」）。合併前核准頁：[depart-shot-flaky-merge-approval.zh-Hant.md](../architecture/target/v2/depart-shot-flaky-merge-approval.zh-Hant.md)。實作者 Opus 5.5／high（本卡）。

## 前提

1. 來源：批次表〈後續小事〉「L1 linux-x64 偶發：`object_fps_pvp.client.4` `[pvp-depart-shot-plays]`」（#496 卡、#503 卡各見一次）。
2. 宣告第 1、2 節：不加壓 0/120，12 份平行加壓 41/120 失敗；成敗由 TapE 時 Client 的輸入領先決定（≥9 全過、≤8 全敗，E 的按下沒到 Match）。根因 R1（生成中不走 step、`SyncClock` 照跑）與 R2（第一次同步沒有 RTT 樣本）。
3. 照 AGENTS §2.5：重現 → 失敗的測試 → 修。不改 120 幀、不加重試。

## 做了什麼

- world_time：`FixedStepSkipped(const FixedTime&)`（`pending > 0`），`AdvanceTime` 記 `NotDriven` 改用它。
- net：`SyncClock` 在 `FixedStepSkipped` 時 `synced=false`、不動 Tick，下一個有走的幀 jump（A）；`ClockSyncSettings::handshakeSamples = 3`，`Connection::RttSamples()` 取代 `HasRtt()`，樣本不足時不估計（B）。沒有估計的兩個分支（沒連線、handshake 未滿）共用一個重置。
- 測試：`tests/common/net/ClockTests.cpp` 三案；`tests/object_fps_pvp/client/ClientTests.cpp` 一案（延遲 8、`HeldJobs` 把生成拖到 RTT 量到之後）。突變：`net_mutations.json` 加 `nt-clock-sync-while-not-driven`、`nt-clock-no-handshake`，`nt-clock-no-jump` 的 find 跟著改；`world_time_mutations.json` 兩條的 find 跟著改。
- 文件：宣告第 6 節（偏離與審查處置）、`world-time.zh-Hant.md` 第 2 節函式表加 `FixedStepSkipped` 與讀者。

## 設計審查

設計審查（Opus／high）與純淨 Code Review（Opus／high，Fable 暫停中）各一次，範圍 `95a3d1daa..88219fabc`；處置在宣告第 6 節。採用後的程式是第二個 commit。

## 驗證

（下面的數字是最終程式）

證據都在主 checkout `build/evidence/v8-arch-gyo2-depart-shot-flaky/`（修正前的在根目錄，第一版修正 `88219fabc` 的在 `after/`，審查處置後的最終程式在 `after2/`）。

- 修正前（宣告第 1 節）：不加壓 0/120；12 份平行加壓 41/120 失敗。
- 新測試修正前都失敗：net 三案（第一次同步時 rtt=0、remote 差 8；停 6 幀後恢復誤差 5.44 沒 jump；生成中 jump 5 次）；client 案拿掉 `SyncClock` 的檢查時 3/3 失敗（E 的按下 0 次到 Match）。
- 最終程式（`after2/`）：
  - `gyo_net_tests --test-case="clock:*"` 5/5、`gyo_world_time_tests` 52/52、client 新案通過。
  - 目標案 `[pvp-depart-shot-plays]` 12 份平行 ×10：**0/120 失敗**（負載 135～258，`loaded-12x10.txt`、`load-at-start.txt`）。每次都確認跑了 1 個案。
  - 目標案順序 100 次：**0/100 失敗**。負載 70～243（`unloaded-load.txt`）：2026-12-14 約 01:11 起機器上有使用者開的單人模式 Client（全螢幕、Metal）與其他卡的建置在跑，嚴格說不是不加壓（`machine-note.txt`）。
  - 第一版修正（`after/`）：12 份平行 0/120、順序 0/100、client 新案加壓 12×3 0/36。
- 統計：修正前加壓失敗率 34 %，若沒有修好，120 次全過的機率是 0.66^120 ≈ 2×10⁻²²。
- 還沒跑（使用者讓電腦休眠，主會話指示醒來再跑）：ctest（`net`、`world_time`、`world_timeline`、`object_fps_pvp`）、D184 突變（net 10 條：`nt-resend-no-rtt`、`nt-clock-*` 9 條；world_time 9 條：find 含 `FixedStepSkipped` 或 `pending` 的）。
- L1：見 PR。

## 後續

見合併前核准頁第 4 節。
