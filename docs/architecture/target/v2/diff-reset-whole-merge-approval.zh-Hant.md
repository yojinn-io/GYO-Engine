<!-- batch: old-architecture-target-v2 -->
# 合併前核准：差分 DiffReset 之後伺服器不送整份的修正（`v8-arch-gyo2-diff-reset-whole`）

更新：2026-12-17。**狀態：已合併（PR #531，merge `df59449c1`，使用者「照建議核准」〔第 1、2 節〕，`-1217-merge-531`）。** L1 run 50056386714（`4be271cde`）三平台與 CI gate 綠；突變佇列卡 `drw-531`（`ec40c1020`）VALID 4/4 killed（主 checkout `build/evidence/drw-531/summary.txt`）。

宣告：[diff-reset-whole-declaration.zh-Hant.md](diff-reset-whole-declaration.zh-Hant.md)（使用者 2026-12-17「A2，核准 DI-7」，HANDOFF `v8-arch-gyo2-1217-diff-reset-q1-a2`）。dev_log：[2026_12_17_gyo2_diff_reset_whole.zh-Hant.md](../../../dev_logs/2026_12_17_gyo2_diff_reset_whole.zh-Hant.md)。PR：yojinn-io/GYO-Engine#531（base `gyo2`）。

要你定的兩件：

1. **第 1 節**：條文的最終文字（DI-7 比宣告的草稿多了兩句）。
2. **第 2 節**：和宣告的偏差（C8 的判定改了，宣告寫「不改」）。

---

## 1. 條文的最終文字（`net.zh-Hant.md`）

- 第 8 節〈元件內差分〉「斷層」：伺服器拿掉游標、記「Client 要求」（`askedWhole`）；在 Client 確認帶整份的那一則之前，這個 wire 每 tick 都是候選、送整份，不看實體的確認點，實體的其他元件不跟著重送（DI-7）；實體的確認點不動。
- **DI-7**（新增）：「Client 要求整份的（實體, wire），在伺服器收到帶它整份的那一則的確認之前（或結構帶整份、實體藏起或結束、Resync 換掉帳本之前），每個 tick 都是候選，不看實體的確認點。所以 `DiffReset` 的修復和『它之前送出的 part 的確認何時到』無關，整份遺失也會再送。前提：Client 同一幀先寫確認、再寫 `DiffReset`，走同一條有序通道（NT-12 (6)）；反過來時，同一幀晚到的舊整份的確認會在請求之後被讀到，把 Client 已丟掉的值當成游標、清掉請求（C8b、突變 `sd-reset-before-confirm`）。」
  - 比宣告的草稿多：括號裡的其他結束條件、「整份遺失也會再送」（設計審查 N1、S3），以及「前提」一句（設計審查 S2）。
- DI-4 本文不動，末句補「萬一出現，`DiffReset` 修好：整份被確認之前一直送，沒有遺失時一次來回（DI-7）」。
- RC-NT19：「一次來回修好」改成「修好，沒有遺失時一次來回（DI-7；修正前和它之前的確認一起到時修不好，RC-NT27）」。
- **RC-NT27**（新增，已修正）：原本的缺陷、觸發條件（Client→伺服器的抖動或重送讓請求與之前的確認一起到；伺服器→Client 遺失那份整份），修正（A2），C8、C8b。
- `net-sync-diff-declaration.zh-Hant.md`：只在更新列加一句（4.7 的「歸 0」由本卡修正），內文不改。

---

## 2. 和宣告的偏差

| # | 宣告 | 實作 | 理由 |
|---|---|---|---|
| D-1 | 第 6 節：C8 的判定不改（`ClientAsked == 1`，`bToA = {0, 0, 5000, 4, 0}`、seed `0x5EED0C08`） | 鏈路改成決定性的：Client→伺服器先固定延 4 步，請求那一幀之後每幀少延一步，請求和它之後的確認同一步到；加前提的判定 `[nch-c8-burst]`（同一幀讀到請求與 4 則確認）；`ClientAsked == 1` 改 `>= 1` | 純淨 Code Review 1、2 與設計審查 S1：A2 的語意是「確認之前每 tick 送整份」，確認被延遲時多送是正當的。實測舊 C8（`c8-seed-sweep-*.txt`）：40 個 seed，修正後 `ClientAsked` 是 1～4、全部收斂；修正前只有 16 個失敗。也就是說，舊 C8 守不守得住這個缺陷要看 seed，而且 `== 1` 換 seed 就會無故變紅。新 C8 修正前失敗（不收斂、`ClientAsked 0`）、修正後通過。C8 是本 PR 新加的（通道卡留下的 patch），gyo2 上沒有，不算改既有測試的判定 |
| D-2 | 第 7 節：突變三條（新增兩條、加回一條） | 多一條 `sd-reset-before-confirm`（Client 把 `DiffReset` 寫在確認之前）與它的案例 C8b | 設計審查 S2：DI-7 靠 Client 的寫入順序成立，原本沒有測試守。本機實測：這條突變只有 C8b 殺得掉（C8、T20 都通過） |

---

## 3. 判定的變更

既有測試（gyo2 上已有的）判定都沒有改。T20 不動。C8 見 D-1。

---

## 4. 審查與驗證

- **設計審查**（Opus／high，唯讀 general-purpose）：blocker 0、should 4、nit 4。
  - S1（C8 依賴 seed）→ D-1。S2（DI-7 依賴 Client 的寫入順序）→ D-2，DI-7 補前提。S3（整份遺失的觸發條件）→ RC-NT27、DI-7 補句；「整份遺失後再送」的專門測試沒有加：能分出差別的突變要加程式（送出時就清 `askedWhole`），照突變清單的慣例不立。S4（dev_log）→ 補上。
  - N1、N2 → 文字補上。N3（`DiffReset` 不檢查 wire 是否 diff 型）→ 第 5 節 F-2。N4（C8 的名字）→ C8b 加上後名副其實，不改名。
  - 照委託逐項確認：整份遺失、頻寬延後、結構路徑、藏起、despawn、第二次 `DiffReset`、新世代、K3 都正確；拿掉歸 0 沒有失去契約要求的東西；確認時清 `askedWhole` 那行的等價論證成立。
- **純淨 Code Review**（`pure-code-reviewer`，Fable 5.2／high；net 機制層的缺陷修正，照 12-16 的判準用 Fable）：blocker 0。
  - 1、2 → D-1；6（位置式初始化）→ 新寫的 C8、C8b 用指定初始化。
  - 3、4、5、7、8 → 第 5 節。
- **本機**（Mac Intel）：
  - `core` preset `gyo_net_tests`：修正前 C8 失敗（`c8-before-fix.txt`）；修正後 247/247（`net-all-after-fix.txt`）；審查修正後 248/248、178,633 assertions（`net-all-after-review.txt`）。
  - object_fps_pvp（`test` preset，cpu 標籤）：11/11（`game-ctest-r2.txt`，用 `fc2f50245` 的原始碼重建後）。
  - 手動突變：`sd-reset-before-confirm` 只被 C8b 殺。其他新突變的執行交突變佇列卡。
- **L1**：（待填）
- **突變**：照 `v8-arch-gyo2-1217-mutation-decoupled` 交突變佇列卡：`sd-asked-not-candidate`、`sd-reset-not-asked`、`sd-reset-before-confirm`、`nch-diffreset-own-channel`（4 條，net 這一層）。`sd-reset-keeps-confirmed` 退役（find 已不存在）。
- **合併條件**（常設授權 `-1216-merge-when-done`，第 (3) 條照 `-1217-mutation-decoupled`）：
  1. 核准頁沒有待決：第 1、2 節待使用者定。
  2. L1 三平台綠：（待填）
  3. 突變已交給突變佇列卡（2026-12-17，4 條，head `ec40c1020`）。
  4. merge-tree 乾淨：`git merge-tree --write-tree HEAD origin/gyo2`（`ec40c1020` 對 `5f8e6a8af`）沒有衝突。

---

## 5. 待開卡清單（批次表〈後續的觸發與開卡〉第 1 項）

| # | 內容 | 出處 | 觸發條件（搜得到的形式） |
|---|---|---|---|
| F-1 | 帳本裡「Client 有這個 Diffable 值的哪一版」由三處表示（實體的 `confirmedStamp`、每 wire 的 `cursors`、`askedWhole`），「位元設了就沒有游標」由三處手動維持。可收成每 wire 一個三態（沒有／要求中／在索引 N），候選與原因都從它推 | 純淨 Code Review 3 | 下一次改 `engine/modules/net/include/engine/net/Replication.hpp` 的 `LedgerEntity` 或 `DiffCursor` |
| F-2 | `ReadClient` 讀 `DiffReset` 時不檢查 wire 是不是 diff 型，非 diff 型的 wire 會留一個死的 `askedWhole` 位元（候選迴圈的 `entry->diff &&` 讓它不起作用）。在邊界讀不到 registry，要傳 diff 型的 wire 遮罩進去 | 純淨 Code Review 4、設計審查 N3 | 下一次改 `ReadClient` 的參數，或 `DiffReset` 的 wire 格式 |
| F-3 | C8、C8b、T20 的「暖機、拒絕一次、跑完收斂」重複，可抽成以鏈路設定為參數的 helper；`MemoryLinkImpairment` 的位置式初始化（`Impaired()` 等）改指定初始化 | 純淨 Code Review 5、6 | 下一次在 `DiffReplicationTests.cpp` 加 `DiffReset` 相關案例 |
| F-4 | 「`DiffReset` 之後實體的其他元件不再重送」沒有直接的判定（測試的實體只有 Trail） | 純淨 Code Review 7 | 第一個帶多個複製元件、其中一個是 Diffable 的點名產品（如 `HitLog` 之外再加一個） |
| F-5 | 同一個概念五個名字（`DiffReset`、`AskWhole`、`askedWhole`、`diffAsked`、`ClientAsked`）；位元測試沒有 helper | 純淨 Code Review 8 | 下一次改名或整理 `Replication.cpp` |
