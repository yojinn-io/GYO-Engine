# 小宣告（草稿）：安全屋出發的過場——產品批 `product-deploy-shot`（`v8-arch-gyo2-cutscene`）

**這是草稿**：作者 Opus 5.5／high 子 Agent（偵察），2026-12-05。**整份還沒有核准**；宣告段沒有跑任何建置或測試，只讀了程式與 git。
**修訂 1**（2026-12-05）：使用者定 U1 A、U2 B'、U3 A、U4 A（side chat「btw: 有什麼需要我決定的嗎?一個個來」轉來；HANDOFF `v8-arch-gyo2-cutscene-product-u1-u4`，`6f4fac1db`）。主會話判第 0 節 (c)（不算停止條件）與 (e)（上段）。整份的動工前核准仍未給；動工仍等 #437。修訂 0：初稿（`eeeecaf3d`）。
讀的是 `gyo2` `17629318f`（#440、#441 合併之後）；#437 讀的是 `origin/claude/gyo2-punch-pickup-sync` `3f704e079`。
範圍、判定、停止條件以已核准的[過場宣告](cutscene-declaration.zh-Hant.md)第 6.9、9、9.1、10 節為準，本份不推翻；素材與跳過以[合併核准頁](cutscene-merge-approval.zh-Hant.md)第 7 節第 7 件為準。本份只補「產品批動工前要定的事」。

---

## 0. 結論先講

1. **現在不能動工**，剩下兩件：
   - (a) PR #437（draft，`ClientWorld.cpp` 的 `SendSound`／`PlaySounds`）還沒合併；宣告第 9.1 節第 6 條要等它。過場的音效正好要改同一個函式（第 6.3 節）。
   - (b) 整份的動工前核准（使用者本人在主會話說）。第 4.2 節的四題**都已定**（U1 A、U2 B'、U3 A、U4 A）；U4 的「改判定的檢證」（第 5.1 節）主會話已確認；第 4.2 節 U5 是 B' 帶出來的新題，要使用者定。
   - (c) **已判（主會話，2026-12-05）：不算停止條件，照草稿的讀法。** 依據：已核准的過場宣告第 8 節明寫產品批「只在門的後續之前加『等過場的長度』（第 6.9 節）」；第 9.1 節第 6 條擋的是「改全員開門的計數或換段流程」。U2 B' 要改的是 Match 寫出發狀態的方式（合作模式全員按門後，用同一個 tick 寫給所有人），使用者在 U2 已經定了。照同一個判斷，`CountDepartures` 多寫每個玩家的出發 tick **不算**改計數：計數與成立的條件那幾行不動（改的行列在第 6.4 節）。**本批的停止條件：實作時全員開門的計數本身不要動；發現非動不可就停下交主會話。**
   - (d) 估時：照查到的範圍與 B'，粗估 13～20 h（未量），超過宣告的 8～12 h；理由在第 6.4 節。
   - (e) **段別：已判上段（主會話，2026-12-05）。** 根據：U2 B' 動 wire（複製的玩家狀態），J3 動資料形式（scene 的 `deploy` 加 `shot`、進 digest）；照 `agents/navigator.md`〈上段と下段〉的「プロトコル、データ形式」。宣告第 9 節把本批列為下段，本批照上段處理；模型與檔位維持 Opus／high，審查者、驗證者不用小模型（第 6.5 節）。
2. **Engine 不用改**：產品要用的介面都在（`TimelinePlayer::Seek`／`Skip`、`RegisterTrackReader`、`AssetView::Ready`、`PlayRequest::clipOffset`、帶值 run condition；第 1.6 節）。沒有碰到「要改 Engine 介面」的停止條件。
3. **S1 的計數規則不改**：要算誰、成立的條件（`needed > 0 && ready == needed`）不動。合作模式（就是 S1 的規則）裡，有人按了門只算準備好、不進過場、人照常能動；最後一人按下的那一步，Match 給每個玩家寫同一個出發 tick（U2 B'）。
4. 門是 scene 的盒子（沒有 model），Frame World 的盒子實體只在第一次看到時放一次 `Transform`、之後不寫，所以門打開用內建的 `transform.translation` 曲線軌（J1）。

---

## 1. 依據與現況（`gyo2` `17629318f`）

### 1.1 S1 的門與「全員開門」

- **門是什麼**：scene 種類 `deploy` 的物件，資料 `{at, yaw, size, color, reach?}`（`games/object_fps_pvp/src/world/Fixtures.cpp:144-156`）。權威端與 Client 的 Sim World 都放成一個實體：`DeployGate{shape}`、`Interactable`、碰撞體、`FixturePose` 給的 `Transform`、`DeployState{}`（`Fixtures.cpp:94-110`、`:150-153`；型別 `games/object_fps_pvp/include/object_fps_pvp/world/Fixtures.hpp:57-70`）。
- **出貨的門**：`assets/object_fps_pvp/scenes/safehouse_team.json:7`，id 501，`at [16.8, 0, 7.0]`、`yaw 0`、`size [0.2, 2.2, 1.4]`——東牆邊一塊薄板。arena `assets/object_fps_pvp/maps/safehouse_team.json`；場地 `stages/safehouse.json`（`harm_none`、`entry_empty`）；遠征 `expeditions/safehouse_team.json`（一段、`after_last: leave`）。
- **沒有 model、沒有會動的 `Transform`**：Frame 的門＝`ApplyFixtures` 第一次看到時插 `Transform{at, yaw}`、`GlobalTransform`、`Mesh3d`（`BoxModel`，樞軸在底面中心）、`ShownFixture`；之後只更新 `deploy` 的人數（`games/object_fps_pvp/src/client/FixtureView.cpp:91-108`）。Frame 的門實體 id＝scene 物件的 id（`SceneEntity(501)`）。
- **計數在哪裡算**：`CountDepartures`（`Fixtures.cpp:158-184`），`FixedUpdate/PostUpdate`、`JudgeInteractions` 之後；有 net 時只在 server（`Fixtures.cpp:217-218`；`FixedSystem` 的最後一個參數＝`OnServer()`，`games/object_fps_pvp/src/world/GameSystems.cpp:12-21`）。**多人在 Match、單人在 Local（Solo）World 算，Client 的 Sim World 不算。**
- **計數的規則**：要算的人＝帶 `Owner`＋`PlayerBody` 的玩家、去掉 `SeatedPlayers::vacant`（`Fixtures.cpp:172-176`）；按過 E 的 user 記在 Resource `Departures::users`，只增不減（`:165-169`；型別 `Fixtures.hpp:72-76`）；`needed > 0 && ready == needed` → `LegEnd::ended = true`，一次（`:182`）。
- **成立之後（多人，第一期，現況）**：

```text
Match  FixedUpdate/PostUpdate  CountDepartures         LegEnd.ended = true                      Fixtures.cpp:182
Match  Main/Update             EndLeg（OnServer，在 SettleRounds 之前）  LegEnd.ended 起每一步對還在的玩家送 EndRound
                                                                                                 PvpWorld.cpp:1340-1346、:2112-2114
                               SettleRounds             CarriedOut 給它的連線；玩家與物品消失；
                                                        保留座位中的直接離開（DepartVacant）         PvpWorld.cpp:1355-1386、:954
       （net ServerMessage CarriedOut）                                                          CarriedWire.cpp:133
Client Sim  Main/Update         NoteCarriedReplies       ClientView::outcome                       ClientWorld.cpp:1748
Client Frame Main/Update        WriteOutcome             不收的場地：LeaveGame → 大廳               ClientWorld.cpp:2339-2346
```

- **成立之後（單人，現況）**：Solo 的 `CountDepartures` → `LegEnd.ended` → `SnapshotOf` 的 `ClientView::legEnded`（`ClientWorld.cpp:2633-2634`）→ Frame 的 `EndSoloLeg`（`:2171-2175`、`:3047`）→ `EndSoloGame` → SoloRoom。Solo 沒有 `EndLeg`（`EndLeg` 在 `if (networked)` 裡，`PvpWorld.cpp:2058`、`:2112`）。
- `LegEnd` 是每個 World 都登記的普通 Resource（`PvpWorld.cpp:2045`、`:2179`；`PvpWorld.hpp:369-372`），不是 authority 的決策資料、不複製。讀它的：`EndLeg`（`PvpWorld.cpp:1341`）、`SnapshotOf`（`ClientWorld.cpp:2634`）、S1 的 world 測試（`tests/object_fps_pvp/world/SafehouseTests.cpp:412`、`:418`、`:435`、`:447`、`:463`、`:473`、`:477`）。
- **既有的「等 N 秒」**：沒有通用機制；各 System 存 tick、用 `sim::TicksFor` 換秒數後比 `WT::Tick`，例 `ExpireVacantSeats`（`PvpWorld.cpp:1247-1255`）。
- **S1 守「成立 → 後續」的既有測試**：world：`SafehouseTests.cpp:403-422`（`[pvp-safe-deploy-ends]` 在 `Deploy(1, 4)` 之後就斷言兩人已結算）、`:424-465`、`:467-478`，都用測試自己的 scene（`GateContent()`）。client：`tests/object_fps_pvp/client/ClientTests.cpp:6336-6389`（多人）、`:6391-`（單人），用**出貨的**安全屋，`FramesUntil(..., 400)`、每幀睡 2 ms 跑真實時間（`:1441-1448`）。

### 1.2 每個玩家的狀態、斷線的人（B' 要接的地方）

- **玩家實體上、複製給 Client 的 component**：`PlayerBody`、`PlayerCombat`、`ShotRecord`、`HitRecord`、`Owner`、`ActiveItem`、`WeaponTiming`、`PickupRecord` 等（`PvpWorld.cpp:2058-2076`）；authority 的登記在 `:2007-2027`。玩家生成時一起放（`PvpWorld.cpp:1138` Match、`:1487` Local）。
- **同組「帶 tick 的紀錄」的寫法**：`PickupRecord{tick}`（0＝從沒有過），只由權威端寫、`NoRollback`、codec 版本 1（`games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:116-122`；`PvpWorld.cpp:263-266`、`:2027`、`:2076`）；`ShotRecord{tick, …}`、`HitRecord{tick, …}` 同形（`Components.hpp:93-114`）。名字都是「名詞＋`Record`」。
- **scene 種類自己的 component 由種類登記**：`DeployState` 在 `DeployKind` 的 build 裡用 `AuthorityEntry` 與 `Replicate` 登記（`Fixtures.cpp:208-226`）；種類排在核心之後登記，核心的 authority 編號與 wire id 不動（`games/object_fps_pvp/include/object_fps_pvp/world/SceneKinds.hpp:3-11`）。生成後才插、會複製的 component 有先例：撿取時插 `ItemIn`、拿掉 `OnGround`（`games/object_fps_pvp/src/world/GroundItems.cpp:128`）。
- **保留座位中的人**：有玩家實體——「a player nobody controls」，`SeatedPlayers::vacant` 依 user 記 `VacantSeat{player, 從哪個 tick}`（`games/object_fps_pvp/include/object_fps_pvp/world/PvpWorld.hpp:249-269`；`PvpWorld.cpp:1172-1175` 附近寫入）；同一個 user 的新連線接手那個玩家（`PvpWorld.hpp:249-250`）。`CountDepartures` 的 query 會走到他們，只是不算進 `needed`（`Fixtures.cpp:172-173`）。
- **現在斷線的人在段結束時**：`EndLeg` 對還在的玩家（含保留座位中的）都送 `EndRound`（`PvpWorld.cpp:1340-1346`）；`SettleRounds` 找不到他的連線時 `DepartVacant`（`:1367-1370`、`:954`）：離開、座位交還、不送東西。所以**現在**段一結束，保留座位中的人就離開，沒有「等待中重連」的時間窗。
- **「模式」在程式裡**：房間選的是**隊伍規則**（team rule），出貨只有一個 `survival`（「生存」，`solo: true`，`assets/object_fps_pvp/team_rules/survival.json`、`team_rules.json`）；它帶的種類只有 `teammates{friendly_fire}`（`games/object_fps_pvp/include/object_fps_pvp/sim/TeammateRules.hpp:9-15`）。S1-J3 寫「合作的隊伍規則還沒有」。**出發口的規則不在任何規則種類裡**，寫死在 `CountDepartures`（全員一起）。也就是說，出貨的「生存」現在在安全屋走的是使用者說的「合作」規則（見 U5）。

### 1.3 一致性指紋、digest、protocol hash（上一版第 7 節第 3 點）

- **一致性指紋**：authority 登記的決策型別（依登記順序）加上啟動時看到的、寫決策資料的 System（扣掉 `OneEndOnly`）；是結構，不是值（`engine/modules/authority/include/engine/authority/Consistency.hpp:3-23`、`Registrations.hpp:94-104`）。net 在建 World 時算成文字、握手時比（`engine/modules/net/src/NetModule.cpp:314-316`）。
- **digest**：每個決策 component／resource 的值（扣掉 `digestExclude`），和型別的 authority 編號一起加總（`Consistency.hpp:7-12`）。
- **protocol hash**：複製的名字、順序、codec 版本（`engine/modules/net/include/engine/net/Replication.hpp:13-14`）。
- **所以**：`LegEnd`、`Departures` 是普通 Resource（`PvpWorld.cpp:2045`、`Fixtures.cpp:214`），不進指紋也不進 digest——上一版的未確認點，讀到的答案是不進。B' 的新 component 若照 `DeployState`／`PickupRecord` 用 `AuthorityEntry` 登記並複製：**指紋變（多一個型別與寫入者）、digest 收它的值、protocol hash 變**。Client 與 Match 同一個 build，握手照比；Client 的值來自複製，和 Match 相同。

### 1.4 Client 端（`ClientWorld.cpp`）

- **相機**：`kCamera`（3'000'010，order 0）、`kViewCamera`（3'000'018，order 1）、`kHudCamera`（3'000'011，2D，order 2）（`games/object_fps_pvp/src/client/ClientWorld.cpp:3112-3154`）。`PlaceCamera` 的 query `K::Query<K::Write<T::Transform>, K::With<C::Camera3d>>` 寫**所有** `Camera3d`（`:834-849`、`:2991`）。層在 `RevealUnderCover` 設（`:1896-1906`）；`PoseViewmodel` 每幀寫 `kViewCamera` 的層（`:1098`）；覆蓋頁的 UI root 也掛 `kHudCamera`（`:1941-1944`）。
- **自己的身體不畫**：`PoseCharacters`、`AddCharacters` 跳過自己（`:943`、`:1017`）。
- **操作**：Frame 的 `ReadControls`（`:627-700`）同時管指標與遊戲鍵；`Controls` 保留按住狀態，`Take()` 照給（`games/object_fps_pvp/include/object_fps_pvp/present/Controls.hpp:104-121`）；Frame 的 ExchangeOut 每幀交給 Sim（`ClientWorld.cpp:3191-3196`）。Sim／Solo 的 `StepInputOf` 有 `stale` 的中性路（`:700-730`；語意 `:226-241`）；Solo 用同一個（`WriteLocalInput`，`:756-763`）。
- **單人暫停**：`SetPaused`（`:3200-3201`）停 Solo 的 virtual time（`:2888-2891`）；Frame 自己的時間不停。
- **素材**：`RequestAssets`（`:592-621`）、`TrackReadiness` 用 `view->Ready(handles)`（`:1813-1845`，失敗不擋）。每個畫面換掉 Frame World（`games/object_fps_pvp/include/object_fps_pvp/client/Screens.hpp:1-15`）；大廳 `object_fps_pvp.ui.lobby`（`LobbyScreen.cpp:181`）、單人房 `object_fps_pvp.ui.room`（`SoloScreen.cpp:99`）由新畫面要求（`Screens.cpp:391-396`）。loader 登記在 Product 的 registry（`ClientWorld.cpp:3680-3703`）。
- **Sim → Frame**：`SnapshotOf`（`:2580-2640`）填 `ClientView`：`tick`、`stepNanoseconds`、`remoteTick`（`:2623`）、`ownPlayer`、自己的 `carried`（`:2635`）等（欄位 `games/object_fps_pvp/include/object_fps_pvp/client/ClientWorld.hpp:316-345`）。
- **timeline 的使用**：產品完全沒用。Frame 單元表（`ClientWorld.cpp:3767-3768`）、`main` 的 `gyo_product_units`（`games/object_fps_pvp/CMakeLists.txt:130-136`）、client 與 world 函式庫的連結（`:72-75`、`:105-108`）都沒有；`world_timeline`、`timeline_model` 是 `default=no`（`config/modules.csv:39-40`），`timeline` 是 `library_only`（`:10`）。
- **音效**：`ClientSound{submitter}`（`ClientWorld.cpp:404-416`、`:3105-3108`）；`SendSound` 丟掉 `SoundHandle`（`:445-450`）。

### 1.5 Match 端讀內容

- `LoadGameContent` 用檔案系統讀 arena 的 `scene`、`ParseScene`（`PvpWorld.cpp:1860-1878`）；scene 物件的讀者是純函式（`SceneKinds.hpp:35-52`）。`ParseTimeline(utf8Json)`（`engine/modules/timeline/include/engine/timeline/TimelineCodec.hpp:48`）是不連 World 的函式庫，依賴只有 asset、json。

### 1.6 Engine 這一側（只讀；確認接線點）

| 要的東西 | 在哪 | 夠不夠 |
|---|---|---|
| 播放器、`Seek(t, Silent/Report)`、`Skip()`、`playhead.paused`、`afterEnd` | `engine/modules/world_timeline/include/engine/world_timeline/TimelinePlayer.hpp:89-120`；`engine/modules/timeline/include/engine/timeline/Playhead.hpp:18-26` | 夠 |
| 綁定表、`TimelineFinished`、`TimelineSegment` | `TimelinePlayer.hpp:125-`、`:262-298` | 夠 |
| 產品登記音效種類 | `RegisterTrackReader<Body>`（`WorldTimelineModule.hpp:186-192`）；產品的 `world.build` 在所有單元的 Build 之後（`engine/orchestration/src/Product.cpp:381-396`） | 夠 |
| 推進的時機 | 預設 `Main/PostUpdate`，在 transform 傳遞與 camera 更新之前（`WorldTimelineModule.hpp:62-66`） | 夠 |
| 「到齊了沒」 | `AssetView::Ready`、`AssetReadiness::complete`（`engine/modules/world_asset/include/engine/world_asset/AssetView.hpp:66-85`、`:163-165`） | 夠 |
| 音效從中段播 | `PlayRequest::clipOffset`（`engine/modules/audio/include/engine/audio/Mixer.hpp:56-61`） | 夠 |
| timeline 的 loader | `TimelineLoader`，型別 `timeline`、格式 `json`（`TimelineLoader.hpp:33-40`） | 夠 |

沒有找到「產品做不到、非改 Engine 不可」的缺口。

### 1.7 PR #437 改了 `ClientWorld.cpp` 的哪幾段

`git diff origin/gyo2...origin/claude/gyo2-punch-pickup-sync -- games/object_fps_pvp/src/client/ClientWorld.cpp`（+11／−7，四段）：include `engine/audio/AudioFormat.hpp`；`SendSound` 加 `clipOffset`（`gyo2` 的 `:445-450`）；`PlaySounds` 的 `send` 加 `clipOffset`（`:1309-1320`）；`shotHeard` 用 `present::SyncFrames`（`:1347-1359`）。**和過場重疊**：過場的音效要用同一個 `SendSound` 帶 `clipOffset`，並要它回傳 `SoundHandle`。其餘過場要改的段 #437 沒碰。#432（draft）改 `PvpWorld.cpp` 的其他段（不含 `EndLeg`）、遊戲的 CMake、`asset_catalog.json`；#436、#442、#420、#434 沒碰這些檔（`gh pr view --json files` 只看檔名）。

---

## 2. 前提表

| 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|
| 過場只插在「全員開門」與後續之間，不定義後續 | 宣告第 3.1 節、第 6.9 節（Q6 A；主會話判） | J5、J6：不改 `SettleRounds`／`WriteOutcome` |
| 多人的後續時間由 Match 決定；本機跳過只提早看到最後一格 | 宣告第 6.9 節 | J5 |
| Match 照 timeline 的長度延後後續；長度從同一份 `gyo.timeline` 讀 | 宣告第 6.9 節、第 8 節 | J3、J4 |
| 使用者 2026-12-05：「正常是要每個玩家都自己做決定，但是模式不同，這個選項也不同（生存模式各顧各的，合作模式，需要一起決定）」「這樣，合作模式，有人去開安全門的時候，先不進過場，等每個玩家都點門了，一起進。」 | 使用者（U2 B'；HANDOFF `v8-arch-gyo2-cutscene-product-u1-u4`） | J18（放法）、J19（斷線）、J4（逐人等待）、J5／J6（Client 一種寫法）；U5 |
| 「大家同時看」＝遊戲自己帶開始的 tick＋`Seek` | 宣告第 6.6 節（Q3 A） | U2 B' |
| 過場素材隨所在場景載入；Skip 等下一個場景的 `Ready` | 使用者 2026-12-04（合併核准頁第 7 件） | J2、J7（U1 A） |
| loader-deps 合併前產品自己列 | 使用者 2026-12-04（7b A） | J2 |
| Engine 只回答「到齊了沒」，播放器不擋 `Skip()` | 使用者 2026-12-04（7a B） | J7 |
| 相機接管＝另一台相機＋`camera.active` 軌；不混合 | 宣告第 6.1 節、第 7.1 節第 3 條 | J8、J20（U3 A） |
| 第一版用切＋黑邊 | 宣告 Q9 C | J15 |
| 音效用起始偏移續播 | 宣告 Q8 A | J12 |
| 產品批不改 Engine 介面 | 宣告第 9 節 | 第 1.6 節 |
| `EndLeg` 加等待不算停止條件；計數本身不動，非動不可就停 | 主會話 2026-12-05（第 0 節 (c)） | J4、J18；第 6.4 節 |
| 本批算上段 | 主會話 2026-12-05（第 0 節 (e)） | 第 6.5 節 |

---

## 3. 設計：過場插在哪、各改什麼檔（B'）

### 3.1 插入點與新的呼叫鏈

權威端在「成立」那一步給每個玩家寫出發的 tick（`DepartureRecord`，J18）；Match 逐人等滿過場長度才送他的 `EndRound`；Client（多人與單人）只看**自己玩家身上**的出發 tick 決定播不播、從哪裡播。

```text
（多人，合作模式＝S1 的規則）
Match  FixedUpdate/PostUpdate  CountDepartures   計數與成立條件照舊（Fixtures.cpp:165-182）；
                                                 成立的那一步：每個玩家實體（含保留座位中的）插 DepartureRecord{這一步的 tick}；LegEnd.ended 照舊
       （複製 DepartureRecord → 每個 Client）
Match  Main/Update             EndLeg            玩家有 DepartureRecord：tick − record.tick ≥ TicksFor(過場長度) 才送他的 EndRound；
                                                 LegEnd.ended 而沒有 DepartureRecord（段結束後才入座）：照 S1 立刻送
                               SettleRounds      照舊（CarriedOut／DepartVacant）
Client Sim   ExchangeOut       SnapshotOf        自己玩家的 DepartureRecord → ClientView 的出發 tick
Client Frame Main/Update       （新）開始過場     第一次看到出發 tick：播；Seek((Match 現在的 tick − 出發 tick) × step)
                               WriteOutcome      照舊：CarriedOut → 大廳（Match 決定時間）

（單人）
Solo   FixedUpdate/PostUpdate  CountDepartures   同上（needed＝1：按下那一步就寫）；Solo 沒有 EndLeg
Client Frame Main/Update       （新）開始過場     同上（「現在的 tick」＝Solo World 的 tick）
                               EndSoloLeg        條件改成：自己有出發 tick，且（沒有過場，或過場已 Ended：播完或 Skip）
```

### 3.2 改的檔（大約的改動；不寫實作）

| 檔 | 改什麼 |
|---|---|
| `games/object_fps_pvp/include/object_fps_pvp/world/Fixtures.hpp`、`src/world/Fixtures.cpp` | `DepartureRecord{tick}`、它的 codec；`DeployKind` 的 build 登記（authority `NoRollback`、複製）；`CountDepartures` 在成立的分支多寫每個玩家的紀錄（J18）；`ReadDeploy` 收選填的 `shot`、digest 收 id 與長度（J3） |
| `games/object_fps_pvp/src/world/PvpWorld.cpp` | `EndLeg` 逐人等待（J4）；`LoadGameContent` 讀 shot 的長度（J3）。`LegEnd` 不改 |
| `games/object_fps_pvp/src/client/ClientWorld.cpp`、`ClientWorld.hpp` | `ClientView` 的出發 tick 取代 `legEnded`（J6）；過場相機與 `EyeCamera`、`PlaceCamera` 的 query（J8）；開始過場、綁定、`Seek`（J5）；`EndSoloLeg`（J6）；跳過鍵與提示（J7）；鎖輸入（J9）；HUD 與頭頂名字（J10）；單人暫停（J11）；音效種類（J12）；`RequestAssets`／`TrackReadiness`（J2）；單元表（J13）；`ConfigureClient` 登記 `TimelineLoader`；過場中畫自己（J20） |
| `games/object_fps_pvp/CMakeLists.txt` | client 連 `GYO::Timeline`、`GYO::WorldTimeline`；world 連 `GYO::Timeline`；`main` 的 `gyo_product_units` 加 `world_timeline` |
| `assets/object_fps_pvp/timelines/safehouse_team_deploy.json`（新）、`asset_catalog.json`、`scenes/safehouse_team.json` | 過場檔、目錄一條、門加 `shot` |
| `games/object_fps_pvp/docs/scene-format.zh-Hant.md`、遊戲流程宣告、`mutations.json`、dev_log | 文件與突變 |
| `tests/object_fps_pvp/world/SafehouseTests.cpp`、`tests/object_fps_pvp/client/ClientTests.cpp` | 新案例（第 5 節）；既有兩案的輸入（U4 A，第 5.1 節） |

---

## 4. 動工前要定的

### 4.1 卡片照源碼與命名規範自己判的（隨動工前核准一併核准）

| # | 題目 | 判斷 | 依據 |
|---|---|---|---|
| J1 | 門打開用哪一種軌 | 內建 `transform.translation` 曲線軌，綁 Frame 的門實體（`SceneEntity(501)`）；薄板沿 +z 滑開 1.4 m | 門沒有 model、樞軸在底面中心；`ApplyFixtures` 之後不寫 `Transform`（`FixtureView.cpp:94-108`） |
| J2 | 過場檔放哪、何時載 | `assets/object_fps_pvp/timelines/safehouse_team_deploy.json`，id `object_fps_pvp.timeline.safehouse_team_deploy`，目錄型別 `timeline`。安全屋的遊戲畫面載入時一起等：`RequestAssets` 要 timeline，`TrackReadiness` 先放 timeline 的 Handle，`Loaded` 後再走片段、照種類（`sound` → `AU::Clip`）`Load` 放進同一群組。loader-deps 合併後拿掉 | 合併核准頁第 7 件 (二) 末段；id 照 `object_fps_pvp.<種類>.<名>`（`asset_catalog.json:51-112`） |
| J3 | 過場由誰指名、長度從哪來 | scene 的 `deploy` 物件加選填 `shot`（asset id）。兩端在 `LoadGameContent` 經目錄找到檔、`ParseTimeline` 取 `duration`；scene digest 收 id 與長度（不一致＝既有的 `MismatchKind::Scene`）。沒有 `shot`＝沒有過場、長度 0 | 宣告第 6.9 節；`TimelineCodec.hpp:48`；scene 讀者是純函式（`SceneKinds.hpp:35-52`），讀檔放 `LoadGameContent`（`PvpWorld.cpp:1860-1878`） |
| J4 | Match 延後後續（B'） | `EndLeg` 逐人：有 `DepartureRecord` 的玩家在 `tick − record.tick ≥ TicksFor(過場長度)` 之前不送他的 `EndRound`；`LegEnd.ended` 而沒有紀錄的（段結束後才入座）照 S1 立刻送。合作模式大家同一 tick，結果等於全隊一起等；以後的生存模式各自滿各自的，同一份程式。長度 0 時和現在同一步，S1 的 world 測試不受影響 | 照 `ExpireVacantSeats`（`PvpWorld.cpp:1247-1255`）；第 0 節 (c) |
| J5 | Client 的開始與對時（一種寫法） | Frame 第一次看到 `ClientView` 的出發 tick 就播，`Seek((現在 − 出發 tick) × step, Silent)`；「現在」＝多人用 `remoteTick`（Match 現在的估計）、單人用 Solo World 的 `tick`（兩者都是權威端的 tick）。已過長度就直接 `Skip()`。開始之後鎖住（玩家結算消失、出發 tick 不見了也不停）。多人的離開仍由 `CarriedOut` 決定，`WriteOutcome` 不改；本機跳過＝停在最後一格等 `CarriedOut` | U2 B'；`ClientView`（`ClientWorld.hpp:316-345`） |
| J6 | 單人的後續 | `EndSoloLeg` 改讀自己的出發 tick：有出發 tick，且沒有過場或過場已 `Ended`（播完或跳過）才去單人房。`ClientView::legEnded` 拿掉（被出發 tick 取代；只有 `EndSoloLeg` 讀它）。突變 `pvp-safe-solo-leg-end-ignored` 的 `find` 跟著改，守的性質不變 | 「Client 只有一種寫法」（U2 B'）；`ClientWorld.cpp:2171-2175`、`:2634` |
| J7 | 跳過鍵、何時接受（U1 A 帶來的） | 鍵＝Space。過場開始時 `Load` 要回去的畫面的 UI 文件（多人 `object_fps_pvp.ui.lobby`、單人 `object_fps_pvp.ui.room`），`Ready({它}).complete` 之前不顯示提示、不接受；之後在 HUD 的提示列顯示「[Space] スキップ」。播放器不擋 `Skip()` | U1 A；合併核准頁第 7 件 (一)；`kPromptText`（`ClientWorld.cpp:147`） |
| J8 | 過場相機 | 新的 Frame 實體 `kShotCamera`（固定 id，接在 3'000'022 之後），`Camera{active=false}`、`Camera3d`、透視 `Projection`、`ComputedCamera`、`CameraView`、`CameraTarget`、層 1、天空色清除。標記元件 `EyeCamera` 放在 `kCamera` 與 `kViewCamera`，`PlaceCamera` 的 query 改成 `With<EyeCamera>`。綁定名 `shot_camera`、`eye_camera`、`view_camera`、`gate`；t=0 用 `camera.active` 切過去。`afterEnd = Release`，段結束畫面就換掉，不還 | 宣告第 6.1 節；`ClientWorld.cpp:3112-3154`、`:834-849` |
| J9 | 鎖輸入 | Frame 有一個 Resource 記「過場在播」，經 exchange 交給 Sim／Solo（同 `SetPaused` 的路）；`StepInputOf` 走 `stale` 的同一條路：不動、不按、不跳，視角與蹲照舊。`ReadControls` 照跑 | **和宣告第 6.2 節「掛 run condition」的字面不同**：`ReadControls` 同時管指標與遊戲鍵（`ClientWorld.cpp:627-700`），擋掉它會留著按住狀態（`Controls.hpp:104-121`）；Solo 擋掉 `WriteLocalInput` 會沿用上一步的 `PlayerInput`。`stale` 是已定語意的中性輸入（`ClientWorld.cpp:226-241`、`:700-730`）。判定改寫成「過場中玩家不動、不按」 |
| J10 | HUD、頭頂名字 | 過場中不顯示準星、HP、彈數、提示（跳過提示除外）與頭頂名字；暫停與離開頁照常 | 頭頂名字照 `kCamera` 的投影放（`ClientWorld.cpp:3017-3018`）。做法實作時看 overlay 與 HUD 精靈是不是同一層（第 7 節） |
| J11 | 單人暫停時 | 過場跟著暫停頁停（`playhead.paused`）；多人不停 | Solo 在暫停頁停（`ClientWorld.cpp:2888-2891`），Frame 不停 |
| J12 | 音效（Q8 A） | 種類 `sound`，`RegisterTrackReader<Timeline::Segments>(setup, "sound")`；片段 `asset`＝音效 id（第一版 `object_fps_pvp.audio.door_open`）；進入時 `Play`（`clipOffset`＝`clipTime × AU::kSampleRate`），離開時 `Stop`；#437 合併後讓 `SendSound` 回傳 `SoundHandle`。置中，不定位 | 宣告第 6.3 節；`Mixer.hpp:56-61`；`ClientWorld.cpp:445-450` |
| J13 | 單元與連結 | Frame 單元表與 `main` 的 `gyo_product_units` 加 `world_timeline`；`ConfigureClient` 登記 `TimelineLoader`。`timeline_model` 不加（第一版手寫 key；要 Blender 鏡頭時再加，`FbxLoader` 已登記，`ClientWorld.cpp:3699`） | 宣告 Q4 B 允許兩種 |
| J14 | 鏡頭起點 | 固定的鏡頭（從門附近拉遠），不從各自的眼睛開始 | 眼睛位置每個 Client 不同；從眼睛接過來是相機混合，宣告第 6.1 節不做 |
| J15 | 黑邊 | `camera.letterbox` 曲線寫過場相機 | 宣告 Q9 C |
| J16 | 過場檔載入失敗 | 不播，照 J5／J6 接後續（多人 Match 仍等長度） | AGENTS §1-9；`TrackReadiness` 失敗不擋（`ClientWorld.cpp:1839`） |
| J17 | 座標 | 安全屋地圖的絕對座標 | 過場屬於這個場景；Q4 的 Blender 鏡頭也以地圖為參考 |
| J18 | 出發 tick 放哪、怎麼複製（B'） | 新 component `DepartureRecord{tick}`：「這個玩家的這一段從哪一步結束（過場從那裡播）」。名字照同組「名詞＋`Record`、帶 `tick`」（`PickupRecord`、`ShotRecord`、`HitRecord`，`Components.hpp:93-122`）。**沒出發＝沒有這個 component**（不照 `PickupRecord` 在生成時放 0）：型別屬於 `deploy` 種類，由 `DeployKind` 的 build 登記（`AuthorityEntry` 的 `NoRollback`，同 `PickupRecord` `PvpWorld.cpp:2027`；有 net 時 `Replicate`，codec 版本 1，同 `DeployState` `Fixtures.cpp:215-216`），核心的生成（`PvpWorld.cpp:1138`、`:1487`）不必認得它；生成後才插的複製 component 有 `ItemIn` 的先例（`GroundItems.cpp:128`）。寫的人：`CountDepartures` 成立的那一步，對 query 走到的每個玩家實體插（要 `WT::Tick` 與插入的 commands）。Client：`SnapshotOf` 讀自己玩家（`ownPlayer`）的紀錄放進 `ClientView`（同 `carried`，`ClientWorld.cpp:2635`） | U2 B'；第 1.2、1.3 節 |
| J19 | 斷線的人（B'） | 「每個玩家」**包含**保留座位中的人（他們有玩家實體，`PvpWorld.hpp:254-257`；計數照舊不算他們，`Fixtures.cpp:172-173`）。等待期間重連：新連線接手同一個玩家，Client 看到自己身上的出發 tick，從那裡 `Seek`（已過長度就停在最後一格）。長度滿了還沒回來：`EndLeg` 送 `EndRound`，`SettleRounds` 照 S1 `DepartVacant`（`PvpWorld.cpp:1367-1370`）。期間 `ExpireVacantSeats` 先到期的，照舊先離開。段結束後才入座的新玩家：沒有紀錄，照 S1 立刻結算，Client 不播 | 現況：S1 段一結束就 `DepartVacant`，沒有重連的時間窗（第 1.2 節）；B' 之下多了這個窗，行為由上面的規則決定，計數規則不變 |
| J20 | 過場中畫自己（U3 A 帶來的） | 過場在播時，`PoseCharacters`、`AddCharacters` 不跳過自己（`ClientWorld.cpp:943`、`:1017`），用第三人稱的角色；第一人稱武器跟著 `kViewCamera` 關掉（J8 的 `camera.active`） | U3 A |

### 4.2 要使用者決定的

#### U1 第一期的「下一個場景」與跳過的群組——**已定 A**

- 原話：「U1 選 A，下一題」（HANDOFF `v8-arch-gyo2-cutscene-product-u1-u4`）。
- 定下的：「下一個場景」＝要回去的畫面的 UI 文件（大廳 `object_fps_pvp.ui.lobby`、單人房 `object_fps_pvp.ui.room`）；載完之前不顯示跳過的提示、也不接受跳過。做法見 J7。
- 比過、沒選的：B 群組空、一開始就能跳（這條路到 E2 前沒被驗過）；C 第一期不給跳過（和第一個用例要驗跳過不合）。
- 別家：Bevy `is_loaded_with_dependencies`（`~/Code/GitHome/bevy/crates/bevy_asset/src/server/mod.rs:1161-1163`）；Godot `ResourceLoader::load_threaded_get_status`（`~/Code/GitHome/godot/core/io/resource_loader.cpp:887`）；都沒有規定跳過何時可用。CoD 沒有源碼。

#### U2 多人的開始時刻怎麼到 Client——**已定 B'（使用者改了形狀；動產品的 wire）**

- 原話（依序）：「正常是要每個玩家都自己做決定，但是模式不同，這個選項也不同（生存模式各顧各的，合作模式，需要一起決定）」「這樣，合作模式，有人去開安全門的時候，先不進過場，等每個玩家都點門了，一起進。」
- 定下的（B'）：
  - **資料形狀**：不用全域 `LegEnd`＋tick；**每個玩家身上一個出發狀態，帶出發的 tick，複製給 Client**。是狀態，重連的人拿得到。放法見 J18。
  - **規則**：怎麼判定、何時寫入，是 Match 依模式定的規則。合作模式（這一批做，就是 S1 的規則）：有人按門只算準備好，不進過場，人照常能動，畫面顯示已就緒人數（現有的 `DeployState`）；最後一個人按下時，Match **在同一個 tick** 給每個玩家寫入。生存模式（以後）：誰按下就只給誰寫入；資料形狀接得上，這一批不做、也不設計模式的開關。
  - **Client 只有一種寫法**：看到自己身上有出發 tick，就從那裡播、`Seek` 到現在（J5、J6，多人與單人同一種）。
- 比過、沒選的：A 在 Client 從 `DeployState` 推（會在 Client 重寫各模式的規則）；原本的 B 全域 `LegEnd`＋tick（只表達得了全隊一起結束）；C 事件（`ServerMessage`，重連的人收不到）。
- 別家：Unity Netcode——RPC 適合遊戲流程的事件但不持久，要持久的狀態放 ghost 元件（`~/Code/GitHome/com.unity.netcode/Documentation~/rpcs.md:11-30`），ghost 欄位可以是 `NetworkTick`（`Tests/Runtime/Utils/GhostIdAndTickCheckerAuthoring.cs:10`）；bevy_replicon 保證事件不比它需要的複製先到（`~/Code/GitHome/bevy_replicon/src/lib.rs:464-466`）。
- **wire**：多一個複製的 component（protocol hash、一致性指紋都變，第 1.3 節）；只改產品。

#### U3 過場中自己的身體——**已定 A**

- 原話：「U3 選 A，下一題」。
- 定下的：過場中把自己也畫成第三人稱的角色，第一人稱的武器關掉。做法見 J20。
- 比過、沒選的：B 不畫自己、鏡頭避開（玩家按 E 時必然站在門前，守不住）；C 全部角色不畫（失去「全員出發」的畫面）。
- 別家：本機無源碼可對（Source 的 `ShouldDrawLocalPlayer` 不在 `~/Code/GitHome/source-sdk-2013-files` 的 6 個檔裡；Unity Timeline、Unreal Sequencer、CoD 本機沒有）。

#### U4 S1 的兩案 client 測試——**已定 A**

- 原話：「U4 選 A，下一題」。
- 定下的：只改兩個測試的輸入，判定不變：單人在過場中按跳過，多人把等待上限加長。照「改判定的檢證」寫（第 5.1 節），交主會話確認。
- 比過、沒選的：B 出貨的安全屋先不掛過場（第一個用例在出貨內容裡不存在，和 Q6 A 不合）。

#### U5 出貨的「生存」在安全屋走哪一種出發規則（B' 帶出來的新題）

- 讀到的：出貨只有一個隊伍規則 `survival`（「生存」，`assets/object_fps_pvp/team_rules/survival.json`），單人也玩它；出發口的規則寫死在 `CountDepartures`、是「全員一起」（第 1.2 節）。照 U2 的原話，「生存模式各顧各的，合作模式需要一起決定」——**現在的出貨內容，房間選「生存」，在安全屋走的卻是合作的規則**。
- 為什麼要使用者定：要讓「生存」各顧各的，就得改 S1 的出發計數（成立條件與寫入對象），屬第 9.1 節第 6 條與第 0 節 (c) 的停止條件；而且玩家看得到（一個人按門就自己先走，還是等全隊）。
- **A**：這一批照 S1 不分模式（所有隊伍規則都是全員一起），生存的「各顧各的」另開一批（帶模式的規則種類與開關）。出貨行為不變。
- **B**：這一批就在 `survival` 加「各顧各的」：要新的規則種類、改 `CountDepartures`——碰到停止條件，要另開宣告。
- **C**：這一批新增一個合作的隊伍規則（只有資料：例 `coop`），安全屋的出發規則仍不分模式；名字上讓「全員一起」屬於合作，生存的行為照舊等以後。
- 別家：本機無源碼可對。憑記憶（未確認）：L4D（合作）的安全室等在場的倖存者都進門；撤離類射擊（各顧各的）是個人撤離。
- **推薦 A**：B' 的資料形狀已經接得上「各顧各的」（逐人的出發 tick、逐人的等待，J4、J18），差的只有規則；規則和模式開關照使用者原話屬於另一件事，這一批不設計開關（調度的指示），也不碰計數。C 只多一個名字、沒有行為，容易讓人以為合作已經做了。

---

## 5. 判定、測試、突變（對照宣告第 10 節 `product-deploy-shot` 列）

標籤 `[pvp-shot-…]`；突變 id `pvp-shot-…`。`cpu` 測試。

| 判定 | 本份的寫法 | 測試位置 | 突變（候選） |
|---|---|---|---|
| 全員開門後先播、播完才接後續，後續和 S1 的相同 | 多人：scene 帶 `shot` 時，成立後滿長度之前玩家都還在、沒有 `CarriedOut`；滿長度那一步起照 S1 結算。沒有 `shot` 時和 S1 同一步（S1 的 world 測試不改）。S1 的 client 兩案見第 5.1 節 | `tests/object_fps_pvp/world/SafehouseTests.cpp`（新案用測試自己的 scene＋一份測試的 timeline） | `pvp-shot-endleg-no-wait`；`pvp-shot-wait-from-now`（從每一步重算） |
| （新）合作模式：有人按了但還沒全員 → 不進過場、人照常能動 | 兩人只有一人按：沒有任何玩家有 `DepartureRecord`；那個人照常能移動（輸入照樣生效）；Client 不播 | 同上；`ClientTests.cpp` | `pvp-shot-record-on-press`（按下就寫紀錄） |
| （新）出發 tick 寫給每個玩家、同一個 tick | 最後一人按下的那一步，每個玩家（含保留座位中的）都有 `DepartureRecord`，tick 都等於那一步；Client 收到自己的 | `SafehouseTests.cpp` | `pvp-shot-record-not-vacant`（跳過保留座位中的）；`pvp-shot-record-not-sent`（不複製） |
| 多人時後續延後的長度＝timeline 的長度 | 等的 tick 數＝`TicksFor(duration)`；改 `duration` 等的跟著變；`shot` 與長度進 scene digest | 同上；`world: scene:` 的讀檔與 digest 案 | `pvp-shot-duration-fixed`；`pvp-shot-not-in-digest` |
| 過場中操作的 System 不跑 | **改寫（J9）**：過場中玩家不動、不按；單人跳過後恢復 | `ClientTests.cpp` | `pvp-shot-input-not-locked` |
| 單人跳過後到同一個後續 | U1 的群組 `complete` 之前按跳過不接受；之後按跳過 → 單人房，和不跳過的同一個 `ScreenChange` | 同上 | `pvp-shot-skip-before-ready`；`pvp-shot-solo-no-wait` |
| `PlaceCamera` 不寫過場相機 | 過場中過場相機的 `Transform`＝timeline 的值，眼睛相機照 `PlaceCamera`；`camera.active` 切過去 | 同上 | `pvp-shot-place-all-cameras` |
| （改）多人的對時 | Client 開始時的播放頭＝Match 從**自己的**出發 tick 起已經過的時間（容許一步的誤差） | 同上 | `pvp-shot-no-seek` |
| （新）重連者 | 等待期間重連的人：看到自己的出發 tick，從那裡播（已過長度就在最後一格），長度滿時照 S1 結算；沒回來的照 S1 `DepartVacant` | `SafehouseTests.cpp`（Match 端）；Client 端若 harness 做不到重連後的畫面，只測 Match 端並寫明 | `pvp-shot-vacant-ended-at-once`（保留座位中的不等就結算） |
| （新）過場中畫自己 | 過場在播時自己的角色被畫出、第一人稱武器的相機不 active | `ClientTests.cpp` | `pvp-shot-own-body-hidden` |
| （新）過場素材隨場景載入 | 安全屋的讀取畫面等到 timeline 與片段的素材（兩步）才結束 | 同上 | `pvp-shot-segments-not-waited` |

- 音效（J12）：測試裡沒有混音裝置時 `ClientSound::submitter` 是空的（`ClientWorld.cpp:3105-3108`）；看不到進出時只測「片段進入時算出的偏移」並在報告寫明。
- 每層只測自己的：Engine 的播放、Seek、Skip 已由 `tests/common/world_timeline/` 測過。
- 突變照 D184：新的 `pvp-shot-*`，加上 find 落在 `CountDepartures`、`EndLeg`、`EndSoloLeg`、`SnapshotOf`、`PlaceCamera`、`StepInputOf`、`SendSound`、`TrackReadiness`、`ReadDeploy`、`PoseCharacters`、`AddCharacters` 的既有突變（例：`pvp-safe-deploy-one-enough`、`pvp-safe-deploy-no-end-round`、`pvp-safe-solo-leg-end-ignored`——最後這條的 `find` 是 `!sim->legEnded` 那一行，J6 改了要跟著更新）。

### 5.1 改判定的檢證（U4 A；主會話已確認，2026-12-05）

主會話確認五點可以：守的性質（全員按門後回對的地方、存檔不變）沒有變；放鬆的只有多人案「多久之內」的等待上限與單人案多一次跳過鍵；「不能晚離開」與「不跳過時單人也會到單人房」各由第 4 點寫的新判定守。實作後，兩案改前改後的 diff 與新判定的突變結果放進第 5 點的證據位置，主會話在合併前看。

兩案：`ClientTests.cpp:6336`「client: safehouse: two players set off at the gate…」、`:6391`「client: safehouse: a single player sets off at the gate…」。

1. **守的性質**：全員在出發口按了之後，多人兩人都回大廳、單人回單人房（同一個遠征），存檔逐位元組不變；提示照人數；三種物件畫成盒子。
2. **放鬆的面**：多人案的等待上限（`FramesUntil(..., 400)`）加到「過場長度＋餘裕」——「多久之內」變寬，等的對象不變。單人案在過場中多一次跳過鍵（輸入多一步）。
3. **收緊的面**：單人案因此也驗了「群組到齊之後跳過真的提早接後續」（J6、J7）；多人案驗了「過場長度之內不離開」若另加斷言則更緊（新判定在第 5 節表，不放進這兩案）。
4. **放鬆的性質是否仍由別的判定守住**：「離開不能晚於應有的時間」由新的 world 判定守——等的 tick 數＝`TicksFor(duration)`（第 5 節第 4 列）與 `pvp-shot-wait-from-now`；「不跳過時單人也會到單人房」由新的單人案（不按跳過、播完後到單人房）守。
5. **依據與證據位置**：使用者 U4 A（HANDOFF `v8-arch-gyo2-cutscene-product-u1-u4`）；先例 S1 第 3.6 節與 HANDOFF `v8-arch-gyo2-safehouse-s1-shipped-asserts`；實作後的證據放主 checkout `build/evidence/v8-arch-gyo2-cutscene-product-deploy-shot/`（兩案改前改後的 diff、新判定的測試名與突變結果）。

---

## 6. 範圍與不碰、和 #437 的重疊、停止條件

### 6.1 範圍

第 3.2 節的檔。資料：過場檔一份、目錄一條、scene 的門加 `shot`。

### 6.2 不碰

Engine（全部）；全員開門的**計數與成立條件**（`Fixtures.cpp:165-182` 的判斷，見第 6.4 節）；`LegEnd` 的型別；`SettleRounds`、`WriteOutcome`、`LeaveByMenu`；Gateway 的協議；模式的開關與生存的出發規則（U5）；E2；撤離；`ui`／`world_ui` 的契約；`timeline_model`；loader-deps 那一批的 Engine 部分。

### 6.3 和 #437 的重疊

同一個函式 `SendSound`（#437 加 `clipOffset`；本批要它回傳 `SoundHandle`）。**等 #437 合併後才動工**，從合併後的 `gyo2` 開。#432 改 `PvpWorld.cpp` 的其他段與 CMake，動工時再查。

### 6.4 停止條件：碰到了沒有

| 條件 | 狀態 | 位置 |
|---|---|---|
| 要改 Engine 介面 | **沒有碰到** | 第 1.6 節 |
| 要改 S1 的「全員開門」計數 | **不算（主會話判，第 0 節 (c)）**。照實列改的行：`CountDepartures` 的參數（`Fixtures.cpp:162-164`，多 `WT::Tick` 與插 `DepartureRecord` 的 commands）、成立的分支（`:182`，在 `leg->ended = true` 的同一個條件裡多一段：對每個玩家插紀錄）。**不動**：要算誰（`:172-176`）、記誰按過（`:165-169`）、人數（`:177-181`）、成立條件 `needed > 0 && ready == needed`（`:182`）。判定規則沒有變。實作時計數本身非動不可 → 停，交主會話 | `Fixtures.cpp:158-184` |
| 要改 Match 的換段流程 | **不算（主會話判，第 0 節 (c)）**：`EndLeg` 逐人等待在宣告第 8 節的範圍內 | `PvpWorld.cpp:1340-1346` |
| 動 wire 協議 | **動（使用者 U2 B' 已定）**：多一個複製的 component `DepartureRecord`（protocol hash、一致性指紋都變）；只改產品 | `Replication.hpp:13-14`；`Fixtures.cpp:215-216` 的寫法 |
| 既有測試的判定要變 | U4 A：兩案只改輸入，第 5.1 節交主會話確認；J9 改寫宣告判定的字面；J6 改一條突變的 `find` | `ClientTests.cpp:6336`、`:6391` |
| `ClientWorld.cpp` 有進行中的寫者 | **碰到**：#437（draft） | 第 1.7 節 |
| 估時 | 宣告 8～12 h；本份粗估 13～20 h（未量）。多出來的：U3 A 自己的身體（2～4 h）、J10 HUD 與頭頂名字（1～2 h）、J3 內容讀取與 digest（1～2 h）、U2 B'（2～4 h：新 component 的登記與複製、`CountDepartures` 寫入、`EndLeg` 逐人、`ClientView` 取代 `legEnded`、單人改讀出發 tick、重連的案例）。B' 比原本的 B（1～2 h）約多 1～2 h | — |

### 6.5 段別與模型

| 段別 | 根據 | 實作者 | 審查者 | 驗證者 |
|---|---|---|---|---|
| 上段（主會話判，2026-12-05） | U2 B' 動 wire（複製的玩家狀態）；J3 動資料形式（scene 的 `deploy` 加 `shot`、進 digest）；`agents/navigator.md`〈上段と下段〉 | Opus／high | Opus／high | Opus／high |

純淨 Code Review 由主會話照 navigator 排（Fable／high）。小模型不用在審查與驗證。

---

## 7. 沒查到、沒驗的

1. **沒跑任何建置、測試、突變**；所有判斷都是讀程式。
2. 畫面換掉之後 asset store 會不會留著上一個 World 要過的資產（J7 的「過場開始時 `Load`」能不能省時間）：沒查 `AssetStore` 的釋放規則。不影響 U1 A 的正確性。
3. 一致性指紋、digest：第 1.3 節讀到的是定義；`DepartureRecord` 進去之後兩端的 digest 在等待期間是否相同（Client 收到複製之前的那幾步），沒驗。推測和既有的複製決策 component 相同處理。
4. 生成後才插、會複製的 component 在 Client 端的到達時機與 rollback 的互動：只有 `ItemIn` 的先例（`GroundItems.cpp:128`），沒追 net 的實作。
5. 遊戲的覆蓋頁與 HUD 精靈是不是同一層（J10）。
6. client 測試裡真實的每幀時間（U4 的放寬幅度要實作時量）。
7. `TrackReadiness` 加 timeline 之後 `dependenciesFinished` 的行為：照 `AssetView.hpp:66-85` 推，未驗。
8. 過場中別人看到的我的視角：J9 照 `stale`「視角照舊」，但 Frame 仍送新的視角，Sim 的 `pending` 會更新（`ClientWorld.cpp:2537-2551`）；其他人的替身可能轉頭。
9. 重連時 Client 那一側（ResumeMatch 畫面 → 新的遊戲畫面）看到自己出發 tick 的時機：只讀了 Match 端的接手規則（`PvpWorld.hpp:249-257`），沒追 Client 的重連流程。
10. 本機沒有源碼的：Unity Timeline、Unreal Sequencer、CoD、Source 的 `ShouldDrawLocalPlayer`、L4D（U5 的別家只憑記憶，未確認）。lightyear 沒查。
11. #432 的 `PvpWorld.cpp` 改動只看了 hunk 的位置。
