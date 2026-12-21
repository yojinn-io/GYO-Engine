<!-- batch: v2-diff-write-detection -->
# 合併前核准：同步差分的直接寫偵測（`v8-arch-gyo2-diff-write-detection`）

更新：2026-12-17。**已合併（2026-12-17，#510 `8862974ee`，含 #499 E-b；`-1217-merge-510`，使用者「#510 照建議核准」）。** 以下是合併前的狀態：**狀態：K1、N1、R 完成（審查、修正一輪），已接上 #499 E-b（`347d33b2a`、`f791c1d72`，審查 #2＝A 不拆 `Diffable`）並併入 gyo2（`1c640ff95`，含 #498 與 #505）；本機驗證過，L1 三平台綠（`399d0978a`）。合併條件見 §4 末：核准頁、L1、merge-tree 三條都已滿足；突變照 `-1217-mutation-decoupled` 交給突變佇列卡，不等結果。合併照常設授權（`-1216-merge-when-done`）由主會話做。本卡含 #499 與其 E-b：一起合併。**

宣告：[diff-write-detection-declaration.zh-Hant.md](diff-write-detection-declaration.zh-Hant.md)（修訂 2；使用者 2026-12-13 選 Q1＝A，原話「照建議」，HANDOFF `v8-arch-gyo2-1213-diff-write-q1-a`）。dev_log：[2026_12_13_gyo2_diff_write_detection.zh-Hant.md](../../../dev_logs/2026_12_13_gyo2_diff_write_detection.zh-Hant.md)。PR：yojinn-io/GYO-Engine#510（draft，base `gyo2`，含 #499 的分支 `fd4d2518c` 與其 E-b `347d33b2a`）。

要你定的兩件：

1. **第 1 節**：條文的最終文字（宣告第 4 節的草稿，已寫進各檔）。
2. **第 2 節**：和宣告的偏差。

---

## 1. 條文的最終文字

- `docs/architecture/plans/kernel/spec.zh-Hant.md`：A.1 的欄多 `writeSeq`、格多 `written`；W-11 那一列加寫入序號的規則（元件格每一次被寫、或建新格，取欄的下一號；還原 `changed` 時一起還原；Resource 沒有號碼）。
- `docs/architecture/target/kernel.zh-Hant.md`：新增 **DI-KS 39**（元件格的寫入序號）。
- `docs/architecture/target/v2/system-contract-page.zh-Hant.md` 第 3 節：`Mut` 那一列加 `LastWrite()`，並寫明 `LastChanged()` 分不出同一次呼叫裡的兩次寫、`LastWrite()` 看不到「記號碼之前取得、之後才經它寫」的 `T&`；`ExclusiveWorld` 那一列加 `LastWrite<T>`。
- `docs/architecture/target/v2/net.zh-Hant.md`：第 8 節「作者介面」「直接寫」改成比寫入序號，寫明「入口之後經非 const 的 `Mut` 讀也算寫，要讀用 `Read()`」；DI-5 後新增 **DI-6**（文字照宣告第 4 節）；**RC-NT15** 從「缺陷」改成「已修正」，寫明剩下的範圍外（跨 System 呼叫保留參考）。
- `docs/architecture/target/v2/net-sync-diff-declaration.zh-Hant.md`（#499 的宣告）：只在更新列加一句「4.3 末段的限界由本卡修正」，內文不改。

---

## 2. 和宣告的偏差

| # | 宣告 | 實作 | 理由 |
|---|---|---|---|
| D-1 | 第 2 節：計數器放在 `Column<T>` | 放在 `ColumnBase` | 關係目標的路徑（`TargetCell`）沒有型別，要從 `ColumnBase&` 取號 |
| D-2 | 第 6 節：Kernel 突變 `we-seq-relation-set` 一條 | 拆成 `we-seq-relation-attach`、`we-seq-relation-detach` | 程式裡是兩處（`AttachSource`、`DetachSource`），一條突變只能改一處 |
| D-3 | 第 6 節：net 突變 `sd-entry-stamp-only`、`sd-check-stamp-only` | 不立；改立 `sd-same-call-write-missed`（Kernel 只在戳記變時給新號，等於兩邊都退回比戳記；只跑 T22，被殺）。Kernel 端同一改法另列 `we-seq-per-stamp` | 入口在 `Diff.hpp`、驗證在 `Replication.hpp`；只改一邊就變成兩邊比不同的號碼，T1 在任何 T22 案例之前就殺掉，證明不了 T22 抓得到同一次呼叫裡的寫。設計審查判理由成立 |
| D-4 | 第 6 節：`sd-entry-after-before-get`（`after` 在 `Get()` 之前讀） | `sd-entry-before-after-get`（`before` 在 `Get()` 之後讀） | 兩半都由 T1 殺，強度相同。設計審查 nit 1 指出 id 和改法不一致，改名對齊 |
| D-5 | 第 5 節：T14 直接建 `Cell` 的兩處改指定初始化 | 改成「每個值一欄、從欄建 `Mut`」，別人寫用 `Detail::MarkWritten` 模擬；N1 加「同一個戳記裡別人寫、只有比序號看得出」一段 | `Mut` 的建構子要一欄（取號用），只改 `Cell` 的初始化編不過 |
| D-7 | （宣告沒有碰 EntityStore） | `EntityStore::InsertEntity` 加一個就地建構的 overload（`InsertEntity(column, id, args...)`：用 `id` 找位置、唯一性 assert 照舊、`emplace` 之後 assert 鍵等於 `id`），原本收 `T value` 的版本委派給它；`Column<T>::Put` 建新格改用它 | L1（run 49014522590）linux-x64 的警告閘：K1 之後 GCC 14 在 `UiTypes.hpp:58` 報 `-Wmaybe-uninitialized`（`Put` 的暫存 `Cell<UiRootState>` 搬移時讀 `optional<UiFailure>`），判讀是誤報。Linux 主機 gcc-14 的最小對照：K1 前 0 條、K1 後 1 條；改 `Cell` 欄位順序、先建具名格等 4 種寫法仍 1 條；不建暫存格、就地建構 0 條（證據 `build/evidence/v8-arch-gyo2-diff-write-detection/gcc-maybe-uninit-probe.md`）。**主會話判**：從程式端避開，做成 `InsertEntity` 的 overload，入口不變，`EntityColumns.hpp` 頭與 `entity-store.md` 的契約（成員只經 `InsertEntity`、`EraseEntity` 變動）不改；EntityStore 是 Kernel 底下的儲存細節，不是作者面的公開介面。附帶：每個新格少搬一次 `T` |
| D-8 | — | `World.cpp` 關係目標的原值從 `Kind::Before` 移到 `Kind` 外的 `TargetBefore` | L1 windows-x64：MSVC 把 lambda 裡的 `Kind::Before{...}`（區域類別的巢狀型別）判成語法錯誤。只改型別的位置，行為不變 |
| D-6 | 第 7 節／Q2：`we-j12-fetch-side-effect` 由本卡處理 | 本卡不改，等 #498 合併後 merge 進來 | #498 在 `34b12ae0d` 做了同一件事（expect 收 J-12 的兩半，gcc 由右往左建構參數），寫法和本卡的一字不差。主會話轉來後撤回，避免衝突 |

---

## 3. 判定的變更

既有測試的判定都沒有改。EntityStore 的測試加一案（就地建構：位置、鍵、重複的鍵與鍵不符都 assert），既有的不動。

- T14：K1 只改建 `Mut` 的寫法，原本的斷言不變；N1 在後面加一段新斷言。
- L1 修正（D-7）後 find 對不上而改寫的：`es-row2-insert-appends`（插入搬到就地建構的 overload；`expect` 加上新案例的名字）、`we-seq-put-new-zero`；新增 `es-row7-insert-in-place-key-unchecked`。
- 既有突變 find 對不上而改寫的：Kernel 5 個（`we-w11-mut-no-mark`、`ns-modify-no-changed`、`kr-after-initial`、`kr-after-onadd`、`kr-net-stamp-not-restored`）、net 3 個（`sd-record-direct-write`、`sd-entry-refused-first`、`sd-check-direct-write`）。replace 的意思、`cases`、`expect` 都不變。屬 `tests/common/mutation/README.md`「尋ねずに行い、事後に報告するもの」。

---

## 4. 審查與驗證

- **設計審查**（Opus／high，唯讀 general-purpose）：blocker 0、should 0、nit 5，全修。
  - 列舉了 Kernel 裡設 `changed` 的每一處：元件格全部經 `MarkWritten`，還原的地方兩者一起還原，沒取號的都是 Resource。
  - 和 Bevy 的偏離成立：bevy_replicon 的 `apply_diff` 也用 `last_changed` 前後比，有同樣的盲點；更簡單的替代（每欄一個計數器、切細戳記、dirty bit）都不成立。
  - nit：突變 id 改名（D-4）；`sd-same-call-write-missed` 的說明刪掉不成立的半句；驗證不再直接解參考 `LastWrite<T>(id)`（前面 id 的 `Insert` 會跑 hook，可能拿掉後面 id 的 `T`）；`LastChanged()`／`LastWrite()` 的註解與 System 契約頁補限制；DI-KS 39 補錨點。
- **純淨 Code Review**（`pure-code-reviewer`，**Fable 停用，以 Opus 執行**，Opus／high）：8 條，沒有錯誤。
  - 本卡修：7（`Mut` 改收 `Column<T>&`，不再收沒型別的 `ColumnBase&`）；8 的一部分（T22c、T22d 改名成「取得參考就是寫」）。
  - 1（非 const 的 `->`／`*` 只讀也算寫）：主會話判本卡不改，照宣告第 2.3 節——使用者選 Q1＝A 時拿到的說明已寫明這個副作用。列第 5 節 F-1。
  - 2、4、5、6：列第 5 節。3（每格固定 8 bytes）：使用者選 Q1＝A 時已知這個取捨（宣告第 2 節），不列。
  - 8 的其餘（T14 用 `Detail` 的型別、`SameCall` 的值跳號、T22e 的全域旗標）：測試的寫法，不改。
- **本機**（Mac Intel）：
  - K1 後、N1 後、R 修正後各跑一次 `core` preset 的 cpu／shader ctest：297/297。
  - `net.diff` 31/31。T22a～f 先在 K1 的程式上跑：6 案 5 敗，只有對照組 T22d 過。
  - 突變：Kernel 14＋1、net 5，全 killed；R 修正後受影響的 4 條重跑，4/4 killed。
- **L1**：`22aba45a3`（run 49014522590）macos-arm64 綠；linux-x64 測試全過但警告閘擋（D-7）；windows-x64 編譯失敗（D-8）。修正後 `9d01315c5`（run 49028241077）三平台綠。
- **接上 E-b 與併入 gyo2**（2026-12-16，dev_log〈接上 #499 E-b 與併入 gyo2〉）：E-b 沒動本卡的偵測路徑（入口與驗證比寫入序號、T22／T14、本卡 5 條 sd- 突變都不變）。併入 gyo2 的 12 檔衝突照 dev_log 解。本機 `core` 300/300、PvP 11/11、受影響的突變 16/16 killed。L1：`4219c5be8`（run 49806849235）三平台綠。
- **併入 #505**（2026-12-17，dev_log〈併入 #505〉）：衝突只有 Kernel 突變目錄的 `kr-after-initial`、`kr-after-onadd`，以 #505 的寫法為底、還原段換成本卡連寫入序號一起還原的寫法。本機 `core` 300/300、PvP 11/11、受影響的突變 14/14 killed。L1：`399d0978a`（run 49836768025）三平台綠。
- **Linux 範圍 A 的完整重跑**：已開跑，交給突變佇列卡（HANDOFF `v8-arch-gyo2-1217-mutation-decoupled`：突變和合併脫鉤）。
  - 範圍：changed-files，base＝merge-base `1c640ff95`（gyo2）、head `f3813c7d0`，含 #499、E-b 與 #505：1007 條（Kernel 381、net 174、object_fps_pvp 424、orchestration 14、entity-store 12、rollback 1、performance_overlay 1；plan 在主 checkout 的證據 `build/evidence/dwd-505-full/`）。之前的 935 條與 980 條 plan 作廢。
  - 2026-12-17 開跑（名稱 `dwd-505-full`）：開跑前主機沒有別的 seed，CPU 合計 12＋seed 4＝16。seed 4 CPU／8 GiB 建置完自動刪除；2 段 `gyo-mut-dwd-505-full-0`、`-1` 各 2 CPU／4 GiB。估時 2 段約 39.6 h（以 `gyo2-kernel-event-propagation-full` 為樣本，不含 seed 建置）。
  - 收結果、清容器、分類存活（契約要補／誤用不補／逐欄細項不補）由突變佇列卡做；要補的記進〈後續小事〉或通知該線的卡。
- **合併條件**（常設授權 `-1216-merge-when-done`，第 (3) 條照 `-1217-mutation-decoupled` 改）：
  1. 核准頁沒有待決：第 1、2 節的條文與偏差已由主會話核對；審查 #2＝A 已定。
  2. L1 三平台綠：`399d0978a`（run 49836768025）；之後的 commit 只改文件。
  3. 突變已交給突變佇列卡（`dwd-505-full`，1007 條）。
  4. merge-tree 乾淨：`git merge-tree --write-tree HEAD origin/gyo2`（`origin/gyo2` 為 `c61a4e6ae`）沒有衝突。
### 已知限制

- 經非 const 的 `Mut<T>::operator->` 純讀（`m->x`）也會被算成一次寫：`operator->` 走 `Get()`（`Params.hpp:141`），而 `Get()` 除了 changed stamp 也取寫入序號，所以本卡的直接寫偵測會把它當成直接寫，`Changed<T>` 也同樣命中。這是誤報（多送），不是漏報；行為和 spec A.6／W-11「Get、非 const `->`、`*` 都算寫入」一致。出處：#529 宣告 `gyo2-to-master-declaration.zh-Hant.md` 的 A6（`ResMut` 那一半是 DI-KS 28，使用者 2026-11-23 核准），修法在 F3，修正卡動工前交使用者定；本卡不改。

---

## 5. 待開卡清單（批次表〈後續的觸發與開卡〉第 1 項）

| # | 內容 | 出處 | 觸發條件（搜得到的形式） |
|---|---|---|---|
| F-1 | `Mut<T>` 的非 const `->`／`*` 一律算寫：Bevy 的 `Mut<T>` 用 `Deref` 讀不算寫、用 `DerefMut` 才標 changed（`bevy/crates/bevy_ecs/src/change_detection/traits.rs:497-503`）；C++ 的 `->` 依物件的 const 選多載，分不出讀和寫。有了寫入序號，入口之後的這種「讀」每次都會送一次整份 | 純淨 Code Review 1（主會話判本卡不改） | 實測出現多送整份造成的頻寬問題，或下一次改 `engine/ecs/kernel/include/engine/kernel/Params.hpp` 的 `Mut` 介面 |
| F-2 | 格的 `added`／`changed`／`written` 收成一個型別（比照 Bevy `ComponentTicks`，`bevy/crates/bevy_ecs/src/change_detection/tick.rs:199`），`MarkWritten`、`TargetCell`、同步點的 `Before` 不再逐欄傳 | 純淨 Code Review 2 | 下一次在元件格加欄位，或改 `engine/ecs/kernel/include/engine/kernel/detail/Storage.hpp` 的 `Cell` |
| F-3 | 關係目標的號碼看淨結果（階段結束時沒變就還原），元件格看操作（拿掉又放回同值也換號）；兩種語意 | 純淨 Code Review 4 | 第一個 Diffable 的關係目標元件，或下一次改 `World.cpp` 的關係目標還原 |
| F-4 | 寫入序號是裸 `std::uint64_t`，四種叫法（`written`、`writeSeq`、`LastWrite`、`lastWrite`）；加型別名或 strong type | 純淨 Code Review 5 | 下一次改 `LastWrite` 的公開介面 |
| F-5 | net 的驗證走兩遍（`ReadColumn` 收 id，再逐個 `LastWrite<T>`），因為 `ReadColumn` 的回呼不給序號 | 純淨 Code Review 6 | 下一次改 `ExclusiveWorld::ReadColumn` 的回呼，或量到驗證的成本 |
| F-6 | 將來 System 內平行疊代（`par_iter` 類）時，欄的 `writeSeq` 是共用的可變狀態，要 atomic 或分塊 | 設計審查第 4 點 | 實作 `Declarations.hpp` 的 Parallel |

範圍外、已回報主會話：render 突變 4 條的 find 在 `origin/gyo2` 上就對不上（`gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept`）；突變清單說明的 `python3 -I -B` 跑不起來（`-I` 讓同目錄的 `find_replace` 匯入失敗）。
