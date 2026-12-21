<!-- batch: v2-diff-reset-whole -->
# 小宣告：DiffReset 之後伺服器不送整份（任務卡「差分 DiffReset 修正」，2026-12-17）

批次代號：`v8-arch-gyo2-diff-reset-whole`（上段：缺陷修正，碰 net 的 Design Invariants 與同步行為）。
**狀態：動工前已核准**（2026-12-17，使用者原話「A2，核准 DI-7」，經主會話轉達；HANDOFF `-1217-diff-reset-q1-a2`）。Q1＝A2；新增 DI-7；DI-4 本文不動，只改它末句與 RC-NT19 的說法；net 頁「斷層」一條改寫；新增 RC-NT27。實作時另在 `net-sync-diff-declaration.zh-Hant.md` 的更新列加一句：「`DiffReset` 時 `confirmedStamp` 歸 0」由本卡（`v8-arch-gyo2-diff-reset-whole`）修正，引用 `-1217-diff-reset-q1-a2`；內文不改。動工條件不變：#530 合併、主會話通知後才開始。
基準：origin/gyo2 `6ec212a9a`。證據：主 checkout `build/evidence/v8-arch-gyo2-diff-reset-whole/`（先讀 `README.txt`）。

## 1. 重現

- 用通道卡的 `c8-base-probe.diff`（C8 情境：Client→伺服器延遲＋亂序，`bToA = {0, 0, 5000, 4, 0}`），在 `Replication.cpp` 加暫時的 PROBE 輸出（不進 repo）。
- 修正前：失敗，和通道卡在 `964d02740` 看到的一樣（實體 1 的 `askedWhole 2`、`cursors 0`、`confirmedStamp 1065`；`ClientAsked 0`；不收斂）。

## 2. 根因（已驗證）

`before-fix-probe-trace.txt` 的時間線（伺服器的同一次 `ReadClient`）：

1. 讀到 `DiffReset`（實體 1、wire 1）：拿掉游標、設 `askedWhole`、`confirmedStamp 981 → 0`（`Replication.cpp:333-338`）。
2. 接著讀到 part tick 36、37、38 的確認。這三則是伺服器在知道 `DiffReset` 之前送的，帶的是 Trail 的**操作**，Client 因為沒有基準把它們丟了，但照常確認（宣告 4.7）。
   這三則的確認把 `confirmedStamp` 推到 1009、1037、1065（`:356-361`）。因為不是整份，游標不建、`askedWhole` 不清（`:365-373`，這一半 #499 有處理，宣告 4.5）。
3. 之後每一次候選迴圈：Trail 的戳記 967 ≤ 1065，`changedMask = 0`（`:1158-1166`），Trail 不再是候選。`askedWhole` 只拿來選「原因」（`:1184`），不會讓它變成候選。
   Script 在 tick 35 之後不再寫 Trail，所以永遠不送。

通道卡的推測成立。

**觸發條件比「亂序」更窄（已驗證）。**
- 雙向固定延遲 2 步、不亂序的同一情境，修正前**會通過**（`fixed-latency-before-fix.txt`）。
- 原因是 `DiffReset` 之後的第一次候選迴圈，跑在那些晚到的確認之前：整份先送出，它的確認會建立游標。
- 所以要觸發，`DiffReset` 和它之後的確認必須在**同一次讀取**裡一起到。
- 推論（未驗證）：實際網路上，Client→伺服器的抖動，或 `DiffReset` 那個封包遺失後重送，都會讓 Ordered Reliable 通道把積壓的訊息一次放出來。
- 後果：Client 的 Trail（產品上是 `HitLog`）停在 `DiffReset` 前的值，直到那個元件再被寫一次（下一次被打，或重生時清空）。

**結構上的原因**：「要送」有兩個訊號。一個是實體層的戳記（`confirmedStamp`），一個是元件層的游標。
- `DiffReset` 拿掉的是元件層的東西（游標），卻借用實體層的戳記歸 0 來表達「要送」。
- 之後任何一則較舊 part 的確認，都能把實體戳記推回去，於是「Client 要求」這個請求被蓋掉。

## 3. 對照

replicon（`~/Code/GitHome/bevy_replicon` `d80c849`）：
- 實體的確認 tick 和元件的差分游標分開存，游標只在元件拿掉時清（`src/shared/replication/client_ticks.rs:118-135`）。
- 送不送先看「元件在確認 tick 之後有沒有變」（`src/server.rs:893-901`），沒有游標才送整份（`:929-939`）。
- Client 套不上時只回 `Err`、記錯誤（`src/shared/replication/registry/rule_fns.rs:364-371`）；缺前一筆時用 `DiffBuffer` 等（`src/shared/replication/diff.rs:394-409`）。**沒有 Client 要整份的請求。**
- 所以 replicon 不會出現「游標被拿掉，但實體的確認 tick 還留著」的狀態。

lightyear（`~/Code/GitHome/lightyear` `736e1695`）：
- 差分已經併到 replicon。`HistoryDiffReceiver` 也是等基準（`crates/replication/replication/src/diff_history.rs:98-110`、`:300-312`），沒有請求。

結論：`DiffReset` 是 GYO 自己的偏離（同步差分宣告修訂 1 S3：斷層若不修會一直錯）。別家沒有現成的做法可抄。
修法要讓「Client 要求」本身就成為送出的理由，不依賴實體戳記。replicon「游標不在 → 送整份」的判斷可以照用，只是我們必須把它提到戳記的閘門之前。

## 4. 修法（Q1，請使用者選）

- **A2（推薦）**：候選迴圈裡，diff 型 wire 的 `askedWhole` 位元直接算成有改動（`asked || 戳記 > confirmedStamp`），同時拿掉 `DiffReset` 的 `confirmedStamp = 0`。
  - 請求只由 `askedWhole` 表達，Client 確認整份那一則時清掉（現有 `:372`）。
  - 實體的其他元件不再重送：Client 只丟了那個 wire 的基準，其他元件本來就有。
  - 改 2 行（`fixA2.diff`）。整個 net 測試 223/223 通過；C8 probe、T20 通過。
- **A1**：只加 `asked ||`，保留 `confirmedStamp = 0`。
  - 也能修（223/223 通過），但兩個機制做同一件事；而且歸 0 會讓整個實體的值多送一輪。
- 比過、不採用的：
  - **B**：確認時，若實體有 `askedWhole`、那則又沒帶整份，就不推戳記。這會讓整個實體一直重送，而且把兩個訊號綁得更緊。
  - **C**：`DiffReset` 時把 pending 裡這個實體的條目拿掉。其他元件正當的確認也會一起丟，而且要動 pending 的結構。
  - **D**：收回偏離，照 replicon 拿掉 `DiffReset`、改用 `DiffBuffer`。這會推翻使用者已核准的 S3，套不上時又回到「錯到下一次整份」。也不是這週收尾的範圍。
- A2 推翻宣告 4.7 已核准的一句（「那個實體的 `confirmedStamp` 歸 0」），所以列為 Q1，交使用者決定。

## 5. 動到的 DI 與文件（DI 條文交使用者核准）

- **DI-4 本文不改**。DI-4 講的是「游標不超過基準」，這次的缺陷沒有違反它。
  受影響的是 DI-4 末句與 RC-NT19 的「`DiffReset` 一次來回修好」：修正前這句不成立，修正後成立。
- **新增 DI-7**（草稿）：「Client 要求整份的（實體, wire），在伺服器收到帶它整份的那一則的確認之前，每個 tick 都是候選，不看實體的確認點。所以 `DiffReset` 的修復和『它之前送出的 part 的確認何時到』無關。」
- `net.zh-Hant.md` 第 8 節〈元件內差分〉「斷層」一條改寫：伺服器拿掉游標、記「Client 要求」，在 Client 確認整份之前每 tick 送整份（A2 就拿掉「確認點歸 0」）。
- RC 表加 **RC-NT27**（通道卡用到 RC-NT26）：先寫成已知缺陷，修好後同一個 PR 改成「已修正」，格式照 RC-NT15。動工前會再查一次最大號。
- dev_log 和 HANDOFF 跟這個批次同一個變更提交。

## 6. 測試

- C8：套上 `c8-test.patch`，先確認它在合併後的 gyo2 上失敗，再修。C8 的判定不改。
- T20 不改（A2 之後由 `askedWhole` 觸發整份，T20 的 `ClientAsked == 1` 仍成立，已實測）。
- 跑 net 全部測試，加上 `object_fps_pvp` 有用到 `HitLog` 的測試。

## 7. 突變（照 `-1217-mutation-decoupled`，交突變佇列卡跑）

- 新增 `sd-asked-not-candidate`（`if (asked || snapshot.stamps` → `if (snapshot.stamps`）、`sd-reset-not-asked`（拿掉 `askedWhole |=` 那行）。本機在 A2 上手動試過：兩個都被 T20 和 C8 probe 殺掉。
- 加回 C8 的 `nch-diffreset-own-channel`（`c8-mutants.json`）。
- A2 會讓 `sd-reset-keeps-confirmed` 的 find 消失（那行已經拿掉），這個突變退役，由上面兩個接手。
- 不加突變：確認時清 `askedWhole` 的那行（`:372`）。推論是等價突變：位元殘留時游標已經存在，只會多算一次候選，不會多送。

## 8. 估時與停止條件

- 估時：修正＋C8 1 h；本機測試 1 h；文件（DI-7、斷層、RC-NT27、dev_log、HANDOFF）1.5 h；PR 與 L1 1 h。合計約 4.5 h。
- 停止條件：
  1. 合併通道卡之後，C8 的失敗形式和這份根因不同 → 停下回報。
  2. 既有測試的判定要改 → 停下，照五點寫「改判定的檢證」。
  3. 超過 7 h → 停下回報。
- 不用 Linux 主機（突變由佇列卡排程）。
- 動工條件：通道卡合併、主會話通知後，fetch＋merge 跟上 gyo2 再開始。
