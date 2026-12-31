# 事前宣告：遊戲流程框架（`v8-product-pvp-game-flow`）

> **改名（2026-11-28，`v8-arch-gyo2-interact-door` 第 0 步）**：本文的遊戲流程畫面 `Scene`（`Scenes.hpp`、`SceneChange`、`SceneDirector` 等）已改名為 `Screen`（`Screens.hpp`、`ScreenChange`、`ScreenDirector` 等；對照表見 `docs/architecture/target/v2/interact-door-declaration.zh-Hant.md` 第 7.1 節）。「Scene」改指裝修資料。正文保留當時的寫法，不改寫。

更新：2026-12-02（修訂 12：存檔批 `v8-arch-gyo2-save-loadout`（含併入的 #406 `v8-arch-gyo2-disconnect-keep-seat`）的實作狀態：P7、3.3 的存檔、3.4 的戰績、自動重連與「この対戦を離れる」，新增第 8 節 RC-SAVE1～3；**最終文字在存檔批合併前核准定**）；2026-11-26（修訂 7：啟動畫面（`v8-product-pvp-playtest-fixes`）；修訂 6：使用者的兩個決定（`v8-arch-gyo2-decisions-2026-11-26-night`）：3.3 單人房間和多人同一個房間畫面、3.6 解析度改實體像素；修訂 5：新增 3.7「畫面跳轉的兩層」（主會話轉達使用者的關切）；3.6 照第 5 段實作與審查改寫；修訂 4：第 4 段的設計審查之後，3.5 的就緒與開始照實作改寫；修訂 3：第 3 段的設計審查之後，3.4 的 session 與離開房間、列表與選房照實作改寫；修訂 2：第 2 段的設計審查之後，3.1 的 Solo 單位、3.3 的生玩家與暫停照實作改寫；修訂 1：第 1 段實作與設計審查之後，3.2 的 `run` 型別、3.4 的連線目標的給法、第 1 段的槽數照實作改寫，見文末「修訂紀錄」）。Owner：PvP 的遊戲流程框架任務卡（GYO2 主會話開）。**狀態：寫完就動工**（新 AGENTS：只有推翻使用者的決定或動 AGENTS §1 才先問）。

根據（使用者的決定，HANDOFF 全文）：
- `v8-arch-gyo2-game-flow-and-gateway`：主菜單（單人、多人、設置、退出）；單人與多人的流程。
- `v8-arch-gyo2-net-connect-target-user`：World＝場景（主菜單、大廳、房間、遊戲）；單人的遊戲 World 不帶 `NetConnectTarget`，多人的在「開始」拿到 connect 時才帶。
- `v8-arch-gyo2-direct-connect-and-kick-old`：遊戲 UDP 直連 Match，Gateway 只走 HTTP；資安先不做。
- `v8-arch-gyo2-loading-screen-and-relevance`：loading 畫面（含進度條）蓋到就緒；遊戲開始前 Match 不送其他玩家的位置（net 的相關性）。
- `v8-arch-gyo2-settings-resolution-fullscreen`、`v8-arch-gyo2-window-mode-vsync-start`：解析度固定四種、窗口／無邊框全屏、VSync；存使用者資料目錄。
- `v8-arch-gyo2-disconnect-rules`：模式規則，本卡只要不衝突。
- 交接說明 [`gateway-client-handoff.zh-Hant.md`](gateway-client-handoff.zh-Hant.md)（外部協議 v1）；R1b 宣告 `docs/architecture/target/v2/sdl-extract-replace-declaration.zh-Hant.md` 第 8 節（PvP 怎麼用它）。

讀的版本：`origin/gyo2` ac0c8958。

---

## 0. 前提表

| # | 前提 | 誰定的 | 掛在上面的決定 |
|---|---|---|---|
| P1 | World＝場景；換場景＝同一個 Product 換前台 World，渲染 World 留著、視窗不關 | 使用者（net-connect-target-user、R1b 選 (B)） | 3.1、3.2 |
| P2 | `ReplaceWorld` 照**同一份描述**重新登記（O-8）；描述的 `units`、`options` 不變，只有產品的 `build`、準備函式與 `extra` 能隨場景不同 | 使用者（O-8） | 3.1 的四個 World 槽、3.3 的 Local World 另一個槽 |
| P3 | 一個 Product 只有一個帶 net 角色的 World（net D-3）；角色是描述的選項 | 使用者（net 宣告） | 單人另一個沒有 net 的槽（3.3） |
| P4 | Sim 在自己的執行緒（#338，`ownThreadWorlds`）；借出的 World 不能替換（O-13：`WorldLent`） | 使用者（O-13）、#338 | 3.2 的 runner 掛鉤要先收回再換 |
| P5 | 單人不連任何伺服器 | 使用者（net-connect-target-user） | 3.3：單人不是「本機 Match」 |
| P6 | 多人「開始」後第一幀就連 Match，邊連邊載入 | 使用者回「沒錯」（game-flow-and-gateway 的卡的對應） | 3.5：Match 等「全員載完」靠輸入裡的就緒位元，不靠延後連線 |
| P7 | ~~Client 只讀存檔，Match 寫（多人）；單人存在本機~~（修訂 12）存檔在 Client，單機與聯機共用一份（`<資料目錄>/save.json`）；聯機進場把「身上」交給 Match、結算由 Match 回傳、Client 寫 | ~~Gateway 宣告 D9、交接說明第 4 節~~ 使用者（HANDOFF `v8-arch-gyo2-save-loadout-rules`；Gateway 宣告 D7 撤回） | 3.3、3.4、第 8 節 |

---

## 1. 範圍

**做**：主菜單；單人房間（商人、任務只留位置）→ 遊戲（隨機出生點）→ 撤離 → 結算存檔（本機）→ 回主菜單；多人：Gateway 的 session、大廳（房間列表、建房：模式與地圖、加入）、房間（成員、準備、房主開始）→ 遊戲 → 撤離（離開 Match，~~Match 寫存檔~~（修訂 12）聯機的離開是選單「この対戦を離れる」，見 3.4）→ 回大廳；loading 畫面與就緒；Match 開始前的相關性；設置（解析度、窗口／無邊框全屏、VSync、存檔與啟動時套用）。

**不做**（只留位置與資料流）：商人、任務、合作／生存的規則與結算（撤離後的「結算」只做到存檔現有的 `matches`、`deaths`；修訂 12：戰績改成 `save.json` 的 `record{games, deaths}`）、快速配對、推送（照交接說明用輪詢）。

---

## 2. 現況（`origin/gyo2` ac0c8958）

- `games/object_fps_pvp/src/client_main.cpp:181-234`：大廳是自己的 Product（`RunLobby`），送出位址後關窗，`RunClient`（`:237-321`）另建 Client 的 Product；斷線後再建大廳。**視窗關掉再開**（R1b 宣告第 8 節說的問題）。
- `ClientSimWorld`／`ClientFrameWorld`／`ClientRenderWorld`（`src/client/ClientWorld.cpp:1453-1484`）：Sim 帶 PvP 的 client World＋net；Frame 是看見、聽見、操作的那一層（`sdl_window`）；Render 從 Frame 抽。Frame 沒有 `world_ui`（HUD 是文字轉圖的 sprite）。
- `sdl_window` 的 runner（`plugins/sdl_window/src/SDLWindowPlugin.cpp:326-370`）：一開始把 `ownThreadWorlds` 借出，之後只有 pump＋`RunFrame`，**沒有在兩幀之間替換 World 的地方**；`LentWorlds`（`:222-323`）在匿名命名空間。產品要自己寫 runner（`installRunner = false`）就得重寫借出的執行緒與 `UntilNextRound` 的等待。
- `Product::ReplaceWorld`（`engine/orchestration/include/engine/orchestration/Product.hpp:181`）：照描述重新登記；R1b 讓有讀者的來源也能換（讀者留著、改讀新的）。
- `PvpWorld`（`src/world/PvpWorld.cpp:857-947`）：兩種端（Match＝server、Client），`NetEntry`、`OnServer`／`OnClient` 條件；沒有不帶 net 的端。
- net：`PeerVisibility`（`engine/modules/net/include/engine/net/Replication.hpp:454-485`）已有「只看某些實體」；client→server 只有輸入（`NetEntry::Input`），沒有 client 訊息。
- `AssetView::Ready(handles)`（`engine/modules/world_asset/include/engine/world_asset/AssetView.hpp:129`）：一組 Handle **連同依賴**的 `loaded`、`failed`、`ids`——進度可以照它算，不用補 Engine。
- `SDLGPUStatus`（`plugins/sdl_gpu/include/plugins/sdl_gpu/SDLGPUPlugin.hpp:38-70`）：`FramesShown`、`SkippedDraws` 等，在 Product 的 buffer。
- UI：`gyo.ui` v2 有 `panel`、`image`、`text`、`button`、`horizontal_slider`、`fixed_step_list`（列表，`itemTemplate`）、`text_field`，一份文件多個 canvas（`engine/modules/ui/include/engine/ui/UiDocument.hpp:136-207`）。
- Match 不知道房間有誰：matches 服務只給 `--capacity`（`services/matches/local.go:57-66`）。

---

## 3. 設計

### 3.1 Client 的 Product：四個 World 槽、場景表

照描述順序：

| World | 單位（描述，不隨場景變） | 依場景的 `build` |
|---|---|---|
| `Solo` | `entity_ids world_time rollback authority transform physics_3d`（**沒有 net**；rollback 在但沒有策略：`authority` 依賴它），借給自己的執行緒 | 單人遊戲：PvP 的 Local 端（3.3）＋交換；其他場景：空 |
| `Sim` | 現在的（PvP client World＋net＋rollback），借給自己的執行緒 | 多人遊戲：現在的內容＋`NetConnectTarget`；其他場景：空（沒有目標＝不連，#332 回到沒有目標時關 socket） |
| `Frame` | 現在的＋`world_ui`；`sdl_window` | 每個場景各自的 UI 與 System（下表） |
| `Render` | 現在的＋`ui_render`；`sdl_gpu`；`extractFrom = "Frame"` | 不換（R1b：留著、改讀新的 Frame） |

場景（`client::Scene`）：`Splash`（啟動畫面，修訂 7）、`Menu`（含設置的 canvas）、`SoloRoom`、`SoloGame`、`Lobby`、`Room`、`MultiGame`。
- 為什麼單人另一個槽（P2、P3）：net 的角色、rollback 的策略是描述的選項；單人不能帶 net 角色當 client（沒有權威），也不能在同一個槽裡拿掉它。Unity 的寫法正是兩種 World：選單與單人 `CreateLocalWorld`（`com.unity.netcode/Runtime/ClientServerWorld/ClientServerBootstrap.cs:98`），多人才 `CreateClientWorld`（`:339`）。空場景的 World 只剩單位本身，每步沒有東西跑。
- Frame 每個場景都登記 Render 要抽的型別（R1b 宣告第 8 節第 3 點）：單位登記的不變；產品自己的型別（遊戲的 HUD、角色等）各場景都登記，只有 System 與實體隨場景。
- 「現在要哪一個場景」放在 Product 一份的共用處（O-15）：`ConfigureClient` 建的 `SceneDirector`（現在的場景與它的參數），各 World 的 `build` 讀它。Frame 的 System 要換場景時寫 Frame World 的 Resource `SceneRequest`；runner 掛鉤（3.2）在兩幀之間讀它、更新 `SceneDirector`、替換 World。

### 3.2 換場景的時機：`sdl_window` runner 的「兩幀之間」掛鉤（Engine 改動）

**前提（Engine 要解決還是作者能處理）**：替換只能在兩次入口之間、World 都在 Product 手上時做（O-8、O-13）。借出的執行緒歸 runner 管，作者在 `sdl_window` 的 runner 裡沒有地方插；自己寫 runner 得重寫借出的執行緒與等待（`LentWorlds`、`UntilNextRound`），兩份會分岔。所以這是只有 runner 做得到的機制，加在 `sdl_window`。

別家：Godot 的 `change_scene_to_node` 只記下待換的場景，主迴圈在一幀處理完之後 `_flush_scene_change`（`godot/scene/main/scene_tree.cpp:726-727`、`:1691-1704`）——換場景在主迴圈的兩幀之間。Bevy 是同一個 World 的 State 轉換（`bevy_state`，`DespawnOnExit`，`crates/bevy_state/src/state_scoped.rs:145`），沒有換 World；GYO 的 World＝場景（P1）對應 Godot 的形。

介面（`plugins/sdl_window/include/plugins/sdl_window/SDLWindowPlugin.hpp`）：

```cpp
struct SDLWindowBetweenFrames final {
    // After each frame, on the main thread, with every World in the Product's hands except the lent ones:
    // whether the product wants to replace Worlds now (reads its own state; called every frame).
    std::function<bool(Engine::Orchestration::Product&)> wanted;
    // Then, with the lent Worlds returned: the product's replacements. An Err ends the runner (Failure).
    // The Worlds of ownThreadWorlds are lent again after it.
    std::function<Engine::Base::Result<void, Engine::Orchestration::OrchestrationError>(Engine::Orchestration::Product&)> run;
};
// SDLWindowOptions::betweenFrames (none: no replacement, as today).
```

- runner：`RunFrame` 之後、等待之前，`wanted` 為真就 `ReturnAll`（收回、join），有 World 壞了照現在的出口結束；呼叫 `run`；再 `Lend(ownThreadWorlds)`。live frame（OS 的 modal 迴圈）裡不換。
- 收回借出的 World 要等它跑完這一輪（最多一步）；換場景不是每幀的事，代價可接受。
- 測試（`sdl_window.events`，dummy video driver）：(a) `wanted` 為假時不呼叫 `run`；(b) 為真時 `run` 裡 `ReplaceWorld` 一個借出的 World 成功（沒收回會回 `WorldLent`）、之後它又在別的執行緒跑；(c) `run` 回 Err → runner Failure 帶那段文字。突變：不收回就呼叫 `run`；`run` 之後不再借出；忽略 `run` 的 Err。

### 3.3 單人：PvP 的 Local 端

- `world::WorldOptions` 加端的種類：`Match`、`Client`、`Local`。`Local` 的描述沒有 net 與 rollback；權威策略照舊（它自己就是權威）。
- `BuildWorld`：`Local` 不經 `NetEntry`、不登記 `SeatPlayers`／`ControlOwnPlayer`／`FollowMatchArena`；「Match only」的 Fixed System（`JudgeShots`、`RespawnPlayers`）在 Local 不加 `OnServer` 條件（本來就是權威）。新的 `SpawnLocalPlayer`（準備函式）：本機玩家在**隨機**出生點（`std::random_device` 選 index；單人的亂數不是判定資料，不需要決定性）；`LocalInput`（`FixedUpdate/First`）：交換來的操作寫進玩家的 `PlayerInput`。
- 交換：`Solo` 用和 `Sim` 一樣的 `ClientExchange`（畫面的那一半不分單人多人）。
- ~~撤離：遊戲中 Esc 開暫停的 canvas（繼續、撤離）。撤離＝`SceneRequest{Menu}`＋這一局的結算（離開過的局數＋1、這局的死亡數）寫本機存檔 `<使用者資料目錄>/<profile>/solo-save.json`，格式照 `match/PlayerSave.hpp`（同一份存檔格式，同一個 parse／serialize）。單人房間顯示讀到的存檔（「讀檔」）。~~
- 撤離（修訂 12，存檔批第 2 步 `fe0012c0`；[存檔批宣告](../../../docs/architecture/target/v2/save-loadout-declaration.zh-Hant.md)第 6.1、6.2、6.7 節）：存檔是 `<資料目錄>/save.json`（`Screens.cpp:271` `SavePath`；單機與聯機同一份；格式 `client/Save.hpp`：`carried` 身上、`stash` 倉庫、`record{games, deaths}` 戰績，聯機另有 `entry`）。舊的 `solo-save.json` 不讀、不搬，戰績從 0 開始（使用者知情接受，`-save-loadout-e`）。進場（單人房間按開始）先讀檔（修訂 13：只在這張圖的場地收「身上」時讀；訓練圖不讀），讀不了就留在單人房間並顯示原因；讀到的「身上」交給 Local World 生成，進場被拒的件寫一次移到倉庫。暫停畫面的「撤退する」（`pvp.evacuate`，`ClientWorld.cpp` 的 `Evacuate`）＝這一局結束：一次寫入——局數 +1、死亡數加上這局的、規則的 `result.write_back`（修訂 12：共通規則 `rules/rules.json`，場地規則建立後移到場地規則）為真時「身上」換成現在身上的物品，為假時不動（出貨的是真；原本為假的 `sandbox` 隨修訂 11 拿掉）——然後回主菜單並顯示寫了沒有（修訂 13：`result` 拿掉，改成場地的 `entry.carried`：收了才寫回、不收就什麼都不寫，連局數與死亡數也不寫；修訂 23：從暫停畫面離開不再寫回「身上」，只記局數與死亡數）。中途關掉、當機不寫。單人房間顯示讀到的戰績。
- 單人房間：~~商人、任務只放兩塊「準備中」的面板；按「開始」進 `SoloGame`，地圖用 content 的第一個（之後由任務決定）。~~（修訂 6）和多人的房間同一個畫面（`pvp_room.json`，canvas `solo_room`：同樣的面板、成員、~~商人與~~任務的「準備中」（修訂 15：商人在安全屋，`v8-arch-gyo2-merchant`）、模式與地圖兩列），差別只在按鈕：多人是「準備」「開始」「退出」，單人是「開始」「マップ」「戻る」。~~模式固定「生存」（只顯示）~~（修訂 8）~~模式用已安裝模式清單（`modes/modes.json`）的第一個（只顯示它的名字）~~（修訂 11）規則固定是 `solo: true` 的隊伍規則，只顯示（「ルール: 生存」）、不能切換；地圖在已安裝的 arena 之間切換，「開始」→ `SceneChange{SoloGame, map, mode}`（大廳建房時選的地圖同樣經 `SceneChange::map` 進遊戲，3.4）；loading 的「中止」回單人房間時帶回那張圖。（修訂 10）「地圖」是**遠征**（`expeditions/`，[安全屋第一期宣告](../../../docs/architecture/target/v2/safehouse-phase1-declaration.zh-Hant.md)第 1 節 E1）：清單列~~模式能玩的~~（修訂 11）全部已安裝的遠征~~（`GameContent::Offers`）~~、顯示遠征的名字；「開始」→ `ScreenChange{SoloGame, map＝第一段的 arena, ~~mode＝第一段的模式（`room` 段是房間的模式）,~~ expedition}`（修訂 11：不帶規則，Local World 自己玩 `solo: true` 的隊伍規則）；「中止」回單人房間時照 `expedition` 選回。

### 3.4 多人：Client 接 Gateway

- `client::GatewayClient`（純函式＋小狀態，邏輯庫）：每個請求的 `HttpRequest`（路徑、Bearer、`Idempotency-Key`、JSON body）與回應的解析（`Room`、`RoomSummary`、`Connect`、`Session`、錯誤碼），照交接說明第 2 節。冪等鍵：每個操作一把（亂數 hex），重試同一把。
- 呼叫：Frame World 的 Resource 持有進行中的 `Http::HttpCall`，System 每幀 `Poll`（交接說明第 3 節）。逾時由 Client 決定：5 秒丟掉、顯示錯誤（Gateway 的錯誤碼原樣顯示成玩家的話，不替使用者做處理）。
- session：第一次用的時候 `POST /v1/session`；token 與到期放 `SceneDirector`（跨場景）；401 的三種碼重拿一次。裝置 id：`<使用者資料目錄>/<profile>/device-id`，第一次用高熵亂數（32 bytes hex）產生（交接說明 L7）；`--profile NAME` 讓同一台 Mac 開兩個 Client。
- 大廳（`Lobby`）：每秒 `GET /v1/rooms`；列表（`fixed_step_list`，最多 8 列，點一列＝加入）；建房（~~模式 coop／survival 切換~~（修訂 8）~~模式在 content 已安裝的模式之間切換、顯示模式檔的名字，~~（修訂 11）「ルール」在 content 已安裝的隊伍規則（`team_rules/team_rules.json`）之間切換、顯示名字，地圖清單不隨它變；地圖在 content 的 arena 之間切換；（修訂 10）地圖是 content 的遠征，顯示名字，`map` 送遠征 id）；顯示戰績（~~`GET /v1/saves/me`：局數、死亡~~（修訂 12）進大廳時讀一次本機的 `save.json`：「戦績：出撃 n 回・死亡 n 回」，`LobbyScreen.cpp` 的 `BuildLobby`）；回主菜單。
- 房間（`Room`）：每 0.75 秒 `GET /v1/rooms/{id}`；成員與準備；準備切換；房主的「開始」；離開（`POST leave`，回大廳）。`state == "started"` 且有自己的 `connect` → `SceneRequest{MultiGame, connect}`（同一份 GET 的 connect，2 分鐘內；修訂 10：arena 與模式照房間的遠征算第一段，`expedition` 帶遠征 id；Match 說的才算，`FollowMatchContent` 照舊）。409／503 的錯誤碼顯示在狀態列。
  - 開始到進遊戲之間〔`v8-arch-gyo2-start-to-loading`，[開始即 loading 宣告](../../../docs/architecture/target/v2/start-to-loading-declaration.zh-Hant.md)第 3.2、3.5 節〕：房主在全員準備時按「開始」，或任何成員讀到 `starting`，房間頁就換成開房 loading 頁（`pvp_game.json` 的 canvas `starting`：遊戲 loading 的版面、沒有「中止」）：「開始しています…」→「対戦サーバーを起動しています…（N 秒）」。讀到 `started`＋自己的 `connect` 照上面進遊戲；`start` 被拒、讀到 `open`、`connect` 讀不了、連續 30 秒讀不到房間 → 回房間頁並在狀態列說原因。房間帶 `start_error` 時，每個成員的狀態列都說開始失敗與原因（房主：もう一度開始してください；其他人：部屋主がもう一度開始できます），到下一次開始前都在。從房間進的遊戲握手逾時，回大廳的理由是「対戦サーバーから応答がありません」（`--connect` 的字不變）。
- 遊戲（`MultiGame`）：`SceneChange::connect` 放 `NetConnectTarget{server, userId, DecodeHex(token)}`，`Sim` 的 `build` 讀 `SceneDirector` 的它、在準備函式放入。~~斷線（Refused、逾時、`ClosedByRemote`）→ 回大廳並顯示理由，**不自動重連**（交接說明第 4 節）。撤離＝`NetService::Close`＋Flush（現在 `RunClient` 關窗時做的）→ 回大廳，大廳過幾秒再讀一次存檔（Match 收到離開才寫）。~~
  - 修訂 12（存檔批第 3 步 3a～3c；存檔批宣告第 6.3～6.5、17 節，#406 宣告第 4.7、4.11 節）：**上繳**：內容比對通過後，先把 `entry`（這次進場的 `request`、`MatchInfo.matchId`、userId、房間或位址、`hold_seconds`）寫進 `save.json`，再把「身上」送給 Match（`HandInCarried`），拿到收據（`CarriedReceived`）時一次寫入：「身上」清空、被拒的件移到倉庫、局數 +1。**這局結束**時 Match 回傳 `CarriedOut`，Client 照模式的 `result.write_back` 寫回並清 `entry`。（修訂 13：只在場地收「身上」時上繳；「身上」在第一次上繳時從存檔讀，不在進畫面時讀；寫回不再看 `result`。訓練圖不上繳、不寫任何東西）
  - **自動重連**（`ResumeMatch`，畫面 `pvp_resume.json`「再接続中…」）只有兩個入口：遊戲中收到 `PeerDisconnected{Timeout}`（或上繳的放棄時間到）而且存檔有這一局的 `entry`；程式啟動時存檔有 `entry`（主菜單與 `--connect` 之前，`Screens.cpp` 的 `EnterGame`）。`ClosedByRemote`（被同一 userId 頂掉、Match 關閉）與 `Refused` **仍不自動重連**：回大廳並顯示理由，`entry` 不清（下次啟動由 `ResumeMatch` 判已結束再清；修訂 23：下次啟動之前開始新的一局，也在那時了結）。重連一律用 `entry.user` 握手，有 Gateway 時用 `entry` 記的 Gateway 重拿票；每 `client.json` 的 `reconnect.retry_seconds` 秒試一次，超過 `entry.hold_seconds` 或玩家按「キャンセル」（確認「対戦を放棄します。持ち物は戻りません」）＝這局已結束。接上了就用同一個 `request` 再上繳、接回原本的角色。斷線時的房間不離開（玩家還是成員）。
  - **離開**：暫停畫面的「この対戦を離れる」（取代聯機的「撤離」；已寫 `entry` 之後）開確認頁「この対戦を離れます。持ち物は全部失います」；確定後先寫檔（清 `entry`、收據已到時死亡數 +1；寫不了就說明、留在這一局，什麼都不送），再送 `LeaveMatch`（每 `reconnect.leave_resend_seconds` 秒重送），收到 `LeftMatch` 或超過 `reconnect.leave_wait_seconds` → 離開房間、回大廳（`--connect` 時回主菜單）。還沒寫 `entry`（什麼都沒交出去）時照舊立刻回大廳。視窗的 ×、kill 不攔，算意外（`entry` 留著，下次啟動重連）。
- 換段（修訂 19，安全屋第二期 E2）：遠征有下一段時，安全屋的門讓 Match 在兩幀之間換成下一段的 World（同一個程序、同一個 `matchId`、同一份座位）；每個 Match World 在 Peer 連上時告訴它自己的段（`WorldLeg`：arena、team rule、stage；net 的連線範圍訊息，帶 Match World 的世代；`v8-arch-gyo2-world-generation-gate` 修訂 2 換掉第二批的 `LegMovesOn`）。Client 記著各世代的段（`KnownLegs`，跨 Client World 帶過去）；Client World 用 net 的手動加入閘只加入和自己同一段的 Match World（`FollowWorldLeg`）。已加入的收到 `ServerWorldReplaced`、而且知道那個世代的段，或還沒加入而最新的段不是自己的，就設 `LegFollow::moveTo`；Client 程式讀它，在**同一條連線**上照那一段重建遊戲畫面（`ScreenChange{MultiGame}`，帶著 `entry` 與死亡數），新的一段照 3.5 從 loading 開始。不回大廳、不重連。Match World 拒絕 Client World（net 的 `ServerWorldRefused`：兩端的 World 事實不同，例：建置不同）時，Client 當成連線結束回大廳（「Match と合いません」），大廳的 Sim World 不連線，連線關掉、Match 放掉座位（2026-12-18 #527 S16）。
- `--connect A.B.C.D:P` 留著（測試與手動）：直接進 `MultiGame`，沒有 token（沒有金鑰的 Match 收）。直接輸入位址的舊大廳（#330，`LobbyWorld`、`lobby/AddressText`）由 Gateway 大廳取代、刪掉（第 3 段）；第 1 段先把它當成一個場景接上，保持每段都能玩。
- `--gateway A.B.C.D:P`（預設 `127.0.0.1:7700`）。

### 3.5 loading 與就緒；Match 的開始與相關性

**就緒**（遊戲場景的 Frame）：四項全成立才拿掉 loading 的 canvas：
1. 資產：遊戲場景要的 Handle（地圖模型、角色、viewmodel、武器、貼圖、聲音、字型）的 `AssetView::Ready(...)` `complete`（失敗照現在顯示錯誤、回上一個場景）。進度＝`(loaded + failed) / ids.size()`（連同依賴）；位元組級不做（資產都是本機檔，量小；沒有使用者點名）。
2. 預熱：資產齊了之後，畫面在 loading 底下照常畫遊戲場景（貼圖、網格上傳、pipeline 第一次建），`SDLGPUStatus::FramesShown` 前進兩幀且這兩幀 `SkippedDraws` 沒增加。讀 `SDLGPUStatus` 的是 runner 掛鉤的 `wanted`（主執行緒、兩幀之間，O-12 的「runner 直接讀寫」），寫成 Frame World 的 Resource `DrawProgress`；沒有 `sdl_gpu`（測試）時視為已預熱。
3. 網路初始狀態：自己的玩家到了（`ClientView::ownPlayer != 0`）、`MatchInfo` 的地圖對得上（單人：本機玩家生出來）。
4. 第一幀：1～3 成立之後再畫完一幀。

就緒之後 Frame 在操作裡帶「就緒」，loading 換成「等待其他玩家」直到 Match 開始，然後拿掉。進度條用 `horizontal_slider`（綁 binding、沒有 action：只顯示）。

**Match 的開始**：
- `MatchInfo` 加 `phase`（`Waiting`、`Playing`），照常複製。`Waiting` 時 `MovePlayers`、`UseWeapons` 不吃輸入（兩端一樣：Client 的預測照同一個 phase）；`JudgeShots`、`RespawnPlayers` 不動。
- `PlayerInput` 加 `ready`（Client 就緒後一直帶 1）。Match 在 `Waiting`：等待的使用者（`--expect-users 7,9`）**都有玩家且最新的輸入 `ready`**，或從第一個連進來起超過 `--start-deadline-seconds`（預設 60；有人當掉不擋住其他人）→ `Playing`。沒有 `--expect-users`（手動起的 Match、`--connect`、測試）：一開始就 `Playing`（和現在一樣）。單人（Local）：等的是本機玩家。
- 相關性：`Waiting` 時 Match 給每個 Peer `PeerVisibility{everything = false, entities = {它控制的玩家}}`；`Playing` 時拿掉（看見全部）。用 net 現有的 C-VIS1，不改 net。
- 掉線規則（`v8-arch-gyo2-disconnect-rules`）：不衝突——Match 開始後新玩家本來進不來（房間鎖了、token 只給成員）；掉線的玩家重連時 phase 已是 `Playing`，直接看見全部。
- Go：rooms 在開始時把成員的 userId 交給 matches（`Request.Users`），`local.go` 加 `--expect-users`。

### 3.6 設置

- `Menu` 場景的 `settings` canvas：解析度（四種，左右切換）、視窗模式（窗口／無邊框全屏）、VSync（開／關）、套用、返回。
- 解析度是**實體像素**（修訂 6，使用者：「改」）：`window` 的 `ResizeWindow` 與 `WindowSettings::size` 是邏輯像素，所以送 `WindowSizeFor(解析度, WindowState::scaleFactor)`（四捨五入）。程式先照設定的數字開視窗；視窗第一次說出 scale factor（`WindowState::known`）、或 scale 變了（換到別的倍率的螢幕）時，`FitWindow` 再送一次。scale 1 的螢幕不多送。不動 Engine。
- 套用：解析度送 `window::ResizeWindow`；比例照 Engine 現有的（UI 的 fit、相機的 `Letterbox`），本卡不改。視窗模式與 VSync 照「視窗模式＋VSync」卡的介面；那張卡合併之前，UI 與存檔先做，套用那兩項只記在存檔、不送（PR 寫明）。
- 存檔：`<使用者資料目錄>/settings.json`（`{"version":1,"resolution":[w,h],"windowMode":"windowed"|"borderless","vsync":true}`，JSON Module）；啟動時讀回、用在 `WindowSettings`；讀不到或不認得 → 預設（1280×720、窗口、VSync 開）並在 log 說一次。設定不分 profile（同一台機器同一份）。

### 3.7 畫面跳轉的兩層

使用者問：「跳轉有解法了麼。之前 master 頁面跳轉都是一堆的 if else」。跳轉分兩層，各自只做一件事；沒有「每一幀先問現在是哪個畫面、再決定做什麼」的總開關。

| 層 | 用什麼 | 負責什麼 | 誰觸發 |
|---|---|---|---|
| 場景之間 | 換前台 World（`ReplaceWorld`，R1b；`client/Scenes.hpp` 的 `SceneRequest` → 兩幀之間 `ChangeScene`） | 每個場景是自己的 World，只登記自己的 System 與實體；`Solo`／`Sim` 只在要玩的場景帶遊戲（3.1） | 場景的 System 寫 `SceneRequest` |
| 同一個場景的頁面 | Engine 的 `state_machine` Module（Bevy 的 States；`client/Pages.hpp`） | 頁面是一個 enum；每個值有 enter／exit schedule：進頁面放它的 UI 根、離開拿掉；頁面的 System 用 `InState<頁面>` 決定跑不跑 | `StateMachineRequest<頁面>::Request(值)` |

| 跳轉 | 層 |
|---|---|
| 啟動畫面 → 主菜單；主菜單 → 單人房間、大廳；單人房間 → 遊戲、主菜單；大廳 ↔ 房間；房間 → 遊戲；遊戲 → 主菜單（單人撤退、中止）、大廳（多人撤退、中止、連線結束）；大廳 → 主菜單 | 場景（換 World） |
| 主菜單 ↔ 設定（`MenuPage::Main`／`Settings`） | 頁面 |
| 遊戲的 loading → 遊戲 ↔ 暫停（`GamePage::Loading`／`Playing`／`Paused`） | 頁面 |
| 遊戲 → 商人的交流 ↔ 交易 → 遊戲（`GamePage::Talk`／`Shop`；修訂 15） | 頁面 |
| 遊戲 ↔ 倉庫頁（`GamePage::Stash`；修訂 16） | 頁面 |
| 遊戲 → 遊戲（Match 換段，Client 跟著換：`LeaveOnEnd`；修訂 19） | 場景（換 World） |

- UI 的按鈕（`world_ui` 的 `UiAction`）直接對到「寫一個 `SceneRequest`」或「送一個頁面的 `Request`」：在它所在的頁面的 System 裡（`InState` 擋住別頁），中間不經總開關。不是按鈕的轉換（loading 就緒且開始、指標被拿走或還給玩家）也是那一頁的 System 送一個 `Request`。
- 一個頁面的請求在下一幀的套用點生效（state_machine 的 apply stage，`Main/PreUpdate` 之後，同 Bevy 的 `StateTransition`）；換場景在兩幀之間。
- 和 master 比：master 的 `apps/object_fps_pvp/src/Pvp/PvpApplication.cpp`（1453 行）把大廳、連線、遊戲放在同一個物件，一個 `ConnectionPhase` 欄位在每幀的程式裡逐處判斷（`:208`、`:301-303`、`:315`、`:354`、`:880`），按鈕在一個 `switch (entry->action)` 裡再用 `if (inLobby)` 擋（`:316-325`）。這裡每個場景與頁面只登記自己的 System，不在就不跑。
- 同一個頁面內的按鈕仍依 action 名分派（`UiAction` 帶的是字串 id，U 的設計：ui 頁第 3 節「動作」）；那是「這個按鈕做什麼」，不是跳轉。

---

## 4. 分段

每段一個 draft PR，後一個疊在前一個上，base `gyo2`；標題 `feat(object_fps_pvp): 說明（v8-product-pvp-game-flow）`。

| 段 | 範圍 | 測試 | 突變（只跑相關的） |
|---|---|---|---|
| 1 主菜單與場景切換 | `sdl_window` 的 `betweenFrames`（3.2）；Client 改成一個 Product（第 1 段三個槽，`Solo` 在第 2 段加）、`SceneDirector`、`SceneRequest`；主菜單（單人、多人、設置、退出；單人與設置先顯示「準備中」）；多人＝舊的位址大廳當場景 → 遊戲 → 斷線回大廳；`--connect` 照舊 | sdl_window 的三案；client 測試：菜單→大廳→遊戲→斷線回大廳，Render 沒重建（`ExtractSourceSwaps` 加一、同一個 Render World）、Sim 換了才連；`main`／`main_connect`（gpu） | `betweenFrames` 三個；換場景不換 Sim；菜單場景 Sim 帶目標 |
| 2 單人 | Local 端（3.3）、`Solo` 槽、單人房間、隨機出生點、暫停與撤離、本機存檔 | world 測試：Local 生玩家、能動、能死與重生；client 測試：主菜單→單人→遊戲→撤離→存檔寫了、再進讀得到、全程沒有 socket（`NetService::UdpAddress` 空） | Local 帶 net；不寫存檔；出生點固定 |
| 3 多人接 Gateway | `GatewayClient`、session 與裝置 id、大廳、房間、開始 → `MultiGame`、撤離與回大廳、戰績；刪舊位址大廳 | 邏輯測試：請求的組成與回應的解析（每個錯誤碼）；client 測試：假 Gateway（`gyo_test_loopback_listener`）走建房→準備→開始→帶上 connect；network：真的 services＋Match，一個 headless Client 走完（`-L network`） | 不帶 Bearer；不帶冪等鍵；`ClosedByRemote` 自動重連 |
| 4 loading 與就緒 | 就緒四項、進度條、等待其他玩家；`MatchInfo.phase`、`PlayerInput.ready`、Match 的開始與 `PeerVisibility`；Go 的 `--expect-users` | world 測試：Waiting 時另一個 Client 收不到別人的玩家、不能動；全員 ready → Playing、看得到；期限；client 測試：資產沒齊時 loading 在、進度遞增 | 不設 visibility；ready 不看；Waiting 時能動 |
| 5 設置 | settings canvas、`settings.json` 讀寫、啟動套用、解析度 `ResizeWindow`；視窗模式與 VSync 照那張卡（合併後接上） | 邏輯測試：讀寫往返、壞檔回預設；client 測試：套用送出 `ResizeWindow` | 不存；啟動不讀 |

每段：設計審查（Opus／high，審查者只拿成果物與這份宣告的原始要求）、本機 `ctest -L "cpu|gpu"`（網路與 Go 另跑 `-L "go|network"`）、手動 dispatch L1、回報主會話 PR／head／run／審查結論。

## 5. 協調

- PvP 卡（遠端內插、後座力）：改遊戲 World 的 System。本卡第 1 段只動描述與 `build` 的入口，第 2、4 段動 `BuildWorld`、`PlayerInput`、`MatchInfo`：已 SendMessage 說明；後合的 merge 跟上。
- 視窗模式＋VSync 卡：本卡第 1 段只動 `SDLWindowOptions` 與 runner（`RunWindow`、`LentWorlds`），不碰 backend；第 5 段用它的介面。
- 改名卡（#341）：先合的話 merge 跟上（`DatagramAddress` → `OS::SocketAddress`）。

## 6. 估時（推定）

第 1 段 10～14 h、第 2 段 8～12 h、第 3 段 10～14 h、第 4 段 10～14 h、第 5 段 5～8 h；合計 43～62 h。

## 7. 卡片自己判的（可以推翻）

- 單人用另一個 World 槽（不是本機 Match）：P3、P5；Unity 同形。
- 換場景的掛鉤放 `sdl_window` 的 runner（不是產品自寫 runner、不是編排層新入口）：3.2 的前提。
- Match 等「全員載完」用輸入的就緒位元（不是延後連線、不是新的 client 訊息）：P6；net 沒有 client 訊息，加它是 Engine 的新機制，沒有必要。
- 開始前凍結移動：沒有它「開始」沒有意義（先載完的人可以先跑位）。這是 PvP 這款遊戲的規則，放在遊戲裡、不在 Engine。
- 進度不做位元組級；設定不分 profile；單人地圖用第一個。

## 8. Replacement Criteria（存檔批，修訂 12）

〔存檔批宣告第 7 節；**最終文字在存檔批合併前核准定**〕存檔放 Client（P7）在下面任一成立時要重看：

- **RC-SAVE1**：要跨裝置共用存檔、或要防作弊 → 存檔要回到伺服器端（推翻存檔批的「存檔放 Client」）。
- **RC-SAVE2**：一份「身上」大到 net 可靠通道的一則訊息放不下（`maxMessageBytes`）。
- **RC-SAVE3**：要讓 Match 暫存結算、讓斷線的 Client 重連拿回（推翻存檔批的 P4）。現在的例外只有一種：已結算的 `request` 再上繳時，Match 重送記下的 `CarriedOut`（Match 結束就忘）。

## 修訂紀錄

- 修訂 1（第 1 段實作、設計審查 S4 之後）：
  - 3.2：`run` 回 `Result<void, OrchestrationError>`，不是 `std::string`。`Base::Result` 的錯誤要是帶碼的錯誤（`CodedError`），而產品在 `run` 裡做的就是 `ReplaceWorld`，它的錯誤（含壞掉時的 `WorldFailure`）原樣帶出最直接；產品自己的錯誤用 `PrepareFailed` 加 `reporterCode`。
  - 3.4：連線目標不經 `ReplaceRequest::extra`，改由 `Sim` 的 `build` 讀 `SceneDirector` 現在場景的 `connect`、放進準備函式。換場景時的參數都在 `SceneDirector` 一處，`ChangeScene` 不必知道每個場景要什麼。
  - 第 4 節第 1 段：先做三個槽；`Solo` 隨第 2 段加。
- 修訂 2（第 2 段實作、設計審查之後）：
  - 3.1：`Solo` 的單位加 `rollback`（沒有策略，什麼都不記錄）：`authority` 依賴它（O-E3）。
  - 3.3：本機玩家由 `SpawnLocalPlayer`（`Main/Update`，沒有玩家時生一次）生，不在準備函式：生實體要經 `entity_ids` 的分配器（`K::Spawn`），準備函式沒有那條路。死亡數由 Solo World 照 Match 的同一條規則（`CountDeath`：沒看過的 respawn tick）數（`LocalDeaths`），Frame 撤退時只拿它的數字結算——結算是權威端的事（審查 S1）。
  - 3.3：暫停（指標還給玩家）時單人的 Solo World 停下（world_time 的 `TimeControl::paused`，經交換帶過去）；多人不停（Match 不等人），暫停畫面的標題寫「メニュー（対戦は続いています）」。暫停畫面有「続ける」「撤退する」（審查 S2）。
  - 第 4 節第 2 段的突變「Local 帶 net」換成「Local 把權威端的 System 掛上 `net.OnServer`」（`pvp-local-authority-conditioned`）：沒有 net 角色的 World 帶 net 單位什麼也不登記（G-1），那個突變守不到行為；守的是「權威端的 System 在 Local 也跑」。
- 修訂 3（第 3 段實作、設計審查之後）：
  - 3.4：`GatewayClient` 在 client 函式庫（它用 `GYO::Http` 與 Kernel 的 Resource；邏輯庫不連這兩個），請求的組成與回應的解析是純函式、測試直接叫。
  - 3.4：session 不放 `SceneDirector`：`GatewayClient` 本身是 Frame World 的 Resource，`CarryOver` 帶過每個場景（進行中的呼叫也帶著），第一個場景放入（裝置 id 讀或第一次產生；拿不到時每個呼叫立刻以 `no_device` 結束並說明）。
  - 3.4：只有玩家自己撤退時離開房間（撤退在遊戲場景 `Ask` leave，呼叫隨 `GatewayClient` 帶到大廳完成）；連線自己結束（被拒、逾時、`ClosedByRemote`）時不離開：玩家還是房間的成員，Match 還在時房間會給新的 connect（掉線規則「位子保留」；審查 B1）。
  - 3.4：列表最多 6 列（文件的 `max_items`），選房是 ▲▼＋「参加する」（`fixed_step_list` 的樣板不能放按鈕）；選中的房間以 id 記，列表更新後找回位置。房間收到 404、410、`not_member` 回大廳。
- 修訂 4（第 4 段實作、設計審查之後）：
  - 3.5 第 1 點：資產失敗**不**擋住遊戲、不回上一個場景：失敗的那一個由它自己的地方顯示（沒有那個模型、沒有那個聲音），整局不能玩比少一樣東西更糟；loading 的「中止」讓玩家自己回去。就緒每一幀重算到 `ready` 為止：Client 先畫自己的第一張地圖、跟著 Match 換地圖時，新模型的載入讓這一步重來（審查 B1）。進度＝頂層 Handle 中完成的比例（失敗也算），只增不減。
  - 3.5 第 2 點：預熱的「畫了幾幀」叫 `DrawnFrames`（Frame World 的 Resource），由程式經 Frame World 的交換函式（進）從 `SDLGPUStatus` 寫，不經 runner 掛鉤的 `wanted`；兩幀沒有略過的 draw，或資產完成後最多 120 幀（略過一直有時不卡住）。overlay 的文件出來之前，相機什麼都不看、世界相機清成黑色（審查 S6）。
  - 3.5「Match 的開始」：`MatchInfo` 多帶 `startTick`，開始前不動以「tick < startTick」判（Client 重算開始前後的步時答案和 Match 一樣；審查 S7）。等待的使用者去重。
  - 3.5：loading 期間點擊與 Tab 不拿指標（給 loading 畫面的「中止」）；「中止」：多人照撤退（離開房間），單人回單人房間、不結算。
  - 3.5：進度條用 `horizontal_slider`：`gyo.ui` 的 slider 一定有 action、在 focus 順序裡（UI 的驗證），所以它可以被聚焦與拖動，發出的 `pvp.progress` 沒有人讀。只顯示的元素是 Engine（U）的事，有人點名時再加。
  - 就緒用每一步的輸入帶（`PlayerInput::ready`）：net 沒有 client→server 的訊息（只有 `ServerMessage`），Unity 是用 RPC（`NetworkStreamInGame`）。要不要補 client 訊息是 net 的 Engine 題目，記成後續。
- 修訂 5（第 5 段實作、設計審查之後；3.7 是主會話轉達使用者的關切）：
  - 3.7 新增。設定頁、遊戲的 loading／暫停改用 `state_machine`（`MenuPage`、`GamePage`）：原本設定是換 canvas、loading 與暫停是每幀照條件挑 canvas（`ShowPause`），改成頁面的 enter／exit 放與拿 UI 根、頁面的 System 用 `InState`。
  - 3.6：解像度按一下換下一種（繞回），不是左右切換：只有四種，一顆鍵夠；要左右時加一顆「上一種」即可。
  - 3.6：視窗模式是 window 的 `WindowMode`（設定直接用它，檔案仍寫 `"windowed"`／`"borderless"`）；適用時送 `SetWindowMode` 與 `ResizeWindow`（每次都送，視窗不一定在那個大小）；進設定頁時，畫面一列照視窗實際的 `WindowState::mode`（玩家用 OS 的按鈕切過時）；無邊框時解像度一列標「（ウィンドウ時）」（全屏取螢幕的大小，選的是回到視窗時的大小）。VSync：Render World 的 Extract 把設定抄進 render 的 `Presentation`（`CopyPresentation`）。
  - 3.4：房間的地圖帶進遊戲：`SceneChange::map`（房間的 `map`，arena 的 id）；Sim、Solo 的 `BuildWorld` 與 Frame 的 `GameRules` 照它在 `GameContent` 找 arena 的 index（`WorldOptions::arena`）；沒有那張圖或沒帶（單人房間、`--connect`）用 Client 自己的（`ClientOptions::arena`），Match 開始後照舊跟隨 Match 的（`FollowMatchArena`）。大地圖卡要的接點。
  - ~~3.6：解像度是視窗的**邏輯像素**（`WindowSettings::size`、`ResizeWindow` 的單位）。Windows 的顯示縮放 125% 時 1920×1080 的邏輯視窗比 1080p 螢幕大。要不要改成實體像素（照 `WindowState::scaleFactor` 換算）是使用者的決定（他定的是「送現有的 `ResizeWindow`」），回報主會話問。~~ → 修訂 6 改成實體像素。
- 修訂 6（使用者的兩個決定，`v8-arch-gyo2-decisions-2026-11-26-night`）：
  - 3.6：解析度改實體像素，產品照 `WindowState::scaleFactor` 換算（`WindowSizeFor`、`FitWindow`），不動 Engine。macOS Retina（scale 2）上 1920×1080 的視窗佔畫面的一半大小，這是實體像素的意思。
  - 3.3：單人房間改成多人的房間畫面（同一份文件、同樣的面板），按鈕不同（單人「開始」、多人「準備」）；模式固定「生存」；地圖在房間裡選，經 `SceneChange::map` 進遊戲。舊的 `pvp_solo_room.json` 刪掉。多人房間的標題只留「部屋 #id」，模式與地圖移到兩列（兩個 canvas 同一個排法）。
  - 3.3／3.7：暫停（使用者實機試玩：「剛進入遊戲時立刻跳出暫停」）。原因：`GamePage::Playing` 的 `PauseOnRelease` 判的是「指標不是遊戲的」，而遊戲開始時指標本來就還不是遊戲的（第一下點擊才拿），所以 loading 一結束就進暫停。改成判「這一幀要暫停」：指標被交還（Tab、Esc、視窗失去焦點）或按了 Esc；遊戲開始時照舊顯示遊戲，~~第一下點擊拿指標（不是射擊）~~（修訂 17：進場時遊戲自動拿指標）。
  - 3.4：「選地圖沒用」（同一次試玩）。使用者：「我看到的都是原始的測試地圖」：試玩的整合版只有 `pvp_training_v1`、`pvp_corners_v1`、`biome_trial`，250 m 的 Extraction 在 #354、還沒合併。選圖的每一層（房間的 map → matches 的 `--arena` → Match 玩那張，services.log 第二場 `pvp_corners_v1` → `SceneChange::map` → Client 的 arena）都接上了，不改程式。另外屬實但不是這次原因的一件：`pvp_training_v1` 與 `pvp_corners_v1` 的幾何是同一份（只差出生點），兩張之間切換畫面不變；要不要改地圖資料由主會話問使用者。`--verbose` 的 log 加「選的地圖」與「遊戲玩的 arena」兩行，給下次試玩當依據。
  - 3.5：`#342`（大地圖）之後 arena 的畫面是每個 region 一個 Mesh3d、模型由 Client 持有，資產那一步不再等 arena 的模型（`ShowArena` 同一幀就換好）；`#348` 的 `ModelRef` 不用另外處理。
- 修訂 7（`v8-product-pvp-playtest-fixes`，LAN 實機場次的回饋 6「啟動時沒有標識」；使用者的決定「先用文字」）：
  - 3.1：新增場景 `Splash`：程式不帶 `--connect` 時的第一個場景（`ClientStart::first` 的預設仍是 `Menu`，測試照舊從主菜單開始）。Frame World 只放 `ui/pvp_splash.json` 的 `splash` canvas（黑底、文字「GYO」與「ENGINE」）；文件排好之後 `ClientStart::splashSeconds`（預設 2 秒）到了、或按任何鍵與滑鼠鍵，就 `SceneRequest{Menu}`。秒數從**排好**算起，載入慢不會把標識吃掉。換成圖檔只改那份文件（`text` 換 `image`），不改程式。
  - 3.7：跳轉照「場景之間」那一層（換 World），沒有另一套導航；啟動畫面只出現在程式的第一個場景，回主菜單（撤退、離開大廳）不會再看到。
- 修訂 8（模式配置 `v8-arch-gyo2-mode-config` 的 M1，使用者的決定「全部照推薦，空殼刪掉」，HANDOFF `v8-arch-gyo2-mode-config-m1`）：
  - 3.3／3.4：房間的「模式」改成模式配置的模式（`assets/object_fps_pvp/modes/`，[模式配置宣告](../../../docs/architecture/target/v2/mode-config-declaration.zh-Hant.md)第 3 節）。`coop`／`survival` 兩個佔位拿掉，等它們有自己的模式檔再出現；現在只有「核心 PvP」（`core_pvp`）。大廳建房在已安裝的模式之間切換（顯示模式檔的 `name`），單人用清單的第一個；房間服務的模式清單照地圖的做法讀 Match 的 content（`--content`，或 `--modes`），matches 起 Match 時帶 `--mode`；房間開始時經 `SceneChange::mode` 進遊戲。
- 修訂 9（Engine 的啟動 Logo `v8-arch-gyo2-boot-logo`，[宣告](../../../docs/architecture/target/v2/boot-logo-declaration.zh-Hant.md) Q4、Q5；使用者 2026-11-28「有這個PvP的開始畫面可以取消了。所有都是用這個的。」「照建議，核准」）：
  - 3.1：`Splash` 不再放 `ui/pvp_splash.json`（刪掉，`splashSeconds` 也拿掉），改成「Engine 的啟動 Logo 下面讀遊戲資料」：程式不再在開窗前讀 `GameContent` 與 `PresentationContent`，而是先建 Product、開窗，`Splash` 在 compute 執行緒跑 `ClientContent::load`，讀的期間 `BootLogoStatus::Hold()`；讀好填進各 World 共用的 `ClientContent`、`Release()`，Logo 淡完才換到 `ClientStart::afterSplash`（主菜單，或 `--connect` 的遊戲；`--connect` 也先經 `Splash`）。讀不到：`FrameNotes::content` 記原因、關窗，程式記錯誤後結束。`Splash` 不讀輸入，Logo 期間的按鍵不會點到菜單（原本按任何鍵跳過，現在不能跳過）。
  - Render World 加 `world_time`（每幀時間，`fixedStep=false`）與 `boot_logo`。
  - 宣告修訂 2（使用者「就選 A，開始」）：`Splash` 的讀檔改成掛 `WhileGenerating` 的 System（`WorkerTask`），讀的期間 `Hold()` Frame World 的生成，不再呼叫 Logo 的 `Hold`／`Release`；換場景的 System 掛 `AfterGenerating`（Logo 持有 Product 的生成閘門，淡完生成才結束）。`--frames` 在 `Splash` 只在生成結束後才數。
- 修訂 10（安全屋第一期 E1 `v8-product-expedition`，HANDOFF `v8-arch-gyo2-approve-414-phase1`；#414 D14 A、D17 A）：
  - 3.3／3.4：房間與單人房的「地圖」改成遠征（`assets/object_fps_pvp/expeditions/`：照順序的段，每段 arena＋模式或 `room`）。現有六張 arena 各是一段的遠征（id、名字與 arena 相同，順序照 `maps/arenas.json`），畫面與房間的 `map` 值和以前相同。`ScreenChange` 加 `expedition`；遊戲畫面照舊收這一段的 arena 與模式。
  - Match：`--expedition ID` 取代 `--arena`（matches 服務帶它），玩第一段；換段是 #414 第二期（E2）。
- 修訂 11（地圖與模式分開 `v8-arch-gyo2-map-is-map`，[宣告](../../../docs/architecture/target/v2/map-is-map-declaration.zh-Hant.md)第 2、4 節；使用者 Q1～Q6，HANDOFF `v8-arch-gyo2-map-is-map-q1-q6`）：
  - 3.3／3.4：模式（修訂 8）拿掉，規則分三層：共通、端（單人／多人，不是選的）、隊伍規則（房間選的；現在只有「生存」）。大廳的「ルール」在已安裝的隊伍規則之間切換，地圖清單是全部已安裝的遠征、不隨它變；房間顯示「ルール: …」。房間服務讀 `team_rules/team_rules.json`（`--team-rules`），房間的欄位是 `team_rules`，matches 起 Match 時帶 `--team-rules`；遊戲畫面經 `ScreenChange::teamRules` 收房間的隊伍規則。
  - 3.3：單人房間不選規則，固定是 `solo: true` 的那個（資料說哪個能單人玩）；修訂 8 的「單人用清單的第一個」撤回。單人的「開始」不帶規則。
  - 遠征的段只剩 `{arena}`（修訂 10 的「每段 arena＋模式或 `room`」改掉），遠征檔 version 2。
- 修訂 12（存檔批 `v8-arch-gyo2-save-loadout`，含併入的 #406 `v8-arch-gyo2-disconnect-keep-seat`；實作狀態，最終文字在存檔批合併前核准定）：
  - P7：存檔在 Client、單機聯機共用（`-save-loadout-rules`）；Gateway 宣告 D7 撤回。
  - 3.3：存檔檔名 `save.json`、格式換成 `client/Save.hpp`（身上、倉庫、戰績）；撤離照規則的 `result.write_back` 寫回（`result` 是共通規則 `rules/rules.json` 的種類，場地規則由 #421 T 建立後移過去：map-is-map 宣告第 7 節）。
  - 3.4：大廳的戰績讀本機存檔；聯機的上繳與結算回傳；自動重連 `ResumeMatch`（`Timeout` 與啟動時有 `entry` 才重連，`ClosedByRemote` 仍不重連）；聯機的撤離換成「この対戦を離れる」（`LeaveMatch`）。
  - 第 7 節「Match 等『全員載完』用輸入的就緒位元（net 沒有 client 訊息）」：存檔批第 1 步給 net 加了遊戲登記的 Client 訊息（`NetEntry::ClientMessage`）；就緒位元照舊用輸入，沒有改。
  - `seat`（保留座位的秒數）是多人端 `plays/multi.json` 的種類（只有多人端必填）。
  - 新增第 8 節 RC-SAVE1～3。
- 修訂 13（安全屋第一期 T `v8-product-training-no-save`，[安全屋第一期宣告](../../../docs/architecture/target/v2/safehouse-phase1-declaration.zh-Hant.md)第 2 節；使用者 Q-T1～Q-T3 A，HANDOFF `v8-arch-gyo2-safehouse-t-q1-q3`）：
  - 3.3／3.4：遠征的每一段帶場地（`stages/`：`training` 不收「身上」、`field` 收）。不收的場地，單人房不讀存檔、撤離不寫；多人不上繳、離開不寫。`result` 種類拿掉（推翻修訂 12 的「照 `result.write_back` 寫回」），「收了又還原」的路不再有。
  - 多人：「身上」在第一次上繳時從存檔讀（進畫面時只產生 `request`）。`MatchInfo` 加 `stageId`（`MatchInfoCodec` 9），Client 場地和 Match 不同時照 Match 的場地重建（和隊伍規則、arena 同一條路）。
- 修訂 14（安全屋第一期 S1 `v8-product-safehouse-base`，[安全屋第一期宣告](../../../docs/architecture/target/v2/safehouse-phase1-declaration.zh-Hant.md)第 3 節 S1-J5、J6）：
  - 一段除了撤離（單人）、離開（多人）之外，多一種結束：**出發口**（scene 的 `deploy`）。權威端（Match、Local World）數「連線中的玩家有幾人在出發口按了 E」，全員按了，這一段結束（`LegEnd`）。保留座位中的玩家不算、也不擋（連線斷了的人不拖住其他人）；按了不能取消。
  - 多人：Match 對每個玩家寫 `EndRound`（`EndLeg`），照既有的結算（`SettleRounds` → `CarriedOut`）結束每個人的這一局；Client 收到後照既有的路回大廳（不收「身上」的場地什麼都不寫）。
  - 單人：Local World 只記下「這一段結束了」，Client 的 `EndSoloLeg` 照撤離的結算（`EndSoloGame`，和 `Evacuate` 同一處）寫存檔，回單人房、照遠征選回，顯示「出発しました」。
  - 第一期只有一段的遠征：結束＝`after_last: leave`。換到下一段是第二期。
- 修訂 15（商人 `v8-arch-gyo2-merchant`，[商人宣告](../../../docs/architecture/target/v2/merchant-declaration.zh-Hant.md)第 4.1 節；使用者核准修訂 3，HANDOFF `v8-arch-gyo2-1204-approve-411-427`）：
  - 3.3：房間畫面（`room`、`solo_room`）拿掉商人的「準備中」面板；商人在安全屋的 scene 裡（`merchants` 組），任務的面板不動。
  - 3.7：遊戲畫面的頁面加 `GamePage::Talk`（交流頁）與 `Shop`（交易頁）。看著商人按 E → `Talk`；「取引する」→ `Shop`；交易頁的「戻る」→ `Talk`；「さようなら」與 Esc → `Playing`（遊戲重新拿指標，同「続ける」）。兩頁都不停單人的 `Solo` World（只有暫停停它）、不經 Match；交易頁寫的是 Client 存檔的「身上」。
- 修訂 16（安全屋第一期 S4 `v8-product-stash-ui`，[安全屋第一期宣告](../../../docs/architecture/target/v2/safehouse-phase1-declaration.zh-Hant.md)第 4 節）：
  - 3.7：遊戲畫面的頁面加 `GamePage::Stash`（倉庫頁）。看著倉庫箱按 E → `Stash`；「戻る」與 Esc → `Playing`（遊戲重新拿指標，同「続ける」）。不停單人的 `Solo` World、不經 Match；每次「預ける」「取り出す」讀、改、寫 Client 存檔的「身上」與「倉庫」一次（沒有搬動就不寫）；收「身上」的一段不搬。
- 修訂 17（`v8-product-pointer-on-enter`，使用者 2026-12-06 的決定，HANDOFF `v8-arch-gyo2-pointer-on-enter`）：
  - 3.3／3.7：進場時（loading 的框消失）遊戲自動拿指標，不再等第一下點擊；修訂 6 的「第一下點擊拿指標」作廢。做法：進 `GamePage::Playing`（Enter schedule 的 `EnterPlaying`）就是「遊戲要拿指標」（`present::Controls::RequestPointer`），`Controls` 在第一個有焦點、沒有框的幀拿——和「続ける」、商人與倉庫頁回遊戲同一條路（`BackToGame` 拿掉，各處只請求 `Playing`）。符合 `v8-arch-gyo2-cursor-frame-rule` 的「框消失，指標就回到遊戲」。
  - 拿指標不是射擊（進場時按著左鍵也一樣），也不觸發暫停（暫停判「這一幀要暫停」：指標被交還、Esc、失去焦點，修訂 6）。進場那一幀就要暫停（Esc、失去焦點）時，暫停取消還沒拿的請求（`CancelPointerRequest`），否則指標會在暫停的框出來前被拿走、暫停與遊戲來回切換（審查時發現）。Esc 也取消請求。
  - 視窗沒有焦點時（同一台機器的第二個 Client）不拿，等視窗拿到焦點的那一幀才拿：讓視窗到前面的那一下點擊，SDL 預設不交給程式（Windows 讀源碼確認，macOS 是推論），所以不必再點第二下，也不會變成射擊。
  - HUD 的「クリックで操作開始（Tab／Esc で解除）」拿掉。Tab、Esc、失去焦點，以及沒有框時點擊畫面拿指標（暫停的框沒顯示時的退路，`PlayOnCapture`）照舊（Tab 之後由 I4-ui 改成開關背包，`v8-arch-gyo2-i4-ui-tab-cursor-drag`）。
- 修訂 18（過場 `v8-arch-gyo2-cutscene` product-deploy-shot，[過場宣告](../../../docs/architecture/target/v2/cutscene-product-deploy-shot-declaration.zh-Hant.md) J5～J9、J21～J23 與修訂 3 第 8 節）：
  - 修訂 14 的出發口：誰出發、何時出發照隊伍規則的出發規則（`departure`：`together` 全員按了才全員出發，`each` 誰按誰出發；出貨的 `survival` 是 `each`）。出發的玩家拿到出發紀錄（`DepartureRecord`：出發口）。
  - 出發口的 scene 資料可指名過場（`cutscene`，只給 Client）。出發之後 Client 播過場、同時載入下一處；過場結束（播完、跳過、沒有過場）到離開之前是讀取畫面（預設進度條）。過場結束而且下一處載好，Client「好了」：多人在輸入裡帶 `kHoldReadyToGo`，Match 在那一步寫那個玩家的 `EndRound`（`together` 等有紀錄而連著的人全都好了才一起寫；保留座位中的人不等，`each` 立刻、`together` 跟著別人）；單人在好了時 `EndSoloLeg`。
  - 過場中操作不動玩家；Space 跳過，要回去的畫面的 UI 文件與它依賴的資源都載好之前不接受（播到結尾後不再提示）。
  - 出發時過場的 timeline 還沒載好就等它載完再播；過場都從頭播（晚到、重連的也是）；載入失敗才當作沒有過場。出發時開著的商人交流頁、交易頁與倉庫頁關閉，出發後不再打開。
- 修訂 19（安全屋第二期 E2 `v8-product-expedition-legs`，[第二期宣告](../../../docs/architecture/target/v2/safehouse-phase2-declaration.zh-Hant.md)第 3 節；使用者 2026-12-09「照建議，核准」：Q-E2-1 A、Q-E2-2 A、Q-E2-3 B）：
  - 3.4：遠征有下一段時，門的後續是換段而不是結算回大廳：等連著的人都出發、都好了，Match 在兩幀之間換成下一段的 World（`after_last: first` 的最後一段之後回第一段）；保留中的座位在換段時放掉，下一段只等換段當下連著的人。Client 知道 Match 現在的段不是自己的（`LegFollow::moveTo`，上一條）就在同一條連線上換（`LeaveOnEnd` 的換段分支；`v8-arch-gyo2-world-generation-gate` 修訂 2 換掉 `LegMovesOn`），帶著 `entry`：換到收「身上」的一段時照 3.4 上繳。過場照舊在舊 World 播；換段後由 loading 頁蓋住讀圖。
  - 3.7：跳轉表加「遊戲 → 遊戲（換段）」。
  - 出貨的「セーフハウス」遠征改成兩段：安全屋 → `kiriyu_extraction_250m`（場地 `training`：不讀不寫存檔）→ 安全屋。
- 修訂 20（撤離與回程第 1 個 PR `v8-product-pvp-extraction-loop`，[宣告](../../../docs/architecture/target/v2/pvp-extraction-loop-declaration.zh-Hant.md)第 2 節；使用者 2026-12-22「照建議，同意新增 raid 場地，核准撤離與回程動工」）：
  - 出貨的「セーフハウス」遠征第二段的場地由 `training` 改成新的 `raid`：收「身上」、死亡結束這一局、15 分鐘期限。取代 Q-E2-3 B 的「第二段改成 `field`」。
  - 一局的結果是 `RoundResult`（撤離、失敗）。撤離點按 E 的那一步結算成撤離；死亡滿秒數、到期限還沒撤離是失敗，結算的清單是空的。`CarriedOut` 帶結果。
  - 3.3：單人出發後進遠征的下一段（`ScreenChange::leg`），不再回單人房；沒有下一段才回單人房。撤離後照遠征回安全屋，失敗也回安全屋；存檔在那一刻寫，失敗時「身上」維持進場前的樣子。回到安全屋先顯示結果的彈框（`GamePage::Round`）。
  - 3.3：單人暫停頁的按鈕依所在的段：有撤離點的地圖是「撤離せずに戻る」（算失敗）、安全屋是「部屋に戻る」、~~其餘照舊「撤退する」（寫檔、回主菜單）~~（修訂 23：不看有沒有撤離點，只剩兩種）。
- 修訂 21（安全屋身上 `v8-product-pvp-safehouse-body`，[宣告](../../../docs/architecture/target/v2/pvp-safehouse-body-declaration.zh-Hant.md)；使用者 2026-12-23「開」）——**這一條整個由 `v8-product-pvp-save-safehouse-taken` 取代：安全屋收真的身上，`worn`、`WearCarried` 與直接改存檔的頁面都已刪除**：
  - 安全屋的場地規則 `entry` 是 `worn`：進場時 Client 讀存檔的「身上」，送 `WearCarried` 給跑遊戲的 World（多人是 Match，單人是 `Solo`），人物穿上那份副本。商人、倉庫頁、Tab 寫完存檔就再送一次；場上和存檔不同時每 `hand_in.resend_seconds` 重送。場上從不寫回存檔。
  - 3.7：`GamePage::Inventory` 在安全屋讀存檔，拖動與「装備」改存檔；X 是放進倉庫，拖到畫面外不動。倉庫頁（`GamePage::Stash`）選中身上的東西按 X 也一樣。其他場地的 Tab 不變。
  - 取代修訂 16 的「不經 Match」：倉庫頁仍只改存檔，改完 Match 的人物跟著換。
- 修訂 22（撤離與回程第 2 個 PR，同一份宣告第 2.4a 節；使用者 2026-12-23「正式版預設地圖也改成安全屋」）：
  - 3.3／3.4：單人房間與多人開房預設的地圖是「セーフハウス」（遠征清單的第一項），練習地圖排第二。
- 修訂 23（存檔的標記 `v8-product-pvp-save-mark`，[宣告](../../../docs/architecture/target/v2/pvp-save-mark-declaration.zh-Hant.md)；使用者 2026-12-28「轉給主會話，開卡重構。」）：
  - 程式裡存檔分成倉庫與身上兩段，身上那段帶著「在哪一場對局」（`SavedBody::match`）。檔案格式與版本不變，照舊寫 `carried`、`stash`、`entry`。
  - 開始新的一局、而且會用到「身上」（單人：這張圖收或穿；聯機：遠征有一段收或穿）時，先了結存檔裡還記著的上一場（`AbandonLastMatch`）：收到過就死亡數 +1，沒收到過就東西留在「身上」、戰績不變。單人在進場時做，聯機在房間開始、進遊戲之前做。寫不進檔就不開始，留在房間頁說明原因，聯機下一次輪詢再試。訓練場完全不碰存檔。
  - 3.3：單人從暫停頁離開一律不帶東西出來：收「身上」的圖記局數與死亡數，「身上」與倉庫維持進場前的樣子。安全屋與不收「身上」的圖是「部屋に戻る」（從聯機來的是「ロビーに戻る」），回進來的地方；其餘是「撤離せずに戻る」，回遠征的安全屋，沒有安全屋就回進來的地方。
  - 沒收到收據時，商人和倉庫一樣拿不到東西，畫面說明原因。
  - 3.4：聯機撤離成功、結局卻寫不進檔時，回大廳的那一行改說能做什麼（對局還在的話，重開遊戲會再記錄一次；開始新的一局就會消失），原因寫進 log。失敗的一場照舊在那一行說原因。
- 修訂 24（安全屋收真的身上 `v8-product-pvp-save-safehouse-taken`，[宣告](../../../docs/architecture/target/v2/pvp-save-safehouse-taken-declaration.zh-Hant.md)；使用者 2026-12-30 核准動工、2026-12-31 選 A）：
  - 取代修訂 21：出貨的安全屋的 `entry` 改成 `taken`，人物帶的就是玩家的身上，不再是存檔的副本。東西在場上搬，單人在撤離、出發、關倉庫時寫檔，聯機照進場、倉庫的搬動與結算寫。
  - 3.7：安全屋的 Tab 和其他場地一樣，X 與拖到畫面外都是丟在地上；倉庫頁的 X 仍是放進倉庫。
  - 3.3／3.4：聯機在安全屋離開，身上的東西失去、倉庫的留著，確認畫面寫明；存檔讀不到時單人進不了安全屋。
