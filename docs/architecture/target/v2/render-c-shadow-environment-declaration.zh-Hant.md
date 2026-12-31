<!-- batch: old-architecture-target-v2 -->
# C 段小宣告：陰影與環境（`v8-arch-gyo2-render-c`）

2026-12-02。Owner：渲染 C 段的任務卡（GYO2 主會話開，HANDOFF `v8-arch-gyo2-mechanism-cards-1202`）。模型／檔位 Opus／high（上段：公開介面＝光的陰影欄位、`Skybox`、`EnvironmentMapLight`、prepass 與 SSAO 的元件；資料形式＝render target 的層與形狀、`PassDepth` 的層、`Instance3D` 的旗標、view 的貼圖 ABI、立方體貼圖與工具的輸出）。

**狀態：宣告階段。寫完停下，等使用者在主會話核准後才實作。** 第 6 節的兩題已定（2026-12-02，都選 A）。**2026-12-03 使用者核准**（「#415 #416 #417 #418 #419 #420 核准」，以 head `6e6a5bf07` 為準；HANDOFF `v8-arch-gyo2-approve-415-420`），動工先後照第 7 節（主會話排）。 四批（C1 render-shadow-csm、C2 render-shadow-point-spot、C3 render-sky-ibl、C4 render-ssao）同一條線、一個 PR、段內各批各自 commit（總宣告第 5.1 節）。

**為什麼開分頁**：D（後處理）、E（效果）、F（效能）三張卡同時在寫宣告，若都接在總宣告檔尾，節號（第 21 節）和同一段文字會互撞。C 段放這一頁，總宣告第 5 節的樹在 C 那一列加一個指向這頁的連結。寫法照總宣告第 17～20 節（B 段）。

**用詞**：同總宣告開頭（卡片判、〔Engine〕〔作者〕、〔源〕〔文〕〔知〕〔未確認〕）。**基盤**＝改到 A1、A2、B1、B4 定下的公開介面（`RenderTextures`、`RenderCommands` 的 pass 種類、`ShaderAbi.hpp` 的材質／光的 ABI、`Instance3D`），D、E、F 可能也要改；實作的先後由主會話在核准時排（`split-large-task-integrator-first`）。

## 0. 根據、讀的版本、已定的事

- 讀的版本：gyo2 `984037b8a`（A1–A4、B1–B4 已合併；B3 是 #403，12-02 合併）；Bevy `6a911653f`（本機 `~/Code/GitHome/bevy`，0.20.0-dev）；Godot `94fc09c`（本機）；SDL 3.4.0 的 `SDL_gpu.h`（主 checkout 建置目錄的 `_deps/sdl3-src`）。
- 總宣告：第 2 節（清單：陰影＝cascaded shadow map、點光 cube shadow；環境＝skybox、IBL、AO（SSAO））、第 3 節「陰影」「環境」兩列、第 4.1 節（陰影貼圖以光的來源實體為鍵、在渲染 World）、第 4.2 節（IBL 的預先濾波由工具烘）、第 5.1 節 C1–C4 列（根據、前置、驗收、估時）。
- **使用者已定、這一段要對進去的**：清單照原樣全做（`-render-pipeline-scope`）；Q2 照現在的 Bevy（沒有 graph 物件、不自動重排與 aliasing）；RP-3（讀的 target 這一幀寫過或明示沿用）；Q3 PBR 是預設（`StandardMaterial`）；RC-RP2 的卡片判（不分 cluster、每個 view 點光＋聚光 256、方向光 10）；光的單位與 `Exposure` 照 Bevy；Q-B4-4 A（slot 0＝`GpuView`）；U1（unlit 不 tonemap）；Linux 只經 docker（使用者 12-02）；**Q-C3-1 A、Q-C4-1 A**（本頁第 6 節，使用者 12-02「#417 照建議」）。
- **Bevy 為主參考**：偏離的地方在各批的表裡寫衝突點與膠水。Godot 當對照。

**機器學到的事的出處**：Bevy 與 Godot 的源碼由兩個子 Agent（Explore、Opus／high）讀、附行號；本卡抽查了其中十幾處（`cascade.rs:41-56,136-158`、`directional_light.rs:150-168`、`light.rs:236-244,1524-1540`、`shadows.wesl:186-192`、`lib.rs:291-306`、`ssao/mod.rs:84-88,111-116`、`generate.rs:49-60`、`probe.rs:263-270`、`main_opaque_pass_3d_node.rs:99-110`、`pbr_fragment.wesl:540-549`、`prepass/mod.rs:59`、`environment_map.rs:22-31`），都對得上。沒抽查的仍標〔源〕（子 Agent 讀過），實作時照行號重讀。

## 1. C 段共通

### 1.1 現況（程式，C 段前）

- **深度只寫的 pass 有、層沒有**：`PassDepth{target, clearDepth, draws}`（`engine/modules/render/include/engine/render/RenderCommands.hpp:325-331`）只寫一張 2D 的 Depth target；`MeshGeometry` 有 `viewport`、`clipFromWorld`（`:227-238`）。A2 的註解已預留「點光與聚光的陰影是不屬於相機的 view，放 `CameraPasses::beforeCameras`」（`Compose.hpp:4-17`、`:72-78`）。
- **render target 只有 2D、一層、沒有 mip**：`RenderTargetDesc{size, format, filter}`（`RenderTextures.hpp:128-137`），格式 `Rgba8Unorm`／`Depth`／`Rgba16Float`（`:58-80`）；後端一律 `SDL_GPU_TEXTURETYPE_2D`、`layer_count_or_depth = 1`（`plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:687-692,730-740`）。從像素建的貼圖（`TextureDesc`）只有 RGBA8 兩種格式、沒有層與 mip（`RenderTextures.hpp:47-56,97-106`）；`Image::ImageData` 只有 RGBA8（`engine/modules/image/include/engine/image/ImageData.hpp:51-57`）。
- **取樣器只有兩個**：linear、nearest，都不比較（`GPUDevice.cpp:286-295`）。
- **光的 ABI**（B4）：材質的貼圖在 `t[0..n)`、光的兩個 storage buffer 在 `t[n]`、`t[n+1]`（space2）（`ShaderAbi.hpp:134-150`、`shaders/Lighting.hlsli`）；接受規則 `MaterialMisfit`（`ShaderAbi.hpp:158-172`）。`GpuDirectionalLight` 32 bytes、`GpuPointLight` 64 bytes（`:174-198`）。
- **實例**：`Instance3D{world, color}` 68 bytes，location 2–6（`RenderCommands.hpp:162-169`、`ShaderAbi.hpp:83-90`）；沒有每實例的旗標。
- **prepass**：`CameraPhase::Prepass` 有、沒有人放 pass（`Compose.hpp:35-47`；`MeshRenderModule.cpp` 的 `Queue3dPasses` 只放 `Opaque`）。`Pass3D::depth` 可以指一張 Depth target、`clearDepth = false` 沿用（`RenderCommands.hpp:279-290`）；Hdr 相機已有每個 target 一張的 depth（`RenderTargets.hpp:103-140`，`HdrTargets::Depth`）。
- **沒有 compute pass**：`RenderPass = variant<Pass2D, Pass3D, PassFullscreen, PassDepth>`（`RenderCommands.hpp:333`）。
- **〔源〕SDL_GPU 3.4.0**：深度目標可指定層（`SDL_GPUDepthStencilTargetInfo::layer`，`SDL_gpu.h:2091`）；貼圖種類有 `2D_ARRAY`、`CUBE`、`CUBE_ARRAY`（`:923-927`）；取樣器可比較（`compare_op`、`enable_compare`，`:1614-1618`）；光柵化有 `enable_depth_clip`（false＝depth clamp）與 depth bias（`:1835-1847`）；fragment 的 `t[n]` 是「取樣的貼圖→storage 貼圖→storage buffer」（`:2694-2697`）；每個 stage 最多 16 個取樣器、8 個 storage buffer（`src/gpu/SDL_sysgpu.h:29,31`）。

### 1.2 共通設計（卡片判；C1 先做，C2–C4 填自己的那一格）

1. **view 的貼圖（基盤，RD-4 補）**：打光的材質要讀的、屬於 view 而不屬於材質的貼圖。Bevy 把它們放在 view 的 bind group（陰影 binding 2–4、SSAO binding 14，`bevy_pbr/src/render/mesh_view_bindings.wesl:14-21,53`）〔源〕；SDL_GPU 只有一條照順序的暫存器（取樣的貼圖之後才是 storage buffer），所以它們只能放在**材質的貼圖之後、光的 storage buffer 之前**。
   - 固定五格，順序：`0` 方向光＋聚光的陰影（Depth 的 2D array，比較取樣）、`1` 點光的陰影（Depth 的 cube array，比較取樣）、`2` 環境的 diffuse（cube）、`3` 環境的 specular（cube，有 mip）、`4` SSAO（逐像素讀）。暫存器 `t[n]`～`t[n+4]`；光的兩個 buffer 移到 `t[n+5]`、`t[n+6]`。
   - **宣告全部或不宣告**：後端照反射的取樣器數判——`材質的貼圖數`（不讀 view 的貼圖，B4 的排法原樣：既有的遊戲 shader 不用改）或 `材質的貼圖數 + 5`（全部）；後者只在 storage buffer ≥ 1 時接受（view 的貼圖要配 view 的資料）。其他是 Programmer Error（斷言）；來自內容的照 RC-B1-7 跳過、計數。接受規則只在 `ShaderAbi.hpp` 一份（`MaterialMisfit` 多一條），B2 的 `ShaderLoader` 照用。
   - **沒有的照補**：view 沒有某一格時（光沒開陰影、相機沒有環境貼圖或 SSAO），後端綁自己的備用貼圖（同白貼圖 `TextureId{}` 的做法）：1 層 Depth array 清成 1（全亮）、1 個 Depth cube 清成 1、1×1 黑的 cube 兩張、1×1 白的 AO。shader 不分支取不取樣，看 view 的資料（陰影的層號 −1＝沒有）決定用不用。（**C1 實作**，第 2.10 節：黑的 cube 是一張綁兩格；點光的備用是 1 個 cube 的 cube array；格 2、3 綁的 `linear` 取樣器 mip 是 NEAREST，C3 要 mip 時換；裝置建不出備用貼圖時不讓整個裝置失敗，讀 view 貼圖的 draw 跳過並計數。）
   - **一次定好五格**：C1 就把五格與備用貼圖全部放進 ABI，C2–C4 只填值。理由：ABI 改一次，遊戲 shader 不會在 C 段裡被改四次（`rename-early-with-rules`）。
   - **取樣器**：格 0、1 用比較的取樣器（`LESS_OR_EQUAL`、linear、clamp；GYO 的深度 0 近 1 遠，Bevy 是 reverse-Z 的 `GreaterEqual`，`light.rs:253-271`〔源〕）；格 2、3 linear＋linear mip；格 4 nearest（Bevy 用 `textureLoad`）。資料側不知道取樣器，後端照格號選。
   - **DXC 剝掉沒讀的資源**（B4 第 19.12 節第 5 點）：Engine 的 `standard*.frag` 五格都讀；遊戲 shader 宣告了就要讀到，否則數目對不上、照上面的規則判錯。暫存器的寫法只用 HLSL 前處理器做得到的（B4 第 19.12 節第 4 點：巨集不能算 `t[n+1]`），名字與寫法實作時定。
   - `ReadsOf(Pass3D)` 把 view 的貼圖算進去（RP-3：陰影貼圖必須這一幀前面的 pass 寫過）。
   - **修訂（C1 合併前，使用者 Q3 C，2026-12-04，HANDOFF `v8-arch-gyo2-render-c1-q2-q5`）**：上面「宣告全部或不宣告」「一次定好五格」與「DXC 剝掉沒讀的資源」三條，換成「shader 用旗標明說讀哪幾格」（第 2.14 節）。五格的順序、備用貼圖、取樣器不變；shader 只宣告、只讀自己要的格，後端只綁那幾格，Engine 的 `standard*.frag` 只讀第 0 格。依據 Bevy 的 `MeshPipelineViewLayoutKey`（`bevy_pbr/src/render/mesh_view_bindings.rs:102-201`、`:382-523`；陰影貼圖永遠在 layout 裡，`:293-313`）。
2. **render target 的形狀與層（基盤，RD-2 補）**：`RenderTargetDesc` 多 `layers`（預設 1）與形狀（2D、2D array、cube array；cube array 的層數是 6 的倍數）。（**C1 實作**：只有 `Plane` 與 `Array`，`Array` 只能是 Depth；cube array 由 C2 加。）C1 用 Depth 的 2D array、C2 用 Depth 的 cube array。後端照它建 `SDL_GPU_TEXTURETYPE_2D_ARRAY`／`CUBE_ARRAY`。層數變了＝大小變了（重建、沒有畫面，第 14.11 節的規則照舊）。
3. **`PassDepth` 的層與 depth clamp（基盤）**：`PassDepth` 多 `layer`（預設 0，寫 target 的哪一層）。~~`depthClamp`~~（C1 實作時拿掉，第 2.9 節第 1 點：所有 mesh pipeline 本來就 clamp）——方向光的 cascade 要的 clamp（Bevy 的 `UNCLIPPED_DEPTH_ORTHO`，`bevy_pbr/src/render/mesh.rs:3118`、`light.rs:2377-2381`〔源〕）由後端的 pipeline 給。`WritesOf` 照舊以 target 為單位（寫了任何一層＝這一幀寫過這張 target，RP-3）。
4. **每實例的旗標（基盤，資料形式）**：`Instance3D` 多 `std::uint32_t flags`（offset 68，72 bytes），location 9（接在 tangent 的 8 後面，不重排）；bit 0＝不受陰影（`NotShadowReceiver`）。`Mesh3DVarying` 在後面多 `instanceFlags`（`nointerpolation`）。Bevy 是每實例的 `MeshUniform::flags`（`bevy_pbr/src/render/mesh.rs:532`〔源，總宣告第 3 節〕），所以只差在旗標不同的兩個實體仍是同一個 draw 的兩個實例（IN-1 的鍵不變）。順手讓 RC-B4-14（鏡射的行列式正負號）以後有地方放。
5. **立方體與浮點的貼圖（基盤；C3 用，和 F1 重疊）**：`TextureDesc` 多層數、cube、mip 數、`Rgba16Float`；`TextureCreate` 的像素依序是每層每個 mip。`Image::ImageData` 要能帶格式、層與 mip，loader 要讀 KTX2——**這是 F1（KTX2、mip、BC）的地盤**，見第 1.4 節。
6. **compute pass（基盤；C4 用，Q-C4-1 已定 A）**：`RenderPass` 多 `PassCompute{shader, inputs（取樣）, outputs（storage 貼圖：target、mip）, parameters, groups}`；render target 多 mip 數與「可當 storage 寫」。render target 的 mip 當顏色目標寫是 D1 bloom 的事，形狀和 C4 一起定（第 1.4 節第 3 點）。

### 1.3 本段要改的公開介面與檔案（給主會話排先後）

| 檔 | 批 | 改什麼 | 基盤 | D／E／F 可能也碰 |
|---|---|---|---|---|
| `render/.../RenderTextures.hpp` | C1、C2、C3、C4 | `RenderTargetDesc` 的層、形狀（C1、C2）、mip 與 storage（C4）；`TextureDesc` 的層、cube、mip、`Rgba16Float`（C3）；target 格式 `Rgb10a2Unorm`、`R16Float`（C4） | ✔ | F1（`TextureDesc` 的 mip、BC 格式）、D1（bloom 的 mip 鏈）、D2（sample 數） |
| `render/.../RenderCommands.hpp` | C1–C4 | `PassDepth::layer`、`normals`（C4）；`Instance3D::flags`；`ViewLighting` 的陰影、環境與 view 的貼圖；`Pass3D::skybox`（C3）；`PassCompute`（C4，Q-C4-1 A） | ✔ | D1（霧在 view 的資料）、D2（MSAA）、D3（motion vector prepass、jitter）、E1／E3（新的 draw 或 pass） |
| `render/.../ShaderAbi.hpp`、`LightingLimits.h` | C1–C4 | view 的貼圖五格與接受規則；`GpuDirectionalLight`／`GpuPointLight`／`GpuView` 的陰影與環境欄位；`Instance3D` 的 location 9；上限 | ✔ | D1（霧的 view 資料）、B2 的遊戲 shader（照新 ABI） |
| `render/shaders/Lighting.hlsli`、`Mesh3D.hlsli`、`mesh3d.vert.hlsl`、`depth.vert.hlsl`、`Pbr.hlsli`、`StandardMaterial.hlsli` | C1–C4 | 陰影取樣、環境光、SSAO、實例旗標、prepass 的深度一致 | ✔（ABI 標頭） | D1（霧在材質 shader 裡算，Bevy `fog.rs:56`）、E3（decal 讀深度） |
| `render/.../Lights.hpp`、`src/Lights.cpp` | C1、C2 | 光的陰影欄位、`CascadeShadowConfig`、陰影貼圖的 Resource、`NotShadowCaster`／`NotShadowReceiver`、`ShadowFilteringMethod`、cascade 的純函式 | — | — |
| `render/.../Drawables.hpp` | C3、C4 | `Skybox`、`EnvironmentMapLight`、`DepthPrepass`、`NormalPrepass`、`ScreenSpaceAmbientOcclusion` | — | D2（`Msaa`）、D3（`TemporalAntiAliasing`、`MotionVectorPrepass`） |
| `render/.../Pipeline3d.hpp`、`src/Pipeline3d.cpp` | C1、C2、C4 | `Extracted3dItem` 的陰影旗標與世界的包圍盒；陰影 pass 與 prepass 的 queue | — | E1、E3、F2（`Queue3d` 周邊） |
| `render/.../RenderTargets.hpp` | C4 | 每個 target 一張的 depth 擴到「有 prepass 的相機」 | — | D3（TAA 的歷史 target） |
| `mesh_render/src/MeshRenderModule.cpp`、`.hpp` | C1–C4 | 新 System（陰影、prepass、SSAO、skybox 的 queue）；`MeshRenderStatus` 的新計數 | — | E1、E3、F2 |
| `camera_render/src/CameraRenderModule.cpp` | C3、C4 | `ExtractCameraSettings` 抽相機上的 `Skybox`、`EnvironmentMapLight`、prepass／SSAO、`ShadowFilteringMethod` | — | D1–D3（相機上的後處理設定） |
| `world_render/src/*.cpp` | C1–C4 | 新元件與 Resource 的登記 | — | D、E 的元件登記（同一段登記列，加在各自的行） |
| `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp`、`CMakeLists.txt` | C1–C4 | 陣列／cube 的 target、層、depth clamp、比較取樣器、備用貼圖、view 的貼圖的綁定、skybox、prepass 的法線、compute | ✔（後端的綁定順序） | D、E、F 全部 |
| `image/`（`ImageData`、loader） | C3 | 浮點、cube、mip | ✔ | **F1 的地盤**（第 1.4 節） |
| `tools/`（IBL 的烘焙） | C3（Q-C3-1 A） | 新處理器 | — | F1 的 PNG→KTX2 工具 |
| `docs/architecture/target/v2/render.zh-Hant.md`、`render-pipeline-declaration.zh-Hant.md` | 全部 | 新 DI、總宣告樹的連結 | — | D／E／F 各自的段 |

### 1.4 和 D、E、F 的協調點（交主會話排）

1. **F1 與 C3 的貼圖格式**：C3 要浮點（`Rgba16Float`）的 cube（6 層）帶 mip 的貼圖，來源檔照 Bevy 是 KTX2（Bevy 的 `EnvironmentMapLight` 要 glTF-IBL-Sampler 產的 KTX2，`bevy_pbr/src/light_probe/environment_map.rs:22-31`〔源〕；KTX2 的 6 面自動是 cube，`bevy_image/src/ktx2.rs:288-291`〔源〕）。F1 也要 KTX2 reader、`ImageData` 的格式與 mip。**建議**：KTX2 的讀、`ImageData` 的格式／層／mip 由 F1 定（一份）；C3 只加 `Rgba16Float` 與 cube（F1 若一起收就不必）。C3 的前置因此多 F1（或 F1 的那一半）；F1 比 C3 晚時，C3 先合併這一半、F1 照它寫。
2. **C4 的 prepass 是 D3、E3 的前置**：D3（TAA）要 motion vector prepass（Bevy `MotionVectorPrepass`）、E3（`ForwardDecal`）要 `DepthPrepass`（總宣告第 3 節）。prepass 的元件、target、pass 的形狀由 C4 定；D3 在同一個 prepass 上加 motion vector 的輸出。
3. **compute pass**（Q-C4-1 A）：C4 加的 `PassCompute` 也是 RC-RP3（GPU 粒子，E1）與 Q-C3-1 B 的基礎；D1 的 bloom 照 Bevy 是 fragment pass 寫 mip（`bevy_post_process/src/bloom/`〔知〕），所以「render target 的 mip」D1 與 C4 都要，形狀一起定。
4. **D2 的 MSAA**：Bevy 的 SSAO 要 `Msaa::Off`，否則報錯、不畫（`ssao/mod.rs:510-516`〔源〕）；陰影貼圖與 prepass 的 sample 數也要和 D2 對。C4 照 Bevy：開了 MSAA 的相機不做 SSAO、計數。
5. **D1 的霧**：Bevy 的 `DistanceFog` 在材質 shader 裡算（總宣告第 3 節），會改 `StandardMaterial.hlsli` 與 `GpuView`；和 C 段改同一份，後合併的 fetch＋merge。
6. **E0 與 C4 的材質 shader**（主會話排，HANDOFF `v8-arch-gyo2-render-e-q`、`-approve-415-420`）：#418 Q-E1-1 定 B（粒子在 vertex shader 面向相機），材質 shader 的基盤（材質的 vertex shader 階段、`MaterialShader`／`ShaderData` 的形狀）只由 E 卡新增的 **E0** 落一次，排在第 2 波開頭、C1 之後。E0 的形狀留 C4 prepass variant 的軸；C4 若要材質的 prepass variant（RC-C4-2、RC-C4-3），就在 E0 之上加軸，不另改 variant 的形狀。**C4 排在 E0 合併之後。**
7. **Design Invariant 的編號**：C 段暫用 RD-21（陰影）、RD-22（環境）、RD-23（prepass 與 SSAO）。D、E、F 若也用到這幾號，照 B2 的先例（第 18.11 節第 14 點）由後合併的那一段改號。

## 2. C1 小宣告：方向光的 cascaded shadow map（`render-shadow-csm`）

### 2.1 查到的事

**〔源〕Bevy**：
- **元件**：`DirectionalLight::shadow_maps_enabled`（預設 false）、`shadow_depth_bias` 0.02（世界單位、沿著朝光的方向）、`shadow_normal_bias` 1.8（cascade 的 texel 大小的倍數）（`bevy_light/src/directional_light.rs:141-144,150-168`）。`CascadeShadowConfig{bounds, overlap_proportion, minimum_distance}`（`cascade.rs:26-33`），由 builder 產生：`num_cascades` 4、`minimum_distance` 0.1、`maximum_distance` 150、`first_cascade_far_bound` 10、`overlap_proportion` 0.2（`:136-158`；註解說是照 Unity、UE、Godot 選的）；`build()` 斷言 `n > 0`、`min < first`、`max > min`、overlap 在 [0, 1)（`:99-123`）。`DirectionalLightShadowMap{size}` 預設 2048，也決定聚光的陰影大小（`directional_light.rs:183,193-214`）。`NotShadowCaster`、`NotShadowReceiver`（`lib.rs:264,272`）。`ShadowFilteringMethod`：`Hardware2x2`、`Gaussian`（預設）、`Temporal`，相機上的元件（`lib.rs:291-318`）。
- **cascade 的切法**：遠界 `bound[i] = first × (max/first)^(i/(n−1))`（`cascade.rs:41-56`）；近界：第 0 層是 `minimum_distance`，第 i 層是 `(1 − overlap) × bound[i−1]`（`:235-239`）。
- **cascade 的投影**（`calculate_cascade`，`:264-336`）：相機視錐在兩個界之間的 8 個角換到光的空間（光只有旋轉、沒有位移，`:229-231`），取 AABB；`diameter = ceil(max(|c0−c6|, |c4−c6|))`（對角線與遠面對角線取大，`:285-287`）；`texel = diameter / size`（`:292`）；中心的 x、y **對齊 texel**（`floor(center / texel) × texel`），z 取 AABB 的近光面（`:295-300`）；正交投影（reverse-Z）。近面外的投射物靠 unclipped depth（同上）、剔除時拿掉近面（`light.rs:1982-1987`）。
- **上限與貼圖**：`MAX_CASCADES_PER_LIGHT` 4、`MAX_DIRECTIONAL_LIGHTS` 10（`light.rs:236-244`）；有陰影的方向光最多 `max_texture_array_layers / 4`（`:1229-1234`）；方向光的所有 cascade 與聚光**共用一張 Depth32Float 的 2D array**，cascade 在前、聚光接在後（`:1428-1458,1524-1567,2272`）；格式 `CORE_3D_SHADOW_MAP_FORMAT = Depth32Float`（`render/mod.rs:19-20`）。
- **渲染側**：`prepare_lights` 每台相機、每層 cascade 一個 shadow view（`light.rs:1880-2063`）；`per_view_shadow_pass`（方向光，跟著相機）與 `shared_shadow_pass`（點光、聚光，各相機共用）在 `Core3d` schedule 裡（`lib.rs:411-430`、`light.rs:2924,2946`）；陰影的 pipeline 是 depth prepass，**硬體 depth bias 是 0**（`prepass/mod.rs:683-696`），bias 全在 shader；每層 cascade 各自剔除（`light.rs:3083-3130`）。
- **shader**（`shadows.wesl`）：`get_cascade_index` 取第一個 `−view_z < far_bound` 的層（`:134-143`）；overlap 區內和下一層混合（`:245-258`）；偏移 `pos += normal_bias × texel × N + depth_bias × 朝光方向`（`:186-192`），CPU 端 normal bias 已乘 √2（`light.rs:867`）；光的 NDC 盒外當作沒有陰影（`:157-166`）。過濾（`shadow_sampling.wesl`）：`Hardware2x2` 一次比較取樣（`:9-25`）；`Gaussian` 是 Castaño 的 9 次雙線性比較＝5×5（`:101-143`）；`Temporal` 用 `frame_count` 的雜訊旋轉 8 個點（`:152-205`），要 TAA 才不閃。

**〔源〕Godot**：方向光預設 `SHADOW_PARALLEL_4_SPLITS`、最遠 100、split 是**線性比例** 0.1／0.2／0.5（`scene/3d/light_3d.cpp:518-529,633-644`；`servers/rendering/renderer_scene_cull.cpp:2187-2219`）；cascade 用 8 個角的外接球、對齊 `radius × 4 / size`、z 往光那邊延伸 `pancake_size`（`:2307-2374`）；陰影大小 4096、16-bit（`rendering_server.cpp:3695-3699`）；過濾預設 Soft Low（`:3697-3698`）。

### 2.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| cascade 怎麼切、怎麼投影、陰影貼圖怎麼排、怎麼取樣 | **〔Engine〕** | 作者伸不進渲染 World 與後端（RD-1）；同 B4 的光 |
| 預設的切法、bias、過濾 | **〔Engine〕給預設、〔作者〕可調** | 欄位照 Bevy 公開；作者換 shader（B2）可以自己取樣陰影（view 的貼圖格 0 是 ABI） |
| 哪盞光開陰影、cascade 的距離、陰影貼圖大小、誰不投影 | **〔作者〕** | 遊戲的資料；PvP 卡照模式配置接 |

### 2.3 設計（卡片判）

**例子**：PvP 的室外，太陽 `DirectionalLight{illuminance: 10 000, shadowMapsEnabled: true}`、沒放 `CascadeShadowConfig`（＝預設 4 層到 150 m）；第一人稱的手與槍帶 `NotShadowCaster`。每幀：`ExtractLights` 抽出太陽的陰影設定、`ExtractMeshes3d` 抽出每個網格的世界包圍盒與兩個旗標→`QueueShadowPasses` 為世界相機算 4 層 cascade、每層一個 `PassDepth`（寫陰影 array 的第 0～3 層、depth clamp、只畫在該層 cascade 盒內的投影物），放進相機的 `Prepass`→`Queue3dPasses` 把 4 層的矩陣與 texel 大小放進 `GpuDirectionalLight`、陰影 array 放進 view 的貼圖格 0→牆的 `standard.frag` 選層、偏移、比較取樣、乘到太陽的光上。

1. **元件與 Resource**（`render` 的 `Lights.hpp`；`world_render` 登記；雜湊不寫）——照 Bevy 的名字、單位、預設：
   - `DirectionalLight` 多 `shadowMapsEnabled`（false）、`shadowDepthBias`（0.02）、`shadowNormalBias`（1.8）。預設 false：今天的畫面不變。
   - `CascadeShadowConfig{bounds, overlapProportion, minimumDistance}`：方向光實體上的元件；**沒有元件＝預設**（GYO 的慣例，同 `Exposure`；Bevy 是 required component）。產生它的函式照 Bevy 的 builder（參數與預設同上，名字實作時照 `StandardMaterialOf` 的寫法定）；參數不合（Bevy `build()` 的斷言）是 Programmer Error。
   - `DirectionalLightShadowMap{size}`（來源 World 的 Resource，預設 2048；不是 2 的冪次時取下一個 2 的冪次，同 Bevy `:208-214`）。
   - `NotShadowCaster`、`NotShadowReceiver`（網格實體上的標記元件）。
   - `ShadowFilteringMethod`（相機上，`Hardware2x2`、`Gaussian`（預設））。**`Temporal` 不在 C1**：它靠 TAA 收斂，沒有 TAA 時會閃；D3 做 TAA 時一起加（RC-C1-1）。「空殼刪掉」：不放還不能用的值。
2. **抽取**（`mesh_render`）：`ExtractLights` 多抽三個陰影欄位與 cascade 的設定（沒有元件＝預設）、`DirectionalLightShadowMap`；`ExtractMeshes3d` 多抽 `NotShadowCaster`、`NotShadowReceiver` 與**世界的包圍盒**（`Aabb` 乘 `world` 的 8 角取 AABB；沒有 `Aabb` 的＝無界、每層都畫，同 `NoFrustumCulling` 的意思）。
   - **陰影不看相機的剔除**：相機背後的物體也會把影子投進畫面，所以 `CulledEntities`（相機的剔除）不用在投影物上；每層 cascade 自己剔除（Bevy 也是分開的，`check_dir_light_mesh_visibility`，`bevy_light/src/lib.rs:342`〔源〕）。
3. **cascade 的純函式**（`render`）：`CascadesFor(camera, light, config, mapSize)` 回每層的 `clipFromWorld`、`texelSize`、`farBound`。照 Bevy 的 `calculate_cascade`，差兩處：
   - **視錐的角從 `ComputedCamera::clipFromView` 的反矩陣求**：先把 view 的 z（界的距離）經 `clipFromView` 換成 clip 的深度，再反投影 4 個角。透視與正交都適用，不必知道投影的種類（Bevy 是每種投影各一個 `get_frustum_corners`）。不改 camera Module。
   - **GYO 的座標與深度**：光照著實體的 +Z（math.md，左手），投影的深度 0 近 1 遠（不是 reverse-Z）。所以近光面是 AABB 的 min.z（Bevy 右手、-Z 前方，取 max.z）。
4. **陰影貼圖**（渲染 World 的 Resource，以「光的來源實體」為鍵，總宣告第 4.1 節）：一張 Depth 的 2D array（第 1.2 節第 2 點），邊長 `DirectionalLightShadowMap::size`，層＝各相機中最多的「有陰影的方向光 × cascade 數」＋C2 的聚光（Bevy 的排法）。多台相機共用同一組層：每台相機在自己的 `Prepass` 重畫一次（RP-3 的順序保證「畫完、讀完、下一台再畫」，同 Bevy 的 `per_view_shadow_pass`）。（**C1 實作**：不以光的來源實體為鍵，每幀照「這一幀的需要」從第 0 層分配，同 Bevy；陰影 array 層數只增不減，需要變多或大小變了才重做、沒人要時放掉。）
   - **上限**：層數最多 **256**（SDL_GPU 的 Vulkan 後端保證的最少值；Bevy 照裝置的上限，`light.rs:1229-1234`）。有陰影的方向光照 B4 的順序（實體）取。~~放不下的計數 `ShadowMapsDropped()`~~：C1 實作時拿掉（第 2.9 節第 2 點：方向光最多 10×4＝40 層，到不了 256；C2 的聚光共用 array 時再加）。
5. **陰影的 pass**（`mesh_render` 的新 System `QueueShadowPasses`，排在 `Queue3dPasses` 前）：每台 3D 相機、每盞有陰影的方向光、每層 cascade 一個 `PassDepth{target: 陰影 array, layer, clipFromWorld: cascade 的, clearDepth: true}`，放進相機的 `CameraPhase::Prepass`（Bevy 的方向光陰影也跟著相機）。draw：沒有 `NotShadowCaster`、包圍盒和該層的盒子（拿掉近面）相交的網格，照 IN-1 的鍵合成實例（只看網格與 cull，不看材質：深度只寫的 pass 不用材質）。混合的 draw（`blend != Opaque`）不投影（Bevy 只讓寫深度的 pipeline 投影，`light.rs:2552`〔源〕）。（**更正**，設計審查 S1：「Bevy 同」不成立。Bevy 的混合材質照樣投影，只加 `MAY_DISCARD`，`light.rs:2585-2591`；`light.rs:2552` 是材質層的 `shadows_enabled`。實例的鍵是自己的（mesh, cull），不是 IN-1 的鍵。偏離表見下；照 Bevy 與否交使用者。）
6. **到 shader 的資料**（`ShaderAbi.hpp`、`Lighting.hlsli`；RD-4 補）：
   - `GpuDirectionalLight` 多：最多 4 層的 `{clipFromWorld, texelSize, farBound}`、`depthBias`、`normalBias`（已乘 √2，同 Bevy）、層數、`overlapProportion`、陰影在 array 的第一層（−1＝沒有）。`GpuView` 多過濾方法（相機的 `ShadowFilteringMethod`）。`ViewLighting`（`RenderCommands.hpp`）照著多這些欄位。（**C1 實作**另有：`GpuView::viewDepth`／`ViewLighting::viewDepth`＝相機 `viewFromWorld` 的第三列，shader 以它算 view 深度選 cascade（Bevy 的 `view_z`）；`ExtractedLight::right`／`up`＝光的方向基底（Bevy 用光的旋轉）；資料側一盞光的陰影是 `ViewDirectionalLight::shadow`（`std::optional<ViewDirectionalShadow>`，沒有＝不投影），GPU 側照舊以第一層 −1 表示沒有。）
   - `kMaxCascadesPerLight = 4` 放進 `LightingLimits.h`（C++ 與 HLSL 共用）。
7. **shader**（`Lighting.hlsli` 新函式、`StandardMaterial.hlsli` 呼叫）：照 Bevy 的 `get_cascade_index`、overlap 區的混合、偏移的式子、NDC 盒外＝沒有陰影、`Hardware2x2` 與 Castaño 的 9 次取樣；**只乘直接光**（環境光不受陰影，Bevy 同）。`instanceFlags` 的 bit 0（`NotShadowReceiver`）＝不取樣。比較的方向照 GYO 的深度（`LESS_OR_EQUAL`）。
8. **後端**（`sdl_gpu`）：2D array 的 Depth target（只當取樣用）；`PassDepth` 的層——**膠水**（使用者 2026-12-03 選 A，HANDOFF `v8-arch-gyo2-render-c1-copy-f1-cvtt`）：SDL_GPU 3.4 不讓 2D array 當深度目標（`SDL_gpu.c:1346-1348`），所以每層先畫在一張 2D 暫存深度（target 的 `depth` 那格），再以 `SDL_CopyGPUTextureToTexture` 複製進 array 的那一層（同格式即可，`SDL_gpu.c:2875`）；複製只在第 0 層 cycle。pipeline 明寫 `enable_depth_clip = false`（第 2.9 節第 1 點）；比較取樣器（新函式 `MakeComparisonSampler`，`MakeSampler` 不動）；view 的貼圖五格與備用貼圖（第 1.2 節第 1 點；遠面的 1 層 array 也因同一限制由 1×1 深度複製填）；`Instance3D` 的 location 9。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | GYO | 理由 | 膠水 |
|---|---|---|---|
| reverse-Z、`GreaterEqual` | 深度 0 近 1 遠、`LESS_OR_EQUAL` | math.md 的慣例（CM-4），全 Engine 一致 | 近光面取 min.z；比較方向反過來 |
| `Cascades` 在主 World 算（`PostUpdate`），存在光的元件上 | 在渲染 World 以純函式算 | K.3-6：渲染側只讀來源；cascade 只有渲染用 | 無；作者要看 cascade 時呼叫同一個純函式 |
| `CascadeShadowConfig` 是 required component | 沒有元件＝預設 | GYO 的慣例（`Exposure`、`Camera3dDepth`） | 無 |
| 視錐角由各投影的 `get_frustum_corners` | 由 `clipFromView` 反投影 | 不改 camera Module、透視正交一套 | 無 |
| 陰影 bind group 和材質分開；其他格由 `MeshPipelineViewLayoutKey` 的旗標決定 | view 的貼圖接在材質的貼圖之後（第 1.2 節第 1 點），shader 以旗標宣告讀哪幾格、工具照名字記成位元集合（Q3 C，第 2.14 節） | SDL_GPU 的暫存器順序；GYO 的 shader 離線編譯，旗標在 shader 裡而不在 view | 接受規則多一條；備用貼圖；暫存器表 |
| `ShadowFilteringMethod::Temporal` | C1 不做 | 要 TAA（D3） | RC-C1-1 |
| 層數上限照裝置 | 固定 256 | CPU 測試要可重現；256 是 Vulkan 的保證值 | 方向光到不了（40 層），C2 再計數 |
| 陰影 pass 直接畫進 Depth 32 的 2D array 的層 | 畫在 2D 暫存深度、再複製進只當取樣用的 2D array 的層 | SDL_GPU 3.4 不讓 2D array 當深度目標（`SDL_gpu.c:1346-1348`；CUBE／CUBE_ARRAY 不受限） | 只在 `sdl_gpu` adapter 裡（資料側、shader ABI、比較取樣不變）。代價：每層一次整層複製（2048² 的 32 位元深度＝16 MB，4 層一盞光每幀 64 MB）、每張 array 一張暫存深度。**SDL 解除限制後拿掉**（`RecordPassDepth` 的 array 分支） |
| 只有方向光的陰影 pipeline 不 clip 深度（`UNCLIPPED_DEPTH_ORTHO`） | 所有 mesh pipeline 都 clamp（**使用者 Q2 A**，2026-12-04） | 三平台一致：SDL 的 `enable_depth_clip` 零初始化即 false（clamp）、預設就是 clamp，D3D12 不論設定一律 clamp（`SDL_gpu.h:1826-1829`）（2026-12-27 更正：D3D12 可以 clip，見第 2.13 節 Q2）；只給陰影 pass 的話 D3D12 上相機的 pass 仍會 clamp，三平台不一致 | 無；`PassDepth::depthClamp` 不必存在 |
| 混合材質預設投影：一律加 `MAY_DISCARD`（`bevy_pbr/src/render/light.rs:2586-2592`），prepass 丟掉幾乎透明的片段（`pbr_prepass_functions.wesl` 的 `PREMULTIPLIED_ALPHA_CUTOFF = 0.05`）；不投影用 `NotShadowCaster`（`bevy_light/src/lib.rs:264`） | **預設值照 Godot，和 Bevy 相反**（使用者 Q1 A，2026-12-04）：`blend != Opaque` 不投影。Godot 有 alpha 的材質預設不投影（`scene_shader_forward_clustered.cpp:254-259` 的 `casts_shadows()`），要投影由作者開 `depth_prepass_alpha`（`render_forward_clustered.cpp:4328-4333`） | GYO 的陰影 pass 沒有材質的 fragment stage，照 Bevy 會投出實心的影子 | 無；「每個物件投不投影」的開關交作者選，記成 RC-C1-8 |
| 沒有陰影時仍從 cache 取 1 層、1×1 的 array（`light.rs:1525-1538` 的 `max(1)`） | 一層都不需要時不取；`lighting.shadows` 沒有值，後端綁備用 | 後端本來就有備用貼圖（第 1.2 節第 1 點） | 無 |
| 陰影貼圖固定 `Depth32Float`（`render/mod.rs:19-20`） | 裝置的深度格式（D32、D24 或 D16，`GPUDevice` 照支援選） | `RenderTargetFormat::Depth` 的既有規則（A1）：後端選、至少 16 位元 | 精度較低的裝置上 bias 可能要調；三平台的 CI 都是 D32 |

### 2.4 判定（合併前）

- **L1**（cpu，`render.data`）：三個陰影欄位與 `DirectionalLightShadowMap`、`ShadowFilteringMethod` 的預設（Bevy 的值）；cascade 設定的產生——預設的四個遠界＝`10, 10·15^(1/3), 10·15^(2/3), 150`（≈ 10、24.66、60.82、150）、近界＝`0.1, 8, 19.73, 48.66`；一層時＝`[max]`；不合的參數斷言（死亡測試照既有的做法）；`size` 取 2 的冪次；`Instance3D` 的 offset 與 stride（`[rd-abi-*]`）。
- **L2**（cpu，`render.pipeline3d`）：`CascadesFor`——每層的盒子把該層視錐的 8 角都包在裡面（透視、正交各一案）；**texel 對齊**：相機平移不到一個 texel 時 `clipFromWorld` 的位移部分不變、平移一個 texel 時剛好移一格；`texelSize = diameter / size`；光的方向換了，盒子跟著轉。`QueueShadowPasses`——每層一個 `PassDepth`、層號連續、放在 `Prepass`；`NotShadowCaster` 不在；混合的不在；包圍盒在該層盒外的不在、在相機背後但在盒內的在（不看 `CulledEntities`）；沒有 `Aabb` 的每層都在；兩台相機各畫一次；層數超過 256 時多的光沒有陰影、計數。`Queue3dPasses`——`ViewLighting` 帶 cascade 的矩陣、bias（normal bias 乘 √2）、第一層號（沒有陰影的是 −1）、過濾方法；`NotShadowReceiver` 的實例 flags bit 0。
- **L3**（cpu，`render.extract`）：抽陰影欄位（沒有 `CascadeShadowConfig`＝預設）、`DirectionalLightShadowMap`（沒有＝2048）、兩個標記、世界的包圍盒。
- **L4**（shader，`sdl_gpu.shaders`）：`standard.frag`、`standard_linear.frag` 的取樣器數＝4＋5、storage buffer 2；unlit 照舊 1 與 0；`mesh3d.vert` 多 location 9；`depth.vert` 不讀 flags。`MaterialMisfit` 對 `n`、`n+5` 接受、`n+1`～`n+4` 拒絕（cpu 也一案）。
- **L5**（gpu，`sdl_gpu.shadow`，Lavapipe——照 B4 第 19.5 節明確指定 `lvp_icd`）：**兩層 cascade 各畫不同的遮擋物、地面落在第二層時只出現第二層的影子**（實跑 SDL 的限制與複製膠水：直接畫進 array 時建貼圖就斷言，寫錯層時影子跑到另一半；主會話 2026-12-03 要求）；16×16 的地面、太陽斜照、箱子擋住：**影子裡的像素＝只有環境光的參考值（±2）、亮處＝B4 的直接光參考值（±2）**；`NotShadowCaster` 的箱子沒有影子；`NotShadowReceiver` 的地面全亮；**cascade 交界連續**：一片全在影子裡（或全在亮處）的平面跨兩層，交界兩側的像素差 ≤ 2；overlap 區內兩層都畫得到；`Hardware2x2` 與 `Gaussian` 在影子邊緣：Gaussian 的過渡帶比較寬（中間值的像素比較多）、兩者在影子深處與亮處一樣；depth clamp：投影物在 cascade 盒的近面外（光和盒子之間）仍投影。（**C1 實作**，設計審查不一致第 6 點：8×8 的地面、太陽正照；參考值是同一個後端畫的「無陰影」與「無太陽」兩張圖，不是 PbrReference；`NotShadowCaster` 只在 cpu 驗（`[sh-casts-not-caster]`、`[re-shadow-casters]`）；跨層的連續性以「兩層各有同一遮擋物時結果是同一個影子」驗（`[gs-overlap-continuous]`），沒有驗空間上的接縫。）
- **L6**（gpu）：C1 前的畫面不變——`sdl_gpu.lighting`、`sdl_gpu.pass3d`、`sdl_gpu.hdr`、`sdl_gpu.material`、`sdl_gpu.phase` 原樣通過（`shadowMapsEnabled` 預設 false、`Instance3D` 變 72 bytes、view 的貼圖綁備用的）。
- **L7**（Metal，本機 Mac）：`sdl_gpu.shadow`、`sdl_gpu.lighting` 在 Metal 上跑一次（小 target，不是重 GPU 量測），記 dev_log，不是 CI 的判定。
- **L8**：既有測試照過（`render.*`、`camera.module`、`sdl_gpu.*`、`ui.*`、`object_fps_pvp.*`）；第 2.5 節的突變全部 killed。

**容許差**：±2（同 B4：比較取樣是雙線性、PCF 的權重是近似）；影子邊緣只判「比亮處暗、比影子深處亮」與「Gaussian 的中間值像素比 Hardware2x2 多」，不逐像素比。Lavapipe 上做不到時停下報實測（第 2.7 節），不放寬。

**既有判定的改動**（改判定的檢證五點）：

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| `Instance3D` 的大小（`static_assert(sizeof(Instance3D) == 68)`，`RenderCommands.hpp:168`；`ShaderAbi.hpp:90` 的 `kMesh3DInstanceStride == 68`）與用 `sizeof` 算位元組的測試 | 實例的排法兩邊一致 | 無：既有欄位的 offset 不變，68 → 72 是加欄位 | flags 的 offset 進 `static_assert` | L1；`sdl_gpu.pass3d` 的像素 | 期待值跟著型別 |
| `[gl-abi-resources]`（B4，`plugins/sdl_gpu/tests/LightingTests.cpp:232`）：打光的 shader 取樣器 4、storage buffer 2 | 內建 shader 的資源數和 ABI 一致 | 無：期待值 4 → 9 是 ABI 改的（第 1.2 節第 1 點） | 新 ABI 的五格寫進判定 | L4 | 只改期待值與訊息 |

沒有任何既有判定被放寬或刪掉。

### 2.5 測試與突變

- **測試**：新 `tests/common/render/ShadowTests.cpp`（`render.data`、`render.pipeline3d`：L1、L2）；`PipelineWorldTests.cpp`（`render.extract`）三案；`SDLGPUTests.cpp`（`sdl_gpu.shaders`）一案；新 `plugins/sdl_gpu/tests/ShadowTests.cpp`（ctest `sdl_gpu.shadow`，標籤 `gpu`）約 8 案。
- **突變**：新 `tests/common/render/shadow_mutations.json`。改的條文：新 RD-21（暫定號）、補 RD-4、RD-2，共 3 條，**門檻 15**。實作的 15 個：切法的指數換成線性；近界不乘 `(1 − overlap)`；texel 不對齊；diameter 不取 ceil；近光面取錯邊（深度反了）；pipeline 改成 clip 深度（原「depth clamp 不開」）；`NotShadowCaster` 不看；混合的 draw 也投影；normal bias 不乘 √2；cascade 選層反了；overlap 區不混合；`NotShadowReceiver` 的 flag 不看；比較方向反了；view 的貼圖接受部分；**膠水複製到第 0 層**（取代「陰影 pass 用了相機的剔除」：陰影 pass 的函式不收相機，放不進去，`[sh-casts-above]`、`[re-shadow-casters]` 守著）。
- **既有突變**（D184）：find 落在本批改過的程式裡的（`Queue3d`、`ExtractMeshes3d`、`ExtractLights`、`Instance3D` 的 vertex input、`RecordMeshes` 的綁定、`MaterialMisfit`、`ToGpu`）全部重跑，改了 find 的照 B 段的做法列在 dev_log。
- **在哪裡跑**：建置、cpu、shader、突變、gpu 的判定在 Linux，**只經 `docker --context gyo-linux`**，映像 `gyo-linux-toolchain:l1-20261112`，資料只放 named volume `gyo-render-c-*`；不 bind mount、不 `--privileged`、不用 host network／pid、不掛 docker.sock（使用者 12-02）。容器裡有沒有 Lavapipe 與 Xvfb、磁碟夠不夠，開工時在容器裡當場查〔未確認〕；沒有時停下回報，不改映像（那是別人的）。Mac 只跑 L7。逾時一律由 Python 包、殺整個行程群組。

### 2.6 DI 與 RC

- **RD-21 陰影**（新，暫定號；C2 補點光與聚光）：光的陰影欄位、`CascadeShadowConfig`、陰影貼圖的 Resource、`NotShadowCaster`／`NotShadowReceiver`、`ShadowFilteringMethod` 是來源 World 的資料，渲染側只經 Extract 讀；單位與預設照 Bevy；cascade 在渲染 World 以純函式算（Bevy 的切法、外接直徑、texel 對齊；GYO 的座標與深度）；方向光的 cascade 與聚光共用一張 Depth 的 2D array（每幀照需要的層數從 `RenderTargetCache` 取，第 2.14 節），層數最多 256（方向光到不了，C2 的聚光放不下時計數）；後端以 2D 暫存深度＋複製寫層（SDL 的限制，第 2.9 節第 3 點）；陰影 pass 每台相機在自己的 `Prepass` 畫、不看相機的剔除、混合的不投影；shader 照 Bevy 的偏移與過濾、只乘直接光。守衛：`render.data`、`render.pipeline3d`、`render.extract`、`sdl_gpu.shadow`；突變 `shadow_mutations.json`。
- **RD-4**（補）：view 的貼圖五格（第 1.2 節第 1 點），shader 以旗標宣告讀哪幾格、只綁讀的格（Q3 C，第 2.14 節），光的 buffer 接在讀的格之後；shader 檔 version 3 帶 view 貼圖的位元集合；`Instance3D` 72 bytes、flags 在 location 9；`GpuDirectionalLight` 的陰影欄位。
- **RD-2**（補）：render target 的層與形狀；`PassDepth` 的層與 depth clamp；`RenderTargetCache`（照描述取用、`kCachedTargetFrames` 幀沒取就放掉，Q4 C，第 2.14 節）。
- **RC-C1-1**：D3 做了 TAA → `ShadowFilteringMethod::Temporal`（Bevy 的 Jimenez 14 次取樣，`shadow_sampling.wesl:173-205`）。
- **RC-C1-2**：要 PCSS（軟陰影的大小隨距離變，Bevy 的 `soft_shadow_size`，feature `experimental_pbr_pcss`）→ 加欄位與 `shadow_sampling.wesl:285-312` 的做法。
- **RC-C1-3**：陰影貼圖的記憶體或畫陰影的時間成為問題 → 照 RC-RP1（aliasing），或只在畫面裡有投影物時畫、cascade 的快取（Godot 的 shadow atlas 分區）。
- **RC-C1-4**：要 contact shadows（Bevy 的 `contact_shadows_enabled`）→ 要 C4 的深度 prepass，另加一批。
- **RC-C1-5**（第三輪純粹審查 S4）：「2D array 不能當深度目標」是 adapter 裡沒有名字的假設（陣列 target 走暫存深度＋複製，備用的 2D array 由 1×1 深度複製填，cube array 卻直接清）→ C2 加 cube array 的深度目標時，把「這種貼圖型別能否直接當深度目標」收成一個具名的判斷（照 `SDL_GPUTextureSupportsFormat` 與 SDL 的限制），兩條路徑由它決定；SDL 解除限制時一起拿掉膠水。 **C2 結案**（第 3.7 節第 2 點）。
- **RC-C1-6**（第三輪 S8）：`ExtractedShadow` 只有方向光的內容（cascade 的 config），名字卻是通用的 → C2 加點光與聚光的陰影時，改成各種光自己的部分（例如 `ExtractedDirectionalShadow`，或把各 kind 專屬的欄位做成 `std::variant`）。 **C2 結案**（第 3.7 節第 3 點）。
- **RC-C1-7**（第三輪 S10）：bias 經過 `DirectionalLight`、`ExtractedShadow`、`CameraShadows::Light`、`ViewDirectionalShadow`、`GpuDirectionalLight` 逐欄複製，中途 normal bias 乘了 √2 卻不換名 → C2 共用 bias 時收成一個值型別（例如 `ShadowBiases`），縮放後的值換名（例如 `normalBiasTexels`）或縮放放到最後一站。 **C2 結案**（第 3.7 節第 3 點）。
- **RC-C1-8**（使用者 Q1 A，2026-12-04；排在 C2 以後）：E0／C4 讓陰影 pass 能讀材質（材質的 prepass variant）之後，補「每個物件投不投影」的開關交作者選（AGENTS §1-10；Bevy 的 `NotShadowCaster` 與材質的 `shadows_enabled`、Godot 的 `depth_prepass_alpha` 都有）。

### 2.7 停止條件

- 實作需要改 Kernel、`camera`、net，或 object_fps_pvp 的程式 → 停下回報。
- `sdl_gpu.lighting`、`sdl_gpu.pass3d`、`sdl_gpu.hdr`、`sdl_gpu.material` 的期待值必須改才能過 → 停下，不改期待值。
- 第 2.4 節的表以外，有既有判定要放寬或刪掉 → 停下，照改判定的檢證寫五點交使用者。
- Lavapipe 或 Metal 上做不到 2D array 的深度目標、depth clamp（`enable_depth_clip = false`）、比較取樣，或 L5 的 ±2 達不到 → 停下報實測與出處（depth clamp 做不到時的退路是 Godot 的 pancake：把近面往光那邊延伸，`renderer_scene_cull.cpp:2374`；要改設計，交使用者）。**2026-12-03 觸發一次**：SDL_GPU 3.4 不讓 2D array 當深度目標（`SDL_gpu.c:1346-1348`，Lavapipe 實跑時既有的 9 個 gpu 測試在建備用貼圖時斷言）。使用者選 A（HANDOFF `v8-arch-gyo2-render-c1-copy-f1-cvtt`）：每層畫在 2D 暫存深度再複製進取樣用的 array（第 2.3 節第 8 點、偏離表）。代價：每層一次整層複製、一張暫存深度；SDL 解除限制後拿掉。比過沒選：B atlas（Godot、Unity；改資料側與 shader、偏離 Bevy）、C 深度寫進 R32F 顏色 array（沒有硬體比較取樣）。
- view 的貼圖五格在 SDL_shadercross 的 SPIR-V／MSL 轉譯後暫存器對不上 → 停下報實測。
- docker 容器裡沒有 Lavapipe／Xvfb，或資源不夠 → 停下回報（不改映像、不碰別人的容器與 volume）。
- 突變超過 15 個 → 停下報數量與理由。
- 時間超過估計的 1.5 倍（48 h），或單一問題超過 2 小時 → 停下回報（`time-box-and-decision-gate`）。

估時：24～32 h（未量；總宣告第 5.1 節是 18～26 h，多 view 的貼圖 ABI、`Instance3D` 的旗標、render target 的層）。

### 2.8 不做

`Temporal` 過濾（RC-C1-1）；PCSS（RC-C1-2）；contact shadows（RC-C1-4）；透射的陰影（Bevy 的 `TransmittedShadowReceiver`，沒有 transmission）；聚光與點光（C2）；陰影的快取與 atlas（RC-C1-3）；PvP 開陰影（PvP 卡照模式配置接）。

### 2.9 實作補充（C1，2026-12-03）

1. **`PassDepth::depthClamp` 拿掉**（第 1.2 節第 3 點、第 2.3 節第 5 點）：SDL 的 `SDL_GPURasterizerState::enable_depth_clip` 零初始化是 false＝clamp，B 段以來所有 mesh pipeline 都是 clamp；D3D12 不論設定一律 clamp（`SDL_gpu.h:1826-1829`）（2026-12-27 更正：D3D12 可以 clip，見第 2.13 節 Q2）。欄位不必存在（AGENTS §2.2）；pipeline 改成明寫，`[gs-clamp]` 在 Lavapipe 上確認近面外的投影物仍投影。
2. **`ShadowMapsDropped` 拿掉**（第 2.3 節第 4 點）：方向光最多 `kMaxDirectionalLights`（10）×`kMaxCascadesPerLight`（4）＝40 層，到不了 256，計數永遠是 0；改成 `static_assert`。C2 的聚光共用 array 時才會放不下，屆時加計數。
3. **2D array 的深度目標**：見第 2.3 節第 8 點與偏離表（使用者選 A）。
4. **view 的貼圖在 C1 怎麼讀**：DXC 會剝掉沒讀的資源，`standard*.frag` 五格都要讀。C1 只有第 0 格有實值；其他四格照「備用的不改變畫面」讀：點光取樣參考深度 0（`LESS_OR_EQUAL` 永遠為 1）、環境貼圖以黑的 cube 加 0、AO 以白貼圖乘 1。C2～C4 換成各自的式子（`Shadows.hlsli` 的 `PointShadow`、`ViewEnvironment*`、`ViewAmbientOcclusion`）。
5. **相機的 `ShadowFilteringMethod`** 由 `mesh_render` 的 `ExtractLights` 抽（同相機的 `AmbientLight`），不改 `camera_render`。
6. **測試的位置**：`tests/common/render/ShadowTests.cpp`（L1、L2，10 案）、`PipelineWorldTests.cpp` 一案（L3）、`plugins/sdl_gpu/tests/ShadowTests.cpp`（L5，3 案，ctest `sdl_gpu.shadow`）。既有突變的 find 跟著改的：`in-instance-world-lost`、`in-instance-colour-lost`（`Instance3D` 多 flags）、`lt-direction-sign`（`LightsFor` 改用 `DirectionalLightsFor`）。

### 2.10 審查後的處理（2026-12-03，純粹 Code Review `pure-code-review-998a2b40b.md` 與設計審查 `design-review-998a2b40b.md`，主 checkout `build/evidence/v8-arch-gyo2-render-c1/`）

修了的：
- **純粹 B1（部分）**：`farDepth` 的洩漏；備用貼圖建不出來時裝置照常建立，讀 view 貼圖的 draw 跳過並計數（`MakeViewFallbacks`）；點光的佔位取樣移出每盞光的迴圈（每 pixel 一次）。**沒修、交主會話**：其餘每 pixel 對四個沒有生產者的格子各讀一次、建立時仍要這些格式——都來自第 1.2 節第 1 點的五格 ABI（DXC 會剝掉沒讀的資源，宣告了就得讀），要不要縮減屬 ABI 的決定。
- **純粹 S1、設計 N2**：一盞光的陰影只有一種表示（`std::optional<ViewDirectionalShadow>`，`firstLayer` 無號）；`CameraShadows::Light` 帶光的 render layers 與光空間，`QueueShadowPasses` 不再重算 `DirectionalLightsFor`；計畫與打光對不上改成斷言。
- **純粹 S2（部分）**：array 的複製一律不 cycle（同一個 queue 依序執行，不 cycle 永遠正確），拿掉「第 0 層＝換代」的隱含約定；暫存深度是具名欄位 `GPUTarget::scratch`。2D array 不能直接畫的原因是 SDL 的限制（偏離表）。
- **純粹 S3（部分）**：判「讀 view 貼圖」收成 `ShaderAbi::SamplesViewTextures` 一處。**交主會話**：內容的材質少給 5 張貼圖時會被讀成「讀 view 貼圖」，根治要 shader 的資訊明說（ABI）。
- **純粹 S5、設計 N3**：開關改成 `ViewTextures.hlsli` 定義的 `GYO_SAMPLES_VIEW_TEXTURES`；漏 include `Shadows.hlsli` 時編譯失敗，不再無聲地沒有陰影。
- **純粹 S7、設計 S3**：「Aabb 經矩陣取外框」收成 `Math::Transformed`（`Aabb.hpp`），visibility 的 `WorldBox` 改呼叫它；點集合取外框用 `Math::Expand`。
- **純粹 S9（部分）、設計 N7（部分）**：每盞光算一次各 item 的光空間外框（`LightSpaceBounds`），光空間存在光那一層，不再每個 cascade 存一份、每個 item 每層重算。
- **純粹 S10**：陰影 array 只增不減。
- **設計 S4**：`CascadeShadowConfig{}` 的預設＝builder 的預設（同 Bevy 的 `Default`）；沒有元件時用它。
- **設計 S6、不一致第 4 點**：補「兩台相機共用 array、各自 Prepass 從第 0 層畫」（`[re-shadow-cameras*]`）與「相機背後但在盒內的投影」（`[sh-casts-behind]`）。
- **nit**：拿掉 `ViewDirectionalLight` 的建構子、呼叫端補 `std::nullopt`（純粹 N4、設計 N1）；`layers` 一詞分成 `renderLayers`／`arrayLayers`（純粹 N1）；預設值只寫一處（`DirectionalLightShadowMap{}.size`、builder，純粹 N2）；`PbrSurfaceOf` 預設受陰影（純粹 N5）；備用貼圖的建立抽成函式、常數具名（純粹 N6）；System 名稱常數（純粹 N9）；測試變數 `near` 改名（純粹 N10）。

沒修的與理由：
- **純粹 S4、設計 N6**（暫存器表）：要把 view 貼圖移到材質貼圖之前，是第 1.2 節第 1 點的 ABI 順序，交主會話。
- **純粹 S6**：超過 4 層截斷同 Bevy（`take(MAX_CASCADES_PER_LIGHT)`）；角算不出來只在相機無效時發生（近界大於 0）。
- **純粹 S8**（只有 Opaque 投影）、**純粹 S11**（depth clamp 全域）：Engine 的規則、作者的選擇，交主會話（前者連同設計 S1）。
- **純粹 S9、設計 S2**（instanced 分組兩份）：C4 的 prepass 是第三個使用者、鍵由它定，屆時抽成共用函式；skinned 的頂點每層複製一份，CPU 蒙皮的路徑才有，接受。
- **純粹 S10**（`ShadowMaps` 拆成兩個 Resource）：只有一個 System 寫、一個讀，拆了沒有好處。
- **純粹 N3**（`LightingLimits.h` 名不副實）：改檔名牽動 C2～C4 的 include，C 段收尾時再看。**N7、N8**：256 是 Vulkan 的保證值、2 的冪次同 Bevy；plane／array 不分型別，審查者也不建議加檢查。**N10** 其他：累加成一個 bool、`Device()` 的複本，照既有寫法。
- **設計 N4**（佔位函式的位置）、**N9**（相機設定由哪個 Module 抽）：C3、C4 動工時定。
- **L4 的 location 9 反射**（不一致第 5 點）：`EmbeddedShader` 只帶資源數、不帶 vertex input，沒有可讀的反射；由 `[gs-not-receiver]` 的像素守。
- **設計 S5**（D3D12、Metal 上的複製膠水）：交主會話放進合併核准。

### 2.11 再審後的處理（2026-12-03，純粹 Code Review `pure-code-review-b24aa4113.md`，範圍 `998a2b40b..b24aa4113`）

- **B1 成立，已修**：`Create` 上傳白貼圖後不等 GPU，`MakeViewFallbacks` 以 `cycle=false` map 同一個 transfer buffer 並清零；SDL 的 Vulkan 後端在 `cycle=false` 時直接回同一塊常駐映射的記憶體（`SDL_gpu_vulkan.c:8701-8711`），上傳尚未執行時白貼圖可能讀到 0（`SDL_gpu.h:331-335`：不想覆寫還沒上傳的資料就要 cycle）。改成 cycle（同每幀的路徑，`GPUDevice.cpp` 的 `ApplyAsks`）。**沒有寫成會失敗的測試**：這是 CPU 寫入與 GPU 執行的時序競態，取決於驅動何時執行第一個 command buffer，Lavapipe 上沒有可控的重現方式；證據是上面的 SDL 原始碼行號。
- **S1，已修**：備用貼圖是一個值（`ViewFallbacks`，`std::optional`），建立途中以 RAII 持有、成功才交出；`AppendViewTextures` 自己回拒絕理由。錯誤的寫法跟同檔其他 helper 一樣用 `bool` 加 `std::string&`（`Base::Result` 要 CodedError）。
- **S2，部分**：裝置加 `GPUDevice::ViewTexturesRefused()`，可一次查到「沒有備用貼圖」與原因；GPU 測試 `[gs-fallbacks]` 確認 Lavapipe 上建得出來。**沒做**各格獨立：shader 宣告全部五格，一個 draw 要五格都綁才能畫，各自獨立沒有好處（五格 ABI 由使用者定）。注入失敗的測試要加測試用的鉤子，不加。
- **S3，已修**：`Pbr.hlsli` 在 `GYO_SAMPLES_VIEW_TEXTURES` 下自己 include `Shadows.hlsli`。
- **S4**：交使用者（五格 ABI）；暫時的寫死值已命名（`kNoPointShadowDirection` 等）。
- **S5，已修**：每盞光一次的 `CastersFor`（`ShadowCaster{item, lightBounds}`，連同投影的條件一起只判一次）；`ShadowPassFor` 只判盒子（`Reaches`），兩條平行 span 與斷言拿掉。
- **S6，已修**：`ExtractedLight` 的陰影改成 `std::optional<ExtractedShadow>`，只有開陰影的方向光才有；拿到預設值只剩 `CascadeShadowConfig{}` 一條路（`CascadeShadowConfigOf` 不再有預設引數）。
- **S7，已修**：`CascadesFor` 收光的空間當參數，`PlanShadows` 算一次、存一份。
- **S8**：交主會話（記憶體策略是否給作者選）；預設維持只增不減。
- **S9，不改**：計畫裡的光索引來自同一個函式，對不上是程式錯誤（斷言）；相機的 `i < size` 是 `Queue3dPasses` 既有的寫法（`CameraPasses` 由 camera_render 建、可能沒有），兩者語意不同。
- **nit**：`TransformBox(matrix, box)` 改名、補 math 的測試、加 `BoundsOf`（N1、N3）；visibility 拿掉沒用的 include（N2，`WorldBox` 是 visibility 已測的公開函式，保留為轉呼叫）；`ShadowMaps::arrayLayers` 與區域變數改名（N5）；`RenderLayers{}.mask`（N6）；`GYO_NO_SHADOW_LAYER`（N7）；target 擁有的貼圖只列一處 `TexturesOf`（N11）；`QueueShadowPasses` 提前 return（N12）；兩個相鄰的 `#ifdef` 合併（N13）。不改：N4（五面的比較寫明近面不比，比改寫成 `Overlaps` 清楚）、N8（兩個 optional 的關係要重排資料，收益小）、N9（`std::nullopt` 明寫、沒有警告）、N10（計畫多帶盒子，轉成 view 只有一處）、N14（Engine 的陰影 pass 永遠清，碰不到）、附帶的 local box 合成矩陣（`Extracted3dItem` 只帶世界外框，改要動抽取）。

### 2.12 第三輪純粹審查後的處理（2026-12-03，`pure-code-review-5b5e9d6a8.md`，範圍 `42d040466..5b5e9d6a8`；0 blocker、11 should、10 nit；主會話定為 C1 最後一輪）

- **這一輪修的**（主會話指定）：
  - S1：`ShadowCaster` 直接持有 `const Extracted3dItem*`（這一幀的 item 活得比它久），`ShadowPassFor` 只收 casters，平行的 span 與裸索引拿掉。
  - S2：備用貼圖的成敗是一個 `Base::Result<ViewFallbacks, DeviceFailure>`；`AppendViewTextures` 失敗時自己寫拒絕理由；對外是 `GPUDevice::ViewFallbacksRefused()`（`std::optional<std::string_view>`，名字和欄位一致）。
  - S3：建立途中以 `std::unique_ptr` 加 deleter 持有，成功時 `release()`。
  - S7：沒有陰影只用 cascade 數 0 表示，拿掉 `GYO_NO_SHADOW_LAYER`（shader 的選層迴圈本來就處理 0）；判定 `[rd-abi-shadow-none]` 跟著改成只看 cascade 數。
  - S9：`BoundsOf` 只收非空的固定長度陣列（`static_assert`）。
  - S11：`CascadeShadowConfig` 的預設建構子委派給 `CascadeShadowConfigOf(CascadeShadowConfigBuilder{})`，只有一條路（照 Bevy 的 `Default`）；測試的 builder 案例改用 `CascadeShadowConfigOf`，預設另成一條 `[sh-config-default]`。
  - nit：N1（`layersNeeded`、`allocatedLayers`）、N2 的一半（`Extracted3dItem::layers` 也用 `RenderLayers{}.mask`；`ExtractedLight` 的在 `Lights.hpp`，引 `Drawables.hpp` 會反向依賴，不改）、N5（view 貼圖以具名格號填）、N6（隨 S2、S3 消失）、N7（診斷的 `CHECK` 放在 `REQUIRE` 前、helper 的預設用 `DirectionalLightShadowMap{}.size`、`std::numbers::pi_v`、測試名大小寫）。
- **併進五格 ABI 那題、等使用者**：S5（`PointShadow` 的佔位、靠計數判 ABI）、S6（include 順序巨集，Null Object 的做法）。
- **記成 RC、不在 C1 做**：S4（RC-C1-5）、S8（RC-C1-6）、S10（RC-C1-7），見第 2.6 節。
- **不改的 nit**：N3（`WorldBox` 是 visibility 已測的公開函式、有它的突變）、N4（同第 2.11 節）、N8（沒有量測；相機多半一台）、N9、N10（既有寫法）。

### 2.13 合併核准要交使用者的五題（2026-12-03）

**使用者 2026-12-04 的答案**（side chat 轉主會話，HANDOFF `v8-arch-gyo2-render-c1-q1-blend-shadow`、`v8-arch-gyo2-render-c1-q2-q5`）：Q1 A、Q2 A、Q3 C、Q4 C、Q5 B。各題下面的「答」是定下的事；Q3、Q4 的實作在第 2.14 節。

1. **混合物件投不投影**（設計審查 S1、純粹 S8）
   - 機制：GYO 的陰影 pass 只畫 `blend == Opaque` 的網格；Bevy 讓混合材質照樣投影，靠材質的 prepass fragment 丟掉幾乎透明的片段（`light.rs:2585-2591`、`pbr_prepass_functions.wesl:28-33`）。
   - A（現狀，建議）：維持只投 Opaque，登記偏離；GYO 的深度 pass 沒有材質的 fragment stage，照 Bevy 會投出實心的影子。E0、C4 有材質的 prepass variant 後再照 Bevy（RC）。
   - B：現在就讓混合物件投影（玻璃投實心影）。
   - 證據：偏離表那一列、第 2.10 節。
   - **答：A**。偏離表那一列改寫成「預設值照 Godot，和 Bevy 相反」（附兩家的檔名與行號）；「每個物件投不投影」的開關記成 RC-C1-8，排在 C2 以後（E0／C4 讓陰影 pass 能讀材質之後）。
2. **depth clamp 是所有 mesh pipeline 的設定**（純粹 S11）
   - 機制：SDL 的 `enable_depth_clip` 零初始化即 clamp，D3D12 不論設定一律 clamp（`SDL_gpu.h:1826-1829`）（2026-12-27 更正：D3D12 可以 clip，見第 2.13 節 Q2）；C1 只是明寫。相機的畫面因此不裁 far 之外的深度（夾在 far）。
   - A（建議）：維持全域 clamp（三平台本來就一致；D3D12 也做不到 clip）。
   - B：做成 `PassDepth` 的屬性、只給陰影 pass；但 D3D12 上相機的 pass 仍會 clamp，三平台不一致。
   - 證據：偏離表、第 2.9 節第 1 點。
   - **答：A**。維持全域 depth clamp。理由：三平台一致，SDL 預設也是 clamp（`SDL_gpu.h:1826-1829`）。
   - **2026-12-27 更正**（`v8-arch-gyo2-portal-near-clip`，使用者核准）：上面的「D3D12 不論設定一律 clamp」「D3D12 做不到 clip」是錯的前提。`SDL_gpu.h` 那段說的是 clip 之外**還會** clamp（clamp+clip），不是不 clip；SDL 的 D3D12 後端照設定寫 `DepthClipEnable`（`SDL_gpu_d3d12.c:3068`）。所以三平台都能逐 pipeline 選（這是讀原始碼得到的，沒有在 D3D12 上跑過）。陰影 pass 要 clamp 的理由不變；改的是相機：`nearClipPlane` 生效的相機，`Pass3D` 與它的 prepass 裁切（`clipDepth`），其他相機仍 clamp。第 2.3 節末的偏離表、第 2.9 節第 1 點、第 3.7 節第 5 點寫的「一律 clamp」「沒有開關」，都以這一點為準。
3. **五格 view 貼圖 ABI 的成本**（純粹 B1 剩餘、第二輪 S3、S4、第三輪 S5、S6）
   - 機制：第 1.2 節第 1 點定下「打光的 shader 宣告全部五格或都不宣告」，後端以「取樣器數＝貼圖數＋5」判斷；DXC 會剝掉沒讀的資源，所以 C1 只有陰影一格有生產者時，其他四格每 pixel 仍各讀一次（佔位）、裝置要建得出備用貼圖、內容的材質少給 5 張貼圖會被誤判、暫存器表要手寫 12 組、`Pbr.hlsli` 以巨集切換。
   - A（現狀）：維持五格，C2～C4 填值時換掉佔位。
   - B：只留陰影一格，其他格在 C2～C4 各自加（ABI 改四次，遊戲 shader 跟著改）。
   - C：shader 明說自己讀不讀 view 貼圖（shader 的資訊或 variant 旗標），不靠計數；可配合 Null Object 讓沒有 view 貼圖的 shader 用同名的常數版本、`PbrLight` 不必 `#ifdef`。要改 ABI 與 shader 工具。
   - 證據：第 2.10～2.12 節、三份純粹審查。
   - **答：C**。shader 用旗標明說讀哪幾格，不再用「取樣器數＝貼圖數＋5」數；沒讀的格不綁、不讀；ABI 與 shader 工具一起改（第 2.14 節第 1 點）。
4. **陰影 array 只增不減**（第二輪純粹 S8）
   - 機制：需要的層數變少不重做，直到沒人要或大小改變；短暫出現 16 層、2048² 的 32 位元深度會長期佔約 256 MB。
   - A（建議）：維持只增不減當預設，不開放選項（方向光最多 40 層；C2 聚光加入時再看）。
   - B：做成策略（例如低於需求 N 幀後縮回），交作者選。
   - 證據：第 2.10 節、`EnsureShadowArray`。
   - **答：C，照 Bevy**：每幀照需要的層數取用，連續 `kCachedTargetFrames`（3）幀沒取就放掉；不開放策略選項；`EnsureShadowArray` 改成照描述取用的快取 `RenderTargetCache`，C2、C3 也用它（第 2.14 節第 2 點）。
   - **作者的優化空間**＝C1 已有的三個開關；搭配上面的快取，把值調小之後記憶體會真的回收：
     - `DirectionalLight::shadowMapsEnabled`（`Lights.hpp:38`；Bevy 的 `shadow_maps_enabled`，`directional_light.rs:93`）：關掉＝這盞光不佔層。
     - `CascadeShadowConfigBuilder::numCascades`（`Lights.hpp:47`；Bevy 的 `num_cascades`，`cascade.rs:73`）：減少＝這盞光佔的層數變少。
     - `DirectionalLightShadowMap::size`（`Lights.hpp:85-86`）：調小＝每層的大小變小。
5. **D3D12、Metal 上沒驗證「暫存深度＋複製」**（設計審查 S5、L7）
   - 機制：SDL_GPU 3.4 不讓 2D array 當深度目標，陣列的每層畫在 2D 暫存深度再複製；CI 的 gpu 測試只在 Linux 的 Lavapipe 跑（`sdl_gpu.shadow` 3 案過）。Windows 的 D3D12 與 Mac 的 Metal 上，深度格式在「深度目標用途」與「只取樣用途」的貼圖之間複製，沒有實機結果。
   - A：合併前在 Windows 跑一次 `sdl_gpu.shadow`（要實機），Mac 的 L7 要從頭建 shader 工具（重的本機建置）。
   - B：合併，核准頁寫明「D3D12／Metal 未驗證」，留到主戰場 Windows 實機時確認。
   - 證據：偏離表、第 2.7 節。
   - **答：B**。C1 照現況合併，**D3D12／Metal 未驗證**（「暫存深度＋複製」只在 Linux 的 Lavapipe 跑過）。Windows 的 `sdl_gpu.shadow` 併進下次 Windows 實機的腳本，可以和 #404 K5 的 Windows 場次一起跑，時間由使用者排；Metal 只記錄。之後壞了照回歸處理。

### 2.14 合併前答案的實作（2026-12-04，Q3 C、Q4 C）

1. **view 的貼圖：shader 用旗標明說讀哪幾格（Q3 C）**
   - **shader 怎麼說**：在 include `ViewTextures.hlsli` 前定義 `GYO_MATERIAL_TEXTURES`（自己的貼圖數）與要讀的格的旗標：`GYO_VIEW_SHADOWS`（格 0）、`GYO_VIEW_POINT_SHADOWS`（格 1）、`GYO_VIEW_ENVIRONMENT`（格 2、3 一起）、`GYO_VIEW_AMBIENT_OCCLUSION`（格 4）。`ViewTextures.hlsli` 只宣告這幾格，照格的順序接在材質的貼圖之後、中間不留空，光的兩個 buffer 接在讀的格之後；暫存器從表裡挑（HLSL 的前處理器不能寫 `t[n+1]`）。`Shadows.hlsli` 的函式與 `Pbr.hlsli` 的各段也各自在旗標下，沒有旗標的 shader 不讀那一格。
   - **工具怎麼記**：shader 工具照名字（`viewShadows`、`viewPointShadows`、`viewEnvironmentDiffuse`、`viewEnvironmentSpecular`、`viewAmbientOcclusion`，`ShaderAbi::kViewTextureNames`）認出編譯後的 shader 讀了哪幾格，記成位元集合（bit s＝格 s）：內建 shader 寫進 `EmbeddedShader::resources.viewTextures`，遊戲 shader 寫進 shader 檔的 layout。工具拒絕三種 shader：view 的貼圖之後還有自己的貼圖、view 的貼圖不照格的順序、storage buffer 不緊接在讀的貼圖之後（宣告了某格卻沒讀：DXC 剝掉它，光的 buffer 留在空格後面，SDL 會綁錯位置）。「旗標」只寫在 shader 一處：工具從編譯結果讀回來，不在 CMake 或設定檔再寫一次。
   - **ABI**（`ShaderAbi.hpp`）：`ShaderResourceCounts::viewTextures` 帶位元集合；`MaterialMisfit` 改成「取樣器數＝材質的貼圖數＋讀的格數」、「位元不超出五格」；拿掉「讀 view 貼圖就要有 view 的 buffer」——旗標分格之後，只讀 AO 的 shader 不需要光（`[rd-abi-view-without-lights]`），讀陰影要 `GpuView` 由 shader 編譯保證（`Shadows.hlsli` 的函式收 `GpuView`）。`FullscreenMisfit` 多一條：全畫面的 pass 不讀 view 的貼圖。`SamplesViewTextures` 拿掉。
   - **資料形式**：shader 檔升 **version 3**（`ShaderLoader::kVersion`；layout 的貼圖名字之後多 `u32 view textures`；version 2 讀取失敗，`[sd-version-2-refused]`），`sdl_gpu.shader` 處理器的 `VERSION` 2 → 3（#399 的機制不動）。遊戲 shader 的 `layout.textures` 只有自己的貼圖（以前會把 view 的貼圖名字混進去，讀 view 貼圖的遊戲 shader 其實用不了；這次一起修掉）。
   - **後端**：`AppendViewTextures` 只綁旗標內的格，照格的順序；備用貼圖五格照舊。`standard*.frag` 只讀陰影：取樣器 4＋1、光的 buffer 在 `t5`、`t6`；第 1.2 節第 1 點的佔位讀取（點光的影子、AO、環境）不再發生。
2. **`RenderTargetCache`（Q4 C）**
   - 照 Bevy 的 `TextureCache`（`bevy_render/src/texture/texture_cache.rs:38-61`、`92-99`）：`Take(textures, desc)` 給一張這一幀還沒被取的、描述相同的 target，沒有就新建；`EndFrame` 每張的「距上次被取的幀數」加一、到 `kCachedTargetFrames`（3，Bevy 的 `frames_since_last_use < 3`）就放掉，並清掉「這一幀已取」。被取的那一幀算第一幀：取了之後連續兩幀沒取，第三幀結束時放掉。
   - render_world 的 Resource，`ClearRenderFrame` 在 `RenderTextures::EndFrame` 與 `RenderImages::EndFrame` 之後呼叫（放掉的 target 隨下一幀的要求送出）。
   - 陰影：`QueueShadowPasses` 每幀以 `ShadowArrayDesc(大小, ShadowLayersNeeded(計畫))` 取（`light.rs:1525-1538`）；一層都不需要時不取（偏離表）。`ShadowMaps` 只剩這一幀的 array 與計畫；`EnsureShadowArray`、`size`、`allocatedLayers` 拿掉。層數或大小變了＝描述不同＝另一張；舊的三幀後放掉，所以作者把第 2.13 節第 4 題的三個開關調小後，記憶體會回收（換的那幾幀新舊兩張並存，同 Bevy）。
   - C2 的點光 cube array、C3 的環境貼圖照同一條路取。
3. **判定的改動**（改判定的檢證五點；理由都是使用者 12-04 的答案改了機制）

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| `[gl-abi-resources]`（`plugins/sdl_gpu/tests/LightingTests.cpp`）：打光的 shader 取樣器 4＋5 | 內建 shader 的資源數和 ABI 一致 | 無：期待值 9 → 5 是 ABI 改的（Q3 C） | 多看 `viewTextures`＝只有陰影 | L4；`sdl_gpu.shadow` 的像素 | 期待值跟著 ABI |
| `[rd-abi-view-all]`、`[rd-abi-view-partial]`、`[rd-abi-view-without-view]`（C1 加的，未合併） | 接受規則 | 「部分格」從拒絕變接受（Q3 C 的本意）；「讀 view 貼圖要有 view 的 buffer」拿掉（理由見第 1 點） | 數目要和位元集合一致（`[rd-abi-view-count]`）、位元不超出五格（`[rd-abi-view-unknown]`）、全畫面不讀（`[rd-abi-fullscreen-view]`） | 工具拒絕「宣告了沒讀」（`sdl_gpu.shader_tool.process_view_unread`） | `tests/common/render/ShadowTests.cpp` |
| `[sh-array-made/kept/fewer/again/size/gone]`（C1 加的，未合併） | 陰影 array 的取用 | 「層數變少保留」改成「三幀後放掉」（Q4 C 的本意） | `[tc-*]` 七條：同幀不重複給、隔幀重用、描述不同另取、第三幀放掉 | `[re-shadow-*]`（extract 經快取取 array） | 同上 |
| `[sd-version-1-refused]` | 舊版的 shader 檔不讀 | 無 | 改看 version 2（`[sd-version-2-refused]`） | `[sd-unknown-version]` | `tests/common/render/ShaderDataTests.cpp` |

4. **測試與突變**：新增 `[sd-read-view-textures]`、`[sd-abi-view-unknown]`（loader）、`[gs-view-textures]`（工具處理的遊戲 shader，`plugins/sdl_gpu/tests/shaders/test_material_view.hlsl`）、`sdl_gpu.shader_tool.process_view_textures`／`process_view_unread`（工具）、`[sh-layers-needed]`、`[sh-array-desc]`、`[tc-*]`。突變另開兩份檔（`view_texture_mutations.json`、`target_cache_mutations.json`，D184：新機制的突變；C1 的 `shadow_mutations.json` 維持 15 個上限）。

### 2.15 Q3、Q4 後的純粹審查的處理（2026-12-04，`pure-code-review-1835a51c7.md`，範圍 `3120961c8..1835a51c7`；0 blocker、9 should、9 nit；主會話的決定在 gyo2 HANDOFF `v8-arch-gyo2-render-c1-q3q4-review`，不再複審）

1. **S1 備用貼圖逐格**：`MakeViewFallbacks` 分開做每一格（方向光的陰影 2D array、點光的 cube array、環境的 cube（格 2、3 共用）、AO 用白貼圖），各自記成敗（`ViewFallback{texture, refused}`）；某格做不出來時，只有讀那一格的 draw 被拒絕並計數，沒讀它的 shader 照畫。對外 `GPUDevice::ViewFallbackRefused(slot)`（取代 `ViewFallbacksRefused()`）。守衛：`[gs-fallbacks]` 逐格。
2. **S2 暫存器由 shader 工具給**：`ViewTextures.hlsli` 的前處理器階梯拿掉，改成一律宣告五格，暫存器用 `GYO_VIEW_TEXTURE_<格>`／`GYO_VIEW_SAMPLER_<格>`，光的兩個 buffer 用 `GYO_LIGHTING_VIEW_REGISTER`／`GYO_LIGHTING_POINTS_REGISTER`，都由工具以 `-D` 給。工具先用佔位（從 64 起）編一次，照名字反射出 shader 自己的貼圖數與讀了哪幾格，再把讀的格緊接在自己的貼圖之後、光的 buffer 緊接在讀的格之後，重編一次；沒讀的格 DXC 剝掉，不佔位置。所以「宣告了沒讀就拒絕」與「view 的貼圖要照格的順序、要在自己的貼圖之後」兩條拒絕拿掉（工具自己排，排不錯）；`Pbr.hlsli` 的旗標（`GYO_VIEW_SHADOWS`、`GYO_VIEW_AMBIENT_OCCLUSION`、`GYO_VIEW_ENVIRONMENT`）只決定 Pbr 自己讀什麼，不再決定宣告。沒有改成固定五格（那是使用者沒選的 Q3 A）。
3. **S3 從距離 0 切 cascade**：`CornersAt` 在 z＝0、w＝0（perspective 相機自己的點）時回四個角都在相機上（同 Bevy 在 0 的角）；切不出的 cascade 只略過自己（`continue`），不再讓整盞燈沒有影子；`CascadeShadowConfig` 改成 class，唯一的建構路徑檢查「有 bound、最小距離 ≥ 0、overlap 在 [0, 1)、bound 從最小距離之後遞增」（Programmer Error，Bevy 的 builder 斷言 `cascade.rs:99-123` 收進 config 本身）；切不出的 cascade 照 `LightsDropped` 的做法計數：`CameraShadows::cascadesDropped`，加總給 `MeshRenderStatus::ShadowCascadesDropped()`。守衛：`[sh-config-made]` 與 `GYO_CHECK_ASSERTS` 七條、`[sh-cascade-minimum-zero]`、`[sh-cascade-minimum-zero-camera]`、`[sh-plan-none-dropped]`、`[sh-plan-dropped]`、`[re-shadow-none-dropped]`（接線）。
4. **S4 不改**：所有相機共用一張陰影 array、各自從第 0 層開始，**照 Bevy，依賴 pass 順序**（`bevy_pbr/src/render/light.rs:1427-1458` 取各 view 的最多 cascade 數、`:1531` 一張貼圖、`:1757`、`:1824` 每個 view 從 0 開始；正確性靠 render graph 的順序：每台相機在自己的 Prepass 畫，前一台相機讀完之後才覆寫）。
5. **S5 每層各自記「有沒有畫面」**：`FrameDraws` 以 `(target, layer)` 記這一幀畫過的層，`GPUTarget::layerPictures` 記每層有沒有畫面，`Commit` 逐層交回；陣列的 pass 在 `EnsureDepth(scratch)` 成功之後才 `BeginWrite(t, layer)`（暫存深度做不出來時那一層沒開始畫）。選 `(target, layer)`，不選「陣列的 pass 一律清」：保留作者讓某層接著上一個 pass 畫的機制。守衛：`[gd-draws-layer-clears]`、`[gs-layer-kept-cleared]`。
6. **S6 綁定時看 target 的形狀**：view 的陰影 array 是平面的 target（或平面的貼圖）時，讀它的 draw 拒絕並計數（`[gs-array-plane]`）；陣列的 target 當材質、2D、全畫面的平面貼圖時拒絕並計數（`[gs-array-as-texture]`）；陣列在這裡沒有 GPU 貼圖或沒有畫面時綁備用的（沒有影子），原因寫進 `lastRefusal`（`[gs-array-fallback-said]`、`[gs-array-fallback-lit]`），不拒絕 draw。
7. **S7 一份清單**：新檔 `engine/render/ViewTextures.h`（純 C 的 X-macro `GYO_VIEW_TEXTURE_LIST(X)`：格、名字、HLSL 的貼圖型別、取樣器型別），`ShaderAbi.hpp`（`kViewTextures`、`kViewTextureNames`，static_assert 對齊格號）、shader 工具、`ViewTextures.hlsli` 都讀它；`LightingLimits.h` 的 `GYO_VIEW_TEXTURES` 拿掉。逐格比對的測試：`plugins/sdl_gpu/tests/shaders/test_view_slot_0..4.hlsl` 各讀一格，`[gs-view-slot]` 檢查工具記的位元與資源數。
8. **S8 移到 F 效能批**：RC-C1-gpuview-size：`GpuView` 3904 bytes，shader 裡以值複製與傳遞；量過再決定（例如以參照或拆 buffer）。
9. **S9 不改名**：`LightingLimits.h` 剩下光的上限、陰影過濾的值、instance 的「不收影子」位元，都是打光與陰影路徑上 C++／HLSL 共用的值；不屬於這裡的 view 貼圖數已搬到 `ViewTextures.h`。
10. **nit**：
    - 採用：1 的 include guard 當旗標（`Pbr.hlsli` 一律 include `ViewTextures.hlsli`、`Shadows.hlsli`，旗標明寫）；3 的 sentinel（`ViewFallback` 帶原因字串，S1 一起改）；9 的 SPIR-V 解析兩次（`Result::reflection` 留著重用）；另外拿掉 `Shadows.hlsli` 的點光影子佔位（C2 再加）。
    - 不改：1 的 `PbrSurface` 兩段式初始化、2、3 的 `MakeLayeredTexture` 與 `HeldTexture` 的風格、4、5、6、7、8、9 的其餘：都不影響這次的機制，留給之後整理；5 的「`CastersFor` 每台相機重算」併入 F 效能批一起量。
11. **實作中發現的錯**：S5 第一版寫成 `pass.clearDepth || BeginWrite(...)`，清的 pass 被短路、沒記成畫過（下一個保留深度的 pass 會被當成沒畫面而清掉）；改成先 `BeginWrite` 再合併。既有的 `[gd-tested]`（Lavapipe）會抓到，沒有另加測試。
12. **判定的改動**（改判定的檢證五點；理由都是 S2、S6 改了機制）

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| `sdl_gpu.shader_tool.process_view_unread` | 光的 buffer 綁在 shader 讀的位置 | 「宣告了沒讀」從拒絕變接受（工具排暫存器，沒讀的不佔位置） | 無 | `[gs-view-slot]` 五格、`process_view_textures`、`[gl-abi-resources]`、`sdl_gpu.shadow` 的像素 | `plugins/sdl_gpu/shader_tool/CMakeLists.txt` |
| 工具的「view 貼圖之後不能有自己的貼圖」「view 貼圖照格的順序」 | 同上 | 拿掉（位置由工具給，寫不錯） | 無 | 同上；`process_texture_gap`（自己的貼圖不留空）照舊 | `plugins/sdl_gpu/src/adapters/sdl/ShaderTool.cpp` |
| `[gs-fallbacks]` | 備用貼圖做得出來 | 無 | 從一個總結果變成逐格 | `[gm-view-drawn]` | `plugins/sdl_gpu/tests/ShadowTests.cpp` |
| `[gd-draws-*]` | 一幀內第一次畫才清 | 無 | 以層為單位（`[gd-draws-layer-clears]`） | `[gs-layer-kept-cleared]` | `plugins/sdl_gpu/tests/PhaseTests.cpp` |
| 材質、2D、全畫面的貼圖；view 的陰影 array | 綁的貼圖型別和 shader 宣告的一致 | 無 | 新增拒絕：陣列當平面貼圖、平面當陰影 array | `[gs-array-*]` | 同上 |

13. **測試與突變**：新突變檔 `tests/common/render/view_fallback_mutations.json`（10 個：S1 一、S3 三、S5 二、S6 四；D184 的相關突變，`shadow_mutations.json` 維持 15 個）；既有六個 find 跟著程式改（`g3-texture-missing-not-counted`、`gd-depth-pass-picture-not-given`、`gd-receipt-drawn-not-given`、`gd-draws-begin-ignores-frame`、`sh-near-overlap`、`gt-feedback-drawn`）。S2、S7 的工具是 mutation runner 之外的 host 程式，由工具的 CTest 與 `[gs-view-slot]` 守。
14. **D184 相關突變（2026-12-04，Linux 主機恢復後，head `9211bf0b7`）**：範圍 `445d30f8d..9211bf0b7`（Q3、Q4 與這次修正），選新檔、find 在改動行上、殺它的測試 case 被改的，共 49 個，**49／49 killed**（`render_mutations` 5、`phase_mutations` 5、`shader_asset_mutations` 5、`shadow_mutations` 10、`target_cache_mutations` 6、`target_mutations` 2、`view_fallback_mutations` 10、`view_texture_mutations` 6）。第一次跑有 8 個沒算 killed，都是突變檔本身的寫法，程式與測試沒改：`view_fallback_mutations.json` 的 6 個 `cases` 含逗號（doctest 的 `-tc=` 以逗號分隔，一個 case 都沒跑），改成 `*` 前綴；`vt-resources-of`、`vt-loader-unread`（1835a51c7 加的，當時沒跑）在 loader 的拒絕就停下、到不了 `[sd-read-view-textures]`，expect 改成實際的拒絕原因。另有 2 個 find 在這次之前就失效（`sa-tool-variants-not-compared`、`sa-tool-samplers-not-checked`），不在這次範圍，沒跑。同一次容器的 `ctest -R "^(render|sdl_gpu)\."` 30／30 過（含 gpu，Lavapipe）。

## 3. C2 小宣告：點光的 cube shadow、聚光的陰影（`render-shadow-point-spot`）

### 3.1 查到的事

**〔源〕Bevy**：
- **元件**：`PointLight` 的 `shadow_maps_enabled`（false）、`shadow_depth_bias` 0.08、`shadow_normal_bias` 0.6、`shadow_map_near_z` 0.1（`bevy_light/src/point_light.rs:150-154`）；`SpotLight` 的 0.02、1.8、0.1（`spot_light.rs:140-144`）。`PointLightShadowMap{size}` 預設 1024（每一面，`point_light.rs:180-191`）；聚光的大小跟 `DirectionalLightShadowMap`。
- **貼圖**：點光是一張 `count × 6` 層的 Depth，當 `CubeArray` 取樣（WebGL2、iOS 模擬器退成 `Cube`），面的層號 `light × 6 + face`（`render/light.rs:1476-1522,2170`）；點光最多 `max_texture_array_layers / 6`（`:1157,1215-1219`）。聚光接在方向光的 cascade 後面（`:2272`），最多 `layers − 方向光的層`（`:1248-1254`）。
- **面的順序**：+X、−X、+Y、−Y、+Z、−Z；Bevy 的世界是右手，cubemap 空間是左手，所以 ±Z 兩面的 target 對調（`bevy_camera/src/primitives.rs:338-376`）；面的旋轉 `looking_at(target, up)`，忽略光自己的旋轉（`light.rs:1126-1129,2154-2156`）。
- **投影**：點光 `perspective_infinite_reverse(π/2, 1, near_z)`（無限遠的 reverse-Z，`light.rs:2158-2162`），剔除的遠面放在 `range`（`point_light.rs:259-264`）；聚光 `perspective_infinite_reverse(2 × outer_angle, 1, near_z)`（`spot_light.rs:202-205`）。
- **渲染側**：點光 6 面、聚光 1 面的 view **各相機共用**（`create_point_shadow_maps`、`create_spot_shadow_map`，`light.rs:2130-2340`）；每面以球再以視錐剔除（`bevy_light/src/lib.rs:517,589-640,680-728`）。
- **shader**（`shadows.wesl`）：點光 `fetch_point_shadow` 以 Chebyshev 距離（三軸的最大值）重建深度、偏移 `normal_bias × dist × N + depth_bias × 朝光`（`:17-67`），CPU 端 normal bias 乘 `2 / size × √2`（`light.rs:453,569-571`）；聚光 `fetch_spot_shadow` 以光的前方重建基底、`depth = near_z / −z`、讀 array 的 `light + offset` 層（`:69-132`），normal bias 乘 `2 tan(outer) / size × √2`（`light.rs:689,708-710`）。cube 的 Gaussian 是 8 個點（D3D 的 MSAA 位置）乘高斯權重、半徑 `0.003 × dist`（`shadow_sampling.wesl:75-99,415-453`）。

**〔源〕Godot**：點光預設 `SHADOW_CUBE`，但畫完再轉成 shadow atlas 裡的兩個雙拋物面（`render_forward_clustered.cpp:2817-2887`）；atlas 4096、四個象限分 4／4／16／64 格（`scene/main/scene_tree.cpp:2191-2197`）。

### 3.2 前提

同 C1（第 2.2 節）：投影、排法、取樣是〔Engine〕；開不開、bias、大小是〔作者〕。

### 3.3 設計（卡片判）

**例子**：PvP 的走廊，三盞 `PointLight{intensity: 800, range: 6, shadowMapsEnabled: true}`、一盞手電筒 `SpotLight{shadowMapsEnabled: true}`。每幀：`QueueShadowPasses` 給每盞點光 6 個 `PassDepth`（寫點光 cube array 的 `light × 6 + face` 層）、給聚光 1 個（寫方向光那張 array、接在 cascade 後面的層），都放 `CameraPasses::beforeCameras`（各相機共用）→`standard.frag` 對點光以 Chebyshev 距離比較、對聚光以它的 `clipFromWorld` 比較。

1. **元件與 Resource**（照 Bevy）：`PointLight` 多 `shadowMapsEnabled`（false）、`shadowDepthBias`（0.08）、`shadowNormalBias`（0.6）、`shadowMapNearZ`（0.1）；`SpotLight` 多同名四個（false、0.02、1.8、0.1）；`PointLightShadowMap{size}`（來源 World 的 Resource，預設 1024，2 的冪次）。
2. **哪幾盞有陰影**：照 Bevy 不看相機——所有 `shadowMapsEnabled` 的點光照實體排、最多 **42**（256 層 ÷ 6）；聚光照實體排、最多「256 − 方向光的 cascade 層」。放不下的照樣打光、沒有陰影、計數（`ShadowMapsDropped`，C1）。
3. **點光**：Depth 的 cube array（第 1.2 節第 2 點），每面 `size × size`；6 面的 view：面的順序 +X、−X、+Y、−Y、+Z、−Z，**GYO 的世界是左手（math.md），和 cubemap 空間同手，±Z 不對調**（Bevy 對調是因為它的世界是右手）——以 L4 的「六個方向各擋一個箱子」定，不照抄 Bevy 的對調；投影 90°、近 `shadowMapNearZ`、**遠＝`range`**（GYO 不是 reverse-Z，無限遠在標準 Z 下精度不好；光在 `range` 外本來就是 0）。
4. **聚光**：寫方向光那張 2D array，層接在各相機最多的 cascade 層之後（Bevy 的排法）；投影 `2 × outerAngle`、近 `shadowMapNearZ`、遠 `range`，朝光的前方（+Z）。
5. **pass**：點光 6 個、聚光 1 個 `PassDepth`，放 `beforeCameras`（A2 預留的位置）；每面以投影物的包圍盒和「光的範圍球、該面的視錐」剔除；`NotShadowCaster`、混合的不投影（同 C1）。depth clamp 不開（透視的陰影不需要）。
6. **到 shader 的資料**：`GpuPointLight` 多：陰影的層號（−1＝沒有；點光是 cube 的序號、聚光是 array 的層）、`depthBias`、`normalBias`（照 Bevy 預先乘好）、近與遠（重建深度用）；**聚光多 `clipFromWorld`**（64 bytes）。`GpuPointLight` 64 → 144 bytes，256 盞是 36 KB（storage buffer，SDL 沒有這個大小的限制〔文〕）。
7. **shader**：點光照 Bevy 的 Chebyshev 距離與偏移、比較取樣 view 的貼圖格 1；聚光把偏移後的世界位置乘 `clipFromWorld`、取格 0 的那一層（同方向光的 2D 路徑，過濾用同一套）。過濾照相機的 `ShadowFilteringMethod`：`Hardware2x2` 一次；`Gaussian` 點光是 Bevy 的 8 點、聚光是 Castaño 9 次。

**偏離 Bevy 的地方**：

| Bevy | GYO | 理由 | 膠水 |
|---|---|---|---|
| ±Z 面對調 | 不對調（測試定） | GYO 的世界是左手、和 cubemap 同手 | 無 |
| 點光、聚光的投影無限遠、reverse-Z | 遠＝`range`、標準 Z | math.md；無限遠在標準 Z 下精度差 | 重建深度的式子用近與遠 |
| 聚光在 shader 裡從前方重建基底 | 存聚光的 `clipFromWorld` | 少一套重建的式子、和方向光走同一條 2D 路徑；每盞多 64 bytes | 無 |
| 上限照裝置 | 點光 42、array 256 層 | 同 C1 | 計數 |

### 3.4 判定（合併前）

- **L1**（cpu，`render.data`）：點光、聚光的陰影欄位與 `PointLightShadowMap` 的預設（Bevy 的值）。
- **L2**（cpu，`render.pipeline3d`）：每盞有陰影的點光 6 個 `PassDepth`、層號 `light × 6 + face`、在 `beforeCameras`；6 面的 `clipFromWorld` 把 +X 方向的點投到 +X 面的中心（6 個方向各一）；聚光 1 個、層號接在 cascade 之後；超過 42／256 時多的沒有陰影、計數；範圍球外的投影物不在；`ViewLighting` 的點光帶層號、bias（預先乘好）、近與遠、聚光的矩陣。
- **L3**（cpu，`render.extract`）：抽四個陰影欄位與 `PointLightShadowMap`（沒有＝1024）。
- **L4**（gpu，`sdl_gpu.shadow`，Lavapipe）：**點光在中間、六個方向各放一個箱子、各在一面牆上投影：六面牆上影子的位置各在箱子後面**（±Z 不對調由這一案定）；影子裡的像素＝只有環境光（±2）；聚光一張：錐內箱子的影子；`range` 外沒有陰影也沒有光；`NotShadowCaster`。
- **L5**（gpu）：C1 的 `sdl_gpu.shadow` 與 B4 的 `sdl_gpu.lighting` 原樣通過。
- **L6**（Metal）：`sdl_gpu.shadow` 在 Metal 上跑一次，記 dev_log。
- **L7**：既有測試照過；第 3.5 節的突變全部 killed。

既有判定的改動：無（C1 的 `[gl-abi-resources]` 已改；`GpuPointLight` 的大小由新判定守）。

### 3.5 測試與突變

- **測試**：`tests/common/render/ShadowTests.cpp` 加點光與聚光的案；`plugins/sdl_gpu/tests/ShadowTests.cpp` 加約 5 案。
- **突變**：加進 `shadow_mutations.json`。改的條文：補 RD-21（點光與聚光）、補 RD-4，共 2 條，**門檻 10**。預定 10 個：面的順序換錯兩面；±Z 照 Bevy 對調；遠面不是 `range`；層號不乘 6；聚光的層不接在 cascade 後（和方向光撞）；Chebyshev 換成歐氏距離；點光的 normal bias 不乘 `2 / size`；範圍球的剔除拿掉近的一邊；點光的上限不計數；聚光的矩陣用錯角度（`outerAngle` 不乘 2）。
- 既有突變與在哪裡跑：同 C1（第 2.5 節）。

### 3.6 DI、RC、停止條件、不做

- **RD-21**（補）：點光的陰影是 Depth 的 cube array（`light × 6 + face`，左手、±Z 不對調，近 `shadowMapNearZ`、遠 `range`）、各相機共用、在 `beforeCameras` 畫；聚光接在方向光那張 array 的 cascade 之後；上限點光 42、array 256 層，放不下的計數。
- **RD-4**（補）：`GpuPointLight` 的陰影欄位與聚光的矩陣。
- **RC-C2-1**：只想給畫面附近的點光畫陰影（很多盞有陰影的燈、大多不在畫面裡）→ 照相機的視錐與距離選（Godot 的 atlas 依螢幕大小分格）。**部分在 C2 做**（第 3.8 節第 2 點）：只給相機收下的燈分配；依距離或螢幕大小選、作者的上限與優先順序仍在這裡（審查 M2：超額時的選擇固定是 entity 順序、上限是 API 容量 42 不是預算，1024² 的 42 盞約 1 GB 未實測、聚光的解析度綁 `DirectionalLightShadowMap`）。
- **RC-C2-2**：cube array 在某平台不支援 → Bevy 的退路（只有一個 `Cube`、只有一盞點光有陰影）。
- 停止條件：同 C1（第 2.7 節），另加：cube array 的深度目標或取樣在 Lavapipe／Metal 做不到 → 停下報實測；L4 的六個方向對不上、修兩輪還對不上 → 停下（先查別家）。時間 1.5 倍＝30 h。突變超過 10 個 → 停下。
- 估時：14～20 h（總宣告第 5.1 節是 12～18 h）。
- 不做：雙拋物面與 shadow atlas（Godot，RC-C1-3）；軟陰影（Bevy 的 `soft_shadows_enabled`，RC-C1-2）；PvP 開陰影。

### 3.7 實作補充（C2，2026-12-10）

程式和本節不一致時以程式為準；下面是實作時才定、或和第 3.3～3.6 節寫的不同的地方。

1. **`GpuPointLight` 64 → 160 bytes**（第 3.3 節第 6 點寫 144）：原有 64 bytes 之後是 `int4 shadow`（x＝點光的 cube 序號或聚光的 array 層，−1＝沒有；y＝種類，`kPointShadowCube` 0、`kPointShadowSpot` 1）、`float4 shadowBiases`（x depth bias、y 已乘好的 normal bias、z w＝點光的「距離換深度」兩個係數）、`float4 clipFromWorld[4]`（聚光的矩陣，四個 column）。宣告的「近與遠」換成「距離換深度」：點光的深度是 `z + w / m`（m＝面的軸向距離，Chebyshev），由 `DepthOfDistance(near, range)` 在 CPU 算好，shader 不重做投影；多出的 16 bytes 是種類與對齊。256 盞是 40 KB。聚光的矩陣放在 struct 裡（不另開陣列）：SPIRV-Cross 直接載入向量陣列成員會排錯（第 4.8 節 C3 的根因），整個 struct 載入是對的。
2. **cube array 也走暫存深度＋複製**（第 3.3 節第 3 點）：SDL 3.4 讓 cube array 當深度目標，但 Direct3D 12 後端為每一層做的 DSV 都是 `TEXTURE2D`、第 0 片（`SDL_gpu_d3d12.c:3598-3602`，#538 已記），畫哪一面都落在第一面。所以點光的 cube array 和方向光的 array 一樣只當取樣用，每面先畫在 2D 暫存深度再複製進那一層（`GPUTarget::shape`、`RecordPassDepth`）。RC-C1-5（「有層的 target 直接畫」）因此結案：兩種有層的 target 都不直接畫，SDL 修好之前不再分路。
3. **RC-C1-6、RC-C1-7 在 C2 做**：抽出的陰影改成依種類的 variant（`ExtractedShadow`＝`monostate`／`ExtractedDirectionalShadow`（bias＋cascade 設定）／`ExtractedPunctualShadow`（bias＋近面））；bias 分成作者單位的 `ShadowBiases` 與 shader 收的 `ViewShadowBiases`（已乘 √2、`2 / size`、`2 tan(outer) / size`），方向光的 `ViewDirectionalShadow` 也改用它（C1 的測試跟著改欄位名，判定的值不變）。
4. ~~**pass 的 `lodPosition` 是光的位置**~~（審查後改照 Bevy 用一台相機，第 3.8 節第 1 點）：點光與聚光的 view 各相機共用（`beforeCameras`），原本用光的位置選 LOD。
5. **depth clamp 照樣開**（第 3.3 節第 5 點寫「不開」）：C1 之後所有網格 pipeline 都 clamp、`PassDepth` 沒有開關（C1 第 2.12 節）；比近面還近的投影物畫在近面（擋光），在光後面的（clip w < 0）照樣被裁掉。`PointLight` 的近面註解照這個寫。
6. **哪幾盞有陰影另加一條件**：近面要在 (0, range) 之內（`PlanPunctualShadows`），不然沒有投影可畫；這種燈不算進 `ShadowMapsDropped`（不是沒位置，是設定畫不出來）。
7. **view 的貼圖格 1 開始用**：內建的 `StandardMaterial`（與 forward decal）讀格 0、1、2、3、4（＋decal 的 5），光移到 t9、t10。`GYO_VIEW_POINT_SHADOWS` 旗標。後端：格 1 綁 pass 的 `pointShadows`，必須是 CubeArray target、格 0 必須是 Array target，不是就跳過並計數（同 C1 的 `[gs-array-plane]`）；沒有 GPU 貼圖時綁備用的並寫原因。
8. **備用的陰影貼圖改成每一層都是遠面**（缺陷，C2 發現，也影響 C1）：C1 的備用 array 只有 1 層、備用 cube array 只有 1 個 cube；光的層號或 cube 序號 ≥ 1（第二個 cascade 起、聚光、第二盞點光）時讀出界，Metal 讀成 0（全黑）。改成 1×1 的 256 層 array 與 42 個 cube（`kFallbackShadowLayers`、`kFallbackPointShadowLayers`，約 2 KB），不改 shader。重現：`[gps-fallback-lit]`（改前失敗）、`[gs-array-fallback-layer]`；既有判定 `[gs-fallback-layers]` 的層數 1／6 → 256／252（守的性質「備用貼圖每層都是遠面」不變，讀的層變多）。
9. **突變照第 3.5 節的 10 個**：「範圍球的剔除」的判定原本用超出遠面的物件，遠面已經擋掉，剔除拿掉也抓不到；改成「在面的視錐內、但在範圍球外」（`[ps-casts-range]`）。「遠面不是 range」與「聚光不接在 cascade 後」各加一個判定（`[ps-plan-views]`、`[re-spot-after-cascades]`）。「Chebyshev 換成歐氏距離」在只畫遮擋物的場景裡比不出差別（地面不在 cube 裡），加 `[gps-depth-along-axis]`（地面正後方的一整片投影物不能遮到地面）。備用貼圖的缺陷沒有加突變（門檻 10，超過要停）；改前失敗的 `[gps-fallback-lit]` 是重現的證據。
10. **L4 的 GPU 場景**：沿用 C1 的 8×8 畫面，地面在 z 0.5、點光離地 1 單位；地面上不同像素落在不同的面（±X、±Y、+Z；−Z 用翻面的地面與另一側的光），每面一個不對稱的遮擋物，判「該面的像素只剩環境光、其他像素（含鏡像位置）都亮」。光與陰影都由 render 的 `ExtractLight`＋`PlanPunctualShadows` 產生（面、view、bias 和產品走同一條）。六面第一次就對齊（±Z 不對調得到確認）；第一次跑失敗是測試自己把畫面的 row 當成世界的 y（row 0 是 y 7.5）。`NotShadowCaster` 與「`range` 外」在 CPU 判（`CastersFor` 共用、`[sh-casts-not-caster]`、`[ps-casts-range]`），GPU 加 `NotShadowReceiver`、cube 序號、聚光的層、Gaussian、備用與錯形狀的 target。

### 3.8 審查後的處理（2026-12-10，設計審查 `design-review-c99f8b347.md`（Opus／high，0 blocker、4 should、5 nit）與純粹 Code Review `pure-code-review-c99f8b347.md`（Fable／high，高 2、中 6、低 7），主 checkout `build/evidence/v8-arch-gyo2-render-c2/`）

在 C2 改的：

1. **LOD 原點照 Bevy 用一台相機**（設計 S1、純粹 M2 之一；推翻第 3.7 節第 4 點）：Bevy 的點光與聚光陰影用 `ShadowLodOrigin`，沒有就用畫到視窗的相機、再沒有就任一台，同類取 entity 最小（`bevy_camera/src/camera.rs:818-861`、`bevy_light/src/lib.rs:751-800`）。用光的位置時投影物都在 `range` 內，幾乎永遠選最近一級，接收面與投影面的幾何不同，單相機也錯；卡片原本的理由（其他相機不一致）用光的位置也解決不了。改成 `PunctualShadowPlan::lodPosition`：有效 3D 相機中畫到主 target 的 entity 最小者，沒有就 entity 最小者；`ShadowPassFor(view)` 改收 `lodPosition`。`ShadowLodOrigin` 這種作者指定的 component 沒有加（要分畫面時再加）。判定 `[ps-plan-lod-main]`、`[ps-plan-lod-any]`。
2. **只給相機收下的燈分配陰影**（純粹 H1）：原本全 World 開陰影的燈依 entity 取前 42 盞，沒有相機看得到的燈也佔 cube、每幀畫 6 個 pass，`ShadowMapsDropped` 也算進它們。Bevy 只抽出有 view 看見的燈（`bevy_pbr/src/render/light.rs:469,601`）。抽出 `PointLightsFor(camera, lights, dropped)`（`LightsFor` 給相機的點光與聚光，`LightsFor` 自己也用它），`PlanPunctualShadows(cameras, lights, firstSpotLayer)` 只分配給至少一台有效 3D 相機收下的燈；沒有相機時什麼都不畫。判定 `[ps-plan-seen]`、`[ps-plan-no-camera]`。
3. **陰影種類的常數放進 `LightingLimits.h`**（設計 S2、純粹 M1）：`GYO_POINT_SHADOW_CUBE`、`GYO_POINT_SHADOW_SPOT`，`ShaderAbi.hpp` 與 `Pbr.hlsli` 都引用它（RD-4 的同一份 ABI）。
4. **`LightsFor` 拿掉陰影參數的預設值**（設計 S3 之一）：呼叫端忘了傳時不再靜默沒有陰影；舊測試明寫 `{}`。S3 說「`ApplyShadows` 不論有沒有方向光陰影都設 `shadows`」不成立（它在沒有計畫的燈時先 return），兩個出口合成一個的部分記成 RC-C2-4。
5. **範圍球用 `Math::Sphere`／`Math::Overlaps`**（純粹 M4 第 4、5 點）：`Reaches`、`ShadowPassFor(view)` 收 `Math::Sphere`，拿掉手寫的球對 AABB。
6. **聚光的外角在抽出時夾在 π/2 以下**（設計 N2、純粹 L4 之一）：打光的錐和陰影的 view 用同一個角（Bevy `light.rs:674-686`）。內角超過外角的情況由原有的下限 `1e-4` 處理，不另夾。判定 `[ps-spot-clamp-light]`。
7. **聚光 view 的基底改用 Duff et al.**（設計 N3）：原本以 |y| < 0.99 切換 Y／X 當橫軸，方向跨過門檻時基底轉 90°；改成 Bevy 的 `orthonormalize`（`spot_light.rs:193-199`），只在正對 −Z 時不連續，和 shader 的 `PointShadowBasis` 同式。判定 `[ps-spot-basis-smooth]`。
8. 小處：`RenderCommands.hpp` 的備用貼圖註解（設計 N1）；後端錯誤訊息「is a plane」改成「is not an array target」（純粹 M6）；Gaussian 半徑命名為 `kPointShadowScale`（Bevy 的 `POINT_SHADOW_SCALE`，設計 N4、純粹 M2）。

驗證：第 1、2、6、7 點各用暫時的改動確認測試抓得到（改回舊行為：全部的燈都分配、LOD 不看 target、外角不夾、舊基底 → 都失敗），不加進突變目錄（門檻 10）。

記成 RC、不在 C2 做：

- **RC-C2-3**（設計 S4）：有層的 target 走「2D 暫存深度＋複製」的成本：1024² D32、42 盞點光時每幀約 252 次 4 MiB 的複製（約 1 GiB），陣列本身約 1 GiB VRAM（未量測）。Vulkan／Metal 可以直接畫，限制來自 SDL（D3D12 cube array 的 DSV #538、驗證層不讓 2D array 當深度目標）→ 成為問題或 SDL 修好時，只對受限的後端走複製。
- **RC-C2-4**（純粹 H2、M5，設計 S3 之二）：陰影掛到 view 的光有兩套（方向光依 index 的 `ApplyShadows`、點光依 entity 的 `LightsFor` 參數＋`ApplyPunctualShadowMaps`），`PunctualShadowPlan` 有兩份以 entity 對接的清單、`views`／`layers` 平行 vector、`kind` 用含 Directional 的 `LightKind`、三個幾乎相同的 variant → 下一批動陰影時收成一個 `ApplyShadows(lighting, cameraPlan, punctualPlan, maps)`、plan 拆成點光與聚光兩份。
- **RC-C2-5**（純粹 M3）：target cache 以精確層數比對，有陰影的燈數一變就換一張 cube array（舊的留 `kCachedTargetFrames` 幀）→ 動態燈多時容量向上取整（例如 2 的次方個 cube），只畫用到的層。
- **RC-C2-6**（純粹 M6、L1～L7 的整理）：`Sampled` 的 `shape` 與 `bool cube` 重疊（根源是 `TextureShape` 與 `TargetShape` 兩個 enum）、`AppendViewTextures` 的格子一段一段複製、數學的小重複（`BasisAt`／`LightFromWorld`、`DepthOfDistance` 再建一次投影）、預設值兩份（1024、2048、0.1）、命名（`ShadowMapsDropped` 與 `ShadowCascadesDropped` 分不出範圍、`kPointShadowSpot`）、近面不合法的燈不留紀錄（設計 N5）、測試手抄 `LightsFor` 的填法。

## 4. C3 小宣告：skybox、IBL（`render-sky-ibl`）

### 4.1 查到的事

**〔源〕Bevy**：
- **`Skybox{image, brightness, rotation}`**：相機上的元件，`image` 是 cube 的 `Image`、`brightness` 是 cd/m²、預設 `None`／0／單位旋轉（`bevy_light/src/probe.rs:242-271`；預設 0 會畫成黑的）；不影響打光，要打光得用 `EnvironmentMapLight`（`:238-239`）。抽取時亮度乘相機的 `Exposure`（`bevy_core_pipeline/src/skybox/mod.rs:79`）。
- **怎麼畫**：沒有頂點 buffer 的全畫面三角形，clip z 放在遠面、深度測試 `GreaterEqual`、不寫深度、不混合（`skybox/mod.rs:146-191`、`skybox.wesl:64-73`）；**在 `main_opaque_pass_3d` 裡、不透明與 alpha mask 之後、同一個 render pass**（`main_opaque_pass_3d_node.rs:83-110`），所以只在深度還是清除值的地方畫、在透明物之前。方向由 `view_from_clip`、`world_from_view` 反推（`skybox.wesl:29-44`）；取樣時 z 反號（「Cube maps are left-handed」，`:79-80`）。
- **cube 的來源**：KTX2／DDS 的 6 面自動是 cube（`bevy_image/src/ktx2.rs:288-291`）；PNG 要 `reinterpret_stacked_2d_as_array(6)` 再手動給 cube 的 view（`image.rs:1442-1470`、`examples/3d/skybox.rs:158-167`）；面的順序 +X、−X、+Y、−Y、+Z、−Z。CPU 的 `equirectangular_to_cubemap` 產 `Rgba16Float`、1 個 mip（`equirectangular.rs:44-86`）。範例的亮度 1000（`examples/3d/skybox.rs:83`）。
- **`EnvironmentMapLight{diffuse_map, specular_map, intensity, rotation, affects_lightmapped_mesh_diffuse}`**：預設強度 0（`probe.rs:116-148,224-233`）。要**預先濾好的一對**（Lambert 的 diffuse、GGX 的 specular），文件指向 Khronos 的 glTF-IBL-Sampler（`bevy_pbr/src/light_probe/environment_map.rs:22-31,39-43`）；specular 的 mip 數照檔案（`:235`）。
- **shader**（`environment_map.wesl`）：specular 的 mip＝`perceptual_roughness × (mip 數 − 1)`（`:161-162,242`）；diffuse 取 mip 0（`:182-186`）；specular 方向用 Frostbite 的主方向 `mix(N, R, f(roughness))`（`:189,403-407`）；z 反號、乘旋轉（`:87-93`）；組合用 Fdez-Agüera 的 multiscatter（`:321-333,373-388`），`F_ab` 預設是 Karis 的多項式（`pbr_lighting.wesl:526-539`；LUT 要 feature `dfg_lut`，預設不開）。**不取代 `AmbientLight`**：環境貼圖的光加上去之後環境光照樣加（`pbr_functions.wesl:735-756`、`probe.rs:52-54`）。
- **執行時濾波也有**：`GeneratedEnvironmentMapLight`（`probe.rs:276-303`）用 compute 從一張 cube 產 diffuse（32×32）與 specular（每個 mip 一次 GGX），輸出 `Rgba16Float`（`light_probe/generate.rs:49-60,400-403,950-1000`）；**每幀都重算、沒有變更偵測**（`:746-920`）；沒有 compute 或 storage 貼圖少於 6 時整個關掉（`:112-125`）。

**〔源〕Godot**：`Sky` 在執行時濾波，`radiance_size` 預設 256（`scene/resources/sky.h:61`），`process_mode` 自動選即時／分幀／高品質（`servers/rendering/renderer_rd/environment/sky.cpp:1013-1022`）；現在存成 octahedral map 的 2D array（`:1527-1557`）。

### 4.2 前提

| 項 | 前提 | 理由 |
|---|---|---|
| skybox 怎麼畫、環境貼圖怎麼進 shader（取樣、mip、組合） | **〔Engine〕** | 同 C1 |
| cube 貼圖的資料形式、讀檔 | **〔Engine〕**（image、render 的資料） | 公開的資料形式；和 F1 一份 |
| 預先濾波（從一張天空產 diffuse 與 specular 的 mip） | **工具**（建置時的處理器；Q-C3-1 已定 A） | 總宣告第 4.2 節：工具（AGENTS §1.7，只經資料形式交接）；Bevy 兩條都有 |
| 用哪張天空、亮度、旋轉 | **〔作者〕** | 遊戲的資料 |

### 4.3 設計（卡片判；濾波照已定的 Q-C3-1 A）

**例子**：PvP 的室外地圖，世界相機帶 `Skybox{image: sky_cube, brightness: 1000}`、`EnvironmentMapLight{diffuse: sky_diffuse, specular: sky_specular, intensity: 1000}`；三張圖是建置時由處理器從美術交的一張 `sky.hdr`（等距長方投影）烘出來的 KTX2。每幀：`ExtractCameraSettings` 抽兩個元件→`Queue3dPasses` 把環境貼圖放進 view 的貼圖格 2、3、強度與旋轉放進 `GpuView`、`Pass3D::skybox` 放天空→後端畫完不透明的 draw 後畫天空、再畫透明的；牆的 `standard.frag` 加上環境的 diffuse 與 specular（AO 與 SSAO 照 C4 遮）。

1. **元件**（`render` 的 `Drawables.hpp`；相機上；`world_render` 登記）：
   - `Skybox{image（ImageRef，要是 cube）, brightness, rotation（四元數）}`；`EnvironmentMapLight{diffuseMap, specularMap, intensity, rotation}`。
   - **預設亮度 1000**（Bevy 是 0）：§1.10「預設方便」——加了天空卻看不到是陷阱；1000 是 Bevy 範例用的值，在預設曝光（ev100 9.7，倍率約 0.001）下等於 1。沒有 `affects_lightmapped_mesh_diffuse`（沒有 lightmap，「空殼刪掉」）。
2. **cube 貼圖**（第 1.2 節第 5 點）：`TextureDesc` 能表示 6 層、cube、mip、`Rgba16Float`；`RenderImages` 照圖建（`ImageKey` 帶「當 cube 用」）；不是 cube 的圖給了 `Skybox`／`EnvironmentMapLight`：不畫、計數（Bevy 是 `warn_once` 後跳過，`skybox/mod.rs:261-281`）。圖的來源：KTX2（F1 的 reader，第 1.4 節第 1 點）；PNG 上下疊 6 面的也接受（Bevy 的 `reinterpret_stacked_2d_as_array`，LDR 的天空用；sRGB）。
3. **skybox 的畫法**（`Pass3D::skybox`，基盤）：`{texture, brightness × exposure, rotation, viewFromClip, worldFromView}`；後端在同一個 render pass 裡、**畫完「不混合且測深度」的 draw 之後、其餘的 draw 之前**畫一個全畫面三角形（z＝遠面、`LESS_OR_EQUAL`、不寫深度、不混合）。和 Bevy 一樣「只在沒被不透明物蓋住的地方、在透明物之前」。shader 兩個 variant：bytes 的目標照相機的曲線 tonemap 再編碼（同 `standard.frag` 的 `TONEMAP_IN_SHADER`）、線性目標寫線性（由 tonemapping pass 做）。
   - **為什麼不是另一個全畫面 pass**：透明物在同一個 `Pass3D` 裡、不寫深度，天空若在 `Pass3D` 之後畫就會蓋掉天空前的透明物；在 `Pass3D` 之前畫則每個像素都算一次天空（Bevy、Godot 都選在不透明之後）。
4. **環境光**（`StandardMaterial.hlsli`、`Pbr.hlsli`）：照 Bevy——diffuse 取 mip 0、specular 的 mip＝`roughness × (mip 數 − 1)`（mip 數放 `GpuView`）、Frostbite 的主方向、Fdez-Agüera 的 multiscatter 與 Karis 的 `F_ab`；乘 `intensity × exposure`、旋轉；**`AmbientLight` 照樣加**（Bevy 同）；遮蔽照 B4 的 ORM 的 AO（C4 再加 SSAO）。`GpuView` 多環境的強度、旋轉、specular 的 mip 數、有沒有環境貼圖。
5. **cube 的方向**：GYO 的世界是左手、和 cube 空間同手，取樣時 **z 不反號**（Bevy 反號是因為右手世界）；以 L4 的「六個方向各一色」定。
6. **預先濾波的工具**（Q-C3-1 A）：`tools/` 的新處理器，登記在 asset 處理的機制（`gyo_register_content_processor`，`build/cmake/GyoContent.cmake:14`；#399）：輸入等距長方投影的 `.hdr`（stb_image 已在 `third_party/stb_image/`，現在以 `STBI_NO_HDR` 關掉 HDR，`CMakeLists.txt:24-26`——只在工具那一份打開，不新下載）或 6 面的 cube；輸出三個 KTX2（`Rgba16Float` 的 cube）：天空本身、Lambert 的 diffuse（32×32，同 Bevy 的 `GeneratedEnvironmentMapLight`）、GGX 的 specular（`log2(size) + 1` 個 mip，第 i 個 mip 的 roughness＝`i / (n − 1)`，同 Bevy `generate.rs:400-403,616-617`）。濾波的式子照 Bevy 的 `environment_filter.wesl`（重要性取樣、Lambert 1024 次）移到 CPU。glTF-IBL-Sampler 產的 KTX2 同樣能讀（同格式）。處理器歸誰登記（render 或 image）實作時照 #399 的規則定。
7. **熱重載**：天空與環境貼圖是 asset，B3 的機制照樣換（不另做）。

**偏離 Bevy 的地方**：

| Bevy | GYO | 理由 | 膠水 |
|---|---|---|---|
| `brightness`、`intensity` 預設 0 | 1000 | §1.10；1000 是 Bevy 範例的值 | 無 |
| cube 取樣 z 反號 | 不反號（測試定） | GYO 的世界是左手 | 無 |
| 執行時濾波（`GeneratedEnvironmentMapLight`）＋外部工具 | 建置時的處理器（Q-C3-1 A）＋外部工具的檔照讀 | 總宣告第 4.2 節；Match 與執行時不做；Bevy 每幀重算 | 處理器一支；執行時濾波是 RC-C3-1 |
| skybox 是 render pass 裡的一個 draw | `Pass3D::skybox` 一個欄位 | GYO 的 pass 是資料（RD-1） | 後端找「不混合且測深度」的 draw 結束處 |
| 非 Hdr 的相機也跑 tonemapping pass | bytes 目標在 shader 裡 tonemap | B4 的 variant 規則（只看目標的 `ColourSpace`） | 兩個 variant |

### 4.4 判定（合併前）

- **L1**（cpu，`render.data`）：`Skybox`、`EnvironmentMapLight` 的預設；cube 的 `TextureDesc`（6 層、mip 的像素長度）；不是 cube 的圖不畫、計數。
- **L2**（cpu，`render.pipeline3d`）：`Pass3D::skybox` 的亮度＝`brightness × exposure`、旋轉、矩陣；沒有 `Skybox` 時是空的；`GpuView` 的環境欄位與 view 的貼圖格 2、3；沒有 `EnvironmentMapLight` 時是備用的。
- **L3**（cpu，`render.extract`）：抽兩個元件；PNG 疊 6 面的圖當 cube。
- **L4**（gpu，`sdl_gpu.environment`，Lavapipe）：**skybox 六個方向各一色**：相機朝 +X、−X、+Y、−Y、+Z、−Z 時畫面中心的像素是那一面的顏色（cube 的面順序與 z 不反號由這一案定）；天空只在沒有物體的地方、透明物蓋在天空上（透明的 draw 在天空之後）；**均勻白色的環境下，粗糙、非金屬、白色的面的 diffuse＝albedo × intensity × exposure（解析解，±2）**（總宣告第 5.1 節）；roughness 0 的金屬球反射出 specular 的 mip 0、roughness 1 取最後一個 mip；`AmbientLight` 照樣加；Hdr 與 bytes 目標各一案。
- **L5**（工具，`ibl_bake.*`，Linux 主機建置）：輸出的 mip 數＝`log2(size) + 1`（總宣告第 5.1 節）；均勻顏色的輸入→diffuse 與每個 mip 的 specular 都是同一個顏色（解析解）；只有一個亮點的輸入→roughness 0 的 mip 保留亮點、越粗越散；不是 2 的冪次或不是 cube 的輸入失敗（清楚的錯誤）；同樣的輸入產同樣的 bytes。
- **L6**（gpu）：B4、C1、C2 的 GPU 判定原樣通過（沒有 `Skybox`／`EnvironmentMapLight` 時畫面不變）。
- **L7**（Metal）：`sdl_gpu.environment` 在 Metal 上跑一次，記 dev_log。
- **L8**：既有測試照過；第 4.5 節的突變全部 killed。

既有判定的改動：無。

### 4.5 測試與突變

- **測試**：新 `tests/common/render/EnvironmentTests.cpp`（L1、L2）；`PipelineWorldTests.cpp` 兩案（L3）；新 `plugins/sdl_gpu/tests/EnvironmentTests.cpp`（ctest `sdl_gpu.environment`，約 7 案）；工具的測試（ctest `ibl_bake.*`，約 5 案）。測試用的 cube 在記憶體裡做。
- **突變**：新 `tests/common/render/environment_mutations.json`。改的條文：新 RD-22（暫定號）、補 RD-4、補 RD-2（cube 貼圖），共 3 條，**門檻 15**。預定 15 個：天空亮度不乘曝光；天空在透明物之後畫；天空寫深度；cube 的兩面對調；取樣照 Bevy 反 z；specular 的 mip 不乘 roughness；diffuse 取了最後一個 mip；主方向用 R（不混 N）；環境光取代 `AmbientLight`；強度不乘曝光；旋轉不套用；不是 cube 的圖照畫；工具的 mip 數少一；工具的 roughness 用 `i / n`；工具的 Lambert 換成平均（不乘 cos）。
- 既有突變與在哪裡跑：同 C1（第 2.5 節）。

### 4.6 DI、RC、停止條件、不做

- **RD-22 環境**（新，暫定號）：`Skybox`、`EnvironmentMapLight` 是相機上的資料；天空畫在同一個 `Pass3D` 裡、不混合且測深度的 draw 之後、其餘之前，只在深度是遠面的地方；環境貼圖是預先濾好的一對 cube（KTX2 或 PNG 疊 6 面），照 Bevy 的式子加到打光的材質上、不取代環境光；GYO 的 cube 空間和世界同手；預先濾波由建置時的處理器做（Q-C3-1 A）。守衛：`render.data`、`render.pipeline3d`、`render.extract`、`sdl_gpu.environment`、`ibl_bake.*`；突變 `environment_mutations.json`。
- **RD-4**（補）：`GpuView` 的環境欄位；view 的貼圖格 2、3。**RD-2**（補）：cube、mip、`Rgba16Float` 的貼圖。
- **RC-C3-1**：天空會變（日夜、天氣），而且樣子事先烘不出來 → 執行時濾波（樣子事先都知道的，遊戲混合預先烘好的圖就夠：`v8-product-pvp-black-hole-sky`，2026-12-28 改寫條件）（Bevy 的 `GeneratedEnvironmentMapLight`、Godot 的 `Sky`）；要 compute（Q-C4-1 A 的 `PassCompute`）。
- **RC-C3-2**：要局部的反射（室內外不同）→ `LightProbe`＋反射探針（Bevy 最多 8 個、要 binding array，SDL_GPU 沒有，總宣告第 4.7 節）。
- **RC-C3-3**：Karis 的多項式不夠準（粗糙金屬偏暗）→ DFG LUT（Bevy 的 `dfg_lut`）。
- **RC-C3-4**：大氣散射的天空（Bevy 的 `Atmosphere`）→ 另一批。
- 停止條件：同 C1，另加：F1 的 KTX2 reader 與 `ImageData` 的格式還沒定、或和 C3 要的形狀對不上 → 停下回報主會話（不自己寫第二份 reader）；cube 的取樣或 `Rgba16Float` 的貼圖在 Lavapipe／Metal 做不到 → 停下報實測；工具在 Linux 主機上烘一張 1024 的天空超過 10 分鐘 → 停下報實測（換 GPU 濾波是 RC-C3-1）。時間 1.5 倍＝54 h。突變超過 15 個 → 停下。
- 估時：26～36 h（總宣告第 5.1 節是 16～24 h；多處理器與 cube／浮點的貼圖）。
- 不做：反射探針（RC-C3-2）、DFG LUT（RC-C3-3）、大氣（RC-C3-4）、lightmap、PvP 開天空。

### 4.7 實作補充（C3，2026-12-09）

程式和本節不一致時以程式為準；下面是實作時才定、或和第 4.3～4.6 節寫的不同的地方。

1. **DI 改號：RD-22 → RD-30**（第 1.2 節第 7 點）：RD-22 已被 D2（MSAA）用，RD-23～RD-28 也都有主人；原先改用 RD-29，2026-12-10 合併 gyo2 時 E3（#478）已先用了 RD-29，再改成 RD-30。`render.zh-Hant.md` 的 RD-30、RD-2 與 RD-4 的「C3 補」、RC-C3-1～RC-C3-4。
2. **處理器要配方檔**（第 4.3 節第 6 點）：asset 處理的規則 3「同一個來源以同樣的設定只處理一次」（`asset.zh-Hant.md` 第 10 節）讓一張 `sky.hdr` 沒辦法用 settings 烘成三張。改成**配方檔**：`.ibl`（catalog 的 `type` `image`、`format` `ibl`）是 JSON `{"source": "sky.hdr", "map": "sky" | "diffuse" | "specular", "size": 1024}`（`size` 可省：天空與 specular 是不超過全景寬 ÷ 4 的最大 2 的冪次，疊 6 面時是面寬；diffuse 永遠 32），天空經 `--dependencies` 列為依賴（改了天空就重烘）。一張天空要三張圖就寫三個配方。處理器一支：`render.ibl`（`TYPE image FROM ibl TO ktx2`，`VERSION 1`），輸出 `Rgba16Float` 的 cube KTX2（image 的 `ktx2` 第 2 版），寫出後先用 `Ktx2Loader` 讀回比對。
3. **處理器歸 render、登記在 `mesh_render`**：#399 的規則「誰擁有資料形式，誰寫處理器」——cube 與濾波的式子是 render 的（RD-30），程式在 `engine/modules/render/tools/ibl/`（`IblBake.hpp`、`IblBake.cpp` 是 `gyo_render_ibl`，`IblTool.cpp` 是 `gyo_ibl_tool`；宣告寫 `tools/`，照 #399 放擁有的 Module 底下）。`render` 是 library、不是產品單位，所以登記的 `UNIT` 是抽天空的 `mesh_render`：帶它的產品能用這個處理器。**登記與建工具都寫在 `mesh_render` 的 CMakeLists**（第 4.8 節 S2 定案 A）：render 的 CMake 只建 `gyo_render_ibl` 並宣告 `.ibl` 要處理器（`gyo_require_content_processor`），不指名上層；沒有 mesh_render 的建置不建工具、交叉編譯也不要 host 工具。交叉編譯時給 host 的工具（`GYO_IBL_TOOL_EXECUTABLE`，同 cvtt）。工具的 lib 只連 `gyo_render`，image、json、asset 由 render 的單位表那一列帶進來（O-6）；絕對路徑經 OS 層（`OS::Files::MakeAbsolute`，os.md 的 R4）。
3a. **抽天空的是 `mesh_render`，不是 `camera_render`**（第 4.3 節的例子寫 `ExtractCameraSettings` 抽）：圖是 asset，要讀 source 的 `AssetView`；`camera_render` 不依賴 world_asset，沒有 world_asset 的產品（`imgui.product`）會在啟動時因 R-6 失敗。天空與環境本來就是 `Queue3dPasses`（mesh_render）放進 `Pass3D` 的，所以 `ExtractCameraEnvironment` 放 mesh_render、排在 `ExtractCameraSettings` 之後（camera_render 的公開標頭多一個排序標籤 `ExtractCameraSettingsSystem`，同 `ComposeCameraPassesSystem`）。
4. **HDR 解碼歸 image**：`.hdr` 的解碼是 image 的事（IM-1：stb_image 只在 image 的 adapter）。新單位 `gyo_image_hdr`（`GYO::ImageHdr`，`HdrDecode.hpp`），只給工具連結，自己編一份只開 HDR 的 stb_image（`STB_IMAGE_STATIC`），`gyo_stb_image` 的 `STBI_NO_HDR` 不變（`image.zh-Hant.md` IM-1、IM-3 的「C3 補」）。
5. **image 的 `ktx2` 第 2 版**（前置 commit `1b4387854`）：cube（`faceCount` 6，正方形）與 `R16G16B16A16_SFLOAT`（97）；`ImageData` 多 `ImageFormat::Rgba16Float`、`ImageShape`、`Face(level, face)`。F1 的 reader 一份，形狀對得上（第 4.6 節的停止條件沒碰到）。
6. **濾波照 Bevy 的 `environment_filter.wesl` 移到 CPU**，逐 texel、多執行緒（每個 texel 只由一條寫，bytes 不隨執行緒數變）。下採樣（2×2 平均，Bevy `downsample.wesl:688` 的 ×0.25）、樣本數、鏡面的捷徑、0.089 的 clamp、noise 不含 face 都和 Bevy 相同。和 Bevy 不同的兩處：
   - `ggx_vndf_pdf` 用切空間的視線 i＝(0, 0, 1)（radiance 的視線就是法線）。Bevy 傳世界空間的 view（`environment_filter.wesl:117`），而 Listing 2 要切空間的：Bevy 的 pdf 除了法線剛好是 +Z 的 texel 都偏，法線朝 −Z 的 texel 會走進 backfacing 的分支（`pbr_lighting.wesl:211-229`）。
   - 沒有藍雜訊貼圖：每個 texel 的隨機旋轉只用 Bevy 的 PCG 退路（`environment_filter.wesl:34-39`）。
   另外，濾波時的取樣是逐面的（面內雙線性、層間線性、面的邊緣夾住），**和 Bevy 一樣**（它也在 `texture_2d_array` 上用 `dir_to_cube_uv` 逐面取，`environment_filter.wesl:14,21-24`），不同的是 GPU 執行時的 cube 取樣（seamless）。粗糙的 mip 在面的接縫可能看得到細線，Bevy 同；量到再換。
   「同樣的輸入同樣的 bytes」只在同一個 toolchain 上成立（`atan2`、`cos`、`log2` 等在不同的 libm 不保證逐位元相同）；跨平台不比 bytes。
7. **全景圖的軸**：GYO 的世界左手、和 cube 同手，所以全景圖是 u＝0.5 + atan2(−z, x) / 2π、v＝acos(y) / π（中央一列朝 +X、上緣 +Y、四分之三處 −Z），不照 Bevy `equirectangular.rs` 的右手鏡射（`[ib-axes-*]`）。每個面的 texel 取全景圖 n × n 點（n＝全景 texel 數 ÷ 面 texel 數，1～4）。
8. **輸入也收疊 6 面的 `.hdr`**（高＝寬 × 6，順序 +X、−X、+Y、−Y、+Z、−Z）：面寬要是 2 的冪次，`size` 要等於面寬。
9. **強度與曝光**：`ViewEnvironment::intensity` 照原樣（cd/m²）；曝光由 `StandardMaterial` 對全部的光一起乘（B4 的式子），環境光在其中。所以第 4.5 節的突變「強度不乘曝光」換成「強度乘了兩次曝光」（`env-intensity-exposed-twice`）。天空的亮度在 `Pass3D::skybox` 裡已乘曝光（Bevy `skybox/mod.rs:79`）。
10. **天空的輸出 alpha 是 1**（Bevy 輸出 cube 的 alpha）：天空後面沒有東西。
11. **畫天空的位置**：`Queue3d` 排好 draw 之後，把「不混合且測深度」那一組的 batch 數寫進 `PassSkybox::drawsBefore`；後端照這個索引，在那個 draw 之前畫（等於 draw 數時畫在最後）。後端不重推分組（設計審查 S1、純淨第 1 項）。邊界：不混合、測深度但**不寫深度**的 draw 也算在天空之前，天空會蓋掉它（深度還是遠面）；Bevy 同（它的 opaque phase 也不看寫不寫深度）。
12. **突變的替換**（第 4.5 節，15 個，門檻 15）：
    - 「天空寫深度」是等價突變（天空只畫在深度＝1 的地方，寫的也是 1，畫面看不出），換成天空的深度測試改 `ALWAYS`（`env-sky-depth-always`）。
    - 「主方向用 R（不混 N）」：本卡的幾何都是正對法線看，R＝N，沒有測試分得出；留作缺口（要斜看的案再加），換成天空的旋轉不取反（`env-sky-rotation-not-inverted`）。
    - 「強度不乘曝光」見第 9 點。
13. **L4 的案**：`sdl_gpu.environment` 6 案（宣告約 7 案），其中加了環境的旋轉一案（`[ge-env-rotation]`，z 不反號 `[ge-env-direction]`）；天空的 ABI 一案在 `sdl_gpu.shaders`（`[ge-sky-abi-*]`）。測試用的面是 4×4：Direct3D 12 與 Metal 的 cube 濾波在邊緣會混旁邊的面（seamless），1×1 的面在中心也不是自己的顏色（Metal 實測）。L3 的 `[env-world-*]` 在 `PipelineWorldTests.cpp` 一案（宣告寫兩案，合成一案：同一幀抽兩個元件與疊 6 面的 PNG，再換成平面的圖）。

### 4.8 審查（2026-12-09，範圍 `79a2b4c73..779bd2d18`）

設計審查（Opus／high）blocker 0、should 3、nit 6；純淨 Code Review（Fable／high）沒有擋合併的邏輯錯誤、13 項。報告在主 checkout 的 `build/evidence/v8-arch-gyo2-render-c3/`。分流：

- **改了**：
  - 天空的位置（設計 S1、純淨 1）：由 `Queue3d` 寫 `PassSkybox::drawsBefore`，後端照索引畫（第 4.7 節第 11 點）；突變 `env-sky-after-transparent` 改到 `Queue3d`（cpu 可驗），GPU 的 `[ge-sky-before-transparent]` 照給定的索引驗後端。後端畫完天空後要重綁的狀態寫明（vertex 的 storage buffer 不受影響）。
  - 天空與環境的資料流（純淨 3）：兩者都在抽取時取逆、都叫 `cubeFromWorld`；`PassSkybox` 拿掉和 `Pass3D` 重複的 `worldFromView`（`ToParameters` 從 pass 取）；`viewFromClip` 直接是 `Inverse(clipFromView)`；沒有 view to world 時不畫天空。
  - `CubeTextureOf` 收進 `Environment.cpp`，specular 的層數從 `RenderTextures::Find` 取，不再重算 `CubeOf`、不再用輸出參數（純淨 2、設計 N2 的一半）。
  - half float 的換算移到 image（`Image::ToHalf`／`FromHalf`，定義 `Rgba16Float` 的單位），工具與測試共用；IBL 工具改用 `Math::Vec3`、`Image::Ktx2Loader::kMaxDimension`、`Image::kCubeFaces`、`Image::IsStackedCube`（render 的 `CubeOf` 同用）（純淨 5、6、7、8 的一部分）。
  - `TextureLevelBytes` 改成窮舉的 switch（純淨 7）；sdl_gpu 的天空 slot 改用 `Abi::kSkybox*Slot`、cube 的錯誤訊息（純淨 9）；`RotationRows` 一處打包、`static_assert` 不寫裸數字（純淨 10）；`kDefaultEnvironmentLuminance`（純淨 11）；`Bake` 的 switch 之後 `GYO_UNREACHABLE`（純淨 12）。
  - 文件：第 4.7 節第 6 點改正（設計 S3）、toolchain 的範圍（設計 N3）、RD-4 的 HLSL 介面（設計 N6）、`Environment.hpp` 的註解（設計 N1）。
- **不改，理由**：
  - `GpuView.environment.z` 的旗標（設計 N2、純淨 10）：Bevy 以 view 的 pipeline key `ENVIRONMENT_MAP`（`mesh_view_bindings.rs:112,182`）決定取不取樣，沒有環境時不取樣；GYO 不做 variant，以這個 uniform 的分支省兩次 cube 取樣，作用同 Bevy 的 gating。
  - specular 層數經 `GetDimensions`（設計 N2）：留在 `GpuView`，沿用 view uniform 帶值的慣例；資料路徑已縮到 `Find` 一處。
  - 正交相機的天空（純淨 3）：Bevy 的 `skybox.wesl:29-44` 同樣取近平面的點當方向，行為一樣，不另做。
  - bake 的參數（純淨 6）：diffuse 32、樣本數、0.089 照 Bevy（`generate.rs`、`environment_filter.wesl` 也是常數）；roughness↔level 兩邊各寫，Bevy 同（`generate.rs:616`、`environment_map.wesl`）。
  - `ImageKey::format` 是「取樣成什麼」（材質的慣例），不是貼圖本身的格式（純淨 2）：既有的意義，不在本卡改名。
  - specular 雜訊不含 face、逐面 clamp（純淨 12）：和 Bevy 相同（第 4.7 節第 6 點）。
  - `ImageData` 的 Programmer Error 測試（設計 N4）：既有寫法，本卡不擴大。`env-diffuse-last-level`（設計 N5）：守「diffuse 只取第 0 層」，多層的 diffuse 是外部工具可能給的，留著。
- **後續小事**（C 線結束後和 C4 的結構整理一起）：
  - 三個處理器（cvtt、sdl_gpu 的 shader、render.ibl）的命令列外殼抽成共用的一份（純淨 5）。
  - `ExtractedCamera` 定義在 `Pipeline2d.hpp`、3D 的欄位由多個 Module 回填（純淨 4）；可改成 mesh_render 自己的 resource（Bevy 各 plugin 抽自己的 view component），一起拿掉公開的排序標籤。
  - `Image::LevelBytes`（一面）和 `ImageData::Level()`（六面）的名字（純淨 7）；`Sampled` 的兩個 bool、`pipelinesSkybox` 借 `PipelineFullscreen`（純淨 9）；半設定的 `EnvironmentMapLight` 沒有計數（純淨 11）；`HdrDecodeCode` 只有一值（純淨 12）；測試的 change-detector 與重複的 helper（純淨 13）。
  - 合併 E3（#478）後 `PassSkybox::viewFromClip` 與 `ViewLighting::viewFromClip` 是同一個值（都是 `Inverse(clipFromView)`）：天空的參數可改從 pass 的 lighting 取、拿掉 `PassSkybox` 的那一欄（同第 4.8 節拿掉 `worldFromView` 的理由；`[env-sky-*]` 與 `[ge-sky-*]` 的寫法要跟著改）。
  - D3D12 的 SPIRV-Cross 錯誤（2026-12-09 使用者：「兩個都記進〈後續小事〉」；根因見 dev_log `2026_12_09_gyo2_render_c3_sky_ibl` 與本機證據 `build/evidence/v8-arch-gyo2-render-c3/dxil-analysis/`）：
    (a) 向 SPIRV-Cross 上游回報：單獨直接載入 ByteAddressBuffer 裡的向量陣列成員時，`read_access_chain_array` 多一層迴圈、float4 截成 x（釘住的 1a6169566 與 main 41c2648c7 該段相同）。開 issue 是公開發布，動手前再問使用者。
    (b) shader 工具把 DXC 對 SPIRV-Cross 產生的 HLSL 發出的「implicit truncation of vector type」警告當成失敗：同類錯誤在建置時就被擋下（現在 Engine 的 37 個 shader 都沒有這個警告）。
- **使用者定案（2026-12-10，A；使用者原話「照建議，選 A」，gyo2 HANDOFF `v8-arch-gyo2-1210-468-c3-s2-a`）**：處理器登記在哪裡（設計 S2）。已照 A 實作：`render.ibl` 的程式留在 render 的 `tools/ibl/`，工具的建置、`GYO_IBL_TOOL_EXECUTABLE` 與登記搬到 mesh_render 的 CMakeLists（第 4.7 節第 3 點）。當時的說明：現在 render 的 CMake 以 `UNIT mesh_render` 登記：下層在 CMake 裡指名上層，而且只要配置 render 就建工具，交叉編譯一律要 host 工具。A：工具留在 render、登記搬到 mesh_render 的 CMakeLists（卡片推薦：render 擁有資料形式、mesh_render 是用它的單位，#399 與 `GyoContent.cmake` 的約定都滿足）；B：整支工具搬到 mesh_render；C：維持、寫成例外。

## 5. C4 小宣告：depth＋normal prepass、SSAO（`render-ssao`）

### 5.1 查到的事

**〔源〕Bevy**：
- **prepass**：`DepthPrepass`、`NormalPrepass`（相機上，`bevy_core_pipeline/src/prepass/mod.rs:65,71`）；法線是**世界空間、套過法線圖**、`n × 0.5 + 0.5`、格式 `Rgb10a2Unorm`（`:59,67-68`；`bevy_pbr/src/render/pbr_prepass.wesl:140-142`）。prepass 先畫不透明、再 alpha mask，寫進 view 的深度，再複製一份可取樣的 `prepass_depth_texture`（`prepass/node.rs:188-251`）；主 pass 沿用深度（load），深度比較仍是 `GreaterEqual`、照樣寫（不是 `Equal`，`render/mesh.rs:3580,3784-3785`）。
- **`ScreenSpaceAmbientOcclusion{quality_level, radius, constant_object_thickness}`**：`#[require(DepthPrepass, NormalPrepass)]`（`ssao/mod.rs:111-133`）；預設 `High`、`radius` 0.7285、`thickness` 0.25（`:135-158`）；品質的 (slices, samples)：Low (1,2)、Medium (2,2)、High (3,3)、Ultra (9,3)、`Custom`（`:172-175`）。只遮間接光的 diffuse（「does not apply to direct lighting」，`:96-97`）。要 `Msaa::Off`（`:510-516`）、至少 5 個 storage 貼圖（`:61-69`）。
- **演算法與 pass**：Visibility Bitmask AO，以 XeGTAO v1.30 為底（`ssao.wesl:1-11`）；三個 compute：`ssao_preprocess_depth`（5 層的深度 mip 鏈）、`ssao`（帶 Hilbert LUT 的雜訊，輸出有雜訊的 AO 與邊緣）、`ssao_spatial_denoise`（3×3 雙邊），排在 `Prepass` 之後、`MainPass` 之前（`mod.rs:84-88,221-276`）；全解析度、`R16Float`（`:306-315,553-555`）。
- **怎麼用**（`pbr_fragment.wesl:540-549`）：`textureLoad` 取 AO；`diffuse_occlusion = min(材質的 AO, ssao_multibounce(ssao, base_color))`（Jimenez，`ssao/utils.wesl:5-11`）；specular occlusion 用 Lagarde 的式子；只乘間接光（環境貼圖、環境光，`pbr_functions.wesl:710-755`）；只有寫深度的 pipeline 用（`mesh.rs:3591-3594`）。

**〔源〕Godot**：SSAO 以 Intel ASSAO 為底（`servers/rendering/renderer_rd/shaders/effects/ssao.glsl:2`），預設半解析度、Medium（`rendering_server.cpp:3749-3754`）；`ssao_light_affect` 預設 0（直接光不受影響，`scene/resources/environment.h:132-140`）。

**前置**：C1（view 的貼圖五格、`PassDepth` 的擴充）與 **E0**（材質的 vertex shader 階段、`MaterialShader`／`ShaderData` 的形狀；第 1.4 節第 6 點）都合併之後才動工。材質的 prepass variant 在 E0 留的軸上加，不另改 variant 的形狀。

### 5.2 前提

| 項 | 前提 | 理由 |
|---|---|---|
| prepass 的形狀（pass、target、深度的一致）、SSAO 的 pass、AO 怎麼進材質 | **〔Engine〕** | 同 C1；prepass 也是 D3、E3 的前置（第 1.4 節第 2 點） |
| 品質、半徑 | **〔Engine〕給預設、〔作者〕可調** | 欄位照 Bevy |
| 哪台相機開 SSAO | **〔作者〕** | 遊戲的資料 |

### 5.3 設計（卡片判；pass 的種類照已定的 Q-C4-1 A）

**例子**：PvP 的世界相機帶 `ScreenSpaceAmbientOcclusion{}`（＝High）。每幀：相機自動有深度與法線的 prepass→`QueuePrepass` 在相機的 `Prepass` 放一個 `PassDepth{target: 相機的 depth, normals: 相機的法線 target}`、畫不透明的 draw→`QueueSsao` 接著放三個 `PassCompute`（深度 mip 鏈、AO、降噪）寫相機的 AO target→`Queue3dPasses` 的 `Pass3D` 沿用 prepass 的深度（`clearDepth = false`），AO target 放進 view 的貼圖格 4→牆的 `standard.frag` 把 AO 乘到環境光與環境貼圖上。

1. **元件**（`render` 的 `Drawables.hpp`；相機上）：`DepthPrepass`、`NormalPrepass`（標記）、`ScreenSpaceAmbientOcclusion{qualityLevel（Low／Medium／High（預設）／Ultra／Custom{slices, samples}）, radius（0.7285）, constantObjectThickness（0.25）}`——照 Bevy。有 SSAO 的相機當作兩個 prepass 都有（Bevy 的 required components；GYO 沒有 required component，由抽取時補）。
2. **prepass 的 target**（`RenderTargets.hpp`）：有 prepass 的相機用「每個相機 target 一張的 depth」（現在 Hdr 相機的 `HdrTargets::Depth`，Bevy 的 `ViewDepthTexture` 以 target 為鍵）——擴到有 prepass 的相機（名字實作時定，不另開第二份）；有 `NormalPrepass` 的再一張法線 target（新格式 `Rgb10a2Unorm`，跟著相機 target 的大小）。
3. **prepass 的 pass**（`mesh_render` 的新 System `QueuePrepass`；`PassDepth` 多 `normals`）：`PassDepth{target: depth, normals: 法線 target 或沒有, clearDepth: true}`，放相機的 `Prepass`；draw 是相機看得到的**不混合且寫深度**的 draw（同 `Queue3d` 的選法與剔除，照 IN-1 合成實例）。有 `normals` 時後端用內建的 `prepass_normal.frag` 寫**幾何法線**（世界空間、`n × 0.5 + 0.5`）。
   - **和 Bevy 不同**：Bevy 的法線 prepass 套了材質的法線圖（每個材質有自己的 prepass shader）；GYO 的材質不能換 prepass 的 shader（同 RC-B1-2 的 vertex shader），先用幾何法線（RC-C4-2）。SSAO 用的是大尺度的形狀，法線圖的細節影響小〔知〕。
   - **主 pass 沿用深度**：`Pass3D::depth` 指同一張、`clearDepth = false`，比較照舊 `LESS_OR_EQUAL`、照樣寫（Bevy 同）。**兩個 vertex shader 算出同一個深度**：`depth.vert` 與 `mesh3d.vert` 的位置用同一個式子、HLSL 標 `precise`（不讓編譯器重排浮點），由 L4 的「prepass 的深度等於主 pass 的深度」判（總宣告第 5.1 節）。
4. **SSAO 的 pass**（新 System `QueueSsao`，排在 `QueuePrepass` 後；Q-C4-1 A）：三個 `PassCompute`，照 Bevy 的三個 compute 移植成 HLSL（Bevy 是 MIT／Apache-2.0 雙授權〔知〕，移植的 shader 註明出處；XeGTAO 是 MIT〔知〕）：深度 mip 鏈（5 層，寫一張有 mip 的 `R16Float` target）、AO（Hilbert LUT 的雜訊、R2 序列，沒有 TAA 時雜訊固定）、3×3 雙邊降噪；輸出相機的 AO target（`R16Float`、全解析度）。都在 `Prepass`、在 prepass 的 `PassDepth` 之後（RP-3：讀的深度與法線這一幀已寫過）。
5. **AO 怎麼用**（`StandardMaterial.hlsli`）：照 Bevy——view 的貼圖格 4 逐像素讀；`diffuseOcclusion = min(ORM 的 AO, multibounce(ssao, baseColor))`、specular occlusion 用 Lagarde 的式子；**只乘間接光**（`AmbientLight` 與 C3 的環境貼圖），直接光不乘（Bevy 同；Godot 的 `ssao_light_affect` 預設也是 0）。**混合的 draw 不用 SSAO**：後端對不寫深度的 draw 在格 4 綁白色（Bevy 只給寫深度的 pipeline）。
6. **限制**：D2 的 MSAA 開著的相機不做 SSAO、計數（Bevy 報錯後跳過）；2D 相機不做。`MeshRenderStatus` 多 `SsaoSkipped()`。

**偏離 Bevy 的地方**：

| Bevy | GYO | 理由 | 膠水 |
|---|---|---|---|
| 法線 prepass 套法線圖（材質的 prepass shader） | 幾何法線 | 材質不能換 prepass 的 shader（RC-B1-2 的同類） | 無；RC-C4-2 |
| `#[require(DepthPrepass, NormalPrepass)]` | 抽取時補 | GYO 沒有 required component | 無 |
| prepass 寫 view 的深度後複製一份給取樣 | 直接取樣同一張 Depth target | GYO 的 Depth target 本來就可取樣（A2） | 無 |
| 三個 compute（Q-C4-1 A 照做） | 同 | — | WGSL → HLSL 的移植 |
| 每幀雜訊跟 `frame_count`（`TEMPORAL_JITTER`） | 沒有 TAA 時雜訊固定 | D3 之前沒有 jitter | D3 時接上 |

### 5.4 判定（合併前）

- **L1**（cpu，`render.data`）：三個元件的預設與品質的 (slices, samples) 對照 Bevy；新 target 格式。
- **L2**（cpu，`render.pipeline3d`）：有 prepass 的相機：`Prepass` 有一個 `PassDepth`（`normals` 照 `NormalPrepass`）、draw 只有不混合且寫深度的、和 `Queue3d` 同樣的剔除；`Pass3D::depth` 是同一張、`clearDepth = false`；有 SSAO 時三個 `PassCompute` 在 `PassDepth` 之後、讀寫的 target 對；SSAO 自動帶出兩個 prepass；MSAA 的相機不做、計數；`ReadsOf` 含 AO target（RP-3）。
- **L3**（cpu，`render.extract`）：抽三個元件。
- **L4**（gpu，`sdl_gpu.ssao`，Lavapipe）：**prepass 的深度逐像素等於沒有 prepass 時主 pass 的深度**（取樣兩張 Depth target 比，完全相等；第 5.1 節）；開了 prepass 的畫面和沒開的逐像素相同（`clearDepth = false` 沒有 z-fighting）；法線 target 在朝 +Y 的地面是 (0.5, 1, 0.5)；**牆角的 AO 比空地暗**（總宣告第 5.1 節）、空地接近 1；AO 只改環境光的部分（關掉環境光時開不開 SSAO 一樣）；混合的 draw 不受 SSAO；同樣的場景兩次的 AO 逐位元相同（雜訊固定）。
- **L5**（gpu）：B4、C1–C3 的 GPU 判定原樣通過。
- **L6**（Metal）：`sdl_gpu.ssao` 在 Metal 上跑一次，記 dev_log。
- **L7**：既有測試照過；第 5.5 節的突變全部 killed。

既有判定的改動：無（`Pass3D::depth`、`clearDepth` 是 A2 已有的欄位）。

### 5.5 測試與突變

- **測試**：新 `tests/common/render/PrepassTests.cpp`（L1、L2）；`PipelineWorldTests.cpp` 一案；新 `plugins/sdl_gpu/tests/SsaoTests.cpp`（ctest `sdl_gpu.ssao`，約 7 案）；compute 的後端另有 `sdl_gpu.compute` 一案（寫一張 storage 貼圖、讀回）。
- **突變**：新 `tests/common/render/ssao_mutations.json`。改的條文：新 RD-23（暫定號）、補 RD-2（`PassCompute`、target 的 mip 與格式）、補 RD-4（格 4），共 3 條，**門檻 15**。預定 15 個：prepass 畫了混合的 draw；prepass 不看相機的剔除；主 pass 照樣清深度；`depth.vert` 拿掉 `precise`（或換式子的順序）；法線沒有 `× 0.5 + 0.5`；法線用 view 空間；SSAO 在 prepass 之前；SSAO 不自動帶 prepass；AO 乘到直接光；AO 不取 `min`；multibounce 拿掉；混合的 draw 也乘 AO；MSAA 的相機照做；深度 mip 鏈少一層；compute 的 group 數少一（右下角沒算）。
- 既有突變與在哪裡跑：同 C1（第 2.5 節）。

### 5.6 DI、RC、停止條件、不做

- **RD-23 prepass 與 SSAO**（新，暫定號）：`DepthPrepass`、`NormalPrepass`、`ScreenSpaceAmbientOcclusion` 是相機上的資料（SSAO 帶出兩個 prepass）；prepass 是相機 `Prepass` 裡的一個 `PassDepth`，畫不混合且寫深度的 draw、寫每個 target 一張的 depth 與幾何法線，主 pass 沿用深度（兩個 vertex shader 的深度相同）；SSAO 是 Bevy 的三個 pass、只遮間接光、只給寫深度的 draw、MSAA 的相機不做並計數。守衛：`render.data`、`render.pipeline3d`、`render.extract`、`sdl_gpu.ssao`、`sdl_gpu.compute`；突變 `ssao_mutations.json`。
- **RD-2**（補）：`PassCompute`、target 的 mip 與 storage、格式 `Rgb10a2Unorm`、`R16Float`；`PassDepth::normals`。**RD-4**（補）：格 4。
- **RC-C4-1**：SSAO 的成本成為問題 → 半解析度（Godot 的預設）或降品質的預設。
- **RC-C4-2**：法線 prepass 要套法線圖（細節的 AO、D3 以外的用途）→ 材質的 prepass shader（Bevy 的 `prepass_fragment_shader`），和 RC-B1-2 一起解。
- **RC-C4-3**：alpha mask（RC-B4-5）做了 → prepass 也要 `discard`（Bevy 的 `MAY_DISCARD`）。
- **RC-C4-4**：要直接光也受 AO（風格化）→ Godot 的 `ssao_light_affect`。
- 停止條件：同 C1，另加：compute pipeline、storage 貼圖、`Rgb10a2Unorm`／`R16Float` 的 target 在 Lavapipe／Metal 做不到 → 停下報實測；L4 的深度做不到逐像素相等（`precise` 也不夠） → 停下報實測（Bevy 沒有用 `Equal`、所以主 pass 只要「不清深度、`LESS_OR_EQUAL`」，但畫面要和沒有 prepass 時一樣）；Bevy 的 compute 有 workgroup 共享記憶體以外 SDL_GPU 做不到的東西 → 停下。時間 1.5 倍＝57 h。突變超過 15 個 → 停下。
- 估時：28～38 h（總宣告第 5.1 節是 16～24 h；多 compute pass 的機制、prepass 的 target）。
- 不做：motion vector prepass（D3）、deferred（Bevy 有，清單沒點名）、SSR、contact shadows（RC-C1-4）、PvP 開 SSAO。

### 5.7 實作補充（C4，2026-12-09）

1. **DI 改號：RD-23 → RD-28**（第 1.2 節第 7 點）：D1 先合併、已用 RD-23（bloom）與 RD-24（霧），E1 用 RD-25、RD-26，F1 用 RD-27。C4 後合併，照 B2 的先例改用下一個空號 **RD-28**（暫定號）。本節以外第 5 節寫的「RD-23」都讀成 RD-28；render 頁、突變目錄、程式註解寫的是 RD-28。
2. **沒有 `QueuePrepass`／`QueueSsao` 兩個 System**（第 5.3 節第 3、4 點）：prepass 的 draw 就是 `Queue3d` 給這台相機的 `Pass3D` 的 draw 中不混合且寫深度的那些（同一個剔除、同一份 IN-1 合成的實例），所以 `PrepassOf(camera, pass3d)` 從那個 `Pass3D` 導出、`SsaoPasses(shaders, camera)` 接在後面，都在 `Queue3dPasses` 裡、`Pass3D` 放進 `Opaque` 之前放進相機的 `Prepass`。另開兩個 System 就要再算一次剔除，或在 System 之間傳 `Pass3D`。Bevy 的 prepass 也和主 pass 共用同一份可見實體（`queue_prepass_material_meshes` 讀 view 的 `RenderVisibleEntities`，`bevy_pbr/src/prepass/mod.rs:1315-1359`）。
3. **prepass 的 depth target**：用相機的畫面那份「每個（target、sample 數）一張的 Depth」（`CameraPictures` 的 depth）。`SyncCameraPictures` 對有 prepass 的相機也給它 depth，不只 Hdr 的相機，沒有另開第二份。法線 target 與 SSAO 的四張 target 放在 `PrepassTargets`（以相機為鍵，`camera_render` 的 extract 照 `PrepassNeed` 保持同步：需要不變就留著，變了或不畫了就放掉）。
4. **深度的一致**：`Mesh3D.hlsli` 的 `Mesh3DWorldPosition`、`Mesh3DClipPosition` 是 `mesh3d.vert` 與 `depth.vert` 共用的一個式子，標 `precise`。L4 的 `[ss-depth-equal]` 用測試 shader `test_depth_equal`，取樣兩張 Depth 逐 texel 比，Metal 上全相等。比兩種 prepass：有法線的 prepass 有顏色目標，後端用 `mesh3d.vert`（和主 pass 同一個 shader）；只有深度的 prepass 才用 `depth.vert`。場景裡另放一個 world 有旋轉、縮放、平移的 quad：world 是單位矩陣時，換式子的順序不改變結果。（第一輪突變 `pp-depth-own-formula` 存活，查出測試只比了有法線的那一種、world 也只有單位矩陣，補上這兩件後 killed。）主 pass 是 `clearDepth = false`、`LESS_OR_EQUAL`。開了 prepass 的畫面和沒開的逐位元相同（`[ss-prepass-same-picture]`）。
5. **A2（E0 審查）：只寫深度的 pass 用材質的 vertex 階段**。`DepthDraw` 多一個可選的 `material`（指 `PassDepth::materials`）。後端取 `ShaderIdFor(material, VertexKey(ShaderPass::Prepass))`；`ResolveVariantBy` 對 prepass 的 vertex 沒有時退回 Main 的 vertex，再沒有才用 Engine 的 `depth.vert`。**和 Bevy 不同**（設計審查 S1 指出，原本引用的行號寫錯了）：Bevy 有 `PrepassVertexShader` 就用它，沒有就用預設的 prepass shader，不退回材質的 vertex shader（`bevy_pbr/src/prepass/mod.rs:655-666`）。所以在 Bevy 裡，只寫了 `vertex_shader` 的材質，prepass 的深度會和主 pass 不同。衝突點：Bevy 要材質自己寫兩支 shader。膠水：`ResolveVariantBy` 多一個分支。好處：prepass 的深度一定等於主 pass 的（`[ss-vertex-prepass]`）。陰影 pass 的 view 用 cascade 的 `worldFromCascade`，`lodPosition` 用相機的位置（照 Bevy：`render/light.rs:2010`、`bevy_render/src/view/mod.rs:1247-1260`；設計審查 S3）。prepass 與陰影 pass（`ShadowPassFor`：每個網格與 vertex 階段一個 draw）都走這一條，所以 E0 第 E.3 節第 5 點留下的「影子是沒位移的形狀」到這裡解掉。
6. **compute pass 的後端**（Q-C4-1 A）：`PassCompute{shader, inputs, outputs（target＋mip 層）, parameters, groups}`。寫的 target 由 `RenderTargetDesc::storage` 要求 storage 用途；`levels` 是要的 mip 數，後端照大小截到能有的數。SDL 的 compute 暫存器配置是 `t/s` space0（取樣）、`u` space1（讀寫 storage）、`b0` space2（uniform）。後端斷言 shader 的資源數與 pass 完全相符、輸出不是輸入、輸出是單層單 sample 的 storage target。shader 沒有、輸入或輸出的 target 沒有時，跳過並計數。遊戲的 compute shader 不支援（shader 工具只認內建的三個）；`sdl_gpu.compute` 一案用內建的 preprocess shader。
7. **SSAO 的移植和 Bevy 不同的地方**（`Ssao.hlsli` 開頭）：
   - GYO 的深度是 0 近 1 遠、view 空間看 +z。深度 mip 鏈存 view 空間的深度（XeGTAO 自己的 `XeGTAO_PrefilterDepths16x16` 也是這樣），不存 depth target 的值：16-bit float 在接近 1 時分不出來。位置沿每個像素的射線重建（任何投影都可）。
   - 鏈的大小是 viewport 補到 16 的倍數、5 層。
   - Hilbert index 用算的，不讀 LUT 貼圖。
   - 邊緣的深度差存在 `Rgba8Unorm` 的四個位元組（Bevy 是 `R32Uint` 的 `pack4x8unorm`）。
   - Bevy 用 gather 的地方改成逐點 `SampleLevel`（同樣的 texel，夾在 viewport 內）。
   - 取樣的 mip 層四捨五入。
   - AO target 跟著相機 target 的大小，寫在 viewport 的位置（多台相機分畫面時各寫各的區域）。Bevy 是 viewport 的大小，材質讀的時候減掉 `main_pass_viewport.xy`（`pbr_fragment.wesl:541-542`）。理由：材質以 `pixel / 貼圖大小` 讀，沒有 AO 時綁的 1×1 白貼圖不必知道 viewport，`GpuView` 也不用多帶 viewport 的位移。代價：分畫面時每台相機各佔一張整個 target 大小的 `R16Float`（4 人分畫面＝4 張全尺寸）。（設計審查 S7）
   - 只有 `R16Float` 的 storage。Bevy 在裝置不支援時退回 `R32Float`（`ssao/mod.rs:305-315`）。D3D12、Metal、Lavapipe 都支援；不支援的裝置建不出 target，SSAO 會跳過並計數，材質讀白貼圖，可以安全降級。衝突點：SDL 要先查格式支援；膠水：後端選格式，shader 的 `vk::image_format` 要兩套。記成 RC-C4-6。（設計審查 S6）
   - slices 與 samples 是 uniform 的動態迴圈，Bevy 是編譯期常數（`ssao.wesl:137-138`），可以展開。`Custom{0, …}` 會得到 NaN，Bevy 也一樣。（設計審查 N6）
8. **AO 進材質**（第 5.3 節第 5 點；進不進 prepass 與讀不讀 AO 是同一個判準 `InPrepass(const Draw3D&)`：不混合、測深度且寫深度，`RenderCommands.hpp`。原本後端只看 `depthTest && depthWrite`，混合但寫深度的 draw 不在 prepass 裡卻讀 AO，兩個審查都指出這點）：`Pbr.hlsli` 的 `PbrViewAmbientOcclusion`（`GYO_VIEW_AMBIENT_OCCLUSION`，`StandardMaterial.hlsli` 開）照 `pbr_fragment.wesl:540-549`：`min(ORM 的 AO, multibounce)`、Lagarde 的 specular occlusion；只乘環境光與環境貼圖（C3 時接上）。後端對 `InPrepass` 以外的 draw 在格 4 綁白貼圖（Bevy `mesh.rs:3591-3594`）。view 沒有 AO 時，格 4 照 C1 綁白貼圖。測試的 CPU 參考 `PbrReference.hpp` 沒有加 AO：沒有 AO 時兩者相同，有 AO 的像素由 L4 判。
9. **MSAA**：多重取樣的相機照畫 prepass（深度與法線都是多重取樣的，D2 的 RD-22），SSAO 不做、計數（`MeshRenderStatus::SsaoSkipped()`），SSAO 的 target 放掉。
10. **`PassWrites::others`**：顏色與深度以外寫的 target，也就是 depth pass 的法線、compute pass 的每個輸出（各一次）。這些都記進這一幀寫過的 target（RP-3），讓後面讀它們的 pass 不被當成「讀沒寫過的」。
11. **既有判定的改動**（第 5.4 節寫「無」，這一列宣告沒料到；設計審查 N4）：`[gl-abi-resources]`（`plugins/sdl_gpu/tests/LightingTests.cpp`）的 `standard`、`standard_linear` 多讀 AO 一格（位元＝陰影＋AO）。守的性質（內建 shader 的資源數與 ABI 一致）不變，只改期待值。新的 AO 那一格另由 `[ss-ao-*]` 守。
12. **資料格式的色彩空間**：`Rgb10a2Unorm`、`R16Float` 的值照原樣，不編碼也不解碼。`ColourSpaceOf` 改成涵蓋每個格式的 `switch`，資料格式都是 `Linear`；`SampledAsLinear` 由它導出。（純粹審查第 7 項）
13. **X-1（交主會話，未決）**：E3 要的「可取樣的 prepass depth 複本」由誰做。GYO 的 Depth target 本來就可取樣（A2），SSAO 直接取樣同一張（偏離表第 3 列），C4 沒做複本。可能的答案是「不需要」：E3 也直接讀同一張。但 E3 在同一個 pass 裡又讀又寫那張 Depth 時，就要複本。設計審查認為**需要**：Bevy 的 `ForwardDecal` 畫在主 pass 裡，同時取樣 prepass 的深度（`decal/forward.rs:121-136`、`forward.wesl:37`），所以 Bevy 一定會複製（`core_pipeline/src/prepass/node.rs:246-251`）。GYO 若照做，就是取樣自己 pass 的 target（後端拒絕），而 SDL_GPU 沒有唯讀的深度 attachment。建議複本歸 RD-28 的機制，由需要的一方宣告需求才做（`PrepassNeed` 多一個深度複本，prepass 之後放一個 copy pass；C1 的 `copyLayer` 證明這個後端做得到）。C4 沒有使用者，先不做。
14. **突變**：`ssao_mutations.json` 15 個（門檻 15），Metal 上 15/15 killed（經過見 dev_log `2026_12_09_gyo2_render_c4_ssao`）。第 5.5 節預定的 15 個裡，三個沒加（理由寫在目錄的 description）：
    - 「prepass 不看相機的剔除」：prepass 拿 `Pass3D` 已剔除的 draw，沒有自己的剔除可以錯。
    - 「法線用 view 空間」：法線 prepass 的 fragment 拿共用 vertex 的世界法線，沒有 view 矩陣可放。
    - 「AO 不取 `min`」：`StandardMaterial` 的 AO 只來自 ORM 貼圖，沒有貼圖時是 1，`min` 在現在的測試場景裡不起作用。**這是一個缺口**，要用有貼圖的案補。
    
    補上的三個是 A2 的兩個 vertex 階段（陰影、prepass）與 prepass variant 的退回。

### 5.8 審查後的處理（2026-12-09，對象 `a24fef14d`；主 checkout `build/evidence/v8-arch-gyo2-render-c4/` 的 `design-review-a24fef14d.md`、`pure-code-review-a24fef14d.md`）

設計審查（Opus／high）：0 blocker、8 should、10 nit。純粹 Code Review（Fable／high）：9 項，外加 1 個測試 bug。

**本批修了**：
- 判準統一成 `InPrepass`（設計 S2、純粹第 2 項）：新判定 `[ss-ao-blended-writing]`（混合但寫深度的 draw 不讀 AO）。
- 法線 target 不能用時，深度照畫、法線跳過並計數（純粹第 5 項的最後一點）。原本整個 prepass 被跳過，主 pass 卻不清深度。新判定 `[ss-normals-missing-depth]`。
- 資料格式取原值（純粹第 7 項、設計 N7）：新判定 `[pp-data-formats-*]`。
- 陰影 pass 的 view 照 Bevy（設計 S3）：`ShadowCascade::worldFromCascade`、`ShadowPassFor` 多一個 `lodPosition` 參數。新判定 `[sh-cascade-world]`、`[pp-shadow-view]`。
- viewport 的位移（設計 S4）：新 GPU 案（相機只畫右半邊；牆角變暗、左半邊不寫，`[ss-viewport-*]`）；`[pp-ssao-viewport]` 也比位移（相機 viewport 在 (6, 4)）。
- 法線換到 view 空間（設計 S5）：新 GPU 案，相機與世界一起轉，AO 不變（平均差 ≤ 5；Metal 上是 1.5，拿掉 `viewFromWorld` 的突變是 17.9；`[ss-view-normals]`）。
- Bevy 引用寫錯（設計 S1）：三處註解與第 5.7 節第 5 點改正，偏離寫進第 5.7 節。
- 第 5.7 節補上 S6、S7、N4、N6。
- 註解：`Pbr.hlsli` 的開頭（N3）、`TargetOf(PassCompute)`（N5）、`RenderTargets.hpp` 的斷行（N10）、`SsaoSkipped()` 實際算的是什麼（N1）。
- 測試的懸空指標（`PrepassTests.cpp`）。

**沒改，記下**（理由）：
- prepass 整份複製 3D pass 的幾何與材質（純粹第 1 項）：同一份 instance 每幀上傳兩次。要改，就得讓 `PassDepth` 引用另一個 pass 的幾何，或讓後端以同一組 buffer 錄兩個 render pass，這是 RP 模型的改動。開 **RC-C4-5**：prepass 的上傳在量測上成為問題時改。
- 多輸出的 pass 模型（純粹第 3 項、設計 N5）、`RecordMeshes` 的大小與三種模式（純粹第 5 項）、「照需要留、建、放」的重複（純粹第 6 項，和 bloom 的 `SyncBloomTargets` 同型）、SSAO 常數各寫一份與沒有名字的常數（純粹第 8 項）、整潔（純粹第 9 項）。這些都是結構整理，不改變行為，交主會話排。
- MSAA 跳過 SSAO 時仍畫法線（純粹第 4 項）：照 Bevy 的 `require(NormalPrepass)`，Bevy 也會畫。
- 純粹第 8 項的 `clipFromView.values[0]`、`effectRadius`、`clamp(…, 0, 5)`：照 Bevy（`ssao.wesl:154,185`、`preprocess_depth.wesl:31-32`）。
- 設計 N2（`SsaoPasses` 與 `PrepassOf` 各自取 depth，現在兩者相同）、N8（prepass 讓跳過的 draw 變成洞，只在資料錯誤時發生，寫進 RD-28）、N9（`SupportedSamples` 多 `Rgb10a2Unorm`，主平台都支援）。

**突變**：
- 目錄維持 15 個（門檻 15）。`pp-prepass-blended` 的 find 改到 `InPrepass`，`ao-blended-reads` 的 find 改到後端呼叫 `InPrepass` 的地方。
- S4、S5 各有一個候選突變（denoise 不加 `viewport.xy`、SSAO 把世界的法線當 view 的），在暫時的目錄裡跑過，結果寫在 dev_log。加進目錄會變成 17 個、超過門檻（停止條件），所以交主會話決定：加進去，或換掉兩個。

## 6. 使用者已定的兩題

2026-12-02 使用者在 side chat 定、轉主會話記錄（HANDOFF `v8-arch-gyo2-render-c-q`，commit `d76e49b8`）。原話：「#417 照建議」。兩題都選 A。下面保留比過、沒選的選項與理由。

1. **Q-C3-1 IBL 的預先濾波誰做**（總宣告第 4.2 節寫「由工具烘」，是那張卡的卡片判；Bevy 兩條都有）——**已定 A**。
   - **A（已選）建置時的處理器烘、Engine 讀濾好的一對**：`tools/` 的處理器接在 asset 處理的機制上（#399），美術交一張 `.hdr`、建置時產天空、diffuse、specular 三個 KTX2；glTF-IBL-Sampler（Bevy 文件指的工具）產的同格式檔也直接能讀。執行時與 Match 都不濾波；B3 的熱重載照樣換。代價：自己寫一支濾波器（Bevy `environment_filter.wesl` 的式子移到 CPU）、stb_image 在工具那份打開 HDR（不新下載）；天空在執行時固定。證據：Bevy `environment_map.rs:22-31`、`generate.rs:49-60`；機制 `GyoContent.cmake:14`。
   - B（沒選）執行時用 GPU 濾波（Bevy 的 `GeneratedEnvironmentMapLight`、Godot 的 `Sky`）：天空可以變（日夜、天氣）。代價：要 compute（Q-C4-1 A 先做）、mip 的 storage 貼圖；Bevy 每幀都重算（`generate.rs:746-920`）。之後要做日夜循環時照 RC-C3-1 改成 B，屆時 C4 的 `PassCompute` 已經有了。
   - C（沒選）只讀外部工具濾好的檔（Bevy 文件的主路）：最少；作者要另外裝程式（glTF-IBL-Sampler），「工具烘」變成外部工具。
2. **Q-C4-1 SSAO 的 pass 用 compute 還是 fragment**——**已定 A**。
   - **A（已選）加 compute pass**：`RenderPass` 多 `PassCompute`（基盤），照 Bevy 的三個 compute 移植。演算法、畫質與 Bevy 一樣；compute 也是 RC-RP3（GPU 粒子）、Q-C3-1 B 的基礎。代價：新的 pass 種類（D、E、F 也會看到）、storage 貼圖與 mip 的 target。證據：Bevy `ssao/mod.rs:221-276`；SDL `SDL_CreateGPUComputePipeline`（總宣告第 4.7 節）。
   - B（沒選）全畫面的 fragment pass：不加 pass 種類，深度 mip 鏈改成 5 個寫 mip 的全畫面 pass、AO 與降噪改成 fragment shader。代價：Bevy 的 compute 要改寫成 fragment（膠水）；render target 的 mip 要能當顏色目標寫（D1 的 bloom 也要）。
   - C（沒選）簡單的 SSAO（半球取樣＋模糊，一兩個全畫面 pass）：最少；偏離 Bevy 的演算法（畫質、參數都不同）。

**卡片判、和別家不同**（供知悉，可推翻）：view 的貼圖接在材質的貼圖之後、五格一次定好（SDL 的暫存器順序，第 1.2 節第 1 點；既有的遊戲 shader 不用改）；`Instance3D` 加每實例的旗標（72 bytes，同 Bevy 的 `MeshUniform::flags`）；cascade 在渲染 World 以純函式算；GYO 的深度不是 reverse-Z（比較方向、點光與聚光的遠面＝`range`）；陰影的層數上限固定 256、點光 42；`ShadowFilteringMethod::Temporal` 留到 D3；GYO 的世界是左手、cube 的 ±Z 不對調、取樣不反 z；`Skybox`／`EnvironmentMapLight` 的預設亮度 1000（Bevy 是 0）；天空是 `Pass3D` 的一個欄位；聚光存自己的矩陣；法線 prepass 用幾何法線；C3 要 F1 的 KTX2 reader（第 1.4 節第 1 點）。

## 7. 估時、順序與 PR

- 估時合計 92～126 h（未量；總宣告第 5.1 節是 62～92 h）。差在：view 的貼圖 ABI 與 `Instance3D` 的旗標（C1）、IBL 的處理器與 cube／浮點的貼圖（C3）、compute pass（C4）。
- 順序（主會話排，HANDOFF `v8-arch-gyo2-approve-415-420`）：**第 1 波** C1（和 F1 同時；`RenderTextures`、`RenderCommands` 的基盤改動由 C1 先落，C1 合併後第 2 波才開始）→ **第 2 波** C2（C1 的陰影 array 與取樣）、C4（**另等 E0 合併**，第 1.4 節第 6 點）→ **第 3 波** C3（等 F1 的 KTX2 reader，第 1.4 節第 1 點）。
- PR：C 段一條線、一個 PR（`claude/gyo2-render-c-f1beec` → `gyo2`），段內各批各自 commit；每批完成時 dev_log 同一變更提交（`dev-log-per-batch`）；合併前照批次表〈每批的設計審查〉審查（Opus／high）、純粹 Code Review（Fable／high）由主會話排。
- 實作前先 fetch＋merge gyo2（不 rebase、不 force push），再照主會話排的先後動基盤的檔。
