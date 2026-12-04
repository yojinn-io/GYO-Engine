# 2026-12-04 渲染管線線 D2：MSAA 與 FXAA、相機的畫面一般化（`v8-arch-gyo2-render-d2`）

Owner：渲染 D 段的任務卡。分支 `claude/gyo2-render-d-4b5070`（從 `gyo2`），PR #420（base `gyo2`）。作者 Opus 5.5／high。宣告：[D 段小宣告](../architecture/target/v2/render-pipeline-d-declaration.zh-Hant.md)第 0、2 節。

## 前提

- 使用者 2026-12-03 定四題（「#420 照建議」，HANDOFF `v8-arch-gyo2-render-d-q`：Q-D1-1 A、Q-D2-1 A、Q-D2-2 A、Q-D3-1 A），動工前核准在 head `31eb7705c`（「#415 #416 #417 #418 #419 #420 核准」，HANDOFF `v8-arch-gyo2-approve-415-420`）。D 段在第 2 波、C1 之後；卡內 D2 → D1 → D3。
- 動工時 fetch＋一般 merge gyo2（`036373be4`，含 C1 的 `a52aa0e90`）。
- 不碰：Kernel、camera、net、object_fps_pvp。

## 做了什麼

- **元件**（`Drawables.hpp`，`world_render` 登記）：`Msaa{Off=1, Sample2, Sample4, Sample8}`（預設 `Sample4`，沒有元件＝`Off`）、`Fxaa{edgeThreshold, edgeThresholdMin}`（`Sensitivity` 五級，預設 `High`／`High`）。
- **render 的資料**：`RenderTargetDesc::samples`（`CreateTarget` 斷言 1、2、4、8 與多重取樣只能是 plane）；`RenderPass` 加 `PassResolve{source, target}`（`WritesOf`、`ReadsOf`、`TargetOf`、`PassKindName`）；資料側的三個檢查 `FirstMultisampledRead`、`FirstMismatchedResolve`、`FirstDepthOfOtherSamples`，後端 `RequireRenderContracts` 斷言。
- **相機的畫面**（`RenderTargets.hpp`）：`HdrCamera`、`HdrTargets`、`SyncHdrTargets` 換成 `CameraPictureNeed`、`CameraPictures`、`SyncCameraPictures`：畫面（`Hdr` 時 `Rgba16Float`，否則 `Rgba8Unorm`；`Linear`）、多重取樣畫面、輸出前畫面；深度以（目標、sample 數）為鍵。`ExtractedCamera` 的 `hdr` 從 `optional<TextureId>` 變成 `bool`，畫面在 `picture`、`multisampled`、`encoded`，另加 `fxaa`。
- **合成**（`Compose.cpp`）：`PhaseTarget` 三段（多重取樣畫面、畫面、目標）；清多重取樣畫面 → 場景 → `PassResolve` → `PostProcess` → 輸出 pass（tonemapping／tonemapping＋FXAA／FXAA／複製）→ `Overlay`；公開 `FxaaPass`、`CopyPass`。
- **shader**：`copy.frag.hlsl`（在 texel 中心 `Sample`：DXC 剝掉沒讀的取樣器，內建 shader 要真的用它）、`fxaa.frag.hlsl`（Rendu 的 FXAA 3.11，MIT 與 NVIDIA BSD-3 授權照錄；和 Bevy 的兩處不同寫在檔頭）；`ShaderAbi.hpp` 的 `kCopy*`、`kFxaa*`、`FxaaParameters`、門檻表。
- **camera_render**：`ExtractCameraSettings` 讀 `Msaa`、`Fxaa`，給要畫面的 3D 相機需要，每台 3D 相機的深度＝`DepthOf(target, samples)`；Resource 改名 `CameraPictures`。
- **sdl_gpu**：sample 數進 target、深度、三種 pipeline 的鍵；多重取樣的貼圖只有畫的用途；`SupportedSamples` 降級、`FrameTally::fewerSamples`、Plugin 的 `FewerSamples()`；`RecordPassResolve`（`LOAD`＋`STOREOP_RESOLVE_AND_STORE`；source 被降成一個 sample 時複製）；3D pass 的深度與顏色 sample 數不同時跳過、計數。

## 卡片判

- 畫面不用 C1 的 `RenderTargetCache`：生命週期是「這台相機這一幀要不要」，以需要為鍵比 3 幀的快取準，也不必改 A4 的生命週期判定。
- `copy.frag` 用 `Sample` 不用 `Load`：沒讀的取樣器會被剝掉，資源數就和 ABI 的 1 對不上。
- 3D pipeline 的鍵：sample 數另寫一行先比（`if (p.samples != samples) continue;`），原本的鍵那一行不動（既有突變 `g3-key-*`、`mt-pipeline-key-without-fragment` 的 find 照樣成立）。
- MSAA 的相機上 SSAO、TAA 不跑、計數（宣告第 2.3 節第 5 點）：兩個效果都還沒有，D2 寫不出；隨 C4、D3 補案與突變。

## 測試

- `render.data`（`RenderTests.cpp`）4 案：`[aa-msaa-*]`、`[aa-fxaa-*]`、`[aa-target-samples-default]`、`[aa-resolve-*]`、`[aa-multisampled-*]`、`[aa-depth-samples*]`；`TonemappingTests.cpp` 1 案 `[cp-*]`。
- `render.pipeline3d`（`Pipeline3dTests.cpp`）3 案：`[aa-scene-multisampled]`、`[aa-phase-*]`、`[aa-msaa-*]`、`[aa-output-*]`。
- `render.extract`（`PipelineWorldTests.cpp`）1 案：`[aa-extract-*]`。
- `sdl_gpu.shaders`（`SDLGPUTests.cpp`）1 案：`[sg-aa-*]`。
- 新 ctest `sdl_gpu.msaa`、`sdl_gpu.fxaa`（gpu，`plugins/sdl_gpu/tests/AntiAliasTests.cpp`）3 案；FXAA 的 CPU 參考 `plugins/sdl_gpu/tests/FxaaReference.hpp`（輸入用 GPU 經複製 pass 回讀的同一份 bytes，取樣器照 clamp-to-edge 與雙線性；斜邊避開 45°，不讓分支落在相等上）。

## 改判定的檢證

| 改的判定 | 守的性質 | 放寬面 | 收緊面 | 放寬的性質由誰繼續守 | 證據 |
|---|---|---|---|---|---|
| `[tm-sync-format]`：中間圖 `Nearest` → `Linear`（宣告第 0.4、2.4 節，核准時已列） | Hdr 相機的中間圖是 `Rgba16Float`、跟著目標 | 無 | 無 | —（tonemapping 在自己的像素讀，`Linear` 與 `Nearest` 讀同一個 texel：`sdl_gpu.hdr` 的 `[gh-pixel-mapped]` 照過） | `TonemappingTests.cpp` 的 Hdr 案；`tm-sync-filter` 改寫成守 `Linear` |
| `render: Hdr cameras' targets` 與 `render_extract: Hdr 3D cameras` 改用 `CameraPictureNeed`／`picture`（名字與形狀改了） | 每台一張中間圖、跟著目標、深度每個目標共用、留與放的時機 | 無 | 深度的鍵從「目標」變成「目標、sample 數」（sample 數都是 1 時和原本一樣） | — | 同上兩案；`hdr_mutations.json` 的 `tm-sync-*`、`re-hdr-*` 改寫 find、意思不變 |
| `[re-hdr-2d-ignored]` 加 `!flat->hdr` | Hdr 在 2D 相機上不看 | 無 | 2D 相機的 `hdr` 也要是 false | — | `PipelineWorldTests.cpp`；`re-hdr-2d-looked-at` 的新 find 由它殺 |

## 驗證

- **本機（Apple Silicon、Metal）**：建置目錄 `build/target/_build/test` 從頭建（含 shader 工具的 DXC），整棵樹建置通過、沒有警告。`ctest -L 'cpu|shader|gpu'` 303 個：第一次 `naming.guard` 失敗（`FxaaReference.hpp` 的 namespace 不在 Plugin 底下，N1；改成 `GYO::Plugins::SDLGPU::FxaaReference`），`gyo_os_tests`、`os.wake_fallback` 在機器同時跑別的建置時逾時、單獨重跑即過（和本批無關）；修正後 `render.*`、`sdl_gpu.*`、`naming.*` 34/34。Metal 上 8× 直接支援（`fewerSamples` 0），FXAA 每個像素和 CPU 參考差 ≤ 2。
- **Linux（docker context `gyo-linux`、映像 `gyo-linux-toolchain:l1-20261112`、named volume `gyo-render-d-work`；不 bind mount、不 privileged、不用 host network／pid、不掛 docker.sock）**：preset `ci-linux`（gcc-14）建置通過，建置紀錄沒有 `warning:`。`ctest --preset ci-linux` 285 個中 284 個過，`build.ci` 失敗是容器的原始碼沒有 `.git`（`fatal: not a git repository`，C1 同）。`ctest -L gpu`（Lavapipe＋Xvfb）18/18。Lavapipe 上 8× 降成 4×、計數 2（顏色與深度各一），draw 沒被跳過，邊緣像素是中間值。
- **突變（D184，Linux）**：新 `antialias_mutations.json` 第一次 28 個中 24 個 killed：`aa-sync-multisampled-not-made` 是 wrong_failure（沒帶標籤的 `REQUIRE` 先失敗，補標籤）；`aa-resolve-source-single-unchecked` 存活（測試的來源大小也不同，被大小的檢查先抓到；改成同大小、同格式的單一取樣來源）；`ga-fxaa-luma-sqrt`、`ga-fxaa-uv2-stepped-back`（我加的、不在宣告的候選裡）存活：這個場景每個像素仍在 CPU 參考的 ±2 內，從目錄拿掉、理由寫進描述。修完重跑 2/2，目錄 26/26 killed（門檻 30）。既有的（find 落在改動行上、或殺它的測試被改）：`hdr_mutations.json` 31/31、`phase_mutations.json` 3/3、`target_mutations.json` 2/2、`render_mutations.json` 的 `g3-key-*` 3/3、`material_mutations.json` 的 `mt-pipeline-key-without-fragment` 1/1，全 killed。合計 66/66。
- L1：推送後由主會話看。

## 後續事項（本批之外）

- `docs/architecture/target/v2/scripts/render_mutations.json` 的 `gp-world-no-forget`、`g3-cull-front-cw` 在 merge base（`b5a8e6bdc`）就已找不到 find，不是本批造成的，沒動。
