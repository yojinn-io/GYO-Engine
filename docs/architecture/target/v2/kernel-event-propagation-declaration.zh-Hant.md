# 事前宣告：Kernel 推送式事件沿關係傳播（`v8-arch-gyo2-kernel-event-propagation`）

**修訂 0**（2026-12-10）。Owner：「研究卡」Kernel 事件傳播（GYO2 主會話開，回報主會話）。分支 `claude/gyo2-kernel-event-propagation-9241d9`，PR #481（draft，開向 `gyo2`；研究頁、本宣告與之後的實作同一條功能線、同一張 PR）。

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

推送式事件（`Event`＋`Observer`）多一種能力：事件型別宣告沿一種關係傳播（預設寫 `ChildOf`，也可以是作者用 `Registrar::Relationship<R>()` 登記的關係）。帶目標的觸發先送目標，再沿那種關係一跳一跳往上送，直到沒有下一跳、有 observer 停止、或這一則觸發說不傳。延後（`Commands::Trigger`）與當場（`ExclusiveWorld::Trigger`、`WorldExecutor::Trigger`）三條觸發都支援。事件內容在傳播途中唯讀；逐層改數值的計算交給 System。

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
| 路徑 | 任意 `Traversal`（`traversal.rs:28-52`） | 一種關係 `R` | Bevy 樹內自訂的 `Traversal` 只有「`ChildOf` 走完再跳視窗實體」兩個（`bevy_picking/src/events.rs:121-153`、`bevy_input_focus/src/lib.rs:248-266`），GYO 的視窗不是實體 | 作者要的路不是一種關係時，登記一種關係（例 `ForwardsTo`）並自己維護它的目標 |
| 模式 | `auto_propagate` 與「預設不傳、observer `propagate(true)`」兩種 | 只有「宣告了就傳、可以停」 | Bevy 樹內只用 `auto_propagate`（研究頁 1.1） | 要「預設不傳」：不宣告傳播，observer 自己 `Commands::Trigger` 給父（延到下一輪） |
| 停止 | 共用旗標、最後寫的算數（`event/trigger.rs:323-326`） | 這一跳有任一個 observer 停就停 | GYO 不承諾同一點內 observer 的先後（DI-KS 10） | 0 |
| 改事件 | `On<E>` 有 `DerefMut`（`observer/system_param.rs:171-175`） | 唯讀（Q2） | 同上；使用者定計算交給 System | 逐層計算寫成 System（第 5.5 節） |
| 原本的目標 | `original_event_target()` | `OriginalTarget()` | 無 | 0 |
| 某一則不傳 | `trigger_with(event, state)`（`system/commands/mod.rs:1172-1177`、`observer/mod.rs:78-80`） | `Trigger(event, target, TriggerOptions{.propagate = false})` | 無 | 0 |
| 每跳送給誰 | 全域 observer＋盯著該實體的 observer（`event/trigger.rs:194-241`） | 全域 observer（GYO 只有這種） | GYO 沒有實體範圍的 observer | 作者在 observer 裡用 `Query` 篩 `Target()`（Bevy 自己的測試 `observer_propagating_world_skipping`，`observer/mod.rs:1435-1454`） |
| 環 | 不查，會卡死（`traversal.rs:14-18`） | 走到走過的實體就停、回錯誤 | DI-KS 31「Kernel 自己的走訪會結束」 | 0 |
| 途中變更 | `DeferredWorld` 不做結構變更 | observer 只記延後變更，整條傳播送完才套用 | 無；flecs `script.input` 也是先讀父（`src/addons/script/modules/input.c:201-202`） | 0 |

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
- `R` 必須在同一輪結束前登記成關係（`ChildOf` 一定在）：建 Plan 時解析，沒有登記是既有的 **R-E4**（「references a … type that is not registered」，`src/Registry.cpp:348-359` 那一型；不新增啟動錯誤碼，DI-KS 15 的清單不變）。
- `EventInfo` 加 `propagateAlong`（那種關係來源元件的名字＝`R::kRelationship.source`；不傳播時空字串），由 `FrozenRegistry::Events()` 交出（唯讀登記表）。

### 5.2 什麼時候傳、送給誰、先後（Q3）

- **傳的條件**：觸發帶目標、事件型別宣告了 `PropagateAlong`、這一則觸發沒有 `TriggerOptions{.propagate = false}`。沒有目標的觸發不傳。
- **每一跳**跑該事件的全部 observer（照現行的名字順序）；`On<E>::Target()` 是這一跳的實體，`On<E>::OriginalTarget()` 是最初的目標（沒有目標的觸發回空）。
- **下一跳**：這一跳的實體有 `R` 時，是 `R` 指向的實體；沒有就結束。
- **先後（Q3＝承諾）**：目標 → 父 → 父的父……依序送，前一跳的 observer 全部跑完才送下一跳。**同一跳內 observer 的先後照舊不承諾。** 這是一連串送達的先後（同 flecs「自訂事件依發出順序送達」，`docs/ObserversManual.md:2709-2714`），不是 RC 21 說的同一點內的先後，不觸發 RC 21。
- **一則觸發的整條傳播送完，才送下一則觸發**（同步點裡依記錄順序）。

### 5.3 停止

- `On<E>::StopPropagation()`：這一跳其餘的 observer 照跑，下一跳不送。
- 這一跳有任一個 observer 呼叫就停，和誰先跑無關。
- 沒宣告傳播的事件，`On<E>` 沒有這個函式（`requires`，編譯期拒；同 `Event()` 對 `Add<T>` 的寫法，`Params.hpp:1479-1480`）。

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
- **途中變更不影響這次的路**：observer 不准帶 `ExclusiveWorld`，只能記延後變更；那些變更（換父、刪除、再觸發）在整條傳播送完之後才套用。
- 第一跳的目標在送的時候已經不活著（例：同一個同步點先刪了它）：照現行送給 observer（`Target()` 是它）；它沒有關係，不往上。

### 5.7 環

一次傳播記下走過的實體；下一跳是走過的就停，回錯誤：新的 `KernelErrorCode::PropagationCycle`（訊息含事件名、原本的目標、環上的實體），規則名 DI-KS 10。處理照 observer 的 Err（這次 Run 停下；當場觸發回 Err）。理由：DI-KS 31 承諾 Kernel 自己的走訪會結束；靜默停下會讓作者以為事件到了根，錯誤只告訴外面發生了什麼（AGENTS §1.9）。用「走過的」不用深度上限：精確、沒有要調的常數。

### 5.8 錯誤

- observer 在某一跳回 Err：停在那一跳（後面的跳不送），錯誤訊息照現行包一層，再加上這一跳的實體與原本的目標。
- `PropagationCycle` 同上一條。
- 都不是新的錯誤處理規則，照現行 observer 的 Err。

### 5.9 登記表、指紋、維修通道

- `EventInfo::propagateAlong`（第 5.1 節）。
- 測試側的 Registry 指紋（`RegistryFingerprint.hpp`）逐筆多收 `propagateAlong`；指紋的涵蓋檢查加這一欄。J-18、J-20、`InitialValueTests.cpp:651` 的 golden 登記裡沒有事件（`git grep "Event<"` 在那幾個檔無結果），預期不變（第 7.3 節，第 0 步實測）。
- 權威 Module 的一致性指紋（只收 observer 的存取、不收先後，DI-A 5）**不收**：傳播宣告在型別上（編譯期），不改任何 observer 的存取；兩端用同一份程式。
- 維修通道（`world_inspection`）的事件型別清單不改；之後要顯示時讀 `EventInfo::propagateAlong`。

### 5.10 回滾、權威、決定性

- 不用新的回滾原語：推送式事件不進快照、重跑重新觸發；傳播只由 World 裡的關係（在快照裡）與事件決定，重跑走出同一條路。
- 決定性：單執行緒、依序；每跳 observer 的順序是現行的名字順序（決定性、不承諾）；跳的順序由關係決定。不需要 xhigh 的敵對檢查（第 8 節）。
- 權威 A/B：Engine 的 Module 與遊戲沒有用推送式事件，A/B 證明的是「沒改到的路沒退步」（第 7.4 節）。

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

> **傳播**〔`v8-arch-gyo2-kernel-event-propagation`〕：事件型別可以宣告沿一種關係傳播（`using PropagateAlong = R;`，`R` 是關係的來源型別、同一輪內登記過，預設寫 `ChildOf`；沒登記是 R-E4）。帶目標、沒有給 `TriggerOptions{.propagate = false}` 的觸發先送目標，再沿 `R` 一跳一跳往上送，直到沒有下一跳、這一跳有 observer 呼叫 `On<E>::StopPropagation()`（這一跳其餘的 observer 照跑）、或下一跳是走過的實體（`PropagationCycle`，錯誤）。每一跳跑該事件的全部 observer，`Target()` 是這一跳、`OriginalTarget()` 是最初的目標。**跳的先後對作者承諾**（目標 → 父 → 父的父，前一跳跑完才送下一跳）；同一跳內的先後照舊不承諾。一則觸發的整條傳播送完才送下一則；observer 記的變更在整條送完之後才套用，所以途中的換父、刪除不影響這一次的路。三條觸發（`Commands`、`ExclusiveWorld`、World 外面）都一樣。**事件內容在傳播途中唯讀：沿路逐層改數值的計算（例：傷害經護甲減 30%、護盾吸收 10 點）交給 System——寫 `Message`、由排在 schedule 裡的 System 照固定的先後算（Match 端決定性）；傳播只負責通知（每層各自反應、中途攔下、掛在父上收子孫的事件）**（使用者 2026-12-10，`-1210-481-propagation-d-noedit-order`）。

守衛欄加：`prop:` 各案（`ObserverTests.cpp`）、負向編譯樣本 `PROPAGATE_ALONG_*`、`STOP_PROPAGATION_*`、突變 `prop-`。

### 6.2 DI-KS 15

不改：傳播屬第 (2) 項「事件」之內，不算職責清單多一項（Bevy 的傳播也在 `bevy_ecs` 的事件裡）；不新增啟動錯誤碼。

### 6.3 新 RC（草稿）

- **RC 31 路徑不夠**：兩個以上的產品或 Module 為了「不是一種關係的路徑」（依事件內容選路、跨到非關係的實體）在 observer 裡手動轉送，或為此登記只用來傳播的關係 → 停下，提「`PropagateAlong` 收路徑型別」（研究頁選項 A，加法）。
- **RC 32 全域 observer 每跳篩選**：量到傳播事件的 observer 呼叫成為熱點，或 Module 必須教作者「每個 observer 開頭先篩 `Target()`」才好用 → 提實體範圍的 observer（另一批，上段）。
- **RC 33 想改事件**：作者或 Module 為了在傳播途中改值，反覆寫「停止＋重新觸發一則改過的事件」來繞，而計算放 System 做不到某個 Feature → 重評 Q2（使用者 2026-12-10 定「不可」）。

### 6.4 System 契約說明頁（`system-contract-page.zh-Hant.md`，作者看的「現況」頁）

新增第 21 節「事件沿父傳播（`PropagateAlong`）」：宣告、停止、某一則不傳、每跳送給誰（全域 observer 篩 `Target()`）、跳的先後、途中變更不影響路、環，**與 5.5 的「逐層改數值交給 System」一段（含例子）**。第 5 節「訊息」那一條補一句連到第 21 節。實作合併時才寫（這一頁只寫現況）。

### 6.5 其他

- `kernel.zh-Hant.md` 開頭的更新紀錄加一條；RC 31～33 加在 RC 30 之後。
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
| 4 | 沒有目標的觸發不傳；`OriginalTarget()` 空 | 5.2 |
| 5 | `TriggerOptions{.propagate=false}`：延後、當場各一，只送目標 | 5.4 |
| 6 | `StopPropagation()`：同一跳其餘 observer 照跑，下一跳不送 | 5.3 |
| 7 | 停的一方贏：同一跳兩個 observer、一個停；把名字對調（先後換）結果相同 | 5.3 |
| 8 | 沿作者的關係 `R`：同一實體的 `ChildOf` 與 `R` 指向不同實體，只走 `R` | 5.1 |
| 9 | 延後觸發走同步點套用後的階層：同一窗先換父、再觸發，新父收到、舊父沒收到 | 5.6 |
| 10 | 途中變更：第一跳的 observer 記「把父刪掉」與「換父」，這次仍送到原本的父；整條送完才套用 | 5.6 |
| 11 | 同一同步點兩則觸發：第一則的每一跳都在第二則的第一跳之前 | 5.2 |
| 12 | 當場觸發：observer 記的延後變更在整條送完之後才套用（中間的跳讀不到） | 5.6 |
| 13 | 環（A 的父是 B、B 的父是 A）：回 `PropagationCycle`、有限步結束、訊息含 A、B | 5.7 |
| 14 | 中間一跳的 observer 回 Err：後面的跳不送，錯誤含這一跳與原本的目標 | 5.8 |
| 15 | `FrozenRegistry::Events()` 交出 `propagateAlong`；沿未登記的關係是 R-E4 | 5.1 |
| 16 | 決定性：同一個 World 建兩次各跑一次，送達序列（observer 名、`Target()`）相同 | 5.10 |

負向編譯樣本（`tests/common/kernel/compile_fail/`，ctest `kernel.*_compile_fail`）：`PropagateAlong` 不是關係的來源（`GYO_KERNEL_REJECT_EVENT_PROPAGATE_ALONG`）；沒宣告傳播的 `On<E>` 呼叫 `StopPropagation()`。

### 7.2 突變（`docs/architecture/plans/kernel/scripts/mutations.json`，前綴 `prop-`；D184：只跑新加的與 find 落在改動範圍的既有 `obs-`）

| 突變 | 預期殺它的案例 |
|---|---|
| `prop-only-target`（不往上） | 1、2、8 |
| `prop-stop-skips-rest-of-hop`（停止連同這一跳其餘的一起停） | 6 |
| `prop-stop-last-writer`（停止改成最後寫的算數） | 7 |
| `prop-ignore-options`（忽略 `TriggerOptions`） | 5 |
| `prop-original-is-current`（`OriginalTarget()` 回這一跳） | 1 |
| `prop-hardcoded-childof`（寫死 `ChildOf`） | 8 |
| `prop-untargeted-propagates`（沒有目標也走） | 4 |
| `prop-apply-between-hops`（每跳之間先套用延後變更） | 10、12 |
| `prop-next-trigger-interleaves`（兩則觸發交錯送） | 11 |
| `prop-no-cycle-check`（拿掉環偵測；執行器的逾時判 killed） | 13 |
| `prop-err-continues`（Err 後繼續往上） | 14 |
| `prop-unregistered-accepted`（未登記的關係不拒） | 15 |
| `prop-info-empty`（`propagateAlong` 不填） | 15、指紋涵蓋 |

改到 `RunObservers` 呼叫處的既有 `obs-` 突變（find 落在 `World.cpp` 的 `deliver`、`Executor.cpp` 的 `RunTriggered`）若 find 不再命中，照「改寫 find、killed 數不少於基準」處理，逐條記在 dev_log。

### 7.3 判定的變更（改判定的檢證）

**沒有要放寬或刪除的既有判定。** 預期只有收緊：

| # | 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著？ | 證據 |
|---|---|---|---|---|---|---|
| J1 | 測試側 Registry 指紋的涵蓋檢查（`CoverageTests.cpp`、`ObserverTests.cpp` 的指紋案例） | 指紋看得到登記表的每個欄位 | 無 | 多看 `propagateAlong` | — | 第 3 步新案例 |

**預期不變**（變了就停下回報）：J-18 golden（`RegistryTests.cpp:41-42`）、J-20 三份 golden（`SchedulerTests.cpp:148-169`）、`InitialValueTests.cpp:651` 的 golden、J-32 World 摘要 golden、既有 `obs-` 與 J-59 全部案例的期望值、`ObserverTests.cpp` 既有 34 案。第 0 步先確認 golden 的登記裡沒有事件；若有，golden 會變，照改判定的檢證另寫一列、交使用者同意後才改。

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
├─ 第 2 步  送達函式（傳播迴圈、停止、環、Err）＋同步點 deliver 與 RunTriggered 接上   ｜Opus／high
├─ 第 3 步  prop- 案例 16 案與突變（逐條確認案例殺得掉它的突變）、指紋涵蓋           ｜Opus／high
├─ 第 4 步  DI-KS 10、RC 31～33、kernel 頁紀錄、System 契約說明頁第 21 節、A/B、dev_log、HANDOFF ｜Opus／medium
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
| 本宣告與檢查（已在做） | 2 h |
| 第 0 步 | 0.5 h |
| 第 1 步 | 2.5 h |
| 第 2 步 | 3 h |
| 第 3 步 | 4 h |
| 第 4 步 | 1 h |
| 第 5 步 | 2 h |
| **實作合計（第 0～5 步）** | **13 h**；含宣告約 15 h |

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

- 名字：`PropagateAlong`（型別上的宣告，讀作「沿 R 傳播」）、`StopPropagation()`（DOM 的詞；只有停、沒有開，所以不用 Bevy 的 `propagate(bool)`）、`OriginalTarget()`（Bevy `original_event_target`）、`TriggerOptions`（Bevy `trigger_with` 的對應）、`PropagationCycle`。
- 停的一方贏；不做「預設不傳」模式；沒有目標不傳。
- 沿未登記的關係用既有 R-E4，不新增啟動錯誤碼。
- 環回錯誤（不是靜默停、不是診斷紀錄）。
- 權威的一致性指紋不收傳播宣告。
- 實體範圍的 observer 不收進本批（RC 32）。
- 研究頁、本宣告、實作同一張 PR（#481；`fewer-prs`）。PR 標題在實作開始時改成 `feat(kernel): 推送式イベントを関係に沿って伝播する（v8-arch-gyo2-kernel-event-propagation）`。

---

## 11. 停止條件

- 實作估時（13 h）超過 1.5 倍（19.5 h），或單一問題查超過 2 小時。
- 要改 `RunObservers` 以外的觸發語意、要動關係的維護、要加實體範圍的 observer、要新增啟動錯誤碼。
- 7.3 的「預期不變」有一項變了，或要放寬、刪除任何既有判定。
- 依賴 Kernel 的其他 ctest 需要改程式才過。

碰到就停下，更新 HANDOFF 的現況，回報主會話。

---

## 12. 檢查與核准

1. 宣告的敵對式檢查（Opus／high，脈絡分離）→ 修訂。
2. 動工前核准頁送主會話；使用者核准後才動工（第 0 步）。
3. 第 5 步後交合併前核准頁（DI-KS 10、RC 31～33 的最終文字、System 契約說明頁第 21 節、A/B 結果）。合併只在使用者說「合併」時由主會話做。

---

## 修訂紀錄

- 2026-12-10 修訂 0：初版。照使用者的決定（Q1＝D、Q2＝不可、Q3＝承諾）與研究頁修訂 1 寫。
