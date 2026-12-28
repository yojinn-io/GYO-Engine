<!-- batch: v8-research-portals -->
# 裡面比外面大的門（TARDIS 效果）：研究（`v8-research-portals`）

2026-12-04 新建。Owner：研究卡（GYO2 重建主會話開出；使用者原話「另外開一個研究卡，做一個研究，就是類似Immersive Portals 一樣的效果。」）。作者 Opus 5.5／high。**只研究、不實作、不改宣告**；之後怎麼排實作批由使用者決定。

**開工中的方向更正（2026-12-04，使用者在本卡）**：本卡一開始照字面研究「Immersive Portals 那種一般的傳送門」（Valve Portal 式的兩個洞、遞迴、門中門、縮放門）。使用者更正：「？？？？？你的 方向就直接錯了。我要做的是，類似於Minecraft 裡面 類似 Doctor Who 裡的 Tardis的效果。」「裡面比外面要大，就像是 Tardis 那種。」所以本文件的主軸是 **TARDIS：小外殼、門裡是大得多的室內、無縫走進去**；Immersive Portals 在這裡的角色是「Minecraft 的 TARDIS mod 用來做出這個效果的底層」。一般傳送門的題目（遞迴、縮放、鏡像）降為附註（第 4.3、5.4 節）。

**修訂 1（2026-12-05）**：使用者在 side chat 定了 Q1～Q5，五題都選研究的推薦 A。原話依序是「Q1 選 A，下一題」「Q2 選 A，下一題」「Q3 選 A，下一題」「Q4 選 A，下一題」「Q5 選 A，下一題」。side chat 只讀，由它轉給本卡。第 12.1 節改成「已定」；其他各節的建議與決定一致，不改。要不要開實作卡，由主會話排。

**修訂 2（2026-12-26）**：使用者決定可以實作（`v8-research-portals-implement`：「那個無界傳送門可以實作了，看一下要不要交給工具設計卡」），由本卡接手，同一天核准動工（`v8-arch-gyo2-portal-approved`）。動工宣告：[portal-declaration.zh-Hant.md](../portal-declaration.zh-Hant.md)。
- **重查並改寫**：第 4.6、6.1 節與第 8 節的「現況」，行號基準是 master `ed1be2762`。
- **做法改了五處**：第 4.5 節（HDR 的圖延後）、第 6.3 節（空心外殼，不用碰撞過濾）、第 7.2 節（空間由位置算）、第 5.2 節（固定的淺盒）、第 4.4 節（目前沒有燈光）。各節開頭有「修訂 2」一行。
- **其他各節保留 2026-12-04 的原文**，裡面的 GYO 行號與「C1 分支」是當時的，不再更新。和宣告不同時，以宣告為準。
- Q1～Q5 的前提重查過，沒有被推翻。

查證等級：
- **GYO 源碼**：第 4.6、6.1、8 節是 master `ed1be2762`；其他節是 2026-12-04 的 head `91ecf06ed`（等於當時的 `origin/gyo2`）。附檔名與行號。渲染 C～F（#417～#420）已核准、尚未合併，引用時標明「C1 分支」。
- **源碼**：本機 `~/Code/GitHome` 的參考庫（bevy `6a911653f`、godot `94fc09c`、avian `e496f4a`、JoltPhysics `1a14e5e`、lightyear `736e1695`、com.unity.netcode `c4cabf4`），路徑從各 repo 的根算起。
- **網頁**：公開網頁，只讀未下載。GitHub 上的源碼是在網頁上讀的，**行號是約略值（±5 行，標「約」）**，只有 TARDIS Refined 的 `ImmersivePortals.java` 抽查過幾行。
- **未確認**：沒有讀到一手資料的，第 12.2 節列出。

偵察由四個子代理做（Explore ×3、general-purpose ×1，都是 Opus／high）；GYO 與本機參考庫的主要行號由本卡逐一抽查過。

---

## 0. 用遊戲的例子開頭

撤離圖的廣場上停著一個藍色電話亭（外面看 1.2×1.2×2.6 m，以下叫**外殼**）。

1. 玩家 A 走近，電話亭的門開著。從門框看進去，是一間 **20×20 m、挑高 8 m 的控制室**，中間一座控制台，燈光是室內自己的冷色光；門外的陽光沒有照進去。繞到電話亭的側面、背面看，它還是一個 1.2 m 寬的小箱子。
2. A 直接走進門。沒有載入畫面、沒有淡出，鏡頭不閃；一步之後 A 就站在控制室裡，面朝控制台。
3. A 轉身往門外看：看到的是剛才的廣場，B 正從遠處跑過來。
4. B 也跑進來。在 A 的畫面上，B 是從門口「走進來」的，不會從廣場「滑」到很遠的地方再出現。
5. 門外的 C 對著門口開槍。子彈穿過門，打中控制室裡的 A。
6. （之後的版本）電話亭「旅行」：外殼從廣場消失、出現在倉庫屋頂。室內不變，A 再往門外看時，看到的是倉庫屋頂。
7. （之後的版本）一隻怪物追著 A 進了門；怪物在門外時就能「看到」門裡的 A。

這份研究回答：上面每一步用什麼機制、GYO2 已經有哪些、還缺哪些、哪些是遊戲規則。

---

## 1. 效果定義

### 1.1 必要（「看得到另一邊＋走過去」）

| # | 效果 | 例子的哪一步 |
|---|---|---|
| E1 | 外殼從外面看就是小箱子，室內只有透過門框看得到 | 1 |
| E2 | 從外面透過門框看到室內（室內的燈光、陰影是室內自己的） | 1 |
| E3 | 從室內透過門框看到外殼**此刻所在**的外面 | 3 |
| E4 | 走過門口：位置、朝向、速度一起換到另一邊，鏡頭不閃、沒有載入 | 2 |
| E5 | 其他玩家穿門：在別人的畫面上不會被內插拉著飛過整段距離 | 4 |
| E6 | 子彈（射線）穿過門 | 5 |

### 1.2 之後的版本

| # | 效果 | 例子的哪一步 |
|---|---|---|
| E7 | 外殼會移動或瞬移（TARDIS 旅行），門外的景色跟著換、室內不變 | 6 |
| E8 | 人正在門口、身體一半在裡一半在外時，兩邊都畫得出那一半（第三人稱與其他玩家） | 4（細節） |
| E9 | 怪物穿門：尋路經過門、視線穿過門 | 7 |
| E10 | 聲音穿過門（可選；聲音模型的現行決定見第 9 節） | — |

### 1.3 不做（和 Valve Portal 式傳送門的差別）

- **遞迴只要 1 層**：從外面看進門時，室內的那扇門在觀看者的背後，畫面上看不到；從室內往外看也一樣。門中門只有在「兩台 TARDIS 互相看得到門」或「室內有窗戶又能看回門」時才會出現。
- **不縮放**：室內是 1:1，只是「放在別處」。Immersive Portals 的縮放門、鏡像門不是 TARDIS 要的效果。
- **門不在牆上任意開**：門的位置是外殼與室內各自固定的一個面，不是玩家射出來的洞。

---

## 2. 前提表

| # | 前提 | 誰定的／出處 | 掛在它上面的結論 |
|---|---|---|---|
| P1 | 要的效果是 TARDIS（裡面比外面大），不是一般的傳送門 | 使用者，本卡 2026-12-04（見文首） | 第 1 節的範圍；遞迴 1 層 |
| P2 | Engine 只提供機制；替換得了的規則由作者選；Kernel 的職責是 ECS | AGENTS §1.1、§1.2 | 第 10 節的歸屬 |
| P3 | ECS 相關以 Bevy 為主參考，至少比兩家，偏離要寫理由 | AGENTS §2.1；`bevy-primary-reference` | 渲染照 Bevy `mirror.rs`（第 4 節） |
| P4 | 外部第三方只出現在 adapter；Platform 依賴只在 OS 層 | AGENTS §1.4、§1.5 | stencil 等 GPU 細節只在 `plugins/sdl_gpu` |
| P5 | 名字是概念的 tag，不把產品的詞放進 Engine | AGENTS §1.6 | Engine 側叫 portal（門），不叫 TARDIS |
| P6 | Match 是權威；Client 只預測自己的玩家並回滾 | `PvpWorld.hpp:31-37`；rollback 頁 | 穿門在固定步裡做（第 8 節） |
| P7 | 相關性由作者決定，不用視線判斷 | `v8-arch-gyo2-net-relevance-not-line-of-sight` | 門兩邊的可見性（第 8.2 節） |
| P8 | 聲音模型維持現狀（距離截斷＋衰減＋直線遮擋一個係數），不擴大；重心放在遊戲系統與渲染 | `v8-arch-gyo2-overhead-ui-o9` | 第 9 節只列、不建議做 |
| P9 | 渲染 C～F 已核准（`v8-arch-gyo2-approve-415-420`），尚未合併 | HANDOFF；批次表〈機制層總覽〉 | 第 4 節的先後（等 C1、E0） |
| P10 | 測試保護機制，分層各測各的 | `tests-protect-mechanism-by-layer` | 第 11 節各批的驗證 |

---

## 3. 總路線：室內放在哪裡

TARDIS 的關鍵是「室內放在哪」。成熟的做法有三種：

| 路線 | 做法 | 誰這樣做 | GYO2 要補的 |
|---|---|---|---|
| **A 室內在同一個 World 的遠處＋一對門** | 室內是地圖外保留座標上的一塊幾何（例如地圖下方 1 km）。外殼的門與室內的門是一對；從門框畫另一邊、走過門就瞬移 | 概念同 Immersive Portals 的 TARDIS mod（它們的「遠處」是另一個維度，見 3.1）；Sebastian Lague、CodeParade 的 portal 都是同一個場景裡的兩個點 | 渲染：斜裁切、render target 當材質貼圖（第 4 節）。遊戲：穿門、內插、射線（第 6～8 節） |
| **B 室內和外殼疊在原地** | 室內幾何直接擺在外殼的位置（比外殼大、和周圍的牆重疊），只透過門框的 stencil 遮罩畫得到；碰撞按「這個人在裡面還是外面」切換碰撞層 | Unity 論壇的 stencil 建議、`noisecrime/Unity-StencilPortalRoomCube`、`TruAmbition/shaders-impossible-geom`（皆網頁，見 3.2） | stencil（後端沒有）、每個實體的碰撞層（沒有）、兩個空間的光照與陰影分開（很難）、相關性按「空間」分 |
| **C 室內是另一個 World** | 照 Minecraft 的「另一個維度」 | Immersive Portals＋TARDIS mod；Godot 的 `SubViewport::set_world_3d`（`godot/scene/main/viewport.h:886-889`） | 實體在 World 之間搬移（沒有）、Render 同時從兩個 World 抽取（只能一個）、net 跨 World |

### 3.1 Minecraft 的 TARDIS mod 怎麼做（網頁）

- **共同的做法**：室內是**另一個維度**；門是**一對單向的 Immersive Portals 門實體**（外→內、內→外，各一個）。開門時建立這一對門，關門或起飛時拆掉。渲染、區塊同步、無縫瞬移都交給 Immersive Portals。
- **TARDIS Refined**（`WhoCraft/TardisRefined`，分支 `dev/1.20.1`）：`common/src/main/java/whocraft/tardis_refined/compat/portals/ImmersivePortals.java`
  - 約 L121～160：接 TARDIS 的事件。開門時 `createPortals`；關門時 `destroyPortals`；起飛（`TAKE_OFF`，L158）時拆掉；換外殼時先拆、門開著就重建。
  - 約 L165～264：每一種外殼造型、每個朝向，都有手調的門位置偏移。
  - 約 L439～531 `createPortals`：
    - 飛行中、門關著、TARDIS 沒就緒時不建。
    - 在外面的世界建一個門實體，目的地是室內維度的門口，寬 1、高 2.175；在室內建反方向的一個。
    - 用 `PortalManipulation.adjustRotationToConnect` 把兩個門的旋轉對上（約 L510）。
    - 只建 2 個實體。
  - 約 L387～427 `updatePortalPositions`：門被移動時（例如外殼停在 Valkyrien Skies 的船上）重算位置，有變才同步給 Client。
  - `BotiPortalEntity.java` 約 L70：孤兒門 40 秒後自己失效（防止存在區塊裡的舊門）。
- **Adventures in Time（AIT，`amblelabs/ait`）**：`src/main/java/dev/amble/ait/compat/portal/PortalsHandler.java`
  - 開門、落地時建門；開始墜落、進入飛行時全拆。
  - **飛行中室內的門通到一個「時間漩渦」維度**（約 L223～303）：門外的景色不跟著飛行中的外殼走。
  - 另有不用 Immersive Portals 的「假 BOTI」（`client/boti/TardisExteriorBOTI.java`，約 L70～125）：用 stencil 遮出門框，裡面畫一個**替代模型**，不是真的室內。
- **結論**：所有找到的 TARDIS mod 都**不讓門跟著一個一直在動的外殼走**。飛行時拆門，或改通到一個佔位空間；落地後再建。要讓門跟著移動的外殼走，需要 Immersive Portals 的「動態穿越判定」（第 5.3 節），但沒有 TARDIS mod 用它。

### 3.2 路線 B 的證據很弱

- 找得到的都是 stencil 遮罩的示範：Unity 論壇 2015「Bigger on the Inside」，以及 `noisecrime/Unity-StencilPortalRoomCube`、`TruAmbition/shaders-impossible-geom` 兩個 GitHub 專案。
- **找不到任何出貨的遊戲或講座，記載「穿門時切換碰撞層」的做法**（網頁研究的結論，未確認）。
- AIT 的假 BOTI 是 B 的一種，但只畫替代模型、不處理碰撞；進門照樣是瞬移。
- B 在 GYO2 的額外代價：
  - 兩個空間疊在一起，CSM 的陰影圖會互相投影。C1 的陰影是每台相機一組、不分空間（C1 分支 `Shadows.hpp:86-133`）。
  - 相關性要按「空間」分。
  - 外殼移動時，整個室內也要跟著移動，等於室內的人站在一個移動平台上。GYO2 沒有移動平台（第 6.5 節）。

### 3.3 路線 C 的代價

- 實體不能在 World 之間搬移：Engine 沒有搬移的 API，只有換 World 時帶 Resource（`engine/orchestration/include/engine/orchestration/Setup.hpp:274-305`）。遊戲是用 `ClientExchange` 按 id 複製。
- Render World 只從一個來源 World 抽取（`Product.hpp:53-58` 的 `extractFrom`），要同時畫兩個 World，得先把一個抄進另一個。
- Match 端：一場對局是一個 World，裡面只有一張地圖（`PvpWorld.hpp:18-20`）。兩個 World 之間的子彈、聲音、AI 視線都要另做一條跨 World 的路。
- Minecraft 選 C，是因為它的維度本來就是一等公民（各自有區塊、實體、時間）。GYO2 的 World 是「一個模擬單位」，不是「一個空間」。照 C 做，等於為了一個效果把多 World 的語意改掉。

### 3.4 建議

**路線 A，室內放在同一個 World 的保留座標上**（待定題 Q1）。

- 和 TARDIS mod 的「室內在別處＋一對門」是同一個結構，只是把「另一個維度」換成「同一個 World 的遠處」。
- 物理、子彈、AI、網路都還在一個 World 裡，只需要「穿過門的那一下」做座標轉換。

位置的精度：
- GYO2 的位置全部是 float（`engine/modules/transform/include/engine/transform/Transform.hpp:19-23`、`PlayerBody.feet`）。離原點 1～2 km 時 float 的間距約 0.1～0.2 mm，不影響。
- voxel 地圖的座標上限是 ±2^20 單位（`engine/modules/voxel_map/include/engine/voxel_map/VoxelMap.hpp:44-46`）。室內不放進同一張 voxel 地圖、而是另一個地圖片段（第 7.1 節），就不受這個限制。

---

## 4. 渲染

### 4.1 做法比較：畫到貼圖上（render-to-texture）還是 stencil

| | **R1 畫到貼圖上** | **R2 stencil** |
|---|---|---|
| 做法 | 門的另一邊用一台額外的相機畫到 render target；門面的材質以**螢幕座標**逐像素讀那張圖 | 先把門框畫進 stencil，再在同一個目標上、只在 stencil 範圍內畫另一邊（斜裁切的投影），最後畫外面 |
| 誰這樣做 | **Bevy `examples/3d/mirror.rs`**（見下）；CodeParade NonEuclidean（每層遞迴一張貼圖，`NonEuclidean/Portal.cpp` 約 L17、L54，網頁）；Sebastian Lague `SebLague/Portals`；Unreal 的 SceneCapture2D（未查） | Immersive Portals（wiki「Portal Rendering」：stencil 遞迴、外層門先畫）；Valve Portal（CS50 Games 2018 第 11 講「Portal Problems」筆記：stencil 在不透明之後、半透明之前，畫進 back buffer） |
| 遞迴 | 每多一層多一張圖、多一台相機 | 自然支援，只多 pass |
| 記憶體 | 每個門一張全螢幕大小的圖 | 不多 |
| MSAA | 貼圖那邊要另外開（Valve 的筆記把這列為貼圖的缺點） | 跟主目標一起 |
| 後處理 | 門裡的畫面先自己 tonemap，再當作貼圖被外面再處理一次（見 4.5） | 同一張目標，後處理只做一次 |
| Bevy | **core 的做法**（`RenderTarget::Image`、`near_clip_plane`） | **Bevy 沒有 stencil 的 portal 路徑**：3D 主路徑的 stencil 全關（`bevy/crates/bevy_pbr/src/render/mesh.rs:3782-3791`），唯一用 stencil 的是 SMAA（`bevy/crates/bevy_anti_alias/src/smaa/mod.rs:468-505`） |
| GYO2 要補 | 斜裁切、材質引用 render target、螢幕座標取樣 | 前三項，再加深度格式改成含 stencil、pipeline 的 stencil 狀態、每個 draw 的參考值、pass 結構改成「同一目標多個 view」 |

**建議 R1**（待定題 Q2）。
- TARDIS 只要遞迴 1 層，R2 的主要優點（遞迴便宜）用不上。
- R1 是 Bevy core 的做法；R2 要偏離 Bevy，Bevy 和 Godot 也都沒有現成的 stencil 門。
- 記憶體與 MSAA 是 R1 的代價。效能批量到了瓶頸再改 R2：門的資料不變，只換渲染路徑。

**Bevy `mirror.rs` 怎麼做**（源碼，本卡抽查過）：
- 鏡子相機：`order: -1`（比主相機先畫）、`invert_culling: true`（反射會翻轉三角形的繞向）、`RenderTarget::Image`（`bevy/examples/3d/mirror.rs:261-275`）。
- 相機位置：主相機的變換左乘反射矩陣（`:354-356`）。
- 斜裁切：主相機到鏡面的有號距離、鏡面法線換到 view 空間（`:361-370`），塞進 `PerspectiveProjection::near_clip_plane`（`:375-378`）。
- 貼圖與視窗同大小（`:239-241`）；視窗改大小時重建貼圖、換掉相機目標與材質的貼圖（`:388-420`）。
- 鏡面的 shader 是 `bevy/assets/shaders/screen_space_texture_material.wesl`：用片段的螢幕座標 1:1 讀像素（`textureLoad(..., floor(in.position.xy))`），不用 UV、不用 sampler。
- TARDIS 的門把反射矩陣換成「門對門的變換」（第 5.1 節）即可；沒有反射，就不需要 `invert_culling`。

### 4.2 斜裁切近平面（oblique near plane）

**為什麼需要**：門那一邊的相機在室內「門的後方」。如果不裁切，室內門後面的東西（例如室內門外側的牆，或第 7.1 節保留座標周圍的任何東西）會擋在畫面前面。

做法比較：

| 做法 | 誰 | 優缺點 |
|---|---|---|
| **把投影矩陣的近平面換成門的平面**（Lengyel 2005） | **Bevy core**：`PerspectiveProjection::near_clip_plane`（`bevy/crates/bevy_camera/src/projection.rs:312-334` 的說明直接寫「for portals and mirrors」；預設值 `:424`；調整 `:437-500`，照 Lengyel 改成 reverse-Z、遠平面無限）；Sebastian Lague `Portal.cs` 約 L252～272；CodeParade `Portal.cpp` 約 L32～36 | 不改 shader；視錐剔除自動跟著（Bevy 的 frustum 從 `clip_from_view` 推，`projection.rs:71-79`）；代價是深度精度變差（Lengyel 的講稿 terathon.com/gdc07_lengyel.pdf，數字未確認） |
| 頂點 shader 寫 clip distance | Immersive Portals（wiki：`gl_ClipDistance`＋相機很近時對門的形狀開 depth clamp，作者說比斜投影好） | 每個材質的頂點 shader 都要加一個輸出；剔除不會跟著 |

**建議照 Bevy**：在 GYO2 的 `PerspectiveProjection` 加 `nearClipPlane`。
- GYO2 的投影是 `Math::MakePerspective`：左手系、深度 0 在近、1 在遠，**不是** reverse-Z，也不是無限遠（`engine/core/math/include/engine/math/linear/Matrix4.hpp:167-182`）。所以公式要照 Lengyel 原文的形式改寫，不能照抄 Bevy 的 reverse-Z 版本。
- GYO2 的視錐從 `clipFromWorld` 推（`engine/core/math/include/engine/math/geometry/Frustum.hpp:41` 的 `MakeFrustum`，用在 `engine/modules/visibility/src/VisibilityModule.cpp:58`、`engine/modules/render/src/Lights.cpp:96`），所以剔除會自動跟著斜平面，和 Bevy 一樣。

**C1 的 CSM 怎麼辦**：
- Bevy 算陰影分段的視錐角（`get_frustum_corners`，`projection.rs:398-414`）**不看** `near_clip_plane`，門相機的陰影分段仍照普通視錐切。
- C1 分支的分段是從每台相機的 `clipFromView` 切的（C1 分支 `Shadows.hpp:86-133`）。斜裁切會把 `clipFromView` 的近平面換掉，C1 的切法要照 Bevy 改成用「沒有斜裁切的投影」來切。這要寫進實作批的宣告。

### 4.3 遞迴深度（附註）

- TARDIS 只要 1 層（第 1.3 節），門相機看不到另一扇門。
- 要防的只有「門相機的畫面裡又出現一扇門」：兩台 TARDIS、或室內有窗戶。做法照 Sebastian Lague（`Portal.cs` 的 `recursionLimit`，約 L9）與 CodeParade（到上限畫一個佔位色，`DrawPink` 約 L54）：設上限，到上限的門畫成不透明的門板。
- Immersive Portals 用遮擋查詢預測哪些門要畫（wiki「Portal Rendering」），Valve 在真實的兩層之後用假的遞迴（CS50 筆記）。1 層用不到這些。

### 4.4 光照與陰影跨門

**修訂 2**：C1 已在 master，但**遊戲現在沒有任何燈光**，全部不受光（使用者已定「天空先做、光之後再做」）。這一節等燈光那張卡才用得到；T1 的房間只靠方塊顏色區別。

- **室內的燈只照室內**：用 `RenderLayers`。
  - GYO2 的燈與可畫物都有 32 bit 的層遮罩（`engine/modules/render/include/engine/render/Drawables.hpp:51-53`），篩選在 `Lights.cpp:104`、`Pipeline3d.cpp:253`。
  - 這和 Bevy 的 `render_to_texture.rs` 同一個用法（燈放在兩個層上，`bevy/examples/3d/render_to_texture.rs:61-68`）。
- **太陽不照進室內**：太陽（`DirectionalLight`）不放室內層即可。室內在地圖外的保留座標上，室外的陰影分段也不會涵蓋到它。
- **門口的光照不跨門**（例如門外的陽光照進門口一小塊）：不做。Minecraft 的光也不跨 Immersive Portals 的門（**未確認**）。這是已知的限制，和 E2「室內的燈光是室內自己的」一致。
- **CSM 的成本**：每一台開著的相機各有一組陰影分段。
  - Bevy：`build_directional_light_cascades` 對每台 active 的相機各建一組（`bevy/crates/bevy_light/src/cascade.rs:196-233`）。
  - GYO2 C1 分支：`QueueShadowPasses` 也是每台相機各排一組；所有相機共用一張陰影陣列、各自從第 0 層開始（C1 分支 `MeshRenderModule.cpp:193-211`）。
  - 所以門相機會多畫一組陰影。室內沒有太陽時，門相機（從外看內那台）的層遮罩裡沒有 `DirectionalLight`，就不會多畫。
  - 從內往外看的那台門相機會多一組：門開著時多一份。

### 4.5 後處理與 HDR

**修訂 2**：HDR 的圖不在 T0。遊戲沒有燈光，還沒有東西用得到；移到「燈光接門」那張待開卡（宣告第 3.3、12 節）。

- GYO2 的主世界相機是 HDR＋fullscreen tonemapping pass（`Compose.cpp:88-100`；`Hdr`、`Tonemapping`、`Exposure` 在 `Drawables.hpp:129-168`）。來源 World 的 render target **只有 Rgba8Unorm**（`engine/modules/render/include/engine/render/RenderTargets.hpp:35-41`）；底層有 `Rgba16Float`（`RenderTextures.hpp:58-74`），但來源側用不到。
- 如果門相機畫進 Rgba8 再被主相機 tonemap 一次，室內的顏色會被 tonemap 兩次。Bevy 的鏡面用「emissive 的 alpha 設 0」避開曝光縮放（`mirror.rs:27-31` 的說明）。
- **建議**：
  - 門相機的 target 用 HDR 格式（來源側開放 `Rgba16Float`），門相機本身不 tonemap。
  - 門面的材質原樣輸出線性的顏色，由主相機統一 tonemap。整個畫面只 tonemap 一次，門裡門外的亮度一致。
  - 這是 Engine 的小補丁（`SourceTargetDesc` 加格式欄）。
- **霧（D1）**：霧若是主相機的後處理、照深度算，門面的深度是門板的深度，門裡的霧會照「門板的距離」算，偏淡。門相機要自己套霧（霧放在每台相機的 PostProcess phase），D1 的宣告要知道這一點。
- **TAA（D3）／動態模糊（G）**：要每個像素的移動向量。門面像素的移動向量要用門相機那邊的，否則穿門時會拖影。列為 D3、G 的已知交界，TARDIS 的實作批不處理，但要在 D3 的宣告裡登記。
- **bloom、調色**：在主相機做一次即可，不受影響。

### 4.6 GYO2 現況與缺口（渲染）

修訂 2 重查，master `ed1be2762`。路徑省略 `engine/modules/`。

**已經有、不再是缺口**：

| 項目 | 現在的位置 |
|---|---|
| 多台相機，照 `order` 排 | `camera_render/src/CameraRenderModule.cpp:75-150`；遊戲的主相機、手上的槍、HUD 三台在 `ClientWorld.cpp:3200-3252` |
| 關掉的相機不畫 | `CameraRenderModule.cpp:102-105`：看不到門時關掉門相機就不花時間 |
| 相機畫到圖上，大小跟著另一個目標 | `render/include/engine/render/RenderTargets.hpp:36-69` |
| 沒畫的圖保留上一次的內容 | `CameraRenderModule.cpp:134-148` |
| **遊戲自己的材質 shader（E0）** | `Material3d`，`render/include/engine/render/Drawables.hpp:594`；`ExtractMaterial`，`render/src/Material.cpp:240` |
| **陰影（C1）**：每台相機各切一組分段，共用一張陣列 | `QueueShadowPasses`，`mesh_render/src/MeshRenderModule.cpp:277`；`CascadesFor`，`render/src/Shadows.cpp:158` |
| 底層的 `Rgba16Float` | `RenderTargetFormat`，`render/include/engine/render/RenderTextures.hpp:98` |
| 每台相機各自剔除、`RenderLayers` | `visibility/src/VisibilityModule.cpp:28-71`；`Drawables.hpp:53` |
| `discard` | `render/shaders/Mesh3D.hlsli:109-119`（淡入淡出用）。材質的裁切平面仍然沒有 |
| 圖當作貼圖的先例 | `plugins/imgui_render/src/ImguiRenderPlugin.cpp:115` 用 `CameraTarget` 找圖 |

**還缺、T0 要補**：

| 缺口 | 現在的位置 | 為什麼要 |
|---|---|---|
| 斜近平面 | `PerspectiveProjection` 只有視角、近、遠，`camera/include/engine/camera/Camera.hpp:66`；`ProjectionMatrix`，`camera/src/Camera.cpp:54` | 第 4.2 節 |
| 陰影分段不受斜近平面影響 | `CornersAt` 用畫面中心的深度推四個角，`render/src/Shadows.cpp:28`、`:172-173` | 斜平面下四個角的深度不同，會切錯 |
| 材質用「某台相機畫的圖」 | `ImageRef` 沒有 `CameraTarget`，`Drawables.hpp:48`；`ResolveImage`，`render/src/Pipeline2d.cpp:14` | 第 4.1 節 |
| 照螢幕位置讀圖的材質 | 內建只有 `mesh3d*`，`render/shaders/`；片段 shader 已經有 `SV_Position`，`Mesh3D.hlsli:59` | 門面 |

**T1 不需要、仍然沒有**：

| 項目 | 現在的位置 | 誰才需要 |
|---|---|---|
| stencil | 深度格式只有 D32、D24、D16，`plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:341-342` | 做法 R2（沒有選） |
| 材質的裁切平面 | — | T3 |
| 鏡像時的繞向 | — | 做鏡子時 |
| 來源圖的格式 | `SourceTargetDesc` 固定 8 位元，`RenderTargets.hpp:36` | 燈光接門（第 4.5 節） |
| HDR 相機輸出線性光 | `AppendOutput` 不看目標的格式，`render/src/Compose.cpp:43` | 燈光接門（第 4.5 節） |

**新的交界**：設定頁 #634 的 `FollowPicture` 會把反鋸齒與亮度放到每一台 3D 相機（`claude/pvp-settings-items` 的 `src/client/SettingsInForce.cpp`）。門相機要排除亮度，否則門裡調亮兩次。

### 4.7 歸屬（渲染）

- **Engine（camera Module）**：`PerspectiveProjection::nearClipPlane`。照 Bevy 的欄位，是投影的機制，不知道「門」。
- **Engine（render／world_render）**：
  - 來源 World 的材質與 sprite 可以引用 `CameraTarget` 當貼圖（`ImageRef` 加一種）。
  - `SourceTargetDesc` 加格式（Rgba8／Rgba16Float）。
  - 都是 render target 的機制，批次表〈渲染管線線〉的「render target：畫到貼圖上（小地圖、鏡子、…）」本來就預告了。
- **Engine（E0 之上的內建材質，可選）**：一個「螢幕座標取樣」的內建 unlit 材質。也可以由遊戲自己寫材質 shader。
- **Module（portal）**：門對門的相機。每個門的相機要跟著主相機算位置、斜裁切平面，並配 render target（第 10 節）。
- **遊戲**：TARDIS 的外殼、室內的層、燈怎麼擺。

---

## 5. 相機與座標變換

### 5.1 門對門的變換

設外殼的門在世界中的位姿是 `A`（4×4，門的局部座標：原點在門框底邊中點，+Z 朝門外），室內門的位姿是 `B`。從外面穿進去的變換是：

```text
M(外→內) = B · R180(Y) · A⁻¹
M(內→外) = M(外→內)⁻¹ = A · R180(Y) · B⁻¹
```

- `R180(Y)` 是繞門的上方向轉半圈：從外面「朝門走進去」＝在室內「從門口走出來」。
- 這和 CodeParade 的 warp 矩陣（`delta = A.LocalToWorld * B.WorldToLocal`，`NonEuclidean/Portal.cpp` 約 L111～118）、Immersive Portals 的 `adjustRotationToConnect`（TARDIS Refined 約 L510）是同一件事。
- 門相機的位姿＝`M · 主相機的位姿`（Bevy `mirror.rs:354-356` 是把反射矩陣換成 `M`）。

GYO2 的數學庫夠用：
- `Matrix4`（`engine/core/math/include/engine/math/linear/`）：`Multiply`（`Matrix4.hpp:41`）、`ComposeTRS`（`:135`）、`Inverse`（`:246`，回 `optional`）。
- `Quaternion`：`Multiply`（`Quaternion.hpp:57`）、`Inverse`（`:51`）、`Rotate`（`:72`）。
- `Plane`：`engine/core/math/include/engine/math/geometry/Plane.hpp:11-39`。
- 缺「矩陣拆回 TRS」（`Decompose`）。`M` 只含旋轉與平移時，不必拆矩陣，直接用四元數與向量組。

**限制（MVP）**：
- 兩扇門都**直立**（上方向都是世界 +Y），`R180(Y)` 之外只差一個繞 Y 的旋轉。
- 角色控制器的重力固定是 −Y（`games/object_fps_pvp/src/sim/MovementRules.cpp:39-46`；落地判定看 `normal.y > 0.5`，`games/object_fps_pvp/src/world/PvpWorld.cpp:351-358`）。外殼若倒下或側放，穿門會改變重力方向，GYO2 的角色控制器做不到（Jolt 的 `CharacterBase::SetUp` 可以，`JoltPhysics/Jolt/Physics/Character/CharacterBase.h:69-70`）。
- CodeParade 也直接假設門是直立的（`Portal.cpp` 約 L13～14）。

### 5.2 穿門的那一幀不閃

**修訂 2**：門面改成門洞裡一個固定的淺盒（深 0.2 m），不必每幀改厚度。圖照螢幕位置讀，盒子的形狀看不出來。見宣告第 4.3 節。

**問題**：
- 相機離門很近時，近平面（GYO 的 FPS 用 `kNear`，`ClientWorld.cpp:2420-2426`）會先穿過門面。
- 有一兩幀，門面被近平面切掉，畫面露出門後面的東西：也就是外殼的內側，或一片空。

成熟的解法：

| 做法 | 誰 |
|---|---|
| 把門面做成有厚度的盒子，厚度＝近平面四個角到相機的距離，朝「遠離相機」的方向延伸 | Sebastian Lague `ProtectScreenFromClipping`（`Portal.cs` 約 L199～210） |
| 相機很近時，對門的形狀開 depth clamp | Immersive Portals（wiki「Portal Rendering」） |
| 瞬移由「相機穿過門面」觸發，而且在畫之前做 | Immersive Portals（wiki「Seamless teleportation」：每幀、畫之前，由相機穿越觸發） |

**GYO2 的情況與建議**：
- 相機每幀直接放在 `feet + eye`，沒有平滑（`ClientWorld.cpp:784-799` `PlaceCamera`）。
- 門是直立的，腳與眼在同一個 x/z，所以「腳穿過門面」和「眼穿過門面」是同一刻。
- 瞬移在固定步（Sim）裡做（第 8.1 節），畫面在 Frame 按固定步的結果放相機。不會出現「相機已經過門、身體還沒過」的幀。
- 剩下的問題是穿越前最後一兩幀的近平面切到門面：**照 Sebastian Lague 把門面做成有厚度的盒子**。不需要 Engine 的新機制，門面的 mesh 由 portal Module 生成即可。

### 5.3 外殼在移動時（E7）

- **Immersive Portals 的動態穿越**（網頁，約略行號）：
  - `TeleportationUtil.checkDynamicTeleportation`（約 L145～270）把上一幀的眼睛位置用「上一幀的門」轉、這一幀的用「這一幀的門」轉，在門的局部座標裡判斷有沒有穿過。
  - 速度的轉換是「減掉這邊門上那一點的速度、轉過去、加上另一邊的速度」（`getPortalPointVelocity`、`transformEntityVelocity`，約 L31～59）。
  - 它的 wiki 自己說這個功能「還沒做完」，用 `/tp` 移動門會斷開連結（wiki「Portal Animation」）。
- **TARDIS mod 的實際做法**：外殼在飛時拆門或改通佔位空間（第 3.1 節）。外殼瞬移落地之後，才在新位置建門。
- **建議**：
  - 分成兩種：「外殼瞬移」（TARDIS 旅行）只需要在固定步裡更新門 `A`；「外殼連續移動」（被車載著走）才需要動態穿越。
  - 第一版只做瞬移，連續移動列為不做（待定題 Q4）。

### 5.4 縮放門（附註）

- Immersive Portals 的門可以帶縮放（wiki「How Portals are Stored」：任意旋轉與縮放的單向門）。TARDIS 不需要。
- GYO2 的限制：
  - `SpatialQuery` 遇到縮放不是 (1,1,1) 的 collider 會回 `UnsupportedScale`（`engine/modules/physics_3d/include/engine/physics_3d/SpatialQuery.hpp:17-18`）。
  - `Pose` 沒有縮放（`engine/modules/physics_3d/include/engine/physics_3d/Shapes.hpp:127-130`）。
- 縮放門會一路牽動物理與角色控制器，**本研究不建議做**。

---

## 6. 物理與角色控制器

### 6.1 GYO2 現況

修訂 2 重查，master `ed1be2762`。路徑省略 `games/object_fps_pvp/`。

- **沒有剛體模擬**：`physics_3d` 只有碰撞體與純查詢。沒有變。
- **玩家沒有 `Transform`、`Collider`**：位姿是 `PlayerBody{feet, verticalVelocity, yaw, pitch, grounded, crouched}`（`include/object_fps_pvp/world/Components.hpp:42`）。沒有變。
  - 水平速度不存，每一步從輸入算；`yaw`、`pitch` 每一步從輸入抄（`src/world/PvpWorld.cpp:451-454`）。
- **移動**：`StepBody`（`PvpWorld.cpp:447-520`）呼叫 `MoveAndSlide`，再用 `InsideBounds`（`:438`）夾回地圖的長寬，最後查地面。掉到 `kill_height` 以下就死（`:591`）。
- **碰撞的篩選**：
  - 每個實體一個 `bool(EntityId)` 的 filter，沒有碰撞層。沒有變。
  - 牆是「所有有 `Collider`＋`Transform`、沒有 `Sensor` 的根實體」（`include/object_fps_pvp/world/Sight.hpp:32`）。scene 放進來的碰撞體自動就是牆。
  - 一個碰撞體可以是許多盒子（`BoxSet`，`engine/modules/physics_3d/include/engine/physics_3d/Shapes.hpp:92`），所以空心的外殼可以是一個實體。
- **瞬移的先例**：重生 `RespawnPlayers`（`PvpWorld.cpp:937`）直接寫 `feet` 與 `yaw`。

**缺口**：

| 缺口 | 位置 |
|---|---|
| 穿門判定 | `StepBody`，`PvpWorld.cpp:447` |
| 轉過方向之後，輸入仍是原來的方向 | `PvpWorld.cpp:452`（第 6.5 節） |
| 房間在地圖的長寬之外 | `InsideBounds`，`PvpWorld.cpp:438`；丟東西的範圍，`src/world/MoveItems.cpp:51` |
| 子彈過門 | `JudgeShots`，`PvpWorld.cpp:770`；怪物本體第 2 個 PR 會重寫它 |

**之後會變**：怪物大腦的宣告要把 `StepBody` 拆成玩家與共用兩半。穿門放在玩家那一半。

### 6.2 穿門判定

成熟做法：
- Sebastian Lague：每一步算「門的法線 · (旅行者位置 − 門的位置)」，正負號翻過來就瞬移（`Portal.cs` `HandleTravellers` 約 L36～63）。
- Immersive Portals：用「上一幀到這一幀眼睛的線段」和門的矩形求交（Client 端每幀，`ClientTeleportationManager.java` 約 L121～203；每幀最多 3 次，約 L80）。

**建議（GYO2）**：
- 在固定步裡，`StepBody` 算完 `end` 之後，取「`start` 到 `end` 的線段」（腳的位置加半個身高，即身體中心）和門的矩形求交。有交點就把 `end`、`yaw`、`verticalVelocity` 轉過去。
- 用線段而不用正負號：避免高速時直接跳過門面，也避免在門框外側繞過去時誤判。
- 這是純函式（線段 × 門的矩形 → 有沒有穿、在哪），不依賴角色控制器，可以放 Module（第 10 節）。

### 6.3 外殼的碰撞與「一半在門裡」

**修訂 2**：不用下面第 1 步的過濾。外殼做成空心的 `BoxSet`，正面真的有洞；房間的門後面也留一段同樣大小的空間。膠囊照現在的 `MoveAndSlide` 走進去就好。見宣告第 5.1 節。

**問題**：
- 外殼是一個 1.2 m 的實心箱子。玩家的膠囊有半徑，膠囊的前緣先碰到門面後面的箱子，身體中心永遠到不了門面。
- 另一邊同理：剛穿進室內時，膠囊的後緣還在室內門的「外面」，而室內門的外面是保留座標的虛空或外牆。

成熟做法：
- **Immersive Portals**（wiki「Cross Portal Collision」）：
  - 跨在門上的實體**兩邊都碰撞**。每一邊忽略門平面後方的幾何，結果合併。
  - `collision/CollisionHelper.java`（網頁）的 `clipBox`（約 L51～84）用門平面裁掉碰撞盒；`transformBox`（約 L384～391）把碰撞盒搬到另一邊；`collideBoundingBox`（約 L344～382）在另一邊碰撞。
- **Valve Portal**（CS50 筆記）：每個門兩個追蹤體積，跨門的物體在另一邊放一個「物理分身」。
- **avian**：`CollisionHooks::filter_pairs`／`modify_contacts`（`avian/src/collision/hooks.rs:147-190`）可以逐對丟掉接觸；單向平台的範例 `avian/crates/avian2d/examples/one_way_platform_2d.rs`。
- **Jolt**：`ContactListener::OnContactValidate`（`JoltPhysics/Jolt/Physics/Collision/ContactListener.h:95`）、角色的 `CharacterContactListener::OnContactValidate`（`CharacterVirtual.h:166`）。

**建議（分兩步）**：
1. **MVP**：門口的「通道」由兩部分組成，各自處理。
   - 外殼的箱子是**自己的 collider 實體**（不併進地圖的 `BoxSet`），膠囊在門口的通道體積裡時，用現有的 per-entity filter 把箱子排除。`Depenetrate` 也走同一個 filter，所以不會被推出去。
   - 室內門的外側不放牆，放一段「門口深度」的空地。門框的兩側柱子在兩邊都有，膠囊被門框擋住，不會斜著卡進箱子或虛空。
   - 這樣不用兩邊合併碰撞，現有的 `MoveAndSlide` 就夠。
2. **之後（物件跨門、近戰揮到門裡）**：照 Immersive Portals 做兩邊碰撞與合併。要用到 `MoveAndSlide` 的 collider 查詢對「轉過去的形狀」再查一次，屬於 physics_3d 的新查詢，到時另開批。

**遊戲規則的阻礙**：
- `InsideBounds` 把玩家夾在場地矩形裡（`PvpWorld.cpp:382-386`）、`killHeight` 會殺死低於地面的人。
- 室內在保留座標上，這兩條都要改成「按所在的空間」判斷（第 7.2 節）。

### 6.4 一半在門裡時畫兩次（E8）

- **成熟做法**：
  - Sebastian Lague：在另一邊放一個「分身」，兩個都用「切片 shader」按門平面切掉一半（`Portal.cs` `UpdateSliceParams` 約 L212～248）。
  - Immersive Portals：跨門的實體畫兩次，加平面裁切（wiki「Portal Rendering」；`CrossPortalEntityRenderer.java`，未讀）。
  - Valve：另一邊畫一個複本，門當作裁切平面（CS50 筆記）。
- **GYO2 缺**：
  - 材質沒有 clip plane（4.6）。
  - 一個實體在兩個位置各畫一份：要嘛遊戲在 Frame 生一個分身實體，要嘛 render 支援「一個實體多個位姿」。
- **影響範圍**：
  - 第一人稱的自己看不到：只有 viewmodel，它在自己的相機與層上（`ClientWorld.cpp:1086-1110`）。
  - 看得到的是第三人稱與其他玩家：穿門的約 0.3 秒內（以步行速度、身體直徑約 0.7 m 估），前半身會消失。
- **建議**：
  - MVP 接受這個瑕疵。
  - 第二批補「材質的 clip plane」（Engine，E0 之上）＋「分身」（遊戲或 portal Module）。
  - 待定題 Q5。

### 6.5 速度與朝向的轉換

- 速度：GYO 只存 `verticalVelocity`，水平速度每步從輸入重算。門是直立的、只繞 Y 轉，所以 `verticalVelocity` 不變。
- 朝向：`yaw += Δyaw`（`M` 的 Y 旋轉角）。
- **問題在輸入**：
  - 輸入帶的是 Client 的**絕對** yaw（`games/object_fps_pvp/src/present/Controls.cpp:49-59` 的 `Take`），`StepBody` 直接 `body.yaw = input.yaw`（`PvpWorld.cpp:396-399`）。
  - 穿門之後，如果 Client 不改 `Controls` 的 yaw，下一步的輸入又把 `body.yaw` 抄回門外的方向。
  - 如果 Client 在穿門那一刻改 `Controls`（`Controls::Face`，`Controls.cpp:12`），回滾重算時，錄下來的輸入一部分是「穿門前的座標系」、一部分是「穿門後的」；一旦重算時穿門的那一步提前或延後，yaw 就差 `Δyaw`。
- **成熟做法**：
  - Unity Netcode 的說明：沒有專門的瞬移 API，瞬移就是預測迴圈裡的一般移動，要在預測迴圈裡做（`com.unity.netcode/Documentation~/prediction-smoothing.md:30-36`）。
  - Immersive Portals 由 Client 先瞬移、送封包、Server 驗證（wiki「The Mutual Synchronization of Player Position」），不是回滾式的。
- **建議**：`PlayerBody` 加一個「視角的基準轉角」（例如 `viewBasis`）。
  - 輸入的 yaw 是「Controls 的座標系」，實際朝向＝`input.yaw + body.viewBasis`；穿門時只改 `viewBasis += Δyaw`。
  - `viewBasis` 是 `PlayerBody` 的一部分，跟著預測、回滾、比對（`PlayerBody::operator==` 逐位比，`Components.hpp:50-51`），重算時自動正確。
  - Client 不需要在穿門那一刻改 `Controls`。
  - 這是遊戲層的改動，也是穿門裡最容易出錯的地方，實作批要有「穿門那一步預測錯、回滾重算」的測試。

### 6.6 移動平台（E7 的延伸）

- GYO2 沒有移動平台：
  - 有 `ChildOf` 的 collider 被查詢拒絕（`SpatialQuery.hpp:10-13`）。
  - `MoveAndSlide` 不吃 collider 的速度。
  - 門會動，但不載人（`games/object_fps_pvp/src/world/Doors.cpp:65-67`、`:83`）。
- 只有「外殼連續移動時有人站在外殼上」才需要。**本研究不建議做**（同 5.3）。

### 6.7 子彈穿門（E6）

- **現況**：
  - 射擊判定是 `JudgeShots`（`PvpWorld.cpp:662`，固定步、Match 權威）。
  - 遮擋判定是 `Blocked`（對地圖 `BoxSet` 打一條射線，`PvpWorld.cpp:1290-1298`）。
- **做法**：
  - 射線先對「這一邊的牆＋門面」求交。打到門面，就把剩下的射線用 `M` 轉到另一邊，繼續求交；最多續傳 N 次（TARDIS 是 1 次）。
  - Source SDK 的 AI 在 `#ifdef PORTAL` 下用同一個模式，透過連結的門轉換點與向量（`source-sdk-2013-files/src/game/server/ai_basenpc.cpp:9490-9501`、`:9573-9590`，`UTIL_Portal_PointTransform`、`MatrixThisToLinked`）。
- **歸屬**：
  - 「射線遇到門就轉過去續傳」是通用的純函式，放 Module。
  - 判定流程（`JudgeShots`、命中部位）是遊戲的，呼叫它。
  - 遮擋（名字、聲音）也可以用同一個函式，但聲音照 P8 不擴大（第 9 節）。

---

## 7. 世界與載入

### 7.1 室內放在哪

- **現況**：
  - 一場對局一個 World、一張地圖（`PvpWorld.hpp:18-20`）。
  - 地圖在生成 World 時全部讀完（`games/object_fps_pvp/src/world/ArenaLoad.cpp:29-63`），整張地圖做成一個 `BoxSet`（`PvpWorld.cpp:1196`），Client 每個 region 一個 mesh（`ClientWorld.cpp:720`）。
  - **沒有按距離串流**。
- **做法**：
  - 室內做成一個獨立的地圖片段資產（例如 `interiors/console_room`），載入時放在保留座標上，成為另一個 collider 實體＋mesh。
  - 現有機制已經允許「任何 `Collider`＋`Transform` 的根實體都是牆」（`Sight.hpp:27-28` 的 `Walls`）。
  - 室內與外殼的門位姿（第 5.1 節的 `A`、`B`）由資料給：外殼模型上的門錨點、室內片段上的門錨點。
  - TARDIS Refined 每種外殼都手調門的偏移（約 L165～264），NTM 的附加 mod 也是一種外殼一份定義。所以門錨點要放在外殼、室內各自的資料裡，不寫死在程式裡。
- **歸屬**：
  - 「一個 World 裡載入多個地圖片段、各放在指定位置」是地圖載入的事。現在由遊戲的 `LoadArena` 做（WhileGenerating，`PvpWorld.cpp:1164`）。
  - 是否把「多片段」提升為 Engine（voxel_map／world_asset）的機制，取決於之後安全屋、正式地圖是否也要。本研究不判，列給主會話（第 12.1 節）。

### 7.2 「在哪個空間」

**修訂 2**：不把空間存在玩家身上，由位置算：在某個房間的範圍裡就是那個房間，否則是地圖。少一個要同步、要回滾的欄位。見宣告第 5.3 節。

- 室內是保留座標上的一塊，場地的規則要能說「這個人在室內」：
  - `InsideBounds`、`killHeight` 按空間判斷。
  - 小地圖、撤離點等不把室內當作地圖的一部分。
- 做法：門對（portal pair）記錄兩邊各屬於哪個「空間」，玩家身上記「目前所在的空間」，穿門時一起換。
- 這是遊戲規則。Engine 不需要知道空間的概念：Minecraft 的維度在 GYO2 只是「一個 tag ＋ 一塊座標」。

### 7.3 之後有串流時

- 現在全部讀完，沒有「門的另一邊還沒載入」的問題。
- 之後若做距離串流（大地圖 S7 等），要加：**門也是一個載入點**。
  - 有人在室內、門開著時，外殼周圍要保持載入。
  - Immersive Portals 的做法：在每個附近門的目的地放一個載入點，半徑按離門的距離縮小（5 格內全半徑、15 格內 2/3、更遠 1/3），並多看一層間接的門（`chunk_loading/ChunkVisibility.java` 約 L37～45、L182～230，網頁）。
- 列給串流那一批，本研究不排。

### 7.4 怪物穿門（E9）

- 尋路 Module 還沒開卡（批次表〈機制層總覽〉：Recast，排在正式地圖那一期）。
- 門對要在 navmesh 上變成一條 off-mesh link（Recast 的 off-mesh connection 是成熟做法；本卡未讀 Recast 源碼，**未確認**細節）。
- 視線：怪物的感知用射線時，用第 6.7 節的續傳函式，同 Source SDK `#ifdef PORTAL` 的 `FInViewConeThroughPortal`（`ai_basenpc.cpp:9490-9501`）。
- 列給尋路那一批與怪物線。

---

## 8. 網路與權威

### 8.1 預測與回滾

- **現況**（修訂 2 重查，沒有變）：
  - Client 只預測自己的玩家（`PvpWorld.hpp:62-68`）。
  - 回滾是 `StateRollbackStrategy`：`Decide` 在 `engine/modules/rollback/src/StateRollbackStrategy.cpp:190`、`Resimulate` 在 `:310`；深度 20（標頭 `:38`）。
  - 自己的預測錯了直接跳，沒有平滑（`Correct` 不做事，`:355`）。
- **建議**：
  - 穿門在固定步的 `StepBody` 裡做，Match 與 Client 預測走同一段程式（第 6.2 節）。
  - Unity Netcode 的建議也是在預測迴圈裡做（第 6.5 節）。
  - 回滾正確的條件是：穿門只依賴預測狀態（`PlayerBody`、門的位姿）與輸入；朝向的轉換照第 6.5 節的 `viewBasis`。
- **門的位姿**：
  - 外殼是 Match 權威的實體，Client 照收到的寫（P6）。
  - 外殼瞬移（E7）的那一步，Client 的預測可能用到舊的門位姿；預測錯了就照一般流程回滾，不需要特別處理。

### 8.2 門兩邊的可見性

- **現況**（修訂 2 重查，沒有變）：
  - 相關性由作者填 `PeerVisibility`（`engine/modules/net/include/engine/net/Replication.hpp:838`），沒填就全部看得到。
  - 遊戲的規則在 `ShowPlayers`（`PvpWorld.cpp:1752`）。
- **MVP**：全部看得到，不必改。
- **之後**（有距離相關性時）：
  - 「離某個門近、而且門開著」的 peer，也要看得到門另一邊的實體。
  - Immersive Portals 的 Server 按每個玩家追蹤「透過門看得到的區塊與實體」（wiki「Chunk loading」與「Implementation Details」）。
  - lightyear 的 `Rooms`（`lightyear/crates/replication/replication/src/visibility/room.rs:63, 104`）也能表達。
  - GYO2 照 P7，這是作者的規則（遊戲在 `ShowPlayers` 裡加），Engine 的 `PeerVisibility` 已經夠用。

### 8.3 其他玩家的內插（E5）

- **現況**（修訂 2 重查）：
  - 遠端玩家在 Frame 內插：`InterpolateRemotes`，`ClientWorld.cpp:2808`。
  - `BlendPose`（`src/present/Interpolation.cpp:63`）只在 `life` 不同時不混合，所以**缺口還在**：穿門時，別人的畫面上 B 會從門口滑到遠處的房間。
- **成熟做法**：
  - lightyear 的 `SkipFrameInterpolation`：可以由送出端複製過來的標記，說明寫「例如角色瞬移時」（`lightyear/crates/core/frame_interpolation/src/lib.rs:87-95`）。
  - Unity Netcode 的 `GhostField.MaxSmoothingDistance`：兩個快照之間跳太遠就不平滑（`com.unity.netcode/Runtime/Authoring/GhostFieldAttribute.cs:60-69`）；預測物件的 `DefaultTranslationSmoothingAction` 超過 `maxDist` 就跳（`Runtime/Snapshot/DefaultTranslationSmoothingAction.cs:30-40`）。
  - Source 的 no-interp parity bits（`source-sdk-2013-files/src/game/shared/shareddefs.h:959-960`）。
  - Doom 3 的 `idActor::Teleport` 直接設位置、不內插（`doom3-files/neo/game/Actor.cpp:1745-1757`）。
- **建議（照 lightyear 與現有的 `life`）**：
  - `PlayerBody` 或旁邊加一個「瞬移的世代」計數，穿門時 +1；`BlendPose` 看到它不同就不混合。
  - 這和現有的 `life` 是同一個機制。可以考慮把 `life` 一般化成「不連續的世代」，重生、穿門共用。
  - 用世代而不用距離閾值：TARDIS 的門口兩邊相距固定，用 Unity 的閾值也行，但世代不會誤判正常的高速移動。
- **注意**：內插拿掉之後，B 在 A 的畫面上會「在門口消失、在室內出現」。A 在門外，看得到 B 消失；但 A 透過門看到的室內裡，B 同一幀出現，所以視覺上是連續的。前提是門相機也畫遠端玩家：它們在預設層上，不必另設。

### 8.4 腳步聲的先例

- 修訂 2 重查，兩處都已經把大跳當成瞬移，穿門不用改：
  - 腳步聲：平面移動超過 `teleport_distance`（2 m）就重設（`src/present/SoundCues.cpp:236`、`sfx.json:20`）。
  - 走路動作：`src/sim/PlayerAnimation.cpp` 約 `:175`。

---

## 9. 聲音跨門（可選）

- **現況**：
  - Engine 的混音器沒有 3D，只有左右增益（`engine/modules/audio/include/engine/audio/Mixer.hpp:37-49`）。
  - 遊戲算增益：方位＋距離衰減（`SpatialGains`，`SoundCues.cpp:79`）、乘上一個 `occludedGain`（`HeardGains`，`SoundCues.cpp:94-103`）。
  - 遮擋是一條直線射線（`ClientWorld.cpp:1267-1276`）。
- **TARDIS 的情況**：室內在 1 km 外，室內的聲音在門外聽不到（超出距離），門外的聲音在室內也聽不到。門開著時，這和期待的不一樣。
- **做法**（若要做）：
  - 聲源和聽者在不同空間、而且門開著時，把聲源位置用 `M⁻¹` 轉到聽者那一邊，當作從門口附近發出，再乘一個「穿門」係數。
  - 和 Wwise 的 Rooms/Portals 同一個概念（主會話 O9 時比過，未採用）。
- **建議：不做**。照 P8（`v8-arch-gyo2-overhead-ui-o9`：聲音模型維持現狀，不擴大），列為已知的限制。使用者若要，可以在 portal Module 有了「點轉換」之後，用很小的改動加上。

---

## 10. 歸屬總表

| 東西 | 歸屬 | 理由 |
|---|---|---|
| `PerspectiveProjection::nearClipPlane`（斜裁切） | **Engine**：camera Module | 投影的機制，不知道門；Bevy core 的欄位 |
| 材質／sprite 引用 `CameraTarget` 當貼圖；`SourceTargetDesc` 的 HDR 格式 | **Engine**：render、world_render | render target 的機制；小地圖、監視器、鏡子都會用 |
| 螢幕座標取樣的 unlit 材質 | **Engine**（E0 之上的內建材質）或遊戲 | Bevy 是範例資產（`.wesl`），不在 core；可以先由遊戲寫，第二個用處出現再收進內建 |
| 材質的 clip plane（E8） | **Engine**：render（E0 之上） | 材質的機制；Immersive Portals、Lague、Valve 都用 |
| 門對（portal pair）的元件；門對門的變換；門相機的建立與每幀更新；門面 mesh（帶厚度）；線段穿門判定；射線續傳；點與向量的轉換 | **Module**（新的 `portal`，Engine 的 Module，自己維護、介面是我們的） | 通用的機制，任何遊戲都能用；不依賴角色控制器。Bevy core 沒有，屬 Bevy 生態的東西（待定題 Q3） |
| 穿門時改 `PlayerBody`（位置、`viewBasis`）、空間 tag、`InsideBounds`／`killHeight` 按空間判 | **遊戲** | 角色控制器是遊戲的（`PlayerBody` 在遊戲） |
| 內插的「不連續世代」 | **遊戲**（`present/Interpolation`） | 內插在遊戲層 |
| 外殼與室內的資料（模型、門錨點、室內地圖片段）、門的開關、TARDIS 旅行的規則 | **遊戲** | 產品的內容與規則 |
| 門兩邊的相關性 | **遊戲**（`ShowPlayers`） | P7：作者決定 |
| 多個地圖片段放在同一個 World | 現在是**遊戲**（`LoadArena`）；要不要提升為 Engine 未判 | 第 7.1 節 |

偏離 Bevy 的地方：
- Bevy 沒有 portal 模組，門對門的邏輯在範例（`mirror.rs`）裡。GYO2 把它收成一個 Module，是因為 TARDIS 一定是一對門、穿越與射線續傳要和網路一起用。範例的做法（寫在遊戲裡）在第二個門種類出現時會重複。
- 衝突點：無（Module 只用 camera、render、transform 的公開元件）。
- 膠水量：門相機的每幀更新一個 System，和 Bevy 範例的 `update_mirror_camera_on_main_camera_transform_change`（`mirror.rs:546-580`）同等。

---

## 11. 建議的分批與先後

**修訂 2**：C1、E0 都已合併，T0 不用再等。T0、T1 的實際範圍、PR 拆法與先後以[動工宣告](../portal-declaration.zh-Hant.md)為準（T1 的 Engine 部分拆成 `portal`、`portal_view` 兩個 Module）。T5 不開卡，有需要再說。

### 11.1 總覽

```text
TARDIS（裡面比外面大）
├─ T0  high｜Engine 渲染機制：斜裁切近平面、材質引用 render target、來源 target 的 HDR 格式 ··· 等 C1、E0 合併
├─ T1  high｜最小可行版：固定的外殼＋室內，看得到兩邊、自己走得過去、子彈穿得過去 ············ 等 T0
│   ├─ portal Module：門對、變換、門相機、帶厚度的門面、線段判定、射線續傳
│   └─ 遊戲：外殼與室內的資料、穿門改 PlayerBody（viewBasis）、空間 tag、遠端內插的不連續世代
├─ T2  high｜外殼瞬移（TARDIS 旅行）：門 A 在固定步裡換位置；旅行中門關著或通佔位空間 ··········· 等 T1
├─ T3  high｜跨門的分身與材質 clip plane（第三人稱、其他玩家穿門不缺半身） ···················· 等 T1、E0
├─ T4  —   ｜怪物穿門：navmesh off-mesh link、視線續傳 ··············· 等尋路 Module、怪物線
└─ T5  —   ｜不建議做／等需要：外殼連續移動＋站在外殼上、聲音穿門、stencil 路徑、遞迴 >1、縮放門
```

### 11.2 各批

| 代號 | 內容 | 上段／下段 | 模型／檔位（建議） | 完成條件（摘要） |
|---|---|---|---|---|
| T0 | camera：`PerspectiveProjection::nearClipPlane`（照 Lengyel，改寫成 GYO 的左手、0～1 深度、有限遠平面）；C1 的陰影分段改用沒有斜裁切的投影切。render／world_render：`ImageRef` 加 `CameraTarget`、`SourceTargetDesc` 加格式 | **上段**（公開介面、資料形式） | 實作 Opus／high；審查 Opus／high；純粹審查 Fable／high | 斜裁切：投影後門面上的點深度＝0、門後的點被裁、剔除跟著；材質引用 target 時 RP-3 的順序成立；HDR target 的顏色空間（RD-15） |
| T1 | 第 11.1 節的 T1 | **上段**（新的 Module 的公開介面；預測與回滾） | 實作 Opus／high；穿門的預測與回滾那段照變速箱可局部用 xhigh（計畫核准時定）；審查 Opus／high；純粹審查 Fable／high | 例子 1～5 在三平台 CI 上成立；穿門那一步預測錯時回滾重算的位置與朝向正確；遠端玩家穿門不滑行；子彈穿門打中室內 |
| T2 | 外殼瞬移 | 下段（遊戲規則） | Opus／high | 例子 6；外殼瞬移的那一步有人正在穿門時的行為由宣告定 |
| T3 | 分身＋clip plane | 上段（材質的介面） | Opus／high | 第三人稱穿門時兩邊各畫一半 |
| T4 | 怪物穿門 | 依尋路 Module 的計畫 | — | — |

先後的理由：
- T0 要等 C1（`RenderTextures` 的基盤改動）與 E0（材質 shader 的形狀）合併。這兩個是渲染 C～F 第 1、2 波的開頭（批次表〈機制層總覽〉「渲染 C～F 的實作先後」）。不等的話，T0 會和它們改同一組檔。
- T1 是使用者要的「看得到另一邊＋走過去」的最小可行版，T2～T4 都建在它上面。
- 機制層總覽要加一列：「門（portal）：T0 渲染機制＋portal Module（T1）」。

### 11.3 T1 的最小範圍（給開卡用）

- 一台外殼、一間室內，外殼不動，門一直開著。
- 渲染：兩台門相機，一台外看內、一台內看外，各一張跟著主目標大小的 HDR target；門面是帶厚度的盒子＋螢幕座標取樣。
- 移動：線段穿門 → 改 `feet`、`viewBasis`；外殼的箱子是獨立的 collider，在門口的通道內排除。
- 網路：全部可見；不連續世代。
- 子彈：射線續傳 1 次。
- 不做：E7～E10。

---

## 12. 待定題與未確認

### 12.1 已定的題（2026-12-05，使用者在 side chat，全部選 A）

決定照下面各題標「已定」的選項。理由照各題寫的推薦理由。side chat 轉交時補了三點，使用者沒有異議：

- Q1：(C) 會動到 Kernel 的 World 語意；(B) 沒有出貨的先例。
- Q2：GYO 已經有相機畫到 render target 的機制。
- Q3：照「建機制這一輪不保守」（`gyo2-mechanism-not-conservative`）。


**Q1 室內放在哪**（第 3 節）
- **(A) 同一個 World 的保留座標上＋一對門**【推薦；**已定**】：物理、子彈、網路都在一個 World 裡，只有穿門那一下轉座標。結構和 Minecraft 的 TARDIS mod 相同（室內在別處＋一對門），只是「別處」不是另一個維度。
- (B) 室內和外殼疊在原地，stencil 遮罩＋碰撞層切換：找不到出貨遊戲處理碰撞的證據。兩個空間的陰影、相關性都要分；外殼一動，室內就變成移動平台。
- (C) 室內是另一個 World：要做實體跨 World 搬移、Render 同時抽兩個 World、跨 World 的子彈與 AI，等於改 World 的語意。

**Q2 渲染做法**（第 4.1 節）
- **(A) 畫到貼圖上（照 Bevy `mirror.rs`）**【推薦；**已定**】：Bevy core 的做法；TARDIS 只要遞迴 1 層。代價是每扇門一張全螢幕的圖、門內的 MSAA 另開。之後效能批量到瓶頸再考慮 (B)。
- (B) stencil（照 Immersive Portals、Valve）：記憶體少、遞迴便宜。但要補深度＋stencil 格式、pipeline 的 stencil 狀態、同一目標多個 view 的 pass 結構；Bevy、Godot 都沒有現成的。

**Q3 門對門的邏輯放哪**（第 10 節）
- **(A) 新的 Engine Module `portal`；穿門改角色、空間規則放遊戲**【推薦；**已定**】：變換、門相機、線段判定、射線續傳都是通用機制，第二個門種類（電梯、傳送點）可以直接用。照 `gyo2-mechanism-not-conservative`，這一輪建機制，不先放遊戲等以後抽。
- (B) 全部先放遊戲，第二個用處出現再抽成 Module：和 Bevy 的範例一樣。代價是之後抽出時要改遊戲的呼叫點。
- (C) 連穿門改角色也放進 Module：Module 得認得 `PlayerBody`，違反依賴方向（Engine 不依賴遊戲，AGENTS §1.3）。不可行，列出來只是為了說明邊界。

**Q4 外殼會不會動、怎麼動**（第 5.3、6.6 節）
- **(A) 只做瞬移（TARDIS 旅行）；旅行途中門關著，或門通到一個佔位空間**【推薦；**已定**】：所有找到的 TARDIS mod 都這樣做。
- (B) 也做連續移動（例如被載具載著走）：要做 Immersive Portals 的動態穿越判定、門上那一點的速度轉換、移動平台。Immersive Portals 自己都說這部分還沒做完。
- (C) 外殼永遠不動：最簡單，但 TARDIS「旅行」就沒有了。

**Q5 穿門時缺半身的瑕疵**（第 6.4 節）
- **(A) T1 接受（約 0.3 秒、只有第三人稱與其他玩家看得到），T3 再補分身＋clip plane**【推薦；**已定**】：先讓最小可行版跑起來，T3 的材質 clip plane 要等 E0。
- (B) T1 就做：T1 會變大，而且要等 E0 的 clip plane。

### 12.2 未確認

- Immersive Portals 的兩邊碰撞合併（`PortalCollisionHandler.java`）、渲染迴圈（`core/render/` 的 `FrontClipping.java`、`CrossPortalEntityRenderer.java`）：網頁研究沒讀到源碼。
- 網頁上 GitHub 源碼的行號都是約略值（±5 行）。
- NTM Immersive Portals 附加 mod、Gallifrey's Legacy、Mini Tardis 的源碼。
- Lengyel 2005 論文的深度精度數字；Valve 的一手講稿與 wiki；Prey（2006）與 Antichamber 的門是怎麼做的（找不到一手技術資料）。
- 出貨遊戲裡「室內疊在原地＋穿門切換碰撞層」的記載（Q1 (B) 的證據）。
- Minecraft 的光照是否跨 Immersive Portals 的門（第 4.4 節）。
- Recast off-mesh connection 的細節（第 7.4 節；本機沒有 Recast 源碼）。
- avian 的內插重設交給外部 crate `bevy_transform_interpolation`，本機沒有，未讀（avian `src/interpolation.rs:6-12, 177`）。
- SDL GPU 的 stencil 行號引自本機建置目錄裡的 SDL3 源碼（`include/SDL3/SDL_gpu.h`），版本未和 gyo2 鎖定的版本核對。

### 12.3 要取得源碼才能確認的（不下載；要時先回報主會話）

本卡沒有下載任何東西。若主會話要補第 12.2 節的前兩項，可以考慮取得：
- `iPortalTeam/ImmersivePortalsMod`（GitHub，已封存）：只需要 `collision/`、`render/`、`teleportation/` 底下幾個檔。檔案大小未查。

---

## 附錄：網頁出處

- Immersive Portals：GitHub `iPortalTeam/ImmersivePortalsMod`（分支 `1.20.4`，已封存）；wiki https://qouteall.fun/immptl/wiki/Implementation-Details 、https://qouteall.fun/immptl/wiki/API-for-Other-Mods.html 、https://qouteall.fun/immptl/wiki/Portal-Animation.html
- TARDIS Refined：https://github.com/WhoCraft/TardisRefined （`dev/1.20.1`）；版本說明 https://modrinth.com/mod/tardis-refined/version/fabric-mc1.20.1-v2.1.7
- NTM Immersive Portals：https://github.com/MianReplicate/NTM-Immersive-Portals
- Adventures in Time：https://github.com/amblelabs/ait （`main`）
- Valve Portal：CS50 Games 2018 第 11 講筆記 https://cs50.harvard.edu/games/2018/notes/11
- Lengyel：https://terathon.com/code/oblique.html 、https://terathon.com/gdc07_lengyel.pdf
- Sebastian Lague：https://github.com/SebLague/Portals （`Assets/Scripts/Core/Portal.cs`）
- CodeParade：GitHub `HackerPoet/NonEuclidean`（`NonEuclidean/Portal.cpp`）
- 原地疊放的 stencil 示範：https://discussions.unity.com/t/bigger-on-the-inside/600612 、https://github.com/noisecrime/Unity-StencilPortalRoomCube 、https://github.com/TruAmbition/shaders-impossible-geom
