# 2026-12-12 Kernel 同步點照淨結果套用（`v8-arch-gyo2-kernel-net-result`）

Owner：「任務卡」Kernel 同步點淨結果（GYO2 重建主會話開出，回報主會話）。分支 `claude/gyo2-kernel-net-result-449edd`，PR #498（開向 `gyo2`）。宣告：[kernel-net-result-declaration.zh-Hant.md](../architecture/target/v2/kernel-net-result-declaration.zh-Hant.md) 修訂 1（`b2fdeb601`）。使用者 2026-12-12 核准動工（「A，下一件」＝全部照推薦，HANDOFF `v8-arch-gyo2-1212-approve-498-start`）。實作者 Opus 5.5／high（本卡）。

## K1、K2：淨化一段、第 3～5 步改讀；新案例與改判定（2026-12-12）

### 前提

1. 動工前 fetch＋merge `origin/gyo2`（`ec6dc363e`，merge `eb24782cd`）；`engine/ecs`、`tests/common/kernel` 和宣告的程式依據 `dda1308d4` 相同，宣告的行號仍對。
2. 基點沒有在本機另跑：`gyo2` 最新的全量 CI（`5c2293bbd`）三平台綠。

### 做了什麼

- `engine/ecs/kernel/src/World.cpp`：新增 `NetOf`（匿名 namespace），照宣告第 5.2～5.4 節的 E1～E5 與 F-13 判定順序，走每個實體的 Spawn／Despawn／Insert／Remove，產出第 3 步要拿掉的格、第 4 步的拒絕與要生成的（bundle 要略過的格）、第 5 步每格一筆、`DroppedMissingEntity` 的增量。`phase` 在第 2 步之前記下「有紀錄的實體在第 2 步之前活不活著」（E1；被連帶刪除、自己沒有 Despawn 的起點是不存在）；第 2 步一行不動；第 3～5 步改讀 `NetOf` 的結果，第 5 步不再自己分組取最後一筆，也不再判實體存不存在（走法已經判過）。
- 第 266 列（`ImmediateOutcome::rejected` 把 hook 輪也算進去）：照 AGENTS §2-5，先寫重現案 `[ks-s5-spawn-outcome-own-change]`（`ImmediateChangeTests.cpp`），修正前實跑失敗——當場生成 8 被接受、它的 OnAdd hook 在 hook 輪生成活著的 1 被拒，回傳值錯報 `spawn 8 IdAlive`（證據 `k1-266-repro-before-fix.txt`）。修法：`WorldExecutor::ApplyImmediateRecords` 的 `relationshipsAfterChange` 換成 `AfterChange`（關係的拒絕數與這次變更自己的 `RejectedSpawn` 理由），在變更本身套完、hook 輪之前填；`ImmediateFrom` 讀它。
- 新測試檔 `tests/common/kernel/NetResultTests.cpp`（`gyo_kernel_tests`）：宣告第 7.1 節的 C-1～C-11、E-1～E-16、L-1。用一個照腳本記錄的 System（`Play<W>`，每一筆帶「第幾次 Run 記」），hook 與 observer 寫 log。
- 第 7.2 節改判定：`SkeletonTests.cpp` 的 `RecordsBothOrders` 那一案前後兩半一次改（案名、註解、判定；加 Armor、Shield 的 hook 斷言「沒有通知」）。五點照宣告第 7.2 節，diff 在證據 `k2-changed-judgements.diff`。
- 第 7.1 節末：`SpawnRejectTests.cpp` 的「despawn and spawn of one id」改案名與註解（LIM-10 的實例），同一個變更把突變 `ks-s8-sync-despawn-vs-zone-c-insert-dropped` 的 `cases` 改成新案名；判定不改。

### 發現

- **觀察者與 hook 的先後**：新案例第一次跑有三案失敗，都是我寫的期待字串把先後寫反（Remove 時 observer 在 OnRemove hook 之前，Add 時 hook 在 observer 之前）。這是 Kernel 既有的順序（DI-KS 9），不是本批的改動；改期待值。
- **沒有預期外的改判定**（停止條件 3）：`kernel.*`、`authority.*`、`rollback.*`、`net.*`、`object_fps_pvp.*` 的 cpu 標籤 99 項全綠（第一次 5 項 Not Run／Failed 是執行檔沒建，補建後重跑通過）。既有案例沒有一個因為淨結果而改判定，只有宣告列的 `SkeletonTests` 那一案。
- **`kConsistencyVersion` 不加**（宣告第 5.8 節與第 10 節第 6 點寫「照 F-12 的前例加一」）：查 git，`ServerAuthorityStrategy.cpp:255` 的 `kConsistencyVersion` 與策略的 `Version()` 自建立（`cf6947d6a`）以來都沒改過，「F-12 的前例」不存在（決策頁 `:388` 的說法沒有出處）。而且 `Fingerprint::version` 是**編碼**的版本（`Plan.hpp:20`～`:22`：「a change of encoding never passes for a change of content」），Kernel 套用語意不是指紋的編碼也不是策略的版本；拿它標會把兩件事混在一起。兩端跑不同 Kernel 版本由誰發現，是另一個問題，不在本卡。照「現在正確的做法」不加，回報主會話。
- 改動之後 `find` 對不上的突變 47 個（K3 處理）。

### 驗證

- 本機 macOS（arm64，`test` preset）：`gyo_kernel_tests` 545 案全綠、`gyo_kernel_skeleton_tests` 8 案全綠；ctest `-L cpu -R '^(kernel|authority|rollback|net|object_fps_pvp)\.'` 99 項全綠。輸出在主 checkout `build/evidence/v8-arch-gyo2-kernel-net-result/`（`k1-*`）。
- L1、突變、審查：未跑（K3、K5）。
