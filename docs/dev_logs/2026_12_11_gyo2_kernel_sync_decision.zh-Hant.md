# 2026-12-11 Kernel 同步點套用延遲指令的順序：決策材料（`v8-arch-gyo2-1211-kernel-sync-decision-card`）

Owner：決策卡（GYO2 重建主會話開出；使用者 2026-12-11 在 side chat「決策清單」第 4 件，經 side chat 轉主會話，`docs/architecture/target/v2/HANDOFF.md:1121`）。分支 `claude/gyo2-kernel-sync-decision`（從 `gyo2` 開）。作者 Fable／high（Fable 5.2，單一 agent，沒有再開子 agent）——使用者本案指定，和 `agents/navigator.md` 的一般規則不同，依 `AGENTS.md` §2-6。決策材料：[kernel-sync-apply-order-decision.zh-Hant.md](../architecture/target/v2/research/kernel-sync-apply-order-decision.zh-Hant.md)。

## 前提

1. 研究卡 PR #489（head `5cf702ead`，尚未合併）比了 A／B／C／D1／D2，推薦 C。使用者 2026-12-11：「這個是重大決策，目前我沒有足夠的資訊做」，要一份整合各家核心思想與取捨、GYO 現狀、影響、代價、好處（機制或功能）、擴展性的材料。
2. 程式依據 `gyo2` 的 `4bcdcd48a`（worktree HEAD `3ec6e80e5`，只多一個改 HANDOFF 的 commit）。研究分支從 `91e90e2f3` 分出，不含 #480、#481。
3. 只寫兩個檔（決策材料與本 dev_log），不改程式、不重做研究、不 commit。沒有執行建置或測試。

## 做了什麼

- 讀 `World::ApplySync`（`engine/ecs/kernel/src/World.cpp:869`～`:1402`）全段、`Params.hpp` 的 `Commands` 與 `Restore`、`Executor.cpp` 的 `RestoreFrom`、`Scheduler.cpp` 的 `ConflictBetween` 與同步點的節點。
- 對照研究頁的行號：`World.cpp` 這一段在 #481 之後一律多 47 行；其他差異列在決策材料第 6 節。
- 翻歷史：HANDOFF `v8-arch-gyo2-sync-order-keep`（`:47`）、`-no-ambiguity-detection`（`:138`）、`-1211-merge-475-487-482`（`:1117`）；spec A.8、F.1、F.2、F.7、F.8、K.3；entity-store DI 4；DI-KS 5、9、10、27；`system-contract-page.zh-Hant.md` 第 5 點。
- 權威、回滾、複製：`authority.zh-Hant.md` DI-A 5、8、12 與 `ServerAuthorityStrategy.cpp`；`rollback.zh-Hant.md` R-2 與 `StateRollbackStrategy.cpp`；net 的 Client 端寫入（抽查三處）。
- 掃遊戲層與 Module 層全部的延後 Remove（`git grep`），逐處看 Insert 與 Remove 會不會落在同一窗、同一格。
- 實數突變：`ApplySync` 範圍內 `find` 字串命中的有 150 個（kernel 目錄 144、orchestration 6），第 3～5 步 18 個。
- 各家：抽查研究頁引用的 Bevy 六處、flecs 三處、Unity 兩處、MassSample README，都對得上。另外自己讀了 Bevy 的 `Command` trait、佇列的註解、每筆之後的 flush、關係的 `on_insert` hook、insert／remove 的觸發順序；flecs 的 `docs/ObserversManual.md`、`docs/Systems.md`；Unity 的 `Documentation~`；bevy_replicon（加選的一家）的訊息格式、Client 端套用順序、`DeferredEntity`。Mass 讀了 Epic 官方概觀頁（沒寫指令的先後），引擎源碼未讀。

## 發現

- **GYO 對 Resource 已經照記錄先後**：第 7 步依 (ResourceId, planPos, recSeq) 逐筆套用，`SetResource` 後 `RemoveResource`＝不在，有測試守（`tests/common/kernel/ImmediateChangeTests.cpp:978`～`:992`，`[ks-s6-record-order]`）。規格 F.1 的 `resourceOps` 一個佇列帶鍵，元件的 `removes` 是另一個不帶鍵的佇列。研究頁沒寫到。
- **另一處潛在同型**：`games/object_fps_pvp/src/world/PvpWorld.cpp` 的 `PeerControls`——五個 System 同在 Frame 的 update stage，用 Resource `SeatedPlayers.byPeer` 當帳本、用指令對齊元件；前面的 System Insert、後面的 System Remove 同一個 peer 時，帳本與元件不一致。跨 System，所以 D1 修不到、C 修得到。**靜態讀出，沒有寫測試重現。**
- **I4 的帳本不是繞道**：`step.taken` 等是用來讀這一步自己做過的事，任何選項下都要；繞道只有 Drop 的那一個判斷（`GroundItems.cpp:410`～`:412`）。
- **Q-C3 比研究頁寫的複雜**：`OutOfReach` 那條規則是使用者 2026-12-11 隨 #475 核准的，而且它同時擋著「同一步撿起再丟下，別人的 `Revealed` 不會被忘掉」的問題；拿掉要把 `ForgetHolder` 加回來。
- **權威、回滾、hash、複製不依賴「分階段」本身**：依賴的是決定性（(planPos, recSeq) 唯一＋Serial）與兩端同版本。`World::Summary` 只雜湊狀態；回滾記狀態、`Restore` 一格一筆；複製送狀態。Engine 內沒有記錄延遲指令的格式。
- **各家的共同點**：沒有一家同時拿到「照記錄順序」「批次效率」「不依 System 先後」；會重排的實作（flecs、bevy_replicon）都先把同一格收斂成淨結果才重排；hook 與事件的先後是最先被放棄的（flecs 明文）。
- **研究頁的估計偏低的兩處**：`ApplySync` 的突變「至少 24 個」實為 150 個（影響 B）；C 沒有逐項列關係來源格的組合（I4 的 `ItemIn` 就是關係的來源）。

## 結論（交使用者）

推薦 **C**（同研究頁），理由的重心不同：它是機制自己的一致性（同一個鍵的延後紀錄，Insert／Insert 與 Resource 都照 (planPos, recSeq)，只有元件格的 Remove 對 Insert 例外），不是為 I4 開的例外。工時本文估 1.5～2 個工作天（研究頁約 1 天）；B 估 6～10 天（研究頁 4～6 天）。

「如果推薦錯了」最可能的五處寫在決策材料第 5.2 節：(1) 使用者更看重「跨 System 結果固定」→ 該選 D1；(2) 之後需要逐筆通知或自訂指令 → 該直接做 B；(3) 實體層（先生成再刪除）很快也要修 → Q-C2 該一起做；(4) 關係來源格讓工時變大；(5) 有程式依賴「Insert 贏」而靜態讀不出來。

要使用者決定的四題（決策材料第 5.3 節）：Q1 選 A／B／C／D1／D2；Q2 原本不在的格先加後拿，跑不跑 hook（推薦不跑）；Q3「先生成再刪除→活下來」要不要一起改（推薦這次不改、登記後續小事）；Q4 I4 的 `OutOfReach` 留不留（推薦留）。

## 未確認

列在決策材料第 7 節，共 12 項。主要：Unreal Mass 未讀引擎源碼；`PeerControls` 的同型未重現；「沒有程式依賴 Insert 贏」未執行；J-32 的 golden 在 C 之下不變是讀劇本推的；工時都是估計。

## 時間

約 20 分鐘（10:34～10:51，wall-clock；時間盒子 2 h）。
