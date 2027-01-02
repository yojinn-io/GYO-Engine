<!-- batch: v8-arch-gyo2-net-whole-spawn -->
# 新出現的東西一次寫齊的事前宣告（`v8-arch-gyo2-net-whole-spawn`）

日期：2027-01-01。寫的人：存檔卡（Opus 5.6／high）。基準：master `e3885ac8f`。
**狀態：2027-01-01 使用者核准動工，做 A（原話「動工，修引擎」，主會話轉述）。第 9 節的停止條件照舊。**
**2027-01-01 使用者選「丟槍照 A 做」（`v8-arch-gyo2-net-whole-spawn-drop-a`，原話「可以」，主會話轉述）：只拿掉規則那處繞開，畫面那處留著。見第 6.3 節。**
**2027-01-02 使用者核准公開名字 `RollbackRestored`，與 `net.zh-Hant.md`、`rollback.zh-Hant.md` 的條文（`v8-arch-gyo2-rollback-restored-approved`，原話「核准。」）。之後要改名字或條文，先停下回報。**

由來：`rebuild-batch-plan.zh-Hant.md`〈後續小事〉「net 對新東西分兩次寫」。觸發是「存檔第 5 個 PR 合併後」，yojinn-io/GYO-Engine#780 已合併（`e3885ac8f`）。

## 1. 問題（遊戲的例子）

玩家手上拿釘槍，在倉庫頁把它和另一把釘槍對調。對局在同一個 tick 收走舊的、放上新的。Client 收到後：

1. 第 N 個 frame：舊槍拿掉，新槍出現，但只有「武器的時間」和「彈匣」，還不知道它是什麼、在誰的哪一格。
2. 同一個 frame，Client 從確認點重跑到現在。每一步都看到「手上那一格沒有武器」，於是自己換成拳頭。
3. 第 N+1 個 frame：「是什麼」「在哪一格」才寫進去，手再換回槍。

畫面上是手閃一格拳頭，拔槍聲多放一次。現在靠遊戲端兩處繞開（第 6 節），問題本身還在。

不只是槍。任何新出現在 Client 的實體，只要同時有「會回滾」與「不回滾」的複製元件，都會先缺一半跑一輪重跑。例：新看到的玩家，`PlayerBody` 會回滾、`CharacterKindId` 不回滾，`MovePlayers` 那一輪跳過他。

## 2. 前提：Engine 要解決

- 什麼時候把收到的值寫進 World，只有 net 與 rollback 決定。作者在第 N 個 frame 沒有辦法知道「還有一半沒寫」，只能猜（現在的兩處繞開就是猜）。
- 作者可以把 `Item`、`ItemIn` 改登記成會回滾，讓它們一起走入口。但使用者 2026-11-29 選了 U4 (a)（`v8-arch-gyo2-inventory-u4`）：只回滾每 tick 輸入會改的值，物品搬動只在對局改、Client 照收到的寫。這條不動。
- `rollback.zh-Hant.md` R-2 前提 1 說重跑的 System 只讀可回滾的資料。`SwitchWeapons` 讀 `Item`、`ItemIn`，嚴格說不符合，那是 U4 (a) 帶來的。這一批不把它變成符合，只保證「回滾把新實體放回來時，它的複製元件一起齊」，例外在第 8 節。

## 3. 原因（讀程式）

`engine/modules/net/src/Replication.cpp`，一個 frame 裡的先後：

| 時候 | 誰 | 做什麼 |
|---|---|---|
| frame N，`First` | `ApplyReplication` → `MakeEntity`（:1966） | 告訴入口「這個實體從 tick S 起存在」（`Entered`）；會回滾的值進入口；不回滾的值放進 `waitingDirect`，記 `notBefore = S`（:1978-1981） |
| 同上，尾端 | `ApplyReplication`（:2700-2735） | 交出確認點 C；檢查 `waitingDirect`：實體還不在 World，留著 |
| frame N，`PreUpdate` | `RunRollback`（`RollbackModule.cpp:114-132`） | 決定回到 C → 放回（這時實體才出現，只有會回滾的元件）→ **立刻重跑到現在** |
| frame N，之後 | 固定步、畫面 | 照樣只看到一半 |
| frame N+1，`First` | `ApplyReplication` 尾端 | 實體在了、上一個 frame 的確認點 ≥ S，才寫不回滾的值 |

要等不是疏忽：`net.zh-Hant.md` 第 13 節的 S1、B1。實體在 `First` 還不存在；而且同號的舊實體可能還在，要等回滾在 ≥ S 的確認點決定過，才知道 World 裡那個是新的。缺的是「放回之後、重跑之前」沒有讓 net 寫的位置，所以只能等下一個 frame。

不回滾的關係（`ItemIn`）走 `waitingRelationships`，等來源與目標，同一個尾端寫（:2737-2751），同樣晚一個 frame。

## 4. 重現

在 master `e3885ac8f` 的暫存工作樹上做，改動沒有提交。證據：主 checkout `build/evidence/v8-arch-gyo2-net-whole-spawn/`。

2027-01-01 在 Mac 實跑，**master 還重現得出來**。改動存成 `repro.patch`。

**只有 net 與 rollback**（`RollbackClientTests.cpp` 的範例遊戲；`Body` 會回滾、`Tint` 不會）：

- 不丟包、丟包 10% 加亂序，各三個 seed，共六次。每次 7 個新箱子，**每一個**都先只有 `Body` 沒有 `Tint`。
- 每個箱子有 10～16 個固定步看到它缺一半，frame 結束時還缺的是 1 個 frame。不需要丟包。

**遊戲**（關掉第 6.3 節的繞開，跑四條既有測試，每 step 畫 1 個與 4 個 frame）：

| 繞開 | `-hand-seen` 從倉庫對調 | `-hand-other` 看別人換槍 | `-hand-back` 剛到就收走、丟下、斷線 | `-hand-gone` |
|---|---|---|---|---|
| 兩處都留（master） | 過 | 過 | 過 | 過 |
| 關掉預測那處 | 紅：手或拔槍聲的次數不對 | 過 | 紅：丟下的情境（4 個 frame），槍沒有落地 | 過 |
| 關掉畫面那處 | 紅：手的畫面（`HeldView`）不見 | 紅：同左 | 過 | 過 |
| 兩處都關 | 紅 | 紅 | 紅 | 過 |

## 5. 別家怎麼做

| | 新實體什麼時候齊 | 出處（`~/Code/GitHome`） |
|---|---|---|
| bevy_replicon | 一則訊息裡一個實體的所有元件讀完才一次寫進去 | `bevy_replicon/src/client.rs:659-755`（`apply_changes`，結尾 `flush`） |
| lightyear（用 replicon） | 收 → 檢查 → 放回 → 重跑，都在同一個 `PreUpdate`、固定先後。不預測的元件在「收」就寫好，所以重跑前已經齊 | `lightyear/crates/replication/prediction/src/rollback.rs:142-152`、`:172-179` |
| Unity Netcode | 快照的元件逐一寫進 ghost（不分預測與否），整組排在預測迴圈之前 | `com.unity.netcode/Runtime/Snapshot/GhostUpdateSystem.cs:32`、`:239-289`；`PredictionTicking/GhostSimulationSystemGroup.cs:22-24` |

三家都是「重跑前就齊」。GYO 不同的是實體由回滾在確認點放回，不在「收」的時候生成（網路 PR-2 閘口 1 的 A）。所以取它們的先後，寫的位置放在「放回」與「重跑」之間。

## 6. 做法

### 6.1 rollback Module：放回之後跑一張 schedule

- 選了回滾策略的 World 多登記一張 schedule `RollbackRestored`（一個 stage）。`RunRollback` 在 `Restore` 成功之後、`Resimulate` 之前跑它（`ExclusiveWorld::RunSchedule`）。空的也跑，沒有回滾的 frame 不跑。
- 意思：可回滾的資料與存活的實體已經是確認點 C 的；`Tick`、時間、輸入還是現在的（重跑開始時才倒回，`StateRollbackStrategy.cpp` 的 `Resimulate`）。要在重跑前補東西的 System 掛這裡。rollback 不知道掛的是誰（R-3 不變）；沒選策略就沒有這張（R-4 不變）；`RollbackStrategy` 的掛點與簽名不變（R-1 不變），作者自己寫的策略也一樣跑到。
- 這時「重跑中」是舉起的（決定時就舉起），和放回時跑的 hook 看到的一樣。
- 作者的義務寫進條文：這裡只補**不回滾**的資料。寫可回滾的資料違反 R-2（第一次跑沒有這一段）。啟動檢查（AU-E6、RB-E7、RB-E8）不看這張 schedule，不為它加檢查。
- net 的前提寫進條文：net 照這個 frame 交出的確認點判斷能不能寫，所以策略要退回確認點。官方策略就是這樣；作者的策略若退回別的步，不能和 net 的複製一起用（介面允許退回任何較早的步，`RollbackStrategy.hpp:83`；net 現在也已經靠這點）。
- 前例：狀態機的進入與離開 schedule（`RegisterStateMachine.hpp:192-230`）就是在 `ExclusiveWorld` 的 System 裡巢狀跑。

### 6.2 net：等著的值改在那裡寫

- `ApplyReplication` 尾端寫 `waitingDirect` 與 `waitingRelationships` 的兩段（:2712-2751）搬成一個 System `WriteWaiting`，順序照舊。沒有等待的值就直接返回。掛兩個地方：
  1. `RollbackRestored`：有回滾的 frame，重跑前寫。
  2. 回滾的決定 stage、`RunRollback` 之後：確認點前進但不需要回滾的 frame（例：舊的走、新的來都落在兩個確認點之間，存活的沒變），同一個 frame 寫，不必等下一個。
- `ApplyReplication` 尾端不再寫，只留一個寫的地方。
- 「回滾決定過了」的判斷：原本看上一個 frame 交出的確認點，現在看這個 frame 的，加一個條件「確認點不超過 World 現在的 tick」。只看生成的那種（`notBefore` 不是 0）；只是值先到的，照舊只看實體在不在。關係的 `SpawnUndecided` 用同一個判斷。`Decide` 在確認點超前時會直接返回、什麼都沒決定（`StateRollbackStrategy.cpp` 的 `if (point > tick) return {}`）。現在的程式沒有看這點，這是讀出來的，沒有重現過。
- 標 `MarkOneEnd`，決定 stage 所在的 schedule 照 `KeepPeerInBeing` 的取法。和 `NotifyReplica` 不宣告先後（動工時改，原本寫要宣告）：兩者碰 `NetReplicaState` 的不同欄位，誰先都一樣；而作者可以把決定 stage 換到 `PreUpdate` 以外，這時宣告的先後可能和 stage 的先後相反，World 會建不起來（D-E5）。

wire 格式、協議版本、伺服器端的 net 都不動。拿掉遊戲的 `arriving` 會改 `SwitchWeapons` 讀的東西，遊戲的一致性指紋跟著變（推論，沒有算過），新舊版連不上，和一般改版一樣。

### 6.3 遊戲：拿掉規則那處繞開，畫面那處留著

- `PvpWorld.cpp` 的 `SwitchWeapons`：`arriving` 查詢、兩個用到它的條件、說明。
- `ClientWorld.cpp` 的 `heldComing`、`ClientExchange.hpp` 的欄位：**留著，改寫註解**。原本也要拿掉；W5 在拿掉後變紅（看別人、單機各 1 個 frame 沒有手），停下後使用者選留著。它現在擋的是下一點說的那一步。
- **丟槍後空一步的來源**（動工前讀出來，W5 證實）：手上的槍被丟下的那一步，`MoveItems`（`PostUpdate`）拿走槍，下一步 `SwitchWeapons`（`Update`）才換成拳頭。中間這一步那一格沒有武器，現在 `heldComing` 順便蓋住了。別的玩家與單機，手會消失一步；聯機的自己不靠這處：丟槍那一步的確認點會引起回滾，同一個 frame 就重算成拳頭。2027-01-02 在 Linux 拿掉畫面那處、一步畫 4 個 frame 量過：延遲 0～7 個 frame 無丟包 11 次、丟包 10%、20%、30% 各 8 次，沒有一個 frame 沒有手。比過的另外兩個做法：接受這一步；讓 `MoveItems` 在丟的同一步換手（會推翻 `item-funnel-refactor-declaration.zh-Hant.md` 第 4.3 節的「換武器只由 `SwitchWeapons` 寫」）。

### 6.4 比過的做法

| 做法 | 為什麼不選 |
|---|---|
| **A. 放回後跑一張 schedule（建議）** | — |
| B. rollback 收一個回呼函式，放回後叫它 | 行數差不多。但寫 World 的是一個登記表裡看不到的函式，不在 schedule 的順序與檢查裡；現有前例都是 schedule |
| C. `RunRollback` 拆成「放回」與「重跑」兩個 System，net 排在中間 | 沒宣告先後的 System 也可能排進中間，看到停在確認點的 World |
| D. 不回滾的值也進入口，由 `Restore` 放回 | `RestoreSet` 以「整欄」為單位，沒列的格子會被拿掉（`Params.hpp` `RestoreSet::Column`）；要替不回滾的型別另開一種「只放、不比、不記」的欄，每個策略都得照做 |
| E. 照 lightyear，在 `First` 直接生成實體 | 推翻閘口 1 的 A，存活集合要重做；`net.zh-Hant.md` RC-NT9 已把它列為成本超出預算時才檢討 |
| F. 遊戲把 `Item`、`ItemIn` 登記成會回滾 | 推翻使用者的 U4 (a)；別的作者照樣踩到 |
| G. 不修，留著兩處繞開 | 行為上堪用。代價是第 1 節的情況每種東西都要各自繞；預測那處看的是整個 World，別處有槍沒到齊時，丟槍後手會晚換 |
| H. net 把寫入掛在固定步最前面，不加新 schedule | 沒有試做，照程式比：rollback 不用動，但每一步都要跑一次；要保證排在作者所有 System 之前；net 登記時未必知道作者的固定步叫什麼；等於在會重跑的 schedule 裡寫不回滾的資料，正是 AU-E6 對作者禁止的事 |

## 7. 測試

### 7.1 新的判定

| # | 判定 | 測試 |
|---|---|---|
| W1 `[nt-k3-whole]` | 實體在 Client 出現時，不回滾的複製元件都在：每一步（第一次跑與重跑）與每個 frame 結束時都沒有「有 `Body` 沒有 `Tint`」的箱子。無丟包一次、丟包與亂序三個 seed | `RollbackClientTests` |
| W2 `[nt-k3-whole-relationship]` | 物品與持有者同一 tick 新來：重跑的每一步，物品都已經在持有者身上 | `RelationshipReplicationTests` |
| W3 `[nt-k3-whole-no-rollback]` | 確認點前進但沒有回滾時，等著的值在那個 frame 寫進去 | `RelationshipReplicationTests` |
| W6 `[nt-k3-whole-ahead]`（動工時加，守「確認點不超過現在的 tick」） | Client 落後確認點時，不先把不回滾的新值寫在會回滾的還是舊值的實體上 | `RelationshipReplicationTests` |
| W7 `[nt-k3-whole-first]`（審查後加） | 決定階段設在 `First` 時，用這個 frame 的確認點決定，兩種值同一個 frame 到齊 | `RelationshipReplicationTests` |
| W4 `[rb-restored-schedule]` | `RollbackRestored` 在放回後、重跑第一步之前跑一次；可回滾的資料是確認點的、`Tick` 還是現在的；沒有回滾就不跑；作者自己寫的策略也跑到 | `StrategyTests` |
| W5 `[pvp-hand-dropped-seen]` | 別的玩家丟下手上的槍、單機丟下手上的槍：手的畫面不准消失 | `ClientTests` |
| L11（既有） | 從倉庫拿槍、對調，手只換一次。拿掉規則那處後要照樣通過，加一個「丟包 10% 加亂序」的情境。那裡只看手換一次、拔槍聲有播；收拳那聲看有沒有看到收拳（第 8 節） | `ClientTests` |

### 7.2 會動到的既有測試

| 測試 | 守的性質 | 怎麼改 | 誰續守 |
|---|---|---|---|
| `SwitchTests.cpp:411`「a weapon known by its timing alone…」`[pvp-hand-coming]` | 繞開的行為 | 刪。只剩第 8 節的例外還會有這種狀態 | W1、W2、L11；「沒有槍就換掉」由既有的 `[sw-empty-hand]`、`[sw-both-ends-gone]`、`[ws-target-gone]` 守 |
| `ClientTests.cpp:22966`「a gun on its way into the hand…」`[pvp-stash-hand-back]` | 槍剛到就被收走、丟下、斷線，手最後和對局一致 | 前提「只看到一半」不會再成立，改成「剛看到新槍的那個 frame」，三個情境與結果照舊 | 同一條 |
| `RelationshipReplicationTests.cpp:1680`「an item picked up by a holder coming in waits for it, its other values do not」`[nr-k3-direct-waits]` | 關係等持有者時，物品其他不回滾的值不跟著等 | **會變紅**：它要看到「`Secret` 在、關係還沒在」的 frame，那正是晚一個 frame 造成的。改成把 tick 30 的值擋住幾個 frame，讓持有者真的晚到 | 同一條 |
| 同檔 `:1711`「an older value that waits…」`[nr-k3-older-waiting-dropped]` | 較新的關係寫了，較舊的等待值要丟 | **會綠但不再走到那段**：舊的值同一個 frame 就寫掉了，突變 `nr-k3-older-waiting-kept` 會存活。同樣把值擋住，並 `REQUIRE` 新值到的時候舊值還在等 | 同一條 |
| `RollbackClientTests.cpp` 的 S1 a（`withoutTintSoon`，tick 60 生成、61 拿掉 `Tint`） | 等待中的值，元件被拿掉就不准再寫 | **會綠但不再走到那段**，搬成獨立的測試「taken off in the frame its entity comes in」：伺服器跑 tick 60、61 之後 Client 才跑一個 frame，兩件事同一個 frame 到。現在沒有突變守 `TakeOffWire` 清等待值那段，補一條 | 搬出去的那一條 |

判定不改、但寫入的時候提早一個 frame，動工時要整組重跑確認的：`net.k3`、`net.relationship`（上表以外的 `[nr-k3-…]`、`[nr-conservation]`）、`net.placed`、`net.diff`、`net.spawn_budget`、`rollback.*`、PvP 的 World 與 Client 全組。S1、B1 的既有判定（`k3: S1 b…` 兩條、`k3: with losses…`）是這一批最重要的回歸：它們守「不能太早寫」。

這張清單是讀程式列的，第一版就漏了三條（敵對式檢查找到）。所以動工的第一步是只改 Engine、跑完 net 與 rollback 的測試，用結果定清單，再改測試。

突變清單：

- `net_mutations.json` 三條的 `find` 在搬走的段落，要改：`nt-k3-waiting-not-written`、`nt-k3-whole-not-taken-off`、`nt-k3-spawn-written-before-decided`。守的性質都不變。`nr-k3-older-waiting-kept` 的 `find` 不變，要重跑確認還抓得到。
- 新增：放回後不跑那張 schedule；`WriteWaiting` 少掛第 2 處；不看「確認點不超過現在的 tick」；`TakeOffWire` 不清等待值；`WriteWaiting` 少掛 `RollbackRestored`；確認點在決定之後才交出。六條都跑過、都抓到（2027-01-02）。留在清單的只有「`WriteWaiting` 少掛第 2 處」（`nt-k3-waiting-only-in-rollback`）：壞了 Client 會一直缺值，那一行也沒有自動產生的突變。其他五條照「突變預設不留」跑完就拿掉：四條壞了之後會在下一次決定時自己補正，`TakeOffWire` 那條同一行能自動產生等效的。守著的測試都留著。
- 自動產生的存活補了一條：回來的實體不再帶的元件要拿掉，即使它同時帶著別的等待值（`[nt-k3-whole-no-rollback]` 加一個關係）。
- 遊戲端繞開的七條手寫突變（`hand-judged-empty`、`hand-change-given-up`、`hand-judged-empty-seen`、`hand-waits-for-players`、`hand-own-flashes`、`hand-other-flashes`、`hand-kept-dead`）只在存檔卡的暫存清單，不在 repo 的清單，隨程式一起作廢。

### 7.3 文件

`net.zh-Hant.md` 第 13、15 節（含 :471「上一幀寫的確認點」；「出現後的那一幀寫」改成「放回後、重跑前寫」）；`rollback.zh-Hant.md` 加 `RollbackRestored`；`pvp-save-safehouse-taken-declaration.zh-Hant.md` 第 3.2、11 節加一句「繞開已拿掉」。過時的註解：`Replication.hpp:664-680`、`SoundCuesTests.cpp:690`。條文的最終文字在合併前核准。

## 8. 不解決的

- **已經在的實體，會回滾與不回滾的值仍可能差幾個 frame。** 結構更新一到就寫不回滾的值，會回滾的等確認點；值的封包丟了或晚到時，兩者分開。實測：同一 tick「來一個新箱子、舊箱子拿掉 `Tint`」，每種丟包 210 次。不丟包、丟 2% 與 10%（加亂序）都在同一個 frame（10% 有 2 次沒量到）；丟 20% 加亂序時 204 次裡有 1 次差 2 個 frame（另外 6 次沒量到）。沒量到的原因沒查。平常不分開，是因為結構重送到的時候，較新的值多半已經在等它，確認點當場前進（讀程式推的）。分開本身是現在的規則（`net.zh-Hant.md` 第 13 節），這一批不動。
- 因此，「新槍 Client 沒見過、被換下的舊槍 Client 還看得到」（例：和地上或別處的東西對調）時，丟包嚴重的話，舊槍可能先離手、新槍晚幾個 frame 才來，中間仍會是拳頭。今天也一樣：預測那處繞開要 World 裡已經有「只有時間」的槍才有用。還沒換成拳頭的那一步，畫面那處會蓋住。範例遊戲只有幾個實體，真的遊戲一個 tick 的值會分成多個封包、要到齊才確認，所以會比上面的數字常見，多常沒有量。不為它加條件；L11 加丟包 10% 的情境，那裡不准閃。
- **剛來就走的實體仍可能缺一半。** 生成（S0）與退出（S1）都收到了，但確認點還在兩者之間（值的封包丟了）：收到退出時等待的值就丟掉，回滾卻照確認點把實體放回，只有會回滾的元件，直到確認點到 S1。今天也一樣。例：槍剛拿到手就被收走又丟包，拿掉預測那處後，手會提早幾個 frame 換成拳頭；槍本來就要走，所以接受。同一格連換兩次（槍 B、再槍 C）而且值的封包連續丟失時，手會閃一次拳頭、多一次拔槍聲；以前預測那處會擋住（設計審查指出，讀程式推的，沒有重現、機率沒有量）。不為它加條件。
- **空手從倉庫拿槍，有時少一聲收拳聲。** 遊戲的規則是看到收拳才播；Client 晚 7 步以上才知道換手時，收拳的 6 步已經過完，直接到拔槍。這一批不改這條規則，但丟包時會比以前常見：以前新槍只到一半，換手被迫多等一個 frame，有時剛好看到收拳。2027-01-01 在 Mac 量，同一組封包種子配對，每種 20 次，沒播到的次數：來回約 50 毫秒無丟包，master 20、這一批 20；丟包 10% 從取槍開始，2、4（多的 2 次兩邊的 Client 領先量不同，不能算這一批）；丟包 10% 先持續約 10 秒，8、14（多的 6 次領先量都相同，是這一批造成的）。拔槍聲每次都有播。要不要補另外登記（主會話）。撿地上的槍沒有量。
- 不減少回滾次數（RC-NT9 照舊）。

## 9. 行數、模型與檔位、停止條件

讀程式估的，沒有寫過原型：

| 部分 | 加 | 減 |
|---|---|---|
| Engine（rollback 約 25、net 約 85，其中約 45 是搬） | 110 | 50 |
| 遊戲 | 10 | 25 |
| 測試（含突變清單） | 320 | 90 |
| 文件（不含這份） | 35 | 10 |
| 合計 | **約 475** | **約 175** |

一個 PR，不拆：只做 Engine 而留著兩處繞開，L11 就看不出根因修好了沒有。上限 600 行（加），超過就停下回報。

上段：動 `engine/**`、公開介面（多一張 schedule）。

| 工作 | 模型／檔位 | 理由 |
|---|---|---|
| 實作 | Opus 5.6／high | 既有設計上的跨 Module 修改 |
| 設計審查（敵對式） | Opus／high | navigator 的規則 |
| 純粹 Code Review | Fable／high | Engine 機制 |
| 第 7.2 節的檢證 | Opus／high | 刪一條、改四條既有測試 |

停下回報：

1. 第 7.2 節的表以外，有既有測試要改判定才會過（含 S1 b、B1、其他 `nr-k3-*`）。
2. 拿掉繞開後，L11 在沒有丟包時還會閃。
3. 要動 Kernel、wire 格式或 `RollbackStrategy` 的簽名。
4. L11 的丟包 10% 情境會閃。
5. 超過 600 行。
6. W5 在拿掉畫面那處後變紅。（2027-01-01 碰到，使用者選留著那處。）

合併前核准：`RollbackRestored` 的名字與條文、`net.zh-Hant.md` 改後的文字（2027-01-02 已核准）。

## 10. 要使用者決定的

- **Q1：動不動工。** A：照這份做，修在 Engine，拿掉遊戲端兩處（建議）。B：不做，留著兩處繞開，之後再碰到第三處時再做。

## 11. 沒有查清楚的

- 第 8 節的丟包是 net 的範例遊戲量的，沒有用真的遊戲量。
- 行數與會動到的測試是讀出來的，沒有先做原型試跑。

## 12. 敵對式檢查

2027-01-01，Opus／high，只讀程式，沒有建置。沒有推翻做法 A。照它改的：第 7.2 節補三條測試、更正突變清單；第 2、8 節收窄保證並寫出例外；第 6.1 節補 `Tick` 的狀態、作者義務、net 對策略的前提；第 6.2 節的條件只看生成的值；第 6.3 節的副作用與 W5；第 6.4 節的做法 H；行數上調。

## 13. 提交前的審查

2027-01-01，併入 master `ad8f71520` 之後。設計審查（敵對式，Opus／high）與純粹 Code Review（Fable／high，Engine 機制），都只讀程式。都沒有推翻做法 A、沒有必須修的。

- 已改：`heldComing` 的註解；W5 第三個情境改成讓消息落在兩步之間（設計審查讀程式推論「聯機的自己也靠畫面那處」，量過沒有重現，見第 6.3 節）；決定階段設在 `First` 的測試與突變；條文補例外、先後與守衛。
- 不在這個 PR 改，另記後續：rollback 沒有對外說「決定到哪一點、在哪裡決定」，net 用自己交出的確認點與 `Tick` 推算，掛載的 schedule 也各解一次。現在的前提寫在條文裡；要改就是多一個公開介面。

第 7.2 節的檢證（Opus／high，2027-01-02，對照 Linux 的實跑紀錄並自己重跑）：表裡五條與 L11 都成立，沒有放寬後沒人守的性質，表外沒有既有斷言被放寬。L11 丟包情境重跑 15 次全過。突變 70 條的結果在 PR 說明。沒有證到的：「換手途中、要換去的那一格被對調」沒有遊戲層的測試，靠 W1、W2。
