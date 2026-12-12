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
- ~~**`kConsistencyVersion` 不加**~~（K5 撤回，見 K5 一節）：當時以 git 查不到常數改過、`Fingerprint::version` 是編碼的版本為由不加。
- 改動之後 `find` 對不上的突變 47 個（K3 處理）。

### 驗證

- 本機 macOS（arm64，`test` preset）：`gyo_kernel_tests` 545 案全綠、`gyo_kernel_skeleton_tests` 8 案全綠；ctest `-L cpu -R '^(kernel|authority|rollback|net|object_fps_pvp)\.'` 99 項全綠。輸出在主 checkout `build/evidence/v8-arch-gyo2-kernel-net-result/`（`k1-*`）。
- L1、突變、審查：未跑（K3、K5）。

## K3：突變（2026-12-12）

### 做了什麼

- **重數**：以改動前的 `World.cpp`、find 第一次出現的行落在 `:1047`～`:1232` 的是 64 個（相異 find 40；宣告的 70／65 含之後被別的批改到範圍外的）。20 個 find 仍在、語意相同，留；其餘對不上的連同範圍外的共 47 個：`we-j32-spawn-before-despawn`（find 從第 2 步跨到第 3、4 步）、`Executor.cpp` 的 2 個（第 266 列）、44 個範圍內的。orchestration 目錄另有 2 個（`re-hook-spawn-lost`、`re-insert-before-spawn`）。
- **改寫**：kernel 目錄 40 個、orchestration 2 個的 find 改到淨化（`NetOf`）與第 3～5 步的新寫法；`what` 加「find rewritten by v8-arch-gyo2-kernel-net-result: 理由」。
- **退役（併入）7 個**：新程式裡兩個改動變成同一處、同一個替換的，併進一個，`cases` 與 `expect` 合起兩邊（清單在證據 `k3-retired-and-changed.md`，目錄的 description 也寫了）。
- **新增 `net-` 10 個**：宣告第 7.3 節列的 10 件裡 8 件（「走法用窗開始時的活著」「兩個記錄者照位置」就是改寫後的 `sr-alive-before-despawn`、`sr-two-emitters-keep-first`，不重複立），另加 `net-taken-written`（bundle 的格最後是 Remove 照樣寫）與 `net-dropped-spawn-begins-identity`（見下）。
- **第 173 列的 5 條**：兩條 `td-adv-onremove-*` 先重現（實值 `1/4`、`1/5`、`1/9`，基點就是），`expect` 跟著改；`obs-unregistered-silent` 的 replace 改成不讀空指標（原本 SIGSEGV）；`ks-diks15-code-without-text` 的 `expect` 兩種引號都收（推斷 gcc 在 UTF-8 locale 寫 ‘DE5’）；`we-j12-fetch-side-effect` 在 macOS clang 殺得到。後兩條的 gcc 在 K5 的 Linux 完整重跑看，沒有加 `platforms`。

### 發現

- 第一次本機跑 kernel 75 個：69 殺、6 個 wrong_failure。兩條 `td-adv` 與 `obs-unregistered-silent` 是第 173 列本來的；另外三個是改寫造成的：
  - `we-j32-spawn-before-despawn`：我原本拿掉走法 Despawn 的 `who = Who::Nobody`，留下「身分是生成的、`spawn` 是空」的狀態，跑出 W-1 而不是原本的案例。改成「每個實體的 Despawn 排在它其他紀錄之後走」，就是舊突變「生成先於刪除」的意思。
  - `sr-dropped-made-alive`：被丟的那一筆 `MakeAlive`，在新程式裡碰不到「對被丟的 id 的 Insert」——走法在第 4 步之前就判了那筆 Insert 沒有身分。這半邊（J-55 range-insert）交給新的 `net-dropped-spawn-begins-identity`（被丟的生成在走法裡開始身分），原突變留另外三個訊息。改判定五點寫在證據。
  - `ks-s8-sync-despawn-vs-zone-c-insert-dropped`：同一案仍殺，失敗的斷言從 `CPos` 換成 `Tag`（走法照紀錄在 Despawn 結束舊的 60，跳過的第 2 步留下舊格），`expect` 跟著改。
- 修完 8 個再跑：8/8。

### 驗證

- 本機 macOS（arm64）：kernel 76/76（第一次 69/75，修後 8/8，含新增的 1 個）、orchestration 6/6、rollback 1/1。證據 `k3-*`。
- ctest 的 guard、`mutation.runner`、naming、entity_store 24 項全綠（`gyo_entity_store_tests` 第一次 Not Run 是沒建，建後通過）。
- Linux 完整重跑：未跑（K5）。

## K4：條文與文件（2026-12-12）

### 做了什麼

照宣告第 6 節的草稿寫進各檔（最終文字在合併前核准時定）：

- `kernel.zh-Hant.md` DI-KS 9：加「每一次套用先取淨結果」一句；生成拒絕那一句改成「走到那一筆時 id 還活著」，「同一個記錄者留第一筆」限定在最後一筆 Despawn 之後；`:48` 改「對走到那一筆時不存在的 id」；守衛補 `NetResultTests.cpp` 與 `net-`。
- `spec.zh-Hant.md`：F.2 開頭、第 2 步之後的「淨化」一段、第 3～5 步、「結果」段；F-13；K.3 第 4 項後半與第 12 項劃線加註。
- `entity-store.md` DI 4（英文）：淨結果的說法與一行 amendment。
- `world.zh-Hant.md`、`system-contract-page.zh-Hant.md` 第 5 點、`limits.zh-Hant.md` LIM-10。
- 合併前核准頁 `kernel-net-result-merge-approval.zh-Hant.md`（草稿；審查結果 K5 之後補）。

### 發現

- `git grep` 舊說法（「生成勝出」「窗開始時不存在」）：剩下的在 kernel 的 HANDOFF、`rebuild-diagram-review.zh-Hant.md`、宣告本身與研究頁，都是當時的紀錄，不改。

## K5：審查與修正（2026-12-12）

### 做了什麼

- 跟上 gyo2（fetch＋merge `origin/gyo2`，`eb7626a69`；沒有碰到 Kernel 的檔）。
- 設計審查（Opus／high）與純淨 Code Review（Fable／high，`pure-code-reviewer`）並行，處理對照在核准頁第 4 節。
- **撤回 K1 的 D-1**：`kConsistencyVersion` 照宣告 1→2。設計審查 B-1 指出 11-15 的慣例（HANDOFF `v8-arch-gyo2-hook-flush-not-in-plan-bump-versions`）與 12-01 的「兩端比對已搬到權威」；我只查了常數的 git 歷史，沒查慣例本身，前提是錯的。
- 條文：S-1（「結果不依 System 之間的記錄順序」那句舊話）、N-5。
- 突變：加 `ks-s5-reject-read-after-rounds`（S-2）、`net-cell-before-always`、`net-dropped-missing-not-counted`（N-2）；拿掉 `net-ghost-notified`（N-1）。
- 測試：E-8 的標記改名（N-3）；E-3 開著 observer（N-4）。
- 核准頁補待開卡清單（第 5 節，F-1～F-5）。

### 發現

- 設計審查推演出一處宣告規則的延伸、宣告沒寫成實例：被連帶刪除的子 C，同一個記錄者先 `Insert(C)` 再 `SpawnWithId(C)` → Insert 丟棄並計數（今天會落在新的 C 上）。是 E1 例外＋第 5.7 節的直接結果，不另外處理。
- 純淨 Code Review 1：第 2 步的 `rewired` 讀原始紀錄，被淨結果作廢的 `Insert ChildOf` 仍讓子實體不跟著父被刪。要改連帶刪除的規則（停止條件 1），本卡不改，列待開卡 F-1。

### 驗證

- 本機 macOS（arm64）：全部重建 0 error；ctest `-L cpu -R '^(kernel|authority|rollback|net|object_fps_pvp)\.'` 99/99；審查後的突變 4/4（`ks-s5-reject-read-after-rounds`、`net-cell-before-always`、`net-dropped-missing-not-counted`、`net-ghost-spawned`，證據 `k5-review-mutants.txt`）。
- L1：`abe397c0c` 三平台綠（run 48946063213）。`22fb99b3a` 的 run 48943402441 被這一次取代（cancelled）。
- Linux 完整重跑（D184 範圍 A）：`container_run.py plan --scope changed-files`，`b91ce04eb..abe397c0c` 505 個（kernel 417、authority 70、orchestration 6、rollback 1、trace 11）。**未跑**：主機上別張卡的容器在跑（先是 pr488，之後是同步差分卡的 6 段），排在它們之後。
