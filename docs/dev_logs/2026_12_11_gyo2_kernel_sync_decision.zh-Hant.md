<!-- batch: 2026_12_11_gyo2_kernel_sync_decision -->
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

## 使用者決定與查證

2026-12-11 補，同一張卡、同一個模型與檔位（Fable／high）。程式依據改為 `origin/gyo2` 的 `fa313bfcd`（已 merge 進 worktree，HEAD `c4c1f38c9`）。沒有執行建置或測試；只改決策材料與本檔，不 commit。

- **決定**（HANDOFF `v8-arch-gyo2-1211-kernel-sync-net-result`，`docs/architecture/target/v2/HANDOFF.md:1126`）：Q1＝C、Q2＝A、**Q3＝B（和本卡推薦的 A 不同）**、Q4＝A。Q3 的理由是使用者 11-30 的 `v8-arch-gyo2-net-tick-as-commit`（`HANDOFF.md:585`）「一個 tick＝一次 commit，只送淨結果，不寫特例」；11-11 接受過的「生成勝出」（K.3 第 12 項）被它取代。本卡推薦 A 時沒有翻到 11-30 這一筆。寫成決策材料第 9 節；第 5 節原文不改，只在第 5.2 節末加一行指向第 9 節。
- **查證一（11-11「先刪再生」照淨結果＝替換）：部分成立。** 同一次套用裡 Despawn 記在 Spawn 之前時照舊是替換；生成的 `IdAlive` 是在第 2 步之後判的（`engine/ecs/kernel/src/World.cpp:1122`），所以替換走得到（`tests/common/kernel/SpawnRejectTests.cpp:346`、`:772`）。不成立的兩層：舊 id「先生再刪」從替換變成刪除（先後開始有意義；DI-KS 9 與 K.3 第 4 項的「對窗開始時不存在的 id 無作用」要改）；跨 System 而 `Despawn` 沒有衝突邊（`Params.hpp:717`～`:729`）時，實體在不在由登記順序決定、不列 `TieBreaks`，權威的 fingerprint 也不收只有 Despawn 的 System（`engine/modules/authority/src/Consistency.cpp:83`～`:112`）。四種情形的對照表在第 9.3 節。
- **查證二（11-15 的生成拒絕不衝突）：部分成立。** 一個 id 一筆 Spawn 時不衝突。「看窗開始時活不活著」和程式不同（程式看第 2 步之後）。一個 id 有兩筆以上 Spawn、中間夾 Despawn 時，`HANDOFF.md:83` 的「同一個記錄者留第一筆」要改成只比最後一筆 Despawn 之後的；兩個記錄者若也照位置判，會把 `HANDOFF.md:83` 當初拿掉的「結果看登記順序」帶回來（建議兩個記錄者照舊全丟、不看位置）。
- **對停止條件的影響**：主會話加的「若要重開 F-13（`World.cpp:1067`～`:1154`）的規則就停」在 Q3＝B 之下事前就會碰到；「連帶刪除（`:955`～`:1045`）」看「同一窗生成又刪除的目標，它的子實體要不要跟著消失」選哪一個；`Despawn` 沒有衝突邊那一點不在這兩條裡。建議三點都寫進實作卡的事前宣告、動工前核准時看，不留到實作段。兩段行號核對過，正確。
- **另外看到**：格的淨結果要不要以實體的最後一筆 Despawn 為界（Insert(X)→Despawn(X)→Spawn(X) 今天會落在新的 X 上，未確認）；`GroundItems.cpp` 的 Split 後整疊併走是同一個形狀（`:445`～`:456`），走不走得到未確認。
- **行號**：merge 之後 `GroundItems.cpp`（一律少 5 行）、`PvpWorld.cpp`、`ClientWorld.cpp` 的行號變了，對照表在決策材料第 9.7 節；本檔〈發現〉裡的 `GroundItems.cpp:410`～`:412` 現在是 `:405`～`:407`。`engine/`、`tests/common/kernel/`、spec、`kernel.zh-Hant.md` 沒有變。
- **估時**：主會話記的約 2.5～4 天沒有含上面幾項定義的改寫；本卡不重估。
- **模型的經過**：這一段開始後，主會話一度誤判這是 `agents/navigator.md` 的預設範圍，要改用 Opus／high。卡片停掉 Fable 子 agent，另開 Opus 子 agent。之後主會話更正：這段也在使用者對本卡的 Fable／high 指定之內。卡片停掉 Opus 子 agent，恢復用 Fable 接著做。兩個被停掉的子 agent 都沒有留下改動，本段內容全部出自 Fable。卡片（Opus 5.5）逐點核對了兩點查證引用的程式行號：`World.cpp:955`、`:1122`～`:1149`，`Params.hpp:717`，`Scheduler.cpp:104`～`:122`，`SpawnRejectTests.cpp:346`，`WorldTests.cpp:500`，`kernel.zh-Hant.md:48`，`spec.zh-Hant.md:1209`。

## 未確認

列在決策材料第 7 節，共 12 項。主要：Unreal Mass 未讀引擎源碼；`PeerControls` 的同型未重現；「沒有程式依賴 Insert 贏」未執行；J-32 的 golden 在 C 之下不變是讀劇本推的；工時都是估計。

## 時間

約 20 分鐘（10:34～10:51，wall-clock；時間盒子 2 h）。

第二段（使用者決定與查證）：結束於 16:59。中途被誤停一次、context 壓縮一次，起點沒有記下，未計時（時間盒子 1 h）。
