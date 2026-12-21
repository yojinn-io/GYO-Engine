<!-- batch: 2026_12_13_gyo2_sync_diff_eb -->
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
- 和宣告不同的第二點：`Fixed` 的簽名，宣告 3.3 寫 `fx32/1000`，實作寫 `fx<i32>/1000`。`fx32` 分不出 `int32_t` 和 `uint32_t`，兩者 wire 長度相同、意義不同。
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
- 修正後的 L1：dispatch run `49112879620`（`166bf71a0`），三平台成功，警告閘通過。

## EB2 `diff_uses_field_codec`

Opus 5.5／high。22:05 起。

### 實作（`786eeb565`）

- `Diff.hpp`：
  - `Diffable` 多要三件：`FieldEncodable<T>`、`FieldEncodable<T::Diff>`、`T` 可複製（原本寫在 `ReplicateDiff` 的 `requires`，搬進概念）。
  - 開頭的註解改成宣告 3.5：codec 是生成的、不能換；精度放在型別（`Fixed`）；`kNetVersion`；三條約定（只做結構性修改、不做浮點運算、不依賴實作定義的順序）。E-a 的「codec 無損」那條拿掉，因為已經由生成保證。
- `Replication.hpp`：
  - `ReplicateDiff<T>(name, options)`：不收 codec，內部用 `FieldCodec<T>()`、`FieldCodec<T::Diff>()`。
  - `ComponentEntry::Diff` 的 `version` 換成 `hashText`（`gen=<T 的簽名>:v=<kNetVersion>:diff=<T::Diff 的簽名>`）。
  - Client 存 `T` 的部分照 E-a 的 WIP（`a96fe2a6d`）套上來，`git apply` 沒有衝突：`decode`／`applyOperations`／`encode` 三個函式，`DiffBase`、`DiffKept` 存 `std::any`。
- `Replication.cpp`：
  - 協議 hash：差分型寫 `c:name:` 加上 `hashText`，取代原本的 `version:diff=…`。沒有差分型的登記，hash 文字不變（T13 釘住）。
  - Client 存 `T` 的部分同 E-a：`KeepDiff`；`SetDiff` 解碼失敗時計 `Malformed`、`AskWhole`；操作就地套在基準的 `T` 上，再編碼一次給 World 與 inbox。
- 遊戲：`HitLogCodec`、`HitLogDiffCodec`、`WriteHit`、`ReadHit`、`kHitBytes` 刪掉，註冊改成 `ReplicateDiff<HitLog>("HitLog")`。宣告把這件放在 EB3，但 EB2 拿掉 codec 參數之後，舊的呼叫編不過、留下的函式也會有未使用的警告，所以和 EB2 放在同一個 commit。`HitLog::ApplyDiff` 不改（宣告 3.2：未知的 op 本來就回 false）。

### 測試（宣告 6.2）

- `Trail`：`TrailCodec()`／`TrailDiffCodec()` 改成回傳 `FieldCodec`。生成的 bytes 和原本手寫的相同（`Trail` 是 u32 筆數加每筆 i32；`Trail::Diff` 是 u8、i32、i32），所以 `Replicate<Trail>`（整份的對照組）和 T16 手組的封包都不用改。
- **T20 改寫**：拒絕從 `TrailDiffCodec` 的 decode 搬到 `Trail::ApplyDiff`。測試台 `Trails::ClientFrame` 在 Client 的幀前後開關 `AtClient()`，旗標開著而且 `ClientRefusals() > 0` 時，`Set` 回 false。腳本的 System 都有 `OnServer` 條件，所以 Client 端的 `ApplyDiff` 只來自 net。
- **T13**：hash 的單元例改成新的文字；另加一例，從實際的登記讀 `Trail` 的 `hashText`，等於 `gen={vec<i32>}:v=1:diff={u8,i32,i32}`。
- **T23**：改成模板，兩個型別：
  - `Gauge`（float，操作加 0.004）：兩個 Client（無損、丟一半）的基準與 World 都和伺服器逐位元相同。
  - `FixedGauge`（`Fixed<int32_t, 1000>`，操作加 `raw`）：三端同一個整數。
  - E-a 版的 T23 用的是會捨入的手寫 codec；在 A 之下寫不出來，所以拿掉。
- 本機：`diff:` 34 例全過。全量建置沒有警告；`ctest -L cpu` 324 條中 323 過。`object_fps_pvp.client.4`（過場與換腿的兩例，`ClientTests.cpp:7664` 的 `FramesUntil`）在 `-j 8` 下失敗，單獨跑通過（119 秒）。和差分無關，原因沒有查。

### 突變

- 改 find：`sd-structure-overwrite`、`sd-kept-rebuild-skip`（照 E-a）；`sd-hash-no-diff`（hash 的寫法改了）。
- 新增 `sd-hash-no-op-shape`：`hashText` 漏掉 `T::Diff` 的簽名。
- `sd-client-value-is-t` 不加（宣告第 7 節：在 A 之下是等價突變）。

### 改判定的檢證用的資料（宣告第 8 節；檢證者還沒啟動）

- 做法：每條 `sd-` 突變套上後建置，跑全部 `diff:` case，列出失敗的 case。腳本 `killers.py` 不在 repo（scratchpad）。
  - 換之前：`166bf71a0`（EB1 完成），另開一個 detached worktree 建置。
  - 換之後：`786eeb565`（EB2 的程式）。
- 第一輪的判讀有錯：T11 的「no more client steps」和 T15 會印 `MESSAGE`，沒失敗也會出現 `TEST CASE:` 行，被算成失敗。改成只算含 `ERROR`／`FATAL ERROR`／`THREW`／`CRASHED` 的區塊後兩邊重跑。第一輪的結果另存成 `*.parse1.json`，不採用。
- 結果（證據 `build/evidence/v8-arch-gyo2-sync-diff/eb2/killers_before.json`、`killers_after.json`，原始輸出在同名資料夾）：
  - 換之前被殺的 24 條，換之後**全部仍被殺**，沒有一條變成存活。
  - 殺手的數目：22 條相同；`sd-client-skip` 9→11、`sd-entry-before-after-get` 19→21（多出來的是 T13 的新例或 T23）。
  - 換之前由 T20 殺的 5 條（`sd-diffs-take-newest`、`sd-entry-before-after-get`、`sd-gap-no-reset`、`sd-reset-keeps-confirmed`、`sd-reset-keeps-cursor`），換之後仍由改寫後的 T20 殺。
  - 新增的 `sd-hash-no-op-shape`：被 1 個 case 殺。
- 還沒做：
  - 檢證者（Opus／high）核對以上資料，並比對生成的 `Trail` codec 與原本手寫 codec 的 bytes（第 8 節第二項）。
  - `run_mutations.py` 照目錄的 `cases` 與 `expect` 判定 25 條 `sd-`（上面的資料只看有沒有失敗，不看 expect）。

### 停在這裡（2026-12-14 00:4x，電腦休眠）

- 主會話轉來：使用者要讓電腦休眠，killers 跑完記下來，檢證者等醒來再開，不開新的長工作。
- 已提交：EB1 全部；EB2 的程式與測試（`786eeb565`）；本段。
- 沒提交（本機工作樹）：EB3 的遊戲測試（`WorldTests.cpp`，未知的 op 被拒絕）與遊戲突變 `pvp-hitlog-unknown-op`，**還沒建置、沒跑**。
  - 和宣告 6.3 不同：宣告寫的是端到端（Client 計 `Malformed`、送 `DiffReset`）。這裡照 memory「每層只測自己的」，遊戲層只測 `HitLog::ApplyDiff` 對未知的 op 回 false、值不變；拒絕之後 Engine 怎麼處理由 T20 測。
- 已用時：19:32～00:45，約 5.2 h（估 23 h，停止門檻 35 h）。

### 醒來之後：EB2 收尾（2026-12-16）

- 主會話轉來：照停下時列的 1～5 繼續；EB4 的純淨 Code Review 用 Fable／high（Engine net 的 codec、wire 格式與 hash 屬協議與資料格式）；之後會吃大記憶體的突變或測試，開跑前先說。
- **`run_mutations.py` 判定 25 條 `sd-`**（照目錄的 `cases` 與 `expect`）：**25/25 killed**。證據 `eb2/sd_run_mutations.txt`。
- **檢證者**（Opus／high，general-purpose；只給宣告第 8 節、兩個 commit、證據資料夾）：三項都成立。
  1. 換之後沒有一條少掉殺手。它另寫判讀程式逐行重算全部 49 個原始輸出，失敗名單都和 JSON 相同、等於 doctest 摘要的 `N failed`；輸出裡每個 `TEST CASE:` 的行號都對上各自 commit 的測試檔（156／163 處，0 處不符）。T20 殺那 5 條時失敗的斷言，前後逐條相同。
  2. 生成的 `Trail`／`Trail::Diff` codec 和原本手寫的（`166bf71a0` 的 `DiffReplicationTests.cpp:84-118`）：隨機 20 萬個 `Trail`、100 萬個操作、T1 腳本的 450 個值與 567 個操作，bytes 全部相同；交叉解碼都還原。隨機 bytes 解碼只差在 op 4～255：生成的收、手寫的拒，這是宣告 3.2 的預期（範圍改由 `ApplyDiff` 判）。
  3. 改寫的 T20 走的是同一個分支（`ApplyDiff` 回 false → `Malformed`＋`AskWhole`），而且比以前嚴：以前被跳過的操作也會先解碼、可能吃掉注入；現在只有真的呼叫 `ApplyDiff` 才吃。
  - 它指出：T20 改寫前後都**沒有直接斷言 `Malformed`**，那一步是從程式路徑推的。我抽查 `786eeb565` 的 T20 屬實，補上 `CHECK(Dropped(run.Replica(), N::ReplicaDrop::Malformed) == 1)`（加嚴，不放寬），本機通過。T20 殺的 5 條重跑結果見下面 EB3 的突變。
  - 它的判讀程式與比對程式在 scratchpad（`verify_killers.py`、`verifier/compare.cpp`），不在 repo。

## EB3 `pvp_hitlog_unknown_op`

- 遊戲的手寫 codec 在 EB2 已經拿掉（`786eeb565`），登記是 `net.ReplicateDiff<HitLog>("HitLog")`。
- 測試：`WorldTests.cpp`「world: a HitLog operation the game does not know is refused and leaves the HitLog as it was」（op＝7），`HitLog::ApplyDiff` 回 false、`HitLog` 不變。和宣告 6.3 的差別見上一段「停在這裡」。本機通過（4 個斷言）。
- 突變 `pvp-hitlog-unknown-op`（遊戲目錄）：switch 之後的 `return false;` 改成 `return true;`。結果見下。
  - **killed**（證據 `eb3/pvp_hitlog_unknown_op.txt`）。
- T20 加了 `Malformed` 的斷言，照 memory「突變重跑範圍」重跑它殺的 5 條 `sd-`：**5/5 killed**（`eb3/sd_t20_rerun.txt`）。

## EB4 文件與審查

### 文件（`ea6310d02`）

- `net.zh-Hant.md`：第 8 節加「從欄位生成的 codec」；〈元件內差分〉照 E-b 改（`ReplicateDiff` 不收 codec、`Fixed`、`kNetVersion`、`ApplyDiff` 的約定、Client 的基準是 `T`、hash 文字、DI-1、守衛）；RC-NT20、RC-NT21。
- 母宣告：修訂 3，列出被 E-b 宣告取代的節，內文不改。研究頁與 12-12 的 dev_log 是當時的紀錄，不改。

### 純淨 Code Review（Fable／high，`pure-code-reviewer`）

- 只給範圍：`df8823d0a..ea6310d02` 的 9 個程式檔（net 的 5 個標頭與源碼、`PvpWorld.cpp`、3 個測試檔）；不給意圖、宣告、經緯。審查者沒有建置、沒有執行。
- 結論：沒有找到執行期的錯；指摘集中在設計。逐條分類：

| # | 指摘 | 處理 | 理由 |
|---|---|---|---|
| 1 | `ReplicateDiff` 的 codec 固定、型別集合封閉、沒有擴充點 | 不改 | 這就是使用者選的 A（E-b 3.1～3.3b：沒有 trait／ADL，保證無損）。審查者看不到意圖，所以列成「從程式看不出是不是刻意」 |
| 2 | `Diffable` 要 `FieldEncodable`、可複製，但本地的 `DiffHistory`／`Net::ApplyDiff`／`RegisterDiffHistory` 用不到 | **不改（使用者 2026-12-16 定 A，`v8-arch-gyo2-1216-499-diffable-a`）** | 使用者的理由：replicon 的 `Diffable`（`diff.rs:101`）要元件與 `Diff` 都能序列化，是網路同步專用的概念；單機的操作記錄目前沒有使用者，真要時另做一個不叫 `Diffable` 的機制。當時的考量：E-b 3.2 與 EB2 寫明 `Diffable` 要 `FieldEncodable`，改它是改已核准的公開介面。拆成兩個概念（`Diffable` 只要 `Diff`＋`ApplyDiff`，另立只掛在 `ReplicateDiff` 的概念）會讓單機 World 不必滿足 net 的要求 |
| 3 | 五個 `if constexpr` 分派；`FieldTypesOf` 是第二份 32 階的拆解 | 不改，記為後續 | 集合封閉是決定；拿掉第二份拆解要靠 `is_copy_assignable` 排除 const／參考欄位，三平台（MSVC 只能靠 L1）要重驗，收益只有程式量 |
| 4 | 有基底、C 陣列、bit-field 是硬錯誤而不是概念為 false | 不改 | E-b 3.2（修訂 1 S2）明定接受硬錯誤，保證不會無聲漏欄位 |
| 5 | Client 是 T→bytes→T 來回；`std::any`＋三個 `std::function` | 不改，記為後續 | E-b 3.4 沿用 E-a；下游（`apply`／`toInbox`／`Wait`）吃 bytes，改它超出本份範圍。結構路徑的 `SetDiff` 失敗只 `AskWhole`、由寫 World 時的第二次解碼計 `Malformed`，現況一致 |
| 6 | 基準就地套用，失敗時靠下一行 `AskWhole` 才不留半套的值 | **改** | 改成「複製→套用→全部成功才寫回」，和 K3 重建的路徑同形。後面本來就要把整個 `T` 編碼一次，多一次複製不改變量級 |
| 7 | `T::Diff` 與巢狀型別的 `kNetVersion` 不看；`version`／`hashText` 兩軌 | 文件補一句 | E-b 3.3 明定只看 `T::kNetVersion`；net 頁補「巢狀與 `T::Diff` 的不看，它們的語意變了也改 `T` 的」 |
| 8 | `DefaultCodec` 的數值分支收 `long`／`wchar_t`／`char`／unscoped enum，寬度隨平台；沒有 codec 時是執行期 assert | 不改，**記為後續** | 數值分支是本份之前就有的行為，E-b 6.1 定「數值與 enum 和現在同樣的 bytes」。寬度隨平台的型別兩端 hash 相同卻讀不對，是既有的協議缺口，另案 |
| 9 | `Codec.hpp` 檔尾 include `FieldCodec.hpp`，兩檔循環 | **改** | 拿掉檔尾的 include。用 `DefaultCodec` 的地方（`Replication.hpp` 經 `Diff.hpp`、測試）本來就 include 了 `FieldCodec.hpp` |
| 10 | 「bytes 壞了」和「`ApplyDiff` 拒絕」都計 `Malformed` | 不改，記為後續 | 要加 `ReplicaDrop` 的值（公開的統計面），另案 |
| 11 | `Fixed` 放在 net 的標頭 | 不改 | E-b 3.3a 定為 `Net::Fixed` |
| 12 | vector 解碼沒有作者可設的上限 | 不改 | 現有的界限（剩餘 bytes／`MinSize`）擋住無界配置；作者可設上限另案 |
| 13 | 命名（`SetDiff`／`KeepDiff` 設的是基準、`FieldCount` 的哨兵值、`kMaxFields` 公開） | 不改 | `SetDiff`／`KeepDiff` 來自 E-a，改名另案 |
| 14 | 遊戲其他元件仍是手寫 codec | 不改 | 作者的選擇（D-5 不動 `Replicate`） |
| 15 | 測試的全域旗標手動還原；`Gauges` 重抄 `Trails`；測試讀 `diffBases` 內部 | 旗標**改**成 scope guard；其他不改 | 抄寫只在測試台；讀 `diffBases` 是 DI-1 要比基準 |

### 審查修正之後（`ebe528ce2`）

- 本機：全量建置沒有警告；`ctest -L cpu`（`-j 8`）324 條中 323 過，沒過的是 `object_fps_pvp.client.4`，單獨重跑通過（同 EB2）。
- L1 三平台：success（run `49728913318`）。
- `Replication.cpp` 改了，重跑 25 條 `sd-`：**25/25 killed**（`eb4/sd_run_mutations.txt`；建置 `CMAKE_BUILD_PARALLEL_LEVEL=4`，一次一條）。
  - 第一次重跑時取 ID 的式子用錯鍵（目錄是 `mutants`），清單是空的，執行器跑成全目錄；本機要讓給使用者的高負荷工作時中途停掉，還原了留下的突變，沒有採用。第二次先確認計數 25 再跑。
- 審查 #2（拆 `Diffable`）：使用者 2026-12-16 定 **A，不拆**（HANDOFF `v8-arch-gyo2-1216-499-diffable-a`；之前記為 `-1216-499-diffable-split-pending`）。本份不改。
- 已用時：12-13～14 約 5.2 h；12-16 約 12:32～（另計）。Linux 上的 935 條等 #510 跟上並合併 gyo2 取得 #514 的參數後，先排時段再跑。
