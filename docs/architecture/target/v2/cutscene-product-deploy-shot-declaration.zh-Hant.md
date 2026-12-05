# 小宣告（草稿）：安全屋出發的過場——產品批 `product-deploy-shot`（`v8-arch-gyo2-cutscene`）

**這是草稿**：作者 Opus 5.5／high 子 Agent（偵察），2026-12-05。**還沒有人核准**；宣告段沒有跑任何建置或測試，只讀了程式與 git。
讀的是 `gyo2` `17629318f`（#440、#441 合併之後）；#437 讀的是 `origin/claude/gyo2-punch-pickup-sync` `3f704e079`。
範圍、判定、停止條件以已核准的[過場宣告](cutscene-declaration.zh-Hant.md)第 6.9、9、9.1、10 節為準，本份不推翻；素材與跳過以[合併核准頁](cutscene-merge-approval.zh-Hant.md)第 7 節第 7 件為準。本份只補「產品批動工前要定的事」。

---

## 0. 結論先講

1. **現在不能動工**，卡在四件：
   - (a) PR #437（draft，`ClientWorld.cpp` 的 `SendSound`／`PlaySounds`）還沒合併；宣告第 9.1 節第 6 條要等它。過場的音效正好要改同一個函式（第 6.2 節）。
   - (b) 第 4.2 節有四題要使用者定：第一期的「下一個場景」（U1）、多人的開始時刻怎麼到 Client（U2，推薦的那一案**動產品的 wire**）、過場中自己的身體（U3）、S1 的兩案 client 測試要不要改輸入（U4）。
   - (c) Match 端要在 S1 的 `EndLeg` 前加「等過場的長度」。宣告第 8 節寫明這是產品批的範圍（「只在門的後續之前加『等過場的長度』」），本份照這句讀成**不算**第 9.1 節第 6 條的「改 Match 的換段流程」；但改的是 S1 的函式，請主會話確認這個讀法。
   - (d) 估時：照查到的範圍，粗估 12～18 h（未量），超過宣告的 8～12 h；理由在第 6.4 節。
   - (e) 段別（卡片調度補，2026-12-05）：宣告第 9 節把本批列為下段（產品內、不改 Engine 介面）。U2 選 B 或 C 會動產品的 wire 協議，J3 會動產品的資料形式（scene 的 `deploy` 加 `shot`、進 digest）；照 `agents/navigator.md`〈上段と下段〉，碰到協議或資料形式就是上段。實作者、審查者、驗證者仍是 Opus／high（上段與下段相同），差別在這一批要當上段看待；交主會話確認。
2. **Engine 不用改**：產品要用的介面都在（`TimelinePlayer::Seek`／`Skip`、`RegisterTrackReader`、`AssetView::Ready`、`PlayRequest::clipOffset`、帶值 run condition；第 1.4 節）。沒有碰到「要改 Engine 介面」的停止條件。
3. **S1 的計數不改**：`CountDepartures` 不動；斷線的人照 S1 的規則不擋、也不算「看完」——Match 等的是固定的長度，沒有「誰看完了」的計數（第 4.1 節 J5）。
4. 門是 scene 的盒子（沒有 model），Frame World 的盒子實體只在第一次看到時放一次 `Transform`、之後不寫，所以門打開用內建的 `transform.translation` 曲線軌（第 4.1 節 J1）。

---

## 1. 依據與現況（`gyo2` `17629318f`）

### 1.1 S1 的門與「全員開門」

- **門是什麼**：scene 種類 `deploy` 的物件，資料 `{at, yaw, size, color, reach?}`（`games/object_fps_pvp/src/world/Fixtures.cpp:144-156`）。權威端與 Client 的 Sim World 都放成一個實體：`DeployGate{shape}`、`Interactable`、碰撞體、`FixturePose` 給的 `Transform`、`DeployState{}`（`Fixtures.cpp:94-110`、`:150-153`；型別 `games/object_fps_pvp/include/object_fps_pvp/world/Fixtures.hpp:57-70`）。
- **出貨的門**：`assets/object_fps_pvp/scenes/safehouse_team.json:7`，id 501，`at [16.8, 0, 7.0]`、`yaw 0`、`size [0.2, 2.2, 1.4]`——東牆邊一塊薄板。arena `assets/object_fps_pvp/maps/safehouse_team.json`（`scene` 指這個 scene）；場地 `stages/safehouse.json`（`harm_none`、`entry_empty`）；遠征 `expeditions/safehouse_team.json`（一段、`after_last: leave`）。
- **沒有 model、沒有會動的 `Transform`**：Frame World 的門＝`ApplyFixtures` 在第一次看到時插 `Transform{at, yaw}`、`GlobalTransform`、`Mesh3d`（`BoxModel`，樞軸在底面中心）、`ShownFixture`；之後只更新 `deploy` 的人數，不再寫 `Transform`（`games/object_fps_pvp/src/client/FixtureView.cpp:91-108`）。Frame 的門實體 id＝scene 物件的 id（`SceneEntity(501)`，同檔 `:94-104` 以 `fixture.id` 插入）。
- **計數在哪裡算**：`CountDepartures`（`Fixtures.cpp:158-184`），`FixedUpdate/PostUpdate`、`JudgeInteractions` 之後；有 net 時只在 server（`Fixtures.cpp:217-218`；`FixedSystem` 的最後一個參數＝`OnServer()`，`games/object_fps_pvp/src/world/GameSystems.cpp:12-21`）。所以**多人在 Match、單人在 Local（Solo）World 算，Client 的 Sim World 不算**。
- **計數的規則**：要算的人＝帶 `Owner`＋`PlayerBody` 的玩家、去掉 `SeatedPlayers::vacant`（保留座位中的）（`Fixtures.cpp:172-176`）；按過 E 的 user 記在 `Departures::users`，只增不減（`:165-169`）；`needed > 0 && ready == needed` → `LegEnd::ended = true`，一次（`:182`）。離開的人沒有玩家實體，不算。
- **成立之後（多人，第一期）**——過場要插的點是 `LegEnd::ended` 與 `EndLeg` 之間：

```text
Match  FixedUpdate/PostUpdate  CountDepartures         LegEnd.ended = true                      Fixtures.cpp:182
Match  Main/Update             EndLeg（OnServer，在 SettleRounds 之前）  每一步對還在的玩家送 EndRound   PvpWorld.cpp:1340-1346、:2112-2114
                               SettleRounds             CarriedOut 給它的連線；玩家與物品消失；
                                                        保留座位中的直接離開（DepartVacant）         PvpWorld.cpp:1355-1386
       （net ServerMessage CarriedOut）                                                          CarriedWire.cpp:133
Client Sim  Main/Update         NoteCarriedReplies       ClientView::outcome                       ClientWorld.cpp:1748
Client Frame Main/Update        WriteOutcome             不收的場地：LeaveGame「対戦が終わりました。記録しません」→ 大廳
                                                                                                 ClientWorld.cpp:2339-2346
```

- **成立之後（單人）**：

```text
Solo   FixedUpdate/PostUpdate  CountDepartures         LegEnd.ended = true                      Fixtures.cpp:182
Solo   ExchangeOut              SnapshotOf               ClientView::legEnded（只有權威端的讀得到）  ClientWorld.cpp:2633-2634
Frame  Main/Update              EndSoloLeg（在 Evacuate 之後）  EndSoloGame（不收的場地不寫檔）→ SoloRoom，同一個遠征
                                                                                                 ClientWorld.cpp:2171-2175、:3047、:2124-2132
```

- `LegEnd` 是每個 World 都登記的 Resource（`PvpWorld.cpp:2045`、`:2179`），只有 `ended` 一個欄位（`games/object_fps_pvp/include/object_fps_pvp/world/PvpWorld.hpp:369-372`），**沒有複製到 Client**（`ClientView::legEnded` 的註解「a Local World's」，`games/object_fps_pvp/include/object_fps_pvp/client/ClientWorld.hpp:329`）。多人的 Client 現在只看得到複製的 `DeployState{ready, needed}`（`Fixtures.cpp:61-67`、`:216`）與之後的 `CarriedOut`。
- **既有的「等 N 秒」**：沒有通用的延後機制；各 System 自己存 tick、用 `sim::TicksFor` 換秒數後比 `WT::Tick`，例 `ExpireVacantSeats`（`PvpWorld.cpp:1247-1255`）、`RespawnPlayers` 的 `respawnTick`（`:841-850`）。
- **S1 守「成立 → 後續」的既有測試**：
  - `tests/object_fps_pvp/world/SafehouseTests.cpp:403-422`（兩人都按 → `LegEnd` 成立、兩人都已結算消失 `[pvp-safe-deploy-ends]`，在 `Deploy(1, 4)` 之後就斷言）、`:424-465`（保留座位、離開）、`:467-478`（Local World）。這些用測試自己的 scene（`GateContent()`），不是出貨的。
  - `tests/object_fps_pvp/client/ClientTests.cpp:6336-6389`（多人：兩人出發 → 大廳、存檔不變；`FramesUntil(..., 400)`）、`:6391-`（單人 → 單人房；`FramesUntil(..., 400)`）。這兩案用**出貨的**安全屋。`FramesUntil` 每幀睡 2 ms、跑真實時間（`ClientTests.cpp:1441-1448`）。

### 1.2 Client 端（`ClientWorld.cpp`）

- **相機**：`kCamera`（3'000'010，世界相機，order 0）、`kViewCamera`（3'000'018，第一人稱武器，order 1）、`kHudCamera`（3'000'011，2D，order 2）在 Frame World 的 prepare 放（`games/object_fps_pvp/src/client/ClientWorld.cpp:3112-3154`）。`kCamera`、`kViewCamera` 都是 `Camera3d`。
- **`PlaceCamera`**：`Main/Update`、在 `ShowHud` 之後（`:2991`），query `K::Query<K::Write<T::Transform>, K::With<C::Camera3d>>`，寫**所有** `Camera3d` 到自己玩家的眼睛（`:834-849`）。過場相機若是 `Camera3d` 會被它蓋掉（宣告第 6.1 節已點出）。
- **相機看哪一層**：`RevealUnderCover` 在覆蓋之後才設層（`kCamera` 看 1、`kViewCamera` 看 `kViewLayer`、`kHudCamera` 看 `kHudLayer`，`:1896-1906`）；`PoseViewmodel` 每幀寫 `kViewCamera` 的層（`:1098`）。遊戲的覆蓋頁（暫停、離開）的 UI root 也掛在 `kHudCamera`（`:1941-1944`）。
- **自己的身體不畫**：角色只畫「其他活著的玩家」，`PoseCharacters`、`AddCharacters` 都跳過自己（`:943`、`:1017`）。
- **操作**：只有 Frame 的 `ReadControls`（`Main/PreUpdate`，`:627-700`）讀鍵盤滑鼠；它同時管指標（抓取、Esc、暫停的請求）與遊戲的按鍵。`Controls` 保留最後的按住狀態（`held_`），每次 `Take()` 給出（`games/object_fps_pvp/include/object_fps_pvp/present/Controls.hpp:104-121`）；Frame 的 ExchangeOut 每幀 `Take()` 交給 Sim（`ClientWorld.cpp:3191-3196`）。Sim 端 `StepInputOf` 有「stale」的路：不動、不按、不跳，視角與蹲照舊（`:700-730`；`SimControls::stale` 的說明在 `:226-241`，使用者 2026-11-25 定的語意）。Solo 用同一個 `StepInputOf`（`WriteLocalInput`，`:756-763`）。
- **run condition 的現況**：遊戲的頁用 `state_machine` 的 `InState<GamePage, …>`（`:3041-3044`）；`ShowArena` 用 `WhileGenerating`（`:2985-2988`）。操作的 System 沒有掛條件。
- **單人的暫停**：Frame 的 ExchangeOut 在 `GamePage::Paused` 時 `SetPaused`（`:3200-3201`），Solo World 的 virtual time 停（`:2888-2891`）。**Frame World 自己的時間不停**。
- **素材怎麼等**：`RequestAssets` 要求一次（`:592-621`），`TrackReadiness` 把 `ClientAssets` 的 Handle 放進一個群組問 `view->Ready(handles)`，條件是 `allFinished && dependenciesFinished`（失敗不擋遊戲，`:1813-1845`）。畫面之間：每個畫面換掉 Frame World（`games/object_fps_pvp/include/object_fps_pvp/client/Screens.hpp:1-15`），大廳的文件 `object_fps_pvp.ui.lobby`（`LobbyScreen.cpp:181`）、單人房 `object_fps_pvp.ui.room`（`SoloScreen.cpp:99`）都在新畫面的 World 建好後才 `Load`（`Screens.cpp:391-396`）。loader 登記在 Product 的 `AssetLoaderRegistry`（`ClientWorld.cpp:3680-3703`）。
- **timeline 的使用**：產品**完全沒有**用 `timeline`／`world_timeline`／`timeline_model`（`git grep -i timeline -- games config tests/object_fps_pvp` 只命中無關的內插時間線）。Frame World 的單元表沒有 `world_timeline`（`ClientWorld.cpp:3767-3768`）；`main` 的 `gyo_product_units` 沒有（`games/object_fps_pvp/CMakeLists.txt:130-136`）；client 函式庫不連 `GYO::Timeline`、`GYO::WorldTimeline`（`:105-108`）；`world` 函式庫（Match 也連）不連 `GYO::Timeline`（`:72-75`、`:138-141`）。`world_timeline`、`timeline_model` 都是 `default=no`（`config/modules.csv:39-40`）；`timeline` 是 `library_only`（`:10`）。
- **音效**：`ClientSound{submitter}`（`ClientWorld.cpp:404-416`）；所有聲音經 `SendSound`，它**丟掉** `SoundHandle`（`:445-450`）。素材 `a.clips` 由 `RequestAssets` 照 id `Load<AU::Clip>`。出貨有 `object_fps_pvp.audio.door_open`（`assets/object_fps_pvp/asset_catalog.json:99`）。

### 1.3 Match 端（多人）

- 後續在 `EndLeg`（Match 的 World，`Main/Update`、`OnServer`，`PvpWorld.cpp:2112-2114`）。可以接的延後機制：上面的 tick 比較寫法（`:1247-1255`）。
- Match 讀內容的方式：`LoadGameContent` 用檔案系統讀 arena 的 `scene`（相對路徑）、`ParseScene`（`PvpWorld.cpp:1860-1878`）；scene 物件的讀者是純函式，只拿得到 JSON 與物品表（`games/object_fps_pvp/include/object_fps_pvp/world/SceneKinds.hpp:35-52`）。
- Match 能讀 `gyo.timeline` 的長度：`timeline` 是不連 World 的函式庫，`ParseTimeline(utf8Json)`（`engine/modules/timeline/include/engine/timeline/TimelineCodec.hpp:48`）；依賴只有 asset、json（`config/modules.csv:10`），`world` 函式庫本來就連這兩個。要在 `object_fps_pvp_world` 加 `GYO::Timeline`（產品的 CMake）。
- 「開始的 tick」怎麼到 Client：**現有的訊息裡沒有**。`LegEnd` 不複製；`DeployState` 複製的是人數、沒有 tick。net 提供 `ReplicateResource<R, V>` 與「綁在結構 tick 上」的 `ServerMessage<M>`（`engine/modules/net/include/engine/net/Replication.hpp:6-14`、`:1057`、`:1130-1133`）；**任何新的複製或訊息都會改 protocol hash**（名字、順序、codec 版本，`Replication.hpp:13-14`），屬產品的 wire 變更。Client 估得到 Match 現在的 tick：`ClientView::remoteTick`、`latestConfirmed`、`stepNanoseconds`（`ClientWorld.hpp:316-323`；`SnapshotOf` 填，`ClientWorld.cpp:2580-2640`，`remoteTick` 在 `:2623`）。

### 1.4 Engine 這一側（只讀；確認接線點）

| 要的東西 | 在哪 | 夠不夠 |
|---|---|---|
| 播放器、`Seek(t, Silent/Report)`、`Skip()`、`playhead.paused`、`afterEnd` | `engine/modules/world_timeline/include/engine/world_timeline/TimelinePlayer.hpp:89-120`；`engine/modules/timeline/include/engine/timeline/Playhead.hpp:18-26` | 夠 |
| 綁定表 | `TimelinePlayer.hpp:125-` `TimelineBindings::Set` | 夠 |
| `TimelineFinished`、`TimelineSegment{entered, cause, clipTime}` | `TimelinePlayer.hpp:262-298` | 夠 |
| 產品登記音效種類 | `RegisterTrackReader<Body>`（`engine/modules/world_timeline/include/engine/world_timeline/WorldTimelineModule.hpp:186-192`），「在有 world_timeline 的 World 的 Build 裡呼叫」；產品的 `world.build` 在所有單元的 Build 之後跑（`engine/orchestration/src/Product.cpp:381-396`） | 夠 |
| 推進的時機 | 預設 `Main/PostUpdate`，在 transform 傳遞與 camera 更新之前（`WorldTimelineModule.hpp:62-66`） | 夠（`PlaceCamera` 在 `Main/Update`） |
| 「到齊了沒」 | `AssetView::Ready(handles)`、`AssetReadiness::complete`（`engine/modules/world_asset/include/engine/world_asset/AssetView.hpp:66-85`、`:163-165`） | 夠 |
| 音效從中段播 | `PlayRequest::clipOffset`（`engine/modules/audio/include/engine/audio/Mixer.hpp:56-61`） | 夠 |
| 帶值 run condition | `ResourceEquals<R>`（`engine/ecs/kernel/include/engine/kernel/Conditions.hpp:45-48`） | 夠（本份的鎖輸入最後不用它，第 4.1 節 J9） |
| timeline 的 loader | `TimelineLoader`，型別 `timeline`、格式 `json`（`engine/modules/timeline/include/engine/timeline/TimelineLoader.hpp:33-40`） | 夠；產品要在 `ConfigureClient` 登記 |

沒有找到「產品做不到、非改 Engine 不可」的缺口。

### 1.5 PR #437 改了 `ClientWorld.cpp` 的哪幾段

`git diff origin/gyo2...origin/claude/gyo2-punch-pickup-sync -- games/object_fps_pvp/src/client/ClientWorld.cpp`（+11／−7，四段）：

1. include `engine/audio/AudioFormat.hpp`。
2. `SendSound` 多一個參數 `clipOffset`（預設 0）並傳給 `PlayRequest`（`gyo2` 的 `:445-450`）。
3. `PlaySounds` 的 `send` lambda 多一個 `clipOffset`（`:1309-1320`）。
4. `shotHeard` 用 `present::SyncFrames(shot, AU::kSampleRate)` 當偏移（`:1347-1359`）。

**和過場重疊**：過場的音效要用同一個 `SendSound` 帶 `clipOffset`，而且要拿回 `SoundHandle` 才能在片段離開時 `Stop`——改的就是第 2 段那個函式。其餘過場要改的段（`PlaceCamera`、相機的 prepare、`EndSoloLeg`、`StepInputOf`／ExchangeOut、`TrackReadiness`／`RequestAssets`、單元表、`ConfigureClient`）#437 沒碰。

另外查了其他開著的 PR（`gh pr view --json files`，只看檔名）：#432（I4 data，draft）改 `PvpWorld.cpp`（`:45`、`:916-940`、`:1665-1725` 附近，不含 `EndLeg`）、遊戲的 `CMakeLists.txt`（3 行）、`asset_catalog.json`；和本批會在同一批檔案上，但沒有改同一段。#436、#442、#420、#434 沒碰這些檔。

---

## 2. 前提表

| 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|
| 過場只插在「全員開門」與後續之間，不定義後續 | 宣告第 3.1 節、第 6.9 節（Q6 A；主會話判） | J4、J5、J6：不改 `CountDepartures`、不改 `SettleRounds`／`WriteOutcome` |
| 多人的後續時間由 Match 決定；本機跳過只提早看到最後一格 | 宣告第 6.9 節 | J5：Client 仍在 `CarriedOut` 時離開；U2 |
| Match 照 timeline 的長度延後後續；長度從同一份 `gyo.timeline` 讀 | 宣告第 6.9 節、第 8 節 | J4、J3 |
| 「大家同時看」＝遊戲自己的訊息帶開始的 tick＋`Seek` | 宣告第 6.6 節（Q3 A） | U2（推薦的案動 wire） |
| 過場素材隨它所在的場景載入；Skip 等下一個場景的 `Ready` | 使用者 2026-12-04（合併核准頁第 7 件） | J2、U1 |
| loader-deps 合併前產品自己列 | 使用者 2026-12-04（7b A） | J2 |
| Engine 只回答「到齊了沒」，播放器不擋 `Skip()` | 使用者 2026-12-04（7a B） | J7 |
| 相機接管＝另一台相機＋`camera.active` 軌；遊戲相機與過場相機不混合 | 宣告第 6.1 節、第 7.1 節第 3 條 | J8；U3 的範圍 |
| 第一版用切（cut）＋黑邊，不做淡入淡出 | 宣告 Q9 C | J15 |
| 音效用起始偏移續播 | 宣告 Q8 A（`audio-offset` 已合併） | J12 |
| 產品批不改 Engine 介面 | 宣告第 9 節（下段） | 第 1.4 節的確認 |
| 要改 S1 的計數或 Match 的換段流程 → 停 | 宣告第 9.1 節第 6 條 | 第 0 節 (c)；U2、U4 |

---

## 3. 設計：過場插在哪、各改什麼檔

### 3.1 插入點

- **多人**：Match 的 `EndLeg` 從「`LegEnd::ended` 那一步起」改成「`LegEnd` 成立後滿過場長度那一步起」才送 `EndRound`；`CountDepartures`、`SettleRounds` 不動。Client 在得知 `LegEnd`（U2）時開始播並 `Seek` 到 Match 那邊已經過的時間；離開仍是 `CarriedOut` → `WriteOutcome`（不改）。
- **單人**：Solo World 不改。Frame 在 `ClientView::legEnded` 變真的那一幀開始播；`EndSoloLeg` 多等「過場播完（含跳過）」。

### 3.2 改的檔（大約的改動；不寫實作）

| 檔 | 改什麼 |
|---|---|
| `games/object_fps_pvp/src/world/Fixtures.cpp`、`Fixtures.hpp` | `ReadDeploy` 收選填的 `shot`（timeline 的 asset id）；scene digest 收 id 與長度（J3） |
| `games/object_fps_pvp/src/world/PvpWorld.cpp`、`PvpWorld.hpp` | `LegEnd` 加成立的 tick；`EndLeg` 照 `ExpireVacantSeats` 的寫法等長度（J4）；`LoadGameContent` 讀 shot 的長度（J3）；U2 選 B 時 `LegEnd` 加 `ReplicateResource` |
| `games/object_fps_pvp/src/client/ClientWorld.cpp`、`ClientWorld.hpp` | 過場相機實體與 `EyeCamera` 標記、`PlaceCamera` 的 query（J8）；播放器的開始、綁定、`Seek`（J5、J6）；`EndSoloLeg` 等播完（J6）；跳過鍵與提示（J7）；鎖輸入（J9）；HUD 與頭頂名字（J10）；單人暫停（J11）；音效的種類（J12）；`RequestAssets`／`TrackReadiness` 加過場素材（J2）；Frame 的單元表加 `world_timeline`（J13）；`ConfigureClient` 登記 `TimelineLoader`；U3 選 A 時 `PoseCharacters`／`AddCharacters` |
| `games/object_fps_pvp/src/client/FixtureView.cpp` | 不改（門的 `Transform` 只在第一次放，timeline 寫得進去） |
| `games/object_fps_pvp/CMakeLists.txt` | client 連 `GYO::Timeline`、`GYO::WorldTimeline`；world 連 `GYO::Timeline`；`main` 的 `gyo_product_units` 加 `world_timeline` |
| `assets/object_fps_pvp/timelines/safehouse_team_deploy.json`（新）、`asset_catalog.json`、`scenes/safehouse_team.json` | 過場檔、目錄一條、門加 `shot` |
| `games/object_fps_pvp/docs/scene-format.zh-Hant.md`、遊戲流程宣告、`mutations.json`、dev_log | 文件與突變 |
| `tests/object_fps_pvp/world/SafehouseTests.cpp`、`tests/object_fps_pvp/client/ClientTests.cpp` | 新案例（第 5 節）；U4 決定既有兩案怎麼處理 |

---

## 4. 動工前要定的

### 4.1 卡片照源碼與命名規範自己判的（隨動工前核准一併核准）

| # | 題目 | 判斷 | 依據 |
|---|---|---|---|
| J1 | 門打開用哪一種軌 | 內建 `transform.translation` 曲線軌，綁 Frame 的門實體（`SceneEntity(501)`）；薄板沿 +z 滑開 1.4 m（滑動不受樞軸影響）。不用 model 片段軌 | 門沒有 model、樞軸在底面中心；`ApplyFixtures` 之後不寫 `Transform`（`FixtureView.cpp:94-108`） |
| J2 | 過場檔放哪、屬於誰、何時載 | `assets/object_fps_pvp/timelines/safehouse_team_deploy.json`，id `object_fps_pvp.timeline.safehouse_team_deploy`，目錄型別 `timeline`。屬於安全屋的 scene；安全屋的遊戲畫面載入時一起等：`RequestAssets` 要 timeline，`TrackReadiness` 先放 timeline 的 Handle，它 `Loaded` 之後再走片段、照種類（`sound` → `AU::Clip`）`Load` 並放進同一群組（兩步）。loader-deps 合併後拿掉這段 | 合併核准頁第 7 件 (二) 末段；id 照 `object_fps_pvp.<種類>.<名>`（`asset_catalog.json:51-112`）；`TrackReadiness`（`ClientWorld.cpp:1813-1845`） |
| J3 | 過場由誰指名、長度從哪來 | scene 的 `deploy` 物件加選填 `shot`（asset id）。兩端讀內容時：Match 與 Client 都在 `LoadGameContent` 經目錄找到檔、`ParseTimeline` 取 `duration`，放進內容；scene digest 收 id 與長度（兩端不一致＝既有的 `MismatchKind::Scene`）。沒有 `shot`＝沒有過場、長度 0 | 過場屬於所在的場景；門是觸發者。宣告第 6.9 節「長度從同一份 `gyo.timeline` 讀」；`ParseTimeline`（`TimelineCodec.hpp:48`）；scene 讀者是純函式（`SceneKinds.hpp:35-52`），所以讀檔放 `LoadGameContent`（`PvpWorld.cpp:1860-1878`）。不把秒數另外寫進資料（兩個來源會分歧） |
| J4 | Match 延後後續的做法 | `LegEnd` 加 `tick`（成立的那一步，`CountDepartures` 寫）；`EndLeg` 在 `tick->value - leg.tick >= TicksFor(長度)` 之前不送 `EndRound`。長度 0 時和現在同一步，S1 的 world 測試（用測試自己的 scene）不受影響 | 照 `ExpireVacantSeats`（`PvpWorld.cpp:1247-1255`）；宣告第 8 節。讀法見第 0 節 (c) |
| J5 | 多人的播放、對時、離開 | Client 得知 `LegEnd`（U2）那一幀開始播，`Seek((remoteTick − 成立 tick) × step, Silent)`；已經過了長度就直接 `Skip()`（重連進來的人）。離開仍由 `CarriedOut` 決定，`WriteOutcome` 不改。本機跳過＝`Skip()`，停在最後一格等 `CarriedOut`。斷線的人：Match 不追蹤誰看完，等的是固定長度，斷線者照 S1 在 `EndLeg` 時離開（`DepartVacant`）。全員跳過也不提早換段（要的話得有 Client → Match 的訊息與計數，屬停止條件，本批不做） | 宣告第 6.9 節；`ClientView::remoteTick` 等（`ClientWorld.hpp:316-323`）；`SettleRounds`（`PvpWorld.cpp:1355-1386`） |
| J6 | 單人的播放與跳過 | `legEnded` 變真的那一幀開始播；`EndSoloLeg` 多一個條件：沒有過場，或過場的播放器已 `Ended`（自然播完或 `Skip`）。跳過真的提早接後續 | 宣告第 6.9 節；`EndSoloLeg`（`ClientWorld.cpp:2171-2175`） |
| J7 | 跳過鍵、何時接受 | 鍵＝Space（過場中跳躍沒有用途；Esc 留給暫停、E 是互動）。U1 的群組 `complete` 之前不顯示提示、不接受；之後在 HUD 的提示列顯示「[Space] スキップ」。播放器不擋 `Skip()`，判斷全在產品 | 合併核准頁第 7 件 (一)；提示沿用 `kPromptText`（`ClientWorld.cpp:147`） |
| J8 | 過場相機 | 新的 Frame 實體 `kShotCamera`（固定 id，接在 3'000'022 之後），`Camera{active=false}`、`Camera3d`、`Projection`（透視）、`ComputedCamera`、`CameraView`、`CameraTarget`、層 1、天空色清除。標記元件 `EyeCamera` 放在 `kCamera` 與 `kViewCamera`，`PlaceCamera` 的 query 改成 `With<EyeCamera>`。綁定名：`shot_camera`、`eye_camera`、`view_camera`、`gate`；timeline 在 t=0 用 `camera.active` 把前兩個切過來（cut）。播完不還：`afterEnd = Release`，第一期段結束畫面就換掉 | 宣告第 6.1 節、第 7.1 節第 3 條；相機的 prepare（`ClientWorld.cpp:3112-3154`）；名字照 Bevy 的標記元件（`Camera3d` 本身也是標記） |
| J9 | 鎖輸入 | Frame 有一個 Resource 記「過場在播」，經 exchange 交給 Sim／Solo（同 `SetPaused` 的路）；Sim／Solo 在 `StepInputOf` 走 `stale` 的同一條路：不動、不按、不跳，視角與蹲照舊。`ReadControls` 照跑（Esc 與指標照常） | **和宣告第 6.2 節「掛 run condition」的字面不同**。理由：`ReadControls` 一個 System 同時管指標與遊戲鍵（`ClientWorld.cpp:627-700`），擋掉它會讓 `Controls` 留著最後的按住狀態、`Take()` 照給（`Controls.hpp:104-121`）——玩家繼續走；Solo 的 `PlayerInput` 是元件，擋掉 `WriteLocalInput` 會沿用上一步的值。`stale` 是已有、已定語意的中性輸入（`ClientWorld.cpp:226-241`、`:700-730`）。判定改寫成「過場中玩家不動、不按」（第 5 節） |
| J10 | HUD、頭頂名字 | 過場中不顯示準星、HP、彈數、提示（跳過提示除外）與頭頂名字；暫停與離開頁照常 | 頭頂名字照 `kCamera` 的投影放（`ShowOverheads` 在相機更新之後，`ClientWorld.cpp:3017-3018`），過場相機接管時位置會錯。做法（`ShowHud` 內判斷，或 HUD 的層）實作時照 overlay 與 HUD 精靈是不是同一層再定（未確認，第 7 節） |
| J11 | 單人暫停時 | 過場跟著暫停頁停（`playhead.paused`）；多人不停 | Solo World 在暫停頁停（`ClientWorld.cpp:2888-2891`、`:3200-3201`），Frame 自己的時間不停；過場若照播，單人暫停回來時已經播完 |
| J12 | 音效的種類（Q8 A） | 種類名 `sound`，`RegisterTrackReader<Timeline::Segments>(setup, "sound")`；片段的 `asset`＝音效的 asset id（第一版用 `object_fps_pvp.audio.door_open`）；`TimelineSegment` 進入時 `Play`（`clipOffset`＝`clipTime × AU::kSampleRate`，同 #437 的 `SyncFrames` 換法），離開時 `Stop`。要拿回 `SoundHandle`：#437 合併後讓 `SendSound` 回傳它。第一版不定位（置中） | 宣告第 6.3 節、Q8 A；`Mixer.hpp:56-61`；`SendSound`（`ClientWorld.cpp:445-450`） |
| J13 | 單元與連結 | Frame 的單元表加 `world_timeline`；`main` 的 `gyo_product_units` 加 `world_timeline`；`TimelineLoader` 在 `ConfigureClient` 登記。`timeline_model` 不加：第一版的鏡頭是手寫 key；使用者要用 Blender 的鏡頭時加這個單元即可（`FbxLoader` 已登記，`ClientWorld.cpp:3699`） | 宣告 Q4 B 允許兩種；不先放用不到的 |
| J14 | 鏡頭從哪裡開始 | 固定的鏡頭（從門附近拉遠），不從每個玩家的眼睛開始 | 眼睛的位置每個 Client 不同，timeline 是同一份資料；從眼睛接過來是相機混合，宣告第 6.1 節第一版不做 |
| J15 | 黑邊 | `camera.letterbox` 曲線寫過場相機 | 宣告 Q9 C；內建種類（`timeline.zh-Hant.md` 第 4 節） |
| J16 | 過場檔載入失敗 | 不播，直接照 J5／J6 接後續（多人 Match 仍等長度；Client 等 `CarriedOut`） | 失敗只告知、由作者決定（AGENTS §1-9）；`TrackReadiness` 的「失敗不擋遊戲」（`ClientWorld.cpp:1839`） |
| J17 | 座標 | timeline 的值用安全屋地圖的絕對座標 | 過場屬於這個場景；Q4 B 的 Blender 鏡頭也是在地圖的參考裡做（宣告 Q4） |

### 4.2 要使用者決定的

#### U1 第一期的「下一個場景」與跳過的群組

前提：第一期段結束後去的是畫面（多人：大廳；單人：單人房），不是另一張地圖；每個畫面換掉 Frame World，新畫面的文件在新 World 建好後才要求（第 1.2 節）。所以第一期沒有「背景在載的下一張地圖」。

- **A**：「下一個場景」＝要回去的畫面的 UI 文件（大廳 `object_fps_pvp.ui.lobby`、單人房 `object_fps_pvp.ui.room`）。過場開始時 `Load`，`Ready({那個 Handle}).complete` 之後才顯示、接受跳過。E2 換 World 時把群組換成下一段的地圖與它的過場素材，產品的寫法不變。
- **B**：第一期群組是空的，一開始就能跳；「等載完」的寫法到 E2 才有內容。
- **C**：第一期不提供跳過，E2 再做。

別家：Bevy 由用的人自己問 `is_loaded_with_dependencies`（`~/Code/GitHome/bevy/crates/bevy_asset/src/server/mod.rs:1161-1163`，`6a911653f`）；Godot `ResourceLoader::load_threaded_get_status`（`~/Code/GitHome/godot/core/io/resource_loader.cpp:887`，`94fc09c`）；兩家都沒有規定「跳過」何時可用。CoD 沒有源碼，依據是使用者說的做法。

**推薦 A**：照使用者定的規則（下一個場景載完才能跳），第一期就有真的查詢點，測試能驗「沒到齊時不接受」；E2 只換群組的內容。B 讓這條路到 E2 之前沒有被驗過；C 和第一個用例要驗「跳過」（宣告 Q6 A 的理由）不合。**未確認**：畫面換掉後 store 會不會留著這份文件（Handle 隨 World 消失時是否釋放），A 的「提前載」是否真的省到時間要實作時看；它不影響 A 的正確性。

#### U2 多人：Client 怎麼知道「段結束了、從哪一個 tick」（**B、C 動產品的 wire**）

- **A（不動 wire）**：Client 從複製的 `DeployState` 推：第一次看到 `ready == needed > 0` 就當成結束，tick 取那張畫面的 `latestConfirmed`。誤差在一個送出間隔內。**缺點**：在 Client 重寫一次權威端的規則（`Fixtures.cpp:182` 的 `needed > 0 && ready == needed`）；之後規則改了（例：過半數）就分歧；結束後有人入座時 `DeployState` 會變回 `ready < needed`。
- **B（動 wire）**：`LegEnd` 加成立的 tick，用 `ReplicateResource<LegEnd>` 複製給 Client（`Replication.hpp:1057`）。狀態，重連的人也拿得到；tick 是準的。protocol hash 變（Client 與 Match 同一個 build，握手照比；Gateway 的協議不動）。
- **C（動 wire）**：新的 `ServerMessage<LegEnded{tick}>`（綁在結構 tick 上，`Replication.hpp:1130-1133`）。事件，重連的人收不到。

別家：Unity Netcode 的說明——RPC 適合「遊戲流程的事件」，但不持久，重連的人看不到；要持久的狀態放 ghost 元件（`~/Code/GitHome/com.unity.netcode/Documentation~/rpcs.md:11-30`），而 ghost 欄位可以直接是 `NetworkTick`（`Tests/Runtime/Utils/GhostIdAndTickCheckerAuthoring.cs:10`）。bevy_replicon 保證事件不會比它需要的複製先到（`~/Code/GitHome/bevy_replicon/src/lib.rs:464-466`，`d80c849`）。GYO 的 `ServerMessage` 也是「結構套用之後才寫進 Message」。

**推薦 B**：結束是權威端的決定，照「修源頭」讓 Client 讀這個決定本身，不在 Client 重推規則（A）；它是持續的狀態，重連時也成立（Unity 的分法）；宣告第 6.6 節原本就寫「Match 用遊戲自己的訊息帶開始的 tick」。**B、C 都是 wire 變更**，所以列在這裡；只改產品，不改 Engine。

#### U3 過場中自己的身體

現況：角色只畫其他玩家，自己不畫（`ClientWorld.cpp:943`、`:1017`）。固定的鏡頭拍到門前時，每個人都看得到隊友、看不到自己——每個 Client 看到的畫面「少一個不同的人」。

- **A**：過場在播時把自己也畫成第三人稱的角色（`PoseCharacters`、`AddCharacters` 在過場中不跳過自己；第一人稱的武器跟著 `kViewCamera` 關掉）。粗估多 2～4 h（未量）。
- **B**：不畫自己；鏡頭設計成不拍玩家站的地方（只拍門）。玩家按 E 時必然站在門前（`reach`），鏡頭能避開的範圍很小。
- **C**：過場中所有角色都不畫（只拍門與房間）。每個 Client 一致，但「全隊出發」的畫面沒有隊伍。

別家：本機無源碼可對（Source 的 `ShouldDrawLocalPlayer` 不在 `~/Code/GitHome/source-sdk-2013-files` 的 6 個檔裡；Unity Timeline、Unreal Sequencer、CoD 都沒有本機源碼）。Bevy、Godot 沒有「本機玩家」的概念，由遊戲決定。

**推薦 A**：第三人稱的鏡頭拍到自己是玩家預期的畫面；B 的限制在資料上守不住，C 失去第一個用例的意思（全員出發）。代價是動角色的畫法，估時跟著加（第 6.4 節）。

#### U4 S1 的兩案 client 測試

出貨的安全屋掛上過場之後，`ClientTests.cpp:6336`（多人）與 `:6391`（單人）在「出發 → 回大廳／單人房」之間多了過場的長度；兩案都用 `FramesUntil(..., 400)`、跑真實時間（`:1441-1448`），幾秒的過場很可能超過上限。宣告第 10 節寫「S1 的既有測試不改」。

- **A**：改這兩案的**輸入**——單人在過場中按跳過鍵（同時驗 J6）、多人把等待上限加到「過場長度＋餘裕」；判定（回到哪個畫面、存檔逐位元組不變）不變。照 S1 第 3.6 節的格式寫「改判定的檢證」，交主會話確認（同 HANDOFF `v8-arch-gyo2-safehouse-s1-shipped-asserts` 的處理）。
- **B**：出貨的安全屋先不掛過場；產品批只用測試自己的 scene 驗收，出貨資料等使用者在實機看過再掛（另一個小變更）。

別家：不適用（本 repo 的測試流程）。

**推薦 A**：守的性質不變，只動輸入，有 S1 的先例；B 讓第一個用例在出貨內容裡不存在，和 Q6 A 的目的不合。

---

## 5. 判定、測試、突變（對照宣告第 10 節 `product-deploy-shot` 列）

標籤 `[pvp-shot-…]`；突變 id `pvp-shot-…`。`cpu` 測試。

| 宣告的判定 | 本份的寫法 | 測試位置 | 突變（候選） |
|---|---|---|---|
| 全員開門後先播、播完才接後續，後續和 S1 的相同（S1 的既有測試不改） | 多人：scene 帶 `shot` 時，`LegEnd` 成立後滿長度之前玩家都還在、沒有 `CarriedOut`；滿長度那一步起照 S1 結算。沒有 `shot` 時和 S1 同一步（S1 的 world 測試不改）。S1 的 client 兩案見 U4 | `tests/object_fps_pvp/world/SafehouseTests.cpp`（新案用測試自己的 scene＋一份測試的 timeline） | `pvp-shot-endleg-no-wait`（`EndLeg` 不等）；`pvp-shot-wait-from-now`（從每一步重算而不是成立的 tick） |
| 多人時後續延後的長度＝timeline 的長度 | 等的 tick 數＝`TicksFor(timeline 的 duration)`；改 timeline 的 `duration` 等的跟著變；`shot` 與長度進 scene digest | 同上；`world: scene:` 的讀檔與 digest 案 | `pvp-shot-duration-fixed`（寫死秒數）；`pvp-shot-not-in-digest` |
| 過場中操作的 System 不跑 | **改寫（J9）**：過場中玩家不動、不按（Sim／Solo 收到中性輸入）；過場結束（單人跳過）前不恢復 | `tests/object_fps_pvp/client/ClientTests.cpp` | `pvp-shot-input-not-locked` |
| 單人跳過後到同一個後續 | 單人：U1 的群組 `complete` 之前按跳過不接受；之後按跳過 → 單人房，和不跳過的同一個 `ScreenChange` | 同上 | `pvp-shot-skip-before-ready`；`pvp-shot-solo-no-wait`（`EndSoloLeg` 不等播完） |
| `PlaceCamera` 不寫過場相機 | 過場中過場相機的 `Transform`＝timeline 的值，眼睛相機照 `PlaceCamera`；`camera.active` 切過去 | 同上 | `pvp-shot-place-all-cameras`（拿掉 `EyeCamera` 的過濾） |
| （新）多人的對時 | U2 B：Client 開始時的播放頭＝Match 已經過的時間（容許一步的誤差）；已過長度的重連者直接在最後一格 | 同上 | `pvp-shot-no-seek` |
| （新）過場素材隨場景載入 | 安全屋的讀取畫面等到 timeline 與片段的素材（兩步）才結束 | 同上 | `pvp-shot-segments-not-waited` |

- 音效（J12）：測試裡沒有混音裝置時 `ClientSound::submitter` 是空的（`ClientWorld.cpp:3105-3108`），進出能不能從外面觀測要實作時看；看不到就只測「片段進入時算出的偏移」這個純函式，並在報告寫明。
- 「每層只測自己的」：Engine 的播放、Seek、Skip 已由 `tests/common/world_timeline/` 測過，本批只測產品的接線與規則。
- 突變照 D184：新的 `pvp-shot-*`，加上 find 落在 `EndLeg`、`EndSoloLeg`、`PlaceCamera`、`StepInputOf`、`SendSound`、`TrackReadiness`、`ReadDeploy` 的既有突變（例：`pvp-safe-deploy-no-end-round`、`pvp-safe-solo-leg-end-ignored`）。
- **判定的變更**：J9 改寫了「操作的 System 不跑」的字面；U4 A 動兩案的輸入。兩件都交核准，照「改判定的檢證」寫。

---

## 6. 範圍與不碰、和 #437 的重疊、停止條件

### 6.1 範圍

第 3.2 節的檔。資料：過場檔一份、目錄一條、scene 的門加 `shot`。

### 6.2 不碰

Engine（全部）；`CountDepartures` 與「全員開門」的規則；`SettleRounds`、`WriteOutcome`、`LeaveByMenu`；Gateway 的協議；E2（換段）；撤離；`ui`／`world_ui` 的契約（Q9 C）；`timeline_model`（J13）；loader-deps 那一批的 Engine 部分。

### 6.3 和 #437 的重疊

- 同一個函式：`SendSound`（#437 加 `clipOffset`；本批要它回傳 `SoundHandle`）。照宣告第 9.1 節第 6 條，**等 #437 合併後才動工**，動工時從合併後的 `gyo2` 開。
- 其他段不重疊（第 1.5 節）。#432 改 `PvpWorld.cpp` 的其他段與 CMake，同一批檔案、不同段；動工時再查它合併了沒有。

### 6.4 停止條件：碰到了沒有

| 條件 | 狀態 | 位置 |
|---|---|---|
| 要改 Engine 介面 | **沒有碰到** | 第 1.4 節 |
| 要改 S1 的「全員開門」計數 | **沒有碰到** | `Fixtures.cpp:158-184` 不動 |
| 要改 Match 的換段流程 | **讀法待主會話確認**：`EndLeg` 加等待在宣告第 8 節的範圍內；改的是 S1 的函式 | `PvpWorld.cpp:1340-1346` |
| 動 wire 協議 | **U2 推薦的 B 會動**（產品的 protocol hash） | `Replication.hpp:13-14`、`:1057` |
| 既有測試的判定要變 | **可能**：U4（S1 的 client 兩案的輸入）；J9（宣告判定的字面） | `ClientTests.cpp:6336`、`:6391` |
| `ClientWorld.cpp` 有進行中的寫者 | **碰到**：#437（draft） | 第 1.5 節 |
| 估時 | 宣告 8～12 h；本份粗估 12～18 h（未量）。多出來的是查到、宣告沒列的：U3 A 的自己的身體（2～4 h）、J10 的 HUD 與頭頂名字（1～2 h）、U2 B 的複製與 `Seek`（1～2 h）、J3 的內容讀取與 digest（1～2 h）。需求沒有變大到動底層機制，是第一個用例的畫面要的東西 | — |

---

## 7. 沒查到、沒驗的

1. **沒跑任何建置、測試、突變**；所有判斷都是讀程式。
2. 畫面換掉之後 asset store 會不會留著上一個 World 要過的資產（U1 A 的「提前載」能不能省時間）：沒查 `AssetStore` 的釋放規則。
3. `LegEnd` 加欄位之後，一致性指紋（consistency fingerprint）會不會比到它：沒查 Resource 的 `HashValue` 是否進指紋。S1 之後 Match 與 Client 的 `LegEnd` 本來就不同（Client 從不寫），推測不進，**未確認**。
4. 遊戲的覆蓋頁（暫停、離開）與 HUD 精靈是不是同一層（J10 的做法）：只看到兩者都用 `kHudCamera`（`ClientWorld.cpp:1904`、`:1944`），沒追 UI root 的層。
5. client 測試裡真實的每幀時間（U4 的「很可能超過上限」是推論）。
6. `TrackReadiness` 的群組裡加 timeline 之後，`dependenciesFinished` 對沒有宣告引用的 timeline 的行為：照 `AssetView.hpp:66-85` 的定義推，**未驗**。
7. 過場中別人看到的我的視角：J9 照 `stale` 的語意「視角照舊」，但 Frame 仍在送新的視角，Sim 的 `pending` 會被合併更新（`ClientWorld.cpp:2537-2551`）；其他人的替身會轉頭。要不要連視角一起凍住，實作時看（不影響判定）。
8. 本機沒有源碼的：Unity Timeline、Unreal Sequencer、CoD、Source 的 `ShouldDrawLocalPlayer`（U3）；lightyear 本份沒有查。
9. #432 的 `PvpWorld.cpp` 改動只看了 hunk 的位置，沒讀內容。
