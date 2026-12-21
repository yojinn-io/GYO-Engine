<!-- batch: v2-diff-write-detection-research -->
# 同步差分的直接寫偵測：研究（`v8-arch-gyo2-diff-write-detection`）

2026-12-13 新建；同日修訂 1（重現結果與敵對式檢查：推薦從 C 改成 B′）、修訂 2（第 2 次敵對式檢查：每格寫入數改成每欄單調的寫入序號），見文末修訂紀錄。Owner：「任務卡」同步差分的直接寫偵測（GYO2 重建主會話開出；HANDOFF `v8-arch-gyo2-1213-diff-write-detection-card`、`v8-arch-gyo2-1213-499-hold`）。作者 Opus 5.5／high。**只研究、不改程式。** 推薦在第 6 節，要使用者決定的在第 10 節。

**以 #499 分支為準**：`claude/gyo2-sync-diff-51bbdc` 的 `fd4d2518c`（#499 沒有合併，`-1213-499-hold`：等本卡與通道卡出結論後整份重看）。下文 GYO 的行號都是這個 commit 的。

**使用者的核心**（side chat 2026-12-13，HANDOFF `-1213-diff-write-detection-card` 轉記）：side chat 先推薦「RC-NT15 照舊、★1 不改」，使用者：「你先告書喔，這個是屬於機制還是功能？」；改判「機制」後：「開卡」。之後 `-1213-499-hold`：「但是#499的機制有可能出現變化並不是單純的某項決定。」

所以本份回答的是：**Q2＝A 核准的保證「直接寫是正規路徑，伺服器負責偵測」，怎麼讓它沒有缺口。**

查證等級：**源碼**＝本機 `~/Code/GitHome`，主筆自己讀，附檔名與行號（路徑從各 repo 的根算起）；bevy `6a911653f`、bevy_replicon `d80c849`、lightyear `736e1695`、flecs `09790b5f7`、Unity Entities 與 Unity Netcode 為本機鏡像。**重現**＝在 #499 分支的暫時工作樹加測試實際跑（第 2.3 節；不提交）。

---

## 0. 用遊戲講

玩家 A 被 B 打中。`JudgeShots` 經入口 `Net::ApplyDiff` 在 A 的 `HitLog` 加一筆 (B, 頭)。假設同一個 System 裡，作者接著又直接寫了同一份 `HitLog`（例如順手把超過 32 筆的舊紀錄刪掉：`log->hits.erase(log->hits.begin())`）。

- 伺服器：A 的 `HitLog` 是「刪了最舊一筆、再加 (B, 頭)」。
- 伺服器送給 Client 的：只有那筆操作「加 (B, 頭)」。直接寫的那次刪除，伺服器**沒看到**。
- Client：沒刪最舊那筆，清單比伺服器多一筆。之後每一筆新的操作都套在這份錯的清單上。沒有錯誤、沒有計數。要等到某個別的理由讓伺服器送整份（另一次呼叫裡的直接寫、超窗、結構更新、`DiffReset`），才會變回對的；這些都沒發生，Client 就一直錯。

這是**機制的保證有缺口**：Q2＝A 說直接寫是正規路徑、伺服器負責偵測。作者照規則寫，結果無聲地錯。

---

## 1. 前提表

| 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|
| 直接寫是正規路徑，伺服器負責偵測（偵測到就送整份） | 使用者（`-1211-sync-diff-q1b-q2a`、`-1212-approve-499-start` 的 Q2＝A） | 整份。所以 A′「只准經入口寫」不列（推翻 Q2＝A） |
| 寫入入口＝實體帶 `DiffHistory<T>`，作者 System 宣告 `Write` 後同步呼叫 `Net::ApplyDiff`，**當場套用**（不延後） | 使用者（Q1＝A；比過的 C「送訊息延後套用」沒採用） | 第 4 節 E「延後套用」不列為候選 |
| 這是機制，不是功能；機制不保守，不用「現在的遊戲踩不到」當理由 | 使用者（本卡的原話；`gyo2-mechanism-not-conservative`、`practical-standard-not-for-mechanism`） | 不推薦「照舊＋文件提醒」（replicon 的做法，第 3.4 節） |
| Engine 只提供機制；Kernel 的職責是 ECS；層的方向單向（Kernel 不知道 net） | AGENTS §1 | 第 4 節每個候選的「層方向」列 |
| ECS 以 Bevy 生態為主參考，偏離要寫衝突點與膠水量 | 使用者（`bevy-primary-reference`） | 第 4、5 節 |
| 不參考 master 的算法、常數、數據 | 使用者（`v8-arch-gyo2-no-master-algorithms-data`） | 本份沒有引用 master |
| Kernel 的戳記是「每個 Plan 步一個」（spec A.1、W-11：經可變句柄取可變存取時，格的 `changed` 設成目前 stamp） | Kernel 規格（`docs/architecture/plans/kernel/spec.zh-Hant.md` A.1、W-11） | 缺口的成因（第 2 節）；第 4 節 D |
| #499 不合併，等本卡與通道卡出結論後整份重看；宣告核准後不動工，實作基礎由主會話定 | 使用者（`-1213-499-hold`） | 第 8 節列出會動到 #499 的哪些地方 |

---

## 2. 缺口在哪

### 2.1 程式

戳記：一次 System 呼叫一個（`engine/ecs/kernel/src/Executor.cpp:377`：`call.stamp = ++world.stamp_;`；同步點 `:410`、hook 輪 `:460` 也各自一個）。`Mut<T>::Get()` 把格的 `changed` 設成這次呼叫的戳記（`engine/ecs/kernel/include/engine/kernel/Params.hpp:129-133`）。同一次呼叫裡寫幾次，戳記都一樣。

入口（`engine/modules/net/include/engine/net/Diff.hpp:95-111`）：

```cpp
const Kernel::ChangeStamp before = value.LastChanged();
const bool applied = T::ApplyDiff(value.Get(), diff);
const Kernel::ChangeStamp after = value.LastChanged();   // = 這次呼叫的戳記 s
if (kept.lastStamp != before) kept.Reset(2); else if (applied) { ++kept.index; kept.Push(diff); }
kept.lastStamp = after;                                  // 記 s
```

伺服器的每幀驗證（`engine/modules/net/include/engine/net/Replication.hpp:1042-1062`，`ReplicateOut` 在取快照前呼叫，`engine/modules/net/src/Replication.cpp:806-809`）：

```cpp
if (**seen == changed) continue;   // 格的戳記＝歷史記的 → 當作沒有直接寫
```

入口之後、同一次呼叫裡的直接寫，把格的 `changed` 設成 s——和歷史記的 s 相同，驗證放過它。

### 2.2 三種形

| 形 | 寫法（同一次 System 呼叫） | 現在 |
|---|---|---|
| (1) 入口之後 | `ApplyDiff(m, h, op); m->items.push_back(x);` | 偵測不到 |
| (2) 兩次入口之間 | `ApplyDiff(m, h, op1); m->items.push_back(x); ApplyDiff(m, h, op2);` | 偵測不到：第二次入口的 `before`＝s＝`lastStamp`，當作沒人寫過，op2 照常記 |
| (3) 經兩次入口之間拿到的參考 | `ApplyDiff(m, h, op1); Trail& t = *m; ApplyDiff(m, h, op2); t.items.push_back(x);` | 偵測不到（本質同 (2)：取參考的 `Get()` 和 op1 同戳記） |
| （對照）入口之前拿參考 | `Trail& t = *m; ApplyDiff(m, h, op); t.items.push_back(x);` | **偵測得到**：`*m` 呼叫 `Get()`，戳記在入口之前就打上，入口的 `before` ≠ `lastStamp` → 清歷史、送整份 |

規則：**取得可寫的參考就算寫**（W-11：`Get()` 打戳記）。漏掉的只有「在這次呼叫裡最後一次入口記下戳記之後，才發生的 `Get()`」。(3) 在 Rust 寫不出來（`&mut` 不能和 `apply_diff` 同時借用），(1)、(2) 寫得出來（第 3.4 節）。

### 2.3 重現（#499 分支 `fd4d2518c`，暫時工作樹，未提交）

在 `DiffReplicationTests.cpp` 的劇本加「第 40 tick 同一次呼叫裡直接寫」三種形，判定 `CheckEnd`（DI-1 每次成立、最後收斂）＋「直接寫之後」整份＝3。本機 Mac Intel、`core` preset。證據：主 checkout `build/evidence/v8-arch-gyo2-diff-write-detection/`（`repro-test.diff`、`repro-run1-forms123.log`、`repro-run2-form3prime.log`、`repro-base.txt`）。

| 形 | 結果 |
|---|---|
| (1) | **失敗**：DI-1 30 次不符（例：伺服器 `[... 400 -555]`、Client 沒有 `-555`）；「直接寫之後」整份＝0 |
| (2) | **失敗**：同上（伺服器 `[... 400 -555 4242]`） |
| (3) | **失敗**：同上 |
| （對照）入口之前拿參考 | **通過**（第一次跑時的 REPRO3；照上面的規則被偵測到） |

既有 `net.diff` 25 個案例全過。最後的收斂檢查（`Converged`）三種形都**通過**：劇本在第 45 tick 有 `Clear` 操作，把兩端都清空，錯誤到那時才消失——不是伺服器補送了整份（「直接寫之後」整份＝0）。所以這個劇本證明的是：錯的值會一直留到某一筆「蓋掉內容」的操作或某個整份為止，期間沒有錯誤、沒有計數。沒有這種操作的元件（例 `HitLog` 只在復活時 `Clear`），就錯到那時。

---

## 3. 別家怎麼做

### 3.1 Bevy：每次 System 執行一個 tick，沒有比它細的

- 每次 System 執行在取參數時推進一次 World 的 change tick（`crates/bevy_ecs/src/system/function_system.rs:437`：`let change_tick = world.increment_change_tick();`）。`World::increment_change_tick` 只有 `+1`（`crates/bevy_ecs/src/world/mod.rs:3227-3232`）。
- `Mut<T>` 的 `DerefMut` 呼叫 `set_changed()`，把 `changed` 設成 `this_run`（`crates/bevy_ecs/src/change_detection/traits.rs:447-452`、`:500-504`）。同一次執行裡寫幾次都是同一個 tick。
- `last_changed()` 只回 `changed`（`traits.rs:395-397`），沒有寫入次數。`set_last_changed`、`bypass_change_detection`（`traits.rs:468-475`、`:492-494`）讓作者可以繞過或改寫 tick——Bevy 的變更偵測是**提示**，不是保證。
- `EntityWorldMut::get_mut` 用的也是 World 當下的 tick，不推進（`crates/bevy_ecs/src/world/unsafe_world_cell.rs:1043-1046`）。Commands 套用時也不逐條推進。
- `changed_by`（`traits.rs:449`，`track_location` feature）記的是最後一次寫的**呼叫位置**，是除錯工具，不是計數。

**結論**：Bevy 沒有「同一次執行裡第幾次寫」的資訊。

### 3.2 Unity Entities：每次 System 更新一個版本，粒度是 chunk

- `SystemState.BeforeUpdateVersioning` 每次 System 更新推進 `GlobalSystemVersion`（`Unity.Entities/SystemState.cs:453-455` → `Unity.Entities/EntityComponentStore.cs:602-604`）。寫入把 chunk 的版本設成它。粒度比 Bevy 粗（一個 chunk 一個版本）。

### 3.3 flecs：每個（表, 欄）一個寫入計數器，只在有人觀察時才配置

- `flecs_table_mark_dirty` 把 `table->dirty_state[column]` 加一（`src/storage/table.c:1398-1430`）。呼叫它的是 `ecs_modified_id`（`src/entity.c:1946`）、`flecs_set_id_move`（`:1984`）、`flecs_copy_id`（`:840`）、`flecs_modified_id_if`（`:1901`）；查詢走完一張表時，對 `[out]` 欄加一（`src/query/cache/change_detection.c:525`，經 `src/query/engine/eval_iter.c:225`）。
- 計數器陣列只在第一次有查詢要變更偵測時才配置（`flecs_table_get_dirty_state`，`src/storage/table.c:1433-1450`；`world->has_dirty_state = true`）。
- 粒度是表，不是格；`ecs_get_mut` 拿到指標後直接寫、沒呼叫 `ecs_modified` 的，計數器不動。

**結論**：flecs 是本份 B′ 的成熟形——計數器，成本只落在有人觀察的表。但它也只數「有通報的寫」，經指標的直接寫看不到。

### 3.4 bevy_replicon（主參考）：同粒度、同缺口，只寫在文件裡

- 入口 `EntityWorldMut::apply_diff`（`src/shared/replication/diff.rs:130-146`）：`before_diff = component.last_changed()`、套用、`after_diff = component.last_changed()`，交給 `DiffHistory::record`。
- `record`（`diff.rs:220-248`）：`last_changed` ≠ `before_diff` → 清歷史、索引 +2、這筆不記；否則索引 +1、記下、`last_changed = after_diff`。GYO 的入口照這個寫（#499 宣告 4.4）。
- 送出時 `diffs_after`（`diff.rs:263-296`）：`last_changed` ≠ 格的 tick → 清歷史、索引 +1、送整份。GYO 的每幀驗證照這個寫。
- 文件：「You may mutate the component directly, but it won't be recorded as a diff. Doing so will automatically reset the history」（`diff.rs:40-41`）。
- **同一個缺口**：`apply_diff` 之後在同一個 tick 裡 `get_mut` 直接寫（例：同一個獨占 System，或同一次 Commands 套用），兩次的 tick 相同（第 3.1 節），`diffs_after` 放過。replicon 沒有處理，也沒寫成限界。Rust 擋得住 2.2 的 (3)，擋不住 (1)、(2)。

### 3.5 lightyear：網路的差分交給 replicon；另一套 Diffable 是比值

- `crates/replication/replication/src/diffable.rs:1-4`：「Network delta replication is handled separately by Replicon's `Diffable`」。所以網路上和 replicon 同一個缺口。
- 它自己的 `Diffable`（同檔 `:10-19`）是 `diff(&self, new) -> Delta`：**比兩個值**算出差，用在預測的修正（`crates/replication/prediction/src/correction.rs:643`）。比值的做法沒有「誰寫的」問題，代價是要留舊值、每次要比。

### 3.6 Unity Netcode for Entities：值對 baseline 比，版本號只用來跳過沒變的 chunk

- `GhostChunkSerializer` 用 chunk 的變更版本決定「這個 chunk 要不要看」（`Runtime/Snapshot/GhostChunkSerializer.cs:1947`：`chunk.DidChange(..., zeroChangeVersion)`），實際送出的 delta 是對 baseline 的**值**算（同檔 `:72-81` 的 baselines）。版本號錯了只會多看，不會送錯值。
- GYO 的 net 宣告 D-5 已經退掉「每連線 baseline delta」（記憶體與複雜度，`net-module-declaration.zh-Hant.md:294`）。本份的 C 不是 baseline delta（第 4.3 節）。

### 3.7 小結

| 家 | 偵測的依據 | 同一次執行裡入口之後再寫 |
|---|---|---|
| Bevy／Unity Entities | 每次 System 一個 tick／版本 | 看不到（沒有更細的資訊） |
| flecs | 每個（表, 欄）的寫入計數 | 有通報的寫看得到；經指標的寫看不到 |
| bevy_replicon／lightyear（網路） | Bevy tick | 看不到，沒有處理 |
| lightyear（修正）、Unity Netcode | 比值 | 不靠寫入的記錄，值不同就看得到 |

沒有一家把「直接寫是正規路徑」做成沒有缺口的保證。**GYO 要的比 replicon 多**，所以一定是偏離；問題是偏離放在哪一層、成本落在誰身上。

---

## 4. 候選做法

不列：**A′ 只准經入口寫**（推翻 Q2＝A，brief 明寫不列）。

### 4.1 B′-全：Kernel 每格一個寫入計數，所有元件

> **修訂 2**：本節寫的是修訂 1 的「每格從 0 起的 u32 寫入數」。第 2 次敵對式檢查（宣告修訂 2 的 B1）找到：元件拿掉又加回、和先前紀錄同一個戳記時（同一個同步點裡 OnRemove 的 observer 經入口、OnAdd 的 observer 直接寫），新格從 0 起，（戳記, 寫入數）會撞上。改成**每欄一個單調的 u64 計數器、每格記最後一次寫的號碼**（新格也取下一號），net 只比這一個數。下面的「偵測」「層方向」照舊成立；成本改成每格 +8 bytes；flecs 的先例改寫見第 3.3 節的結論與宣告第 3 節（flecs 是每表每欄的計數器，不是每格）。另外「入口之後經非 const 的 `Mut` 讀」修之前看不到、修之後算寫（新的整份），寫進宣告第 2.3 節。宣告是現行的設計，本節留作比較的紀錄。

- **做法**：`Detail::Cell<T>` 加 `writes`（u32）。規則只有一條：**凡是把格的 `changed` 設成新戳記的地方，`writes` 加一；把 `changed` 還原的地方，`writes` 一起還原。** 這些地方：`Mut<T>::Get()`（`Params.hpp:129-133`）、`ExclusiveWorld::Modify`（`Params.hpp:1041-1048`）、`World::GetMut`（`World.hpp:233-242`）、`Column::Put`（`detail/Storage.hpp:137-145`，新格從 0 起）、關係目標的格（`src/World.cpp:245`、`:253` 設，`:1302` 還原）。`Mut<T>` 加唯讀的 `Writes()`；net 的驗證從外面讀格的寫入數要一個讀法（`ReadColumn` 是回滾原語、29 處使用，不改它的簽名，另加讀法）。入口記（戳記, 寫入數）這一對，驗證比這一對。
- **偵測得到**：第 2.2 節三種形全部。理由：可寫的參考只能經 `Get()`（或 `Modify`、`GetMut`）拿到，每一次都讓 `writes` 前進；入口在自己的 `Get()` 之前讀這一對，之後的每一次 `Get()` 都讓這一對不同。和現在的戳記同一個契約（W-11「取得可寫存取就算寫」），只是粒度從「每次呼叫」細到「每次取得」。
- **偵測不到**：跨 System 呼叫保留的參考、之後再寫（戳記也看不到，是 Kernel 契約外的用法；C 也看不到，第 4.3 節）。
- **假陽性**：取了可寫參考但沒寫，也算寫 → 多送一次整份。和現在的戳記相同（`Get()` 就打戳記），不是新的。
- **成本落在**：所有元件。每格多 4 bytes，`T` 對齊 8 時實際多 8（`Cell` 現在是 id 8＋added 8＋changed 8＋值）；每次取得可寫存取多一次加法（和寫 `changed` 同一條 cache line）。Bevy 每個元件的 tick 是 8 bytes（兩個 u32），GYO 現在是 16。
- **層方向**：對。Kernel 提供通用的「寫入次數」，net 用它；Kernel 不知道 diff。
- **動到的公開介面**：Kernel 的 `Mut<T>`（加 `Writes()`）、外部讀格寫入數的讀法、spec A.1 的資料模型與 W-11、`system-contract-page` 第 3 節；net 的 `DiffHistory<T>`（`lastStamp` 換成一對）。
- **和 Bevy**：Bevy 沒有（第 3.1 節）。flecs 有寫入計數（第 3.3 節），粒度是表、只在被觀察時配置。
- **膠水量**：Kernel 約 6 處寫入路徑＋格的版面＋一個讀法；直接建 `Cell` 的地方要改（`Storage.hpp:143`、`DiffReplicationTests.cpp:1013-1014`）；Kernel 測試與突變要補。

### 4.2 B′-選：Kernel 的寫入計數，只對宣告的元件開

- **做法**：同 B′-全，但只有元件自己宣告（照 `kInSummary` 的寫法，例 `static constexpr bool kCountWrites = true;`）時 `Cell<T>` 才有 `writes`。net 的 `Diffable` 概念要求 `T` 宣告它。
- **偵測**：同 B′-全。**成本**：只有宣告的元件。
- **層方向**：對（Kernel 只認一個通用的宣告）。若改成 net 替 `Diffable` 型別特化一個 Kernel 的 trait（作者不必寫），沒有 include `Diff.hpp` 的翻譯單元看到的 `Cell<T>` 版面不同，是 ODR 違反，**不可行**。
- **動到的公開介面**：B′-全的全部，加上作者介面（每個 diff 型元件多寫一行）。
- **膠水量**：比 B′-全多：`Cell<T>` 依型別換版面，`EntityStore` 的共用程式、位元組比對、所有讀寫入數的地方要分兩種。

### 4.3 C：net 的值核對——伺服器留一份「Client 會有的值」（影子），送操作前比

- **做法**（只改 net）：`DiffHistory<T>` 多一份影子（從最近一次整份、套上記下的操作）。開始記歷史、清歷史時影子＝現在的值（codec 編了再解）；入口記下一筆時也套在影子上；每幀驗證：戳記不同 → 整份（照 #499）；戳記相同且這個戳記沒核對過 → 比值與影子（codec bytes 或 `==`），不同就整份。
- **偵測**：三種形全部；跨呼叫保留的參考一樣看不到（戳記沒變就不比）。不會有「取了參考沒寫」的假陽性。
- **成本落在**：diff 型元件、伺服器。每個帶歷史的實體多一份 `T`；有經入口寫的幀多兩次編碼與一次比較（O(|T|)）；直接寫與開始記歷史時多一次編解碼。
- **層方向**：Kernel 不動。
- **敵對式檢查查出的問題**（宣告初版推薦 C，Opus／high 子代理只看宣告與使用者原話）：
  - 影子要和 Client 的實際值一致，靠的是 codec 與 `ApplyDiff` 的前提（第 8.3 節 P1、P2）。前提不成立時，影子和 Client 會分開，C 反而可能比出「相等」（例：有損 codec，Client 每則訊息經 codec 來回一次，伺服器的影子只在重建時來回一次）。
  - 幾個細的不變式要另外補：影子作廢後用現在的值重建，要靠「所有游標都在 `base` 之前」；「操作在值上套不上、在影子上套得上」時影子會被同一次直接寫「洗成相同」（可造出無聲錯值的反例）；「值上套得上、影子上套不上」時兩者可能剛好相等，送出 Client 套不上的操作。
  - 比出不同一律記成「直接寫」，即使作者沒直接寫（codec 不規範、`ApplyDiff` 不決定）——計數講的不是實際發生的事（AGENTS §1.9）。
  - 先例：我原本寫「比值的想法取自 lightyear 的修正與 Unity Netcode」。lightyear 的是 Client 畫面修正的誤差（`correction.rs:643`），Unity 是對 baseline 做狀態差分，模型不同，**撐不起「取自」**。照實寫：參考實作裡沒有先例。
- **膠水量**：約 40 行，加上上面幾個不變式的處理。

### 4.4 D：戳記細到每次寫入

- **不推薦**：改 spec A.1「每個 Plan 步一個戳記」，`Changed<T>`、`Added<T>`、`last_run` 的語意全部跟著變；所有 System 的所有寫都付。三家 ECS（第 3.1～3.3 節）沒有一家這樣做。D 是把 B′ 的計數併進戳記，偵測和 B′ 相同、代價最大。

### 4.5 E：入口延後套用（replicon 的 `EntityCommands::apply_diff`）

- **不列為候選**：Q1 比過「送訊息延後套用」沒採用；延後也只是把缺口搬到同步點（同一個同步點裡的寫一樣同戳記）。

### 4.6 比較表

| | B′-全 | B′-選 | C 值核對 | D 細戳記 |
|---|---|---|---|---|
| 第 2.2 節三種形 | ✓ | ✓ | ✓ | ✓ |
| 跨呼叫保留的參考（契約外） | ✗ | ✗ | ✗ | ✗ |
| 取了參考沒寫 | 算寫（同現在） | 同左 | 不算 | 算寫 |
| 依賴 codec 與 `ApplyDiff` 的前提來**偵測** | 否 | 否 | 是 | 否 |
| 成本落在 | 所有元件（每格 4～8 B、每次取得一次加法） | 宣告的元件 | diff 型、伺服器（每實體一份 `T`、有寫的幀 O(\|T\|)） | 所有 System 的所有寫 |
| 層方向 | Kernel 通用機制 → net 用 | 同左，作者多一行 | Kernel 不動 | Kernel 語意改 |
| 動 Kernel 公開介面 | 是 | 是 | 否 | 是（A.1） |
| 先例 | flecs 的寫入計數 | 同左 | 無 | 無 |
| 實作的難處 | 規則一條、寫入路徑約 6 處 | 版面依型別分兩種 | 4 個細的不變式（第 4.3 節） | 全 Kernel |

---

## 5. 成本、層方向、測試（brief 要回答的四件）

### 5.1 成本落在誰身上

- B′-全：所有元件，每格 4～8 bytes、每次取得可寫存取一次加法。偵測只有 net 用，成本卻由每一個元件付。
- B′-選：只有宣告的元件；代價是作者多寫一行、Kernel 依型別換版面。
- C：只有 diff 型元件、只在伺服器；量級 O(|T|)，只在有經入口寫的幀。

### 5.2 Kernel 和 net 的層方向

- B′-全、B′-選：方向對（Kernel 提供通用的寫入次數、net 使用）。
- 「只對 diff 型開、由 net 告訴 Kernel」：Kernel 要知道 diff，或有 ODR 風險（第 4.2 節），方向反過來，不可行。
- C：Kernel 不動。

### 5.3 測試怎麼重現、怎麼證明修好

用 #499 的 `DiffReplicationTests.cpp` 劇本（伺服器 3 個 `Trail`、Client 經 MemoryLink；`CheckEnd` 逐一比 DI-1 並要求最後兩端相同，`:670-688`）。第 2.3 節的重現就是這個寫法：

- 劇本加「同一次呼叫的直接寫」三種形（第 2.2 節）。判定：`CheckEnd`＋「直接寫之後」整份＝3＋每個 `Trail` 的 `directWrites == 1`。修之前三個都失敗（第 2.3 節），修之後都要過。
- 另加「入口之前拿參考」的對照（現在就過，修之後仍要過）。
- B′ 另有 Kernel 的測試：每一條寫入路徑都讓寫入數前進、`Read()` 不動、`Put` 的新格從 0 起、關係還原時一起還原。
- 突變（D184 範圍 A）：宣告裡逐條列。

### 5.4 DI 與 RC-NT15 怎麼改

- **DI-1～DI-5 本文不變。**
- **DI-6**（新，暫擬）：「伺服器只對自上次記錄以來沒有被取得可寫存取的 `T` 送操作：入口記下（戳記, 寫入數），送出前的驗證比格的這一對，不同就送整份並計『直接寫之後』。」（B′ 的寫法；C 的寫法見宣告初版。）
- **RC-NT15**：從「缺陷」改成「已修正（本卡）」。
- **net 頁第 8 節「直接寫」**那一條改寫：比的是（戳記, 寫入數）。
- **新的限界兩條**（第 8.3 節 P1、P2，是 #499 本來就有、沒寫出來的前提）：交使用者定要當限界還是另做機制。

---

## 6. 推薦：B′ 寫入序號（修訂 2；修訂 1 是 B′-全的每格寫入數，初版推薦 C）

> 修訂 2：下面 1～4 照舊成立，只是做法換成每欄的寫入序號（第 4.1 節開頭的說明、宣告第 2 節）。「有先例」改成：flecs 有每（表, 欄）的寫入計數器，每格記號碼是 flecs 沒有的。

1. **偵測準確、和現有契約同一條**。「取得可寫存取就算寫」是 W-11 已有的規則；B′ 只把粒度從每次呼叫細到每次取得。偵測不依賴 codec、不依賴 `ApplyDiff` 的行為。
2. **簡單**。規則一條（設 `changed` 的地方就加一），寫入路徑約 6 處；C 要另外守 4 個細的不變式（第 4.3 節），每一個都是敵對式檢查才找到的。
3. **有先例**。flecs 的寫入計數（第 3.3 節）；C 沒有。
4. **層方向對**。Kernel 給通用的寫入次數，任何 Module 都能用（例：知道「這一格這次呼叫裡被改過幾次」），net 只是第一個使用者。

**B′-全的代價**（照實）：
- 每一格多 4～8 bytes，所有元件都付。
- Kernel 偏離 Bevy：Bevy 沒有寫入計數。衝突點：`Cell` 的資料模型（spec A.1）多一欄、W-11 多一句、`Mut<T>` 多一個讀法；膠水量第 4.1 節。
- 和 Kernel SystemParam 卡（#506）可能同碰 `Params.hpp`（它改 `ParamPacks.hpp`、`SystemTraits.hpp`；`Mut` 在 `Params.hpp`），要排先後或合流。

**為什麼初版推薦 C、現在改**：初版的主要理由是「B′ 抓不到入口之前拿的參考」。重現（第 2.3 節）與敵對式檢查都證明這句錯：取參考就呼叫 `Get()`，B′ 和現在的戳記都看得到。拿掉這條理由，C 剩下的優點是「Kernel 不動、成本只在 diff 型」，缺點是依賴 codec 前提、4 個細的不變式、沒有先例。

**B′-選** 是「不想讓所有元件付」時的折衷：成本只在 diff 型，代價是作者介面多一行、Kernel 版面分兩種。

---

## 7. 不確定、還沒查的

- B′-全每格實際多幾 bytes 要看各元件的對齊；沒有量全部元件。
- B′ 對 Kernel 驗證第二層（位元組比對）沒有影響的判斷：寫入數只在宣告 `Write` 的欄經 `Get()` 時前進，和 `changed` 一樣；宣告時再對一次 `TakeSnapshots`／`CompareAfter`。
- `Restore`（回滾）寫格的路徑（`Executor.cpp:668-690`）是否經 `Put`／`Get`：宣告時查，照第 4.1 節的規則加一。

---

## 8. 和 #499、和並行的卡

### 8.0 會不會動到 #499 差分模型的前提（主會話 2026-12-13 更正 brief 要回答的一題）

**前提**＝「直接寫是正規路徑、伺服器負責偵測（偵測到就送整份）」。確認、游標、送整份的規則都建在它上面。

**結論：本卡不動這個前提。** 作者照樣可以直接寫；偵測照樣在伺服器，偵測到照樣是「清歷史、索引前進、送整份」（同一個 `Reset`、同一個計數）。本卡只讓偵測看得到原本看不到的那幾種寫。

| #499 的項目 | 受影響嗎 | 說明 |
|---|---|---|
| 第 1 件 Kernel `Mut<T>::LastChanged()` | B′：要重看 | 入口要讀（戳記, 寫入數）。`LastChanged()` 可以留著再加 `Writes()`，或換成回一對；宣告時定 |
| 第 2 件 作者介面 | 部分 | `DiffHistory<T>` 的 `lastStamp` 換成一對；`ApplyDiff` 的簽名不變 |
| DI-1～DI-5 | 本文不變 | DI-1 在 RC-NT15 的情況下原本不成立；修好後成立。另加 DI-6 |
| 第 4 件 wire 與協議 hash | 不 | — |
| 第 5 件 讀不完不確認 | 不 | — |
| RC-NT15 | 改寫 | 改成已修正 |
| RC-NT16～19 | 不 | — |
| ★A（沒有游標時只有整份的確認建游標）、★B（Client 送過 `DiffReset` 後收整份的例外） | 不 | 確認與 Client 的路徑，本卡不碰 |
| ★C（`ClientTests` 從 System 外直接寫） | 不 | 那是另一次呼叫的直接寫，現在就抓得到 |
| 選形式、確認、K3、`DiffReset` 的程式 | 不 | — |

**但本卡另外查出 #499 的兩個沒寫出來的前提**（第 8.3 節）。它們不是本卡造成的，也不是「直接寫」的問題；它們是 DI-1 本身成立的條件，屬於 #499 重看時要定的事。

### 8.1 B′ 會動到的檔案

| 檔案 | 改什麼 |
|---|---|
| `engine/ecs/kernel/include/engine/kernel/detail/Storage.hpp` | `Cell<T>` 加 `writes`；`Put` 加一／新格 0 |
| `engine/ecs/kernel/include/engine/kernel/Params.hpp` | `Mut<T>::Get()` 加一、`Writes()`；`ExclusiveWorld::Modify` 加一；外部讀寫入數的讀法 |
| `engine/ecs/kernel/include/engine/kernel/World.hpp`、`src/World.cpp`、`detail/RelationshipOps.hpp` | `GetMut` 加一；關係目標的格設與還原 |
| `docs/architecture/plans/kernel/spec.zh-Hant.md`、`target/kernel.zh-Hant.md`、`target/v2/system-contract-page.zh-Hant.md` | A.1、W-11、第 3 節 |
| Kernel 測試、`docs/architecture/plans/kernel/scripts/mutations.json` | 寫入數的測試與突變 |
| `engine/modules/net/include/engine/net/Diff.hpp`、`Replication.hpp`（`ReplicateDiff` 的驗證） | 比（戳記, 寫入數） |
| `tests/common/net/DiffReplicationTests.cpp`、`docs/architecture/target/v2/scripts/net_mutations.json` | 三種形＋對照；`Cell` 的初始化 |
| `docs/architecture/target/v2/net.zh-Hant.md` | 第 8 節、DI-6、RC-NT15 |

**不動**：確認、游標、選形式、wire、協議 hash、Client 的基準與套用、`DiffReset`、K3。

### 8.2 和並行的卡的分界

- **net 通道卡**（`local_f05e7d2e`，`v8-arch-gyo2-net-channels`）：動訊息走哪條通道（`NetModule.hpp` 的通道表、`Replication.cpp` 送與收的通道選擇）。本卡動 `Diff.hpp` 與 `ReplicateDiff` 的驗證閉包，不碰通道。可能同檔不同段：`Replication.hpp`、`DiffReplicationTests.cpp`、`net.zh-Hant.md`。fetch＋merge 合流。
- **Kernel SystemParam**（#506，`v8-arch-gyo2-kernel-systemparam`）：它動 `ParamPacks.hpp`、`SystemTraits.hpp`、`system-contract-page`、Kernel spec 與突變清單。B′ 也動 `system-contract-page`、spec、突變清單，`Params.hpp` 可能相鄰。先合的那邊讓另一邊 merge。

### 8.3 敵對式檢查查出的 #499 前提（不是本卡造成，交 #499 重看）

**P1：codec 對 `ApplyDiff` 透明。** Client 的基準以 bytes 存，每收一則訊息做一次「解碼 → 套這則的操作 → 編碼」（`Replication.hpp:1076-1091` 的 `applyOperations`；`Replication.cpp:1447-1452`）。伺服器的值則一直直接套操作。

- 所以 Client 的值等於伺服器，要求 codec 來回不影響 `ApplyDiff` 的結果：E(ApplyDiff(D(E(x)), op)) ＝ E(ApplyDiff(x, op))，而且 `ApplyDiff` 只依 codec 看得到的狀態。
- 不成立的例子（檢查者給的）：
  - `T{float x}`，codec 寫 `round(x*100)`，操作 `Add{0.004}` 每幀一筆。每幀收到的 Peer 一直是 0；三筆一起收的 Peer 是 0.01；伺服器是 0.012。
  - `ApplyDiff` 用到 codec 不寫的欄位（伺服器專用的 `nextId`）。
- 結果：無聲錯值，而且每個 Peer 錯得不一樣（看分批）。**和直接寫無關，#499 現在就是這樣。**
- 選項：A 把它寫進 `Diffable` 的約定與 DI-1 的前提，並登記成限界；B 改成機制（例：Client 逐筆操作來回 codec，伺服器也逐筆，分批就不影響結果；動 #499 的 Client 路徑）。

**P2：`ApplyDiff` 在兩端給出相同的結果。** Client 自己套操作，伺服器看不到 Client 的值。`ApplyDiff` 若在兩端不同（平台的浮點、libm、hash 種子），Client 無聲錯值，B′ 與 C 都偵測不到。

- 選項：A 寫成約定與限界（replicon 也是這個前提）；B 另做機制（例：Client 回報基準的 digest，伺服器比）。

這兩件都是「機制還是約定」的問題，照使用者的原則（機制不保守）要由使用者定，不由本卡自己寫成限界。

---

## 9. 估時（宣告時再細分）

B′-全：約 13～15 h（Kernel 的寫入路徑與讀法約 3 h、Kernel 測試與突變約 3 h、net 的入口與驗證約 1.5 h、net 測試與突變約 2 h、spec 與文件約 2 h、審查與修正約 3 h），不含 Linux 突變的機器時間。C 約 11～13 h（含第 4.3 節的不變式）。P1、P2 若選 B（機制），另開卡估。

---

## 10. 要使用者決定的

- **Q1 做法**：B′ 寫入序號〔推薦，修訂 2〕／B′ 每格寫入數（修訂 1，不推薦）／B′-選／C。（D 不推薦，E、A′ 不列。）選項的最新寫法以宣告第 10 節為準。
- **Q2 #499 的前提 P1（codec 對 `ApplyDiff` 透明）**：約定＋限界／機制。本卡不推薦哪一個：它是 #499 Client 路徑的設計，應在 #499 重看時和通道卡的結論一起定；本卡只負責查出來、轉交。
- **Q3 #499 的前提 P2（`ApplyDiff` 兩端決定）**：同上。

---

## 修訂紀錄

- 初版（2026-12-13）：推薦 C。
- 修訂 2（同日）：宣告修訂 1 的第 2 次敵對式檢查（Opus／high）：blocker 1（每格寫入數從 0 起，拿掉又加回時撞上）→ 改每欄單調的 u64 寫入序號；flecs 先例照實改寫；新的誤報（入口之後非 const 讀）。細節在宣告的修訂紀錄。
- 修訂 1（同日）：
  - 重現（第 2.3 節）：形 (1)、(2)、(3′) 在 #499 失敗；初版的形 (3)「入口之前拿參考」通過——取參考就打戳記。
  - 宣告初版的敵對式檢查（Opus／high，只給宣告與使用者原話）：blocker 2（第 8.3 節 P1、P2）、should 5、nit 6。should 1（B′ 也抓得到 (3)）和重現一致。
  - 改：第 2.2、2.3 節；第 4.1～4.6 節（B′ 三種形都抓得到；C 的問題與先例更正）；第 5、6 節推薦改 B′-全；第 8.0 節、新第 8.3 節；第 9、10 節。
