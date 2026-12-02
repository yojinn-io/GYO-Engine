# 準備階段與安全屋：研究（`v8-research-safehouse`）

2026-12-02 新建。Owner：研究卡（GYO2 重建主會話開出；HANDOFF `v8-arch-gyo2-prep-safehouse`、`-safehouse-research-card`）。作者 Opus 5.5／high。**只研究、不實作**；之後怎麼排實作批由使用者決定。

**修訂 4**（2026-12-02）：先撤離的人怎麼處理依模式（HANDOFF `v8-arch-gyo2-early-extract-by-mode`）：合作等著，生存撤離就算這個玩家結束、回自己的 Client，撤離時就寫檔。D11、D12 定案；「一個 Match 同時開兩個 World」比過、沒選；新增 D18、D19。**修訂 3**（2026-12-02）：照使用者對「地圖流程」的說明改寫（HANDOFF `v8-arch-gyo2-map-chain-is-mission`）。地圖流程照 L4D 的 mission：一條短、不常改、照順序的鏈＝一個「完整地圖」，房間選的就是它；核心規則是「安全屋 → 地圖 → 安全屋」。修訂 2 的「通用流程圖（節點＋轉場）」撤回，第 6.4 節重寫。**修訂 2**：生存與合作都在同一個安全屋（`-game-flow-spec-shared-and-composable`）。**修訂 1**：照遊戲流程規格改寫（`-game-flow-spec-1202`）。改了什麼列在文末「修訂紀錄」。本文標「**規格已定**」的，表示那一點已經由使用者決定，不再是本份的建議。

查證等級分三種。**源碼**：本機 `~/Code/GitHome`，附檔名與行號，路徑從各 repo 的根算起。**GYO 源碼**：本 worktree，`gyo2` `afa54a2ea`（修訂 1～3 時 merge 到 `ef0166927`，只多了文件）；三張未合併的卡讀的是各自分支的 head：#404 `5cf6a114e`、#411 `47d599ca1`、#413 `04df9d402`。**未確認**：憑記憶，或只找到二手資料。

源碼偵察由兩個子代理做（Opus／high）：一個讀參考引擎，一個讀公開資料。修訂 2、3 的 Bevy State、Godot 換場景由本卡直接讀。主要行號由本卡抽查過（Unity `GhostSendSystem.cs:813-817`、replicon `lib.rs:566-572`、GYO 的全部行號）。

---

## 0. 用遊戲的例子開頭

房間的「地圖」清單裡，每一項是一個**遠征**（`expedition`，第 6.4 節）：一條照順序的地圖鏈。規格的兩條路徑就是兩個遠征（規格已定，`-map-chain-is-mission`）。

**訓練圖**（只有一張地圖的遠征，不經安全屋）：小林在房間選「訓練圖」，按開始，直接進地圖。地上有槍和子彈，有靶子，死了無限重生。打完撤離或退出，回房間。存檔不處理（怎麼讀「不處理」見第 11 節 D13）。

**Kiriyu 撤離**（遠征：安全屋 → Kiriyu 撤離圖 → 安全屋）：

1. 小林、小王、小陳在房間選「Kiriyu 撤離」與模式（生存或合作），按準備，房主按開始。三個人**連上同一個 Match**，出現在同一間安全屋，看得到彼此走動（規格已定：生存與合作都在同一個安全屋）。
2. 牆邊站著商人。小林按 E 打開商店頁，領了一把射釘槍和 120 發，交易直接寫進他的存檔。角落有倉庫箱，按 E 打開倉庫頁，把一盒子彈從倉庫拖到口袋，同樣寫存檔。牆上有任務白板（不在本份範圍）。這裡跳下二樓也不扣血：規則是「不受傷」。
3. 三個人都去開了地圖進入點的門（規格已定：「所有人都去開門了，才會一起進入正式地圖」）。門和「全員開門」這個條件是**安全屋地圖裡**的東西；遠征只說「下一張是 Kiriyu 撤離圖」。Match **在同一個程序裡把 World 換成下一張**，連線不斷。三個 Client 跟著換自己的遊戲 World，蓋上 loading，比對地圖之後**上繳「身上」**＝規格的「刪檔」：收據到了，Client 清掉存檔的「身上」（#404 的流程）。全員就緒才開始。選生存的話，可以互相傷害；選合作就不行。這是兩種模式唯一的差別（規格已定）。
4. 小林先走到撤離點（**地圖裡**的物件）。Match 在那一刻把他身上的東西整理成清單送回（#404 的 `CarriedOut`），Client 寫進存檔（使用者已定：撤離時就寫）。接下來看模式（使用者已定，`-early-extract-by-mode`）：
   - **合作**：小林進入等候畫面，看著還在地圖裡的隊友。
   - **生存**：撤離就算小林這一局結束。他離開 Match，回到自己的 Client（落在哪個畫面是 D18），不等其他人。
5. 地圖裡沒有人了（都撤離，或離場）。遠征的這一段結束，Match 把 World **換回安全屋**（鏈的最後一段）。合作的三個人回到安全屋，看到這一局的結算。之後要不要從安全屋再開門、再走一次這條鏈，是 D19（推薦可以）。

這份研究回答兩件事：上面每一步用什麼機制，以及哪些 Engine 已經有、哪些是遊戲的資料與規則。

---

## 1. 前提表

| # | 前提 | 誰定的／出處 | 掛在它上面的結論 |
|---|---|---|---|
| P1 | 安全屋：不會受傷，有商人、任務白板、地圖進入點、倉庫；「不管合作還是生存，都會在這裡。然後所有人都去開門了，才會一起進入正式地圖。」生存與合作在**同一個**安全屋（不做每個 Client 各自的鏡像空間） | 使用者；HANDOFF `v8-arch-gyo2-game-flow-spec-1202`、`-game-flow-spec-shared-and-composable` | 全部；共用安全屋是唯一的安全屋 |
| P2 | 地圖流程照 L4D 的 mission：一條短、不常改、照順序的鏈＝一個「完整地圖」，房間選的就是它；核心規則是「安全屋 → 地圖 → 安全屋」；中間可以串地圖 1、地圖 2，但不是核心；不做分岔、不做通用流程圖。規格的兩條路徑（訓練圖；安全屋 → 正式地圖〔刪檔〕→ 撤離 → 安全屋〔結算、寫檔〕）是兩條鏈 | 使用者；`-map-chain-is-mission`（修正 `-game-flow-spec-shared-and-composable` (2) 的「像 workflow」讀法）、`-game-flow-spec-1202` | 第 6.4 節 |
| P3 | 地圖決定規則；生存與合作用同一張地圖，差別是「能否傷害隊友」，以及（修訂 4）先撤離的人怎麼處理（P15） | 使用者；`-game-flow-spec-1202`、`-game-flow-spec-shared-and-composable`、`-early-extract-by-mode` | 第 5.3、6.4 節；D14 |
| P4 | 空窗期不補（不發預設武器、不做臨時商人）；訓練場怎麼試玩由使用者自己調；整體地圖要重新調整，本卡不改地圖檔 | 使用者；`-safehouse-research-card` | 第 7 節的批次不含臨時來源；第 6 節只寫地圖的資料需求 |
| P5 | World＝場景；換場景＝同一個 Product 換前台 World | 使用者（`-net-connect-target-user`、R1b 選 B）；`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md:24` | 第 3 節：遠征的每一段是一個 World |
| P6 | 單人不連任何伺服器 | 使用者；同上 `:28` | 單人的遠征在 Client 本機跑（D15） |
| P7 | 一個 Product 只有一個帶 net 角色的 World | 使用者（net D-3）；`engine/modules/net/include/engine/net/NetService.hpp:103-104` `Bind` | 一個 Match 程序同一時間只在遠征的一段：段與段只能先後換（D12 的起因） |
| P8 | 一個 World 玩一個模式、一張 arena | 遊戲規則（大地圖宣告 15.3、模式配置宣告 3.3）；`games/object_fps_pvp/src/world/PvpWorld.cpp:1004-1008` | 遠征的一段＝一張 arena＋一個模式 |
| P9 | 存檔放在 Client，分「身上」和「倉庫」；聯機進場時上繳、結算時寫回；Match 不留玩家資料 | 使用者 `-save-loadout-rules`；#404 | 第 4 節；安全屋裡的交易與倉庫都寫 Client 存檔 |
| P10 | 斷線保留座位；收據之後斷線算意外，`entry` 讓重開的 Client 接回 | 使用者 `-disconnect-keep-seat`、`-keep-seat-*`；#404 第 17 節 | 第 4 節：上繳點決定保留座位從哪裡開始管 |
| P11 | arena 只放地圖類資料，規則放模式配置；`death` 規則掛在模式上，不是地圖；門、撤離點、怪物出生區歸 scene | 使用者 `-arena-rules-split-approved`、`-inventory-i4-q1-q3`（Q3） | 「不受傷」「友傷」是規則（第 5.3 節）；出口放 scene（第 6.4 節，D16） |
| P12 | 對話與商店是兩個系統；台本最多發「打開商店」 | 使用者 `-dialogue-not-shop` | 第 5.2 節商人 |
| P13 | Gateway 是 Match 以外所有事情的入口；遊戲的 UDP 直連 Match | 使用者 `-game-flow-and-gateway`、`-direct-connect-and-kick-old` | 第 3.3 節：選 A1 時 Gateway 的協議不變；D17 |
| P14 | 原型階段不考慮防作弊；已知縫要寫明。I4 不加交出閘門（Q2 選 B） | 使用者（#404 P14）；`-inventory-i4-q1-q3` | 商人與倉庫改的是 Client 存檔，作弊風險照舊接受 |
| P15 | 合作：活著的人全部撤離才結算；生存：撤離立刻結算。先撤離的人：合作等著；生存撤離就算這個玩家結束，回自己的 Client，撤離時就寫檔、不等其他人 | 使用者 `-game-flow-and-gateway`、`-early-extract-by-mode` | D11、D12（已定）；第 4.2 節；D18、D19 |
| P16 | Engine 只提供機制，Product 的詞不進 Engine；ECS 以 Bevy 為主參考 | AGENTS §1 | 第 6.4 節：遠征是遊戲的資料，Engine 只給換 World 的機制 |

---

## 2. 各家比較

### 2.1 遊戲：準備的地方怎麼切 World、怎麼帶隊伍進地圖（公開資料）

| 遊戲 | 準備的地方 | 進地圖 | 倉庫／商店 | 不受傷 | 依據 |
|---|---|---|---|---|---|
| Deep Rock Galactic | Space Rig 是 3D 場景，單人與多人同一個；多人由 host 的電腦當伺服器（P2P） | 只有 host 能選任務；host 進艙 15 秒強制出發，全隊都在艙內就縮成 5 秒；倒數開始後不能再踢人、關閉加入；任務結束全隊回 Rig 結算。同一個 session 換關卡（推測：沿用同一個 host；用的是 seamless travel 還是 non-seamless travel，**未確認**） | 裝備台、商店都是場景物件，走過去按互動，打開的是 UI | 不是完全無敵：只留少數趣味性的死亡，死了在 Medbay 重生 | deeprockgalactic.wiki.gg 的 Multiplayer、Rig 頁；ludo.guide（回 Rig） |
| Unreal（DRG 用的引擎） | — | `ServerTravel`：伺服器換地圖，對每個 client 呼叫 `ClientTravel`。non-seamless travel 會先斷線、再重連同一台伺服器；seamless travel 經過一張小的 transition map，不斷線，PlayerController／PlayerState 帶到新地圖（`CopyProperties`） | — | — | Epic 官方文件 Travelling in Multiplayer；**本機沒有 Unreal 源碼** |
| Left 4 Dead | 開場的安全室（saferoom）在第一張地圖裡 | 一個 campaign（mission 檔）照順序列出各章的地圖；走進終點安全室、全員到齊後換下一章（地圖裡的換關觸發器 `trigger_changelevel`，配 landmark 對齊位置）；換章時角色的裝備帶過去 | 地圖裡的補給 | — | **未確認**（憑記憶；本機沒有 Source SDK） |
| Call of Duty（戰役） | — | 關卡腳本自己決定什麼時候換下一張圖 | — | — | **未確認**（憑記憶） |
| Helldivers 2 | 驅逐艦是 3D 場景；戰爭桌、Armory、投放艙都是場景物件 | 從艦上投放；host 在艦上離開，整個大廳就解散（玩家說法，**未確認**） | 場景終端打開 UI | 艦上不能開槍：**未確認** | helldivers.wiki.gg Super Destroyer |
| GTFO | 大廳從選單開（是不是 3D 場景：**未確認**） | 全員按 ready 才一起降下 | **未確認** | **未確認** | 二手攻略 |
| Hunt: Showdown | 選單 UI（**未確認**） | 後端配對，比賽在專用伺服器；斷線後 10 分鐘內可以回到原本那一場 | UI | — | huntshowdown.com 官方新聞（重連、配對） |
| Escape from Tarkov | 藏身處是可以走動的 3D 地堡，有靶場、能開槍；是本地載入、狀態存在伺服器：**未確認** | 突襲在伺服器上跑，和藏身處是不同的 session；1.3.5.0 起，斷線時 Client 直接回到原本的突襲 | 倉庫、商人、跳蚤市場是畫面（**未確認**） | 藏身處裡能開槍 | patch notes 報導（二手） |
| Warframe | Orbiter 是個人的（是不是本地場景：**未確認**）；Relay 是多人 hub，每個 instance 上限 50 人 | Relay 和任務是不同的 instance | Relay 的商人是場景 NPC | Relay 裡不能用技能（no power zone） | wiki.warframe.com Relay |
| Destiny 2 | Tower 是社交空間，有 instance 人數上限 | 社交空間和任務是不同的 instance，中間經過軌道畫面（**未確認**） | — | — | 二手報導 |
| The Cycle: Frontier | Prospect Station；第三季以前，NPC「只是打開選單的按鈕」 | 星球的 instance 每次開 6 小時，和站內分開 | 選單 | — | levelinfinite 官方新聞 |

**共同點與分歧：**

1. **合作遊戲**（DRG、Helldivers 2、GTFO、L4D）：準備場景是 host 的 3D 場景，和任務屬於**同一個 session**，從那裡換關卡、不換伺服器；任務結束全隊**回到準備場景**（DRG 回 Rig）。單人與多人用同一套。
2. **PvP 撤離類**（Hunt、Tarkov、The Cycle）：準備的地方和比賽伺服器是**分開的 session**。準備的地方是 UI，或是個人的 3D 場景（Tarkov 藏身處）。
3. **多人的社交 hub**（Warframe Relay、Destiny Tower）是另一種東西：有獨立的 instance 和人數上限，跨隊伍共用。GYO 的安全屋是一隊一間，不是這種。
4. **倉庫與商店幾乎都是 UI**。分歧只在入口：場景物件／NPC（DRG、Helldivers、Warframe），或直接從選單打開。
5. **「不受傷」是規則**，不是場景本身的性質（Warframe 禁用技能，DRG 只留趣味死亡，Tarkov 的藏身處反而能開槍）。
6. **出發要全員同意，出發後鎖住隊伍**（DRG、GTFO、L4D、Dark and Darker）。
7. **多張地圖串起來**：L4D 是「照順序的清單＋地圖裡的觸發器」，CoD 戰役是關卡腳本；兩家都**不是通用的流程圖**（**未確認**）。
8. **帶進場的物品在什麼時間點從倉庫扣掉**：每一款都沒找到可靠的公開資料（**未確認**）。

規格的路徑（全隊在安全屋 → 一起出發 → 撤離後回安全屋結算）正是第 1 點的 DRG 型；鏈的資料形狀照第 7 點的 L4D。使用者定「生存也在同一間」之後，第 2 點的 Tarkov 型（每個人自己的準備場景）不再採用。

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

- 三家換關的形狀都是「連線保留，複製暫停或重設，清掉舊地圖，載入新地圖，恢復」。GYO 的 net 世代機制（D-5）就是同一個形狀，只是 GYO 的單位是 World（P5），對應 Godot 的換場景，不是 Bevy 的換狀態。所以「同一個 Match 程序照遠征的順序換 World」**不用補 Engine**。
- 跨 World 搬實體只有 Unity 有正式 API，Bevy 系沒有。第 4 節的上繳時點，讓**安全屋與地圖之間沒有任何實體要搬**（進地圖時上繳、撤離時結算回傳，兩次都是存檔的清單）；這一題就不出現。只有「地圖 1 → 地圖 2」這種非核心的串接會碰到，見第 6.4.4 節。
- 換伺服器各家都只給積木，流程寫在範例或作者層。GYO 已經有同樣的積木。
- **一個程序同時只跑一個 net World**（P7；lightyear 也一樣）：先撤離的人不能同時在安全屋、隊友還在地圖。這用遊戲規則處理：合作等著、生存回自己的 Client（D12，使用者已定）。

---

## 3. 第 1 題：World 與連線怎麼切

### 3.1 結論

| 遠征（例子） | 安全屋 | 在哪裡跑 | 狀態 |
|---|---|---|---|
| 訓練圖（一段） | 不經安全屋 | 照現在：房間 → `MultiGame`（或單人的 `SoloGame`） | **規格已定**（`-game-flow-spec-1202`） |
| 安全屋 → 對戰地圖 → 安全屋（多人，生存與合作） | **共用安全屋**：全隊在同一個 Match 上 | 房間開始時分配的那個 Match；段與段都在同一個程序換 World（推薦 A1） | **規格已定**：都在同一個安全屋（`-game-flow-spec-shared-and-composable`） |
| 同上（單人） | 單人的遠征（同一份資料，在 Client 本機跑） | Client 本機的 `Solo` 槽，Local 端，沒有 net（P6） | D15 |

遠征本身是資料（第 6.4 節）。本節講的是「遠征的一段換到下一段」在 World 與連線上怎麼做。

### 3.2 私人安全屋：比過、沒選

修訂 0、1 比過一個做法：生存的每個玩家各自一間私人安全屋，在 Client 本機的 `Solo` 槽跑（Tarkov 型，第 2.1 節第 2 點），開門時才 GET 房間、連 Match。

**沒選**。使用者 2026-12-02：「都放在一起好了，要不然，我還得做client各自的鏡像空間。」（`-game-flow-spec-shared-and-composable`）。其他代價本來也存在：

- 「所有人都去開門了，才會一起進入」在各自的私人安全屋之間做不到，只能靠 Match 的開始條件近似（原 D8）。
- 先撤離的生存玩家要斷開 Match、回本機，下一輪再重連和隊友會合。
- 多一條流程和一套連線時點要維護。

**單人**不是「各自的鏡像空間」：單人本來就只有一個本機的 World（遊戲流程宣告 3.3 的 Local 端）。單人照同一份遠征、在本機跑，是 D15 的推薦。

### 3.3 安全屋 ↔ 地圖：三個做法

遠征會「安全屋 → 地圖 → 安全屋」，然後從安全屋再出發一次。三個做法都要能做到。

| | 做法 | 好處 | 代價 | 參考 |
|---|---|---|---|---|
| **A1（推薦）** | **同一個 Match 程序換 World**：房間開始時 Match 進遠征的第一段；這一段結束（第 6.4 節：地圖裡的出口說的）→ Match 在自己的主迴圈的兩幀之間 `ReplaceWorld("Game")`，`build` 讀下一段的 arena 與模式 | Engine 已有世代機制，連線不斷、全隊自然一起走（不必協調全員重連）；Gateway 的外部協議 v1 不變；`matchId`、`Seats`、admission 都在 Product 一層，換 World 時留著（`match_main.cpp:324`、`:335`）；Client 端已經有「Match 換了 arena 就照它重建遊戲 World、沿用同一個 connect」的路（`ClientWorld.cpp:1858-1866`）；**每一段的切換都是同一個動作**，和 DRG 的 Rig ↔ 任務、L4D 的換章同形 | 一隊一個程序，整條遠征都佔著它（本來就是這樣）；Match 的主迴圈多一個換 World 的地方（作者層，`match_main.cpp:383-435` 是產品自己的迴圈）；先撤離的人不能同時回安全屋（P7，D12）；**PvP 的 Match World 換掉之後，各部分是否都正常，還沒有實際跑過**（第 10 節） | DRG、Helldivers、L4D（同一個 session 換關）；Unreal `ServerTravel`；Unity「連線保留、退出 in-game」 |
| A2 | **每一段一個 Match 程序**：每次換段，Gateway 分配下一個 Match、給每個成員新的 connect | 程序隔離；先撤離的人可以馬上回安全屋 | 每一段都要分配、全員換連線；Gateway 的房間要知道遠征走到哪、connect 中途會換：外部協議要升版，Go 的 rooms／matches 要改；全員重連時有人失敗要另寫規則 | Destiny（社交空間和任務分開）；lightyear 範例的換線 |
| A3 | **同一個 World 多塊區域**：每張地圖都多一塊安全屋區域，換段＝傳送 | 不換 World、不換連線 | 違反 P8、P11：安全屋要併進每一張地圖；「不受傷」變成區域規則；遠征要串不同的 arena 時做不到 | Fortnite 的出生島（**未確認**） |

**推薦 A1 的理由**：第 2.1 節第 1 點（合作遊戲都是同一個 session 換關，任務結束回準備場景），加上第 2.2 節（Engine 已有同形的機制），而且 Gateway 不用改。A1 唯一的缺點是 D12（先撤離的人去哪），用遊戲規則處理。

**A1 下 Client 怎麼跟**（遊戲層，不改 Engine；每一段的切換都相同）：

1. Match 換 World 之後，Client 收到 `ServerWorldReplaced{generation}`（`Replication.hpp:412`）。遊戲在 `Sim` World 讀它，寫 `ScreenRequest{MultiGame, 同一個 connect}`。新 World 的目標相同、連線活著，所以同一條連線繼續用（`NetService.cpp:92`），新 World 送 resync，Match 整份重送。
2. 新的 `MatchInfo` 到了，地圖或模式不同。現有的 `LeaveOnEnd` 已經會照 Match 的 arena 與模式再建一次（`ClientWorld.cpp:1858-1866`）；照第 1 點先換，就不必等比對失敗再繞一圈。
3. 遊戲畫面蓋上 loading（`GamePage::Loading`）。新一段的 World 從 `Waiting` 開始，全員就緒才 `Playing`（遊戲流程宣告 3.5，`--expect-users`）。這就是「一起進入正式地圖」。
4. 限界（`net.zh-Hant.md:273`）：Client 換 World 之前，新世代的訊息仍套用到舊 World，同號的實體會被 `SpawnWithId` 拒絕（有計數）。所以第 1 點要在收到通知的那一幀就換。

Client **不讀遠征的順序**：走到哪一段由 Match 決定，Client 只照 Match 現在玩的模式與 arena 建 World（安全屋的畫面由模式的玩法組決定）。

**A1 下 Gateway**：外部協議 v1 的形狀不變（房間的 `map` 欄改指遠征，見 D17）。房間在按開始時變成 `started`（照現在：開始後房間不能加入）。Match 在沒人的狀態 60 秒後結束（交接說明第 4 節），遠征的循環不受影響；房間的 `StartedTTL`（6 小時，`rooms.go:90-91`）是一隊在同一個 Match 上的時間上限，夠不夠交 S2 判斷。

### 3.4 對遊戲流程框架的改動

| 項目 | 現在（遊戲流程宣告） | 改成 |
|---|---|---|
| 房間選什麼 | 模式、地圖（arena） | 模式與「地圖」；「地圖」清單列的是遠征（D17 A） |
| 多人 | 房間 started → `MultiGame` → 撤離回大廳 | 房間 started → `MultiGame`（遠征的第一段）→ 每次 `ServerWorldReplaced` → `MultiGame`（下一段）；撤離後依模式：合作進等候，生存回自己的 Client（D18 推薦：本機的結算頁 → 大廳）；離開 → 回大廳。訓練圖是只有一段的遠征，行為和現在相同 |
| 單人 | 房間 → `SoloGame` → 撤離回單人房 | D15 A：`Solo` 槽在本機照同一份遠征走（段與段之間換 `Solo` 槽的 World） |
| 離開 | 撤退、中止回房間或大廳 | 安全屋裡的「離開」回大廳（安全屋裡什麼都沒交出去，不算死亡）；正式地圖裡的中途離開照 #404（＝死亡） |
| 讀檔 | 按開始時 `ReadSave` | 進安全屋時讀一次給畫面顯示；**上繳「身上」時再讀一次**（安全屋裡改過存檔） |
| 房間畫面的「商人／準備中」面板 | `pvp_room.json` 的 `merchant` 面板 | 拿掉（商人在安全屋）；任務面板也搬去安全屋的任務白板（不在本份） |
| 跳轉表（3.7） | 場景之間換 World | 加「跟著 Match 換段」與「等候」兩列（都在 `MultiGame` 之內） |

### 3.5 和 R1b 換前台 World 的關係

都在現有機制裡：`Solo`、`Sim` 槽照描述重新登記（O-8），只換 `build`。安全屋需要的單位（`entity_ids`、`world_time`、`transform`、`physics_3d`、`authority`、`rollback`）和現在的 `Solo`、`Sim` 槽相同，描述不用改。

---

## 4. 第 2 題：「身上」什麼時候上繳、什麼時候寫回

### 4.1 上繳：離開安全屋、進正式地圖時（規格已定）

規格的「進入正式地圖（刪檔）」就是上繳：收據到了，Client 清掉存檔的「身上」（#404 第 6.3 節）。這和本份原本推薦的 D3 A 相同，**規格已定**（`-game-flow-spec-1202`）。在資料上，它是**這一段的模式的規則**：進一段「收『身上』」的地圖時上繳（第 6.2 節的 `entry` 規則）。比過的另外兩個時點保留在下表，作為依據：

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

- **安全屋 World 不收「身上」**：安全屋模式的 World 不等上繳就入座，空手。這是 #404 `waitForHandIn = false` 的那條路，但要從「程序的選項」改成「這一段的模式說」（`entry` 規則）：同一個程序會先後玩好幾段。
- **Client 的進場清單**：#404 第 6.3 節 Client 第 1 點，`EntryCarried` 只從上一個 `MultiGame` 帶過來。安全屋 World 沒有上繳，所以沒有 `EntryCarried`；到地圖 World 時 `ReadSave`、取新的 `request`：讀到的是安全屋裡改過的存檔。第二輪出發也一樣（上一輪的 `EntryCarried` 在 `CarriedOut` 後丟掉）。
- **`entry`**：在地圖 World 上繳前寫，收到 `CarriedOut` 寫完後清（#404 第 17.3 節）。安全屋段沒有 `entry`（第 10 節列安全屋段當掉重開的待定）。
- **`matchId`**：A1 是同一個程序，換 World 時 `matchId` 不變。#404 的「上繳前比對 `matchId`」照常成立；第二輪出發的上繳用新的 `request`，Match 照「U 已結算、新的 R′」那一列看（#404 第 6.3 節的表）：**那一列現在是拒絕**，要改成「回到不收『身上』的一段之後，下一次進收『身上』的一段可以再上繳」（第 8 節 #404 一列）。
- **斷線保留座位**：地圖 World 照 #406。安全屋 World 的 `seat` 表推薦照常保留，讓隊友短斷線回來還在安全屋（存檔不受影響）。
- **單機**：讀檔時點從「房間按開始」移到「進收『身上』的一段時」（#404 第 6.2 節第 1 點，`SoloScreen.cpp:48` 一帶）。

### 4.2 寫回：撤離 → 安全屋（結算、寫檔）

規格的路徑是「撤離 → 安全屋（結算、寫檔）」；原本的流程（和本份修訂 0）是撤離後直接結算。#404 的設計是：撤離那一刻（`EndRound`）Match 送 `CarriedOut`，Client 收到就寫檔（#404 第 6.5 節）。撤離點是地圖裡的物件（第 6.4 節），走到它就是「這個玩家這一局結束」。兩者怎麼對齊是 **D11**（已定 A）：

| | 寫檔的時點 | 好處 | 代價 |
|---|---|---|---|
| **A（已定）** | **撤離那一刻寫**（撤離點觸發 `EndRound`，#404 照舊）；回到安全屋時**顯示**這一局的結算 | #404 不用改；Match 不必替已撤離的人保管結果（P9）；撤離之後、回安全屋之前當機，東西已經在存檔裡 | 「寫檔」比玩家看到結算早一步（玩家感受不到差別） |
| B | 回到安全屋時才寫：Match 保管已撤離者的結果，換回安全屋時才送 `CarriedOut` | 字面上和規格的順序一樣 | Match 要保管結果（P9「不留玩家資料」要另外解釋）；撤離後、換回安全屋前當機或斷線，東西靠 `entry`＋重送才拿得回，#404 第 17.5 節的重送要延到換回之後；合作要等全隊，結果可能保管很久 |

**已定 A**（使用者 2026-12-02：「檔在撤離時就直接寫入了不必等大家」，`-early-extract-by-mode`）。規格要的玩家體驗順序（撤離 → 看到結算 → 存檔已經是新的）A 做得到；B 只是把寫檔延後，換來更長的遺失窗口。#404 的 G1 寫過「`EndRound` 由帶來『這局結束』的那一批寫」：那一批就是撤離點的批（S2），寫的人是撤離點的 System。

**先撤離的人去哪（D12，使用者已定：依模式）**：P7 下，一個 Match 程序同時只跑一個 World；地圖 World 還有人時，不能先換回安全屋。使用者：「先撤離的人要等多久這個問題看模式，如果合作的跑路就讓他等著，如果生存這是直接算結束了可以放回自己的client（檔在撤離時就直接寫入了不必等大家）」（`-early-extract-by-mode`）。

| 模式 | 撤離時 | 之後 | 這一段什麼時候結束 |
|---|---|---|---|
| **合作** | 寫檔（D11 已定） | 留在連線上，進**等候畫面**，看著還在地圖裡的隊友；地圖裡沒人了，全隊一起換回安全屋 | 地圖裡沒有在玩的人（都撤離或離場）。合作「活著的人全部撤離才結算」（P15）本來就要等 |
| **生存** | 寫檔（D11 已定） | **這個玩家這一局結束**：Match 把他從 World 拿掉（#404 `SettleRounds` 本來就這樣做），Client 關掉連線，回自己的 Client 的畫面（D18） | 地圖裡沒有在玩的人。生存的人不會回到 Match 的安全屋；最後一個人走了之後，Match 換到下一段也沒有人，照「沒人 60 秒就結束」收掉（交接說明第 4 節） |

- **做成模式的規則，不寫死在遠征裡**：#404 的模式規則表 `result`（`{version, write_back}`）多一個欄位，例如 `after_extract`：`"wait"`（合作）／`"leave"`（生存）。遠征的資料不知道模式是哪一種；同一個遠征給合作選就等、給生存選就走。兩個值兩端一致，進 `rulesDigest`。
- 生存的 `"leave"` 就是 #404 現在寫的行為（收到 `CarriedOut` → 寫檔 → 離開這一局）；合作的 `"wait"` 是新的那一條。
- 「等候畫面裡看隊友」要 Match 把地圖 World 的東西繼續送給已撤離的合作玩家：他們的 Peer 還在、沒有控制的角色，可見性照遊戲的規則（`PeerVisibility`）。用現有機制，不改 Engine。
- 等候的代價：一隊裡有人一直不撤離，其他人一直等。要不要有一段的時間上限，或「等候中可以先離開回大廳」（東西已經寫檔，不算死亡），S2 定。

**比過、沒選：一個 Match 同時開安全屋和地圖兩個 World**，讓先撤離的人先回安全屋、其他人還在地圖。不需要：合作本來就要等、生存回自己的 Client（`-early-extract-by-mode`）。而且這要一個 Product 有兩個帶 net 角色的 World，違反 P7（net D-3，`NetService.hpp:103-104`），是 net 的大改動。

**比過、沒選：先撤離的人斷開 Match、回本機的安全屋**。要每個 Client 各自的安全屋，使用者已否決各自的鏡像空間（第 3.2 節）。

---

## 5. 第 3、4 題：安全屋裡的東西與「無法受傷」

### 5.1 倉庫：容器還是介面

| | 做法 | 對 I4 |
|---|---|---|
| **A（推薦）** | **介面**：場景裡放一個倉庫箱（scene 物件），按 E 打開倉庫頁（Frame 的頁面，`state_machine`）。頁面直接編輯 Client 存檔的「身上」與「倉庫」 | S4′ 不多一種 holder；S7′ 的倉庫照 I4 現在的寫法（一件可帶 `contents`，格子等 I5） |
| B | **World 裡的容器**：倉庫是一個 holder，進安全屋時把整個倉庫上傳給 Match | S4′ 多一種「倉庫」holder；S7′ 的倉庫要改成帶格名的樹；倉庫進 wire；上繳時點規格已定 A，所以 B 要另外把倉庫上傳 |

推薦 A，跟著第 4.1 節的 A 走（規格已定）：倉庫和「身上」都還在存檔裡，用 World 的容器去編輯存檔，等於多一條「存檔 ↔ World」的路。成熟遊戲的倉庫也幾乎都是 UI（第 2.1 節第 4 點）。

- 「身上 ↔ 倉庫」搬東西就是 #404 第 6.9 節留給之後的「整備畫面」，入口改成安全屋裡的倉庫箱。
- 拖放的畫法可以和 I4-ui 的背包畫面共用元件；資料的來源不同（存檔，不是 World 的 `ItemIn`）。

### 5.2 商人：World 裡的 NPC

- 商人是安全屋 scene 裡的物件（新的玩法組 `merchants`；`data`＝商人 id、位置、朝向）。玩家看著它按 E，和 I2 的門、撿起同一套 `Interactable`。
- **打開商店頁不是權威的狀態變化**，所以不經 Match。Client 本來就在 `Sim`／`Solo` World 算「現在看著哪個可互動物件」（`FocusInteraction`，`InteractionView.cpp:50`，用的是和 Match 同一個 `FindInteraction`）。焦點是商人時按 E，Frame 送頁面請求「打開商店」。這是 #411 C1 的同一個請求，只是入口從房間面板換成 E。單人（Local 端）也走同一條路。
- **交易**：照 #411 B1，給的東西進存檔的「身上」，放不下的進倉庫。聯機的交易**不必經 Match 權威**：第 4.1 節 A 之下，交易改的是 Client 存檔（P9、P14）。
- **對話與商店分開**（P12）：商人 NPC 的對話（之後的 Ink）最多發「打開商店」，和 E 的入口是同一個請求。商品是商人的資料檔（#411 的 `merchants/…/merchant.json`），和 scene 分開：scene 只說「這裡站著商人 X」。
- 任務白板也會是安全屋 scene 的物件、按 E 打開頁面，入口同一套；任務系統本身不在本份（第 12 節）。

### 5.3 「無法受傷」與「能否傷害隊友」：都是這一段的模式的規則

規格寫「安全屋：不會受傷」，也寫「地圖決定規則」（P3）、「生存與合作的差別只剩能否傷害隊友」。在現在的資料形狀下（P11：規則放模式配置），推薦：

| | 做法 | 判定 |
|---|---|---|
| **A（推薦）** | **遠征的每一段把一張 arena 和一個模式綁在一起**；「不受傷」「友傷」是那個模式選的規則表的值 | 照 P11；模式配置本來就是「用資料決定這一場掛哪些系統、用哪張規則表」。安全屋那一段的模式開 `interaction`、`merchants`、`stash`、`deploy` 玩法組，關 `pickups`、`targets`。遠征把地圖和模式綁在一起＝「地圖決定規則」（D14 A，第 6.4 節） |
| B | arena 帶「不受傷」的旗標 | 推翻 `-arena-rules-split-approved` 的一部分（規則搬回 arena）；D14 B |
| C | scene 的區域規則（某區域內不受傷） | 是 A3 的那一種；P1 是整個安全屋都不受傷，不需要區域 |

**放在哪一張表**（S1 定欄位；這裡只寫方向）：

- 傷害的來源有三種：落下（`damage` 表的 `fall_damage`）、武器（`weapons/…` 的數值，在 `JudgeShots` 判）、拳頭。最直接的寫法是 `damage` 表多兩個欄位，例如 `players_take_damage`（安全屋填 `false`）與 `friendly_fire`（生存 `true`、合作 `false`），判定扣血的地方讀它們。
- 生存與合作的正式地圖就是兩個模式檔，只差 `damage` 表那一欄（規格已定：差別只剩友傷）；其他表共用（照 `movement_rules.json` 的共用法）。
- 核心 PvP 選的表的值不變，它的權威 digest 逐位元 A/B 不受影響。新欄位進 `rulesDigest`，所以兩端一致。
- 安全屋裡沒有武器（物品沒生成），實際上只剩落下與拳頭。但規則照樣寫成「不受傷」，不寫成「沒有武器」：之後安全屋若要有靶場（D6 的 C），規則不必重寫。

---

## 6. 第 5 題：地圖流程（資料需求與遠征）

本節只寫需求與資料的形狀，不設計具體地圖（P4）。

### 6.1 安全屋地圖

| 資料 | 放哪（現有格式） | 說明 |
|---|---|---|
| 地圖本體、範圍、`floor`、`kill_height` | arena 檔 v5（`maps/<id>.json`）、地圖資產 | 照現有格式；整體地圖由使用者重新調整 |
| 出生點 | arena 的 `spawns` | 和房間的容量一樣多（例 4 個），而且彼此靠近（生存與合作都在一起） |
| 商人 | scene 的新組 `merchants`（`objects[].data`：商人 id，對到 `merchants/merchants.json`） | 模式開了 `merchants` 才放（scene 格式第 5 節） |
| 倉庫箱 | scene 的新組 `stash`（`data`：可以是空物件；位置、外觀） | 同上 |
| 地圖進入點（門） | scene 的新組 `deploy`（`data`：門的位置、互動範圍） | 「所有人都開了門」＝這一段結束（第 6.4 節，D16 A）。規格已定 |
| 任務白板 | scene 的新組（任務那一批定） | 不在本份 |
| 結算顯示的位置 | 不需要場景資料（畫面上的頁面） | 回到安全屋時顯示 |
| scene 物件的 id | scene 格式第 3 節的手寫分配約定 | 新組的起點由 S1 定（例：商人 301 起、倉庫 401 起、門 501 起） |

正式地圖（撤離圖）要的**撤離點**：scene 的新組（例 `extracts`，`data`：位置、範圍）。走到它＝這個玩家結算（D11）；地圖裡沒有在玩的人＝這一段結束。S2 定欄位。

### 6.2 安全屋的模式

例 `modes/safehouse.json`：

```json
{
  "version": 1, "id": "safehouse", "name": "セーフハウス",
  "rules": { "movement": "…", "damage": "rules/damage_none.json", "death": "…", "result": "…", "seat": "…", "entry": "rules/entry_no_carried.json" },
  "sets": { "interaction": {}, "merchants": {}, "stash": {}, "deploy": {} },
  "arenas": ["safehouse_team"]
}
```

- 安全屋模式放在另一份安裝清單 `modes/safehouses.json`（照 `modes.json` 的形）：大廳與單人房讀模式清單的程式不用改，也不會把安全屋列成可選的模式。
- **進場收不收「身上」**：模式規則表的一種（例 `entry` 表 `{version, carried: false}`），兩端照它，進 `rulesDigest`。安全屋 World 不收，正式地圖 World 收。這取代 #404 的程序選項 `waitForHandIn`。D13 若選 B（訓練圖不讀存檔），訓練圖的模式也填 `carried: false`，同一個欄位。

### 6.3 選擇的地圖

房間的「地圖」改成選遠征（D17 A）。遠征的正式地圖那一段用房間選的模式（生存或合作）；生存與合作的唯一差別（友傷）是規則表的值（第 5.3 節）。進正式地圖後出生在哪（合作在一起、生存隨機，`-game-flow-and-gateway`）由使用者重新調整地圖時一起定，不在本份。

### 6.4 遠征：一條照順序的地圖鏈

使用者：「其實我想要的就是mission這種，workflow只是例子，而且這條地圖鏈路一是比較短，二是這條鏈路不會經常改。一條鏈路就是一個完整地圖。就只是滿足（安全屋-地圖-安全屋）這個規則。當然其中也可以做地圖1地圖2這樣的鏈路，但是這個不是核心目的」（`-map-chain-is-mission`）。

修訂 2 的「通用流程圖（節點＋轉場、團隊／個人轉場寫在資料裡、`settle` 標在轉場上、`flows/`）」**撤回**：使用者要的是照順序的短鏈，不做分岔、不做通用圖。

#### 6.4.1 前提：Engine 機制，還是作者的資料與規則

| 部分 | 前提 | 結論 |
|---|---|---|
| 在 Match 程序裡換 World、連線保留、整份重送 | **Engine**：連線與世代在 net 裡，作者碰不到 | 已有（第 2.2 節），不補 |
| Client 跟著換 World、同一條連線 | **Engine** | 已有（`NetService.cpp:92`） |
| 換 World 的時機（Match：產品自己的主迴圈；Client：`sdl_window` 的 `betweenFrames`） | Match 是**作者**的迴圈；Client 的是 **Engine** 已給的掛鉤 | 已有 |
| **遠征本身**（照順序的 arena＋模式） | **作者的資料**：講的是 arena、模式、安全屋，全是這款遊戲的詞（P16） | 遊戲的資料檔，由遊戲讀 |
| 每一段的規則（不受傷、存不存檔、重生、友傷） | **作者**：模式配置宣告 0.2 已定「Engine 不新增機制」 | 那一段的模式檔 |
| 這一段什麼時候結束（全員開門、撤離點、地圖沒人） | **作者**：判定在遊戲的 System 裡 | 放在地圖的 scene（D16 A） |
| 結算、寫檔 | **作者**：#404 的 `EndRound`／`CarriedOut` 是遊戲的訊息 | 撤離點的 System 寫 `EndRound`（D11 已定） |

**結論：遠征是遊戲的資料，Engine 只提供換 World 的機制。** 不需要通用的流程機制：Bevy 的 `States`、`SubStates` 是程式裡的型別（`crates/bevy_state/src/state/states.rs:64`、`sub_states.rs:148-167`），轉場是 System 寫 `NextState`（`resources.rs:181-190`），沒有從資料讀出狀態圖的機制；Godot 的引擎只提供換場景（`SceneTree::change_scene_to_file` 只收一個路徑，`scene/main/scene_tree.cpp:1719`），下一個場景是哪個由作者決定。照順序的清單本來就不需要圖。

#### 6.4.2 成熟方案

| 參考 | 鏈的資料 | 「這一段結束」放在哪 | 依據 |
|---|---|---|---|
| Left 4 Dead | 一個 campaign 的 mission 檔：照順序列出各章的地圖 | **地圖裡**：終點安全室的換關觸發器（`trigger_changelevel`）＋對齊位置用的 landmark；全員到齊才換 | **未確認**（憑記憶；本機沒有 Source SDK 2013，`game/server/triggers.cpp` 列在第 10.3 節） |
| Call of Duty（戰役） | 沒有獨立的鏈的資料（推測） | **關卡腳本**：腳本自己決定什麼時候換下一張 | **未確認**（憑記憶） |
| DRG | 任務＝一張程序生成的洞窟（多階段時是幾段） | 地圖裡的投放艙、撤離艙；全員進艙 | 公開資料（第 2.1 節）；多階段的細節**未確認** |
| Unreal | 沒有內建的鏈；每張地圖在 World Settings 可以指定預設的 GameMode，travel 的 URL 可以帶 `?game=` | 作者的 GameMode 程式或藍圖呼叫 `ServerTravel` | 官方文件；GameMode 的指定與 `?game=` 是憑記憶，**未確認**；本機沒有源碼 |
| Bevy | 沒有鏈；狀態是程式裡的型別 | 作者的 System 寫 `NextState` | 源碼（第 6.4.1 節的行號） |
| Godot | 沒有鏈；`change_scene_to_file(path)` | 作者的節點或腳本 | 源碼 `scene_tree.cpp:1719`、`:1738-1760` |

共同點：**鏈（如果有）只是照順序的清單**；「這一段什麼時候結束」放在地圖或關卡自己那一邊；引擎只提供「換」。

#### 6.4.3 「這一段結束」放在哪（D16）

| | 做法 | 好處 | 代價 |
|---|---|---|---|
| **A（推薦）** | **照 L4D 拆**：出口點與觸發條件放在地圖裡（scene 的玩法組：安全屋的 `deploy` 門、撤離圖的 `extracts` 撤離點），遠征只照順序列 arena 與模式 | 出口的位置和條件綁在地形上（門在哪、撤離點在哪），本來就屬 scene（P11：門、撤離點歸 scene，`-arena-rules-split-approved`）；同一張 arena 放進不同遠征時，出口跟著地圖走，不用每條鏈各寫一次；遠征的檔變得很小（使用者：短、不常改）；「地圖決定規則」的讀法也一致 | 一張地圖的出口只有一種意思：「下一段」。要分岔（同一個門通往兩個地方）做不到——使用者已說不做分岔 |
| B | 條件寫在遠征的每一段之間（修訂 2 的「轉場」） | 同一張地圖在不同遠征裡可以有不同的出口條件 | 條件要指到地圖裡的物件（門的名字、撤離點），資料分兩處、容易對不上；為了不需要的彈性多一層格式 |

推薦 A：使用者說鏈短、不常改、不做分岔，B 的彈性用不到。出口的**種類**由遊戲程式認得（照模式 `sets` 的做法：模式開了那個玩法組，scene 裡那一組的物件才放、才判），資料只給位置與參數。

**每一種出口做什麼**（遊戲的規則，由引入它的批定）：

| 出口（scene 的組） | 誰觸發 | 結果 |
|---|---|---|
| `deploy`（安全屋的門） | 所有在玩的人都開了門 | 這一段結束 → Match 換到下一段（規格已定） |
| `extracts`（撤離點） | 一個玩家走到 | 那個玩家結算（`EndRound` → `CarriedOut`，D11 已定），之後照模式的 `result.after_extract`：合作進等候、生存回自己的 Client（D12 已定） |
| （同一段的結束條件） | 這一段裡沒有在玩的人（都撤離或離場） | 這一段結束 → 下一段 |

#### 6.4.4 遠征的資料形狀（提案，細節由遠征批定）

**名字**：`expedition`（遠征），不用 L4D 的 `mission`。理由：規格裡的「任務」（任務白板、「可以執行任務」）之後是另一個系統，英文自然會叫 mission／quest，兩個概念不能共用一個詞（AGENTS §1 第 6 條：名字是概念的 tag）。master 留下過一個 `campaign` 的殘留（`games/object_fps_pvp/docs/porting-inventory.zh-Hant.md:18`），也避開。卡片自判，可以推翻（第 11.3 節）。

位置照模式的做法：`assets/object_fps_pvp/expeditions/expeditions.json` 列遠征檔，每個遠征一個檔。

**安全屋 → 撤離圖 → 安全屋**（`expeditions/kiriyu_extraction.json`）：

```json
{
  "version": 1,
  "id": "kiriyu_extraction",
  "name": "Kiriyu 撤離",
  "legs": [
    { "arena": "safehouse_team",         "mode": "safehouse" },
    { "arena": "kiriyu_extraction_250m", "mode": "room" }
  ],
  "after_last": "first"
}
```

**訓練圖**（`expeditions/training.json`）：只有一段，行為和現在相同。

```json
{
  "version": 1,
  "id": "training",
  "name": "訓練",
  "legs": [ { "arena": "pvp_training_v1", "mode": "room" } ],
  "after_last": "leave"
}
```

| 欄位 | 意思 |
|---|---|
| `legs` | 照順序的段，每段＝`{arena, mode}`。`mode` 是模式的 id，或 `room`＝房間選的模式（生存、合作、訓練…）。每一段照舊檢查 `Plays(mode, arena)` |
| `after_last` | 最後一段結束之後：`first`＝回到第一段（「安全屋 → 地圖 → 安全屋」的回程，並且可以再出發）、`leave`＝離開（回大廳）。核心規則「安全屋 → 地圖 → 安全屋」就是 `[安全屋, 地圖]`＋`first` |
| 中間串地圖 1、地圖 2 | `[安全屋, 地圖 1, 地圖 2]`＋`first`：地圖 1 的出口要是「全員到某處」那一種（像 L4D 的終點安全室），不是撤離點。**非核心**，見下面的限界 |

讀取失敗（照模式與 scene 的寫法，錯誤寫出是哪個檔、哪一欄）：段的 arena 或模式沒安裝、`legs` 是空的、`after_last` 不認得、`Plays` 不成立。

**誰跑遠征**：

- **Match**：Product 一層的 `ExpeditionProgress`（像 `Seats`，換 World 時留著；`match_main.cpp:324`）記著現在是第幾段。各段 World 的 `build` 讀它（像 Client 的 `ScreenDirector`，O-15）。這一段結束由 World 裡的遊戲 System 判（第 6.4.3 節），結果寫成一個 Resource；`match_main` 的主迴圈在兩幀之間讀它，換到下一段（`ReplaceWorld`）。matches 起 Match 時帶 `--expedition`（取代 `--arena`；`local.go:66`）。
- **單人**（D15 A）：Client 的 `Solo` 槽用同一個 `ExpeditionProgress`，換 World 用 `betweenFrames`。
- **Client（多人）**：不讀遠征的順序，跟著 Match 換（第 3.3 節）。

**比對**：遠征只影響 Match 換到哪一段，Client 不讀順序，所以不進任何 digest；每一段的 World 照舊比模式與 arena（`FollowMatchContent`）。

**限界（非核心的「地圖 1 → 地圖 2」）**：兩段正式地圖之間，玩家身上的東西還在 Match 的 World 裡，換 World 時要帶過去。Engine 沒有在 World 之間搬實體的機制（第 2.2 節）。做法照 #404 已有的形狀：舊 World 用 `CarriedOf` 把每個玩家的身上整理成清單，放進 `CarryOver` 的 Resource（不含 EntityId，`Setup.hpp:275-279`），新 World 照清單生成——和上繳是同一條生成的路，只是來源是 Match 自己，不經 Client 與存檔。不補 Kernel。這一條等真的有一條兩張正式地圖的遠征時再做（L4D 換章時裝備帶過去，同形，**未確認**）。

#### 6.4.5 和其他文件的關係

| 文件 | 關係 |
|---|---|
| 模式配置（`docs/architecture/target/v2/mode-config-declaration.zh-Hant.md`） | 模式的角色不變：一組規則與玩法組；遠征的每一段**指向**模式。`modes.json` 的模式清單照舊給大廳選（生存、合作、訓練…）；安全屋模式另列 `modes/safehouses.json`。修訂 1 提的「可玩模式加 `safehouse` 欄」撤回 |
| arena 與規則拆分（`-arena-rules-split-approved`） | 不推翻：arena 照舊只有地圖類資料；門與撤離點照拆分的決定放 scene；「地圖決定規則」由遠征把 arena 與模式綁在一起（D14 A） |
| scene 格式（`games/object_fps_pvp/docs/scene-format.zh-Hant.md`） | 加 `deploy`、`extracts` 等出口的組；遠征不指到 scene 物件（D16 A） |
| 遊戲流程框架（`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md`） | 畫面那一層（主菜單、大廳、房間、`MultiGame`、`SoloGame`）不變；房間的「地圖」清單改成遠征；3.7 的兩層跳轉加第三種：Match 換段、Client 跟著換 |
| #404 存檔批 | 上繳＝進 `entry.carried` 為真的一段；結算＝撤離點寫 `EndRound`；`waitForHandIn` 由模式的 `entry` 規則取代 |
| Gateway | D17 A：外部協議的形狀不變，房間的 `map` 欄改指遠征的 id |

---

## 7. 建議的分批

D9 被規格推翻（對戰地圖一律經過安全屋，共用安全屋是主線）。修訂 3 把修訂 2 的「流程資料 F」縮成「遠征資料 E」：只剩照順序的段、Match 換到下一段、房間選遠征；出口的種類搬到引入它的批（`deploy` 在 S1、`extracts` 在 S2）。

### 7.1 樹狀總覽

```text
準備階段：安全屋（研究：本份）
├─ S0 safehouse-spike    high｜試做：PvP 的 Match 在同一程序換 Game World 去程與回程、連線保留、Client 跟著換（測試，不出貨）
├─ E  expedition         high｜遠征資料：expeditions 的格式與讀取、ExpeditionProgress、Match 換到下一段、房間的「地圖」改成遠征；訓練圖寫成一段的遠征（行為不變）
├─ S1 safehouse-base     high｜安全屋那一段：安全屋模式與安裝清單、不受傷與友傷欄、entry 規則、scene 組（merchants／stash／deploy）、「全員開門」結束一段、灰盒安全屋 arena
├─ S2 safehouse-loop     high｜撤離圖那一段與回程：extracts 撤離點（EndRound）、依模式的撤離後（合作等候／生存回 Client）、「沒人了」結束一段、after_last first、Client 跟隨、loading、結算顯示、第二輪上繳
├─ S3 merchant（#411 重寫）high｜商人 NPC：E → 商店頁、寫存檔（B1、C1、D1 照舊）
├─ S4 stash-ui           high｜倉庫頁（整備畫面）：E → 倉庫頁、身上 ↔ 倉庫搬動、寫存檔
└─ S5 solo-expedition    high｜單人照同一份遠征走（D15 A 時）：Solo 槽的 ExpeditionProgress、段與段之間換 Solo 槽
```

```text
先後
  #404 合併 ─ S0 ─ E ─ S1 ─┬─ S2（主線）
                            ├─ S3 ─┐
                            ├─ S4 ─┴─（S3、S4 可以和 S2 並行；在多人的安全屋裡用要等 S2）
                            └─ S5（有條件）
  S0 只用到 gyo2 現有的 net 與 PvP World，也可以先於 #404 開工
  E 不碰 #404 的檔（沒有結算），也可以和 #404 並行；排在 S0 之後是因為 E 的換段要用 S0 證明的做法
```

### 7.2 各批

粗估是寫本份時的參考，不是承諾；各批的宣告重估。文件（遊戲流程宣告、Gateway 交接說明、scene 格式、模式配置宣告）併進動到它的那一批，不另開 PR。

| 批 | 範圍 | 不碰 | 依賴 | 上段／下段（根據） | 模型／檔位（實作、審查、檢證；純粹 Code Review） | 粗估 |
|---|---|---|---|---|---|---|
| **S0** `v8-product-safehouse-spike` | 測試：Match 的 World 換兩次（A → B → A），檢查 Peer 重建、`Seats` 的計數、admission、`MatchInfo` 換新、`matchId` 不變、Client 用同一條連線換 World、世代通知與 `SpawnWithId` 的拒絕計數、換段時的讀圖時間 | 出貨的流程與資料 | 無 | **上段**：協議（世代）、Architecture 的判斷（A1 成立與否） | Opus／high；Opus／high；Opus／high；Fable／high | 6～10 h |
| **E** `v8-product-expedition` | 第 6.4.4 節：`expeditions/` 的格式與讀取（每種錯誤一案）、`ExpeditionProgress`、「這一段結束」的 Resource 與 `match_main` 兩幀之間換到下一段、`after_last`；房間的「地圖」清單改成遠征（rooms 服務的清單來源、matches 帶 `--expedition`、Client 房間畫面）；訓練圖改成一段的遠征，**行為不變**（核心 PvP 與訓練的既有測試照過）。出口的種類不在這一批 | 安全屋的模式與 scene 組；結算；商店、倉庫 | S0 的結論 | **上段**：新的資料格式、Match 的流程、Gateway 欄位的意思 | 同上 | 8～12 h（修訂 2 的 F 估 14～20 h；拿掉通用圖、轉場的種類與 `settle`） |
| **S1** `-safehouse-base` | 第 5.3、6.1、6.2 節：安全屋模式、`modes/safehouses.json`、`damage` 的不受傷與友傷欄、`entry` 規則（取代 `waitForHandIn`）、scene 新組的讀檔與放置（`merchants`、`stash`、`deploy`）、「全員開門」結束一段、灰盒安全屋 arena（D10） | 撤離點與回程；商店與倉庫的頁面 | E；#404 合併（`entry`） | **上段**：資料格式（模式、scene 組、規則表）、存檔流程的時點 | 同上 | 12～16 h |
| **S2** `-safehouse-loop` | 撤離圖的 `extracts` 撤離點（寫 `EndRound`，D11 已定）；`result.after_extract` 的兩個值：合作的等候與它的可見性、生存回自己的 Client 與落點（D18）；「這一段沒人了」結束一段；`after_last: first` 的回程與從安全屋再出發（D19）；Client 跟隨 `ServerWorldReplaced`、loading 與 `Waiting`；回安全屋的結算顯示（最小：帶出了什麼）；第二輪的上繳（#404 表的一列）；安全屋段的斷線 | 商店與倉庫的頁面；Gateway；任務 | S1 | **上段**：網路流程、權威（出口）、存檔協議的一列 | 同上 | 18～24 h |
| **S3** `v8-arch-gyo2-merchant`（#411 重寫） | 第 5.2 節：`merchants` 組的互動、E → 商店頁；#411 的資料檔、B1、C1、D1 照原樣 | Match、net | S1 | **上段**：新資料格式、改 Client 存檔（照 #411 原本的判斷） | 同上 | 10～13 h |
| **S4** `-stash-ui` | 第 5.1 節 A：倉庫頁、身上 ↔ 倉庫的搬動規則（放得下嗎：照 I1 的格與 I2 的 `PlanPickup`）、寫存檔 | World 的 `ItemIn` | S1；I4-data 先合的話照樹形寫 | **上段**：改 Client 存檔（存檔格式的用法） | 同上 | 10～14 h |
| **S5** `-solo-expedition`（D15 A 時） | 單人的 `Solo` 槽用 `ExpeditionProgress`；段與段之間換 `Solo` 槽；單人讀檔時點 | 多人 | E、S1 | **上段**：流程與存檔時點 | 同上 | 6～10 h |

- 模型照 `agents/navigator.md`：上段不用小模型；實作與審查用 Opus；純粹 Code Review 用 Fable／high。檔位 high（gearbox 的主力）。S2 的出口與換段若碰到決定性的局部，開卡時再判斷要不要升 xhigh（使用者 2026-11-19：xhigh 只在需要調查時用），升的話先問。
- **空窗期**（P4）：核心 PvP 的第一把槍要等 S1＋S3 合併（S3 在單人〔S5〕或 S2 之後的多人安全屋裡用）。使用者已決定不補。

---

## 8. 對其他卡的影響

照本份的推薦與已定的部分（D1 共用、D3 A、D7、D11 A、D12 依模式〔以上已定〕；D2 A1、D4 A、D5 A、D14 A、D16 A、D17 A、D18 A、D19 A）。

| 卡 | 要改什麼 | 選了別的選項時 | 時機 |
|---|---|---|---|
| **#404 存檔批**（`claude/gyo2-save-loadout`） | **合併前不用改**。之後由 S1、S2 改：(1) 程序選項 `waitForHandIn` 換成模式的 `entry` 規則（S1）；(2) 單機讀檔從「房間按開始」移到「進收『身上』的一段時」（#404 第 6.2 節第 1 點；S5）；(3) #404 第 6.9 節留給之後的「整備畫面」由 S4 接手；(4) #404 第 6.5 節「收到 `CarriedOut` → 寫檔 → 回大廳」：生存照舊（撤離就離開）；合作改成「寫檔 → 等候，跟著換回安全屋」。依模式規則表 `result` 新增的 `after_extract`（#404 的 C1 那一張表多一欄；寫檔時點不變；S2）；(5) #404 第 6.3 節的表「U 已結算、用新的 R′ → 拒絕」改成「回到不收『身上』的一段之後，下一次可以再上繳」（S2）；(6) #404 G1 的「`EndRound` 由帶來『這局結束』的那一批寫」＝S2 的撤離點；(7) 訓練圖：規格「不會處理存檔」和 #404 D2（`-save-loadout-d`：上繳、結束時還原）怎麼對齊是 D13；(8) `match_main` 的 `--arena` 由 E 換成 `--expedition`（#404 也改 `match_main`，後合的那一批 merge） | D11 B：`CarriedOut` 延到換回安全屋才送，#404 第 6.5、17.5 節的重送要延後。D13 B：訓練圖不上繳、空手進場，推翻 `-save-loadout-d` 的一部分（S1 的 `entry` 規則可以直接表達） | E、S1、S2 開卡時 |
| **#411 商人批**（`claude/gyo2-merchant-af7974`，暫停） | 宣告重寫成 S3：A（放哪）從 A1 房間畫面改成「安全屋裡的 NPC，E 打開商店頁」；B1、C1、D1、資料檔、digest 的判斷（不進 `rulesDigest`、不進任何 World）**照原樣**；#411 第 8.2 節統合 S9 的 diff 只改「入口在哪」；拿掉 `pvp_room.json` 的商人面板；#411 第 9 節的停止條件與檔案表照 S1 的 scene 組重寫；依賴從「#404 合併」改成「S1 合併」 | D3 已由規格定 A，所以「商人要 Match 權威」那條路不會出現 | S1 動工後 |
| **#413 背包 I4**（`claude/gyo2-inventory-i4-545dab`） | S4′ **不**多「倉庫」holder；S7′ 的倉庫照 I4 現在的寫法；**S9′** 改寫成「商人（安全屋的商店頁）只把東西放進存檔的最外層或倉庫，保留已有件的 `contents`」，意思不變，只改出處；**Q2 已定 B**（`-inventory-i4-q1-q3`），本份不牽動；Q3 的 `death` 規則掛在模式上：遠征的每一段指向模式，所以「這一段死了怎樣」照那一段的模式（和 Q3 一致）；第 3.3 節關聯表加 S4（倉庫頁）：I4-data 先合，S4 就照樹形寫；I4-ui 的拖放元件可以和 S4 共用；寶箱是 I4 的容器，不在本份；之後「地圖 1 → 地圖 2」要帶容器的內容時，`CarriedOf` 已遞迴（I4-data） | D4 B：S4′ 多一種 holder「倉庫」，S7′ 的倉庫改成帶格名的樹，倉庫進 wire；I4-data 的範圍變大 | I4 統合核准前，把 S9′ 的出處與關聯表的 S4 一列補進去 |
| **遊戲流程框架**（`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md`） | 第 3.4 節的表：房間的「地圖」清單改成遠征（大廳建房與單人房一樣）；多人在 `MultiGame` 之內跟著 Match 換段（含等候）；3.3 單人看 D15；3.5 的開始條件照舊用在每一段的 `Waiting`；3.7 的跳轉加第三種（Match 換段）；拿掉房間的商人面板 | D2 A2：3.4 的多人流程要處理「遊戲中 connect 換掉」，每次換段都要 | E、S2、S5 各改自己的那一段 |
| **Gateway**（`gateway-client-handoff.zh-Hant.md`、外部協議 v1） | **D2 A1＋D17 A＋D19 A 之下，外部協議的形狀不變**（D19 的影響見第 11.2 節）：建房照舊送 `{"mode","map"}`，`map` 的值從 arena 的 id 改成遠征的 id。rooms 服務的地圖清單改從 content 的 `expeditions/` 讀（現在讀 arena），matches 起 Match 帶 `--expedition`（`local.go:66`）。Client 與服務從同一個 commit 建，沒有舊版要相容，不升協議版本；交接說明第 2 節的「`map`：arena id」改寫，第 1 節的流程圖改成「started → 遠征的各段（同一個 Match）→ 離開回大廳」，第 4 節補「Match 會換 World（世代），Client 跟著換、不重連」；`StartedTTL`（6 小時）夠不夠交 S2 | D17 B：建房多一個 `expedition` 欄（body 不收未知欄位，協議的形狀改變）；D2 A2：房間要追遠征走到哪、每一段分配一次、connect 中途換、協議升版 | E、S2 |
| **#406 斷線保留座位**（已併進 #404） | 安全屋 World 的 `seat` 表推薦照常保留；等候中的人（已結算、還連著）斷線不影響存檔；安全屋段當掉重開回不來（沒有 `entry`）列為待定（第 10 節） | — | S2 |
| **模式配置**（`mode-config-declaration.zh-Hant.md`） | 模式的角色不變；遠征的每一段指向模式；安全屋模式的安裝清單；`damage` 表的不受傷與友傷欄；`result` 表的 `after_extract`（合作 `wait`、生存 `leave`）；`entry` 規則的種類；模式的 `arenas` 清單照舊（`Plays` 檢查） | D14 B：arena 加欄，推翻 `-arena-rules-split-approved` 的一部分 | S1 |
| **scene 格式**（`scene-format.zh-Hant.md`） | 第 3 節的手寫 id 分配加新組的起點；`deploy`、`extracts` 是「這一段結束」的出口（D16 A）；各組的 `data` 寫在那一組的說明 | D16 B：遠征要指到 scene 物件的名字 | S1、S2 |

---

## 9. 層次歸屬（第 6 題）

每一項先寫前提：這件事 Engine 要解決（只有 Engine 做得到），還是作者能處理。

| 項目 | 前提 | 證據 | 結論 |
|---|---|---|---|
| 伺服器換 World、連線保留 | Engine：連線與世代在 net 裡，作者碰不到 | `NetModule.cpp:302`、`NetService.hpp:97-99`、`net.zh-Hant.md:261-263`、`ReplicationTests.cpp:336-362` | **已有**，不補 |
| Client 換 World、同一條連線 | Engine | `NetService.cpp:92` | **已有** |
| Client 換場景的時機（兩幀之間） | Engine（runner） | `sdl_window` 的 `betweenFrames`（遊戲流程宣告 3.2） | **已有** |
| Match 在兩幀之間換 World | 作者：Match 的主迴圈是產品自己寫的 | `match_main.cpp:383-435`（`RunFrame` 的迴圈）；`Product::ReplaceWorld`（`Product.hpp:181-185`） | 作者層，不補 Engine |
| **遠征（照順序的 arena＋模式）** | 作者：全是這款遊戲的詞（P16） | Bevy 的狀態是程式裡的型別（`states.rs:64`、`sub_states.rs:148-167`）；Godot 的引擎只提供換場景（`scene_tree.cpp:1719`）；L4D 的 mission 檔是遊戲的資料（**未確認**） | 遊戲的資料檔（第 6.4 節） |
| 「這一段結束」的出口（門、撤離點） | 作者：判定在遊戲的 System 裡；位置在 scene | `-arena-rules-split-approved`（門、撤離點歸 scene） | 遊戲的 scene 玩法組（D16 A） |
| 換 World 時帶東西過去 | Engine 有 `CarryOver`（Resource，不能帶 EntityId） | `Setup.hpp:275-279` | 核心的「安全屋 → 地圖 → 安全屋」不用帶（經存檔的清單）；非核心的「地圖 1 → 地圖 2」用 `CarryOver` 帶清單（第 6.4.4 節） |
| World 之間搬實體 | Engine 才做得到（Kernel 的實體與 ID） | Bevy 沒有（`clone_entities.rs:493,504` 只在同一個 World 內）；Unity 有（`EntityManager.cs:3941-4114`）；GYO Kernel 沒有對應的 API | **缺口存在，但用不到**：核心路徑經存檔，非核心路徑用遊戲的清單（照 Bevy：只能序列化，不補 Kernel） |
| 一個程序同時跑多個 net World | Engine（D-3） | `NetService.hpp:103-104` | 不補：先撤離的人用遊戲規則處理（D12 已定：依模式）；補它等於一個 Product 多個 net 角色，是 net 的大改動，沒有點名的需要 |
| 等候畫面的可見性 | 作者 | `PeerVisibility`（遊戲流程宣告 3.5 已用） | 用現有機制 |
| 全員就緒 | 作者 | `Waiting`／`Playing` 是遊戲的規則（遊戲流程宣告 3.5、7） | 遊戲規則 |
| 不受傷、能否傷害隊友 | 作者 | 模式配置宣告 0.2：Engine 不新增機制 | 遊戲規則（規則表的值） |
| 倉庫頁、商店頁、結算顯示 | 作者 | `state_machine` 的頁面（遊戲流程宣告 3.7）、UI Module | 遊戲 |
| 商人 NPC、門、E 互動 | 作者 | I2 的 `Interactable`、`FindInteraction`（`Interaction.cpp:31`） | 遊戲 |
| 房間與 Match 的分配 | 作者（產品的服務） | `rooms.go:385`、`local.go:66-79` | 清單來源與 Match 的參數改成遠征（E）；外部協議的形狀不變 |

**結論：推薦的做法不用改 Engine。** 已知的 Engine 缺口有兩個（World 之間搬實體、一個程序多個 net World），推薦的做法都用不到。

---

## 10. 未確認清單

### 10.1 GYO 這邊還沒實際跑過的

1. **PvP 的 Match World 換掉之後各部分是否正常**：net 的測試用的是通用的測試遊戲（`ReplicationTests.cpp:336-362`），PvP 的 `MatchWorld`（`Seats` 的計數、admission、`MatchInfo` 換新、地圖在生成階段讀完再開始）沒換過，換回來也沒換過。S0 就是做這個。
2. **換 World 那幾幀，Client 的舊 World 收到新世代的訊息**（`net.zh-Hant.md:273`）：PvP 的 Client 在收到 `ServerWorldReplaced` 的那一幀換掉，是否就沒有可見的錯誤，S0 量。
3. **Client 換 World 時實體 ID 的範圍**（握手給的 `idRange`，`Handshake.cpp:153`）：連線沒換，範圍沿用；和 scene 的固定 ID（`3 100 000`＋id）在新 World 裡是否有衝突，S0 確認。
4. **安全屋段的當機重開**：安全屋段沒有 `entry`，重開的 Client 回到主選單，不知道房間 id（開始後的房間不在列表）。要不要讓存檔記下「在某個房間裡、還沒上繳」以便回去，S2 開卡時定（不影響物品：安全屋裡什麼都沒交出去）。
5. **合作的等候太久**：一隊裡有人一直不撤離時，等候中的人能不能先離開、一段有沒有時間上限，S2 定。
9. **生存的人離開後，房間的成員資格**：生存的人撤離後回自己的 Client；房間還是 started，他要不要送 `leave`（送了就拿不到 connect、不能再回這個 Match）跟 D18 一起定。
6. **換段時的讀圖時間**：大地圖的 Match 讀圖要時間（模式配置宣告 11.8 量過 Match 讀圖）；每次換段都要讀一次新的圖，安全屋 ↔ 地圖來回時會不會太慢，S0 量。
7. **房間的 `map` 欄改指遠征**：rooms 服務驗證 `map` 的清單來源、大廳顯示的名字（遠征的 `name`）、`unknown_map` 的意思，E 開卡時對照 `rooms.go` 確認。
8. `MatchInfo` 要不要帶「第幾段」（只給 loading 畫面顯示「前往 …」）：E 定；不進比對。

### 10.2 公開資料裡憑記憶、或只有二手資料的

- Left 4 Dead：mission 檔照順序列地圖、終點安全室的 `trigger_changelevel` 與 landmark、全員到齊才換、換章時裝備帶過去（`-map-chain-is-mission` 主會話的說明也是憑記憶）。
- Call of Duty 戰役：關卡腳本換圖。
- DRG 從 Rig 進任務用 seamless travel 還是 non-seamless travel；Rig 上能不能開槍；多階段任務怎麼換段。
- Helldivers 2：艦上不能開槍、架構是 P2P、host 在艦上離開就解散（玩家說法）。
- GTFO 的大廳是不是 3D 場景、是否 P2P。
- Hunt 的準備畫面是 UI。
- Tarkov：藏身處是本地載入、狀態存在伺服器；倉庫、商人、跳蚤市場是畫面；按下配對後裝備就鎖住。Fandom wiki 回 HTTP 402，打不開。
- Destiny 2：社交空間和任務是不同的 instance。
- Warframe：Orbiter 是單人的本地場景。
- Fortnite：出生島和比賽在同一台伺服器（只用在 A3 的參考）。
- Unreal：每張地圖在 World Settings 指定預設的 GameMode、travel 的 URL 用 `?game=` 換 GameMode。
- 帶進場的物品在什麼時間點從倉庫扣掉：每一款都沒找到。

### 10.3 本機沒有的源碼（本卡沒有下載；交主會話問使用者要不要取得）

| 源碼 | 用來確認什麼 | 備註 |
|---|---|---|
| Source SDK 2013（`game/server/triggers.cpp` 的 `trigger_changelevel`；mission 檔的讀法） | D16 A 的對照：L4D 型的「出口在地圖裡、鏈只照順序列」 | Valve 在 GitHub 公開；L4D 本身的 mission 檔格式不在 SDK 2013 裡（L4D 用的是後來的 Source 分支），只能確認 `trigger_changelevel` 的機制 |
| Unreal Engine（`ServerTravel`、seamless travel、`GameModeBase::GetSeamlessTravelActorList`、`PlayerState::CopyProperties`、World Settings 的 GameMode） | A1 的對照、「地圖＋GameMode」的形狀 | 要 Epic 帳號，本機沒有 |
| Lyra Starter Game（Experience） | 「地圖＋規則資料」的組合怎麼選 | 同上 |
| DRG、Helldivers 2、GTFO、Hunt、Tarkov、L4D、CoD | — | 閉源，只能靠公開資料 |

---

## 11. 要使用者決定的點

「規格已定」的不再是決定點，列在表後面，附 HANDOFF 列名。

| # | 問題 | 選項 | 推薦 | 機制、取捨與證據 |
|---|---|---|---|---|
| **D2** | 遠征的段與段之間：同一個 Match 換 World，還是另開 Match | **A1** 同一程序換 World／**A2** 每一段一個 Match 程序／**A3** 同一個 World 多塊區域 | **A1** | 第 3.3 節。A1：Engine 已有世代機制（`NetModule.cpp:302`、`net.zh-Hant.md:261-263`），Gateway 協議不變，DRG、L4D 同形；要 S0 先證明 PvP 的 Match World 換得動。A2：每一段都要分配、全員換連線，Gateway 協議升版。A3：違反 P8、P11 |
| **D4** | 倉庫是容器還是介面 | **A** 介面（場景的倉庫箱 → 倉庫頁，編輯存檔）／**B** World 的容器（holder「倉庫」） | **A** | 第 5.1 節。跟著規格已定的上繳時點；成熟遊戲幾乎都是 UI；I4 的 S4′、S7′ 不用改 |
| **D5** | 聯機的交易要不要經 Match 權威 | **A** 不經：商店頁改 Client 存檔（#411 的判斷照舊）／**B** 經 Match | **A** | 第 5.2 節。P9、P14：存檔在 Client，作弊風險原型階段接受；安全屋裡沒有物品在 Match |
| **D6** | 安全屋裡看不看得到裝備 | **A** 第一版不顯示（手上空的，裝備在倉庫頁與商店頁看）／**B** 只給看的外觀（沒有權威、不生成物品）／**C** 真的生成物品 | **A** | A 最小；B 是之後可以加的顯示功能；C 要上繳時點改成 B，和規格的「進入正式地圖（刪檔）」不合 |
| **D10** | S1 的安全屋 arena 誰做 | **A** S1 做一張最小的灰盒圖，之後由使用者替換／**B** 等使用者的地圖 | **A** | P4：使用者會重新調整整體地圖。A 讓 S1～S4 不必等地圖；替換只改資料 |
| **D13** | 訓練圖「不會處理存檔」怎麼讀 | **A** 不寫：照 #404 D2（`-save-loadout-d`），進場仍上繳、結束時還原<br>**B** 不讀也不寫：空手進場、不上繳，槍彈只從地上撿 | **B**（推翻 `-save-loadout-d` 的一部分，要使用者確認） | B 和規格的「單純用來練習，地上有槍和子彈」字面一致，也去掉訓練圖的上繳與還原；S1 的 `entry` 規則（`carried: false`）直接表達，沒有額外的機制。A 是使用者 12-01 的決定，規格之後寫了「不會處理存檔」，所以要使用者說是否推翻 |
| **D14** | 「地圖決定規則」（P3）和「規則放模式配置、`death` 掛在模式上」（P11）怎麼並存 | **A** 遠征的每一段把一張 arena 和一個模式綁在一起＝「地圖決定規則」；arena 與模式的資料形狀都不動<br>**B** arena 檔加 `kind`（訓練／對戰），由它決定規則組 | **A** | 第 6.4 節。A 不推翻 `-arena-rules-split-approved` 與 I4 Q3；和 L4D「mission 列地圖」、Unreal「Level＋GameMode」同形（未確認）。B 把規則的選擇搬回 arena |
| **D15** | 單人怎麼走 | **A** 單人在本機照同一份遠征走（`Solo` 槽；單人本來就是一個本機 World，不是「各自的鏡像空間」）／**B** 單人只玩訓練圖那一類遠征／**C** 等使用者補規格 | **A**（使用者確認） | 規格只寫了多人的兩條路徑；單人現在存在（單人房）。A 讓同一份遠征單人、多人都能玩，多一批 S5（6～10 h）。B 讓單人沒有安全屋與存檔的循環 |
| **D16**（修訂 3 改寫） | 「這一段結束」的出口與條件放在哪 | **A** 照 L4D 拆：出口點與條件放在地圖的 scene（安全屋的門、撤離圖的撤離點），遠征只照順序列 arena 與模式<br>**B** 條件寫在遠征的段與段之間（修訂 2 的轉場） | **A** | 第 6.4.3 節。A：出口綁在地形上、本來就屬 scene（`-arena-rules-split-approved`）；同一張 arena 放進不同遠征時不用重寫；遠征檔最小。代價：不能分岔——使用者已說不做。B：資料分兩處、要用名字對上，換來用不到的彈性 |
| **D17**（修訂 3 改寫） | 房間選的「地圖」 | **A** 房間選的就是遠征：建房照舊送 `{"mode","map"}`，`map` 的值改成遠征的 id；rooms 的清單來源、matches 的參數改成遠征（外部協議的形狀不變）<br>**B** 建房多一個 `expedition` 欄，`map` 保留為 arena | **A** | 第 6.4.4 節、第 8 節 Gateway 一列。A＝使用者的「一條鏈路就是一個完整地圖」；Client 與服務從同一個 commit 建，不升協議版本。**修訂 2 的代價「一張地圖只能屬於一個流程」不再存在**：房間直接選遠征，同一張 arena 可以出現在好幾個遠征裡（例：同一張圖既在訓練的遠征、也在對戰的遠征）。B 要改協議的形狀，而且房間要同時選兩樣東西 |
| **D18**（修訂 4 新增） | 生存的人撤離、回自己的 Client 之後，落在哪個畫面 | **A** 本機的結算頁（這一局帶出了什麼，讀剛寫好的存檔與 `CarriedOut`）→ 按一下回大廳（單人回單人房）；同時對房間送 `leave`<br>**B** 直接回大廳<br>**C** 回房間畫面 | **A** | 規格要「撤離 → 結算」：生存的人不回 Match 的安全屋，結算就在本機顯示；結算頁只讀 Client 自己的資料（存檔、`CarriedOut`），不經 Match、不必等任何人。送 `leave` 是因為房間還是 started、遠征還在跑，他已經結算完，不該再拿到 connect 回去（#404 的表「已結算、新 R′ → 拒絕」也是這個意思）。C 不成立：房間是 started，不能再按準備或開始；要等房間回到 open，要等 Match 結束 |
| **D19**（修訂 4 新增） | 合作回到安全屋之後：回房間，還是從安全屋接著出發下一局 | **A** 從安全屋接著出發（DRG 的太空站式）：`after_last: first`，安全屋的門再開一次就是下一局；離開隊伍＝安全屋裡的「離開」→ 回大廳<br>**B** 回房間：每一局結束 Match 就收掉，房間回到 open，下一局重新開始、重新分配 Match | **A** | 規格的「撤離 → 安全屋（結算、寫檔）」加上安全屋有地圖進入點，讀起來是接著出發；DRG 的 Rig 也是。影響見第 11.2 節：A 不改 Gateway、不改房間的狀態；代價是一局到下一局之間不能換隊員、不能換遠征 |

### 11.2 D19 的兩個選項對 Match 生命週期、房間、Gateway 的影響

| | A 從安全屋接著出發（推薦） | B 回房間 |
|---|---|---|
| Match 生命週期 | 一隊一個 Match，活到隊伍散掉：所有人都離開後，照現在「沒人 60 秒就結束」收掉（交接說明第 4 節）。房間的 `StartedTTL`（6 小時，`rooms.go:90-91`）是這個 Match 的上限；要更長就調這個值（S2 判斷） | 一局一個 Match：回到安全屋、結算顯示完就結束。下一局重新分配 |
| 房間 | 一直是 `started`（照現在：開始後不能加入、不在列表）。中途離開的人回大廳；要回來只能等這一隊散掉、重新開房 | 要多一條 `started → open` 的路：Match 結束時通知 rooms，或 rooms 從 matches 讀到「這一場結束了」再把房間打開。現在 Match 結束後房間是刪掉（410 `match_ended`）；B 要改成回到 open、保留成員與準備狀態 |
| Gateway 外部協議 | 不變 | 房間的狀態機與錯誤碼要改（`match_ended` 的意思、回到 open 時 Client 怎麼知道）；Client 的房間畫面要能從遊戲回到房間 |
| 隊員與遠征 | 一局到下一局之間不能換隊員、不能換遠征（遠征在建房時選定） | 每一局之間可以換隊員、換遠征 |
| 存檔與上繳 | 第二輪的上繳要改 #404 表的一列（第 4.1 節） | 每一局是新的 Match，#404 照原樣 |
| 參考 | DRG 的 Rig（任務結束全隊回 Rig，再選下一個任務） | Hunt、Dark and Darker（每一場結束回選單或大廳） |

推薦 A：符合規格的讀法和 DRG，而且 Gateway 與房間都不用改。換隊員、換遠征的需求出現時，可以在 A 上加「安全屋裡的地圖進入點能選遠征」（遠征之間換，不必回房間），或改 B。

**規格已定、不再是決定點的：**

| 原決定點 | 規格定的內容 | 出處 |
|---|---|---|
| D1 生存是不是各自一間安全屋 | **都在同一個安全屋**：「都放在一起好了，要不然，我還得做client各自的鏡像空間。」模式的差別只剩能否傷害隊友。私人安全屋改成「比過、沒選」（第 3.2 節） | `v8-arch-gyo2-game-flow-spec-shared-and-composable` |
| D3 上繳時點 | 離開安全屋、進正式地圖時上繳（「進入正式地圖（刪檔）」）＝原推薦 A | `v8-arch-gyo2-game-flow-spec-1202` |
| D7 安全屋的出發條件 | 全員開門：「所有人都去開門了，才會一起進入正式地圖」＝原推薦 A（安全屋 scene 的 `deploy` 門） | 同上 |
| D8 私人安全屋時 Match 的開始條件 | 不再需要（D1 定為共用） | `v8-arch-gyo2-game-flow-spec-shared-and-composable` |
| D11 撤離後的寫檔時點 | 撤離那一刻寫：「檔在撤離時就直接寫入了不必等大家」＝原推薦 A | `v8-arch-gyo2-early-extract-by-mode` |
| D12 先撤離的人去哪 | 依模式：合作等著；生存撤離就算這個玩家結束、回自己的 Client。做成模式規則 `result.after_extract`（第 4.2 節） | 同上 |
| 一個 Match 同時開安全屋與地圖兩個 World | 不需要（合作等、生存走）；比過、沒選（第 4.2 節） | 同上 |
| D9 共用安全屋什麼時候做 | **推翻**原推薦（等合作模式）：對戰地圖一律經安全屋，共用安全屋是主線 | `v8-arch-gyo2-game-flow-spec-1202` |
| 修訂 2 的 D16「流程圖放哪」 | **撤回**：使用者要的是照順序的短鏈（mission），不是通用流程圖；「放在遊戲的資料檔」這一點留在新的形狀裡（`expeditions/`） | `v8-arch-gyo2-map-chain-is-mission` |
| 地圖流程的形狀 | 照 L4D 的 mission：短、不常改、照順序；核心規則「安全屋 → 地圖 → 安全屋」；可以串地圖 1、地圖 2，但不是核心；不做分岔、不做通用圖 | 同上 |
| 訓練圖經不經安全屋、撤離後去哪 | 規格的兩條路徑（兩個遠征） | `v8-arch-gyo2-game-flow-spec-1202`；`-map-chain-is-mission` |

### 11.3 本卡自己判的（使用者可以推翻）

- 鏈的名字叫 `expedition`（遠征），不叫 `mission`：「任務」（任務白板）之後是另一個系統，避免同詞異義；`campaign` 是 master 的殘留名，也避開（第 6.4.4 節）。
- 安全屋模式另放一份安裝清單 `modes/safehouses.json`：大廳與單人房讀模式清單的程式不用改，也不會把安全屋列成可選的模式。
- 「收不收『身上』」從 #404 的程序選項（`waitForHandIn`）移到模式規則：同一個程序會先後玩好幾段（A1）。
- 打開商店頁、倉庫頁走 Client 的焦點（`FocusInteraction`），不走 Match 的 `JudgeInteractions`：打開頁面不是權威的狀態變化。
- 遠征不進任何 digest：Client 不讀順序，換段由 Match 決定；每一段的 World 照舊比模式與 arena。
- 「中途離開＝死亡」不寫進遠征：它是 #404 的規則，每一段收「身上」的地圖都一樣。
- 「地圖 1 → 地圖 2」帶身上的東西用遊戲的清單（`CarriedOf`＋`CarryOver`），不補 Kernel；等真的有那種遠征時才做。
- 撤離後怎麼處理放在模式的 `result` 表（`after_extract`），不另開一種規則表：它和「寫不寫回」都是「這局結果怎麼處理」。
- 文件併進動到它的那一批（`fewer-prs`），不另開文件批。

---

## 12. 規格帶出的新功能（不在本卡）

規格（`-game-flow-spec-1202`）裡和安全屋流程相鄰、但不在本卡範圍的，列出來給主會話排：

| 功能 | 和本份的接點 |
|---|---|
| 任務白板與任務系統 | 白板是安全屋 scene 的一個物件、按 E 打開頁面（第 5.2 節同一套入口）；接任務可能改存檔或帶進地圖，那時要對齊上繳的清單；遠征的名字刻意不用 `mission`，留給它 |
| Boss、怪物 | PvPvE 地圖的內容；怪物研究 #412 |
| 寶箱 | I4 的容器（#413）；地圖 World 裡的東西，和安全屋無關 |
| 結算畫面的內容 | S2 只做最小的「帶出了什麼」；戰利品、擊殺數等內容另批（#404 P7） |
| 遠征與 scene 的編輯工具 | 遠征是很小的資料檔（第 6.4.4 節），手寫就能跑；之後的工具只讀寫這個格式（AGENTS §1 第 7 條） |
| UI 優化、地圖 mesh 轉化 | 規格的「缺陷」；和本份無關（批次表〈機制層總覽〉已列） |

---

## 13. 結論（一段話）

地圖流程照 L4D 的 mission：一個**遠征**（`expedition`）是一條短、不常改、照順序的地圖鏈，就是房間選的「完整地圖」；核心規則是「安全屋 → 地圖 → 安全屋」，規格的兩條路徑就是兩個遠征（訓練圖一段；安全屋 → 撤離圖 → 回安全屋）。遠征只照順序列「arena＋模式」，規則（不受傷、存不存檔、重生、友傷）全在模式；「這一段什麼時候結束」放在地圖的 scene 裡（安全屋的門、撤離圖的撤離點），像 L4D 的換關觸發器。生存與合作都在同一個安全屋，差別是友傷，以及先撤離的人怎麼處理：合作等著、生存撤離就結束並回自己的 Client，都是模式的規則（使用者已定）。合作回到安全屋之後推薦可以接著出發（D19 A）。段與段在同一個 Match 程序換 World：GYO 的 net 已經有「伺服器換 World、連線保留、整份重送」的世代機制，所以 Engine 不用改，Gateway 外部協議的形狀也不變（房間的 `map` 改指遠征）。「身上」在進正式地圖時上繳、撤離那一刻寫回（都已定）。分批是 S0（試做換 World）→ E（遠征資料，比修訂 2 的 F 小）→ S1（安全屋那一段）→ S2（撤離與回程）／S3 商人／S4 倉庫頁，S5 單人看 D15。

---

## 修訂紀錄

- **修訂 4**（2026-12-02，`v8-arch-gyo2-early-extract-by-mode`）：
  - 第 4.2 節：D11（撤離那一刻寫檔）、D12（依模式：合作等、生存回自己的 Client）定案；做成模式規則 `result.after_extract`；「一個 Match 同時開兩個 World」與「回本機的安全屋」寫成比過、沒選。
  - 第 0 節例子、P3、P15、第 3.4、6.4.3、7、8 節跟著改；S2 估時 18～24 h。
  - 第 11 節：D11、D12 移到「已定」；新增 D18（生存撤離後的落點，推薦本機結算頁 → 大廳並送 `leave`）、D19（合作回安全屋後接著出發還是回房間，推薦接著出發）與第 11.2 節的影響表；「本卡自己判的」改成第 11.3 節。
- **修訂 3**（2026-12-02，`v8-arch-gyo2-map-chain-is-mission`）：
  - 第 6.4 節重寫：撤回修訂 2 的通用流程圖（節點＋轉場、團隊／個人轉場與 `settle` 寫在資料裡、`flows/`、`FlowDirector`）；改成遠征（`expedition`）：照順序的 `legs`（arena＋模式）＋`after_last`。
  - 出口放地圖的 scene（照 L4D 拆，D16 A）；L4D、CoD 的部分標未確認；Source SDK 2013 列進第 10.3 節。
  - 第 2.1 節加 L4D、CoD 兩列與第 7 點。
  - 第 7 節：F 縮成 E（8～12 h，原 14～20 h）；出口的種類搬到 S1（`deploy`）與 S2（`extracts`）。
  - 第 8 節：Gateway 改成「協議形狀不變、`map` 改指遠征」；#404 加第 (8) 點（`--arena` → `--expedition`）。
  - 第 11 節：D16 改成「出口放哪」、D17 改成「房間選遠征」，並寫明修訂 2 的「一張地圖只能屬於一個流程」不再存在；修訂 2 的 D16 移到「已定」並標撤回。
- **修訂 2**（2026-12-02，`v8-arch-gyo2-game-flow-spec-shared-and-composable`）：D1 定案為共用，私人安全屋改成「比過、沒選」；新增地圖流程的組合（修訂 3 已撤回其中的通用流程圖）；友傷與不受傷同表；`safehouse` 欄撤回；新增 D16、D17（修訂 3 改寫）。
- **修訂 1**（2026-12-02，`v8-arch-gyo2-game-flow-spec-1202`）：照規格改寫兩條路徑、撤離後回安全屋；D3、D7 已定，D9 推翻；新增 D11～D15 與「規格帶出的新功能」。
