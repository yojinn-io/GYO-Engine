# 2026-12-09 渲染管線線 C4：depth＋normal prepass、SSAO（`v8-arch-gyo2-render-c4`）

Owner：渲染 C2–C4 的任務卡。分支 `claude/gyo2-render-c4-047b55`（從 `gyo2` `cb409de5d`），PR 見下（base `gyo2`）。作者 Opus 5.5／high。宣告：[C 段小宣告](../architecture/target/v2/render-c-shadow-environment-declaration.zh-Hant.md)第 5 節（實作補充第 5.7 節）。

## 前提

- 使用者動工前核准：HANDOFF `v8-arch-gyo2-approve-415-420`；Q-C3-1 A、Q-C4-1 A（C 頁第 6 節）。主會話排的順序：C4 先做（upper tier），合併後 C3、C2 各自從 gyo2 開。
- C1、E0 都已在 gyo2（第 5.1 節的前置）。
- 程式比宣告優先；偏離 Bevy 的地方寫衝突點與膠水（C 頁第 5.7 節）。

## 事前宣告（D184）

- **判定**：C 頁第 5.4 節 L1～L7。標籤：`[pp-*]`（render.data、render.shader_data、render.pipeline3d、render.extract）、`[ss-*]`（`sdl_gpu.ssao`）、`[sc-*]`（`sdl_gpu.compute`）、`[sg-ssao-*]`（`sdl_gpu.shaders`）。
- **突變**：新 `tests/common/render/ssao_mutations.json`，15 個（門檻 15）。和第 5.5 節的預定差三個，換成三個（理由在目錄的 description 與 C 頁第 5.7 節第 12 點）。
- **既有判定的改動**：`[gl-abi-resources]` 的期待值。`standard`、`standard_linear` 多讀 AO 一格（kLit＝陰影＋AO 的位元）。這是第 5.3 節第 5 點改了 ABI 的結果，判定守的性質（內建 shader 的資源數和 ABI 一致）不變。第 5.4 節寫「既有判定的改動：無」，這一列是宣告沒料到的（見「卡片判」第 6 點）。

## 卡片判（偏離宣告的地方）

詳見 C 頁第 5.7 節，這裡只列要點：

1. DI 改號 RD-23 → **RD-28**（D1 已用 RD-23）。
2. 沒有 `QueuePrepass`／`QueueSsao` 兩個 System：prepass 從 `Queue3d` 的 `Pass3D` 導出（`PrepassOf`），SSAO 接在後面，都在 `Queue3dPasses` 裡。
3. prepass 的 depth 用相機畫面那份每個（target、sample 數）一張的 Depth。法線與 SSAO 的 target 放 `PrepassTargets`。
4. A2：`DepthDraw::material`、prepass variant 退回 Main，prepass 與陰影 pass 都用材質的 vertex 階段。
5. SSAO 的移植差異：view 深度鏈、補到 16、computed Hilbert、`Rgba8Unorm` 的深度差、`SampleLevel`、mip 四捨五入、AO target 跟著相機 target。
6. **`[gl-abi-resources]` 的期待值改了**（上面「既有判定的改動」）：`StandardMaterial` 讀 AO 是宣告要的，資源數跟著多一格。只改期待值的位元，判定的寫法不動。
7. `PbrReference.hpp`（CPU 參考）沒有加 AO：沒有 AO 時兩者相同，有 AO 的像素由 L4 判。
8. 遊戲的 compute shader 不支援；`sdl_gpu.compute` 用內建的 preprocess shader。

## 做了什麼

- **資料側**（render）：
  - `Drawables.hpp`：`DepthPrepass`、`NormalPrepass`、`ScreenSpaceAmbientOcclusion`（`QualityLevel`、`SampleCountsOf`）。
  - `RenderCommands.hpp`：`PassCompute`、`ComputeOutput`、`PassDepth::normals`、`DepthDraw::material`、`PassWrites::others`、`ViewLighting::ambientOcclusion`。
  - `RenderTextures.hpp`：`levels`、`storage`、`Rgb10a2Unorm`、`R16Float`。
  - `RenderTargets.hpp`：`SsaoPictures`；`SyncCameraPictures` 對有 prepass 的相機給 depth。
  - `Prepass.hpp/.cpp`（新）：`PrepassNeedOf`、`SsaoSkipped`、`PrepassTargets`／`SyncPrepassTargets`、`SsaoDepthChainSize`、`PrepassOf`、`SsaoPasses`。
  - `ShaderData.hpp`：`ShaderPass::Prepass`、`ResolveVariantBy` 的退回。
  - `Shadows.cpp`：`ShadowPassFor` 以（網格、vertex 階段）分 draw。
- **shader**：
  - `Mesh3D.hlsli` 的 `precise` 共用式子；`depth.vert` 改用它。
  - `prepass_normal.frag`。
  - `Ssao.hlsli`、`ssao_preprocess_depth.comp`、`ssao.comp`、`ssao_spatial_denoise.comp`（Bevy 的移植，註明出處與授權）。
  - `Pbr.hlsli` 的 `PbrViewAmbientOcclusion`；`StandardMaterial.hlsli` 開 `GYO_VIEW_AMBIENT_OCCLUSION`。
- **Module**：
  - `camera_render` 抽三個元件、同步 `PrepassTargets`。
  - `mesh_render` 的 `Queue3dPasses` 放 prepass、SSAO，主 pass `clearDepth = false`；`MeshRenderStatus::SsaoSkipped()`。
- **sdl_gpu**：
  - compute pipeline 的建立與快取；`RecordPassCompute`。
  - storage 與 mip 的 target；新格式。
  - depth pass 的法線 target 與材質的 vertex 階段。
  - view 貼圖格 4 的 AO（不寫深度的 draw 綁白）。
  - shader 工具與內嵌表加 compute 階段。

## 測試

- 新 `tests/common/render/PrepassTests.cpp`（L1、L2，8 案）；`PipelineWorldTests.cpp` 一案（L3）。
- 新 `plugins/sdl_gpu/tests/SsaoTests.cpp`：`sdl_gpu.ssao` 5 案、`sdl_gpu.compute` 1 案（L4）。新測試 shader `test_depth_equal`。
- `SDLGPUTests.cpp` 一案（`[sg-ssao-*]`：prepass 法線與三個 compute shader 的資源數、thread group）。`LinkageTests.cpp` 把 prepass 的 fragment 配到 vertex3D、compute 不參與配對。
- 輸入的改動（期待值不動）：`RenderTests.cpp`、`plugins/sdl_gpu/tests/ShadowTests.cpp` 改用 `R::DepthDraw`（`PassDepth::draws` 的型別變了）。

## 既有突變的 find（D184）

只改 find／replace 的字，突變的意思不變（find 在本批改的檔、字變了）：

- `docs/architecture/target/v2/scripts/render_mutations.json`：`g3-cull-front-cw`、`g3-transform-world-ignored`、`g3-transform-order`、`mh-status-not-told`。
- `antialias_mutations.json`：`aa-depth-shared-across-samples`。
- `hdr_mutations.json`：`tm-sync-depth-per-camera`。
- `lighting_mutations.json`：`lt-exposure-ignored`。
- `material_shader_mutations.json`：`ms-resolve-across-stages`、`ms-resolve-other-colour-space`、`ms-vertex-parameters-not-pushed`。
- `phase_mutations.json`：`gf-unknown-not-counted`、`gd-depth-pass-picture-not-given`、`rd-writes-3d-depth-dropped`、`rd-unwritten-drawing-ignored`、`rd-drawn-not-recorded`。

## 驗證

- **本機**（macOS arm64、Metal，preset `test`）：
  - `ctest -L "cpu|shader|gpu"` 326/326 過。gpu 的 25 個在 Metal 上跑，含新的 `sdl_gpu.ssao`、`sdl_gpu.compute`，這就是 L6。
  - 實測值：
    - AO 的可見度：空地地面 217、空地牆面 220、牆角 147（`[ss-open]`、`[ss-corner]`）。
    - StandardMaterial 牆角的綠色：沒 AO 224、有 AO 183（`[ss-ao-applied]`）。
    - 牆角留下的環境光：白 0.968、灰 0.807（`[ss-ao-multibounce]`）。
  - 既有的像素期待值沒改。
- **Linux（Lavapipe）與 Windows**：本機沒跑，交 L1。DXIL 的連結檢查只在 Windows CI 跑。
- **突變**（D184，證據在主 checkout 的 `build/evidence/v8-arch-gyo2-render-c4/`）：
  - 新 `ssao_mutations.json` 15/15 killed，共跑了三輪：
    1. 第一輪 7/15。其餘 8 個是 `no_case`：test case 名字含逗號，runner 以逗號切 `cases`。改成「第一個逗號前＋`*`」。
    2. 第二輪 7/8。`pp-depth-own-formula` 存活。原因有兩個：有法線的 prepass 後端用 `mesh3d.vert`，測試只比了這一種，`depth.vert` 沒被畫到；quad 的 world 都是單位矩陣，換式子的順序不改變結果。補上「只有深度的 prepass」的比較，再加一個 world 有旋轉、縮放、平移的 quad 之後 killed。`[ss-depth-turned-drawn]` 確認那個 quad 在畫面裡。這是收緊判定（多兩個輸入），期待值不動。
    3. 同一個 test case 的 `pp-normals-signed` 重跑 1/1。
  - 既有的 find 改字 15 個：15/15 killed（`render_mutations.json` 4、`antialias` 1、`hdr` 1、`lighting` 1、`material_shader` 3、`phase` 5）。
- **時間**：本卡會話從 2026-12-08 16:02Z 開始（transcript 的時間戳記），到本機驗證完約 1.7 h，牆鐘。估 28～38 h、停止條件 57 h 都沒碰到；沒有單一問題超過 2 小時。

## 未決（交主會話）

- **X-1**：E3 要的可取樣 prepass depth 複本由誰做。C4 沒做（SSAO 直接取樣同一張 Depth，A2）。可能的答案是「不需要」；E3 若在同一個 pass 裡又讀又寫那張 Depth，就要複本。
- **AO 不取 `min` 的突變缺口**：要有 ORM 貼圖的案才測得到（C 頁第 5.7 節第 12 點）。
