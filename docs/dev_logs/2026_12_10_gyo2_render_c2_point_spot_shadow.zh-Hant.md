<!-- batch: 2026_12_10_gyo2_render_c2_point_spot_shadow -->
# 2026-12-10 渲染管線線 C2：點光的 cube shadow、聚光的陰影（`v8-arch-gyo2-render-c2`）

Owner：渲染 C2–C4 的任務卡。分支 `claude/gyo2-render-c2-point-spot-shadow`（從 `gyo2` `497347a16`，#469、#468 合併後），PR 見下（base `gyo2`）。作者 Opus 5.5／high。宣告：[C 段小宣告](../architecture/target/v2/render-c-shadow-environment-declaration.zh-Hant.md)第 3 節（實作補充第 3.7 節）。

## 前提

- 使用者動工前核准：HANDOFF `v8-arch-gyo2-approve-415-420`（C 批）。主會話轉來的指示：「請照你說的從最新 gyo2 開始做 C2（C 批已核准；C2 若要先交小宣告就照 C 批的規則）」（HANDOFF `v8-arch-gyo2-1210-merge-469-468`）。C2 的小宣告在 C 頁第 3 節、已在 C 批核准的範圍內，沒有另交。
- C1 的方向光陰影、C4 的 prepass、C3 的環境已在 gyo2。C2 接 C1 留的 view 貼圖格 1（點光的 cube array 備用貼圖 C1 已建）與 `CameraPasses::beforeCameras`（A2 預留）。
- 程式比宣告優先；偏離 Bevy 與宣告的地方寫在 C 頁第 3.3 節的表與第 3.7 節。

## 事前宣告（D184）

- **判定**：C 頁第 3.4 節 L1～L7。標籤：`[ps-*]`（render.data、render.pipeline3d）、`[re-punctual-*]`、`[re-spot-*]`（render.extract）、`[gps-*]`（`sdl_gpu.shadow`）。
- **突變**：加進 `tests/common/render/shadow_mutations.json`，照第 3.5 節預定的 10 個（門檻 10）。
- **既有判定的改動**（宣告寫「無」，下面三項是宣告沒料到的）：
  1. `[gl-abi-resources]`（`LightingTests.cpp`）、`[gd-abi-resources]`（`DecalTests.cpp`）的 kLit 多 view 貼圖格 1。守的性質（內建 shader 的資源數和 ABI 一致）不變；是第 3.3 節第 7 點讓 StandardMaterial 讀格 1 的結果（C3、E3 同一列的先例）。
  2. `[gs-fallback-layers]`（`plugins/sdl_gpu/tests/ShadowTests.cpp`）：備用貼圖的層數 1／6 → 256／252。守的性質「備用貼圖每層都是遠面」不變，讀的層變多（收緊）。原因是第 3.7 節第 8 點的缺陷。
  3. C1 的 CPU 測試跟著 RC-C1-6、RC-C1-7 改欄位：`CascadesOf`（`std::get_if<ExtractedDirectionalShadow>`）、`[rd-abi-shadow-light]` 的輸入、`[sh-apply-bias]`（`biases.normal`／`biases.depth`）、`[sh-cascade-*]` 取 config 的寫法。判定的值不變。GPU 測試的 `QuadOf` 多一個預設 −1 的法線參數、`Scene` 多一個預設 0 的 `firstLayer`，C1 的案照原樣。

## 卡片判（偏離宣告的地方）

詳見 C 頁第 3.7 節，這裡只列要點：

1. `GpuPointLight` 160 bytes（宣告 144）：近與遠換成 CPU 算好的「距離換深度」兩個係數＋種類；聚光的矩陣放在 struct 裡（SPIRV-Cross 的向量陣列成員載入問題）。
2. cube array 也只當取樣用、每面經 2D 暫存深度複製（SDL 3.4 D3D12 的 cube array DSV 都是第 0 片）；RC-C1-5 結案。
3. RC-C1-6、RC-C1-7 在 C2 做（依種類的 variant、`ShadowBiases`／`ViewShadowBiases`）。
4. pass 的 `lodPosition` 是光的位置（Bevy 用主相機）。
5. depth clamp 照樣開（宣告寫不開；C1 之後沒有開關）。
6. 近面不在 (0, range) 的燈不畫、不計數。
7. 備用的陰影貼圖改成每一層都是遠面（C2 發現的缺陷，C1 的方向光在第二個 cascade 起也會碰到）。

## 做了什麼

- **資料側**（render）：
  - `Lights.hpp/.cpp`：`PointLight`、`SpotLight` 的四個陰影欄位；`PointLightShadowMap`；`ShadowBiases`、`ExtractedDirectionalShadow`、`ExtractedPunctualShadow`、`ExtractedShadow`（variant）；`ExtractedLight::spotOuterAngle`；`ExtractedLights::pointShadowMapSize`；`PunctualShadow`；`LightsFor` 多收這一幀的點光、聚光陰影（照實體二分搜尋）。
  - `RenderCommands.hpp`：`ViewShadowBiases`、`ViewCubeShadow`、`ViewSpotShadow`、`ViewPointLight::shadow`、`ViewLighting::pointShadows`；`ViewDirectionalShadow` 改用 `ViewShadowBiases`。
  - `RenderTextures.hpp`、`Render.cpp`：`TargetShape::CubeArray`（層數是 6 的倍數，Programmer Error）；`ReadsOf(Pass3D)` 讀 `pointShadows`。
  - `Shadows.hpp/.cpp`：`ShadowView`、`CubeFaceViews`、`SpotShadowView`、`DepthOfDistance`、點光與聚光的 `Reaches`、`ShadowPassFor`（cascade 的與它共用 `DepthPassOf`）、`kMaxPointLightShadows`、`PlannedPunctualShadow`、`PunctualShadowPlan`、`PlanPunctualShadows`、`ApplyPunctualShadowMaps`、`PointShadowsDesc`；`ShadowMaps` 的 `directional` 改名 `array`，多 `cubes`、`punctual`。
  - `ShaderAbi.hpp`：`GpuPointLight` 160 bytes、`kPointShadowCube`／`kPointShadowSpot`、`ToGpu(ViewPointLight)` 帶陰影。
- **shader**：`Lighting.hlsli` 的 `GpuPointLight`；`Shadows.hlsli` 的 `ArrayShadow`（方向光與聚光共用的後半）、`SpotShadow`、`PointShadow`（Bevy `fetch_point_shadow` 與 8 點 Gaussian、`orthonormalize`）；`Pbr.hlsli` 的點光迴圈乘陰影；`StandardMaterial.hlsli` 開 `GYO_VIEW_POINT_SHADOWS`。
- **Module**：`mesh_render` 的 `ExtractLights` 讀 `PointLightShadowMap`，`QueueShadowPasses` 排點光與聚光的計畫、向 `RenderTargetCache` 拿 cube array、把 pass 放進 `beforeCameras`，`Queue3dPasses` 給 view 帶陰影與貼圖、`MeshRenderStatus::ShadowMapsDropped()`；`world_render` 登記 `PointLightShadowMap`。
- **sdl_gpu**：`GPUTarget::shape`／`Sampled::shape`（取代 `array`）、CubeArray target（`SDL_GPU_TEXTURETYPE_CUBE_ARRAY`、只當取樣用、走暫存深度＋複製）、view 貼圖格 1 綁 `pointShadows`（不是 CubeArray 時跳過並計數）、格 0 不收 CubeArray；備用的陰影貼圖每一層都是遠面（`kFallbackShadowLayers`、`kFallbackPointShadowLayers`）。

## 測試

- `tests/common/render/ShadowTests.cpp` 加 7 案（L1、L2：預設與抽取、cube 的六面與深度、聚光的 view、計畫與上限、view 的掛接與貼圖、剔除與 pass、ABI 與 CubeArray target）。
- `tests/common/render/PipelineWorldTests.cpp` 加 2 案（L3：點光與聚光在相機之前各畫一次、兩台相機都讀；聚光接在 cascade 之後）。
- `plugins/sdl_gpu/tests/ShadowTests.cpp` 加 5 案（L4：六面各一個遮擋物、cube 序號與 Gaussian 與 `NotShadowReceiver`、深度沿面的軸、聚光的層、備用與錯形狀的 target），C1 的備用貼圖案加 `[gs-array-fallback-layer]`。
- `LightingTests.cpp`、`DecalTests.cpp` 的 kLit（上面「既有判定的改動」1）。

## 結果（本機 macOS x64、Metal；L1 見下）

- **cpu／shader／gpu**：`ctest -L 'cpu|shader|gpu'` 340/340 通過（gpu 28 個，Metal）。第一次跑 cpu|shader（-j8）時 `gyo_os_tests`、`os.wake_fallback`、`object_fps_pvp.world` 逾時、`object_fps_pvp.client.4` 失敗，單獨重跑或 -j6 都過（滿載時的逾時，C3 也碰過）；`sdl_gpu.shaders` 失敗是上面「既有判定的改動」1 的期待值。
- **L4／L6（Metal）**：`sdl_gpu.shadow` 11 案、621 個判定通過。第一次失敗兩類：
  - 測試把畫面的 row 當成世界的 y（row 0 是 y 7.5）：失敗的像素都是預期像素的上下鏡像，引擎的方向是對的；改成以世界的 y 寫期待。六面第一次就對齊，沒碰到「修兩輪還對不上」的停止條件。
  - 備用貼圖讀出界（第 3.7 節第 8 點）：`[gps-fallback-lit]` 整張變暗，修正後通過。
- **突變**（主 checkout `build/evidence/v8-arch-gyo2-render-c2/mutations.txt`、`mutations_rerun.txt`）：
  - C2 的 10 個：第一次跑 7 個 `no_case`，因為目錄的 `cases` 寫了含逗號的案名（逗號是篩選的分隔符號）→ 改成前綴＋`*`。`ps-euclidean-depth` 存活：L4 的場景只畫遮擋物，地面本身不在 cube 裡，深度用 Chebyshev 或歐氏距離都比不出差別 → 加 `[gps-depth-along-axis]`（地面後方 0.15 單位的一整片投影物：沿每條光線都是地面的 1.15 倍遠，用軸向距離時地面全亮；用距離時偏軸的像素被自己後方的面遮住）。重跑 8 個 killed，10/10。
  - C1 的 15 個（`shadow_mutations.json` 全部重跑：find 落在本卡改過的程式，或殺它的測試本卡改過）15/15 killed。`sh-normal-bias-sqrt2` 的 find 照新程式改（`shadow->biases.normal * √2`），replace 留同樣的錯。
  - 其他目錄 find 落在改動行的 9 個（D184）：`view_fallback_mutations.json` 4 個（3 killed、`rv-array-plane-bound` wrong_failure，見下）、`lod_fade_mutations.json` 2、`phase_mutations.json` 1、`ssao_mutations.json` 1 killed；`sdl_mutations.json` 的 `d3d12-point-fallback-unfilled` 只在 Windows 跑（本機 skipped）。這兩條 find 照新程式改（`kFallbackPointShadowLayers`；`shape != Array`），expect 不動。
  - `rv-array-plane-bound` 在 Metal 是 wrong_failure：突變後把平面的 Depth target 當陰影 array 綁上，Metal 的 validation 在 draw 時 abort（`incorrect type of texture (MTLTextureType2D) … expect MTLTextureType2DArray`），沒跑到 `[gs-array-plane]`；測試仍失敗。本卡只把 `!array` 換成 `shape != Array`，突變前後的行為和 gyo2 相同；同 C3 的 `rv-array-as-plane-texture`（平台差異，Lavapipe 上未確認）。沒有加 `platforms`（那是改判定），交主會話。
  - `hdr_mutations.json` 的 `tm-colour-space-encoded` 在 gyo2 基準點就對不上（C3 已列後續小事），本卡沒動。
- **重建後**：`render.*`、`sdl_gpu.*` 43 個 ctest 全過（Metal）。

## 審查與修正

PR #484 開出後兩個審查並行，範圍都是 `497347a16..c99f8b347`，報告在主 checkout `build/evidence/v8-arch-gyo2-render-c2/`：

- 設計審查（Opus 5.5／high，`design-review-c99f8b347.md`）：機制合理，深度重建、cube 面表、bias、Gaussian、剔除都逐條對過 Bevy；0 blocker、4 should、5 nit。
- 純粹 Code Review（Fable 5.2／high，pure-code-reviewer，prompt 只有範圍，`pure-code-review-c99f8b347.md`）：沒有會直接出錯的 bug；高 2（H1 預算不看可見性、H2 陰影掛到光的兩套機制）、中 6、低 7。

處理寫在宣告第 3.8 節。改了：LOD 原點照 Bevy 用一台相機（推翻第 3.7 節第 4 點：用光的位置時幾乎永遠選最近一級）；只給相機收下的燈分配陰影（`PointLightsFor`，`PlanPunctualShadows` 收相機）；種類常數放進 `LightingLimits.h`；`LightsFor` 的陰影參數不給預設值；範圍球用 `Math::Sphere`；聚光的外角在抽出時夾住；聚光 view 的基底改用 Duff et al.；註解、錯誤訊息、`kPointShadowScale`。記成 RC-C2-3～6：複製的成本、兩套掛法收成一個、cache 的容量取整、adapter 與數學的小整理。

設計審查 S3 的一句不成立：它說 `ApplyShadows` 不論有沒有方向光陰影都設 `shadows`，程式在沒有計畫的燈時先 return。

改判定（宣告沒寫的）：

- `PlanPunctualShadows` 多了相機參數，CPU 與 GPU 測試都給一台看得到燈的相機（CPU 的 `Camera3d({0, 0, -5})`；GPU 的 `PunctualCase` 放一台在 (4, 4, −100) 的相機）。守的性質（順序、層、bias、上限）不變；新加的性質「沒有相機收下的燈不分配」由 `[ps-plan-seen]` 守。
- `[ps-pass]` 加判「pass 的 `lodPosition` 是給的那個」（原本隱含是光的位置）。
- `LightsFor` 沒有預設參數後，`LightingTests.cpp` 5 處、`ShadowTests.cpp` 3 處明寫 `{}`，判定不變。

新判定：`[ps-plan-seen]`、`[ps-plan-no-camera]`、`[ps-plan-lod-main]`、`[ps-plan-lod-any]`、`[ps-spot-clamp-light]`、`[ps-spot-basis-smooth]`。四項修正各用暫時改回舊行為的方式確認測試會失敗（全部的燈都分配、LOD 不看 target、外角不夾、舊的 Y／X 基底），沒有加進突變目錄（門檻 10）。

突變目錄的 find 跟著改了 5 條（`ps-spot-not-after-cascades`、`ps-range-unculled`、`lt-cone-angles`、`lt-layers`、`lt-no-range-kept`），replace 留同樣的錯。審查後的重跑（D184：程式與殺它的測試這一輪都改了的兩個目錄全跑，加上錯誤訊息那行改了的 `rv-array-plane-bound`；主 checkout `build/evidence/v8-arch-gyo2-render-c2/mutations_review.txt`）：`shadow_mutations.json` 25/25 killed、`lighting_mutations.json` 30/31 killed（`sm-linear-tonemapped` 是 stale：find 在 `standard_linear.frag.hlsl`，基準點 `497347a16` 就已對不上，本卡沒碰那個檔，列後續小事）、`rv-array-plane-bound` 仍是 Metal 的 wrong_failure（同上）。重建後 `ctest -L 'cpu|shader|gpu'` 340/340（Metal）。
