# 渲染管線 E 段小宣告：效果（`v8-arch-gyo2-render-e`）

2026-12-02。Owner：渲染 E 段的任務卡（GYO2 主會話開，`v8-arch-gyo2-mechanism-cards-1202`）。Opus／high（上段：公開介面＝發射器的元件、`BlendMode::Add`、材質檔的 `blend` 值、`Queue3d` 的輸入；E3 另加材質的 view 繫結）。
**狀態：宣告階段。寫完停下，等使用者在主會話核准後才實作；核准前不寫程式。**

這一頁是[總宣告](render-pipeline-declaration.zh-Hant.md)第 5 節 E1～E3 的小宣告。不寫進總宣告的新一節，是因為 C、D、F 三段同時在寫，四張卡都往總宣告末尾加節會在同一處衝突；寫法照總宣告的 B 段（第 17～20 節）。用詞照總宣告開頭：**卡片判**＝這張卡照命名規範、別家原始碼與已定原則自己判的，可推翻；〔Engine〕／〔作者〕；〔源〕／〔文〕／〔知〕；〔未確認〕＝沒有查到。

**核心一句**（總宣告開頭，每一項拿來對照）：Engine 只給「只有 Engine 做得到」的機制；預設規則可換；遊戲自己的參數、材質、哪個模式開哪些效果是遊戲的資料。E 段的「只有 Engine 做得到」是：**畫面效果的狀態放在渲染 World、不進權威狀態**；**一台相機的 3D draw 只有一個排序者**；**混合方式是後端的 pipeline 狀態**；**材質讀得到這個 view 的深度**。

## E.0 根據與讀的版本

- 工作樹 `gyo2-render-e-f678de`，基底 `origin/gyo2` `0a8c41d2`（A、B 段都已合併：B1 #392、B2 #394、B3 #403、B4）。
- 別家原始碼：Bevy `6a911653f`（本機，0.20.0-dev，2026-11-10）、Godot `94fc09c`（本機，2026-11-23）；SDL 3.4.0 的 `SDL_gpu.h`（主 checkout `build/target/_build/test/_deps/sdl3-src`，`SDL_version.h` 3.4.0）。
- **本機沒有 bevy_hanabi**（Bevy 生態的粒子，總宣告第 3 節「粒子」列）：`~/Code/GitHome` 與 cargo registry 都找不到。這一頁所有 hanabi 的對照都標〔知〕；照開卡的指示不下載，**列在第 E.8 節的清單交主會話**。
- 使用者已定、E 段要對進去的：
  - 粒子在渲染 World 用 CPU 模擬、GPU 版是 RC（RC-RP3）；decal 只做 forward（RC-RP6）——第 11 節的卡片判，使用者沒有推翻（第 12 節末）。
  - Q-B1-1 A（混合、深度、cull、貼圖在材質裡）、Q-B1-2 A（材質是資料，內建材質是產生它的函式）、B1 卡片判「材質是每幀的值、合批比內容」（第 17.10 節）。
  - Q-B4-1 B（`StandardMaterial` 帶 `unlit` 旗標）、U1（不帶 Hdr 的 unlit 不 tonemap）、`TONEMAP_IN_SHADER` 只看目標的 `ColourSpace`（第 19.3 節第 9 點）。
  - RP-2（渲染側只讀來源、不寫回、不進雜湊）、RP-3（GPU 的先後＝`RenderCommands` 的順序；讀的 target 這一幀寫過或明示沿用）、RP-4（2D 的顏色路徑不變）。
  - 批次表 E1 的驗收：「渲染 World 外沒有模擬狀態（Match 不帶）」——粒子是畫面，不能進權威狀態。
  - 測試保護機制、分層只測自己的那一層（`tests-protect-mechanism-by-layer`，2026-12-01）；誤用不加守衛（`no-guards-against-misuse`）。

## E.1 現況（程式，E 段前）與查到的事

### E.1.1 gyo2 的程式

- **混合只有兩種**：`BlendMode{Alpha = 1, Opaque}`（`engine/modules/render/include/engine/render/RenderCommands.hpp:70-75`）。用在 2D（`Draw2D::blend` `:90`、`Sprite::blend`／`Shape2d::blend`，`Drawables.hpp:68,87`）、3D（`Draw3D::blend` `:223`、`Mesh3d::blend` `:231`、`Material3d::blend` `:290`）、全畫面 pass（`PassFullscreen::blend` `:320`）。後端只有一個地方把它變成 blend state：`ColorTarget`（`plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:463-476`）；`Opaque` 不開混合。
- **材質檔的 `blend`** 只收 `"opaque"`、`"alpha"`（`engine/modules/render/src/MaterialLoader.cpp:120-123`；格式說明 `MaterialLoader.hpp:22`）。**既有判定 `[mf-bad-blend]` 把 `"blend": "add"` 當成錯誤**（`tests/common/render/MaterialFileTests.cpp:139`）——E1 要改這一條（第 E.3.5 節的表）。
- **一台相機的 3D pass 由 `Queue3d` 一個函式排**（`engine/modules/render/include/engine/render/Pipeline3d.hpp:210-223`；`src/Pipeline3d.cpp:247-262`）：三組——不透明且測深度（近到遠）、混合且測深度（遠到近）、不測深度（遠到近）；距離是項目原點在 view 空間的 z；同組同值時照來源實體。輸入只有 `Extracted3dItems`（`ExtractMeshes3d` 每幀重建，`engine/modules/mesh_render/src/MeshRenderModule.cpp:70`）。`Queue3dPasses` 把結果放進每台相機的 `Opaque` phase（`MeshRenderModule.cpp:169-181`）。
- **項目與相機無關**：`Extracted3dItem` 只有一個 `world`（`Pipeline3d.hpp:34-53`），沒有「每台相機不同」的幾何或矩陣。2D 的 `Shape2d` 由作者每幀給頂點（`Drawables.hpp:79-89`），3D 沒有對應的東西。
- **Pass3D 自己的頂點**：`MeshGeometry::vertices/indices`，draw 以 `mesh {}` 指它（`RenderCommands.hpp:227-237`）；今天只給 CPU 蒙皮的網格用。
- **渲染 World 讀得到時間**：`boot_logo` 在渲染 World 讀 `WorldTime::RealTime`（`engine/modules/boot_logo/src/BootLogoModule.cpp:67`）；來源 World 的 `VirtualTime{delta, elapsed, scale, paused}`（`engine/modules/world_time/include/engine/world_time/TimeTypes.hpp:75-82`）會跟著暫停與縮放。
- **跨幀的渲染側狀態以來源實體為鍵、來源被替換時整份丟掉**：總宣告第 4.1 節；`RenderImages` 對新 World 的做法。
- **view 的資料**：打光的材質讀 `GpuView`（相機位置與曝光、環境光、光的數目、方向光；`engine/modules/render/shaders/Lighting.hlsli`，storage buffer 接在材質的貼圖之後，`GYO_LIGHTING_VIEW_REGISTER`＝`t[貼圖數]`）。`Mesh3DVarying` 有 uv、實例色、世界位置、世界法線、世界 tangent（`shaders/Mesh3D.hlsli:35-49`）。材質讀不到深度。
- **prepass 只有格子**：`CameraPhase::Prepass`（`Compose.hpp:36-37`）、`Pass3D::depth`（「prepass 寫的深度」，`RenderCommands.hpp:281-284`）、`PassDepth`。沒有 `DepthPrepass` 的元件、沒有人產生 prepass（C4 的事）。**一個 draw 取樣自己的深度時不畫、計數**（`RenderCommands.hpp:284`）。

### E.1.2 Bevy〔源〕

- **混合**：`AlphaMode{Opaque, Mask, Blend, Premultiplied, AlphaToCoverage, Add, Multiply}`（`crates/bevy_material/src/alpha.rs:9-60`；`Add` 的說明 `:47-53`：「黑色沒有效果、alpha 可以調變」）。**`Add` 和 `Premultiplied` 共用一個 pipeline 鍵** `BLEND_PREMULTIPLIED_ALPHA`（`crates/bevy_pbr/src/material.rs:692-697`），差別在 shader：`premultiply_alpha` 在 `ALPHA_MODE_ADD` 時回 `(color.rgb * color.a, 0.0)`（`crates/bevy_pbr/src/render/pbr_functions.wesl:930-952`）。結果：顏色＝src.rgb×src.a＋dst.rgb，**alpha＝dst.a（不變）**。2D 的 `AlphaMode2D` 沒有 `Add`。
- **一個排序者、多個產生者**：`Transparent3d{distance, …}`（`crates/bevy_core_pipeline/src/core_3d/mod.rs:382-384`，以 `distance` 排，`:437`）放在 `ViewSortedRenderPhases<Transparent3d>`，網格材質（`crates/bevy_pbr/src/material.rs:1213`）與其他 plugin 都往同一個 phase 加 item，再一起排。
- **渲染 World 的時間**：`extract_time` 把主 World 的 `Time` 抄進渲染 World（`crates/bevy_render/src/globals.rs:36-38`）——主 World 暫停，渲染 World 讀到的也停。
- **粒子**：核心沒有；生態 bevy_hanabi 是 GPU（compute）模擬，effect 是 asset、由 spawner＋init／update／render modifier 組成，每個 effect 以一個 item 進 `Transparent3d`、billboard 在 vertex shader 做〔知；本機沒有原始碼〕。
- **forward decal**：`ForwardDecalPlugin` 做一個 1×1 的四邊形、從 +Z 轉到 +Y、帶 tangent（`crates/bevy_pbr/src/decal/forward.rs:28-47`）；`ForwardDecal` 是標記元件，`on_add` 時把預設的網格換成那個四邊形（`:62-65`、`:165-173`）；**相機要有 `DepthPrepass`**（`:58`）；材質是 `ExtendedMaterial<StandardMaterial, ForwardDecalMaterialExt>`（`:73`），擴充只有 `depth_fade_factor`（預設 8.0，`:95`、`:154-158`）；pipeline 的深度比較改成 `Always`、加 shader def `FORWARD_DECAL`、不進 prepass、不投影（`:116-151`）。shader：`get_forward_decal_info` 用 prepass 的深度和片段深度的差做視差位移 uv，alpha＝`saturate(1 − 沿法線的距離 × inv_depth_fade_factor)`（`crates/bevy_pbr/src/decal/forward.wesl:23-52`，`:37`、`:49`）。
- **prepass 的深度另存一份給材質取樣**：prepass 畫完後把 view 的深度**複製**到 `prepass_depth_texture`（`crates/bevy_core_pipeline/src/prepass/node.rs:245-253`；貼圖在 `core_3d/mod.rs:830-845`），主 pass 照樣用 view 的深度測試，材質取樣的是那一份複本。
- **clustered decal**：要 bindless（總宣告第 3 節；RC-RP6）。

### E.1.3 Godot〔源〕

- **CPUParticles3D**（`scene/3d/cpu_particles_3d.h:40-160`）：場景節點、CPU 模擬、以 multimesh 畫（一個 draw、每個粒子一個實例，`:113`）。參數：`amount`、`lifetime`、`one_shot`、`explosiveness_ratio`、`randomness_ratio`、`lifetime_randomness`、`local_coords`（預設 false＝世界座標）、`fixed_fps`、`seed`／`use_fixed_seed`（`:137-158`）；發射形狀（`:75-84`）、`Parameter` 表（初速、角速度、加速度、阻尼、角度、大小…，`:52-66`）；每個粒子 `{transform, color, velocity, time, lifetime, seed}`（`:90-106`）。`_particles_process`：發射器的時間在 `[0, lifetime)` 裡循環，粒子 i 在相位 i/amount 重生（`scene/3d/cpu_particles_3d.cpp:759-800`）。畫的順序：`DRAW_ORDER_INDEX`／`LIFETIME`／`VIEW_DEPTH`，`VIEW_DEPTH` 以**一台**相機的軸排（`:1282-1310`）。
- **billboard 在 vertex shader**：`BaseMaterial3D` 的 `BILLBOARD_PARTICLES` 用 `INV_VIEW_MATRIX` 的三軸替換模型矩陣的旋轉、再乘粒子的角度（`scene/resources/material.cpp:1288-1300`）。
- **拖尾**：`GPUParticles3D` 的 `trail_enabled`／`trail_lifetime`（`scene/3d/gpu_particles_3d.h:86-87`）＋`RibbonTrailMesh`／`TubeTrailMesh`（`scene/resources/3d/primitive_meshes.h:417,468`）——Godot 的拖尾是**粒子的**。沒有「跟著一個節點」的拖尾節點。
- **ADD 混合**：`blend_mode_to_blend_attachment` 的 `BLEND_MODE_ADD`：顏色 `SRC_ALPHA, ONE`、alpha `SRC_ALPHA, ONE`（`servers/rendering/renderer_rd/storage_rd/material_storage.cpp:670-678`）——alpha 會加上 src.a²。2D（canvas）也有 `blend_add`（`renderer_canvas_render_rd.cpp:1567`）。
- **Decal**：box 投影、clustered（`scene/3d/decal.h:35-60`：`upper_fade`、`lower_fade`、`normal_fade`、`distance_fade_*`）。

### E.1.4 SDL_GPU 3.4.0〔文〕

- blend state 有 `SDL_GPU_BLENDFACTOR_ONE`／`ZERO`／`SRC_ALPHA`（`SDL_gpu.h` 的 `SDL_GPUBlendFactor`），Add 做得出來（同現在的 `ColorTarget` 寫法）。
- `SDL_CopyGPUTextureToTexture`：「不支援在深度與顏色貼圖之間複製」（`SDL_gpu.h:3901-3921`，`:3906`）——深度到深度的複製沒有被排除，Lavapipe 上能不能做〔未確認，E3 開工時實測〕。

## E.2 段內共通的設計（卡片判）

**例子**（貫穿三批）：PvP 的 Client，子彈打到牆。遊戲在命中點生成一個實體，帶 `ParticleEmitter{oneShot, amount: 24, lifetime: 0.35 s, speed: 4～9 m/s, facing: Velocity}`＋`MeshMaterial3d{UnlitMaterial(spark_D, Linear, BlendMode::Add)}`（火花，E1）；子彈本身帶 `Trail{lifetime: 0.12 s, width: 0.03 m}`＋一張由亮到透明的漸層圖（曳光，E2）；牆上生成一個 `Mesh3d{ForwardDecalModel()}`＋`MeshMaterial3d{ForwardDecalMaterialOf(彈孔的 StandardMaterial)}`（彈孔，E3）。遊戲照 `OneShotDuration(發射器)` 算好時間刪掉火花的實體。每幀：渲染 World 抽發射器與拖尾、用來源的 `VirtualTime` 推進粒子與拖尾的點列（暫停時不動）；每台相機各自把火花排成面向它、沿速度拉長的四邊形，一個發射器一個 draw；曳光排成面向相機的帶；這些 draw 和牆、玻璃的混合 draw 一起由 `Queue3d` 依距離排。Match 只有發射器與拖尾的元件（如果它帶 `world_render`），沒有任何模擬。

1. **新 Module `effect_render`**（同 `sprite_render`、`mesh_render`、`ui_render` 的命名；Bevy 生態是 bevy_hanabi 一個 crate）：渲染 World 的 Module，依賴 `render`、`render_world`、`camera_render`、`mesh_render`（第 3 點的 `Queued3dDraws` 由 `mesh_render` 登記與消耗）。來源 World 需要 `transform`、`world_render`、`world_time`（缺了是 setup 錯誤，同 `mesh_render` 的 R-E4 那一類；代號實作時照 `mesh_render` 的寫法定）。登記在 `config/modules.csv`，default=no。decal 不在這個 Module：它是 `Mesh3d`，走 `mesh_render`（E3）。
2. **元件放 `render`、由 `world_render` 登記**（同 `Mesh3d`；總宣告第 4.1 節「來源側」）：`ParticleEmitter`（E1）、`Trail`（E2）在新的 `engine/modules/render/include/engine/render/Effects.hpp`。它們是作者的資料、`HashValue` 不寫任何東西（同 `Drawables.hpp` 末尾）。名字照 Godot／Bevy 生態的慣用詞，Product 的詞（彈孔、火花、曳光）不進 Engine。
3. **一台相機的 3D draw 只有一個排序者：`Queue3d`**（照 Bevy 的 `ViewSortedRenderPhases<Transparent3d>`：多個產生者往同一個 phase 加 item、一起排，`core_3d/mod.rs:382-437`、`material.rs:1213`）：
   - 新型別 `Queued3dDraw`（`render` 的 `Pipeline3d.hpp`）：一個**已經組好的** draw——`entity`（同距離時的順序）、`origin`（世界座標；距離照 `Queue3d` 現行規則算 view 空間的 z）、`ExtractedMaterial material`、`blend`、`depthTest`、`depthWrite`、`cull`、`mesh`／`indexCount`（retained 網格）或自己的 `vertices`／`indices`（`mesh {}`）、`instances`（`std::vector<Instance3D>`，順序就是畫的順序）。
   - 新 Resource `Queued3dDraws{byCamera}`（渲染 World；`mesh_render` 登記）：每台相機一格，照 `ExtractedCameras` 的順序（同 `CameraPasses::byCamera`）。產生者（`effect_render`）在 `Queue3dPasses` 之前寫自己那台相機的格子；`Queue3dPasses` 把那一格交給 `Queue3d`、用完清空。
   - `Queue3d` 多一個輸入 `std::span<const Queued3dDraw>`：每個 `Queued3dDraw` 照它的 blend 與 depthTest 進同一套三組、和網格項目一起依距離排；**它自己就是一個 draw**，不和別的項目或別的 `Queued3dDraw` 合批；它的材質經 `AddMaterial` 進 pass 的材質表（以內容去重，B1）。沒有任何 `Queued3dDraw` 時，`Queue3d` 的結果和今天逐欄相同。
   - **為什麼不給 `effect_render` 自己一個 pass**：自己一個 pass（放在 `Transparent` phase）就得永遠畫在所有網格的混合 draw 之後——一團火在玻璃後面會畫到玻璃前面。Bevy（hanabi 進 `Transparent3d`〔知〕）與 Godot（粒子是一個 GeometryInstance，和其他半透明物一起排）都不這樣做。只多一種輸入就能照對的順序畫，不做會被上層蓋住（`gyo2-mechanism-not-conservative`）。
   - 這是**改基盤介面**（`Queue3d` 的簽名、`mesh_render` 的 System），第 E.7 節列給主會話排先後。
4. **時間**：模擬讀**來源 World 的 `VirtualTime::delta`**（`ExtractRes<WorldTime::VirtualTime>`；照 Bevy 的 `extract_time`，`globals.rs:36`）——遊戲暫停或慢動作時效果跟著停或慢。不用渲染 World 自己的時間：它不知道遊戲的暫停。
5. **跨幀狀態**：粒子與拖尾的點列放渲染 World 的 Resource（`ParticleStore`、`TrailStore`，`effect_render` 登記），**以來源實體為鍵**；這一幀抽不到的實體（刪掉、拿掉元件）的狀態丟掉；來源 World 被替換（R1b）時整份丟掉（同 `RenderImages`）。不寫回來源、不進雜湊（RP-2）。
6. **每台相機各自組**（第 E.3.3 節 Q-E1-1 A 的做法）：面向相機的四邊形與帶由 `effect_render` 在 CPU 上逐台相機算（實例的矩陣、帶的頂點），放進那台相機的 `Queued3dDraws`。相機的 `RenderLayers` 照物件的規則（沒有＝layer 0）；發射器或拖尾的範圍整個在視錐外時那台相機不排（`MakeFrustum(clipFromWorld)` 對包圍球，同 B4 對點光的做法）。
7. **狀態報告**（告訴外面發生了什麼，`errors-inform-not-prescribe`）：Product buffer 裡的 `EffectRenderStatus`（同 `MeshRenderStatus`）：`ParticlesAlive()`、`TrailPoints()`。不是錯誤，不決定處理。

## E.3 E1 小宣告：粒子與加色混合（`v8-arch-gyo2-render-e1`）

上段（公開介面：`ParticleEmitter`、`BlendMode::Add`、材質檔的 `"blend": "add"`、`Queue3d` 的輸入）。Opus／high；審查 Opus／high；驗證 Opus。前置：B1、A4（已合併）。

### E.3.1 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| 粒子的狀態放渲染 World、Match 不帶、不進雜湊 | **〔Engine〕** | 作者擋不住權威狀態的界線：權威與回滾只看來源 World（RP-2、K.3-6） |
| 一台相機的混合 draw 怎麼和網格一起排 | **〔Engine〕** | 排序在 `Queue3d`，作者伸不進去（第 E.2 節第 3 點） |
| `BlendMode::Add` 的 blend state | **〔Engine〕** | pipeline 由後端建（RD-1、AGENTS §1.4） |
| 粒子怎麼生、怎麼動（形狀、速度、重力、大小、顏色隨時間） | **〔Engine〕給預設、〔作者〕可換或加** | AGENTS §1.1、§1.10；Q-E1-2 |
| 哪裡生、什麼時候生、用什麼材質、哪個模式開粒子 | **〔作者〕** | 遊戲的資料（總宣告第 4.2 節） |

### E.3.2 設計（卡片判；照第 E.8 節 Q-E1-1 A、Q-E1-2 A 寫）

1. **`BlendMode::Add`**（`RenderCommands.hpp`；`ToString` 回 `"Add"`）：顏色＝src.rgb×src.a＋dst.rgb，**alpha＝dst.a**。後端的 `ColorTarget` 一處：顏色 `SRC_ALPHA, ONE, ADD`；alpha `ZERO, ONE, ADD`。
   - **結果照 Bevy、做法照 Godot**：結果和 Bevy 的 `AlphaMode::Add` 一樣（alpha 不變，`pbr_functions.wesl:936-950`），但不靠 shader 把 alpha 寫成 0——gyo2 的材質 shader 不知道自己的混合方式（Q-B1-1 A：混合在材質的狀態裡，shader 與狀態分開），任何 shader（內建 unlit、`StandardMaterial`、遊戲 shader）配上 `Add` 都對。做法同 Godot 的 blend state（`material_storage.cpp:670-678`），alpha 不照 Godot（Godot 加 src.a²：光不該增加覆蓋率，後面的合成會把它當成不透明）。Bevy 讓 `Add` 和 `Premultiplied` 共用 pipeline，是因為它有 `Premultiplied`；gyo2 沒有，不需要。
   - **所有 pass 種類都收**（2D、3D、全畫面）：blend state 只有一處，不另寫「這種 pass 不收 Add」的規則。2D 的 Add 同 Godot canvas 的 `blend_add`（Bevy 2D 沒有）。D1 的 bloom 合成若要加色，用同一個值（第 E.7 節）。
   - **顏色空間**：Hdr 相機的中間圖是線性的 RGBA16F，Add 是物理上的光相加；bytes 的目標上加的是編碼後的值（同 `Alpha` 在 bytes 目標上照 bytes 混合，總宣告第 4.4 節），也會在 255 截住。寫在 `BlendMode::Add` 的註解。
   - **`Queue3d`**：`Add` 不是 `Opaque`，進「混合且測深度」那一組（遠到近）；`depthWrite` 沒給時不寫（現行規則「不透明才寫」，`MeshRenderModule.cpp:111`）。不改分組規則。
   - **材質檔**：`"blend"` 多收 `"add"`（`MaterialLoader.cpp:120-123`、`MaterialLoader.hpp:22`）。**不升檔案版本**：舊檔照讀、意思不變，只多一個值（卡片判；舊的 Engine 讀到新檔會回 `BadMember`，那是「這個 Engine 不認得」的正確回報）。
2. **`ParticleEmitter`**（`Effects.hpp`；Q-E1-2 A：預設規則是 Godot `CPUParticles3D` 的一個子集，名字與預設照 Godot，座標照 gyo2〔+Y 朝上、左手〕）：
   - 發射：`emitting`（true）、`amount`（8；同時活著的上限＝槽數）、`lifetime`（1 s）、`oneShot`（false）、`explosiveness`（0；0＝在一個 lifetime 裡均勻放出，1＝一次放完）、`lifetimeRandomness`（0；壽命乘 1−隨機×它）、`seed`（0＝由來源實體的編號導出）。
   - 形狀：`ParticleShape`＝`Point`／`Sphere{radius}`／`Box{halfExtents}`（Godot 還有球面、環、點列：不放空殼）。生在發射器 `GlobalTransform` 的位置與旋轉之下（形狀跟著轉）。
   - 運動：`direction`（(0, 1, 0)，發射器的局部座標）、`spread`（π/4 rad）、`speed`（`FloatRange{min, max}`，0～0）、`gravity`（(0, −9.8, 0)，世界座標）、`damping`（`FloatRange`，0）、`angle`／`angularVelocity`（`FloatRange`，0；繞面向相機的軸轉）。
   - 外觀：`size`（`FloatRange`，1 m）、`sizeEnd`（1；壽命結束時乘的倍數，中間線性）、`color`／`colorEnd`（`Color8` 白；照 bytes 線性插值，同 Godot 預設在 sRGB 空間插值〔知〕）、`facing`（`Camera`＝面向相機；`Velocity`＝Y 軸沿速度、繞它轉向相機，同 Godot 的 `PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY`＋billboard）、`velocityStretch`（0；`Velocity` 時長度乘 1＋速率×它，Unity 的 stretched billboard〔知〕）。
   - **材質**：同一個實體的 `MeshMaterial3d`（B1 的元件，「這個實體的 3D 東西用什麼材質」；材質檔或作者持有的值都可以，抽取走 `ExtractMaterial`）。沒有時是 `UnlitMaterial({}, Linear, BlendMode::Alpha)`（白色、straight alpha；同 `Sprite` 的預設混合）。要加色就給 `BlendMode::Add` 的材質。實例色＝粒子這一刻的顏色（`Instance3D::color`），內建 unlit 乘上它（B1：顏色是實例的）；HDR 的亮火花用 `StandardMaterialOf({unlit, baseColor > 1})`，不另做粒子材質。
   - **網格**：Engine 的單位四邊形（XY 平面、中心在原點、邊長 1、法線朝 −Z、uv 左上 (0, 0)、帶 tangent），每個 draw 以 pass 自己的頂點給（4 個頂點、6 個索引）。網格粒子（碎片）是 RC-E1-3。
   - **純函式**（`render`，沒有 World 也能跑、能測）：`OneShotDuration(emitter)`＝`lifetime × (2 − explosiveness)`（最後一顆在 `lifetime × (1 − explosiveness)` 生、最多活 `lifetime`）——遊戲用它排刪除的時間（渲染 World 不寫回，所以沒有 Godot 的 `finished` 訊號）；`SpawnPhase(i, amount, explosiveness)`；`StepParticle(particle, emitter, dt)`。
3. **模擬**（`effect_render` 的 `SimulateParticles`，渲染 World 的 Main／Update，在 `QueueEffects` 之前）：
   - 照 Godot 的槽模型（`cpu_particles_3d.cpp:759-800`）：發射器的時間在 `[0, lifetime)` 循環；槽 i 在相位 `i / amount × (1 − explosiveness)` 重生；`oneShot` 只跑第一輪；`emitting` 為 false 時不重生、活著的照常跑完。
   - **決定性**：槽 i 在第 c 輪的亂數種子＝hash(seed 或實體編號, c, i)（Godot 每個粒子帶 `seed`，`:105`）。同樣的 dt 序列得到同樣的粒子——給測試用；它不是權威狀態，不承諾跨平台逐位一致。
   - dt＝來源的 `VirtualTime::delta`（秒）。暫停時是 0：粒子不動、不重生。
   - `amount` 改變時，那個發射器從頭開始（Godot 的 `set_amount` 也重建〔知〕）；其他欄位改變只影響之後生的粒子與之後的運動。
   - 粒子在世界座標（Godot 預設 `local_coords = false`）：發射器移動不帶走已生的粒子。局部座標是 RC-E1-4。
4. **每台相機的排隊**（`effect_render` 的 `QueueEffects`，在 `mesh_render` 的 `Queue3dPasses` 之前，以 `Mount::before` 指名）：
   - 每個發射器、每台看得到它的相機：一個 `Queued3dDraw`，**它的粒子是同一個 draw 的實例**（批次表 E1 的驗收「實例化成一個 draw」；同 Godot 的 multimesh）。
   - 實例的 `world`＝這台相機的 billboard 矩陣（`Camera`：相機的右、上、前三軸×大小，再繞前軸轉粒子的角度——同 Godot `BILLBOARD_PARTICLES` 的式子，`material.cpp:1288-1300`，只是在 CPU 算；`Velocity`：Y＝速度方向、X＝cross(Y, 朝相機的方向)）。
   - 實例的順序：材質是 `Alpha` 時照這台相機的 view z 遠到近（Godot 的 `DRAW_ORDER_VIEW_DEPTH`，但逐台相機，不只一台，`:1293-1310`）；其他（`Add`、`Opaque`）照槽的順序（加色與順序無關，省一次排序）。不給作者選順序的旋鈕（空殼刪掉；要時是 RC-E1-5）。
   - `origin`＝活著的粒子的包圍盒中心；包圍球（加上最大的大小）整個在視錐外時不排。沒有活著的粒子時不排。
5. **Match 不帶**：Match 不帶 `effect_render`（它是渲染 World 的 Module），也就沒有 `ParticleStore`。來源 World 即使有 `ParticleEmitter`（帶 `world_render` 時），那也只是資料，沒有任何 System 讀它；`HashValue` 不寫。

**偏離 Bevy（含生態）的地方、理由與膠水**：

| Bevy（hanabi） | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| GPU compute 模擬〔知〕 | CPU 模擬在渲染 World | RC-RP3（使用者沒有推翻的卡片判） | 無；RC-RP3 |
| effect asset＋init／update／render modifier〔知〕 | 一個元件、Godot `CPUParticles3D` 的參數子集；作者的 System 可在 `SimulateParticles` 之後改 `ParticleStore` | Q-E1-2（交使用者） | 參數表 |
| billboard 在 vertex shader（hanabi〔知〕、Godot `material.cpp:1288`） | CPU 逐台相機算實例矩陣 | Q-E1-1（交使用者） | 每相機每粒子一個矩陣 |
| `AlphaMode::Add` 靠 shader 寫 alpha 0、和 `Premultiplied` 共用 pipeline | blend state 本身是加色、alpha 不變 | 材質 shader 不知道混合方式（Q-B1-1 A）；gyo2 沒有 `Premultiplied` | 無：結果相同 |
| 2D 沒有 `Add` | 2D 也收 | blend state 只有一處；同 Godot canvas | 無 |
| `Transparent3d` phase（item＝draw function＋實體） | `Queue3d` 多收 `Queued3dDraw`（已組好的 draw） | gyo2 的 pass 是資料（RD-1），phase item 就是 draw 的資料 | `Queue3d` 多一個輸入 |
| 刪掉 effect 實體，粒子跟著消失〔知〕 | 同 | — | — |

### E.3.3 判定（合併前）

- **P1**（cpu，`render.data`）：`BlendMode::Add` 的 `ToString`；`ParticleEmitter` 的預設（Godot 的值，座標換成 +Y）；`OneShotDuration`（explosiveness 0、0.5、1）；`SpawnPhase`（槽的相位、explosiveness 1 時全部 0）；`StepParticle`（重力、阻尼、角速度、大小與顏色的插值，解析解）；同一個種子同樣的結果、實體編號不同結果不同。
- **P2**（cpu，`render.data`，材質檔）：`"blend": "add"` 讀成 `BlendMode::Add`（`[mf-add]`）；未知的值（`"multiply"`）照舊 `BadMember`（`[mf-bad-blend]`，改法見第 E.3.4 節的表）。
- **P3**（cpu，`render.pipeline3d`）：`Queue3d` 收 `Queued3dDraw`——混合的照距離插進網格的混合 draw 之間（遠到近、同距離照實體）；不透明的進第一組；不測深度的進第三組；不和網格項目或彼此合批（即使材質與網格相同）；材質以內容併進 pass 的材質表、draw 指對；它的實例照給的順序；沒有 `Queued3dDraw` 時既有案原樣通過。
- **P4**（cpu，新 ctest `effect_render.module`）：
  - 模擬：固定 dt 下活著的數目（`amount`、`lifetime`、`explosiveness`、`oneShot` 跑完歸零）；`emitting` 為 false 時不重生；`VirtualTime` 暫停時不變；`amount` 改變時從頭開始。
  - 狀態的位置：**來源 World 沒有 `ParticleStore`、發射器的值在模擬前後相同**（「渲染 World 外沒有模擬狀態」）；`HashValue(ParticleEmitter)` 不寫；拿掉元件或刪掉實體的那一幀之後，`ParticleStore` 沒有它；來源被替換時整份清空。
  - 排隊：一個發射器、一台相機＝一個 `Queued3dDraw`、實例數＝活著的數目；兩台相機（朝向不同）給的實例矩陣各自面向自己的相機；`Velocity` 的 Y 軸沿速度；`Alpha` 的實例遠到近、`Add` 照槽；layers 沒交集的相機不排；整個在視錐外的不排；`EffectRenderStatus::ParticlesAlive`。
- **P5**（gpu，`sdl_gpu.effects`，Lavapipe；第 5.1 節的驗收「加色混合的像素是和」）：
  - bytes 目標：底色 64、畫 src 128（alpha 255）→ 192；src alpha 128 → 64＋64；alpha 通道仍是底的值；200＋100 截在 255。
  - Hdr 相機（線性中間圖、tonemapping `None`）：兩個重疊的 Add 四邊形的像素＝各自的和（差 ≤ 1）。
  - 每個粒子的位置都有像素、粒子之間沒有（「一個 draw」在 P3、P4 的 cpu 那一側驗：後端沒有 draw 數的計數）。
  - 2D pass 與全畫面 pass 的 Add 各一案（同一個 blend state）。
- **P6**：既有測試照過（`render.*`、`camera.module`、`sdl_gpu.*`、`ui.*`、`object_fps_pvp.*`）；第 E.3.5 節的突變全部 killed；`sdl_gpu.effects`、`sdl_gpu.material` 在本機 Metal 跑一次記 dev_log（不是 CI 的判定，同 B4 的 L8）。

### E.3.4 既有判定的改動（改判定的檢證；五點）

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| `[mf-bad-blend]`（`MaterialFileTests.cpp:139`，輸入 `"blend": "add"` → `BadMember`） | 材質檔的 `blend` 不是認得的值時回 `BadMember`、不猜 | `"add"` 從錯誤變成合法（這就是本批的功能） | 無 | 輸入改成 `"multiply"`（仍不認得）照樣 `BadMember`；新 `[mf-add]` 守「`"add"` 讀成 `Add`」 | 改前改後同一個期待碼；diff 只在輸入字串 |
| 既有 `render.pipeline3d` 呼叫 `Queue3d(...)` 的案（19 處） | 各自的排序、合批、材質表 | 無：多傳一個空的 `Queued3dDraw` 清單 | 無 | P3 的「沒有 `Queued3dDraw` 時原樣」 | 期待值不動；diff 只在呼叫 |

沒有其他既有判定被放寬或刪掉。

### E.3.5 測試與突變

- **測試**：`tests/common/render/RenderTests.cpp`（`render.data`）、`MaterialFileTests.cpp`、`Pipeline3dTests.cpp`（`render.pipeline3d`）；新 `tests/common/render/EffectsTests.cpp`（純函式）；新 `engine/modules/effect_render/tests/`（ctest `effect_render.module`；照 `mesh_render` 的 World 測試寫法）；新 `plugins/sdl_gpu/tests/EffectsTests.cpp`（ctest `sdl_gpu.effects`，標籤 `gpu`）。
- **突變**：新 `tests/common/render/effects_mutations.json`。改的條文：新 RD-18、新 RD-19、render 頁第 2 節的顏色（`Add`），共 3 條，**門檻 15**。預定的 13 個（每個寫出別的抓不到的錯）：`Add` 的 alpha 用 `SRC_ALPHA, ONE`（Godot 式）；`Add` 的顏色不乘 src.a；`ColorTarget` 對 `Add` 不開混合；材質檔把 `"add"` 讀成 `Alpha`；`Queue3d` 把 `Queued3dDraw` 一律放最後（不依距離）；`Queued3dDraw` 和網格項目合批；`Queued3dDraw` 的材質不去重（draw 指錯）；模擬用渲染 World 自己的時間（暫停時仍動）；`oneShot` 不停；槽的相位不乘 `1 − explosiveness`；種子不含輪數（每輪同樣的粒子）；billboard 用固定的世界軸（不看相機）；`Alpha` 的實例不排序。超過 15 時先停下報數量與理由（A4 的先例）。
- **既有突變**（D184）：find 落在本批改的地方的（`Queue3d` 的分組與排序、`ColorTarget`、`MaterialLoader` 的 `blend`）全部重跑——至少 `instancing_mutations.json`、`material_mutations.json`、`phase_mutations.json` 裡 find 在 `Pipeline3d.cpp`、`GPUDevice.cpp` 的 `ColorTarget`、`MaterialLoader.cpp` 的；改寫的 find 記在 dev_log。

### E.3.6 DI 定稿

- **RD-18 效果的狀態在渲染 World**（新）：粒子（與 E2 的拖尾點列）的狀態只在渲染 World，以來源實體為鍵；來源只放發射器與拖尾的值；模擬讀來源的 `VirtualTime`；不寫回、不進雜湊；抽不到的實體的狀態丟掉、來源被替換時整份丟掉。守衛：`effect_render.module`；突變 `effects_mutations.json`。
- **RD-19 一個排序者**（新）：一台相機的 3D draw 由 `Queue3d` 一處排——網格項目與其他 Module 交的 `Queued3dDraw` 照同一套分組與距離；產生者不自己排 pass 的順序、不另開 pass 來繞過。守衛：`render.pipeline3d`。
- **render 頁第 2 節〈顏色〉**（補）：`BlendMode::Add`＝顏色 src.rgb×src.a＋dst.rgb、alpha 不變；所有 pass 種類都收。
- RP-2 由 RD-18 落實到效果。

### E.3.7 RC

- **RC-E1-1**（Q-E1-1 A 的代價）：每台相機在 CPU 算每個粒子的矩陣成為幀時間的主要部分 → billboard 改到 vertex shader（材質的 vertex shader＝RC-B1-2；相機的軸進 vertex 的 uniform），和 RC-RP3（GPU 模擬）一起看。
- **RC-E1-2**（Q-E1-2 A 的代價）：作者要的運動規則超出參數表、靠「在 `SimulateParticles` 之後改 `ParticleStore`」寫起來太繞（多個效果各寫一個 System）→ hanabi 式的 modifier 表。
- **RC-E1-3**：要網格粒子（碎片、彈殼）→ `ParticleEmitter` 加 `ModelRef`＋網格索引（retained 網格經 `RenderModelMeshes`），`facing` 加 `None`。
- **RC-E1-4**：要跟著發射器走的粒子（槍口的火焰）→ `localCoords`（Godot 的 `local_coords`）。
- **RC-E1-5**：`Alpha` 粒子要別的畫序（照壽命）→ Godot 的 `draw_order`。
- **RC-E1-6**：要在畫面上淡出「貼著牆」的粒子（soft particles）→ 用 E3 的 view 深度繫結（第 E.5 節）。
- **RC-E1-7**：要重用同一個發射器再放一次（不重新生成實體）→ 元件加一個重放的計數（渲染 World 看到它變就從頭開始；Godot 的 `restart()`、hanabi 的 reset〔知〕）。

### E.3.8 停止條件

- 實作要改 Kernel、`camera`，或 object_fps_pvp 的遊戲程式 → 停下回報。
- `Queue3d` 收 `Queued3dDraw` 之後，既有 `render.pipeline3d`、`sdl_gpu.pass3d`、`sdl_gpu.material`、`sdl_gpu.lighting` 的期待值要改才能過 → 停下回報，不改期待值。
- 第 E.3.4 節的表以外，有既有判定要放寬或刪掉 → 停下，照五點寫交使用者。
- 突變超過 15 個 → 停下報數量與理由。
- 實作前跟上 gyo2 時，`Queue3d`、`Pass3D`、`ColorTarget` 已被 C、D、F 改成第 E.2 節第 3 點、第 E.3.2 節第 1 點接不上的形狀 → 停下回報。
- 時間超過估計的 1.5 倍（45 h），或單一問題超過 2 小時 → 停下回報（`time-box-and-decision-gate`）。

### E.3.9 不做

GPU 模擬（RC-RP3）；網格粒子、局部座標、畫序的旋鈕、重放（RC-E1-3～7）；粒子的拖尾（第 E.4 節）；粒子的碰撞（清單沒點名）；soft particles（RC-E1-6）；2D 的粒子（2D 用 `Shape2d`，總宣告第 1 節）；`Premultiplied`、`Multiply` 混合（清單沒點名）；PvP 的接法（PvP 卡照模式配置接）。

## E.4 E2 小宣告：拖尾（`v8-arch-gyo2-render-e2`）

下段（照批次表：用 E1 的 `effect_render`、`Queued3dDraws` 與 `Pass3D` 自己的頂點，只加一個元件；沒有新的 pass 種類、不改基盤介面）。Opus／high；審查 Opus／high；驗證 Opus。前置：E1。

### E.4.1 前提

| 項 | 前提 | 理由 |
|---|---|---|
| 點列的歷史放渲染 World、面向每台相機的帶 | **〔Engine〕** | 同 E1（RD-18、RD-19） |
| 寬度、壽命、漸層、材質、哪些東西拖尾 | **〔作者〕** | 遊戲的資料 |

### E.4.2 設計（卡片判）

1. **`Trail`**（`Effects.hpp`；跟著一個實體的拖尾，Unity 的 `TrailRenderer`〔知〕；Godot 與 hanabi 的拖尾是粒子的，見偏離表）：`emitting`（true）、`lifetime`（0.5 s）、`minVertexDistance`（0.1 m，同 Unity 的預設〔知〕）、`width`（0.1 m）、`widthEnd`（壽命結束時的寬度；預設同 `width`）、`color`（`Color8` 白；整條帶的實例色）。材質同 E1：同一個實體的 `MeshMaterial3d`，沒有時是白色 straight alpha 的 unlit。
2. **點列**（`effect_render` 的 `SimulateTrails`；`TrailStore` 以來源實體為鍵）：每幀取實體 `GlobalTransform` 的位置；離最後一個記下的點 ≥ `minVertexDistance` 時記一點（帶時間）；頭端永遠接到這一幀的位置（帶不會落後實體）；比 `lifetime` 舊的點丟掉。時間同 E1（來源的 `VirtualTime`；暫停時不記、不老化）。`emitting` 為 false 時不記新點、舊點照常老化（瞬移、重生前由作者關掉，就不會拉出一條長線）。
3. **面向相機的帶**（`QueueEffects`，逐台相機）：點 k 的方向＝相鄰兩段的平均；側向＝normalize(cross(方向, 相機位置 − 點)) × 寬度(年齡) / 2，兩個頂點；側向的長度是 0（沿著視線看）時沿用前一點的側向，沒有前一點就跳過那一點。頂點的 uv：u＝年齡 / `lifetime`（頭 0、尾 1）、v 是 0／1；法線朝相機；tangent 沿 u。少於兩點不畫。
4. **顏色怎麼沿著帶變**：`Vertex3D` 沒有顏色（B4 的 48 bytes：位置、法線、uv、tangent），**不加**。整條帶的色調是實例色（`Trail::color`），沿帶的漸層與淡出由材質的貼圖照 u 給（作者的漸層圖，頭亮尾透明）；寬度由幾何給。這樣不改頂點格式、不改 ABI（E2 維持下段）。
5. **排隊**：每個拖尾、每台看得到它的相機一個 `Queued3dDraw`：pass 自己的頂點（`mesh {}`）、一個實例（`world` 是單位矩陣、`color` 是 `Trail::color`）；`origin`＝點列的包圍盒中心；視錐與 layers 同 E1。

**偏離**：

| 別家 | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| Godot 的拖尾是粒子的（`trail_enabled`＋`RibbonTrailMesh`，`gpu_particles_3d.h:86-87`）；hanabi 的 ribbon 也是粒子的〔知〕 | 跟著實體的 `Trail` | 批次表 E2「只加一個元件」；PvP 的曳光、刀光跟著的是一個實體 | 無；粒子的拖尾是 RC-E2-1 |
| Unity 的 `TrailRenderer` 有逐頂點的顏色漸層〔知〕 | 色調是實例色、漸層在貼圖 | `Vertex3D` 沒有顏色；不為一個元件改頂點格式 | 作者畫一張漸層圖 |
| Unity 的帶在 CPU 逐相機組〔知〕 | 同 | — | — |

### E.4.3 判定（合併前）

- **T1**（cpu，`render.data`）：帶的純函式——一直線的點列（沿 X、相機在 +Z 方向）給出寬度照年齡插值、側向在 Y 上、法線朝相機；折線的轉角取平均方向；沿視線的點沿用前一點的側向；少於兩點沒有頂點；uv 的 u 從頭 0 到尾 1。
- **T2**（cpu，`effect_render.module`）：移動 ≥ `minVertexDistance` 才記點、頭端跟著實體；比 `lifetime` 舊的丟掉；暫停時不變；`emitting` 為 false 時不記新點、舊點老化到沒有；刪掉實體後 `TrailStore` 沒有它；來源 World 沒有 `TrailStore`；每台相機各一個 `Queued3dDraw`、頂點各自面向自己的相機；`EffectRenderStatus::TrailPoints`。
- **T3**（gpu，`sdl_gpu.effects`；第 5.1 節的驗收「線段沿途的像素」）：一條水平的帶，沿途的像素被畫、帶外（寬度之外）不被畫、尾端的像素照漸層圖變淡。
- **T4**：既有測試照過；第 E.4.4 節的突變 killed。

### E.4.4 測試與突變

- **測試**：`EffectsTests.cpp`（T1）、`effect_render` 的測試（T2）、`plugins/sdl_gpu/tests/EffectsTests.cpp`（T3）。
- **突變**：`effects_mutations.json` 加。改的條文：RD-18（補：拖尾的點列），1 條，**門檻 5**。預定的 5 個：側向不看相機（固定世界軸）；寬度不照年齡插值；舊點不丟；`minVertexDistance` 不看（每幀都記）；頭端不接到這一幀的位置。

### E.4.5 RC、停止條件、不做

- **RC-E2-1**：要粒子的拖尾（每顆火花拖一條）→ 粒子帶自己的點列（Godot 的 `trail_enabled`），共用這一批的帶。
- **RC-E2-2**：作者要逐點的顏色或寬度曲線（不只頭尾兩個值）→ `Trail` 加曲線；要逐頂點顏色時才動 `Vertex3D`（ABI，上段）。
- **RC-E2-3**：實體刪掉後要讓拖尾自己淡完（Unity 的 autodestruct〔知〕）→ `TrailStore` 在實體消失後保留到最後一點老化完。
- 停止條件：要加 pass 種類、改 `Vertex3D` 或 ABI 才做得出來 → 停下回報（那會把 E2 變成上段，照批次表的＊）；其他同第 E.3.8 節；時間超過 18 h（12 h 的 1.5 倍）停下。
- 不做：粒子的拖尾、管狀拖尾（Godot 的 `TubeTrailMesh`）、2D 的拖尾（2D 用 `Shape2d`）。

## E.5 E3 小宣告：forward decal（`v8-arch-gyo2-render-e3`）

上段（公開介面：`ForwardDecalModel`、`ForwardDecalMaterialOf`；ABI＝材質讀 view 深度的繫結、`GpuView` 加 `viewFromClip`、`Mesh3DVarying` 加一欄；資料形式＝`Pass3D` 加 view 深度的 target）。Opus／high；審查 Opus／high；驗證 Opus。前置：B4（已合併）、**C4**（深度 prepass，C 段的卡正在寫宣告；第 E.7 節 X-1）。

### E.5.1 前提

| 項 | 前提 | 理由 |
|---|---|---|
| 材質讀得到這台相機的 prepass 深度（繫結、哪一張、這一幀寫過） | **〔Engine〕** | 繫結由後端做、target 由渲染 World 配（RD-1、RP-3） |
| 深度比較 `Always`、視差與淡出的式子 | **〔Engine〕給預設、〔作者〕可換** | 內建 decal 材質是產生 `Material3d` 的函式（Q-B1-2 A）；遊戲 shader include 同一個函式 |
| decal 的貼圖、大小、放在哪、多久消失 | **〔作者〕** | 遊戲的資料 |

### E.5.2 設計（卡片判）

1. **沒有 `ForwardDecal` 元件**：Bevy 的 `ForwardDecal` 是標記，只做兩件事——`on_add` 把預設網格換成四邊形（`forward.rs:62-65,165-173`）、配 `ExtendedMaterial` 的特化（`:116-151`）。gyo2 沒有 hook 也沒有 `ExtendedMaterial`，材質是資料（Q-B1-2 A），所以兩件都變成 Engine 給的值：
   - `ForwardDecalModel()`（`render`）：回一個作者持有的 `ModelData`（`std::shared_ptr<const Model::ModelData>`，`ModelRef` 的一種）——XZ 平面上 1×1 的四邊形、法線 +Y、uv 左上 (0, 0)、tangent 用 `GenerateTangents`（同 Bevy 的 `with_generated_tangents`，`:37`）。同一個程序共用一份。作者放 `Mesh3d{ForwardDecalModel()}`，大小與方向由 `GlobalTransform` 給。
   - `ForwardDecalMaterialOf(const StandardMaterial&, float depthFadeFactor = 8.0F)`（`render`；預設同 Bevy `:154-158`）：回一個 `Material3d`——shader `{standard_decal.frag, standard_decal_linear.frag}`（`unlit` 時 `{standard_unlit_decal.frag, standard_unlit_decal_linear.frag}`）、貼圖同 `StandardMaterialOf`（base、emissive、orm、normal）、參數＝`StandardMaterialParameters` 後面多一個 lane（`1 / max(depthFadeFactor, 0.001)`，同 Bevy `:109`）、`blend` 照給的材質（通常是 `Alpha`）、**`depthTest = false`**（Bevy 的 `depth_compare = Always`，`:136`）、`depthWrite = false`、`cull` 照給的材質。
2. **`ForwardDecal.hlsli`**（`render/shaders/`；`forward.wesl:23-52` 的移植）：`GetForwardDecalInfo(Mesh3DVarying, inverseDepthFade)` 回 `{世界位置, uv, alpha}`——片段的 view z 與 prepass 深度的 view z 之差、沿 decal 法線的投影給視差位移的 uv、alpha＝`saturate(1 − 沿法線的距離 × inverseDepthFade)`。四個內建 decal shader 與遊戲 shader 都 include 它（RP-1：作者用同一個機制寫自己的 decal）。
3. **材質讀 view 深度的繫結**（RD-20，新；ABI 寫在 `ShaderAbi.hpp`）：
   - 材質的 fragment shader 宣告的 sampler 數＝**`textures` 的數目，或再多 1**；多 1 時，後端在 slot `textures.size()` 綁這個 pass 的 view 深度（第 4 點）。打光的 storage buffer 跟著往後一格（`GYO_LIGHTING_VIEW_REGISTER`＝`t[貼圖數 + 1]`；暫存器本來就由 shader 定義，`Lighting.hlsli` 不改規則）。今天的規則是「sampler 數＝貼圖數」，多 1 原本是 Programmer Error，所以新規則沒有歧義。
   - 宣告了要 view 深度、但這個 pass 沒有（相機沒開 prepass）：**那個 draw 跳過、計 `skippedDraws`、`lastRefusal` 寫原因**——是作者的相機設定，不是程式錯誤（同 B1「沒有那種 variant」的處理）。
   - **和 C 段的陰影一起定**：C1、C2 的陰影貼圖也會是「Engine 給打光材質的 sampler」。兩段要用同一張「view 的貼圖」表（Bevy 的 `mesh_view_bindings` 一組），不各自往後接。E3 在 C 之後合併，照 C 定下的表接 view 深度（第 E.7 節 X-2）；這一節寫的是 C 沒有定表時 E3 的做法。
4. **哪一張深度**：`Pass3D` 多一欄 `viewDepth`（`std::optional<TextureId>`）＝這台相機**可取樣的** prepass 深度；`ReadsOf(Pass3D)` 有它時算「讀」（RP-3：它必須這一幀被寫過——由 prepass 之後的複製寫）。`Queue3dPasses` 從相機抽出的值填它（`ExtractedCamera` 多一欄，值由 C4 的 prepass 給）。
   - **不能直接取樣 `Pass3D::depth`**：主 pass 把它當深度目標，取樣自己的深度的 draw 不畫（`RenderCommands.hpp:284`），SDL_GPU 也沒有「唯讀的深度目標」。Bevy 的做法是 prepass 之後把深度**複製**一份給材質取樣（`prepass/node.rs:245-253`）。這一份由誰做是第 E.7 節 X-1：建議 C4 照 Bevy 做（prepass 是 C4 的）；C4 不做時，E3 加一種複製的 pass（`RenderPass` 多一種，改基盤介面，估時加 4～6 h）。SDL 的深度到深度的複製在 Lavapipe 上〔未確認〕，開工時先實測；做不到時停下回報。
5. **view 的資料**：`GpuView`（`Lighting.hlsli`）與 `ViewLighting`（`RenderCommands.hpp`）**在最後**加 `viewFromClip`（`Matrix4`）——prepass 深度轉 view z 要投影的反矩陣（Bevy 的 `depth_ndc_to_view_z` 用 view uniform 的投影，`forward.wesl:36-37`）。加在 `directional[]` 之後，既有欄位的 offset 不變；遊戲 shader 重編就好（RD-4：兩邊一起改）。不打光的 decal（`unlit`）只宣告第一個 storage buffer（B4 的「1 個＝只讀表頭」已允許）。
6. **`Mesh3DVarying` 最後加 `instanceScale`**（float3，實例 `world` 三個軸的長度；`mesh3d.vert` 為所有材質算，沒用的被 DXC 剝掉）：視差要把 tangent 除以 decal 的世界大小（Bevy `forward.wesl:24-26` 從 `world_from_local` 取）。接在最後，既有欄位不動（同 B4 加三欄的做法）。
7. **四個內建 shader**（`render/shaders/`，照 B1 的路嵌進 `sdl_gpu`）：`standard_decal.frag`（bytes 目標，在 shader 裡 tonemap＋編碼，`TONEMAP_IN_SHADER`）、`standard_decal_linear.frag`（線性目標）、`standard_unlit_decal.frag`、`standard_unlit_decal_linear.frag`（U1：不 tonemap）。各自先呼叫 `GetForwardDecalInfo`，再用改過的 uv 與世界位置跑 `StandardMaterial` 的式子，最後的 alpha 乘上淡出（Bevy 的 `FORWARD_DECAL` 分支）。法線用 decal 四邊形自己的（同 Bevy；不讀 normal prepass）。
8. **排序**：`depthTest = false` 的 draw 在 `Queue3d` 的第三組（不測深度、遠到近），畫在所有混合 draw 之後。Bevy 的 decal 在 `Transparent3d` 裡和半透明物一起依距離排。差別只在「decal 前面有玻璃」時 decal 會畫到玻璃上（RC-E3-2）；不為它改分組規則。

**批次表驗收的讀法**（卡片判）：批次表寫「牆上的 decal 只改盒子內、表面上的像素；邊緣照深度淡出」。Bevy 的 `ForwardDecal` 不是 box 投影（那是 Godot 的 `Decal`、URP 的 Decal Projector），是一片四邊形加上沿法線的深度淡出：影響的範圍是「四邊形的投影 × 法線方向 `depthFadeFactor` 的厚度」，就是一個盒子。判定照這個讀法寫（第 E.5.3 節 D4）。

**偏離 Bevy 的地方**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| `ForwardDecal` 標記元件＋`on_add` 換網格 | `ForwardDecalModel()` 由作者放進 `Mesh3d` | gyo2 沒有元件 hook；材質與網格是資料（Q-B1-2 A） | 作者多寫一個參數 |
| `ExtendedMaterial<StandardMaterial, ForwardDecalMaterialExt>`＋shader def | `ForwardDecalMaterialOf` 產生離線編好的 decal variant | 沒有 `ExtendedMaterial`；shader 離線編（第 4.6 節） | 四個 shader 檔 |
| view 繫結一組裡有 `prepass_depth` | 材質的 sampler 多 1＝讀 view 深度 | SDL_GPU 沒有 bind group（`SDL_gpu.h:294-297`） | 一條接受規則 |
| decal 在 `Transparent3d` 依距離排 | 第三組（不測深度） | `Queue3d` 的分組規則不為它改 | 無；RC-E3-2 |

### E.5.3 判定（合併前）

- **D1**（cpu，`render.data`）：`ForwardDecalModel` 的形狀（4 頂點、2 三角形、XZ 平面、法線 +Y、uv、tangent 沿 +X、w 的符號）；`ForwardDecalMaterialOf` 的形狀（shader 名字兩對、貼圖與格式同 `StandardMaterialOf`、參數多一個 lane＝`1 / max(f, 0.001)`、`depthTest` false、`depthWrite` false）；`ReadsOf(Pass3D)` 有 `viewDepth` 時含它；`ShaderAbi` 的 sampler 接受規則（貼圖數、貼圖數＋1、其他是錯）。
- **D2**（shader，`sdl_gpu.shaders`）：四個 decal shader 嵌進去、資源數和 ABI 一致（sampler 5＝4 張貼圖＋view 深度；storage buffer 2，unlit 1）。
- **D3**（cpu，`render.pipeline3d`／`render.extract`）：`Queue3dPasses` 把相機的可取樣 prepass 深度填進 `Pass3D::viewDepth`；沒有 prepass 的相機是 nullopt。
- **D4**（gpu，`sdl_gpu.decals`，Lavapipe；第 5.1 節的驗收）：開 prepass 的相機、一面牆（不透明）與一片穿過牆面的 decal：**四邊形投影內、牆面上的像素變成 decal 的顏色**；四邊形外的牆不變；離牆面超過淡出距離的那一側不變（「盒子內、表面上」）；在淡出距離裡，離牆面越遠越淡（三個取樣點單調）；沒開 prepass 的相機上 decal 不畫、計一次。`unlit` 與打光的 decal 各一案；Hdr 相機的線性 variant 和 bytes 的差 ≤ 2（同 B4 的容許）。
- **D5**：既有測試照過（特別是 `sdl_gpu.lighting`、`sdl_gpu.material`：`GpuView` 與 `Mesh3DVarying` 變長之後像素不變）；第 E.5.4 節的突變 killed；本機 Metal 跑一次 `sdl_gpu.decals` 記 dev_log。

**既有判定的改動**：`[rd-abi-*]`（`Vertex3D`、`GpuView` 的 offset 與 stride 那一類）裡 `GpuView` 的大小會變——守的性質（C++ 與 HLSL 的佈局一致）不變、期待值照新佈局改，另有 `sdl_gpu.lighting` 的像素守著「既有欄位的 offset 不變」；照五點的表在實作時補進 dev_log，若有別的判定要放寬則照第 E.5.6 節停下。

### E.5.4 測試與突變

- **測試**：`RenderTests.cpp`（D1）、`SDLGPUTests.cpp`（D2）、`Pipeline3dTests.cpp`／`PipelineWorldTests.cpp`（D3）、新 `plugins/sdl_gpu/tests/DecalTests.cpp`（D4，ctest `sdl_gpu.decals`，標籤 `gpu`）。
- **突變**：新 `tests/common/render/decal_mutations.json`。改的條文：新 RD-20、RD-4（補），2 條，**門檻 10**。預定的 8 個：view 深度綁在 slot 0（不是貼圖數）；沒有 view 深度時仍畫（不跳過、不計數）；`ReadsOf` 不含 `viewDepth`；淡出不乘（alpha 恆 1）；淡出的係數不取倒數；`depthTest` 留 true（牆後的半片不畫）；`viewFromClip` 用 `clipFromView`（view z 錯）；視差不除 `instanceScale`。

### E.5.5 DI 定稿

- **RD-20 材質讀 view 深度**（新）：材質的 fragment shader 多宣告一個 sampler（在材質的貼圖之後）時，後端綁這個 pass 的可取樣 prepass 深度（`Pass3D::viewDepth`）；pass 沒有時那個 draw 跳過、計數；`viewDepth` 算 pass 讀的 target（RP-3）。C 段定了 view 貼圖表時照那張表（第 E.7 節 X-2）。守衛：`render.data`、`sdl_gpu.decals`；突變 `decal_mutations.json`。
- **RD-4**（補）：`GpuView` 最後的 `viewFromClip`；`Mesh3DVarying` 最後的 `instanceScale`；decal 材質的參數最後一個 lane；`ForwardDecal.hlsli`。

### E.5.6 RC、停止條件、不做

- **RC-E3-1**：大量 decal（每顆子彈一個）的 draw 數成為主要成本 → clustered decal（RC-RP6；要 bindless）或 decal atlas＋實例化。
- **RC-E3-2**：decal 前面常有玻璃、水面（畫到玻璃上看得出來）→ `Queue3d` 給「不測深度但照混合組排」的 draw 一個分組規則。
- **RC-E3-3**：decal 要貼合曲面的法線（現在用四邊形自己的法線）→ 讀 normal prepass（C4 有的話）。
- 停止條件：X-1 沒有結論（C4 不給可取樣的深度、E3 又不能加複製的 pass）→ 停下回報；Lavapipe 上深度複製做不到 → 停下報實測；`sdl_gpu.lighting`、`sdl_gpu.material` 的像素期待值要改 → 停下；突變超過 10 → 停下；時間超過估計的 1.5 倍（33 h；若 X-1 落到 E3，42 h）或單一問題超過 2 小時 → 停下。
- 不做：box 投影的 decal（Godot 式）、clustered decal（RC-RP6）、decal 的動畫、2D 的 decal、decal 的生命週期管理（作者刪實體）。

## E.6 估時、模型與檔位

| 批 | 段別（根據） | 實作者／審查者／驗證者（模型／檔位） | 前置 | 估（粗估、未量） |
|---|---|---|---|---|
| E1 render-particles | 上段（公開介面：`ParticleEmitter`、`BlendMode::Add`、材質檔的值、`Queue3d` 的輸入） | Opus／high、Opus／high、Opus | B1、A4（已合併） | 22～30 h（總宣告 18～26 h；多了 `Queue3d` 的合併與 2D／全畫面的 Add） |
| E2 render-trails | 下段（只加 `Trail`；用 E1 的機制） | Opus／high、Opus／high、Opus | E1 | 8～12 h |
| E3 render-decals | 上段（公開介面、ABI、`Pass3D` 的欄位） | Opus／high、Opus／high、Opus | B4、C4（＋X-1、X-2） | 14～22 h（＋4～6 h 若 X-1 落到 E3） |

合計 44～64 h（＋4～6 h）。純粹 Code Review（Fable／high）由主會話照規則排；每批合併前照批次表〈每批的設計審查〉審查。PR：E 段一條線、一個 PR，段內各批各自 commit（開卡的指示）。

## E.7 和 C、D、F 會碰到的地方（主會話排先後）

**改基盤介面的**（`split-large-task-integrator-first`：不和別批並寫）：

| 檔案／介面 | E 段的改動 | 可能同時碰的段 | 建議 |
|---|---|---|---|
| `Pipeline3d.hpp`／`src/Pipeline3d.cpp` 的 `Queue3d`（簽名、分組） | E1 多一個 `Queued3dDraw` 輸入 | C4（prepass 的 draw 從同一批項目來）、D2（MSAA 的 sample 數）、F2（`VisibilityRange` 的漸變） | E1 只加輸入、不動分組與合批；誰先合併，後面的照新簽名接 |
| `engine/modules/mesh_render/src/MeshRenderModule.cpp` 的 `Queue3dPasses` | E1 傳 `Queued3dDraws`；E3 填 `viewDepth` | C4（排 prepass）、D2 | 同上 |
| `RenderCommands.hpp`：`BlendMode`、`Pass3D`、`ViewLighting`、`ReadsOf` | E1 加 `Add`；E3 加 `Pass3D::viewDepth`、`ViewLighting::viewFromClip` | C1／C2（陰影進 `ViewLighting` 或 `Pass3D`）、D2（sample 數）、D3（motion vector） | `Add` 小、可先合；E3 在 C 之後 |
| `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp`：`ColorTarget`、材質的繫結 | E1 的 Add；E3 綁 view 深度 | C1／C2（綁陰影貼圖）、D1（bloom 的混合）、D2 | X-2 |
| `ShaderAbi.hpp`、`Lighting.hlsli`、`Mesh3D.hlsli`、`mesh3d.vert.hlsl` | E3 的 sampler 規則、`GpuView` 末尾、`Mesh3DVarying` 末尾 | C1／C2（陰影的 ABI）、D3（motion vector 的 varying）、F2（dither） | 都是「接在最後」的改法；後合併的照順序接 |
| `MaterialLoader.cpp`／`.hpp` | E1 的 `"add"` | F1（貼圖的 `format` 多壓縮格式） | 不同欄位，衝突小 |

**協調點**（交主會話；不是使用者的選擇題，除非兩張卡談不攏）：

- **X-1 可取樣的 prepass 深度由誰做**：E3 的 decal 要在主 pass 裡取樣 prepass 的深度，主 pass 又把那張當深度目標。Bevy 由 prepass 之後複製一份（`prepass/node.rs:245-253`）。**建議 C4 照 Bevy 做**（prepass 是 C4 的，SSAO 若在主 pass 之後取樣也會要它），並在 `ExtractedCamera`（或等價處）給出那張的 id；C4 不做時，E3 加一種複製的 pass（`RenderPass` 多一種，改基盤介面）。
- **X-2 Engine 給材質的 sampler 表**：C1／C2 的陰影貼圖與 E3 的 view 深度都是「Engine 接在材質貼圖之後的 sampler」。建議 C 段定一張 view 貼圖的表（順序、宣告與否的判法；Bevy 的 `mesh_view_bindings`），E3 照表接，不各自往後接。
- **X-3 D1 的 bloom 要不要用 `BlendMode::Add`**：E1 的 `Add` 所有 pass 種類都收。Bevy 的 bloom 合成用的混合〔未確認：沒讀 `bevy_post_process/src/bloom/`〕；D 段若要常數係數的混合，那是另一個值，不改 `Add` 的意思。
- 共享筆記：`gyo2-render-e-coordination.zh-Hant.md`（這組會話的共享筆記資料夾）。

## E.8 交使用者的選項

只列和 Bevy（主參考，含生態的 hanabi）不同、要你定的兩題；第 E.3.2、E.4.2、E.5.2 節表裡其他的偏離是卡片判，可推翻。hanabi 本機沒有原始碼，兩題的 hanabi 那一欄都是〔知〕。

1. **Q-E1-1 粒子面向相機在哪裡算**：
   - **A（建議）**：CPU，逐台相機算每個粒子的矩陣（`Instance3D::world`），放進那台相機的 draw。理由：不改材質（沒有材質的 vertex shader）、不改 vertex 的 uniform 與實例格式（`Instance3D`、IN-1 不動）；E2 的帶本來就要逐相機在 CPU 組（批次表），兩批同一條路；`Alpha` 粒子的遠到近本來就要逐相機在 CPU 排。代價：每相機每粒子一個矩陣（PvP 的火花、煙是幾百到幾千顆；成為主要成本時 RC-E1-1）。
   - **B**：照 Godot（`BILLBOARD_PARTICLES`，`material.cpp:1288-1300`）與 hanabi〔知〕在 vertex shader 做：實例只帶位置、大小、角度，相機的軸由 vertex 的 uniform 給。GPU 多的粒子也便宜、和之後的 GPU 模擬（RC-RP3）接得上；代價：要先做材質的 vertex shader（RC-B1-2：`Material3d`、pipeline 的鍵、ABI）、3D 的 vertex uniform 加相機的軸、E2 的帶也要一支 vertex shader——E1 估時加約 8～12 h，而且改的是 B1 的基盤。
2. **Q-E1-2 粒子怎麼動（預設規則的形狀）**：
   - **A（建議）**：一個元件、Godot `CPUParticles3D` 的參數子集（第 E.3.2 節第 2 點：形狀、方向與擴散、速度、重力、阻尼、角度、大小與顏色的頭尾值、朝向）。規則要多的作者，在 Engine 的 `SimulateParticles` 之後放自己的 System 改 `ParticleStore`（公開的 Resource）。理由：火花、煙、塵土這類用一張參數表就夠；資料檔與模式配置直接寫值；程式最少。代價：參數表以外的運動要寫 System（RC-E1-2）。
   - **B**：照 hanabi〔知〕：發射器帶一串 modifier（生成時的、每幀的、畫的時候的），Engine 照順序執行。可以組合、不用寫 System；代價：modifier 的種類與資料格式是一套新的公開介面，要先定一批 modifier 才有用，E1 估時加約 8～12 h；hanabi 的實作沒讀過（本機沒有），照記憶設計容易做歪。
   - **C**：Engine 不給預設規則，只給槽、時間、種子與排隊；怎麼動全由作者的 System 寫。最小；代價：每個遊戲都要自己寫一遍火花（違反 AGENTS §1.10「預設要方便」）。

**卡片判、和別家不同的（供知悉，可推翻）**：

1. `BlendMode::Add` 的結果照 Bevy（alpha 不變）、做法照 Godot（blend state，不靠 shader 寫 alpha 0），所有 pass 種類都收（Bevy 2D 沒有 Add）。
2. 一台相機的 3D draw 只有 `Queue3d` 一個排序者，效果以 `Queued3dDraw` 交給它（同 Bevy 的 `Transparent3d` 多產生者；不另開 pass）。
3. 拖尾跟著實體（Unity 的 `TrailRenderer` 式），不是粒子的（Godot、hanabi）；沿帶的顏色在貼圖、不加頂點顏色。
4. decal 沒有 `ForwardDecal` 元件：Engine 給 `ForwardDecalModel()` 與 `ForwardDecalMaterialOf()` 兩個值（Bevy 是標記元件＋`ExtendedMaterial`）。
5. decal 在 `Queue3d` 的第三組（不測深度），不在混合組依距離排（RC-E3-2）。
6. 批次表 E3 的「盒子」讀成「四邊形 × 淡出厚度」（Bevy 的 forward decal 不是 box 投影）。
7. 材質檔的 `"add"` 不升版本。

**交主會話的清單**（照開卡的指示，不下載）：

- bevy_hanabi（粒子；Bevy 生態）本機沒有。Q-E1-1、Q-E1-2 的 hanabi 欄、第 E.1.2 節的 hanabi 描述都是〔知〕。要查證時由主會話決定要不要抓（版本對 Bevy 0.20 的那一支）。
- 其他沒讀的：Bevy 的 bloom 合成的混合（X-3）；Unity 的 `TrailRenderer`、stretched billboard（閉源，〔知〕）。
