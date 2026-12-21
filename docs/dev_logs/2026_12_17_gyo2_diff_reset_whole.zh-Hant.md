<!-- batch: 2026_12_17_gyo2_diff_reset_whole -->
# 2026-12-17 差分 DiffReset 之後伺服器不送整份的修正（`v8-arch-gyo2-diff-reset-whole`）

Owner：任務卡「差分 DiffReset 修正」（GYO2 主會話開）。分支 `claude/gyo2-diff-reset-whole`（開向 `gyo2`）。作者 Opus 5.5／high。宣告：[diff-reset-whole-declaration.zh-Hant.md](../architecture/target/v2/diff-reset-whole-declaration.zh-Hant.md)。證據：主 checkout `build/evidence/v8-arch-gyo2-diff-reset-whole/`（先讀 `README.txt`）。

## 前提

1. 動工前核准：使用者 2026-12-17「A2，核准 DI-7」（HANDOFF `v8-arch-gyo2-1217-diff-reset-q1-a2`）。動工等 #530（net 通道）合進 gyo2；主會話 2026-12-17 通知可以動工（#530 的 merge `e9f223ef1`）。
2. 基礎：`origin/gyo2` `8203c3c1d`（fast-forward，不 rebase）。
3. 估時 4.5 h，停止門檻 7 h。
4. 算力：Mac（Intel，`core` preset 跑 net，`test` preset 跑 object_fps_pvp）；L1 三平台由 CI 跑。沒有用 Linux 主機。
5. 突變照 `v8-arch-gyo2-1217-mutation-decoupled`：只跑本批新加、改過的；交突變佇列卡，合併不等結果。

## 研究與重現（動工前）

- 通道卡留下 C8（Client→伺服器延遲＋亂序，`bToA = {0, 0, 5000, 4, 0}`），在 #499 的差分路徑上失敗：Client 不收斂、`ClientAsked 0`。
- 暫時的 PROBE 輸出（不進 repo，`probe-instrumentation-plus-fixA1.diff`）看到的時間線：同一次 `ReadClient` 先讀到 `DiffReset`（`confirmedStamp` 981 → 0），再讀到 part 36、37、38 的確認（這三則帶的是 Trail 的操作，伺服器在知道 reset 之前送的），`confirmedStamp` 被推到 1065；Trail 的戳記 967，之後 `changedMask` 恆為 0，整份永遠不送。`askedWhole` 只用來選原因（`before-fix-probe-trace.txt`）。
- 雙向固定延遲 2 步、不亂序時修正前也通過（`fixed-latency-before-fix.txt`）：要 `DiffReset` 和它之前的確認在同一次讀取裡一起到才會出現。
- 對照：bevy_replicon（`d80c849`）與 lightyear（`736e1695`）都沒有「Client 要整份」的請求，`DiffReset` 是 GYO 的偏離（同步差分宣告修訂 1 S3）。詳見宣告第 3 節。
- 修法候選 A1、A2、B、C、D，使用者選 A2（宣告第 4 節）。

## 實作

1. merge 之後套上通道卡的 `c8-test.patch`，修正前先跑：C8 失敗（不收斂、`ClientAsked 0 == 1` 不成立），形式和根因相同（`c8-before-fix.txt`）。commit `093385bcb`（C8＋RC-NT27 先寫成缺陷＋宣告進 repo）。
2. A2（`4759e22cd`）：
   - `ReplicateOut` 的候選迴圈：diff 型 wire 的 `askedWhole` 位元直接算成有改動（`asked || 戳記 > confirmedStamp`）。
   - `ReadClient` 的 `DiffReset`：拿掉 `confirmedStamp = 0`。請求只由 `askedWhole` 表達，Client 確認帶整份的那一則時清掉（既有）。
   - 註解改寫：`DiffReset` 只讓那個值整份再送，實體的確認點不動。
3. 文件：net 頁第 8 節「斷層」改寫、DI-4 補末句、DI-7 新增、RC-NT19 補說、RC-NT27 改成已修正；`net-sync-diff-declaration.zh-Hant.md` 只在更新列加一句（內文不改）。
4. 突變（`net_mutations.json`）：新增 `sd-asked-not-candidate`、`sd-reset-not-asked`；加回 C8 的 `nch-diffreset-own-channel`（通道卡移出的）；`sd-reset-keeps-confirmed` 的 find 已不存在，退役（description 記上）。不加：確認時清 `askedWhole` 的那行（推論等價，宣告第 7 節）。

## 驗證

- net（`core`，`gyo_net_tests`）：C8 修正後通過（`c8-after-fix.txt`）；全部 247/247、178,287 assertions（`net-all-after-fix.txt`）。
- 動工前在 `6ec212a9a` 上手動試過兩個新突變：都被 T20 與 C8 probe 殺掉。
- object_fps_pvp（`test` preset，`ctest -R object_fps_pvp -L cpu`）：11/11（`game-ctest-r2.txt`）。第一次跑（`game-ctest.txt`，也是 11/11）建置期間我暫時改過 `Replication.cpp`（下面的 seed 實測、換順序的突變），所以還原後重建再跑一次；`game-build-r2.txt` 有重編 `Replication.cpp`，以 r2 為準。

## 審查與修正（`fc2f50245`）

- 設計審查（Opus／high，唯讀 general-purpose）與純淨 Code Review（`pure-code-reviewer`，Fable 5.2／high；net 機制層，照 12-16 的判準）：兩邊都 blocker 0。處理見合併前核准頁第 4 節，要開卡的在第 5 節。
- **C8 依賴 seed**（純淨 1、2，設計 S1）：舊 C8 換 40 個 seed 實測（`c8-seed-sweep-before-fix.txt`、`c8-seed-sweep-after-fix.txt`）：修正後全部收斂，`ClientAsked` 1～4；修正前只有 16 個不收斂。兩點都成立。
  - 改法：`MemoryLink::SetOutgoingImpairment` 逐幀改 Client→伺服器的固定延遲（請求那一幀之前 4 步，之後每幀少一步），請求和它之後的 3 幀確認同一步到。前提用 `[nch-c8-burst]` 判（伺服器讀到請求的那一幀讀了 4 則確認）。`ClientAsked == 1` 改 `>= 1`（確認之前每 tick 送整份是 DI-7 的語意）。
  - 新 C8：修正前失敗（不收斂、`ClientAsked 0`），修正後通過。宣告寫 C8 判定不改，這是偏差 D-1，交使用者定。
- **DI-7 依賴 Client 的寫入順序**（設計 S2）：Client 同一幀先寫確認、再寫 `DiffReset`（`Replication.cpp` `ApplyReplication` 末段）。反過來時，同一幀晚到的舊整份的確認在請求之後被讀到，建游標、清請求，Client 卻沒有基準。
  - 先試「tick 48 整份＋tick 49 被拒的操作同一幀到」：不成立，tick 49 也送整份（整份確認前伺服器不送操作）。改成 tick 48 的整份延 8 步、和 tick 56（有 Set）的操作同一幀到：C8b。
  - 突變 `sd-reset-before-confirm`（把 `DiffReset` 區塊搬到確認之前）：本機實測只有 C8b 殺得掉，C8、T20 都通過。
- 文件：DI-7 補結束條件、「整份遺失也會再送」、前提；DI-4 末句與 RC-NT19 的「一次來回」改成「沒有遺失時一次來回」；RC-NT27 補整份遺失的觸發條件。
- net 全部 248/248、178,633 assertions（`net-all-after-review.txt`）。

## 停在

- 時間：約 3.5 h（估 4.5 h，門檻 7 h）。
- 待：L1 三平台；使用者定核准頁第 1、2 節；突變 4 條交突變佇列卡。
