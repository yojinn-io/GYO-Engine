<!-- batch: 2026_11_30_gyo2_render_b2_game_shader -->
# 2026-11-30 渲染管線線 B2：遊戲 shader（`v8-arch-gyo2-render-b2`）

Owner：渲染管線線 B2 的卡片。分支 `claude/gyo2-render-b2`（從 `gyo2`），PR #394（base `gyo2`）。作者 Opus 5.5／high。宣告：[渲染管線宣告](../architecture/target/v2/render-pipeline-declaration.zh-Hant.md)第 18 節（實作的補充第 18.11 節、審查第 18.12 節）。

## 前提

- 使用者 2026-11-30 動工前核准 head `94acd5bf`（HANDOFF `v8-arch-gyo2-render-b2-b4-punch-approved`），之後在本卡直接說「yyjson 照建議，核准涵蓋 b2ec3405」（修訂 2：對齊 asset 處理宣告 #399）。Q-B2-1＝A（參數從 HLSL 反射）、Q-B2-2＝C（HLSL 是 catalog 的項、組裝時處理）。
- 照停止條件等 asset 處理卡（#399）合併後才開工：#399 於 gyo2 `6fa5257e` 合併，本分支以一般 merge 跟上（`94c0f2cf`）。#399 的登記、命令列與宣告第 18 節字面相合（`UNIT`、`--dependencies` 的改名在宣告裡已跟上）。
- 不碰：Kernel、net（#393）、object_fps_pvp、B3、B4（#396 未合併，協調點照現在的 gyo2 寫：第 18.3 節末）。PvP 的程式沒有改。
- 算力分工（使用者 2026-11-30）：建置、CPU、shader、突變、Lavapipe 的 GPU 在 Linux 主機 192.168.3.20（`~/Workspace/render-b2`，gcc-14，preset `ci-linux`）；這台 Mac（Intel i9-9980HK）只跑 Metal 的 GPU 測試。

## 做了什麼

1. **前提實測**（停止條件第 1 條）：Linux 主機上 DXC 產的 SPIR-V 保留 cbuffer 成員的名字與位移（`float2` 塞進同一列的位移 20 等）；證據 `build/evidence/v8-arch-gyo2-render-b2/premise-reflection/`。
2. **處理器**（`plugins/sdl_gpu/src/adapters/sdl/ShaderTool.cpp`）：`--process` 模式照 asset 頁第 10 節的命令列；settings 用 `third_party/yyjson` 讀（主建置把那份原始碼交給主機專案）；每個 variant 編一次（`linear` 帶 `GYO_TARGET_LINEAR=1`）；SPIRV-Cross 的 C API 反射 space3 的參數 cbuffer 與 space2 的貼圖名字；兩個 variant 排法不同就失敗；寫 render 的 shader 檔（格式在 `ShaderData.hpp`）；`--dependencies` 列 include 目錄的全部檔案加 `#include` 追到的。`sdl_gpu` 以 `gyo_register_content_processor(NAME sdl_gpu.shader … UNIT sdl_gpu …)` 登記；`render` 呼叫 `gyo_require_content_processor(TYPE shader FROM hlsl)`；為此 `GyoContent.cmake` 提早 include。
3. **render**：`ShaderData`、`ShaderLoader`（ABI 照 `ShaderAbi.hpp` 的 `MaterialMisfit`／`FullscreenMisfit`，兩個 variant 要一致）；`RenderShaders::Loaded`（鍵＝asset 的 id＋life 或持有的位址，每個鍵複製一份）、`EndFrame`、`DataOf`；`ShaderIdOf`；`Material3d::shader` 是 `ShaderRef`、參數是 `MaterialParameters`（bytes 或具名）；`PackParameters`（照 Godot：沒給的零、沒有的名字或不合的值不用且計數）；`MaterialLoader`（type `material`、JSON）；`MeshMaterial3d` 多 `file`；`ExtractedMaterial::fromContent`（render 一處決定）。`render` 依賴加 `json`。
4. **world_asset**：`AssetView::Life(AssetRef<U>)`（參考與 Handle 鍵得一樣：材質檔的圖與 shader）。
5. **mesh_render**：`MaterialOf`／`ExtractMaterial` 的新介面；`MeshRenderStatus::Materials()`。**render_world**：`ClearRenderFrame` 呼叫 `RenderShaders::EndFrame`。
6. **後端**（`GPUDevice.cpp`）：`Loaded` 的 id 照 variant 建 GPU shader（複製碼、以 id 留），`DataOf` 為空與換 World（`ForgetShaders`）時放掉，連同 pipeline；材質來自內容或全畫面 pass 的 shader 是遊戲的時，不符是資料錯誤（跳過、計數，RC-B1-7），否則斷言；拿掉 `GPUDevice::Create` 的 `more` 與工具的 `--function`。
7. **文件**：render 頁（第 4 節、第 8.3 節、RD-12、RD-16、新 RD-19、RD-20、RC-B2）、SDL 頁（`GPUSubmit`、shader 工具的處理模式與測試）、asset 頁（`AssetView::Life`）、宣告第 18.11～18.12 節。

## 測試

- 新：`render.shader_data`（`ShaderLoader` 對逐位元組做的檔）、`render.material`（打包、材質檔）、`render.data` 的 `[rd-loaded-*]`、`[rd-shader-id-of*]`、`render.extract` 的材質檔案、`sdl_gpu.shader_data`（`ShaderLoader` 讀處理器真的寫出的檔，13 種參數型別都讀回）、`sdl_gpu.game_shader`（Lavapipe：資料錯誤計數不斷言、放掉、換 World）、`sdl_gpu.shader_content`（真的 `sdl_gpu.shader` 跑 asset 的組裝）、主機工具的 `sdl_gpu.shader_tool.process_*`。
- 改輸入、期待值不動：測試 shader 改走登記的處理器命令（`sdl_gpu.material`、`phases`、`hdr`）；`Material3d` 型別改了的 `render.pipeline3d`、`render.extract`、`render.data` 的案；`TimingTests` 改 `Named`（它的裝置本來就沒拿 `more`）。

## 驗證

- **Linux 主機**（gcc-14，`ci-linux`）：`ctest -L "cpu|shader"` 275 個，第一次 274/275——`naming.guard` 抓到 `ShaderDataTests.cpp` 在檔案範圍用 namespace 別名（N17），改成放進 `GYO::Plugins::SDLGPU` 之後 `naming.guard`、`sdl_gpu.shader_data` 重跑都過；主機工具 `ctest -L shader` 6/6；`ctest -L gpu`（Lavapipe：`vulkaninfo` 是 `llvmpipe (LLVM 20.1.2, 256 bits)`，`VK_DRIVER_FILES`／`VK_ICD_FILENAMES` 指 `lvp_icd.json`，Xvfb）14/14。建置的 log 沒有 `warning:`。
- **這台 Mac（Metal）**：`sdl_gpu.pass2d`、`pass3d`、`targets`、`phases`、`hdr`、`material`、`game_shader`、`timing` 8/8；`sdl_gpu.shader_data`、`sdl_gpu.shader_content`（處理器編出 Metal library）2/2。`sdl_gpu.budget`（量測）、`sdl_gpu.frames`（開視窗）沒跑。log 在 `build/evidence/v8-arch-gyo2-render-b2/`。
- **中途的假結果與處理**：一輪突變被中斷後，同步保留了 Mac 的檔案時間，比突變期間重建的目標檔舊，ninja 沒有重編改過的檔，`render.shader_data` 等跑到舊程式。同步改成比內容、改過的檔用主機時間（`--checksum --no-times`），並在主機 touch 本分支改過的檔後重建；上面的數字都是之後的。
- **沒跑**：SDL-2 的拿掉 Plugin 檢查（L1 的 Linux 列跑）；Windows（D3D12）的 GPU 像素（L1 的 Windows 只跑 cpu|shader）。

## B4（#396）合併後的對齊

- gyo2 `5e58782f`（含 B4 的合併 `44e05d02`）以一般 merge 跟上。衝突在 `MeshRenderModule.hpp`、`Drawables.hpp`、`GPUDevice.cpp`、`ShaderAbi.hpp`、兩份 CMakeLists、render 頁與宣告，全部保留兩邊。
- 照主會話轉的三點：storage buffer 的接受規則只留 B4 的 `LightingStorageBuffersAccepted`（`MaterialMisfit` 呼叫它；`[sd-abi-storage-buffers]` 改成 3 個）；材質檔的貼圖多 `format`（`[mf-file-format]`）；slot 0＝`GpuView`。B4 的 `StandardMaterial.cpp` 與兩份 `LightingTests.cpp` 跟著 B2 的型別改（`MaterialShader`、bytes 參數、`Create` 沒有 `more`），期待值不動。
- Design Invariant 的編號撞號：B4 先合併、用了 RD-17、RD-18，B2 的改成 RD-19、RD-20（宣告第 18.11 節第 14 點）。本文上面的 RD-17、RD-18 已照新號改寫。
- 驗證（merge `fd822d1b`）：Linux 主機 gcc-14（`ci-linux`，增量建置 156 步、含 merge 動到的全部檔）編譯器的 `warning:` 0（log 裡只有 SDL3 的 CMake policy 警告，既有、第三方）——上一輪完整建置也是 0，警告數沒有增加；`ctest -L "cpu|shader"` 276/276；`ctest -L gpu`（Lavapipe `llvmpipe (LLVM 20.1.2, 256 bits)`、Xvfb）15/15（多了 B4 的 `sdl_gpu.lighting`）。這台 Mac（Metal）：`sdl_gpu.pass2d`、`pass3d`、`targets`、`phases`、`hdr`、`material`、`lighting`、`game_shader`、`shader_data`、`timing`、`shader_content` 11/11，建置的 `warning:` 0。log 在 `build/evidence/v8-arch-gyo2-render-b2/after-b4/`。

## 修訂 3：S-5 選 B（2026-12-01，宣告第 18.13 節）

- 決定：使用者 2026-12-01 對 S-5 選 B（「選 B」，HANDOFF `v8-arch-gyo2-render-b2-s5`）；卡片寫宣告修訂 3（head `99f99aa2`），使用者重新核准（「照建議」，含卡片多判的「sampler 數不存」，HANDOFF `v8-arch-gyo2-render-b2-s5-approved`）。
- 做了什麼（`a54d234a`）：`ShaderData` 的參數、參數大小、貼圖名字只存一份（審查後收成 `ShaderLayout`），variant 只留資源數與碼；檔 version 2，sampler 數不寫、loader 以名字數填，version 1 回 `UnknownVersion`；loader 拿掉兩個 variant 的比對與名字數＝sampler 數的比對；處理器寫一份 layout，`sdl_gpu` 的登記 VERSION 2；`PackParameters` 收 layout。
- 實作時多出來的（宣告第 18.13.5 節，交使用者合併前看）：反射只看實際讀的變數（和 shadercross 的資源數一致——實測 `process_variants_differ` 的 encoded variant 得 1 個名字、0 個 sampler）；處理器檢查 sampler 數＝名字數；審查後加「貼圖 binding 從 t0 連續」（設計審查 Blocker）。
- 算力：Linux 主機連不上，使用者決定改在 Mac 跑（HANDOFF `v8-arch-gyo2-b2-mac-instead-of-linux`）。**gcc-14 的建置與警告數、Lavapipe 的 GPU 測試由 L1 的 linux-x64 列驗**，本機沒有跑。
- 改判定的檢證（Opus／high，實際資料）：舊工具產出的 version 1 檔（`test_material_tint.shader`，檔頭 `01 00 00 00`）放進測試目錄，`sdl_gpu.shader_data` 以「a shader file version this loader does not read: … 1」拒絕；兩個 variant 參數不同的來源在處理器失敗（`process_variants_differ`）；有兩張貼圖的測試 shader 讀回 samplers 2，Metal 的 GPU 測試照舊通過。證據 `build/evidence/v8-arch-gyo2-render-b2/s5-v2/`。
- 驗證（這台 Mac，AppleClang）：完整建置編譯器警告 0（`ld: warning: ignoring duplicate libraries` 4 個是既有的、gyo2 的 L1 也有）；`ctest -L "cpu|shader"` 277/277；主機工具 `-L shader` 8/8（新 `process_texture_gap`、`process_samplers_differ`）；Metal `sdl_gpu.*` 11/11。
- 突變（D184，Mac）：`a54d234a` 的範圍——`shader_asset` 20/20、`material` 4/4（`mt-shaders-*`，殺它們的 `render.data` 案改了）；審查修正 `f993eda0` 之後 `shader_asset` 再全跑 20/20。共 **44/44 killed**。
- 審查（只看差分 `b9ec264a..a54d234a`）：設計審查 Opus 5.5／high：Blocker 1、Should 2、Nit 4；純粹 Code Review Fable 5.2／high：中 3、低 5、沒有 bug。處理見宣告第 18.13.5 節的表；記憶體裡的 sampler 數（A 維持／B 照檔案的形狀）交使用者。
- 規則對照：S-5 本身——該抓到的是 `gyo2-mechanism-not-conservative`、`no-shit-mountain`，實際由審查抓到（HANDOFF 已記）。binding 缺口——反射改法是實作者加的、自己的檢證沒想到 binding 保留，由設計審查抓到。
- **合併前兩件的決定與 B 的實作**（使用者 2026-12-01「1）同意。2）B」，HANDOFF `v8-arch-gyo2-render-b2-mid-impl`；宣告第 18.13.5、18.13.6 節）：處理器多加的三項檢查照留；記憶體的形狀照檔案——`ShaderVariantData` 只放三個數與碼，`ResourcesOf(layout, variant)` 算出 sampler 數＝貼圖名字數，`RenderShaders::DataOf` 回 `LoadedVariant{shader, variant}`，後端以它建 GPU shader（`594d9bac`）。測試判定與期待值不動，`[rd-loaded-data-of]` 多查 shader。
  - 驗證（Mac）：建置的編譯器警告 0；主機工具 8/8、`cpu|shader` 277/277、Metal 11/11；version 1 的檔照舊被拒（實際檔）。
  - 突變（D184，範圍 `f993eda0..594d9bac`）：`shader_asset` 20/20、`material` 4/4（`mt-shaders-*`），**24/24 killed**；證據 `build/evidence/v8-arch-gyo2-render-b2/s5-v2/memory-b/`。
  - 使用者 2026-12-01 指示「做完手上工作就先等等」，突變跑完後停下（head `c3bba760`）；同日「繼續」。
  - 兩份審查（只看差分 `f993eda0..594d9bac`）：設計審查 Opus 5.5／high：Blocker 0、Should 0、Nit 4；純粹 Code Review Fable 5.2／high：中 2、中低 2、低 3、沒有 bug。兩份都指出第一版的 `LoadedVariant{shader, variant}`（兩個公開指標要吻合）又是寫得錯的形狀——改成只存 shader 與顏色空間、只有 `RenderShaders` 能建的 view，`DataOf` 回 `optional`；加 `ShaderData::ResourcesFor`；轉換改 designated initializer；測試改比 `Shader()` 位址、加 `[sd-resources-for]`（`b3f405c7`）。逐項處理見宣告第 18.13.6 節的表。
  - 驗證（Mac）：建置編譯器警告 0；`cpu|shader` 277/277、Metal 11/11。突變（範圍 `594d9bac..b3f405c7`）：`shader_asset` 20/20、`material` 4/4，**24/24 killed**；報告與 log 在 `build/evidence/v8-arch-gyo2-render-b2/s5-v2/memory-b-review/`。
  - L1：`ed862a5c`（已一般 merge 跟上 gyo2）的 run 46613695182（手動 dispatch）。第 1 次 windows-x64 在「Provision the pinned toolchain and compiler cache」下載 sccache 失敗（`Invoke-WebRequest`，基礎設施），照指示 `gh run rerun --failed`；第 2 次 **linux-x64、macos-arm64、windows-x64 都 success**（CI gate success）。linux-x64（gcc-14）編譯器警告 0、`cpu|shader` 277/277、主機工具 8/8、GPU（Lavapipe）15/15；windows 警告 0；macos 警告 0。
  - 規則對照：`LoadedVariant` 的第一版——該抓到的是 `no-shit-mountain`（使用者剛為同一原則選 B），實作者沒抓到，由兩份審查抓到。
- L1：`1b6a02b4` 的 run 46570516792（手動 dispatch）**linux-x64、macos-arm64、windows-x64 都 success**（CI gate success）。linux-x64 是 gcc-14：編譯器警告 0、`cpu|shader` 277/277、主機工具 8/8、GPU（Lavapipe）15/15——本機沒跑的 gcc-14 與 Lavapipe 兩項由這一列驗過。windows 警告 0；macos 4 個都是既有的 `ld: warning: ignoring duplicate libraries`。

## L1

- `84ba7393` 的 run 46432768670：推 merge 時被 concurrency 取消（cancelled），沒有結果。
- merge `fd822d1b` 的 run 46434867323（手動 dispatch）：linux-x64、macos-arm64 success；**windows-x64 failure**——MSVC 編不過 `plugins/sdl_gpu/tests/ShaderDataTests.cpp`（C2676：doctest 的 `REQUIRE(ptr != nullptr)` 對 `std::shared_ptr` 會把它展開成字串，MSVC 的 `operator<<(ostream, shared_ptr)` 要元素型別能輸出，`ShaderData` 不能；GCC、Clang 沒有實例化這條）；另有 `tests/common/render/ShaderFileBytes.hpp:61` 的 C4244（`{3, 2, 35, 7}` 是 `int` 的 initializer_list）。修法：本批測試裡比 `shared_ptr` 的 7 處改成比 `.get()`（`ShaderDataTests.cpp` 4、`TestMaterials.hpp` 1、`MaterialTests.cpp` 2），bytes 改成 `std::initializer_list<std::uint8_t>`；判定不變。
- 修正 `fe4de8ee` 的 run 46442776191（手動 dispatch）：**linux-x64、macos-arm64、windows-x64 都 success**（CI gate success）。編譯器警告：windows 0、linux 0；macos 4 個都是 `ld: warning: ignoring duplicate libraries`（DXC 的 LLVM 函式庫），gyo2 的 run 46416029187 一樣 4 個，沒有新增。

## 突變

- D184 的範圍：新的 `shader_asset_mutations.json` 20 個（門檻 20），加上 find 落在本批改動行前後 2 行、或 `cases` 指到本批改過的測試檔的既有突變 72 個（`gpu_debug` 21、`hdr` 18、`material` 15、`phase` 18）。`material_mutations.json` 裡 5 個 find 對不到新程式（`RenderShaders`、`UnlitMaterial` 改寫），照新程式改 find、守的性質不變。
- 結果：**92/92 killed**（Linux 主機、GPU 的在 Lavapipe＋Xvfb；log 與選擇清單 `build/evidence/v8-arch-gyo2-render-b2/mutations/`）。跑的樹是審查修正 `6c19575f` 之前一刻的同步（之後只差 `ReleaseLoaded` 的區域變數改名與 `naming.guard` 的 namespace，都不在任何突變的 find 裡）。
- **B4 合併後重跑**（D184 對 merge：以 gyo2 與 merge 前的本分支兩個基準各算一次「find 在改動行前後 2 行」與「殺它的 TEST_CASE 本體有改動」，取聯集；model 的 9 個不跑——本批沒動 model，那裡的程式與測試和 B4 跑過的一樣；`lighting` 全跑——B4 的 GPU 測試現在跑在 B2 改過的後端上；`shader_asset` 全跑）：`hdr` 8、`shader_asset` 20、`material` 15、`lighting` 31（目錄全數）、`phase` 7，**81/81 killed**（Linux 主機、Lavapipe＋Xvfb）。選擇的腳本與清單、log 在 `build/evidence/v8-arch-gyo2-render-b2/after-b4/mutations/`。`material_mutations.json` 與 `shader_asset_mutations.json` 的 find 在 merge 後都對得到，沒有改寫。
- 第一輪（審查前）新突變 19/20：`sa-extract-not-loaded-drawn` 存活——「shader 沒載好」在 `ExtractMaterial` 與解析各擋一次，突變一處另一處照擋。審查後只留解析的那一處（`ShaderIdOf`），新突變 `sa-shader-id-of-not-loaded` 由 `[rd-shader-id-of-waits]` 殺。

## 設計審查與純粹 Code Review（宣告第 18.12 節）

- 設計審查（Opus／high）Blocker 1、Should 7、Nit 3；純粹 Code Review（Fable 5.2／high）high 4、medium 8、low 8。報告在 `build/evidence/v8-arch-gyo2-render-b2/design-review.md`、`pure-code-review.md`。逐項處理見宣告第 18.12 節的表。
- 兩份都抓到的 Blocker：`fromContent` 沒人讀，材質檔＋內建 shader 的不符會 abort。修成 render 一處決定、後端只讀它。
- 交使用者：S-5 的資料形式（A 維持＋loader 比對／B 提到 `ShaderData` 層）。
- 後續（不在本批）：設計 S-7（`GyoContent.cmake` 公開「查處理器命令」與「產生處理器表」，歸 asset 處理線）；RC-B2-8（每幀重新解析與打包，量到再快取）。

## 規則對照

- 本來該抓到的：材質檔的資料錯誤會 abort（AGENTS §1.9「Assert 只用在程式的錯誤」、宣告 RD-19）——實作者的自我檢查沒抓到，由兩份審查抓到（設計審查與純粹 Code Review 都列 Blocker／high）。
- 連結守衛（RD-1）的改判定宣告時漏列——由 configure 時的守衛本身擋下（`ExpectLinks.cmake`），補在宣告第 18.11 節第 9 點。
- MSVC C4458 的風險（B1 的前例）——實作者照 B1 的教訓先查，改了 `ReleaseLoaded` 的區域名；L1 的 Windows 列會確認。
- `naming.guard`（N17）——由守衛抓到。
- MSVC 的 doctest＋`shared_ptr`（C2676）與 C4244——Linux、Mac 的建置抓不到，由 L1 的 Windows 列抓到（B1 的 C4458 是同一類：只有 MSVC 會報的）。

## 已知缺口、沒跑的

- `MeshMaterial3d` 是兩個成員（GCC 誤報與使用者的 C，宣告第 18.11 節第 4 點）。
- 每幀、每個 mesh 重新解析材質與打包具名參數（RC-B2-8）。
- 遊戲 shader 自己的 `.hlsli`（RC-B2-1）、具名貼圖（RC-B2-2）、variant 的第二個軸（RC-B2-3）。
