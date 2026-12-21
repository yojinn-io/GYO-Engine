<!-- batch: 2026_12_05_gyo2_render_d1_bloom_fog_grading -->
# 2026-12-05 渲染管線線 D1：bloom、霧、color grading（`v8-arch-gyo2-render-d1`）

Owner：渲染 D 段的任務卡。分支 `claude/gyo2-render-d-4b5070`（從 `gyo2`），PR #420（base `gyo2`）。作者 Opus 5.5／high。宣告：[D 段小宣告](../architecture/target/v2/render-pipeline-d-declaration.zh-Hant.md)第 1 節（實作後的對照在第 1.10 節）。

## 前提

- 動工前核准：D 段 2026-12-03（HANDOFF `v8-arch-gyo2-approve-415-420`）；Q-D1-1 A（2026-12-03）。先後：D2 的 L1 綠 → merge gyo2 → D1 → D3（主會話轉使用者，HANDOFF `v8-arch-gyo2-approve-433-rev2-420-d3`）。
- 門檻：突變 30（D1 照原門檻；D2 的 31 只對 D2，HANDOFF `v8-arch-gyo2-render-d2-mutation-31`）。估時 18～26 h。
- 不碰：Kernel、camera、net、object_fps_pvp。參考：Bevy `6a911653f`（`bevy_post_process/src/bloom`、`bevy_pbr/src/fog.rs`＋`fog.wesl`＋`pbr_functions.wesl`、`bevy_render/src/view/mod.rs`、`bevy_core_pipeline/src/tonemapping.wesl`）。

## 做了什麼

- **元件**（`Drawables.hpp`，`world_render` 登記）：`Bloom`（Bevy 的 `NATURAL`）、`DistanceFog`（`falloff` 是四種的 `variant`，顏色 `Color8`）、`ColorGrading`（`global`＋三段）、`StandardMaterial::fogEnabled`（預設 true）；`Tonemapping::Method::Linear`（`GYO_TONEMAP_LINEAR` 7）。
- **render 的資料**（`RenderCommands.hpp`、`Lights.hpp/.cpp`）：`ViewColorGrading`（白平衡的 3×3 由 CPU 照 Bevy 的 LMS 式子以倍精度算、分段照段打包、要跑的部分的旗標＝Bevy 的 pipeline key）、`ViewFog`（顏色解碼成線性、falloff 的參數）；`ViewLighting` 多 `fog`、`grading`；`ExtractedCamera` 多 `fog`、`grading`、`bloom`、`bloomMips`。
- **ABI**（`ShaderAbi.hpp`、`Lighting.hlsli`、新 `ColorGrading.hlsli`、`Fog.hlsli`、`Bloom.hlsli`）：`GpuView` 在方向光之後加 `GpuFog`（80 B）與 `GpuColorGrading`（160 B）；`TonemappingParameters`＝曲線的 float4＋`GpuColorGrading`；`BloomParameters`（64 B）。
- **grading**（`Tonemapping.hlsli` 的 `ToneMapping`）：色相（HSV）→ 白平衡 → 分段或 exposure → 曲線 → `postSaturation`；`None` 不 grading、`Linear` 不加曲線。tonemapping pass 與 bytes 目標的 `standard.frag` 呼叫同一個函式。
- **霧**（`Fog.hlsli` 的 `ApplyFog`）：Bevy 的四種 falloff、`length` 的距離、方向光的散射乘曝光；`standard*.frag` 四支在打光之後、tonemap 之前（`flags.w`）。unlit 的兩支因此宣告 view 的 buffer。
- **bloom**（新 `Bloom.hpp/.cpp`、`bloom_downsample.frag.hlsl`、`bloom_upsample.frag.hlsl`）：`BloomMipCount`、`BloomMipSize`、`BloomBlendFactor`、`BloomNeedOf`、`BloomTargets`＋`SyncBloomTargets`（每層一張固定大小的 `Rgba16Float` target、以相機實體為鍵）、`BloomPasses`（縮小 N、放大 N−1、最後疊回畫面的 viewport，`Premultiplied`）；`ComposePasses` 在 `PostProcess` 一開頭放（宣告第 1.10 節第 1 點）。
- **camera_render**：`ExtractCameraSettings` 抽 `ColorGrading`、`DistanceFog`、`Bloom`（只有 Hdr 的 3D 相機），同步 `BloomTargets`（Resource 登記在 `camera_render`）。
- **sdl_gpu**：兩支 bloom shader 嵌入（`CMakeLists.txt` 的 shader 表）；後端沒有改動（全畫面 pass、`Premultiplied`、clamp-to-edge 的 linear sampler 都是既有的）。

## 卡片判

- bloom 的 pass 由合成放，不另開 System（宣告第 1.10 節第 1 點）：phase 內的先後是 System 的 before／after，由合成放就不必讓作者知道 bloom 的 System 名。
- bloom 的 13 點只寫一路（Bevy 的 `UNIFORM_SCALE` 與一般路在 scale 1 時取樣點相同）；`BloomUniforms::aspect` 不帶（Bevy 的 shader 沒讀）。
- `BloomMipCount` 以 `bit_width` 寫 `max(ilog2, 2) − 1`：0 也落在 1 層，不另判。`maxMipDimension` 小於 8 時只有一層，`compute_blend_factor` 的 `mip / maxMip` 是 0/0——照 Bevy，不加守衛（AGENTS §3）。
- grading 在 shader 裡跑完整的（Bevy 的 mesh pipeline 沒有色相、白平衡、分段的 shader def）；灰色的色相取 0（WGSL 與 HLSL 的 0/0 不保證一致）；Bevy 分段下緣 margin 混 midtones 與 highlights 的寫法照原樣。四項寫進宣告第 1.10 節第 2 點的偏離表。

## 測試

- `render.data`：新 `ColorGradingTests.cpp`（`[cg-*]`，白平衡矩陣對 Bevy 的式子手算值、CPU 參考 `ColorGradingReference.hpp`）、`FogTests.cpp`（`[fog-*]`，`FogReference.hpp`）、`BloomTests.cpp`（`[bloom-*]`：預設、層數與大小對 `BloomReference.hpp`、`compute_blend_factor` 三組設定逐層 1e-6、`BloomTargets` 的留／重建／放掉、`BloomPasses` 的順序、輸入、目標、viewport、混合與參數）。
- `render.extract`（`PipelineWorldTests.cpp`）1 案：Hdr＋MSAA＋Bloom 的相機、沒有 Hdr 的、2D 的；bloom 的 16 個 pass 在 resolve 之後、作者的 `PostProcess` 之前、tonemapping 之前；`FirstUnwrittenRead` 為空；下一幀同一組、viewport 變了重建、拿掉 `Bloom` 放掉。
- `sdl_gpu.shaders`（`SDLGPUTests.cpp`）1 案 `[sg-bloom-*]`；`[gl-abi-resources]` 改（下節）。
- 新 ctest `sdl_gpu.fog`、`sdl_gpu.bloom`（gpu，`PostProcessTests.cpp`）：霧 4 案（四種 falloff × 1 m／50 m、`fogEnabled` 關、沒有霧、Hdr 畫面、方向光散射乘曝光、bytes 目標上霧在曲線之前）；bloom 3 案（亮度 8 的擴散與 CPU 參考、`EnergyConserving` 與 `Additive` 的中心、Bevy 的 512 鏈、門檻、viewport 的讀寫範圍）。CPU 參考照 GPU 的雙線性（clamp-to-edge、像素中心）走 Bevy 的鏈。
- `sdl_gpu.hdr` 加 grading 一案（`[gg-*]`，tonemapping pass）；`sdl_gpu.lighting` 加 `[gl-grading-in-shader]`（bytes 目標的 `standard.frag`）。
- 既有的 `TonemappingPass` 呼叫（`Pipeline3dTests.cpp`、`TonemappingTests.cpp`、`MaterialTests.cpp`）多傳一個 `ViewColorGrading{}`；`hdr_mutations.json` 裡含 `TonemappingPass(…camera…)` 的 find 跟著多 `camera.grading`（意思不變）。

## 改判定的檢證

只改了一個判定：`sdl_gpu.shaders` 的 `[gl-abi-resources]`（`LightingTests.cpp` 的 `sdl_gpu shaders: StandardMaterial's shaders use what render's material ABI says`）。

1. **守的性質**：每支內建的 `StandardMaterial` shader 宣告的資源（貼圖、view 貼圖、uniform、storage texture、storage buffer）和 render 的 ABI 一致，後端照它綁定。
2. **放寬面**：unlit 兩支（`standard_unlit*.frag`）的 storage buffer 期待值 0 → 1。原本守的「unlit 完全不讀光照的 buffer」放寬成「unlit 只讀 view 的 buffer」。原因是 Q-D1-1 A（unlit 也套霧）和 Q-B4-4 A（只要相機資料的 shader 也宣告 view 的 buffer，不宣告點光源），宣告第 1.4 節 D1-3 已補。
3. **收緊面**：期待表的貼圖數改成逐支寫。原本由 `storageBuffers != 0` 推出貼圖數（有光照＝4 張、沒有＝1 張），unlit 有了一個 buffer 之後這個推法會把 unlit 當成 4 張；現在貼圖、view 貼圖、storage buffer 三欄各自比對，不再互相推。unlit 宣告兩個 buffer（連點光源也讀）仍然失敗（逐欄等號）。
4. **放寬的性質由誰繼續守**：
   - 「unlit 不讀點光源」：本案的 storage buffer 仍是等號（1，不是 ≤ 2）。`LightingStorageBuffersAccepted` 與後端的 `[gl-abi-*]` 檢查擋 3 個以上。
   - 「unlit 讀的那個 buffer 是 view 的、而且真的用到」：`sdl_gpu.fog` 的 unlit 案（`PostProcessTests.cpp` 的 `[gf-linear]`～`[gf-atmospheric]`、`[gf-flag-off]`、`[gf-none]`）在 GPU 上量霧的顏色。綁錯 buffer 或沒讀就畫不出 Bevy 的值。突變 `pp-fog-view-z`、`pp-fog-exponential-squared-unsquared`（`Fog.hlsli`）由 unlit 的 falloff 案殺掉。
5. **根據與證據的位置**：
   - 判定：`plugins/sdl_gpu/tests/LightingTests.cpp`（`[gl-abi-resources]`）。
   - 守放寬面的案：`plugins/sdl_gpu/tests/PostProcessTests.cpp`。
   - 宣告：第 1.4 節 D1-3、第 1.10 節第 4 點。
   - 突變結果：下一節。
   - Metal 與 Lavapipe 上都通過：下一節。

### 既有突變的 find 跟著改（4 個）

這批改了原始碼，有 4 個既有突變的 find 在新的原始碼裡找不到。下面逐一確認，意思都不變，只改 find 的字面；改完後殺掉它們的是原本的測試（D184 重跑，下一節）。

| 突變 | 檔案 | 為什麼找不到 | 改法 |
|---|---|---|---|
| `tm-pass-method-lane` | `hdr_mutations.json` | `TonemappingParameters` 多了 grading，大括號初始化的開頭變成巢狀 | find 改成 `TonemappingParameters{{static_cast<float>(method), 0.0F, 0.0F, 0.0F}`，仍是把曲線的編號放錯欄位 |
| `cp-hdr-tonemapping-after-overlay` | `hdr_mutations.json` | `ComposePasses` 的 phase 迴圈在 surface 換手之後多了 bloom 的區塊 | find 連 bloom 的區塊一起含進去，仍是把 tonemapping 搬到 Overlay 之後 |
| `gh-method-lane` | `hdr_mutations.json` | `Tonemapping.hlsli` 的 `ToneMapping` 多一個 grading 參數 | find 改成 `ToneMapping((uint)tonemapping.x, straight, grading)` → `.y`，仍是讀錯欄位 |
| `sm-no-tonemap-in-shader` | `lighting_mutations.json` | `standard.frag` 在 tonemap 之前插了霧，呼叫改成 `ToneMapping(view.counts.z, light.rgb, view.grading)` | find 照新的呼叫，仍是拿掉 shader 內的曲線 |

## 驗證

- **本機（macOS、Metal）**：
  - 合併 `origin/gyo2`（這次進來的提交只動 object_fps_pvp 與文件，沒碰 engine、plugins、tests/common）後完整重建，`ctest -j6` 318/318 通過。
  - 建置沒有 `warning:`。
- **Linux（docker context `gyo-linux`、映像 `gyo-linux-toolchain:l1-20261112`、named volume `gyo-render-d-work`；不 bind mount、不 privileged、不用 host network／pid、不掛 docker.sock）**：
  - preset `ci-linux`（gcc-14）建置通過，建置紀錄沒有 `warning:`。
  - `ctest --preset ci-linux` 只有 `build.ci` 失敗：容器裡的原始碼沒有 `.git`，D2 也是這樣。
  - `ctest -L gpu`（Lavapipe＋Xvfb）20/20，含新的 `sdl_gpu.fog`、`sdl_gpu.bloom`。容差照 Metal 的設定（±2），沒有放寬。
- **突變（Metal）**：
  - `postprocess_mutations.json` 27/27 killed（門檻 30 以內）。第一輪 21/27，6 個是 `wrong_failure`：測試失敗了，但輸出裡沒有 `expect` 的 tag。原因是 doctest 把 struct 成員的 `const char*` 當訊息時印成「logged: 1」。`HdrTests.cpp` 的 grading 迴圈與 `PostProcessTests.cpp` 的霧迴圈改用 `std::string(tag)` 後，這 6 個重跑都 killed。測試的判定沒改，只改訊息。
  - D184 重跑（find 落在這批改動的行、或 `cases` 對到這批改的測試案）：
    - `render_mutations.json` 6/6
    - `hdr_mutations.json` 29/29
    - `lighting_mutations.json` 2/2
    - `material_mutations.json` 3/3
    - 共 40/40 killed，含上表 4 個改了 find 的。
- **後續**：RC-D1-2（霧的散射照陰影衰減）排在 D3 之後，同一張卡。動工前先寫一小節宣告，交主會話核准（主會話 2026-12-05，批次表〈後續小事〉）。
