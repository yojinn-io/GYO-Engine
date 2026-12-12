# 2026-12-12 Kernel SystemParam 打包（`v8-arch-gyo2-kernel-systemparam`）

Owner：「任務卡」Kernel SystemParam 打包（GYO2 重建主會話 `local_cb825af5` 開出）。分支 `claude/gyo2-kernel-systemparam-cd60d5`，PR #506。宣告：`docs/architecture/target/v2/kernel-systemparam-declaration.zh-Hant.md` 修訂 1。

## 前提

1. 使用者 2026-12-12：「Q1～Q4 全選 A，核准動工，下一件（這個地方的 code review 才是真的需要用 fable 的地方）」（HANDOFF `v8-arch-gyo2-1212-approve-506-start`）。範圍＝宣告修訂 1（`9025d942a`），估時 19 h（16～23）。
2. 動工前 fetch＋merge `origin/gyo2`（merge `cc5cdc59f`，含 #496、#497）；merge 沒有動到 `engine/ecs/kernel` 與 `tests/common/kernel`。

## 做了什麼

- 新標頭 `engine/ecs/kernel/include/engine/kernel/ParamPacks.hpp`：`ParamTuple`、`ParamSet`（共用 `Detail::PackSlots`，每個成員一個以索引區分的 aggregate 底層，`Get<I>()` 也在這裡）、具名 struct 的 `ParamTraits`（單層 `requires { typename T::ParamFields; }` 的部分特化；traits 繼承 tuple 的，只換 `Fetch`）。三種打包的 `ParamTraits` 都列出 `Members`，`ParamSet` 另標 `overlapping`；「什麼是打包」只看這一處（`Detail::ParamPack`）。葉子展開 `Detail::LeavesOf`／`LeavesOfList` 是一個通用遞迴。`ParamSet` 的收斂 `Detail::Collapse`：Component 與 Resource 的寫蓋過同鍵的讀、每項一次；訊息的讀不收。結構化綁定的 `std::tuple_size`／`std::tuple_element` 用限定名在全域特化，沒有打開 `namespace std`（naming 守衛 N1）。
- 具名 struct 的判法：清單的成員全是參數、`T` 是 aggregate、`T{成員的 prvalue…}` 成立、沒有一個位置能從 xvalue 初始化（參考欄位，S-2）。用 `if constexpr` 的 constexpr 函式加 `std::conditional_t` 選特化，不用複雜約束的部分特化（spec B.6 風險 4）。`ParamTuple`、`ParamSet` 成員不合法時也一樣只給 `valid = false`。
- `SystemTraits.hpp`：「打包裡藏起來的衝突」`Detail::HiddenConflictT`，只讀 `ParamTraits` 的 `Members` 與 `overlapping`，不認識具體的打包：`overlapping` 的打包（`ParamSet`）對每個成員單獨做 S-3，所有打包都往成員遞迴。`CheckParams` 在 S-3 多 OR 它。Q4（同一訊息一讀一寫）不另立規則：收斂不收訊息的讀，讀與寫留在 Contribution，由簽名原本的 S-3 拒絕；兩個寫者照樣去重放行。S-10 改數葉子；hook 的 `MessageReader`、observer 的 `ExclusiveWorld` 與 `On<E>` 改看葉子；`GYO_KERNEL_REJECT_TOO_MANY` 的訊息指向三種打包（標記不變）。打包沒有 `sole`（S-10 只讀葉子的）。
- 測試 `tests/common/kernel/ParamPackTests.cpp`：`PK-T1`～`PK-T19`，訊息帶 `[pk-tN]`。
- 突變：`pk-` 15 條；`rs-j10-exclusive-world-not-alone` 的 find 跟著 S-10 改看葉子更新（判定不變）。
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

## 設計審查（Opus／high，唯讀，對象 `c23083f47`）

結論「要改（小）」，無 blocker。報告存檔：主 checkout `build/evidence/v8-arch-gyo2-kernel-systemparam/design-review-c23083f47.md`。處理：

| 項 | 指出 | 處理 |
|---|---|---|
| S1 | 「什麼是打包」分派了三次（`ParamTraits`、`PackLeavesT`、`HiddenConflictT`），`SystemTraits.hpp` 認識每一種打包 | 採納（審查推薦的 A）：打包的 `ParamTraits` 列 `Members`、`overlapping`；`LeavesT` 與 `HiddenConflictT` 各一個通用遞迴，刪掉逐種特化與 `AnyHiddenConflictT` |
| S2 | 收斂把訊息的讀收進寫，又另寫 `MessageReadAndWriteT` 找回來 | 採納：收斂不收訊息的讀，刪 `MessageReadAndWriteT`；PK-T16 不變仍通過 |
| S3 | 實作偏離宣告第 5.3 節（「`ParamTraits` 多一個旗標」），只記在 dev_log | S1 後回到宣告的方向：打包的事實都由 `ParamTraits` 給出（`Members`、`overlapping`），沒有另外的分派 |
| N1 | `LeavesOfListT` 與 `ListLeavesT` 重複 | 採納：只留 `Detail::LeavesOfList` |
| N2 | `PackFacts::sole` 沒人讀 | 採納：刪掉；PK-T1 讀 `sole` 的那一行一起刪（打包不再有這個成員；S-10 的判定由 PK-T6、T19 守） |
| N3 | 具名 struct 的 traits 與 tuple 的逐字相同 | 採納：`NamedTraitsOf` 繼承 `TupleTraits`，只換 `Fetch` |
| N4 | 簽名本身就是最外層的 tuple（Bevy `function_system.rs:1070`） | 這批不做：`ValidParamFacts` 和打包的 facts 各算一次是重複，但改它要動整條檢查路徑，超出這批範圍；列為考慮過、沒做 |
| N5 | `Get` 寫兩份 | 採納：放進 `PackSlots` |

重構後：`gyo_kernel_tests` 正序與亂序（seed 7）538／538 通過；`kernel_guard.py`、`naming_guard.py` clean；configure 的負向編譯樣本照舊各自拒絕。

## 突變（D184 範圍 A，本機 `python3 -B tests/common/mutation/run_mutations.py`，core 建置）

- 範圍：`SystemTraits.hpp` 既有 11 條（`rs-sample-*`、`rs-j10-*`、`rs-j11-*`、`rs-j13-condition-write-allowed`、`rs-adv-assert-member-removed`、`cv-value-not-passed`）＋ `pk-` 15 條。
- 第一次（重構前，`c23083f47`）：25 條中 22 條 killed；`pk-set-no-dedupe`、`pk-set-read-not-covered`、`pk-set-members-judged` 是 build_failed——突變讓測試登記的 System（PK-T11 等）在編譯期被 `GYO_KERNEL_REJECT_SELF_CONFLICT` 拒絕，整支建置失敗，沒有走到測試。這是正當的偵測，判定方式改成「預期建置失敗、訊息含 `GYO_KERNEL_REJECT_SELF_CONFLICT`」（和既有 `rs-j11-self-conflict-off` 同一種）。
- 重構後：26 條中 25 條 killed；`pk-tuple-leaves-closed`（打包被當成葉子）變成 build_failed：打包沒有 `sole` 以後，S-10 讀到打包的 `sole` 就編不過。判定改成預期建置失敗、訊息含 `sole`，單獨重跑 killed。合計 26／26 killed。
- `pk-set-message-unjudged`（把訊息的讀加回 `ParamSet` 的收斂）由 PK-T16 殺（`[pk-t16]`）。`pk-hidden-not-recursed`（巢狀打包裡的隱藏衝突不往下找）是重構後新增，由 PK-T5／T17 殺。
- 跑完 `git status` 只有本批自己的改動（執行器逐條還原檔案）；之後重建，`gyo_kernel_tests` 與 `gyo_kernel_tests_reversed` 538／538 通過。
- 寫錯又改的：第一次用 `python3 -I -B` 啟動執行器，`-I` 不把腳本目錄放進 `sys.path`，`find_replace` 載不到；改用 `python3 -B`。

## 和宣告不同的地方（合併前核准頁照抄）

外部行為（哪些簽名接受、哪些拒絕、拒絕的種類、交給排程的存取）都和宣告修訂 1 相同；不同的是實作的形狀：

1. **打包的事實怎麼給**：宣告第 5.3 節寫「`ParamTraits` 只多一個成員『內部是否已有衝突』」。實作改成打包的 `ParamTraits` 列出 `Members`，`ParamSet` 另標 `overlapping`；「內部衝突」與「葉子」由 `SystemTraits.hpp`／`ParamPacks.hpp` 各一個通用遞迴從 `Members` 算出。理由：設計審查 S1（原本三處逐種分派）。
2. **Q4＝A 的實作**：宣告第 5.3 節第 3 點把「成員之間一讀一寫訊息 `M`」列成另一項 OR。實作不另立規則：`ParamSet` 的收斂只讓 Component 與 Resource 的寫蓋過讀，訊息的讀不收，於是 `MessageRead<M>` 與 `MessageWrite<M>` 都留在 Contribution，由簽名原本的 S-3 拒絕。理由：設計審查 S2（原本先收掉再另外找回來）。核對主會話轉來的三點：
   - (a) `ParamSet<MessageReader<M>, MessageWriter<M>>` 仍被拒絕，種類是 `Rejection::SelfConflict`（`GYO_KERNEL_REJECT_SELF_CONFLICT`）。宣告第 5.3 節第 3 點與第 7 節 T16 寫的也是 `SelfConflict`，沒有變。包在 tuple 裡（`ParamSet<ParamTuple<MessageReader<M>>, MessageWriter<M>>`）一樣是 `SelfConflict`；兩個成員都寫 `M` 照樣接受。
   - (b) 直接守這條的測試：`PK-T16: in a ParamSet one member may not read a message another writes; two writers may share it`（`tests/common/kernel/ParamPackTests.cpp`，三個斷言帶 `[pk-t16]`）。突變 `pk-set-message-unjudged`（把訊息的讀加回收斂）由它殺。
   - (c) 「訊息的讀不收」只影響含同一 `M` 讀與寫的 `ParamSet`，而這種簽名改前改後都被拒絕；只讀 `M`、兩個讀者（去重成一個讀）、兩個寫者（去重成一個寫）的 Contribution 都和改前相同。Component 與 Resource 的收斂沒有動，照 Bevy 放寬的部分（成員之間一讀一寫同一 Component、兩個寫者、`ResMut` 與 `Res`）照舊接受：PK-T5（`SetReadWrite`、`SetWritesTwice`、`SetResources`）、PK-T11、PK-T17、PK-T18 通過。
3. **`sole`**：宣告第 5.1 節寫打包的 `sole`＝false。實作的打包沒有 `sole` 成員（S-10 只讀葉子的 `sole`，打包的值沒有人讀；設計審查 N2）。
4. **具名 struct 的 traits** 繼承 tuple 的，只換 `Fetch`（設計審查 N3）；宣告沒寫到這層，行為相同。

