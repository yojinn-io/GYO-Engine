# 2026-12-09 渲染管線線 F2：LOD 漸變（`v8-arch-gyo2-render-f2`）

Owner：渲染 F 段的任務卡。分支 `claude/gyo2-render-f-a2b51d`（從 `gyo2`；F1 的 PR #419 已合併），新 PR（base `gyo2`）。作者 Opus 5.5／high。宣告：[F 段小宣告](../architecture/target/v2/render-pipeline-f-declaration.zh-Hant.md)第 2 節（實作時的調整在第 2.11 節）。

## 前提

- 第 4 節的答案：Q-F2-1 B（等級在 vertex 階段算，照 Bevy）、Q-F2-2 A（dither 的 variant 軸）（HANDOFF `v8-arch-gyo2-render-f-q`）。使用者先前說「開始 F2」，當時被 C4 擋住；#465（C4）合併進 gyo2（`f1019e0ff`）後，主會話 2026-12-09 轉達照那句開工。
- 開工前 fetch＋一般 merge 最新的 gyo2（不 rebase、不強推）。E0（variant 表、`Mesh3DView` 的 `lodPosition`、vertex storage buffer slot 0）與 C4（prepass 軸、`Mesh3DClipPosition`）都已在 gyo2：第 2.8 節的停止條件沒有碰到。
- 算力：建置、cpu 測試、突變在這台 Mac（Apple Silicon）；gpu 測試在本機的 Metal 跑。Lavapipe（Linux）的 gpu 測試看 L1。

## 做了什麼

- **render**：`ShaderVariantKey` 的 dither 軸（`FragmentKey`、`VertexKey` 的第二個參數；`ResolveVariantBy` 沒有 dither variant 時退回一般的）；`ShaderLoader` 收 dither 0／1；`Instance3D::visibilityRange`（76 bytes）；`MeshDraw::crossfade`；`IsAbrupt`；`VisibilityRangeVec4`、`AddVisibilityRange`；`Extracted3dItem` 的 `crossfade`、`visibilityRange` 與 `Extracted3dItems::visibilityRanges`；`Queue3d`、`ShadowPassFor` 收 range 表（最後一個參數，預設空）、鍵加 `crossfade`、實例填索引；`ShaderAbi.hpp` 的 location 10 與 dither shader 的名字；`MaterialShaderOf` 的 dither 參數，內建 unlit 與 `StandardMaterial` 列出 dither variant。
- **shader**：`Mesh3D.hlsli` 的 `VisibilityRangeDitherLevel`、`VisibilityRangeDither`、兩個巨集、`Mesh3DVertex::visibilityRange`（location 10）、`Mesh3DVarying::fade`；各 fragment shader 開頭呼叫 `GYO_VISIBILITY_RANGE_DITHER`；`depth.frag` 的 dither 版接 `Mesh3DVarying`；九個 dither 包裝檔；`ShaderVariantDefines.h` 的 dither 列。
- **mesh_render**：新 System `ExtractVisibilityRanges3d`（extract，排在 `ExtractMeshes3d` 之後，照 Bevy 的 `extract_visibility_ranges`）；`Queue3dPasses`、`QueueShadowPasses` 把表交給 pass。
- **sdl_gpu**：pipeline 的鍵加 dither；dither 的 draw 用 Engine 的 `mesh3d_dither.vert`（只寫深度的 pass 配 `depth_dither.frag`、法線 prepass 配 `prepass_normal_dither.frag`）、材質的 dither variant；Engine 的 dither vertex 也綁 range 表；instance 的 location 10；shader 處理器對 `use: material` 每個 variant 多編一份 dither 的（處理器版本 3 → 4）。
- **文件**：render 頁第 8.6 節（VS-1 改寫、新 VS-4、LOD 漸變一點）、RD-4／RD-16／IN-1 的 F2 補；F 段宣告第 2.11 節。

## 和宣告不同的地方（卡片判；宣告第 2.11 節，合併前核准時一起看）

1. 名字照 E0 的（`lodPosition`、`std::vector<Math::Vec4>`）。
2. `Instance3D` 76 bytes、`visibilityRange` 在 72、location 10（C1 的 flags 在前）。
3. range 的抽取是自己的 System：`ExtractMeshes3d` 已有 16 個參數（Kernel 的上限），照 Bevy 分開。
4. 零寬的 margin：起點前 −16、終點起 16（宣告寫「回 0」）：和剔除的半開區間在同一點切換、和 Bevy 飽和後的值相同。
5. 只寫深度的 pass 的 dither draw 用 `mesh3d_dither.vert`＋`depth_dither.frag`（`depth.vert` 只給位置，D3D12 配不上）。
6. `Queue3d`、`ShadowPassFor` 的表是最後一個參數、預設空。
7. `ResolveVariantBy` 的 dither 退回。
8. 內建 dither shader 是包裝檔；材質檔的 `builtin` JSON 還沒列 dither variant（後續小事）。
9. `Mesh3DVaryingOf` 寫 `fade = 0`。
10. 處理器版本 3 → 4。
11. 突變 25 個（門檻 25）。
12. 既有判定的改動四個（`[e0-key-bad-dither]`、`[e0-gs-variants]`／`[e0-gs-order]`、內建材質的 shader 名字、`[rd-abi-instance]`），五點寫在宣告第 2.11 節第 12 點。

## 測試

- `sdl_gpu.lod_fade`（新 ctest，gpu）：F2-T1（14 個距離，每個 4×4 區塊畫的像素數＝16 − |等級|，含 round 與 floor 不同的距離；零寬的兩側）、F2-T2（紅漸出、藍漸入逐區塊互補、沒有背景色；不漸變的 draw 整個畫；只寫深度的 pass 留下 8 個深度、8 個清除值）、F2-T5（`Visibility::Sees` 與像素數在同一組距離上一致）。期待等級是測試自己照 Bevy 的式子算的。
- `render.extract`（F2-T3）：兩個實體共用一格、abrupt 與沒有 range 的不進表、分成兩個 draw；相機移到 margin 裡，表、實例、`crossfade` 都不變。
- `render.pipeline3d`（F2-T3）：`AddVisibilityRange` 去重；`Queue3d` 與陰影 pass 的表、實例索引、`crossfade` 的分法。
- `render.shader_data`：dither 的 variant 與退回。
- `sdl_gpu.shaders`（F2-T4）：九個內建 dither shader 的資源數＝一般版（vertex 多一個 storage buffer）；處理過的材質 shader 有 dither variant、排法相同。
- `sdl_gpu.linkage`：dither 的 vertex 與 fragment、3D vertex × `depth_dither.frag` 的組合（只在有 DXIL 的建置判數目）。
- 本機（macOS、Metal）：`ctest -L "cpu|gpu|shader"` 330 案，329 過；`object_fps_pvp.world` 在並行時逾時（120 s），單獨重跑 27 s 通過（同時有別的工作樹在建置）。
- 宿主工具（`build/.../host-tools` 的 `sdl_gpu.shader_tool.*`，12 案）：第一次沒跑，突變的基線才發現兩案失敗——工具的錯誤訊息被我改了字，那兩案比對原本的開頭。訊息改回原本的開頭（後面補「或 dither 的和一般的不同」），12/12 通過。

## 突變

- **新的 `lod_fade_mutations.json` 25 個**（門檻 25）：第一次 23/25 killed。
  - `lf-backend-ranges-unbound` 是 wrong_failure：SDL 開了驗證時，自己的檢查（`Missing vertex storage buffer binding!`）先 abort，到不了測試的判定。守的性質不變（表沒綁就失敗），expect 加上 SDL 的訊息。
  - `lf-backend-pipeline-key` 存活：顏色 pass 的 pipeline 鍵本來就含 fragment shader，dither 的鍵只在 fragment 相同時分得出來，也就是只寫深度的 pass。F2-T2 的深度案加一個不漸變的 draw（`[lf-depth-whole]`）後被殺。
  - 重跑這兩個，以及殺手測試改過的 `lf-depth-no-discard`、`lf-backend-depth-plain`：4/4 killed。gpu 的都在本機 Metal。
- **既有的（D184）**：選法是 find 的行落在本批改動行（`git diff -U0 HEAD`）上的，或 `cases` 是 linkage 的，共 26 個（不含 HEAD 時就對不上的 `p3-mesh-old-life-kept`，不是本批造成的，沒改）。
  - 本批的改動讓 10 個的 find 對不上，照新程式改字，守的性質不變：`g3-key-depth-test`、`g3-key-depth-write`、`g3-key-cull`、`gh-unlit-bytes`、`mt-unlit-shaders-swapped`、`mt-pipeline-key-without-fragment`、`ms-pipeline-key-without-vertex`、`ms-resolve-across-stages`、`ms-resolve-other-colour-space`、`prepass-engine-vertex`。
  - 結果：24 個 killed；`d3d12-pairs-no-particle-velocity` 只在 win32 跑，本機跳過；`ga-pipeline-key-no-samples`（D2）是 wrong_failure：本機 Metal 的 API 驗證層在測試自己的斷言之前 abort（F1 的 dev_log 已記過同一件事，殺法在 Lavapipe）。F2 只把那一行折成兩行，沒改它的條件。
  - 第一次執行時，shader 工具那兩個 catalog（7 個）因宿主工具基線失敗沒跑；修好後重跑 7/7 killed。
- log、選法與執行腳本在主 checkout 的 `build/evidence/render-f2-mutants/`。
