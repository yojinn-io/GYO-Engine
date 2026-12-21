<!-- batch: 2026_12_16_gyo2_render_g2_motion_blur -->
# 2026-12-16 渲染管線線 G2：動態模糊與相機的歷史（`v8-arch-gyo2-render-g`）

Owner：渲染 G 段的任務卡。分支 `claude/gyo2-render-g-35f83e`，draft PR #525。作者 Opus 5.5／high。宣告：[G 段小宣告](../architecture/target/v2/render-pipeline-g-declaration.zh-Hant.md)第 2 節，實作時的變動在第 2.8 節。

## 前提

- 動工前核准：使用者 2026-12-16「照建議，都核准」（HANDOFF `v8-arch-gyo2-1216-approve-wave1`）；**Q-G-1＝A**：鏡頭切換的旗標放在相機那一層，`TemporalAntiAliasing::reset` 移過去，TAA 與 motion blur 共用（改 D3 已合併的公開介面，列進合併前核准頁）。
- 門檻：突變 24。估時 22～32 h（含 Q-G-1 A 的 3～5 h）。
- 參考：Bevy `6a911653f` 的 `bevy_post_process/src/motion_blur`（`mod.rs`、`motion_blur.wesl`）、`bevy_pbr/src/render/utils.wesl:43`（interleaved gradient noise）、`bevy_pbr/src/prepass/mod.rs`（`MotionVectorPrepass`、`PreviousViewData`）。
- 本機負載同 G1：`ninja -j4`、`ctest -j4`、突變一次一條（`CMAKE_BUILD_PARALLEL_LEVEL=4`）。

## 做了什麼

- **元件**（`Drawables.hpp`，`world_render` 登記）：`MotionBlur{shutterAngle 0.5, samples 1}`（Bevy 的預設）、`MotionVectorPrepass`（公開的標記）、`CameraCut{reset}`（Q-G-1 A）；`TemporalAntiAliasing` 成為空的標記。
- **相機的歷史**（新 `CameraHistory.hpp/.cpp`）：`CameraHistoryNeed`、`CameraHistory{reset, frame, previousClipFromWorld}`、`CameraHistories`、`SyncCameraHistories`，取代 `Taa.hpp` 的 `TaaNeed`、`TaaHistories`、`SyncTaaHistories`：每台 motion 相機一份，TAA 的兩張 target 是條目裡的 optional。`CameraTaa` 拿掉 `previousClipFromWorld`。
- **motion blur**（新 `MotionBlur.hpp/.cpp`）：`CameraMotionBlurPass`（沒有 `MotionBlur`、歷史、motion、深度，`samples` 0、`shutterAngle` ≤ 0、歷史重設時不放）；`ShaderAbi.hpp` 加 `kMotionBlurFragmentSource`、`MotionBlurParameters`（16 bytes）。
- **shader**：`Noise.hlsli`（`InterleavedGradientNoise`）、`motion_blur.frag`（照 `motion_blur.wesl`；正向深度、motion 與深度讀樣本所在那一格、速度 0 時相似度 0）；`sdl_gpu` 嵌進去，`sdl_gpu.linkage` 的全畫面 pixel 清單加一支。
- **camera_render**：`ExtractCameraTaa` → `ExtractCameraMotion`（讀 TAA、`MotionBlur`、`MotionVectorPrepass`、`CameraCut`、`Hdr`、`Msaa`；記 `taaSkipped`、`motionBlurSkipped`，設 `postProcessed`；同步歷史）；`QueueMotionBlurPasses`（TAA 之後、bloom 之前）；`ExtractCameraSettings` 只看 `fxaa || postProcessed`；效果的抽取 System 都 mount 在 `ExtractCameraSettings` 之前。
- **render 的判斷**：`RenderTargets.hpp` 的 `IsMultisampled(samples)`，取代 `TaaSkipped`、`SsaoSkipped`、`DepthOfFieldSkipped`；`PrepassNeedOf` 的 motion 直接是參數、`PrepassOf` 看 `history && motion`；`Pipeline3d.cpp` 的前一幀看 `history`。
- **world_render**：`NoteTaaResets`／`SettleTaaResets` → `NoteCameraCuts`／`SettleCameraCuts`（對象換成 `CameraCut`）；`KeepPreviousMeshes` 在有 TAA、`MotionBlur` 或 `MotionVectorPrepass` 的相機時抄。
- **mesh_render**：`ExtractPreviousMeshes3d` 同條件；`MeshRenderStatus::MotionBlurSkipped()`。

## 卡片判

見宣告第 2.8 節（`CameraCut` 的形、歷史另立一檔、G1 審查留下的兩項、shader 讀格中心與 NaN、GPU 場景、突變的取捨、既有突變的 find）。

## 測試

- `render.data`：新 `MotionBlurTests.cpp` 4 案（`[mb-defaults]`、`[mb-noise*]`、`[mb-pass-io]`、`[mb-pass-shader]`、`[mb-pass-parameters]`、`[mb-pass-no-*]`、`[mb-pass-reset]`、`[mb-ref-*]`）；CPU 參考新 `MotionBlurReference.hpp`（Bevy 的式子逐步；步長、速度、權重用 float，同 GPU；畫面的取樣用 `DepthOfFieldReference` 的 `Image`，倍精度）。
- `render.extract`（`PipelineWorldTests.cpp`）4 案：第一幀（歷史新）沒有 motion blur、之後順序 TAA → motion blur → bloom → DOF → tonemapping → FXAA、讀 TAA 寫的與 motion、深度（`[mb-world-order]`、`[mb-world-reads]`、`[mb-world-rp3]`）；只開 `MotionBlur` 有畫面、prepass 寫 motion、前一幀的 view（`[mb-world-alone]`、`[mb-world-previous-view]`）；只開 `MotionVectorPrepass` 只有 motion（`[mb-world-motion-prepass]`）；`CameraCut` 那一幀沒有、下一幀寫回並恢復（`[mb-world-cut*]`）；MSAA 不跑並計數（`[mb-world-msaa-skipped]`）；只有 `MotionBlur` 或只有 `MotionVectorPrepass` 時 `world_render` 抄前一幀、`mesh_render` 抽它，prepass 有網格移動前的位置（`[mb-world-previous-kept]`、`[mb-world-previous-extracted]`）。
- `sdl_gpu.shaders`：`[sg-motion-blur-embedded/abi/compiled]`。
- 新 ctest `sdl_gpu.motion_blur`（gpu）5 案，32×16、正交：靜止的場景 ±0（`[gm-still]`）；天空上向右移動 4 像素的方塊（上面一條同速的條紋）與半像素的小方塊，samples 1（快門 0.5）與 3（快門 1.5）、bytes 與 Hdr，對參考 ≤2（`[gm-reference]`、`[gm-blurred]`、`[gm-background-still]`）；靜止的前景擋在移動的背景前，前景 ±0、整張對參考（`[gm-foreground-*]`）；前景向下、背景向右（`[gm-unlike-reference]`）；重設的那一幀 ±0（`[gm-reset]`）。
- 實測（Metal，本機）：對參考最遠 1 byte（`sdl-gpu-motion-blur-metal-3.log`）。Lavapipe 待 L1。
- 第一次在 Metal 上跑：1 案失敗——我在前景的案另加的「背景不帶前景的黃」這一條寫錯：Bevy 的速度權重只擋「靜止的前景被移動的背景蓋過」，前景之外的背景像素取到前景的樣本時，樣本在前（深度小）、自己不動，權重為 0；但取到的位置用雙線性取樣，前景邊緣那一格的顏色會混進來，參考也是這樣（對參考 1 byte）。刪掉這一條（它不是 Bevy 的性質，宣告 G2-5 也沒有），前景的 ±0 與對參考的判定照原樣。
- 既有：`render.*` 10/10（含 `render.data`、`render.extract`、`render.pipeline3d`）；`sdl_gpu` 的 `shaders`、`linkage`、`ssao`、`bloom`、`dof`、`msaa`、`taa`、`fxaa`、`hdr` 在 Metal 全過，D3 的期待值沒動。

## 改判定的檢證

既有測試裡判定的對象或寫法改了的，逐項五點（守的性質／放寬的面／收緊的面／放寬的性質是否由別的判定守住／根據與證據）：

1. **`TaaTests.cpp`（`render.data`）`[taa-history-*]`**：`SyncTaaHistories` → `SyncCameraHistories`（`CameraHistoryNeed{taa = true, cut}`），歷史的 target 從 `entry.histories[i]` 改讀 `(*entry.taa)[i]`。守的性質：TAA 相機每台兩張、奇偶互換、換表整份丟、三個重設條件——不變。放寬：無。收緊：無。證據：同一組判定照過；`taa-swap-same`、`taa-table-kept`、`taa-no-picture-no-reset` 改 find 後 killed。
2. **`PipelineWorldTests.cpp`（`render.extract`）`[taa-world-reset*]`、`[taa-world-back]`**：寫 `TemporalAntiAliasing{reset}` 改寫 `CameraCut{reset}`（Q-G-1 A）。守的性質：作者設、那一幀重設、下一個 First 寫回 false、渲染側不寫回——不變，對象換了。放寬的面：D3 的 `TemporalAntiAliasing` 預設 `reset = true`，第一幀的重設來自欄位；`CameraCut` 預設 false，第一幀的重設改來自「歷史是新的」。這一面由 `[taa-history-first]`（`render.data`）與 `[mb-world-first-none]` 守住。收緊：無。證據：`taa-reset-never-settled`、`taa-reset-settled-same-frame` 改 find 後 killed；`mb-history-cut-ignored` killed。
3. **`Pipeline3dTests.cpp`（`render.pipeline3d`）`[taa-prepass-*]`、`[taa-queue-*]`**：前一幀的 view 從 `CameraTaa` 移到 `ExtractedCamera::history`；`Queue3d` 給前一幀的條件是 `history`，TAA 的案多放一個歷史。守的性質（motion 用前一幀沒有 jitter 的 view、深度用 jitter 過的、前一幀的 instance 並列）不變。放寬：無（條件從「TAA」變成「有歷史」是 G2 的設計，由 `[mb-world-alone]`、`[mb-world-motion-prepass]` 判）。證據：`taa-motion-jittered`、`taa-queue-previous-world-lost` killed。
4. **`DepthOfFieldTests.cpp` `[dof-skipped]`、`PrepassTests.cpp` `[pp-need-msaa]`**：`DepthOfFieldSkipped`、`SsaoSkipped`（各帶「有沒有這個效果」）→ `IsMultisampled`（只看 sample 數）。守的性質：多重取樣的相機不跑——不變。放寬的面：「沒有這個效果就不算跳過」這一半移到抽取 System，由 `[dof-world-msaa-skipped]`、`[pp-world-msaa-skipped]`、`[taa-world-msaa-skipped]`、`[mb-world-msaa-skipped]`（計數 0／1）守住。證據：`dof-msaa-drawn`、`ssao-msaa`、`taa-msaa-drawn`、`mb-world-msaa-drawn` killed。
5. **`plugins/sdl_gpu/tests/TaaTests.cpp`（`sdl_gpu.taa`）**：測試的骨架跟著改（`CameraHistories`、相機的 `history` 與 `taa`）；期待值與容差沒動。

收緊的：`sdl_gpu.linkage` 的清單多一支 shader。

## G1 的 L1（run 49791495716，commit `443ed9f79`）

linux-x64、macos-arm64 綠；**windows-x64 紅**：`sdl_gpu.linkage` 的 Direct3D 12 案（只在有 DXIL 的建置跑，`GYO_SDL_GPU_TEST_DXIL`）寫死全畫面 pixel 的數量 13 與配對數 418，G1 加了三支 DOF 的 shader，實際是 16、421（`l1-g1-windows-failed.log`）。G1 只在 Mac 跑 linkage（沒有 DXIL，走 `#else`），沒看到。本批一起改成 17、422（G1 的三支＋G2 的一支；式子 `1 x 17 + … = 422` 照註解重算）。這是清單的數量跟著清單走，判定（每對都連得上、沒有漏掉的 shader）不變。

## 突變

照 D184 選，Mac 本機（Metal），一次一條（`CMAKE_BUILD_PARALLEL_LEVEL=4`）：

| 目錄 | 結果 |
|---|---|
| `motion_blur_mutations.json`（新，24） | 第一輪 22/24；存活 2 條處理後 24/24 killed |
| `taa_mutations.json` | 31/31（find 在改動的 hunk 上，或殺它的測試改了：TAA 的整個目錄） |
| `dof_mutations.json` | 3/3（`dof-msaa-drawn`、`dof-2d-looked-at`、`dof-no-picture`） |
| `ssao_mutations.json` | 1/1（`ssao-msaa`） |
| `antialias_mutations.json` | 1/1（`aa-msaa-default-sample4`） |

- 既有突變 12 個的 find 不再剛好出現一次，照新程式改 find、意思不變，無退役（宣告第 2.8 節列名）。
- 存活 1：`mb-extract-previous-only-taa`（`ExtractPreviousMeshes3d` 只在有 TAA 時抽前一幀）。`[mb-world-previous-extracted]` 原本只比 instance 的數量，`Queue3d` 沒有前一幀時用現在的頂上，數量照樣相等——測試沒抓到性質。改成網格在兩幀之間移動（只改 `Transform`，讓 First 抄到舊的），比前一幀與這一幀的 world。之後 killed。
- 存活 2：`mb-shader-sample-speed-whole`（樣本速度不除 2）。先加了一條隨方塊移動的條紋（讓方塊自己的遠樣本落在別的顏色上），仍存活；在 CPU 參考上把 2 換成 1 比全張，差 0。原因：Bevy 的 `similarity` 的分母是 `fragSpeed · sampleSpeed · 2`，`sampleSpeed` 的 `/2` 在 `sampleSpeed × similarity` 裡消掉，**等價突變**。退役（目錄的說明寫理由），名額換成 `mb-shader-similarity-signed`（拿掉 `abs`：落在像素後方、逆著它的動向的步不取），killed。條紋留著（方塊上有變化，其他 shader 突變的對照更敏感）。
- 殺它們的測試改了（GPU 場景加條紋、W4 案加移動），照 D184 重跑 SQ 案的 6 條 shader 突變與 `mb-world-previous-only-taa`：7/7 killed。
- 紀錄：`mutations-g2-motion-blur.log`、`mutations-g2-range-a.log`、`mutations-g2-rerun.log`。完整重跑（Linux docker）在 PR 合併前做。

## G2＋G3 審查後（同日）

設計審查（Opus／high）blocker 0、should 5、nit 8；純淨 Code Review（Fable／high）沒有阻擋合併的邏輯錯誤，中 3、中低 4、低 3。報告：`design-review-g2g3.md`、`pure-review-g2g3.md`（主 checkout 的 `build/evidence/v8-arch-gyo2-render-g/`）。改了什麼、不改的理由、交主會話的結構項，記在子宣告第 2.9 節。

- **行為的修正**：歷史的重設與 TAA 的重設分開（`CameraHistory.cpp`）。改前：TAA＋motion blur 的相機改了大小（TAA 讀的那張沒有畫面），整個歷史重設，motion blur 少一幀、motion 歸零；沒有 TAA 的相機換了目標或 Hdr 也重設。改後只重設 TAA，view 照接。
- **新測試**：`TaaTests.cpp` 一案四個判定（`[taa-history-taa-only-reset]`、`[taa-history-taa-off]`、`[taa-history-taa-on]`、`[taa-history-motion-only]`）。既有的 `[taa-history-no-picture]`、`[taa-history-format]`、`[taa-history-output]` 判的是 `CameraTaa::reset`，不變、照過。
- **改判定的檢證**：`[mb-pass-parameters]`（參數改成 float4 lanes）。
  1. 守的性質：參數照 MotionBlur 與相機的幀數傳。
  2. 緩的面：沒有。
  3. 緊的面：幀數取 64 的餘數（70 → 6）、第四格是 0。
  4. 其他判定：GPU 的 `[gm-reference]` 用同一組參數照 CPU 參考比。
  5. 證據：`ctest-review2.log`。
- **突變**：
  - `mb-pass-no-samples-drawn`、`mb-pass-shutter-zero-drawn` 退役。畫了也只是原圖，多一個 pass；條件由 `[mb-pass-no-samples]`、`[mb-pass-no-shutter]` 判。
  - 換成 `mb-prepass-motion-taa-only`、`mb-history-reset-view-kept`（設計 S3）。
  - `taa_mutations.json` 加 `taa-history-reset-by-taa`。
  - find 跟著改的：`mb-history-cut-ignored`、`mb-shader-no-noise`。
  - 與這次改動相關的重跑：11/11 killed（`mutations-review2.log`）。taa 4/4（swap-same、table-kept、no-picture-no-reset、新的 reset-by-taa），motion blur 7/7。
  - `mb-history-reset-view-kept` 第一次 survived：catalog 指的案是 `[mb-world-cut]`，它不判前一幀的 view。改指判它的 `[taa-history-reset]` 之後 killed；測試沒改。
- **驗證**：`gyo_render_tests`、`gyo_sdl_gpu_tests` 建置 OK；`render.*` 與 sdl_gpu 的 shaders／linkage／taa／motion_blur／dof／bloom／ssao／msaa／fxaa／hdr 共 18/18（Metal，`ctest-review2.log`）。

## 合併 gyo2 後的 L1（run 49820037039，`6fcfa1d07`）

windows-x64 綠；linux-x64 與 macos-arm64 的所有 ctest 都過，但警告閘門紅：`tests/common/render/MotionBlurTests.cpp` 的 `Uniform` 沒被用到（`-Wunused-function`；MSVC 不報）。本機的建置 log 裡也有這條警告，當時只查了錯誤、沒查警告。刪掉這個函式；測試不變。

## 合併前：L1 與 Linux 完整重跑（2026-12-17）

- **L1**：`f44b1da52`（gyo2 已 merge 進來）的 run 49833174381，三平台都成功。
- **Linux 完整重跑**
  - 對象：範圍 A，`411956c58..f44b1da52`，221 條，31 個目錄。
  - 環境：docker context `gyo-linux`；seed 4 CPU／8 GiB，2 段各 2 CPU／4 GiB；開跑的時機由主會話排。
  - 時間：seed 05:02～05:39，兩段跑到 07:09。
  - 結果：**VALID**，220 條裡 killed 217。
  - 另外 1 條 `d3d12-pairs-no-particle-velocity` 只在 Windows 上跑，Linux 上 skipped。
  - 證據：主 checkout 的 `build/evidence/render-g-f44b1da52/`（`summary.txt`）。容器與 volume 已清掉。
- **沒被 kill 的 3 條，都是 gyo2 原本就有的**：
  - `cp-phase-order-reversed`（survived）：等價突變。`CameraPhases::operator[]` 的寫和讀走同一個，從 D2 `28be8c844` 起就是這樣；D3 的 dev_log 已記。Mac 上單獨跑也是 survived。
  - `p3-mesh-old-life-kept`（stale）：`render_mutations.json` 的 find 過時，在 `46168d84b` 就已經這樣了。
  - `ei-not-default`（build_failed）：configure 時的登記檢查先擋下來，從 `ec7d89600` 起就是這樣（#462 的紀錄）。
  - 三條都和本線的改動無關，所以沒有再跑 classify。

## 合併前：第二次跟上 gyo2（2026-12-17）

- 主會話通知 #525 和 gyo2 有衝突（期間合了 #524、#520、#512 等）。用 fetch＋merge 合進來（`d5e36d12b`，gyo2 多 106 個 commit），沒有 rebase。
- 衝突只有一處：`render.zh-Hant.md` 開頭的「更新」行，兩邊各加了一筆 2026-12-16 的紀錄。解法是保留本線那行，把 gyo2 的 `SpriteBounds`（`v8-arch-gyo2-picking-p5-p6`）那筆放在最前面。程式碼都是自動合併，沒有手改。
- 核對：gyo2 這段沒有改 shader，所以 `sdl_gpu.linkage` 寫死的數量不受影響。`config/modules.csv` 的 `timeline_render` 和 gyo2 新加的 `sprite_picking`、`physics_picking` 都在。
- 突變：照新原則（HANDOFF `v8-arch-gyo2-1217-mutation-principle`），只看這次解衝突改了什麼。三類都是 0 條：
  - 改動行上的：只改了文件。
  - 新加或改過的：沒有。
  - 殺它的測試被改過的：沒有。
  - 所以不跑。
- 順手修了子宣告第 2.3 節第 1 點多出的逗號。
- L1 在 `9beba4894` 上跑（run 49948072633），三平台都成功。
- 跑 L1 的這段時間 gyo2 又多了 41 個 commit，`timeline.zh-Hant.md` 開頭的「更新」行又衝突了一次。這次再合一次（`cf1adf618`），兩邊的 12-16 紀錄都留下。
  - gyo2 這段和本線有關的程式碼只有 `TimelineLoader`（`v8-arch-gyo2-asset-loader-deps`），由 `timeline_render` 的測試間接用到。
  - 重新建置，並在本機跑相關的測試。
  - 突變三類仍是 0 條：解衝突只動到文件。

## 沒做／之後

- G3（`timeline_render`）。第二次的設計審查與純淨 Code Review 在 G2＋G3 之後。
- L1（三平台）在 G2 的 commit 後 dispatch。
