<!-- batch: v2-diff-write-detection -->
# 事前宣告：同步差分的直接寫偵測（補 RC-NT15）（`v8-arch-gyo2-diff-write-detection`）

更新：2026-12-13（使用者定 Q1＝A，動工前核准：`v8-arch-gyo2-1213-diff-write-q1-a`）；2026-12-13（主會話判定 Q2 與實作基礎：`v8-arch-gyo2-1213-main-judged-order`）；2026-12-13（修訂 2：每格寫入數改成每欄單調的寫入序號）；2026-12-13（修訂 1：推薦從 C 改成 B′）；2026-12-13（初版）。Owner：net Module 與 Kernel（GYO2 主會話開出的任務卡 local_39bc50d4）。**狀態：動工前核准（2026-12-13）。Q1＝A（使用者 side chat「照建議」，`v8-arch-gyo2-1213-diff-write-q1-a`）；Q2 與實作基礎由主會話判定（第 10 節）。實作中：K1 → N1 → R。**作者 Opus 5.5／high（上段：Kernel 的變更偵測與資料模型、net 的公開介面、同步差分的保證）。

- 開卡：使用者 2026-12-13 side chat「開卡」、主會話「開偵測卡」（HANDOFF `v8-arch-gyo2-1213-diff-write-detection-card`）；brief 更正（主會話同日轉：#499 暫不合併、宣告核准後不動工；Fable 停用）。
- 研究頁：`docs/architecture/target/v2/research/diff-write-detection-research.zh-Hant.md`（同一個 PR）。本份引用寫「研究 §N」。
- 讀的程式：#499 分支 `claude/gyo2-sync-diff-51bbdc` 的 `fd4d2518c`（#499 未合併）。下面的行號都是這個版本的。
- **不參考 master**（`v8-arch-gyo2-no-master-algorithms-data`）：本份沒有引用 master 的算法、常數、數據。

**使用者的原話**（side chat 2026-12-13，HANDOFF 轉記）：side chat 先推薦「RC-NT15 照舊、★1 不改」，使用者：「你先告書喔，這個是屬於機制還是功能？」；side chat 改判「機制」後：「開卡」。

**修訂紀錄**
- 初版：推薦 C（net 的值核對，伺服器留影子）。
- 修訂 1：
  - 重現（研究 §2.3）：同一次呼叫裡三種形在 #499 都失敗；「入口之前取參考」通過（取參考就打戳記）。
  - 第 1 次敵對式檢查（Opus／high，只給初版宣告與使用者原話）：blocker 2、should 5、nit 6。should 1（B′ 也抓得到「入口之前取參考」）和重現一致 → 推薦改 B′。C 的設計問題記進研究 §4.3。blocker 1、2 是 #499 本身沒寫出來的前提，轉 #499 重看（第 10 節 Q3、Q4）。
- 修訂 2（同日，送出前）：第 2 次敵對式檢查（Opus／high，只給修訂 1 與使用者原話）：blocker 1、should 5、nit 7，全部採納。
  - **B1**：每格寫入數「新格從 0 起」。元件拿掉又加回、和先前的紀錄同一個戳記（同一個同步點裡，OnRemove 的 observer 經入口、OnAdd 的 observer 直接寫）時，（戳記, 寫入數）會撞上，Client 仍無聲錯值。→ 改成**每欄一個單調的 u64 寫入序號**，每次寫與每個新格都從欄的計數器取下一號，net 只比這一個數（第 2.1 節）。同時去掉 2^32 回繞限界、去掉分兩次讀的撕裂（nit 6）。加測試（第 5 節 T22e）。
  - S1：既有突變的 find 會對不上，列出並估時（第 6 節）。
  - S2：入口之後同一次呼叫裡經非 const 的 `Mut` 讀，現在看不到，修之後算寫、送整份。列進代價、Q1、測試、文件（第 2.3、4、5 節）。
  - S3：flecs 的先例照實改寫：它是每（表, 欄）一個計數器，不是每格（第 3 節）。
  - S4：「同步差分的結構整理」與 `we-j12-fetch-side-effect` 兩個觸發條件，不由本卡自判，列給使用者（第 7、10 節）。
  - S5：每欄序號列進 Q1 的選項（第 10 節）。
  - nit：寫入點 7 處＋`World.cpp:930` 的記錄；欄位放最後；成本改成每格 +8 bytes；名字不用 `Writes`（和宣告註記 `Kernel::Writes<...>` 撞）；W-11 只講元件格；Kernel 案例與突變補齊。
- 主會話判定（同日，`v8-arch-gyo2-1213-main-judged-order`）：Q2 照建議；實作基礎＝疊在 #499 分支 `fd4d2518c` 上，#499 和本卡一起重看、一起合併。Q1 是別家都沒解、有取捨的選擇（所有元件每格 +8 bytes，和 Bevy 不同），由使用者定。主會話先前一併核准 Q1 的訊息已撤回。
- 純淨 Code Review：**Fable 停用，以 Opus 執行**（使用者「token量不足，fable先停用。」，主會話 2026-12-13 轉）。

---

## 0. 用遊戲講（只是例子，不是理由）

`JudgeShots` 經入口在玩家 A 的 `HitLog` 加一筆 (B, 頭)，同一個 System 裡作者又直接刪掉最舊的一筆。伺服器只送「加 (B, 頭)」，Client 沒刪，清單多一筆，直到某個別的理由送整份或某筆操作蓋掉內容為止（研究 §0、§2.3）。

修好之後：Kernel 給每一次寫一個號碼（同一欄裡只增不減）。入口記下自己寫完時的號碼，之後有人再寫這一格，號碼就不同，伺服器送整份。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 直接寫是正規路徑，伺服器負責偵測 | 使用者（Q2＝A，`-1212-approve-499-start`） | 整份；不做「只准經入口寫」 |
| 寫入入口當場套用（Q1＝A） | 使用者 | 不做延後套用（研究 §4.5） |
| 這是機制的缺口，不是可接受的限界 | 使用者（本卡原話） | 不寫成限界、不只加文件 |
| Kernel W-11：取得可寫存取就算寫（`Get()` 打戳記；`Read()` 不打） | Kernel 規格 | 寫入序號沿用這條，粒度從每次呼叫細到每次取得 |
| Kernel 的職責是 ECS；層方向單向（Kernel 不知道 net） | AGENTS §1 | 寫入序號是通用機制，不帶 diff 的概念 |
| #499 未合併；本卡核准後不動工，實作基礎由主會話定 | 使用者（`-1213-499-hold`） | 第 8 節；第 9 節從「主會話指定基礎」起算 |

---

## 2. 做法：B′ 寫入序號（研究 §4.1、§6；第 10 節 Q1）

**Kernel 的每一欄有一個 u64 計數器，每一格記下「最後一次寫的號碼」**：每取得一次可寫存取（或覆蓋、或建新格、或改關係目標），格的號碼＝欄的計數器加一後的值。net 的入口記下自己寫完時的號碼，送出前的驗證比格現在的號碼。

為什麼是這個（研究 §6）：
- 偵測準確，和 W-11 同一個契約；不依賴 codec 或 `ApplyDiff` 的行為。
- 號碼在一欄裡只增不減，**新格也拿新號**，所以元件拿掉又加回不會撞上舊的紀錄（修訂 2 的 B1）；u64 不必寫回繞限界；net 只讀一個數，沒有兩次讀的撕裂。
- 規則一條，寫入點 7 處＋1 處記錄。
- 層方向對：Kernel 給通用的寫入序號，net 是第一個使用者。

代價（照實）：
- 每格多 8 bytes（`Cell` 已含 u64，對齊是 8），所有元件都付。Kernel 驗證開著時，第二層比對的快照跟著變大。
- 每次寫多一次欄計數器的讀與加。同一欄只有一個寫者（寫入互斥），不需要 atomic。
- Kernel 多一個 Bevy 沒有的欄位（第 3 節）。
- **入口之後經非 const 的 `Mut` 讀也算寫**（第 2.3 節）。

### 2.1 Kernel（`engine/ecs/kernel/`）

**資料**：
- `Detail::Column<T>`（`detail/Storage.hpp:97-149`）加 `std::uint64_t writeSeq = 0`。
- `Detail::Cell<T>`（`detail/Storage.hpp:51-56`）**最後**加 `std::uint64_t written`（放在 `value` 之後，避免按位置的聚合初始化把值放進新欄；初始化改用指定初始化）。

**規則**（寫進 spec W-11，只講元件格）：**凡是把元件格的 `changed` 設成新戳記、或建新格的地方，格的 `written`＝`++欄的 writeSeq`；把 `changed` 還原的地方，`written` 一起還原。** 為了只有一個地方實現，加內部函式（暫名 `Detail::MarkWritten(column, cell, stamp)`），下面各處改呼叫它：

| 地方 | 現在 | 之後 |
|---|---|---|
| `Mut<T>::Get()`（`Params.hpp:129-133`；非 const 的 `*`、`->` 經它） | 設 `changed` | `MarkWritten` |
| `ExclusiveWorld::Modify`（`Params.hpp:1041-1048`） | 設 `changed` | `MarkWritten` |
| `World::GetMut`（`World.hpp:233-242`） | 設 `changed` | `MarkWritten` |
| `Column::Put`（`detail/Storage.hpp:137-145`；命令的 Insert、Host Insert、InitialValue、`Restore` 經它） | 覆蓋設 `changed`；新格 added＝changed | 覆蓋與新格都取下一號 |
| 關係目標的格：`src/World.cpp:245`、`:253`（設） | 設 `changed` | 取下一號（`TargetCell` 多帶 `written` 與欄計數器的指標，`detail/RelationshipOps.hpp:23-26`） |
| 同上：`src/World.cpp:930`（記下階段開始時的戳記）、`:1302`（沒變就還原） | 記／還原 `changed` | `kind.before` 一起記 `written`；還原時一起還原 |

- `Mut<T>` 要能拿到欄的計數器：`Mut` 多帶一個指向欄計數器的指標（Query 建 `Mut` 時給）。
- `Read()`、const 的 `->`、`ReadColumn`（回滾原語）不動號碼。
- Resource 不加（W-11 新句只講元件格）。

**讀法**（公開介面；名字暫定，實作時照 `naming.zh-Hant.md` 定，不用 `Writes`——它是存取宣告 `Kernel::Writes<...>` 的名字）：
- `Mut<T>::LastWrite()`：唯讀，回格的 `written`（和 `LastChanged()` 並列；`LastChanged()` 留著）。
- `ExclusiveWorld::LastWrite<T>(entity)`：唯讀，回 `std::optional<std::uint64_t>`（沒有那一格時 nullopt）。`ReadColumn` 的簽名不改（回滾原語，29 處使用）。

**Kernel 的驗證第二層**（`TakeSnapshots`／`CompareAfter` 的位元組比對，`StorageBytes` 含整個 `Cell`）：`written` 只在宣告 `Write` 的欄經可寫存取時改變，和 `changed` 相同。差別：`changed = stamp` 重複寫不變，`written` 每次都變；hook 不能直接寫、observer 照自己宣告的存取比對、關係還原兩者一起還原，所以沒找到會誤報的地方（第 2 次敵對式檢查也查過）。K1 加案例明確驗。

### 2.2 net（`engine/modules/net/`）

- `DiffHistory<T>`（`include/engine/net/Diff.hpp:53-89`）：`std::optional<Kernel::ChangeStamp> lastStamp` 換成 `std::optional<std::uint64_t>`（暫名 `lastWrite`）：入口最後一次寫完、或驗證最後一次看到的寫入序號。
- 入口 `Net::ApplyDiff`（`Diff.hpp:95-111`）：`before`、`after` 改讀 `value.LastWrite()`。邏輯照舊：`before` ≠ 記的 → `Reset(2)`；否則套上就記；最後記 `after`。
- 每幀驗證（`include/engine/net/Replication.hpp:1042-1062`）：讀格的寫入序號（`LastWrite<T>(id)`）和記的比。邏輯照舊。
- 不動：確認、游標、選形式、wire、協議 hash、Client 的基準與套用、K1／K3、`DiffReset`。#499 的 ★A、★B 的路徑不碰。

### 2.3 誤報：取得可寫存取但沒寫

- 規則是「取得可寫存取就算寫」（W-11）。所以入口之後、同一次呼叫裡經**非 const** 的 `Mut` 讀（例：`ApplyDiff(trail, …); if (trail->items.size() > 32) …`，非 const 的 `->` 走 `Get()`），修之後算寫 → 那個 tick 送整份。
- 修之前看不到（同戳記），所以這是**新的**整份，頻寬會退化，只在「直接寫之後」的計數上看得到。現有遊戲碼（`PvpWorld.cpp:808`、`:923`）沒有這樣寫。
- 處理：不改規則（和 Bevy 的 `DerefMut` 標記變更同理，`traits.rs:500-504`）；net 頁第 8 節寫明「入口之後要讀，用 `Read()`」；加一個測試把這個行為釘住（T22f）。

---

## 3. 和 Bevy 的偏離（`bevy-primary-reference`）

| 偏離 | 衝突點 | 理由 | 膠水量 |
|---|---|---|---|
| X-W1：欄的寫入計數器、格的寫入序號 | Bevy 的 `ComponentTicks` 只有 added、changed（`crates/bevy_ecs/src/change_detection/tick.rs:199-205`），每次 System 執行一個 tick（`function_system.rs:437`） | Q2＝A 的保證要分辨同一次呼叫裡的寫；Bevy 沒有比 tick 細的資訊（研究 §3.1） | `Storage.hpp` 兩欄、`MarkWritten` 一個函式、7 處改呼叫、1 處記錄 |
| X-W2：`Mut<T>::LastWrite()`、`ExclusiveWorld::LastWrite<T>` | Bevy 只有 `last_changed()`（`traits.rs:395-397`） | net 要讀這個數 | 兩個唯讀函式 |

**flecs**（研究 §3.3，照實）：flecs 是每（表, 欄）一個計數器（`src/storage/table.c:1398-1430`），在 `ecs_modified`／`set` 與查詢走完 `[out]` 欄時加一，第一次有人要變更偵測時才配置（`table.c:1433-1450`）。它**不是每格**的計數。本卡的「欄計數器」接近它，「每格記下號碼」是 flecs 沒有的（flecs 的變更偵測是表的粒度）。

net 照 replicon 的 `record`／`diffs_after`（`src/shared/replication/diff.rs:220-296`），只是比的東西從 tick 換成寫入序號。

---

## 4. 不變式與限界

**Kernel**（`docs/architecture/plans/kernel/spec.zh-Hant.md`、`docs/architecture/target/kernel.zh-Hant.md`、`target/v2/system-contract-page.zh-Hant.md` 第 3 節）：
- A.1 資料模型：欄多 `writeSeq`、格多 `written`。
- W-11 加一句：「元件格的 `changed` 每一次被設成目前 stamp、或建新格時，`written` 取欄計數器的下一號；還原 `changed` 時一起還原。一欄裡的號碼只增不減。」

**net**（`docs/architecture/target/v2/net.zh-Hant.md` 第 8 節、RC 表）：
- **DI-1～DI-5**：本文不變。
- **新增 DI-6**：「伺服器只對『自入口最後一次記錄以來沒有被寫過』的 `T` 送操作：入口記下寫完時的寫入序號，送出前的驗證比格現在的寫入序號，不同就送整份並計『直接寫之後』。『寫』照 Kernel W-11：取得可寫存取、覆蓋、新格都算。範圍是 Kernel 的寫入契約：跨 System 呼叫保留參考、之後經它寫，不在契約內。」
- **RC-NT15** 改寫：從「缺陷」改成「已修正（`v8-arch-gyo2-diff-write-detection`）」。
- 第 8 節「直接寫」那一條：比寫入序號；同一次 System 呼叫裡入口之後的直接寫、元件拿掉又加回都看得到；**入口之後經非 const 的 `Mut` 讀也算寫，要讀用 `Read()`**（第 2.3 節）。
- #499 的宣告（`net-sync-diff-declaration.zh-Hant.md`）4.3 末段「剩下的限界」：已核准的文件不改內文，在它的更新列加一句「4.3 末段的限界由 `v8-arch-gyo2-diff-write-detection` 修正」。

---

## 5. 測試（先寫失敗的，再改程式；AGENTS §2.5）

**Kernel**（`tests/common/kernel/`，照 J-30 的寫法）：

| 案例 | 判定 |
|---|---|
| `Mut<T>` 的 `Get()`、非 const `*`、`->` 各一次 | 每次號碼變大；`Read()`、const `->` 不動 |
| `ExclusiveWorld::Modify`、`World::GetMut`、`Put` 覆蓋（命令的 Insert） | 號碼變大 |
| 新格、拿掉又加回（同一個同步點） | 新格的號碼大於拿掉前那一格的 |
| `Restore` 值相同時不寫（照現有的相等判斷）；值不同時號碼變大 | 照左 |
| 關係目標：附上、拿掉來源時號碼變大；階段結束時沒變而還原，號碼回到原值 | 照左 |
| `ExclusiveWorld::LastWrite<T>` 對沒有的格 | nullopt |
| 驗證第二層：宣告 `Write` 的欄經 `Get()` 改號碼，不報錯；沒宣告的欄不變 | Kernel 全部測試照舊過 |

**net**（`tests/common/net/DiffReplicationTests.cpp`；研究 §2.3 的重現就是這個寫法）：

| 案例 | 劇本 | 判定 |
|---|---|---|
| T22a | 第 40 tick，`WriteTrails` 對每個 `Trail`：入口，接著 `GetMut(...)->items.push_back(-555)` | `CheckEnd`（DI-1 每次成立、`diffGaps == 0`、最後收斂）；「直接寫之後」整份＝3；每個 `Trail` 的 `directWrites == 1` |
| T22b | 入口、直接寫、再入口 | 同上 |
| T22c | 入口、取 `Trail&`、再入口、經參考寫 | 同上 |
| T22d（對照） | 取 `Trail&`、入口、經參考寫 | 同上（現在就過；修之後仍要過） |
| T22e | 同一個同步點：命令拿掉又加回 `Trail`；OnRemove 的 observer 經入口、OnAdd 的 observer 直接寫（修訂 2 的 B1） | 同上（「直接寫之後」整份的期待值照劇本定） |
| T22f | 入口之後經非 const `->` 讀 `size()` | 「直接寫之後」整份＝3（釘住第 2.3 節的行為）；`CheckEnd` |
| T14 改 | 直接建 `Cell` 的兩處（`:1013-1014`）改指定初始化；加「號碼不同 → 清歷史」 | 單元斷言 |

既有 `net.diff` 25 個案例照舊要過（特別是 T1 的「直接寫之後」整份＝0）。

---

## 6. 突變（D184 範圍 A）

**新增，Kernel**（`docs/architecture/plans/kernel/scripts/mutations.json`）：每處「不取下一號」都寫成「把該處的 `MarkWritten(...)` 換回只設 `changed`」。

| id（暫定） | 改法 | 誰殺 |
|---|---|---|
| `we-seq-get` | `Mut<T>::Get()` 不取號 | Kernel 案例；T22a |
| `we-seq-modify` | `Modify` 不取號 | Kernel 案例 |
| `we-seq-getmut` | `World::GetMut` 不取號 | Kernel 案例 |
| `we-seq-put-overwrite` | `Put` 覆蓋不取號 | Kernel 案例 |
| `we-seq-put-new-zero` | 新格的號碼從 0 起（不取欄的下一號） | Kernel 案例（拿掉又加回）；T22e |
| `we-seq-relation-set` | 關係目標設定時不取號 | Kernel 案例 |
| `we-seq-relation-restore` | 關係目標還原時不還原號碼 | Kernel 案例 |

**新增，net**（`docs/architecture/target/v2/scripts/net_mutations.json`）：

| id（暫定） | 改法 | 誰殺 |
|---|---|---|
| `sd-entry-stamp-only` | 入口改比戳記 | T22b、T22c |
| `sd-check-stamp-only` | 驗證改比戳記 | T22a、T22e |
| `sd-entry-after-before-get` | 入口記的 `after` 在自己的 `Get()` 之前讀 | T1（每次入口都被當成直接寫） |

**既有突變的 find 會對不上**（第 2 次敵對式檢查 S1；照 D184「find 在改動範圍」重寫並重跑）。候選（以 find 含被改的行搜出；K1、N1 逐條實跑 find 確認，不中的才改）：
- Kernel：`we-w11-mut-no-mark`、`ns-modify-no-changed`、`ns-modify-resource-entry-stamp`、`ks-s7-exclusive-settings-modify-hidden`、`kr-after-initial`、`kr-after-onadd`、`kr-net-stamp-not-restored`。
- net：`sd-record-direct-write`、`sd-entry-refused-first`、`sd-check-direct-write`。

每批只跑相關突變；PR 線合併前在 Linux 主機（`docker --context gyo-linux`）背景跑一次範圍 A 的完整重跑（用之前先問主會話，報上條數、段數、資源）。

---

## 7. 〈後續小事〉與 #499 的待開卡裡碰到本卡範圍的

兩條都是 #499 的待開卡（#499 核准頁第 6 節），觸發條件被本卡碰到。本卡不自己判（第 2 次敵對式檢查 S4），交給主會話；**主會話已判定照建議**（第 10 節 Q2）：

| 項目 | 觸發條件 | 判定（主會話，照本卡建議） |
|---|---|---|
| `we-j12-fetch-side-effect` 的 wrong_failure | 「#499 合併後，或下一次動 `docs/architecture/plans/kernel/scripts/mutations.json` 的批（例 #498）」 | 做（約 1 h，另列估時）：本卡本來就要重寫這個檔的 find；若 #506 先合併且已處理，就照它的結果 |
| 同步差分的結構整理（純淨審查 S1、S2、S3、S7、S8） | 「#499 合併後，下一次動 `Diff.hpp` 或 `Replication.cpp` 值路徑的批」 | 不做，觸發條件改寫成「本卡（`v8-arch-gyo2-diff-write-detection`）之後、下一次動 `Diff.hpp` 的批」：它是結構重排，和本卡的保證無關，併進來會讓改動混在一起 |

〈後續小事〉`container_run.py` 的資源上限：不碰；Linux 完整重跑時照 brief 用包裝程式縮小資源。

---

## 8. 和 #499、和並行的卡

- **#499**（研究 §8.0）：差分模型的前提「直接寫是正規路徑、伺服器負責偵測」不變。改的是 #499 第 1 件（Kernel 多 `LastWrite()`，`LastChanged()` 留著）與第 2 件的 `DiffHistory<T>` 一個欄位；DI-1～5 本文不變、加 DI-6；RC-NT15 改寫。★A、★B、確認、游標、wire、hash、Client 路徑不碰。
- **#499 本身的兩個前提**（研究 §8.3，第 1 次敵對式檢查查出）：P1 codec 對 `ApplyDiff` 透明、P2 `ApplyDiff` 兩端決定。和直接寫無關，本卡不解決，轉 #499 重看（第 10 節 Q3、Q4）。
- **實作基礎**（主會話判定，`-1213-main-judged-order`）：疊在 #499 分支 `claude/gyo2-sync-diff-51bbdc` 的 `fd4d2518c` 上做。本卡分支 fetch＋merge 它之後做 K1、N1、R。PR #510 的 base 仍是 `gyo2`。**#499 和本卡一起重看、一起合併**，主線不會出現帶缺陷的版本。
- **net 通道卡**（`local_f05e7d2e`）：它動通道表與送／收的通道選擇。可能同檔不同段：`Replication.hpp`、`DiffReplicationTests.cpp`、`net.zh-Hant.md`。fetch＋merge 合流。
- **Kernel SystemParam**（#506）：它動 `ParamPacks.hpp`、`SystemTraits.hpp`、`system-contract-page`、Kernel spec、Kernel 突變清單。本卡也動後三者與 `Params.hpp`（相鄰）。先合的那邊讓另一邊 merge。

---

## 9. 分批、模型與檔位、估時、停止

全部屬**上段**（Kernel 的變更偵測與資料模型、net 的公開介面、同步差分的保證）。一個 PR（本宣告的 draft PR 接著放實作），每批一個或數個 commit，dev_log 同一變更。

| 批 | 內容 | 實作者 | 估時 |
|---|---|---|---|
| K1 | Kernel：先寫失敗的 Kernel 案例 → 欄計數器、格的序號、`MarkWritten`、7 處＋1 處記錄、`Mut` 帶計數器指標、`LastWrite()`／`LastWrite<T>`；Kernel 全部測試；Kernel 新突變＋既有 find 重寫；spec A.1／W-11、`kernel.zh-Hant.md`、`system-contract-page` 第 3 節 | Opus／high | 7 h |
| N1 | net：先寫失敗的 T22a～f、T14 改（在基礎上跑，輸出記進 dev_log）→ `DiffHistory` 的序號、入口、驗證；`net.diff` 全過；net 新突變＋既有 find 重寫；`net.zh-Hant.md` 第 8 節、DI-6、RC-NT15；#499 宣告的更新列 | Opus／high | 4.5 h |
| R | 設計審查（Opus／high）、純淨 Code Review（**Opus／high：Fable 停用，以 Opus 執行**；`.claude/agents/pure-code-reviewer.md`，啟動時明確指定 model＝opus，只給 git 範圍；報告也寫明）、修正、dev_log 收尾 | 審查者見左；修正 Opus／high | 3 h |
| （Q2 若做） | `we-j12-fetch-side-effect` 的調查與修正 | Opus／high | 1 h |

- 合計約 **14.5 h**（Q2 做 `we-j12` 時 15.5 h），**停止門檻 21.75 h**（Q2 做時 23.25 h；1.5 倍）。單一問題超過 2 h 停下回報。不含 Linux 完整重跑的機器時間。
- 時間從 Q1 定案、本卡開始 K1 起算。
- **改判定的檢證**：T14 改的是直接建 `Cell` 的寫法（版面變了），守的性質不變；既有突變的 find 重寫不改判定；Kernel 既有測試若因版面或序號改了斷言，照五點寫進 dev_log，檢證者 Opus／high。
- **宣告的敵對式檢查**：做了兩次（修訂紀錄）。修訂 2 照第 2 次的意見改，沒有再做第 3 次（blocker 的修正方向是檢查者自己提的，修正後我照它的反例逐步推過：新格取欄的下一號，`(S_p, 0)` 不再出現，OnAdd 的直接寫讓號碼和入口記的不同）。
- **驗證**：L1 三平台綠；network 測試只在本機；證據放主 checkout `build/evidence/v8-arch-gyo2-diff-write-detection/`。

---

## 10. 要使用者決定的事

**Q1 做法**（研究 §4、§6）——**使用者定 A：B′ 寫入序號**（2026-12-13 side chat「照建議」，`-1213-diff-write-q1-a`）
- **B′ 寫入序號**：Kernel 每欄一個 u64 計數器、每格記最後一次寫的號碼，所有元件。偵測準確、拿掉又加回也對、無回繞；所有元件每格多 8 bytes；入口之後經非 const `Mut` 讀算寫（第 2.3 節）。**推薦。**
- **B′ 每格寫入數**（修訂 1 的寫法）：每格一個從 0 起的 u32。元件拿掉又加回、同戳記時會撞上（修訂 2 的 B1），要另寫限界。**不推薦。**
- **B′-選**：寫入序號只對宣告的元件開。成本只在 diff 型；作者每個 diff 型元件多寫一行，Kernel 依型別換版面。約多 2 h。
- **C**：net 的值核對（影子），Kernel 不動。成本只在 diff 型、伺服器（O(|T|)）；偵測依賴 codec 的前提；要另守 4 個細的不變式；沒有先例（研究 §4.3）。

**Q2 兩條被本卡觸發的 #499 待開卡**（第 7 節）——**主會話已判定照建議**（`-1213-main-judged-order`）
- `we-j12-fetch-side-effect`：本卡做（+1 h）。
- 同步差分的結構整理：不做，觸發條件改成「本卡之後，下一次動 `Diff.hpp` 的批」。

**Q3、Q4 #499 本身的兩個前提**——主會話：交給 #499 重看時處理，本卡不解（研究 §8.3；不是本卡造成，也不是本卡要做的）
- **P1 codec 對 `ApplyDiff` 透明**：Client 每收一則訊息經 codec 來回一次，伺服器不經。codec 有損或 `ApplyDiff` 用到 codec 不寫的狀態時，Client 無聲錯值、每個 Peer 錯得不同（看分批）。#499 現在就是這樣。
- **P2 `ApplyDiff` 兩端決定**：兩端算出不同結果（平台的浮點、hash 種子）時，Client 無聲錯值，伺服器看不到。
- 每一件的選項：約定＋限界／另做機制（P1：兩端逐筆來回 codec；P2：Client 回報基準的 digest）。
- 本卡不推薦：它們屬於 #499 的 Client 路徑設計，應在 #499 重看時和通道卡的結論一起定。本卡負責查出來、轉交；它們不擋本卡的核准。

**本卡自己判、列給使用者看的**（不必回答，有意見再說）：
1. 名字 `LastWrite` 暫定（不用 `Writes`），實作時照命名規範定。
2. `LastChanged()` 留著（Bevy 同名）。
3. 第 2.3 節的誤報不改規則，文件寫明「入口之後要讀用 `Read()`」，測試釘住。

---

## 11. 待開卡清單

| 項目 | 觸發條件（可搜尋） | 備註 |
|---|---|---|
| #499 的前提 P1（codec 對 `ApplyDiff` 透明）若選「機制」 | #499 重看時（`v8-arch-gyo2-1213-499-hold` 的結論） | 動 #499 的 Client 路徑 `applyOperations` |
| #499 的前提 P2（`ApplyDiff` 兩端決定）若選「機制」 | 同上 | 可能動 wire（Client 回報 digest） |
| 同步差分的結構整理（Q2 已判定照建議） | `v8-arch-gyo2-diff-write-detection` 合併後、下一次動 `engine/modules/net/include/engine/net/Diff.hpp` 的批 | #499 待開卡的改寫 |

---

## 12. 未查、未確認

- `Mut` 多帶一個指標後的大小與 Query 建 `Mut` 的所有地方：K1 第一步列出。
- Kernel 驗證第二層的「`written` 每次都變」不誤報：第 2.1 節的推理 + K1 的案例，沒實跑前不寫成已確認。
- `Restore` 寫格經 `Put`、值相同時不寫：第 2 次敵對式檢查讀到（`World.cpp:1160`、`:1220`、`:1228`），K1 用案例確認。
- 通道卡、#506 與本卡同檔的合流：看誰先合。
