# 事前宣告：Kernel 子實體跟著關係目標消失（`v8-arch-gyo2-kernel-follow-target`）

**修訂 1**（2026-12-12；修訂 0 `1f84e4c4c` 的敵對式檢查的處理在第 14 節；主會話補充的「待開卡清單」在第 13 節）。Owner：「任務卡」Kernel 子實體跟著關係目標消失（GYO2 重建主會話 `local_cb825af5` 開出，回報主會話）。分支 `claude/charming-moser-e88fb9`，draft PR 開向 `gyo2`；宣告與之後的實作同一條功能線、同一張 PR。

**上段**（`agents/navigator.md`）：改 Kernel 同步點的關係與連帶刪除語意，碰 Design Invariants（DI-KS 9、31、32、34）與使用者已核准的決定（KR #295 的 Q3 第 2 點、#498 的 N4）。

**程式依據**：
- `gyo2` 的 `ce40457c0`（本 worktree 修訂 0 時的 HEAD）。
- #498 分支 `claude/gyo2-kernel-net-result-449edd` 的 `43ef230b6`（還沒合併）。本卡的實作建在 #498 之上；**本文 `World.cpp`、`Executor.cpp`、`NetResultTests.cpp` 的行號一律指 #498 分支的這個版本**。其他檔案的行號指 `ce40457c0`。

**依據**：
- #498 宣告（`kernel-net-result-declaration.zh-Hant.md`，修訂 1 `b2fdeb601`）第 5.5 節 N4、第 9.1 節、第 12 節。
- HANDOFF `v8-arch-gyo2-1212-approve-498-start`（N4：#498 照 5b 讓子實體留下＋拒絕紀錄，「跟著消失」另開卡）、`v8-arch-gyo2-1212-open-four-followup-cards`（開本卡）、`v8-arch-gyo2-1212-followup-triggers`（待開卡清單）。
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
  - 本卡之後：W 跟著 P 消失。只要兩筆在**同一次套用**裡（同一個同步點的窗口；同步點開頭套用 hook 佇列的第 0 步是另一次套用，第 3.2 節），不論兩個 System 誰先記。最後的狀態和「W 在上一步就掛好、這一步 P 被刪」相同。
- **載具被刪、角色被連帶，同一步角色拿到武器**：V 明寫 despawn，P 是 `ChildOf(V)` 被連帶刪；同一步生成 W（帶 `ChildOf(P)`）。本卡之後 W 也跟著消失（P 是這次套用刪掉的，第 3.2 節第 1 類）。
- **容器同一步生成又刪除，物品放進去**：`ItemIn` 是 `Detach` 關係（`games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:271`，沒寫動作＝預設 `Detach`）。
  - 今天的 `gyo2`：生成勝出，容器活著，物品在容器裡（#498 宣告第 5.2 節的四種情形表）。
  - #498 之後：容器是幽靈；物品留下、沒有 `ItemIn`，留一筆 `TargetNotAlive`。
  - 本卡之後（Q2＝A）：物品留下、沒有 `ItemIn`，**不留紀錄**——容器在這次套用裡存在過、然後被刪，物品被「拆開」是宣告的動作，不是錯誤。
- **指向一個早就不在的實體**（不變）：`ChildOf(99)`，99 不存在、這次套用也沒有生成它。照舊被拒、留 `TargetNotAlive`，C 留下。這是作者寫錯 id 的訊號，不能因為關係是 `Despawn` 就把 C 刪掉。

### 1.2 用機制的詞

同步點的一次套用裡，對每個（來源實體, 關係種類），取**淨結果留下的那一筆**來源格（有 insert 留下就用它，否則用留下的 spawn 的 bundle 帶的）。若它指向的目標**在這次套用裡存在過、套用結束時不活著**，就照那一種關係宣告的 `OnTargetDespawn` 處理來源——和目標被刪時已經掛著的來源同一條規則（DI-KS 32、34）：

- `Despawn`：來源跟著不存在。本次新生成的來源是幽靈（#498 E5 的規則）；套用前就活著的來源照 DI-KS 32 的 despawn 處理（全部 OnRemove → 銷毀，它自己的 `Despawn` 關係的來源也連帶）。被刪的來源再當成目標，重複到沒有新的為止。
- `Detach`：來源留下，那一筆關係不成立；本次新增的格不寫、不跑 hook，覆寫的格照今天拿掉（OnRemove 照跑）。不留 `RejectedRelationship`。

同一次套用裡不看記錄先後（第 3.2 節）。目標在這次套用裡從來沒存在過的，照舊是 DI-KS 31 的 `TargetNotAlive`。`Restore` 不做（第 3.4 節）。

---

## 2. 前提表

| # | 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|---|
| P1 | 同步點照淨結果套用，單位是一次套用（N7）；幽靈不跑 hook、不留紀錄（Q2＝A、E5） | 使用者 2026-12-11、12-12（#498） | 新來源跟著消失時當成幽靈（第 3.3 節）；第 0 步與窗口是兩次套用（第 3.2 節） |
| P2 | 同一階段裡明寫的關係紀錄優先於連帶，「不論誰先記」（KR Q3 第 1 點） | 使用者 2026-11-23 | 本卡也不看記錄先後（第 3.2 節，Q1＝C） |
| P3 | 同一階段刪父又掛子：子活著、沒有父、留紀錄（KR Q3 第 2 點） | 使用者 2026-11-23 | **Q1 的 A、B、C 都改這一點，只有 D 不改**（第 11 節），交使用者 |
| P4 | 每一種關係在型別上宣告 `OnTargetDespawn`（`Detach` 預設、`Despawn`），Kernel 只照宣告處理（DI-KS 34、Q6） | 使用者 2026-11-29 | 「要不要連帶」已經是作者選的策略，本卡不加新開關（第 3.1 節） |
| P5 | `Restore` 不展開連帶（DI-KS 32） | 使用者 2026-11-29 | `Restore` 不做本卡的處理（第 3.4 節） |
| P6 | 連帶刪除依深度優先前序、明寫的 despawn 之間依 EntityId（Q4、P8） | 使用者 2026-11-23 | 舊跟隨者的通知先後（第 5.3 節，Q3） |
| P7 | `EntityId` 沒有世代位元（`engine/ecs/entity_store/include/engine/entity_store/EntityId.hpp:9`） | 既有設計 | 「先刪再生＝替換」時，指向那個 id 的關係落在新身分（第 3.2 節最後一點） |
| P8 | 被別的實體的關係連帶刪除、自己沒有 Despawn 紀錄的實體，在走法裡起點是「不存在」（#498 E1 的例外） | 使用者 2026-12-12（#498 核准） | 舊跟隨者照同一個例外（第 3.3 節） |
| P9 | 誤用不加守衛；守衛只守寫明的契約 | 使用者 2026-11-21 | 不為「指向錯的 id」加檢查，只保留既有的紀錄 |

---

## 3. 語意（完成標準的三點）

### 3.1 哪些關係

**所有關係，依各自宣告的 `OnTargetDespawn`。** 不只 `ChildOf`。

- `ChildOf`（Kernel 內建，`Despawn`，`engine/ecs/kernel/include/engine/kernel/Relationship.hpp:197`）與作者宣告 `Despawn` 的關係：來源跟著消失。
- 作者的 `Detach` 關係（例 `ItemIn`）：關係不成立、來源留下、不留紀錄（Q2）。

**「要不要連帶」是作者的選擇，而且已經有入口**：DI-KS 34 的 `OnTargetDespawn`。本卡不加第二個開關（例如「同一窗不連帶」）：Bevy、flecs 都只有一個（第 4 節），兩個開關會讓同一種關係在「上一步掛好」和「這一步才掛」時行為不同——#498 宣告第 5.5 節說的「兩條規則」。

### 3.2 只限同一次套用，還是一般的連帶刪除

**判準：目標在這次套用裡存在過、套用結束時不活著。** 存在過是指下面任一種：

1. **這次套用銷毀了它**：在第 2 步或第 2b 步被銷毀的每一個實體——它自己的 Despawn、被別的實體的 `Despawn` 關係連帶、它是舊跟隨者、或它被舊跟隨者連帶。以「真的被銷毀」為準，不以「有沒有自己的紀錄」為準。
2. **它是這次套用的幽靈**：走法裡有一筆 Spawn 建立了它的身分，之後被 Despawn（#498 E5）。
3. **它是新跟隨者**：本卡讓它成為幽靈的（連鎖）。

套用前就不活著、這次也沒建立身分的目標（過期的 id、寫錯的 id、生成被拒的 id）：照舊 `TargetNotAlive`（DI-KS 31）。

所以：
- **對「目標被刪時已經掛著的來源」**：本卡不改，照 DI-KS 32 第 2 步（含 Q3 第 1 點：本階段有拿掉或換目標紀錄的來源由那筆紀錄決定；R-1：再插入同一個目標照常連帶）。
- **對「本次套用才掛上的來源」**：本卡新增，套用同一條 DI-KS 32。
- **同一次套用裡不看記錄先後**（Q1 推薦 C）：「先刪目標、再掛來源」和「先掛、再刪」結果一樣。理由：
  - P2：KR Q3 已經定了同一階段的關係紀錄「不論誰先記」。
  - spec F-13 的原則：沒寫先後、不衝突的兩個 System，結果不看登記順序（#498 `World.cpp:939`～`:941` 的註解）。Despawn 沒有衝突邊（LIM-10），若照記錄先後判斷，「發裝備」和「死亡」兩個 System 沒寫先後時，武器留不留會看登記順序——等於把 LIM-10 擴大到跨實體。
  - 淨結果的讀法：一次套用的淨結果裡「W 指向 P」而且「P 被刪」，就套用 P 被刪時的規則。
- **「同一次套用」的界線**：一個同步點有兩次以上的套用——開頭的第 0 步套用上一個窗口的 hook 紀錄，然後套用這個窗口的紀錄；清空輪每一輪各一次（DI-KS 9、#498 N7）。死亡由 hook 或 observer 記下 Despawn（落在下一次套用）、發裝備由 System 在這個窗口掛上，兩者不在同一次套用：掛上那一次目標還活著，關係成立；下一次刪目標時照 DI-KS 32 第 2 步連帶。結果仍是跟著消失，只是跨兩次套用、走既有的路。
- **替換不算死**：同一次套用裡先刪 P、再用同一個 id 生成新的 P（#498「先刪再生＝替換」），結束時 P 活著，本次掛到 P 的關係落在新的 P（P7；和今天、#498 相同）。Bevy 有世代，會把舊身分的子一起刪；GYO 沒有世代，不做區分。

### 3.3 拒絕紀錄怎麼處理

| 情形 | 今天／#498 | 本卡之後 |
|---|---|---|
| `Despawn` 關係，目標這次存在過、結束時不在，來源是本次生成的 | 來源留下、`TargetNotAlive` 一筆 | 來源是幽靈：不生成、不跑 hook、不取 stamp、不留任何紀錄（#498 E5，同一個理由：沒有人看過它） |
| 同上，來源套用前就活著（換到這個目標） | 來源留下、舊關係 OnRemove 後拿掉、`TargetNotAlive` 一筆 | 來源在第 2b 步照 DI-KS 32 被 despawn（全部 OnRemove → 銷毀，連帶它自己的來源）；不留 `RejectedRelationship`。它在這次套用的紀錄照 P8（#498 E1 的例外）：起點「不存在」，之後的 Insert（包括讓它跟隨的那一筆）算 `DroppedMissingEntity`，同一次的 `SpawnWithId` 照 E-11 接受（替換）。和「上一步就掛好、這一步刪目標」的結果相同 |
| `Detach` 關係，同樣的目標 | 新格：不寫、不跑 hook、`TargetNotAlive` 一筆；覆寫：OnRemove、拿掉、`TargetNotAlive` 一筆 | 同左，**但不留紀錄**（Q2＝A） |
| 目標這次沒存在過（過期、寫錯、生成被拒） | `TargetNotAlive` | 不變 |
| 指向自己、`Displaced` | 各自的紀錄 | 不變（跟隨者已不存在，不參與 5b 的取代） |
| `Restore` 裡指向這次被刪的目標 | `TargetNotAlive`（DI-KS 32 的 `Restore` 規則） | 不變 |

跟隨不是錯誤，是宣告的動作，所以不留紀錄；這和目標被刪時已掛著的子被連帶刪除不留紀錄一致（DI-KS 32 本來就不留）。`TargetNotAlive` 的意思收窄成「指向這次套用裡沒存在過的實體」（`Restore` 除外），作者寫錯 id 的訊號保留。

本卡不加新的診斷種類或計數：Bevy 的連帶刪除不記錄（`relationship/mod.rs:332`～`:337`），flecs 只在命令統計裡加 `discard_count`（`src/commands.c:1413`）。要觀察的話 `Remove`／despawn 的 observer 已經看得到舊跟隨者被刪。

### 3.4 套用的路

| 路 | 本卡 |
|---|---|
| 同步點的每次套用（第 0 步、窗口、清空輪的每一輪） | 做（都走 `World::ApplySync` 的同一段 `phase`，`Relationships::Mode::Change`） |
| `ExclusiveWorld` 的當場改 | 變更本身只有一筆紀錄（`Executor.cpp:646`～`:650`），一次套用裡不會「掛上又刪目標」；它觸發的 hook 輪走上一列。程式不分支；`ktf-immediate` 釘住行為不變 |
| `Restore` | 不做（P5：`Restore` 給的是整個活著的集合，不展開） |
| Host 的 `World::Insert`／`Despawn` | 不變（一次放一格，沒有「這次套用」） |
| 網路 Module 的 Client 端 | 不受影響：寫來源走 `ExclusiveWorld` 當場改，一次一筆，先查目標活著（`engine/modules/net/src/Replication.cpp:1307`～`:1330`）；刪除走 `World::Despawn`（`:1419`）。伺服器的淨結果裡跟隨者已經不在 |

---

## 4. 別家對照

### 4.1 Bevy（主參考）

- `ChildOf`／`Children` 是 `linked_spawn`（`bevy/crates/bevy_ecs/src/hierarchy.rs:148`）。`RelationshipTarget::LINKED_SPAWN`（`relationship/mod.rs:270`～`:278`）為 true 時，目標的 `on_despawn` 對每個來源發 `try_despawn`（`:332`～`:337`）。
- 掛上：來源的 `on_insert`（`:150`～`:215`）把自己加進目標的集合；目標不存在時 `warn!` 並 `remove::<Self>()`，來源留下（`:206`～`:214`）。
- commands 照下指令的順序套用（`world/command_queue.rs:181`～`:190`），而且每個 command 之後立刻 flush 它的 hook 產生的 command（`:127`～`:130`）。所以同一批 commands 裡：
  - **先掛、再刪目標**：子的 `on_insert` 在刪父之前就把子寫進 `Children`。`parent_child_relationship_with_custom_relationship` 的「Rel on Child / Despawn Parent」段（`relationship/mod.rs:1006`～`:1015`）：`spawn_empty` 父、`spawn((ChildOf(parent), …))` 子、`despawn` 父、`flush` → 父子都不在。**這是 N4 的情形；最後的狀態＝本卡。** 差別：Bevy 的子先跑 on_add／on_insert 再被刪，本卡的新跟隨者不跑任何 hook（P1）。
  - **先刪目標、再掛**：子的 `on_insert` 找不到目標 → 警告、拿掉關係、子留下。
- 文件寫的「要避開連帶就先拆、再刪」（`relationship/mod.rs:276`）。

### 4.2 flecs

- `ChildOf` 的目標被刪時預設刪來源：`ecs_add_pair(world, EcsChildOf, EcsOnDeleteTarget, EcsDelete)`（`flecs/src/bootstrap.c:808`）。目標被刪時標記來源（`src/on_delete.c:51` 的 `flecs_target_mark_for_delete` 起）。
- 延後的命令合併時，加一個 `(R, tgt)` 而 tgt 已不有效：照 R 的 `OnDeleteTarget` 決定——`Delete` 就刪掉來源實體、`Panic` 報錯、其他（`Remove`）只丟掉這個 id、實體留下（`src/commands.c:893`～`:940` 的 `flecs_remove_invalid`）。
  - 同一實體的命令批次合併的路：`:1024`～`:1042`（`flecs_remove_invalid` 回傳 false 時 `ecs_delete`）。
  - 非批次的路：`:1405`～`:1416`。
  - 非碎片化的 `EcsParent` 同一套（`:944`～`:954`、`:1385`～`:1391`）。
- 所以 flecs 在同一批命令裡**不看先後**：先掛再刪，目標刪除時連帶；先刪再掛，合併時發現目標無效、照策略刪來源。兩種結果相同。
- 另外 flecs 對「早就被刪的目標」也照策略刪來源（`flecs_entities_is_valid` 看世代）。

### 4.3 本卡的取捨

| 情形 | Bevy | flecs | GYO 本卡 |
|---|---|---|---|
| 同一次套用，先掛、再刪目標（`Despawn` 類） | 來源一起刪 | 一起刪 | 一起刪（＝兩家；hook 次數不同，P1） |
| 同一次套用，先刪目標、再掛（`Despawn` 類） | 來源留下、警告 | 一起刪 | **一起刪（＝flecs，偏離 Bevy 第 1 點）** |
| 目標早就不在 | 來源留下、警告 | 一起刪 | 來源留下、`TargetNotAlive`（＝Bevy） |
| 同一次套用，先掛、再刪目標（`Detach` 類） | 拆開（`on_discard`），無警告 | 拆開 | 拆開、不記（＝兩家） |
| 同一次套用，先刪目標、再掛（`Detach` 類） | 警告、拿掉關係 | 丟掉 id、計 `discard_count` | **拆開、不記（偏離 Bevy 第 2 點，Q2）** |

- **偏離 Bevy 第 1 點**（`Despawn` 類先刪再掛）。衝突點：GYO 的同步點分階段（despawn 在 spawn、insert 之前，DI-KS 9），本來就沒有 Bevy 的指令先後；KR Q3 已經在同一階段選了「不論誰先記」。要照 Bevy 得把跨實體的記錄位置帶進判斷，並把 LIM-10 擴大到跨實體（第 3.2 節）。膠水：0——從 Bevy 搬來的程式若依賴「先刪再掛會留下孤兒」，那是依賴警告路徑，不是正路；正路是先拆、或刪除後隔一個同步點再掛。
- **偏離 Bevy 第 2 點**（`Detach` 類先刪再掛，Q2＝A）。衝突點同上（不看先後）。代價：作者失去「掛的時候容器已經被刪」這個訊號（Bevy 是警告）。膠水：0；要那個訊號的作者可以在掛之前自己查目標活著，或選 Q2＝B。
- **不跟 flecs 的一點**（目標早就不在）：GYO 沒有世代（P7），過期 id 和寫錯的 id 分不開；連帶刪除會讓寫錯 id 的實體默默消失，失去 DI-KS 31 的訊號。Bevy 也不刪。

---

## 5. 做法

### 5.1 位置

全部在 `World::ApplySync` 的 `phase` lambda（#498 分支 `World.cpp:1080` 起），加上 `NetOf`（`:907`～`:1056`）。不改公開 API；私有簽名只在第 5.5 節的旗標整理動。

### 5.2 步驟

第 2 步與 #498 的淨結果之後、第 3 步之前，加一段「跟隨」：

1. **第 2 步收集銷毀的集合**：把第 2 步的展開迴圈抽成函式（輸入：根；行為不變），在銷毀一個實體的那一處（`World.cpp:1222` 的 `entities_.erase`）把 id 收進集合 X。X 含明寫刪的、被連帶刪的。
2. **淨結果與幽靈**：跑 `NetOf`。`NetOf` 多輸出幽靈的 id（走法裡建立過身分、最後是 Nobody）；它仍是純函式。
3. **本次掛上的來源**：每個（來源實體, 關係種類）只取淨結果的那一筆——`net.inserts` 裡有那一種的來源元件就用它；否則用留下的 spawn 的 bundle 帶的、沒被 `taken` 的那一格。各取它的目標 T。
4. **新跟隨者的閉包**（不重跑 `NetOf`）：D＝X ∪ 幽靈。用 worklist：來源格的目標 T 在 D 裡、且 T 在套用結束時不活著（第 2 步後不活著，且不在 `net.spawns`），關係是 `Despawn`，來源 C 的淨結果是本次生成的身分 → C 是新跟隨者，加進 D，再看指向 C 的來源。到沒有新的為止。
5. **舊跟隨者**：同樣的判斷下，來源 C 的淨結果是套用前就活著的身分 → C 是舊跟隨者。
   - 有舊跟隨者時，以它們為根跑第 2b 步（第 1 步抽出的同一個函式，roots 依 EntityId 升冪；它們自己的 `Despawn` 來源照 Q4 深度優先連帶，Q3 的 `rewired` 照舊適用），新銷毀的收進 X。
   - 舊跟隨者**不**併入 `despawns`：照 P8，它們和被連帶刪除的一樣，起點是「不存在」（第 3.3 節）。
   - 第 2b 步改了存活集合與 E1 的視角，所以重跑 `NetOf`，回到第 3 步。X、D 只增不減，會結束。
6. **結算**：
   - 新跟隨者：`NetOf` 走完一個實體時，若它的最後身分是本次生成、而且在新跟隨者集合裡，把那個身分當成幽靈（等同最後一筆是 Despawn，E2）：不生成、不寫格、它在這次的 Insert 全部作廢，不算 `DroppedMissingEntity`，不留紀錄。以「身分」為單位，不以 id 為單位。
   - `Detach` 關係：用**最後一輪**的 D 算出「(來源, 種類) 的目標在 D 裡、結束時不活著」的集合，交給第 5、5b 步（第 5.4 節）。
7. **成本**：
   - 沒有跟隨者時：多一次第 3、4 步的掃描；`NetOf` 只跑一次（和 #498 相同）。
   - 只有新跟隨者時（尾跡、怪物部位整棵同一步生成又刪掉）：閉包一次算完，`NetOf` 只跑一次。
   - 有舊跟隨者時：`NetOf` 多跑的次數＝第 2b 步的輪數＝「舊實體換到一個這次被刪的目標底下」的鏈的深度。最壞是 O(深度 × 紀錄數)；遊戲裡這種鏈深度預期是 1。

### 5.3 通知先後（Q3）

- 新跟隨者：沒有通知（幽靈）。
- 舊跟隨者（推薦 A）：第 2 步全部的根處理完之後，依輪、每輪依 EntityId 升冪，各自照 DI-KS 32（全部 OnRemove → 銷毀 → 連帶）。仍在 despawn 階段，DI-KS 9 的階段順序不變，決定性不變（只看 EntityId 與資料）。
- 和「上一步就掛好」的差別：那時 C 在 T 的目標側裡，排在 T 的子樹位置（Q4 深度優先前序）；本卡的舊跟隨者排在第 2 步全部的根之後。**這和 DI-KS 32 寫過、交使用者確認的那一類偏離相同**（`ChildOf` 的刪除順序），所以列成 Q3。
- 選項 B（插進 T 的子樹）：要在第 2 步展開之前就知道哪些舊實體會跟隨，但「T 會不會在第 2 步被連帶刪」要等展開才知道，等於在第 2 步之前預先跑一份唯讀的展開（複製走法，約 60～80 行膠水，加 6～8 h），而且碰停止條件第 4 條。不推薦。

### 5.4 第 5、5b 步

- `Despawn` 關係的跟隨者已不在淨結果裡，第 5、5b 步不會碰到它們。
- `Detach` 關係：第 5 步（`World.cpp:1337`～`:1351`）與 5b（`:1387`～`:1392`）遇到「不成立」時，若 (來源, 種類) 在第 5.2 節第 6 步的集合裡，照現行處理格（新格不寫不跑 hook；覆寫的 OnRemove、拿掉、拆開），只是不呼叫 `rejectRelationship`。
- 其餘「不成立」照舊留 `TargetNotAlive`／`SelfReference`／`Displaced`。

### 5.5 旗標整理（〈後續小事〉第 272 列，本卡做）

`Detail::Derive`（`engine/ecs/kernel/include/engine/kernel/detail/Context.hpp:70`～`:74`）和 `Detail::Relationships::Mode`（`:76`～`:86`）說的是同一件事：一次套用是「變更」還是「放回」。三個用處（`World.cpp:1130`～`:1132` 的 `path`、`:1174` 的 `expandLinked`、`:1447` 的初始值）加上本卡的跟隨，會變成四處分別讀兩個旗標。

- 做法：合成一個（暫名 `Detail::Application { enum Kind { Change, Restore }; std::vector<ComponentId> givenTargets; }`；名字照同組 API 實作時定）。私有簽名跟著改：`engine/ecs/kernel/include/engine/kernel/World.hpp:483`～`:486`（`ApplySync`）、`WorldExecutor.hpp:185`（`ApplyImmediateRecords`）；呼叫點 `Executor.cpp:649`、`:678`～`:681`。
- **純重構，獨立一個 commit 放在行為變更之前**，測試不改。
- 突變：`ks-restore-derives-initial-values`（find 在 `Executor.cpp:680`）與 `kr-restore-expands`（`World.cpp:1174`）今天各翻一個旗標；合成之後在呼叫點翻值會同時翻兩件事。改成在使用處（`World.cpp:1174` 的展開、`:1447` 的初始值）各翻一件，`expect` 仍命中原案。

### 5.6 不改的

- 第 2 步對「目標被刪時已經掛著的來源」的展開、Q3、R-1、`rewired`（`World.cpp:1156`～`:1273`）的規則不改；只把展開抽成可以再跑一次的函式，並在銷毀處收集 id。
- 5b 的附掛、`One` 的取代、初始值、OnAdd、resource、Trigger。
- `RejectedRelationship` 的欄位、`RelationshipRejectReason` 的值。
- `Restore`、Host 路、網路 Module。

---

## 6. 要改的條文與判定

### 6.1 條文（`docs/architecture/target/kernel.zh-Hant.md`）

- **DI-KS 31**：`TargetNotAlive` 收窄成「目標在這次套用裡沒有存在過」（`Restore` 除外：`Restore` 不跟隨，指向這次被刪的目標照舊 `TargetNotAlive`）；加一句「存在過、結束時不在的，照 DI-KS 32 處理，不是不成立」。
- **DI-KS 32**：加一段「本次套用掛上的來源」：判準（第 3.2 節三類）、看淨結果那一筆、`Despawn` 的跟隨（新的是幽靈、舊的在第 2b 步照本條 despawn 並照 E1 的例外、連鎖到沒有新的）、`Detach` 的不成立不留紀錄、同一次套用內不看先後、第 0 步與窗口是兩次套用、通知先後（Q3 定案的那一個）、`Restore` 不做；守衛與突變名單補本卡的。
- **DI-KS 34**：`Detach` 的說明補「本次套用才掛上的也一樣」。
- **DI-KS 9**：despawn 階段補「含本次掛上、目標也在這次被刪的舊來源（DI-KS 32 的第 2b 步）」。
- 說明頁 `docs/architecture/target/v2/system-contract-page.zh-Hant.md`：#498 改寫的第 5 點裡「生成又刪除的子實體的關係會被拒（第 5.5 節 N4）」改成本卡的語意。
- KR 宣告、#498 宣告是當時的紀錄，不改；dev_log 寫清楚 KR Q3 第 2 點與 #498 N4 由本卡取代。

### 6.2 改判定的測試

| 測試 | 今天的判定 | 本卡之後 |
|---|---|---|
| `[kr-despawn-and-attach]`（`tests/common/kernel/RelationshipTests.cpp:654`） | 同一階段刪 P、生成帶 `ChildOf{P}` 的 C → C 活著、沒有父、一筆紀錄 | C 不存在、零筆紀錄 |
| #498 的 E-12（`NetResultTests.cpp`） | 關係目標是幽靈 → C 留下、`RejectedRelationship` 一筆 | C 不存在（幽靈）、零筆紀錄、沒有 hook |

不改判定、但要確認仍通過的：
- 指向從沒存在過的 99：`[kr-dead-target]`（`:471`）、`[kr-spawn-dead-target]`（`:504`）、`[kr-reparent-dead]`（`:518`）、`[krg-dead-target]`（`:1638`）。
- Q3 第 1 點與 R-1：`[kr-reparent-then-despawn]`（`:620`）、`[kr-detach-then-despawn]`（`:603`）、`[kr-same-parent-then-despawn]`（`:636`）、`[krg-detach-q3]`（`:1480`）。
- E1 的例外：#498 的 `[net-e11-linked-despawn-respawn]`（`NetResultTests.cpp:489`）。

敵對式檢查逐一看過 `RelationshipTests.cpp` 所有拒絕數的斷言與 `NetResultTests.cpp`，Kernel 測試裡要改判定的只有上表兩個；其他套件沒有逐一確認。實作時跑全部 Kernel 與 Module 測試；**上表以外若還有判定要改，停下回報**（第 10 節）。

### 6.3 改判定的檢證（五點）

1. **原本守的性質**：同一次套用裡掛到「被刪的目標」的來源，結果是「留下、沒有關係、留紀錄」（KR Q3 第 2 點；#498 N4＝A）。
2. **放鬆的面**：
   - 不再斷言 C 活著；`Despawn` 關係下 C 跟著不存在。
   - 這類情形不再斷言有 `TargetNotAlive` 紀錄。
3. **收緊的面**：
   - 多斷言 C 不存在、沒有 OnAdd／OnRemove（新跟隨者是幽靈）。
   - 多斷言兩種記錄先後、兩種登記順序結果相同（新案）。
   - 舊跟隨者多斷言 OnRemove 照跑、順序照 Q3、`DroppedMissingEntity` 的計數照 E1 的例外。
4. **放鬆的性質由誰繼續守**：
   - 「錯的目標要留紀錄」：仍由 `[kr-dead-target]`、`[kr-spawn-dead-target]`、`[krg-dead-target]` 守（目標從沒存在過）。新案 `[ktf-stale-target]` 補「目標在上一次套用被刪、這次才掛」→ 照舊留紀錄。
   - 「明寫的拆開優先於連帶」（Q3 第 1 點）：仍由 `[kr-detach-then-despawn]`、`[kr-reparent-then-despawn]`、`[krg-detach-q3]` 守。
5. **根據與證據的位置**：Bevy `relationship/mod.rs:1006`～`:1015`；flecs `src/commands.c:893`～`:940`、`:1024`～`:1042`、`:1405`～`:1416`；本宣告第 3、4 節；使用者核准（HANDOFF，核准後補代號）；測試輸出放 `build/evidence/v8-arch-gyo2-kernel-follow-target/`。

---

## 7. 測試（新案，前綴 `[ktf-…]`，放 `tests/common/kernel/RelationshipTests.cpp`）

| 代號 | 情形 | 斷言 |
|---|---|---|
| ktf-ghost-parent | 同一個 System：生成 Y、生成 C（`ChildOf(Y)`）、刪 Y | Y、C 都不存在；零筆紀錄；C 的 OnAdd hook 沒跑 |
| ktf-old-parent-both-orders | 舊 P；同一個 System 分別「刪 P、生成 W」與「生成 W、刪 P」 | 兩種都 W 不存在、零筆紀錄 |
| ktf-unordered-systems | 舊 P；兩個沒寫先後、不衝突的 System 各做一件，兩種登記順序 | 結果相同（W 不存在） |
| ktf-cascaded-target | V 明寫刪、P 是 `ChildOf(V)` 被連帶刪、同一步生成 W（`ChildOf(P)`） | W 不存在（第 3.2 節第 1 類） |
| ktf-old-follower | 舊 C（`ChildOf(X)`、有子 D）、同一步 `Insert(C, ChildOf(P))`、刪 P | C 被刪；C 的全部 OnRemove 跑過；D 連帶；X 的 `Children` 少了 C；零筆 `RejectedRelationship`；`DroppedMissingEntity()==1`（讓它跟隨的那一筆 Insert，E1 的例外） |
| ktf-old-follower-respawn | 同上，再加同一次 `SpawnWithId(C)` | 新的 C 被接受（替換，和 E-11 一致），沒有 `ChildOf` |
| ktf-follower-descendant-target | 新 G（`ChildOf(D)`），D 是舊跟隨者 C 的子、被第 2b 步連帶刪 | G 不存在 |
| ktf-chain | 新 G（`ChildOf(C)`）、新 C（`ChildOf(Y)`）、Y 是幽靈 | 三個都不存在；`NetOf` 只跑一次（用計數或結果間接確認，實作時定） |
| ktf-old-follower-chain | 舊 D 換到新 C 底下，C 跟著幽靈 Y | D 被刪（第 2b 步） |
| ktf-bundle-overwritten | 新 C 的 bundle 帶 `ChildOf(Y1)`（Y1 是幽靈），同一次又 `Insert(C, ChildOf(Y2))`（Y2 活著） | C 活著、父是 Y2（只看淨結果那一筆） |
| ktf-notice-order | 第 2 步的根與舊跟隨者的通知先後 | 照 Q3 定案 |
| ktf-replacement | 刪 P、`SpawnWithId(P)`、生成 W（`ChildOf(P)`） | W 掛在新的 P（不變） |
| ktf-stale-target | P 在上一次套用被刪，這一次生成 W（`ChildOf(P)`） | W 留下、`TargetNotAlive` 一筆（不變） |
| ktf-step0-separate | hook 在第 0 步刪 P，窗口裡的 System 掛 W 到 P（兩次套用） | 掛上那次成立；第 0 步那次照第 2 步連帶刪 W（第 3.2 節的界線；寫實作時確認 hook 紀錄落在哪一次套用） |
| ktf-detach-ghost | 容器 Y 是幽靈，物品新生成帶 `ItemIn(Y)`；舊物品換到 Y | 新物品留下、沒有 `ItemIn`、沒有 hook；舊物品 OnRemove、拿掉；零筆紀錄 |
| ktf-author-despawn | 作者宣告 `Despawn` 的關係，同 ktf-ghost-parent | 同 |
| ktf-hook-round | 清空輪裡同樣的情形 | 同 ktf-ghost-parent |
| ktf-immediate | `ExclusiveWorld` 當場掛、當場刪 | 和今天相同（當場改一次一筆，第 3.4 節） |
| ktf-restore | `Restore` 放回一個指向本次也被刪的目標的來源 | 不跟隨，照 DI-KS 32 的 `Restore` 規則（不變） |

外加第 6.2 節的兩個改判定。案名照既有格式寫英文。

---

## 8. 突變（D184，範圍 A）

- **新增**（前綴 `ktf-`，約 11 個）：
  - 不算跟隨（新來源留下）。
  - D 只從 `aliveBefore` 取（漏掉被連帶刪的目標）。
  - 只看幽靈、不看第 2 步銷毀的目標。
  - 過期目標也跟隨（flecs 的行為）。
  - bundle 被覆寫的格也算來源。
  - 閉包只跑一輪（連鎖的第二層留下）。
  - 舊跟隨者不跑 OnRemove。
  - 新跟隨者跑 OnAdd。
  - 舊跟隨者併入 `despawns`（E1 的例外錯）。
  - `Detach` 照舊留紀錄。
  - `Restore` 也跟隨。
- **既有**：
  - find 落在改動範圍（第 2 步抽函式、`NetOf`、第 5、5b 步的不成立分支、旗標整理的幾處）的，實作後照實際落點重數，逐一對照：字串仍在且語意相同 → 留；字串變了 → 改 find，`expect` 仍命中原案；守的那一行不存在 → 退役並寫理由（清單放證據資料夾）。
  - #498 宣告數過第 2 步 35 個、第 4 步 55 個；抽函式若改了縮排或變數名，第 2 步這 35 個要逐一看。
  - `ks-restore-derives-initial-values`、`kr-restore-expands` 照第 5.5 節改到使用處。
- **完整重跑**：PR 線合併前，在 Linux 主機背景跑一次，只經 `docker --context gyo-linux`。
- `mutations.json` 與 #499 同步差分卡共用：跟上 gyo2 時用 merge，衝突逐條手解。

---

## 9. 〈後續小事〉逐列判斷

行號指 `rebuild-batch-plan.zh-Hant.md`（`ce40457c0`）。

| 列 | 內容 | 判斷 | 理由 |
|---|---|---|---|
| 161 | 本卡 | 做 | — |
| 162 (1) | 新加請求格同時拿掉目標格，初始值補回目標格 | 不做 | 觸發是「下一次動請求格／初始值的批」；本卡不碰第 5a 步與請求格 |
| 162 (2) | 先 Insert、後 Spawn 同一個新 id 被丟棄並計數 | 不做 | 觸發是「有產品寫出這種順序」，沒有；本卡新增的「當成幽靈」只用在新跟隨者，不改 E3、E4 |
| 174 | 同步點的套用順序 | 不做（本卡不動套用順序） | 這一列的實作卡（`local_e01900f6`）就是 #498。#498 之後剩下和 Bevy 的差別：hook 次數（Q2＝A，使用者定的）、LIM-10（限制）、162 列兩件、N4（已轉第 161 列＝本卡）。**建議主會話在 #498 合併時把 174 列結案**，剩的各有歸屬 |
| 187 | stage 內沒有同步點 | 不做 | 觸發是「第二個 Module 需要同 stage 內看見延遲指令」；本卡在一次套用內處理，不需要 stage 內的同步點，不是那個觸發 |
| 234 | Kernel 通用 Relationship | 不做 | 已由 #387 宣告、DI-KS 29～34 完成（2026-11-29）；本卡是在它上面補 DI-KS 32 的一角。那列後面的 net 批、I1、換槍等不受影響 |
| 271 | `RejectedSpawn` 當場回傳值含 hook 輪 | 不做 | #498 已做（K1，`Executor.cpp:807`～`:817`；#498 宣告寫的「第 266 列」就是這一列）。**請主會話在 #498 合併時劃掉** |
| 272 | `Detail::Relationships` 與 `Derive` 旗標重疊 | **做**（第 5.5 節） | 觸發是「下一次動 Kernel 的批」，本卡就是；而且本卡要在同一個分界上再加一處判斷。獨立 commit、純重構 |
| 178（補） | #481 完整重跑的 5 條 wrong_failure | 不做 | #498 已做（K3） |
| 179 (1)（補） | 三種 Kernel 診斷紀錄重複「從哪裡發出」的欄位 | 不做 | 觸發是「下次動 Kernel 診斷」；本卡只減少兩種情形的 `RejectedRelationship`，不改紀錄的形 |

另外搜過〈後續小事〉裡含「Kernel」「關係」「連帶」的列，沒有其他等本卡的。

---

## 10. 範圍、不碰、估時、停止條件

**範圍**：
- `engine/ecs/kernel/src/World.cpp`（`phase`、`NetOf`）。
- 旗標整理：`engine/ecs/kernel/include/engine/kernel/detail/Context.hpp`、`World.hpp`（`ApplySync` 的私有簽名）、`WorldExecutor.hpp`（`ApplyImmediateRecords` 的私有簽名）、`engine/ecs/kernel/src/Executor.cpp`。
- `tests/common/kernel/RelationshipTests.cpp`、`NetResultTests.cpp`（#498 加的）。
- `docs/architecture/plans/kernel/scripts/mutations.json`。
- `docs/architecture/target/kernel.zh-Hant.md`、`docs/architecture/target/v2/system-contract-page.zh-Hant.md`、本宣告、dev_log、合併前核准頁。

**不碰**：
- 公開 API（`Relationship.hpp`、`RejectedRelationship`、`World`／`ExclusiveWorld` 的公開成員）。
- 第 2 步對既有關係的展開規則、Q3、Q4、R-1。
- 5b 的附掛與 `One` 取代、初始值、hook、resource、Trigger。
- `Restore`、Host 路、網路 Module、遊戲與其他 Module 的程式。

**估時**（實作從 #498 合併、主會話通知後起算）：

| 步 | 內容 | 時數 |
|---|---|---|
| S0 | 旗標整理（純重構）＋兩條突變改到使用處＋建置、Kernel 測試 | 2.5 |
| S1 | 第 2 步抽函式並收集銷毀集合、`NetOf` 幽靈輸出與新跟隨者結算、閉包與第 2b 步迴圈、第 5、5b 步的不留紀錄 | 9 |
| S2 | 新案 19 個、改判定 2 個（含五點） | 7 |
| S3 | 突變：重數、新增約 11 個、範圍 A 本機、完整重跑 Linux | 5.5 |
| S4 | 條文、說明頁、dev_log | 3 |
| S5 | 設計審查、純淨 Code Review、修正、L1 三平台 | 4 |
| | **合計** | **31 h（27～37）** |

Q1 選 A 加約 6 h；Q3 選 B 加 6～8 h。

**停止條件**（停下回報主會話，不硬做）：
1. 時間：超過 46 h（1.5 倍），或單一問題超過 2 小時。
2. 第 6.2 節以外還有既有測試要改判定。
3. 要改第 2 步對既有關係的展開規則、Q3、Q4、R-1，或通知先後做不到 Q3 定案的那一個。
4. 跟隨的判斷需要在第 2 步之前預先算出（等於重寫第 2 步）。
5. 遊戲或 Module 的測試因本卡失敗（代表有產品依賴「先刪再掛會留下孤兒」）。
6. 第 0 步／窗口的界線和第 3.2 節寫的不同（hook 的紀錄落在同一次套用），要改語意。

---

## 11. 要使用者定的事

| # | 問題 | 選項 | 推薦 |
|---|---|---|---|
| Q1 | 「跟著消失」的範圍與看不看記錄先後（第 3.2、4.3 節） | **A** 照 Bevy：先掛再刪才跟隨，先刪再掛照舊留下＋紀錄（要帶跨實體的記錄位置；沒寫先後的 System 會看登記順序，LIM-10 擴大；+約 6 h；改 KR Q3 第 2 點的一半）／**B** 照 flecs：`Despawn` 關係只要目標不活著就刪來源，連早就不在的也算（失去寫錯 id 的訊號；改 Q3 第 2 點）／**C** 這次套用裡存在過的目標、不看先後（同一次套用＝flecs、過期目標＝Bevy；改 Q3 第 2 點）／**D** 只限幽靈目標（開卡原文的字面範圍；不改 Q3 第 2 點；但舊目標同一步被刪時子留下＋紀錄、幽靈目標時子跟著消失，同一種關係兩條規則——#498 宣告第 5.5 節 B 否定這種做法的理由） | **C** |
| Q2 | `Detach` 關係在同樣的情形還留不留 `TargetNotAlive`（第 3.3、4.3 節） | **A** 不留（拆開是宣告的動作，和既有關係被拆開一致；先刪再掛偏離 Bevy 的警告）／**B** 照舊留（先刪再掛的那一半＝Bevy；先掛再刪也留，和既有關係被拆開不一致） | **A** |
| Q3 | 舊跟隨者的通知先後（第 5.3 節） | **A** 第 2 步全部的根之後，依輪、依 EntityId（決定性不變）／**B** 插進目標的子樹位置（＝上一步就掛好時的順序；要預先展開，+6～8 h，碰停止條件第 4 條） | **A** |

本卡自己判、不問的：不加新的診斷種類（第 3.3 節）；舊跟隨者照 #498 E1 的例外（P8，和「上一步就掛好」結果一致）；272 列一起做（第 5.5 節）。

---

## 12. 模型與檔位

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者（本卡） | Opus／high | 開卡 brief；上段不用小模型 |
| 宣告的敵對式檢查 | Opus／high，general-purpose，唯讀；只給本宣告與開卡的原始要求（修訂 0 做過，第 14 節） | 上段的計畫；脈絡分離（不給我的推理） |
| 改判定的檢證（驗證者） | Opus／high（＝實作者） | navigator：沒指定時跟實作者 |
| 設計審查（批次表〈每批的設計審查〉） | Opus／high，唯讀 | 開卡 brief |
| 純淨 Code Review | Fable／high，`.claude/agents/pure-code-reviewer.md`，prompt 只寫範圍 | 機制級（開卡 brief） |

**先後**：
1. 本宣告 → 主會話 → 使用者動工前核准。
2. 等 #498 合併、主會話通知。之後 `git fetch` ＋ `git merge origin/gyo2`（不 rebase）。
3. S0（獨立 commit）→ S1～S4（dev_log 同一個變更）→ S5 → 合併前核准頁。
4. #499 同步差分卡共用 `mutations.json`：誰先合，後合的 merge 後重跑受影響的突變。

---

## 13. 待開卡清單

照批次表〈後續的觸發與開卡〉（`v8-arch-gyo2-1212-followup-triggers`）。

**本卡沒有要另開卡的項目。** 選 Q1＝D 時，「舊目標同一步被刪時子跟著消失」要另開卡，觸發條件寫「本卡（`v8-arch-gyo2-kernel-follow-target`）合併後」。

不是開卡、但要主會話在觸發時做的：

| 項目 | 觸發條件 | 做什麼 |
|---|---|---|
| 〈後續小事〉第 271 列 | #498 合併時 | 劃掉（#498 K1 已做） |
| 〈後續小事〉第 178 列 | #498 合併時 | 劃掉（#498 K3 已做） |
| 〈後續小事〉第 174 列 | #498 合併時 | 結案（第 9 節） |
| 〈後續小事〉第 161、272 列 | 本卡 PR 合併時 | 劃掉 |
| 本卡動工 | #498 合併、主會話通知後 | 主會話通知本卡 |

---

## 14. 修訂 0 的敵對式檢查（Opus／high，2026-12-12）的處理

結果：blocker 1、should 7、nit 11。全部採納或寫明處理。

| 編號 | 指出的問題 | 處理 |
|---|---|---|
| B1 | D 只從 `aliveBefore` 取，被連帶刪的目標（自己沒紀錄）和舊跟隨者連帶刪的子孫會漏掉 | 改成在第 2、2b 步的銷毀處收集（第 3.2 節第 1 類、第 5.2 節第 1 步）；加 `ktf-cascaded-target`、`ktf-follower-descendant-target` 與突變 |
| S1 | 舊跟隨者併入 `despawns` 和 #498 E1 的例外相反，「和上一步就掛好相同」不成立 | 選 (a)：舊跟隨者照 E1 的例外，不併入 `despawns`（P8、第 3.3 節）；加 `ktf-old-follower-respawn`，`ktf-old-follower` 斷言 `DroppedMissingEntity()==1`；突變改成「併入 `despawns`」 |
| S2 | bundle 帶的、又被 Insert 覆寫的格會被當成來源 | 改成每個（來源, 種類）只取淨結果那一筆（第 1.2 節、第 5.2 節第 3 步）；加 `ktf-bundle-overwritten` 與突變 |
| S3 | 通知先後是 DI-KS 32 交使用者確認過的那一類偏離，不該自己判 | 移成 Q3，寫 B 的膠水量（第 5.3 節） |
| S4 | 「任一選項都改 Q3 第 2 點」不對，少了「只限幽靈」 | Q1 加 D 並寫取捨；P3 改寫 |
| S5 | `Detach` 先刪再掛也偏離 Bevy | 第 4.3 節表加兩列，寫成偏離第 2 點 |
| S6 | 旗標整理碰到 `World.hpp`、`WorldExecutor.hpp`；兩條突變翻值的意思會變 | 範圍補兩個標頭（私有簽名）、「不碰」改成公開 API；突變改到使用處（第 5.5 節） |
| S7 | 每層連鎖都重跑 `NetOf` | 新跟隨者用閉包一次算完，只有第 2b 步改了存活集合才重跑；寫最壞成本（第 5.2 節第 7 點） |
| nit 1 | 容器例子的「今天」不對 | 改成今天／#498 之後／本卡之後三行 |
| nit 2 | 行號 | 改成 `:1337`～`:1351`、`:1130`～`:1132`、`:1387`～`:1392` |
| nit 3 | flecs 批次合併的路 | 補 `commands.c:1024`～`:1042` |
| nit 4 | Bevy 每個 command 後 flush；hook 次數不同 | 補 `command_queue.rs:127`～`:130` 與 hook 的差別（第 4.1 節） |
| nit 5 | 網路的「未確認」可以結案 | 寫進第 3.4 節，原停止條件第 6 條拿掉 |
| nit 6 | DI-KS 31 的收窄對 `Restore` 不成立 | 加「`Restore` 除外」（第 6.1 節、第 3.3 節表） |
| nit 7 | 第 0 步與窗口是兩次套用 | 第 3.2 節寫界線；第 1.1 節加「同一次套用」；加 `ktf-step0-separate` 與停止條件第 6 條 |
| nit 8 | 缺 `ktf-immediate`；`ktf-summary` 定義模糊 | 加 `ktf-immediate`；拿掉 `ktf-summary`（最後狀態由 `ktf-old-parent-both-orders` 與 `ktf-old-follower` 直接斷言） |
| nit 9 | `Detach` 的集合要用最後一輪的 D | 寫進第 5.2 節第 6 步 |
| nit 10 | 舊跟隨者的 `RejectedSpawn` | 隨 S1 的 (a) 解決：起點不存在，`SpawnWithId` 接受、不留 `IdAlive` |
| nit 11 | 174 列的結案時點是 #498 合併時 | 改（第 9 節、第 13 節） |
