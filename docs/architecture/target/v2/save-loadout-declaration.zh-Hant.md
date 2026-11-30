# 事前宣告：存檔批——Client 存檔的「身上」與「倉庫」、聯機上繳與結算回傳、撤掉 Gateway D7（`v8-arch-gyo2-save-loadout`）

任務卡（存檔批）2026-12-01。這一階段只寫事前宣告，交使用者核准；核准前不寫實作程式（第 1 步也一樣）。實作順序（決策點 B 已定 B2）：宣告核准後先做第 1 步 net；第 2 步起等 I1（#390）、I2 合併後才做；仍是同一批、同一個 PR，合併時機照 B1（`-inventory-i1-b`）在 I2 之後。作者 Opus 5.5／high。

依據：gyo2 `82b0f9f2`（宣告的分支點）；I1 #390 head `dcf9d274`（`claude/infallible-mayer-554ad2`，實作中，未合併）；修訂 1 起另讀 I2 #401 head `b72a1b9d`（`claude/gyo2-inventory-i2`，宣告）。

修訂 1（2026-12-01）：**決策點 A 已定為 A1**（HANDOFF `v8-arch-gyo2-save-loadout-a`；使用者在 side chat 的原話「照建議」，主會話轉告）：net 補遊戲登記的 Client → Match 可靠訊息，回傳用現有的 `ServerMessage`，協議版本 5 → 6；使用者知情核准的是這個方向，宣告本身仍待動工前核准。第 3.3、5、8.4、9、10、11、12 節跟著改；新增第 5.4 節（協議版本 6 的牽動）。同時照 I2 #401 第 4.8 節（它也查到離場的孤兒物品、建議 I1 處理）改第 6.3、6.4、6.10、10、11、13 節。B～G 仍待使用者決定。

修訂 2（2026-12-01）：**決策點 B 已定為 B2**（HANDOFF `v8-arch-gyo2-save-loadout-b`；使用者在 side chat 的原話「照建議」，主會話轉告）：宣告核准後先做第 1 步 net，第 2 步起等 I2 合併；同一批、同一個 PR，合併時機不變（I1 → I2 → 存檔批接著合）。改了先前「實作等 I1、I2 合併後才開始」的交代，使用者知道並同意。不是動工核准：宣告核准前第 1 步也不動。開頭、第 10、11、12 節跟著改；第 1 步碰的檔寫明在第 10 節。C～G 仍待使用者決定。

修訂 3（2026-12-01）：**決策點 C 已定為 C1**（HANDOFF `v8-arch-gyo2-save-loadout-c`；使用者在 side chat 的原話「照建議」，主會話轉告）：「寫不寫回」放在模式的規則表，新種類 `result`（`{"write_back": true}`），每個模式必填；理由照 11-28 的「遊戲規則不綁定地圖，地圖適應規則」（`-mode-config-u3`、#379）。使用者**知情接受**兩個取捨：(1) 和 `-inventory-settlement` 原話「存檔要不要放在地圖裡」的字面不同；(2) `core_pvp` 的 `arenas` 是空＝全部地圖、包含訓練圖，要排除訓練圖得另改清單，不在本批。第 2、6.5、6.10、7、8.1、8.2、8.3、10、12 節跟著改。D～G 仍待使用者決定。

修訂 4（2026-12-01）：**決策點 D 已定為 D2**（HANDOFF `v8-arch-gyo2-save-loadout-d`；使用者在 side chat 的原話「照建議」，主會話轉告）：訓練圖（sandbox）不寫回＝這局不改存檔——結束時「身上」回到進場那份；聯機由 Client 記著進場時送出的清單；中途離開仍是死亡＝全丟。使用者**知情接受**兩個取捨：(1) D2 下空窗期要等商人批才結束；(2) 就算選 D1，G1 下本批也帶不出去，B1 當時的假設不成立（第 13 節第 3 點）。第 4、6.2、6.3、6.5、8.1、8.2、12、13 節跟著改。E～G 仍待使用者決定。

修訂 5（2026-12-01）：**決策點 E 已定為 E1**（HANDOFF `v8-arch-gyo2-save-loadout-e`；使用者在 side chat 的原話「照建議」，主會話轉告）：局數與死亡數保留，放 Client 存檔的 `record`，大廳與單人房照舊顯示。使用者**知情接受**兩個取捨：(1) 聯機的死亡數改由 Client 數，當機那一局漏記，從「Match 權威」變成「盡量記」；(2) 舊的 `solo-save.json` 不搬，戰績從 0 開始。第 4、6.1、6.2、6.3、6.7、8.1、8.2、12、12.1 節跟著改。只剩 G 待使用者決定（本宣告的決策點沒有 F）。

修訂 6（2026-12-01）：**決策點 G 已定為 G1**（HANDOFF `v8-arch-gyo2-save-loadout-g`；使用者在 side chat 的原話「照建議」，主會話轉告）：本批只做 Match 端入口 `SettleRounds` 與 `CarriedOut`，由測試驅動；真正發出「這局結束」的是帶來它的那一批（例：撤離點）；使用者知道在那之前聯機不寫回、撤離照舊算死亡。**決策點全部定完：A1、B2、C1、D2、E1、G1**；宣告仍待動工前核准。全文收尾檢查六點的寫法；敵對式檢查見第 14 節。

出處：HANDOFF `v8-arch-gyo2-save-loadout-rules`、`-inventory-settlement`、`-inventory-i1-b`、`-inventory-i1-approved`（G1、H1）、`-inventory-i1-d`、`-weapon-switch-review-7`、`-unarmed-punch-a4-holster`、`-mode-config-u3`、`-authority-hash-not-fixed-needs`；統合宣告 `inventory-integration-declaration.zh-Hant.md`（#390 分支）S2、S3、S4、S5、S7、第 2.2 節；I1 宣告 `inventory-i1-declaration.zh-Hant.md` 第 3.4 節。

---

## 0. 先用遊戲講

小林第一次開遊戲，存檔是空的：身上沒有東西，倉庫也沒有。

**單機**：他進核心 PvP 的單人房，按開始。Client 讀存檔的「身上」（空），交給單人 World，生成玩家；玩家空手。他按 Esc 撤離＝這一局結束（單人的撤離本來就是結算，`game-flow-declaration.zh-Hant.md:104`）。這張圖的模式說「寫回」，Client 把玩家現在身上的東西寫回存檔的「身上」，局數 +1。中途關遊戲、死掉再重生，都不寫；存檔裡的「身上」還是開局那份。

**聯機**：之後商人（商人批）給了他一把射釘槍和 120 發，這局結束時寫進「身上」。他進聯機的房間，連上 Match。Client 把「身上」整份送給 Match（帶一個這次進場的編號）。Match 收到，照清單生成物品、讓他入座，回一句「收到了」。Client 收到這句，**才**把存檔的「身上」清空、寫進磁碟。從這一刻起，射釘槍只在 Match 裡：他斷線、當機、Esc 離開，都等於死亡，東西沒了；存檔裡沒有可以復原的副本。如果 Match 回那句之前就連不上（被拒、逾時），存檔原封不動。

**結算回傳**：等之後有「這局結束」的規則（例：走到撤離點），Match 在那一刻把他身上的東西整理成同一種清單，傳回 Client，同時把他和物品從 World 拿掉；Client 照模式的設定寫進存檔的「身上」，然後離開。

**倉庫**：留在外面、不帶進場的東西。這一批只定它在存檔裡的形狀與讀寫；在「身上」和「倉庫」之間搬東西的畫面不在這一批（第 6.9 節）。進場時 Match 拒絕的那幾件（例：存檔裡有一件這個版本不認得的物品）不會消失，存檔把它們移到倉庫。

---

## 1. 現況（讀程式與 git，gyo2 `82b0f9f2`；I1 的行號是 #390 head `dcf9d274`）

### 1.1 Gateway D7 的存檔服務（要撤掉的）

| 東西 | 在哪裡 | 做什麼 |
|---|---|---|
| 存檔格式 v1 | `games/object_fps_pvp/include/object_fps_pvp/match/PlayerSave.hpp:3-14`、`:25-40`；`src/match/PlayerSave.cpp` | `{"saveVersion":1,"matches","deaths","lastMatch","lastWrite"}`；只有戰績，沒有物品 |
| Match 的存檔狀態機 | `include/.../match/SaveSync.hpp:3-21`、`:54-113`；`src/match/SaveSync.cpp` | 連上讀、離開寫回（冪等鍵、409 重讀、5xx 重試、逾時） |
| World 裡的驅動 | `include/.../world/MatchSaves.hpp:3-12`、`:27-46`；`src/world/MatchSaves.cpp` | `SyncSaves` 用 `GYO::Http` 對存檔服務發 HTTP |
| Match 的參數 | `src/match_main.cpp:20-21`（`--saves`）、`:193-196`、`:227`、`:250`、`:340`（`WithMatchSaves`）、`:406-410`（失敗記錄） | 有 `--saves` 才接存檔服務 |
| 存檔服務（Go） | `services/saves/saves.go:1-4`、`:64-69`；`saves_test.go` | `GET`／`PUT /internal/v1/saves/{user}`，樂觀鎖＋冪等鍵 |
| Gateway 的轉發 | `services/gateway/gateway.go:27`（`Saves` 設定）、`:73-75`（`GET /v1/saves/me`）；`gateway_test.go:45` | 玩家讀自己的存檔 |
| 分配 Match 時帶 `--saves` | `services/matches/matches.go:30-32`、`:61-62`、`:150`；`local.go:22`、`:71-72` | |
| 一個程序起全部服務 | `services/stack/stack.go:19`、`:36`、`:72-75`、`:90`；`stack_test.go:343-348` | |
| 命令列 | `services/cmd/services/main.go:4`、`:8`、`:119-125`、`:159-179` | `services saves`、`--saves` |
| Client 讀戰績 | `include/.../client/Gateway.hpp:69-73`（`SaveAnswer`）、`:101`；`src/client/Gateway.cpp:115`、`:150-154`；`src/client/LobbyScreen.cpp:3-4`、`:82-88` | 大廳每 5 秒 `GET /v1/saves/me`、顯示「出撃 n 回・死亡 n 回」 |
| 建置 | `games/object_fps_pvp/CMakeLists.txt:16-17`（註解）、`:40-41`、`:76` | |
| 測試 | `tests/object_fps_pvp/PlayerSaveTests.cpp`、`SaveSyncTests.cpp`、`world/SavesTests.cpp`；`client/ClientTests.cpp:2248`、`:2774` | |
| 突變 | `games/object_fps_pvp/docs/mutations.json` 中 `PlayerSave.cpp`、`SaveSync.cpp`、`MatchSaves.cpp` 的條目（`:1007`～`:1228` 一帶）與 `LobbyScreen.cpp` 讀戰績的條目 | |

### 1.2 單機的存檔（要換格式的）

- `include/.../client/SoloSave.hpp:3-31`：單機存檔＝`PlayerSave` 同一個格式，放在 `<資料目錄>/solo-save.json`（`src/client/Screens.cpp:269-271`）。
- `src/client/SoloScreen.cpp:69-91`：`ReadSoloSave`、`SettleSolo`（局數 +1、死亡數加上去）；`:105-109`、`:132` 單人房顯示紀錄。
- `src/client/ClientWorld.cpp:1688-1715`：`Evacuate`——單機撤離時 `SettleSolo`；聯機撤離只離開房間（「Match 看到玩家離開就寫存檔」，`:1686-1690` 的註解）。
- 寫檔用 `WriteLocalText`（`src/client/LocalFiles.cpp:28-36`），已經是先寫暫存檔再改名（`WriteFileAtomically`）。
- 死亡數只有單人 World 數（`ClientView::deaths`，`include/.../client/ClientWorld.hpp:234`「a Local World's」）；聯機的 Client 不數。

### 1.3 net 能給遊戲的訊息

- **Match → Client 有**：`NetEntry::ServerMessage<M>`（`engine/modules/net/include/engine/net/Replication.hpp:971-995`）。在同一條 Ordered Reliable 上、跟在它那個 tick 的結構更新後面送；可以只送給一個 Peer（`recipient`，`src/Replication.cpp:828`）；Client 在那個結構套用之後才寫進 `Message<M>`（`net.zh-Hant.md:243`、`:254`）。產品還沒有人用（只有測試的 `DoorOpened`，`tests/common/net/ReplicationTests.cpp:581`）。
- **Client → Match 沒有**：遊戲只有每 tick 的輸入（`NetEntry::Input<T>`，`Replication.hpp:1003`，Unreliable＋重複）。可靠通道只開兩條、都是 net 自用（`src/NetModule.cpp:171`）；可靠通道上的訊息種類固定（`src/Replication.cpp:69`：`Structure`、`Confirm`、`ServerMessage`、`Resync`、`Values`、`Inputs`）。背包研究已經記下這個缺口（`inventory-equipment-research.zh-Hant.md:322`「Engine 要解決：遊戲不能自己開通道」，原排在 I3）。
- **握手**：`ConnectRequest`（`include/engine/net/Handshake.hpp:84-99`）帶 `userId` 與不透明的 `token`（Gateway 簽的進場憑證，D5）；握手封包是單一 datagram，請求補到最少 `kMinRequestDatagram`（`:147-150`）。

### 1.4 I1 留給存檔批的入口（#390 head `dcf9d274`）

- `world/Carried.hpp:20-43`：`CarriedItem{item, slot, rounds, count}`（S7 的一件）、`CarriedRefusal{userId, item, slot, reason}`、Resource `CarriedAtEntry{byUser, refused}`；`HashValue` 是空的（`src/world/Carried.cpp:9`）＝不是判定資料。
- `src/world/PvpWorld.cpp:796-813` `SpawnCarried`：生成玩家的同一個 System 裡照清單生成物品；**用完不拿掉** `byUser` 的那一份。
- `:829-896` `SeatPlayers`：`PeerConnected` 就入座（地圖生成好之後）；同一使用者的新連線接手舊的玩家；**`:895` 連線結束、沒人接手時 `despawn.Entity(player)`，物品不動**——`ItemIn` 是 `OnTargetDespawn::Detach`（統合 S4），玩家被刪後物品留在 World 裡，沒有 `ItemIn` 也沒有 `OnGround`。
- `:981-993` `SpawnLocalPlayer`：單人 World 同一條入口。
- `PvpWorld.hpp:223-225`：`MatchWorld` 的選項 `carried`（測試與 A/B 直接給清單）。
- I1 宣告第 3.4 節：「存檔批由 wire（聯機）或磁碟（單機）填它；I1 裡沒有人填」「存檔批要不要回報給 Client，由它定」。

### 1.5 模式、地圖與單人

- 模式的規則表種類由遊戲程式認得（`src/world/Modes.cpp:143-144`：現在只認 `movement`、`damage`；I1 加 `death`）。
- `core_pvp.json` 的 `arenas` 是空陣列＝全部地圖都能玩（`Modes.cpp:90`），包含訓練圖 `pvp_training_v1`（`maps/pvp_arena.json` 的 `id`）；`sandbox.json` 只有訓練圖，開 `interaction`、`doors`、`targets`（`:8-13`），I2 的 `pickups` 也只在 sandbox 開（統合第 2.2 節）。
- 單人房的模式固定是模式清單的第一個（`SoloScreen.cpp:117` `modes.front()`＝`core_pvp`）。

---

## 2. 前提表

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 存檔放 Client，單機聯機共用一份；分「身上」「倉庫」；進場與結算只動「身上」 | 使用者 `-save-loadout-rules` | 第 6.1 節 |
| P2 | 單機：進場讀「身上」、結算寫回；中途退出、死亡都不丟 | 同上 (3)(4) | 第 6.2 節 |
| P3 | 聯機：進場送「身上」給 Match，Match 回覆收到後才刪；之前失敗則原封不動；結算時 Match 傳回、Client 寫；中途退出＝死亡＝全丟（斷線、當機同） | 同上 (3)、比過的「進場失敗」 | 第 6.3、6.4、6.5 節 |
| P4 | 結算那一刻斷線就沒了（不讓 Match 暫存） | 同上，結算時斷線選 A | 第 6.5 節 |
| P5 | Match 不留玩家資料，但有資料結構與 codec | 同上 (5) | 第 6.3、6.6 節 |
| P6 | 撤掉 D7 的存檔服務與 Match 讀寫存檔；局數、死亡數若還要，放 Client 存檔 | 同上，存檔服務選 A；E 已定 E1（`-save-loadout-e`） | 第 6.7 節 |
| P7 | 結算內容由遊戲定義；這局怎樣算結束是遊戲或地圖的規則；寫不寫回由地圖或模式決定；存檔批只負責「收到結果、說要寫回就寫回」 | 使用者 `-inventory-settlement` | 第 6.5 節；決策點 C（C1）、D（D2）、G（G1） |
| P8 | 遊戲規則不綁定地圖；地圖適應規則，不由地圖決定規則 | 使用者 `-mode-config-u3` | 決策點 C（已定 C1，`-save-loadout-c`；和 P7 的「由地圖」有張力） |
| P9 | 「進結算」由帶來這局結束的那一批加；I1 只做重生 | 使用者 `-inventory-i1-approved`（I1 的 G1） | 決策點 G（已定 G1，`-save-loadout-g`） |
| P10 | S7 的一件＝物品 `id`、格名、實例狀態；存檔、wire、結果三個用處同一份資料；存檔用穩定的 `id` | 統合 S7、第 5 節（已核准） | 第 6.1、6.3 節 |
| P11 | 拳頭是預設武器、不是物品，不進 S2、S7 | 使用者 `-unarmed-punch-a4-holster` | 第 6.5 節（`CarriedOf` 只走物品實體，拳頭自然不在） |
| P12 | 存檔不在每幀狀態裡，回滾與權威 digest 不受影響 | `-save-loadout-rules` 的理由 | 第 6.8 節 |
| P13 | 權威 hash 不依賴固定的玩法需求 | 使用者 `-authority-hash-not-fixed-needs` | 第 6.8 節 |
| P14 | 防作弊在原型階段不考慮 | 使用者（本卡 brief） | 第 6.4 節的已知縫 |
| P15 | Engine 只提供機制 | AGENTS §1.1 | 第 5 節（net 只給「遊戲登記的 Client 訊息」，不認得存檔） |
| P16 | I1、I2、存檔批三批接著合，中間不插別批 | 使用者 `-inventory-i1-b` | 決策點 B |
| P17 | 新玩家沒有預設裝備；模式設定不放起始裝備、不限制能帶什麼 | 使用者 `-save-loadout-rules` | 第 6.1 節（新存檔＝空） |

---

## 3. 參考實作

### 3.1 存檔放哪裡、進場怎麼帶（憑記憶，本機沒有這些遊戲的源碼）

| 遊戲 | 角色／物品存在哪 | 進場 | 和本批的關係 |
|---|---|---|---|
| Terraria（憑記憶） | 角色檔在玩家電腦，帶著同一個角色進任何伺服器；伺服器端角色（SSC）是伺服器外掛另開的選項，為了防作弊 | Client 連上後把角色資料送給伺服器 | **最接近使用者的模型**：Client 端存檔＋聯機上繳，作弊風險接受 |
| Valheim（憑記憶） | 角色在本機、世界在伺服器 | 角色帶進任何伺服器；當機或斷線時的複製問題是已知的 | 同上；它沒有「進場就移出存檔」，所以會有複製——使用者選的「收到才刪」正是補這一點 |
| Diablo II（憑記憶） | Open Battle.net：角色在本機；Realm：角色在伺服器 | | 兩種模型並存的例子；Realm 為了防作弊 |
| Escape from Tarkov（憑記憶；wiki 讀不到，背包研究已記） | 存檔在伺服器 | 進場＝裝備「進 raid」；斷線沒回來＝MIA，裝備沒了 | 「進場即移出、離開＝死亡」的語意相同；存放位置不同（伺服器） |
| Minecraft（憑記憶） | 伺服器存每個玩家的 `playerdata` | | 反例：伺服器端存檔 |

共同點：把「身上」交給伺服器時，有沒有「交出去就從本機移掉」決定了有沒有複製。Client 端存檔的遊戲（Terraria、Valheim）大多不移，所以有複製；使用者選的做法是移，而且等伺服器確認才移，所以連線失敗不會丟。

### 3.2 遊戲自己登記的 Client → Server 可靠訊息（源碼）

| 實作 | 怎麼登記 | 伺服器收到的形狀 | 出處 |
|---|---|---|---|
| bevy_replicon | `app.add_client_message::<M>(Channel::Ordered)` | `FromClient<M>{client_id, message}` | `~/Code/GitHome/bevy_replicon/src/shared/message/client_message.rs:36`、`:461`；伺服器方向 `server_message.rs:44`；通道種類 `src/shared/backend/channels.rs:187-193` |
| lightyear | `app.register_message::<M>().add_direction(NetworkDirection::ClientToServer)` | 照方向收 | `~/Code/GitHome/lightyear/crates/transport/messages/src/registry.rs:211-213`、`:424` |
| Unity Netcode | `IRpcCommand`（可靠、照送出順序收，和 snapshot 之間不保證順序）；**`IApprovalRpcCommand`**：連線核准階段才能送的 RPC，遊戲驗過之後在連線實體加 `ConnectionApproved` 才進入遊戲 | RPC 實體＋`ReceiveRpcCommandRequest{SourceConnection}` | `~/Code/GitHome/com.unity.netcode/Runtime/Rpc/IRpcCommand.cs:75-81`、`:84-94`；`Runtime/Connection/NetworkStreamConnectionComponent.cs:124`；`Runtime/Connection/NetworkStreamDriver.cs:78`（`RequireConnectionApproval`） |

三家都由遊戲登記訊息型別、選可靠有序的通道，網路層不知道內容；伺服器收到的訊息帶「誰送的」。Unity 的核准 RPC 和本批的「上繳＋確認」最像：連線建立後、進入遊戲前，遊戲收一份資料、驗過才放人。

### 3.3 GYO 取哪些、偏離哪些

- **取**：遊戲登記訊息型別與 codec、net 不認得內容（P15）；伺服器收到的訊息帶 Peer 與 `userId`（replicon `FromClient`）；可靠有序（三家都有）。
- **取 Unity 核准的語意，不取它的機制**：Unity 把「核准」做成連線狀態機的一段；GYO 的連線照舊建立，**入座**等「身上」到了才做（`SeatPlayers` 的條件），連線層不多一個狀態。理由：GYO 的握手是無狀態的 netcode 式（`Handshake.hpp:16-19`），在握手裡多一段要伺服器記狀態；入座本來就是遊戲的 System。
- **偏離**：不把「身上」塞進握手的 `token`（決策點 A 的 A2；A 已定 A1）——握手是單一 datagram，背包（I4）以後一份「身上」會有幾十件，放不下；而且回傳方向還是要另一條路。

---

## 4. 場景 × 設計的驗證

| 場景 | 結果 | 存檔 |
|---|---|---|
| 新玩家（沒有存檔檔案）開單人 | 空手進場 | 沒寫（撤離時才寫） |
| 單人撤離、模式說寫回 | 玩家現在身上的東西寫進「身上」 | 寫一次 |
| 單人撤離、模式說不寫回 | 不改「身上」 | 只改戰績（局數 +1、死亡數加上這局的） |
| 單人中途關遊戲、當機、死亡後重生再關 | — | 不寫；「身上」維持開局那份 |
| 聯機：握手被拒、逾時、地圖不同（回大廳） | 沒入座 | 不寫 |
| 聯機：Match 收到、入座、回「收到」 | 照清單生成物品 | 「身上」清空、拒絕的移到倉庫、局數 +1，寫一次 |
| 聯機：Match 入座了、「收到」在路上時斷線，Client 沒重連 | Match：玩家與物品刪掉（離場＝死亡） | 不寫，「身上」還在（第 6.4 節的已知縫：沒有複製，因為物品刪掉不掉地上） |
| 同上，但 Client 重連、再送同一個編號 | Match 認出這個編號用過：不再生成，空手入座，回「收到」（同一份拒絕） | 「身上」清空（東西已在上一條連線離場時沒了） |
| 聯機：「收到」之後斷線、當機、Esc | Match：玩家與物品刪掉 | 不再寫（「身上」已空） |
| 聯機：收到「收到」但寫檔失敗 | Client 主動離開這一局（＝死亡，Match 刪掉物品） | 檔案還是舊的、「身上」還在；不會兩邊都有 |
| 聯機：同一使用者已在場上，又從別的 Client 上繳另一個編號 | 整份拒絕 | 那個 Client 把整份移到倉庫（不丟、不複製） |
| 這局結束（之後的規則）、模式說寫回 | Match 送 `CarriedOut`、同時拿掉玩家與物品 | 「身上」＝結果 |
| 這局結束、模式說不寫回（sandbox，D2） | 同上 | 「身上」回到進場那份（扣掉進場時被拒、已移到倉庫的件） |
| 這局結束那一刻斷線 | 結果沒到 | 不寫，東西沒了（P4） |
| 存檔讀不了（壞掉、比這版新） | 不讓進場（單機、聯機都一樣），房間顯示原因 | 不寫（不覆蓋讀不了的檔） |

---

## 5. 設計：net 的部分（決策點 A 已定 A1，`v8-arch-gyo2-save-loadout-a`）

### 5.1 這一題問的是什麼

「身上」要從 Client 到 Match、再從 Match 回 Client，兩個方向都要**可靠、有序、知道是誰的**。Match → Client 已經有 `ServerMessage<M>`（第 1.3 節）；Client → Match 沒有。這不是存檔專用的需求：背包整理、丟下、購買（I4、商人）都要它（背包研究第 322 行）。所以 net 補的是**機制**：遊戲登記一種 Client 訊息，net 照登記收送，不知道內容。

### 5.2 介面

```cpp
// engine/net/Replication.hpp (sketch; names follow ServerMessage)
template <class M>
struct FromPeer final {            // what the server's World receives
    Kernel::EntityId peer = 0;     // the connection's Peer entity
    std::uint64_t userId = 0;      // the Peer's userId (P12 of the net declaration: the product maps it)
    M message;
};

class NetEntry {
    // A World message M a client sends to the server. The client's product writes M into its Message<M>; the client
    // sends each one on the Ordered Reliable channel while it is connected; the server writes FromPeer<M> into its
    // Message<FromPeer<M>>.
    template <class M>
    void ClientMessage(std::string name, Codec<M> codec);
};
```

- **Client**：`CollectClientMessages:<名字>`（`Main`／`PostUpdate`，照 `CollectServerMessages` 的位置）用自己的游標讀 World 的 `Message<M>`，交給連線；`SendNet` 在可靠通道上送，種類 `ClientMessage = 7`（`Replication.cpp:69` 加一個）。沒連上時寫的訊息丟掉並計數（新計數，名字實作時照 `NetReplicaState` 的計數取）。標 `authority.OneEndOnly`（讀遊戲的訊息、只在一端）。
- **Server**：收到的在 `ReceiveNet` 解出，`DeliverClientMessages:<名字>`（`Main`／`PreUpdate`）寫進 `Message<FromPeer<M>>`；讀不了的計 `PeerLedger` 的 `Malformed`（NT-8 現有的理由）。標 `authority.OneEndOnly`。
- **登記**：`M` 由作者在兩端登記成 Message（照 `ServerMessage`）；`FromPeer<M>` 由 `NetEntry` 在伺服器登記（作者不必知道這個型別怎麼登記）。
- **協議**：`kNetProtocolVersion` 5 → 6（可靠通道多一個種類，舊 Client 要被 `ProtocolMismatch` 擋下）；協議雜湊收 Client 訊息的名字、順序、codec 版本，和伺服器訊息分開算（方向不同，同名不會撞）。
- **大小**：一則訊息走可靠通道的分片（`Connection.hpp:21-25` 的 pieces），上限照現有的 `maxMessageBytes`；不另設。
- **順序**：同一條可靠通道上，Client 訊息照寫入順序到；和輸入（Unreliable）之間不保證先後（Unity `IRpcCommand.cs:75-79` 同樣聲明）。
- **不做**：請求編號與冪等是遊戲的（遊戲把編號放在 `M` 裡，第 6.3 節）；net 只保證傳輸層不重複（NT-3 現有）。不回滾、不進 digest：Client 訊息不是輸入，不綁 tick（要綁 tick、要預測的走輸入，背包研究第 39 行的分法）。

### 5.3 和現有條文

- NT-1 (3)「複製」→ 加「遊戲的訊息（兩個方向）」；NT-3 補「Client 訊息的傳輸鍵同可靠訊息；請求的冪等由產品放在訊息裡」；NT-6：沒有 `ClientMessage` 登記的 World 什麼都不多（守衛照 NT-6 現有的比法）。
- RC-NT14（新）：有點名的產品需要 Client 訊息和某個 tick 綁定、或要 Client 預測它的結果（那它應該是輸入，不是訊息）；或 Client 訊息和輸入的先後成了判定的前提。

### 5.4 協議版本 6 的牽動（修訂 1；查到 2026-12-01 的 origin）

- **程式**：常數只有一處，`engine/modules/net/include/engine/net/Handshake.hpp:33`（上面 `:24-32` 的版本沿革加一行「6：可靠通道多一種 Client 訊息」）。比對在 `CompareFacts`，照數字比，不改。測試只有 `tests/common/net/SessionTests.cpp:110` 用到，寫成 `kNetProtocolVersion + 1`，不改。#393 已合併的 net 程式除了這個常數，沒有讀版本號的地方。
- **協議雜湊**：產品的協議雜湊**不含** `kNetProtocolVersion`（`engine/modules/net/src/Replication.cpp:23-43` 的 `NetRegistry::Hash`；門宣告第 494 行的更正）。所以核心 PvP 的 `report` 行裡的協議雜湊變，是因為多了登記（遊戲的兩種 `ServerMessage` 以 `m:` 進雜湊，`ClientMessage` 用新的前綴、和 `m:` 分開，第 5.2 節），不是因為版本號（第 8.4 節 J-3、第 9 節照這個改）。
- **文件**：`net.zh-Hant.md:120` 的「網路協議版本」那一列還寫 4（#393 升到 5 時沒改到）；第 6 步一起改成 6，沿革補 5、6。
- **開著的 PR**（2026-12-01 的 head）：#384 `2132e237`、#390 `b1c9d8a7`、#394 `b8198dff`、#397 `8368330e`、#400 `02df5b01`、#401 `b72a1b9d`、#402 `bd527be3`、#403 `83100e85`——都**不碰** `engine/modules/net/**`、`tests/common/net/**`、`net.zh-Hant.md`、`Handshake.hpp`。I2（#401）的撿起走每 tick 的輸入，寫明「不碰 net」（它的第 103 行）；#402 寫明 net 的協議雜湊不受影響（它的第 279 行）。現在沒有別的卡也要升版本號；之後若有，兩邊都改 `Handshake.hpp:33`，後合的取較大的號、沿革各寫一行。
- **執行中的程式**：版本不同的 Client 與 Match 互相拒絕（`ProtocolMismatch`），這正是升版的目的；每次升版都一樣（#393 升到 5 時也是）。要注意的：
  - Linux 主機（192.168.3.20，`~/Workspace/` 下）、區網試玩包、場次腳本裡**存檔批合併前建的執行檔**，和合併後建的連不上；跨機器的試玩（例：Windows 的 Client 連 Linux 的 Match）兩端要用同一個 commit 重建。
  - `network` 標籤的測試（worker、`*_cross`）兩端從同一棵樹建，不受影響；只在本機跑的規則不變。
  - CI（L1）每次都從同一個 commit 建兩端，不受影響。
- **Go 服務**：不碰 net 協議（Gateway、房間、分配 Match 只講 HTTP 與 Match 的命令列），不受影響。

---

## 6. 設計：遊戲的部分

### 6.1 Client 存檔的檔案（格式與版本）

- **位置**：`<資料目錄>/save.json`（和現在的 `solo-save.json` 同一個資料夾，`Screens.cpp:269-271` 的 `dataDirectory`；函式改名 `SavePath`）。單機、聯機同一份（P1）。
- **格式**（JSON Module；version 1，新格式的第一版）：

```json
{
  "version": 1,
  "carried": [
    { "item": "nailer_v2", "slot": "primary", "rounds": 12 },
    { "item": "nail_ammo", "slot": "pocket_1", "count": 120 }
  ],
  "stash": [
    { "item": "nail_ammo", "count": 30 }
  ],
  "record": { "games": 3, "deaths": 5 }
}
```

- `carried`（身上）：每件＝S7 的一件（`CarriedItem`）：`item`（S2 的 `id`）、`slot`（S5 的格名）、`rounds`（有彈匣的武器）、`count`（可堆疊的）；0 的欄不寫。順序沒有意思（格名決定位置）。
- `stash`（倉庫）：每件＝物品 `id`＋實例狀態，**沒有** `slot`（倉庫還沒有格子；格子是 I4／I5 的，到時倉庫的格式升版）。
- `record`（戰績，E1 已定，`-save-loadout-e`）：`games`（局數）、`deaths`（死亡數），都是非負整數；必填（新存檔寫成 `{"games": 0, "deaths": 0}`），缺了或型別不對是 `BadSave`。計數時機見第 6.7 節。
- **讀**：檔案不在＝新玩家＝空存檔（`carried`、`stash` 空，P17）。`version` 不是 1、JSON 壞了、欄位型別不對、`carried` 有沒有 `item` 或 `slot` 的件 → **讀取失敗**，原因寫在錯誤裡（`SaveFailureCode::BadSave`，沿用現在 `SoloSaveFailureCode` 的四種，型別改名）。存檔層**不檢查**物品 `id` 認不認得、格放不放得下：那是進場時 `PlanCarried` 的判斷（I1），存檔照原樣保存（之後版本可能認得）。
- **讀不了時**：不讓進場（單機、聯機都一樣），房間畫面顯示原因；**不覆蓋**讀不了的檔（之後寫會毀掉玩家的資料）。
- **寫**：一律整份寫、先寫暫存再改名（`WriteLocalText`，第 1.2 節）。
- **舊檔**：`solo-save.json` 不讀、不刪（卡片自判，第 12.1 節）。

**型別**（`games/object_fps_pvp/include/object_fps_pvp/client/Save.hpp`，取代 `SoloSave.hpp`）：

```cpp
struct StashedItem final { std::string item; std::uint32_t rounds = 0; std::uint32_t count = 0; };
struct PlayerRecord final { std::uint64_t games = 0; std::uint64_t deaths = 0; };
struct PlayerSave final {
    std::vector<world::CarriedItem> carried;  // S7
    std::vector<StashedItem> stash;
    PlayerRecord record;                       // E1 (v8-arch-gyo2-save-loadout-e)
};
Result<PlayerSave, SaveFailure> ReadSave(const std::string& path);     // missing file: the empty save
Result<void, SaveFailure> WriteSave(const std::string& path, const PlayerSave& save);
```

`PlayerSave` 這個名字從 `match::` 搬到 `client::`（舊的整個拿掉，第 6.7 節）。

### 6.2 單機的讀寫時機

1. **進場**（單人房按開始，換到 `SoloGame` 之前）：`ReadSave`。失敗 → 留在單人房、顯示原因。成功 → `carried` 經 `MatchWorld`／Local 的選項放進 `CarriedAtEntry.byUser[本機使用者]`（I1 的入口，`PvpWorld.hpp:223-225`）；Client 記住這份進場清單。
2. **進場時被拒的件**：`SpawnLocalPlayer` 用完清單後，`CarriedAtEntry.refused` 有東西 → Frame World 寫一次：把那幾件從 `carried` 移到 `stash`（`rounds`、`count` 照原樣）。沒有被拒的就不寫。找回是哪幾件用清單裡的位置：`CarriedRefusal` 加一個 `index`（在清單裡的第幾件，I1 的型別，加欄不改形，第 6.10 節）。
3. **這局結束**（現在＝單人撤離，`Evacuate`）：讀這一局模式的 `result.write_back`（第 6.5 節）。寫回 → `carried` ＝ `CarriedOf(玩家)`（第 6.5 節）；不寫回（D2：這局不改存檔）→ `carried` 不動，也就是進場那份（進場被拒的件已在第 2 點移到倉庫）。戰績照第 6.7 節（局數 +1、死亡數加上這局的；E1）。寫一次。
4. **中途退出、當機、死亡**：不寫。死亡後重生，物品留在身上（I1 的重生規則），撤離時照 3。

### 6.3 聯機上繳的協議

**遊戲的訊息**（`games/object_fps_pvp/include/object_fps_pvp/world/CarriedWire.hpp`，codec 由遊戲寫，兩端同一份）：

| 訊息 | 方向 | 內容 | 走 |
|---|---|---|---|
| `HandInCarried` | Client → Match | `request`（uint64，這次進場的編號，Client 進場時隨機取）、`items`（`CarriedItem` 的清單） | `NetEntry::ClientMessage`（第 5 節） |
| `CarriedReceived` | Match → 那一個 Client | `request`、`refused`（被拒的件：清單裡的位置＋原因文字） | `NetEntry::ServerMessage`，`recipient`＝那個 Peer |
| `CarriedOut` | Match → 那一個 Client | `items`（`CarriedItem` 的清單：這局帶出來的身上） | 同上 |

- **wire 上用字串的 `id` 與格名**（不用表的索引）：被拒的一件可能是 Match 的表裡沒有的 `id`，索引表示不了；三個用處同一份資料（P10）。長度上限：`id` 64 bytes、格名 32 bytes（S2、S5 的上限），件數用 u16。這是 wire 的安全上限，不是玩法的數量（P13）。

**Client（`MultiGame` 的 Sim World，net client 角色）**：
1. 進場前（房間按開始、換到 `MultiGame` 之前）`ReadSave`；失敗 → 不進、顯示原因。成功 → 記住進場清單（`carried`）與新的 `request`，放在 Frame World 的 Resource（例 `EntryCarried{request, items, refused}`），這一局結束或離開時丟掉。進場清單有兩個用處：每次連線上繳時送它（第 2 點）；這局結束、模式說不寫回時，用它把「身上」還原（第 6.5 節，D2）。只在記憶體：當機時沒了，這和「當機＝死亡＝全丟」一致，不另寫磁碟。
2. 每次這一局的連線建立（Client 的 `PeerConnected`；重連也是）→ 寫 `HandInCarried{request, items}`（同一局永遠同一個 `request`、同一份清單）。
3. 收到 `CarriedReceived`，`request` 相同、而且這一局還沒處理過 → 交給 Frame World 寫檔：`carried` 清空、`refused` 那幾件移到 `stash`、局數 +1（第 6.7 節）。寫成功 → 繼續玩；**寫失敗 → 主動離開這一局**（回大廳、顯示原因）。之後再收到的 `CarriedReceived` 不理。
4. Sim World 收訊息、Frame World 寫檔，中間照現在 `ClientView` 的交換（`ClientWorld.hpp:17` 一帶的說明）；寫檔不在 Sim World 的執行緒做。

**Match**：
1. 新 System `TakeHandIns`（`Main`／`Update`，在 `SeatPlayers` 之前）讀 `Message<FromPeer<HandInCarried>>`，每則照這個表：

| 情況 | 做什麼 |
|---|---|
| 這個使用者用過這個 `request`（這一場裡） | 不再生成；那個使用者若沒有玩家，放一份**空**清單讓他入座；回同一份 `CarriedReceived`（記下的拒絕） |
| 這個使用者在場上、`request` 不同 | 整份拒絕（每件原因「already seated」），回 `CarriedReceived` |
| 其他 | `CarriedAtEntry.byUser[userId]` ＝ `items`，記下 `request` |

2. `SeatPlayers` 改兩處：
   - **入座的條件**：`PeerConnected` 時那個使用者已經有清單（上繳到了，或測試與 A/B 經選項給的）才入座；還沒有的連線先等著（記在 `SeatedPlayers`），等清單到了的那一幀入座。沒有逾時（卡片自判，第 12.1 節）。
   - **清單用一次**：`SpawnCarried` 用完 `byUser[userId]` 就拿掉（Match 不留玩家資料，P5；也避免玩家被刪後重連時再生成一次——I1 現在會，第 1.4 節）。拒絕照 I1 記進 `refused`，同一 System 寫 `CarriedReceived`（`recipient`＝這個 Peer）。
3. **記下的 `request`**：每個使用者這一場最後一個用過的 `request` 與它的拒絕，留到 Match 結束。它是協議的收據，不是玩家的物品資料（P5 的「不留玩家資料」指的是存檔內容）。
4. **離場**：`SeatPlayers` 刪掉沒人接手的玩家時（`PvpWorld.cpp:895`），**同一個 System 也刪掉他身上的物品**（`HeldItems`）。理由：離場＝死亡＝全丟（P3）；物品刪掉、不掉在地上，所以「收到」在路上遺失時也沒有複製（第 4 節）。I2（#401 第 4.8 節）也查到這個缺口，建議 I1 處理、I1 沒處理就 I2 第 1 步做（同一個做法）；所以本批開工時先看 I1、I2 合併後的程式：已經有了，本批只加第 8.1 節的案例，不重寫。死亡掉落、撤離時的物品處理 I2 已排到「背包／容器／搜屍（I4 起）」那段（`-inventory-i2-q4`）；到時若改成「離場也掉在地上」，要一起看第 6.4 節的複製路。

**ServerMessage 的順序保證**：`CarriedReceived` 跟在入座那個 tick 的結構更新後面到（第 1.3 節），所以 Client 收到時，玩家與物品已經在 Client 的 World 裡。

### 6.4 斷線、當機的語意（聯機）

- **「收到」之前**：存檔沒動。Match 那邊若已入座，連線結束時玩家與物品刪掉。
- **「收到」之後**：存檔的「身上」已空；任何離開（斷線、當機、Esc、強制關閉）都一樣：Match 刪掉玩家與物品，Client 不再寫物品。
- **已知縫**（P14 原型接受，寫明）：
  - 「收到」在路上、Client 再也不連回來：Match 刪了物品、Client 的「身上」還在 → 玩家**保住**東西（不是複製：Match 那份已刪）。只有離場的物品掉在地上、又被別人撿走時才會變成複製，所以第 6.3 節選「刪掉」；之後 I4 段若改成「離場也掉」，這條縫要一起處理。
  - 同一個資料目錄同時開兩個 Client：沒有檔案鎖，後寫的蓋掉先寫的（卡片自判）。
  - 存檔在玩家電腦上，可以手改（使用者已接受）。

### 6.5 這局結束與結算回傳

- **Match 端入口**：Resource 或訊息「這個使用者的這局結束了」由遊戲或地圖的規則寫（P7、P9；決策點 G 已定 G1，`-save-loadout-g`：本批不寫死誰寫、出貨的遊戲裡暫時沒有人寫，由測試驅動；第一個寫的是帶來「這局結束」的那一批，例：撤離點）。在那之前，聯機的撤離照舊＝離開＝死亡、不寫回。新 System `SettleRounds`（`Main`／`Update`）對每個：
  1. `CarriedOf(world, 玩家)`：走玩家的 `HeldItems`，每件 → `CarriedItem{Item 的定義的 id, ItemIn.slot 的格名, Magazine.rounds, Stack.count}`，照 S5 的格序排（不照 `HeldItems` 的順序，統合 S4）。拳頭不是物品實體，不會出現（P11）。
  2. `CarriedOut{items}` 送給那個玩家的 Peer。
  3. 同一個 System 刪掉玩家與他的物品（結果送出之後，World 裡不能再有會變的那份）。
- **Client**：收到 `CarriedOut` → Frame World 讀模式的「寫不寫回」：寫回 → `carried` ＝ `items`；不寫回（D2，`v8-arch-gyo2-save-loadout-d`：這局不改存檔）→ `carried` ＝ 進場清單扣掉 `CarriedReceived` 的 `refused` 那幾件（被拒的件在「收到」時已移到倉庫，再放回「身上」就變成兩份），`items` 不用。戰績照第 6.7 節（死亡數同一次寫；E1）。寫一次，然後離開這一局（回大廳）。若寫的時候 `carried` 不是空的（只會在同一資料目錄開兩個 Client 時發生），原本的移到 `stash`，不丟。
- **單機**同一個 `CarriedOf`、同一個「寫不寫回」的讀法（第 6.2 節第 3 點）。單機與聯機的「不寫回」結果相同：「身上」＝進場那份扣掉被拒的件。
- **中途離開**（聯機）不是這局結束：照 P3 是死亡、全丟，不論模式寫不寫回（D2 的「還原」只在收到 `CarriedOut` 時做）。
- **「寫不寫回」的設定**（決策點 C 已定 C1，`v8-arch-gyo2-save-loadout-c`）：模式規則表的新種類 `result`。
  - **檔**：`assets/object_fps_pvp/rules/` 下，`{ "version": 1, "write_back": true }`。兩個模式的值相同就共用一個檔（照 `movement_rules.json` 的共用法）；不同就各一個（`core_pvp` 填 `true`，PvP 的結果是要帶出去的；`sandbox` 填 `false`，D2 已定，`-save-loadout-d`）。值不同，所以兩個檔：`rules/result_write_back.json`（`core_pvp`）、`rules/result_no_write_back.json`（`sandbox`）。
  - **模式檔**：`core_pvp.json`、`sandbox.json` 的 `rules` 都加 `"result": "rules/…"`。
  - **讀法**（`src/world/Modes.cpp`）：認得的種類加 `result`（`:143-144` 的清單；I1 合併後是 `movement`、`damage`、`death`、`result`）。**必填**：模式的 `rules` 沒有 `result` → 讀取失敗「rules names no result rules」（照 `:161` 的 `movement` 必填的寫法；程式不留預設，`-weapon-data-a` 的精神）。`version` 不是 1、沒有 `write_back`、`write_back` 不是布林、多出不認得的鍵 → 讀取失敗，原因寫明是哪個檔、哪個鍵（照 `movement`、`damage` 表的讀法）。
  - **放哪**：讀進 `ModeContent`（新欄 `result`，型別 `sim::ResultRules{bool writeBack}`，和 `movement`、`damage` 並列），單人與聯機的 Client 都從自己載入的模式讀。
  - **雜湊**：進 `rulesDigest`（`Modes.cpp:186-203` 的 `RulesDigest` 多收這張表），兩端一致；Client 讀自己的那份（和 Match 的由 `rulesDigest` 保證相同），Match 不必在訊息裡帶。
  - **範圍**：只管「這局結果寫不寫回」。「這局怎樣算結束」不在這張表（G1：由帶來它的那一批定）。地圖檔（arena）不加任何欄位。
  - **已知的取捨（使用者知情接受）**：`core_pvp` 的 `arenas` 是空＝全部地圖、包含訓練圖；在 `core_pvp` 下玩訓練圖照 `core_pvp` 的 `write_back`。要排除得另改 `core_pvp` 的地圖清單，不在本批。
- **結算的內容**（帶出的戰利品、擊殺數…）是遊戲層的畫面，本批不做（P7）；`CarriedOut` 只帶存檔要的那一塊。帶來「這局結束」的那一批可以在旁邊加它自己的訊息。

### 6.6 Match 的資料結構與 codec（P5）

`CarriedItem`（I1）、`CarriedWire.hpp` 的三種訊息與 codec 在 `object_fps_pvp_world`（兩端共用的程式庫）；Match 只在記憶體裡經過（收到 → `CarriedAtEntry` → 生成 → 拿掉），不寫磁碟、不經任何服務。

### 6.7 撤掉 D7 存檔服務

**刪**：
- C++：`match/PlayerSave.hpp`／`.cpp`、`match/SaveSync.hpp`／`.cpp`、`world/MatchSaves.hpp`／`.cpp`；`match_main.cpp` 的 `--saves`、`WithMatchSaves`、失敗記錄（第 1.1 節的行）；`client/Gateway.hpp` 的 `SaveAnswer`、`ParseSave`，`Gateway.cpp` 的 `SaveRequest`、`ParseSave`；`LobbyScreen.cpp` 經 Gateway 讀戰績的那一路（每 5 秒的呼叫、`RecordText(SaveAnswer)`）；`CMakeLists.txt` 的三個來源檔與註解；Match 若不再用 `GYO::Http` 就拿掉連結（實作時看）。
- 測試：`PlayerSaveTests.cpp`、`SaveSyncTests.cpp`、`world/SavesTests.cpp`；`ClientTests.cpp` 裡大廳讀戰績的呼叫（`:2248`、`:2774`）改成讀本機存檔。
- Go：`services/saves/`（整個）；`gateway.go` 的 `Saves` 設定與 `GET /v1/saves/me`；`matches.go`、`local.go` 的 `Saves`／`--saves`；`stack.go` 起 saves 服務的那段；`cmd/services/main.go` 的 `saves` 子命令與 `--saves`；對應的 Go 測試行（`gateway_test.go:45`、`stack_test.go:343-348`）。
- 突變：`mutations.json` 裡 find 在被刪檔案的條目一併拿掉（第 8.3 節列為改判定）。

**戰績改放哪裡**（決策點 E 已定 E1，`v8-arch-gyo2-save-loadout-e`）：Client 存檔的 `record{games, deaths}`。

| | 局數 `games` | 死亡數 `deaths` |
|---|---|---|
| 單機 | 這局結束（撤離）時 +1，和「身上」同一次寫；不論寫不寫回 | 同一次寫，加上這局的（`ClientView::deaths`，現有） |
| 單機中途離開、當機 | 不加（現在的行為：只有撤離才記） | 不加 |
| 聯機 | 收到 `CarriedReceived` 時 +1，和清空「身上」同一次寫（進了場才算一局） | Client 數自己玩家的死亡（新的 Frame 計數，照 `CountLocalDeaths` 的判法、`PvpWorld.cpp:124` 的 `CountDeath`，讀複製來的 `PlayerCombat`）；離開這一局時寫：收到 `CarriedOut` 時和「身上」同一次寫，正常離開（Esc、連線結束回大廳）時另寫一次、只動 `deaths` |
| 聯機當機 | 已在「收到」時加過 | 這一局的沒記到（使用者知情接受：從 Match 權威變成盡量記） |

- 每次寫都是「讀現在的檔 → 改 → 整份寫」，不蓋掉別的欄。
- 大廳與單人房讀本機存檔顯示，文字照現在（大廳「戦績：出撃 n 回・死亡 n 回」、「まだありません」；單人房「出撃 n 回・死亡 n 回」），只是來源從 Gateway／`solo-save.json` 換成 `save.json`；讀不了時顯示原因（照第 6.1 節）。大廳不再每 5 秒問 Gateway，在進大廳時讀一次。
- 舊的 `solo-save.json` 不搬：戰績從 0 開始（使用者知情接受，第 12.1 節）。

**文件**：`games/object_fps_pvp/docs/gateway-declaration.zh-Hant.md` D7 標「撤回（`v8-arch-gyo2-save-loadout-rules`）」並指向本宣告；第 37 行段 4、第 60 行 saves 服務、第 76 行 `GET /v1/saves/me`、第 123-125 行跟著改；`gateway-client-handoff.zh-Hant.md` 第 4 節；`game-flow-declaration.zh-Hant.md` P7、3.3、第 36-38 行。舊 dev_log 不改。

### 6.8 存檔不進每幀狀態，不影響回滾與權威 digest

- 存檔只在進場讀一次、在這局結束（或「收到」）寫一次；都在 Frame World，不在固定步裡。
- `CarriedAtEntry` 的 `HashValue` 是空的（I1，`Carried.cpp:9`），`SeatedPlayers` 新加的等待與收據也不進 hash；進 digest 的只有生成出來的物品實體（I1 已經算進）。
- 兩個訊息（`CarriedReceived`、`CarriedOut`）在 Client 上不回滾：`DeliverServerMessages` 標 `OneEndOnly`、在 `PreUpdate`，不在回滾重算的範圍；`HandInCarried` 不是輸入。
- `CarriedOf` 只讀。
- 權威 hash 不依賴數量（P13）：件數、格名、`id` 都來自資料；wire 的上限只是安全上限。
- 入座的時間點本來就看連線何時建立（`PeerConnected`），多等一則可靠訊息不改變「Match 決定、Client 照收」的分工。

### 6.9 範圍的限界（本批不做）

- 「身上」↔「倉庫」搬東西的畫面（整備畫面）：之後的批（商人批或整備批，開卡時定）。本批之後，倉庫只會因為「進場被拒」而有東西。
- 結算畫面、結算內容（P7）。
- 「這局結束」的規則本身（G1 已定，`-save-loadout-g`）：聯機撤離點等，由帶來它的那一批做。
- 商人（商人批）。
- 倉庫的格子（I4／I5）。

### 6.10 和 I1、I2 的介面依賴

| 用到的 | 在哪 | 本批怎麼改 |
|---|---|---|
| `CarriedItem`、`CarriedAtEntry`、`PlanCarried` | I1 `Carried.hpp` | 不改形；`CarriedRefusal` 加 `index`（加欄） |
| `SpawnCarried`、`SeatPlayers`、`SpawnLocalPlayer` | I1 `PvpWorld.cpp` | 入座等清單、清單用一次；離場刪物品（I1 或 I2 已做就不重寫，第 6.3 節） |
| `ItemIn`、`HeldItems`、`Item`、`Magazine`、`Stack`、S5 的格序 | I1 | 只讀（`CarriedOf`） |
| 模式規則表的種類 | `Modes.cpp`（I1 加 `death`） | 加 `result`（必填，第 6.5 節）；I1 合併後照 `death` 的加法 |
| 死亡掉落、撤離時的物品處理 | I2 #401 排到 I4 段（`-inventory-i2-q4`） | 本批不碰；離場刪物品和它的關係見第 6.4 節 |

I1 合併時介面和這張表不同 → 停（第 11 節）。

---

## 7. Design Invariants 與相關文件的改動（草稿；最終文字在合併前核准時定）

- **net 頁**（`net.zh-Hant.md`）：第 8 節「伺服器訊息」旁加「Client 訊息」一段（第 5.2 節的內容）；NT-1、NT-3、NT-6 補句、RC-NT14（第 5.3 節）；`kNetProtocolVersion` 6 的一行。
- **gateway 宣告**：D7 撤回（第 6.7 節）。
- **game-flow 宣告**：P7 改成「存檔在 Client，單機聯機共用（`-save-loadout-rules`）」；3.3 的撤離與存檔檔名。
- **模式配置宣告**（`mode-config-declaration.zh-Hant.md`）：規則表種類加 `result` 一行（必填，「這局結果寫不寫回存檔」，`-save-loadout-c`）。
- **統合宣告**：S7 的「定義者」欄補「存檔批：Client 端、wire（`HandInCarried`、`CarriedReceived`、`CarriedOut`）」；不改形狀。
- **RC（本批新增，記在本宣告與 game-flow 宣告）**：
  - RC-SAVE1：要跨裝置共用存檔、或要防作弊 → 存檔要回到伺服器端（推翻本批的「存檔放 Client」）。
  - RC-SAVE2：一份「身上」大到可靠通道的一則訊息放不下。
  - RC-SAVE3：要讓 Match 暫存結算、讓斷線的 Client 重連拿回（推翻 P4）。
- dev_log：實作那天的日期，和實作同一變更提交。
- v2 `README.md`：本宣告一行（本稿已加）。

---

## 8. 判定、測試與突變

### 8.1 案例（外部可驗；本機＋L1 三平台；network 標籤的只在本機）

**net**（`tests/common/net/`，`cpu` 標籤，`MemoryLink`；標記 `[nc-…]`）：
- 一則 Client 訊息到伺服器的 `Message<FromPeer<M>>`，`peer` 與 `userId` 對；三則照順序到；兩個 Client 各送，伺服器分得出誰送的。
- 大於一個 datagram 的訊息完整到（分片）。
- 沒連上時寫的訊息不送、計數 +1。
- 讀不了的 bytes → `PeerLedger` 的 `Malformed` +1，伺服器 World 不收到。
- 加一個 Client 訊息登記 → 協議雜湊變；兩端登記不同 → `ProtocolMismatch`；`kNetProtocolVersion` 6。
- 沒有 `ClientMessage` 登記 → World 的登記和現在逐項相同（NT-6）。

**存檔檔案**（`tests/object_fps_pvp/client/SaveTests.cpp`，`cpu`）：
- 寫了再讀，三塊相同；0 的欄不寫；倉庫的件沒有 `slot`。
- 沒有檔＝空存檔；`version` 2、壞 JSON、`carried` 缺 `slot` → `BadSave`，錯誤看得出原因。
- 不認得的物品 `id` 照原樣讀寫（存檔層不檢查）。

**模式的 `result` 表**（`tests/object_fps_pvp/RulesTests.cpp` 或模式讀取的既有測試檔，`cpu`）：
- 出貨的兩個模式都讀得到 `result`，值照資料（`core_pvp` 為 `true`、`sandbox` 為 `false`）。
- 模式的 `rules` 沒有 `result` → 讀取失敗，錯誤寫「no result rules」。
- `version` 2、沒有 `write_back`、`write_back` 是字串、多一個不認得的鍵 → 讀取失敗，錯誤看得出哪個檔、哪個鍵。
- 只改 `write_back` 的值 → `rulesDigest` 變；Client 與 Match 的 `write_back` 不同 → 內容比對不合（照現有的 `rulesDigest` 不合的路）。

**單機**（`tests/object_fps_pvp/world/LocalTests.cpp` 與 `client/ClientTests.cpp`，`cpu`）：
- 存檔的「身上」進場後成為玩家的物品（格、彈匣、疊數）。
- 一件被拒 → 那件移到倉庫、其他照放、寫一次。
- 撤離、寫回 → 「身上」＝玩家現在的；撤離、不寫回 → 「身上」不變；中途離開 → 檔案沒被寫（比對修改前後的 bytes）。
- 死亡重生後撤離 → 照撤離的規則（物品留在身上）。
- 存檔讀不了 → 不進場、顯示原因、檔案沒被改。
- 戰績：撤離（寫回、不寫回各一次）→ `games` +1、`deaths` 加上這局的死亡數；中途離開 → `record` 不變。

**聯機**（`tests/object_fps_pvp/world/` 的 Match＋Client 組合，`MemoryLink`，`cpu`；`UdpLink` 的一案標 network、只在本機）：
- 上繳 → Match 在清單到了的那一幀才入座（之前沒有玩家實體）→ `CarriedReceived` → Client 的存檔「身上」空、局數 +1。
- 握手被拒、逾時 → 存檔沒被改。
- `CarriedReceived` 之前斷線、重連、同一個 `request` → Match 不再生成、空手入座、回同一份拒絕；物品實體數守恆（沒有多出來）。
- 已在場上的使用者用另一個 `request` 上繳 → 整份拒絕 → 那個 Client 把整份移到倉庫。
- 離場 → Match 裡玩家與他的物品都沒了（沒有沒 `ItemIn`、沒 `OnGround` 的物品實體）。
- 玩家被刪後重連 → 不再從舊清單生成（清單用一次）。
- `SettleRounds` → `CarriedOut` 內容＝離開前身上的（格序、彈匣、疊數）；Match 同一 tick 沒有那個玩家與物品；Client 照「寫回」寫 `items`；照「不寫回」（D2）寫進場清單扣掉被拒的件，`items` 不進存檔。
- D2 的邊角：進場時有一件被拒、這局結束且不寫回 → 那一件只在倉庫、不回「身上」（不變成兩份）；不寫回時中途離開 → 「身上」仍是空的（全丟）；不寫回時 Client 在結束前當機 → 「身上」空的（進場清單只在記憶體）。
- 戰績：收到 `CarriedReceived` → `games` +1；死亡兩次後正常離開 → `deaths` +2、其他欄不變；收到 `CarriedOut` → `deaths` 和「身上」同一次寫；Client 在離開前被關掉 → 這局的 `deaths` 沒加（寫明的取捨）。
- 收到 `CarriedReceived` 但寫檔失敗（測試給一個寫不了的路徑）→ Client 離開這一局，檔案是舊的。
- 拳頭（#397 合併後才有）不在 `CarriedOut` 裡：#397 若先合，本批補一案；若後合，交給 #397（第 10 節）。

**D7 撤掉**：
- Go：`/v1/saves/me` 回 404；`stack` 起來後沒有 saves 服務；`services saves` 不認得的子命令。
- `object_fps_pvp_match --saves …` → 不認得的參數、結束碼非 0。
- 大廳與單人房顯示本機存檔的戰績（E1）：`record` 是 0 時顯示「まだありません」；有值時顯示「出撃 n 回・死亡 n 回」；不再對 Gateway 發 `/v1/saves/me`。

### 8.2 突變（`games/object_fps_pvp/docs/mutations.json`、`docs/architecture/target/v2/scripts/net_mutations.json`；D184：只跑新的與相關的）

新增約 22 個（前綴 `sv-`、`nc-`）：
- net：Client 訊息不交給連線；伺服器不寫 `FromPeer`；`peer` 或 `userId` 填錯；沒連上時不計數；協議雜湊不收 Client 訊息；`Malformed` 不計數。
- 存檔：讀時不檢查 `version`；0 的欄照寫；倉庫寫出 `slot`；讀不了時照樣進場；讀不了時覆蓋檔案。
- 上繳：入座不等清單；清單用完不拿掉；用過的 `request` 再生成一次；在場上的使用者另一個 `request` 照收；離場不刪物品；寫檔失敗不離開；被拒的件不移到倉庫。
- 結算：`CarriedOf` 照 `HeldItems` 的順序而非格序；結果送出後不刪玩家；Client 不看「寫不寫回」；不寫回時寫 `items` 而不是進場清單；不寫回時還原整份進場清單（含被拒的件）；不寫回時寫空清單（忘了進場清單）。
- 戰績：「收到」時不加局數；正常離開時不寫死亡數；不寫回時連戰績也不寫；寫戰績時蓋掉「身上」。
- 模式：`result` 不必填（沒有就當寫回）；`write_back` 不進 `rulesDigest`；不檢查 `write_back` 的型別。

拿掉的：find 在 `PlayerSave.cpp`、`SaveSync.cpp`、`MatchSaves.cpp` 的條目，與 `LobbyScreen.cpp`、`Gateway.cpp` 裡讀戰績的條目（第 8.3 節）。

### 8.3 判定的變更與改判定的檢證

| 改的判定 | 守過的性質 | 放鬆的面 | 收緊的面 | 放鬆的性質是否仍被別的判定守住 | 根據與證據 |
|---|---|---|---|---|---|
| 刪 `PlayerSaveTests`、`SaveSyncTests`、`world/SavesTests`、Go `saves_test.go` 與相關突變 | Match 讀寫存檔服務的格式、冪等、重試、離場寫回 | 這些行為整個不存在了（使用者撤掉 D7） | — | 不需要：性質所屬的功能被使用者拿掉；存檔的正確性改由第 8.1 節「存檔檔案」「單機」「聯機」守 | HANDOFF `-save-loadout-rules`（存檔服務選 A） |
| `gateway_test.go:45`、`stack_test.go:343-348`：`GET /v1/saves/me` 從 200 改成 404 | Gateway 只讓玩家讀自己的存檔、不讓寫 | 讀的路沒了 | 「沒有這條路」本身變成判定 | 寫的路（`PUT` 404）照舊被判；讀的需求改由本機存檔滿足 | 同上 |
| `ClientTests.cpp:2248`、`:2774`：大廳讀戰績從 Gateway 改成本機存檔 | 大廳顯示戰績 | 不再驗 Gateway 呼叫的組成 | 驗本機存檔的值顯示正確 | 呼叫組成的其他判定（房間列表等）不動 | 同上、決策點 E |
| 測試用的模式文字（`tests/object_fps_pvp/world/WorldTestSupport.hpp:330` 的 `kShippedRules` 與各測試自寫的模式 JSON）加 `"result"` 一項 | （不是判定，是測試的輸入資料）模式讀得起來 | — | — | 判定的期望值不改；`result` 變成必填後，沒加的輸入會讀取失敗，所以一起補 | 第 6.5 節 |
| `ClientTests.cpp:2109`：單機撤離讀 `solo-save.json` v1 → 讀 `save.json` v1（新格式） | 撤離時寫了存檔 | 舊格式的欄（`matches`、`lastWrite`） | 多驗「身上」的內容 | 戰績照驗（E1，`-save-loadout-e`） | 第 6.1、6.2 節 |
| I1 的 `SeatPlayers` 案例：入座時點 | 連上就入座 | 改成「連上且清單到了」 | 多驗「清單沒到不入座」 | 測試經選項給清單時入座時點不變（同一幀），I1 的既有案例不改期望 | 第 6.3 節 |

**實作第 1 步**把實際改到的測試行列出、交合併前核准；任何既有判定要改值、上表沒列的 → 停（第 11 節）。

### 8.4 受け入れ判定

| # | 判定 | 怎麼看 |
|---|---|---|
| J-1 | 第 8.1 節全部通過，三平台 L1（gyo2 的 L1 有警告計數：不增加警告） | CI |
| J-2 | 第 8.2 節新突變全部被殺，相關的照舊被殺 | 本機 `run_mutations`（背景、加逾時） |
| J-3 | 核心 PvP A/B：權威 digest 逐位元組相同；`report` 行只有協議雜湊變（遊戲多登記三種訊息；協議雜湊不含 `kNetProtocolVersion`，第 5.4 節），其他相同 | `CorePvpScript`，gyo2 合併基準 vs 本分支；證據放主 checkout `build/evidence/gyo2-save-loadout/` |
| J-4 | Go 測試全過；`services` 起得來（沒有 saves） | `go test ./...`（本機與 L1） |

---

## 9. 權威 A/B

A/B 經 `MatchWorld` 的選項給清單（I1 第 6 節的做法）：清單在連線之前就在，入座時點不變、物品生成不變，權威 digest 應逐位元組相同。會變的只有協議雜湊（三種訊息的登記；net 版本號不進協議雜湊，第 5.4 節），`report` 行照第 8.4 節 J-3 比。A/B 的場次沒有中途離場；若腳本最後有斷線，斷線後的 digest 不在比對範圍（照 I1 的比法）。

---

## 10. 子批、模型與檔位；和其他卡的檔案

**上段**（協議、資料格式、Gateway、公開介面）：小模型不用。

```
v8-arch-gyo2-save-loadout
├─ 宣告（本稿）                                                        ｜Opus／high
├─ 第 1 步 net：ClientMessage、FromPeer、協議版本 6、雜湊、計數、[nc-…]  ｜Opus／high
├─ 第 1 步之後 局部的純粹 Code Review（第 1 步的程式範圍）                ｜Fable／high（pure-code-reviewer；本卡判斷：協議的收送，值得跑）
├─ 第 2 步 存檔檔案與型別（Save.hpp）、單機的讀寫、進場被拒移倉庫          ｜Opus／high
├─ 第 3 步 聯機：三種訊息與 codec、TakeHandIns、SeatPlayers 兩處、離場刪物品、SettleRounds、Client 的上繳與寫檔 ｜Opus／high
├─ 第 4 步 撤掉 D7（C++、Go、突變、測試）                                ｜Opus／medium
├─ 第 5 步 測試、突變、A/B                                               ｜Opus／high
├─ 第 6 步 文件（net 頁、gateway、game-flow、模式配置、統合 S7、dev_log）   ｜Opus／medium
├─ 第 7 步 設計審查（批次表〈每批的設計審查〉）                            ｜Opus／high
└─ 純粋な Code Review（整批）                                            ｜Fable／high（navigator 的規則）
```

- 驗證者：計畫沒另指派時照實作者（Opus）。
- 第 4 步用 medium：大多是刪檔與刪引用，後面有 Go 測試、C++ 建置與 L1 把關（ギアボックス原則 4）。
- **實作順序（決策點 B 已定 B2，`v8-arch-gyo2-save-loadout-b`）**：
  1. 宣告核准前：什麼都不動（第 1 步也不動）。
  2. 宣告核准後：先做第 1 步 net 與它之後的局部純粹 Code Review。這一步不依賴 I1、I2；做完先推到本 PR，PR 維持 draft。
  3. I1、I2 都合併後：fetch＋merge gyo2，再做第 2 步起。
  4. 合併：整批（同一個 PR）在 I2 之後合，照 B1。只有使用者本人在主會話說「合併」才合併。
- **第 1 步碰的檔**（B2 的「只碰 `engine/modules/net/**`」照下面讀）：
  - `engine/modules/net/**`：程式。
  - `tests/common/net/**`：net 自己的測試，第 8.1 節的 `[nc-…]`。
  - `docs/architecture/target/v2/scripts/net_mutations.json`：net 的突變清單，第 8.2 節的 `nc-`。
  
  後兩樣是 net 自己的判定，沒有它們，第 1 步就沒有外部可驗的測試（AGENTS §3）。`net.zh-Hant.md` 與 dev_log 留到第 6 步。除了這三處，其他檔一律不碰（第 11 節）。
- 時間估計：第 1 步 1 天、第 2 步半天、第 3 步 1.5 天、第 4 步半天、第 5 步 1 天、第 6～7 步半天，共約 5 天。

**和其他卡碰不碰同一批檔**：

| 卡 | 它改的（查到的） | 本批改的 | 重疊與處理 |
|---|---|---|---|
| I1 #390（`claude/infallible-mayer-554ad2`，實作中） | `world/Carried.*`、`PvpWorld.cpp`／`.hpp`、`ClientWorld.cpp`／`.hpp`、`modes/*.json`、`rules/death_rules.json`、物品與武器資料 | `Carried.hpp`（加 `index`）、`PvpWorld.cpp`（`SeatPlayers`、`SpawnCarried`、`SpawnLocalPlayer`、新 System）、`ClientWorld.cpp`（撤離、交換）、`Modes.cpp`、`modes/*.json`、`rules/` 的 `result` 表 | **重疊**。本批在 I1 合併後才動這些檔（fetch＋merge gyo2，不 rebase） |
| I2 #401（`claude/gyo2-inventory-i2`，宣告，head `b72a1b9d`） | 撿起（`Interacted`、`OnGround`、擺放點）、scene、`sandbox.json` 的 `pickups`；可能做離場刪物品（它的第 4.8 節）；不碰 net、`PlayerInput`、`CarriedAtEntry` | `PvpWorld.cpp`（`SeatPlayers` 一帶） | **重疊**。I2 合併後才動；離場刪物品誰做照第 6.3 節第 4 點 |
| 換槍 #384（`claude/gyo2-weapon-switch`） | `games/object_fps_pvp/**`（`ActiveItem`、`select`、AK） | `PvpWorld.cpp` 不同的 System | 可能同檔不同段。先後未指定：後合的那一批 merge gyo2 後處理衝突 |
| 揮拳 #397 | `weapons/fists/`、`character.json`、`ActiveItem{0}` | 不碰 | 無；`CarriedOf` 不會帶拳頭（P11），#397 先合時本批補一案 |
| #400 頭上名字（宣告階段） | `ClientWorld.cpp`（頭上 UI） | `ClientWorld.cpp`（撤離、交換） | 同檔不同段；後合的 merge 處理 |
| net 方面 | 現在沒有開著的 PR 動 `engine/modules/net/**`（#393 已合併；2026-12-01 逐一查過，第 5.4 節） | `engine/modules/net/**`、`tests/common/net/**`、`net.zh-Hant.md` | 無；版本號的牽動見第 5.4 節 |

---

## 11. 停止條件

- I1 或 I2 合併時，第 6.10 節的介面不同 → 停，改宣告。
- 要改握手、連線狀態機或 Kernel 才做得到（第 5 節只加一個訊息種類）→ 停。
- I1 的 `SeatPlayers` 既有案例要改期望值才過（第 8.3 節最後一列之外）→ 停。
- 核心 PvP 的權威 digest 變了，或 `report` 行除了協議雜湊還有別的變了 → 停。
- 第 1 步要動到第 10 節列的三處以外的檔（例：`games/`、Kernel、權威、回滾、編排層、`config/`）才做得到 → 停，先回報（`v8-arch-gyo2-save-loadout-b`）。
- 第 2 步起要在 I1、I2 合併之前動工 → 不做（B2）。
- 開工時有別的卡也升了 `kNetProtocolVersion`、或改了可靠通道的訊息種類（`Replication.cpp:69`）→ 停，對齊後再動（第 5.4 節）。
- 既有判定要改值、第 8.3 節沒列的 → 停。
- 時間：估計約 5 天；超過 1.5 倍、或單一問題卡超過 2 小時 → 停下回報。

---

## 12. 要使用者定的（A/B/C 標）

| # | 問題 | 選項 | 推薦與理由 |
|---|---|---|---|
| **A**（**已定：A1**） | 上繳與回傳走哪條路 | **(A1)** net 補「遊戲登記的 Client → Match 可靠訊息」（第 5 節），回傳用現有的 `ServerMessage`<br>(A2) 把「身上」塞進握手的不透明欄（`token` 旁邊再加一個）；回傳仍要 A1 的後半<br>(A3) 經 Gateway：Client 進房時把「身上」交給房間服務，服務在開 Match 時轉給 Match；回傳也經 Gateway | **(A1)**。機制：遊戲不能自己開通道（`NetModule.cpp:171`），這一塊只有 Engine 補得了；三家參考都是「遊戲登記、net 照收送」（第 3.2 節）；背包整理、購買（I4、商人）本來就要它（原排 I3），這次提前。(A2) 握手是單一 datagram，I4 之後的「身上」放不下，而且回傳還是要 A1。(A3) 直接連 Match 位址（區網的試玩方式）時沒有 Gateway；也讓服務端重新經手玩家資料，和撤掉 D7 的方向相反。取捨：A1 改 net 協議（版本 6）、上段的 Engine 改動，要使用者核准。**決定**：使用者選 (A1)，原話「照建議」；net 補「遊戲登記的 Client → Match 可靠訊息」（`ClientMessage<M>`／`FromPeer<M>`），回傳用現有的 `ServerMessage`，協議版本 5 → 6；使用者知情核准這個方向，宣告本身仍待動工前核准（HANDOFF `v8-arch-gyo2-save-loadout-a`）。牽動見第 5.4 節 |
| **B**（**已定：B2**） | net 那一步什麼時候動工 | (B1) 照現在的順序：I1、I2 合併後整批才開始<br>**(B2)** 核准後第 1 步（net）就先做（它不依賴 I1、I2），第 2 步起等 I2 合併；仍是同一批、同一個 PR，合併時機不變 | **(B2)**。機制：第 1 步只碰 `engine/modules/net/**`，和 I1、I2 不同檔；先做完，I2 合併後只剩遊戲的部分，空窗期（`-inventory-i1-b`）縮短約 1 天。不改 B1：三批之間不插別的批，存檔批仍在 I2 之後合。取捨：主會話交代「實作等 I1、I2 合併後才開始」，B2 改這一點，所以交使用者。**決定**：使用者選 (B2)，原話「照建議」；宣告核准後先做第 1 步 net，第 2 步起等 I2 合併；同一批、同一個 PR，合併時機不變（I1 → I2 → 存檔批接著合）；使用者知道這改了先前的交代並同意（HANDOFF `v8-arch-gyo2-save-loadout-b`）。第 1 步碰的檔見第 10 節 |
| **C**（**已定：C1**） | 「這局結果寫不寫回」的設定放哪裡 | **(C1)** 模式的規則表，新種類 `result`（`{"write_back": true}`），每個模式必填<br>(C2) 地圖檔（arena）加 `write_back` | **(C1)**。機制：使用者 11-28 定過「遊戲規則不綁定地圖；地圖適應規則，不由地圖決定規則」（`-mode-config-u3`），arena 檔因此拆成只放地形（#379）；「寫不寫回」換一張地圖還是同一套規則，屬於模式。取捨：`-inventory-settlement` 的原話是「存檔要不要放在地圖裡」（解讀 1：由地圖決定），C1 和它的字面不同；C1 下「訓練圖」＝在 sandbox 模式下玩的訓練圖，**core_pvp 的 `arenas` 是空＝全部地圖，包含訓練圖**，在 core_pvp 下玩訓練圖照 core_pvp 的設定（要排除得另改 core_pvp 的地圖清單，不在本批）。C2 符合字面，但會讓地圖帶規則。**決定**：使用者選 (C1)，原話「照建議」；寫回設定放模式規則表的新種類 `result`（`{"write_back": true}`），每個模式必填；理由照 11-28 的「遊戲規則不綁定地圖，地圖適應規則」（`-mode-config-u3`、#379）。上面兩個取捨（和 `-inventory-settlement` 字面不同；`core_pvp` 包含訓練圖、排除要另改清單、不在本批）使用者知情接受（HANDOFF `v8-arch-gyo2-save-loadout-c`）。細節見第 6.5 節 |
| **D**（**已定：D2**） | 訓練圖（C 已定 C1：＝sandbox 模式下的訓練圖）這局結果寫不寫回；「不寫回」是什麼意思 | (D1) 寫回<br>**(D2)** 不寫回＝這局不改存檔：結束時「身上」回到進場那份（聯機由 Client 記著進場時送出的清單；中途離開仍是死亡＝全丟）<br>(D3) 不寫回＝結果丟掉：聯機進場時移出的「身上」不回來 | **(D2)**。機制：使用者定「由地圖或模式決定」時的理由是「訓練圖就只拿來練習、不會變成反覆撿槍帶去 PvP 的地方」——D1 正是那個情況；D2 的「不改存檔」和單機的「不寫回＝維持開局那份」同義，單機聯機一條規則。D3 讓聯機進訓練圖帶什麼丟什麼，和「只拿來練習」不合。取捨：**D2 下空窗期要等商人批才結束**（訓練圖撿的槍帶不出去；`core_pvp` 下的訓練圖沒有 `pickups`）；另外，就算選 D1，聯機的撤離在本批也不算「這局結束」（決策點 G 選 G1 時），而單人房固定 core_pvp 模式（`SoloScreen.cpp:117`），進不了 sandbox，所以 **G1 下 D1 也不會讓空窗期在本批結束**——這和 B1 當時「存檔批合併後在訓練圖撿的槍就帶得進核心 PvP」的假設不同，請一併看。**決定**：使用者選 (D2)，原話「照建議」；不寫回＝這局不改存檔：結束時「身上」回到進場那份，聯機由 Client 記著進場時送出的清單，中途離開仍是死亡＝全丟。兩個取捨使用者知情接受：(1) D2 下空窗期要等商人批才結束；(2) 就算選 D1，G1 下本批也帶不出去，B1 當時的假設不成立（第 13 節第 3 點）（HANDOFF `v8-arch-gyo2-save-loadout-d`）。細節見第 6.3、6.5 節 |
| **E**（**已定：E1**） | 局數、死亡數還要不要 | **(E1)** 要：放 Client 存檔的 `record`，大廳與單人房照現在顯示（聯機的死亡數由 Client 數、離開時寫；當機那局沒記到）<br>(E2) 不要：拿掉戰績的顯示，之後由結算畫面（遊戲層）決定要不要 | **(E1)**。機制：現在兩個畫面都在顯示，撤掉服務不必連功能一起拿掉；放 Client 一個欄，成本小。取捨：聯機死亡數只能「盡量記」（當機時漏），和以前 Match 權威寫的不一樣；使用者原話是「若還要」，所以交決定。**決定**：使用者選 (E1)，原話「照建議」；保留局數與死亡數，放 Client 存檔的 `record`，大廳和單人房照舊顯示。兩個取捨使用者知情接受：(1) 聯機的死亡數改由 Client 數，當機那一局漏記，從「Match 權威」變成「盡量記」；(2) 舊的 `solo-save.json` 不搬，戰績從 0 開始（HANDOFF `v8-arch-gyo2-save-loadout-e`）。計數時機見第 6.7 節 |
| **G**（**已定：G1**） | 聯機的「這局結束」誰產生 | **(G1)** 本批只提供 Match 端入口（`SettleRounds`）與 `CarriedOut`，由測試驅動；第一個真正產生它的是帶來「這局結束」的那一批（例：撤離點）。在那之前聯機沒有寫回，聯機的撤離照舊＝離開＝死亡<br>(G2) 本批把「撤離＝這局結束」做成模式規則（例 `result` 表加 `end_on_evacuate`），sandbox 開、core_pvp 不開；聯機撤離時 Client 用 Client 訊息告訴 Match，等 `CarriedOut` 才離開；單機撤離也改看這條規則 | **(G1)**。機制：使用者定「這局怎樣算結束是遊戲或地圖的規則，I1 與存檔批都不寫死」、「『進結算』由帶來這局結束的那一批加」（`-inventory-settlement`、G1）；單人撤離＝結算是 game-flow 3.3 已有的規則，本批照用、不另立。取捨：G1 下 `CarriedOut` 在出貨的遊戲裡暫時沒有人送（只有測試）；選 D1 又想讓空窗期在本批結束，就要 G2（多一種模式規則、一種 Client 訊息、撤離流程改成等回傳），約多 1 天，而且會改單人撤離現有的行為（core_pvp 不開時單人撤離不再寫回）。**決定**：使用者選 (G1)，原話「照建議」；本批只做 Match 端入口（`SettleRounds`）與 `CarriedOut`，由測試驅動；真正發出「這局結束」的是帶來它的那一批（例：撤離點）；使用者知道在那之前聯機不寫回、撤離照舊算死亡（HANDOFF `v8-arch-gyo2-save-loadout-g`） |

### 12.1 本卡照原始碼、命名規範、職責清單自己判的（隨動工前核准一併核准）

- **檔名與格式**：`save.json`、`version` 1、三塊 `carried`／`stash`／`record`、0 的欄不寫、倉庫沒有 `slot`（第 6.1 節）。
- **舊的 `solo-save.json` 不讀、不搬、不刪**：裡面只有局數與死亡數；搬的程式要一直留著，原型階段不值得。戰績從 0 開始——這一點使用者在 E 的決定時知情接受（`v8-arch-gyo2-save-loadout-e`）。
- **存檔層不檢查物品 `id`**：照原樣保存，進場時由 `PlanCarried` 判（之後的版本可能認得）。
- **讀不了的存檔擋下進場、不覆蓋**（第 6.1 節）。
- **wire 用字串的 `id` 與格名**，不用表的索引（第 6.3 節）。
- **進場被拒的件移到倉庫**（單機、聯機同一條）：不丟、不複製；`CarriedRefusal` 加 `index`。
- **清單用一次、入座等清單、等待沒有逾時**：不送清單的 Client 只是一直沒入座（防作弊不考慮，P14）；舊版 Client 在握手就被協議版本擋下。
- **同一場用過的 `request` 再來：空手入座、回同一份拒絕**；在場上的使用者另一個 `request`：整份拒絕。
- **離場刪物品、不掉在地上**（第 6.3 節第 4 點、第 6.4 節）。
- **寫檔失敗就離開這一局**（第 6.3 節 Client 第 3 點）。
- **結算回傳時 `carried` 不是空的，原本的移到倉庫**（第 6.5 節）。
- **沒有檔案鎖**：同一資料目錄同時開兩個 Client 不支援。
- **名字**：`ClientMessage`、`FromPeer` 照 `ServerMessage`、replicon `FromClient`；`HandInCarried`、`CarriedReceived`、`CarriedOut`、`TakeHandIns`、`SettleRounds`、`CarriedOf`、`SavePath`、`Save.hpp`、`CarriedWire.hpp`、規則種類 `result` 是本卡取的。

---

## 13. 給主會話的發現（不在本批修，請轉給負責的卡）

1. **I1 的離場留下孤兒物品**（#390 head `dcf9d274`，`PvpWorld.cpp:895`；I2 #401 第 4.8 節也獨立查到，建議 I1 處理）：連線結束、沒人接手時只刪玩家；`ItemIn` 是 `Detach`，物品留在 World 裡、沒有 `ItemIn` 也沒有 `OnGround`，照它自己的可見性送給大家。I1 的出貨遊戲沒有人填清單，所以現在只在測試與 A/B 出現；統合宣告第 6 節寫「I1 沒有丟下，玩家也不被刪（重生不刪實體），所以 I1 不受影響」，斷線時其實會刪。本批在第 6.3 節第 4 點寫了同一個做法；誰做（I1、I2、本批）交主會話與 I1 卡，本批開工時看合併後的程式，不重寫。
2. **I1 的清單不會用完拿掉**（`SpawnCarried`，`:796-813`）：玩家被刪後同一使用者重連，會再從同一份清單生成一次。本批第 6.3 節處理（清單用一次）。
3. **空窗期的結束條件和 B1 當時的假設不同**（決策點 D 的取捨）：單人房固定 core_pvp、`pickups` 只在 sandbox、聯機撤離不算這局結束——照現在的程式，存檔批合併後仍沒有路能把訓練圖撿的槍帶進存檔；要嘛 G2＋D1，要嘛等商人批。**已處理**：使用者選 D2（`v8-arch-gyo2-save-loadout-d`），知情接受「空窗期要等商人批才結束」與「就算 D1，G1 下本批也帶不出去」；所以核心 PvP 第一把槍的來源是商人批，排程由主會話安排。

---

## 14. 檢查與核准

- 敵對式檢查（Opus／high，脈絡分離：只給本稿與使用者的原始要求）：決策點全部定完後跑一次（修訂 6，主會話指示）；結果與處理見第 15 節。
- 動工前核准：使用者本人在主會話。
