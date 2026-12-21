<!-- batch: 2026_12_03_gyo2_render_f1_texture_compress -->
# 2026-12-03 渲染管線線 F1：mip 與貼圖壓縮（`v8-arch-gyo2-render-f1`）

Owner：渲染 F 段的任務卡。分支 `claude/gyo2-render-f-a2b51d`（從 `gyo2`），PR #419（base `gyo2`）。作者 Opus 5.5／high。宣告：[F 段小宣告](../architecture/target/v2/render-pipeline-f-declaration.zh-Hant.md)第 1 節（實作時的調整在第 1.11 節）。

## 前提

- 使用者 2026-12-03 動工前核准（「#415 #416 #417 #418 #419 #420 核准」，head `5e31929c`，HANDOFF `v8-arch-gyo2-approve-415-420`）。第 4 節的答案：Q-F1-1 A、Q-F1-2 A（HANDOFF `v8-arch-gyo2-render-f-q`）。
- F1 在第 1 波，和 C1（#417）同時。三個共用檔（`RenderTextures.hpp`、`GPUDevice.cpp` 的取樣器、`StandardMaterial.hlsli`）由 C1 先改，F1 在 C1 合併、主會話通知後才改（使用者「C1 選 A」，HANDOFF `v8-arch-gyo2-render-c1-copy-f1-cvtt`）。所以 F1 分兩段：image、asset 處理、cvtt（C1 合併前，commit `42311259e`、`319745d5c`、`49c0cac9c`）；render 與後端（C1 合併 `a52aa0e90` 之後，先 fetch＋一般 merge gyo2，`c33a5b37d`，沒有衝突）。
- cvtt 的下載經使用者同意（同一則 HANDOFF；只抓那一個 tarball：239,853 bytes、SHA-256 `955df000…f075803`，釘在 FetchContent）。
- 算力：建置、cpu 測試、突變在這台 Mac（Apple Silicon）；Metal 在本機跑 gpu 測試。Linux 只經 `docker --context gyo-linux`（映像 `gyo-linux-toolchain:l1-20261112`，`--rm`、`--network none`、不 mount，原始碼經 stdin 的 tar 進容器），只用來再現 GCC 的警告。驗收主要看 CI 的 L1。

## 做了什麼

- **image Module**：`ImageData` 帶格式（`Rgba8`、`Bc7`、`Bc5`）與 1～N 層（mip-major、一個 buffer）；`GenerateMips`（整數運算，sRGB 經表轉 16 位線性再平均，奇數邊併進前一格，法線圖平均後以 double 正規化）；`png` settings 第 2 版（`mipmaps`、`normalMap`、`compress`）；`Ktx2Loader`（`image`／`ktx2` 第 1 版，規則照宣告的先後）與 `WriteKtx2`；範例檔 `tests/common/image/contract/bc7_srgb_8x8_4levels.ktx2`。
- **asset 處理契約 v2**：`--keep`（回 0 時「寫了 `--output`」與「建立了 `--keep`」恰好一個）；keep 的結果進快取；部署的 catalog 項目照來源；處理器表 version 2；`sdl_gpu.shader` 的工具收 `--keep`（不用）。
- **cvtt Plugin**（`plugins/cvtt`）：處理器 `cvtt.texture`（png → ktx2，BC7／BC5，`mipmaps` 時先產 mip，`compress`、`mipmaps` 都不是真就回 `--keep`）；單位 `CvttPlugin` 在 `Configure` 登記 `Ktx2Loader`；cvtt 只在 `src/adapters/cvtt/`。
- **render**：`TextureFormat` 加 `Bc7RgbaUnorm`、`Bc7RgbaUnormSrgb`、`Bc5RgUnorm`；`TextureDesc::levels`；`TextureLevelBytes`、`TextureLevelExtent`、`TextureMaxLevels`、`TextureBytes`；`Create` 照格式與層查大小，`Update` 只收 `Rgba8*` 一層；`TextureFormatOf`（圖的格式×取樣格式 → 貼圖格式）；`RenderImages` 以圖的格式與全部層建貼圖、BC5 要解碼時不畫並計一次（`Refused`、`LastRefusal`）。
- **sdl_gpu**：格式對應加三個 BC；`MakeTexture` 收層數；上傳逐層（BC 的 `pixels_per_row`／`rows_per_layer` 取 4 的倍數）；sampler 的 `Linear` 是 trilinear、`max_lod` 32（Bevy 的 `lod_max_clamp`）。
- **`StandardMaterial.hlsli`**：法線圖一律從 xy 重建 z（Godot）。
- **文件**：image 頁（第 2、3 節、新第 6、7 節、IM-2、IM-4、RC-IM2）、asset 頁第 10 節與 AS-14、新 cvtt 頁、render 頁（第 3 節、RD-11 補、新 RD-24）、F 段宣告第 1.11 節。

## 和宣告不同的地方（卡片判；宣告第 1.11 節，合併前核准時一起看）

1. 三個只吃 RGBA8 一層的讀者沒有加守衛行（拿不到別的排法；加了是防誤用的守衛，AGENTS §3）。
2. cvtt 的工具在主建置裡建，不照 shader 工具以 ExternalProject 另建；交叉編譯以 `GYO_CVTT_TOOL_EXECUTABLE` 外給。
3. `cvtt` 是放進 World 的 Plugin、單位只登記 `Ktx2Loader`（產品才選得到它；帶了處理器就讀得到它的輸出）。
4. 契約 v2 多一條：`--keep` 又寫 `--output-settings` 是失敗。
5. `Ktx2Loader` 預設上限 256 MiB。
6. 新 DI 是 **RD-24**：C 段預留了 RD-21～RD-23。
7. gpu 測試的 tag 前綴 `[gx-*]`（`[gc-*]` 已被 `sdl_gpu.shader_content` 用）。
8. 處理器表 version 1 → 2，既有的「`version is not 1`」案改成「`version is not 2`」（只跟著改值，沒有放寬或收緊）。
9. PvP 的 client 帶 `PLUGINS cvtt`、catalog 加 `compress`／`mipmaps` 不在本批（宣告第 1.9 節，PvP 卡）。

## 測試

- `image.*`（`gyo_image_tests`）：`ImageDataTests.cpp`、`MipTests.cpp`、`PngLoaderTests.cpp` 的第 2 版、`Ktx2LoaderTests.cpp`（F1-T1～T4），37 案。
- `cvtt.texture`、`cvtt.texture_tool`（F1-T5）：處理（格式、原樣部署、拒絕、同樣的位元組、BC7 解回來的平均誤差 ≤ 2/255）與工具的命令列。
- `build.assembly`（F1-T6）：契約 v2 的 `--keep`、兩個都寫或都沒寫、keep 進快取、keep 的項和處理過的項並存時部署的 catalog。
- `render.data`（F1-T7）：層的位元組、錯的要求、`Update` 只收一層 RGBA8、BC7 sRGB 取樣成線性、六種格式組合與 BC5 解碼的拒絕（只計一次）。
- `sdl_gpu.texture_compress`（新 ctest，gpu，F1-T8）：手寫的單色 BC7 mode 6 區塊組 16×16、5 層的圖，以 16、8、4、2、1 像素畫出每一層；`Linear` 以 LOD 0.5 畫出兩層的中間值（±2）；BC7 sRGB 的 188 取樣成 128（±1）、同一份區塊的 UNORM 照存；BC5 的 R、G 照存、B 是 0。
- `sdl_gpu.lighting`（F1-T9）：同一張法線圖的 RGBA8 與 BC5 版本受光相同（±2，`[gl-normal-map-bc5]`）；B4 的法線圖案照過、期待值不動。

## 驗證

- 本機（Mac，Clang）：`cpu|shader` 287 個中 285 個過。沒過的兩個是 `gyo_os_tests` 與 `os.wake_fallback`，都卡在「OS wake signal loses no signal sent while the waiter checks its flag」逾時（當時別的會話也在建置，負載 60～106；單獨重跑仍逾時）。本批沒有改 os，記成另一件事，不在本批修。
- **Metal（本機，F1-T10 的 L7）**：`ctest -L gpu` 17/17 過（driver `metal`）。`sdl_gpu.texture_compress` 4 案、29 個斷言全過：Apple Silicon 的 Metal 取樣 BC7、BC5、各層、trilinear 都照預期。`sdl_gpu.lighting` 的 BC5 案與 B4 的法線圖案都過。
- 容器（g++-14）：C1 合併前那段的 L1 第一次（run 46929328124，head `319745d5c`）三平台失敗：`naming.guard` N1（`TextureTool.cpp` 在檔案範圍的 namespace 別名）與 Linux 的警告檢查（測試的 `-Wmissing-field-initializers`、`-Wrange-loop-construct`）。在本機與容器再現後修（`49c0cac9c`），第二次（run 47051702656）三平台過。render 側：`TextureDesc` 多了有預設值的 `levels`，g++-14 對省略有預設值的成員不警告（容器裡以小程式確認）。
- L1（render 側之後，head `e920d6d85`，run 47326055238）：三平台過。Linux 的 gpu（Lavapipe）17/17，`sdl_gpu.texture_compress` 與 `sdl_gpu.lighting` 都過：Lavapipe 取樣 BC7、BC5 照預期，宣告第 1.8 節「Lavapipe 不支援 BC」的停止條件沒有發生。Linux 的 cpu 287/287 過，本機逾時的 os wake signal 測試在 CI 沒有逾時。
- L1（審查的修正之後，head `8115ec0b8`，run 47370075178）：linux-x64、windows-x64 過；macos-arm64 第一次被取消（不是測試失敗），`gh run rerun --failed` 重跑後過。
- 跟上 gyo2（2026-12-05，使用者「叫各卡 merge gyo2 解衝突」）：一般 merge `5c79da6cc`，merge commit `350ffc71a`。衝突 7 個檔，都是機械性的，兩邊都留：`RenderTextures.hpp`（gyo2 拿掉 `Hash.hpp` 改用 `kInSummary`，F1 加 image 的 include）、`Pipeline2d.hpp`、sdl_gpu 測試的 `CMakeLists.txt`、`ShaderTool.cpp` 的檔頭註解（E0 的說明＋契約 version 2 的 `--keep`）、`RenderTests.cpp` 的 include、渲染管線宣告的批次表、render 頁的更新行。RD 編號沒有撞號（E 段用 RD-25、RD-26）。本機 46 個相關 ctest 過；L1 run 47504497027 三平台過。
- `render_mutations.json` 的 `gp-world-no-forget`、`p2-new-life-kept`、`p3-mesh-old-life-kept`、`g3-cull-front-cw`、`mh-status-not-told` 在 gyo2 `5c79da6cc` 上就對不上，不是本批造成的；沒有改。
- 第二次跟上 gyo2（2026-12-05，主會話通知 #420 渲染 D1＋D2、#446 渲染 E2 合進 gyo2 後又衝突）：一般 merge `d42c9b0ef`。衝突 3 個檔，都是兩邊各加：`GPUDevice.cpp` 的 `MakeTexture`（D2 加 sample 數、F1 加層數，兩個參數都留，建圖的呼叫帶 `SDL_GPU_SAMPLECOUNT_1` 與 `desc.levels`）、sdl_gpu 測試的 `CMakeLists.txt`（D 段的 `AntiAliasTests`、`PostProcessTests` 與 F1 的 `TextureCompressTests` 都列，gpu 標籤的清單兩邊的測試都留）、render 頁（更新行把 F1 插在 E0 之後；第 3 節「格式」取 F1、「render target」取 D2 的 sample 數；DI 清單 D 段的 RD-22～RD-24 之後接 F1 的）。**DI 撞號**：D1 已用 RD-24（霧，暫定號），F1 的「壓縮與 mip 的貼圖」改取下一個空號 RD-27（暫定號；render 頁、F 段小宣告第 1.11 節第 6 點、`texture_mutations.json` 的 `guards`、`RenderTests.cpp` 的註解）。本頁上面寫的 RD-24 是當時的號，不改寫。gyo2 上另有 C 段預留的 RD-22（環境）、RD-23（prepass 與 SSAO）和 D 段的 RD-22（MSAA）、RD-23（bloom）同號，不是本批的事，轉主會話。各目錄的突變 find 在 merge 後都還對得上一次（上面 5 個除外）。
- Windows（D3D12）實機的腳本（2026-12-06，主會話要「整理成一支腳本，每條命令都實際跑過」）：`docs/architecture/target/v2/scripts/render_f1_d3d12_check.py`，`prepare`（fetch、detached worktree、`cmake --preset test`、建 `gyo_sdl_gpu_tests`；要網路）與 `run`（`SDL_GPU_DRIVER=direct3d12` 與 SDL 的驗證層，判定 texture compress 4 案與 BC5 法線圖的 lighting 案都過、至少跑了 1 案、沒有 `D3D12 ERROR`；拿掉讀取餘量的對照組與 `sdl_gpu.*` 的 gpu 測試只記錄；收成一個 zip）。在 Mac 上從頭乾跑兩次（`1b53a7443`、`cb7b2d460`），全部命令實際執行、判定 PASS（driver 是 metal）；第一次發現 gpu 參考步驟混進沒建的遊戲測試、判定沒要求案數，已修。D3D12 那幾行與 Windows 專用的命令（`cl` 檢查、`Get-CimInstance`）沒有在 Windows 上跑過。乾跑時有一次沒帶 `--dir`，在 `~/Code/Source` 開了 worktree 並開始建置，已停掉並移除。乾跑的輸出在主 checkout 的 `build/evidence/render-f1-d3d12-dryrun-macos/`。
- **Windows（D3D12）實機第一次**（2026-12-06，使用者以主會話的一鍵 bat 跑，證據在主 checkout 的 `build/evidence/gyo2-render-f1-d3d12/20261206-203435/`）：Windows 11 26300，D3D12 是 NVIDIA GeForce GTX 1060（驅動 32.0.15.8115），SDL 印出「Validation layers enabled」，commit `f19651b56`。prepare 全部成功。
  - 判定 PASS：`sdl_gpu texture compress:*` 4 案、29 個斷言過；BC5 法線圖的 lighting 案過；兩者都沒有 `D3D12 ERROR`。log 有 SDL 自己的「row pitch not aligned to 256 bytes」警告，就是讀取餘量要處理的那條重排路徑，確實走到了。
  - 對照組沒跑：Git for Windows 的 `core.autocrlf` 讓 checkout 變成 CRLF，腳本以 LF 找那一行而找不到。已重現（舊寫法在 CRLF 的檔上找到 0 次），改成兩種行末都找、照原行末寫回（`539ba1aee`）。在 Mac 上從頭乾跑一次（`539ba1aee`，worktree 的 `GPUDevice.cpp` 先轉成 CRLF）：對照組實際改寫、重建、跑了兩案，之後檔案的 SHA-1 與 CRLF 不變；證據在主 checkout 的 `build/evidence/render-f1-d3d12-dryrun-macos-crlf/`。
  - **第 3 條判定（沒有 `D3D12 ERROR`）的靈敏度沒有證明，而且有反證**：gpu 測試裡有 39 次 `CreateGraphicsPipelineState` 回 E_INVALIDARG，驗證層照理會說明原因，但整份 log 沒有任何一行 `D3D12 ERROR`／`D3D12 WARNING`。SDL 只在 `ID3D12InfoQueue1` 拿得到時才把驗證層的訊息轉進自己的 log（`SDL_gpu_d3d12.c:8790-8810`），拿不到就只進 debugger 的輸出。所以這次的 PASS 只證明 D3D12 上的像素正確，不證明沒有越界讀取。
  - gpu 測試 18 個裡 8 個失敗（hdr、msaa、fxaa、fog、bloom、material、lighting、effects），都是 pipeline 建不起來（E_INVALIDARG）。**判讀：不是 F1 造成的。**
    - F1 沒碰 pipeline 的建立；F1 改的 shader 只有 `StandardMaterial.hlsli`（只有 `standard*.frag` 用）。
    - 失敗的 pipeline 包括不用它的：unlit（`[ga-msaa-one-drawn]`、`[gh-unlit-drawn]`）、2D 與 tonemapping 的 pass。
    - include 它的 `standard.frag` 在 D3D12 上建得起來：lighting 11 案過 10 案，包括 F1 的 BC5 案；失敗的那一案是 Hdr picture。
    - 失敗的共同點：每一案都畫進相機的 picture（中間畫面）或 Hdr（Rgba16Float）的 picture，以及其上的 pass。不畫進 picture 的（pass2d、pass3d、targets、phases、shadow、game_shader、texture_compress）都過。
    - 讀程式排除了兩個常見的 D3D12 限定原因：全畫面 pass 的輸入與輸出結構兩邊相同；blend 的 alpha factor 沒有用 `*_COLOR`。原因要驗證層的訊息才能確定，沒有再查（時間盒）。這是 A4、B1、D、E 的路徑從沒在 D3D12 跑過，轉主會話另開卡。
- **Windows（D3D12）對照組**（2026-12-06，Windows 上的 D3D12 會話跑、主會話轉）：`D:\gyo-f1\wt` 切到 `2a903f8f0`，用含 `539ba1aee` 的腳本；exe 經那個會話自寫的 Win32 debugger 啟動（Python ctypes 接 OutputDebugString），因為 SDL 經 `ID3D12InfoQueue1` 的轉送在這台沒生效（原因未確認）。
  - 拿掉讀取餘量時 main 與 bc5 都過；驗證層的訊息和有餘量時完全一樣（每案 #538 `ClearDepthStencilView` 的資源狀態錯誤 5 次，加一則 clear value 的 WARNING），**沒有越界讀取的報告**。GPU-based validation 沒開，所以這只是「沒看到」，不證明「沒有越界」。讀取餘量照舊留著（依據是 SDL 原始碼的讀法，`SDL_gpu_d3d12.c:5992-5998`）。
  - 有了 debugger 的輸出之後，有餘量的那一次也有 `D3D12 ERROR`（#538）。所以腳本的第 3 條判定如果真的收得到訊息，在這台會判 FAIL；原因是 `sdl_gpu` 清深度時的資源狀態，不是 F1 的上傳。轉 D3D12 卡。
  - 證據在使用者的 Windows 機器 `D:\gyo-f1\render-f1-d3d12-20261206-231528`，副本在 Windows 會話工作樹的 `build\evidence\pr419-control`，本機沒有。
  - 8 個 gpu 失敗的原因已在實機確認：#660，VS 與 PS 的 signature 裡 `SV_Position` 的暫存器不一致（`fullscreen.vert` 對 `copy`、`tonemapping`、`fxaa`），和上面「不是 F1 造成的」判讀一致。上面寫「全畫面 pass 的輸入與輸出結構兩邊相同」只排除了結構不同，沒有排除編譯後暫存器的配置不同，那一條判斷不完整。由 D3D12 卡（Windows 主導）修。
- **暫停與恢復**：使用者 2026-12-06 決定 #419 先不合併（「處理完再說，這個先不急。」），這段時間沒有 merge、沒有重跑 L1。2026-12-08 恢復（「恢復。」，主會話轉）：D3D12 卡的 #455（#660 的 signature 暫存器、#538 的清深度資源狀態）與 #456（突變 expect）已合進 gyo2。
- 第三次跟上 gyo2（2026-12-08）：一般 merge `ae5121e5d`，merge commit `093d1411d`。
  - 衝突只有 sdl_gpu 測試的 `CMakeLists.txt` 一處，兩邊各加一個測試檔：#455 的 `LinkageTests.cpp` 與 F1 的 `TextureCompressTests.cpp` 都留。
  - 兩邊都改過、git 自動合併的：`GPUDevice.cpp`（F1 改的是格式對應、取樣器、`MakeTexture` 與逐層上傳，約第 90～1370 行；#455 改的是 pipeline 的建立與 cube 點光影子的 fallback，約第 1685～1760、2523 行之後，沒有重疊）、`ShaderTool.cpp`（F1 只改檔頭註解與 `--keep` 的參數；#455 加 DXIL signature 的還原）。
  - 本機（Metal）：建置過；`ctest -L 'cpu|shader'` 298/298、`ctest -L gpu -R '^(sdl_gpu|render|image)'` 18/18。
  - L1 run 48010235557（`5367c27d6`，手動 dispatch）：linux-x64、windows-x64、macos-arm64、CI gate 都 success。
- **實機腳本跟著 #455 改（`9f74d2f33`）**：第 3 條判定改用 #455 的 `sdl_gpu_d3d12_capture.py`（debugger 接 OutputDebugString；SDL 經 `ID3D12InfoQueue1` 的轉送在使用者的機器沒生效，上面第一次實機的反證就是這個）。
  - 判定：capture 自己判得成（陽性對照 #821 收得到、沒有漏收），且 `sdl_gpu.texture_compress` 與 `sdl_gpu.lighting` 兩列都是 exit 0、有跑到案、`D3D12 ERROR` 0、#660 0。
  - 對照組（拿掉讀取餘量）也跑一次 capture，只記 F1 兩列的 `D3D12 ERROR` 數，不判定。gpu 標籤的記錄在 Windows 改成 capture 對全部 sdl_gpu gpu 測試的結論；其他平台照舊用 ctest。
  - 注意：capture 的 #821 是整次跑的陽性對照；某一列沒有自己的 #821 時，那一列的「ERROR 0」只靠同一次跑裡別的測試收得到訊息。寫的時候不確定 `texture_compress` 有沒有自己的 #821；下面的實機結果是有（1 次），`lighting` 有 25 次。
  - 讀 capture summary 的解析與判定，用照 capture 自己的格式字串造的 8 份 summary 試過（PASS、NOT JUDGED、缺列、exit 非 0、沒跑到案、ERROR、#660、沒有 verdict），都判對。capture 只能在 Windows 跑，我沒有在 Windows 跑過新的腳本。
  - 使用者的 bat（`GYO-Engine-rederive/build/windows-f1-check/run_f1_d3d12_check.bat`，不在 GYO-Engine 主 checkout）不用改：它用 `git show FETCH_HEAD:` 取分支上的腳本，`src` 已在就跳過 clone，所以會跑到新的 head。
  - Mac 上從頭乾跑新腳本（`5367c27d6`，非 Windows 的路徑）：prepare 與 run 都 exit 0，判定 PASS，第 3 條印「not run (the capture is Windows only)」，對照組改寫、重建、跑兩案後還原，gpu 18/18；證據在主 checkout 的 `build/evidence/render-f1-d3d12-dryrun-macos-5367c27d6/`。
- **Windows（D3D12）實機第三次**（2026-12-08，使用者雙擊 bat，主會話轉；證據在主 checkout 的 `build/evidence/gyo2-render-f1-d3d12/20261208-165145/`）：commit `5367c27d6`，Windows 11 26300，SDL 印出「Validation layers enabled」。
  - 用的 GPU：SDL 的 log 寫 `D3D12 Adapter: NVIDIA GeForce GTX 1060`（驅動 32.0.15.8115），和前兩次同一張。`system.txt` 列出三個顯示配接器（Intel UHD Graphics 630、一個虛擬顯示器、GTX 1060），第一個是 Intel，但測試跑的不是它。
  - 判定 PASS：main 4 案 29 個斷言過、bc5 1 案 5 個斷言過；第 3 條 clean（F1 兩列乾淨，capture PASS）。SDL 的「row pitch not aligned to 256」警告 20 次，重排路徑走到了。
  - capture：件數對得上（debug string 519、寫下 519、漏收 0）；18 個 gpu 測試全過；驗證層訊息 382 則，`D3D12 ERROR` 0、#660 0、#821 188。`texture_compress` 一列有自己的 #821（1 次），`lighting` 25 次；沒有自己 #821 的是 `frames`、`budget`，不是 F1 的列。#455 修好後，第一次實機的 8 個 gpu 失敗都過了，#538 的 ERROR 也沒了。
  - 對照組（拿掉讀取餘量）：main、bc5 都過，capture PASS，F1 兩列 `D3D12 ERROR` 0，整份 capture 和有餘量時的計數完全一樣；原始碼還原，重建 exit 0。**仍然沒有越界讀取的報告。** GPU-based validation 沒開，驗證層只查 API 的用法，不查 GPU 實際讀到哪裡；所以這不能當作「沒有越界」的證明。讀取餘量照舊留著（依據是 SDL 的原始碼，`SDL_gpu_d3d12.c:5992-5998`）。

## 合併前審查（2026-12-05）

主會話轉使用者的「排渲染 D、F 的審查」。兩個子 agent 只讀：設計審查（Opus／high，交宣告第 1 節、各頁 DI、AGENTS §1、F1 自己 commit 的 diff）、純淨 Code Review（`pure-code-reviewer`，Fable／high，只給 `3d35499ab..e920d6d85` 與 F1 的程式和測試檔清單）。兩邊都沒有 blocker：設計審查 should 2、nit 5；純淨審查 should 18、nit 8（其中 S14～S18、N6、N8 是合併進來的 B、C、E 段的程式，不在本批）。

**修的**（commit 見下一段）：

| 來源 | 內容 | 怎麼修 |
|---|---|---|
| 設計 1 | SDL 3.4.0 的 D3D12 上傳，在列沒有對齊 256 位元組時，每一列從列頭讀對齊後的長度，區塊格式也照像素列數讀（`SDL_gpu_d3d12.c:5992-5998`），可能讀出 transfer buffer 外 | adapter 算每個貼圖複製讀得到的地方（`D3d12UploadReach`），transfer buffer 至少大到那裡；RGBA8 的小貼圖原本也有同樣的問題，一起蓋到 |
| 設計 2、純淨 S6 | 「區塊格式的第 0 層是整塊」只在 KTX2 規則與處理器裡；D3D12 不建非整塊的壓縮貼圖 | 寫進 IM-2 與 RD-11；`ImageData` 多層建構子、`RenderTextures::Create` 當 Programmer Error；突變 `tx-block-part-image`、`tx-render-part-blocks` |
| 設計 3 | 法線圖的 `Sample` 在逐像素的分支裡（有 mip 後取樣的層靠導數） | 分支外取樣（沒有法線圖的材質綁白貼圖），分支裡只用結果 |
| 設計 7、純淨 S4 | render 與 image 的層公式各一份 | render 的三個函式呼叫 image 的 |
| 純淨 S6 | 預設建構的空 `ImageData` 的 `Level(0)` 越界 | 和 `Pixels()` 同一條：空的回空 |
| 純淨 N1 | `max_lod` 的裸數字 | 具名常數 `kNoLodClamp` |
| 設計 4、5、6 | 偏離表的記憶體只寫留下的量；cvtt 頁「不讀來源」；RD-24 沒寫作者持有的圖會再判 | 文件照實改 |

**不修的**：

| 來源 | 理由 |
|---|---|
| 純淨 S1（`ImageKey::format` 用五值表二值） | 值來自公開的材質資料 `MaterialTexture::format`；縮成二值是改資料格式，超出 F1。作者填了 BC 格式只會多一張同樣的貼圖。記成後續 |
| 純淨 S2（render 不看色彩空間） | IM-2：色彩空間只是標籤；RD-24：照存或解碼由用的那一方選（宣告第 1 節） |
| 純淨 S3（`Refused`／`LastRefusal` 沒有產品讀者） | 宣告第 1.11 節第 7 點選的形狀，和既有的計數一樣交給讀的一方；`TextureFormatOf` 目前只有一種拒絕 |
| 純淨 S5（格式的性質用 `==` 串） | 兩三個成員的述詞；新格式要加進 `SDLTextureFormat` 的 switch，會被編譯器提醒 |
| 純淨 S7（`PngSettings::compress` 只有處理器用） | 宣告第 1.3 節第 3 點：catalog 項目的 settings 是處理器與 loader 共讀的；不帶處理器的產品原樣部署 PNG，它的 settings 一定要是 `PngLoader` 收的 |
| 純淨 S8（cvtt 的單位登記 `Ktx2Loader`） | 宣告第 1.11 節第 3 點；設計審查認為先例成立（`sdl_audio` 登記 `WavLoader`） |
| 純淨 S9（mip 的顏色沒有以 alpha 加權等） | straight alpha 照舊、邊緣色暈是 RC-F1-5；法線圖的算法照 IM 第 7 節 |
| 純淨 S10（KTX2 讀寫各寫 offset） | 讀與寫都對著獨立腳本逐位元組寫的範例檔測（F1-T4）；設計審查逐欄核過 |
| 純淨 S11-1（寬高先算後查上限） | 規則照宣告的先後；設計審查確認 TooLarge 在配置記憶體之前，沒有實害 |
| 純淨 S11-2（工具不以 256 MiB 自查） | 產品可照 type、format 改上限（`AssetStore.cpp:831`），工具不知道；用預設值擋等於替作者釘死 |
| 純淨 S12（cvtt 的品質與格式寫死） | 預設方便；處理器是 Plugin，要別的編碼政策換處理器即可。之後有需要再加鍵 |
| 純淨 S13（`Processed` 的 `kept` 冗餘、required 回 keep 不查） | 冗餘只在兩個建構處；處理器自己判定要不要處理，不加防處理器誤用的檢查（AGENTS §3） |
| 純淨 S17 的 F1 部分、N2～N5、N7 | 風格或測試的整理，不改行為；N7 的三個讀者是宣告第 1.11 節第 1 點 |
| 純淨 S14～S16、S17 的 `RecordMeshes`、S18、N6、N8 | 合併進來的 B、C、E 段的程式，不在本批；轉主會話 |

**還沒驗的**：D3D12（Windows）沒有在 CI 跑 gpu，`sdl_gpu.texture_compress` 從沒在 D3D12 上跑過。上面的讀取餘量靠讀 SDL 原始碼確認。PvP 的 client 帶 cvtt 之前（宣告第 1.9 節），要在 Windows 實機跑一次。

## 突變

- 新的：`tests/common/image/texture_mutations.json` 20 個（image 13、render 7）、`plugins/cvtt/tests/mutations.json` 5 個、`tests/common/assembly/mutations.json` 3 個，共 28 個（門檻 30）。
  - image 13/13、cvtt 5/5、assembly 的新 3 個在 22/22 裡。
  - assembly 第一輪存活 1 個（`ap-keep-entry-rewritten`）：只有 keep 的 catalog 照原樣複製，測試分不出；補「keep 的項和處理過的項並存」一案後被殺。
  - render 7 個：第一輪 6/7，`tx-render-bc7-srgb-swapped` 是 wrong_failure——測試把 `const char*` 的 tag 交給 doctest 的 `CAPTURE`／`CHECK_MESSAGE`，印成「1」，expect 對不上。改成 `std::string` 後 2/2（連同用同一案的 `tx-render-bc5-decoded-drawn`）。gpu 的 4 個（`tx-render-level0-only`、`-max-lod-unset`、`-mipmap-nearest`、`-normal-file-z`）在本機 Metal 被殺。
- 既有的（D184）：find 落在本批改動處的照新程式改字（守的性質不變）：`im-colorspace-dropped`、`im-unknown-member-accepted`、`im-size-unchecked`、`ap-copy-dropped`、`ap-source-deployed`、`ap-p4-unchecked`、`tm-srgb-sampled-as-bytes`、`gp-update-ignored`、`p2-filter-ignored`。image 19/19、assembly 22/22。render 那一段的重跑：find 改字的 3 個與 find 落在改動行上的 `gt-srgb-as-unorm`（BC 格式加在同一個 switch），4/4 killed（`gt-srgb-as-unorm` 在本機 Metal）。
- `docs/architecture/target/v2/scripts/render_mutations.json` 的 `p2-new-life-kept`、`g3-cull-front-cw` 在 origin/gyo2 上就已對不上（B3、C1 改過那幾行），不是本批造成的；沒有改。
- 合併前審查後的修正（2026-12-05）：新的 2 個（`tx-block-part-image`、`tx-render-part-blocks`），共 30 個（門檻 30）。D184 的重跑 16 個全 killed：新的 2 個；find 或 replace 跟著改字的 3 個（`gp-update-ignored`：update 的 push 拆成先取 offset；`tx-render-max-lod-unset`：具名常數；`tx-render-normal-file-z` 的 replace：取樣移到分支外）；find 落在改動處或殺它的測試被改的 `tx-level-bytes-as-rgba8`、`tx-block-no-ceil`、`tx-pixels-last-level`、`tx-mip-count-short`、`tx-render-level0-only`、`tx-render-mipmap-nearest`、`im-size-unchecked`、`gp-release-kept`、`sm-normal-without-map`、`sm-flip-y-ignored`、`vx-tangent-sign`（gpu 的在本機 Metal）。D3D12 的讀取餘量沒有突變：CI 沒有 D3D12，改了也沒有測試分得出來。
- 修正後本機：`image`、`render`、`cvtt`、`build.assembly`、`naming`、`sdl_gpu` 共 36 個 ctest 全過（含 Metal 的 gpu 13 個）。
- 合併前的 D184 重跑（2026-12-06，第二次 merge gyo2 後的 `f87c82cb6`；L1 run 47528976084 綠了之後在背景跑）：範圍照 D184 條文，是這條線改過的檔案（`git diff origin/gyo2...HEAD`）上既有的突變，不是全部 catalog（上一版這行寫「全部的 catalog」是寫錯）。21 個 catalog 共 272 個（find 對不上的 `p2-new-life-kept`、`g3-cull-front-cw` 不跑），268 個 killed，4 個 wrong_failure：
  - `cv-whole-blocks-unchecked`（本批）：審查後加的 IM-2 整塊斷言讓拿掉處理器的檢查後，工具在 `ImageData` 的建構子 abort，到不了 `NotWholeBlocks` 的斷言；審查後的重跑漏了它（改的是 `ImageData.cpp`，cvtt 的測試依賴它）。守的性質不變（處理器不能放過非整塊的第 0 層，放過就失敗），只把 IM-2 斷言的訊息加進 expect、`what` 註明原因；重跑 cvtt 5/5 killed。
  - `ga-pipeline-key-no-samples`（D2）、`rv-array-plane-bound`、`rv-array-as-plane-texture`（C 段）：本機 Metal 的 API 驗證層在測試自己的斷言之前 abort（sample 數不符、Texture2D 與 Texture2DArray 綁錯），輸出沒有 expect 的 `[ga-msaa-…]`、`[gs-array-…]` 標籤（那是 Lavapipe 上的輸出）。F1 沒改那幾行，不是本批造成的；沒有在 gyo2 上單獨重跑確認，轉主會話。
  - log 在主 checkout 的 `build/evidence/render-f1-d184-f87c82cb6/`。
- 第三次 merge 後的 D184（2026-12-08，`093d1411d`）：範圍是 F1 自己的 30 個，加上 find 落在這次 merge 帶進來的行上的 13 個（`GPUDevice.cpp`、`ShaderTool.cpp` 兩邊都改過）。選法：catalog 裡 `ae5121e5d` 沒有的 id，或 find 的任一行出現在 `git diff 174327fdc 093d1411d` 這兩個檔的新增行裡。沒有 find 對不上的。
  - 本機（Metal）跑得到的 32 個全 killed：image 與 render 的 22/22、cvtt 5/5、assembly 3/3、`g3-viewport-ignored`、`tm-unmapped-recorded`。
  - #455 的 `sdl_mutations.json` 11 個（`d3d12-*`）只在 win32 跑，本機跳過；它們是 #455 自己的突變，在 #455 的 Windows 上跑過，這裡沒有跑。
  - log 和選法腳本在主 checkout 的 `build/evidence/render-f1-d184-093d1411d/`。
