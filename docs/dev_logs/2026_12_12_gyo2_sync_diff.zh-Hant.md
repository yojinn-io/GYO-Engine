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
