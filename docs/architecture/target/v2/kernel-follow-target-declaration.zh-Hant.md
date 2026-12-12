# 事前宣告：Kernel 子實體跟著關係目標消失（`v8-arch-gyo2-kernel-follow-target`）

**修訂 0**（2026-12-12）。Owner：「任務卡」Kernel 子實體跟著關係目標消失（GYO2 重建主會話 `local_cb825af5` 開出，回報主會話）。分支 `claude/charming-moser-e88fb9`，draft PR 開向 `gyo2`；宣告與之後的實作同一條功能線、同一張 PR。

**上段**（`agents/navigator.md`）：改 Kernel 同步點的關係與連帶刪除語意，碰 Design Invariants（DI-KS 31、32、34）與使用者已核准的決定（KR #295 的 Q3 第 2 點、#498 的 N4）。

**程式依據**：
- `gyo2` 的 `ce40457c0`（本 worktree 的 HEAD）。
- #498 分支 `claude/gyo2-kernel-net-result-449edd` 的 `43ef230b6`（還沒合併）。本卡的實作建在 #498 之上；**本文 `World.cpp`、`Executor.cpp` 的行號一律指 #498 分支的這個版本**。其他檔案的行號指 `ce40457c0`。

**依據**：
- #498 宣告（`kernel-net-result-declaration.zh-Hant.md`，修訂 1 `b2fdeb601`）第 5.5 節 N4、第 9.1 節、第 12 節。
- HANDOFF `v8-arch-gyo2-1212-approve-498-start`（N4：#498 照 5b 讓子實體留下＋拒絕紀錄，「跟著消失」另開卡）、`v8-arch-gyo2-1212-open-four-followup-cards`（開本卡）。
- KR 宣告（`kernel-relationship-declaration.zh-Hant.md`）第 5.6 節 Q3（使用者 2026-11-23 核准）。
- 通用關係宣告（`kernel-relationship-general-declaration.zh-Hant.md`）與 DI-KS 29～34（使用者 2026-11-29 核准）。

沒有執行任何建置或測試。凡是「從程式讀出、沒有跑過」的判斷，標「未確認」。

---

## 1. 這一批做什麼

### 1.1 先用遊戲講

- **投射物和尾跡**（#498 N4 的例子）：武器 System 生成子彈 Y，再生成尾跡 C（帶 `ChildOf(Y)`）；同一步命中判定的 System 刪掉 Y。
  - #498 之後：Y 是幽靈（沒有存在過）；C 的 `ChildOf` 在 5b 因為 Y 不活著被拒，C 留下、沒有父，留一筆 `RejectedRelationship`。場上多一個沒人管的尾跡。
  - 本卡之後：C 跟著 Y 一起不存在。C 沒被任何人看過，所以和 Y 一樣是幽靈：不生成、不跑 hook、不留紀錄。
- **角色死的同一步拿到武器**：角色 P 是舊實體。死亡 System 刪掉 P；同一步發裝備的 System 生成武器 W（帶 `ChildOf(P)`）。
  - 今天和 #498 之後：W 留下、沒有父，留一筆紀錄（KR Q3 第 2 點，使用者 2026-11-23 核准）。
  - 本卡之後：W 跟著 P 消失，不論兩個 System 誰先記。和「W 在上一步就掛好、這一步 P 被刪」的結果相同。
- **容器同一步生成又刪除，物品放進去**：`ItemIn` 是 `Detach` 關係（`games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:271`，沒寫動作＝預設 `Detach`）。
  - 今天：物品留下、沒有 `ItemIn`，留一筆 `TargetNotAlive`。
  - 本卡之後（Q2＝A）：物品留下、沒有 `ItemIn`，**不留紀錄**——容器在這次套用裡確實存在過、然後被刪，物品被「拆開」是宣告的動作，不是錯誤。
- **指向一個早就不在的實體**（不變）：`ChildOf(99)`，99 不存在、這次套用也沒有生成它。照舊被拒、留 `TargetNotAlive`，C 留下。這是作者寫錯 id 的訊號，不能因為關係是 `Despawn` 就把 C 刪掉。

### 1.2 用機制的詞

同步點的一次套用裡，若一筆**本次套用寫下的**關係（spawn 的 bundle 帶的來源格，或 insert 的來源格；看淨結果留下的那一筆），指向的目標**在這次套用裡存在過、套用結束時不活著**，就照那一種關係宣告的 `OnTargetDespawn` 處理它的來源——和目標被刪時已經掛著的來源同一條規則（DI-KS 32、34）：

- `Despawn`：來源跟著不存在。本次新生成的來源是幽靈（#498 E5 的規則）；套用前就活著的來源照 DI-KS 32 的 despawn 處理（全部 OnRemove → 銷毀，它自己的 `Despawn` 關係的來源也連帶）。被連帶的來源再當成目標，重複到沒有新的為止。
- `Detach`：來源留下，那一筆關係不成立；本次新增的格不寫、不跑 hook，覆寫的格照今天拿掉（OnRemove 照跑）。不留 `RejectedRelationship`。

不看記錄先後（第 3.2 節）。目標在這次套用裡從來沒存在過的，照舊是 DI-KS 31 的 `TargetNotAlive`。

---

## 2. 前提表

| # | 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|---|
| P1 | 同步點照淨結果套用，單位是一次套用（N7）；幽靈不跑 hook、不留紀錄（Q2＝A、E5） | 使用者 2026-12-11、12-12（#498） | 新來源跟著消失時當成幽靈（第 3.3 節） |
| P2 | 同一階段裡明寫的關係紀錄優先於連帶，「不論誰先記」（KR Q3 第 1 點） | 使用者 2026-11-23 | 本卡也不看記錄先後（第 3.2 節，Q1＝C） |
| P3 | 同一階段刪父又掛子：子活著、沒有父、留紀錄（KR Q3 第 2 點） | 使用者 2026-11-23 | **本卡要改這一點**（Q1），交使用者 |
| P4 | 每一種關係在型別上宣告 `OnTargetDespawn`（`Detach` 預設、`Despawn`），Kernel 只照宣告處理（DI-KS 34、Q6） | 使用者 2026-11-29 | 「要不要連帶」已經是作者選的策略，本卡不加新開關（第 3.1 節） |
| P5 | `Restore` 不展開連帶（DI-KS 32） | 使用者 2026-11-29 | `Restore` 不做本卡的處理（第 3.4 節） |
| P6 | 連帶刪除依深度優先前序、明寫的 despawn 之間依 EntityId（Q4、P8） | 使用者 2026-11-23 | 舊實體來源的通知先後（第 5.3 節） |
| P7 | `EntityId` 沒有世代位元（`engine/ecs/entity_store/include/engine/entity_store/EntityId.hpp:9`） | 既有設計 | 「先刪再生＝替換」時，指向那個 id 的關係落在新身分（第 3.2 節最後一點） |
| P8 | 誤用不加守衛；守衛只守寫明的契約 | 使用者 2026-11-21 | 不為「指向錯的 id」加檢查，只保留既有的紀錄 |

---

## 3. 語意（完成標準的三點）

### 3.1 哪些關係

**所有關係，依各自宣告的 `OnTargetDespawn`。** 不只 `ChildOf`。

- `ChildOf`（Kernel 內建，`Despawn`，`engine/ecs/kernel/include/engine/kernel/Relationship.hpp:197`）與作者宣告 `Despawn` 的關係：來源跟著消失。
- 作者的 `Detach` 關係（例 `ItemIn`）：關係不成立、來源留下、不留紀錄（Q2）。

**「要不要連帶」是作者的選擇，而且已經有入口**：DI-KS 34 的 `OnTargetDespawn`。本卡不加第二個開關（例如「同一窗不連帶」）：Bevy、flecs 都只有一個（第 4 節），兩個開關會讓同一種關係在「上一步掛好」和「這一步才掛」時行為不同——#498 宣告第 5.5 節說的「兩條規則」。

### 3.2 只限同一次套用，還是一般的連帶刪除

**判準：目標在這次套用裡存在過、套用結束時不活著。** 存在過是指下面任一種：

1. 套用前活著，在第 2 步被刪（自己的 Despawn，或被別的實體的 `Despawn` 關係連帶）。
2. 這次套用的走法裡有一筆 Spawn 建立了它的身分，之後被 Despawn（#498 的幽靈）。
3. 它自己是本卡處理的跟隨者（連鎖）。

套用前就不活著、這次也沒建立身分的目標（過期的 id、寫錯的 id、生成被拒的 id）：照舊 `TargetNotAlive`（DI-KS 31）。

所以：
- **對「目標被刪時已經掛著的來源」**：本卡不改，照 DI-KS 32 第 2 步（含 Q3 第 1 點：本階段有拿掉或換目標紀錄的來源由那筆紀錄決定）。
- **對「本次套用才掛上的來源」**：本卡新增，套用同一條 DI-KS 32。
- **不看記錄先後**（Q1 推薦 C）：同一次套用裡「先刪目標、再掛來源」和「先掛、再刪」結果一樣。理由：
  - P2：KR Q3 已經定了同一階段的關係紀錄「不論誰先記」。
  - spec F-13 的原則：沒寫先後、不衝突的兩個 System，結果不看登記順序（#498 `World.cpp:939`～`:941` 的註解）。Despawn 沒有衝突邊（LIM-10），若照記錄先後判斷，「發裝備」和「死亡」兩個 System 沒寫先後時，武器留不留會看登記順序——等於把 LIM-10 擴大到跨實體。
  - 淨結果的讀法：一次套用的淨結果裡「W 指向 P」而且「P 被刪」，就套用 P 被刪時的規則。
- **替換不算死**：同一次套用裡先刪 P、再用同一個 id 生成新的 P（#498「先刪再生＝替換」），結束時 P 活著，本次掛到 P 的關係落在新的 P（P7；和今天、#498 相同）。Bevy 有世代，會把舊身分的子一起刪；GYO 沒有世代，不做區分。

### 3.3 拒絕紀錄怎麼處理

| 情形 | 今天／#498 | 本卡之後 |
|---|---|---|
| `Despawn` 關係，目標這次存在過、結束時不在，來源是本次生成的 | 來源留下、`TargetNotAlive` 一筆 | 來源是幽靈：不生成、不跑 hook、不取 stamp、不留任何紀錄（#498 E5，同一個理由：沒有人看過它） |
| 同上，來源套用前就活著（換到這個目標） | 來源留下、舊關係 OnRemove 後拿掉、`TargetNotAlive` 一筆 | 來源照 DI-KS 32 被 despawn（全部 OnRemove → 銷毀，連帶它自己的來源）；不留紀錄 |
| `Detach` 關係，同樣的目標 | 新格：不寫、不跑 hook、`TargetNotAlive` 一筆；覆寫：OnRemove、拿掉、`TargetNotAlive` 一筆 | 同左，**但不留紀錄**（Q2＝A） |
| 目標這次沒存在過（過期、寫錯、生成被拒） | `TargetNotAlive` | 不變 |
| 指向自己、`Displaced` | 各自的紀錄 | 不變（跟隨者已不存在，不參與 5b 的取代） |

跟隨不是錯誤，是宣告的動作，所以不留紀錄；這和目標被刪時已掛著的子被連帶刪除不留紀錄一致（DI-KS 32 本來就不留）。`TargetNotAlive` 的意思收窄成「指向這次套用裡沒存在過的實體」，作者寫錯 id 的訊號保留。

本卡不加新的診斷種類或計數：Bevy 的連帶刪除不記錄（`relationship/mod.rs:332`～`:337`），flecs 只在命令統計裡加 `discard_count`（`src/commands.c:1413`）。要觀察的話 `Remove`／despawn 的 observer 已經看得到舊實體來源被刪。

### 3.4 套用的路

| 路 | 本卡 |
|---|---|
| 同步點的每個階段、hook 佇列的第 0 步、清空輪的每一輪 | 做（都走 `World::ApplySync` 的同一段，`Relationships::Mode::Change`） |
| `ExclusiveWorld` 的當場改 | 變更本身只有一筆紀錄（`Executor.cpp:646`～`:650`），一次套用裡不會「掛上又刪目標」；它觸發的 hook 輪走上一列。程式不必分支，行為上沒有差（未確認，測試釘住） |
| `Restore` | 不做（P5：`Restore` 給的是整個活著的集合，不展開） |
| Host 的 `World::Insert`／`Despawn` | 不變（一次放一格，沒有「這次套用」） |

---

## 4. 別家對照

### 4.1 Bevy（主參考）

- `ChildOf`／`Children` 是 `linked_spawn`（`bevy/crates/bevy_ecs/src/hierarchy.rs:148`）。`RelationshipTarget::LINKED_SPAWN`（`relationship/mod.rs:270`～`:278`）為 true 時，目標的 `on_despawn` 對每個來源發 `try_despawn`（`:332`～`:337`）。
- 掛上：來源的 `on_insert`（`:150`～`:215`）把自己加進目標的集合；目標不存在時 `warn!` 並 `remove::<Self>()`，來源留下（`:206`～`:214`）。
- commands 照下指令的順序套用（`world/command_queue.rs:181`～`:190`）。所以同一批 commands 裡：
  - **先掛、再刪目標**：`parent_child_relationship_with_custom_relationship` 的「Rel on Child / Despawn Parent」段（`relationship/mod.rs:1006`～`:1015`）：`spawn_empty` 父、`spawn((ChildOf(parent), …))` 子、`despawn` 父、`flush` → 父子都不在。**這就是 N4 的情形，Bevy 的結果＝本卡的結果。**
  - **先刪目標、再掛**：子的 `on_insert` 找不到目標 → 警告、拿掉關係、子留下。
- 文件寫的「要避開連帶就先拆、再刪」（`relationship/mod.rs:276`）。

### 4.2 flecs

- `ChildOf` 的目標被刪時預設刪來源：`ecs_add_pair(world, EcsChildOf, EcsOnDeleteTarget, EcsDelete)`（`flecs/src/bootstrap.c:808`）。目標被刪時標記來源（`src/on_delete.c:51` 的 `flecs_target_mark_for_delete` 起）。
- 延後的命令合併時，加一個 `(R, tgt)` 而 tgt 已不有效：照 R 的 `OnDeleteTarget` 決定——`Delete` 就刪掉來源實體、`Panic` 報錯、其他（`Remove`）只丟掉這個 id、實體留下（`src/commands.c:893`～`:940` 的 `flecs_remove_invalid`；呼叫端 `:1405`～`:1416`，回傳 false 時 `ecs_delete(world, e)`）。非碎片化的 `EcsParent` 同一套（`:944`～`:954`、`:1024`～`:1028`、`:1385`～`:1391`）。
- 所以 flecs 在同一批命令裡**不看先後**：先掛再刪，目標刪除時連帶；先刪再掛，合併時發現目標無效、照策略刪來源。兩種結果相同。
- 另外 flecs 對「早就被刪的目標」也照策略刪來源（`flecs_entities_is_valid` 看世代）。

### 4.3 本卡的取捨

| 情形 | Bevy | flecs | GYO 本卡 |
|---|---|---|---|
| 同一次套用，先掛、再刪目標 | 來源一起刪 | 一起刪 | 一起刪（＝兩家） |
| 同一次套用，先刪目標、再掛 | 來源留下、警告 | 一起刪 | **一起刪（＝flecs，偏離 Bevy）** |
| 目標早就不在 | 來源留下、警告 | 一起刪 | 來源留下、`TargetNotAlive`（＝Bevy） |
| `Detach` 類，同一次套用 | 先掛再刪：拆開（`on_discard`）；先刪再掛：警告 | `Remove`：丟掉 id、不記 | 拆開、不記（Q2） |

- **偏離 Bevy 的一點**（第二列）。衝突點：GYO 的同步點分階段（despawn 在 spawn、insert 之前，DI-KS 9），本來就沒有 Bevy 的指令先後；KR Q3 已經在同一階段選了「不論誰先記」。要照 Bevy 得把跨實體的記錄位置帶進第 2 步，並把 LIM-10 擴大到跨實體（第 3.2 節）。膠水：0——從 Bevy 搬來的程式若依賴「先刪再掛會留下孤兒」，那是依賴警告路徑，不是正路；正路是先拆、或刪除後隔一個同步點再掛。
- **不跟 flecs 的一點**（第三列）：GYO 沒有世代（P7），過期 id 和寫錯的 id 分不開；連帶刪除會讓寫錯 id 的實體默默消失，失去 DI-KS 31 的訊號。Bevy 也不刪。
- 偏離只在「先刪再掛」這一格；其餘和 Bevy 同。

---

## 5. 做法

### 5.1 位置

全部在 `World::ApplySync` 的套用函式裡（#498 分支 `World.cpp:1080` 起的 `phase` lambda），加上 `NetOf`（`:907`～`:1056`）。不改公開介面、不改 `Executor` 的入口（第 5.5 節的旗標整理除外）。

### 5.2 步驟

第 2 步與 #498 的淨結果之後、第 3 步之前，加一段「跟隨」：

1. **死在這次的集合 D**：第 2 步銷毀的實體（`aliveBefore` 裡、第 2 步後不活著的），加上 `NetOf` 的幽靈（走法裡建立過身分、最後是 Nobody）。`NetOf` 多輸出幽靈的 id；它仍是純函式。
2. **本次掛上的來源**：每一種關係，從淨結果取出本次寫下的來源格——留下的 spawn 的 bundle 裡、沒被 `taken` 的來源元件；`net.inserts` 裡的來源元件。各取它的目標 T。
3. **跟隨者**：T 在 D 裡、套用結束時不活著（第 2 步後不活著，且不在 `net.spawns`）：
   - 關係是 `Despawn`：來源 C 是跟隨者。C 是本次生成的 → 新跟隨者；C 套用前就活著 → 舊跟隨者。
   - 關係是 `Detach`：記下 (C, 那一種關係)，第 5、5b 步遇到時不留紀錄（第 5.4 節）。
4. **有跟隨者時**：
   - 舊跟隨者當成第 2 步的根再跑一次第 2 步（「第 2b 步」，同一段程式，抽成函式；roots 依 EntityId 升冪；它們自己的 `Despawn` 來源照 Q4 深度優先連帶、Q3 的 `rewired` 照舊適用）。它們併入 `despawns`（#498 E1 的視角用到）。
   - 新跟隨者與舊跟隨者都標成「這次套用最後不存在」：`NetOf` 走完一個實體後，若它在這個集合裡，當成最後一筆是 Despawn（E2）——它在這次的紀錄全部作廢，不算 `DroppedMissingEntity`。
   - 重跑 `NetOf`（第 2b 步改了活著的集合與 E1 的視角），回到第 1 步，直到沒有新的跟隨者。D 只增不減，所以會結束。
5. 沒有跟隨者時多出來的成本只有第 1～3 步的一次掃描；`NetOf` 只跑一次（和 #498 相同）。

### 5.3 通知先後

- 新跟隨者：沒有通知（幽靈）。
- 舊跟隨者：在第 2 步全部的根處理完之後，依輪、每輪依 EntityId 升冪，各自照 DI-KS 32（全部 OnRemove → 銷毀 → 連帶）。仍在 despawn 階段，DI-KS 9 的階段順序不變。
- 和「上一步就掛好」的差別：那時 C 在 T 的目標側裡，會排在 T 的子樹位置（Q4）；本卡的舊跟隨者排在第 2 步之後。決定性不變（只看 EntityId 與資料）。改成插進 T 的子樹得先在第 2 步之前算出跟隨者，要複製一份走法（膠水），不划算；寫進 DI-KS 32。

### 5.4 第 5、5b 步

- `Despawn` 關係的跟隨者已不在淨結果裡，第 5、5b 步不會碰到它們。
- `Detach` 關係：第 5 步（`World.cpp:1338`～`:1351`）與 5b（`:1386`～`:1391`）遇到「不成立」時，若 (來源, 種類) 在第 5.2 節第 3 步記下的集合裡，照現行處理格（新格不寫不跑 hook；覆寫的 OnRemove、拿掉、拆開），只是不呼叫 `rejectRelationship`。
- 其餘「不成立」照舊留 `TargetNotAlive`／`SelfReference`／`Displaced`。

### 5.5 旗標整理（〈後續小事〉第 272 列，本卡做）

`Detail::Derive`（`engine/ecs/kernel/include/engine/kernel/detail/Context.hpp:70`～`:74`）和 `Detail::Relationships::Mode`（`:76`～`:86`）說的是同一件事：一次套用是「變更」還是「放回」。三個用處（`World.cpp:1131`～`:1133` 的 `path`、`:1174` 的 `expandLinked`、`:1447` 的初始值）加上本卡的跟隨，會變成四處分別讀兩個旗標。

做法：合成一個（暫名 `Detail::Application { enum Kind { Change, Restore }; std::vector<ComponentId> givenTargets; }`；名字照同組 API 實作時定），`Executor.cpp:649`、`:678`～`:681` 兩個呼叫點跟著改。**純重構，獨立一個 commit 放在行為變更之前**，測試不改；find 落在這幾行的突變照字串更新。

### 5.6 不改的

- 第 2 步對「目標被刪時已經掛著的來源」的展開、Q3、`rewired`（`World.cpp:1156`～`:1273`）的規則不改；只把它抽成可以再跑一次的函式。
- 5b 的附掛、`One` 的取代、初始值、OnAdd、resource、Trigger。
- `RejectedRelationship` 的欄位、`RelationshipRejectReason` 的值。
- `Restore`、Host 路。
- 網路的關係同步（`engine/modules/net/src/Replication.cpp:33` 只送動作名）：伺服器的淨結果裡跟隨者已經不在，Client 收到的就是結果。未確認 Client 端套用時有沒有自己再展開；實作時讀一次，若 Client 走 `Restore` 就不受影響。

---

## 6. 要改的條文與判定

### 6.1 條文（`docs/architecture/target/kernel.zh-Hant.md`）

- **DI-KS 31**：`TargetNotAlive` 收窄成「目標在這次套用裡沒有存在過」；加一句「存在過、結束時不在的，照 DI-KS 32 處理，不是不成立」。
- **DI-KS 32**：加一段「本次套用掛上的來源」：判準（第 3.2 節）、`Despawn` 的跟隨（新的是幽靈、舊的照本條 despawn、連鎖到沒有新的）、`Detach` 的不成立不留紀錄、不看記錄先後、通知先後（第 5.3 節）、`Restore` 不做；守衛與突變名單補本卡的。
- **DI-KS 34**：`Detach` 的說明補「本次套用才掛上的也一樣」。
- **DI-KS 9**：despawn 階段補「含本次掛上、目標也在這次被刪的來源（DI-KS 32）」。
- 說明頁 `docs/architecture/target/v2/system-contract-page.zh-Hant.md`：#498 改寫的第 5 點裡「生成又刪除的子實體的關係會被拒（第 5.5 節 N4）」改成本卡的語意。
- KR 宣告、#498 宣告是當時的紀錄，不改；dev_log 寫清楚 KR Q3 第 2 點與 #498 N4 由本卡取代。

### 6.2 改判定的測試

| 測試 | 今天的判定 | 本卡之後 |
|---|---|---|
| `[kr-despawn-and-attach]`（`tests/common/kernel/RelationshipTests.cpp:654`） | 同一階段刪 P、生成帶 `ChildOf{P}` 的 C → C 活著、沒有父、一筆紀錄 | C 不存在、零筆紀錄 |
| #498 的 E-12（`NetResultTests.cpp`，#498 分支） | 關係目標是幽靈 → C 留下、`RejectedRelationship` 一筆 | C 不存在（幽靈）、零筆紀錄、沒有 hook |

不改判定、但要確認仍通過的：`[kr-dead-target]`（`:471`）、`[kr-spawn-dead-target]`（`:504`）、`[kr-reparent-dead]`（`:518`）、`[krg-dead-target]`（`:1638`）——都是指向從沒存在過的 99；`[kr-reparent-then-despawn]`（`:620`）、`[kr-detach-then-despawn]`（`:603`）、`[kr-same-parent-then-despawn]`（`:636`）——Q3 第 1 點與 R-1。實作時跑全部 Kernel 與 Module 測試；**上表以外若還有判定要改，停下回報**（第 10 節）。

### 6.3 改判定的檢證（五點）

1. **原本守的性質**：同一次套用裡掛到「被刪的目標」的來源，結果是「留下、沒有關係、留紀錄」（KR Q3 第 2 點；#498 N4＝A）。
2. **放鬆的面**：
   - 不再斷言 C 活著；`Despawn` 關係下 C 跟著不存在。
   - 這類情形不再斷言有 `TargetNotAlive` 紀錄。
3. **收緊的面**：
   - 多斷言 C 不存在、沒有 OnAdd／OnRemove（新跟隨者是幽靈）。
   - 多斷言兩種記錄先後、兩種登記順序結果相同（新案）。
   - 舊跟隨者多斷言 OnRemove 照跑、順序照第 5.3 節。
4. **放鬆的性質由誰繼續守**：
   - 「錯的目標要留紀錄」：仍由 `[kr-dead-target]`、`[kr-spawn-dead-target]`、`[krg-dead-target]` 守（目標從沒存在過）。新案 `[ktf-stale-target]` 補「目標在上一次套用被刪、這次才掛」→ 照舊留紀錄。
   - 「明寫的拆開優先於連帶」（Q3 第 1 點）：仍由 `[kr-detach-then-despawn]`、`[kr-reparent-then-despawn]`、`[krg-detach-q3]` 守。
5. **根據與證據的位置**：Bevy `relationship/mod.rs:1006`～`:1015`；flecs `src/commands.c:893`～`:940`、`:1405`～`:1416`；本宣告第 3、4 節；使用者核准（HANDOFF，核准後補代號）；測試輸出放 `build/evidence/v8-arch-gyo2-kernel-follow-target/`。

---

## 7. 測試（新案，前綴 `[ktf-…]`，放 `tests/common/kernel/RelationshipTests.cpp`）

| 代號 | 情形 | 斷言 |
|---|---|---|
| ktf-ghost-parent | 同一個 System：生成 Y、生成 C（`ChildOf(Y)`）、刪 Y | Y、C 都不存在；零筆紀錄；C 的 OnAdd hook 沒跑 |
| ktf-old-parent-both-orders | 舊 P；同一個 System 分別「刪 P、生成 W」與「生成 W、刪 P」 | 兩種都 W 不存在、零筆紀錄 |
| ktf-unordered-systems | 舊 P；兩個沒寫先後、不衝突的 System 各做一件，兩種登記順序 | 結果相同（W 不存在） |
| ktf-old-follower | 舊 C（`ChildOf(X)`）、同一步 `Insert(C, ChildOf(P))`、刪 P | C 被刪；C 的全部 OnRemove 跑過；C 原本的子跟著連帶；X 的 `Children` 少了 C |
| ktf-chain | 新 G（`ChildOf(C)`）、新 C（`ChildOf(Y)`）、Y 是幽靈 | 三個都不存在 |
| ktf-old-follower-chain | 舊 D 換到新 C 底下，C 跟著幽靈 Y | D 被刪（第 2b 步的第二輪） |
| ktf-notice-order | 第 2 步的根與舊跟隨者的通知先後 | 照第 5.3 節 |
| ktf-replacement | 刪 P、`SpawnWithId(P)`、生成 W（`ChildOf(P)`） | W 掛在新的 P（不變） |
| ktf-stale-target | P 在上一次套用被刪，這一次生成 W（`ChildOf(P)`） | W 留下、`TargetNotAlive` 一筆（不變） |
| ktf-detach-ghost | 容器 Y 是幽靈，物品新生成帶 `ItemIn(Y)`；舊物品換到 Y | 新物品留下、沒有 `ItemIn`、沒有 hook；舊物品 OnRemove、拿掉；零筆紀錄 |
| ktf-author-despawn | 作者宣告 `Despawn` 的關係，同 ktf-ghost-parent | 同 |
| ktf-hook-round | 第 0 步／清空輪裡同樣的情形 | 同 ktf-ghost-parent |
| ktf-restore | `Restore` 放回一個指向本次也被刪的目標的來源 | 不跟隨，照 DI-KS 32 的 `Restore` 規則（不變） |
| ktf-summary | ktf-old-parent 的結果與「W 上一步就掛好、這一步刪 P」的 `World::Summary` 比較 | 兩者 W 都不在；P 的部分相同 |

外加第 6.2 節的兩個改判定。案名照既有格式寫英文。

---

## 8. 突變（D184，範圍 A）

- **新增**（前綴 `ktf-`，約 9 個）：
  - 不算跟隨（新來源留下）。
  - 只看幽靈、不看第 2 步銷毀的目標。
  - 過期目標也跟隨（flecs 的行為）。
  - 只跑一輪（連鎖的第二層留下）。
  - 舊跟隨者不跑 OnRemove。
  - 新跟隨者跑 OnAdd。
  - `Detach` 照舊留紀錄。
  - 第 2b 步不併入 `despawns`（E1 視角錯）。
  - `Restore` 也跟隨。
- **既有**：find 落在改動範圍（第 2 步抽函式、`NetOf`、第 5、5b 步的不成立分支、`Context.hpp` 與 `Executor.cpp` 的旗標）的，實作後照實際落點重數，逐一對照：字串仍在且語意相同 → 留；字串變了 → 改 find，`expect` 仍命中原案；守的那一行不存在 → 退役並寫理由（清單放證據資料夾）。#498 宣告數過第 2 步 35 個、第 4 步 55 個，抽函式若改了縮排或變數名，第 2 步這 35 個要逐一看。
- **完整重跑**：PR 線合併前，在 Linux 主機背景跑一次，只經 `docker --context gyo-linux`。
- `mutations.json` 與 #499 同步差分卡共用：跟上 gyo2 時用 merge，衝突逐條手解。

---

## 9. 〈後續小事〉逐列判斷

行號指 `rebuild-batch-plan.zh-Hant.md`（`ce40457c0`）。

| 列 | 內容 | 判斷 | 理由 |
|---|---|---|---|
| 161 | 本卡 | 做 | — |
| 162 (1) | 新加請求格同時拿掉目標格，初始值補回目標格 | 不做 | 觸發是「下一次動請求格／初始值的批」；本卡不碰第 5a 步與請求格 |
| 162 (2) | 先 Insert、後 Spawn 同一個新 id 被丟棄並計數 | 不做 | 觸發是「有產品寫出這種順序」，沒有；本卡新增的「最後不存在」只用在跟隨者，不改 E3、E4 |
| 174 | 同步點的套用順序 | 不做（本卡不動套用順序） | #498 把同一實體的紀錄改成淨結果之後，這一列剩下和 Bevy 的差別：hook 次數（Q2＝A，使用者定的）、LIM-10（限制）、162 列兩件、以及 N4（本卡）。**建議本卡合併後主會話把 174 列結案**，剩的各有歸屬 |
| 187 | stage 內沒有同步點 | 不做 | 觸發是「第二個 Module 需要同 stage 內看見延遲指令」；本卡在一次套用內處理，不需要 stage 內的同步點，不是那個觸發 |
| 234 | Kernel 通用 Relationship | 不做 | 已由 #387 宣告、DI-KS 29～34 完成（2026-11-29）；本卡是在它上面補 DI-KS 32 的一角。那列後面的 net 批、I1、換槍等不受影響 |
| 271 | `RejectedSpawn` 當場回傳值含 hook 輪 | 不做 | #498 已做（K1，`Executor.cpp:807`～`:817`；#498 宣告寫的「第 266 列」就是這一列）。**請主會話在 #498 合併時劃掉** |
| 272 | `Detail::Relationships` 與 `Derive` 旗標重疊 | **做**（第 5.5 節） | 觸發是「下一次動 Kernel 的批」，本卡就是；而且本卡要在同一個分界上再加一處判斷。獨立 commit、純重構 |
| 178（補） | #481 完整重跑的 5 條 wrong_failure | 不做 | #498 已做（K3） |
| 179 (1)（補） | 三種 Kernel 診斷紀錄重複「從哪裡發出」的欄位 | 不做 | 觸發是「下次動 Kernel 診斷」；本卡只減少一種情形的 `RejectedRelationship`，不改紀錄的形 |

另外搜過〈後續小事〉裡含「Kernel」「關係」「連帶」的列，沒有其他等本卡的。

---

## 10. 範圍、不碰、估時、停止條件

**範圍**：
- `engine/ecs/kernel/src/World.cpp`（套用函式、`NetOf`）。
- `engine/ecs/kernel/include/engine/kernel/detail/Context.hpp`、`engine/ecs/kernel/src/Executor.cpp`（只有旗標整理）。
- `tests/common/kernel/RelationshipTests.cpp`、`NetResultTests.cpp`（#498 加的）。
- `docs/architecture/plans/kernel/scripts/mutations.json`。
- `docs/architecture/target/kernel.zh-Hant.md`、`docs/architecture/target/v2/system-contract-page.zh-Hant.md`、本宣告、dev_log、合併前核准頁。

**不碰**：
- 公開標頭（`Relationship.hpp`、`WorldExecutor.hpp` 的介面、`RejectedRelationship`）。
- 第 2 步對既有關係的展開規則、Q3、Q4。
- 5b 的附掛與 `One` 取代、初始值、hook、resource、Trigger。
- `Restore`、Host 路、網路 Module、遊戲與其他 Module 的程式。

**估時**（實作從 #498 合併、主會話通知後起算）：

| 步 | 內容 | 時數 |
|---|---|---|
| S0 | 旗標整理（純重構）＋建置、Kernel 測試 | 2 |
| S1 | 第 2 步抽函式、`NetOf` 幽靈輸出與「最後不存在」、跟隨迴圈、第 5、5b 步的不留紀錄 | 8 |
| S2 | 新案 14 個、改判定 2 個（含五點） | 6 |
| S3 | 突變：重數、新增約 9 個、範圍 A 本機、完整重跑 Linux | 5 |
| S4 | 條文、說明頁、dev_log | 3 |
| S5 | 設計審查、純淨 Code Review、修正、L1 三平台 | 4 |
| | **合計** | **28 h（24～34）** |

**停止條件**（停下回報主會話，不硬做）：
1. 時間：超過 42 h（1.5 倍），或單一問題超過 2 小時。
2. 第 6.2 節以外還有既有測試要改判定。
3. 要改第 2 步對既有關係的展開規則、Q3、Q4，或通知先後做不到第 5.3 節。
4. 跟隨迴圈需要在第 2 步之前預先算出（等於重寫第 2 步）。
5. 遊戲或 Module 的測試因本卡失敗（代表有產品依賴「先刪再掛會留下孤兒」）。
6. 網路 Module 的 Client 端套用會自己展開連帶，和伺服器的結果不同。

---

## 11. 要使用者定的事

| # | 問題 | 選項 | 推薦 |
|---|---|---|---|
| Q1 | 「跟著消失」看不看記錄先後（第 3.2、4.3 節）；任一選項都改 KR Q3 第 2 點 | **A** 照 Bevy：先掛再刪才跟隨，先刪再掛照舊留下＋紀錄（要帶跨實體的記錄位置；沒寫先後的 System 會看登記順序，LIM-10 擴大；+約 6 h）／**B** 照 flecs：`Despawn` 關係只要目標不活著就刪來源，連早就不在的也算（失去寫錯 id 的訊號）／**C** 只限這次套用存在過的目標、不看先後（同一次套用＝flecs、過期目標＝Bevy） | **C** |
| Q2 | `Detach` 關係在同樣的情形還留不留 `TargetNotAlive`（第 3.3 節） | **A** 不留（拆開是宣告的動作，和既有關係被拆開一致）／**B** 照舊留 | **A** |

本卡自己判、不問的：通知先後（第 5.3 節，決定性不變）；不加新的診斷種類（第 3.3 節）；272 列一起做（第 5.5 節）。

---

## 12. 模型與檔位

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者（本卡） | Opus／high | 開卡 brief；上段不用小模型 |
| 宣告的敵對式檢查 | Opus／high，general-purpose，唯讀；只給本宣告與開卡的原始要求 | 上段的計畫；脈絡分離（不給我的推理） |
| 改判定的檢證（驗證者） | Opus／high（＝實作者） | navigator：沒指定時跟實作者 |
| 設計審查（批次表〈每批的設計審查〉） | Opus／high，唯讀 | 開卡 brief |
| 純淨 Code Review | Fable／high，`.claude/agents/pure-code-reviewer.md`，prompt 只寫範圍 | 機制級（開卡 brief） |

---

## 13. 先後

1. 本宣告 → 主會話 → 使用者動工前核准。
2. 等 #498 合併、主會話通知。之後 `git fetch` ＋ `git merge origin/gyo2`（不 rebase）。
3. S0（獨立 commit）→ S1～S4（同一個 commit 或分幾個，dev_log 同一個變更）→ S5 → 合併前核准頁。
4. #499 同步差分卡共用 `mutations.json`：誰先合，後合的 merge 後重跑受影響的突變。
