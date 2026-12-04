# 2026-12-04 渲染管線線 E0：材質的 shader variant 與 vertex 階段（`v8-arch-gyo2-render-e0`）

Owner：渲染 E 段的任務卡。分支 `claude/gyo2-render-e-f678de`（從 `gyo2`），PR #418（base `gyo2`）。作者 Opus 5.5／high。宣告：[E 段小宣告](../architecture/target/v2/render-effects-declaration.zh-Hant.md)第 E.3 節。

## 前提

- 使用者 2026-12-04 動工前核准（「#415 #416 #417 #418 #419 #420 核准」，head `9598480f`，HANDOFF `v8-arch-gyo2-approve-415-420`）。E0 排在第 2 波開頭、等 C1。
- C1（#417）合併進 gyo2（`a52aa0e90`）後，主會話通知開工；fetch＋一般 merge gyo2（`8cb5c29a0`），不 rebase。
- 跟上後照第 E.3.8 節第 1 點查 C1 的形狀：`Instance3D`（72 bytes、location 9）、`Mesh3DVarying`（末尾 `instanceFlags`）、`MaterialMisfit`（view 貼圖的位元）都接得上第 5 點，不停。
- 不碰：Kernel、camera、net、object_fps_pvp；C4、F2 的值（第 E.3.9 節）。

## 事前宣告（D184）

- **判定**：宣告第 E.3.4 節的 M1～M6，標籤 `[e0-*]`（render）、`[e0-gs-*]`（`sdl_gpu.shader_data`）、`[e0-gm-*]`（`sdl_gpu.material`）。
- **突變**：新 `tests/common/render/material_shader_mutations.json`，14 個（門檻 20），就是第 E.3.6 節預定的 14 個，一個不多。
- **既有判定的改動（五點）**：只有第 E.3.5 節表裡的三列，逐案在下面「測試的輸入改動」列出；期待值一個都沒改。

## 卡片判（偏離宣告的地方）

1. **檔案 version 4，不是 3**：宣告寫的時候 gyo2 是 version 2；C1 合併前的 Q3 C（`1835a51c7`）已升成 3（view 貼圖的旗標）。E0 接著用 4，「只升這一次」的意思不變。宣告第 E.3 節的版本號、RC-E0-2 的「version 5」同一變更改了。
2. **M3 放在 `sdl_gpu.shader_data`（cpu）**：宣告寫 `sdl_gpu.shader_tool.process_*`。`process_*` 是處理器拒絕的案（看工具的錯誤文字）；「處理器寫、loader 讀」的對照本來就在 `sdl_gpu.shader_data`（建置時用同一個處理器處理測試的 shader，`plugins/sdl_gpu/tests/CMakeLists.txt`）。新 fixture `test_material_vertex.hlsl`（`stages: ["vertex", "fragment"]`、encoded 與 linear）在那裡檢查 vertex variant、入口、排序、資源數與 `MaterialVertexMisfit`。沒寫 `stages` 的既有 fixture 照舊只輸出 fragment（既有 `[gs-*]` 全部照過）。
3. **fragment 的 `MaterialMisfit` 不動**：vertex 階段有參數時，fragment 階段也要宣告同一個 cbuffer（`MaterialUniformBuffersAccepted` 要求有參數就有 uniform）。放寬它是改表外的既有判定（第 E.3.8 節第 3 點），所以不動；fixture 的 fragment 讀 `offset.w`。Bevy 的材質 bind group 兩個階段共用、沒有這個限制——記成 **RC-E0-4**：作者要「只有 vertex 讀的參數」→ `MaterialMisfit` 對參數的 uniform 改成「可以不宣告」。
4. **range 表的空表備用在後端**：`MeshGeometry::visibilityRanges` 在 E0 留空；`PlaceVisibilityRanges` 對空的 pass 上傳一格零（storage buffer 不能空），和點光的做法一樣。
5. **只寫深度的 pass（陰影）照舊用 Engine 的 `depth.vert`**：材質的 vertex 階段只在有顏色的 pass 用；有自己 vertex 的網格，影子是沒位移的形狀。主 pass 與 prepass（陰影）的 vertex 是 C4 的 `Prepass` 值與它的退回（第 E.3.9 節、RC-E0-3），E0 不做。
6. **`SetShader`／`ShaderIdFor` 放在 `RenderCommands.hpp`**（inline）：兩者只碰 `ExtractedMaterial` 這個幀的資料契約，後端也用；放在 `Pipeline3d.hpp` 會讓 `sdl_gpu` 引入 render 的管線標頭。
7. **後端的名字**：`fragments`→`madeShaders`、`FragmentOf(EmbeddedShader)`→`MadeShaderOf`（vertex 也走它）；`VariantOf`→`FragmentOf`（照目標顏色空間的 fragment variant）。

## 做了什麼

- **資料側**（`ShaderData.hpp`）：`ShaderStage`、`ShaderPass`、`ShaderVariantKey`（全序）、`ShaderVariantEntry`；`ShaderData::variants` 照鍵排序；`ResolveVariantBy`／`ResolveVariant`（E0：完全相同，否則沒有）；`ResourcesOf` 對 vertex variant 給 0 個 sampler、0 個 view 貼圖。
- **define 的表**：`ShaderVariantDefines.h`（X-macro，`ShaderAbi.hpp` 與 shader 工具都展開它，同 `ViewTextures.h`）。
- **ABI**（`ShaderAbi.hpp`、`Mesh3D.hlsli`）：`Mesh3DViewUniform` 144 bytes（`clipFromWorld`、`worldFromView`、`lodPosition`）；`kMaterialVertexParametersSlot`、`kMeshVisibilityRangesSlot`；`MaterialVertexMisfit`；`GYO_MATERIAL_PARAMETERS_REGISTER`；`Mesh3DVaryingOf`（`mesh3d.vert` 的本體搬進來）；`visibilityRanges`（t0、space0）。
- **材質**：`NamedShaderVariant`、`MaterialShader::variants`、`MaterialShaderOf`；`Material3d::vertexShader`；`ExtractedShaderVariant`、`ExtractedMaterial::shaders`（相等含它）；`ShaderIdsOf`、`SetShader`、`ShaderIdFor`；`ExtractMaterial` 以 `vertexShader` 的 vertex variant 蓋過。
- **loader**：`kVersion = 4`；鍵的未知值、dither 開、vertex 帶顏色空間、不嚴格遞增 → `BadValue`；全畫面帶 vertex → `AbiMismatch`；vertex variant 照 `MaterialVertexMisfit`。
- **`Queue3d`**：`worldFromView`＝相機 view 的反矩陣、`lodPosition`＝它的位置。
- **sdl_gpu**：pipeline 的鍵加 vertex shader；材質的 vertex variant（名字或遊戲 shader）；view uniform 照 `ToUniform` 推；參數推到 vertex slot 1；range 表每個 pass 綁一次；shader 工具的 `stages`、`VertexMain`、各 stage 的反射與參數排法的比對、檔案 version 4。

## 測試的輸入改動（第 E.3.5 節的五點，逐案）

全部只改輸入與讀法，期待值不動：

- `tests/common/render/ShaderFileBytes.hpp`：組檔的 helper 寫 version 4 的表頭與每個 variant 的鍵（第 1 列）。
- `tests/common/render/ShaderDataTests.cpp`：`ResourcesFor`／`VariantFor` 改用鍵；`[sd-version-2-refused]` 的訊息改成「the previous version (3)」（第 2 列）。
- `tests/common/render/PipelineWorldTests.cpp`、`LightingTests.cpp`、`MaterialFileTests.cpp`、`RenderTests.cpp`：組 `MaterialShaderOf`、比 `std::vector<NamedShaderVariant>` 的表、讀 `ShaderIdFor`（第 3 列）。
- `plugins/sdl_gpu/tests/TestMaterials.hpp`、`MaterialTests.cpp`、`LightingTests.cpp`、`ShadowTests.cpp`、`ShaderDataTests.cpp`：`SetShader`／`ShaderIdsOf` 組材質、以鍵讀 variant（第 3 列）。

## 既有突變的 find（D184）

改寫（只改 find／replace 的字，突變的意思不變）：

- `material_mutations.json`：`mt-shaders-id-reused`、`mt-shaders-from-zero`（`Entry` 的第三欄是 `ShaderVariantKey{}`）、`mt-unlit-shaders-swapped`（`MaterialShaderOf` 的兩個名字對調）、`mt-pipeline-key-without-fragment`（鍵多 `p.vertex == vertex`）、`mt-dedup-without-parameters`（replace 比 `shaders`，不比 `encoded`／`linear`；第一輪建置失敗才發現）。
- `shader_asset_mutations.json`：`sa-tool-linear-no-define`（define 改由表展開：linear 的不給）、`sa-loader-abi`、`sa-shaders-loaded-reused`、`sa-game-shader-not-content`（find 撞到 `vertexShader` 的同一行，加上前一行定位）、`sa-shader-id-of-not-loaded`（`ShaderIdsOf` 回表：replace 回空表＝當成沒有 shader；第一輪建置失敗才發現）。另外兩個在 E0 之前就 stale 的（`sa-tool-variants-not-compared`、`sa-tool-samplers-not-checked`，find 是 B2 時的寫法，gyo2 `8cb5c29a0` 上已經找不到），find 落在本批改的 shader 工具 variant 迴圈，一起改寫。
- `lighting_mutations.json`：`vx-normal-cofactor` 的檔案改成 `Mesh3D.hlsli`。
- `hot_reload_mutations.json`：`hr-shader-key-no-revision`（格子的鍵是 `(key, variant)`）。
- `hdr_mutations.json`：`gh-unlit-bytes`（`FragmentOf` 一律給 encoded 的鍵）。
- `docs/architecture/target/v2/scripts/render_mutations.json`（舊的目錄）：`g3-key-depth-test`、`g3-transform-world-ignored`、`g3-transform-order`。這個目錄另有 5 個在 E0 之前就 stale 的（`gp-world-no-forget`、`p2-new-life-kept`、`p3-mesh-old-life-kept`、`g3-cull-front-cw`、`mh-status-not-told`），不在本批的範圍、沒動。

## 驗證

- 本機（macOS arm64、Metal，preset `test`；建置從頭建 shader 工具與 DXC）：`render.*`、`sdl_gpu.*`、`ui.*`、`object_fps_pvp.*` 55/55 過（gpu 的 12 個在 Metal 上跑）；shader 工具的 `host-tools` 10/10 過（含 `process_*`）。新案：render 7 案 58 個斷言、sdl_gpu 6 案 51 個斷言，全過。既有的像素期待值沒改。
- Linux（Lavapipe）與 Windows：未在本機跑，交 L1。
- 突變（D184）：新 `material_shader_mutations.json` 14/14 killed（第一輪 13/14：`ms-ranges-no-fallback` 是我把 `Math::Vec4` 改成 `M::Vec4` 後 find stale，改字後 1/1）。`ms-tool-vertex-main` 以建置失敗殺（`expect_build_failure`：處理器把 fragment 的 `main` 當 vertex 編、測試 shader 處理失敗）；`ms-ranges-no-fallback` 的期待式收 `[e0-gm-ranges-fallback]` 或後端斷言的文字（除錯建置先斷言、發行建置跳過並計數）。
- 既有突變（D184）：`material_mutations.json` 20/20、`shader_asset_mutations.json` 20/20、`hot_reload_mutations.json` 6/6、`lighting_mutations.json` 31/31（整份重跑：殺它們的 `LightingTests`、`MaterialTests` 的輸入改了），`hdr_mutations.json` 中 find 在本批改的檔的 10 個 10/10，舊目錄 `render_mutations.json` 改寫的 `g3-*` 4/4，全 killed。第一輪 material、shader_asset 各有一個 `build_failed`（replace 用了舊欄位），改寫 replace 後各 1/1。
- 時間：從跟上 gyo2（merge `8cb5c29a0`，19:35）到驗證完約 1.5 h（牆鐘，含從頭建 DXC）；宣告前的準備另計。估 11～15 h、停止條件 22 h 都沒碰到；沒有單一問題超過 2 小時。

## L1 的修正（第一次 dispatch：run 47331418178，head `0771a8bc5`）

macos-arm64 綠；windows-x64、linux-x64 紅。三件事（主會話讀 log 後轉來）：

1. **Windows 警告多 1 條**：`GPUDevice.cpp:593` C4458，`Pipeline3DFor` 的參數 `vertex` 和 `GPUDevice::State::vertex`（2D 的 vertex shader）同名。參數改成呼叫端已經用的 `vertexStage`。find 含這一行的突變三個跟著改字：`ms-pipeline-key-without-vertex`、`mt-pipeline-key-without-fragment`、`g3-key-depth-test`。
2. **Linux 警告多 1 條**：`RenderCommands.hpp:272`（`MeshGeometry`）的 `-Wmaybe-uninitialized`，被報的是 E0 加的 `lodPosition`。
   - 重現：在 `gyo-linux` 的 Docker（image `gyo-linux-toolchain:l1-20261112`，named volume `gyo-render-e-repro`）用 GCC 14、照 ci-linux 的旗標（`-O2 -g -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic`）單獨編 `tests/common/render/RenderWorldTests.cpp`，272 報 2 次，和 CI 一樣。CI 的這些警告（含基準裡的）全部出自同一個檔案的同一行：`passes.push_back(R::Pass2D{})`。
   - 原因：把一個裝 `Pass2D` 的臨時 `RenderPass`（`std::variant`）**搬**進 vector 時，GCC 分析了 variant 搬移裡不會走到的 `Pass3D`／`PassDepth` 分支，報出位置超過 `Pass2D` 初始化範圍的欄位（基準的 `Pass3D::target`、`PassDepth::target`、vector 的指標也是這樣來的）。E0 把 `MeshGeometry` 加大 76 bytes（`worldFromView`、`lodPosition`），`lodPosition` 落到那個範圍外，所以多一行。和基準的 `v8-arch-gyo2-ci-warnings-maybe-uninit` 是同一類誤報。
   - 比過的改法（同一個檔案、GCC 14 實測）：
     - A：測試改成就地建構 `emplace_back(std::in_place_type<R::Pass2D>)`，沒有臨時 variant 被搬 → 這個檔案的警告**全部消失**（連基準的 5 條）。
     - C：把 `lodPosition` 移到矩陣前面 → 只消 272，剩下的等於基準；之後再加欄位又會冒出來，而且是為了編譯器改資料形狀。
     - V：`lodPosition` 改成 `Vec4` → 沒效。
   - 選 A：改觸發點、不改資料形狀、不壓警告、不改基準。只改測試把 pass 放進去的寫法，判定一個都沒動（第 E.3.5 節表外的輸入改動，記在這裡）。基準裡的 `stl_vector.h` 2、`RenderCommands.hpp` 2 因此會變成「比基準少」（gate 只出 notice）；基準要不要調低屬於 warning gate 的決定，本批不動。
3. **Linux `os.file_watch` 失敗**：`FileWatchTests.cpp:298` `CHECK( ThreadCount() == before )`，值 `1 == 2`（關掉 watch 後執行緒數比開始時**少**，`before` 量到時還有一條別的執行緒）。E0 的 diff（`8cb5c29a0..0771a8bc5`）沒有碰 `engine/core`、OS、執行緒或檔案監看；看成偶發，照主會話的指示不改測試，修完 1、2 後重跑 L1 再看。
- 驗證：本機（Metal）`render.*`、`sdl_gpu.*` 30/30 過；GCC 14（Docker）單獨編 `RenderWorldTests.cpp` 警告 0 條。突變（D184）：find 改字的 3 個、靠 `RenderWorldTests` 殺的 `rw-*` 8 個（`render_mutations.json` 5、`phase_mutations.json` 3），11/11 killed。Windows 的 C4458 本機編不到，交 L1。
- L1 第二次 dispatch：run 47358215184（head `370e518a1`），linux-x64、windows-x64、macos-arm64 全綠、CI gate 綠。警告：windows 新 0；linux 新 0，基準的 `shared_ptr_base.h` 1、`stl_vector.h` 2、`RenderCommands.hpp` 2 實際都是 0（只出 notice；基準調不調低交主會話）。`os.file_watch` 兩次建置（core、全量）都過，第一次的失敗沒有再現。
- **warning 基準（留給之後整理基準時用）**：基準裡 linux-x64 的 5 條（`shared_ptr_base.h` 1、`stl_vector.h` 2、`RenderCommands.hpp` 2）在 run 47358215184 實際為 0。主會話 2026-12-04 指示這批不調低（屬於 warning gate 的範圍、不屬於 E0）。
