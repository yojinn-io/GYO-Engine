# 總宣告：渲染管線線（`v8-arch-gyo2-render-pipeline`）

更新：2026-11-27（修訂 1：記入使用者的決定，第 12 節）。Owner：渲染管線線的任務卡（GYO2 主會話開）。
**狀態：總宣告；第 11 節的決定點已由使用者決定（第 12 節），合併等使用者說「合併」。** 第 13 節 A1 小宣告：修訂 1（2026-11-27，設計審查與純淨 Code Review 之後）。 第 14 節 A2 小宣告（2026-11-27；修訂 1：設計審查與純淨 Code Review 之後，第 14.10 節）。 第 15 節 A3 小宣告（2026-11-28；修訂 1 第 15.8 節、修訂 2 第 15.9 節）。 第 16 節 A4 小宣告（2026-11-28；修訂 1 第 16.8 節、修訂 2 第 16.9 節）。 第 17 節 B1 小宣告（2026-11-29；2026-11-30 動工前核准，#392 已合併；實作的補充第 17.11 節、修訂 1 第 17.12 節）。 第 18 節 B2 小宣告（2026-11-30；修訂 1 照 Q-B2-1 A、Q-B2-2 C 改寫；2026-11-30 動工前核准（head 94acd5bf），asset 處理卡 #399 合併後開工、實作中；修訂 2 對齊 asset 處理宣告，第 18.10 節末；實作的補充第 18.11 節、審查第 18.12 節）。 這一階段只寫宣告與分批，不寫實作程式；各批開工前另寫小宣告（判定、測試、突變）。

**核心一句**（每一項都拿來對照）：**清單照原樣全做。Engine 只給「只有 Engine 做得到」的機制（畫到哪裡、pass 的先後、材質怎麼接 shader、光與影怎麼算）；PBR、tonemapping、後處理這些是 Engine 給的「預設規則」，作者可以換掉；遊戲自己的 shader、材質參數、哪個模式開哪些效果，是遊戲的資料。**

**用詞**：標「**卡片判**」的是這張卡照命名規範、別家原始碼與已定原則自己判的，不是使用者的話。前提標記：**〔Engine〕**＝只有 Engine 做得到；**〔作者〕**＝作者（遊戲或工具）能處理。查證等級：**〔源〕**＝讀過原始碼、附行號；**〔文〕**＝讀過標頭或文件的說明；**〔知〕**＝憑記憶、沒有查證。

## 0. 根據與讀的版本

- 工作樹 `gyo2-render-pipeline-2384e5`，基底 `origin/gyo2` 00738c36。
- 使用者的清單：[批次表](rebuild-batch-plan.zh-Hant.md)〈渲染管線線（全部要做，待開卡）〉（`v8-arch-gyo2-render-pipeline-scope`、`-render-after-big-map`）。
- 已定、這條線要對進去的：K.3-6（模擬的 World 與渲染的 World 分開，渲染的只經 Extract 唯讀拿資料；[render 頁](render.zh-Hant.md)第 5、7.2 節）、P22 的讀法 (a)（遊戲 shader 走共通內容管線，`v8-arch-gyo2-sdl-r2a-builtin-shaders-in-plugin`）、路線 (A)（新功能加在 Object_PvP、由模式配置決定開哪些，`v8-arch-gyo2-object-pvp-route-a`、`-mode-config-start`）、Bevy 為主參考（`v8-arch-gyo2-hierarchy-bevy-and-primary-reference`）、本機重 GPU 量測先問（`warn-before-heavy-local-runs`）。
- 別家原始碼：Bevy `6a911653f`（本機，0.20.0-dev，2026-11-10）、Godot `94fc09c`（本機，4.8 beta）；SDL 3.4.0 的 `SDL_gpu.h`（gyo2 建置目錄 `build/target/_build/test/_deps/sdl3-src`）。Unity SRP 只有記憶，標〔知〕。
- 美術規格草稿：主 checkout `build/evidence/art-spec-draft/art-asset-spec.zh-Hant.md`（不在 git，只讀）第 4、5 節的四項（第 7 節）。

## 1. 現況（gyo2 程式，2026-11-27）

| 清單的項目 | 現況 | 程式位置 |
|---|---|---|
| 光源、材質模型 | **沒有**。3D 是 unlit：貼圖×實例顏色 | `engine/modules/render/shaders/mesh3d.frag.hlsl`、`ShaderAbi.hpp:49-95`（「unlit」）；`Vertex3D` 帶法線但不綁（`RenderCommands.hpp:119-126`） |
| 陰影、skybox、IBL、SSAO | 沒有 | — |
| 遊戲自己的 shader | 沒有。只有 Plugin 內建的 2D 與 3D 兩組，建置時編好嵌進 `sdl_gpu` | `plugins/sdl_gpu/src/adapters/sdl/ShaderTool.cpp`、`src/EmbeddedShaders.hpp`；[SDL 頁](sdl.zh-Hant.md)第 7 節「shader 工具」 |
| 材質資料、熱重載 | 沒有材質系統。模型的 `Material` 只有 `baseColor`、`baseColorImage`，由作者自己讀了填進 `Mesh3d` 的 `color`／`image`；asset 沒有熱重載（RC-AS4） | `engine/modules/model/include/engine/model/ModelData.hpp:66-77`；`games/object_fps_pvp/src/client/ClientWorld.cpp:748`（`MaterialColor`）；[asset 頁](asset.zh-Hant.md) RC-AS4 |
| tonemapping、exposure／gamma | 沒有（PvP 盤點列了 exposure／gamma，R2b 沒做） | [render 頁](render.zh-Hant.md)「範囲の限界」；`games/object_fps_pvp/docs/porting-inventory.zh-Hant.md:82` |
| bloom、霧、color grading、AA | 沒有 | — |
| 粒子、decal、拖尾 | 沒有（2D 可用 `Shape2d` 每幀給頂點，[render 頁](render.zh-Hant.md)第 7.9 節） | — |
| 視錐剔除 | **有**（大地圖 S2）：`visibility` Module 的 `CheckVisibility`、`Aabb`、`VisibilityRange` | `engine/modules/visibility/src/VisibilityModule.cpp:28`；`Drawables.hpp:202` |
| instancing | **有**（大地圖 S6）：同鍵的 `Mesh3d` 自動成為一個 draw 的實例 | `Pipeline3d.hpp:144-153`（`Queue3d`）；`ShaderAbi.hpp:62-74` |
| LOD | 機制的一半有：`VisibilityRange` 的距離切換；代理網格是大地圖 S7（延後）；漸變（crossfade）沒有 | `Drawables.hpp:202`；[大地圖宣告](big-map-declaration.zh-Hant.md)第 8 節 S7 |
| mipmap、貼圖壓縮 | 沒有：貼圖只有 RGBA8 UNORM | `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:356`；`engine/modules/image/include/engine/image/PngLoader.hpp:16` |
| render target | 沒有：`CameraTarget::id` 只有 0（主目標）有對應，其他 id 的 pass 不畫、計數 | `engine/modules/camera/include/engine/camera/Camera.hpp:52-58`；[render 頁](render.zh-Hant.md)第 2 節 `target` |
| 多 pass／render graph | 一半：`RenderCommands::passes` 是照順序畫的 2D／3D pass 列表；`camera_render` 的 `CameraPasses` 每台相機一格、`ComposeCameraPasses` 照相機順序寫入。沒有 pass 之間讀寫貼圖的關係、沒有全畫面 pass | `RenderCommands.hpp:196-206`；`Compose.hpp:20-21`；`CameraRenderModule.cpp:73` |
| GPU 計時與除錯 | 沒有。只有 `sdl_gpu.budget` 經 `Capture` 量整幀（只印） | [render 頁](render.zh-Hant.md)第 2 節「幀時間的預算」 |

另外兩件記在批次表、這條線順手收：`RenderCommands.hpp:5-9` 開頭註解過時（Object_Connect #321 審查）；clip-from-world 在 visibility、`Pipeline2d`、`Pipeline3d` 三處各算一次（大地圖 #342 S-4，收斂要讓 `ComputedCamera` 多帶 clip-from-world，`Camera.hpp:122`）。兩件都排進 A1（第 5 節）。

## 2. 清單逐項：照原樣全做、各歸哪一批

```text
渲染管線                                         批次（第 5 節）
│
├─ 光照與陰影
│  ├─ 光源：方向光、點光、聚光；環境光／天空光   B4 render-lights-pbr
│  ├─ 材質模型：Lambert／Blinn-Phong 或 PBR       B4（建議 PBR＝StandardMaterial 當預設；Blinn-Phong 走 B2 的遊戲 shader）
│  ├─ 陰影：cascaded shadow map、點光 cube shadow  C1 render-shadow-csm、C2 render-shadow-point-spot
│  └─ 環境：skybox、IBL、AO（SSAO）               C3 render-sky-ibl、C4 render-ssao
│
├─ shader 與材質系統
│  ├─ 遊戲自己的 shader（P22）                    B2 render-game-shader
│  └─ 材質資料：參數、對應 shader、熱重載         B1 render-material、B3 render-hot-reload
│
├─ 後處理
│  ├─ tonemapping＋exposure／gamma                A4 render-hdr-tonemap
│  ├─ bloom、霧、color grading                    D1 render-bloom-fog-grading
│  └─ 抗鋸齒：MSAA 或 FXAA／TAA                   D2 render-msaa-fxaa、D3 render-taa（三個都做）
│
├─ 效果
│  ├─ 粒子                                        E1 render-particles
│  ├─ 貼花（decal）                               E3 render-decals
│  └─ 軌跡／拖尾                                  E2 render-trails
│
├─ 效能
│  ├─ 視錐剔除                                    已做（大地圖 S2）
│  ├─ instancing                                  已做（大地圖 S6）
│  ├─ LOD                                         距離切換已做（S2）；代理網格＝大地圖 S7（延後，歸大地圖線）；漸變 F2 render-lod-fade
│  └─ mipmap、貼圖壓縮                            F1 render-texture-compress
│
└─ 基礎設施
   ├─ render target                               A1 render-target
   ├─ 多 pass／render graph                       A2 render-phases
   └─ GPU 計時與除錯                              A3 render-gpu-debug（每個 pass 的 GPU 時間受 SDL_GPU 限制，第 4.7 節、Q1）
```

「或」的兩題（材質模型、抗鋸齒）：抗鋸齒三個都做（MSAA、FXAA、TAA 是不同取捨，作者照相機選）；材質模型 PBR 當預設、Blinn-Phong 由作者用遊戲 shader 寫（Q3，使用者已定，第 12 節）。

## 3. 別家對照

Bevy 是主參考；Godot 當第二家；Unity SRP 只有記憶。

| 題 | Bevy（`6a911653f`）〔源〕 | Godot（`94fc09c`）〔源〕 | Unity SRP〔知〕 | GYO（本宣告） |
|---|---|---|---|---|
| render graph | **已拿掉 graph 物件**：「Replace `RenderGraph` with systems」（#22144，commit `f1f41547f`，2026-01-28）——每台相機一個 schedule（`CameraRenderGraph`，`bevy_render/src/camera.rs:184`），`camera_driver` 照相機順序跑（`bevy_core_pipeline/src/schedule.rs:136`），pass 是 system set `Prepass → MainPass → EarlyPostProcess → PostProcess`（`:50`）；根是 `RenderGraph` schedule（`bevy_render/src/renderer/mod.rs:48`）；陰影這種不屬於相機的 view 是 `RootNonCameraView` | `RenderingDeviceGraph`：裝置層記錄所有命令、自動追蹤資源（`ResourceTracker`）、自動排序與插 barrier（`servers/rendering/rendering_device_graph.h:49,183`；`rendering_device.h:1764`） | URP 的 RenderGraph：pass 宣告讀寫、自動剔除沒人用的 pass、資源 aliasing | 照 Bevy：沒有 graph 物件。**誰產生 pass** 由渲染 World 的 schedule 排；**GPU 的先後**＝`RenderCommands` 的順序；pass 宣告讀哪些 target；同步交給 SDL_GPU（cycling，`SDL_gpu.h:309-329`）（第 4.3 節、Q2） |
| render target | `RenderTarget`（Window／Image／TextureView，`bevy_camera/src/camera.rs:896`）；每台相機的 `ViewTarget` 有兩張主貼圖互換給後處理（`bevy_render/src/view/mod.rs:794`、`post_process_write` `:1043`） | `SubViewport`＋`viewport_get_texture`（`servers/rendering/rendering_server.h:577`） | `RTHandle`〔知〕 | 照 Bevy：相機的目標 id 對到資料側配的 render target；後處理用兩張互換 |
| 材質 | `Material` trait（vertex／fragment shader＋`AsBindGroup`，`bevy_pbr/src/material.rs:148`）；`StandardMaterial` 是 `bevy_pbr` 內的一個實作（`pbr_material.rs:27`） | `ShaderMaterial`／`StandardMaterial3D`、`ORMMaterial3D`（`scene/resources/material.h:913,926`）；`shader_create`、`material_create`（`rendering_server.h:167,183`） | URP Lit（metallic 流程）〔知〕 | 照 Bevy：Engine 給材質的機制＋`StandardMaterial` 當預設；遊戲寫自己的 shader 與參數（第 4.5 節） |
| shader 從哪來 | WGSL／WESL 執行時經 naga 編；`file_watcher` 熱重載（`bevy_asset/src/lib.rs:62`） | 執行時編 Godot shader 語言 | 離線編譯＋變體〔知〕 | **離線編**（P22：共通內容管線找 `sdl_gpu` 的工具）；熱重載換的是編好的檔（第 4.6 節） |
| 光照 | clustered forward；`DirectionalLight`、`PointLight`、`SpotLight`（`bevy_light/src/directional_light.rs:73`、`point_light.rs:49`）、`AmbientLight`／`GlobalAmbientLight`（`ambient_light.rs:12,62`）；`apply_pbr_lighting`（`bevy_pbr/src/render/pbr_functions.wesl:326`） | Forward+（clustered，`renderer_rd/forward_clustered/`） | URP Forward+〔知〕 | forward、每個 view 一份有上限的光源表，**不做 clustering**（RC-RP2；卡片判，第 10 節） |
| 陰影 | CSM：`CascadeShadowConfig`（`bevy_light/src/cascade.rs:26`）、最多 4 層（`bevy_pbr/src/render/light.rs:242`）、`DirectionalLightShadowMap` 預設 2048（`directional_light.rs:193,204`）；點光 cube（`PointLightShadowMap`，`point_light.rs:180`）；`extract_lights`／`prepare_lights`（`light.rs:320,1038`） | `LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS`、`LIGHT_OMNI_SHADOW_CUBE`（`servers/rendering/rendering_server_enums.h:282,288`）；shadow atlas（`rendering_server.h:353`） | 同類〔知〕 | 照 Bevy |
| 環境 | `Skybox`（`bevy_light/src/probe.rs:244`）、`EnvironmentMapLight`（預先濾好的 diffuse＋specular 貼圖，`probe.rs:116`）、`ScreenSpaceAmbientOcclusion`（`bevy_pbr/src/ssao/mod.rs:117`，要 depth＋normal prepass） | `environment_set_ssao`（`rendering_server.h:686`） | 同類〔知〕 | 照 Bevy；IBL 的預先濾波由工具烘 |
| tonemapping／exposure | `Tonemapping`（預設 `TonyMcMapface`，`bevy_render/src/view/mod.rs:291,332`）、`Exposure{ev100}`（`bevy_camera/src/camera.rs:236`）、`Hdr` 標記（`bevy_camera/src/components.rs:91`）、`ColorGrading`（`view/mod.rs:498`） | `ENV_TONE_MAPPER_*`（`rendering_server_enums.h:686-688`，預設 linear〔知〕） | Volume＋Tonemapping〔知〕 | 照 Bevy 的形狀；預設值在 A4 的小宣告定（第 5 節） |
| bloom／霧 | `Bloom`（`bevy_post_process/src/bloom/settings.rs:33`）、`DistanceFog`（`bevy_pbr/src/fog.rs:56`，在材質 shader 裡算） | `environment_set_glow`、`environment_set_fog`（`rendering_server.h:672,702`） | Volume〔知〕 | 照 Bevy |
| 抗鋸齒 | `Msaa`（預設 `Sample4`，`view/mod.rs:256-260`）、`Fxaa`（`bevy_anti_alias/src/fxaa/mod.rs:58`）、`TemporalAntiAliasing`（要 depth＋motion vector prepass，`taa/mod.rs:114-116`） | `VIEWPORT_MSAA_*`、`VIEWPORT_SCREEN_SPACE_AA_FXAA`（`rendering_server_enums.h:543-553`） | 同類〔知〕 | 三個都做；MSAA 的預設值在 D2 定 |
| 粒子 | 核心沒有；生態 bevy_hanabi（GPU）〔知〕 | `CPUParticles3D`、`GPUParticles3D`（含 `trail_enabled`，`scene/3d/cpu_particles_3d.h:40`、`gpu_particles_3d.h:86`）；`particles_create`（`rendering_server.h:449`） | VFX Graph〔知〕 | CPU 模擬在渲染 World、實例化畫；GPU 版是 RC（第 5 節 E1） |
| decal | `ForwardDecal`（一個四邊形網格＋材質，要 `DepthPrepass`，`bevy_pbr/src/decal/forward.rs:57-65`）；`ClusteredDecal`（要 bindless，`bevy_light/src/cluster/mod.rs:235`、`bevy_pbr/src/decal/clustered.rs:1-10`） | `Decal`（clustered，`rendering_server.h:384`） | URP Decal Projector〔知〕 | 照 Bevy 的 `ForwardDecal`（SDL_GPU 沒有 bindless，clustered 是 RC） |
| mipmap／壓縮 | `CompressedImageFormats::BC`（`bevy_image/src/image.rs:2404,2431`）、KTX2／DDS loader（`ktx2.rs`、`dds.rs`）、離線壓縮的 `CompressedImageSaver`（`compressed_image_saver/mod.rs:112`）；執行時產 mip（`bevy_core_pipeline/src/mip_generation/mod.rs:234`） | 匯入時轉 VRAM 壓縮（桌面 S3TC／BPTC，`editor/import/resource_importer_texture.cpp:136`；法線圖另一個選項 `:276`） | 匯入設定〔知〕 | 照 Godot 的「匯入（打包）時轉」：工具把 PNG 轉成帶 mip 的 KTX2（BC7／BC5）（第 7 節） |
| LOD 漸變 | `VISIBILITY_RANGE_DITHER`（`bevy_pbr/src/render/mesh.rs:3126`） | `visibility_range` 的 fade〔知〕 | LOD Group 的 crossfade〔知〕 | 照 Bevy 的 dither |
| GPU 計時 | `DiagnosticsRecorder` 用 wgpu 的 timestamp query（`bevy_render/src/diagnostic/internal.rs:45`、`begin_time_span` `:188`） | `capture_timestamp`、`get_captured_timestamp_gpu_time`（`rendering_device.h:1931,1934`） | Profiler／Frame Debugger〔知〕 | **SDL_GPU 3.4.0 沒有 timestamp query**（`SDL_gpu.h` 沒有這種 API；有 `SDL_PushGPUDebugGroup`、`SDL_InsertGPUDebugLabel`，`:2959,2989`）。做法交使用者（Q1） |

## 4. 設計的骨架

### 4.1 兩個 World 與 Extract（K.3-6）

例子：PvP 的 Client，遊戲 World 有太陽（`DirectionalLight`＋`CascadeShadowConfig`）、幾盞走廊的點光、世界相機帶 `Hdr`、`Tonemapping`、`Exposure`、`Bloom`；撞牆時遊戲在命中點生成一個 `ForwardDecal` 實體、一個火花的 `ParticleEmitter`。每幀：渲染 World 的 `Extract` 把光、相機的後處理設定、材質引用、發射器、decal 抽成渲染側的資料（唯讀、不寫回）→ 渲染 World 自己的 System 排陰影 pass、相機的各 phase、模擬粒子 → `ComposeCameraPasses` 寫進 `RenderCommands` → `sdl_gpu` 在 `Submit` 畫。Match 不帶任何渲染的 Module。

- **來源側**（遊戲 World）：新的元件與 Resource（光、材質引用、相機的後處理設定、發射器、decal）都由 `world_render` 登記（同現在的 `Mesh3d`、`Aabb`，[render 頁](render.zh-Hant.md)第 7.2 節）。它們是作者的資料、不進一致性雜湊（同 `Drawables.hpp` 的現行做法）。
- **渲染側**：只經 Extract 讀（`Kernel::Extract<Kernel::Read<…>>`，`MeshRenderModule.cpp:68` 的形狀）。**粒子的模擬狀態在渲染 World**：它是畫面、不是被判定的狀態，Match 不跑；來源只放發射器（同 bevy_hanabi 的分工〔知〕）。
- **跨幀的渲染側狀態**（陰影貼圖、TAA 的歷史、粒子）：現在的相機與網格在渲染 World 每幀重建（[render 頁](render.zh-Hant.md)第 7.3 節、RC-RD 5）。陰影貼圖與粒子以「光／發射器的來源實體」為鍵的 Resource 保留；TAA 觸發 RC-RD 5（相機要跨幀的歷史），在 D3 照 RC-RD 5 解四個衝突點。來源被替換（R1b）時，這些以舊實體為鍵的資料整份丟掉（同 `RenderImages` 對新 World 的做法）。

### 4.2 Engine 的機制與遊戲的資料：分界

| 東西 | 誰 | 放哪 | 前提 |
|---|---|---|---|
| render target 的 id、格式、大小；pass 讀寫哪些 target | Engine | `render`（資料與中性邏輯，RD-1） | 〔Engine〕後端要在一幀裡排出先後 |
| 每台相機的 phase、全畫面 pass、陰影 view 的排法 | Engine | `render`＋`camera_render`、新的渲染側 Module | 〔Engine〕 |
| 材質的機制：shader id、參數區塊、貼圖槽、pipeline 的鍵 | Engine | `render` | 〔Engine〕作者寫不出 pipeline 的接法 |
| `StandardMaterial`（PBR）、tonemapping 曲線、bloom、FXAA、SSAO 的內建 shader | Engine 給的**預設規則**（AGENTS §1.1、§1.10：預設方便、可換） | HLSL 原始碼在 `render/shaders/`（RD-1、RD-4），由 `sdl_gpu` 編好嵌進去（P22 (a) 的內建那一條路） | 〔作者〕可用自己的材質／全畫面 pass 換掉 |
| GPU 物件、pipeline、shader 工具、格式支援的查詢 | Plugin `sdl_gpu` | `plugins/sdl_gpu/src/adapters/sdl/` | 外部組件只在 adapter（AGENTS §1.4） |
| 遊戲自己的 shader（HLSL）與它的參數排法 | 遊戲 | `games/object_fps_pvp/shaders/`（例），經共通內容管線編 | 〔作者〕 |
| 材質參數的值、哪個網格用哪個材質 | 遊戲 | 資料檔（JSON asset）＋遊戲的 System | 〔作者〕 |
| 哪個模式開陰影、bloom、粒子品質 | 遊戲 | 模式配置（`v8-arch-gyo2-mode-config`）＋設定 | 〔作者〕 |
| PNG → 帶 mip 的壓縮貼圖、IBL 預先濾波、LOD 代理網格 | 工具 | `tools/`，只經資料形式交接（AGENTS §1.7） | 〔作者〕；Game 沒有工具也能跑（讀未壓縮的 PNG） |

Product 的詞不進 Engine：元件名照 Bevy（`DirectionalLight`、`ForwardDecal`、`ParticleEmitter`），不出現「彈孔」「子彈」。

### 4.3 多 pass／render graph：照 Bevy 0.20 的「render graph as systems」

**卡片判**（Q2 給使用者確認讀法）：使用者清單寫的「Bevy 的 render graph」，Bevy 本身已經在 2026-01 拿掉（第 3 節第 1 列）。理由寫在那個 commit：Schedule 已經涵蓋 graph 在做的事（排先後、一起執行），graph 的 slot 資源管理從沒被用過；要資源管理也該用 ECS 做。GYO 的 Kernel 本來就是 schedule＋stage，照現在的 Bevy 做最少膠水。

- **CPU 這一側**：`CameraPasses` 每台相機的一格，從「一個 pass 列表」變成**照 phase 分的列表**（`Prepass`、`Opaque`、`Transparent`、`PostProcess`、`Overlay`；Bevy 的 `Core3dSystems`）。各 Module 的 System 把自己的 pass 放進對的 phase；同一 phase 內的先後由 System 的排序（set、before／after）決定。陰影這種不屬於相機的 view 在所有相機之前（Bevy 的 `RootNonCameraView`）。
- **GPU 這一側**：仍是 `RenderCommands::passes` 的順序。新的 pass 種類：**全畫面 pass**（shader＋輸入的貼圖或 target＋參數 bytes＋輸出 target；後處理與 tonemapping 用）、**只寫深度的 pass**（陰影、prepass）。每個 pass 宣告寫哪個 target、讀哪些 target。
- **不做的**：自動重排、自動剔除沒人讀的 pass、資源 aliasing（Godot 的 `RenderingDeviceGraph`、URP 的 RenderGraph 有）。SDL_GPU 自己處理同一資源在 pass 之間的同步（cycling）；寫的人照順序放就對。「讀一個這一幀還沒被寫的 target」是契約（寫明、後端斷言），不加擋誤用的守衛（`no-guards-against-misuse`）。「讀的 target 必須這一幀寫過或明示沿用，兩者皆非就斷言」（使用者 2026-11-27，HANDOFF `v8-arch-gyo2-render-a2-target-reuse`；機制在第 14.11 節）。量到 target 的記憶體成為問題時再做 aliasing（RC-RP1）。
- **和 Bevy 的差別與膠水**：Bevy 的 pass 是直接錄 GPU 命令的 System；GYO 的 pass 是資料（RD-1，`sdl_gpu` 讀了再錄），所以 phase 是**資料上的格子**，不是每台相機一個 schedule。衝突點：Bevy 的作者加 pass＝加一個 System；GYO 的作者加 pass＝加一個 System 往格子放資料（同樣是一個 System）。膠水：`CameraPasses` 多一層 phase。不需要 Kernel 的新功能（不用「每台相機跑一次 schedule」）。

### 4.4 顏色的路徑（RC-RD 3 在這條線觸發）

現在 2D 與 3D 都照 bytes 混合、目標是 UNORM（[render 頁](render.zh-Hant.md)第 2 節「顏色」、RC-RD 3）。打光必須在線性空間，所以：

- 3D 相機帶 `Hdr`（Bevy 同名、opt-in）時畫進線性的 RGBA16F 中間 target，相機的最後一個 phase 用 tonemapping 的全畫面 pass 把它轉成 sRGB 編碼的 bytes 寫到輸出（shader 裡做編碼）。**不帶 `Hdr` 的 3D 相機**在材質 shader 裡直接 tonemap＋編碼（Bevy 的 `TONEMAP_IN_SHADER`，`bevy_pbr/src/render/mesh.rs:491,3108`）。
- 2D 與 UI 照舊在輸出上照 bytes 混合——輸出仍是 UNORM、不改 swapchain（`GPUDevice.cpp:976` 取 swapchain 的格式、SDR composition）。所以 2D pass 的 ABI 不變（RD-4），RC-RD 3 的「重定目標格式與 2D 的混合空間」只動 3D 那一半。
- **貼圖要帶色彩空間**：彩色圖（`_D`、`_E`）取樣時要解碼成線性（`R8G8B8A8_UNORM_SRGB`，`SDL_gpu.h:824`），`_N`、`_ORM` 不解碼。`RenderTextures::Create` 加色彩空間（A1）。2D 照舊用 UNORM 取樣（bytes），同一張圖給 2D 與 3D 用時由後端各開一個 view〔未確認：SDL_GPU 能不能對同一張貼圖開不同格式的 view，A1 查；不能就建兩份〕。
- **偏離 Bevy**：Bevy 的輸出是 sRGB 格式、UI 在線性空間混合；GYO 保留 2D 的 bytes 混合（同 Dear ImGui、SDL_Renderer），衝突點只在「同一張圖 3D 與 2D 顏色看起來一樣」——兩邊最後都是 sRGB bytes，所以一樣。膠水：tonemapping pass 多一步編碼。

### 4.5 材質系統

- **機制**（`render`）：`ShaderId`（資料側配，同 `TextureId`，RD-3 的做法）；材質＝（shader、參數 bytes、貼圖槽的 `TextureId` 列表、混合／深度／cull）；`Draw3D` 帶材質，pipeline 的鍵加 shader；instancing 的鍵（IN-1）加材質。現在的 unlit 改寫成第一個內建材質（行為不變、既有 `render.pipeline3d`／`sdl_gpu.pass3d` 的測試原樣通過）。
- **來源側**：`MeshMaterial3d`（Bevy 同名的分開元件，`Mesh3d` 不變）指一個材質 asset 或作者持有的值（`ModelRef`／`ImageRef` 的先例）。模型檔裡的 `Material`（`ModelData.hpp:66`）是資料，作者讀了轉成材質（Bevy 讀 glTF 時直接產 `StandardMaterial`，`bevy_pbr/src/gltf.rs:13`；GYO 先由作者轉，要自動轉時是 model 那一側的事）。
- **參數的排法**：內建材質的 ABI 寫在 `ShaderAbi.hpp`（RD-4）；遊戲材質的 ABI 寫在和 shader 放一起的描述檔，shader 工具從編好的 SPIR-V 讀出資源數與 uniform 大小比對（同 `sdl_gpu.shaders` 的做法），對不上是建置錯誤。

### 4.6 遊戲 shader（P22）與熱重載

- **編譯**：產品在 CMake 宣告自己的 HLSL（`gyo_game_add_shaders` 之類，名字在 B2 定）；共通內容管線從已選 Plugin 的登記資料找到 `sdl_gpu` 的 shader 工具（P22 (a) 的原話）；產出各平台的 blob＋反射資料，當 asset 放進產品的內容目錄。沒選 `sdl_gpu` 的產品（Match）不編、不報錯（SDL-2 的精神）。
- **執行時**：`ShaderData` 經 asset／`world_asset` 載入，渲染 World 經來源的 `AssetView` 讀（同圖、模型）。
- **熱重載**（清單點名，觸發 asset 的 RC-AS4）：asset 加 `Modified`＋檔案監看（Bevy 的 `file_watcher`，`bevy_asset/src/lib.rs:62`）；換的是**編好的** blob 與材質檔。重新編譯由建置命令做（例：`cmake --build … --target <產品>_shaders`），遊戲行程不呼叫編譯器——shader 工具是主機的建置工具（[SDL 頁](sdl.zh-Hant.md)第 7 節），塞進遊戲行程會讓 Product 依賴 DXC。開發用、發版關掉（Bevy 也是 feature）。asset 那一側的改動在 B3 照 asset 頁的規則寫小宣告。

### 4.7 SDL_GPU 的限制（查 `SDL_gpu.h` 3.4.0）

| 要的 | SDL_GPU | 影響 |
|---|---|---|
| render target、MSAA resolve、RGBA16F、sRGB 格式、cube／2D array、比較取樣、compute、mip 產生 | 有（`SDL_GPU_TEXTUREUSAGE_COLOR_TARGET` `:907`、`SDL_GPU_STOREOP_RESOLVE` `:657`、`R16G16B16A16_FLOAT` `:797`、`TEXTURETYPE_CUBE`／`2D_ARRAY` `:924-926`、`enable_compare` `:1618`、`SDL_CreateGPUComputePipeline` `:2604`、`SDL_GenerateMipmapsForGPUTexture`） | 清單都做得出來 |
| BC 壓縮格式 | 有（`BC1`～`BC7`，`:777-782`、`BC7_RGBA_UNORM_SRGB` `:830`），要用 `SDL_GPUTextureSupportsFormat` 查 | Apple Silicon 的 BC 支援〔知〕、Lavapipe 的 BC 支援〔未確認〕：F1 開工時先查 CI 的 `vulkan-info.log` |
| GPU timestamp query | **沒有** | 每個 pass 的 GPU 時間拿不到（Q1） |
| bindless | 沒有 | clustered decal（Bevy）做不了 → `ForwardDecal`；材質一次綁一組 |
| 除錯標記 | 有（`SDL_PushGPUDebugGroup`、`SDL_InsertGPUDebugLabel`，`:2959,2989`；D3D12 要 WinPixEventRuntime） | RenderDoc／Xcode／PIX 的擷取裡看得到每個 pass 的名字 |

## 5. 分批

**順序與主會話的建議比**：主會話的建議（未定）是「地基 → 光照、tonemapping、遊戲 shader → 陰影、粒子、後處理、decal」。本宣告大致照它，改三處（卡片判，理由附）：

1. **tonemapping 移進地基（A4）**：它是第一個全畫面 pass，也是線性 HDR 路徑的出口；光照（B4）一做出來就要它，否則 HDR 的值沒地方轉。
2. **材質機制（B1）在光照（B4）之前**：PBR 是「第一個內建的光照材質」。先做光照再補材質系統，就是先把 PBR 寫死在 pipeline 裡、之後再拆（`no-shit-mountain`）。
3. **貼圖壓縮（F1）提早**：只依賴 A1 的貼圖格式；美術規格的壓縮與 mip 那一項等它，可以和 B 段並行。

```text
v8-arch-gyo2-render-pipeline
├── A 地基
│   ├── A1 render-target          畫到貼圖、貼圖格式與色彩空間、clip-from-world 收一處、RenderCommands 註解
│   ├── A2 render-phases          相機的 phase、全畫面 pass、只寫深度的 pass、讀寫宣告
│   ├── A3 render-gpu-debug       pass 名字的除錯標記、CPU 側的每 pass 時間、整幀 GPU 時間（Q1）
│   └── A4 render-hdr-tonemap     Hdr、tonemapping、gamma（`Exposure` 審查後移到 B4，第 16.8 節）
├── B 材質與光照
│   ├── B1 render-material        材質機制；unlit 改成第一個內建材質
│   ├── B2 render-game-shader     P22：共通內容管線、遊戲 shader、ShaderData asset
│   ├── B3 render-hot-reload      asset 的 Modified＋監看；shader blob 與材質檔
│   └── B4 render-lights-pbr      方向／點／聚光、環境光、StandardMaterial、法線圖、tangent、Exposure（A4 審查後移來）
├── C 陰影與環境（小宣告在分頁 render-c-shadow-environment-declaration.zh-Hant.md）
│   ├── C1 render-shadow-csm      方向光的 cascaded shadow map
│   ├── C2 render-shadow-point-spot 點光 cube、聚光
│   ├── C3 render-sky-ibl         skybox、IBL（工具烘預先濾波）
│   └── C4 render-ssao            depth＋normal prepass、SSAO
├── D 後處理
│   ├── D1 render-bloom-fog-grading bloom、DistanceFog、ColorGrading
│   ├── D2 render-msaa-fxaa       MSAA（含 resolve）、FXAA
│   └── D3 render-taa             motion vector prepass、jitter、歷史（RC-RD 5）
├── E 效果
│   ├── E0 render-material-shader 材質的 vertex 階段、variant 表（容得下 C4、F2 的軸）
│   ├── E1 render-particles       發射器（來源）＋CPU 模擬（渲染 World）＋實例化、加色混合
│   ├── E2 render-trails          拖尾（面向相機的帶）
│   └── E3 render-decals          ForwardDecal
├── F 效能
│   ├── F1 render-texture-compress mip、KTX2（BC7／BC5）、轉檔工具（小宣告：分頁 render-pipeline-f-declaration 第 1 節）
│   └── F2 render-lod-fade        VisibilityRange 的 dither 漸變（代理網格仍是大地圖 S7；小宣告：同頁第 2 節）
└── G 景深＋動態模糊（#416 Q7 A 加進清單；小宣告：分頁 render-pipeline-g-declaration）
    ├── G1 render-g1              DepthOfField（Gaussian／Bokeh）
    ├── G2 render-g2              MotionVectorPrepass、motion 的歷史一般化、MotionBlur
    └── G3 render-g3              timeline_render：過場的軌道寫景深
```

### 5.1 批次表

上段的根據照 [navigator](../../../../agents/navigator.md)〈上段與下段〉：公開介面、資料形式。審查者是每批的設計審查（批次表〈每批的設計審查〉），純淨 Code Review（Fable／high）由主會話照規則排。估時是粗估（未量），只用來排序。

| 批 | 段別（根據） | 實作者／審查者／驗證者（模型／檔位） | 前置 | 驗收（CI 上外部檢查） | 估 |
|---|---|---|---|---|---|
| A1 render-target | 上段（公開介面：`RenderCommands`、`CameraTarget` 的對應、`RenderTextures` 的格式；camera 推導值的條文） | Opus／high、Opus／high、Opus | — | cpu：target id 由資料側配、不重用（同 RD-3）；clip-from-world 三處取同一個值。gpu（Lavapipe）：畫進 8×8 target、再在 2D pass 取樣到主目標，逐像素比；sRGB 貼圖取樣出線性值；目標跟視窗大小變 | 12～18 h |
| A2 render-phases | 上段（公開介面、pass 的資料形式） | Opus／high、Opus／high、Opus | A1 | cpu：同一台相機各 phase 的先後、陰影 view 在相機之前、`ComposeCameraPasses` 的順序（`render.extract` 現有案原樣通過）。gpu：兩個全畫面 pass 串接（反色→平移）的像素；只寫深度的 pass 之後取樣深度 | 14～20 h |
| A3 render-gpu-debug | 下段（除錯資訊；不改資料形式） | Opus／high、Opus／high、Opus | A2 | cpu：每個 pass 的名字與 CPU 時間出現在 `SDLGPUStatus`（或 trace），名字與 `RenderCommands` 的 pass 一一對應。gpu：整幀 GPU 時間 > 0。除錯標記本身在 CI 看不到（要 RenderDoc），只驗呼叫次數 | 6～10 h |
| A4 render-hdr-tonemap | 上段（公開介面：相機的元件；顏色路徑） | Opus／high、Opus／high、Opus | A2 | cpu：每條 tonemapping 曲線的純函式對照 Bevy 的式子（`bevy_core_pipeline/src/tonemapping.wesl`）。gpu：RGBA16F 寫 4.0 → 輸出 byte 和 CPU 參考值差 ≤ 1；不帶 `Hdr` 的相機像素和現在一樣（`sdl_gpu.pass3d` 原樣通過） | 12～16 h |
| B1 render-material | 上段（公開介面、pipeline 的鍵、IN-1） | Opus／high、Opus／high、Opus | A1 | cpu：材質進 pipeline 的鍵與 instancing 的鍵；unlit 改成材質後 `render.pipeline3d` 全部原樣通過。gpu：兩個參數不同的材質畫出預期像素 | 16～24 h |
| B2 render-game-shader | 上段（資料形式：shader 的描述與 ABI；建置的登記） | Opus／high、Opus／high、Opus | B1 | shader（Linux 主機建置）：測試用的遊戲 shader 編得過、描述與反射對不上時建置失敗。cpu：`ShaderData` 經 asset 載入。gpu：遊戲 shader 畫出預期像素。SDL-2 的拿掉 Plugin 檢查照樣通過 | 16～24 h |
| B3 render-hot-reload | 上段（asset 的公開介面：`Modified`） | Opus／high、Opus／high、Opus | B2 | cpu：改暫存目錄裡的 blob／材質檔 → 下一個 `Modified`、同一個 Handle 拿到新值；發版設定沒有監看；計時用 CTest 的逾時（`portable-verification`） | 10～16 h |
| B4 render-lights-pbr | 上段（公開介面：光的元件、`StandardMaterial`、相機的 `Exposure`（A4 審查後移來，第 16.8 節）；資料形式：`Vertex3D` 加 tangent） | Opus／high、Opus／high、Opus | B1、A4 | cpu：光源的抽取與上限、`StandardMaterial` 的參數打包、tangent 對照 MikkTSpace 的參考值、法線用 inverse-transpose。gpu：方向／點／聚光／環境光各一個 16×16 的受光面，像素和 CPU 參考 BRDF 差在容許內；法線圖翻轉受光的一側 | 24～36 h |
| C1 render-shadow-csm | 上段（公開介面） | Opus／high、Opus／high、Opus | B4、A2 | cpu：cascade 的切法對照 Bevy（`cascade.rs:26` 起）。gpu：箱子擋太陽、地面的影子像素比亮處暗、cascade 交界處連續 | 18～26 h |
| C2 render-shadow-point-spot | 上段（公開介面） | Opus／high、Opus／high、Opus | C1 | gpu：點光六個方向各擋一個箱子都有影子；聚光一張 | 12～18 h |
| C3 render-sky-ibl | 上段（公開介面；cubemap 的資料形式；工具的輸出格式） | Opus／high、Opus／high、Opus | B4、A1 | cpu：cubemap 的面順序；工具輸出的 mip 數。gpu：skybox 六個方向的像素；均勻白色環境下漫反射＝albedo（解析解） | 16～24 h |
| C4 render-ssao | 上段（公開介面；prepass 的 phase） | Opus／high、Opus／high、Opus | A2、B4 | gpu：牆角的 AO 比空地暗；prepass 的深度等於主 pass 的深度 | 16～24 h |
| D1 render-bloom-fog-grading | 上段（公開介面） | Opus／high、Opus／high、Opus | A4 | cpu：bloom 的 mip 鏈大小、霧與 grading 的純函式。gpu：一個很亮的像素擴散到鄰近；遠處的像素混向霧色 | 14～20 h |
| D2 render-msaa-fxaa | 上段（公開介面；target 的 sample 數） | Opus／high、Opus／high、Opus | A4 | gpu：斜邊的像素在 MSAA 下是中間值、resolve 後的 target 可取樣；FXAA 讓斜邊變平滑（像素對照） | 12～18 h |
| D3 render-taa | 上段（RC-RD 5：相機在渲染 World 的跨幀狀態；Extract 的對應） | Opus／high、Opus／high、Opus（四個衝突點的設計可提 xhigh，要同意） | C4、D2 | cpu：jitter 序列固定；鏡頭切換時歷史重設；來源替換時歷史丟掉。gpu：靜止場景數幀後收斂到 MSAA 參考 | 20～30 h |
| E0 render-material-shader（小宣告：[效果頁](render-effects-declaration.zh-Hant.md)第 E.3 節；2026-12-03 主會話新增） | 上段（公開介面：`Material3d` 的 vertex 階段；資料形式：`ShaderData` version 3；ABI） | Opus／high、Opus／high、Opus | B1、B2、B4、C1 | cpu：variant 的查法與退回、`ShaderData` version 3 的讀、vertex 階段的接受規則。gpu：材質的 vertex shader 改變像素的位置；沒有 vertex 階段的畫面不變 | 11～15 h |
| E1 render-particles（小宣告：[效果頁](render-effects-declaration.zh-Hant.md)第 E.4 節） | 上段（公開介面：發射器；`BlendMode::Add`） | Opus／high、Opus／high、Opus | E0、B1、A4 | cpu：發射數、壽命、渲染 World 外沒有模擬狀態（Match 不帶）。gpu：加色混合的像素是和；實例化成一個 draw | 18～26 h |
| E2 render-trails（小宣告：[效果頁](render-effects-declaration.zh-Hant.md)第 E.5 節） | 下段（用 E1 與 `Pass3D` 自己的頂點；只加一個元件）＊加新的 pass 種類時改上段 | Opus／high、Opus／high、Opus | E1 | cpu：點列 → 面向相機的帶（寬度、朝向）。gpu：線段沿途的像素 | 8～12 h |
| E3 render-decals（小宣告：[效果頁](render-effects-declaration.zh-Hant.md)第 E.6 節） | 上段（公開介面） | Opus／high、Opus／high、Opus | B4、C4 | gpu：牆上的 decal 只改盒子內、表面上的像素；邊緣照深度淡出 | 12～18 h |
| F1 render-texture-compress（小宣告：[F 段分頁](render-pipeline-f-declaration.zh-Hant.md)第 1 節） | 上段（資料形式：壓縮貼圖的契約；工具的輸出） | Opus／high、Opus／high、Opus | A1 | 工具：PNG → KTX2 的 mip 數、格式、尺寸不是 4 的倍數時失敗。cpu：loader 讀出 mip 與格式。gpu：取樣值和參考解碼的差在容許內；縮小時取到對的 mip；不支援的格式走明確的退路（Lavapipe 不支援 BC 時，這條要另寫怎麼在 CI 驗） | 16～24 h |
| F2 render-lod-fade（小宣告：[F 段分頁](render-pipeline-f-declaration.zh-Hant.md)第 2 節） | 上段（`VisibilityRange` 的語意：margin 裡從「兩個都畫」變成漸變；Q-F2-1 B：等級在 vertex shader 算、VS-1 改寫） | Opus／high、Opus／high、Opus | B1、E0、C4 | gpu：等級的式子與相鄰兩級的 dither 互補（逐像素精確，分頁第 2.4 節） | 8～12 h（分頁估 14～22 h） |

| G1 render-g1（小宣告：[G 段分頁](render-pipeline-g-declaration.zh-Hant.md)第 1 節；#416 Q7 A 加進清單） | 上段（公開介面：`DepthOfField`；後處理鏈的位置） | Opus／high、Opus／high、Opus | D 段 | cpu：CoC 係數對照 Bevy、pass 的順序（bloom 之後、tonemapping 之前）。gpu：焦平面上的像素不變、模糊的像素和 CPU 參考差 ≤ 2 | 18～26 h |
| G2 render-g2（同頁第 2 節） | 上段（公開介面：`MotionBlur`、`MotionVectorPrepass`；D3 的歷史放寬） | Opus／high、Opus／high、Opus | G1 | cpu：只開 motion blur 的相機也有 motion vector 與前一幀；重設那一幀不跑。gpu：靜止場景不變、平移的方塊和 CPU 參考差 ≤ 2 | 22～32 h |
| G3 render-g3（同頁第 3 節） | 上段（新的膠水 Module 與種類名） | Opus／high、Opus／high、Opus | G1 | cpu：`depthOfField.focalDistance`／`apertureFStops` 的曲線寫進 `DepthOfField` | 4～6 h |

合計粗估 290～430 h（未量；G 段 44～64 h 不在內，2026-12-02 #416 Q7 A 加進清單）。

- **並行**：A3 與 A4 可並行；B2、B3 與 B4 在 B1 之後可並行（碰同檔時協調）；F1 在 A1 之後任何時候；C 與 D、E 在各自的前置之後可並行。照 `split-large-task-integrator-first`：改基盤介面（`RenderCommands`、`CameraPasses`）的 A1、A2、B1 不和別批並寫。
- **PR**：照 `fewer-prs`，建議一段一條線（A、B、C、D、E、F 各一個 PR，段內各批各自 commit）；由主會話定。
- **每批的小宣告**：開工前寫判定、測試、突變（D184：每批只跑相關突變）；合併前照批次表〈每批的設計審查〉審查。
  - D 段（D1～D3）的小宣告在分頁 [render-pipeline-d-declaration.zh-Hant.md](render-pipeline-d-declaration.zh-Hant.md)（2026-12-02；C、E、F 段同時寫宣告，分頁不占本文件的節號）。
- **開工時交使用者的待問**：
  - **B4**：`StandardMaterial` 要不要也帶 unlit 旗標（Bevy 的 `unlit`、Godot 的 `SHADING_MODE_UNSHADED`、glTF 的 `KHR_materials_unlit`），還是照 B1 維持獨立的內建 unlit 材質（使用者 2026-11-30 定 B1 先獨立、B4 再問，HANDOFF `v8-arch-gyo2-render-b1-self-judged`，第 17.10 節）。同批另有 RC-A4-7（加打光後 tonemapping 的預設曲線，第 16.9 節）。
- **Object_PvP 的接法**（路線 (A)）：每批做完，由 PvP 卡在 Object_PvP 的模式配置接上（例：「核心 PvP」模式先不開光照，畫面照舊）；這條線不改 PvP 的遊戲程式，除了驗收要的最小場景。

## 6. 驗收方法（CI）

- **cpu**（三平台 L1）：資料與純函式——排序、id、鍵、曲線、切法、打包。和現在的 `render.data`、`render.pipeline3d`、`render.extract` 同一種。
- **gpu**（Linux L1 的 Lavapipe，`ctest -L gpu`，`.github/workflows/cross-platform.yml:183`）：`sdl_gpu` 的 `Capture` 讀回小 target（8×8～16×16）逐像素比；浮點路徑（HDR、光照）比 CPU 參考值、容許差寫在各批的小宣告。Windows、macOS 的 GPU 像素不在 CI（現狀；`ci-is-primary-standard`），各批的實機看法只在 CI 做不到時加。
- **shader**（Linux 主機建置）：遊戲 shader 與內建 shader 的編譯與 ABI 對照（`sdl_gpu.shader_tool.*` 的延伸）。
- **幀時間**：每批照 `sdl_gpu.budget` 的做法加「只印、不判」的量測。Object_PvP 的整體幀時間（S5 當回歸基準）是本機重 GPU 量測，**每次都先問**（`warn-before-heavy-local-runs`）。

## 7. 美術規格的四項（建議與由哪一批定）

| 項目 | 建議 | 由哪一批定 | 根據 |
|---|---|---|---|
| 法線貼圖 `_N` | **要**。切線空間、**OpenGL 慣例（Y+，綠色朝上）**、8-bit PNG、linear；tangent 用 MikkTSpace（模型沒帶時由 loader 產生）。打包時壓成 BC5（兩個通道、Z 在 shader 重建） | B4（要不要、慣例、tangent），F1（壓縮格式） | glTF 與 Bevy 預設 Y+、DirectX 的圖要翻（`flip_normal_map_y`，`bevy_pbr/src/pbr_material.rs:427-431`）；Bevy 產 tangent 用 MikkTSpace（`bevy_mesh/src/mesh.rs:2195`、`mikktspace.rs:79`）；Godot 匯入時法線圖另走壓縮選項（`resource_importer_texture.cpp:276`） |
| `_RMA` 合併貼圖 | **要**，但**通道照 glTF 的 ORM：R＝AO、G＝roughness、B＝metallic**，後綴改 `_ORM`（Q4，使用者已定，第 12 節） | B4 | Bevy：`occlusion_texture` 讀 R、`metallic_roughness_texture` 讀 G（roughness）與 B（metallic），文件說常見做法就是三個合一張（`pbr_material.rs:174,446-456`）；Godot `ORMMaterial3D`：`ROUGHNESS = orm_tex.g`、`METALLIC = orm_tex.b`、`AO = orm_tex.r`（`scene/resources/material.cpp:1724-1725,1942`）。「RMA」照字面是 R＝roughness，和兩家都相反，美術照名字排就會錯 |
| UV1（lightmap） | **現在不要求**。清單裡沒有烘焙光照；環境光由 `AmbientLight`＋IBL（C3）＋SSAO（C4）給。規格寫「不需要；有也不會壞（loader 忽略）」 | 不在這條線；RC-RP4（烘焙光照成為點名的 Feature 時，靜態場景物件要 UV1） | Bevy 的 `Lightmap` 用 `ATTRIBUTE_UV_1`（`bevy_pbr/src/lightmap/mod.rs:88`、`bevy_mesh/src/mesh.rs:394`）；Godot `LightmapGI` 用 UV2（`scene/3d/lightmap_gi.h:150`、`ARRAY_TEX_UV2` `rendering_server_enums.h:132`）。體素地圖的 AO 可由烘焙工具寫進頂點，不需要 UV1 |
| 貼圖壓縮格式 | **PNG 交件**；打包時由工具轉成 **KTX2＋預先算好的 mip**：`_D`、`_E` → BC7（sRGB）、`_ORM` → BC7（linear）、`_N` → BC5；遊戲執行時不轉。沒經工具的 PNG 照樣能讀（開發用，執行時產 mip）。尺寸照現在的「2 的冪次」（BC 的 4×4 區塊與 mip 都要） | F1 | 三個桌面平台都走 BC（`SDL_gpu.h:777-782,830`；Apple Silicon 支援 BC〔知〕，F1 用 `SDL_GPUTextureSupportsFormat` 確認）；Bevy 的 `CompressedImageFormats::BC`、KTX2／DDS loader（`bevy_image/src/image.rs:2431`、`ktx2.rs`）；Godot 在匯入時轉 S3TC／BPTC（`resource_importer_texture.cpp:136`） |

## 8. 不做／留給別條線

- LOD 代理網格（大地圖 S7，延後；歸大地圖線）、遮擋剔除、GPU 剔除＋indirect（RC-IN2）。
- 烘焙光照（lightmap）、GI、反射探針的即時更新、volumetric、SSR、OIT、meshlet（Bevy 有，清單沒點名）。DOF、motion blur 原本也在這一列；2026-12-02 #416 過場宣告 Q7 A（HANDOFF `v8-arch-gyo2-cutscene-q1-q6-q7`）推翻，加進清單成為 G 段（[G 段分頁](render-pipeline-g-declaration.zh-Hant.md)）。
- HDR 顯示器輸出（swapchain 的 HDR composition）。
- 2D 的光照、2D 的後處理（現在的 2D pass 不動；2D 相機要後處理時另議）。
- `voxel_map` 的頂點壓縮（要遊戲 shader，B2 之後由大地圖線或 PvP 判要不要做）。
- Object_PvP 的畫面調整本身（PvP 卡照模式配置接）。

## 9. Design Invariants（候選；各批小宣告時定稿）

- **RP-1 機制在 Engine、規則可換**：內建的 PBR、tonemapping、後處理都經公開的材質／全畫面 pass 機制接上；作者用同一個機制換掉它們，不需要改 Engine。
- **RP-2 渲染側只讀來源**（K.3-6）：光、材質引用、後處理設定、發射器、decal 只經 Extract 讀；渲染 World 的狀態（陰影貼圖、粒子、TAA 歷史）不寫回、不進雜湊。
- **RP-3 GPU 的先後＝`RenderCommands` 的順序**：沒有第二個排序者；pass 讀的 target 在同一幀裡已被前面的 pass 寫過（契約，後端斷言）。「讀的 target 必須這一幀寫過或明示沿用，兩者皆非就斷言」（使用者 2026-11-27；第 14.11 節）。
- **RP-4 2D 的顏色路徑不變**：2D pass 照 bytes 混合、ABI 不變（RD-4）；線性空間只在 3D 相機的中間 target。
- RD-1（`render` 不含 GPU 物件、不依賴 Plugin）照舊；新的 shader 原始碼放 `render/shaders/`，遊戲的放產品自己的目錄。

## 10. Replacement Criteria（候選）

- **RC-RP1** target 的記憶體（中間 target、陰影、歷史）在 Object_PvP 的設定下超過預算 → 資源 aliasing（Godot／URP 的 graph 那一層）。
- **RC-RP2** 一個 view 的光源數超過上限、或光源表的成本成為主要部分 → clustered forward（Bevy、Godot 的做法）。
- **RC-RP3** 粒子的 CPU 模擬或上傳成為幀時間的主要部分 → GPU compute 模擬（SDL_GPU 有 compute）。
- **RC-RP4** 烘焙光照成為點名的 Feature → lightmap、UV1 列入美術規格。
- **RC-RP5** SDL_GPU 加了 timestamp query → A3 改成每個 pass 的 GPU 時間（Q1 已選 (a)）。
- **RC-RP6** SDL_GPU 有 bindless 或要大量 decal → clustered decal。
- 既有的 RC-RD 3（本線 A4 觸發，第 4.4 節）、RC-RD 5（D3 觸發）、RC-IN1（B1：自訂 shader 要每實體 uniform 時的 `NoAutomaticBatching`）在各批照原文解。

## 11. 交使用者的事

只列和別家不同、或會推翻你之前決定的地方；其他照「卡片判」做，可推翻。

1. **Q1 GPU 計時（每個 pass 花多少時間）**：SDL_GPU 3.4.0 沒有 timestamp query（Bevy、Godot 都靠它，第 3 節最後一列）。
   - (a) **建議**：每個 pass 加除錯標記（RenderDoc／Xcode／PIX 擷取時看得到每個 pass 的 GPU 時間）＋Engine 自己報每個 pass 的 CPU 時間與整幀的 GPU 時間（fence）；每個 pass 的 GPU 時間等 SDL 加 query（RC-RP5）。清單這一項照做，只是「每個 pass 的 GPU 時間」在遊戲內要靠外部工具。
   - (b) 在 `sdl_gpu` 的 adapter 裡直接呼叫 Vulkan／D3D12／Metal 的 timestamp：遊戲內就有數字，但 adapter 要寫三份原生程式〔未確認 SDL 3.4 能不能拿到原生的命令緩衝〕。
   - (c) 每個 pass 各自送出、各等一個 fence：拿得到數字，但會把 GPU 排成串行，量到的不是真的時間。
2. **Q2 「Bevy 的 render graph」的讀法**：Bevy 已在 2026-01 把 render graph 換成 schedule（第 4.3 節）。建議照現在的 Bevy：沒有 graph 物件，pass 的產生由 schedule 排、GPU 照 `RenderCommands` 的順序。和 Godot／URP 不同的是不自動重排、不自動剔除 pass、不做資源 aliasing（RC-RP1）。
3. **Q3 材質模型**：清單寫「Lambert／Blinn-Phong 或 PBR」。建議 **PBR（`StandardMaterial`）當預設**（Bevy 的預設；美術規格已經有 `_RMA`，就是 PBR 的貼圖）；Blinn-Phong 不內建，要的話作者用 B2 寫遊戲 shader。
4. **Q4 `_RMA` 的通道**：建議照 glTF／Bevy／Godot 的 ORM（R＝AO、G＝roughness、B＝metallic），後綴改 `_ORM`（第 7 節）。這是改你草稿裡的命名。

**卡片判、可推翻的（和 Bevy 不同的地方，供知悉）**：光照不做 clustering（RC-RP2）；2D 照 bytes 混合、輸出不換 sRGB 格式（第 4.4 節）；shader 離線編、熱重載換編好的檔（第 4.6 節）；decal 只做 forward（RC-RP6）；粒子在渲染 World 用 CPU 模擬（RC-RP3）。順序和主會話建議的三處差別在第 5 節開頭。

## 12. 使用者的決定（2026-11-27）

**原話**：「全部照推薦，空殼刪掉」。使用者先說「全部展示出來我過一遍」，主會話把第 11 節各題的選項與推薦逐題列出後，使用者這樣回覆。**出處**：HANDOFF `v8-arch-gyo2-render-pipeline-q1-q4`（gyo2 `3825f51b`），經主會話轉交。

| 題 | 決定 | 比過的選項 | 影響 |
|---|---|---|---|
| Q1 GPU 計時 | **(a)**：每個 pass 加除錯標記（外部擷取工具看每個 pass 的 GPU 時間）＋Engine 報每個 pass 的 CPU 時間與整幀的 GPU 時間（fence）；每個 pass 的 GPU 時間等 SDL 加 query（RC-RP5） | (b) adapter 寫三份原生 timestamp；(c) 每個 pass 各等一個 fence（串行化） | A3 維持下段、照第 5.1 節的驗收 |
| Q2 render graph | **照現在的 Bevy**（render graph 已換成 schedule）：沒有 graph 物件、不自動重排或剔除 pass、不做資源 aliasing（RC-RP1） | Godot／URP 式的自動重排與 aliasing | 第 4.3 節照原文；RP-3 定為 DI 候選 |
| Q3 材質模型 | **PBR（`StandardMaterial`）當預設**；Blinn-Phong 不內建，作者用 B2 寫遊戲 shader | Lambert／Blinn-Phong 內建 | B1、B4 照原文 |
| Q4 合併貼圖的通道 | **ORM（R＝AO、G＝roughness、B＝metallic），後綴 `_ORM`** | 維持 `_RMA` 的通道順序 | B4 照原文；使用者的美術規格草稿那一列已由主會話改成 `_ORM` |

**卡片判、使用者沒有推翻的**：光照不做 clustering（RC-RP2）；2D 照 bytes 混合（第 4.4 節）；shader 離線編、熱重載換編好的檔（第 4.6 節）；decal 只做 forward（RC-RP6）；粒子在渲染 World 用 CPU 模擬（RC-RP3）。這些照原文做，觸發各自的 RC 時再議。

## 13. A1 小宣告：render target（`v8-arch-gyo2-render-a1`）

2026-11-27。使用者說「A 段開始」（HANDOFF `v8-arch-gyo2-render-a-start`，gyo2 `172b7546`），主會話交 A1。Opus／high（上段：`RenderCommands`、`CameraTarget` 的對應、`RenderTextures` 的格式、camera 推導值的條文）。小宣告寫完直接實作（主會話的指示：不等核准）。

讀的版本：gyo2 `172b7546`；Bevy `6a911653f`；Godot `94fc09c`；SDL 3.4.0（建置抓下來的 `_deps/sdl3-src`）。

### 13.1 現況（程式，A1 前）與 SDL 查到的事

- **render target 沒有**：`CameraTarget::id` 只有 0 有對應（`Camera.hpp:52-58`）；`sdl_gpu` 只畫 target 0 的 pass、別的計數（`GPUDevice.cpp:483,508,639,648`）；`camera_render` 把來源的 id 原樣抄進 `ExtractedCamera::target`（`CameraRenderModule.cpp:47`）。
- **貼圖只有一種格式**：`TextureDesc` 沒有格式（`RenderTextures.hpp:37`），後端一律 `R8G8B8A8_UNORM`（`GPUDevice.cpp:356`）。3D 的深度貼圖只有一張、跟著最後一個畫 3D 的目標的大小（`:154`）。
- **clip-from-world 算三次**：visibility（`VisibilityModule.cpp:57-59`，來源 World）、`Queue2d`（`Pipeline2d.cpp:133-135`，渲染 World）、`Queue3d`（`Pipeline3d.cpp:206-208`，渲染 World），都是 `clipFromView × inverse(GlobalTransform)`；`UpdateCameras` 不讀 `GlobalTransform`（`CameraModule.cpp:46`）。
- **〔源〕SDL_GPU 3.4.0 不能對同一張貼圖開別的格式的 view**（第 4.4 節的未確認點）：`SDL_GPUTextureCreateInfo` 只有一個 `format`（`SDL_gpu.h:1769-1781`），API 裡沒有建 view 的函式（建立、命名、釋放貼圖只有 `:2801,2938,3022`）；綁定是 `SDL_GPUTextureSamplerBinding{texture, sampler}`（`:2142`），沒有格式。Vulkan 後端建 image 時只加 `CUBE_COMPATIBLE`／`2D_ARRAY_COMPATIBLE`，沒有 `VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT`（`src/gpu/vulkan/SDL_gpu_vulkan.c:5607-5640`）。對照：Bevy 經 wgpu 的 `view_formats` 給 sRGB 變體（`bevy_image/src/image.rs:30-50`）；Godot 的 `texture_create_shared`（`servers/rendering/rendering_device.h:470`）靠 `shareable_formats` 開 `MUTABLE_FORMAT`（`drivers/vulkan/rendering_device_driver_vulkan.cpp:2316-2317`）。**判**：同一張圖要「解碼」與「照存的」兩種讀法時建兩份貼圖（`RenderImages` 以圖＋格式為鍵，B4 用到時做）；A1 只讓 `RenderTextures` 帶格式。

### 13.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| target 的 id、GPU 貼圖、pass 畫進去再被取樣 | **〔Engine〕** | 作者伸不進後端；id 由資料側配才能讓 `RenderCommands` 保持純資料（RD-3 同理） |
| target 的大小進相機的推導值 | **〔Engine〕** | `camera` 不認得 render 的型別（CM-2），來源 World 要有人把大小抄進 `CameraTargetSizes`（同 `window_camera`） |
| 跟視窗大小走的 target | **〔Engine〕** | 只有後端知道這一幀主目標的大小（swapchain、Capture） |
| 貼圖取樣時要不要 sRGB 解碼 | **〔Engine〕機制、〔作者〕選** | 格式是 Engine 給的欄位；哪張圖是彩色（`_D`、`_E`）、哪張是資料（`_N`、`_ORM`）是作者／素材的事 |
| clip-from-world 一處 | **〔Engine〕** | 三個讀者都在 Engine 內 |
| 用 target 做小地圖、監視器畫面 | **〔作者〕** | 作者建 target、放相機、在自己的 pass 取樣 |

### 13.3 設計（卡片判；修訂 1：設計審查與純淨 Code Review 之後）

1. **target 是 `RenderTextures` 的貼圖**（渲染 World）：`RenderTextures::CreateTarget(RenderTargetDesc{size, format, filter})` 回 `TextureId`，和圖片**同一張表**、共用一個計數器、不重用（RD-3）。pass 的目標是 `std::optional<TextureId>`（`nullopt`＝主目標），用 `target = id` 畫進去，之後的 draw 用 `texture = id` 取樣。照 Bevy：target 就是一張 `Image`（`Image::new_target_texture`，`bevy_image/src/image.rs:1279`），相機的 `RenderTarget::Image` 與 sprite 的圖是同一個 handle（`bevy_camera/src/camera.rs:896`）。新的要求 `TextureTargetCreate` 接在 `TextureOp` 的最後；`Update` 一個 target 是 Programmer Error（它沒有 CPU 像素）。
   - **大小**：`std::variant<TargetSize, FollowTarget>`；`FollowTarget{target}` 跟主目標（`nullopt`，預設）或同一張表裡另一個 target（設計審查 S-1：HDR 相機的中間圖要跟**相機的**目標，不是視窗；Bevy 的 `ViewTarget` 照相機自己的 `physical_target_size`，`bevy_render/src/view/mod.rs:1416`）。比例（半解析度）是之後在 `FollowTarget` 加欄位（RC-A1-2）。
   - **畫面跨幀保留**（S-2，照 Bevy）：沒給清除色的 pass 是 `LOAD`（`bevy_render/src/texture/texture_attachment.rs:52`；Godot 的 `VIEWPORT_CLEAR_NEVER`，`rendering_server_enums.h:514-518`）；只有剛建、或因大小變了重建之後的第一個 pass 清成透明黑。主目標照舊每幀第一個 pass 清（swapchain 的內容本來沒有定義）。
   - **格式**：target 現在只收 `Rgba8Unorm`（純淨審查 M3：sRGB 的 target 上清除色、頂點色的 bytes 與混合是什麼意思，要在 A4 的線性路徑一起定；現在收了就是一條沒定義、沒測的路）。
2. **來源 World 的 target 與對應**：
   - `RenderTargets`（render 的型別、來源 World 的 Resource，`world_render` 登記）：`Create(SourceTargetDesc{size, filter})` 回作者放進相機的 `CameraTarget`（從 1 起、不重用）。**主目標是 `Camera::kMainTarget`（0），其他相機目標 id 只有 `RenderTargets` 配**，別人不配、不寫那些 id 的大小（純淨審查 H2 的「一個擁有者」；作者亂寫一個 id 的大小是誤用，照 AGENTS §3 不加守衛，寫在 CM-5）。來源的 `size` 跟的是**相機目標**（主目標或先建的來源 target），所以是另一個型別 `SourceTargetDesc`；兩個 World 的 id 不同，不能共用一個 `RenderTargetDesc`。
   - `world_render` 的 `WriteRenderTargetSizes`（`PostUpdate`、在 `CameraUpdate` 之前）：照 id 順序把大小抄進 `CameraTargetSizes`——固定大小的 scale 1（Bevy `ImageRenderTarget::scale_factor` 的預設），跟別人的抄被跟的；放掉的拿掉。寫法經相機的 `WriteTargetSize`／`RemoveTargetSize`（S-3：「逐位元相同不寫」只有相機一處，`window_camera` 也改用它）。**這改了 render 頁第 7.2 節「`world_render` 不跑 System」那一句描述**（大地圖宣告第 13.1 節當 Architecture Delta 避開的那一條；設計審查判定不是使用者的決定）。放這裡的理由是依賴的方向：`window_camera` 另立一列，是因為 SDL 總宣告 L17 規定 `window` 與 `camera` 互不依賴（`sdl-declaration.zh-Hant.md:188`）；`render` 本來就依賴 `camera`，`world_render` 依賴 `render`，所以 `world_render` 加 `camera` 依賴沒有新的方向，另立一列只是多一個單位。`camera_render` 在渲染 World 只能唯讀來源（K.3-6），`camera` 讀不了 render 的型別（CM-2）。同名的 `world_time`、`world_asset` 也跑 System。
   - `camera_render` 的 `ExtractRenderTargets`（`Extract`、在 `ExtractCameras` 之前）：`SyncTargetTextures` 讓渲染 World 的 `TargetTextures` 跟上來源——第一次看到的 `CreateTarget`（跟來源 target 的，跟為它建的那張）；來源沒了的放掉。**身分**：同一張表裡 id 不重給、描述不變，所以同一個 id 就是同一個 target；`RenderTargets::Table()` 不同（被替換的來源 World 是新的一張；O-7 帶過去的複本是同一張）就把為舊表建的全部放掉（純淨審查 H2：原本用「id 與描述相同」猜，描述相同時會沿用舊 World 的畫面）。`ExtractCameras` 把相機的目標換成對應的貼圖 id（主目標還是主目標）；**來源已放掉 target 的相機不抽**（在相機算完之後才放的那一幀）。
   - 渲染 World 自己的中間 target（A4 的 HDR、A2 的深度、D1 的 bloom）直接 `CreateTarget`，不經來源。
3. **格式**：`TextureFormat{Rgba8Unorm, Rgba8UnormSrgb}`（Bevy／wgpu 的 `TextureFormat` 的兩個值）。`TextureDesc::format` 預設 `Rgba8Unorm`：既有的呼叫者（2D 的圖、ImGui、字形、3D 的 unlit）全部照舊照 bytes 取樣（RP-4、`sdl_gpu.pass3d` 不變）。`Rgba8UnormSrgb` 取樣時解碼成線性。**現在不做、位置已留**：`Rgba16Float`（A4）、深度格式（A2 的只寫深度 pass）、BC 壓縮（F1）——都是加 enum 值，後端加一列對應。加值的那一批要寫明 `TextureDesc`（CPU 像素，每像素 4 bytes）收哪些格式（設計審查 No-4）。
4. **後端**（`sdl_gpu`；純淨審查 H3）：
   - 每幀先拿視窗的畫面，再套用要求、照這一幀的大小建或重建 target（固定大小、主目標的、被跟的 target 現在的；照 id 順序，所以被跟的先定）、**一次**解析每個 pass 的目標（`ResolveTargets`：主目標或有貼圖的 target；其餘計一次沒有對應），上傳幾何與畫 pass 都照這張表。視窗縮小（沒有畫面）時 render target 照畫，只是沒有主目標。
   - target 是自己的一張表（`GPUTarget`），不和圖片（`GPUTexture`）混；每個 target 自己的深度貼圖。SDL 拒絕一個大小時記住那個大小，同一個大小不再試、不再計數。格式支援只在 `MakeTexture` 一處查（`SDL_gpu.h:4478`；Lavapipe 也查，不假設）。
   - 取樣自己這個目標的 draw（同一張貼圖同時讀寫，GPU 上沒有定義）跳過並計數。
   - `Capture` 那一幀，跟主目標的 target 照 `Capture` 的大小（下一次 `Submit` 再照視窗重建）。`Capture` 是測試與工具用的路，交替時多一次重建，結果是對的；不另外為它留一份（主目標的深度貼圖本來也是共用的）。
5. **clip-from-world 收一處**（純淨審查 H1；照 Bevy 的分法）：
   - `ComputedCamera` 回到只有投影與目標（CM-3 的文字不變；視點不可逆時換算函式照舊回 `InvalidData`）。
   - 新的推導元件 **`CameraView{valid, viewFromWorld, clipFromWorld}`**，由 `UpdateCameraViews` 在 set `CameraUpdate` 裡、`UpdateCameras` 與 `TransformPropagate` 之後寫（Bevy 的 `Frustum` 由 `update_frusta` 在 propagation 之後寫，`bevy_camera/src/visibility/mod.rs:503-507,627`）；值不同才寫。`ComputedCamera` 無效或視點沒有反矩陣時 `valid == false`；沒有 `GlobalTransform` 的相機沒有有效的 `CameraView`（不再有「當作在原點」的可選參數）。初始值由 `Camera` 給；宿主自己 `Insert` 組相機時要一起放（同 `ComputedCamera`，PvP 的 `ClientWorld.cpp`、`Scenes.cpp` 各加一行）。
   - visibility 的視錐、`Queue2d`、`Queue3d` 取 `CameraView::clipFromWorld`，`Queue3d` 的排序距離取 `viewFromWorld`（不再自己求反矩陣，原本的死分支沒了）。`ExtractedCamera::view` 從視點矩陣改成 `CameraView`（不再同時帶輸入與推導值）。
   - 換算函式（`WorldToViewport` 等）照 Bevy 收傳進來的 `GlobalTransform` 自己算（`bevy_camera/src/camera.rs:740-747`），不在「一個值」的範圍裡（設計審查 N-4）。
   - `CameraOptions` 要指 transform 的 schedule 與 stage（同 visibility）；不同 stage 時先後是骨架的順序（Kernel 只在同一個 stage 加順序邊，`Scheduler.cpp:272`），寫在相機頁，不加守衛。
   - 相機一動，變的是 `CameraView`；`ComputedCamera` 只在投影或目標變了才變。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| 相機目標是來源的 `Image` handle，渲染側以 `AssetId` 為鍵（`render_asset.rs:393`） | 來源的 `RenderTargets` id；渲染 World 的 `TargetTextures` 對到 `RenderTextures` 的 id；換了表全部重建 | gyo2 的 asset 沒有執行期加入（`v8-arch-gyo2-mesh3d-held`），來源不能「新增一張圖」；渲染 World 的 id 由它自己的 `RenderTextures` 配（RD-3）；來源 World 會被替換 | 一個 Resource＋一個 extract System（同 `RenderImages` 的形狀） |
| `camera_system` 自己從 `Assets<Image>` 讀圖的大小（`bevy_render/src/camera.rs:292-298`） | `world_render` 經相機的 `WriteTargetSize` 把大小抄進 `CameraTargetSizes` | `camera` 不依賴 render（CM-2）；同 `window_camera` 抄視窗大小 | 一個 System |
| 目標圖的大小固定，跟視窗變要作者自己改（`camera.rs:292`）；`ViewTarget` 內部照相機目標的大小（`view/mod.rs:1416`） | `FollowTarget`：跟主目標或另一個 target | gyo2 的 pass 是資料，A4、D1、C4 的中間 target 要是看得到的 target | 無（後端多一個判斷） |
| 一張圖可開 sRGB／非 sRGB 兩種 view（wgpu `view_formats`） | 一張貼圖一種格式；target 只收 `Rgba8Unorm` | SDL_GPU 沒有 view（第 13.1 節）；sRGB target 的語意 A4 定 | 要兩種讀法時兩份貼圖（B4） |
| `Frustum`（`update_frusta`）與 `ViewUniform`（`prepare_view_uniforms`，`view/mod.rs:1230-1239`）各算一次 clip_from_world | `CameraView::clipFromWorld` 一個值，visibility 與兩條管線都取它 | 大地圖 #342 S-4：三處各算、各自可能錯；gyo2 的相機推導值本來就是被抽的元件 | 一個元件＋一個 System（形狀同 Bevy 的 `Frustum`）。TAA（D3）的 jitter 在渲染 World 改 `Pass3D::clipFromWorld`，不回寫相機（同 Bevy 在 prepare 時加 jitter，`view/mod.rs:1223-1235`） |

**別家對照**：Godot 的 viewport 自己有 RID，取樣要另拿 `viewport_get_texture`（`servers/rendering/rendering_server.h:577`），大小由 `viewport_set_size` 給（`:557`），清除方式由 `viewport_set_clear_mode` 給（`:574`）。gyo2 照 Bevy 用同一個 id（少一個 id 空間）。

### 13.4 判定（合併前）

- **T1**（cpu）：target 的 id 由資料側配、和圖片同一張表與計數器、不重用；`Find`／`FindTarget` 分得開；建立是一個依序的要求；target 可以跟另一個 target。來源的 `RenderTargets` 從 1 起、不重用；新的表是另一張、複本是同一張。
- **T2**（cpu）：來源 target 的大小進 `CameraTargetSizes`（固定的 scale 1；跟主目標或另一個 target 的抄被跟的；視窗變了跟著變；放掉的拿掉），相機在同一幀算得出來；大小經 `WriteTargetSize`，相同不寫、沒有不拿。
- **T3**（cpu）：渲染 World 對每個來源 target 有自己的 render target；同一個不重建；跟來源 target 的跟為它建的那張；換了表全部放掉重建；來源沒有了放掉；相機的 pass 畫在對應的 target；來源已放掉 target 的相機不畫（主目標也不畫）。
- **T4**（cpu）：`CameraView::clipFromWorld`＝`clipFromView × inverse(視點)`、`viewFromWorld`＝`inverse(視點)`；相機無效或視點沒有反矩陣時 `valid == false`；`UpdateCameraViews` 用這一幀 propagation 後的視點、動了才寫，`ComputedCamera` 不因為動了而寫；換算函式在視點沒有反矩陣時回 `InvalidData`。visibility、`Queue2d`、`Queue3d` 取同一個值。
- **T5**（gpu，`sdl_gpu.targets`）：畫進 8×8 的 target、在 2D pass 取樣到主目標，逐像素比；3D pass 也畫得進 target（它自己的深度）；新的 target 是透明黑，沒清除色的 pass 保留上一幀的畫面；放掉的 target 上的 pass 不畫、計一次；取樣自己這個目標的 draw 跳過、計數。
- **T6**（gpu）：`Rgba8UnormSrgb` 的 188／128 取樣成線性 128／55（±1）；`Rgba8Unorm` 照存的。
- **T7**（gpu）：跟主目標的 target 在 8×8 與 16×16 的 Capture 都和主目標一樣大（4×4 像素的方塊不被拉伸），重建不增加貼圖數；跟一個 4×4 target 的 target 是 4×4。
- **T8**：既有測試照過（`render.*`、`camera.module`、`sdl_gpu.pass2d`、`sdl_gpu.pass3d`、`ui.*`、`input.*`）；第 13.5 節的突變全部 killed。

**既有測試的改動**（只改輸入的做法與型別，判斷不變）：
- 管線測試的相機輔助函式（`Pipeline2dTests.cpp` 的 `Camera2d`、`Pipeline3dTests.cpp` 的 `Camera3d`、`VisibilityTests.cpp`、`Pass2DTests.cpp` 的兩處）用 `ViewOf` 給 `ExtractedCamera::view`（型別從視點矩陣改成 `CameraView`）；`[p3-clip-from-world]` 期待值的視點直接用同一個 `At(1, 0, -2)`。
- pass 的目標改成 `std::optional<TextureId>`：`target = 7` → `R::TextureId{7}`、`Camera3d(5, …)` → `R::TextureId{5}`、`UiPassTests.cpp` 的 `camera.target = 0` → `std::nullopt`。
- 宿主自己 `Insert` 組相機的測試（`PipelineWorldTests.cpp` 7 處、`VisibilityTests.cpp`、`WorldUiTests.cpp`、`CameraTests.cpp` 的 4 處）多放一個 `CameraView{}`（同它們已經放的 `ComputedCamera{}`）。

### 13.5 測試與突變

- 測試：`tests/common/render/RenderTests.cpp`（`render.data`）五案；`PipelineWorldTests.cpp`（`render.extract`）一案；`VisibilityTests.cpp`（`render.visibility`）一案；`tests/common/camera/CameraTests.cpp`（`camera.module`）三案；`plugins/sdl_gpu/tests/Pass2DTests.cpp` 的 `sdl_gpu targets:` 五案（ctest `sdl_gpu.targets`，標籤 `gpu`；每案用 `TargetCase` 在結束時放掉自己的貼圖，不靠別的案清乾淨）。
- 突變：`tests/common/render/target_mutations.json`，33 個（T1～T7 與審查的 S-1～S-3、H1、H3 各個獨立可錯的判斷；沒加的與理由在檔案的 `description`）。`Queue2d`、`Queue3d` 取同一個值由既有的 `p2-view-ignored`、`p3-view-ignored` 守。
- 數量的說明（合併前核准用）：改的條文是 CM-1、CM-5、新 CM-7、RD-3、新 RD-11，共 5 條，門檻 25；33 個超過的理由是 RD-11 是一條複合條文，綁了約 8 個獨立的決定（target 就是貼圖、跟別的目標、跨幀保留、回授、來源 id、大小副本、同步與表的身分、沒有對應的相機不抽、格式），README 基準 3 不設上限，只要求每個都寫出別的抓不到的錯（設計審查 (b) 逐個看過）。
- 既有突變（D184）：find 落在本批改過的程式裡的全部重跑，失效的改寫、守同一個性質；同一個改動的照 README 的合わせ方併成一個（`g3-unmapped-drawn`→`gp-unmapped-drawn`、`g3-colour-cleared`→`gp-load-always`、`rd-target-release-kept`→`rd-tex-release-kept-live`）；`camera_mutations.json` 的 `cm-target-always-zero`、`cm-letterbox-ignored` 回到 A1 前的 find（相機的程式回到原樣）。

### 13.6 RC

- **RC-A1-1**：來源的 sprite／網格要直接取樣來源的 target（小地圖當 `Sprite` 的圖）→ `ImageRef` 加一種「來源 target」，`RenderImages` 經 `TargetTextures` 對到貼圖（Bevy 的同一個 handle）；那時考慮把 `TargetTextures` 與同步移到 `render_world`（Bevy 的 `prepare_assets<GpuImage>` 在核心，設計審查 No-2）。現在作者在渲染 World 用自己的 pass 取樣。
- **RC-A1-2**：要 target 的一部分大小（半解析度的 SSAO、bloom 的 mip 鏈要被跟的目標的 1/2、1/4）→ `FollowTarget` 加比例（加法）。
- **RC-A1-3**：一幀裡多個不同大小的 3D target 讓每個 target 的深度貼圖成為記憶體的主要部分 → 深度改成依大小共用（RC-RP1 的 aliasing 那一層）。A2 讓深度成為看得到的 target 時一起看（設計審查 No-3）。
- **RC-A1-4**：多視窗、或第二個相機目標大小的擁有者出現 → `CameraTarget` 改成帶種類（Bevy 的 `RenderTarget` enum），或 id 分區（設計審查 No-5）。

### 13.7 不做

phase、全畫面 pass、只寫深度的 pass（A2）；除錯標記與計時（A3）；HDR、tonemapping（A4）；材質（B1）；mip 與壓縮（F1）；MSAA 的 target（D2）；「讀一個這一幀還沒被寫的 target」的後端斷言（RP-3，A2 定 pass 的讀寫宣告時一起做）。

## 14. A2 小宣告：camera phase 與 pass 種類（`v8-arch-gyo2-render-a2`）

2026-11-27。使用者說「A 段開始」（HANDOFF `v8-arch-gyo2-render-a-start`），主會話在 A1 之後交 A2。Opus／high（上段：公開介面 `CameraPasses`、`RenderPass`；pass 的資料形式）。小宣告寫完直接實作（主會話的指示：不等核准）。

讀的版本：本分支 `219a37f9`（A1＋審查修正，基底 gyo2 `172b7546`）；Bevy `6a911653f`；Godot `94fc09c`；SDL 3.4.0（`_deps/sdl3-src`）。

### 14.1 現況（程式，A2 前）與查到的事

- **`CameraPasses` 每台相機一個列表**（`Compose.hpp:20-22`）：`sprite_render`、`mesh_render`、`ui_render` 各自 `byCamera[i].push_back`（`SpriteRenderModule.cpp:92`、`MeshRenderModule.cpp:131`、`UiRenderModule.cpp:124`）。同一台相機裡的先後＝這些 System 跑的先後：UI 在最後，只因為 `QueueUiPasses` 排在 `PostUpdate`、`ComposeCameraPasses` 之前（`UiRenderModule.cpp:249`）。沒有「不屬於相機的 view」的位置。
- **pass 只有兩種**（`RenderCommands.hpp:193`）：`Pass2D`、`Pass3D`。pass 讀哪些 target 只隱含在 draw 的 `texture` 裡；寫哪個是 `target`。3D 的深度藏在後端（每個目標一張，`GPUDevice.cpp` 的 `GPUTarget::depth`，用途只有 `DEPTH_STENCIL_TARGET`），資料看不到（A1 設計審查 No-3）。
- **shader 怎麼被認得**：內建 shader 是 `sdl_gpu` 嵌進去的表（`EmbeddedShaders()`），後端在 `Create` 以名字找（`FindEmbeddedShader("pass2d.vert")` 等）；名字與原始檔寫在 `ShaderAbi.hpp`。shader 工具只產生一個固定名字的函式 `EmbeddedShaders()`（`ShaderTool.cpp` 的 `Source`）。測試用的 shader 只有工具自己的 `shader_tool/tests/broken.frag.hlsl`（給工具的拒絕測試）。
- **〔源〕Bevy 0.20 的 pass 與 phase**：`Core3dSystems { Prepass, MainPass, EarlyPostProcess, PostProcess }` 用 `chain_weak` 排先後（`bevy_core_pipeline/src/schedule.rs:49-55,69`）；`main_opaque_pass_3d`、`main_transparent_pass_3d` 在 `MainPass` 裡 chain，`tonemapping` 在 `PostProcess`（`core_3d/mod.rs:145-167`）；UI 是 `ui_pass.after(Core3dSystems::PostProcess).before(upscaling)`（`bevy_ui_render/src/lib.rs:302`）。`camera_driver` 先跑所有 `RootNonCameraView`（點光、聚光的陰影，`bevy_pbr/src/render/light.rs:2235,2328`），再照順序跑相機的 schedule（`schedule.rs:136-152`）。graph 物件的拿掉與理由：commit `f1f41547f`（#22144）的說明——slot 式的資源管理從沒被用過、Schedule 已涵蓋 graph 做的事。
- **〔源〕Bevy 的全畫面 pass**：`FullscreenShader`（`fullscreen_vertex_shader/mod.rs:8`），一個三角形、`draw(0..3)`，uv (0,0) 在左上（`fullscreen_vertex_shader.wesl:25-32`）；`FullscreenMaterial` 的綁定是「一張輸入貼圖＋sampler＋一個 uniform」（`fullscreen_material.rs:148-150`），預設在 `PostProcess`、`tonemapping` 之前（`:95-99`），不混合（`blend: None`，`:129`）。
- **〔源〕Bevy 的深度**：`CORE_3D_DEPTH_FORMAT = Depth32Float`（`core_3d/mod.rs:5`）；要取樣時加 `TEXTURE_BINDING`（`:749`）；`DepthPrepass` 讓深度先寫在 prepass（`prepass/mod.rs:65`、`ViewPrepassTextures` `:126`）。
- **〔源〕SDL_GPU**：深度格式只有 D16 同時保證能當 depth target 與取樣（`SDL_gpu.h:703,747`；D24／D32 二選一）；graphics pipeline 一定要有 fragment shader（`SDL_gpu.c:1042`，除錯模式斷言）。
- **〔源〕shader 的輸入位置**：DXC 照宣告順序編 location，不照 `TEXCOORDn` 的 n——只放 position 與 world 的頂點結構會讓 world 落到 uv 的 location（本批實測：只寫深度的 pass 的 prepass 什麼都沒畫；改用和 3D pass 同一個 `Mesh3DVertex` 後正確）。

### 14.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| 一台相機裡 pass 的先後與「不屬於相機的 view」先畫 | **〔Engine〕** | 各 Module 的 System 不知道彼此；只有合成的一方能定順序（Bevy 的 `camera_driver`） |
| 全畫面 pass、只寫深度的 pass 這兩種 pass | **〔Engine〕** | 後端要錄成 GPU 命令；作者伸不進 `sdl_gpu`（RD-1） |
| 深度是資料看得到的 target、格式由後端選 | **〔Engine〕** | 裝置支援哪種深度格式只有後端知道（SDL 只保證 D16） |
| pass 讀哪些 target（`ReadsOf`）、讀沒有畫面的 target 是錯 | **〔Engine〕**機制、**〔作者〕**排順序 | Engine 不重排（Q2）；先後由作者照順序放 |
| 某個後處理用哪個 shader、參數多少、放哪個 phase | **〔作者〕** | 遊戲的資料（第 4.2 節）；A2 不提供任何內建的全畫面效果 |
| 全畫面 pass 的 shader 從哪來 | **〔Engine〕**機制（名字）、**〔作者〕**的 shader 等 B2 | 共通內容管線、`ShaderData` 是 B2；材質的 `ShaderId` 是 B1 |

### 14.3 設計（卡片判）

1. **phase**（`Compose.hpp`）：`enum class CameraPhase { Prepass, Opaque, Transparent, PostProcess, Overlay }`（總宣告第 4.3 節的五個名字）；`CameraPasses::byCamera` 從 `vector<vector<RenderPass>>` 改成 `vector<CameraPhases>`，`CameraPhases` 是五個列表（`phases[CameraPhase::Opaque]`）。各 Module 放進的 phase：`mesh_render`→`Opaque`（它的一個 `Pass3D` 裡，混合的 draw 本來就排在不透明的之後；拆成兩個 pass 是之後有東西要插在中間時的事）、`sprite_render`→`Transparent`（Bevy 的 `Transparent2d`）、`ui_render`→`Overlay`（Bevy 的 `ui_pass` 在 `PostProcess` 之後）。同一個 phase 裡照放進去的先後，也就是 System 的先後（before／after）。`ComposePasses`：先放 `nonCameraViews`，再照相機順序放「清除、各 phase」。
   - **不屬於相機的 view**：`CameraPasses::nonCameraViews`（Bevy 的 `RootNonCameraView`）：所有相機之前；它的 pass 畫在自己的 target（陰影貼圖），所以不影響「目標上第一個相機清整個目標」的判斷（判斷照舊看 `out` 裡已經在的 pass 的目標）。和 `byCamera` 一樣在 `ExtractCameras` 與合成時清空。
2. **pass 的種類**（`RenderCommands.hpp`）：`RenderPass = variant<Pass2D, Pass3D, PassFullscreen, PassDepth>`（名字照既有的 `Pass2D`／`Pass3D` 的寫法）。
   - **`PassFullscreen{target, viewport, shader, inputs, parameters}`**：一個三角形蓋住 viewport（內建 `fullscreen.vert`，Bevy 的 `FullscreenShader`）；fragment shader 以 `inputs` 的順序在 sampler slot 0、1、… 取樣，`parameters`（bytes，float4 lane）是 fragment uniform slot 0（space3）；不混合、直接取代（Bevy 的 `blend: None`）。顏色的起點同 `Pass3D`（照目標現在的畫面）。ABI 在 `Fullscreen.hlsli`＋`ShaderAbi.hpp`（RD-4）。
   - **`PassDepth{target, viewport, clipFromWorld, clearDepth, vertices, indices, instances, draws}`**：沒有顏色、只寫 `target`（`Depth` 格式的 target）的深度；draw 用 `Draw3D`（深度與 cull 照用；貼圖與混合不用），pipeline 是 3D pipeline 的「只寫深度」那一支（內建 `depth.vert`／`depth.frag`：SDL 一定要 fragment shader）。
   - **`Pass3D::depth`**（`optional<TextureId>`）：有值時這個 pass 測試、寫入那張 `Depth` target（prepass 寫的那張；Bevy 的 `DepthPrepass` 之後主 pass 讀同一張深度），沒有值時照舊用目標自己的深度（Bevy 的 `ViewDepthTexture`）。那張深度要和目標一樣大（Programmer Error，後端斷言）。
3. **深度格式**：`TextureFormat::Depth`（A1 設計審查 No-3 的建議）。只給 render target（`CreateTarget`）；`TextureDesc` 的 CPU 像素是 4 bytes RGBA，`Depth` 是 Programmer Error（A1 審查 No-4：寫明 `TextureDesc` 收哪些格式）。`Depth` target 要 `Nearest`（Programmer Error；SDL／Vulkan 不保證深度能線性過濾，Bevy 的深度也綁 non-filtering sampler）。**具體格式由後端選**：D32F、D24、D16 之中第一個「能當 depth target 又能取樣」的（D16 有保證）；3D pass 自己的深度也用同一個格式（pipeline 只有一種深度格式）。取樣時第一個通道是深度。
4. **讀寫的宣告**：pass 寫的是 `target`（`TargetOf`，`PassDepth` 的是它的深度 target）與 `Pass3D::depth`；讀的是 `ReadsOf(pass)`：2D／3D 的 draw 的貼圖（白貼圖不算）、全畫面 pass 的 `inputs`；`PassDepth` 不讀（draw 的貼圖不用）；`Pass3D::depth` 是畫上去的 attachment，不是讀。資料本身就是宣告（另外加一個 `reads` 列表會和 draw 的貼圖不一致）。Godot 的 `RenderingDeviceGraph` 也是從命令推出讀寫（`servers/rendering/rendering_device_graph.h:183` 的 `ResourceTracker`），差別是它拿來自動排序，這裡只拿來檢查契約。
5. **RP-3 定稿（卡片判，讀法交使用者確認，見第 14.8 節）**：GPU 的先後＝`RenderCommands` 的順序；沒有第二個排序者、不剔除、不 aliasing。**pass 取樣的 render target 要有畫面**：自 `CreateTarget`（或因大小變了被後端重建）之後，某個 pass 畫過它——同一幀前面的 pass，或前幾幀（A1 的跨幀保留）；清除也算畫過。取樣一張沒有畫面的 target 是 Programmer Error，`sdl_gpu` 在錄那個 pass 之前對它的 `ReadsOf` 斷言。沒有 GPU 貼圖的（放掉、被拒）與 pass 自己的目標照 A1 的規則跳過並計數，不斷言。跟別的目標大小走的 target 在大小變的那一幀被重建、沒有畫面：要取樣它，就要每幀先畫（HDR、後處理的中間圖本來就是）。`Depth` target 沒有畫面時，第一個畫它的 pass 從清成 1 開始（同顏色 target 的透明黑）。
6. **全畫面 pass 的 shader 怎麼命名**：`PassFullscreen::shader` 是**後端帶著的 shader 的名字**（HLSL 檔名去掉 `.hlsl`），和現在 2D／3D 的內建 shader 被認得的方式一樣（`ShaderAbi.hpp` 的名字、`FindEmbeddedShader`）；後端沒有這個名字時那個 pass 不畫、計一次 `skippedDraws`（同沒有 GPU 貼圖的 draw）。shader 的 stage 不是 fragment、`inputs` 的數目和 shader 的 sampler 數不同、有沒有 `parameters` 和 shader 有沒有 uniform 不一致，是 Programmer Error（後端斷言）。**理由**：B1 的 `ShaderId`（資料側配，同 `TextureId`）要和材質、pipeline 的鍵一起設計；A2 先做一個 id 空間會把 B1 的形狀定下來。名字是最少的承諾：B1 時把 `std::string shader` 換成 `ShaderId`、內建的在啟動時配 id。**A2 不加任何內建的全畫面 fragment shader**：第一個是 A4 的 tonemapping；沒有消費者的內建（例：copy／blit）不先做。
7. **測試的 shader**：`plugins/sdl_gpu/tests/shaders/test_invert.frag.hlsl`、`test_shift.frag.hlsl`（照 `shader_tool/tests/broken.frag.hlsl` 的先例放在 Plugin 的測試目錄），由同一個 shader 工具在建置時編成**測試執行檔自己的表**：工具加 `--function <名字>`（預設 `EmbeddedShaders`），測試用 `--function TestShaders` 產生另一個函式；`GPUDevice::Create` 多一個參數 `more`（除了嵌進去的以外、全畫面 pass 可以指名的 shader；Plugin 不給）。**理由**：不把測試的 shader 嵌進 Plugin（產品帶著測試碼）；不在建置裡改寫產生的檔（脆弱）；`more` 是 adapter 內部介面（`src/GPUDevice.hpp`），Plugin 的公開介面不變。B2 的遊戲 shader 走 asset 與共通內容管線，`more` 那時改成 B2 的路或拿掉（RC-A2-3）。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| 每台相機一個 schedule（`CameraRenderGraph`），phase 是 system set，pass 是直接錄 GPU 命令的 System | phase 是 `CameraPhases` 的五個列表；System 往列表放 pass 資料，`ComposePasses` 照 phase 串起來 | pass 是資料（RD-1），`sdl_gpu` 讀了才錄；不需要 Kernel 的「每台相機跑一次 schedule」 | 一層 phase（總宣告第 4.3 節原文） |
| `Prepass, MainPass, EarlyPostProcess, PostProcess`；UI 是 `PostProcess` 之後的一個 System | `Prepass, Opaque, Transparent, PostProcess, Overlay` | 總宣告第 4.3 節定的名字（使用者 Q2「照原文」）；`MainPass` 拆兩格讓 2D（透明）排在 3D（不透明）之後；`EarlyPostProcess` 沒有消費者，要時加一格 | 無 |
| `RootNonCameraView` 是帶自己 schedule 的實體 | `CameraPasses::nonCameraViews` 一個列表 | 同上（資料） | 一個欄位 |
| 深度固定 `Depth32Float` | `TextureFormat::Depth`，後端選 D32F／D24／D16 | SDL 只保證 D16 能當 depth target 又能取樣 | 後端一個選擇迴圈 |
| 全畫面效果是一個 `FullscreenMaterial` 型別（shader＋uniform 型別） | `PassFullscreen{shader 名字, inputs, parameters bytes}` | 材質機制是 B1；A2 只做 pass 的資料 | B1 換成 `ShaderId` |
| 讀一張沒寫過的貼圖讀到 0（wgpu 會把資源清成 0〔知〕） | 讀一張沒有畫面的 target 是 Programmer Error（RP-3） | 總宣告第 4.3 節與 Q2 的原文是「契約、後端斷言」；SDL_GPU 不保證新貼圖的內容 | 一個斷言 |

### 14.4 判定（合併前）

- **P1**（cpu）：一台相機裡照 `Prepass → Opaque → Transparent → PostProcess → Overlay` 合成、同一個 phase 照放進去的先後；相機照順序；合成後每個列表都空了。
- **P2**（cpu）：`nonCameraViews` 在所有相機之前；它畫在自己的目標上時，第一個相機照樣清整個主目標。
- **P3**（cpu，`render.extract`）：在 `Update` 排在管線 System 之前放的 `PostProcess` pass，合成後在 `mesh_render` 的 `Pass3D` 與 `sprite_render` 的 `Pass2D` 之後；`sprite_render` 的 pass 在 `mesh_render` 之後（它的 System 先跑）；`nonCameraViews` 最先。`render.extract` 既有的案原樣通過。
- **P4**（cpu）：`TargetOf` 對四種 pass、`ReadsOf`（白貼圖不算、全畫面的 `inputs` 照順序、`PassDepth` 不讀、`Pass3D::depth` 不是讀）。
- **P5**（cpu）：`Depth` target 建得出來、`Linear` 的 `Depth` target 與 `Depth` 的 `TextureDesc` 是 Programmer Error。
- **P6**（cpu，`sdl_gpu.shaders`）：內建的 `depth.vert`、`depth.frag`、`fullscreen.vert` 的資源數和 `ShaderAbi.hpp` 一致。
- **P7**（gpu，`sdl_gpu.phases`）：兩個全畫面 pass 串接（反色→平移 2 像素）的像素；參數到得了 shader；下一幀取樣上一幀畫的 target（保留的畫面）；後端沒有那個 shader 時不畫、計一次。
- **P8**（gpu）：只寫深度的 pass 寫進 `Depth` target；之後的 `Pass3D`（`depth` 指它、`clearDepth == false`）被擋住的地方不畫、沒擋住的畫、並寫入自己的深度；2D pass 取樣它得到 0.25／0.5／1（±1/255）。
- **P9**（gpu，`sdl_gpu.unwritten`）：取樣一張沒有畫面的 target 是後端的斷言（死亡測試：自己的 handler 印標籤並結束行程；正常的執行裡這一案 `skip`，ctest 用 `--no-skip` 跑）；P7 的下一幀證明有畫面的不斷言。
- **P10**：既有測試照過（`render.*`、`camera.module`、`sdl_gpu.*`、`ui.*`）；第 14.5 節的突變全部 killed。

**既有測試的改動**（只改輸入的做法與型別，判斷不變）：
- `Pipeline3dTests.cpp` 的合成案：`passes.byCamera[0].push_back(...)` → `passes.byCamera[0][R::CameraPhase::Opaque].push_back(...)`（2D 的那格 `Transparent`）；`[cp-emptied]` 看同一格。
- `Pass2DTests.cpp` 的 2D 管線案：`slots.byCamera[0].push_back` → `slots.byCamera[0][R::CameraPhase::Transparent].push_back`。

### 14.5 測試與突變

- 測試：`RenderTests.cpp`（`render.data`）二案；`Pipeline3dTests.cpp`（`render.pipeline3d`）一案；`PipelineWorldTests.cpp`（`render.extract`）一案；`SDLGPUTests.cpp`（`sdl_gpu.shaders`）一案；新 `plugins/sdl_gpu/tests/PhaseTests.cpp`：`sdl_gpu phases:` 三案（ctest `sdl_gpu.phases`，標籤 `gpu`）、`sdl_gpu unwritten:` 一案（ctest `sdl_gpu.unwritten`，標籤 `gpu`，`PASS_REGULAR_EXPRESSION` 看成功的標籤，失敗的標籤不同）。
- 突變：`tests/common/render/phase_mutations.json`，現在 58 個（P1～P9、修訂 1、第 14.11～14.14 節各個獨立可錯的判斷；沒加、退役的與理由在檔案的 `description`）。
- 數量的說明（合併前核准用）：改的條文是 RD-4、RD-11、新 RD-12、RP-3，共 4 條（第 14.13 節另改 SDL-5），門檻 20；58 個超過的理由：第 14.11～14.14 節每一節的機制（資料側的大小、更新模式、沿用、收據、兩份畫面）各有幾個獨立的決定，每個一個突變（README 基準 1、3），最初的 23 個是 RD-12 綁了 phase 的先後、不屬於相機的 view、三個 Module 各自的 phase、兩種新 pass、讀的宣告這幾個獨立的決定（README 基準 3 不設上限，只要求每個都寫出別的抓不到的錯）。
- 既有突變（D184）：find 落在本批改過的程式裡的全部重跑（`GPUDevice.cpp` 的 3D 錄製與 pipeline、目標的建立；`ComposePasses`；`Render.cpp` 的 `Create`／`CreateTarget`；`ExtractCameras`），失效的改寫、守同一個性質；被改過的測試殺的（`cp-*`、`gp-pipe-*`）也重跑。結果記在 dev_log。

### 14.6 RC

- **RC-A2-1**：要在 `Opaque` 與 `Transparent` 的 3D draw 之間插 pass（transmission、SSR 要不透明的結果當輸入）→ `Queue3d` 拆成兩個 `Pass3D`，透明的放 `Transparent`（Bevy 的 `main_opaque_pass_3d`／`main_transparent_pass_3d`）。
- **RC-A2-2**：要 `EarlyPostProcess`（Bevy 在 `PostProcess` 之前的那一格：例如 DOF、motion blur 在 tonemapping 之前）而同一個 phase 裡 System 的 before／after 不夠用 → `CameraPhase` 加一格（加法）。
- **RC-A2-3**：B1／B2 有了 `ShaderId` 與 `ShaderData` → `PassFullscreen::shader` 換成 `ShaderId`；`GPUDevice::Create` 的 `more` 換成 B2 的路或拿掉。
- **RC-A2-4**：一個 view 要同時寫顏色與深度以外的 target（normal、motion vector 的 prepass：C4、D3）→ pass 加 MRT（多個顏色 target）。
- RC-A1-3（每個 target 的深度共用）照舊；`Pass3D::depth` 讓作者自己共用一張。

### 14.7 不做

除錯標記與計時（A3）；HDR、tonemapping 與任何內建的全畫面效果（A4）；材質與 `ShaderId`（B1）、遊戲 shader（B2）；陰影本身（C1）；MRT（RC-A2-4）；MSAA（D2）；自動重排、剔除、aliasing（Q2）。

### 14.8 和總宣告原文不同、交使用者確認的一點（已決定：第 14.11 節）

- **RP-3 的「這一幀」**：總宣告第 4.3 節與第 9 節寫「讀一個**這一幀**還沒被寫的 target」是契約。A1 照 Bevy 讓 target 的畫面跨幀保留（第 13.3 節第 1 點、設計審查 S-2），所以「這一幀沒寫、前幾幀寫過」的 target 有畫面（例：每兩幀更新一次的監視器畫面），讀它是對的；真正沒有定義的是「建好（或重建）之後還沒畫過」。本批照後者斷言（第 14.3 節第 5 點）。照字面（這一幀沒寫就斷言）會讓 A1 的跨幀保留只剩「在上面疊畫」一種用途。Bevy 沒有這個斷言（wgpu 把新資源清成 0〔知〕）。
- **使用者的決定**（2026-11-27，HANDOFF `v8-arch-gyo2-render-a2-target-reuse`）：上面的讀法不採用，(A)／(B)／(C) 都不選。原條文不改、改機制：明示的「沿用」算這一幀寫過，條文加一句「讀的 target 必須這一幀寫過或明示沿用，兩者皆非就斷言」；重建的那一幀強制重畫。機制（資料側定大小、相機的更新模式）在第 14.11 節（使用者 2026-11-27「照建議，主要是解法符合邏輯，而不是補丁。」，HANDOFF `v8-arch-gyo2-render-a2-target-size-data-side`）。第 14.3 節第 5 點與第 14.10 節第 3 點的 RP-3 以第 14.11 節為準。

### 14.9 SDL 的斷言在測試裡不開對話框（主會話的指示，A2 實作中）

- **發生的事**：本機（macOS、Metal）跑 A2 的突變時，突變 `gd-depth-target-colour-usage`（`Depth` target 用顏色 target 的用途）讓 `SDL_CreateGPUTexture` 的驗證斷言（`SDL_gpu.c:1274-1276`：深度格式的用途只能有 `DEPTH_STENCIL_TARGET` 與 `SAMPLER`），SDL 的預設 handler 開了對話框（`SDL_PromptAssertion`，`SDL_assert.c:129-220`），要使用者按。**A2 本身的程式沒有這個問題**：深度格式只以 `DEPTH_STENCIL_TARGET | SAMPLER`（`Depth` target）或 `DEPTH_STENCIL_TARGET`（目標自己的深度）建；那是故意寫錯的突變。
- **為什麼 Metal 走到 SDL 的斷言**：建貼圖前的 `SDL_GPUTextureSupportsFormat` 在 Metal 只查「深度用途要深度格式」，不查反過來（`SDL_gpu_metal.m:4176-4180`），所以對 D32F＋`COLOR_TARGET` 回 true；Vulkan 把用途換成 `VkImageUsage` 問驅動（`SDL_gpu_vulkan.c:10992-11001`），會回 false，後端算一次被拒、不進 SDL 的驗證。**Linux L1 不會發生**：一是 Vulkan 先拒；二是突變不在 CI 跑（D184）；三是 A2 還沒推、還沒經過 L1。
- **做法**（SDL 自己的機制）：`plugins/sdl/tests/adapters/sdl/UnattendedAssertions.cpp` 在 main 之前呼叫 `SDL_SetAssertionHandler`（`SDL_assert.h:589`），handler 把條件與位置印到 stderr、回 `SDL_ASSERTION_ABORT`（SDL 會 `SDL_Quit` 再 abort，`SDL_assert.c:123-127`）；`SDL_Quit` 不會換回預設 handler（`:387`）。做成 OBJECT library `gyo_sdl_unattended_assertions`，連進每個會啟動 SDL 的測試執行檔（`gyo_sdl_tests`、`gyo_sdl_audio_tests`、`gyo_sdl_gpu_tests`、`gyo_sdl_window_tests`）；它在 Plugin 的測試 adapter 目錄（SDL-1）。跑產品執行檔的 ctest（`sdl_window.example`、`window_mode.example`、`object_connect.main`、`object_fps_pvp.main`、`object_fps_pvp.main_connect`）沒有測試的 main，改用 SDL 的 hint：環境變數 `SDL_ASSERT=abort`（`SDL_hints.h:4587-4609`；預設 handler 讀它、不開視窗，`SDL_assert.c:177-196`）。這是讓測試能無人跑完，不是擋誤用的守衛。
- **檢查**：每個執行檔一案「handler 已裝好」（`[sdl-assert-unattended]`）；`sdl.unattended_assertion`（cpu）在子行程強制一個 SDL 斷言（平常 `skip` 的一案，同時把 hint 設成 abort 當第二層網：handler 沒裝時也不開對話框，只是少了 handler 的字、ctest 失敗），由 `ExpectUnattendedAbort.cmake` 判「行程結束、印出 handler 的字」（ctest 對訊號結束的行程不看輸出一律算失敗，所以用腳本判）。突變 `sdl-unattended-handler-not-installed`（`sdl_mutations.json`）killed。

### 14.10 修訂 1：設計審查與純淨 Code Review 之後（2026-11-27）

審查兩份（主 checkout `build/evidence/v8-arch-gyo2-render-a2/`，不在 git）：每批的設計審查（Opus／high，Blocker 0、Should 2、Nit 5、Note 6）、純淨 Code Review（Fable／high，高 3、中 6、低 8）。逐項的處理與一句理由在 dev_log。改了的形狀（第 14.3 節的對應點以這裡為準）：

1. **mesh 類 pass 共用**（純淨 H3）：`MeshGeometry{viewport, clipFromWorld, vertices, indices, instances}` 是 `Pass3D` 與 `PassDepth` 的共同部分（繼承，所以 `pass.draws`、`pass.instances` 的寫法不變）；`MeshDraw{mesh, 範圍, depthTest, depthWrite, cull}` 是 draw 的共同部分，`Draw3D : MeshDraw` 多 `texture`、`blend`。`PassDepth::draws` 是 `MeshDraw`：沒有用不到的欄位。後端的 mesh pipeline 以「有沒有顏色輸出（`MeshColour{format, blend}`）」為鍵的一部分，只寫深度＝沒有顏色輸出（同一個概念一個名字；混合不再把只寫深度的 pipeline 分成兩條，純淨 M6）。
2. **寫的宣告**（純淨 M1）：`WritesOf(pass)`＝`PassWrites{colour, colourTarget, depthTarget}`（顏色：`PassDepth` 以外都畫；深度：`Pass3D::depth`、`PassDepth::target`）。`TargetOf` 由它推出（後端開 render pass 的那個 attachment）。用在三處：`ComposePasses` 判「目標上第一個相機」（前面的相機的 pass 畫過顏色的目標，後面的相機不再當第一個——之前只看相機的目標，前一台相機的 `PostProcess` 寫進的 target 會被後一台整張清掉：先寫成失敗的測試 `[cp-written-not-first]` 再修）；後端「取樣自己畫的東西」的 draw 跳過（`Pass3D` 取樣自己的深度 target 也算）；`FirstUnwrittenRead`。
3. **RP-3 的檢查改成 render 的純函式**（純淨 M5；行為暫不改，等使用者選 (A)／(B)／(C)）：`FirstUnwrittenRead(passes, drawn, noPicture)` 回「第一個取樣沒有畫面的 target 的 pass」；後端在解析完目標、錄任何東西之前，以這一幀還沒有畫面的 target 呼叫它並斷言。測試不用 GPU（`render.data` 的 `[rd-unwritten-*]`）。`Submit` 要先拿到 swapchain 才知道跟主目標的 target 的大小（重建與否），所以在取 command buffer 之後、錄之前，不在取之前。「沒有畫面 → 第一次寫時清」收成後端一個函式 `BeginWrite`（顏色、`Pass3D::depth`、`PassDepth` 三處都經它）。選 (B) 時改的是這兩處：後端把 `noPicture` 的 target 先清，而不是斷言。
4. **格式分兩個型別**（純淨 M3、設計 N-4／S-2）：`TextureFormat{Rgba8Unorm, Rgba8UnormSrgb}` 給貼圖，`RenderTargetFormat{Rgba8Unorm, Depth}` 給 target：「Depth 的貼圖」與「sRGB 的 target」寫不出來，原本的兩個斷言拿掉。`Depth` target 不看 `filter`，後端一律用最近的 texel 取樣（AGENTS §1.10）。
5. **phase**（純淨 M2、設計 N-2）：`CameraPhase` 從 0 起（和專案其他 enum 不同，理由：它是索引，`CameraPhase{}` 也是一個 phase），`kCameraPhaseCount` 由最後一個值推出；`CameraPhases` 的列表私有、`InOrder()` 給合成用。五個名字不變（設計審查 (c)）。
6. **`nonCameraViews` 改名 `beforeCameras`**（純淨 L3、設計 N-5）：它是「在所有相機之前畫的 pass」；註解改成點光、聚光的陰影（Bevy 的 `RootNonCameraView`，`bevy_pbr/src/render/light.rs:2235,2328`；方向光的 cascade 跟著相機，C1 多半放相機的 `Prepass`）。只有 `ComposePasses` 清它（`ExtractCameras` 只做每台相機的格子）。`ComposePasses` 搬到 `Compose.cpp`。
7. **全畫面 pass**（純淨 H2，只修便宜的；形狀照設計審查 (b) 保留到 B1）：**到 A4 的 tonemapping 之前，Engine 沒有任何產品可用的全畫面 fragment shader**（只有測試的）；`more` 的 shader 也算進建裝置時的格式交集；`more` 與嵌進去的重名、`more` 自己重名是 Programmer Error（不再默默遮住）；`parameters` 要是 16 bytes 的倍數（Programmer Error）。其餘（id 登記、經 Plugin 選項給 `more`）交 B1／B2（RC-A2-3）。
8. **其他**：`GPUDevice::Create` 的內建 shader 是一張（原始檔名 → 成員）的表，名字由 `ShaderAbi::ShaderName(k*Source)` 推出（純淨 L1）；`RenderPass` 的分派都用窮舉的 overloaded visitor（純淨 M4）。

第 14.8 節（RP-3 的讀法）與 `gt-unwritten-*` 照舊，等使用者的決定。

### 14.11 RP-3 的機制：資料側定大小、相機的更新模式、明示沿用（使用者的決定）

2026-11-27。兩個使用者的決定：一、RP-3 原條文不改、改機制，條文加一句「讀的 target 必須這一幀寫過或明示沿用，兩者皆非就斷言」（HANDOFF `v8-arch-gyo2-render-a2-target-reuse`；原話「我其實想維持原條文，需要改的是機制。……」，主會話轉）；二、機制照卡片的建議（HANDOFF `v8-arch-gyo2-render-a2-target-size-data-side`；原話「照建議，主要是解法符合邏輯，而不是補丁。」）。上段（render 的公開介面、相機的元件）。

**例子**：走廊的監視器畫面（一個跟視窗大小走的 target、一台相機）每兩幀拍一次。第 1 幀相機畫進 target、螢幕的材質取樣它；第 2 幀相機不畫，`RenderCommands` 裡有一句「沿用 target」，螢幕照樣取樣它（算這一幀寫過）。使用者拖動視窗：target 的大小變了、內容沒了，那一幀相機一定畫，不會沿用、也不會斷言。哪一幀誰寫了哪個 target，都在資料裡看得到。

**前提**：

| 項 | 前提 | 理由 |
|---|---|---|
| target 的大小、「這一幀新建或重建」 | **〔Engine〕** | 要在合成之前知道，才能把「沿用」換成「畫」；只有資料側（`RenderTextures`）在合成之前定得了 |
| 相機哪一幀畫、哪一幀沿用 | **〔Engine〕**機制、**〔作者〕**選模式 | 作者選 Always／Once／Disabled；強制重畫是 Engine 的事 |
| 作者自己的 pass 畫的 target 要沿用 | **〔作者〕** | 作者在自己的 System 放一句 `PassReuse`（同 Engine 放的那一句） |

**設計**：

1. **大小在資料側定**：`RenderTextures` 對每個 target 照描述算大小（固定、主目標的、另一個 target 的；照 id 順序），每次變了發一個 `TextureTargetSize{id, size}` 要求；後端只照要求建（重建）貼圖，不再自己解析 follow（拿掉 `EnsureTargets`）。主目標的大小由 `camera_render` 在 extract 從來源的 `CameraTargetSizes[kMainTarget]`（`window_camera` 寫的視窗大小）給（`SetMainSize`）。同 Bevy：`prepare_view_targets` 照抽出的相機目標大小建貼圖；同 Godot：viewport 的大小是場景的資料（`servers/rendering/renderer_viewport.cpp:1135-1141`）。
2. **畫面（picture）是資料**：target 建好、或大小變了，就沒有畫面；一幀的 `RenderCommands` 有 pass 畫它（顏色或深度），那一幀結束時就有了（`render_world` 的 Cleanup 呼叫 `KeepPictures`）。沿用不給畫面（沒有畫面的 target 沿用了也還是沒有）。
3. **明示沿用 `PassReuse{target}`**：`RenderPass` 的一種，什麼都不畫；對後面取樣的 pass 而言，那個 target 算這一幀寫過。Engine 放（下一點）或作者自己放。
4. **相機的更新模式 `TargetUpdate{Always, Once, Disabled}`**（`render` 的元件，`world_render` 登記；Godot SubViewport 的 `render_target_update_mode`，`scene/main/viewport.h:917-921`）：沒有元件＝Always。`camera_render` 在 extract 時：Disabled 的相機、它的 target **有畫面** → 放一句 `PassReuse`、不抽這台相機（管線不排它的 pass）；target 沒有畫面（新建、重建、從沒畫過）→ 照常抽、照常畫（強制重畫）。Once＝這一幀畫，下一幀起 Disabled：`world_render` 在 Last 記下哪些相機是 Once（渲染 World 抽到的就是這個狀態），下一幀的 First 把它們改成 Disabled（Godot 在畫完後把模式寫回 `UPDATE_DISABLED`，`renderer_viewport.cpp:982-983`）。主目標的畫面不跨幀保留（視窗的畫面每幀未定），所以主目標上的相機一定畫——不是例外，是「沒有畫面就畫」那一條。
5. **RP-3 的檢查只看資料**：`FirstUnwrittenRead(passes, targets)`：一個 pass 取樣某個 render target，而這一幀前面沒有 pass 畫它、也沒有沿用 → 後端在錄之前斷言。後端畫不出來的（沒有貼圖）不影響判斷——條文講的是程式。

**偏離 Bevy／Godot 與膠水**：

| Bevy／Godot | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| Bevy：相機 `is_active = false` 時目標圖照舊（隱含的跨幀保留）；圖重建後內容沒了、不強制重畫 | 沿用是明示的一句 `PassReuse`；重建那一幀強制重畫 | 使用者的條文：每一幀誰寫了哪個 target 看得到，錯的順序是斷言、不是黑畫面 | 一種 pass、一個元件、`camera_render` 的一個判斷 |
| Godot：`UPDATE_DISABLED` 改大小時只重配、不重畫（`renderer_viewport.cpp:831`、`:1135-1141`） | 沒有畫面就畫 | 同上；「沿用」只對有畫面的 target 有意義 | 同上 |
| A1（卡片判）：後端照 swapchain／Capture 解析 follow 的大小 | 資料側解析，後端照要求建 | 「重建」要在合成前就是資料；同 Bevy 的 prepare_view_targets | `RenderTextures` 一個解析函式、一種要求 |

Unreal 的 SceneCapture（`bCaptureEveryFrame`、`bCaptureOnMovement`、`CaptureScene()`）是同一類「作者決定哪一幀拍」〔知，本機沒有原始碼〕。

**比過、沒選的**：(A)／(B)／(C)（第 14.8 節）；「沿用 T＋附上重畫用的 pass，後端決定」（不用動大小的解析，但每幀照樣抽取、排 pass，只省 GPU）；「每幀真的複製」（使用者原本的想法：每幀多讀寫一整張、兩份記憶體，重建時複製的來源也沒了，一樣要強制重畫）。

**使用者接受的代價**：推翻 A1 的卡片判「後端定 follow 的大小」；跟視窗走的 target 照來源 World 知道的視窗大小，可能比 swapchain 晚一幀；A1 的 follow 測試與突變換成新的輸入（守同一個性質）；重建時強制重畫是 Bevy／Godot 之外的膠水。

**A1 條文的變化**（RD-11）：跨幀保留對「疊畫」不變（沒有清除色的 pass 從上一幀的內容開始，Bevy 的 `LoadOp::Load`）；**取樣**要這一幀畫過或沿用；新建（或重建）時第一個 pass 從透明黑開始照舊；follow 的大小由資料側解析（`Capture` 的大小不再決定 target 的大小）。

**判定**：
- **U1**（cpu，`render.data`）：大小在資料側：固定的建好就有大小、跟另一個的跟它、跟主目標的在主目標大小知道後才有；每次變了一個要求、一樣的不發；主目標大小未知時保留原大小；新建、改大小沒有畫面，畫過的有，沿用不給畫面。
- **U2**（cpu，`render.extract`）：Disabled 的相機第一幀（沒有畫面）畫；之後放一句沿用、不畫；視窗變大（target 重建）那一幀畫；Once 在被看到的那一幀畫、下一幀起 Disabled（`world_render` 改的）。
- **U3**（cpu／gpu）：`FirstUnwrittenRead`：這一幀前面畫過或沿用的不算；之後才畫的算；沿用的 target 取樣到上一幀的畫面（`[gf-reused-sampled]`，Lavapipe）；前一幀畫過、這一幀沒畫也沒沿用就取樣 → 斷言（`sdl_gpu.unwritten`，子行程）。
- 既有測試的改動（只改輸入，性質不變）：A1 的 `render.data` 一案的要求清單多一個大小要求；`sdl_gpu.targets` 的 `TargetCase::Frame` 照 `Capture` 的大小呼叫 `SetMainSize`（跟主目標的 target 由資料側定大小）；A2 自己的 `gf-kept-sampled` 改成先沿用再取樣（`gf-reused-sampled`）、死亡測試改成「前一幀畫過、這一幀沒畫也沒沿用」。

**突變**：`phase_mutations.json` 新增 10 個（U1～U3，id 見 dev_log）、退役 1 個（`rd-unwritten-drawn-ignored`：判斷只看資料、沒有 drawn 旗標了）；A1 的 `gt-target-not-resized`、`gt-follows-other-as-main` 改寫到資料側（同一個性質）。

**RC**：
- **RC-A2-5**：視窗大小比 swapchain 晚一幀成為可見的問題 → 後端把這一幀的 swapchain 大小回報給資料側（下一幀生效），或 `window_camera` 改在取 swapchain 之後寫。
- **RC-A2-6**：要「每 N 幀更新一次」這種模式 → `TargetUpdate` 加值（加法；作者現在用 Once 自己排）。

### 14.12 第 14.11 節的修訂：設計審查與純淨 Code Review 之後（2026-11-27）

審查兩份（`build/evidence/v8-arch-gyo2-render-a2/design-review-rp3.zh-Hant.md`、`pure-code-review-rp3.zh-Hant.md`，不在 git）。使用者的三點與那一句不變；改的是做法（逐項在 dev_log）：

1. **沿用是 target 的事，模式是相機的**（設計 S-1 的 (i)、純淨 High 2）：每張 target 一個判斷——它的相機這一幀**都不畫**（Disabled 且 target 有畫面、inactive、投影或視點無效），而且它有畫面 → 這一幀沿用它；只要有一台要畫 → 它的相機全部照常畫（等待中的也畫）。沒有畫面又沒人畫 → 不沿用，取樣它照使用者那一句斷言。**和 Godot 的衝突點**：Godot 的模式屬於 viewport（＝target）、一個 viewport 一台相機（`scene/main/viewport.h:916-922`）；GYO 照使用者把模式放在相機上（Bevy 的多台相機共用一個目標），所以判斷放在 target。膠水：`camera_render` 的一個「每張 target 有沒有人畫」的表。
2. **明示沿用是 `RenderCommands::retained`**（純淨 Medium 3）：不再是 `RenderPass` 的一種；`PassWrites`、`TargetOf`、後端的幾何與目標解析都沒有沿用的特例了。仍是 `RenderCommands` 裡寫明的一句（使用者要的「明示」）。`camera_render` 的沿用經 `ExtractedCameras::retained`、由合成放進去；作者自己的 System 直接放。
3. **沿用一張沒有畫面的 target 不算寫過**（設計 S-2）：`FirstUnwrittenRead(commands, textures)` 只把有畫面的 retained 當作寫過。
4. **B-1：深度 target 的大小只在資料側比**：`FirstDepthOfAnotherSize(commands, textures)`（資料側的大小，主目標用 `RenderTextures::MainSize`）由後端在畫之前斷言；GPU 上主目標是視窗的畫面，可能比資料側晚一幀，大小不同時後端**跳過那個 pass 的 draw、計數**，不斷言（Bevy 不會遇到：它的深度接在照抽出的大小建的中間圖上，`bevy_core_pipeline/src/core_3d/mod.rs:667,695,709`）。
5. **大小的要求送到套用為止**（設計 S-3 的一半、純淨 Medium 6）：`RenderTextures` 記住後端套用過的大小（收據的大小，`Apply`；第 14.13 節），沒套用的每幀送一次（level-triggered，同 A1 的 `EnsureTargets` 能自己回復）。
6. **「有畫面」跟著一份幀的紀錄**（設計 S-3、純淨 High 1）：`RenderTextures::Apply` 是畫面與大小的唯一入口。這一節寫成時紀錄由資料側照這一幀的資料做（`AssumedReport`），因為後端寫回渲染 World 會改 SDL-5；使用者選 (a) 之後換成後端的收據 `RenderFrameReceipt`（第 14.13 節），`AssumedReport` 拿掉。
7. **RP-3 照第 4.3 節原文「後端斷言」**：判斷是 render 的純函式；後端（`sdl_gpu` 的 Plugin，`RenderContracts.hpp` 的 `RequireRenderContracts`）在畫之前斷言。純淨 Medium 5「改在 render 側檢查」不採用：使用者保留第 4.3 節的原文。
8. **Once 的前提**（設計 S-4、純淨 Medium 4）：兩步做法（Last 記下、下一個 First 改成 Disabled）的前提是「渲染 World 對來源的每一輪恰好抽一次，抽在來源的 Last 與下一個 First 之間」——預設的 `RunFrame`（每個 World 依序跑一輪，`Product.cpp` 的 `RunFrameSteps`）成立，兩個 World 誰先跑都成立。來源被借出（`Lend`，O-13）時由持有者自己跑，來源的輪數和渲染 World 的抽取不一定一比一，Once 可能沒畫就變成 Disabled〔未確認：借出的 World 能不能被抽取〕（RC-A2-8）。比過的另一個做法「渲染 World 看模式的變化、不寫回作者的元件」沒選：要在渲染 World 存每台相機的跨幀狀態，那是 RD-6／render 頁第 7.3 節與 RC-RD 5 留給 D3 的事。**Godot 的對照更正**：`renderer_viewport.cpp:982-983` 把 `UPDATE_ONCE` 改成 `UPDATE_DISABLED` 的是**渲染伺服器那一份**狀態，場景端的 `SubViewport::update_mode` 不變（`scene/main/viewport.cpp:5739-5747`）；GYO 改的是作者的元件（來源 World 的 `TargetUpdate`），因為渲染側不能寫回（RP-2；Kernel 的 Extract 只有 `Read<T>`）。膠水：`SeenOnce`＋兩個 System。Godot 的預設是 `UPDATE_WHEN_VISIBLE`（`viewport.h:919`），GYO 預設 Always（同 Bevy）。

**新 RC**：
- **RC-A2-7**：〔已解，第 14.13 節〕SDL-5 的決定之後，後端回報這一幀實際畫的 target 與套用的大小，換掉 `AssumedReport`。
- **RC-A2-8**：來源被借出、或來源與渲染 World 的輪數不一比一 → Once 改成渲染側看模式的變化（要渲染 World 存相機的跨幀狀態，和 RC-RD 5 一起解）。

### 14.13 幀的收據 `RenderFrameReceipt`（SDL-5 (a)，2026-11-27）

**使用者的決定**（HANDOFF `v8-arch-gyo2-sdl5-render-frame-receipt`，經主會話）：「其實（a）的解法不錯，那個 Resource 就是 cache 或者 buffer 一類的東西。」「那叫receipt 好了。」「叫 FrameReceiptBuffer 把，然後用註釋寫明功能。如何？」，最後「RenderFrameReceipt 好了，選 （a）」。比過的 (b)、(c) 沒選：收據是唯一的真相、修在根源；寫回只在渲染 World 之內，模擬 World 不動，K.3-6 不受影響。`FrameReceiptBuffer` 沒選：render 裡的 buffer 多指 GPU 的緩衝，同組的名字是「Render＋它是什麼」（`RenderCommands`、`RenderTextures`）。

1. **SDL-5 改了**（sdl 頁）：後端可以寫 render 定義的一個 Resource，只記「這一幀實際做成的事」。`GPUSubmit` 多一個 `ResMut<RenderFrameReceipt>`，其餘照舊只讀。
2. **收據的功能**（`RenderTextures.hpp` 的註解寫同一句）：後端每幀寫、資料側讀完就清的緩衝，記這一幀實際畫了的 render target 與實際套用的大小，一個 target 一筆（同一個 target 畫兩次記一次；同一幀改兩次大小記後一個）。
3. **同一幀讀**：後端在 Submit 寫，`render_world` 的 Cleanup（同一輪、Submit 之後）`Apply` 再清空。這對正確性有關係：下一幀的抽取（`ExtractCameras` 看 `HasPicture`）要看到這一幀的結果；若到下一幀才讀，下一幀的判斷會用上上一幀的畫面。
4. **後端什麼時候記**（`GPUDevice.cpp`）：建好 target 的貼圖時記大小（SDL 拒絕的不記：資料側下一幀再要求，直到套用；後端每次都再試、每次都計 `refusedAsks`）；pass 畫過的 target 在 command buffer 交給 GPU 之後才記（交不出去時後端自己那份「有畫面」也拿掉，兩份一致）。上傳失敗的那一幀不錄任何 pass（既有的做法），所以沒有畫過的；拿不到 command buffer 時什麼都沒套用、什麼都不記。
5. **從外面驗證**：三種失敗在後端那一側都引發不了，不加 Plugin 的測試專用鉤子就做不到（只為測試開的入口也是產品的一部分，不加）。(1)「SDL 拒絕大小」：試過比裝置最大的 2D 貼圖還寬的 target——Lavapipe 報 `maxImageDimension2D` 16384，65536×1 照樣建成（`refusedAsks` 0、沒有錯誤訊息，Linux 主機 `4860574e`）；SDL 的驗證只對 cube 貼圖查 2D 的大小，而且整段只在 debug mode 跑（`SDL_gpu.c` 的 `SDL_CreateGPUTexture`：`if (device->debug_mode)` 之內，`MAX_2D_DIMENSION` 只用在 cube 與 cube array）；超過上限是 Vulkan 的未定義行為，靠記憶體不夠來拒絕要真的吃掉記憶體。(2)「上傳失敗」只在一幀超過 4 GiB、或 SDL 映射不了傳輸緩衝時發生；(3)「交 command buffer 中途失敗」只在驅動拒絕時發生。這三種收據的資料側反應用 headless 的替身測（`[rd-receipt-failed-*]`、`[rd-size-asked-until-applied]`、`[re-receipt-*]`），後端那一側只有審查。
6. **沒有後端就沒有畫面**：只有 `render_world` 的產品（工具、headless 測試）沒人寫收據，target 永遠沒有畫面、大小每幀再要求；不更新的相機每幀都畫。這是「沒畫成就沒有畫面」本身，不是例外。headless 的測試用一個「全部做成」的替身寫收據（`tests/common/render/Receipts.hpp`）。
7. **沒有需要例外的地方**。留著的已知缺口（14.11 之前就有，設計審查 Note-1）：拿不到 command buffer 的那一幀，這一幀的建立要求（`TextureCreate`、`TextureTargetCreate`）被 Cleanup 清掉，後端不知道那個 target；之後它的大小要求每幀被拒、計數〔target 的部分由第 14.14 節第 4 點修掉〕。收據只管「做成的事」，沒有記「要求有沒有被收下」；要收下的要求也進收據是另一個改動，不在這一批（RC-A2-9）。

**新 RC**：
- **RC-A2-9**：拿不到 command buffer、或整幀沒套用要求的情形在實機出現 → 收據加上「收下的要求」，沒收下的建立要求留到下一幀（資料側的要求變成送到收下為止）。

### 14.14 第 14.13 節的修訂：設計審查與純淨 Code Review 之後（2026-11-28）

審查兩份（`build/evidence/v8-arch-gyo2-render-a2/design-review-receipt.zh-Hant.md`、`pure-code-review-receipt.zh-Hant.md`，不在 git）。使用者的 RP-3 一句「讀的 target 必須這一幀寫過或明示沿用，兩者皆非就斷言」與 SDL-5 (a) 不變；改的是機制（逐項在 dev_log）：

1. **要了新的大小，舊的套用就不算數**（設計 B-1）：後端照新大小重建前先放掉舊貼圖（被拒時就沒有貼圖），所以資料側在大小變了的那一刻拿掉 `applied`（同 Bevy 有新版本時先拿掉舊的，`bevy_render/src/render_asset.rs:449-452`）。否則「拉大被拒、拉回原來的大小」時資料側以為舊的還在、不再要求。
2. **後端的畫面也是「交給 GPU 了才算」**（設計 S-1、純淨 M1）：pass 畫過的 target 先記在這一幀的帳上（`FrameDraws`，`plugins/sdl_gpu/src/FrameDraws.hpp`，不含 SDL），交出去之後才在後端那一份與收據記成有畫面；交不出去時兩份都不動（沒交出去，貼圖上還是交出去前的內容）。第 14.13 節第 4 點的「兩份一致」從此在所有情形成立。
3. **程式的事實與 GPU 的事實分開**（純淨 H1；AGENTS 第 1 節第 9 條：Assert 只給程式的誤り）。比過的兩個方向：
   - (i)「沒有確認過畫面就強制重畫」：不更新的相機本來就這樣（沒有畫面就畫）；但 inactive 的相機（作者關掉的）不能替它畫，作者自己的 System 放的沿用也沒有相機可以重畫——只用 (i) 解不了，GPU 的失敗仍會在之後的幀變成斷言。
   - (ii) **採用**：RP-3 判的是 `RenderCommands` 對資料側紀錄的錯。資料側在一幀結束時記下這一幀的 pass 畫了哪些 target（`RenderTextures::WasDrawn`：程式畫過它、在它現在的大小），沿用一張程式畫過的 target 就算寫過；**GPU 有沒有真的拿到那一幀**是後端的實況：後端那裡沒有畫面（這一幀也沒畫）的 target 被取樣時，跳過那個 draw、計 `skippedDraws`（同 B-1 的前例「深度大小不同 → 跳過、計數」，也同「取樣沒有 GPU 貼圖的 → 跳過、計數」）。收據的畫面（`HasPicture`）只用來決定「能畫的相機要不要重畫」：不更新的相機的 target 沒有確認過的畫面就再畫（(i) 留在它原本的位置）。
   - inactive 的相機：它的 target 只要程式畫過就被沿用（`camera_render` 的沿用看 `WasDrawn`），GPU 沒拿到那一幀時取樣它的 draw 被跳過、計數；作者再把相機打開，它就畫。不需要例外：每張 target 的判斷仍是「它的相機這一幀都不畫 → 沿用」，「畫過」用程式的事實、「要不要重畫」用 GPU 的事實。
4. **大小沒套用的 target 整個再要求**（純淨 M2 的一部分）：資料側對「要了大小、收據沒有」的 target，下一幀先送它的建立（`TextureTargetCreate`）再送大小；後端對已經有的 target 再建立什麼都不做（id 不重給）。拿不到 command buffer 而丟掉的建立就這樣補回來，SDL-5 的「沒套用就每幀再要求，直到套用」對 target 成立。和既有的「大小送到套用為止」是同一個機制，只是把建立一起送。`TextureCreate`／`TextureUpdate`／mesh 的要求不在這一批改（仍是送出就清，拿不到 command buffer 的那一幀會丟；RC-A2-9）。收據加上「拒絕＋原因」、作者自選重試策略是擴大範圍，不做（Note：`RenderFrameReceipt` 只記做成的事，「沒記」同時是沒有後端、這一幀失敗、SDL 拒絕三種；SDL 拒絕的大小每幀再試、每幀計數）。
5. **一幀結束只有一個入口**（純淨 M4）：`RenderTextures::EndFrame(commands, receipt)`（同 `RenderImages::EndFrame`、`RenderModelMeshes::EndFrame`）：記下程式畫了什麼、讀收據、清掉這一幀的要求、排下一幀的要求，順序在裡面；`Apply`、`ClearPending` 變成私有。`render_world` 的 Cleanup 與所有測試都走它；收據由 Cleanup 在之後清空。
6. **headless 的後端替身共用**（純淨 M3）：`tests/common/render/Receipts.hpp` 的 `AllDoneBackend`（掛在 Submit stage、寫「全部做成」的收據的 System，`AddAllDoneBackend` 掛上）；要畫成的 headless 測試明確選用它。`WorldUiTests`、object_connect 的 `RuntimeTests`、object_fps_pvp 的 `ClientTests` 在 Submit 掛的替身沒有寫收據：它們不建 render target（`CreateTarget`、`RenderTargets`、`TargetUpdate` 都沒有用到），收據只管 target，所以不受影響，不改。
7. **命名**（設計 N-3、純淨 L2）：收據的寫入改成動詞 `RecordDrawn`／`RecordApplied`。

**新 RC**：
- **RC-A2-10**：作者要對被拒的大小降級、放棄或退避 → 收據加上「拒絕＋原因」，重試策略交作者選（和 RC-A2-9 一起）。

## 15. A3 小宣告：GPU 除錯與計時（`v8-arch-gyo2-render-a3`）

2026-11-28。主會話在 A2 之後交 A3（與 A4 並行，各在自己的工作樹）。Opus／high（下段：除錯資訊；**不改資料形式**——`RenderCommands`、`CameraPasses` 的形狀不動）。小宣告寫完直接實作（主會話的指示：不等核准）。

讀的版本：本分支 `859258d6`（A2 與審查修正，PR #370 的 head）；Bevy `6a911653f`；Godot `94fc09c`；SDL 3.4.0（建置抓下來的 `_deps/sdl3-src`）。

**使用者的決定**（第 12 節 Q1 (a)，原話「全部照推薦」）：每個 pass 加除錯標記（RenderDoc／Xcode／PIX 擷取時看每個 pass 的 GPU 時間）＋Engine 報每個 pass 的 CPU 時間與整幀的 GPU 時間（fence）；每個 pass 的 GPU 時間等 SDL 加 timestamp query（RC-RP5）。不選：(b) adapter 寫三份原生 timestamp；(c) 每個 pass 各等一個 fence（串行化）。

### 15.1 現況（程式，A3 前）與查到的事

- **沒有任何計時與標記**：`sdl_gpu` 的 adapter 每個 pass 錄一個（或幾個）render pass（`GPUDevice.cpp` 的 `RecordPasses`），不呼叫 `SDL_PushGPUDebugGroup`／`SDL_InsertGPUDebugLabel`。整幀的時間只有 `sdl_gpu.budget` 從外面量 `Capture` 的牆上時間（render 頁第 2 節「幀時間的預算」）。`Submit` 用 `SDL_SubmitGPUCommandBuffer`（沒有 fence）；`Capture` 用 `SDL_SubmitGPUCommandBufferAndAcquireFence` 並等它（讀回要等）。
- **pass 沒有名字**：`RenderPass` 是 `variant<Pass2D, Pass3D, PassFullscreen, PassDepth>`（`RenderCommands.hpp:248`），沒有標籤欄位；`CameraPasses` 的 phase 與相機在 `ComposePasses` 之後就攤平成一個列表。
- **〔源〕SDL 3.4.0**：
  - 標記：`SDL_InsertGPUDebugLabel`、`SDL_PushGPUDebugGroup`、`SDL_PopGPUDebugGroup`（`SDL_gpu.h:2959,2989,3007`），掛在 command buffer 上；在 render pass 之中 push 的群組在 Metal 會變成那個原生 pass 的群組，要在同一個 pass 裡 pop（`:2977-2980`）。各後端：Vulkan 只在 loader 有 `VK_EXT_debug_utils` 時呼叫 `vkCmdBeginDebugUtilsLabelEXT`，沒有就什麼都不做（`src/gpu/vulkan/SDL_gpu_vulkan.c:5577-5605`；那個擴充是「optional」，`:11127`；RenderDoc 的層會提供它）；**D3D12 要 `WinPixEventRuntime.dll`**：建裝置時 `SDL_LoadObject`，沒有就印一次警告、之後 push／pop 什麼都不做（`src/gpu/d3d12/SDL_gpu_d3d12.c:94,2165-2201,8862-8881`）——**不加這個依賴**：放不放那個 DLL 是發版與開發者機器的事，沒有它畫面照常、只是 PIX 裡沒有群組名；Metal 在沒有 encoder 時 push 到 command buffer 本身（`src/gpu/metal/SDL_gpu_metal.m:1315-1349`）。在 debug mode 下只多一個「command buffer 還沒送出」的檢查（`src/gpu/SDL_gpu.c:1466-1523`）。
  - fence：`SDL_SubmitGPUCommandBufferAndAcquireFence`、`SDL_WaitForGPUFences`、`SDL_QueryGPUFence`（不阻塞）、`SDL_ReleaseGPUFence`（`SDL_gpu.h:4356,4414,4431,4447`）；Vulkan 的 fence 就是那個 command buffer 的 `inFlightFence`，送出的路徑和不拿 fence 的一樣（`SDL_gpu_vulkan.c:10574-10583`），查詢是 `vkGetFenceStatus`（`:9596-9614`）。fence 只說「做完了沒」，**不帶時刻**。一次可以有幾幀在 GPU 上：預設 2（`SDL_gpu.h:4142`）。
  - **沒有 timestamp query**（第 4.7 節）。
- **〔源〕Bevy**：`RenderDiagnosticsPlugin`（`bevy_render/src/diagnostic/mod.rs:64`）。pass 的名字是寫 pass 的程式自己給的常數：`main_opaque_pass_3d` 同時是 wgpu render pass 的 `label`（擷取工具裡看到的名字）和計時的 span（`bevy_core_pipeline/src/core_3d/main_opaque_pass_3d_node.rs:68,75,112`）。span 的 CPU 時間是開始與結束時的 `Instant::now()`（`diagnostic/internal.rs:459-482`），GPU 時間是 span 兩端寫的 timestamp（`:573-640`）；沒有 timestamp 的平台（Metal、WebGPU）**只記 CPU 時間**（`mod.rs:60-62`）。結果是**幾幀之後**才拿得到：送出的幀排在 `submitted_frames`，每幀開頭不阻塞地看哪些已經讀得回來（`internal.rs:88-101`）。路徑是 `render/<span>/elapsed_cpu`、`elapsed_gpu`（`:515-521`），進 `DiagnosticsStore`（`mod.rs:727`）。
- **〔源〕Godot**：`capture_timestamp(name)` 同時記 CPU 的 tick 與 GPU 的 timestamp（`servers/rendering/rendering_device.cpp:8971-8984`）；結果在那一格 frame 再被用到、先等它的 fence 之後才讀（`_begin_frame`，`:8305-8308,8345-8351`），所以晚 `get_frame_delay()` 幀（`rendering_device.h:1931-1935,1946`）。除錯標記是 `draw_command_begin_label`／`end_label`（`:1963-1965`）。viewport 的 `measure_render_time` 用兩個 timestamp 給整個 viewport 的 CPU 與 GPU 時間（`servers/rendering/rendering_server.h:627-629`；`renderer_viewport.cpp:342-345,1609,1616`）。

### 15.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| 擷取工具裡每個 pass 有名字 | **〔Engine〕** | GPU 命令只在 `sdl_gpu` 的 adapter 錄；作者伸不進去（RD-1） |
| 每個 pass 錄製花的 CPU 時間 | **〔Engine〕** | 同上：錄製在 adapter 裡 |
| 整幀的 GPU 時間 | **〔Engine〕** | fence 在 adapter 裡；作者拿不到 command buffer |
| 拿這些數字做什麼（平均、上限、畫在畫面上、降畫質） | **〔作者〕** | 只告訴外面發生了什麼（`errors-inform-not-prescribe`）；Engine 不平滑、不判預算 |
| pass 的語意名字（「太陽的 cascade 2」） | **〔作者〕**，但資料裡沒有地方放 | 不改資料形式（A3 是下段）；名字從 pass 在資料裡的位置推（第 15.3 節第 1 點），語意名字是 RC-A3-1 |

### 15.3 設計（卡片判）

1. **pass 的名字從資料推出、和 `RenderCommands::passes` 一一對應**：`PassLabel(pass, index)`（`plugins/sdl_gpu/src/PassLabels.hpp`，不含 SDL）＝「`#<index> <種類>[ <shader>] -> main`」或「`-> target <id>`」。種類是 variant 的型別名（`Pass2D`、`Pass3D`、`PassFullscreen`、`PassDepth`），全畫面 pass 多帶 shader 的名字（第 14.3 節第 6 點：它就是 shader 的識別）。index 讓名字唯一、而且就是「第幾個 pass」，所以「名字對到哪個 pass」不用另外查表。例：`#0 PassDepth -> target 3`、`#1 Pass3D -> main`、`#2 PassFullscreen test_invert.frag -> target 5`。
2. **除錯群組**：adapter 錄每個有目標的 pass 時，在 render pass 之外 `SDL_PushGPUDebugGroup(cmd, 名字)`、錄完 `SDL_PopGPUDebugGroup`（一個 pass 可能錄成幾個 render pass——例如沒有深度可用時的空 pass——都在同一個群組裡；在 pass 之外 push／pop，所以 Metal 上是 command buffer 的群組，`SDL_gpu.h:2977-2980`）。每幀計數（`FrameTiming::debugGroups`），測試只驗次數（擷取工具裡的樣子 CI 看不到）。copy pass（上傳）與「沒有 pass 時清主目標」那一個不加群組（不是 `RenderCommands` 的 pass）。**一律開**：不看 debug mode（Bevy 的 pass label 也一律給；沒有擷取工具時 Vulkan 不做事、D3D12 沒有 DLL 時不做事）。
3. **每個 pass 的 CPU 時間**：adapter 錄那個 pass 前後的 `std::chrono::steady_clock`（Bevy 的 `Instant::now()`，`internal.rs:459-482`）——是**錄製**（編碼命令）的時間，不含產生那個 pass 的 System（那是 Kernel 的事）。沒有目標的 pass（沒有對應、或這一幀上傳失敗、什麼都不錄）`recorded == false`、時間 0。
4. **整幀的 GPU 時間（fence）**：每一幀（`Submit` 與 `Capture`）都用 `SDL_SubmitGPUCommandBufferAndAcquireFence` 送出，記下送出的時刻；之後**不阻塞**地查（`SDL_QueryGPUFence`）：`Submit` 的開頭、拿到 swapchain 之後、`Capture` 等完 fence 之後。看到 signaled 時記「送出到看到做完」的時間，放掉 fence。**這是上界**：fence 沒有時刻，所以它含排在前面的幀的 GPU 工作與「多久之後才去看」。`Capture` 本來就等它的 fence（讀回要等），所以那一幀的值是「送出到等完」；畫到視窗的幀是下一次 `Submit` 才看，粒度是一幀（GPU 跟得上時 ≈ 幀間隔；GPU 落後時是兩、三幀）。**不串行化 GPU**（(c) 被拒）：pass 之間不插 fence，`Submit` 也不等自己的 fence（等了會讓 CPU 和 GPU 不能重疊，那是另一種串行化）。每個 pass 的 GPU 時間要 timestamp：RC-RP5；那之前看擷取工具（第 2 點的群組名）。
5. **報到哪裡**：`SDLGPUStatus`（Product 的 buffer，同其他計數）多兩個：`LastFrameTiming()`（最近錄的一幀：`frame` 號碼、每個 pass 的 `PassTiming{name, recorded, cpu}`、`debugGroups`）與 `LastFrameSeenDone()`（`optional<FrameSeenDone{frame, after, within}>`：最近看到做完的一幀，在交出後 `after` 之後、`within` 之內看到做完；沒有看到過時沒有值；第 15.9 節改名）。幀的號碼是裝置錄過的幀數（`Submit` 與 `Capture` 都算，從 1 起），兩者用它對得上。只印、不判（同 `sdl_gpu.budget`）。**不寫進渲染 World**：SDL-5 只讓後端寫收據（使用者 2026-11-27 的決定），計時不是「這一幀做成的事」，不為它改 SDL-5。adapter 的介面（`src/GPUDevice.hpp`）多兩個同名的 getter；`Submit`／`Capture` 的簽名不變（A4 同時在改測試的呼叫）。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| pass 的名字是寫 pass 的程式給的常數（`main_opaque_pass_3d_node.rs:68,75`） | 從 pass 在 `RenderCommands` 的位置、種類、目標推出 | GYO 的 pass 是資料（RD-1），錄的是 `sdl_gpu`；A3 不改資料形式，資料裡沒有名字 | 一個純函式；語意名字 RC-A3-1 |
| 每個 span 的 GPU 時間（timestamp，Vulkan／DX12），Metal 只有 CPU | 每個 pass 只有 CPU 時間；整幀一個 GPU 時間的上界（fence） | SDL_GPU 3.4 沒有 timestamp（使用者 Q1 (a)） | fence 的帳（一個小列表），RC-RP5 換掉 |
| 結果進 `DiagnosticsStore`（有歷史、平滑） | 只有最近一幀，在 `SDLGPUStatus` | 平均、歷史是作者的事（第 15.2 節）；GYO 沒有共通的 diagnostics 設施 | 無 |
| 結果幾幀之後到（`internal.rs:88-101`） | 同（`Submit` 的 GPU 時間下一幀才知道） | 同一個理由：不等 GPU | 無 |
| 選用：`RenderDiagnosticsPlugin` 要自己加（`mod.rs:60-64`）；Godot 的 `measure_render_time` 要 viewport 開（`rendering_server.h:627-629`） | 一律開（修訂 15.8，設計審查 N5） | 成本是每個 pass 讀兩次時鐘、寫一次名字（緩衝重用）、推彈一個群組，每幀一個 fence；沒有擷取工具時群組不做事；AGENTS §1.10 既定值方便。開關等量到成本再加（RC-A3-3） | 無 |

**別家對照**：Godot 的 `capture_timestamp` 是作者指名的點（不是每個 pass），結果晚 `get_frame_delay()` 幀；viewport 的 `measure_render_time` 是整個 viewport 一個值——和這裡的「整幀一個值」同一個粒度，只是它有 timestamp。

### 15.4 判定（合併前）

- **T1**（cpu，`sdl_gpu.passlabels`）：四種 pass 的名字帶 index、種類、目標（主目標或 target id）、全畫面 pass 的 shader；同一幀裡的名字兩兩不同；`TimingOf` 每個 pass 一格、順序同 `passes`、名字是 `PassLabel`、都還沒錄。
- **T2**（gpu，`sdl_gpu.timing`）：`Capture` 一幀（主目標上的 2D pass、一個沒有對應的 pass、主目標上的 3D pass）之後，`LastFrameTiming()` 每個 pass 一格、名字＝`PassLabel(passes[i], i)`；有目標的 `recorded` 且 CPU 時間 > 0，沒有對應的沒錄、時間 0；`debugGroups`＝錄的 pass 數；第二次 `Capture` 的 `frame` 多 1。
- **T3**（gpu，`sdl_gpu.timing`）：`Capture` 之後 `LastFrameSeenDone()` 有值、`frame` 是同一幀、`0 < within ≤ wall`、`after` 是 0（`Capture` 等完才看，第一次看就做完了）（只印數值）。區間的兩端由 cpu 的 `sdl_gpu.framesinflight` 用排好的時刻驗（第 15.9 節）。
- **T4**（gpu，`sdl_gpu.frames`，會開視窗：L1 跑，這張卡不跑）：`SDLGPUStatus::LastFrameTiming()` 的格數等於最後一幀的 pass 數；`LastFrameSeenDone()` 有值時是已錄的幀、`after < within`（視窗上不等 GPU，沒有值不算錯，第 15.8 節第 10 點）。
- **T5**：既有測試照過（`sdl_gpu.*`、`render.*`）；第 15.5 節的突變全部 killed（會開視窗的除外，寫明）。

**既有測試的改動**：沒有改判斷；`sdl_gpu.frames` 只加 T4 的檢查。

**和第 5.1 節驗收的對應**（修訂 15.8，設計審查 S4）：第 5.1 節寫「cpu：每個 pass 的名字與 CPU 時間出現在 `SDLGPUStatus`」。名字在 cpu 驗（T1，純函式）；**CPU 時間要有裝置才量得到（錄製的時間），所以移到 gpu 驗**（T2，經 `GPUDevice`）；`SDLGPUStatus` 的轉送只在會開視窗的 T4（`sdl_gpu.frames`，L1 的 Linux 在 Xvfb＋Lavapipe 跑 `-L gpu`；這張卡沒跑）。

### 15.5 測試與突變

- 測試：新 `plugins/sdl_gpu/tests/TimingTests.cpp`：`sdl_gpu pass labels:`（ctest `sdl_gpu.passlabels`，label `cpu`）、`sdl_gpu timing:`（ctest `sdl_gpu.timing`，label `gpu`，`-s` 印出每個 pass 的 CPU 時間與整幀的上界）。
- 突變：新 `tests/common/render/gpu_debug_mutations.json`（T1～T4 各個獨立可錯的判斷；id 與數量見 dev_log，沒加的與理由在檔案的 `description`）。這一批不改 Design Invariants 的條文（下段），所以「條文數×5」是 0；每個突變的 `guards` 指本節的判定，`what` 寫它抓到、別的抓不到的錯（README 基準 3）。
- 既有突變（D184）：find 落在本批改過的程式裡的（`GPUDevice.cpp` 的 `RecordPasses`、`DrawFrame`、`Submit`、`Capture`、`~State`；`SDLGPUPlugin.cpp` 的 `SDLGPUStatus`）重跑；被改過的測試殺的（`sdl_gpu.frames` 的 `gp-frames-*`，會開視窗）不跑、寫明。

### 15.6 RC

- **RC-A3-1**：作者要擷取工具裡的語意名字（「cascade 2」「bloom 降採樣 3」），而位置推的名字不夠用 → pass 加一個可選的標籤（資料形式的改動，上段；Bevy 的 pass label）。`PassLabel` 那時先用標籤。
- **RC-A3-2**：整幀的上界太粗（要分辨 GPU 落後一幀還是兩幀以內的數字，或畫到視窗的幀要精確值）而 SDL 還沒有 timestamp（RC-RP5）→ 另一條執行緒等 fence 並記時刻（SDL-4 要先確認 `SDL_WaitForGPUFences` 能不能在主執行緒以外呼叫〔未確認〕）。
- RC-RP5 照舊：SDL_GPU 加了 timestamp query → 每個 pass 的 GPU 時間，群組的兩端寫 timestamp（Bevy 的 `pass_span`）。

### 15.7 不做

每個 pass 的 GPU 時間（RC-RP5）；adapter 直接呼叫原生 timestamp（Q1 (b)）；每個 pass 一個 fence（Q1 (c)）；歷史、平均、預算判定（作者的事）；`WinPixEventRuntime` 的依賴；draw 層級的標記（`SDL_InsertGPUDebugLabel`：沒有消費者，要時加）；把計時寫進渲染 World（SDL-5）；Object_PvP 的整體幀時間量測（重 GPU 量測，先問使用者）。

### 15.8 第 15 節的修訂：設計審查與純淨 Code Review 之後（2026-11-28）

審查兩份（主 checkout `build/evidence/v8-arch-gyo2-render-a3/design-review-a3.zh-Hant.md`、`pure-code-review-a3.zh-Hant.md`，不在 git）：設計審查（Opus／high）Blocker 0、Should 4、Nit 6、Note 6；純淨 Code Review（Fable／high）高 1、中 7、低 8。逐項的處理與理由在 dev_log。使用者的 Q1 (a) 不變。

**等使用者決定、這一輪不動**（主會話交使用者；**已決定 (ii)，第 15.9 節**）：設計 S1＝純淨 H1——畫到視窗的幀，整幀 GPU 時間的上界實際上約等於「多久之後才去看」（GPU 跟得上時≈這一幀剩下的 CPU 時間，落後時≈VSync 間隔的倍數），而型別叫 `GPUFrameTime`、getter 叫 `LastGPUFrameTime`，會被讀成「GPU 花了多久」。Q1 (a) 的前提「fence 給得出整幀的 GPU 時間」只在 `Capture`（等自己的 fence）成立。選項：(i) 照現狀明講；(ii) 照實際意思改名；(iii) 提前 RC-A3-2（另一條執行緒等 fence，和 SDL-4「`GPUDevice` 每個進入點斷言主執行緒」衝突）。和它綁在一起的改名、區間欄位（純淨 H1 的建議 1）都等決定。

改了的：

1. **T3 判「從哪一刻算起」**（設計 S2）：`Capture` 前後量牆上時間 `wall`，判 `0 < atMost ≤ wall`（第 15.9 節起叫 `within`）、各 pass 的 CPU 時間和 ≤ `wall`（兩端都在 `Capture` 之內，所以是從外面判的上界，不是寫死的數字）。突變 `tm-gpu-from-epoch`、`tm-cpu-from-epoch`。
2. **種類的名字由 render 給、窮舉**（設計 S3、純淨 M4）：`render` 的 `PassKindName(pass)`（`RenderCommands.hpp`，`TargetOf` 旁，`Overloaded` 的窮舉 visitor：多一個 pass 種類時編譯失敗）；`PassLabel` 只排版。這是加一個純函式，不改資料形式；和 A4 的 `RenderCommands.hpp` 改動不相鄰。
3. **CPU 驗收的對應**（設計 S4）：第 15.4 節補一段。
4. **名字與帳本重用**（純淨 M1 的一半）：`BeginTiming(timing, frame, commands)` 在上一幀的 `FrameTiming` 上寫（`resize`、名字 `assign` 進既有的字串），每幀不重新配置。**開關不加**（理由在 15.3 的偏離表；RC-A3-3）。
5. **時間型別**（純淨 M7 的一半）：`PassTiming::cpu`、`GPUFrameTime::atMost`（第 15.9 節起 `FrameSeenDone::within`）改成 `Engine::Time::Duration`，adapter 讀 `Engine::Time::Now()`（engine 的時間基準；`sdl_gpu` 多連 `GYO::Time`）。**時鐘不注入**：T3 的 `wall` 上界從外面就驗得到起點，注入要在 `GPUDevice::Create` 多一個只給測試的接縫，而且精確值會綁住「讀幾次時鐘」。
6. **getter 回值**（純淨 M3、設計 N3）：`LastFrameTiming()` 從參考改成 `std::optional<FrameTiming>`（複本；第一幀之前、沒有裝置時沒有值），和 `LastGPUFrameTime()` 同一種表示「沒有」；`Shutdown` 之後不懸空。
7. **帳本明確傳遞**（設計 N4、純淨 M2、L2、L4）：`BeginFrame`（編號＋`BeginTiming`）與看 fence 移到 `Submit`／`Capture`；`DrawFrame`／`RecordPasses` 收 `FrameTiming&`，`RecordPasses` 斷言「每個 pass 一格」（程式的誤り）；交給 GPU 收成一個函式 `Hand`（取時刻、帶 fence 送出、`Commit`、記帳），`Submit` 與 `Capture` 共用。上傳失敗那條路傳一份空的帳。
8. **看 fence 的迴圈**（純淨 L3）：`erase_if` 的有副作用的述詞改成明寫的迴圈。
9. **註解**（設計 N1、N6、純淨 L1、L6）：`recorded == false` 也包括跳過的幀；拿不到 command buffer 的幀不錄、`LastFrameTiming` 停在前一幀（看 `frame`）；`cpu` 是錄製那段的牆上時間（Bevy 的 `elapsed_cpu` 同義）；查不到的 fence 留到裝置結束。
10. **T4 不要求視窗上一定看到做完的幀**（純淨 M7 的另一半）：視窗上不等 GPU，「到最後一幀為止看到某一幀做完」邏輯上不保證；只在有值時判它是已錄的幀。確定的情況由 `Capture` 的 T3 驗。

**不改的**（理由在 dev_log）：`PassTiming` 改放結構化的事實（純淨 M5：名字就是擷取工具裡的群組名，種類與目標在同一個位置的 `RenderCommands` 裡）；拿掉 `debugGroups`（純淨 M6、設計 N2：第 5.1 節的驗收是「只驗呼叫次數」，它是除錯標記在擷取工具之外唯一看得到的事實；計數是 `DebugGroup` 自己數的，只刪 `SDL_PushGPUDebugGroup` 一行的錯只有擷取工具看得到）；交出之後才編號（純淨 L1：帳本描述的是錄的幀，交不出去的那一幀照樣錄過）；整幀的錄製合計（純淨 L7：第 5.1 節要的是每個 pass）；`inFlight` 的上限（純淨 L8、設計 N6：裝置壞了時送出也失敗，不再加 fence）；診斷關掉時走沒有 fence 的送出（純淨 L5：隨開關）。

**新 RC**：
- **RC-A3-3**：量到診斷（名字、時鐘、群組、fence）成為幀時間的可見部分，或有作者要在發版關掉 → `sdl_gpu` 加一個開關（預設開，AGENTS §1.10），關掉時不推群組、不量、用沒有 fence 的送出。

### 15.9 修訂 2：看到做完的幀照實際意思改名（使用者的決定，2026-11-28）

**使用者的決定**（HANDOFF `v8-arch-gyo2-render-a3-s1`，經主會話轉 side chat）：原話「照建議」，選第 15.8 節的 (ii)：`GPUFrameTime`／`LastGPUFrameTime` 照實際意思改名，表示「第幾幀、在多久之內畫完」的上界；純淨審查 H1 建議的區間欄位一起做；RC-A3-2 留著。
**比過的**：(i) 名字不改、只寫清楚——名字仍會被讀成「GPU 花了多久」；(iii) 提前做 RC-A3-2——和 SDL-4（`GPUDevice` 只能在主執行緒呼叫）衝突，SDL 能不能在別的執行緒等 fence 也還沒確認。
**理由**：畫到視窗的幀，這個值大約等於「多久之後才去看」，不是 GPU 的執行時間；名字要說出量到的是什麼。精確的 GPU 時間等 SDL 有 timestamp（RC-RP5），或量到有需求時再做。

**定的名字**（卡片判，照同組 API 的寫法：`FrameTiming`↔`LastFrameTiming()`，型別名＝getter 去掉 `Last`）：
- 型別 `FrameSeenDone{frame, after, within}`：第 `frame` 幀在交出後 `after` 之後、`within` 之內被看到做完。`within` 是看到做完的那一次看（原 `atMost`，使用者例子的 `within`）；`after` 是**上一次看到還沒做完**的那一次看（H1 建議 1 的下界；沒有任何一次看到還沒做完時是 0）。兩個都是「從交出算起的長度」，和 `PassTiming::cpu` 同樣用 `Engine::Time::Duration`。
- getter `SDLGPUStatus::LastFrameSeenDone()`、`GPUDevice::LastFrameSeenDone()`。
- 沒用 `GPUFrameDone`：同組的 `FrameTiming` 沒有 `GPU` 前綴；「Seen」是這個值的本質（看到的時刻，不是做完的時刻）。沒用 H1 的 `atLeast`／`atMost`：使用者的例子是 `within`，下界配 `after` 讀成「在 after 之後、within 之內」。

**機制**：fence 的帳從 adapter 拆成不含 SDL 的 `FramesInFlight<Fence>`（`plugins/sdl_gpu/src/FramesInFlight.hpp`；同 `FrameDraws` 的先例）：`Hand(frame, fence, 時刻)`、`Look(現在, isDone, release)`（沒做完的記下「上一次看到還沒做完」、做完的給出區間並放掉 fence、留最新的一幀）、`Clear(release)`（裝置結束）。adapter 給 `SDL_QueryGPUFence`／`SDL_ReleaseGPUFence`。這樣區間的兩端不用 GPU 也不用視窗就能用排好的時刻驗（cpu 的 `sdl_gpu.framesinflight`）；看的時機（`Submit` 的兩次、`Capture` 等完之後）不變。

**判定**（改／加）：
- T3：`LastFrameSeenDone()` 有值、`frame` 對、`0 < within ≤ wall`、`after == 0`（`Capture` 等完才看）。
- **T6**（cpu，`sdl_gpu.framesinflight`）：排好的時刻下，第 1 幀在 0 交出、4 沒做完、12 做完 → `{1, 4 ms, 12 ms}`；第 2 幀在 10 交出、12 沒做完、20 做完 → `{2, 2 ms, 10 ms}`；同一次看到兩幀做完時留最新的；做完的 fence 放掉一次；`Clear` 放掉還在飛的。
- T4：有值時 `after < within`。

**突變**：這是改名批（D184：只跑 find／expect 受影響的）；新加一個 `tm-seen-after-dropped`，因為下界是新的行為、沒有別的突變守它（dev_log）。`tm-gpu-older-kept`、`tm-gpu-time-zero` 跟著帳搬到 `FramesInFlight.hpp`、改用 cpu 的案例；`tm-hand-not-tracked` 的 find 改成 `FramesInFlight::Hand` 的呼叫。

**RC**：RC-A3-2 照舊（另一條執行緒等 fence，要先確認 SDL 的執行緒限制與 SDL-4）；RC-RP5 照舊。

## 16. A4 小宣告：HDR 與 tonemapping（`v8-arch-gyo2-render-a4`）

2026-11-28。主會話交 A4（Opus／high；上段：公開介面＝相機的元件 `Hdr`、`Tonemapping`、`Exposure`；顏色的路徑＝`RenderTargetFormat::Rgba16Float` 與線性 target 上 `Color8` 的意思）。小宣告寫完直接實作（主會話的指示：不等核准）。第 15 節留給同時進行的 A3。

讀的版本：本分支基底 `859258d6`（PR #370 的 head）；Bevy `6a911653f`；Godot `94fc09c`；SDL 3.4.0。

### 16.1 現況（程式，A4 前）與查到的事

- **程式**：沒有 `Hdr`、tonemapping、exposure（`git grep`）；render target 的格式只有 `Rgba8Unorm`、`Depth`（`RenderTextures.hpp`）；後端的清除色一律 bytes／255（`GPUDevice.cpp` 的 `StartColour`）；3D 只有 unlit，照 bytes 算（`mesh3d.frag.hlsl`）。
- **PvP**：`games/object_fps_pvp` 沒有 exposure／gamma 的程式。盤點表 R2b 列寫「後處理（exposure／gamma）」（`porting-inventory.zh-Hant.md:82`）；master 的需求是「以 EV 為單位的 exposure、1＝不變的 gamma 調整」（`origin/master:engine/render/include/engine/render/RenderTypes.hpp:158-164`，只當需求的出處，不參考算法與數值）。這條線不改 PvP 的程式（第 5.1 節末）。
- **〔源〕Bevy**：
  - `Hdr`（`bevy_camera/src/components.rs:91`）opt-in；有它時中間圖是 `Rgba16Float`（`bevy_render/src/camera.rs:793-807` `main_texture_format`）。
  - `Tonemapping`（`bevy_render/src/view/mod.rs:291`，預設 `TonyMcMapface` `:332`）十個值；`TonyMcMapface`、`AgX`、`BlenderFilmic` 要 3D LUT（`bevy_core_pipeline/src/tonemapping/mod.rs:56-84` 以 `include_bytes!` 嵌 KTX2、feature `tonemapping_luts`；沒有 feature 時取樣回洋紅，`tonemapping.wesl:30-31`）。曲線 `tonemapping.wesl:39-301`；`tone_mapping`（`:373-428`）：先 `max(in, 0)`、`ColorGrading` 的 exposure（stops）、曲線、`post_saturation`。
  - 預設的歷史：加入這些選項的 #7594（`912fb5886`，2023-02）預設是 `ReinhardLuminance`（「Bevy's existing tonemapping」），之後才改成 `TonyMcMapface`。
  - `Exposure{ev100}`（`bevy_camera/src/camera.rs:236`；預設 `BLENDER` 9.7；`exposure() = exp2(-ev100) / 1.2`，`:278-280`）乘在**打光**上（`bevy_pbr/src/render/pbr_functions.wesl:832,850,901`）；unlit 不乘（`pbr.wesl:83-86`）；tonemapping pass 不讀它。
  - `TONEMAP_IN_SHADER`（`bevy_pbr/src/render/mesh.rs:488-496`、`:3108`）：不帶 Hdr 的相機在材質 shader 裡 tonemap（`pbr_functions.wesl:996-997`），由 `tonemaps_in_shader`（`bevy_render/src/camera.rs:776-790`）決定：`tonemapping_enabled && !hdr && (shares_target || (!TonemappingPass && 合成空間是 Linear 或沒有 && 目標是視窗))`——不在 shader 裡 tonemap 時，不帶 Hdr 的相機也跑 tonemapping pass、中間圖也是 `Rgba16Float`（`main_texture_format` 的 `tonemapping_pass_runs`，`:793-807`；例：畫到 Image 的相機），共用目標的相機反而在 shader 裡（修訂：設計 N5，給 B4）；unlit 也走這一步（`pbr.wesl:83-92`）。
  - 中間圖照相機的目標共用（`main_texture_key = (target, format, msaa)`，`view/mod.rs:1385-1386`）；清除色轉成中間圖的空間（`:1442-1450`）；有清除色的相機清整張、`ClearColorConfig::None` 的畫在前一台上面（`view/composition.rs:4-6`）；後面的相機在輸出上 alpha 混合（`upscaling/mod.rs:70-78`）；後處理要讀寫同一張圖時兩張互換（`post_process_write`，`view/mod.rs:1043`）。
- **〔源〕Godot**：`ENV_TONE_MAPPER_LINEAR／REINHARD／FILMIC／ACES／AGX`（`servers/rendering/rendering_server_enums.h:686-691`），預設 linear（`scene/resources/environment.h:116`）；tonemap pass 一個 shader、以 uniform 分支選曲線（`servers/rendering/renderer_rd/shaders/effects/tonemap.glsl:246-262`），exposure 是 tonemap pass 裡的線性倍率（`:864-870`，預設 1，`environment.h:117`），輸出不是 sRGB 格式時在 shader 裡 `linear_to_srgb`（`:230-233`、`:918`）。
- **〔源〕SDL_GPU**：`R16G16B16A16_FLOAT`（`SDL_gpu.h:797`）；格式支援照 A1 在 `MakeTexture` 一處查。

### 16.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| HDR 的中間圖、tonemapping pass 接在相機的 phase 上 | **〔Engine〕** | target 與合成由 Engine 排；作者伸不進合成與後端 |
| 曲線 | **〔Engine〕**給預設、**〔作者〕**選 | RP-1：規則可換；作者自己的曲線等 B2 的遊戲 shader |
| `Color8` 在線性 target 上的意思（清除色、unlit 的輸出） | **〔Engine〕** | 後端與內建 shader 的事 |
| exposure 的值、哪個模式開 `Hdr`、玩家的亮度（gamma）設定 | **〔作者〕** | 遊戲的資料；PvP 卡照模式配置接 |

### 16.3 設計（卡片判）

1. **元件**（render 的；`world_render` 登記；雜湊不寫，同 `TargetUpdate`）：`Hdr`（標記）、`Tonemapping{method}`（沒有元件＝預設）、`Exposure{ev100}`（預設 9.7、`Scale()`＝`exp2(-ev100) / 1.2`，同 Bevy）。`Hdr` 只看 `Camera3d`：2D 的 pass 照 bytes 混合（RP-4；總宣告第 8 節「2D 的後處理另議」）。
2. **曲線**：`None`（不做曲線、只 clamp；Bevy 的 bypass）、`Reinhard`、`ReinhardLuminance`、`AcesFitted`、`SomewhatBoringDisplayTransform`、`KhronosPbrNeutral`——Bevy 不需要 LUT 的全部。`Linear` 不做：A4 沒有 `ColorGrading`，它和 `None` 畫出一樣的東西；D1 加 `ColorGrading` 時一起加（加值）。`ReinhardLuminance` 在黑色（亮度 0）回黑：Bevy 的式子在那裡是 0÷0。
3. **預設曲線＝`None`**（修訂 2，使用者 2026-11-28 定，第 16.9 節；原本卡片判 `ReinhardLuminance`）：**偏離 Bevy 的預設、同 Godot**。Godot 的預設 tonemapper 是 linear（`scene/resources/environment.h:116`，`TONE_MAPPER_LINEAR`；linear 不做曲線，`servers/rendering/renderer_rd/shaders/effects/tonemap.glsl:246-248`）；Bevy 的預設是 `TonyMcMapface`（`bevy_render/src/view/mod.rs:332`），因為它預設就有 PBR 打光。**衝突點**：同一個開了 Hdr、亮部超過 1 的場景，Bevy 的預設會壓亮部，GYO 的預設截在 1；沒開 Hdr、或亮部不超過 1 時兩邊一樣（unlit 的 bytes 經 `None` 等於原值）。**膠水**：無（作者放 `Tonemapping` 選曲線；B4 加打光時要不要改預設交使用者，RC-A4-7）。Bevy 的 LUT 曲線仍不做（RC-A4-1）。
4. **`Exposure` 在 A4 只抽出、不畫**：`ExtractedCamera::exposure`（`Scale()`）。照 Bevy 乘在打光上（B4 的 `StandardMaterial`）；unlit 與 tonemapping pass 不乘。所以 A4 的像素不受 `Exposure` 影響。PvP 盤點的「exposure／gamma」（master 的「EV 的整體曝光＋gamma 調整」）在 Bevy 是 `ColorGrading`（global 的 exposure（stops）、各 section 的 gamma，`tonemapping.wesl:313-371`），歸 D1；A4 的「gamma」是線性到 sRGB 的編碼（第 6 點）。
5. **HDR 的中間圖**（Bevy 的 main texture）：`camera_render` 的新 System `ExtractHdr`（extract，`ExtractCameras` 之後）抽每台相機的 `Tonemapping`、`Exposure`，並為這一幀**要畫的** Hdr 3D 相機，**依它的目標**（主目標或 render target）共用一張 `Rgba16Float`、`Nearest`、`FollowTarget{那個目標}` 的 render target——渲染 World 自己 `CreateTarget`，`HdrTargets` 記（`SyncHdrTargets`；Bevy 的 `main_texture_key`）。這一幀沒有 Hdr 相機要畫的目標，它的那張放掉。`ExtractedCamera::hdr` 是那張的 id；`SceneTarget()`（`hdr`，否則 `target`）是 `Prepass`～`PostProcess` 畫的地方：`Queue3d` 畫在它上面。共用的理由：viewmodel 相機（`ClearColorConfig::None`、`Camera3dDepth{false}`）要畫在世界相機的畫面與深度上（深度是每張 target 一張，A1）。
6. **合成**（`ComposePasses`）的 Hdr 相機：
   - 目標：只有「目標上第一個相機」照舊清整個目標（黑邊）；不是第一個的不畫 viewport 的清除（tonemapping 會取代那一塊）。
   - 中間圖：這一幀**第一個**用它的相機、或**帶清除色**的相機，清整張（清除色；沒有清除色時透明黑）——Bevy `composition.rs:4-6`；第一個「畫在前面的相機上面」的相機，這一幀前面沒有相機。所以中間圖每一幀都在 tonemapping 讀它之前寫過：RP-3 成立，中間圖不進 `retained`。
   - phase：`Prepass` → `Opaque` → `Transparent` → `PostProcess` → **tonemapping pass** → `Overlay`。tonemapping pass＝`PassFullscreen{target＝相機的目標, viewport＝相機的 viewport, shader＝"tonemapping.frag", inputs＝{中間圖}, parameters＝曲線}`（`TonemappingPass`）。§4.4 的「相機的最後一個 phase」照 Bevy 讀成 `PostProcess` 的最後（Bevy 的 tonemapping 在 `PostProcess`、UI 在它之後）：`Overlay`（UI）在輸出上照 bytes 畫（RP-4）。每台 Hdr 相機各 tonemap 一次（同 Bevy：每台相機的 graph 各跑 tonemapping）。
7. **顏色的路徑**：
   - `RenderTargetFormat::Rgba16Float`：線性的光，超過 1 的值保留。**`TextureFormat`（CPU 像素）不加**：`TextureDesc` 的像素一律 4 bytes（浮點像素的圖片是 C3 的天空的事）。**sRGB 的 render target 不做**（A1 留下的「sRGB target 的語意」）：編碼在 tonemapping 的 shader 裡（同 Godot 輸出不是 sRGB 格式時）；Bevy 的輸出是 sRGB 格式、由硬體編碼，GYO 的輸出是 UNORM（RP-4），所以不需要 sRGB 的 target。
   - `Color8` 是 sRGB 編碼的 bytes。畫在線性 target 上：**清除色**由後端解碼成線性（Bevy `view/mod.rs:1442-1450`）；**unlit 3D** 用 `mesh3d_linear.frag`：照 bytes 算（貼圖×實例的顏色，同 8-bit 的目標）再解碼——所以 Hdr＋`None` 的 unlit 像素和不帶 Hdr 的一樣（±1）；**2D 的 shader** 照舊寫 bytes／255（2D 照 bytes 混合，RP-4；2D 的管線不畫在線性 target）。後端照 pipeline 的目標格式選 unlit 的 fragment shader（3D pipeline 的鍵本來就有格式，A2）。
   - tonemapping pass 的輸出：曲線 → clamp 0～1 → sRGB 編碼（精確的分段式，不是 2.2 次方）→ UNORM bytes；alpha 照中間圖。這一步是 A4 的「gamma」。
8. **`TONEMAP_IN_SHADER` 與「不帶 Hdr 的像素和現在一樣」**：兩條同時成立（主會話列的例子之一：TONEMAP_IN_SHADER 留到 B1／B4 的材質）。第 4.4 節的這一句接在「打光必須在線性空間，所以：」之下：它說的是在線性空間打光的材質（B4 的 `StandardMaterial`），那時它的 shader include 同一份 `Tonemapping.hlsli`，以相機的曲線 tonemap＋編碼。A4 唯一的 3D 材質 unlit 照 bytes 算（顯示用的值、本來就是編碼過的，沒有線性的光可以 tonemap），不帶 Hdr 時不 tonemap——`sdl_gpu.pass3d` 原樣通過。**偏離 Bevy**：Bevy 的 unlit 也 tonemap（不帶 Hdr 時在材質 shader 裡、帶 Hdr 時在 pass 裡）；GYO 的 unlit 不帶 Hdr 時不 tonemap，帶 Hdr 時照 Bevy 經 pass（`None` 時和不帶 Hdr 一樣）。衝突點：同一個 unlit 場景，Bevy 打開或關掉 Hdr 看起來一樣（都 tonemap）；GYO 打開 Hdr 時照作者選的曲線，預設 `None` 下也和不帶 Hdr 一樣（修訂 2）。膠水：無。**使用者 2026-11-28 定為這個分法（U1＝(c) Godot 式，第 16.9 節）。**
9. **shader**：`render/shaders/` 加 `tonemapping.frag.hlsl`、`mesh3d_linear.frag.hlsl`、`Tonemapping.hlsli`（曲線；B4 的材質也 include）、`Color.hlsli`（sRGB 的轉換）；C++ 那一側是 `Tonemapping.hpp`（同樣的式子，CPU 參考值）與 `ShaderAbi.hpp`（RD-4）。`sdl_gpu` 的 CMake 多兩行 `--shader`，嵌進 Plugin 的表；全畫面 pass 以名字 `tonemapping.frag` 找（`FindEmbeddedShader`；第 14.3 節第 6 點：B1 的 `ShaderId` 之前照舊）。**曲線一個 shader、以參數分支**（Godot 的做法；Bevy 是 shader def，每條曲線一個 pipeline）：曲線不多、分支是 uniform 的，不必每條曲線編一份。參數＝一個 float4，lane 0＝`Tonemapping::Method` 的值。中間圖在**自己的像素**取樣（`SV_Position` ÷ 中間圖的大小，`Nearest`）：中間圖和目標一樣大，tonemapping 只畫 viewport 那一塊（照 viewport 拉伸 uv 會把整張中間圖擠進 viewport）。視窗大小比資料側晚一幀的那一幀（RC-A2-5），兩者大小不同時仍是 1:1（超出中間圖的像素取邊緣，clamp-to-edge），不斷言（修訂：設計 N1）。
10. **TargetUpdate、收據、RP-3**：中間圖每一幀由合成先清（第 6 點），不沿用；它跟著目標的大小（資料側解析；大小變了重建、沒有畫面，第一個畫它的 pass 本來就清）。Hdr 相機在 render target 上 Disabled、等待時不抽 → 中間圖這一幀放掉，目標照 A2 沿用；下一次畫時重建。`FirstUnwrittenRead` 對合成的結果是空的（`[cp-hdr-written-before-read]`、`[re-hdr-rp3]`）。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| 預設 `TonyMcMapface`（3D LUT） | 預設 `None`（同 Godot，修訂 2）；LUT 的三條不做 | 壓不壓亮部是作者的美術規則（使用者 2026-11-28）；LUT 要 3D 貼圖與 KTX2（F1） | 無；RC-A4-1、RC-A4-7 |
| 輸出是 sRGB 格式、硬體編碼；UI 在線性空間混合 | 輸出 UNORM，tonemapping shader 編碼；UI 照 bytes | RP-4（使用者沒有推翻的卡片判，第 12 節） | shader 裡一個函式（同 Godot） |
| 一條曲線一個 pipeline（shader def） | 一個 shader、參數分支 | 名字指 shader（A2）；同 Godot | 無 |
| `Exposure` 乘在打光上 | 同（A4 只抽出） | — | — |
| unlit 也 tonemap | 不帶 Hdr 的 unlit 不 tonemap | unlit 是照 bytes 的路、驗收要像素不變 | 無 |
| 後面的相機在輸出上 alpha 混合（upscaling） | tonemapping 取代 viewport | `PassFullscreen` 不混合（A2）；混合要時改（RC-A4-3） | 無 |

### 16.4 判定（合併前）

- **H1**（cpu，`render.data`）：六條曲線在五個刺激（4.0 的灰、暗色、亮的飽和色、近黑（PBR Neutral 的 toe）、有負值的）上等於 Bevy 的式子（另外以倍精度算的值，容許差 2e-5）；`ReinhardLuminance` 的黑回黑；預設是 `None`（修訂 2）；sRGB 的編碼與解碼是精確的分段式（0.5→187.5、toe、clamp），256 個 byte 解碼再編碼回原值；`Exposure` 的預設與 `Scale()`；`TonemapToBytes`、`TonemappingPass` 的形狀與參數。
- **H2**（cpu，`render.pipeline3d`）：Hdr 相機的 `Pass3D` 畫在中間圖；合成的順序（目標的清除、中間圖的清除、場景、`PostProcess`、tonemapping、`Overlay`）；tonemapping pass 的目標、viewport、shader、輸入、參數；第一個用中間圖的相機清成透明黑、帶清除色的清整張、`None` 的不清、後面的 Hdr 相機不在目標上清 viewport；`FirstUnwrittenRead` 為空。
- **H3**（cpu，`render.extract`）：Hdr 的 3D 相機有中間圖（`Rgba16Float`、`Nearest`、跟著相機的目標）；同一個目標的兩台共用；沒有 `Hdr` 的、2D 相機的沒有；`Tonemapping`、`Exposure` 抽進來（沒有元件＝預設）；下一幀同一張、不再建；沒有 Hdr 相機了就放掉；合成的結果裡兩台的場景都在中間圖、各 tonemap 一次、RP-3 成立。
- **H4**（cpu，`sdl_gpu.shaders`）：`tonemapping.frag`、`mesh3d_linear.frag` 嵌進去、資源數和 `ShaderAbi.hpp` 一致。
- **H5**（gpu，`sdl_gpu.hdr`）：`Rgba16Float` 的中間圖寫 4.0（以及 (4, 1, 0.25)、(0.5, 0.25, 0.125)）→ 六條曲線各自的輸出 byte 和 `TonemapToBytes` 差 ≤ 1（第 5.1 節的驗收）。
- **H6**（gpu）：tonemapping 只畫 viewport、在自己的像素取樣；unlit 的 `Pass3D` 與清除色畫在中間圖、經 `None`，和直接畫在目標上的像素差 ≤ 1。
- **H7**：既有測試照過（`render.*`、`camera.module`、`sdl_gpu.*`，`sdl_gpu.pass3d` 原樣——不帶 Hdr 的像素不變）；第 16.5 節的突變全部 killed。

**容許差**：CPU 2e-5（float 對倍精度，遠小於 1/255）；GPU ±1 byte（`Rgba16Float` 的量化：刺激選 16-bit 浮點能精確表示的值；其他值的相對誤差 ≤ 2⁻¹¹，編碼後 < 0.5 byte；GPU 的 `pow`／`exp` 精度另有 < 0.5 byte 的餘裕）。

### 16.5 測試與突變

- 測試：新 `tests/common/render/TonemappingTests.cpp`（`render.data`）五案；`Pipeline3dTests.cpp`（`render.pipeline3d`）三案；`PipelineWorldTests.cpp`（`render.extract`）一案；`SDLGPUTests.cpp`（`sdl_gpu.shaders`）一案；新 `plugins/sdl_gpu/tests/HdrTests.cpp`：`sdl_gpu hdr:` 三案（ctest `sdl_gpu.hdr`，標籤 `gpu`）；測試的 shader `test_constant.frag.hlsl`（寫參數的 float4）。
- 突變：新 `tests/common/render/hdr_mutations.json`（52 個，H1～H6 各個獨立可錯的判斷；沒加的與理由在檔案的 `description`；全部 killed，dev_log `2026_11_28_gyo2_render_a4_hdr_tonemap`）。
- 既有突變（D184）：find 落在本批改過的程式裡的（`ComposePasses` 的清除、`Queue3d` 的目標、`StartColour` 的清除色、3D pipeline 的 fragment、`SDLTargetFormat`、`ExtractCameras` 周邊）全部重跑；結果記在 dev_log。

### 16.6 RC

- **RC-A4-1**：要 Bevy 的 LUT 曲線（`TonyMcMapface`、`AgX`、`BlenderFilmic`）→ 3D 貼圖與 LUT 的 asset（F1 的 KTX2 之後）。預設曲線的去留另見 RC-A4-7。
- **RC-A4-2**：作者的後處理要讀寫中間圖本身（D1 的 bloom 合回去、DOF）→ 第二張中間圖互換（Bevy 的 `post_process_write`）。
- **RC-A4-3**：後面的相機和 Hdr 相機在同一個目標上重疊、要看到前面相機的畫面（tonemapping 取代了那一塊）→ tonemapping pass 對不是第一個的相機 alpha 混合（Bevy upscaling 的自動混合）。
- **RC-A4-4**：2D 相機要 Hdr → 2D pass 的線性版本（同 `mesh3d_linear`）與 2D 的混合空間（RC-RD 3 的 2D 那一半）。
- **RC-A4-5**：作者要自己的曲線 → B2 的遊戲 shader 之後，`Tonemapping` 加一個指 shader 的值（或作者把 Hdr 相機的 tonemapping 換成自己的全畫面 pass）。

### 16.7 不做

`ColorGrading`、deband dither、bloom（D1）；LUT 的曲線（RC-A4-1）；自動曝光；HDR 顯示器輸出（第 8 節）；2D 相機的 Hdr（RC-A4-4）；PvP 的接法（PvP 卡照模式配置接）；B4 的打光與 `TONEMAP_IN_SHADER` 本身。


### 16.8 修訂 1：設計審查與純淨 Code Review 之後（2026-11-28）

審查兩份（主 checkout `build/evidence/v8-arch-gyo2-render-a4/design-review-a4.zh-Hant.md`、`pure-code-review-a4.zh-Hant.md`，不在 git）：每批的設計審查（Opus／high，Blocker 0、Should 6、Nit 6、Note 8）、純淨 Code Review（Fable／high，高 2、中 7、低 7）。逐項的處理與理由在 dev_log。**等使用者的，這一節不動**（已定，第 16.9 節）：設計 S1／U1（第 4.4 節的 `TONEMAP_IN_SHADER` 涵不涵蓋 unlit）、U2（預設曲線）——主會話交使用者 (a) 第 16.3 節第 8 點的讀法、(b) 照字面（Bevy）、(c) Godot 式（(a) 的分法＋預設 `None`）；綁在一起的預設值與 unlit 的 tonemap 先照第 16.3 節。改了的形狀（第 16.3 節的對應點以這裡為準）：

1. **Hdr 相機的合成和不帶 Hdr 的一致**（純淨 高-1、設計 S3／U5；主會話的指示）：
   - **每台 Hdr 相機一張自己的中間圖**（不再依目標共用）。中間圖每一幀清整張（清除色；沒有時透明黑），tonemapping 把它放到目標的 viewport 上：**目標上第一個相機取代、不是第一個的 alpha 混合**（`PassFullscreen::blend`，照 Bevy 的 upscaling，`bevy_core_pipeline/src/upscaling/mod.rs:70-78`）。所以 Hdr 相機在它沒畫到的地方留著前面相機畫的東西（2D 背景、前一台的 UI），`ClearColorConfig::None` 在 Hdr 下也是疊畫；目標上的清除照不帶 Hdr 的規則（第一個相機清整個目標＝黑邊；之後帶清除色的 Hdr 相機不必清 viewport：它的中間圖是不透明的清除色，混合後就是取代那一塊）。
   - **深度每個目標一張、所有 3D 相機共用**：目標上有 Hdr 相機畫時，渲染 World 為那個目標建一張 `Depth` target，那個目標上的每台 3D 相機（帶不帶 Hdr）的 `Pass3D::depth` 都指它（照 Bevy：`ViewDepthTexture` 以（目標、msaa）為鍵，`bevy_core_pipeline/src/core_3d/mod.rs:699-700`，不分 Hdr）。viewmodel 相機的 `Camera3dDepth{false}` 照樣接著用世界相機的深度。沒有 Hdr 相機的目標照舊用目標自己的深度（像素與資料都不變）。
   - **偏離 Bevy 的一點**：Bevy 的中間圖依目標共用、UI 畫在中間圖裡，後面的相機會把前面相機的畫面（含 UI）再 tonemap 一次（`view/mod.rs:1385`）；GYO 的 UI 照 bytes 畫在目標上（RP-4），共用中間圖時後面相機的 tonemapping 會把前面相機的 UI 整塊蓋掉。所以中間圖每台相機一張。代價：Hdr 相機多時多幾張全尺寸 `Rgba16Float`（RC-RP1）；半透明的 draw 畫在透明的中間圖上再混合時，邊緣比不帶 Hdr 暗（alpha 乘兩次，Bevy 的 upscaling 混合有同樣的事）。
   - `PassFullscreen` 加 `blend`（`BlendMode`，預設 `Opaque`＝取代：A2 的既有行為不變）：上段、最小、照 Bevy（`FullscreenMaterial` 的 blend）；後端的全畫面 pipeline 鍵多一個 blend，沒有特判。
2. **線性 target 上的顏色在一處決定**（純淨 高-2、中-7；設計 N4）：`render` 的 `ColourSpace{Encoded, Linear}`、`ColourSpaceOf(RenderTargetFormat)`、`SampledAsLinear(格式)`（`RenderTextures.hpp`）是唯一的規則：**線性 target 上，每個顏色先換成它代表的光再用、再混合——`Color8`（清除色、2D 頂點色、3D 實例色）與照 bytes 取樣的 texel 解碼，取樣即線性光的 texel（`Rgba8UnormSrgb` 的貼圖、`Rgba16Float` 的 target）照原值（不會解碼兩次）**；bytes 的 target 照舊照 bytes（RP-4）。2D、3D、清除色一致套用。後端照 render 的 `ColourSpaceOf` 選片段 shader：2D 與 3D 各有 `*_linear.frag`（pipeline 的鍵明寫 `ColourSpace`），每個 draw 推一個 uniform（`LinearColourUniform`：這個 draw 的貼圖是不是線性取樣），不再由 adapter 看 SDL 格式推斷。2D 在線性 target 上的語意照 Bevy（sprite 在 HDR 的 main texture 上是線性的光）與 Godot（2D 的 HDR 也是線性）：解碼後在線性空間混合。2D 的管線仍不畫在線性 target（2D 相機的 `Hdr` 不看），這是作者自己的 pass 也一致的規則，不是例外。**unlit 的式子跟著變**：線性 target 上從「照 bytes 乘完再解碼」改成「各自解碼再乘」（Bevy 的 `base_color × texture`，兩者都是線性的光）；白貼圖時兩者一樣（`[gh-unlit-linear]` 照過）。
3. **`Exposure` 拿掉，移到 B4**（設計 S2、純淨 中-6；主會話的指示）：A4 沒有讀它的程式（打光在 B4），留著是沒有作用的公開元件——使用者對模式配置的「空殼刪掉」（HANDOFF `v8-arch-gyo2-mode-config-m1`）。第 5 節的批次樹與 B4 列照實改了一行（寫明是審查後移的）。B4 和第一個讀它的 `StandardMaterial` 一起加、一起有像素測試；式子與預設照第 16.1 節的 Bevy 出處。
4. **Hdr 相機的 `PostProcess` 現在沒有能讀改中間圖的寫法**（設計 S4）：寫中間圖又讀它＝讀寫同一張（後端跳過）；寫目標＝被 tonemapping 蓋住或混合。寫明在 RD-14 與 `CameraPhase::PostProcess` 的註解；**RC-A4-2 改成 D1 的前置工作**（D1 開工時先做兩張互換，Bevy 的 `post_process_write`，`view/mod.rs:1043`），不是「也許會發生」的 RC。成本小的改法（tonemapping 讀 `PostProcess` 的輸出）沒有採用：它要一張相機的第二張圖與「最後一個 `PostProcess` 寫哪裡」的約定，就是互換本身，屬於 D1。
5. **render target 上的 Hdr 相機＋`TargetUpdate`**（設計 S5）：新的 `render.extract` 一案：Disabled 的第一幀畫（帶中間圖、tonemap 到 render target、RP-3 成立）；之後等待時不抽、目標進 `retained`、中間圖放掉且不進 `retained`；`Once` 再畫一次、用重建的中間圖；之後又沿用。
6. **RD-13 拆成三條**（設計 S6）：RD-13 Hdr 相機的 target（每台一張中間圖、每個目標一張共用深度、生命週期、2D 不看）；RD-14 合成與 tonemapping pass（清除、混合、phase 的位置、曲線、預設、`PostProcess` 的限制）；RD-15 顏色空間（`ColourSpace` 的規則）。突變的 `guards` 照新條文指。
7. **其他**（純淨 中-1～中-5、低、設計 Nit；卡片判，逐項在 dev_log）：
   - 合成不再用索引還原 phase：`CameraPhases::Through(PostProcess)`／`After(PostProcess)` 明寫「`PostProcess` 之後」（中-1、N3）。
   - phase 畫在哪裡由 `render` 的 `PhaseTarget(camera, phase)` 一處決定（Hdr 相機 `PostProcess` 以前在中間圖、`Overlay` 在目標），`Queue2d`、`Queue3d`、`ui_render` 都取它（中-2）。
   - `Tonemapping.hpp` 拆掉（中-3）：`Hdr`、`Tonemapping` 回到相機元件所在的 `Drawables.hpp`；`HdrTargets` 到 `RenderTargets.hpp`（和 `TargetTextures` 一起）；`TonemappingPass` 到 `Compose.hpp`；曲線的 CPU 實作只有測試在用，移到測試 `tests/common/render/TonemappingReference.hpp`（`render.data` 對照 Bevy 的值、`sdl_gpu.hdr` 對照 GPU）。
   - sRGB 的轉換用 Math 既有的 `DecodeSrgb`／`EncodeSrgb`（中-4）；HLSL 的 `SrgbToLinear` 也先 clamp，和它一致。
   - 方法的值只有一份：`TonemappingMethods.h`（只有 `#define`，C++ 與 HLSL 都 include），`Tonemapping::Method` 的值取自它（中-5）。
   - `ExtractHdr` 只抽 `Tonemapping` 與 `Hdr` 的 target；名字是常數 `kExtractHdr`；`HdrTargets` 回 `std::optional`（低-1）。透明黑一個常數 `kTransparentBlack`（低-5）；HLSL 的 `GYO_TONEMAP_NONE` 明寫一個 case（低-5）。
   - 文件：第 16.3 節第 9 點「大小不同時照比例取樣」改成「1:1、超出的取邊緣」（N1）；突變的 `guards` 文件名照規則（N2）；第 16.1 節補上 `tonemaps_in_shader` 的完整條件（N5，給 B4）；「`sdl_gpu.pass3d` 原樣通過」照實寫成 Linux 上 11/12（`GPUSubmit` 要視窗，L1 的 Xvfb 跑）（N6）。
   - 沒採用：純淨 低-4（`Load` 代替 `Sample`）：全畫面 pass 的 ABI 是「貼圖＋sampler」一對（A2），`Load` 會讓 sampler 被編譯器拿掉、資源數和 ABI 對不上；中間圖固定 `Nearest`、和目標一樣大，取樣就是那個 texel。低-3（tonemapping shader 不在內建表）：所有嵌入的 shader 由同一次工具呼叫編成同樣的格式，不會缺；釋放的寫法統一是 A3 也碰的地方，不在這批動。低-7（元件不進雜湊）：同既有的相機元件（`Drawables.hpp`），作者的設定、不是被判定的狀態。

**和第 16.3 節不同處（以這裡為準）**：第 5 點（中間圖依目標共用）→ 每台相機一張＋每個目標一張共用深度；第 6 點（中間圖由第一台與帶清除色的清整張、不是第一台的不畫 viewport 清除、tonemapping 一律取代）→ 本節第 1 點；第 7 點（2D 寫 bytes／255、unlit 照 bytes 算再解碼）→ 本節第 2 點；第 4 點（`Exposure`）→ 移到 B4；第 9 點的「照比例取樣」→ 1:1。

**新 RC**：
- **RC-A4-2**（改寫）：D1 的前置工作——Hdr 相機的中間圖兩張互換，`PostProcess` 才能讀改它。
- **RC-A4-6**：Hdr 相機多到中間圖的記憶體成為問題 → 依目標共用中間圖、UI 畫進中間圖（Bevy 的做法，接受 UI 再 tonemap 一次），或依相機的疊層（stack）共用。

### 16.9 修訂 2：U1、U2 的決定（2026-11-28）

**使用者的決定**（主會話轉 side chat，HANDOFF `v8-arch-gyo2-render-a4-u1-u2`）：原話「照建議，CG方向我是新人，需要你來輔助判斷。」

- **U1＝(c) Godot 式**：保留第 16.3 節第 8 點的分法——不帶 Hdr 的 unlit 不 tonemap，帶 Hdr 才經 tonemapping pass；`TONEMAP_IN_SHADER` 給 B4 的打光材質。
- **U2：預設曲線 `ReinhardLuminance` → `None`**（只 clamp 到 0～1）。
- **比過的**：(a) 預設 `ReinhardLuminance`——開 Hdr 時 unlit 變暗（1.0 變 0.5）；(b) 照 Bevy 字面，不帶 Hdr 也在材質 shader 裡 tonemap（`bevy_render/src/camera.rs:776-790`、`bevy_pbr/src/render/pbr.wesl:83-92`）——今天的畫面全部變暗、像素測試要重定。
- **理由**：壓不壓亮部、用哪條曲線，是作者的美術規則，Engine 的預設不替作者決定。選 `None`，開不開 Hdr 預設畫面都一樣、今天的畫面不變。Godot 的預設不壓（`scene/resources/environment.h:116` `TONE_MAPPER_LINEAR`；`tonemap.glsl:246-248` linear 原值返回）；Bevy 預設有曲線，是因為它預設就有 PBR 打光，GYO 到 B4 才有。

**改了的**：`Tonemapping::method` 的預設（`Drawables.hpp`）；第 16.3 節第 3、8 點與偏離表、第 16.4 節 H1；render 頁第 8.2 節與 RD-14。既有的測試沒有依賴預設曲線的像素或期待值（GPU 案與合成案都明寫曲線，`[re-hdr-tonemapping]` 比的是「沒有元件＝`Tonemapping{}`」），所以只有 `[tm-default]` 改成期待 `None`。突變只改 `tm-default-method` 的 find／what（不新增、不刪）。

**突變數**：使用者 2026-11-28 核准（「核准。」，HANDOFF `v8-arch-gyo2-render-a4-mutations`）：修訂 1 之後的 51 個（RD-4、RD-11、RD-13～RD-15，門檻 25）；修訂 2 只改 `tm-default-method` 的 find／what。

**新 RC**：
- **RC-A4-7**：B4 加打光（`StandardMaterial`、`Exposure`）、場景的光常常超過 1 → 預設要不要改成一條壓亮部的曲線交使用者（RC-A4-1 的 LUT 曲線做好時一起看）。

## 17. B1 小宣告：材質（`v8-arch-gyo2-render-b1`）

2026-11-29。使用者同意在 Kernel 通用 Relationship（#387）與 I1 進行的同時並行開渲染 B 段，主會話交 B1（B2～B4 等 B1 之後）。Opus／high（上段：公開介面＝`Mesh3d` 旁的材質元件、`Draw3D`／`Pass3D` 的形狀、`PassFullscreen::shader`；pipeline 的鍵；IN-1 的鍵）。**動工前核准：2026-11-30（第 17.10 節末）。**

讀的版本：gyo2 `d91a831c`（A 段 #370 已合併）；Bevy `6a911653f`；Godot `94fc09c`；SDL 3.4.0（建置抓下來的 `_deps/sdl3-src`）。

**使用者已定、這一批要對進去的**：Q3（第 12 節）PBR `StandardMaterial` 當預設、Blinn-Phong 不內建（B4 做；B1 只做機制與 unlit）；U1＝(c) Godot 式（第 16.9 節：不帶 Hdr 的 unlit 不 tonemap、帶 Hdr 經 tonemapping pass；`TONEMAP_IN_SHADER` 給 B4 的打光材質）；RP-4（2D 不動）；第 5 節第 2 點（材質機制先於光照，PBR 是「第一個內建的光照材質」）。

### 17.1 現況（程式，B1 前）與查到的事

- **沒有材質**：3D 的外觀是 draw 上的兩個欄位——`Draw3D{MeshDraw, texture, blend}`（`engine/modules/render/include/engine/render/RenderCommands.hpp:184-188`）；fragment shader 只有內建 unlit 一組，後端照目標的顏色空間二選一（`plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:503`：`meshFragment`／`meshFragmentLinear`）。shader：`mesh3d.frag.hlsl:4-7`（貼圖×實例色）、`mesh3d_linear.frag.hlsl:6-9`（各自解碼再乘；`LinearColour.hlsli:8-12` 的 uniform 在 b0、space3）。ABI：`ShaderAbi.hpp:55-101`、`:127-144`。
- **pipeline 的鍵**（後端）：`Pipeline3D{colour{format, space, blend}, depthTest, depthWrite, cull}`（`GPUDevice.cpp:169-185`、比對 `:477-479`）。shader 不在鍵裡（只有一組）。
- **instancing 的鍵**（IN-1）：`BatchKey{mesh, texture, blend, depthTest, depthWrite, cull}`（`engine/modules/render/src/Pipeline3d.cpp:23-43`）。
- **來源側**：`Mesh3d{model, mesh, color, image, blend, depthTest, depthWrite, cull, filter}`（`Drawables.hpp:197-211`）；`ExtractMeshes3d` 經 `RenderImages::Use` 把 `image` 換成 `TextureId`，圖還沒好就不畫（`engine/modules/mesh_render/src/MeshRenderModule.cpp:89-92`）。模型檔的 `Material{baseColor, baseColorImage}` 是資料（`engine/modules/model/include/engine/model/ModelData.hpp:66-77`），PvP 的 `MeshOf` 讀了填 `Mesh3d::image`／`color`（`games/object_fps_pvp/src/client/ClientWorld.cpp:793-823`）。
- **全畫面 pass 以名字指 shader**：`PassFullscreen::shader` 是 `std::string`（`RenderCommands.hpp:229-233`，註解寫「B1 換成 id」）；後端 `FindShader` 找內建表或測試的 `more`（`GPUDevice.cpp:531`）；tonemapping pass 以名字組（`engine/modules/render/src/Compose.cpp:93`）。RC-A2-3 指定 B1／B2 換成 `ShaderId`。
- **讀的宣告**：`ReadsOf` 取 `Draw3D::texture`（`engine/modules/render/src/Render.cpp:58`），後端「取樣自己的目標」也看它（`GPUDevice.cpp:1299`）。
- **〔源〕SDL_GPU 3.4.0 沒有 bind group 物件**：每個 stage 4 個 uniform slot，push 的值在 command buffer 裡一直有效，「uniform 適合少量資料，一次超過一兩個矩陣就該用 storage buffer」（`SDL_gpu.h:294-297,305-307`）；貼圖每個 draw 綁（`SDL_BindGPUFragmentSamplers`，`:3440`；`SDL_PushGPUFragmentUniformData`，`:3180`）。
- **〔源〕Bevy**：
  - `Material` trait（`crates/bevy_pbr/src/material.rs:148`）：`vertex_shader`／`fragment_shader`（`:151,157`，`ShaderRef::Default`＝內建的 mesh shader）、`alpha_mode`（`:163`）、`depth_bias`（`:179`）、`specialize`（`:283`）；材質的資料經 `AsBindGroup`（uniform、貼圖、sampler；`bind_group_data()` 回 specialization 用的 `Data`，`crates/bevy_render/src/render_resource/bind_group.rs:512,578`）。`StandardMaterial` 也是這個 trait 的一個實作（`pbr_material.rs:1428`），cull 在材質上（`cull_mode`，`:681`），**unlit 是它的一個旗標**（`unlit`，`:687`）。
  - `MaterialPlugin<M>`（`material.rs:428`）：每個材質型別一個 plugin，登記 `MeshMaterial3d<M>`、extract（`extract_mesh_materials::<M>`，`:753`）與 specialize 用的資源（`build`，`:443-490`）。`MeshMaterial3d<M>(Handle<M>)` 是和 `Mesh3d` 分開的元件（`mesh_material.rs:41`）；預設 handle 是洋紅色的 `StandardMaterial`（`lib.rs:259-268`）。
  - **pipeline specialization 的鍵**：`MaterialPipelineKey{mesh_key, bind_group_data}`（`material.rs:493-496`）；`mesh_key` 是 `MeshPipelineKey`（bit 旗標：`TONEMAP_IN_SHADER`、HDR、MSAA、混合…，`render/mesh.rs:3100-3147`）；混合由 `alpha_mode_pipeline_key` 進鍵（`material.rs:692`）；`MaterialPipelineSpecializer::specialize` 換上材質的 shader 與 bind group layout（`:512-560`）。`StandardMaterialKey`（`pbr_material.rs:1268`）就是 `StandardMaterial` 的 `Data`。
  - **合批**：不透明的 batch set 要同一個 pipeline、draw function、**材質 bind group**（`Opaque3dBatchSetKey`，`crates/bevy_core_pipeline/src/core_3d/mod.rs:197-207`），bin 以網格分（`Opaque3dBinKey`，`:232`）；`MeshBatchSetCompareData` 也比材質 bind group（`render/mesh.rs:2891-2899`）。`NoAutomaticBatching`（`crates/bevy_render/src/batching/mod.rs:24`）給要每實體資料的自訂 draw。
  - 擴充內建材質：`ExtendedMaterial<B, E>`＋`MaterialExtension`（`extended_material.rs:31,151`）。
- **〔源〕Godot**：
  - 伺服器層是資料：`shader_create`、`material_create`、`material_set_shader`、`material_set_param`（`servers/rendering/rendering_server.h:167,183,186,188`）——材質＝shader＋具名參數。`ShaderMaterial` 就是這一層（`scene/resources/material.h:95`、`set_shader_parameter` `:126`）；`BaseMaterial3D`／`StandardMaterial3D`（`:140,913`）是**內建的型別，自己產生 shader 碼**（`material.cpp:659` 的 `_update_shader`、`:753` 起寫 `render_mode`）再以參數設進那一層。
  - 混合、cull、深度寫入是 shader 的 `render_mode`（`material.cpp:754,793`；`renderer_rd/forward_clustered/scene_shader_forward_clustered.h:235-238,274`），也就是材質的一部分；pipeline 的鍵＝頂點格式、framebuffer 格式、cull、版本、specialization（`scene_shader_forward_clustered.h:193-215`）。
  - 材質參數的 uniform buffer 有線性與 sRGB 兩份，照目標選（`servers/rendering/renderer_rd/storage_rd/material_storage.h:121`）——同一個材質在不同顏色空間的目標上要不同的值，Godot 在資料那一側處理。
  - 網格的材質：surface 的材質（模型帶的）＋`material_override`／`set_surface_override_material`（`scene/3d/visual_instance_3d.h:125,181`、`mesh_instance_3d.h:98`）。
  - shading mode 的 unshaded 是 `BaseMaterial3D` 的一個值（`material.h:203`），和 Bevy 的 `unlit` 旗標同一類。

### 17.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| shader 怎麼接上 pipeline（鍵、頂點輸入、顏色目標、variant 的選法）、參數與貼圖怎麼綁 | **〔Engine〕** | 作者伸不進 `sdl_gpu`（RD-1）；pipeline 由後端建 |
| shader 的 id、材質進 instancing 的鍵 | **〔Engine〕** | `RenderCommands` 要是純資料（RD-3 的做法）；合批在 `Queue3d` |
| 內建的 unlit 材質（現在的畫面） | **〔Engine〕給預設、〔作者〕可換** | RP-1、AGENTS §1.10：作者用同一個機制換成自己的材質 |
| 材質的參數值、哪個網格用哪個材質、遊戲自己的 fragment shader | **〔作者〕** | 遊戲的資料（第 4.2 節）；遊戲 shader 的編譯與 asset 是 B2 |
| 模型檔的 `Material` → 材質 | **〔作者〕**（現在） | 第 4.5 節：先由作者轉；要自動轉時是 model 那一側的事 |

### 17.3 設計（卡片判；照第 17.10 節的建議 A／A 寫）

**例子**：PvP 的牆用模型帶的貼圖（現在的路，不改）；命中的地方要一塊會閃的面板——作者寫 `MeshMaterial3d{Material3d{shader＝"panel_flash"（B2 的遊戲 shader；B1 的測試用 `more`）, parameters＝{閃的顏色, 時間}, textures＝{面板圖}, blend＝Alpha}}`，每幀改 `parameters` 裡的時間。兩塊參數相同的面板合成一個 draw；參數不同就是兩個 draw。帶 Hdr 的相機畫它時用 `panel_flash_linear`，不帶的用 `panel_flash`。

1. **兩層，同 Godot 的伺服器層／場景層**：
   - **渲染側（`render`，資料，RD-1）**：`ShaderId`（資料側配）；`Pass3D::materials`（這個 pass 用到的材質，一份一個）；`Draw3D` 的 `texture` 換成 `material`（`Pass3D::materials` 的索引）。後端只讀這些。
   - **來源側（`render` 的元件，`world_render` 登記）**：`Material3d`（材質的值）與 `MeshMaterial3d`（Bevy 同名，指一個 `Material3d`）。內建的 unlit 是一個 `Material3d` 的值（第 5 點）。
2. **`ShaderId` 與 `RenderShaders`**（渲染 World 的 Resource，`render_world` 登記；同 `RenderTextures` 的形狀，RD-3）：`Named(name)` 給「後端帶著的這個名字的 shader」一個 id——從 1 起、不重用，同一個名字同一個 id；`ShaderId{}`（0）是「沒有」。`NameOf(id)`。新的 World 是新的一張（id 從 1 重新配；後端的 shader 與 pipeline 以名字找，不以 id 留，所以換 World 不會指錯）。後端在 `GPUSubmit` 讀它（SDL-5：只讀）。B1 只有名字（內建表與測試的 `more`）；B2 加「由 `ShaderData` asset 建」的入口，id 空間不變。
3. **材質的形狀**：
   - `Material3d{shader, parameters, textures, blend, depthTest, depthWrite, cull}`：`shader`＝`MaterialShader{encoded, linear}`，兩個 fragment shader 的名字——**畫在 bytes 目標上的**與**畫在線性目標上的**（`ColourSpace`，RD-15）；空字串＝沒有那一種，畫在那種目標上時那個 draw 跳過、計數。`parameters`：fragment uniform 的 bytes（float4 lane、16 的倍數，同 `PassFullscreen::parameters`）；`textures`：`MaterialTexture{ImageRef image, TextureFilter filter}` 的列表，照順序在 sampler slot 0、1、…；`depthWrite` 沒給時同 `Mesh3d`（不透明寫、半透明不寫）。
   - **variant 以顏色空間分**（Bevy 的 specialization 在離線那一側）：Bevy 照 `MeshPipelineKey` 在執行時加 shader def 編出變體（`mesh.rs:3108` 的 `TONEMAP_IN_SHADER` 等）；gyo2 的 shader 離線編（第 4.6 節），變體是另一個編好的檔。B1 只有一個軸：目標的 `ColourSpace`。這個軸也正好是 B4 的需要：打光材質在 bytes 目標上要在 shader 裡 tonemap＋編碼（`TONEMAP_IN_SHADER`），在線性目標上寫線性的光——兩個 variant。要第二個軸（MSAA、prepass、蒙皮）時加（RC-B1-1）。
   - vertex shader 是內建的 `mesh3d.vert`（Bevy 的 `ShaderRef::Default`）；材質換 vertex shader 是 RC-B1-2（voxel_map 的頂點壓縮會要它，第 8 節）。
4. **ABI**（RD-4；`ShaderAbi.hpp`＋`Mesh3D.hlsli`）：材質的 fragment shader 接 `Mesh3DVarying`（uv、實例色）；貼圖與 sampler 在 space2、照 `textures` 的順序；**參數在 fragment uniform slot 0**（b0、space3），沒有參數的 shader 不宣告。線性 variant 另外接 Engine 的 `LinearColourUniform`，**在材質的參數之後的那一個 slot**（沒有參數的材質＝slot 0：內建 unlit 的 ABI 不變；有參數＝slot 1）；它的 lane `i` 是「貼圖 `i` 取樣即線性的光」（A4 的 lane 0 照舊；lane 1～3 原本是 0，現在給貼圖 1～3），所以線性 variant 的材質最多 4 張貼圖（超過是 Programmer Error；RC-B1-3）。資源數的契約（後端斷言，同全畫面 pass）：shader 的 sampler 數＝`textures` 的數目；uniform 數＝（有參數 ? 1 : 0）＋（線性 variant ? 1 : 0）。
5. **內建的 unlit 與 `Mesh3d` 的預設**（照 Godot 的 surface material＋`material_override`；AGENTS §1.10）：
   - `UnlitMaterial(image, filter, blend, depthTest, depthWrite, cull)` 回一個 `Material3d`：shader `{mesh3d.frag, mesh3d_linear.frag}`、沒有參數、一張貼圖。
   - **沒有 `MeshMaterial3d` 的 `Mesh3d`** 畫 `UnlitMaterial(mesh.image, mesh.filter, mesh.blend, mesh.depthTest, mesh.depthWrite, mesh.cull)`——就是現在的畫面，PvP 的程式不改。**有 `MeshMaterial3d` 時**，`Mesh3d` 的 `image`、`filter`、`blend`、`depthTest`、`depthWrite`、`cull` 不用（`model`、`mesh`、`color` 照用）。寫在 `Mesh3d` 的註解與 render 頁（一個規則，不是兩個來源）。
   - `color` 留在 `Mesh3d`、照舊是**實例**的顏色（`Instance3D::color`，大地圖 S6）：不同顏色的同一個材質仍是一個 draw 的實例（Bevy 的顏色在材質裡，不同顏色＝不同材質＝不併）。材質的 shader 從 `Mesh3DVarying::color` 拿得到它，用不用由 shader 決定。
6. **`MeshMaterial3d`**：`std::shared_ptr<const Material3d>`（作者持有的值；`ModelRef`／`ImageRef` 的先例：gyo2 的 asset 沒有執行期加入）。作者改參數＝換一個新的 `Material3d`（同 `ImageRef` 的 held 圖：新的值是新的材質）。材質檔（asset）與「具名參數」要 shader 的描述檔（第 4.5 節第 3 點），跟 B2 的 `ShaderData` 一起做；B3 的熱重載換的就是那個檔（第 4.6 節）。
7. **抽取與排隊**（`mesh_render`）：
   - `ExtractMeshes3d` 多讀 `MeshMaterial3d`：照第 5 點得到這個網格的 `Material3d`；每張貼圖經 `RenderImages::Use`（同現在），有一張還沒好就不畫（同現在的「圖還沒好」）；shader 名字經 `RenderShaders::Named`。結果是 `ExtractedMaterial{shader ids, parameters, textures 的 TextureId}`，`Extracted3dItems::materials` 一份一個（**以內容去重**：值相同就是同一份，不看來源是哪個指標），`Extracted3dItem::material` 是它的索引。
   - **IN-1 的鍵**：`BatchKey{mesh, material, blend, depthTest, depthWrite, cull}`——`texture` 換成 `material`（材質的內容，含它的貼圖）；pipeline 狀態仍逐項在鍵裡（它們決定 pipeline）。`Queue3d` 把 pass 用到的材質抄進 `Pass3D::materials`（照第一次用到的順序），draw 指它的索引。
   - **以內容、不以身分**（偏離 Bevy，第 17.3 節表）：Bevy 比材質的 bind group（`core_3d/mod.rs:207`），兩個值相同的材質 asset 不併〔修訂 1 更正，第 17.12 節：bindless 時 Bevy 比的是 slab，值不同的材質也可以同一個 draw〕；gyo2 每幀抽的是值，值相同畫出來就一樣，併起來是對的，也不必追蹤身分。代價：每幀比較參數的 bytes（少量；RC-B1-4）。
8. **後端**（`sdl_gpu`）：
   - pipeline 的鍵：`Pipeline3D{fragment, colour{format, blend}, depthTest, depthWrite, cull}`——`fragment` 是照目標的 `ColourSpace` 從材質選出的那一個 shader（取代原本的 `colour.space`：space 決定的就是選哪個 shader）。只寫深度的 pass 照舊沒有 fragment／顏色（`depth.frag`）。
   - 每個 draw：綁材質的貼圖（`SDL_BindGPUFragmentSamplers` 從 slot 0 起）、push 參數（slot 0）、線性 variant push `LinearColourUniform`（參數之後的 slot）；和上一個 draw 相同的就不重綁（同現在的貼圖）。shader 第一次用到時建（同全畫面 pass 的 `fragments`）。
   - **每幀的資料，不留 GPU 物件**（偏離 Bevy 與 Godot：兩家都留材質的 GPU 物件——Bevy 的 `PreparedMaterial`（`material.rs:1551`）、Godot 的 uniform buffer（`material_storage.h:121`））：SDL_GPU 沒有 bind group，參數是 push 的 uniform（`SDL_gpu.h:294-297`），留一份 GPU 物件沒有東西可省；也同 gyo2 的實例資料每幀重寫（render 頁第 8.3 節）。參數大到 uniform 不適合時改 storage buffer 並留住（RC-B1-5）。
   - 沒有那個名字的 shader、沒有那種 variant、資源數對不上以外的失敗（SDL 拒絕 pipeline）：draw 跳過、計 `skippedDraws`（同全畫面 pass）。資源數對不上是 Programmer Error（第 4 點）。
9. **`PassFullscreen::shader` 換成 `ShaderId`**（RC-A2-3 的前一半）：tonemapping pass 由 `ComposePasses` 經 `RenderShaders::Named("tonemapping.frag")` 拿 id（`ComposeCameraPasses` 多一個 `ResMut<RenderShaders>`）；後端 `NameOf` 之後照舊找內建表或 `more`。`GPUDevice::Create` 的 `more` 照舊（B2 改成 `ShaderData` 的路或拿掉，RC-A2-3 的後一半）。
10. **`ReadsOf`** 取 draw 的材質的全部貼圖（白貼圖不算）；後端「取樣自己的目標」看材質的每張貼圖（RP-3、A2 的規則不變，只是讀的來源換了）。
11. **RC-IN1 的解法**（第 10 節：「自訂 shader 要每實體 uniform 時的 `NoAutomaticBatching`」）：**不觸發**。材質的參數就是材質的 uniform；要每個實體不同的值，就給不同的材質（內容不同、IN-1 的鍵不同、不併），不需要關掉合批。`NoAutomaticBatching` 只在 shader 要讀 draw 以外的每實體資料（例：讀實例編號去查 storage buffer）時才需要——B1 沒有那種入口。RC-IN1 留著、條件改寫成那一句。〔修訂 1 補上大量實體各自帶值時的條件，第 17.12 節〕

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| `Material` trait＋每型別一個 `MaterialPlugin<M>`、`MeshMaterial3d<M>` | 一個資料形狀 `Material3d`＋`MeshMaterial3d`；內建材質是產生 `Material3d` 的函式（Godot 的 `BaseMaterial3D` → `ShaderMaterial` 那一層） | 第 17.10 節 Q-B1-2（使用者已定 A：GYO 的遊戲內容走資料，B2 的材質檔與 B3 的熱重載直接讀寫這份資料）。**刻意的分歧**：代價是參數的排法沒有編譯時的型別檢查（Bevy 由 `AsBindGroup` 從型別推出），要靠 shader 端的描述——B1 只有 bytes 與大小，描述檔在 B2（RC-B1-6） | 內建材質各一個函式；沒有每型別的登記 |
| 混合、cull 在材質（`alpha_mode`、`cull_mode`） | 同（`Material3d`）；沒有材質的 `Mesh3d` 自己的欄位就是內建 unlit 的設定 | Q-B1-1；PvP 不改 | 一個「沒有材質時」的規則 |
| 沒有 `MeshMaterial3d` 的預設是洋紅色的 `StandardMaterial` | 沒有 `MeshMaterial3d` 畫 unlit（`Mesh3d` 的 image×color） | 現在的畫面不變（第 5.1 節 B1 的驗收）；`StandardMaterial` 在 B4 | 無 |
| 執行時以鍵加 shader def 編變體 | 離線編好的 variant，以目標的 `ColourSpace` 選 | shader 離線編（第 4.6 節，使用者沒有推翻的卡片判） | 材質帶兩個名字 |
| 留材質的 GPU 物件（bind group）；合批比 bind group（身分） | 每幀的值、push uniform；合批比內容 | SDL_GPU 沒有 bind group（`SDL_gpu.h:294-297`）；同 gyo2 的實例資料 | 每幀比參數 bytes |
| 顏色在材質（`base_color`） | 顏色仍是實例的（`Mesh3d::color`） | 大地圖 S6 的合批：不同顏色同一個 draw | 無 |
| unlit 是 `StandardMaterial` 的旗標（Godot 的 `SHADING_MODE_UNSHADED` 同類） | B1 的 unlit 是自己的一個內建材質 | `StandardMaterial` 是 B4；B4 開工時再交使用者「要不要也帶 unlit 旗標」（glTF 的 `KHR_materials_unlit`，Bevy 讀成 `unlit`，`bevy_gltf/src/loader/mod.rs:1568`） | 無（B4 定） |

**和 Godot 比**：材質＝shader＋參數的資料層、內建材質產生這一層、混合與 cull 屬於材質、模型帶的材質＋override——這四點照 Godot。不同的是參數：Godot 是具名的（`material_set_param`），B1 是 bytes（具名要 shader 的描述檔，B2）；顏色空間：Godot 照目標換參數的值（兩份 uniform buffer），gyo2 換 shader（variant），參數的值不換——線性 variant 自己解碼（同 A4 的 unlit）。

### 17.4 判定（合併前）

- **M1**（cpu，`render.data`）：`RenderShaders` 從 1 起、同名同 id、不重用、`ShaderId{}` 不是任何名字、新表重新配；`ReadsOf` 取材質的全部貼圖（照順序、白貼圖不算）；`UnlitMaterial` 的形狀（兩個 shader 名字、沒有參數、一張貼圖、狀態照給的）。
- **M2**（cpu，`render.pipeline3d`）：兩個只差參數的項目是兩個 draw；值相同、來源不同的兩份材質是一個 draw（以內容）；材質不同但網格與狀態相同的不併；`Pass3D::materials` 一份一個、draw 指對；材質的 blend 決定排序的組（半透明遠到近）；既有 `render.pipeline3d` 的案照第 17.4 節末的改法照過（判斷不變）。
- **M3**（cpu，`render.extract`）：沒有 `MeshMaterial3d` 的 `Mesh3d` 抽成 unlit 材質（`{mesh3d.frag, mesh3d_linear.frag}`、`[image]`、狀態取 `Mesh3d` 的）——合成的結果和 B1 前逐欄相同（除了 `texture` 換成材質）；有 `MeshMaterial3d` 時取材質的 shader、參數、貼圖、狀態，`Mesh3d::image` 不被載入、不用；材質的貼圖有一張還沒好就不畫；tonemapping pass 的 shader 是 `Named("tonemapping.frag")`。
- **M4**（cpu，`sdl_gpu.shaders`）：測試的材質 shader（`test_material_tint.frag`／`_linear.frag`：貼圖×實例色×參數的 float4；`test_material_two.frag`：兩張貼圖相加）資源數和 ABI 一致。
- **M5**（gpu，`sdl_gpu.material`，Lavapipe）：兩個參數不同的材質畫出各自的像素（第 5.1 節的驗收）；兩張貼圖的材質；同一個材質、不同的實例色在一個 draw 裡各自的像素；帶 Hdr 的相機用線性 variant、經 `None` 和不帶 Hdr 的像素差 ≤ 1；材質沒有線性 variant 時在 Hdr 相機上不畫、計一次；後端沒有那個名字時不畫、計一次。
- **M6**（gpu）：沒有材質的 `Mesh3d` 的像素不變——`sdl_gpu.pass3d`、`sdl_gpu.hdr` 原樣通過（只改輸入的型別）。
- **M7**（gpu，`sdl_gpu.phases`、`sdl_gpu.hdr`）：全畫面 pass 以 `ShaderId` 指 shader，像素照舊；id 對到後端沒有的名字時不畫、計一次。
- **M8**：既有測試照過（`render.*`、`camera.module`、`sdl_gpu.*`、`ui.*`、`object_fps_pvp.*`）；第 17.5 節的突變全部 killed。

**既有判定的改動**（§14.4 式；改的是輸入的型別，每一項寫五點）：

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| `[in-texture-apart]`＋突變 `in-key-texture`（`Pipeline3dTests.cpp:160`、`instancing_mutations.json:34`） | 貼圖不同的項目不併成一個 draw | 鍵從「貼圖 id」改成「材質的內容」：貼圖相同、材質其他部分不同的現在也分開（不是放寬，是多分開） | 無 | 貼圖不同 → 材質內容不同，由新的 `[in-material-apart]` 一併守；`in-key-texture` 改成 `in-key-material`（find 落在新的鍵），守同一個性質 | 新舊兩案的期待值相同（兩個 draw） |
| 既有 `render.pipeline3d`、`sdl_gpu.pass3d`、`sdl_gpu.hdr` 裡組 `Draw3D{..., texture}` 的案 | 各自原本的像素與 draw 的形狀 | 無：輸入 `texture = T` 改成 `materials = {Unlit(T)}`、`material = 0`，期待值不動 | 無 | 判斷不變；M6 | 改前改後同一組期待值；diff 只在輸入 |
| P7 的「後端沒有那個 shader 時不畫、計一次」（`[gf-unknown-counted]`，`PhaseTests.cpp:208-214`）與 `[re-*]` 裡 `post.shader = "post"`（`PipelineWorldTests.cpp:711`） | 指一個後端沒有的 shader 的 pass 不畫、計數 | 無：名字改成經 `RenderShaders::Named` 的 id | 無 | M7 | 期待值不動 |
| `ReadsOf` 的 `[rd-pass-reads-*]`（`RenderTests.cpp:271-274`，`render.data`）、RP-3 的 `FirstUnwrittenRead` | draw 的貼圖算「讀」 | 無 | 材質的第 2 張以後的貼圖也算讀（原本沒有這種欄位） | M1 的新案 | 既有案的期待值不動 |

沒有任何既有判定被放寬或刪掉。

### 17.5 測試與突變

- **測試**：`RenderTests.cpp`（`render.data`）三案；`Pipeline3dTests.cpp`（`render.pipeline3d`）三案；`PipelineWorldTests.cpp`（`render.extract`）兩案；`SDLGPUTests.cpp`（`sdl_gpu.shaders`）一案；新 `plugins/sdl_gpu/tests/MaterialTests.cpp`：`sdl_gpu material:` 三案（ctest `sdl_gpu.material`，標籤 `gpu`）；測試的 shader `plugins/sdl_gpu/tests/shaders/test_material_tint.frag.hlsl`、`test_material_tint_linear.frag.hlsl`、`test_material_two.frag.hlsl`（A2 的先例：同一個 shader 工具編成測試執行檔自己的表，經 `more` 給後端）。
- **突變**：新 `tests/common/render/material_mutations.json`。改的條文：新 RD-16、IN-1、RD-4、RD-12，共 4 條，**門檻 20**。預定的 18 個（每個寫出別的抓不到的錯）：`RenderShaders` 同名給新 id／id 重用／從 0 起；`Named` 不記名字（`NameOf` 錯）；unlit 預設的 shader 名字對調；沒有材質時不用 `Mesh3d` 的狀態（取預設）；有材質時仍用 `Mesh3d::image`；材質的貼圖沒好仍畫；去重以指標（值相同不併）；鍵不含材質；鍵不含參數；`Pass3D::materials` 不去重（draw 指錯）；`ReadsOf` 只取第一張貼圖；後端選 variant 不看 `ColourSpace`；後端不 push 參數；`LinearColourUniform` 放在 slot 0（有參數的材質）；lane 1～3 不寫；第二張貼圖綁在 slot 0；pipeline 鍵不含 fragment（兩個材質共用第一個的 pipeline）。超過 20 時先停下報數量與理由（A4 的先例：`hdr_mutations.json` 經使用者核准）。
- **既有突變**（D184）：find 落在本批改過的程式裡的（`Queue3d` 的鍵與 draw、`ExtractMeshes3d`、`Pipeline3DFor`、`RecordPass3D` 的貼圖與 uniform、`ReadsOf`、`TonemappingPass`、`FindShader`）全部重跑；`in-key-texture` 依上表改寫；結果記在 dev_log。

### 17.6 DI 定稿

- **RD-16 材質**（新）：3D 的 draw 以材質畫——材質＝（每個顏色空間一個 fragment shader、參數 bytes、貼圖列表、混合／深度／cull）；渲染側只有每幀的值（`Pass3D::materials`），後端照目標的 `ColourSpace` 選 shader、以 push uniform 給參數、不留材質的 GPU 物件；沒有 `MeshMaterial3d` 的 `Mesh3d` 畫內建 unlit（`Mesh3d` 的 image、filter、blend、深度、cull），有的時候那些欄位不用；shader 以 `RenderShaders` 配的 `ShaderId` 指（資料側配、從 1 起、不重用、同名同 id）。守衛：`render.data`、`render.pipeline3d`、`render.extract`、`sdl_gpu.material`；突變 `material_mutations.json`。
- **IN-1 鍵**（改寫）：只有網格、**材質（內容）**、混合、深度測試、深度寫入、cull 都相同的項目成為同一個 draw 的實例；world 與顏色跟著實例。
- **RD-4**（補）：材質 fragment shader 的 ABI（第 17.3 節第 4 點）。
- **RD-12**（補）：`PassFullscreen::shader` 是 `ShaderId`。
- RP-1 由 RD-16 落實（內建 unlit 與作者的材質走同一個機制）。

### 17.7 RC

- **RC-B1-1**：variant 要第二個軸（MSAA、prepass 的 alpha mask、GPU 蒙皮）→ `MaterialShader` 從「每個顏色空間一個」改成以 variant 鍵查的表（Bevy 的 `MeshPipelineKey` 的離線版）。
- **RC-B1-2**：材質要自己的 vertex shader（voxel_map 的頂點壓縮、風吹的草）→ `Material3d` 加 vertex shader（Bevy 的 `vertex_shader`）。
- **RC-B1-3**：線性 variant 的材質要超過 4 張貼圖 → `LinearColourUniform` 多一個 float4。
- **RC-B1-4**：每幀比較材質的內容成為抽取的主要成本 → 以來源的身分（`MeshMaterial3d` 的指標）先分、內容只在身分不同時比。
- **RC-B1-5**：參數超過 uniform 適合的大小（`SDL_gpu.h:305-307`），或 push 的成本成為主要部分 → storage buffer＋留住材質的 GPU 物件（Bevy 的 `PreparedMaterial`）。
- **RC-IN1**（改寫）：shader 要讀 draw 以外的每實體資料 → `NoAutomaticBatching`（第 17.3 節第 11 點）。
- **RC-B1-6**（Q-B1-2 的代價）：參數的排法和 shader 對不上的錯誤在 B1 只能靠畫面與測試發現（材質是 bytes，沒有 Bevy `AsBindGroup` 那種編譯時檢查）→ shader 端的描述檔（B2，具名參數）在建材質時對名字、型別與大小；若 B2 前就有排錯的事故，提前做描述檔的檢查，不改回型別形狀。
- RC-A2-3：前一半（`ShaderId`）在本批解；後一半（`more` → `ShaderData`）留給 B2。

### 17.8 停止條件

- 實作需要改 Kernel、`camera`，或 object_fps_pvp 的程式（第 5 點的預設路做不到「PvP 不改」）→ 停下回報。
- `sdl_gpu.pass3d`、`sdl_gpu.hdr` 的期待值必須改才能過（沒有材質的畫面變了）→ 停下回報，不改期待值。
- 第 17.4 節的表以外，有既有判定要放寬或刪掉 → 停下，照 §14.4 式寫五點交使用者。
- 突變超過 20 個 → 停下報數量與理由。
- 要做 B2～B4 的事（`ShaderData` asset、材質檔、具名參數、打光、sRGB 貼圖的兩份）才走得通 → 停下回報。
- SDL_GPU 的限制讓第 17.3 節第 4 點（slot 的排法）或第 8 點（每 draw push）做不到 → 停下回報實測與出處。
- 時間超過估計的 1.5 倍（36 h），或單一問題超過 2 小時 → 停下回報（`time-box-and-decision-gate`）。

### 17.9 不做

`ShaderData` asset、遊戲 shader 的建置登記、shader 的描述檔與具名參數、材質檔（B2）；熱重載（B3）；`StandardMaterial`、打光、`Exposure`、`TONEMAP_IN_SHADER`、sRGB 貼圖兩份（B4）；材質的 vertex shader（RC-B1-2）；只寫深度的 pass 的材質（alpha mask 的 prepass、陰影；C1、C4 時看）；2D 的材質（RP-4；2D 的 pass 不動）；模型檔的 `Material` 自動轉成材質（第 4.5 節：model 那一側）；PvP 的接法（PvP 卡照模式配置接）。

### 17.10 交使用者的選項

只列和 Bevy（主參考）不同、要你定的兩題；第 17.3 節表裡其他的偏離是卡片判，可推翻。

1. **Q-B1-1 材質和 `Mesh3d` 怎麼分工**（混合、深度、cull 與貼圖放哪）：
   - **已定：A**（使用者，2026-11-30，經 side chat 轉主會話；原話「照建議」；HANDOFF `v8-arch-gyo2-render-b1-q1`）。理由：同一個材質的外觀跟著材質走，不用每個模型各設一次；和 Godot「模型帶的材質＋`material_override`」一致；不阻塞在 I1、#384 之後。下面留比過的三個選項。
   - **A（建議）**：材質持有 shader、參數、貼圖與混合／深度／cull（同 Bevy 的 `alpha_mode`／`cull_mode`、Godot 的 `render_mode`）；**沒有材質的 `Mesh3d`** 用它自己的 image、filter、blend、深度、cull 畫內建 unlit（Godot 的「模型帶的材質＋`material_override`」）。現在的畫面與 PvP 的程式都不變。代價：`Mesh3d` 那幾個欄位「只在沒有材質時用」，要寫在註解與 render 頁。
   - **B**：材質只持有 shader、參數、貼圖；混合／深度／cull 一律留在 `Mesh3d`。改動最少，「只在沒有材質時用」的欄位只剩 image、filter；和 Bevy、Godot 都不同——要 Add 混合的材質（E1 的粒子）得靠每個用它的 `Mesh3d` 自己設對。
   - **C**：照 Bevy 字面：`Mesh3d` 只剩模型、網格與實例色，外觀全部經 `MeshMaterial3d`（沒有材質時畫預設材質）。最乾淨；但 PvP 的 `MeshOf`、`InteractionView`、`TargetView`、`BoxModel` 要改，要等 I1、#384 合併後由 PvP 卡改（這張卡不碰 PvP），B1 的合併會跟著延後。
2. **Q-B1-2 材質的形狀**：
   - **已定：A**（使用者，2026-11-30，經 side chat 轉主會話；原話「照建議」；HANDOFF `v8-arch-gyo2-render-b1-q2`）。理由：GYO 的遊戲內容走資料，B2 的材質檔、B3 的熱重載直接讀寫這份資料。和 Bevy 是刻意的分歧；代價是參數的型別檢查要靠 shader 端的描述（第 17.3 節的偏離表、RC-B1-6）。下面留比過的兩個選項。
   - **A（建議）**：**資料形狀**（Godot 的 `ShaderMaterial` 那一層）：一個 `Material3d{shader, parameters, textures, 狀態}`；內建的 unlit（與 B4 的 `StandardMaterial`）是產生它的型別或函式（Godot 的 `BaseMaterial3D` 產生 shader＋參數）。理由：`RenderCommands` 本來就是資料（RD-1）；B3 熱重載的「材質檔」與 AGENTS §1.7（只經資料交接）要的就是這個形狀；遊戲 shader 的材質不必寫 C++ 型別。和 Bevy 的衝突點：Bevy 的作者寫一個 Rust 型別＋`MaterialPlugin<M>`，參數的排法由 `AsBindGroup` 從型別推出；gyo2 的作者給 bytes（B2 起可照描述檔以名字給）。膠水：內建材質各一個打包函式。
   - **B**：**照 Bevy 的型別形狀**：C++ 的 `Material` concept（shader、`Pack` 參數、貼圖、狀態）＋`MeshMaterial3d<M>` template＋`mesh_render` 的 `AddMaterial<M>`（每個型別一個 extract System，Bevy 的 `MaterialPlugin<M>`）。型別安全、參數的排法在編譯時對上；代價：每個材質型別一個登記，材質檔要每個型別一個 loader，遊戲 shader 都要寫一個 C++ 型別。

**卡片判、和別家不同的四件：已定，照卡片判**（使用者，2026-11-30，經主會話；原話「照建議」；HANDOFF `v8-arch-gyo2-render-b1-self-judged`）。理由：B1 只做機制，從簡單的做法起步。

1. 材質是每幀的值、不留 GPU 物件（Bevy、Godot 都留）。之後真的變慢再改（RC-B1-4、RC-B1-5）。
2. 合批比材質的內容、不比身分（Bevy 比 bind group）。
3. B1 的 unlit 是獨立的內建材質（Bevy、Godot 是標準材質上的旗標）。B4 開工時再問要不要改成旗標（第 5 節「開工時交使用者的待問」）。
4. 材質檔與具名參數排到 B2（第 4.5 節沒指定哪一批）。

5. **已定，照卡片判**（使用者在動工前核准時一併同意，2026-11-30；HANDOFF `v8-arch-gyo2-render-b1-approved`）：fragment shader 的 variant 以目標的顏色空間選、離線編好（Bevy 執行時加 shader def）。它是第 4.6 節「shader 離線編」的延伸，見第 17.3 節。原本沒有列進上面四件（回報時漏報）。

**動工前核准**：使用者 2026-11-30 在主會話說「#392 核准」（head `b4b4f25f`；HANDOFF `v8-arch-gyo2-render-b1-approved`），涵蓋 Q-B1-1、Q-B1-2 與上面五件。

### 17.11 實作時補上或和上面不同的地方（2026-11-30，卡片判）

照第 17.3 節實作；下面是宣告沒寫到、實作時才定的，都不改第 17.6 節的 DI，也沒有放寬任何既有判定。

1. **後端怎麼拿到 `RenderShaders`**：`GPUDevice::Submit`／`Capture` 多一個 `const RenderShaders&` 參數（`GPUSubmit` 多讀一個 `Res<RenderShaders>`，SDL-5：只讀），一幀錄製的期間後端持有它的指標。測試以一張整個執行檔共用的表（`plugins/sdl_gpu/tests/TestMaterials.hpp`）。
2. **pass 的名稱**（A3 的 debug group，`PassLabels.hpp`）：全畫面 pass 的名稱寫 shader 的名字，現在要經 `RenderShaders::NameOf`，所以 `WritePassLabel`／`PassLabel`／`BeginTiming` 多一個 `RenderShaders` 參數；沒有名字的 id 寫 `shader <id>`。`[tm-names-shader]` 的期待值不動，只改輸入（第 17.4 節表的第 3 列同一類）。
3. **`TonemappingPass` 多一個 `RenderShaders&`**（第一個參數）：它自己以 `Named("tonemapping.frag")` 取 id；`ComposePasses` 把它的表傳下去。
4. **`MeshMaterial3d::material` 是 null** 時當作沒有材質（畫 `Mesh3d` 自己的 unlit）。
5. **材質的參數大小**不在抽取時檢查，後端斷言（16 的倍數），同全畫面 pass。
6. **shader 格式**：裝置取「所有內建 shader」的格式交集（原本只取開機時建的那幾個）；內建的 unlit 兩個 shader 不再開機時建，第一次用到時經和全畫面 pass 同一個快取（以 shader、不以 id）建。
7. **測試的 shader 多一個** `test_material_two_linear.frag`：第 17.5 節的三個只有一個帶兩張貼圖的，而且沒有線性 variant，抓不到「lane 1～3 不寫」；加了它，線性 target 上第二張貼圖照自己的 lane 取光（`[gm-linear-lanes]`）。
8. **突變的數目**：`material_mutations.json` 新 19 個（宣告列 18 個，其中「鍵不含材質」「選 variant 不看 `ColourSpace`」兩個是既有突變的改寫：`in-key-texture` → `in-key-material`、`gh-unlit-bytes`；新加「沒有那種 shader 的 draw 不計數」與「pass 的材質一份一個」兩個）。門檻 20（4 條條文 × 5）以內。另有 9 個既有突變的 find 落在本批改過的行，照新程式改寫 find（守的性質不變）：`g3-texture-ignored`、`g3-texture-missing-not-counted`、`re-alpha-writes-depth`、`tm-label-shader-dropped`、`tm-timing-not-named`、`tm-frames-not-counted`、`tm-unmapped-recorded`、`tm-timing-not-begun`、`cp-hdr-tonemapping-whole`。
9. **`gh-unlit-bytes` 的 expect** 改成資源數的斷言：線性 target 上選了 bytes 的 shader 時，它沒有宣告線性顏色的 uniform，後端先斷言、到不了像素的判斷。〔修訂 1 改回像素的判斷，第 17.12 節〕

### 17.12 修訂 1：設計審查與純粹 Code Review 之後（2026-11-30）

審查兩份（主 checkout `build/evidence/v8-arch-gyo2-render-b1/`）：設計審查（Opus／high）Blocker 0、Should 5、Nit 6；純粹 Code Review（Fable／high）高 2、中 5、低 4。逐項處理在 dev_log `2026_11_30_gyo2_render_b1_material.zh-Hant.md`〈設計審查與純粹 Code Review〉。改了的（以這裡為準）：

1. **線性 variant 不一定要宣告 `LinearColourUniform`**（設計 S1）：後端接受 uniform 數＝「參數的數」或「參數＋1」，有宣告才 push。沒有貼圖、用不到 lane 的線性 variant（只有參數的程序式材質）不必假裝讀它；DXC 剝掉沒用到的資源時也不會變成 Programmer Error。第 17.3 節第 4 點「資源數的契約」改成這兩種。`ShaderAbi::MaterialUniformBuffers` 換成 `MaterialUniformBuffersAccepted`。
2. **`gh-unlit-bytes` 的 expect 改回 `[gh-unlit-linear]`**（設計 S4）：第 1 點之後 bytes 的 unlit shader（0 個 uniform）在線性 target 上被接受、不撞斷言，錯的是像素，由 H6 的像素判定抓。第 17.11 節第 9 點作廢。
3. **和 Bevy 的對照更正**（設計 S2）：Bevy bindless 時 batch set 比的是 `material_bind_group_index.group`（slab），`slot` 放進每個實例的 `MeshUniform`（`bevy_pbr/src/render/mesh.rs:2941-2960`）——值不同、同型別的材質可以是同一個 draw。Godot 另有每實例的材質值（`instance_geometry_set_shader_parameter`，`servers/rendering/rendering_server.h:782`）。gyo2 的「每個實體不同的值＝不同材質」在大量實體時是每實體一個 draw，兩家都有避開的路。使用者決定的「以值合批」不變；RC 補上條件（下面）。
4. **RC 的改寫與新增**：
   - **RC-IN1**（再改寫）：shader 要讀 draw 以外的每實體資料 → `NoAutomaticBatching`；**大量實體各自帶材質的值**（每實體一個 draw 成為幀時間的主要部分）→ 每實例的參數 slot（Bevy 的 bindless slot、Godot 的 instance uniform），和 RC-B1-5 的 storage buffer 一起做。
   - **RC-B1-4**（改寫）：每幀以值去重（`AddMaterial` 線性比較，N 個網格 M 種材質是 O(N·M)）或 `MaterialOf` 的複製成為抽取的主要成本 → 每幀以 hash(shader、參數、貼圖) 為鍵的索引；`MaterialOf` 有材質時不複製；unlit 的預設路直接組 `ExtractedMaterial`。
   - **RC-B1-7**（新）：材質來自檔案（B2）或熱重載（B3）時，shader 的資源數和材質不符是資料錯誤 → 那個 draw 跳過、計數、`lastRefusal`（同沒有那種 variant 的處理），不再斷言。B1 的材質由 C++ 組，照全畫面 pass（A2）是 Programmer Error。
5. **後端每幀解析一次 shader 的 id**（設計 N2、N3、純淨 M1）：一幀開頭照 `RenderShaders` 把每個 id 解析成後端帶著的 shader（以 id 為索引的表），draw 以索引取，不再每個 draw 以名字線性找；這張表只在一幀錄製的期間有效，仍以名字（shader）留快取、不跨 World。
6. **突變**：新 `mt-material-state-ignored`（設計 N1：有材質時混合、深度、cull 取 `Mesh3d` 的），`material_mutations.json` 共 20 個（門檻 20）。
7. **小處**：push 線性顏色處用同一個 `linearTarget`（N4）；貼圖沒有 GPU 物件時也寫 `lastRefusal`（純淨 L2）；`LinearTimes` 改用 `LinearTexel`＋`LinearBytes`；測試的 `Use` 改用 `AddMaterial`、測試 shader 的 `saturate` 對齊（純淨 L1）。

不改的（理由在 dev_log）：使用者決定的 Q-B1-1、Q-B1-2 與五件（純淨 H1、M2）；`ExtractedMaterial` 的名字（純淨 M5）；`RecordMeshes` 先解析再畫（純淨 M4，跟 RC-B1-5 一起）；`Mesh3D.hlsli` 的 `meshTexture`（設計 N5）。

## 18. B2 小宣告：遊戲 shader（`v8-arch-gyo2-render-b2`）

2026-11-30。B1（#392）合併後，主會話交 B2（B4 由另一張卡同時寫宣告；B3 排在 B2 之後）。Opus／high（上段：資料形式＝處理過的 shader 檔、catalog 裡 shader 項的處理設定；公開介面＝`Material3d::shader`、`RenderShaders`、`GPUDevice::Create`；處理器的登記）。**動工前核准：2026-11-30（head `94acd5bf`；修訂 2 `b2ec3405` 也涵蓋，第 18.10 節末）；asset 處理卡合併前不實作（第 18.8 節）。** 修訂 1（2026-11-30）：照使用者的 Q-B2-1 A、Q-B2-2 C 改寫第 18.2 節起（第 18.10 節）。**修訂 3（2026-12-01，S-5 選 B，第 18.13 節）：2026-12-01 重新核准（head `99f99aa2`，HANDOFF `v8-arch-gyo2-render-b2-s5-approved`）。**

讀的版本：gyo2 `be39f9d1`（B1 #392 已合併，42511353）；Bevy `6a911653f`；Godot `94fc09c`；SDL_shadercross `e55cf5e3`（建置抓下來的 `_deps/gyo_shadercross-src`）。

**已定、這一批要對進去的**：P22 的讀法 (a)（`v8-arch-gyo2-sdl-r2a-builtin-shaders-in-plugin`：內建 shader 跟著 Plugin 嵌進去；**遊戲的** shader 走共通內容管線，「共通管線從已選 Plugin 的登記資料找到 `sdl_gpu` 的編譯工具」）；使用者 2026-11-30 的 Q-B2-1 A、Q-B2-2 C 與先後（第 18.10 節：HLSL 當資源放 `assets/<遊戲>/`、catalog 指它、建置時轉檔；轉檔的機制由 asset 處理卡先做）；第 4.6 節（離線編、遊戲行程不呼叫編譯器、`ShaderData` 經 asset 載入、熱重載是 B3）；B1 的 Q-B1-2 A（材質是資料）、五件（每幀的值、以內容合批、variant 以目標的顏色空間選且離線編好）；B1 留給 B2 的三件（HANDOFF `v8-arch-gyo2-392-merged`）：RC-B1-7、一份原始碼編兩個 variant 的建置登記、具名參數與材質檔；RC-A2-3 的後一半（`more` → `ShaderData`）。

### 18.1 現況（程式，B2 前）與查到的事

- **shader 只有兩張編好的表**：內建的（`plugins/sdl_gpu/CMakeLists.txt:102-117`，`--shader` 逐一列 `render/shaders/` 的檔、寫成 `EmbeddedShaders()`）與測試的（`plugins/sdl_gpu/tests/CMakeLists.txt:19-31`，`--function TestShaders`，經 `GPUDevice::Create` 的 `more` 交給後端，`plugins/sdl_gpu/src/GPUDevice.hpp:107-110`）。後端以名字找（`GPUDevice.cpp:538-545` `FindShader`），一幀開頭把 `RenderShaders` 的 id 解析成表裡的 shader（`:1117`）。裝置的 shader 格式取內建與 `more` 的交集（`:1495-1502`）。
- **`RenderShaders` 只有名字**：`Named(name)`、`NameOf(id)`，id 從 1 起、不重用（`engine/modules/render/include/engine/render/RenderShaders.hpp:22-34`；註解寫「B2 adds shaders made from a ShaderData asset」）。
- **材質指 shader 用兩個名字**：`MaterialShader{encoded, linear}`（`Drawables.hpp:227-231`）；`Material3d{shader, parameters（bytes）, textures, 狀態}`（`:244-256`）；`MeshMaterial3d{shared_ptr<const Material3d>}`（`:266-268`）。抽取在 `ExtractMeshes3d`（`engine/modules/mesh_render/src/MeshRenderModule.cpp:68-100`，`MaterialOf`→`ExtractMaterial`→`AddMaterial`）。
- **資源數不符一律斷言**：材質（`GPUDevice.cpp:1354-1358`）、全畫面 pass（`:1436-1440`）。B1 的材質全由 C++ 組，所以是 Programmer Error；RC-B1-7 留給 B2。
- **shader 工具**（`plugins/sdl_gpu/src/adapters/sdl/ShaderTool.cpp`）：HLSL→SPIR-V 不帶 define（`:205` `info.defines = nullptr`）；反射只取資源數（`:256-258`）——〔源〕SDL_shadercross 的反射只有 4 個數字與輸入輸出（`SDL_shadercross.h:70-85`），**沒有 uniform 的大小與成員名字**；SPIRV-Cross 的 C API 已經連進主機工具（`plugins/sdl_gpu/shader_tool/cmake/Dependencies.cmake:118`：`gyo_host_shadercross PUBLIC … spirv-cross-c`）。define 有現成的入口（`SDL_shadercross.h:118-129` `SDL_ShaderCross_HLSL_Define`）。
- **共通內容管線有一半是 master 留下的**：
  - `content.json` 的 `shader_bundles`：asset 擁有 `content.json`，`shader_bundles` 的內容**歸 render**、asset 照收不驗（`engine/modules/asset/include/engine/asset/Catalog.hpp:16-26`；[asset 頁](asset.zh-Hant.md) `:64`、`:99`）。
  - 建置：`gyo_attach_content` 看到有宣告就 `FATAL_ERROR`「this tree has no shader pipeline」（`build/cmake/GyoContent.cmake:24-29`）；`GyoBuild.cmake:126-128` 讀全域屬性 `GYO_SHADER_BUNDLE_TARGETS`、`:148` 寫進 `gyo-build.json` 的 `shader_bundles`；CI 在它為真時檢查 macOS 的 Metal 工具（`.github/workflows/build-and-validate.yml:108-119`）。
  - 組裝：`build/assemble_runtime.py:34-51` 照 `--shader 名=目錄` 複製編好的 bundle；`build/content_contract.py:66-91` 驗 bundle 的 `name`、`path`（部署後拿掉建置用的 `source`），`:117-118` 不准 catalog 的 asset 落在 bundle 的輸出裡，`:123-139` 讀 master 形狀的 `manifest.json`（programs→variants→vertex／fragment 檔）；`build/acceptance/common/package_contract.py:238-241` 照它列必要檔。
  - [SDL 頁](sdl.zh-Hant.md)〈shader 工具〉「相對 master 拿掉的」：bundle 的 spec 與 manifest、遊戲的 bundle（`gyo_add_shader_bundle`）留到第一個有遊戲 shader 的批。
- **Plugin 在產品之後才設定**（`GyoBuild.cmake:116-123`），所以產品的 `gyo_attach_content` 跑的時候還看不到 Plugin 登記的東西；`gyo_finalize_product_packages()`（`:123`）是 Plugin 之後的那一步。
- **asset 的接法**：loader 是擁有那個型別的 Module 寫（`engine/modules/asset/include/engine/asset/AssetLoader.hpp:16-39`）；loader 只能宣告參考（`AssetRef`），抽取時經 `AssetView::Get(AssetRef)` 解析（`engine/modules/world_asset/include/engine/world_asset/AssetView.hpp:111-121`）。`render` 依賴 `asset;image;model;world_asset;transform;camera`，沒有 `json`（`config/modules.csv:28`）。
- **Linux 主機**（192.168.3.20，2026-11-30 查）：Lavapipe 有（`/usr/share/vulkan/icd.d/lvp_icd.json`，`llvmpipe (LLVM 20.1.2)`，Mesa 25.2.8），Xvfb 有；同一台另有 RADV、NVIDIA 的 ICD，跑 `gpu` 標籤時以 `VK_ICD_FILENAMES` 指定 Lavapipe。
- **〔源〕Bevy**：
  - `Shader` 是 asset（`crates/bevy_shader/src/shader.rs:113-131`）；`Source` 有 `SpirV`（`:223-229`），`ShaderLoader` 讀 `spv`／`wgsl`／`wesl`（`:244`、`:264-342`），由 `bevy_render` 登記（`crates/bevy_render/src/lib.rs:386`）。
  - `ShaderRef{Default, Handle, Path}`（`shader.rs:357-366`）；材質的 `vertex_shader()`／`fragment_shader()` 預設 `Default`＝內建的 mesh shader（`crates/bevy_pbr/src/material.rs:151-158`），`Path` 在建 plugin 時 `asset_server.load`（`:320-332`）。自訂材質的例子：參數的排法寫在 Rust 型別上（`#[uniform(0)]`、`#[texture(1)]`），shader 是 assets 底下的一個檔（`examples/shader/shader_material.rs:8,44-51,56-57`）。
  - 渲染 World 經 Extract 讀 `Assets<Shader>` 與 `AssetEvent`：`Added`／`Modified` → `set_shader`、把用到它的 pipeline 重排（`crates/bevy_render/src/render_resource/pipeline_cache.rs:947-990`、`:517-531`）；shader 還沒載好時 pipeline 是 `ShaderNotLoaded`、下一幀重試（`:911-916`；`crates/bevy_shader/src/shader_cache.rs:187,538`）。
  - 內建 shader 嵌在程式裡當 embedded asset（`load_shader_library!`，`crates/bevy_shader/src/lib.rs:28-38`；`embedded_asset!`，`crates/bevy_asset/src/io/embedded/mod.rs:352`）——和 P22 (a) 的內建那一條同一種分工。
  - **沒有離線編譯**：WGSL／WESL 執行時經 naga 編；SPIR-V 是現成的 bytes 直接交給 wgpu（`pipeline_cache.rs:140`）。
- **〔源〕Godot**：
  - 匯出時把 shader 烘成各平台的檔：`ShaderBakerExportPlugin`，平台介面 `create_shader_container_format`、`matches_driver`（`editor/export/shader_baker/shader_baker_export_plugin.h:42-49`），編輯器登記 Vulkan、D3D12、Metal 三個平台（`editor/editor_node.cpp:9743-9757`）；匯出時照材質找到它的 shader 版本去烘（`shader_baker_export_plugin.cpp:277-296`）；執行時先讀快取（`servers/rendering/renderer_rd/shader_rd.cpp:634`）。**「共通的匯出流程向已登記的平台要編譯器」就是 P22 那句話的形狀。**
  - 參數具名、從 shader 反射：`Shader::get_shader_uniform_list`（`scene/resources/shader.h:94`）經 `get_shader_parameter_list`（`servers/rendering/rendering_server.h:173`；`shader.cpp:155`）；`ShaderMaterial::set_shader_parameter`（`scene/resources/material.h:126-127`）。打包時**照 shader 的 uniform 逐一走**、用 shader 編譯器給的位移寫進 uniform buffer：材質給了就用、沒給用 shader 的預設、再沒有就填零；shader 沒有的名字不會被用到（`servers/rendering/renderer_rd/storage_rd/material_storage.cpp:747-776`、`:798-825`）。
- **〔源〕兩層的分法**（使用者選 C 時 side chat 讀的，卡片照本機原始碼補行號）：Bevy 的遊戲 shader 是 `assets/shaders/*.wesl`（例 `assets/shaders/animate_shader.wesl`），asset processor 可以把來源處理成部署的檔（`crates/bevy_asset/src/processor/mod.rs:99` `AssetProcessor`、`process.rs:31` `Process`）；Godot 的 `.gdshader` 是資源（`scene/resources/shader_resource_format.cpp:64-75`），引擎的 shader 在 `servers/rendering/renderer_rd/shaders/`。
- **〔知〕Unity**：ShaderLab 的 `Properties` 是手寫的參數描述，和 HLSL 的 `CBUFFER` 分開；shader 依建置目標離線編、帶變體。

### 18.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| shader 處理後的檔的格式（各平台的碼、資源數、反射出的參數、variant）與它的 loader | **〔Engine〕**（`render`，B2） | `render` 擁有 `ShaderData`（RD-1：資料）；asset 的規則是型別的 Module 寫 loader（AS-2） |
| 「catalog 指來源、部署處理過的檔」的機制：誰在建置時對哪些項叫處理器、處理器怎麼登記與被找到、處理過的檔放哪、執行時怎麼從來源的路徑找到它 | **〔Engine〕**（建置層＋asset，**asset 處理卡**） | 使用者定的邊界（HANDOFF `v8-arch-gyo2-asset-processing-card`）；之後貼圖壓縮、模型轉檔也用同一套 |
| shader 的處理器本身：怎麼編（DXC、SDL_shadercross、SPIRV-Cross）、variant、反射、寫出處理過的檔 | **Plugin `sdl_gpu`**（B2） | 外部組件只在 adapter（AGENTS §1.4）；SDL-1；P22「從已選 Plugin 的登記資料找到編譯器」 |
| ABI 的判斷（這個用途的 shader 可以有幾個 uniform、貼圖、storage buffer） | **〔Engine〕**（`render` 的 `ShaderAbi.hpp`，B2） | 規則只有一份；B4 的光也寫在那裡 |
| 後端以 `ShaderData` 建 GPU shader、資料錯誤時跳過與計數 | **Plugin `sdl_gpu`**（B2） | 後端只讀渲染 World（SDL-5） |
| 寫 HLSL、在 catalog 登記 shader 項與它的處理設定、材質檔的值 | **〔作者〕**（登記之後由工具接手，使用者 2026-11-30） | 遊戲的資料（第 4.2 節）；Engine 不承擔工具職能 |
| 參數名對不上時要不要畫 | **〔作者〕**（Engine 只告訴外面發生了什麼） | `errors-inform-not-prescribe`；見第 18.3 節第 6 點 |

### 18.3 設計（卡片判；照使用者的 Q-B2-1 A、Q-B2-2 C 寫）

**例子**：PvP 受傷時畫面泛紅（全畫面 pass），另有一塊命中時會閃的面板（材質）。作者在 `assets/object_fps_pvp/shaders/` 放 `hurt_tint.hlsl` 與 `panel_flash.hlsl`（各一份原始碼；線性目標的那半用 `#if GYO_TARGET_LINEAR`），在 catalog 一項一項登記：`{"id": "object_fps_pvp.shader.panel_flash", "type": "shader", "path": "shaders/panel_flash.hlsl", "settings": {"use": "material", "variants": ["encoded", "linear"]}}`（處理設定放在項的 `settings`，見第 1 點）。建置時組裝照產品帶的單位登記的處理器表（asset 處理宣告第 4.3 節的 `processors.json`）找到 `sdl_gpu.shader`，編出兩個 variant、寫出處理過的檔，部署的就是它（部署路徑照 asset 處理卡的 Q-AP-2；B2 不依賴它）；遊戲執行時照一般 asset 載入。材質檔 `materials/panel.material.json` 寫 `{"shader": "object_fps_pvp.shader.panel_flash", "parameters": {"flashColor": [1, 0.2, 0.1, 1], "time": [0]}, "textures": [{"image": "object_fps_pvp.ui.panel"}], "blend": "alpha"}`，`MeshMaterial3d` 指這個材質檔；每幀要改 `time` 時，作者換一個 `Material3d`（同 B1）。受傷泛紅由遊戲的 System 以 `RenderShaders::Loaded` 拿 id 組全畫面 pass。Match 不帶 shader 的處理器、不註冊 `ShaderLoader`，這些項對它沒有用處（見第 1 點最後一項）。Engine 自己的 shader（unlit、PBR、tonemapping）照舊嵌在 `sdl_gpu` 裡（P22 (a)），不是 catalog 的項。

本批分兩步、一個 PR（`fewer-prs`）：**第 1 步**＝shader 的路（第 1～5 點）；**第 2 步**＝材質檔與具名參數（第 6～7 點）。每步各自 commit、各自跑相關的測試與突變。**asset 處理卡合併之前不實作**（使用者選的先後 A，第 18.8 節）。

1. **和 asset 處理卡的邊界**（使用者：「超過範圍的部分交給主會話開任務卡」）：
   - **asset 處理卡做的（機制）**：asset 處理宣告（冷庫 `docs/architecture/target/v2/asset-processing-declaration.zh-Hant.md`）（#399，head `26aeed73`，未核准）第 4.2～4.9 節——catalog 的 `path` 指來源檔、部署的 catalog 由組裝改寫（處理過的項換 `format`、`settings`，執行期 C++ 不改，第 4.2 節）；處理器的登記 `gyo_register_content_processor(NAME … VERSION … TYPE … FROM … TO … COMMAND … DEPENDS …)` 與「一定要處理」的 `gyo_require_content_processor(TYPE … FROM …)`（第 4.3 節）；處理器的命令列契約（第 4.4 節）；組裝的流程與規則 P1～P5（第 4.5 節）；快取與指紋（第 4.6 節）；部署路徑（第 4.7 節，Q-AP-2）；給 B3 的接點（第 4.8 節）。P22 的「已選 Plugin 的登記資料」就是第 4.3 節的登記：只有被選、被設定的單位會呼叫它（SDL-2）。
   - **B2 做的（shader）**（同上第 4.10 節）：`plugins/sdl_gpu/CMakeLists.txt` 呼叫 `gyo_register_content_processor(NAME sdl_gpu.shader VERSION 1 UNIT sdl_gpu TYPE shader FROM hlsl TO shader COMMAND <shader 工具> --process <平台格式與 Metal 的參數> DEPENDS <gyo_shader_host_tools 或 GYO_SHADER_TOOL_EXECUTABLE>)`；`engine/modules/render/CMakeLists.txt` 呼叫 `gyo_require_content_processor(TYPE shader FROM hlsl)`（執行期沒有 HLSL 的 loader，原樣部署沒有用）；工具的處理模式（第 2 點）；`ShaderData`、`ShaderLoader`（第 3 點）；渲染側與後端（第 4 點）。
   - **B2 原先對機制的需求 (a)～(f) 都已收進 asset 處理宣告**（它的第 13 節）：(a) 以項為單位、拿得到處理設定＝第 4.4 節的 `--settings`；(b) 依賴建置目標產出的主機工具＝第 4.3 節的 `DEPENDS`；(c) 處理結果依平台不同＝平台格式寫在 `COMMAND` 的固定參數、指紋含 `COMMAND` 的全部參數與處理器執行檔的雜湊（第 4.6 節）；(d) 讀了來源以外的檔（`render` 的 `.hlsli`）＝`--dependencies`（第 4.4 節、P3）；(e) 沒有處理器時不可原樣部署＝`gyo_require_content_processor`＋P5（**時機是組裝時失敗，不是 B2 原本建議的 configure 時**：configure 不讀 catalog，改 catalog 不會重跑 configure（`GyoContent.cmake:17`）——B2 同意這個理由；最後由使用者定 Q-AP-4）；(f) 失敗時原樣印出 stdout／stderr、不寫輸出＝第 4.4 節。
   - **處理設定放在 catalog 項的 `settings`**（同上第 12 節卡片判第 4 項；取代 B2 原寫的 bundle 描述檔）：`{"use": "material" | "fullscreen", "variants": ["encoded", "linear"] 的非空子集}`。部署的項不帶它（第 4.4 節：部署項的 `settings` 只來自處理器的 `--output-settings`；shader 的處理器不寫，`ShaderLoader` 沒有 settings）。
   - **`content.json` 的 `shader_bundles`**：B2 改成 C 之後不需要它；拿不拿、怎麼拿由 asset 處理卡定（同上 Q-AP-3，建議 A 拿掉；C++ 的已知鍵與突變 `as-shader-bundles-required` 的處理、改判定的檢證在它的第 6 節）。不論選哪個，B2 都不讀、不寫它。
   - 遊戲 shader 放 `assets/<遊戲>/` 底下（使用者定；HANDOFF `-render-b2-q2-shader-as-asset`）；catalog 一項一項登記、不加「整個資料夾一條」，登記之後由工具接手。
2. **處理器**（`ShaderTool.cpp`，新的處理模式；內建的 `EmbeddedShaders()` 模式不變）：
   - **命令列**照 asset 處理宣告第 4.4 節：`<工具> --process --formats … [--xcrun … --deployment-target … --work …] --input <HLSL> --settings <JSON> --output <檔> --output-settings <JSON> --dependencies <JSON>`。讀 `--settings` 要解析 JSON：**卡片判**：主機工具連 repo 已經釘好的 `third_party/yyjson`（engine 的 `json` Module 用的同一份），只在 `ShaderTool.cpp` 這個 adapter 裡用；比過「CMake 或 Python 包一層把 settings 轉成旗標」（多一層、`--dependencies` 也要轉回去）。`--output-settings` 不寫；`--dependencies` 列讀過的 `render` 的 `.hlsli`（DXC 的 include 處理器回報的檔）。
   - 一項一次：每個 variant 編一次，`linear` 帶 define `GYO_TARGET_LINEAR=1`，`encoded` 不帶（B1 的「一份原始碼兩個 variant」）。內建的 `mesh3d.frag`／`mesh3d_linear.frag` 照舊是兩個檔（第 18.9 節）。stage 一律是 fragment（材質與全畫面 pass 都只換 fragment；材質的 vertex shader 是 RC-B1-2）。
   - include 目錄是 `render` 的 shader 目錄（`Mesh3D.hlsli`、`LinearColour.hlsli`，B4 的 `Lighting.hlsli`）；遊戲自己的 `.hlsli` 是 RC-B2-1（shadercross 是交文字、不是交檔名，相對路徑的 include 找不到，`ShaderTool.cpp:198-210`）。
   - 反射用 SPIRV-Cross 的 C API（已經連著）：fragment uniform 的 cbuffer 的大小、每個成員的名字、位移、型別（float、float2、float3、float4、float4x4、int、uint 系列；其他型別是處理失敗）；sampler 的數目與照 binding 排的貼圖名字；storage buffer 的數目（B4 的光）。〔未確認：DXC 的 SPIR-V 有沒有保留 cbuffer 成員的名字——第 1 步第一件事在 Linux 主機實測，沒有就停（第 18.8 節）〕
   - **處理器判得了的錯在建置時失敗**（回 1、不寫輸出，同現在）：HLSL 編不過、兩個 variant 的參數排法不同（一份材質的參數 bytes 要兩邊都對）、`use` 或 variant 不認得。
   - **ABI 不在處理器判**：「`use: material` 的 shader 可以有幾個 uniform、storage buffer」的規則只有一份，是 `render` 的 `ShaderAbi.hpp`；處理器把反射寫進檔，**loader 照 `ShaderAbi.hpp` 判**（第 3 點）。理由：處理器是主機建置、拿不到 `render` 的 C++；同一條規則寫兩份就要再加一個對齊的檢查；B4 改 slot 時也只改一處。
   - 測試的 shader（`plugins/sdl_gpu/tests/shaders/`）也經這個處理模式編（測試的 CMake 直接以同一組命令列叫工具，`--settings` 用測試自己的 JSON，不經 catalog 與組裝），測試以 `ShaderLoader` 讀處理器的輸出檔（第 4 點的「拿掉 `more`」）；不依賴部署路徑（asset 處理宣告第 13 節）。
3. **`ShaderData` 與處理過的檔**（`render`，新 RD-19）：
   - **修訂 3 取代本點的型別與檔**（第 18.13 節）：參數、參數大小、貼圖名字提到 `ShaderData` 層；variant 只留 sampler 以外的資源數與碼；檔 version 2。下面兩條是 version 1 的原文。
   - `ShaderData{use, encoded, linear}`：`encoded`／`linear` 各是 `optional<ShaderVariantData>`；`ShaderVariantData{resources（sampler、storage texture、storage buffer、uniform buffer 的數目）, parameterBytes, parameters[{name, offset, type}], textures[名字], code[{format, entryPoint, bytes}]}`；`format` 是 `render` 的詞 `ShaderCodeFormat{Spirv, Dxil, Metallib}`（不是 SDL 的型別）。只含這個平台的格式（`GYO_SHADER_FORMATS`，同內建）。
   - 檔：一個二進位檔（magic、version 1、little endian；字串帶長度），每個平台的建置各一份（使用者已同意的卡片判；Godot 的烘好的檔也是每平台一個容器）。
   - loader：`ShaderLoader`（type `shader`、format `shader`＝處理器登記的 `TO`，部署的項由組裝改寫成這個 format），沒有 settings，在 `render`。照順序判：magic／version／截斷／欄位範圍 → `ShaderLoaderCode`；然後照 `use` 以 `ShaderAbi.hpp` 判每個 variant 的資源數（`material`：`MaterialUniformBuffersAccepted`、storage buffer 的函式（B4 的光，見下面的協調）、線性 variant 的貼圖 ≤ `kMaterialLinearTexturesAtMost`；`fullscreen`：uniform ≤ `kFullscreenFragmentUniformBuffersAtMost`）→ 不合是 `AbiMismatch`（asset 的載入失敗：E2，這一項沒載入；store 的診斷看得到）。
4. **`RenderShaders` 與後端**：
   - `Loaded(shared_ptr<const ShaderData>, ColourSpace)` → `ShaderId`：同一份資料（指標，表持有它）同一個 variant 同一個 id；從 1 起、不重用，和 `Named` 共用號碼空間；資料沒有那種 variant → `ShaderId{}`。`EndFrame()`：這一幀沒用到的放掉、id 進**放掉清單**（同 `RenderImages::EndFrame`，`Pipeline2d.hpp:116-135`）；B3 的熱重載＝新的資料＝新的 id。`DataOf(id)`：後端讀（SDL-5：只讀）。全畫面 pass 也用它（作者的 System 以 `Loaded(…, 目標的 ColourSpace)` 拿 id）。
   - 後端：一幀開頭的解析（`GPUDevice.cpp:1117`）多一種——`Loaded` 的 id 以那份資料建（第一次用到時）、以 id 留；放掉清單上的放掉；換 World 時全部放掉（同 `ForgetTextures`）。`Named` 的照 B1 以名字留。
   - **RC-B1-7 在這裡解**：shader 是 `ShaderData`（內容）、或材質來自材質檔時，資源數和材質（或全畫面 pass 的輸入、參數）不符是**資料錯誤**——那個 draw 跳過、計 `skippedDraws`、寫 `lastRefusal`；資料裡沒有這個裝置的格式也一樣。兩者都是 C++ 組的照 B1、A2 斷言（不放寬，第 18.4 節）。`ExtractedMaterial` 多一個「來自內容」的位元。
   - **拿掉 `more`**（RC-A2-3 的後一半；使用者已同意的卡片判）：`GPUDevice::Create(window, debug)`；工具的 `--function` 模式拿掉；測試的 shader 走第 2 點最後一項。Plugin 不再有「第二張內建表」的入口。
5. 第 1 步的文件：render 頁、SDL 頁〈shader 工具〉（「相對 master 拿掉的」改成現在的處理模式）、asset 頁（`type: shader` 的項、`sdl_gpu.shader` 處理器；機制與 `shader_bundles` 的字面歸 asset 處理卡）同一個 PR 跟上。
6. **具名參數**（第 2 步；RC-B1-6 的解；使用者的 Q-B2-1 A）：
   - `Material3d::parameters` 從 bytes 改成 `MaterialParameters = variant<vector<uint8_t>, vector<NamedParameter>>`；`NamedParameter{name, vector<float>／vector<int32>}`。C++ 照舊可以給 bytes（B1 的測試、內建材質不改）。
   - 抽取時以 shader 的反射打包，**照 Godot**（`material_storage.cpp:747-776`、`:798-825`）：照 shader 的參數逐一走，材質給了就寫在它的位移、沒給就是零；給了 shader 沒有的名字、或元素數對不上型別的，不用。那個 draw **照畫**，`MeshRenderStatus` 計數、記最後一個名字（使用者已同意的卡片判）。具名參數配上沒有反射的 shader（內建、以名字指的）→ 資料錯誤，同第 4 點跳過、計數。
   - （修訂 3，第 18.13 節：version 2 只存一份參數與貼圖名字，「兩邊不同」表示不出來；處理器照舊在兩邊反射不同時失敗。）兩個 variant 的排法相同（處理器保證，第 2 點），一份 bytes 給兩邊（B1 的 `ExtractedMaterial` 不變）。顏色值照給的寫，不像 Godot 依目標轉線性（B1：線性 variant 自己解碼）。
7. **材質檔**（第 2 步）：
   - `MaterialLoader`（type `material`、format `json`，在 `render`；`render` 的依賴加 `json`，`config/modules.csv` 那一列）。Output 就是 `Material3d`。材質檔不需要處理（JSON 原樣部署）。欄位：`shader`（`ShaderData` 的 id，或 `{"builtin": {"encoded": …, "linear": …}}` 指內建的名字）、`parameters`（物件：名字→數字的陣列）、`textures`（陣列，**照 shader 的取樣順序**：`{image, filter, format}`，`format` 可省、跟 B4 的 `MaterialTexture::format`；具名的貼圖是 RC-B2-2）、`blend`、`depth_test`、`depth_write`、`cull`。
   - loader 只能宣告參考：shader 與圖以 `AssetRef` 記下。所以 `Material3d::shader` 的型別從 `MaterialShader` 改成 **`ShaderRef = variant<MaterialShader（內建的兩個名字）, Asset::Handle<ShaderData>, Asset::AssetRef<ShaderData>, shared_ptr<const ShaderData>>`**（Bevy 的 `ShaderRef{Default, Handle, Path}`；`ImageRef` 的先例），`ImageRef` 加 `Asset::AssetRef<Image::ImageData>` 那一種（使用者已同意的卡片判）；`MeshMaterial3d` 加 `Asset::Handle<Material3d>` 那一種（`ModelRef` 的先例）。抽取時經 `AssetView` 解析；shader 或圖還沒載好就不畫（同圖，Bevy 的 `ShaderNotLoaded` 重試）。
   - 熱重載是 B3；B2 的形狀讓它成立：新的值＝新的 `Material3d`／`ShaderData`＝新的 id。HLSL 放在 `assets` 底下，B3 監看的就是來源目錄＋重新處理（處理的觸發是 asset 處理的機制）。

**和 Bevy 的不同、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| shader 執行時經 naga 編（WGSL／WESL）；SPIR-V 也能直接載 | 離線處理成各平台的碼、一個檔 | 第 4.6 節（使用者沒推翻的卡片判）；SDL_GPU 要各平台的碼 | 處理器（`sdl_gpu` 的工具的處理模式） |
| 遊戲 shader 是 `assets/shaders/` 底下的檔，`ShaderRef::Path` 直接指它；asset processor 可以把來源處理成別的檔（`bevy_asset/src/processor/mod.rs:99`、`process.rs:31`） | 同：HLSL 在 `assets/<遊戲>/`，catalog 指它，建置時處理 | 使用者的 Q-B2-2 C；處理的機制由 asset 處理卡做 | 機制在 asset 處理卡；B2 只寫處理器 |
| 參數的排法寫在 Rust 型別（`AsBindGroup`） | 從 HLSL 反射、材質以名字給 | Q-B1-2 A、Q-B2-1 A；同 Godot | 打包函式（照位移寫） |
| shader 的 asset 以 `AssetId` 留在 pipeline cache，`Modified` 時重設 | 渲染側的 `RenderShaders` 以資料給 id、後端以 id 留，換資料＝換 id | 同 gyo2 的貼圖（RD-3）；SDL-5 後端只讀 | 放掉清單 |

**和 Godot 比**：`.gdshader` 是資源、在專案內容裡（`scene/resources/shader_resource_format.cpp:64-75`），引擎自己的 shader 編在引擎裡；匯出時由已登記的平台烘成各平台的檔；參數具名、從 shader 反射、照 shader 的參數打包——這幾點照 Godot。不同的是：Godot 執行時也能編（烘好的只是快取），gyo2 只有離線，所以「沒有處理器就不部署」（第 1 點 (e)）；HLSL 的 cbuffer 沒有預設值，沒給就是零；顏色不依目標轉線性。

**B4 的協調**（B4 宣告第 19 節，draft #396，未核准、可能再改；共享筆記 `gyo2-render-b4-coordination.zh-Hant.md`）。Q-B2-2 改成 C 不影響下面幾條（它們都在 shader 的 ABI 與材質，不在 shader 從哪來）；已照新做法對過一次：

- 兩批都會碰 `Drawables.hpp`、`ShaderAbi.hpp`、`Mesh3D.hlsli`、`RenderCommands.hpp`、`MeshRenderModule.cpp`、`GPUDevice.cpp`、`plugins/sdl_gpu/CMakeLists.txt`、`ShaderTool.cpp`、本宣告開頭的狀態列。誰後合併誰 fetch＋merge `gyo2` 跟上（不 rebase）；語意衝突停下交主會話。
- `Mesh3DVarying` 在後面多 `worldPosition`、`worldNormal`、`worldTangent`：遊戲的材質 shader 照 include `Mesh3D.hlsli` 就拿得到；處理器的 include 目錄就是 `render` 的 shader 目錄，B4 的 `Lighting.hlsli` 也在那裡，遊戲 shader 要打光時 include 它、自己設 `GYO_LIGHTING_VIEW_REGISTER`、`GYO_LIGHTING_POINTS_REGISTER`（接在貼圖之後；B4 的 Q-B4-4 A 之後的名字：slot 0＝view、slot 1＝點光與聚光，buffer 型別 `GpuView`）。B4 先合併時，B2 的 loader 改呼叫 B4 的 `LightingStorageBuffersAccepted`，拿掉 B2 自己的 `MaterialStorageBuffersAccepted`（同一條規則只留一份）。
- Engine 的光是兩個 fragment storage buffer，接在材質的貼圖之後，宣告 0／1／2 個。**B2 的 loader 對 `use: material` 的判斷要接受這條**：storage buffer 的規則寫成 `ShaderAbi.hpp` 的一個函式（同 `MaterialUniformBuffersAccepted`），loader 只呼叫它。B2 先合併時只接受 0 個、B4 合併 gyo2 時改那個函式；B4 先合併時 B2 照它寫。處理器本來就反射 storage buffer 數（第 2 點）。C1 的 `AbiMismatch` 案跟著那個函式的版本寫。
- `MaterialTexture` 多 `TextureFormat format`（預設 `Rgba8Unorm`）：B2 的材質檔的 `textures` 每項多一個可省的 `format`（`rgba8_unorm`／`rgba8_unorm_srgb`）。B4 先合併就照它的列舉寫；B2 先合併就先不寫這個欄位，B4 合併時加（可省的欄位，材質檔的 version 不變）。
- `Vertex3D` 變 48 bytes：B2 不碰頂點。
- B4 的 `standard*.frag` 是內建 shader，照 B1 的路嵌進 `sdl_gpu`，不經處理、不是 catalog 的項；`StandardMaterial` 的材質檔排在 B2 之後（B4 的 RC-B4-8），用 B2 的 `MaterialLoader`。
- 之後 F1 的貼圖壓縮也走 asset 處理的同一套機制（處理器另一個 `type`）；B2 是它的第一個使用者。

### 18.4 判定（合併前）

- **S1**（shader，Linux 主機建置的 `sdl_gpu.shader_tool.process_*`）：一項 fixture（兩個 variant）處理得過、寫出處理過的檔；兩個 variant 參數排法不同的 fixture → 回 1、訊息帶來源路徑；HLSL 編不過、`use` 或 variant 不認得 → 回 1、不寫輸出。
- **C1**（cpu，`render.shader_data`）：`ShaderLoader` 讀**建置時處理器寫出的** fixture（Tool 和 Engine 只經資料交接的對齊測試）：參數的名字、位移、型別、貼圖名字、資源數、兩個 variant 都在；截斷、magic、version、`AbiMismatch`（material 有 3 個 uniform、線性 variant 5 張貼圖、storage buffer 數不被 `ShaderAbi.hpp` 接受、fullscreen 2 個 uniform）各回自己的碼。
- **C2**（cpu，`render.data`）：`RenderShaders::Loaded`：從 1 起、和 `Named` 不撞號、同資料同 variant 同 id、不同 variant 不同 id、沒有那種 variant 回 `ShaderId{}`；`EndFrame` 放掉沒用到的、進放掉清單、id 不重用；新表重新配。
- **C3**（cpu，`render.material`，第 2 步）：具名打包——位移照反射、沒給的是零、shader 沒有的名字不用且計數、元素數不對不用且計數、兩個 variant 同一份 bytes；`MaterialLoader` 讀每個欄位、預設值同 `Material3d`、`AssetRef` 宣告到 `LoadContext`、壞的 JSON／不認得的 blend 回碼。
- **C4**（cpu，`render.extract`）：材質指 `ShaderData` 時 id 是 `Loaded` 的；shader 或材質檔的圖沒載好就不畫；`MeshMaterial3d` 指材質檔 asset 時和同值的 C++ 材質是同一個 draw（以內容）；沒有材質的 `Mesh3d` 和 B1 逐欄相同。
- **C5**（shader，Linux 主機；機制本身由 asset 處理卡的測試用處理器守，它的第 5、7 節）：帶 `sdl_gpu` 的組態，產品的 `processors.json` 有 `sdl_gpu.shader`（type `shader`、from `hlsl`、to `shader`、`required` 有 shader／hlsl）；以它組裝一份 fixture 內容（一個 `type: shader` 項）→ 部署的項 `format` 是 `shader`、沒有 `settings`，`ShaderLoader` 讀得到；改 `render` 的 `.hlsli` 會重做（`--dependencies`）；沒帶 `sdl_gpu` 的組態沒有這個處理器、fixture 內容照 P5 組裝失敗；SDL-2 的拿掉 Plugin 檢查照樣通過。
- **G1**（gpu，`sdl_gpu.game_shader`，Lavapipe）：處理過的遊戲 shader（`ShaderLoader` 讀、`Loaded` 拿 id）的材質畫出預期像素——bytes 目標用 `encoded`、Hdr 相機用 `linear`、經 `None` 和 bytes 的差 ≤ 1；具名參數的材質和同值 bytes 的材質像素相同；全畫面 pass 用遊戲 shader；資料錯誤（資源數不符、沒有這種 variant、沒有這個格式）不畫、計一次、`lastRefusal` 有字、程序不 abort。
- **G2**（gpu，Mac 的 Metal）：G1 同一組在本機 Metal 跑（L1 的 macOS 只跑 cpu|shader）。
- **M**：既有測試照過（`render.*`、`camera.module`、`sdl_gpu.*`、`ui.*`、`object_fps_pvp.*`、`build.*`、`cmake.*`）；第 18.5 節的突變全部 killed。

**在哪台機器跑**（使用者 2026-11-30 定的算力分工，經主會話轉：「照這樣分工，轉給 B2 和 B4」）：

- **Linux 主機 192.168.3.20**（SSH 只用 `-i ~/.ssh/id_ed25519_karasu_yomi -o IdentitiesOnly=yes`；工作資料夾 `~/Workspace/render-b2`，從 GitHub clone／fetch 本分支；不改主機設定，要 sudo 的交使用者）：建置、cpu、shader（S1）、Python 與 cmake 的測試（C1～C6）、突變，以及 **GPU 測試（G1 與既有的 `gpu` 標籤）——在 llvmpipe（Lavapipe）上跑，推上去之前先在這裡跑一遍**。L1 的 linux-x64 跑的就是 Lavapipe，所以像素比對的結果和 CI 一致。
- **指定裝置，不讓系統自己挑**：照 L1 的做法（`.github/workflows/cross-platform.yml:166-186`）——找 `/usr/share/vulkan/icd.d/lvp_icd*.json` 且只有一個，`VK_DRIVER_FILES` 與 `VK_ICD_FILENAMES` 都指它，`SDL_VIDEODRIVER=x11`、`SDL_AUDIODRIVER=dummy`、`XDG_RUNTIME_DIR` 設成自己的暫存目錄，在 `xvfb-run -a -s '-screen 0 1920x1080x24'` 底下先存一份 `vulkaninfo --summary`（證據：確認是 llvmpipe）再跑 `ctest -L gpu`。這台另有 `nvidia_icd.json`（`nvidia-smi` 連不上驅動，不處理、不改設定），只要上面兩個變數指著 Lavapipe 就不會被挑到。
- **AMD Radeon 680M（RADV）**：只拿來看效能、或抓真顯示卡才有的問題；它的像素可能和 Lavapipe 差幾個值，**不當 CI 的對照**，判定的期待值不照它調。要在它上面跑重的量測先問（`warn-before-heavy-local-runs`）。
- **這台 Mac**：只跑 Metal 上的 GPU 測試（G2）。
- 每次執行都加逾時（Python，逾時殺整個行程群組），跑完確認程序結束；證據（`vulkaninfo`、ctest 的 junit 與 log、突變結果）放主 checkout 的 `build/evidence/v8-arch-gyo2-render-b2/`。

**改判定的檢證**（改的每一項寫守的性質、放寬面、收緊面、另有判定守著、證據）：

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| 測試的 shader 經 `more`（`PhaseTests.cpp`、`HdrTests.cpp`、`MaterialTests.cpp` 的 `TestShaders()`） | 各案原本的像素與計數 | 無：輸入從 `more`＋`Named` 改成處理過的檔＋`Loaded`，期待值不動 | 無 | 「後端沒有這個名字時不畫、計一次」（`[gf-unknown-counted]` 等）照舊以 `Named` 一個不存在的名字測 | 改前改後同一組期待值；diff 只在輸入 |
| 材質的資源數不符的斷言（`GPUDevice.cpp:1354-1358`）、全畫面 pass 的（`:1436-1440`） | C++ 組錯是 Programmer Error | 無：兩者都是 C++ 組的仍斷言 | 無 | 來自內容的走 G1 的資料錯誤案（新路，原本不存在） | 既有斷言的路不改 |
| `Material3d::shader`、`parameters` 的型別改了（`render.pipeline3d`、`render.extract`、`sdl_gpu.material` 裡組材質的案） | 各案原本的判斷 | 無：`MaterialShader{…}`、bytes 照樣能給（variant 的一種） | 無 | M | diff 只在輸入的型別 |
| `shader_bundles` 的判定（`GyoContent.cmake:24-29` 的 FATAL_ERROR、`content_contract.py:79-91,117-118`、`test_assemble_runtime.py:58-61,90`、`test_package_checks.py:158-171`、asset 的突變 `as-shader-bundles-required`） | 宣告了建不出來的 shader 不會被悄悄略過；作者的 catalog 不蓋掉編好的輸出 | **歸 asset 處理卡**（它的第 6 節，Q-AP-3） | — | 第一個性質由 `gyo_require_content_processor`＋P5 接手（B2 的 render 呼叫、C5 守） | asset 處理宣告第 6 節 |

B2 自己改的判定沒有放寬或刪掉的。

### 18.5 測試與突變

- **測試**：主機的 `sdl_gpu.shader_tool.process_*`（S1，fixture 在 `plugins/sdl_gpu/shader_tool/tests/`）；`render.shader_data`（C1，新 `RenderShaderDataTests.cpp`，fixture 由建置時處理器產生）；`render.data` 加 C2；新 `render.material`（C3）；`render.extract` 加 C4；C5 照 asset 處理卡的測試形狀加在它的測試旁；新 `plugins/sdl_gpu/tests/GameShaderTests.cpp`（G1，ctest `sdl_gpu.game_shader`，標籤 `gpu`），測試的 shader 改經處理模式。
- **突變**：新 `tests/common/render/shader_asset_mutations.json`。改的條文：新 RD-19、新 RD-20、RD-16（補）、RD-12（補），共 4 條，**門檻 20**。預定的 20 個（每個寫出別的抓不到的錯）：處理器——`linear` 不帶 define、反射的位移全寫 0、不比兩個 variant 的排法、storage buffer 數不寫；loader——不看 version、不判 ABI、截斷不拒；`RenderShaders`——同資料給新 id、放掉後 id 重用、`EndFrame` 不放掉、`Loaded` 和 `Named` 撞號；抽取——shader 沒載好仍畫、材質檔的圖不宣告參考；打包——shader 沒有的名字寫在位移 0、沒給的不清零；後端——來自內容的不符仍斷言、換 World 不放掉 `Loaded` 的、放掉清單不處理；登記——`sdl_gpu` 不登記 shader 的處理器、`render` 不呼叫 `gyo_require_content_processor`（兩個都由 C5 抓）。共 20 個，到門檻；再多時先停下報數量與理由。機制那一半的突變（處理器的查找、部署的對應）歸 asset 處理卡。
- **既有突變**（D184）：find 落在本批改過的行的全部重跑（`material_mutations.json` 裡 `ExtractMaterial`、`RecordMeshes` 的資源數、`FindShader`；`phases`、`hdr` 裡經 `more` 的）；find 對不到的照新程式改寫 find（守的性質不變），結果記在 dev_log。

### 18.6 DI 定稿

- **RD-19 shader 檔**（新）：遊戲的 shader 處理後是 `render` 擁有的資料 `ShaderData`（type `shader`）：每個 variant（目標的 `ColourSpace`）一份——這個平台的各格式的碼、資源數、反射出的參數（名字、位移、型別）與貼圖名字；由 `sdl_gpu` 的處理器在建置時寫、`render` 的 `ShaderLoader` 讀，ABI 照 `use` 以 `ShaderAbi.hpp` 在載入時判。渲染側以 `RenderShaders::Loaded` 給 id（資料側配、從 1 起、不重用、和名字共用號碼）、沒用到的在幀末放掉；後端以 id 建、以放掉清單與換 World 放掉；來自內容的資源數不符是資料錯誤（跳過、計數），C++ 組的仍是 Programmer Error。守衛：`render.shader_data`、`render.data`、`sdl_gpu.game_shader`、`sdl_gpu.shader_tool.process_*`；突變 `shader_asset_mutations.json`。
- **RD-20 遊戲 shader 是內容**（新）：遊戲的 shader 是 `assets/<遊戲>/` 底下的 HLSL、catalog 的一個 `type: shader` 項（一項一項登記），經 asset 處理的機制（asset 處理宣告第 4 節）由 `sdl_gpu` 登記的處理器 `sdl_gpu.shader` 在建置時處理，部署的是處理過的檔；處理設定（`use`、`variants`）在項的 `settings`、不帶到部署的項；`render` 宣告 shader／hlsl 一定要處理，產品沒有處理器時組裝不部署原樣的 HLSL（P5）；Engine 自己的 shader 不是 catalog 的項，照 P22 (a) 嵌在 Plugin 裡。守衛：C5、SDL-2 的拿掉 Plugin 檢查。機制本身的 DI 屬 asset 處理卡（AS-12 的改寫）。
- **RD-16**（補）：`Material3d::shader` 是 `ShaderRef`；參數可以具名，抽取時照 shader 的反射打包（沒給的零、沒有的不用且計數）；材質可以是 asset（`MaterialLoader`）。
- **RD-12**（補）：`GPUDevice::Create` 沒有 `more`；`PassFullscreen::shader` 的 id 來自 `Named` 或 `Loaded`。

### 18.7 RC

- **RC-B2-1**：遊戲 shader 要自己的 `.hlsli`（共用的函式）→ 處理器把來源目錄加進 include（工具改成以檔名交給 shadercross，或自己展開 include），`.hlsli` 當處理的依賴（機制的第 18.3 節第 1 點 (d)）。
- **RC-B2-2**：材質檔要以名字給貼圖（貼圖多、順序容易錯）→ `textures` 改物件，照 shader 的貼圖名字排（同具名參數）。
- **RC-B2-3**：variant 要第二個軸 → 同 RC-B1-1；處理設定的 `variants` 從 `ColourSpace` 的子集改成軸的組合，處理器照組合給 define。
- **RC-B2-4**：發版要跨平台共用同一份內容（例：一個 zip 給三個平台）→ `ShaderData` 帶多平台的格式。
- **RC-B2-5**：參數名對不上的事故變多（計數有、但沒人看）→ 開發時把 `MeshRenderStatus` 的計數接到 log 或除錯畫面；不改成不畫。
- **RC-B2-6**：反射的型別要結構、陣列 → 參數表加元素數與步距（Godot 的 `array_size`，`material_storage.cpp:788-795`）；大到 uniform 不適合時是 RC-B1-5 的 storage buffer。
- **RC-B2-7**：catalog 一項一項登記真的煩（使用者：「真的煩再加批量」，沒觀測到壓力不擴大）→ 登記的工具產生項，或資料夾一條；屬 asset 處理與工具，不在 Engine。
- RC-B1-6（具名參數）、RC-B1-7（來自檔案的資源數不符）、RC-A2-3（後一半）在本批解。

### 18.8 停止條件

- **asset 處理卡還沒合併時不實作**（使用者選的先後 A，HANDOFF `-render-b2-q2-shader-as-asset`）。邊界已和它的宣告（#399 head `26aeed73`）對齊（第 18.3 節第 1 點）；它在核准或實作時改了第 4.3、4.4 節（登記、命令列）而 B2 照不上的，停下交主會話，不在 B2 裡自己補一套。
- DXC 產的 SPIR-V 沒有 cbuffer 成員的名字或位移、SPIRV-Cross 讀不出來（Q-B2-1 A 的前提）→ 停下回報實測與出處，不改成手寫描述。
- 實作需要改 Kernel、`camera`、net、object_fps_pvp 的程式，或 asset 處理卡範圍內的機制 → 停下回報。
- 既有的 GPU 期待值（`sdl_gpu.pass3d`、`sdl_gpu.hdr`、`sdl_gpu.material`、`sdl_gpu.phases`）必須改才能過 → 停下回報，不改期待值。
- 第 18.4 節的表以外，有既有判定要放寬或刪掉 → 停下，寫五點交使用者。
- SDL-2 的拿掉 Plugin 檢查、或 L1 的警告計數因本批失敗且不是名字遮蔽這類可直接修的 → 停下回報。
- B4 先合併、它的 ABI 和第 18.3 節不相容 → 停下交主會話。
- 要做 B3 的事（`Modified`、監看）才走得通 → 停下回報。
- 突變超過 20 個 → 停下報數量與理由。
- 時間：估 22～30 h（建置層的共通管線移到 asset 處理卡；多出總宣告第 5.1 節 16～24 h 的是第 2 步的材質檔與具名參數，B1 交過來的），超過 1.5 倍（45 h）或單一問題超過 2 小時 → 停下回報（`time-box-and-decision-gate`）。

### 18.9 不做

asset 處理的機制（catalog 指來源、組裝轉檔、處理器的登記、處理的快取）與 `shader_bundles` 的去留（asset 處理卡，Q-AP-3）；熱重載（B3）；材質的 vertex shader（RC-B1-2）；遊戲 shader 自己的 `.hlsli`（RC-B2-1）；具名的貼圖（RC-B2-2）；執行時編譯；compute shader；`StandardMaterial`、打光（B4）；內建 shader 改成「一份原始碼兩個 variant」或改走處理（內建照舊兩個檔、照舊嵌進去，P22 (a)）；登記 shader 項的工具（RC-B2-7）；模型檔的 `Material` 自動轉成材質檔；PvP 的遊戲 shader 與接法（PvP 卡照模式配置接；本批的驗收用 `sdl_gpu` 測試自己的 fixture 與 C5 的 fixture 產品，不改 `assets/object_fps_pvp/`）。

### 18.10 使用者的決定與交使用者的選項

**已定**（2026-11-30，side chat 轉主會話；都不是動工前核准）：

1. **Q-B2-1 選 A**：shader 參數的描述從 HLSL 反射（Godot），參數只寫在 HLSL 一處。原話「照建議」。HANDOFF `v8-arch-gyo2-render-b2-q1`。比過的：B 手寫描述檔、工具比對；C 不做具名參數。總宣告第 5.1 節 B2 列的驗收「描述與反射對不上時建置失敗」照第 18.3 節第 2 點讀：處理器判得了的錯（編不過、兩個 variant 排法不同）在建置時失敗；用途的 ABI 由 loader 判（C1）。
2. **Q-B2-2 選 C**（卡片原推薦 A）：HLSL 當資源，catalog 直接指 HLSL、建置時轉檔；遊戲的 shader 放 `assets/<遊戲>/`；Engine 的基礎 shader 照舊留在 Engine 與 Plugin；catalog 一項一項登記、登記之後由工具接手；另開 asset 處理卡先做，B2 等它合併後才實作。原話依序「其實一直以來，我都是想吧HLSL當成資源或者腳本來管理的。這個我想選C，也要在這一批一起處理。超過範圍的部分交給主會話開任務卡。」……「選A，catalog 先一個個加，如果而且這個登記，其實不是由人去管的。後面會有工具接手。」「asset 處理卡 注意，shader 還是放在assets裡。」。HANDOFF `-render-b2-q2-shader-as-asset`、`-asset-processing-card`。比過的：A `content.json` 的 `shader_bundles`；B 遊戲的 CMakeLists 呼叫 `gyo_game_add_shaders`。
3. **卡片判的照卡片判**（原話「轉過去。」，HANDOFF `-render-b2-b4-self-judged`）：每個平台各一份二進位檔；拿掉 `more` 與 `--function`、測試 shader 改走處理器（原寫「走 bundle」，C 之後改成「走處理器的處理模式」，第 18.3 節第 2 點最後一項）；具名參數對不上照畫並計數、資源數對不上不畫並計數；`ImageRef` 多一種 `AssetRef`。

**改寫後還要你定的**：B2 這一節沒有新的選項。和 B2 有關、但在 asset 處理宣告（#399）裡交你定的：**Q-AP-1**（轉換器歸哪一批；B2 也建議 A：歸 B2）、**Q-AP-3**（`shader_bundles` 拿不拿；B2 不依賴它）、**Q-AP-4**（沒有處理器時；B2 原本建議 configure 時失敗，同意 asset 處理卡的「組裝時失敗」A，理由見第 18.3 節第 1 點）；Q-AP-2（部署路徑）B2 不依賴。下面是卡片判的，供知悉、可推翻：

1. **帶 shader 項、沒有 shader 處理器的產品不部署原樣的 HLSL**：`render` 呼叫 `gyo_require_content_processor(TYPE shader FROM hlsl)`（執行時沒有編譯器；Godot 沒烘好時執行時編、gyo2 做不到）。
2. **處理設定放 catalog 項的 `settings`**（asset 處理卡的卡片判，B2 照用），部署的項不帶。
3. **主機工具連 `third_party/yyjson` 讀 `--settings`**（第 18.3 節第 2 點）。
4. 估時 22～30 h（建置層的共通管線移到 asset 處理卡）。

**動工前核准**：使用者 2026-11-30 在主會話說「核准」（引用主會話列的「等你核准的：…B2 #394…」；HANDOFF `v8-arch-gyo2-render-b2-b4-punch-approved`），核准的是 head `94acd5bf`（修訂 1）；實作等 asset 處理卡（#399）合併後才開始。

**修訂 2（核准之後，head `b2ec3405`）：對齊 asset 處理宣告（#399 head `26aeed73`）**。改的只是把邊界指向 #399 的條文，B2 的設計（shader 的格式、ABI、反射、`RenderShaders`、後端、具名參數、材質檔）沒有變。和 `94acd5bf` 不同的：(1) 處理器的登記與「一定要處理」用 #399 的 `gyo_register_content_processor`、`gyo_require_content_processor`（後者由 `render` 呼叫）；(2) 處理設定從「交 asset 處理卡定」變成 catalog 項的 `settings`（#399 的卡片判），工具的命令列照 #399 第 4.4 節；(3) **新的卡片判**：主機工具連 `third_party/yyjson` 讀 `--settings`；(4) 沒有處理器時的時機從 B2 建議的 configure 時改成組裝時（#399 的 Q-AP-4 A，B2 同意）；(5) C5 改成以真的 `sdl_gpu.shader` 跑 #399 的組裝，突變多「`render` 不呼叫 `gyo_require_content_processor`」一個（共 20 個，門檻 20）；(6) `shader_bundles` 的去留與它的改判定的檢證指向 #399 的 Q-AP-3、第 6 節。

**修訂 2 的核准**：使用者 2026-11-30 在本卡直接說「yyjson 照建議，核准涵蓋 b2ec3405」。第 (3) 點的 yyjson 照卡片判，核准涵蓋修訂 2 的六點。

**asset 處理卡實作時的兩處加法**（2026-11-30 該卡通知；它的宣告第 14 節。已對照 #399 head `f139dffc` 的 [asset 頁](asset.zh-Hant.md)第 10 節核對字面：登記、`gyo_require_content_processor`、命令列契約、部署項的 `settings`、P5 都和本節一致）：(1) 登記多一個必填的 `UNIT <單位>`（「只給帶它的產品」要知道登記者）→ B2 寫 `UNIT sdl_gpu`（第 18.3 節第 1 點已改）；(2) `--inputs` 可寫可不寫 → B2 照原計畫寫（列 `render` 的 `.hlsli`）。兩處都相容，不觸發第 18.8 節的停止條件。另外它的指紋也算 command 裡其他指到檔的參數的雜湊，測試與設計程式的 stage 排在產品的內容目標之後、共用快取——B2 不依賴這兩件。

**命令列的改名**（2026-11-30 asset 處理卡通知；#399 head `b43acbca` 的 [asset 頁](asset.zh-Hant.md)第 10 節）：處理器的 `--inputs` 改名 `--dependencies`（純粹 Code Review 指出和 `--input` 只差一個字母），格式不變、可寫可不寫。本節的字面已跟著改（上一段的「兩處加法」是當時的紀錄，照原字）。另外：處理器的 stdout 與 stderr 合成一道、回 0 時也印出（DXC 的警告看得到）；組裝也查項的 `format`、`settings`——B2 不依賴。

### 18.11 實作時補上或和上面不同的地方（2026-11-30，卡片判；第 18.12 節的審查之後定稿）

照第 18.3 節實作；下面是宣告沒寫到、實作時才定的。第 18.6 節的 DI 照舊（字面在 render 頁補齊）；第 9 點是宣告漏列的改判定，第 10 點動到 world_asset 的公開介面。

1. **`GyoContent.cmake` 提早 include**：`render` 與 `sdl_gpu` 在自己被設定時呼叫登記函式，而 `GyoBuild.cmake` 原本在 Plugin 之後才 include 它（`:125`）、`GyoGameProject.cmake` 只在加 MAIN 執行檔時才 include；沒選遊戲的組態（例：只建測試）登記函式還沒定義。改成 `GyoBuild.cmake` 開頭、`GyoGameProject.cmake` 開頭各 include 一次（`include_guard`；`ProjectCompositionTests.cmake` 單獨 include `GyoGameProject.cmake`）。
2. **`RenderShaders::Loaded` 的鍵**：`ShaderKey{asset id, life}`，作者持有的以位址（同圖的 `ImageKey`）。材質檔裡的 `AssetRef` 本來拿不到 life，所以 world_asset 的 `AssetView` 加 `Life(AssetRef<U>)`（第 10 點），Handle 與參考指同一個值時鍵相同、同值的材質才併得起來，重新載入是新的 life、新的 id。asset 的值由表複製一份持有（store 只給位址），每個鍵一份。材質檔的圖也照這個鍵（純粹 Code Review H4：原本以 life 0 為鍵，和同一張圖的 Handle 每幀互相驅逐）。
3. **`RenderShaders::EndFrame` 的位置**：`render_world` 的 `ClearRenderFrame`（Submit 之後的 Cleanup stage），和 `RenderImages::EndFrame` 同一處。放掉的 id 之後 `DataOf` 為空，後端每幀照它放掉（不另外給放掉清單：純粹 Code Review M2，清單只活一幀，`Submit` 提早返回時會遺失）。
4. **`MeshMaterial3d` 是兩個成員**（`material`：作者持有的值；`file`：材質檔的 asset Handle，指著東西時優先），不是宣告寫的 `variant`：component 裡的 `std::variant<shared_ptr, Handle>` 在 Kernel 的儲存區搬動時觸發 GCC 的 `-Wmaybe-uninitialized` 誤報（`WorldRenderModule.cpp`），使用者 2026-11-29 選 C「不處理、不全域關」（HANDOFF `v8-arch-gyo2-ci-warnings-maybe-uninit`），L1 的警告計數會擋新的。兩個成員都有 `{}` 預設值（`-Wmissing-field-initializers`）。
5. **「材質是不是內容」只有一處決定**：render 的 `ExtractMaterial` 對遊戲 shader 的材質設 `ExtractedMaterial::fromContent`，`mesh_render` 再對材質檔的材質設；`operator==` 不比它，`AddMaterial` 併的時候取 OR（同值的 C++ 材質與材質檔的材質是同一個 draw，併起來的照資料錯誤處理）。後端只讀這一個位元；全畫面 pass 沒有材質，照 shader 是不是遊戲的（設計審查 B-1、純粹 Code Review H1）。
6. **介面**：`ShaderIdOf(ShaderRef, view, shaders, space)` 是 `ShaderRef` 變成 id 的唯一出口（全畫面 pass 的作者持有 `ShaderRef` 時也用它；設計審查 S-3）；`MaterialOf(mesh, given, view, fromContent)` 回 `optional`（材質檔沒載好＝不畫）；`ExtractMaterial(..., MaterialReport&)`；`MeshRenderStatus::Materials()` 給最近一次抽取的 `MaterialReport`。遊戲 shader 的 `use` 不是 `material` 時不當材質畫（純粹 Code Review M4）。材質檔的內建 shader 配具名參數在 loader 就拒絕（M7）。
7. **不符的規則只有一份**：`ShaderAbi.hpp` 的 `MaterialMisfit`、`FullscreenMisfit`（回傳原因或 nullptr），loader 載入時、後端每個 draw 都呼叫（設計審查 S-1、純粹 Code Review M3）；B1 的四個資源數斷言收成「不符而且不是內容 → 斷言」一個。loader 另比對兩個 variant 的參數與貼圖排法（設計審查 S-5 的最小改法、純粹 Code Review H3）；`PackParameters` 不寫超出緩衝的成員（作者自己做的 `ShaderData` 沒經過 loader）。
8. **工具**：反射只看 space3（`Mesh3D.hlsli` 的頂點 uniform 也留在 fragment 的 SPIR-V 裡，Linux 主機實測）；Engine 的 uniform 以 `ShaderAbi.hpp` 的 `kLinearColourBlock` 認，`linear` 帶 `kLinearVariantDefine`（工具是主機建置、include 不到 render，名字照抄、由 `sdl_gpu.shader_data` 對齊）；其餘的 cbuffer 只能有一個且在 b0。`--dependencies` 列 include 目錄底下的全部檔案、加上 `#include` 從那裡追到的（`../` 出去的；設計審查 S-6）。處理模式不收 `--work`，Metal 的中間檔放在 `--output` 旁邊。檔的格式定義搬到 render 的 `ShaderData.hpp`（設計審查 S-4）。前提實測的證據在主 checkout `build/evidence/v8-arch-gyo2-render-b2/premise-reflection/`。
9. **宣告漏列的改判定：render 的連結守衛**（`tests/common/render/CMakeLists.txt` 的 `gyo_expect_links(gyo_render ...)`，RD-1）：
   - 守的性質：render 只連 RD-1 列的單位（Base、kernel、Math、為了型別讀的 Module），沒有 Plugin、SDL、GPU 物件。
   - 放寬面：允許的清單多 `GYO::Json`（材質檔，第 18.3 節第 7 點、第 18.10 節卡片判第 5 件，使用者已核准「render 的依賴加 json」）。
   - 收緊面：無。
   - 另有判定守著：「沒有 Plugin、SDL」不變——json 是 Engine 的 Module，yyjson 只在它的 adapter、PRIVATE 連結（`engine/modules/json/CMakeLists.txt:30`）；清單其餘項目照舊逐一比；SDL-2 的拿掉 Plugin 檢查照跑。
   - 證據：守衛的 diff 只多一個名字，RD-1 的註解同一個 commit 補上理由。
10. **world_asset 的 `AssetView::Life(AssetRef<U>)`**（公開介面多一個讀取口，[asset 頁](asset.zh-Hant.md)第 6 節）：從視圖的紀錄讀參考指的 asset 的生命序號，視圖沒有紀錄時 0。比過「`AssetRef` 自己帶 life」（loader 宣告參考時還沒有 life）與「shader 以值的位址為鍵」（重新載入落在同一位址時認錯，設計審查 S-2）。
11. **材質檔的 `"version": 1` 必填**（宣告的例子沒寫）：同 catalog、處理器表的資料契約都帶版本。`textures` 的 `format` 在 B4 合併後加上（第 14 點）。具名參數的值是 `double`（整數型別要整數、在範圍內，否則不用、計數）。
12. **測試的輸入**：`test_material_tint`／`_linear`、`test_material_two`／`_linear` 各併成一份原始碼（期待值不動）；新 `test_layout`（13 種參數型別都有、位移不為 0，`[gs-layout*]`：處理器寫的型別值逐一讀回）、`test_bad_abi`（全畫面 shader 多宣告 `LinearColour`：工具照寫、loader 拒絕）；`TimingTests` 的全畫面 pass 改用 `Named("test_invert.frag")`——它的裝置本來就沒拿 `more`，行為和以前相同；測試裡遊戲 shader 的材質照 render 的做法設 `fromContent`。C5 的處理器表用建置層產生表的同一個函式（`_gyo_content_processor_table`；設計審查 S-7 指它在契約外，見第 18.12 節）。
13. **突變**：`shader_asset_mutations.json` 20 個（門檻 20）。審查後加了「loader 不比兩個 variant」「遊戲 shader 的材質沒標內容」兩個，拿掉「處理器收不認得的 settings 鍵」「截斷回錯的碼」兩個（兩者的測試照舊在：`process_unknown_key`、`[sd-truncated]`），理由寫在檔頭。
14. **B4（#396）合併後的對齊**（gyo2 `5e58782f`（含 B4 的合併 `44e05d02`）以一般 merge 跟上）：(a) storage buffer 的接受規則只留 B4 的 `LightingStorageBuffersAccepted`（0～2 個），`MaterialMisfit` 呼叫它、B2 的 `MaterialStorageBuffersAccepted` 拿掉；`ShaderDataTests` 的 `[sd-abi-storage-buffers]` 改成 3 個（1、2 個是光的、現在接受）。(b) 材質檔 `textures` 每項多可省的 `format`（`"rgba8_unorm"`／`"rgba8_unorm_srgb"`，照 B4 的 `TextureFormat`，預設 `Rgba8Unorm`），新判定 `[mf-file-format]`。(c) 打光的遊戲 shader 照 B4 的 Q-B4-4 A：slot 0＝`GpuView`、slot 1＝點光與聚光（第 18.3 節末的協調點已照新名字寫）。(d) Design Invariant 的編號：B4 先合併、用了 RD-17（光）、RD-18（`StandardMaterial`），B2 的兩條改成 **RD-19**（遊戲 shader 的檔）、**RD-20**（遊戲 shader 是內容）；本節以上、render 頁、本批的程式註解與突變的 `invariants` 都已改。HANDOFF 與 asset 處理宣告裡當時寫的「RD-17」是那時的紀錄，不改寫（指的是現在的 RD-19）。

### 18.12 設計審查與純粹 Code Review（2026-11-30）

兩份報告在主 checkout `build/evidence/v8-arch-gyo2-render-b2/`：設計審查（Opus／high，`design-review.md`）Blocker 1、Should 7、Nit 3；純粹 Code Review（Fable 5.2／high，`pure-code-review.md`）high 4、medium 8、low 8。範圍 `94c0f2cf..e5c2f28b`；處理在 `6c19575f`。

| 指摘 | 處理 |
|---|---|
| 設計 B-1、純淨 H1：`fromContent` 沒人讀，材質檔＋內建 shader 的不符會 abort | 採用：第 18.11 節第 5 點；新 `[gg-builtin-content-misfit-counted]`、`[mt-game-shader-content]`、`[mt-file-builtin-merged]`；突變 `sa-game-shader-not-content`、`sa-merge-from-content-lost` |
| 設計 S-1、純淨 M3：不符的規則寫了三、四份 | 採用：第 18.11 節第 7 點 |
| 設計 S-2、純淨 M1、H4：asset 的值三種認法；位址的 ABA；圖的參考 life 0 互相驅逐 | 採用：第 18.11 節第 2、10 點（`AssetView::Life`）；`[rd-loaded-asset-life]`、`[rd-loaded-one-copy]`。純淨 M1 的「表直接持有 store 的 `shared_ptr`、後端不複製碼」不採：要再開 `AssetView` 的另一個口，複製每個鍵一次、成本小 |
| 設計 S-3：解析 `ShaderRef` 沒有公開出口 | 採用 `ShaderIdOf`；`Loaded(key, …)` 仍公開（測試與 `ShaderIdOf` 用；改成 private 要 render 的標頭互相 include） |
| 設計 S-4、純淨 H2：格式的規格放在 Plugin、三處各寫一份 | 部分採用：規格搬到 render 的 `ShaderData.hpp`、名字成 `ShaderAbi.hpp` 的常數、後端的格式改 switch、對齊測試涵蓋 13 種型別。不採「render 提供 writer、工具與測試共用」：工具是主機建置、連不到 render；render 的 writer 只給測試用就是「只給測試的放 Engine」（使用者 #387 Q2 的原則） |
| 設計 S-5、純淨 H3：兩個 variant 的排法只靠處理器保證 | 卡片當時採最小改法（loader 比對、`PackParameters` 的界線），把「參數與貼圖提到 `ShaderData` 層」交使用者。**使用者 2026-12-01 選 B**：改法在第 18.13 節（修訂 3，待重新核准） |
| 設計 S-6、純淨 M8 的 include 掃描 | 採用：第 18.11 節第 8 點 |
| 設計 S-7：測試用了建置層的內部介面 | 不在本批改（`GyoContent.cmake` 是 asset 處理卡的檔）：後續，交主會話排給 asset 處理線（公開「查處理器命令」與「產生處理器表」的函式） |
| 設計 N-1、N-2 | 採用（switch；每個鍵複製一次） |
| 純淨 M2：放掉清單會遺失 | 採用：第 18.11 節第 3 點 |
| 純淨 M4：`use` 沒人查；貼圖名字沒人用 | `use` 採用（第 6 點）；貼圖名字留著（RC-B2-2 具名貼圖會用，檔的格式不必再改版） |
| 設計的 Bevy 對照、純淨 M5：每幀重新解析與打包 | 不在本批改：記 RC（render 頁 RC-B2-8），量到再快取 |
| 純淨 M6：`MeshMaterial3d` 兩個欄位；`MaterialOf` 的 out 參數；`operator==` 略過欄位 | 兩個欄位是 GCC 誤報與使用者的 C（第 18.11 節第 4 點）；後兩者是「內容」只有一處決定的代價，寫在註解 |
| 純淨 M7：可在載入時判的錯誤 | 內建 shader＋具名參數採用（loader 拒絕）；報告帶 asset id 不採（`MaterialReport` 是「告訴外面發生了什麼」的計數，身分要時另加） |
| 純淨 M8 其餘（格式字串、以名字認 `LinearColour`、`--output-settings` 必填、手寫 JSON、`Process` 太長、variant 寫死兩種） | 不採：`--output-settings` 是處理器契約的必填參數（asset 頁第 10 節）；以名字認是 ABI 的名字（`ShaderAbi.hpp` 的常數）；variant 的軸是 RC-B1-1／RC-B2-3 |
| 純淨 L1～L8 | L6 的 `TestShader` 缺檔時失敗並說原因、`[gg-loaded-again]` 不綁數字：採用；其餘不採（風格；L3 的 16 有 `ShaderAbi::ParameterLanes`） |

沒有放寬任何既有判定（第 18.11 節第 9 點是宣告時漏列的連結守衛）。

**要使用者決定的（合併前核准時一起交）**：S-5 的資料形式——**已定：B**（使用者 2026-12-01，原話「選 B」，HANDOFF `v8-arch-gyo2-render-b2-s5`）。卡片原本建議 A（維持每個 variant 各帶參數與貼圖、loader 比對），比過的選項與理由留在 HANDOFF 那一列；改法見第 18.13 節。

### 18.13 修訂 3：S-5 選 B——`ShaderData` 與檔案 version 2（2026-12-01）

**重新核准**：2026-12-01，使用者原話「照建議」（side chat 的選項：A 核准、sampler 數不存（推薦）；B 核准、照字面保留 sampler 數由 loader 比對），經主會話轉；HANDOFF `v8-arch-gyo2-render-b2-s5-approved`；head `99f99aa2`。範圍：本節全部，含卡片多判的「sampler 數不存、loader 填 `textures.size()`」（和 S-5 的字面「variant 只留資源數」不一致，使用者知道、仍核准）。

**決定**（HANDOFF `v8-arch-gyo2-render-b2-s5`）：參數表、參數大小、貼圖名字提到 `ShaderData` 層、只存一份；variant 只留資源數與碼；檔案格式升到 version 2，工具與 loader 一起改。理由（使用者）：B 讓「兩個 variant 不一致」這種錯誤狀態表示不出來，A 是先開出可能出錯的形狀、再加檢查去擋（`no-shit-mountain`）；B2 還沒合併、也沒有出貨資料用這個格式，現在改最便宜。

**規則對照**（已記進 HANDOFF）：卡片以「工具已保證一致、loader 再比一次」選了最小改法——該抓到的是 `gyo2-mechanism-not-conservative`（建機制這一輪，保守的形狀會被上層蓋住）與 `no-shit-mountain`（先問該不該存在）；實際抓到的是審查（純粹 Code Review H3、設計審查 S-5）。

#### 18.13.1 改前、改後

型別（`engine/modules/render/include/engine/render/ShaderData.hpp`）：

| | 改前（version 1，現在的程式） | 改後（version 2） |
|---|---|---|
| `ShaderData` | `use`、`encoded`、`linear`（`optional<ShaderVariantData>`） | `use`、**`parameterBytes`、`parameters`、`textures`**、`encoded`、`linear` |
| `ShaderVariantData` | `resources`、`parameterBytes`、`parameters`、`textures`、`code` | `resources`、`code` |
| `resources.samplers` | 檔裡存、loader 比對「＝貼圖名字的個數」 | **檔裡不存**；loader 填成 `textures.size()`（後端照舊從 `resources` 拿數字建 GPU shader） |

檔（render 的資料契約；整數 little-endian；字串＝u32 長度＋UTF-8）：

```
改前 version 1：
  "GYOSHADR" | u32 1 | u8 use | u8 variants | u16 0
  每個 variant（encoded 先）：
    u32 samplers, storage textures, storage buffers, uniform buffers | u32 parameter bytes
    u32 參數個數, 每個: string 名字, u32 位移, u8 型別
    u32 貼圖個數, 每個: string 名字（＝ samplers）
    u32 碼的個數（非 0）, 每個: u8 格式, string 入口, u32 長度, bytes

改後 version 2：
  "GYOSHADR" | u32 2 | u8 use | u8 variants | u16 0
  u32 parameter bytes | u32 參數個數, 每個: string 名字, u32 位移, u8 型別
  u32 貼圖個數, 每個: string 名字（sampler slot 的順序）
  每個 variant（encoded 先）：
    u32 storage textures, storage buffers, uniform buffers
    u32 碼的個數（非 0）, 每個: u8 格式, string 入口, u32 長度, bytes
```

**B 裡卡片多判的一點（請一起核准）**：sampler 數不存。理由同 B——貼圖名字已經是共用的一份，再存每個 variant 的 sampler 數，就又開出「名字 3 個、sampler 2 個」這種錯誤狀態、又要 loader 擋（`[sd-textures-count]`）。留在 variant 的三個數各有原因、不能從共用的那份推：uniform buffer（`linear` variant 多 B1 的 `LinearColour`，第 18.11 節第 8 點）、storage buffer（B4 的光，打光與否是那份碼宣告的）、storage texture（ABI 現在要 0，留著是 SDL 建 shader 要的數字）。若使用者要照字面「variant 只留資源數」連 sampler 數也留，loader 就保留 `[sd-textures-count]` 的比對——其他不變。

#### 18.13.2 受影響的地方

- **處理器**（`plugins/sdl_gpu/src/adapters/sdl/ShaderTool.cpp`）：照舊每個 variant 編一次、各自反射；兩個 variant 的參數或貼圖不同照舊**在處理器失敗**（`process_variants_differ`，S1）——這不是重複的守衛：處理器是資料的出處，要先判寫哪一份；不一致時兩份都不對。寫檔改成共用的一份＋每個 variant 的三個數與碼。`sdl_gpu` 的登記 `VERSION 1 → 2`（輸出契約變了；指紋本來就含工具的雜湊，舊快取不會被誤用，改 VERSION 是讓處理器表寫明）。
- **loader**（`ShaderLoader.cpp`）：只讀 version 2；version 1 回 `UnknownVersion`（沒有出貨資料，不做轉換）。拿掉「兩個 variant 比對」與「貼圖名字＝sampler 數」兩項檢查（形狀表示不出來）；參數的位移與大小、`parameters` 與 `parameterBytes` 一致只查一次；ABI 照舊每個 variant 以 `MaterialMisfit`／`FullscreenMisfit` 判（貼圖數與參數大小用共用的那份）。
- **render**：`ExtractMaterial` 的打包直接用 `ShaderData` 的參數（不再挑一個 variant）；`PackParameters(named, const ShaderData&, report)`（改前收 `ShaderVariantData`）。`RenderShaders`、`DataOf`、後端（`GPUDevice.cpp` 讀 variant 的 `resources` 與 `code`）不用改。
- **文件**：`ShaderData.hpp` 的格式註解、render 頁 RD-19 與第 4 節、SDL 頁的處理模式、本節以上提到「兩個 variant 排法相同（處理器保證）」的地方（第 18.3 節第 2、3、6 點）加註「version 2：只存一份」。
- **#399（asset 處理）**：機制、catalog、組裝、處理器表都不動。catalog 的 shader 項（`type: shader`、`settings` 的 `use`／`variants`）、`--process` 的命令列、`TO shader` 都一樣；只有 `sdl_gpu` 自己登記的 VERSION 數字變。
- **B4**：不受影響（B4 的內建 shader 不走處理器、不是 `ShaderData`）。

#### 18.13.3 測試與改判定的檢證

| 判定 | 改法 | 守的性質現在由誰守 |
|---|---|---|
| `render.shader_data` `[sd-variants-disagree]`（兩個 variant 排法不同 → 拒絕） | **拿掉** | 「一份材質的參數 bytes 兩個 variant 都對」：型別只存一份（表示不出來）＋處理器的 `process_variants_differ`（S1）在源頭擋。放寬的面：loader 不再擋「手做的、兩份不同的檔」——version 2 寫不出這種檔 |
| `render.shader_data` `[sd-textures-count]`（貼圖名字數≠sampler 數 → 拒絕） | **拿掉** | 「碼的 sampler 數＝貼圖名字數」：**處理器**在寫檔前比 shadercross 給的數與反射的名字數，不等就失敗（實作時加，第 18.13.5 節；`process_samplers_differ`）。loader 填數只讓兩者一致，不保證對（設計審查 S1 指正本表原寫法） |
| `render.shader_data` `[sd-unknown-version]` | **收緊**：version 1 也拒絕（多一個案 `[sd-version-1-refused]`） | — |
| `[sd-read-parameters]`、`[sd-read-variants]`、`[sd-read-counts]`、`[sd-past-size]`、`[sd-abi-*]` 等 | 輸入改用 version 2 的檔（`ShaderFileBytes.hpp` 的寫法跟著改）；期待值不動 | — |
| `sdl_gpu.shader_data` `[gs-parameters]`、`[gs-textures]`、`[gs-layout-*]` | 讀 `data->parameters`／`data->textures`（改前讀 variant 的）；期待值不動 | — |
| `sdl_gpu.material` `[gm-abi-carried]`、`sdl_gpu.game_shader`、`render.material`（`Layout()` 改成 `ShaderData`）、`render.extract`（`PipelineWorldTests.cpp` 手做的 `ShaderData`） | 型別跟著改；期待值不動 | — |
| `sdl_gpu.shader_tool.process_variants_differ` | 不動 | — |

改判定的檢證（三件：拿掉兩個、收緊一個）的檢證者照實作者：Opus 5.5／high，以實際資料確認——version 1 的檔被拒、兩份不同的 variant 在處理器失敗、`ShaderLoader` 填的 sampler 數讓 Lavapipe 與 Metal 的 GPU 測試照舊通過。

**突變**（D184）：`shader_asset_mutations.json` 拿掉 `sa-loader-variants-not-compared`（find 的程式不存在了），`sa-loader-version` 改 find 到 version 2，新 `sa-loader-samplers-not-filled`（loader 不填 sampler 數：後端建出 0 個 sampler 的 shader，殺它的是 `[sd-read-counts]` 與 `sdl_gpu.game_shader`），維持 20 個（門檻 20）；`sa-pack-*` 兩個的 find 跟著 `PackParameters` 的參數改。其餘照 D184：find 落在改動行前後 2 行、或殺它的 TEST_CASE 本體被改的既有突變重跑。

#### 18.13.4 估時、驗證、審查

- 估時（卡片確認 side chat 的「半天到一天」）：程式與測試 3～4 小時（工具的寫法、型別、loader、render 兩處、6 個測試檔）；驗證約 2 小時機器時間（Linux 主機 gcc-14 建置＋`cpu|shader`＋Lavapipe GPU、Mac Metal、突變）；設計審查與純粹 Code Review 只看這次的差分約 1 小時；L1 約 1 小時。合計 6～8 小時，落在「半天到一天」內。
- 算力分工照舊（第 18.4 節後的「在哪台機器跑」）；gcc-14 的警告數照舊不增加。
- 審查：資料形式改了，重做設計審查（Opus／high）與純粹 Code Review（Fable／high，範圍只給這次的 git 範圍）。
- 停止條件：上面任何一項需要動 #399 的機制、catalog 或處理器表；或要改 B4 的程式 → 停下交主會話。估時超過 1.5 倍（12 小時）→ 停下回報。

#### 18.13.5 實作、審查與和上面不同的地方（2026-12-01，卡片判）

**算力**：Linux 主機 192.168.3.20 連不上（ssh refused、ping 不通），使用者決定這次改在 Mac 跑（原話「Linux 不行（我在外面）用Mac跑」，HANDOFF `v8-arch-gyo2-b2-mac-instead-of-linux`）：`cpu|shader` 全套與 D184 突變在這台 Mac（AppleClang）跑；**gcc-14 的建置與警告數、Lavapipe 的 GPU 測試只能在 Linux 驗，這兩項交給 L1 的 linux-x64 列**（L1 在 Linux 用 gcc-14 建置、跑 `render.*` 的 gpu）。

和第 18.13.1～18.13.4 節不同或多出來的——**使用者 2026-12-01 同意**（原話「1）同意」，HANDOFF `v8-arch-gyo2-render-b2-mid-impl`）：

1. **反射只看程式實際讀的變數**（SPIRV-Cross 的 active interface variables，`ShaderTool.cpp` 的 `Reflect`）。理由：shadercross 給的資源數本來就只算讀到的（`SDL_shadercross.c:1782-1790`），反射照全部宣告算會和它對不上——實測：`process_variants_differ` 的 encoded variant 沒讀 `Mesh3D.hlsli` 宣告的 `meshTexture`，反射得 1 個名字、shadercross 得 0 個 sampler。影響：只在一個 variant 讀的貼圖會在處理器以「兩個 variant 不同」失敗；沒讀的 cbuffer 不給參數（DXC 本來就把沒讀的 cbuffer 去掉，第 18.11 節第 8 點的 `test_bad_abi`）。
2. **處理器檢查 sampler 數＝貼圖名字數**（不等就失敗）：檔裡不存 sampler 數、loader 以名字數填，這個性質只有處理器守得住（設計審查 S1）。測試 `sdl_gpu.shader_tool.process_samplers_differ`（只 `Load`、沒有 sampler 的貼圖）。
3. **處理器檢查貼圖的 binding 從 t0 起連續**（設計審查 **Blocker B1**）：檔裡的名字照 sampler slot 排、SDL 把材質的貼圖綁在 slot 0、1、…；DXC 保留 binding（`-fspv-preserve-bindings`），一個 include 了 `Mesh3D.hlsli`、沒讀 `meshTexture`（t0）而讀自己 t1 貼圖的 shader，改成第 1 點之後會得到「1 個名字、1 個 sampler」通過所有檢查，但碼讀的是 binding 1——Vulkan 的描述子不合、Metal 讀到沒綁的 `texture(1)`，畫錯而不是回 `Result`。改成在處理器失敗並說「texture albedo at t1, space2 but sampler slot 0」。測試 `sdl_gpu.shader_tool.process_texture_gap`。
4. **`ShaderLayout`**（純粹 Code Review 第 2 項）：`parameterBytes`、`parameters`、`textures` 收成 `ShaderData::layout` 一個型別；`ReadLayout` 回 `Result<ShaderLayout>`、`ReadVariant` 收 `use` 與 `layout`；`PackParameters(named, const ShaderLayout&, report)`。仍是「提到 `ShaderData` 層、只存一份」。
5. **測試**：截斷改成每一個前綴長度都試（magic 內是 `NotShader`、之後是 `Truncated`；純粹第 8 項）；版本改用 `ShaderLoader::kVersion ± 1`（純粹第 3 項的一部分）。
6. **突變**（仍 20 個、門檻 20）：`sa-loader-samplers-not-filled` 換成 `sa-tool-samplers-not-checked`（性質由處理器守，第 2 點；loader 不填時載入時的 ABI 判斷本來就拒絕）；`sa-pack-missing-not-zero` 換成 `sa-tool-texture-gap`（Blocker 的檢查；「沒給的參數是零」是 `std::vector` 的初值，`[mf-missing-zero]` 照舊守）。
7. 小處：`ExtractMaterial` 判「內建 shader」改用 `holds_alternative<MaterialShader>`（設計 N1）；打包的大小用 `ShaderAbi::ParameterLanes`（純粹第 7 項）；`ShaderData.hpp` 的註解重排（設計 N3）。

**兩份審查**（只看差分 `b9ec264a..a54d234a`；報告在主 checkout `build/evidence/v8-arch-gyo2-render-b2/s5-v2/`）：設計審查 Opus 5.5／high：Blocker 1、Should 2、Nit 4；純粹 Code Review Fable 5.2／high：中 3、低 5、沒有 bug。

| 指摘 | 處理 |
|---|---|
| 設計 B1：反射改讀實際變數後，貼圖 binding 有缺口仍通過 | 採用：第 3 點 |
| 設計 S1、純粹第 5 項：處理器的 sampler 數檢查沒有測試與突變；本節表格說錯誰守 | 採用：第 2、6 點，表格已改 |
| 設計 S2：反射改法沒寫進宣告 | 採用：第 1 點，交使用者合併前核准時看 |
| 純粹第 1 項、設計 N2：記憶體裡 sampler 數仍有兩份（`layout.textures.size()` 與每個 variant 的 `resources.samplers`），作者用 C++ 組的 `ShaderData` 可不一致 | **交使用者**（下面） |
| 純粹第 2 項：layout 沒有型別 | 採用：第 4 點 |
| 純粹第 3 項：格式常數三份 | 測試改用 `kVersion ± 1`（採用）；共用標頭不採——工具是主機建置、連不到 render（第 18.12 節 S-4 的同一理由） |
| 純粹第 4 項：貼圖名字沒人讀 | 不採：名字是 sampler slot 的順序、處理器的檢查與訊息用它，RC-B2-2 的具名貼圖會用（第 18.12 節 M4 同） |
| 純粹第 6 項：`Process` 兩個平行 vector、不一致時訊息不說差在哪 | 不採（低）：差異的細節可從兩個 variant 的反射看；量到不好用再改 |
| 純粹第 7、8 項，設計 N1、N3 | 採用：第 5、7 點 |
| 設計 N4：載入時 `MaterialMisfit` 的 sampler 比對恆為假 | 不改：同一條規則後端每個 draw 也用 |

**記憶體裡的 sampler 數——已定：B**（使用者 2026-12-01，原話「2）B」，HANDOFF `v8-arch-gyo2-render-b2-mid-impl`；卡片原建議 A。理由：S-5 選 B 就是要錯的狀態表示不出來，A 留下寫得錯的形狀、再靠執行時抓，正是 S-5 否掉的做法；規則對照：該抓到的是 `no-shit-mountain`）。改法見第 18.13.6 節；下面留比過的兩個選項：
- **A（卡片建議）維持**：`ShaderVariantData::resources` 照舊是完整的 `ShaderResourceCounts`（含 samplers），loader 以名字數填；作者用 C++ 組 `ShaderData` 時兩份不一致，後端每個 draw 的 `MaterialMisfit` 抓到（內容來的是跳過、計數）。理由：第 18.13.1 節核准的就是這個形狀；B 要改 `RenderShaders::DataOf` 與後端建 shader 的介面。
- **B 照檔案的形狀**：`ShaderVariantData` 只放 storage texture、storage buffer、uniform buffer 三個數，完整的數由函式從 `layout` 與 variant 算出；`RenderShaders::DataOf` 改回一個同時帶 layout 與 variant 的 view，後端照它建 shader。理由：和 S-5 同一原則（錯的狀態表示不出來）。代價：`RenderShaders`、後端 `GPUDevice.cpp` 的建 shader 與 4～5 個測試檔，約 1～2 小時，加上重跑驗證與突變。

#### 18.13.6 記憶體的形狀照檔案（使用者 2026-12-01 選 B）

- `ShaderVariantData{storageTextures, storageBuffers, uniformBuffers, code}`：variant 只放檔裡有的三個數與碼，沒有 samplers。
- `ResourcesOf(const ShaderLayout&, const ShaderVariantData&) → ShaderResourceCounts`（`ShaderData.hpp`）：sampler 數＝`layout.textures` 的個數，其餘取 variant 的。loader 的 ABI 判斷、後端建 GPU shader、測試都用它；`ShaderResourceCounts` 照舊是內建 shader 與 ABI 規則用的完整數目。
- `ShaderData::ResourcesFor(ColourSpace) → optional<ShaderResourceCounts>`：一份完整 shader 的某個 variant 的數（審查後加，純粹第 3 項）；`ResourcesOf` 留給 loader（shader 還沒組好時）。
- `RenderShaders::DataOf(id) → optional<LoadedVariant>`（改前回 `const ShaderVariantData*`）：`LoadedVariant` 只存 shader 與顏色空間、建構子只有 `RenderShaders` 能呼叫，給 `Shader()`、`Variant()`、`Resources()`；id 不代表東西時是 `nullopt`。（實作第一版是兩個公開指標 `{shader, variant}`，兩份審查都指出「兩個指標要吻合」又是一個寫得錯的形狀——見下表。）
- 後端 `GPUDevice.cpp` 的 `LoadedOf` 收 `LoadedVariant`、以 `Resources()` 建 shader；`ShaderResourceCounts` 與 sdl_gpu 的 `ShaderResources` 互轉改用 designated initializer。
- 測試：判定與期待值不動，只改取數的方式（`ResourcesFor`、`DataOf(...)` 的有無與 `Variant()`）；`[rd-loaded-data-of]` 多查 `Shader()`；`[rd-loaded-one-copy]` 改成比兩個 id 的 `Shader()` 位址（不再靠 `optional` 成員的位址差）；新 `[sd-resources-for]`（C++ 組的 `ShaderData`：名字數＝sampler 數、沒有的 variant 是 nullopt）。突變目錄不變（20 個）。

**兩份審查**（只看差分 `f993eda0..594d9bac`；報告在主 checkout `build/evidence/v8-arch-gyo2-render-b2/s5-v2/memory-b-review/`）：設計審查 Opus 5.5／high：Blocker 0、Should 0、Nit 4，和本節逐點相合；純粹 Code Review Fable 5.2／high：中 2、中低 2、低 3，沒有 bug。

| 指摘 | 處理 |
|---|---|
| 純粹第 1 項、設計 N1：`LoadedVariant` 兩個可空指標、要吻合，`variant` 可由 shader 與顏色空間推出 | 採用：改成上面的封閉 view（只存 shader 與顏色空間；`nullopt` 是唯一的空狀態） |
| 純粹第 2 項：同一組數四種形狀、位置式初始化 | 部分採用：轉換處改 designated initializer。四種形狀不合併——檔的三個數、render 的完整數、sdl_gpu 的 `ShaderResources`（內建 shader 用、Plugin 自己的）、測試的位元組各在自己的層 |
| 純粹第 3 項：`ResourcesOf` 收任意一對 | 採用：加 `ShaderData::ResourcesFor`，測試與 `LoadedVariant` 走它 |
| 純粹第 4 項、設計 N3：loader 的 sampler 規則恆真 | 不改：同一條規則後端每個 draw 用（`textures` 是材質的貼圖數，在那裡有意義）；拆規則會動 B1／B4 的 `ShaderAbi.hpp`，收益只是 loader 少呼叫一個恆真的比較。性質由處理器守（第 18.13.5 節第 2 點） |
| 純粹第 5 項、設計 N4：測試繞路、重複、`[rd-loaded-*]` 沒查 shader | 採用：位址差改比 `Shader()`、拿掉 `[gs-textures]` 裡由定義必然成立的 sampler 數、加 `[sd-resources-for]`、放掉與不代表東西的 id 查 `nullopt` |
| 純粹第 6 項：`LoadedOf` 的前提沒表達 | 隨第 1 項消失（收 `LoadedVariant`，`Variant()` 只在第一次建時取） |
| 純粹第 7 項：數目的形狀跟著 SDL | 不改（範圍外、既有）：記著；換 backend 時再看 |
| 設計 N2：同一個鍵不同值時 `Loaded` 的邊角 | 改好了：`DataOf` 在 variant 不在時回 `nullopt`（第一版會回 `{shader, nullptr}`） |

## 19. B4 小宣告：光與 PBR（`v8-arch-gyo2-render-b4`）

2026-11-30（修訂 1 同日：記入使用者對第 19.10 節三題與卡片判的決定、B2 改走「HLSL 當資源」後的協調，第 19.11 節）。主會話交 B4（Opus／high；上段：公開介面＝光的元件、`StandardMaterial`、相機的 `Exposure`；資料形式＝`Vertex3D` 加 tangent、`Model::Mesh` 加 tangent）。**宣告階段：寫完停下，等使用者在主會話核准後才實作。** 第 18 節留給同時寫宣告的 B2（`v8-arch-gyo2-render-b2`）；兩張卡的協調在第 19.3 節第 10 點。

讀的版本：gyo2 `be39f9d1`（B1 #392 已合併）；Bevy `6a911653f`（本機，2026-11-10）；Godot `94fc09c`（本機，2026-11-23）；SDL 3.4.0 的 `SDL_gpu.h`（主 checkout 的建置目錄 `_deps/sdl3-src`）。

**使用者已定、這一批要對進去的**：Q3（第 12 節）PBR `StandardMaterial` 當預設、Blinn-Phong 不內建（作者用 B2 的遊戲 shader 寫）；Q4 合併貼圖 `_ORM`（R＝AO、G＝roughness、B＝metallic）；Q-B1-1 A（混合、深度、cull、貼圖在材質裡）；Q-B1-2 A（材質是資料，內建材質是產生它的函式）；B1 卡片判四件與 variant 一件（材質是每幀的值、合批比內容、unlit 是獨立的內建材質、材質檔在 B2、variant 依目標顏色空間選且離線編好）；U1＝(c)（不帶 Hdr 的 unlit 不 tonemap；`TONEMAP_IN_SHADER` 給打光的材質）；RP-4（2D 不動）；RC-RP2（不做 clustering，每個 view 一份有上限的光源表）。

### 19.1 現況（程式，B4 前）與查到的事

- **沒有光**：`git grep` 找不到 `DirectionalLight`、`PointLight`、`SpotLight`、`AmbientLight`；也沒有 `Exposure`（A4 審查後拿掉，第 16.8 節第 3 點）。相機抽出的只有曲線（`ExtractedCamera::tonemapping`，`engine/modules/render/include/engine/render/Pipeline2d.hpp:46-47`）；預設曲線 `None`（`Drawables.hpp:144-148`）。
- **法線有、但沒接上**：`Vertex3D{position, normal, uv}` 32 bytes（`RenderCommands.hpp:128-136`）；3D pass 只綁位置與 uv（`ShaderAbi.hpp:60-67`）；`Mesh3DVarying` 只有 `position`、`uv`、實例色（`engine/modules/render/shaders/Mesh3D.hlsli:17-36`）；vertex shader 只算位置（`mesh3d.vert.hlsl:5-14`）。
- **沒有 tangent**：`Model::Mesh` 有 `positions`、`normals`、`uvs`（`engine/modules/model/include/engine/model/ModelData.hpp:99-122`，`:104`、`:107`），沒有 tangent；`Validate` 檢查法線一個頂點一個（`ModelData.cpp:180`）。`MeshVertices` 抄位置、法線、uv（`engine/modules/render/src/Pipeline3d.cpp:49-57`）；`SkinVertices` 的法線用矩陣的旋轉部分再正規化（`Pipeline3d.cpp:159-192`，判定 `[p3-skin-normal]`，`tests/common/render/Pipeline3dTests.cpp:316`）——非等比縮放時不對。FBX 的 tangent：ufbx 有 `ufbx_mesh::vertex_tangent`／`vertex_bitangent`（可選，ufbx.h 的 `ufbx_mesh`；本機 Godot 帶的同一份標頭 `thirdparty/ufbx/ufbx.h:1082-1083`），`UfbxImport.cpp` 沒有讀。
- **自己做網格的地方**：`voxel_map` 給法線（`engine/modules/voxel_map/src/VoxelMap.cpp:583`）；PvP 的 `BoxModel`（`games/object_fps_pvp/src/client/BoxModel.cpp:33`）、`ArenaMap`（`games/object_fps_pvp/src/data/ArenaMap.cpp:102`）。這批不改它們。
- **貼圖只有 bytes 的格式**：`RenderImages::Use` 建貼圖時 `TextureDesc{w, h, filter}`，格式一律 `Rgba8Unorm`（`engine/modules/render/src/Pipeline2d.cpp:39,62`）；`ImageKey` 沒有格式（`Pipeline2d.hpp:93-101`）。`Rgba8UnormSrgb` 有定義、取樣即解碼（`RenderTextures.hpp:48-54,94`），但圖片走不到它。
- **材質**（B1）：`Material3d{shader{encoded, linear}, parameters, textures, blend, depthTest, depthWrite, cull}`（`Drawables.hpp:244-255`）；`MaterialTexture{image, filter}`（`:233-236`）；`UnlitMaterial`（`engine/modules/render/src/Material.cpp:34-45`）；ABI：貼圖在 space2 照順序、參數在 b0／space3、線性 variant 的 `LinearColourUniform` 在參數之後、可不宣告（`ShaderAbi.hpp:102-123`）。後端照目標的 `ColourSpace` 選 shader。
- **可重用的**：`Math::MakeFrustum`（`engine/core/math/include/engine/math/geometry/Frustum.hpp:41`）、`Math::Sphere`（`Sphere.hpp:10`）；`MeshRenderStatus`（`engine/modules/mesh_render/include/engine/mesh_render/MeshRenderModule.hpp:48-56`）是 `mesh_render` 對外報數字的地方。
- **〔源〕SDL_GPU 3.4.0**：每個 stage 4 個 uniform slot；「一次超過一兩個矩陣就該用 storage buffer」（`SDL_gpu.h:166-167,294-307`）；fragment 的 `(t[n], space2)` 是「取樣的貼圖，接著 storage 貼圖，接著 storage buffer」（`:2696-2697`）；`SDL_BindGPUFragmentStorageBuffers`（`:3488`）要 `SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ`（`:989`）；反射有 `num_storage_buffers`（`:1748`）。

**〔源〕Bevy**：

- **光的元件**（`crates/bevy_light/src/`）：`DirectionalLight{color, illuminance（lux，預設 `AMBIENT_DAYLIGHT`＝10 000）}`（`directional_light.rs:73,86,151`；`lib.rs:151`）；`PointLight{color, intensity（lumen，預設 1 000 000）, range（20）, radius（0）}`（`point_light.rs:49,54,59,68,133-134`；`lib.rs:117`）；`SpotLight{…, outer_angle（π/4）, inner_angle（0）}`（`spot_light.rs:34,41,48,129,135,155-165`）；`AmbientLight`（相機上的元件，`#[require(Camera)]`）與 `GlobalAmbientLight`（Resource），`brightness` 是 cd/m²、預設 80（`ambient_light.rs:10-37,62-87`）。光照著「前方」（Bevy 是 -Z）。
- **抽取與上限**：`extract_lights`、`prepare_lights`（`crates/bevy_pbr/src/render/light.rs:320,1038`）；lumen 換成 candela＝`intensity / 4π`（點光 `:561`、聚光 `:700`）；聚光的 `spot_scale = 1 / max(cos(inner) - cos(outer), 1e-4)`、`spot_offset = -cos(outer) * spot_scale`（`:1335-1336`）；方向光最多 `MAX_DIRECTIONAL_LIGHTS`＝10（`:236`），超過的警告一次（`:1169-1177`）；點光與聚光照（種類、實體）排序，「讓超過上限時選中的那一組穩定」（`:1256-1267`）。
- **clustered forward**：`ClusterConfig` 預設 `FixedZ{total: 4096, z_slices: 24}`（`crates/bevy_light/src/cluster/mod.rs:297-307`）。沒有 storage buffer 時退回 uniform：上限 `MAX_UNIFORM_BUFFER_CLUSTERABLE_OBJECTS`＝204（16 KB，`crates/bevy_pbr/src/cluster/mod.rs:31-35`），超過時照（種類、實體）排序後截斷、警告一次（`crates/bevy_light/src/cluster/assign.rs:297-321`）——**這個退路就是 gyo2 要的形狀**（每個 view 一份有上限的表）。
- **BRDF**（`crates/bevy_pbr/src/render/pbr_lighting.wesl`）：距離衰減＝平方反比×範圍邊緣的平滑截斷（`getDistanceAttenuation`，`:127-138`）；`D_GGX`（`:145`）、`V_SmithGGXCorrelated`（`:184`）、`F_Schlick`（`:305,313`）、`specular_multiscatter`（`:330`）、`Fd_Burley`（`:509-523`）、`EnvBRDFApprox`（`:541`）；`point_light`、`spot_light`（重用點光再乘錐角衰減的平方）、`directional_light`（`:632,794,841`）。環境光＝`EnvBRDFApprox` 的 diffuse＋specular × `ambient_color` × occlusion（`pbr_ambient.wesl:8-27`）。
- **組起來**（`pbr_functions.wesl`）：`calculate_F0`（`:284`）、`apply_pbr_lighting`（`:326`）；`Exposure` 乘在直接光＋間接光（`:850`），emissive 照 `emissive_exposure_weight` 混（`:832`）；`TONEMAP_IN_SHADER` 時在 shader 裡 tonemap（`:996-997`）。
- **`StandardMaterial`**（`crates/bevy_pbr/src/pbr_material.rs`）：`base_color`（`:35`）、`base_color_texture`（`:58`）、`emissive`（線性、`:93`）、`emissive_exposure_weight`（`:100`）、`emissive_texture`（`:118`）、`perceptual_roughness`（`:134`，預設 0.5＝Blender 的預設）、`metallic`（`:145`，0）、`metallic_roughness_texture`（`:174`，G＝roughness、B＝metallic）、`reflectance`（`:187`，0.5）、`normal_map_texture`（`:427`）、`flip_normal_map_y`（`:431`）、`occlusion_texture`（`:456`，R）、`double_sided`（`:660`）、`cull_mode`（`:681`，預設 `Back`，`:944`）、`unlit`（`:687`）、`alpha_mode`（`:695`）；預設值 `:869-945`。
- **法線與 tangent**：法線以 `local_from_world` 的轉置（inverse-transpose）轉到世界、在 vertex shader 正規化（`mesh_functions.wesl:65-79`）；tangent 以 `world_from_local` 轉、w 乘模型矩陣行列式的正負號（`:95-114`、`sign_determinant_model_3x3m` `:87`）；fragment 裡不再正規化、不做 Gram-Schmidt（`calculate_tbn_mikktspace`，`pbr_functions.wesl:148-172`）。要法線圖就要頂點有 uv 與 tangent（`pbr_fragment.wesl:139,559-562` 的 `VERTEX_TANGENTS`）。
- **tangent 從哪來**：`Mesh::ATTRIBUTE_TANGENT` 是 `Float32x4`（`crates/bevy_mesh/src/mesh.rs:402-403`）；`Mesh::generate_tangents`（`:2195`）用 `bevy_mikktspace`（MikkTSpace 的 Rust 移植，`bevy_mesh/Cargo.toml:22`），產出後把 w 反號（「mikktspace seems to assume left-handedness」，`mikktspace.rs:124-131`）。glTF loader 只在**材質有法線圖、網格沒帶 tangent、有法線**時產生（`crates/bevy_gltf/src/loader/mod.rs:909-926`、`needs_tangents` `loader/gltf_ext/material.rs:115`）。
- **`Exposure`**：`Exposure{ev100}`，預設 `EV100_BLENDER`＝9.7（「校準成 Blender 的預設曝光」）、`exposure() = exp2(-ev100) / 1.2`（`crates/bevy_camera/src/camera.rs:236,267,278-280`）。

**〔源〕Godot**：

- **光**：`Light3D` 的 `PARAM_ENERGY`（預設 1）、`PARAM_RANGE`（5）、`PARAM_ATTENUATION`、`PARAM_SPOT_ANGLE`（45°）（`scene/3d/light_3d.h:40-60`、`light_3d.cpp:509-516`）；**預設不是物理單位**（`rendering/lights_and_shadows/use_physical_light_units` 預設 false，`servers/rendering/rendering_server.cpp:3689`），這時能量乘 π（方向光 `servers/rendering/renderer_rd/storage_rd/light_storage.cpp:772-778`、點光與聚光 `:1052-1066`），所以「能量 1 的白光正對白色 Lambert 面＝亮度 1」；開物理單位時點光÷4π、聚光÷π（同 Bevy 的點光）。點光的衰減 `(1 - (d/r)^4)^2 × d^-decay`（`shaders/scene_forward_lights_inc.glsl:457-463`）。
- **光源數**：Forward+ 是 clustered（`rendering/limits/cluster_builder/max_clustered_elements` 512，`rendering_server.cpp:3829`）；**Mobile 渲染器不分 cluster，每個物件最多 8 盞點光、8 盞聚光**（`MAX_RDL_CULL = 8`，`servers/rendering/renderer_rd/forward_mobile/render_forward_mobile.h:62,563-566`）；Compatibility（GL）每個物件 8 盞、全場 32 盞（`rendering_server.cpp:3834-3835`）。
- **材質**：`StandardMaterial3D` 預設 roughness 1、metallic 0、specular 0.5（`scene/resources/material.cpp:3969-3972`）；`ORMMaterial3D`（`material.h:926`）一張 ORM 圖。
- **曝光**：`CameraAttributes::exposure_multiplier` 預設 1（`scene/resources/camera_attributes.h:46`）；預設 tonemapper linear（第 16.1 節）。
- **法線矩陣**：非等比縮放時在 shader 裡 `transpose(inverse(mat3(model)))`，否則直接用模型矩陣（`servers/rendering/renderer_rd/shaders/forward_clustered/scene_forward_clustered.glsl:254-259`）；法線圖照 OpenGL 慣例（`:1446`）。
- **tangent**：匯入預設產生（`meshes/ensure_tangents` 預設 true，`editor/import/3d/resource_importer_scene.cpp:2710,3308-3311`；glTF 在沒帶時產生，`modules/gltf/gltf_document.cpp:1763-1805`）。**Godot 4.8 已不用 MikkTSpace**：`SurfaceTool::generate_tangents` 呼叫 meshoptimizer 的 `meshopt_generateTangents`（`scene/resources/surface_tool.cpp:1102-1144`、`modules/meshoptimizer/register_types.cpp:50`），options 傳 0——沒開 `meshopt_TangentCompatible`（「和 MikkTSpace 相容，品質較差，除非法線圖是烘出來的否則不建議」，`thirdparty/meshoptimizer/meshoptimizer.h:935-936,955`）。

### 19.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| 光怎麼從來源到 shader（抽取、每個 view 的表、上限、排序、資料的排法、綁法） | **〔Engine〕** | 作者伸不進渲染 World 與後端（RD-1）；和 B1 的材質一樣是「材質怎麼接 shader」 |
| 法線、tangent 怎麼進 vertex shader、怎麼轉到世界 | **〔Engine〕** | 內建的 vertex shader 與 `Vertex3D` 是 Engine 的（RC-B1-2 之前材質換不了 vertex shader） |
| tangent 的產生（MikkTSpace） | **〔Engine〕給函式與 loader 的預設、〔作者〕自己做的網格自己呼叫** | 法線圖烘的時候用 MikkTSpace，讀的時候要同一套才對得上（Bevy、Godot 都在匯入時產生）；作者做的網格（voxel、`BoxModel`）由作者決定要不要 |
| `StandardMaterial`（PBR）、BRDF、預設曲線 | **〔Engine〕給預設規則、〔作者〕可換** | RP-1、AGENTS §1.10；作者用同一個材質機制＋B2 的遊戲 shader 換（Blinn-Phong 就是這條路，Q3） |
| 光的單位、`Exposure` 的意思與預設 | **〔Engine〕** | 一旦有作者的資料（關卡的燈）就很難改：公開介面的語意 |
| 光的值、放幾盞、哪個模式開打光、曝光值 | **〔作者〕** | 遊戲的資料；PvP 卡照模式配置接 |
| 模型檔的材質（`Model::Material`）轉成 `StandardMaterial` | **〔作者〕**（現在） | 第 4.5 節、第 17.2 節：先由作者轉；要自動轉時是 model 那一側的事（RC-B4-4） |

### 19.3 設計（卡片判；第 19.10 節的三題使用者已照建議定，下面就是定下的寫法）

**例子**：PvP 的走廊，作者在模式配置開了「打光」：場景有一個 `DirectionalLight{illuminance: 10 000}`（太陽）、走廊上三盞 `PointLight{intensity: 800 lm, range: 6 m}`、世界相機帶 `Exposure{ev100: 9.7}`；牆是 `MeshMaterial3d{StandardMaterialOf({baseColorTexture: wall_D, ormTexture: wall_ORM, normalMapTexture: wall_N})}`、地上的箱子仍是沒有材質的 `Mesh3d`（unlit，畫面照舊）。每幀：`mesh_render` 的 `ExtractLights` 抽出四盞光→`Queue3dPasses` 給世界相機的 `Pass3D` 附上這個 view 的光（三盞點光都在視錐裡、沒超過上限）→後端把光寫進兩個 storage buffer、牆的 draw 綁上→牆的 shader 照 Bevy 的式子算光、乘 `Exposure`；世界相機沒帶 `Hdr`，就在 shader 裡照相機的曲線 tonemap、編碼成 bytes（`TONEMAP_IN_SHADER`）；帶 `Hdr` 時寫線性的光、由 tonemapping pass 做。

1. **光的元件**（`render` 的 `Lights.hpp`；`world_render` 登記；雜湊不寫，同 `Mesh3d`）——**照 Bevy 的名字、單位與預設**：
   - `DirectionalLight{color, illuminance}`（lux，預設 10 000）；`PointLight{color, intensity, range}`（lumen，預設 1 000 000；range 20 m）；`SpotLight{color, intensity, range, innerAngle, outerAngle}`（預設 0、π/4）。光照著實體 `GlobalTransform` 的前方（gyo2 是 +Z，math.md；Bevy 是 -Z，兩邊都是「前方」）；點光與聚光的位置是實體的位置。`RenderLayers` 照物件的規則（沒有＝layer 0）：相機只受和它有交集的光影響（同 Bevy）。
   - 環境光：`GlobalAmbientLight{color, brightness}`（來源 World 的 Resource，cd/m²，預設白色 80；同 `ClearColor` 的位置）；相機上的 `AmbientLight{color, brightness}` 取代它（同 Bevy）。
   - `color` 是 `Color8`（sRGB 編碼的 bytes，alpha 不看；同 `ClearColor`、`Mesh3d::color`），抽取時解碼成線性。亮度在 `illuminance`／`intensity`／`brightness`。
   - **沒有的欄位**：`radius`（球面光）、陰影的開關與 bias（C1、C2 加）、`affects_lightmapped_*`（沒有 lightmap）、光的貼圖（cookie）、volumetric——都不放空殼（「空殼刪掉」）。
2. **`Exposure{ev100}`**（`render`、相機上；沒有元件＝預設 9.7）：`Scale() = exp2(-ev100) / 1.2`（照 Bevy 與第 16.1 節）。乘在**打光的材質**算出的光上（直接＋環境）；emissive 照 `emissiveExposureWeight` 混（Bevy `:832`）；unlit 與 tonemapping pass 不乘（第 16.3 節第 4 點）。`camera_render` 抽進 `ExtractedCamera::exposure`。
3. **抽取與每個 view 的表**（`mesh_render`；照 Bevy 的 `bevy_pbr` 管光也管網格材質，不另開 Module——卡片判，RC-B4-10）：
   - 新 System `ExtractLights`（extract）：抽三種光（解碼顏色、lumen÷4π 成 candela、聚光預先算 scale／offset、方向取前方）與環境光（Resource 與每台相機的元件）進 `ExtractedLights`（渲染 World 的 Resource，每幀整個換，同 `Extracted3dItems`）。
   - `Queue3d`（render 的純函式）多拿 `ExtractedLights`，為每台相機組 `Pass3D::lighting`（`ViewLighting`，第 6 點）：只留 `RenderLayers` 有交集的光；點光與聚光再丟掉**範圍的球完全在視錐外的**（`MakeFrustum(clipFromWorld)` 對球；Bevy 的 cluster 指派也只看視錐內的）；方向光照實體排序、最多 **10**（同 Bevy）；點光與聚光照（點光在前、聚光在後、實體）排序、最多 **256**（Bevy 沒有 storage buffer 時是 204，那是 16 KB uniform 的上限；gyo2 用 storage buffer，上限只為了每個像素的迴圈有界，量到成本時看 RC-RP2）。
   - **超過上限**：多的不畫、計數——`MeshRenderStatus` 多 `LightsDropped()`（這一幀所有相機丟掉的光的數目；Bevy 是警告一次）。不是錯誤：告訴外面發生了什麼（`errors-inform-not-prescribe`）。
4. **`StandardMaterial`**（`render`；Q-B1-2 A：作者面對的值＋產生 `Material3d` 的函式 `StandardMaterialOf(const StandardMaterial&)`，名字實作時照 `UnlitMaterial` 的寫法定）：
   - 欄位與預設（照 Bevy）：`baseColor`（線性 RGBA，白；同 `Model::Material::baseColor` 的空間，方便作者轉）、`baseColorTexture`、`emissive`（線性 RGB，黑，可以超過 1）、`emissiveExposureWeight`（0）、`emissiveTexture`、`perceptualRoughness`（0.5）、`metallic`（0）、`reflectance`（0.5，F0＝0.16×r²）、`ormTexture`（R＝AO、G＝roughness、B＝metallic，Q4）、`normalMapTexture`、`flipNormalMapY`（false）、`unlit`（false；Q-B4-1 已定 B）、`blend`、`depthTest`、`depthWrite`、`cull`（**預設 `Back`**，同 Bevy；`Mesh3d` 自己的預設 `None` 不變）、`filter`。
   - **和 Bevy 不同**：Bevy 的 roughness／metallic 與 occlusion 是兩個貼圖欄位（可以指同一張）；gyo2 照 Q4 只有一個 `ormTexture`（同 Godot 的 `ORMMaterial3D`）。理由：使用者定的美術規格就是一張 `_ORM`；少一張貼圖也讓線性 variant 的 4 張上限（RC-B1-3）夠用。膠水：無。要分開時（例：AO 用第二套 uv）是 RC-B4-6。
   - 產生的 `Material3d`：shader `{standard.frag, standard_linear.frag}`（`unlit` 時 `{standard_unlit.frag, standard_unlit_linear.frag}`）；貼圖照固定順序 `base、emissive、orm、normal`（沒有的是白貼圖）；**每張貼圖帶取樣的格式**（第 5 點）：base、emissive 是 `Rgba8UnormSrgb`，orm、normal 是 `Rgba8Unorm`；參數是 `StandardMaterialParameters`（`ShaderAbi.hpp`，float4 的 lane：baseColor、emissive＋weight、roughness／metallic／reflectance／flags）；flags 寫「有沒有法線圖」與「翻 Y」——沒有法線圖時白貼圖不會被讀成法線（Bevy 是 shader def `STANDARD_MATERIAL_NORMAL_MAP`）。
   - **BRDF 照 Bevy 的式子**：diffuse＝`Fd_Burley`；specular＝`D_GGX`×`V_SmithGGXCorrelated`×`F_Schlick`、含 `specular_multiscatter`；環境光＝`EnvBRDFApprox`×環境色×AO（含 Bevy 的 specular occlusion）；點光的衰減＝`getDistanceAttenuation`；聚光再乘錐角衰減的平方；metallic 時 diffuse 色＝baseColor×(1−metallic)。`Mesh3d::color`（實例色，bytes）解碼後乘 baseColor（B1：顏色是實例的）。HLSL 在 `render/shaders/Pbr.hlsli`；CPU 參考在測試 `tests/common/render/PbrReference.hpp`（倍精度，同 `TonemappingReference.hpp` 的做法）。
   - **兩個 variant**：`standard.frag`（bytes 的目標）在 shader 裡照相機的曲線 tonemap、再 sRGB 編碼（`TONEMAP_IN_SHADER`；include A4 的 `Tonemapping.hlsli`、`Color.hlsli`）；`standard_linear.frag`（Hdr 相機的中間圖）寫乘過 `Exposure` 的線性光，曲線由 tonemapping pass 做（不 tonemap 兩次）。兩者都不宣告 `LinearColourUniform`：貼圖的格式已經決定取樣出來是不是線性（第 5 點），B1 修訂 1 允許不宣告。
   - **unlit 旗標**（Q-B4-1 已定 B）：`standard_unlit*`＝baseColor×base 貼圖×實例色（都在線性空間），emissive、光、`Exposure` 都不看（Bevy `pbr.wesl:83-86`）；照 U1 不 tonemap：bytes 目標上直接編碼、線性目標上寫線性。**和 B1 的 `UnlitMaterial` 不同的地方寫在註解**：`UnlitMaterial` 在 bytes 目標上照 bytes 乘（現在的畫面），`StandardMaterial{unlit}` 在線性空間乘再編碼；白色時兩者一樣，有顏色時乘出來的值不同（線性空間較正確，同 Bevy；`UnlitMaterial` 照舊是為了畫面不變）。
5. **貼圖的取樣格式**（RD-16 補；B1 的「不做：sRGB 貼圖兩份」由這批做）：`MaterialTexture` 多 `TextureFormat format`（預設 `Rgba8Unorm`＝B1 的行為）；`ImageKey` 多格式，`RenderImages::Use` 照它建貼圖——同一張圖以兩種格式用就是兩張貼圖（第 4.4 節的〔未確認〕「同一張圖開兩種格式的 view」不追：兩份最簡單、和 RD-3 的 id 規則一致；記憶體成問題時 RC-B4-9）。2D 照舊 `Rgba8Unorm`（RP-4）。
6. **光的資料與 ABI**（RD-4 補；資料在 `RenderCommands.hpp`，HLSL 在 `render/shaders/Lighting.hlsli`）：
   - `Pass3D::lighting`＝`ViewLighting{cameraPosition, exposure, ambient（線性、乘過 brightness）, tonemapping（相機的曲線）, directional[], clusterable[]}`：值都是 Engine 換算好的（線性顏色×強度、方向、candela、range 的倒數平方、聚光的 scale／offset）。每台相機一份；沒有光時兩個陣列是空的、環境光照預設。
   - 後端以**兩個 fragment storage buffer**給 shader：slot 0＝`ViewLighting` 的表頭與方向光（固定 10 格），slot 1＝點光與聚光（`StructuredBuffer`）。暫存器是 `t[材質的貼圖數]`、`t[材質的貼圖數 + 1]`（SDL：storage buffer 接在取樣的貼圖之後），`Lighting.hlsli` 以 `GYO_LIGHTING_FIRST_REGISTER` 指定（同 `GYO_LINEAR_COLOUR_REGISTER` 的做法）。
   - **宣告了才綁**：後端從反射拿 `num_storage_buffers`：0＝不打光的材質（unlit、B1 的測試材質，現狀不變）；1＝只讀表頭（只用環境光的 shader，DXC 把沒讀的光表剝掉）；2＝全部；其他是 Programmer Error（斷言；材質檔來的照 RC-B1-7 改成跳過計數）。綁的 buffer 每個 `Pass3D` 一份、這一幀寫一次（同實例的 buffer），pass 裡沒有任何 draw 宣告時不上傳。
   - **作者的 shader 也用這一份**（RP-1）：B2 的遊戲 shader include `Lighting.hlsli` 就拿到同樣的光——Q3 的「Blinn-Phong 由作者寫」走的就是這條路。
7. **頂點與法線**（RD-4 補、資料形式）：
   - `Vertex3D{position, normal, uv, tangent}`：48 bytes，tangent 是 `Vec4`（xyz＋w＝±1 的手性），**接在後面**（既有欄位的 offset 不變；Bevy 也是 `Float32x4`）。沒有 tangent 的頂點是 0。
   - 3D 的 vertex input 多 normal、tangent 兩個 location（**接在現有的 0～6 後面：7、8**，不重排）；`depth.vert` 照舊只綁位置。
   - `Mesh3DVarying` **在後面**多 `worldPosition`、`worldNormal`、`worldTangent`；`mesh3d.vert` 為所有材質算：法線用模型矩陣 3×3 的 **cofactor（伴隨矩陣的轉置＝inverse-transpose 乘上行列式）** 轉、正規化（不用另外傳矩陣：`Instance3D` 與 IN-1 的實例資料不變）；tangent 用模型矩陣 3×3 轉、正規化，w 乘行列式的正負號（Bevy `mesh_functions.wesl:95-114`）。unlit 不讀它們（DXC 剝掉）。
   - **偏離 Bevy**：Bevy 在 CPU 算 `local_from_world_transpose` 放進每個實例的 `MeshUniform`；gyo2 在 vertex shader 用 cofactor（Godot 在 shader 裡 `transpose(inverse(…))`）。理由：`Instance3D`（68 bytes，大地圖 S6）與 IN-1 不動；cofactor 只要三個外積。代價：每個頂點多一些運算。膠水：無。
   - fragment 裡照 Bevy：TBN 不再正規化、不做 Gram-Schmidt（`calculate_tbn_mikktspace`）；法線圖照 OpenGL 慣例（綠色朝上，第 7 節），`flipNormalMapY` 給 DirectX 慣例的圖；tangent 長度是 0 時不套法線圖（用幾何法線）。
   - **CPU 蒙皮**：`SkinVertices` 的法線改成 inverse-transpose（cofactor）、tangent 用矩陣轉、w 乘行列式的正負號（`[p3-skin-normal]` 的改法見第 19.4 節的表）。
8. **tangent 的產生**（model；MD-2、MD-6 補；Q-B4-3）：
   - `Model::Mesh::tangents`：空，或一個頂點一個 `std::array<float, 4>`（xyz＋w）；`Validate` 多一條：不是空也不是一頂點一個、或有非有限值 → `BadMesh`（同 uv 的規則）。
   - `Model::GenerateTangents(Mesh&)`：純函式，MikkTSpace；要三角形、法線、uv，缺一就不產生（回報沒產生，不是錯誤）。產出後照 gyo2 的座標（左手、uv 原點左上）換成「`B = w × cross(N, T)` 指向 uv 的 v 減少的方向（貼圖的上方）」——Bevy 為右手座標把 w 反號（`mikktspace.rs:126-129`），gyo2 是左手、v 向下，**正負號在實作時以測試定（第 19.5 節的解析案），不照抄 Bevy 的反號**。
   - FBX loader：網格有法線與 uv 就產生（同 Godot 的 `ensure_tangents` 預設；Bevy 只在材質有法線圖時，但 `Model::Material` 沒有法線圖的欄位，loader 不知道）。**不讀檔案裡的 tangent**：一律以 MikkTSpace 產生，保證和烘法線圖的那一套一致、不必驗證 FBX 的手性換算（Bevy、Godot 都優先用檔案的；RC-B4-2）。代價：每個頂點 16 bytes、載入時多算一次。
   - 作者自己做的網格（`voxel_map`、`BoxModel`、`ArenaMap`）：作者要法線圖就呼叫 `GenerateTangents`；這批不改它們（PvP 卡照模式配置接）。`MeshVertices` 抄 tangent（沒有的是 0）。
   - **MikkTSpace 的程式從哪來**是 Q-B4-3（**已定 A**：抓參考實作的兩個檔，只從官方來源下載，放 model 的 adapter，同 ufbx 的 MD-1 做法：釘 commit＋SHA-256、私有連結、標頭只在 `src/adapters/mikktspace/`）。MD-1、MD-5 的連結清單跟著改。
9. **TONEMAP_IN_SHADER 與 U1**：只有打光的 `standard.frag` 在 shader 裡 tonemap；B1 的 unlit 與 `StandardMaterial{unlit}` 不 tonemap（U1）。Bevy 的 `tonemaps_in_shader` 條件（第 16.1 節，含「畫到 Image 的相機也跑 tonemapping pass」）不照搬：gyo2 的分法只看目標的 `ColourSpace`（bytes 的目標在 shader 裡、線性的經 pass），同 B1 的 variant 規則。
10. **和 B2 的協調**（B2 卡 `v8-arch-gyo2-render-b2`；修訂 1：使用者把 Q-B2-2 改成 C——遊戲的 HLSL 當資源放 `assets/<遊戲>/`、catalog 直接指 HLSL、建置時由 asset 處理卡做的轉檔編譯，B2 等那張卡合併後才實作，HANDOFF `v8-arch-gyo2-render-b2-q2-shader-as-asset`、`-asset-processing-card`）：
    - **B4 定、B2 用**：`Mesh3DVarying` 多的三個欄位、`Lighting.hlsli` 與兩個 storage buffer 的 ABI、`MaterialTexture::format`。接受規則（fragment storage buffer 0／1／2 個＝Engine 的光，其他是錯）定在 `ShaderAbi.hpp`，B4 的後端用它斷言內建 shader。
    - **改走 C 之後要調的兩點**（卡片判；交 B2 卡照它寫）：
      - **反射的比對在轉檔時做**：遊戲 shader 不再經 CMake 的 shader 工具，而是在 asset 處理的轉檔那一步編譯、讀反射；那一步（或 `ShaderData` 載入時）要用 `ShaderAbi.hpp` 的同一條接受規則，對不上是資料錯誤、照 RC-B1-7 跳過計數（材質來自檔案，不斷言）。規則只有一份，B4 不另寫。
      - **轉檔要看得到 Engine 的 ABI 標頭**：`assets/<遊戲>/` 的 HLSL `#include` 的 `Mesh3D.hlsli`、`Lighting.hlsli`、`Color.hlsli`、`Tonemapping.hlsli` 在 `engine/modules/render/shaders/`。轉檔時 include 路徑要有它（同現在 `sdl_gpu` 編內建 shader 的做法）；標頭照舊只有 Engine 這一份，不複製進 `assets/`（RD-4：兩邊一起改）。這是 B2／asset 處理卡要接的，B4 不改轉檔。
    - **`MaterialTexture::format` 不受 C 影響**：取樣格式是每次使用的（同一張圖可以 sRGB 與 bytes 各用一次，第 5 點），材質檔的貼圖欄位照樣帶 `format`。之後 F1 在轉檔時壓成 KTX2（BC7 的 sRGB／linear 是檔案自己的格式）時，「每次使用的格式」和「檔案的格式」會碰在一起——在 F1 解（RC-B4-11）。
    - **B4 不用 B2 的東西**：`standard*.frag` 是 Engine 內建的 shader，照 B1 的路嵌進 `sdl_gpu`（不經 `ShaderData`、材質檔、asset 處理），不受 Q-B2-2 改 C 影響。`StandardMaterial` 的材質檔（具名參數）是 B2 之後的事（RC-B4-8）。所以 B4 不等 asset 處理卡，大概會比 B2 先合併；B2 照合併後的 ABI 寫。
    - 同檔：兩張卡都改 `ShaderAbi.hpp`、`Mesh3D.hlsli`、`RenderCommands.hpp`、`GPUDevice.cpp`、本文件；後合併的那一張 fetch＋merge gyo2 解衝突（不 rebase）。章節：B2 用第 18 節、B4 用第 19 節。共享筆記 `gyo2-render-b4-coordination.zh-Hant.md`。
11. **預設曲線改成 `SomewhatBoringDisplayTransform`**（Q-B4-2 已定 B；RC-A4-7 由此解）：`Tonemapping::method` 的預設（`Drawables.hpp:144-148`）從 `None` 改成 `SomewhatBoringDisplayTransform`，註解改寫理由（有了 Bevy 單位的打光，`None` 會把受光面截白；LUT 的曲線做好時看 RC-A4-1）。影響：沒放 `Tonemapping` 的 Hdr 相機的 tonemapping pass，與沒放 `Tonemapping` 的相機上打光材質的 `TONEMAP_IN_SHADER`；不帶 Hdr 的 unlit 照 U1 不 tonemap，今天的畫面不變（沒有遊戲開 `Hdr`）。RD-14 的「預設 `None`」跟著改。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| clustered forward（4096 個 cluster） | 每個 view 一份表（視錐外的丟掉、點光＋聚光最多 256、方向光 10），照 Bevy 沒有 storage buffer 時的退路排序與截斷 | RC-RP2（使用者沒有推翻的卡片判）；Godot Mobile 也不分 cluster | 超過上限計數 |
| `bevy_light`（元件、cluster）＋`bevy_pbr`（抽取、材質） | 元件在 `render`，抽取在 `mesh_render` | 不開新 Module；光現在只照網格 | 無；RC-B4-10 |
| metallic_roughness 與 occlusion 兩個貼圖 | 一個 `ormTexture` | Q4（使用者定的 `_ORM`）；同 Godot `ORMMaterial3D` | 無 |
| 法線矩陣在 CPU 算、放進每個實例 | vertex shader 用 cofactor | `Instance3D`、IN-1 不動；同 Godot 在 shader 裡算 | 無 |
| 檔案有 tangent 就用 | 一律 MikkTSpace 產生 | 一種來源、和烘法線圖的同一套；不驗證 FBX 的手性換算 | 無；RC-B4-2 |
| 只在材質有法線圖時產生 tangent | 有法線與 uv 就產生 | `Model::Material` 沒有法線圖欄位；同 Godot 的預設 | 每頂點 16 bytes |
| 光的顏色 `Color`（任意空間） | `Color8`（sRGB bytes） | gyo2 作者面對的顏色都是 `Color8`；亮度在強度欄位 | 抽取時解碼 |
| unlit 也 tonemap | 不 tonemap（U1） | 使用者定的 | 無 |
| `TONEMAP_IN_SHADER` 看相機的設定與目標 | 只看目標的 `ColourSpace` | B1 的 variant 規則 | 無 |

**和 Godot 比**：光的上限與「不分 cluster」近 Godot Mobile（但 Godot 是每個物件 8 盞、gyo2 是每個 view 256 盞：每個物件一份要每個 draw 一份資料，會打散 instancing——RC-B4-7）；法線矩陣在 shader 裡算同 Godot；一張 ORM 同 `ORMMaterial3D`；tangent 在匯入時產生同 Godot，但 Godot 4.8 改用 meshoptimizer、不是 MikkTSpace。**光的單位與 Godot 不同**：Godot 預設無單位、能量×π（能量 1 的白光正對白色面＝1），gyo2 照 Bevy 的物理單位——見第 19.10 節 Q-B4-2 的數字。

### 19.4 判定（合併前）

- **L1**（cpu，`render.data`）：光的元件與 `Exposure` 的預設（Bevy 的值）、`Scale()`；`StandardMaterial` 的預設；`StandardMaterialOf` 的形狀（shader 名字兩對、貼圖的順序與格式、沒有的是白、參數每個 lane、flags）；`unlit` 時換 shader、參數照樣；`MaterialTexture::format` 的預設是 `Rgba8Unorm`（B1 的材質不變）；`Vertex3D` 的 offset 與 stride（`[rd-abi-*]`）。
- **L2**（cpu，`render.pipeline3d`）：`Queue3d` 給每台相機的 `ViewLighting`：layers 沒交集的光不在、範圍的球在視錐外的不在、和視錐相交但中心在外的在；排序（方向光照實體；點光在聚光前、同種照實體）；超過 10／256 時截斷且計數；表頭（相機位置、`exposure`、環境光、曲線）；換算（lumen÷4π、聚光的 scale／offset、方向＝前方、顏色解碼）。`MeshVertices` 帶 tangent（沒有的是 0）；`SkinVertices` 在非等比縮放下的法線＝inverse-transpose、tangent 跟著轉、鏡射時 w 反號。
- **L3**（cpu，`render.extract`）：`ExtractLights` 抽三種光與環境光（相機的 `AmbientLight` 取代 `GlobalAmbientLight`、都沒有時是預設）；`Exposure` 抽進 `ExtractedCamera`（沒有元件＝9.7）；同一張圖以 sRGB 與 bytes 兩種格式用時是兩張貼圖、同格式只建一次；`MeshRenderStatus::LightsDropped`。
- **L4**（cpu，model）：`GenerateTangents` 的解析案——平面四邊形（u 向右、v 向下）的 tangent＝世界的 u 方向、`B = w × cross(N, T)` 指向貼圖的上方；u 鏡射時 w 反號；uv 轉 90° 時 tangent 跟著轉；沒有 uv 或法線時不產生；`Validate` 的新規則；範例 FBX 經 loader 有 tangent、長度 1、和法線正交（誤差內）。
- **L5**（shader，`sdl_gpu.shaders`）：`standard*.frag`、`standard_unlit*.frag` 嵌進去、資源數和 ABI 一致（4 個 sampler、1 個參數 uniform、storage buffer 2 個（unlit 0 個）、不宣告 `LinearColourUniform`）；`mesh3d.vert` 的 vertex input 數。
- **L6**（gpu，`sdl_gpu.lighting`，Lavapipe——CI 與 Linux 主機都明確指定 `lvp_icd`，第 19.5 節；第 5.1 節的驗收）：16×16 的受光面，**方向光、點光、聚光、環境光各一案**，像素和 `PbrReference` 的值差 ≤ 2（bytes 目標、曲線 `None`、在 shader 裡編碼）；Hdr 相機（線性 variant＋tonemapping pass）同一場景差 ≤ 2；**法線圖翻轉受光的一側**（綠色朝上的圖在上方的光下比下方的光亮，`flipNormalMapY` 反過來）；非等比縮放的面的亮度照 inverse-transpose 的法線；ORM 的 R／G／B 各自只改 AO／roughness／metallic；emissive；`Exposure` 加 1 時打光的部分減半、unlit 不變；`unlit` 旗標的像素＝baseColor×貼圖；點光的 range 外是只有環境光；聚光錐外是只有環境光；沒有 tangent 的網格套法線圖時＝沒有法線圖。
- **L7**（gpu）：B1 前與 B1 的畫面不變——`sdl_gpu.pass3d`、`sdl_gpu.hdr`、`sdl_gpu.material` 原樣通過（`Vertex3D` 變 48 bytes、`Mesh3DVarying` 變長之後，unlit 的像素不變）。
- **L8**（Metal，本機 Mac）：`sdl_gpu.lighting`、`sdl_gpu.material`、`sdl_gpu.pass3d` 在 Metal 上跑一次（CI 沒有 macOS 的 GPU 像素；小 target，不是重 GPU 量測）。結果記 dev_log；不是 CI 的判定。
- **L9**：既有測試照過（`render.*`、`camera.module`、`sdl_gpu.*`、`ui.*`、model 的測試、`object_fps_pvp.*`）；第 19.5 節的突變全部 killed。

**容許差**：CPU 參考對 GPU 的 ±2 byte：BRDF 有 `pow`、`exp`、`sqrt` 與 multiscatter 的近似，GPU 的超越函式精度比 tonemapping 那批（±1）多一層；刺激選在曲線的平緩處（不在聚光錐的邊緣、不在 range 的截斷處），邊緣另以「比亮處暗／等於只有環境光」判。實作時若 Lavapipe 上 ±2 不夠，停下報實測（第 19.8 節），不放寬。

**既有判定的改動**（改判定的檢證：每一項寫守的性質、放寬面、收緊面、另有判定守著、證據）：

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| `[p3-skin-normal]`（`Pipeline3dTests.cpp:316`，「normals follow the rotation part, normalized」） | 蒙皮後的法線方向對、長度 1 | 無：案裡是純平移的矩陣，旋轉部分與 inverse-transpose 相同、期待值不變；只改訊息文字 | 新案：非等比縮放下法線＝inverse-transpose（原本的寫法在這裡錯） | L2 的新案 | 改前改後同一組期待值 |
| `[rd-abi-*]` 裡 `Vertex3D` 的大小（`static_assert(sizeof(Vertex3D) == 32)`，`RenderCommands.hpp:135`；`Pipeline3dTests.cpp:345` 用 `sizeof` 算位元組） | 頂點的排法兩邊一致 | 無：既有欄位的 offset 不變，32 → 48 是加欄位 | tangent 的 offset 32 進 `static_assert` | L1；`sdl_gpu.pass3d` 的像素 | `:345` 用 `sizeof`，期待值跟著型別 |
| `Validate`「BadMesh」各條件（`AnimationTests.cpp:159-169`） | 網格的形狀不對時拒絕 | 無 | 多一條 tangent 的規則 | L4 | 既有各條件原樣 |
| FBX 範例檔的網格比對（`Bits`，`FbxLoaderTests.cpp:188-210`） | 同樣的 bytes 得到同樣的模型（AS-3） | 無：比的是兩次載入、各執行緒的結果相同（`:570-578`），不是固定值 | `Bits` 多序列化 tangent（tangent 也要逐位元相同） | MD-6 的「same model for the same bytes」 | `:570-578` 只和同一次執行的第一次載入比 |
| `[tm-default]`（`tests/common/render/TonemappingTests.cpp:86`）＋突變 `tm-default-method`（`hdr_mutations.json:6`） | 預設曲線是定好的那一條 | 無：期待值從 `None` 換成 `SomewhatBoringDisplayTransform`，是使用者定的改（Q-B4-2 B），不是放鬆 | 無 | 曲線本身的式子由 `[tm-curve-*]` 守；GPU 的案都明寫曲線、不依賴預設（第 16.9 節） | 只改期待值與訊息；突變只改 find／what |

沒有任何既有判定被放寬或刪掉。

### 19.5 測試與突變

- **測試**：新 `tests/common/render/LightingTests.cpp`（`render.data`／`render.pipeline3d` 各案，L1、L2）；`PipelineWorldTests.cpp`（`render.extract`）三案；`tests/common/render/PbrReference.hpp`（CPU 參考，倍精度，照 Bevy 的式子）；model 的 `AnimationTests.cpp`（`Validate`）與新 `TangentTests.cpp`（L4）、`FbxLoaderTests.cpp` 一案；`SDLGPUTests.cpp`（`sdl_gpu.shaders`）一案；新 `plugins/sdl_gpu/tests/LightingTests.cpp`：`sdl_gpu lighting:` 約 12 案（ctest `sdl_gpu.lighting`，標籤 `gpu`）；測試用的法線圖、ORM 圖由測試在記憶體裡做（不加檔案）。
- **突變**：新 `tests/common/render/lighting_mutations.json`（render 與 sdl_gpu）與 `tests/common/model/` 的 tangent 突變。改的條文：新 RD-17、RD-18，補 RD-4、RD-16，model 的 MD-2、MD-6，共 6 條，**門檻 30**。預定 30 個（每個寫出別的抓不到的錯）：
  - 光（RD-17）：`Scale()` 少 ÷1.2；`Exposure` 的預設不是 9.7；lumen 沒 ÷4π；方向光的方向反號；range 的平滑截斷拿掉；聚光的 inner／outer 對調；光不看 layers；視錐只看球心；排序把聚光排在點光前；超過上限不計數；相機的 `AmbientLight` 不取代全域的；光的顏色不解碼；unlit 也乘 `Exposure`。
  - `StandardMaterial`（RD-18）：ORM 的 G／B 對調；AO 不乘環境光；F0 不是 0.16r²；metallic 不減 diffuse；`flipNormalMapY` 不看；沒有法線圖時仍讀白貼圖當法線；bytes 目標的 variant 不 tonemap；線性 variant 也 tonemap（兩次）；`unlit` 不看；emissive 的 exposure weight 混錯。
  - 頂點與 ABI（RD-4）：tangent 的 w 不乘（`B = cross(N, T)`）；法線用模型的 3×3 而不是 cofactor；tangent 的 location 讀到 normal；`SkinVertices` 不轉 tangent。
  - 貼圖格式（RD-16）：`ImageKey` 不含格式（sRGB 與 bytes 共用一張）；base 貼圖用 `Rgba8Unorm`。
  - model（MD-2、MD-6）：`GenerateTangents` 的 w 正負號反了；loader 不產生；`Validate` 不檢查 tangent 的數目。
  - Q-B4-1 已定 B，所以 `unlit` 那一個在內，共 30 個。超過門檻時先停下報數量與理由（A4 的先例）。
- **既有突變**（D184）：find 落在本批改過的程式裡的（`Queue3d`、`ExtractMeshes3d`、`MeshVertices`、`SkinVertices`、`RenderImages::Use`、3D 的 vertex input 與 pipeline、`RecordPass3D` 的綁定、`ExtractHdr` 周邊、`Validate`、`UfbxImport`）全部重跑，改了 find 的照 B1 的做法列在 dev_log。
- **在哪裡跑**（使用者 2026-11-30，`v8-arch-gyo2-linux-compute-render-b2-b4`；GPU 的分工是使用者同日「照這樣分工，轉給 B2 和 B4」，主會話轉交）：
  - 建置、cpu、shader、突變、gpu 的判定都在 Linux 主機 192.168.3.20 的 `~/Workspace/render-b4`（SSH 只用 `id_ed25519_karasu_yomi`＋`IdentitiesOnly`；不改主機設定，要 sudo 的交使用者）。
  - **gpu 的判定（L6、L7）只在 Lavapipe 上跑**，和 L1 linux-x64 同一個裝置，像素比對的結果才和 CI 一致；推上去之前先在這裡跑一遍。**明確指定裝置、不讓系統挑**：照 L1 的做法（`.github/workflows/cross-platform.yml:171-182`）找出唯一的 `lvp_icd*.json`、設 `VK_DRIVER_FILES` 與 `VK_ICD_FILENAMES` 指到它，`SDL_VIDEODRIVER=x11`、`xvfb-run`，並先存一份 `vulkaninfo --summary` 確認只看到 llvmpipe。主機上另有 `nvidia_icd.json`（驅動連不上，不處理），指定 ICD 就不會被挑到。
  - **AMD Radeon 680M（RADV）不當判定的對照**：真顯示卡的像素可能和 Lavapipe 差幾個值。只用來看效能（打光、點光數量對幀時間的影響，RC-RP2 的量測），或抓真顯示卡才會出現的問題。在 Radeon 上量效能屬於重 GPU 量測：開跑前先向主會話說明要跑什麼、影響多大，取得使用者同意（`warn-before-heavy-local-runs`）；結果只記 dev_log、不是判定。
  - Mac 只跑 L8 的 Metal。
  - 逾時一律由 Python 包、逾時殺整個行程群組。

### 19.6 DI 定稿

- **RD-17 光**（新）：光是來源 World 的元件（`DirectionalLight`、`PointLight`、`SpotLight`；`GlobalAmbientLight` 與相機的 `AmbientLight`），`world_render` 登記、渲染側只經 Extract 讀；單位照 Bevy（lux、lumen、cd/m²）、照實體的前方；每台相機一份表：layers 有交集、點光與聚光的範圍球不完全在視錐外，方向光照實體排序最多 10、點光與聚光照（種類、實體）排序最多 256，多的不畫、計數；`Exposure`（ev100，預設 9.7，`exp2(-ev100) / 1.2`）乘在打光的材質的光上，unlit 與 tonemapping pass 不乘。守衛：`render.data`、`render.pipeline3d`、`render.extract`、`sdl_gpu.lighting`；突變 `lighting_mutations.json`。
- **RD-18 `StandardMaterial`**（新）：內建的 PBR 材質是產生 `Material3d` 的函式（RD-16 的機制，RP-1）；BRDF 是 Bevy 的式子；貼圖 base、emissive、orm、normal 照順序、前兩張 sRGB 取樣；bytes 目標的 variant 在 shader 裡照相機的曲線 tonemap 再編碼，線性目標的寫線性的光；`unlit` 時換不打光的一對、不 tonemap（U1）。守衛：同上。
- **RD-4**（補）：`Vertex3D` 48 bytes（tangent 在 32）；3D 的 vertex input 加 normal（7）、tangent（8）；`Mesh3DVarying` 加世界的位置、法線、tangent，法線以 cofactor 轉；光的 ABI（兩個 fragment storage buffer，接在材質的貼圖之後；宣告 0／1／2 個）；`StandardMaterialParameters`。
- **RD-16**（補）：材質的每張貼圖帶取樣格式，`RenderImages` 以（圖、filter、格式）為鍵。
- **MD-2**（補，model 頁）：`Mesh::tangents` 是空或一頂點一個；**MD-6**（補）：FBX loader 在有法線與 uv 時以 MikkTSpace 產生 tangent、不讀檔案的；**MD-1、MD-5**（改）：MikkTSpace 只在 `src/adapters/mikktspace/`、私有連結，連結清單多一個（Q-B4-3 選 A 時）。
- **RD-14**（改）：預設曲線從 `None` 改成 `SomewhatBoringDisplayTransform`（Q-B4-2 B）。
- RP-1 由 RD-18 落實（作者用同一個材質機制＋`Lighting.hlsli` 換掉 PBR）；RC-A4-7 由 Q-B4-2 解。

### 19.7 RC

- **RC-RP2**（照舊）：一個 view 的光超過上限、或光的迴圈成為主要成本 → clustered forward（Bevy 的 `ClusterConfig`）。
- **RC-B4-1**：要球面光（`radius`）、面光、光的貼圖 → 加欄位與 Bevy 的 `compute_specular_layer_values_for_point_light`。
- **RC-B4-2**：要用 DCC 匯出的 tangent（作者的法線圖不是用 MikkTSpace 烘的）→ loader 讀 ufbx 的 `vertex_tangent`／`vertex_bitangent`，以 settings 選。
- **RC-B4-3**：作者覺得物理單位難調（關卡的燈要一盞盞調曝光）→ 加 Godot 式的無單位模式（能量×π、曝光倍率 1），由相機或專案的設定選。
- **RC-B4-4**：模型檔的材質要直接變成 `StandardMaterial` → `Model::Material` 加法線圖、ORM、emissive、roughness／metallic 的欄位（ufbx 的 material map），model 那一側做轉換函式。
- **RC-B4-5**：要 alpha mask（Bevy 的 `AlphaMode::Mask`）→ 參數加 cutoff、shader `discard`；prepass 也要（C4）。
- **RC-B4-6**：AO 或其他圖要第二套 uv、或要 clearcoat／transmission 等超過 4 張貼圖 → `StandardMaterial` 拆欄位；線性 variant 的 4 張上限是 RC-B1-3（這批的 shader 不宣告 `LinearColourUniform`，不受它限制）。
- **RC-B4-7**：很多光、每盞只照一小塊（每個 view 256 盞不夠又不值得 cluster）→ Godot Mobile 式的每物件光表（要每 draw 的資料，影響 IN-1）。
- **RC-B4-8**：`StandardMaterial` 要從材質檔讀（B2 的具名參數）→ 給 `StandardMaterialParameters` 一份 shader 描述，材質檔照名字給值。
- **RC-B4-9**：同一張圖兩種格式的兩份貼圖占用的記憶體成為問題 → 後端開不同格式的 view（SDL_GPU 能不能做要先查，第 4.4 節的〔未確認〕）。
- **RC-B4-11**（修訂 1）：F1 在 asset 處理的轉檔時把貼圖壓成 KTX2（BC7 的 sRGB／linear 是檔案自己的格式）→ 「每次使用的取樣格式」（`MaterialTexture::format`）和「檔案的格式」要定誰優先、對不上時怎麼報（Bevy 的 `ImageLoaderSettings::is_srgb`、Godot 匯入時定）。
- **RC-B4-10**：光要照網格以外的東西（2D 光、粒子、volumetric）→ 光的抽取從 `mesh_render` 搬到自己的 Module（Bevy 的 `bevy_light`）。

### 19.8 停止條件

- 實作需要改 Kernel、`camera`、net，或 object_fps_pvp 的程式 → 停下回報。
- `sdl_gpu.pass3d`、`sdl_gpu.hdr`、`sdl_gpu.material` 的期待值必須改才能過（unlit 的畫面變了）→ 停下回報，不改期待值。
- 第 19.4 節的表以外，有既有判定要放寬或刪掉 → 停下，照改判定的檢證寫五點交使用者。
- Lavapipe 上 L6 的 ±2 達不到、或 Metal 上和 Lavapipe 的結果差超過 ±2 → 停下報實測，不放寬。
- MikkTSpace 的 w 正負號、或 `mesh3d.vert` 的 cofactor 和 L4／L6 的解析案對不上，修兩輪還對不上 → 停下（先查別家，`copy-mature-solutions-first`）。
- SDL_GPU 的 storage buffer 在 Lavapipe／Metal 上做不到第 19.3 節第 6 點的排法 → 停下報實測與出處。
- 要做 B2 的東西（`ShaderData`、材質檔、具名參數）或 C 段的陰影才走得通 → 停下回報。
- 突變超過 30 個 → 停下報數量與理由。
- 要在 Radeon（RADV）上量效能、或任何重 GPU 量測 → 先向主會話說明內容與影響，等使用者同意再跑。
- 時間超過估計的 1.5 倍（54 h），或單一問題超過 2 小時 → 停下回報（`time-box-and-decision-gate`）。

估時：28～36 h（未量；比第 5.1 節的 24～36 h 多 tangent 的依賴與光的 ABI）。

### 19.9 不做

陰影（C1、C2）；skybox、IBL、反射探針（C3；環境光只有 `AmbientLight` 的一個顏色）；SSAO（C4）；clustering（RC-RP2）；球面光、面光、光的貼圖、volumetric（RC-B4-1）；lightmap 與 UV1（RC-RP4）；clearcoat、anisotropy、transmission、parallax、alpha mask、uv transform（RC-B4-5、RC-B4-6）；霧（D1）；`Model::Material` 的 PBR 欄位與自動轉換（RC-B4-4）；`StandardMaterial` 的材質檔（RC-B4-8，B2 之後）；Blinn-Phong（作者用 B2 寫，Q3）；`voxel_map`、`BoxModel`、`ArenaMap` 呼叫 `GenerateTangents`、PvP 開打光（PvP 卡照模式配置接）；2D 的光（第 8 節）。

### 19.10 交使用者的選項

只列和 Bevy（主參考）或使用者之前的決定不同、要你定的三題；其他寫在第 19.3 節的表，是卡片判、可推翻。

1. **Q-B4-1 `StandardMaterial` 要不要帶 unlit 旗標**（第 5 節的待問；B1 時定「先獨立、B4 再問」）：
   - **已定：B**（使用者，2026-11-30，經 side chat 轉主會話；原話「Q-B4-1：照建議」；HANDOFF `v8-arch-gyo2-render-b4-q1-q3`）。兩種 unlit 在有顏色時乘法的空間不同（`UnlitMaterial` 照 bytes、`StandardMaterial{unlit}` 在線性空間），寫進兩邊的註解。下面留比過的三個選項。
   - **A 維持 B1**：`StandardMaterial` 沒有 `unlit`。不打光的用 `UnlitMaterial` 或不給材質的 `Mesh3d`。最少；但和 Bevy 的 `unlit`、Godot 的 `SHADING_MODE_UNSHADED`、glTF 的 `KHR_materials_unlit` 不同形：之後讀 glTF 時要把 unlit 的材質分到另一個函式。
   - **B（建議）旗標放在 `StandardMaterial` 的資料上**：產生材質的函式看到 `unlit` 就換一對不打光的 shader（`standard_unlit*`），shader 裡不分支（B1 的「variant 離線編」）。B1 的 `UnlitMaterial` 與沒有材質的 `Mesh3d` 不動、畫面不變。作者面對的形狀和 Bevy、Godot、glTF 一樣。代價：有兩種 unlit——有顏色時乘法的空間不同（`UnlitMaterial` 照 bytes 乘、為了今天的畫面不變；`StandardMaterial{unlit}` 在線性空間乘，同 Bevy），要寫在註解；多一對 shader。
   - **C 照 Bevy 字面、合成一個**：拿掉獨立的 `UnlitMaterial`，沒有材質的 `Mesh3d` 改畫 `StandardMaterial{unlit}`。只有一種 unlit；但有顏色的 unlit 畫面會變（照 bytes 乘改成線性空間乘），推翻 B1「現在的畫面不變」，`sdl_gpu.pass3d` 的期待值要改。
2. **Q-B4-2 RC-A4-7：有了打光之後，預設的 tonemapping 曲線**（A4 定 `None`、B4 再問，第 16.9 節）。**已定：B `SomewhatBoringDisplayTransform`**（使用者，2026-11-30，經 side chat 轉主會話；原話「照建議。」；HANDOFF `v8-arch-gyo2-render-b4-q1-q3`；設計在第 19.3 節第 11 點）。下面留比過的選項與數字。**前提是光照 Bevy 的單位與 `Exposure` 預設**（第 19.3 節第 1、2 點，卡片判）：預設的太陽（10 000 lux）在預設曝光（ev100 9.7，倍率 0.001）下，正對太陽的白色面約是 **3.2**（10 000 × 0.001 ÷ π），18% 灰約 0.57。用 Bevy 的式子算成輸出的 byte（`TonemappingReference.hpp` 的式子；sRGB 編碼後）：

   | 線性的值 | `None` | `SomewhatBoringDisplayTransform` | `KhronosPbrNeutral` | `AcesFitted` |
   |---|---|---|---|---|
   | 0.18（unlit 的灰） | 118 | 111 | 105 | 91 |
   | 1.0（unlit 的白） | 255 | 205 | 240 | 206 |
   | 0.57（太陽下的灰） | 199 | 174 | 193 | 174 |
   | 1.6（太陽下的白、斜 60°） | 255 | 228 | 249 | 225 |
   | 3.2（太陽下的白、正對） | 255 | 247 | 253 | 241 |

   - **A 維持 `None`**：作者要打光就自己選曲線。預設的太陽下，白色面在受光角 72° 以內全部截成 255、看不出明暗。
   - **B（建議）改成 `SomewhatBoringDisplayTransform`**：Bevy 預設 `TonyMcMapface` 的同一位作者、不需要 LUT 的那一條（Bevy 的說明：暗部與中間調的色相變化小、亮部的色相變化大、亮部去飽和，`bevy_render/src/view/mod.rs:314-319`）。打光的亮部留得住明暗（3.2 → 247、1.6 → 228）。代價：開了 `Hdr` 的 unlit 畫面中間調也變暗（1.0 → 205）——今天沒有遊戲用 `Hdr`（`git grep`），不帶 `Hdr` 的 unlit 照 U1 不 tonemap，所以今天的畫面不變。LUT 的曲線做好時（RC-A4-1）再看要不要換成 `TonyMcMapface`。
   - **C 改成 `KhronosPbrNeutral`**：0.76 以下幾乎原樣（`Hdr` 的 unlit 幾乎不變：1.0 → 240），只壓亮部；但亮部很快就貼近白（1.6 → 249、3.2 → 253），明暗不太看得出來。Bevy 的說明是「對比高、壓灰，為商品展示設計」（`view/mod.rs:338-343`）。
   - 參考：如果你想要 Godot 式的「能量 1 的白光正對白色面＝1」（無單位、曝光倍率 1），`None` 就夠用——那是推翻第 19.3 節第 1、2 點的卡片判，記在 RC-B4-3；要的話說一聲，我改宣告。
3. **Q-B4-3 MikkTSpace 的程式從哪來**（新的外部依賴，要下載）：
   - **已定：A**（使用者，2026-11-30，經 side chat 轉主會話；原話「可以照建議。」；HANDOFF `v8-arch-gyo2-render-b4-q1-q3`）。使用者同意實作時下載 `mikktspace.c`、`mikktspace.h` 兩個檔：**只從官方來源**（作者 Morten Mikkelsen 的 GitHub `mmikk/MikkTSpace`）下載，不從鏡像或別的 repo（含 Godot、Blender 帶的副本）抓；照 ufbx 釘 commit＋SHA-256，commit 與 hash 寫進 PR。下面留比過的三個選項。
   - **A（建議）抓參考實作**：Morten Mikkelsen 的 `mikktspace.h`、`mikktspace.c`（zlib 授權〔知〕；Bevy 的註解說 Blender、Unity、Unreal、Godot 都用 MikkTSpace 的做法，`bevy_pbr/src/render/pbr_functions.wesl:150-153`；Bevy 的 `bevy_mikktspace` 是它的移植〔知〕），照 ufbx 的做法：釘 commit＋SHA-256、`third_party/mikktspace/`、只被 model 私有連結、標頭只在 adapter（MD-1 的做法）。下載在核准後、實作時做；commit 與 hash 寫進 PR。
   - **B 自己移植**（Bevy 的做法）：不加依賴；但整份 C（約 1 800 行〔知〕）要自己轉、自己對照，錯了很難看出來（法線圖只會「有點怪」）。
   - **C 用 meshoptimizer 的 `meshopt_generateTangents`**（Godot 4.8 的做法）：要 MikkTSpace 相容得開 `meshopt_TangentCompatible`（它自己說品質較差）；為一個函式引入整個函式庫。

**卡片判、和別家不同**——下列六件**已定，照卡片判**（使用者，2026-11-30，經 side chat 轉主會話；原話「轉過去。」；HANDOFF `v8-arch-gyo2-render-b2-b4-self-judged`）：不分 cluster、每個 view 點光＋聚光 256 盞、方向光 10 盞、多的計數；光的抽取放 `mesh_render`；一張 `ormTexture`；tangent 一律 MikkTSpace 產生、不讀檔案的；光的單位與 `Exposure` 照 Bevy；`StandardMaterial` 的 cull 預設 `Back`。其餘仍是卡片判、可推翻（轉交的清單沒列到的：法線矩陣用 cofactor、有法線與 uv 就產生 tangent、光的顏色是 `Color8`）。原文留在下面：

原文：不分 cluster、每個 view 點光＋聚光 256 盞、方向光 10 盞，多的計數（RC-RP2）；光的抽取放在 `mesh_render`、不開新 Module（RC-B4-10）；一個 `ormTexture`（Q4）；法線矩陣在 vertex shader 用 cofactor（`Instance3D` 不動）；tangent 一律 MikkTSpace 產生、不讀檔案的（RC-B4-2）；有法線與 uv 就產生（同 Godot）；光的顏色是 `Color8`；`StandardMaterial` 的 cull 預設 `Back`（同 Bevy；`Mesh3d` 的 `None` 不變）；光的單位照 Bevy（lux、lumen、cd/m²）、`Exposure` 照 Bevy（Q-B4-2 的前提）。

### 19.11 修訂 1：使用者的決定與 B2 改走 C 之後（2026-11-30）

**這不是動工前核准**：核准等使用者本人在主會話說。下面是 side chat 審 #396 的決定（主會話記進 HANDOFF，gyo2 `077f76f8`）。

| 題 | 決定 | 原話 | HANDOFF | 改了 |
|---|---|---|---|---|
| Q-B4-1 | B：`StandardMaterial` 加 `unlit` 旗標、換一對不打光的 shader；兩種 unlit 的差別寫進註解 | 「Q-B4-1：照建議」 | `v8-arch-gyo2-render-b4-q1-q3` | 第 19.10 節 |
| Q-B4-2 | B：預設曲線 `SomewhatBoringDisplayTransform` | 「照建議。」 | 同上 | 第 19.3 節第 11 點、第 19.4 節的表加 `[tm-default]`、第 19.6 節 RD-14 |
| Q-B4-3 | A：下載 `mikktspace.c`／`.h`，只從官方來源，釘 commit＋SHA-256、寫進 PR | 「可以照建議。」 | 同上 | 第 19.3 節第 8 點、第 19.10 節 |
| 卡片判六件 | 照卡片判 | 「轉過去。」 | `v8-arch-gyo2-render-b2-b4-self-judged` | 第 19.10 節末 |

**B2 改走 C 的影響**（HANDOFF `v8-arch-gyo2-render-b2-q2-shader-as-asset`、`-asset-processing-card`；卡片判，第 19.3 節第 10 點）：B4 的內建 shader 不受影響；storage buffer 的接受規則照舊只在 `ShaderAbi.hpp` 一份，改由遊戲 shader 的轉檔那一步（或 `ShaderData` 載入）用它；轉檔的 include 路徑要有 `engine/modules/render/shaders/`；`MaterialTexture::format` 不變，和 F1 轉檔的格式怎麼對在 RC-B4-11。B4 不等 asset 處理卡。

**突變**：`tm-default-method` 只改 find／what（既有突變的改寫，不算新的），預定數與門檻不變（30／30）。


### 19.12 實作時補上或和上面不同的地方（2026-11-30，卡片判）

動工前核准：使用者 2026-11-30 在主會話說「核准」（head `77c8ec3f`；HANDOFF `v8-arch-gyo2-render-b2-b4-punch-approved`）。照第 19.3 節實作；下面是宣告沒寫到、實作時才定的。都不改第 19.6 節的 DI，也沒有放寬任何既有判定（第 19.4 節的表照舊，只多了 `[tm-default]` 那一列，修訂 1 已寫）。

1. **`GenerateTangents` 會拆頂點**：MikkTSpace 的標頭明寫結果是每個角一份、「不要用既有的 index 表平均或覆寫」（`mikktspace.h` 的 `m_setTSpaceBasic`）。所以同一個頂點的角拿到不同 tangent（鏡射的 uv 接縫）時，為每個多出的 tangent 複製一份頂點（位置、法線、uv、joint、權重都抄），索引指向複製的那份；其他頂點與順序不動。同 Godot 的 `SurfaceTool::generate_tangents(true)`（split）；Bevy 是直接覆寫（`bevy_mesh/src/mikktspace.rs`），在鏡射接縫上會錯。判定 `[tg-split-*]`。
2. **MikkTSpace 的來源**：作者的 repo `github.com/mmikk/MikkTSpace`，commit `3e895b49d05ea07e4c2133156cfa94369e19e409`（2020-03-25，master 的最新）；`mikktspace.h` SHA-256 `17fc433894f24c73753d548086cc4d8c5c0379f4a6edfb98b5da243e4f0bc3d0`、`mikktspace.c` SHA-256 `de87e74107df766ce68108801262bd8d53899414236b59810509a8fc2a51e288`（`third_party/mikktspace/CMakeLists.txt`，同 ufbx 的做法）。它的 target 關掉警告（`-w`／`/w`）：L1 的警告計數連 `_deps/` 的檔案都算，而那份程式不是我們能改的。
3. **退化的 uv**：uv 面積是 0 的三角形，MikkTSpace 給的是備用值（不在表面上）。範例 FBX 的部分面就是這樣，所以「tangent 和法線正交」只對有 uv 面積的三角形的角判（`[mf-tangents-in-surface]`）。沒有 uv 的網格不產生 tangent（`[mf-no-uv-no-tangents]`）。
4. **光的暫存器**：HLSL 的巨集不能算 `t[n + 1]`，所以第 19.3 節第 6 點的 `GYO_LIGHTING_FIRST_REGISTER` 改成兩個：`GYO_LIGHTING_VIEW_REGISTER`、`GYO_LIGHTING_POINTS_REGISTER`（沒定義就 `#error`）。上限 10／256 放在 `LightingLimits.h`，C++ 與 HLSL 共用一份（同 `TonemappingMethods.h`）。
5. **`StandardMaterial{unlit}` 只有 base 一張貼圖**：unlit 的 shader 只取 base，DXC 會把沒讀的貼圖剝掉，sampler 數就和四張對不上（後端斷言）。所以 `StandardMaterialOf` 在 unlit 時只給 base；其他三張也就不載入。參數的排法不變。
6. **兩面受光**：Bevy 有 `double_sided` 與 `cull_mode` 兩個欄位（文件說兩者要一起設）；gyo2 只看 `cull`：`None`＝兩面都畫、背面的法線反過來照（參數 flags 的 z）。一個欄位、不會設成矛盾的組合。
7. **相機的位置**：`LightsFor` 從 `CameraView::viewFromWorld` 的反矩陣取，不在 `ExtractedCamera` 多一個欄位。
8. **`ImageKey` 的格式**由 `ExtractMaterial` 填（`ResolveImage` 的介面不變，2D 照舊 `Rgba8Unorm`）。第 19.7 節 RC-B4-9 的前提更正：SDL_GPU 3.4 沒有「同一張貼圖開另一種格式的 view」，A1 已經查過（第 13.1 節、`TextureDesc::format` 的註解），所以兩份貼圖是唯一的做法；RC-B4-9 改成「記憶體成問題時，改由打包工具（F1）把圖分成 sRGB 與 linear 兩種檔案」。
9. **後端的光**：每個有打光 draw 的 `Pass3D` 一對 storage buffer（`State::lightBuffers`，第 k 個這種 pass 用第 k 對，不夠就長），每幀 cycle 上傳一次；點光的 buffer 至少一個元素（storage buffer 不能是空的，數目在表頭）。pass 對 buffer 的對應用 `std::size_t` 的 sentinel，不用 `std::optional`：GCC 14 對 `optional` 當 vector 索引報 `-Wmaybe-uninitialized`（誤報），會讓 L1 的警告計數失敗。
10. **突變**：`lt-exposure-unlit`（「unlit 也乘 Exposure」）做不出來：unlit 的 shader 不宣告光的 buffer，讀不到曝光，`[gl-abi-resources]` 判它的 storage buffer 是 0。換成 `lt-exposure-ignored`（打光的光沒乘曝光）。另把「base 貼圖用 `Rgba8Unorm`」單列（`sm-base-format`）。新突變共 32 個（render／sdl_gpu 29、model 3），超過第 19.5 節寫的 30——那一節列的項目本身就是 32 項，總數筆誤 30→32。照停止條件報主會話；主會話暫定 A（保留 32 個，README 第 8 點的門檻是 7 條 × 5＝35），待使用者確認（HANDOFF `v8-arch-gyo2-render-b4-mutations-32`）；使用者選 B 時拿掉 `lt-exposure-default` 與 `sm-base-format`。既有突變有 6 個因為本批改寫了那幾行而照新程式改 find（守的性質不變）：`p2-filter-ignored`、`p3-skin-normal-unnormalized`、`g3-transform-world-ignored`、`g3-transform-order`、`p3-unbound-not-at-node`、`mb-ufbx-public`；`tm-default-method` 照修訂 1 改。
11. **測試的檔名**：render 的 CPU 案在 `tests/common/render/LightingTests.cpp`（`render.data`、`render.pipeline3d`），GPU 案在 `plugins/sdl_gpu/tests/LightingTests.cpp`（`sdl_gpu.lighting`，另含一個 `sdl_gpu.shaders` 的 ABI 案），model 的在 `tests/common/model/TangentTests.cpp`（新的 ctest `gyo_model_tangent_tests`）。

### 19.13 修訂 1：設計審查與純粹 Code Review 之後（2026-11-30）

審查兩份（主 checkout `build/evidence/v8-arch-gyo2-render-b4/`）：設計審查（Opus／high）Blocker 0、Should 3、Nit 5；純粹 Code Review（Fable／high）高 2、中 10、低 10。範圍都是 `origin/gyo2..69c259da`。以這裡為準的改動與不改的理由：

**改了的**（卡片判）：
1. **FBX 的 tangent 可以關**（設計 S2、純粹 M4）：`FbxSettings::tangents`（預設 true，同 Godot 的 `meshes/ensure_tangents`）；Match 不畫，可以關掉省 MikkTSpace 的時間與每頂點 16 bytes。產生移到規則 4（`Validate`）之前，產出的也照規則判。Data Contract 升成 `fbx` 第 2 版（model 頁第 3 節）。
2. **`GenerateTangents` 的前提與失敗**（純粹 M5）：index 不在範圍內、joint／weight 不是一頂點一個、MikkTSpace 失敗，都回 false、網格不動；沒有三角形用到的頂點給 (1, 0, 0, 1)。`[[nodiscard]]`。
3. **`range <= 0` 的點光與聚光不進表**（純粹 M6）：到不了任何地方；原本視錐把它當半徑 0、shader 當沒有截斷，兩邊矛盾。
4. **`Queue3d` 的 pass 帶相機的那一半**（設計 N3、純粹 M1 的一部分）：`ViewLightingOf(camera)`（相機位置、曝光、曲線）由 `Queue3d` 填，`LightsFor` 在它上面加光與環境光；只呼叫 `Queue3d` 的不會拿到錯的曝光與曲線。`ViewLighting` 自己的預設寫明是後端的恆等（不縮放、不加曲線）。
5. **上限只在一處截**（設計 N2、純粹 M9）：`LightsFor` 截並計數；`ToGpu` 只截方向光（固定 10 格的陣列，為了記憶體安全）；後端不再自己截點光、不改寫數目。
6. **後端**（純粹 M2、L7）：選 variant 的 `VariantOf` 一處，`ReadsLights` 與 `RecordMeshes` 共用；`boundLights` 改成 bool、兩個 slot 用 `kLightingViewSlot`／`kLightingPointsSlot` 放；有打光的 draw 卻沒有光時（只有斷言關掉時到得了）跳過並計數，不解參考空指標；vertex attribute 照 location 放（`at(location, …)`）；4 張貼圖的斷言與 lane 的寫入只在推 `LinearColourUniform` 時做（原本線性目標上一律寫 lane，貼圖超過 4 張會寫出陣列）。
7. **shader**（設計 N5、純粹 L1、L6、M7、H2 的一部分）：`StandardMaterialParameters.hlsli` 一份給打光與 unlit；`50 × 0.33` 收成 `kPbrF0Occlusion`；`mesh3d.vert` 的 `sign` 改名 `mirror`（遮住 intrinsic）；沒有法線（0）的網格用三角形自己的法線、轉向相機（原本 `normalize(0)` 得 NaN）；點光在 range 外直接跳過（衰減本來就是 0，省掉 BRDF）。
8. **名字**（設計 N1、純粹 L2）：`ExtractHdr` 改名 `ExtractCameraSettings`（它抽曲線、曝光與 Hdr 的 target）。
9. **測試**（純粹 M10、L10）：GPU 新一案：sRGB 的 base 貼圖、非白的實例色、emissive 貼圖（`[gl-textures-instance]`）、兩面受光的背面（`[gl-double-sided]`）、沒有法線的網格（`[gl-no-normal]`）；CPU：`range <= 0`（`[lt-no-range]`）、`Queue3d` 帶相機的那一半（`[lt-queue-camera]`）、FBX 的 `tangents` 設定與關掉（`[mf-settings-tangents*]`、`[mf-tangents-off]`）、`GenerateTangents` 的前提與沒用到的頂點（`[tg-unnamed]`）。清掉沒用的 `Expectation`、`* 1.0`；`WithNormalMap` 用真的圖。
10. **突變的修正**（第一輪 20/29）：測試名有逗號、或 `cases` 裡有逗號，doctest 的 `-tc` 把逗號當分隔、一個案也沒跑，判成 survived（`lt-exposure-formula`、`lt-exposure-default`、`sm-f0`、`sm-normal-without-map`）→ 新測試名的逗號改成分號、`cases` 寫全名；layers／視錐那一案先撞到沒標籤的 `REQUIRE`（`lt-layers`、`lt-frustum-centre` wrong_failure）→ 每個判斷各帶標籤；ORM 那一案的標籤是 `const char*` 陣列，doctest 印成「1」（`sm-orm-roughness`、`sm-occlusion`、`sm-metallic-diffuse` wrong_failure）→ 改成 `std::string`。`lt-range-falloff` 因 shader 在 range 外提早跳過，改由點光那一案的逐像素判（range 內接近邊緣處）抓。

**不改、交使用者的**（公開介面；兩份審查都提到）：
- **Q-B4-4 view 的資料放哪**（設計 S1、純粹 M1、M3）：光的 storage buffer 的 slot 0 現在放了相機位置、曝光、曲線（view 的屬性），B2 的遊戲 shader 會照這份 ABI 寫。第 19.14 節。

**不改、理由**（卡片判）：
- 純粹 H1（`Hdr` 開關改變 unlit 的外觀）、M8（兩個 unlit、flag argument）：使用者定的 U1（unlit 不 tonemap）、Q-B4-2（預設 SBDT）、Q-B4-1（`unlit` 旗標）的後果；記在 render 頁第 8.8 節，免得被當成 bug。
- 純粹 H2（256 上限、照 entity 留、逐像素全掃）：使用者 2026-11-30 照卡片判核准（不分 cluster、256／10、多的計數，HANDOFF `-render-b2-b4-self-judged`）；照 entity 留是 Bevy 的（`light.rs:1256-1267`：讓超過上限時每幀留同一組）。改成作者可選的排序或上限是 RC-B4-12。
- 設計 S3、純粹 L8（兩條「要不要解碼」）：目前正確；RC-B4-13。
- 設計 N4（鏡射的實例＋兩面受光用原始的 `SV_IsFrontFace`）：鏡射的實例連 cull `Back` 都會剔錯面（B1 起就是），要 Bevy 的每實例旗標（`MESH_FLAGS_SIGN_DETERMINANT_MODEL_3X3_BIT`）改 cull 與 front face，不是這一批；RC-B4-14。
- 純粹 L4（光的顏色 `Color8`、材質的 `float`）：光的強度在強度欄位、顏色是作者面對的 sRGB（同 `ClearColor`）；材質的 `baseColor` 和 `Model::Material` 同空間、方便作者轉。不統一。
- 純粹 L5（`tangents` 用 `std::array` 不用 `Vec4`）：同一個 struct 的 `vertexWeights` 也是 `std::array<float, 4>`；model 不依賴 `Vec4` 的有限檢查。不改。
- 純粹 L9（48-byte 頂點）：記下；大地圖的頂點壓縮在第 8 節的「不做」（B2 之後由大地圖線判）。
- 純粹 M10 的「參考與實作同源」：`PbrReference.hpp` 照 Bevy 的式子另寫一份倍精度的，GPU 案比的是兩份；寫死的已知數值（Bevy 跑出來的）沒有可用的來源（本機沒有 Bevy 的執行環境），記成缺口。
- 突變：使用者 2026-11-30 確認 32 個（由暫定改定案，HANDOFF `-render-b4-q4-mutations`）。本修訂多的 8 條判定由主會話判斷：照「契約要補、逐欄細項不補」分，挑守著契約、別的判定又抓不到的，最多 3 條（總數 35，門檻 35 以內），使用者看了可以推翻。補了 `lt-no-range-kept`（RD-17：range ≤ 0 不進表）、`lt-queue-no-camera`（`Queue3d` 的 pass 帶相機的那一半）、`mf-tangents-setting-unread`（MD-6：FBX 的 `tangents` 設定）；其餘 5 條不補，理由逐條在 dev_log。

**新 RC**：
- **RC-B4-11**（改寫）：F1 在轉檔時壓成 KTX2 → 每次使用的取樣格式和檔案的格式誰優先。另外：asset 處理卡的轉檔做好後，tangent 的產生移到轉檔那一步（同 Godot 在匯入時做，設計 S2）。
- **RC-B4-12**：光很多、超過上限的光很重要（近的、亮的被丟）→ 上限做成選項、排序鍵交作者（優先度欄位或比較函式），或 clustered forward（RC-RP2）。
- **RC-B4-13**：unlit 改成在線性空間乘（Bevy 的做法）的那一天 → 拿掉 `LinearColourUniform`、解除 RC-B1-3 的 4 張上限；「`Rgba8Unorm` 的意思由 shader 決定」寫進 RD-15／RD-16。
- **RC-B4-14**：鏡射的實例要剔對面、兩面受光要照對面 → 每實例的行列式正負號（Bevy 的 mesh flags），cull 與 front face 照它換。
- **RC-B4-15**：一台相機有多個 `Pass3D`（C 段的 prepass、透明）→ 光以相機為鍵上傳一次（Bevy 每個 view 一份），不跟著 pass 複製。

### 19.14 交使用者的選項（修訂 1）

1. **Q-B4-4 view 的資料（相機位置、曝光、曲線）放哪**：
   - **已定：A**（使用者，2026-11-30，經 side chat 轉主會話；原話「照建議。」；HANDOFF `v8-arch-gyo2-render-b4-q4-mutations`）。已照它改：`GpuViewLighting` → `GpuView`、HLSL 的 buffer `viewLighting` → `viewBuffer`，RD-4 寫明「slot 0＝view」；B2 卡已通知照新名字寫。下面留比過的三個選項。
   - **A（建議）維持一個 view 的 storage buffer，照內容改名**：slot 0 的 `GpuViewLighting` 改名 `GpuView`（view：相機、曝光、曲線；光的表頭：環境光、方向光、數目），RD-4 寫明「slot 0＝view」，B2 照它寫。不多 binding、不碰 uniform slot 的排法。和 Bevy 的衝突點：Bevy 的 `ViewUniform`（`bevy_render/src/view/mod.rs:747-748`）與 `Lights` 是兩個 binding；gyo2 是一個。膠水：無。代價：只要相機位置的 shader（霧）也要宣告這個 buffer。
   - **B 照 Bevy 拆開**：view（相機、曝光、曲線）改成 fragment uniform（材質參數之後的 slot），光的 buffer 只放光。和 Bevy 一致；但 uniform slot 的排法會和 B1 的 `LinearColourUniform`（也在參數之後、可不宣告）撞在一起：線性 variant 宣告 2 個 uniform 時分不出是「參數＋線性色」還是「參數＋view」，要再加一條規則或固定 slot（B1 的接受規則要改）。
   - **C 維持現狀、不改名**：最少；名字和內容不一致（兩份審查都指出）。

## 20. B3 小宣告：熱重載（`v8-arch-gyo2-render-b3`）

2026-12-01（修訂 1 同日：記入使用者對第 20.10 節三題的決定與「照清單改」，HANDOFF `v8-arch-gyo2-render-b3-q1`～`-q3`、`-render-b3-change-plan`；修訂 2 同日：敵對式檢查之後，第 20.11 節）。主會話開卡（HANDOFF `v8-arch-gyo2-cards-1130-evening`）。Opus／high（上段：OS 層的新機制與公開介面＝`FileWatch`；asset 的公開介面＝`AssetRecord`、`AssetView` 的讀法、`AssetOptions`、`AssetStoreCounts`、`AssetStoreDiagnostics`；新的 Kernel `Message` `AssetModified` 與它進 World 摘要的決定性；AS-10 (b) 的改寫；render 的保留鍵 RD-6、RD-9、RD-19；建置的開關 `GYO_FILE_WATCH`）。**動工前核准：2026-12-01（第 20.10 節末；修訂 2 head `483d958c`，Q-B3-4＝C）；實作等 B2（#394）合併後才開始。**

讀的版本：gyo2 `3b34fe1f`（B1 #392、B4 #396、asset 處理 #399 已合併）；B2 分支 `claude/gyo2-render-b2`（#394，draft，實作與兩份審查已做完；引用的行號以 `fe4de8ee` 讀，現在的 head `99f99aa2` 是之後的 gyo2 合併，B3 引用的幾處沒有變）；Bevy `6a911653f`；Godot `94fc09c`。notify（Bevy 用的第三方 crate）的原始碼不在本機，關於它的只標〔知〕。

**已定、這一批要對進去的**：
- 第 4.6 節：熱重載換的是**編好的**檔；重新處理由建置命令做，遊戲行程不呼叫編譯器；開發用、發版關掉。
- asset 處理宣告第 4.8 節（#399 已合併）：**執行期監看部署的檔**；stage 的每個檔原子替換；一個 id 的部署路徑在重處理之間不變；重新處理的入口是內容目標 `gyo_<產品>--content`。
- asset 頁 AS-10 (b) 的預留：「熱重載回來時是『換一個值』，由 store 做（RC-AS4）」。
- B1 的「材質是每幀的值、不留 GPU 物件」；B2 的 `RenderShaders::Loaded`（換資料＝換 id、沒用到的在幀末放掉）。
- 使用者 2026-12-01 的三題（第 20.10 節）：Q-B3-1 **B**（OS 層原生監看＋輪詢後備＋重掃，事件在套用點拉）、Q-B3-2 **B**（編譯期開關＋執行期選項）、Q-B3-3 **C**（`Revision`／`Modified()` 與 `AssetModified` 都做，作者選用）；「照清單改」與 `AssetModified` 不分型別（`-render-b3-change-plan`）。
- 使用者的原則修正（`-render-b3-q1`）：「機制就是壓力，你一直避免使用的話，OS層永遠長不起來。」——建底層機制的需要本身就是壓力，不拿「沒觀測到壓力」選保守的做法（`gyo2-mechanism-not-conservative`）。

### 20.1 現況（程式，B3 前）與查到的事

- **asset 沒有「換值」**：一段生命只發佈一次 `Loaded` 的值（asset 頁 AS-10 (b)）。`AssetRecord` 有 `life`、`attempts`、`state`、`value`、`edges`（`engine/modules/asset/include/engine/asset/AssetSnapshot.hpp:60-77`），沒有「第幾個值」。store 的版本號在任何 info 變動時變（`AssetStore.hpp:341`），`ApplyAssets` 只在版本變了時重拉視圖（`engine/modules/world_asset/src/WorldAssetModule.cpp:30-42`）。
- **Handle 綁一段生命**：`HandleBody::life`（`engine/modules/asset/include/engine/asset/Handle.hpp:55`），視圖以（id、life）找記錄；視圖裡沒有相同的（id、life）就是 `Queued`、`Get` 回空。所以**熱重載若給新的 life，舊的 Handle 全部變成 `Queued`**——「同一個 Handle 拿到新值」（第 5.1 節的驗收）要求熱重載**留在同一段生命裡換值**。
- **沒有檔案監看**：store 只在工作裡讀檔（`AssetStore.cpp:680-685`，`ReadWholeFile`）。OS 層有 `Stat`：`FileStatus{kind, sizeBytes, modifiedSinceUnixEpoch}`（`engine/core/os/include/engine/os/Files.hpp:26-33`、`:126`），三個平台都實作了；有 `Thread`、`WakeSignal`；沒有檔案監看。Windows 讀檔開 `FILE_SHARE_DELETE`（`engine/core/os/src/sys/windows/Files.cpp:35,266`），遊戲正在讀時組裝的原子替換照樣成立。
- **OS 層現有的東西**：`Thread.hpp` 只有替目前的執行緒命名、設優先度（`SetCurrentName`、`SetCurrentPriority`），沒有「開一條執行緒」的型別；`Files.hpp` 沒有列目錄；`ResolvedPath`（`Files.hpp:146`）把路徑照平台的規則解開（含符號連結）。IO 層另有 `NativeFileSystem::Stat`（`engine/core/io/include/engine/io/fs/FileInfo.hpp:33-42`，修改時間與大小）；asset 只私有連 `GYO::IO`（`engine/modules/asset/CMakeLists.txt:30`），world_asset 連 `GYO::Base GYO::Kernel GYO::Orchestration GYO::Threads`（`engine/modules/world_asset/CMakeLists.txt:20`）。
- **L1 的兩個組態**：`ci-<os>`（三平台）與「Build and test core without the SDL Plugins」（`core` preset）——後者**只在 Linux 跑**（`.github/workflows/cross-platform.yml:199-201`，`runner.os == 'Linux'`）。
- **OS 層的規則**（`docs/architecture/os.md` 的 Design Invariants）：DI 3 `GYO::OS` 只連 `GYO::Base` 與 OS 的系統函式庫，守衛 `gyo_expect_os_links`（`tests/common/os/CMakeLists.txt:91-98`：Windows `GYO::Base shell32 ws2_32`，其他 `GYO::Base Threads::Threads`）；DI 4 公開標頭不露 OS 的 handle；DI 5 UTF-8 路徑、`std::chrono`；DI 6 回 `Result<_, OSError>`，而且「OS 的 callback 只寫一個 lock-free 的 atomic、`noexcept`」（原文是針對 signal handler 與 console control handler 寫的）；DI 7 沒有產品知識；DI 8「只持有自己的 OS 資源與關機旗標；查詢（含檔案狀態）每次都讀 OS，不快取來做判斷」；DI 10 每個能力在每個 OS 都有明確的結果（做不到報 `Unsupported`，`OSError.hpp:25`）。
- **asset 的依賴循環只標、不解**：`MarkCycles` 把循環裡的邊從 Held 改成 Cyclic、放掉持有、計數移到 `referenceCyclic`（`engine/modules/asset/src/AssetStore.cpp:863-911`）；沒有改回去的路——今天一段生命的邊不會變，所以不需要。
- **回滾的 message 規則**：在重演的 schedule 裡讀的 message，寫的人也要在重演的 schedule 裡（反之亦然），否則是啟動錯誤 RB-E8（`engine/modules/rollback/src/StateRollbackStrategy.cpp:112-141`）。
- **以（id、life）為鍵、把 asset 的值做成別的東西留著的地方**（grep `AssetView` 的使用者，`engine/modules/*/src`）：
  - `RenderImages`（`ImageKey{asset, life, …}`，B2 分支 `Pipeline2d.hpp:98`；「新的 life 放掉舊貼圖」`Pipeline2d.cpp:56-66`；RD-6）——sprite、ui、3D 材質的貼圖都經它。
  - `RenderModelMeshes`（`ModelMeshKey`，B2 分支 `Pipeline3d.hpp:109`；「新的 life 放掉舊網格」`Pipeline3d.cpp:145-152`；RD-9）。
  - `RenderShaders`（`ShaderKey{asset, life, held}`，B2 分支 `RenderShaders.hpp`；`AssetView::Life(AssetRef)` 是 B2 為它加的，B2 分支 `AssetView.hpp:122-128`，註解寫「a reloaded asset is a new life」）。
  - `UiText`（`world_ui` 的 `AddFonts`：`text.HasFont(id)` 以字型的 id 字串為鍵，`engine/modules/world_ui/src/WorldUiModule.cpp:300-318`）。
  - 每幀直接讀值、不留的：材質檔（B2 的 `MaterialOf` 每幀讀 `MeshMaterial3d::file` 的值）、UI 文件（`DocumentOf` 比文件的指標，換了就重建 runtime，`WorldUiModule.cpp:217-236`）——值換了自然跟上。
- **後端已經會換 shader**（B2）：`Loaded` 的 id 不再代表任何東西時，後端放掉那個 shader 與**用它建的每個 pipeline**（B2 分支 `GPUDevice.cpp:601-620` `ReleaseLoaded`、一幀開頭的 `:1263-1279`）；新的 id 第一次用到時建 shader 與 pipeline。
- **Kernel 的 `Message` 進 World 摘要**：摘要（格式版本 4）收每個 message 緩衝留著的紀錄內容，照寫入的順序經 `HashValue`（`engine/ecs/kernel/src/World.cpp:1596-1603`）；有紀錄而沒有 `HashValue` 的型別列為缺漏（`:1619`）。登記是 `Registrar::Message<E>(MessageOptions{name, capacity = 1024})`（`engine/ecs/kernel/include/engine/kernel/Declarations.hpp:39-45`；例 `WorldUiModule.cpp:412` 的 `UiAction`）。
- **〔源〕Bevy 的監看（notify）**：

| 項 | 位置 | 內容 |
|---|---|---|
| 依賴與 feature | `crates/bevy_asset/Cargo.toml:14,21,97` | `file_watcher = ["notify-debouncer-full", "watch", "multi_threaded"]`（後端，帶進 notify）；`watch = []`（只是「預設要不要監看」的旗標） |
| 預設 | 根 `Cargo.toml:139,158-164` | `default` 不含；`dev` 集合含 `file_watcher`，註解寫「開發時開、發佈的 app 不要開」 |
| 建 watcher 的分支 | `crates/bevy_asset/src/io/source.rs:540-575` | feature 開、不是 wasm／android：建 `FileWatcher`（`:546-566`，路徑不存在只警告 `:565`）；feature 關：`return None`（`:569-575`）——後端的模組整個不編（`io/file/mod.rs:7-8,15-16`） |
| 執行期選項 | `lib.rs:244-248,368-371` | `watch = watch_for_changes_override.unwrap_or(cfg!(feature = "watch"))` |
| 要監看卻沒有後端 | `io/source.rs:195-205`、`:505-522`、`:551-560` | feature 關或路徑不存在：只發警告（「Consider enabling the `file_watcher` feature.」），照常執行；feature 開而 `FileWatcher::new` 失敗：panic |
| watcher 本體 | `io/file/file_watcher.rs:28,82-249` | `Debouncer<RecommendedWatcher, RecommendedCache>`、遞迴（`:248`）、去抖動 300 ms（`io/source.rs:308,317`）；**只用原生，沒有 `PollWatcher` 的後備**（`crates/` 裡 0 筆） |
| 事件對應 | `file_watcher.rs:108-235` | 寫完關檔、`Modify(_)` → Modified；`Modify(Name(To))`、`Create` → Added（`:146-157`：**原子替換＝rename 進來，當成 Added，之後同樣重載**）；`Remove` → Removed |
| 錯誤與重掃 | `file_watcher.rs:240-242` | watcher 的錯誤只記日誌；不處理「需要整體重掃」 |
| 進佇列、在哪裡拉 | `io/source.rs:195-205`；`file_watcher.rs:266-271`；`server/mod.rs:2012-2025`；`lib.rs:422-433` | watcher 的執行緒 `send_blocking` 進無上限的 channel；`handle_internal_asset_events`（`PreUpdate`）以 `try_recv` 一次拉空，`ModifiedAsset` → `reload_path`（`:1997-1999`、`reload` `:776`）；loader 讀過的別的檔一起重載（`:1955-1960`） |

〔知〕notify 另有 `PollWatcher`；`RecommendedWatcher` 在 Linux 是 inotify、macOS 是 FSEvents、Windows 是 `ReadDirectoryChangesW`；事件可帶 `Flag::Rescan`。

- **〔源〕Bevy 的 `AssetEvent::Modified`**：

| 步 | 位置 | 內容 |
|---|---|---|
| 值進 `Assets` | `server/mod.rs:1895-1905` → `server/info.rs:474` → `loader.rs:329-333` | `handle_internal_asset_events` 照**完成的先後**拉出 `Loaded`，`Assets::insert` |
| 取代就排 `Modified` | `assets.rs:371-379,384-391` | 這個 id 已經有值 → `Modified`；沒有 → `Added` |
| 作者改值也送 | `assets.rs:440-451,680-687,704-724` | `AssetMut` 解構時、`iter_mut` |
| 寫進 `Messages` | `assets.rs:592-611`；`lib.rs:680-685` | `PostUpdate` 的 `asset_events` 以 `write_batch(queued_events.drain(..))` **照佇列順序、不排序**寫出 |
| 型別 | `event.rs:50-60`；`lib.rs:677` | `#[derive(Message)] enum AssetEvent<A>`，**每個 asset 型別一個**（`add_message::<AssetEvent<A>>()`） |
| 渲染側 | `crates/bevy_render/src/render_asset.rs:327-330`；`render_resource/pipeline_cache.rs:973-981,517-522` | `Modified` → 那個 asset 重新 extract／prepare；shader 的 → `set_shader`、用到它的 pipeline 重排 |
| 重載失敗 | `server/info.rs:685-703` | `LoadState` 變 `Failed`，`Assets` 裡的舊值不動 |
| 不會漏的讀法 | `assets.rs:598-608` | `AssetChanges`（每個 id 最後一次變動的 tick）＋`AssetChanged` 篩選——Bevy 自己也有「序號比對」那一種形狀 |

- **〔源〕Godot**（第二家）：編輯器**輪詢修改時間**：視窗拿回焦點時 `scan_changes`（`editor/editor_node.cpp:1124-1131`），逐檔比 `FileAccess::get_modified_time`（`editor/file_system/editor_file_system.cpp:1255-1259,1584-1594`），變了就重匯入（`:1051`）。換值**留住同一個物件**：`Resource::reload_from_file` 載一份新的再 `copy_from` 進原物件（`core/io/resource.cpp:263-276`）。匯出的遊戲沒有熱重載〔知〕。

### 20.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| 看出一個目錄底下的檔變了（原生通知、輪詢後備、重掃） | **〔Engine〕**（OS 層 `FileWatch`） | Platform 的 API 只在 OS 層（AGENTS §1.5）；OS 層的通用機制，之後的設定重載、地圖編輯器預覽、mod 資料夾也用 |
| 把改了的路徑對到 catalog 項目、決定重載；在同一段生命裡換值、換值的序號、`Modified()`、`AssetModified`、重載失敗的回報 | **〔Engine〕**（asset、world_asset） | 只有 store 能換綁定（AS-10 (b)）；Handle 的生命序號是私有的（AS-11） |
| render 的保留（貼圖、網格、shader）跟著新值換 | **〔Engine〕**（render） | 作者伸不進 `RenderImages`／`RenderModelMeshes`／`RenderShaders` 的鍵 |
| 建置裡編不編進監看 | **〔作者〕的建置**（`GYO_FILE_WATCH`） | 發版不帶原生監看與它的執行緒（Q-B3-2 B） |
| 編進去的建置裡開不開 | **〔作者〕**（`AssetWatchOptions::enabled`） | AGENTS §1.1、§1.10 |
| 改來源之後重新處理 | **〔作者〕的建置**（已定：第 4.6 節、asset 處理第 4.8 節） | 遊戲行程不呼叫編譯器；Engine 不承擔工具職能 |
| 值換了要做什麼、用序號還是用事件 | **〔作者〕** | Engine 只告訴外面「哪些值換了」；兩種形狀由作者選（Q-B3-3 C） |

### 20.3 設計（卡片判；照使用者的 Q-B3-1 B、Q-B3-2 B、Q-B3-3 C 寫）

**例子**：開發中跑 PvP 的 Client（`dev` preset 建、啟動時開監看）。作者改 `assets/object_fps_pvp/shaders/panel_flash.hlsl` 的閃爍顏色，在 IDE 按建置：組裝只重處理這一項（指紋，#399 第 4.6 節），把 stage 裡同一個相對路徑的檔原子替換。遊戲裡，OS 層的 `FileWatch`（Linux 是 inotify）在自己的執行緒收到「rename 進來」，放進佇列；下一個套用點 `ApplyAssets` 把佇列拉空、把路徑對到 catalog 的 entry、在**同一段生命**裡排一個重載工作 → 工作讀檔、`ShaderLoader` 解碼成功 → 換值、序號加一 → 再下一個套用點，視圖裡同一個 Handle（材質檔的 `AssetRef` 也一樣）讀到新的 `ShaderData`，`AssetView::Modified()` 列出這個 id，同時送出一筆 `AssetModified{id}` → 渲染 World 的 Extract 用新的序號組 `ShaderKey`，`RenderShaders::Loaded` 給新的 id，舊的 id 這一幀沒人要、幀末放掉 → 後端下一幀放掉舊的 shader 與 pipeline。遊戲另有一個 System 讀 `AssetModified`、看到 shader 的 id 就在畫面角落提示「已重載」。HLSL 寫壞時：建置失敗、stage 不動，遊戲照舊畫舊的。發版的建置（`GYO_FILE_WATCH=OFF`）沒有監看的程式。

1. **在同一段生命裡換值**（asset，改 AS-10 (b)；Godot 的 `copy_from`、Bevy 的同一個 `AssetId`）：
   - `AssetRecord` 加 `revision`：這段生命的第幾個值，第一次 `Loaded` 是 1，每次重載換值加一；新的生命從 1 重新算。（life、revision）認得出一個值；值本身照舊不可變（AS-10 (a)）。
   - **重載**（store 的 `Reload(id)`；套用點與測試呼叫），照 info 的狀態分（修訂 2，第 20.11 節 B4）：
     - `Loaded`：排一個工作（嘗試序號加一，同 `Failed` 之後重載），**狀態留在 `Loaded`、舊值照舊看得到**（讀值的 System 不會在重載期間少一幀）。
     - `Queued`、`Loading`（第一次載入還在路上）：記「讀了之後檔又變了」；那個工作完成、發佈之後，store 當場再排一次重載。否則工作讀到的是舊的位元組、事件卻已經被拉走，值會一直是舊的。
     - `Failed`：照 `Failed` 再被請求的規則重判（`NotFound` 的檔後來組裝出來了，就排工作），同 Bevy 對 `Added` 也重載。
     - `WaitingForLoader`、沒有 info（沒人持有）：什麼都不做，算 `reloadsIgnored`（下次被請求時本來就讀最新的檔）。
   - 工作完成時以（生命序號、**嘗試序號**）判：兩個都是最新的才發佈；同一段生命裡更新的重載已經排了 → 這個結果算取消。
   - 成功：換值、`revision` 加一、清掉上一次的重載失敗；依賴邊換成新值宣告的邊——**先**對新的邊走一次請求的三支（同第一次完成），**再**放掉舊邊持有的核心，所以新舊值都引用的依賴不會在中間被移除又重讀；重算受影響的強連通分量；版本號變。
   - **循環被重載解開**（修訂 2，第 20.11 節 B5）：今天的 `MarkCycles` 只標不解（第 20.1 節）。換值之後重算強連通分量時，原本標成 Cyclic、現在已經不在任何循環裡的邊**改回持有**：對那條邊的目標走一次請求的三支（拿回核心），計數從 `referenceCyclic` 移回請求那一支的類別（`referenceHits`／`referenceRevives`／`referenceNewLives…`），AS-8 的引用等式照樣成立；邊的狀態回到 Held、清掉 `CyclicReference`。例：A→B、B→A 都標成 Cyclic；A 重載後不再引用 B → B→A 不在循環裡 → B 重新持有 A，A 不會在 B 還活著時被移除。AS-13（依賴由 Engine 推出、結果和完成順序無關）在換值之後照樣成立（第 20.4 節的表）。
   - 失敗（讀不到、解碼失敗、loader 丟例外）：**舊值、狀態、依賴邊都不動**，記一個重載失敗（`AssetLoadFailure`，帶嘗試序號）。Bevy 的 `Assets` 也留著舊值；不同的是 Bevy 把狀態改成 `Failed`——GYO 照「錯誤只回報」只記下發生了什麼。
   - **不連鎖**：GYO 的 loader 只宣告引用、不在解碼中途讀別的值或別的檔（asset 頁 RC-AS4 的後一半），依賴的值換了，父項的值不必重做——材質檔記的是 shader 的 `AssetRef`，每幀解析時就拿到 shader 的新值。Bevy 的 loader dependents（`server/mod.rs:1955-1960`）在 GYO 沒有對應的東西（RC-B3-3）。
   - **每一個工作**（第一次載入與重載）讀檔**之前**先經 IO 層的 `NativeFileSystem::Stat`（asset 已經私有連 `GYO::IO`，不直接連 OS 層，os.md DI 2）取（修改時間、大小），記在 info 上（先記再讀：記完到讀完之間檔又變了，下次比較一定看得出來，最多多重載一次）。這個戳記給重掃用（第 3 點）。
   - AS-5（「任何完成順序、任何發佈切分得到相同的 store 內容，不比生命序號與嘗試序號」）的括號加上 `revision`：它依重載的次數變，和完成順序無關，但也不是內容。
2. **OS 層的 `FileWatch`**（Q-B3-1 B；新 os.md DI 12）：
   - 位置：`engine/core/os/include/engine/os/FileWatch.hpp`（公開）；`src/common/PollingFileWatch.cpp`（輪詢後備：OS 層裡以 `std::filesystem` 遞迴列目錄、取修改時間與大小——os.md DI 2 只禁止 OS 層**以外**用 `std::filesystem` 碰檔案系統）；`src/sys/linux/FileWatch.cpp`（inotify；只在 Linux 選，Windows、Apple、Linux 以外的平台走 `src/sys/FileWatchNone.cpp`：原生回 `Unsupported`，`Auto` 改用輪詢）、`src/sys/macos/FileWatch.cpp`（FSEvents，`kFSEventStreamCreateFlagFileEvents` 給檔案層級的事件）、`src/sys/windows/FileWatch.cpp`（`ReadDirectoryChangesW`，`bWatchSubtree`）；`src/common/FileWatchUnavailable.cpp`（`GYO_FILE_WATCH=OFF` 時取代上面全部，第 5 點）。照平台選檔，同 OS 層現在的做法。
   - 介面（一個對外介面，三個原生後端與輪詢後備在它後面）：

```cpp
enum class FileWatchBackend : std::uint8_t { Auto, Native, Polling };   // Auto: native when it opens, else polling
struct FileWatchOptions final {
    FileWatchBackend backend = FileWatchBackend::Auto;
    std::chrono::milliseconds pollInterval{500};   // polling backend's period
};
enum class FileChangeKind : std::uint8_t { Changed, Removed };   // created, written, renamed in: Changed
struct FileChange final { std::string path; FileChangeKind kind; };   // relative to the root, '/'-separated
struct FileWatchDrain final {
    std::vector<FileChange> changes;   // since the last Drain; one entry per path, the last kind
    bool rescan = false;               // events were lost (queue or buffer overflow, MustScanSubDirs)
};
class FileWatch final {   // move-only; the destructor stops the OS watch and the thread
public:
    static Base::Result<FileWatch, OSError> Open(std::string_view utf8Root, FileWatchOptions options);   // recursive
    FileWatchDrain Drain();                   // never blocks; the caller decides when (condition 2)
    FileWatchBackend Backend() const;          // Native or Polling, as opened (DI 10)
};
```

   - 原生後端各開一條 `std::thread`（OS 層的 `Thread.hpp` 只有命名與優先度，OS 層也不能用上層的 `GYO::Threads`）：收 OS 的通知、轉成相對路徑、放進 `FileWatch` 自己的佇列（mutex 保護）；**不呼叫任何回呼**，只進佇列（使用者的條件 2）。同一個路徑在兩次 `Drain` 之間只留最後一筆（rename 進來、寫完關檔、建立都是 `Changed`）。
   - **各後端的細節**（修訂 2）：
     - inotify 不遞迴：root 底下每個目錄一個 watch，`IN_CREATE|IN_ISDIR`、`IN_MOVED_TO|IN_ISDIR` 時對新目錄加 watch **並掃一次**它的內容（新目錄裡在加 watch 之前就有的檔報 `Changed`，關掉這個空窗）；遮罩是 `IN_CLOSE_WRITE`、`IN_MOVED_TO`、`IN_MOVED_FROM`、`IN_DELETE`、`IN_CREATE`（目錄）——用寫完關檔、不用 `IN_MODIFY`（同 Bevy 的 `Close(Write)`），通用的使用者才不會讀到寫一半的檔；`max_user_watches` 用完（`ENOSPC`）：`Open` 時是開原生失敗（`Auto` 改用輪詢），開了之後是 `rescan`＋`failure`。
     - FSEvents 回報的是解開符號連結的路徑（macOS 的暫存目錄 `/var` → `/private/var`），root 先經 `ResolvedPath` 再比相對路徑。
     - 目錄整個 rename 進 root：三個後端都只報目錄本身；`FileWatch` 對它掃一次、裡面的檔各報 `Changed`。
   - **監看死掉**（root 被刪、inotify 的 `IN_IGNORED`／`IN_DELETE_SELF`、FSEvents 的 `RootChanged`、`ReadDirectoryChangesW` 回錯）：`FileWatchDrain` 多 `std::optional<OSError> failure`，之後的 `Drain` 都帶它、不再有改動（DI 10：不默默停止）。
   - **重掃**（使用者的條件 1）：inotify 的 `IN_Q_OVERFLOW`、Windows 的緩衝溢位（`ERROR_NOTIFY_ENUM_DIR` 或回 0 bytes）、FSEvents 的 `kFSEventStreamEventFlagMustScanSubDirs` → `rescan = true`；呼叫端照自己的資料比一次（asset 用第 1 點的戳記）。
   - **輪詢後備**（使用者的條件 1；修訂 2，第 20.11 節 B3）：輪詢＝每 `pollInterval` 遞迴走 root、比修改時間與大小，改動進同一個佇列。`Auto` 在兩種情況用輪詢：
     - **root 在原生通知收不到事件的檔案系統上**（`Open` 先判）：Linux 以 `statfs` 的 `f_type` 判 NFS、SMB／CIFS、9P（WSL2 掛的 Windows 磁碟、部分 Docker 掛載）、FUSE、virtiofs；macOS 以 `statfs` 的 `MNT_LOCAL` 不在判網路磁碟；Windows 以 `GetDriveTypeW` 的 `DRIVE_REMOTE` 判。判法是 OS 層裡的一個純函式（輸入檔案系統的種類、輸出要不要輪詢），各平台各一份。
     - **開原生失敗**：只對「原生這條路的失敗」（`Unsupported`、`ENOSPC`／`EMFILE` 這類資源用完、FSEvents 建 stream 失敗）改用輪詢；root 不存在（`NotFound`）、不是目錄（`InvalidPath`）照樣回錯，不改用輪詢。
     - `Native` 指定原生（開不起來就回錯）、`Polling` 指定輪詢。判法沒認出來的掛載（RC-B3-1）作者以 `Polling` 指定。`Backend()` 照實回報（DI 10）。
   - os.md 的規則：DI 4 標頭不露 handle（pimpl）；DI 5 UTF-8 路徑、`std::chrono`；DI 7 不知道 catalog、asset。**DI 6、DI 8 的字面要放寬**（修訂 2，第 20.11 節 B2；第 20.4 節的表寫五點）：
     - DI 6「OS 的 callback 只寫一個 lock-free 的 atomic」：FSEvents 的 C callback 是 OS 的 callback，它要把路徑放進佇列（拿 mutex、配置字串）。改寫成：signal handler 與 console control handler 照舊只寫 atomic；`FileWatch` 的通知 callback（FSEvents 的，在 `FileWatch` 自己建的 dispatch queue 上跑，不是 signal 的情境）可以拿自己佇列的 mutex、配置記憶體，但**整個包在 `try`／`catch (...)` 裡**、`noexcept`，失敗就只設一個 atomic 的 `rescan` 旗標（不丟例外過界、不 `terminate`）。inotify 與 `ReadDirectoryChangesW` 是 `FileWatch` 自己的執行緒迴圈，不是 OS 的 callback，同樣全包。
     - DI 8「只持有自己的 OS 資源與關機旗標；查詢每次都讀 OS，不快取來做判斷」：`FileWatch` 持有一條執行緒、一個佇列，輪詢後備還留著上一輪的（修改時間、大小）來判斷什麼變了。改寫成：`FileWatch` 是**持有狀態的監看物件**（同 `WakeSignal` 持有自己的待處理訊號），它的佇列與上一輪的戳記是它自己的狀態，不是對外的查詢結果；`Stat` 這類查詢照舊每次都讀 OS。DI 3：macOS 的 FSEvents 要連 `CoreServices` framework（OS 的系統函式庫，DI 3 的字面允許），`gyo_expect_os_links` 的 Apple 清單多一項（第 20.4 節的改判定的檢證）。比過 kqueue（不用新的 framework，但每個目錄一個 fd、rename 進來要自己比目錄內容）。
3. **asset 怎麼用 `FileWatch`、Handle 換新值的時機**（world_asset、asset；使用者的條件 2）：
   - `AssetWatchOptions{bool enabled = false; OS::FileWatchBackend backend = Auto; std::chrono::milliseconds pollInterval{500};}` 放在 world_asset 的 `AssetOptions`。**`FileWatch` 由 world_asset 持有、只有 world_asset 碰它**；asset（store）不認得 `FileWatch`，只給 `Reload(id)` 與重掃用的「戳記比較」。所以 world_asset 多一條**公開**的連結 `GYO::OS`（`AssetOptions` 的標頭帶 `OS::FileWatchBackend`），asset 不多連任何東西。`enabled` 時 `Configure` 對 `contentRoot` 開一個 `FileWatch`。開不起來（`GYO_FILE_WATCH=OFF` 的 `Unsupported`、或原生與輪詢都失敗）→ 照常執行、不監看，記在 `AssetStoreDiagnostics::Watch()`（要求了沒有、實際的後端 `None`／`Native`／`Polling`、開不起來的 `OSError`）；不寫日誌、不當啟動錯誤（AS-8；Bevy 是發警告、照常執行）。
   - **只在套用點拉**：`ApplyAssets` 在 `Pump` 之前呼叫 `Drain`，路徑照 catalog 的 `path` 對到 entry（#399 Q-AP-2 A：部署與來源同一個相對路徑），對 entry 呼叫 `Reload`（第 1 點照狀態分）；不在 catalog 的路徑算 `watchIgnored`。`rescan` 為真時，store 在執行器上跑一個「戳記比較」的工作（讀鎖下抄出活著的項目與戳記，放鎖後經 IO 的 `Stat` 逐一比；AS-11：持鎖不碰檔、不佔主執行緒），結果（變了的 entry 列表）放進 world_asset 的待辦，**下一個套用點**才對它們 `Reload`——重載一律從套用點開始（條件 2）。原生事件在套用點以前只停在佇列裡，所以「哪一幀開始重載」只依套用點，不依事件到達的時刻。兩個 World 都跑 `ApplyAssets` 時，第一個拉到的處理，第二個拉到空的（store 與 `FileWatch` 是 Product 一份）。`failure`（監看死掉）記在 `Watch()`。
   - **看到新值**：重載完成、版本號變之後的**下一個套用點**重拉視圖，同一個 Handle 經 `Get` 讀到新值（同第一次載好，AS-4）。
   - `AssetView::Revision(handle)`、`Revision(AssetRef)`：視圖裡這個值的序號（沒有記錄時 0）。
   - `AssetView::Modified()`：**這次重拉時**，和這個 World 上一份視圖相比，（id、life）相同而 `revision` 變大的 id，照 id 的字串（位元組序）排序。準備函式建的第一份視圖是空的；新的生命不算；兩次重拉之間重載好幾次只列一次。**這個套用點沒有重拉**（store 的版本號沒變，`WorldAssetModule.cpp:30-42`）時，`ApplyAssets` 把它清成空的——「`Modified()`」只說「這個套用點」換了什麼。
   - `AssetView::ReloadFailures()`：活著、`Loaded`、最近一次重載失敗的項目（id、嘗試序號、碼），同 `Failures()` 的用法；不混進 `Failures()`（那裡是狀態 `Failed`、沒有值的項目）。
   - store 的 `Reload(id)` 給不建 World 的使用者與測試；作者的 System 沒有「現在重載」的入口（RC-B3-4）。
   - **監看是 Product 一份**：開了之後，這個 Product 裡所有 World 的 Handle 都會看到換值，包括權威、回滾的 World——判定用的內容可能在一局中間換掉，回滾重演時用的是新值（AS-7：判定用的內容要在進判定之前載完）。所以**帶權威或回滾 World 的產品**開監看＝作者接受這件事（開發時調手感這類用途）；一個 World 一個開關是 RC-B3-9。
   - 件數：`watchChanges == watchReloads + watchIgnored`（拉到的每一筆改動，要嘛對到 entry 呼叫了 `Reload`、要嘛不在 catalog）；`rescans`、`rescanStats`、`rescanReloads`（重掃找到、下一個套用點才 `Reload` 的）。
4. **`AssetModified`：換值的事件**（Q-B3-3 C；asset 頁第 8 節照改，第 20.6 節）：
   - 型別：`engine/modules/world_asset/include/engine/world_asset/AssetModified.hpp`：`struct AssetModified final { Asset::AssetId id; };`（過去式，命名 DI 2）；`HashValue(Kernel::Hasher&, const AssetModified&)` 寫 id 的字串（同 `AssetId`）——一定要有，摘要收 message 的紀錄內容（`World.cpp:1596-1603,1619`）。
   - 登記：world_asset 的 `Build` 在每個 World 登記 `r.Message<AssetModified>({.name = "AssetModified"})`（容量預設 1024）。world_asset 預設就帶（`config/modules.csv:15`），Client 與 Match 的登記一致，Registry 指紋相同。
   - **誰送、什麼時機**：只有 `ApplyAssets`：重拉視圖之後，把同一個套用點的 `Modified()` 那一組 id（已照 id 排序）逐一寫 `MessageWriter<AssetModified>`。準備函式不送；新的生命不送；一個 id 一次重拉一筆。`Modified()` 與 `AssetModified` 由同一份比較產生，不會不一致。
   - **決定性**：同一次重拉的紀錄照 id 排序，同一組換值在任何完成順序下寫出同樣的紀錄、同樣的摘要（Bevy 照完成的先後寫出，`assets.rs:610`，照搬才會有「同一個 World 狀態兩種摘要」）。**哪一幀送出**仍依完成時序（同視圖），所以要比對摘要的 World（權威、回滾）不開監看（第 3 點「監看是 Product 一份」）。監看沒編進去或沒開時一筆都不送；這時摘要和今天的不同只在「多登記了 `AssetModified` 這個 message 型別」（摘要收 message 緩衝的數目與每個緩衝的筆數，`World.cpp:1650-1653`；Registry 指紋也收 message 型別），Client 與 Match 一樣登記，兩邊一致。
   - **回滾的 World**：在重演的 schedule 裡讀 `AssetModified` 是啟動錯誤 RB-E8（寫的人 `ApplyAssets` 在 `Main/First`，不在重演的 schedule 裡；`StateRollbackStrategy.cpp:112-141`）——那裡要跟上換值的用 `Revision`。
   - 容量用預設 1024：一個套用點換值超過 1024 個 id 時，最舊（id 排序最前）的紀錄被修剪、`DroppedMessages` 記得到；要全部的讀者用 `Modified()`（RC-B3-8）。
   - **兩種的分工**（寫進 asset 頁）：要持有副本、跟上最新版的（render 的保留）用 `Revision`——序號比對不會漏；換了就反應一次的（提示、音效）用 `AssetModified`——有壽命，讀者沒跟上、紀錄被修剪掉就漏（Kernel 的 `DroppedMessages` 記得到）。
   - **不分 asset 型別**（和 Bevy 的 `AssetEvent<A>` 不同；使用者 2026-12-01 同意卡片判，`-render-b3-change-plan`）：
     - **衝突點**：Bevy 每個 asset 型別一個事件型別，讀者以 `MessageReader<AssetEvent<Shader>>` 只收 shader 的；GYO 一個型別，讀者收到全部、自己篩。Bevy 的 `AssetEvent` 還有 `Added`、`Removed`、`Unused`、`LoadedWithDependencies`，本批只做 `Modified`（其餘在 GYO 由 `AssetView` 的狀態與就緒查詢給）。
     - **膠水量**：Engine 這一側沒有（一個型別、一處登記，world_asset 不必認得各 Module 的型別；分型別的話每個擁有 loader 的 Module 都要多登記一個 message、`ApplyAssets` 要知道每個型別）。讀者那一側每個要分型別的 System 多一個判斷（下面）。
     - **要分型別的讀者怎麼查**：拿 `AssetModified::id` 經 `AssetView` 判：持有那個型別的 Handle 時比 `handle.Id() == message.id`（最常見：讀者本來就持有它在乎的 Handle）；沒有 Handle 時 `AssetView` 加 `TypeOf(id)`（回 catalog 項目的 `type` 字串，同 `AssetTypeName<T>::value` 比），一行判斷。`TypeOf` 是本批加的讀法（只讀視圖的記錄，`AssetRecord::type` 已有，`AssetSnapshot.hpp:62`）。
5. **編譯期開關與執行期選項**（Q-B3-2 B；Bevy 的 `file_watcher` feature＋`watch_for_changes_override`）：
   - CMake 開關 **`GYO_FILE_WATCH`**（`build/cmake/GyoBuild.cmake`，和 `GYO_BUILD_EXAMPLES`、`GYO_ENABLE_PACKAGING` 同一處）。名字跟著 OS 層的機制，不叫 `GYO_ASSET_WATCH`：`FileWatch` 之後也給設定重載、mod 資料夾用。Bevy 也是後端（`file_watcher`）與 asset 的旗標（`watch`）分開。
   - **預設值**：`option()` 的預設 **OFF**（同 Bevy 的 `default` 不含它）；`CMakePresets.json` 的 `dev` preset 設 **ON**（同 Bevy 的 `dev` 集合），`test`、`ci-<os>` 繼承 → ON；`base`、`core` → OFF。發版的建置（`.github/workflows/build-and-validate.yml:103` 帶 `-DGYO_ENABLE_PACKAGING=ON` 的那一行）**明寫** `-DGYO_FILE_WATCH=OFF`，不靠繼承。
   - **OFF 時**：OS 層三個原生後端與輪詢後備的 `.cpp` 不編進去、macOS 不連 `CoreServices`；`FileWatch.hpp` 照留，`FileWatch::Open` 由 `FileWatchUnavailable.cpp` 提供、回 `OSErrorCode::Unsupported`、不建執行緒（DI 10：做不到明確報出來；呼叫端不寫 `#if`。同 Bevy 回 `None` 的意思）。asset／world_asset **沒有 `#if`**：`enabled = true` 而 `Open` 回 `Unsupported` → 照第 3 點照常執行、記在 `Watch()`。
   - **ON 時**：`enabled = false`（預設）不呼叫 `Open`、沒有執行緒；開不開由作者決定（AGENTS §1.10）。Object_PvP 要不要加開發用的旗標由 PvP 卡照模式配置接（第 5 節路線 (A)）；本批只用測試驗。
6. **render 的保留跟著新值換**（render；RD-6、RD-9、RD-19 的鍵）：
   - `ImageKey`、`ModelMeshKey`、`ShaderKey` 的 `life` 旁邊加 `revision`：Handle 的走 `view->Revision(handle)`，材質檔的 `AssetRef` 走 `view->Revision(reference)`（B2 的 `Life(AssetRef)` 照留，它的註解改成「新的 life 或重載換值」）。作者持有的（以位址為鍵）不變。
   - 「同一個素材、新的 life → 放掉舊的」三處改成「同一個素材、（life、revision）不同 → 放掉舊的」：舊的值不可能再被要求，建新的時放掉舊的貼圖、網格（`RenderTextures::Release`、`RenderMeshes::Release`）；shader 照 B2 的路：舊的 id 沒人要、`EndFrame` 放掉、後端下一幀放掉 shader 與它的 pipeline。
   - **GPU 物件怎麼換**：材質沒有 GPU 物件（B1：每幀的值、push uniform），材質檔換了值，下一幀的 `ExtractedMaterial` 就是新的參數與貼圖；shader 是新的 id → 新的 shader 與 pipeline（第一次畫到時建，開發時這一幀可能多花建 pipeline 的時間，RC-B3-6）；貼圖、網格是新的 GPU 物件、舊的放掉（同 Bevy 的 `Modified` → 重新 prepare，`render_asset.rs:327-330`）。
   - 三處都改：它們都經同一個 store 換值，只改 shader 會讓貼圖、模型的「值換了、畫面沒換」。render 用 `Revision`、不讀 `AssetModified`（序號不會漏）。
   - **換的那一幀**：模型網格的鍵一換，舊網格就不畫；`MeshRenderOptions::meshBytesPerFrame` 這一幀用完時新網格下一幀才建，模型會**少畫至少一幀**（RD-9 既有的「新網格超過上限就等下一幀」，B2 分支 `Pipeline3d.cpp:135-160`）——開發時的現象，寫在 render 頁。`RenderShaders` 的表只增不減（B2 分支 `Material.cpp:35-56`：放掉的 id 不再代表東西，但格子留著），每次重載多一格；開發用，量到再收（RC-B3-10）。
7. **重新處理**（已定，不是本批的題）：來源由建置命令重處理（第 4.6 節、asset 處理第 4.8 節），本批不加常駐的「改來源就重處理」工具（RC-AP6，工具卡）。開發時的流程寫進 asset 頁：「改 → 建置（內容目標）→ 遊戲自己換」。
8. **件數**（AS-8 的補充）：重載的工作照舊在 `jobsQueued` 的等式裡（成功算 `jobsLoaded`、失敗算 `jobsFailed`、被更新的重載取消算 `jobsCancelled`）；另加 `reloads == reloadsQueued + reloadsIgnored`、`reloadsReplaced`、`reloadsFailed`；監看的 `watchChanges`（拉到的改動數）、`watchIgnored`、`rescans`、`rescanStats`。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| 第三方 notify（`RecommendedWatcher`） | 自己在 OS 層寫三個原生後端 | 外部組件只在 adapter、Platform 只在 OS 層（AGENTS §1.4、§1.5）；OS 層是 GYO 自己的 adapter | `FileWatch` 的三份實作 |
| 只用原生、不處理 `Rescan` | 原生為主＋輪詢後備＋溢位時整體重掃 | 使用者的條件 1（notify 本身有 `PollWatcher`、`Rescan`，Bevy 沒用） | `PollingFileWatch`、asset 的戳記比較 |
| 300 ms 去抖動 | 不去抖動；兩次 `Drain` 之間同一路徑只留一筆、套用點才處理 | stage 由組裝原子替換（#399 的保證 (1)），不會看到寫一半的檔；套用點一幀一次本身就是合併 | 無 |
| `AssetEvent::Modified` 照完成順序寫出 | `AssetModified` 在套用點照 id 排序；另有 `Revision`／`Modified()` | 摘要的決定性（使用者的 C） | 排序、新舊視圖比一次 |
| 每個 asset 型別一個 `AssetEvent<A>` | 一個 `AssetModified{id}`；讀者照 id 查（第 4 點） | world_asset 不認得各 Module 的型別 | 讀者一行判斷；`AssetView::TypeOf` |
| 渲染側收 `Modified` 事件再 prepare | 渲染側的保留以（life、revision）為鍵 | GYO 的 render 每幀以鍵查（RD-6、RD-9、RD-19）；序號不會漏 | 三個鍵各多一個欄位 |
| 重載失敗：`Failed`、舊值留在 `Assets` | 狀態留 `Loaded`、舊值照讀、記 `ReloadFailures` | 錯誤只回報，不改變讀值的人看得到什麼 | 一個失敗欄位 |
| feature 關：回 `None`＋警告；開了卻建不起來：panic | `GYO_FILE_WATCH=OFF`：`Open` 回 `Unsupported`＋記在 `Watch()`；開不起來同樣記、照常執行 | DI 10；asset 不寫日誌（AS-8）；錯誤只回報 | `FileWatchUnavailable.cpp` |
| 只用原生；網路磁碟上照樣用原生 | `Auto` 先判檔案系統，原生收不到事件的掛載用輪詢 | 使用者的條件 1；DI 10（不默默停止） | 各平台一個判法的純函式 |
| loader dependents 連鎖重載 | 不連鎖 | GYO 的 loader 不在解碼時讀別的值（RC-B3-3） | 無 |
| `AssetServer::reload` 給 System 用 | 不給 | RC-B3-4 | 無 |
| 處理器在行程內監看來源、重處理 | 建置命令重處理（已定） | 遊戲行程不呼叫編譯器（第 4.6 節） | 無（RC-AP6） |

**和 Godot 比**：輪詢修改時間（`editor_file_system.cpp:1255-1259`）是 GYO 的輪詢後備與重掃的做法；「換值留住同一個物件」（`resource.cpp:263-276`）同 GYO 的「同一個 Handle」。不同的是 Godot 的掃描在編輯器、拿回焦點時跑，匯出的遊戲沒有熱重載〔知〕；GYO 在開發用的遊戲行程裡以原生通知為主。

**和 B2（#394）的關係**：B3 等 B2 合併後才實作，不並寫。B3 會改到 B2 寫的檔：`AssetView.hpp`（加 `Revision`、`Modified`、`ReloadFailures`、`TypeOf`；`Life` 的註解）、`RenderShaders.hpp`（`ShaderKey` 加 `revision`）、`Material.cpp`（組鍵）、`Pipeline2d.*`、`Pipeline3d.*`（另兩個鍵）。B2 合併前若改了這幾處的形狀，B3 照合併後的程式寫。

### 20.4 判定（合併前）

- **R1**（cpu，`asset.store`）：`Reload` 一個 `Loaded` 的 id：生命序號不變、`revision` 從 1 到 2、`Read(handle)`（重載前拿的 Handle）讀到新值；重載期間 `Probe` 的狀態仍是 `Loaded`；不是 `Loaded` 的 id 只算 `reloadsIgnored`、不排工作；同一段生命裡連續兩次 `Reload`，先完成的舊嘗試被取消、只發佈最新的；重載失敗：值與 `revision` 不變、狀態仍 `Loaded`、帶重載失敗的碼與嘗試序號，之後成功的重載清掉它；新值改了引用（A→B）：B 被請求、A 的核心放掉；新舊都引用的 C 不被移除（`removals` 不變、C 沒有新的生命）；**第一次載入還在 `Queued`／`Loading` 時 `Reload` → 那個工作發佈後當場再排一次，最後的值是新的位元組**（以測試的執行器控制「讀完舊位元組 → 換檔 → `Reload` → 完成」的順序）；`Failed(NotFound)` 的 id 檔出現後 `Reload` → 重判、載好；**循環 A↔B，A 重載後不再引用 B → B→A 改回 Held、`referenceCyclic` 減一、請求那一支加一，A 在 B 活著時不被移除**；兩種完成順序換值之後的 store 內容相同（AS-5、AS-13）。件數的等式（第 20.3 節第 3、8 點）在每一案成立。
- **O1**（cpu，`os.file_watch`，新；L1 三平台）：原生後端（`Backend() == Native`）報出：寫入、`RenameReplacing` 原子替換、刪除、子目錄裡新建的檔；輪詢後端（`backend = Polling`）報出同一組（修改時間不同、大小相同；大小不同、修改時間相同各一案，以 `std::filesystem::last_write_time` 設）；兩次 `Drain` 之間同一路徑改三次只留一筆；`Drain` 不阻塞（沒有改動時立即回空）；root 不存在 → `Open` 回 `NotFound`（`Auto` 不改用輪詢）；inotify：在子目錄建好之後立刻寫進去的檔也報出（新目錄掃一次）；目錄整個 rename 進來 → 裡面的檔各報 `Changed`；root 被刪 → `failure` 帶 `NotFound`、之後沒有改動；檔案系統的判法（純函式）：NFS、SMB、9P、FUSE、virtiofs → 輪詢，ext4、btrfs、xfs、tmpfs → 原生（Linux 的 `f_type` 表；macOS、Windows 各自的判法各一案）；解構之後執行緒結束（Linux 讀 `/proc/self/task` 的數目回到開之前）；Windows 以短時間大量寫入觸發緩衝溢位 → `rescan`（不加只給測試用的緩衝大小旋鈕；Linux 的 `IN_Q_OVERFLOW` 要一萬六千筆以上或 root 權限才調得小，測不到，照第 20.8 節記成那個平台少一案）。等事件以「`Drain` 到收到為止」的迴圈，**沒有 sleep**，上限是 CTest 的 `TIMEOUT`（`portable-verification`）。
- **W1**（cpu，`world_asset.watch`，新群組；真的檔、真的 `WorkerPool`；原生與輪詢各跑一次）：開著監看：暫存目錄裡一個 catalog 項目的檔原子替換 → 套用點反覆跑，直到重載換值；不在 catalog 的檔改了 → `watchIgnored`、不重載；檔被刪 → 重載失敗 `NotFound`、舊值照讀；**事件到了、還沒跑套用點 → 不重載**（`reloads` 不變，條件 2）；`rescan`（以測試替身的 `FileWatchDrain` 給）→ 戳記比較在執行器上跑完、**下一個套用點**才重載變了的（那之前 `reloads` 不變）；`failure` → 記在 `Watch()`、照常執行。`watchChanges` 的等式成立。
- **W2**（cpu，`world_asset.view`）：重載換值之後的下一個套用點：同一個 Handle 的 `Get` 是新值、`Revision` 是 2、`Modified()` 只列這個 id；再下一個套用點（沒有換值、沒有重拉）`Modified()` 是空的；兩個套用點之間重載兩次只列一次；新的生命不在 `Modified()`；`AssetRef` 的 `Revision` 和 Handle 的相同；`TypeOf(id)` 是 catalog 的 `type`；重載失敗出現在 `ReloadFailures()`、不在 `Failures()`；換值的工作在一幀中間完成時，這一幀的 System 看到舊值、下一個套用點才看到新值。兩個 World：各自的 `Modified()` 都列一次。
- **W3**（cpu，`world_asset.scenario`，ON 的組態、執行期選項關）：預設的 `AssetOptions`：不開 `FileWatch`（`Watch()` 的後端 `None`、沒有要求）；改了檔、跑套用點到同一個上限，`reloads == 0`、值不變。
- **W4**（cpu，OFF 的組態：`core` preset）：`os.file_watch` 一案：`FileWatch::Open` 回 `Unsupported`；`world_asset.scenario` 一案：`enabled = true` 的產品照常建好、`Watch()` 的後端是 `None`、帶 `Unsupported`；改了檔，`reloads == 0`。這兩案只在 OFF 編進測試（CMake 依開關選加哪一組），ON 的組態跑 O1、W1。
- **W5**（cpu，`world_asset.view`＋`world_asset.summary`）：兩個 Product（各自的 store 與 World），測試的執行器讓 c、a、b 三個 id 的重載在一邊照這個順序完成、另一邊照 b、c、a 完成，各跑一個套用點 → 兩邊的 `AssetModified` 都是 a、b、c，兩個 World 的 `World::Summary` 相同；同一個 id 兩次重拉之間重載兩次 → 一筆；沒有換值的套用點 → 零筆；準備函式的第一份視圖、新的生命 → 零筆；監看關 → 零筆、摘要和沒有重載的 World 相同；在重演的 schedule 掛一個讀 `AssetModified` 的 System → 啟動錯誤 RB-E8；`AssetModified` 的 id 集合恆等於同一個套用點的 `Modified()`；兩組不同的 id 的摘要不同（`HashValue` 寫了 id）。
- **R2**（cpu，`render.extract`）：材質檔重載（store 的 `Reload` 換成參數不同的 JSON）：同一個 `MeshMaterial3d` 下一幀抽出新的參數、draw 數不變；遊戲 shader 重載：新的 `ShaderId`，舊的 id 在 `EndFrame` 後 `DataOf` 為空；圖、模型重載：新的 `TextureId`／`MeshId`，舊的被 `Release`（計數）；作者持有的圖、模型、shader 不受影響；新的 life 照舊放掉舊的（B2 前的案原樣通過）。
- **G1**（gpu，`sdl_gpu.game_shader`，Lavapipe）：一個材質用處理過的遊戲 shader v1 畫出顏色 A；把它換成 v2（同一個 id、同一個 Handle，測試建置時處理好的兩個檔）重載 → 下一幀畫出顏色 B；後端的 loaded shader 數與 pipeline 數在放掉之後回到換之前的數。Mac 的 Metal 同一組（L1 的 macOS 只跑 cpu|shader，同 B2 的 G2）。
- **M**：既有測試照過（`os.*`、`asset.*`、`world_asset.*`、`render.*`、`sdl_gpu.*`、`ui.*`、`object_fps_pvp.*`、`build.*`、`cmake.*`）；L1 的警告計數不增加（ON、OFF 兩個組態）；第 20.5 節的突變全部 killed。

**兩種建置怎麼測**（修訂 2 更正，第 20.11 節 B1）：ON＝`ci-<os>`（繼承 `test`，三平台）跑 O1、W1～W3、W5、R1、R2、G1。OFF＝「Build and test core without the SDL Plugins」步驟（`core` preset），但它**只在 Linux 跑**（`cross-platform.yml:199-201`），所以今天 L1 裡 OFF 只有 Linux；macOS、Windows 的 OFF 只在 `build-and-validate` 的 release profile（手動觸發的驗收）建。OFF 時和平台有關的只有 OS 層（原生後端不編、Apple 不連 `CoreServices`）——asset／world_asset 沒有 `#if`，Linux 驗到的就是它們。macOS、Windows 的 OFF 照 Q-B3-4 的 C（使用者 2026-12-01 定）：`ci-<os>` 的 macOS、Windows job 各加一個小的 OFF 建置，只 configure `GYO_FILE_WATCH=OFF`、只建 `gyo_os` 與 OS 的測試，跑 `os.file_watch` 的 OFF 案（W4 的 OS 那一案）與連結守衛（Apple 的「OFF 不連 `CoreServices`」）。發版那一條明寫 OFF，在它的 configure log 看得到；不加新的守衛（`no-guards-against-misuse`）。

**在哪台機器跑**（同 B2 的分工，`v8-arch-gyo2-linux-compute-render-b2-b4`）：建置、cpu、突變、Lavapipe 的 G1 在 Linux 主機（`~/Workspace/render-b3`，`VK_ICD_FILENAMES` 指 Lavapipe，`xvfb-run`）；inotify 的 O1、W1 也在這裡先跑。這台 Mac 跑 FSEvents 的 O1、W1 與 Metal 的 G1；Windows 的 `ReadDirectoryChangesW` 由 L1 驗。每次執行加逾時、跑完確認程序結束；證據放主 checkout 的 `build/evidence/v8-arch-gyo2-render-b3/`。

**改判定的檢證**：

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| AS-10 (b) 的「一段生命只發佈一次 `Loaded` 的值」（`store: the result of an old life arriving late is cancelled`，突變 `as-store-complete-ignores-life`） | 舊的工作結果不蓋掉新的狀態 | **條文放寬**：同一段生命可以發佈多次值，但只經 `Reload`、每次 `revision` 加一 | 取消的條件加上「嘗試序號不是最新」——同一段生命裡的舊重載結果也取消 | 既有守衛與突變不動；R1 的「先完成的舊嘗試被取消」＋突變守新的一半 | 既有案的期待值不動 |
| asset 頁第 8 節「`AssetView` 告知用輪詢，不用 Kernel 的 `Message`」 | 換值的通知不讓同一個 World 狀態有兩種摘要 | World 裡多一種進摘要的紀錄（`AssetModified`） | 只在套用點送、照 id 排序、一個 id 一筆、和 `Modified()` 同一組；監看沒開時零筆 | W5（兩種完成順序同一個摘要；監看關時摘要不變）；`AssetView` 照舊不寫雜湊（既有 `summary:` 的案不動） | W5 與突變；asset 頁第 8 節的改前改後（使用者已看過，`-render-b3-change-plan`） |
| `gyo_expect_os_links`（`tests/common/os/CMakeLists.txt:91-98`）與 os.md DI 3 | `GYO::OS` 只連 Base 與 OS 的系統函式庫，沒有第三方 | Apple 且 `GYO_FILE_WATCH=ON` 時清單多 `CoreServices` | `GYO_FILE_WATCH=OFF` 時清單照現在（OFF 的建置連到 `CoreServices` 就失敗） | 它仍是 OS 的系統 framework，DI 3 的字面本來就允許；`os_boundary_guard.py`、DI 4 的標頭檢查照跑 | 守衛的 diff 只多一個條件與一個名字 |
| RD-6、RD-9 的「同一個素材以新的 life 再被要求時放掉舊的」（`[p2-image-new-life]` 等）、B2 的 `ShaderKey` | 舊值的 GPU 物件不留、不畫錯值 | 無 | 鍵多 `revision`：同一段生命換了值也放掉舊的 | 既有案的輸入與期待值不動（`revision` 都是 1）；R2 的新案 | diff 只在鍵與比較 |
| AS-8 的件數等式 | 每個工作、請求都有去處 | 引用等式裡的 `referenceCyclic` 可以減少（循環被重載解開時移回請求那一支；原本只會增加） | 多 `reloads`、監看的等式 | 既有等式不變（重載的工作照舊進 `jobsQueued`）；R1 的循環案守移回的那一筆 | 既有案的期待值不動 |
| AS-13（依賴由 Engine 推出、結果和完成順序無關）與 `MarkCycles`「只標不解」 | 循環的判斷和完成順序無關 | Cyclic 的邊可以改回 Held（只在換值之後的重算） | 換值之後同樣要和完成順序無關（R1 的兩種完成順序） | 既有 `depend:` 的循環案不動（沒有重載時永遠不解） | 既有案的期待值不動；R1 新案 |
| AS-5 的「不比生命序號與嘗試序號」 | store 的內容和完成順序、發佈切分無關 | 比較時多略過 `revision` | 無 | 既有 `equiv:` 的案不動（沒有重載時 `revision` 都是 1） | 條文多一個詞 |
| os.md DI 6「OS 的 callback 只寫一個 lock-free 的 atomic」 | OS 的 callback 不做會失敗或阻塞的事、不丟例外過界 | `FileWatch` 的通知 callback 可以拿自己佇列的 mutex、配置記憶體（第 20.3 節第 2 點） | 全包 `try`／`catch (...)`、`noexcept`，失敗只設 atomic 的 `rescan` | signal 與 console 的 handler 照舊（既有 `ConsoleTests`、`WakeSignalTests` 不動）；O1 | 條文改寫只多 `FileWatch` 一項 |
| os.md DI 8「只持有自己的 OS 資源；查詢不快取來做判斷」 | OS 層不替呼叫端保存會過時的事實 | `FileWatch` 持有執行緒、佇列與輪詢的上一輪戳記 | 那些只在 `FileWatch` 物件裡、解構就放掉（O1 的執行緒數）；`Stat` 等查詢照舊每次讀 OS | `WakeSignal` 的先例與它的守衛不動 | 條文改寫只多 `FileWatch` 一項 |

沒有既有判定被刪掉；放寬的是 AS-10 (b)、asset 頁第 8 節、AS-13 的循環只標不解、AS-5 的比較、os.md DI 6、DI 8 的條文，與 Apple 的連結清單多一項（上表各寫五點）。world_asset 多一條公開的連結 `GYO::OS`（沒有守衛列它的連結清單；寫在 asset 頁第 6 節）。

### 20.5 測試與突變

- **測試**：新 `tests/common/os/FileWatchTests.cpp`（`os.file_watch`，O1、W4 的一案）；`tests/common/asset/StoreTests.cpp`（`asset.store`）加 R1；新 `tests/common/world_asset/WatchTests.cpp`（新群組 `world_asset.watch`，標籤 `cpu`，`TIMEOUT 60`；要真的 `WorkerPool` 與套用點，放 world_asset——`gyo_asset_tests` 只連 `GYO::Asset`，AS-3）；`tests/common/world_asset/ViewTests.cpp`（`world_asset.view`）加 W2、W5；`ScenarioTests.cpp` 加 W3、W4 的一案；`SummaryTests.cpp`（`world_asset.summary`）加 W5 的摘要；`tests/common/render/PipelineWorldTests.cpp`（`render.extract`）加 R2；`plugins/sdl_gpu/tests/` 的 `game_shader` 加 G1。
- **突變**（修訂 2 重排，第 20.11 節 B6）：每個目錄一個檔——`tests/common/os/file_watch_mutations.json`、`tests/common/asset/reload_mutations.json`、`tests/common/world_asset/reload_mutations.json`、`tests/common/render/hot_reload_mutations.json`（突變在 Linux 主機跑，OFF 的那幾個在 Linux 的 OFF 建置跑）。改的條文：AS-5、AS-8、AS-10、AS-13、新 AS-15、asset 頁第 8 節、RD-6、RD-9、RD-19、os.md 新 DI 12、DI 3、DI 6、DI 8，共 13 條，**門檻 65**。預定 42 個（每個寫出別的抓不到的錯）：
  - OS（`FileWatch`，11）：不遞迴；rename 進來不報；同一路徑不合併；`Drain` 會阻塞；輪詢不看大小；解構不停執行緒（`/proc/self/task`）；OFF 時 `Open` 回成功；檔案系統的判法結果不用（網路磁碟照樣原生）；`NotFound` 也改用輪詢；inotify 的新目錄不掃；監看死掉不報 `failure`。
  - store（13）：重載給新的生命（舊 Handle 變 `Queued`）；`revision` 不加；先完成的舊嘗試照樣發佈；重載失敗時清掉舊值；重載失敗時改成 `Failed`；重載失敗不記；成功不清上一次的失敗；先放舊邊再加新邊；沒有 info 也排工作；`reloadsIgnored` 不計；`Loading` 中的改動不再排；`Failed` 的不重判；循環解開不改回持有。
  - 監看（world_asset，6）：預設開著；事件一到就重載（不等套用點）；`rescan` 時不比戳記；重掃的結果當場 `Reload`（不等下一個套用點）；不在 catalog 的路徑也重載；開不起來不記 `Watch()`。
  - 視圖（4）：`Modified()` 列新的生命；下一次重拉仍列；沒有重拉時不清；`AssetRef` 的 `Revision` 回 0。
  - `AssetModified`（5）：照完成順序寫（不排序）；每次重載一筆；新的生命也送；`HashValue` 不寫 id；準備函式也送。
  - render（3）：`ImageKey`、`ShaderKey`、`ModelMeshKey` 各不比 `revision`。
  - **不做成突變、靠審查的**（在突變主機上殺不掉，硬留會讓「全部 killed」做不到）：溢位不設 `rescan`（Linux 觸發不了，Windows 的案在 L1）；戳記在讀檔之後才記（外面分不出先後）；OFF 時仍編進原生後端（Linux 的 inotify 不多連任何函式庫，連結守衛只在 Apple 抓得到——由 Q-B3-4 C 的 L1 macOS OFF 建置抓）。
  - 超過 65 時先停下報數量與理由。
- **既有突變**（D184）：find 落在本批改過的行的全部重跑（asset 的 `as-store-complete-ignores-life`、`as-store-cancel-uncounted`、`as-store-edge-holds-nothing`、`aw-apply-mid-frame`、`aw-view-life`；OS 的 `guard_mutations.json` 裡連結清單的；render 的 `[p2-image-new-life]` 一帶、B2 的 `shader_asset_mutations.json` 裡 `RenderShaders` 的鍵與 `EndFrame`）；find 對不到的照新程式改寫 find（守的性質不變），結果記在 dev_log。

### 20.6 DI 定稿

- **AS-10 (b)**（改寫）：綁定只有 store 換。一段生命的第一個值在第一次完成時發佈；之後只有重載（`Reload`）能在**同一段生命**裡換值，每次 `revision` 加一；工作的結果只在（生命序號、嘗試序號）都是最新時發佈。值本身照 (a) 不可變。
- **AS-15 熱重載**（新）：store 的 `Reload` 照狀態分：`Loaded` 的排工作、狀態留 `Loaded`、舊值照讀，成功時換值並換依賴邊（先加新邊、再放舊邊；循環被解開的邊改回持有），失敗時只記重載失敗；`Queued`／`Loading` 的在完成後當場再排一次；`Failed` 的重判；不連鎖重載父項。每個工作讀檔前經 IO 記（修改時間、大小）。監看是 `AssetWatchOptions`（預設關、Product 一份），`FileWatch` 由 world_asset 持有；改動**只在套用點拉**，路徑照 catalog 對到 entry；`rescan` 時在執行器上比戳記，結果在下一個套用點才重載；`FileWatch` 開不起來或死掉照常執行、記在 `Watch()`。World 在套用點看到新值（AS-4）。換值的通知有兩種、作者選用：`AssetView::Revision`／`Modified()`（不會漏）與 Kernel 的 `Message` `AssetModified{id}`（只在套用點送、同一次重拉照 id 排序、每個 id 一筆、和 `Modified()` 同一組、有 `HashValue`）；`ReloadFailures()` 給重載失敗。守衛：`asset.store`（R1）、`world_asset.watch`（W1）、`world_asset.view`（W2、W5）、`world_asset.scenario`（W3、W4）、`world_asset.summary`（W5）；突變 `tests/common/asset/reload_mutations.json`、`tests/common/world_asset/reload_mutations.json`。
- **AS-8**（補）：`reloads == reloadsQueued + reloadsIgnored`；重載的工作照舊在 `jobsQueued` 的等式裡。
- **asset 頁第 8 節**（改）：照使用者看過的改後全文（同一個 PR 已改）。
- **os.md DI 12 `FileWatch`**（新）：一個對外介面遞迴監看一個目錄；原生後端（inotify、FSEvents、`ReadDirectoryChangesW`）為主、輪詢為後備（`Auto`：原生收不到事件的檔案系統、或原生這條路開不起來），`Backend()` 照實回報；監看死掉在 `Drain` 的 `failure` 回報；原生的執行緒只把改動放進自己的佇列、不呼叫回呼，呼叫端以不阻塞的 `Drain` 決定什麼時候拉；同一路徑兩次 `Drain` 之間只留一筆；事件遺失時報 `rescan`；`GYO_FILE_WATCH=OFF` 時原生與輪詢都不編進去，`Open` 回 `Unsupported`。守衛：`os.file_watch`（O1、W4）；突變 `file_watch_mutations.json`。
- **os.md DI 3**（補）：Apple 且 `GYO_FILE_WATCH=ON` 時 `GYO::OS` 另連 `CoreServices`（FSEvents）。
- **os.md DI 6、DI 8**（改寫）：照第 20.4 節的表（`FileWatch` 的通知 callback 全包、失敗只設 atomic；`FileWatch` 是持有狀態的監看物件）。
- **AS-5**（補）：比較時也略過 `revision`。**AS-13**（補）：循環的邊在換值之後的重算裡可以改回持有，計數移回請求那一支。
- **RD-6、RD-9、RD-19**（補）：素材的保留（貼圖、模型網格、遊戲 shader）以（id、life、revision）為鍵；同一個素材的鍵換了，舊的放掉。守衛：`render.extract`（R2）、`sdl_gpu.game_shader`（G1）；突變 `hot_reload_mutations.json`。
- asset 頁 RC-AS4 的前一半（熱重載）在本批解；`#label`（子 asset）與「解碼中途要拿依賴的值」照留。

### 20.7 RC

- **RC-B3-1**：判法沒認出來的檔案系統（新的虛擬化掛載）上原生開得起來但不送事件 → 判法的表加一項；今天作者以 `Polling` 指定。
- **RC-B3-2**：輪詢後備與重掃以修改時間比，精度粗的檔案系統（FAT、HFS+ 的秒）漏掉「大小相同、同一秒內換」的改動 → `FileStatus` 加檔案的身分（inode／file id；原子替換一定換身分）。
- **RC-B3-3**：某個 loader 要在解碼中途讀別的值或別的檔（RC-AS4 的後一半）→ 父項跟著依賴重載（Bevy 的 loader dependents）。
- **RC-B3-4**：作者要在遊戲裡手動重載（除錯鍵、編輯器）→ `AssetRequests` 加 `Reload(handle)`。
- **RC-B3-5**：catalog 本身要熱重載（開發中加新的項目、改 id）→ 重讀 catalog、新的 entry 進 store；今天改 catalog 要重開產品。
- **RC-B3-6**：重載時建 pipeline 的停頓在開發時造成困擾 → 背景建 shader／pipeline，好了再換 id（Bevy 的 pipeline cache 非同步建）。
- **RC-B3-7**：讀者要 `Added`、`Removed`、`LoadedWithDependencies` 這類事件（Bevy 的 `AssetEvent` 其餘幾種）→ 照 `AssetModified` 的規則（套用點、照 id 排序）加。
- **RC-B3-8**：一個套用點換值超過 `AssetModified` 的容量（1024）成為實際的情況（整批重新組裝）→ 容量改成 `AssetOptions` 的設定。
- **RC-B3-9**：同一個產品裡權威／回滾的 World 不要看到換值、其他 World 要 → 監看或換值以 World 為單位開（今天是 Product 一份）。
- **RC-B3-10**：`RenderShaders` 的格子只增不減，開發時重載次數多到表的成本看得出來 → 放掉的格子回收（id 照舊不重用）。

### 20.8 停止條件

- B2（#394）還沒合併時不實作；合併後 B2 的 `ShaderKey`、`AssetView::Life`、`RenderImages`／`RenderModelMeshes` 的形狀和第 20.1 節不同到第 20.3 節第 6 點照不上 → 停下交主會話。
- 某個平台的原生 API 報不出原子替換（rename 進來）或檔案層級的事件 → 停下回報實測與出處，不在那個平台改用輪詢充數。
- 溢位（`rescan`）在某個平台的測試裡觸發不了 → 照實回報那個平台的判定少一案，不加只給測試用的旋鈕（除非使用者同意）。
- 實作需要改 Kernel、orchestration、`FileWatch` 以外的 OS 層公開介面、組裝（#399 的機制），或 object_fps_pvp 的程式 → 停下回報。
- macOS、Windows 的 OFF 照 Q-B3-4 的 C：`cross-platform.yml` 的改動在本批，只限「macOS、Windows job 各加一個只建 OS 層與它的測試的 OFF 建置」；超出這個範圍（例：要動 `core` 那一步、要加新的 job）就停下交主會話。
- 「同一段生命裡換值」讓 AS-5、AS-11 的既有守衛必須改期待值才能過 → 停下，照第 20.4 節的表寫五點交使用者。
- 第 20.4 節的表以外，有既有判定要放寬或刪掉 → 停下寫五點。
- O1、W1 在某個平台上靠 CTest 的逾時才結束 → 停下回報實測，不加 sleep、不放寬判定。
- L1 的警告計數因本批增加，或 `core`（OFF）那一步失敗，而且不是能直接修的 → 停下回報。
- render 以外還有以（id、life）為鍵的保留（`world_ui` 的字型已知，第 20.9 節）→ 列出、交主會話，不在本批改。
- 突變超過 45 個 → 停下報數量與理由。
- 時間：估 **38～54 h**（原 14～20 h；32～46 h 是使用者 2026-12-01 知悉的（`-render-b3-change-plan`）；修訂 2 再加 6～8 h：檔案系統的判法、inotify 的新目錄與監看死掉、載入中的改動、循環解開。修訂 2 的估時隨動工前核准一起交），超過 1.5 倍（81 h）或單一問題超過 2 小時 → 停下回報（`time-box-and-decision-gate`）。

### 20.9 不做

常駐的「改來源就重處理」工具（RC-AP6，工具卡）；catalog 的熱重載（RC-B3-5）；連鎖重載（RC-B3-3）；作者手動重載的入口（RC-B3-4）；`AssetModified` 以外的 asset 事件（RC-B3-7）；`FileWatch` 的其他使用者（設定重載、地圖編輯器預覽、mod 資料夾）的接法；`world_ui` 字型的跟上（交主會話排後續，見下）；內建 shader 的熱重載（內建的嵌在 `sdl_gpu` 裡、不是 catalog 的項，P22 (a)）；Object_PvP 的開發用開關（PvP 卡照模式配置接）；Match 的內容（`PW::LoadGameContent` 不經 store）。

**交主會話的後續**（不在本批）：`world_ui` 的 `AddFonts` 以字型 id 為鍵（`WorldUiModule.cpp:300-318`），字型檔重載後 UI 照舊用舊字型；要跟上時由 UI 那一側改成以（id、life、revision）為鍵，或讀 `AssetModified` 換字型。

### 20.10 使用者的決定

三題都已定（2026-12-01，side chat「btw: 來」轉主會話；都不是動工前核准）。

1. **Q-B3-1 怎麼看出檔變了：B**（卡片原推薦 A）。原話：「我會選B，同時也是完善底層通知機制，你認為如何？」（side chat 同意並附兩個條件，使用者沒有反對）→「機制就是壓力，你一直避免使用的話，OS層永遠長不起來。」HANDOFF `v8-arch-gyo2-render-b3-q1`。條件：(1) 對外一個介面，原生為主、輪詢後備，網路磁碟、Docker／WSL 掛載、Windows 緩衝溢位時整體重掃（notify 同時有 `RecommendedWatcher` 與 `PollWatcher`）；(2) 原生事件只進佇列，在 asset 的套用點一次拉出（決定性）。寫在第 20.3 節第 2、3 點。比過的：A 只用 `Stat` 輪詢（Godot 編輯器）；C 第三方函式庫當 Plugin。卡片原本否定 B 的理由（「看不到這個成本換得到什麼」「沒觀測到成本前不擴大」）作廢。
2. **Q-B3-2 發版怎麼關：B**（卡片原推薦 A）。原話：「選B」。HANDOFF `v8-arch-gyo2-render-b3-q2`。理由：Q-B3-1 改成原生之後，A 的前提「不開就沒有成本」不成立——發版會帶三份原生監看與它們的執行緒，同 Bevy 另設 feature 的理由；執行期選項保留（AGENTS §1.10）。代價：開、關兩種建置都要測（第 20.4 節：用既有的 `core` 那一步，不加 L1 組態）。比過的：A 只有執行期選項、預設關；C 只看建置組態。寫在第 20.3 節第 5 點。
3. **Q-B3-3 `Modified` 用什麼形狀告訴外面：C**（卡片原推薦 A）。原話：「為何B不行。」（side chat 回 B 不是不行，並提出 C）→「可以，選C，選擇權交給作者。」HANDOFF `v8-arch-gyo2-render-b3-q3`。理由：卡片說 B 會讓同一個 World 狀態出兩種摘要，這可以解——只在套用點送、照 id 排序；兩種的差別在會不會漏（序號不會漏，給 render；事件有壽命，給換了就反應一次的）。比過的：A 只有輪詢；B 只有 Message。寫在第 20.3 節第 3、4 點；asset 頁第 8 節同 PR 改。
4. **照清單改、`AssetModified` 不分型別**：原話「照建議」（選項 A 照清單改＋不分型別〔推薦〕／B 照清單改但照 Bevy 分型別）。HANDOFF `v8-arch-gyo2-render-b3-change-plan`。asset 頁第 8 節的改前改後使用者已看過三處差別；估時 32～46 h 已知悉。不分型別和 Bevy 的衝突點、膠水量、讀者的查法在第 20.3 節第 4 點。

**卡片判、和 Bevy 不同的、供知悉**（可推翻）：重載失敗時狀態留 `Loaded`、舊值照讀（Bevy 改成 `Failed`、值也留著）；不連鎖重載父項（RC-B3-3）；作者的 System 沒有手動重載的入口（RC-B3-4）；render 的三個保留都跟著換（不只 shader）；不去抖動（stage 原子替換＋套用點合併）；`GYO_FILE_WATCH` 的名字跟著 OS 層的機制、OFF 時 `Open` 回 `Unsupported`（不拿掉標頭）；macOS 用 FSEvents（DI 3 的連結清單多 `CoreServices`；比過 kqueue）；`AssetView::TypeOf`。重新處理由建置命令做是已定的（第 4.6 節、asset 處理第 4.8 節），不是本批的題。

**修訂 2 加的卡片判**（敵對式檢查之後，第 20.11 節；可推翻）：`Auto` 先判檔案系統（網路磁碟、9P、FUSE、virtiofs 用輪詢）；os.md DI 6、DI 8 的字面放寬（`FileWatch` 的通知 callback 全包、只設 atomic；`FileWatch` 是持有狀態的監看物件）；第一次載入還在路上時改了檔，完成後當場再排一次重載；`Failed` 的項目檔出現後重判；循環被重載解開時邊改回持有（AS-13）；重掃的結果下一個套用點才重載；`Modified()` 沒重拉時清空；監看是 Product 一份（帶權威、回滾 World 的產品開了＝接受判定內容中途換，RC-B3-9）；world_asset 多連 `GYO::OS`；三個在突變主機上殺不掉的突變改成靠審查。

**還要你定的（修訂 2 新增）**：

5. **Q-B3-4 OFF 的建置在 macOS、Windows 怎麼驗：C**（使用者 2026-12-01 在動工前核准時一併定，原話「3、5 照推薦」，HANDOFF `v8-arch-gyo2-render-b3-approved`；Q-B3-2 B 的「開、關兩種建置都要測」；敵對式檢查查到 L1 的 `core` 那一步只在 Linux 跑，`cross-platform.yml:199-201`）。比過的選項：
   - **A 維持現狀**：L1 裡 OFF 只有 Linux；macOS、Windows 的 OFF 只在 `build-and-validate` 的 release profile（手動觸發的驗收）建。`cross-platform.yml` 不改。代價：Apple 的「OFF 不連 `CoreServices`」與 Windows 的 OFF 平時沒有人建，壞了要到發版驗收才知道。
   - **B 讓 `core` 那一步三平台都跑**：拿掉 `runner.os == 'Linux'`。OFF 在三平台都是完整的建置與測試。代價：macOS、Windows 各多一次完整的 core 建置與測試（CI 時間），而且那一步帶著 SDL Plugin 的移除檢查，在 macOS、Windows 上能不能照跑〔未確認〕，要先試。
   - **C（建議）在 `ci-<os>` 的 macOS、Windows job 加一個小的 OFF 建置**：只 configure `GYO_FILE_WATCH=OFF`、只建 `gyo_os` 與 OS 的測試，跑 `os.file_watch` 的 OFF 案與連結守衛。OFF 時和平台有關的只有 OS 層（asset／world_asset 沒有 `#if`，Linux 的 OFF 已經驗到），所以只驗 OS 層就夠，成本是兩個平台各多一個很小的建置。

**動工前核准**：使用者 2026-12-01 在主會話說「3、5 照推薦」（第 5 項是 #403；HANDOFF `v8-arch-gyo2-render-b3-approved`），核准的是修訂 2（head `483d958c`），涵蓋 Q-B3-1 B、Q-B3-2 B、Q-B3-3 C、`AssetModified` 不分型別、敵對式檢查的處理（第 20.11 節）、修訂 2 加的卡片判、Q-B3-4 C、估時 38～54 h。實作等 B2（#394）合併後 fetch＋merge `gyo2` 再開始（不 rebase）。

### 20.11 修訂 2：敵對式檢查之後（2026-12-01）

敵對式檢查（Opus／high，脈絡分離：只給本節與 HANDOFF 的 `-render-b3-q1`～`-q3`、`-render-b3-change-plan`；可讀程式與 Bevy、Godot 的原始碼核對引用）：Blocker 6、Should 12、Nit 8。報告的全文在本卡的對話裡（宣告階段沒有證據目錄）。逐項處理：

| 指摘 | 處理 |
|---|---|
| B1 L1 的 `core`（OFF）只在 Linux 跑，宣告寫成三平台 | 採用：第 20.4 節「兩種建置怎麼測」照實改寫；macOS、Windows 怎麼驗交使用者（Q-B3-4） |
| B2 os.md DI 6（OS callback 只寫 atomic）、DI 8（不快取來做判斷）被放寬卻沒寫進改判定的檢證 | 採用：第 20.3 節第 2 點寫明怎麼放寬、FSEvents 的 callback 全包只設 atomic；第 20.4 節的表各寫五點；DI 改寫列進第 20.6 節 |
| B3 使用者的條件 1（網路磁碟、Docker／WSL 用輪詢）只做了「開原生失敗才後備」，掛載上原生開得起來卻收不到事件 | 採用：`Auto` 先以 `statfs`／`GetDriveTypeW` 判檔案系統（第 20.3 節第 2 點）；O1 加判法的案；RC-B3-1 縮成「判法沒認出來的」 |
| B4 第一次載入還在路上時改了檔，事件被當成 `watchIgnored`，值一直是舊的；`Failed` 的也永遠不重試 | 採用：`Reload` 照狀態分（第 20.3 節第 1 點）；R1 加兩案；突變加兩個 |
| B5 重載解開循環時沒有設計（`MarkCycles` 只標不解），AS-13、AS-8 受影響 | 採用：邊改回持有、計數移回（第 20.3 節第 1 點）；第 20.4 節的表加 AS-13、AS-8 的放寬面；R1 加循環案 |
| B6 幾個預定的突變在突變主機上殺不掉 | 採用：重排成 42 個（第 20.5 節）；殺不掉的三個改成靠審查並寫明理由；「解構不停執行緒」改以 `/proc/self/task` 驗；「`Auto` 不後備」換成判法與 `NotFound` 的兩個 |
| S W1 放 `asset` 會破 AS-3（`gyo_asset_tests` 只連 `GYO::Asset`） | 採用：改成 `world_asset.watch` |
| S asset 直接呼叫 `OS::Stat` 繞過 IO；`FileWatchBackend` 進 asset 的選項會多連結 | 採用：戳記經 IO 的 `NativeFileSystem::Stat`；`FileWatch` 只在 world_asset，world_asset 多公開連 `GYO::OS`（寫明） |
| S OS 層沒有「開執行緒」的型別、沒有列目錄 | 採用：原生後端用 `std::thread`；輪詢在 OS 層裡用 `std::filesystem`（DI 2 只管 OS 層以外） |
| S `Auto` 哪些錯改用輪詢沒寫；`NotFound` 若改用輪詢會和 O1 矛盾 | 採用：只對原生這條路的失敗改用輪詢（第 20.3 節第 2 點） |
| S inotify 不遞迴、遮罩、`ENOSPC`；FSEvents 的符號連結；目錄 rename 進來 | 採用：第 20.3 節第 2 點「各後端的細節」；O1 加案 |
| S `Open` 之後監看死掉沒有回報管道 | 採用：`FileWatchDrain::failure`；記在 `Watch()` |
| S 重掃之後在哪裡 `Reload` 沒寫；每個工作都要記戳記 | 採用：結果交回 world_asset、下一個套用點才重載；每個工作都記 |
| S 沒有重拉時 `Modified()` 要清空 | 採用：寫明；突變加一個 |
| S 監看是 Product 一份，權威／回滾的 World 也看到換值；回滾裡讀 `AssetModified` 撞 RB-E8 | 採用：寫明限制與 RB-E8（第 20.3 節第 3、4 點）；W5 加 RB-E8 的案；一個 World 一個開關是 RC-B3-9 |
| S「摘要和沒有這個功能時相同」不對（登記 message 本身改變摘要與指紋） | 採用：改成「只差在多登記一個 message 型別，Client 與 Match 一致」 |
| S 監看的件數沒有等式；AS-5 要略過 `revision` | 採用：`watchChanges` 的等式（第 20.3 節第 3 點）；AS-5 列進表 |
| S 模型網格換的那一幀可能少畫；`RenderShaders` 只增不減 | 採用：寫明（第 20.3 節第 6 點）；RC-B3-10 |
| N Bevy 建 watcher 失敗是 panic、不是警告 | 採用：第 20.1 節的表與偏離表 |
| N Bevy 也有不會漏的 `AssetChanges` | 採用：第 20.1 節的表 |
| N 突變的數目、每個目錄一個檔、W5 要兩個 Product、`src/sys/linux` 也給其他平台用、B2 的 head、`AssetModified` 的容量 | 採用：各處照改（第 20.5 節、W5、第 20.3 節第 2 點、讀的版本、RC-B3-8） |
| 檢查者沒查的（Bevy `server/mod.rs:1895-1905`、`assets.rs:440-451,680-687,704-724`、`pipeline_cache.rs`；notify 的〔知〕；`MoveFileEx` 對開著 `FILE_SHARE_DELETE` 的檔） | 卡片寫宣告時讀過前兩組 Bevy 的行（第 20.1 節）；notify 照舊標〔知〕；`MoveFileEx` 的那一點實作時在 Windows 的 W1 驗（原子替換的案） |

### 20.12 實作時補上或和上面不同的地方（2026-12-01，卡片判）

照第 20.3 節實作；下面是宣告沒寫到、或實作時才定的。第 20.6 節的 DI 照舊（字面在 asset 頁、os.md、render 頁補齊），沒有放寬第 20.4 節的表以外的既有判定。

1. **監看的計數與狀態放在 world_asset**：宣告寫「`AssetStoreDiagnostics::Watch()`」；asset 不連 OS 層、不認得 `FileWatch`，所以改成 world_asset 在 Product 共用處另建 `AssetWatchDiagnostics`（`Counts()`、`Status()`），計數 `AssetWatchCounts{changes, reloads, ignored, rescans, rescanReloads}`（`changes == reloads + ignored`）。宣告的 `rescanStats` 不做：`ChangedSinceRead` 不回報 `Stat` 的次數，也沒有人要讀它。
2. **`AssetWatcher::Apply` 拆成 `Drain`＋`ApplyDrain`**：W1 的 rescan 案直接給 `ApplyDrain` 一個 `rescan = true` 的 drain（不加只給測試的旋鈕，是同一個流程的兩半）。（2026-12-02 Q-B3-5 定 B 之後拿掉 `ApplyDrain`：測試改從作者的來源給 drain，第 20.13 節末。）`Apply` 與 `Stop` 各拿一把鎖：兩個 World 的套用點可能在兩條執行緒上。
3. **`Modified()` 不含第一個值**：比較時要求上一份視圖的記錄已經有值（`revision > 0`）——第一次載好（0→1）不是「換值」。W3（監看關著卻收到 `AssetModified`）抓到的。
4. **FSEvents 在 `Open` 時 flush 並丟掉事件**：FSEvents 會把 stream 開始前剛寫的檔的事件送來（W1 的「catalog 外的檔」案在 Mac 上多了 2 次重載），所以和輪詢的「第一輪是基準」一樣，報的是 `Open` 回來之後的改動。
5. **inotify：目錄被移走是 rescan**：移走的目錄裡有哪些檔，事件不會一一給；照實報 `rescan`。
6. **測試的等待有上限**：宣告寫「計時用 CTest 的逾時」；突變執行器把逾時算成沒殺掉（`tests/common/mutation/run_mutations.py:121-128`），所以等事件的迴圈改成 20 秒內沒等到就以「`[waited]` 什麼沒來」失敗（仍不 sleep），CTest 的逾時照舊是外層的上限。
7. **R2 的模型案用測試自己的 loader**：`skinned_bar.fbx` 是蒙皮網格、每幀給頂點，不經保留的模型網格（RD-9），測不到換值；改用 type `model`、format `testmodel` 的測試 loader（一個不帶蒙皮的三角形），走同一條 asset 路。
8. **G1**：加 `GPUDevice::PipelineCount()`（同 `TextureCount`、`LoadedShaderCount` 的診斷讀法）與測試 shader `test_material_swap`（`test_material_tint` 的 ABI、補色），在這台 Mac 的 Metal 上通過。
9. **W5 的 RB-E8 案不另立**：`AssetModified` 的寫者是 `ApplyAssets`（`Main/First`，不在重演的 schedule），在重演的 schedule 讀它，正是 rollback 既有的通用判定 `[rb-msg-written-outside]`（`tests/common/rollback/CheckTests.cpp:129-134`）守的情況；為它讓 rollback 的測試連 world_asset 不加任何機制。
10. **突變**：42 個，和第 20.5 節的分組數目一樣，內容有換：殺不掉、改成靠審查的多了「執行緒沒停」（detach 之後從外面看不出來而不起競態）、「OFF 時 `Open` 成功」與「開不起來不記」（OFF 的建置不是突變的建置；由 L1 的 OFF 建置守）、「新的生命也列進 `Modified()`」（同一個 World 的兩份連續視圖之間不會跨過移除與再請求，life 的比較照留）、「先放舊邊再加新邊」（移除要等維護，先後從外面看不出來）、「`Drain` 會阻塞」「事件一到就重載」「準備函式也送」「每次重載一筆」（不是一行改動做得出的獨立錯誤）；新加的有「最後的 kind 沒留」「rescan 沒清」「停了之後還收改動」「failure 沒記」「輪詢只比大小」「根是檔案也收」「第一個值的 revision 是 0」「ChangedSinceRead 只看出現與不見」「改動沒計數」「重掃沒開工作」「`AssetRef` 的 revision 回 0」「`AssetModified` 沒送」「圖／模型的鍵沒讀 revision」「`RenderShaders` 的鍵略過 revision」。理由各寫在四個突變檔的 `description`。
11. **既有測試輸入的改寫**（期待值不動）：`ShaderKey`、`ModelMeshKey` 多了 `revision` 欄位，以位置初始化、第三個值是 `nullptr` 的兩處改成指名初始化（`ShaderDataTests.cpp`、`Pipeline3dTests.cpp`）；`[rd-loaded-asset-life]` 的訊息「a reloaded asset」改成「requested again」（它守的是新的 life）；`os.header_hygiene` 要求每個公開標頭被 include，加上 `FileWatch.hpp`；`test_workflow_gates` 的 preset 案多守 `GYO_FILE_WATCH`（收緊）。
12. **`ReloadTests` 的 `RecordOf` 回傳副本**：回傳指向參數裡物件的參考，GCC 14 的 `-Wdangling-reference` 誤報，L1 的警告計數會擋。

### 20.13 設計審查、純粹 Code Review 與 L1 之後（2026-12-01）

兩份審查的報告在主 checkout 的 `build/evidence/v8-arch-gyo2-render-b3/`：設計審查（Opus／high，`design-review.md`）Blocker 0、Should 4、Nit 6；純粹 Code Review（Fable 5.2／high，`pure-code-review.md`）高 2、中 6、低 15。範圍 `ce90506c..65cf088b`。逐項處理：

| 指摘 | 處理 |
|---|---|
| 設計 S1、純淨 M4：重掃的工作搬到了 world_asset、自己重做一套工作的生命週期（兩把鎖、三個旗標、捕捉 store 的裸指標、`Stop()` 的先後） | 採用（照宣告搬回 store）：`AssetStore::StartChangedScan()`（store 自己的工作，一次一個、Shutdown 會等它）＋`TakeChangedScan()`；`AssetWatcher` 不再管工作，`Rescan`、`Stop()`、執行器的指標都拿掉 |
| 設計 S2、純淨 M1：`Info::reloading` 沒人讀；「首次載入還是重載」從狀態反推；載入中改檔（`dirty`）與重載（嘗試序號）兩套取消機制 | 採用：拿掉 `reloading`、`dirty`；`Job` 帶 `JobKind{Load, Reload}`；載入中改檔也排一個新的工作、舊的結果以嘗試序號取消（一套機制）。R1 的那案照新行為改（第一個工作讀到舊位元組，它的結果取消、新工作的值是第一個值）；突變 `rl-dirty-dropped` 換成 `rl-in-flight-not-requeued`。`Branch::*Reloading` 的改名不在本批（既有的名字） |
| 設計 S3、純淨 H1：各後端的 `Changed` 時機與「目錄消失」行為不同 | 採用：目錄消失三個原生後端一律報 rescan（inotify 另外拿掉那棵樹的 watch；macOS 對不存在的目錄事件報 rescan；Windows 分不出被刪的是不是目錄，每次刪除都另報 rescan），輪詢照舊逐檔 `Removed`；`Changed` 的時機在標頭與 os.md DI 12 照實寫（Linux 寫完關檔，其餘可能在寫到一半時），要整檔的呼叫端靠原子替換或自己等安靜。新判定「目錄移出 root 是 rescan 或檔各 `Removed`、之後不會以舊路徑回報」；突變 `fw-moved-out-watches-kept`。去抖動照卡片判不做（stage 原子替換） |
| 純淨 H2：inotify 子目錄加不上 watch 時只報 rescan、靜默變成只看一部分 | 採用：`Open` 時任何目錄加不上（`ENOSPC`、`EACCES`）就回錯（`Auto` 因此退到輪詢）；執行中新目錄加不上是監看停止（`failure`） |
| 純淨 M2：輪詢的暫時走訪錯誤變成終局；`Fail` 之後 runner 還在走；watcher 收到失敗不關 | 採用：輪詢只有根不見了才 `Fail` 並停下執行緒，走訪不完整報 rescan；`AssetWatcher` 收到 `failure` 就關掉監看 |
| 純淨 L4：捏造的 native 錯誤碼 | 採用：沒有 OS 錯誤碼的失敗（FSEvents 拒絕、平台沒有）用不帶 native 的形式；`std::filesystem` 的錯誤在 Windows 標 Win32 |
| 純淨 L5、L6、L7（一部分）、L2、L11、設計 N1、N3、N5、N6、純淨 L9（一部分）、L14 | 採用：`NativeBackendUnavailable` 改名並拿掉 `TooLarge`；`DRIVE_REMOTE` 給名字；`Nothing` 改名；`pollInterval` 至少 1 ms；`AssetWatchOptions` 改成 `{enabled, OS::FileWatchOptions watch}`（500 ms 只寫一處）；`AssetWatchCounts::reloads` 改名 `matched`（和 store 的 `reloads` 不同單位）並加 `rescansNotRun`（store 沒有執行器）；`StampOf` 不丟例外、`Execute` 只算一次路徑；搬走的 `FileWatch` 的 `Backend()` 寫明沒有意義；沒有內容根目錄時 `requested` 照實；inotify 目錄移出時拿掉它的 watch |
| L1 第二輪（run 46643792678）：macOS 的 CI 上 FSEvents 把 `Open` 之前寫的檔送來，重載多了（`revision` 3、catalog 外的改動有重載、shader 的 id 變了）；本機的 render 圖片案一次改動重載兩次 | 採用（觀測到的壓力）：重載 `Loaded` 項目的工作先比戳記，和上次讀檔時相同就不讀、不換值（算取消，另計 `reloadsUnchanged`）——比較在執行器上做，同一個改動送來兩次、或 `Open` 之前寫的檔，都不多換一次值（Bevy 一律重載，`server/mod.rs:1997-1999`；這是卡片判的偏離）。新判定「檔沒變的重載不換值」；測試裡內容等長的改寫把修改時間往後推（檔案系統的時鐘粗時，等長的改寫看起來沒變）。render 圖片與模型案的「剛好放掉一次」改成「放掉至少一次、最後只剩一份」（守的性質是舊值的 GPU 物件都放掉） |
| L1 第二輪：Windows 的「大量寫入觸發溢位」20 秒內沒有 rescan | 照停止條件：拿掉這案、不加只給測試的緩衝旋鈕；Windows 與 Linux 都沒有觸發溢位的判定（佇列的 rescan 旗標有直接的判定）。Windows 上其餘監看的案都過了 |
| 設計 N2：宣告裡還寫「`AssetStoreDiagnostics::Watch()`」 | 第 20.12 節第 1 點已說明；這兩處以第 20.12 節為準 |
| 純淨 M3：「檔變了沒」在 OS 層的輪詢與 store 的戳記各寫一份 | 不採：OS 層不能依賴 engine/io（os.md RC 3），asset 不連 OS 層；兩層各自的需要（整棵樹的監看 vs 已載入項目的比對） |
| 純淨 M5：`Modified()` 與 `AssetModified` 是同一件事兩份、一個進雜湊一個不進 | 不採：使用者的 Q-B3-3 C（兩種都做、作者選用），asset 頁第 8 節使用者看過 |
| 純淨 M6：（id、life、revision）散在三個鍵與六個賦值點 | 不在本批：抽成一個值型別、`AssetView` 一次給資料與身分，是 render 與 world_asset 之間的介面整理，交主會話排後續 |
| 純淨 L1：`AssetRequests` 帶 watcher 指標 | 不採：同 store 的指標，經 `AssetAccess` 只給套用的 System；另開 Resource 是多一個作者看得到的東西 |
| 純淨 L10、設計 N4：解循環掃全部 entry | 不採：只在重載成功時（開發用），範圍縮小是 RC（量到再做） |
| 純淨 L12：內容沒變也換值 | 部分採用（上面的戳記比較）；touch 改了修改時間就照樣重載（同 Bevy） |
| 純淨 L13、L15、L3、L9 其餘 | 不採：測試 helper 跨模組共用、大小寫不分的檔案系統、catalog 與 settings 的變更（RC-B3-5）、三種「沒有監看」各有用途（不編、平台沒有、執行期不開） |

**要使用者決定的（合併前核准時一起交）**：

- **Q-B3-5 改動的來源要不要可以注入**（**2026-12-02 使用者定 B**，見下面「Q-B3-5 的決定與實作」）（設計 S4、純淨 L8）：現在 world_asset 一律對內容根目錄開 OS 層的 `FileWatch`；Bevy 的 watcher 是每個 asset source 注入的（`AssetSourceBuilder::with_watcher`，`io/source.rs:125,247`），作者可以換成編輯器的 IPC、遠端內容伺服器或測試。症狀：W1 的 rescan 案要 include world_asset 的私有標頭、直接叫 `ApplyDrain`。
  - **A 照現在**：一個來源（OS 層的 `FileWatch`），記成 RC（要第二種來源時才開注入的口）。
  - **B 照 Bevy**：`AssetWatchOptions` 可以給一個作者的來源（回 `FileWatchDrain`），沒給就是 OS 層的 `FileWatch`；測試改用這個口，不再 include 私有標頭。多一個公開介面（一個回 drain 的函式或介面）。

**Q-B3-5 的決定與實作**（2026-12-02）：使用者定 **B**（主會話轉達，原話「Q-B3-5 選 B」）。

- **形狀**：`AssetWatchOptions` 多一個 `source`（`std::function<OS::FileWatchDrain()>`），公開介面只多這一個。`enabled` 開著且給了 `source` 時用它、不開 OS 層的 `FileWatch`（`Status().backend` 為空）；沒給就是 OS 層的 `FileWatch`（照舊）。在套用點呼叫，一次一個（兩個 World 的套用點可能在兩條執行緒上，同 `Apply` 的鎖）；回來的 drain 照 OS 的那份處理：路徑照 catalog 對到 entry、`rescan` 開 store 的戳記比較、`failure` 記在 `AssetWatchDiagnostics` 並關掉來源（之後不再呼叫）。和 `GYO_FILE_WATCH` 無關：關掉的建置沒有 OS 層的監看，作者的來源照樣能用。
- **和 Bevy 不同的地方與理由**（Bevy：`AssetSourceBuilder::watcher`／`with_watcher`，`crates/bevy_asset/src/io/source.rs:125,247`；事件在 `handle_internal_asset_events` 收，`server/mod.rs:1890,1991-2006`）：
  1. **拉，不是推**：Bevy 的 watcher 拿到 `Sender<AssetSourceEvent>` 自己推、引擎每幀把 channel 收空。這裡是套用點呼叫來源拿一份 drain——第 20.3 節第 3 點「改動只在套用點拉」的形狀；推的話 world_asset 要另做一個佇列，等於把 OS 層 `FileWatch` 的佇列再做一份。來源和 `FileWatch::Drain` 同形，緩衝由作者自己決定。
  2. **給函式本身，不是工廠**：Bevy 給的是「拿 channel、回 watcher 物件」的工廠，因為要把 channel 交出去；這裡沒有 channel 要交，`std::function` 本身就持有來源的狀態，world_asset 持有它到 Product 結束。
  3. **一個 Product 一個來源**：Bevy 每個 asset source 一個 watcher（另有 processed 的）；這裡 Product 只有一個內容根目錄、沒有多個 asset source 的機制。
  4. **沿用 `FileWatchDrain`，不另立事件型別**：Bevy 有 `AssetSourceEvent`（新增、修改、刪除、改名，asset 與 meta 分開，資料夾另有事件）；這裡沿用 OS 層的 drain（路徑＋`Changed`／`Removed`、`rescan`、`failure`）——world_asset 本來就只認這一種，另立型別就多一個公開介面。作者的來源不受 OS 那份「同一路徑只留一筆、照路徑排序」的約束：同一路徑出現兩次就重載兩次（第二次檔沒變、不換值）。
- **測試**（先補測試、確認修改前失敗再改：只加欄位不接線時 `world_asset.watch`／`view`／`summary` 26 案裡 7 案失敗——新三案、W2 兩案、W5 兩案）：W1 的 rescan 案改用來源，不再 include world_asset 的私有標頭（`AssetAccess.hpp`、`AssetWatcher.hpp`），測試的 CMake 拿掉 `engine/modules/world_asset/src` 的 include 路徑；`ApplyDrain` 拿掉（它只給測試用）。新兩案：「作者的來源取代 OS 的監看、改動在套用點重載」與「來源的失敗讓它停下、和失敗一起送來的改動照樣套用」。這幾案不在 `GYO_TEST_FILE_WATCH` 裡，關掉的建置也跑。
- **改判定的檢證**：W2、W5 原本經私有的 `AssetAccess::Store` 直接叫 `Reload`，改成從來源送改動（作者走得到的路）。
  - W2「同一個 Handle 讀到新值、`Modified()` 只列一次、之後清空」：原本在兩個套用點之間直接叫兩次 `Reload`（作者走不到的路），一次重拉看到 `revision == 3`。改成兩個套用點：第一個的 drain 把同一路徑列兩次（第二次檔沒變、不換值，第 20.13 節 L1 第二輪那列的戳記比較；store 的 `reloads == 2` 守「兩次都叫了」），`revision == 2`、`Modified()` 一次；第二個再換一次值，Handle 與 `AssetRef` 都讀到 `revision == 3`、`AssetModified` 累計兩筆；之後清空。緩的面：不再判「兩次換值落在同一次重拉裡」——作者走公開的路造不出這個狀態（重載只在套用點開始、同一個套用點的第二次不換值），`Modified()` 的去重本來就以前後兩份的 `revision` 比，不靠呼叫次數。緊的面：多判了一個「重載兩次只換一次值」與連續兩次換值。突變 `wa-ref-revision-zero`、`wa-modified-not-sent`、`wa-modified-not-cleared` 照新的判定重跑。
  - W5「完成順序不影響 `AssetModified` 的順序與摘要」：重載在來源送改動的那個套用點排進執行器，照指定的順序完成，下一個套用點發佈——比原本多一個套用點，兩個 Product 走一樣的幀，判定（id 排序、摘要相同或不同）不變。
- **D184 的補漏**：檢查突變的 find 時發現，B3 改過的行讓 10 個既有突變的 find 對不上（asset `mutations.json` 4 個、world_asset `mutations.json` 6 個；`origin/gyo2` 上全部對得上，是本批造成的）。照新程式更新 find，替換的意思不變（`as-store-cycle-skips-marked-edges` 的 find 在 B3 之後出現兩次，加上 `MarkCycles` 的開頭認定原本那一處）。重跑時 `as-store-complete-ignores-life`、`as-store-start-ignores-life` 存活：它們拿掉「生命序號相同」，可是嘗試序號是 entry 的計數、換生命也不歸零，舊生命的工作的嘗試序號不可能等於新生命的——B3 加了嘗試序號之後，生命序號的比較是多餘的（等價突變）。照「先問該不該存在」拿掉它（`Job` 不再帶 `life`，`AssetStore.cpp` 的兩處比較只比嘗試序號），兩個突變改成拿掉嘗試序號的比較（仍由原本那兩案抓：舊生命的結果寫進新生命、被移除的生命讀了檔）；`rl-stale-attempt-published` 的 find 跟著改。合約樣本的 `VIEW_CONSTRUCT` 原本只判「能以一個 `AssetSnapshot` 建構」，B3 把 `AssetView` 的建構子改成兩個參數之後就判不到了——補上兩個參數的形式（收緊；不然 `aw-sample-view-construct` 改了也抓不到）。
