<!-- batch: old-architecture-target-v2 -->
# 合併前核准：Kernel SystemParam 打包（`v8-arch-gyo2-kernel-systemparam`）

更新：2026-12-13。**狀態：等合併前核准。合併要使用者另外說「合併」。** PR [yojinn-io/GYO-Engine#506](https://github.com/yojinn-io/GYO-Engine/pull/506)（draft，base `gyo2`）。宣告：[kernel-systemparam-declaration.zh-Hant.md](kernel-systemparam-declaration.zh-Hant.md) 修訂 1（2026-12-12 動工前核准：Q1～Q4＝A）。dev_log：[2026_12_12_gyo2_kernel_systemparam.zh-Hant.md](../../../dev_logs/2026_12_12_gyo2_kernel_systemparam.zh-Hant.md)。

要你看的有兩件：第 2 節「和宣告不同的地方」（行為不變，實作形狀變了），第 3 節「審查提出、要推翻已核准決定才能改的」（我建議三項都照舊）。

## 1. 做了什麼

Bevy 的三種打包，每一種都是一個參數（有自己的 `ParamTraits`），可以巢狀：

- `ParamTuple<P…>`：成員一起取；`Get<I>()` 和結構化綁定（`auto& [a, b] = pack;`）。
- 具名 struct：aggregate，欄位照順序列在 `using ParamFields = TypeList<…>;`（Q1＝A），可以有成員函式和不列的欄位；參考欄位是 `Rejection::Parameter`（S-2）。
- `ParamSet<P…>`：成員之間可以重疊（兩個 query 寫同一個 Component）；每個成員自己、整個 set 對其他參數照判 S-3；同一訊息 `M` 一讀一寫仍是 `SelfConflict`（Q4＝A）。

S-10、hook 的 `MessageReader`、observer 的 `ExclusiveWorld` 與 `On<E>` 都看「葉子」（打開所有打包之後的參數）；上限 16 只算頂層（Q2＝A）。程式只動 `ParamPacks.hpp`（新）、`SystemTraits.hpp`、`Kernel.hpp`，沒有動宣告第 4 節列為不碰的檔（`Params.hpp`、`Registry.*`、`Scheduler.cpp`、`Executor.cpp`、`World.cpp`），和 #498、#505 沒有程式重疊（Q3＝A）。

## 2. 和宣告不同的地方

外部行為（哪些簽名接受、哪些拒絕、拒絕的種類、交給排程的存取）和宣告修訂 1 相同。不同的是實作形狀，四處都來自審查：

1. **打包的事實怎麼給**（設計審查 S1）：宣告第 5.3 節寫「`ParamTraits` 只多一個成員『內部是否已有衝突』」。實作改成打包的 `ParamTraits` 列出 `Members`，`ParamSet` 另標 `overlapping`；「內部衝突」與「葉子」各由一個通用遞迴從 `Members` 算出。原本三處逐種分派，`SystemTraits.hpp` 要認識每一種打包。
2. **Q4＝A 的實作**（設計審查 S2）：宣告把「成員之間一讀一寫訊息 `M`」列成另一項 OR。實作不另立規則：`ParamSet` 的收斂只讓 Component 與 Resource 的寫蓋過讀，訊息的讀不收（`Covered<MessageRead>` 明寫為 `false`），讀與寫都留在 Contribution，由簽名原本的 S-3 拒絕。主會話轉來的三點核對：
   - 拒絕種類仍是 `Rejection::SelfConflict`，和宣告第 5.3 節、T16 寫的相同；包在 tuple 裡也一樣；兩個寫者照樣接受。
   - 直接守這條的是 PK-T16；突變 `pk-set-message-unjudged`（把訊息的讀加回收斂）由它殺。
   - 只影響「同一個 `ParamSet` 對同一個 `M` 有讀也有寫」的簽名，這種簽名改前改後都被拒絕。照 Bevy 放寬的 Component、Resource 部分沒有動（PK-T5、T11、T17、T18）。
3. **`sole`**（設計審查 N2）：宣告第 5.1 節寫打包的 `sole`＝false；實作的打包沒有 `sole`（S-10 只讀葉子的）。
4. **空打包不可移動**（純淨 Code Review 第 4 項，是錯誤）：`ParamTuple<>` 放在具名 struct 當欄位時，參考欄位的探測把它誤判成參考，回 `Rejection::Parameter`。先用 PK-T20 重現，再給打包加不可移動的底層 `Detail::Pinned`。剩下「沒有列任何欄位的具名 struct 當欄位」仍會被當成參考（它什麼都不持有，作者拿掉即可），寫在程式註解。

## 3. 審查提出、我建議不改的（改的話要推翻已核准的決定）

純淨 Code Review（Fable 5.2／high）有三項要推翻 Q1、Q2 或改宣告的拒絕種類才改得了。

**3.1 上限 16 包一層就繞過**（純淨審查第 6 項）
- 審查：`kMaxParameters` 只數外層，16×16＝256 個葉子也接受，看不出在保護什麼；建議改數葉子或拿掉。
- spec 的理由（B.4 第 5 點、B.6 風險 3）是 constexpr 與模板深度：兩個編譯器的預設不同，自我衝突檢查是 O(n²)。這個檢查會走過打包內的 Contribution，所以審查說得對：打包之後，16 不再限制 O(n²) 的 n。
- 建議照舊（Q2＝A），理由是實測：PK-T12（16 個 tuple × 16 個 `Res`＝256 個葉子）在本機 Apple clang 編譯 `ParamPackTests.cpp` 7.92 s，L1 三平台（含 MSVC）也編譯同一個案（結果見「驗證」）。真的有產品碰到深度上限時，作者拆打包即可；那時再看要不要改數葉子。

**3.2 具名 struct 的欄位改用成員指標列**（純淨審查第 4 項的替代）
- 審查：`ParamFields` 要把欄位型別再寫一次，參考欄位用 xvalue 代理偵測不直接；建議 `static constexpr auto kFields = std::tuple{&T::a, &T::b}`。
- 建議照舊（Q1＝A）：審查指出的錯誤已修（第 2 節第 4 點）。換寫法是作者面的 API 改變。

**3.3 打包的失敗都塌成 `Rejection::Parameter`**（純淨審查第 5 項）
- 審查：成員不是參數、順序不符、參考欄位等六種原因同一個 `Rejection`；建議加 `PackMember`、`PackFields`、`PackReferenceField` 之類。
- 建議照舊（宣告第 5.1、5.2 節定的是 `Parameter`）：`GYO_KERNEL_REJECT_PARAMETER` 的訊息已補上打包的條件（標記不變）。要細分的話列進第 4 節。

## 4. 待開卡清單（不擋合併）

| 項 | 出處 | 觸發條件 |
|---|---|---|
| 簽名本身當最外層的 `ParamTuple`：`ValidParamFacts` 從 `ParamTraits<ParamTuple<P…>>` 取事實，刪掉重複的 fold（Bevy `function_system.rs:1070`） | 設計審查 N4、純淨審查第 3 項 | 下一次改 `SystemTraits.hpp` 的 `CheckParams`／`ValidParamFacts` 時 |
| 讀寫配對放到 `Access` 的條目上，`SelfConflictT` 與 `CollapseT` 改泛型 | 純淨審查第 2 項 | 下一次在 `Access.hpp` 加有讀寫的存取種類時 |
| 打包的失敗原因細分成新的 `Rejection` | 純淨審查第 5 項（第 3.3 節） | 你決定要細分時；或第一個作者回報看不懂 `GYO_KERNEL_REJECT_PARAMETER` 時 |
| R-E4 的錯誤定位進到打包內（回報路徑或型別名） | 純淨審查第 7 項 | 下一次改 `SystemTraits.hpp` 的 `ResolveParams` 或 `Registry.cpp` 的 R-E4 訊息時 |
| 重看 Q4 B（`ParamSet` 能讀寫同一種訊息） | 宣告第 9.3 節 F-8 | 已登記在〈後續小事〉（gyo2 `b5d5085b7`），不另寫 |

## 驗證

細節見 dev_log。

- **本機**（Intel macOS，core 建置）：`gyo_kernel_tests`、`gyo_kernel_tests_reversed` 539／539（原 519 案＋PK-T1～T20）；`kernel_guard.py`、`naming_guard.py` clean；configure 的 kernel 負向編譯樣本照舊各自拒絕。
- **本機突變**（D184 範圍 A，`SystemTraits.hpp` 既有 11 條＋`pk-` 16 條）：27／27 killed（`014d4fea4`）；`557921019` 之後受影響的 2 條重跑 2／2 killed。過程中 5 條的判定改成「預期建置失敗」（突變讓測試登記的 System 在編譯期被拒），1 條的 `find` 跟著修正改寫；理由逐條在 dev_log。
- **Linux 完整重跑**：見第 5 節。
- **L1**：
  - `014d4fea4`：run 49006034777，windows-x64、macos-arm64 成功；linux-x64 的建置與測試成功，警告閘多出 2 條 GCC `-Wmissing-field-initializers`（`ParamPacks.hpp` 的 `Fetch` 省略了 `Pinned` 的初始值），已在 `557921019` 修掉（修前在 Linux 主機 Docker 用 g++-14 確認舊 2 條、新 0 條）。
  - `557921019`：run 49012431447，三平台都成功，CI gate 成功。PK-T12（256 個葉子）在三平台（含 MSVC）都編過（第 3.1 節）。
- **審查報告**（主 checkout `build/evidence/v8-arch-gyo2-kernel-systemparam/`）：
  - `design-review-c23083f47.md`：Opus 5.5／high。
  - `pure-review-fable-fd7f41a25.md`：Fable 5.2／high（使用者指定；之後 Fable 停用，這張卡不再開 Fable）。

## 5. Linux 完整重跑（D184）

主會話排的時段（主機空閒，P4 之前）：

- 範圍：`container_run.py plan --scope changed-files`，head `0dc1a10ac`，base `cb2cec071`（和 gyo2 的 merge base）：27 條、1 個目錄（`kernel/scripts/mutations.json`），和本機的範圍 A 相同。
- 資源：用一個 `docker` 替身讓 `docker info` 回報 4 CPU／8 GiB（其他呼叫原樣轉給真的 docker），工具因此只切 1 段：segment `gyo-mut-full-0dc1a10ac-0`，`--cpus 2.0 --memory 4g --network none`，只掛 named volume；seed 建置 `CMAKE_BUILD_PARALLEL_LEVEL=2`。和主會話條件不一樣的地方：seed 容器由工具以 `docker run --rm` 建立，沒有指定名稱（Docker 自動命名），而且要 clone 所以有網路；它跑完即刪。
- 結果：**VALID，27／27 killed**，survived 0、wrong_failure 0、stale 0。工具鏈 g++-14 14.2.0、cmake 3.31.6；每條約 167 s。`wait` 上限 3 h，沒有用到。
- 收尾：`clean` 後容器與 volume 都刪掉（`docker ps -a`／`volume ls` 以 label 查過）；別張卡的容器沒有碰。
- 證據：主 checkout `build/evidence/v8-arch-gyo2-kernel-systemparam/full-0dc1a10ac/`（`plan.json`、`run.json`、`summary.json`、`summary.txt`、各段 log）。

