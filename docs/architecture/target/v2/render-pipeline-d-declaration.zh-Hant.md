# 渲染管線 D 段「後處理」的小宣告（`v8-arch-gyo2-render-d`）

更新：2026-12-05（D1 實作後的對照，第 1.10 節；D2 審查後使用者定 Q-D2R-1 A、Q-D2R-2 B，HANDOFF `v8-arch-gyo2-render-d2-review-q`：第 2.3 節第 2 點與偏離表的 premultiplied、第 3.10 節 **D3 修訂 1**、第 5 節；同日使用者核准方向「B，下一個」，HANDOFF `v8-arch-gyo2-render-d3-rev1-direction`，比較後照 Bevy 型改寫第 3.10 節，同日使用者動工前核准「#420 D3 核准」，HANDOFF `v8-arch-gyo2-approve-433-rev2-420-d3`）；2026-12-03。Owner：D 段任務卡（GYO2 主會話開）。**狀態：第 4 節的四題已定（全部 A，2026-12-03）；D 段動工前核准 2026-12-03（HANDOFF `v8-arch-gyo2-approve-415-420`）。D2 實作完（2026-12-05）；D1 實作完（2026-12-05，第 1.10 節）；D3 照第 3.10 節修訂 1，在 D1 之後。** 實作先後由主會話排定為 **D2 → D1 → D3**（第 5 節）。
總宣告：[渲染管線宣告](render-pipeline-declaration.zh-Hant.md)（第 5 節的樹與第 5.1 節的批次表；A 段第 13～16 節、B 段第 17～20 節）。C、E、F 三段同時在另一張卡寫宣告，所以 D 段寫成分頁、不在總宣告裡占節號；總宣告第 5.1 節末只加一行指到這裡。

**核心一句**（照總宣告）：清單照原樣全做。Engine 只給「只有 Engine 做得到」的機制；bloom、霧、color grading、MSAA、FXAA、TAA 是 Engine 給的預設規則，作者可以換掉；哪台相機開哪個效果、參數多少，是遊戲的資料。

**用詞**照總宣告：**卡片判**＝這張卡照命名規範、別家原始碼與已定原則自己判，可推翻；〔Engine〕／〔作者〕＝前提；〔源〕／〔文〕／〔知〕＝查證等級。

## 0. 三批共通

### 0.1 讀的版本與依據

- gyo2 `d522b479`（A 段 #370 等、B1 #392、B2、B3 #403、B4 #396 都已合併）；工作樹 `gyo2-render-d-4b5070`。
- Bevy `6a911653f`（本機 `~/Code/GitHome/bevy`，0.20.0-dev，2026-11-10）；Godot `94fc09c`（本機）；SDL 3.4.0 的 `SDL_gpu.h`、`SDL_gpu.c`（主 checkout 的建置目錄 `build/target/_build/test/_deps/sdl3-src`）。
- 開卡：使用者 2026-12-02（主會話）「先把能排的機制層排上去，這些都是要做了。」；範圍：使用者 2026-11-25「全部要做」（HANDOFF `v8-arch-gyo2-render-pipeline-scope`）；「抗鋸齒三個都做」（總宣告第 2 節，使用者 2026-11-27「全部照推薦」）。
- 已定、這段要對進去的：RP-1～RP-4（總宣告第 9 節）；RP-3 的「讀的 target 必須這一幀寫過或明示沿用，兩者皆非就斷言」（`v8-arch-gyo2-render-a2-target-reuse`）；收據 `RenderFrameReceipt`（SDL-5 (a)）；U1＝Godot 式（不帶 Hdr 的 unlit 不 tonemap）；預設曲線 `SomewhatBoringDisplayTransform`（Q-B4-2 B）；view 的資料在光的 storage buffer slot 0 的 `GpuView`（Q-B4-4 A，HANDOFF `v8-arch-gyo2-render-b4-q4-mutations`：「只要相機位置的 shader（霧）也要宣告這個 buffer」）；Bevy 為主參考（`v8-arch-gyo2-hierarchy-bevy-and-primary-reference`）。
- 每批照批次表〈每批的設計審查〉：開工前寫判定、測試、突變（D184），合併前做設計審查（Opus／high）；純粹 Code Review（Fable／high）由主會話排。

### 0.2 現況（程式，D 段前）

- **相機的畫面只有 Hdr 一種**：`ExtractCameraSettings` 為帶 `Hdr` 的 `Camera3d` 建一張 `Rgba16Float`、**`Nearest`**、跟著目標大小的中間圖，並為那個目標建一張共用深度（`engine/modules/camera_render/src/CameraRenderModule.cpp:143-162`、`engine/modules/render/src/RenderTargets.cpp:114-148` 的 `SyncHdrTargets`，以相機實體為鍵）。合成（`engine/modules/render/src/Compose.cpp:42-87`）：中間圖每幀清整張 → `Prepass`～`PostProcess` 畫在它上面（`PhaseTarget`，`:89-91`）→ tonemapping pass 放到目標（第一台取代、之後的 alpha 混合）→ `Overlay` 照 bytes 畫在目標。
- **`PostProcess` 不能讀改中間圖**（RD-14）：寫中間圖又取樣它＝讀寫同一張，後端跳過；寫目標會被 tonemapping 蓋住。A4 把「兩張互換」寫成 D1 的前置工作（總宣告第 16.8 節第 4 點、RC-A4-2）。
- **pass 的種類**：`variant<Pass2D, Pass3D, PassFullscreen, PassDepth>`（`RenderCommands.hpp:333`）；`PassFullscreen{target, viewport, shader, inputs, parameters, blend}`（`:301-324`），`BlendMode` 只有 `Alpha`、`Opaque`（`:70-75`）。
- **render target**：`RenderTargetDesc{size, format, filter}`（`RenderTextures.hpp:128-136`），格式 `Rgba8Unorm`、`Depth`、`Rgba16Float`；沒有 sample 數、沒有 mip。後端建貼圖一律 `num_levels = 1`、`SAMPLECOUNT_1`（`plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:693-694,741-742`），pipeline 也一律 `SAMPLECOUNT_1`（`:505,570,670`）；sampler 只有 linear／nearest 兩個、clamp-to-edge、沒有 mip（`:286-295`）。
- **tonemapping**：一個 shader、參數一個 float4（lane 0＝曲線，`tonemapping.frag.hlsl:11-24`）；曲線 6 條、沒有 `Linear`（`TonemappingMethods.h:6-11`）。打光材質在 bytes 目標上照 `GpuView` 的曲線在 shader 裡 tonemap（`TONEMAP_IN_SHADER`，B4）。
- **view 的資料**：`ViewLighting`（`RenderCommands.hpp:267`）→ HLSL `GpuView`，slot 0 的 storage buffer（`engine/modules/render/shaders/Lighting.hlsli:26,49`）。
- **沒有**：bloom、霧、color grading、MSAA、FXAA、TAA、motion vector、前一幀的 transform（`git grep` 都沒有）。

### 0.3 SDL_GPU 3.4.0 查到的限制〔源〕

| 要的 | SDL_GPU | 影響 |
|---|---|---|
| 畫進某一層 mip、取樣某一層 | 有 `SDL_GPUColorTargetInfo::mip_level`（`SDL_gpu.h:2019`）；**沒有 texture view**（總宣告第 13.1 節） | 取樣時拿到整張貼圖，不能只綁一層；bloom 的 mip 鏈改用每層一張 target（第 1.3 節第 2 點） |
| MSAA | `SDL_GPU_SAMPLECOUNT_1/2/4/8`（`:943-946`）、`SDL_GPUTextureSupportsSampleCount`（`:4494`）；**多重取樣的貼圖不能有 `SAMPLER` 用途**（`SDL_gpu.c:1265-1271` 斷言）、不能有 mip（`:1356`）；resolve 是 render pass 的 store op `RESOLVE`（`SDL_gpu.h:657,2002-2009`），resolve 目標要 sample 數 1 | MSAA 的 target 只能畫、不能取樣，要 resolve 到另一張才讀得到；深度沒有 resolve |
| 混合常數 | `SDL_SetGPUBlendConstants`（`:3298`）、`BLENDFACTOR_CONSTANT_COLOR`（`:1247`） | 有，但本段不用（第 1.3 節第 2 點） |
| 格式 | `R11G11B10_UFLOAT`、`R16G16_FLOAT` 能取樣（`:695-702`）；能不能當 color target 用 `MakeTexture` 一處查（A1） | bloom 先用既有的 `Rgba16Float`；motion vector 加 `Rg16Float`（D3） |

### 0.4 和 A4 文件寫的不同處（卡片判，供知悉）

- **RC-A4-2（兩張互換）不是 D1 的前置**：Bevy 的 bloom 最後一步是「取樣 bloom 的第 0 層、以混合寫回主圖」（`crates/bevy_post_process/src/bloom/mod.rs:137,242-270`；混合在 `upsampling_pipeline.rs:75-102`），不讀改主圖，所以不需要互換。真正要「讀了主圖再寫一張新的」的是 TAA（D3，Bevy 經 `post_process_write`，`bevy_render/src/view/mod.rs:1043`）。A4 的那一句是設計審查 S4 的卡片判、不是使用者的決定；這裡把它移到 D3（第 3.3 節第 6 點），D1 不做。
- **中間圖的過濾從 `Nearest` 改成 `Linear`**（D2 一般化「相機的畫面」時一起改；理由在 D1 的 bloom，D2 先落地，第 5 節）：bloom 的第一次縮小用 bilinear 的 13 點取樣讀中間圖（`bloom.wesl:48-82`），`Nearest` 會讀錯。tonemapping 在自己的像素中心取樣（A4 第 16.3 節第 9 點），`Linear` 在像素中心的值和 `Nearest` 一樣，所以 tonemapping 的像素不變（`sdl_gpu.hdr` 原樣通過，D2 的判定裡守）。

### 0.5 和其他段的協調（詳表在第 5 節）

- 本段改的**基盤介面**（`split-large-task-integrator-first`：不和別批並寫；主會話已排 D2 先於 D1，第 5 節）：D2 的 `RenderPass` 加一種（`PassResolve`）、`RenderTargetDesc` 加 sample 數、相機的畫面一般化（`HdrTargets`、`ExtractedCamera`、`PhaseTarget`、合成）；D3 的 prepass 多一個輸出（和 C4 的 MRT 同一處）。
- **和 C 段同一處**：`GpuView`（slot 0）——D1 加霧與 grading，C1／C2 加陰影、C3 加 IBL、C4 加 AO 的讀法，多半也要碰 `Lighting.hlsli` 與 `standard*.frag`。D3 的 motion vector 接在 C4 的 prepass 上。
- **和 E 段同一處**：`BlendMode`——`Premultiplied` 由 D2 加（Q-D2R-1 A，2026-12-05；原本排在 D1，第 1.3 節第 2 點照用），E1 加 `Add`（批次表）。Bevy 的 `AlphaMode::Add` 就是 premultiplied 的混合、shader 輸出 alpha 0（`crates/bevy_pbr/src/material.rs:696`），建議兩邊共用一個值，名字由先合併的那張定。
- **和 F 段同一處**：F1 的 mip 與貼圖格式（`RenderTextures.hpp` 的格式、後端的 sampler）。TAA 在有 mip 之後要 mip bias（Bevy 的 `MipBias`，D3 的 RC）。
- 共享筆記：`gyo2-render-d-coordination.zh-Hant.md`（本卡留）。

## 1. D1 小宣告：bloom、霧、color grading（`v8-arch-gyo2-render-d1`）

Opus／high（上段：公開介面＝相機的元件 `Bloom`、`DistanceFog`、`ColorGrading`、`StandardMaterial::fogEnabled`；ABI＝`GpuView` 與 tonemapping pass 的參數）。前置：A4（已合併）、**D2**（卡內先落地，主會話排）；霧接在 B4 的 `StandardMaterial` 與 `GpuView` 上（已合併）。本節的「中間圖」＝D2 之後帶 `Hdr` 的相機的「場景的畫面」（第 2.3 節第 2 點；有 MSAA 時是 resolve 後的那張）。

### 1.1 查到的事

**〔源〕Bevy**：

- **bloom**（`crates/bevy_post_process/src/bloom/`）：
  - `Bloom` 帶 `#[require(Hdr)]`（`settings.rs:32-33`），抽取只看帶 `Hdr` 的相機（`:229`）。欄位與預設（`NATURAL`＝`Default`，`:132-144,185-189`）：`intensity` 0.15、`low_frequency_boost` 0.7、`low_frequency_boost_curvature` 0.95、`high_pass_frequency` 1.0、`prefilter{threshold 0, threshold_softness 0}`、`composite_mode` `EnergyConserving`、`max_mip_dimension` 512（`:127`）、`scale` (1, 1)。門檻的預先計算（knee）在抽取時做（`:236-247`）。
  - mip 鏈：`mip_count = max_mip_dimension.ilog2().max(2) - 1`（512 → 8）；第 0 層的大小＝viewport × (512 ÷ viewport 高)、四捨五入、至少 1（`mod.rs:326-337`）；格式 `Rg11b10Ufloat`（`:41`）。WebGL2 沒有「只綁一層」時改成**每層一張貼圖**（`:355-374`）。
  - 順序：第一次縮小讀主圖（13 點＋Karis 平均、可選門檻，`bloom.wesl:23-46,48-82`）→ 每層縮小 → 由小到大放大（3×3 tent，`:142-160`），每一步以混合常數疊到上一層（`mod.rs:208-239`）→ 最後一步疊回**主圖**（`:242-270`）。混合：`EnergyConserving`＝`src·c + dst·(1−c)`、`Additive`＝`src·c + dst`，alpha 不動（`upsampling_pipeline.rs:75-121`）；`c` 由 `compute_blend_factor`（`mod.rs:486-501`）照層數算。
  - 位置：`bloom.before(tonemapping).in_set(Core3dSystems::PostProcess)`（`mod.rs:79`）。
- **霧**：`DistanceFog{color（白）, directional_light_color（NONE）, directional_light_exponent（8）, falloff（`Linear{0, 100}`）}`（`crates/bevy_pbr/src/fog.rs:56-75,469-479`）；`FogFalloff` 四種：`Linear`、`Exponential`、`ExponentialSquared`、`Atmospheric{extinction, inscattering}`（`:103-284`）。在**材質 shader** 裡算（`pbr_functions.wesl:866-905` 的 `apply_fog`、式子在 `fog.wesl:12-77`），距離用 `length`（不是 view z），方向光的散射每盞光一項（`:888-905`），並照方向光的陰影衰減散射（C1 之後才有）；在 tonemapping 之前、線性空間（`pbr_functions.wesl:979-997`）；材質旗標 `fog_enabled` 預設 true（`pbr_material.rs:690,946`），unlit 也套（`pbr.wesl:89`）。
- **color grading**：`ColorGrading{global{exposure 0, temperature 0, tint 0, hue 0, post_saturation 1, midtones_range 0.2..0.7}, shadows／midtones／highlights{saturation 1, contrast 1, gamma 1, gain 1, lift 0}}`（`bevy_render/src/view/mod.rs:498-669`）；在 `tone_mapping` 裡、曲線之前：色相 → 白平衡（CPU 算好的 3×3）→ 分段 grading（含 exposure）→ 曲線 → `post_saturation`（`bevy_core_pipeline/src/tonemapping.wesl:313-428`）。`Tonemapping::None` 整個不跑（grading 也不跑）；`Linear` 跑 grading、不加曲線（`:403-404`）。`DebandDither` 預設 `Disabled`（`view/mod.rs:359-363`）。

**〔源〕Godot**：glow 在 tonemap shader 裡合成（`servers/rendering/renderer_rd/shaders/effects/tonemap.glsl`）〔知：這次沒有讀 glow 的那一段〕；`use_debanding` 預設 false（`servers/rendering/rendering_server.cpp:3775`）。

### 1.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| bloom 的 mip 鏈 target、各 pass 的先後、疊回中間圖的混合 | **〔Engine〕** | target 與合成由 Engine 排；作者伸不進後端 |
| 霧與 grading 的參數怎麼進 shader（`GpuView`、tonemapping pass） | **〔Engine〕** | ABI 是 Engine 的（RD-4） |
| bloom、霧、grading 的式子 | **〔Engine〕**給預設、**〔作者〕**可換 | RP-1：作者用全畫面 pass／遊戲 shader（include `Fog.hlsli`）換 |
| 哪台相機開、參數多少、PvP 的「exposure／gamma」 | **〔作者〕** | 遊戲的資料（PvP 卡照模式配置接）；PvP 盤點的 exposure／gamma 在 Bevy 是 `ColorGrading`（總宣告第 16.3 節第 4 點） |

### 1.3 設計（卡片判；Q-D1-1 A，已定）

**例子**：PvP 的走廊，世界相機帶 `Hdr`、`Bloom{}`、`DistanceFog{color: 灰, falloff: Exponential{0.05}}`、`ColorGrading{global: {exposure: 0.5}}`。牆是 `StandardMaterial`，槍口的閃光是 emissive 很高的面。每幀：`Queue3d` 把霧與 grading 的值放進 `Pass3D::lighting`（`GpuView`）→ 牆的 shader 打光後混霧（遠的牆變灰）→ `PostProcess` 裡 bloom 的 16 個全畫面 pass（8 層縮小、8 層放大）把閃光的亮處擴散、疊回中間圖 → tonemapping pass 先 grading 再套曲線、編碼到目標。

1. **元件**（render 的 `Drawables.hpp`，`world_render` 登記；雜湊不寫，同 `Hdr`）——**照 Bevy 的名字、欄位與預設**：
   - `Bloom{intensity, lowFrequencyBoost, lowFrequencyBoostCurvature, highPassFrequency, prefilter{threshold, thresholdSoftness}, compositeMode{EnergyConserving, Additive}, maxMipDimension, scale}`，預設＝Bevy 的 `NATURAL`。**只對帶 `Hdr` 的 `Camera3d` 有作用**（Bevy 的 `require(Hdr)`＋`With<Hdr>`；GYO 沒有 required component，沒有 `Hdr` 的相機上的 `Bloom` 不抽，同 2D 相機上的 `Hdr`）。Bevy 的其他 preset（`OLD_SCHOOL` 等）不給：只是一組值，作者自己寫（「空殼刪掉」）。
   - `DistanceFog{color, directionalLightColor, directionalLightExponent, falloff}`，`falloff` 是 `variant<Linear{start, end}, Exponential{density}, ExponentialSquared{density}, Atmospheric{extinction, inscattering}>`，預設同 Bevy。`color`、`directionalLightColor` 是 `Color8`（sRGB bytes，alpha＝強度；同光的顏色，B4），抽取時解碼成線性。Bevy 的 `FogFalloff::from_visibility*` 系列輔助函式不給（作者面對的值就是 density；要時加，RC-D1-4）。
   - `ColorGrading{global{exposure, temperature, tint, hue, postSaturation, midtonesRange}, shadows, midtones, highlights}`，每段 `{saturation, contrast, gamma, gain, lift}`，預設同 Bevy（全部恆等）。
   - `StandardMaterial::fogEnabled`（預設 true，同 Bevy），寫進參數的 flags。
2. **bloom**（render 的純函式產生 pass 資料；`camera_render` 的 System 放進 `PostProcess`）：
   - **target**：每台帶 `Bloom` 的 Hdr 相機一組 `BloomTargets`（渲染 World 的 Resource，以相機實體為鍵；同 `HdrTargets` 的生命週期：這一幀畫就留、不畫就放掉）。**每層一張 render target**（Bevy 的 WebGL2 路，`mod.rs:355-374`；SDL_GPU 沒有 view，第 0.3 節），固定大小照 Bevy 的式子由相機的 viewport 算；viewport 或 `maxMipDimension` 變了就放掉重建（render target 的描述不可變，A1）。格式 `Rgba16Float`、`Linear`（Bevy 的 `Rg11b10Ufloat` 不加：SDL 有，但要多一個格式與支援查詢；記憶體成問題時 RC-D1-1）。每層每幀先被縮小的 pass 整張寫過，RP-3 成立、不沿用。
   - **pass**：`BloomPasses(camera, bloom, targets)` 回 `PassFullscreen` 的列表——縮小 `mipCount` 個（第一個讀中間圖的 viewport 那一塊、帶門檻與 Karis 平均）、放大 `mipCount − 1` 個疊到上一層、最後一個疊回中間圖的 viewport。兩個內建 shader：`bloom_downsample.frag`、`bloom_upsample.frag`（「第一次」「門檻」「scale」以參數分支，同 A4 的 tonemapping；Bevy 是 shader def）。放在相機的 `PostProcess`，排在作者的 `PostProcess` System 之前（Bevy 的 bloom 也在 `PostProcess`、tonemapping 之前）。
   - **疊回的混合**：`BlendMode` 加 **`Premultiplied`**（`colour = src + dst·(1 − src.a)`；Bevy 的 `BLEND_PREMULTIPLIED_ALPHA`，`bevy_pbr/src/render/mesh.rs:3149`）。shader 輸出 `(c·bloom, c)` 是 `EnergyConserving`、`(c·bloom, 0)` 是 `Additive`——一個混合模式就涵蓋兩種（同 Bevy 用 premultiplied 做 `AlphaMode::Add`，`material.rs:696`）。`c` 由 CPU 照 `compute_blend_factor` 算好放參數。**偏離 Bevy**：Bevy 用混合常數並保留 alpha；GYO 的 premultiplied 讓中間圖的 alpha 變成 `c + a·(1−c)`。中間圖不透明（有清除色）時 alpha 照舊是 1；沒有清除色、疊在前一台相機上的 Hdr 相機，透明處的 alpha 會被 bloom 抬高（光暈蓋到前一台相機的畫面上）。不用混合常數的理由：混合常數是 pass 的狀態、要再多一個欄位與 pipeline 的鍵，`Premultiplied` 是 E1 也要的通用模式。膠水：無（shader 多乘一次）。
   - 中間圖的過濾是 `Linear`（D2 已改，第 0.4 節）；有 MSAA 時 bloom 讀的是 `PassResolve` 之後的場景的畫面，bloom 的 pass 一律在 resolve 之後（D2 的合成順序）。
3. **霧**（`GpuView` 與材質 shader；Bevy 的形狀）：
   - `camera_render` 的 `ExtractCameraSettings` 抽 `DistanceFog` 進 `ExtractedCamera`；`ViewLightingOf(camera)`（B4，`Queue3d` 填相機的那一半）把它放進 `ViewLighting::fog`（模式、線性顏色、方向光的散射色與指數、falloff 的參數）。HLSL 在 `GpuView` 的**後面**加欄位（既有欄位的 offset 不變），新 `Fog.hlsli` 提供 `ApplyFog(view, colour, worldPosition)`（式子照 Bevy 的 `fog.wesl`，距離用 `length`）。
   - **哪些 shader 套**：`standard.frag`、`standard_linear.frag`、`standard_unlit*.frag`（`fogEnabled` 時），在打光之後、tonemap 之前、線性空間（同 Bevy）；B1 的 `UnlitMaterial` 與沒有材質的 `Mesh3d` 不套（Q-D1-1 A）。方向光的散射照 Bevy 對每盞方向光加一項；**陰影衰減散射等 C1**（RC-D1-2）。作者的遊戲 shader include `Fog.hlsli` 就拿到同一份（RP-1）。
   - 霧不改背景（清除色）：同 Bevy，作者把清除色設成霧色。
4. **color grading 與 `Linear`**：
   - `TonemappingMethods.h` 加 `GYO_TONEMAP_LINEAR`（A4 第 16.3 節第 2 點：「D1 加 `ColorGrading` 時一起加」），`Tonemapping::Method::Linear`。
   - grading 照 Bevy 的順序寫在 `Tonemapping.hlsli` 的同一個函式裡（色相、白平衡、分段、曲線、`postSaturation`）；**`None` 不 grading**（同 Bevy），`Linear` grading 不加曲線。白平衡的 3×3 與分段的預先計算由 CPU 做（Bevy 的 `ColorGradingUniform`，`view/mod.rs:574-590`）。
   - 參數兩處：tonemapping pass 的 `parameters`（從 1 個 float4 變成曲線＋grading）；`GpuView` 的 grading 欄位（給 `TONEMAP_IN_SHADER` 的 `standard.frag`）。兩處由同一個 CPU 函式打包（只有一份規則）。不帶 Hdr 的 unlit 照 U1 不 tonemap，所以也不 grading。
   - `DebandDither` 不做：清單沒點名、Bevy 與 Godot 預設都關（RC-D1-3）。
5. **檔案與 Module**：pass 的產生是 render 的純函式（`Bloom.hpp`；同 `TonemappingPass` 在 `Compose.hpp`），System 在 `camera_render`（它已經管 Hdr 相機的 target）。Bevy 把 bloom 放在 `bevy_post_process`、tonemapping 在 `bevy_core_pipeline`；GYO 不另開 Module（RC-D1-5）。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| 一張帶 mip 的 bloom 貼圖、綁單層 view | 每層一張 render target | SDL_GPU 沒有 view；同 Bevy 自己的 WebGL2 路 | 每層一個 id（`BloomTargets`） |
| `Rg11b10Ufloat` | `Rgba16Float` | 不加格式；記憶體約多一倍（512 高的鏈約 5 MB）〔估〕 | 無；RC-D1-1 |
| 混合常數、alpha 不動 | `BlendMode::Premultiplied`、shader 乘 `c` | 不加 pass 狀態；和 E1 共用 | 無（透明的中間圖上 alpha 會被抬高，第 2 點） |
| `require(Hdr)` 自動補上 `Hdr` | 沒有 `Hdr` 就不抽 | GYO 沒有 required component | 無 |
| 霧在每個用 PBR 函式的材質 | `StandardMaterial` 系列＋作者 include；B1 的 unlit 不套 | Q-D1-1 A：B1 的 unlit 是「畫面不變」的路 | 無 |
| `None` 時不跑 tonemapping node | GYO 的 tonemapping pass 一定跑（要編碼），`None` 只 clamp、不 grading | 輸出是 UNORM、編碼在 shader（RP-4） | 無 |

### 1.4 判定（合併前）

- **D1-1**（cpu，`render.data`）：三個元件的預設＝Bevy 的值；`fogEnabled` 預設 true、進 flags；bloom 的 mip 數（512 → 8；`maxMipDimension` 4 → 至少 1 層〔Bevy 的 `.max(2) - 1`〕）、每層大小（照 viewport 比例、四捨五入、至少 1）；`compute_blend_factor` 對照 Bevy 的式子（倍精度另算，容許 1e-6）；門檻的預先計算；四種 falloff 與散射的 CPU 參考（`FogReference.hpp`）；grading 的 CPU 參考（`ColorGradingReference.hpp`，倍精度、照 `tonemapping.wesl`）；白平衡的 3×3；`None` 不 grading、`Linear` grading。
- **D1-2**（cpu，`render.pipeline3d`／`render.extract`）：只有帶 `Hdr` 的 3D 相機有 bloom 的 pass；pass 的數目、順序、目標、輸入（第一個讀中間圖、之後讀上一層）、viewport、混合（`Premultiplied`）；bloom 的 pass 在 `PostProcess` 的作者 pass 之前、tonemapping 之前；`FirstUnwrittenRead` 為空；`BloomTargets` 同一台相機下一幀同一組、viewport 變了重建、相機不畫了放掉；`DistanceFog`、`ColorGrading` 抽進 `ExtractedCamera` 與 `Pass3D::lighting`（沒有元件＝沒有霧、恆等的 grading）；帶 `Msaa` 的 Hdr 相機上，bloom 的第一個 pass 讀的是 resolve 後的場景的畫面、排在 `PassResolve` 之後。
- **D1-3**（shader，`sdl_gpu.shaders`）：`bloom_downsample.frag`、`bloom_upsample.frag` 嵌進去、資源數和 `ShaderAbi.hpp` 一致；`standard*.frag` 的 storage buffer 數：打光的兩支不變（2），**unlit 的兩支從 0 變 1**（霧讀 `GpuView`；Q-D1-1 A＋Q-B4-4 A 的「只要相機位置的 shader（霧）也要宣告這個 buffer」，實作時才對出這個後果，第 1.10 節第 4 點）。
- **D1-4**（gpu，`sdl_gpu.bloom`，Lavapipe，第 5.1 節的驗收）：16×16 的中間圖中間一個亮度 8 的像素、其他 0 → bloom 後鄰近的像素 > 0、離越遠越暗、中心比原值暗（`EnergyConserving`）；`Additive` 時中心不變暗；和 CPU 參考（同樣的縮放與 tent 在 CPU 跑一次）差 ≤ 2 byte（tonemapping `None`）。
- **D1-5**（gpu，`sdl_gpu.fog`）：同一個受光面放在相機前 1 m 與 50 m，四種 falloff 各一案，像素和 `FogReference` 差 ≤ 2；`fogEnabled = false` 的材質不變；沒有 `DistanceFog` 的相機像素和 B4 一樣。
- **D1-6**（gpu，`sdl_gpu.hdr` 延伸）：grading（exposure、白平衡、分段 gamma、`postSaturation`）在 tonemapping pass 與 `TONEMAP_IN_SHADER` 兩處的像素都和 CPU 參考差 ≤ 2；`Linear` 只 grading。
- **D1-7**：既有測試照過——`sdl_gpu.hdr`、`sdl_gpu.msaa`、`sdl_gpu.fxaa`（D2）、`sdl_gpu.lighting`、`sdl_gpu.pass3d`、`sdl_gpu.material`、`render.*`、`camera.module`；第 1.5 節的突變全部 killed。
- **既有判定的改動**：無預定（中間圖 `Nearest` → `Linear` 的判定改動移到 D2，第 2.4 節）。實作時出現一處：`sdl_gpu.shaders` 的 `[gl-abi-resources]`（unlit 的 storage buffer 0 → 1），改判定的檢證五點在 dev_log（第 1.10 節第 4 點）。

### 1.5 測試與突變

- 測試：新 `tests/common/render/BloomTests.cpp`、`FogTests.cpp`、`ColorGradingTests.cpp`（`render.data`）；`PipelineWorldTests.cpp`（`render.extract`）約三案；`SDLGPUTests.cpp`（`sdl_gpu.shaders`）一案；新 `plugins/sdl_gpu/tests/PostProcessTests.cpp`：`sdl_gpu bloom:`、`sdl_gpu fog:` 各約 3～5 案（ctest `sdl_gpu.bloom`、`sdl_gpu.fog`，標籤 `gpu`）；`HdrTests.cpp` 加 grading。
- 突變：新 `tests/common/render/postprocess_mutations.json`。改的條文：新 RD〔bloom〕、新 RD〔霧〕、RD-14 補（grading、`Linear`、`None` 不 grading）、RD-4 補（`GpuView` 的霧與 grading、bloom 與 tonemapping 的參數）、RD-18 補（`fogEnabled`），共 5 條，**門檻 30**（候選數照舊，門檻不動）。候選（每個寫出別的抓不到的錯）：mip 數少一層；第 0 層不照 viewport 比例；`c` 的 lf boost 項拿掉；`EnergyConserving` 也輸出 alpha 0；第一次縮小不做 Karis；門檻不看 softness；最後一步疊到 bloom 的第 0 層而不是中間圖；沒有 `Hdr` 也抽 bloom；bloom 排在 tonemapping 之後；`BloomTargets` 每幀重建；距離用 view z；`Exponential` 少平方（和 `ExponentialSquared` 混）；`Atmospheric` 的 extinction／inscattering 對調；霧色不解碼；`fogEnabled` 不看；霧在 tonemap 之後混；方向光的散射不乘 exposure；`None` 也 grading；`Linear` 也套曲線；`postSaturation` 在曲線之前；白平衡的矩陣轉置；分段的 midtones 範圍不看；MSAA 時 bloom 排在 resolve 之前。超過 30 個時先停下報數量與理由。
- 既有突變（D184）：find 落在本批改過的程式裡的（`ComposePasses`、`TonemappingPass`、`ViewLightingOf`、`ExtractCameraSettings`、`SyncHdrTargets`、`StandardMaterialOf`、後端的全畫面 pipeline 與 blend）全部重跑。

### 1.6 DI（定稿於實作後；編號合併時由主會話排，C、E、F 段同時在加）

- **新 RD〔bloom〕**：`Bloom` 只對帶 `Hdr` 的 `Camera3d` 有作用；每台一組以相機實體為鍵的 mip 鏈 target（每層一張、大小照 Bevy 由 viewport 算），pass 照 Bevy 的順序與式子、放在 `PostProcess` 的作者 pass 之前，最後以 `Premultiplied` 疊回中間圖。
- **新 RD〔霧〕**：`DistanceFog` 在相機上；值經 `GpuView` 給材質 shader；`StandardMaterial` 系列在打光之後、tonemap 之前於線性空間混霧（`fogEnabled`）；B1 的 unlit 不套。
- **RD-14 補**：tonemapping pass 先 grading 再曲線；`None` 不 grading、`Linear` 只 grading。**RD-4 補**：`GpuView` 後面加霧與 grading；bloom、tonemapping 的參數。**RD-18 補**：`fogEnabled`。

### 1.7 RC

- **RC-D1-1**：bloom 的記憶體成問題 → `RenderTargetFormat::Rg11b10Ufloat`（Bevy 的格式；SDL 有 `R11G11B10_UFLOAT`）。
- **RC-D1-2**：C1 的方向光陰影合併後 → 霧的散射乘陰影（Bevy `apply_fog` 裡的陰影取樣，`pbr_functions.wesl:866` 起的同一個函式）。**已做**（第 6 節，2026-12-10）。
- **RC-D1-3**：8-bit 輸出的漸層出現色帶 → `DebandDither`（Bevy 的 `screen_space_dither`，`tonemapping.wesl:305`）。
- **RC-D1-4**：作者要用「能見距離」設霧 → Bevy 的 `FogFalloff::from_visibility*`。
- **RC-D1-5**：產品要 `camera_render` 而不要後處理、或後處理的 System 多到 `camera_render` 太大 → 分出後處理的 Module（Bevy 的 `bevy_post_process`）。
- **RC-D1-6**：F1 給 render target mip 之後 → bloom 改成一張帶 mip 的貼圖（要 SDL 能只綁一層，或 shader 用 `SampleLevel`；先查）。

### 1.8 停止條件

- 實作要改 Kernel、`camera`、net、object_fps_pvp 的程式 → 停下回報。
- `sdl_gpu.hdr`、`sdl_gpu.lighting`、`sdl_gpu.pass3d`、`sdl_gpu.material` 的期待值必須改才能過 → 停下，不改期待值。
- 第 1.4 節列的以外，有既有判定要放寬或刪 → 停下，照改判定的檢證寫五點交使用者。
- Lavapipe 上 ±2 達不到、或 Metal 與 Lavapipe 差超過 ±2 → 停下報實測，不放寬。
- C 段先改了 `GpuView`／`Lighting.hlsli`，合併時欄位的排法對不上、要改 C 段已合併的 ABI → 停下交主會話。
- 突變超過 30 個 → 停下報數量與理由。
- 重 GPU 量測（Radeon、Object_PvP 整體幀時間）→ 先向主會話說明，等使用者同意。
- 時間超過估計的 1.5 倍，或單一問題超過 2 小時 → 停下回報。

估時：18～26 h（未量；比第 5.1 節的 14～20 h 多霧與 grading 各兩處的 ABI）。

### 1.9 不做

`DebandDither`（RC-D1-3）；auto exposure、DOF、motion blur、lens flare（清單沒點名，總宣告第 8 節）；霧對背景的作用、volumetric fog；2D 相機的後處理（總宣告第 8 節）；bloom 的 preset 常數；B1 的 unlit 的霧（Q-D1-1）。

### 1.10 實作後的對照（2026-12-05）

1. **bloom 的 pass 放的位置**：第 1.3 節第 2 點寫「`camera_render` 的 System 放進 `PostProcess`，排在作者的 `PostProcess` System 之前」。實作改成 `ComposePasses` 在相機的 `PostProcess` 一開頭插入 `BloomPasses`（`Compose.cpp`，同 tonemapping 由合成放）。理由：phase 內的先後是 System 的 before／after，作者的 System 要排在 bloom 之後就得知道 bloom 的 System 名；由合成放，「resolve 之後、作者的 `PostProcess` 之前、tonemapping 之前」不靠任何 System 的排序就成立。`camera_render` 的 System 只管 target（`ExtractCameraSettings` 裡 `SyncBloomTargets`）。觀察得到的性質（D1-2）不變。
2. **偏離表補四列**（第 1.3 節的表之外，實作時對出）：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| `BloomUniforms::aspect` | 不帶 | Bevy 的 shader 沒有讀它（`bloom.wesl` 全檔） | 無 |
| `UNIFORM_SCALE` 的常數 offset 一路＋一般一路 | 只有一般一路 | scale 為 1 時兩路的取樣點相同（`bloom.wesl:66-105`） | 無 |
| `TONEMAP_IN_SHADER` 的 mesh pipeline 沒有 grading 的 shader def（色相、白平衡、分段不跑） | `standard.frag` 在 shader 裡跑完整的 grading | 同一個 `ToneMapping` 函式、同一份 `GpuView::grading`；兩處結果一致（D1-6） | 無 |
| `rgb_to_hsv` 的灰色（chroma 0）除以 0 | 灰色的色相取 0 | WGSL 與 HLSL 對 0/0 的結果不保證一致 | 無 |

   Bevy 分段 grading 的下緣 margin 混的是 midtones 與 highlights（`tonemapping.wesl:313-371`）照原樣保留（CPU 參考同樣，`[cg-ref-margin-bevy]`）。
3. **D1-4 的「中心比原值暗」**：tonemapping `None` 把亮度 8 夾到 1，bytes 看不出變暗；改用亮度 0.5 的像素比 `EnergyConserving` 與 `Additive`（`[gb-energy-darker]`、`[gb-additive-not-darker]`），亮度 8 的案比擴散與 CPU 參考（`[gb-reference]`、`[gb-spread]`）。另加 Bevy 預設鏈（512，八層）與門檻的參考比對、viewport 的讀寫範圍（`[gb-default-reference]`、`[gb-threshold-reference]`、`[gb-viewport-*]`）。
4. **既有判定的改動**：`[gl-abi-resources]` 的 unlit 從 storage buffer 0 變 1（第 1.4 節 D1-3）。守的性質（每支內建 shader 宣告的資源數和 ABI 一致）不變；放寬面無（期待值跟著 ABI 改，仍逐一比對）；收緊面無。五點在 dev_log。
5. **為了讓突變看得到而加的案**：`sdl_gpu fog: on a target of bytes…`（`[gf-before-curve]`：既有的霧案都用 `None` 曲線，霧在曲線前後混看不出差別）；`sdl_gpu hdr` 的 grading 案加 `[gg-sections-range]`（既有的分段案都用預設的 midtones 範圍）。
6. **突變**：`postprocess_mutations.json` 27 個（門檻 30）；候選照第 1.5 節，「bloom 的先後」拆成三個（tonemapping 之後、resolve 之前、作者的 `PostProcess` 之後），另加 bloom shader 三個（Karis、第一次縮小的讀取範圍、放大乘 `c`）與 shader 裡的 grading 一個（D1-6 的第二處）。
7. **RC-D1-2**：C1 的方向光陰影已合併，條件已到；本批不做（範圍照第 1.3 節第 3 點），回報主會話排。

## 2. D2 小宣告：MSAA 與 FXAA（`v8-arch-gyo2-render-d2`）

Opus／high（上段：公開介面＝相機的元件 `Msaa`、`Fxaa`；**基盤介面**＝`RenderTargetDesc` 的 sample 數、`RenderPass` 加 `PassResolve`、相機的畫面一般化）。前置：A4（已合併）、C1 的基盤改動（主會話排的第 1 波）。Q-D2-1 A、Q-D2-2 A（已定）。**D 卡內最先落地**（D1 的 bloom 讀相機的畫面，D1 先做會被 D2 再改一次；主會話排）。

### 2.1 查到的事

**〔源〕Bevy**：

- `Msaa{Off=1, Sample2, Sample4（預設）, Sample8}` 是相機上的元件（`bevy_render/src/view/mod.rs:241-262`）。主圖照（目標、格式、msaa）共用（`main_texture_key`，`:1385`），**不帶 Hdr 也有主圖**（`Rgba8UnormSrgb`），多重取樣時每個寫主圖的 pass 在 store 時 resolve 到單一取樣的主圖（`get_color_attachment`）；最後由 upscaling 把主圖放到輸出（後面的相機 alpha 混合，`bevy_core_pipeline/src/upscaling/mod.rs:64-80`）。深度照（目標、msaa）共用（`core_3d/mod.rs:694-711`）。後面的 MSAA 相機要看到前一台的畫面時，`msaa_writeback` 把輸出複製進多重取樣的主圖（`bevy_post_process/src/msaa_writeback.rs:37-80`）。
- 不能和 MSAA 一起用的：SSAO（`bevy_pbr/src/ssao/mod.rs:509-510`，不跑）、TAA（`bevy_anti_alias/src/taa/mod.rs:102,153-154`，警告、不跑）；deferred 把 msaa 改成 Off（`core_3d/mod.rs:755-761`）。
- `Fxaa{enabled, edge_threshold（High）, edge_threshold_min（High）}`（`bevy_anti_alias/src/fxaa/mod.rs:58-82`），`Sensitivity` 五級（`:31-46`），門檻值（`fxaa.wesl:15-44`）；位置 `fxaa.after(tonemapping).in_set(PostProcess)`（`mod.rs:105`），讀寫經 `post_process_write`。shader 出自 NVIDIA FXAA 3.11（Timothy Lottes）的整理版（`fxaa.wesl:1-7`）〔授權：檔頭只寫出處，移植前要查原出處的授權，實作時查〕。

**〔源〕Godot**：`rendering/anti_aliasing/quality/msaa_3d` 預設 0（Disabled，`servers/rendering/rendering_server.cpp:3767`）；`RenderingDevice::texture_resolve_multisample(from, to)` 是明確的 resolve 呼叫（`servers/rendering/rendering_device.h:489`）。

### 2.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| 多重取樣的 target、pipeline 的 sample 數、resolve | **〔Engine〕** | 後端的事；作者伸不進 |
| 相機什麼時候要有自己的畫面、畫面怎麼放到目標 | **〔Engine〕** | 合成由 Engine 排（A4） |
| MSAA 和取樣深度的效果（SSAO、TAA）同時開時怎麼辦 | **〔Engine〕**機制、**〔作者〕**選 | 照 Bevy：效果不跑、計數，作者自己選一個 |
| 開幾倍、開不開 FXAA、門檻 | **〔作者〕** | 遊戲的資料（玩家的畫質設定） |

### 2.3 設計（卡片判；Q-D2-1 A、Q-D2-2 A，已定）

**例子**：PvP 的世界相機不帶 `Hdr`，玩家在設定選「MSAA 4×」：遊戲在相機上放 `Msaa::Sample4`。這一幀：相機有自己的 4× 畫面（`Rgba8Unorm`）與 4× 深度 → `Prepass`～`Transparent` 畫在 4× 畫面上 → `PassResolve` 解到單一取樣的畫面 → `PostProcess` → 複製 pass 把畫面放到目標的 viewport → `Overlay`（HUD）照 bytes 畫在目標。選「FXAA」時沒有 4× 的那一張，最後一步由複製 pass 換成 FXAA pass。

1. **元件**（render 的 `Drawables.hpp`，`world_render` 登記；雜湊不寫）：
   - `Msaa{Off, Sample2, Sample4, Sample8}`（Bevy 的名字與值）；**沒有元件＝`Off`**（Q-D2-2 A；Bevy 是必帶、預設 `Sample4`）。只看 `Camera3d`（2D 照 bytes、不動，RP-4；同 `Hdr`）。
   - `Fxaa{edgeThreshold, edgeThresholdMin}`（`Sensitivity` 五級，預設 `High`／`High`）。Bevy 的 `enabled` 不給：有元件就是開（同 `Hdr`、`Bloom`；「空殼刪掉」）。只看 `Camera3d`。
2. **相機的畫面一般化**（RD-13 改；Q-D2-1 A，Bevy 的「主圖」）：A4 的 `HdrTargets` 改成「相機的畫面」：`Camera3d` 在下列任一成立時有自己的畫面——帶 `Hdr`、`Msaa` 不是 `Off`、帶 `Fxaa`（D3 加 TAA）。
   - **場景的畫面**：`Hdr` 時 `Rgba16Float`，否則 `Rgba8Unorm`（照 bytes，同直接畫在目標上的顏色，`ColourSpace` 的規則不變）；`Linear`、跟著目標的大小。`Msaa` 不是 `Off` 時另有一張同格式、同 sample 數的**多重取樣畫面**（不能取樣）。
   - **深度**：每個（目標、sample 數）一張、那個目標上同 sample 數的 3D 相機共用（照 Bevy `core_3d/mod.rs:700`；A4 是每個目標一張）。sample 數不同的相機不共用深度（同 Bevy：viewmodel 相機要和世界相機同 sample 數才疊得上）。
   - **phase 畫在哪**（`PhaseTarget`）：`Prepass`～`Transparent` 在多重取樣畫面（沒有 MSAA 時在場景的畫面）；`PostProcess` 在場景的畫面；`Overlay` 在目標。
   - **合成**：場景的畫面每幀清整張（清除色或透明黑，A4 照舊）；有 MSAA 時清的是多重取樣畫面，`Transparent` 之後放一個 `PassResolve` 解到場景的畫面；`PostProcess` 之後放**輸出 pass**把畫面放到目標的 viewport——第一台取代、之後的以 `Premultiplied` 混合（A4 是 straight alpha；**D2 審查後改，Q-D2R-1 A**：畫面從透明黑開始畫、內容是 premultiplied，resolve 或 FXAA 後的邊緣是「顏色×覆蓋率」，straight alpha 會再乘一次覆蓋率、邊緣變暗。`BlendMode` 因此在 D2 就多一個值 `Premultiplied`，render 的公開 enum 的改動；tonemapping 先除 alpha、過曲線、再乘回；FXAA 連 alpha 一起濾）：
     - `Hdr`、沒有 `Fxaa`：tonemapping pass（A4）。
     - `Hdr`、有 `Fxaa`：tonemapping 寫進一張 `Rgba8Unorm` 的**輸出前畫面**（整張取代），再由 FXAA pass 放到目標。
     - 不帶 `Hdr`、有 `Fxaa`：FXAA pass。
     - 不帶 `Hdr`、沒有 `Fxaa`（只有 MSAA）：**複製 pass**（內建 `copy.frag`，Bevy upscaling 的 blit）。
   - **不帶這些元件的相機完全照舊**（直接畫在目標、目標自己的深度）：今天的畫面與 `sdl_gpu.pass3d` 不變。
3. **MSAA 的 target 與 resolve**（render 的資料、`sdl_gpu` 的後端）：
   - `RenderTargetDesc::samples`（1、2、4、8；預設 1）。多重取樣的 target **不能被取樣**：`ReadsOf` 有它是 Programmer Error，後端在錄之前斷言（同 RP-3 的檢查位置；SDL 本身也斷言，`SDL_gpu.c:1265-1271`）。sample 數大於裝置支援時後端照 SDL 的規則用支援的最高值（`SDL_gpu.h:2753-2755`），由 `SDL_GPUTextureSupportsSampleCount` 查、計一次降級（告訴外面發生了什麼，不擋）。
   - **`PassResolve{source, target}`**：新的 pass 種類；把多重取樣的 `source` 解到單一取樣的 `target`（同格式、同大小；不同是 Programmer Error）。`WritesOf`＝`target` 的顏色；`ReadsOf`＝`source`（不是取樣，但算讀：RP-3 的「這一幀寫過或沿用」照樣適用）。後端錄成對 `source` 的一個空 render pass（`LOAD`＋`STOREOP_RESOLVE`）。**理由**：資料裡看得到「誰在哪一步寫了哪張」（使用者的 RP-3）；Godot 也是明確的 resolve 呼叫。**偏離 Bevy**：Bevy 在每個寫主圖的 pass 的 store 時 resolve，GYO 只在場景的最後解一次；代價是 tile 架構（Apple）上多一次讀多重取樣畫面（RC-D2-1）。
   - pipeline 的鍵加 sample 數（3D、2D、全畫面、只寫深度）；sample 數取自 pass 的目標。同一個 pass 的顏色與深度 sample 數不同是 Programmer Error（後端斷言，`FirstDepthOfAnotherSize` 旁邊加一條）。
   - 作者自己的 pass 也能畫進多重取樣的 target、自己放 `PassResolve`（機制是公開的，RP-1）。
4. **FXAA**：內建 `fxaa.frag`（照 Bevy 的 `fxaa.wesl` 移植；門檻以參數給，不是 shader def）；輸入是編碼過的 bytes（tonemapping 之後；原版 FXAA 就是在 gamma 空間算 luma）。和 MSAA 可以同時開（同 Bevy）。
5. **MSAA 和取樣深度的效果**：照 Bevy，相機有 MSAA 時 C4 的 SSAO、D3 的 TAA 不跑，計一次（數字放 `camera_render` 報數字的地方，名字實作時照既有的 status 寫法定）；E3 的 decal 由 E 段判。這條寫在 RD〔MSAA〕。
6. **相機的畫面與 `TargetUpdate`、收據、RP-3**：同 A4 的中間圖（每幀先清、不沿用；不畫的那一幀放掉）。多重取樣畫面沒有畫面的概念要另寫：它每幀被清、被解，從不被取樣，所以只要「這一幀寫過」就夠（`FirstUnwrittenRead` 對 `PassResolve` 照讀處理）。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| 每台相機都有主圖、upscaling 放到輸出 | 只有要畫面的相機有（Hdr、MSAA、FXAA、TAA）；其他直接畫在目標 | RP-4 與「今天的畫面不變」；A4 的分法延伸 | 合成多一個分支（輸出 pass 四種） |
| `Msaa` 必帶、預設 `Sample4` | 沒有元件＝`Off` | Q-D2-2 A：今天的畫面不變、同 Godot 的預設 | 無 |
| 每個 pass 的 store 時 resolve | 場景最後一個 `PassResolve` | 資料裡看得到寫入；同 Godot | 一種 pass；RC-D2-1 |
| 同目標、同格式、同 msaa 的相機共用主圖，後面的相機畫在前一台的內容上；upscaling 對後面的相機用 straight alpha（`upscaling/mod.rs:70-78`） | 每台一張畫面，後面的相機的輸出 pass 以 `Premultiplied` 疊上（Q-D2R-1 A） | 畫面從透明黑開始、是 premultiplied；共用主圖要推翻 A4 修訂 1 的「每台相機一張」 | `BlendMode` 一個值；tonemapping 除再乘 alpha、FXAA 濾 alpha |
| `msaa_writeback` 把前一台的輸出抄進多重取樣主圖 | 不需要：GYO 的畫面每台相機一張、透明處以 premultiplied 混合放回目標 | A4 修訂 1 的「每台相機一張」 | 無 |
| `Fxaa::enabled` | 有元件就是開 | 「空殼刪掉」 | 無 |
| 主圖照目標共用 | 每台相機一張（A4 修訂 1 的理由：UI 照 bytes 在目標上） | 同 A4 | 多幾張畫面（RC-A4-6） |

### 2.4 判定（合併前）

- **D2-1**（cpu，`render.data`）：`Msaa` 的值與「沒有元件＝`Off`」；`Fxaa` 的預設；`RenderTargetDesc::samples` 的預設 1；`WritesOf`／`ReadsOf`／`TargetOf`／`PassKindName` 對 `PassResolve`；取樣多重取樣的 target、resolve 的格式或大小不同、顏色與深度 sample 數不同各自是斷言（資料側的純函式）；`FirstUnwrittenRead` 對 `PassResolve`。
- **D2-2**（cpu，`render.pipeline3d`）：相機的畫面有無與格式的四種組合（Hdr／不帶 × MSAA／FXAA）；`PhaseTarget` 每個 phase；合成的順序（清、場景、resolve、`PostProcess`、輸出 pass、`Overlay`）與輸出 pass 的四種；第一台取代、之後混合；深度照（目標、sample 數）共用；沒有這些元件的相機的 pass 和 D2 前逐欄相同。
- **D2-3**（cpu，`render.extract`）：`Msaa`、`Fxaa` 抽進來；畫面與深度的生命週期（同 A4 的 `[re-hdr-*]`）；MSAA 的相機上 SSAO、TAA 不排、計數〔SSAO 在 C4 之後才有，那時補案〕。
- **D2-4**（shader）：`fxaa.frag`、`copy.frag` 嵌進去、資源數一致。
- **D2-5**（gpu，`sdl_gpu.msaa`，Lavapipe）：斜邊的三角形在 4× 下邊緣像素是中間值（不是 0／255）、內部不變；resolve 後的畫面可以被取樣（2D pass 取樣它，逐像素比）；`Sample8` 在 Lavapipe 支援時同樣成立，不支援時降級並計數〔Lavapipe 支援的 sample 數實作時查 `vulkan-info.log`〕。
- **D2-6**（gpu，`sdl_gpu.fxaa`）：斜邊經 FXAA 後邊緣像素是中間值、平坦區不變；和 CPU 參考（同一份式子在 CPU 跑）差 ≤ 2。
- **D2-7**：既有測試照過（`sdl_gpu.pass3d`、`sdl_gpu.hdr`、`sdl_gpu.lighting`、`sdl_gpu.material`、`sdl_gpu.phases`、`render.*`、`ui.*`）；第 2.5 節的突變全部 killed。
- **既有判定的改動**：`render.extract` 與 `TonemappingTests.cpp` 裡直接讀 `HdrTargets`（名字與形狀改了）的案，改成新的「相機的畫面」的讀法；守的性質（Hdr 相機每台一張中間圖、跟著目標、深度每個目標共用）不變；**深度共用的鍵從「目標」變成「目標、sample 數」是收緊**（sample 數都是 1 時和原本一樣）。`[re-hdr-*]` 裡期待中間圖 `Nearest` 的案改成 `Linear`（第 0.4 節）——守的性質（中間圖是 `Rgba16Float`、跟著目標）不變，放寬面無，收緊面無；tonemapping 的像素不變由 `sdl_gpu.hdr` 守。實作時照「改判定的檢證」五點寫進 dev_log。

### 2.5 測試與突變

- 測試：`RenderTests.cpp`（`render.data`）約四案；`Pipeline3dTests.cpp`（`render.pipeline3d`）約四案；`PipelineWorldTests.cpp`（`render.extract`）約二案；`SDLGPUTests.cpp` 一案；新 `plugins/sdl_gpu/tests/AntiAliasTests.cpp`：`sdl_gpu msaa:`、`sdl_gpu fxaa:`（ctest `sdl_gpu.msaa`、`sdl_gpu.fxaa`，標籤 `gpu`）。
- 突變：新 `tests/common/render/antialias_mutations.json`。改的條文：新 RD〔MSAA〕、新 RD〔相機的畫面〕（取代 RD-13 的「Hdr 相機的 target」那一半）、RD-14 改（輸出 pass 四種）、RD-12 補（`PassResolve`）、RP-3 補（resolve 是讀）、RD-4 補（`fxaa`、`copy` 的 ABI），共 6 條，**門檻 30**。候選：沒有元件當 `Sample4`；2D 相機也看 `Msaa`；多重取樣畫面也能被取樣（不斷言）；resolve 放在 `PostProcess` 之後；`PassResolve` 不算讀；深度共用不看 sample 數；pipeline 的鍵不含 sample 數；只有 MSAA 的相機沒有複製 pass（畫面沒放到目標）；`Hdr`＋`Fxaa` 時 tonemapping 直接寫目標；FXAA 的門檻兩個對調；之後的相機的輸出 pass 也取代；不帶這些元件的相機也有畫面（今天的畫面變了）；MSAA 的相機上 TAA 照跑；場景的畫面照舊 `Nearest`。超過 30 時先停下報數量。
- 既有突變（D184）：`hdr_mutations.json`、`phase_mutations.json`、`target_mutations.json` 裡 find 落在 `ComposePasses`、`PhaseTarget`、`SyncHdrTargets`、`ExtractCameraSettings`、`WritesOf`、`ReadsOf`、後端的 pipeline 鍵與貼圖建立的，全部重跑；失效的改寫、守同一個性質。

### 2.6 DI（定稿於實作後；編號由主會話排）

- **新 RD〔MSAA〕**：render target 帶 sample 數；多重取樣的 target 只能畫與被 resolve、取樣它是 Programmer Error；`PassResolve` 是明示的 resolve（寫 target、讀 source）；pipeline 以 sample 數為鍵；深度以（目標、sample 數）共用；MSAA 的相機上取樣深度的效果不跑、計數；沒有元件＝`Off`、只看 `Camera3d`。
- **新 RD〔相機的畫面〕**：`Camera3d` 帶 `Hdr`、MSAA、`Fxaa`（D3 起 TAA）時有自己的畫面（格式照 `Hdr`、`Linear`），phase 畫在哪由 `PhaseTarget` 一處決定，輸出 pass 照（Hdr、FXAA）四種；其他相機照舊。（RD-13 的對應部分以這條為準。）
- **RD-14 改**、**RD-12 補**、**RP-3 補**、**RD-4 補**：如上。

### 2.7 RC

- **RC-D2-1**：Apple（tile）上多讀一次多重取樣畫面的成本成問題 → resolve 併進場景最後一個 pass 的 store（Bevy 的做法；要合成知道哪一個是最後的 pass）。
- **RC-D2-2**：2D 相機要 MSAA → 2D 的多重取樣（Godot 有 `msaa_2d`）。
- **RC-D2-3**：作者要 SMAA、CAS（Bevy 的 `bevy_anti_alias` 有）→ 照 FXAA 的形狀加輸出前的全畫面 pass。**D3 修訂 1（第 3.10 節）以後**由兩張畫面的互換接：作者的 pass 取「來源＝目前的、目的＝另一張」（Bevy `post_process_write`），不再照組合加分支。
- **RC-D2-4**：相機的畫面多到記憶體成問題 → RC-A4-6（依目標共用）一起看。
- **RC-D2-5**（2026-12-05，D2 設計審查第 5 項補）：換上能取樣多重取樣貼圖的後端（wgpu 可以，Bevy 的 `mesh_view_bindings.wesl:62`）→ `FirstMultisampledRead` 的限制放寬；現在的「不能取樣」是 SDL_GPU 的限制（`SDL_gpu.c:1265-1271`），不是資料的規則。

### 2.8 停止條件

- 實作要改 Kernel、`camera`、net、object_fps_pvp → 停下回報。
- 沒有 `Msaa`／`Fxaa` 的相機像素變了（`sdl_gpu.pass3d`、`sdl_gpu.hdr` 等要改期待值）→ 停下，不改期待值。
- 第 2.4 節列的以外，有既有判定要放寬或刪 → 停下，照改判定的檢證寫五點。
- Lavapipe 不支援 4× 的 MSAA、或 SDL 在 Lavapipe／Metal 上 resolve 的行為和第 2.3 節第 3 點不同 → 停下報實測與出處。
- C4 的 prepass 已合併、而它的深度共用方式和第 2.3 節第 2 點衝突 → 停下交主會話。
- FXAA 的原出處授權不允許照抄移植 → 停下交主會話（改自己寫或換參考）。
- 突變超過 30 個 → 停下報數量與理由。**D2 為 31**（主會話判，原因是 Q-D2R-1 A：使用者定的 5 個 `ga-over-*` 各守一個獨立的錯；HANDOFF `v8-arch-gyo2-render-d2-mutation-31`，2026-12-05）。D1、D3 照原門檻。
- 時間超過估計的 1.5 倍，或單一問題超過 2 小時 → 停下回報。

估時：20～30 h（未量；比第 5.1 節的 12～18 h 多「相機的畫面一般化」與 `PassResolve`）。

### 2.9 不做

SMAA、CAS、DLSS（RC-D2-3；清單只點名 MSAA、FXAA、TAA）；2D 的 MSAA（RC-D2-2）；alpha to coverage；MSAA 的深度 resolve（SDL 沒有）。

## 3. D3 小宣告：TAA（`v8-arch-gyo2-render-d3`）

Opus／high（上段：RC-RD 5——相機在渲染 World 的跨幀狀態；Extract 的對應；公開介面＝`TemporalAntiAliasing`、前一幀的 transform）。四個衝突點的設計維持 high、不升 xhigh（Q-D3-1 A，已定）。前置：**C4**（depth＋normal prepass；C 段另一張卡在寫）、**D2**（相機的畫面）。**D3 有幾點要等 C4 的宣告定形才寫得死，標〔待 C4〕**。

### 3.1 查到的事

**〔源〕Bevy**：

- `TemporalAntiAliasing{reset}`（預設 true），`#[require(TemporalJitter, MipBias, DepthPrepass, MotionVectorPrepass)]`（`bevy_anti_alias/src/taa/mod.rs:114-130`）；要 `Msaa::Off`（`:102,153-154`）。**`reset` 由渲染側寫回主 World**：抽取時把主 World 的 `reset` 改成 false（`extract_taa_settings`，`:331-351`，經 `ResMut<MainWorld>`）。
- jitter：Halton(2, 3) 的 8 個值、以全域的 `FrameCount` 取（`:354-389`）；套在投影上（`bevy_render/src/camera.rs:883-903` 的 `jitter_projection`），在 prepare 時改 `clip_from_view`、另留 `unjittered_clip_from_world`（`view/mod.rs:710,1223-1235`）。
- 歷史：兩張和目標一樣大、格式同主圖的貼圖，照 `FrameCount` 的奇偶互換讀寫（`taa/mod.rs:392-430`）；TAA pass 在 `EarlyPostProcess`（`:73`），讀主圖、歷史、motion vector、深度，同時寫主圖（經 `post_process_write`）與歷史（MRT）。
- motion vector：prepass 多一個 `Rg16Float` 的輸出（`bevy_core_pipeline/src/prepass/mod.rs:59-60`）；每個網格要**前一幀的 world 矩陣**：主 World 的元件 `PreviousGlobalTransform`，在 `PreUpdate` 由 `update_mesh_previous_global_transforms` 把上一幀的 `GlobalTransform` 抄過去（新的網格先抄現在的值，`bevy_pbr/src/prepass/mod.rs:131-138,221-249`）；相機的前一幀在 `PreviousViewData`（同檔 `:197-218`，jitter 在渲染側另加）；蒙皮的網格另留**前一幀的 joint 矩陣**（`bevy_pbr/src/render/skin.rs:69-85,187-188`）。

**GYO 現況**：相機每幀重建、渲染 World 沒有每台相機的跨幀狀態（render 頁第 7.3 節、RC-RD 5）；**但 A1／A2／A4 已經有以來源為鍵、跨幀保留的渲染側資料的先例**：`HdrTargets`（以相機實體為鍵，這一幀畫就留、不畫就放掉，`RenderTargets.cpp:114-148`）、`TargetTextures`（換了來源的表就整份丟，`RenderTargets::Table()`，`RenderTargets.hpp:57-60`）、`TargetUpdate::Once`（`world_render` 在來源的 Last 記、下一個 First 改作者的元件，總宣告第 14.11、14.12 節）。CPU 蒙皮的姿勢是作者每幀寫的來源元件 `SkinPose`（`Drawables.hpp:330-336`）。

### 3.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| jitter、歷史的 target 與互換、TAA pass 的位置 | **〔Engine〕** | 渲染側的跨幀狀態與合成 |
| 前一幀的 transform、前一幀的姿勢 | **〔Engine〕** | 作者不知道 motion vector 要什麼；Bevy 也是引擎在主 World 抄 |
| 鏡頭切換時要不要重設歷史 | **〔Engine〕**機制、**〔作者〕**觸發 | 只有作者知道什麼時候是切換（同 Bevy 的 `reset`） |
| 哪台相機開 TAA | **〔作者〕** | 遊戲的資料 |

### 3.3 設計（卡片判）

**例子**：PvP 的世界相機帶 `Hdr`、`TemporalAntiAliasing{}`（第一幀 `reset` 是 true）。第 1 幀：渲染側為它建兩張歷史，jitter 取序列的第 0 個、TAA 以重設模式只寫現在的畫面；來源的 `world_render` 在下一個 First 把 `reset` 改成 false。第 2 幀起：Queue3d 用 jitter 過的 clip-from-world 畫、prepass 寫 motion vector（用前一幀的 transform）、TAA 讀現在的畫面＋上一幀的歷史寫這一幀的歷史，之後的 bloom 與 tonemapping 讀這一幀的歷史。玩家死亡、鏡頭切到觀戰時，遊戲把 `reset` 設成 true。

1. **元件**：`TemporalAntiAliasing{reset}`（render 的 `Drawables.hpp`；預設 true，同 Bevy）。只看 `Camera3d`；MSAA 的相機上不跑、計數（D2 第 2.3 節第 5 點）。`TemporalJitter`、`MipBias`、`DepthPrepass`、`MotionVectorPrepass` 不做成作者的元件：Bevy 用 required component 自動補，GYO 由 `TemporalAntiAliasing` 本身代表「這台相機要 jitter、prepass、motion vector」（膠水：無；作者要只開 prepass 不開 TAA 時是 C4 的元件）。
2. **`reset` 的寫回**（四個衝突點之 (3)「同步要動兩個 World」）：照 `TargetUpdate::Once` 的先例——`world_render` 在來源的 Last 記下這一幀 `reset == true` 的相機、下一個 First 把它們改成 false。渲染側不寫回（RP-2）。和 Once 同一個前提（渲染 World 對來源的每一輪恰好抽一次），同一個 RC-A2-8。**和 Bevy 的差別**：Bevy 在抽取時直接改主 World（`ResMut<MainWorld>`）；GYO 的 Extract 只有 `Read`，所以由來源自己的 System 改（膠水：一個 System＋記錄，同 `SeenOnce`）。
3. **歷史**（四個衝突點之 (1)(2)(4)）：渲染 World 的 Resource `TaaHistories`，以（來源表、相機實體）為鍵：
   - (1) **對照表放哪**：渲染 World 的 Resource（同 `HdrTargets`），不建渲染側實體。
   - (2) **增刪的通知誰清**：沒有通知；每幀照「這一幀要畫、帶 TAA 的相機」重算，不在列表裡的放掉（level-triggered，同 `SyncHdrTargets`）。
   - (4) **元件被拿掉的通知**：這一幀抽不到就是拿掉，下一幀放掉歷史；再加回來時歷史是新的（重設）。
   - **來源被替換**（R1b）：表不同（`RenderTargets::Table()`，A1）就整份丟（同 `TargetTextures`）；新 World 從 1 起的實體 id 不會接到舊 World 的歷史。
   - 每台兩張 render target（格式同場景的畫面、`Linear`、跟著目標的大小），以「這台的歷史已經寫過幾幀」的奇偶互換（Bevy 用全域 `FrameCount`；GYO 用每台自己的計數，重設時歸零——jitter 的序列也從 0 起，測試可以重現）。
   - **重設的條件**：`reset == true`；歷史是新的；讀的那張沒有畫面（大小變了重建、上一幀沒交給 GPU：收據，SDL-5 (a)）。重設時 TAA pass 不取樣歷史（Bevy 的 `RESET` 變體，`taa/mod.rs:314`），所以 RP-3 不會因為歷史斷言。不重設時讀的那張進 `RenderCommands::retained`（明示沿用，第 14.11 節）。
4. **jitter**：Halton(2, 3) 的 8 個值（照 Bevy 的表）、以每台的計數取；`camera_render` 為 TAA 相機算 jitter 過的 `clipFromWorld`（Bevy 的 `jitter_projection` 的式子，透視與正交兩支），**只給 3D 的 pass**（`Queue3d`、prepass）；`Queue2d` 與 visibility 照舊用 `CameraView`（不晃 UI、不改剔除；A1 第 13.3 節的偏離表已寫「jitter 在渲染 World 改 `Pass3D::clipFromWorld`，不回寫相機」）。motion vector 用沒有 jitter 的現在與前一幀。
5. **前一幀的 transform 與姿勢**（來源 World；Bevy 的形狀）：
   - `PreviousGlobalTransform`、`PreviousSkinPose`（render 的元件，`world_render` 登記；雜湊不寫）。`world_render` 在來源的 First 把上一幀的 `GlobalTransform`／`SkinPose` 抄過去（沒有的先放現在的值；Bevy 在 `PreUpdate`）。**只在來源有帶 `TemporalAntiAliasing` 的相機時抄**：沒有 TAA 的產品不付成本（大地圖的網格很多，S6）。
   - 抄的對象是帶 `Mesh3d` 的實體（Bevy 的 `With<Mesh3d>`）。蒙皮：前一幀的位置由 `SkinVertices` 用 `PreviousSkinPose` 再算一次（Bevy 留前一幀的 joint 矩陣；GYO 是 CPU 蒙皮，多算一次只發生在 TAA 相機的 motion prepass）。
6. **相機的「目前的畫面」**（取代 RC-A4-2 的兩張互換；Bevy 的 `post_process_write`，`view/mod.rs:1043`）：`PostProcess` 的 pass 寫出一張新的畫面時，把相機的「目前的畫面」換成它；後面的 `PostProcess`（bloom）與輸出 pass（tonemapping／FXAA／複製）讀「目前的畫面」。TAA 寫這一幀的歷史，然後把它設成目前的畫面——不用 MRT、不多一次複製。作者自己的讀改式後處理用同一個機制（自己建 target、讀目前的、寫自己的、設成目前的；RP-1）。名字實作時照既有的寫法定。
7. **TAA pass 的位置**：`PostProcess` 的第一個（bloom 之前；Bevy 的 `EarlyPostProcess`）。用 System 的先後排，不加 `CameraPhase`（RC-A2-2 的條件「before／after 不夠用」不成立：TAA 與 bloom 都是 Engine 的 System）。
8. **motion vector 的 prepass**〔待 C4〕：C4 的 prepass 寫深度（＋法線）；D3 在同一個 prepass 加一個 `Rg16Float` 的輸出（`RenderTargetFormat::Rg16Float` 新增；MRT 的形狀照 C4 定的，RC-A2-4）。每個 instance 的前一幀 world 放在 prepass 自己的一份並列的資料（`Instance3D` 與 IN-1 不動，大地圖的記憶體不變）；沒有 TAA 的相機的 prepass 不寫 motion vector（C4 的形狀不變）。TAA 取樣 prepass 的深度（3×3 取最近的速度，Bevy `taa.wesl`）。
9. **shader**：內建 `taa.frag`（照 Bevy 的 `taa.wesl` 移植；重設以參數分支）、motion vector 的 prepass 片段（〔待 C4〕：接在 C4 的 prepass shader 上）。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| 抽取時改主 World 的 `reset` | 來源的 `world_render` 在 First 改（Once 的先例） | Extract 只有 `Read`（RP-2） | 一個 System＋記錄 |
| 相機有渲染側實體、歷史是它的元件 | 渲染 World 的 Resource，以（來源表、相機實體）為鍵 | 相機每幀重建（第 7.3 節）；`HdrTargets` 的先例 | 一個 Resource＋同步函式 |
| jitter 以全域 `FrameCount` 取 | 每台自己的計數 | 重設後序列從頭、測試可重現 | 無 |
| TAA 以 MRT 同時寫主圖與歷史 | 寫歷史、設成目前的畫面 | 不需要全畫面 pass 的 MRT | 「目前的畫面」一個欄位 |
| `EarlyPostProcess` | `PostProcess` 的第一個（System 先後） | RC-A2-2 的條件不成立 | 無 |
| 每實例的前一幀矩陣在 `MeshUniform` | prepass 自己一份並列資料 | `Instance3D`／IN-1 不動 | prepass 多一份資料 |
| `PreviousGlobalTransform` 一律抄 | 只在有 TAA 相機時抄 | 大地圖的網格數 | 一個判斷 |
| GPU 蒙皮留前一幀 joint | `PreviousSkinPose`＋CPU 再蒙一次 | GYO 是 CPU 蒙皮 | 一個元件、一次多的蒙皮 |

### 3.4 判定（合併前）

- **D3-1**（cpu，`render.data`）：jitter 序列＝Bevy 的 8 個值、照每台的計數循環、重設後從 0；`jitter_projection` 的透視與正交兩支（對照 Bevy 的式子）；歷史的互換照計數的奇偶。
- **D3-2**（cpu，`render.extract`）：TAA 相機有兩張歷史；同一台下一幀同一組；**鏡頭切換（`reset`）時歷史重設**；目標大小變了重設；相機不畫了放掉、再畫時是新的；**來源被替換（表不同）時歷史丟掉**；不重設時讀的那張進 `retained`、`FirstUnwrittenRead` 為空；重設時 TAA pass 沒有歷史的輸入；MSAA 的相機上不排、計數；`Queue3d` 用 jitter 過的、`Queue2d` 與 visibility 用沒有 jitter 的。
- **D3-3**（cpu，來源 World）：`world_render` 在 First 抄 `PreviousGlobalTransform`／`PreviousSkinPose`（新的先放現在的值）；沒有 TAA 相機時不抄；`reset` 在被抽到的下一個 First 變成 false（同 Once 的 `[re-once-*]` 的做法）。
- **D3-4**（cpu，`render.pipeline3d`）〔待 C4〕：motion prepass 的每個 instance 帶前一幀的 world；蒙皮的前一幀位置用 `PreviousSkinPose`。
- **D3-5**（gpu，`sdl_gpu.taa`，Lavapipe；第 5.1 節的驗收）：靜止場景（斜邊）跑 N 幀後收斂——和 4× MSAA 的參考差 ≤ 容許值（N 與容許值在實作時以 Lavapipe 實測定，先寫成「收斂到 MSAA 參考的 ±8 byte、N ≤ 16」，達不到就停下報實測）；平移的物體 motion vector 的值＝CPU 算的（像素單位、±0.01）；重設那一幀的輸出＝沒有 TAA 的畫面。
- **D3-6**：既有測試照過；第 3.5 節的突變全部 killed。

### 3.5 測試與突變

- 測試：新 `tests/common/render/TaaTests.cpp`（`render.data`）；`PipelineWorldTests.cpp`（`render.extract`）約四案；`world_render` 的測試（來源 World 的抄寫與 `reset`）約二案；`Pipeline3dTests.cpp` 約二案〔待 C4〕；新 `plugins/sdl_gpu/tests/TaaTests.cpp`：`sdl_gpu taa:`（ctest `sdl_gpu.taa`，標籤 `gpu`）。
- 突變：新 `tests/common/render/taa_mutations.json`。改的條文：新 RD〔TAA〕（歷史、重設、jitter、位置）、新 RD〔前一幀〕（`PreviousGlobalTransform`、`PreviousSkinPose`、只在有 TAA 時抄）、RD〔相機的畫面〕補（目前的畫面）、RD-12 補（motion prepass〔待 C4〕）、RD-4 補（`taa.frag`、motion 的 ABI），共 5 條，**門檻 25**。候選：jitter 序列錯位一格；正交也用透視的式子；`Queue2d` 也 jitter；`reset` 不寫回（一直重設）；寫回在同一幀（Once 的前提被破壞）；換了來源的表不丟歷史；目標大小變了不重設；重設時仍取樣歷史（RP-3 斷言）；讀的那張不進 `retained`；互換不照計數（讀寫同一張）；沒有 TAA 相機也抄前一幀；新的實體的前一幀是 0 矩陣；蒙皮的前一幀用現在的姿勢；motion vector 用 jitter 過的矩陣；TAA 排在 bloom 之後；tonemapping 讀場景的畫面而不是目前的畫面；MSAA 的相機上照跑。
- 既有突變（D184）：find 落在 `ComposePasses`、`ExtractCameras`、`ExtractCameraSettings`、`Queue3d`、`SkinVertices`、`world_render` 的 System、prepass 的程式的全部重跑。

### 3.6 DI（定稿於實作後；編號由主會話排）

- **新 RD〔TAA〕**：`TemporalAntiAliasing` 在 `Camera3d` 上；歷史是渲染 World 以（來源表、相機實體）為鍵的兩張 target，每幀照要畫的相機同步、換表丟掉；重設＝`reset`、新的、讀的那張沒有畫面；`reset` 由 `world_render` 在被抽到的下一個 First 寫回 false；jitter＝Halton(2, 3) 8 個、照每台的計數、只給 3D 的 pass；TAA 在 `PostProcess` 的第一個、寫歷史並設成目前的畫面；MSAA 的相機上不跑。
- **新 RD〔前一幀〕**：來源有 TAA 相機時，`world_render` 在 First 為帶 `Mesh3d` 的實體抄 `PreviousGlobalTransform`、`PreviousSkinPose`（新的放現在的值）；渲染側只讀。
- **RD〔相機的畫面〕補**、**RD-12 補**〔待 C4〕、**RD-4 補**：如上。RC-RD 5 由這一批解（render 頁第 7.3 節的四個衝突點照第 3.3 節第 2、3 點）。

### 3.7 RC

- **RC-D3-1**：F1 有 mip 之後 → TAA 相機的貼圖取樣加 mip bias（Bevy 的 `MipBias`，-1）。
- **RC-D3-2**：粒子（E1）、半透明的 draw 在 TAA 下拖影 → 照 Bevy 的建議把它們畫在 TAA 之後，或寫 motion vector（E 段判）。
- **RC-D3-3**：來源被借出（`Lend`）時 `reset` 的寫回和 Once 一樣可能錯拍 → 和 RC-A2-8 一起解。
- **RC-D3-4**：要自動偵測鏡頭切換（不靠作者設 `reset`）→ 以前一幀與這一幀的 view 差距判（Bevy 沒有）。

### 3.8 停止條件

- C4 的宣告定形後，prepass 的形狀（MRT、深度的共用）讓第 3.3 節第 8 點做不到 → 停下交主會話，不自己改 C4 的設計。
- 實作要改 Kernel、`camera`、net、object_fps_pvp → 停下回報。
- 沒有 TAA 的相機像素變了 → 停下，不改期待值。
- 第 3.4 節的收斂在 Lavapipe 上達不到（N ≤ 16、±8）→ 停下報實測，不放寬。
- `reset` 的寫回在預設的 `RunFrame` 下錯拍 → 停下（Once 的前提被推翻）。
- 突變超過 25 個 → 停下報數量與理由。
- 時間超過估計的 1.5 倍，或單一問題超過 2 小時 → 停下回報。

估時：26～36 h（未量；比第 5.1 節的 20～30 h 多前一幀的 transform 與蒙皮）。

### 3.9 不做

DLSS、FSR、TAAU（上採樣）；motion blur（清單沒點名）；自動偵測鏡頭切換（RC-D3-4）；粒子的 motion vector（RC-D3-2）。

### 3.10 修訂 1：「目前的畫面」延伸到 tonemapping 之後（2026-12-05，Q-D2R-2 B；**使用者 2026-12-05 動工前核准**：「#420 D3 核准」，對象是本節的 Bevy 型 `bd8544372`，HANDOFF `v8-arch-gyo2-approve-433-rev2-420-d3`；D3 照第 5 節的先後，在 D1 之後動工）

**來源**：D2 的設計審查第 3 項（Opus／high，報告在主 checkout 的 `build/evidence/v8-arch-gyo2-render-d2/`）。使用者 2026-12-05 原話「Q-D2R-1 選 A，Q-D2R-2 選 B」（經主會話轉，HANDOFF `v8-arch-gyo2-render-d2-review-q`）。修訂 1 第一稿之後，使用者在 side chat 對本節說「B，下一個」（經主會話轉，HANDOFF `v8-arch-gyo2-render-d3-rev1-direction`）：方向核准；動工前先比第一稿的做法與 Bevy 型，「比的結果是 Bevy 型就照它改宣告」。比較在下面，結果是 Bevy 型，本節照它改寫。

**比過的選項（Q-D2R-2）**：
- A：維持 D2 的封閉輸出鏈，只把偏離補進偏離表。
- B ←選：tonemapping 與 FXAA 改成「目前的畫面」上的一般 pass，Bevy `post_process_write` 的形狀。

**例子**：
- 現況：PvP 的世界相機帶 `Hdr`、`Fxaa`，作者想在 tonemapping 之後加一個 CRT 濾鏡。D2 的輸出鏈是「tonemapping → 輸出前畫面 → FXAA → 目標」，中間沒有作者的位置。
- 修訂後的 `PostProcess`：TAA（D3）→ bloom（D1）→ 作者的 HDR 後處理 → **tonemapping** → **作者的 CRT 濾鏡** → **FXAA**。每一個都「讀目前的畫面、寫另一張、兩張互換」。
- 之後由**輸出 pass**（Bevy 的 upscaling）把目前的畫面放到目標的 viewport；sRGB 編碼在這裡做。

**〔源〕Bevy**：
- 主圖兩張、同一個描述（同格式、同大小）：`main_texture_a`、`main_texture_b`（`bevy_render/src/view/mod.rs:1453-1483`）。格式：HDR 是 `Rgba16Float`，LDR 是 `Rgba8UnormSrgb`（`:997-1003`）。
- `post_process_write` 回傳「來源＝目前的、目的＝另一張」並互換（`:1043-1065`）。
- tonemapping 寫的仍是 `Rgba16Float`：node 斷言主圖的格式（`bevy_core_pipeline/src/tonemapping/node.rs:46-47`），讀寫走 `post_process_write`（`:61`）。`Tonemapping::None` 不跑這個 pass（`tonemapping/mod.rs:395-402`）。
- FXAA 在 tonemapping 之後、`PostProcess` 裡（`bevy_anti_alias/src/fxaa/mod.rs:105`、`node.rs:30`），luma 取 `sqrt(dot(rgb, …))`（`fxaa.wesl:60-61`），因為它讀到的是線性值。
- 最後由 upscaling 的 blit 寫到輸出（`upscaling/mod.rs:64-80`、`blit/blit.wesl`）。輸出是 sRGB 格式，由硬體編碼。

**修訂 1 的比較：第一稿 vs Bevy 型**（主會話轉來的比較題）：

第一稿的做法：tonemapping 寫 bytes 的畫面，以「目前的畫面」id 串起來，Engine 與作者各寫各的 target。第一稿偏離 Bevy 的理由是「tonemapping 換格式，兩張互換放不下」。

- **前提驗證：理由不成立。**
  - Bevy 的 tonemapping 不換格式（`node.rs:46-47`），格式只在最後的 blit 換。
  - 第一稿裡「換格式」是因為把 sRGB 編碼放在 tonemapping 的 shader 裡（A4，宣告第 16 節：輸出是 UNORM，編碼在 shader）。
  - 把編碼移到輸出 pass，tonemapping 就不換格式。編碼在 shader 這一點不變，只是換一個 shader 做。
- **RP-4 與 SDL_GPU（查原始碼，SDL 3.4.0）**：
  - sRGB 的 render target SDL 做得到。`R8G8B8A8_UNORM_SRGB`、`B8G8R8A8_UNORM_SRGB` 在 SAMPLER 與 COLOR_TARGET 都是 universally supported（`SDL_gpu.h:701-702`、`:728-729`）。swapchain 有 `SDR_LINEAR`（`:1368`），但只有 `SDR` 保證支援（`:4118`）；GYO 用 `SDR`（`GPUDevice.cpp:2276`）。
  - SDL 真正的限制只有一個：一張貼圖一種格式、不能開別的格式的 view（宣告第 13.1 節）。這只影響 Bevy LDR 的那一招（`Rgba8Unorm` 開 sRGB view，`view/mod.rs:1464`），和 HDR 的路徑無關。
  - 「編碼在 shader」的理由是 RP-4：目標是 UNORM、2D 與 UI 照 bytes 混合（同 Dear ImGui、SDL_Renderer）。不是 SDL 的限制。
  - Bevy 型把編碼放在輸出 pass 的 shader，目標仍是 UNORM，RP-4 不動。
- **頻寬**（每像素 bytes；1920×1080 約 207 萬像素；FXAA 的鄰點讀取算一次）：

| 相機 | 第一稿 | Bevy 型 | 差 |
|---|---|---|---|
| `Hdr` | tonemap 讀 8 寫 4，複製讀 4 寫 4，共 20 | tonemap 讀 8 寫 8，輸出讀 8 寫 4，共 28 | +8（每幀約 17 MB，60 fps 約 1 GB/s） |
| `Hdr`＋`Fxaa` | tonemap 讀 8 寫 4，FXAA 讀 4 寫 4，複製讀 4 寫 4，共 28 | tonemap 讀 8 寫 8，FXAA 讀 8 寫 8，輸出讀 8 寫 4，共 44 | +16（每幀約 33 MB，60 fps 約 2 GB/s） |
| 不帶 `Hdr` | 一樣（bytes 兩張互換） | 一樣 | 0 |

  - 內顯（約 50～100 GB/s）約 2～4%，獨顯（300 GB/s 以上）1% 以下〔估，未量〕。
  - Bevy 付的是同一份（再加 upscaling）。
  - 成本成問題時，RC-D3-5（最後一個 pass 直接寫目標）兩種做法都省同一個複製。
- **記憶體**（1080p；`Rgba16Float` 約 16.6 MB，bytes 約 8.3 MB）：
  - `Hdr`＋`Fxaa`：兩邊一樣（第一稿 16.6＋8.3×2，Bevy 型 16.6×2）。
  - 只有 `Hdr`：Bevy 型多 8.3 MB。
- **膠水**：

| 項 | 第一稿 | Bevy 型 |
|---|---|---|
| 畫面組 | 場景的畫面＋各格式需要的幾張，照順序配 | 同格式兩張，互換（Bevy 的 API） |
| 作者的 pass 的格式 | 看排在 tonemapping 前或後（`Rgba16Float` 或 bytes），作者的 pipeline 要跟著位置變 | 每台相機一種（`Hdr`＝`Rgba16Float`，否則 bytes），和位置無關 |
| 作者寫到哪 | 自己建 target，再設成目前的 | 寫「另一張」，同 Bevy；要用自己的 target 時抄回來（同 Bevy） |
| D2 的輸出前畫面 | 留著，換個位置 | 拿掉（另一張就是它） |
| 編碼與 premultiplied | 在 tonemapping 裡 | 在輸出 pass 裡，照畫面的 `ColourSpaceOf` 選（既有的規則） |
| FXAA | 只看 bytes | luma 照 `ColourSpaceOf`：線性時 `sqrt`（同 Bevy `fxaa.wesl:60-61`），bytes 時照現在的直接取 |
| `Tonemapping::None` | 照跑（只 clamp、編碼） | 不跑（同 Bevy `mod.rs:395-402`）；clamp 與編碼在輸出 pass。D1 段偏離表「`None` 時不跑 tonemapping node」那一列（第 1.3 節）到 D3 收回 |

- **結論：Bevy 型。** 前提不成立。膠水比第一稿少：拿掉輸出前畫面，作者的 pass 不看位置。RP-4 不動。代價是 Hdr 相機 tonemapping 之後的頻寬多一倍（每像素 +8～+16 bytes），Bevy 自己也付同一份。照主會話轉來的指示，不再回頭問使用者要不要選，直接照 Bevy 型改寫下面的設計。

**前提**：

| 項 | 前提 | 理由 |
|---|---|---|
| 相機的兩張畫面、互換、Engine 的 pass 的順序、最後的輸出 pass | **〔Engine〕** | 合成由 Engine 排；作者伸不進輸出 pass |
| tonemapping 之後要不要插 pass、插什麼 | **〔作者〕** | 作者的後處理（RP-1）；要的是位置，不是 Engine 的效果 |

**改的設計**（取代第 3.3 節第 6 點的範圍，其餘第 3.3 節不變）：
1. **兩張畫面互換**（Bevy `post_process_write`）：
   - 要畫面的相機有兩張同格式、同大小的畫面：`Hdr` 時 `Rgba16Float`，否則 `Rgba8Unorm`（D2 的規則照舊）。
   - `ExtractedCamera` 記哪一張是目前的，每幀從 resolve 後的那張開始。
   - `PostProcess` 的 pass 取「來源＝目前的、目的＝另一張」，取的同時互換；取了就必須寫滿目的（同 Bevy 的說明）。
   - 第二張只在這一幀有 pass 會取時才配（第一次要時建，同 `SyncCameraPictures` 的規則）。
   - 名字實作時照既有的寫法定。
2. **tonemapping 與 FXAA 變成 `PostProcess` 的 pass**：由 `camera_render` 的 System 排在相機的 `PostProcess`，先後由 System 的順序定。
   - tonemapping（帶 `Hdr`、method 不是 `None` 時）：讀 `Rgba16Float`、寫 `Rgba16Float`。內容是線性、曲線後的光，premultiplied：先除 alpha、過曲線、再乘回，覆蓋率不過曲線（Q-D2R-1 A 的做法照舊）。不再編碼。
   - FXAA（帶 `Fxaa` 時）：讀目前的、寫另一張，同格式；luma 照畫面的 `ColourSpaceOf` 取。
   - 作者的 pass 用 before／after 排在兩者前後；讀到的格式每台相機一種。
   - D2 的「輸出前畫面」與 `CameraPicture::tonemapped` 拿掉。
3. **輸出 pass 收成一種**：讀目前的畫面，寫目標的 viewport；第一台取代，之後的以 `Premultiplied` 混合（Q-D2R-1 A 照舊）。
   - 照畫面的 `ColourSpaceOf` 選 shader。bytes 時照抄（現在的 `copy.frag`）。線性時：clamp、除 alpha、`LinearToSrgb`、乘回 alpha（A4 的編碼從 tonemapping 搬到這裡）。
   - D2 的四種分支拿掉。
4. **D1 的接點**：bloom 讀場景的畫面、疊回同一張（`Premultiplied`），不取另一張；grading 的參數在 tonemapping pass，只換位置，不改內容。`None` 不 grading（D1 的判定）和 `None` 不跑 tonemapping 一致。
5. **RC-A4-2**（Hdr 相機的 `PostProcess` 讀改不了中間圖）由這一點解。RC-D2-3 照第 2.7 節的補記。

**偏離 Bevy 的地方**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| 輸出是 sRGB 格式，硬體編碼 | 輸出是 UNORM，輸出 pass 的 shader 編碼 | RP-4（2D 與 UI 照 bytes 混合）；SDL 能做 sRGB target，但目標格式不動 | 輸出 pass 兩種 shader，照 `ColourSpaceOf` 選 |
| LDR 主圖是 `Rgba8UnormSrgb`，FXAA 讀到線性 | 不帶 `Hdr` 的畫面是 `Rgba8Unorm`（bytes），FXAA 直接取 luma | RP-4 與「今天的畫面不變」（D2）；SDL 不能開別格式的 view（第 13.1 節） | FXAA 的 luma 一個分支 |
| 同目標的相機共用主圖 | 每台相機自己的兩張 | A4 的偏離照舊（宣告第 16.8 節）；之後的相機以 `Premultiplied` 疊 | 無新增 |
| upscaling 也做縮放 | 輸出 pass 只放到 viewport | GYO 沒有渲染解析度與輸出解析度之分（不做 TAAU，第 3.9 節） | 無 |

**成本**：
- 每台要畫面的相機最後都有一個輸出 pass（D2 已經是這樣）。
- Hdr 相機 tonemapping 之後的畫面是 8 bytes/像素，頻寬見上表；只有 `Hdr` 時記憶體多一張 `Rgba16Float`。
- `Hdr`＋`Fxaa` 的 FXAA 改在線性值上混合，邊緣的像素和 D2（在 bytes 上混合）不同。現有的 GPU 測試沒有這個組合的像素案，只有 cpu 的 pass 順序 `[aa-output-hdr-fxaa-tonemapped]`。改成同 Bevy。
- 直接用 `TonemappingPass` 寫 bytes 目標的後端測試（`sdl_gpu.hdr`），改成 tonemapping→輸出 pass 的組合；期待值與容差（±1）不改。
- 成本成問題時 → **RC-D3-5**：最後一個 pass 直接寫目標的 viewport，省掉複製。這需要知道哪一個是最後的 pass，同 RC-D2-1。

**判定（加進第 3.4 節）**：
- **D3-7**（cpu，`render.pipeline3d`）：
  - 有 `Hdr`（method 不是 `None`）、`Fxaa` 的相機，`PostProcess` 的順序是：場景的 pass → tonemapping → FXAA。tonemapping 讀 A 寫 B，FXAA 讀 B 寫 A。輸出 pass 讀 A。
  - `None` 時沒有 tonemapping pass，FXAA 讀 A 寫 B，輸出 pass 讀 B。
  - 兩張畫面同格式。
  - 作者排在 tonemapping 之後的 pass 取到的來源是 tonemapping 的目的。
  - 沒有 pass 取時不配第二張。
  - `FirstUnwrittenRead` 為空。
- **D3-8**（gpu）：
  - D2 的組合中，`Hdr`、`Fxaa`、只有 MSAA 的像素和 D2 一樣：既有的 `sdl_gpu.hdr`、`sdl_gpu.msaa`、`sdl_gpu.fxaa` 含 `[ga-over-*]`，容差照舊、不改期待值。
  - 新加三個像素案：
    - 在 tonemapping 與 FXAA 之間插一個作者的全畫面 pass。
    - `Hdr`＋`Fxaa`，對 CPU 的參考（線性值、`sqrt` luma），容差照 `FxaaReference`。
    - `Hdr`＋`None`＋MSAA 疊在前一台上（輸出 pass 的除 alpha、編碼、乘回）。

**突變**：門檻 25 → **32**。候選：
- tonemapping 不互換（FXAA 讀到曲線前的光）。
- 輸出 pass 讀場景的畫面，不讀目前的。
- FXAA 排在 tonemapping 之前。
- tonemapping 仍編碼（輸出 pass 再編一次）。
- 輸出 pass 在線性畫面上不編碼。
- 輸出 pass 編碼前不除 alpha（覆蓋率過了曲線）。
- FXAA 在線性畫面上不取 `sqrt`。
- `None` 也跑 tonemapping。
- 第二張每幀都配（沒有 pass 取也配）。
- 目前的畫面沒有每幀重設（留著上一幀的）。

**停止條件（加）**：
- 上面「和 D2 一樣」的像素超出既有容差 → 停下，不改期待值。
- 要改 Kernel 的 System 排序機制才排得出 tonemapping 前後 → 停下回報。

**估時**：加 9～13 h〔估，未量〕（第一稿 8～12 h，多出的是輸出 pass 的線性分支、FXAA 的 luma 分支、`sdl_gpu.hdr` 測試改寫）。D3 合計 35～49 h。

### 3.11 實作後的對照（2026-12-10）

1. **D3-5 改判定的檢證**（主會話轉使用者的決定：A，「照建議，選 A」，HANDOFF `v8-arch-gyo2-1210-render-d3-taa-reference-a`）：

| 項目 | 內容 |
|---|---|
| 改了什麼 | 原判定「靜止的斜邊 16 幀內收斂到 4× MSAA 的 ±8 byte」改成：bytes 與 Hdr 各一案，32 幀每幀每像素對 CPU 參考（`plugins/sdl_gpu/tests/TaaReference.hpp`，照 `taa.wesl` 逐步：中心一個樣本的光柵化、3×3 YCoCg 方差裁切、confidence、bytes／half float 的量化）±2（`[gt-reference]`、`[gt-reference-hdr]`）；另加弱判定：bytes 案最後 8 幀的平均落在 8 個 jitter 的覆蓋率 ±10 內（`[gt-coverage]`）。4× MSAA 的參考拿掉。 |
| 守的性質 | 移植照 Bevy：GPU 上跑的 TAA 就是 Bevy 的那套步驟，jitter 的覆蓋在時間上平均出邊緣的中間值。 |
| 原判定達不到的證據 | 停止時的實測（Metal，`e023c98ba`）：每幀離 4× MSAA 最遠的像素 `1:128 2:128 3:60 4:66 5:48 6:32 7:41 8:49 9:56 10:63 11:46 12:53 13:37 14:22 15:32 16:41 … 30:15 31:25 32:34`。原因在式子本身：對角線像素的 8 個 jitter 只有 3 個在三角形裡（覆蓋率 3/8，≒ 96），4× MSAA 的 4 個樣本有 2 個（≒ 128），兩者的目標值就差 32；bytes 的歷史 confidence 最多 1，混合率固定 1/11，方差裁切讓值每幀擺 ±15 左右，不會停在一個值上。邊緣像素 (3, 3) 的紅照手算 Bevy 的式子是 0、0、68、62、80、96、87…，和 GPU 一致。 |
| 緊的面 | 每幀、每像素、兩種畫面都比；原判定只看第 16 幀的最大差、只有 bytes。 |
| 緩的面 | 不再對「另一種反鋸齒的結果」比；參考和 shader 若錯在同一處（兩邊照同一份 `taa.wesl`），每幀比對抓不到。 |
| 緩的性質誰接著守 | 「時間平均出邊緣的中間值」由弱判定 `[gt-coverage]` 對理論值（jitter 的覆蓋率）守，不經參考；shader 的逐步行為另有突變（`gt-history-not-clipped`、`gt-still-as-moving`、`gt-reset-confidence-one`）確認參考比對抓得到。 |
| 容差的實測 | Lavapipe（docker `gyo-linux`）：bytes 每幀最大差 0、Hdr 1；Metal：bytes 1、Hdr 1。覆蓋率：內側 2.0（Metal、Lavapipe 都是）、四角 8.6（鄰域在邊上被夾住，CPU 參考同樣 8.6），容差取 10。 |

   Hdr 案不做弱判定：Bevy 的重設幀寫 confidence 1/0.015，之後每幀加 10，混合率從第 2 幀起就是下限 0.015，32 幀遠沒到穩態（約要 300 幀）。

2. **偏離第 3.3 節的地方**（實作時對出）：

| 宣告 | 實作 | 理由 | 膠水 |
|---|---|---|---|
| 第 6 點：TAA 寫歷史、設成目前的畫面，不用 MRT | TAA 以 MRT 同時寫另一張畫面與這一幀的歷史（`PassFullscreen::moreTargets`），同 Bevy | 修訂 1（第 3.10 節）把「目前的畫面」做成兩張互換之後，歷史若當目前的畫面，後面的 pass（bloom 加在畫面上、tonemapping 寫另一張）會改到下一幀要讀的歷史；Bevy 用 MRT 正是為此（`taa.wesl` 的兩個輸出） | `moreTargets` 一個欄位，後端的全畫面 pipeline 以格式列表為鍵 |
| 第 3 點：前一幀的 view 由誰留沒寫 | `TaaHistories` 的每台留前一幀沒有 jitter 的 `clipFromWorld`（`CameraTaa::previousClipFromWorld`） | 相機每幀重建；歷史已是每台跨幀的狀態，同一份放 | 一個欄位 |
| 第 8 點：motion 接在 C4 的 prepass shader 上 | Engine 的 motion vertex 階段（`prepass_motion.vert`）配 motion 的 fragment；材質自己的 vertex 階段的 draw 配 `prepass_motion_static*.frag`（寫 0） | 材質的 vertex 階段只輸出 `Mesh3DVarying`，沒有前一幀的位置；Bevy 的材質 prepass 自己寫 motion。作者要材質動的 motion 時是新的 RC（下面 RC-D3-6） | 四支包裝檔 |
| 第 4 點：透視與正交兩支 | 一個式子套在每一行（`JitterProjection`） | Bevy 的兩支是它右手系的兩個特例；同一個式子給 Bevy 的兩個值，也給 GYO 左手系透視同樣的移動（`[taa-jitter-*]`） | 無 |
| （沒寫）bytes 的畫面怎麼混 | 在編碼後的值上混，歷史 `Rgba8Unorm` 的 confidence 最多 1 | Bevy 的 sRGB 視圖讀成線性；GYO 的 bytes 畫面照存的值讀（RD-15），歷史同格式，Bevy 同格式時也一樣夾到 1 | 無 |
| 第 1 點：一個 System 抽 | `ExtractCameraTaa`（camera_render）、`ExtractPreviousMeshes3d`（mesh_render）兩個新 System | 既有的抽取 System 參數已到 Kernel 的 16 個上限 | 兩個 System |
| （沒寫）`world_render` 的依賴 | `world_render` 多依賴 `transform`（讀 `GlobalTransform`） | 前一幀的 transform 要讀 | CMake 一行 |

3. **缺口**：上一幀沒交給 GPU 時，讀的那張是兩幀前畫的，仍有畫面，所以不重設（第 3.3 節第 3 點的「上一幀沒交給 GPU」只在那張從沒畫過時成立）。影響是一幀用舊一點的歷史；**RC-D3-7**：要嚴格照宣告 → 歷史記下寫它的幀號，和收據比。
4. **RC-D3-6**（新）：作者的材質 vertex 階段要有自己的 motion（例如頂點動畫）→ 材質加 motion 的 prepass variant（Bevy 的材質 prepass）。
5. **為了讓突變看得到而加的判定**：`[taa-world-tonemapping-reads]`（tonemapping 讀目前的畫面；沒有 TAA 時目前的就是第一張，看不出來）、`[pp-write-tonemapping-curve]`（tonemapping 照相機的曲線；修訂 1 後 compose 的案沒比參數）；`[ga-over-hdr-curve]`（帶曲線的 Hdr 相機疊在前一台上：修訂 1 後 `None` 不跑 tonemapping，原本的 `[ga-over-hdr]` 只看得到輸出 pass）；`sdl_gpu fxaa` 的 Hdr 案加一條暗的邊（luma 的範圍在門檻下、平方根的在門檻上，只有取平方根才平滑）；TAA 的抽取案的相機加 `Fxaa`，`[taa-world-order]` 多比 FXAA 在 tonemapping 之後（`render_extract: post-processing in its Systems' order` 的作者 System 夾在兩者之間，順序反過來是排程的環，啟動就失敗）；前一幀的案的 mesh 移離原點（在原點時現在的位置就是單位矩陣，和預設的前一幀一樣）。
6. **突變**：新 `tests/common/render/taa_mutations.json` 31 個（門檻 32）：第 3.5 節的候選 16 個、修訂 1 的 9 個、D3-5 的 shader 3 個、另 3 個（TAA 沒寫歷史、沒告訴 shader 是線性的光、`Queue3d` 丟了前一幀的 world）。不加的三個寫在目錄的描述（`Queue2d` jitter：TAA 相機是 3D、`Queue2d` 只畫 2D 的相機，沒有兩者都是的相機；目前的畫面不每幀重設：`ExtractedCamera` 每幀重建；正交用透視的式子：只有一個式子）。D3 與修訂 1 讓既有 29 個突變的 find 對不上：25 個照新的程式改寫，1 個在重複的程式拿掉後恢復，3 個隨被拿掉的機制退役（`aa-sync-tonemapped-not-made`、`aa-hdr-fxaa-tonemaps-target`、`pp-bloom-after-author-post`）。結果見 dev_log。
7. **和 E3 的合併**：E3（#478）先合併；`Mesh3DVarying` 末尾多了 `instanceScale`（`TEXCOORD7`），`MotionVarying::previousWorldPosition` 改成 `TEXCOORD8`；`PassDepth` 兩邊的欄位（motion、`depthCopy`）、`WritesOf` 兩邊的寫都留。E3 的 `sdl_gpu.decals` Hdr 案的夾具改用輸出 pass（修訂 1 之後 tonemapping 不編碼），判定不變。

## 4. 已定：交使用者的四題（2026-12-03，全部 A）

**決定**：使用者 2026-12-03 在 side chat「btw: 一件件來」決定、轉主會話記錄（HANDOFF `v8-arch-gyo2-render-d-q`，gyo2 `c2a6ee8d`）。**原話**：「#420 照建議」。四題都選 A；比過、沒選的選項與理由照下面原樣留著。題目的答案不等於動工前核准。

只列和 Bevy（主參考）不同、或批次表寫明要使用者定的；其他是第 1～3 節的卡片判、可推翻。

1. **Q-D1-1 霧要不要也套到 B1 的 unlit（`UnlitMaterial`、沒有材質的 `Mesh3d`）**。Bevy 沒有對應的東西（Bevy 的每個網格都有材質，霧跟著 `StandardMaterial` 的 `fog_enabled`，unlit 也套，`pbr.wesl:89`）；GYO 多了 B1 的 unlit（為了「今天的畫面不變」照 bytes 算的那條路）。PvP 現在的場景（`BoxModel`、`ArenaMap`）都是沒有材質的 `Mesh3d`。
   - **A（已選）只在 `StandardMaterial` 系列（含 `unlit` 旗標）與作者的遊戲 shader**：B1 的 unlit 完全不動（shader、ABI、像素）。要霧的場景換成 `StandardMaterial{unlit: true}` 或打光的材質。代價：PvP 要霧就要換材質（PvP 卡照模式配置接）。
   - **B（沒選）也套到 B1 的 unlit**：`mesh3d.frag`／`mesh3d_linear.frag` 讀 `GpuView`（宣告 1 個 storage buffer），沒有 `DistanceFog` 時像素不變。代價：bytes 目標上的 unlit 照 bytes 乘，霧要先解碼、混、再編碼（和線性目標上的結果略不同）；B1 的「unlit 不讀 view」那一條要改。
   - 證據：第 1.1 節的霧；B1 的分法在總宣告第 17 節、B4 第 19.3 節第 4 點。
2. **Q-D2-1 不帶 `Hdr` 的相機能不能開 MSAA、FXAA**（決定「相機的畫面」要不要一般化；動 A4 的形狀）。
   - **A（已選）能：一般化**（第 2.3 節第 2 點）：要畫面的相機（Hdr、MSAA、FXAA、之後的 TAA）都有自己的畫面，格式照 `Hdr`；不帶 `Hdr` 的最後由複製或 FXAA pass 放到目標。和 Bevy 一樣「不帶 Hdr 也能 MSAA／FXAA」。代價：改 A4 的 `HdrTargets`、`PhaseTarget`、合成（基盤介面，要主會話排先後）；不帶 Hdr 的 MSAA 相機多一個全畫面複製。
   - **B（沒選）只給帶 `Hdr` 的相機**（Bevy 的 bloom 用 `require(Hdr)` 的那種做法）：A4 的中間圖直接加 sample 數與 FXAA，形狀小改。代價：作者要 AA 就得開 `Hdr`，而開 `Hdr` 會讓 unlit 經過預設曲線 `SomewhatBoringDisplayTransform`（Q-B4-2）、畫面變暗，除非同時設 `Tonemapping::None`；「要 AA」和「要 HDR」綁在一起。
   - 比過、沒列的：不帶 Hdr 的 MSAA 直接 resolve 到目標——resolve 寫整張，會蓋掉前一台相機與 viewport 外的東西，要 Bevy 的 `msaa_writeback` 把目標抄回多重取樣畫面，膠水更多。
3. **Q-D2-2 MSAA 的預設值**（總宣告第 3 節：「MSAA 的預設值在 D2 定」）。
   - **A（已選）沒有元件＝`Off`**：今天的畫面與所有像素測試不變；同 Godot（`msaa_3d` 預設 0，`rendering_server.cpp:3767`）。作者（玩家的畫質設定）自己放 `Msaa`。
   - **B（沒選）預設 `Sample4`**（Bevy，`view/mod.rs:258-259`）：每台 3D 相機預設 4× 平滑。代價：每台 3D 相機都多一張 4× 畫面、4× 深度與一個複製 pass；今天的畫面在邊緣改變，`sdl_gpu.pass3d` 等的期待值要改；SSAO、TAA 在預設下不跑（要作者先關 MSAA，同 Bevy 的使用說明）。
4. **Q-D3-1 D3 的四個衝突點，設計要不要升 xhigh**（批次表：「四個衝突點的設計可提 xhigh，要同意」）。
   - **A（已選）維持 high**：四點裡 (1)(2)(4) 照 `HdrTargets` 的先例（以相機實體為鍵、每幀同步、抽不到就放掉），(3) 照 `TargetUpdate::Once` 的先例，換表照 `TargetTextures`（第 3.3 節第 2、3 點）——都是已經合併、審查過的機制；新的只有「目前的畫面」與 jitter。合併前照常做設計審查（Opus／high）與純粹 Code Review（Fable／high）。
   - **B（沒選）升 xhigh**：D3 的設計在動工前另做一次敵對式檢查（`xhigh-reviewer`，Opus／xhigh），對象是第 3.3 節第 2、3、6 點（寫回的時序、歷史的重設與 RP-3、目前的畫面）。代價：多一次 xhigh 的檢查；記憶裡的原則是 xhigh 只在需要調查時用。

**卡片判、和 Bevy 不同的地方（供知悉，可推翻）**：bloom 每層一張 target、`Rgba16Float`、以 `Premultiplied` 疊回（第 1.3 節第 2 點）；中間圖改 `Linear`（D2，第 0.4 節）；RC-A4-2 從 D1 移到 D3、改成「目前的畫面」（第 0.4 節、第 3.3 節第 6 點）；`DebandDither` 不做；`Fxaa` 沒有 `enabled`；`PassResolve` 是明示的一種 pass（第 2.3 節第 3 點）；MSAA 的相機上 SSAO、TAA 不跑、計數；TAA 的 `reset` 照 Once 寫回、jitter 用每台的計數、只在有 TAA 時抄前一幀；蒙皮的前一幀用 `PreviousSkinPose` 在 CPU 再蒙一次；後處理不另開 Module。

## 5. 本段要改的公開介面與檔案（給主會話排先後）

**＊＝改基盤介面**（不和別批並寫）。

| 檔案／介面 | D1 | D2 | D3 | 其他段可能也碰 |
|---|---|---|---|---|
| `render/.../RenderCommands.hpp`：`BlendMode` | 用 `Premultiplied`（bloom 疊回） | 加 `Premultiplied`（Q-D2R-1 A，審查後） | — | E1 加 `Add`（建議共用一個值，第 0.5 節） |
| `RenderCommands.hpp`：`RenderPass`、`WritesOf`／`ReadsOf`／`TargetOf`／`PassKindName` | — | ＊加 `PassResolve` | — | C4（prepass 的 MRT）、A3 的 pass 名字 |
| `RenderCommands.hpp`：`ViewLighting`、`Pass3D`、`PassDepth` | `ViewLighting` 加霧、grading | — | ＊`PassDepth`（prepass）加 motion 輸出與前一幀的 instance〔待 C4〕 | C1／C2（陰影）、C3（IBL）、C4（prepass） |
| `RenderTextures.hpp`：`RenderTargetDesc`、`RenderTargetFormat` | — | ＊加 `samples` | 加 `Rg16Float` | C4（法線的格式）、F1（壓縮格式、mip） |
| `RenderTargets.hpp/.cpp`：`HdrTargets`、`SyncHdrTargets` | `BloomTargets` | ＊改成「相機的畫面」（`Linear`；深度以（目標、sample 數）為鍵） | `TaaHistories` | C4（prepass 的深度／法線 target） |
| `Compose.hpp/.cpp`：`ComposePasses`、`PhaseTarget`、`TonemappingPass`、`CameraPasses` | tonemapping 參數加 grading | ＊輸出 pass 四種、resolve；審查後 `SurfaceOf` | ＊兩張畫面互換、tonemapping 與 FXAA 變成 `PostProcess` 的 pass、輸出 pass 收成一種並負責編碼（修訂 1，Bevy 型） | C4（prepass 放哪）、E1（粒子放 `Transparent`） |
| `Pipeline2d.hpp`：`ExtractedCamera` | 加霧、grading、bloom | ＊畫面、sample 數 | jitter、歷史 | C 段（陰影的 view） |
| `Drawables.hpp`（元件） | `Bloom`、`DistanceFog`、`ColorGrading` | `Msaa`、`Fxaa` | `TemporalAntiAliasing`、`PreviousGlobalTransform`、`PreviousSkinPose` | C、E 段的元件 |
| `StandardMaterial.hpp/.cpp` | `fogEnabled` | — | — | C 段（陰影的接收旗標等） |
| `TonemappingMethods.h` | 加 `Linear` | — | — | — |
| `ShaderAbi.hpp` | bloom、tonemapping、`GpuView` | `fxaa`、`copy` | `taa`、motion | 各段 |
| `shaders/`：`Lighting.hlsli`、`StandardMaterial*.hlsli`、`standard*.frag`、`Tonemapping.hlsli`、`tonemapping.frag` | 霧、grading | — | — | C1～C4 |
| `shaders/` 新檔 | `Fog.hlsli`、`ColorGrading`（併入 `Tonemapping.hlsli`）、`bloom_downsample.frag`、`bloom_upsample.frag` | `fxaa.frag`、`copy.frag` | `taa.frag`、motion 的 prepass 片段〔待 C4〕 | — |
| `camera_render/src/CameraRenderModule.cpp` | 抽三個元件、bloom 的 System | ＊畫面的同步、`Msaa`／`Fxaa` | 歷史、jitter、TAA 的 System | C4 |
| `mesh_render`（`Queue3d`、`ViewLightingOf`、prepass） | 霧、grading 進 `ViewLighting` | sample 數 | jitter、motion prepass | C1／C2、C4、E3 |
| `world_render` | 登記元件 | 登記元件 | 登記元件；`reset` 寫回、前一幀的抄寫（First／Last 的 System） | C、E 段登記 |
| `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp`、CMake 的 shader 表 | `Premultiplied` 的 pipeline、`GpuView` 的排法 | ＊sample 數（貼圖、pipeline 鍵）、resolve | MRT〔待 C4〕、`Rg16Float` | 全部 |

**先後（主會話排定，2026-12-03）**：D 整段在第 2 波，排在 C1 的基盤改動（`RenderTextures`、`RenderCommands`）之後；D 卡內 **D2 → D1 → D3**。

- **D2 先**：D2 改三處基盤（`RenderPass`、`RenderTargetDesc`、相機的畫面）。D1 的 bloom 讀相機的畫面，D1 先做的話，D2 一般化時要再改一次（主會話的理由）。卡片同意，另有兩個理由：bloom 和 MSAA 同時開時，要讀 resolve 後的畫面，這個順序是 D2 的合成定的；中間圖改 `Linear` 也併進 D2（D2 本來就寫了相機的畫面是 `Linear`），D1 不再碰 `HdrTargets`。照 `split-large-task-integrator-first`，D2 不和 C4（prepass 也動 `PhaseTarget` 與深度）同時寫。
- **D1 其次**：只改加法的介面（`BlendMode` 一個值、`GpuView` 後面的欄位）。`GpuView` 的欄位順序和 C 段先講好：各自加在後面，後合併的接在前一個後面。
- **D3 最後**：等 C4、D2 都合併；D1 也先合併，因為 D3 的「目前的畫面」要把 bloom 的輸入換掉（第 3.3 節第 6 點）。
- 每批動工前先 fetch＋merge `gyo2`（不 rebase、不強推）。卡片沒有理由要排成別的順序。

## 6. RC-D1-2 小宣告：霧的散射照方向光陰影衰減（`v8-arch-gyo2-render-d1-2`；2026-12-10 動工前核准，Q-RC-D1-2-1＝A，使用者「選 A」，HANDOFF `v8-arch-gyo2-1210-rc-d1-2-approve-a`）

Opus／high（上段：ABI——unlit 的 fragment 階段多宣告 view 的貼圖格）。前置：D1（已合併）、C1 的方向光陰影（#417，已合併）、D3（本 PR）。估時 6～9 h。

### 6.1 查到的事

**〔源〕Bevy**（`6a911653f`）：`apply_fog`（`bevy_pbr/src/render/pbr_functions.wesl:865-920`）對每盞方向光的散射乘 `fetch_directional_shadow(i, 片段的世界位置, 視線方向當法線, view_z, frag_coord)`，只在那盞燈開陰影時（`DIRECTIONAL_LIGHT_FLAGS_SHADOWS_ENABLED_BIT`）取樣；法線用 `normalize(-view_to_world)`（表面法線拿不到時的近似，給 normal bias 用）；**不看 mesh 的 `NotShadowReceiver`**（陰影衰減的是燈到相機之間空氣的散射，不是表面的受光）。unlit 的 `StandardMaterial` 也走同一個 `apply_fog`（`pbr.wesl:83-89`），陰影貼圖在 view 的 bind group 裡一直綁著。

**〔源〕GYO**：`Fog.hlsli` 的 `ApplyFog` 已照 Bevy 算散射，沒乘陰影（檔頭寫 RC-D1-2）；`Shadows.hlsli` 的 `DirectionalShadow(view, i, position, normal)` 就是 `fetch_directional_shadow`（C1）；`standard*.frag` 定義 `GYO_VIEW_SHADOWS` 並宣告 view 的貼圖表（`ViewTextures.hlsli`）；`standard_unlit*.frag` 只宣告底色貼圖與 view 的 buffer，**沒有 view 的貼圖**。

### 6.2 前提：誰要解決

Engine 的 `StandardMaterial` shader 與 `Fog.hlsli`（作者 include 的同一份），只有 Engine 改得到；作者的 shader include `Fog.hlsli` 時照自己有沒有宣告陰影拿到同一個行為（RP-1）。

### 6.3 設計（卡片判，一題交主會話）

1. `ApplyFog` 的散射迴圈在 `GYO_VIEW_SHADOWS` 下乘 `DirectionalShadow(view, i, worldPosition, normalize(-viewToWorld))`；沒有陰影的燈（`shadow.y` 為 0）`DirectionalShadow` 本來就回 1，不另判。不看 `receivesShadows`（照 Bevy）。沒定義 `GYO_VIEW_SHADOWS` 的 shader（作者自己的、沒宣告陰影貼圖的）照現在不衰減。
2. **Q-RC-D1-2-1：unlit 也衰減嗎？**（定：A）
   - **A（建議）**：照 Bevy，`standard_unlit*.frag`（含 dither、decal 的變體）也定義 `GYO_VIEW_SHADOWS`，宣告 view 的貼圖表。代價：unlit 的 ABI 多 view 的貼圖格（`ShaderAbi` 的 unlit 資源數、`[gl-abi-resources]` 跟著改、後端綁 view 的貼圖），`sdl_gpu.linkage` 組數不變（只改 fragment 的資源）。理由：同一片霧裡，lit 和 unlit 的物體後面散射一亮一暗，作者看到的是 Engine 的不一致；Bevy 的 unlit 也是這樣。
   - B：只有 lit 衰減，unlit 不動（偏離 Bevy，寫進偏離表）。代價小，unlit 在陰影裡的霧比 lit 亮。
3. CPU 參考 `FogReference.hpp` 加陰影係數（每盞一個，測試給定）。

### 6.4 判定（合併前）

- **D1-2-1**：方向光開陰影、遮擋物把片段和燈隔開時，片段的霧色＝不含那盞燈散射的參考；沒遮擋時＝含散射的參考（逐像素 ±2，Lavapipe）；燈沒開陰影時兩者相同。
- **D1-2-2**：`receivesShadows` 為 false 的 mesh（Bevy 的 `NotShadowReceiver`）也衰減（照 Bevy）。
- **D1-2-3**（A 時）：unlit 同 D1-2-1。
- **D1-2-4**：沒有 `GYO_VIEW_SHADOWS` 的作者 shader 編得過、不衰減（shader 案）。

### 6.5 測試與突變

`sdl_gpu.fog` 加一案（方向光、陰影、一塊遮擋的板子、霧 `directionalLightColour.a > 0`）；突變候選：陰影不乘、乘在霧色而非散射、看 `receivesShadows`、unlit 沒衰減（A 時）、法線用表面法線以外的錯值看不出來的不加（寫原因）。門檻 4～6 個。

### 6.6 DI 與 RC

- RD-24（霧）補「方向光的陰影衰減散射」，拿掉 RC-D1-2；A 時 RD-4 補 unlit 的 view 貼圖。
- RC：無新增。

### 6.7 停止條件

估時 1.5 倍（13.5 h）、或陰影取樣在 unlit 的 ABI 改動波及 C 段以外的 shader 表時停下回報。

### 6.8 實作後的對照（2026-12-10）

1. **照設計做的**：`Fog.hlsli` 在 `GYO_VIEW_SHADOWS` 下 include `ViewTextures.hlsli` 與 `Shadows.hlsli`，散射每盞乘 `DirectionalShadow(view, i, worldPosition, -direction)`（`-direction`＝`normalize(-viewToWorld)`）；`StandardUnlit.hlsli` 定義 `GYO_VIEW_SHADOWS`，unlit 的六支（含 dither、decal、linear）都讀 view 的陰影。lit 的 `StandardMaterial.hlsli` 本來就定義。
2. **ABI**：unlit 多讀 view 貼圖格 0（陰影），格位由 shader 工具照讀到的名字給（底色貼圖之後：t1），後端照 `viewTextures` 的位元綁，**沒有改後端或 `ShaderAbi`**；改的是兩個 ABI 判定的期望值（`[gl-abi-resources]`、`[gd-abi-resources]` 的 unlit）。`sdl_gpu.linkage` 的組數不變（只改 fragment 的資源）。第 6.7 節的停止條件（波及 C 段以外的 shader 表）沒碰到。
3. **判定**：
   - D1-2-1：`sdl_gpu.fog` 新案，一層的陰影貼圖、遮擋板蓋左半：左半＝陰影 0 的參考（`[gf-shadow-taken]`）、右半＝陰影 1 的參考（`[gf-shadow-lit]`）；燈沒開陰影時全畫面＝陰影 1（`[gf-shadow-none]`）。逐像素 ±2，Mac Metal 實測過；Lavapipe 看 L1。
   - D1-2-2：`kInstanceNotShadowReceiver` 的 mesh 左半同樣＝陰影 0（`[gf-shadow-not-receiver]`）。
   - D1-2-3：unlit 同 D1-2-1（`[gf-shadow-unlit]`）。
   - D1-2-4：測試 shader `test_fog_unshadowed`（include `Fog.hlsli`、不定義旗標）編得過、不讀 view 貼圖、只有 view 的 buffer（`sdl_gpu.shader_data` 的 `[gs-fog-unshadowed]`）。「不衰減」由「不讀陰影」推出，不另畫一案。
   - 陰影貼圖的 bias 為 0：陰影只由貼圖決定，光的方向只管散射的對齊（測試的前提，寫在案的註解）。
4. **CPU 參考**：`FogReference.hpp` 的 `Light` 加 `shadow`（預設 1，測試給定），散射乘它。
5. **突變**（`postprocess_mutations.json`，門檻 4～6，加 4 個，Mac Metal 上全部在預期的判定上殺掉）：`pp-fog-shadow-not-taken`、`pp-fog-shadow-at-camera`、`pp-fog-shadowless-light-dark`、`pp-fog-unlit-unshadowed`。不加的與原因寫在目錄的 description：法線（bias 0 時看不出，有 bias 的場景測的是 C1 的 bias）、看 `receivesShadows`（`ApplyFog` 不拿 instance，錯法要多一個參數，不是一行錯；`[gf-shadow-not-receiver]` 守）、錯燈的索引（案只有一盞燈）。
6. **DI**：RD-24 補（拿掉 RC-D1-2）、RD-4 補 unlit 讀 view 的陰影。RC 無新增。

