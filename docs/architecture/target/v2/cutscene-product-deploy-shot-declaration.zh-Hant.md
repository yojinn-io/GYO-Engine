# 小宣告：安全屋出發的過場——產品批 `product-deploy-shot`（`v8-arch-gyo2-cutscene`）

**動工前核准（2026-12-05）**：使用者在主會話說「#443 核准，U6～U8 都 A，改回 Opus」（主會話轉）。核准的是整份（含修訂 2）；U6 A、U7 A、U8 A；估時 18～28 h 一併認；第 5.2 節主會話確認。卡片會話改回 Opus 5.5／high。
作者：Opus 5.5／high 子 Agent（偵察），2026-12-05。宣告段沒有跑任何建置或測試，只讀了程式與 git。
**修訂 2**（2026-12-05）：使用者把 U5 定成 B（這一批就讓「生存」各顧各的；主會話轉來的原話在第 4.2 節 U5）。這份修訂就是第 0 節 (c) 與總宣告第 9.1 節第 6 條要求的「另寫的宣告」：S1 的出發計數改成依隊伍規則分流（第 4.1 節 J21～J24），由此新出三題待決（U6～U8）與一段新的改判定（第 5.2 節，未確認）。另照合併後的 `gyo2`（本機 `240d0d4eb`，含 #411 商人、#444、#437）重對了行號；UI 文件 id 沒變（第 1.4 節）；#437 已合併（`60007b475`），不再卡動工（第 1.7 節）。
**修訂 1**（2026-12-05）：使用者定 U1 A、U2 B'、U3 A、U4 A（side chat「btw: 有什麼需要我決定的嗎?一個個來」轉來；HANDOFF `v8-arch-gyo2-cutscene-product-u1-u4`，`6f4fac1db`）。主會話判第 0 節 (c)（不算停止條件）與 (e)（上段）。修訂 0：初稿（`eeeecaf3d`）。
讀的是本機 `240d0d4eb`（`gyo2` 合併進本分支，含 #437 的 `60007b475`）。`Fixtures.cpp`、`PvpWorld.cpp`、`PvpWorld.hpp`、`Components.hpp`、`Rules.*`、`SafehouseTests.cpp` 從 `17629318f` 起沒變；`ClientWorld.cpp`、`ClientWorld.hpp`、`FixtureView.cpp`、`Screens.cpp`、`GroundItems.cpp`、`ClientTests.cpp` 有變，行號已對到 `240d0d4eb`。
範圍、判定、停止條件以已核准的[過場宣告](cutscene-declaration.zh-Hant.md)第 6.9、9、9.1、10 節為準，本份不推翻；素材與跳過以[合併核准頁](cutscene-merge-approval.zh-Hant.md)第 7 節第 7 件為準。

---

## 0. 結論先講

1. **已核准動工**（2026-12-05）。各項的處理：
   - (a) PR #437 **已合併**（`60007b475`）；宣告第 9.1 節第 6 條等的寫者已經沒有了。`SendSound` 已帶 `clipOffset`（第 1.7 節）。
   - (b) 整份的動工前核准：**已核准**（使用者，2026-12-05）。已定：U1 A、U2 B'、U3 A、U4 A、U5 B、U6 A、U7 A、U8 A。第 5.1 節、第 5.2 節主會話都已確認。
   - (c) 主會話已判（2026-12-05）：`EndLeg` 加等待不算停止條件（已核准的過場宣告第 8 節：產品批「只在門的後續之前加『等過場的長度』」）。U5 B 經使用者決定後，「改出發計數」在本修訂的範圍內；計數以外的 S1 行為與 Match 的換段流程仍是停止條件。**本批的停止條件：實作時要動第 6.4 節列為「不動」的計數行，或要動 Match 的換段流程 → 停，交主會話。**
   - (d) 修訂 2 新出的三題：**都已定 A**（第 4.2 節）。
   - (e) 段別：主會話已判上段（U2 B' 動 wire、J3 與 J21 動資料形式；`agents/navigator.md`〈上段と下段〉），Opus／high（第 6.5 節）。
   - (f) 估時：粗估 18～28 h（未量），超過總宣告 8～12 h 上限的 1.5 倍（第 6.4 節）；隨核准一起認了。
   - (g) `ClientWorld.cpp` 的其他寫者：#445、#433／#436 碰 `ClientWorld.cpp`／`ClientTests.cpp`，#432 碰 `PvpWorld.cpp`（第 6.3 節）。主會話：誰先合，後面的照常 merge `gyo2` 解（不 rebase、不強推）。
   - (h) 動工第一件要查的（第 7 節第 2、4 點，`each` 之後會實際發生）：「兩人中一人結算、另一人照常玩」先寫成 world 測試確認；已結算的 user 用新的請求能不能再進同一個 Match、`Departures` 還記著他時會怎樣。任一件要動計數以外的 S1 行為或 Match 的流程 → 停，交主會話。
2. **U5 B 的形狀**（J21～J24）：出發規則是新的規則種類 `departure`（`{ "version": 1, "together": bool }`），由隊伍規則的 `rules` 指名，和 `teammates` 同一個做法；沒指名時是 `together`（S1 的行為）。出貨的 `survival.json` 指名 `rules/departure_each.json`（`together: false`）。`CountDepartures` 的計數與成立條件不動，只多一個分歧：`each` 在按下的那一刻只給按的人寫 `DepartureRecord`；`together` 照 B' 在成立那一步給每個人寫同一個 tick。
3. **第 4 點（過場後這個人去哪）查到的**：現在的流程本來就能逐人離開——`EndRound` 是「這個 user 的這一局結束」，`SettleRounds` 逐則結算一個 user、Match 照跑（第 1.9 節的呼叫鏈）。B' 的 `EndLeg` 已是逐人等待，`each` 不用再改 Match 的換段流程。**這是讀程式的推論，請主會話確認它在第 0 節 (c) 的判斷之內**（依據在第 6.4 節）。
4. **Engine 不用改**：U5 B 全部在 `games/object_fps_pvp`、`assets/object_fps_pvp`、`tests/object_fps_pvp`（第 6.1 節）；規則的分層與合成是產品自己的（`games/object_fps_pvp/src/world/Rules.cpp`）。

---

## 1. 依據與現況（本機 `240d0d4eb`）

### 1.1 S1 的門與「全員開門」

- **門是什麼**：scene 種類 `deploy` 的物件，資料 `{at, yaw, size, color, reach?}`（`games/object_fps_pvp/src/world/Fixtures.cpp:144-156`）。權威端與 Client 的 Sim World 都放成一個實體：`DeployGate{shape}`、`Interactable`、碰撞體、`Transform`、`DeployState{}`（`Fixtures.cpp:150-153`；型別 `games/object_fps_pvp/include/object_fps_pvp/world/Fixtures.hpp:57-76`）。
- **出貨的門**：`assets/object_fps_pvp/scenes/safehouse_team.json:7`，id 501，`at [16.8, 0, 7.0]`、`size [0.2, 2.2, 1.4]`。
- **Frame 的門沒有會動的 `Transform`**：`ApplyFixtures` 第一次看到時插 `Transform`、`GlobalTransform`、`Mesh3d`（樞軸在底面中心）、`ShownFixture`；之後只更新 `deploy` 的人數（`games/object_fps_pvp/src/client/FixtureView.cpp:84-103`）。
- **計數**：`CountDepartures`（`Fixtures.cpp:158-184`），`FixedUpdate/PostUpdate`、`JudgeInteractions` 之後；有 net 時只在 server（`Fixtures.cpp:217-218`）。多人在 Match、單人在 Local World 算。
  - `:165-169`：按了 E 的 user 記進 `Departures::users`（`:168` 插入）。
  - `:170-176`：要算的人＝帶 `Owner`＋`PlayerBody`、去掉 `SeatedPlayers::vacant`（`:173`）。
  - `:177-181`：寫每個門的 `DeployState{ready, needed}`。
  - `:182`：`needed > 0 && ready == needed` → `LegEnd::ended = true`，一次。
  - 規則寫死：不讀任何規則表（簽名 `:162-164` 沒有 `GameRules`）。
- **提示**：`DeployPrompt` 寫「[E] 出発する（ready/needed 人）」（`FixtureView.cpp:24-26`），`PromptDeploy` 放進提示列（`:36-43`）。
- **成立之後（多人）**：`EndLeg`（`games/object_fps_pvp/src/world/PvpWorld.cpp:1335-1346`）在 `LegEnd.ended` 起每一步對還在的玩家送 `EndRound` → `SettleRounds`（`:1348-1386`）→ `CarriedOut` → Client `NoteCarriedReplies`（`games/object_fps_pvp/src/client/ClientWorld.cpp:1757`）→ `WriteOutcome`（`:2497-2520`）→ 大廳。
- **成立之後（單人）**：`SnapshotOf` 讀 `LegEnd` 進 `ClientView::legEnded`（`ClientWorld.cpp:2795`）→ `EndSoloLeg`（`:2328-2335`，登記 `:3217`）→ 單人房。Solo 沒有 `EndLeg`（`PvpWorld.cpp:2112-2114` 在 `if (networked)` 裡）。
- `LegEnd`、`Departures` 是普通 Resource（`PvpWorld.cpp:2045`、`Fixtures.cpp:214`），不進一致性指紋也不進 digest（第 1.3 節）。
- **既有測試**：world `tests/object_fps_pvp/world/SafehouseTests.cpp:403-479`；client `tests/object_fps_pvp/client/ClientTests.cpp:6405-6458`（多人）、`:6460-6495`（單人）；`FramesUntil` 每幀睡 2 ms（`ClientTests.cpp:1452-1459`）。**它們用的隊伍規則都是 `survival`**：world 的 `GateSession` 指定 `Survival()`（`SafehouseTests.cpp:181`），內容是出貨內容的複本（`:130-140`）；client 用出貨內容、隊伍規則預設第 0 個（`games/object_fps_pvp/include/object_fps_pvp/world/PvpWorld.hpp:98`），出貨只有 `survival`。

### 1.2 每個玩家的狀態、斷線的人

- 複製給 Client 的玩家 component：`PvpWorld.cpp:2058-2076`；authority 登記 `:2007-2027`；生成時放（`:1138` Match、`:1487` Local）。
- 同組「帶 tick 的紀錄」：`PickupRecord{tick}`（只由權威端寫、`NoRollback`、codec 版本 1），`ShotRecord`、`HitRecord`（`games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:93-122`；`PvpWorld.cpp:263-266`、`:2027`、`:2076`）。
- scene 種類自己的 component 由種類登記（`Fixtures.cpp:208-226`），排在核心之後（`games/object_fps_pvp/include/object_fps_pvp/world/SceneKinds.hpp:3-11`）。生成後才插的複製 component 有 `ItemIn` 的先例（`games/object_fps_pvp/src/world/GroundItems.cpp:153`）。
- 保留座位：玩家實體留著、沒人控制，`SeatedPlayers::vacant` 依 user 記（`PvpWorld.hpp:249-269`；`PvpWorld.cpp:1172-1175`）；同一 user 的新連線接手。
- 現在段一結束，保留座位中的人經 `DepartVacant` 離開（`PvpWorld.cpp:1367-1370`、`:954`）。
- 出貨的座位規則沒有 `hold_seconds`：座位留到這一局結束（`games/object_fps_pvp/include/object_fps_pvp/sim/SeatRules.hpp:9-15`；`ClientTests.cpp:5490`）。Match 在「沒有座位被占」滿 `--idle-seconds` 後結束（`games/object_fps_pvp/src/match_main.cpp:32-34`、`:400-407`，看 `seats->Taken()`）。保留中的座位算不算「被占」：`SafehouseTests.cpp:438-439` 斷言座位交還後 `Taken() == 1`，推論是交還前算（未直接驗）。

### 1.3 一致性指紋、digest、protocol hash、rules digest

- **一致性指紋**：authority 登記的決策型別與寫決策資料的 System；是結構不是值（`engine/modules/authority/include/engine/authority/Consistency.hpp:3-23`），握手時比（`engine/modules/net/src/NetModule.cpp:314-316`）。
- **digest**：決策 component／resource 的值（`Consistency.hpp:7-12`）。
- **protocol hash**：複製的名字、順序、codec 版本（`engine/modules/net/include/engine/net/Replication.hpp:13-14`）。
- **rules digest**：合成後每個規則種類的值，依 `kRuleKinds` 的順序，開頭是格式標記 `gyo.object_fps_pvp.rules/10`（「它收的東西變了就換標記」，`games/object_fps_pvp/src/world/Rules.cpp:28-29`、`:325-334`）。Match 放進 `MatchInfo::rulesDigest`（`PvpWorld.cpp:2202`），`MatchInfo` 複製給 Client（`:2078-2079`），Client 的 `FollowMatchContent` 比對，不同就是 `MismatchKind::Rules`（`:1526-1541`）。S1 加 `harm`、`teammates` 時把標記換成 `/10`（`e06088e66`）。
- `GameRules`（裝著合成後的規則表）是普通 Resource（`PvpWorld.cpp:2032`），不進指紋、不進 digest。

### 1.4 Client 端（`ClientWorld.cpp`，合併後重對）

- **相機**：`kCamera` 3'000'010、`kHudCamera` 3'000'011、`kViewCamera` 3'000'018（`ClientWorld.cpp:138-139`、`:156`），放在 `:3284-3326`。`PlaceCamera`（`:841-857`，登記 `:3152`）的 query `K::Query<K::Write<T::Transform>, K::With<C::Camera3d>>` 寫所有 `Camera3d`。層在 `RevealUnderCover`（`:1907-1915`）；`PoseViewmodel` 每幀寫第一人稱的層（`:1125`）；覆蓋頁的 UI root 掛 `kHudCamera`（`:1953`）。準星與名字照 `kCamera` 投影（`:1553-1554`、`:1599-1600`）。
- **自己的身體不畫**：`PoseCharacters`（`:930`，跳過自己 `:950`）、`AddCharacters`（`:1010`，`:1024`）。
- **操作**：`ReadControls`（`:632`）；Sim 的 `SimControls`（`:230-245`）與 `StepInputOf`（`:711`），`stale` 時不動、不按、視角與蹲照舊；Solo 用 `WriteLocalInput`（`:763-770`）。Frame 交給 Sim 在 `ExchangeOut`（`:3364-3370`）。
- **單人暫停**：`SetPaused`（`:3373`）停 Solo 的 virtual time（`:3048-3053`）。
- **素材**：`RequestAssets`（`:596`）、`TrackReadiness`（`:1822-1854`，失敗不擋 `:1848-1850`）。
- **Sim → Frame**：`SnapshotOf`（`:2741-2804`）：`remoteTick`（`:2784`）、`ownPlayer`（`:2788`）、`legEnded`（`:2795`）、`carried`（`:2796`）。`ClientView`（`games/object_fps_pvp/include/object_fps_pvp/client/ClientWorld.hpp:319-345`；`legEnded` 在 `:333`，註明是 Local World 的）。
- **UI 文件 id**（#411 之後）：大廳 `object_fps_pvp.ui.lobby`（`games/object_fps_pvp/src/client/LobbyScreen.cpp:181`）、多人房 `object_fps_pvp.ui.room`（`RoomScreen.cpp:206`）、單人房同一份 `object_fps_pvp.ui.room`（`SoloScreen.cpp:99`，canvas `solo_room`）；目錄 `assets/object_fps_pvp/asset_catalog.json:108-112`。**沒變**：#411 改的是 `pvp_room.json` 的內容與新增遊戲畫面的覆蓋頁 `object_fps_pvp.ui.game`（`ui/pvp_game.json`，`ClientWorld.cpp:3355`）。U1 A 等的是要回去的畫面：多人 → `object_fps_pvp.ui.lobby`，單人 → `object_fps_pvp.ui.room`。畫面由 `PlaceScreenDocument` 要求（`Screens.cpp:392-397`）。
- **單元與 loader**：Frame 單元表 `:3939-3940` 沒有 `world_timeline`；loader 登記 `:3871-3875`（含 `FbxLoader` `:3871`）；`ConfigureClient` `:3852`。
- **音效**：`ClientSound`（`:408-417`，Frame 放在 `:3278-3280`）；`SendSound`（`:450-456`）丟掉 `SoundHandle`。
- **商人（#411）**：Frame 多了 `MerchantShop`、`MerchantVisit`（`:3274-3275`）與遊戲畫面的覆蓋頁。過場和商人頁同時開著的情況沒查（第 7 節）。

### 1.5 Match 端讀內容

`LoadGameContent` 讀 arena 的 `scene`、`ParseScene`（`PvpWorld.cpp:1860-1878`）；`ParseTimeline` 是不連 World 的函式庫（`engine/modules/timeline/include/engine/timeline/TimelineCodec.hpp:48`）。

### 1.6 Engine 這一側（只讀；確認接線點）

| 要的東西 | 在哪 | 夠不夠 |
|---|---|---|
| 播放器、`Seek`、`Skip()`、`playhead.paused`、`afterEnd` | `engine/modules/world_timeline/include/engine/world_timeline/TimelinePlayer.hpp:89-120`；`engine/modules/timeline/include/engine/timeline/Playhead.hpp:18-26` | 夠 |
| 綁定表、`TimelineFinished`、`TimelineSegment` | `TimelinePlayer.hpp:125-`、`:262-298` | 夠 |
| 產品登記音效種類 | `RegisterTrackReader<Body>`（`WorldTimelineModule.hpp:186-192`）；產品的 `world.build` 在單元的 Build 之後（`engine/orchestration/src/Product.cpp:381-396`） | 夠 |
| 「到齊了沒」 | `AssetView::Ready`（`engine/modules/world_asset/include/engine/world_asset/AssetView.hpp:66-85`、`:163-165`） | 夠 |
| 音效從中段播 | `PlayRequest::clipOffset`（`engine/modules/audio/include/engine/audio/Mixer.hpp:56-61`） | 夠 |
| timeline 的 loader | `TimelineLoader`（`TimelineLoader.hpp:33-40`） | 夠 |

U5 B 沒有用到 Engine 的新東西。

### 1.7 音效的出口（#437 合併後，`60007b475`）

- `SendSound(submitter, clip, gains, group, settings, at, clipOffset = 0)`：照群組係數算增益，`submitter.Play(PlayRequest{clip, at, left, right, false, clipOffset})`，**回傳值丟掉**（`ClientWorld.cpp:450-456`）。
- `PlaySounds` 的 `send` 也帶 `clipOffset`（`:1325-1332`）；射擊音用 `present::SyncFrames(shot, AU::kSampleRate)` 從同步點起播（`:1369-1377`，`:1377`）。
- Engine 端：`PlayRequest::clipOffset`（`engine/modules/audio/include/engine/audio/Mixer.hpp:60`）；`Submitter::Play` 回傳 `SoundHandle`、`Stop(handle, at)`（`Mixer.hpp:147`、`:159`、`:168`）。
- **J12 怎麼接**：片段進入時 `clipOffset = clipTime × AU::kSampleRate` 已經能經 `SendSound` 傳下去；還缺的只有停止——`SendSound` 要把 `Play` 的 `SoundHandle` 回傳（現在是 `static_cast<void>`），過場的音效種類記住它，片段離開時 `Stop(handle, at)`。改動限於 `SendSound` 的回傳型別與它的呼叫處（換彈音 `:1145`、`PlaySounds` 的 `:1331` 照舊丟掉）。

### 1.8 隊伍規則與規則種類（U5 B 要接的地方）

- **規則分四層**：共通、端（單人／多人）、隊伍規則、場地；每個規則種類只能在一層（`games/object_fps_pvp/include/object_fps_pvp/world/Rules.hpp:3-34`）。
- **隊伍規則檔**：`{ version, id, name, solo, rules: { kind: file } }`（`Rules.hpp:13-14`、`:66-74`）。`ParseTeamRules` 只收這五個成員（`Rules.cpp:193-210`）。
  - `solo`：「單人玩的那一份」，裝好的隊伍規則裡恰好一份是（`Rules.hpp:71-72`、`:141-143`；`Rules.cpp:256-279`）。單人端只用它（`Rules.hpp:167-170`；`PvpWorld.hpp:138-139`）。
  - 多人的房間在**所有**裝好的隊伍規則之間選（大廳的「ルール」，`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md:113`、`:257`）。**所以 `survival` 同時是單人的、也是多人房間可選的；多人在安全屋同一段裡可以有好幾個玩家**（client 測試 `ClientTests.cpp:6405` 就是兩人用 `survival` 在安全屋）。
- **玩法的規則是「種類」**，不是隊伍規則檔的欄位：`kRuleKinds` 每列一個種類（名字、哪一端必須有、讀法、取法、hash），「新種類＝`RuleTables` 一個成員加這張表一列」（`Rules.cpp:31-75`；`Rules.hpp:94-106`）。`teammates` 是先例：`kNoEnd`（沒有層指名時用 `RuleTables` 的預設值），檔 `{ "version": 1, "friendly_fire": true }`，讀法嚴格（`games/object_fps_pvp/include/object_fps_pvp/sim/TeammateRules.hpp:9-22`；`games/object_fps_pvp/src/sim/TeammateRules.cpp:9-23`），值進 rules digest（`games/object_fps_pvp/src/world/ContentHash.cpp:92`）。出貨的 `survival.json` 只指名 `teammates`（`assets/object_fps_pvp/team_rules/survival.json:6-8`）；規則檔也列在目錄（`asset_catalog.json:66`）。
- **System 讀規則**：合成後的表在 `GameRules::tables`（`Components.hpp:297-305`），例 `ShotHurtsPlayers`（`PvpWorld.cpp:522`）。Match、Local、Client 的 World 都有（Frame 的 `PlaceCamera` 也讀 `GameRules`，`ClientWorld.cpp:841`）。

### 1.9 逐人離開的現有呼叫鏈（第 4 點）

`EndRound` 的定義是「這個 user 的玩家的這一局現在結束」，由遊戲或地圖的規則寫（`games/object_fps_pvp/include/object_fps_pvp/world/CarriedWire.hpp:9`、`:73-78`）。結算逐則處理：

```text
Match  EndRound{user}（任何寫者）
Match  SettleRounds        找到該 user 的連線與玩家：CarriedOut 給那一條連線；玩家與物品消失；
                           那條連線不再控制任何東西；找不到連線（保留座位）→ DepartVacant      PvpWorld.cpp:1348-1386
       其他玩家不受影響（SettleRounds 只走 EndRound 的訊息；沒有「整場結束」的步驟）
       Match 在沒有座位被占滿 --idle-seconds 才結束                                         match_main.cpp:400-407
Client NoteCarriedReplies → WriteOutcome → LeaveGame → 大廳                                ClientWorld.cpp:1757、:2497-2520
```

- 既有測試只對一個 user 送 `EndRound`：`tests/object_fps_pvp/world/HandInTests.cpp:342-371`（`[sv-settle-removes]`）、`ClientTests.cpp:5509-5525`（`[sv-outcome-leaves]`）。這兩案都只有一個玩家；**「兩人中一人結算、另一人照常玩」沒有既有測試**，上面「其他玩家不受影響」是讀程式的推論。
- 結論：一個人先走、其他人留下，用現有的 `EndRound`／`SettleRounds` 就做得到；B' 的 `EndLeg` 已是「有 `DepartureRecord` 的玩家各自滿長度才送他的 `EndRound`」（J4），`each` 不必再改 Match。

---

## 2. 前提表

| 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|
| 過場只插在「開門」與後續之間，不定義後續 | 宣告第 3.1 節、第 6.9 節 | J5、J6、J23 |
| 多人的後續時間由 Match 決定；本機跳過只提早看到最後一格 | 宣告第 6.9 節 | J5 |
| Match 照 timeline 的長度延後後續；長度從同一份 `gyo.timeline` 讀 | 宣告第 6.9 節、第 8 節 | J3、J4 |
| 使用者 2026-12-05：「正常是要每個玩家都自己做決定，但是模式不同，這個選項也不同（生存模式各顧各的，合作模式，需要一起決定）」「這樣，合作模式，有人去開安全門的時候，先不進過場，等每個玩家都點門了，一起進。」 | 使用者（U2 B'；HANDOFF `v8-arch-gyo2-cutscene-product-u1-u4`） | J4、J5、J6、J18、J19 |
| 使用者 2026-12-05：U5 選 B，「如果我認為這個只是幾個單純的模式規則而已。現在加上不會虧，要不然後面在上面疊功能了，修改反而更麻煩」 | 使用者（U5 B；主會話轉） | J21～J24；U6～U8；第 5.2 節 |
| 出發規則跟著隊伍規則走（「模式」＝房間選的隊伍規則） | 推論：game-flow 宣告修訂 8 把「模式」拿掉、改成隊伍規則（`game-flow-declaration.zh-Hant.md:257`） | J21 |
| 「大家同時看」＝遊戲自己帶開始的 tick＋`Seek` | 宣告第 6.6 節（Q3 A） | U2 B' |
| 過場素材隨所在場景載入；Skip 等下一個場景的 `Ready` | 使用者 2026-12-04（合併核准頁第 7 件） | J2、J7 |
| Engine 只回答「到齊了沒」，播放器不擋 `Skip()` | 使用者 2026-12-04（7a B） | J7 |
| 相機接管＝另一台相機＋`camera.active` 軌；不混合 | 宣告第 6.1 節 | J8、J20 |
| 第一版用切＋黑邊；音效用起始偏移續播 | 宣告 Q9 C、Q8 A | J15、J12 |
| 產品批不改 Engine 介面 | 宣告第 9 節 | 第 1.6 節 |
| `EndLeg` 加等待不算停止條件；計數本身不動，非動不可就停 | 主會話 2026-12-05（第 0 節 (c)） | J4、J18 |
| 改出發計數在本修訂範圍內；計數以外的 S1 行為與 Match 換段流程仍是停止條件 | 使用者 U5 B＋主會話轉述（修訂 2） | J22、J24；第 6.4 節 |
| 本批算上段 | 主會話 2026-12-05（第 0 節 (e)） | 第 6.5 節 |

---

## 3. 設計：過場插在哪、各改什麼檔

### 3.1 插入點與新的呼叫鏈

權威端依隊伍規則的 `departure` 決定「誰、何時」拿到 `DepartureRecord`；之後的路兩種規則相同：Match 逐人等滿過場長度才送他的 `EndRound`，Client 只看自己玩家身上的出發 tick。

```text
（Match 或 Local World）FixedUpdate/PostUpdate  CountDepartures
   按了 E 的 user 記進 Departures（照舊 :165-169）
   ├─ each（survival）    ：按下的那一刻，只給按的人插 DepartureRecord{這一步的 tick}
   └─ together（S1 行為）  ：不在按下時寫
   計數、DeployState、成立條件照舊（:170-182）
   成立（needed > 0 && ready == needed）：LegEnd.ended = true（兩種相同）
   └─ together：同一步給每個玩家實體（含保留座位中的）插 DepartureRecord{同一個 tick}
（複製 DepartureRecord → 每個 Client）
Match  Main/Update  EndLeg        有 DepartureRecord：tick − record.tick ≥ TicksFor(過場長度) 才送他的 EndRound；
                                  LegEnd.ended 而沒有紀錄：立刻送（段結束後才入座的；each 時還有保留座位中沒按的，J24）
                    SettleRounds  照舊，逐人（第 1.9 節）
Client Sim    SnapshotOf          自己玩家的 DepartureRecord → ClientView 的出發 tick
Client Frame  （新）開始過場       第一次看到出發 tick：播；Seek((權威端現在的 tick − 出發 tick) × step)
              WriteOutcome        照舊（多人：CarriedOut → 大廳）
              EndSoloLeg          單人：有出發 tick，且沒有過場或過場已 Ended
```

### 3.2 改的檔

| 檔 | 改什麼 |
|---|---|
| `games/object_fps_pvp/include/object_fps_pvp/sim/DepartureRules.hpp`、`src/sim/DepartureRules.cpp`（新） | `sim::DepartureRules{bool together = true}`、`ParseDepartureRules`（J21） |
| `games/object_fps_pvp/include/object_fps_pvp/world/Rules.hpp`、`src/world/Rules.cpp` | `RuleTables::departure`；`kRuleKinds` 加 `departure`（`kNoEnd`）；rules digest 標記 `/10` → `/11`；檔頭的種類清單（J21） |
| `games/object_fps_pvp/include/object_fps_pvp/world/ContentHash.hpp`、`src/world/ContentHash.cpp` | `HashValue(…, const DepartureRules&)`（J21） |
| `games/object_fps_pvp/include/object_fps_pvp/world/Fixtures.hpp`、`src/world/Fixtures.cpp` | `DepartureRecord{tick}` 與 codec；`DeployKind` 登記；`CountDepartures` 讀 `GameRules`、依規則寫紀錄（J18、J22）；`ReadDeploy` 收 `shot`（J3） |
| `games/object_fps_pvp/src/world/PvpWorld.cpp` | `EndLeg` 逐人等待（J4）；`LoadGameContent` 讀 shot 的長度（J3） |
| `games/object_fps_pvp/src/client/FixtureView.cpp` | `each` 時的提示（U7） |
| `games/object_fps_pvp/src/client/ClientWorld.cpp`、`ClientWorld.hpp` | J5～J17、J20（同修訂 1） |
| `games/object_fps_pvp/CMakeLists.txt` | `DepartureRules.cpp`；`GYO::Timeline`、`GYO::WorldTimeline`；`gyo_product_units` 加 `world_timeline` |
| `assets/object_fps_pvp/rules/departure_each.json`（新）、`team_rules/survival.json`、`asset_catalog.json`、`timelines/safehouse_team_deploy.json`（新）、`scenes/safehouse_team.json` | `survival` 指名 `departure`；規則檔與過場檔進目錄；門加 `shot` |
| `games/object_fps_pvp/docs/scene-format.zh-Hant.md`、`game-flow-declaration.zh-Hant.md`、`mutations.json`、dev_log | 文件與突變 |
| `tests/object_fps_pvp/world/SafehouseTests.cpp`、`tests/object_fps_pvp/client/ClientTests.cpp` | 新案例（第 5 節）；既有案的輸入（第 5.1、5.2 節） |

---

## 4. 動工前要定的

### 4.1 卡片照源碼與命名規範自己判的（隨動工前核准一併核准）

| # | 題目 | 判斷 | 依據 |
|---|---|---|---|
| J1 | 門打開用哪一種軌 | 內建 `transform.translation` 曲線軌，綁 Frame 的門實體（`SceneEntity(501)`）；沿 +z 滑開 1.4 m。`each` 時只在出發的人的畫面動（U8） | 門沒有 model；`ApplyFixtures` 之後不寫 `Transform`（`FixtureView.cpp:84-103`） |
| J2 | 過場檔放哪、何時載 | `assets/object_fps_pvp/timelines/safehouse_team_deploy.json`，id `object_fps_pvp.timeline.safehouse_team_deploy`。安全屋的遊戲畫面載入時一起等：`RequestAssets` 要 timeline，`TrackReadiness` 先放它的 Handle，`Loaded` 後再照片段種類 `Load` 放進同一群組。loader-deps 合併後拿掉 | 合併核准頁第 7 件 (二)；id 照 `asset_catalog.json` 的寫法 |
| J3 | 過場由誰指名、長度從哪來 | scene 的 `deploy` 加選填 `shot`（asset id）。兩端在 `LoadGameContent` 用 `ParseTimeline` 取 `duration`；scene digest 收 id 與長度。沒有 `shot`＝長度 0 | 宣告第 6.9 節；`PvpWorld.cpp:1860-1878` |
| J4 | Match 延後後續 | `EndLeg` 逐人：有 `DepartureRecord` 的玩家滿 `TicksFor(過場長度)` 才送他的 `EndRound`；`LegEnd.ended` 而沒有紀錄的立刻送。`together` 大家同一 tick＝全隊一起等；`each` 各自滿各自的。同一份程式 | 照 `ExpireVacantSeats`（`PvpWorld.cpp:1247-1255`）；第 0 節 (c) |
| J5 | Client 的開始與對時 | 第一次看到 `ClientView` 的出發 tick 就播，`Seek((現在 − 出發 tick) × step, Silent)`；「現在」多人用 `remoteTick`、單人用 Solo 的 `tick`。已過長度就 `Skip()`。開始之後鎖住 | U2 B'；`ClientWorld.hpp:319-345` |
| J6 | 單人的後續 | `EndSoloLeg` 改讀出發 tick；`ClientView::legEnded` 拿掉（`ClientWorld.hpp:333`、`ClientWorld.cpp:2795`）；突變 `pvp-safe-solo-leg-end-ignored` 的 `find` 跟著改 | `ClientWorld.cpp:2328-2335` |
| J7 | 跳過鍵、何時接受 | Space。過場開始時 `Load` 要回去的畫面的 UI 文件（多人 `object_fps_pvp.ui.lobby`、單人 `object_fps_pvp.ui.room`），`Ready` 之前不顯示提示、不接受 | U1 A；id 見第 1.4 節（#411 後沒變） |
| J8 | 過場相機 | 新實體 `kShotCamera`（接在 3'000'022 之後）；標記 `EyeCamera` 放在 `kCamera`、`kViewCamera`，`PlaceCamera` 的 query 改 `With<EyeCamera>`；綁定名 `shot_camera`、`eye_camera`、`view_camera`、`gate`；`afterEnd = Release` | 宣告第 6.1 節；`ClientWorld.cpp:3284-3326`、`:841-857` |
| J9 | 鎖輸入 | Frame 記「過場在播」，經 exchange 交給 Sim／Solo；`StepInputOf` 走 `stale` 的路 | **和宣告第 6.2 節「掛 run condition」的字面不同**（理由同修訂 1）；`ClientWorld.cpp:230-245`、`:711`、`:763-770` |
| J10 | HUD、頭頂名字 | 過場中不顯示準星、HP、彈數、提示（跳過提示除外）、頭頂名字；暫停與離開頁照常 | `ClientWorld.cpp:1553-1554`、`:1599-1600` |
| J11 | 單人暫停 | 過場跟著暫停頁停；多人不停 | `ClientWorld.cpp:3048-3053`、`:3373` |
| J12 | 音效 | 種類 `sound`；進入時經 `SendSound` 播（`clipOffset = clipTime × AU::kSampleRate`，#437 已有這個參數），離開時 `Stop`；`SendSound` 改成回傳 `SoundHandle`（第 1.7 節） | `Mixer.hpp:56-61`；`ClientWorld.cpp:450-456` |
| J13 | 單元與連結 | Frame 單元表（`ClientWorld.cpp:3939-3940`）與 `gyo_product_units` 加 `world_timeline`；`ConfigureClient` 登記 `TimelineLoader`（`:3871-3875` 旁）；`timeline_model` 不加 | 宣告 Q4 B |
| J14 | 鏡頭起點 | 固定鏡頭，不從眼睛開始 | 宣告第 6.1 節不做混合 |
| J15 | 黑邊 | `camera.letterbox` 曲線 | 宣告 Q9 C |
| J16 | 過場檔載入失敗 | 不播，照 J5／J6 接後續 | AGENTS §1-9；`ClientWorld.cpp:1848-1850` |
| J17 | 座標 | 安全屋地圖的絕對座標 | — |
| J18 | 出發 tick 放哪 | `DepartureRecord{tick}`，名字照「名詞＋`Record`、帶 `tick`」；沒出發＝沒有這個 component；由 `DeployKind` 登記（`NoRollback`、複製，codec 1）；Client 的 `SnapshotOf` 讀自己玩家的紀錄 | `Components.hpp:93-122`；`Fixtures.cpp:215-216`；`GroundItems.cpp:153` |
| J19 | 斷線的人（`together`） | 成立那一步保留座位中的人也拿到紀錄；等待中重連的從那裡 `Seek`；長度滿了沒回來的照 S1 `DepartVacant`；段結束後才入座的沒有紀錄、立刻結算 | `PvpWorld.hpp:249-269`；`PvpWorld.cpp:1367-1370` |
| J20 | 過場中畫自己 | `PoseCharacters`、`AddCharacters` 在過場中不跳過自己；`kViewCamera` 關掉 | U3 A；`ClientWorld.cpp:950`、`:1024` |
| J21 | **出發規則放哪（U5 B，第 1 點）** | 新的規則種類 `departure`，不是隊伍規則檔的新欄位。檔 `{ "version": 1, "together": true }`；`sim::DepartureRules{bool together = true}`、`ParseDepartureRules`（嚴格：缺 `together`、非 bool、多餘成員都報錯，同 `ParseTeammateRules`）。`kNoEnd`：沒有層指名時是 `together`，也就是 S1 的行為——舊內容照舊。出貨：新增 `assets/object_fps_pvp/rules/departure_each.json`（`together: false`，目錄 id `object_fps_pvp.departure_each`），`survival.json` 的 `rules` 加 `"departure": "rules/departure_each.json"`。**進 rules digest**（所有種類都進，標記換成 `/11`）：Match 與 Client 合成的值不同時是既有的 `MismatchKind::Rules`。**不進 protocol hash**（`MatchInfo` 的 codec 不變，只有值變）、**不進一致性指紋、不進決策 digest**（`GameRules` 是普通 Resource，`PvpWorld.cpp:2032`） | 隊伍規則檔的欄位只有身分與 `solo`（`Rules.cpp:198`），玩法放種類（`Rules.hpp:94-95`、`Rules.cpp:65-75`）；同組先例 `teammates`（`TeammateRules.hpp:9-22`、`asset_catalog.json:66`）；換標記的先例 `e06088e66`；`Rules.cpp:28-29` |
| J22 | **`CountDepartures` 怎麼分（第 2 點）** | 簽名（`Fixtures.cpp:162-164`）多 `K::Res<GameRules>`（B' 已加 `WT::Tick` 與插紀錄的 commands）。**共用、不動**：記誰按過（`:165-169` 的判斷）、要算誰（`:170-176`）、`DeployState`（`:177-181`）、成立條件與 `LegEnd`（`:182`）。**分歧兩處**：(1) `:168` 那個 `if` 裡，`each` 時多一行，給 `used->actor` 插紀錄（按過一次之後不再寫，`Departures` 只增不減）；(2) `:182` 的成立分支裡，給每個玩家插紀錄那一段（B'）只在 `together` 時做。改動約多 5～8 行 | 第 1.1 節；`Fixtures.cpp:158-184` |
| J23 | **各顧各的流程（第 3 點）** | A 按門 → A 拿到紀錄 → 複製到 A 的 Client → A 的 Frame 開始過場：鎖輸入（J9）、畫自己（J20）、U1 的等待與跳過（J7）都只在 A 的 Client → Match 滿長度後 `EndLeg` 送 A 的 `EndRound` → `SettleRounds` 結算 A（第 1.9 節）→ A 回大廳。其他人沒有紀錄、照常能動；A 結算消失後 `needed` 少一（`:170-176` 只算還在的玩家）。J4、J18、J19 的程式不必再改 | 第 1.9 節；B' 的 `EndLeg` |
| J24 | **各顧各的時的斷線（第 5 點）** | (a) 按了之後斷線：已有紀錄，照 J19（等待中重連從紀錄播；長度滿了沒回來 `DepartVacant`）。(b) 斷線中、還沒按的保留座位：別人出發不影響他；**等所有連著的人都出發了**（`:182` 的條件，`needed` 不算保留座位，`:173`），`LegEnd` 成立，`EndLeg` 對沒有紀錄的他立刻送 `EndRound` → `DepartVacant`——和 S1 `[pvp-safe-deploy-vacant]`（`SafehouseTests.cpp:424-440`）相同。(c) 重連的人：有紀錄就播；沒有就照常玩，自己按門時才寫。(d) 段結束後才入座的：沒有紀錄，照 S1 立刻結算 | 不這樣做的話，出貨的座位規則把座位留到這一局結束（`SeatRules.hpp:9-15`），Match 看 `seats->Taken()` 決定何時結束（`match_main.cpp:400-407`），只剩保留座位的 Match 會一直不結束；要另做就得改座位規則或 Match 的流程（停止條件）。(b) 與 S1 行為一致，不另列待決 |

### 4.2 要使用者決定的

#### U1 第一期的「下一個場景」與跳過的群組——**已定 A**

- 原話：「U1 選 A，下一題」（HANDOFF `v8-arch-gyo2-cutscene-product-u1-u4`）。
- 定下的：等要回去的畫面的 UI 文件載完才接受跳過。修訂 2 重查：id 沒變，多人 `object_fps_pvp.ui.lobby`、單人 `object_fps_pvp.ui.room`（第 1.4 節）。做法見 J7。
- 比過、沒選的：B 群組空、一開始就能跳；C 第一期不給跳過。
- 別家：Bevy `is_loaded_with_dependencies`（`~/Code/GitHome/bevy/crates/bevy_asset/src/server/mod.rs:1161-1163`）；Godot `load_threaded_get_status`（`~/Code/GitHome/godot/core/io/resource_loader.cpp:887`）。

#### U2 多人的開始時刻怎麼到 Client——**已定 B'（動產品的 wire）**

- 原話：見第 2 節的兩句。
- 定下的：每個玩家身上一個出發狀態，帶出發的 tick，複製給 Client（J18）；Client 只有一種寫法（J5、J6）。修訂 2：「誰、何時寫入」由隊伍規則的 `departure` 決定（J21、J22）。
- 比過、沒選的：A 在 Client 從 `DeployState` 推；原本的 B 全域 `LegEnd`＋tick；C 事件。
- 別家：Unity Netcode 的 RPC 不持久、持久狀態放 ghost（`~/Code/GitHome/com.unity.netcode/Documentation~/rpcs.md:11-30`）。

#### U3 過場中自己的身體——**已定 A**：原話「U3 選 A，下一題」；做法 J20。

#### U4 S1 的兩案 client 測試——**已定 A**：原話「U4 選 A，下一題」；改判定見第 5.1 節（主會話已確認）。

#### U5 出貨的「生存」在安全屋走哪一種出發規則——**已定 B**

- 原話（主會話 2026-12-05 轉）：「> B：這一批就改 survival。要動到出發計數，會碰到停止條件，得另寫宣告。選這個，如果我認為這個只是幾個單純的模式規則而已。現在加上不會虧，要不然後面在上面疊功能了，修改反而更麻煩」。
- 定下的：這一批就讓 `survival` 各顧各的；合作（全員一起）維持 B' 已定的行為。本修訂就是「另寫的宣告」（J21～J24）。
- 比過、沒選的：A 這一批不分模式（主會話原推薦）；C 只加一份合作的規則資料。
- 理由（使用者）：規則本身簡單，現在加不虧；等上面疊了功能再改更麻煩。
- 別家：第 4.3 節（修訂 2 在本機源碼實查）。

#### U6 `together` 用什麼資料測——**已定 A**（「U6～U8 都 A」，2026-12-05）

- 讀到的：U5 B 之後出貨唯一的隊伍規則 `survival` 走 `each`，`together`（B' 的行為）沒有出貨資料在用。大廳的「ルール」在所有裝好的隊伍規則之間切換（`game-flow-declaration.zh-Hant.md:113`），所以多裝一份就多一個玩家看得到的模式。
- **A**：只在測試裡用 `together`：測試的內容複本把 `rules.teamRules[Survival()].layer.tables.departure.together` 設成 `true`（同 `WithFriendlyFire` 的做法，`SafehouseTests.cpp:100-104`）。出貨內容與大廳不變。要改的：測試的一個輔助函式。
- **B**：加一份出貨的合作隊伍規則（例 `team_rules/coop.json`，名字「協力」，`solo: false`，`departure` 指 `together` 的規則檔）。大廳多一個「ルール」；它和「生存」只差出發口。要改的：兩個資料檔、目錄、大廳的 client 測試（現在只有一份規則的地方）。
- **C**：測試用暫存的內容資料夾裡一份 `together` 的隊伍規則檔（同 `SafehouseTests.cpp:239-245` 的 `folder.TeamRules(...)`）。只適合讀檔與預設值的案；走完整局要建整份內容，比 A 重。
- **推薦 A**（讀檔與預設值另用 C 的寫法測）。根據：U5 B 定的是 `survival`，沒說要多一個模式；B 讓玩家看到一個只差出發口的模式。`together` 的程式路徑在 A 下照樣被走到（同一個 `CountDepartures`）。合作模式要做時再加 B，那時只是資料。

#### U7 各顧各的時，出發口的提示——**已定 A**（同上）

- 讀到的：提示現在是「[E] 出発する（ready/needed 人）」（`FixtureView.cpp:24-26`）。`each` 時人數暗示要等別人，和規則不合。Frame 有 `GameRules`（第 1.8 節），提示可以讀規則。
- **A**：`each` 時只顯示「[E] 出発する」，不顯示人數；`together` 照舊。要改：`DeployPrompt`／`PromptDeploy` 讀規則（約 5 行）＋一個 client 判定。
- **B**：照舊顯示人數（不改）。
- **C**：`each` 時顯示「已出發 n 人」之類的另一種文字（要新文案）。
- **推薦 A**。根據：數字在 `each` 下沒有意義；A 改動最小、不加新文案。

#### U8 各顧各的時，別人看到出發的人怎樣——**已定 A**（同上）

- 讀到的：過場只在出發的人的 Client 播（J23）。Match 端他的身體留在門前直到結算（`each` 時約一個過場長度），然後消失（`SettleRounds` 的 `Depart`，複製端跟著消失）。門的打開只在他的畫面（J1）。`DepartureRecord` 會複製給所有 Client，別人的 Client 讀得到。
- **A**：不做特別處理：別人看到他站在門前，過場長度後消失（和現在有人離開對戰時消失一樣）。
- **B**：別人的 Client 看到有紀錄的玩家就不畫他（`PoseCharacters`／`AddCharacters` 多一個條件）——他按門的同時就從別人的畫面消失。
- **C**：別人的畫面也播一段門打開（要另一份過場或共用門的狀態）——範圍明顯變大。
- **推薦 A**（第一版）。根據：B、C 都是表現的加法，可以在這一批之後只動 Client；A 不加規則。若使用者覺得「站著然後消失」不能接受，B 的改動小（約 2 處）。

### 4.3 別家對照（修訂 2：本機源碼實查）

查的目錄：`~/Code/GitHome` 底下 bevy、bevy_replicon、lightyear、flecs、com.unity.entities、com.unity.netcode、MassSample、godot、godot-cpp、source-sdk-2013-files、doom3-files、avian、rapier、parry、JoltPhysics、bevy_hanabi、kira、soloud、miniaudio、inkcpp、goxel。關鍵字（不分大小寫，`.cpp/.h/.hpp/.c/.cs/.rs/.md/.gd`）：`changelevel`、`all players ready`／`AllPlayersReady`／`all_ready`、`ready check`／`ReadyCheck`、`extraction`／`ExtractionPoint`／`evacuat`、`intermission`、`level exit`／`LevelExit`／`ExitLevel`、`endlevel`、`nextmap`、`AllPlayers`／`all_players`、`everyone is here`、`lobby`、`NetworkStreamInGame`。

- **找不到**「個人撤離／各自離開 vs 全員到齊才走」的實作。`changelevel`、`intermission`、`level exit` 零命中；`ready check`、`extraction` 的命中都是別的意思（Bevy 的 render extraction、字型與編輯器的檢查）。source-sdk-2013-files 只有 6 個檔、doom3-files 只有 11 個檔，都不含關卡切換（Source 的 `trigger_changelevel` 不在本機）。
- **類比（不是同一件事）**：
  1. lightyear 的 lobby 範例：一個人送 `StartGame`，server 把整個 lobby 設成 `in_game`、對 lobby 的每個玩家生成並轉送（`~/Code/GitHome/lightyear/examples/lobby/src/server.rs:229-312`）；重複的請求忽略（`:272-277`）；遊戲開始後才來的人單獨補送（`:254-270`）。像的地方：群體一次轉換＋晚到的人單獨處理，和 `together`＋「段結束後才入座的立刻結算」（J19 (d)）同形。不同：它是「一人觸發」，不是「全員到齊」；是開始，不是離開。能用的：晚到者單獨處理的形狀，已在 J19。
  2. lightyear 的 p2p `Lobby`：庫只提供「誰在、誰連著」，「大家都到了沒」由應用自己判（`~/Code/GitHome/lightyear/crates/connection/p2p/src/lobby.rs:261-264`、`:361-365`）。像的地方：機制不定規則，和「出發規則是產品的規則種類」（J21）同一個分法。
  3. Unity Netcode 的 `NetworkStreamInGame`：「這條連線進遊戲了」是每條連線上的 component，不是全域旗標；是否雙方都準備好由遊戲邏輯（例 RPC）決定（`~/Code/GitHome/com.unity.netcode/Runtime/Connection/NetworkStreamConnectionComponent.cs:82-91`；`Documentation~/upgrade-guide.md:82`）。像的地方：逐人的狀態放在各自的實體上，和 `DepartureRecord`（J18）同形；`each` 就是逐連線各自進出。不同：它管的是連線是否收發 snapshot，不是遊戲裡的出發。
- 結論：沒有可以直接照搬的「各顧各的出發」源碼；本修訂的分法（逐人狀態＋規則在產品）和上面三個類比一致，沒有和別家衝突的地方。

---

## 5. 判定、測試、突變（對照宣告第 10 節 `product-deploy-shot` 列）

標籤 `[pvp-depart-…]`；突變 id `pvp-depart-…`。`cpu` 測試。下表的 `together` 案用 U6 A 的測試內容。

| 判定 | 本份的寫法 | 測試位置 | 突變（候選） |
|---|---|---|---|
| 全員開門後先播、播完才接後續 | `together`、scene 帶 `shot`：成立後滿長度之前玩家都還在；滿長度那一步照 S1 結算。沒有 `shot` 時和 S1 同一步 | `SafehouseTests.cpp` | `pvp-depart-endleg-no-wait`；`pvp-depart-wait-from-now` |
| `together`：有人按了但還沒全員 → 不進過場、人照常能動 | 兩人只有一人按：沒有人有紀錄；那人照常能移動 | 同上；`ClientTests.cpp` | `pvp-depart-together-on-press`（`together` 卻在按下時寫） |
| `together`：出發 tick 寫給每個玩家、同一個 tick | 最後一人按下那一步，每個玩家（含保留座位中的）都有紀錄，tick 相同 | `SafehouseTests.cpp` | `pvp-depart-record-not-vacant`；`pvp-depart-record-not-sent` |
| （新）`each`：誰按誰走，別人不被帶走 | 兩人一人按：只有他有紀錄（tick＝按下那一步），另一人沒有、照常能動、`LegEnd` 不成立；滿長度後只有他被結算，另一人還在 | `SafehouseTests.cpp`（出貨的 `survival`） | `pvp-depart-each-takes-all`（`each` 卻寫給所有人／同 tick 寫給別人）；`pvp-depart-rule-ignored`（不讀規則，一律 `together`） |
| （新）`each`：另一人之後再按 | 第二人按下時拿到他自己那一步的 tick，各自滿長度各自結算；最後 `LegEnd` 成立 | 同上 | `pvp-depart-each-shared-tick`（用第一人的 tick） |
| （新）`each` 的保留座位（J24 (b)） | 一人斷線（保留座位）、另一人按：按的人照常出發；所有連著的人都出發後，保留座位的人立刻 `DepartVacant` | 同上 | 由 `pvp-safe-deploy-counts-vacant` 與新的 `pvp-depart-each-vacant-taken`（`each` 時保留座位也寫紀錄）守 |
| （新）出發規則的讀法與預設 | `departure` 檔嚴格讀；沒有層指名時是 `together`；值進 rules digest | `SafehouseTests.cpp`（同 `[pvp-safe-rules-read]`、`:237-268` 的寫法） | `pvp-depart-departure-default-each`；`pvp-depart-departure-not-in-digest` |
| （新）出貨的 `survival` 是 `each` | 出貨內容的 `survival` 合成後 `together == false` | `SafehouseTests.cpp:270-` 那一案旁 | （資料，無突變） |
| 多人時後續延後的長度＝timeline 的長度 | 等的 tick 數＝`TicksFor(duration)`；`shot` 與長度進 scene digest | `SafehouseTests.cpp` | `pvp-depart-duration-fixed`；`pvp-depart-not-in-digest` |
| 過場中操作的 System 不跑（**改寫，J9**） | 過場中玩家不動、不按；單人跳過後恢復 | `ClientTests.cpp` | `pvp-depart-input-not-locked` |
| 單人跳過後到同一個後續 | U1 的文件 `complete` 之前按跳過不接受；之後按 → 單人房 | 同上 | `pvp-depart-skip-before-ready`；`pvp-depart-solo-no-wait` |
| `PlaceCamera` 不寫過場相機 | 過場相機的 `Transform`＝timeline 的值 | 同上 | `pvp-depart-place-all-cameras` |
| 多人的對時 | Client 的播放頭＝Match 從自己的出發 tick 起經過的時間（容許一步） | 同上 | `pvp-depart-no-seek` |
| 重連者 | 等待中重連：從自己的出發 tick 播，長度滿時照 S1 結算 | `SafehouseTests.cpp`（Match 端） | `pvp-depart-vacant-ended-at-once` |
| 過場中畫自己 | 自己的角色被畫出、第一人稱相機不 active | `ClientTests.cpp` | `pvp-depart-own-body-hidden` |
| 過場素材隨場景載入 | 讀取畫面等到 timeline 與片段的素材才結束 | 同上 | （無：實作後拿掉 `pvp-depart-segments-not-waited`。讀取失敗的資產照遊戲流程宣告修訂 4 不擋載入（`ClientWorld.cpp` `TrackReadiness`、`AssetView.cpp:23-25`），出貨與測試的 timeline 又在場景載入時就先要了，拿掉 `add(timeline)` 只改時序，測試看不到；要殺得加「單一資產延遲」的測試支援，不做。由設計審查看） |
| （新，U7 A）`each` 的提示 | `each` 時「[E] 出発する」，`together` 時帶人數 | `ClientTests.cpp` | `pvp-depart-each-prompt-counts` |
| （新）`each` 的 client：先走的人回大廳、另一人留在遊戲 | 出貨內容兩人：一人按 → 他過場後回大廳；另一人仍在 `MultiGame` | `ClientTests.cpp` | 由 `pvp-depart-each-takes-all` 守 |

- 突變照 D184：新的 `pvp-depart-*`，加上 find 落在 `CountDepartures`、`EndLeg`、`EndSoloLeg`、`SnapshotOf`、`PlaceCamera`、`StepInputOf`、`SendSound`、`TrackReadiness`、`ReadDeploy`、`PoseCharacters`、`AddCharacters`、`DeployPrompt`、`Rules.cpp` 的 `kRuleKinds` 的既有突變。`pvp-safe-deploy-one-enough`（`:182`）、`pvp-safe-deploy-toggles`（`:168`）、`pvp-safe-deploy-counts-vacant`（`:173`）的 `find` 所在行不變（J22 是在旁邊加行）；殺它們的測試在第 5.2 節換了輸入，要重跑。`pvp-safe-solo-leg-end-ignored` 的 `find` 隨 J6 改。

### 5.1 改判定的檢證：U4 A（主會話已確認）

兩案：`ClientTests.cpp:6405`（多人）、`:6460`（單人）。

1. **守的性質**：全員在出發口按了之後，多人兩人都回大廳、單人回單人房，存檔不變；提示照人數；三種物件畫成盒子。
2. **放鬆的面**：多人案的等待上限（`:6453` 的 400 幀）加到「過場長度＋餘裕」；單人案在過場中多一次跳過鍵。
3. **收緊的面**：單人案也驗了「群組到齊之後跳過真的提早接後續」。
4. **放鬆的性質由誰繼續守**：「離開不能晚於應有的時間」由新的 world 判定（等的 tick 數＝`TicksFor(duration)`、`pvp-depart-wait-from-now`）守；「不跳過時單人也會到單人房」由新的單人案守。
5. **依據與證據位置**：U4 A（HANDOFF `v8-arch-gyo2-cutscene-product-u1-u4`）；證據放主 checkout `build/evidence/v8-arch-gyo2-cutscene-product-deploy-shot/`。

### 5.2 改判定的檢證：U5 B 帶來的（主會話已確認，2026-12-05）

對象：S1 用 `survival` 的多人案——world `SafehouseTests.cpp:403-422`（`[pvp-safe-deploy-count]`、`-sent`、`-all`、`-once`、`-ends`）與 `:424-465`（`[pvp-safe-deploy-vacant]`、`-left`），都經 `GateSession`（`:180-202`，`Survival()`）；client `ClientTests.cpp:6405-6458`（`[pvp-safe-prompt-count]`、`[pvp-safe-client-deploy]`）。U5 B 之後 `survival` 走 `each`，例如 `:413` 斷言「一人按了兩人都還在」、`:6447` 斷言「一人按了遊戲照常」在 `each` 下不成立（`GateContent` 沒有 `shot`，長度 0，按的人當步就結算）。單人的 `:467-479` 與 `:6460` 不受影響（一人時兩種規則結果相同）。

做法：這幾案**判定不改，輸入改成 `together` 的內容**（U6 A：`GateContent` 與 client 案的內容複本把 `departure.together` 設成 `true`）；`each` 的行為另寫新案（第 5 節表的「（新）`each`」各列）。

1. **守的性質**：`together` 規則下，一人按了不成立、再按不撤回、全員按了才全員結算；保留座位中的人不擋別人、段結束時跟著離開；離開對戰的人不算；Client 看到人數。
2. **放鬆的面**：這幾案不再拿**出貨的** `survival` 跑——「出貨的生存在安全屋是全員一起」不再被它們守（U5 B 之後這本來就不是要守的性質）。
3. **收緊的面**：無（斷言一條不少）。
4. **放鬆的性質由誰繼續守**：出貨的 `survival` 走哪一種規則，由新的「出貨的 `survival` 是 `each`」判定守；`each` 的行為由新的 `each` 各案與 `pvp-depart-each-takes-all`、`pvp-depart-rule-ignored`、`pvp-depart-each-shared-tick` 守；`together` 的行為仍由這幾案守，且 `pvp-depart-rule-ignored` 的反向（一律 `each`）會被它們抓到。
5. **依據與證據位置**：使用者 U5 B（主會話 2026-12-05 轉）；本修訂 J21～J24；先例 `WithFriendlyFire`（`SafehouseTests.cpp:100-104`，S1 已用「改內容複本的規則表」測規則）。實作後的證據同第 5.1 節的資料夾（輸入改動的 diff、新舊案的測試名、相關突變結果）。

---

## 6. 範圍與不碰、`ClientWorld.cpp` 的其他寫者、停止條件

### 6.1 範圍

第 3.2 節的檔；全部在 `games/object_fps_pvp`、`assets/object_fps_pvp`、`tests/object_fps_pvp` 與本份文件。**沒有任何一點要動 Engine**（第 1.6 節；規則的分層在 `games/object_fps_pvp/src/world/Rules.cpp`）。

### 6.2 不碰

Engine（全部）；`LegEnd` 的型別；`SettleRounds`、`WriteOutcome`、`LeaveByMenu`；座位規則與 `ExpireVacantSeats`；Match 的結束條件（`match_main.cpp`）；Gateway 的協議；隊伍規則檔的欄位（`ParseTeamRules` 的成員不加）；出貨的隊伍規則數量（U6）；E2；撤離；`ui`／`world_ui` 的契約；`timeline_model`；loader-deps 的 Engine 部分。

### 6.3 `ClientWorld.cpp` 的其他寫者

#437 已合併（`60007b475`），本份的行號已對到合併後。總宣告第 9.1 節第 6 條「開工時 `ClientWorld.cpp` 還有進行中的寫者 → 等它合併」。

卡片會話 2026-12-05 查了 base 是 `gyo2` 的 open PR（11 個，`gh pr list` 的 `files`），碰到這一批要改的檔的有三個：

| PR | 狀態 | 碰到的檔 |
|---|---|---|
| #445 性能 HUD | open（非 draft） | `ClientWorld.cpp`、`ClientTests.cpp` |
| #433 寫死必填的修正（事前宣告） | draft | `ClientWorld.cpp`、`ClientTests.cpp` |
| #432 背包 I4 資料 | draft | `PvpWorld.cpp` |

只看了檔名，沒有讀這三個 PR 改的位置和本批的位置（`SendSound`、`PlaceCamera`、`SnapshotOf`、`EndSoloLeg`、相機、`EndLeg`）有沒有重疊。照第 9.1 節第 6 條的字面，#445、#433 是 `ClientWorld.cpp` 進行中的寫者；**等哪幾個、還是照先後順序各自 merge，交主會話排**（第 0 節 (g)）。

### 6.4 停止條件：碰到了沒有

| 條件 | 狀態 | 位置 |
|---|---|---|
| 要改 Engine 介面 | **沒有碰到** | 第 1.6 節 |
| 要改 S1 的出發計數 | **在本修訂範圍內（使用者 U5 B）**。改的行：簽名 `Fixtures.cpp:162-164`（多 `GameRules`；B' 的 `WT::Tick` 與 commands）、`:168` 的 `if` 裡加 `each` 的插紀錄、`:182` 的分支裡 B' 那段加 `together` 條件。不動：`:165-167`、`:169-182` 的判斷（要算誰、人數、成立條件）。**實作時若要動這些不動的行 → 停，交主會話** | J22 |
| 計數以外的 S1 行為 | 不動。`each` 時保留座位的處理照 S1（J24 (b)） | J24 |
| Match 的換段流程 | **讀程式判斷不需要改**：逐人離開用現有的 `EndRound`／`SettleRounds`（第 1.9 節），B' 的 `EndLeg` 已逐人。`EndLeg` 在 `each` 下會在 `LegEnd` 未成立時送 `EndRound`——這是 B' 的同一段程式，主會話在第 0 節 (c) 判過「`EndLeg` 加等待不算」；**是否也涵蓋「一人先走、段未結束」請主會話確認** | `PvpWorld.cpp:1335-1386`；`CarriedWire.hpp:73-78` |
| 動 wire 協議 | **動（U2 B'）**：`DepartureRecord` 的複製。U5 B 本身不動 wire（rules digest 只變值） | 第 1.3 節 |
| 既有測試的判定要變 | 第 5.1 節（已確認）；**第 5.2 節（新，未確認）**；J9 改寫宣告判定的字面；J6 改一條突變的 `find` | 第 5 節 |
| `ClientWorld.cpp` 有進行中的寫者 | #437 已合併；**#445（open）、#433（draft）還在碰**，#432（draft）碰 `PvpWorld.cpp`——交主會話排先後 | 第 6.3 節 |
| 估時 | 宣告 8～12 h；本份粗估 **18～28 h（未量）**，超過上限的 1.5 倍（18 h）。修訂 1 的 13～20 h 加上 U5 B 的 5～8 h：規則種類（讀法、hash、表、資料、目錄、讀檔與預設的測試）1.5～2.5 h、`CountDepartures` 分流 0.5～1 h、提示（U7 A）0.5 h、測試（`each` 的 world 三案、client 一案、第 5.2 節的輸入改動）2～3 h、文件 0.5～1 h。建議批內分兩步：第 1 步出發規則與分流（沒有過場也成立，可以先驗），第 2 步過場 | — |

### 6.5 段別與模型

| 段別 | 根據 | 實作者 | 審查者 | 驗證者 |
|---|---|---|---|---|
| 上段（主會話判，2026-12-05） | U2 B' 動 wire；J3 動資料形式；U5 B 加規則種類（資料形式）；`agents/navigator.md`〈上段と下段〉 | Opus／high | Opus／high | Opus／high |

純淨 Code Review 由主會話照 navigator 排（Fable／high）。

---

## 7. 沒查到、沒驗的

1. **沒跑任何建置、測試、突變**；所有判斷都是讀程式。
2. 「兩人中一人結算、另一人照常玩」沒有既有測試（第 1.9 節）；是讀 `SettleRounds` 的推論。
3. 保留中的座位算不算 `seats->Taken()`：從 `SafehouseTests.cpp:438-439` 推論，沒讀 `MatchSeats` 的實作。
4. 已結算的 user 用**新的**請求再進同一個 Match 時，`Departures` 裡還記著他（只增不減），他會被當成已按過：沒查新請求能不能進同一個 Match（`HandInTests.cpp:373-393` 只驗同一個請求不再入座）。
5. E2（下一段）之後，`each` 先走的人要去下一段、其他人還在這一段：Match 要同時有兩段的玩家。這一批只有一段（`after_last: leave`），沒有影響；E2 設計時要算進去。
6. `each` 時出發的人在過場中身體還在 Match 上：安全屋的場地 `harm_none` 不會被打；以後在會受傷的場地放出發口時，過場中能不能被打沒有規定。
7. `WriteOutcome` 的「対戦が終わりました」在 `each` 下對還在進行的對戰也會顯示（`ClientWorld.cpp:2505`）；文案沒改，未列待決。
8. 過場和商人頁（#411，`MerchantVisit`）同時開著時誰優先：沒查。
9. 生成後才插、會複製的 component 在 Client 端的到達時機與 rollback 的互動；`DepartureRecord` 在等待期間兩端 digest 是否相同：沒驗。
10. 遊戲的覆蓋頁（`object_fps_pvp.ui.game`）與 HUD 精靈是不是同一層（J10）；畫面換掉之後 asset store 的釋放規則；`TrackReadiness` 加 timeline 後 `dependenciesFinished` 的行為；client 測試真實的每幀時間。
11. 重連時 Client 那一側看到自己出發 tick 的時機。
12. 別家：第 4.3 節的目錄與關鍵字之外沒查；Source 的 `trigger_changelevel`、Unity Timeline、Unreal Sequencer 本機沒有。
13. #445、#433、#432 只看了改到的檔名（第 6.3 節），沒讀它們改的位置和本批有沒有重疊。
