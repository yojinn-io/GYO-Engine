# 2026-11-29 Kernel 的通用 Relationship（`v8-arch-gyo2-kernel-relationship-general`，krg）

Owner：Kernel（GYO2 主會話開的任務卡）。分支 `claude/gyo2-kernel-relationship-general`（開向 `gyo2`，PR #387）。宣告第 11 節分配的模型／檔位：第 0 步 Opus／medium、第 1～3 步 Opus／high、第 4 步（本紀錄、條文、A/B）Opus／medium（第 4 步實際是 Opus 5.5）；宣告的敵對式檢查 Opus／high、脈絡分離。

## 為什麼

使用者 2026-11-29 定背包的 U2 (a)：實體之間的關係由 Kernel 提供，而且是通用機制、不只為背包（HANDOFF `v8-arch-gyo2-inventory-u2-kernel-relationship`）。KR（11-23）只做了 Kernel 自帶的 `ChildOf`／`Children`，通用入口只定形、內部寫死 `ChildOf`（KR 的 RC 27 (b)）。本批開放通用入口，讓遊戲用同一套機制宣告 `ItemIn{holder, slot}` 這類自己的關係。同日的原則：「GYO的關係，不定義內容，只提供機制」（`v8-arch-gyo2-relationship-mechanism-only`）。

## 經過與結論

宣告：[kernel-relationship-general-declaration.zh-Hant.md](../architecture/target/v2/kernel-relationship-general-declaration.zh-Hant.md)。

| 修訂 | 內容 | 檢查／決定 |
|---|---|---|
| 0（7be8aa04） | 照卡片寫 | Opus／high、脈絡分離：blocker 3、should 15、nit 11，全部採用 |
| 1（7677bb0d） | 多種關係的先後改照 Bevy（先 `Despawn` 再 `Detach`）；一對一用「本階段新增」判；新 Q4、Q5、Q6；Q3 建議改 (B) | — |
| 2（ea949fdf） | Q1 (A) 新的取代舊的；Q2 (B) Registry 指紋不收關係表 | 使用者 side chat |
| 3（f25fa2e3） | Q3 (B) net 另開一批、Q4 (A) 編譯期拒、Q5 (A) 型別上宣告、Q6 交給遊戲；P15 | 使用者 side chat；動工前核准「#387 核准，動工」（主會話） |
| 4（第 4 步） | 補實作結果：字面、三點解讀、表外案例與突變、A/B | 本紀錄 |

## 做了什麼

- **型別上的宣告（Q5 (A)）**：來源型別 `R` 帶 `static constexpr RelationshipKind kRelationship{.source, .target, .onTargetDespawn, .sources}` 與 `static EntityId TargetOf(const R&)`（概念 `RelationshipSource<R>`）；`OnTargetDespawn::Detach`（預設）／`Despawn`，`SourcesPerTarget::Many`（預設）／`One`。目標側固定是 `RelationshipTarget<R>`（固定寬度、只讀），`Children` 改成 `RelationshipTarget<ChildOf>` 的別名（`Relationship.hpp`）。
- **登記與關係表**：`Registrar::Relationship<R>()` 一次登記兩個元件、關係表加一列（`RegistryData::relationships`）；`ChildOf` 是 Kernel 在 `Registry` 建立時登記的第 0 列（ComponentId 0、1 不變）；之後一輪登記也可（`[krg-later-round]`）。
- **編譯期擋一般化**：`RelationshipTraits` 依宣告判斷；關係的元件只用 `Component<T>()` 登記、每一種關係的來源側（含 `ChildOf`）當 `InitialValue` 的目標（Q4 (A)），都編譯期拒。`[kr-kernel-owned]`（R-E4 執行期拒）改成負向樣本 `REL_INITIAL_VALUE_CHILDOF`（宣告第 9.3 節，已核准的判定變更）。
- **套用的各路查表**（`World.cpp`、`Executor.cpp`、`Params.hpp`、`detail/Context.hpp`）：同步點的各階段、hook 佇列、清空輪、`ExclusiveWorld` 當場改、`Restore`、Host。同一個目標再插入寫入新值（S2）；despawn 先展開 `Despawn`、再 `Detach`（照 Bevy）；一對一的取代與 `Displaced`；`Restore` 每一種關係一個 given 旗標；`RelationshipProblem` 查全部列。
- **測試**：`RelationshipTests.cpp` 追加 29 個 TEST_CASE（宣告 9.1 的 28 個＋表外 `[krg-author-despawn]`）；回滾整合案 `[krg-rollback-items]`（`tests/common/rollback/StrategyTests.cpp`）；負向樣本加 24 個變體（共 43 個）。
- **突變**：`krg-` 19 條（宣告 9.2 的 18 條＋`krg-author-despawn-as-detach`）；既有 37 條的 find 改寫。
- **文件**（第 4 步）：kernel DI-KS 9、12、15、29～33、RC 27 改寫，DI-KS 34、RC 30 新增（字面照實作，最終文字在合併前核准定稿）；回滾頁 R-2 前提 8；讀檔宣告 C-10；說明頁新第 19.1 節「自己的關係」；邊界統合宣告的職責清單「關係」那一列；宣告修訂 4；README。
- 沒改：transform、physics_3d、PvP、回滾 Module、net、編排層的程式；Registry 指紋 golden 與格式 9；J-32 摘要 golden。

## 驗證（本機 macOS x86_64，`test` preset）

- 建置：全部目標 rc 0，警告 0（第 1、2 步、第 3 步各一次）。
- CTest（`kernel.`、`transform.`、`physics_3d.`、`rollback.`、`object_fps_pvp.`）：基準 84／84，第 1、2 步後 84／84，第 3 步後 84／84（cpu 76、network 4、gpu 2、go 2）。
- `gyo_kernel_tests`：基準 464 案／3342 斷言 → 第 1、2 步 463／3339（少的 1 案 3 斷言＝`[kr-kernel-owned]` 改成負向樣本）→ 第 3 步 492／3598（`relationship:*` 71 案／522 斷言）。J-32 golden `4:31a810e4…a9a` 不變。
- `gyo_rollback_tests`：69 案／1028 斷言。
- 負向樣本 `kernel.relationship_compile_fail`：控制組可編譯，43 個變體各以自己的標記失敗。

### 突變（D184：相關的與新加的）

- 既有：第 0 步再掃 find（落在關係程式的區段、或含關係的字），宣告列的 40 條外多出 24 條（含 rollback 的 `rb-restore-derives-initial-values`、orchestration 的 `re-spawn-cells-no-onadd`），合計 64 條；基準 64／64 killed。第 2 步改寫 find 37 條（kernel 36、rollback 1）、`expect` 0 條改動；改寫後 64／64，第 3 步後重跑 64／64。
- 新加 `krg-` 19 條：19／19 killed。第一輪 17／18：`krg-despawn-as-detach` 存活——find 放在作者的登記路 `Registrar::RegisterRelationship`，而 `ChildOf` 由 `Registry.cpp` 的 `AddKernelRegistrations` 另外登記；改到那一列後 killed（`[kr-linked]` 等）。原來的位置沒有任何案例（宣告 9.1 沒有「作者自己宣告 `Despawn`」），補 `[krg-author-despawn]` 與 `krg-author-despawn-as-detach`；主會話決定留（守 DI-KS 34 寫明的契約）。
- 證據：主 checkout `build/evidence/gyo2-kernel-relationship-general/`（`step0-baseline.md`、`step1-2-report.md`、`step3-report.md` 與各日誌）。

### 權威 A/B（宣告第 10 節）

`gyo_object_fps_pvp_core_script --report --check`，同一台機器：

| | base `7abf3a47` | head `cf20d2de` |
|---|---|---|
| 全部輸出（6387 行，exit 0） | `722a7497b54479b1f49af6c584c6be6d668d4543af1ef2d69af64fca1f063d9b` | 同左 |
| digest（非 `report` 行，6305 行） | `ec15d00e501591a2b829aca7e7dc795d47991e613363282cafda01c3feaa330d` | 同左 |
| report（82 行） | `10de2ab4c92e38f8adac7166427e289e1882389201b00df25212d62f33802569` | 同左 |

逐位元組相同（`cmp`）；兩邊各自重跑一次也相同。head 是第 3 步的 commit（第 4 步只改文件），跑之前在本工作樹重建過目標（ninja 判定沒有要重建的物件；突變執行器還原原始碼後會重建）。檔案：`ab-base-7abf3a47*.txt`、`ab-head-cf20d2de*.txt`。證明的範圍照宣告第 10 節：核心 PvP 的 Match 不生成 `ChildOf`、也不登記作者的關係，所以 A/B 證明的是「沒改到的路沒退步」；核心腳本只連 world 函式庫（`tests/object_fps_pvp/CMakeLists.txt:67-69`），走不到 Client 第一人稱模型的 `ChildOf`。

## 和宣告的偏離與解讀

1. **目標側型別由 `R` 推出**：宣告第 6.1 節把目標側型別列在宣告裡；實作固定為 `RelationshipTarget<R>`，宣告只寫名字。
2. **`Restore` 只有沒跑 hook 的取代留 `Displaced`**：宣告第 6.5 節的 `Restore` 那一點照字面是每個被取代的都留；實作照同節第 1 點的判準（本次新增、沒通知過的才留；其他 OnRemove 照跑、不留）。Host 路不跑 hook，一律留。
3. **5b 一種關係處理完才換下一種**（照表的順序）：第 0 列淨差裡的 OnRemove／observer 看到的第 1 列以後的關係還沒附掛。寫進 DI-KS 30。
4. **有自己 despawn 紀錄的來源**：跳過只對 `Detach` 關係做；`Despawn` 關係裡的這種來源照 KR 的做法在連帶展開時一起刪（通知相同）。寫進 DI-KS 32 與宣告第 6.4 節。
5. 表外的 `[krg-author-despawn]`、`krg-author-despawn-as-detach`（上一節）。
6. 既有突變的 find 改寫比宣告列的多（64 條、改寫 37 條；上一節）。

以上都寫進宣告修訂 4。

## 未跑

- Linux 的權威 A/B（宣告第 10 節：主機可用時跑）。
- Windows、L1 三平台（draft PR 手動 dispatch，合併前）。
- 第 5 步：設計審查（Opus／high）、純粹 Code Review（Fable／high）、§14.4 驗證者（Opus／high，`[kr-kernel-owned]` 改成負向樣本的 1～5）。
- 合併前核准（條文的最終文字、和宣告的偏離）。

## 範圍的限界、後續

- net 複製關係的來源側：Q3 (B)，另開 net 批，排在本批與 I1 之間。
- 指向自己的開關、自訂集合、重排、換目標的通知：只定形（RC 26、27）。
- 欄位唯一、多對多：遊戲規則（Q6）。
- 關係要不要進權威的 consistency fingerprint、`RegistryFingerprint()` 要不要移出 Engine：主會話另排（宣告第 13 節）。
