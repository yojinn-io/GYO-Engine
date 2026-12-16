# 渲染管線 G 段「景深＋動態模糊」的小宣告（`v8-arch-gyo2-render-g`）

更新：2026-12-16（G1 實作，第 1.7 節）。Owner：G 段任務卡（GYO2 主會話 `local_cb825af5` 開）。**狀態：動工前已核准**（使用者 2026-12-16「照建議，都核准」，HANDOFF `v8-arch-gyo2-1216-approve-wave1`；Q-G-1＝A，第 7 節；其餘照本頁）；G1 實作中，G2、G3 未動工。
總宣告：[渲染管線宣告](render-pipeline-declaration.zh-Hant.md)（第 5 節的樹、第 5.1 節的批次表、第 8 節）。後處理鏈的現況在 [D 段分頁](render-pipeline-d-declaration.zh-Hant.md)第 3.10、3.11 節（「目前的畫面」兩張互換、TAA）。G 段寫成分頁，不在總宣告裡占節號（同 D、F 段）。

**核心一句**（照總宣告）：Engine 只給「只有 Engine 做得到」的機制（後處理 pass 在鏈上的位置、深度與 motion vector 怎麼交給 shader、跨幀的相機狀態）；景深與動態模糊的式子是 Engine 給的預設規則，作者可以換掉；哪台相機開、焦距與光圈多少、快門角多大，是遊戲的資料（過場的相機軌道寫它們）。

**用詞**照總宣告：**卡片判**＝這張卡照命名規範、別家原始碼與已定原則自己判，可推翻；〔Engine〕／〔作者〕＝前提；〔源〕／〔文〕／〔知〕＝查證等級。

## 0. 共通

### 0.1 讀的版本與依據

- gyo2 `01d5cc51d`（D 段 #420／#480／#495、C 段、E 段、F 段都已合併）；工作樹 `gyo2-render-g-35f83e`。
- Bevy `6a911653f`（本機 `~/Code/GitHome/bevy`，0.20.0-dev）；Godot `94fc09c`（本機）。Unreal、Unity URP／HDRP 本機沒有原始碼，只有記憶，標〔知〕。
- **開卡的決定**：#416 過場宣告 Q7＝A（HANDOFF `v8-arch-gyo2-cutscene-q1-q6-q7`，使用者 2026-12-02「Q1 選 A，Q6 選 A，Q7 選 A」）——景深、動態模糊加進渲染清單、另開一批排在 D3 之後，**推翻總宣告第 8 節把 DOF、motion blur 列為「不做／留給別條線」那一點**。理由（使用者）：過場的鏡頭通常需要景深，事後再加就得回頭改渲染線。2026-12-16 使用者「開計劃中的卡」。
- **第一個使用者**：過場的相機軌道（`timeline`）；也要能在一般相機上開（主會話 brief）。過場宣告第 6.1 節已寫明「G 加了景深的元件之後，加 `float` 曲線軌的種類去寫它，`gyo.timeline` 格式不變」（`cutscene-declaration.zh-Hant.md:191`；`timeline.zh-Hant.md:120`）。
- 已定、這段要對進去的：RP-1～RP-4（總宣告第 9 節）；RP-3 的「讀的 target 必須這一幀寫過或明示沿用」；「目前的畫面」兩張互換（D 段第 3.10 節，Bevy 的 `post_process_write`）；TAA 的歷史、`reset` 的寫回、motion vector prepass、前一幀的 transform（D 段第 3.3、3.11 節）；Bevy 為主參考（`v8-arch-gyo2-hierarchy-bevy-and-primary-reference`）；本機重 GPU 量測先問（`warn-before-heavy-local-runs`）。

### 0.2 現況（程式，G 段前）〔源〕

- **後處理鏈**：`camera_render` 在 compose stage 照 System 的先後把 pass 放進相機的 `PostProcess`：`QueueTaaPasses` → `QueueBloomPasses` → `QueueTonemappingPasses` → `QueueFxaaPasses`（`engine/modules/camera_render/src/CameraRenderModule.cpp:360-380`）。讀改式的 pass 用 `TakePostProcessWrite`（讀目前的、寫另一張、互換，`engine/modules/render/src/Compose.cpp:142-152`）；bloom 讀目前的畫面、疊回同一張（`Bloom.cpp:89-91`）；最後由輸出 pass 放到目標（`Compose.cpp:43-47`）。
- **相機要不要「畫面」**：`ExtractCameraSettings` 依 `Hdr`、`Msaa`、`Fxaa`、TAA 決定（`CameraRenderModule.cpp:213-218`，`PictureNeedOf`）。這個 System 已有 **16 個參數＝Kernel 的上限**（`:186-195`）；D3 因此另開了 `ExtractCameraTaa`（D 段第 3.11 節第 2 點）。
- **深度**：有畫面的相機的深度是 `CameraPictures` 的 render target（`ExtractedCamera::depth`），TAA 的 pass 已經取樣它（`Taa.cpp:109`）。GYO 的 clip 深度近 0、遠 1、遠平面有限（`MakePerspective`、`MakeOrthographic`，`engine/math/.../Matrix4.hpp:167-202`）；Bevy 是 reversed-Z、透視的遠平面在無限遠。多重取樣的貼圖不能取樣（SDL 3.4.0 `SDL_gpu.c:1265-1271`，D 段第 0.3 節）。
- **motion vector**：只有 TAA 相機有。`PrepassNeedOf(..., taa)` 才配 `Rg16Float` 的 motion target（`Prepass.hpp:31-35,44-53`）；prepass 只在 `camera.taa && camera.motion` 時寫 motion（`Prepass.cpp:138-143`）；前一幀沒有 jitter 的 `clipFromWorld` 存在 `TaaHistories::Entry::previousClipFromWorld`（`Taa.hpp:89-104`）；`world_render` 只在 World 有 `TemporalAntiAliasing` 時抄 `PreviousGlobalTransform`／`PreviousSkinPose`（`WorldRenderModule.cpp:109-136`），`mesh_render` 的 `ExtractPreviousMeshes3d` 同條件（`MeshRenderModule.cpp:185-192`）。單位是 uv，`(這一幀 − 前一幀) × (0.5, −0.5)`（`RenderCommands.hpp:608-616`、`prepass_motion.frag.hlsl`），同 Bevy。
- **鏡頭切換**：只有 `TemporalAntiAliasing::reset`（`Drawables.hpp:615-627`），由 `world_render` 的 `NoteTaaResets`／`SettleTaaResets` 在下一個 First 寫回 false（`WorldRenderModule.cpp:80-107`）。
- **每幀借用的 target**：`RenderTargetCache::Take`（Bevy 的 `TextureCache`，`RenderTargetCache.hpp`；C1 的陰影已在用）。
- **全畫面 pass 的多輸出**：`PassFullscreen::moreTargets`（D3 為 TAA 加，`RenderCommands.hpp:579`）。
- **沒有**：景深、動態模糊（`git grep -i "depthoffield\|motionblur"` 在 `engine/`、`plugins/` 都沒有）。

### 0.3 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| DOF、motion blur 的 pass 放在鏈上的哪裡、讀哪張畫面與深度、輔助 target | **〔Engine〕** | 合成與 target 由 Engine 排；作者伸不進後端 |
| motion vector 給「不開 TAA 的相機」、前一幀的 view 由誰留 | **〔Engine〕** | 跨幀的渲染側狀態（RP-2）；作者不知道 prepass 要什麼 |
| 鏡頭切換（cut）時不要把前後兩個鏡頭混在一起 | **〔Engine〕**機制、**〔作者〕**觸發 | 只有作者（過場的軌道、遊戲）知道哪一幀是切換；同 TAA 的 `reset` |
| 景深與模糊的式子 | **〔Engine〕**給預設、**〔作者〕**可換 | RP-1：作者用同一個「讀目前的、寫另一張」的機制寫自己的全畫面 pass；motion vector 用公開的 `MotionVectorPrepass` 拿（第 2.3 節第 1 點） |
| 哪台相機開、焦距、光圈、快門角，過場裡怎麼變 | **〔作者〕** | 遊戲的資料；過場的軌道寫元件的欄位（第 3 節） |

## 1. G1 小宣告：景深（`v8-arch-gyo2-render-g1`）

Opus／high（上段：公開介面＝相機的元件 `DepthOfField`；後處理鏈的位置）。前置：D 段（已合併）。

### 1.1 查到的事

**〔源〕Bevy**（`crates/bevy_post_process/src/dof/`）：

- `DepthOfField{mode, focal_distance, sensor_height, aperture_f_stops, max_circle_of_confusion_diameter, max_depth}`（`mod.rs:78-145`），`#[require(TonemappingPass)]`（`:78`）。預設（`:330-342`）：`focal_distance` 10、`aperture_f_stops` 1.0 與 `sensor_height` 0.01866（`PhysicalCameraParameters::default`，`bevy_camera/src/camera.rs:320-328`，Super 35）、`max_circle_of_confusion_diameter` 64、`max_depth` ∞、`mode` `Gaussian`。`from_physical_camera`（`:355-361`）讓 DOF 與 `Exposure` 用同一組物理參數。
- `DepthOfFieldMode{Bokeh, Gaussian}`（`:150-167`）：`Gaussian` 是兩個可分離的 pass（水平、垂直）；`Bokeh` 是 Barré-Brisebois 的六角形散景，兩個 pass，第一個寫兩張（MRT）、第二個讀兩張（`dof.wesl:1-16`、`mod.rs:759-802`）。第二張是和主圖同大小、同格式的**輔助貼圖，從 `TextureCache` 每幀借**（`prepare_auxiliary_depth_of_field_textures`，`:491-523`）。
- 抽取時算好 `coc_scale_factor = sensor_height / (aperture_f_stops · V · (V − sensor_height))`，`V`＝焦平面處的 view 高：透視 `2 · focal_distance · tan(fov/2)`、正交 `area.height()`（`:686-750`）；自訂投影不做。分母 `max(ε)`：焦距為 0 時不模糊而不是 NaN。
- shader（`dof.wesl`）：每個像素從深度算 CoC 直徑（`calculate_circle_of_confusion`，`:100-140`）——`scale · |d − s|`，透視再乘 `s / d`（`clip_from_view[3][3] != 1`），乘畫面高（像素），夾到 `[0, max_coc]`；深度先夾到 `max_depth`。Gaussian 用 `gaussian_blur`（`gaussian_blur.wesl`：σ＝CoC×0.25、取 ceil(1.5σ) 格、兩格一取樣靠 bilinear）；Bokeh 用 box blur（`:152-190`）。**輸出的 alpha 一律 1**（`gaussian_blur.wesl:71`、`dof.wesl:164,190`）。
- 位置：`depth_of_field.after(bloom).before(tonemapping)`（`mod.rs:257`）；讀寫走 `post_process_write`（`:855`）；讀的是**主 pass 的深度**（`ViewDepthStencilTexture`，不需要 prepass；`configure_depth_of_field_view_targets` 只是讓深度可綁，`:456-466`）。MSAA 時綁多重取樣的深度（`:405-411`）。

**〔源〕Godot**：

- `CameraAttributesPractical`：`dof_blur_far_enabled／distance(10)／transition(5)`、`dof_blur_near_enabled／distance(2)／transition(1)`、`dof_blur_amount(0.1)`（`scene/resources/camera_attributes.h:81-90`）——以「遠、近兩段距離」表示，不是物理參數。`CameraAttributesPhysical`：`frustum_focal_length` 35 mm、`frustum_focus_distance` 10 m、`exposure_aperture` 16（`:131-140`），由景深公式（hyperfocal）換成上面那組遠近距離（`camera_attributes.cpp:385-413`）。品質與形狀（box／hexagon／circle）是專案設定（`rendering_server_enums.h:766-777`）。
- 位置：在 tonemap 之前、auto exposure 之前，讀內部的 HDR 圖與深度（`renderer_scene_render_rd.cpp:495-553`）。**透明背景的 viewport 關掉 DOF、印警告**（`:497-500`）。

**〔知〕Unreal、Unity**：Unreal 的 Cinematic DOF 由 `CineCameraActor` 的 Focus Distance、Aperture（F-stop）、Sensor 決定，Sequencer 直接動畫這幾個欄位（拉焦）。Unity URP 兩種模式：Gaussian（開始、結束距離、最大半徑）、Bokeh（focus distance、focal length、aperture）；HDRP 有 Physical Camera 與 Manual Ranges 兩種。

**比較的結論**：Bevy 的物理參數（焦距、光圈、感光元件高）和 Unreal 的電影相機、Godot 的 Physical 同一種，過場的拉焦就是動畫 `focal_distance`（第一個使用者要的）。Godot Practical／URP Gaussian 的「遠近距離」是另一種寫法，Godot 自己也是由物理參數換過去；不另給（「空殼刪掉」；要時 RC-G1-3）。

### 1.2 設計（卡片判）

**例子**：安全屋出發的過場，過場相機帶 `Hdr`、`TemporalAntiAliasing{}`、`DepthOfField{focalDistance: 2.5, apertureFStops: 2.8}`。鏡頭先對著近處的門（2.5 m，遠景模糊），軌道在 1.5 秒內把 `focalDistance` 拉到 12 m（門外的走廊清楚、門框模糊）。每幀：`ExtractCameraLens`（暫名）抽 `DepthOfField`、算好 CoC 的係數放進 `ExtractedCamera` → 這台相機因此要畫面 → `PostProcess` 裡 TAA → bloom → **DOF 兩個 pass** → tonemapping → 輸出 pass。

1. **元件**（render 的 `Drawables.hpp`，`world_render` 登記；雜湊不寫，同 `Bloom`）——**照 Bevy 的名字、欄位與預設**：
   - `DepthOfField{mode, focalDistance, sensorHeight, apertureFStops, maxCircleOfConfusionDiameter, maxDepth}`，`mode` 是 `DepthOfFieldMode{Gaussian, Bokeh}`，預設同 Bevy（`Gaussian`、10、0.01866、1.0、64、∞）。只看 `Camera3d`。
   - Bevy 的 `PhysicalCameraParameters`／`from_physical_camera` 不給：GYO 的 `Exposure`（B4）沒有用物理參數那條路（「空殼刪掉」；要時 RC-G1-4）。
   - 預設值寫在元件的初始值（同 `Bloom`、`DistanceFog`）。批次表〈每批的設計審查〉第 6 項的「預設值放在資料檔」：元件的欄位就是作者的資料（作者在自己的資料或程式裡給值），作者要改就在自己的相機的元件上給值（逐台相機），同 picking P1 宣告第 11 節第 3 點（`picking-p1-declaration.zh-Hant.md`）對 `Pickable` 的判法；不另開 Engine 的預設資料檔（卡片判，同 D 段已合併的元件）。
2. **抽取**：新的抽取 System（暫名 `ExtractCameraLens`，在 `ExtractCameras` 之後、`ExtractCameraSettings` 之前；同 `ExtractCameraTaa` 的位置與理由：`ExtractCameraSettings` 已到參數上限）讀 `DepthOfField`、`MotionBlur`（G2）、`Msaa`，把結果寫進 `ExtractedCamera`：
   - `ExtractedCamera::depthOfField`（暫名）：`mode`、`focalDistance`、`cocScale`、`maxCoc`、`maxDepth`。`cocScale` 照 Bevy 的式子在 CPU 算（純函式 `DepthOfFieldCocScale`），焦平面處的 view 高**直接從 `ComputedCamera::clipFromView` 取**：透視 `V = 2 s / m[5]`（`m[5] = 1/tan(fov/2)`）、正交 `V = 2 / m[5]`。所以不讀 `Projection` 元件、不需要 Bevy 的「自訂投影不做」（GYO 的 `Projection` 只有兩種，`Camera.hpp:112`）。
   - `ExtractCameraSettings` 的「要畫面」多一個條件：有 `depthOfField`（參數不增加，讀 `ExtractedCamera` 的欄位，同它讀 `camera.taa`）。
   - **MSAA 的相機不跑、計數**（`DofSkipped`，同 TAA、SSAO 的 `MeshRenderStatus` 計數）：多重取樣的深度不能取樣（第 0.2 節）。**偏離 Bevy**（Bevy 綁多重取樣的深度）；要 MSAA＋DOF 時是 RC-G1-1。
3. **pass**（render 的純函式 `CameraDepthOfFieldPasses(shaders, camera, pictures, textures, cache)`；`camera_render` 的 `QueueDepthOfFieldPasses` 放進 `PostProcess`，**排在 `QueueBloomPasses` 之後、`QueueTonemappingPasses` 之前**，同 Bevy `after(bloom).before(tonemapping)`）：
   - `Gaussian`：兩個 pass，各取一次 `TakePostProcessWrite`（水平：讀 A 寫 B；垂直：讀 B 寫 A），輸入＝來源＋相機的深度。
   - `Bokeh`：第一個 pass 取一次 write，寫目的與**輔助 target**（`moreTargets`，D3 的機制）；第二個再取一次 write，讀來源＋輔助 target＋深度。輔助 target **從 `RenderTargetCache::Take` 借**，描述＝相機畫面的描述（Bevy 從 `TextureCache` 借，`mod.rs:491-523`）：不加新的「依 need 保留／建立／釋放」的同步（〈後續小事〉C4 結構整理第 6 項的重複不再增加）。輔助 target 這一幀先被第一個 pass 整張寫過再讀，RP-3 成立。
   - 參數（`PassFullscreen::parameters`）：方向（Gaussian）、`focalDistance`、`cocScale`、`maxCoc`、`maxDepth`、`clipFromView` 的兩個 z 項（深度 → view z 的解析式：透視 `z = m[14] / (d − m[10])`、正交 `z = (d − m[14]) / m[10]`；不呼叫 `Inverse`，〈後續小事〉E3 (5) 的 `Inverse(clipFromView)` 不再多一處）、是不是正交。
4. **shader**（`render/shaders/`，HLSL，由 `sdl_gpu` 編好嵌進去，P22 (a) 的內建路，同 bloom、TAA）：`dof_gaussian.frag`（方向以參數分支）、`dof_bokeh_first.frag`（兩個輸出）、`dof_bokeh_second.frag`（兩個輸入）；共用 `DepthOfField.hlsli`（CoC、Gaussian、box blur）。照 Bevy 的 `dof.wesl`、`gaussian_blur.wesl` 移植，**和 Bevy 不同的兩處**：
   - **深度**：GYO 是正向、遠平面有限的深度。背景（清除的深度 1）＝遠平面的距離，再夾到 `maxDepth`。Bevy 的透視背景是無限遠。差別：`maxDepth` 為 ∞ 時，GYO 背景的 CoC 是 `scale · (far − s) · s / far`，Bevy 是極限值 `scale · s`；`far` 遠大於 `s` 時兩者接近，但都夾在 `maxCoc` 以下。
   - **alpha**：GYO 的畫面是 premultiplied、可以是透明的（沒有清除色、疊在前一台相機上的相機，D 段第 3.10 節）。模糊**四個通道一起做**（premultiplied 下這就是正確的模糊），不像 Bevy 輸出 alpha 1——Bevy 輸出 1 會讓疊上去的相機在 DOF 之後整片不透明。Godot 在透明背景時直接關 DOF。膠水：shader 少寫一個常數。
5. **bytes 的畫面**（沒有 `Hdr` 的相機）：照存的值模糊（同 FXAA 的 bytes 路，RD-15）。Bevy 的 LDR 主圖是 sRGB 格式、讀到線性值；GYO 的 bytes 畫面不能開別的格式的 view（D 段第 3.10 節的偏離表）。結果：bytes 相機的模糊在編碼後的值上平均，暗部略亮。卡片判，記在偏離表；要線性時作者開 `Hdr`。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| `require(TonemappingPass)` 自動補 | `DepthOfField` 本身讓相機要畫面（`PictureNeedOf` 多一個條件） | GYO 沒有 required component | 一個條件 |
| 抽取時讀 `Projection` 算 view 高；自訂投影不做 | 從 `clipFromView` 取 | `ExtractedCamera` 已有它；GYO 只有兩種投影 | 無 |
| MSAA 時綁多重取樣的深度 | MSAA 的相機不跑、計數（`DofSkipped`） | SDL 的多重取樣貼圖不能取樣 | 一個計數；RC-G1-1 |
| reversed-Z、透視的背景在無限遠 | 正向深度、背景＝遠平面 | GYO 的投影（`MakePerspective`） | shader 的深度換算一個式子 |
| 輸出 alpha 1 | 四個通道一起模糊 | GYO 的畫面 premultiplied、可透明（相機疊加） | 無 |
| LDR 主圖讀到線性值 | bytes 畫面照存的值模糊 | SDL 不能開別格式的 view；RD-15 | 無 |
| `PhysicalCameraParameters`、`from_physical_camera` | 不給 | `Exposure` 沒有物理參數的路；空殼刪掉 | 無；RC-G1-4 |
| Gaussian 的一對權重下溢成 0 時 `w1 / (w0 + w1)` 是 0/0（NaN 座標，結果看後端） | 權重為 0 時跳出迴圈 | 焦平面附近（CoC < 約 0.3 px）的像素都走這條；NaN 座標的取樣各後端不保證 | shader 一行；權重隨距離遞減，等於 CPU 參考的「跳過」 |
| 一個 shader 檔、以 shader def 分四個入口 | 三個 shader 檔＋參數分方向 | GYO 的全畫面 pass 一個 shader 一個入口；MRT 的簽名不同的要分檔（同 TAA） | 三支包裝檔 |

### 1.3 判定（合併前）

- **G1-1**（cpu，`render.data`）：`DepthOfField` 的預設＝Bevy 的值；`DepthOfFieldCocScale` 對照 Bevy 的式子（倍精度另算，容許 1e-6），透視與正交、焦距 0 時有限值（Bevy 的 `max(ε)`）、`V ≤ sensorHeight` 時夾住；深度 → view z 的兩個式子對照 `Inverse(clipFromView)` 的結果（測試裡用 Inverse 當參考）；Gaussian 的 σ、取樣格數、權重的 CPU 參考（`DepthOfFieldReference.hpp`，照 `gaussian_blur.wesl`、`dof.wesl` 逐步）。
- **G1-2**（cpu，`render.extract`／`render.pipeline3d`）：只有 `Camera3d` 的 DOF 抽得到；帶 `DepthOfField` 的相機有畫面（沒有 `Hdr`、`Msaa`、`Fxaa`、TAA 也有）；`PostProcess` 的順序是 TAA → bloom → DOF → tonemapping → FXAA；Gaussian 兩個 pass、讀寫互換、輸入含相機的深度；Bokeh 第一個 pass 的 `moreTargets` 是借來的輔助 target、第二個讀它；輔助 target 的描述＝畫面的描述；`FirstUnwrittenRead` 為空；MSAA 的相機上沒有 DOF 的 pass、`DofSkipped` 計數；沒有 `DepthOfField` 的相機的 pass 列表和 G1 前一樣。
- **G1-3**（shader，`sdl_gpu.shaders`）：三支 shader 嵌進去、資源數和 `ShaderAbi.hpp` 一致；Windows 的 `sdl_gpu.linkage`（DXIL，L1）通過（MRT 的語意號）。
- **G1-4**（gpu，`sdl_gpu.dof`，Lavapipe）：16×16 的場景，兩個平面在不同深度（例 2 m 與 20 m）、各帶一條高對比的邊：
  - 焦點在近平面時，近平面的像素**和沒有 DOF 時一樣**（CoC 0 時只取中心，±0 byte）、遠平面的邊被模糊；焦點移到遠平面時反過來。
  - 每個像素和 `DepthOfFieldReference` 差 ≤ 2 byte：Gaussian 與 Bokeh、`Hdr`（tonemapping `None`）與 bytes 各一案。
  - 透明清除、疊在前一台相機上的相機：模糊後 alpha 不被抬成 1（和參考比）。
- **G1-5**：既有測試照過——`sdl_gpu.hdr`、`sdl_gpu.bloom`、`sdl_gpu.taa`、`sdl_gpu.fxaa`、`sdl_gpu.msaa`、`render.*`、`camera.module`；第 1.4 節的突變全部 killed。
- **既有判定的改動**：無預定。

### 1.4 測試與突變

- 測試：新 `tests/common/render/DepthOfFieldTests.cpp`（`render.data`）；`PipelineWorldTests.cpp`（`render.extract`）約三案；`SDLGPUTests.cpp`（`sdl_gpu.shaders`）一案；新 `plugins/sdl_gpu/tests/DepthOfFieldTests.cpp`：`sdl_gpu dof:` 約 5 案（ctest `sdl_gpu.dof`，標籤 `gpu`）。
- 突變：新 `tests/common/render/dof_mutations.json`，**門檻 20**。候選（每個寫出別的抓不到的錯）：`cocScale` 少乘 `sensorHeight`；view 高用 `m[0]` 不用 `m[5]`；正交也乘 `s/d`；深度沒夾到 `maxDepth`；CoC 沒夾到 `maxCoc`；CoC 用畫面寬不用高；深度 → view z 用了透視式子給正交；σ 用 CoC×0.5；取樣格數少一；Gaussian 第二個 pass 也走水平；Bokeh 第一個 pass 沒寫輔助 target；第二個 pass 沒混輔助 target；輔助 target 每幀新建（不經 cache）；alpha 寫成 1；DOF 排在 bloom 之前；DOF 排在 tonemapping 之後；MSAA 的相機照跑；沒有 `Camera3d` 也抽；帶 DOF 的相機沒有畫面。超過 20 個時先停下報數量與理由。
- 既有突變（D184）：find 落在 `ExtractCameraSettings`（`PictureNeedOf` 的條件）、`camera_render` 的 System 排序、`PictureNeedOf` 的全部重跑。

### 1.5 DI 與 RC

- **新 RD〔景深〕**（編號合併時由主會話排）：`DepthOfField` 在 `Camera3d` 上，讓相機要畫面；pass 在 `PostProcess` 的 bloom 之後、tonemapping 之前，讀目前的畫面與相機的深度、寫另一張（Bokeh 的輔助 target 從 `RenderTargetCache` 借）；premultiplied 的四個通道一起模糊；MSAA 的相機上不跑、計數。
- **RC-G1-1**：作者要 MSAA＋DOF → 深度 resolve（SDL 沒有深度的 resolve，要一個自己寫的全畫面 pass 取最近的樣本），或把 DOF 改讀 prepass 的單樣本深度。
- **RC-G1-2**：大 CoC 的效能成問題（`maxCoc` 64 時 Gaussian 每邊 24 格）→ 半解析度的 DOF（Godot 的 half texture、Unreal 的做法〔知〕）。
- **RC-G1-3**：作者要「遠近距離」式的參數（Godot Practical、URP Gaussian）→ 另一種寫法換成 `cocScale` 的輔助函式；不加第二套 shader。
- **RC-G1-4**：`Exposure` 加了物理參數的路 → `DepthOfField::FromPhysicalCamera`（Bevy 的 `from_physical_camera`）。
- **RC-G1-5**：viewport 比 target 小的相機要 DOF → CoC 以 viewport 的高換成像素、pass 設 viewport、取樣夾在 viewport 內（Bevy 也沒有，`dof.wesl:138`）。

### 1.6 停止條件

- 實作要改 Kernel、`camera`、net、object_fps_pvp 的程式 → 停下回報。
- 既有的像素判定（第 1.3 節 G1-5）的期待值必須改才能過 → 停下，不改期待值。
- Lavapipe 上 ±2 達不到、或 Metal 與 Lavapipe 差超過 ±2 → 停下報實測，不放寬。
- 要改 `PassFullscreen` 或後端的全畫面 pipeline 的形狀（`moreTargets` 以外）→ 停下交主會話（基盤介面）。
- 突變超過 20 個 → 停下報數量與理由。
- 時間超過估計的 1.5 倍，或單一問題超過 2 小時 → 停下回報。

估時：18～26 h〔估，未量；比 D1 的 bloom 少霧與 grading 的 ABI，多 Bokeh 的 MRT 與輔助 target〕。

### 1.7 實作時的變動（G1，卡片判）

和第 1.2～1.5 節不同、實作時定下的地方：

- **名字**：抽取 System 叫 `ExtractDepthOfField`（暫名 `ExtractCameraLens`）——一個元件一個抽取 System（Bevy 的 `ExtractComponentPlugin` 也是一個元件一個），G2 的 `MotionBlur` 另開自己的；模式是 `DepthOfField::Mode`（同 `Bloom::CompositeMode`、`Tonemapping::Method` 的巢狀寫法，暫名 `DepthOfFieldMode`）；計數是 `ExtractedCamera::depthOfFieldSkipped`／`MeshRenderStatus::DepthOfFieldSkipped()`（暫名 `DofSkipped`，縮寫照命名規範展開）。
- **畫面的描述只寫一處**：`render` 公開 `PictureDescOf(const CameraPictureNeed&)`，相機的畫面、第二張畫面與 Bokeh 的輔助 target 都用它；`RenderTargets.cpp` 內部的 `FollowingDescOf` 給畫面、多重取樣的畫面與深度共用（原 `MakePicture`）。`PictureNeedOf` 最後一個參數改名 `antiAliased` → `postProcessed`（DOF 也是讀這張畫面的後處理，不是抗鋸齒；commit `443ed9f79` 先叫 `readsAround`，設計審查 N2 指出比真正的條件窄，再改）。
- **GPU 判定的場景是 24×16**（第 1.3 節寫 16×16）：方的畫面分不出「CoC 用寬還是用高」（突變 `dof-coc-width`）。
- **突變 20 個**（門檻 20）：第 1.4 節的 19 個候選各一個（「取樣格數少一」做在 box blur：Gaussian 的迴圈一次取兩格，support 2 與 1 取一樣的樣本）＋ `dof-bokeh-first-no-diagonal`（第一個 pass 的第二個輸出，別的突變碰不到）。焦距 0 的 `FLT_EPSILON` 下限有 `[dof-coc-scale-zero]` 測，不另立突變（門檻內）。
- **既有突變的 find（D184）**：這批的改動使四個 find 不再剛好出現一次，照新程式改 find、意思不變：`pp-bloom-after-tonemapping`、`pp-bloom-before-resolve`（`postprocess_mutations.json`）、`pp-fxaa-before-tonemapping`（`taa_mutations.json`）；`tm-sync-filter`（`hdr_mutations.json`）因 `FollowingDescOf` 合併回一處，find 不改。`PictureNeedOf` 的參數改名跟著改 `antialias_mutations.json`、`hdr_mutations.json` 的 find／replace。

## 2. G2 小宣告：動態模糊（`v8-arch-gyo2-render-g2`）

Opus／high（上段：公開介面＝`MotionBlur`、`MotionVectorPrepass`；D3 的跨幀狀態（歷史）一般化；第 7 節 Q-G-1 若選 A，`TemporalAntiAliasing::reset` 移到相機那一層）。前置：G1（同一張卡、同檔：`camera_render` 的抽取與排序）。

### 2.1 查到的事

**〔源〕Bevy**（`crates/bevy_post_process/src/motion_blur/`）：

- `MotionBlur{shutter_angle, samples}`，預設 0.5、1（`mod.rs:75-116`）；`#[require(MotionVectorPrepass, TonemappingPass)]`（`:75`）。`samples` 是「每個方向的取樣數」，總共 `2·samples + 1`；0 等於關掉；`shutter_angle ≤ 0` 也不跑（`:204`）。快門角大於 1 是非物理的，Bevy 刻意綁在幀率上（`:79-97` 的說明）。
- 位置：`motion_blur.before(bloom).in_set(Core3dSystems::PostProcess)`（`:179`）；TAA 在 `EarlyPostProcess`，所以順序是 TAA → motion blur → bloom。讀寫走 `post_process_write`（`:222`）；輸入＝畫面、prepass 的 motion vector、主 pass 的深度（`:233-240`）。
- shader（`motion_blur.wesl`）：曝光向量＝`shutter_angle × motion`；沿它取 `2·samples` 點，每點加 `interleaved_gradient_noise(像素, globals.frame_count)` 的抖動（`:66`，`interleaved_gradient_noise` 在 `bevy_pbr/src/render/utils.wesl:43`）；樣本的權重用「樣本自己的速度投影到這個像素的方向上，夠不夠走到這裡」去掉背景滲進前景的錯（`:99-130`）；深度 0（reversed-Z 的背景）當背景；這個像素移動不到一個像素、或沒有樣本被接受時，用原色（`:133-141`）。
- `MotionVectorPrepass` 是公開的標記元件；`PreviousViewData` 給所有帶它的 view（`bevy_pbr/src/prepass/mod.rs:197-218`）；網格的 `PreviousGlobalTransform` 在 `PreUpdate` 抄（`:221-249`，D 段第 3.1 節已讀）。
- **鏡頭切換**：Bevy 的 motion blur **沒有**重設；只有 TAA 有 `reset`（D 段第 3.1 節）。切換的那一幀，motion vector 是「新鏡頭的位置 − 舊鏡頭的位置」，畫面會整片拖影一幀。

**〔源〕Godot**：核心沒有 motion blur（`git grep -i motion_blur` 在 `servers/`、`scene/` 沒有）。

**〔知〕Unreal、Unity**：
- Unreal 的 motion blur 參數：Amount（0.5）、Max（畫面的 %）、Target FPS；`FSceneView::bCameraCut` 是**整個 view 的一個旗標**，Sequencer 的 Camera Cut 軌在切換的那一幀設它，TAA／TSR 的歷史與 motion blur 都看它。
- Unity URP：`MotionBlur` volume（Mode：Camera Only／Camera and Objects、Quality、Intensity、Clamp）；HDRP 的歷史重設也在相機那一層（Cinemachine／Timeline 的 camera cut 觸發）。

### 2.2 前提：要先解的兩件

1. **motion vector 不再只屬於 TAA**：現在的條件全寫成「有 TAA」（第 0.2 節）。不開 TAA、只開 motion blur 的過場相機，要有 motion vector、前一幀的 view、前一幀的 transform。
2. **鏡頭切換**：過場會切鏡頭。兩種切法：
   - 換一台相機實體（過場宣告第 6.1 節：timeline 寫 `active`）：新相機沒有歷史 → 那一幀 motion blur 不跑（第 2.3 節第 4 點），**不需要作者做什麼**。
   - 同一台相機的 `Transform` 在某個 key 跳到別處（一條軌上的硬切）：只有作者知道。要一個旗標（第 7 節 Q-G-1）。

### 2.3 設計（卡片判；第 4 點的旗標放哪交使用者）

**例子**：出發過場的相機帶 `Hdr`、`MotionBlur{shutterAngle: 0.5, samples: 3}`，不開 TAA。門向兩側滑開；第 2 秒軌道把同一台相機硬切到走廊另一端。每幀：`world_render` 因為 World 有帶 `MotionBlur` 的相機而抄前一幀的 transform → prepass 寫 motion vector → `PostProcess` 裡 motion blur（門的邊沿滑動方向拖影）→ bloom → tonemapping。硬切那一幀，作者設了切換的旗標 → motion blur 不跑（畫面清楚），下一幀起照常。

1. **`MotionVectorPrepass`**（新，公開的標記元件，Bevy 的名字；`Drawables.hpp`，同 C4 的 `DepthPrepass`、`NormalPrepass`）：帶它的相機有 motion vector。`TemporalAntiAliasing` 與 `MotionBlur` **帶來它**（同 SSAO 帶來兩種 prepass，`PrepassNeedOf` 的寫法；GYO 沒有 required component）。作者自己的時間性效果（RP-1：換掉 Engine 的 motion blur）只開這個標記就拿得到 motion vector，不必開 Engine 的 TAA 或 motion blur。MSAA 的相機上不寫 motion（motion target 是單樣本，和多重取樣的深度不能同一個 render pass），，計數（G2 審查後改成不計數，第 2.9 節）。
   - 這推翻 D 段第 3.3 節第 1 點的卡片判「`MotionVectorPrepass` 不做成作者的元件」。那一點的理由是「TAA 本身代表要 motion vector」；現在有第二個使用者（motion blur）和作者換掉它的需要（RP-1），理由不成立。不是使用者的決定，卡片判。
2. **跨幀的相機狀態一般化**（D3 的 `TaaHistories` → 每台有 motion vector 的相機一份）：
   - `TaaHistories` 改成「帶 motion vector 的相機的歷史」（暫名 `CameraHistories`）：每台存前一幀沒有 jitter 的 `clipFromWorld`、自重設起的幀數；**有 TAA 時再多兩張 TAA 的歷史 target**。鍵、換表整份丟、這一幀不畫就放掉，全照 D3（第 3.3 節第 3 點）。**不新增第二個同步函式**（〈後續小事〉C4 結構整理第 6 項的重複不增加），是把 D3 的那一個放寬。
   - `CameraTaa::previousClipFromWorld` 移到這份（所有 motion 相機共用）；prepass 寫 motion 的條件從 `camera.taa && camera.motion` 改成 `camera.motion`（`Prepass.cpp:138`、`Pipeline3d.cpp:356`）。
   - `world_render` 的 `KeepPreviousMeshes` 與 `mesh_render` 的 `ExtractPreviousMeshes3d`：條件從「有 `TemporalAntiAliasing` 的相機」改成「有 `TemporalAntiAliasing`、`MotionBlur` 或 `MotionVectorPrepass` 的相機」。沒有這三者的 World 照舊不付成本（大地圖）。
3. **`MotionBlur`**（`Drawables.hpp`，`world_render` 登記；Bevy 的名字、欄位與預設）：`MotionBlur{shutterAngle 0.5, samples 1}`。只看 `Camera3d`；讓相機要畫面、要 motion vector。`samples == 0` 或 `shutterAngle ≤ 0` 不跑（同 Bevy）。
4. **鏡頭切換時不跑**：相機的歷史「重設」的那一幀（新的歷史、切換的旗標、讀的那張沒有畫面——D3 的三個條件），motion blur 的 pass 不放（Unreal 的 camera cut 也關掉那一幀的 motion blur〔知〕）。Bevy 沒有這一條（第 2.1 節）。**切換的旗標放哪**交使用者（第 7 節 Q-G-1），建議 A：從 TAA 的 `reset` 搬到相機那一層，TAA 與 motion blur 都看它。
5. **pass**（render 的純函式 `CameraMotionBlurPass`；`camera_render` 的 `QueueMotionBlurPasses` **排在 `QueueTaaPasses` 之後、`QueueBloomPasses` 之前**，同 Bevy）：取一次 `TakePostProcessWrite`；輸入＝來源、motion target、相機的深度；參數＝`shutterAngle`、`samples`、噪聲用的幀數。
6. **shader** `motion_blur.frag`（照 `motion_blur.wesl` 移植），和 Bevy 不同的兩處：
   - **深度**：GYO 的背景是深度 1、越遠越大（Bevy 是 0、越遠越小）。「樣本在後面」的比較與「背景」的判斷反過來寫。
   - **噪聲的幀數**：Bevy 用全域的 `frame_count`；GYO 用這台相機自重設起的幀數（同 TAA 的 jitter，D 段第 3.3 節第 3 點），測試可以重現。
7. **噪聲函式**：`interleaved_gradient_noise` 照 Bevy 的式子（`bevy_pbr/src/render/utils.wesl:43`）放進共用的 `.hlsli`，CPU 參考同一份式子。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| `require(MotionVectorPrepass, TonemappingPass)` | `MotionBlur` 本身帶來 motion vector 與畫面 | 沒有 required component | 條件各一個 |
| `PreviousViewData` 是 view 實體的元件 | D3 的歷史放寬成「每台 motion 相機一份」 | 相機每幀重建；D3 已有以相機為鍵的那一份 | 改一個 Resource 的範圍 |
| MSAA 時讀多重取樣的 motion 與深度 | MSAA 的相機不跑、計數 | SDL 的多重取樣貼圖不能取樣；GYO 的 motion target 單樣本 | 一個計數；RC-G2-1 |
| 鏡頭切換沒有處理 | 重設的那一幀不跑 | 過場會硬切（第一個使用者） | 一個條件（旗標放哪：Q-G-1） |
| reversed-Z | 正向深度 | GYO 的投影 | 兩個比較反過來 |
| 噪聲用全域 `frame_count` | 每台自重設起的幀數 | 同 TAA；測試可重現 | 無（歷史已有計數） |
| MSAA 用 `textureLoad`、否則 `textureSample` | 一律 `SampleLevel`（深度用 point 取樣） | GYO 不跑 MSAA 的那一支 | 無 |
| 速度 0 時 `dot / 0`（未定義） | 速度乘積為 0 時相似度當 0 | 靜止的像素與樣本在 GPU 上算出 NaN 會依驅動不同 | 一個條件 |
| 樣本的格用 `textureLoad`（uv 1 時讀到圖外） | 樣本的格夾在圖內（`min(…, size − 1)`） | 圖外的格依 API 不同 | 一個 `min` |

### 2.4 判定（合併前）

- **G2-1**（cpu，`render.data`）：`MotionBlur` 的預設＝Bevy；噪聲函式對照 Bevy 的式子；`samples == 0`、`shutterAngle ≤ 0` 不跑；`MotionBlurReference.hpp`（照 `motion_blur.wesl` 逐步：曝光向量、取樣點、權重、移動不到一個像素時用原色）。
- **G2-2**（cpu，`render.extract`／`render.pipeline3d`）：
  - 只有 `MotionBlur`（沒有 TAA）的相機：有畫面、有 motion target、prepass 寫 motion、歷史有前一幀的 view；`PostProcess` 的順序是 TAA → motion blur → bloom → DOF → tonemapping → FXAA（全部開的相機）。
  - 只有 `MotionVectorPrepass` 的相機：有 motion target，沒有 motion blur 與 TAA 的 pass。
  - 重設的那一幀（新的歷史、切換的旗標）沒有 motion blur 的 pass；下一幀有。
  - MSAA 的相機上沒有 motion 也沒有 motion blur、計數。
  - TAA 相機的行為不變：D3 的 `[taa-*]` 全部照過（讀 `previousClipFromWorld` 的案改讀新位置，見「既有判定的改動」）。
- **G2-3**（cpu，來源 World）：`world_render` 在 World 只有 `MotionBlur`（或只有 `MotionVectorPrepass`）的相機時也抄前一幀；三者都沒有時不抄（`[re-*]` 同 D3 的做法）。
- **G2-4**（shader，`sdl_gpu.shaders`）：`motion_blur.frag` 嵌進去、資源數一致。
- **G2-5**（gpu，`sdl_gpu.motion_blur`，Lavapipe）：
  - 靜止的場景（相機與物體都不動）：像素**和沒有 motion blur 時一樣**（±0）。
  - 平移的方塊（前一幀的 instance 偏移數個像素）：每個像素和 `MotionBlurReference` 差 ≤ 2 byte，`samples` 1 與 3、`Hdr` 與 bytes 各一案。
  - 靜止的前景擋在移動的背景前：前景的像素不被背景滲入（和參考比；Bevy 的速度權重）。
  - 重設的那一幀：像素和沒有 motion blur 時一樣。
- **G2-6**：既有測試照過——`sdl_gpu.taa`（含 `[gt-reference*]`、`[gt-coverage]`）、`sdl_gpu.bloom`、`sdl_gpu.dof`（G1）、`render.*`、`world_render` 的測試；第 2.5 節的突變全部 killed。
- **既有判定的改動**（實作時寫「改判定的檢證」五點）：
  - D3 讀 `CameraTaa::previousClipFromWorld` 的測試改讀歷史的新位置。守的性質（motion 用前一幀沒有 jitter 的 view、重設時用這一幀的）不變；放寬面無。
  - Q-G-1 選 A 時：D3 寫 `TemporalAntiAliasing::reset` 的測試（`[taa-world-reset*]`、`[taa-world-first-reset]` 等，`PipelineWorldTests.cpp`）改寫相機那一層的旗標，寫回的案改成對新元件。守的性質（作者設、下一個 First 寫回 false、渲染側不寫回）不變。

### 2.5 測試與突變

- 測試：新 `tests/common/render/MotionBlurTests.cpp`（`render.data`）；`PipelineWorldTests.cpp`（`render.extract`）約四案；`world_render` 的測試約二案；`SDLGPUTests.cpp` 一案；新 `plugins/sdl_gpu/tests/MotionBlurTests.cpp`：`sdl_gpu motion blur:` 約 5 案（ctest `sdl_gpu.motion_blur`，標籤 `gpu`）。
- 突變：新 `tests/common/render/motion_blur_mutations.json`，**門檻 24**。候選：曝光向量不乘快門角；取樣點不加噪聲；噪聲用固定的幀數；速度權重拿掉；「樣本在後面」的比較沒反過來（照 reversed-Z 寫）；背景判斷用深度 0；移動不到一個像素時不退回原色；`samples == 0` 照跑；motion blur 排在 TAA 之前；排在 bloom 之後；重設的那一幀照跑；只有 `MotionBlur` 時 prepass 不寫 motion；只有 `MotionBlur` 時不抄前一幀的 transform；`MotionVectorPrepass` 不帶來 motion target；沒有三者時也抄（大地圖付成本）；換表不丟歷史（motion 相機）；前一幀的 view 不在重設時換成這一幀的；MSAA 的相機照寫 motion；`MotionBlur` 不帶來畫面；Q-G-1 A 時：切換的旗標不寫回、TAA 不看切換的旗標。超過 24 個時先停下報數量與理由。
- 既有突變（D184）：`taa_mutations.json` 裡 find 落在 `SyncTaaHistories`、`CameraTaaPass`、`PrepassOf`、`Queue3d` 的 motion、`KeepPreviousMeshes`、`ExtractPreviousMeshes3d`、`NoteTaaResets`／`SettleTaaResets` 的，照新程式改 find 後全部重跑；改不了的（被拿掉的機制）退役並在 dev_log 寫理由。

### 2.6 DI 與 RC

- **新 RD〔動態模糊〕**：`MotionBlur` 在 `Camera3d` 上，帶來畫面與 motion vector；pass 在 `PostProcess` 的 TAA 之後、bloom 之前；相機的歷史重設的那一幀不跑；MSAA 的相機上不跑、計數。
- **RD〔TAA〕、RD〔前一幀〕改寫**（D3 的 RD-31、RD-32，暫定號）：歷史與前一幀的抄寫的條件從「TAA」放寬到「motion vector」（`MotionVectorPrepass`，TAA 與 `MotionBlur` 帶來）。
- **RC-G2-1**：作者要 MSAA＋motion blur 或 MSAA＋TAA → 多重取樣的 motion target 與深度 resolve（同 RC-G1-1）。
- **RC-G2-2**：粒子、半透明的東西要被模糊 → 寫 motion vector（同 RC-D3-2）。
- **RC-G2-3**：要「重建濾波」式的 motion blur（McGuire 的 *A Reconstruction Filter for Plausible Motion Blur*，Bevy 說明裡比過的那種）、或模糊溢出物體邊界 → 換演算法（tile max velocity）。

### 2.7 停止條件

- 第 1.6 節的各條（Kernel、`camera`、net、object_fps_pvp；期待值；±2；基盤介面；時間盒子）。
- D3 的 `sdl_gpu.taa` 任何一案的期待值要改 → 停下，不改期待值。
- 放寬 motion vector 的條件後，`world_render` 的前一幀抄寫在預設的 `RunFrame` 下錯拍（Once 的前提被推翻）→ 停下。
- Q-G-1 沒有決定 → 第 2.3 節第 4 點與相關測試不寫，其餘照做；決定後補。
- 突變超過 24 個 → 停下報數量與理由。

估時：22～32 h〔估，未量；motion vector 一般化 8～12 h、motion blur 本身 12～16 h、Q-G-1 選 A 時另加 3～5 h〕。

### 2.8 實作時的變動（G2，卡片判）

和第 2.3～2.6 節不同、實作時定下的地方：

- **切換的旗標（Q-G-1 A）**：`CameraCut{bool reset = false}`（`Drawables.hpp`，`world_render` 登記）。不做成「放上、拿掉」的一次性元件，是一個 bool 欄位，同 D3 的 `TemporalAntiAliasing::reset` 的 Once 式：作者（或過場的遊戲程式在 timeline 的標記上，第 3.2 節第 3 點）寫 true，`world_render` 的 `NoteCameraCuts`（Last）記下這一幀畫了的、`SettleCameraCuts`（下一個 First）寫回 false（原 `NoteTaaResets`／`SettleTaaResets`，只換對象）。`TemporalAntiAliasing` 成為空的標記（`reset` 拿掉）——**D3 已合併的公開介面的改動**，列進合併前核准頁。
- **歷史另立一檔**：`CameraHistory.hpp`／`.cpp`——`CameraHistoryNeed`、`CameraHistory{reset, frame, previousClipFromWorld}`、`CameraHistories`、`SyncCameraHistories`，取代 `Taa.hpp` 的 `TaaNeed`、`TaaHistories`、`SyncTaaHistories`（放寬，不是第二份：第 2.3 節第 2 點）。TAA 的兩張歷史 target 是條目裡的 optional；jitter 與 motion blur 的噪聲用同一個幀數。`ExtractedCamera::history`（每台 motion 相機）＋`ExtractedCamera::taa`（只剩 TAA 自己的讀寫 target 與 jitter）。抽取 System `ExtractCameraTaa` → `ExtractCameraMotion`（讀 TAA、`MotionBlur`、`MotionVectorPrepass`、`CameraCut`）。
- **G1 審查留到 G2 的兩項**（第 9 節）：
  - 「要不要畫面」：`ExtractedCamera::postProcessed`，各效果自己的抽取 System（`ExtractCameraMotion`、`ExtractDepthOfField`）設、mount 在 `ExtractCameraSettings` 之前；`ExtractCameraSettings` 只看 `fxaa || postProcessed`，不再列效果清單（設計審查 S2、純淨審查 M5）。
  - 「MSAA 不跑」：`render` 的一個判斷 `IsMultisampled(samples)`，取代 `TaaSkipped`、`SsaoSkipped`、`DepthOfFieldSkipped`；計數仍在 `MeshRenderStatus`（`MotionBlurSkipped()` 新增），計數的位置不動（設計審查 N3、純淨審查 M4 的另一半，移位置會改 D3／C 的公開介面，留 C4 結構整理）。
- **shader**：motion 與深度一律讀「樣本所在那一格」的中心（Bevy 深度用 `textureLoad`、motion 線性取樣；GYO 的 motion target 是 Nearest，讀格中心兩者一致）；樣本或像素速度為 0 時相似度當 0（Bevy 的 0/0 未定義，偏離表加一列）。
- **GPU 判定的場景**：32×16、正交（一個世界單位＝一個像素），方塊移動 4 像素＝uv 1/8（Rg16Float 精確）。為了讓 shader 的每個決定在場景裡出現：移動的方塊在天空（沒有平面，深度 1）上、上面一條同速的條紋、快門 0.5（samples 1）與 1.5（samples 3）、一個只移動半像素的小方塊（移動不到一個像素用原色）、貼左邊緣的條紋（畫面外的樣本跳過）、另一案前景向下移動（動向不同的樣本不算）。共 5 案（第 2.4 節 G2-5 的四項＋動向不同一案）。
- **突變 24 個**（門檻 24）：shader 11（含噪聲函式 1；「樣本速度不除 2」是等價突變——`similarity` 的分母含同一個速度，乘積不變——退役，換成 `similarity` 拿掉 `abs`）、pass 5、抽取與排序 4、歷史 2、前一幀的抄寫 2。第 2.5 節的候選裡沒做的：「`MotionVectorPrepass` 不帶來 motion target」以「只開它時沒有 motion」做；「換表不丟歷史」沿用 D3 的 `taa-table-kept`（同一個函式）；「排在 TAA 之前」與「排在 bloom 之後」只做後者（前者 mount 成環，失敗的不是期待的那一條）；「切換的旗標不寫回」沿用 D3 的 `taa-reset-never-settled`（同一個 System）。另不做：沒有樣本被接受時退回原色（場景裡沒有每個樣本都被丟掉的移動像素）、只開 motion 時不做 TAA target（`[mb-world-alone]` 有查，門檻內）。
- **既有突變的 find（D184）**：12 個不再剛好出現一次，照新程式改 find、意思不變，無退役：`taa_mutations.json` 9 個（`taa-swap-same`、`taa-table-kept`、`taa-no-picture-no-reset` 到 `CameraHistory.cpp`；`taa-read-not-retained`、`taa-msaa-drawn`、`taa-after-bloom`；`taa-reset-never-settled`、`taa-reset-settled-same-frame` 改對 `CameraCut`；`taa-previous-without-taa`）、`dof_mutations.json` 2 個（`dof-msaa-drawn`、`dof-no-picture` 改對 `IsMultisampled`、`postProcessed`）、`ssao_mutations.json` 1 個（`ssao-msaa` 到 `Prepass.cpp` 的 `IsMultisampled`）。
- **既有判定的改動**：第 2.4 節「既有判定的改動」兩項之外，`[dof-skipped]`、`[pp-need-msaa]` 改用 `IsMultisampled`。改判定的檢證五點在 G2 的 dev_log。

### 2.9 G2＋G3 審查後的修正（卡片判）

設計審查（Opus／high，`design-review-g2g3.md`：blocker 0、should 5、nit 8）與純淨 Code Review（Fable／high，`pure-review-g2g3.md`：高 0、中 3、中低 4、低 3），都在主 checkout 的 `build/evidence/v8-arch-gyo2-render-g/`。

- **改了**：
  - **歷史的重設與 TAA 的重設分開**（純淨 #2、設計 N5）：`CameraHistory::reset`＝切換或新的歷史；TAA 讀的那張沒有畫面時只有 `CameraTaa::reset`，view 照接（TAA＋motion blur 的相機改了大小時不再少一幀模糊、motion 不再歸零）；換了目標或 Hdr 只重建 TAA 的 target，沒有 TAA 的相機不重設。Bevy 的 `PreviousViewData` 也不隨 TAA 的重設換掉。新判定 `[taa-history-taa-only-reset]`、`[taa-history-taa-off]`、`[taa-history-taa-on]`、`[taa-history-motion-only]`（含設計 S2：TAA 開關的轉換）。
  - **突變**（設計 S3）：`mb-prepass-motion-taa-only`（prepass 寫 motion 的條件）、`mb-history-reset-view-kept`（重設時前一幀的 view）換掉 `samples` 0、快門 0 照畫的兩個（畫了也只是原圖、多一個 pass；條件由 `[mb-pass-no-samples]`、`[mb-pass-no-shutter]` 判），門檻 24 不變；`taa_mutations.json` 加 `taa-history-reset-by-taa`（上一條的分開）。
  - **參數照 float4 lanes 的規則**（設計 N4，`Fullscreen.hlsli`）：`MotionBlurParameters` 改成四個 float，幀數在 CPU 取 64 的餘數（float 精確）。
  - **契約的字**：`CameraCut` 要在切換的那一幀、渲染 World 抽取之前設，讀 `TimelineMarker` 時排在 `TimelineSet` 之後（設計 S1；`Drawables.hpp`、RD-32、`timeline.zh-Hant.md` 第 4.2 節）；只帶 `MotionVectorPrepass` 的 MSAA 相機不寫 motion、**不計數**（設計 S4：沒有 Engine 的效果被跳過，作者的效果看得到相機沒有 motion target；第 2.3 節第 1 點的「計數」改成這樣）；重設那一幀的 motion 不可信（設計 N6）；樣本的格夾在圖內列進偏離表（N7）；新 RC-G2-4 逐物體的瞬移（N8）；第 2.8 節快門 1.5 的那一句（S5）、各處引用（N1～N3）。
- **不改**：shader 的 `behind` 裡多餘的 `< 1`、`/2` 與 `*2`、不足一像素在迴圈後才判（純淨 #8）——照 Bevy `motion_blur.wesl` 逐行，留著方便對照；CPU 參考逐行轉寫（純淨 #10）——同 G1 的 DOF 參考，參考的用途是分出 GPU 與式子的差，式子本身由 Bevy 對照與突變判；`LinkageTests` 寫死的數（D 段起的寫法）；`taa-world-reset-*` 的 tag 名（突變的期待用它）。
- **交主會話〈後續小事〉**（結構，動到 D3／C 的公開介面或 `world_timeline`，不在本卡）：
  1. 「誰需要 motion」在 `camera_render`、`world_render`、`mesh_render` 各寫一次（純淨 #1）：`MotionVectorPrepass` 當唯一的標記（TAA、`MotionBlur` 的相機由一個 System 補上，Bevy 的 required components），下游只看它。
  2. 每個效果一套 skipped 的旗標與計數、放在 `MeshRenderStatus`（純淨 #3；G1 審查 N5 的 `ExtractedCamera` 變大、C4 結構整理第 6 項同類）：效果的 enum＋bitmask＋計數陣列，移到 `camera_render`。
  3. `PrepassNeedOf` 的 bool 參數列與 MSAA 判斷一半在呼叫端（純淨 #5）：參數物件。
  4. `CameraCut` 與 `TargetUpdate::Once` 是兩份 Note／Settle 的 latch（純淨 #6）：抽一個 template；欄位名 `reset` 是 Bevy 的，改不改一起看。
  5. timeline 的種類每個欄位一個手寫 struct（純淨 #7，`world_timeline` 的內建種類也是）：`FieldKind` template（Bevy 的 `animated_field!`），改 `world_timeline` 的公開介面。
  6. `plugins/sdl_gpu/tests/` 的 `Device()`、`Picture`、`Off` 等 helper 18 份（純淨 #10）：抽共用 header。

## 3. G3 小宣告：過場的軌道寫景深（`v8-arch-gyo2-render-g3`）

Opus／high（上段：新的膠水 Module 與它的種類名）。前置：G1；過場線的 `world_timeline`（已合併）。

### 3.1 查到的事

- 過場宣告第 6.1 節：「G 加了景深的元件之後，`world_timeline` 這一側或 G 的膠水加 `float` 曲線軌的種類去寫它，`gyo.timeline` 格式不變、`version` 不升——同內建的 `camera.fov`」（`cutscene-declaration.zh-Hant.md:191`）。
- 種類的口：一個型別（`kName`、`Value`、`Target`、`bool Write(Target&, const Value&)`），`AddTrackWriter`／`RegisterTimelineKind<K>` 登記（`timeline.zh-Hant.md` 第 4 節）；`timeline_model` 是 `world_timeline` 與 `model` 之間的膠水 Module 的先例（`default=no`，`world_timeline` 本身不依賴 model）。
- Bevy：動畫寫任何元件的欄位（`AnimatedField`，`bevy_animation/src/animation_curves.rs:215`），`DepthOfField` 只是普通元件（過場宣告第 6.1 節已引）。

### 3.2 設計（卡片判）

1. 新的膠水 Module **`timeline_render`**（`default=no`；依賴 `world_timeline`、`world_render`；同 `timeline_model` 的形）。`world_timeline` 不依賴 render（Match 不帶渲染的 Module）。
2. 種類兩個（`float` 曲線，寫綁定實體的 `DepthOfField` 的欄位；實體沒有這個元件＝`NoTarget`，同 `camera.fov` 對正交相機）：`depthOfField.focalDistance`（拉焦）、`depthOfField.apertureFStops`（光圈）。名字照 `transform.translation`、`camera.fov` 的寫法（元件或 Module 名＋欄位，lowerCamel）。
3. **不加的**：`MotionBlur` 的欄位、`mode`、`maxCoc` 等（第一個使用者沒點名；作者要時用同一個口自己加，或之後補——「空殼刪掉」）；鏡頭切換的旗標不做成曲線種類——切換是一個時點的事，作者用 timeline 的標記（`TimelineMarker`）在遊戲裡設（Q-G-1 的旗標）。要 Engine 代做時是 RC-G3-1。

### 3.3 判定、測試、突變

- **G3-1**（cpu，`timeline_render` 的測試）：兩個種類登記了（`TimelineKinds`）；曲線在播放頭的時刻寫進 `DepthOfField` 的欄位；綁到沒有 `DepthOfField` 的實體＝`NoTarget`、不寫；`Release` 之後不再寫（照 `world_timeline` 的寫入時機，不另訂）；`gyo.timeline` 的格式與 `version` 不變（既有的格式測試照過）。
- 突變：測試與突變放 `tests/common/world_timeline/`（`timeline_model` 的先例：`TimelineModelTests.cpp`、`mutations.json`），突變加在同一個 `mutations.json`，**本批新增上限 6 個**：種類名打錯、寫錯欄位（兩個對調）、`NoTarget` 時仍寫、沒登記種類、寫入時不看 `writing`。
- 停止條件：要改 `gyo.timeline` 格式、`world_timeline` 的公開介面，或 `timeline_model` 的形狀不夠用 → 停下交主會話。

估時：4～6 h〔估，未量〕。

### 3.4 實作時的變動（G3，卡片判）

- 照第 3.2 節做，沒有變動：`timeline_render`（`engine/modules/timeline_render/`，`config/modules.csv` 一列，`default=no`，依賴 `world_timeline;render;world_render`），兩個種類的名字公開成常數（`kFocalDistanceKind`、`kApertureFStopsKind`）。文件寫在 [timeline.zh-Hant.md](timeline.zh-Hant.md) 新第 4.2 節。
- 測試：新 `tests/common/world_timeline/TimelineRenderTests.cpp`（ctest `timeline_render.module`，`cpu`）3 案：兩個種類登記了、名字；曲線在播放頭的時刻寫兩個欄位、其他欄位不動、沒有 issue；沒有 `DepthOfField`＝兩條軌各一個 `NoTarget`、不放上元件；播完放手後不再寫。連結的檢查（`gyo_expect_links`）同 `timeline_model`。
- 突變 4 個（上限 6）：種類名、寫錯欄位、兩個種類各自沒登記。第 3.3 節的「`NoTarget` 時仍寫」「寫入時不看 `writing`」不做：兩者由 `world_timeline` 的 `ApplyKind`／`WriteTracks` 決定，不在膠水裡（`wtl-` 突變已有）。

## 4. 分批、先後、PR

```text
v8-arch-gyo2-render-g（一個 PR，批各自 commit；fewer-prs）
├── G1 render-g1   high｜DepthOfField（Gaussian／Bokeh）、ExtractCameraLens、輔助 target 借 cache   18～26 h
├── G2 render-g2   high｜MotionVectorPrepass、歷史一般化、MotionBlur、鏡頭切換時不跑（Q-G-1）   22～32 h
└── G3 render-g3   high｜timeline_render：depthOfField.focalDistance／apertureFStops              4～6 h
                                                                              合計 44～64 h〔估〕
```

| 批 | 段別（根據） | 實作者／設計審查／驗證者（模型／檔位） | 純淨 Code Review | 前置 | 估 |
|---|---|---|---|---|---|
| G1 | 上段（公開介面：相機的元件、後處理鏈的位置） | Opus／high、Opus／high、Opus／high | `pure-code-reviewer`，Fable／high（Engine 機制級：後處理鏈與跨幀狀態） | D 段（已合併） | 18～26 h |
| G2 | 上段（公開介面：`MotionBlur`、`MotionVectorPrepass`；D3 的歷史與 Once 式寫回；Q-G-1 A 時改 TAA 的元件） | 同上 | 同上 | G1 | 22～32 h |
| G3 | 上段（新 Module 與種類名） | 同上 | 和 G2 一起看（同一次 Fable 審查，範圍含兩批） | G1 | 4～6 h |

- **先後**：G1 → G2 → G3（卡片判）。G1 是第一個使用者最需要的；G2 動 D3 的歷史與前一幀的條件，風險較高，放在 G1 的抽取 System 定形之後；G3 只依賴 G1，放最後是為了讓 G2 的 Q-G-1 定了之後一起看「切換的旗標要不要給 timeline 用」。G3 也可以排在 G2 之前（不碰同檔），主會話可改。
- **PR**：一個 PR（草稿先放這份宣告），批各自 commit；每批 dev_log 同一變更。設計審查每批一次（Opus／high，報告放主 checkout `build/evidence/v8-arch-gyo2-render-g/`）；純淨 Code Review 兩次（G1 後；G2＋G3 後）。
- **和其他卡**：G 碰的檔（`camera_render`、`render` 的 `Compose`／`Taa`／`Prepass`／`Drawables`、`world_render`、`mesh_render` 的前一幀抽取、`sdl_gpu` 的內建 shader 表）目前沒有別的卡在改（2026-12-16，主會話 brief：本週不開新功能）。動工前 fetch＋merge `gyo2`。

## 5. 判定的做法、平台、驗證的限制

- **像素比對照 D 段的先例**：GPU 讀回小 target（16×16）逐像素和 CPU 參考比（`DepthOfFieldReference.hpp`、`MotionBlurReference.hpp`，照 Bevy 的 shader 逐步寫，同 D1 的 bloom、D3 的 TAA 參考）；容差 ±2 byte。再加**不經參考的性質判定**，守住「參考和 shader 錯在同一處」時抓不到的部分（D 段第 3.11 節的教訓）：焦平面上的像素不變（±0）、靜止場景不變（±0）、重設幀不變（±0）、模糊之後 alpha 不被抬成 1、前景不被背景滲入。
- **GPU 測試只在 Linux 的 Lavapipe 跑**（L1 linux-x64 的 `ctest -L gpu`，`ci-runs-cpu-shader-only`）：Windows（D3D12）、macOS（Metal）的像素不在 CI。本機 Mac 會跑 Metal 的 `sdl_gpu.dof`／`sdl_gpu.motion_blur`（小 target，不是重 GPU 量測）；Windows 只有 `sdl_gpu.linkage` 的 DXIL 檢查（L1）。Windows 的像素沒有人看——這是現狀的限制，不另開實機場次（`ci-is-primary-standard`；過場產品接上時在實機看畫面）。
- **三平台的 shader 差異**：shader 走共通內容管線的內建路（`sdl_gpu` 的 shader 工具：HLSL → SPIR-V（Vulkan）、→ MSL（Metal）、→ SPIR-V-Cross → DXIL（D3D12），`ShaderTool.cpp`）。要注意的三處：
  - **迴圈次數由參數定**（CoC、`samples`）：三個後端都支援動態迴圈；HLSL 不加 `[unroll]`。
  - **MRT 的語意號**（Bokeh 的第一個 pass）：同 TAA，Windows 的 `sdl_gpu.linkage` 確認。
  - **深度貼圖的取樣**：同 TAA（`taa.frag.hlsl` 的 `depthSampler`），已在三平台建置過。
  - 已知的 SPIRV-Cross 問題（`ByteAddressBuffer` 裡的向量陣列，〈後續小事〉）只出現在 storage buffer；G 的參數都走 uniform（`cbuffer`），不碰。
- **完整重跑**：合併前在 Linux 主機（`docker --context gyo-linux`）跑 D184 的完整突變；開 seed 前確認 `--filter name=seed` 沒有別的 seed、主機 CPU 合計 ≤16（seed 4 CPU／8 GiB、最多 2 段各 2 CPU／4 GiB）。
- **幀時間**：照 `sdl_gpu.budget` 的做法加「只印、不判」的量測（DOF 的 Gaussian、Bokeh，motion blur 的 `samples` 1／3，各在小 target 上）。Object_PvP 整體的量測是重 GPU，**不做**，要時先問。

## 6. 〈後續小事〉裡觸發條件指向渲染結構的列：逐列判

| 列（`rebuild-batch-plan.zh-Hant.md`〈後續小事〉） | 判 | 理由 |
|---|---|---|
| **渲染 C4 的結構整理** (3) 一個 pass 一個 target 裝不下多輸出 | **不做** | G 只用既有的 `moreTargets`（Bokeh，同 TAA），不改 pass 寫入的表示；改它是動 `RenderCommands` 的基盤介面，另批 |
| 同上 (5) `PassDepth` 的名字、`RecordMeshes` 的大小 | **不做** | G2 只改 prepass「寫不寫 motion」的條件（一處），不碰 `RecordMeshes` 的結構 |
| 同上 (6) 「依 need 保留／建立／釋放」重複、`ExtractCameraSettings` 管太多 | **不做，但不加重** | G 不加新的同步函式：Bokeh 的輔助 target 借 `RenderTargetCache`，motion 的歷史是放寬 D3 那一份（第 1.2 節第 3 點、第 2.3 節第 2 點）；`ExtractCameraSettings` 不加參數（新的抽取 System 照 `ExtractCameraTaa` 的先例）。收斂成一個同步需要重排四個 Resource，是結構整理批的事 |
| 同上 (8) SSAO 常數兩份、(9) 整潔類 | **不做** | G 不碰 SSAO 與那些型別 |
| **C 段宣告第 4.8 節** (1) 三個處理器的命令列外殼 | **不做** | G 不碰處理器 |
| 同上 (2) `ExtractedCamera` 的 3D 欄位由多個 Module 回填 | **不做；會多兩個欄位** | 改成各 Module 自己的 resource 要動 `camera_render`、`mesh_render`、`effect_render` 的抽取，是基盤介面。G 照現在的形加 `depthOfField`、`motionBlur` 兩個欄位，之後的整理會多搬這兩個（照實記下） |
| 同上 (3) 命名與小整理 | **不做** | G 不碰那些名字 |
| **C 段的 RC 不在 `render.zh-Hant.md` 的 RC 表** | **做**（G 的實作批寫 render 頁的同一個 commit；+0.5 h） | 那一列的觸發是「下次動 `render.zh-Hant.md`」；G 合併時要在 render 頁加 RD 與 RC，順手把 RC-C1-1～4、RC-C1-8、RC-C2-1～6、RC-C4-1～4 照原文搬進 RC 表（只搬、不改號不改字）。主會話若要自己搬，告訴卡片，卡片就不做 |
| **渲染 F2 純淨 Code Review 的結構項目**（`GPUDevice` 判斷 stage 的邏輯散在四處；處理器無條件多編 dither variant；visibility range 表每個 pass 各傳一次） | **不做** | 觸發是「下一個碰 sdl_gpu 後端或 shader 處理器的批」。G 的全畫面 pass 走既有的後端（D3 的 `moreTargets` 已在），只在內建 shader 表加四支；不改 `GPUDevice` 的 stage 判斷、不改處理器。實作時若必須改 `GPUDevice.cpp`，停下重判這一列 |
| **`render.zh-Hant.md` 的 13 處暫定號**（觸發：「圖書管理員或下次動 `render.zh-Hant.md` 的卡一起定號」） | **不做** | 定號要整頁一起改，連同程式註解裡的 RD 號（例 `Taa.hpp` 的「RD-31」）跨好幾個 Module；G 自己的新 RD 也先用暫定號，交圖書管理員一次定 |
| **E3 的後續 (5)** `Inverse(clipFromView)` 算一次 | **不做，但不加重** | G1 的深度 → view z 用解析式，不再多一處 Inverse |
| `render_mutations.json` 的 stale find、突變 runner 的說明（觸發：「下一次動 render 的突變清單」） | **不做** | G 新開自己的突變目錄（`dof_mutations.json`、`motion_blur_mutations.json`），不改 `render_mutations.json` 與 `run_mutations.py`；`taa_mutations.json` 只改 G2 動到的 find |
| `RenderCommands.hpp:5-9` 開頭註解過時（Object_Connect #321） | **已處理（不屬 G）** | 現在的開頭註解已是 pass 的四種與 RP-3（`RenderCommands.hpp:1-12`），沒有「R2a 只有 2D」的字。建議主會話劃掉這一列 |

## 7. 交使用者的事

只列和 Bevy（主參考）不同、或會推翻已定的地方；其他是第 1～3 節的卡片判、可推翻。

**Q-G-1 鏡頭切換的旗標放哪**（推翻 D3 已合併的公開介面時才需要使用者定）。**決定：A**（使用者 2026-12-16「照建議，都核准」，HANDOFF `v8-arch-gyo2-1216-approve-wave1`）；改 D3 已合併的公開介面，照實列進合併前核准頁。背景：過場會在同一台相機的軌道上硬切；切換的那一幀 motion vector 是「新位置 − 舊位置」，motion blur 會把整個畫面拖一幀，TAA 會把兩個鏡頭混在一起。D3 已有 `TemporalAntiAliasing::reset`（Bevy 的形，只給 TAA）。

- **A（建議）切換是相機的事，放在相機那一層**：新的一次性元件（暫名 `CameraCut`，名字實作時照命名規範定）。作者（或過場的遊戲程式讀標記）在切換的那一幀放上；`world_render` 照 D3 的 Once 式在下一個 First 拿掉（`NoteTaaResets`／`SettleTaaResets` 改成看它）；渲染側：相機的歷史重設（TAA 不取樣歷史、motion blur 不跑、前一幀的 view 換成這一幀的）。**`TemporalAntiAliasing::reset` 拿掉**，TAA 改看它。
  - 根據：Unreal 的 `bCameraCut`、Unity HDRP 的歷史重設都在 view／相機那一層，TAA 與 motion blur 共用〔知〕。「這一幀和上一幀不連續」是一件事，之後的時間性效果（例 auto exposure、SSR 的時間濾波）也要看它。
  - 代價：改 D3 已合併的公開介面（偏離 Bevy 的 `TemporalAntiAliasing::reset`）；D3 的 `[taa-world-reset*]` 等測試與 TAA 的突變改寫對象（改判定的五點）；+3～5 h。
- **B 照 Bevy 的形各給一個**：`TemporalAntiAliasing::reset` 不動，`MotionBlur` 加 `reset`（同樣的 Once 式寫回）。
  - 代價：切換一次要設兩個旗標（同一件事兩處寫）；之後每個時間性效果各加一個。
- **C 照 Bevy，不處理**：motion blur 沒有重設；換相機實體的切換照樣乾淨（新歷史），同一台相機上的硬切會拖影一幀，過場作者要硬切就換一台相機。
  - 代價：過場的寫法受限；一般遊戲的傳送（玩家相機瞬移）也會拖影一幀。

**卡片判、和 Bevy 不同的地方（供知悉，可推翻）**：DOF 與 motion blur 在 MSAA 的相機上不跑、計數（SDL 的多重取樣貼圖不能取樣）；DOF 四個通道一起模糊（不輸出 alpha 1）；bytes 畫面照存的值模糊；view 高從 `clipFromView` 取；`MotionVectorPrepass` 做成公開的元件（推翻 D 段第 3.3 節第 1 點的卡片判）；D3 的歷史放寬成「每台 motion 相機一份」；motion blur 的噪聲用每台自重設起的幀數；重設的那一幀 motion blur 不跑（Bevy 沒有）；`PhysicalCameraParameters` 不給；景深的拉焦經新的膠水 Module `timeline_render`。

## 8. 待開卡清單

| 項目 | 觸發條件 | 說明 |
|---|---|---|
| 過場的產品接上景深（安全屋出發的過場相機掛 `DepthOfField`、軌道加 `depthOfField.focalDistance` 的拉焦；要不要 `MotionBlur`） | `v8-arch-gyo2-render-g3` 合併（本卡的 PR 合併） | 產品的程式與資料（`games/object_fps_pvp/`），本卡不碰（第 1.6 節的停止條件）。屬過場的產品線 |
| Q-G-1 選 A 或 B 時，過場的遊戲程式在硬切的標記上設切換的旗標 | 同上，且 Q-G-1 不是 C | 同上，產品那一側；Engine 不代做（RC-G3-1） |

**RC（不是卡，條件到了再開）**：RC-G1-1～4、RC-G2-1～3（第 1.5、2.6 節）；**RC-G3-1**：好幾個產品都在標記上設切換的旗標 → `timeline_render` 提供「標記名 → 切換」的現成讀者。

## 9. 交主會話的文件同步（本 PR 內）

- 總宣告 [render-pipeline-declaration.zh-Hant.md](render-pipeline-declaration.zh-Hant.md)：第 5 節的樹加 G 段、第 5.1 節的批次表加三列、第 8 節的「DOF、motion blur」改成指到本頁（照 #416 Q7 A）。本 PR 一起改。
- 批次表〈機制層總覽〉的「G 景深＋動態模糊 未開卡」：主會話記核准時改（卡片不碰批次表，避免和別張卡撞）。
- `render.zh-Hant.md` 的 RD 與 RC：實作後、合併前寫（第 1.5、2.6 節）。
- **G1 審查後的修正**（設計審查 `design-review-g1.md`、純淨 Code Review `pure-review-g1.md`，都在 `build/evidence/v8-arch-gyo2-render-g/`）：
  - **深度 → 距離、透視的 `s / d` 不再分投影種類**（純淨審查 M3；設計審查 S1 同處）：參數改成 `clipFromView` 的 z、w 兩列（`zScale`、`zOffset`、`wScale`、`wOffset`），距離＝`(zOffset − d·wOffset) / (d·wScale − zScale)`，Bevy 的 `s / d` 改寫成「焦距處的 clip w ÷ 該距離的 clip w」（透視＝`s / d`、正交＝1）；`DepthOfFieldCocScale` 的 view 高同理寫成 `2·(m[11]·s + m[15]) / m[5]`。原本以 `values[15] == 1` 判正交，綁死在 `MakePerspective`／`MakeOrthographic` 的形狀上。結果和第 1.2 節第 3 點的兩個式子相同（兩種投影都對照 `Inverse` 測，`[dof-view-*]`）。
  - **Gaussian 權重為 0 時跳出**（兩份審查都指出：CPU 參考有、shader 沒有）：見偏離表。
  - **DOF 自己宣告排在 tonemapping 之前**（設計審查 N1；Bevy `mod.rs:257` 的 `after(bloom).before(tonemapping)`）：tonemapping 的 mount 回到 D 段的樣子（`after(bloom)`），D3 的突變 `pp-fxaa-before-tonemapping` 的 find 還原成合併時的樣子。
  - 拿掉 `CameraDepthOfFieldPasses` 裡到不了的檢查（有畫面的相機一定取得到 write）；抽取 System 的 mount 共用一個 lambda（TAA、DOF）；shader 的「讀深度 → CoC」收成 `DofCircleAt`，σ、support 的倍數給名字。
  - **不在 G1 改、留到 G2**（G2 照 `MotionVectorPrepass` 的形狀一起收，核准頁照列；G2 的做法見第 2.8 節）：「要不要畫面」是 `ExtractCameraSettings` 裡的效果清單 OR（設計審查 S2、純淨審查 M5）；「MSAA 不跑」的判斷與計數有兩份、計數放在 `mesh_render`（設計審查 N3、純淨審查 M4）。
  - **不改、記下**：CoC 換成像素用畫面（＝target）的高、pass 不設 viewport（純淨審查 M2、設計審查 N6）——Bevy 的 `dof.wesl:138,154` 也用 `textureDimensions`、`dof/mod.rs` 不設 viewport，同 Bevy；viewport 比 target 小的相機見 RC-G1-5。`ShaderAbi` 的 `kDepthOfFieldBokehFirstTargets` 沒有使用者（同 D3 的 `kTaaTargets`），參數的 `resize＋memcpy` 第三份（`Compose.cpp` 的 `SetParameters` 是檔內的），併入〈後續小事〉C4 結構整理第 6 項。

