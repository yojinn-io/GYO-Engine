<!-- batch: old-architecture-target-v2 -->
# 事前宣告：Kernel 同步點照淨結果套用（`v8-arch-gyo2-kernel-net-result`）

**修訂 1**（2026-12-11；修訂 0 的敵對式檢查的處理在第 13 節，主會話補充的〈後續小事〉三列在第 9.1 節）。Owner：「任務卡」Kernel 同步點淨結果（GYO2 重建主會話 `local_cb825af5` 開出，回報主會話）。分支 `claude/gyo2-kernel-net-result-449edd`，draft PR 開向 `gyo2`；宣告與之後的實作同一條功能線、同一張 PR。

**上段**（`agents/navigator.md`）：改 Kernel 同步點的套用語意，碰 Design Invariants（DI-KS 9）、已決定的規格條文（spec F.2、F-13、K.3 第 4、12 項）、entity-store DI 4。

**程式依據**：`gyo2` 的 `dda1308d4`（本 worktree 的 HEAD）。本文的行號一律以這個版本為準。和決策頁第 9 節（`fa313bfcd`）相比，`engine/`、`tests/` 沒有變，決策頁引用的行號仍然正確。

**依據**：
- 決策頁 [`research/kernel-sync-apply-order-decision.zh-Hant.md`](research/kernel-sync-apply-order-decision.zh-Hant.md)（#494，`37842ee61`）。第 9 節是 Fable 的查證；本宣告不重抄，只引節號。
- 研究頁 [`research/kernel-sync-apply-order-research.zh-Hant.md`](research/kernel-sync-apply-order-research.zh-Hant.md)（#489，`56b1432d9`）。
- HANDOFF `v8-arch-gyo2-1211-kernel-sync-net-result`（Q1＝C、Q2＝A、Q3＝B、Q4＝A）、`-1211-kernel-verify-a-decl-merge-494`（查證一第二層＝A；查證二寫進宣告）、`-1211-kernel-net-result-card-opened`（開卡）、`v8-arch-gyo2-net-tick-as-commit`（11-30「一個 tick＝一次 commit，只送淨結果，不寫特例」）。
- 使用者開卡時的原話：「開 Kernel 實作卡，封存決策卡」。

沒有執行任何建置或測試。凡是「從程式讀出、沒有跑過」的判斷，標「未確認」。

---

## 1. 這一批做什麼

### 1.1 先用遊戲講

- **撿起又丟下**：玩家同一步按 E 撿起背包 P，又送出「丟下 P」。`MoveItems` 依序記下：拿掉 `OnGround`(P)、加上 `ItemIn`(P)、拿掉 `ItemIn`(P)、加上 `OnGround`(P)。今天同步點先做全部「拿掉」、再做全部「加上」，P 同時在手上和地上。這一批之後，每一格看最後一筆：`ItemIn` 最後是「拿掉」（原本就沒有，所以什麼都沒發生），`OnGround` 最後是「加上」。P 只在地上。（I4 的 `OutOfReach` 照 Q4＝A 留著，遊戲照舊擋。）
- **投射物同一步生成又命中**：武器 System 生成子彈 B，同一步命中判定的 System 刪掉 B。今天刪除先做（那時 B 還不存在，沒有作用），生成後做，B 活下來。這一批之後，B 的最後一筆是「刪除」，結果是 B 不存在；它沒有被任何人看過，不跑 OnAdd、OnRemove，不補初始值。
- **玩家同一步重連**（不變）：先刪掉舊的玩家 7，再用 id 7 生成新的。照記錄先後是「替換」，和今天相同。

### 1.2 用機制的詞

同步點的每一次套用，對每個實體、每一格，照 (planPos, recSeq) 走一遍那個實體的紀錄，算出一個淨結果；再照現在的階段（despawn → remove → spawn → insert → 5b → 5a → OnAdd → resource）套用這個淨結果。階段、每階段依 id 的先後、hook 的時機都不變；變的是「哪些紀錄會被套用」。

這是決策頁第 1.7 節第 2 點的形狀：會重排的實作（flecs、bevy_replicon）都先把同一個鍵收斂成一個淨結果，再重排。GYO 已經選了重排（分階段），缺的是收斂那一步。

---

## 2. 前提表

| # | 前提 | 誰定的、出處 | 掛在它上面的 |
|---|---|---|---|
| P1 | **Q1＝C**：保留分階段；同一格照 (planPos, recSeq) 取淨結果，同 System 與跨 System 都照 | 使用者 2026-12-11（HANDOFF `:1126`） | 第 5.3 節 |
| P2 | **Q2＝A**：原本不在的格，同一窗先加後拿，不跑 hook／observer，不補初始值 | 同上 | 第 5.3 節；實體層的幽靈照同一個道理（第 5.2 節 E5） |
| P3 | **Q3＝B**：實體層照同一條淨結果規則；取代 11-11 接受的「生成勝出」（K.3 第 12 項） | 同上 | 第 5.2 節 |
| P4 | **Q4＝A**：I4 的 `step.taken`→`OutOfReach` 留著，當遊戲規則 | 同上 | 本卡不動遊戲層 |
| P5 | **查證一第二層＝A**：A 只 Spawn(X)、B 只 Despawn(X)、沒寫先後時，結果看登記順序、不列 TieBreaks；寫成已知限制；不給 Despawn 加衝突邊 | 使用者 2026-12-11（HANDOFF `:1139`） | 第 5.9 節、第 6 節 LIM-10 |
| P6 | 一個 tick＝一次 commit，只送淨結果，不寫特例 | 使用者 2026-11-30（`v8-arch-gyo2-net-tick-as-commit`，HANDOFF `:585`） | P1、P3 的理由；本卡用它判斷沒有被決定到的邊角（第 10 節） |
| P7 | 同一個同步點裡「先刪再生」同 id＝重新加入（替換） | 使用者 2026-11-11 定（HANDOFF `:47` `-sync-order-keep`，該列 2026-11-14 記、帶 11-11 的原話） | 淨結果下照舊成立（決策頁 9.3 #1） |
| P8 | 生成拒絕：丟那一筆、留計數、給理由；同一個記錄者留第一筆、兩個記錄者全丟 | 使用者 2026-11-15（HANDOFF `:79`、`:83`、`:89`） | 第 5.4 節（本卡要補定義的地方） |
| P9 | 連帶刪除（DI-KS 32）、關係批 Q3（本階段拿掉或覆寫來源的實體，不由目標的 despawn 處理） | 使用者 2026-11-29 | 本卡**不改**（第 5.5 節）；要改就停（第 12 節） |
| P10 | Serial（LIM-2）；(planPos, recSeq) 一次套用內唯一 | K.3 第 14 項；spec F.1 | 走法是全序、三平台相同 |
| P11 | ECS 以 Bevy 為主參考，偏離寫衝突點與膠水 | 使用者 2026-11-23 | 第 4 節 |

---

## 3. 現況（`engine/ecs/kernel/src/World.cpp`，`ApplySync` `:869`～`:1402`）

| 步 | 做什麼 | 行號 | 這一批動不動 |
|---|---|---|---|
| 2 | despawn（含連帶刪除、Detach、`rewired`） | `:955`～`:1045` | **不動** |
| 3 | remove：只收 (entity, component)，不看 (planPos, recSeq) | `:1047`～`:1063` | 改：收淨結果裡的「拿掉」與「替換」 |
| 4 | spawn：依 (entity, planPos, recSeq)；拒絕 F-13 | `:1067`～`:1165` | 改：拒絕的判定改成走法（第 5.4 節）；bundle 依淨結果過濾 |
| 5 | insert：同一格取 (planPos, recSeq) 最大的一筆 | `:1167`～`:1232` | 改：收淨結果裡的「加上」「覆寫」「替換」 |
| 5b、5a、6、7、最後 | 關係、初始值、OnAdd、resource、Trigger | `:1238`～`:1376` | 不動 |

第 0 步（上一窗 hook 記的，`:1386`～`:1394`）與第 1～7 步（這一窗的，`:1395`～`:1396`）是兩次套用，各走一次 `phase`。當場改（`ExclusiveWorld`，`:1381`～`:1384` 的 `immediate` 分岔）與 `Restore`（`Executor.cpp:668`～`:690`）也走同一個 `phase`。

---

## 4. 參考實作與偏離

| | 同一格 Insert→Remove | 同一窗先生成再刪除 | 刪除之後同 id 的紀錄 | hook／observer | 出處 |
|---|---|---|---|---|---|
| **Bevy** | 不在 | 不存在（生成與刪除依佇列先後逐筆跑） | 對已不存在的實體下指令是錯誤；`despawn` 對不存在的實體只警告 | 逐筆：on_add 之後 on_remove | `crates/bevy_ecs/src/system/commands/mod.rs:283`～`:293`（`spawn` 先配 id、再排一筆 spawn 指令）、`:1899`～`:1901`（`despawn`，`warn`）；`entity_command.rs:102`～`:104`（`get_entity_mut` 失敗即錯誤）、`:278`～`:283`；佇列逐筆 `world/command_queue.rs:181`～`:190` |
| **flecs** | 不在（批次內照記錄先後算最後的 table） | 不存在 | 刪除之後的指令丟掉 | 批次後的結果；OnAdd／OnRemove 先後不保證 | `src/commands.c:1116`～`:1119`（批次遇到 Delete 就停，之後不併）、`:1251`～`:1253`（同）、`:1377`～`:1381`（實體已不在 → 丟掉指令）；`docs/ObserversManual.md:2708` |
| **bevy_replicon** | 不送（每格每 tick 一個淨結果） | 不送 | — | Client 端一個實體一次寫入 | `src/shared/replication/deferred_entity.rs:10`～`:14`、`:183`～`:192` |
| **GYO（本批之後）** | 不在 | 不存在 | 不落在新身分上（第 5.2 節 E3） | **淨變化**：幽靈與「先加後拿」的格不通知 | 本宣告 |

flecs 與 bevy_replicon 的行號抽查過；Bevy 的行號本文讀過（`6a911653f`）。flecs 的批次與刪除的互動只讀了上列幾段，「批次裡已併的 add 在刪除時跑不跑 OnAdd」未確認，不影響本批（本批不跑）。

**偏離 Bevy 的兩處，和衝突點**：

1. **最後狀態和 Bevy 相同，hook 的次數不同**。Bevy 對幽靈與「先加後拿」的格各跑一次 on_add、on_remove；GYO 不跑。這是使用者 Q2＝A（和關係 5b 的淨變化一致，`World.cpp:1271`～`:1277`）。衝突點：從 Bevy 搬來「靠加上元件的副作用當事件」的寫法，在 GYO 不會觸發；GYO 的正路是 `Trigger`／`Message`（DI-KS 10）。膠水：0（不搬那種寫法）。
2. **刪除之後的紀錄**。Bevy 對不存在的實體下 Insert 是錯誤（記錄當下的實體在套用時已不在）。GYO 不回錯誤，照現行 spec F.2 第 5 步丟棄並計數（`DroppedMissingEntity`）。理由：記錄當下 System 讀不到後面的延後紀錄，這是結果，不是程式錯誤（AGENTS §1-9）。膠水：0。

**沒有偏離的**：替換（先刪再生同 id）是 GYO 自己的（Bevy 的 id 帶 generation，不重用；flecs 同）。這一點從 11-11 起就是 GYO 的設計（P7），和 Bevy 的接合點是「SpawnWithId 只在 GYO」，本批不改。

---

## 5. 設計

### 5.1 單位與範圍

- **一次套用**：同步點的第 0 步、第 1～7 步、清空輪的每一輪、一次當場改、一次 `Restore`，各是一次套用，各走一次。跨套用不合併（現況：「同步點的兩次套用各自判」，DI-KS 9）。
- **這把使用者「一個 tick＝一次 commit」在 Kernel 裡落成「一次套用＝一次 commit」**（N7）。一個 tick 裡有不只一次套用的地方，跨套用的「先生再刪」照舊是兩次 commit：
  - **巢狀 run**（DI-KS 19：記下的變更在記它的那張 schedule 的同步點套用）。例（`NestedRunTests.cpp:362` 的形狀）：外層 Early 記 `SpawnWithId(5)`、Driver 跑內層 Tick、內層 Kill 記 `Despawn(5)` → 內層同步點先套 Despawn（5 還不存在，沒有作用），外層同步點後套 Spawn，5 活著。
  - **hook 佇列**（第 0 步屬上一窗，spec F.8 取捨 2）與**清空輪**（每一輪一次完整的套用，F-12）。
  - 不合併的理由：各個同步點、各輪的先後是使用者定過的（DI-KS 19、F-12；巢狀同 id 的重新加入，使用者 11-15 定「不是 Engine 應該考慮的事」，`-nested-same-id-respawn-not-engine`）；要合併就得讓內層同步點等外層，等於改 DI-KS 19。本卡不做；寫進第 6 節的條文（範圍）。
- **鍵**：每個實體 id 的紀錄（Spawn、Despawn、Insert、Remove）照 (planPos, recSeq) 排成一列。Resource（第 7 步）本來就照記錄先後，不動。`Trigger` 不動。
- **第 2 步不動**（第 5.5 節說明為什麼可以）。走法放在第 2 步之後、第 3 步之前。

### 5.2 實體層的走法

對每個實體 id，從「第 2 步之前的狀態」出發，照記錄先後走：

| 編號 | 規則 |
|---|---|
| E1 | 起點：id 在這次套用的第 2 步之前活著，就是「舊身分」活著；不活著就是「不存在」。**例外**：id 沒有自己的 Despawn 紀錄、卻在第 2 步被連帶刪除（DI-KS 32），起點是「不存在」（第 5.5 節）。 |
| E2 | **Despawn**：活著 → 變成不存在，那個身分上還沒套用的格紀錄全部作廢。不存在 → 沒有作用（冪等，照舊）。舊身分被刪的，照舊在第 2 步銷毀（OnRemove 先全部再銷毀，連帶刪除照舊）。 |
| E3 | **Spawn**：不存在 → 接受，成為新身分，格的起點是 bundle；之前那個身分的格紀錄不帶過來。活著 → 拒絕，理由照第 5.4 節。 |
| E4 | **Insert／Remove**：活著 → 記到那一格（第 5.3 節）。不存在 → Insert 丟棄並計入 `DroppedMissingEntity`；Remove 沒有作用。 |
| E5 | **終點**：最後是舊身分 → 照第 5.3 節的格淨結果套用。最後是某個新身分 → 第 4 步生成它（bundle 依格淨結果過濾），格的後續紀錄在第 5 步。最後不存在、而途中的新身分都被刪掉（幽靈）→ 什麼都不做：不生成、不取 stamp、不跑 hook／observer、不補初始值、不算「這個同步點生成過」；幽靈自己那筆 Spawn 不留拒絕紀錄（照 Q2＝A 的同一個道理：沒有人看過它）。走到時因為 id 活著而被拒的**其他** Spawn 照第 5.4 節留紀錄——例：新 id，同一個記錄者 Spawn{a}、Spawn{b}、Despawn → {a} 是幽靈、不留；{b} 留 `IdSpawnedTwice`（它被記下時 {a} 活著，是重複生成的訊號）。 |

**四種情形**（決策頁 9.3 的表；同一個記錄者、同一次套用）：

| # | 情形 | 現在 | 本批之後 | 變了嗎 |
|---|---|---|---|---|
| 1 | 舊 id，Despawn→Spawn | 替換 | 替換 | 不變 |
| 2 | 舊 id，Spawn→Despawn | 替換 | 不存在；那筆 Spawn 是 `IdAlive`（第 5.4 節 N1） | **變** |
| 3 | 新 id，Spawn→Despawn | 活著（生成勝出） | 不存在（幽靈，E5） | **變**（Q3＝B 的本意） |
| 4 | 新 id，Despawn→Spawn | 存在 | 存在 | 不變 |

另外兩種多筆的：「刪生刪」（舊 id）＝第 2 步刪舊的，新身分是幽靈 → 不存在（11-30「刪生刪只送刪除」）；「生刪生」（新 id、同一個記錄者）→ 存在，帶最後那筆 Spawn 的 bundle。

### 5.3 格層的走法

對一個身分上的一格 (entity, component)，從那個身分的起點（舊身分：第 2 步之後那一格在不在；新身分：bundle 有沒有那一格）走那一格的 Insert／Remove。結果是下列五種之一：

| 種類 | 條件 | 第 3 步 | 第 5 步 | hook |
|---|---|---|---|---|
| 無 | 最後一筆是 Remove，而起點沒有那一格；或沒有紀錄 | — | — | 無 |
| 拿掉 | 最後一筆是 Remove，起點有那一格 | OnRemove（讀到的是**原本的值**）、拿掉 | — | OnRemove |
| 加上 | 最後一筆是 Insert，起點沒有那一格 | — | 寫最後一筆的值 | OnAdd |
| 覆寫 | 最後一筆是 Insert，起點有那一格，中間沒有 Remove | — | 寫最後一筆的值，`changed` 設 stamp | 無（覆寫不是加上，照舊） |
| 替換 | 最後一筆是 Insert，起點有那一格，中間有 Remove | OnRemove、拿掉 | 寫最後一筆的值，當新格 | OnRemove、OnAdd |

- **「替換」保留今天的 hook 次數**：今天 Remove→Insert 同一格（格原本在）會跑 OnRemove 再 OnAdd（第 3 步拿掉、第 5 步當新格加上）。只取「最後一筆」會把它變成覆寫、少掉兩次 hook——那是本批沒被決定的行為改變，所以分出「替換」。這和 11-30 的四種（生成、刪除、改了、替換）同形。
- 新身分的格：bundle 那一格被後面的 Remove 拿掉 → bundle 不寫那一格（Q1＝C「含 spawn 的 bundle 裡那一格」）；被後面的 Insert 蓋過 → 照今天，第 4 步寫 bundle、第 5 步覆寫（同一個 stamp，只算一次加上）。新身分的格沒有被通知過，所以 Remove→Insert 也是「加上」，不是「替換」。
- 關係的來源格（DI-KS 31、5b）走同一條：被淨結果作廢的 Insert 不進 `attaches`；留下來的照現行 5b。
- **初始值 5a 照舊在淨結果之後跑**，規則不改：這次套用新加上的請求格會補它的目標格，目標格已經在就不動。所以「格原本有 T、同一窗 Insert 一個新的請求格 R（宣告 R→T）、再 Remove(T)」→ 第 3 步拿掉 T、5a 又補回 T 的初始值（OnRemove、OnAdd 各一次）。這和今天相同，不是本批造成的；照記錄先後看，T 應該不在。要改就是改初始值的規則（Q2 只定了「淨結果為零的格不補」），不在本卡（第 10 節第 7 點；登記〈後續小事〉）。

### 5.4 生成拒絕 F-13 的範圍（決策頁 9.4；要使用者看的三種情境）

**前提更正**：現行的「id 還活著」看的是**這次套用的第 2 步之後**（`World.cpp:1122`），不是窗開始時。本批改成**照記錄先後走到那一筆時**（E3）。

**判定順序**（同一個 id）：

1. **落在配發器的範圍**（只對 `SpawnWithId`）：照舊先判、先丟，不進走法。
2. **兩個以上的記錄者**（扣掉第 1 項之後）：**照舊全部丟掉**，理由照現行程式（第 2 步之後活著 → `IdAlive`，第 0 步生成過的 → `IdSpawnedTwice`；否則 `IdSpawnedTwice`、帶另一個記錄者），不進走法；這個 id 的 Despawn 照舊在走法裡。結果不看位置，不看登記順序。
3. **一個記錄者**：照 E1～E5 走。走到一筆 Spawn 時 id 活著：那個身分是這個同步點生成的（這次套用接受的，或第 0 步生成、仍活著）→ `IdSpawnedTwice`，帶那筆生成的記錄者；否則 → `IdAlive`。

拒絕的紀錄照舊在第 4 步寫、同一個 id 依 (planPos, recSeq) 的先後；明細的形狀（`v8-arch-gyo2-spawn-reject-detail-shape-approved`）不變。

**N1．舊 id，同一個記錄者先 Spawn 再 Despawn：那筆 Spawn 留不留 `IdAlive` 紀錄？**
- A（推薦，Fable 的看法相同）：留。照記錄先後走，那一筆就是「往活著的 id 生成」，正是使用者 11-15 要查得到的那種內部錯誤（「拒絕的話，需要明確給出理由，否則內部有bug沒發查」）。
- B：不留（當成被後面的 Despawn 作廢）。代價：把今天查得到的訊號吃掉。
- 和情形 3（新 id 的幽靈）分開：新 id 先生成再刪除是正當用法（投射物），不留紀錄（E5）。

**N2．使用者 11-15 的「同一個記錄者留第一筆」（HANDOFF `:83`）：比較範圍改成「這個 id 最後一筆 Despawn 之後的 Spawn」。**
- 這是走法直接推出的結果（規則 3）：Despawn 把前面的新身分變成幽靈，之後的第一筆 Spawn 才是留下來的。例：新 id X，同一個 System 依序 Spawn{a}、Despawn、Spawn{b} → 今天 X 帶 {a}、{b} 記 `IdSpawnedTwice`；本批之後 X 帶 {b}、沒有拒絕紀錄。
- 沒有 Despawn 夾在中間時結果不變（`SpawnRejectTests.cpp:390`、`:484`）。
- 這是**補充** 11-15 的決定，不是推翻；HANDOFF 要寫成「補充 `-spawn-reject-duplicate-same-recorder-first`」。要使用者確認這個寫法。

**N3．兩個記錄者，其中一個先刪再生（A：Spawn(X)；B：Despawn(X)、Spawn(X)）。**
- A（推薦，Fable 的建議；本卡複核同意）：**照舊全丟**（判定順序第 2 項）。`SpawnRejectTests.cpp:435`、`:899`、`:988`、`:1050` 的判定都不變。理由：使用者 11-15 選「不同全丟」，正是為了不讓 World 依賴兩個不衝突 System 的登記順序（B-1）。
- B：照位置判（只比最後一筆 Despawn 之後的 Spawn）。代價：A 在前 → X 存在；B 在前 → X 不存在（兩個記錄者撞號）。兩個 bundle 不相交時兩個 System 不衝突、不列 TieBreaks——把 `:83` 拿掉的 B-1 帶回來。
- 本卡複核的一點：選 A 時，B 的 Despawn 仍在走法裡；X 是舊 id 時第 2 步照舊刪掉它，結果「X 不存在、兩筆都丟」，和今天相同。

### 5.5 連帶刪除與關係：本批不改

**為什麼第 2 步可以不動**：舊身分只在「它有一筆 Despawn 紀錄」時被刪（E2：走到第一筆 Despawn 時，舊身分一定還活著——它之前的 Spawn 都因為活著被拒，E3）。所以第 2 步要刪的集合和今天完全一樣；連帶刪除（`:982`～`:1045`）、Detach、`rewired`（`:960`～`:969`）的輸入不變。

**本卡自己判的兩點**（都是為了不碰 DI-KS 32 與關係批 Q3）：

- **連帶刪除沒有記錄位置**（E1 的例外）：被連帶刪除、自己沒有 Despawn 紀錄的實體，在走法裡視同這次套用一開始就不存在——和今天相同（今天第 2 步整個在生成之前）。例：父 P 被刪、子 C 被連帶刪除，同一窗用 `SpawnWithId(C)` 重新生成 C → 照舊接受。要讓連帶刪除有位置（照 P 的 Despawn 那一筆的位置），得在走法之前預先展開連帶刪除，等於重寫第 2 步的展開，碰到停止條件。
- **`rewired` 照舊從每一筆紀錄算**（`:963`～`:968`），不改成從淨結果算。兩者只在一種邊角不同：來源格原本指向 H，同一窗先 Insert 指向 H2、再 Insert 指回 H。今天這個來源算「換過目標」，H 被刪時不跟著刪；改成淨結果算，它會跟著 H 被刪。這是關係批 Q3 的範圍，本批不碰，結果和今天相同。

**N4．關係的目標是同一次套用的幽靈（決策頁 9.5 第 1 點）**。同一窗生成 Y、生成 C（帶 `ChildOf(Y)`）、刪除 Y，三者都是新 id。
- A（推薦，本卡）：照現行 5b。Y 不存在；C 的關係在 5b 因為目標不在被拒（`World.cpp:1249`～`:1256`），留一筆 `RejectedRelationship`，C 自己留下、沒有父。這和今天「Y 是舊實體、同一窗被刪、同一窗生成的 C 指向它」的結果相同，所以不是本批新造的缺口（從程式讀出，未確認；實作時寫測試釘住）。
- B：讓 C 跟著 Y 消失（Bevy 的結果：`ChildOf` 的 `OnTargetDespawn::Despawn`，`Relationship.hpp:197`）。要讓「這次套用才建立的關係」也參與連帶刪除，改第 2 步的展開（`World.cpp:955`～`:1045`）＝重開 DI-KS 32，碰停止條件；而且舊 Y 的同形情形也要一起改，否則兩條規則。估 +1.5～2.5 天，不在本卡。
- C：本卡做 A，另開一張研究或任務卡處理「這次套用建立的關係與連帶刪除」。
- 遊戲上的後果：投射物 Y 帶尾跡子實體 C，同一步生成、同一步命中 → A 之下 C 留下來變孤兒（每一筆都有 `RejectedRelationship` 可查）。今天則是 Y 和 C 都活著。**投射物尾跡、怪物部位的子實體是接下來的功能**，所以推薦「A＋C」：本卡不碰，並在〈後續小事〉登記，觸發條件寫成「第一個在同一步生成帶子實體的實體、又可能同一步刪掉它的功能開卡之前」。

### 5.6 決策頁 9.5 的另外兩件

- **第 2 點：Insert(X)→Despawn(X)→Spawn(X)**（舊 id X，同一次套用）。照 E2，那筆 Insert 屬於舊身分，跟著舊身分作廢，**不落在新的 X 上**（今天會落在新的 X 上：第 5 步在第 4 步之後；從 `:1167`～`:1232` 讀出，沒有測試）。不計入 `DroppedMissingEntity`（第 5.7 節）。
- **第 3 點：GroundItems 的 Split**（`games/object_fps_pvp/src/world/GroundItems.cpp:454`～`:456` 生成新的一疊，帶 `ItemIn`；`:444`～`:449` 整疊併走時刪除）。本批之後自動變成「不存在」（幽靈；它的 `ItemIn` 不進 5b，不碰關係）；步尾的 `Stack` 補寫照舊因 `step.counts.erase`（`:447`）不發生（`:586`～`:588`）。遊戲層不改。照規矩的 Client 拿不到新 id，走不走得到未確認；本卡不加遊戲測試，Kernel 層的同形由新案例守（第 7.1 節 E-3）。


### 5.7 `DroppedMissingEntity` 的計數

- 計：Insert 走到時實體不存在（E4）。包含「Despawn 之後的 Insert」（今天也計，`WorldTests.cpp:541`）、「id 從沒存在過」（`SpawnRejectTests.cpp:670`）、**「先 Insert、後 Spawn 同一個新 id」**（今天 Insert 會落在生成的實體上，本批之後丟棄並計數——第 10 節第 3 點）。
- 不計：Insert 之後被同一個身分的 Despawn 作廢（「先加後刪」）。今天這種會計（第 2 步先刪、第 5 步找不到）；本批之後它和「先加後拿」同類，是淨結果，不是「找不到實體」。
- 既有的六個計數案（`HookFlushTests.cpp:749`、`ExecutorTests.cpp:1083`、`SpawnRejectTests.cpp:670`、`WorldTests.cpp:541`、`NestedRunTests.cpp:374`、`ImmediateChangeTests.cpp:565`）都是「刪除在前、不同的套用、或當場改的單筆」，讀起來判定不變（未執行）。

### 5.8 決定性、指紋、摘要、回滾、複製

- **決定性**：走法只依 (planPos, recSeq)（全序，P10）與第 2 步之前的狀態。三平台相同。
- **`World::Summary`**：格式不變（版本 5）。值只在今天會出雙重狀態或生成勝出的情形不同。J-32 的 golden（`WorldTests.cpp:519`）的劇本沒有先加後拿、先生後刪，讀起來不變（未執行）。
- **權威的一致性指紋**：照 F-12 的前例，`ServerAuthorityStrategy.cpp:255` 的 `kConsistencyVersion` 從 1 加到 2，讓兩端 Kernel 套用語意不同時看得出來。沒有固定值的測試（`git grep` 過）。
- **回滾**：`Restore` 對一個實體只產生「Despawn」或「Spawn＋Insert」或「Insert／Remove」，一格一筆（`Params.hpp:1285`～`:1313`、`:941`～`:970`）；淨結果和今天相同。R-2 不受影響。
- **複製**：Client 端用 `ExclusiveWorld` 當場改（一次一筆），不受影響。伺服器端送的是狀態與 stamp：幽靈與「先加後拿」的格不留 stamp、不會被送——和 11-30「先生再刪不送」一致。

### 5.9 已知限制（查證一第二層＝A，LIM-10 草稿在第 6.6 節）

Despawn 不產生衝突邊（`Params.hpp:717`～`:729`；K.3 第 4 項）。所以兩個沒寫先後的 System，一個記 Despawn(X)、另一個記同一個 X 的其他紀錄時，兩者的先後由登記順序決定，而且**不列在 TieBreaks**。本批之後結果會因此不同的情形：

| 情形 | 今天 | 本批之後 |
|---|---|---|
| A 只 Spawn(X)、B 只 Despawn(X)（使用者核准的那一種） | 不論先後都相同 | B 在前：替換或存在；A 在前：舊 id 不存在（`IdAlive`）、新 id 不存在（幽靈） |
| A 記 Insert(X, c)、B 記 Despawn(X)、`SpawnWithId(X)`（重新加入），c 不在 B 的 bundle 型別裡（在的話兩者衝突、列 TieBreaks） | 不論先後，Insert 都落在新的 X | A 在前：Insert 作廢；B 在前：落在新的 X |
| A 記 Insert(X)、B 只記 Despawn(X)（舊 X） | 不論先後：X 不在，計 `DroppedMissingEntity` 一次 | X 都不在（摘要相同）；只有計數不同：A 在前不計（先加後刪，第 5.7 節）、B 在前計一次 |

第二、三列是同一個原因（Despawn 沒有衝突邊）帶出的，使用者核准時看的是第一列；本卡把它們併進同一條限制，不另外加衝突邊（理由同 P5）。第三列只影響診斷計數，不影響 World。

另有一種不是 Despawn 造成、但形狀相同的：A 記 Insert(Y, c)、B 記 `SpawnWithId(Y)`、c 不在 B 的 bundle 型別裡。兩者不衝突，A 在前時 Insert 丟棄（E4）、B 在前時落在 Y。今天 `games/`、`engine/modules/` 沒有延後的 `SpawnWithId`（`git grep` 過），沒有實例。一併寫進 LIM-10。

**走得到的條件**（三種都一樣）：另一個 System 要先知道 X（或 Y）的 id。配發器配的 id 只有生成者當場拿得到，要交給別人得經 `Message` 或 Resource；`SpawnWithId` 的 id 來自外部資料。

### 5.10 實作形狀

- 在 `phase` 裡，第 2 步之前記下「有 Spawn／Insert／Remove 紀錄的 id 在第 2 步之前活不活著」；第 2 步照舊；第 2 步之後加一段**淨化**：照 (entity, planPos, recSeq) 排序這次套用的 Spawn／Despawn／Insert／Remove，逐個 id 照第 5.2～5.4 節走，產出四樣：第 3 步要拿掉的格、第 4 步要接受的生成（bundle 要略過的格）與要記的拒絕、第 5 步要寫的格（每格一筆）、`DroppedMissingEntity` 的增量。
- 第 3、4、5 步改成讀這四樣；第 5 步不再自己分組取最後一筆。第 5 步裡關係的處理（DI-KS 31：寫之前先判目標、覆寫舊目標時先 detach）照舊。
- 不加新的公開介面、新的診斷型別。`RejectedSpawn` 的形狀不變。
- 預估 `World.cpp` 改動約 200～300 行（淨化一段、第 3～5 步改讀）。

---

## 6. 條文與文件（草稿；最終文字在合併前核准時定）

1. **DI-KS 9**（`docs/architecture/target/kernel.zh-Hant.md:47`、`:48`）：
   - `:47` 的「每階段依 id，同鍵依 (planPos, recSeq)」後加：「每一次套用，先對每個實體與每一格照 (planPos, recSeq) 取淨結果，再分階段套用淨結果（`v8-arch-gyo2-kernel-net-result`）：同一格最後一筆是 Remove 就不寫入前面的 Insert；實體在同一次套用裡生成又刪除就不存在，不跑 hook、observer，不補初始值；刪除之前的紀錄不落在之後同 id 生成的實體上。」生成拒絕那一句改成「走到那一筆時 id 還活著」，並把「同一個記錄者留第一筆」限定為「這個 id 最後一筆 Despawn 之後」。
   - `:48`（併自 world DI 5）「對窗開始時不存在的 id 無作用」改為「對走到那一筆時不存在的 id 無作用」。
2. **spec F.2**（`docs/architecture/plans/kernel/spec.zh-Hant.md:675`～`:687`）：開頭「同一 System 內的多筆同鍵紀錄依該 System 的記錄序」改成對所有同鍵紀錄成立；第 2、4、5 步補「照淨結果」；`:687`「結果」段改寫：生成又刪除同一個新 id → 不存在；舊 id 先生再刪 → 刪除並留 `IdAlive`；先刪再生 → 替換（不變）。
3. **spec F-13**（`:732`）：判定點與「生成了兩次」的比較範圍（第 5.4 節）。
4. **spec K.3 第 4 項**（`:1209`）後半句、**第 12 項**（`:1220`）：加註「被 `v8-arch-gyo2-net-tick-as-commit`（11-30）與 `-1211-kernel-sync-net-result` 取代」，原文保留、劃線。
5. **entity-store DI 4**（`docs/architecture/entity-store.md:146`～`:150`）：「inserts to the same (entity, component) tie by (planPos, recSeq)」改為 net result 的說法（英文，照原檔），加一行 amendment 註記。
6. **限制頁**（`docs/architecture/target/limits.zh-Hant.md`）新增 **LIM-10**：第 5.9 節的三種情形；來源 P5；成本落在「另一個 System 知道 id 的寫法」；解除條件＝給 Despawn（與 `SpawnWithId` 的 bundle 以外的型別）加衝突邊，或有實例出錯；守衛：新案例 `[net-limit-…]` 只釘住「結果看登記順序」這件事本身，不擋。
7. **world 頁**（`docs/architecture/target/world.zh-Hant.md:43`）「對窗開始時不存在的 id 無作用」同第 1 項。
8. **說明頁**（`docs/architecture/target/v2/system-contract-page.zh-Hant.md:160`～`:164`）第 5 點改寫：同一個同步點裡，照記錄先後取淨結果；兩個反直覺結果拿掉；寫「先刪再生＝替換」「刪除之後的紀錄不落在新的實體」「生成又刪除的子實體的關係會被拒（第 5.5 節 N4）」。
9. **dev_log**：`docs/dev_logs/2026_12_xx_gyo2_kernel_net_result.zh-Hant.md`，隨實作同一個變更。
10. HANDOFF 由主會話記（本卡不改 HANDOFF）。

---

## 7. 測試、突變、判定的變更

### 7.1 新案例（`tests/common/kernel/NetResultTests.cpp`，標記 `[net-…]`；ctest `kernel.*`，`cpu` 標籤）

格層：
- C-1 同一個 System，格原本不在：Insert→Remove → 不在，沒有 OnAdd、OnRemove、`Add`／`Remove` observer，沒有補初始值。
- C-2 同上，格原本在：Insert(v2)→Remove → 不在，OnRemove 讀到 v1（原本的值）。
- C-3 格原本在：Remove→Insert → 在，OnRemove、OnAdd 各一次（替換）；`added` 是這個 stamp。
- C-4 格原本在：Insert→Insert → 覆寫，沒有 OnAdd（照舊）。
- C-5 跨 System 有寫先後：前 Insert、後 Remove → 不在；反過來 → 在。
- C-6 跨 System 沒寫先後（型別化）：結果跟登記順序，兩個 System 列在 TieBreaks。
- C-7 Spawn{c}→Remove(c) → 實體在、c 不在，沒有 c 的 OnAdd。
- C-8 Spawn{c:1}→Remove(c)→Insert(c:2) → c＝2，一次 OnAdd。
- C-9 關係來源格：Insert(`ChildOf`)→Remove → 目標側沒有變（stamp 不動，DI-KS 30）。
- C-10 I4 的形狀（拿掉 A、加上 B、拿掉 B、加上 A）→ 只有 A。
- C-11 **分階段仍在**：同一個 System 依序記 Insert(E1, c)、Remove(E2, c)、Despawn(E3)（三個不同的實體，記錄順序和階段順序相反）→ hook 的紀錄是 E3 的 OnRemove、E2 的 OnRemove、E1 的 OnAdd（照階段，不照記錄）。守「淨結果只收斂同一個鍵，不把套用變成逐筆」。

實體層：
- E-1～E-4 第 5.2 節四種情形（含 hook 的紀錄與 `RejectedSpawns()`）。
- E-5 刪生刪（舊 id）→ 不存在，OnRemove 一次（舊的），沒有新身分的 hook。
- E-6 生刪生（新 id、同一個記錄者）→ 帶第二筆的 bundle，沒有拒絕紀錄（N2）。
- E-7 舊 id 生刪 → `IdAlive` 一筆（N1＝A）。
- E-8 幽靈不算「這個同步點生成過」：第 0 步之後再生成同 id 不是 `IdSpawnedTwice`。
- E-9 Insert(X)→Despawn(X)→Spawn(X) → Insert 不在新 X 上、不計數（第 5.6 節）。
- E-10 Insert(Y)→Spawn(Y) → 丟棄、計數一次（第 5.7 節）。
- E-11 連帶刪除的子 C、同一窗 `SpawnWithId(C)` → 接受（第 5.5 節第一點）。
- E-12 關係目標是幽靈 → C 留下、`RejectedRelationship` 一筆（N4＝A）。
- E-13 兩個記錄者，其中一個先刪再生（N3＝A）→ 兩種登記順序 World 相同。
- E-14 hook 佇列（第 0 步）生成、這一窗刪除 → 不是幽靈：OnAdd、OnRemove 各一次（兩次套用不合併，第 5.1 節）。
- E-15 清空輪一輪之內生成又刪除 → 幽靈。
- E-16 當場改與 `Restore` 不受影響（`Restore` 放回一個有 bundle 的實體與拿掉一格，hook 次數同今天）。

限制（LIM-10，`[net-limit-…]`）：
- L-1 A 只 Spawn(X)、B 只 Despawn(X)：兩種登記順序的結果不同，`TieBreaks` 不列這一對——釘住限制本身，限制解除時改判定。

既有測試 `SpawnRejectTests.cpp:772`（`ZoneBDespawnsE`、`ZoneCSpawnsE` 兩個 System 沒寫先後、不衝突，`:285`～`:292`）：本批之後它就是 LIM-10 第一列的實例——現在的登記順序是 Despawn 在前，所以判定不變，但它守的是「登記順序剛好是這樣時的替換」。做法：判定不改，案名改成「…: recorded first by registration order, the despawn applies, then the spawn」，並在同一個變更裡把突變 `ks-s8-sync-despawn-vs-zone-c-insert-dropped` 的 `cases`（`mutations.json:5146`，現在綁舊案名）改成新案名；「先刪再生＝替換」本身改由同一個 System 的 `:346` 與 E-1 守。

### 7.2 改判定的檢證：`SkeletonTests.cpp:330`～`:348`

劇本 `RecordsBothOrders`（`:318`～`:327`）：同一個 System 依序 `spawn.New(Armor{1})`（配發器給 500）、`despawn.Entity(500)`、`Insert(1, Shield{7})`、`Remove<Shield>(1)`。

| 半 | 今天的判定 | 本批之後 |
|---|---|---|
| 前半 `:342`～`:344` | 500 活著、帶 `Armor` | 500 不存在；`RejectedSpawns()` 不變；沒有 `Armor` 的 OnAdd |
| 後半 `:345`～`:347` | 1 有 `Shield{7}` | 1 沒有 `Shield`；沒有 `Shield` 的 OnAdd、OnRemove |

案名改成「one sync point applies each entity's and each cell's net result, in record order」，`:315`～`:317` 的註解同步改。

1. **守的性質**：骨架層級的「一個同步點怎麼套用同一個 System 裡相反的兩筆紀錄」。今天守的是「分階段，不照記錄先後」（11-14 決定的驗證案）；之後守的是「照記錄先後取淨結果」（Q1＝C、Q3＝B）。
2. **放鬆的面**：「Insert 永遠贏 Remove」「Spawn 永遠贏 Despawn」不再被任何案例守——這兩條是被使用者 12-11 的決定取代的性質，不是要繼續守的。
3. **收緊的面**：多斷言「沒有 hook」（幽靈與先加後拿的格不被通知，Q2＝A 與 E5）；前半多斷言「沒有拒絕紀錄」（新 id 的幽靈不是錯誤）。
4. **放鬆的性質由誰繼續守**：分階段本身（不同的鍵照 despawn → remove → spawn → insert 的階段套用，不照記錄先後）由新案 C-11 守（記錄順序和階段順序相反，斷言 hook 照階段）；J-32 的「despawn then spawn with the same id」子案（`WorldTests.cpp:521`～`:543`）只守「despawn 依 EntityId 升冪」，記錄順序和階段順序一致，守不住分階段（敵對式檢查 S3）。「先刪再生＝替換」由同一個 System 的 `SpawnRejectTests.cpp:346` 與 E-1 守（`:772` 是 LIM-10 的實例，不拿來守，第 7.1 節末）。
5. **依據與證據位置**：HANDOFF `v8-arch-gyo2-1211-kernel-sync-net-result`（使用者原話在那一列）；決策頁第 9.2 節第 4 點（「前後兩半一次改判定，不改兩次」）。證據放主 checkout `build/evidence/v8-arch-gyo2-kernel-net-result/`（新舊判定的 diff、跑的測試名與結果、相關突變的結果）。

**實跑後若發現預期外要改判定的案例**（決策頁 5.2 第 5 點的風險）：實作第 1 步改完先跑 `kernel.*` 全部與 `object_fps_pvp` 的 world 測試；每一個預期外的改判定都停下，照上面五點寫好交主會話，核准後才改。

### 7.3 突變（D184 範圍 A；`docs/architecture/plans/kernel/scripts/mutations.json`）

- **find 落在要改的範圍的既有突變**：70 個突變（第 3 步 4、第 4 步 55、第 5 步 11，以 find 第一次出現的行歸步；去掉相同的 find 字串是 65 個，敵對式檢查的數法）。範圍 `World.cpp:1047`～`:1232`；決策頁的「18 個」只數了第 3、5 步與第 4 步寫 bundle 那幾行。實作時以改完後 find 的實際落點重數一次。逐一對照：find 字串仍在且語意相同 → 留；字串變了 → 改 find，`expect` 仍要命中原本的案例；原本守的那一行不存在了 → 退役並寫理由（退役清單放證據資料夾）。第 2 步的 35 個與 5b 以後的不動（程式不動），照 D184 不重跑。
- **新增**（前綴 `net-`，約 10 個）：格淨結果改回「Remove 先」；「替換」當成覆寫（少 OnRemove／OnAdd）；幽靈照樣生成；幽靈跑 OnAdd；Despawn 不作廢之前的格紀錄（Insert 落在新身分）；走法用窗開始時的活著（不是走到那一筆時）；兩個記錄者改成照位置；N1 不留紀錄；`DroppedMissingEntity` 把作廢的也算進去；連帶刪除的實體起點當成活著。
- **改 `cases` 的**：`ks-s8-sync-despawn-vs-zone-c-insert-dropped`（第 7.1 節末，案名改字面）。
- **〈後續小事〉第 173 列的 5 條 wrong_failure**（第 9.1 節）。
- 本機跑：新增的、改過 find 或 `cases` 的、殺它的測試被改的（`SkeletonTests.cpp` 那一案）、第 173 列的 5 條。合併前在 Linux 主機背景完整重跑一次（`docker --context gyo-linux`）。

### 7.4 受け入れ判定

1. 第 7.1 節全部案例綠；第 7.2 節的改判定照五點；沒有未經核准的改判定。
2. `kernel.*`、`authority.*`、`rollback.*`、`net.*`、`object_fps_pvp` 的 world 與 client 測試本機全綠（cpu 標籤）。
3. L1 三平台綠（linux-x64、windows-x64、macos-arm64）。
4. 突變：第 7.3 節的本機範圍全殺；Linux 完整重跑沒有新存活。
5. 設計審查（Opus／high）與純淨 Code Review（Fable／high）的指摘處理完，結論寫進合併前核准頁。

---

## 8. 子批、模型與檔位、估時（重估）

| 子批 | 內容 | 實作者 | 審查／檢證 | 估時 |
|---|---|---|---|---|
| K1 | 淨化一段、第 3～5 步改讀（第 5.10 節）；先跑既有全套看有沒有預期外的改判定；〈後續小事〉第 266 列（第 9.1 節） | Opus／high（本卡） | — | 1.75 天 |
| K2 | 第 7.1 節新案例、第 7.2 節改判定 | Opus／high | 改判定的檢證：Opus／high（本卡自己寫五點，主會話核對） | 1 天 |
| K3 | 第 7.3 節：70 個既有突變的對照與更新、約 10 個新增、本機範圍 A；〈後續小事〉第 173 列的 5 條 | Opus／high | — | 2 天 |
| K4 | 第 6 節條文與文件、dev_log、合併前核准頁 | Opus／medium | — | 0.5 天 |
| K5 | L1 三平台、Linux 完整重跑突變（背景）、設計審查、純淨 Code Review、修正一輪 | — | 設計審查 Opus／high（唯讀子 agent）；純淨 Code Review **Fable／high**（`pure-code-reviewer`，機制級，`agents/navigator.md`） | 1 天 |
| | | | **合計** | **6.25 天（範圍 5.5～7.5 天）** |

- **上段**：全部子批都在上段（Kernel 核心、DI-KS 9）。不用小模型。xhigh 本卡不預定使用；若 K1 的決定性需要局部調查，先問主會話。
- **為什麼比 2.5～4 天多**：(1) F-13 的判定改寫（第 5.4 節）——第 4 步有 55 個突變，決策頁沒數到；(2) 格層多出「替換」一種（保留 hook 次數）；(3) 實體層的計數規則、連帶刪除的起點、`Restore` 與當場改的確認；(4) 條文多了 entity-store DI 4、world 頁、LIM-10；(5) 主會話補進來的〈後續小事〉兩列（+0.75 天）。
- **時間盒子**：任一子批超過它估時的 1.5 倍，或單一問題超過 2 h，停下回報。全卡照估時 6.25 天算，超過約 9.4 天（1.5 倍）停下回報。

---

## 9. 和其他卡的關係

- **同步差分卡**（`local_2a57d7a5`，net Module 的 `Diffable`，研究頁 `research/net-sync-diff-research.zh-Hant.md` 修訂 1；它的宣告在寫，本卡沒讀到）：**沒有互相依賴的設計**。它接的是 net Module 的帳本（`PeerLedger`、`changedMask` 看 stamp）與 `Net::ApplyDiff`（System 當場寫值，不經同步點的紀錄），研究頁第 5.2 節也寫明 Kernel 不加網路專用的東西。本卡改的只是「哪些延後紀錄會被套用」：幽靈與先加後拿的格不留 stamp（不會被送，正是 11-30 的「先生再刪不送」），「替換」照舊更新 `added`（它的 `DiffHistory` 會照 replicon 的規則清歷史、送整份，和今天相同）。單向的關係：net 依賴 Kernel 的 stamp 規則，本卡不改 stamp 規則。這一段會轉給同步差分卡核對。
- **I4 卡**：Q4＝A，遊戲層不動。`OutOfReach` 那一案（`SearchTests.cpp:177`～`:208`）判定不變。
- **picking P2、shell Module、工具線**：不碰 Kernel 的套用路徑，沒有關係。

### 9.1 〈後續小事〉裡寫著「下一次動 Kernel 的批」的三列（主會話 2026-12-11 補充 brief）

| 列 | 內容 | 這次做不做 | 理由與做法 |
|---|---|---|---|
| 第 173 列 | #481 完整重跑的 5 條 wrong_failure（基點就有）：`td-adv-onremove-hooks-of-one-component-reversed`、`td-adv-onremove-only-first-hook-of-a-component`（expect 是舊值）；`obs-unregistered-silent`（SIGSEGV）；`we-j12-fetch-side-effect`、`ks-diks15-code-without-text`（macOS clang killed、Linux gcc 14 wrong_failure） | **做**（K3） | 原文就寫「下次動 kernel 突變目錄的卡」，K3 正是。前兩條先重現 `1/4` 再改 expect；`obs-unregistered-silent` 改 replace，讓突變體不取空指標，改不成就退役並寫理由；後兩條各給 1 h 查 clang／gcc 的差，查不出就照現況記下、不加 `platforms`。改 expect、`platforms` 或退役都算改判定，五點寫在證據資料夾，合併前核准頁列表。+0.5 天 |
| 第 266 列 | `RejectedSpawn` 的當場回傳值（`ImmediateOutcome::rejected`，`Executor.cpp:641`、`:654`～`:660`；`rejectedSpawns_` 在 `ApplyImmediateRecords` 跑完 hook 輪之後才比）把 hook 輪也算進去 | **做**（K1） | 和本卡的生成拒絕在同一條路上。照 KR 對 `ChildOf` 的做法（`Executor.cpp:816` 的 `relationshipsAfterChange`：變更本身套完、hook 輪之前取值），改成只看這一筆。照 AGENTS §2-5：先寫重現的失敗測試（當場生成被接受、它的 OnAdd hook 在 hook 輪生成一個活著的 id → 今天回傳值錯報 `IdAlive`），再修。+0.25 天 |
| 第 267 列 | `Detail::Relationships` 和 `Derive` 的旗標重疊（`Context.hpp:71`～`:86`：`Derive::Nothing` 與 `Relationships::Mode::Restore` 說的是同一件事） | **不做** | 拿掉其中一個要改第 2 步的 `expandLinked`（`World.cpp:973`）、`path`（`:939`～`:941`）與 Executor 的三個呼叫點；本卡宣告第 2 步不動（第 5.5 節），是為了不重開連帶刪除、不重跑第 2 步的 35 個突變。純重構併進行為變更，審查也難讀。留在〈後續小事〉，交下一張動 Kernel 的卡 |

---

## 10. 本卡自己判的（隨動工前核准，可推翻）

1. **格的「替換」**（第 5.3 節）：Remove→Insert 同一格（原本在）照舊跑 OnRemove、OnAdd。只取最後一筆會靜默改掉今天的 hook 次數，那不是本批被決定的。
2. **連帶刪除沒有記錄位置**、**`rewired` 照舊從每一筆紀錄算**（第 5.5 節）：讓第 2 步與關係批 Q3 一行不動。
3. **先 Insert、後 Spawn 同一個新 id → 丟棄並計數**（E4、第 5.7 節）：照記錄先後的直接結果（DB 的一次 commit 裡，對之後才插入的列做 UPDATE 也是零筆；Bevy 是錯誤）。保留今天「落在生成的實體上」得另寫一條「對還不存在的實體的 Insert 先掛著、等之後的生成」的特例，違反 P6。目前沒有實例（沒有延後的 `SpawnWithId` 使用者）。
4. **「先加後刪」不計入 `DroppedMissingEntity`**（第 5.7 節）。
5. **OnRemove 讀到原本的值**（C-2）：被淨結果作廢的 Insert 沒有寫過。
6. 新測試檔名、突變名、`kConsistencyVersion` 加一（決策頁 5.3 末：「實作批自己判的」）。
7. **初始值 5a 不改**（第 5.3 節末）：淨結果之後照舊補目標格，「新請求格＋拿掉目標格」時目標格被補回。登記〈後續小事〉，觸發條件：第一個依賴「拿掉被宣告補值的格」的功能。

## 11. 要使用者決定的（動工前核准時一起看）

| # | 問題 | 選項 | 推薦 |
|---|---|---|---|
| N1 | 舊 id 同一個記錄者先 Spawn 再 Despawn：那筆 Spawn 留不留 `IdAlive` 紀錄（第 5.4 節） | A 留／B 不留 | **A** |
| N2 | 11-15「同一個記錄者留第一筆」的範圍改成「最後一筆 Despawn 之後」，寫成補充 11-15 的決定（第 5.4 節） | 同意／不同意 | **同意** |
| N3 | 兩個記錄者、其中一個先刪再生（第 5.4 節） | A 照舊全丟／B 照位置判 | **A** |
| N4 | 關係的目標是同一次套用的幽靈：子實體（第 5.5 節） | A 照 5b 留下＋拒絕紀錄／B 跟著消失（重開 DI-KS 32）／C＝A＋另開卡 | **C** |
| N5 | LIM-10 的範圍：查證一第二層核准的那一列，加上同原因的兩列（第 5.9 節） | 同意併成一條／只寫核准的那一列 | **同意** |
| N6 | 估時 6.25 天（5.5～7.5 天）、子批與停止條件（第 8、12 節）、〈後續小事〉三列的處理（第 9.1 節） | 核准／調整 | — |
| N7 | 淨結果的單位是「一次套用」：巢狀 run、hook 佇列（第 0 步）、清空輪之間不合併，跨同步點的「先生再刪」照舊活著（第 5.1 節） | A 一次套用（推薦；不改 DI-KS 19、F-12）／B 一個 tick 內全部合併（要改 DI-KS 19，超出本卡、另開卡） | **A** |

第 10 節的六點不另外問；有不同意的，核准時指出即可。

## 12. 停止條件

1. 要改連帶刪除（`World.cpp:955`～`:1045`）或關係批 Q3（`:957`～`:959`、`rewired`）的規則 → 停下回報，不硬做。第 5.5 節的兩點就是為了不碰它們；N4 選 B 時本卡也不做。
2. 生成拒絕 F-13（`:1067`～`:1154`）：範圍就是第 5.4 節的判定順序與 N1～N3。實作時要改的超出這個範圍（例：明細的形狀、拒絕的理由種類、第 0 步與第 1～7 步的跨套用規則本身——「第 0 步生成、仍活著 → 後者丟」不變）→ 停下回報。E-8（第 0 步裡的幽靈不算這個同步點生成過）不是改跨套用規則，是一次套用內淨結果的後果：幽靈從沒活過，所以不進 `spawnedHere`。
3. 實跑既有測試發現預期外的改判定 → 停，照第 7.2 節五點寫好交核准。
4. 時間盒子（第 8 節）。
5. 發現某個 Module 或遊戲層依賴「Insert 贏」「生成勝出」當功能 → 停下回報（決策頁 5.2 第 5 點）。

---

## 13. 修訂 0 的敵對式檢查怎麼處理

檢查者 Opus／high（general-purpose，唯讀；只給宣告、原要求與程式），沒有 blocker，should 6、nit 7。報告原文放主 checkout `build/evidence/v8-arch-gyo2-kernel-net-result/declaration-check-r0-opus.md`。

| # | 指摘 | 處理 |
|---|---|---|
| S1 | 巢狀 run 仍是生成勝出；「一次套用」縮了使用者的「一個 tick」 | 採。第 5.1 節寫明範圍與理由，交使用者 N7 |
| S2 | 5a 會在淨結果之後補回拿掉的目標格 | 採（寫明）。今天相同、規則不改；第 5.3 節末、第 10 節第 7 點、登記後續 |
| S3 | 第 7.2 節第 4 點引用的案例守不住分階段 | 採。加 C-11；第 4 點改寫 |
| S4 | `:772` 本身是 LIM-10 的實例 | 採。不拿它守替換；改案名、寫明 |
| S5 | 改 `:772` 案名會讓 `ks-s8-…` 選不到案例 | 採。同一個變更改 `cases`（第 7.3 節） |
| S6 | LIM-10 漏了只影響計數的一種 | 採。第 5.9 節加第三列 |
| nit | 突變數 70 對 65 | 兩種數法都寫（突變 70、相異 find 65） |
| nit | 漏了 `ImmediateChangeTests.cpp:565` | 補 |
| nit | 第 5.9 節第二列漏了 bundle 型別的條件 | 補 |
| nit | Spawn{a}、Spawn{b}、Despawn 的 {b} 留不留 | E5 寫明：留 `IdSpawnedTwice` |
| nit | E-8 與停止條件 2 看似矛盾 | 第 12 節第 2 點寫明不是改跨套用規則 |
| nit | 時間盒子該用估時乘 1.5 | 改（6.25 天 × 1.5 ≈ 9.4 天） |
| nit | P7 的日期 | 寫明 11-11 定、11-14 記 |

## 修訂紀錄

- 修訂 1（2026-12-11）：敵對式檢查的處理（第 13 節）；主會話補充的〈後續小事〉三列（第 9.1 節）；N7；估時 6.25 天。
- 修訂 0（2026-12-11）：初稿。
