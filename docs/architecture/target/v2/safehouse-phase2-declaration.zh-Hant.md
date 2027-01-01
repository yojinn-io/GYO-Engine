<!-- batch: old-architecture-target-v2 -->
# 小宣告：安全屋第二期——S0 Match 換 World 的試做、E2 遠征的換段（`v8-product-safehouse-spike`、`v8-product-expedition-legs`）

任務卡（安全屋第二期）2026-12-09。作者 Opus 5.5／high。上層：主會話（架構師）。一條功能線、S0 與 E2 各一個 PR（基底 `gyo2`）；本份是兩批共用的宣告，先以 draft PR 交動工前核准。

**動工前核准（2026-12-09）**：使用者本人在本卡（任務卡「安全屋第二期」）說「照建議，核准」，對象是本份 head `98cf6dcc7`（PR #463）。核准的是 S0 → E2 的範圍、判定與停止條件；第 4 節四題都照推薦：**Q-E2-1 A**（等連著的人都出發、都好了才換段）、**Q-E2-2 A**（過場在舊 World 播）、**Q-E2-3 B**（出貨的 `safehouse_team` 改成兩段，第二段 `kiriyu_extraction_250m`／`training`）、**D20 A**（本機安全屋的門照單人出發，屬 S5）。已轉主會話記 HANDOFF。第一期的核准（`v8-arch-gyo2-approve-414-phase1`）不涵蓋第二期，這一筆才是第二期 S0、E2 的核准；S5、S2 不在內。
**現況（2026-12-09）**：S0 實作完成，結果在第 2.6 節：A1 成立（停止條件都沒觸發），E2 可以動工；E2 要改的一點是 Client 必須讀 `ServerWorldReplaced` 跟著換（現有的比對失敗重建不會觸發）。S0 與宣告在 PR #463，L1 三平台通過（run 48120827014，head `e37c24464`），已合併進 `gyo2`（`4b23bb7d3`）。E2 實作完成，結果與偏離在第 3.7 節（分支 `claude/gyo2-expedition-legs`，PR 見第 3.7 節）。
開卡：HANDOFF `v8-arch-gyo2-safehouse-phase2-render-c4-cards`（使用者「照建議，開卡」：先寫 S0 → E2 的小宣告，D20 列題，停下等核准）。

依據：
- #414 研究 `docs/architecture/target/v2/research/safehouse-prep-phase-research.zh-Hant.md`（修訂 5＋D5；第 3.3、6.4、7、10、11 節）。
- 第一期宣告 [safehouse-phase1-declaration.zh-Hant.md](safehouse-phase1-declaration.zh-Hant.md)（E1、T、S1、S4）。
- 過場產品批 [cutscene-product-deploy-shot-declaration.zh-Hant.md](cutscene-product-deploy-shot-declaration.zh-Hant.md) 修訂 3（第 8 節：原則、V4 交 E2、B4／B5 歸 E2），已合併（#443）。
- 流程規格 [GameFlow](../../../../games/object_fps_pvp/docs/game-flow.zh-Hant.md)（`v8-arch-gyo2-game-flow-doc`）。

讀的是本機 `gyo2` `6431888d3`（含 #443、#448、#455、#459、#460）。程式現況以這個 commit 為準；研究文件寫的現況有幾處已經過時（第 1.2 節）。

---

## 0. 結論先講

1. **S0** 只寫測試，不改出貨的程式：在測試裡讓 PvP 的 Match 換兩次 World（A → B → A），把研究第 10.1 節第 1、2、3、6 點（「還沒實際跑過的」）逐項跑出結果。結果決定 E2 能不能照現在的形狀做，做不到的列進 E2 或停下回報。
2. **E2** 讓遠征真的換段：安全屋的門在「後面還有一段」時，不再讓大家回大廳，而是全隊一起進下一段；`after_last: first` 讓最後一段結束後回到第一段。Engine 不改：換 World 的機制（net 的世代、連線保留、整份重送）已經有（第 1.3 節）。
3. **要使用者決定的有四題**（第 4 節）：
   - **Q-E2-1** 生存（`departure: each`）和「整個 Match 一起換 World」（D2 A1）衝突：Match 什麼時候換？推薦 A：等連著的人都出發而且好了才換。
   - **Q-E2-2** 過場放在舊 World 還是新 World 播（過場卡的 V4，交 E2 定）。推薦 A：照 #443 在舊 World 播，換段之後由 loading 頁蓋住新 World 的生成。
   - **Q-E2-3** 出貨的「セーフハウス」遠征要不要改成兩段，讓使用者 12-07 試玩看到的「出發就回大廳」在 E2 就消失。推薦 B：改成「安全屋 → `kiriyu_extraction_250m`（訓練場地：不讀不寫存檔）→ 回安全屋」。
   - **D20** 生存撤離後回到本機安全屋，門打開時做什麼（#414 留下的題目，屬於 S5）。推薦 A：照單人出發。
4. **S5、S2** 排在正式地圖那一期（P19），本份只寫依賴（第 5 節）。

---

## 1. 前提與現況

### 1.1 前提（已定，本份不推翻）

| # | 前提 | 出處 |
|---|---|---|
| P2-1 | 段與段在同一個 Match 程序換 World（A1）；Gateway 外部協議 v1 的形狀不變 | #414 D2（第 11.5 節）、`v8-arch-gyo2-safehouse-414-rev4-answers` |
| P2-2 | 遠征是遊戲的資料；Engine 只提供換 World 的機制。「這一段結束」放在地圖的 scene（安全屋的 `deploy` 門）；遠征只照順序列段 | #414 第 6.4.1、6.4.3 節；D16 A |
| P2-3 | 一個 Product 只有一個帶 net 角色的 World | net D-3；`engine/modules/net/include/engine/net/NetService.hpp:103-104` |
| P2-4 | Client 不讀遠征的順序：Match 說這一段的 arena 與場地，Client 照它建 | #414 第 3.3 節；第一期 E1-J4、T 的 Q-T1 A（`MatchInfo::stageId`） |
| P2-5 | 過場是體驗、loading 是流程；玩家「好了」＝ loading 完成 ∧（過場播完 ∨ 已跳過）；權威端只在同步點等「好了」 | GameFlow 第 2 節；`v8-arch-gyo2-cutscene-loading-principle` |
| P2-6 | 出貨的 `survival` 用 `departure: each`（各自出發）；`together` 只在測試裡用 | 過場宣告 U5 B、U6 A（`v8-arch-gyo2-cutscene-product-approve-r2`） |
| P2-7 | 同步點只等連著的人（保留座位中的不擋別人） | 過場宣告 V3 A；第一期 S1-J5 |
| P2-8 | 先做核心：正式地圖、怪物、掉落、解謎放在一起；S0、E2 不需要正式地圖 | P19 `v8-arch-gyo2-core-first-training-safehouse`；開卡的主會話判斷 |
| P2-9 | 網路與權威的部分不參考 master 的算法、常數、數據 | `gyo2-no-master-algorithms-data` |

### 1.2 研究寫的現況，哪些已經過時

| 研究的寫法 | 程式現況（`6431888d3`） | 對本份的影響 |
|---|---|---|
| 段＝`{arena, mode}`，`mode` 可為 `room` | #422 之後沒有模式檔：段＝`{arena, stage}`（遠征檔版本 3，`games/object_fps_pvp/include/object_fps_pvp/world/Expeditions.hpp:52-61`）；隊伍規則由房間選 | E2 換段時換的是 arena 與場地，隊伍規則整個 Match 不變 |
| 安全屋「全員開門」→ 這一段結束 | 出發規則分 `each`／`together`；`CountDepartures` 寫 `DepartureRecord`，`LegEnd` 在連著的人都出發時成立（`games/object_fps_pvp/src/world/Fixtures.cpp:170-232`）；`EndLeg` 等「好了」（`kHoldReadyToGo`）才送 `EndRound`（`games/object_fps_pvp/src/world/PvpWorld.cpp:1344-1384`） | 研究沒有預見 `each`；Q-E2-1 由此而來 |
| Client 照 Match 換了 arena 重建在 `ClientWorld.cpp:1858-1866` | 同一條路現在在 `LeaveOnEnd`（`games/object_fps_pvp/src/client/ClientWorld.cpp:2818-2847`），比對的是隊伍規則、場地、arena 三種 | Client 跟隨可以沿用這條路 |
| `match_main.cpp:383-435` 是主迴圈 | 主迴圈在 `games/object_fps_pvp/src/match_main.cpp:377-413`；只跑第一段（`:303-305`） | E2 改這裡 |
| 安全屋模式 `modes/safehouse.json` | 場地 `stages/safehouse.json`（`harm_none`、`entry_empty`） | — |

### 1.3 Engine 已有的機制（讀碼確認，S0 實際跑）

| 機制 | 位置 | 說明 |
|---|---|---|
| 換 World | `engine/orchestration/include/engine/orchestration/Product.hpp:176-181`（`ReplaceWorld`）、`:85-91`（`ReplaceRequest`、`BuildNewFirst`） | 照**同一份描述**重新登記。所以「下一段玩哪張 arena」要由描述的 `build` 讀 Product 一層的東西（和 Client 的 `ScreenDirector` 同一種做法，O-15；`games/object_fps_pvp/include/object_fps_pvp/client/Screens.hpp:13`） |
| 伺服器世代 | `engine/modules/net/src/NetModule.cpp:319-321`（建伺服器 World 時 `BeginServerWorld`）、`NetService.hpp:100-102` | 世代加一，寫進每則訊息的標頭 |
| 換 World 後重建 Peer | `NetModule.cpp:53-55`、`:91-102`（`ReceiveNet`：已連上的連線在新 World 各生一個 Peer、發 `PeerConnected`，帳本從空開始） | PvP 的 `SeatPlayers` 讀 `PeerConnected` 入座 |
| Client 收到新世代 | `engine/modules/net/include/engine/net/Replication.hpp:471-476`（`ServerWorldReplaced{generation}`）；`docs/architecture/target/v2/net.zh-Hant.md:261-263` | 換不換自己的 World 由產品決定 |
| Client 換 World 沿用連線 | `engine/modules/net/src/NetService.cpp:92`（目標相同、連線活著就沿用）；新 World 送 resync，伺服器整份重送 | 限界：換之前新世代的訊息仍套用到舊 World，同號被 `SpawnWithId` 拒絕並計數（`ReplicaDrop::SpawnRejected`，`Replication.hpp:264-283`；`net.zh-Hant.md:273`） |
| 測試先例 | `tests/common/net/ReplicationTests.cpp:338-362` | 通用測試遊戲換過伺服器與 Client 的 World；**PvP 的 Match World 沒有換過** |
| Match 一層的座位 | `games/object_fps_pvp/src/match_main.cpp:318`（`std::make_shared<PW::Seats>`）、`PvpWorld.hpp:201-227` | `Seats` 在 Product 一層，換 World 時留著；`VacantSeat`、`HandInEntry` 在 World 裡，換 World 就沒了（S0-b、E2-J4） |

### 1.4 參考實作（換場景、換 World）

| 參考 | 做法 | 和 GYO 的對應 | 偏離與膠水 |
|---|---|---|---|
| Bevy（主參考） | 同一個 World 換狀態：`OnEnter`／`OnExit`；`DespawnOnExit` 在離開狀態時清掉標記的實體（`bevy/crates/bevy_state/src/state_scoped.rs:145`、`:160-177`） | GYO 的單位是 World（P5「World＝場景」），換段＝換 World，不是換狀態 | 偏離：Bevy 沒有內建網路、一個 App 一個 main World。GYO 的 World 替換是既有機制（O-2、3.9 節）。**〔2026-12-18 改寫，`v8-arch-gyo2-world-generation-gate` 修訂 2〕原寫「不新增膠水」不成立**：換段＝換整個 World，「在遊戲中」與帳本跟著 World 結束、新世代的資料不能進舊 World，所以 net 加了換上才公告（`WorldSwap`、每個 World 自己的世代）、`ServerWorld` 公告、加入閘、`PeerReady`、連線範圍的伺服器訊息；遊戲加了 `WorldLeg`、`KnownLegs`、`FollowWorldLeg`（[World 轉換協議設計](world-transition-protocol-design.zh-Hant.md)第 4.9 節的衝突點與膠水量） |
| bevy_replicon | 在 server 端的 client 實體插 `Disabled` 暫停複製，例子是「client 正在載入關卡」；移除後新實體與最新值補上，中間值不重放（`bevy_replicon/src/lib.rs:566-575`） | GYO 的世代＋帳本清空＋resync 就是「暫停、整份補上」 | 不偏離：形狀相同（整份補上、不重放中間值） |
| Unity Netcode for Entities | 連線沒有 `NetworkStreamInGame` 時只處理 RPC；關掉自動時由遊戲邏輯（例：RPC 讓雙方同意都準備好）自己加（`com.unity.netcode/Runtime/Connection/NetworkStreamConnectionComponent.cs:82-90`）；拿掉它時重設 ghost collection，註解舉的例子是換場景（`Runtime/Snapshot/GhostSendSystem.cs:813-815`） | 「雙方都準備好才進」＝GYO 的同步點（`kHoldReadyToGo`、`kHoldReady`）由遊戲判 | 不偏離：同步點是遊戲的規則（過場宣告 8.3 (b2)） |
| lightyear | 換伺服器由範例自己寫（`lightyear/examples/lobby/src/client.rs:425-440` 起的 `receive_start_game_message`：收到開始訊息才換連線目標、換 `AppState`）；開始遊戲由應用的 `handle_start_game` 處理（`examples/lobby/src/server.rs:227`） | 流程在作者層；GYO 的換段也在作者層（`match_main`） | 不偏離 |
| Godot | `change_scene_to_node` 在幀尾換（`godot/scene/main/scene_tree.cpp:1738-1760`、`:1691-1715`）；client 不會自動跟著換 | 「兩幀之間換」＝`match_main` 在 `RunFrame` 之間換、Client 在 `betweenFrames` 換 | 不偏離 |

共同點：引擎只給「換」與「連線保留、複製重設」；**什麼時候換、換到哪、誰等誰，都是遊戲的規則**。GYO 的 E2 照這個分：Engine 不改，換段的判斷與 `ExpeditionProgress` 在遊戲。

---

## 2. S0 `v8-product-safehouse-spike`：PvP 的 Match 換兩次 World

### 2.1 遊戲的例子

測試裡起一個 Match（兩個座位）和兩個 Client。Match 先玩 A（安全屋 `safehouse_team`，場地 `safehouse`），兩人入座、走動；測試讓 Match 在兩幀之間換成 B（`pvp_corners_v1`，場地 `training`）；兩個 Client 跟著換、仍用原來的連線，看到 B 的地圖、拿回自己的角色；再換回 A。每一步記下：Peer 有幾個、`Seats` 數到幾、`MatchInfo` 是哪一張圖、`matchId` 變了沒、Client 的連線換了沒、世代數到幾、Client 有幾則 `SpawnWithId` 被拒、讀圖花了多久。

### 2.2 自判（卡片；可推翻）

| # | 自判 | 理由 |
|---|---|---|
| **S0-J1** | **不改出貨的程式**。換段由測試組出來：測試用一個 Product 一層的「現在玩哪一段」（測試自己的物件），包住 `PW::MatchWorld` 的 `build`，每次 `ReplaceWorld("Game")` 時照它建（第 1.3 節：替換照同一份描述）。Client 端由測試在收到 `ServerWorldReplaced` 時換自己的 World，比較「同一幀換」與「晚幾幀換」 | S0 是驗證 A1 的前提（研究第 10.1 節第 1 點），先看現在的程式換得動多少；換段的出貨形狀是 E2 的 |
| **S0-J2** | **S0 的測試留下來**，當 E2 的前提守衛（換 World 後 Peer、座位、`MatchInfo`、`matchId`、連線的性質）。紀錄型的項目（拒絕計數、讀圖時間）寫進本份第 2.6 節與 dev_log，不寫成門檻 | 換 World 後的這些性質，E2 每次換段都依賴；量測的數字依機器而變，只當 E2 的依據 |
| **S0-J3** | **用 `training` 場地當 B**（不收「身上」）：S0 不碰上繳。收「身上」的段在換 World 時的行為（上繳、`entry`）是 E2-f | S0 只看換 World 本身 |

### 2.3 範圍與不碰

**範圍**：

- 新測試檔 `tests/object_fps_pvp/world/LegSwitchTests.cpp`（名字實作時可調）與它用到的測試支援（`WorldTestSupport` 的 Match 建法可指定段的選擇器）；CMake 登記。
- client 一層的一案（`tests/object_fps_pvp/client/ClientTests.cpp`）：完整的 Client（`ScreenDirector`）連著時 Match 換 World，記下現有的 `LeaveOnEnd` 重建路走不走得通。
- 讀圖時間的本機量測（`build/evidence/gyo2-safehouse-phase2/`，主 checkout）：Match 讀 `safehouse_team`、`pvp_corners_v1`、`kiriyu_extraction_250m` 三張圖的換段時間（`MapLoad` 到 `Done` 的時間）。
- 文件：本份第 2.6 節（結果表）、dev_log。

**不碰**：出貨的程式與資料（`games/`、`assets/`）；Engine（`engine/`）；換段的出貨流程（E2）；上繳與 `entry`（E2-f）。

### 2.4 判定（每一項有結果；不通過的列進第 2.6 節）

測試標籤 `[pvp-leg-…]`。

| 判定 | 內容（外部可觀察） | 不通過時 |
|---|---|---|
| S0-a Peer 重建 | 換 World 後，每個連著的 user 在新 World 恰有一個 Peer、一個角色（`Owner`），而且由他的 Peer 控制（`PeerControls`）；舊 World 的實體不在 | 列進 E2 範圍；要改 PvP 的入座 → E2；要改 net → 停（第 2.5 節） |
| S0-b `Seats` 的計數 | 換 World 前後 `seats->Taken()` 相同；**保留座位中的 user**（換 World 前斷線）換 World 之後怎樣：記下 `Taken()`、新 World 有沒有他的角色、他重連時進不進得來 | 紀錄；E2-J4 照結果定（預期：新 World 不知道這個保留座位，`Taken()` 永遠算他） |
| S0-c admission | 換 World 後，新的連線照常被 admission 收下、入座到新 World；換 World 前 `Leave` 的 user 換 World 後仍被拒 | 列進 E2 範圍 |
| S0-d `MatchInfo` 換新、`matchId` 不變 | Client 收到的 `MatchInfo` 換成 B 的 `arenaId`、`stageId`、digest，`phase` 從 `Waiting` 開始；`matchId` 在 A → B → A 三段都相同 | 列進 E2 範圍 |
| S0-e 同一條連線 | Client 換 World 前後是同一條連線（`connectionId` 不變、沒有新的握手）；新 World 送 resync，Match 整份重送後，Client 看到的複製實體和 Match 相同 | 要改 net → 停 |
| S0-f 世代與拒絕計數 | Match 的世代 1 → 2 → 3；Client 收到 `ServerWorldReplaced` 的世代 2、3；Client 的 `SpawnRejected` 計數：(i) 收到通知的那一幀就換、(ii) 晚 N 幀才換（例 N＝10）、(iii) 不主動換、等 `LeaveOnEnd` 的比對失敗再重建（現有的路） | 紀錄；(i) 不是 0 → E2 要另想做法（第 2.5 節） |
| S0-g 讀圖時間 | Match 換到三張圖各自的時間（中位數、最大，各 5 次）；Client 端同一張圖的 `MapLoad` 時間 | 紀錄；Q-E2-2、Q-E2-3 的依據 |
| S0-h 現有 Client 的路 | 完整的 Client 在 Match 換 World 後：最後在 B 的 `MultiGame`、同一個 connect、拿回自己的角色、`entry` 帶著；中途有沒有回大廳、有沒有顯示錯誤 | 紀錄；E2-e 照結果定 |

**突變**：S0 不改出貨的程式，不新增突變。新測試的檢出力，用既有突變中 `find` 落在它們走到的程式（`ReceiveNet` 的 Peer 重建、`SeatPlayers`、admission）的那幾個重跑確認（D184：殺它的測試多了一個）。

### 2.5 停止條件

- 要改 Engine（`engine/`）才能讓 S0-a、S0-e 成立 → 停，報主會話（`ReplaceWorld`、net 的世代是已核准的 Engine 機制）。
- S0-f (i) 的拒絕計數不是 0 → 停，報主會話：A1 的「Client 在收到通知的那一幀換」不成立，E2 的 Client 跟隨要另定（可能動 net 的限界）。
- 要改出貨的程式才能跑測試 → 停（那是 E2 或另一張卡的範圍）。
- 讀圖量測會讓本機長時間滿載（250 m 的圖）→ 先講影響、取得同意再跑（`warn-before-heavy-local-runs`）。
- 估時 6～10 h（#414）；超過 1.5 倍（15 h）停下回報。

### 2.6 結果（實作後填）

2026-12-09，Mac（Intel，`test` preset），分支 `claude/gyo2-safehouse-phase2-86c01b`。測試：`tests/object_fps_pvp/world/LegSwitchTests.cpp`（world 三案＋量測一案）、`tests/object_fps_pvp/client/ClientTests.cpp` 末尾一案。本機紀錄在主 checkout 的 `build/evidence/gyo2-safehouse-phase2/`。

**測試支援的改動**：`BuildMatch` 的 `adjust` 改成每次建 World 時套用（`BuiltEachTime`），`BuildClient` 加同形的 `options`；段的選擇器是 `Leg`＋`LegOf`（測試持有的 `shared_ptr`）。既有的 `adjust` 都是冪等的（改場地、時限、`matchId`），行為不變。這樣做成立的前提：`Describe` 除了 `build` 以外的欄位不讀 `WorldOptions`（`games/object_fps_pvp/src/world/PvpWorld.cpp:2270-2291`）。

| 判定 | 結果 | 依據 |
|---|---|---|
| S0-a Peer 重建 | **通過**。A → B → A 每次換完，連著的 user 各一個 Peer、一個角色，由自己的 Peer 控制；B（`pvp_corners_v1`，場景空）裡沒有 A 的擺設 | `[pvp-leg-peers]` |
| S0-b 保留座位 | **和 E2-J4 的預期相同**（寫成斷言，當 E2-J4 的前提守衛）。user 2 換 World 前斷線（座位保留）：換完 `Taken()`＝2（還算他），新 World 沒有他的角色；他重連時照新連線入座到 B、有一個角色，`Taken()`＝3（user 1、2、3） | `[pvp-leg-held]` |
| S0-c admission | **通過**。換完新的 user 3 照常入座到 B；換之前 `Leave` 的 user 4 被拒（拒絕的理由是 `LeftMatch`）、沒有角色。這兩件靠的是 `Seats` 在 Product 一層、admission 掛在 Product（不隨 World 換），測的是「換 World 不影響它們」 | `[pvp-leg-admission]` |
| S0-d `MatchInfo`、`matchId` | **通過**。Client 收到 B 的 `arenaId`、`stageId`、digest；新 World 從 `Waiting` 開始（Client 看到的 phase）；`matchId` 三段相同。`matchId` 相同是因為每次建 World 的 options 都帶同一個值（測試照 `match_main` 的做法給），不是 net 替它保留：E2 換段時 `match_main` 要照樣帶 | `[pvp-leg-info]`、`[pvp-leg-match-id]` |
| S0-e 同一條連線 | **通過**。Client 換到哪一段，由它自己的 World 收到的 `MatchInfo`（`arenaId`、`stageId`）反查，不由測試告訴它；`connectionId` 與握手的 salt 換前換後相同；resync 之後 Client 的角色是 Match 送給它的那些、擺設和 Match 相同。**收到 `ServerWorldReplaced` 的那一幀，Client 還不知道新的一段**：新的 `MatchInfo` 要再晚 3 幀才到（Match 的新 World 讀完圖才宣告；兩個 Client、兩次換都是 3）。注意：開始前每條連線只看得到自己的角色（`ShowPlayers`，`PvpWorld.cpp:1466-1471`），所以 `Waiting` 時比的是「自己的角色」，`Playing` 才比全部 | `[pvp-leg-connection]`、`[pvp-leg-resync]` |
| S0-f 世代與拒絕計數 | Match 世代 1 → 2 → 3；Client 收到 `ServerWorldReplaced` 2、3。`SpawnRejected`：(i) 收到通知、`MatchInfo` 一到就換 **0**（`Waiting` 與 `Playing` 各量一次）、(ii) 晚 10 幀換 **0**（`Playing`）、(iii) 不換 **0**。**停止條件（(i) 不是 0）沒有觸發**。但 (iii) 的舊 World 是錯的而且沒人知道：A 的 3 個擺設還在（Match 已是 0）、6 次 spawn 落在仍活著的實體上（`entriesWhileAlive`），`ContentMismatch` 一直是 None | `[pvp-leg-generation]`、`[pvp-leg-rejected]`；`s0-world-legs.log`、`s0f-iii.log` |
| S0-g 讀圖時間 | 見下表 | `s0g-load-times.log` |
| S0-h 現有 Client 的路 | **走不通**（寫成現況的斷言，E2 改行為時更新）。完整的 Client 一直停在安全屋的 `MultiGame`（第一次觀察 3000 幀，斷言用 600 幀）：沒有回大廳、沒有錯誤文字，連線不變、`entry` 還在；Sim World 已收到 `pvp_corners_v1` 的 `MatchInfo`、也有 user 1 在新 World 的角色實體，`ContentMismatch` 是 None；**它當成自己的角色（`OwnPlayer`）不是 Match 的那一個**（4 對 2），畫面卻仍顯示「在玩」。第一次觀察時 `OwnPlayer` 是 0，那是另一個沒跟上的 Client 還連著造成的（純粹 Code Review 第 6 項），關掉它之後才是這個值 | `[pvp-leg-client-path]`；`s0h-client-path.log` |

**S0-g 讀圖時間**（毫秒，各 5 次；資產的工作在測試執行緒上同步跑（`InlineJobs`），Client 是測試的 client World，不含 Frame World 的畫面）：

| arena | Match 第一次 | Match 中位數／最大 | Client 第一次 | Client 中位數／最大 |
|---|---|---|---|---|
| `pvp_corners_v1` | 2.1 | 1.8／2.1 | 1.4 | 1.6／2.2 |
| `kiriyu_extraction_250m` | 391 | 391／427 | 408 | 407／408 |
| `safehouse_team`（不是第一次讀：一開始就在它上面） | 2.2 | 1.6／2.2 | 2.3 | 1.5／2.3 |

**原因（S0-f (iii)、S0-h）**：Client 的 `FollowMatchContent`（`PvpWorld.cpp:1560-1606`）在自己的地圖讀完、比對一致時把 `ContentMismatch::same` 設成 true，之後整個 World 都不再比對。Match 換 World 之後，舊的 client World 看不出 arena 變了，`LeaveOnEnd` 的「照 Match 的 arena 重建」不會發生。這不是 net 的問題（連線、世代、通知都對），是 Client 只在 World 一開始比對一次的設計，在 Match 不換 World 時是對的。

**對 E2 的影響**：
1. **A1 成立，E2 可以動工**：S0-a、S0-c、S0-d、S0-e 通過，(i) 是 0，Engine 不用改。
2. **E2-e 的 Client 跟隨必須讀 `ServerWorldReplaced`**，不能靠比對失敗重建（那條路不會觸發）。收到通知時還不知道新的一段：要等新的 `MatchInfo`（本機 3 幀）才換，在那之前畫面維持（或進 loading 頁）。E2-e 的「同一幀換」改讀成「收到通知、新的 `MatchInfo` 到了就換」。突變 `pvp-legs-client-ignores-replaced` 的說明已改成「不理通知」（第 3.4 節）：Client 會停在舊 World，E2-e 的測試照樣殺得掉。
3. **E2-J4 照原案**（S0-b 和預期相同）。
4. **Q-E2-2 不需要預載**：最大的 250 m 圖在 Match 與 Client 各約 0.4 秒（本機，同步），loading 頁蓋得住。
5. 新 World 的 `Waiting` 期間別人的角色看不到（`ShowPlayers`），和遊戲流程 3.5 的「載好了才開始」一致，E2 不用處理。

**突變（D184）**：S0 不改出貨程式、不新增突變。既有突變中 find 落在新測試走到的程式、重跑確認新測試殺得掉（暫時的目錄把 `cases`、`expect` 指到 `world: legs:*`，目錄本身不改；`build/evidence/gyo2-safehouse-phase2/s0-mutants.json`、`mut.log`）：**2/3 killed**。`ks-left-admitted`（離開的 user 又被收）被 S0-c 殺掉；`nt-generation-unchecked`（Client 看不出新世代）被 S0-f 殺掉；`nt-epoch-taken-from-message`（Client 拿訊息的 epoch）**存活**：換段時訊息的 epoch 和 Client World 自己的相同，拿了也一樣，這個突變只在兩者不同時（resync 後的舊訊息）有差，它的守衛是 net 自己的測試（`replication:*` 的 B1），不是換段測試的責任。net 的 Peer 重建迴圈（`engine/modules/net/src/NetModule.cpp:90-101`）沒有既有突變；S0 不新增，記在這裡。

**純粹 Code Review**（pure-code-reviewer，Fable 5.2／high，只給範圍 `84778a3c2..af3c3df1f` 的測試檔）：13 項。照下面處理：

| 項 | 指出的事 | 處理 |
|---|---|---|
| 1 | 數個案只記錄不判定 | 保留座位（E2-J4 的前提）與 S0-h 改成把現在觀察到的值寫成斷言；S0-h 的上限從 3000 幀降到 600 幀。拒絕計數與量測照 S0-J2 不寫成門檻 |
| 2 | S0-h 的報告行在不是遊戲畫面時讀 Sim World 沒註冊的 Resource | 先斷言畫面是 `MultiGame` 再讀 |
| 3 | Client 換到哪一段由測試直接抄給它（側通道） | 改成從 Client 自己收到的 `MatchInfo` 反查；因此量到「通知比 `MatchInfo` 早 3 幀」（S0-e） |
| 4 | 幾個斷言只是複述測試的輸入（`matchId`、換完立刻讀 phase、`Seats`、擺設） | phase 改讀 Client 收到的；`matchId`、`Seats` 的意思寫進 S0-c、S0-d 的結果；擺設在 A 段兩邊都非空，留著 |
| 5 | `BuiltEachTime` 依賴 `Describe` 只在 `build` 讀 options；`adjust` 的呼叫時機變了 | 前提寫在本節開頭；現有呼叫者都以值捕獲、冪等。出貨的形狀（Product 一層的 `ExpeditionProgress`，build 去讀）是 E2-J1，不在 S0 |
| 6 | S0-h 裡另一個 Client 沒跟上，混進觀察 | 換之前關掉它；S0-h 的 `OwnPlayer` 因此從 0 變成 4（結果表已更正） |
| 7 | 第二案等 user 2 卻只連 user 1，Match 永遠不開始 | 改成不等人（`Playing`），各數字註明在哪個 phase 量的 |
| 10 | 「被拒」只用「不是 Connected」推斷 | 斷言拒絕的理由是 `LeftMatch` |
| 11 | 重連時 slot 的計數沒歸零 | `Connect` 重設 slot |
| 12 | 量測的「第一次」意思不一、查找在計時區間裡 | 查找移出；表格註明安全屋不是第一次讀 |
| 13 | 用了 net 的 `Detail::MountedAt` | 改成自己組 `SystemOptions` |
| 8、9、13 其餘 | 和 `Session`、`ReplaceTests` 的重複；參數名與位置參數；字面值與命名 | 不改：都是測試檔內的整理，E2 擴充這些測試時一併收（E2 會加 `LegSession` 的用法） |

---

## 3. E2 `v8-product-expedition-legs`：遠征的換段

### 3.1 遊戲的例子（Q-E2-1～Q-E2-3 照推薦）

小林和小王在大廳選「セーフハウス」、按開始，兩人出現在安全屋（第一段）。看著門，提示「[E] 出発する」（生存，`each`）。小林按 E：他的畫面鎖住、播出發的過場（門滑開），播完（或跳過）顯示「ほかのプレイヤーを待っています…」。小王還在跟商人買東西；他也按了 E、過場播完。兩人都好了，Match 在兩幀之間把 World 換成 `kiriyu_extraction_250m`（第二段，場地 `training`）。兩個 Client 收到換 World 的通知，在同一條連線上換成第二段，畫面蓋著 loading（讀圖），讀完、兩人都說「載好了」，第二段開始。第二段沒有出口（撤離點是 S2）：要離開就撤退回大廳。

合作（測試裡的 `together`）一樣，只是門的提示帶人數、最後一人按下時才一起播過場。

### 3.2 自判（卡片；可推翻）

| # | 自判 | 理由 |
|---|---|---|
| **E2-J1** | **`ExpeditionProgress` 在 Product 一層**（像 `Seats`，`match_main` 建一份 `shared_ptr`，World 描述的 `build` 讀它決定這一段的 arena 與場地）。只記「哪個遠征、第幾段」；下一段是 `after_last` 與段數的純函式（`first`：最後一段之後回 0；`leave`：最後一段之後沒有下一段） | 換 World 照同一份描述重建（第 1.3 節），下一段要從描述外面讀；和 Client 的 `ScreenDirector`（O-15）同形。#414 第 6.4.4 節 |
| **E2-J2** | **「這一段結束、可以換了」是新的 Resource**（名字實作時定，例 `LegOver{ready}`），由權威端的 `EndLeg` 寫；`match_main` 在每次 `RunFrame` 之後讀它，成立就 `ReplaceWorld("Game", {})`。`LegEnd`（S1：全員出發了）不改意思 | `LegEnd` 是「出發的事實」，「同步點過了」是另一件事（V3 A 的同步點在 `LegEnd` 之後）；兩者分開，`LegEnd` 的既有讀者（Client 的過場、單人）不受影響 |
| **E2-J3** | **有下一段時 `EndLeg` 不送 `EndRound`**：玩家留在連線上，Match 換 World。沒有下一段（`after_last: leave` 的最後一段）照第一期（`EndRound` → 結算 → 大廳）。單人（Local World）不換段（S5），照第一期回單人房 | `EndRound` 是「這個玩家這一局結束」（#404）；換段不是結束。單人的多段是 S5 的範圍 |
| **E2-J4** | **換段時放掉保留座位**（照第一期與 V3 A：段結束時保留座位中的玩家 `DepartVacant`，座位 `Unhold`）。不收「身上」的段不記 `Left`（`NoteLeft` 只在收的段記，`games/object_fps_pvp/src/world/PvpWorld.cpp:952-957`），所以他之後重連，照新的連線入座到那時的一段。新的一段只等換段當下連著的 user（`expectUsers`） | 新 World 不知道舊 World 的 `VacantSeat`；不放掉的話 `Seats` 會一直算他、Match 不會因沒人而結束（`match_main.cpp:400-408`）。安全屋段裡沒有交出任何東西，放掉座位不丟存檔。S0-b 的結果若和預期不同，照結果改，並在第 3.6 節記下 |
| **E2-J5** | **`match_main` 的讀圖紀錄每一段各記一次**（現在只記第一張，`mapReady` 只算一次）；`--ticks` 照所有段的步數加總算（測試用） | 換段後 `Tick` 從頭算；換段的讀圖時間要在正式程式的 log 裡看得到 |
| **E2-J6** | **`MatchInfo` 不加「第幾段」**（研究第 10.1 節第 8 點）：loading 頁用既有的字，Client 不讀遠征的順序（P2-4） | 沒有讀者；要顯示「前往 …」時再加 |

### 3.3 範圍與不碰

**範圍**：

- **權威端**（`games/object_fps_pvp/src/world/PvpWorld.cpp`、`world/PvpWorld.hpp`、`src/world/Fixtures.cpp`）：`EndLeg` 在有下一段時寫「可以換了」而不送 `EndRound`（E2-J2、J3）；換段的成立條件照 Q-E2-1 的答案；`WorldOptions` 帶「這一段之後有沒有下一段」。
- **Match**（`games/object_fps_pvp/src/match_main.cpp`）：`ExpeditionProgress`（E2-J1）；主迴圈在兩幀之間換段；換段時保留座位的處理（E2-J4）；每一段的 `expectUsers`；讀圖紀錄與 `--ticks`（E2-J5）。
- **遠征的下一段**（`games/object_fps_pvp/src/world/Expeditions.cpp`、`world/Expeditions.hpp`）：`after_last` 的執行期讀者（下一段的純函式）。
- **Client**（`games/object_fps_pvp/src/client/ClientWorld.cpp`、`client/DepartureView.cpp`、`include/object_fps_pvp/client/*.hpp`）：收到 `ServerWorldReplaced` 跟著換（同一個 connect、帶著 `entry`），換段期間是 loading 頁，新的一段照遊戲流程 3.5 的 `Waiting` → `Playing`；有下一段時出發後不回大廳、等換段（文字「ほかのプレイヤーを待っています…」）；過場的位置照 Q-E2-2。
- **出貨資料**（Q-E2-3 的答案）：`assets/object_fps_pvp/expeditions/safehouse_team.json`。
- **測試**：`tests/object_fps_pvp/world/`（S0 的檔加 E2 的案）、`tests/object_fps_pvp/client/ClientTests.cpp`、`games/object_fps_pvp/services/matches/process_test.go`（只加測試）；測試支援（輸入與 harness，不改判定）。
- **文件**：遊戲流程宣告（`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md`：3.4 多人一列、3.7 跳轉表加「Match 換段、Client 跟著換」）；Gateway 交接說明第 4 節（Match 會換 World、Client 不重連）；本份現況、dev_log。

**不碰**：
- 撤離點（`extracts`）、撤離後依模式的處理（`after_extract`）、結算彈框、「這一段沒人了」結束一段、第二輪上繳（S2）。
- **收「身上」的段怎麼結束、怎麼換到下一段**（S2）。E2 的換段出口只有安全屋的門；E2 不改收「身上」的段在 `EndLeg` 的路（照第一期送 `EndRound`）。
- 跨段的 resume（T 的審查 1c：attempt 連到改玩不收場地的同一場 Match）：要等收「身上」的段能換回安全屋（S2）才走得到，交 S2。
- 單人的多段、讀檔時點、生存撤離後的本機安全屋（S5）；D20。
- 上繳時點從「進收『身上』的 World」移到「按 E 時」（過場宣告 B2，歸 S2＋S5）。E2 照現在的時點：進收「身上」的一段時上繳（E2-f）。
- 合作的等待分支（過場宣告 B3）；出貨的合作隊伍規則。
- Gateway 的協議與服務的出貨程式（`games/object_fps_pvp/services/` 底下測試以外的檔：rooms、matches 的 `local.go` 等）；Engine（`engine/`）；過場的素材。

### 3.4 判定、測試、突變

測試標籤 `[pvp-legs-…]`；突變 id `pvp-legs-…`（`games/object_fps_pvp/docs/mutations.json`）。判定的對象都在第 3.3 節的範圍裡。

| 判定 | 測試（外部可觀察） | 突變（D184：新的＋find 在改動範圍的） |
|---|---|---|
| E2-a 下一段：`first` 的最後一段之後回第一段；`leave` 的最後一段之後沒有下一段；中間段之後是下一段 | `world: expeditions: the leg after each leg…`（自己寫的遠征：一段 `leave`、兩段 `first`、三段 `leave`） | `pvp-legs-first-ends`（`first` 當成 `leave`）、`pvp-legs-last-wraps-leave`（`leave` 也回第一段） |
| E2-b 有下一段時，安全屋的門讓 Match 換段而不是結算：同步點過了之前沒換、過了那一步「可以換了」成立；沒有人收到 `EndRound`、沒有 `CarriedOut` | `world: legs: a gate with a leg after it moves the match on…`（測試自己的兩段遠征 `[安全屋, 安全屋]`＋`first`；`each` 與 `together` 各一案） | `pvp-legs-end-round-sent`（有下一段仍送 `EndRound`）、`pvp-legs-switch-before-ready`（不等「好了」就成立） |
| E2-c 換段的成立條件照 Q-E2-1（推薦 A：連著的人都有紀錄而且都好了；保留座位中的不擋） | 同上；`each` 一人好了、另一人還沒出發 → 不換；兩人都好了 → 換 | `pvp-legs-each-first-ready-moves`（`each` 第一個好了就換） |
| E2-d Match：換段後玩下一段的 arena 與場地、同一個 `matchId`、`Seats` 相同；A → B → A（`first`）走完一圈；換段時放掉保留座位、他之後重連入座到那時的一段（E2-J4）；新一段只等換段當下連著的人 | `world: legs: the match plays the next leg on the same seats and id, and the first one again`（S0 的支援） | `pvp-legs-same-arena`（換段後仍玩同一張）、`pvp-legs-vacant-kept`（保留座位帶到新的一段）、`pvp-legs-expect-everyone`（新一段等全部座位） |
| E2-e Client 跟著換：收到 `ServerWorldReplaced`、新的 `MatchInfo` 到了就換（第 2.6 節 S0-e：通知比 `MatchInfo` 早到）、同一條連線、`entry` 帶著；換段期間是 loading 頁；新一段 `Waiting` → 兩人都載好 → `Playing`；Client 的 `SpawnRejected` 不多於 S0-f (i) 量到的值 | `client: legs: both clients follow the match to the next leg on their connection…` | `pvp-legs-client-ignores-replaced`（不理通知：Client 停在舊 World；比對失敗重建的路不會觸發，第 2.6 節 S0-h）、`pvp-legs-client-new-connect`（換段時換連線）、`pvp-legs-client-leaves-to-lobby`（有下一段仍回大廳） |
| E2-f 進收「身上」的段時上繳：從不收的段換到收的段（測試自己的遠征 `[安全屋, field 的圖]`），Client 讀存檔、上繳，Match 收到才入座；`entry` 寫進存檔；從收的段回到不收的段不在 E2（S2） | `client: legs: the leg that takes the carried items is handed them in when it is reached` | `pvp-legs-hand-in-skipped`（換到收的段不上繳） |
| E2-g 出貨（Q-E2-3 推薦 B）：`safehouse_team` 是兩段（`safehouse_team`／`safehouse`、`kiriyu_extraction_250m`／`training`）、`after_last: first`；其他遠征不變 | `world: expeditions: the shipped ones…`（出貨內容的斷言，見第 3.6 節） | （資料，無突變） |
| E2-h `match_main`：`--expedition` 的兩段遠征在程序裡換段（`--ticks` 照加總）；每一段的讀圖 log 一行 | Go `process_test`（CTest `object_fps_pvp.match_process`，label network，只在本機）：`TestTheRealMatchMovesToTheNextLeg`（測試自己的內容） | `pvp-legs-main-never-replaces`（主迴圈不讀「可以換了」） |
| E2-i **行為不變**：一段的遠征（六張圖、`after_last: leave`）照第一期；安全屋的門在最後一段照舊結算回大廳；單人照舊回單人房 | 既有測試（第一期的 `[pvp-safe-…]`、`[pvp-depart-…]`、`[pvp-exp-…]`）原樣通過 | 既有突變中 find 落在改動範圍的重跑（`EndLeg`、`CountDepartures`、`LeaveOnEnd`、`match_main` 一帶） |

### 3.5 停止條件

- 要改 Engine（`engine/`）→ 停，報主會話。
- S0 的結果顯示 A1 不成立（S0-a、S0-e 失敗，或 S0-f (i) 不是 0）→ E2 不動工，報主會話。
- Q-E2-1～Q-E2-3 的答案和推薦不同 → 照答案改範圍與判定，估時重估後再報。
- 為了通過要改既有測試的判定（不是輸入資料或出貨內容的斷言）→ 停。
- 要動外部協議形狀、服務的出貨程式（`games/object_fps_pvp/services/` 測試以外）→ 停。
- 要動 `CountDepartures` 的計數行（要算誰、`needed`、成立條件、`LegEnd`；過場宣告 8.9 節列為不動）→ 停。
- 估時 8～12 h（#414 的 4～6 h，加過場宣告 B4／B5 的 2～4 h、Q-E2-1 與出貨資料）；超過 1.5 倍（18 h）停下回報。

### 3.6 改判定的檢證（預期會改的既有斷言）

| 改了什麼 | 為什麼 | 守的性質與誰繼續守 |
|---|---|---|
| `ExpeditionTests` 出貨遠征：`safehouse_team` 從「一段、`leave`」改成「兩段、`first`」（Q-E2-3 B 時） | 出貨內容變了（Q-E2-3） | 「其他遠征＝arena、id 相同、一段、`leave`」不變（E1-J1）；安全屋遠征的兩段由 E2-g 守 |
| 第一期用**出貨的** `safehouse_team` 遠征走「全員出發 → 回大廳」的 client 案（若有） | 出貨的安全屋遠征有下一段了 | 「最後一段出發 → 結算回大廳」改用測試自己的一段安全屋遠征守（判定不變，只換輸入）；有下一段的行為由 E2-b、E2-e 守 |
| S0-h 的 client 案 `[pvp-leg-client-path]`（現況「Client 停在舊遊戲」）換成 E2-e 的 `client: legs: both Clients follow…`（實作時發現，使用者 2026-12-10 核准補進本表，HANDOFF `v8-arch-gyo2-1210-469-s0h-assert-rewrite`） | 出處：第 2.6 節 S0-h（:149）「寫成現況的斷言，E2 改行為時更新」；它斷言的「停在舊 arena、不再比對內容、自己的角色不是 Match 的」正是 E2 要改的行為 | **守的性質**：換 World 之後 Client 留在遊戲畫面、同一條連線、`entry` 還在、沒有說明文字。**拿掉的面**：只拿掉鎖住舊缺陷的那幾行（停在舊 arena、不再比對、`OwnPlayer` 不是 Match 的），不算放寬；新判定反過來要求跟到新 arena、自己的角色是 Match 的（收緊）。**接手的判定**：`[pvp-legs-client-connection]`（connectionId＋握手 salt）、`[pvp-legs-client-entry]`、`[pvp-legs-client-no-lobby]`（只有遊戲畫面；跟上之後沒有說明文字，2026-12-10 補，舊案的 `!said`） |

實作時若發現上表以外的既有判定要改 → 停（第 3.5 節）。

### 3.7 結果（E2 實作後填）

讀的是 `gyo2` `0039a9f60`（含 #463、#465）。停止條件都沒有觸發：Engine、外部協議、服務的出貨程式、`CountDepartures` 的計數行都沒動。

**做了什麼**（E2-J1～J5 照自判，名字實作時定的列在這裡）：

- E2-a：`LegAfter(expedition, at)`（`Expeditions.cpp`）。
- E2-J1：`ExpeditionProgress{expedition, leg, expectUsers, legsPlayed}`（`PvpWorld.hpp`）；`WorldOptions::expedition` 帶它，Match 的描述每次建 World 時照它定 arena、場地、`expectUsers`、`movesOn`、`legsPlayed`（`OnProgressLeg`，只在 Match）。`BuildWorld` 只讀那些普通的值，不讀進度。
- E2-J2：「可以換了」是 `NextLeg{exists, due, expect}`（`kInSummary = false`）。`exists`＝Match 而且 `movesOn`（有下一段、這一段的場地不收「身上」；收的段照第一期，交 S2）。這條規則只在 `OnProgressLeg` 一處。`match_main` 每幀之後呼叫 `MoveOnToNextLeg`：`due` 就把進度移到下一段、`expectUsers` 換成 `expect`、`legsPlayed` 加一、`ReplaceWorld("Game", {})`；建不起來就把進度放回去、回傳錯誤。這一步放在 World 庫（不是 `match_main` 裡），測試直接呼叫同一個函式。
- E2-J3、Q-E2-1 A：`EndLeg` 在 `exists` 時不送 `EndRound` 給連著的玩家；`LegEnd.ended`（出發規則照舊算）而且出發的人都「好了」（或在保留座位）才 `due`，只成立一次。
- E2-J4：`due` 時對保留座位的 user 送 `EndRound`（照第一期的 `DepartVacant` → `Unhold`）；`expect` 是那一刻連著的玩家的 user。
- E2-J5：讀圖 log 每段一次（`mapReady` 換段時重設）；`--ticks` 加總各段的步數；第一段的 log 字樣不變，之後的段寫「leg N of M」，換段時多一行「the match moves on: …」。
- E2-e：`MatchInfo` 加 `legsPlayed`（這場 Match 在這一段之前玩過幾段；codec 版本 9 → 10）。Sim World 的 `NoteLegMove` 記下這個 World 第一次被告知的段（`MatchInfo` 有 arena 時的 `legsPlayed`），之後告知的不同就記下 Match 換到的段（`ClientView::movedTo`）。Frame World 的 `LeaveOnEnd` 多一個分支：Match 換段了 → 照它要求 `ScreenChange{MultiGame}`（同一個 `connect`、房間、遠征、`entry`、死亡數、重連中的 `resume`；和「Match 玩另一張已安裝的圖」共用 `GameAgainOn`）。net 對同一個目標保留連線（`NetService.cpp:92`），所以不重連。Client 沒有那一段時和內容不合同一條路（`FrameNotes`、attempt 中 `EndAttempt`、否則回大廳並說明）。
- E2-g：`safehouse_team.json` 兩段、`after_last: first`。

**偏離宣告的地方**：

| # | 宣告寫的 | 實際 | 理由 |
|---|---|---|---|
| 1 | E2-h：Go `TestTheRealMatchMovesToTheNextLeg` 讓真的 `match_main` 換段；突變 `pvp-legs-main-never-replaces` | Go 只加 `TestTheRealMatchStartsTheSafehouseExpedition`（出貨的兩段遠征照第一段起來）。換段這一步由 world 測試經 `MoveOnToNextLeg` 守；突變改名 `pvp-legs-never-replaces`，find 在 `MoveOnToNextLeg` | 換段要玩家在門前按 E、而且「好了」，Go 測試沒有能玩的 Client。`match_main` 裡呼叫 `MoveOnToNextLeg` 的那一行沒有測試守 |
| 2 | 3.3：有下一段時出發後的文字是「ほかのプレイヤーを待っています…」 | 照舊（`each` 是「出発しています…」） | Client 不知道有沒有下一段（E2-J6：`MatchInfo` 不加段的資訊，P2-4）；既有測試 `[pvp-depart-each-words]` 守現在的字。要改字得先讓 Client 知道，留到有讀者時 |
| 3 | E2-b 的測試遠征是 `[安全屋, 安全屋]` | `[safehouse/safehouse, safehouse/training]` | 兩段要靠場地分得出來（Client 從 `MatchInfo.stageId` 反查）；同一張圖不同場地 |
| 4 | 第 3.6 節只列出貨遠征的斷言（已補進第 3.6 節，2026-12-10） | 另改了 S0-h 的 client 案（`[pvp-leg-client-path]`，現況「Client 停在舊遊戲」）：換成 E2-e 的 `client: legs: both Clients follow…` | 第 2.6 節 S0-h 已寫明是「寫成現況的斷言，E2 改行為時更新」；它斷言的正是 E2 要改的行為。守的性質（換 World 後同一條連線、`entry` 還在、沒有錯誤文字）由 E2-e 的 `[pvp-legs-client-connection]`、`[pvp-legs-client-entry]`、`[pvp-legs-client-no-lobby]` 繼續守（「沒有說明文字」原先漏接，2026-12-10 補進 `[pvp-legs-client-no-lobby]`） |
| 5 | E2-d「新一段只等換段當下連著的人」 | `expect` 一律是連著的玩家的 user（保留座位的不算）；換段之後才重連的人照新的連線入座 | 同宣告；寫明「之後重連」是用 S0-c 的路（不收「身上」的段不記 `Left`） |
| 6 | E2-f 突變 `pvp-legs-hand-in-skipped`（換到收的段不上繳） | `pvp-legs-entry-dropped`（跟著換時不帶 `entry`：收的段收到新的進場編號） | 上繳本身是第一期的機制、E2 沒有改；E2 新寫的只有「把 `entry` 帶到下一段」，突變放在那一行 |
| 7 | E2-J6：`MatchInfo` 不加「第幾段」；E2-e：Client 收到 `ServerWorldReplaced` 跟著換 | `MatchInfo` 加 `legsPlayed`，Client 照它換；不讀 `ServerWorldReplaced` | 純淨 Code Review 第 2 項：「通知之後 `MatchInfo` 第一次變了」是推斷，不是 Match 說的（同一幀先套用舊 World 的變更、或新舊值相同時會判錯）。現在 Client 跟隨就是讀者（E2-J6 說「沒有讀者」的前提變了）。突變 `pvp-legs-client-ignores-replaced` 換成 `pvp-legs-client-ignores-leg`，加 `pvp-legs-leg-unsaid`。**暫行**（使用者 2026-12-10 核准 A2）：Engine 的 World 世代閘門補完後換掉 `legsPlayed`，見 HANDOFF `v8-arch-gyo2-1210-469-world-generation-a2`。**已換掉**（2026-12-17，`v8-arch-gyo2-world-generation-gate` 第二批）：`legsPlayed` 拿掉，Match 換 World 前發 `LegMovesOn`，Client 收到它與 `ServerWorldReplaced` 才換 |

**純淨 Code Review**（pure-code-reviewer，Fable 5.2／high；範圍 `0039a9f60..0a6b0d8cc` 的程式檔，只給範圍）9 項的處理：

| # | 指出 | 處理 |
|---|---|---|
| 1 | Client 跟上 Match 的路有兩條（`FollowNextLeg` 與 `LeaveOnEnd` 的內容不合），`ScreenChange` 重複、沒有內容時的處理不同，兩個 System 都寫 `ScreenRequest`、沒有順序 | 改：`FollowNextLeg` 拿掉，併進 `LeaveOnEnd` 的判斷鏈（換段在內容不合之前判）；共用 `GameAgainOn` 與 `Installs`；沒有那一段時和內容不合同一條路（attempt 中 `EndAttempt`） |
| 2 | `NoteNextLeg` 用「通知之後第一次 `Changed()`」推斷新 World 說話了 | 改：`MatchInfo::legsPlayed`（偏離表第 7 項）。暫行；**已換掉**（2026-12-17，`v8-arch-gyo2-world-generation-gate` 第二批：`LegMovesOn`＋`ServerWorldReplaced`），見 HANDOFF `v8-arch-gyo2-1210-469-world-generation-a2` |
| 3 | `WorldOptions::expedition` 蓋掉 arena／stage／expectUsers；`BuildWorld` 認識進度型別；`PlayedLeg` 不分端套用；`MoveOnToNextLeg` 失敗時不還原；測試裡 `options.stage = stage` 是死的 | 改：`OnProgressLeg` 只在 Match 套用、算出普通的 `movesOn`／`legsPlayed`，`BuildWorld` 只讀那些；`MoveOnToNextLeg` 建不起來時把進度放回去；死的那行拿掉；`ExpeditionProgress` 移到 `PvpWorld.hpp`（執行期狀態，不放內容的標頭）。還原的分支沒有測試（`ReplaceWorld` 失敗在測試裡做不出來） |
| 4 | 「收『身上』的段不往下走」和 `LegAfter` 分兩處 | 改：規則只在 `OnProgressLeg`（`movesOn`）。內容讀取不拒絕這種遠征：S2 會讓收的段也能往下走，現在拒絕會擋住 S2 的內容 |
| 5 | `EndLeg` 一個函數兩種模式；有下一段時一律等全員、沒有期限；`DepartureText` 沒跟上 | 不改：等全員是 Q-E2-1 A（使用者核准）；沒有期限是 A 的代價（一直不去門的人會讓其他人等），列為之後的題目；文字見偏離表第 2 項。拆成兩個 System 要重算「誰出發了、誰好了」，留著一個 |
| 6 | 換段的編排寫在 `main()`，測試各寫一份；`main` 的簿記（`ticksBefore`、`mapReady`、log）沒有測試 | 不改，列為之後的題目：抽出可測的 Match 一幀要重寫 `match_main` 的主迴圈（收連線、閒置結束等），超出 E2。測試各只多一行呼叫 `MoveOnToNextLeg` |
| 7 | `NextLeg` 混了設定與輸出；Client 的 `NextLeg`／`SimNextLeg` 名字和意思不合；`ExpeditionProgress` 放在內容標頭；`PlayedLeg` 名字 | 改名：`ClientView::MatchLeg movedTo`、`SimLegs`、`NoteLegMove`、`OnProgressLeg`；`ExpeditionProgress` 搬家（第 3 項）。`NextLeg` 的 `exists` 留著（`EndLeg` 在 World 裡要讀它） |
| 8 | 測試：`LegsContent`／`TripContent` 重複；`LegSession` 雙模式、`Current()` 在非遠征時解參考空指標；`LegsGame` 的參數多；魔術數字；`covered` 斷言綁死文字又幾乎不會失敗；出貨內容的特例 | 改：重複的收成 `WorldTestSupport.hpp` 的 `WithExpedition`；`Current()` 先 `REQUIRE(progress)`；`covered` 改成看 loading 頁的根（`LoadingShown`）。不改：`Setup` 的參數形狀是既有的；幀數上限照既有測試的寫法；出貨內容的斷言本來就是出貨內容的測試（第 3.6 節） |
| 9 | `"Game"` 字面值、玩家看的字寫在邏輯裡、log 字樣當測試介面、固定埠 | 不改：都是既有慣例，E2 照著寫；log 字樣第一段不改是為了既有的 Go 測試 |

**第 3.6 節的檢證**：出貨遠征的斷言（`ExpeditionTests`、`SafehouseTests` 的出貨安全屋只看第一段）照表；第一期用出貨 `safehouse_team` 走「全員出發 → 回大廳」的 client 案沒有（第一期的案用測試自己的內容），不用改。S0-h 原先不在表上（偏離第 4 項），2026-12-10 使用者核准後補進第 3.6 節。

**驗證（Mac Intel，`test` preset；審查修正、合併 `gyo2` `684c11f91` 之後）**：world `world: legs:*` 5 案、`world: expeditions:*` 6 案、client `client: legs:*` 2 案全過；CTest `-R object_fps_pvp -LE network` 15/15；`object_fps_pvp.match_process`（network，本機）通過。突變（新 14＋find 在改動範圍的既有 30，以 `origin/gyo2` 為基準重算）44/44 killed；過程中的 wrong_failure 與一個等價突變的處理在 dev_log。既有突變 `pvp-arena-not-again`、`pvp-team-rules-not-followed`、`sv-rebuild-new-entry` 的 find 隨 `LeaveOnEnd` 的重構改指 `GameAgainOn` 的呼叫（判定不變）。L1 三平台通過（run 48504526946，head `af5139073`，含合併前 merge 的 `gyo2` `e9a729258`；之前 run 48288831426 的 GCC 警告、run 48478455414 的 macOS client 第 4 段逾時（gyo2 本身已 278–289 s，重切 client 測試的範圍）記在 dev_log）。2026-12-10 補：S0-h 的改寫補進第 3.6 節；E2-e 補「跟上之後沒有說明文字」。

---

## 4. 要使用者決定的

### Q-E2-1 生存（`each`）在安全屋按 E 之後，Match 什麼時候換 World？

**例子**：小林、小王選生存。小林按 E、過場播完、好了；小王還在商人那裡。GameFlow 3.2「進場・生存」寫的是「自己好了就進戰場」。但 A1（D2）是**整個 Match 一起換 World**，一個 Match 同一時間只有一個 net World（P2-3）：小林先進戰場、小王還留在安全屋，在這個做法下做不到。過場宣告已把這點交給 E2（8.10 節 B5：「生存各自進場時，同一個 Match 要同時有兩段的玩家」）。

| | 做法 | 好處 | 代價 |
|---|---|---|---|
| **A（推薦）** | **等連著的人都出發、而且都好了才換**。`each` 只決定「各自什麼時候鎖住、播過場」；先好了的人在 loading 頁看到「ほかのプレイヤーを待っています…」 | A1 與 Gateway 不變；`departure` 的資料與 U5 B 不變；換段的同步點和合作同一條（`together` 本來就是這樣）；程式只在 `EndLeg` 的成立條件多一個分歧 | 和 GameFlow 3.2 的字面不同：先好的人要等最後一個人；一個人一直不按，其他人一直等（要不要時限，和合作的等待分支 B3 一起定） |
| B | **生存的入口也用 `together`**（`survival.json` 的 `departure` 改指 `together`） | 先按的人還能走動、看人數，直到全員按下 | 推翻 U5 B（12-05）在入口的部分；`departure_each.json` 沒人用（「該不該存在」：留給 S2 撤離時再看）；GameFlow 3.2 一樣不成立 |
| C | **照 3.2 字面，各自好了各自進**：每個生存玩家另起一個 Match（A2），或一個 Match 同時開安全屋與戰場兩個 World | 符合 3.2 的字面 | 推翻 D2 A1：A2 要改 Gateway 外部協議與 rooms／matches（研究第 3.3 節）；兩個 World 違反 net D-3，是 net 的大改動（研究第 4.2 節「比過、沒選」） |

**別家**：合作型的換關都是「全員到齊才一起換」——L4D 的終點安全室要倖存者都在才換章；DRG 的投放艙在全員進艙時縮短倒數（研究第 2.1 節；L4D 是記憶、**未確認**，本機 `source-sdk-2013-files` 只有幾個檔、沒有 `triggers.cpp`）。PvP 撤離類（Hunt、Tarkov）的「各自進場」是靠每場一個伺服器、配對系統，正是 C 的形狀（研究第 2.1 節第 2 點，二手資料）。

**推薦 A**。機制：A1 之下換 World 是整個 Match 的事，「誰先進」做不到，能選的只有「等的時候能不能動」。A 保留 U5 B 的資料與「按了就鎖住、播自己的過場」，B 讓人在按之前等；兩者都和 3.2 字面不同，A 改動最小。C 是推翻 A1，代價在研究已比過。

### Q-E2-2 出發的過場放在舊 World 播，還是新 World 生成中播？（過場宣告 V4，「由 E2 定」）

| | 做法 | 好處 | 代價 |
|---|---|---|---|
| **A（推薦）** | **照 #443 現在的做法在舊 World 播**：過場綁著舊 World 的門（門滑開）；好了（`kHoldReadyToGo`）→ 同步點 → Match 換段 → Client 換 World，新 World 生成（讀圖）期間是 loading 頁 → 新一段的 `StartMatch`（`kHoldReady`）。E2 不預載下一段的圖（Client 不知道下一段是哪張，P2-4） | 出貨的過場（門滑開）照樣能用；#443 的同步點不改；不用新素材 | 兩個同步點（舊 World 的「好了」、新 World 的「載好」）；過場播完之後還有一段只有進度條的讀圖（長短看 S0-g） |
| B | **在新 World 生成中播**（過場宣告的推薦）：Match 在出發成立時就換段，Client 一換 World 就播，過場蓋住讀圖；只有新一段的 `StartMatch` 一個同步點 | 過場和讀圖重疊；同步點只有一個 | 過場不能綁舊 World 的門，要自帶內容（出貨的門滑開不能用，要新的過場）；`each` 時先按的人要等到最後一人按下才換 World，他按下之後到換 World 之前沒有過場可播（過場在新 World），和 Q-E2-1 的 A 配起來會多出一段空等；#443 的「好了」在進場這條路上失去用處 |
| C | 常駐的呈現 World 疊在上面畫 | 過場跨過 World 替換 | Engine 沒有這個機制（過場宣告 8.3 (a7)）；新的 Engine 缺口 |

**推薦 A**，S0-g 量到換段的讀圖時間後再看：如果讀圖很長（例：250 m 的圖要好幾秒），另開一件「Match 說下一段、Client 預載」（`MatchInfo` 或複製的 Resource 帶下一段的 arena），讓讀圖和過場重疊；那時 A 的第二段讀圖變短，不必換成 B。理由：A 用的全是已經合併的機制、出貨的過場不用重做，而且和 Q-E2-1 的 A 相容；B 要新素材，配 Q-E2-1 的 A 時先按的人又多一段空等。

### Q-E2-3 出貨的「セーフハウス」遠征要不要改成兩段？

**背景**：使用者 12-07 試玩：「選地圖在大廳就完成了，安全屋出發，不用選。」「在安全按E出發，就直接回到大廳了。」（HANDOFF `v8-arch-gyo2-safehouse-depart-to-lobby`）。原因是第一期出貨的 `safehouse_team` 遠征只有一段（`after_last: leave`）。E2 做完，機制上就能「安全屋 → 下一段」，但要不要讓出貨內容走到，是資料的選擇。正式地圖（有撤離點、怪物）在 S2 那一期。

| | 出貨的 `safehouse_team` | 玩家看到的 | 代價 |
|---|---|---|---|
| A | `[安全屋／safehouse, kiriyu_extraction_250m／field]`＋`first` | 門 → 進撤離圖，上繳「身上」 | 撤離點是 S2：進去之後拿不回東西（撤退＝死亡、全丟，#404）。S2 之前玩一次就丟一次存檔裡的「身上」 |
| **B（推薦）** | `[安全屋／safehouse, kiriyu_extraction_250m／training]`＋`first` | 門 → 進撤離圖；不讀不寫存檔、死了重生；撤退回大廳 | 第二段用訓練場地是過渡：S2 加撤離點時改成 `field`（一行資料）。上繳這條路由測試守（E2-f），出貨內容 S2 才走到 |
| C | 不改（一段、`leave`） | 照現在：門 → 回大廳 | 試玩看不到換段；E2 的機制只有測試在用 |

**推薦 B**。理由：使用者看到的問題在 E2 就消失，又不會在撤離點做好之前讓存檔的東西白白丟掉；第二段的圖用研究第 0 節例子裡的撤離圖（S2 的撤離點會放在這張），換段的讀圖時間由 S0-g 量。遠征的 id、名字不變（E1-J1：房間的 `map` 值不變；名字是產品文字，要改只改資料檔）。哪一張圖、名字要不要改，使用者可以直接指定。

### D20 生存撤離後回到本機安全屋，門打開時做什麼？（#414 第 11 節，屬於 S5）

**例子**：小林選生存、撤離成功，回到自己 Client 本機的安全屋（D18），結算彈框關掉後，他走到門前按 E。

| | 做法 | 機制 | 取捨 |
|---|---|---|---|
| **A（推薦）** | **照單人出發**：同一份遠征的下一段在本機跑（`Solo` 槽），存檔照單機規則（不上繳、死了不丟，D15 A） | 本機安全屋就是單人的安全屋那一段（研究第 11.2 節第 1 點）；門走 S5 的單人換段，同一條路、不寫特例。生存撤離時 `CarryOver` 已帶著遠征 id（研究第 11.2 節） | 玩家可能沒注意到這次是單人（不上繳、死了不丟）：門的提示寫「一人で出発する」之類；要再和隊友玩，回大廳另開房（P18） |
| B | **門不能用**，提示「回大廳組隊」；只有從單人房進的本機安全屋，門才能用 | 要一個「從多人來的」旗標（`CarryOver` 帶）去關門 | 多一個特例分支；玩家撤離後在安全屋只能買東西、整理倉庫、離開 |

**別家**（公開資料或記憶，**未確認**）：DRG 離開多人 session 會回到自己的 Space Rig，可以直接開單人任務；Helldivers 2 離開小隊回到自己的驅逐艦，可以單人投放；Hunt、Tarkov 回選單後可以單人排隊。三家都是「回到自己的準備場所＝可以一個人出發」，是 A 的形狀。

**推薦 A**。理由：同一個 World、同一條路，不加旗標（「該不該存在」：B 的旗標只為了關掉一條本來就有的路）；別家的回到自己準備場所也都能一個人出發。D20 不擋 S0、E2；它決定 S5 的門。

---

## 5. S5、S2：排在正式地圖那一期，只寫依賴

依 P19（`-core-first-training-safehouse`），S5、S2 和怪物 AI、掉落 #412、解謎一起排；本份不展開，各批開卡時另寫宣告。

| 批 | 依賴 | 接點（開卡時要讀的） |
|---|---|---|
| **S5** `v8-product-solo-expedition` | E2（換段的機制、`ExpeditionProgress`）；**D20**；D15 A（單機存檔規則）、D18（生存撤離後的本機安全屋） | 研究第 7.3 節 S5 列與單機／聯機存檔差別表、第 11.2 節；過場宣告 B2（單人的上繳／寫檔時機）；`EndSoloLeg`（`ClientWorld.cpp:2585`）換成單人換段 |
| **S2** `v8-product-safehouse-loop` | S5（生存的落點是 `Solo` 槽的本機安全屋）；正式地圖（撤離點放在地圖的 scene）；E2 | 研究第 4.2、6.4.3、7.3 節 S2 列、第 10.1 節第 4、5、10、11 點；GameFlow 3.3、3.4；過場宣告 B1（撤離口接過場）、B2（上繳／下發的時機）、B3（合作的等待分支）；T 的審查 1c（跨段的 resume，`safehouse-phase1-declaration.zh-Hant.md` 第 2.8 節）；背包線：`inventory-i4-integration-declaration.zh-Hant.md:205`（`CarriedOf` 帶清單、`CarriedOut` 含容器內容）、`:328-330`（「地圖 1 → 地圖 2」、結算彈框畫容器）；Q-E2-3 B 時把出貨第二段的場地改成 `field` |

---

## 6. 過場線、背包線的接點

| 線 | E2 之前 | E2 之後 |
|---|---|---|
| 過場（`cutscene-declaration.zh-Hant.md:233-238` 第 6.9 節） | 門的後續＝回大廳（單人回單人房）；過場只插在「全員開門」與後續之間，過場不定義後續 | **有下一段時，後續＝換段**；過場照 Q-E2-2 A 在舊 World 播，好了 → 同步點 → 換段。第 6.9 節寫的「第一期和第二期接法相同」成立：過場接的仍是「後續」這個點，E2 只換後續的內容 |
| 過場產品批（`cutscene-product-deploy-shot-declaration.zh-Hant.md:723` 第 8.9 節「戰場的換段不存在」、8.10 節 B4、B5） | 同步點之後暫接 S1-J6（結算 → 大廳） | B4（同步點之後換段、V4、跟隨 `ServerWorldReplaced`、`ReadyToGo` 與下一段 `StartMatch`）由 E2 做；B5（生存各自進場）由 Q-E2-1 定。`ReadyToGo` 留在進場這條路上（Q-E2-2 A）；新一段的開始照舊用 `kHoldReady` |
| 背包（`inventory-i4-integration-declaration.zh-Hant.md:205`、`:328-330`） | — | 屬於 S2（結算彈框、`CarriedOf` 帶清單）；E2 不碰。#450（I4-move，open）改 `PvpWorld.cpp`、`ClientWorld.cpp`：誰先合，後面的照常 merge `gyo2` |

---

## 7. 分批、模型／檔位、粗估

```text
安全屋第二期（本份：S0 → E2）
├─ S0 safehouse-spike   high｜測試：PvP 的 Match 換兩次 World（A → B → A），逐項記結果；不改出貨的程式
├─ E2 expedition-legs   high｜ExpeditionProgress、EndLeg 在有下一段時換段、after_last first、Client 跟隨、出貨的安全屋遠征（Q-E2-3）
├─ S5 solo-expedition   ——｜正式地圖那一期；依賴 E2、D20
└─ S2 safehouse-loop    ——｜正式地圖那一期；依賴 S5、正式地圖
```

| 批 | 上段／下段（根據） | 實作 | 審查 | 檢證 | 純粹 Code Review | 粗估 |
|---|---|---|---|---|---|---|
| **S0** | **上段**：協議（世代）、Architecture 的判斷（A1 實際成立與否）；`agents/navigator.md`〈上段と下段〉 | Opus／high | Opus／high | Opus／high | Fable／high（只給 git 範圍） | 6～10 h |
| **E2** | **上段**：Match 的流程、網路流程（換段、Client 跟隨）、出貨資料的形狀 | Opus／high | Opus／high | Opus／high | Fable／high（只給 git 範圍） | 8～12 h |

- 模型照 `agents/navigator.md`：上段不用小模型；實作與審查 Opus；純粹 Code Review Fable／high。檔位照 `agents/effort-gearbox.md`：實作與 review 是 high。換段牽涉「兩幀之間」的時序，但 S0 先把它跑成測試，本份不提 xhigh（使用者 2026-11-19：xhigh 只在需要調查時用）；S0 若停在 S0-f (i)，再判斷要不要升，升的話先問。
- 先後：S0 合併後才開 E2（E2 依賴 S0 的結果與測試支援）。
- 驗證：CTest（三平台 L1）；`match_process` 是 network 標籤，只在本機跑；相關突變照 D184。

---

## 修訂紀錄

- 修訂 0（2026-12-09）：初稿（`98cf6dcc7`）。
- 追記（2026-12-09）：動工前核准，四題照推薦（開頭）。
- 追記（2026-12-09）：E2 實作結果與偏離（第 3.7 節）。
