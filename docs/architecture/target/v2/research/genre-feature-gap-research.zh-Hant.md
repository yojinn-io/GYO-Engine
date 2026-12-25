<!-- batch: v8-research-genre-feature-gap -->
# Engine 與遊戲還缺的功能：和同類遊戲對照（`v8-research-genre-feature-gap`）

2026-12-26，研究卡，作者 Opus 5.6／high。上層：主會話（架構師）。只研究、只寫文件；沒有改程式、沒有建置、沒有執行遊戲。

**範圍**（使用者 2026-12-26 在本卡改定，原話）：

> 不是玩法和機制，是在現在我們缺的元素，和Engine或者遊戲中缺少的功能。例如：渲染、Voxel轉Mesh

> 那個voxel 轉 mesh，不單單技術上的 mesh，而是想無人深空的地板那種。看似普通mesh 但是有voxel構成。

所以治療、倒地、經濟、任務這類玩法規則不在這份裡。

- 程式照 `origin/master` `892d59f95`；標「天空分支」的照 `claude/pvp-map-sky-aa6cd6` `950ed569e`，還沒合併。
- 路徑省略：`game/`＝`games/object_fps_pvp/`，`render/`＝`engine/modules/render/include/engine/render/`。
- HANDOFF 的 `v8-product-pvp-hitbox-fit-played` 與 `v8-product-pvp-map-sky-q1-a` 還只在本機分支 `claude/handoff-1224`，沒有合併。
- 「沒有」指用 `git grep` 找過程式、沒有命中；沒有在畫面上驗證。

---

## 0. 結論

### 0.1 三句話

1. **畫面差，主因不是 Engine 缺渲染，是遊戲沒接。** Engine 已有陰影、環境光、SSAO、霧、bloom、粒子、拖尾、貼花；遊戲一個都沒用，整個畫面沒有光。
2. **Engine 真正缺的最大一塊，是平滑的 voxel 地面。** 碰撞、尋路、貼圖和地圖格式都要跟著改。好消息是正式地圖的地面沒有洞穴，可以走比較便宜的「高度圖」做法（第 2 節、Q1）。
3. **建議先有光，再做平滑地面。** 現在的明暗是把六個面的顏色寫死在調色盤裡，平滑的面用不了。先做地面也行，但工具要另外把明暗烘進去。

### 0.2 缺口總覽

(a) 核心缺了不成立；(b) 明顯提升，可以之後做；(c) 不建議現在做。大小只分小、中、大，不是時數。

```text
情況 1：Engine 有，遊戲沒接
├─ (a) 光與受光材質            中｜天空進行中；光已排，是它的第 2 個 PR
├─ (b) 開槍與命中的畫面效果     小｜槍口火光、曳光、彈孔、火花；沒有排
└─ (b) 霧、陰影、SSAO、bloom    小～中｜延後，看過光之後再決定

情況 2：Engine 沒有
├─ (b) 平滑 voxel 地面          中～大｜使用者點名；已登記，沒有排（第 2 節）
├─ (b) UI 框的圓角與邊框        中｜使用者已同意另開 Engine 卡；觸發已到，還沒開
├─ (b) 室內比室外暗             中｜沒有排；光做完之後就會看到這個問題
├─ (b) 手把                     中｜沒有排
├─ (b) 鄰近語音                 大｜沒有排
└─ (c) 布娃娃與剛體、即時 GI、DLSS／FSR、串流載入

情況 3：Engine 的機制夠用，遊戲層還沒寫
├─ (a) 延遲補償                 中｜要不要做，使用者還沒回答
├─ (b) 改鍵                     小～中｜沒有排
├─ (b) 水面                     中｜沒有排；和平滑地面一起想
├─ (b) 草與植被                 中｜沒有排；等地面與貼圖
└─ (b) 天氣、日夜               中～大｜延後；會變的天空要 Engine 補一塊

情況 4：機制都有，內容沒做（清單在 art-gap-research.zh-Hant.md，不重列）
└─ 地圖貼圖、場景物件模型、8 方向移動動畫、背景音樂、主選單與 loading 的圖
```

「平滑 voxel 地面」標 (b)，是照定義判的：方塊地面的撤離射擊玩得起來。但它是使用者點名的方向，又是碰撞、尋路、貼圖三件事的底，所以排進前五項。

### 0.3 建議的順序（5 項）

| 順序 | 做什麼 | 插在哪裡 | 為什麼 |
|---|---|---|---|
| 1 | **天空 → 光** | 不變：天空的第 1 個 PR 合併、使用者看過後接第 2 個 PR | 後面每一項的外觀都靠它 |
| 2 | **UI 框的圓角與邊框** | 現在就能開；和第 1 項不碰同樣的檔 | 使用者 12-22 已同意另開卡；新版的畫面正在做，越晚補越要重看 |
| 3 | **開槍與命中的畫面效果** | 光合併之後，和第 2 輪的怪物並行 | 機制都有了，只差遊戲接上；打怪物時最常看到 |
| 4 | **平滑 voxel 地面** | 第 2 輪之後、第 3 輪（Boss、解謎）之前；先做一次只看外觀的試作 | 會動到地圖上每樣東西的高度；放的東西越多，之後重看越多 |
| 5 | **延遲補償** | 使用者打過移動目標、決定要做之後；最晚在第一次跨網路試打之前 | 本機感覺不到，跨網路才會打不中 |

### 0.4 最可能說錯的地方

- **「高度圖就夠」只對現在這張正式地圖成立。** 以後要是畫了天然洞穴或往內凹的懸崖，這個做法就不夠，要換成較貴的那一種。
- **第 4 項的大小。** 沒有做過試作。三角形的數量是從地圖資料算的，沒有量過畫面時間、載入時間與碰撞的成本。
- **別款遊戲的欄位有很多「未確認」。** PCGamingWiki、Steam 公告、Unreal 與 Epic 的訪談都讀不到內容（第 4.3 節）。「至少 N 款」只算讀到原文的。
- **「先有光」是從程式推論的**，沒有在畫面上比過。

---

## 1. 我們現在有什麼

### 1.1 情況 1：Engine 有，遊戲沒接

`git grep` 遊戲的 `src`、`include`：光、陰影、`Skybox`、環境圖、bloom、霧、TAA、粒子、拖尾、貼花、`StandardMaterial`、`VisibilityRange`，全部 0 處。遊戲的 `Mesh3d` 都用不受光的內建材質（貼圖 × 顏色）。

| 功能 | Engine | 遊戲 | 規劃 |
|---|---|---|---|
| 天空 | 有，`render/Drawables.hpp` 的 `Skybox`（#468） | 純色 `kSky`（`game/src/client/ClientWorld.cpp:182`） | **做到一半**：天空分支，第 1 個 PR |
| 受光材質、環境光 | 有，`render/StandardMaterial.hpp`、`render/Environment.hpp` | 沒有 | **已排**：天空宣告第 4 節，第 2 個 PR；使用者 12-26 定「天空先做、光之後再做」 |
| 距離霧 | 有 | 沒有 | **延後**：第 2 個 PR 合併，且使用者覺得 150 m 外的地形消失得太突然（天空宣告第 7 節） |
| 平行光與陰影、SSAO、bloom | 有，`render/Lights.hpp`、`render/Shadows.hpp`、`render/Bloom.hpp` | 沒有 | **延後**：使用者看過第 2 個 PR 後覺得要（同上） |
| 反鋸齒、亮度 | 有 | 沒有 | **已排**：設定頁第 2 個 PR |
| 粒子、拖尾、貼花 | 有，`render/Effects.hpp`（#418、#440、#446、#478） | 沒有 | 沒有排 |
| 視錐剔除、instancing、LOD 切換 | 有 | 視錐剔除已用；LOD 沒用 | 遠景的代理網格延後（大地圖宣告 5.2.2） |

### 1.2 情況 2：Engine 沒有

「誰該提供」照 AGENTS §1：Engine 只給機制，作者能處理的留給作者。

| 功能 | 證據 | 誰該提供 | Bevy | Godot |
|---|---|---|---|---|
| voxel 轉平滑的面 | `voxel_map` 的面只有六個方向 | **工具**（作者這一側） | 核心沒有（搜 marching cubes、surface nets、transvoxel：0 處） | 核心沒有，靠外掛 |
| 斜面的碰撞（高度場、三角網格） | `physics-3d.zh-Hant.md`〈範囲の限界〉：沒有三角網格 | **Engine** | 核心沒有物理；avian 有 `trimesh`（`avian/src/collision/collider/parry/mod.rs:917`） | `scene/resources/3d/concave_polygon_shape_3d.h` |
| 頂點帶顏色 | `engine/modules/model/include/engine/model/ModelData.hpp:103-115` 只有位置、法線、uv、切線 | **Engine** | `ATTRIBUTE_COLOR`（`bevy_mesh/src/mesh.rs:409`） | 材質另有三方向投影（`scene/resources/material.h:577`） |
| 下坡貼著地面 | `MoveAndSlide` 明寫不含貼地 | **遊戲**（`physics-3d.zh-Hant.md` 第 3 節已定） | 核心沒有 | `apply_floor_snap`（`scene/3d/physics/character_body_3d.h:50`） |
| UI 的圓角與陰影 | `gyo.ui` 只畫純色矩形、圖、字 | **Engine** | `BorderRadius`、`BoxShadow`（`bevy_ui/src/ui_node.rs:2944`、`:3323`） | `scene/resources/style_box_flat.h` |
| 局部的環境光 | 一台相機只有一張環境圖（RC-C3-2） | **Engine** | `bevy_pbr/src/light_probe/`、`lightmap/` | `scene/3d/reflection_probe.h`、`lightmap_gi.h` |
| 手把 | `engine/modules/input` 只有鍵盤、滑鼠、文字；`plugins/` 沒有讀手把的程式 | **Engine** | `Gamepad`（`bevy_input/src/gamepad.rs:376`） | `core/input/` |
| 隔牆變悶、殘響 | `Mixer.hpp` 的一次播放只有左右音量、循環、起點 | **Engine**；使用者決定不擴大（第 5 節） | 核心只有左右位置 | 有：`area_3d.h:138-140` 的殘響、`audio_stream_player_3d.h:111` 的距離濾波 |
| 剛體、布娃娃 | 〈範囲の限界〉：沒有剛體 | Engine 或 Plugin | 核心沒有 | `rigid_body_3d.h`、`physical_bone_3d.h` |
| GPU 蒙皮 | 骨架變形在 CPU 算（`render.zh-Hant.md` RC-RD 6） | **Engine**；量到成為瓶頸才換 | `bevy_pbr/src/render/skinning.wesl` | `skeleton.glsl` |
| 語音、影片播放 | `git grep` 0 處 | Engine 或 Plugin | 核心沒有查到 | 有麥克風擷取（`audio_effect_capture.h`） |

**合併面的網格化不是缺口。** 「Voxel 轉 Mesh」另一個常見的意思，是把相鄰的同色方塊併成大面再畫。這件事已經有了：地圖工具在做（`tools/voxel_map_editor/src/MapBuild.cpp:98` 的 `Greedy`），遊戲逐 region 畫。使用者說明過，要的是第 2 節那一種。

### 1.3 情況 3、4：遊戲層與內容

- 聲音：11 個短音效，有左右、距離衰減、隔牆音量 ×0.25；沒有音樂、沒有環境音。
- 設定：解析度、視窗、VSync、名字、滑鼠靈敏度、效能顯示（`game/include/object_fps_pvp/client/Settings.hpp`）。音量在設定頁第 2 個 PR。沒有改鍵。
- 延遲補償：Client 送出的輸入已經帶著「當時畫面的時間」，伺服器也收下了，但沒有拿來倒回。
- 場景物件（箱子、門、商人）畫成方塊；怪物第一版也用方塊，使用者說之後替換。
- 動畫：分層、遮罩、狀態的機制有；8 方向移動等使用者的動畫包，左手 IK 排在它之後。

---

## 2. 平滑的 voxel 地面

### 2.1 要的是什麼

**用遊戲的例子**：小林從溫泉街走上後山。現在的山坡是一階一階的方塊，每階 0.5 m；玩家不會自動跨階，每一階都要按跳。要的是一片連續的斜坡，直接走上去。畫地圖的人在 Goxel 裡仍然是放方塊。

正式地圖的資料支持這個說法。只看 `S1 | Land and creek`（地面和溪）這一層，每對水平相鄰的地面格裡：

- **21.8% 剛好差一階**（96,419／441,750 對）。
- 整張地圖差一階的有 99,963 對，其中 96.5% 兩邊都在這一層。樓梯那一層自己只有 352 對。

使用者在 Goxel 裡就能先看大致的樣子：View 面板勾「Marching Cubes」再勾「Smooth」（`goxel/src/gui/view_panel.c:61-67`）。那是 Goxel 自己的演算法，我們做出來的不會完全一樣。

### 2.2 別人怎麼做

| | 底層資料 | 怎麼變成平滑的面 | 能不能挖 |
|---|---|---|---|
| **No Man's Sky** | voxel | 5.0（2024-07）改用 dual marching cubes，官方說頂點較少、生成較快、省記憶體〔S1〕 | 能（一般認知，沒有讀到原文） |
| **Enshrouded** | voxel | 從 voxel 產生一般的多邊形，再磨圓；地圖是手工做的，不是程序生成〔S2，媒體的技術測試〕 | 能〔S2〕 |
| **Voxel Tools**（Godot 外掛） | 每格存「離表面多遠」 | Transvoxel（marching cubes 加上不同精細度之間的接縫）〔S3〕 | 能〔S3〕 |
| **我們** | 每格只有「有或沒有」和顏色 | 相鄰的同色面併成大矩形 | 不能 |

- **他們要處理洞穴、懸空和挖掘，所以用任意形狀的面。** 我們不一定需要。
- **平滑靠的是「離表面多遠」，不是「有或沒有」。** 直接拿方塊轉，斜坡會變成固定角度的鋸齒，要先柔化。
- **平滑的面沒有現成的貼圖座標。** Voxel Tools 用三個方向投影貼圖，照坡度混合草和岩石。
- Transvoxel 的作者聲明沒有專利，查表資料是 MIT 授權〔S4〕。Goxel 是 GPL-3.0，它的程式不能抄進來。

### 2.3 兩種做法

**正式地圖的地面沒有洞穴。** S1 有 220,875 個露出地面的格柱，每一柱恰好只有一個朝上的面。也就是說，地面可以寫成「每個位置一個高度」。

| | 高度圖 | 任意形狀 |
|---|---|---|
| 怎麼從方塊得到 | 取每一柱的高度，再柔化 | 換算成「離表面多遠」，再用 surface nets 或 dual marching cubes 產生三角形 |
| 天然洞穴、內凹的懸崖 | 做不到；要用方塊或模型補 | 做得到 |
| 碰撞 | 高度場。參考：`parry/src/shape/heightfield3.rs:67`、`JoltPhysics/Jolt/Physics/Collision/Shape/HeightFieldShape.h:118` | 三角網格，還要處理「卡在相鄰三角形的接縫」。參考：`parry/src/shape/trimesh.rs:501`、`JoltPhysics/.../MeshShape.h:63` |
| 地圖格式 | 每個 region 多一張高度與材質的表 | 三角形的清單，很可能要改成二進位 |
| 地面的三角形（正式地圖） | 約 44 萬 | 約 79 萬 |
| 大小 | 中～大 | 大 |

參考數字：現在整張圖是 260,546 個三角形、33,022 個碰撞盒、6.8 MB 的 region 檔。如果連建築也全部變平滑，約 134 萬。這些是從資料算的，畫面時間與記憶體沒有量。

### 2.4 要改哪裡

```text
Goxel 的方塊（不變）
   ▼
(a) 地圖工具   地面的圖層 → 平滑的面；建築與隧道留方塊          新
   ▼
(b) 地圖格式   現在只寫得下六個方向的矩形和盒子                 要升版
   ├─► (c) 碰撞   physics_3d 加新形狀；膠囊與射線都要能打        新
   ├─► (d) 尋路   逐格檢查「站不站得下」的那一步要重做           改
   ├─► (e) 畫面   頂點要能帶「這裡是草還是岩石」                 新
   └─► (f) 移動   最陡能站幾度、下坡時貼著地面走                 改
```

- **歸屬**：批次表寫「歸屬未判」。這裡建議**轉換歸工具，格式與碰撞歸 Engine，材質與移動規則歸遊戲**。依據是 VM-2（Engine 不烘焙，`voxel-map.zh-Hant.md`），Bevy 與 Godot 的核心也都不含這種轉換。
- **(b) 碰到既定的替換條件**：RC-VM1（碰撞要斜坡）、RC-VM2（頂點要有自己的屬性）。照規則由使用者決定，不是小修。
- **(c)** 現在膠囊只能對軸對齊的盒子掃過。新形狀的結果要在 Windows 與 Linux 逐位元相同，否則玩家的預測和伺服器會對不上。
- **(d)** Recast 本來就吃三角形，現在是刻意改用方塊（`plugins/recast/src/adapters/recast/WalkableSurface.cpp:16-18`）。難的是工具自己加的逐格檢查（`navigation-declaration.zh-Hant.md:114`）。
- **(f)** `kGroundNormalY`（`game/src/world/PvpWorld.cpp:403`）現在沒有作用，有了斜坡才開始管用。

### 2.5 會碰到的難處

- **接縫。** 平滑的地面碰到方塊的房子或隧道口，交界會有縫或突起。地面沒有蓋到的格柱有 29,125 個（道路、建築、地下的開口），每一種都要設計怎麼接。
- **溪和地面在同一層。** 要做水面時，不能用圖層名分出來，要靠顏色，或請使用者把溪拆成另一層。
- **東西的高度。** 箱子、出生點、撤離點、怪物的位置照現在的方塊地面擺，地面變了要逐一看過。

---

## 3. 其他缺口

每項寫：沒有它會遇到什麼；別家；和已定規則有沒有衝突；要動哪裡。

### 3.1 光（(a)，已排）

- **沒有它**：小林站在溫泉街，朝太陽和背太陽的牆一樣亮；遠處的房子和近處的房子疊成一片，看不出距離。
- **別家**：讀到原文的至少 3 款有動態的間接光：Hunt〔S5〕、ARC Raiders〔S6〕、Enshrouded〔S2〕。
- **可以沒有的部分**：即時 GI。ARC Raiders 也沒有用 Unreal 的 Lumen〔S6〕。
- **要動**：遊戲層。協議、存檔不動。

### 3.2 室內比室外暗（(b)）

- **沒有它**：光做完之後，旅館走廊會和外面的街道一樣亮。天空宣告第 4 節已經寫明這個限制。
- **不會自己好**：天空的光不看陰影，只看遮蔽值（`engine/modules/render/shaders/Pbr.hlsli:239-256`）；開陰影不會讓室內變暗。SSAO 主要讓牆角變暗，不會讓整個房間變暗。
- **三條路**：
  - (a) 加一盞平行光和陰影，把天空的光調低。Engine 都有；但太陽已經在天空圖裡，要先處理算兩次的問題。
  - (b) 每棟房子自己的環境光（RC-C3-2）。Bevy 的做法要 SDL_GPU 沒有的功能，得另外設計。
  - (c) 地圖工具先算好每個面看得到多少天空，存進地圖。和平滑地面要改的是同一個格式，可以一起改。
- **建議**：先看過光的 PR 再選；要做平滑地面的話，傾向 (c)。

### 3.3 開槍與命中的畫面效果（(b)）

- **沒有它**：有人在 60 m 外朝你開槍，你聽到聲音、看到受擊方向，但看不到火光，也看不到子彈打在哪面牆上。打偏時不知道偏左還是偏右。
- **別家**：沒有逐款查；Tarkov 的公告有提到貼花的效能改善〔S7〕。
- **衝突**：沒有。效果只是呈現，不進判定。Engine 的機制夠用，作者能處理。
- **要動**：遊戲層與素材（火光、煙、彈孔的圖）。協議看起來不用動：伺服器已經把每個玩家最後一槍的結果（打中什麼、多遠）送給 Client（`game/include/object_fps_pvp/world/Components.hpp:96-104`、`game/src/world/PvpWorld.cpp:2413`），加上那個玩家的朝向就能算出彈著點。沒有打中東西的那一槍怎麼畫，開卡時再查。

### 3.4 延遲補償（(a)，使用者還沒回答要不要做）

- **沒有它**：對方在你的畫面上跑過門口，你對準開槍，伺服器上對方已經走過去了，判定沒中。延遲越高，要提前瞄越多。
- **為什麼標 (a)**：這是本文件的判斷，前提是最終產品會跨網路對戰。只在本機或區域網路玩時，沒有它也成立。
- **成熟的做法**：伺服器保留最近的位置，判定時倒回開槍那一刻。lightyear（`crates/integration/avian/src/lag_compensation/history.rs:27-72`）與 Unity Netcode（`Runtime/Physics/PhysicsWorldHistory.cs:26`）都有。
- **別家**：六款撤離射擊有沒有做，沒有讀到官方說明，未確認。
- **已定的**：由模式資料開關，核心 PvP 關（`feature-lines.zh-Hant.md` PV3 那一列）。12-25 使用者試過命中形狀後，「打移動目標的感覺」還沒回答（HANDOFF `v8-product-pvp-hitbox-fit-played`）。那一題在別的卡上，這裡不重問。
- **要動**：遊戲的命中判定與歷史。`limb-damage-research.zh-Hant.md:146` 分析過：Engine 的機制夠用，協議不用改。批次表仍寫「歸屬未判」。

### 3.5 UI 框的圓角與邊框（(b)，已同意開卡）

- **沒有它**：設計稿的面板有圓角，現在畫出來都是直角純色塊。
- **狀態**：背包改版的 Q5 選了「不等，另開 Engine 卡」（HANDOFF `v8-arch-gyo2-1222-inventory-ui-approved`），觸發是背包第 1 個 PR 合併，已經到了（#592）。批次表那一列還寫「未排」，是舊的。
- **要動**：`gyo.ui` 的文件格式、繪製、UI 編輯器。

### 3.6 改鍵與手把（(b)）

- **沒有它**：左撇子或鍵盤配置不同的玩家不能玩；在 Steam Deck 上測試時沒有輸入可用。
- **別家**：ARC Raiders 支援手把，Tarkov 不支援〔S8，第三方〕。Marathon 有改鍵〔S9〕。所以手把不是這個類型的必要條件；改鍵比較便宜，先做。
- **已有的紀錄**：背包宣告寫「按鍵改成資料檔」等要讓玩家改鍵時做，這是前置。互動研究把改鍵列為 Module 候選，歸遊戲還是 Module 未判。
- **要動**：改鍵是輸入對應、設定檔、設定頁。手把是 Engine 的 input 與 `sdl_window`，再加上瞄準輔助的規則。

### 3.7 水面（(b)）

- **沒有它**：正式地圖有一條溪，現在畫出來和地面一樣是不透明的方塊。
- **別家**：讀到原文的至少 2 款重做過水面：Hunt〔S5〕、No Man's Sky〔S1〕。
- **可以先做的版本**：半透明、會動的平面，不做浮力和游泳。
- **要動**：遊戲的材質；地圖資料要能標「這是水」。平滑地面會改地圖格式，兩件事一起想，格式只改一次。

### 3.8 草與植被、天氣、日夜（(b)）

- **沒有它**：後山是光禿禿的一片，沒有能躲的草叢；每一局的天色都一樣。
- **別家**：Tarkov 重做草與遠處的樹〔S7〕；Hunt 的霧限制視線、雨和雷蓋過腳步聲〔S5〕；Delta Force 有一張圖有動態天氣〔S10〕。
- **注意**：草和霧會影響誰看得到誰。如果畫質設定能關掉草，關掉的人就佔便宜，這要當成規則來定。
- **先後**：草等平滑地面；天氣等光。會變的天空要 Engine 補執行時的濾波（RC-C3-1）。

### 3.9 鄰近語音（(b)，往後放）

- **沒有它**：遇到陌生人時只能開槍，不能喊話談和。
- **別家**：Marathon 原本不做，後來加上〔S9〕；ARC Raiders 有語音，說是鄰近語音的是第三方〔S8〕。
- **要動**：麥克風擷取、壓縮、網路通道、禁言與檢舉。對外開放前意義不大。

### 3.10 不建議現在做（(c)）

| 功能 | 誰有 | 為什麼不做 |
|---|---|---|
| 布娃娃、剛體 | ARC Raiders 的敵人是物理模擬加機器學習的步態，5～10 人做了好幾年〔S11〕 | 成本高。倒地可以先用多段死亡動畫（已列）；等第一個真的要滾動的東西出現再說 |
| 即時 GI | Hunt、ARC Raiders、Enshrouded | 先把天空的光接上，再看差多少 |
| DLSS／FSR | Tarkov、Hunt、No Man's Sky〔S1、S5、S7〕 | 250 m 圖在內顯上，每幀的中位數 0.18 ms（大地圖宣告 5.2.1），那時沒有光照；接上光之後重量，變慢才考慮 |
| 地圖串流、遠景 LOD | No Man's Sky | 1 km 的合成圖量過，在門檻內（同上 5.2.2）。地面的三角形變多後要重量 |

---

## 4. 對照的遊戲與出處

### 4.1 選了哪 8 款

- **同類 6 款**：Escape from Tarkov、Hunt: Showdown 1896、ARC Raiders、Delta Force、Gray Zone Warfare、Marathon。都是撤離射擊，或有撤離模式。
- **地形 2 款**：No Man's Sky（使用者指定的樣子）、Enshrouded（手工做的 voxel 地圖，和我們的做法最近）。
- **沒選**：Dark and Darker（近戰奇幻，公告多半是數值與修正，查到的技術資料少）、The Cycle: Frontier（沒有查）。Deep Rock Galactic 查過，開發者的文章說明了洞穴怎麼挖出來，但沒有說執行時的地形資料是什麼，所以不拿來當平滑 voxel 的例子。

### 4.2 對照表

「有」＝讀到原文；「第三方」＝不是開發者說的；「—」＝**未確認**，不等於沒有。

| | 我們 | Tarkov | Hunt | ARC Raiders | Delta Force | Gray Zone | Marathon | NMS | Enshrouded |
|---|---|---|---|---|---|---|---|---|---|
| 版本時期 | 2026-12 | 1.3.5.0（2026-11） | 1896（2024-08） | 2025-11 | 1.037.105（2025-09） | 0.3.5.0（2025-11） | 2025-12～2026-03 | 5.0（2024-07） | 搶先體驗（2024-01） |
| 動態的間接光 | 沒有 | — | 有 | 有 | — | — | — | — | 有 |
| 天氣或日夜 | 沒有 | 季節 | 有 | 雨聲 | 有一張圖 | 有 | — | 有 | — |
| 重做過水面 | 沒有 | — | 有 | — | 只讀到修正 | — | — | 有 | — |
| DLSS／FSR | 沒有 | 有 | 有 | — | — | — | — | DLSS | — |
| 聲音遮擋或殘響 | 只降音量 | 遮擋 | CrySpatial、slapback | — | 殘響 | — | — | — | — |
| 語音 | 沒有 | — | — | 第三方 | 隊伍 | — | 鄰近 | — | — |
| 手把 | 沒有 | 第三方：不支援 | 有主機版 | 第三方 | 有主機版 | — | 有主機版 | — | — |
| 物理模擬的敵人 | 沒有 | — | — | 有 | — | — | — | — | — |
| 平滑的 voxel 地面 | 沒有 | — | — | — | — | — | — | 有 | 有 |

### 4.3 出處（查閱日都是 2026-12-26）

- **S1** No Man's Sky 官方，Worlds Part I：<https://www.nomanssky.com/worlds-part-I-update/>。生成流程的順序（voxel → 多邊形 → 貼圖 → 放東西 → 模擬）見 GDC 2017 簡介：<https://gdcvault.com/play/1024265/>；演講影片沒有看。「能挖」這一格沒有在這兩頁讀到，是一般認知。
- **S2** PC Games Hardware，Enshrouded 技術測試，2024-01-28，第 1～3 頁：<https://www.pcgameshardware.de/Enshrouded-Spiel-74267/Specials/Test-Release-Steam-Gameplay-1438724/>。是搶先體驗版，不是 1.0。
- **S3** Voxel Tools 文件：<https://voxel-tools.readthedocs.io/en/latest/smooth_terrain/>
- **S4** Transvoxel：<https://transvoxel.org/>；授權：<https://github.com/EricLengyel/Transvoxel/blob/main/LICENSE>
- **S5** Hunt 1896：官方 <https://huntshowdown.com/news/introducing-hunt-showdown-1896-out-now-on-pc-ps5-xbox-series-x-s>（2024-08-15）；PC Games Hardware 第 1～4 頁 <https://www.pcgameshardware.de/Hunt-Showdown-Spiel-54416/Specials/1896-Test-Benchmarks-Crytek-Cryenngine-Settings-1453699/>（2024-08-19）；Crytek 訪談 <https://www.shacknews.com/article/141007/choir-of-one-catalysts-destiny-2>（2024-08-17）
- **S6** ARC Raiders 的 RTXGI 與沒用的 Unreal 功能，iXBT 轉述 Digital Foundry，2025-11-09：<https://ixbt.games/en/news/2025/11/09/arc-raiders-pokazala-rekordnuiu-proizvoditelnost-na-pk-obzor-digital-foundry.html>。二手資料。
- **S7** Tarkov 1.3.5.0，2026-11-24，二手整理：<https://www.gameleap.com/articles/escape-from-tarkov-1-3-5-0-patch-notes-all-changes>；聲音遮擋（0.16.7.0，2025-06-23）：<https://www.pcgamesn.com/escape-from-tarkov/update-audio-overhaul>
- **S8** Turtle Beach（周邊廠商的部落格）：手把 <https://www.turtlebeach.com/blog/is-there-controller-support-in-arc-raiders-on-pc-explained>（2025-11-12）；語音 <https://www.turtlebeach.com/blog/arc-raiders-is-there-proximity-chat-answered>（2025-11-05）
- **S9** Marathon：鄰近語音 <https://blog.playstation.com/2025/12/15/marathon-vidoc-highlights-the-extraction-shooters-dark-world-and-survival-challenge>；改鍵與規格 <https://www.playstation.com/en-za/support/games/marathon-support/>
- **S10** Delta Force 1.037.105，2025-09-23：<https://mp1st.com/title-updates-and-patches/delta-force-new-season-update-war-ablaze-console-patch-1-037-105>
- **S11** ARC Raiders 敵人的移動：4Gamer 的 GDC 報導（2026-03-12）<https://www.4gamer.net/games/609/G060942/20260312064/>；80.lv 訪談（2026-03-31）<https://80.lv/articles/inside-the-magic-of-machine-learning-that-powers-enemy-ai-in-arc-raiders>
- **S12** Gray Zone Warfare 0.3.5.0 新聞稿，2025-11-06：<https://www.gamespress.com/MADFINGER-GAMES-ANNOUNCES-TRANSITION-TO-UNREAL-ENGINE-55-ALONGSIDE-THE>
- **S13** ARC Raiders 官方談聲音（雨聲、環境音），2025-09-03：<https://arcraiders.com/news/soundscapes-blog>

**讀不到的**：PCGamingWiki（六款都拒絕）、Unreal 的 ARC Raiders 與 Deep Rock Galactic 訪談、Epic 的 Delta Force 訪談、Gray Zone 的 Steam 公告、Tarkov 官方的聲音公告。所以畫質選項、手把、語音這幾列空得多。

---

## 5. 使用者已經決定的，不當成缺

| 項目 | 決定 | 出處 |
|---|---|---|
| 聲音傳播（隔牆、繞門） | 11-29：現在夠用，重心放在遊戲系統和渲染 | HANDOFF `v8-arch-gyo2-overhead-ui-o9` |
| 當機紀錄（minidump、呼叫堆疊） | 11-18：先不做商業級別的崩潰日誌，也不排後續。一般的日誌檔在設定頁第 3 個 PR。那時還沒有要給外部的人試玩；到時前提可能變了 | HANDOFF `v8-arch-gyo2-broken-world-ends-product`、`logging-declaration.zh-Hant.md:68` |
| 光和天空一起做 | 12-26：天空先做、光之後再做 | HANDOFF `v8-product-pvp-map-sky-q1-a` |
| 遠景的代理網格 | 11-26：往後排 | 大地圖宣告 5.2.2 |
| 地圖貼圖 | 等地圖 mesh 轉化 | `art-gap-research.zh-Hant.md` MP5（#424 Q4 C） |
| 預錄影片 | 12-09：過場用遊戲內即時播的鏡頭，不選預錄影片 | HANDOFF `v8-research-art-gap-q1-q5` Q1 |
| 物品、武器的圖示 | 12-03：先維持文字，正式地圖時再看 | HANDOFF `v8-research-asset-inventory-q1-q5` Q2 |
| 玩家自動跨階 | 12-23：怪物能跨 0.5 m，玩家不變 | HANDOFF `v8-arch-gyo2-1223-navigation-approved` |
| 防作弊、加密 | 現在不考慮，上線前再議 | HANDOFF `v8-arch-gyo2-direct-connect-and-kick-old` |
| 場景編輯器、無縫的門（#429） | 先放著 | HANDOFF〈方針〉 |

平滑地面會影響「玩家自動跨階」的結果：斜坡能直接走上去，樓梯仍然要跳。

---

## 6. 使用者的決定

**2026-12-26 使用者在本卡決定，原話「三題都照建議」**：

- **Q1-A**：平滑的地面用高度圖。天然洞穴與內凹的懸崖不在範圍內。
- **Q2-A**：排在第 2 輪之後、第 3 輪之前；光合併後先做一次只看外觀的試作。
- **Q3-A**：開槍與命中的畫面效果，光合併之後開一張卡，和怪物並行。

各張卡的動工還沒有核准。下面保留當時的選項與理由。

### Q1　平滑的地面要做到哪個程度？

- **哪件事**：第 0.3 節第 4 項，還沒開卡；這題決定那張卡做什麼。
- **現在**：地面是 0.5 m 的方塊，每一階都要跳；遊戲中不會變。
- **為什麼要決定**：三種做法的碰撞和地圖格式都不同，之後換要重做那兩塊。使用者要的是「看似普通 mesh，但由 voxel 構成」，沒有說要不要洞穴、能不能挖。
- **A　高度圖。** 每個位置一個高度，山坡和溪谷都平滑。仍然從 Goxel 的方塊轉來。天然洞穴和內凹的懸崖做不到，要用方塊或模型補。大小：中～大。
- **B　任意形狀，遊戲中不會變。** 洞穴、拱門、懸空都平滑，最接近無人深空的外觀。碰撞要做三角網格。大小：大。
- **C　任意形狀，而且遊戲中能挖開。** 每次挖都要更新碰撞與尋路，並同步給所有玩家。大小：比 B 再大很多，而且推翻「Engine 不烘焙」（VM-2）。
- **建議 A。** 現在的正式地圖沒有天然洞穴，A 就能做到要的樣子。如果打算畫大型的天然洞穴，一開始就選 B，不要先做 A。
- **不建議的捷徑**：只換畫面、碰撞留方塊，腳會浮空或陷進地面，子彈會打在看不見的角上。只想解決「每階都要跳」的話，讓玩家也能跨 0.5 m 就夠，但外觀不變。
- **文件**：[本頁](genre-feature-gap-research.zh-Hant.md)第 2.3 節。

### Q2　平滑地面排在什麼時候？

- **哪件事**：現有的順序是第 2 輪（怪物、尋路、掉落）→ 第 3 輪（任務、解謎、Boss）；平滑地面已登記，沒有排。
- **現在**：沒有時間點。地圖貼圖也在等它。
- **為什麼要決定**：越晚做，地圖上放的東西越多，要重新對高度的也越多；越早做，會擋住怪物。
- **A　第 2 輪之後、第 3 輪之前；光合併後先做一次只看外觀的試作。** 試作拿一塊後山轉成平滑的面給使用者看，不改遊戲規則。代價：第 3 輪往後移。
- **B　現在就做，排在怪物前面。** 代價：第 2 輪停下來；那時還沒有光，工具要另外把明暗烘進地面才看得出起伏。
- **C　Boss 之後。** 代價：Boss 房、解謎機關都放好了才換地面，全部要重看。
- **建議 A。**
- **文件**：[本頁](genre-feature-gap-research.zh-Hant.md)第 0.3、2.5 節。

### Q3　開槍與命中的畫面效果，要不要現在排？

- **哪件事**：槍口火光、曳光、彈孔、火花；沒有卡，之前的美術研究寫「沒有產品批」。
- **現在**：Engine 的粒子、拖尾、貼花都合併了，遊戲沒有用。開槍只有聲音、手臂動畫和命中標記。
- **為什麼要決定**：第 2 輪要開始打怪物。沒有效果時，很難看出打中哪裡。
- **A　光合併之後開一張卡，和怪物並行。** 代價：多一張卡佔合併的順序；火光的亮度要在有光的畫面上調，所以排在光之後。
- **B　等正式地圖那一期和其他美術一起做。** 代價：整個第 2 輪都在沒有效果的情況下試打。
- **建議 A。** 只動遊戲層，素材可以先用程式產生的簡單圖。
- **文件**：[本頁](genre-feature-gap-research.zh-Hant.md)第 3.3 節。

### 自己判的（使用者可以推翻）

- **只有地面變平滑，建築、樓梯、道路、隧道留方塊。** 使用者說的是「無人深空的地板那種」；而且柔化會讓 0.5 m 的薄牆變形或消失。正式地圖的圖層已經把地面分開。
- **不碰不同精細度的接縫**：250 m 的圖還不需要。

---

## 7. 數字怎麼來的

- 第 2 節的數字是讀 repo 的地圖資料與使用者本機的 `Kiriyu_Extraction_250m.gox` 算的，沒有執行遊戲。程式與輸出在主 checkout 的 `build/evidence/v8-research-genre-feature-gap/`：`faces`（面與三角形）、`terraces`（高低差）、`layers`（分圖層，對抗式檢查寫的，作者重跑過）。三支對「露出的格面 922,230」「朝上的面 324,318」的結果一致。
- 三角形的估計：高度圖＝朝上的格面 × 2，不含陡坡側面與接縫；任意形狀＝露出的格面 × 2，扣掉每一柱最底下看不到的面。
- 畫面時間引用大地圖宣告 5.2.1、5.2.2，在 Radeon 680M 上量的，那時沒有光照，也不是完整的遊戲畫面。

## 8. 對抗式檢查

2026-12-26，另一個 Opus／high 的 Agent 檢查初稿，只拿到文件與原始要求。必改 3 條、該改 9 條、小事 6 條，作者逐條查過再處理。改變結論的是這三條：

- 當機紀錄原本列成缺口；使用者 11-18 已決定不做，移到第 5 節。
- 平滑地面原本只寫三角網格一種做法；地面沒有洞穴，補上較便宜的高度圖，成為 Q1 的建議。
- 原本寫開陰影就能讓室內變暗；照程式不成立，改成獨立的缺口（第 3.2 節）。

改寫後的版本沒有再檢查一次。沒有採納的一條：ARC Raiders 的 DLSS／FSR 只在搜尋摘要看到，沒有讀到原頁，維持「未確認」。

---

## 9. 和 12-09 的美術缺口研究對照

對象：`art-gap-research.zh-Hant.md`（#464）。使用者 2026-12-26 要求對比（原話「這個以前也有一張研究卡在做，你可以做一個對比。」）。使用者沒有指名是哪一張；作者找過文件與會話，這一張的主題最接近。沒有找到專門研究平滑地面的卡。

| | #464（12-09） | 本頁（12-26） |
|---|---|---|
| 問的事 | 缺哪些美術、CG、模型 | Engine 與遊戲缺哪些功能 |
| 比的對象 | 自己的計畫：哪一批會被擋住 | 8 款遊戲、Bevy、Godot |
| 光、天空、霧 | Engine 有、產品一個都沒接（EV3） | 相同；天空已在做，光已排 |
| 槍口火光、彈孔 | 缺，沒有產品批（第 4.4 節） | 相同；Q3-A 已決定排進來 |
| 地圖材質貼圖 | 等「地圖 mesh 轉化」（MP5） | Q1-A 定了做法，**等的條件到了**，見下 |
| 平滑地面 | 只提到名字 | 第 2 節整節 |
| UI 框、手把、改鍵、延遲補償、水、語音 | 沒有提 | 新列 |
| 場景物件的模型、怪物、2D 圖 | 逐件列出，有使用者的決定 | 只引用 |

**對照後要注意的四件事**：

- **地圖貼圖可以開始談了。** 12-03 決定等「地圖 mesh 轉化」定了再一起決定。平滑的地面要能帶「草還是岩石」，正好是貼圖的入口。建議在外觀試作時一起看：同一塊後山，一份只有顏色、一份有貼圖。
- **平滑地面和方塊的場景物件不衝突。** 12-09 的 Q3 B 決定場景物件用 Goxel 做方塊模型；本頁也讓建築留方塊。所以平滑的只有地面，其他都是方塊風格。這個搭配好不好看，試作時要一起擺進去看。
- **地圖編輯器看不到平滑的樣子。** 編輯器的設計稿寫 Marching Cubes「不採」，理由是和遊戲讀的格式無關（`docs/voxel_map_editor/design.zh-Hant.md:244`）。Q1-A 之後這個理由不成立，編輯器要不要加預覽，留到平滑地面的宣告決定。在那之前可以用 Goxel 看大致的樣子。
- **#464 的平行光建議已經被取代。** #464 第 11 節寫平行光對齊天空裡的太陽；天空宣告後來算出太陽會算兩次，第 2 個 PR 不加平行光。以天空宣告為準。
