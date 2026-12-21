<!-- batch: 2026_12_12_gyo2_kernel_systemparam -->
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

## 純淨 Code Review（Fable 5.2／high，`pure-code-reviewer`，對象 `57c689aba..fd7f41a25` 的五個程式檔）

使用者指定這批的純淨 Code Review 用 Fable（HANDOFF `v8-arch-gyo2-1212-approve-506-start`）。prompt 只寫範圍。結論：無阻擋級；報告存檔：主 checkout `build/evidence/v8-arch-gyo2-kernel-systemparam/pure-review-fable-fd7f41a25.md`。處理：

| 項 | 指出 | 處理 |
|---|---|---|
| 1 | S-3 拆成「`ParamSet` 有損的 Contribution」＋「`HiddenConflictT` 補回」，用 `overlapping` 接；建議每個節點自己回答 `selfConflict` | 不採納。這個形狀是設計審查 S1、S2 剛收斂出來的；建議的形狀要在 set 那一層再寫一次訊息讀寫規則（S2 拿掉的那條）。擔心的「新打包忘了標 `overlapping`」：打包只由 Engine 定義，新增時會帶自己的測試，不為誤用加守衛 |
| 2 | 讀寫配對寫兩份；訊息的例外靠「少寫一個特化」表達 | 部分採納：`Covered<MessageRead>` 寫成明確的 `false` 特化並註明理由。把配對放到 `Access` 的條目上要改 `Access.hpp`，超出這批，列後續候選 |
| 3 | 簽名本身不是 Composite 的節點，`ParamFacts`／`ValidParamFacts`／`PackFacts` 重複 fold | 同設計審查 N4，這批不做，列後續候選 |
| 4 | 具名 struct 的參考欄位用 xvalue 代理偵測，前提「參數都不可移動」對空打包不成立，空打包當欄位會被誤判 | **錯誤，採納**。照「重現→失敗的測試→修正」：先加 PK-T20（具名套具名、`ParamTuple<>` 當欄位、tuple 套在 set 裡，實際執行 `Fetch`），編譯以 `GYO_KERNEL_REJECT_PARAMETER` 失敗；修正：`PackSlots` 最後加不可複製、不可移動的底層 `Detail::Pinned`，`ParamTuple<>` 也不可移動。剩下「沒有列任何欄位的具名 struct 當欄位」仍會被當成參考（它什麼都不持有，作者拿掉即可），寫在註解。改用成員指標列欄位＝推翻 Q1＝A，不做 |
| 5 | 打包的各種失敗都是 `Rejection::Parameter`，訊息誤導 | 部分採納：`GYO_KERNEL_REJECT_PARAMETER` 的訊息補上打包的條件（標記不變）。加新的 `Rejection` 種類會改宣告（Q1 的拒絕種類），不做，列後續候選 |
| 6 | `kMaxParameters` 只數外層，看不出在保護什麼 | 不做：Q2＝A 是使用者核准的；16 是 spec B.4 第 5 點、B.6 風險 3 的既有上限（呼叫路徑的展開）。合併前核准頁列出這個意見 |
| 7 | R-E4 的錯誤定位只到外層位置 | 列後續候選 |
| 8 | `ParamSet` 與 `ParamTuple` 是同一資料型別；`ParamSet<>` 用 `static_assert` | 不做：兩個名字照 Bevy，差別（成員可重疊、沒有結構化綁定）是有意的 |
| 9 | 零碎整潔 | 採納：`ParamPack` concept 同時要求 `overlapping`。其他（bool 模板參數、`UniqueT` 搬到 `TypeList.hpp`、hook／observer 謂詞重複、`ExclusiveWorld` 兩種辨識）不做：不影響正確性，或屬既有程式 |
| 10 | 測試：巢狀 `Fetch` 沒有實例化、缺具名套具名與空打包當欄位、間接 include 等 | 採納：PK-T20；`ParamPackTests.cpp` 補 `<algorithm>`、`<optional>`、`<utility>`。`SameAccess` 手列欄位（`AccessSet` 沒有 `==`，改它要動 `Registry.hpp`）、`run != nullptr` 的寫法不做 |

修正後：`gyo_kernel_tests`、`gyo_kernel_tests_reversed` 539／539 通過；`kernel_guard.py`、`naming_guard.py` clean；configure 的負向編譯樣本照舊各自拒絕。新突變 `pk-empty-pack-moves`（拿掉 `Pinned`；預期建置失敗、訊息含 `GYO_KERNEL_REJECT_PARAMETER`）。
- 突變（範圍 A，27 條＝既有 11＋`pk-` 16）：26 條 killed；`pk-set-message-unjudged` build_failed——第 2 項把 `Covered<MessageRead>` 寫成明確特化後，這條突變仍是「另加一個特化」，成了重複定義。改成把那個 `false` 特化換成蓋過的版本，單獨重跑 killed（PK-T16）。合計 27／27 killed；之後重建 539／539（正序、反序）。

## L1

- `014d4fea4`（run 49006034777）：windows-x64、macos-arm64 成功；linux-x64 的建置與測試成功，但警告閘失敗：`ParamPacks.hpp:188`、`:197` 兩條 GCC `-Wmissing-field-initializers`——`Fetch` 的大括號省略了最後的底層 `Pinned`（本機 Apple clang 不警告）。修正：兩個 `Fetch` 明寫 `{}` 給 `Pinned`。
- 修正前在 Linux 主機的 Docker（`docker --context gyo-linux`，映像 `gyo-linux-toolchain:df-78d82e7e3e43`，`g++-14` 14.2.0；檔案用 tar 從 stdin 送入，不 bind mount，`--rm`）用真的標頭編一個實例化 `TupleTraits`／`SetTraits` 的 `Fetch` 的翻譯單元：舊寫法 2 條 `-Wmissing-field-initializers`（和 CI 一致），新寫法 0 條。另一個只模仿形狀的最小探針，舊寫法也不警告，重現不了，所以不當證據。
- 修正後 `pk-empty-pack-moves` 原本的改法（拿掉 `Pinned` 底層）會因多出的 `{}` 成為別的編譯錯誤，改成「`Pinned` 可移動」（同樣讓空打包可移動），連同 `find` 在 `Fetch` 旁的 `pk-tuple-no-access` 單獨重跑：2／2 killed；其他 `pk-`／`SystemTraits.hpp` 突變的 `find` 逐條確認仍唯一。
- `557921019`（run 49012431447）：三平台成功，CI gate 成功。

## Linux 完整重跑（D184）

- `container_run.py`（changed-files，`cb2cec071..0dc1a10ac`）：27 條，1 段（`docker info` 經替身回報 4 CPU／8 GiB → segment 2 CPU／4g、`--network none`）。**VALID，27／27 killed**。證據：主 checkout `build/evidence/v8-arch-gyo2-kernel-systemparam/full-0dc1a10ac/`。
- 和主會話條件不一樣的地方：seed 容器由工具以 `docker run --rm` 建立，沒有名稱、有網路（要 clone），跑完即刪。`clean` 後以 label 查過容器與 volume 都已刪除。
- 規則對照：前一張卡（picking P3 的 dev_log）記過「`start` 照主機大小分配資源」；這次先讀 `start` 的分配程式（`docker info` 的 NCPU／MemTotal）再用替身限制，分配結果在跑之前用 `docker inspect` 確認過。

## 合併前跟上 gyo2（使用者已說「合併」，#498、#509 先合進 gyo2）

- `git merge origin/gyo2`（`c69e0ee4f`）：兩處衝突。`tests/common/kernel/CMakeLists.txt` 兩邊各加一個測試檔，兩個都留（`ParamPackTests.cpp`、`NetResultTests.cpp`）。`kernel/scripts/mutations.json` 用三方比對合併：description 兩邊都只在結尾加一段，依序接上；突變清單以 gyo2 為主（#498 新增、改寫、併掉 7 條），再放入本卡的 16 條 `pk-` 與 2 條改過的既有突變（兩邊沒有改同一條）。合併後 783 條，`find` 在合併後的樹上全部唯一；`find` 落在本卡改過的檔上的仍是那 27 條，#498 沒有帶進新的。
- 本機 `test` preset：`ctest -L "cpu|shader"` 325／325 通過。
- 本機突變（那 27 條，core 建置）：27／27 killed。

