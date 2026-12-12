# 2026-12-12 net 的同步差分（作者定義的操作記錄）與 HitLog（`v8-arch-gyo2-sync-diff`）

Owner：任務卡「同步差分」（主會話開，local_2a57d7a5）。分支 `claude/gyo2-sync-diff-51bbdc`（開向 `gyo2`，PR #499）。作者 Opus 5.5／high。宣告：[net-sync-diff-declaration.zh-Hant.md](../architecture/target/v2/net-sync-diff-declaration.zh-Hant.md)。

## 前提

1. 動工前核准：使用者 2026-12-12「Q1 A，Q2 A，下一件」（side chat 轉主會話，主會話對過 transcript；HANDOFF `v8-arch-gyo2-1212-approve-499-start`）。依據宣告修訂 1 `e6c9b6bb5`。估時 44 h、停止門檻 57 h。
2. Q2＝A 與「守機制，不防誤用」：直接寫是已核准的正規路徑，`Mut<T>::LastChanged()` 讓這條路徑算得對；「同一次呼叫裡，入口之後又直接寫」是 RC-NT15 已列的限界，不加防護（宣告開頭也記了）。
3. 動工時 merge `origin/gyo2`（`dc6ac896e`），不 rebase。
4. 和 #498（Kernel 淨結果卡，同日動工）的檔案：它的宣告改 `World.cpp`（`ApplySync` 第 3～5 步）與 `Executor.cpp:641` 一帶，`Params.hpp` 只引用不改；本卡 S1 只改 `Params.hpp` 的 `Mut`。共用的只有 Kernel 的突變清單（`docs/architecture/plans/kernel/scripts/mutations.json`），兩邊都是加條目，合併時一般 merge 處理。
5. 算力：Mac（Intel，`test` preset）；L1 三平台由 CI 跑。

## S1 Kernel `Mut<T>::LastChanged()`

- `engine/ecs/kernel/include/engine/kernel/Params.hpp`：`Mut<T>` 加唯讀的 `LastChanged()`，回格的 `changed` 戳記（Bevy `DetectChanges::last_changed` 同名）。不改戳記規則，`Read()` 不動戳記、`Get()` 設成這次呼叫的戳記，照舊。
- 測試：`tests/common/kernel/ExecutorTests.cpp`「J-30: Mut::LastChanged reads the cell's changed stamp; Read keeps it, Get sets this call's」。stage A 的 `BumpTag` 寫一次並記下戳記，stage B 的 `LogLastChanged` 讀：`Get()` 前＝`BumpTag` 的戳記，`Read()` 之後不變，`Get()` 之後＝這次呼叫的戳記（＝`World::Stamps`），兩者不同。
  - 第一版測試用「兩次 Run 之間主機寫」，突變**存活**：主機在 Run 之間寫的戳記＝下一步的戳記（既有 J-30 的註解「A Host write in Ready carries the stamp the next step takes」），而被測的 System 剛好是第一步，所以格的戳記＝這次呼叫的戳記，分不出來。改成兩個 stage 的兩個 System 之後殺掉。
  - 這對入口的偵測沒有影響：入口比的是「`before` 和自己上次記的 `lastStamp`」，主機寫的戳記不等於上次呼叫的戳記，照樣偵測到（宣告 4.4 第 3 點）。
- 突變（D184）：`sd-last-changed-returns-call-stamp`（回這次呼叫的戳記而不是格的戳記），登記在 Kernel 的清單；1/1 killed（改測試後）。
- Kernel 的 ctest（`kernel.*`，57 個）全過（Mac Intel，`test` preset）。

## S2・S3 net 的送出與接收

S2 與 S3 改的是同一組檔案（`Replication.hpp`、`Replication.cpp`），一個 commit。

- **作者介面**（新檔 `engine/modules/net/include/engine/net/Diff.hpp`）：概念 `Diffable<T>`（`T::Diff` 可預設建構、可複製；`static bool T::ApplyDiff(T&, const T::Diff&)`；可選 `kHistoryLength`，預設 64）、`DiffHistory<T>`（`index`、`base`、`lastStamp`、環形的 `ring`＋`start`、`directWrites`；`kInSummary = false`）、入口 `Net::ApplyDiff(Mut<T>, Mut<DiffHistory<T>>, diff)`（宣告 4.4 的順序：先比戳記再看結果）、`RegisterDiffHistory<T>(registrar, name)`。
  - `RegisterDiffHistory` 多一個 `name` 參數（宣告 4.1 的寫法沒有）：Kernel 的元件要有名字，登記成 `DiffHistory:<name>`。
  - `ring` 用 `std::vector`＋起點，不用 `std::deque`：元件要能 nothrow move（W-8），MSVC 的 `deque` 移動建構不是 `noexcept`。
- **登記**：`NetEntry::ReplicateDiff<T>(name, codec, diffCodec, options)`。`Replicate<T>` 的本體抽成 `MakeComponentEntry<T>`，兩者共用；`ReplicateDiff` 換掉 `encode`（寫 `[form 0][index][T]`），加上 `ComponentEntry::Diff`（`check`、`state`、`encodeNewest`、`applyOperations`）。
- **伺服器**（`ReplicateOut`）：取快照前每個 diff 型元件跑 `check`（補歷史；`lastStamp` ≠ 格的戳記 → 清歷史、索引 +1）。結構送出時 `LedgerEntity` 帶上游標（現在的索引）；值的 part 逐 Peer 選形式（宣告 4.4）：游標＝索引 → 這個 wire 不送；窗內 → 送操作；其他 → 整份並記原因。`Components` 多收「這個 Peer 的選擇」，結構那條路給空的（同一個函式，不另寫一份）。`PendingPart` 帶 `DiffSent`，確認時推進游標。
- **確認的規則**（實作時補，宣告 4.5）：沒有游標時，只有整份的確認會建立游標，操作的確認不建。理由：`DiffReset` 之後在途的操作在 Client 因沒有基準被丟、那則照常確認；讓它建游標的話，伺服器會以為 Client 有那個索引，之後一直送套不上的操作。
- **`DiffReset`（`Kind = 8`）**：伺服器收到 → 拿掉那個游標、`askedWhole` 記一位、實體的 `confirmedStamp = 0`（整個實體的值重送，diff 型送整份，原因「Client 要求」）。
- **Client**：`NetReplicaState` 加 `diffBases`、`diffKept`（K3 的確認值歷史）、`diffAsked`、`diffResets` 與計數。結構裡的整份：生成、附上、替換、刪除、藏起先清那個實體的基準，拿掉的 wire 清它的基準，帶來的每個 diff 型 wire 設成基準。值裡的：`ResolveDiff` 照宣告 4.7 的表；有基準時先更新基準，再走既有的路（K3 inbox、`written` 比較、等待、apply）。沒有基準時，只有 Client 要過整份（`diffAsked`）的那個會收下值裡的整份（實作時補，宣告 4.7），其餘計 `MissingTarget`。
- **一則讀不完就不確認**：`ReadablePart` 先讀過一遍（長度、wire、diff 的形式），讀不完 → 計 `Malformed`、不套、不確認。
- **K3 確認值歷史的修剪**：每幀結尾，比 `latestConfirmed − depth` 舊的丟掉，但留其中最新的一份（之後晚到的、tick 在深度內的那則可能從它開始）。
- 驗證：`gyo_net_tests` 建置通過（本專案警告 0）；net 既有 22 個 ctest 全過（Mac Intel）。宣告第 8 節「net 既有測試裡讀不完的 part 也確認的斷言」：`git grep` 沒有這種斷言，該列不適用。
