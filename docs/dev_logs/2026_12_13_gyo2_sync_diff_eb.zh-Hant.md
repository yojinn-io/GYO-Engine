# 2026-12-13 同步差分 E-b：Engine 從型別的欄位生成無損 codec（`v8-arch-gyo2-sync-diff`）

Owner：任務卡「同步差分」（主會話開）。分支 `claude/gyo2-sync-diff-eb`（從 `4b83f8933` 開，還沒開 PR）。作者 Opus 5.5／high。宣告：[net-sync-diff-eb-declaration.zh-Hant.md](../architecture/target/v2/net-sync-diff-eb-declaration.zh-Hant.md)（修訂 1，`df8823d0a`）。

## 前提

1. 動工前核准：使用者 2026-12-13 核准 E-b 宣告，原話「核准」，對象 `df8823d0a`（HANDOFF `v8-arch-gyo2-1213-approve-499-eb`）。E-b 內選 A（HANDOFF `v8-arch-gyo2-1213-499-eb-a`）。
2. 主會話的指示：照宣告從 EB1 開始；估時約 23 h，超過 35 h 停；四批都 Opus／high；`HitLog` 用到的型別只要有一個平台做不到就停；`std::optional` 先在 EB1 做三平台確認；每批完成時 dev_log 和相關突變一起提交；實作完先通知主會話（轉 #510）；Linux 上 935 條等 #510 跟上後才跑，開跑前先找主會話排時段。
3. E-a 的 WIP 在本機分支 `claude/gyo2-sync-diff-ea`（`a96fe2a6d`，沒建置、沒推送），EB2 從那裡搬 Client 存 `T` 的部分。
4. 起算：2026-12-13 19:32（收到核准）。

## EB1 `field_codec`

Opus 5.5／high。19:32～22:05，約 2.5 h（估 10～13 h）。

### 欄位數的確認（停止條件，宣告第 9 節）

- 取欄位數的寫法：`AnyField`（`template <class U> operator U&() const&&`）試 `T{AnyField...}`，取能初始化的最大個數。Boost.PFR 本機沒有原始碼，照標準用法自己寫（宣告第 11 節）。
- 先用小程式在三個編譯器上試同一組型別。`Hit 3 Log 1 Opt 3 Nest 4 Derived 3 CArr 4 One 1`：
  - Apple clang（本機）、GCC 14.2（`gyo-linux` 的 toolchain image，不 bind mount，原始碼從 stdin 傳進去）結果相同。
  - `Opt`（`optional<int>`、`optional<string>`、`int`）是 3，`std::optional` 沒有歧義。
  - `Derived`（空基底＋2 個 int）多數一個、`CArr`（`int[3]`＋int）多數一個：和宣告 3.2 寫的一樣，之後在結構化綁定那一步變成硬錯誤。
- MSVC：沒有本機環境，靠 L1（dispatch run `49103199591`）。windows-x64 的 331 條測試全過，含 `net.fieldcodec`（有 `optional` 成員的 aggregate 來回）。
- 結論：`HitLog` 用到的型別（固定寬度整數、enum class、vector、aggregate）和 `optional` 在三個平台都做得到，沒碰到停止條件，表上的列一列都沒拿掉。

### 實作

- `engine/modules/net/include/engine/net/FieldCodec.hpp`（新）：
  - 取欄位數；1～32 個欄位的結構化綁定（`ApplyFields`）與宣告型別（`FieldTypesOf`）。兩者都是 32 個分支，用腳本生成後放進檔案。
  - `FieldEncodable`：宣告 3.2 的表，分派順序照表（數與 enum → string → vector → array → optional → Fixed → aggregate）。欄位是 const 或參考時概念為假（`decltype` 保留成員的宣告型別）。
  - `MinSize`：vector 的個數上限用 `count > Remaining() / MinSize<E>()`，先拒絕再配置。最小長度 0 的元素概念為假。
  - 簽名：`{u64,u64,u8}`、`vec<…>`、`arr<…;N>`、`opt<…>`、`str`、`b`、`f32`、`f64`、`fx<i32>/1000`。enum 寫成底層整數。
  - `NetVersionOf<T>`（`T::kNetVersion`，預設 1）、`FieldHashText<T>`（`簽名:v=版本`，EB2 給 `ReplicateDiff` 的 hash 用）。
  - `Fixed<I, Scale>`：`From(float)` 四捨五入（遠離 0）、飽和到 `I`、NaN 給 0；`Value()` 回 float。
  - `FieldCodec<T>()`：`version` 是 `FieldHashText` 的 FNV-1a 摺成 32 位元。
- 和宣告不同的一點：宣告 3.3 只寫「簽名進 hash 文字」，沒寫 `Replicate<T>` 的路徑。`Replicate` 的 hash 只取 codec 的 `version`（`Replication.cpp`），所以生成的 codec 若 `version` 固定是 1，改欄位形狀時 hash 不變。因此把 `FieldHashText` 的 hash 放進 `version`。`Codec` 不加欄位：試過加 `signature`，既有的 `{enc, dec, 1}` 在 clang 和 GCC 的 `-Wextra` 都會報 `-Wmissing-field-initializers`。
- `Codec.hpp`：`DefaultCodec` 搬進 `FieldCodec.hpp`（要用到上面的型別）。數與 enum 照舊（`version` 1）；`FieldEncodable` 的 aggregate 給 `FieldCodec`；其他給空函式，照舊由作者給。`Codec.hpp` 最後 include `FieldCodec.hpp`，原本的使用者不用改 include。
- `Replication.hpp`：`Replicate` 與 `ResourceOptions` 的註解改成「數、enum 或 `FieldEncodable` 的 aggregate」。

### 測試（宣告 6.1）

- `tests/common/net/FieldCodecTests.cpp`（新，`net.fieldcodec`，cpu）10 例：
  - 每種型別來回逐位元相同（NaN 的 payload、`-0.0`、subnormal、`-inf`、內含 `\0` 的字串）；再編一次得到同樣的 bytes。
  - wire 的位元組：`HitLog` 現在的手寫 codec 寫出的也是這些 bytes。
  - 拒絕：vector 的個數超過剩下的 bytes、字串長度超過剩下的 bytes、optional 的旗標不是 0/1、bool 不是 0/1、任何位置截斷。
  - 簽名跟著形狀走：改名不變、換順序會變、vector 和 array 不同、`Fixed` 的 scale 不同就不同。`kNetVersion` 進 hash 文字與 `version`。
  - 1、2、31、32 個欄位可來回；33 個概念為假。
  - 不可生成的型別（指標、`unordered_map`、`map`、`pair`、`vector<bool>`、`char`、`wchar_t`、非 enum class、private 成員、有建構子、空 aggregate、const 成員、參考成員、最小長度 0 的元素）概念為假。
  - `Fixed` 的捨入、飽和、NaN；`DefaultCodec` 對 aggregate、數、非 enum class 的 enum、沒有 codec 的型別。
- 硬錯誤的兩種（C 陣列成員、有基底類別）不寫成測試：compile_fail 樣本（`tests/common/support/ExpectStaticAssert.cmake`）只判定帶標記的 `static_assert`，這兩種是結構化綁定失敗，沒有標記。寫在標頭的註解。
- 本機（Mac，`build/target/_build/test`）：全量建置沒有警告，`ctest -L cpu` 324 條全過。

### 突變

- `net_mutations.json` 加 13 條 `fc-`（宣告第 7 節估約 10 條）：vector 個數上限、optional 旗標、字串長度、浮點經過運算、aggregate 忽略欄位的失敗、簽名漏欄位、vector 的簽名、enum 的簽名、`kNetVersion` 不進 hash、`Fixed` 的 scale 不進簽名、`Fixed` 截斷、`DefaultCodec` 不給 aggregate、最小長度 0 的元素（`expect_build_failure`）。
- 第一輪 12/13 被殺。`fc-vector-count-bound` 存活：
  - 原因：原本的案例是 `Log` 的個數 `0xFFFFFFFF`。拿掉上限之後，macOS 真的配置了約 96 GB（記憶體壓縮，峰值 RSS 39 GB，跑了 6.5 分鐘），之後解碼失敗，照樣「拒絕」。測試量的是「最後拒絕」，量不到「配置之前就拒絕」。
  - 跑這一條之前，我沒預料到它會吃這麼多記憶體，事前沒有提醒。
  - 修正：改成每個元素 64 KiB 的 vector，個數 `0xFFFFFFFF` 等於 2^48 bytes，超過三個平台的使用者位址空間，先配置就會立刻 `bad_alloc`。拿掉原本 `Log` 的那個案例。
  - 改後被殺（`THREW exception: "std::bad_alloc"`，峰值 RSS 約 1 GB，是編譯程序）。13/13。
- 證據：`build/evidence/v8-arch-gyo2-sync-diff/eb1/fc_mutations.txt`（第一輪）。
- 每條突變都要重編整個 `gyo_net_tests`（`Codec.hpp` include `FieldCodec.hpp`），一條約 7 分鐘。

### L1

- dispatch run `49103199591`（`aa71b1f5f`）：linux-x64、macos-arm64 成功；windows-x64 的測試 331 條全過，但警告閘失敗：新增 8 個 C4189。
  - 位置：`FieldTypesOf` 的結構化綁定只出現在 `decltype` 裡，MSVC 當成沒用到。
  - 修正：各分支加上 `(void)fN`。不用 `[[maybe_unused]]`，避免它套在結構化綁定上時各編譯器的差異。
- 修正後的 L1：（待填）
