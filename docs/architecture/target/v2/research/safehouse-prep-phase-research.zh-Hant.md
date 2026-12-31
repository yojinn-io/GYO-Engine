<!-- batch: old-architecture-target-v2-research -->
# 準備階段與安全屋：研究（`v8-research-safehouse`）

2026-12-02 新建。Owner：研究卡（GYO2 重建主會話開出；HANDOFF `v8-arch-gyo2-prep-safehouse`、`-safehouse-research-card`）。作者 Opus 5.5／high。**只研究、不實作**；之後怎麼排實作批由使用者決定。

**修訂 5**（2026-12-02）：照使用者對修訂 4 決定點的回覆改寫（HANDOFF `v8-arch-gyo2-safehouse-414-rev4-answers`、`-settlement-is-popup`、`-room-minimal-no-matchmaking`）。D2、D4、D6、D10、D13、D14、D15、D16、D17、D19 定案；D18 定為「生存撤離後回自己 Client 本機的安全屋，結算是那裡的彈框」並重寫做法（第 11.2 節）；結算全文改成安全屋裡的彈框；新增 D20。分批照使用者定的先後（`-core-first-training-safehouse`）分成兩期：第一期訓練圖與能單獨進去測互動的安全屋，第二期正式地圖（第 7 節）。D5 還在釐清，本修訂沒有動。**修訂 4**（2026-12-02）：先撤離的人怎麼處理依模式（HANDOFF `v8-arch-gyo2-early-extract-by-mode`）：合作等著，生存撤離就算這個玩家結束、回自己的 Client，撤離時就寫檔。D11、D12 定案；「一個 Match 同時開兩個 World」比過、沒選；新增 D18、D19。**修訂 3**（2026-12-02）：照使用者對「地圖流程」的說明改寫（HANDOFF `v8-arch-gyo2-map-chain-is-mission`）。地圖流程照 L4D 的 mission：一條短、不常改、照順序的鏈＝一個「完整地圖」，房間選的就是它；核心規則是「安全屋 → 地圖 → 安全屋」。修訂 2 的「通用流程圖（節點＋轉場）」撤回，第 6.4 節重寫。**修訂 2**：生存與合作都在同一個安全屋（`-game-flow-spec-shared-and-composable`）。**修訂 1**：照遊戲流程規格改寫（`-game-flow-spec-1202`）。改了什麼列在文末「修訂紀錄」。本文標「**規格已定**」的，表示那一點已經由使用者決定，不再是本份的建議。

查證等級分三種。**源碼**：本機 `~/Code/GitHome`，附檔名與行號，路徑從各 repo 的根算起。**GYO 源碼**：本 worktree，`gyo2` `afa54a2ea`（修訂 1～5 時 merge 到 `08b31ed48`，只多了文件）；三張未合併的卡讀的是各自分支的 head：#404 `5cf6a114e`、#411 `47d599ca1`、#413 `04df9d402`。**未確認**：憑記憶，或只找到二手資料。

源碼偵察由兩個子代理做（Opus／high）：一個讀參考引擎，一個讀公開資料。修訂 2、3 的 Bevy State、Godot 換場景由本卡直接讀。主要行號由本卡抽查過（Unity `GhostSendSystem.cs:813-817`、replicon `lib.rs:566-572`、GYO 的全部行號）。

---

## 0. 用遊戲的例子開頭

房間的「地圖」清單裡，每一項是一個**遠征**（`expedition`，第 6.4 節）：一條照順序的地圖鏈。規格的兩條路徑就是兩個遠征（規格已定，`-map-chain-is-mission`）。

**訓練圖**（只有一張地圖的遠征，不經安全屋）：小林在房間選「訓練圖」，按開始，直接進地圖。地上有槍和子彈，有靶子，死了無限重生。打完撤離或退出，回房間。存檔不讀也不寫：空手進場、不上繳，槍彈只從地上撿（D13 已定 B，推翻 `-save-loadout-d` 的一部分，見第 11 節）。

**Kiriyu 撤離**（遠征：安全屋 → Kiriyu 撤離圖 → 安全屋）：

1. 小林、小王、小陳在房間選「Kiriyu 撤離」與模式（生存或合作），按準備，房主按開始。三個人**連上同一個 Match**，出現在同一間安全屋，看得到彼此走動（規格已定：生存與合作都在同一個安全屋）。
2. 牆邊站著商人。小林按 E 打開商店頁，領了一把射釘槍和 120 發，交易直接寫進他的存檔。角落有倉庫箱，按 E 打開倉庫頁，把一盒子彈從倉庫拖到口袋、把用不到的手雷放回倉庫，同樣寫存檔（倉庫頁能放進、取出，不只是看）。牆上有任務白板（不在本份範圍）。這裡跳下二樓也不扣血：規則是「不受傷」。
3. 三個人都去開了地圖進入點的門（規格已定：「所有人都去開門了，才會一起進入正式地圖」）。門和「全員開門」這個條件是**安全屋地圖裡**的東西；遠征只說「下一張是 Kiriyu 撤離圖」。Match **在同一個程序裡把 World 換成下一張**，連線不斷。三個 Client 跟著換自己的遊戲 World，蓋上 loading，比對地圖之後**上繳「身上」**＝規格的「刪檔」：收據到了，Client 清掉存檔的「身上」（#404 的流程）。全員就緒才開始。選生存的話，可以互相傷害；選合作就不行。這是兩種模式唯一的差別（規格已定）。
4. 小林先走到撤離點（**地圖裡**的物件）。Match 在那一刻把他身上的東西整理成清單送回（#404 的 `CarriedOut`），Client 寫進存檔（使用者已定：撤離時就寫）。接下來看模式（使用者已定，`-early-extract-by-mode`）：
   - **合作**：小林進入等候畫面，看著還在地圖裡的隊友。
   - **生存**：撤離就算小林這一局結束。他離開 Match、離開房間，回到**自己 Client 本機的安全屋**（和單人同一份安全屋），安全屋裡跳出這一局的結算彈框，不等其他人（D18 已定）。要再和隊友玩，回大廳另開房。
5. 地圖裡沒有人了（都撤離，或離場）。遠征的這一段結束，Match 把 World **換回安全屋**（鏈的最後一段）。
   - **合作**：三個人回到 Match 的共用安全屋，各自的畫面跳出這一局的結算彈框（`-settlement-is-popup`）。之後從安全屋再開門，就是下一局（D19 已定 A）。
   - **生存**：每個人在撤離（或死亡）時都已經各自回本機的安全屋，換回來的安全屋沒有人，Match 照「沒人 60 秒就結束」收掉。

這份研究回答兩件事：上面每一步用什麼機制，以及哪些 Engine 已經有、哪些是遊戲的資料與規則。

---

## 1. 前提表

| # | 前提 | 誰定的／出處 | 掛在它上面的結論 |
|---|---|---|---|
| P1 | 安全屋：不會受傷，有商人、任務白板、地圖進入點、倉庫；「不管合作還是生存，都會在這裡。然後所有人都去開門了，才會一起進入正式地圖。」生存與合作在**同一個**安全屋（不做每個 Client 各自的鏡像空間） | 使用者；HANDOFF `v8-arch-gyo2-game-flow-spec-1202`、`-game-flow-spec-shared-and-composable` | 全部；共用安全屋是唯一的安全屋 |
| P2 | 地圖流程照 L4D 的 mission：一條短、不常改、照順序的鏈＝一個「完整地圖」，房間選的就是它；核心規則是「安全屋 → 地圖 → 安全屋」；中間可以串地圖 1、地圖 2，但不是核心；不做分岔、不做通用流程圖。規格的兩條路徑（訓練圖；安全屋 → 正式地圖〔刪檔〕→ 撤離 → 安全屋〔結算、寫檔〕）是兩條鏈 | 使用者；`-map-chain-is-mission`（修正 `-game-flow-spec-shared-and-composable` (2) 的「像 workflow」讀法）、`-game-flow-spec-1202` | 第 6.4 節 |
| P3 | 地圖決定規則；生存與合作用同一張地圖，差別是「能否傷害隊友」，以及（修訂 4）先撤離的人怎麼處理（P15） | 使用者；`-game-flow-spec-1202`、`-game-flow-spec-shared-and-composable`、`-early-extract-by-mode` | 第 5.3、6.4 節；D14 |
| P4 | 空窗期不補（不發預設武器、不做臨時商人）；訓練場怎麼試玩由使用者自己調；整體地圖要重新調整，本卡不改地圖檔。安全屋地圖用使用者給的 Goxel 圖加工，不做自己的灰盒圖 | 使用者；`-safehouse-research-card`、`-safehouse-414-rev4-answers`（D10） | 第 7 節的批次不含臨時來源；第 6 節只寫地圖的資料需求；S1 等這張圖 |
| P5 | World＝場景；換場景＝同一個 Product 換前台 World | 使用者（`-net-connect-target-user`、R1b 選 B）；`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md:24` | 第 3 節：遠征的每一段是一個 World |
| P6 | 單人不連任何伺服器 | 使用者；同上 `:28` | 單人的遠征在 Client 本機跑（D15）；生存撤離後的本機安全屋也是（D18） |
| P7 | 一個 Product 只有一個帶 net 角色的 World | 使用者（net D-3）；`engine/modules/net/include/engine/net/NetService.hpp:103-104` `Bind` | 一個 Match 程序同一時間只在遠征的一段：段與段只能先後換（D12 的起因） |
| P8 | 一個 World 玩一個模式、一張 arena | 遊戲規則（大地圖宣告 15.3、模式配置宣告 3.3）；`games/object_fps_pvp/src/world/PvpWorld.cpp:1004-1008` | 遠征的一段＝一張 arena＋一個模式 |
| P9 | 存檔放在 Client，分「身上」和「倉庫」；聯機進場時上繳、結算時寫回；Match 不留玩家資料。單機：進場讀「身上」、不上繳，死亡與中途退出都不丟 | 使用者 `-save-loadout-rules`；#404。使用者說的「檔案都在服務端和內存裡」指的是「在正式地圖那段時間，物品在 Match 的記憶體裡」，和這一列一致，沒有改動（`-safehouse-d5-a`） | 第 4 節；安全屋裡的交易與倉庫都寫 Client 存檔；D15 的單機存檔規則（第 7 節 S5） |
| P10 | 斷線保留座位；收據之後斷線算意外，`entry` 讓重開的 Client 接回 | 使用者 `-disconnect-keep-seat`、`-keep-seat-*`；#404 第 17 節 | 第 4 節：上繳點決定保留座位從哪裡開始管 |
| P11 | arena 只放地圖類資料，規則放模式配置；`death` 規則掛在模式上，不是地圖；門、撤離點、怪物出生區歸 scene | 使用者 `-arena-rules-split-approved`、`-inventory-i4-q1-q3`（Q3） | 「不受傷」「友傷」是規則（第 5.3 節）；出口放 scene（第 6.4 節，D16） |
| P12 | 對話與商店是兩個系統；台本最多發「打開商店」 | 使用者 `-dialogue-not-shop` | 第 5.2 節商人 |
| P13 | Gateway 是 Match 以外所有事情的入口；遊戲的 UDP 直連 Match | 使用者 `-game-flow-and-gateway`、`-direct-connect-and-kick-old` | 第 3.3 節：選 A1 時 Gateway 的協議不變；D17 |
| P14 | 原型階段不考慮防作弊；已知縫要寫明。I4 不加交出閘門（Q2 選 B） | 使用者（#404 P14）；`-inventory-i4-q1-q3` | 商人與倉庫改的是 Client 存檔，作弊風險照舊接受 |
| P15 | 合作：活著的人全部撤離才結算；生存：撤離立刻結算。先撤離的人：合作等著；生存撤離就算這個玩家結束，回自己的 Client，撤離時就寫檔、不等其他人 | 使用者 `-game-flow-and-gateway`、`-early-extract-by-mode` | D11、D12（已定）；第 4.2 節；D18、D19 |
| P16 | Engine 只提供機制，Product 的詞不進 Engine；ECS 以 Bevy 為主參考 | AGENTS §1 | 第 6.4 節：遠征是遊戲的資料，Engine 只給換 World 的機制 |
| P17 | 結算的展示只是玩家在自己 Client 上、安全屋裡的一個彈框，不是流程節點或獨立畫面；重點是後台流程 | 使用者 `-settlement-is-popup` | 第 4.2 節；D18；S2 的結算 |
| P18 | 房間保留，當成最簡單的組隊方式；不做配對；原型不擴充房間 | 使用者 `-room-minimal-no-matchmaking` | D19 A；D18 的「再和隊友玩＝回大廳另開房」 |
| P19 | 先做核心：訓練圖（測基本功能）→ 安全屋（測互動）；正式地圖往後放，和怪物、AI、掉落、解謎一起做 | 使用者 `-core-first-training-safehouse` | 第 7 節分成兩期 |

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

規格的路徑（全隊在安全屋 → 一起出發 → 撤離後回安全屋結算；依模式：合作全隊回 Match 的安全屋，生存各自回本機的安全屋）正是第 1 點的 DRG 型；鏈的資料形狀照第 7 點的 L4D。使用者定「生存也在同一間」之後，第 2 點的 Tarkov 型（每個人自己的準備場景）不再採用。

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
- **一個程序同時只跑一個 net World**（P7；lightyear 也一樣）：先撤離的人不能同時在安全屋、隊友還在地圖。這用遊戲規則處理：合作等著、生存回自己 Client 本機的安全屋（D12、D18，使用者已定）。

---

## 3. 第 1 題：World 與連線怎麼切

### 3.1 結論

| 遠征（例子） | 安全屋 | 在哪裡跑 | 狀態 |
|---|---|---|---|
| 訓練圖（一段） | 不經安全屋 | 照現在：房間 → `MultiGame`（或單人的 `SoloGame`） | **規格已定**（`-game-flow-spec-1202`） |
| 安全屋 → 對戰地圖 → 安全屋（多人，生存與合作） | **共用安全屋**：全隊在同一個 Match 上 | 房間開始時分配的那個 Match；段與段都在同一個程序換 World（A1） | **規格已定**：都在同一個安全屋（`-game-flow-spec-shared-and-composable`）；A1 已定（D2） |
| 同上（單人） | 單人的遠征（同一份資料，在 Client 本機跑） | Client 本機的 `Solo` 槽，Local 端，沒有 net（P6） | D15 已定 A |
| 生存撤離之後 | 自己 Client 本機的安全屋（和單人同一份） | Client 本機的 `Solo` 槽（第 11.2 節） | D18 已定 |

遠征本身是資料（第 6.4 節）。本節講的是「遠征的一段換到下一段」在 World 與連線上怎麼做。

### 3.2 私人安全屋：比過、沒選

修訂 0、1 比過一個做法：生存的每個玩家各自一間私人安全屋，在 Client 本機的 `Solo` 槽跑（Tarkov 型，第 2.1 節第 2 點），開門時才 GET 房間、連 Match。

**沒選**。使用者 2026-12-02：「都放在一起好了，要不然，我還得做client各自的鏡像空間。」（`-game-flow-spec-shared-and-composable`）。其他代價本來也存在：

- 「所有人都去開門了，才會一起進入」在各自的私人安全屋之間做不到，只能靠 Match 的開始條件近似（原 D8）。
- 先撤離的生存玩家要斷開 Match、回本機，下一輪再重連和隊友會合。
- 多一條流程和一套連線時點要維護。

**單人**不是「各自的鏡像空間」：單人本來就只有一個本機的 World（遊戲流程宣告 3.3 的 Local 端）。單人照同一份遠征、在本機跑（D15 已定 A）。

**生存撤離後的本機安全屋**（D18 已定）也不是這裡沒選的做法：出發前全隊仍在共用安全屋；撤離後回的本機安全屋就是單人本來就有的那一份（同一份 arena、scene、模式），不多做資料或畫面。使用者否決的是「出發前每個 Client 各自一間」。

### 3.3 安全屋 ↔ 地圖：三個做法

遠征會「安全屋 → 地圖 → 安全屋」，然後從安全屋再出發一次。三個做法都要能做到。

| | 做法 | 好處 | 代價 | 參考 |
|---|---|---|---|---|
| **A1（已定，D2）** | **同一個 Match 程序換 World**：房間開始時 Match 進遠征的第一段；這一段結束（第 6.4 節：地圖裡的出口說的）→ Match 在自己的主迴圈的兩幀之間 `ReplaceWorld("Game")`，`build` 讀下一段的 arena 與模式 | Engine 已有世代機制，連線不斷、全隊自然一起走（不必協調全員重連）；Gateway 的外部協議 v1 不變；`matchId`、`Seats`、admission 都在 Product 一層，換 World 時留著（`match_main.cpp:324`、`:335`）；Client 端已經有「Match 換了 arena 就照它重建遊戲 World、沿用同一個 connect」的路（`ClientWorld.cpp:1858-1866`）；**每一段的切換都是同一個動作**，和 DRG 的 Rig ↔ 任務、L4D 的換章同形 | 一隊一個程序，整條遠征都佔著它（本來就是這樣）；Match 的主迴圈多一個換 World 的地方（作者層，`match_main.cpp:383-435` 是產品自己的迴圈）；先撤離的人不能同時回 Match 的安全屋（P7）：合作等候、生存回本機的安全屋（D12、D18）；**PvP 的 Match World 換掉之後，各部分是否都正常，還沒有實際跑過**（第 10 節） | DRG、Helldivers、L4D（同一個 session 換關）；Unreal `ServerTravel`；Unity「連線保留、退出 in-game」 |
| A2 | **每一段一個 Match 程序**：每次換段，Gateway 分配下一個 Match、給每個成員新的 connect | 程序隔離；先撤離的人可以馬上回安全屋 | 每一段都要分配、全員換連線；Gateway 的房間要知道遠征走到哪、connect 中途會換：外部協議要升版，Go 的 rooms／matches 要改；全員重連時有人失敗要另寫規則 | Destiny（社交空間和任務分開）；lightyear 範例的換線 |
| A3 | **同一個 World 多塊區域**：每張地圖都多一塊安全屋區域，換段＝傳送 | 不換 World、不換連線 | 違反 P8、P11：安全屋要併進每一張地圖；「不受傷」變成區域規則；遠征要串不同的 arena 時做不到 | Fortnite 的出生島（**未確認**） |

**A1 的理由**（使用者照建議選了 A1）：第 2.1 節第 1 點（合作遊戲都是同一個 session 換關，任務結束回準備場景），加上第 2.2 節（Engine 已有同形的機制），而且 Gateway 不用改。A1 唯一的缺點是先撤離的人去哪，已用依模式的遊戲規則處理（D12、D18）。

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
| 多人 | 房間 started → `MultiGame` → 撤離回大廳 | 房間 started → `MultiGame`（遠征的第一段）→ 每次 `ServerWorldReplaced` → `MultiGame`（下一段）；撤離後依模式：合作進等候、跟著換回 Match 的安全屋；生存關掉連線、送房間 `leave`，換到 `Solo` 槽的本機安全屋（D18）；結算在安全屋裡用彈框顯示（P17）；離開 → 回大廳。訓練圖是只有一段的遠征，行為和現在相同 |
| 單人 | 房間 → `SoloGame` → 撤離回單人房 | D15 A：`Solo` 槽在本機照同一份遠征走（段與段之間換 `Solo` 槽的 World），存檔照單機規則（第 7 節 S5） |
| 離開 | 撤退、中止回房間或大廳 | 安全屋裡的「離開」回大廳（安全屋裡什麼都沒交出去，不算死亡）；正式地圖裡的中途離開照 #404（＝死亡） |
| 讀檔 | 按開始時 `ReadSave` | 進安全屋時讀一次給畫面顯示；**上繳「身上」時再讀一次**（安全屋裡改過存檔） |
| 房間畫面的「商人／準備中」面板 | `pvp_room.json` 的 `merchant` 面板 | 拿掉（商人在安全屋）；任務面板也搬去安全屋的任務白板（不在本份） |
| 跳轉表（3.7） | 場景之間換 World | 加「跟著 Match 換段」與「等候（合作）」兩列（都在 `MultiGame` 之內），以及「生存撤離 → 本機安全屋」（`MultiGame` → `SoloGame` 的安全屋段） |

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
- **Client 的進場清單**：#404 第 6.3 節 Client 第 1 點，`EntryCarried` 只從上一個 `MultiGame` 帶過來。安全屋 World 沒有上繳，所以沒有 `EntryCarried`；到地圖 World 時 `ReadSave`、取新的 `request`：讀到的是安全屋裡改過的存檔。合作的第二輪出發也一樣（上一輪的 `EntryCarried` 在 `CarriedOut` 後丟掉）。生存的人撤離後已經離開這個 Match（D12），在同一個 Match 裡沒有第二輪。
- **`entry`**：在地圖 World 上繳前寫，收到 `CarriedOut` 寫完後清（#404 第 17.3 節）。安全屋段沒有 `entry`（第 10 節列安全屋段當掉重開的待定）。
- **`matchId`**：A1 是同一個程序，換 World 時 `matchId` 不變。#404 的「上繳前比對 `matchId`」照常成立；合作的第二輪出發的上繳用新的 `request`，Match 照「U 已結算、新的 R′」那一列看（#404 第 6.3 節的表）：**那一列現在是拒絕**，要改成「回到不收『身上』的一段之後，下一次進收『身上』的一段可以再上繳」（第 8 節 #404 一列）。
- **斷線保留座位**：地圖 World 照 #406。安全屋 World 的 `seat` 表推薦照常保留，讓隊友短斷線回來還在安全屋（存檔不受影響）。
- **單機**（D15 已定 A，存檔照單機規則）：讀檔時點從「房間按開始」移到「進收『身上』的一段時」（#404 第 6.2 節第 1 點，`SoloScreen.cpp:48` 一帶）；不上繳，死亡與中途退出都不丟（P9）。和聯機的差別列在第 7 節 S5。

### 4.2 寫回：撤離 → 安全屋（結算、寫檔）

規格的路徑是「撤離 → 安全屋（結算、寫檔）」；原本的流程（和本份修訂 0）是撤離後直接結算。#404 的設計是：撤離那一刻（`EndRound`）Match 送 `CarriedOut`，Client 收到就寫檔（#404 第 6.5 節）。撤離點是地圖裡的物件（第 6.4 節），走到它就是「這個玩家這一局結束」。兩者怎麼對齊是 **D11**（已定 A）：

| | 寫檔的時點 | 好處 | 代價 |
|---|---|---|---|
| **A（已定）** | **撤離那一刻寫**（撤離點觸發 `EndRound`，#404 照舊）；之後在安全屋裡用**彈框**顯示這一局的結算（P17）：合作在 Match 的安全屋，生存在本機的安全屋（D18） | #404 不用改；Match 不必替已撤離的人保管結果（P9）；撤離之後、回安全屋之前當機，東西已經在存檔裡 | 「寫檔」比玩家看到結算早一步（玩家感受不到差別） |
| B | 回到安全屋時才寫：Match 保管已撤離者的結果，換回安全屋時才送 `CarriedOut` | 字面上和規格的順序一樣 | Match 要保管結果（P9「不留玩家資料」要另外解釋）；撤離後、換回安全屋前當機或斷線，東西靠 `entry`＋重送才拿得回，#404 第 17.5 節的重送要延到換回之後；合作要等全隊，結果可能保管很久 |

**已定 A**（使用者 2026-12-02：「檔在撤離時就直接寫入了不必等大家」，`-early-extract-by-mode`）。規格要的玩家體驗順序（撤離 → 看到結算 → 存檔已經是新的）A 做得到；B 只是把寫檔延後，換來更長的遺失窗口。#404 的 G1 寫過「`EndRound` 由帶來『這局結束』的那一批寫」：那一批就是撤離點的批（S2），寫的人是撤離點的 System。

**先撤離的人去哪（D12，使用者已定：依模式）**：P7 下，一個 Match 程序同時只跑一個 World；地圖 World 還有人時，不能先換回安全屋。使用者：「先撤離的人要等多久這個問題看模式，如果合作的跑路就讓他等著，如果生存這是直接算結束了可以放回自己的client（檔在撤離時就直接寫入了不必等大家）」（`-early-extract-by-mode`）。

| 模式 | 撤離時 | 之後 | 這一段什麼時候結束 |
|---|---|---|---|
| **合作** | 寫檔（D11 已定） | 留在連線上，進**等候畫面**，看著還在地圖裡的隊友；地圖裡沒人了，全隊一起換回安全屋 | 地圖裡沒有在玩的人（都撤離或離場）。合作「活著的人全部撤離才結算」（P15）本來就要等 |
| **生存** | 寫檔（D11 已定） | **這個玩家這一局結束**：Match 把他從 World 拿掉（#404 `SettleRounds` 本來就這樣做），Client 關掉連線、送房間 `leave`，換到自己 Client 本機的安全屋，結算是那裡的彈框（D18 已定，第 11.2 節） | 地圖裡沒有在玩的人。生存的人不會回到 Match 的安全屋；最後一個人走了之後，Match 換到下一段也沒有人，照「沒人 60 秒就結束」收掉（交接說明第 4 節） |

- **做成模式的規則，不寫死在遠征裡**：#404 的模式規則表 `result`（`{version, write_back}`）多一個欄位，例如 `after_extract`：`"wait"`（合作）／`"leave"`（生存）。遠征的資料不知道模式是哪一種；同一個遠征給合作選就等、給生存選就走。兩個值兩端一致，進 `rulesDigest`。
- 生存的 `"leave"` 和 #404 現在寫的行為只差落點（收到 `CarriedOut` → 寫檔 → 離開這一局；落點從大廳改成本機的安全屋，D18）；合作的 `"wait"` 是新的那一條。
- 死亡也進結算（`-inventory-settlement`：死亡帶出的是空的）。死亡的人是不是照同一個欄位（合作的死者等候觀戰、生存的死者回本機的安全屋），S2 定；照同一個欄位最少規則。
- 「等候畫面裡看隊友」要 Match 把地圖 World 的東西繼續送給已撤離的合作玩家：他們的 Peer 還在、沒有控制的角色，可見性照遊戲的規則（`PeerVisibility`）。用現有機制，不改 Engine。
- 等候的代價：一隊裡有人一直不撤離，其他人一直等。要不要有一段的時間上限，或「等候中可以先離開回大廳」（東西已經寫檔，不算死亡），S2 定。

**比過、沒選：一個 Match 同時開安全屋和地圖兩個 World**，讓先撤離的人先回安全屋、其他人還在地圖。不需要：合作本來就要等、生存回自己的 Client（`-early-extract-by-mode`）。而且這要一個 Product 有兩個帶 net 角色的 World，違反 P7（net D-3，`NetService.hpp:103-104`），是 net 的大改動。

**先撤離的人斷開 Match、回本機的安全屋：依模式**（修訂 4 寫成「比過、沒選」，修訂 5 改）。
- 合作：不採，合作本來就要等全隊（P15）。
- 生存：採（D18 已定）。本機的安全屋就是單人那一份，不是另做的鏡像空間（第 3.2 節）。

---

## 5. 第 3、4 題：安全屋裡的東西與「無法受傷」

### 5.1 倉庫：容器還是介面

| | 做法 | 對 I4 |
|---|---|---|
| **A（已定，D4）** | **介面**：場景裡放一個倉庫箱（scene 物件），按 E 打開倉庫頁（Frame 的頁面，`state_machine`）。頁面直接編輯 Client 存檔的「身上」與「倉庫」：**能放進、取出**（身上 ↔ 倉庫兩個方向），不是只看的展示 | S4′ 不多一種 holder；S7′ 的倉庫照 I4 現在的寫法（一件可帶 `contents`，格子等 I5） |
| B | **World 裡的容器**：倉庫是一個 holder，進安全屋時把整個倉庫上傳給 Match | S4′ 多一種「倉庫」holder；S7′ 的倉庫要改成帶格名的樹；倉庫進 wire；上繳時點規格已定 A，所以 B 要另外把倉庫上傳 |

使用者選 A：「這個應該是界面，可以存取物品。而不是單純的展示。」（`-safehouse-414-rev4-answers`）。A 跟著第 4.1 節的 A 走（規格已定）：倉庫和「身上」都還在存檔裡，用 World 的容器去編輯存檔，等於多一條「存檔 ↔ World」的路。成熟遊戲的倉庫也幾乎都是 UI（第 2.1 節第 4 點）。

- 「身上 ↔ 倉庫」搬東西就是 #404 第 6.9 節留給之後的「整備畫面」，入口改成安全屋裡的倉庫箱。
- 拖放的畫法可以和 I4-ui 的背包畫面共用元件；資料的來源不同（存檔，不是 World 的 `ItemIn`）。
- 放進、取出的規則：放得下嗎照 I1 的格與 I2 的 `PlanPickup`；寫存檔的時機是每次搬動（安全屋裡什麼都沒上繳，搬動只改 Client 存檔）。
- Match 的共用安全屋、單人與生存撤離後的本機安全屋，都是同一個倉庫頁（Local 端與 `Sim` 都只改 Client 存檔）。

### 5.2 商人：World 裡的 NPC

- 商人是安全屋 scene 裡的物件（新的玩法組 `merchants`；`data`＝商人 id、位置、朝向）。玩家看著它按 E，和 I2 的門、撿起同一套 `Interactable`。
- **打開商店頁不是權威的狀態變化**，所以不經 Match。Client 本來就在 `Sim`／`Solo` World 算「現在看著哪個可互動物件」（`FocusInteraction`，`InteractionView.cpp:50`，用的是和 Match 同一個 `FindInteraction`）。焦點是商人時按 E，Frame 送頁面請求「打開商店」。這是 #411 C1 的同一個請求，只是入口從房間面板換成 E。單人（Local 端）也走同一條路。
- **交易**：照 #411 B1，給的東西進存檔的「身上」，放不下的進倉庫。聯機的交易**不經 Match 權威**（D5 已定 A）：第 4.1 節 A 之下，交易改的是 Client 存檔（P9、P14）。玩家之間沒有交易系統，只靠丟下和撿起，而且只在正式地圖裡（安全屋沒有物品實體，D6 A）。
- **對話與商店分開**（P12）：商人 NPC 的對話（之後的 Ink）最多發「打開商店」，和 E 的入口是同一個請求。商品是商人的資料檔（#411 的 `merchants/…/merchant.json`），和 scene 分開：scene 只說「這裡站著商人 X」。
- 任務白板也會是安全屋 scene 的物件、按 E 打開頁面，入口同一套；任務系統本身不在本份（第 12 節）。

### 5.3 「無法受傷」與「能否傷害隊友」：都是這一段的模式的規則

規格寫「安全屋：不會受傷」，也寫「地圖決定規則」（P3）、「生存與合作的差別只剩能否傷害隊友」。在現在的資料形狀下（P11：規則放模式配置），使用者照建議選了 A（D14）：

| | 做法 | 判定 |
|---|---|---|
| **A（已定，D14）** | **遠征的每一段把一張 arena 和一個模式綁在一起**；「不受傷」「友傷」是那個模式選的規則表的值 | 照 P11；模式配置本來就是「用資料決定這一場掛哪些系統、用哪張規則表」。安全屋那一段的模式開 `interaction`、`merchants`、`stash`、`deploy` 玩法組，關 `pickups`、`targets`。遠征把地圖和模式綁在一起＝「地圖決定規則」（D14 A，第 6.4 節） |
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
| 地圖本體、範圍、`floor`、`kill_height` | arena 檔 v5（`maps/<id>.json`）、地圖資產 | 照現有格式。地圖本體用使用者給的 Goxel 圖加工（D10 已定）：`gyo_voxel_map_editor import-gox`（`tools/voxel_map_editor/src/Main.cpp:228`，`GoxImport.hpp`：可見圖層合成格子，標記用的圖層用 `--exclude-layer` 排除）→ 烘成地圖資產 → 寫 arena 檔。匯入已經有，大地圖線用過同一條路（`v8-arch-gyo2-big-map-source` 的 (c)） |
| 出生點 | arena 的 `spawns` | 和房間的容量一樣多（例 4 個），而且彼此靠近（生存與合作都在一起） |
| 商人 | scene 的新組 `merchants`（`objects[].data`：商人 id，對到 `merchants/merchants.json`） | 模式開了 `merchants` 才放（scene 格式第 5 節） |
| 倉庫箱 | scene 的新組 `stash`（`data`：可以是空物件；位置、外觀） | 同上 |
| 地圖進入點（門） | scene 的新組 `deploy`（`data`：門的位置、互動範圍） | 「所有人都開了門」＝這一段結束（第 6.4 節，D16 A）。規格已定 |
| 任務白板 | scene 的新組（任務那一批定） | 不在本份 |
| 結算彈框 | 不需要場景資料（安全屋裡的 UI 彈框，P17） | 合作回到 Match 的安全屋時、生存到本機的安全屋時跳出 |
| scene 物件的 id | scene 格式第 3 節的手寫分配約定 | 新組的起點由 S1 定（例：商人 301 起、倉庫 401 起、門 501 起） |

正式地圖（撤離圖）要的**撤離點**：scene 的新組（例 `extracts`，`data`：位置、範圍）。走到它＝這個玩家結算（D11）；地圖裡沒有在玩的人＝這一段結束。S2 定欄位。

同一份安全屋（arena、scene、模式）用在三個地方：Match 的共用安全屋（`Sim`）、單人的安全屋（`Solo`）、生存撤離後的本機安全屋（`Solo`，D18）。`spawns` 至少要有房間容量那麼多；單人只用第一個。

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
- **進場收不收「身上」**：模式規則表的一種（例 `entry` 表 `{version, carried: false}`），兩端照它，進 `rulesDigest`。安全屋 World 不收，正式地圖 World 收。這取代 #404 的程序選項 `waitForHandIn`。D13 已定 B（訓練圖不讀也不寫存檔），訓練圖的模式也填 `carried: false`，同一個欄位。
- `carried: true` 只說「這一段收『身上』」；怎麼收由端決定，不由模式決定：聯機經上繳，單機在本機讀（P9）。所以同一個模式檔單人、多人都能用。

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
| **A（已定，D16）** | **照 L4D 拆**：出口點與觸發條件放在地圖裡（scene 的玩法組：安全屋的 `deploy` 門、撤離圖的 `extracts` 撤離點），遠征只照順序列 arena 與模式 | 出口的位置和條件綁在地形上（門在哪、撤離點在哪），本來就屬 scene（P11：門、撤離點歸 scene，`-arena-rules-split-approved`）；同一張 arena 放進不同遠征時，出口跟著地圖走，不用每條鏈各寫一次；遠征的檔變得很小（使用者：短、不常改）；「地圖決定規則」的讀法也一致 | 一張地圖的出口只有一種意思：「下一段」。要分岔（同一個門通往兩個地方）做不到——使用者已說不做分岔 |
| B | 條件寫在遠征的每一段之間（修訂 2 的「轉場」） | 同一張地圖在不同遠征裡可以有不同的出口條件 | 條件要指到地圖裡的物件（門的名字、撤離點），資料分兩處、容易對不上；為了不需要的彈性多一層格式 |

A（使用者照建議選了 A）：使用者說鏈短、不常改、不做分岔，B 的彈性用不到。出口的**種類**由遊戲程式認得（照模式 `sets` 的做法：模式開了那個玩法組，scene 裡那一組的物件才放、才判），資料只給位置與參數。

**每一種出口做什麼**（遊戲的規則，由引入它的批定）：

| 出口（scene 的組） | 誰觸發 | 結果 |
|---|---|---|
| `deploy`（安全屋的門） | 所有在玩的人都開了門 | 這一段結束 → Match 換到下一段（規格已定） |
| `extracts`（撤離點） | 一個玩家走到 | 那個玩家結算（`EndRound` → `CarriedOut`，D11 已定），之後照模式的 `result.after_extract`：合作進等候、生存回自己 Client 本機的安全屋（D12、D18 已定） |
| （同一段的結束條件） | 這一段裡沒有在玩的人（都撤離或離場） | 這一段結束 → 下一段 |

#### 6.4.4 遠征的資料形狀（提案，細節由遠征批定）

**名字**：`expedition`（遠征），不用 L4D 的 `mission`。理由：規格裡的「任務」（任務白板、「可以執行任務」）之後是另一個系統，英文自然會叫 mission／quest，兩個概念不能共用一個詞（AGENTS §1 第 6 條：名字是概念的 tag）。master 留下過一個 `campaign` 的殘留（`games/object_fps_pvp/docs/porting-inventory.zh-Hant.md:18`），也避開。卡片自判，可以推翻（第 11.4 節）。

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
| `after_last` | 最後一段結束之後：`first`＝回到第一段（「安全屋 → 地圖 → 安全屋」的回程，並且可以再出發）、`leave`＝離開（回大廳）。核心規則「安全屋 → 地圖 → 安全屋」就是 `[安全屋, 地圖]`＋`first`。依模式：合作的人跟著回到第一段；生存的人在撤離或死亡時已經各自離開，回到第一段時 World 沒有人，Match 照「沒人 60 秒」收掉 |
| 中間串地圖 1、地圖 2 | `[安全屋, 地圖 1, 地圖 2]`＋`first`：地圖 1 的出口要是「全員到某處」那一種（像 L4D 的終點安全室），不是撤離點。**非核心**，見下面的限界 |

讀取失敗（照模式與 scene 的寫法，錯誤寫出是哪個檔、哪一欄）：段的 arena 或模式沒安裝、`legs` 是空的、`after_last` 不認得、`Plays` 不成立。

**誰跑遠征**：

- **Match**：Product 一層的 `ExpeditionProgress`（像 `Seats`，換 World 時留著；`match_main.cpp:324`）記著現在是第幾段。各段 World 的 `build` 讀它（像 Client 的 `ScreenDirector`，O-15）。這一段結束由 World 裡的遊戲 System 判（第 6.4.3 節），結果寫成一個 Resource；`match_main` 的主迴圈在兩幀之間讀它，換到下一段（`ReplaceWorld`）。matches 起 Match 時帶 `--expedition`（取代 `--arena`；`local.go:66`）。
- **單人**（D15 A）：Client 的 `Solo` 槽用同一個 `ExpeditionProgress`，換 World 用 `betweenFrames`。生存撤離後的本機安全屋（D18）也是這條路：`ExpeditionProgress` 從安全屋那一段開始。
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

使用者定了先後（P19，`-core-first-training-safehouse`）：「先做核心，訓練圖（用於測試基本的功能），安全屋（用於測試交互），正式地圖（這個可以往後放一些，主要是，和怪物、AI、掉落、解謎一起處理最好）」。所以分兩期：

- **第一期（核心）**：訓練圖不存檔（D13 B）；安全屋做成**能單獨進去、測互動的一段**（S1、S3 商人、S4 倉庫頁）。
- **第二期（正式地圖）**：安全屋 → 正式地圖的換 World（S0）、遠征的多段（E2）、撤離與回程（S2）、單人的多段與存檔（S5）。和 #412 怪物 AI、掉落、解謎一起排。

D9 被規格推翻（對戰地圖一律經過安全屋，共用安全屋是主線）。修訂 3 把修訂 2 的「流程資料 F」縮成「遠征資料 E」；修訂 5 照 P19 把 E 拆成 E1（第一期：格式、房間選遠征、只跑一段）與 E2（第二期：換到下一段）。

### 7.1 樹狀總覽

```text
準備階段：安全屋（研究：本份）
├─ 第一期 核心：訓練圖 → 安全屋（測互動）
│  ├─ T  training-no-save  high｜entry 規則（取代 waitForHandIn）；訓練圖 carried:false：空手進場、不讀不寫存檔（D13 B）
│  ├─ E1 expedition        high｜遠征的格式與讀取、房間與單人房的「地圖」改成遠征、Match／Solo 只跑第一段；現有地圖寫成一段的遠征（行為不變）＋安全屋一段的遠征
│  ├─ S1 safehouse-base    high｜安全屋模式與安裝清單、不受傷與友傷欄、scene 組 merchants／stash／deploy、「全員開門」結束一段（第一期＝回大廳）、加工使用者的 Goxel 圖（D10）
│  ├─ S3 merchant（#411 重寫）high｜商人 NPC：E → 商店頁、寫存檔（D5 A：不經 Match）
│  └─ S4 stash-ui          high｜倉庫頁：E → 倉庫頁、身上 ↔ 倉庫放進取出、寫存檔（D4 A）
└─ 第二期 正式地圖（和 #412 怪物 AI、掉落、解謎一起排）
   ├─ S0 safehouse-spike   high｜試做：PvP 的 Match 在同一程序換 Game World 去程與回程、連線保留、Client 跟著換（測試，不出貨）
   ├─ E2 expedition-legs   high｜ExpeditionProgress 換到下一段、after_last first、安全屋的門改成「下一段」、Client 跟隨 ServerWorldReplaced
   ├─ S5 solo-expedition   high｜單人照同一份遠征走多段，存檔照單機規則；生存撤離後的本機安全屋的入口（D18）
   └─ S2 safehouse-loop    high｜extracts 撤離點、依模式的撤離後（合作等候／生存回本機安全屋＋送 leave）、結算彈框、「沒人了」結束一段、第二輪上繳
```

```text
先後
  第一期
    #404 合併 ─ T ─┐
    E1 ────────────┴─ S1 ─┬─ S3
                          └─ S4（S3、S4 可以並行）
    E1 不碰 #404 的檔，可以和 #404、T 並行
  第二期
    S0 ─ E2 ─ S5 ─ S2
    S0 只用到 gyo2 現有的 net 與 PvP World，什麼時候開都可以；S2 要等 S5（生存的落點是 Solo 槽的安全屋）
```

**E1 為什麼放第一期**（主會話交卡片照依賴判）：安全屋單獨一段時，房間要選得到它。不做 E1 的話，只能把安全屋模式列進 `modes.json`、把安全屋 arena 列進房間的地圖清單，讓房間直接選「安全屋模式＋安全屋 arena」。這是一條第二期就要拆掉的臨時路，而且會把安全屋列成大廳可選的模式（第 6.2 節特意分開放）。使用者說過不用臨時做法（`-weapon-data-b`）。E1 只做格式與「房間選遠征、跑第一段」，換段留給 E2，所以不需要 S0。

### 7.2 第一期做完後能玩到什麼、測到什麼

| | 能玩到 | 測到（自動測試＋實機） | 還測不到（第二期） |
|---|---|---|---|
| **訓練圖**（一段的遠征，單人與多人） | 照現在：移動、跳、射擊、撿地上的槍和子彈（I2）、靶子、無限重生、換槍（#384）；撤離或退出回房間 | 基本功能照舊（核心 PvP 與訓練的既有測試照過）；**存檔不讀不寫**：進場前後存檔的內容相同（T 的外部測試）；空手進場、不上繳（Match 不等收據就入座） | — |
| **安全屋**（一段的遠征，單人與多人） | 房間選「安全屋」，全隊出現在同一間安全屋、看得到彼此走動；從二樓跳下不扣血；看著商人按 E 打開商店頁，領射釘槍＋120 發；看著倉庫箱按 E 打開倉庫頁，把東西在身上與倉庫之間放進、取出；所有人都開了門 → 回大廳（單人回單人房）；中途「離開」→ 回大廳，什麼都不丟 | 互動：焦點（`FocusInteraction`）、E 打開頁面、商店與倉庫寫進存檔的「身上」與「倉庫」、存檔重開後還在；規則：不受傷（落下、拳頭）；「全員開門」的計數（有人斷線、有人離開時怎麼算）；安全屋裡斷線（保留座位，存檔不受影響）；單人與多人是同一個倉庫頁、商店頁 | 上繳進正式地圖、撤離、結算彈框、合作等候、生存回本機安全屋（D18）、換段、第二輪；友傷欄寫在 S1，實際打隊友要等正式地圖的模式 |

- 第一期在安全屋拿到的東西，留在存檔裡、在倉庫頁看得到；訓練圖不讀存檔（D13 B），所以第一期沒有地方帶進去用。現有的核心 PvP 那一段照 #404 會上繳「身上」；核心 PvP 在 E1 之後留在遠征清單裡，做成一段的遠征（第 11.6 節）。
- 任務白板（P19 列進安全屋的互動）不在本份（第 12 節）；它的入口和商人、倉庫箱同一套（scene 物件＋E），S1 的 scene 組做法可以直接加一組。
- 第一期的門不換 World：一段的安全屋遠征 `after_last: leave`，「全員開門」→ 這一段結束 → 全隊離開。第二期 E2 只把「結束之後」從離開改成下一段，門與計數不用重寫。

### 7.3 各批

粗估是寫本份時的參考，不是承諾；各批的宣告重估。文件（遊戲流程宣告、Gateway 交接說明、scene 格式、模式配置宣告）併進動到它的那一批，不另開 PR。模型／檔位的寫法：實作、審查、檢證；最後一個是純粹 Code Review。

**第一期**

| 批 | 範圍 | 不碰 | 依賴 | 上段／下段（根據） | 模型／檔位 | 粗估 |
|---|---|---|---|---|---|---|
| **T** `v8-product-training-no-save` | 模式規則表 `entry`（`{version, carried}`，進 `rulesDigest`）取代 #404 的程序選項 `waitForHandIn`；訓練圖的模式填 `carried: false`：空手進場、不上繳、不寫回（D13 B）；**拿掉 #404 的訓練圖上繳與還原**（#404 照當時已核准的 `-save-loadout-d` 做的那段，第 11.6 節）。判定：訓練圖進場前後存檔內容相同；Match 不等收據就入座；#404 的訓練圖還原路徑不再存在 | 安全屋；遠征 | #404 合併 | **上段**：資料格式（規則表）、存檔流程 | Opus／high；Opus／high；Opus／high；Fable／high | 4～6 h |
| **E1** `v8-product-expedition` | 第 6.4.4 節：`expeditions/` 的格式與讀取（多段的檔也照格式檢查，每種錯誤一案）；房間與單人房的「地圖」清單改成遠征（rooms 服務的清單來源、matches 帶 `--expedition`、Client 房間畫面）；Match 與 `Solo` 槽只跑第一段，`after_last: leave`；現有地圖改成一段的遠征，**行為不變**（核心 PvP 與訓練的既有測試照過）；核心 PvP 也做成一段的遠征、和訓練圖同一個形狀，不留特例路徑（第 11.6 節）；加一段的安全屋遠征（S1 才有內容）。換段不在這一批 | 換到下一段；安全屋的模式與 scene 組；結算 | 無（不碰 #404 的檔） | **上段**：新的資料格式、Gateway 欄位的意思 | 同上 | 6～9 h |
| **S1** `-safehouse-base` | 第 5.3、6.1、6.2 節：安全屋模式、`modes/safehouses.json`、`damage` 的不受傷與友傷欄、安全屋用 `entry` 的 `carried: false`、scene 新組的讀檔與放置（`merchants`、`stash`、`deploy`）、「全員開門」結束一段（第一期：照 `after_last: leave` 回大廳）；**加工使用者的 Goxel 圖**（D10：`import-gox` → 烘焙 → arena 檔；出生點、商人、倉庫箱、門照圖放） | 撤離點與回程；商店與倉庫的頁面 | E1；T；使用者的 Goxel 圖（圖到之前可以先用初稿） | **上段**：資料格式（模式、scene 組、規則表） | 同上 | 12～16 h（灰盒改成加工 Goxel 圖；匯入工具已有，估時不變） |
| **S3** `v8-arch-gyo2-merchant`（#411 重寫） | 第 5.2 節：`merchants` 組的互動、E → 商店頁；#411 的資料檔、B1、C1、D1 照原樣；單人與多人的安全屋都能用 | Match、net | S1（D5 已定 A：買賣不經 Match，直接改 Client 存檔） | **上段**：新資料格式、改 Client 存檔（照 #411 原本的判斷） | 同上 | 10～13 h |
| **S4** `-stash-ui` | 第 5.1 節 A：倉庫頁、身上 ↔ 倉庫的放進與取出（放得下嗎：照 I1 的格與 I2 的 `PlanPickup`）、每次搬動寫存檔 | World 的 `ItemIn` | S1；I4-data 先合的話照樹形寫 | **上段**：改 Client 存檔（存檔格式的用法） | 同上 | 10～14 h |

**第二期**

| 批 | 範圍 | 不碰 | 依賴 | 上段／下段（根據） | 模型／檔位 | 粗估 |
|---|---|---|---|---|---|---|
| **S0** `v8-product-safehouse-spike` | 測試：Match 的 World 換兩次（A → B → A），檢查 Peer 重建、`Seats` 的計數、admission、`MatchInfo` 換新、`matchId` 不變、Client 用同一條連線換 World、世代通知與 `SpawnWithId` 的拒絕計數、換段時的讀圖時間 | 出貨的流程與資料 | 無 | **上段**：協議（世代）、Architecture 的判斷（A1 實際成立與否） | 同上 | 6～10 h |
| **E2** `-expedition-legs` | `ExpeditionProgress`；「這一段結束」的 Resource 與 `match_main` 兩幀之間換到下一段；`after_last: first`；安全屋的門從「離開」改成「下一段」；Client 跟隨 `ServerWorldReplaced`、loading 與 `Waiting` | 撤離點；結算 | S0、E1、S1 | **上段**：Match 的流程、網路流程 | 同上 | 4～6 h |
| **S5** `-solo-expedition` | 單人的 `Solo` 槽照遠征走多段；讀檔時點移到「進收『身上』的一段時」；生存撤離後的本機安全屋的入口（`ExpeditionProgress` 從安全屋段開始、`CarryOver` 帶結算，第 11.2 節）。**存檔和聯機的差別**（D15，`-save-loadout-rules` 的單機規則）見下表 | 多人的換段 | E2 | **上段**：流程與存檔時點 | 同上 | 6～10 h |
| **S2** `-safehouse-loop` | 撤離圖的 `extracts` 撤離點（寫 `EndRound`，D11 已定）；`result.after_extract` 的兩個值：合作的等候與它的可見性、生存回本機的安全屋與送 `leave`（D18）；結算彈框（P17，最小：帶出了什麼；合作與生存同一個彈框）；「這一段沒人了」結束一段；從安全屋再出發（D19 A）；第二輪的上繳（#404 表的一列，只有合作）；安全屋段的斷線；死亡照不照 `after_extract`；D20 | 商店與倉庫的頁面；Gateway 的協議；任務 | S5 | **上段**：網路流程、權威（出口）、存檔協議的一列 | 同上 | 18～24 h |

**S5：單機與聯機的存檔差別**（D15 已定 A；使用者：「只不過存檔機制稍微不同。」）

| | 聯機（多人） | 單機（單人；生存撤離後的本機安全屋也是） |
|---|---|---|
| 進收「身上」的一段（`entry.carried: true`） | 讀「身上」→ 上繳給 Match；收據到了才從存檔刪 | 讀「身上」（磁碟 → 記憶體）；不上繳，存檔不動 |
| 撤離 | Match 送 `CarriedOut` → Client 寫檔 | 本機整理帶出的清單 → 寫檔 |
| 死亡、中途退出、當機 | 全丟（存檔裡的「身上」已經空了） | 不丟：「身上」維持進場那一份（存檔沒動過） |
| 安全屋 | Match 的共用安全屋（`Sim`） | `Solo` 槽的本機安全屋（同一份資料） |
| 商店、倉庫頁 | 改 Client 存檔 | 同一個頁面，改 Client 存檔 |
| 訓練圖（`carried: false`） | 不讀不寫（D13 B） | 同左 |

- `entry` 只說「這一段收不收『身上』」；怎麼收由端決定（第 6.2 節）。所以同一份遠征、同一個模式檔，單人與多人都能用，S5 不另做模式。
- `result.after_extract` 在單機沒有差別：沒有隊友，撤離之後這一段就沒有人，回到安全屋那一段。

**共通**

- 模型照 `agents/navigator.md`：上段不用小模型；實作與審查用 Opus；純粹 Code Review 用 Fable／high。檔位 high（gearbox 的主力）。S2 的出口與換段若碰到決定性的局部，開卡時再判斷要不要升 xhigh（使用者 2026-11-19：xhigh 只在需要調查時用），升的話先問。
- **空窗期**（P4）：第一把槍在安全屋的商人（S3）拿到，但第一期沒有地方帶進去用（第 7.2 節）。使用者已決定不補。

---

## 8. 對其他卡的影響

照已定的部分（D1 共用、D2 A1、D3 A、D4 A、D6 A、D7、D10、D11 A、D12 依模式、D13 B、D14 A、D15 A、D16 A、D17 A、D18〔本機安全屋〕、D19 A、D5 A）與本份的推薦（D20 A）。

| 卡 | 要改什麼 | 備註 | 時機 |
|---|---|---|---|
| **#404 存檔批**（`claude/gyo2-save-loadout`） | **合併前不用改**。之後：(1) 程序選項 `waitForHandIn` 換成模式的 `entry` 規則（T，第一期）；(2) **D13 B 推翻 `-save-loadout-d` 的一部分**：#404 為訓練圖做的「進場上繳、結束時身上回到進場那一份」不再走，訓練圖改成 `carried: false`（T）。主會話判：#404 不改，由 T 拿掉（第 11.6 節）；(3) 單機讀檔從「房間按開始」移到「進收『身上』的一段時」（#404 第 6.2 節第 1 點；S5）；(4) #404 第 6.9 節留給之後的「整備畫面」由 S4 接手（第一期）；(5) #404 第 6.5 節「收到 `CarriedOut` → 寫檔 → 回大廳」依模式改：生存改成「寫檔 → 送 `leave` → 本機的安全屋（結算彈框）」（D18）；合作改成「寫檔 → 等候，跟著換回 Match 的安全屋（結算彈框）」；模式規則表 `result` 新增 `after_extract`（寫檔時點不變；S2）；(6) #404 第 6.3 節的表「U 已結算、用新的 R′ → 拒絕」改成「回到不收『身上』的一段之後，下一次可以再上繳」（只有合作會走到；S2）；(7) #404 G1 的「`EndRound` 由帶來『這局結束』的那一批寫」＝S2 的撤離點；(8) `match_main` 的 `--arena` 由 E1 換成 `--expedition`（#404 也改 `match_main`，後合的那一批 merge） | — | T、E1、S2、S5 開卡時 |
| **#411 商人批**（`claude/gyo2-merchant-af7974`，暫停） | 宣告重寫成 S3（第一期）：A（放哪）從 A1 房間畫面改成「安全屋裡的 NPC，E 打開商店頁」；B1、C1、D1、資料檔、digest 的判斷（不進 `rulesDigest`、不進任何 World）**照原樣**；#411 第 8.2 節統合 S9 的 diff 只改「入口在哪」；拿掉 `pvp_room.json` 的商人面板；#411 第 9 節的停止條件與檔案表照 S1 的 scene 組重寫；依賴從「#404 合併」改成「S1 合併」 | —（D5 已定 A：買賣不經 Match，改 Client 存檔，和 #411 原本的判斷相同） | S1 動工後 |
| **#413 背包 I4**（`claude/gyo2-inventory-i4-545dab`） | S4′ **不**多「倉庫」holder（D4 A 已定）；S7′ 的倉庫照 I4 現在的寫法；**S9′** 改寫成「商人（安全屋的商店頁）只把東西放進存檔的最外層或倉庫，保留已有件的 `contents`」，意思不變，只改出處；**Q2 已定 B**（`-inventory-i4-q1-q3`），本份不牽動；Q3 的 `death` 規則掛在模式上：遠征的每一段指向模式，所以「這一段死了怎樣」照那一段的模式（和 Q3 一致）；第 3.3 節關聯表加 S4（倉庫頁）：I4-data 先合，S4 就照樹形寫；I4-ui 的拖放元件可以和 S4 共用；寶箱是 I4 的容器，不在本份；之後「地圖 1 → 地圖 2」要帶容器的內容時，`CarriedOf` 已遞迴（I4-data） | — | I4 統合核准前，把 S9′ 的出處與關聯表的 S4 一列補進去 |
| **遊戲流程框架**（`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md`） | 第 3.4 節的表：房間與單人房的「地圖」清單改成遠征（E1）；多人在 `MultiGame` 之內跟著 Match 換段（含合作的等候，E2、S2）；生存撤離 → `SoloGame` 的本機安全屋（S2、S5）；3.3 單人照 D15 A（S5）；3.5 的開始條件照舊用在每一段的 `Waiting`；3.7 的跳轉加 Match 換段與生存撤離兩種；拿掉房間的商人面板（S3） | — | E1、S3（第一期）；E2、S2、S5（第二期） |
| **Gateway**（`gateway-client-handoff.zh-Hant.md`、外部協議 v1） | **外部協議的形狀不變**（D2 A1、D17 A、D19 A、`-room-minimal-no-matchmaking`）：建房照舊送 `{"mode","map"}`，`map` 的值從 arena 的 id 改成遠征的 id（E1）；rooms 服務的地圖清單改從 content 的 `expeditions/` 讀（現在讀 arena），matches 起 Match 帶 `--expedition`（`local.go:66`）；Client 與服務從同一個 commit 建，沒有舊版要相容，不升協議版本。D18：生存的人用現有的 `leave` 端點離開 started 的房間（`rooms.go:301-320`，只有 starting 拒絕；最後一人離開時房間刪掉，`rooms.go:482-489`），不加端點。交接說明第 2 節的「`map`：arena id」改寫（E1）；第 1 節的流程圖改成「started → 遠征的各段（同一個 Match）→ 離開回大廳」、第 4 節補「Match 會換 World（世代），Client 跟著換、不重連」與生存的 `leave`（S2）；`StartedTTL`（6 小時）夠不夠交 S2 | — | E1；S2 |
| **#406 斷線保留座位**（已併進 #404） | 安全屋 World 的 `seat` 表推薦照常保留（S1，第一期就能測）；合作等候中的人（已結算、還連著）斷線不影響存檔；安全屋段當掉重開回不來（沒有 `entry`）列為待定（第 10 節） | — | S1、S2 |
| **模式配置**（`mode-config-declaration.zh-Hant.md`） | 模式的角色不變；遠征的每一段指向模式；`entry` 規則的種類（T）；安全屋模式的安裝清單、`damage` 表的不受傷與友傷欄（S1）；`result` 表的 `after_extract`（合作 `wait`、生存 `leave`，S2）；模式的 `arenas` 清單照舊（`Plays` 檢查） | — | T、S1、S2 |
| **scene 格式**（`scene-format.zh-Hant.md`） | 第 3 節的手寫 id 分配加新組的起點；`deploy`（S1）、`extracts`（S2）是「這一段結束」的出口（D16 A）；各組的 `data` 寫在那一組的說明 | — | S1、S2 |
| **#416 過場** | 主會話已記：Q6 推薦的第一個用例（單人撤離的過場）屬於第二期，要換用例或跟著延後（`-core-first-training-safehouse`）；本份不另提 | — | 主會話 |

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
| 倉庫頁、商店頁、結算彈框 | 作者 | `state_machine` 的頁面（遊戲流程宣告 3.7）、UI Module | 遊戲 |
| 生存撤離後換到本機的安全屋 | Client 換 World 是 Engine 已給的（`betweenFrames`）；換到哪一個是作者 | 新 World 沒有連線目標時 net 結束連線、關 socket（`NetService.cpp:92-99`）；`Solo` 槽已有；結算用 `CarryOver` 帶（`Setup.hpp:275-279`） | 遊戲的畫面切換，不補 Engine |
| 離開房間 | 作者（產品的服務） | `rooms.go:301-320`（started 可以 leave）、`:482-489` | 現有端點，不改 |
| 商人 NPC、門、E 互動 | 作者 | I2 的 `Interactable`、`FindInteraction`（`Interaction.cpp:31`） | 遊戲 |
| 房間與 Match 的分配 | 作者（產品的服務） | `rooms.go:385`、`local.go:66-79` | 清單來源與 Match 的參數改成遠征（E1）；生存用現有的 `leave`；外部協議的形狀不變 |

**結論：已定的做法不用改 Engine。** 已知的 Engine 缺口有兩個（World 之間搬實體、一個程序多個 net World），已定的做法都用不到。

---

## 10. 未確認清單

### 10.1 GYO 這邊還沒實際跑過的

1. **PvP 的 Match World 換掉之後各部分是否正常**：net 的測試用的是通用的測試遊戲（`ReplicationTests.cpp:336-362`），PvP 的 `MatchWorld`（`Seats` 的計數、admission、`MatchInfo` 換新、地圖在生成階段讀完再開始）沒換過，換回來也沒換過。S0 就是做這個。
2. **換 World 那幾幀，Client 的舊 World 收到新世代的訊息**（`net.zh-Hant.md:273`）：PvP 的 Client 在收到 `ServerWorldReplaced` 的那一幀換掉，是否就沒有可見的錯誤，S0 量。
3. **Client 換 World 時實體 ID 的範圍**（握手給的 `idRange`，`Handshake.cpp:153`）：連線沒換，範圍沿用；和 scene 的固定 ID（`3 100 000`＋id）在新 World 裡是否有衝突，S0 確認。
4. **安全屋段的當機重開**：安全屋段沒有 `entry`，重開的 Client 回到主選單，不知道房間 id（開始後的房間不在列表）。要不要讓存檔記下「在某個房間裡、還沒上繳」以便回去，S2 開卡時定（不影響物品：安全屋裡什麼都沒交出去）。
5. **合作的等候太久**：一隊裡有人一直不撤離時，等候中的人能不能先離開、一段有沒有時間上限，S2 定。
6. **換段時的讀圖時間**：大地圖的 Match 讀圖要時間（模式配置宣告 11.8 量過 Match 讀圖）；每次換段都要讀一次新的圖，安全屋 ↔ 地圖來回時會不會太慢，S0 量。
7. **房間的 `map` 欄改指遠征**：rooms 服務驗證 `map` 的清單來源、大廳顯示的名字（遠征的 `name`）、`unknown_map` 的意思，E1 開卡時對照 `rooms.go` 確認。
8. `MatchInfo` 要不要帶「第幾段」（只給 loading 畫面顯示「前往 …」）：E2 定；不進比對。
9. **第一期「全員開門 → 全隊離開」怎麼回大廳**：一段的安全屋遠征 `after_last: leave` 時，Match 結束這一段、Client 回大廳。現在多人「撤離回大廳」走的路能不能直接用（沒有結算、沒有 `CarriedOut`），S1 開卡時對照 `ClientWorld.cpp` 確認。
10. **生存撤離 → 本機安全屋**：`Sim` 換成 `Solo` 時 `CarryOver` 帶結算與遠征的 id，連線照 `NetService.cpp:92-99` 結束；實際跑過之前是讀碼推的，S5、S2 確認。送 `leave` 失敗（網路）時房間最遲在 `StartedTTL` 被清（`rooms.go` 的 `sweep`），不影響存檔。
11. **死亡的人照不照 `after_extract`**：見第 4.2 節，S2 定。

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

修訂 4 的決定點，使用者 2026-12-02 已回覆（`v8-arch-gyo2-safehouse-414-rev4-answers`）；D5 之後也定了（`v8-arch-gyo2-safehouse-d5-a`）。已定的列在第 11.5 節。還沒定的只剩 D20（第二期，不擋第一期）：

| # | 問題 | 選項 | 推薦 | 機制、取捨與證據 |
|---|---|---|---|---|
| **D20**（修訂 5 新增） | 生存撤離後的本機安全屋裡，地圖進入點的門開了做什麼 | **A** 照單人出發：同一份遠征的下一段在本機跑，存檔照單機規則（D15 A，S5）<br>**B** 門不能用（提示「回大廳組隊」）；只有從單人房進的本機安全屋，門才能用 | **A** | 本機安全屋和單人的安全屋本來就是同一個 World（第 11.2 節第 1 點），A 是同一條路、不寫特例；B 要多一個「從多人來的」旗標去關門。A 的代價：玩家可能沒注意到這次是單人（不上繳、死了不丟）；門的提示寫「單人出發」。要再和隊友玩，兩個選項都是回大廳另開房（P18） |

### 11.2 D18 的做法：生存撤離後回本機的安全屋（已定）

使用者選的是：生存的人撤離後回到**自己 Client 本機的安全屋**，結算是那裡的**彈框**（`-safehouse-414-rev4-answers` 的 D18「B」，`-settlement-is-popup`）。這不是修訂 4 文中的 B（直接回大廳）。

**1. 本機的安全屋怎麼開：`Solo` 槽，用同一份安全屋**

- 是 `Solo` 槽（Local 端，沒有 net），用和單人同一份安全屋：arena `safehouse_team`、它的 scene、模式 `safehouse`。也就是單人遠征（D15 A，S5）的安全屋那一段，不另做資料。
- 順序：撤離 → Match 送 `CarriedOut` → Client 寫檔（D11）→ Client 寫 `ScreenRequest{SoloGame}`。換 World 前把「遠征的 id、模式的 id、這一局的結算、從多人來的」放進 `CarryOver`（Resource，不含 EntityId，`Setup.hpp:275-279`）。`Solo` 槽的 `ExpeditionProgress` 從安全屋那一段開始。
- 新的 `Solo` World 沒有連線目標，net 照現有規則結束連線、關 socket（`NetService.cpp:92-99`）。不改 Engine。
- 安全屋 World 在 `CarryOver` 裡讀到結算，就跳出彈框。合作回到 Match 的安全屋時也是同一個彈框、同一個資料來源：Client 自己收到的 `CarriedOut`（Match 不留玩家資料，P9）。合作換回安全屋時 Client 也重建 World，所以同樣用 `CarryOver` 帶。兩種模式只差 World 是 `Sim` 還是 `Solo`。
- 商人與倉庫頁照常能用：兩者都只改 Client 存檔（第 5.1、5.2 節；D5 A），Local 端是同一條路。
- **不是另做一份鏡像空間**：使用者否決的是「出發前每個 Client 各自一間」（`-game-flow-spec-shared-and-composable`）。出發前全隊仍在共用安全屋；撤離後的本機安全屋就是單人本來就有的那一份（第 3.2 節）。

**2. 房間要不要送 `leave`：送**

- Client 開本機安全屋的同時，對房間送 `leave`。用現有的端點：started 的房間可以 leave，只有 starting 會拒絕（`rooms.go:301-320`）；最後一人離開時房間刪掉（`rooms.go:482-489`）。Gateway 協議不變。
- 理由一：他已經結算完、連線也關了。留在房間裡的話，GET 房間還會給他這個 Match 的 connect（`rooms.go:202-210`），能連回一個已經沒有他位置的 Match。
- 理由二：生存的 Match 在最後一人離開後只剩空的 World，照「沒人 60 秒」結束。成員都送了 `leave`，房間跟著刪掉，不用等 `StartedTTL` 的 6 小時。
- 送失敗（網路）不影響存檔：房間最遲在 `StartedTTL` 被 `sweep` 清掉。

**3. 從本機安全屋怎麼回大廳或再出發**

- **回大廳**：安全屋裡的「離開」（第 3.4 節）。從多人來的回大廳；從單人房來的回單人房（`CarryOver` 記著從哪裡來；本卡自判，第 11.4 節）。安全屋裡沒有上繳任何東西，離開不算死亡。
- **再和隊友一起玩**：回大廳，另開房或加入別的房間。舊房間已經 started，不能回去；原型不做配對（P18）。
- **一個人再出發**：本機安全屋的門，D20（推薦 A：照單人出發）。

### 11.3 D19 的兩個選項對 Match 生命週期、房間、Gateway 的影響（D19 已定 A）

使用者照建議選 A（和 `-room-minimal-no-matchmaking` 一致）。比較留作依據。D19 只和合作有關：生存的人撤離就離開這個 Match（D12、D18）。

| | A 從安全屋接著出發（已定） | B 回房間 |
|---|---|---|
| Match 生命週期 | 一隊一個 Match，活到隊伍散掉：所有人都離開後，照現在「沒人 60 秒就結束」收掉（交接說明第 4 節）。房間的 `StartedTTL`（6 小時，`rooms.go:90-91`）是這個 Match 的上限；要更長就調這個值（S2 判斷） | 一局一個 Match：回到安全屋、結算顯示完就結束。下一局重新分配 |
| 房間 | 一直是 `started`（照現在：開始後不能加入、不在列表）。中途離開的人回大廳；要回來只能等這一隊散掉、重新開房 | 要多一條 `started → open` 的路：Match 結束時通知 rooms，或 rooms 從 matches 讀到「這一場結束了」再把房間打開。現在 Match 結束後房間是刪掉（410 `match_ended`）；B 要改成回到 open、保留成員與準備狀態 |
| Gateway 外部協議 | 不變 | 房間的狀態機與錯誤碼要改（`match_ended` 的意思、回到 open 時 Client 怎麼知道）；Client 的房間畫面要能從遊戲回到房間 |
| 隊員與遠征 | 一局到下一局之間不能換隊員、不能換遠征（遠征在建房時選定） | 每一局之間可以換隊員、換遠征 |
| 存檔與上繳 | 第二輪的上繳要改 #404 表的一列（第 4.1 節） | 每一局是新的 Match，#404 照原樣 |
| 參考 | DRG 的 Rig（任務結束全隊回 Rig，再選下一個任務） | Hunt、Dark and Darker（每一場結束回選單或大廳） |

換隊員、換遠征的需求出現時，可以在 A 上加「安全屋裡的地圖進入點能選遠征」（遠征之間換，不必回房間），或改 B。

### 11.4 本卡自己判的（使用者可以推翻）

- 鏈的名字叫 `expedition`（遠征），不叫 `mission`：「任務」（任務白板）之後是另一個系統，避免同詞異義；`campaign` 是 master 的殘留名，也避開（第 6.4.4 節）。
- 安全屋模式另放一份安裝清單 `modes/safehouses.json`：大廳與單人房讀模式清單的程式不用改，也不會把安全屋列成可選的模式。
- 「收不收『身上』」從 #404 的程序選項（`waitForHandIn`）移到模式規則：同一個程序會先後玩好幾段（A1）。`carried: true` 怎麼收由端決定（聯機上繳、單機本機讀），模式檔單人多人共用。
- 打開商店頁、倉庫頁走 Client 的焦點（`FocusInteraction`），不走 Match 的 `JudgeInteractions`：打開頁面不是權威的狀態變化。
- 遠征不進任何 digest：Client 不讀順序，換段由 Match 決定；每一段的 World 照舊比模式與 arena。
- 「中途離開＝死亡」不寫進遠征：它是 #404 的規則，每一段收「身上」的地圖都一樣。
- 「地圖 1 → 地圖 2」帶身上的東西用遊戲的清單（`CarriedOf`＋`CarryOver`），不補 Kernel；等真的有那種遠征時才做。
- 撤離後怎麼處理放在模式的 `result` 表（`after_extract`），不另開一種規則表：它和「寫不寫回」都是「這局結果怎麼處理」。
- 結算彈框的資料來源是 Client 自己收到的 `CarriedOut`，換 World 時用 `CarryOver` 帶；合作與生存同一個彈框。
- 本機安全屋的「離開」回到玩家來的地方（多人 → 大廳、單人 → 單人房）。
- E 拆成 E1（第一期）與 E2（第二期）；E1 放第一期的理由在第 7.1 節。
- 第一期的安全屋門：「全員開門」→ 一段的遠征結束 → 全隊離開（`after_last: leave`），讓門與計數在第一期就能測。
- 文件併進動到它的那一批（`fewer-prs`），不另開文件批。

### 11.5 已定、不再是決定點的

| 原決定點 | 定的內容 | 出處 |
|---|---|---|
| D1 生存是不是各自一間安全屋 | **都在同一個安全屋**：「都放在一起好了，要不然，我還得做client各自的鏡像空間。」模式的差別：能否傷害隊友，以及先撤離的人怎麼處理（D12）。私人安全屋改成「比過、沒選」（第 3.2 節） | `v8-arch-gyo2-game-flow-spec-shared-and-composable` |
| D2 段與段之間 | **A1**：同一個 Match 程序換 World（第 3.3 節）；第二期 S0 先證明 PvP 的 Match World 換得動 | `v8-arch-gyo2-safehouse-414-rev4-answers`（照建議） |
| D3 上繳時點 | 離開安全屋、進正式地圖時上繳（「進入正式地圖（刪檔）」） | `v8-arch-gyo2-game-flow-spec-1202` |
| D4 倉庫 | **A 介面**，能放進、取出：「這個應該是界面，可以存取物品。而不是單純的展示。」（第 5.1 節） | `v8-arch-gyo2-safehouse-414-rev4-answers` |
| D5 聯機的交易要不要經 Match 權威 | **A**：跟商人買賣不經 Match 權威，直接改 Client 存檔（「D5 照建議」）。(a) 存檔照 `-save-loadout-rules` 放在 Client：之前說的「檔案都在服務端和內存裡」是「在正式地圖那段時間，物品在 Match 的記憶體裡」，和 11-29 的決定一致，沒有改動。(b) 玩家之間換東西只靠丟下和撿起，而且只在正式地圖裡；安全屋照 D6 A，手上空的、沒有物品實體。**比過、沒選**：B 買賣經 Match 判斷（較能防作弊，但 P14 已定原型不考慮）；安全屋裡也能丟東西（安全屋要有物品實體，D6 得跟著改）。理由：最簡單，和 P9、P14、D6 A 一致 | `v8-arch-gyo2-safehouse-d5-a`（使用者在 side chat 決定，主會話記錄） |
| D6 安全屋裡看不看得到裝備 | **A**：第一版不顯示（手上空的，裝備在倉庫頁與商店頁看） | 同上（照建議） |
| D7 安全屋的出發條件 | 全員開門：「所有人都去開門了，才會一起進入正式地圖」（安全屋 scene 的 `deploy` 門） | `v8-arch-gyo2-game-flow-spec-1202` |
| D8 私人安全屋時 Match 的開始條件 | 不再需要（D1 定為共用） | `v8-arch-gyo2-game-flow-spec-shared-and-composable` |
| D9 共用安全屋什麼時候做 | **推翻**原推薦（等合作模式）：對戰地圖一律經安全屋，共用安全屋是主線 | `v8-arch-gyo2-game-flow-spec-1202` |
| D10 安全屋 arena 誰做 | **不做自己的灰盒圖**：「我會給你一張goxel的圖，你拿去加工就好」。S1 用 `import-gox` 加工（第 6.1 節），等這張圖或先用初稿 | `v8-arch-gyo2-safehouse-414-rev4-answers` |
| D11 撤離後的寫檔時點 | 撤離那一刻寫：「檔在撤離時就直接寫入了不必等大家」 | `v8-arch-gyo2-early-extract-by-mode` |
| D12 先撤離的人去哪 | **依模式**：合作等著；生存撤離就算這個玩家結束、回自己 Client 本機的安全屋（D18）。做成模式規則 `result.after_extract`（第 4.2 節） | `v8-arch-gyo2-early-extract-by-mode`；使用者再提醒「注意分模式」（`-safehouse-414-rev4-answers`） |
| D13 訓練圖「不會處理存檔」 | **B 不讀也不寫**：空手進場、不上繳，槍彈只從地上撿（「沒問題。」）。**推翻 `v8-arch-gyo2-save-loadout-d` 的一部分**：該列的 D2「訓練圖進場上繳、結束時身上回到進場那一份（聯機由 Client 記住進場清單）」不再適用；訓練圖不上繳，所以該列「中途離開仍算死亡、全部丟掉」在訓練圖也沒有東西可丟。做在第一期 T | `v8-arch-gyo2-safehouse-414-rev4-answers` |
| D14 「地圖決定規則」與「規則放模式」怎麼並存 | **A**：遠征的每一段把一張 arena 和一個模式綁在一起 | 同上（照建議） |
| D15 單人怎麼走 | **A**：單人在本機照同一份遠征走，但存檔照 `-save-loadout-rules` 的單機規則（「只不過存檔機制稍微不同。」）；差別表在第 7.3 節 S5 | 同上 |
| D16 「這一段結束」放在哪 | **A**：照 L4D 拆，出口放地圖的 scene | 同上（照建議） |
| D17 房間選的「地圖」 | **A**：房間選的就是遠征，`map` 的值改成遠征的 id | 同上（照建議） |
| D18 生存撤離後落在哪 | **自己 Client 本機的安全屋，結算是那裡的彈框**；做法見第 11.2 節 | 同上；`-settlement-is-popup` |
| D19 合作回安全屋之後 | **A**：從安全屋接著出發（第 11.3 節） | 同上（照建議）；`-room-minimal-no-matchmaking` |
| 一個 Match 同時開安全屋與地圖兩個 World | 不需要；比過、沒選（第 4.2 節） | `v8-arch-gyo2-early-extract-by-mode` |
| 修訂 2 的 D16「流程圖放哪」 | **撤回**：使用者要的是照順序的短鏈（mission），不是通用流程圖；「放在遊戲的資料檔」這一點留在新的形狀裡（`expeditions/`） | `v8-arch-gyo2-map-chain-is-mission` |
| 地圖流程的形狀 | 照 L4D 的 mission：短、不常改、照順序；核心規則「安全屋 → 地圖 → 安全屋」；可以串地圖 1、地圖 2，但不是核心；不做分岔、不做通用圖 | 同上 |
| 訓練圖經不經安全屋、撤離後去哪 | 規格的兩條路徑（兩個遠征） | `v8-arch-gyo2-game-flow-spec-1202`；`-map-chain-is-mission` |
| 先後 | 第一期：訓練圖 → 安全屋（測互動）；第二期：正式地圖，和怪物、AI、掉落、解謎一起（第 7 節） | `v8-arch-gyo2-core-first-training-safehouse` |

### 11.6 主會話判的（2026-12-02；不是動工前核准）

| 項目 | 判定 | 理由（主會話） |
|---|---|---|
| #404 為訓練圖做的「上繳、還原」 | **留給 T 拿掉，#404 不改**。T 的範圍與判定寫明「拿掉 #404 的訓練圖上繳與還原」（第 7.3 節） | #404 只差實機量測和突變，現在回頭改要重新驗證一輪；這段實作照的是當時已核准的 `-save-loadout-d`；T 本來就要改寫 `entry` 規則，拿掉它是 T 的範圍 |
| 核心 PvP 在 E1 之後 | **留在遠征清單裡**，做成只有一段的遠征，和訓練圖同一個形狀，不留特例路徑（第 7.3 節 E1） | — |

D20 等使用者決定；D20 屬於第二期，不擋第一期。（D5 之後由使用者定為 A，見第 11.5 節。）

---

## 12. 規格帶出的新功能（不在本卡）

規格（`-game-flow-spec-1202`）裡和安全屋流程相鄰、但不在本卡範圍的，列出來給主會話排：

| 功能 | 和本份的接點 |
|---|---|
| 任務白板與任務系統 | P19 把它列進安全屋要測的互動；白板是安全屋 scene 的一個物件、按 E 打開頁面（第 5.2 節同一套入口）；接任務可能改存檔或帶進地圖，那時要對齊上繳的清單；遠征的名字刻意不用 `mission`，留給它 |
| Boss、怪物 | PvPvE 地圖的內容；怪物研究 #412；和第二期（正式地圖）一起排（P19） |
| 解謎 | P19 新出現的功能，還沒有研究也沒有卡；和第二期一起排 |
| 寶箱 | I4 的容器（#413）；地圖 World 裡的東西，和安全屋無關 |
| 結算彈框的內容 | S2 只做最小的「帶出了什麼」（安全屋裡的彈框，P17）；戰利品、擊殺數等內容另批（#404 P7） |
| 遠征與 scene 的編輯工具 | 遠征是很小的資料檔（第 6.4.4 節），手寫就能跑；之後的工具只讀寫這個格式（AGENTS §1 第 7 條） |
| UI 優化、地圖 mesh 轉化 | 規格的「缺陷」；和本份無關（批次表〈機制層總覽〉已列） |

---

## 13. 結論（一段話）

地圖流程照 L4D 的 mission：一個**遠征**（`expedition`）是一條短、不常改、照順序的地圖鏈，就是房間選的「完整地圖」；核心規則是「安全屋 → 地圖 → 安全屋」，規格的兩條路徑就是兩個遠征（訓練圖一段；安全屋 → 撤離圖 → 回安全屋）。遠征只照順序列「arena＋模式」，規則（不受傷、存不存檔、重生、友傷）全在模式；「這一段什麼時候結束」放在地圖的 scene 裡（安全屋的門、撤離圖的撤離點），像 L4D 的換關觸發器。生存與合作都在同一個安全屋，差別是友傷，以及先撤離的人怎麼處理：合作等著、跟著回 Match 的安全屋，之後從安全屋接著出發；生存撤離就結束、離開房間，回自己 Client 本機的安全屋（和單人同一份）。結算在兩種模式都是安全屋裡的彈框。段與段在同一個 Match 程序換 World：GYO 的 net 已經有「伺服器換 World、連線保留、整份重送」的世代機制，所以 Engine 不用改，Gateway 外部協議的形狀也不變（房間的 `map` 改指遠征，生存用現有的 `leave`）。「身上」在進正式地圖時上繳、撤離那一刻寫回；單人照同一份遠征走，存檔照單機規則；訓練圖不讀不寫存檔。分兩期：第一期是核心，訓練圖不存檔（T）、遠征的格式與房間選遠征（E1）、能單獨進去測互動的安全屋（S1、S3 商人、S4 倉庫頁）；第二期是正式地圖，S0 → E2 → S5 → S2，和怪物、AI、掉落、解謎一起排。以上除了 D20（第二期），都已由使用者定。

---

## 修訂紀錄

- **修訂 5**（2026-12-02，`v8-arch-gyo2-safehouse-414-rev4-answers`、`-settlement-is-popup`、`-room-minimal-no-matchmaking`、`-core-first-training-safehouse`）：
  - 第 11 節：D2、D4、D6、D10、D13、D14、D15、D16、D17、D19 移到「已定」（第 11.5 節）；D13 寫明推翻 `-save-loadout-d` 的哪一部分；D18 照使用者選的「回本機的安全屋、結算是彈框」重寫，新增第 11.2 節（本機安全屋怎麼開、送 `leave`、怎麼回大廳或再出發）；新增 D20（本機安全屋的門）；D5 沒有動。
  - 結算全文改成安全屋裡的彈框（P17）；第 4.2 節「先撤離的人回本機的安全屋」改成依模式（合作不採、生存採）；D12 全文檢查依模式的寫法（第 0、3、4、6.4、8 節）。
  - 第 7 節照 P19 分兩期：第一期 T、E1、S1、S3、S4；第二期 S0、E2、S5、S2。E 拆成 E1／E2；新增 T（訓練圖不存檔）；新增第 7.2 節「第一期做完後能玩到什麼、測到什麼」；S5 寫出單機與聯機的存檔差別。
  - D4 寫明能放進、取出；D10 改成加工使用者的 Goxel 圖（`import-gox`）。
  - 前提表加 P17～P19；P9 註記 D5 的回覆和它字面不同。第 8、9、10、12、13 節跟著改。
  - 追記 2：D5 定為 A（`v8-arch-gyo2-safehouse-d5-a`），移到第 11.5 節；P9、第 5.2、7、8、11.2、13 節跟著改。剩下的決定點只有 D20。
  - 追記：第 11.6 節「主會話判的」（#404 的訓練圖上繳與還原由 T 拿掉；核心 PvP 做成一段的遠征），T、E1、第 7.2 節與第 8 節 #404 一列跟著改。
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
