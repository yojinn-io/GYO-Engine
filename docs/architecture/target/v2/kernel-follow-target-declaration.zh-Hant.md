<!-- batch: old-architecture-target-v2 -->
# 事前宣告：Kernel 子實體跟著關係目標消失（`v8-arch-gyo2-kernel-follow-target`）

**修訂 5**（2026-12-14，S5 設計審查）：條件 2 分成兩種（第 3.5.3 節）。

- 設計審查（Opus／high）指出本宣告自相矛盾：第 1.2 節「每次因為目標被刪而套用 `OnTargetDespawn`，都推送一則」，與第 3.5.3 節條件 2「套用結束時不活著」。目標在同一次套用裡先被刪、再用同一個 id 生成時，第 2 步照 DI-KS 32 連帶刪掉（或拆開）的舊來源，照條件 2 的字面收不到事件。
- 照字面的後果：刪目標的若是 hook（落在第 0 步）就送、同一窗口就不送（違反 P10 第 2 條）；LIM-10 第 (1) 種在兩種登記順序下狀態相同、通知看登記順序；`Detach` 類收到 `Remove<R>` 卻沒有事件，看到新的目標活著會誤判成作者自己拿掉的（第 3.5.1 節要消除的歧義）；Bevy 的 `on_despawn`／`on_discard`（`relationship/mod.rs:307`～`:337`）與 flecs 的 OnDeleteTarget（`src/on_delete.c:51` 起）都在刪除的當下處理來源，不看 id 之後有沒有被重用。
- 主會話 2026-12-14 判 A（HANDOFF `v8-arch-gyo2-1214-505-replaced-target-notice-a`）：Kernel 在目標被銷毀的當下處理的來源（第 2、2b 步），只要 T 在這次套用裡被銷毀就送；本次才掛上的來源（新跟隨者、`Detach` 不成立）照舊「活過、結束時不活著」——後者的「結束時不活著」原本就是為了「替換後關係落在新的 T」（第 3.2 節）。理由：A 是 Q1＝C（看窗口內發生過什麼，不看順序）的直接結果，也守住 Q2＝A 的目的；不推翻已核准的決定。
- 改判定：本卡新加的 `[ktf-replacement-old-child]`（S2 補的）從「不送」改成「送」，五點在第 6.4 節。第 4.3 節的表補一列。

**修訂 4**（2026-12-13，實作開始時）：#498 合併後，F-1 與兩個測試的判定要改寫。

- **S0b（F-1）取消**：#498 在合併前已經修了 F-1（commit `84925596f`，主會話判的 B 案，HANDOFF `v8-arch-gyo2-1213-498-f1-fix-in-card`）。做法是格裡只要有一筆 Remove 就算拿掉或替換，有測試也有突變。本宣告第 5.8 節的 (b)「Remove 再 Insert 同一個目標不進 `rewired`」和 #498 的突變 `kr-net-replace-as-same` 相反，也和 `NetOf` 的規則（Remove＋Insert 算替換：先 OnRemove 再 OnAdd）不一致，所以不做。(a) 已由 `[kr-net-back-then-despawn]` 守。第 5.8 節改成只記這件事。
- **第 6.2 節補兩個改判定**：#498 為了 F-1 新加的 `[kr-net-replace-then-despawn]`，以及 `[krg-net-detach-records]` 的 once、back、replaced 三個子案。照已核准的語意（Q1＝C、Q2＝A、Q5＝A），它們要改判定；它們是在本宣告寫完之後才加的，所以碰到停止條件第 2 條。主會話 2026-12-13 判 A：照已核准的語意改判定，補進第 6.2 節，用五點檢證。不採 B（排除「拿掉後又掛回同一個要被刪的目標」）：B 會讓同一個淨結果目標，因為中間有沒有一筆 Remove 而有兩種結果，等於替 Q1＝C 開例外。
- **估時**：53 h → **50 h（43～58）**，停止的時間 80 h → **75 h**（1.5 倍）。新案 34 → 33 個，突變少 `ktf-f1-raw-records` 一條。
- 第 5.5 節的旗標名定為 `Detail::Application`（`Kind::Change`／`Kind::Restore`、`givenTargets`）。
- 本文的行號仍指修訂 2 時讀的版本。合併後的 `World.cpp` 行號已變，實作時照實際位置。

**修訂 3**（2026-12-12）：記錄使用者的決定，語意與做法和修訂 2（`52c536c3f`＋F-1 `e34bf7f85`）相同。

- 使用者 2026-12-12 選 Q2＝A、Q4＝A、Q5＝A，並核准動工（HANDOFF `v8-arch-gyo2-1212-approve-505-start`；原話「A，核准動工，下一件」，回應「要核准 Q2 A、Q4 A、Q5 A，並核准動工嗎？」）。
- 動工前核准的範圍：修訂 2 加上 F-1（`e34bf7f85`）。估時 53 h（46～61），超過 80 h 停下。
- 寫程式要等 #498 合併、主會話通知之後。

**修訂 2**（2026-12-12）：

- 使用者對修訂 1（`8ba4ffbd3`）的決定（HANDOFF `v8-arch-gyo2-1212-505-q1-c-q3-a-q2-back`）：Q1＝C、Q3＝A；Q2 退回，Despawn 類的可觀察性也要回答。
- 修訂 2 照「建立機制」的三條評估標準（P10）重寫可觀察性：新增第 3.5 節、第 4.4 節、第 5.7 節，改第 11 節。
- 修訂 2 的敵對式檢查（Opus／high）指出：第 0 步先刪目標、窗口才掛上時，會留下看不到的孤兒。為此把「存在過」的界線從「同一次套用」改成「這筆紀錄的窗口」（第 3.2 節）。這改了 Q1＝C 核准時的文字，列成 Q5 請使用者核准。檢查的處理在第 14.2 節。
- 主會話追加（#498 純淨 Code Review 的待開卡 F-1）：本卡做，寫在第 5.8 節。
- 對估時、LIM、#498 的影響在第 15 節。
- 修訂 0（`1f84e4c4c`）的敵對式檢查的處理在第 14 節。主會話補充的「待開卡清單」在第 13 節。

Owner：「任務卡」Kernel 子實體跟著關係目標消失（GYO2 重建主會話 `local_cb825af5` 開出，回報主會話）。分支 `claude/charming-moser-e88fb9`，draft PR 開向 `gyo2`；宣告與之後的實作同一條功能線、同一張 PR。

**上段**（`agents/navigator.md`）：改 Kernel 同步點的關係與連帶刪除語意，碰 Design Invariants（DI-KS 9、31、32、34）與使用者已核准的決定（KR #295 的 Q3 第 2 點、#498 的 N4）。

**程式依據**：
- `gyo2` 的 `ce40457c0`（本 worktree 修訂 0 時的 HEAD）。
- #498 分支 `claude/gyo2-kernel-net-result-449edd` 的 `43ef230b6`（還沒合併）。修訂 2 時 #498 分支已到 `cd6e12aae`，`World.cpp`、`Executor.cpp` 與 `43ef230b6` 逐字相同，只有 `NetResultTests.cpp` 多一行（敵對式檢查核對）。本卡的實作建在 #498 之上；**本文 `World.cpp`、`Executor.cpp`、`NetResultTests.cpp` 的行號一律指 #498 分支的這個版本**。其他檔案的行號指 `ce40457c0`。

**依據**：
- #498 宣告（`kernel-net-result-declaration.zh-Hant.md`，修訂 1 `b2fdeb601`）第 5.5 節 N4、第 9.1 節、第 12 節。
- HANDOFF `v8-arch-gyo2-1212-505-q1-c-q3-a-q2-back`（使用者 2026-12-12：Q1＝C、Q3＝A、Q2 退回；三條評估標準）。
- HANDOFF `v8-arch-gyo2-1212-approve-498-start`（N4：#498 照 5b 讓子實體留下＋拒絕紀錄，「跟著消失」另開卡）、`v8-arch-gyo2-1212-open-four-followup-cards`（開本卡）、`v8-arch-gyo2-1212-followup-triggers`（待開卡清單）。
- KR 宣告（`kernel-relationship-declaration.zh-Hant.md`）第 5.6 節 Q3（使用者 2026-11-23 核准）。
- 通用關係宣告（`kernel-relationship-general-declaration.zh-Hant.md`）與 DI-KS 29～34（使用者 2026-11-29 核准）。

沒有執行任何建置或測試。凡是「從程式讀出、沒有跑過」的判斷，標「未確認」。

---

## 1. 這一批做什麼

### 1.1 先用遊戲講

- **投射物和尾跡**（#498 N4 的例子）：武器 System 生成子彈 Y，再生成尾跡 C（帶 `ChildOf(Y)`）；同一步命中判定的 System 刪掉 Y。
  - #498 之後：Y 是幽靈（沒有存在過）；C 的 `ChildOf` 在 5b 因為 Y 不活著被拒，C 留下、沒有父，留一筆 `RejectedRelationship`。場上多一個沒人管的尾跡。
  - 本卡之後：C 跟著 Y 一起不存在。C 和 Y 一樣是幽靈：不生成、不跑 hook、不留拒絕紀錄。
  - 掛尾跡的遊戲程式怎麼知道：Kernel 在 C 上推送一則 `TargetDespawned<ChildOf>`（暫名，第 3.5 節），帶目標 Y。尾跡先掛好、下一步子彈才被刪時，送的是同一則事件，所以同一個 observer 兩種情形都接得到。
- **角色死的同一步拿到武器**：角色 P 是舊實體。死亡 System 刪掉 P；同一步發裝備的 System 生成武器 W（帶 `ChildOf(P)`）。
  - 今天和 #498 之後：W 留下、沒有父，留一筆紀錄（KR Q3 第 2 點，使用者 2026-11-23 核准）。
  - 本卡之後：W 跟著 P 消失，W 上推送一則 `TargetDespawned<ChildOf>`（目標 P）。只要 P 在掛上那筆紀錄的**窗口**裡活過（第 3.2 節），不論兩個 System 誰先記，也不論刪 P 的是 System、hook（落在下一個同步點的第 0 步）還是 `ExclusiveWorld` 的當場改。最後的狀態和「W 在上一步就掛好、這一步 P 被刪」相同。
- **載具被刪、角色被連帶，同一步角色拿到武器**：V 明寫 despawn，P 是 `ChildOf(V)` 被連帶刪；同一步生成 W（帶 `ChildOf(P)`）。本卡之後 W 也跟著消失（P 在窗口裡被銷毀，第 3.2 節第 1 類）。
- **容器同一步生成又刪除，物品放進去**：`ItemIn` 是 `Detach` 關係（`games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:271`，沒寫動作＝預設 `Detach`）。
  - 今天的 `gyo2`：生成勝出，容器活著，物品在容器裡（#498 宣告第 5.2 節的四種情形表）。
  - #498 之後：容器是幽靈；物品留下、沒有 `ItemIn`，留一筆 `TargetNotAlive`。
  - 本卡之後：物品留下、沒有 `ItemIn`，不留 `TargetNotAlive`。Kernel 在物品上推送一則 `TargetDespawned<ItemIn>`（目標＝容器），和「物品先放進去、下一步容器才被刪」送的是同一則（第 3.5 節）。是不是錯誤、要不要處理，由作者的 observer 決定。
- **指向一個早就不在的實體**（不變）：`ChildOf(99)`，99 在這個窗口開始前就不在、窗口裡也沒有生成它。照舊被拒、留 `TargetNotAlive`，C 留下。這是作者寫錯 id 的訊號，不能因為關係是 `Despawn` 就把 C 刪掉。

### 1.2 用機制的詞

同步點的一次套用裡，對每個（來源實體, 關係種類），取**淨結果留下的那一筆**來源格（有 insert 留下就用它，否則用留下的 spawn 的 bundle 帶的）。若它指向的目標**在這筆紀錄的窗口裡活過、套用結束時不活著**（第 3.2 節），就照那一種關係宣告的 `OnTargetDespawn` 處理來源——和目標被刪時已經掛著的來源同一條規則（DI-KS 32、34）：

- `Despawn`：來源跟著不存在。本次新生成的來源是幽靈（#498 E5 的規則）；套用前就活著的來源照 DI-KS 32 的 despawn 處理（全部 OnRemove → 銷毀，它自己的 `Despawn` 關係的來源也連帶）。被刪的來源再當成目標，重複到沒有新的為止。
- `Detach`：來源留下，那一筆關係不成立；本次新增的格不寫、不跑 hook，覆寫的格照今天拿掉（OnRemove 照跑）。不留 `RejectedRelationship`。

**告知**（第 3.5 節）：每次因為目標被刪而套用 `OnTargetDespawn`，Kernel 都在來源上推送一則 `TargetDespawned<R>`（暫名；R＝那一種關係的來源元件），帶被刪的目標。目標被刪時已經掛著的來源（DI-KS 32）和本次套用才掛上的來源，送的是同一則事件，在同一個時點送。

不看記錄先後（第 3.2 節）。目標在窗口裡從來沒活過的，照舊是 DI-KS 31 的 `TargetNotAlive`。`Restore` 不做（第 3.4 節）。

---

## 2. 前提表

| # | 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|---|
| P1 | 同步點照淨結果套用，單位是一次套用（N7）；幽靈不跑 hook、不留紀錄（Q2＝A、E5） | 使用者 2026-12-11、12-12（#498） | 新來源跟著消失時當成幽靈（第 3.3 節）；淨結果的單位不變，「活過」另用紀錄的窗口判斷（第 3.2 節，Q5） |
| P2 | 同一階段裡明寫的關係紀錄優先於連帶，「不論誰先記」（KR Q3 第 1 點） | 使用者 2026-11-23 | 本卡也不看記錄先後（第 3.2 節，Q1＝C） |
| P3 | 同一階段刪父又掛子：子活著、沒有父、留紀錄（KR Q3 第 2 點） | 使用者 2026-11-23 | 使用者 2026-12-12 選 Q1＝C，由本卡取代（HANDOFF `-505-q1-c-q3-a-q2-back`：這一點的前提「照指令先後套用」在 #498 之後不成立） |
| P4 | 每一種關係在型別上宣告 `OnTargetDespawn`（`Detach` 預設、`Despawn`），Kernel 只照宣告處理（DI-KS 34、Q6） | 使用者 2026-11-29 | 「要不要連帶」已經是作者選的策略，本卡不加新開關（第 3.1 節） |
| P5 | `Restore` 不展開連帶（DI-KS 32） | 使用者 2026-11-29 | `Restore` 不做本卡的處理（第 3.4 節） |
| P6 | 連帶刪除依深度優先前序、明寫的 despawn 之間依 EntityId（Q4、P8） | 使用者 2026-11-23 | 舊跟隨者的通知先後（第 5.3 節，Q3） |
| P7 | `EntityId` 沒有世代位元（`engine/ecs/entity_store/include/engine/entity_store/EntityId.hpp:9`） | 既有設計 | 「先刪再生＝替換」時，指向那個 id 的關係落在新身分（第 3.2 節最後一點） |
| P8 | 被別的實體的關係連帶刪除、自己沒有 Despawn 紀錄的實體，在走法裡起點是「不存在」（#498 E1 的例外） | 使用者 2026-12-12（#498 核准） | 舊跟隨者照同一個例外（第 3.3 節） |
| P9 | 誤用不加守衛；守衛只守寫明的契約 | 使用者 2026-11-21 | 不為「指向錯的 id」加檢查，只保留既有的紀錄 |
| P10 | 「建立機制」的三條評估標準：規則由作者選、Engine 只提供機制；同一窗口與跨窗口同一套語意、不設特例；只告知發生了什麼、不替作者決定 | 使用者 2026-12-12（Q2 退回） | 第 3.5 節的事件、第 11 節 Q2 的評估 |
| P11 | 一次套用裡先加後拿的格與幽靈，不跑 hook／observer（#498 Q2＝A、E5）；要觀察一次套用內的過程，正路是 `Trigger`／`Message`（DI-KS 10），不靠加元件的副作用（#498 宣告第 4 節的偏離第 1 點） | 使用者 2026-12-11 | 同一窗口不補 `Add`／`Remove`，改用專門的事件（第 3.5 節）；Q4 |
| P12 | Host 的 `World::Despawn` 不跑 hook 與 observer（`World.cpp:172` 起，`:178` 的註解） | 既有設計 | Host 路不送本卡的事件（第 3.5 節） |
| P13 | Kernel 的診斷紀錄（`RejectedRelationship` 等）只有 Host 讀得到：System 只有寫的一端 `DiagnosticsWriter`（`Params.hpp:764`），讀的一端是 `World::Diagnostics`（`World.hpp:341`） | 既有設計 | 留不留 `TargetNotAlive` 都回答不了「遊戲程式怎麼知道」（第 3.5 節） |

---

## 3. 語意（完成標準的三點）

### 3.1 哪些關係

**所有關係，依各自宣告的 `OnTargetDespawn`。** 不只 `ChildOf`。

- `ChildOf`（Kernel 內建，`Despawn`，`engine/ecs/kernel/include/engine/kernel/Relationship.hpp:197`）與作者宣告 `Despawn` 的關係：來源跟著消失。
- 作者的 `Detach` 關係（例 `ItemIn`）：關係不成立、來源留下、不留 `TargetNotAlive`（Q2）。
- 兩類都推送 `TargetDespawned<R>`（第 3.5 節）。

**「要不要連帶」是作者的選擇，而且已經有入口**：DI-KS 34 的 `OnTargetDespawn`。本卡不加第二個開關（例如「同一窗不連帶」）：Bevy、flecs 都只有一個（第 4 節），兩個開關會讓同一種關係在「上一步掛好」和「這一步才掛」時行為不同——#498 宣告第 5.5 節說的「兩條規則」。

### 3.2 只限同一次套用，還是一般的連帶刪除

**判準：目標在這筆紀錄的窗口裡活過、套用結束時不活著**（修訂 2 改；修訂 1 是「在這次套用裡存在過」，Q5）。

**紀錄的窗口**＝記錄者可能看到目標活著的期間，從這批紀錄開始記的時點，到它套用完為止：
- System 記的紀錄：這一層上一個同步點結束時起（DI-KS 19）。
- hook、observer 記的紀錄（第 0 步、清空輪、當場改的下一輪）：記它們的那次套用開始時起。

**活過、結束時不活著**是指下面任一種：

1. **窗口裡被銷毀**：窗口開始之後、這次套用結束之前被銷毀的每一個實體。
   - 不論在哪裡被銷毀：`ExclusiveWorld` 的當場改、同一個同步點的第 0 步、這次套用的第 2 步或第 2b 步。
   - 不論怎麼被銷毀：它自己的 Despawn、被別的實體的 `Despawn` 關係連帶、它是舊跟隨者、或它被舊跟隨者連帶。
   - 以「真的被銷毀」為準，不以「有沒有自己的紀錄」為準。
2. **它是這次套用的幽靈**：走法裡有一筆 Spawn 建立了它的身分，之後被 Despawn（#498 E5）。
3. **它是新跟隨者**：本卡讓它成為幽靈的（連鎖）。

窗口開始前就不活著、窗口裡也沒建立身分的目標（過期的 id、寫錯的 id、生成被拒的 id）：照舊 `TargetNotAlive`（DI-KS 31）。

**為什麼用窗口，不用「一次套用」**（P10 第 2 條）：
- 掛上的 System 記錄時看得到目標活著，紀錄本身是對的。
- Kernel 先套用哪一批（第 0 步在窗口之前；當場改在窗口中途），是 Kernel 的套用方式，不是作者寫的先後。
- 用「一次套用」當界線時，「hook 記下死亡、System 同時掛上」會留下孤兒，只有 Host 讀得到的 `TargetNotAlive`（P13）。反方向（System 掛上、hook 才記死亡）卻是跟隨並送事件。同一件事會因為 Kernel 的套用方式得到兩種結果。
- 淨結果的單位仍是一次套用（#498 N7 不變）。改的只有「目標算不算活過」的判斷範圍。

所以：
- **對「目標被刪時已經掛著的來源」**：本卡不改，照 DI-KS 32 第 2 步（含 Q3 第 1 點：本階段有拿掉或換目標紀錄的來源由那筆紀錄決定；R-1：再插入同一個目標照常連帶）。
- **對「本次套用才掛上的來源」**：本卡新增，套用同一條 DI-KS 32。
- **不看記錄先後**（Q1＝C）：「先刪目標、再掛來源」和「先掛、再刪」結果一樣。理由：
  - P2：KR Q3 已經定了同一階段的關係紀錄「不論誰先記」。
  - spec F-13 的原則：沒寫先後、不衝突的兩個 System，結果不看登記順序（#498 `World.cpp:939`～`:941` 的註解）。Despawn 沒有衝突邊（LIM-10），若照記錄先後判斷，「發裝備」和「死亡」兩個 System 沒寫先後時，武器留不留會看登記順序——等於把 LIM-10 擴大到跨實體。
  - 淨結果的讀法：一次套用的淨結果裡「W 指向 P」而且「P 被刪」，就套用 P 被刪時的規則。
- **兩個方向的例子**：
  - hook 在同步點 N 記 Despawn(P)，System 在下一個窗口掛 W：同步點 N+1 的第 0 步刪 P，窗口那次套用時 P 在窗口裡活過 → W 跟隨並送事件。
  - System 在窗口掛 W，hook 在這個同步點記 Despawn(P)：掛上那次 P 活著，關係成立；下一個同步點的第 0 步照 DI-KS 32 第 2 步連帶，也送事件。
  - 兩個方向都是跟著消失、都送同一則事件。
- **替換不算死**：同一次套用裡先刪 P、再用同一個 id 生成新的 P（#498「先刪再生＝替換」），結束時 P 活著，本次掛到 P 的關係落在新的 P（P7；和今天、#498 相同）。Bevy 有世代，會把舊身分的子一起刪；GYO 沒有世代，不做區分。

### 3.3 拒絕紀錄怎麼處理

| 情形 | 今天／#498 | 本卡之後 |
|---|---|---|
| `Despawn` 關係，目標這次存在過、結束時不在，來源是本次生成的 | 來源留下、`TargetNotAlive` 一筆 | 來源是幽靈：不生成、不跑 hook、不取 stamp、不留拒絕紀錄（#498 E5）；推送 `TargetDespawned<R>`（第 3.5 節） |
| 同上，來源套用前就活著（換到這個目標） | 來源留下、舊關係 OnRemove 後拿掉、`TargetNotAlive` 一筆 | 來源在第 2b 步照 DI-KS 32 被 despawn（全部 OnRemove → 銷毀，連帶它自己的來源）；不留 `RejectedRelationship`；推送 `TargetDespawned<R>`。它在這次套用的紀錄照 P8（#498 E1 的例外）：起點「不存在」，之後的 Insert（包括讓它跟隨的那一筆）算 `DroppedMissingEntity`，同一次的 `SpawnWithId` 照 E-11 接受（替換）。和「上一步就掛好、這一步刪目標」的結果相同 |
| `Detach` 關係，同樣的目標 | 新格：不寫、不跑 hook、`TargetNotAlive` 一筆；覆寫：OnRemove、拿掉、`TargetNotAlive` 一筆 | 格的處理同左；不留 `TargetNotAlive`，改推送 `TargetDespawned<R>`（Q2） |
| 目標在窗口裡沒活過（過期、寫錯、生成被拒） | `TargetNotAlive` | 不變 |
| 指向自己、`Displaced` | 各自的紀錄 | 不變（跟隨者已不存在，不參與 5b 的取代） |
| `Restore` 裡指向這次被刪的目標 | `TargetNotAlive`（DI-KS 32 的 `Restore` 規則） | 不變 |

`TargetNotAlive` 的意思收窄成「指向窗口裡沒活過的實體」（`Restore` 除外），作者寫錯 id 的訊號保留。目標存在過、被刪的，Kernel 照作者宣告的 `OnTargetDespawn` 處理，並推送 `TargetDespawned<R>` 告知發生了什麼（第 3.5 節）。Kernel 不把它歸為錯誤，也不把它歸為「沒事」；作者要不要當成錯誤，由他的 observer 決定（P10 第 3 條）。

### 3.4 套用的路

| 路 | 本卡 |
|---|---|
| 同步點的每次套用（第 0 步、窗口、清空輪的每一輪） | 做（都走 `World::ApplySync` 的同一段 `phase`，`Relationships::Mode::Change`） |
| `ExclusiveWorld` 的當場改 | 變更本身只有一筆紀錄（`Executor.cpp:646`～`:650`），一次套用裡不會「掛上又刪目標」；它觸發的 hook 輪走上一列。當場刪的實體進銷毀紀錄，之後在同一個窗口套用、指向它的紀錄照第 3.2 節第 1 類跟隨。當場刪一個有來源的實體時，照 DI-KS 32 連帶並送事件（第 3.5.3 節） |
| `Restore` | 不做（P5：`Restore` 給的是整個活著的集合，不展開） |
| Host 的 `World::Insert`／`Despawn` | 不變（一次放一格，沒有「這次套用」） |
| 網路 Module 的 Client 端 | 跟隨的語意不受影響：寫來源走當場改，一次一筆，先查目標活著（`engine/modules/net/src/Replication.cpp:1307`～`:1330`）；伺服器的淨結果裡跟隨者已經不在。**事件會不同**：刪除也走當場改（`:1419` 的 `world` 是 `ReplicaWorld`＝`ExclusiveWorld<>`，`engine/modules/net/include/engine/net/Replication.hpp:60`；修訂 1 誤寫成 Host 路），所以 Client 也會送 `TargetDespawned<R>`，但送的集合和伺服器不同（第 15.2 節 LIM-11） |

### 3.5 作者怎麼觀察（修訂 2）

#### 3.5.1 修訂 1 之下看不看得到

| 情形 | 跨窗口（先掛好，下一次套用才刪目標；既有 DI-KS 32） | 同一窗口（修訂 1） |
|---|---|---|
| `Detach` 來源，新格 | 來源上的 `Remove<R>` observer、OnRemove hook | **什麼都沒有** |
| `Detach` 來源，覆寫舊格（換到被刪的目標） | 同上 | 舊目標那一格的 `Remove<R>`、OnRemove；「新目標被刪、所以沒掛上」**沒有** |
| `Despawn` 來源，套用前就活著 | 每一格的 `Remove<T>`、OnRemove | 同左（第 2b 步照 DI-KS 32） |
| `Despawn` 來源，本次生成 | 上一次套用生成時有 `Add<T>`，這一次每一格 `Remove<T>` | **什麼都沒有**（幽靈） |

結論有三點：

- 同一窗口時，新格和新來源，遊戲程式都看不到。
- 跨窗口時也只是「間接」看得到：`Remove<R>` 說的是「這一格離開了」，不說「目標被刪、Kernel 照宣告處理了」。observer 要自己查目標還活不活著，才分得出是被拆開還是作者自己拿掉。
- Q2 原本的 B（照舊留 `TargetNotAlive`）也回答不了這個問題：診斷紀錄只有 Host 讀得到（P13），遊戲的 System 讀不到。

#### 3.5.2 不採用的做法：在同一窗口補 `Add`／`Remove`（Bevy 的方式）

Bevy 的 commands 一筆一筆套用，中間狀態真的存在，所以兩種先後都看得到：

- 先掛、再刪：目標被刪時，`RelationshipTarget::on_discard` 對每個來源 `try_remove::<Self::Relationship>()`（`relationship/mod.rs:307`～`:325`），來源上發 `Remove<R>`。`linked_spawn` 時由 `on_despawn` 刪來源（`:332`～`:337`）。
- 先刪、再掛：來源的 `on_insert` 照樣跑（`Add`、`Insert` 的 observer 也跑），找不到目標，警告後 `remove::<Self>()`（`:206`～`:214`），接著發 `Remove<R>`。

Bevy 的「一致」來自格的生命週期事件。GYO 不照搬，理由有三點：

- #498 Q2＝A 已經拿掉一次套用裡的中間狀態（P11）。只在這裡補 `Add`／`Remove`，等於在淨結果的規則上開特例，違反 P10 第 2 條。
- `Add<T>` 保證格存在（`Params.hpp:172`～`:177`）。補發時，hook 會看到一格指向已經不在的目標的關係，違反 DI-KS 31「關係的目標活著」。
- 幽靈目標 Y 沒有身分，來源沒有東西可以先掛上去。

這是第 11 節 Q2 的選項 C。

#### 3.5.3 方案：`TargetDespawned<R>`（暫名）

**是什麼**：Kernel 自己推送的事件（DI-KS 10）。

- 和 `Add<T>`、`Remove<T>` 一樣是 Kernel 自己的、不登記事件型別。
- 時點不同：`Add`／`Remove` 在 phase 裡當場跑（`World.cpp:739`、`:749`）；本事件在推送式事件那一步跑，和 `Commands::Trigger` 同一個時點。
- R 是那一種關係的來源元件型別（`ChildOf`、`ItemIn`）。
- 用 `Registrar::Observer<TargetDespawned<R>, Fn>` 觀察，用 `On<TargetDespawned<R>>` 讀。`Target()` 是來源實體；另有一個成員回傳被刪的目標 id（名字照同組 API 的寫法，實作時定）。
- R 不是關係的來源元件時，編譯期就擋。照 `PropagateAlong` 用的 `kRelationshipSource` 的 `static_assert`（`Registry.hpp:283`～`:290`）。

**送的集合（一條規則，用套用結束時的結果定義）**：每次套用結束時，對每個（來源身分 S, 關係種類 R）最多送一則。條件全部成立才送：

1. **S 的 R 在這次套用的目標是 T**：
   - 淨結果裡 S 有 R 的紀錄時，取那一筆。淨結果是拿掉的，沒有目標，不送。
   - 沒有紀錄時，取套用當下 S 的格。S 在第 2、2b 步被銷毀時，取銷毀前的格。
2. **T 被刪了**（修訂 5 分成兩種）：
   - Kernel 在 T 被銷毀的當下處理的來源（第 2、2b 步的連帶與拆開）：T 在這次套用裡被銷毀。之後同一個 id 有沒有再生成都不看（Bevy `on_despawn`／`on_discard`、flecs OnDeleteTarget）。
   - 本次才掛上的來源（新跟隨者、`Detach` 不成立）：T 在紀錄的窗口裡活過、套用結束時不活著（第 3.2 節；再生成的 T 接住這個來源，不送）。
3. **S 不是被它自己的紀錄刪掉的**：S 的淨結果不是作者明寫的 Despawn。理由和 KR Q3 第 1 點相同：結果由紀錄決定，不是由動作決定；明寫刪 S 的 System 知道 S 的下場。被別的實體連帶刪的（#498 E1 的例外，S 沒有自己的紀錄）照送。

這條規則同時涵蓋：

| 情形 | 送不送 |
|---|---|
| 跨窗口：目標被刪時已經掛著的來源（DI-KS 32 第 2 步；連帶的連帶也算，各帶自己的目標） | 送 |
| 第 2b 步的舊跟隨者 | 送 |
| 新跟隨者（幽靈） | 送 |
| 同一窗口的 `Detach`：新格不寫，或覆寫的格被拿掉、新的那一筆不成立 | 送 |
| R-1：舊格指向 P，同一次又 `Insert` 同一個 P，P 被刪 | 一則（同一個（S, R）） |
| S 同時有 `ChildOf(Y)` 和 `ItemIn(Z)`，Y、Z 都被刪 | 兩則，不看 Y、Z 的 EntityId 大小 |
| S 自己被明寫刪、它的父也被刪 | 不送，不看兩者的 EntityId 大小 |

**和展開的先後無關**：第 2 步展開的先後只決定「誰在什麼時候被銷毀」。送不送由上面三個條件決定。實作時從四處（第 5.7 節）收集候選，再照條件算出集合。這是用集合定義的規則，不是事後去重。

**不送的情形**：

| 情形 | 理由 |
|---|---|
| 目標在窗口裡沒活過（`TargetNotAlive`） | 不是目標被刪 |
| `SelfReference`、`Displaced` | 不是目標被刪 |
| `Restore` | 不展開（P5）；第 2 步把 `Despawn` 類的來源當成 `Detach` 拆開時（`World.cpp:1235`）也不收集 |
| Host 路 | 不跑任何 hook 與 observer（P12） |
| 作者明寫的拿掉或換目標 | 由那筆紀錄決定，不是動作套用的（KR Q3 第 1 點；條件 1） |
| S 被自己的紀錄刪掉 | 條件 3 |

**內容**：只帶被刪的目標。

- 不帶「動作」：動作是 R 的型別宣告，observer 已經知道。
- 不帶「格原本在不在」：格原本在時，同一個來源上會先有 `Remove<R>`。
- 照「交控制權時做最小版本」，不多給。

**時點與先後**：

- 在推送式事件那一步送（DI-KS 9 的最後一步；`World.cpp:1499`～`:1512` 的 `deliver`）：resource 之後，排在 `Commands::Trigger` 的事件前面。
  - 同步點有兩次套用（第 0 步、窗口），`deliver` 只在兩次都套用完後跑一次（`:1528`～`:1533`）。所以先送第 0 步的，再送窗口的。
  - 當場改的套用：`phase` 之後立刻 `deliver`（`:1516`～`:1519`）。清空輪、當場改的每一輪各呼叫一次 `ApplySync`（`Executor.cpp:412`、`:462`、`:808`、`:859`、`:934`），每一輪各送各的。
- 每次套用內，依（來源的 EntityId, 關係表的順序）排序。
- **送的時候看到的是整個同步點（或當場改那一輪）套用完的結果**：
  - `Despawn` 類的來源，以及 `Detach` 類的目標，在被跟隨的那一刻都不在了。
  - 但同一個同步點後面的套用可能用同一個 id 再生成（P7 沒有世代，例 `ktf-old-follower-respawn`），或把 `Detach` 的來源重新掛上。
  - 所以事件說的是「那次套用發生了什麼」。observer 不要從送出時「目標活不活著」反推；這一點跨窗口和同一窗口相同。
- observer 記的變更照 hook 的規則，進下一窗（DI-KS 9）。
- 目標或來源不活著的事件，在 GYO 不是新的形狀：`Commands::Trigger` 的目標到同步點時也可能已經不在，`RunObservers` 不查目標活著（`World.cpp:756`～`:813`）。

**成本**：登記時算出哪些關係種類有這個事件的 observer。沒有的種類不收集、不排序、不送；有的種類，每則事件掃一次 observer 表（和 `Remove<T>` 相同）。

#### 3.5.4 Despawn 類：作者看不看得到被連帶刪除的來源

| 來源 | 格的事件（既有） | `TargetDespawned<R>`（本卡） |
|---|---|---|
| 套用前就活著，被連帶刪（跨窗口、舊跟隨者） | 每一格的 `Remove<T>`、OnRemove；這時讀得到整個實體 | 有 |
| 本次生成，跟著消失（新跟隨者＝幽靈） | 沒有（P11，和幽靈目標一樣）；讀不到任何格 | 有；`Target()` 是一個從沒活過的 id |

所以作者看得到「被連帶刪了」這件事，兩種情形都靠同一則事件；但能讀到的內容不同。跨窗口時在 `Remove<T>` 裡讀得到整個實體，同一窗口的幽靈什麼都讀不到。

幽靈目標 Y 本身不送事件。分界在「誰決定的」：

- Y 的生成和刪除，都是作者自己記下的紀錄，在淨結果裡互相抵銷（#498）。
- C 的消失是 Kernel 照作者的宣告、跨實體替作者套用的後果，沒有任何一筆紀錄寫了「刪 C」。

Kernel 告知的是「它照宣告替作者做了什麼」，不是「哪些實體沒有存在過」。

這條分界不消除下面的事實（Q4 交使用者判斷）：

- 生成 Y 的 System 和刪 Y 的 System 可以是不同的兩個（第 1.1 節的武器和命中）。生成 Y 的那一個同樣不知道 Y 的下場，結構和 C 相同。
- 跨窗口時，Y 有 `Add`、`Remove`；同一窗口時，Y 什麼都沒有。使用者對 Q2 說的「跨窗口看得到、同一窗口看不到」，字面上同樣套得到 Y。

#### 3.5.5 對照三條評估標準（P10）

1. **規則由作者選**：
   - 跟不跟隨，作者已經用 `OnTargetDespawn` 選了。
   - 要不要觀察、觀察到之後當成錯誤、重掛還是補一個特效，由作者的 observer 決定。
   - Kernel 不加開關，也不學 flecs 的 `Panic`（`src/commands.c:918`～`:920`）。要當成錯誤的作者，在 observer 裡回傳 Err 就行。
2. **同一套語意**：
   - 一條規則（第 3.5.3 節的三個條件）涵蓋跨窗口和同一窗口，也涵蓋第 0 步、當場改這類 Kernel 的套用方式（第 3.2 節）。同一個 observer 都接得到。
   - 剩下的差別，都來自 #498 的淨結果規則（P11），不是本卡開的特例：
     - 格的 `Add`／`Remove` 有沒有。
     - 被連帶刪的來源讀不讀得到內容（第 3.5.4 節）。
     - 幽靈目標 Y 本身沒有通知（Q4）。
3. **只告知**：事件只帶「哪個來源、哪一種關係、哪個目標被刪」。不叫錯誤、不分等級、不決定怎麼處理。`TargetNotAlive` 留給「目標在窗口裡沒活過」這個寫錯 id 的訊號。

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
| 同一次套用，先掛、再刪目標（`Detach` 類） | 拆開（`on_discard`），無警告 | 拆開 | 拆開、不留紀錄、推送 `TargetDespawned<R>` |
| 同一次套用，先刪目標、再掛（`Detach` 類） | 警告、拿掉關係 | 丟掉 id（非批次的路計 `discard_count`） | **拆開、不留紀錄、推送 `TargetDespawned<R>`（偏離 Bevy 第 2 點，Q2）** |
| 目標被刪、同一次套用又用同一個 id 生成，目標被刪時已經掛著的來源（修訂 5） | `on_despawn`／`on_discard` 當下處理（`relationship/mod.rs:307`～`:337`），不看 id 之後 | OnDeleteTarget 當下處理 | 照動作處理、推送 `TargetDespawned<R>`（＝兩家） |

- **偏離 Bevy 第 1 點**（`Despawn` 類先刪再掛）。衝突點：GYO 的同步點分階段（despawn 在 spawn、insert 之前，DI-KS 9），本來就沒有 Bevy 的指令先後；KR Q3 已經在同一階段選了「不論誰先記」。要照 Bevy 得把跨實體的記錄位置帶進判斷，並把 LIM-10 擴大到跨實體（第 3.2 節）。膠水：0——從 Bevy 搬來的程式若依賴「先刪再掛會留下孤兒」，那是依賴警告路徑，不是正路；正路是先拆、或刪除後隔一個同步點再掛。
- **偏離 Bevy 第 2 點**（`Detach` 類先刪再掛，Q2）。衝突點同上（不看先後）。Bevy 在這裡給的是 log 的警告（遊戲程式讀不到）和一對 `Add`／`Remove`；GYO 給的是 `TargetDespawned<R>`（第 3.5 節、第 4.4 節）。訊號沒有少，只是換成遊戲程式讀得到的形式。
- **不跟 flecs 的一點**（目標早就不在）：GYO 沒有世代（P7），過期 id 和寫錯的 id 分不開；連帶刪除會讓寫錯 id 的實體默默消失，失去 DI-KS 31 的訊號。Bevy 也不刪。

### 4.4 可觀察性（修訂 2）

| 情形 | Bevy | flecs | GYO 修訂 2 |
|---|---|---|---|
| 先掛好，之後刪目標（`Detach` 類） | 來源上 `Remove<R>`（`RelationshipTarget::on_discard`，`relationship/mod.rs:307`～`:325`） | 來源上 pair 的 OnRemove observer | `Remove<R>`＋`TargetDespawned<R>` |
| 同一批，先刪目標、再掛（`Detach` 類） | `Add`／`Insert`，然後 `Remove<R>`；log 警告（`:206`～`:214`） | 不出聲：只丟掉 id、跳過那筆命令（`src/commands.c:921`～`:924`、`:1032`～`:1035`）；批次的路不計數，非批次的路計 `discard_count`（`:1405`～`:1416`） | `TargetDespawned<R>`（沒有 `Add`／`Remove`，P11） |
| `Despawn` 類，舊來源被連帶刪 | 來源每一格的 `Despawn`、`Remove` observer（`on_despawn`，`:332`～`:337`） | 每一格的 OnRemove observer | 每一格的 `Remove<T>`＋`TargetDespawned<R>` |
| `Despawn` 類，同一批生成的來源 | 先 `Add`，之後 `Despawn`、`Remove`（一筆一筆套用） | 命令批次合併時刪掉實體，它這一批的元件沒加上，沒有 OnAdd、OnRemove（`:1038`～`:1043`；從程式讀出，未確認） | 幽靈：沒有格的事件；`TargetDespawned<R>` |
| 目標早就不在（寫錯的 id） | 同「先刪再掛」 | `Delete`：刪來源；其他：不出聲 | `TargetNotAlive`（Host 讀），沒有事件 |

- **偏離 Bevy**：GYO 多一種 Kernel 推送的事件。Bevy 沒有「因為目標被刪」的專門事件，作者從格的生命週期事件推斷。
  - 衝突點：GYO 的淨結果（#498 Q2＝A，P11）把一次套用裡的中間狀態拿掉了，Bevy 靠中間狀態做到的可觀察性要另外補。
  - 膠水：一個新的推送事件種類，估約 160 行。
    - Kernel：`Params.hpp` 的型別與 `On` 的讀法、`Registry.hpp`／`Registry.cpp` 的登記、`World.cpp` 的收集、條件與送出、錯誤訊息。
    - `ObserverTrigger` 多一個值，牽動 `engine/modules/world_inspection/src/Snapshot.cpp:73`～`:79`、`:457`（第 5.7 節）。
    - 不另寫一套 observer 的執行路徑，走 `RunObservers`。
  - 從 Bevy 搬來「用 `Remove<ChildOf>` 推斷父被刪」的寫法，跨窗口照樣能用；同一窗口要改聽 `TargetDespawned<R>`。這是 #498 已經寫下的差別（#498 宣告第 4 節的偏離第 1 點），不是本卡新增的。
- **不跟 flecs**：flecs 的 `Remove` 動作在同一批裡不出聲（只有命令統計），違反 P10 第 3 條「告知發生了什麼」。flecs 的 `Panic` 是讓作者把這種情形宣告成錯誤；GYO 不加，作者在 observer 裡自己決定（第 3.5.5 節）。

---

## 5. 做法

### 5.1 位置

全部在 `World::ApplySync` 的 `phase` lambda（#498 分支 `World.cpp:1080` 起），加上 `NetOf`（`:907`～`:1056`）與 `deliver`（`:1503`）。公開 API 只加第 5.7 節的事件（`Params.hpp`、`Registry.cpp`）；私有簽名只在第 5.5 節的旗標整理動。

### 5.2 步驟

第 2 步與 #498 的淨結果之後、第 3 步之前，加一段「跟隨」：

1. **銷毀紀錄與窗口**（修訂 2 改）：
   - World 留一份銷毀紀錄：每銷毀一個實體，記（id, 遞增序號）。同步點的套用、當場改都記。記的地方是銷毀實體的那一處（`World.cpp:1222` 的 `entities_.erase`；當場改走同一段 `phase`）。
   - 每一批紀錄（一層的窗口、一條 hook 佇列）記下它開始記錄時的序號（第 3.2 節的窗口開始點）。
   - 套用一批時，X＝銷毀紀錄裡序號不小於該批開始點的 id。第 2 步、2b 步新銷毀的也在裡面。
   - 每次 `Run` 結束時，hook 佇列與窗口都是空的（DI-KS 9），銷毀紀錄清空；`Restore` 時也清空。
   - 把第 2 步的展開迴圈抽成函式（輸入：根；行為不變），第 2b 步用同一個。
2. **淨結果與幽靈**：跑 `NetOf`。`NetOf` 多輸出幽靈的 id（走法裡建立過身分、最後是 Nobody）；它仍是純函式。
3. **本次掛上的來源**：每個（來源實體, 關係種類）只取淨結果的那一筆——`net.inserts` 裡有那一種的來源元件就用它；否則用留下的 spawn 的 bundle 帶的、沒被 `taken` 的那一格。各取它的目標 T。
4. **新跟隨者的閉包**（不重跑 `NetOf`）：D＝X ∪ 幽靈。新跟隨者與事件的候選都以最後一輪的 D 為準（第 2b 步回到第 3 步時，前一輪的閉包作廢重算）。用 worklist：來源格的目標 T 在 D 裡、且 T 在套用結束時不活著（第 2 步後不活著，且不在 `net.spawns`），關係是 `Despawn`，來源 C 的淨結果是本次生成的身分 → C 是新跟隨者，加進 D，再看指向 C 的來源。到沒有新的為止。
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

### 5.3 通知先後（Q3，使用者 2026-12-12 選 A）

- 新跟隨者：沒有 hook 與格的事件（幽靈）；`TargetDespawned<R>` 照第 3.5.3 節。
- 舊跟隨者（A）：第 2 步全部的根處理完之後，依輪、每輪依 EntityId 升冪，各自照 DI-KS 32（全部 OnRemove → 銷毀 → 連帶）。仍在 despawn 階段，DI-KS 9 的階段順序不變，決定性不變（只看 EntityId 與資料）。
- 和「上一步就掛好」的差別：那時 C 在 T 的目標側裡，排在 T 的子樹位置（Q4 深度優先前序）；本卡的舊跟隨者排在第 2 步全部的根之後。**這和 DI-KS 32 寫過、交使用者確認的那一類偏離相同**（`ChildOf` 的刪除順序），所以列成 Q3。
- 選項 B（插進 T 的子樹；沒選）：要在第 2 步展開之前就知道哪些舊實體會跟隨，但「T 會不會在第 2 步被連帶刪」要等展開才知道，等於在第 2 步之前預先跑一份唯讀的展開（複製走法，約 60～80 行膠水，加 6～8 h），而且碰停止條件第 4 條。

### 5.4 第 5、5b 步

- `Despawn` 關係的跟隨者已不在淨結果裡，第 5、5b 步不會碰到它們。
- `Detach` 關係：第 5 步（`World.cpp:1337`～`:1351`）與 5b（`:1387`～`:1392`）遇到「不成立」時，若 (來源, 種類) 在第 5.2 節第 6 步的集合裡，照現行處理格（新格不寫不跑 hook；覆寫的 OnRemove、拿掉、拆開），只是不呼叫 `rejectRelationship`，改成收一則 `TargetDespawned<R>`（第 5.7 節）。
- 其餘「不成立」照舊留 `TargetNotAlive`／`SelfReference`／`Displaced`。

### 5.5 旗標整理（〈後續小事〉第 272 列，本卡做）

`Detail::Derive`（`engine/ecs/kernel/include/engine/kernel/detail/Context.hpp:70`～`:74`）和 `Detail::Relationships::Mode`（`:76`～`:86`）說的是同一件事：一次套用是「變更」還是「放回」。三個用處（`World.cpp:1130`～`:1132` 的 `path`、`:1174` 的 `expandLinked`、`:1447` 的初始值）加上本卡的跟隨，會變成四處分別讀兩個旗標。

- 做法：合成一個（暫名 `Detail::Application { enum Kind { Change, Restore }; std::vector<ComponentId> givenTargets; }`；名字照同組 API 實作時定）。私有簽名跟著改：`engine/ecs/kernel/include/engine/kernel/World.hpp:483`～`:486`（`ApplySync`）、`WorldExecutor.hpp:185`（`ApplyImmediateRecords`）；呼叫點 `Executor.cpp:649`、`:678`～`:681`。
- **純重構，獨立一個 commit 放在行為變更之前**，測試不改。
- 突變：`ks-restore-derives-initial-values`（find 在 `Executor.cpp:680`）與 `kr-restore-expands`（`World.cpp:1174`）今天各翻一個旗標；合成之後在呼叫點翻值會同時翻兩件事。改成在使用處（`World.cpp:1174` 的展開、`:1447` 的初始值）各翻一件，`expect` 仍命中原案。

### 5.6 不改的

- 第 2 步對「目標被刪時已經掛著的來源」的展開、Q3、R-1、`rewired`（`World.cpp:1156`～`:1247`）的規則不改；只把展開抽成可以再跑一次的函式，並在銷毀處收集 id。
- 5b 的附掛、`One` 的取代、初始值、OnAdd、resource、`Commands::Trigger` 的送法（本卡的事件排在它們前面，它們之間的先後不變）。
- `RejectedRelationship` 的欄位、`RelationshipRejectReason` 的值。
- `Restore`、Host 路、網路 Module。

### 5.7 `TargetDespawned<R>`（修訂 2，第 3.5 節）

- **Kernel**：
  - `Params.hpp`：`Add`／`Remove` 旁邊加 `TargetDespawned<R>`、`ObserverTrigger` 的一個值、`ObservedOf` 的特化，以及 `On` 讀被刪目標的成員（只在這種 observer 能用，照 `Event` 的 `requires` 寫法）。
  - `Registry.hpp`：`Registrar::Observer` 對 `TargetDespawned<R>` 用 `kRelationshipSource<R>` 的 `static_assert`（照 `:283`～`:290`）。
  - `Registry.cpp`：
    - 對每一種關係算出「有沒有這種 observer」。
    - 後續輪次的登記（`:1257`）目前一律拒絕非 `Event` 的 observer。那條的理由是「已有的格沒跑過 `Add`、卻會跑 `Remove`」，不適用於本事件，所以本事件照 `Event` 放行。
  - `World.cpp`：
    - 錯誤訊息（`:801`～`:805`）加本事件的名字。
    - `phase` 裡收候選（來源身分, 關係表的列, 目標），每次套用各一份。候選有四處：
      1. 第 2 步銷毀或拆開來源時：帶銷毀前的格的目標。只收有 observer 的關係；`Restore` 時不收。
      2. 第 2b 步：同上，用同一個抽出來的函式。
      3. 新跟隨者：取最後一輪的閉包。
      4. 第 5、5b 步：`Detach` 的不成立在第 5.2 節第 6 步的集合裡時。
    - 套用結束時，照第 3.5.3 節的三個條件算出集合，鍵是（來源身分, 列）：
      - 條件 1：取淨結果那一筆。R-1 的兩個候選指到同一個鍵、同一個目標。
      - 條件 3：用淨結果的 `despawns` 判斷。
    - 送出：`deliver` 先依套用的先後、每次套用內依（EntityId, 列）送這份集合，再送 `Commands::Trigger` 的；用既有的 `RunObservers`。
- **Module**（`ObserverTrigger` 是公開列舉）：
  - `engine/modules/world_inspection/src/Snapshot.cpp`：`ToText` 的 `switch`（`:73`～`:79`）加新值的文字；`:457` 把非 `Event` 的值當元件輸出，本事件的 observed 也是元件（R），照輸出。快照文字格式多一個值。
  - `engine/modules/authority/src/ServerAuthorityStrategy.cpp:401`～`:411`：把 `observer.trigger` 以整數寫進登記的比對資料。新值加在列舉最後，既有的值不變。實作時讀過確認不用改；要改就停下（停止條件第 9 條）。
- Host 路（`World.cpp:172` 起）不改（P12）。

### 5.8 F-1：第 2 步的 `rewired` 照淨結果判（修訂 4：取消，#498 已做）

- #498 在合併前已經用 B 案修好（`84925596f`）：第 2 步依（來源元件, 實體, planPos, recSeq）排序，逐格合併判斷。格裡有任一筆 Remove，或最後一筆 Insert 換了目標，就進 `rewired`；只有 Insert、而且最後一筆是現在的目標時，算再插入同一個目標（R-1）。
- 測試 `[kr-net-back-then-despawn]`、`[kr-net-replace-then-despawn]`、`[kr-net-last-decides]`、`[krg-net-detach-records]`；突變 `kr-net-rewired-first-record`、`kr-net-replace-as-same`。
- 修訂 2 的本節（`e34bf7f85`）把 Remove 再 Insert 同一個目標當成「同一個目標」，這和 `NetOf` 的替換規則與 `kr-net-replace-as-same` 相反，不做。
- 本卡的跟隨仍用「淨結果那一筆」的目標（第 5.2 節第 3 步）。被替換的來源在第 2 步不連帶；如果它的淨結果目標在窗口裡被刪，就在第 2b 步成為舊跟隨者。這就是第 6.2 節新增的 `[kr-net-replace-then-despawn]` 的改判定。

---

## 6. 要改的條文與判定

### 6.1 條文（`docs/architecture/target/kernel.zh-Hant.md`）

- **DI-KS 31**：`TargetNotAlive` 收窄成「目標在這筆紀錄的窗口裡沒有活過」（`Restore` 除外：`Restore` 不跟隨，指向這次被刪的目標照舊 `TargetNotAlive`）；加一句「存在過、結束時不在的，照 DI-KS 32 處理並推送 `TargetDespawned<R>`，不是不成立」。
- **DI-KS 32**：加一段「本次套用掛上的來源」：判準（第 3.2 節的窗口與三類）、看淨結果那一筆、`Despawn` 的跟隨（新的是幽靈、舊的在第 2b 步照本條 despawn 並照 E1 的例外、連鎖到沒有新的）、`Detach` 的不成立不留紀錄、不看記錄先後、「活過」用紀錄的窗口判斷（第 0 步、當場改先刪的也算）、通知先後（Q3＝A）、`Restore` 不做；**`TargetDespawned<R>`**：送的集合的三個條件（掛著的來源與本次才掛的同一條）、時點與先後、送出時的狀態、不送的情形（第 3.5.3 節）；守衛與突變名單補本卡的。
- **DI-KS 34**：`Detach` 的說明補「本次套用才掛上的也一樣」；兩種動作都推送 `TargetDespawned<R>`。
- **DI-KS 10**：推送式的 Kernel 自己的事件，`Add<T>`／`Remove<T>` 旁邊加 `TargetDespawned<R>`（第 53 行那一段：何時送、帶什麼、Host 路不送）。
- **DI-KS 9**：最後一步「推送式事件」補「先送 `TargetDespawned<R>`（第 0 步的先），再送 `Commands::Trigger` 的」。
- **DI-KS 9**：despawn 階段補「含本次掛上、目標也在這次被刪的舊來源（DI-KS 32 的第 2b 步）」。
- 說明頁 `docs/architecture/target/v2/system-contract-page.zh-Hant.md`：#498 改寫的第 5 點裡「生成又刪除的子實體的關係會被拒（第 5.5 節 N4）」改成本卡的語意。
- 限制頁 `docs/architecture/target/limits.zh-Hant.md`：LIM-10 補一句「後果傳到跟隨者與 `TargetDespawned<R>`」（第 (1)、(2) 種和 Y 那一種都寫，第 15.2 節）；新增 LIM-11（Client 端的事件集合和伺服器不同，第 15.2 節）。
- KR 宣告、#498 宣告是當時的紀錄，不改；dev_log 寫清楚 KR Q3 第 2 點與 #498 N4 由本卡取代。

### 6.2 改判定的測試

| 測試 | 今天的判定 | 本卡之後 |
|---|---|---|
| `[kr-despawn-and-attach]`（`tests/common/kernel/RelationshipTests.cpp:654`） | 同一階段刪 P、生成帶 `ChildOf{P}` 的 C → C 活著、沒有父、一筆紀錄 | C 不存在、零筆紀錄 |
| #498 的 E-12（`NetResultTests.cpp`） | 關係目標是幽靈 → C 留下、`RejectedRelationship` 一筆 | C 不存在（幽靈）、零筆紀錄、沒有 hook；一則 `TargetDespawned<ChildOf>`（目標 Y） |
| `[kr-net-replace-then-despawn]`（#498 F-1 加的，修訂 4 補列） | 舊 C 掛 `ChildOf(P)`，同一窗先 `Remove<ChildOf>` 再 `Insert(ChildOf(P))`（兩個 System 與一個 System 各一次），P 被刪 → C 留下、沒有父、一筆 `TargetNotAlive` | C 是舊跟隨者，在第 2b 步刪除（OnRemove 照跑，排在第 2 步全部的根之後，Q3＝A）；零筆紀錄；一則 `TargetDespawned<ChildOf>`（目標 P） |
| `[krg-net-detach-records]` 的 once、back、replaced 三個子案（同上，修訂 4 補列） | `Detach` 類 `ItemIn`：舊 C 掛 `ItemIn(P)`，同一窗再掛 `ItemIn(P)`（直接、先換 Q 再換回、先拿掉再掛）、P 被刪 → C 活著、沒有 `ItemIn`、一筆 `TargetNotAlive` | C 活著、沒有 `ItemIn`；零筆紀錄；一則 `TargetDespawned<ItemIn>`（目標 P）。dropped、moved 兩個子案不變 |

不改判定、但要確認仍通過的：
- 指向從沒存在過的 99：`[kr-dead-target]`（`:471`）、`[kr-spawn-dead-target]`（`:504`）、`[kr-reparent-dead]`（`:518`）、`[krg-dead-target]`（`:1638`）。
- Q3 第 1 點與 R-1：`[kr-reparent-then-despawn]`（`:620`）、`[kr-detach-then-despawn]`（`:603`）、`[kr-same-parent-then-despawn]`（`:636`）、`[krg-detach-q3]`（`:1480`）。
- E1 的例外：#498 的 `[net-e11-linked-despawn-respawn]`（`NetResultTests.cpp:489`）。

敵對式檢查逐一看過 `RelationshipTests.cpp` 所有拒絕數的斷言與 `NetResultTests.cpp`，Kernel 測試裡要改判定的只有上表前兩個；後兩個是 #498 合併時新加的（修訂 4，主會話 2026-12-13 判照改）；其他套件沒有逐一確認。實作時跑全部 Kernel 與 Module 測試；**上表以外若還有判定要改，停下回報**（第 10 節）。

### 6.3 改判定的檢證（五點）

1. **原本守的性質**：同一次套用裡掛到「被刪的目標」的來源，結果是「留下、沒有關係、留紀錄」（KR Q3 第 2 點；#498 N4＝A）。#498 的 F-1 兩案另外守「替換後掛回同一個要被刪的目標，也是留下＋紀錄」，以及「`Detach` 類同一個目標再掛一次，也留紀錄」。
2. **放鬆的面**：
   - 不再斷言 C 活著；`Despawn` 關係下 C 跟著不存在。
   - 這類情形不再斷言有 `TargetNotAlive` 紀錄。
3. **收緊的面**：
   - 多斷言 C 不存在、沒有 OnAdd／OnRemove（新跟隨者是幽靈）。
   - 多斷言 C 上有一則 `TargetDespawned<ChildOf>`、目標是被刪的那一個（第 3.5 節）。
   - 多斷言兩種記錄先後、兩種登記順序結果相同（新案）。
   - 舊跟隨者多斷言 OnRemove 照跑、順序照 Q3、`DroppedMissingEntity` 的計數照 E1 的例外。
4. **放鬆的性質由誰繼續守**：
   - 「錯的目標要留紀錄」：仍由 `[kr-dead-target]`、`[kr-spawn-dead-target]`、`[krg-dead-target]` 守（目標從沒存在過）。新案 `[ktf-stale-target]` 補「目標在上一個同步點被刪、這次才掛」→ 照舊留紀錄。
   - 「明寫的拆開優先於連帶」（Q3 第 1 點）：仍由 `[kr-detach-then-despawn]`、`[kr-reparent-then-despawn]`、`[krg-detach-q3]`、`[kr-net-last-decides]` 守。這幾個在本卡之後仍要通過，判定不改；輸出放證據資料夾（S2）。
   - 「淨結果決定，不看中間作廢的紀錄」（#498 F-1）：仍由 `[kr-net-back-then-despawn]` 與 `[krg-net-detach-records]` 的 dropped、moved 子案守。
5. **根據與證據的位置**：Bevy `relationship/mod.rs:1006`～`:1015`；flecs `src/commands.c:893`～`:940`、`:1024`～`:1042`、`:1405`～`:1416`；本宣告第 3、4 節；使用者核准（HANDOFF `v8-arch-gyo2-1212-505-q1-c-q3-a-q2-back`、`v8-arch-gyo2-1212-approve-505-start`）；測試輸出放 `build/evidence/v8-arch-gyo2-kernel-follow-target/`。

### 6.4 修訂 5 的改判定檢證（五點）

`[ktf-replacement-old-child]`（S2 補的案，合併前改判定）：

1. **原本守的性質**：照第 3.5.3 節條件 2 的字面——目標 P 被刪、同一次又 `SpawnWithId(P)`，第 2 步連帶刪掉的舊子 C 不收事件（P 結束時活著）。
2. **放鬆的面**：不再斷言 `Notices()` 為空。
3. **收緊的面**：
   - 斷言 C 收到一則 `TargetDespawned<ChildOf>`（目標 P）。
   - 加 `Detach` 類：舊物品 I（`ItemIn(P)`）留下、沒有 `ItemIn`、P 的目標側是空的，收到一則 `TargetDespawned<ItemIn>`（目標 P）。
   - 突變 `ktf-notice-replaced-target` 改成「第 2、2b 步的候選也要求結束時不活著」（字面讀法），由本案殺。
4. **放鬆的性質由誰繼續守**：「再生成的目標接住本次才掛上的來源、不送」（第 3.2 節的替換）仍由 `[ktf-replacement]` 守：W 掛在新的 P、零則事件、零筆紀錄，判定不改。條件 2 的另一半由 `[ktf-stale-target]`（窗口前就不在、不送）守。
5. **根據與證據的位置**：本宣告第 1.2 節第 70 行、第 3.5.3 節、修訂 5；Bevy `relationship/mod.rs:307`～`:337`；flecs `src/on_delete.c:51`；HANDOFF `v8-arch-gyo2-1214-505-replaced-target-notice-a`；測試與突變的輸出在 `build/evidence/v8-arch-gyo2-kernel-follow-target/`（`s5-mutations-rev5.log`）。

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
| ktf-follower-order | 第 2 步的根與舊跟隨者的通知先後 | 照 Q3＝A |
| ktf-replacement | 刪 P、`SpawnWithId(P)`、生成 W（`ChildOf(P)`） | W 掛在新的 P（不變） |
| ktf-stale-target | P 在上一個同步點被刪（窗口開始前），這個窗口生成 W（`ChildOf(P)`） | W 留下、`TargetNotAlive` 一筆、沒有事件（不變） |
| ktf-step0-then-window | hook 在同步點 N 記 Despawn(P)；下一個窗口的 System 掛 W 到 P；N+1 的第 0 步刪 P | W 跟隨（不存在）、一則事件、零筆 `TargetNotAlive`（B1；第 3.2 節） |
| ktf-window-then-step0 | System 在窗口掛 W 到 P；同一個同步點 hook 記 Despawn(P) | 掛上那次成立；下一個同步點第 0 步連帶刪 W、一則事件 |
| ktf-immediate-then-window | System 記掛 W 到 P；同一個窗口裡後面的 `ExclusiveWorld` 當場刪 P | 同步點時 W 跟隨、一則事件 |
| ktf-detach-ghost | 容器 Y 是幽靈，物品新生成帶 `ItemIn(Y)`；舊物品換到 Y | 新物品留下、沒有 `ItemIn`、沒有 hook；舊物品 OnRemove、拿掉；零筆紀錄；兩個物品各一則 `TargetDespawned<ItemIn>`（目標 Y） |
| ktf-notice-same-observer | 同一個 `TargetDespawned<ItemIn>` observer：(a) 物品先放進容器，下一個同步點刪容器；(b) 同一窗口刪容器、放物品 | 兩種都收到一則、來源與目標相同（P10 第 2 條的核心案）；(a) 另有 `Remove<ItemIn>`，(b) 沒有 |
| ktf-notice-cascade | 跨窗口刪 P，P 有子 C、C 有子 D（`ChildOf`） | C、D 各一則，D 的目標是 C；在 `Remove<T>` 之後送 |
| ktf-notice-ghost-follower | 同 ktf-ghost-parent，加 `TargetDespawned<ChildOf>` 的 observer | 一則、`Target()`＝C（不活著）、目標＝Y；Y 本身沒有事件 |
| ktf-notice-old-follower | 同 ktf-old-follower | C、D 各一則；C 的目標＝P |
| ktf-notice-order | 多個來源、兩種關係、第 0 步與窗口都有，同一個同步點有 `Commands::Trigger` | 第 0 步的先；每次套用內依（EntityId, 關係表順序）；全部在 `Commands::Trigger` 的事件之前 |
| ktf-notice-once | (a) 來源有換目標的紀錄（`rewired`）；(b) R-1 的 `Detach`：舊格 `ItemIn(P)`、同一次 `Insert(I, ItemIn(P))`、刪 P | (a) 目標活著，零則；(b) 一則 |
| ktf-notice-two-kinds | 來源同時有 `ChildOf(Y)`、`ItemIn(Z)`，Y、Z 都被刪；Y＜Z 與 Y＞Z 兩種 id | 兩種都兩則 |
| ktf-notice-own-despawn | 來源 C 與它的父 P 都被明寫刪；C＜P 與 C＞P；`Despawn` 類與 `Detach` 類 | 都零則（條件 3） |
| ktf-notice-state-after | 第 0 步跟隨刪 C，窗口 `SpawnWithId(C)` | 事件照送，送出時 C 是新身分、活著（第 3.5.3 節「送的時候」） |
| ktf-notice-none | 指向從沒存在過的 99、指向自己、`Displaced`、`Restore`（含把 `Despawn` 類當 `Detach` 拆開的那一處）、作者明寫拿掉、Host 的 `World::Despawn` | 沒有事件（`TargetNotAlive` 等照舊） |
| ktf-notice-records | observer 在事件裡記一筆 Insert | 落在下一窗（hook 佇列） |
| ktf-notice-immediate | `ExclusiveWorld` 當場刪一個有子的實體 | 回傳前送 |
| ktf-author-despawn | 作者宣告 `Despawn` 的關係，同 ktf-ghost-parent | 同 |
| ktf-hook-round | 清空輪裡同樣的情形 | 同 ktf-ghost-parent |
| ktf-immediate | `ExclusiveWorld` 當場掛、當場刪 | 結構和今天相同（當場改一次一筆，第 3.4 節）；當場刪時照 DI-KS 32 連帶的來源有事件 |
| ktf-restore | `Restore` 放回一個指向本次也被刪的目標的來源 | 不跟隨，照 DI-KS 32 的 `Restore` 規則（不變） |

共 33 個（修訂 1 的 18 個＋窗口的 3 個＋事件的 12 個；修訂 1 的 `ktf-step0-separate` 改寫成 `ktf-window-then-step0`；修訂 4 拿掉 F-1 的 `ktf-f1-voided-rewire`），外加第 6.2 節的四個改判定。「R 不是關係來源」由 `static_assert` 擋，不寫執行期的案。案名照既有格式寫英文。

---

## 8. 突變（D184，範圍 A）

- **新增**（前綴 `ktf-`，約 21 個）：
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
  - 窗口（修訂 2）：
    - 窗口開始點改成「這次套用開始」（`ktf-step0-then-window`、`ktf-immediate-then-window` 該殺）。
    - 銷毀紀錄不記當場改的。
  - 事件（修訂 2，約 8 個）：
    - 跨窗口的 DI-KS 32 不送。
    - 條件 3 拿掉（自己被明寫刪的也送）。
    - 條件 1 不看淨結果、照候選各送一則（R-1 送兩則）。
    - `Restore` 也送。
    - 同一窗口不送。
    - 從沒存在過的目標也送。
    - 帶的目標錯（帶來源自己）。
    - 排在 `Commands::Trigger` 之後。
    - 第 0 步與窗口的先後反了。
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
| F-1（補，`65bcbc291`） | 第 2 步的 `rewired` 照淨結果判 | 不做（修訂 4） | #498 合併前已用 B 案做完（`84925596f`，第 5.8 節）。修訂 2 原判「做」 |
| F-2～F-5（補，`65bcbc291`） | `ApplySync` 回傳丟掉的、`NetOf` 的形狀、兩種立場、`Restore` 的發出順序 | 不做 | 觸發條件都不是本卡：F-2 要改 `ApplyImmediateRecords` 或加記拒絕的一步（本卡是少記拒絕，不加）；F-3 要量成本或改 `NetOf` 的形狀（本卡只讓 `NetOf` 多輸出幽靈，不改形狀；若實作時要改形狀就停下回報）；F-4 是 LIM-10 解除時；F-5 是改 `Restore` 的發出 |
| 179 (1)（補） | 三種 Kernel 診斷紀錄重複「從哪裡發出」的欄位 | 不做 | 觸發是「下次動 Kernel 診斷」；本卡只減少兩種情形的 `RejectedRelationship`，不改紀錄的形 |

另外搜過〈後續小事〉裡含「Kernel」「關係」「連帶」的列，沒有其他等本卡的。

---

## 10. 範圍、不碰、估時、停止條件

**範圍**：
- `engine/ecs/kernel/src/World.cpp`（`phase`、`NetOf`、`deliver`）。
- 事件（第 5.7 節）：`engine/ecs/kernel/include/engine/kernel/Params.hpp`、`Registry.hpp`、`engine/ecs/kernel/src/Registry.cpp`（與它的私有資料結構，實作時照實際落點補列）；`engine/modules/world_inspection/src/Snapshot.cpp`（新值的文字）與它的測試。
- 銷毀紀錄與窗口開始點（第 5.2 節第 1 步）：`World.hpp` 的私有成員、`Executor.cpp` 記錄窗口開始點的地方（實作時照實際落點補列）。
- 旗標整理：`engine/ecs/kernel/include/engine/kernel/detail/Context.hpp`、`World.hpp`（`ApplySync` 的私有簽名）、`WorldExecutor.hpp`（`ApplyImmediateRecords` 的私有簽名）、`engine/ecs/kernel/src/Executor.cpp`。
- `tests/common/kernel/RelationshipTests.cpp`、`NetResultTests.cpp`（#498 加的）。
- `docs/architecture/plans/kernel/scripts/mutations.json`。
- `docs/architecture/target/kernel.zh-Hant.md`、`docs/architecture/target/limits.zh-Hant.md`（LIM-10 一句）、`docs/architecture/target/v2/system-contract-page.zh-Hant.md`、本宣告、dev_log、合併前核准頁。

**不碰**：
- 公開 API 除了第 5.7 節的事件以外（`Relationship.hpp`、`RejectedRelationship`、`RelationshipRejectReason`、`World`／`ExclusiveWorld` 的公開成員）。
- 第 2 步對既有關係的展開規則、KR 的 Q3、Q4、R-1。
- 5b 的附掛與 `One` 取代、初始值、hook、resource、`Commands::Trigger` 的送法、`Add<T>`／`Remove<T>` 的時點。
- `Restore`、Host 路、網路 Module、遊戲與其他 Module 的程式（world_inspection 的那一處除外；authority 只讀確認，第 5.7 節）。

**估時**（實作從 #498 合併、主會話通知後起算）：

| 步 | 內容 | 時數 |
|---|---|---|
| S0 | 旗標整理（純重構）＋兩條突變改到使用處＋建置、Kernel 測試 | 2.5 |
| S1 | 第 2 步抽函式並收集銷毀集合、`NetOf` 幽靈輸出與新跟隨者結算、閉包與第 2b 步迴圈、第 5、5b 步的不留紀錄 | 9 |
| S1w | 銷毀紀錄與每批的窗口開始點（修訂 2，B1） | 3.5 |
| S1e | `TargetDespawned<R>`：型別與 `On` 的讀法、`static_assert`、後續輪次的登記、候選收集與三個條件、`deliver` 送出、world_inspection（修訂 2） | 5.5 |
| S2 | 新案 33 個、改判定 4 個（含五點） | 11.5 |
| S3 | 突變：重數、新增約 21 個、範圍 A 本機、完整重跑 Linux | 7.5 |
| S4 | 條文（含 DI-KS 9、10）、LIM-10、LIM-11、說明頁、dev_log | 5 |
| S5 | 設計審查、純淨 Code Review、修正、L1 三平台 | 5.5 |
| | **合計** | **50 h（43～58）**（修訂 1：31 h；修訂 2：53 h；修訂 4 取消 S0b） |

Q2 選別的選項時的差：見第 11 節。

**停止條件**（停下回報主會話，不硬做）：
1. 時間：超過 75 h（50 h 的 1.5 倍；修訂 2 時是 80 h），或單一問題超過 2 小時。
2. 第 6.2 節以外還有既有測試要改判定。
3. 要改第 2 步對既有關係的展開規則、KR 的 Q3、Q4、R-1，或通知先後做不到本卡 Q3＝A。
4. 跟隨的判斷需要在第 2 步之前預先算出（等於重寫第 2 步）。
5. 遊戲或 Module 的測試因本卡失敗（代表有產品依賴「先刪再掛會留下孤兒」）。
6. 每一批紀錄的窗口開始點（第 3.2 節）在程式上定不出來，或要改 DI-KS 19 才定得出來。
7. 事件要另寫一條 observer 的執行路徑（不能走 `RunObservers`），或清空輪、當場改的某一輪不經過 `deliver`（從 `Executor.cpp:412`、`:462`、`:808`、`:859`、`:934` 讀出每一輪各呼叫一次 `ApplySync`，未跑過）。
8. 第 3.5.3 節的三個條件算不出唯一的集合（同一個鍵出現兩個不同的目標），或要靠展開的先後才算得出來。
9. authority 的登記比對資料（`ServerAuthorityStrategy.cpp:401`～`:411`）因新值要改格式。

---

## 11. 要使用者定的事

**已定**：

- **Q2＝A、Q4＝A、Q5＝A**（使用者 2026-12-12，HANDOFF `v8-arch-gyo2-1212-approve-505-start`）：`TargetDespawned<R>`；不動 #498 的 Q2＝A；「存在過」用紀錄的窗口判斷。下面的選項表留作當時比過的紀錄。

使用者 2026-12-12，HANDOFF `v8-arch-gyo2-1212-505-q1-c-q3-a-q2-back`：

- **Q1＝C**：目標存在過就跟隨，不看記錄先後。修訂 1 比過的 A、B、D 見該 HANDOFF。「存在過」的範圍由 Q5 重新核准。
- **Q3＝A**：舊跟隨者排在第 2 步全部的根之後，依輪、依 EntityId。

**修訂 2 交使用者定的**（已定，見上）：

| # | 問題 | 選項 | 推薦 |
|---|---|---|---|
| Q2（重提） | 同一窗口時，作者（遊戲程式）怎麼知道「關係因為目標被刪而沒有成立」，`Despawn` 類的新來源也一樣（第 3.5 節） | 見下面四個選項 | **A** |
| Q4（新） | #498 的 Q2＝A（一次套用裡的幽靈與先加後拿的格不跑 hook／observer），要不要也用 P10 第 2 條重看（第 3.5.4 節、第 15.3 節） | 見下面兩個選項 | **A** |
| Q5（新，改已核准的文字） | Q1＝C 的「存在過」用哪個範圍判斷（第 3.2 節） | 見下面兩個選項 | **A** |

**Q2 的選項**：

- **A**：`TargetDespawned<R>`，Kernel 推送的告知事件。
  - 一條規則涵蓋跨窗口和同一窗口、`Despawn` 和 `Detach` 兩類，同一個 observer 都接得到。不留 `TargetNotAlive`。
  - 三條標準都符合（第 3.5.5 節）。
  - 估時約 +14 h（Q5＝A、加上 F-1 時合計 53 h，見第 15.1 節）。
- **B**：診斷紀錄改成告知性的種類（`RelationshipRejectReason` 加一個值，或另開一種紀錄）。
  - 只有 Host 讀得到（P13），遊戲程式仍然看不到。跨窗口時遊戲程式看得到、同一窗口時看不到，違反第 2 條。
  - 要改 `RelationshipRejectReason` 這個公開的列舉。
  - 估時 +2 h。
- **C**：照 Bevy 補中間狀態。同一窗口時先寫格、跑 `Add` 再跑 `Remove`；新跟隨者先生成再刪。
  - 要重開 #498 Q2＝A 與 E5，打破 DI-KS 31（關係的目標活著）和 DI-KS 9 的階段順序。
  - 幽靈目標還是做不到（第 3.5.2 節）。
  - 估時 +15～20 h，外加重開 #498。
- **D**：只在同一窗口送事件，跨窗口照舊只有 `Remove<R>`。
  - 同一個 observer 接不到跨窗口的情形，違反第 2 條，等於開特例。
  - 估時 +8 h。

**Q4 的選項**：

- **A**：不動 #498。
  - 淨結果是一條規則：每次套用只通知淨變化。這和使用者 11-30「一個 tick＝一次 commit，只送淨結果，不寫特例」是同一個原則。
  - 本卡的事件只補「Kernel 照宣告替作者套用的跨實體後果」（第 3.5.4 節）。
  - 留下的不對稱（照事實列出）：
    - 生成 Y 和刪 Y 的 System 可以不同；同一窗口時，生成的那一個看不到 Y 的下場，跨窗口時看得到（`Remove`）。
    - 被連帶刪的幽靈 C 有事件，但讀不到內容；跨窗口時讀得到整個實體。
  - 要知道 Y 下場的作者，正路是自己在刪 Y 的地方 `Trigger` 或寫 `Message`（#498 宣告第 4 節的偏離第 1 點）。
- **B**：重開 #498 的 Q2。
  - 另開卡，觸發條件：#498 合併、使用者選 Q4＝B 之後。
  - 拿到的：同一窗口和跨窗口在格的層級也一樣可觀察。
  - 代價：
    - 會影響 #498 的 E5、Q2，以及同步差分卡依賴的「先生再刪不送」（#498 宣告第 5.8 節「複製」那一點）。
    - 也要決定格在 hook 裡指向已不在的目標時怎麼辦（第 3.5.2 節）。

**Q5 的選項**（敵對式檢查 B1 引出）：

- **A**：這筆紀錄的窗口（記錄者可能看到目標活著的期間）。
  - 第 0 步先刪、窗口才掛；當場改先刪、窗口的紀錄後套用：這兩種也跟隨並送事件。
  - 兩個方向（第 3.2 節）結果相同。
  - 估時約 +5 h（銷毀紀錄與窗口開始點）。
- **B**：同一次套用（修訂 1 的文字，Q1＝C 核准時看到的）。
  - 上面兩種情形會留下孤兒，留一筆只有 Host 讀得到的 `TargetNotAlive`。
  - 方向不同時結果不同（hook 先記死亡就留孤兒，System 先掛就跟隨），違反 P10 第 2 條。

**本卡自己判、不問的**：

- 事件只帶被刪的目標，不帶動作，也不帶「格原本在不在」（第 3.5.3 節，最小版本）。
- 事件排在 `Commands::Trigger` 的事件前面；每次套用內依（EntityId, 關係表順序）排序。
- 只有登記了這種 observer 的關係才收集。
- 不學 flecs 的 `Panic`。
- 事件名稱是暫名，實作時照同組 API（`Add<T>`／`Remove<T>`）的寫法定。
- 舊跟隨者照 #498 E1 的例外（P8）。
- 272 列一起做（第 5.5 節）。

---

## 12. 模型與檔位

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者（本卡） | Opus／high | 開卡 brief；上段不用小模型 |
| 宣告的敵對式檢查 | Opus／high，general-purpose，唯讀；只給本宣告、開卡的原始要求與使用者的退回原文（修訂 0、修訂 2 各做一次，第 14 節） | 上段的計畫；脈絡分離（不給我的推理） |
| 改判定的檢證（驗證者） | Opus／high（＝實作者） | navigator：沒指定時跟實作者 |
| 設計審查（批次表〈每批的設計審查〉） | Opus／high，唯讀 | 開卡 brief |
| 純淨 Code Review | Fable／high，`.claude/agents/pure-code-reviewer.md`，prompt 只寫範圍 | 機制級（開卡 brief） |

**先後**：
1. 本宣告 → 主會話 → 使用者動工前核准。
2. 等 #498 合併、主會話通知。之後 `git fetch` ＋ `git merge origin/gyo2`（不 rebase）。
3. S0（獨立 commit）→ S1～S4（修訂 4：S0b 取消）（dev_log 同一個變更）→ S5 → 合併前核准頁。
4. #499 同步差分卡共用 `mutations.json`：誰先合，後合的 merge 後重跑受影響的突變。

---

## 13. 待開卡清單

照批次表〈後續的觸發與開卡〉（`v8-arch-gyo2-1212-followup-triggers`）。

**本卡沒有要另開卡的項目**（Q1＝C 已定，修訂 1 寫的「Q1＝D 時另開卡」不再適用）。

修訂 2 列的兩種「選項帶來的開卡」（Q4＝B、Q2＝C 時）不再適用：使用者選了 Q2＝A、Q4＝A。

不是開卡、但要主會話在觸發時做的：

| 項目 | 觸發條件 | 做什麼 |
|---|---|---|
| 〈後續小事〉第 271 列 | #498 合併時 | 劃掉（#498 K1 已做） |
| 〈後續小事〉第 178 列 | #498 合併時 | 劃掉（#498 K3 已做） |
| 〈後續小事〉第 174 列 | #498 合併時 | 結案（第 9 節） |
| 〈後續小事〉第 161、272 列 | 本卡 PR 合併時 | 劃掉（`65bcbc291` 那一列的 F-1 已在 #498 做完，照 #498 的處理；F-2～F-5 留著） |
| 本卡動工 | #498 合併、主會話通知後 | 主會話通知本卡 |

---

## 14. 敵對式檢查的處理

### 14.1 修訂 0（Opus／high，2026-12-12）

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

### 14.2 修訂 2（Opus／high，2026-12-12；#498 分支讀的是 `cd6e12aae`）

結果：blocker 2、should 6、nit 7。全部採納或寫明處理。

| 編號 | 指出的問題 | 處理 |
|---|---|---|
| B1 | 第 0 步先刪目標（hook 記的死亡）、窗口才掛上，或當場改先刪、窗口的紀錄後套用：留下孤兒，只有 Host 讀得到的 `TargetNotAlive`，違反 P10 第 2 條；`ktf-step0-separate` 的期望和程式先後相反 | 「存在過」改用紀錄的窗口判斷（第 3.2 節）；加銷毀紀錄與窗口開始點（第 5.2 節第 1 步、S1w）；改已核准的文字，列成 Q5；`ktf-step0-separate` 改寫成 `ktf-window-then-step0`，加 `ktf-step0-then-window`、`ktf-immediate-then-window`、兩條突變；停止條件第 6 條改寫 |
| B2 | 「最多一則」構造上不成立：R-1 的 `Detach` 在第 2 步和第 5 步各收一則；新跟隨者每輪重收 | 送的集合改用套用結束時的三個條件定義，鍵是（來源身分, 種類），條件 1 取淨結果那一筆（第 3.5.3 節、第 5.7 節）；新跟隨者以最後一輪為準（第 5.2 節第 4 步）；`ktf-notice-once` 加 R-1；突變「照候選各送一則」；停止條件第 8 條改寫 |
| S1 | 第 2 步送幾則看 EntityId 大小（來源自己被明寫刪；兩種關係的目標都被刪） | 條件 3（被自己的紀錄刪的不送）與「每個（來源, 種類）各一則」；明寫和展開先後無關；加 `ktf-notice-two-kinds`、`ktf-notice-own-despawn` 與突變 |
| S2 | 送出時的狀態是整個同步點套用完的結果，id 可能已是新身分 | 第 3.5.3 節「送的時候」改寫；加 `ktf-notice-state-after` |
| S3 | `ObserverTrigger` 多一個值牽動 world_inspection、authority、`Registry.cpp:1257` 的後續輪次、錯誤訊息 | 第 5.7 節逐處寫明；範圍補 world_inspection；authority 只讀確認、要改就停（停止條件第 9 條）；膠水改成約 160 行；S1e 改成 5.5 h |
| S4 | Client 的刪除走當場改（`ReplicaWorld`），也會送事件，集合和伺服器不同 | 更正第 3.4 節；新增 LIM-11（第 15.2 節） |
| S5 | Q4 的分界理由「刪 Y 的 System 知道」站不穩；「剩下的差別」寫少了 | 拿掉那句，分界改成「作者記的紀錄」對「Kernel 照宣告做的後果」；不對稱照事實列進第 3.5.4 節與 Q4；第 3.5.5 節第 2 點改寫 |
| S6 | LIM-10 的影響只寫了第 (1) 種 | 第 15.2 節與第 6.1 節補第 (2) 種與 Y 那一種 |
| nit 1 | #498 分支已前進到 `cd6e12aae` | 開頭的程式依據補一句 |
| nit 2 | 登記檢查應照 `kRelationshipSource` 的 `static_assert` | 改成編譯期擋（第 3.5.3 節、第 5.7 節）；拿掉執行期的 `ktf-notice-register` |
| nit 3 | `Restore` 把 `Despawn` 類當 `Detach` 拆開時也會被收；缺兩條突變 | 第 3.5.3 節、第 5.7 節寫明 `Restore` 不收；`ktf-notice-none` 涵蓋；加突變「`Restore` 也送」與「照候選各送一則」 |
| nit 4 | flecs 批次的路不計 `discard_count` | 第 4.3、4.4 節改寫 |
| nit 5 | 本事件的時點和 `Add`／`Remove` 不同類 | 第 3.5.3 節「是什麼」寫明兩者時點不同 |
| nit 6 | 「正路」的引用有點引申 | 第 15.3 節改寫 |
| nit 7 | 第 2 步的行號範圍 | 改成 `World.cpp:1156`～`:1247` |

---

## 15. 修訂 2 對估時、LIM、#498 的影響

修訂 4 取消 F-1（S0b，−3 h）：合計 50 h、停止 75 h（開頭的修訂 4）。下面保留修訂 2 時的數字。

### 15.1 估時

| | 修訂 1 | 修訂 2（本卡 Q2＝A、Q5＝A） |
|---|---|---|
| 合計 | 31 h（27～37） | **53 h（46～61）** |
| 停止的時間 | 46 h | 80 h |
| 增加的部分 | — | 事件（Q2＝A）約 +14 h：S1e 5.5 h、新案 12 個、突變約 8 個、條文 DI-KS 9／10、world_inspection；窗口（Q5＝A）約 +5 h：S1w 3.5 h、新案 3 個、突變 2 個；F-1 +3 h（S0b，第 5.8 節） |

選別的選項時：
- Q2＝B：+2 h；Q2＝C：+15～20 h，外加重開 #498；Q2＝D：+8 h。都以修訂 1 的 31 h 為基準，再加 Q5 的時數。
- Q5＝B：少約 5 h。
- F-1 不論選項都做（+3 h）。
- Q4＝B：不加本卡的時數（另開卡）。

### 15.2 LIM

- **LIM-10 的原因不擴大**：Q1＝C 不看記錄先後，本卡不讓跨實體的結果看登記順序。
- **LIM-10 的後果會傳到跟隨者**：補一句，不新增 LIM。三種形狀都會放大，兩個 System 都沒寫先後：
  - 第 (1) 種：A 記 `SpawnWithId(T)`、B 記 Despawn(T)。
    - B 在前：替換，T 活著，T 的跟隨者不跟隨。
    - A 在前：舊的 T 被刪、生成被拒，T 的跟隨者跟著消失並推送事件。
  - 第 (2) 種：A 記 `Insert(X, ChildOf(P))`，B 記 Despawn(X) 與 `SpawnWithId(X)`，P 在同一次被刪。
    - B 在前：新的 X 帶著 `ChildOf(P)`，成為新跟隨者（幽靈），X 不存在。
    - A 在前：Insert 作廢，X 活著。
    - 原本只差「有沒有那一格」，現在差到「X 存不存在」。
  - Y 那一種：A 記 `Insert(Y, ChildOf(P))`、B 記 `SpawnWithId(Y)`，P 被刪。
    - B 在前：Y 跟隨、不存在。
    - A 在前：Insert 丟棄，Y 活著。
  - 原因和解法都是 LIM-10 本身：作者給兩個 System 寫先後。所以只在 LIM-10 的說明補這幾句（第 6.1 節）。
- **新增 LIM-11：Client 端的事件集合和伺服器不同**（第 3.4 節，敵對式檢查 S4）。
  - net 的 Client 用當場改套用刪除（`ReplicaWorld`＝`ExclusiveWorld<>`），所以 Client 也會送 `TargetDespawned<R>`。
  - 但伺服器的幽靈跟隨者不會複製到 Client，Client 永遠收不到。
  - 伺服器上被連帶刪的子，複製到 Client 時是哪一種，看 net 套用刪除的先後：
    - net 先刪父，子在 Client 本地被連帶，送事件。
    - net 明寫刪子，照條件 3 不送。
  - 這一段從程式讀出，未跑過；net 套用刪除的先後未確認。
  - 狀態寫「本卡發現、不修」：
    - 要在 Client 上反應的作者，在伺服器的 observer 裡寫 `Message` 或複製的狀態。
    - 有產品需要 Client 也收到一致的事件時，由 net Module 決定是否複製這個事件。
  - 動機例子的尾跡是表現層，多半在 Client 上跑，所以這一條要讓作者看得到。
- **想過、不新增的**：
  - Host 路不送事件：Host 路本來就不跑任何 hook 與 observer（P12），`Remove<T>` 也一樣，不是本卡的限制。
  - 事件的 `Target()` 可能不活著：`Commands::Trigger` 的目標本來就可能不活著，是既有的形狀（第 3.5.3 節）。
  - 送出時 id 可能已經是新身分：P7 沒有世代的既有後果，寫在事件的語意裡（第 3.5.3 節），不另列。
  - 幽靈目標 Y 本身沒有事件：這是語意，不是限制（第 3.5.4 節，Q4）。


### 15.3 #498

- **前提不變**：本卡仍然建在 #498 上，要等 #498 合併、主會話通知才動工。
- **程式**：修訂 1 已經寫的不變（`NetOf` 輸出幽靈、第 2 步抽函式）。修訂 2 加三件，都不改淨結果的走法：
  - 銷毀紀錄（在 #498 的銷毀處多記一筆）。
  - 候選收集。
  - `deliver`（`World.cpp:1503`）裡、`Commands::Trigger` 前面多送一份。
- **決定**：
  - N4（A＋另開卡）：已經由本卡取代（修訂 1）。
  - F-1（#498 的待開卡）：本卡做（第 5.8 節），#498 的 `rewired` 改成照每格最後一筆讀，和 N7 一致；獨立 commit。
  - N7（淨結果的單位是一次套用）：不變。Q5＝A 改的是「目標算不算活過」的判斷範圍（窗口），不是淨結果的單位。
  - Q2＝A、E5（幽靈與先加後拿的格不跑 hook／observer）：Q4＝A 時不變。Q4＝B 時另開卡重開（第 13 節）。
  - #498 宣告第 4 節的偏離第 1 點寫「GYO 的正路是 `Trigger`／`Message`」。那一點講的是作者自己用 `Trigger`／`Message`；本卡是 Kernel 自己推送事件，方向一致（用事件，不用格的副作用），但不是同一件事。
- **測試**：
  - E-12 的改判定（修訂 1）多斷言一則事件。
  - #498 其他的「net …」案沒有登記 `TargetDespawned<R>` 的 observer，不收集、不送，判定不變。從程式讀出，未跑過。
- **同步差分卡**（#499）：事件不取新的 stamp（`RunObservers` 在 `ownStamp` 為 false 時用同步點的 stamp，`World.cpp:778`），也不複製，所以 #498 宣告第 5.8 節「複製」那一點不受影響。共用 `mutations.json` 的處理照第 12 節。
