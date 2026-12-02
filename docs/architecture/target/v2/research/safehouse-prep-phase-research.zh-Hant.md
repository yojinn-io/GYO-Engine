# 準備階段與安全屋：研究（`v8-research-safehouse`）

2026-12-02 新建。Owner：研究卡（GYO2 重建主會話開出；HANDOFF `v8-arch-gyo2-prep-safehouse`）。作者 Opus 5.5／high。**只研究、不實作**；之後怎麼排實作批由使用者決定。

查證等級分三種。**源碼**：本機 `~/Code/GitHome`，附檔名與行號，路徑從各 repo 的根算起。**GYO 源碼**：本 worktree，`gyo2` `afa54a2ea`；三張未合併的卡讀的是各自分支的 head：#404 `5cf6a114e`、#411 `47d599ca1`、#413 `04df9d402`。**未確認**：憑記憶，或只找到二手資料。

源碼偵察由兩個子代理做（Opus／high）：一個讀參考引擎，一個讀公開資料。主要行號由本卡抽查過（Unity `GhostSendSystem.cs:813-817`、replicon `lib.rs:566-572`、GYO 的全部行號）。

---

## 0. 用遊戲的例子開頭

**小林（單人，或多人的生存模式）**：在房間選好地圖「Kiriyu 撤離」，按開始，先到一間**只有他自己**的安全屋。

1. 牆邊站著商人。小林按 E，打開商店頁，領了一把射釘槍和 120 發。這次交易直接寫進他的存檔，「身上」多了這幾件。
2. 角落有一個倉庫箱。按 E 打開倉庫頁，把上一局帶回來的一盒子彈從倉庫拖到口袋，同樣寫進存檔。
3. 他試著跳下二樓，沒有扣血：這裡的模式規則是「不受傷」。
4. 走進出口的門，畫面蓋上 loading。這時他的「身上」才交給要玩的那個 World：單人交給本機的遊戲 World；多人交給 Match，也就是上繳。之後就是 #404 已經設計好的流程：收到收據、存檔清空「身上」、斷線保留座位。
5. 安全屋裡他手上沒有槍。槍在存檔裡，還沒有生成成物品實體；進地圖時才生成。

**小林、小王、小陳（多人的合作模式）**：房主按開始，三個人**連上同一個 Match**，出現在同一間安全屋，看得到彼此走動。各自找商人、開倉庫，都是寫自己的存檔，Match 不參與。三個人都走進出口區之後倒數 5 秒，Match **在同一個程序裡把 World 換成選好的地圖**，連線不斷。三個 Client 跟著換自己的遊戲 World，蓋上 loading，比對地圖之後上繳「身上」，等全員就緒才開始（遊戲流程宣告 3.5 的 `Waiting` → `Playing`）。

這份研究回答兩件事：上面每一步用什麼機制，以及哪些 Engine 已經有、哪些是遊戲規則。

---

## 1. 前提表

| # | 前提 | 誰定的／出處 | 掛在它上面的結論 |
|---|---|---|---|
| P1 | 流程是「房間 → 安全屋 → 選擇的地圖」；安全屋裡可以準備、開倉庫、和商人交易，不會受傷；「生存只有自己，協作都在一起」 | 使用者；HANDOFF `v8-arch-gyo2-prep-safehouse` | 全部 |
| P2 | 空窗期不補（不發預設武器、不做臨時商人）；訓練場怎麼試玩由使用者自己調；整體地圖要重新調整，本卡不改地圖檔 | 使用者 2026-12-02（主會話） | 第 7 節的批次不含臨時來源；第 6 節只寫地圖的資料需求 |
| P3 | World＝場景；換場景＝同一個 Product 換前台 World | 使用者（`-net-connect-target-user`、R1b 選 B）；`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md:24` | 第 3 節：安全屋和地圖是兩個 World |
| P4 | 單人不連任何伺服器 | 使用者；同上 `:28` | 私人安全屋在 Client 本機（第 3.2 節） |
| P5 | 一個 Product 只有一個帶 net 角色的 World | 使用者（net D-3）；`engine/modules/net/include/engine/net/NetService.hpp:103-104` `Bind` | 一個 Match 程序同一時間只跑一個 World，只能先後換，不能同時跑安全屋和地圖 |
| P6 | 一個 World 玩一個模式、一張 arena | 遊戲規則（大地圖宣告 15.3、模式配置宣告 3.3）；`games/object_fps_pvp/src/world/PvpWorld.cpp:1004-1008` | 安全屋 → 地圖＝換 World，不是在同一個 World 裡換圖 |
| P7 | 存檔放在 Client，分「身上」和「倉庫」；聯機進場時上繳、結算時寫回；Match 不留玩家資料 | 使用者 `-save-loadout-rules`；#404 | 第 4 節上繳時點；安全屋裡的交易與倉庫都寫 Client 存檔 |
| P8 | 斷線保留座位；收據之後斷線算意外，`entry` 讓重開的 Client 接回 | 使用者 `-disconnect-keep-seat`、`-keep-seat-*`；#404 第 17 節 | 第 4 節：上繳點決定保留座位從哪裡開始管 |
| P9 | 規則不綁地圖：arena 只放地圖類資料，規則放模式配置 | 使用者 `-arena-rules-split-approved` | 第 5 節：「不受傷」是模式規則 |
| P10 | 對話與商店是兩個系統；台本最多發「打開商店」 | 使用者 `-dialogue-not-shop` | 第 4.3 節商人 |
| P11 | Gateway 是 Match 以外所有事情的入口（房間、配對與分配、憑證）；遊戲的 UDP 直連 Match | 使用者 `-game-flow-and-gateway`、`-direct-connect-and-kick-old` | 第 3.3 節：選 A1 時 Gateway 的協議不變 |
| P12 | 原型階段不考慮防作弊；已知縫要寫明 | 使用者（#404 P14） | 商人與倉庫改的是 Client 存檔，作弊風險照舊接受 |
| P13 | 多人模式：合作在一起，生存隨機出生 | 使用者 `-game-flow-and-gateway` | P1 的「生存只有自己」怎麼讀（第 11 節 D1） |

**P1 的讀法要使用者確認（D1）。** 主會話的交代寫的是「單人（生存只有自己）與協作（都在一起）」。字面也可以讀成「生存模式只有自己」：生存在多人時也是各自隨機出生（P13），單人房也一直被當成生存（遊戲流程宣告修訂 6）。兩種讀法只差「多人的生存房間，安全屋是私人的還是共用的」。本份的設計把這件事做成**模式資料的一個值**（第 6.2 節的 `safehouse.shared`），兩種讀法都支援；要使用者定的只是出貨模式填什麼值。

---

## 2. 各家比較

### 2.1 遊戲：準備的地方怎麼切 World、怎麼帶隊伍進地圖（公開資料）

| 遊戲 | 準備的地方 | 進地圖 | 倉庫／商店 | 不受傷 | 依據 |
|---|---|---|---|---|---|
| Deep Rock Galactic | Space Rig 是 3D 場景，單人與多人同一個；多人由 host 的電腦當伺服器（P2P） | 只有 host 能選任務；host 進艙 15 秒強制出發，全隊都在艙內就縮成 5 秒；倒數開始後不能再踢人、關閉加入；任務結束全隊回 Rig。同一個 session 換關卡（推測：沿用同一個 host；用的是 seamless travel 還是 non-seamless travel，**未確認**） | 裝備台、商店都是場景物件，走過去按互動，打開的是 UI | 不是完全無敵：只留少數趣味性的死亡，死了在 Medbay 重生 | deeprockgalactic.wiki.gg 的 Multiplayer、Rig 頁 |
| Unreal（DRG 用的引擎） | — | `ServerTravel`：伺服器換地圖，對每個 client 呼叫 `ClientTravel`。non-seamless travel 會先斷線、再重連同一台伺服器；seamless travel 經過一張小的 transition map，不斷線，PlayerController／PlayerState 帶到新地圖（`CopyProperties`） | — | — | Epic 官方文件 Travelling in Multiplayer；**本機沒有 Unreal 源碼** |
| Helldivers 2 | 驅逐艦是 3D 場景；戰爭桌、Armory、投放艙都是場景物件 | 從艦上投放；host 在艦上離開，整個大廳就解散（玩家說法，**未確認**） | 場景終端打開 UI | 艦上不能開槍：**未確認** | helldivers.wiki.gg Super Destroyer |
| GTFO | 大廳從選單開（是不是 3D 場景：**未確認**） | 全員按 ready 才一起降下 | **未確認** | **未確認** | 二手攻略 |
| Hunt: Showdown | 選單 UI（**未確認**） | 後端配對，比賽在專用伺服器；斷線後 10 分鐘內可以回到原本那一場 | UI | — | huntshowdown.com 官方新聞（重連、配對） |
| Escape from Tarkov | 藏身處是可以走動的 3D 地堡，有靶場、能開槍；是本地載入、狀態存在伺服器：**未確認** | 突襲在伺服器上跑，和藏身處是不同的 session；1.3.5.0 起，斷線時 Client 直接回到原本的突襲 | 倉庫、商人、跳蚤市場是畫面（**未確認**） | 藏身處裡能開槍 | patch notes 報導（二手） |
| Warframe | Orbiter 是個人的（是不是本地場景：**未確認**）；Relay 是多人 hub，每個 instance 上限 50 人 | Relay 和任務是不同的 instance | Relay 的商人是場景 NPC | Relay 裡不能用技能（no power zone） | wiki.warframe.com Relay |
| Destiny 2 | Tower 是社交空間，有 instance 人數上限 | 社交空間和任務是不同的 instance，中間經過軌道畫面（**未確認**） | — | — | 二手報導 |
| The Cycle: Frontier | Prospect Station；第三季以前，NPC「只是打開選單的按鈕」 | 星球的 instance 每次開 6 小時，和站內分開 | 選單 | — | levelinfinite 官方新聞 |

**共同點與分歧：**

1. **合作遊戲**（DRG、Helldivers 2、GTFO）：準備場景是 host 的 3D 場景，和任務屬於**同一個 session**，從那裡換關卡、不換伺服器。單人與多人用同一套。
2. **PvP 撤離類**（Hunt、Tarkov、The Cycle）：準備的地方和比賽伺服器是**分開的 session**。準備的地方是 UI，或是個人的 3D 場景（Tarkov 藏身處）。
3. **多人的社交 hub**（Warframe Relay、Destiny Tower）是另一種東西：有獨立的 instance 和人數上限，跨隊伍共用。P1 的安全屋是一隊一間，不是這種。
4. **倉庫與商店幾乎都是 UI**。分歧只在入口：場景物件／NPC（DRG、Helldivers、Warframe），或直接從選單打開。
5. **「不受傷」是規則**，不是場景本身的性質（Warframe 禁用技能，DRG 只留趣味死亡，Tarkov 的藏身處反而能開槍）。
6. **出發要全員同意，出發後鎖住隊伍**（DRG、GTFO、Dark and Darker）。
7. **帶進場的物品在什麼時間點從倉庫扣掉**：每一款都沒找到可靠的公開資料（**未確認**）。

GYO 的需求剛好是兩種的組合：合作（共用安全屋）照第 1 點，生存或單人（私人安全屋）照第 2 點的 Tarkov 型。

### 2.2 引擎：換場景、World 之間搬實體、換伺服器（源碼）

| 機制 | Bevy（主參考） | Unity Netcode for Entities 7.2.0 | lightyear／bevy_replicon | Godot | GYO 現況 |
|---|---|---|---|---|---|
| 換關卡的基本做法 | 同一個 World 換狀態：`OnEnter`／`OnExit`（`crates/bevy_state/src/state/transitions.rs:19,25`）；`DespawnOnExit` 清掉綁在狀態上的實體（`crates/bevy_state/src/state_scoped.rs:145`、`:160-177`），也有 `DisableOnExit`（`:380`） | 連線保留，暫時退出 in-game：沒有 `NetworkStreamInGame` 的連線只處理 RPC（`Runtime/Connection/NetworkStreamConnectionComponent.cs:82-92`）；拿掉它時重設 ghost collection，註解舉的例子是換場景（`Runtime/Snapshot/GhostSendSystem.cs:813-817`） | replicon：在 server 端的 client 實體插 `Disabled`，暫停複製，例子是「client 正在載入關卡」（`src/lib.rs:566-572`） | `change_scene_to_node` 先記下待換的場景，在幀尾 `_flush_scene_change` 時換（`scene/main/scene_tree.cpp:1738-1760`、`:1691-1715`、`:725-727`）；client 不會自動跟著換，要作者用 RPC 叫它一起換 | **World＝場景**（P3）：換前台 World（`Product::ReplaceWorld`，`engine/orchestration/include/engine/orchestration/Product.hpp:181-185`） |
| 伺服器換關，連線保留 | —（沒有內建網路） | 同上（in-game 標記） | 同上（`Disabled`） | 作者層 | **已有**：伺服器每建一次 World，世代加一（`NetModule.cpp:302` → `NetService.hpp:97-99`）；換 World 後，已連上的連線重建 Peer 實體，帳本從空開始（整份重送）；Client 收到 `ServerWorldReplaced`，換不換自己的 World 由產品決定（`docs/architecture/target/v2/net.zh-Hant.md:261-263`）。測試：`tests/common/net/ReplicationTests.cpp:336-362` |
| Client 換 World，連線不斷 | — | — | — | — | **已有**：新 World 的目標和舊的相同、連線活著時，同一條連線繼續用（`engine/modules/net/src/NetService.cpp:92`） |
| World 之間搬實體 | **沒有**：`EntityCloner::clone_entity` 只在同一個 World 內（`crates/bevy_ecs/src/entity/clone_entities.rs:493,504`）；跨 World 只能序列化（`DynamicWorld::write_to_world_with`，`crates/bevy_world_serialization/src/dynamic_world.rs:92-111`），ID 一律重配 | **有**：`EntityManager.MoveEntitiesFrom`（`Unity.Entities/EntityManager.cs:3941-4114`），有重新映射，代價是 sync point；`CopyEntitiesFrom`（`:3785`） | 沒有 | 沒有 | **沒有**；只有 Resource 的 `CarryOver`（`engine/orchestration/include/engine/orchestration/Setup.hpp:275-279`），而且不能帶 EntityId |
| 換伺服器 | — | `NetworkStreamRequestDisconnect`／`RequestConnect`（`NetworkStreamConnectionComponent.cs:273,284`） | lightyear：`Unlink` → 換 `NetcodeClient` → `Connect`；換線的流程是範例自己寫的（`examples/lobby/src/client.rs:429-513`） | 換 peer 時清掉所有快取（`modules/multiplayer/scene_multiplayer.cpp:169-208`） | 已有：新 Client World 帶新的 `NetConnectTarget`（D-8；#332） |
| 一個程序跑多場 | 一個 App 一個 main World（未發現多 World 的做法） | `ServerWorlds` 是 List（`ClientServerBootstrap.cs:56,582`），官方是否支援多場：**未確認** | lightyear 把「多個 server」列為拓撲錯誤（`crates/connection/connection/src/network_topology.rs:112-116`），多場只用 Room 分可見性（`visibility/room.rs:1-30`） | 可以分子樹 MultiplayerAPI（`scene_tree.cpp:1868-1903`），是否推薦：**未確認** | 不支援（P5）；一場一個 Match 程序（matches 服務起程序，`services/matches/local.go:66-79`） |

**對 GYO 的意義：**

- 三家換關的形狀都是「連線保留，複製暫停或重設，清掉舊地圖，載入新地圖，恢復」。GYO 的 net 世代機制（D-5）就是同一個形狀，只是 GYO 的單位是 World（P3），對應 Godot 的換場景，不是 Bevy 的換狀態。所以「同一個 Match 程序換關」**不用補 Engine**。
- 跨 World 搬實體只有 Unity 有正式 API，Bevy 系沒有。第 4 節建議的上繳時點，讓**安全屋與地圖之間沒有任何實體要搬**；這一題就不出現。
- 換伺服器各家都只給積木，流程寫在範例或作者層。GYO 已經有同樣的積木。

---

## 3. 第 1 題：World 與連線怎麼切

### 3.1 結論

安全屋分兩種，用模式資料選（第 6.2 節）：

| 種類 | 誰在裡面 | 在哪裡跑 | 進地圖 |
|---|---|---|---|
| **私人安全屋** | 只有自己（單人；多人的生存，依 D1） | Client 本機的 `Solo` 槽，Local 端，沒有 net（P4） | 單人：`Solo` 槽換成遊戲 World。多人：`Solo` 槽放下，`Sim` 槽帶房間給的 `NetConnectTarget` 連 Match |
| **共用安全屋** | 全隊（合作） | 房間開始時分配的那個 Match（推薦 A1） | Match 在同一個程序裡 `ReplaceWorld`，換成地圖的 World；連線不斷，Client 跟著換 |

### 3.2 私人安全屋（單人與多人的生存）

- 單人沿用遊戲流程宣告 3.3 的 Local 端（它自己就是權威）。安全屋是 `Solo` 槽的另一種 `build`：模式＝安全屋模式，arena＝安全屋圖。出口觸發 `ScreenRequest`，兩幀之間換 World（`sdl_window` 的 `betweenFrames`，遊戲流程宣告 3.2）。
- 多人的生存：房間開始後，Match 已經分配好了（`rooms.go:385` → matches）。玩家先在本機的私人安全屋準備，走出口時才 GET 一次房間拿新的 connect（token 2 分鐘到期，交接說明第 2 節本來就要求「建遊戲 World 之前先 GET」），再建 `MultiGame`。
- 這就是 Tarkov 型（第 2.1 節第 2 點）：準備的地方和比賽伺服器是分開的 session。
- 代價：玩家在安全屋待多久不一樣，Match 的開始條件要重想（第 11 節 D8）。

### 3.3 共用安全屋（合作）：三個做法

| | 做法 | 好處 | 代價 | 參考 |
|---|---|---|---|---|
| **A1（推薦）** | **同一個 Match 程序換 World**：房間開始時 Match 先玩安全屋（安全屋模式＋安全屋圖）；出發條件成立時，Match 在自己的主迴圈的兩幀之間 `ReplaceWorld("Game")`，`build` 讀新的模式與 arena | Engine 已有世代機制，連線不斷、全隊自然一起走（不必協調全員重連）；Gateway 的外部協議 v1 不變；`matchId`、`Seats`、admission 都在 Product 一層，換 World 時留著（`match_main.cpp:324`、`:335`）；Client 端已經有「Match 換了 arena 就照它重建遊戲 World、沿用同一個 connect」的路（`ClientWorld.cpp:1858-1866`） | 地圖和安全屋在同一個程序：安全屋的那段時間也佔著那個 Match；Match 的主迴圈多一個換 World 的地方（作者層，`match_main.cpp:383-435` 是產品自己的迴圈）；**PvP 的 Match World 換掉之後，各部分是否都正常，還沒有實際跑過**（第 10 節） | DRG、Helldivers（同一個 session 換關）；Unreal `ServerTravel`；Unity「連線保留、退出 in-game」 |
| A2 | **兩個 Match 程序**：房間開始時先分配安全屋 Match；出發時 Gateway 再分配地圖 Match，給每個成員新的 connect，Client 斷開舊的、連新的 | 程序隔離；安全屋 Match 可以很輕 | Gateway 的房間多兩個狀態（安全屋中、出發中）、分配兩次、connect 中途會換：外部協議要升版，Go 的 rooms／matches 要改；全員重連時有人失敗，要另寫規則；兩個 Match 之間不帶任何狀態（第 4 節的上繳時點下，本來就不用帶） | Destiny（社交空間和任務分開）；lightyear 範例的換線 |
| A3 | **同一個 World 兩塊區域**：每張地圖都多一塊安全屋區域，出發＝傳送 | 不換 World、不換連線 | 違反 P6、P9：安全屋要併進每一張地圖；「不受傷」變成區域規則，不是模式規則；使用者正在重新調整整體地圖，每張圖都要帶一塊安全屋 | Fortnite 的出生島（**未確認**） |

**推薦 A1 的理由**：第 2.1 節第 1 點（合作遊戲都是同一個 session 換關），加上第 2.2 節（Engine 已有同形的機制），而且 Gateway 不用改。A2 的好處（程序隔離）目前沒有人點名要，代價卻落在 Gateway 協議與全員重連。

**A1 下 Client 怎麼跟**（遊戲層，不改 Engine）：

1. Match 換 World 之後，Client 收到 `ServerWorldReplaced{generation}`（`Replication.hpp:412`）。遊戲在 `Sim` World 讀它，寫 `ScreenRequest{MultiGame, 同一個 connect}`。新 World 的目標相同、連線活著，所以同一條連線繼續用（`NetService.cpp:92`），新 World 送 resync，Match 整份重送。
2. 新的 `MatchInfo` 到了，地圖或模式不同。現有的 `LeaveOnEnd` 已經會照 Match 的 arena 與模式再建一次（`ClientWorld.cpp:1858-1866`）；照第 1 點先換，就不必等比對失敗再繞一圈。
3. 遊戲畫面蓋上 loading（`GamePage::Loading`）。Match 的新 World 從 `Waiting` 開始，全員就緒才 `Playing`（遊戲流程宣告 3.5，`--expect-users`）。這就是「隊伍一起進」。
4. 限界（`net.zh-Hant.md:273`）：Client 換 World 之前，新世代的訊息仍套用到舊 World，同號的實體會被 `SpawnWithId` 拒絕（有計數）。所以第 1 點要在收到通知的那一幀就換。

**A1 下 Gateway**：外部協議 v1 不變。房間在按開始時變成 `started`（照現在：開始後房間不能加入）。Match 從哪裡知道安全屋：讀房間模式的模式檔（第 6.2 節），matches 不必多帶參數；或者 matches 多帶 `--safehouse`。推薦讀模式檔，Go 一行都不用改。

### 3.4 對遊戲流程框架的改動

| 項目 | 現在（遊戲流程宣告） | 改成 |
|---|---|---|
| 畫面 | `SoloRoom` → `SoloGame`；`Room` → `MultiGame` | 加 `Safehouse`（`Solo` 槽，私人安全屋，單人與多人的生存都用）。共用安全屋不另加畫面：它就是 `MultiGame`，只是 Match 現在玩的是安全屋模式 |
| 單人 | 房間按開始 → `SoloGame` | 房間按開始 → `Safehouse` → 出口 → `SoloGame` |
| 多人（私人） | 房間 started → `MultiGame` | 房間 started → `Safehouse`（不連線）→ 出口 → GET 房間 → `MultiGame` |
| 多人（共用） | 同上 | 房間 started → `MultiGame`（安全屋）→ `ServerWorldReplaced` → `MultiGame`（地圖） |
| 撤退、中止 | 回房間或大廳 | 安全屋裡的「離開」回房間或大廳（安全屋裡什麼都沒交出去，不算死亡）；地圖裡照 #404 |
| 讀檔 | 按開始時 `ReadSave` | 進安全屋時讀一次給畫面顯示；**交出「身上」時再讀一次**（安全屋裡改過存檔） |
| 房間畫面的「商人／準備中」面板 | `pvp_room.json` 的 `merchant` 面板 | 拿掉（商人在安全屋）；任務面板照舊留位置 |

### 3.5 和 R1b 換前台 World 的關係

都在現有機制裡：`Solo`、`Sim` 槽照描述重新登記（O-8），只換 `build`。安全屋需要的單位（`entity_ids`、`world_time`、`transform`、`physics_3d`、`authority`、`rollback`）和現在的 `Solo`、`Sim` 槽相同，描述不用改。

---

## 4. 第 2 題：「身上」什麼時候上繳

### 4.1 三個時點

| | 時點 | 安全屋裡的物品 | 倉庫、商人 | 斷線保留座位 | I4 Q2 交出閘門 |
|---|---|---|---|---|---|
| **A（推薦）** | **離開安全屋＝進地圖的 World 時上繳**（#404 現在的時點：內容比對通過之後） | 不生成。「身上」還在存檔裡，安全屋裡手上沒東西 | 都改 Client 存檔；Match 不參與，單機、聯機同一份程式 | 從地圖 World 才開始；安全屋裡斷線不丟任何東西 | 不變：窗口從地圖 World 的上繳開始 |
| B | 進安全屋時上繳 | Match 生成，安全屋裡拿得到、看得到 | 倉庫要嘛上傳給 Match（倉庫一份在存檔、一份在場上，複製的風險擴大），要嘛做成跨權威的搬動（Client 說「我從倉庫拿了 X」，Match 照收：等於第二條上繳的路）；商人要 Match 權威（商人資料進 Match、進 `rulesDigest`） | 從安全屋就開始：在安全屋斷線、當機也等於死亡，和「安全」相反 | 窗口提前到安全屋；換 World 時物品要從安全屋 World 搬到地圖 World（第 2.2 節：Engine 沒有搬實體；只能做成遊戲的清單搬運） |
| C | 進安全屋時上繳，但在安全屋離開時全部退回 | 同 B | 同 B | 安全屋段多一種「退回」結算 | 同 B，再加一條退回的路 |

**推薦 A。**

- **安全**：安全屋裡什麼都還沒交出去。斷線、當機、離開都不會丟東西，和 P1 的「不會受傷」一致。
- **#404 不用改機制**：上繳、收據、`entry`、`ResumeMatch`、結算回傳照原樣，只是發生在地圖 World。#404 可以照原計畫先合併（第 8 節）。
- **倉庫與商人不經 Match**：P7 的「Match 不留玩家資料」不受影響；單機、聯機同一套程式。
- **沒有 World 之間搬實體的問題**：只有存檔一個來源，進地圖時照清單生成（I1 的 `PlanCarried`）。

**A 的代價**：

- 安全屋裡看不到自己或隊友帶了什麼（D6）。想讓人看到外觀，可以另做「只給看、沒有權威」的顯示（D6 的 B）。
- 安全屋裡不能試槍。Tarkov 的靶場那一類要等 B 或之後的設計；P1 沒有提到這個需求。

### 4.2 細節（A 之下）

- **共用安全屋的 Match**：安全屋模式的 World 不等上繳就入座，沒有清單＝空手。這是 #404 `waitForHandIn = false` 的那條路，但要從「程序的選項」改成「這個 World 的模式說」（第 6.2 節的 `entry.carried`）。換到地圖 World 時照 `true`。
- **Client 的進場清單**：#404 第 6.3 節 Client 第 1 點，`EntryCarried` 只從上一個 `MultiGame` 帶過來（同一個 Match 換模式或地圖重建）。安全屋 World 沒有上繳，所以沒有 `EntryCarried`；到地圖 World 時 `ReadSave`、取新的 `request`。這正是要的結果：讀到的是安全屋裡改過的存檔。
- **`entry`**：在地圖 World 上繳前寫（#404 第 17.3 節）。安全屋段沒有 `entry`，所以 Client 在安全屋當掉、重開時，不會走 `ResumeMatch`（第 10 節列為待定）。
- **`matchId`**：A1 是同一個程序，換 World 時 `matchId` 不變（它在 `MatchInfo`，由 `match_main` 給）；#404 的「上繳前比對 `matchId`」照常成立。
- **斷線保留座位**：地圖 World 照 #406。安全屋 World 的 `seat` 表填 `hold_seconds = 0`（不保留）或照常保留，都不影響存檔；推薦照常保留，讓隊友短斷線回來還在安全屋。
- **單機**：讀檔時點從「房間按開始」移到「離開安全屋」（#404 第 6.2 節第 1 點，`SoloScreen.cpp:48` 一帶）。

---

## 5. 第 3、4 題：安全屋裡的東西與「無法受傷」

### 5.1 倉庫：容器還是介面

| | 做法 | 對 I4 |
|---|---|---|
| **A（推薦）** | **介面**：場景裡放一個倉庫箱（scene 物件），按 E 打開倉庫頁（Frame 的頁面，`state_machine`）。頁面直接編輯 Client 存檔的「身上」與「倉庫」 | S4′ 不多一種 holder；S7′ 的倉庫照 I4 現在的寫法（一件可帶 `contents`，格子等 I5）；Q2 不變 |
| B | **World 裡的容器**：倉庫是一個 holder，進安全屋時把整個倉庫上傳給 Match | S4′ 多一種「倉庫」holder；S7′ 的倉庫要改成帶格名的樹；倉庫進 wire；要配上第 4 節的 B（倉庫一份在存檔、一份在場上） |

推薦 A，跟著第 4 節的 A 走：倉庫和「身上」都還在存檔裡，用 World 的容器去編輯存檔，等於多一條「存檔 ↔ World」的路。成熟遊戲的倉庫也幾乎都是 UI（第 2.1 節第 4 點）。

- 「身上 ↔ 倉庫」搬東西就是 #404 第 6.9 節留給之後的「整備畫面」，入口改成安全屋裡的倉庫箱。
- 拖放的畫法可以和 I4-ui 的背包畫面共用元件；資料的來源不同（存檔，不是 World 的 `ItemIn`）。

### 5.2 商人：World 裡的 NPC

- 商人是安全屋 scene 裡的物件（新的玩法組 `merchants`；`data`＝商人 id、位置、朝向）。玩家看著它按 E，和 I2 的門、撿起同一套 `Interactable`。
- **打開商店頁不是權威的狀態變化**，所以不經 Match。Client 本來就在 `Sim`／`Solo` World 算「現在看著哪個可互動物件」（`FocusInteraction`，`InteractionView.cpp:50`，用的是和 Match 同一個 `FindInteraction`）。焦點是商人時按 E，Frame 送頁面請求「打開商店」。這是 #411 C1 的同一個請求，只是入口從房間面板換成 E。
  - 私人安全屋（Local 端）裡，權威的 `JudgeInteractions`（`Interaction.cpp:54-62`）本來就在本機。商人不需要權威判定，兩種安全屋都走 Client 的焦點，同一份程式。
- **交易**：照 #411 B1，給的東西進存檔的「身上」，放不下的進倉庫。聯機的交易**不必經 Match 權威**：第 4 節 A 之下，交易改的是 Client 存檔（P7、P12）。只有選第 4 節 B 時，才需要 Match 權威的交易。
- **對話與商店分開**（P10）：商人 NPC 的對話（之後的 Ink）最多發「打開商店」，和 E 的入口是同一個請求。商品是商人的資料檔（#411 的 `merchants/…/merchant.json`），和 scene 分開：scene 只說「這裡站著商人 X」。

### 5.3 「無法受傷」：模式還是地圖＋規則

| | 做法 | 判定 |
|---|---|---|
| **A（推薦）** | **安全屋是一個模式**（`modes/safehouse.json`），配一張安全屋 arena；「不受傷」是這個模式選的規則表的值 | 照 P9：規則不綁地圖；模式配置本來就是「用資料決定這一場掛哪些系統、用哪張規則表」。安全屋要開的玩法組（`interaction`、`merchants`、`stash`、`deploy`）和要關的（`pickups`、`targets`）也是模式的 `sets` |
| B | 安全屋是一張地圖，arena 帶「不受傷」的旗標 | 違反 P9（`-arena-rules-split-approved` 已把規則搬出 arena） |
| C | scene 的區域規則（某區域內不受傷） | 是 A3 的那一種；P1 是整個安全屋都不受傷，不需要區域 |

**「不受傷」放在哪一張表**（S1 定欄位；這裡只寫方向）：

- 傷害的來源有三種：落下（`damage` 表的 `fall_damage`）、武器（`weapons/…` 的數值，在 `JudgeShots` 判）、拳頭。最直接的寫法是 `damage` 表多一個欄位，例如 `players_take_damage: false`，判定扣血的地方讀它。安全屋模式選 `rules/damage_none.json`，其他模式照舊。
- 核心 PvP 選的表的值不變，它的權威 digest 逐位元 A/B 不受影響。新欄位進 `rulesDigest`，所以兩端一致。
- 第 4 節 A 之下，安全屋裡沒有武器（物品沒生成），實際上只剩落下與拳頭。但規則照樣寫成「不受傷」，不寫成「沒有武器」：之後安全屋若要有靶場（D6 的 C），規則不必重寫。

---

## 6. 第 5 題：地圖流程要的資料（只寫需求，不設計具體地圖）

### 6.1 安全屋地圖

| 資料 | 放哪（現有格式） | 說明 |
|---|---|---|
| 地圖本體、範圍、`floor`、`kill_height` | arena 檔 v5（`maps/<id>.json`）、地圖資產 | 照現有格式；整體地圖由使用者重新調整 |
| 出生點 | arena 的 `spawns` | 私人安全屋一個就夠；共用安全屋要和容量一樣多（例 4 個），而且彼此靠近（合作「都在一起」） |
| 商人 | scene 的新組 `merchants`（`objects[].data`：商人 id，對到 `merchants/merchants.json`） | 模式開了 `merchants` 才放（scene 格式第 5 節） |
| 倉庫箱 | scene 的新組 `stash`（`data`：可以是空物件；位置、外觀） | 同上 |
| 出口 | scene 的新組 `deploy`（`data`：一個區域，例 box 的中心與半徑） | 私人：玩家進去就出發。共用：出發條件看 D7 |
| 其他（靶場、裝飾） | 照現有的組（`targets`、`doors`） | 選填 |
| scene 物件的 id | scene 格式第 3 節的手寫分配約定 | 新組的起點由 S1 定（例：商人 301 起、倉庫 401 起、出口 501 起） |

### 6.2 模式資料

**安全屋模式**（例 `modes/safehouse.json`）：

```json
{
  "version": 1, "id": "safehouse", "name": "セーフハウス",
  "rules": { "movement": "…", "damage": "rules/damage_none.json", "death": "…", "result": "…", "seat": "…" },
  "sets": { "interaction": {}, "merchants": {}, "stash": {}, "deploy": {} },
  "arenas": ["safehouse_private", "safehouse_team"],
  "kind": "safehouse"
}
```

- `kind`（或改成另一份安裝清單）：讓大廳與單人房的模式清單**不列**安全屋模式；它只能被別的模式引用。S1 決定用欄位還是用另一份清單；推薦另一份清單 `modes/safehouses.json`，照 `modes.json` 的形，大廳讀模式清單的程式就不用改。
- **進場收不收「身上」**：安全屋 World 不收，地圖 World 收（第 4.2 節）。推薦做成模式規則表的一種（例 `entry` 表 `{version, carried: false}`），兩端照它，進 `rulesDigest`。這取代 #404 的程序選項 `waitForHandIn`。

**可玩的模式**（`core_pvp`、`sandbox`，以及之後的合作模式）加一個選填欄：

```json
"safehouse": { "mode": "safehouse", "arena": "safehouse_team", "shared": true }
```

- 沒有這一欄＝不經安全屋，直接進地圖（現在的行為）。所以使用者調整訓練場時，可以自己決定 `sandbox` 要不要經安全屋。
- `shared`：`true`＝共用安全屋（Match），`false`＝私人安全屋（本機）。D1 的兩種讀法只差這個值。
- 這一欄是**流程資料**，不是這一場的規則：推薦**不進** `rulesDigest`。理由：安全屋 World 和地圖 World 各有自己的 `MatchInfo` 比對；這一欄只決定「下一個 World 是什麼」。S1 定案時再確認。

### 6.3 選擇的地圖

不用新資料：房間照舊選模式與地圖（`SceneChange::map`、`mode`）。地圖要不要帶「從安全屋出來，出生在哪」：合作「在一起」、生存「隨機」本來就是模式規則（P13），使用者重新調整地圖時一起定，不在本份。

---

## 7. 建議的分批

### 7.1 樹狀總覽

```text
準備階段：安全屋（研究：本份）
├─ S0 safehouse-spike    high｜試做：PvP 的 Match 在同一程序換 Game World、連線保留、Client 跟著換（測試，不出貨）
├─ S1 safehouse-solo     high｜私人安全屋：安全屋模式與安裝清單、不受傷規則、entry 規則、scene 組（merchants／stash／deploy 的骨架）、Safehouse 畫面、出口 → SoloGame／MultiGame、讀檔時點
├─ S2 safehouse-shared   high｜共用安全屋：Match 主迴圈換 World、出發條件、Client 跟隨 ServerWorldReplaced、loading 與全員就緒
├─ S3 merchant（#411 重寫）high｜商人 NPC：E → 商店頁、寫存檔（B1、C1、D1 照舊）
└─ S4 stash-ui           high｜倉庫頁（整備畫面）：E → 倉庫頁、身上 ↔ 倉庫搬動、寫存檔
```

```text
先後
  #404 合併 ─┬─ S0 ─┬─ S1 ─┬─ S3
             │      │      └─ S4
             │      └─ S2（需要 S1 的安全屋模式；可以和 S3、S4 並行）
             └─（S0 只用到 #404 之前就有的 net；也可以先於 #404 開工，見表）
```

### 7.2 各批

粗估是寫本份時的參考，不是承諾；各批的宣告重估。文件（遊戲流程宣告、Gateway 交接說明、scene 格式、模式配置宣告）併進動到它的那一批，不另開 PR。

| 批 | 範圍 | 不碰 | 依賴 | 上段／下段（根據） | 模型／檔位（實作、審查、檢證；純粹 Code Review） | 粗估 |
|---|---|---|---|---|---|---|
| **S0** `v8-product-safehouse-spike` | 測試：Match 的 World 換一次（安全屋 arena → 地圖 arena），檢查 Peer 重建、`Seats` 的計數、admission、`MatchInfo` 換新、`matchId` 不變、Client 用同一條連線換 World、世代通知與 `SpawnWithId` 的拒絕計數 | 出貨的流程與資料 | 無（只用 gyo2 現有的 net 與 PvP World） | **上段**：協議（世代）、Architecture 的判斷（A1 成立與否） | Opus／high；Opus／high；Opus／high；Fable／high | 6～10 h |
| **S1** `-safehouse-solo` | 第 3.2、3.4、5.3、6 節：安全屋模式、`modes/safehouses.json`、`damage` 的不受傷欄、`entry` 規則（取代 `waitForHandIn`）、scene 新組的讀檔與放置（`merchants`、`stash`、`deploy` 的骨架，互動先只做出口）、`Safehouse` 畫面、單人與多人私人的出口、讀檔時點；出貨一張最小的安全屋 arena（給使用者替換） | 共用安全屋；商店與倉庫的頁面 | #404 合併（`entry`、讀檔時點）；S0 的結論（若 S0 推翻 A1，S1 的 `entry` 規則照新結論） | **上段**：資料格式（模式、scene 組、規則表）、存檔流程的時點 | 同上 | 12～16 h |
| **S2** `-safehouse-shared` | 第 3.3 節 A1：Match 主迴圈換 World（`match_main` 讀模式的 `safehouse`）、出發條件（D7）、Client 跟隨 `ServerWorldReplaced`、loading 與 `Waiting`、安全屋段的斷線 | 商店與倉庫的頁面；Gateway | S1 | **上段**：網路流程、權威（出發條件） | 同上 | 14～20 h |
| **S3** `v8-arch-gyo2-merchant`（#411 重寫） | 第 5.2 節：`merchants` 組的互動、E → 商店頁；#411 的資料檔、B1、C1、D1 照原樣 | Match、net | S1（安全屋 scene 與 Local 端的焦點） | **上段**：新資料格式、改 Client 存檔（照 #411 原本的判斷） | 同上 | 10～13 h（#411 原估 11～14 h，扣掉房間面板、加上 scene 組） |
| **S4** `-stash-ui` | 第 5.1 節 A：倉庫頁、身上 ↔ 倉庫的搬動規則（放得下嗎：照 I1 的格與 I2 的 `PlanPickup`）、寫存檔 | World 的 `ItemIn` | S1；I4-data 先合的話照樹形寫 | **上段**：改 Client 存檔（存檔格式的用法） | 同上 | 10～14 h |

- 模型照 `agents/navigator.md`：上段不用小模型；實作與審查用 Opus；純粹 Code Review 用 Fable／high。檔位 high（gearbox 的主力）。S2 的出發條件若碰到決定性的局部，開卡時再判斷要不要升 xhigh（使用者 2026-11-19：xhigh 只在需要調查時用），升的話先問。
- **S2 什麼時候做**是 D9：目前唯一的多人模式是 `core_pvp`（PvP），合作模式還沒有模式檔。
- **空窗期**（P2）：核心 PvP 的第一把槍要等 S1＋S3 合併。比 #411 原本的 A1（房間面板）晚一批，使用者已決定不補。

---

## 8. 對其他卡的影響

| 卡 | 要改什麼（照本份的推薦：D2 A1、D3 A、D4 A、D5 A） | 選了別的選項時 | 時機 |
|---|---|---|---|
| **#404 存檔批**（`claude/gyo2-save-loadout`） | **合併前不用改**。之後由 S1、S2 改：(1) 程序選項 `waitForHandIn` 換成模式的 `entry` 規則（安全屋 World 不收，地圖 World 收）；(2) 單機讀檔從「房間按開始」移到「離開安全屋」（#404 第 6.2 節第 1 點）；(3) #404 第 6.9 節留給之後的「整備畫面」由 S4 接手；(4) #404 第 6.3 節 Client 第 1 點的 `EntryCarried` 規則不變（安全屋沒有上繳，到地圖時重讀存檔） | D3 B：上繳移到進安全屋；安全屋段也算死亡（`entry`、保留座位從安全屋開始）；換 World 時物品要從安全屋 World 搬到地圖 World（遊戲層的清單搬運），#404 的第 6.3～6.5、17 節要重寫一大段 | S1、S2 開卡時 |
| **#411 商人批**（`claude/gyo2-merchant-af7974`，暫停） | 宣告重寫成 S3：A（放哪）從 A1 房間畫面改成「安全屋裡的 NPC，E 打開商店頁」；B1、C1、D1、資料檔、digest 的判斷（不進 `rulesDigest`、不進任何 World）**照原樣**；#411 第 8.2 節統合 S9 的 diff 只改「入口在哪」；拿掉 `pvp_room.json` 的商人面板；#411 第 9 節的停止條件與檔案表照 S1 的 scene 組重寫；依賴從「#404 合併」改成「S1 合併」 | D3 B：商人變成 Match 權威（資料進 Match、進 `rulesDigest`，交易是 Client 訊息 → Match 生成物品），#411 的「Engine、Match、net 都不碰」不成立 | S1 動工後 |
| **#413 背包 I4**（`claude/gyo2-inventory-i4-545dab`） | S4′ **不**多「倉庫」holder；S7′ 的倉庫照 I4 現在的寫法（一件可帶 `contents`，格子等 I5）；**S9′** 改寫成「商人（安全屋的商店頁）只把東西放進存檔的最外層或倉庫，保留已有件的 `contents`」，意思和現在一樣，只改出處；**Q2 不變**（窗口從地圖 World 的上繳開始，安全屋裡沒有東西在 Match）；第 3.3 節關聯表加 S4（倉庫頁）：I4-data 先合，S4 就照樹形寫；I4-ui 的拖放元件可以和 S4 共用 | D4 B：S4′ 多一種 holder「倉庫」，S7′ 的倉庫改成帶格名的樹，倉庫進 wire，Q2 的窗口提前到安全屋；I4-data 的範圍變大 | I4 統合核准前，把 S9′ 的出處與關聯表的 S4 一列補進去 |
| **遊戲流程框架**（`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md`） | 第 3.4 節的表：加 `Safehouse` 畫面；3.3 單人的流程；3.4 多人的流程（私人：出口才 GET 房間；共用：`MultiGame` 跟隨換 World）；3.5 的開始條件（D8）；3.7 的跳轉表加兩列；拿掉房間的商人面板 | D2 A2：3.4 的多人流程要處理「遊戲中 connect 換掉」 | S1（私人）、S2（共用）各改自己的那一段 |
| **Gateway**（`gateway-client-handoff.zh-Hant.md`、外部協議 v1） | **A1 之下不改協議**。交接說明第 1 節的流程圖補「started 之後先進安全屋」；第 2 節 connect 的說明補「私人安全屋：出口時才 GET 房間拿 connect」（本來就要求建遊戲 World 之前先 GET）。matches 不必多帶參數（Match 讀模式檔的 `safehouse`） | D2 A2：房間多兩個狀態、分配兩次、connect 中途換、外部協議升版、Go 的 rooms／matches 都要改 | S2 |
| **#406 斷線保留座位**（已併進 #404） | 安全屋 World 的 `seat` 表填什麼（第 4.2 節：推薦照常保留）；安全屋段當掉重開回不來（沒有 `entry`）的處理，列為待定（第 10 節） | D3 B：保留座位從安全屋開始，安全屋段當掉也要能接回 | S2 |
| **模式配置**（`mode-config-declaration.zh-Hant.md`） | 第 3.2 節的欄位表加 `safehouse`（流程資料，推薦不進 `rulesDigest`）；安全屋模式的安裝清單；`damage` 表的不受傷欄；`entry` 規則的種類 | — | S1 |
| **scene 格式**（`scene-format.zh-Hant.md`） | 第 3 節的手寫 id 分配加三個組的起點；各組的 `data` 寫在那一組的說明 | — | S1 |

---

## 9. 層次歸屬（第 6 題）

每一項先寫前提：這件事 Engine 要解決（只有 Engine 做得到），還是作者能處理。

| 項目 | 前提 | 證據 | 結論 |
|---|---|---|---|
| 伺服器換 World、連線保留 | Engine：連線與世代在 net 裡，作者碰不到 | `NetModule.cpp:302`、`NetService.hpp:97-99`、`net.zh-Hant.md:261-263`、`ReplicationTests.cpp:336-362` | **已有**，不補 |
| Client 換 World、同一條連線 | Engine | `NetService.cpp:92` | **已有** |
| Client 換場景的時機（兩幀之間） | Engine（runner） | `sdl_window` 的 `betweenFrames`（遊戲流程宣告 3.2） | **已有** |
| Match 在兩幀之間換 World | 作者：Match 的主迴圈是產品自己寫的 | `match_main.cpp:383-435`（`RunFrame` 的迴圈）；`Product::ReplaceWorld`（`Product.hpp:181-185`） | 作者層，不補 Engine |
| 換 World 時帶東西過去 | Engine 有 `CarryOver`（Resource，不能帶 EntityId） | `Setup.hpp:275-279` | 推薦的做法不用帶。要帶的話是遊戲的清單（`CarriedItem`），不是實體 |
| World 之間搬實體 | Engine 才做得到（Kernel 的實體與 ID） | Bevy 沒有（`clone_entities.rs:493,504` 只在同一個 World 內）；Unity 有（`EntityManager.cs:3941-4114`）；GYO Kernel 沒有對應的 API | **缺口存在，但推薦的做法用不到**（D3 A）。選 D3 B 時也推薦做成遊戲的清單搬運，不補 Kernel：照 Bevy，而且清單本來就是 #404 的 wire 形狀 |
| 一個程序同時跑多個 net World | Engine（D-3） | `NetService.hpp:103-104` | 不需要：A1 是先後換 |
| 出發條件、全員就緒 | 作者 | `Waiting`／`Playing` 是遊戲的規則（遊戲流程宣告 3.5、7） | 遊戲規則 |
| 不受傷 | 作者 | 模式配置宣告 0.2：Engine 不新增機制 | 遊戲規則（模式資料） |
| 倉庫頁、商店頁 | 作者 | `state_machine` 的頁面（遊戲流程宣告 3.7）、UI Module | 遊戲 |
| 商人 NPC、E 互動 | 作者 | I2 的 `Interactable`、`FindInteraction`（`Interaction.cpp:31`） | 遊戲 |
| 安全屋的模式與資料 | 作者 | 模式配置、scene 格式 | 遊戲的資料契約 |
| 房間與 Match 的分配 | 作者（產品的服務） | `rooms.go:385`、`local.go:66-79` | A1 不改 |

**結論：推薦的做法不用改 Engine。** 只有一個已知的 Engine 缺口（World 之間搬實體），而推薦的上繳時點讓它不出現。

---

## 10. 未確認清單

### 10.1 GYO 這邊還沒實際跑過的

1. **PvP 的 Match World 換掉之後各部分是否正常**：net 的測試用的是通用的測試遊戲（`ReplicationTests.cpp:336-362`），PvP 的 `MatchWorld`（`Seats` 的計數、admission、`MatchInfo` 換新、地圖在生成階段讀完再開始）沒換過。S0 就是做這個。
2. **換 World 那幾幀，Client 的舊 World 收到新世代的訊息**（`net.zh-Hant.md:273`）：PvP 的 Client 在收到 `ServerWorldReplaced` 的那一幀換掉，是否就沒有可見的錯誤，S0 量。
3. **Client 換 World 時實體 ID 的範圍**（握手給的 `idRange`，`Handshake.cpp:153`）：連線沒換，範圍沿用；和 scene 的固定 ID（`3 100 000`＋id）在新 World 裡是否有衝突，S0 確認。
4. **安全屋段的當機重開**：A 之下安全屋段沒有 `entry`，重開的 Client 回到主選單，不知道房間 id（開始後的房間不在列表）。合作的隊友會先出發。要不要讓存檔記下「在某個房間裡、還沒上繳」以便回去，S2 開卡時定（不影響物品：安全屋裡什麼都沒交出去）。
5. **多人的私人安全屋與 Match 的開始條件**：現在的開始期限從第一個連上的人算起，預設 60 秒（`PvpWorld.cpp:1589` 一帶）。玩家在安全屋待的時間不一樣，D8 定規則。
6. `safehouse` 欄要不要進 `rulesDigest`：第 6.2 節推薦不進，S1 定案時再確認。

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

| # | 問題 | 選項 | 推薦 | 機制、取捨與證據 |
|---|---|---|---|---|
| **D1** | 「生存只有自己」的意思；出貨模式的 `safehouse` 填什麼 | **A** 生存＝模式：單人與多人的生存都是私人安全屋，合作是共用安全屋。`core_pvp`（PvP，算生存）→ 私人<br>**B** 生存＝單人：只有單人是私人，多人的房間（不論模式）都是共用<br>（兩種都是第 6.2 節 `shared` 的值，機制相同） | **A** | 多人「生存隨機出生、合作在一起」（P13）和「生存只有自己、協作都在一起」是同一個對照；單人房一直被當成生存（遊戲流程宣告修訂 6）。取捨：A 下多人 PvP 不需要 S2，S2 只在有合作模式時才需要（D9）；B 下 `core_pvp` 的多人一開始就要共用安全屋（S2 提前） |
| **D2** | 共用安全屋 → 地圖：同一個 Match 換 World，還是另開 Match | **A1** 同一程序換 World／**A2** 兩個 Match 程序／**A3** 同一個 World 兩塊區域 | **A1** | 第 3.3 節。A1：Engine 已有世代機制（`NetModule.cpp:302`、`net.zh-Hant.md:261-263`），Gateway 協議不變，合作遊戲同形（DRG、Unreal `ServerTravel`）；要 S0 先證明 PvP 的 Match World 換得動。A2：Gateway 的狀態、協議與全員重連都要改。A3：違反 P6、P9 |
| **D3** | 「身上」什麼時候上繳 | **A** 離開安全屋（進地圖的 World）時／**B** 進安全屋時／**C** 進安全屋時上繳、離開安全屋時退回 | **A** | 第 4 節。A：安全屋裡什麼都沒交出去，所以真的安全；#404 不用改機制；倉庫與商人不經 Match；不用在 World 之間搬實體。代價：安全屋裡看不到裝備、不能試槍（D6）。B、C：安全屋段斷線就丟東西、倉庫要上傳或跨權威、商人要 Match 權威、要搬實體 |
| **D4** | 倉庫是容器還是介面 | **A** 介面（場景的倉庫箱 → 倉庫頁，編輯存檔）／**B** World 的容器（holder「倉庫」） | **A** | 第 5.1 節。跟著 D3 A；成熟遊戲幾乎都是 UI；I4 的 S4′、S7′、Q2 不用改。B 要配 D3 B，I4-data 變大 |
| **D5** | 聯機的交易要不要經 Match 權威 | **A** 不經：商店頁改 Client 存檔（#411 的判斷照舊）／**B** 經 Match：交易是 Client 訊息，Match 生成物品 | **A**（D3 選 A 時；選 B 就只能 B） | 第 5.2 節。P7、P12：存檔在 Client，作弊風險原型階段接受 |
| **D6** | 安全屋裡看不看得到裝備 | **A** 第一版不顯示（手上空的，裝備在倉庫頁與商店頁看）／**B** 只給看的外觀（Client 把存檔的「身上」送去顯示，沒有權威、不生成物品）／**C** 真的生成物品（要 D3 B） | **A** | A 最小；B 是之後可以加的顯示功能，不動權威與存檔流程；C 牽動 D3 |
| **D7** | 共用安全屋的出發條件 | **A** 全員進出口區後倒數（例 5 秒；DRG 的投放艙）／**B** 房主在出口按出發／**C** 每個人各自按就緒，全員就緒才出發 | **A** | 第 2.1 節第 6 點：出發要全員同意、出發後鎖住。A 不需要另一個畫面；倒數秒數放模式資料。B 和 DRG 的「host 15 秒強制」相近，會有人被拖走 |
| **D8** | 多人的私人安全屋：Match 什麼時候開始 | **A** 照現在的 `Waiting`：全員上繳並就緒、或期限到就開始；期限移到模式資料、拉長；晚到的成員照 #404 上繳入座（中途加入）<br>**B** 不等：每個人上繳後就入座開打（生存隨機出生、撤離立刻結算）<br>**C** 限時：安全屋裡最多待 N 秒，時間到自動出發 | **A** | A 保留「開始前不送位置」的公平性（`-loading-screen-and-relevance`）；B 讓先進場的人先跑位；C 可以和 A 一起用 |
| **D9** | S2（共用安全屋）什麼時候做 | **A** 有合作模式那一批再做（S0 先證明 A1 可行）／**B** 現在就做 | **A**（D1 選 A 時） | D1 A 之下，現在唯一的多人模式 `core_pvp` 用私人安全屋，S2 沒有出貨的模式會用到。照 `gyo2-mechanism-not-conservative` 提醒：延後的是功能，不是機制；換 World 的機制由 S0 先證明 |
| **D10** | S1 出貨的安全屋 arena 誰做 | **A** S1 做一張最小的灰盒圖，之後由使用者替換／**B** 等使用者的地圖 | **A** | P2：使用者會重新調整整體地圖。A 讓 S1、S3、S4 不必等地圖；替換只改資料，不改程式 |

### 11.1 本卡自己判的（使用者可以推翻）

- 安全屋的種類（私人／共用）做成可玩模式的資料欄，不寫死成「單人＝私人、多人＝共用」：AGENTS §1 第 10 條（預設值方便、不綁作者）；D1 的兩種讀法共用一套機制。
- 安全屋模式另放一份安裝清單 `modes/safehouses.json`：大廳與單人房讀模式清單的程式不用改，也不會把安全屋列成可選的模式。
- 「收不收『身上』」從 #404 的程序選項（`waitForHandIn`）移到模式規則：同一個程序會先後玩安全屋與地圖兩個 World（A1）。
- 打開商店頁、倉庫頁走 Client 的焦點（`FocusInteraction`），不走 Match 的 `JudgeInteractions`：打開頁面不是權威的狀態變化。
- 文件併進動到它的那一批（`fewer-prs`），不另開文件批。

---

## 12. 結論（一段話）

安全屋分成私人與共用兩種，由模式資料選。私人安全屋在 Client 本機的 `Solo` 槽，和單人一樣不連伺服器（Tarkov 型）。共用安全屋在房間開始時分配的 Match 上，出發時同一個程序換 World：GYO 的 net 已經有「伺服器換 World、連線保留、整份重送」的世代機制，對應 Unreal 的 `ServerTravel` 和 Unity 的「連線保留、退出 in-game」，所以 Engine 與 Gateway 協議都不用改。「身上」在**離開安全屋、進地圖的 World 時**上繳：安全屋裡什麼都沒交出去，所以真的安全；倉庫與商人都是編輯 Client 存檔的畫面，入口是場景物件與 NPC（按 E）；#404 不用改機制，I4 的 Q2 也不變。「不受傷」是安全屋模式選的規則表的值。建議拆成 S0（試做換 World）→ S1（私人安全屋）→ S3 商人（#411 重寫）／S4 倉庫頁，S2（共用安全屋）等合作模式時再做。要使用者決定的是第 11 節的 D1～D10。
