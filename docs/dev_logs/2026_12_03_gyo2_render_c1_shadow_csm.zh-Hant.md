# 2026-12-03 渲染管線線 C1：方向光的 cascaded shadow map（`v8-arch-gyo2-render-c1`）

Owner：渲染 C 段的任務卡。分支 `claude/gyo2-render-c-f1beec`（從 `gyo2`），PR #417（base `gyo2`）。作者 Opus 5.5／high。宣告：[C 段小宣告](../architecture/target/v2/render-c-shadow-environment-declaration.zh-Hant.md)第 1、2 節（實作補充第 2.9 節）。

## 前提

- 使用者 2026-12-03 動工前核准（「#415 #416 #417 #418 #419 #420 核准」，head `6e6a5bf07`，HANDOFF `v8-arch-gyo2-approve-415-420`）。C1 在第 1 波，和 F1（#419）同時；主會話判 C1 先改三個共用檔（`RenderTextures.hpp`、`GPUDevice.cpp` 的取樣器、`StandardMaterial.hlsli`），F1 在 C1 合併後接著改；`MakeSampler` 只加 C1 要的。
- 動工時 fetch＋一般 merge gyo2（`00ea76716`）。
- 算力：建置、`cpu|shader`、Lavapipe 的 `gpu`、突變都在 Linux 主機的 docker（`docker --context gyo-linux`、映像 `gyo-linux-toolchain:l1-20261112`、named volume `gyo-render-c-work`；不 bind mount、不 privileged、不用 host network／pid、不掛 docker.sock；FetchContent 走 bridge 網路）。容器裡有 Lavapipe（llvmpipe、Mesa 25.2.8）與 Xvfb。
- 不碰：Kernel、camera、net、object_fps_pvp。

## 做了什麼

- **資料側**：`RenderTargetDesc` 的 `TargetShape`／`layers`；`PassDepth::layer`；`Instance3D::flags`（72 bytes）；`ViewLighting` 的 cascade、bias、view 深度的列、過濾方法、陰影 array；`ShaderAbi.hpp` 的 view 貼圖五格與 `MaterialMisfit`、`GpuDirectionalLight`／`GpuView` 的陰影欄位；`LightingLimits.h` 的共用值。
- **元件**：`DirectionalLight` 的三個陰影欄位、`CascadeShadowConfig`＋`CascadeShadowConfigBuilder`＋`CascadeShadowConfigOf`、`DirectionalLightShadowMap`、`NotShadowCaster`／`NotShadowReceiver`、`ShadowFilteringMethod`（`world_render` 登記）。
- **render 的純函式**（`Shadows.hpp`）：`CascadesFor`、`CastsInto`、`ShadowPassFor`、`PlanShadows`、`ApplyShadows`、`EnsureShadowArray`、`BoxThrough`。
- **mesh_render**：`ExtractMeshes3d` 抽兩個標記與世界的包圍盒，`ExtractLights` 抽陰影設定、shadow map 大小、相機的過濾；新 System `QueueShadowPasses`（`Queue3dPasses` 之前）。
- **shader**：`ViewTextures.hlsli`（照 `GYO_MATERIAL_TEXTURES` 定五格與光的暫存器）、`Shadows.hlsli`（Bevy 的選層、overlap、偏移、兩種過濾）、`Pbr.hlsli` 的陰影接點、`StandardMaterial.hlsli` 改用五格。
- **sdl_gpu**：array target（只取樣）、2D 暫存深度＋複製寫層、明寫 depth clamp、比較取樣器（`MakeComparisonSampler`）、備用貼圖、view 貼圖的綁定、實例旗標的 location 9。

## 停止與使用者的選擇

- 第一次在 Lavapipe 實跑 gpu 測試時，既有的 9 個在建備用的 1 層 array 時就斷言：SDL_GPU 3.4 不讓 2D array 當深度目標（`SDL_gpu.c:1346-1348`；CUBE／CUBE_ARRAY 不受限，深度目標的層號是 Uint8、最多 255 層，`SDL_gpu.h:2073-2074,2091`）。照宣告第 2.7 節停下回報。
- 使用者選 A（「C1 選 A」，HANDOFF `v8-arch-gyo2-render-c1-copy-f1-cvtt`）：每層畫在 2D 暫存深度、再以 `SDL_CopyGPUTextureToTexture` 複製進只取樣的 array。膠水只在 adapter；代價每層一次整層複製與一張暫存深度；SDL 解除限制後拿掉。

## 卡片判（宣告第 2.9 節）

- `PassDepth::depthClamp` 拿掉：SDL 的 `enable_depth_clip` 零初始化即 clamp，D3D12 一律 clamp（`SDL_gpu.h:1826-1829`）。
- `ShadowMapsDropped` 拿掉：方向光最多 40 層，到不了 256（`static_assert`）；C2 再加。
- view 貼圖的其他四格在 C1 以「備用的不改變畫面」讀（DXC 剝掉沒讀的資源）。

## 測試

- `render.data`、`render.pipeline3d`：`tests/common/render/ShadowTests.cpp` 10 案；`render.extract`：`PipelineWorldTests.cpp` 一案。
- `sdl_gpu.shadow`（新 ctest，gpu）：`plugins/sdl_gpu/tests/ShadowTests.cpp` 3 案、28 個斷言，兩層 cascade 走暫存深度＋複製。
- `sdl_gpu.shaders`：`[gl-abi-resources]` 的期待值 4 → 9（宣告第 2.4 節的表）。

## 驗證

- 容器 `cpu|shader`：285 個中 283 個過。`build.ci` 失敗是容器的原始碼沒有 `.git`（`fatal: not a git repository`）；`sdl.build` 失敗是我給容器設的 `SDL_VIDEODRIVER=x11` 讓 `SDL_SetHint` 回 false，拿掉環境變數重跑即過。兩個都和本批無關。
- 容器 `gpu`（Lavapipe＋Xvfb）：16 個全過（既有 15＋`sdl_gpu.shadow`）。
- 突變（D184）：新 `shadow_mutations.json` 15/15 killed。第一輪 11/15：`sh-not-caster`、`sh-blended-casts` 是測試名稱含逗號，doctest 的 `--test-case` 以逗號分隔、篩選失效（改名）；`sh-texel-snap` 是相機在原點時中心本來就在 texel 上（相機移到 x 0.37）；`sh-near-overlap` 是光從上照時近界的改動被遠面蓋住（加光沿視線的一案 `[sh-cascade-near-bound]`，近界 0.1、8、19.73、48.66）。補完重跑 4/4。既有突變中 find 落在改動行的：`in-bin-far-first`、`in-instance-world-lost`、`in-instance-colour-lost`（3/3）、`lt-direction-sign`（1/1）、`gd-depth-pass-picture-not-given`、`gd-depth-target-colour-usage`（2/2），全 killed；find 跟著改的是前兩個 instancing 與 `lt-direction-sign`（只改 find／replace 的字，突變的意思不變）。
- L1：第一次（run 46927564251，head `f879180b6`）三平台都在「新編譯器警告」那一步失敗（`build/ci/common/warning_gate.py`）：`ViewDirectionalLight` 多了陰影欄位後，既有測試的 `{方向, 顏色}` 觸發 `-Wmissing-field-initializers`；`GPUDevice.cpp` 的迴圈複製 pair（`-Wrange-loop-construct`）；層號縮成 `Uint8`（MSVC C4244）。在容器裡以同一支檢查再現後修（`ViewDirectionalLight` 加「方向＋顏色」的建構子＝沒有陰影的光；迴圈改參考；明確轉型），容器的檢查 New 0。第二次（run 47051881030，head `00b521864`）linux-x64、windows-x64、macos-arm64 全過。
- L7（Metal）：未跑。這台 Mac 的工作樹沒有建置，要從頭建 shader 工具（DXC 等），屬重的本機建置，先問使用者。

## 容器的陷阱

- 同步時 tar 保留 Mac 的 mtime：建置中途改的標頭，同步後可能比舊的目標檔早，ninja 不重編（第一次因此出現 ODR 不一致的假失敗）。同步後 touch 這次改過的檔。
- macOS 的 tar 會夾帶 `._*` 與 xattr：用 `COPYFILE_DISABLE=1`、`--no-mac-metadata`、`--no-xattrs`。

## 審查後（2026-12-03）

- 純粹 Code Review（Fable／high，1 blocker、11 should、10 nit）與設計審查（Opus／high，0 blocker、6 should、9 nit、9 處不一致）都由主會話開，範圍 `89e2480a4..998a2b40b`。逐條的處理寫在宣告第 2.10 節。
- 修完後：容器的警告檢查 New 0；`cpu|shader` 只剩 `build.ci`（容器沒有 `.git`）；`gpu` 16/16。
- D184 的完整突變（head `998a2b40b`）：render 的 11 個目錄 284/284 killed（`shader_asset` 第一次因容器的 shader 工具位置不同在基準檢查停下，補連結後 20/20）。
- 審查修正後重跑的突變（改動行上的與殺它的測試被改的）：`shadow_mutations.json` 15/15、`vs-world-box-local` 1/1（find 跟著 `WorldBox` 改呼叫 `Math::Transformed` 改字）、`lighting_mutations.json` 31/31，全 killed；`sh-view-textures-partial`、`sh-copy-layer` 的 find 跟著程式改字，意思不變。
- 純粹再審（Fable／high，範圍 `998a2b40b..b24aa4113`，1 blocker、9 should、14 nit）：處理寫在宣告第 2.11 節。B1（setup 拆成兩個 command buffer 後，transfer buffer 以 `cycle=false` 重寫可能讓白貼圖讀到 0）以 SDL 原始碼確認成立，改成 cycle；時序競態，沒有寫成測試。修完後容器的警告檢查 New 0、`cpu|shader` 只剩 `build.ci`、`gpu` 16/16。
- 再審修正後重跑的突變：`shadow_mutations.json` 15/15、`vs-world-box-local` 1/1，全 killed（`sh-normal-bias-sqrt2`、`vs-world-box-local` 的 find 跟著程式改字）。
- 第三輪純粹審查（範圍 `42d040466..5b5e9d6a8`，0 blocker；主會話定為最後一輪）：S1、S2、S3、S7、S9、S11 與部分 nit 修了；S5、S6 併進五格 ABI 那題；S4、S8、S10 記成 RC-C1-5～7。合併核准的五題整理在宣告第 2.13 節。
- 第三輪修正後：容器的警告檢查 New 0、`cpu|shader` 只剩 `build.ci`、`gpu` 16/16、`shadow_mutations.json` 15/15 killed。
