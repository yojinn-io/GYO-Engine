<!-- batch: v2-cutscene-product-deploy-shot -->
# 小宣告：安全屋出發的過場——產品批 `product-deploy-shot`（`v8-arch-gyo2-cutscene`）

**動工前核准（2026-12-05）**：使用者在主會話說「#443 核准，U6～U8 都 A，改回 Opus」（主會話轉）。核准的是整份（含修訂 2）；U6 A、U7 A、U8 A；估時 18～28 h 一併認；第 5.2 節主會話確認。卡片會話改回 Opus 5.5／high。
作者：Opus 5.5／high 子 Agent（偵察），2026-12-05。宣告段沒有跑任何建置或測試，只讀了程式與 git。
**修訂 3**（2026-12-06，**待核准**）：照使用者 12-06 的三個決定改寫（HANDOFF `v8-arch-gyo2-cutscene-r1-b`、`v8-arch-gyo2-cutscene-loading-principle`、`v8-arch-gyo2-game-flow-doc`，`HANDOFF.md:842-844`）。新增第 8 節「過場與 loading 原則」：推翻與失效的清單（J4、`cutsceneTicks`、scene digest 的過場長度、U2 B' 的出發 tick 等）、Engine 機制的有無、R1 B 紀錄留什麼、A（#443 做的）與 B（另開批）、新的待決 V1～V4、停止條件與改判定的檢證。讀的是本機 `a78d31263`（含 #443 第 1～3 步與審查修正 `68c32bb2e`）。第 1～7 節是修訂 2 的內容，與第 8 節衝突處以第 8 節為準；第 0、2、4.1、5、6.4 節加了指向第 8 節的說明。本修訂只寫宣告，沒有改程式與測試、沒有跑建置或測試。
**修訂 2**（2026-12-05）：使用者把 U5 定成 B（這一批就讓「生存」各顧各的；主會話轉來的原話在第 4.2 節 U5）。這份修訂就是第 0 節 (c) 與總宣告第 9.1 節第 6 條要求的「另寫的宣告」：S1 的出發計數改成依隊伍規則分流（第 4.1 節 J21～J24），由此新出三題待決（U6～U8）與一段新的改判定（第 5.2 節，未確認）。另照合併後的 `gyo2`（本機 `240d0d4eb`，含 #411 商人、#444、#437）重對了行號；UI 文件 id 沒變（第 1.4 節）；#437 已合併（`60007b475`），不再卡動工（第 1.7 節）。
**修訂 1**（2026-12-05）：使用者定 U1 A、U2 B'、U3 A、U4 A（side chat「btw: 有什麼需要我決定的嗎?一個個來」轉來；HANDOFF `v8-arch-gyo2-cutscene-product-u1-u4`，`6f4fac1db`）。主會話判第 0 節 (c)（不算停止條件）與 (e)（上段）。修訂 0：初稿（`eeeecaf3d`）。
讀的是本機 `240d0d4eb`（`gyo2` 合併進本分支，含 #437 的 `60007b475`）。`Fixtures.cpp`、`PvpWorld.cpp`、`PvpWorld.hpp`、`Components.hpp`、`Rules.*`、`SafehouseTests.cpp` 從 `17629318f` 起沒變；`ClientWorld.cpp`、`ClientWorld.hpp`、`FixtureView.cpp`、`Screens.cpp`、`GroundItems.cpp`、`ClientTests.cpp` 有變，行號已對到 `240d0d4eb`。
範圍、判定、停止條件以已核准的[過場宣告](cutscene-declaration.zh-Hant.md)第 6.9、9、9.1、10 節為準，本份不推翻；素材與跳過以[合併核准頁](cutscene-merge-approval.zh-Hant.md)第 7 節第 7 件為準。

---

## 0. 結論先講

0. **修訂 3 已核准（2026-12-06）**：使用者在主會話說「核准，照建議」（回「修訂 3 核准＋V1～V3」；HANDOFF `v8-arch-gyo2-cutscene-rev3-approve`）。第 8 節照 `e09417754` 核准：範圍 A 這次做，B1～B5 另開批。V1 A（「好了」走既有輸入的 hold 位元）、V2 A（拿掉出發 tick，晚到或重連的人從頭播）、V3 A（同步點只等連著的人；`each` 立刻踢、`together` 等其他人好了一起走）；V4 B 交 E2。兩段改判定的檢證主會話已確認（第 8.8 節；第 5.1 節第 2、4 點附條件：多人 client 案的上限寫成明確幀數）。流程依據：[GameFlow 文件](../../../../games/object_fps_pvp/docs/game-flow.zh-Hant.md)。
   Engine 不用改（第 8.3 節）。戰場的換段不存在，#443 的同步點之後暫接 S1-J6 現有的去處（多人結算回大廳、單人回單人房），由 E2 換成「進戰場」（第 8.5、8.9 節）。
   下面第 1～4 點是修訂 2 的結論；其中「等過場長度」「出發 tick」相關的部分由第 8 節取代。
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

修訂 3：「多人的後續時間由 Match 決定」「Match 照 timeline 的長度延後後續」「大家同時看＝tick＋`Seek`」三列失效，`EndLeg` 那一列換成「等好了」；新的前提與失效的對照見第 8.2 節。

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

修訂 3：J4 推翻；J3（長度）、J5（`Seek`）、J6（條件）、J18（欄位）、J19、J22、J23、J24 (a) 改寫，見第 8.2 節。另外，J3 寫的 `shot`、J8 寫的 `kShotCamera` 等名字是修訂 2 的字面，第 1～3 步實作時已改成 `cutscene`、`kCutsceneCamera` 等（第 8.6 節列的是現在的名字）。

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

修訂 3：下表中與「等過場長度」「出發 tick」「Match 讀 timeline」有關的列，由第 8.6 節的增刪表取代；第 5.1 節第 4 點的改寫與新的第 8.8 節也在那裡。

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

修訂 3：哪些條件還成立、哪些失效，以第 8.9 節的表為準。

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

---

## 8. 過場與 loading 原則（修訂 3，2026-12-06）

依據是 HANDOFF 的三列（`docs/architecture/target/v2/HANDOFF.md:842-844`），以原文為準：
- `v8-arch-gyo2-cutscene-r1-b`
- `v8-arch-gyo2-cutscene-loading-principle`
- `v8-arch-gyo2-game-flow-doc`

GameFlow 文件由主會話起草中（未提交），本節只引用 HANDOFF 的原文，不引用草稿。讀的是本機 `a78d31263`。

### 8.1 要遵守的（照 HANDOFF 原文的要點）

- **原則**（`-cutscene-loading-principle`）：
  1. 過場是體驗，可插可拔，不影響流程；loading 是流程，必須走。
  2. 所有過場都能跳。門檻照 U1 A，載好了才能跳；跳了就顯示預設進度條。
  3. 跳過的行為是作者寫的程式，不是設定選項。
  4. 有沒有過場由資料決定，不寫死。
  5. 玩家「好了」＝ loading 完成 ∧（過場播完 ∨ 已跳過）。權威端只在同步點等 Client 回報「好了」，不知道過場長度。
- **推翻**（同一列）：
  - J4；
  - `DepartureRecord` 與 scene digest 裡的過場長度；
  - 改成 Client 回報「好了」（多一則 wire）。
- **R1 B**（`-cutscene-r1-b`）：
  - `DepartureRecord` 是唯一的事實；
  - `each` 只寫紀錄、不進 `Departures`，拿掉 `CountDepartures` 的清理段；
  - `together` 的行為不變；
  - 紀錄留不留、留什麼，由本修訂判（第 8.4 節）。
- **流程**（`-game-flow-doc`）：
  - 循環＝安全屋 → 進場 → 戰場 → 撤離 → 安全屋；
  - 四條節點（進場・合作、進場・生存、撤離・生存、撤離・合作）是例子，不做成 workflow；
  - 範圍：#443 做哪些、另開批做哪些，由主會話與過場卡排。本節的 A／B 是過場卡的提案。

### 8.2 推翻與失效的清單

| 項目 | 原來 | 修訂 3 | 依據 |
|---|---|---|---|
| J4 | Match 逐人等滿 `TicksFor(過場長度)` 才送 `EndRound` | **推翻**：`EndLeg` 等的是「好了」（第 8.5 節） | 使用者 |
| `DepartureRecord::cutsceneTicks` | 紀錄帶過場長度 | **拿掉** | 使用者 |
| scene digest 的過場長度 | `DeployGate` 帶 `cutsceneSeconds`，進 digest，標記 `deploy/3` | **拿掉**；過場 id 也移出 digest，見本表下一列 | 使用者（長度）；卡片判（id） |
| 過場 id 在 digest 裡 | `HashValue(DeployGate)` 收 `cutscene`（`Fixtures.cpp:44-48`） | 移到新的 component `DeployCutscene{timeline}`，由 deploy 種類的 `put` 放（兩端都放，不複製）；`DeployGate` 回到 `{shape}`，digest 標記回到 `gyo2` 的 `deploy/1`（`origin/gyo2` 的 `Fixtures.cpp:149`），digest 和合併前相同 | 同一處的既有規則「digest 收 box、不收 color」（`Fixtures.cpp:100-102`）：呈現不進 digest。過場是體驗（原則 1），權威端不用它 |
| J3（Match 讀 timeline 的長度） | `ContentTimelines`（`PvpWorld.cpp:1707-`）、`KnownTimelines`、`TimelineSeconds`、`TimelineLength`（`SceneKinds.hpp:45-61`）、`GameContent::timelines`（`PvpWorld.hpp:125-126`）；名字不是 timeline 的 id 在讀內容時報錯 | **失效、整組拿掉**：Match 不再讀 timeline。過場 id 錯了，在 Client 是載入失敗，照 J16 不播 | 原則 1、5；沒有讀者 |
| U2 B' 的「出發 tick 複製＋Client `Seek`」 | 晚到、重連的 Client 從出發 tick 起算的位置播（J5） | **失效（待決 V2）**：建議拿掉 tick、從頭播 | 原則 5：權威端不替過場計時；「過場長度每人相同」 |
| U2 B' 的「合作：全員按了才一起進」 | `together` 在成立那一步給每個人寫紀錄 | **保留** | R1 B「`together` 的行為不變」 |
| J5 | 開始時 `Seek` | 隨 V2：從頭播，「開始之後鎖住」保留 | — |
| J6 | `EndSoloLeg` 跑在 `CutsceneOver()` 上（`ClientWorld.cpp:3322-3324`） | 改跑在「好了」上：沒有過場時也要等下一處載好 | 原則 1、5 |
| J18 | `DepartureRecord{tick, gate, cutsceneTicks}` | `DepartureRecord{gate}`（第 8.4 節） | R1 B＋V2 |
| J19、J24 (a) | 有紀錄而掉線：重連從紀錄播，長度滿了沒回來就 `DepartVacant` | 沒有長度，「滿了」不存在。**待決 V3** | 原則 5 |
| J22 | `each` 也記進 `Departures`，每步清掉已不在的 user（`Fixtures.cpp:198-204`；HANDOFF 寫 `:197-203`，同一段） | `each` 只寫紀錄；`ready` 的計數：`together` 看 `Departures`，`each` 看紀錄；清理段拿掉 | R1 B |
| J23 | A「滿長度後」被結算 | A「好了之後」被結算 | 原則 5 |
| U8 A | 別人看到他在門前站一個過場長度後消失 | 做法不變；消失的時刻變成「他好了之後」，跳過時可以更早，載入慢時會更晚 | 隨原則 5 |
| 前提表（第 2 節）三列 | 宣告第 6.9 節「多人的後續時間由 Match 決定」；「Match 照 timeline 的長度延後後續」；Q3 A「tick＋`Seek`」 | 失效 | 原則 5 |
| 已核准的過場宣告 | 「產品批只在門的後續之前加『等過場的長度』」（`cutscene-declaration.zh-Hant.md:332`、第 8 節） | 由原則取代：後續之前等的是 Client 的「好了」 | 使用者 |
| 第 0 節 (c) | 「`EndLeg` 加等待不算停止條件」 | 換成「`EndLeg` 等好了」。屬於使用者的決定，不另列 | 使用者 |

### 8.3 Engine 機制：有的、缺的

| 要的 | 有沒有 | 位置 | 歸屬 | 別家 |
|---|---|---|---|---|
| (a1) 過場和下一處的載入同時跑（同一個 World） | **有** | asset 非同步載入，timeline 照幀播。#443 現狀：`SetOffNow` 要下一處（`DepartureView.cpp:94`），`RunCutscene` 看它（`:171`） | — | Bevy：同一個 World 的 `States`，轉場是作者的 System |
| (a2) 換 World 時，先載好的素材不重讀 | **有，有測試** | Product 一份 asset store（`engine/modules/asset/include/engine/asset/AssetStore.hpp:26-35`：一個 id 一筆、再要求時共用）；`BuildNewFirst` 先建新 World 再丟舊的。測試：`tests/common/world_asset/ScenarioTests.cpp:174-193`（`[aw-before-swap-loaded]`、`[aw-build-new-first-no-read]`）。Client 換畫面就是 `BuildNewFirst`（`games/object_fps_pvp/src/client/Screens.cpp:347-375`） | Engine | Godot `load_threaded_request` 先載（`godot/core/io/resource_loader.cpp:700`） |
| (a3) 新 World 生成（loading）中照常跑幀，可以播 timeline | **有** | `engine/orchestration/include/engine/orchestration/WorldGeneration.hpp:3-8`（生成中 frame list 照跑；`WhileGenerating`、`AfterGenerating`） | Engine | — |
| (a4) 進度的資料 | **有** | `AssetView::Ready` 回已載、失敗、是否都完成、依賴是否完成（`engine/modules/world_asset/include/engine/world_asset/AssetView.hpp:165-167`） | Engine | Bevy `RecursiveDependencyLoadState`（`bevy/crates/bevy_asset/src/server/mod.rs:2184`）、`is_loaded_with_dependencies`（`:1163`）；Godot `load_threaded_get_status` 回進度（`resource_loader.cpp:887`） |
| (a5) 預設進度條的畫面 | Engine 沒有，**也不該有** | 產品的 loading 頁：`GamePage::Loading`（`games/object_fps_pvp/src/client/Pages.hpp:23`）、`GameReadiness`（`ClientWorld.cpp:233-246`）、`TrackReadiness`（`:1876-`）、`LoadingText`（`:1988-2001`）、`ShowLoading`（`:2061-2074`） | 產品 | Bevy 的 loading screen 是範例程式，自己定 `LoadingState`（`bevy/examples/showcase/loading_screen.rs:1-12`、`:35`）；Godot 只給進度，畫面是作者的 |
| (a6) 「下一個場景」的群組遞迴含它的過場素材 | **Engine 缺**：loader-deps，未開卡 | 批次表〈機制層總覽〉（`rebuild-batch-plan.zh-Hant.md:53`、`:62`）；合併前由產品自己列，是已核准的過渡，不算繞過 | Engine（asset loader） | Bevy `LoadContext::load`＋`is_loaded_with_dependencies` |
| (a7) 一段過場跨過 World 替換繼續播 | #443 用不到（#443 沒有跨 World 的換段） | 現有做法兩種：舊 World 播＋預載（a2）；新 World 生成中播（a3）。「疊在另一個 World 上畫的常駐呈現 World」Engine 沒有：會畫的 World 只有 `render_world` 那一個（`engine/modules/boot_logo/include/engine/boot_logo/` 標頭開頭的說明） | 交 E2（V4） | Bevy 只有一個 World，用 `States` 與 scene 的生成、移除，沒有這個問題；Godot 的 `change_scene_to_file` 一次只有一個目前場景（`scene/main/scene_tree.cpp:1719`，#414 第 344 行引用） |
| (b1) Client → 權威端回報 | **有兩種** | `NetEntry::Input<T>`：每 tick 一則，帶最近 5 格（`engine/modules/net/include/engine/net/Replication.hpp:1183-1190`、`:688-689`），產品已用 hold 位元回報「載完了」（`kHoldReady`：`games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp:170-183`，寫入 `ClientWorld.cpp:749`）。`NetEntry::ClientMessage<M>`：可靠有序、不綁 tick（`Replication.hpp:1156-1180`；產品先例 `HandInCarried`、`LeaveMatch`，`games/object_fps_pvp/src/world/CarriedWire.cpp:130-135`）。單人沒有 net：Local World 的輸入走 `WriteLocalInput`（`ClientWorld.cpp:777`） | Engine | lightyear 的 input 冗餘（`crates/inputs/inputs/src/config.rs:16-19`，`Replication.hpp:688` 引用）；bevy_replicon `add_client_message`（`bevy_replicon/src/lib.rs:288-302`） |
| (b2) 權威端「等全員好了」 | 產品規則，**不缺** | 先例 `StartMatch`：等每個預期的玩家 `kHoldReady`（`PvpWorld.cpp:1420-1446`） | 產品 | Unity `NetworkStreamInGame` 的註解：關掉自動時由遊戲邏輯自己加（例如用 RPC 讓雙方同意都準備好了）（`com.unity.netcode/Runtime/Connection/NetworkStreamConnectionComponent.cs:82-91`）；lightyear lobby 由應用的 `handle_start_game` 處理（`lightyear/examples/lobby/src/server.rs:227-`）；lightyear p2p `Lobby` 只給「誰在」（`crates/connection/p2p/src/lobby.rs:261-264`）；bevy_replicon 只給連線狀態 `ClientState`（`lib.rs:54`） |
| (c) 跳過 | **有** | `TimelinePlayer::Skip()`（`engine/modules/world_timeline/include/engine/world_timeline/TimelinePlayer.hpp:117`）；門檻 `Ready({next}).complete`（`DepartureView.cpp:171`）；Engine 不擋 `Skip()`（7a B） | Engine＋產品 | 第 4.2 節 U1 |

**結論**：
- #443 的 A 不缺 Engine 機制，不改 Engine。
- Engine 缺的只有 loader-deps：已列在機制總覽，有核准的過渡。
- E2 若選常駐呈現 World（V4 C），才是新的 Engine 缺口。
- 沒查：Unity Netcode 範例裡 `GoInGame` RPC 的實作檔（本機只在測試工具 `Tests/Runtime/Utils/NetCodeScenarioUtils.cs:79` 看到呼叫）。

### 8.4 R1 B：紀錄留什麼

**判：`DepartureRecord{gate}`，名字不變，codec 版本 1 不變。**

| 欄位 | 修訂 3 之後的讀者 | 判 |
|---|---|---|
| 有沒有紀錄 | Match 的 `EndLeg`（誰出發了）；`each` 的計數（R1 B）；Client 的 `SeeDeparture` | 留（component 本身） |
| `gate` | Client：找那個門的過場 id（`SnapshotOf`，`ClientWorld.cpp:2888`），把門實體綁進 timeline（`kCutsceneGateBinding`，`DepartureView.cpp`）。`together` 時是最後被按的門，Client 推不出來 | **留** |
| `tick` | 只剩 `BeginCutscene` 的 `Seek`（`DepartureView.cpp:141-146`） | **拿掉**（照 V2 A；V2 選 B 時留） |
| `cutsceneTicks` | 無 | **拿掉**（使用者） |

- **名字**：`*Record` 這一組（`PickupRecord`、`ShotRecord`、`HitRecord`）共同的是「只由權威端寫、`NoRollback`、複製的事實」，紀錄沒有 tick 仍屬於這一組，所以不改名。J18 寫的「帶 `tick`」那半句不再成立。
- **codec 版本**：`origin/gyo2` 還沒有 `DepartureRecord`（`git grep` 零命中），沒有已發出的舊格式，codec 版本照 1。
- **`CountDepartures`**：
  - `each` 按下時只插紀錄，不記進 `Departures`；
  - `ready` 的計數，`together` 看 `Departures`，`each` 看紀錄；
  - 清理段（`Fixtures.cpp:198-204`）拿掉。結算之後玩家實體不在了，紀錄跟著不在；同一 user 再入座是新的實體、沒有紀錄。修訂 2 第 7 節第 4 點在 `each` 下因此不成立，`together` 下照舊（段只成立一次）；
  - `WT::FixedTime` 參數與換算長度的 lambda 拿掉（`Fixtures.cpp:189-195`）；
  - 要算誰（`:216-219`）、`DeployState`、成立條件與 `LegEnd`（`:226-230`）不動。

### 8.5 A：#443 做的（進場段的機制；同步點之後暫接 S1-J6）

戰場的換段不存在（第 8.9 節的表）。#443 做到：
- 原則的機制：「好了」的計算與回報、權威端的同步點、跳過與預設進度條、載好才能跳；
- 安全屋 → 進場這一段的過場與「好了」。

同步點之後的去處暫接 S1-J6 現有的路：多人 `EndRound` → 結算 → 大廳，單人 → 單人房。由 E2 換成「進戰場」。

```text
（Match 或 Local World）CountDepartures
   each     ：按的人插 DepartureRecord{gate}（不記進 Departures）
   together ：照舊記 Departures；成立那一步給每個玩家（含保留座位中的）插 DepartureRecord{最後被按的門}
（複製 DepartureRecord → Client）
Client Frame  SeeDeparture → 鎖輸入；過場（Waiting/Playing，從頭播）∥ 載入下一處（next 的群組，U1 A 照舊）
              跳過：Playing 中、next 的群組 complete 之後才接受（照舊）
              好了 ＝ next 的群組 complete ∧ 過場 Ended 或 Without
              過場結束（播完、跳過、沒有過場）到離開之前：GamePage::Loading（預設進度條；
                進度＝next 的群組的份額；字：載入中「データを読み込んでいます…」，好了之後「ほかのプレイヤーを待っています…」，都是 LoadingText 既有的字）
              多人：好了 → exchange → Sim 的 StepInputOf 寫 hold 位元（V1 A）
              單人：EndSoloLeg 跑在「好了」上 → 單人房（S1-J6）
Match  EndLeg（Main/Update）
   each     ：有紀錄 ∧（好了 ∨ 保留座位中）→ 他的 EndRound
   together ：LegEnd.ended 起，有紀錄而連著的人全都好了 → 每個玩家的 EndRound（保留座位中的一起，SettleRounds 讓他 DepartVacant）
   LegEnd.ended 而沒有紀錄（段結束後才入座的）→ 立刻（照舊）
       SettleRounds → CarriedOut → WriteOutcome → 大廳（S1-J6，暫接）
```

- **保留座位的處理**（V3 A 的做法）：同步點只等連著的人，和 S1「保留座位不擋別人」（`Fixtures.cpp:216-219`）同一條規則。
  - `each`：有紀錄的人掉線就不再等他，立刻 `EndRound` → `DepartVacant`；
  - `together`：其他連著的人都好了時一起走。
- **名字**（卡片判）：
  - hold 位元 `HoldKey::ReadyToGo`／`kHoldReadyToGo`，`Components.hpp:170-183` 那一組；
  - Frame → Sim 的欄位 `StepInput::readyToGo`，與 `ready`、`locked` 同一組（`games/object_fps_pvp/include/object_fps_pvp/present/Controls.hpp:79-84`）。
  - 和 `kHoldReady` 一樣，「不是玩家的輸入」：`stale` 與 `locked` 不清它（`ClientWorld.cpp:723-749` 的做法）。

| 代號 | 項目 | 改的檔 | 判定與測試 | 突變（新／改） | 停止條件 |
|---|---|---|---|---|---|
| A1 | 世界端的事實與同步點 | `games/object_fps_pvp/include/object_fps_pvp/world/Components.hpp`（`DepartureRecord`、`HoldKey`）、`world/Fixtures.hpp`、`src/world/Fixtures.cpp`（`DeployGate`、`DeployCutscene`、`ReadDeploy`、`CountDepartures`、登記）、`src/world/PvpWorld.cpp`（`EndLeg`、`HashValue`、`DepartureCodec`、拿掉 `ContentTimelines`）、`world/PvpWorld.hpp`、`world/SceneKinds.hpp`、`src/world/SceneKinds.cpp` | world：`each` 好了之前不結算、好了那一步結算（`[pvp-depart-ready-wait]`）；`together` 一人好了不走、全員好了同一步全員結算（`[pvp-depart-together-ready]`）；有紀錄的保留座位不擋、同步點過時離開（`[pvp-depart-vacant-not-held]`）；`each` 以紀錄計數、結算後再入座重新出發（`[pvp-depart-each-again]` 改寫）；過場 id 不進 digest（`[pvp-depart-cutscene-not-digest]`）；門的過場 id 兩端都在（`[pvp-depart-cutscene-placed]`） | `pvp-depart-endleg-no-ready`（不看好了）；`pvp-depart-together-first-ready`（第一個好了就全員走）；`pvp-depart-vacant-holds`（保留座位也等）；`pvp-depart-each-in-departures`（`each` 也記 `Departures`，取代 `pvp-depart-each-again-ready`）；`pvp-depart-cutscene-in-digest` | Engine 要改；`CountDepartures` 要動 R1 B 以外的行；`SettleRounds`、`WriteOutcome`、`match_main.cpp` 要改；同步點要加時限 |
| A2 | 「好了」的 wire（V1 A） | `present/Controls.hpp`（`StepInput::readyToGo`）、`src/client/ClientWorld.cpp`（`StepInputOf`、`ExchangeOut` 的 `:3494-` 那一處） | 好了只在 next 的群組 complete ∧ 過場結束後才送（`[pvp-depart-ready-sent]`）；鎖住、`stale` 時照送 | `pvp-depart-ready-not-sent`；`pvp-depart-ready-cleared-when-locked` | V1 選 B 時改成 `ClientMessage`，檔換成 `CarriedWire.*`，停止條件同 |
| A3 | Client：好了、預設進度條、單人 | `src/client/DepartureView.cpp`、`DepartureView.hpp`、`include/object_fps_pvp/client/Cutscene.hpp`、`src/client/ClientWorld.cpp`（`ShowLoading`、`LoadingText`、`EndSoloLeg` 的條件、`SnapshotOf`）、`include/object_fps_pvp/client/ClientWorld.hpp`（`ClientView::Departure` 拿掉 `tick`） | 好了＝群組 complete ∧ 過場結束（`[pvp-depart-ready-when]`，兩個條件各缺一個都不好）；過場結束後到離開前是 Loading 頁、不回 Playing（`[pvp-depart-progress-shown]`）；沒有過場時也等群組（`[pvp-depart-without-waits-load]`）；晚到的 Client 從頭播（`[pvp-depart-late-from-start]`）；單人：好了才回單人房（既有 `[pvp-depart-solo-end]` 改條件） | `pvp-depart-ready-ignores-load`；`pvp-depart-ready-ignores-cutscene`；`pvp-depart-loading-page-skipped`；`pvp-depart-solo-never-ends`、`pvp-depart-solo-no-wait` 的 `find` 改到新條件 | 既有 match 開始的 loading（遊戲流程 3.5）的判定要變 → 停 |
| A4 | 測試、突變、文件 | `tests/object_fps_pvp/world/SafehouseTests.cpp`、`tests/object_fps_pvp/client/ClientTests.cpp`、`games/object_fps_pvp/docs/mutations.json`、`scene-format.zh-Hant.md`（`cutscene` 不進 digest、id 錯了是 Client 不播）、`game-flow-declaration.zh-Hant.md:273`、`:280`（等過場長度改成等好了）、dev_log | 第 8.6 節的增刪；第 8.8 節的改判定 | 照 D184 跑相關的 | 估時超過 1.5 倍 → 停 |

- **段別**：上段。根據（`agents/navigator.md`〈上段と下段〉）：
  - 動 wire：hold 位元或新訊息，`DepartureRecord` 的 codec；
  - 動資料形式：scene 的 `deploy`、digest；
  - 推翻已核准的 J4。
- **模型／檔位**：實作者、審查者、驗證者都是 Opus／high（navigator：上段不用小模型；gearbox：實作與 review 是 high）。純淨 Code Review 由主會話照 navigator 排，Fable／high。
- **估時（未量）**：A1 3～5 h、A2 1～1.5 h、A3 3～5 h、A4 3～4 h，合計約 **10～16 h**。另計，不含已做完的第 1～3 步。

### 8.6 第 1～3 步的程式、測試、突變：留、改、拿掉

**程式**

| 東西 | 位置 | 判 |
|---|---|---|
| `EndLeg` 等長度 | `PvpWorld.cpp:1352-1364` | **改**：等好了（第 8.5 節） |
| `DepartureRecord::cutsceneTicks`、`tick` | `Components.hpp:124-135`；`PvpWorld.cpp:108-112`、`:276-283` | **拿掉**（tick 隨 V2） |
| `DeployGate::cutsceneSeconds`；`cutscene` 欄位 | `Fixtures.hpp:64-68`；`Fixtures.cpp:44-48` | `cutsceneSeconds` **拿掉**；`cutscene` **移到** `DeployCutscene`；digest 標記 `deploy/3` → `deploy/1` |
| `ReadDeploy` 讀長度 | `Fixtures.cpp:156-176` | **改**：只讀 id、照舊放進 `scene.timelines` |
| `ContentTimelines`、`KnownTimelines`、`TimelineSeconds`、`TimelineLength`、`SceneTables::timelineSeconds`、`GameContent::timelines` | `PvpWorld.cpp:1707-`、`:1930`；`SceneKinds.hpp:45-61`；`SceneKinds.cpp:17-`；`PvpWorld.hpp:125-126` | **拿掉** |
| `CountDepartures` 的清理段、長度換算 | `Fixtures.cpp:189-204` | **拿掉**（R1 B） |
| 出發規則 `departure`（each／together）、提示 | `DepartureRules.*`、`Rules.*`、`FixtureView.cpp` | **留** |
| `Cutscene` 狀態機（None、Waiting、Playing、Ended、Without） | `include/object_fps_pvp/client/Cutscene.hpp` | **留**；好了由 Ended／Without＋群組算，不加狀態 |
| `RequestCutscenes`、`SeeDeparture`、`SetOffNow`、`StartCutscene`、`SoundCutscene`、`PutCutsceneCamera` | `DepartureView.cpp:65-130`、`:181-` | **留** |
| `BeginCutscene` 的 `Seek` 與「已過長度就 `Skip()`」 | `DepartureView.cpp:141-146` | **拿掉**（V2 A）：從頭播 |
| 跳過的門檻（U1 A）、Space、單人暫停（J11） | `DepartureView.cpp:165-176` | **留** |
| `ExchangeOut` 的 `step.locked`、`StepInputOf` 的鎖 | `ClientWorld.cpp:3500`、`:723-735` | **留**；旁邊加 `readyToGo` |
| `EndSoloLeg` | `ClientWorld.cpp:2417-2425`，登記 `:3322-3324` | **改**條件：`CutsceneOver()` → 好了 |
| HUD 換層、過場中畫自己、相機 | `ClientWorld.cpp:966`、`:1041`、`:1964` | **留** |
| 過場素材隨場景載入（J2） | `TrackReadiness`（`ClientWorld.cpp:1876-`） | **留** |
| `ClientView::Departure::tick` | `ClientWorld.hpp:345-352`；`SnapshotOf` `ClientWorld.cpp:2888` | **拿掉**（隨 V2） |

**world 測試**（`SafehouseTests.cpp`）

| 東西 | 判 |
|---|---|
| `[pvp-depart-shot-digest]`（`:774`、`:783`） | **改**：同一扇門有沒有過場，digest 相同（新標籤 `[pvp-depart-cutscene-not-digest]`） |
| `[pvp-depart-cutscene-named-type]`（`:830`） | **拿掉** |
| `[pvp-depart-shot-length]`（`:846`、`:872`） | **拿掉** |
| `[pvp-depart-shot-wait]`（`:875-878`） | **換成** `[pvp-depart-ready-wait]` |
| `[pvp-depart-vacant-wait]`（`:906-916`） | **換成** `[pvp-depart-vacant-not-held]` |
| `each` 的 `[pvp-depart-each-own-tick]`（`:635-638`） | **改**：拿掉 tick 的比較；留「第二人也出發、兩人都出發後段成立」 |
| `[pvp-depart-each-record]`（`:627-628`） | **改**：比 `gate`，不比 tick |
| `[pvp-depart-each-again]`（`:752-756`） | **改**：不再看 `Departures`，改看「沒有紀錄、不算已出發」 |
| 其他 `each`／`together`／規則的案 | **留**；輸入加「好了」（第 8.8 節） |

**client 測試**（`ClientTests.cpp`）

| 東西 | 判 |
|---|---|
| 對時案 `[pvp-depart-shot-seek]`（`:7141-7148`） | **換成** `[pvp-depart-late-from-start]` |
| 單人的 `[pvp-depart-solo-wait]`、`[pvp-depart-solo-end]`（`:7019-7054`） | **改**條件：等的是好了（過場結束且下一處載好）；不跳過時的幀數上下限照舊 |
| 跳過、相機、鎖、畫自己、商人頁、門的位置等案 | **留** |

**突變**（`games/object_fps_pvp/docs/mutations.json`）

| 判 | 突變 |
|---|---|
| **拿掉** | `pvp-depart-wait-from-now`、`pvp-depart-duration-fixed`、`pvp-depart-not-in-digest`、`pvp-depart-cutscene-any-asset`、`pvp-depart-each-shared-tick`、`pvp-depart-vacant-ended-at-once`、`pvp-depart-each-again-ready`（`find` 在清理段）、`pvp-depart-no-seek` |
| **改 `find`／`expect`** | `pvp-depart-endleg-no-wait` → 成為 `pvp-depart-endleg-no-ready`；`pvp-depart-endleg-record-ignored`（`find` 在 `EndLeg` 的長度條件）；`pvp-depart-solo-never-ends`、`pvp-depart-solo-no-wait`（新條件） |
| **新增** | 第 8.5 節表內各列 |
| **留** | 其餘 `pvp-depart-*`、`pvp-safe-deploy-*` |

**第 5.1 節（U4 A）的影響**：
- 第 2 點：多人案的等待上限，改成「過場播完或跳過＋下一處載完＋餘裕」。**主會話確認的條件（2026-12-06）**：上限寫成明確的幀數——測試專用 timeline 的長度＋下一處載入＋固定餘裕，換算成幀；不可以寫成「等到好了為止」這種沒有上限的等待。理由：「不能晚於應有的時間」在 client 端要有人守，Match 端只有 `[pvp-depart-ready-wait]`。
- 第 4 點：「離開不能晚於應有的時間」原本由 `TicksFor(duration)` 與 `pvp-depart-wait-from-now` 守，兩者都拿掉。改由 `[pvp-depart-ready-wait]`（好了那一步結算）與 `pvp-depart-endleg-no-ready` 守。
- 這兩點改寫主會話已確認（2026-12-06，第 2 點附上面的條件）。

**第 5.2 節（U5 B）的影響**：判定照舊；`together` 的內容複本照舊。S1 的世界案的輸入要多「好了」，見第 8.8 節。

### 8.7 新的待決

#### V1 「好了」走哪一種 wire（卡 #443）

- **A**：`PlayerInput` 多一個 hold 位元 `ReadyToGo`，同 `kHoldReady` 的做法。
  - 每 tick 都帶，重連後自動再送；
  - Match 與 Local World 用同一條路；
  - hold 位元的那一個位元組不變，codec 不變；
  - 是「既有訊息的一個新意思」，不是新的一則。
- **B**：新的 `ClientMessage<ReadyToGo>`，同 `HandInCarried`、`LeaveMatch`。
  - 可靠有序的新一則；
  - 只在連著時送，重連後要產品自己再送；
  - 單人沒有 net，要另一條路。
- **C**：重用 `kHoldReady`。不採：同一個位元會有「遊戲載完了」與「下一處載完、過場結束」兩個意思。
- **推薦 A**。根據：
  - 「好了」是持續的狀態，不是一次的事件；
  - 同步點要的是「現在誰好了」，hold 位元每 tick 都說一次，重連與保留座位不必另寫；
  - 產品已有同一種做法（`StartMatch` 讀 `kHoldReady`）。
  - 使用者原話是「多一則 wire」；A 的形狀是在既有訊息上加一個位元，**和字面不同，所以列出來請使用者定**。

#### V2 U2 B' 的出發 tick（推翻使用者的 U2 B' 的一半）

- **A**：拿掉 tick，晚到、重連的 Client 從頭播，可以在載好後跳過。
- **B**：留 tick，照舊從出發 tick 起算的位置播。
- **推薦 A**。根據：
  - B' 的 tick 是為了「Match 替過場計時，Client 對上 Match」。原則 5 拿掉了這件事，對時就沒有對象；
  - 「過場長度每人相同」：晚到的人從中段播，看到的就短了；
  - 要不要省略，由玩家用跳過自己決定（原則 2）。
- 玩家看得到的差別：重連或晚到的人會從頭看。

#### V3 有紀錄的人掉線（取代 J19、J24 (a)）

- **A**：同步點只等連著的人。
  - `each`：掉線就立刻 `EndRound` → `DepartVacant`；
  - `together`：其他人都好了時一起走。
- **B**：等他回來，不設上限。
- **C**：等到一個秒數上限。
- **推薦 A**。根據：
  - 和 S1「保留座位不擋別人」同一條規則；
  - 和 GameFlow 進場・合作的「按 E 之後掉線＝踢」一致；
  - 出貨的座位規則把座位留到這一局結束（`SeatRules.hpp:9-15`），Match 看 `seats->Taken()` 決定何時結束（`match_main.cpp:400-407`），B 會讓只剩保留座位的 Match 不結束；
  - C 要新的規則值，而時限是合作分支（B3）要定的。
- 玩家看得到的差別：`each` 時，出發後掉線的人不能再回來接著過場。
- 合作的「按 E 之後掉線＝立即踢」「沒好就等他回來」等完整分支在 B3。

#### V4 過場和 World 替換的位置（交 E2，不卡 #443）

- **A**：在舊 World 播，同時預載下一段的素材（a2）。
  - 過場可以綁舊 World 的實體（門）；
  - 新 World 的生成（地圖、暖機）在過場之後，那段只有進度條；
  - 下一段開始時還要一次 `StartMatch` 的同步。
- **B**：在新 World 生成中播（a3）。
  - 過場蓋住整個 loading；
  - 下一段的 `StartMatch`（`kHoldReady`＝載完 ∧ 過場結束）就是「★全員好了」，只有一個同步點；
  - 過場不能綁舊 World 的實體，要自帶內容。
- **C**：常駐的呈現 World 疊在上面畫。Engine 沒有，是新機制（Module 或 `render_world`）。
- **推薦 B，由 E2 定**。根據：
  - 原則 5 的 loading 包含新 World 的生成，只有 B 讓過場和它重疊；
  - B 用既有機制，同步點和遊戲流程 3.5 的 `Waiting` 合一（#414 第 544 行：3.5 的開始條件照舊用在每一段的 `Waiting`）。
- 對 #443 的影響：V1 的位元在 #443 服務「去處在 Match 之外」的路（現在的結算）；E2 若選 B，進場那條改由 `kHoldReady` 承擔，由 E2 判 `ReadyToGo` 留在哪些路上。

### 8.8 改判定的檢證：S1 的世界案的輸入加「好了」（主會話已確認，2026-12-06）

對象：
- `SafehouseTests.cpp` 中經 `GateSession` 的 S1 案（`[pvp-safe-deploy-*]`、`[pvp-safe-deploy-vacant]`、`-left`）；
- 修訂 2 的 `each`、`together` 各案。

改成同步點之後，「全員按了 → 結算」多了「好了」的條件。這幾案的判定不改；輸入改成每個玩家一開始就帶 `ReadyToGo`，所以斷言的那一步與修訂 2 相同。

1. **守的性質**：`together` 一人按了不成立、全員按了才結算；`each` 誰按誰走；保留座位不擋別人；離開對戰的人不算。
2. **放鬆的面**：這幾案的玩家一開始就好了，「好了之前不結算」不由它們守。
3. **收緊的面**：無。
4. **放鬆的性質由誰繼續守**：
   - 新的 `[pvp-depart-ready-wait]`、`[pvp-depart-together-ready]`、`[pvp-depart-vacant-not-held]`；
   - 突變 `pvp-depart-endleg-no-ready`、`pvp-depart-together-first-ready`、`pvp-depart-vacant-holds`。
5. **依據與證據位置**：
   - HANDOFF `v8-arch-gyo2-cutscene-loading-principle`；
   - 證據在主 checkout 的 `build/evidence/v8-arch-gyo2-cutscene-product-deploy-shot/`：輸入改動的 diff、新舊案的測試名、相關突變結果。

### 8.9 停止條件（修訂 3 之後）與戰場的換段

| 條件 | 狀態 |
|---|---|
| 要改 Engine 介面 | **沒有碰到**（第 8.3 節） |
| U2 B' 的「出發 tick 複製」 | **失效**（待決 V2）。「合作全員按了才一起進」照舊 |
| J4（等過場長度） | **失效**（使用者） |
| 計數的行（修訂 2 第 6.4 節「不動」的行） | R1 B 動 `each` 的 `ready` 計數與清理段，屬於使用者的決定。其餘（要算誰、`needed`、成立條件、`LegEnd`）照舊不動，**要動 → 停** |
| Match 的換段流程 | **不動**；同步點之後照 S1-J6。要動 `match_main.cpp`、`ReplaceWorld`、`SettleRounds`、`WriteOutcome` → 停 |
| 動 wire | **動**：`DepartureRecord` 的 codec 變小（`origin/gyo2` 沒有舊格式）；V1 的位元或新訊息 |
| 既有測試的判定要變 | 第 5.1 節第 2、4 點改寫（多人 client 案的上限寫成明確幀數）；第 8.8 節；主會話都已確認（2026-12-06） |
| 同步點要加時限 | V3 A 不加。**實作時發現有等不完的情形 → 停** |
| 估時 | A 約 10～16 h（未量），超過 1.5 倍（24 h）→ 停 |
| `ClientWorld.cpp` 的其他寫者 | 實作前重查 open PR（第 6.3 節的清單是 12-05 的） |

**戰場的換段（從安全屋這一段換到戰場）：不存在。**

- **Match 端**：沒有。
  - `match_main.cpp` 的主迴圈只跑一個 World；
  - 安全屋遠征是一段、`after_last: leave`（`safehouse-phase1-declaration.zh-Hant.md:233` S1-J6、`:89` S3）。
  - #414 修訂 5 已定 D2＝A1：同一個 Match 程序在兩幀之間 `ReplaceWorld`（`research/safehouse-prep-phase-research.zh-Hant.md:145`）。換 World 的 Engine 機制已有：net 的世代、連線保留，`:97-98`、`:336-338`。
  - 缺的是產品這一層：`ExpeditionProgress`、「這一段結束」的 Resource、主迴圈換段（`:419`）。
- **Client 端**：Client 跟著換 World 用同一條連線，已有（`:98`、`:153`）；跟隨 `ServerWorldReplaced`、loading 與 `Waiting` 是 E2 的（`:510`）。
- **由誰補**：S0（`v8-product-safehouse-spike`，換兩次 World 的驗證，`:509`）→ E2（`-expedition-legs`，`:510`）。都在第二期，和正式地圖、#412 一起排（`:445`、`rebuild-batch-plan.zh-Hant.md:120-123`）。
- **批次表的落差**：批次表〈機制層總覽〉寫「Match 換 World 的驗證……未排：#414 D2 未定」（`rebuild-batch-plan.zh-Hant.md:55`、`:73`），和 #414 修訂 5「D2 定案」不一致。本卡不改批次表，交主會話。

### 8.10 B：另開批做的

| 代號 | 項目 | 依賴 | 歸哪一批（提案） | 段別 | 模型／檔位 | 粗估（未量） |
|---|---|---|---|---|---|---|
| B1 | 撤離口接過場：撤離口的資料可指名過場（沒有也可以，原則 4）；同一套「好了」；撤離・生存「自己好了就回」 | 撤離點（S2）、正式地圖 | S2 | 上段（流程） | Opus／high | 4～6 h |
| B2 | 上繳／下發存檔的時機：進場「按 E → 上繳」；撤離・生存「按 E → 立刻寫結算」；撤離・合作「全員撤離 → 結算、下發」 | #404 的存檔、S2、E2、S5 | S2（多人）＋S5（單人） | 上段（存檔時點、協議） | Opus／high | 6～10 h |
| B3 | 合作的等待分支：按 E 之後掉線＝立即踢；★全員按 E 時隊友掉線（全員好了就踢、沒好就等他回來）、隊友還在準備時顯示「等待隊友」並不能操作；撤離・合作的隊友死亡不用等、只剩自己可撤離、掉線判死亡、隊友在探索就等 | 合作模式出貨（U6 A 現在只在測試）、S2 | 合作模式那一批（未開） | 上段（流程、網路） | Opus／high | 6～10 h |
| B4 | 進場的去處改成戰場：同步點之後從 S1-J6 改成換段；V4；Client 跟隨 `ServerWorldReplaced`；`ReadyToGo` 和下一段 `StartMatch` 的關係 | S0、E1、S1、正式地圖 | E2 | 上段（Match 流程、網路） | Opus／high | E2 原估 4～6 h 之外再加 2～4 h |
| B5 | A 中依賴換段的部分：「生存」各自進戰場時，Match 同時有兩段的玩家（修訂 2 第 7 節第 5 點） | E2 | E2 | 上段 | Opus／high | 含在 B4 |

- B 的各項在各自的批寫宣告與判定；本節只記範圍與依賴。
- B4、B5 與 #414 的 A1（全隊同一個 Match 換 World）有張力：生存各自進場時，同一個 Match 要同時有兩段的玩家。E2 設計時要先定。

### 8.11 修訂 3 沒查到、沒驗的

1. 沒跑任何建置、測試、突變；第 8 節全是讀程式與文件。
2. hold 位元在 `stale`、`locked` 下照送：照 `kHoldReady` 的寫法推論（`ClientWorld.cpp:723-749`），沒驗。
3. `EndLeg` 在 Main/Update 讀 `PlayerInput`：讀到的是最後一個套用的 step 的輸入，推論和 `StartMatch`（FixedUpdate）一樣可用，沒驗；必要時移到 FixedUpdate，屬於實作細節。
4. Loading 頁在 `Ended` 之後蓋住過場相機的畫面：`GameReadiness::covered` 是不透明的覆蓋（`ClientWorld.cpp:236`），推論可用，沒在畫面上看。
5. Unity Netcode 的 `GoInGame` RPC 本體沒找到（只看到測試工具的呼叫）；Unreal、Source 的換關本機沒有。
6. 晚到 Client 從頭播時，過場的音效（J12）是否從頭起播：照 `SoundCutscene` 的寫法推論會，沒驗。
7. 批次表與 #414 的 D2 狀態不一致（第 8.9 節）：只比了文字，沒查 HANDOFF 的決定列。
