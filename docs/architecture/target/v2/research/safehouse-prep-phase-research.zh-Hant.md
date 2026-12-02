# 準備階段與安全屋：研究（`v8-research-safehouse`）

2026-12-02 新建。Owner：研究卡（GYO2 重建主會話開出；HANDOFF `v8-arch-gyo2-prep-safehouse`、`-safehouse-research-card`）。作者 Opus 5.5／high。**只研究、不實作**；之後怎麼排實作批由使用者決定。

**修訂 1**（2026-12-02）：照使用者貼的遊戲流程規格改寫（HANDOFF `v8-arch-gyo2-game-flow-spec-1202`，gyo2 `3be36581`，以那一列的原文為準）。改了什麼列在文末「修訂紀錄」。本文標「**規格已定**」的，表示那一點已經由規格決定，不再是本份的建議。

查證等級分三種。**源碼**：本機 `~/Code/GitHome`，附檔名與行號，路徑從各 repo 的根算起。**GYO 源碼**：本 worktree，`gyo2` `afa54a2ea`（修訂 1 時 merge 到 `c8bd8955a`，只多了文件）；三張未合併的卡讀的是各自分支的 head：#404 `5cf6a114e`、#411 `47d599ca1`、#413 `04df9d402`。**未確認**：憑記憶，或只找到二手資料。

源碼偵察由兩個子代理做（Opus／high）：一個讀參考引擎，一個讀公開資料。主要行號由本卡抽查過（Unity `GhostSendSystem.cs:813-817`、replicon `lib.rs:566-572`、GYO 的全部行號）。

---

## 0. 用遊戲的例子開頭

**訓練圖**（規格已定：不經安全屋）：小林在房間選訓練圖，按開始，直接進地圖。地上有槍和子彈，有靶子，死了無限重生。打完撤離或退出，回房間。存檔不處理（怎麼讀「不處理」見第 11 節 D13）。

**對戰地圖（PvPvE）**（規格已定的路徑：房間 → 準備 → 安全屋 → 正式地圖〔刪檔〕→ 撤離 → 安全屋〔結算、寫檔〕）：

1. 小林、小王、小陳在房間按準備，房主按開始。三個人**連上同一個 Match**，出現在安全屋，看得到彼此走動。
2. 牆邊站著商人。小林按 E 打開商店頁，領了一把射釘槍和 120 發，交易直接寫進他的存檔。角落有倉庫箱，按 E 打開倉庫頁，把一盒子彈從倉庫拖到口袋，同樣寫存檔。牆上有任務白板（不在本份範圍）。這裡跳下二樓也不扣血：規則是「不受傷」。
3. 三個人都去開了地圖進入點的門（規格已定：「所有人都去開門了，才會一起進入正式地圖」）。Match **在同一個程序裡把 World 換成正式地圖**，連線不斷。三個 Client 跟著換自己的遊戲 World，蓋上 loading，比對地圖之後**上繳「身上」**＝規格的「刪檔」：收據到了，Client 清掉存檔的「身上」（#404 的流程）。全員就緒才開始。
4. 小林先走到撤離點。Match 在那一刻把他身上的東西整理成清單送回（#404 的 `CarriedOut`），Client 寫進存檔。小林進入等候畫面，看著還在地圖裡的隊友。
5. 地圖裡沒有人了（都撤離，或離場），Match 把 World **換回安全屋**。三個人回到安全屋，看到這一局的結算。之後可以再整備、再開門出發。

這份研究回答兩件事：上面每一步用什麼機制，以及哪些 Engine 已經有、哪些是遊戲規則。

---

## 1. 前提表

| # | 前提 | 誰定的／出處 | 掛在它上面的結論 |
|---|---|---|---|
| P1 | 安全屋：不會受傷，有商人、任務白板、地圖進入點、倉庫；「不管合作還是生存，都會在這裡。然後所有人都去開門了，才會一起進入正式地圖。」 | 使用者；HANDOFF `v8-arch-gyo2-game-flow-spec-1202`（取代 `-prep-safehouse` 的描述） | 全部 |
| P2 | 兩條路徑：訓練圖（不處理存檔、靶子、地上槍彈、無限重生；房間 → 準備 → 進地圖 → 撤離／退出）；對戰地圖 PvPvE（房間 → 準備 → 安全屋 → 正式地圖〔刪檔〕→ 撤離 → 安全屋〔結算、寫檔〕） | 使用者；`-game-flow-spec-1202` | 第 3、4 節；訓練圖不經安全屋 |
| P3 | 地圖決定規則；生存與合作用同一張地圖，差別只有能否傷害隊友、出生是否在同一個安全屋 | 使用者；`-game-flow-spec-1202` | 第 6 節的資料放法；D1、D14 |
| P4 | 空窗期不補（不發預設武器、不做臨時商人）；訓練場怎麼試玩由使用者自己調；整體地圖要重新調整，本卡不改地圖檔 | 使用者；`-safehouse-research-card` | 第 7 節的批次不含臨時來源；第 6 節只寫地圖的資料需求 |
| P5 | World＝場景；換場景＝同一個 Product 換前台 World | 使用者（`-net-connect-target-user`、R1b 選 B）；`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md:24` | 第 3 節：安全屋和地圖是兩個 World |
| P6 | 單人不連任何伺服器 | 使用者；同上 `:28` | 單人的安全屋在 Client 本機（第 3.2 節）；規格只寫了多人的流程，單人怎麼走見 D15 |
| P7 | 一個 Product 只有一個帶 net 角色的 World | 使用者（net D-3）；`engine/modules/net/include/engine/net/NetService.hpp:103-104` `Bind` | 一個 Match 程序同一時間只跑一個 World：安全屋和地圖只能先後換，不能同時跑（D12 的起因） |
| P8 | 一個 World 玩一個模式、一張 arena | 遊戲規則（大地圖宣告 15.3、模式配置宣告 3.3）；`games/object_fps_pvp/src/world/PvpWorld.cpp:1004-1008` | 安全屋 ↔ 地圖＝換 World |
| P9 | 存檔放在 Client，分「身上」和「倉庫」；聯機進場時上繳、結算時寫回；Match 不留玩家資料 | 使用者 `-save-loadout-rules`；#404 | 第 4 節；安全屋裡的交易與倉庫都寫 Client 存檔 |
| P10 | 斷線保留座位；收據之後斷線算意外，`entry` 讓重開的 Client 接回 | 使用者 `-disconnect-keep-seat`、`-keep-seat-*`；#404 第 17 節 | 第 4 節：上繳點決定保留座位從哪裡開始管 |
| P11 | arena 只放地圖類資料，規則放模式配置；`death` 規則掛在模式上，不是地圖 | 使用者 `-arena-rules-split-approved`、`-inventory-i4-q1-q3`（Q3） | 「不受傷」是規則（第 5.3 節）；和 P3 的「地圖決定規則」怎麼並存見 D14 |
| P12 | 對話與商店是兩個系統；台本最多發「打開商店」 | 使用者 `-dialogue-not-shop` | 第 5.2 節商人 |
| P13 | Gateway 是 Match 以外所有事情的入口；遊戲的 UDP 直連 Match | 使用者 `-game-flow-and-gateway`、`-direct-connect-and-kick-old` | 第 3.3 節：選 A1 時 Gateway 的協議不變 |
| P14 | 原型階段不考慮防作弊；已知縫要寫明。I4 不加交出閘門（Q2 選 B） | 使用者（#404 P14）；`-inventory-i4-q1-q3` | 商人與倉庫改的是 Client 存檔，作弊風險照舊接受 |
| P15 | 合作：活著的人全部撤離才結算；生存：撤離立刻結算 | 使用者 `-game-flow-and-gateway` | D11、D12 |

**P1 與 P3 的讀法待定（D1）。** 規格同時寫了「出生是否在同一個安全屋」（P3）和「不管合作還是生存，都會在這裡」（P1）。主會話正在問使用者生存模式是不是各自一個安全屋，本份不選。兩種讀法用同一套機制：差別只是模式資料 `safehouse.shared` 的值（第 6.2 節），第 11 節 D1 把兩種讀法的後果都寫出來。

---

## 2. 各家比較

### 2.1 遊戲：準備的地方怎麼切 World、怎麼帶隊伍進地圖（公開資料）

| 遊戲 | 準備的地方 | 進地圖 | 倉庫／商店 | 不受傷 | 依據 |
|---|---|---|---|---|---|
| Deep Rock Galactic | Space Rig 是 3D 場景，單人與多人同一個；多人由 host 的電腦當伺服器（P2P） | 只有 host 能選任務；host 進艙 15 秒強制出發，全隊都在艙內就縮成 5 秒；倒數開始後不能再踢人、關閉加入；任務結束全隊回 Rig 結算。同一個 session 換關卡（推測：沿用同一個 host；用的是 seamless travel 還是 non-seamless travel，**未確認**） | 裝備台、商店都是場景物件，走過去按互動，打開的是 UI | 不是完全無敵：只留少數趣味性的死亡，死了在 Medbay 重生 | deeprockgalactic.wiki.gg 的 Multiplayer、Rig 頁；ludo.guide（回 Rig） |
| Unreal（DRG 用的引擎） | — | `ServerTravel`：伺服器換地圖，對每個 client 呼叫 `ClientTravel`。non-seamless travel 會先斷線、再重連同一台伺服器；seamless travel 經過一張小的 transition map，不斷線，PlayerController／PlayerState 帶到新地圖（`CopyProperties`） | — | — | Epic 官方文件 Travelling in Multiplayer；**本機沒有 Unreal 源碼** |
| Helldivers 2 | 驅逐艦是 3D 場景；戰爭桌、Armory、投放艙都是場景物件 | 從艦上投放；host 在艦上離開，整個大廳就解散（玩家說法，**未確認**） | 場景終端打開 UI | 艦上不能開槍：**未確認** | helldivers.wiki.gg Super Destroyer |
| GTFO | 大廳從選單開（是不是 3D 場景：**未確認**） | 全員按 ready 才一起降下 | **未確認** | **未確認** | 二手攻略 |
| Hunt: Showdown | 選單 UI（**未確認**） | 後端配對，比賽在專用伺服器；斷線後 10 分鐘內可以回到原本那一場 | UI | — | huntshowdown.com 官方新聞（重連、配對） |
| Escape from Tarkov | 藏身處是可以走動的 3D 地堡，有靶場、能開槍；是本地載入、狀態存在伺服器：**未確認** | 突襲在伺服器上跑，和藏身處是不同的 session；1.3.5.0 起，斷線時 Client 直接回到原本的突襲 | 倉庫、商人、跳蚤市場是畫面（**未確認**） | 藏身處裡能開槍 | patch notes 報導（二手） |
| Warframe | Orbiter 是個人的（是不是本地場景：**未確認**）；Relay 是多人 hub，每個 instance 上限 50 人 | Relay 和任務是不同的 instance | Relay 的商人是場景 NPC | Relay 裡不能用技能（no power zone） | wiki.warframe.com Relay |
| Destiny 2 | Tower 是社交空間，有 instance 人數上限 | 社交空間和任務是不同的 instance，中間經過軌道畫面（**未確認**） | — | — | 二手報導 |
| The Cycle: Frontier | Prospect Station；第三季以前，NPC「只是打開選單的按鈕」 | 星球的 instance 每次開 6 小時，和站內分開 | 選單 | — | levelinfinite 官方新聞 |

**共同點與分歧：**

1. **合作遊戲**（DRG、Helldivers 2、GTFO）：準備場景是 host 的 3D 場景，和任務屬於**同一個 session**，從那裡換關卡、不換伺服器；任務結束全隊**回到準備場景**（DRG 回 Rig）。單人與多人用同一套。
2. **PvP 撤離類**（Hunt、Tarkov、The Cycle）：準備的地方和比賽伺服器是**分開的 session**。準備的地方是 UI，或是個人的 3D 場景（Tarkov 藏身處）。
3. **多人的社交 hub**（Warframe Relay、Destiny Tower）是另一種東西：有獨立的 instance 和人數上限，跨隊伍共用。GYO 的安全屋是一隊一間，不是這種。
4. **倉庫與商店幾乎都是 UI**。分歧只在入口：場景物件／NPC（DRG、Helldivers、Warframe），或直接從選單打開。
5. **「不受傷」是規則**，不是場景本身的性質（Warframe 禁用技能，DRG 只留趣味死亡，Tarkov 的藏身處反而能開槍）。
6. **出發要全員同意，出發後鎖住隊伍**（DRG、GTFO、Dark and Darker）。
7. **帶進場的物品在什麼時間點從倉庫扣掉**：每一款都沒找到可靠的公開資料（**未確認**）。

規格的對戰地圖路徑（全隊在安全屋 → 一起出發 → 撤離後回安全屋結算）正是第 1 點的 DRG 型。

### 2.2 引擎：換場景、World 之間搬實體、換伺服器（源碼）

| 機制 | Bevy（主參考） | Unity Netcode for Entities 7.2.0 | lightyear／bevy_replicon | Godot | GYO 現況 |
|---|---|---|---|---|---|
| 換關卡的基本做法 | 同一個 World 換狀態：`OnEnter`／`OnExit`（`crates/bevy_state/src/state/transitions.rs:19,25`）；`DespawnOnExit` 清掉綁在狀態上的實體（`crates/bevy_state/src/state_scoped.rs:145`、`:160-177`），也有 `DisableOnExit`（`:380`） | 連線保留，暫時退出 in-game：沒有 `NetworkStreamInGame` 的連線只處理 RPC（`Runtime/Connection/NetworkStreamConnectionComponent.cs:82-92`）；拿掉它時重設 ghost collection，註解舉的例子是換場景（`Runtime/Snapshot/GhostSendSystem.cs:813-817`） | replicon：在 server 端的 client 實體插 `Disabled`，暫停複製，例子是「client 正在載入關卡」（`src/lib.rs:566-572`） | `change_scene_to_node` 先記下待換的場景，在幀尾 `_flush_scene_change` 時換（`scene/main/scene_tree.cpp:1738-1760`、`:1691-1715`、`:725-727`）；client 不會自動跟著換，要作者用 RPC 叫它一起換 | **World＝場景**（P5）：換前台 World（`Product::ReplaceWorld`，`engine/orchestration/include/engine/orchestration/Product.hpp:181-185`） |
| 伺服器換關，連線保留 | —（沒有內建網路） | 同上（in-game 標記） | 同上（`Disabled`） | 作者層 | **已有**：伺服器每建一次 World，世代加一（`NetModule.cpp:302` → `NetService.hpp:97-99`）；換 World 後，已連上的連線重建 Peer 實體，帳本從空開始（整份重送）；Client 收到 `ServerWorldReplaced`，換不換自己的 World 由產品決定（`docs/architecture/target/v2/net.zh-Hant.md:261-263`）。測試：`tests/common/net/ReplicationTests.cpp:336-362` |
| Client 換 World，連線不斷 | — | — | — | — | **已有**：新 World 的目標和舊的相同、連線活著時，同一條連線繼續用（`engine/modules/net/src/NetService.cpp:92`） |
| World 之間搬實體 | **沒有**：`EntityCloner::clone_entity` 只在同一個 World 內（`crates/bevy_ecs/src/entity/clone_entities.rs:493,504`）；跨 World 只能序列化（`DynamicWorld::write_to_world_with`，`crates/bevy_world_serialization/src/dynamic_world.rs:92-111`），ID 一律重配 | **有**：`EntityManager.MoveEntitiesFrom`（`Unity.Entities/EntityManager.cs:3941-4114`），有重新映射，代價是 sync point；`CopyEntitiesFrom`（`:3785`） | 沒有 | 沒有 | **沒有**；只有 Resource 的 `CarryOver`（`engine/orchestration/include/engine/orchestration/Setup.hpp:275-279`），而且不能帶 EntityId |
| 換伺服器 | — | `NetworkStreamRequestDisconnect`／`RequestConnect`（`NetworkStreamConnectionComponent.cs:273,284`） | lightyear：`Unlink` → 換 `NetcodeClient` → `Connect`；換線的流程是範例自己寫的（`examples/lobby/src/client.rs:429-513`） | 換 peer 時清掉所有快取（`modules/multiplayer/scene_multiplayer.cpp:169-208`） | 已有：新 Client World 帶新的 `NetConnectTarget`（D-8；#332） |
| 一個程序跑多場 | 一個 App 一個 main World（未發現多 World 的做法） | `ServerWorlds` 是 List（`ClientServerBootstrap.cs:56,582`），官方是否支援多場：**未確認** | lightyear 把「多個 server」列為拓撲錯誤（`crates/connection/connection/src/network_topology.rs:112-116`），多場只用 Room 分可見性（`visibility/room.rs:1-30`） | 可以分子樹 MultiplayerAPI（`scene_tree.cpp:1868-1903`），是否推薦：**未確認** | 不支援（P7）；一場一個 Match 程序（matches 服務起程序，`services/matches/local.go:66-79`） |

**對 GYO 的意義：**

- 三家換關的形狀都是「連線保留，複製暫停或重設，清掉舊地圖，載入新地圖，恢復」。GYO 的 net 世代機制（D-5）就是同一個形狀，只是 GYO 的單位是 World（P5），對應 Godot 的換場景，不是 Bevy 的換狀態。所以「同一個 Match 程序換關、再換回來」**不用補 Engine**。
- 跨 World 搬實體只有 Unity 有正式 API，Bevy 系沒有。第 4 節的上繳時點，讓**安全屋與地圖之間沒有任何實體要搬**（去程上繳、回程結算回傳，兩次都是存檔的清單）；這一題就不出現。
- 換伺服器各家都只給積木，流程寫在範例或作者層。GYO 已經有同樣的積木。
- **一個程序同時只跑一個 net World**（P7；lightyear 也一樣）：先撤離的人不能同時在安全屋、隊友還在地圖。這要用遊戲規則處理（D12）。

---

## 3. 第 1 題：World 與連線怎麼切

### 3.1 結論

| 路徑 | 安全屋 | 在哪裡跑 | 狀態 |
|---|---|---|---|
| 訓練圖 | 不經安全屋 | 照現在：房間 → `MultiGame`（或單人的 `SoloGame`） | **規格已定**（`-game-flow-spec-1202`） |
| 對戰地圖（多人） | **共用安全屋**：全隊在同一個 Match 上 | 房間開始時分配的那個 Match；出發與回程都在同一個程序換 World（推薦 A1） | 共用安全屋是主線：**規格已定**（「不管合作還是生存，都會在這裡」）。生存是不是各自一間：**待定**（D1） |
| 對戰地圖（多人，D1 讀法 2 的生存） | **私人安全屋**：只有自己 | Client 本機的 `Solo` 槽，Local 端，沒有 net（P6） | 只在 D1 選讀法 2 時需要 |
| 對戰地圖（單人） | 私人安全屋 | 同上 | 規格沒寫單人（D15） |

### 3.2 私人安全屋（單人；D1 讀法 2 的生存）

- 單人沿用遊戲流程宣告 3.3 的 Local 端（它自己就是權威）。安全屋是 `Solo` 槽的另一種 `build`：模式＝安全屋模式，arena＝安全屋圖。開門觸發 `ScreenRequest`，兩幀之間換 World（`sdl_window` 的 `betweenFrames`，遊戲流程宣告 3.2）；撤離後再換回安全屋。
- 多人的私人安全屋（只在 D1 讀法 2）：房間開始後，Match 已經分配好了（`rooms.go:385` → matches）。玩家先在本機的私人安全屋準備，開門時才 GET 一次房間拿新的 connect（token 2 分鐘到期，交接說明第 2 節本來就要求「建遊戲 World 之前先 GET」），再建 `MultiGame`。撤離後斷開 Match，回本機的私人安全屋。這是 Tarkov 型（第 2.1 節第 2 點）。代價：玩家在安全屋待多久不一樣，Match 的開始條件要重想（D8）；而且「所有人都去開門了，才會一起進入」（P1）在私人安全屋之間做不到，只能靠 Match 的開始條件近似。

### 3.3 共用安全屋：三個做法

規格加了回程（撤離 → 回安全屋），三個做法都要能「安全屋 → 地圖 → 安全屋 → 地圖 …」重複。

| | 做法 | 好處 | 代價 | 參考 |
|---|---|---|---|---|
| **A1（推薦）** | **同一個 Match 程序換 World**：房間開始時 Match 先玩安全屋（安全屋模式＋安全屋圖）；全員開門 → Match 在自己的主迴圈的兩幀之間 `ReplaceWorld("Game")`，`build` 讀地圖的模式與 arena；地圖裡沒有人了 → 再換回安全屋。之後可以重複 | Engine 已有世代機制，連線不斷、全隊自然一起走（不必協調全員重連）；Gateway 的外部協議 v1 不變；`matchId`、`Seats`、admission 都在 Product 一層，換 World 時留著（`match_main.cpp:324`、`:335`）；Client 端已經有「Match 換了 arena 就照它重建遊戲 World、沿用同一個 connect」的路（`ClientWorld.cpp:1858-1866`）；**回程也是同一個動作**，和 DRG 的 Rig ↔ 任務同形 | 安全屋的時間也佔著那個 Match（一隊一個程序，本來就是這樣）；Match 的主迴圈多一個換 World 的地方（作者層，`match_main.cpp:383-435` 是產品自己的迴圈）；先撤離的人不能同時回安全屋（P7，D12）；**PvP 的 Match World 換掉之後，各部分是否都正常，還沒有實際跑過**（第 10 節） | DRG、Helldivers（同一個 session 換關）；Unreal `ServerTravel`；Unity「連線保留、退出 in-game」 |
| A2 | **兩個 Match 程序**：安全屋 Match 一直在；每次出發，Gateway 分配地圖 Match、給每個成員新的 connect；撤離後再連回安全屋 Match | 程序隔離；先撤離的人可以馬上回安全屋（安全屋 Match 一直在） | 每一輪都要分配一次、全員換兩次連線；Gateway 的房間多狀態（安全屋中、出發中、地圖中）、connect 中途會換：外部協議要升版，Go 的 rooms／matches 要改；全員重連時有人失敗要另寫規則 | Destiny（社交空間和任務分開）；lightyear 範例的換線 |
| A3 | **同一個 World 兩塊區域**：每張地圖都多一塊安全屋區域，出發與撤離＝傳送 | 不換 World、不換連線；先撤離的人可以馬上回安全屋區域 | 違反 P8、P11：安全屋要併進每一張地圖；「不受傷」變成區域規則；使用者正在重新調整整體地圖，每張圖都要帶一塊安全屋；生存與合作共用地圖時，所有隊伍的安全屋都在同一個 World | Fortnite 的出生島（**未確認**） |

**推薦 A1 的理由**：第 2.1 節第 1 點（合作遊戲都是同一個 session 換關，任務結束回準備場景），加上第 2.2 節（Engine 已有同形的機制），而且 Gateway 不用改。回程讓 A2 的代價加倍（每一輪都要分配、全員換兩次連線）。A1 唯一的缺點是 D12（先撤離的人去哪），用遊戲規則處理。

**A1 下 Client 怎麼跟**（遊戲層，不改 Engine；去程與回程相同）：

1. Match 換 World 之後，Client 收到 `ServerWorldReplaced{generation}`（`Replication.hpp:412`）。遊戲在 `Sim` World 讀它，寫 `ScreenRequest{MultiGame, 同一個 connect}`。新 World 的目標相同、連線活著，所以同一條連線繼續用（`NetService.cpp:92`），新 World 送 resync，Match 整份重送。
2. 新的 `MatchInfo` 到了，地圖或模式不同。現有的 `LeaveOnEnd` 已經會照 Match 的 arena 與模式再建一次（`ClientWorld.cpp:1858-1866`）；照第 1 點先換，就不必等比對失敗再繞一圈。
3. 遊戲畫面蓋上 loading（`GamePage::Loading`）。地圖 World 從 `Waiting` 開始，全員就緒才 `Playing`（遊戲流程宣告 3.5，`--expect-users`）。這就是「一起進入正式地圖」。
4. 限界（`net.zh-Hant.md:273`）：Client 換 World 之前，新世代的訊息仍套用到舊 World，同號的實體會被 `SpawnWithId` 拒絕（有計數）。所以第 1 點要在收到通知的那一幀就換。

**A1 下 Gateway**：外部協議 v1 不變。房間在按開始時變成 `started`（照現在：開始後房間不能加入）。Match 從哪裡知道安全屋：讀地圖或模式資料（第 6.2 節），matches 不必多帶參數。Match 在沒人的狀態 60 秒後結束（交接說明第 4 節），安全屋 ↔ 地圖的循環不受影響；房間的 `StartedTTL`（6 小時，`rooms.go:90-91`）是一隊在同一個 Match 上的時間上限，夠不夠交 S2 判斷。

### 3.4 對遊戲流程框架的改動

| 項目 | 現在（遊戲流程宣告） | 改成 |
|---|---|---|
| 訓練圖 | 房間 → `MultiGame`／`SoloGame` | 不變（**規格已定**） |
| 對戰地圖（多人，共用） | 房間 started → `MultiGame` → 撤離回大廳 | 房間 started → `MultiGame`（安全屋）→ `ServerWorldReplaced` → `MultiGame`（地圖）→ 撤離：等候畫面（D12）→ `ServerWorldReplaced` → `MultiGame`（安全屋，顯示結算）→ 可以再出發 |
| 對戰地圖（私人，D1 讀法 2；單人） | 房間 → `SoloGame` | 加 `Safehouse` 畫面（`Solo` 槽）：房間 → `Safehouse` → 開門 → `SoloGame`／`MultiGame` → 撤離 → `Safehouse` |
| 離開 | 撤退、中止回房間或大廳 | 安全屋裡的「離開」回大廳（安全屋裡什麼都沒交出去，不算死亡）；地圖裡的中途離開照 #404（＝死亡） |
| 讀檔 | 按開始時 `ReadSave` | 進安全屋時讀一次給畫面顯示；**上繳「身上」時再讀一次**（安全屋裡改過存檔） |
| 房間畫面的「商人／準備中」面板 | `pvp_room.json` 的 `merchant` 面板 | 拿掉（商人在安全屋）；任務面板也搬去安全屋的任務白板（不在本份） |
| 跳轉表（3.7） | 場景之間換 World | 多三列：安全屋 → 地圖、地圖 → 等候、等候 → 安全屋（共用的都在 `MultiGame` 之內，跟著 Match 換） |

### 3.5 和 R1b 換前台 World 的關係

都在現有機制裡：`Solo`、`Sim` 槽照描述重新登記（O-8），只換 `build`。安全屋需要的單位（`entity_ids`、`world_time`、`transform`、`physics_3d`、`authority`、`rollback`）和現在的 `Solo`、`Sim` 槽相同，描述不用改。

---

## 4. 第 2 題：「身上」什麼時候上繳、什麼時候寫回

### 4.1 上繳：離開安全屋、進正式地圖時（規格已定）

規格的「進入正式地圖（刪檔）」就是上繳：收據到了，Client 清掉存檔的「身上」（#404 第 6.3 節）。這和本份原本推薦的 D3 A 相同，**規格已定**（`-game-flow-spec-1202`）。比過的另外兩個時點保留在下表，作為依據：

| | 時點 | 安全屋裡的物品 | 倉庫、商人 | 斷線保留座位 | I4 |
|---|---|---|---|---|---|
| **A（規格已定）** | **離開安全屋＝進地圖的 World 時上繳**（#404 現在的時點：內容比對通過之後） | 不生成。「身上」還在存檔裡，安全屋裡手上沒東西 | 都改 Client 存檔；Match 不參與，單機、聯機同一份程式 | 從地圖 World 才開始；安全屋裡斷線不丟任何東西 | Q2 已定 B（不加閘門，`-inventory-i4-q1-q3`）；本份不牽動 |
| B | 進安全屋時上繳 | Match 生成，安全屋裡拿得到、看得到 | 倉庫要上傳給 Match 或做成跨權威的搬動；商人要 Match 權威 | 從安全屋就開始：在安全屋斷線也等於死亡 | 物品要從安全屋 World 搬到地圖 World |
| C | 進安全屋時上繳，離開安全屋時退回 | 同 B | 同 B | 同 B，多一種「退回」結算 | 同 B |

A 的後果：

- **安全**：安全屋裡什麼都還沒交出去，斷線、當機、離開都不會丟東西，和 P1 的「不會受傷」一致。
- **#404 不用改機制**：上繳、收據、`entry`、`ResumeMatch` 照原樣，只是發生在地圖 World。#404 可以照原計畫先合併（第 8 節）。
- **倉庫與商人不經 Match**：P9 的「Match 不留玩家資料」不受影響。
- **沒有 World 之間搬實體的問題**：只有存檔一個來源，進地圖時照清單生成（I1 的 `PlanCarried`）。
- 代價：安全屋裡看不到自己或隊友帶了什麼、不能試槍（D6）。

細節：

- **安全屋 World 不收「身上」**：安全屋模式的 World 不等上繳就入座，空手。這是 #404 `waitForHandIn = false` 的那條路，但要從「程序的選項」改成「這個 World 的模式說」（第 6.2 節的 `entry` 規則）：同一個程序會先後玩安全屋與地圖。
- **Client 的進場清單**：#404 第 6.3 節 Client 第 1 點，`EntryCarried` 只從上一個 `MultiGame` 帶過來。安全屋 World 沒有上繳，所以沒有 `EntryCarried`；到地圖 World 時 `ReadSave`、取新的 `request`：讀到的是安全屋裡改過的存檔。第二輪出發也一樣（上一輪的 `EntryCarried` 在 `CarriedOut` 後丟掉）。
- **`entry`**：在地圖 World 上繳前寫，收到 `CarriedOut` 寫完後清（#404 第 17.3 節）。安全屋段沒有 `entry`（第 10 節列安全屋段當掉重開的待定）。
- **`matchId`**：A1 是同一個程序，換 World 時 `matchId` 不變。#404 的「上繳前比對 `matchId`」照常成立；第二輪出發的上繳用新的 `request`，Match 照「U 已結算、新的 R′」那一列看（#404 第 6.3 節的表）：**那一列現在是拒絕**，要改成「換回安全屋之後的新一輪可以再上繳」（第 8 節 #404 一列）。
- **斷線保留座位**：地圖 World 照 #406。安全屋 World 的 `seat` 表推薦照常保留，讓隊友短斷線回來還在安全屋（存檔不受影響）。
- **單機**：讀檔時點從「房間按開始」移到「離開安全屋」（#404 第 6.2 節第 1 點，`SoloScreen.cpp:48` 一帶）。

### 4.2 寫回：撤離 → 安全屋（結算、寫檔）

規格的路徑是「撤離 → 安全屋（結算、寫檔）」；原本的流程（和本份修訂 0）是撤離後直接結算。#404 的設計是：撤離那一刻（`EndRound`）Match 送 `CarriedOut`，Client 收到就寫檔（#404 第 6.5 節）。兩者怎麼對齊是 **D11**：

| | 寫檔的時點 | 好處 | 代價 |
|---|---|---|---|
| **A（推薦）** | **撤離那一刻寫**（#404 照舊）；回到安全屋時**顯示**這一局的結算 | #404 不用改；Match 不必替已撤離的人保管結果（P9）；撤離之後、回安全屋之前當機，東西已經在存檔裡 | 「寫檔」比玩家看到結算早一步（玩家感受不到差別） |
| B | 回到安全屋時才寫：Match 保管已撤離者的結果，換回安全屋時才送 `CarriedOut` | 字面上和規格的順序一樣 | Match 要保管結果（P9「不留玩家資料」要另外解釋）；撤離後、換回安全屋前當機或斷線，東西靠 `entry`＋重送才拿得回，#404 第 17.5 節的重送要延到換回之後；合作要等全隊，結果可能保管很久 |

推薦 A：規格要的是玩家體驗的順序（撤離 → 回安全屋看到結算 → 存檔已經是新的），A 做得到；B 只是把寫檔延後，換來更長的遺失窗口。

**先撤離的人去哪（D12）**：P7 下，一個 Match 程序同時只跑一個 World；地圖 World 還有人時，不能先換回安全屋。

| | 做法 | 好處 | 代價 |
|---|---|---|---|
| **A（推薦）** | **等候畫面**：已撤離的人留在連線上，看著還在地圖裡的隊友（或只看等候畫面）；地圖裡沒人了（都撤離或離場），Match 換回安全屋 | 合作「活著的人全部撤離才結算」（P15）本來就要等；生存的「撤離立刻結算」由 D11 A 做到（結果立刻寫進存檔，只是畫面要等）；A1 不用改 | 一隊裡有人一直不撤離，其他人一直等：要有地圖的時間上限或「可以先離開回大廳」（S2 定；離開時東西已經寫檔，不算死亡） |
| B | 已撤離的人斷開 Match，回本機的私人安全屋 | 不用等 | 下一輪要重新連回、和隊友會合（「所有人都去開門」做不到）；等於 A2 的一半 |
| C | 同一個 World 兩塊區域（A3） | 撤離＝傳送回安全屋區域，不用等 | 第 3.3 節 A3 的全部代價 |

「等候畫面裡看隊友」要 Match 把地圖 World 的東西繼續送給已撤離的人：他們的 Peer 還在、沒有控制的角色，可見性照遊戲的規則（`PeerVisibility`）。用現有機制，不改 Engine。

---

## 5. 第 3、4 題：安全屋裡的東西與「無法受傷」

### 5.1 倉庫：容器還是介面

| | 做法 | 對 I4 |
|---|---|---|
| **A（推薦）** | **介面**：場景裡放一個倉庫箱（scene 物件），按 E 打開倉庫頁（Frame 的頁面，`state_machine`）。頁面直接編輯 Client 存檔的「身上」與「倉庫」 | S4′ 不多一種 holder；S7′ 的倉庫照 I4 現在的寫法（一件可帶 `contents`，格子等 I5） |
| B | **World 裡的容器**：倉庫是一個 holder，進安全屋時把整個倉庫上傳給 Match | S4′ 多一種「倉庫」holder；S7′ 的倉庫要改成帶格名的樹；倉庫進 wire；要配上第 4.1 節的 B（規格已定 A，所以 B 要另外把倉庫上傳） |

推薦 A，跟著第 4.1 節的 A 走（規格已定）：倉庫和「身上」都還在存檔裡，用 World 的容器去編輯存檔，等於多一條「存檔 ↔ World」的路。成熟遊戲的倉庫也幾乎都是 UI（第 2.1 節第 4 點）。

- 「身上 ↔ 倉庫」搬東西就是 #404 第 6.9 節留給之後的「整備畫面」，入口改成安全屋裡的倉庫箱。
- 拖放的畫法可以和 I4-ui 的背包畫面共用元件；資料的來源不同（存檔，不是 World 的 `ItemIn`）。

### 5.2 商人：World 裡的 NPC

- 商人是安全屋 scene 裡的物件（新的玩法組 `merchants`；`data`＝商人 id、位置、朝向）。玩家看著它按 E，和 I2 的門、撿起同一套 `Interactable`。
- **打開商店頁不是權威的狀態變化**，所以不經 Match。Client 本來就在 `Sim`／`Solo` World 算「現在看著哪個可互動物件」（`FocusInteraction`，`InteractionView.cpp:50`，用的是和 Match 同一個 `FindInteraction`）。焦點是商人時按 E，Frame 送頁面請求「打開商店」。這是 #411 C1 的同一個請求，只是入口從房間面板換成 E。私人安全屋（Local 端）也走同一條路。
- **交易**：照 #411 B1，給的東西進存檔的「身上」，放不下的進倉庫。聯機的交易**不必經 Match 權威**：第 4.1 節 A 之下，交易改的是 Client 存檔（P9、P14）。
- **對話與商店分開**（P12）：商人 NPC 的對話（之後的 Ink）最多發「打開商店」，和 E 的入口是同一個請求。商品是商人的資料檔（#411 的 `merchants/…/merchant.json`），和 scene 分開：scene 只說「這裡站著商人 X」。
- 任務白板也會是安全屋 scene 的物件、按 E 打開頁面，入口同一套；任務系統本身不在本份（第 12 節）。

### 5.3 「無法受傷」：模式還是地圖＋規則

規格寫「安全屋：不會受傷」，也寫「地圖決定規則」（P3）。在現在的資料形狀下（P11：規則放模式配置），推薦：

| | 做法 | 判定 |
|---|---|---|
| **A（推薦）** | **安全屋配一個安全屋模式**（`modes/safehouse.json`）和安全屋 arena；「不受傷」是這個模式選的規則表的值 | 照 P11；模式配置本來就是「用資料決定這一場掛哪些系統、用哪張規則表」。安全屋要開的玩法組（`interaction`、`merchants`、`stash`、`deploy`）和要關的（`pickups`、`targets`）也是模式的 `sets`。地圖只玩這一個模式＝「地圖決定規則」（D14 A） |
| B | arena 帶「不受傷」的旗標 | 推翻 `-arena-rules-split-approved` 的一部分（規則搬回 arena）；D14 B |
| C | scene 的區域規則（某區域內不受傷） | 是 A3 的那一種；P1 是整個安全屋都不受傷，不需要區域 |

**「不受傷」放在哪一張表**（S1 定欄位；這裡只寫方向）：

- 傷害的來源有三種：落下（`damage` 表的 `fall_damage`）、武器（`weapons/…` 的數值，在 `JudgeShots` 判）、拳頭。最直接的寫法是 `damage` 表多一個欄位，例如 `players_take_damage: false`，判定扣血的地方讀它。安全屋模式選 `rules/damage_none.json`，其他模式照舊。
- 同一個欄位的另一個值可以表達規格的「能否傷害隊友」（生存與合作的差別，P3），例如 `friendly_fire: false`。這一欄屬於對戰地圖的規則，由那一批定，本份只指出它們可以放在同一張表。
- 核心 PvP 選的表的值不變，它的權威 digest 逐位元 A/B 不受影響。新欄位進 `rulesDigest`，所以兩端一致。
- 安全屋裡沒有武器（物品沒生成），實際上只剩落下與拳頭。但規則照樣寫成「不受傷」，不寫成「沒有武器」：之後安全屋若要有靶場（D6 的 C），規則不必重寫。

---

## 6. 第 5 題：地圖流程要的資料（只寫需求，不設計具體地圖）

### 6.1 安全屋地圖

| 資料 | 放哪（現有格式） | 說明 |
|---|---|---|
| 地圖本體、範圍、`floor`、`kill_height` | arena 檔 v5（`maps/<id>.json`）、地圖資產 | 照現有格式；整體地圖由使用者重新調整 |
| 出生點 | arena 的 `spawns` | 共用安全屋要和容量一樣多（例 4 個），而且彼此靠近；私人安全屋一個就夠 |
| 商人 | scene 的新組 `merchants`（`objects[].data`：商人 id，對到 `merchants/merchants.json`） | 模式開了 `merchants` 才放（scene 格式第 5 節） |
| 倉庫箱 | scene 的新組 `stash`（`data`：可以是空物件；位置、外觀） | 同上 |
| 地圖進入點（門） | scene 的新組 `deploy`（`data`：門的位置與互動範圍） | **規格已定**：所有人都去開門才一起出發（D7） |
| 任務白板 | scene 的新組（任務那一批定） | 不在本份 |
| 結算顯示的位置 | 不需要場景資料（畫面上的頁面） | 回到安全屋時顯示 |
| scene 物件的 id | scene 格式第 3 節的手寫分配約定 | 新組的起點由 S1 定（例：商人 301 起、倉庫 401 起、門 501 起） |

### 6.2 模式與地圖的資料

**安全屋模式**（例 `modes/safehouse.json`）：

```json
{
  "version": 1, "id": "safehouse", "name": "セーフハウス",
  "rules": { "movement": "…", "damage": "rules/damage_none.json", "death": "…", "result": "…", "seat": "…", "entry": "rules/entry_no_carried.json" },
  "sets": { "interaction": {}, "merchants": {}, "stash": {}, "deploy": {} },
  "arenas": ["safehouse_team"]
}
```

- 安全屋模式放在另一份安裝清單 `modes/safehouses.json`（照 `modes.json` 的形）：大廳與單人房讀模式清單的程式不用改，也不會把安全屋列成可選的模式。
- **進場收不收「身上」**：模式規則表的一種（例 `entry` 表 `{version, carried: false}`），兩端照它，進 `rulesDigest`。安全屋 World 不收，對戰地圖 World 收。這取代 #404 的程序選項 `waitForHandIn`。D13 若選 B（訓練圖不讀存檔），訓練圖的模式也填 `carried: false`，同一個欄位。

**對戰地圖的規則**（之後的 PvPvE 模式；現在的 `core_pvp` 是否改成經安全屋見 D14）加一個欄位：

```json
"safehouse": { "mode": "safehouse", "arena": "safehouse_team", "shared": true }
```

- 沒有這一欄＝不經安全屋，直接進地圖：訓練圖（`sandbox`）就是這樣（**規格已定**）。
- `shared`：`true`＝共用安全屋（Match），`false`＝私人安全屋（本機）。D1 的兩種讀法只差生存的值。
- 這一欄是**流程資料**，不是這一場的規則：推薦**不進** `rulesDigest`。理由：安全屋 World 和地圖 World 各有自己的 `MatchInfo` 比對；這一欄只決定「下一個 World 是什麼」。S1 定案時再確認。
- 規格說「地圖決定規則」（P3）：這一欄放在「地圖用的那一份規則」裡。現在那一份是模式檔；地圖和規則怎麼對應是 D14。

### 6.3 選擇的地圖

不用新資料：房間照舊選地圖（`SceneChange::map`）與模式。生存、合作的兩個差別（P3）：能否傷害隊友是規則表的值（第 5.3 節），出生是否在同一個安全屋是 `safehouse.shared`（D1）。進正式地圖後出生在哪（合作在一起、生存隨機，P15 的來源 `-game-flow-and-gateway`）由使用者重新調整地圖時一起定，不在本份。

---

## 7. 建議的分批

D9 被規格推翻：對戰地圖一律經過安全屋，共用安全屋是主線（`-game-flow-spec-1202`）。分批跟著改。

### 7.1 樹狀總覽

```text
準備階段：安全屋（研究：本份）
├─ S0 safehouse-spike    high｜試做：PvP 的 Match 在同一程序換 Game World 去程與回程、連線保留、Client 跟著換（測試，不出貨）
├─ S1 safehouse-base     high｜安全屋的基礎：安全屋模式與安裝清單、不受傷規則、entry 規則、scene 組（merchants／stash／deploy 的骨架）、灰盒安全屋 arena；兩端（Match、Local）都建得出安全屋 World
├─ S2 safehouse-loop     high｜共用安全屋的循環：Match 主迴圈換 World、全員開門出發、撤離後的等候、地圖沒人時換回安全屋、Client 跟隨、loading、結算顯示、第二輪上繳
├─ S3 merchant（#411 重寫）high｜商人 NPC：E → 商店頁、寫存檔（B1、C1、D1 照舊）
├─ S4 stash-ui           high｜倉庫頁（整備畫面）：E → 倉庫頁、身上 ↔ 倉庫搬動、寫存檔
└─ S5 safehouse-private  high｜私人安全屋（只在 D1 選讀法 2、或 D15 要單人經安全屋時）：Safehouse 畫面、本機的去程與回程、多人私人的連線時點
```

```text
先後
  #404 合併 ─ S0 ─ S1 ─┬─ S2（主線）
                        ├─ S3 ─┐
                        ├─ S4 ─┴─（S3、S4 可以和 S2 並行；在共用安全屋裡用要等 S2）
                        └─ S5（有條件）
  S0 只用到 gyo2 現有的 net 與 PvP World，也可以先於 #404 開工
```

### 7.2 各批

粗估是寫本份時的參考，不是承諾；各批的宣告重估。文件（遊戲流程宣告、Gateway 交接說明、scene 格式、模式配置宣告）併進動到它的那一批，不另開 PR。

| 批 | 範圍 | 不碰 | 依賴 | 上段／下段（根據） | 模型／檔位（實作、審查、檢證；純粹 Code Review） | 粗估 |
|---|---|---|---|---|---|---|
| **S0** `v8-product-safehouse-spike` | 測試：Match 的 World 換兩次（安全屋 → 地圖 → 安全屋），檢查 Peer 重建、`Seats` 的計數、admission、`MatchInfo` 換新、`matchId` 不變、Client 用同一條連線換 World、世代通知與 `SpawnWithId` 的拒絕計數 | 出貨的流程與資料 | 無 | **上段**：協議（世代）、Architecture 的判斷（A1 成立與否） | Opus／high；Opus／high；Opus／high；Fable／high | 6～10 h |
| **S1** `-safehouse-base` | 第 5.3、6 節：安全屋模式、`modes/safehouses.json`、`damage` 的不受傷欄、`entry` 規則（取代 `waitForHandIn`）、scene 新組的讀檔與放置（`merchants`、`stash`、`deploy` 的骨架）、灰盒安全屋 arena（給使用者替換，D10）；Match 與 Local 都能建安全屋 World；單人若經安全屋（D15）的畫面放 S5 | Match 主迴圈的換 World；商店與倉庫的頁面 | #404 合併（`entry`）；S0 的結論 | **上段**：資料格式（模式、scene 組、規則表）、存檔流程的時點 | 同上 | 10～14 h |
| **S2** `-safehouse-loop` | 第 3.3、4 節：A1 的去程與回程、全員開門（D7）、撤離後的等候（D12）、地圖沒人時換回、Client 跟隨 `ServerWorldReplaced`、loading 與 `Waiting`、回安全屋的結算顯示（最小：帶出了什麼）、第二輪的上繳（#404 表的「已結算、新 R′」那一列）、安全屋段的斷線 | 商店與倉庫的頁面；Gateway；任務 | S1 | **上段**：網路流程、權威（出發與回程的條件）、存檔協議的一列 | 同上 | 18～26 h |
| **S3** `v8-arch-gyo2-merchant`（#411 重寫） | 第 5.2 節：`merchants` 組的互動、E → 商店頁；#411 的資料檔、B1、C1、D1 照原樣 | Match、net | S1 | **上段**：新資料格式、改 Client 存檔（照 #411 原本的判斷） | 同上 | 10～13 h |
| **S4** `-stash-ui` | 第 5.1 節 A：倉庫頁、身上 ↔ 倉庫的搬動規則（放得下嗎：照 I1 的格與 I2 的 `PlanPickup`）、寫存檔 | World 的 `ItemIn` | S1；I4-data 先合的話照樹形寫 | **上段**：改 Client 存檔（存檔格式的用法） | 同上 | 10～14 h |
| **S5** `-safehouse-private`（有條件） | 第 3.2 節：`Safehouse` 畫面（`Solo` 槽）、本機的去程與回程；D1 讀法 2 時加多人私人的連線時點與 Match 的開始條件（D8） | 共用安全屋 | S1 | **上段**：流程與存檔時點 | 同上 | 8～14 h |

- 模型照 `agents/navigator.md`：上段不用小模型；實作與審查用 Opus；純粹 Code Review 用 Fable／high。檔位 high（gearbox 的主力）。S2 的出發與回程條件若碰到決定性的局部，開卡時再判斷要不要升 xhigh（使用者 2026-11-19：xhigh 只在需要調查時用），升的話先問。
- **空窗期**（P4）：核心 PvP 的第一把槍要等 S1＋S3 合併（S3 在單人或 S2 之後的共用安全屋裡用）。使用者已決定不補。

---

## 8. 對其他卡的影響

照本份的推薦與規格已定的部分（D2 A1、D3 A〔規格已定〕、D4 A、D5 A、D7 A〔規格已定〕、D11 A、D12 A）。

| 卡 | 要改什麼 | 選了別的選項時 | 時機 |
|---|---|---|---|
| **#404 存檔批**（`claude/gyo2-save-loadout`） | **合併前不用改**。之後由 S1、S2 改：(1) 程序選項 `waitForHandIn` 換成模式的 `entry` 規則（S1）；(2) 單機讀檔從「房間按開始」移到「離開安全屋」（#404 第 6.2 節第 1 點；S5）；(3) #404 第 6.9 節留給之後的「整備畫面」由 S4 接手；(4) #404 第 6.5 節「收到 `CarriedOut` → 寫檔 → 回大廳」改成「寫檔 → 留在連線上等候 → 跟著換回安全屋」（D11 A：寫檔時點不變；S2）；(5) #404 第 6.3 節的表「U 已結算、用新的 R′ → 拒絕」改成「換回安全屋之後的新一輪 → 照新入座」（第二輪出發；S2）；(6) 訓練圖：規格「不會處理存檔」和 #404 D2（`-save-loadout-d`：上繳、結束時還原）怎麼對齊是 D13 | D11 B：`CarriedOut` 延到換回安全屋才送，#404 第 6.5、17.5 節的重送要延後。D13 B：訓練圖不上繳、空手進場，推翻 `-save-loadout-d` 的一部分（S1 的 `entry` 規則可以直接表達） | S1、S2 開卡時 |
| **#411 商人批**（`claude/gyo2-merchant-af7974`，暫停） | 宣告重寫成 S3：A（放哪）從 A1 房間畫面改成「安全屋裡的 NPC，E 打開商店頁」；B1、C1、D1、資料檔、digest 的判斷（不進 `rulesDigest`、不進任何 World）**照原樣**；#411 第 8.2 節統合 S9 的 diff 只改「入口在哪」；拿掉 `pvp_room.json` 的商人面板；#411 第 9 節的停止條件與檔案表照 S1 的 scene 組重寫；依賴從「#404 合併」改成「S1 合併」 | D3 已由規格定 A，所以「商人要 Match 權威」那條路不會出現 | S1 動工後 |
| **#413 背包 I4**（`claude/gyo2-inventory-i4-545dab`） | S4′ **不**多「倉庫」holder；S7′ 的倉庫照 I4 現在的寫法；**S9′** 改寫成「商人（安全屋的商店頁）只把東西放進存檔的最外層或倉庫，保留已有件的 `contents`」，意思不變，只改出處；**Q2 已定 B**（`-inventory-i4-q1-q3`），本份不牽動；Q3 的 `death` 規則掛在模式上，和第 6.2 節「地圖用的那一份規則」是同一份（D14）；第 3.3 節關聯表加 S4（倉庫頁）：I4-data 先合，S4 就照樹形寫；I4-ui 的拖放元件可以和 S4 共用；寶箱是 I4 的容器，不在本份 | D4 B：S4′ 多一種 holder「倉庫」，S7′ 的倉庫改成帶格名的樹，倉庫進 wire；I4-data 的範圍變大 | I4 統合核准前，把 S9′ 的出處與關聯表的 S4 一列補進去 |
| **遊戲流程框架**（`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md`） | 第 3.4 節的表：訓練圖不變；對戰地圖多人在 `MultiGame` 之內跟著 Match 換（去程、等候、回程）；3.3 單人的流程看 D15；3.5 的開始條件（共用安全屋：地圖 World 的 `Waiting` 照舊；私人：D8）；3.7 的跳轉表加三列；拿掉房間的商人面板 | D2 A2：3.4 的多人流程要處理「遊戲中 connect 換掉」，每一輪兩次 | S1、S2、S5 各改自己的那一段 |
| **Gateway**（`gateway-client-handoff.zh-Hant.md`、外部協議 v1） | **A1 之下不改協議**。交接說明第 1 節的流程圖改成「started → 安全屋 ↔ 地圖（同一個 Match）→ 離開回大廳」；第 4 節補「Match 會換 World（世代），Client 跟著換、不重連」；`StartedTTL`（6 小時）是一隊在同一個 Match 上的上限，夠不夠交 S2 | D2 A2：房間多狀態、每一輪分配一次、connect 中途換、外部協議升版、Go 的 rooms／matches 都要改 | S2 |
| **#406 斷線保留座位**（已併進 #404） | 安全屋 World 的 `seat` 表推薦照常保留；等候中的人（已結算、還連著）斷線不影響存檔；安全屋段當掉重開回不來（沒有 `entry`）列為待定（第 10 節） | — | S2 |
| **模式配置**（`mode-config-declaration.zh-Hant.md`） | 第 3.2 節的欄位表加 `safehouse`（流程資料，推薦不進 `rulesDigest`）；安全屋模式的安裝清單；`damage` 表的不受傷欄（之後的友傷欄同表）；`entry` 規則的種類；「地圖決定規則」怎麼落在資料上（D14） | D14 B：arena 加欄，推翻 `-arena-rules-split-approved` 的一部分 | S1 |
| **scene 格式**（`scene-format.zh-Hant.md`） | 第 3 節的手寫 id 分配加三個組的起點；各組的 `data` 寫在那一組的說明 | — | S1 |

---

## 9. 層次歸屬（第 6 題）

每一項先寫前提：這件事 Engine 要解決（只有 Engine 做得到），還是作者能處理。

| 項目 | 前提 | 證據 | 結論 |
|---|---|---|---|
| 伺服器換 World、連線保留（去程與回程） | Engine：連線與世代在 net 裡，作者碰不到 | `NetModule.cpp:302`、`NetService.hpp:97-99`、`net.zh-Hant.md:261-263`、`ReplicationTests.cpp:336-362` | **已有**，不補 |
| Client 換 World、同一條連線 | Engine | `NetService.cpp:92` | **已有** |
| Client 換場景的時機（兩幀之間） | Engine（runner） | `sdl_window` 的 `betweenFrames`（遊戲流程宣告 3.2） | **已有** |
| Match 在兩幀之間換 World | 作者：Match 的主迴圈是產品自己寫的 | `match_main.cpp:383-435`（`RunFrame` 的迴圈）；`Product::ReplaceWorld`（`Product.hpp:181-185`） | 作者層，不補 Engine |
| 換 World 時帶東西過去 | Engine 有 `CarryOver`（Resource，不能帶 EntityId） | `Setup.hpp:275-279` | 推薦的做法不用帶：去程與回程都經存檔的清單 |
| World 之間搬實體 | Engine 才做得到（Kernel 的實體與 ID） | Bevy 沒有（`clone_entities.rs:493,504` 只在同一個 World 內）；Unity 有（`EntityManager.cs:3941-4114`）；GYO Kernel 沒有對應的 API | **缺口存在，但用不到**（上繳時點規格已定 A） |
| 一個程序同時跑多個 net World | Engine（D-3） | `NetService.hpp:103-104` | 不補：先撤離的人用遊戲規則處理（D12）；補它等於一個 Product 多個 net 角色，是 net 的大改動，沒有點名的需要 |
| 等候畫面的可見性 | 作者 | `PeerVisibility`（遊戲流程宣告 3.5 已用） | 用現有機制 |
| 出發與回程的條件、全員就緒 | 作者 | `Waiting`／`Playing` 是遊戲的規則（遊戲流程宣告 3.5、7） | 遊戲規則 |
| 不受傷、能否傷害隊友 | 作者 | 模式配置宣告 0.2：Engine 不新增機制 | 遊戲規則（規則表的值） |
| 倉庫頁、商店頁、結算顯示 | 作者 | `state_machine` 的頁面（遊戲流程宣告 3.7）、UI Module | 遊戲 |
| 商人 NPC、門、E 互動 | 作者 | I2 的 `Interactable`、`FindInteraction`（`Interaction.cpp:31`） | 遊戲 |
| 安全屋的模式與資料 | 作者 | 模式配置、scene 格式 | 遊戲的資料契約 |
| 房間與 Match 的分配 | 作者（產品的服務） | `rooms.go:385`、`local.go:66-79` | A1 不改 |

**結論：推薦的做法不用改 Engine。** 已知的 Engine 缺口有兩個（World 之間搬實體、一個程序多個 net World），推薦的做法都用不到。

---

## 10. 未確認清單

### 10.1 GYO 這邊還沒實際跑過的

1. **PvP 的 Match World 換掉之後各部分是否正常**：net 的測試用的是通用的測試遊戲（`ReplicationTests.cpp:336-362`），PvP 的 `MatchWorld`（`Seats` 的計數、admission、`MatchInfo` 換新、地圖在生成階段讀完再開始）沒換過，回程（換回安全屋）也沒換過。S0 就是做這個。
2. **換 World 那幾幀，Client 的舊 World 收到新世代的訊息**（`net.zh-Hant.md:273`）：PvP 的 Client 在收到 `ServerWorldReplaced` 的那一幀換掉，是否就沒有可見的錯誤，S0 量。
3. **Client 換 World 時實體 ID 的範圍**（握手給的 `idRange`，`Handshake.cpp:153`）：連線沒換，範圍沿用；和 scene 的固定 ID（`3 100 000`＋id）在新 World 裡是否有衝突，S0 確認。
4. **安全屋段的當機重開**：安全屋段沒有 `entry`，重開的 Client 回到主選單，不知道房間 id（開始後的房間不在列表）。要不要讓存檔記下「在某個房間裡、還沒上繳」以便回去，S2 開卡時定（不影響物品：安全屋裡什麼都沒交出去）。
5. **等候太久**：一隊裡有人一直不撤離時，等候中的人能不能先離開、地圖有沒有時間上限，S2 定（D12 A 的代價）。
6. **多人私人安全屋與 Match 的開始條件**（只在 D1 讀法 2）：現在的開始期限從第一個連上的人算起，預設 60 秒（`PvpWorld.cpp:1589` 一帶）。D8。
7. `safehouse` 欄要不要進 `rulesDigest`：第 6.2 節推薦不進，S1 定案時再確認。

### 10.2 公開資料裡憑記憶、或只有二手資料的

- DRG 從 Rig 進任務用 seamless travel 還是 non-seamless travel；Rig 上能不能開槍。
- Helldivers 2：艦上不能開槍、架構是 P2P、host 在艦上離開就解散（玩家說法）。
- GTFO 的大廳是不是 3D 場景、是否 P2P。
- Hunt 的準備畫面是 UI。
- Tarkov：藏身處是本地載入、狀態存在伺服器；倉庫、商人、跳蚤市場是畫面；按下配對後裝備就鎖住。Fandom wiki 回 HTTP 402，打不開。
- Destiny 2：社交空間和任務是不同的 instance。
- Warframe：Orbiter 是單人的本地場景。
- Fortnite：出生島和比賽在同一台伺服器（只用在 A3 的參考）。
- 帶進場的物品在什麼時間點從倉庫扣掉：每一款都沒找到。

### 10.3 本機沒有的源碼（本卡沒有下載；交主會話問使用者要不要取得）

| 源碼 | 用來確認什麼 | 備註 |
|---|---|---|
| Unreal Engine（`ServerTravel`、seamless travel、`GameModeBase::GetSeamlessTravelActorList`、`PlayerState::CopyProperties`） | A1 的對照：換關時哪些物件帶過去、連線怎麼保留 | 要 Epic 帳號，本機沒有 |
| Lyra Starter Game | 模式（Experience）與換關的組合 | 同上 |
| DRG、Helldivers 2、GTFO、Hunt、Tarkov | — | 閉源，只能靠公開資料 |

---

## 11. 要使用者決定的點

「規格已定」的不再是決定點，列在表後面，附 HANDOFF 列名。

| # | 問題 | 選項 | 推薦 | 機制、取捨與證據 |
|---|---|---|---|---|
| **D1（待定：主會話正在問使用者）** | 生存模式是不是各自一間安全屋 | **讀法 1** 所有人同一間：「不管合作還是生存，都會在這裡」，合作與生存都用共用安全屋；「出生是否在同一個安全屋」指的是別的差別（例如進正式地圖後出生在一起或分開）<br>**讀法 2** 生存各自一間：「出生是否在同一個安全屋」照字面，生存是私人安全屋，合作是共用<br>（兩種都是第 6.2 節 `shared` 的值，機制相同） | **不選**（照主會話的交代） | 讀法 1：只要 S2，不需要 S5（除非單人要經安全屋，D15）；「所有人都去開門了，才會一起進入」在生存也成立。讀法 2：要 S5；生存的「一起進入」只能靠 Match 的開始條件近似（D8）；先撤離的生存玩家回本機的私人安全屋，D12 的問題只剩合作 |
| **D2** | 共用安全屋 ↔ 地圖：同一個 Match 換 World，還是另開 Match | **A1** 同一程序換 World／**A2** 兩個 Match 程序／**A3** 同一個 World 兩塊區域 | **A1** | 第 3.3 節。和規格的回程相容：回程也是同一個動作。A1：Engine 已有世代機制（`NetModule.cpp:302`、`net.zh-Hant.md:261-263`），Gateway 協議不變，DRG 同形；要 S0 先證明 PvP 的 Match World 換得動。A2：每一輪都要分配、全員換兩次連線，Gateway 協議升版。A3：違反 P8、P11 |
| **D4** | 倉庫是容器還是介面 | **A** 介面（場景的倉庫箱 → 倉庫頁，編輯存檔）／**B** World 的容器（holder「倉庫」） | **A** | 第 5.1 節。跟著規格已定的上繳時點；成熟遊戲幾乎都是 UI；I4 的 S4′、S7′ 不用改 |
| **D5** | 聯機的交易要不要經 Match 權威 | **A** 不經：商店頁改 Client 存檔（#411 的判斷照舊）／**B** 經 Match | **A** | 第 5.2 節。P9、P14：存檔在 Client，作弊風險原型階段接受；上繳時點規格已定 A，所以安全屋裡沒有物品在 Match |
| **D6** | 安全屋裡看不看得到裝備 | **A** 第一版不顯示（手上空的，裝備在倉庫頁與商店頁看）／**B** 只給看的外觀（沒有權威、不生成物品）／**C** 真的生成物品 | **A** | A 最小；B 是之後可以加的顯示功能；C 要上繳時點改成 B，和規格的「進入正式地圖（刪檔）」不合 |
| **D8**（只在 D1 讀法 2） | 多人的私人安全屋：Match 什麼時候開始 | **A** 照現在的 `Waiting`：全員上繳並就緒、或期限到；期限移到模式資料、拉長；晚到的成員照 #404 上繳入座<br>**B** 不等：每個人上繳後就入座<br>**C** 限時：安全屋裡最多待 N 秒 | **A** | A 保留「開始前不送位置」的公平性（`-loading-screen-and-relevance`），也最接近規格的「一起進入」 |
| **D10** | S1 的安全屋 arena 誰做 | **A** S1 做一張最小的灰盒圖，之後由使用者替換／**B** 等使用者的地圖 | **A** | P4：使用者會重新調整整體地圖。A 讓 S1～S4 不必等地圖；替換只改資料 |
| **D11**（新，規格帶出） | 撤離後的寫檔：撤離那一刻，還是回到安全屋時 | **A** 撤離那一刻寫（#404 照舊），回安全屋時顯示結算／**B** 回到安全屋時才寫（Match 保管結果） | **A** | 第 4.2 節。A：#404 不用改、Match 不保管玩家資料、遺失窗口最短；玩家看到的順序和規格相同。B：字面一致，但 Match 要保管結果、遺失窗口變長 |
| **D12**（新，規格帶出） | 先撤離的人去哪（地圖 World 還有人） | **A** 等候畫面，地圖沒人時全隊一起換回安全屋／**B** 斷開 Match、回本機的私人安全屋／**C** 同一個 World 兩塊區域 | **A** | 第 4.2 節。P7：一個 Match 程序同時只跑一個 World。A 和合作「全部撤離才結算」相符；生存「撤離立刻結算」由 D11 A 做到；要補時間上限或「先離開回大廳」（S2） |
| **D13**（新，規格帶出） | 訓練圖「不會處理存檔」怎麼讀 | **A** 不寫：照 #404 D2（`-save-loadout-d`），進場仍上繳、結束時還原<br>**B** 不讀也不寫：空手進場、不上繳，槍彈只從地上撿 | **B**（推翻 `-save-loadout-d` 的一部分，要使用者確認） | B 和規格的「單純用來練習，地上有槍和子彈」字面一致，也去掉訓練圖的上繳與還原；S1 的 `entry` 規則（`carried: false`）直接表達，沒有額外的機制。A 是使用者 12-01 的決定，規格之後寫了「不會處理存檔」，所以要使用者說是否推翻 |
| **D14**（新，規格帶出；交主會話判是否在本卡範圍） | 「地圖決定規則」（P3）和「規則放模式配置、`death` 掛在模式上」（P11）怎麼並存 | **A** 資料形狀不動：模式檔＝一組規則；每張地圖只出現在一個模式檔的 `arenas` 裡＝「地圖決定規則」；生存與合作是那一組規則裡的兩個變體（友傷、安全屋共用），房間選變體<br>**B** arena 檔加 `kind`（訓練／對戰），由它決定規則組 | **A** | A 不推翻 `-arena-rules-split-approved` 與 I4 Q3；「訓練圖」＝`sandbox` 那一組，「對戰地圖」＝之後的 PvPvE 那一組。B 把規則的選擇搬回 arena。現在的 `core_pvp` 屬哪一組（經不經安全屋）也在這一題 |
| **D15**（新） | 單人怎麼走 | **A** 單人照對戰地圖的路徑：私人安全屋（S5）→ 正式地圖 → 回安全屋／**B** 單人只玩訓練圖的路徑／**C** 等使用者補規格 | **C** | 規格只寫了多人的兩條路徑（「訓練圖（多人）」「對戰地圖（多人）」）；單人現在存在（單人房）。不推薦自己補 |

**規格已定、不再是決定點的：**

| 原決定點 | 規格定的內容 | 出處 |
|---|---|---|
| D3 上繳時點 | 離開安全屋、進正式地圖時上繳（「進入正式地圖（刪檔）」）＝原推薦 A | `v8-arch-gyo2-game-flow-spec-1202` |
| D7 共用安全屋的出發條件 | 全員到出口：「所有人都去開門了，才會一起進入正式地圖」＝原推薦 A（「倒數秒數」等細節 S2 定） | 同上 |
| D9 共用安全屋什麼時候做 | **推翻**原推薦（等合作模式）：對戰地圖一律經安全屋，共用安全屋是主線 | 同上 |
| 訓練圖經不經安全屋 | 不經 | 同上 |
| 撤離後去哪 | 回安全屋（結算、寫檔）；寫檔時點見 D11 | 同上 |

### 11.1 本卡自己判的（使用者可以推翻）

- 安全屋的種類（私人／共用）做成資料欄，不寫死：AGENTS §1 第 10 條（預設值方便、不綁作者）；D1 的兩種讀法共用一套機制。
- 安全屋模式另放一份安裝清單 `modes/safehouses.json`：大廳與單人房讀模式清單的程式不用改，也不會把安全屋列成可選的模式。
- 「收不收『身上』」從 #404 的程序選項（`waitForHandIn`）移到模式規則：同一個程序會先後玩安全屋與地圖兩個 World（A1）。
- 打開商店頁、倉庫頁走 Client 的焦點（`FocusInteraction`），不走 Match 的 `JudgeInteractions`：打開頁面不是權威的狀態變化。
- 文件併進動到它的那一批（`fewer-prs`），不另開文件批。

---

## 12. 規格帶出的新功能（不在本卡）

規格（`-game-flow-spec-1202`）裡和安全屋流程相鄰、但不在本卡範圍的，列出來給主會話排：

| 功能 | 和本份的接點 |
|---|---|
| 任務白板與任務系統 | 白板是安全屋 scene 的一個物件、按 E 打開頁面（第 5.2 節同一套入口）；接任務可能改存檔或帶進地圖，那時要對齊上繳的清單 |
| Boss、怪物 | PvPvE 地圖的內容；怪物研究 #412 |
| 寶箱 | I4 的容器（#413）；地圖 World 裡的東西，和安全屋無關 |
| 結算畫面的內容 | S2 只做最小的「帶出了什麼」；戰利品、擊殺數等內容另批（#404 P7） |
| 友傷規則（生存與合作的差別之一） | 第 5.3 節：和「不受傷」放在同一張規則表 |
| UI 優化、地圖 mesh 轉化 | 規格的「缺陷」；和本份無關（批次表〈機制層總覽〉已列） |

---

## 13. 結論（一段話）

規格定了兩條路徑：訓練圖不經安全屋；對戰地圖是「安全屋 → 正式地圖（刪檔）→ 撤離 → 回安全屋（結算、寫檔）」，所有人開門才一起出發。共用安全屋因此是主線。推薦在房間開始時分配的那個 Match 上，**同一個程序換 World**，去程和回程都是同一個動作：GYO 的 net 已經有「伺服器換 World、連線保留、整份重送」的世代機制，對應 DRG 的 Rig ↔ 任務、Unreal 的 `ServerTravel`，所以 Engine 與 Gateway 協議都不用改。「身上」在進正式地圖時上繳（規格已定），撤離那一刻寫回、回安全屋時顯示結算（D11 A），先撤離的人在等候畫面等地圖沒人再一起回去（D12 A）；倉庫與商人是編輯 Client 存檔的畫面，入口是場景物件與 NPC。分批是 S0（試做換 World）→ S1（安全屋的基礎）→ S2（共用安全屋的循環）／S3 商人／S4 倉庫頁，S5 私人安全屋看 D1 與 D15。生存是不是各自一間（D1）等主會話問使用者的結果。

---

## 修訂紀錄

- **修訂 1**（2026-12-02，`v8-arch-gyo2-game-flow-spec-1202`）：
  - 前提表：P1 換成規格的安全屋描述；加 P2（兩條路徑）、P3（地圖決定規則；模式只差友傷與安全屋）、P15（合作與生存的結算）；P11 加 I4 Q3（`death` 掛在模式）；P14 加 I4 Q2 已定 B。
  - 第 0 節：例子改成兩條路徑，加上撤離後回安全屋。
  - 第 3 節：共用安全屋改成主線；A1／A2／A3 都要能來回；私人安全屋改成有條件（D1 讀法 2、單人）。
  - 第 4 節：上繳時點標「規格已定」；新增 4.2「撤離 → 安全屋」：寫檔時點（D11）、先撤離的人去哪（D12）。
  - 第 7 節：D9 被推翻；S2 改成主線（含回程），單人與私人拆成有條件的 S5。
  - 第 8 節：#404 加第 (4)～(6) 點；#413 的 Q2 改成「已定 B」；Gateway 與流程框架加回程。
  - 第 11 節：D1 改成兩種讀法、標待定、不選；D3、D7、D9 移到「規格已定」；新增 D11～D15。
  - 新增第 12 節「規格帶出的新功能」。
