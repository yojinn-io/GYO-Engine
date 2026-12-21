<!-- batch: 2026_12_04_gyo2_render_d2_msaa_fxaa -->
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

## 審查與修正（2026-12-05）

主會話排兩個審查（「排渲染 D、F 的審查」，經監控卡轉）：設計審查（子 agent，Opus／high，批次表〈每批的設計審查〉五項）、純粹 Code Review（`pure-code-reviewer`，Fable／high，prompt 只給範圍）。範圍 `b5a8e6bdc..af73d4972`（D2 一個 commit）。報告在主 checkout 的 `build/evidence/v8-arch-gyo2-render-d2/`。下表「設」＝設計審查、「純」＝純粹 Code Review 的編號。

| 項 | 判 | 理由／做法 |
|---|---|---|
| 設 1、設 9、純 3、純 11（`encoded`） | 修 | 「相機要哪些畫面、輸出 pass 怎麼選」原本分在三處，資料寫得出 hdr＋fxaa＋畫面卻沒有輸出前畫面的狀態（FXAA 靜默消失）。改成：要不要畫面只由 `PictureNeedOf` 判；`CameraPictureNeed` 帶 `fxaa`（原因）不帶 `encoded`（推導結果），輸出前畫面由 `SyncCameraPictures` 從「Hdr 且 Fxaa」推；`CameraPicture{colour, multisampled, tonemapped}` 由 `CameraPictures` 與 `ExtractedCamera::picture` 共用；`AppendOutput` 照 `hdr`／`fxaa` 選（缺 `tonemapped` 是 Programmer Error，斷言）。`encoded` 改名 `tonemapped`（和 `ColourSpace::Encoded` 撞義）。 |
| 設 2、純 4 | 修 | phase 畫在哪張圖只由 `SurfaceOf(phase)`（`PhaseSurface`）定；`PhaseTarget` 照它給目標，`ComposePasses` 逐個 phase 走、在它改變處放 resolve（離開多重取樣畫面）與輸出 pass（到目標），拿掉 `.first(1)`。 |
| 設 4、純 2 | 修 | 降級改成「對每種 render target 格式都支援的最多 sample 數」：顏色與深度一起降，3D pass 照畫（原本逐格式降、兩者不同時整個 3D pass 被跳過）。`[ga-msaa8-skip-counted]` 改成 `[ga-msaa8-drawn]`（skippedDraws＝0，收緊）。Metal 與 Lavapipe 對三種格式支援一樣，這條在兩台上都打不出差別，沒加突變（記在下面）。純 2 (b)（公開能力值、extract 時夾住）不做：資料側照作者要的值、後端計數，是宣告第 2.3 節定的「告訴外面、不擋」。 |
| 設 6 | 修 | resolve 照宣告改回 `STOREOP_RESOLVE`（實作寫成了 `RESOLVE_AND_STORE`，多寫回一次多重取樣畫面）。`PassResolve` 的條文補「之後 source 的內容未定」；合成在 resolve 之後不再碰多重取樣畫面（下一幀先清）。 |
| 設 5 | 修（只改文字） | 「多重取樣的不能取樣」是 SDL_GPU 的限制：`RenderTextures.hpp` 的註解、RD-22 標明，宣告補 RC-D2-5（後端能取樣時放寬）。斷言照留。 |
| 設 7 | 修 | 3D pipeline 的鍵併回一個比較式（`p.samples == samples && …`），`mt-pipeline-key-without-fragment` 的 find 跟著改寫。 |
| 設 8、純 10（`MakeTexture`） | 修一半 | `MakeTexture` 的 samples 移到輸出參數 `error` 之前、不再有預設值。`samples` 換 enum 不做（下一列）。 |
| 純 6、設 8（enum） | 不修 | `RenderTargetDesc::samples` 和 `layers` 同一個寫法（`CreateTarget` 斷言，Programmer Error 用 Assert，AGENTS §1-9）；作者面對的是 `Msaa` enum。換 enum 會動公開資料的形狀，沒有收益。 |
| 純 11（匿名 namespace）、純 12（`ToFxaaParameters(1, 4)`） | 修 | 合成一個；測試改用 `Sensitivity` 的值。 |
| 純 5 | 不修 | `Fxaa` 的五級照 Bevy 的 `Sensitivity`（核准的宣告第 2.3 節）；超出範圍的值只有誤用寫得出（不加守衛）；`kIterations` 等寫死同 Bevy 的 shader。 |
| 純 7 | 不修 | 沒有 `Msaa`＝`Off`、只看 `Camera3d` 是 Q-D2-1 A 與 RC-D2-2；不同 samples 不共用深度是 GPU 的要求（附件的 samples 要一樣）。 |
| 純 8 | 不修 | 只換 FXAA 時重建全部：切換是少見的事件；畫面跟整個目標大小是 A4 的規則（RC-A4-6、RC-D2-4 管記憶體）；多重取樣畫面沒有 sampler 用途，`Linear` 不影響它。 |
| 純 9 | 不修 | 只有一個後端；規則表等第二個後端出現再收（AGENTS §2.2 先問該不該存在：現在不需要）。 |
| 純 10 其他 | 不修 | resolve 是明示的 pass 是宣告核准的偏離（RC-D2-1）；略過 resolve 記在 `skippedDraws`、`fewerSamples` 是事件數，和既有計數同一形狀；SDL 的 sample count 值是連續的 API。 |
| 純 12 其他 | 不修 | `FxaaReference` 驗後端與取樣的一致，演算法本身由 flat／between 的性質檢查獨立驗（D2 已知的限制）；固定索引就是合成順序的契約；sdl_gpu tests 的 helper 重複是既有的。 |
| 純 1 | 修（Q-D2R-1 A，使用者定） | 讀程式確認成立：後面的相機的畫面從透明黑開始畫、內容是 premultiplied，straight alpha 疊回去邊緣變暗；D2 之前只有半透明會碰到，D2 起每條邊都會。使用者 2026-12-05「Q-D2R-1 選 A」（HANDOFF `v8-arch-gyo2-render-d2-review-q`；B＝共用主圖、推翻「每台相機一張」）。做法：`BlendMode` 加 `Premultiplied`（render 的公開 enum 多一個值；原本排在 D1 給 bloom 用，提前）；之後的相機的輸出 pass 用它；tonemapping 先除 alpha、過曲線、再乘回；FXAA 連 alpha 一起濾（`FxaaReference` 跟著改）。新 `sdl_gpu.msaa` 一案 `[ga-over-*]`：藍的前一台上疊 MSAA、Hdr＋MSAA（`None`）、FXAA 的紅，逐像素紅＋藍＝255±3。沒改：畫面的清除色不乘 alpha（半透明的清除色在有畫面的相機上照 premultiplied 解讀；沒有畫面的之後相機以 `Opaque` 的四邊形取代 viewport，兩者本來就不同，是 A4 就有的邊角）。 |
| 設 3 | D3 修訂（Q-D2R-2 B，使用者定） | tonemapping 之後能不能插 pass（Bevy 的 tonemapping 與 FXAA 是 post_process_write 的一般節點）。使用者「Q-D2R-2 選 B」：D3 的「目前的畫面」延伸到 tonemapping 之後，輸出 pass 收成複製一種；寫成小宣告第 3.10 節「D3 修訂 1」，待使用者核准，D2 不動。 |

修正後的測試：`render.data` 加 `[cp-need-*]`（`PictureNeedOf`）、`[cp-encoded]` 改名 `[cp-tonemapped]`、`[aa-output-hdr-fxaa-encoded]` 改名 `[aa-output-hdr-fxaa-tonemapped]`；其餘照新形狀改寫存取（意思不變）。突變：find 落在改動行上的 19 個改寫 find（意思不變；`aa-extract-encoded-dropped` 改成 `aa-extract-fxaa-dropped`、`aa-sync-encoded-not-made` 改成 `aa-sync-tonemapped-not-made`），`render_mutations.json` 的 `g3-cull-front-cw` 照舊是 merge base 就壞的那個。

**改判定的檢證（審查後）**：

| 改的判定 | 守的性質 | 放寬面 | 收緊面 | 放寬的性質由誰繼續守 | 證據 |
|---|---|---|---|---|---|
| `[cp-hdr-later-blends]`、`[cp-hdr-each-tonemaps]`、`[aa-output-later-blends]`、`[aa-output-fxaa]`、`[aa-output-copy]`：之後的相機的輸出 pass `Alpha` → `Premultiplied`（Q-D2R-1 A，使用者定） | 之後的相機疊在前面的相機畫的東西上、不蓋掉它沒畫的地方 | 無（不透明處與全透明處兩種混合結果相同） | 部分覆蓋的像素：從「覆蓋率²×顏色」變成「覆蓋率×顏色」 | —（「沒畫的地方留著」由 `sdl_gpu.hdr` 的 `[gh-blend-over]`、`[gh-ui-kept]` 照過；新的 `[ga-over-*]` 守部分覆蓋） | `Pipeline3dTests.cpp`；`hdr_mutations.json` 的 `cp-hdr-always-replaces`、`cp-hdr-always-blends` 改寫 find |
| `[ga-msaa8-skip-counted]` → `[ga-msaa8-drawn]`（降級時 `skippedDraws == 0`） | 8× 在不支援的裝置上降級 | 無 | 降級後也要畫出來（原本「跳過也算合格」） | — | `AntiAliasTests.cpp` |
| FXAA 的 CPU 參考 alpha 從「中心的」改成「濾過的」 | FXAA 的每個像素和 GPU 一致 | 無（這個場景不透明，alpha 都是 255） | 透明的畫面上 alpha 也要一致 | — | `FxaaReference.hpp`；`[ga-fxaa-reference]` |

**沒法用突變守的**：顏色與深度一起降級（Metal、Lavapipe 對三種格式支援一樣，退回逐格式降也一樣畫）。

**驗證（2026-12-05，審查後的修正）**：
- **本機（Apple Silicon、Metal）**：增量建置沒有警告；`ctest -L 'cpu|shader|gpu'` 303/303。
- **Linux（同上的 docker context、映像、named volume）**：
  - gcc-14 建置的紀錄 `warning:` 0。修正途中有一次 26 個 `-Wmissing-field-initializers`：測試寫 `CameraPicture{.colour = …}`，gcc 對 designated initializer 也會警告；改成三個欄位都給之後就沒有了。
  - `ctest --preset ci-linux` 只有 `build.ci` 失敗（容器沒有 `.git`）；`ctest -L gpu` 18/18。
- **突變（D184）**：
  - Linux 上跑：`antialias_mutations.json` 31 個中 30 個 killed、`hdr_mutations.json` 52 個中 51 個 killed、`phase_mutations.json` 3/3、`target_mutations.json` 2/2、`render_mutations.json` 4/4（`g3-key-*` 3 個＋`gp-blend-opaque-too`）、`material_mutations.json` 1/1。
  - 沒殺掉的兩個：
    - `aa-extract-fxaa-dropped` 是 wrong_failure：need 少了 fxaa 時，Hdr＋Fxaa 的相機在合成時先撞上 `AppendOutput` 的斷言、abort，標籤還沒跑到。改成 `aa-fxaa-alone-no-picture`，在 `PictureNeedOf` 這一側守同一個決定。
    - `gh-method-lane` 是 stale：tonemapping.frag 改了之後 find 沒跟著改，改寫 find。
  - 這兩個在本機 Metal 重跑都 killed。合計 93/93（91 個在 Linux、2 個在本機）。
- **停止條件**：`antialias_mutations.json` 31 個，超過宣告第 2.8 節的「超過 30 → 停下報數量與理由」。
  - 理由：Q-D2R-1 A（使用者定）加了 5 個 `ga-over-*`（之後的相機的混合、後端的 premultiplied、tonemapping 除 alpha、tonemapping 乘回 alpha、FXAA 濾 alpha），各自抓別的抓不到的錯；扣掉拿掉的 `aa-extract-fxaa-dropped`，淨加 5 個。
  - 停下回報主會話，門檻交主會話（使用者）定，不自己改。
  - **D2 為 31**（主會話判，原因是 Q-D2R-1 A；HANDOFF `v8-arch-gyo2-render-d2-mutation-31`，2026-12-05）。不算範圍膨脹：多出的 5 個是使用者選 A 的直接結果。D1 照原門檻 30。

## 後續事項（本批之外）

- `docs/architecture/target/v2/scripts/render_mutations.json` 的 `gp-world-no-forget`、`g3-cull-front-cw` 在 merge base（`b5a8e6bdc`）就已找不到 find，不是本批造成的，沒動。
