# 合併前核准：Kernel 同步點照淨結果套用（`v8-arch-gyo2-kernel-net-result`）

更新：2026-12-12。**狀態：草稿，等審查（K5）之後交使用者核准。合併要使用者另外說「合併」。**

宣告：[kernel-net-result-declaration.zh-Hant.md](kernel-net-result-declaration.zh-Hant.md)（修訂 1，`b2fdeb601`；使用者 2026-12-12 動工前核准，HANDOFF `v8-arch-gyo2-1212-approve-498-start`）。dev_log：[2026_12_12_gyo2_kernel_net_result.zh-Hant.md](../../../dev_logs/2026_12_12_gyo2_kernel_net_result.zh-Hant.md)。PR：yojinn-io/GYO-Engine#498（draft，base `gyo2`）。

要你定的三件：

1. **第 1 節**：條文的最終文字（宣告第 6 節的草稿，已寫進各檔）。
2. **第 2 節**：和宣告的偏差。
3. **第 3 節**：判定的變更（改判定的檢證）——宣告第 7.2 節的 `SkeletonTests` 那一案（動工前已同意），加上第 173 列的突變。

---

## 1. 條文的最終文字

草稿在下列各處，文字照宣告第 6 節，實作之後補了實際的判定順序：

- `docs/architecture/target/kernel.zh-Hant.md`：DI-KS 9 加「每一次套用先取淨結果」一句；生成拒絕那一句改成「走到那一筆時 id 還活著」、「同一個記錄者留第一筆」限定在最後一筆 Despawn 之後；`:48`「對窗開始時不存在的 id」改「對走到那一筆時不存在的 id」；守衛補 `NetResultTests.cpp` 與突變 `net-`。
- `docs/architecture/plans/kernel/spec.zh-Hant.md`：F.2 開頭（同鍵的紀錄不論來自哪個 System 都取淨結果）、第 2 步之後加「淨化」一段、第 3～5 步改讀淨化的結果、「結果」段改寫；F-13 的判定點；K.3 第 4 項後半、第 12 項劃線加註。
- `docs/architecture/entity-store.md` DI 4：「inserts … tie by (planPos, recSeq)」改成淨結果的說法，加一行 amendment。
- `docs/architecture/target/world.zh-Hant.md`：despawn 那一句同 DI-KS 9。
- `docs/architecture/target/limits.zh-Hant.md`：新增 LIM-10（宣告第 5.9 節的三種情形與 Y 的那一種）。
- `docs/architecture/target/v2/system-contract-page.zh-Hant.md` 第 5 點：兩個反直覺結果拿掉，改寫成淨結果。

---

## 2. 和宣告的偏差

| # | 宣告 | 實作 | 理由 |
|---|---|---|---|
| D-1 | 第 5.8 節、第 10 節第 6 點：`kConsistencyVersion` 照 F-12 的前例從 1 加到 2 | 不加 | 查 git，`ServerAuthorityStrategy.cpp:255` 的 `kConsistencyVersion` 與策略的 `Version()` 自建立（`cf6947d6a`）以來沒改過，「F-12 的前例」不存在；`Fingerprint::version` 是編碼的版本（`Plan.hpp:20`～`:22`），Kernel 套用語意不是編碼。兩端 Kernel 版本不同由誰發現是另一件事。主會話 2026-12-12 收到回報 |
| D-2 | 第 7.3 節：find 落在範圍的既有突變 70 個（相異 find 65） | 實數：以改動前的檔案、find 第一次出現的行落在 `:1047`～`:1232` 的 64 個（相異 find 40）；其中 20 個 find 仍在、語意相同，留；44 個改寫或併掉。範圍外另有 3 個對不上：`we-j32-spawn-before-despawn`（find 從第 2 步開頭跨到第 3、4 步）、`ks-s5-reject-not-read` 與 `kr-immediate-counts-rounds`（`Executor.cpp`，第 266 列的修正）；orchestration 目錄 2 個（`re-hook-spawn-lost`、`re-insert-before-spawn`） | 宣告的數法包含之後被別的批改到範圍外的突變；照宣告「實作時以改完後 find 的實際落點重數一次」 |
| D-3 | 第 7.3 節：退役清單 | 7 個併進另一個（兩個改動在新程式裡變成同一處、同一個替換）：`sr-key-no-recseq`→`we-j32-drop-recseq`、`sr-key-recseq-first`→`we-adv-insert-key-recseq-first`、`sr-same-emitter-cells-added`／`sr-two-emitters-cells-added`／`sr-range-cells-added`／`sr-cross-phase-cells-added`→`sr-dropped-cells-added`、`sr-both-applied`→`sr-keep-last`。併入的那一個的 `cases` 與 `expect` 合起兩邊的案例 | 舊程式在五條路各有一行，新程式只有一行（被丟的紀錄都經過同一處） |
| D-4 | 第 7.3 節：新增約 10 個 `net-` | 新增 10 個（其中 `net-taken-written`、`net-dropped-spawn-begins-identity` 是宣告沒列的）；宣告列的「走法用窗開始時的活著」「兩個記錄者改成照位置」兩件，分別是改寫後的 `sr-alive-before-despawn`、`sr-two-emitters-keep-first`（同一處、同一個替換），不重複立 | 不立重複的突變 |
| D-5 | 第 9.1 節第 266 列：照 KR 的 `relationshipsAfterChange`（`std::uint64_t*`）取值 | 把那個參數換成一個 struct `AfterChange`（關係的拒絕數與這次變更自己的 `RejectedSpawn` 理由），兩者都在變更本身套完、hook 輪之前填 | 兩個值同一個時點取，一個出口；`relationshipsAfterChange` 只有 `ImmediateFrom` 一個呼叫者 |

（K5 的審查之後補。）

---

## 3. 判定的變更（改判定的檢證）

1. **`SkeletonTests.cpp` 的 `RecordsBothOrders` 那一案**：宣告第 7.2 節，動工前已同意。前後兩半一次改；新舊判定的 diff 在證據 `k2-changed-judgements.diff`。
2. **`SpawnRejectTests.cpp` 的「despawn and spawn of one id」**：判定不改，只改案名（LIM-10 的實例），突變 `ks-s8-sync-despawn-vs-zone-c-insert-dropped` 的 `cases` 跟著改。
3. **第 173 列的 5 條**：兩條 `td-adv-onremove-*` 的 `expect` 改成現在的值（`1/4`、`1/5`、`1/9`，基點就是，已重現）；`obs-unregistered-silent` 改 replace（不讀空指標）；`ks-diks15-code-without-text` 的 `expect` 兩種引號都收；`we-j12-fetch-side-effect` 不改（macOS 殺得到，gcc 在 Linux 完整重跑看）。
4. **改了 `expect` 或 `cases` 的既有突變**：`sr-dropped-made-alive` 少了 J-55 range-insert 那半邊（新程式碰不到），交新增的 `net-dropped-spawn-begins-identity`；`ks-s8-sync-despawn-vs-zone-c-insert-dropped` 同一案、斷言從 `CPos` 換成 `Tag`。五點在證據 `k3-retired-and-changed.md`。
5. **改寫的突變**：kernel 目錄 40 個、orchestration 目錄 2 個的 find 跟著新程式改寫，`expect` 命中原本的案例；其中 `we-j32-drop-recseq`、`sr-key-id-only`、`sr-allotter-collision-asserts` 三個的 `expect` 改成新的斷言字面（斷言的式子變了，命中的案例不變）。屬 `tests/common/mutation/README.md`「尋ねずに行い、事後に報告するもの」的範圍，列在 dev_log。

---

## 4. 審查與驗證

（K5 之後補。）
