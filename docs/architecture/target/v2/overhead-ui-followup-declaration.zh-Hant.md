# 頭頂名字的遠處顯示與擊殺時的準心：事前宣告（`v8-arch-gyo2-overhead-ui-followup`）

任務卡，2026-11-30。這一階段只寫事前宣告，交使用者核准；核准前不寫實作程式。作者 Opus 5.5／high。HANDOFF 的來源列是 `v8-arch-gyo2-playtest-1130-findings`。

行號以 `gyo2` f161c640 為準。

---

## 0. 前提與結論先講

### 0.1 使用者的原話（測試包卡，2026-11-30）

> 問題：
> 1）名字顯示，在遠處反而成了一個顯眼的提醒（人物還看不清的時候，就看到碩大的名字了）
> 2）擊中提示（準心）應該在擊殺的時候變成紅色，以讓人知道，這個是擊殺了。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 出處 |
|---|---|
| 頭頂 UI 畫在螢幕空間（HUD camera 1280×720），名字固定大小；被牆、門、靶子擋住時不顯示；敵方玩家與隊友只顯示名字、不顯示血條；靶子（代替怪物）照 Overwatch 交戰中才顯示血條 | #372 宣告（`overhead-ui-declaration.zh-Hant.md`）第 0.2、2.3、3.2、4.3 節；HANDOFF `v8-arch-gyo2-overhead-ui-o1`、`-names-targets`、`-o6-o8` |
| 射擊只在 Match 判（`JudgeShots` 掛 `OnServer`，`PvpWorld.cpp:1229`）；`ShotRecord`、`HitRecord`、`PlayerCombat` 由 Match 複製給 Client；Client 只預測自己的移動與開槍（`MovePlayers`、`UseWeapons`） | `games/object_fps_pvp/src/world/PvpWorld.cpp:1208-1230` |
| 命中標記（準心旁的 X）看自己的 `ShotRecord`：`target != 0` 就出，打到頭用 `head_color` | `ClientWorld.cpp:1069`；`present/HitFeedback.hpp:106-125`；`ui/hit_feedback.json` |
| 聲音模型維持現狀（O9 (a)：「這個聲音現在目前夠用了。沒必要擴大」） | HANDOFF `v8-arch-gyo2-overhead-ui-o9` |
| 使用者原則：玩法數值是資料；Engine 只提供機制；不用臨時做法 | 卡片 brief（主會話轉交） |

### 0.3 會推翻的一條（先講清楚）

#372 第 2.4 節第 3 點、第 8 節卡片自判：「**不設距離上限；名字看得到就顯示**」。理由是使用者 11-27 那句「遠了看不到血條，但是又能看到人，覺得怪怪的」。這次使用者試玩後說名字在遠處太顯眼，所以**名字**改成「看得清人才顯示」。**血條不變**：靶子（怪物）的血條仍照 Overwatch，交戰中就顯示、沒有距離條件（第 1.5 節，卡片自判，可改）。

### 0.4 結論（一段話）

**Engine 不改、協議不改、Match 不改。** 兩件都在 Client 的表現層：

1. **名字**：固定大小照舊，但**依「那個人在畫面上有多高」淡出**（推薦 C，第 1.4 節）：人在畫面上高於 `visible_body_pixels` 時名字全亮，低於 `hidden_body_pixels` 時不顯示，中間線性淡出。用畫面上的大小而不是公尺，是因為使用者說的是「人物還看不清」：看不看得清看的是畫面上的大小，之後加瞄準鏡（FOV 變小）時，遠處的人被放大，名字也跟著出現。門檻放 `ui/overhead.json`。
2. **擊殺**：命中標記在**這一槍讓對方死亡（或讓靶子壞掉）**時改用 `kill.color`（紅）、顯示 `kill.seconds`，放 `ui/hit_feedback.json`。「這一槍是擊殺」由 Client **從 Match 已經複製過來的權威資料推出**（被打的人 `PlayerCombat` 在這一槍的 tick 死亡、`HitRecord` 的 attacker 是自己），不預測、不加 wire 欄位（推薦 K1 (a)，第 2.2 節）。現在的爆頭色就是紅（`head_color [1.0, 0.25, 0.2]`），和擊殺紅撞色，所以爆頭色要換（K2，第 2.5 節）。

---

## 1. 名字在遠處的顯示

### 1.1 現況（照程式核對）

| 項目 | 程式 | 意思 |
|---|---|---|
| 名字的大小 | `ui/overhead.json` 的 `name.text_pixels` 18（HUD 單位，1280×720） | 固定大小，遠近一樣 |
| 名字的透明度 | `ShowOverheads`（`ClientWorld.cpp:1340`）：沒有被擋住、在畫面裡就是 1 | 沒有距離或大小條件（#372 第 4.2 節） |
| 隱藏條件 | `client::PlaceOverhead`（`client/Overhead.cpp:43`）：`NoView`／`Behind`／`OffScreen`／`Occluded` | 被擋住已經不顯示（使用者列的「看不到人時不顯示」已經有） |
| 世界 camera | `kVerticalFov = 1.2F`（約 69°，`ClientWorld.cpp:154`）；far 150 m | 換算見下 |
| 錨點 | 玩家＝頭的判定形狀中心＋0.35 m（`TagPlayerOverheads`，`:1253`）；靶子＝頂面中心＋0.35 m（`TagTargetOverheads`，`:1283`） | 只有頂端一個點，沒有「底」 |

**為什麼遠處顯眼（算給你看）**：HUD 高 720、垂直 FOV 1.2 rad → 焦距 ≈ 360 / tan(0.6) ≈ 526 HUD 單位。一個人從腳到頭約 1.6 m，在畫面上的高度 ≈ 526 × 1.6 / d：

| 距離 | 人在畫面上的高度 | 名字（字高 18） |
|---|---|---|
| 15 m | ≈ 56 | 比人矮很多 |
| 30 m | ≈ 28 | 人的 2/3 |
| 50 m | ≈ 17 | **和人一樣高** |
| 100 m | ≈ 8 | **人的兩倍高**，寬度可能是人的十倍 |

名字是白色、固定大小，人越遠越小，名字就越比人顯眼。這就是「人物還看不清的時候，就看到碩大的名字」。

### 1.2 選項

前提：**作者能處理的**（遊戲層的表現規則與資料）。Engine 已有的機制（`WorldToViewport`、`ViewportToWorld2d`、HUD 的 `Sprite`）都夠用。

| # | 做法 | 好處 | 壞處 |
|---|---|---|---|
| **A** | **隨距離縮小**：字的大小 × `clamp(參考距離 / d, 最小比例, 1)` | 遠處的名字變小，接近世界空間的感覺 | 縮到幾個像素的字讀不出來，變成一團白點，仍然是「那裡有人」的提示；文字圖縮放會糊；最小比例以下還是要另外決定隱藏 |
| **B** | **固定大小，超過一定距離（公尺）淡出**：`fade_start_metres` 內全亮、到 `fade_end_metres` 為 0 | 最簡單；常見（下表 Hell Let Loose 的名牌距離設定） | 看的是公尺而不是「看不看得清」：之後加瞄準鏡（FOV 變小）時，放大了看得清的人反而沒有名字；換解析度或 FOV 時門檻要重調 |
| **C** | **固定大小，依那個人在畫面上的高度淡出**：人在畫面上 ≥ `visible_body_pixels` 全亮、≤ `hidden_body_pixels` 為 0、中間線性 | 直接對應使用者的話「人物還看不清」：看得清人才有名字；FOV、瞄準鏡、之後的大型怪物（畫面上大，遠一點也顯示）都自然對；Bevy 自己就用 `world_to_viewport` 算「錨點在畫面上多大」（下表） | 每個名牌多一次 `WorldToViewport`（底的那一點）；要給每個對象一個「底」（玩家＝腳、靶子＝底面） |
| **D** | **只在準心對到時才顯示**（CS 的 `hud_showtargetid`、Battlefield 的標記一派） | 名字最不打擾；瞄準時才知道是誰 | 要每幀對判定形狀打一條選取射線；看著人但沒瞄準時沒有名字，近處的隊友也沒有名字（使用者 11-27 定「隊友也要顯示名字」）；和 #372 2.4 第 4 點「不取瞄準時顯示」相反 |
| **E** | **組合 C＋D**：平常照 C；準心對到的那一個人不管多遠都顯示 | 遠處的人想知道是誰時，瞄過去就看得到 | D 的選取射線成本與實作都要加；遠處瞄到才出名字，在 PvP 等於「準心碰到人就出提示」，又回到顯眼的提醒（只是改成瞄到時） |

「看不到人（被擋住）時不顯示」不列成選項：#372 已經做了（`Occluded`，擋物＝地圖的牆＋門＋靶子）。上面五個都保留它。

### 1.3 別家怎麼做

查證等級：**源碼**（本機 `~/Code/GitHome`）、**△**（二手資料：第三方指令說明、論壇、新聞）、**未確認**（憑記憶，沒找到出處）。

| 誰 | 做法 | 查證 |
|---|---|---|
| Bevy（主參考，`bevy` 6a911653f） | camera controller 的錨點指示圖示：對錨點和「錨點往右 1 單位」各做一次 `world_to_viewport`，用兩點在畫面上的距離算出比例，讓圖示保持固定像素大小（`crates/bevy_camera_controller/src/pan_orbit_camera/extensions/anchor_indicator.rs:61-71`） | **源碼**。這是 C 的做法：用畫面上的大小決定怎麼畫 |
| Bevy `VisibilityRange` | 依和 camera 的距離決定顯示，`start_margin`、`end_margin` 兩段做淡入淡出（`crates/bevy_camera/src/visibility/range.rs:80-96`） | **源碼**。這是 B 的機制（公尺），給 3D 物件做 LOD 用；名牌在 HUD 的 2D 層，不能直接套 |
| Godot `GeometryInstance3D` | `visibility_range_begin`／`_end`＋margin，`VISIBILITY_RANGE_FADE_SELF` 淡出（`scene/3d/visual_instance_3d.h:118-131`） | **源碼**（`godot` 94fc09c）。同 B |
| Counter-Strike 2／CS:GO | `hud_showtargetid`：準心對到敵人時顯示名字，預設開；Danger Zone 另有「在多遠內才顯示」的 `sv_dz_show_enemy_name_scope_range` | △（<https://totalcsgo.com/commands/hudshowtargetid>、<https://totalcsgo.com/commands/svdzshowenemynamescoperange>）。D 的一派 |
| Battlefield 6 | 標記（spotting）要用準心對準，有距離與角度限制，看不見時標記消失；頭頂的標記幾秒內淡出 | △（<https://www.gamesradar.com/games/battlefield/battlefield-6-spot-spotting>）。D 的一派；名牌本身的距離數字沒查到 |
| Hell Let Loose | 友軍名牌有「顯示距離」的設定，玩家說預設約 200 m | △（Steam 討論 <https://steamcommunity.com/app/686810/discussions/0/3606765810634310791>）。B 的一派 |
| Overwatch | 隊友頭上有名字、敵人沒有 | **未確認**（憑記憶；#372 第 2.4 節已標） |
| Valorant、PUBG、塔科夫 | 敵人頭上沒有名字；PUBG、Valorant 隊友有；塔科夫都沒有 | **未確認**（憑記憶） |

**看到的共通點**：寫實射擊多半根本不給敵人名字；給的話，靠「瞄到」（D）或「距離」（B）收斂。用畫面上的大小（C）決定名牌的，在別家遊戲裡沒查到直接的例子；C 取的是 Bevy 引擎自己的做法（用畫面上的大小決定畫法），用來實現使用者說的「看得清人」。

### 1.4 推薦：**C**（依畫面上的高度淡出）

理由：

1. 使用者的問題是「人還看不清，名字先看到」。B 用公尺近似「看不看得清」，C 直接量它。兩者在現在（FOV 固定、沒有瞄準鏡）效果接近；差在之後：FOV 設定、瞄準鏡、大型怪物，B 都得另加規則，C 不用（不用之後再補，`gyo2-mechanism-not-conservative`）。
2. 不選 A：縮小的字還是在那裡，遠處仍是一個「那裡有人」的提醒，只是變小。
3. 不選 D／E：違反「隊友也要顯示名字」的使用者決定（近處的隊友沒瞄就沒名字），又要每幀選取射線；E 的「瞄到才出」在 PvP 仍是提醒。
4. 不加 Engine 機制：`WorldToViewport` 已有，只多算一個點。

**初始值**（資料，試玩再調）：`visible_body_pixels` 36（約 23 m）、`hidden_body_pixels` 18（約 47 m）。在 47 m 外人和名字一樣高的時候名字已經完全不見；23 m 內照現在全亮。`pvp_arena` 的尺寸裡，近距離交戰照舊看得到名字。

### 1.5 做法（C）

**資料**：`ui/overhead.json` 升到 `version` 2，`name` 加兩欄：

```json
"name": { "text_pixels": 18, "color": [1.0, 1.0, 1.0], "visible_body_pixels": 36, "hidden_body_pixels": 18 }
```

讀取錯誤（照 `ParseOverheadSettings` 的既有寫法，說哪一欄）：缺欄、不是數字、負數、`visible_body_pixels` 不大於 `hidden_body_pixels`。單位是 HUD 單位（和 `text_pixels` 同一個尺，1280×720）。

**`Overhead` 多一個點**：`base`（世界座標，被標示那個東西的底）。

| 來源 System | `anchor`（照舊） | `base`（新） |
|---|---|---|
| `TagPlayerOverheads` | 頭的中心＋`head_clearance_metres` | 頭的中心往下到腳（`PlayerBody::feet` 經 Frame 的姿勢；蹲下、倒地時跟著變矮） |
| `TagTargetOverheads` | 頂面中心＋`head_clearance_metres` | 底面中心（scene 的 `at`） |

**畫面上的高度**：`ShowOverheads` 對 `base` 與「頂」（`anchor` 減掉 clearance；或由來源 System 直接給 `top`，實作時照程式選一個寫法，不改意思）各做 `WorldToViewport`→`ViewportToWorld2d`，取兩點在 HUD 上的距離。`base` 換不出來（在鏡頭後面、比 near 近）時，**名字照全亮**：只有那個東西非常近、下半已經在鏡頭外時才會這樣，不做投影的近似。用 N3 釘住這一條。

**純函式**：`present::NameAlpha(bodyPixels, settings)`：≥ visible → 1；≤ hidden → 0；中間線性。

**套用範圍（卡片自判，可改）**：

| 對象 | 名字 | 血條 |
|---|---|---|
| 敵方玩家、隊友 | 照 C 淡出 | 沒有（照舊） |
| 靶子（怪物的代替） | 照 C 淡出（同一套規則：行為統一） | **照舊**：`engaged`／`always` 的方針，不看距離（0.3 節） |

靶子的名字只有 `always` 的大靶子有（「大きな的」1.2×2.4 m），它在畫面上比人高，同距離下比人晚消失，這是 C 想要的（大東西遠一點也看得清）。

**和既有的關係**：名字的 alpha 是 0 時不擺名字的 `Sprite`；血條照舊（名字與血條本來就是兩個部件，`OverheadPart`）。被擋住的判斷順序不變（先便宜的，最後射線）：名字 alpha 0、血條 alpha 0 時不打遮蔽射線（#372 第 4.2 節的規則照舊）。

---

## 2. 擊殺時準心變紅

### 2.1 現況（照程式核對）

| 項目 | 程式 | 意思 |
|---|---|---|
| 誰判打中 | `JudgeShots`（`PvpWorld.cpp:472-544`），只在 Match 跑（`OnServer`，`:1229`）；單人（Local World）也跑 | Client 不判射擊，**沒有預測**射擊結果 |
| 擊殺在哪裡發生 | `JudgeShots` 扣血後 `hp == 0` 就 `Die(...)`（`:539`）：`life = Dead`、`lifeTick = now`（`:405-410`） | Match 知道「這一槍殺了」，但沒寫進 `ShotRecord` |
| `ShotRecord` | `tick`、`kind`、`target`、`part`、`damage`、`distance`（`world/Components.hpp:79-90`）；沒有「擊殺」欄 | |
| 被打的人的紀錄 | `HitRecord{tick, hits, attacker, part}`（`Components.hpp:92-100`）；每一槍打到就寫 `attacker = shooter`、`tick = now` | 被殺那一槍的 `attacker` 就是兇手 |
| 複製 | `PlayerBody`、`PlayerCombat`、`ShotRecord`、`HitRecord`、`Owner` 都複製（`PvpWorld.cpp:1210-1214`）；值是「每個實體整份」分段送、不可靠（`engine/net/include/engine/net/Replication.hpp:16-23`） | **自己的 `ShotRecord` 和被打者的 `PlayerCombat` 可能不在同一幀到** |
| 命中標記 | `HitMarker::Observe(shotTick, hit, head, now)`（`present/HitFeedback.cpp:151`）；`ShowHud` 每幀呼叫（`ClientWorld.cpp:1069`）；`seconds` 0.25 | |
| 靶子 | `DamageTargets` 扣血、`ResetTargets` 在 `hp` 到 0 時記 `brokenTick = now`（#372 第 3.5 節）；`TargetState` 複製 | 靶子「壞掉」的 tick 就是那一槍的 tick |
| 爆頭色 | `hit_marker.head_color [1.0, 0.25, 0.2]`（紅），2026-11-26 卡片照「類似 COD」選的（`v8-product-pvp-playtest-fixes` C，ca0c565c） | **已經是紅**，和擊殺紅撞色 |

### 2.2 「這一槍是擊殺」從哪裡得知（K1）

| # | 做法 | 協議 | 和回滾、權威的關係 |
|---|---|---|---|
| **(a)** | **Client 從已經複製過來的權威資料推**：自己的 `ShotRecord`（`tick = T`、`target = X`）之外，看 X 的狀態：玩家＝`PlayerCombat.life == Dead`、`lifeTick == T`，而且 `HitRecord.tick == T`、`attacker == 自己`；靶子＝`TargetState.brokenTick == T` | **不改** | 三份都是 Match 寫的權威值，Client 只讀；Client 不預測射擊，所以**不會有要收回的擊殺**；延遲和現在的命中標記一樣（一個來回＋套用） |
| (b) | `ShotRecord` 加一欄 `killed`（Match 的 `JudgeShots` 寫），Codec 2 → 3 | **改**（wire 與 protocol hash；I1 #390 也要升 `PlayerCombat` 的 Codec） | 也是權威；和自己的 `ShotRecord` 同時到，不用等別人的資料 |
| (c) | Client 自己預測（Client 也打射線判死活） | 不改 | Client 沒有對手姿勢的 lag compensation，會判錯；判錯要收回「紅」，比沒有更糟。別家也不這樣做（2.4） |

**推薦 (a)**。理由：

1. 不改協議、不改 Match：這張卡是 Client 表現層（下段），brief 說「需要改協議就停下回報」；(a) 證明不需要。
2. 「誰殺的」Match 已經寫在 `HitRecord.attacker`；同一個 tick 兩個人打同一個人時，`JudgeShots` 照 EntityId 順序判，**第一個把血打到 0 的人**之後，對方已經不是 `Alive`，後面的人的射線不再算它（`PvpWorld.cpp:497`），所以 `HitRecord.attacker` 就是唯一的兇手。只看「自己的 `ShotRecord.target` 死了」會讓同一步也打中、但沒殺的人也看到紅，所以 `attacker == 自己` 這一條是必要的。
3. (b) 語意比較直接（Match 說「殺了」），但為了一個表現換協議，而且 I1 #390 正在改同一批 Codec；(a) 夠用時不改 wire。若使用者偏好 (b)：它是上段（協議），這張卡照 brief 停下回報，另排。

**(a) 要處理的兩件事**：

- **不同時到**：自己的 `ShotRecord` 先到、被打者的死亡晚一兩幀到（或反過來）。做法：命中標記記住「它在顯示的那一槍的 tick 與 target」，**每一幀**都再看一次 X 是否在 T 死亡且兇手是自己；在那一槍的標記還沒消失（`hit_marker.seconds`）、而且還沒有更新的一槍之前確認到，就轉成擊殺（從確認那一刻起顯示 `kill.seconds`）。之後才到的確認不顯示（晚到的紅會讓人以為是下一槍）。區網的延遲遠小於 0.25 秒；網路更差時要不要放寬，試玩後再看（第 6 節）。
- **靶子的歸屬**：`TargetState` 沒有記「誰打壞的」。同一個 tick 兩個人都打中同一個靶子、靶子壞了，兩個人都會看到紅。靶子只在 `sandbox` 測試用，**這次接受**（寫進第 6 節）；怪物那張卡要在怪物的狀態裡記兇手時再處理（怪物的扣血是那一組自己的事，#372 O8 (a′)）。

### 2.3 和回滾、權威判定的關係（K1 (a)）

- **權威**：「死了沒」「誰殺的」都由 Match 判，Client 不判。這張卡不新增任何決策資料，權威 digest 不變。
- **回滾**：Client 的回滾只重算自己的移動與開槍（`MovePlayers`、`UseWeapons`）；`ShotRecord`、別人的 `PlayerCombat`、`HitRecord`、`TargetState` 是收到的權威值，不會被回滾改寫。自己的 `ShotRecord` 也不被 Client 寫（`Components.hpp:79` 註解：written only at the Match）。所以擊殺標記沒有「預測錯了要收回」的情形。
- **延遲**：開槍聲是預測的（按下就響），命中與擊殺標記都要等 Match，晚一個來回。這和現在的命中標記一樣，不在這張卡改。
- **單人**：Local World 也跑 `JudgeShots`，同一份資料，同一條規則。

### 2.4 別家的擊殺提示

| 誰 | 做法 | 查證 |
|---|---|---|
| lightyear `fps` 範例（`lightyear` 736e1695） | 命中由 server 判（lag compensation，`examples/fps/src/server.rs:117-118` `compute_hit_lag_compensation`），計分 `Score` 是複製的 component（`src/protocol.rs:30-32`、`:116`）；Client 只做「本地看起來打到了就把子彈藏起來」的純表現（`src/renderer.rs:238-239` `hide_interpolated_bullets_after_local_hit`），不判分 | **源碼**。和 (a) 同一個分工：結果看 server，Client 只做表現 |
| Call of Duty | 命中標記（X）因 COD4 而普及；Black Ops Cold War／Warzone 的已知問題清單把「hit marker」和「kill marker」分開列，表示擊殺有自己的標記 | △（PC Gamer <https://www.pcgamer.com/games/fps/hit-markers-are-an-fps-crutch/>；Dot Esports 引 Trello <https://dotesports.com/call-of-duty/news/raven-software-says-its-aware-of-call-of-duty-warzone-hitmarker-bug>）。「擊殺時 X 變紅」本身**未確認**（憑記憶） |
| Battlefield | 有「命中標記」和「擊殺標記（紅骷髏）」兩種；玩家要求把紅骷髏加回來，和紅色的命中標記分開；設定裡有「normal kill（soft red）」的命中標記選項 | △（EA 論壇轉錄 <https://devtrackers.gg/battlefieldv/p/deff7ffe-dice-can-we-add-the-red-skull-indicator-back-in>） |
| Apex Legends | 擊殺時準心旁出骷髏圖示 | **未確認**（憑記憶） |
| CS2、Valorant、塔科夫 | CS2 與 Valorant 沒有準心命中標記，擊殺靠擊殺列表與音效；塔科夫什麼都沒有 | **未確認**（憑記憶） |

**取用的**：擊殺和命中是不同的提示（COD、Battlefield，△）；結果只看權威（lightyear 源碼）。使用者指定的形式是「準心變紅」，所以用同一個 X 換顏色（＋自己的秒數），不加骷髏圖示。

### 2.5 爆頭色和擊殺紅撞色（K2）

現在爆頭的 X 是紅色。擊殺也紅的話，「紅＝擊殺」就不成立（爆頭沒殺也是紅）。

| # | 做法 | 結果 |
|---|---|---|
| **(a)** | **擊殺紅；爆頭改成別的顏色**（推薦黃 `[1.0, 0.85, 0.2]`） | 白＝打中、黃＝爆頭、紅＝擊殺，三種一眼分得開。只改資料（`head_color` 的值） |
| (b) | 擊殺紅；爆頭也維持紅，擊殺只靠秒數長一點來分 | 改最少，但「紅＝擊殺」不成立，使用者的話（「以讓人知道，這個是擊殺了」）達不到 |
| (c) | 擊殺紅；爆頭不另外上色（回到白） | 少一種資訊（打到頭的回饋），#372 之前的 playtest 修正（11-26，C）會退回去 |

**推薦 (a)**。黃色是卡片選的值，不是查到的慣例（憑記憶：有些射擊遊戲爆頭用黃，**未確認**），試玩後再調；是資料，不用改程式。

**擊殺又打到頭**：顯示擊殺紅（擊殺優先；「這一槍殺了」比「打到哪」重要）。卡片自判，可改。

### 2.6 資料：`ui/hit_feedback.json` 升到 `version` 3

```json
"hit_marker": { "gap_pixels": 6, "length_pixels": 9, "thickness_pixels": 2, "color": [1.0, 1.0, 1.0],
                "head_color": [1.0, 0.85, 0.2], "seconds": 0.25,
                "kill": { "color": [1.0, 0.15, 0.1], "seconds": 0.6 } }
```

- `kill.color`：擊殺時 X 的顏色。`kill.seconds`：從確認擊殺起顯示多久（比一般命中長，讓人看得到；0.6 秒是卡片的初始值）。
- 讀取錯誤照既有的寫法（`ParseHitFeedbackSettings`，說哪一欄）：缺欄、顏色不是 0～1 的三個數、秒數不是正數。
- 大小不變（使用者只說顏色）。之後要放大、加骷髏，加欄位就好。

### 2.7 做法（K1 (a)、K2 (a)）

| 名字 | 在哪 | 做什麼 |
|---|---|---|
| `present::HitMarker` | `present/HitFeedback.hpp/.cpp` | `Observe` 照舊；加 `ConfirmKill(shotTick, now)`：`shotTick` 是現在顯示的那一槍、標記還沒消失、還沒確認過 → 轉成擊殺、從 `now` 起算 `kill.seconds`。`Sample` 多回傳 `kill`（`HitMarkerSample{alpha, head, kill}`） |
| `client::KilledBy`（純函式） | `client/`（讀 `world` 的型別） | 輸入：自己的實體、`ShotRecord`、`target` 的 `PlayerCombat`／`HitRecord`（玩家）或 `TargetState`（靶子），沒有就給空。回答「這一槍是不是自己的擊殺」（2.2 的規則） |
| `ShowHud` | `ClientWorld.cpp:1028` | 每幀：`Observe` 之後，對自己的 `ShotRecord` 呼叫 `KilledBy`，是就 `ConfirmKill`；靶子的 `TargetState` 從 Frame 的靶子實體讀（#372：Frame 的靶子就是同號實體） |
| `HitMarkerShape` | `ClientWorld.cpp:503` | 顏色：`kill` → `kill.color`；否則 `head` → `head_color`；否則 `color` |

`ShowHud` 現在只 query 玩家（`Owner`、`PlayerBody`、`PlayerCombat`、`HitRecord`、`ShotRecord`）；`target` 是靶子時要多一個 `TargetState` 的 query。

---

## 3. 外部可驗的測試

| # | 測試 | 判定 | 在哪 |
|---|---|---|---|
| N1 | `NameAlpha`：≥ visible → 1；≤ hidden → 0；正中間 → 0.5；visible、hidden 從讀到的設定來 | 相等 | `tests/object_fps_pvp/OverheadTests.cpp`（logic，cpu） |
| N2 | `ui/overhead.json` v2：缺 `visible_body_pixels`／`hidden_body_pixels`、負數、visible ≤ hidden、`version` 1 → 讀取失敗並說哪一欄 | 錯誤訊息相符 | 同上 |
| N3 | 畫面上的高度：正前方 d 公尺、高 h 的東西 → 526×h/d 附近（由 FOV 手算）；距離加倍 → 高度減半；`base` 在鏡頭後面 → 名字全亮 | 誤差 < 0.5 HUD 單位 | `tests/object_fps_pvp/client/OverheadTests.cpp`（cpu） |
| N4 | Client 整合（`ClientTests.cpp` 的 `Setup`）：對手在近處 → 名字 alpha 1；移到人的高度低於 `hidden_body_pixels` 的距離 → 沒有名字；兩個門檻中間 → 0 < alpha < 1。距離由測試照讀到的設定與 FOV 算，不寫死門檻 | 相符 | `object_fps_pvp.client.*`（cpu） |
| N5 | 靶子：`always` 的大靶子在遠處 → 名字淡掉、血條照舊在；`engaged` 的靶子被打中後在遠處 → 血條照舊出現 | 相符 | 同上 |
| K1 | `HitMarker`：命中後同一槍 `ConfirmKill` → `kill`、秒數＝`kill.seconds`；確認舊的一槍 → 不變；有更新的一槍之後確認舊的 → 不變；標記消失後才確認 → 不顯示；第一次看到的紀錄（加入、換畫面）即使是擊殺也不顯示（照現有規則） | 相符 | `tests/object_fps_pvp/HitFeedbackTests.cpp`（cpu） |
| K2 | `KilledBy`：被打者 `Dead`＋`lifeTick == T`＋`HitRecord{tick T, attacker 自己}` → 是；`attacker` 是別人（同一步別人補刀）→ 否；在 T 之後才死（例：跌落）→ 否；`Miss`、`World` 打到牆 → 否；靶子 `brokenTick == T` → 是；更早就壞了 → 否 | 相符 | `tests/object_fps_pvp/client/`（cpu） |
| K3 | Client 整合：Match 端把對手的血設到一槍會死，自己開槍 → X 是 `kill.color`；不會死的一槍 → `color`；不會死的爆頭 → `head_color`；擊殺且爆頭 → `kill.color`；被打者的死亡比 `ShotRecord` 晚幾幀才套用 → 仍轉成擊殺（在標記的秒數內）；`sandbox` 把靶子打壞的那一槍 → `kill.color` | 相符 | 同上 |
| K4 | `ui/hit_feedback.json` v3：缺 `kill`、`kill.color` 範圍外、`kill.seconds` 不是正數、`version` 2 → 讀取失敗並說哪一欄 | 錯誤訊息相符 | `HitFeedbackTests.cpp` |

- **不跑 A/B**：這張卡不改 `world/`、`sim/`、Match 的 System 與複製的型別；權威 digest 沒有理由變。驗法：PR 的 diff 不碰 `games/object_fps_pvp/src/world/`、`include/object_fps_pvp/world/`、`include/object_fps_pvp/sim/`（第 5 步審查時確認；碰到了就停下，第 5 節）。
- **既有測試的判定**：`[pvp-hit-marker]`、`[pvp-hit-marker-head]`（`ClientTests.cpp:896-939`）的期望色是從讀到的設定取，`head_color` 換值不用改測試；那個測試直接寫 `ShotRecord`、對手沒死，不會變成擊殺。#372 的 C1～C5 若有對手站在 `hidden_body_pixels` 以外的距離、而斷言「有名字」的，判定會變：照「改判定的檢證」寫明守的性質（名牌的位置與隱藏條件）、緩的面（遠處的名字）、緊的面（新的 N4）、證據位置，交使用者看過才改。實作第一步先跑一次列出來。
- 實機（字淡出的距離、紅與黃好不好分、0.6 秒夠不夠）：交使用者 playtest。CI 沒有 GPU 的畫面比對。

### 3.1 突變（D184：新的，find 在改動範圍裡）

預定的方向（id `pvp-overhead-name-*`、`pvp-kill-*`，實際在各步定）：

- `NameAlpha` 方向反了（近的淡、遠的亮）；visible／hidden 對調；淡出不線性（直接 0/1）。
- 畫面上的高度用 `anchor` 而不是 `base`（高度恆為 clearance）；`base` 在鏡頭後面時隱藏名字。
- 血條也套用名字的淡出（靶子的血條遠處消失）。
- `KilledBy` 不看 `attacker`（補刀的人也紅）；不看 `lifeTick == T`（之後跌死也算）；靶子不看 `brokenTick == T`。
- `ConfirmKill` 接受舊的一槍；標記消失後仍接受；`Sample` 不回傳 `kill`（顏色永遠是一般色）。
- `HitMarkerShape` 爆頭優先於擊殺。
- 讀取：`kill` 缺了不報錯（用預設）；`hidden ≥ visible` 不報錯。

---

## 4. 分批

一條線、一個 PR（這個 draft PR 之後接著放實作）。

```
v8-arch-gyo2-overhead-ui-followup（一個 PR，開向 gyo2）
├─ 第 1 步｜Opus/high  ｜上段｜名字：NameAlpha、overhead.json v2、Overhead.base、ShowOverheads；N1～N5
├─ 第 2 步｜Opus/high  ｜上段｜擊殺：HitMarker.ConfirmKill、KilledBy、ShowHud、hit_feedback.json v3、head_color；K1～K4
└─ 第 3 步｜Opus/medium｜下段｜突變、設計審查、純淨 Code Review、dev_log
```

| 步 | 內容 | 上段／下段（根據） | 實作者 | 審查者 | 檢驗者 |
|---|---|---|---|---|---|
| 1 | 第 1.5 節 | **上段**：`ui/overhead.json` 的格式升版本（navigator 的「資料形式」）。brief 把這張卡定為下段（Client 表現層）；表現檔只有 Client 讀、不進比對值，但照 navigator 判不準時算上段。模型與檔位兩種判法都是 Opus／high，結果相同 | Opus／high | Opus／high（第 3 步一起） | Opus／high |
| 2 | 第 2.6、2.7 節 | **上段**：`ui/hit_feedback.json` 升版本（同上）。讀權威資料但不改它 | Opus／high | Opus／high | Opus／high |
| 3 | 第 3.1 節的突變；設計審查（Opus／high，唯讀，報告放主 checkout `build/evidence/gyo2-overhead-ui-followup/`）；純淨 Code Review（Fable／high，只給 git 範圍）；dev_log | 下段（執行與紀錄）；檢驗上段的成果，不用小模型 | Opus／medium | — | Opus／medium |

- 模型都不超過主會話（Opus）；Fable 只在純淨 Code Review（navigator）。
- **時間**：第 1 步約半天，第 2 步約半天，第 3 步約半天。超過 1.5 倍就停下回報。
- 兩件互不依賴，但都改 `ClientWorld.cpp`（`ShowOverheads` 與 `ShowHud`），所以同一個寫者依序做，不拆兩張卡。

---

## 5. 停止條件（停下回報主會話）

1. 實作時發現擊殺必須改 `ShotRecord`、Codec、wire 或 Match 的 System（K1 (a) 走不通）。
2. K3 的「死亡晚到」在 Client 測試裡穩定超過 `hit_marker.seconds`（等於 (a) 在實際延遲下常常不紅）。
3. 第 3 節「既有測試的判定」列出來的要改的斷言，超過 #372 的 C 系列以外（例：碰到核心 PvP 腳本或 world 測試）。
4. 開工時 I1 #390 已合併，且 `PlayerCombat` 的 `life`／`lifeTick` 或 `HitRecord` 被搬走或改意思（現在的 I1 宣告保留它們，見第 6 節）。
5. 時間超過估計 1.5 倍。

---

## 6. 和目前開著的 PR 的關係（2026-11-30 核對）

| PR | 狀態 | 改到的檔（這張卡會碰的） | 會不會撞 |
|---|---|---|---|
| I1 #390（`v8-arch-gyo2-inventory-i1`，bcab3b9c） | 宣告，未實作 | 宣告預定改 `ClientWorld.cpp` 的 HUD 彈藥（`ShowHud` 附近，宣告第 3.6 節）、`PlayerCombat` 拆欄（**保留** `hp`、`life`、`lives`、`lifeTick`、`respawnTick`、`lastShotTick`、`shots`，宣告 `:242`）、`ShotRecord`／`HitRecord` 照舊 | **同一個函式 `ShowHud`、不同行**：機械性衝突的機會。擊殺要讀的 `life`、`lifeTick`、`HitRecord.attacker` 都留著，意思不變。後合併的那一邊 fetch＋merge 解 |
| 換槍 #384（`v8-arch-gyo2-weapon-switch`，2132e237） | 宣告（3 個檔：宣告、`porting-inventory`、`SOURCES`） | 宣告預定改 `ClientWorld.cpp` 的 viewmodel（`ViewmodelClipAt`、`LoadViewmodel`） | 同檔不同函式，不撞意思 |
| 揮拳 #397（`v8-arch-gyo2-unarmed-punch`，8368330e） | 宣告（1 個檔） | 宣告：揮拳就是一槍，`ShotRecord`、`HitRecord`、命中標記**原樣**（宣告 `:210`、DI-UP-2）；改 `ClientWorld.cpp` 的開槍聲、輸入、viewmodel | **語意上相容**：揮拳打死人也走 `JudgeShots` → `Die`，擊殺標記自動適用，不用另外做。同檔不同函式 |
| B4 #396（`v8-arch-gyo2-render-b4`，4beef9bd） | 實作中（64 個檔） | 沒有 `games/object_fps_pvp` 的檔 | 不撞 |
| asset 處理 #399（`v8-arch-gyo2-asset-processing`，bb56ea64） | 實作（30 個檔） | `games/object_fps_pvp` 只有 `docs/object_fps_pvp/assets.zh-Hant.md`；不碰 `assets/object_fps_pvp/ui/` | 不撞（若它之後把 `ui/*.json` 納入處理流程，兩個 json 的新欄位照它的規則跟著放） |
| net #393（`v8-arch-gyo2-net-relationship`，0ad649b2） | 實作（16 個檔） | Engine 的 net 與文件，不碰 Object_PvP | 不撞；這張卡不改 wire |

---

## 7. 要使用者決定的點

| # | 問題 | 選項 | 推薦 |
|---|---|---|---|
| **N** | 名字在遠處怎麼顯示（第 1.2 節） | **A** 隨距離縮小／**B** 固定大小、超過公尺數淡出／**C** 固定大小、依人在畫面上的高度淡出／**D** 只在準心對到時顯示／**E** C＋D | **C**：直接量「看不看得清人」；FOV、瞄準鏡、大型怪物不用另加規則；不違反「隊友也顯示名字」。初始門檻 36／18 HUD 單位（約 23 m 全亮、47 m 消失），是資料、試玩再調 |
| **K1** | 「這一槍是擊殺」從哪裡得知（第 2.2 節） | **(a)** Client 讀已複製的權威資料推（不改協議）／**(b)** `ShotRecord` 加 `killed`（改協議，上段，這張卡停下另排）／**(c)** Client 預測 | **(a)**：不改協議與 Match；Client 不預測射擊，所以不會有要收回的紅；兇手照 `HitRecord.attacker`，同一步補刀不會兩個人都紅 |
| **K2** | 爆頭色已經是紅，和擊殺撞色（第 2.5 節） | **(a)** 擊殺紅、爆頭改黃／**(b)** 都紅、擊殺只靠秒數分／**(c)** 擊殺紅、爆頭回到白 | **(a)**：白＝打中、黃＝爆頭、紅＝擊殺；只改資料 |

卡片自己判的（不是決策點，列出來讓你知道；要改就說）：

- 名字的淡出也用在靶子的名字；**血條不看距離**（照 Overwatch 的交戰中顯示，第 1.5 節、0.3 節）。
- 被擋住就不顯示，#372 已做，照舊。
- 打壞靶子算擊殺（靶子是怪物的代替）；同一步兩人打壞同一個靶子時兩人都紅，這次接受（第 2.2 節）。
- 擊殺又爆頭 → 擊殺紅（第 2.5 節）。
- 擊殺用同一個 X 換顏色＋自己的秒數（`kill.seconds` 0.6），不加骷髏、不放大、**不加擊殺音效**（O9 的「聲音維持現狀」）。
- 晚於標記秒數才到的擊殺確認不顯示（第 2.2 節）。
- `hit_feedback.json`、`overhead.json` 升版本，舊版讀取失敗（照既有寫法，不做相容）。

## 8. 沒查到、未確認的

- 用「畫面上的大小」決定名牌顯示的遊戲：沒查到直接的例子；C 的根據是 Bevy 自己的 `anchor_indicator`（源碼）和使用者的話。
- COD「擊殺時 X 變紅」、Apex 骷髏、CS2／Valorant／塔科夫沒有命中標記、Overwatch 與 PUBG 的名字規則：憑記憶。
- 黃色當爆頭色是不是慣例：憑記憶，未確認。
- 被打者的死亡和自己的 `ShotRecord` 在實際網路上差幾幀：沒量；K3 用測試釘「晚到仍轉成擊殺」，實際延遲看試玩。
- 初始門檻（36／18、0.6 秒）：卡片的值，沒有出處。

**動工**：等使用者核准（N、K1、K2）。
