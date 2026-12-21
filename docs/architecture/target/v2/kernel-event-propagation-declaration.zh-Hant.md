<!-- batch: v2-kernel-event-propagation -->
# 事前宣告：Kernel 推送式事件沿關係傳播（`v8-arch-gyo2-kernel-event-propagation`）

**修訂 1**（2026-12-10；修訂 0 的敵對式檢查的處理在第 13 節）。Owner：「研究卡」Kernel 事件傳播（GYO2 主會話開，回報主會話）。分支 `claude/gyo2-kernel-event-propagation-9241d9`，PR #481（draft，開向 `gyo2`；研究頁、本宣告與之後的實作同一條功能線、同一張 PR）。

**上段**（`agents/navigator.md`）：Kernel 的公開介面（事件型別的宣告、`On<E>`、`Trigger` 的參數、登記表）與 Design Invariants（DI-KS 10）。

**依據**：
- 研究頁 [`research/kernel-event-propagation-research.zh-Hant.md`](research/kernel-event-propagation-research.zh-Hant.md) 修訂 1（Bevy、flecs、Unity Entities 的源碼對照與四個選項；本宣告不重抄）。
- HANDOFF `v8-arch-gyo2-1210-479-q2-c-and-kernel-propagation`（picking Q2＝C，Kernel 補「沿 `ChildOf` 傳播」）、`-1210-479-order-b-kernel-first`（Kernel 先）、`-1210-481-propagation-d-noedit-order`（本批的三個決定）、`-1210-482-ui-node-model-b`（UI 元素是實體）。
- 使用者原話（`-1210-481-propagation-d-noedit-order`）：「Q1 D、Q2 不可（把交給System處理寫到文檔中。）、Q3 承諾」。
- picking 研究 #479 修訂 4（`93c42b795`）第 4.4 節列給本批的三項需求。

---

## 1. 這一批做什麼

### 1.1 先用遊戲講

- **背包頁點一個格子**：格子是按鈕元素（實體），它的父是清單、清單的父是背包面板。picking 對格子觸發 `PointerClicked`；Kernel 依序送給格子、清單、面板（再往上到 UI 的根與它的祖先）。背包面板上的 observer 篩「目標是不是我」就能處理所有子孫的點擊；格子自己的 observer 處理完呼叫 `StopPropagation()`，面板就收不到。
- **子彈打中怪物的手臂**：「扣多少血」是計算——命中寫一則 `Message`，排在 schedule 裡的 System 讀它、從手臂走到怪物本體，依程式裡寫死的先後算護甲減 30%、護盾吸收 10 點、扣血（先後確定，Match 端每次一樣）。算完要「通知」的才用傳播：Trigger 一則唯讀的 `DamageTaken` 到手臂，手臂播受擊動畫、本體的血條閃紅；盾牌部位擋下時 `StopPropagation()`，本體不閃。

### 1.2 用機制的詞

推送式事件（`Event`＋`Observer`）多一種能力：事件型別宣告沿一種關係傳播（預設寫 `ChildOf`，也可以是作者用 `Registrar::Relationship<R>()` 登記的關係）。帶目標的觸發先送目標，再沿那種關係一跳一跳往上送，直到沒有下一跳、有 observer 停止、這一則觸發說不傳、或走回走過的實體（環，留一筆診斷紀錄）。延後（`Commands::Trigger`）與當場（`ExclusiveWorld::Trigger`、`WorldExecutor::Trigger`）三條觸發都支援。事件內容在傳播途中唯讀；逐層改數值的計算交給 System。

---

## 2. 前提表

| 前提 | 誰定 | 掛在它上面的 |
|---|---|---|
| picking Q2＝C，Kernel 補「沿 `ChildOf` 傳播」 | 使用者 2026-12-10 | 本批存在 |
| Kernel 先（B），picking P2 等本批合併 | 使用者 2026-12-10 | 本批在 I4-ui #474 第二段的關鍵路徑上（第 9 節） |
| **Q1＝D**：沿一種關係，預設 `ChildOf` | 使用者 2026-12-10 | 第 5.1 節 |
| **Q2＝不可**：傳播途中不能改事件；逐層改數值交給 System，寫進文件 | 使用者 2026-12-10 | 第 5.5 節、第 6 節三處文件 |
| **Q3＝承諾**：目標 → 父 → 父的父 | 使用者 2026-12-10 | 第 5.2 節、DI-KS 10 |
| UI 元素是實體（#482 B） | 使用者 2026-12-10 | picking 從被指的元素開始 Trigger；Kernel 不受影響 |
| ECS 機制以 Bevy 為主參考，偏離寫衝突點與膠水 | 使用者 2026-11-23 | 第 4 節 |
| 同一點內 observer 的先後不承諾 | DI-KS 10（游標宣告，使用者核准） | 停的一方贏、事件唯讀 |
| observer 只有全域的（沒有盯著某個實體的 observer） | 現況（`Registry.hpp:284-307`） | 每一跳跑該事件的全部 observer；不在本批加實體範圍的 observer（第 5.11 節） |
| Kernel 不查環，自己的走訪會結束 | DI-KS 31（使用者 2026-11-29 核准） | 第 5.7 節 |
| 推送式事件不進快照、重跑重新觸發 | 游標宣告 3.3、3.4 | 不用回滾原語（第 5.10 節） |
| 關係「不定義內容，只提供機制」，作者可登記多種 | 使用者 2026-11-29 | 第 5.1 節的「作者的關係也可以」 |
| 關係的來源不能就地寫，只能經同步點插入或拿掉 | DI-KS 29（使用者 2026-11-29 核准） | 第 5.6 節「途中變更不影響這次的路」 |
| 「允許但異常的資料」用診斷紀錄告知（`RejectedRelationship`、`RejectedSpawn`） | DI-KS 31、F-13 | 第 5.7 節環的處理 |

---

## 3. 現況（讀程式；細節在研究頁第 2 節）

- 三條觸發路徑都匯到 `World::RunObservers(ObserverTrigger::Event, id, payload, target, …)`（`engine/ecs/kernel/src/World.cpp:755-810`）：同步點最後一步的 `deliver`（`World.cpp:1321-1329`）、當場觸發的 `WorldExecutor::RunTriggered`（`src/Executor.cpp:866-939`，呼叫在 `:891-892`）。
- 延後觸發是一筆 `RecordKind::Trigger` 紀錄（`Params.hpp:584-597`；`detail/Context.hpp:93-97`、`:119`），同步點最後一步依記錄順序送。
- `On<E>` 唯讀，只有 `Event()` 與 `Target()`（`Params.hpp:1467-1494`）；observer 的 context 在 `detail/Context.hpp:177-183`。
- 事件的登記資料 `EventInfo{name, owner}`（`Registry.hpp:601-604`）；測試側的 Registry 指紋逐筆收 `name`、`owner`（`tests/common/kernel/RegistryFingerprint.hpp:210-214`）。
- 找「這個實體的這種關係指向誰」已有型別抹除的 `RelationshipOps::targetOf`（`detail/RelationshipOps.hpp:28-51`）。
- 沒有傳播（`git grep -i "propagat\|Traversal" engine/ecs` 無結果）。Engine 的 Module 與遊戲目前都沒有登記推送式事件或 observer（`git grep -E "Event<[A-Z]|Observer<[A-Z]|Trigger\(" -- engine/modules games` 去掉測試後無結果），只有 Kernel 自己的測試用。

---

## 4. 參考實作與偏離（衝突點、膠水量）

主參考 Bevy 6a911653f；對照 flecs 09790b5f7、Unity Entities 1.5.0（研究頁第 1 節）。

| 項目 | Bevy | GYO（本批） | 衝突點 | 膠水量 |
|---|---|---|---|---|
| 宣告 | `#[entity_event(propagate = T, auto_propagate)]`（`bevy_ecs/macros/src/event.rs:69-135`） | 事件型別上的成員 `using PropagateAlong = R;` | 無（同為型別上的宣告；GYO 的慣例同 `kRelationship`、`kInSummary`） | 0 |
| 預設的關係 | `propagate` 不寫型別時是 `ChildOf`（`macros/src/event.rs:132-133`） | 沒有不寫型別的寫法；「預設」＝文件與範例都寫 `PropagateAlong = ChildOf` | C++ 的型別別名必須寫型別；多一個「只寫會傳、不寫沿什麼」的宣告會變成兩種寫法 | 每個事件多寫 `= ChildOf` 一個詞 |
| 路徑 | 任意 `Traversal`（`traversal.rs:28-52`） | 一種關係 `R` | Bevy 樹內自訂的 `Traversal` 只有「`ChildOf` 走完再跳視窗實體」兩個（`bevy_picking/src/events.rs:121-153`、`bevy_input_focus/src/lib.rs:248-266`），GYO 的視窗不是實體 | 作者要的路不是一種關係時，登記一種關係（例 `ForwardsTo`）並自己維護它的目標 |
| 模式 | `auto_propagate` 與「預設不傳、observer `propagate(true)`」兩種 | 只有「宣告了就傳、可以停」 | Bevy 樹內只用 `auto_propagate`（研究頁 1.1） | 要「預設不傳」：不宣告傳播，observer 自己 `Commands::Trigger` 給父（延到下一輪） |
| 停止 | 共用旗標、最後寫的算數（`event/trigger.rs:323-326`） | 這一跳有任一個 observer 停就停 | GYO 不承諾同一點內 observer 的先後（DI-KS 10） | 0 |
| 改事件 | `On<E>` 有 `DerefMut`（`observer/system_param.rs:171-175`） | 唯讀（Q2） | 同上；使用者定計算交給 System | 逐層計算寫成 System（第 5.5 節） |
| 原本的目標 | `original_event_target()` | `OriginalTarget()` | 無 | 0 |
| 某一則不傳 | `trigger_with(event, state)`（`system/commands/mod.rs:1172-1177`、`observer/mod.rs:78-80`） | `Trigger(event, target, TriggerOptions{.propagate = false})` | 無 | 0 |
| 每跳送給誰 | 全域 observer＋盯著該實體的 observer（`event/trigger.rs:194-241`） | 全域 observer（GYO 只有這種） | GYO 沒有實體範圍的 observer | 作者在 observer 裡用 `Query` 篩 `Target()`（Bevy 自己的測試 `observer_propagating_world_skipping`，`observer/mod.rs:1435-1454`） |
| 環 | 不查，會卡死（`traversal.rs:14-18`） | 走到走過的實體就停、留一筆診斷紀錄 `PropagationCycle`（不是錯誤） | DI-KS 31「Kernel 不查環，自己的走訪會結束」 | 0 |
| 錯誤（實作時設計審查補列） | observer 回 Err 交給 error handler（`observer/runner.rs:105-115`）；傳播迴圈只看 `propagate` 旗標（`event/trigger.rs:323-335`），handler 不 panic 時同一跳其餘的 observer 與後面的跳照送 | 停在那一跳，後面的跳不送，錯誤包一層這一跳與原本的目標（5.8） | GYO 的錯誤走 `Result` 往上交（DI-KS 2、16～21），Kernel 沒有 error handler、不在 observer 內吞掉 | 作者要「錯了也繼續傳」：observer 回 Ok，自己用 `DiagnosticsWriter` 記 |
| 途中變更 | `DeferredWorld` 不做結構變更 | 關係的來源不能就地寫（DI-KS 29），換父、刪除都是延後變更，整條傳播送完才套用 | 無；flecs `script.input` 也是先讀父（`src/addons/script/modules/input.c:201-202`） | 0 |

flecs 核心的 up 方向相反（祖先 → 子孫）、不能停；Unity Entities 沒有推送式事件。兩家都沒有需要照搬的部分。

---

## 5. 設計（Contract）

### 5.1 宣告與登記

```cpp
struct PointerClicked {                       // picking：沿 ChildOf
    /* … */
    using PropagateAlong = GYO::Kernel::ChildOf;
};
struct DamageTaken {                          // 沿作者的關係
    int amount = 0;
    using PropagateAlong = HitboxOf;          // Registrar::Relationship<HitboxOf>() 登記過
};
```

- `PropagateAlong` 是可選的成員型別別名；沒有它的事件不傳播（現行行為）。
- `R` 必須是關係的來源型別（`RelationshipSource<R>`）：`Registrar::Event<E>` 編譯期檢查，拒絕訊息帶標記 `GYO_KERNEL_REJECT_EVENT_PROPAGATE_ALONG`。
- `R` 必須在登記這個事件的那一輪為止（含之前各輪）已登記成關係（`ChildOf` 一定在）：建 Plan 時解析，沒有登記是既有的 **R-E4**（「references a … type that is not registered」，`src/Registry.cpp:348-359` 那一型，rule R-6；不新增啟動錯誤碼，DI-KS 15 的清單不變）。事件在之後一輪才登記照 DI-KS 26 准（新型別），它的 `R` 照同一條規則解析；已登記的事件不能在之後一輪改宣告（宣告在型別上，型別不會變）。
- `EventInfo` 加 `propagateAlong`（那種關係來源元件的名字＝`R::kRelationship.source`；不傳播時空字串），由 `FrozenRegistry::Events()` 交出（唯讀登記表）。

### 5.2 什麼時候傳、送給誰、先後（Q3）

- **傳的條件**：觸發帶目標、事件型別宣告了 `PropagateAlong`、這一則觸發沒有 `TriggerOptions{.propagate = false}`。沒有目標的觸發不傳。
- **每一跳**跑該事件的全部 observer（照現行的名字順序）；`On<E>::Target()` 是這一跳的實體，`On<E>::OriginalTarget()` 是最初的目標（沒有目標的觸發回空；沒宣告傳播的事件等於 `Target()`）。`OriginalTarget()` 只給 `Registrar::Event` 的型別（同 `Event()` 的 `requires`）；`On<Add<T>>`／`On<Remove<T>>` 沒有它（它們不傳播，`Target()` 就是格的實體）。
- **下一跳**：這一跳的實體有 `R` 時，是 `R` 指向的實體；沒有就結束。
- **先後（Q3＝承諾）**：目標 → 父 → 父的父……依序送，前一跳的 observer 全部跑完才送下一跳。**同一跳內 observer 的先後照舊不承諾。** 這是一連串送達的先後（同 flecs「自訂事件依發出順序送達」，`docs/ObserversManual.md:2709-2714`），不是 RC 21 說的同一點內的先後，不觸發 RC 21。
- **一則觸發的整條傳播送完，才送下一則觸發**（同步點裡依記錄順序）。

### 5.3 停止

- `On<E>::StopPropagation()`：這一跳其餘的 observer 照跑，下一跳不送。
- 這一跳有任一個 observer 呼叫就停，和誰先跑無關。
- 沒宣告傳播的事件呼叫它：編譯期拒，用帶標記 `GYO_KERNEL_REJECT_STOP_PROPAGATION` 的 `static_assert`（依賴型別的 false），讓負向樣本在三個平台都比對得到標記（`tests/common/kernel/CMakeLists.txt:169-234` 的 `gyo_kernel_compile_fail_samples` 用標記比對；`requires` 失敗沒有自訂文字）。

### 5.4 某一則不傳

三個 `Trigger`（`Commands`、`ExclusiveWorld`、`WorldExecutor`）多一個選填的參數 `TriggerOptions`（目前只有 `bool propagate = true`）。給 `.propagate = false` 時只送目標。延後觸發的紀錄帶這個旗標。

### 5.5 事件唯讀；逐層改數值交給 System（Q2）

- `On<E>::Event()` 照舊回 `const E&`；傳播途中沒有任何改事件內容的取法。
- **理由**：同一跳內 observer 的先後不承諾，兩個 observer 都改時，結果取決於沒承諾的先後。
- **寫法（使用者要求寫進文件）**：沿路逐層改數值的計算（例：傷害經護甲減 30%、護盾吸收 10 點）交給 System——命中寫一則 `Message`，一個排在 schedule 裡的 System 讀它、自己沿關係走、照程式裡寫死的先後算。`Message` 排在 schedule 裡，先後確定，Match 端每次跑都一樣（決定性）。**傳播只負責通知**：每層各自反應（播動畫、閃 UI）、中途攔下（`StopPropagation()`）、掛在父上收子孫的事件。

  ```cpp
  // 計算：System（排在 schedule 裡，先後確定）
  void ApplyDamage(MessageReader<HitLanded> hits, Query<const ChildOf> parents, Query<const Armor> armor,
                   Query<Shield> shields, Query<Health> health, Commands commands) {
      for (const HitLanded& hit : hits.Read()) {
          int amount = hit.amount;
          // 從部位往上走到有 Health 的實體：先護甲（-30%），再護盾（吸收 10），最後扣血
          /* … */
          commands.Trigger(DamageTaken{amount}, hit.part);   // 通知：沿 ChildOf 傳
      }
  }
  // 通知：observer（各層各自反應）
  void FlinchPart(On<DamageTaken> on, /* … */) { /* 部位播受擊 */ }
  void FlashHealthBar(On<DamageTaken> on, Query<const Health> health) {
      if (on.Target() && health.Get(*on.Target())) { /* 本體的血條閃紅 */ }
  }
  ```

- 第 6 節的三處文件都寫這一段（研究頁第 4 節已寫）。

### 5.6 時機

- **延後**（`Commands::Trigger`）：照現行，在同步點最後一步、resource 那一步之後送；傳播走的是這個同步點套用完的階層。
- **當場**（`ExclusiveWorld::Trigger`、`WorldExecutor::Trigger`）：在呼叫裡整條送完，observer 記的延後變更在整條送完之後一輪一輪套用（現行的 F-12 上限）。
- **途中變更不影響這次的路**：路由關係決定，而關係的來源不能就地寫（DI-KS 29；`Relationship.hpp:213-215` 的 `noInPlaceWrite` 擋 `Write<T>`、`World::GetMut`、`ExclusiveWorld::Modify`），observer 又不准帶 `ExclusiveWorld`，所以換父、刪除、再觸發都是延後變更，在整條傳播送完之後才套用。
- **observer 當場寫的元件值，下一跳讀得到**：observer 可以用 `Write<T>`、`ResMut<T>` 當場改值（現行；`World.cpp:784-793` 每次呼叫做存取驗證）。第 k 跳寫的值，第 k+1 跳的 observer 讀得到；跳的先後有承諾，所以這是決定性的，但同一跳內誰先寫不承諾。這是「事件唯讀」以外的另一條改值的路：**文件提醒作者，沿路的計算仍然交給 System**（第 5.5 節、6.1、6.4）。
- **三條觸發一樣的範圍**：送達、跳的先後、停止、`TriggerOptions`、環。**不一樣、照各條路現行規則、不承諾的**：stamp 與 `Changed<T>`——同步點那條路所有 observer 共用同步點的 stamp（`World.cpp:1323-1325`，`ownStamp=false`），同一個 observer 第二跳起讀不到這個同步點較早的變更（DI-KS 10 已寫）；當場那兩條每次呼叫各取新 stamp（`Executor.cpp:892`，`ownStamp=true`）。observer 的 `MessageReader` 第一跳讀完就推游標，第二跳起讀不到同一批（DI-KS 10「同一次呼叫裡多次 `Read()` 回同一批」只限同一次呼叫）。傳播讓同一個 observer 在一則觸發裡被叫好幾次，這兩點寫進 DI-KS 10 與第 21 節。
- 第一跳的目標在送的時候已經不活著（例：同一個同步點先刪了它）：照現行送給 observer（`Target()` 是它）；它沒有關係，不往上。

### 5.7 環

一次傳播記下走過的實體；下一跳是走過的就停（每個實體最多送一次），留一筆 Kernel 自己的診斷紀錄 `PropagationCycle`（事件名、原本的目標、走回的那個實體、記錄者〔觸發的 System／observer／hook 或 `Host`〕、schedule、步），經 `World::Diagnostics<PropagationCycle>()` 讀、`TakeDiagnostics` 取走（同 `RejectedRelationship`、`RejectedSpawn`）。**不是錯誤**：Run 不停、World 不中斷、觸發照常回 Ok。

| 選項 | 取捨 |
|---|---|
| (a) 回錯誤（修訂 0） | 告知最強；但 DI-KS 31 允許環存在（「不查環」），傳播會把一個合法的資料狀態變成讓 Run 停下的錯誤，World 外面的觸發還會讓 World 中斷——等於替外面決定了處理 |
| **(b) 停下＋診斷紀錄（本卡判）** | 和 Kernel 對「允許但異常的資料」的慣例一致（`RejectedRelationship`、`RejectedSpawn`、`DroppedMessages`）；外面要停就讀紀錄自己停；despawn 的走訪遇到環也是靜默結束（`World.cpp:935-947`），只是那裡沒有可告知的對象 |
| (c) 靜默停下 | 作者會以為事件到了根，違反「錯誤只告訴外面發生了什麼」的告知面 |

用「走過的」不用深度上限：精確、沒有要調的常數。屬職責清單第 (8) 項「診斷紀錄」之內，不是清單多一項。

### 5.8 錯誤

- observer 在某一跳回 Err：停在那一跳（後面的跳不送），錯誤訊息照現行包一層，再加上這一跳的實體與原本的目標。
- 不新增錯誤碼；環是診斷紀錄（第 5.7 節）。

### 5.9 登記表、指紋、維修通道

- `EventInfo::propagateAlong`（第 5.1 節）。
- 測試側的 Registry 指紋（`RegistryFingerprint.hpp`）逐筆多收 `propagateAlong`；指紋的涵蓋檢查加這一欄。J-18、J-20、`InitialValueTests.cpp:651` 的 golden 登記裡沒有事件（`git grep "Event<"` 在那幾個檔無結果），預期不變（第 7.3 節，第 0 步實測）。
- 權威 Module 的一致性指紋**收**：DI-A 5 收 observer 看的對象與存取（`engine/modules/authority/src/ServerAuthorityStrategy.cpp:395-406`）；傳播決定一個寫決策資料的 observer 會被哪些實體叫到，兩端宣告不同時結果不同，而「兩端是同一份程式」正是指紋要驗的前提。在 observer 那一段事件名之後加 `propagateAlong`。現在沒有產品用 observer，不改任何 golden；權威的逐項涵蓋檢查（`ConsistencyTests.cpp` 的涵蓋案）加這一欄。這是權威 Module 的改動，只限這一行與它的測試（範圍與停止條件見第 8、11 節）。
- 維修通道（`world_inspection`）的事件型別清單不改；之後要顯示時讀 `EventInfo::propagateAlong`。

### 5.10 回滾、權威、決定性

- 不用新的回滾原語：推送式事件不進快照、重跑重新觸發；傳播只由 World 裡的關係（在快照裡）與事件決定，重跑走出同一條路。
- 決定性：單執行緒、依序；每跳 observer 的順序是現行的名字順序（決定性、不承諾）；跳的順序由關係決定。不需要 xhigh 的敵對檢查（第 8 節）。
- 權威 A/B：Engine 的 Module 與遊戲沒有用推送式事件，A/B 證明的是「沒改到的路沒退步」（第 7.4 節）；指紋多收的一欄只在有 observer 時寫，核心 PvP 沒有 observer，digest 與指紋都不變。

### 5.11 範圍的限界（本批不做）

- 任意 `Traversal`（研究頁選項 A）、flecs 式 observer 端 up（選項 C）。
- 「預設不傳、observer 打開」的模式。
- 傳播途中改事件內容（Q2），含「同一跳只允許一個 observer 改」的折衷（使用者不採）。
- 實體範圍的 observer（Bevy `EntityWorldMut::observe`）：作者用 `Query` 篩 `Target()`；記成 RC（第 6.3 節）。
- 傳播到視窗（GYO 的視窗不是實體）。
- picking 的事件型別本身（picking P1／P2 的範圍）。
- 元件的 `Add<T>`／`Remove<T>` 不傳播（它們不是 `Registrar::Event` 的型別；Bevy 的生命週期事件也不傳播）。

---

## 6. Design Invariants 與文件（草稿；最終文字在合併前核准時定）

### 6.1 DI-KS 10（改寫推送式那一段；Architecture Delta）

在「推送式（…）」那一段的「observer 是 System…」之前加：

> **傳播**〔`v8-arch-gyo2-kernel-event-propagation`〕：事件型別可以宣告沿一種關係傳播（`using PropagateAlong = R;`，`R` 是關係的來源型別、同一輪內登記過，預設寫 `ChildOf`；沒登記是 R-E4）。帶目標、沒有給 `TriggerOptions{.propagate = false}` 的觸發先送目標，再沿 `R` 一跳一跳往上送，直到沒有下一跳、這一跳有 observer 呼叫 `On<E>::StopPropagation()`（這一跳其餘的 observer 照跑；任一個呼叫就停）、或下一跳是走過的實體（停下，留一筆診斷紀錄 `PropagationCycle`，不是錯誤；每個實體最多送一次）。每一跳跑該事件的全部 observer，`Target()` 是這一跳、`OriginalTarget()` 是最初的目標。**跳的先後對作者承諾**（目標 → 父 → 父的父，前一跳跑完才送下一跳）；同一跳內的先後照舊不承諾。一則觸發的整條傳播送完才送下一則；關係的來源不能就地寫（DI-KS 29），換父、刪除都在整條送完之後才套用，所以不影響這一次的路。三條觸發（`Commands`、`ExclusiveWorld`、World 外面）的送達、先後、停止、選項、環都一樣；同一個 observer 在一則觸發裡被叫好幾次時，`Changed<T>` 與 `MessageReader` 照各條路現行的規則（同步點共用 stamp、第二次起讀不到較早的變更；`MessageReader` 第一次讀完就推游標），不承諾。**事件內容在傳播途中唯讀：沿路逐層改數值的計算（例：傷害經護甲減 30%、護盾吸收 10 點）交給 System——寫 `Message`、由排在 schedule 裡的 System 照固定的先後算（Match 端決定性）；傳播只負責通知（每層各自反應、中途攔下、掛在父上收子孫的事件）**（使用者 2026-12-10，`-1210-481-propagation-d-noedit-order`）。observer 用 `Write<T>` 當場寫的元件值，下一跳的 observer 讀得到（跳的先後有承諾），但這不是沿路計算的寫法，計算一樣交給 System。

守衛欄加：`prop:` 各案（`ObserverTests.cpp`）、負向編譯樣本（`GYO_KERNEL_REJECT_EVENT_PROPAGATE_ALONG`、`GYO_KERNEL_REJECT_STOP_PROPAGATION`）、突變 `prop-`。

### 6.1a DI-KS 9（補一句，N1）

「`Commands::Trigger` 依記錄先後送」之後加：「一則觸發若會傳播，它的整條傳播送完才送下一則（DI-KS 10）。」

### 6.1b RC 21（限定字面，Q3 的連帶；Architecture Delta）

RC 21 的「要對作者承諾 observer 的先後」改成「要對作者承諾**同一個觸發點內** observer 的先後」，並補：「一連串送達的先後（DI-KS 9 的記錄順序、DI-KS 10 傳播的跳的先後）不在此限（使用者 2026-12-10 Q3）。」不改的話，日後照字面讀 RC 21 會誤觸發。

### 6.2 DI-KS 15

不改：傳播屬第 (2) 項「事件」之內、`PropagationCycle` 屬第 (8) 項「診斷紀錄」之內，不算職責清單多一項（Bevy 的傳播也在 `bevy_ecs` 的事件裡）；不新增啟動錯誤碼。

### 6.3 新 RC（草稿）

- **RC 31 路徑不夠**：兩個以上的產品或 Module 為了「不是一種關係的路徑」（依事件內容選路、跨到非關係的實體）在 observer 裡手動轉送，或為此登記只用來傳播的關係 → 停下，提「`PropagateAlong` 收路徑型別」（研究頁選項 A，加法）。
- **RC 32 全域 observer 每跳篩選**：量到傳播事件的 observer 呼叫成為熱點，或 Module 必須教作者「每個 observer 開頭先篩 `Target()`」才好用 → 提實體範圍的 observer（另一批，上段）。
- **RC 33 想改事件**：作者或 Module 為了在傳播途中改值，反覆寫「停止＋重新觸發一則改過的事件」來繞，而計算放 System 做不到某個 Feature → 重評 Q2（使用者 2026-12-10 定「不可」）。

### 6.4 System 契約說明頁（`system-contract-page.zh-Hant.md`，作者看的「現況」頁）

新增第 21 節「事件沿父傳播（`PropagateAlong`）」：宣告、停止、某一則不傳、每跳送給誰（全域 observer 篩 `Target()`）、跳的先後、途中變更不影響路、環，**與 5.5 的「逐層改數值交給 System」一段（含例子）**；同一個 observer 被叫好幾次時 `Changed<T>`／`MessageReader` 的注意；當場寫的元件值下一跳讀得到、但計算仍放 System。第 5 節「訊息」那一條補一句連到第 21 節。實作合併時才寫（這一頁只寫現況）。

### 6.5 其他

- `kernel.zh-Hant.md` 開頭的更新紀錄加一條；RC 21 照 6.1b 改；RC 31～33 加在 RC 30 之後。
- `authority.zh-Hant.md` DI-A 5：一致性指紋收的 observer 欄位加「事件的 `propagateAlong`」一詞（草稿，合併前核准定稿）。
- 游標宣告（`event-cursor-declaration.zh-Hant.md`）不改（已核准的紀錄）；DI-KS 10 是現行條文。
- Kernel 事件的三處文件＝研究頁（已寫）、本宣告（5.5）、`kernel.zh-Hant.md` DI-KS 10（6.1）＋System 契約說明頁（6.4）；後兩處在第 4 步寫。

---

## 7. 測試、突變、判定的變更

### 7.1 案例（`tests/common/kernel/ObserverTests.cpp` 追加，標記 `[prop-…]`；ctest `kernel.*` 的 `cpu` 標籤）

| # | 案例 | 守的契約 |
|---|---|---|
| 1 | 子、父、祖父三層，延後觸發到子：observer 依序看到三個 `Target()`，`OriginalTarget()` 都是子 | 5.2 的送達與先後 |
| 2 | 同上，當場觸發（`ExclusiveWorld::Trigger`）與 World 外面觸發（`WorldExecutor::Trigger`）各一 | 三條觸發一樣 |
| 3 | 沒宣告傳播的事件只送目標 | 現行行為不變 |
| 4 | 沒有目標的觸發不傳；`OriginalTarget()` 空。**讓 id 0 的實體有父**（沒有目標時紀錄的 `entity` 是 0，`Params.hpp:593`；id 0 可能是合法實體，`EntityId.hpp:10`），父的 observer 不能被叫到 | 5.2 |
| 5 | `TriggerOptions{.propagate=false}`：`Commands`、`ExclusiveWorld`、`WorldExecutor` 三條各一，只送目標 | 5.4 |
| 6 | `StopPropagation()`：**停止的 observer 名字排在前面**（現行依名字排序），同一跳排在它後面的 observer 照跑，下一跳不送 | 5.3 |
| 7 | 停的一方贏：同一跳兩個 observer、一個停；把名字對調（先後換）結果相同。停的在前面時也要停（殺「每次叫 observer 前重設旗標」） | 5.3 |
| 8 | 沿作者的關係 `R`：同一實體的 `ChildOf` 與 `R` 指向不同實體，只走 `R` | 5.1 |
| 9 | 延後觸發走同步點套用後的階層：同一窗先換父、再觸發，新父收到、舊父沒收到 | 5.6 |
| 10 | 途中變更：第一跳的 observer 記「把父刪掉」與「換父」，這次仍送到原本的父；整條送完才套用。另一個 observer 在第一跳用 `Write<T>` 寫一個值，第二跳的 observer 讀得到 | 5.6 |
| 11 | 同一同步點兩則觸發：第一則的每一跳都在第二則的第一跳之前 | 5.2 |
| 12 | 當場觸發：observer 記的延後變更在整條送完之後才套用（中間的跳讀不到） | 5.6 |
| 13 | 尾巴接進環（X 的父是 A，A 的父是 B，B 的父是 A）：X、A、B 各送一次，觸發回 Ok，留一筆 `PropagationCycle`（原本的目標 X、走回的 A）。observer 自己數呼叫次數，超過 8 次就回 Err、訊息帶 `[prop-cycle-unbounded]`（沒有環偵測時以失敗加標記結束，不靠逾時；`run_mutations.py:45-50` 的逾時不算 killed） | 5.7 |
| 14 | 中間一跳的 observer 回 Err：後面的跳不送，錯誤含這一跳與原本的目標 | 5.8 |
| 17 | 一個元件與一個傳播事件用同一個編號（ComponentId＝EventTypeId）：`Add<T>`／`Remove<T>` 的 observer 只送格的實體、不傳播 | 5.11 |
| 18 | （權威的 `ConsistencyTests.cpp`）兩邊只差一個事件的 `propagateAlong` 時一致性指紋不同；逐項涵蓋加這一欄 | 5.9 |
| 15 | `FrozenRegistry::Events()` 交出 `propagateAlong`；沿未登記的關係是 R-E4 | 5.1 |
| 16 | 決定性：同一個 World 建兩次各跑一次，送達序列（observer 名、`Target()`）相同 | 5.10 |

負向編譯樣本（`tests/common/kernel/compile_fail/`，ctest `kernel.*_compile_fail`）：`PropagateAlong` 不是關係的來源（`GYO_KERNEL_REJECT_EVENT_PROPAGATE_ALONG`）；沒宣告傳播的 `On<E>` 呼叫 `StopPropagation()`。

### 7.2 突變（`docs/architecture/plans/kernel/scripts/mutations.json`，前綴 `prop-`；D184：只跑新加的與 find 落在改動範圍的既有 `obs-`）

| 突變 | 預期殺它的案例 |
|---|---|
| `prop-only-target`（不往上） | 1、2、8 |
| `prop-stop-skips-rest-of-hop`（停止連同這一跳其餘的一起停） | 6 |
| `prop-stop-last-writer`（每次叫 observer 前重設停止旗標；GYO 沒有「開回」的呼叫，所以這是「最後寫的算數」的等價） | 7 |
| `prop-ignore-options-deferred`／`-exclusive`／`-host`（三條路各一，各自忽略 `TriggerOptions`） | 5 |
| `prop-original-is-current`（`OriginalTarget()` 回這一跳） | 1 |
| `prop-hardcoded-childof`（寫死 `ChildOf`） | 8 |
| `prop-untargeted-propagates`（沒有目標也走） | 4 |
| `prop-apply-between-hops`（每跳之間先套用延後變更） | 10、12 |
| `prop-next-trigger-interleaves`（兩則觸發交錯送） | 11 |
| `prop-no-cycle-check`（拿掉環偵測；expect `prop-cycle-unbounded`） | 13 |
| `prop-cycle-checks-origin-only`（只和原本的目標比） | 13 |
| `prop-cycle-no-record`（停下但不留紀錄） | 13 |
| `prop-err-continues`（Err 後繼續往上） | 14 |
| `prop-unregistered-accepted`（未登記的關係不拒） | 15 |
| `prop-info-empty`（`propagateAlong` 不填） | 15、指紋涵蓋 |
| `prop-lifecycle-propagates`（`Add<T>` 也讀事件的傳播宣告） | 17 |
| `au-fp-propagate-dropped`（權威指紋不收 `propagateAlong`；`authority_mutations.json`） | 18 |

改到 `RunObservers` 呼叫處的既有 `obs-` 突變（find 落在 `World.cpp` 的 `deliver`、`Executor.cpp` 的 `RunTriggered`）若 find 不再命中，照「改寫 find、killed 數不少於基準」處理，逐條記在 dev_log。

### 7.3 判定的變更（改判定的檢證）

**沒有要放寬或刪除的既有判定。** 預期只有收緊：

| # | 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著？ | 證據 |
|---|---|---|---|---|---|---|
| J1 | 測試側 Registry 指紋的涵蓋檢查（`CoverageTests.cpp`、`ObserverTests.cpp` 的指紋案例） | 指紋看得到登記表的每個欄位 | 無 | 多看 `propagateAlong` | — | 第 3 步新案例 |
| J2 | 權威一致性指紋的逐項涵蓋（`ConsistencyTests.cpp`） | 兩端登記不同時指紋不同（DI-A 5） | 無 | 多看 `propagateAlong` | — | 第 3 步案例 18 |

**預期不變**（變了就停下回報）：權威一致性指紋的 golden（核心 PvP 沒有 observer）；J-18 golden（`RegistryTests.cpp:41-42`）、J-20 三份 golden（`SchedulerTests.cpp:148-169`）、`InitialValueTests.cpp:651` 的 golden、J-32 World 摘要 golden、既有 `obs-` 與 J-59 全部案例的期望值、`ObserverTests.cpp` 既有 34 案。第 0 步先確認 golden 的登記裡沒有事件；若有，golden 會變，照改判定的檢證另寫一列、交使用者同意後才改。

### 7.4 受け入れ判定

- `kernel.*` 全過；新案例全過；7.2 的突變全部 killed；改寫 find 的既有突變 killed 數不少於基準；負向樣本各以自己的標記失敗。
- 依賴 Kernel 的其他 ctest（transform、physics_3d、rollback、authority、ui、`object_fps_pvp.*`）不改程式、全過。
- L1 三平台通過（draft PR 手動 dispatch）。
- 權威 A/B：主 checkout `build/evidence/gyo2-mode-config/ab.py`（`gyo_object_fps_pvp_core_script --report --check`），base＝實作開始時的 `origin/gyo2`、head＝本批，同一台 macOS，digest 與 report **逐位元組相同**。證明範圍：沒有產品用推送式事件，證明的是沒改到的路沒退步；新程式由 7.1、7.2 證明。Linux 主機可用時再跑，沒跑寫未跑。執行加逾時（`probe-runs-need-timeout`）。
- 判定不看計時。

---

## 8. 子批、模型與檔位、估時

```text
prop  kernel-event-propagation
├─ 第 0 步  跟上 gyo2、基準建置與 kernel.*、obs- 突變基準、確認 golden 的登記沒有事件 ｜Opus／medium
├─ 第 1 步  PropagateAlong 的編譯期檢查與登記（R-E4）、EventInfo、On<E> 的兩個函式、
│           TriggerOptions 與延後紀錄的旗標、負向樣本                                  ｜Opus／high
├─ 第 2 步  送達函式（傳播迴圈、停止、環與 PropagationCycle 紀錄、Err）＋同步點 deliver 與
│           RunTriggered 接上（含 TriggerFrom／TriggerFromHost 的選項傳遞）；權威指紋一行 ｜Opus／high
├─ 第 3 步  prop- 案例 18 案與突變（逐條確認案例殺得掉它的突變）、指紋涵蓋           ｜Opus／high
├─ 第 4 步  DI-KS 9／10、RC 21 與 31～33、kernel 頁紀錄、DI-A 5、System 契約說明頁第 21 節、
│           A/B、dev_log、HANDOFF                                                        ｜Opus／medium
└─ 第 5 步  設計審查＋純淨 Code Review → 合併前核准頁                                ｜Opus／high、Fable／high
```

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 宣告的敵對式檢查 | Opus／high，脈絡分離（只給本宣告與使用者的決定） | 上段；ultracode 起點 high |
| 實作者 | Opus／high | 上段不用小模型；決定性的邏輯照使用者 11-19 用 high |
| 設計審查（code review） | Opus／high（唯讀） | navigator |
| 純淨 Code Review | Fable／high（機制級；`pure-code-reviewer`，只給 git 範圍） | navigator、`pure-review-fable-only-for-mechanism` |
| 改判定的驗證者 | 不需要（7.3 沒有放寬）；7.3 的 golden 若變了才開，Opus／high | — |

**不用 xhigh**：傳播是單執行緒依序的迴圈，沒有時序或並行；決定性來自現行的 observer 順序與 World 裡的關係，由 7.1 第 7、11、16 案守。

**估時**（不含使用者核准與 CI 等待）：

| 步 | 估時 |
|---|---|
| 本宣告與檢查（修訂 0、1） | 3 h |
| 第 0 步 | 0.5 h |
| 第 1 步 | 3 h |
| 第 2 步 | 3.5 h（含權威一行） |
| 第 3 步 | 5 h（18 案、約 19 條突變，每條重建驗證） |
| 第 4 步 | 1.5 h |
| 第 5 步 | 2.5 h（兩份審查、修正、L1 緩衝） |
| **實作合計（第 0～5 步）** | **16 h**；含宣告約 19 h（修訂 0 的 13 h 依檢查 S7 上調） |

---

## 9. 和其他卡的關係

| 卡 | 關係 |
|---|---|
| picking #479（P1～P6） | P1 是純函式庫、不依賴本批，可以並行。**P2 等本批合併才開**（`-1210-479-order-b-kernel-first`）：P2 用本批的 `PropagateAlong = ChildOf`、`Commands::Trigger`、`StopPropagation()`；`PointerEntered`／`PointerLeft` 不宣告傳播。P2 的 observer 那一路的測試（父實體的 observer 收到子實體的事件、中途停止、兩路順序一致）建在本批的契約上。 |
| UI 節點模型 B #482（`local_f00dade8` 寫宣告中） | B 讓每個 UI 元素是實體、`ChildOf` 接成樹；picking 的 Trigger 從被指的元素開始，本批沿元素樹往上。本批不改 UI 任何檔；B 的實作不依賴本批（B 只用 `ChildOf`），兩邊並行。B 若要元素上的 observer（例：按鈕的點擊行為改成 observer），用本批的傳播與「篩 `Target()`」寫法；實體範圍的 observer 不在本批（RC 32）。 |
| I4-ui #474 第二段 | 前置是 P1、本批、P2、P3（P3 另等 #482 B 的實作）。本批的時程直接影響 P2 的開始。 |
| #472 卡 2 `gyo.ui` | 不相干（不碰同一批檔）。 |
| 其他動 Kernel 的批 | 動工時 `git fetch`＋`merge` 跟上 `gyo2`，用 `gh pr diff --name-only` 查開著的 PR 有沒有動 `engine/ecs/kernel`、`tests/common/kernel`、kernel 的 `mutations.json`、`kernel.zh-Hant.md`、`system-contract-page.zh-Hant.md`；撞到先回報。 |

---

## 10. 本卡自己判的（隨動工前核准，可推翻）

- 名字：`PropagateAlong`（型別上的宣告，讀作「沿 R 傳播」）、`StopPropagation()`（DOM 的詞；只有停、沒有開，所以不用 Bevy 的 `propagate(bool)`）、`OriginalTarget()`（Bevy `original_event_target`）、`TriggerOptions`（Bevy `trigger_with` 的對應）、`PropagationCycle`（診斷紀錄）。
- 停的一方贏；不做「預設不傳」模式；沒有目標不傳。
- 沿未登記的關係用既有 R-E4，不新增啟動錯誤碼。
- 環＝停下＋診斷紀錄，不是錯誤（第 5.7 節的比較；修訂 0 是錯誤）。
- 權威的一致性指紋收 `propagateAlong`（修訂 0 是不收）。
- 「預設 `ChildOf`」做成文件與範例的寫法，不做不寫型別的宣告（第 4 節）。
- 實體範圍的 observer 不收進本批（RC 32）。
- 研究頁、本宣告、實作同一張 PR（#481；`fewer-prs`）。PR 標題在實作開始時改成 `feat(kernel): 推送式イベントを関係に沿って伝播する（v8-arch-gyo2-kernel-event-propagation）`。

---

## 11. 停止條件

- 實作估時（16 h）超過 1.5 倍（24 h），或單一問題查超過 2 小時。
- 要改 `RunObservers` 以外的觸發語意、要動關係的維護、要加實體範圍的 observer、要新增啟動錯誤碼或錯誤碼；權威 Module 要改第 5.9 節那一行與它的測試以外的地方。
- 7.3 的「預期不變」有一項變了，或要放寬、刪除任何既有判定。
- 依賴 Kernel 的其他 ctest 需要改程式才過。

碰到就停下，更新 HANDOFF 的現況，回報主會話。

---

## 12. 檢查與核准

1. 宣告的敵對式檢查（Opus／high，脈絡分離）→ 修訂（已做，第 13 節）。
2. 動工前核准頁送主會話；使用者核准後才動工（第 0 步）。
3. 第 5 步後交合併前核准頁（DI-KS 10、RC 31～33 的最終文字、System 契約說明頁第 21 節、A/B 結果）。合併只在使用者說「合併」時由主會話做。

---

## 13. 修訂 0 的敵對式檢查怎麼處理

檢查者 Opus／high，脈絡分離（只給本宣告、使用者的決定與專案規則）。引用的程式位置核對無誤；觸發路徑沒有漏（`RunObservers(ObserverTrigger::Event…)` 只有兩個呼叫點）；golden 預期不變成立。

| # | 指出 | 處理 |
|---|---|---|
| B1 | 環的突變靠逾時，`run_mutations.py:45-50`、`:192-194` 把逾時記成存活，驗收做不到 | 採。第 13 案的 observer 數呼叫次數、超過就以標記失敗（7.1、7.2）；本卡讀 `run_mutations.py` 確認 |
| S1 | `requires` 沒有標記，負向樣本比對不到 | 採。改帶標記的 `static_assert`（5.3） |
| S2 | 「observer 只能記延後變更」不對；路不變的理由是 DI-KS 29；當場寫的值下一跳讀得到 | 採。5.6、6.1、6.4 改寫並提醒計算仍交給 System；本卡讀 `Relationship.hpp:213-215` 確認 |
| S3 | 三條路的 stamp 與游標不一樣 | 採。「一樣」限縮到送達、先後、停止、選項、環；`Changed<T>`／游標照現行、不承諾（5.6、6.1） |
| S4 | 環回錯誤和 DI-KS 31 允許環、Kernel 的診斷紀錄慣例不一致；沒寫中斷與否 | 採。改成停下＋診斷紀錄，列三個選項比較（5.7）；不新增錯誤碼；第 13 案改成尾巴接進環 |
| S5 | 權威指紋不收的理由站不住 | 採。收進去，範圍限一行與測試（5.9、7.1 案 18、停止條件） |
| S6 | 案例與突變的洞（選項三條路、停止的 observer 排前、id 0、`Add<T>` 撞號） | 採。案 4、5、6、7 改寫、加案 17；突變拆成三條路各一 |
| S7 | 13 h 偏樂觀 | 採。實作 16 h，停止線 24 h |
| S8 | RC 21 的字面沒改 | 採。6.1b（Architecture Delta，交使用者同意） |
| N1 | DI-KS 9 補一句 | 採（6.1a） |
| N2 | 「同一輪結束前」的寫法與之後一輪 | 採（5.1） |
| N3 | 沒有不寫型別的預設，和 Bevy 字面不同 | 採。列進第 4 節偏離表；不加第二種寫法 |
| N4 | `On<Add<T>>` 的 `OriginalTarget()` | 採（5.2：只給事件型別） |
| N5 | 研究頁修訂 1 未 commit | 檢查時的狀態；已在 `19ebf4e49` 提交 |

## 修訂紀錄

- 2026-12-10 修訂 0：初版。照使用者的決定（Q1＝D、Q2＝不可、Q3＝承諾）與研究頁修訂 1 寫。
- 2026-12-10 修訂 1：照敵對式檢查（第 13 節）改：環改成診斷紀錄、權威指紋收傳播欄、`StopPropagation` 的拒絕帶標記、途中變更的理由改引 DI-KS 29 並寫明當場寫的值與 stamp／游標、RC 21 限定字面、DI-KS 9 補句、案例 18 案與突變約 19 條、實作 16 h。

