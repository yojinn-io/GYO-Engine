<!-- batch: v2-kernel-sync-apply-order-decision -->
# Kernel 同步點套用延遲指令的順序：決策材料（`v8-arch-gyo2-1211-kernel-sync-decision-card`）

2026-12-11 新建。Owner：決策卡（GYO2 重建主會話開出）。**只整理決策材料，不改程式、不重做研究**；結論由使用者決定，本文提供推薦與判斷依據。

- **研究依據**：PR #489 的研究頁 `kernel-sync-apply-order-research.zh-Hant.md`，head `5cf702ead`（尚未合併；研究分支從 `91e90e2f3` 分出，不含 #480、#481）。
- **程式依據**：`gyo2` 的 `4bcdcd48a`（本 worktree 的 HEAD 是 `3ec6e80e5`，只比它多一個改 `HANDOFF.md` 的 commit）。**本文的行號一律以這個版本為準**；研究頁的行號和它不同的地方列在第 6 節。
- **第 9 節的依據**（2026-12-11 補）：`origin/gyo2` 的 `fa313bfcd`，已 merge 進本 worktree（HEAD `c4c1f38c9`）。第 9 節的行號以這個版本為準；第 0～8 節的行號仍是 `4bcdcd48a` 的，兩者不同的地方列在第 9.7 節。寫第 9 節時本機的 `origin/gyo2` ref 已在 `6bb3d4d16`（沒有重新 fetch、沒有 merge 進來）；它比 `fa313bfcd` 多的兩個 commit，在 `engine/ecs`、`tests/common/kernel`、`GroundItems.cpp`、`PvpWorld.cpp` 沒有差異，`HANDOFF.md` 多兩行。
- **起因**（使用者 2026-12-11，HANDOFF `v8-arch-gyo2-1211-kernel-sync-decision-card`，`docs/architecture/target/v2/HANDOFF.md:1121`；錯字已修）：「這個是重大決策，目前我沒有足夠的資訊做，你讓主會話開一個決策卡，整合一下各家的核心思想，取捨。以及 GYO 的現狀，改動會影響什麼，代價是什麼，付出的代價有什麼好處，這個好處是機制還是功能上的，以擴展性來說的話，能走多遠」。
- 沒有執行任何建置或測試。凡是「從程式讀出、沒有跑過」的判斷，文中標「未確認」，彙整在第 7 節。

## 0. 問題、前提表

### 0.1 先看遊戲裡的例子

玩家按 E 撿起地上的背包 P，同一步又送出「丟下 P」的請求。兩件事都由同一個 System（`MoveItems`）在同一次呼叫裡處理，依序記下五筆延遲指令（`games/object_fps_pvp/src/world/GroundItems.cpp`）：

| 先後 | 指令 | 出處 |
|---|---|---|
| 1 | Remove `OnGround`(P) | `:508`（`PickUp`） |
| 2 | Remove P 的 `Transform`、`Collider` 等五個地面衍生元件 | `:509` → `:139`～`:146` |
| 3 | Insert `ItemIn`(P)＝「在玩家手上」 | `:511` |
| 4 | Remove `ItemIn`(P) | `:415`（`Carry` 的 Drop） |
| 5 | Insert `OnGround`(P) | `:416` |

作者的意思是「撿起，再放回地上」，最後 P 應該只在地上。Kernel 的同步點實際做的是**先套用全部 Remove、再套用全部 Insert**：

- Remove 階段：`OnGround` 拿掉；`ItemIn` 這時還不存在，第 4 筆沒有作用。
- Insert 階段：`ItemIn` 寫入、`OnGround` 寫入。

結果 P **同時在手上和地上**。沒有錯誤，也沒有診斷紀錄。I4-search 的處理是在遊戲層擋掉：這一步才撿起的件，同一步的 Drop 回 `OutOfReach`（`GroundItems.cpp:410`～`:412`）。

對照：2026-11-11 使用者用來驗順序的例子是「一個 tick 裡玩家 10 中彈死亡，同時玩家 10 退出，擊中的人算不算擊殺」。那個例子談的是 **despawn 排第幾**，當時得到的說明（擊殺在 tick 內就寫下，和刪除排第幾無關；刪除排在生成前面是為了同 id 重新加入）今天仍成立，本文的推薦不動那一半。

### 0.2 抽象的說法

- 「格」＝一個 (entity, component)。同一格在一個同步窗內可以收到多筆 Insert 與 Remove。
- 現況：Insert 對 Insert 依 (planPos, recSeq) 取最後一筆（`engine/ecs/kernel/src/World.cpp:1167`～`:1184`）；Remove 不看 (planPos, recSeq)（`:1047`～`:1053` 只收 (entity, component)），而且整個 Remove 階段排在 Insert 階段之前。
- 所以同一格「Insert 之後 Remove」的淨結果是**格還在**；其他組合（Remove→Insert、Insert→Remove→Insert）和照記錄先後相同。差異只有這一種。
- (planPos, recSeq) 是什麼：planPos 是記錄者（System）在 Plan 裡的位置，recSeq 是它這次呼叫裡的第幾筆；一窗內唯一（`detail/Context.hpp:107`～`:114`；`World.cpp:592`～`:593`）。

### 0.3 前提表

| # | 前提 | 誰定的、出處 | 掛在它上面的決定 | 現在的狀態 |
|---|---|---|---|---|
| P1 | Engine 只提供機制；Kernel 的職責是 ECS | `AGENTS.md` §1-1、§1-2 | 延遲指令怎麼套用是 Kernel 的機制，不是遊戲規則 | 現行。這一題屬 Engine |
| P2 | 這是 Engine 要解決的，還是作者能處理的 | 本文的判斷（見表下） | 改不改 Kernel | **兩邊都有一半**，見表下 |
| P3 | 結果不依 System 之間的記錄先後 | spec F.8 取捨 1（`docs/architecture/plans/kernel/spec.zh-Hant.md:756`）、entity-store DI 4（`docs/architecture/entity-store.md:146`～`:150`）；使用者 2026-11-11 採規格（K.3 第 4、12 項，`spec.zh-Hant.md:1209`、`:1220`）、2026-11-14 維持 | 分階段＋依 id 的整套；11-14 的「維持」 | 2026-11-16 起只對**互不衝突**的 System 成立（P4） |
| P4 | Kernel 不偵測歧義；有衝突沒先後的一對照登記順序平手 | 使用者 2026-11-16（`HANDOFF.md:138`）；DI-KS 5（`docs/architecture/target/kernel.zh-Hant.md:34`） | Insert 對 Insert 照 Plan 先後；權威的一致性指紋收 Plan 的相對順序 | 現行 |
| P5 | 一個 World 只有 Serial | LIM-2（`docs/architecture/target/limits.zh-Hant.md:12`；K.3 第 14 項） | recSeq＝函式體的程式順序；(planPos, recSeq) 是全序 | 現行。解除時各選項都只依 (planPos, recSeq)，不依執行緒完成的先後 |
| P6 | 同一個 System 內的同鍵紀錄依程式順序 | spec F.2 開頭（`spec.zh-Hant.md:675`） | 作者寫 System 的直覺；I4 的漏斗 | 對 Insert／Insert 成立、對 Resource 成立（第 2.4 節）、**對 Remove／Insert 不成立** |
| P7 | 刪除排在生成前面（同一個同步點裡同 id 重新加入） | 使用者 2026-11-11（`HANDOFF.md:47` 有原話） | Rejoin、生成拒絕 F-13、Z5 | 現行。A、C、D1、D2 不動；B 要重問 |
| P8 | hook 與 observer 是同步點的通知，它們記的變更進下一窗 | spec F.8 取捨 2（`spec.zh-Hant.md:757`）；DI-KS 9、10、11 | 關係 5b 的「淨變化」、清空輪 | 現行。Q-C1 掛在這上面 |
| P9 | ECS 以 Bevy 為主參考，偏離要寫衝突點與膠水量 | `AGENTS.md` §2-1；使用者 2026-11-23 | 現況偏離 Bevy（分階段）的理由是 P3 | 見第 1 節 |

**P2 的判斷**：

- 作者能避開，有四條路：(1) 不記會被自己撤回的指令（`docs/architecture/target/v2/system-contract-page.zh-Hant.md:160`～`:164` 對作者寫的就是這條）；(2) 自己記帳、拒絕第二個動作（I4 的做法）；(3) 把兩個動作放到中間有同步點的兩個 stage；(4) 用 `ExclusiveWorld` 當場改（一次一筆，照呼叫順序；代價是那個 System 和所有 System 衝突）。
- 只有 Engine 做得到的：`Commands` 的**預設語意**是什麼，以及違反時看不看得到。現況是靜默的雙重狀態。
- 底層機制不放鬆：所以「作者處理得了」不能當成不改的理由，「I4 很麻煩」也不能當成改的理由。本文用的判準是**機制自己是否一致**：同一格的多筆紀錄，Kernel 對 Insert／Insert 與 Resource 都照 (planPos, recSeq)，只有 Remove／Insert 例外（第 2.3、2.4 節）。

### 0.4 一頁讀完

- 各家沒有一家同時拿到「照記錄順序」「批次效率」「不依 System 先後」三樣，每家放棄一樣（第 1.6 節）。GYO 現況放棄的是記錄順序，連同一個 System 內也放棄了。
- GYO 自己對 Resource 已經照記錄先後（Set 後 Remove＝不在，有測試守），對元件格沒有。這是研究頁沒寫到的內部不一致（第 2.4 節）。
- 權威、回滾、hash、複製依賴的是「決定性」與「兩端同版本」，不依賴「分階段」本身（第 2.5 節）。
- 除了 I4，還讀到一處潛在的同型（`PeerControls`，跨 System；未重現，第 2.6 節）。它區分得出 C 與 D1。
- 推薦 **C**。它是機制上的修正（同一格一律照記錄先後取淨結果），功能上的好處是附帶的。它解決「格」這一層；「實體」這一層（先生成再刪除→活下來）沒有動，之後可能還要再問一次（第 5 節）。

## 1. 各家的核心思想與取捨

研究頁第 3 節已比過 Bevy、flecs、Unity Entities、Unreal Mass 的**行為**（順序、決定性、同一格的結果）。本節補的是每一家**為什麼這樣設計、換到什麼、放棄什麼**。行號是本文自己讀過的；研究頁的行號抽查結果在第 6 節。

### 1.1 Bevy（`~/Code/GitHome/bevy`，`6a911653f`）

- **為什麼**：一筆指令是一個不透明的物件，拿到整個 `&mut World` 自己執行（`crates/bevy_ecs/src/system/commands/command.rs:53`～`:62`：`fn apply(self, world: &mut World)`）。Kernel 看不到指令裡面要做什麼，所以不能分類、不能排序、不能合併，唯一能做的是照佇列順序一筆一筆跑（`crates/bevy_ecs/src/world/command_queue.rs:181`～`:190`）。佇列是一段緊密的位元組緩衝，為的是記錄便宜（`command_queue.rs:37`～`:42` 的註解）。各 System 的佇列照 System 在 schedule 裡的 index 依序套用（`crates/bevy_ecs/src/schedule/executor/single_threaded.rs:199`）。
- **換到**：(1) 作者的模型最簡單——「延後＝同一段程式晚一點照原順序執行」；(2) 作者可以自訂任意指令；(3) hook 與 observer 在每一筆指令當下觸發，它們記的指令在這一筆之後立刻套用（`command_queue.rs:126`～`:130`），所以關係的兩邊可以用 hook＋指令維護（`crates/bevy_ecs/src/relationship/mod.rs:150`～`:213`：`on_insert` 裡用 `world.commands()` 補目標側、拿掉無效的來源）。
- **放棄**：(1) 批次——每筆 insert、remove 各搬一次 archetype；(2) 「不依 System 先後」——兩個 System 對同一個東西下指令，結果看 schedule 的順序，沒寫先後時看加入順序，歧義偵測預設關（`crates/bevy_ecs/src/schedule/schedule.rs:1954`）；(3) 中間狀態會被看到——同一格 Insert 後 Remove 會先觸發 on_add 與 `Add` observer（`crates/bevy_ecs/src/bundle/insert.rs:458`～`:467`），再觸發 `Remove` observer 與 on_remove（`crates/bevy_ecs/src/bundle/remove.rs:196`～`:206`）。對已不存在的實體下指令是錯誤（`crates/bevy_ecs/src/system/commands/entity_command.rs:103`）。

### 1.2 flecs（`~/Code/GitHome/flecs`，`09790b5f7`）

- **為什麼**：archetype 儲存下，每一筆 add／remove 都要把實體搬到另一張 table。flecs 把同一個實體的指令串起來，照記錄先後走一遍算出最後的 table，只搬一次（`src/commands.c:968`～`:1157`，單次 commit 在 `:1156`～`:1158`）。延後本身的理由是迭代中不能搬動儲存、多執行緒不必加鎖（`docs/Systems.md:1338`）。
- **換到**：效率（一個實體一次搬動），而且同一個實體、同一個元件的**淨結果仍照記錄先後**——它特地在「先移除、又要加回原本就有的 id」時切開批次（`commands.c:1058`～`:1063`）。
- **放棄**：事件的先後，而且是明文放棄。`docs/ObserversManual.md:2705` 寫不同實體之間的事件先後不保證，理由是讓實作能批次；`:2708` 寫同一個實體內 OnAdd／OnRemove 的先後也不保證，同一個理由；`:124` 寫「不要為了觸發事件去加減元件，批次會影響事件何時發出」。OnSet 的先後保留（`:2711`）。「加上又拿掉的那一格會不會觸發 OnAdd」：未確認（研究頁同樣未確認）。

### 1.3 Unity Entities（`~/Code/GitHome/com.unity.entities`）

- **為什麼**：結構變更不能在 job 裡做，會造成 sync point（`Documentation~/concepts-structural-changes.md:38`～`:42`）；所以 job 把指令記進 `EntityCommandBuffer`，之後在主執行緒重放。多執行緒記錄的先後取決於 job 排程，不決定（`Documentation~/systems-entity-command-buffer-playback.md:3`），所以每筆指令帶作者給的 sortKey，重放時照它排（同檔 `:9`～`:14`；每條鏈內 sortKey 不遞減的維護在 `Unity.Entities/EntityCommandBuffer.cs:1583`～`:1592`；sortKey 的要求寫在 `:5414`～`:5417`）。
- **換到**：平行記錄、重放仍可決定；語意單純（一筆一筆當場套用，同一格照重放先後）。
- **放棄**：(1) 決定性交給作者——sortKey 要作者給、要跨 job 唯一；官方文件直接寫「決定性會影響效能，有些專案可以接受不決定」（`systems-entity-command-buffer-playback.md:5`）；(2) 不合併，每筆各是一次結構變更。跨執行緒同 sortKey 的平手不決定：研究頁從程式推得，本文未重讀那一段，未確認。

### 1.4 Unreal Mass（`~/Code/GitHome/MassSample`，`ca98258`；**未讀引擎源碼**）

MassEntity 外掛的原始碼不在本機。下面只有兩個來源，都不是源碼：

- Epic 官方文件〈Overview of Mass Entity〉（2026-12-11 讀）：處理中改變實體的組成會讓它從一個 archetype 搬到另一個，所以 processor 經 `MassCommandBuffer` 提出變更，這些指令「在目前這一批處理結束時批次處理」。**官方文件沒有寫指令之間的先後。**
- 社群樣本的 README（`README.md:718`～`:730`）：指令依 `EMassCommandOperationType` 分組，清空時照 Create → Add → Remove → ChangeComposition → Set → None；理由一句：「要先生成實體，才改它的 fragment」（`:720`）。

如果 README 屬實：**為什麼**＝保證「先有實體才改它」不必靠作者寫對先後，並且同類一起做；**換到**＝批次與不依記錄先後的固定結果；**放棄**＝記錄先後（Add 一律先於 Remove，同一格不論哪種寫法最後都不在）。這是五家裡唯一和 GYO 同一類（照種類分階段）的，但它的組序和 GYO 相反。同組內的先後、平行 processor 之間的先後、決定性：未確認。

### 1.5 bevy_replicon（`~/Code/GitHome/bevy_replicon`，`d80c849`；加選的一家：複製端怎麼依賴套用順序）

- **為什麼**：線上送的是每個 tick 的**淨結果**，不是指令。一則更新訊息的內容固定分段：實體對應 → despawn → 移除 → 變更（`src/shared/replication/message_flags.rs:9`～`:14`；Client 照這個順序套用，`src/client.rs:406`～`:439`）。Client 端對一個實體先把移除與插入緩衝起來，再當成「一個移除 bundle、一個插入 bundle」一次寫入，理由寫在註解：避免多次 archetype 搬動，也避免 observer 在全部元件處理完之前被觸發（`src/shared/replication/deferred_entity.rs:10`～`:14`；先移除後插入在 `:183`～`:192`）。
- **換到**：Client 每個 tick 看到一次完整的轉變；搬動少；observer 看到的是完整的實體。
- **放棄**：tick 內的中間過程。伺服器端同一個 tick 裡加上又拿掉的元件，Client 永遠看不到；伺服器端指令的先後不會被重現。
- **對這一題的意義**：(1) Bevy 生態裡，複製層只依賴 tick 結束時的狀態，不依賴指令的套用順序；(2) 它也是「先移除、再插入」的固定階段順序，而且不會算錯——因為每一格在一個 tick 只貢獻一個淨結果。伺服器端「只對收集當下還在的元件送變更」這一句是從設計推的，沒有逐行讀伺服器端，未確認。

### 1.6 取捨總表

| | 核心思想 | 套用的單位與順序 | 換到 | 放棄 | 同一格 Insert→Remove | hook／事件看到什麼 |
|---|---|---|---|---|---|---|
| **Bevy** | 指令是不透明的、拿整個 World | 逐筆；System 的 index 序、佇列內先進先出 | 最簡單的作者模型；自訂指令；逐筆的 hook 連鎖 | 批次；不依 System 先後；中間狀態會被看到 | 不在 | 每一筆（on_add 之後 on_remove） |
| **flecs** | archetype 搬動貴，同一實體算出最後的 table 只搬一次 | 逐實體批次；批次內照記錄先後算淨結果 | 效率；同一格的淨結果仍照記錄先後 | 事件先後（明文不保證）；跨實體的交錯 | 不在 | 批次後的結果；OnAdd／OnRemove 先後不保證 |
| **Unity Entities** | job 不能做結構變更；記下來、照作者給的鍵重放 | 逐筆；照 sortKey 合併 | 平行記錄＋可決定的重放 | 決定性交給作者；不合併 | 不在 | 未查（本文沒有在源碼裡找元件層的 hook） |
| **Unreal Mass**（未讀引擎源碼） | 處理中不能搬 archetype；批次結束時依種類處理 | 依種類分組（README） | 批次；先生成才改不靠作者 | 記錄先後 | 不在（推論） | 未確認 |
| **bevy_replicon** | 線上只送每 tick 的淨結果 | 依種類分段：despawn → 移除 → 變更 | 一次完整的轉變；搬動少 | tick 內的中間過程 | 不在（淨結果） | 全部元件處理完才觸發 |
| **GYO（現況）** | 結果不依 System 之間的記錄先後 | 依種類分階段，每階段依 id；Insert／Insert 與 Resource 照 (planPos, recSeq) | 不衝突的 System 換登記順序不改結果；hook 的先後固定（依 id） | 記錄先後——**連同一個 System 內的 Remove／Insert 也放棄** | **在** | 淨變化（5b 的做法） |

### 1.7 從各家讀出的三件事

1. **沒有一家三樣都拿**。「照記錄順序」「批次效率」「不依 System 先後」至少放棄一樣。這不是 GYO 做錯了，是真的取捨。
2. **會重排的實作，都先把同一格收斂成一個淨結果，才重排**。flecs 在批次裡照記錄先後算出最後的 table；bevy_replicon 每格每 tick 只送一個結果。有源碼可讀、保留記錄先後語意的三家（Bevy、flecs、Unity），同一格的淨結果都照記錄先後。GYO 現況重排了，但 Remove 與 Insert 之間沒有先收斂——選項 C 補的就是這一步。
3. **hook 與事件的先後，是各家最先放棄的東西**。flecs 明文不保證；replicon 緩衝到最後才觸發；GYO 自己的關係 5b 也是看淨變化（`World.cpp:1271`～`:1277`：這一階段加上又被取代的格不通知）。所以 Q-C1 選「淨變化、不通知」有前例；要「像 Bevy 逐筆通知」就只有 B 做得到。

## 2. GYO 的現狀

### 2.1 現行順序（行號對照）

`World::ApplySync`（`engine/ecs/kernel/src/World.cpp:869`～`:1402`）。一個同步點套用兩次（第 0 步：上一窗 hook 與 observer 記的，`:1386`～`:1394`；第 1～7 步：這一窗的，`:1395`～`:1396`），每次照下表。#480、#481 合併後，`World.cpp` 這一段比研究頁的行號一律多 47 行。

| 步 | 做什麼 | 排序鍵 | 本文行號 | 研究頁行號 |
|---|---|---|---|---|
| 2 | despawn | EntityId | `:955`～`:1045` | `:908`～`:998` |
| 3 | remove | (EntityId, ComponentId)，**不看 (planPos, recSeq)** | `:1047`～`:1063` | `:1000`～`:1016` |
| 4 | spawn | (EntityId, planPos, recSeq) | `:1067`～`:1165` | `:1020`～`:1118` |
| 5 | insert | (EntityId, ComponentId, planPos, recSeq)，同格取最後一筆 | `:1167`～`:1232` | `:1120`～`:1185` |
| 5b | 關係 | 每種關係照 (planPos, recSeq) | `:1238`～`:1304` | `:1191`～`:1257` |
| 5a | 初始值 | (EntityId, ComponentId)，一輪一輪 | `:1306`～`:1332` | `:1259`～`:1285` |
| 6 | OnAdd | (EntityId, ComponentId) | `:1334`～`:1339` | `:1287`～`:1292` |
| 7 | resource | (ResourceId, planPos, recSeq) | `:1341`～`:1361` | `:1294`～`:1313` |
| 最後 | `Commands::Trigger` 的 observer | 記錄先後 | `:1364`～`:1376`（註解 `:1364` 起，程式 `:1368` 起） | `:1321`～`:1329` |

同步點只在 stage 結尾與宣告的具名同步點（`engine/ecs/kernel/src/Scheduler.cpp:175`～`:182`），不自動插入。所以同一個 stage 裡的所有 System 共用一窗。

### 2.2 決定的歷史與它的前提

| 時間 | 事 | 出處 |
|---|---|---|
| 2026-11-11 | 規格三份提案擇一：「階段＋id」。理由：id 在記錄時就配好，所以能讓結果與 System 之間的記錄順序無關。同一段寫了「若使用者選 generation 模型，改回提案 2（Plan 位置＋先進先出）」 | spec F.8 取捨 1（`spec.zh-Hant.md:756`）；A.8 取捨 1（`:214`） |
| 2026-11-11 | 使用者問「Despawn 的順序是固定的嗎」「為何不能在最後」，用玩家 10 的例子驗過後採規格。討論的是 **despawn 的位置** | `HANDOFF.md:47`；K.3 第 4、12 項（`spec.zh-Hant.md:1209`、`:1220`） |
| 2026-11-14 | 使用者決定**維持**（`v8-arch-gyo2-sync-order-keep`）。比過兩種：照記錄先後（Bevy）、分階段＋依 id。知道兩個反直覺結果（先生成再刪除→活下來；先加上再移除→元件還在）。「第三種（同一個 System 裡照程式先後、System 之間分階段）沒分析過，這次不採、不追」。理由欄最後一句：「今天沒有新的事實推翻它」 | `HANDOFF.md:47` |
| 2026-11-16 | 使用者決定 Kernel 不偵測歧義（「偵測歧義其實是很麻煩的。我個人覺得沒必要」）。DI-KS 5 改成「沒有先後的衝突對照登記順序平手……**Kernel 不保證結果對登記順序不敏感**」 | `HANDOFF.md:138`；`kernel.zh-Hant.md:34` |
| 2026-12-10 | I4-search 的測試抓到雙重狀態；遊戲層擋，Kernel 不動 | `docs/dev_logs/2026_12_10_gyo2_inventory_i4_search.zh-Hant.md:81` |
| 2026-12-11 | #475 合併時，使用者一起核准「同一步撿起又 Drop 回 `OutOfReach`」這條規則；同日開研究卡，再開本決策卡 | `HANDOFF.md:1117`、`:1121` |

**DI-KS 5 怎麼拿掉了 11-14 的前提**：

- 11-14 的理由是「兩個 System 之間結果固定，換登記順序不會靜默改結果」。當時配套的是歧義偵測 D-E8：兩個 System 延後寫同一個元件而沒寫先後，是啟動錯誤。規格 F.2 第 5 步的原文就靠它：「跨 System 的兩筆已被 D-E8 強制寫順序，所以 planPos 的大小就是宣告的先後」（`spec.zh-Hant.md:682`）。
- 11-16 之後 D-E8 沒有了。兩個 System 對同一格各 Insert 一筆、沒寫先後：照登記順序平手，後面的贏。也就是說，「換登記順序會改結果」這件事，Kernel 對 Insert／Insert **已經接受**。
- 剩下還照 11-14 的理由在擋的，只有 Remove 對 Insert 這一種。它擋到的結果是「不論誰先誰後，Insert 永遠贏」——固定，但不是任何一個作者寫得出來的意圖。
- 平手的那一對看得到：兩個 System 用 `CommandsFor` 延後寫同一個元件，本來就算衝突（`Scheduler.cpp:118`～`:120`），沒寫先後時列在 `TieBreaks`。未型別化的 `Commands` 不進衝突圖（`engine/ecs/kernel/include/engine/kernel/Params.hpp:551`～`:554`），看不到——這一點對 Insert／Insert 現在就是這樣。

所以 11-14 的決定有兩半：**despawn 的位置**（理由全部還成立）與 **Remove／Insert 不照記錄先後**（當時只當成「接受的反直覺結果」帶過，沒有單獨權衡，前提兩天後被拿掉）。研究頁第 2.3 節逐條對過，本文抽查了 `HANDOFF.md:47`、`:138` 與 `kernel.zh-Hant.md:34`，同意這個讀法。

### 2.3 規格的承諾與現況的差

- spec F.2 開頭（`spec.zh-Hant.md:675`）：「結果不依各 System 之間記錄的先後；**同一 System 內的多筆同鍵紀錄依該 System 的記錄序**（recSeq，就是函式體的程式順序）」。
- spec F.1 的資料模型裡，`removes` 是 `vector<{EntityId, ComponentId}>`，沒有 planPos 與 recSeq（`spec.zh-Hant.md:664`）。規格只論證了 Insert 對 Insert。
- 實作的 `Record` 是統一的一種，Remove 也帶 (planPos, recSeq)（`detail/Context.hpp:107`～`:114`），但第 3 步不用。
- entity-store DI 4（`entity-store.md:146`）：「inserts to the same (entity, component) tie by (planPos, recSeq)」——同樣只講 Insert。
- 對作者的說明頁已經把現況寫成規則（`system-contract-page.zh-Hant.md:160`～`:164`）：「同一個 System 裡先加上再移除同一個元件：元件還在。……要『這個 tick 不要了』的作者，自己不要記那筆生成或加上。」

I4 的撿起與丟下是同一個 System、同一次呼叫（`GroundItems.cpp:478` 的 `PickUp` 與 `:384` 的 `Carry` 都由 `MoveItems` 呼叫），正好落在 F.2 開頭承諾的範圍內、而現況沒守住的地方。

### 2.4 GYO 內部已有的不一致：Resource 照記錄先後（研究頁沒寫到）

第 7 步的 Resource 操作依 (ResourceId, planPos, recSeq) **一筆一筆照順序**套用（`World.cpp:1341`～`:1361`）。所以同一個 System 裡 `SetResource(Out{3})` 之後 `RemoveResource<Out>()`，最後 `Out` **不在**；先 Remove 再 Set，最後在。這有測試守：

- `tests/common/kernel/ImmediateChangeTests.cpp:445`～`:454`（`SetThenRemoveOut`、`RemoveThenSetScore`）、`:978`～`:992`，斷言訊息 `[ks-s6-record-order] Out is still there`。
- 突變 `ks-s6-record-order-reversed`、`ks-s6-plan-order-reversed`。

也就是說，今天的 Kernel 對「同一個鍵的 Insert 與 Remove」有兩套語意：

| 鍵 | Insert→Insert | Insert→Remove | 依據 |
|---|---|---|---|
| Resource | 最後一筆 | **不在**（照記錄先後） | `World.cpp:1341`～`:1361` |
| 元件格 | 最後一筆 | **在**（Remove 階段在前） | `World.cpp:1047`～`:1063`、`:1167`～`:1232` |

規格從一開始就這樣寫：F.1 的 `resourceOps` 一個佇列裝 insert 與 remove、每筆帶 (planPos, recSeq)（`spec.zh-Hant.md:666`），F.2 第 7 步照它套用（`:684`）；`Commands::SetResource`／`RemoveResource` 的實作隨 `v8-arch-gyo2-kernel-subtract-structure` 3.6 進來。同一份規格裡，元件的 `removes` 卻是另一個不帶鍵的佇列（`:664`）。所以「Remove 對 Insert 不照記錄先後」比較像是資料模型帶出來的結果，不是單獨權衡後選的——研究頁第 2.1 節末也寫找不到它單獨被討論過的紀錄。

它同時說明「同一個鍵照 (planPos, recSeq) 取淨結果」在 GYO 已經是做過、驗過的做法。

### 2.5 權威、回滾、hash、決定性依賴了現行順序的什麼

| 面 | 依賴什麼 | 證據 | 對選項的含意 |
|---|---|---|---|
| 決定性 | (planPos, recSeq) 一窗內唯一＋Serial。**不靠分階段** | 唯一性的斷言 `World.cpp:1082`～`:1084`、`:1176`～`:1178` | A～D2 都仍是全序、三平台相同 |
| `World::Summary` | 只雜湊狀態（實體依 id、欄依 ComponentId），不含 stamp、tick、Plan 的位置；格式版本 5 | DI-KS 27（`kernel.zh-Hant.md:115`）；`World.cpp:1644` | 格式都不變。雜湊值只在**最後狀態不同**時不同 |
| 權威的一致性指紋 | 收判定 System 在各 Plan 的相對順序、其間有沒有同步點；**不收 Kernel 套用語意的版本** | `engine/modules/authority/src/ServerAuthorityStrategy.cpp:360`～`:372`；DI-A 5（`docs/architecture/target/v2/authority.zh-Hant.md:51`） | 兩端的 Plan 順序相同已有保證。兩端 Kernel 版本不同時指紋看不出來，所以改語意時升 `kConsistencyVersion`（`ServerAuthorityStrategy.cpp:255`） |
| 權威的 digest | 值的和，和順序無關 | DI-A 12（`authority.zh-Hant.md:72`） | 不依賴套用順序 |
| 回滾 | 記的是狀態。`Restore` 對一格只產生一筆 Insert 或一筆 Remove，再走同一條套用路徑；重跑也走同一條 | `Params.hpp:941`～`:970`、`:1285`～`:1313`；`engine/ecs/kernel/src/Executor.cpp:668`～`:690`；`engine/modules/rollback/src/StateRollbackStrategy.cpp:264`～`:307`；R-2（`docs/architecture/target/v2/rollback.zh-Hant.md:49`～`:61`） | 任何決定性的順序下 R-2 都成立。`Restore` 的註解另有一條依賴：「OnAdd 在全部格放回之後才跑」（`Params.hpp:1282`～`:1283`）——這靠分階段，B 要另外保留 |
| 複製 | 送狀態；Client 端用 `ExclusiveWorld` 當場改，一次一筆 | `engine/modules/net/include/engine/net/Replication.hpp:1021`；`engine/modules/net/src/Replication.cpp:1182`、`:1419`（抽查，未讀完全部寫入路徑） | 不經同步點的階段；A～D2 都不影響 |
| 存檔、回放 | Engine 內沒有記錄延遲指令的格式。`git grep -i replay` 在 Engine 與遊戲的 C++ 裡沒有指令回放；`games/object_fps_pvp/services/internal/api/replays.go` 是 HTTP 的冪等重放，和指令無關 | 見左 | 沒有相容性問題。唯一的相容面是 Match 與 Client 要同版本 |

小結：被依賴的是**決定性**與**兩端同版本**。「分階段」本身被依賴的地方是 hook 的先後、關係 5b、初始值 5a、生成拒絕 F-13、despawn 先通知全部再銷毀、`Restore` 的 OnAdd 批次——這些 C、D1、D2 都不動，只有 B 會動。

### 2.6 已有的繞道，與找到的潛在同型

掃的範圍：`games/`、`engine/modules/`、`plugins/`、`examples/`、`tools/` 裡全部的延後 Remove（`git grep` `.Remove<`，扣掉 `ExclusiveWorld` 當場改的）。Module 層**沒有**延後 Remove；遊戲層有 5 組。

| # | 位置 | 是什麼 | 判斷 |
|---|---|---|---|
| 1 | `GroundItems.cpp:410`～`:412`（`step.taken`→`OutOfReach`）；測試 `tests/object_fps_pvp/world/SearchTests.cpp:177`、`:205`～`:208`（`[pvp-i4s-drop-taken]`）；突變 `pvp-i4s-drop-taken` | **明確的繞道**。註解與測試標題都寫了原因（「the sync point removes before it inserts」） | 已知 |
| 2 | `PvpWorld.cpp`：`PeerControls`。`TakeHandIns` 的 `Answer` Insert（`:1035`）、`SeatPlayers` Remove 舊連線（`:1231`）與 Insert 新連線（`:1250`）、`SettleRounds` Remove（`:1445`）、`LeaveOnRequest` Remove（`:1072`）。五個 System 都掛在 Frame 的 update stage（`:2208`～`:2226`），共用一窗 | **潛在同型，跨 System**。這些 System 用 Resource `SeatedPlayers.byPeer`（當場改）當帳本，再用指令把 `PeerControls` 對齊。同一幀裡前面的 System Insert、後面的 System Remove 同一個 peer 時（例：使用者重連接手了玩家，同一幀那一局結算），帳本說「沒有」，元件說「有」 | **未確認**：從程式讀出，沒有寫測試重現；是否真的走得到、後果多大都沒有驗。沒有找到對應的繞道 |
| 3 | `Targets.cpp:103`～`:104`（`Shootable`）、`ClientWorld.cpp:1516`～`:1525`（`Overhead`）、`ClientWorld.cpp:3231`～`:3236` | Insert 與 Remove 的條件互斥，同一格一窗只會有一種 | 不受影響 |
| 4 | `Screens.cpp:131`～`:135`、`ResumeScreen.cpp:196`～`:198`、`ClientWorld.cpp:2045`～`:2049`（UI root 的拿掉與放上） | 拿掉在狀態機的 Exit schedule、放上在 Enter schedule，各有自己的同步點 | 不受影響（從 DI-KS 19 推，未確認） |
| 5 | I4 的帳本本身（`step.taken`、`step.removed`、`step.made`、`step.counts`、`HeldTree`，`GroundItems.cpp:293`～`:299`） | 用來**讀**這一步自己已經做過的事（Query 讀到的是這一步開始時的狀態） | **不是繞道**。任何選項（包括 Bevy）下都需要：延後的指令在同步點之前都讀不到。研究頁第 1.2 節把它和第 1 列放在一起講，容易讀成「改了 Kernel 就不用記帳」——不是 |

沒有找到依賴「Insert 永遠贏」當功能的寫法（靜態讀過上表的呼叫點；未以執行確認）。

## 3. 選項

共同前提：Serial（P5）、(planPos, recSeq) 一窗內唯一。五個選項的定義照研究頁第 4 節，不重述細節。

工時是估計。研究頁的估計照引，本文另外給的估計標明理由。「突變」的數字是本文實數的：`World::ApplySync` 範圍內（`World.cpp:869`～`:1402`）有 150 個突變的 `find` 字串（`docs/architecture/plans/kernel/scripts/mutations.json` 144 個、`docs/architecture/target/v2/scripts/orchestration_mutations.json` 6 個）；其中落在第 3、4（寫 bundle）、5 步的 18 個。研究頁寫「至少 24 個」，是下限。

### A. 維持現狀，作者自己避開

- **(a) 影響**：只有文件。`kernel.zh-Hant.md` DI-KS 9 補一句；`spec.zh-Hant.md` F.2 開頭「同一 System 內依記錄序」要縮成只對 Insert／Insert 成立；`system-contract-page.zh-Hant.md:160`～`:164` 已經寫了。程式、測試、突變、Module、遊戲層都不動。第 2.6 節第 2 列（`PeerControls`）留給遊戲自己查。
- **(b) 代價**：文件約 1 h（研究頁）。hash 不變；沒有相容性問題；不必重新驗證。持續的代價：每個會在同一窗對同一格先加後拿的作者都要自己擋，漏了是靜默的雙重狀態。
- **(c) 好處**：Kernel 零風險；11-14 的決定原封不動；Remove 對 Insert 的結果完全不看登記順序。
- **(d) 機制／功能**：機制上——保住「不看登記順序」的最後一塊，但留著 F.2 的承諾沒守、Resource 與元件格兩套語意。功能上——沒有。
- **(e) 擴展性**：每多一個「先加後拿」的遊戲功能就多一份擋法。之後加新的延後指令種類時，照舊要設計它排在哪個階段。

### B. 照記錄順序逐筆套用（像 Bevy）

- **(a) 影響**：`World::ApplySync` 整段重寫（`World.cpp:869`～`:1402`，約 530 行）。建立在階段上的機制全部要重新定義：despawn 先通知全部再銷毀、Z5 複核、生成拒絕 F-13、關係 5b（DI-KS 29～34）、初始值 5a 的輪、OnAdd 的批次、`Restore` 的「全部放回才 OnAdd」（`Params.hpp:1282`～`:1283`）。測試：`tests/common/kernel/` 的 `WorldTests.cpp`（J-32～J-34）、`SpawnRejectTests.cpp`、`RelationshipTests.cpp`、`HookFlushTests.cpp`、`InitialValueTests.cpp`、`ObserverTests.cpp`、`RestoreTests.cpp`、`ImmediateChangeTests.cpp`、`SkeletonTests.cpp` 都有依賴階段先後的案例，可能要改判定（沒有逐案數）。突變：150 個全部要重新對照，其中一部分的「錯」會變成新的「對」（例：`we-j32-despawn-record-order`）。文件：DI-KS 9、11、12、29～34、spec F.2、entity-store DI 4（這次是改 Design Invariant，不是改字面）、rollback R-2 的前提 8。Module：rollback、net 的關係複製、authority 的指紋版本。遊戲層：所有 hook 與依賴 hook 先後的地方。
- **(b) 代價**：研究頁估 4～6 個工作天。**本文認為偏低，估 6～10 個工作天**：150 個突變、至少五組使用者決定要重問（despawn 的位置〔2026-11-11〕、生成拒絕〔2026-11-15〕、關係批的 Q1～Q4、hook 的時機〔2026-11-15 定的是進下一窗〕、Despawn 不產生衝突邊〔K.3 第 4 項〕），每一組都是一次宣告與核准。風險高：Kernel 最核心的一段、三平台 golden、回滾等價。hash：格式不變；值在 despawn 對 insert、spawn 對 despawn 的跨 System 情形會變；J-32 的 golden（`WorldTests.cpp:519`）變不變未確認。Match 與 Client 必須同版本（升指紋版本）。另有一個研究頁沒寫的代價：Despawn 現在不產生衝突邊（`spec.zh-Hant.md:1209`），B 之下 despawn 的先後有了意義，卻不在 `TieBreaks` 裡——要連帶重看。
- **(c) 好處**：最後狀態與 hook 的中間過程都和 Bevy 一樣；沒有任何「哪一類先」的特例；之後可以支援作者自訂的不透明指令。
- **(d) 機制／功能**：機制上——最徹底，換的是整個套用模型。功能上——相對 C 多出來的只有「hook 看得到中間過程」與「自訂指令」，目前沒有功能在等這兩樣。
- **(e) 擴展性**：走得最遠（Relationship 可以像 Bevy 用 hook＋指令維護；observer 連鎖是逐筆的；自訂 Command 直接成立）。但放棄的是 P3 與 P7 整個，而且每一步都會被拿來和 Bevy 逐項比。

### C. 保留分階段；同一格的 Remove 與 Insert 照 (planPos, recSeq) 合成一個淨結果（研究頁的推薦）

規則照研究頁第 4 節 C：同一格在一次套用裡，最後一筆是 Remove，就不寫入比它早的 Insert（含 spawn 的 bundle 裡那一格）；最後一筆是 Insert，和今天相同。despawn、spawn 不動。

- **(a) 影響**：
  - 程式：`World.cpp` 第 3 步（`:1047`～`:1063`，收 Remove 時帶鍵）、第 4 步寫 bundle 的那幾行（`:1156`～`:1165`）、第 5 步（`:1167`～`:1232`）。`ServerAuthorityStrategy.cpp:255` 的版本號加一。
  - 測試：新增（同一 System 先加後拿：格原本不在／原本在；兩個 System 前加後拿；spawn 後 Remove；Remove→Insert 照舊；hook 與 observer 的次數；關係的來源格）。**改判定一案**：`tests/common/kernel/SkeletonTests.cpp:330`～`:348` 的後半（`:345`～`:347`「the remove runs first, the insert stays」），就是 11-14 決定的「驗證」那一案。J-32 的 golden（`WorldTests.cpp:499`～`:520`）的劇本裡沒有先加後拿同一格，讀起來不變（未執行）。
  - 突變：第 3～5 步的 18 個要確認 `find` 字串還對得上（例：`we-adv-remove-skips-onremove`、`we-j32-winner-first`、`kr-move-keeps-old`、`re-insert-before-spawn`）；新增 2～3 個。
  - 文件：DI-KS 9 補一句；spec F.2 第 3、5 步；entity-store DI 4 的字面；`system-contract-page.zh-Hant.md:160`～`:164` 第 5 點的第二個反直覺結果拿掉；HANDOFF 記 `sync-order-keep` 的 Remove／Insert 那一半被取代。
  - Module：沒有延後 Remove，不受影響。
  - 遊戲層：`PeerControls`（第 2.6 節第 2 列）的行為會變成「照 Plan 先後」，也就是和 `byPeer` 帳本一致；I4 的 `OutOfReach` 留不留是 Q-C3。
- **(b) 代價**：研究頁估約 1 個工作天。**本文估 1.5～2 個工作天**，多出來的是研究頁沒逐項列的兩件：(1) I4 的 `ItemIn` 本身就是關係的來源格，C 一定會走到關係的路徑——被蓋掉的 Insert 不能進 `attaches`（`World.cpp:1226`），而第 2 步收 `rewired`（`:960`～`:969`）時它和它後面的 Remove 都還在紀錄裡，事前宣告要把這幾種組合寫明；(2) 改判定的檢證與 18 個突變的對照。風險中低：改的是三步裡「哪些 Insert 要跳過」，不動階段、不動 hook 的先後。hash：格式不變；值只在「今天會出雙重狀態」的情形不同。回滾、複製不受影響（第 2.5 節）。要重新驗證：`kernel.*` 全部、`authority` 的一致性測試、`rollback` 的 R-2 等價、object_fps_pvp 的 world 測試、三平台 L1。
  - 一個要事先知道的風險：任何現有程式若（不自覺地）依賴「Insert 贏」，行為會靜默改變。本文靜態讀過全部呼叫點沒有找到（第 2.6 節），但沒有跑過。
- **(c) 好處**：F.2 開頭的承諾對 Remove 也成立；同一格的規則只剩一條（最後一筆決定），和 Insert／Insert、Resource 一致；跨 System 也照 Plan 先後，和 DI-KS 5 一致，而且平手的那一對在 `TieBreaks` 裡看得到（型別化的指令）。
- **(d) 機制／功能**：
  - 機制上：拿掉一個例外。「同一個鍵的延後紀錄照 (planPos, recSeq) 取淨結果」從兩處（Insert／Insert、Resource）變成全部。作者不必再知道「Remove 和 Insert 分兩個階段」這個實作細節才能寫對。
  - 功能上：是附帶的。I4「同一步撿起又丟下」**可以**成立（要不要讓它成立是遊戲的決定，Q-C3）；`PeerControls` 那一類不必再靠遊戲自己擋。C **不會**讓作者少記帳——讀自己這一步做過的事還是要帳本（第 2.6 節第 5 列）。
- **(e) 擴展性**：見第 3.7 節。一句話：**「格」這一層做完就不用再改；「實體」這一層（spawn 對 despawn）與「逐筆通知」這兩件它不處理**，之後有人碰到會再問一次。

### D1. 只修同一個 System 內；跨 System 照舊（11-14 紀錄裡沒分析過的第三種）

- **(a) 影響**：和 C 相同的檔案，第 5 步多一個「planPos 是否相同」的分岔。`SkeletonTests.cpp:345`～`:347` 同樣改判定。
- **(b) 代價**：和 C 同級（研究頁：約 1 天；本文：約 2 天，測試矩陣多一維）。hash、回滾、複製同 C。
- **(c) 好處**：守住 F.2 對同一 System 的承諾，同時保住 11-14 的「兩個 System 之間結果固定」——跨 System 的 Remove 對 Insert 仍然不看登記順序。
- **(d) 機制／功能**：機制上——修了一半，留下兩套規則（同 System 照程式順序、跨 System Insert 贏）。功能上——I4 可以成立；`PeerControls` 那一類（跨 System）**不會**被修到。
- **(e) 擴展性**：差。(1) 作者要知道兩段程式是不是同一個 System；把一個 System 拆成兩個會靜默改變結果。(2) hook 佇列整個是同一個 planPos（spec F.1，`spec.zh-Hant.md:669`），所以 D1 之下「不同 hook 之間照記錄先後、不同 System 之間不照」——規則對 hook 和對 System 不一樣。(3) 和 Insert／Insert（跨 System 照 Plan 先後）仍不一致。

### D2. 只偵測，不改結果

- **(a) 影響**：`World.cpp` 第 3、5 步加比對；`World.hpp` 多一種診斷紀錄（照 `RejectedSpawn` 的形）；新增測試；DI-KS 9 補一句。現有測試不改判定。
- **(b) 代價**：約 0.5 個工作天（研究頁）。hash 不變；沒有相容性問題。
- **(c) 好處**：雙重狀態不再是靜默的；可以量出實際有多少地方碰到。
- **(d) 機制／功能**：機制上——只多一個診斷，語意不變。功能上——沒有；作者仍要自己擋。
- **(e) 擴展性**：它不是終點，是 A 的補強，或是決定 C／D1 之前的量測。

### 3.6 選項總表

| | 影響 | 代價 | 好處 | 機制或功能 | 擴展性 |
|---|---|---|---|---|---|
| **A 維持** | 只有文件 | ~1 h；零風險；hash 不變。持續代價：每個作者自己擋，漏了靜默出錯 | 11-14 的決定不動；Remove 對 Insert 完全不看登記順序 | 機制：保住一塊，但留著 F.2 沒守、Resource 與元件格兩套語意。功能：無 | 每個新功能各自擋一次 |
| **B 逐筆照記錄** | `ApplySync` 重寫；150 個突變；九個測試檔；DI-KS 9、11、12、29～34；rollback、net、authority；遊戲的 hook | 6～10 天（研究頁 4～6 天）；風險高；至少五組使用者決定重問；hash 的值在跨 System 的 despawn 情形會變 | 和 Bevy 完全一樣；沒有特例；可以有自訂指令 | 機制：換整個模型。功能：目前沒有功能在等 | 最遠，但放棄 P3、P7 |
| **C 同格合成** | `World.cpp` 三步；1 案改判定；18 個突變對照＋2～3 個新增；DI-KS 9 等字面；指紋版本 | 1.5～2 天（研究頁 ~1 天）；風險中低；hash 的值只在今天的雙重狀態情形不同 | 同一格只剩一條規則；F.2 的承諾成立；跨 System 與 DI-KS 5 一致 | **機制：拿掉一個例外**。功能：附帶（I4 可成立、`PeerControls` 類不必自己擋） | 「格」這一層到底；「實體」層與逐筆通知不處理 |
| **D1 只同 System** | 同 C 再加分岔 | ~2 天；風險同 C | 同 System 成立；保住跨 System 固定 | 機制：修一半，留兩套規則。功能：I4 可成立，跨 System 的修不到 | 差：拆 System 會改結果；hook 與 System 的規則不同 |
| **D2 只偵測** | 第 3、5 步的比對＋一種診斷 | ~0.5 天；hash 不變 | 看得到 | 機制：診斷。功能：無 | 過渡用 |

### 3.7 擴展性對照：之後這幾件事發生時，會不會又得改一次

| 之後的事 | A | B | C | D1 |
|---|---|---|---|---|
| **Relationship 再擴充**（新的關係種類、更多維護規則） | 不必改；新規則照舊要設計排在哪一步 | 可以改成 Bevy 的 hook＋指令；但現有 5b 的使用者決定全部重來 | 不必改：來源是一格，照同一條規則；目標側照舊由 5b 看淨變化 | 同 C，但跨 System 改同一個來源時仍是 Insert 贏 |
| **observer 連鎖**（要看到中間過程、逐筆反應） | 做不到 | 做得到 | 做不到（淨變化）。要的話得走 B；C 寫的最後狀態測試可以沿用，合成的程式要丟 | 同 C |
| **網路複製** | 不受影響（送狀態） | 不受影響 | 不受影響；形狀和 bevy_replicon 相同（每格一個淨結果） | 不受影響 |
| **多 World** | 不受影響（每個 World 自己的同步點） | 同 | 同 | 同 |
| **作者自訂 Command**（不透明、拿整個 World） | 做不到；只能像 `Trigger` 那樣放在最後一步 | 直接成立 | 做不到，同 A——不透明的指令沒有「格」可以合成 | 同 C |
| **解除 Serial**（LIM-2） | 不受影響 | 照 Plan 位置，不看完成先後（Bevy 的做法） | 同左，鍵不變 | 同左 |
| **實體層的同型**（先生成再刪除→活下來） | 留著 | 一起解決 | **留著**（Q-C2） | 留著 |

## 4. Q-C1～Q-C3（選 C 或 D1 時才有）

### Q-C1. 這格原本不在，同一窗 Insert 後又 Remove——跑不跑 hook

- 研究頁的建議：**不跑**（淨變化為零；不 OnAdd、不 OnRemove，`Add<T>`／`Remove<T>` 的 observer 也不跑，也不觸發初始值的宣告）。
- 另一種：照 Bevy，先 OnAdd 再 OnRemove。
- **(a) 影響**：不跑＝C 的本體，沒有額外的檔案。要跑＝格要真的寫入再拿掉，Remove 階段卻在 Insert 階段之前，所以得加一個「Insert 之後的 Remove」階段；初始值（5a）會替這個短暫的格補出衍生的格（例：短暫的 `Transform` 補出 `GlobalTransform`），而衍生的格不會跟著消失。
- **(b) 代價**：不跑＝0。要跑＝多一個階段，粗估再加 0.5～1 個工作天，並且要定義衍生格怎麼收。
- **(c) 好處**：不跑——hook 的意思維持「同步點的淨變化」，和關係 5b 相同（`World.cpp:1271`～`:1277`「這一階段加上的格從未被通知，就不通知地拿掉」；`:1241`「nothing saw it」）。要跑——和 Bevy 的 hook 次數一致。
- **(d) 機制／功能**：機制上的一致性。功能上的損失：靠「加上元件」的副作用當事件用的寫法（加上 `Stunned` 播音效、同一步又拿掉）不會觸發。這種需求在 GYO 的正路是 `Trigger` 或 `Message`（DI-KS 10）；flecs 的文件也明寫不要這樣用（`docs/ObserversManual.md:124`）。
- **(e) 擴展性**：不跑，和複製（淨結果）一致。之後若真的需要逐筆的通知，那是 B 的範圍，不是把這一題改回來就有。

### Q-C2. 「生成勝出」（同一窗先生成 Y 再 despawn Y，Y 活下來）要不要一起改

- 研究頁的建議：**這次不改**。
- **(a) 影響（若一起改）**：第 2 步與第 4 步之間要對同一個 id 的 spawn 與 despawn 照 (planPos, recSeq) 合成，形狀和 C 相同，只是鍵是實體。連帶要重看：生成拒絕 F-13（`World.cpp:1067`～`:1154`）、關係的連帶刪除（第 2 步的展開，`:955`～`:1045`）、對 Y 的 Insert 變成丟棄。`SkeletonTests.cpp:342`～`:344` 的前半也改判定；`system-contract-page.zh-Hant.md` 第 5 點整段改寫。
- **(b) 代價**：一起改粗估再加 1～2 個工作天（本文的估計，沒有細算），而且它是使用者 2026-11-11 明確接受過的代價（K.3 第 12 項，`spec.zh-Hant.md:1220`：「代價是『同窗生成又刪除同一個新 id』從不可見變成生成勝出」）。不改＝0，但 `SkeletonTests.cpp` 同一案之後可能要改第二次判定。
- **(c) 好處（若改）**：11-14 記的兩個反直覺結果一次都清掉；格與實體兩層規則一致。
- **(d) 機制／功能**：機制上的一致性。功能上目前沒有實例碰到。
- **(e) 擴展性**：不改的話，C 之後的狀態是「格照記錄先後、實體不照」，這是下一個最可能被問的地方。規格說「只有生成者自己能寫出這種程式」（`spec.zh-Hant.md:687`）；但訊息是當場可讀的，生成者把 Y 的 id 用 `Message` 交給同一個 stage 後面的 System、後者 despawn Y，也是同一窗——所以不只生成者自己（從機制推的，未確認、沒有實例）。

### Q-C3. I4 的 `step.taken`→`OutOfReach` 留不留

- 研究頁的建議：交 I4 的卡判。
- **(a) 影響（若拿掉）**：`GroundItems.cpp:410`～`:412`；`SearchTests.cpp:177`～`:208` 那一案改判定；突變 `pvp-i4s-drop-taken`；I4-search 宣告修訂 8 的 4.5（`docs/architecture/target/v2/inventory-i4-search-declaration.zh-Hant.md:23`、`:176`）；合併前核准頁第 3 節第 4 列。
- **(b) 代價**：研究頁沒寫到兩件。(1) 這條規則是**使用者 2026-12-11 隨 #475 合併核准的**（`HANDOFF.md:1117`「一起核准的……第 3 節第 4 列」），拿掉是推翻一個使用者決定，要問。(2) 這個擋法原本是為了另一個問題加的：同一步「整個撿起再丟下」時，`SearchItems` 看不到中間狀態，別人的 `Revealed` 不會被忘掉（`2026_12_10_gyo2_inventory_i4_search.zh-Hant.md:81`）。先前的修法 `ForgetHolder` 因為雙重狀態被換成現在的擋法。所以 Kernel 改成 C 之後拿掉擋法，`Revealed` 的問題會回來，要把 `ForgetHolder` 那條路加回去。
- **(c) 好處（若拿掉）**：玩家同一步撿起又丟下會照做，不再回 `OutOfReach`。
- **(d) 機制／功能**：純功能（遊戲規則），和 Kernel 的機制無關。
- **(e) 擴展性**：無關。留著不妨礙任何事；它只是從「唯一的避法」變成「遊戲選的規則」。

## 5. 結論

### 5.1 推薦：C；Q-C1 不跑 hook；Q-C2 這次不改但登記；Q-C3 留著、交 I4 的卡

理由，依重要性：

1. **這是機制自己的一致性，不是為 I4 開的例外**。同一個鍵的多筆延後紀錄，Kernel 對 Insert／Insert 照 (planPos, recSeq)、對 Resource 的 Set／Remove 也照（有測試守，第 2.4 節），只有元件格的 Remove 對 Insert 不照。C 把這個例外拿掉，規則變成一條。「底層機制不放鬆」在這裡的意思是把例外補齊，不是維持例外。
2. **11-14 擋的東西，11-16 之後 Kernel 已經在別處接受了**。跨 System 的 Insert／Insert 照登記順序平手是現行規則（DI-KS 5）。Remove 對 Insert 繼續擋，換到的「固定」是「Insert 永遠贏」，沒有作者要這個結果。11-14 決定的核心（despawn 的位置）C 不碰。
3. **各家的共同點支持 C 的形狀，不是 B 的形狀**。會重排的實作（flecs、bevy_replicon）都先把同一格收斂成淨結果再重排（第 1.7 節第 2 點）。GYO 已經選了重排（分階段），缺的是收斂那一步。
4. **代價和換到的東西相稱**。C 約 1.5～2 天、改三步、一案改判定；B 是 6～10 天、重問五組使用者決定，多換到的「逐筆通知」「自訂指令」目前沒有功能在等。D1 的代價和 C 相同，卻留下兩套規則，並且修不到跨 System 的那一類（`PeerControls`）。
5. **Q-C1 不跑**：和 5b 的淨變化一致；要跑就得加階段、處理衍生格，而得到的是 GYO 不鼓勵的寫法。
6. **Q-C2 這次不改**：它是使用者 11-11 明確接受的代價，目前沒有實例；但要在〈後續小事〉登記「C 之後格與實體兩層不一致」和觸發條件（第一個碰到的實例），不要讓它再被當成新發現。
7. **Q-C3 留著**：它是使用者剛核准的遊戲規則，而且拿掉會讓 `Revealed` 的問題回來。Kernel 改不改都不必動它。

### 5.2 如果這個推薦錯了，最可能錯在哪裡

1. **使用者其實更看重「兩個 System 之間結果固定」**。具體情境：一個狀態效果 Module 在命中時 Insert `Stunned`，另一個作者的淨化 Module 在同一個 stage Remove `Stunned`，兩邊沒寫先後。今天不論誰先登記，`Stunned` 都在；C 之後看登記順序，換 Module 的登記順序就從「在」變成「不在」——差別比 Insert／Insert 的「值不同」大。如果這種情形比「同一步先加後拿」更該防，對的選項是 **D1**（或 A＋D2），不是 C。C 的緩解只有一半：型別化的指令會列在 `TieBreaks`，未型別化的 `Commands` 不會。
2. **之後需要逐筆的通知或自訂指令**。具體情境：要搬一段依賴 Bevy「on_add 一定會跑」的邏輯，或要讓作者寫拿整個 World 的延後指令。那時要走 B，C 寫的合成邏輯會被丟掉（最後狀態的測試留得下來）。如果現在就看得到這個需求，直接做 B 比先 C 再 B 便宜。
3. **只修一半，很快要修另一半**。C 之後「先加後拿→不在」「先生成後刪→活著」並存。若近期就有功能碰到後者（例：同一步生成的投射物在同一步命中後被刪），Q-C2 應該這次一起做，`SkeletonTests.cpp` 那一案也只改一次判定。
4. **工時低估**。I4 的 `ItemIn` 是關係的來源格，C 的第一個使用者就走在關係的路徑上（`rewired`、`attaches`、5b）。如果事前宣告寫到這幾種組合時發現要改到關係批 Q3 的規則（本階段拿掉或覆寫來源的實體，不由目標的 despawn 處理；`World.cpp:957`～`:959`），C 會從「改三步」變成「重開關係的決定」，那時應該停下回報，不是硬做。
5. **有程式依賴「Insert 贏」而本文沒看出來**。靜態讀過遊戲層全部延後 Remove 的呼叫點，沒有執行。`kernel.*` 與遊戲的 world 測試是這一項的實際檢查；C 的實作批改完第 3～5 步就該先跑完整套，看有沒有預期之外要改判定的案例。

> 2026-12-11 補：使用者已經決定（Q1 C、Q2 A、Q3 B、Q4 A）。Q3 和本節的推薦不同；決定、使用者的理由、兩點查證與新的停止條件見第 9 節。第 5 節原文不改。

### 5.3 要使用者決定的問題

**Q1（主問題）：同步點對同一格的 Remove 與 Insert 怎麼套用？**

- 機制：第 0.2 節。差別只在「同一格、Insert 之後有 Remove」這一種紀錄。
- 選項：
  - **A**：維持。Remove 階段永遠在 Insert 階段之前；作者自己擋。（文件 ~1 h）
  - **B**：全部照記錄順序逐筆套用，像 Bevy。（6～10 天，重問五組決定）
  - **C**：保留分階段，同一格照 (planPos, recSeq) 取淨結果，同 System 與跨 System 都照。（1.5～2 天）**推薦**
  - **D1**：只有同一個 System 內照記錄先後；跨 System 維持 Insert 贏。（~2 天）
  - **D2**：不改結果，只留診斷紀錄。（~0.5 天；可以和 A 併用）
- 取捨：C 與 D1 的差別＝第 5.2 節第 1 點（跨 System 沒寫先後時，要「照登記順序」還是「Insert 永遠贏」）。C 與 B 的差別＝第 5.2 節第 2 點。A 以外都會取代 2026-11-14 `v8-arch-gyo2-sync-order-keep` 的一部分：C、D1 只取代 Remove／Insert 那一半；B 全部取代。
- 證據：第 2.2～2.4 節；`World.cpp:1047`～`:1063`、`:1167`～`:1232`、`:1341`～`:1361`；`HANDOFF.md:47`、`:138`；`ImmediateChangeTests.cpp:978`～`:992`；`PvpWorld.cpp:1035`、`:1231`、`:1250`、`:1445`。

**Q2（選 C 或 D1 時；研究頁的 Q-C1）：原本不在的格，同一窗先加後拿，跑不跑 hook 與 observer？**

- 機制：這一格從頭到尾沒有真的存在過。
- 選項：**A** 不跑（淨變化為零，初始值也不補）。**推薦**。**B** 照 Bevy，先 OnAdd 再 OnRemove（要多一個階段，並決定補出來的衍生格怎麼收；再加 0.5～1 天）。
- 取捨：A 和關係 5b、複製的淨結果一致，但「靠加上元件當事件」的寫法不會觸發；B 和 Bevy 的 hook 次數一致，但讓分階段多一個特例。
- 證據：第 4 節 Q-C1；`World.cpp:1241`、`:1271`～`:1277`；Bevy `bundle/insert.rs:458`～`:467`、`bundle/remove.rs:196`～`:206`；flecs `docs/ObserversManual.md:124`、`:2708`。

**Q3（選 C 或 D1 時；研究頁的 Q-C2）：「先生成再刪除→活下來」要不要一起改？**

- 機制：despawn 階段在 spawn 階段之前，despawn 對窗開始時不存在的 id 沒有作用。
- 選項：**A** 這次不改，在〈後續小事〉登記不一致與觸發條件。**推薦**。**B** 同一批一起改（實體層做和 C 一樣的合成；再加 1～2 天，要重看生成拒絕與關係的連帶刪除）。**C** 另開研究卡，看完再定。
- 取捨：A 最小，但 C 之後格與實體兩層規則不同；B 一次清掉 11-14 記的兩個反直覺結果，但動到使用者 2026-11-11 接受過的代價（K.3 第 12 項）與 2026-11-15 的生成拒絕規則。
- 證據：第 4 節 Q-C2；`spec.zh-Hant.md:687`、`:1220`；`SkeletonTests.cpp:342`～`:344`；`World.cpp:1067`～`:1154`。

**Q4（研究頁的 Q-C3）：I4「這一步才撿起的件不能在同一步丟下」留不留？**

- 機制：遊戲層的規則（`GroundItems.cpp:410`～`:412`），2026-12-11 隨 #475 核准。
- 選項：**A** 留著，當成遊戲規則。**推薦**（Kernel 選哪個都不必動）。**B** Kernel 改好後拿掉（要把 `ForgetHolder` 加回來處理 `Revealed`，並改 I4-search 宣告 4.5）。**C** 交 I4 的卡評估後回報。
- 取捨：A 零成本，玩家同一步撿起又丟下會被拒絕；B 讓它照做，但推翻剛核准的規則，還要重解 `Revealed`。
- 證據：第 4 節 Q-C3；`HANDOFF.md:1117`；`2026_12_10_gyo2_inventory_i4_search.zh-Hant.md:81`；`SearchTests.cpp:177`～`:208`。

不問使用者、實作批自己判的：一致性指紋的版本號加一（照 F-12 的前例，成本一行）；新增突變的名字；測試檔放哪裡。

## 6. 核實紀錄：研究頁和現行程式不同的地方

抽查了研究頁引用的 Bevy 六處（`command_queue.rs:181`、`entity_command.rs:103`／`:146`／`:224`、`single_threaded.rs:199`、`schedule.rs:1954`）、flecs 三處（`commands.c:1058`～`:1063`、`:1096`～`:1100`、`:1157`）、Unity 兩處（`EntityCommandBuffer.cs:1583`～`:1592`、`:5414`～`:5417`）、MassSample `README.md:718`～`:730`：**都對得上**。研究頁在它自己的基準（`91e90e2f3`）上的 `World.cpp` 行號也對。下面是和現行 `gyo2` 不同或不夠準的：

| # | 研究頁寫的 | 現行（`4bcdcd48a`） | 性質 |
|---|---|---|---|
| 1 | `World.cpp` 的 `ApplySync` 與各步：`:822`、`:908`、`:1000`、`:1020`、`:1120`、`:1191`、`:1259`、`:1287`、`:1294`、`:1321` | `:869`、`:955`、`:1047`、`:1067`、`:1167`、`:1238`、`:1306`、`:1334`、`:1341`、`:1368`（#481 之後一律多 47 行） | 行號過時。HANDOFF、批次表、I4 的宣告與核准頁裡寫的 `World.cpp:1000`、`:1120` 同樣過時 |
| 2 | `detail/Context.hpp:105`～`:112`（`Record`） | `:107`～`:114` | 行號過時 |
| 3 | `Params.hpp:1266` 起（`Restore`） | 註解 `:1277`～`:1284`，函式 `:1285`～`:1313` | 行號過時 |
| 4 | `entity-store.md:144`～`:149`（DI 4） | `:146`～`:150`（該檔在兩個版本之間沒有變） | 行號差兩行 |
| 5 | `GroundItems.cpp:408`～`:418`「同一步撿起……再 Drop」 | `:408`～`:419` 只有 Drop；撿起在 `:478`～`:539`（`:508`、`:511`） | 引用不完整 |
| 6 | 落在 `ApplySync` 的突變「至少 24 個」 | 實數 150 個（144＋6）；第 3～5 步 18 個 | 下限偏低，影響 B 的工時估計 |
| 7 | A「要改的：只改文件……約 1 h」，沒提說明頁 | `system-contract-page.zh-Hant.md:160`～`:164` 已經把現況寫成對作者的規則 | 補充：A 的文件工作比研究頁寫的少 |
| 8 | 第 1.2 節把 `step.taken`、`step.removed`、`step.made` 一起說成作者為了這個問題維護的「疊加帳」 | 只有 `step.taken` 在 Drop 的那一個判斷是繞道；帳本本身是讀自己寫過的東西用的，任何選項下都要（第 2.6 節第 5 列） | 讀法要修正，否則會高估 C 的好處 |
| 9 | Q-C3「Kernel 改好後拿掉……還是留成遊戲規則」 | 沒提這條規則是使用者 12-11 隨 #475 核准的，也沒提它同時擋著 `Revealed` 的問題 | 補充（第 4 節 Q-C3） |
| 10 | 沒有寫 | Resource 的 Set／Remove 已經照記錄先後（第 2.4 節） | 補充：支持 C 的主要理由之一 |
| 11 | 沒有寫 | `PeerControls` 的潛在同型（跨 System，第 2.6 節第 2 列） | 補充：區分 C 與 D1 |
| 12 | B 的代價沒有提 Despawn 不產生衝突邊 | K.3 第 4 項（`spec.zh-Hant.md:1209`）；B 之下 despawn 的先後有意義卻不在 `TieBreaks` | 補充 |

研究頁的結論（原設計的理由、11-14 決定的兩半、DI-KS 5 拿掉前提、三家同一格照記錄先後、推薦 C）本文核實後都同意。

## 7. 未確認與未讀源碼

| # | 項目 | 狀態 |
|---|---|---|
| 1 | Unreal Mass 指令緩衝的實際行為（分組、組內先後、決定性） | **未讀引擎源碼**。只有 Epic 官方概觀（沒寫先後）與社群樣本的 README |
| 2 | flecs：加上又拿掉的那一格會不會觸發 OnAdd observer | 未確認（研究頁同） |
| 3 | Unity：跨執行緒同 sortKey 的平手不決定 | 未確認（研究頁從程式推的，本文未重讀） |
| 4 | bevy_replicon 伺服器端「只對收集當下還在的元件送變更」 | 未確認（只讀了 Client 端與訊息格式） |
| 5 | `PeerControls` 的潛在同型是否真的走得到、後果 | 未確認（靜態讀出，沒有寫測試重現） |
| 6 | 遊戲層沒有依賴「Insert 贏」的寫法 | 未確認（靜態讀過呼叫點，未執行） |
| 7 | 狀態機 Exit／Enter 的 UI root 增刪不受影響 | 未確認（從 DI-KS 19 推的） |
| 8 | J-32 的 golden 在 C 之下不變 | 未確認（讀劇本推的，未執行）；在 B 之下變不變也未確認 |
| 9 | net 的 Client 端寫入全部是當場改 | 抽查三處，未讀完 `Replication.cpp` |
| 10 | 「先生成再刪除」經 `Message` 也能跨 System 發生 | 未確認（從機制推的，沒有實例） |
| 11 | 工時：C 的 1.5～2 天、B 的 6～10 天、Q-C2 一起改的 1～2 天 | 估計，沒有細分到步驟 |
| 12 | EnTT | 本機沒有源碼，未比 |

## 8. 撰寫方式

本文由 Fable／high 撰寫（Fable 5.2，單一 agent，沒有再開子 agent），是使用者 2026-12-11 對這一案的指定（「這個 case 可以用 fable/high」）。這和 `agents/navigator.md`「Fable 只用在純淨 Code Review 和失敗後換模型」不同；依據是 `AGENTS.md` §2-6（使用者決定），本案單次例外，不改 `agents/navigator.md`（`HANDOFF.md:1121`）。

## 9. 使用者的決定（2026-12-11）

本節在使用者決定之後補寫；第 0～8 節是決定之前的材料，原文不改。行號以第 9 節的依據（頁首）為準。沒有執行任何建置或測試；「從程式讀出、沒有跑過」的地方照舊標「未確認」。

### 9.1 決定

出處：HANDOFF `v8-arch-gyo2-1211-kernel-sync-net-result`（`docs/architecture/target/v2/HANDOFF.md:1126`；使用者本人，side chat 轉主會話，主會話核對過原話）。

| 問題 | 本頁第 5 節的推薦 | 使用者的決定 | 相同嗎 |
|---|---|---|---|
| Q1 套用順序 | C | **C**：保留分階段；同一格照 (planPos, recSeq) 取淨結果，同一個 System 與跨 System 都照 | 相同 |
| Q2（Q-C1）原本不在的格，同一窗先加後拿 | A：不跑 hook | **A**：不跑 hook／observer、不補初始值 | 相同 |
| Q3（Q-C2）「先生成再刪除→活下來」 | A：這次不改，登記 | **B**：這次一起改，實體層照同一條淨結果規則 | **不同** |
| Q4（Q-C3）I4 的 `step.taken`→`OutOfReach` | A：留著 | **A**：留著，當遊戲規則 | 相同 |

實作另開卡；寫本節時使用者還沒有說開卡。

### 9.2 Q3 和推薦不同的地方，與使用者的理由

本頁推薦 A 的依據是「功能上目前沒有實例」加上「這是 2026-11-11 明確接受過的代價」（第 4 節 Q-C2 的 (b)、(d)）。使用者選 B，理由（HANDOFF `:1126`）：

1. 使用者 2026-11-30 已經定過同一形狀的原則：`v8-arch-gyo2-net-tick-as-commit`（`HANDOFF.md:585`）「一個 tick＝一次 commit，只送淨結果，不寫特例」。同步點是同一個形狀；C 是把這條原則補到 Kernel。
2. 只做格這一層，會留下兩條規則：「先加後拿→不在」與「先生成後刪→活著」。後者就是一個特例。
3. 同一步生成又消失的實例（投射物、怪物掉落）正是接下來要做的功能——第 5.2 節第 3 點寫的「只修一半，很快要修另一半」成立。
4. `tests/common/kernel/SkeletonTests.cpp:330`～`:348` 的前後兩半一次改判定，不改兩次。
5. 11-11 接受過的代價（K.3 第 12 項，`docs/architecture/plans/kernel/spec.zh-Hant.md:1220`）被使用者自己 11-30 的原則取代；HANDOFF 寫明是取代，不是默默推翻。

本頁推薦 A 時沒有翻到 11-30 這一筆（第 2.1 節的歷史只列到 11-11、11-14、12-10），這是推薦錯的原因：把「以前接受過」當成現在仍成立的前提，沒有查它之後有沒有被更一般的原則蓋過。

### 9.3 查證一：11-11「先刪再生」照淨結果＝替換，仍成立嗎

**結論：部分成立。** 成立的層次：同一次套用裡，Despawn 記在 Spawn 之前（同一個 System 內，或兩個有先後的 System）——現在是替換，淨結果也是替換。不成立的層次有兩個：(1) 現在的替換不看先後，淨結果之後看先後；(2) 跨 System 而兩邊沒有衝突邊時，結果改由登記順序決定，而且不列在 `TieBreaks`。

**先回答「生成會不會拒絕活著的 id，讓替換走不到」**：不會。拒絕（`IdAlive`）是在第 4 步判的（`engine/ecs/kernel/src/World.cpp:1122`），那時第 2 步的 despawn（`:1001` 的迴圈）已經套完；同一次套用裡有 Despawn(X) 與 Spawn(X)，X 在第 4 步已經不在，Spawn 被接受。守著它的測試：`tests/common/kernel/SpawnRejectTests.cpp:346`～`:359`（同一個 System 先刪再生是 rejoin，`RejectedSpawns() == 0`，hook 看到 `remove:7 add:7`）、`:772`～`:786`（兩個 System）、`tests/common/kernel/WorldTests.cpp:521` 起的 subcase。只有 Spawn、沒有同一次套用的 Despawn 時才是 `IdAlive`（`SpawnRejectTests.cpp:296`）。

**四種情形**（「舊 id」＝窗開始時活著；「新 id」＝窗開始時不存在；兩筆在同一次套用、同一個記錄者）：

| # | 情形 | 現行程式 | 實體層的淨結果規則 | 變了嗎 |
|---|---|---|---|---|
| 1 | 舊 id，Despawn→Spawn | 替換：舊實體在第 2 步銷毀（跑 OnRemove），新實體在第 4 步生成 | 替換 | 不變 |
| 2 | 舊 id，Spawn→Despawn | **替換**（和 #1 相同：第 2 步先套 Despawn，第 4 步 X 已不在、Spawn 被接受；不看記錄先後） | **不存在**：最後一筆是 Despawn。11-30 的說法是「先生再刪不送（原本有就送刪除）」 | **變** |
| 3 | 新 id，Spawn→Despawn | **活著**（第 2 步的 Despawn 對不存在的 id 沒有作用，`World.cpp:1001`；第 4 步生成）——就是「生成勝出」 | **不存在**；照 Q2 的同一個道理，沒有人看過它，不跑 OnAdd、不補初始值 | **變**（Q3＝B 要改的就是這一格） |
| 4 | 新 id，Despawn→Spawn | 存在（Despawn 沒有作用） | 存在 | 不變 |

#1、#3 有測試（`SpawnRejectTests.cpp:346`、`SkeletonTests.cpp:342`～`:344`）；#2、#4 的「現行」是從 `World.cpp:955`～`:1165` 讀出來的，沒有找到直接守著的測試，未確認。

所以 11-11 `v8-arch-gyo2-sync-order-keep`（`HANDOFF.md:47`）要保住的那個用法——同 id 重新加入，作者先記 Despawn 再記 Spawn——**照舊成立**（#1），也和 11-30 的「先刪再生＝替換」一致；`HANDOFF.md:77`（`-nested-same-id-respawn-not-engine`）給作者的寫法也是「同一個 System 先 despawn 再以同 id spawn」，不受影響。hook 佇列那一段（第 0 步）和窗內紀錄（第 1～7 步）本來就是先後兩次套用（`World.cpp:1386`、`:1395`），已經照先後，不受影響（`SpawnRejectTests.cpp:361`、`:501`）。

**不成立的兩層：**

- **(1) 先後開始有意義（#2）。** 今天 Spawn(X)、Despawn(X) 不論誰先記都是替換；之後只有「先刪再生」是替換，「先生再刪」是刪除。這是 Q3＝B 的本意，不是副作用，但 `spec.zh-Hant.md:687`（F.2 的「結果」段）與 `system-contract-page.zh-Hant.md` 第 5 點要改寫成「看先後」；`docs/architecture/target/kernel.zh-Hant.md:48`（DI-KS 9 併入的「despawn……對窗開始時不存在的 id 無作用」）與 `spec.zh-Hant.md:1209`（K.3 第 4 項同一句）在 #3 之後不再是真的，要一起改——這兩處是 Design Invariants 與已決定的規格條文，實作卡的事前宣告要列出來。
- **(2) 跨 System 且沒有衝突邊。** `Despawn` 參數不是寫者、不產生衝突邊（`engine/ecs/kernel/include/engine/kernel/Params.hpp:717`～`:729`；`engine/ecs/kernel/src/Scheduler.cpp:104`～`:122` 的 `ConflictBetween` 只看 writes／reads／effects／deferredWrites；K.3 第 4 項，`spec.zh-Hant.md:1209`）。System A 只記 Spawn(X)、System B 只記 Despawn(X)，兩邊沒寫先後：
  - 今天：不論登記順序，結果相同（#1、#2 都是替換；#3、#4 都是存在）。
  - 淨結果之後：B 在前是 #1／#4，A 在前是 #2／#3——X 在不在由登記順序決定，而這一對不衝突，所以**不會列在 `TieBreaks`**。
  - 這和現有的一條性質相反：「兩個不衝突的 System 換登記順序，World 不變」（`WorldTests.cpp:500`～`:502`；DI-KS 5，`kernel.zh-Hant.md:34`；`HANDOFF.md:83` 當初改規則的理由也是它）。
  - 權威的一致性 fingerprint 也看不到這一對的先後：它只收「寫決策資料」的 System（`engine/modules/authority/src/Consistency.cpp:105`～`:112`），而「寫」是 writes＋deferredWrites＋annotatedWrites＋初始值的連鎖（`Consistency.cpp:83`～`:103`），Despawn 不在裡面；只有 Despawn 的 System 不會被收進去（`ServerAuthorityStrategy.cpp:313`～`:315`）。兩端登記順序不同時，fingerprint 相同、X 在不在卻不同（從程式讀出，未確認）。
  - 性質上和 Q1＝C 已經接受的「跨 System 看登記順序、未型別化的 `Commands` 不列 `TieBreaks`」（第 5.2 節第 1 點）是同一類，但後果從「一格在不在」變成「一個實體在不在」，而且 Despawn **永遠**不列（型別化的 Insert／Remove 至少會列）。要補的話是給 Despawn 加衝突邊，那是重開 K.3 第 4 項（使用者 11-11 的決定）。
  - 走得到的條件：B 要知道 X。今天 `games/`、`engine/modules/` 沒有延後的 `SpawnWithId<…>` 參數（`git grep`；net 的 Client 端是 `world.SpawnWithId` 當場生成，`engine/modules/net/include/engine/net/Replication.hpp:998`，不經同步點的紀錄）；配發器配的 id 只有生成者當場拿得到，要交給另一個 System 得經 `Message` 或 Resource（第 7 節第 10 項，仍未確認、沒有實例）。「投射物同一步生成、同一步命中後被另一個 System 刪掉」就是這個形狀。

**對實作卡停止條件的影響**：(1) 不碰任何一條停止條件，但把兩處條文（DI-KS 9、K.3 第 4 項的後半句）列進要改的範圍。(2) 不在主會話列的兩條停止條件（關係的連帶刪除、F-13）裡——它碰的是「Despawn 不產生衝突邊」。建議實作卡的事前宣告把它寫成一個要使用者看的點：A. 接受（和 Q1 的未型別化 `Commands` 同樣處理，寫進規格的已知限制）；B. 給 Despawn 加衝突邊（重開 K.3 第 4 項，範圍會超出這張卡）。本頁不替使用者選。

### 9.4 查證二：11-15 的生成拒絕和淨結果衝突嗎

**結論：部分成立。** 成立的層次：一個 id 在一次套用裡只有一筆 Spawn 時不衝突。不成立的層次：(1) 「看窗開始時活不活著」這句話和程式不同，淨結果之後判定點還要再換一次；(2) 一個 id 有兩筆以上 Spawn、中間夾著 Despawn 時，`HANDOFF.md:83` 的「同一個記錄者留第一筆」和淨結果給出不同的答案，**要改範圍**；(3) 兩個記錄者時，照位置判會把 `HANDOFF.md:83` 當初拿掉的「結果看登記順序」帶回來。

**先更正前提**：現行程式看的不是「窗開始時」，是「這一次套用的第 2 步（despawn）之後」（`World.cpp:1122`；`spec.zh-Hant.md:732` 的 F-13 寫的也是「id 還活著」）。照「窗開始時」判的話，舊 id 的先刪再生會被拒，和 11-15 自己保留的「『先刪除、再生成』配成一對照舊有效」（`HANDOFF.md:79`）相反。三種判定點：

| 判定點 | 單獨 Spawn 到活著的 id | 舊 id Despawn→Spawn | 舊 id Spawn→Despawn |
|---|---|---|---|
| 窗開始時（side chat 的說法） | 拒絕 `IdAlive` | 拒絕（和 `HANDOFF.md:79` 相反） | 拒絕，X 被刪 |
| 第 2 步之後（現行，`World.cpp:1122`） | 拒絕 `IdAlive` | 接受＝替換 | 接受＝替換 |
| 照記錄先後走到這一筆時（淨結果） | 拒絕 `IdAlive` | 接受＝替換 | Spawn 不成立，X 被刪 |

**不衝突的部分**（一個 id 一筆 Spawn）：

- 單獨往活著的 id 生成 → 仍是 `IdAlive`、留紀錄、給理由（`SpawnRejectTests.cpp:296`）。使用者 11-15 的兩個要求（「我只要發送一個不存在的編號，就能把服務給炸了」→ 不停 World；「拒絕的話，需要明確給出理由」）不受影響。
- 先刪再生 → 仍接受（`:346`、`:772`）。
- 落在配發器範圍 → 仍先判（`World.cpp:1108`～`:1110`；`SpawnRejectTests.cpp:648`「despawn 照做、spawn 丟掉」在淨結果下結果相同）。

**衝突或要補定義的情境：**

1. **舊 id，同一個 System：Spawn(X)→Despawn(X)**（上表右下）。淨結果下這筆 Spawn 不成立。要定義它算不算一筆 `RejectedSpawn`：照記錄先後看，它就是「往活著的 id 生成」，應該留 `IdAlive`（使用者 11-15 要理由，是為了查得到內部的 bug；這一筆正是那種 bug）。若實作成「被後面的 Despawn 蓋掉、不留紀錄」，就把今天查得到的訊號吃掉了。新 id 的 Spawn→Despawn（第 9.3 節 #3）則是正當用法，不該留拒絕紀錄。兩者要分開。
2. **`HANDOFF.md:83` 的「同一個記錄者留第一筆」要改範圍。** 新 id X，同一個 System 依序：Spawn(X){a}、Despawn(X)、Spawn(X){b}。
   - 現行（`World.cpp:1130`～`:1137`）：第 2 步 Despawn 沒有作用；第 4 步同一個記錄者留第一筆 → X 帶 {a}，{b} 被記成 `IdSpawnedTwice`。
   - 淨結果：生成、刪除、再生成 → X 帶 **{b}**，沒有東西該被拒。
   - 所以「留第一筆」要改成只在**這個 id 最後一筆 Despawn 之後**的 Spawn 之間比。沒有 Despawn 夾在中間時（`SpawnRejectTests.cpp:390`、`:484`）結果不變。
3. **兩個記錄者，其中一個先刪再生**。A：Spawn(X)；B：Despawn(X)、Spawn(X)；X 是新 id。
   - 現行：兩個記錄者 → 全部丟掉，不論登記順序（`World.cpp:1138`～`:1149`；`SpawnRejectTests.cpp:435`、`:899`～`:915`；同形狀而 X 由第 0 步生成的是 `:988`～`:1003`，結果「11 不在、兩筆都丟」）。
   - 若照情境 2 的改法也套到兩個記錄者（只比最後一筆 Despawn 之後的 Spawn）：A 在前 → A 的 Spawn 在 Despawn 之前、不算，只剩 B 的一筆 → 接受，X 存在；B 在前 → Despawn 之後有兩個記錄者的兩筆 → 全丟，X 不存在。**結果看登記順序**；A、B 的 bundle 不相交時兩者不衝突（`SpawnRejectTests.cpp:1007`），不列 `TieBreaks`——正是 `HANDOFF.md:83` 記的 B-1（「留前面的」會讓 World 摘要依賴兩個不衝突 System 的登記順序）。
   - 一個不把它帶回來的寫法（本頁的建議，未經審查）：**兩個以上記錄者照舊不看位置、全部丟掉**；只有同一個記錄者的才以最後一筆 Despawn 為界。這樣 `:435`、`:899`、`:988` 三案的判定都不變。
4. **A 只 Spawn(X)、B 只 Despawn(X)**：就是第 9.3 節的 (2)，不重複。

**對實作卡停止條件的影響**：情境 1～3 都要動 F-13 的定義——判定點從「第 2 步之後」換成「照先後走到這一筆時」，以及「生成了兩次」的比較範圍——落在 `World.cpp:1067`～`:1154` 與 `spec.zh-Hant.md:732`（F-13 列）、`:687`。這**直接碰到主會話加的停止條件**「若要重開……生成拒絕 F-13（`:1067`～`:1154`）的規則，停下回報」。換句話說，Q3＝B 之下這條停止條件不是「可能碰到」，是事前就知道會碰到。建議不要等實作到一半才停：把情境 1～3 的答案寫進實作卡的事前宣告，在動工前核准時一起看；`HANDOFF.md:83` 的改範圍（情境 2）要寫成「補充 11-15 的決定」，不是默默改。11-15 決定的三件事本身——丟掉那一筆、留計數、給理由（`HANDOFF.md:79`）與細節的形狀（`:89`）——不用改。

### 9.5 查證時另外看到的三件事

1. **關係的目標在同一窗生成又刪除。** 同一窗生成 Y、生成 C（帶 `ChildOf(Y)`）、再 Despawn(Y)。今天 Y 活著，C 掛在 Y 底下。淨結果之後 Y 不存在；C 的關係在 5b 會因為目標不成立被拒、來源格被拿掉（`World.cpp:1249`～`:1256`），C 自己留下來、沒有父。這和今天「Y 是舊實體、同一窗被刪、同一窗生成的 C 指向它」的結果相同（第 2 步的連帶刪除只展開當時已存在的來源；從程式讀出，未確認），所以**照現行 5b 的規則走就不必重開**。只有想要「C 跟著 Y 一起消失」（`ChildOf` 的 `OnTargetDespawn::Despawn`，`engine/ecs/kernel/include/engine/kernel/Relationship.hpp:197`；Bevy 逐筆套用時是這個結果）才要改第 2 步的展開（`World.cpp:955`～`:1045`），那就碰到另一條停止條件。例：投射物 Y 帶一個尾跡子實體 C，同一步生成、同一步命中——C 會留下來變孤兒。事前宣告要寫明選哪一個。
2. **格的淨結果要不要以實體的最後一筆 Despawn 為界。** 舊 id X，同一窗依序：Insert(X, c)、Despawn(X)、Spawn(X){bundle}。今天第 5 步的 Insert 在第 4 步之後，會落在**新的** X 上（從 `World.cpp:1167`～`:1232` 讀出，未確認；沒有找到測試）。照先後，這筆 Insert 是給舊 X 的，應該跟舊 X 一起沒了。Q1（格）與 Q3（實體）合起來才有這個問題，兩邊單獨看都看不到。
3. **遊戲層有一個形狀上相同的地方。** `games/object_fps_pvp/src/world/GroundItems.cpp` 的 Split 生成新的一疊（`:454`～`:456`，`step.made`），同一步若有另一筆把那一疊整疊併走，會 Despawn 它（`:445`～`:447`）。今天那個實體會活下來（生成勝出），步尾的 `Stack` 補寫因為 `step.counts.erase` 不會發生（`:587`）。走不走得到未確認——Client 要先知道新 id 才送得出第二筆，照規矩的 Client 拿不到。Q3＝B 之後這條路自動變成「不存在」，不用另外修。

### 9.6 估時與停止條件

- **估時**：主會話記的是從 1.5～2 天變約 2.5～4 天（`HANDOFF.md:1126`）。本節不重估，只指出這個數字**沒有含**的項目：第 9.4 節情境 1～3 的 F-13 定義改寫與 J-55 相關測試的對照、第 9.3 節 (1) 的兩處條文（DI-KS 9、K.3 第 4 項）、第 9.5 節第 1、2 點的定義。若第 9.3 節 (2) 選「給 Despawn 加衝突邊」，範圍超出這張卡，要另估。
- **停止條件**（實作卡）：
  1. 第 5.2 節第 4 點原有的：寫到關係的組合（`rewired`、`attaches`、5b）時若要改關係批 Q3 的規則（`World.cpp:957`～`:959`），停下回報。
  2. 主會話新加的：若要重開關係的連帶刪除（`World.cpp:955`～`:1045`）或生成拒絕 F-13（`:1067`～`:1154`）的規則，停下回報不硬做。兩段行號在現在的 worktree 核對過，正確（`:955` 是第 2 步的開頭、`:1045` 是它的結尾；`:1067` 是第 4 步的註解開頭、`:1154` 是拒絕迴圈的最後一句，迴圈的右括號在 `:1155`，`:1156`～`:1165` 是接受的那幾筆）。
  3. 本節的查證結果對照：F-13 那一半**事前就會碰到**（第 9.4 節）；連帶刪除那一半**看第 9.5 節第 1 點選哪一個**；另有一點不在這兩條裡（第 9.3 節 (2)，Despawn 沒有衝突邊）。
- **建議的處理**：這三點都在設計段解決——寫進實作卡的事前宣告、動工前核准時給使用者看——不要留到實作段才照停止條件停下。

### 9.7 行號重新核對（`4bcdcd48a` → 第 9 節的依據）

`git diff --stat 4bcdcd48a HEAD` 核對：`engine/` 底下本頁引用的檔、`tests/common/kernel/`、`tests/object_fps_pvp/world/SearchTests.cpp`、`spec.zh-Hant.md`、`kernel.zh-Hant.md`、I4-search 的宣告與 dev_log **沒有變**，第 0～8 節對它們的行號仍然正確（`World.cpp` 各步的行號另外逐一對過）。變了的是遊戲層三個檔；第 0～8 節的原文不改，對照如下：

| 檔 | 第 0～8 節寫的 | 現在 | 出現在 |
|---|---|---|---|
| `GroundItems.cpp` | `:139`～`:146` | 不變 | 0.1 |
| `GroundItems.cpp` | `:293`～`:299` | `:288`～`:295` | 2.6 第 5 列 |
| `GroundItems.cpp` | `:384`（`Carry`） | `:379` | 2.3 |
| `GroundItems.cpp` | `:408`～`:419`（Drop） | `:403`～`:414` | 6 第 5 列 |
| `GroundItems.cpp` | `:410`～`:412`（`step.taken`→`OutOfReach`） | `:405`～`:407` | 0.1、2.6、4、5.3 |
| `GroundItems.cpp` | `:415`、`:416` | `:410`、`:411` | 0.1 |
| `GroundItems.cpp` | `:478`（`PickUp`）、`:478`～`:539` | `:473`、`:473`～`:534` | 2.3、6 |
| `GroundItems.cpp` | `:508`、`:509`、`:511` | `:503`、`:504`、`:506` | 0.1、6 |
| `PvpWorld.cpp` | `:1035`（`TakeHandIns` 的 Insert） | `:1045` | 2.6、5.3 |
| `PvpWorld.cpp` | `:1072`（`LeaveOnRequest` 的 Remove） | `:1083` | 2.6 |
| `PvpWorld.cpp` | `:1231`、`:1250`（`SeatPlayers`） | `:1241`、`:1260` | 2.6、5.3 |
| `PvpWorld.cpp` | `:1445`（`SettleRounds` 的 Remove） | `:1493` | 2.6、5.3 |
| `PvpWorld.cpp` | `:2208`～`:2226`（登記） | `:2267`～`:2289` | 2.6 |
| `ClientWorld.cpp` | `:1516`～`:1525`（`Overhead`） | `:1557`～`:1566` | 2.6 |
| `ClientWorld.cpp` | `:2045`～`:2049`（`TakeOverlay`） | `:2086`～`:2090` | 2.6 |
| `ClientWorld.cpp` | `:3231`～`:3236` | `:3284`～`:3289` | 2.6 |
| `Screens.cpp`、`ResumeScreen.cpp`、`Targets.cpp` | `:131`～`:135`、`:196`～`:198`、`:103`～`:104` | 不變 | 2.6 |
| `HANDOFF.md` | `:47`、`:138`、`:1117`、`:1121` | 不變；本節新引用 `:77`、`:79`、`:83`、`:89`、`:585`、`:1126` | 多處 |

主會話訊息裡的行號：`World.cpp:955`～`:1045`、`:1067`～`:1154`、`SkeletonTests.cpp:330`～`:348`、`HANDOFF.md:47`、`:79`、`:83`、`:89`、`:585`、`:1126` 都對；`HANDOFF.md` 活動紀錄裡生成拒絕那張卡的一筆現在在 `:1264`（訊息寫「≈」）。

本頁全部由 Fable／high 撰寫（使用者對本卡的指定，AGENTS §2-6）。
