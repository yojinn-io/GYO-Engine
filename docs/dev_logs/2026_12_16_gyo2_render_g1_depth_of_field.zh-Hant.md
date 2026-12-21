<!-- batch: 2026_12_16_gyo2_render_g1_depth_of_field -->
# 2026-12-16 渲染管線線 G1：景深（`v8-arch-gyo2-render-g`）

Owner：渲染 G 段的任務卡。分支 `claude/gyo2-render-g-35f83e`（從 `gyo2`），draft PR #525。作者 Opus 5.5／high。宣告：[G 段小宣告](../architecture/target/v2/render-pipeline-g-declaration.zh-Hant.md)第 1 節，實作時的變動在第 1.7 節。

## 前提

- 動工前核准：使用者 2026-12-16「照建議，都核准」（HANDOFF `v8-arch-gyo2-1216-approve-wave1`）；Q-G-1＝A（G2 做）。順序 G1 → G2 → G3。
- 門檻：突變 20。估時 18～26 h。
- 不碰：Kernel、camera、net、object_fps_pvp。參考：Bevy `6a911653f` 的 `bevy_post_process/src/dof`（`mod.rs`、`dof.wesl`、`gaussian_blur.wesl`）。
- 本機負載：約 12 張卡同時工作，建置 `ninja -j4`、測試 `ctest -j4`（GPU 標籤 `-j2`）、突變一次一條（`CMAKE_BUILD_PARALLEL_LEVEL=4`）。

## 做了什麼

- **元件**：`DepthOfField{mode, focalDistance, sensorHeight, apertureFStops, maxCircleOfConfusionDiameter, maxDepth}`（`Drawables.hpp`，預設同 Bevy；`DepthOfField::Mode{Bokeh, Gaussian}`），`world_render` 登記。
- **render**：`DepthOfField.hpp/.cpp`——`DepthOfFieldCocScale`（Bevy 的 `coc_scale_factor`，view 高從 `clipFromView` 取）、`ViewDepthOfField`／`ViewDepthOfFieldOf`（投影的兩個 z 項）、`DepthOfFieldSkipped`、`CameraDepthOfFieldPasses`（Gaussian 兩個 pass；Bokeh 兩個 pass，輔助 target 從 `RenderTargetCache::Take` 借）。`ShaderAbi.hpp` 加三支 shader 的名字與 `DepthOfFieldParameters`（48 bytes）。`RenderTargets` 公開 `PictureDescOf`，內部 `FollowingDescOf` 取代 `MakePicture`；`PictureNeedOf` 的參數改名 `readsAround`。
- **shader**：`DepthOfField.hlsli`（CoC、Gaussian、box blur）＋`dof_gaussian.frag`、`dof_bokeh_first.frag`（MRT）、`dof_bokeh_second.frag`；`sdl_gpu` 嵌進去、`sdl_gpu.linkage` 的全畫面 pixel 清單加三支。
- **camera_render**：`ExtractDepthOfField`（新 System，`ExtractCameras` 之後、`ExtractCameraSettings` 之前；只看 3D 相機；MSAA 的相機不跑、記 `depthOfFieldSkipped`）；`PictureNeedOf` 多「有景深」一個條件；`QueueDepthOfFieldPasses`（bloom 之後、tonemapping 之前）。
- **mesh_render**：`MeshRenderStatus::DepthOfFieldSkipped()`。
- **文件**：G 宣告狀態改「已核准」、Q-G-1 記 A、第 1.7 節；`render.zh-Hant.md` 加 RD〔景深〕與 RC-G1-1～4，C 段的 RC-C1-1～4、RC-C1-8、RC-C2-1～6、RC-C4-1～4 原文搬進 Replacement Criteria（主會話〈後續小事〉的約定）。

## 卡片判

見宣告第 1.7 節（名字、畫面的描述只寫一處、GPU 判定 24×16、突變的取捨、既有突變的 find）。

## 測試

- `render.data`：新 `DepthOfFieldTests.cpp` 6 案（`[dof-defaults]`、`[dof-coc-scale-*]`、`[dof-view*]`、`[dof-gaussian-*]`、`[dof-bokeh-*]`、`[dof-none]` 等），CPU 參考新 `DepthOfFieldReference.hpp`（倍精度、Inverse 求距離；Gaussian 的權重照 GPU 用 float）。
- `render.extract`（`PipelineWorldTests.cpp`）2 案：順序 TAA → bloom → DOF → tonemapping → FXAA、讀相機的深度、Bokeh 的輔助 target 寫過再讀（`FirstUnwrittenRead` 空）；只有 `DepthOfField` 也有畫面、MSAA 的相機不跑並計數、2D 相機不看。
- `sdl_gpu.shaders`：三支 shader 的資源數對 ABI（`[sg-dof-*]`）。
- 新 ctest `sdl_gpu.dof`（gpu）6 案：24×16、近（z 2）遠（z 20）兩個平面；焦點在近平面時近平面 ±0、焦點在遠平面時遠平面 ≤1（條紋的 CoC 不到一像素）、Gaussian 與 Bokeh、bytes 與 Hdr、`maxDepth`、`maxCoc`、正交、透明背景的 alpha，各對 CPU 參考 ≤2 byte。
- 實測（Metal，本機）：對參考最遠 1 byte（Gaussian bytes 1、Hdr 0；Bokeh bytes 1、Hdr 1；遠焦 1；`maxDepth`、`maxCoc`、正交 0；透明 1）。Lavapipe 待 L1。
- 第一次在 Metal 上跑：5 案失敗，都是參考的錯——焦平面上深度的捨入讓 CoC 是極小的正數，Gaussian 的 support 為 1、權重在 float 下溢成 0，`w1 / (w0 + w1)` 在倍精度的參考裡是 0/0（GPU 乘 0 不受影響）；參考改成用 float 算權重、權重為 0 的那對不加。另一個是 `[gd-alpha-edge]` 選錯像素：gather 式的景深用每個像素自己的 CoC，背景不被前景模糊，部分覆蓋在平面最後一行（x 7）。判定的容差與期待不變。
- 既有：`render.*` 8 個、`camera.module`、`ui.*`、`performance_overlay.module`、`sdl_gpu` 的 cpu 標籤全過；gpu 標籤 23 個在 Metal 全過（`ui.contract`、兩個 example、`sdl_gpu.fence_reuse` 的執行檔沒建，Not Run）。

## 改判定的檢證

無（既有測試的判定沒改）。

## 突變

照 D184 選，Mac 本機（Metal）：

| 目錄 | 結果 |
|---|---|
| `dof_mutations.json`（新） | 20/20 killed |
| `antialias_mutations.json` | 7/7（`PictureNeedOf`、畫面同步、`ExtractCameraSettings`） |
| `hdr_mutations.json` | 9/9（同上） |
| `taa_mutations.json` | 3/3（排序、第二張畫面） |
| `postprocess_mutations.json` | 3/3（排序、bloom 的抽取） |
| `render_mutations.json`、`phase_mutations.json` | 3/3、1/1（shader ABI 與 linkage 的案多了三支 shader） |

- `dof-bokeh-second-no-auxiliary` 第一輪 build_failed：`0.0f * second` 讓編譯器拿掉輔助 target 的綁定，shader 工具在建置時拒絕（t1 空缺）。改成混入 `1e-6`（不到一個 byte），killed。
- 既有突變的 find：`pp-bloom-after-tonemapping`、`pp-bloom-before-resolve`、`pp-fxaa-before-tonemapping` 照新程式改寫；`antialias`、`hdr` 的 `readsAround` 改名。
- 完整重跑（Linux docker）在 PR 合併前做。

## G1 審查後的修正（第二個 commit）

設計審查（Opus／high，`design-review-g1.md`：blocker 0、should 2、nit 7）與純淨 Code Review（Fable／high，`pure-review-g1.md`：高 0、中 5、低 5），都在主 checkout 的 `build/evidence/v8-arch-gyo2-render-g/`。純淨審查的定義不寫 scratch 以外，報告由卡片從 scratch 複製過去。

- 改了：深度 → 距離與透視的 `s / d` 改用投影的 z、w 兩列，不再以 `values[15] == 1` 判正交（M3）；shader 的 Gaussian 權重為 0 時跳出（S1／M1，列進偏離表）；DOF 自己宣告 `before(tonemapping)`，tonemapping 的 mount 回到 D 段的樣子（N1）；`readsAround` → `postProcessed`（N2）；拿掉到不了的檢查（N4／L1）；抽取 System 的 mount 共用 lambda；`DofCircleAt` 與 σ、support 倍數的名字；header 裡沒用的 `Vec2.hpp`。宣告第 1.7 節、RD〔景深〕、RC-G1-5 跟著改。
- 留到 G2：「要不要畫面」的效果清單 OR（S2／M5）、「MSAA 不跑」的兩份判斷與計數位置（N3／M4）。
- 不改、記下：CoC 以 target 的高換成像素、pass 不設 viewport（M2／N6，同 Bevy；RC-G1-5）；`kDepthOfFieldBokehFirstTargets` 無使用者（同 `kTaaTargets`）、參數 `resize＋memcpy` 第三份 → 併入〈後續小事〉C4 結構整理第 6 項；測試 helper 的重複（L5）不動。
- 驗證（Mac 本機，Metal）：`render.*` 8/8；`sdl_gpu.dof／taa／bloom／hdr／fxaa／shaders／linkage` 7/7。突變：`dof_mutations.json` 20/20（5 個 find 照新程式改）、受影響的既有 6 個（`aa-plain-gets-picture`、`aa-fxaa-alone-no-picture`、`re-hdr-no-picture`、`pp-bloom-after-tonemapping`、`pp-bloom-before-resolve`、`pp-fxaa-before-tonemapping`）6/6 killed（`mutations-g1-review.log`）。`pp-fxaa-before-tonemapping` 的 find 還原成 D3 合併時的樣子。
- 順帶看到（不在範圍，轉主會話）：`docs/architecture/target/v2/scripts/render_mutations.json` 的 `gp-world-no-forget`、`p2-filter-ignored`、`p2-new-life-kept`、`p3-mesh-old-life-kept` 四個 find 在 gyo2（`46168d84b`）上就已不剛好出現一次，不是這批造成的。

## 沒做／之後

- G2（motion blur、Q-G-1 A 的相機切換旗標）、G3（`timeline_render`）。
- L1（三平台；Windows 的 DXIL linkage、Linux 的 Lavapipe）：第一個 commit 的 run 49791495716 進行中，結果記在下一批。
