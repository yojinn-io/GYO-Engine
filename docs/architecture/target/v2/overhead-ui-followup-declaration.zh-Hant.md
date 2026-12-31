<!-- batch: old-architecture-target-v2 -->
# 頭頂名字的遠處顯示與擊殺時的準心：事前宣告（`v8-arch-gyo2-overhead-ui-followup`）

任務卡，2026-11-30。這一階段只寫事前宣告，交使用者核准；核准前不寫實作程式。作者 Opus 5.5／high。HANDOFF 的來源列是 `v8-arch-gyo2-playtest-1130-findings`。

行號以 `gyo2` f161c640 為準（修訂 1 時 merge 了 335feb23，只多了 HANDOFF 兩列，行號不變）。

- **修訂 1**（2026-11-30）：使用者定了三點（第 9 節，HANDOFF `v8-arch-gyo2-overhead-ui-followup-n`、`-k1-k2`）：**N 選 A＋D**（不是卡片推薦的 C）：平常不顯示名字，準心對到才顯示，顯示的名字隨距離縮小；**K1 (a)**、**K2 (a)** 照推薦。第 0.3、0.4、1.4～1.8、3、4、5、7、8 節跟著改；第 1.2、1.3 節（選項與對照）留著當比過的紀錄。多了兩個決策點：「準心對到」的判定（R）與縮小的曲線（S）。修訂前的版本是 032e1378。

---

## 0. 前提與結論先講

### 0.1 使用者的原話（測試包卡，2026-11-30）

> 問題：
> 1）名字顯示，在遠處反而成了一個顯眼的提醒（人物還看不清的時候，就看到碩大的名字了）
> 2）擊中提示（準心）應該在擊殺的時候變成紅色，以讓人知道，這個是擊殺了。

### 0.2 已定的前提（這份宣告不推翻）

| 前提 | 出處 |
|---|---|
| 頭頂 UI 畫在螢幕空間（HUD camera 1280×720）；被牆、門、靶子擋住時不顯示（名字的「看得到就顯示、固定大小」由這份宣告改，0.3 節）；敵方玩家與隊友只顯示名字、不顯示血條；靶子（代替怪物）照 Overwatch 交戰中才顯示血條 | #372 宣告（`overhead-ui-declaration.zh-Hant.md`）第 0.2、2.3、3.2、4.3 節；HANDOFF `v8-arch-gyo2-overhead-ui-o1`、`-names-targets`、`-o6-o8` |
| 射擊只在 Match 判（`JudgeShots` 掛 `OnServer`，`PvpWorld.cpp:1229`）；`ShotRecord`、`HitRecord`、`PlayerCombat` 由 Match 複製給 Client；Client 只預測自己的移動與開槍（`MovePlayers`、`UseWeapons`） | `games/object_fps_pvp/src/world/PvpWorld.cpp:1208-1230` |
| 命中標記（準心旁的 X）看自己的 `ShotRecord`：`target != 0` 就出，打到頭用 `head_color` | `ClientWorld.cpp:1069`；`present/HitFeedback.hpp:106-125`；`ui/hit_feedback.json` |
| 聲音模型維持現狀（O9 (a)：「這個聲音現在目前夠用了。沒必要擴大」） | HANDOFF `v8-arch-gyo2-overhead-ui-o9` |
| 使用者原則：玩法數值是資料；Engine 只提供機制；不用臨時做法 | 卡片 brief（主會話轉交） |

### 0.3 會推翻的兩條（先講清楚）

1. #372 第 2.4 節第 3 點、第 8 節卡片自判：「**不設距離上限；名字看得到就顯示**」。理由是使用者 11-27 那句「遠了看不到血條，但是又能看到人，覺得怪怪的」。這次使用者試玩後說名字在遠處太顯眼，又選了 A＋D：**名字**改成「準心對到才顯示、隨距離縮小」。
2. #372 第 2.4 節第 4 點：「**不取瞄準時顯示**」（當時理由：來源互相矛盾、要每幀打選取射線）。使用者這次要的就是瞄準時顯示。

**血條不變**：靶子（怪物）的血條仍照 Overwatch，交戰中就顯示，不看準心、不看距離（使用者的決定，HANDOFF `-n`）。

### 0.4 結論（一段話）

**Engine 不改、協議不改、Match 不改。** 兩件都在 Client 的表現層：

1. **名字**（N＝A＋D，使用者已選）：**平常不顯示**；世界 camera 正中（準心）的射線**先碰到**某個人時才顯示，準心離開後短暫停留再淡出；顯示的名字**隨距離縮小**，有下限。射線對「牆＋門＋靶子＋畫出來的其他玩家的判定形狀」取最近的，所以牆後的人瞄不到、名字不會穿牆，也不能拿來找人（推薦 R-a，第 1.5 節）。縮小用反比＋下限（推薦 S1，第 1.6 節）。停留秒數、縮小的參數放 `ui/overhead.json`。
2. **擊殺**（K1 (a)、K2 (a)，使用者已選）：命中標記在**這一槍讓對方死亡（或讓靶子壞掉）**時改用 `kill.color`（紅）、顯示 `kill.seconds`，放 `ui/hit_feedback.json`。「這一槍是擊殺」由 Client **從 Match 已經複製過來的權威資料推出**（被打的人 `PlayerCombat` 在這一槍的 tick 死亡、`HitRecord` 的 attacker 是自己；靶子看 `brokenTick`），不預測、不加 wire 欄位。爆頭色從紅改黃（白＝打中、黃＝爆頭、紅＝擊殺）。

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

### 1.2 選項（比過的紀錄；使用者選了 A＋D，見 1.4）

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

### 1.4 決定：**A＋D**（修訂 1）

使用者選 A＋D，不是卡片推薦的 C（HANDOFF `v8-arch-gyo2-overhead-ui-followup-n`，第 9 節）。原話：「N：我想選 A、D否則，偵查完全可以靠名字來做了。」

**side chat 的理解（請使用者再確認一次）**：

- **平常不顯示名字**；**準心對到那個人時才顯示**（D）。
- 顯示出來的名字**隨距離縮小**（A）。
- 名字只用來確認「瞄到的是誰」，**不能拿來找人**，也不能拿來確認「哪裡有人」。

side chat 用這段話向使用者確認過；使用者沒有否認、直接往下回答了 K1、K2，但也沒有明說「對」。這份宣告照這個理解寫，交核准時請使用者再看一次。

**理由**（使用者的）：名字在沒瞄到人時也看得到，就能靠名字偵查（遠處冒出一個名字，就知道那裡有人）。C 雖然在遠處淡掉，近中距離仍會先看到名字、才看到人。

**推翻的**：#372 第 2.4 節第 3 點與第 8 節「不設距離上限；名字看得到就顯示」（0.3 節），以及 #372 第 2.4 節第 4 點「不取瞄準時顯示」。**不推翻的**：血條照 #372（交戰中顯示，不看準心、不看距離）；被擋住不顯示照 #372。

### 1.5 「準心對到」怎麼判定（R）

前提：**作者能處理的**（遊戲層的表現規則）。Engine 已有的機制：`Physics3d::CastRay` 對單一形狀（Capsule、Cuboid、BoxSet，`engine/modules/physics_3d/include/engine/physics_3d/Queries.hpp:94`）；Frame 已經在每個畫出來的玩家身上用這一幀的姿勢擺判定形狀（`PoseCharacters` 裡的 `PlaceHitShapes`，`ClientWorld.cpp:854-862`，現在只留頭的中心）；擋物 `client::Occluders`（地圖的牆＋門＋靶子，`client/Overhead.hpp:46-60`）。

**準心在哪裡**：HUD 的準心畫在畫面正中（HUD camera 的原點），所以「準心對到」＝**世界 camera 的正中那條射線**先碰到的東西。和開槍的射線（`ViewRay`，照玩家控制的視角）只差在受擊的鏡頭晃動（只在 render camera，`present/HitFeedback.hpp:127-150`，0.25 秒、約 1°）；用畫面上的準心，是因為名字要回答「我畫面上準心下的是誰」。卡片自判，可改。

| # | 判定 | 被擋住 | 好處 | 壞處 |
|---|---|---|---|---|
| **R-a** | **細射線**：從世界 camera 沿畫面正中打一條射線，對「牆（`BoxSet`）＋門與靶子的長方體＋每個畫出來的其他玩家的判定形狀（膠囊）」取最近的命中；命中的東西有 `Overhead` 就是「瞄到它」 | **自然包含**：先碰到牆，就瞄不到牆後的人；前面的人擋住後面的人 | 和「子彈會打到誰」同一種判斷，最不能拿來偵查：要準心已經壓在人身上才出名字，這時你已經看到人了 | 遠處的人很細，準心稍偏就沒名字（靠下面的 `linger_seconds` 緩和）；每幀多一條射線＋幾個膠囊（玩家只有幾個） |
| R-b | **畫面上的半徑**：錨點（或身體中心）在畫面上離準心 ≤ `aim.radius_pixels` 的人，取最近的一個；另打一條遮擋射線（`client::Occluded`） | 要另打 | 容易對到，遠處也一樣寬 | **能拿來偵查**：準心掃過一片草叢或暗處，半徑內「沒注意到的人」會冒出名字。這正是使用者要擋的。畫面上固定半徑在遠處等於世界裡很寬 |
| R-c | **射線＋判定形狀加粗**：R-a，但每個膠囊半徑加 `aim.margin_metres` | 同 R-a | 比 R-a 好對 | 加粗的量在遠處也一樣（世界單位），對細的遠處目標幫助有限；多一個要調的數 |

**推薦 R-a＋短暫停留**：

- **R-a** 最符合使用者的理由（名字不能用來找人）：準心壓在人身上才有名字。
- **停留**：準心離開後，名字照 `aim.linger_seconds` 留著、再用 `aim.fade_seconds` 淡出；準心掃過一下就閃一下的問題由它解決。再對到同一個人就回到全亮。初始值 0.3 秒＋0.2 秒（資料，試玩再調）。
- **射程**：到世界 camera 的 far（150 m，`ClientWorld.cpp:153`）為止；畫不出來的東西本來就瞄不到。不另加資料。
- **判定形狀用 Frame 畫出來的姿勢**（和 #372 的「看畫出來的東西」同一個原則；Match 判子彈用的是 Match 的姿勢，兩者可能差一點，名字回答的是「畫面上的是誰」）。`ClientCharacters` 從「只留頭的中心」改成留這一幀所有的判定形狀（頭的中心從裡面取）。
- **自己**不算（射線從自己的眼睛出發，自己的身體不在候選裡）。

**純函式**：`client::AimedAt(ray, occluders, shapes) → EntityId`（0：沒瞄到人，或先碰到牆）。牆的 owner 是 0；門、靶子的長方體帶 owner（#372 已有 `OccluderBox::owner`）；玩家的膠囊帶玩家的實體。

### 1.6 名字隨距離縮小（S）

名字只在瞄到時出現，縮小是為了讓遠處的名字不蓋過人（使用者選的 A）。距離＝世界 camera 到錨點。

| # | 曲線 | 好處 | 壞處 |
|---|---|---|---|
| **S1** | **反比、有下限**：比例＝`clamp(full_metres / d, min_scale, 1)` | 近處像貼在世界裡一樣跟著透視變小；下限讓字還讀得出來 | 到下限之後就不再變小 |
| S2 | 線性：`near_metres` 內 1、`far_metres` 外 `min_scale`、中間線性 | 好理解 | 和透視不一樣，近處縮得太慢或太快；多一個數 |
| S3 | 照畫面上的高度（第 1.2 節 C 的量法）：比例＝`clamp(人在畫面上的高度 / ref_pixels, min_scale, 1)` | 之後加瞄準鏡（FOV 變小）時，放大看的人名字也跟著變大 | 使用者說的是「隨距離」；FOV 固定的現在和 S1 一樣 |

**推薦 S1**：直接是使用者說的「隨距離縮小」；現在 FOV 固定，S3 的好處用不到，等有瞄準鏡時再看要不要換（換的時候只動這個純函式與資料）。

**初始值**（資料，試玩再調）：`full_metres` 10、`min_scale` 0.6。10 m 內字高 18；17 m 起到下限（字高約 11，還讀得出來）。

**縮小怎麼畫**：文字圖照 #372 的快取（名字不變就不重畫），名牌實體的 `Transform` 縮放；不用每種大小各畫一張文字圖。

### 1.7 資料、套用範圍、和既有的關係

**資料**：`ui/overhead.json` 升到 `version` 2：

```json
"name": { "text_pixels": 18, "color": [1.0, 1.0, 1.0],
          "aim": { "linger_seconds": 0.3, "fade_seconds": 0.2 },
          "scale": { "full_metres": 10.0, "min_scale": 0.6 } }
```

讀取錯誤（照 `ParseOverheadSettings` 的寫法，說哪一欄）：缺欄、不是數字、秒數負數、`full_metres` 不是正數、`min_scale` 不在 (0, 1]。

**System**：

| System | 改什麼 |
|---|---|
| `PoseCharacters` | `ClientCharacters` 留這一幀每個畫出來的玩家的所有判定形狀（現在只留頭的中心） |
| `AimNames`（新，Main／PostUpdate，camera 的 `kUpdateSet` 與 transform 的 `kPropagateSet` 之後、`ShowOverheads` 之前） | 用這一幀的世界 camera 做 `AimedAt`；記「最後一次瞄到誰、什麼時候」（Frame 的 Resource `AimedName`，只記一個；換人時舊的立刻消失，不和新的一起留著） |
| `ShowOverheads` | 名字的 alpha＝`present::AimedNameAlpha(瞄到的時間, now, settings)`（瞄著＝1；離開後 `linger` 內 1，`fade` 內線性到 0）；比例＝`present::NameScale(d, settings)`；血條照舊 |

**套用範圍**：

| 對象 | 名字 | 血條 |
|---|---|---|
| 敵方玩家 | 瞄到才顯示、隨距離縮小 | 沒有（照舊） |
| 隊友 | 同上（**現在沒有隊伍**；有隊伍時要不要改成常駐，到時再定，不在這次） | 沒有（照舊） |
| 靶子（怪物的代替） | 同上（行為統一；只有 `always` 的大靶子有名字） | **照舊**：`engaged`／`always`，不看準心、不看距離 |

**和既有的關係**：

- 被擋住：R-a 的射線先碰到牆就瞄不到，所以名字不會穿牆。#372 的 `PlaceOverhead` 遮蔽（錨點在頭上 0.35 m）照舊套在整個名牌上，不拿掉（血條還要它）。
- 名字 alpha 0、血條 alpha 0 時不擺名牌、也不打遮蔽射線（#372 第 4.2 節照舊）。
- 名字在血條上方（`ShowOverheads` 的 `lift`，`ClientWorld.cpp:1414`）；名字消失時血條的位置不動。

### 1.8 別家「瞄準才顯示名字」

| 誰 | 做法 | 查證 |
|---|---|---|
| Counter-Strike 2／CS:GO | `hud_showtargetid`：準心對到敵人時顯示名字，預設開；Danger Zone 另有「在多遠內才顯示」 | △（第 1.3 節的出處） |
| Battlefield 6 | 標記要用準心對準、有距離與角度限制，看不見時消失 | △（第 1.3 節） |
| Source SDK 的 `CTargetID`（hl2mp 的 HUD） | 每幀從眼睛打一條射線，打到玩家就在準心下顯示名字 | **未確認**（憑記憶；Source SDK 不在本機） |
| Halo、Destiny | 準心對到敵人時顯示名字（Destiny 還有血條），隊友常駐 | **未確認**（憑記憶） |

**看到的共通點**：「瞄到才顯示」的一派，判定是準心下的那一個（射線）；R-a 就是這個做法。範圍與停留秒數沒查到。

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

**推薦 (a)；使用者已選 (a)**（「K1、K2照建議。」）。理由：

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

**推薦 (a)；使用者已選 (a)**。黃色是卡片選的值，不是查到的慣例（憑記憶：有些射擊遊戲爆頭用黃，**未確認**），試玩後再調；是資料，不用改程式。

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
| N1 | `AimedNameAlpha`：瞄著 → 1；離開後 `linger_seconds` 內 → 1；淡出的一半 → 0.5；之後 → 0；從沒瞄到 → 0；再瞄到 → 1 | 相等 | `tests/object_fps_pvp/OverheadTests.cpp`（logic，cpu） |
| N2 | `NameScale`：d ≤ `full_metres` → 1；d＝2×`full_metres` → 0.5（若 ≥ `min_scale`）；很遠 → `min_scale`；數值從讀到的設定來 | 相等 | 同上 |
| N3 | `ui/overhead.json` v2：缺 `name.aim`／`name.scale` 的欄、秒數負數、`full_metres` ≤ 0、`min_scale` 不在 (0, 1]、`version` 1 → 讀取失敗並說哪一欄 | 錯誤訊息相符 | 同上 |
| N4 | `AimedAt`：射線穿過一個膠囊 → 那個人；擦過旁邊 → 0；牆在人前面 → 0；兩個人前後重疊 → 前面那個；門、靶子的長方體帶 owner → 那個 owner；牆（owner 0）→ 0 | 相符 | `tests/object_fps_pvp/client/OverheadTests.cpp`（cpu） |
| N5 | Client 整合（`ClientTests.cpp` 的 `Setup`）：對手在視野裡、準心不在他身上 → **沒有名字**；轉過去讓準心壓在他身上 → 名字出現（文字照 #372 C1）；轉開 → `linger_seconds` 內還在、`linger＋fade` 之後消失；對手在柱子後、準心對著柱子 → 沒有名字；對手在近處與遠處（照讀到的設定算）→ 名字的縮放＝`NameScale(d)` | 相符 | `object_fps_pvp.client.*`（cpu） |
| N6 | 靶子：`always` 的大靶子 → 血條一直在、名字**只在瞄到時**出現；`engaged` 的靶子被打中後 → 血條照舊出現（不看準心） | 相符 | 同上 |
| K1 | `HitMarker`：命中後同一槍 `ConfirmKill` → `kill`、秒數＝`kill.seconds`；確認舊的一槍 → 不變；有更新的一槍之後確認舊的 → 不變；標記消失後才確認 → 不顯示；第一次看到的紀錄（加入、換畫面）即使是擊殺也不顯示（照現有規則） | 相符 | `tests/object_fps_pvp/HitFeedbackTests.cpp`（cpu） |
| K2 | `KilledBy`：被打者 `Dead`＋`lifeTick == T`＋`HitRecord{tick T, attacker 自己}` → 是；`attacker` 是別人（同一步別人補刀）→ 否；在 T 之後才死（例：跌落）→ 否；`Miss`、`World` 打到牆 → 否；靶子 `brokenTick == T` → 是；更早就壞了 → 否 | 相符 | `tests/object_fps_pvp/client/`（cpu） |
| K3 | Client 整合：Match 端把對手的血設到一槍會死，自己開槍 → X 是 `kill.color`；不會死的一槍 → `color`；不會死的爆頭 → `head_color`；擊殺且爆頭 → `kill.color`；被打者的死亡比 `ShotRecord` 晚幾幀才套用 → 仍轉成擊殺（在標記的秒數內）；`sandbox` 把靶子打壞的那一槍 → `kill.color` | 相符 | 同上 |
| K4 | `ui/hit_feedback.json` v3：缺 `kill`、`kill.color` 範圍外、`kill.seconds` 不是正數、`version` 2 → 讀取失敗並說哪一欄 | 錯誤訊息相符 | `HitFeedbackTests.cpp` |

- **不跑 A/B**：這張卡不改 `world/`、`sim/`、Match 的 System 與複製的型別；權威 digest 沒有理由變。驗法：PR 的 diff 不碰 `games/object_fps_pvp/src/world/`、`include/object_fps_pvp/world/`、`include/object_fps_pvp/sim/`（第 5 步審查時確認；碰到了就停下，第 5 節）。
- **既有測試的判定**：`[pvp-hit-marker]`、`[pvp-hit-marker-head]`（`ClientTests.cpp:896-939`）的期望色是從讀到的設定取，`head_color` 換值不用改測試；那個測試直接寫 `ShotRecord`、對手沒死，不會變成擊殺。
- **#372 的名字測試判定會變**（D 讓「看得到就有名字」不再成立）。預先列出（實作第一步先跑一次，照實際失敗的補齊）：
  - `client: overhead: the other player's name stands over its head …`（`ClientTests.cpp:3232`，`[pvp-overhead-shown]`、`[pvp-overhead-at]`、`[pvp-overhead-same-frame]`）：對手站在正前方 4 m，準心可能已經壓在他身上；轉開 60 個 count 之後名字進入停留，位置的斷言仍可在停留中檢查。
  - `… an always target shows its name and its bar before any hit`（`:3726`，`[pvp-overhead-target-always] its name`）：**判定改變**：沒瞄到時沒有名字，血條照舊。
  - `… what is drawn hides a name …`（`:3751`，門、牆、靶子擋住）：門開了之後要準心壓在人身上才有名字。
  - 每一條都照「改判定的檢證」寫：守的性質（名牌的位置、文字、隱藏條件、同一幀跟著 camera）、緩的面（沒瞄到就沒有名字）、緊的面（新的 N5、N6）、緩掉的性質由哪個判定繼續守（名字的位置與文字由 N5 在瞄準時守；擋住由 N4、N5 守）、證據位置。交使用者看過才改。
- 實機（瞄到才出的手感、停留秒數、縮小的下限、紅與黃好不好分、0.6 秒夠不夠）：交使用者 playtest。CI 沒有 GPU 的畫面比對。

### 3.1 突變（D184：新的，find 在改動範圍裡）

預定的方向（id `pvp-overhead-name-*`、`pvp-kill-*`，實際在各步定）：

- 名字不看準心（看得到就顯示）；停留不計時（離開後一直在）；淡出不降；換人時舊的不消失。
- `AimedAt` 不看牆（穿牆瞄到）；前後重疊時取後面那個；靶子的長方體不帶 owner（瞄不到靶子）；把自己算進候選。
- `NameScale` 沒有下限（遠處縮到 0）；方向反了（遠的大）；用 `min_scale` 當上限。
- 血條也套用準心或縮小（靶子的血條沒瞄到就消失）。
- `KilledBy` 不看 `attacker`（補刀的人也紅）；不看 `lifeTick == T`（之後跌死也算）；靶子不看 `brokenTick == T`。
- `ConfirmKill` 接受舊的一槍；標記消失後仍接受；`Sample` 不回傳 `kill`（顏色永遠是一般色）。
- `HitMarkerShape` 爆頭優先於擊殺。
- 讀取：`kill` 缺了不報錯（用預設）；`hidden ≥ visible` 不報錯。

---

## 4. 分批

一條線、一個 PR（這個 draft PR 之後接著放實作）。

```
v8-arch-gyo2-overhead-ui-followup（一個 PR，開向 gyo2）
├─ 第 1 步｜Opus/high  ｜上段｜名字：AimedAt、AimNames、AimedNameAlpha、NameScale、overhead.json v2、ShowOverheads；N1～N6、#372 測試的改判定的檢證
├─ 第 2 步｜Opus/high  ｜上段｜擊殺：HitMarker.ConfirmKill、KilledBy、ShowHud、hit_feedback.json v3、head_color；K1～K4
└─ 第 3 步｜Opus/medium｜下段｜突變、設計審查、純淨 Code Review、dev_log
```

| 步 | 內容 | 上段／下段（根據） | 實作者 | 審查者 | 檢驗者 |
|---|---|---|---|---|---|
| 1 | 第 1.5～1.7 節 | **上段**：`ui/overhead.json` 的格式升版本（navigator 的「資料形式」）。brief 把這張卡定為下段（Client 表現層）；表現檔只有 Client 讀、不進比對值，但照 navigator 判不準時算上段。模型與檔位兩種判法都是 Opus／high，結果相同 | Opus／high | Opus／high（第 3 步一起） | Opus／high |
| 2 | 第 2.6、2.7 節 | **上段**：`ui/hit_feedback.json` 升版本（同上）。讀權威資料但不改它 | Opus／high | Opus／high | Opus／high |
| 3 | 第 3.1 節的突變；設計審查（Opus／high，唯讀，報告放主 checkout `build/evidence/gyo2-overhead-ui-followup/`）；純淨 Code Review（Fable／high，只給 git 範圍）；dev_log | 下段（執行與紀錄）；檢驗上段的成果，不用小模型 | Opus／medium | — | Opus／medium |

- 模型都不超過主會話（Opus）；Fable 只在純淨 Code Review（navigator）。
- **時間**：第 1 步約一天（多了射線與 #372 測試的改判定的檢證），第 2 步約半天，第 3 步約半天。超過 1.5 倍就停下回報。
- 兩件互不依賴，但都改 `ClientWorld.cpp`（`ShowOverheads` 與 `ShowHud`），所以同一個寫者依序做，不拆兩張卡。

---

## 5. 停止條件（停下回報主會話）

1. 實作時發現擊殺必須改 `ShotRecord`、Codec、wire 或 Match 的 System（K1 (a) 走不通）。
2. K3 的「死亡晚到」在 Client 測試裡穩定超過 `hit_marker.seconds`（等於 (a) 在實際延遲下常常不紅）。
3. 第 3 節「既有測試的判定」列出來的要改的斷言，超過 #372 的 C 系列以外（例：碰到核心 PvP 腳本或 world 測試）。
4. 開工時 I1 #390 已合併，且 `PlayerCombat` 的 `life`／`lifeTick` 或 `HitRecord` 被搬走或改意思（現在的 I1 宣告保留它們，見第 6 節）。
5. 時間超過估計 1.5 倍。
6. #372 的名字測試要改的斷言，碰到名字以外的性質（例：血條、命中標記、門與靶子的 Sim 側），或改判定的檢證找不到別的判定守住緩掉的性質。
7. `CastRay` 對 Frame 擺的膠囊或旋轉的長方體有缺陷（#372 也列了同一條）。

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

已定：N＝A＋D、K1 (a)、K2 (a)（第 9 節）。修訂 1 剩下的：

| # | 問題 | 選項 | 推薦 |
|---|---|---|---|
| **確認** | side chat 對 N 的理解是否正確（第 1.4 節）：平常不顯示名字、準心對到才顯示、顯示的名字隨距離縮小；名字不能用來找人或確認哪裡有人 | 對／不對（請說哪裡不對） | — |
| **R** | 「準心對到」怎麼判定（第 1.5 節） | **R-a** 細射線，對牆＋門＋靶子＋畫出來的判定形狀取最近的／R-b 畫面上的半徑＋另打遮擋射線／R-c 射線＋判定形狀加粗 | **R-a＋停留**：準心壓在人身上才有名字，牆後瞄不到、前面的人擋後面的人，不能拿來偵查。準心離開後停留 0.3 秒、淡出 0.2 秒（資料） |
| **S** | 名字隨距離縮小的曲線（第 1.6 節） | **S1** 反比＋下限／S2 兩個距離之間線性／S3 照畫面上的高度 | **S1**：就是「隨距離」；10 m 內字高 18，17 m 起到下限 0.6（字高約 11）（資料） |

卡片自己判的（不是決策點，列出來讓你知道；要改就說）：

- 準心＝世界 camera 正中的射線（畫面上的準心），不是開槍的視角射線；差別只在受擊晃動的 0.25 秒（第 1.5 節）。
- 判定形狀用 Frame 畫出來的姿勢（名字回答「畫面上的是誰」）。
- 射程到 camera 的 far 150 m，不另加資料。
- 一次只記一個瞄到的人；換人時舊的立刻消失。
- 隊友：現在沒有隊伍，照同一條規則；有隊伍時要不要改成常駐，到時再定。
- 靶子的名字也照「瞄到才顯示」；**血條不看準心、不看距離**（第 1.7 節、0.3 節）。
- 打壞靶子算擊殺（靶子是怪物的代替）；同一步兩人打壞同一個靶子時兩人都紅，這次接受（第 2.2 節）。
- 擊殺又爆頭 → 擊殺紅（第 2.5 節）。
- 擊殺用同一個 X 換顏色＋自己的秒數（`kill.seconds` 0.6），不加骷髏、不放大、**不加擊殺音效**（O9 的「聲音維持現狀」）。
- 晚於標記秒數才到的擊殺確認不顯示（第 2.2 節）。
- `hit_feedback.json`、`overhead.json` 升版本，舊版讀取失敗（照既有寫法，不做相容）。

## 8. 沒查到、未確認的

- 「瞄到才顯示名字」的判定細節（射線還是範圍、停留秒數、距離上限）：CS2、Battlefield 只有二手資料；Source SDK `CTargetID`、Halo、Destiny 憑記憶。R-a、停留秒數、縮小的參數都是卡片的值，沒有出處。
- side chat 對 N 的理解：使用者沒有否認、也沒有明說「對」（第 1.4 節）。
- COD「擊殺時 X 變紅」、Apex 骷髏、CS2／Valorant／塔科夫沒有命中標記、Overwatch 與 PUBG 的名字規則：憑記憶。
- 黃色當爆頭色是不是慣例：憑記憶，未確認。
- 被打者的死亡和自己的 `ShotRecord` 在實際網路上差幾幀：沒量；K3 用測試釘「晚到仍轉成擊殺」，實際延遲看試玩。
- 初始值（停留 0.3＋0.2 秒、`full_metres` 10、`min_scale` 0.6、`kill.seconds` 0.6、爆頭黃）：卡片的值，沒有出處。

## 9. 使用者的決定（2026-11-30）

side chat 轉主會話，主會話記進 HANDOFF、轉給這張卡。**不是動工前核准**。

| # | 決定 | 原話（逐字） | 比過的選項 | 理由 | 本文 |
|---|---|---|---|---|---|
| N | **A＋D**：平常不顯示名字，準心對到才顯示；顯示的名字隨距離縮小（side chat 的理解，待使用者再確認） | 「N：我想選 A、D否則，偵查完全可以靠名字來做了。」 | A、B、C（卡片推薦）、D、E（第 1.2 節） | 名字在沒瞄到人時也看得到，就能靠名字偵查；C 在近中距離仍會先看到名字 | 1.4～1.8 |
| K1 | **(a)**：Client 讀已複製的權威資料判斷擊殺，不改協議 | 「K1、K2照建議。」 | (b) `ShotRecord` 加 `killed`；(c) Client 預測 | 不改協議；以 Match 為準，不會紅了又收回 | 2.2、2.3 |
| K2 | **(a)**：打中白、爆頭黃、擊殺紅，只改 `ui/hit_feedback.json` | 同上 | (b) 都紅；(c) 爆頭回白 | 三種一眼分得出；只改資料 | 2.5、2.6 |

出處：HANDOFF `v8-arch-gyo2-overhead-ui-followup-n`、`v8-arch-gyo2-overhead-ui-followup-k1-k2`（gyo2 335feb23）。

**動工**：等使用者本人在主會話核准（確認、R、S）。

使用者 2026-11-30 在主會話對修訂 1（1da45446）說「核准」（HANDOFF `v8-arch-gyo2-overhead-ui-followup-approved`）。主會話問的是「平常不顯示名字，準心對到人才顯示，名字會隨距離縮小，不能拿來找人」這個理解對不對，使用者引用這句後回「核准」，所以第 1.4 節的理解也一起確認。R、S 照推薦（R-a＋停留、S1）。基準 `gyo2` b15a9443（merge 進分支：f43d2177）。

## 10. 實作時和宣告不同的地方（第 1、2 步）

| # | 宣告寫的 | 實作 | 理由 |
|---|---|---|---|
| 1 | 第 1、2 步分開做 | 兩步一起寫、一起在 Linux 跑一次（commit 照步分開） | 兩步都改 `ClientWorld.cpp`，基準版建置要約 40 分鐘；一起跑才能一次看完哪些既有判定會變 |
| 2 | `AimedName` 記「命中的東西有 `Overhead`」 | 命中的東西有 `Overhead` **而且名字不是空的**才算瞄到 | 沒有名字的靶子（101、102）被瞄到時不該讓上一個名字立刻消失；那一刻沒有名字可以顯示 |
| 3 | 第 3 節「#372 的名字測試判定會變」（預先列了三個） | **四個都沒有失敗**，斷言不用改（第 11.3 節） | 那些測試裡對手或靶子本來就站在正前方，準心剛好壓在上面 |
| 4 | K3「死亡晚到」 | 測試裡 Match 端的死亡要設 `respawnTick`，否則 `RespawnPlayers` 同一步就讓它復活 | 測試的寫法；產品程式不變 |
| 5 | 突變 `pvp-overhead-aim-last-met` 的期望 `pvp-overhead-aim-front` | 期望改成新的 `pvp-overhead-aim-tie`（同距離時牆優先） | `CastRay` 已經用目前最近的距離當上限，`hit->t < nearest` 只在**同距離**時有作用；前後兩個人的測試殺不到它。用軸對齊的牆和長方體（兩個面都在 z＝5，t 剛好是 5.0）釘住 |

## 11. 改判定的檢證（第 1 步之前，交使用者看過再改）

實際跑的結果（Linux gcc-14，`ci-linux`；證據在主 checkout `build/evidence/gyo2-overhead-ui-followup/`）：

- `test-s12.log`（實作後第一次跑）：logic 的兩個設定檔測試失敗；新加的兩個整合測試失敗（測試本身的寫法，已修，第 10 節第 4 列與 N5 的距離）。**#372 的名字測試沒有失敗。**
- `test-s12e.log`（修完新測試後）：client 4/4 通過；logic 只剩下面兩個設定檔測試失敗。

### 11.1 `tests/object_fps_pvp/OverheadTests.cpp:51`（`Overhead settings come from the product file …`）

要改的一行：`{"\"version\": 1", "\"version\": 2", "version"}` → `{"\"version\": 2", "\"version\": 1", "version"}`。

1. **守的性質**：「不支援的 `version` 會被拒絕，錯誤訊息說是 `version`」（`[pvp-overhead-settings]`、`[pvp-overhead-settings-named]`）。
2. **緩的面**：沒有。原本把出貨檔的 1 改成 2 來造一個不支援的版本；出貨檔升到 2 之後，找不到 `"version": 1`，`REQUIRE` 先失敗（`test-s12.log` 第 21～25 行）。
3. **緊的面**：改成把 2 改成 1：舊版本（v1）也被拒絕，等於多守了「不讀舊格式」（宣告第 7 節卡片自判「舊版讀取失敗」）。
4. **緩掉的性質由誰守**：沒有緩掉的性質。
5. **根據與證據**：宣告第 1.7 節（`version` 2）；`test-s12.log`、`test-s12e.log`。這個測試迴圈裡新加的 7 列（`name.aim`、`name.scale` 的欄）是新增，不是改判定。

### 11.2 `tests/object_fps_pvp/HitFeedbackTests.cpp:56`、`:60`（`Hit feedback settings come from the product file …`）

要改的兩列：

- `{"\"version\": 2", "\"version\": 1"}` → `{"\"version\": 3", "\"version\": 2"}`
- `{"\"head_color\": [1.0, 0.25, 0.2]", "\"head_color\": [1.0, 0.25]"}` → `{"\"head_color\": [1.0, 0.85, 0.2]", "\"head_color\": [1.0, 0.85]"}`

1. **守的性質**：不支援的版本被拒絕；`head_color` 不是三個數時被拒絕。
2. **緩的面**：沒有。出貨檔升到 3、`head_color` 換成黃（K2 (a)）之後，舊的字串找不到，`REQUIRE` 先失敗（`test-s12.log` 第 13～17 行），後面的列根本沒跑到。
3. **緊的面**：版本那一列同 11.1（v2 也被拒絕）。
4. **緩掉的性質由誰守**：沒有緩掉的性質。`head_color` 的顏色值本身沒有測試寫死（`[pvp-hit-marker-head]` 從讀到的設定取色，`ClientTests.cpp:937`）。
5. **根據與證據**：宣告第 2.6 節（`version` 3、`head_color` 黃）、HANDOFF `-k1-k2`；`test-s12.log`。

### 11.3 #372 的名字測試（不改）

宣告第 3 節預先列的 `ClientTests.cpp` 的三個（`the other player's name stands over its head …`、`an always target shows its name and its bar before any hit`、`what is drawn hides a name …`）和 `turned away the name hides …`：**斷言一行都不改，全部通過**（`test-s12e.log`）。

- 它們的意思變了一點：名字出現，現在是因為**準心剛好壓在對手或靶子上**（站在正前方），不是「看得到就顯示」。斷言本身仍然成立，所以不算改判定。
- 「沒瞄到就沒有名字」由新的 N5（`[pvp-overhead-unaimed-hides]`）、N6（`[pvp-overhead-target-unaimed]`）守。
- 擋住：名字現在有兩道關（瞄準射線先碰到牆就瞄不到；`PlaceOverhead` 的遮蔽照舊）。擔心的是「拿掉其中一道，舊測試還是會過」，所以把殺過舊遮蔽突變的測試全部重跑：**#372 的 23 條 `pvp-overhead-*`（`settings-unchecked` 等 11.4）與 6 條 `pvp-marker-*` 全部仍然被殺**（`mut1.log`）。D184 的「殺它的測試被改」這一條也在這次涵蓋到。

### 11.4 要等改完才能跑的突變

- `pvp-overhead-settings-unchecked`（既有）、`pvp-overhead-name-settings-unchecked`（新）：靠 11.1 的測試；改完後跑。

### 11.5 突變的結果（到目前為止）

- 新加 22 條（1 條等 11.4）：跑的 21 條在 `mut1.log` 先是 19/21（存活 2 條：`pvp-overhead-name-no-linger`、`pvp-overhead-aim-last-met`）→ 補了測試（停留的一半；同距離時牆優先）後 2/2 被殺（`mut2.log`、`mut3.log`），21/21。
- 既有的 29 條（`mut1.log` 前 29 行）29/29 被殺。
- 既有的 `pvp-marker-never-fades`、`pvp-overhead-hidden-shown`：改到的行換了，`find` 照新的行重寫，都被殺。
- 警告：增量建置 0 個 `warning:`；`warning_gate.py check --platform linux-x64` 通過（`build-inc.log`、`warn-base.txt`）。

### 11.6 核准（2026-12-01）

使用者在 side chat 審第 11 節（head 02df5b01）後回「核准」，主會話轉來並記進 HANDOFF `v8-arch-gyo2-overhead-ui-followup-judgment`。照核准的內容改了 11.1、11.2 的三列（a671a9ef），和核准的字串完全相同。

改完後才跑到的、同一個測試迴圈裡這個 PR 自己新加的兩列（`name.aim`、`name.scale` 缺欄時錯誤訊息要說哪一欄）期望寫錯：讀取時說的是 `aim`、`scale`（`missing member aim`），不是 `name.aim`。這兩列在核准前被版本那一列的 `REQUIRE` 擋住、沒有跑到；改成 `aim`、`scale`（f45e5ebf）。這是這個 PR 新加的列，不是既有的判定。

## 12. 設計審查與純淨 Code Review 的處置（第 3 步）

設計審查（Opus／high，唯讀；`build/evidence/gyo2-overhead-ui-followup/design-review.zh-Hant.md`）：blocker 0、should 3、nit 7。純淨 Code Review（Fable／high，只給 git 範圍；`pure-review.zh-Hant.md`，審查者是唯讀角色，報告由任務卡照它回報的全文存入）：10 項（中 6、低 4）。兩份都在主 checkout 的 `build/evidence/gyo2-overhead-ui-followup/`。

**採用**（c4a76864、95050ba8）

| 來源 | 內容 | 改了什麼 |
|---|---|---|
| 純淨 2、設計 S3 | 連射時擊殺可能不變紅：`ShotRecord` 只留最後一槍，射擊間隔（約 1/6 秒）比標記的 0.25 秒短；被打者的死亡比下一槍的紀錄晚到就確認不了 | `HitMarker::Observe` 回傳「這一槍是不是被標記的」，`ClientHud` 記住被標記的那一槍（`marked`），每幀用它問 `KilledBy`；`ConfirmKill` 只要求是被標記的那一槍、而且它的標記還在（不再要求它是最新的一槍）。第 2.2 節「還沒有更新的一槍之前確認到」改成「被標記那一槍的標記還沒消失之前」：新的一槍打中別的東西時標記換成新的那一槍，舊的就不再確認。新的整合測試 `[pvp-kill-marker-rapid-fire]`＋突變 `pvp-kill-marked-follows-newest`；logic 的 `[pvp-kill-marker-newer-shot]` 改成 `[pvp-kill-marker-after-miss]`（這個 PR 自己的測試），突變 `pvp-kill-marker-after-newer` 拿掉（它守的就是改掉的那條規則） |
| 純淨 1、設計 N2 | `KilledBy` 用「哪個指標不是空的」分派 | 改用 `shot.kind`：`Player` 看被打者、`World` 看靶子。`[pvp-kill-by-kind]` |
| 設計 N1 | 被打者的狀態借用 `ShowHud` 的玩家 query，多了「對方的 `ShotRecord` 也要到」的條件 | 另開只讀 `PlayerCombat`、`HitRecord` 的 query |
| 純淨 3（部分）、設計 N4 | 屍體的判定形狀也在瞄準候選裡，Match 判子彈會跳過屍體 | 只有活著的玩家的形狀進候選。**沒有測試守**：要看到差別需要第三個玩家（屍體擋在活人前面），`Setup` 只有兩個玩家 |
| 純淨 6 | 擊殺的測試都是手寫 Match 的狀態，沒有一條經過真正的 `JudgeShots` | 新的整合測試：對手剩 1 點血，自己真的開槍，Match 判死後準心變紅（`[pvp-kill-marker-judged]`） |
| 設計 S1、N3 | 「瞄準射線先碰到牆就瞄不到」在整合層沒有判定守（錨點的遮蔽同時也擋住）；沒有名字的靶子不搶準心沒有判定守 | 新的整合測試：對手站在沒有名字的靶子 101 後面，頭上的錨點看得到、準心被靶子擋住 → 沒有名字（`[pvp-overhead-aim-blocked]`）＋突變 `pvp-overhead-aim-occluders-ignored` |
| 設計 S2 | 靶子的擊殺沒有整合案例；`ShowHud` 傳 `TargetState` 的接線沒有突變守 | 同一個測試的後半：打壞靶子的那一槍 → 紅（`[pvp-kill-target-client]`）＋突變 `pvp-kill-target-unwired` |
| 設計 N3 | `ShowOverheads` 裡重複的名字空判斷 | 拿掉（`AimNames` 只記有名字的東西） |
| 純淨 9（部分） | `count()==0` 之後用 `[]` | `try_emplace` |

**不採用**

| 來源 | 內容 | 理由 |
|---|---|---|
| 純淨 1（前半） | 由 Match 在 `ShotRecord` 寫 `killed` 或發 kill event | 使用者選了 K1 (a)（不改協議，HANDOFF `-k1-k2`）。純淨審查擔心的「同一 tick 別的死因」：落地傷害在 `MovePlayers`（Update），比 `JudgeShots`（PostUpdate）早；跌死的人在 `JudgeShots` 時已經不是 `Alive`，不會被打中，所以不會誤判。同一步兩人打壞同一個靶子兩人都紅：宣告第 2.2 節已列為接受 |
| 純淨 3（其餘） | 把三套 pick 抽成 `client/Aim`、共用 `ChooseShotOutcome` 的規則 | 用途不同：名字看畫出來的姿勢、子彈看 Match 的姿勢（宣告第 1.5 節）；同距離規則已和 `ChooseShotOutcome` 一致（世界贏，設計審查確認）。等互動或準心變色也要時再抽 |
| 純淨 4 | `AimedName` 單格：換到另一個有名字的東西時前一個名字立刻消失 | 宣告第 7 節卡片自判「一次只記一個、換人時舊的立刻消失」 |
| 純淨 5 | 設定檔測試對出貨 JSON 做字串替換、斷言調校值 | 和既有的設定檔測試同一種寫法；要改就整個遊戲一起改 |
| 純淨 7、設計 N6 | 兩個 settings parser 的 validator 重複、兩個 `fade_seconds` 的錯誤訊息分不出 | 既有的寫法（`HitFeedback.cpp`、`Overhead.cpp` 各自一套）；整理是另一件事 |
| 純淨 8 | `HitMarker` 用 bool 與 tick 表達狀態機 | 小；這次 `markedTick_` 變成有用的欄位（純淨 2 的修正） |
| 純淨 9（其餘）、10 | `kFar` 當瞄準距離、eye 取值與 `elapsed / 1e9` 的重複、`afterCameras`、測試的 `* 64`、`0.0025F` 等 | `kFar` 是宣告第 1.5 節的決定（畫不出來的就瞄不到）；其他和既有程式同一種寫法 |
| 設計 N5 | 第 3.1 節預定的突變有幾條沒做；`hidden ≥ visible` 是 C 留下的 | 第 3.1 節寫在修訂 1 之前的方向；實際的突變以目錄（`guards` 為 `overhead-ui-followup-declaration 3.1`）為準。`hidden ≥ visible` 已不適用 |
| 設計 N7 | 改判定之後的 logic 測試與 11.4 兩條突變的結果不在證據裡 | 補上了（第 12.1 節） |

### 12.1 檢驗（審查修正之後）

Linux（192.168.3.20）gcc-14，`ci-linux`；證據在主 checkout `build/evidence/gyo2-overhead-ui-followup/`。

- 完整建置（merge `gyo2` f9cdf84e 之後，含 B4）：exit 0；`warning_gate.py check --platform linux-x64` 通過（`build-full.log`、`warn-full.txt`）。審查修正後重編的檔（`ClientWorld.cpp`、`HitFeedback.cpp`、`HitMarks.cpp` 與測試）0 個 `warning:`，門檻通過（`build-s4.log`、`build-final-inc.log`、`warn-final.txt`）。
- `ctest -L "cpu|shader"`：273 項中 272 通過，失敗的 1 項是第 11.6 節那兩列（已改，`test-cpu.log`）；之後 `object_fps_pvp.{logic,world,client.*}` 6/6 通過（`test-s3.log`、`test-s4b.log`）。審查修正只動 Object_PvP 的 Client 與它的測試，其他測試沒有重跑。
- Lavapipe 的 `-L gpu`：14/14 通過（`test-gpu.log`，審查修正之前；修正不碰 render）。
- L1（dispatch，head 6c30d13f）：run 46479986706，linux-x64、macos-arm64、windows-x64 都 success，CI gate success。
- 突變（D184：新的、find 在改動範圍、殺它的測試被改；這次把 #372 的全部一起重跑）：**54/54 killed**（`mut5.log`）。內容：#372 的 24 條 `pvp-overhead-*`（含 11.4 的 `pvp-overhead-settings-unchecked`）與 6 條 `pvp-marker-*`，這張卡的 24 條（含 11.4 的 `pvp-overhead-name-settings-unchecked`）。
