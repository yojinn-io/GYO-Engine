# 2026-12-13 同步差分的直接寫偵測：Kernel 的寫入序號（`v8-arch-gyo2-diff-write-detection`）

Owner：任務卡「同步差分的直接寫偵測」（主會話開，local_39bc50d4）。分支 `claude/gyo2-diff-write-detection-3755f6`（開向 `gyo2`，PR #510）。作者 Opus 5.5／high。宣告：[diff-write-detection-declaration.zh-Hant.md](../architecture/target/v2/diff-write-detection-declaration.zh-Hant.md)（修訂 2）；研究：[diff-write-detection-research.zh-Hant.md](../architecture/target/v2/research/diff-write-detection-research.zh-Hant.md)。

## 前提

1. 動工前核准：使用者 2026-12-13 side chat 選 Q1＝A（寫入序號），原話「照建議」（HANDOFF `v8-arch-gyo2-1213-diff-write-q1-a`）。Q2 與實作基礎由主會話判定（`-1213-main-judged-order`）：`we-j12` 本卡做；結構整理不做；疊在 #499 上。
   - 主會話先前曾一併核准 Q1，隨後撤回（Q1 是別家都沒解、有取捨的選擇，要由使用者定）。撤回前我已開始 K1：merge 了 #499，Kernel 也改了一部分；收到撤回後全部存在本機分支，沒有推送。使用者定案後從那裡接著做，本機分支已刪。
2. 基礎：merge `origin/claude/gyo2-sync-diff-51bbdc`（`fd4d2518c`）與 `origin/gyo2`（`bac19181a`），不 rebase。衝突只有 `rebuild-batch-plan.zh-Hant.md`，取 gyo2 那邊（較新，主會話的檔）。
3. 估時 15.5 h（含 `we-j12`），停止門檻 23.25 h。K1 從 2026-12-13 01:38 起算。
4. 算力：Mac（Intel，`core` preset，`build/target/_build/core`）；L1 三平台由 CI 跑。

## K1 Kernel 的寫入序號

- **資料**（`detail/Storage.hpp`）：
  - `ColumnBase` 加 `writeSeq`（這一欄給出的最後一個號碼）。宣告寫的是放在 `Column<T>`；放在 `ColumnBase` 是因為關係目標的路徑（`TargetCell`）沒有型別，要從 `ColumnBase&` 取號。
  - `Cell<T>` 最後加 `written`（預設 0）。放最後，按位置建格的寫法不會把值放進它。
  - `Detail::MarkWritten(column, cell, stamp)`：設 `changed`，`written = ++column.writeSeq`。另有一個不帶型別的多載，給關係目標用。
  - `Column::Put` 覆蓋時呼叫 `MarkWritten`；新格用指定初始化，`.written = ++writeSeq`。
- **寫入點**：
  - `Mut<T>::Get()`：`Mut` 多帶一個 `ColumnBase*`，建構子改成 `Mut(column, cell, stamp)`，Query 的兩處跟著改。
  - `ExclusiveWorld::Modify`、`World::GetMut` 都改呼叫 `MarkWritten`。
  - 關係目標：`DetachSource`、`AttachSource` 改呼叫 `MarkWritten`。`TargetCell` 多帶 `written`。同步點的 `Kind::before` 從 `pair` 改成 `Before{changed, written, list}`，階段結束時兩者一起還原。
  - Resource 不動。
- **讀法**：`Mut<T>::LastWrite()`、`ExclusiveWorld::LastWrite<T>(entity)`（沒有那一格時 `nullopt`）。名字照宣告的暫名：和 `LastChanged()` 並列，也不和存取宣告 `Kernel::Writes<...>` 撞名。
- **測試**（先寫，跑過失敗，再改程式）：
  - 新檔 `tests/common/kernel/WriteNumberTests.cpp`，6 個 `W-11:` 案例，ctest `kernel.others`。內容：
    - `Mut` 經 `Get`、`*`、`->` 各一次都取新號；`Read()`、const `->` 不動號碼；同一次呼叫裡第二次 `Get` 戳記不變、號碼變大。
    - `ForEach` 給的 `Mut`。
    - `Modify` 取號；`Modify` 一格不存在的不寫；`LastWrite` 對沒有的格回 nothing。
    - Host 的 `GetMut` 取號。
    - `Put` 覆蓋、同一個同步點拿掉又加回、新格都取號，新格的號碼大於舊格的。
    - `Restore` 值相同時不寫、不同時取號。
  - `RelationshipTests.cpp` 加 `[kr-write-number]`：附上、拆下都取號；同一個階段拿掉又放回、結果和開始時相同，號碼退回原值。
  - 第一次跑（只改了 `Put`、讀法和資料）：7 案 6 敗。失敗的都是還沒改的寫入點，通過的是 `Restore`（走 `Put`）。另有兩處是測試自己寫錯，修測試、不改判定：
    - 「第一次 `Get` 後戳記會變」不成立：Host 在 Ready 寫入時用的戳記就是下一步的戳記（J-30 的既有註解），被測的 System 剛好是那一步。這條斷言拿掉，只留「同一次呼叫裡第二次 `Get` 戳記不變」。
    - 「新格」那案原本對沒活著的實體 2 插入，被同步點丟掉。改成先讓實體 2 帶一個 `Pos`。
  - 改完寫入點：7 案全過。Kernel 的 ctest 57 個全過；`core` preset 的 cpu／shader ctest 297 個全過（Mac Intel；證據 `build/evidence/v8-arch-gyo2-diff-write-detection/k1-ctest-core.log`）。
- **net 的 T14**：它直接建 `Mut`，建構子改了就編不過。K1 先只改成「每個值一欄、從欄建 `Mut`」，原本的斷言不變；「別人寫過」改用 `MarkWritten` 模擬（同時改戳記與號碼，比戳記和比號碼都抓得到）。這條測試的判定在 N1 改。
- **文件**：
  - `plans/kernel/spec.zh-Hant.md`：A.1 的欄加 `written`、`writeSeq`；W-11 那一列加寫入序號的規則。
  - `target/kernel.zh-Hant.md`：新增 DI-KS 39（元件格的寫入序號，草案，最終文字在合併前核准定稿）。
  - `target/v2/system-contract-page.zh-Hant.md`：第 3 節 `Mut<U>` 與 `ExclusiveWorld` 兩列加上 `LastWrite`。
- **突變**（D184：新的，以及 find 落在改動範圍的；清單 `docs/architecture/plans/kernel/scripts/mutations.json`）：
  - 新增 8 條 `we-seq-`：`-get`、`-modify`、`-getmut`、`-put-overwrite`、`-put-new-zero`、`-relation-attach`、`-relation-detach`、`-relation-restore`。宣告寫的是 7 條，其中關係目標的「設定」一條；程式裡附上和拆下是兩處，所以拆成兩條。
  - find 重寫 5 條。`we-w11-mut-no-mark`、`ns-modify-no-changed` 改成拿掉 `MarkWritten`。`kr-after-initial`、`kr-after-onadd` 的大段 find 和 replace 換上新的還原段。`kr-net-stamp-not-restored` 改成只不還原戳記，號碼照樣還原。判定（cases、expect）都不變。
  - 同一批跑 `we-j12-fetch-side-effect`（Q2）。
  - 結果：14/14 killed（Mac Intel，`run_mutations.py`）。證據：主 checkout `build/evidence/v8-arch-gyo2-diff-write-detection/k1-mutations/`。
  - 清單說明寫的跑法是 `python3 -I -B`，但 `-I` 不會把腳本所在目錄放進 import 路徑，`find_replace` 載入失敗；實際只用 `-B`。這是清單說明的既有問題，本批沒改。
- **`we-j12-fetch-side-effect` 的 wrong_failure**（#499 的待開卡，Q2 判定由本卡做）：
  - 在 Mac（Clang）上被殺，訊息符合 expect。2026-12-12 的 Linux 完整重跑卻是 wrong_failure（被殺、訊息不符）。
  - 讀程式推得的原因：System 的參數是同一個呼叫的引數，`Fn(ParamTraits<P>::Fetch(call)...)`（`SystemTraits.hpp:394`），C++ 不規定引數的求值順序。Clang 由左往右，殺它的是 `Tag` 那條斷言；GCC 由右往左，殺它的是 `Mode` 那條。
  - 本卡把 expect 改成兩條都收之後，主會話轉來：#498（`v8-arch-gyo2-kernel-net-result`）已在 gcc 容器裡重現同一件事，並在 `34b12ae0d` 把 expect 改成兩條都收（和本卡的寫法相同）。Q2 這一項和它是同一件事，不是 fetch 副作用本身的另一個問題，所以**本卡撤回自己的改動**，等 #498 合進 gyo2 之後 merge 過來，避免衝突。
  - 規則對照：該抓到的是 2026-12-12 的完整重跑（抓到了，歸成既有問題）；查出原因的是 #498（在 gcc 容器實跑）與本卡（讀程式），各自獨立。重複的原因：本卡開工時沒有先看並行卡的改動。

## N1 net：入口與驗證改比寫入序號

- **測試先寫**（`tests/common/net/DiffReplicationTests.cpp`，宣告第 5 節）：
  - 劇本加 `sameCall`（tick → 寫法）與 `swapWithObserversAt`。`WriteTrails` 在那一 tick 對每個 `Trail` 照寫法做：
    - T22a：入口，接著直接寫（`GetMut(...)->items.push_back(-555)`）。
    - T22b：入口、直接寫、再入口。
    - T22c：入口、取 `Trail&`、再入口、經參考寫。
    - T22d（對照）：取 `Trail&`、入口、經參考寫。
    - T22f：入口之後經非 const `->` 只讀。
  - T22e：`ReshapeTrails` 在同一個同步點用命令拿掉又加回第一個 `Trail`；`Remove<Trail>` 的 observer 經入口記一筆，`Add<Trail>` 的 observer 直接寫。observer 沒有執行條件，所以由伺服器的 `ReshapeTrails` 設一個旗標，observer 只在旗標在時動作；測試結束時確認兩個 observer 都在伺服器跑過。
  - 判定：`CheckEnd`（DI-1 每次成立、`diffGaps == 0`、收斂）；「直接寫之後」整份 T22a～d、f＝3，T22e＝1；T22a～d、f 每個 `Trail` 的 `directWrites == 1`。
  - 在 K1 的程式上跑（net 還比戳記）：6 案 5 敗，只有對照組 T22d 過（`build/evidence/v8-arch-gyo2-diff-write-detection/n1-red.log`）。T22a、b、c、f：「直接寫之後」0、`directWrites` 全 0；T22a、b、c、e 另有 DI-1 失敗（T22a、b、c 各 30 次，T22e 10 次）：伺服器的值有 `-555`、Client 的沒有，就是 RC-NT15 的「無聲地少一筆」。T22f 沒有 DI-1 失敗（只讀，值沒變），但伺服器也沒送整份（第 2.3 節要它送）。紀錄檔只存了輸出的最後 6000 字，T22a 的開頭被截掉，DI-1 那一行只剩後半（`(30 of 1008)`）。
- **程式**：
  - `Diff.hpp`：`DiffHistory<T>::lastStamp`（`optional<ChangeStamp>`）改成 `lastWrite`（`optional<uint64_t>`）。入口的 `before`／`after` 改讀 `Mut::LastWrite()`。檔頭說明補「入口之後要讀用 `Read()`」。
  - `Replication.hpp` 的 `diff.check`：先收 `ReadColumn<T>` 給的實體，再逐個用 `ExclusiveWorld::LastWrite<T>` 取序號比。`ReadColumn` 的回呼只給戳記，所以分兩步。
  - 測試裡兩處讀 `lastStamp` 的跟著改。T14 加一段：同一個戳記（9）裡入口、別人寫（`value(9).Get()`）、再入口，只有比序號才看得出，判定清歷史、`directWrites == 2`。
- **結果**：`net.diff` 31 案全過（原有 25＋新 6；`n1-green.log`）；`core` preset 的 cpu／shader ctest 297 個全過（Mac Intel；`n1-ctest-core.log`）。
- **文件**：
  - `net.zh-Hant.md`：更新列；第 8 節「作者介面」「直接寫」改寫（比序號、入口之後的非 const 讀算寫）；DI-5 後加 DI-6；RC-NT15 改成已修正，寫明剩下的範圍外（跨呼叫保留參考）。
  - `net-sync-diff-declaration.zh-Hant.md`（#499 的宣告）：只在更新列加一句，內文不改（宣告第 4 節）。
  - HANDOFF、批次表、研究頁不改，留給主會話。
- **突變**（D184 範圍 A；`build/evidence/v8-arch-gyo2-diff-write-detection/n1-mutations/`）：6/6 killed（Mac）。
  - find 對不上的 3 條改寫（判定不變）：`sd-record-direct-write`、`sd-entry-refused-first`、`sd-check-direct-write`。
  - 新增 `sd-entry-after-before-get`（入口在自己的 `Get()` 之後才讀 `before`：每一筆都被當成直接寫，T1 殺）。
  - **和宣告第 6 節不同**：宣告列的 `sd-entry-stamp-only`、`sd-check-stamp-only` 沒有照做。入口在 `Diff.hpp`、驗證在 `Replication.hpp`，只改一邊就變成兩邊比不同的號碼，T1 在任何 T22 案例之前就殺掉，證明不了 T22 抓得到同一次呼叫裡的寫。換成 `sd-same-call-write-missed`：讓 Kernel 只在戳記變時才給新號（序號退化成戳記的粒度，等於兩邊都比戳記），只跑 T22，被殺。Kernel 端同一個改法另列 `we-seq-per-stamp`（W-11 案例殺）。
  - 同時掃了所有突變清單的 find：除了上面 3 條，另有 render 的 4 條（`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`）在 `origin/gyo2` 上就對不上，不在本卡範圍，回報主會話。
- **規則對照**：宣告的突變表該抓到「單邊改比戳記會被 T1 先殺」——沒抓到，實作時跑之前讀程式發現。
