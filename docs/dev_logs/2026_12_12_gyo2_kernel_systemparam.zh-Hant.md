# 2026-12-12 Kernel SystemParam 打包（`v8-arch-gyo2-kernel-systemparam`）

Owner：「任務卡」Kernel SystemParam 打包（GYO2 重建主會話 `local_cb825af5` 開出）。分支 `claude/gyo2-kernel-systemparam-cd60d5`，PR #506。宣告：`docs/architecture/target/v2/kernel-systemparam-declaration.zh-Hant.md` 修訂 1。

## 前提

1. 使用者 2026-12-12：「Q1～Q4 全選 A，核准動工，下一件（這個地方的 code review 才是真的需要用 fable 的地方）」（HANDOFF `v8-arch-gyo2-1212-approve-506-start`）。範圍＝宣告修訂 1（`9025d942a`），估時 19 h（16～23）。
2. 動工前 fetch＋merge `origin/gyo2`（merge `cc5cdc59f`，含 #496、#497）；merge 沒有動到 `engine/ecs/kernel` 與 `tests/common/kernel`。

## 做了什麼

- 新標頭 `engine/ecs/kernel/include/engine/kernel/ParamPacks.hpp`：`ParamTuple`、`ParamSet`（共用 `Detail::PackSlots`，每個成員一個以索引區分的 aggregate 底層）、具名 struct 的 `ParamTraits`（單層 `requires { typename T::ParamFields; }` 的部分特化）、葉子展開 `Detail::LeavesOf`、`ParamSet` 的收斂 `Detail::Collapse`（寫蓋過讀、每項一次）。結構化綁定的 `std::tuple_size`／`std::tuple_element` 用限定名在全域特化，沒有打開 `namespace std`（naming 守衛 N1）。
- 具名 struct 的判法：清單的成員全是參數、`T` 是 aggregate、`T{成員的 prvalue…}` 成立、沒有一個位置能從 xvalue 初始化（參考欄位，S-2）。用 `if constexpr` 的 constexpr 函式加 `std::conditional_t` 選特化，不用複雜約束的部分特化（spec B.6 風險 4）。`ParamTuple`、`ParamSet` 成員不合法時也一樣只給 `valid = false`。
- `SystemTraits.hpp`：「打包裡藏起來的衝突」`Detail::HiddenConflictT`（`ParamSet` 的成員自己的 S-3、成員之間的訊息一讀一寫；tuple 與具名 struct 只往下傳），`CheckParams` 在 S-3 多 OR 它；S-10 改數葉子；hook 的 `MessageReader`、observer 的 `ExclusiveWorld` 與 `On<E>` 改看葉子；`GYO_KERNEL_REJECT_TOO_MANY` 的訊息指向三種打包（標記不變）。宣告第 5.3 節寫的是「`ParamTraits` 多一個旗標」，實作放在 `SystemTraits.hpp` 的 Detail trait，`ParamTraits` 沒有多成員：衝突判斷和 `SelfConflictT` 放在一起，句柄的 `ParamTraits` 不必知道打包。
- 測試 `tests/common/kernel/ParamPackTests.cpp`：`PK-T1`～`PK-T19`，訊息帶 `[pk-tN]`。
- 突變：`pk-` 14 條；`rs-j10-exclusive-world-not-alone` 的 find 跟著 S-10 改看葉子更新（判定不變）。`MessageReadAndWriteT` 的內部 trait 取名 `ReadAlsoWritten`，避免和 `rs-j11-self-conflict-off` 的 find 撞成兩處。
- 文件草稿：`kernel.zh-Hant.md` DI-KS 1 加一段；spec B.4 第 5 點與 S-3 列各加一句指向；`system-contract-page.zh-Hant.md` 第 2 節兩句、第 3 節表加三列與例子。

## 跑過的

- clang 語法探針（scratchpad）：三種形狀、參考欄位、`ParamSet` 規則、S-10 的葉子、呼叫路徑，全部 static_assert 通過。
- `kernel_guard.py`、`naming_guard.py`：clean。
- configure（core preset）：kernel 的負向編譯樣本照舊各自拒絕。
- `gyo_kernel_tests`、`gyo_kernel_tests_reversed`：538／538 通過（原有 519 案加 19 案）。
- 編譯時間（本機 Apple clang，單檔、各一次）：`ParamPackTests.cpp` 7.92 s（含 T12 的 256 個葉子）、`SignatureTests.cpp` 5.68 s、`ExecutorTests.cpp` 16.57 s。停止條件 2 的門檻是 10 倍，未觸及。

## 寫錯又改的（新案第一次跑）

- 測試裡的別名 `C` 和 `WorldTestSupport.hpp` 的 `C(...)` 撞名，改成 `AccessOf`；巨集參數裡的逗號包括號。
- T3 的 `UseNested` 兩次把「讀 X 的打包」和「寫 X 的 `ParamSet`」放在同一個簽名，照設計是 `SelfConflict`，是我的測試寫錯；改用不重疊的型別，另加 `NestedConflict` 守住「巢狀的 tuple 讀、外面的 set 寫」會被拒絕。
- T13 的期望算錯（log 在兩次加法之後寫），實際值 11、22 證明共用；改期望。
- 這三處都是新案在第一次通過之前的修正，沒有改任何既有判定。
