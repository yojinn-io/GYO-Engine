<!-- batch: v2-kernel-event-propagation-research -->
# Kernel 推送式事件的傳播：研究頁（修訂 1，已定）

Owner：「研究卡」Kernel 事件傳播（GYO2 主會話 2026-12-10 開，回報主會話）。分支 `claude/gyo2-kernel-event-propagation-9241d9`，開向 `gyo2`。研究 Opus 5.5／high；flecs 與 Unity Entities 的偵察交給一個子 agent（general-purpose，Opus／high，只讀），結論中的關鍵引用由本卡抽查過（第 1.2 節註）。

**只研究、不實作。** 事前宣告：[`kernel-event-propagation-declaration.zh-Hant.md`](../kernel-event-propagation-declaration.zh-Hant.md)（`v8-arch-gyo2-kernel-event-propagation`）。

**已定（修訂 1，2026-12-10）**：使用者原話（side chat `local_45789bd7`，主會話轉交並在 transcript 核對；之前使用者問過「Q2不能改，還有收益嗎？」）：「Q1 D、Q2 不可（把交給System處理寫到文檔中。）、Q3 承諾」（HANDOFF `v8-arch-gyo2-1210-481-propagation-d-noedit-order`）。
- **Q1＝D**：事件型別宣告沿一種關係傳播（預設 `ChildOf`，也可用作者登記的關係）；`StopPropagation()` 停；單次觸發可以不傳。比過：A Bevy `Traversal` 泛型（約 20 h）／B 只 `ChildOf`（約 14 h）／C flecs 式 observer 端 up（方向相反，不推薦）。
- **Q2＝不可**：傳播途中不能改事件內容。side chat 提過的折衷「同一跳只允許一個 observer 改」（+2～3 h）沒採用。**使用者要求寫進文件**：沿路逐層改數值的計算（例：傷害經護甲減 30%、護盾吸收 10 點）交給 System——用 `Message` 排在 schedule 裡，先後確定，Match 端有決定性；傳播只負責通知（每層各自反應、中途攔下、掛在父上收子孫的事件）。寫法見第 4 節「逐層改數值」。
- **Q3＝承諾**「目標 → 父 → 父的父」的順序；同一跳內照舊不承諾；不算觸發 RC 21（第 5.2 節）。
- **連帶**：UI 節點模型選 B（`v8-arch-gyo2-1210-482-ui-node-model-b`：載入後每個 UI 元素一個實體、`ChildOf` 接成樹），picking 的 Trigger 從被指的元素開始、走完整條路；第 4 節的 UI 那一段照此改寫。

**起點**（HANDOFF `v8-arch-gyo2-1210-479-q2-c-and-kernel-propagation`、`-1210-479-order-b-kernel-first`）：picking 研究 #479 的 Q2 使用者選 C——picking 的事件兩種都發，`Message`＋路徑，加上 Trigger 到 target 並沿 `ChildOf` 往父傳播。原話：「Engine 和 Bevy 一樣的設計，2種都有，你去查一下文檔。這個是特別提過的。」「不是要完全抄，是看別人背後的取捨，再看我們自己。我們已經有了和Bevy的機制，那麼可以參考來完善設計。」「我選C，Kernel 要補「沿 ChildOf 傳播」」。先後選 B：本卡（與之後的 Kernel 實作批）合併後 picking 才開 P2，在 I4-ui #474 第二段的關鍵路徑上。

---

## 0. 結論

- **推薦 D：事件型別宣告「沿哪一種關係傳播」（預設寫 `ChildOf`，作者自己登記的關係也可以），observer 用 `StopPropagation()` 停止往上，觸發時可以讓這一則不傳。** 形狀照 Bevy 的 `#[entity_event(propagate = …, auto_propagate)]`＋`On::propagate(false)`＋`trigger_with`；和 Bevy 不同的三處：(1) 路徑只能是一種關係，不是任意讀元件的 `Traversal`；(2) 只有「宣告了就傳、可以停」一種模式，沒有 Bevy 的「預設不傳、observer 打開」；(3) 停止是「這一跳有任一個 observer 說停就停」，不是最後寫的那個算數。三處的理由都在第 3 節：(1) Bevy 樹內自訂的 `Traversal` 只有兩個，都是「`ChildOf` 走完再跳到視窗實體」，GYO 的視窗不是實體；其他路徑作者可以登記一種關係來表達。(2)(3) GYO 不承諾同一點內 observer 的先後（DI-KS 10），Bevy 的寫法會讓結果取決於不承諾的先後。
- **加傳播要碰的地方只有一處匯合點**：三條觸發路徑（`Commands::Trigger` 在同步點最後一步、`ExclusiveWorld::Trigger`、World 外面的 `WorldExecutor::Trigger`）都走 `World::RunObservers`（`World.cpp:755`）。傳播就是在它外面包一圈「跑這一跳 → 找下一跳」。找下一跳用現成的型別抹除 `RelationshipOps::targetOf`（`detail/RelationshipOps.hpp:28-31`），不用新的儲存讀取。
- **observer 中途記的變更不影響這一次傳播的路徑**：observer 只能記延後變更（不准帶 `ExclusiveWorld`），所以一次傳播走完之前，階層不動。這和 Bevy（observer 拿 `DeferredWorld`）、flecs `script.input`（送之前先讀父）一樣。
- **回滾不用新的原語**：推送式事件不進快照、重跑時重新觸發（游標宣告 3.3）；傳播的路徑只由 World 裡的關係與事件決定，重跑走出同一條路。
- **估時**：D 的實作批約 15 h（第 7 節）；A 約 20 h；B 約 14 h；C 不估（不推薦，第 3 節）。
- **要使用者判的**：Q1 選項（推薦 D）；Q2 傳播途中可不可以改事件內容（Bevy 可以；推薦不可以）；Q3 確認「一跳一跳的先後」對作者承諾、不算觸發 RC 21（推薦承諾）。第 6 節。**修訂 1：三件都照推薦定案**（開頭「已定」）。

---

## 1. 別家怎麼做（讀源碼）

### 1.1 Bevy（主參考，`~/Code/GitHome/bevy` 6a911653f）

| 項目 | 做法 | 出處 |
|---|---|---|
| 路徑由誰定 | `Traversal<D>`：一個唯讀的 QueryData，`traverse(item, &event) -> Option<Entity>` 回下一個實體；`()` 是不走 | `crates/bevy_ecs/src/traversal.rs:28-39` |
| 關係都是路徑 | 每一種 `Relationship` 的 `&R` 自動是 `Traversal`，走到它的目標 | `traversal.rs:41-52` |
| 環 | 不檢查：「Infinite loops are possible, and are not checked for」，由 `Traversal` 的實作者寫明、使用者自己避開 | `traversal.rs:14-18`、`:43-45`；`event/mod.rs:252-254`（「these aren't detected for performance reasons」） |
| 事件型別的宣告 | `#[entity_event(propagate)]` 預設沿 `ChildOf`；`propagate = T` 指定 `Traversal`；`auto_propagate` 預設就傳。derive 把 `Event::Trigger` 設成 `PropagateEntityTrigger<AUTO, Self, T>` | `crates/bevy_ecs/macros/src/event.rs:69-135`；說明 `event/mod.rs:237-298` |
| 預設不傳的模式 | 沒有 `auto_propagate` 時，observer 呼叫 `propagate(true)` 才往上 | `event/mod.rs:273-288`；`observer/system_param.rs:126-131` |
| 停止 | `On::propagate(false)`：下一個實體不送，**這一個實體上其餘的 observer 照跑** | `observer/system_param.rs:132-139` |
| 原本的目標 | `On::original_event_target()` | `observer/system_param.rs:118-122` |
| 傳播的迴圈 | 先送目標；之後 `loop`：`propagate` 是 false 就結束；讀目前實體的 `T`、`traverse` 得到下一個，讀不到（實體不在、沒有元件、回 None）就結束；`set_event_target` 改事件的目標，再送 | `event/trigger.rs:298-347` |
| 每一跳送給誰 | `trigger_entity_internal`：**先跑所有全域 observer，再跑盯著這個實體的 observer**；所以全域 observer 每一跳都被叫一次 | `event/trigger.rs:194-241`；測試 `observer_propagating_world`（三層各叫一次）與 `_world_skipping`（全域 observer 自己用 `Query` 篩）`observer/mod.rs:1417-1454` |
| 同一跳內的先後 | `ObserverMap = EntityHashMap<ObserverRunner>`，不承諾 | `observer/centralized_storage.rs:119-127`、`:148` |
| 停止的旗標是共用的 | `propagate` 存在這次觸發的狀態（`PropagateEntityTrigger::propagate`），同一跳的 observer 都改同一個值，**最後寫的算數**；一旦設成 true（預設不傳的模式）之後每一跳都沿用，直到有人設 false | `event/trigger.rs:251-258`、`:323-326` |
| 事件可以改 | `On<E>` 有 `DerefMut`；範例裡盔甲減掉傷害再往上傳 | `observer/system_param.rs:171-175`；`examples/ecs/observer_propagation.rs:85-102` |
| 觸發的時機 | `World::trigger` 當場（`DeferredWorld::trigger_raw` 裡整條傳播跑完）；`Commands::trigger` 進命令佇列，套用時整條跑完；`trigger_with(event, state)` 可以給初始狀態 | `observer/mod.rs:63-80`、`:111-122`；`world/deferred_world.rs:747-776`；`system/commands/mod.rs:1160-1177` |
| 某一則不傳 | picking：`Pointer::propagate` 欄位，Enter／Leave 用 `without_propagate()`，`PointerTraversal` 讀到 false 就回 None；也可以用 `trigger_with` 給 `propagate = false` 的狀態〔後者讀碼推得：`PropagateEntityTrigger` 的 `propagate` 是 pub，未跑〕 | `crates/bevy_picking/src/events.rs:74-104`、`:132-137` |
| 樹內自訂的 `Traversal` | 只有兩個：`PointerTraversal`（picking）與 `WindowTraversal`（`bevy_input_focus`），都是「有 `ChildOf` 就往父，沒有就跳到視窗實體」 | `bevy_picking/src/events.rs:121-153`；`crates/bevy_input_focus/src/lib.rs:248-266` |
| 樹內用哪種模式 | 都是 `auto_propagate`（picking 十二種、`bevy_input_focus`、`bevy_ui_widgets` 的 dialog／menu）；沒有 `auto_propagate` 的 `propagate` 只出現在 `bevy_ecs` 自己的測試 | `git grep "entity_event(propagate"`、`git grep auto_propagate`（`crates`、`examples`） |
| 停止的實際用法 | `bevy_feathers` 的控制項在處理完 press／drag 後 `propagate(false)` | 例 `crates/bevy_feathers/src/controls/number_input.rs:957`、`color_plane.rs:314` |
| picking 的順序 | 先 `commands.trigger`，再寫 Message | `bevy_picking/src/events.rs:1112-1113` |

**Bevy 背後的取捨**（本卡的讀法）：`Traversal` 做成任意 QueryData，是為了「走完 `ChildOf` 再跳到視窗」這種不是單一關係的路；`auto_propagate` 與「預設不傳」兩種模式並存，但樹內只用前者；停止旗標共用、最後寫的算數，是因為 Bevy 本來就不承諾 observer 先後、也不追求決定性；不查環是為了效能，責任交給作者。

### 1.2 flecs（`~/Code/GitHome/flecs` 09790b5f7）

| 項目 | 做法 | 出處 |
|---|---|---|
| 核心 observer 的傳播方向 | **往下**：事件發在父上，子孫裡「往上看（up）」的 observer 收到；不是 DOM 式往上冒泡 | `src/observable.c:310-376`、`:378-438`、`:440-475`、`:1347-1348`；手冊 `docs/ObserversManual.md:115`、`:1986-1988` |
| 明寫的限制 | 「Bubble up events (event propagation … pushes events downwards)」「Stop event propagation」列在 observer 做不到的事 | `docs/ObserversManual.md:108-116` |
| up 宣告在 observer 端 | `.up(trav)`；沒給關係時預設 `ChildOf`（「the most common kind of traversal」）；可繼承的元件預設 `Self|Up` 沿 `IsA` | `include/flecs/addons/cpp/mixins/term/builder_i.hpp:135-153`；`src/query/validator.c:688-694`、`:727-731` |
| 可走的關係 | 要帶 `Traversable` 特性（「Traversable relationships are acyclic」，只是契約）；內建 `ChildOf`、`IsA`、`DependsOn` | `include/flecs.h:1812-1814`；`src/query/validator.c:551-558`；`src/bootstrap.c:809`、`:946-947` |
| 環 | 加 pair 時不查；快取有深度上限 128（`FLECS_DAG_DEPTH_MAX`）並在超過時中止；傳播的遞迴本身沒有計數〔後者是子 agent 讀碼推得〕 | `include/flecs.h:362-368`；`src/observable.c:720-722` |
| 時機 | `ecs_emit` 當場，即使 World 在延後模式（「Deferring cannot be suspended for observers」）；`ecs_enqueue` 在 stage 上進命令佇列，套用時整條一次跑完 | `src/observable.c:1069`、`:1459-1466`；`src/commands.c:773-817`、`:1519-1525` |
| 先後 | 手冊：observer 先後 undefined；自訂事件依發出順序 | `docs/ObserversManual.md:2698-2714` |
| **往上冒泡、可停止** | 只在 `script.input` addon：手寫的 `ChildOf` 迴圈，`while (cur && alive && !stopped)`；**送之前先讀父**（處理中換父不影響這次的路）；停止狀態每次觸發存起來、結束還原（可重入）；enter／leave 不理會停止；收的人是 script 的 waiter，不是 observer，沒有深度上限 | `src/addons/script/modules/input.c:184-225`、`:666-684`；`include/flecs/addons/script_input.h:31-47` |

**flecs 背後的取捨**：核心的 up 是「子孫向祖先取資料／取事件」（繼承、`IsA` prefab），所以往下推；它不提供往上冒泡與停止，需要時（輸入）在 addon 裡手寫一條 `ChildOf` 迴圈。對我們的意思：要的方向（目標 → 祖先、可停）在 flecs 不是 observer 的能力；它的實作細節（先讀父、每次觸發一份停止狀態）和 Bevy 一致。

註：本節由子 agent 讀碼，本卡抽查了 `ObserversManual.md:106-116`、`input.c:184-225`、`validator.c:725-732`、`flecs.h:1810-1815`、`observable.c:1066-1071`，內容相符。「核心的往下傳播對自訂事件也成立」子 agent 標明是讀碼推得、沒有找到測試。

### 1.3 Unity Entities（`~/Code/GitHome/com.unity.entities` 1.5.0）

**沒有**推送式事件，也就沒有沿 `Parent` 的傳播。子 agent 在 `Unity.Entities`、`Unity.Transforms`、`Unity.Scenes` 與 `Documentation~` 搜 `Observer`、`OnEvent`、`Propagat`、`bubbl`、`Trigger` 等，只有 World 的生命週期 C# 事件（`Unity.Entities/World.cs:131`）與 player loop 的 `TriggerUpdate`（`ScriptBehaviourUpdateOrder.cs:519`）。最近的類比是 System 每幀照 change version 從根往下算（`Unity.Transforms/LocalToWorldSystem.cs:82-145`，`[UpdateAfter(typeof(ParentSystem))]` `:30`）。游標宣告 3.1 已記「Unity Entities 核心沒有推送式」；原因（Burst 工作批次跑 chunk、不叫逐實體的受管回呼、結構變更經 `EntityCommandBuffer` 與同步點）是推論，源碼沒有寫。

### 1.4 三家放在一起

| | Bevy | flecs 核心 | flecs `script.input` | Unity Entities |
|---|---|---|---|---|
| 方向 | 目標 → 祖先 | 祖先 → 子孫 | 目標 → 祖先 | 無 |
| 誰宣告 | 事件型別 | observer（`up`） | 固定 `ChildOf` | — |
| 路徑 | 任意 `Traversal`（關係自動是） | 帶 `Traversable` 的關係 | `ChildOf` | — |
| 停止 | 可，最後寫的算數 | 不可 | 可 | — |
| 環 | 不查 | 快取有上限 | 不查 | — |
| 途中階層變更 | 不影響（`DeferredWorld`） | 命令延到整條跑完 | 先讀父 | — |
| observer 的錯誤 | 交給 error handler，傳播照送（`observer/runner.rs:105-115`、`event/trigger.rs:323-335`；實作時設計審查補列） | 未查 | 未查 | — |

---

## 2. GYO Kernel 的現況（讀程式與宣告）

| 項目 | 現況 | 出處 |
|---|---|---|
| 兩種事件 | `Message` 與 `Event`＋`Observer`，照 Bevy 都在 Kernel | `kernel.zh-Hant.md` DI-KS 10；游標宣告 3.1 |
| 事件型別的登記 | `Registrar::Event<E>(EventOptions{name})`；登記表 `EventInfo{name, owner}` | `Registry.hpp:276-282`、`:601-604`；`Declarations.hpp:51-56` |
| observer | `Registrar::Observer<E, Fn>`，**全域**（沒有盯著某個實體的 observer）；同一點依名字排序（`observerOrder`），不承諾 | `Registry.hpp:284-307`；`src/Registry.cpp:1188-1196` |
| `On<E>` | 唯讀：`Event()` 回 `const E&`、`Target()` 回觸發時給的目標 | `Params.hpp:1467-1494` |
| 延後觸發 | `Commands::Trigger(event, target)` 記一筆 `RecordKind::Trigger`，在同步點最後一步（resource 那一步之後）依記錄順序送 | `Params.hpp:584-597`；`World.cpp:841-846`、`:1317-1329` |
| 當場觸發 | `ExclusiveWorld::Trigger` → `Detail::TriggerNow` → `WorldExecutor::TriggerFrom` → `RunTriggered`；World 外面 `WorldExecutor::Trigger` → `TriggerFromHost` → `RunTriggered`。observer 記的變更進 `pending`，跑完 observer 後一輪一輪套用（上限 F-12） | `Params.hpp:1176-1196`；`WorldExecutor.hpp:112-128`；`Executor.cpp:866-939` |
| **匯合點** | 三條都呼叫 `World::RunObservers(ObserverTrigger::Event, id, payload, target, …)`；observer 回 Err 就停、包一層訊息回傳 | `World.cpp:755-810`（呼叫處 `:1323`、`Executor.cpp:892`） |
| observer 的 context | `SystemContext` 的 `observer`、`eventKey`、`eventPayload`、`eventTarget` | `detail/Context.hpp:177-183`；`World.cpp:766-773` |
| 關係 | `ChildOf{parent}` 是 Kernel 自帶的第 0 列；作者用 `Registrar::Relationship<R>()` 登記自己的；型別抹除的 `RelationshipOps::targetOf(column, entity)` 回「這個實體的這種關係指向誰」 | `Relationship.hpp:189-206`；`detail/RelationshipOps.hpp:28-51`；`Registry.cpp:739-744` |
| 環 | Kernel 不查環（同 Bevy），但承諾「自己的走訪會結束」 | DI-KS 31（`kernel.zh-Hant.md:128`） |
| 傳播 | 沒有（`git grep -i "propagat\|Traversal" engine/ecs` 無結果） | — |
| 和回滾 | 推送式不保留、重跑重新觸發，observer 讀「重跑中」自己判斷；`Message` 不回滾 | 游標宣告 3.3、3.4；DI-KS 10 |
| 先後與權威 | 同一點內 observer 的先後不承諾；權威的 C 指紋只收 observer 的存取、不收先後 | DI-KS 10；`v2/authority.zh-Hant.md` DI-A 5 |

**加傳播要碰的地方**（各選項共通；選項只改「下一跳怎麼找」與宣告的寫法）：

1. **公開型別**：事件型別上的傳播宣告（型別上的成員，同 `kRelationship`、`kInSummary` 的作法）；`On<E>` 加 `OriginalTarget()`、`StopPropagation()`；三個 `Trigger` 加一個「這一則不傳」的選項（照 Bevy `trigger_with`）。
2. **登記**：`Registrar::Event<E>` 讀宣告、存進登記資料（沿哪一列關係）；`EventInfo` 加一欄（唯讀登記表 L6）；測試側的 Registry 指紋收這一欄。
3. **trigger 路徑**：一個共用的「送一則事件」函式包住 `RunObservers`：送目標 → 沒有停、事件會傳、有目標、也沒說不傳 → 用 `targetOf` 找下一跳 → 下一跳不是活的或走過了就結束（走過＝環，第 3.6 節）→ 再送。同步點的 `deliver`（`World.cpp:1321-1329`）與 `RunTriggered`（`Executor.cpp:891-892`）改呼叫它。
4. **observer 的 context**：`SystemContext` 加原本的目標與這次傳播的停止旗標的指標（一次觸發一份，同 flecs `script.input` 每次觸發存一份）。
5. **Deferred 指令佇列**：不用改。延後的觸發照舊是一筆紀錄；傳播在送的時候展開。observer 記的變更照舊進 hook 佇列（同步點）或 `pending`（當場），**在整條傳播送完之後**才套用。
6. **回滾交界**：不用新原語。傳播只讀 World 裡的關係與事件；重跑時重新觸發會走出同一條路（關係在快照裡）。
7. **錯誤**：observer 在某一跳回 Err：停在那一跳，錯誤訊息加上這一跳的實體與原本的目標；環：一種新的錯誤（第 3.6 節）。

---

## 3. 設計選項

先寫各選項共通的部分，再寫四個選項的差別。

### 3.1 共通：什麼時候傳、送給誰

- **有目標、事件型別宣告了傳播、觸發時沒說這一則不傳**，才傳。沒有目標的觸發不傳（沒有起點；Bevy 的 `EntityEvent` 一定有目標）。
- **每一跳跑該事件的全部 observer**，`Target()` 是這一跳的實體，`OriginalTarget()` 是最初的目標。GYO 的 observer 都是全域的，所以和 Bevy 的全域 observer 一樣每一跳都被叫（Bevy `observer_propagating_world`）；要「只在面板上反應」的 observer 用 `Query` 篩 `Target()`（Bevy `observer_propagating_world_skipping` 就是這個寫法）。
- **一次觸發的整條傳播送完，才送下一則觸發**（同步點裡依記錄順序；Bevy 命令佇列與 flecs `ecs_enqueue` 都是一次跑完）。
- **途中記的變更不影響這次的路**：observer 只能記延後變更，整條送完才套用（第 2 節第 5 點）。結果和 flecs `script.input`「送之前先讀父」相同。
- **跳的先後**：目標、它的父、父的父……依序；同一跳內的先後照舊不承諾（第 6 節 Q3）。

### 3.2 共通：停止（和 Bevy 的差異 (2)(3)）

- `On<E>::StopPropagation()`：這一跳其餘的 observer 照跑（同 Bevy），下一跳不送。
- **這一跳有任一個 observer 呼叫就停**，和誰先跑無關。Bevy 是共用旗標、最後寫的算數（`event/trigger.rs:323-326`）；GYO 不承諾同一點內的先後（DI-KS 10），「最後寫的」會讓結果取決於不承諾的先後，所以改成「停的一方贏」。
- **沒有「預設不傳、observer 打開」的模式**：「停的一方贏」之下，打開與停止同時存在就沒有和先後無關的結果。Bevy 樹內也只用 `auto_propagate`（第 1.1 節）。膠水：要「預設不傳」的作者不宣告傳播，在 observer 裡自己用 `Commands::Trigger` 送給父（延到下一輪）。
- 停止只對宣告了傳播的事件有意義；沒宣告的事件的 `On<E>` 呼叫它：編譯期拒（`requires`），同 `Event()` 對 `Add<T>` 的處理（`Params.hpp:1479-1480`）。

### 3.3 共通：某一則不傳

三個 `Trigger` 多一個選填參數（例：`TriggerOptions{.propagate = false}`），照 Bevy `trigger_with(event, state)`（`system/commands/mod.rs:1172-1177`、`observer/mod.rs:78-80`）。picking 的 `PointerEntered`／`PointerLeft` 是獨立的事件型別，**不宣告傳播就好**，用不到這個參數；參數是給「同一種事件有時傳、有時不傳」的情形（例：同一種受傷事件，範圍傷害直接打角色、不從部位往上）。

### 3.4 四個選項

#### A：照 Bevy 的 `Traversal` 泛型

- **機制**：事件型別指定一個路徑型別 `T`：`T` 宣告它讀哪些元件，`Next(const E&, const C1*, const C2*…)` 回下一個實體或沒有。Kernel 給 `Along<R>`（沿關係 `R`）當現成的路徑。
- **介面形狀**：
  ```cpp
  struct WindowOrParent {                       // 作者自訂的路徑（例：Bevy PointerTraversal 那一型）
      using Reads = Kernel::TypeList<Kernel::ChildOf, ScreenRoot>;
      static std::optional<EntityId> Next(const Clicked& e, const ChildOf* parent, const ScreenRoot* root);
  };
  struct Clicked {
      EntityId button;
      using Propagation = WindowOrParent;       // 或 Kernel::Along<Kernel::ChildOf>
  };
  // 停止：on.StopPropagation();   某一則不傳：commands.Trigger(e, target, {.propagate = false});
  ```
- **和 Bevy 的差異**：只有 3.2 的兩處。
- **膠水量**：Kernel 要做「路徑讀哪些元件」的型別清單、取格（`Column<T>::Find`）、型別抹除成一個函式指標；登記表要交出路徑讀的元件；Kernel 在 observer 之間讀元件，不算任何 System 的存取，但開發版的存取驗證快照要確認不誤報。作者寫自訂路徑時要學一個新概念。
- **估時**：實作批約 20 h（D 的 15 h＋路徑型別與讀元件 3 h、測試 1.5 h、審查 0.5 h）。

#### B：只支援 `ChildOf`

- **機制**：事件型別宣告「會傳播」，Kernel 固定沿 `ChildOf`（關係表第 0 列）。
- **介面形狀**：
  ```cpp
  struct Clicked {
      EntityId button;
      static constexpr bool kPropagates = true;
  };
  ```
- **和 Bevy 的差異**：3.2 的兩處；另外不能沿別的關係（Bevy 的 `propagate = &'static Clickable` 做不到）。
- **膠水量**：Kernel 最少。作者要沿別的關係時，自己在每一跳的 observer 裡 `Commands::Trigger` 給下一個（延到下一輪、先後與停止都要自己管）。
- **估時**：約 14 h。和 D 只差「讀宣告裡的關係、檢查它登記過」約 1 h，因為找下一跳本來就用型別抹除的 `targetOf`，換一列關係不多花。

#### C：flecs 式，observer 端宣告 up

- **機制**：事件型別不宣告；observer 登記時宣告 `up`（`ObserverOptions{.up = ChildOf}` 之類），Kernel 在觸發時對宣告了 up 的 observer，判斷目標是不是「它關心的實體」的子孫。
- **問題**：(1) flecs 的 up 方向是祖先 → 子孫（第 1.2 節），和要的方向相反；照搬方向就不是 picking 要的冒泡。(2) GYO 的 observer 是全域的，沒有「observer 掛在哪個實體上」，`up` 沒有錨點；要做就得先加實體範圍的 observer（另一個機制，見第 5.3 節）。(3) 停止沒有清楚的語意：每個 observer 各自決定要不要往上看，「誰停了誰」說不清；flecs 核心也明寫做不到停止（`ObserversManual.md:116`）。(4) 「某一則不傳」也要另外加。
- **膠水量**：高，而且要先有實體範圍的 observer。
- **估時**：不估。**不推薦**。

#### D：沿一種關係（預設 `ChildOf`，作者的關係也可以）——**推薦**

- **機制**：事件型別宣告沿哪一種關係傳播；`R` 必須是關係的來源型別（`RelationshipSource<R>`，編譯期檢查）且已登記（登記時檢查；用既有的錯誤碼還是斷言在宣告定）。每一跳用 `RelationshipOps::targetOf` 找下一個。
- **介面形狀**：
  ```cpp
  struct Clicked {                         // picking：沿 ChildOf
      EntityId button;
      using PropagateAlong = Kernel::ChildOf;
  };
  struct Damaged {                         // 受傷：沿作者的關係（例：部位 → 角色）
      EntityId part; int amount;
      using PropagateAlong = HitboxOf;     // Registrar::Relationship<HitboxOf>() 登記過
  };
  void StopAtArmor(Kernel::On<Damaged> on, Kernel::Query<const Armor> armor) {
      if (on.Target() && armor.Get(*on.Target())) on.StopPropagation();
  }
  // 某一則不傳：commands.Trigger(Damaged{…}, part, {.propagate = false});
  ```
- **和 Bevy 的差異**：3.2 的兩處，加上「路徑只能是一種關係」。理由：Bevy 樹內自訂的 `Traversal` 只有「`ChildOf` 走完再跳視窗實體」兩個（第 1.1 節），GYO 的視窗不是實體（picking 研究 4.4「傳播的終點」），走到 `ChildOf` 的頂就停；其他路徑作者可以登記一種關係表達（關係「不定義內容，只提供機制」，`v8-arch-gyo2-kernel-relationship-general`）。依事件內容決定路徑（Bevy 的 `Traversal<D>` 讀事件）只剩「這一則不傳」一種用法，由 3.3 的參數接。
- **之後要改成 A**：宣告的寫法 `PropagateAlong = R` 可以之後再多收一種「路徑型別」，不推翻已寫的事件（加法）。改的條件寫成 RC（第 7.4 節）。
- **膠水量**：Kernel 少（同 B＋1 h）；作者要的路徑不是一種關係時，登記一種關係（例：`ForwardsTo`），自己維護它的目標。
- **估時**：約 15 h（第 7.3 節）。

### 3.5 比較

| | A Bevy `Traversal` | B 只 `ChildOf` | C observer 端 up | **D 沿一種關係** |
|---|---|---|---|---|
| picking 三項需求 | 滿足 | 滿足 | 方向相反、要先加機制 | 滿足 |
| 受傷：部位 → 角色（部位不在 `ChildOf` 下） | 滿足 | 作者手動轉送 | — | 滿足 |
| 依事件內容選路 | 可 | 只有「不傳」 | — | 只有「不傳」 |
| Engine 不釘死 | 最寬 | 釘死 `ChildOf` | — | 任一關係 |
| 作者要學的新概念 | 路徑型別 | 無 | up 與錨點 | 無（關係已有） |
| Kernel 膠水 | 中 | 最少 | 高 | 少 |
| 估時 | ~20 h | ~14 h | 不估 | ~15 h |

**推薦 D**：滿足兩個例子，和 Bevy 樹內的實際用法對得上，Kernel 只多一點點（找下一跳本來就是型別抹除的），也不釘死在 `ChildOf`；以後真的要「不是一種關係的路徑」時能加法升級成 A。

### 3.6 環（各選項共通，本卡判）

**修訂 1 註**：事前宣告修訂 1 依敵對式檢查改成「停下＋診斷紀錄 `PropagationCycle`，不是錯誤」（DI-KS 31 允許環存在；Kernel 對允許但異常的資料用診斷紀錄），比較在宣告第 5.7 節。下面是修訂 0 的原文。

DI-KS 31 承諾「Kernel 不查環，自己的走訪會結束」；Bevy 不查、會卡死（`traversal.rs:14-18`）。`ChildOf` 只擋指向自己，A 的父是 B、B 的父是 A 這種環做得出來。

- **做法**：一次傳播記下走過的實體（深度通常個位數，用小陣列），下一跳是走過的就停，回錯誤（新的 `KernelErrorCode`，例 `PropagationCycle`，訊息列出事件、原本的目標與環上的實體）。處理照 observer 的 Err：這次 Run 停下（同 `HookRoundLimit` 那一類「停不下來的連鎖」是錯誤，F-12）。
- **理由**：「錯誤只告訴外面發生了什麼」（AGENTS §1.9）：環是資料錯了，靜默停下會讓作者以為事件到了根；回錯誤讓上層知道。用「走過的」而不是深度上限：精確、沒有要調的常數。
- **不是守衛**：這是 Kernel 讓自己的走訪結束的承諾（DI-KS 31），不是防誤用。

---

## 4. 對照 picking #479 的三項需求與受傷的例子

picking 研究頁修訂 4（`93c42b795`，第 4.4 節「picking 需要 Kernel 提供的」）列給本卡：

| 需求 | D 怎麼滿足 |
|---|---|
| 1. 事件型別能宣告「沿 `ChildOf` 傳播」，也能讓某一則不傳 | `using PropagateAlong = Kernel::ChildOf;`。`PointerEntered`／`PointerLeft` 是獨立型別，不宣告即不傳（Bevy 用 `pointer.propagate=false` 讀在路徑裡，`events.rs:97-104`、`:136-137`；GYO 型別分開，更直接）。同一型別裡個別不傳：`Trigger(e, target, {.propagate = false})` |
| 2. observer 能停止往上 | `on.StopPropagation()`；同一跳其餘 observer 照跑（同 Bevy）；停的一方贏 |
| 3. Deferred 與 Immediate 都支援 | 三條觸發都走同一個「送一則事件」函式（第 2 節第 3 點）。picking 在 `PreUpdate` 的 System 用 `Commands::Trigger`：在同步點最後一步、整條傳播送完再送下一則；之後寫 Message 的順序照 picking 研究頁（先 trigger 再寫 Message，`events.rs:1112-1113`） |

picking 其他相關的點：

- 傳播的終點：走到 `ChildOf` 的頂（沒有父）就停；GYO 的視窗不是實體，不需要 Bevy 的視窗一跳（picking 研究 4.4 已寫）。
- UI 那一段：修訂 1 起 UI 節點模型是 B（每個元素一個實體、`ChildOf` 接成樹），Trigger 的目標是被指的元素，Kernel 沿 `ChildOf` 走完元素樹再往上到 UI 的根與其祖先。（修訂 0 寫的是 (甲)：從 UI 的根開始、元素在 `path` 裡。）Kernel 的形狀不受 Q1 影響。
- observer 想知道是哪個子孫被點：`OriginalTarget()`（或 picking 事件自己帶的 `path`）。

**第二個例子：受傷從部位傳到角色**（Bevy 範例 `examples/ecs/observer_propagation.rs` 就是盔甲 → 哥布林）：

- 部位在角色的 `ChildOf` 下（例：骨架的子實體）：`Damaged` 宣告 `PropagateAlong = ChildOf`；從部位往上經過中間的骨頭到角色。角色的 observer 用 `Query<Health>` 篩 `Target()`，中間沒有 `Health` 的跳過。
- 部位不在角色的 `ChildOf` 下（例：怪物的 hitbox 是獨立實體，用作者的關係 `HitboxOf` 指向本體）：D 宣告 `PropagateAlong = HitboxOf` 即可；B 做不到，要部位的 observer 自己轉送。
- 盔甲擋下：部位的 observer 呼叫 `StopPropagation()`。
- **逐層改數值**（Bevy 範例在傳播途中改事件的 `damage`）：**修訂 1，使用者定 Q2＝不可，計算交給 System。** 命中時寫一則 `Message`（例 `HitLanded{part, amount}`），一個排在 schedule 裡的 System（例 `ApplyDamage`）讀它，自己沿 `ChildOf`（或 `HitboxOf`）從部位走到角色，依寫死在程式裡的先後算：護甲減 30%、護盾吸收 10 點、扣血。先後在一個函式裡、看得見；System 排在 schedule 裡，Match 端每次跑都一樣（決定性）。算完要「通知」的，再 Trigger 一則唯讀的事件（例 `DamageTaken{amount}`）沿路傳：部位播受擊、角色的 UI 閃紅、盾牌擋下時 `StopPropagation()`。傳播只負責通知（每層各自反應、中途攔下、掛在父上收子孫的事件），不負責沿路改值。
  - 修訂 0 寫過的兩種替代（角色的 observer 用 `OriginalTarget()` 自己算；部位的 observer 停止、`Commands::Trigger` 一則減過的事件給角色）技術上可行，但計算散在 observer 裡；照使用者的決定，計算放 System。
- PvP 權威端：傳播的路徑只由 World 決定，同樣的輸入走同樣的路；重跑重新觸發，observer 讀「重跑中」自己判斷（游標宣告 3.3），不用新的原語。

---

## 5. 前提與不在範圍的

### 5.1 前提表

| 前提 | 誰定 | 掛在它上面的決定 |
|---|---|---|
| picking Q2＝C，Kernel 補「沿 `ChildOf` 傳播」 | 使用者 2026-12-10（`-1210-479-q2-c-and-kernel-propagation`） | 本卡存在；需求 1～3 |
| 先後 B（Kernel 先） | 使用者 2026-12-10（`-1210-479-order-b-kernel-first`） | 本卡在 I4-ui 第二段的關鍵路徑；範圍要小（第 7 節不收實體範圍的 observer） |
| ECS 機制以 Bevy 為主參考，偏離寫衝突點與膠水 | 使用者 2026-11-23（`bevy-primary-reference`） | 形狀照 Bevy；三處偏離寫在 3.2、3.4 D |
| Engine 只提供機制、預設方便、不釘死 | 使用者（AGENTS §1.1、§1.10） | D 不釘死 `ChildOf`；預設寫 `ChildOf` 最方便 |
| 同一點內 observer 的先後不承諾 | 游標宣告 3.3、DI-KS 10（統合照 L17 判，使用者核准） | 停的一方贏；沒有「預設不傳」模式；Q2 推薦事件唯讀 |
| observer 只有全域的 | 現況（時間事件那批的實作；`Registry.hpp:284-307`） | 每一跳跑全部 observer、作者篩 `Target()`；C 沒有錨點 |
| Kernel 不查環、自己的走訪會結束 | DI-KS 31（使用者 2026-11-29 核准） | 第 3.6 節的環偵測與錯誤 |
| 推送式不進快照、重跑重新觸發 | 游標宣告 3.3、3.4（統合 15.1） | 不用回滾原語 |
| 關係「不定義內容，只提供機制」，作者可登記多種 | 使用者 2026-11-29（`kernel-relationship-general`） | D 的「作者的關係也可以」 |
| GYO 的視窗不是實體 | 現況（`engine/modules/window/include/engine/window/Window.hpp:84-128`，事件是 Message） | D 夠用、不需要 A 的視窗一跳 |
| UI 元素是實體（修訂 1：Q1＝B） | 使用者 2026-12-10（`-1210-482-ui-node-model-b`） | 只影響 picking 從哪裡開始 Trigger（被指的元素），不影響 Kernel 的形狀 |

### 5.2 RC 21 的讀法（第 6 節 Q3）

RC 21：「observer 需要……要對作者承諾 observer 的先後，才做得出某個 Feature」就停下來問。傳播必須承諾「目標的 observer 先於父的」，否則「停止往上」沒有意義。本卡的讀法：這是**一連串送達的先後**（同 flecs「自訂事件依發出順序送達」，`ObserversManual.md:2709-2714`），不是 RC 21 說的**同一點內**的先後；同一跳內照舊不承諾。所以不觸發 RC 21，DI-KS 10 加一句寫明。這是讀法，請使用者確認。

### 5.3 不在本卡的：實體範圍的 observer

Bevy 的傳播常和「盯著某個實體的 observer」（`EntityWorldMut::observe`）一起用；GYO 沒有這種 observer。前提「Engine 要做還是作者能處理」：作者能處理——全域 observer 用 `Query` 篩 `Target()`（Bevy 自己的測試也這樣寫）。代價是事件的每個 observer 每一跳都被叫一次（observer 數 × 深度次 System 呼叫）；picking 一幀幾則事件、UI 深度個位數，量級不構成問題〔未量測〕。所以不收進本卡，記成缺口與 RC（第 7.4 節）；要加時是另一張卡（Kernel 公開介面，上段）。

---

## 6. 給使用者的問題（修訂 1：Q1＝D、Q2＝不可、Q3＝承諾，已定）

**Q1 選項**：A（Bevy `Traversal` 泛型）／B（只 `ChildOf`）／C（flecs 式 observer 端 up）／**D（沿一種關係，預設 `ChildOf`）——推薦 D**。理由與比較在 3.4、3.5。

**Q2 傳播途中可不可以改事件內容**（Bevy 可以，範例裡盔甲減傷）：
- **A（推薦）不可以**，`On<E>` 照舊唯讀。理由：同一跳內 observer 的先後不承諾，兩個 observer 都改時結果取決於不承諾的先後；減傷有 4 節的兩種寫法。之後要可改時，加一個可寫的取法是加法。
- B 可以：`On<E>` 多一個可寫的取法；要寫明「同一跳多個 observer 改時結果不承諾」。

**Q3 跳的先後**：
- **A（推薦）**目標 → 父 → 父的父的先後對作者承諾，同一跳內照舊不承諾；判為不觸發 RC 21，DI-KS 10 寫明（5.2）。
- B 判為觸發 RC 21，先停下另議（傳播就做不出來）。

本卡自己判、不問的：名字（`PropagateAlong`、`StopPropagation`、`OriginalTarget`、`TriggerOptions`，照命名規範與 Bevy／DOM 的詞，宣告時可改）、環的處理（3.6）、停的一方贏（3.2）、不做「預設不傳」模式（3.2）、沒有目標不傳（3.1）、實體範圍的 observer 不收（5.3）。

---

## 7. 實作批的範圍草案（照 D、Q2＝A、Q3＝A 寫；選別的時改）

批次代號草案：`v8-arch-gyo2-kernel-event-propagation`。上段（Kernel 公開介面、Design Invariants）。

### 7.1 宣告要寫的節

1. 依據：本頁、HANDOFF 兩條、picking 修訂 4 第 4.4 節的需求。
2. 先用遊戲講（點按鈕、部位受傷）。
3. 介面：事件型別的 `PropagateAlong`（編譯期 `RelationshipSource`、登記時檢查已登記）；`On<E>::OriginalTarget()`、`StopPropagation()`（沒宣告的事件編譯期拒）；三個 `Trigger` 的 `TriggerOptions`；`EventInfo` 的傳播欄。
4. 語意：何時傳（3.1）、停止（3.2）、某一則不傳（3.3）、環（3.6）、observer Err 停在那一跳、延後與當場的時機、途中變更不影響路徑、一次傳播送完才送下一則。
5. 和 Bevy、flecs 的偏離表（衝突點、膠水量）。
6. DI-KS 10 的改寫草稿（推送式那一段加傳播）、DI-KS 15 確認不算職責清單多一項（屬第 (2) 項「事件」）、RC 新增（7.4）。
7. 守衛與測試、突變（7.2）。
8. 估時、模型、停止條件。
9. 回滾與權威的交界（不用新原語；權威 C 指紋要不要收傳播欄——宣告時查 DI-A 5 定）。

### 7.2 測試要守的契約（`ObserverTests.cpp` 加一組，約 16 案）

1. 子實體觸發：子、父、祖父依序各送一次，`Target()` 依序是三者，`OriginalTarget()` 都是子。
2. 沒宣告傳播的事件只送目標。
3. 沒有目標的觸發不傳。
4. `TriggerOptions{.propagate=false}` 只送目標（延後、當場各一）。
5. `StopPropagation()`：同一跳其餘 observer 照跑，下一跳不送。
6. 停的一方贏：同一跳兩個 observer、一個停，改名換先後之後結果相同。
7. 沿作者的關係 `R`：走 `R` 不走 `ChildOf`（同一實體兩種關係指向不同實體）。
8. 延後觸發：走的是同步點套用後的階層（同一窗裡先換父再觸發，新父收到）。
9. 途中記的換父、刪除不影響這一次的路，整條送完才套用。
10. 當場觸發（`ExclusiveWorld::Trigger`、`WorldExecutor::Trigger`）都傳，observer 的延後變更在整條送完之後一輪一輪套用。
11. 同一同步點兩則觸發：第一則整條送完才送第二則。
12. 環：回錯誤、有限步結束、訊息含環上的實體。
13. observer 在中間一跳回 Err：停在那一跳，錯誤含這一跳的實體與原本的目標。
14. 登記表交出傳播欄；未登記的關係被拒。
15. 決定性：同一 World 跑兩次，送達序列相同。
16. 編譯失敗樣本：`PropagateAlong` 不是關係的來源；沒宣告傳播的 `On<E>` 呼叫 `StopPropagation()`。

### 7.3 突變方向與估時

突變（前綴草案 `prop-`）：只送目標不往上；停止連同這一跳其餘 observer 一起停；停止改成最後寫的算數；忽略 `TriggerOptions`；`OriginalTarget()` 回這一跳；寫死 `ChildOf`；延後觸發在套用前送；途中變更先套用再走下一跳；拿掉環偵測（要有逾時，`probe-runs-need-timeout`）；未登記的關係不拒。

| 項目 | 估時 |
|---|---|
| 事前宣告（7.1） | 2 h |
| 型別、登記、`EventInfo` | 1.5 h |
| 共用的送達函式＋兩處呼叫 | 2 h |
| `On<E>`、`SystemContext`、`TriggerOptions` | 1.5 h |
| 環偵測與錯誤 | 1 h |
| 測試 16 案＋編譯失敗樣本 | 3.5 h |
| 突變 | 1.5 h |
| DI-KS 10、RC、`kernel.zh-Hant.md`、dev_log、HANDOFF | 1 h |
| 純淨 Code Review（機制級，Fable／high）與修正 | 1.5 h |
| **合計** | **約 15 h**（不含使用者核准與 CI 等待） |

模型：實作 Opus／high；純淨 Code Review Fable／high（機制級，`pure-review-fable-only-for-mechanism`）。停止條件：估時超過 1.5 倍；或發現要改 `RunObservers` 以外的觸發語意、要動關係的維護、要加實體範圍的 observer——停下回報。PR：一張，開向 `gyo2`。

### 7.4 RC 草案

- **路徑不夠**：兩個以上的產品或 Module 為了「不是一種關係的路徑」（依事件內容選路、跨到非關係的實體）在 observer 裡手動轉送，或為此登記只用來傳播的關係 → 停下，提「`PropagateAlong` 收路徑型別」（A）。
- **全域 observer 每跳篩選的成本**：量到傳播事件的 observer 呼叫成為熱點，或 Module 必須教作者「每個 observer 開頭先篩 `Target()`」才好用 → 提實體範圍的 observer（5.3）。

---

## 8. 修訂紀錄

- 2026-12-10 修訂 0：初版。讀 Bevy、flecs、Unity Entities 的源碼與 GYO Kernel 的程式；四個選項、推薦 D；三個問題；實作批範圍草案。
- 2026-12-10 修訂 1：記下使用者的決定（Q1＝D、Q2＝不可、Q3＝承諾，HANDOFF `v8-arch-gyo2-1210-481-propagation-d-noedit-order`）；第 4 節「逐層改數值」改寫成交給 System（使用者要求寫進文件）；UI 那一段照 #482 的 B 改寫；連到事前宣告。
