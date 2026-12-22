<!-- batch: 2026_12_09_gyo2_render_f2_lod_fade -->
# 2026-12-09 渲染管線線 F2：LOD 漸變（`v8-arch-gyo2-render-f2`）

Owner：渲染 F 段的任務卡。分支 `claude/gyo2-render-f-a2b51d`（從 `gyo2`；F1 的 PR #419 已合併），PR #467（base `gyo2`，draft）。作者 Opus 5.5／high。宣告：[F 段小宣告](../architecture/target/v2/render-pipeline-f-declaration.zh-Hant.md)第 2 節（實作時的調整在第 2.11 節）。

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

## 合併前審查（2026-12-09，commit `c03aeb4af`）

設計審查（Opus／high，讀宣告與 Bevy）與純淨 Code Review（Fable／high，`pure-code-reviewer`，只給範圍）。兩邊都沒有 blocker。

### 改了的

- **材質檔的 `builtin` 不漸變**（兩邊都提；設計 8、純淨 1 的一部分）：`MaterialShaderOf(encoded, linear)` 照 `ShaderAbi::DitheredFragmentOf`（內建六個 fragment shader → dither 版）自己補 dither variant，四個參數的版本拿掉（純淨 4 指出的「同型別的位置參數、有預設值，漏傳不報錯」就是這條漏掉的原因）。`[mf-file-builtin]` 的期待值多兩個名字（宣告第 2.11 節第 12 點的表加一列）；新 `[lf-builtin-dithered*]`。
- **`near`／`far` 當變數名**（純淨 13）：`LodFadeTests.cpp`、`PipelineWorldTests.cpp` 改名。windef.h 把它們定義成空巨集，MSVC 會編不過（L1 run 48243285367 的 windows-x64 用的是改名前的 commit）。
- **測試缺口**（設計 2、3、4）：`[lf-origin]`（實例平移到 (3, 4, 12)，距離量到它）、`[lf-normals-*]`（法線 prepass 照等級寫法線）、`[lf-game-dithered]`（處理器編的 `test_material_tint` dither variant 真的 discard；那個 shader 加了 `GYO_VISIBILITY_RANGE_DITHER(input);`）。
- **`Mesh3DVarying::fade` → `visibilityRangeDither`**（純淨 10；Bevy 的 `visibility_range_dither`）。`crossfade`（原因，item／draw）與 `dither`（手段，variant 鍵／pipeline）照純淨審查建議各留一個。
- **`ShadowPassFor` 加和 `Queue3d` 相同的斷言**（純淨 8）。
- **說明**：`Mesh3D.hlsli` 巨集段與宣告第 2.11 節第 7 點，「不呼叫巨集＝兩級都畫」只對顏色 pass 成立（設計 6、純淨 1）；第 3 點寫明抽取的先後和 Bevy 相反與它的前提（設計 5）；RC-F2-4 加上網格節點的位移（設計 1、純淨 2）。

### 審查後的驗證

- 新判定的四個突變（`lf-distance-world-origin`、`lf-backend-normals-plain`、`lf-tool-dither-undefined`、`lf-builtin-no-dither`）本機一次性跑過，4/4 killed；catalog 已在門檻 25，沒有加進去（要不要加、超過門檻，交合併前核准）。
- 重跑：`lod_fade_mutations.json` 25/25（varying 改名、殺手測試加案）；find 在 `Material.cpp`、`StandardMaterial.cpp`、`MaterialLoader.cpp`、`Shadows.cpp` 的既有突變 12/12（`mt-unlit-shaders-swapped` 的 find 回到 F2 之前的原文）。
- 本機 `ctest -L "cpu|gpu|shader"` 330/330、host-tools 12/12。log 在 `build/evidence/render-f2-mutants/`（`review-*`）。

### 沒改、交合併前核准的

- **剔除與等級的距離基準不同**（設計 1、純淨 2）：`useAabb` 的盒心（宣告已收為 RC-F2-4，使用者選「照 Bevy」時撤回「同一個距離」）之外，審查找到第二個來源：模型的網格節點位移（`PlaceMesh`）。Bevy 沒有這個（一個網格一個實體）。要一致得讓實例帶剔除用的位置（`Instance3D` 多 12 bytes），會改 ABI 和撤回的那個決定，所以先記進 RC-F2-4，不在本批改。
- **各 pass 各自決定 dither**（純淨 1）：作者的材質 shader 不呼叫巨集時，顏色 pass 整個畫、深度／法線 prepass／陰影照等級 discard。和 Bevy 相同（材質 shader 自己呼叫 `visibility_range_dither`），照 Bevy 留著；Engine 自己的路徑（內建材質，含材質檔）已一致。

### 後續（沒有排）

- 純淨 3：`GPUDevice.cpp` 的「實際用哪個 stage」散在 `ReadsVisibilityRanges`、`vertexStageOf`、`Pipeline3DFor`、綁定四處，pipeline 鍵用意圖（`dither`）而不是解析後的 shader；收成一個 `ResolveMeshStages`。
- 純淨 5：處理器對每個材質都多編 dither variant；改成 settings 的開關（作者宣告）。
- 純淨 6：range 表是一幀一份，卻複製進每個 pass、每個 pass 各傳一次（和 RC-F2-2 一起看）。
- 純淨 7、8、9、12：`crossfade`＋索引改 `std::optional`；`Queue3d`／`ShadowPassFor` 收 `const Extracted3dItems&`；去重改 hash、range 用具名型別；`Queued3dDraw` 的實例帶了用不到的 `visibilityRange`。
- 設計 7：`ShaderLoader` 對 Fullscreen 用途也收 dither 1。
- 純淨 13：測試的 `Device()`／`Picture` 是同目錄第 10 份拷貝（既有寫法）。

### 不改

- 純淨 11 的「多餘的 `discard`」與數字字面值：和 Bevy 的 `visibility_range_dither`（`pbr_functions.wesl:78-95`）逐行相同，留著方便對照。
- 純淨 7 的「併進 `ExtractMeshes3d`」：Kernel 的 System 參數上限 16，`ExtractMeshes3d` 已滿（第 2.11 節第 3 點）。
- 純淨 14：`ResolveVariantBy` 的順序兩軸時讀得懂，照審查意見不動。

## L1

- `c03aeb4af` 之上 merge gyo2（`f121c58e7`，帶進 #463，和本批的檔不重疊）。手動 dispatch 的 run 48243285367：linux-x64、macos-arm64 success；windows-x64 在審查修正推上時還在跑，沒等它結束（被 `0aa480b6c` 取代）。
- `0aa480b6c`（審查後的修正）：run 48249538439，linux-x64、windows-x64、macos-arm64 都是 success（Linux 的 gpu 測試在 Lavapipe 上，`sdl_gpu.lod_fade` 在內）。第 2.8 節的「Lavapipe 上綁不起來或像素數不同 → 停下」沒有碰到。
- 之後 gyo2 又前進（#450 等，和本批的檔不重疊），合併前再 merge 一次。
- 主會話補拉了 run 48249538439 的 artifact（2026-12-09）：`gpu-tests.xml` 裡 `sdl_gpu.lod_fade` 在 linux-x64（Lavapipe）與 windows-x64（WARP）都有跑、都通過。這張卡自己沒有拉 artifact，依據是主會話的確認。

## 主會話的判斷（2026-12-09，〈沒改、交合併前核准的〉四題）

1. 剔除和漸變的距離基準點不同：只記 RC-F2-4，不改。照 Bevy 的決定不撤回，實例多帶 12 bytes 的代價等真的出現視覺問題再談。
2. 既有判定的改動 5 個（宣告第 2.11 節第 12 點，其中 `[e0-key-bad-dither]` 是放寬）：交使用者在合併前核准，主會話轉。
3. 審查後新判定的 4 個突變不加進 catalog（已在本機跑過一次、全部 killed，catalog 已到門檻 25；和 C4 同樣處理）：`lf-distance-world-origin`（`[lf-origin]`）、`lf-backend-normals-plain`（`[lf-normals-*]`）、`lf-tool-dither-undefined`（`[lf-game-dithered]`）、`lf-builtin-no-dither`（`[mf-file-builtin]`），4/4 killed（本機 Metal；定義在 `build/evidence/render-f2-mutants/review_mutants.json`，結果 `review-mutants.log`）。
4. 作者的 shader 不呼叫 dither 巨集時顏色 pass 整個畫：照 Bevy 留著，不改。
