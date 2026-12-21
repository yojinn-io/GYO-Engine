<!-- batch: 2026_12_09_gyo2_render_c3_sky_ibl -->
# 2026-12-09 渲染管線線 C3：skybox、IBL（`v8-arch-gyo2-render-c3`）

Owner：渲染 C2–C4 的任務卡。分支 `claude/gyo2-render-c3-sky-ibl`（從 `gyo2` `79a2b4c73`，C4 #465 合併後），PR 見下（base `gyo2`）。作者 Opus 5.5／high。宣告：[C 段小宣告](../architecture/target/v2/render-c-shadow-environment-declaration.zh-Hant.md)第 4 節（實作補充第 4.7 節）。

## 前提

- 使用者動工前核准：HANDOFF `v8-arch-gyo2-approve-415-420`；Q-C3-1 A（建置時的處理器，C 頁第 6 節）。主會話排的順序：C4 → C3 → C2，各自從 gyo2 開 PR。
- F1 的 KTX2 reader 已在 gyo2；cube 與 `Rgba16Float` 是 C3 放寬的那一半（第 4.6 節的停止條件：形狀對得上，沒碰到）。
- 程式比宣告優先；偏離 Bevy 的地方寫衝突點與膠水（C 頁第 4.3 節的表、第 4.7 節）。

## 事前宣告（D184）

- **判定**：C 頁第 4.4 節 L1～L8。標籤：`[env-*]`（render.data、render.pipeline3d、render.extract）、`[ge-*]`（`sdl_gpu.environment`）、`[ib-*]`（`ibl_bake.process`、`ibl_bake.tool`）。
- **突變**：新 `tests/common/render/environment_mutations.json`，15 個（門檻 15）。和第 4.5 節的預定差三個，換成三個（理由在目錄的 description 與 C 頁第 4.7 節第 12 點）。
- **既有判定的改動**：`[gl-abi-resources]`（`sdl_gpu.shaders`）的期待值。`standard`、`standard_linear` 多讀環境的兩格（kLit＝陰影＋環境 diffuse＋環境 specular＋AO 的位元）。這是第 4.3 節第 4 點改了 ABI 的結果，判定守的性質（內建 shader 的資源數和 ABI 一致）不變，寫法不動。第 4.4 節寫「既有判定的改動：無」，這一列是宣告沒料到的（C4 同一列的先例）。`sdl_gpu linkage` 的配對數 128 → 130（天空的 vertex 配兩個 fragment variant；表外的內嵌 shader 本來就會讓它失敗）。

## 卡片判（偏離宣告的地方）

詳見 C 頁第 4.7 節，這裡只列要點：

1. DI 改號 RD-22 → **RD-29**（D2 已用 RD-22）。
2. 處理器要**配方檔**（`.ibl`，`image`／`ibl` → `image`／`ktx2`）：asset 規則 3 讓一張天空不能以 settings 烘成三張。
3. 處理器 `render.ibl` 放 `engine/modules/render/tools/ibl/`（#399：擁有資料形式的 Module 寫），登記在 `mesh_render`（render 不是產品單位；抽天空的單位）。
4. HDR 解碼放 image 的新單位 `GYO::ImageHdr`（IM-1、IM-3 補）。
5. 濾波照 Bevy 移到 CPU，偏離三處：`ggx_vndf_pdf` 用切空間的視線、沒有藍雜訊、面內取樣不跨面。
6. 全景圖的軸照 GYO 的左手世界（不鏡射）；輸入也收疊 6 面的 `.hdr`。
7. 環境強度照原樣進 `GpuView`，曝光由材質對全部的光一起乘（突變「強度不乘曝光」換成「乘兩次」）。
8. 天空 alpha 1；不混合、測深度但不寫深度的 draw 也在天空之前（Bevy 同）。

## 做了什麼

- **image**（前置 commit `1b4387854`）：`ImageFormat::Rgba16Float`、`ImageShape`、`Face()`；`ktx2` 第 2 版（cube、vkFormat 97）。本 commit：`HdrDecode.hpp`、`StbHdrDecode.cpp`（`GYO::ImageHdr`）。
- **資料側**（render）：
  - `Drawables.hpp`：`Skybox`、`EnvironmentMapLight`（預設 1000）。
  - `RenderTextures.hpp`：`TextureFormat::Rgba16Float`、`TextureShape`、`TextureFaces`；`TextureBytes` 乘面數。
  - `Pipeline2d.hpp/.cpp`：`ImageKey::shape`、`CubeOf`（cube 圖或疊 6 面）、`RenderImages` 的拒收與計數。
  - `RenderCommands.hpp`：`ViewEnvironment`、`ViewLighting::environment`、`PassSkybox`、`Pass3D::skybox`。
  - `Environment.hpp/.cpp`（新）：`SkyboxOf`（旋轉取反）、`EnvironmentOf`；`Pipeline3d.cpp` 把天空放進 `Pass3D::skybox`（亮度乘曝光、`viewFromClip`、`drawsBefore`），`Lights.cpp` 的 `ViewLightingOf` 帶環境。
  - `ShaderAbi.hpp`：`GpuView` 的環境欄位、view 貼圖格 2、3、`SkyboxParameters`。
- **shader**：`Skybox.hlsli`、`skybox.vert`、`skybox.frag`、`skybox_linear.frag`；`Shadows.hlsli` 的 `ViewEnvironmentDiffuse/Specular`；`Pbr.hlsli` 的 `PbrEnvironmentLight`（Bevy `environment_map.wesl` 的移植）；`StandardMaterial.hlsli` 開 `GYO_VIEW_ENVIRONMENT`。
- **Module**：`mesh_render` 的 `ExtractCameraEnvironment`（排在 `camera_render` 的 `ExtractCameraSettings` 之後；`CameraRenderModule.hpp` 多排序標籤 `ExtractCameraSettingsSystem`）；`world_render` 登記兩個元件。
- **sdl_gpu**：`Rgba16Float`、cube 貼圖（每層每面上傳）、cube 的 view 貼圖（不是 cube 時綁黑的備用 cube、計數）、天空的 pipeline 與 `RecordSkybox`（在第一個「不是不混合且測深度」的 draw 之前）。
- **工具**：`engine/modules/render/tools/ibl/`：`IblBake.hpp/.cpp`（`gyo_render_ibl`）、`IblTool.cpp`（`gyo_ibl_tool`）；`gyo_register_content_processor(NAME render.ibl … UNIT mesh_render TYPE image FROM ibl TO ktx2)`。

## 測試

- 新 `tests/common/render/EnvironmentTests.cpp`（L1、L2）；`PipelineWorldTests.cpp` 一案（L3，`[env-world-*]`）。
- 新 `plugins/sdl_gpu/tests/EnvironmentTests.cpp`：`sdl_gpu.environment`（L4、L6），加 ABI 兩案（`[ge-sky-abi-*]`）。`LinkageTests.cpp` 配天空的兩個 variant。`LightingTests.cpp` 的 kLit（上面「既有判定的改動」）。
- 新 `tests/common/render/IblBakeTests.cpp`（ctest `ibl_bake.process`）與 `test_ibl_tool.py`（ctest `ibl_bake.tool`）（L5）。
- `PbrReference.hpp`（CPU 參考）加 `EnvironmentLight`，L4 的白爐與 specular 的期待值由它算。
- image：`gyo_expect_links(gyo_image_hdr GYO::Base)`。

## 結果（本機 macOS x64、Metal；L1 見下）

- **cpu**：`render.*`、`image.*`、`cvtt.*`、`asset*`、`ibl_bake.process`、`ibl_bake.tool` 全過（20 個 ctest）。`ibl_bake.process` 第一次失敗在測試自己：`[ib-deterministic]` 把「寬 16」和「同 bytes」寫在同一個判定，diffuse 永遠 32 寬；拆成 `[ib-bake-size]` 與 `[ib-deterministic]`（期待值照宣告：diffuse 32）。
- **全部 cpu／shader**（306 個 ctest）：第一次 5 個失敗，3 個是本卡的：
  - `imgui.product`：`ExtractCameraEnvironment` 原本放 camera_render、讀 `AssetView`，camera_render 不依賴 world_asset，沒有 world_asset 的產品啟動時 R-6 失敗 → 移到 mesh_render（C 頁第 4.7 節第 3a 點）。
  - `orchestration.guard`（O-6）：render 的 CMake 手寫 `GYO::Image`、`GYO::Json`、`GYO::Asset` → 工具的 lib 只連 `gyo_render`，由單位表帶。
  - `os.boundary_guard`（R4）：`IblTool.cpp` 用 `std::filesystem::absolute` → `OS::Files::MakeAbsolute`。
  - `gyo_os_tests`、`os.wake_fallback` 是並行滿載時的 60 s 逾時，單獨重跑都過（0.8 s、0.5 s）。修正後這 5 個與 `render.*`、`ibl_bake.*`、`sdl_gpu.environment` 重跑全過。
- **gpu（Metal，L7）**：`sdl_gpu.*` 33 個 ctest 全過；`sdl_gpu.environment` 6 案。第一次兩案失敗，都在測試的輸入：
  - `[ge-sky-faces]`：測試的 cube 每面 1×1，Metal 的 cube 濾波在面的邊緣混旁邊的面（seamless），中心也不是自己的顏色（實測 +X 是 248,97,69）。面的順序本身是對的；面改 4×4 後通過。
  - `[ge-ambient-brighter]`：環境光給 {0.2, 0.1, 0}，乘曝光 0.0005 後畫面看不出差別；改成 cd/m² 的量級 {200, 100, 0}。`[ge-ambient-kept]`（和 CPU 參考比）原本就過。
- **L5 的 1024 天空**：Linux 主機（192.168.3.20）這次連不上（ssh 22 埠拒絕連線），先在 Mac 量：4096×2048 的全景烘 1024，天空 0.5 s、diffuse 0.4 s、specular（11 層）1.5 s（i9-9980HK，16 執行緒；主 checkout `build/evidence/v8-arch-gyo2-render-c3/ibl_bake_1024_mac.txt`，腳本 `time_ibl_bake.py`）。離停止條件的 10 分鐘很遠；Linux 主機的實測等主機上線補。L1 的 Linux 跑 `ibl_bake.*`（cpu 標籤）。
- **突變**：`environment_mutations.json` 15/15 killed（`environment_mutations_mac.txt`；GPU 的那些在 Metal 上跑）。
- **既有突變**（D184：find 落在本卡改動範圍內的，含前置 commit `1b4387854`；`existing_mutations_mac.txt`）：29 條，28 killed、1 wrong_failure。
  - find 因本卡的改動對不上的 7 條，照新程式改 find（和 replace，留同樣的錯）：`texture_mutations.json` 的 `tx-pixels-last-level`、`tx-ktx2-faces-unchecked`、`tx-block-part-image`、`tx-render-linear-misses-bc7-srgb`；`hdr_mutations.json` 的 `tm-srgb-sampled-as-bytes`；`view_fallback_mutations.json` 的 `rv-array-as-plane-texture`；`target_mutations.json` 的 `gt-feedback-drawn`。expect 都不動。
  - `rv-array-as-plane-texture`：在 Metal 上是 wrong_failure。突變後把 array 當平面貼圖綁上，Metal 的 validation layer 在 draw 時 abort（`validateCommonDrawErrors`），沒跑到 `[gs-array-as-texture]`；測試仍失敗。本卡只把 `!tex->array` 換成 `tex->Plane()`，對這個測試的 array target 突變前後的行為和 gyo2 相同，所以判斷是平台差異（C1 時在哪個平台判 killed 未確認）；Lavapipe 上未確認（Linux 主機連不上、L1 不跑突變）。沒有加 `platforms`（那是改判定），交主會話。
  - `hdr_mutations.json` 的 `tm-colour-space-encoded`：find 在 gyo2 基準點 `79a2b4c73` 就對不上（`ColourSpaceOf` 已改成 switch），不是本卡造成的，沒有動，列為後續小事。
  - cvtt 的 `cv-whole-blocks-unchecked`（前置 commit 改過 expect）killed。

## 審查與修正（2026-12-09）

- 設計審查（Opus／high）blocker 0、should 3、nit 6；純淨 Code Review（Fable／high）沒有擋合併的邏輯錯誤、13 項。分流在 C 頁第 4.8 節，報告在證據資料夾（`design-review-779bd2d18.md`、`pure-code-review-779bd2d18.md`）。
- 改了：天空的位置由 `Queue3d` 寫 `PassSkybox::drawsBefore`（後端照索引）；天空與環境都在抽取時取逆（`cubeFromWorld`）、`PassSkybox` 拿掉 `worldFromView`、`viewFromClip`＝`Inverse(clipFromView)`；`CubeTextureOf` 收進 `Environment.cpp`、specular 層數從 `RenderTextures::Find`；half float 的換算移到 image（`Image::ToHalf`／`FromHalf`）、`Image::kCubeFaces`、`Image::IsStackedCube`；IBL 工具用 `Math::Vec3`、`Ktx2Loader::kMaxDimension`；`TextureLevelBytes` 窮舉 switch；天空的 slot 常數、`RotationRows`、`kDefaultEnvironmentLuminance`、`GYO_UNREACHABLE`。
- 測試：`[env-sky-after-opaque]`、`[env-sky-all-opaque]`、`[env-sky-no-draws]`（cpu，分界）、`[env-sky-extracted]`、`[env-sky-rotation]`（抽取時取逆）、`[env-sky-cube-from-world]`；half 的測試搬到 image（`ImageData: half floats`）、`[im-stacked]`。GPU 的 `[ge-sky-before-transparent]` 照給定的索引驗後端。
- 突變：`env-sky-not-exposed`、`env-sky-rotation-not-inverted`（移到 `Environment.cpp`）、`env-sky-after-transparent`（移到 `Queue3d`，cpu）改 find；D184 相關 49 條（environment 15、find 落在改動行的 1、殺它的測試改過的 image 33）49/49 killed（`review_mutations_mac.txt`）。
- 本機：render／image／sdl_gpu、`imgui.product`、兩個守衛 48 個 ctest 全過（Metal）。
- L1（run 48246761768，審查修正前）：windows-x64 的 `sdl_gpu.environment` 一案失敗（WARP 上只有 -Z 面綠的 diffuse cube 讀成黑，見下）；macos-arm64 的 `object_fps_pvp.client.4` 逾時（和本卡無關，看 gyo2 含 #450 的 L1）。
- WARP 探測（分支 `claude/gyo2-render-c3-warp-probe`，不合併；run 48254679808）：探測沒跑到，前面的 HDR 案 SIGSEGV。原因是審查修正後天空可以是 render pass 的第一個 draw，而 instance buffer 在迴圈前就綁在 slot 1、slot 0 還沒綁；SDL 的 D3D12 後端送出到最後一個綁過的 slot 為止（`SDL_gpu_d3d12.c:5028-5031`），讀到 null。只有混合 draw 的 pass（`drawsBefore` 0）在 D3D12 上都會這樣。修正：instance buffer 在第一個 draw 時、接在它的 vertex 之後綁；加 `[ge-sky-first]`（只有混合 draw、天空在最前）。Metal、Lavapipe 不送沒綁的 slot，沒出事。
- WARP 讀黑的原因（第三次探測 run 48279571568 與 Windows 實機 GTX 1060，使用者同意在實機上跑）：不是格式也不是 WARP 特有，硬體 D3D12 也錯。
  diffuse 槽放六面不同色的 cube、法線朝六個方向讀：法線 ±X 讀對，±Y、±Z 都落在 +Z 面，轉 90 度後也錯；
  也就是 `PbrCubeDirection` 讀到的第 0 列是三列的 x，第 1、2 列是零。shader 先把整個 GpuView（4208 bytes）複製成區域變數再傳值，
  DXC 編出的 DXIL 把 `float4 environmentRotation[3]` 的分量排錯；SPIR-V（Lavapipe）與 Metal 正確。
  天空的 `cubeFromView[3]`、grading 的 `balance[3]` 在 uniform 裡，不走這條路。
  修正：`PbrCubeDirection` 直接從 `viewBuffer[0]` 讀列（實機上這個變體 11 個讀數與 Metal 一致，方向案通過）。
  突變 `env-rotation-ignored` 的 find 照新程式更新，重跑 killed。
  未查：同樣經由複製的 GpuView 讀的其他陣列（cascade 的 `clipFromWorld[4]`）——陰影測試在 WARP 上通過，沒有另做探測。
- 根因確認（使用者要求在本卡反組譯確認）：DXIL 不是由 HLSL 直接編成，而是 HLSL →（DXC）→ SPIR-V →（SPIRV-Cross，SM 6.0）→ HLSL →（DXC）→ DXIL
  （`ShaderTool.cpp:855-864`）。修正前的 SPIR-V 型別正確（`vec4[3]`、ArrayStride 16、offset 4160），
  SPIRV-Cross 產生的 HLSL 卻是雙層迴圈 `_486[i][j] = asfloat(viewBuffer.Load4(j * 16 + i * 16 + 4160))`：
  多一層迴圈、float4 截成 x、offset 為 (i+j)*16（DXC 為此警告 implicit truncation）。這解釋了實機與 WARP 的全部讀數。
  上面寫的「DXC 編出的 DXIL 排錯」是當時的推論，不對：錯在 SPIRV-Cross 的 `read_access_chain_array`（直接載入一個向量陣列成員時），DXC 只是照它編。
  struct 整體載入時其中的陣列（cascade 的 `clipFromWorld[4]`、grading 的 `balance[3]`）是單層迴圈、正確；
  修正後 Engine 的 37 個 shader 都沒有錯的載入（DXIL 編譯無此警告；陣列載入只在 4 個 standard 系列，都是 struct 成員）。
  釘住的 SPIRV-Cross 1a6169566 與上游 main 41c2648c7 的相關四個函式逐字相同，上游看來未修（未以上游版本實跑）。
  證據在本機 `build/evidence/v8-arch-gyo2-render-c3/dxil-analysis/`。`Pbr.hlsli` 的註解改成這個原因。

- L1（run 48294024260，head `0f250f669`）：linux-x64、windows-x64、macos-arm64 全綠；Windows WARP 的 `sdl_gpu.environment` 通過（D3D12 ERROR 0）。

## S2 定案：處理器的登記搬到 mesh_render（2026-12-10）

- 使用者定 A（原話「照建議，選 A」，主會話轉交；gyo2 HANDOFF `v8-arch-gyo2-1210-468-c3-s2-a`）。
- render 的 CMake 只留 `gyo_render_ibl`（工具與測試連結的 library）與 `gyo_require_content_processor(TYPE image FROM ibl)`（`.ibl` 沒有 loader，是 render 擁有的形式）。
- `GYO_IBL_TOOL_EXECUTABLE`、`gyo_ibl_tool`（原始檔仍是 render 的 `tools/ibl/IblTool.cpp`，經 `gyo_render_ibl` 的 `SOURCE_DIR` 取路徑）與 `gyo_register_content_processor(NAME render.ibl … UNIT mesh_render …)` 搬到 `engine/modules/mesh_render/CMakeLists.txt`。
- 效果：render 不再在 CMake 裡指名上層；沒有 mesh_render 的建置不建工具，交叉編譯也不要 host 工具。程式、處理器名與版本不變，所以不重烘。
- L1（run 48491226735，head `6649eeb0e`）：三平台全綠。

## 合併 gyo2（含 E3 #478，2026-12-10）

- 推送 S2 後 PR 和 gyo2 衝突（E3 forward decal 等已合併）。照規則 fetch＋merge、不 rebase。衝突 10 檔，都是兩邊各自接在後面：
  - `GpuView`（`ShaderAbi.hpp`、`Lighting.hlsli`）：`viewFromClip` 移到 `environmentRotation` 之後（E 卡同意「後合併的一方接在最後」），`static_assert` 的大小加上兩邊。
  - `ViewLighting`：`environment` 之後接 E3 的 `prepassDepth`、`viewFromClip`；`ExtractedCamera`：天空、環境之後接 `depthCopy`。
  - `GPUDevice.cpp` 的 `AppendViewTextures`：環境的 cube 與 prepass 深度兩個分支都留。
  - 測試的 CMake：`DecalTests.cpp`、`EnvironmentTests.cpp` 都列、`sdl_gpu.decals`、`sdl_gpu.environment` 都登記；linkage 的配對數 377＋2＝379（material 48、天空 2）。
- **既有判定的改動**：E3 的 `[rd-abi-view-from-clip-last]`（`DecalTests.cpp`）原本判「`viewFromClip` 在 grading 之後」，改成「在 `environmentRotation` 之後」。守的性質（`viewFromClip` 接在最後、前面的欄位 offset 不變）不變；E 卡在通知時已說明後合併的一方要這樣改。
- **既有判定的改動（二）**：E3 的 `[gd-abi-resources]`（`plugins/sdl_gpu/tests/DecalTests.cpp`）期待 `standard_decal*.frag` 讀 view 的格 0、4、5。decal 沿用 StandardMaterial 的打光，合併後也讀環境的格 2、3，期待值補上這兩格（同 C3 對 `[gl-abi-resources]` 的改法）。守的性質（StandardMaterial 的那些格，再加 prepass 深度）不變。
- **DI 改號**：C3 原先暫定 RD-29，E3 先合併、也用了 RD-29，C3 改成 RD-30（`render.zh-Hant.md`、C 頁第 4.7 節第 1 點、程式與測試的註解、`environment_mutations.json` 的說明文字）。E3 的 RD-29 不動。
- 合併後 `PassSkybox::viewFromClip` 和 E3 的 `ViewLighting::viewFromClip` 重複，列為後續小事（C 頁第 4.8 節）。
