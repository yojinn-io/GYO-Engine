<!-- batch: old-architecture-target-v2 -->
# 合併前核准：Kernel 同步點照淨結果套用（`v8-arch-gyo2-kernel-net-result`）

更新：2026-12-13。**狀態：K1～K5 完成（審查、修正一輪、L1、Linux 完整重跑），交使用者核准。合併要使用者另外說「合併」。**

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
| D-1 | 第 5.8 節、第 10 節第 6 點：`kConsistencyVersion` 從 1 加到 2 | **照宣告加了**（1→2，`ServerAuthorityStrategy.cpp:255`，附一行註解） | K1＋K2 時一度判「不加」並回報主會話：理由是「F-12 的前例不存在」「`Fingerprint::version` 是編碼的版本」。設計審查 B-1 指出這是錯的：使用者 2026-11-15 定「規則變了就把指紋的版本號加一」（HANDOFF `v8-arch-gyo2-hook-flush-not-in-plan-bump-versions`，F-13 那一批照做：`v8-arch-gyo2-spawn-reject`），2026-12-01 這個機制隨 Plan 指紋退場時寫明「兩端比對已搬到權威」（`-registry-fingerprint-approved`）。我只用 `git log -S` 查常數，漏了慣例本身。撤回，照已核准的宣告做，所以不再是偏差 |
| D-2 | 第 7.3 節：find 落在範圍的既有突變 70 個（相異 find 65） | 實數：以改動前的檔案、find 第一次出現的行落在 `:1047`～`:1232` 的 64 個（相異 find 40）；其中 20 個 find 仍在、語意相同，留；44 個改寫或併掉。範圍外另有 3 個對不上：`we-j32-spawn-before-despawn`（find 從第 2 步開頭跨到第 3、4 步）、`ks-s5-reject-not-read` 與 `kr-immediate-counts-rounds`（`Executor.cpp`，第 266 列的修正）；orchestration 目錄 2 個（`re-hook-spawn-lost`、`re-insert-before-spawn`） | 宣告的數法包含之後被別的批改到範圍外的突變；照宣告「實作時以改完後 find 的實際落點重數一次」 |
| D-3 | 第 7.3 節：退役清單 | 7 個併進另一個（兩個改動在新程式裡變成同一處、同一個替換）：`sr-key-no-recseq`→`we-j32-drop-recseq`、`sr-key-recseq-first`→`we-adv-insert-key-recseq-first`、`sr-same-emitter-cells-added`／`sr-two-emitters-cells-added`／`sr-range-cells-added`／`sr-cross-phase-cells-added`→`sr-dropped-cells-added`、`sr-both-applied`→`sr-keep-last`。併入的那一個的 `cases` 與 `expect` 合起兩邊的案例 | 舊程式在五條路各有一行，新程式只有一行（被丟的紀錄都經過同一處） |
| D-4 | 第 7.3 節：新增約 10 個 `net-` | 新增 10 個（其中 `net-taken-written`、`net-dropped-spawn-begins-identity` 是宣告沒列的）；宣告列的「走法用窗開始時的活著」「兩個記錄者改成照位置」兩件，分別是改寫後的 `sr-alive-before-despawn`、`sr-two-emitters-keep-first`（同一處、同一個替換），不重複立 | 不立重複的突變 |
| D-5 | 第 9.1 節第 266 列：照 KR 的 `relationshipsAfterChange`（`std::uint64_t*`）取值 | 把那個參數換成一個 struct `AfterChange`（關係的拒絕數與這次變更自己的 `RejectedSpawn` 理由），兩者都在變更本身套完、hook 輪之前填 | 兩個值同一個時點取，一個出口；`relationshipsAfterChange` 只有 `ImmediateFrom` 一個呼叫者 |

| D-6 | 第 7.3 節的 `net-` 清單 | 設計審查後拿掉 `net-ghost-notified`（和 `net-ghost-spawned` 效果相同），加 `net-cell-before-always`、`net-dropped-missing-not-counted`（N-2）與 `ks-s5-reject-read-after-rounds`（第 266 列的時點，S-2） | 設計審查 N-1、N-2、S-2 |
| D-7 | 第 5.5 節「第 2 步不動」、停止條件 1 | 第 2 步收 `rewired`（使用者 Q3）改讀每一格關係的淨結果：同一格的 Remove／Insert 依 (planPos, recSeq) 合起來，淨結果是拿掉、替換或覆寫成別的目標才算改過；只有插入且最後一筆指著現在的目標＝再插入同一個目標（R-1）。連帶刪除的規則本身（Q3、R-1、DI-KS 32）不變 | 純淨 Code Review 第 1 條（F-1）。主會話要求先重現：先 `Insert(ChildOf→Q)` 再 `Insert(ChildOf→P)`、同一窗 P 被刪時，C 活下來並記一筆 `RejectedRelationship`；淨結果相同的「只有 `Insert(ChildOf→P)`」C 跟著刪、0 筆——結果被已作廢的中間紀錄改變，違反 DI-KS 9（證據 `f1-repro.zh-Hant.md`、`f1-repro-output.txt`）。碰到停止條件 1，主會話判在本卡照 B 修（HANDOFF `v8-arch-gyo2-1213-498-f1-fix-in-card`）：只是讓第 2 步照已核准的 DI-KS 9 與 Q3 運作。只看最後一筆的 A 會把「先拿掉再掛回」也變成不連帶，推翻替換語意，不採 |

---

## 3. 判定的變更（改判定的檢證）

1. **`SkeletonTests.cpp` 的 `RecordsBothOrders` 那一案**：宣告第 7.2 節，動工前已同意。前後兩半一次改；新舊判定的 diff 在證據 `k2-changed-judgements.diff`。
2. **`SpawnRejectTests.cpp` 的「despawn and spawn of one id」**：判定不改，只改案名（LIM-10 的實例），突變 `ks-s8-sync-despawn-vs-zone-c-insert-dropped` 的 `cases` 跟著改。
3. **第 173 列的 5 條**：兩條 `td-adv-onremove-*` 的 `expect` 改成現在的值（`1/4`、`1/5`、`1/9`，基點就是，已重現）；`obs-unregistered-silent` 改 replace（不讀空指標）；`ks-diks15-code-without-text` 的 `expect` 兩種引號都收；`we-j12-fetch-side-effect` 的 `expect` 收 J-12 案例對稱的兩半（K5 在 gcc 容器重現：參數由右到左建構，停在 `Stamps<Mode>(1)->second == 3`；clang 由左到右，停在 Tag 那一半；守的都是「參數順序不改 stamp」）。
4. **改了 `expect` 或 `cases` 的既有突變**：`sr-dropped-made-alive` 少了 J-55 range-insert 那半邊（新程式碰不到），交新增的 `net-dropped-spawn-begins-identity`；`ks-s8-sync-despawn-vs-zone-c-insert-dropped` 同一案、斷言從 `CPos` 換成 `Tag`。五點在證據 `k3-retired-and-changed.md`。
5. **改寫的突變**：kernel 目錄 40 個、orchestration 目錄 2 個的 find 跟著新程式改寫，`expect` 命中原本的案例；其中 `we-j32-drop-recseq`、`sr-key-id-only`、`sr-allotter-collision-asserts` 三個的 `expect` 改成新的斷言字面（斷言的式子變了，命中的案例不變）。屬 `tests/common/mutation/README.md`「尋ねずに行い、事後に報告するもの」的範圍，列在 dev_log。
6. **K5 的 Linux 完整重跑後改 `expect` 的 2 條**：`hf-recseq-constant`（斷言從第 3～5 步的 `insertKey` 搬到 `NetOf` 的 `key(walk[i - 1]) != key(walk[i])`，守的都是 F.1 鍵唯一；find／replace 不動）；`we-j12-fetch-side-effect`（第 3 點）。兩條在本機 clang killed，前者在 Linux gcc 經 run_mutations killed，後者在 gcc 容器的重現輸出比對到新的 expect（沒有再經 run_mutations 跑）。
7. **F-1 的修正（D-7）**：新增的 4 案（`[kr-net-back-then-despawn]`、`[kr-net-replace-then-despawn]`、`[kr-net-last-decides]`、`[krg-net-detach-records]`）在修正前只有第一案失敗（先換到 Q 再換回 P：C 活著、拒絕 1，應為 C 被刪、拒絕 0；證據 `f1-fix-red.txt`），其餘三案在修正前後都通過，釘住現在的結果。Detach 型「先換到 Q 再換回 P」（D2）的拒絕紀錄數修正前後都是 1，和「只有再插入同一個 holder」相同（holder 的 despawn 拆開關係，之後那筆 Insert 遇到死掉的 holder 被拒）——沒有改判定。既有測試的判定都沒變。突變 `kr-same-parent-rewired` 的 find 跟著新程式改寫（replace 的意思不變）。本機第 2 步的突變 36/36（`kr-net-replace-as-same` 改過一次 find，見 dev_log），Linux gcc 36/36。

---

## 4. 審查與驗證

- **設計審查**（批次表〈每批的設計審查〉）：Opus／high，唯讀 general-purpose。blocker 1、should 3、nit 6。核心（`NetOf`、第 3～5 步、`AfterChange`）照宣告，推演沒找到邏輯錯。
  - B-1（D-1 的前提錯）：採，照宣告加一（第 2 節 D-1）。
  - S-1（條文還寫「結果不依 System 之間的記錄順序」）：採，DI-KS 9、spec F.2 開頭與兩張 Bevy 對照表改成「不依執行時的時序，依 (planPos, recSeq)；不衝突的 System 之間見 LIM-10」。
  - S-2（第 266 列的修正沒有突變）：採，`ks-s5-reject-read-after-rounds`。
  - S-3（待開卡清單）：採，第 5 節。〈後續小事〉`rebuild-batch-plan.zh-Hant.md:171` 的觸發條件寫法是主會話的檔，轉主會話。
  - N-1、N-2：採（D-6）。N-3：E-8 的標記改成 `[net-e8-step0-ghost-then-window-spawn]`（它守的是「第 0 步的幽靈不擋這一窗的生成」，不宣稱守 `spawnedHere`）。N-4：E-3 開著 observer 跑。N-5：spec 第 2 步改「第 0 步之後活著」；說明頁第 5 點補格的「替換」。N-6：不改（未量效能，列第 5 節）。
  - 宣告外的延伸一處：被連帶刪除的子 C，同一個記錄者先 `Insert(C)` 再 `SpawnWithId(C)` → Insert 丟棄並計數（E1 例外＋第 5.7 節），dev_log 記下。
- **純淨 Code Review**：Fable／high（`pure-code-reviewer`，機制級）。沒有阻擋級；中 4、中低 1、低 3。
  - 1（第 2 步的 `rewired` 讀原始紀錄，被淨結果作廢的 Insert 仍決定來源跟不跟著刪）：一度列為後續（停止條件 1）；主會話要求重現，確認「先換到別的目標再換回來」會留下該被連帶刪的子實體，判在本卡修（D-7、第 3 節第 7 點）。
  - 2（當場改的結果靠計數差與讀回診斷的最後一筆）：本卡不改；要 `ApplySync` 回傳它丟掉的東西，是 `ApplySync` 介面的變更。時點由 `[ks-s5-spawn-outcome-own-change]` 與新突變守。列第 5 節。
  - 3、5、6（`NetWorld` 是 `std::function` 的袋子、`NetOf` 一個迴圈做三件事、`Net` 前綴會讀成網路）：本卡不改。理由：改形狀或改名會讓 40 多個剛改寫的突變再改一次；行為與測試不變。列第 5 節。
  - 4（多個記錄者全丟 vs LIM-10 看登記順序，兩種立場）：兩者都是使用者的決定（N3＝A、查證一第二層＝A），不改；第 5 節記下這個不一致。
  - 7（Restore 的發出順序）：`[net-e16-restore]` 守，列第 5 節。
  - 8（測試整潔）：標記編號的一處隨 N-3 改；其餘不改。
- **L1**：K1＋K2 `43ef230b6` 三平台綠（run 48933720589）；審查修正後 `abe397c0c` 三平台綠（run 48946063213）；merge gyo2（含 #507 picking P3）後的 `9576d20a6` 三平台綠（run 48989621222）。F-1 修正後 `84925596f` 三平台綠（run 49005590584）。
- **突變**：本機 kernel 76/76、審查後 4/4、orchestration 6/6、rollback 1/1。Linux 完整重跑（gcc 14，`7c0420ba3`，5 段，經 12 CPU／24 GiB 的包裝程式）：505 個裡 504 killed、survived 0、wrong_failure 1（`hf-recseq-constant`：K1 把鍵唯一的斷言搬進 `NetOf`，expect 還寫 `insertKey`，K3 改寫時漏了；改 expect）。`ddf1dc1c3` 在 Linux 再跑這條與第 173 列的 `we-j12-fetch-side-effect`：前者 killed，後者 wrong_failure 並已重現原因、改 expect（見第 3 節第 3 點）。第 173 列的另外 3 條與 `ks-diks15` 在 gcc 上都 killed。

## 5. 待開卡清單（批次表〈後續的觸發與開卡〉第 1 項）

| # | 內容 | 出處 | 觸發條件（搜得到的形式） |
|---|---|---|---|
| F-2 | `ApplySync` 回傳它這次丟掉的生成與關係，`ApplyImmediateRecords` 不再讀計數差與診斷的最後一筆 | 純淨 Code Review 2 | 下一次在 `ApplySync` 加會記拒絕的一步，或改 `engine/ecs/kernel/src/Executor.cpp` 的 `ApplyImmediateRecords` |
| F-3 | `NetOf` 的形狀：`NetWorld` 改成純資料或模板、迴圈拆三段、`Net` 前綴改名；同步點成本的量測 | 純淨 Code Review 3、5、6；設計審查 N-6 | 第一次量同步點成本，或下一次改 `World.cpp` 的 `NetOf` |
| F-4 | 「多個記錄者全丟」與「LIM-10 看登記順序」兩種立場 | 純淨 Code Review 4 | LIM-10 解除（Despawn 加衝突邊）時 |
| F-5 | `Restore` 的發出順序（Despawn、Spawn、欄位差分）是走法的前提 | 純淨 Code Review 7 | 改 `engine/ecs/kernel/include/engine/kernel/Params.hpp` 的 `Restore` 發出紀錄的地方 |

已在本卡修正：F-1（第 2 步的 `rewired` 讀原始紀錄）→ D-7、第 3 節第 7 點。

已在〈後續小事〉的：N4「跟著消失」（已開卡）、5a 補回目標格、先 Insert 後 Spawn、第 267 列。
