<!-- batch: 2026_12_13_gyo2_diff_write_detection -->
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
  - 新增 `sd-entry-before-after-get`（入口在自己的 `Get()` 之後才讀 `before`：每一筆都被當成直接寫，T1 殺）。宣告列的是另一半（`after` 在 `Get()` 之前讀，暫名 `sd-entry-after-before-get`），同樣由 T1 殺；R 的設計審查指出 id 和改法不一致，改名成現在這個。
  - **和宣告第 6 節不同**：宣告列的 `sd-entry-stamp-only`、`sd-check-stamp-only` 沒有照做。入口在 `Diff.hpp`、驗證在 `Replication.hpp`，只改一邊就變成兩邊比不同的號碼，T1 在任何 T22 案例之前就殺掉，證明不了 T22 抓得到同一次呼叫裡的寫。換成 `sd-same-call-write-missed`：讓 Kernel 只在戳記變時才給新號（序號退化成戳記的粒度，等於兩邊都比戳記），只跑 T22，被殺。Kernel 端同一個改法另列 `we-seq-per-stamp`（W-11 案例殺）。
  - 同時掃了所有突變清單的 find：除了上面 3 條，另有 render 的 4 條（`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`）在 `origin/gyo2` 上就對不上，不在本卡範圍，回報主會話。
- **規則對照**：宣告的突變表該抓到「單邊改比戳記會被 T1 先殺」——沒抓到，實作時跑之前讀程式發現。

## R 審查

兩個審查並行，範圍都是 `e7eef6f5a..87ce539df`：
- 設計審查：general-purpose，Opus／high。給宣告、dev_log、規格、Bevy 與 bevy_replicon 的原始碼。
- 純淨 Code Review：`pure-code-reviewer`，**Fable 停用，以 Opus 執行**（Opus／high）。只給範圍。

### 設計審查：blocker 0、should 0、nit 5

- 逐一列了 Kernel 裡設 `changed` 的每一處：元件格全部經 `MarkWritten`，還原的地方兩者一起還原，沒取號的都是 Resource。
- net 的比較沒有 off-by-one；同一次呼叫裡的洞都封住，剩跨呼叫保留參考（DI-6 末句）。
- 和 Bevy 的偏離成立：bevy_replicon 的 `apply_diff` 有同樣的盲點，更簡單的替代（每欄一個計數器、切細 stamp、dirty bit）都不成立。
- 五個 nit 全修：
  1. `sd-entry-after-before-get` 的 id 和改法不一致：改名，記在 N1 段。
  2. `sd-same-call-write-missed` 的說明多寫了「拿掉又加回也抓不到」：新格走 `Put` 的 `++writeSeq`，不經 `MarkWritten`，這個突變下仍拿新號，T22e 照樣過。刪掉那半句。net 端沒有只有 T22e 殺得了的突變，T22e 的證據是 N1 的紅燈（DI-1 失敗 10 次）。
  3. `Replication.hpp` 的驗證直接解參考 `LastWrite<T>(id)`：前面 id 的 `Insert` 會跑 hook／observer，可能拿掉後面 id 的 `T`。改成沒有就跳過。
  4. `LastChanged()`／`LastWrite()` 的註解與 System 契約頁第 3 節：寫明 `LastChanged` 分不出同一次呼叫裡的兩次寫；`LastWrite` 看不到「記號碼之前取得、之後才經它寫」的 `T&`。
  5. `kernel.zh-Hant.md` 的 DI-KS 39 補錨點。

### 純淨 Code Review：8 條，沒有錯誤

本卡修的：
- 7：`Mut` 收 `ColumnBase&`，和 cell 是否同一欄只靠呼叫端。改成收 `Column<T>&`；有型別的 `MarkWritten` 也改收 `Column<T>&`（沒型別的那個留給關係目標）。
- 8 的一部分：T22c、T22d 的名字改成「取得參考就是寫」。偵測到的是取參考時的 `GetMut`，不是之後經參考的寫。

不在本卡修，交主會話：
- 1：非 const 的 `->`／`*` 一律算寫。Bevy 靠 Rust 的 auto-deref 只在要 `&mut` 時才走 `DerefMut`；C++ 依物件的 const 選多載，`ForEach` 裡的 `trail->items.size()` 也算寫，序號讓這件事變成每次送整份。宣告第 2.3 節已選「算寫、要讀用 `Read()`」，W-11 原本也是這個行為。要改成 `->`／`*` 只給 const 就是改 Kernel 的公開介面，超出宣告，所以不自己改。
- 2：格的 `added／changed／written` 是散開的欄位，`MarkWritten`、`TargetCell`、`Before` 都要逐欄傳。可比照 Bevy 的 `ComponentTicks` 收成一個型別。這會動整個 Kernel 的儲存，列後續。
- 3：每格固定多 8 bytes，可以只對 diff 型元件開。使用者選 Q1＝A 時已知道這個取捨（宣告第 2 節），不改。
- 4：關係目標看淨結果（沒變就還原號碼），元件格看操作，兩者語意不同。這是宣告定的（還原跟著 `changed`），列後續觀察。
- 5：序號是裸 `std::uint64_t`、四種叫法。加型別名要動公開介面，列後續。
- 6：驗證走兩遍（`ReadColumn` 收 id，再逐個 `LastWrite`），因為 `ReadColumn` 的回呼不給序號。改它是公開介面，列後續。
- 8 的其餘：T14 直接建 `Detail::Column`；`SameCall` 的值跳過 5（T22e 是另一條劇本）；T22e 用全域旗標讓 observer 只在伺服器動作。都是測試的寫法，不改。

### 修完的驗證

- `core` preset 的 cpu／shader ctest 297/297（Mac Intel；`r-ctest-core.log`）。
- 受影響的突變重跑：`we-w11-mut-no-mark`、`we-seq-get`（find 含 `Mut` 的改動處）、`sd-check-direct-write`（驗證那段改了）、`sd-entry-before-after-get`（改名）：4/4 killed（`r-mut-kernel.log`、`r-mut-net.log`）。
- 主會話判純淨審查 1：本卡不改，照宣告第 2.3 節（使用者選 Q1＝A 時拿到的說明已寫明這個副作用）；Bevy 的對照與觸發條件寫進核准頁第 5 節 F-1。其他列後續的照分類寫進核准頁。
- 核准頁：`docs/architecture/target/v2/diff-write-detection-merge-approval.zh-Hant.md`。

### 規則對照

- 設計審查的 nit 3（hook 拿掉後面 id 的 `T`），實作時該由「不靠隱含前提解參考」抓到：沒抓到，審查抓到。
- 純淨審查的 1 是宣告就選好的行為，審查從 Bevy 的對照提出代價：這正是純淨審查要的（不讀文件，只看程式）。

## L1 第一輪與修正

- `22aba45a3` 手動觸發 L1（run 49014522590）：macos-arm64 綠；兩個失敗都是 K1 造成的。
- **windows-x64**：MSVC 編不過 `World.cpp` 的 `kind.before.emplace(target, Kind::Before{...})`（lambda 裡用區域類別的巢狀型別，C2760／C3878）。`Before` 移到 `Kind` 外，改名 `TargetBefore`，行為不變（`d30ec04f8`）。
- **linux-x64**：測試全過，警告閘擋下新的 GCC 14 `-Wmaybe-uninitialized`（`engine/modules/ui/include/engine/ui/UiTypes.hpp:58`，基準 0）。同一次建置裡基準上原有的三條（`shared_ptr_base.h`、`stl_vector.h`、`RenderCommands.hpp`）都是 0。
  - 主會話判用 Linux 主機重現（容器 `gyo-dwd-gcc-probe`，`--rm`、2 CPU／4 GiB、L1 的 toolchain 映像、git archive＋docker cp、不 bind mount；只建 `WorldUiModule.cpp.o`；用完已刪）。
  - 結果（證據 `gcc-maybe-uninit-probe.md`）：K1 前的樹 0 條；K1 後 1 條。GCC 指的是 `Column<T>::Put` 建新格的暫存 `Cell<UiRootState>`，讀的是它 `optional<UiFailure>` 的搬移。改 `Cell` 的欄位順序、拿掉預設值、建完再設號、先建具名格：都還是 1 條。不建暫存格、在 vector 裡就地建構：0 條。
  - 主會話判（選項 1 的變形）：給 `EntityStore::InsertEntity` 加就地建構的 overload，不另取名，契約不改。實作：`InsertEntity(column, id, args...)` 用 `id` 找位置、留唯一性 assert、`emplace`、再 assert 鍵等於 `id`；收 `T value` 的版本委派給它；`Put` 用 `InsertEntity(cells, id, id, stamp, stamp, std::move(value), ++writeSeq)`（聚合以括號就地建構）。
  - 測試：`EntityStoreTests.cpp` 加一案（就地建構的位置與鍵、重複的鍵 assert、鍵不符 assert）。
  - 突變：`es-row2-insert-appends`、`we-seq-put-new-zero` 的 find 改寫；新增 `es-row7-insert-in-place-key-unchecked`。本機（Mac）core 的 ctest 297/297、受影響的突變 6/6 killed（`gcc-fix-*.log`）。
  - 在 Linux 主機的 gcc-14 上以 `cfda3985c` 重建 `WorldUiModule.cpp.o`、`gyo_kernel`、`gyo_entity_store_tests`：警告 0 條，`gyo_entity_store_tests` 全過。容器用完已刪。
- 修正後 `9d01315c5` 手動觸發 L1（run 49028241077）：三平台綠。
- 規則對照：L1 該抓到、也抓到了。本機只有 Clang，GCC 的警告與 MSVC 的語法只有 L1 看得到；K1 之後到 R 都沒觸發 L1（draft 推送不跑），所以晚了三個 commit 才發現。下次動 Kernel 的批，第一個 commit 就手動觸發 L1。

## 接上 #499 E-b 與併入 gyo2（2026-12-16）

- 前提：使用者把 #499 改選 E-b（Engine 從型別的欄位生成 codec；原話「#499 選 E-b；打錯了。」）。#499 卡在本卡的 `4b83f8933` 上實作 E-b（分支 `claude/gyo2-sync-diff-eb`，最後 `347d33b2a`，L1 三平台綠 run 49728913318）。審查 #2（拆 `Diffable`）等使用者定，本卡照已核准宣告做、不先拆。
- 接上：E-b 的分支是本卡往下接的直線，本卡分支早送到 `347d33b2a`（`git merge --ff-only`）。
  - 本卡的機制 E-b 沒動：`Net::ApplyDiff` 入口比寫入序號、`diff.check` 逐 id 取 `LastWrite<T>`、T22a～f 與 T14 都在；net 目錄裡本卡的 5 條 sd- 突變內容不變。
  - E-b 改的是 Client 的基準（`std::any` 持 `T`）、codec（`FieldCodec`）與協議 hash（`hashText`），不碰伺服器偵測直接寫的路徑。
- 併入 gyo2：`origin/gyo2`（`f91a9ccca`，含 #498）以一般 merge 併入（`5b2d29401`）。衝突 12 檔：
  - 文件的更新行（`kernel.zh-Hant.md`、`system-contract-page.zh-Hant.md`）：兩側項目照日期並列。
  - `tests/common/kernel/CMakeLists.txt`：`WriteNumberTests.cpp` 與 gyo2 的 `ParamPackTests.cpp`、`NetResultTests.cpp` 都留。
  - Kernel 與 object_fps_pvp 的突變目錄：以 id 三方合併，兩側改同一 id 成不同內容的：0。`we-j12` 兩側相同（#498 的改法），不衝突。
  - `PvpWorld.cpp` 與 PvP 測試 6 檔：本卡這側的差只有 `HitRecord` → `HitLog` 改名，所以取 gyo2 的寫法（`PlayerParts`／`PutPlayer`／`PlayedMatch`），再把 `world/Player.hpp` 的 `PlayerBundle` 與 `PlayerParts` 改成 `HitLog`。
- 驗證（Mac Intel，-j4）：
  - `core` preset 建置 0 警告；cpu／shader ctest 300/300（`eb-merge-ctest-core.log`；比 297 多的 3 個：E-b 的 `net.fieldcodec`、gyo2 的 `ui.pointer` 與 `world_asset.overlay`）。
  - `test` preset 只建 `tests/object_fps_pvp` 與 `gyo_object_fps_pvp-match`：編譯警告 0（ld 的 dxc 重複函式庫 4 條，第三方）；cpu／shader 11/11（`eb-merge-ctest-pvp.log`；兩個 match 測試第一次是 Not Run，因為只建了測試目錄，補建 match 後通過）。
  - 突變（D184：find 落在兩側都改的檔，或殺它的測試在合併時改了）：Kernel 10 條（本卡與 #499 的 `kr-after-initial`、`kr-after-onadd`、`kr-net-stamp-not-restored`、`we-seq-relation-attach`／`-detach`／`-restore`，加上 find 在本卡改的關係還原旁的 gyo2 的 `kr-children-stamp-always`、`kr-same-parent-rewired`、`kr-net-rewired-first-record`、`kr-net-replace-as-same`）；object_fps_pvp 6 條（`pvp-hit-direction-not-drawn`、`pvp-hitlog-add-nothing`、`pvp-hitlog-clear-nothing`、`pvp-judge-direct-write`、`pvp-respawn-direct-write`、`pvp-hitlog-unknown-op`）。16/16 killed（`eb-merge-mutations/`）。
  - 每條突變的 find 在合併後的樹上都恰好一處，只有 render 目錄的 4 條是 0 處（`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`）；它們在 `origin/gyo2` 上就已是 0 處，不是本卡造成的，轉主會話。
- Linux 範圍 A 的完整重跑重新算範圍：changed-files，base＝merge-base `f91a9ccca`、head `5b2d29401`：980 條（Kernel 356、net 174、object_fps_pvp 423、orchestration 14、entity-store 12、performance_overlay 1；plan 在證據 `dwd-eb-full/`）。舊的 935 條 plan 作廢（base 與內容都變了）。以 `gyo2-kernel-event-propagation-full` 為樣本估 6 段約 13.2 h（不含 seed 建置）。開跑前找主會話排時段。
- L1：`4219c5be8` 手動觸發（run 49806849235）三平台綠。
- 審查 #2：使用者選 A（不拆 `Diffable`；HANDOFF `-1216-499-diffable-a`）。本卡不用改。
- 接上 E-b 分支的 `f791c1d72`（只有 E-b 的 dev_log，記審查 #2＝A）：一般 merge（`3dfec3244`）。L1 沿用 `4219c5be8` 的結果（只差文件）。

## 併入 #505（2026-12-17）

- 前提：#505（Kernel 的子實體跟著關係目標消失）合進 gyo2（merge `975db3cc0`）。主會話要本卡先跟上：一般 merge `origin/gyo2`（`1c640ff95`）→ `56808bcf1`。
- 衝突只有 Kernel 的突變目錄：`kr-after-initial`、`kr-after-onadd` 兩側都改了 find／replace。
  - #505 把 `Derive` 改成 `Detail::Application`、加了 `detachFollowers` 與 `notice(...)`；它的還原段用 `was.first`／`was.second`。
  - 本卡的還原段用 `TargetBefore{changed, written, list}`，連寫入序號一起還原。
  - 解法：以 #505 的 find／replace 為底，把結尾的還原段換成本卡的寫法；`what` 註明和本卡 K1 合併。兩條的 find 在合併後的 `World.cpp` 都恰好一處。
- `World.cpp` 自動合併。合併後元件格的每個 `changed =` 寫入都經 `MarkWritten` 或在還原段裡；其他的只剩 Resource 的格（`World.cpp` 的 Resource 槽、`Params.hpp`、`World.hpp`），照 K1 不給寫入序號。
- 驗證（Mac Intel，-j4，證據 `m505-*`）：
  - `core` 建置 0 警告；cpu／shader ctest 300/300。
  - PvP（`tests/object_fps_pvp` 與 `gyo_object_fps_pvp-match`）建置 0 編譯警告；ctest 11/11。
  - 突變（D184：find 和本卡在合併後的檔裡改的行重疊，或這次改寫的）：Kernel 13 條（`we-w11-mut-no-mark`、`ns-modify-no-changed`、`kr-after-initial`、`kr-after-onadd`、`kr-no-net-diff`、`kr-net-stamp-not-restored`、`sd-last-changed-returns-call-stamp`、`we-seq-get`、`we-seq-modify`、`we-seq-getmut`、`we-seq-relation-attach`／`-detach`／`-restore`）＋ object_fps_pvp 1 條（`pvp-hit-direction-not-drawn`）：14/14 killed（`m505-mutations/`）。
- L1：`399d0978a` 手動觸發（run 49836768025）三平台綠。
- Linux 範圍 A 的完整重跑：#505 之後清單會變，開跑前用當時的 HEAD 重算（`container_run.py plan --head HEAD`）。排序照主會話：本卡在 Linux 主機的最後（#505 → #520 → #500 → #523 → #522 → #517 → #525 → 本卡），資源 seed 4 CPU／8 GiB、最多 2 段各 2 CPU／4 GiB；980 條時 2 段估約 39.1 h。

## Linux 完整重跑開跑，交給突變佇列卡（2026-12-17）

- 主會話把本卡移到 #523 之後。#523 的 seed 結束後開跑：當時的 HEAD `f3813c7d0` 重算，base `1c640ff95`，1007 條（比 980 多的：#505 的 Kernel 突變與 rollback 1 條）。估時 2 段約 39.6 h。
- 開跑前主機沒有別的 seed；CPU 合計 12（loader-deps、stl-full、item-exec-b6 各 2 段）＋本卡 seed 4＝16。記憶體上限合計 32 GiB 比主機 30.6 GiB 多，但實際用量約 11 GiB，照開。seed 建完自動刪除，2 段 `gyo-mut-dwd-505-full-0`、`-1`（各 2 CPU／4 GiB）開跑。
- 同日使用者決定突變和合併脫鉤（HANDOFF `v8-arch-gyo2-1217-mutation-decoupled`）。這次重跑交給突變佇列卡收結果、清容器、分類存活；交接訊息寫了名稱、commit、證據位置（主 checkout 的 `build/evidence/dwd-505-full/`）與 `wait`／`collect`／`classify`／`clean` 的用法。本卡停掉自己的 `wait`，不再碰這兩個容器。
- #499 E-b 的分支沒有比本卡新的 commit（`347d33b2a` 與 `f791c1d72` 都已在本卡）。
- 合併條件：核准頁沒有待決、L1 三平台綠（`399d0978a`）、突變已交給佇列卡、`merge-tree` 對 `origin/gyo2`（`c61a4e6ae`）乾淨。
