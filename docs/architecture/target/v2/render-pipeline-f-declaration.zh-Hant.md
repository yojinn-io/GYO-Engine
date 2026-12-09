# 渲染管線 F 段「效能」小宣告（`v8-arch-gyo2-render-f`）

2026-12-02。Owner：渲染管線 F 段的任務卡（GYO2 主會話開）。**狀態：F1 已合併（#419）。F2 已實作、合併前核准待交（2026-12-09，PR #467，head `0aa480b6c`：L1 三平台 success，run 48249538439；突變 25/25；設計審查與純淨 Code Review 已處理。第 2.11 節是實作時的調整，第 12 點是既有判定的改動，第 13 點是審查後的修正；交使用者決定的見 dev_log〈沒改、交合併前核准的〉）。小宣告修訂 1（2026-12-03）。第 4 節的四題已定（HANDOFF `v8-arch-gyo2-render-f-q`）：Q-F1-1 A、Q-F1-2 A、Q-F2-1 B、Q-F2-2 A。**

總宣告是 [render-pipeline-declaration.zh-Hant.md](render-pipeline-declaration.zh-Hant.md)（下稱「總宣告」）；本頁是它第 5 節 F1、F2 兩批的小宣告。C、D、E 三段同時另有卡在寫，為了不和它們搶總宣告的節號，F 段開分頁（總宣告第 5 節的 F1、F2 兩行指到這裡）。用詞、前提標記（〔Engine〕〔作者〕）、查證等級（〔源〕〔文〕〔知〕）、「卡片判」照總宣告開頭。

**開卡**：使用者 2026-12-02 在主會話說「先把能排的機制層排上去，這些都是要做了。」渲染管線線的範圍是 11-25 的「全部要做」（HANDOFF `v8-arch-gyo2-render-pipeline-scope`）。Opus／high（上段：壓縮貼圖的契約、工具的輸出格式、`VisibilityRange` 的語意）。

**讀的版本**：gyo2 `d522b479`（A、B 段已合併）；Bevy `6a911653f`；Godot `94fc09c`（含 `thirdparty/`）；SDL 3.4.0（主 checkout 的建置目錄裡抓下來的 `_deps/sdl3-src`）；Lavapipe：`gyo-linux-toolchain:l1-20261112` 映像裡的 Mesa 25.2.8（經 `docker --context gyo-linux`，第 0 節）。

**已定、這兩批要對進去的**：總宣告第 7 節的貼圖壓縮格式（PNG 交件；打包時轉成 KTX2＋預先算好的 mip：`_D`、`_E` → BC7 sRGB、`_ORM` → BC7 linear、`_N` → BC5；沒經工具的 PNG 照樣能讀、執行時產 mip）與法線圖的 OpenGL 慣例；第 3 節最後兩列（壓縮照 Godot 的「匯入時轉」、LOD 漸變照 Bevy 的 dither）；第 4.2 節（工具只經資料形式交接、Game 沒有工具也能跑）；#399 asset 處理（`v8-arch-gyo2-asset-processing`：catalog 的 `path` 指來源、部署處理過的檔到同一個相對路徑、處理器由擁有那種格式的單位登記；asset 頁第 10 節）；B1 的材質機制（RD-16：variant 以目標的顏色空間選、離線編好）、B2 的 `ShaderData`（RD-19、RD-20）、B4 的 `StandardMaterial`（RD-18）；大地圖 S2 的 `VisibilityRange`（render 頁第 8.6 節、VS-1～VS-3）與 S7 延後（大地圖宣告第 5.2.2 節）。

## 0. 兩批共通

### 0.1 現況（程式，F 段前）

| 項目 | 現況 | 程式位置 |
|---|---|---|
| 圖片的排法 | 只有 RGBA8 一種、一層（IM-2）；色彩空間是標籤 | `engine/modules/image/include/engine/image/ImageData.hpp:12-25,49-55`；[image 頁](image.zh-Hant.md)第 2 節 |
| 圖片的 loader | 只有 `PngLoader`（`image`／`png` 第 1 版），settings 只收 `colorSpace`、其他成員拒收 | `PngLoader.hpp:58-89`；image 頁第 3 節 |
| GPU 貼圖 | `TextureFormat` 只有 `Rgba8Unorm`、`Rgba8UnormSrgb`；`TextureDesc` 沒有 mip 數；`TextureCreate` 的像素是寬×高×4 | `engine/modules/render/include/engine/render/RenderTextures.hpp:41-52,91-100,136-141` |
| 後端建貼圖 | 一律 1 層（`num_levels = 1`）；格式支援只在 `MakeTexture` 一處查 | `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:728-747` |
| sampler | `mipmap_mode = NEAREST`，`max_lod` 沒設（零初始化＝0：就算有 mip 也只取第 0 層） | `GPUDevice.cpp:286-295`；`SDL_gpu.h:1615-1616` |
| 圖→貼圖 | `RenderImages::Use` 以（圖、filter、取樣格式）為鍵建貼圖，`TextureDesc{w, h, filter, format}`、`Pixels()` 整份複製 | `engine/modules/render/src/Pipeline2d.cpp:53-85`；`Pipeline2d.hpp:93-150` |
| 法線圖 | `StandardMaterial` 讀 `_N` 的 RGB 三個通道 | `engine/modules/render/shaders/StandardMaterial.hlsli:38-49` |
| 處理器的登記 | 只有 `sdl_gpu.shader`（`shader`／`hlsl`）；render 呼叫 `gyo_require_content_processor(TYPE shader FROM hlsl)` | `plugins/sdl_gpu/CMakeLists.txt:129-134`；`engine/modules/render/CMakeLists.txt:38`；`build/cmake/GyoContent.cmake:14-52` |
| `VisibilityRange` | 照 Bevy 的形狀；margin 裡兩個 LOD 都畫（註解寫「漸變要 shader，屬渲染管線線」） | `engine/modules/render/include/engine/render/Drawables.hpp:337-369`（註解 `:361-364`） |
| 可見性的決定 | `CheckVisibility`（來源 World、`PostUpdate`）每台 3D 相機寫 `CulledEntities`；距離＝相機位置到實體位置（`useAabb` 時盒心） | `engine/modules/visibility/src/VisibilityModule.cpp:25-70`、`src/Visibility.cpp:28-44` |
| 實例資料 | `Instance3D{world, color}`，68 bytes | `RenderCommands.hpp:162-169`；`ShaderAbi.hpp:78-89` |
| 3D 的 vertex／fragment ABI | `Mesh3DVertex`、`Mesh3DVarying`（新的值放最後） | `engine/modules/render/shaders/Mesh3D.hlsli:17-50`；`mesh3d.vert.hlsl`；`depth.vert.hlsl`、`depth.frag.hlsl`（空的） |

### 0.2 查到的事（SDL、Lavapipe）

- **〔源〕Lavapipe 支援 BC**：`docker --context gyo-linux run --rm --network none gyo-linux-toolchain:l1-20261112 vulkaninfo` 印出 `deviceName = llvmpipe (LLVM 20.1.2, 256 bits)`、`driverInfo = Mesa 25.2.8-0ubuntu0.24.04.4`、`textureCompressionBC = true`（2026-12-02，容器 `gyo-render-f-vkinfo`，`--rm`、沒有 mount）。Vulkan 規定這個 feature 為真時 BC1～BC7 都可取樣、可過濾。**CI**（`.github/workflows/cross-platform.yml:29,192`，`ubuntu-24.04` 的 apt、同一個 Ubuntu 版本）〔未確認〕：沒有讀 CI 的 `vulkan-info.log`（它只印 `--summary`）；F1 的第一個 L1 先看它，不支援就停下（第 1.8 節）。所以總宣告第 5.1 節 F1 的「Lavapipe 不支援 BC 時要另寫怎麼在 CI 驗」不觸發：BC 的路在 CI 上驗得到。
- **〔源〕Metal**：SDL 對 BC 格式回 `[device supportsBCTextureCompression]`（`src/gpu/metal/SDL_gpu_metal.m:4215-4227`）；Apple Silicon 的 Mac 支援〔知〕，本機 Metal 實跑時確認。D3D12 規定 BC1～BC7 都要支援〔知〕。
- **〔源〕SDL_GPU 的 mip**：`SDL_GPUTextureCreateInfo::num_levels`（`SDL_gpu.h:1777`）；上傳以 `SDL_GPUTextureRegion::mip_level` 逐層（`:1489`）、`SDL_GPUTextureTransferInfo::pixels_per_row`（`:1412-1418`）；sampler 的 `min_lod`／`max_lod`（`:1615-1616`）；`SDL_GenerateMipmapsForGPUTexture`（`:3998-4009`）。
- **〔源〕SDL_GPU 沒有 specialization constant**：`SDL_GPUShaderCreateInfo` 只有 code、entrypoint、format、stage 與資源數（`GPUDevice.cpp:268-277` 填的就是全部），所以「同一個 shader 開一個開關」只能是另一個編好的 shader（第 2 節 Q-F2-2）。
- **〔源〕SDL_GPU 的 vertex storage buffer**：vertex shader 的 `(t[n], space0)` 依序是取樣貼圖、storage 貼圖、storage buffer（`SDL_gpu.h:2688-2689`），以 `SDL_BindGPUVertexStorageBuffers` 綁（`:3415`）。三個後端都有，F2 的 range 表放這裡（第 2.3 節第 3 點）。

### 0.3 驗證環境

- 驗收主要看 CI 的 L1 三平台（`ci-is-primary-standard`）：cpu 測試三平台跑；gpu 測試在 Linux 的 Lavapipe 跑（`ctest -L gpu`）；Windows、macOS 只建置 gpu 測試。
- 本機：Mac 的 Metal 跑一次 F1 的 gpu 測試（BC 在 Apple Silicon 上的實況，CI 沒有）；Linux 只經 `docker --context gyo-linux`，映像用 `gyo-linux-toolchain:l1-20261112`，不 bind mount、不 `--privileged`、不用 host 的 network／pid、不掛 docker.sock；資料只放名字以 `gyo-render-f-` 開頭的 named volume；磁碟與資源在容器裡當場查。宣告段沒有跑重的東西（只跑了上面一次 `vulkaninfo`）。

## 1. F1 小宣告：mip 與貼圖壓縮（`v8-arch-gyo2-render-f1`）

上段（資料形式：壓縮貼圖的契約、處理器的輸出格式；公開介面：`ImageData`、`TextureDesc`／`TextureFormat`）。實作者／審查者／驗證者 Opus／high、Opus／high、Opus。前置 A1（已合併）。

### 1.1 別家（原始碼）

- **〔源〕Bevy**：
  - 離線壓縮是 asset processor 的一個 saver：`CompressedImageSaver`（`bevy_image/src/compressed_image_saver/mod.rs:112`），每張圖的設定 `CompressedImageSaverSettings{is_normal_map, input_alpha_mode, output_alpha_mode, generate_mipmaps}`（`:150-180`，預設 `generate_mipmaps = true`、輸出 **premultiplied** alpha）；法線圖必須是 linear，否則錯誤（`:136-140`）。
  - 現行的後端是 ctt：容器 **KTX2＋zstd**（`ctt.rs:88-91`）、mip 由處理器產（顏色 Lanczos3、法線 Triangle，`:96-102`）、輸出 loader 的 settings 是 `format: Ktx2`＋`is_srgb`（`:114-118`）。格式：法線圖 → `BC5_UNORM`（`ctt_helpers.rs:75-91`），其餘依通道數（RGBA → BC7）。
  - KTX2 loader 處理 zlib、zstd、BasisLZ 的 supercompression（`bevy_image/src/ktx2.rs:51-80`）；裝置支援哪些壓縮格式由 render device 回報（`CompressedImageFormats`，`image.rs:2404,2431`），不支援時載入失敗。
  - 執行時產 mip 是另一個機制：`MipGenerationJobs`（GPU 的 single-pass downsampling，作者把圖加進清單，`bevy_core_pipeline/src/mip_generation/mod.rs:1-10,223-257`）。
  - 兩通道法線圖：材質旗標 `TWO_COMPONENT_NORMAL_MAP` 照法線圖的貼圖格式（BC5、RG8 等）設（`bevy_pbr/src/pbr_material.rs:1185-1193`），shader 這時才從 xy 重建 z（`pbr_functions.wesl:189-193`）。
  - 每個 asset 自己選要不要處理：meta 的 `AssetAction::Load`／`Process`／`Ignore`（`bevy_asset/src/meta.rs:70-86`）。
- **〔源〕Godot**：
  - 匯入時轉：3D 用到的圖轉 VRAM 壓縮，桌面是 S3TC／BPTC（`editor/import/resource_importer_texture.cpp:125-145`）；`compress/normal_map`、`mipmaps/generate`（3D 預設開）是每張圖的匯入選項（`:276-277`）。
  - 編碼器：BPTC（BC7）＝cvtt（`modules/cvtt/register_types.cpp:40`）；BC1～BC5＝etcpak（`modules/etcpak/register_types.cpp:44`，BC5 在 `image_compress_etcpak.cpp:290`）；GPU 不支援壓縮格式時用 bcdec 在 CPU 解回來（`core/io/image.cpp:3034`）。
  - mip：CPU 上 2×2 平均（照 bytes 平均、不轉線性），法線圖再正規化（`core/io/image.cpp:1992-2055`）。
  - 法線圖**一律**只取 xy、重建 z（`servers/rendering/renderer_rd/shaders/forward_clustered/scene_forward_clustered.glsl:1442`，註解：「always ignore Z, as it can be RG packed」）。
  - 每個檔可以選「不匯入、原樣匯出」：importer `keep`（`editor/file_system/editor_file_system.cpp:665`、`editor/export/editor_export_platform.cpp:1552`）。
- **〔源〕第三方編碼器（本機只有 Godot `thirdparty/` 的拷貝）**：cvtt（Convection Texture Tools，MIT，upstream `elasota/ConvectionKernels` `350416da`，`godot/thirdparty/README.md:141-150`）有 `EncodeBC5U`、`EncodeBC7`、`DecodeBC7`、`EncodeBC6HU`（`thirdparty/cvtt/ConvectionKernels.h:247-276`）；bcdec（MIT 或 Unlicense，`thirdparty/misc/bcdec.h`，`README.md:830-833`）；libktx 4.4.2（Apache-2.0，`README.md:585-588`）；etcpak 2.1（BSD-3，`README.md:265-270`）；basis_universal（`README.md:77-80`）。

### 1.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| 壓縮格式與 mip 層進 GPU（格式對應、逐層上傳、sampler 取 mip、裝置不支援時怎麼辦） | **〔Engine〕** | 作者伸不進 `sdl_gpu`（RD-1）；格式支援只有後端查得到 |
| 「處理過的圖」的資料形式（KTX2 的哪些欄位、哪些格式）與它的 loader | **〔Engine〕**（image Module：擁有 `image` 型別，AS-2） | 工具與 Game 只經資料形式交接（AGENTS §1.7）；Game 沒有工具也要能讀未壓縮的 PNG |
| PNG → 壓縮＋mip 的轉檔 | **〔作者〕的工具**（處理器）；機制由 #399 給 | 外部編碼器只能在 adapter 或工具 Plugin（AGENTS §1.4）；Engine 不承擔工具職能 |
| 每張圖要不要壓縮、是不是法線圖、要不要 mip | **〔作者〕**（catalog 項目的 `settings`） | 遊戲的資料；登記日後由工具接手（#399 的使用者原話） |
| 法線圖從 xy 重建 z | **〔Engine〕**（內建的 `StandardMaterial`）；遊戲 shader 自己決定 | RP-1：內建材質是預設規則 |

### 1.3 設計（第 4 節已定：Q-F1-1 A、Q-F1-2 A；其他是卡片判）

**例子**：PvP 的牆貼圖 `textures/wall_D.png`（1024×1024）、`wall_N.png`、`wall_ORM.png`。catalog 三項：

```json
{"id": "object_fps_pvp.wall.d", "type": "image", "path": "textures/wall_D.png", "settings": {"compress": true, "mipmaps": true}}
{"id": "object_fps_pvp.wall.n", "type": "image", "path": "textures/wall_N.png", "settings": {"colorSpace": "linear", "normalMap": true, "compress": true, "mipmaps": true}}
{"id": "object_fps_pvp.wall.orm", "type": "image", "path": "textures/wall_ORM.png", "settings": {"colorSpace": "linear", "compress": true, "mipmaps": true}}
```

Client 帶 `cvtt` Plugin：建置時組裝把三張交給 `cvtt.texture` 處理器，部署的是同一路徑的 KTX2（`format: ktx2`）：BC7 sRGB、BC5、BC7 linear，各 11 層。UI 的圖（`settings` 沒寫 `compress`、`mipmaps`）處理器回「原樣部署」，照舊是 PNG。不帶 `cvtt` 的產品（例：Object_Connect）三張照原樣部署成 PNG，`PngLoader` 讀，`mipmaps: true` 讓它在 worker 執行緒上產 mip。材質照舊以 id 指圖；畫面不變，只是貼圖小了、遠處不閃。

1. **`ImageData` 帶格式與 mip 層**（Q-F1-1 A；RC-IM2 觸發）：
   - `ImageFormat{Rgba8, Bc7, Bc5}`（存的方式：Bevy 的 `TextureFormat` 的這三種）；`ImageData(width, height, colorSpace, format, levels)`，`levels` 是每一層的位元組（第 0 層最大，照 Bevy 的 mip-major）。既有的 `ImageData(width, height, colorSpace, pixels)` 照留＝`Rgba8`、一層。
   - 新的讀法：`Format()`、`LevelCount()`、`Level(i)`；`Pixels()` 照舊＝第 0 層的位元組（既有的讀者不改）。每層的大小照格式算（RGBA8：寬×高×4；BC：`ceil(寬/4)×ceil(高/4)×16`，寬高每層 `max(1, >> i)`），對不上是 Programmer Error（同現在的 `pixels` 長度）。
   - 色彩空間照舊是標籤；BC5 只能是 `Linear`（兩個通道的資料）。
   - 只吃 RGBA8 一層的讀者（`boot_logo` 的 `BootLogoModule.cpp:80`、Object_Connect 的 `Drawing.cpp:162`、`voxel_map_editor` 的 `GoxImport.cpp:138`）：它們的圖都是自己 catalog 的 PNG，所以照舊；各加一行「不是 `Rgba8` 一層就當作圖不能用」，走它們現有的「圖不能用」那條路（不加新的錯誤碼）。
2. **mip 的產生是 image Module 的一個純函式**：`GenerateMips(const ImageData&, MipOptions{normalMap})` → 帶滿 mip 鏈的 `Rgba8` 圖（層數＝`floor(log2(max(w, h))) + 1`；每層 `max(1, >> 1)`）。2×2 平均：`Srgb` 的圖先解碼成線性再平均、再編碼（Godot 照 bytes 平均；照 bytes 平均會讓遠處變暗）；`Linear` 照值平均；`normalMap` 平均後再正規化（Godot 的 `renormalize`）。奇數邊的最後一行或一列併進前一格（box filter 的常見做法）。處理器（離線）與 `PngLoader`（`mipmaps: true`，執行時、worker 執行緒）呼叫同一個函式，所以兩條路的 mip 逐位元相同。
3. **`image`／`png` 第 2 版的 settings**（放寬：多收三個成員，image 頁第 3 節「放寬時版本加一、`format` 名不變」）：`colorSpace`（照舊）、`mipmaps`（bool，預設 false；`PngLoader` 照它呼叫 `GenerateMips`）、`normalMap`（bool，預設 false；為真時 `colorSpace` 必須是 `linear`，否則 `BadSettings`——Bevy 的 `NormalMapMustBeLinear`；`PngLoader` 把它傳給 `GenerateMips`）、`compress`（bool，預設 false；處理的要求，`PngLoader` 收下不用：沒經處理就是不壓縮）。其他成員照舊拒收。理由：#399 的 catalog 項目 `settings` 是處理器與 loader 共讀的（asset 頁第 10 節）；不帶處理器的產品原樣部署 PNG，它的 settings 一定要是 `PngLoader` 收的。
4. **`image`／`ktx2` 第 1 版的 Data Contract 與 `Ktx2Loader`**（image Module；IM-3 的連結不變：KTX2 的檔頭是固定欄位，自己讀，不加第三方）：
   - 收：KTX 2.0 的 identifier；`vkFormat` ∈ {`R8G8B8A8_UNORM`(37)、`R8G8B8A8_SRGB`(43)、`BC5_UNORM_BLOCK`(141)、`BC7_UNORM_BLOCK`(145)、`BC7_SRGB_BLOCK`(146)}；`pixelDepth = 0`、`layerCount = 0`、`faceCount = 1`、`levelCount ≥ 1`；`supercompressionScheme = 0`；每層的 offset 與長度在檔案內、長度＝該層照格式算的大小；寬高 1～16384，BC 的第 0 層寬高是 4 的倍數。
   - 色彩空間由 `vkFormat` 定（`_SRGB` → `Srgb`，其餘 `Linear`）；沒有 settings（同 B2 的 `ShaderLoader`）。DFD、key/value 資料不看（`vkFormat` 已經說了格式）。
   - 碼照規則的先後各一個（`Ktx2LoaderCode`：`NotKtx2`、`BadHeader`、`UnsupportedFormat`、`Supercompressed`、`BadLevels`、`TooLarge`），同 `PngLoaderCode` 的寫法。
   - **不收、留給別批的**：cube／array（C3 的 skybox 與 IBL：`faceCount = 6`、浮點或 BC6H）、zstd（RC-F1-2）、BasisLZ／UASTC。C3 要時是放寬（版本加一）。
5. **處理器 `cvtt.texture`**（新 Plugin `plugins/cvtt`；名字照現有 Plugin 以第三方組件命名的寫法，卡片判）：
   - 主機工具 `gyo_cvtt_texture_tool`，照 `sdl_gpu` 的 shader 工具：ExternalProject 建、交叉編譯時外給執行檔（`plugins/sdl_gpu/CMakeLists.txt:5-66` 的形狀）。cvtt 的型別與呼叫只在 `plugins/cvtt/src/adapters/cvtt/`（AGENTS §1.4）。讀 PNG 用 `GYO::Image` 的 `PngLoader`、寫完用 `Ktx2Loader` 驗自己的輸出（image 頁第 3 節：「工具要驗證自己的輸出就呼叫同一個 loader」）。
   - 登記：`gyo_register_content_processor(NAME cvtt.texture VERSION 1 UNIT cvtt TYPE image FROM png TO ktx2 COMMAND <工具> --process …)`。image Module **不**呼叫 `gyo_require_content_processor`：PNG 有執行期的 loader（#399 第 4.3 節已寫）。
   - 每一項照 `--settings`：`compress`、`mipmaps` 都不是真 → 回「原樣部署」（Q-F1-2 A，命令列契約 version 2，第 1.3 節第 6 點）；否則讀 PNG（套 `colorSpace`）→ `mipmaps` 為真時 `GenerateMips` → `compress` 為真時壓縮每一層（`normalMap` → BC5，其餘 → BC7；sRGB 照 `colorSpace`）→ 寫 KTX2。`compress` 為真而第 0 層寬高不是 4 的倍數 → 回非 0、訊息寫尺寸（D3D 要求 BC 的第 0 層是 4 的倍數〔知〕）；2 的冪次不強制（美術規格的事，不是 API 的限制）。
   - 輸出的 alpha 照舊 straight（IM-2）；不寫 `--output-settings`（`ktx2` 沒有 settings）。同樣的輸入、同樣的工具 → 同樣的位元組（cvtt 是確定的〔知〕；第 1.4 節 F1-T5 驗）。
6. **#399 命令列契約 version 2：「原樣部署」的回答**（Q-F1-2 A；改 asset 頁第 10 節與處理器表的 version）：命令列多一個 `--keep <檔>`；處理器回 0 時，「寫了 `--output`」與「建立了 `--keep`」恰好一個——後者表示這一項照來源原樣部署（`format`、`settings` 不改）。兩個都寫或都沒寫是失敗（現在的 P4 延伸）。快取照樣記這個結果（指紋不變）。`sdl_gpu.shader` 處理器不用它（shader 一定要處理）。對照：Godot 的 importer `keep`、Bevy 的 `AssetAction::Load`（第 1.1 節）。
7. **render 的貼圖**（RD-11 補、新 RD-21）：
   - `TextureFormat` 加 `Bc7RgbaUnorm`、`Bc7RgbaUnormSrgb`、`Bc5RgUnorm`（wgpu／Bevy 的名字）；`SampledAsLinear` 對 `Bc7RgbaUnormSrgb` 為真。
   - `TextureDesc` 加 `levels`（預設 1）；`TextureCreate::pixels` 改成「每層照格式算的大小、第 0 層起依序接起來」（對不上是 Programmer Error，同現在）。`Update` 只對 `Rgba8*`、一層的貼圖（ImGui、字形圖集）；對壓縮或多層的貼圖是 Programmer Error。
   - `RenderImages::Use`：貼圖格式＝（圖的 `ImageFormat`，取樣要的 `TextureFormat`）的對應——`Rgba8`→`Rgba8Unorm`／`Rgba8UnormSrgb`（現在）；`Bc7`→`Bc7RgbaUnorm`／`Bc7RgbaUnormSrgb`（同一份區塊，SRGB 與 UNORM 只差在解碼；仍是 A1 的「一個格式一份貼圖」）；`Bc5`＋要解碼 → 這個 drawable 不畫、計一次（資料錯誤：法線圖不能解碼成顏色），`Bc5`＋照存的 → `Bc5RgUnorm`。層數照圖。
8. **後端**（`sdl_gpu`）：
   - `MakeTexture` 收層數；格式對應加三個 BC；格式支援照舊只在這一處查（`GPUDevice.cpp:730`）。裝置不支援 → 沒有 GPU 物件，照現行處理（draw 跳過、計數、`lastRefusal`，B1 第 17.12 節第 7 點）——**不在 CPU 解回來**（Godot 用 bcdec 解；三個桌面平台都支援 BC，解碼器是多一個第三方而沒有用戶，RC-F1-3）。
   - 上傳逐層：每層一個 `SDL_GPUTextureRegion{mip_level}`；BC 的 `pixels_per_row` 以像素計、取 4 的倍數。
   - sampler：`Linear` → `mipmap_mode = LINEAR`（trilinear），`Nearest` → `NEAREST`；`max_lod` 設成不限（現在是 0，第 0.1 節）。一層的貼圖不受影響（只有一層可取）。anisotropy 不做（RC-F1-4）。
9. **法線圖一律從 xy 重建 z**（`StandardMaterial.hlsli`；照 Godot，偏離 Bevy 的旗標）：`Nt.xy = tex.rg * 2 - 1; Nt.z = sqrt(saturate(1 - dot(Nt.xy, Nt.xy)))`。RGBA8 的法線圖結果只差量化誤差；BC5（B 通道是 0）因此不用另一個 variant 或旗標。理由見偏離表。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| 處理在 asset processor 的 saver（app 行程裡） | 處理器是主機工具，經 #399 的命令列契約 | #399 已定（處理器不在遊戲行程，總宣告第 4.6 節） | 無（照 #399） |
| 每個 asset 的 meta 選 Load／Process | catalog 的 `settings` 由處理器讀，處理器可回「原樣部署」 | #399 以（type、format）選處理器、處理參數在 `settings`（不另立 meta） | 契約多一個 `--keep`（Q-F1-2） |
| KTX2＋zstd | KTX2、不做 supercompression | 執行期少一個第三方（image Module 的 IM-3 連結不變）；BC 本來就是壓縮的 | 無；RC-F1-2 |
| 輸出 premultiplied alpha（預設） | 照舊 straight | IM-2 是 straight；改 premultiplied 會改所有半透明材質的混合式 | 無；RC-F1-5（邊緣色暈成為問題時） |
| 執行時產 mip 是 GPU 的 `MipGenerationJobs` | `PngLoader` 在 worker 執行緒以 CPU 產（和處理器同一個函式） | 一條上傳路（後端只認「有幾層就傳幾層」）；兩條路的 mip 相同；CPU 可測 | 一個純函式；代價是載入時間與 CPU 記憶體：留下的是 1.33 倍，產的時候峰值約第 0 層的 5 倍（解碼的圖、全部層、16 位元的中間層；只有 `mipmaps: true` 的 PNG，開發用） |
| 兩通道法線圖靠材質旗標（照貼圖格式設） | 一律重建 z（Godot） | gyo2 的材質參數在圖載好之前就由作者組好（B4 的 `StandardMaterial` 函式），那時不知道圖的格式 | 無 |
| 裝置不支援時載入失敗（`CompressedImageFormats`） | 載入成功、上傳時拒絕並計數 | loader 沒有裝置（IM-3）；結果都是「這張圖不畫」，gyo2 的拒絕看得到（`lastRefusal`） | 無 |
| 編碼器 ctt（Rust） | cvtt（Godot 的 BC7 編碼器，也有 BC5、BC6H） | C++；Godot 用了多年；一個庫涵蓋 BC5、BC7，C3 的 BC6H 也在裡面 | 一個 adapter |

### 1.4 判定（合併前）

- **F1-T1**（cpu，`image.*`）：`ImageData` 的層數與每層大小（RGBA8、BC7、BC5；非 4 倍數的小層）；舊建構子＝`Rgba8` 一層；`Pixels()`＝第 0 層。
- **F1-T2**（cpu，`image.*`）：`GenerateMips`——層數與每層尺寸（含 1×N、奇數邊）；sRGB 的 2×2（0 與 255）平均成 188（線性 0.5）、不是 128；linear 照值；法線圖平均後長度 1（±1/255）；同樣輸入同樣輸出。
- **F1-T3**（cpu，`image.*`）：`PngLoader` 第 2 版的 settings——三個新成員的預設與值、`normalMap` 配 `srgb` 是 `BadSettings`、未知成員照舊拒收、`mipmaps: true` 讀出的層與 `GenerateMips` 相同。
- **F1-T4**（cpu，`image.*`）：`Ktx2Loader` 每條規則一案（照先後、回第一條違反的碼）；範例檔 `tests/common/image/contract/` 加 KTX2（`make_example.py` 逐位元組寫，同 PNG 的範例）；讀出的格式、色彩空間、層。
- **F1-T5**（cpu，處理器的測試，`cvtt.*`）：PNG → KTX2：`compress` 的顏色圖是 BC7 sRGB、`colorSpace: linear` 是 BC7 linear、`normalMap` 是 BC5、層數照 `mipmaps`；只有 `mipmaps` 是 RGBA8 多層；兩個都沒有是「原樣部署」；第 0 層不是 4 的倍數時回非 0、訊息帶尺寸、不寫輸出；輸出經 `Ktx2Loader` 讀得回；同樣輸入兩次位元組相同；BC7 解回來（cvtt 的 `DecodeBC7`）和來源在固定的漸層圖上平均誤差 ≤ 2/255（量化品質的下限，不是精確值）。
- **F1-T6**（cpu，`build.content` 的 Python 測試）：命令列契約 v2——測試處理器回 `--keep` 時部署的是來源位元組、`format` 與 `settings` 照來源；`--output` 與 `--keep` 都寫或都沒寫是失敗、舊的 stage 不動；`keep` 的結果進快取、第二次不跑處理器。
- **F1-T7**（cpu，`render.data`）：`TextureDesc::levels` 與位元組大小；`Update` 只收 RGBA8 一層；`RenderImages::Use` 的格式對應（六種組合，`Bc5`＋解碼不畫、計數）；層數傳到 `TextureCreate`。
- **F1-T8**（gpu，`sdl_gpu.texture_compress`，Lavapipe）：測試裡手寫 BC7 區塊（mode 6、兩端點相同＝單色，解碼值精確）組一張 16×16、5 層、每層一個顏色的圖；以 `Nearest` 畫成 16、8、4、2、1 像素的 quad，每一塊取到對應那一層的顏色（逐像素相等）；`Linear` 畫在兩層之間時是兩色的中間值（±2）；`Bc7RgbaUnormSrgb` 的 188 取樣成線性 128（±1，同 A1 的 T6）；BC5 的 R、G 照存的、B 是 0。sampler 的 `max_lod` 錯就取不到第 1 層以後（這一案抓）。
- **F1-T9**（gpu，`sdl_gpu.lighting` 的延伸）：同一張法線圖的 RGBA8 與 BC5 版本，受光的像素差 ≤ 2（重建 z）；B4 既有的法線圖案照過（第 1.5 節的表）。
- **F1-T10**：既有測試照過（`image.*`、`render.*`、`sdl_gpu.*`、`build.*`、`asset.*`、`object_fps_pvp.*`、`object_connect.*`）；第 1.5 節的突變全部 killed。**Metal（本機）**跑一次 F1-T8，結果記 dev_log（CI 沒有）。

**既有判定的改動**（§14.4 式）：

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| image 的「`ImageData`: pixels that do not fill width by height by 4 are a Programmer Error」（IM-2 的守衛） | 像素長度和尺寸對得上 | 多兩種格式、多層 | 每層照格式算、每層都查 | F1-T1 | 舊建構子的期待值不動 |
| image 的 settings 案（未知成員拒收、`colorSpace` 的值） | 不認得的設定不被悄悄忽略 | 多收 `mipmaps`、`normalMap`、`compress`（第 2 版） | `normalMap` 配 `srgb` 拒收 | F1-T3 | 舊案的輸入照舊得到同樣的結果 |
| asset 處理的 P4（「處理器回 0 卻沒寫 `--output` 是失敗」，`tests/common/assembly/test_asset_processing.py:184-191` 的 `no_output`） | 處理器不會悄悄什麼都不給 | 回 0 時可以改成建立 `--keep` | 兩個都寫也是失敗 | F1-T6 | 原案（兩個都沒寫）的期待值不動 |
| B4 的法線圖案（`sdl_gpu.lighting`，「法線圖翻轉受光的一側」） | 法線圖改變受光 | z 改成重建（RGBA8 的圖差在量化） | 無 | F1-T9 | 期待值若要改就停下（第 1.8 節） |

### 1.5 測試與突變

- **測試**：`tests/common/image/`（`ImageDataTests.cpp`、新 `MipTests.cpp`、`PngLoaderTests.cpp` 補第 2 版、新 `Ktx2LoaderTests.cpp`、`contract/` 加 KTX2 範例）；新 `plugins/cvtt/tests/`（處理器，標籤 `cpu`）；`tests/common/assembly/`（契約 v2）；`tests/common/render/RenderTests.cpp`（`render.data`）；新 `plugins/sdl_gpu/tests/TextureCompressTests.cpp`（ctest `sdl_gpu.texture_compress`，標籤 `gpu`）；`LightingTests.cpp` 一案。
- **突變**：新 `tests/common/image/texture_mutations.json`（image 與 render 那一側）與 `plugins/cvtt/tests/mutations.json`（處理器）。改的條文：IM-2、IM-4、RD-11、新 RD-21、新 CV-1、asset 的處理契約（AS-12 的第 10 節），共 6 條，**門檻 30**。預定的（每個寫出別的抓不到的錯）：每層大小以 RGBA8 算（BC 的大小錯）；BC 的層寬不取 ceil；`Pixels()` 回最後一層；`GenerateMips` 照 bytes 平均（sRGB）；法線不正規化；奇數邊丟掉最後一列；層數少一；`PngLoader` 不照 `mipmaps` 產；`normalMap`＋`srgb` 收下；`Ktx2Loader` 不查 supercompression／不查 faceCount／不查層的長度／把 `_SRGB` 讀成 linear；處理器 `normalMap` 用 BC7／`colorSpace` 不影響 sRGB 格式／不產 mip／該 keep 時轉檔／非 4 倍數不拒絕；組裝 `--keep` 時仍改寫 `format`；`--keep` 不進快取；`RenderImages` 的 BC 對應錯（SRGB／UNORM 對調）；`Bc5`＋解碼照畫；後端只傳第 0 層；sampler 不設 `max_lod`；`mipmap_mode` 一律 NEAREST；`SampledAsLinear` 漏 `Bc7RgbaUnormSrgb`；`StandardMaterial` 用檔裡的 z。約 28 個，超過 30 時先停下報數量與理由。
- **既有突變**（D184）：find 落在本批改過的程式的（`ImageData`、`PngLoader` 的 settings、`RenderImages::Use`、`MakeTexture`／上傳、`MakeSampler`、`StandardMaterial.hlsli` 的法線、`asset_processing.py` 的 P4）全部重跑；失效的改寫、守同一個性質；結果記 dev_log。

### 1.6 DI 定稿（候選；合併前核准時定）

- **IM-2 圖的排法**（改寫）：`ImageData` 是一種格式（`Rgba8`、`Bc7`、`Bc5`）的 1～N 層，第 0 層最大、每層照格式算大小；RGBA8 的排法照舊（straight alpha、第 0 列在最上面、不翻轉、列距＝寬×4）；色彩空間是標籤、BC5 只有 linear。
- **IM-4 圖的 Data Contract**（補）：`image`／`png` 第 2 版的 settings；`image`／`ktx2` 第 1 版的規則與先後（image 頁新的一節）；`GenerateMips` 的規則（處理器與 `PngLoader` 共用）。
- **RD-11**（補）：`TextureFormat` 的三個 BC；`TextureDesc::levels`；`Update` 只對 RGBA8 一層。
- **RD-21 壓縮與 mip 的貼圖**（新）：圖的格式與層原樣進 GPU；取樣格式（照存／解碼）由用的那一方選、BC7 的兩種是同一份區塊；`Linear` 是 trilinear、`max_lod` 不限；裝置不支援的格式不畫、計數、不在 CPU 解。
- **CV-1 cvtt 只在一個 adapter**（新，`plugins/cvtt` 的頁）：cvtt 的型別與呼叫只在 `plugins/cvtt/src/adapters/cvtt/`；工具只經 #399 的命令列契約交接；不被任何執行期單位連結。
- **asset 第 10 節**（補）：命令列契約 version 2 的 `--keep`。

### 1.7 RC

- **RC-F1-1**：要執行期以外的平台（行動裝置）或某個桌面平台不支援 BC → 處理器照平台輸出不同格式（ASTC／ETC2；Godot 的「每個平台的匯入」、shader 處理器的 `--formats` 同一種做法），`Ktx2Loader` 放寬收那些 `vkFormat`。
- **RC-F1-2**：部署的大小（下載、安裝）成為問題 → KTX2 的 zstd supercompression（Bevy 的預設），image Module 加 zstd 的 adapter。
- **RC-F1-3**：要支援不支援 BC 的裝置、又不能照 RC-F1-1 另出格式 → 上傳時 CPU 解碼（Godot 的 bcdec）。
- **RC-F1-4**：斜角的地面在遠處糊掉成為畫面問題 → sampler 的 anisotropy（`SDL_gpu.h:1613,1617`）。
- **RC-F1-5**：BC7 在半透明邊緣的色暈成為問題 → 處理器輸出 premultiplied（Bevy 的預設）＋材質的 premultiplied 混合。
- **RC-F1-6**：`mipmaps: true` 的 PNG 在執行時產 mip 的載入時間成為問題 → 改 GPU 產（`SDL_GenerateMipmapsForGPUTexture`），或規定交件走處理器。

### 1.8 停止條件

- CI 的 Lavapipe（`vulkan-info.log` 或 F1-T8 的結果）不支援 BC → 停下回報，交主會話定怎麼在 CI 驗（不改成跳過）。
- B4 既有的法線圖判定的期待值必須改才能過 → 停下回報實際的差，不改期待值。
- 第 1.4 節的表以外，有既有判定要放寬或刪掉 → 停下，照 §14.4 式寫五點交使用者。
- 突變超過 30 → 停下報數量與理由。
- cvtt 要的建置方式（SIMD 設定、平台）在三平台的任一個建不起來 → 停下回報，帶出處（不換編碼器）。
- 要做 C3 的 cube、浮點、BC6H 才走得通 → 停下回報。
- 時間超過估計的 1.5 倍，或單一問題超過 2 小時 → 停下回報（`time-box-and-decision-gate`）。

### 1.9 不做

cube／array 與浮點、BC6H（C3）；zstd、BasisLZ（RC-F1-2）；ASTC／ETC2（RC-F1-1）；CPU 解碼的退路（RC-F1-3）；anisotropy（RC-F1-4）；premultiplied（RC-F1-5）；render target 的 mip 鏈（D1 的 bloom、C4 的半解析度，RC-A1-2）；美術資產本身的轉換與 Object_PvP 的 catalog 改寫（PvP 卡照模式配置接；本批只放測試用的小圖）；登記工具（使用者說「後面會有工具接手」）。

### 1.10 估時

**22～32 h**（總宣告粗估 16～24 h；多出來的是 Q-F1-1 的 `ImageData` 讀者、Q-F1-2 的契約 v2、新的 Plugin 與它的主機工具建置）。

### 1.11 實作時補上或和上面不同的地方（2026-12-04，卡片判；合併前核准時一起看）

照第 1.3 節實作；下面是宣告沒寫到、或實作時改了寫法的。除了第 9 點列出的，沒有放寬或刪掉既有判定。

1. **三個只吃 RGBA8 一層的讀者沒有加「不是 `Rgba8` 一層就當不能用」那一行**（第 1.3 節第 1 點）。它們的圖都是自己 catalog 的 PNG、經 `PngLoader` 讀，拿不到別的排法；加了就是防誤用的守衛（AGENTS §3）。`Pixels()` 照舊＝第 0 層，帶 mip 的 PNG 給它們也照樣能畫第 0 層。
2. **cvtt 的工具在主建置裡建**，不照 `sdl_gpu` 的 shader 工具以 ExternalProject 另建（第 1.3 節第 5 點）：工具連 `GYO::Image`、`GYO::Asset`、`GYO::IO`，另建就要在 host build 裡再建一次這些 Module；shader 工具另建是因為它要 SDL_shadercross 與 DXC。交叉編譯時以 `GYO_CVTT_TOOL_EXECUTABLE` 給 host 的執行檔（沒給是 configure 錯誤）。[cvtt 頁](cvtt.zh-Hant.md)第 3 節。
3. **`cvtt` 是放進 World 的 Plugin，單位只登記 `Ktx2Loader`**（照 `sdl_audio` 登記 `WavLoader`）：處理器只給帶它的單位的產品用（asset 第 10 節的 `UNIT`），而 `library_only` 的 Plugin 產品選不到；帶了處理器就部署 KTX2，所以讀 KTX2 的 loader 由同一個單位登記。cvtt 頁第 1 節、CV-3。
4. **契約 v2 多一條**：建立了 `--keep` 又寫了 `--output-settings` 是失敗（不悄悄忽略）。asset 頁第 10 節。
5. **`Ktx2Loader` 的預設大小上限 256 MiB**（PNG 是 64 MiB）：4096×4096 的 RGBA8 帶滿 mip 約 90 MiB。
6. **新 DI 的號碼是 RD-27（暫定號）**，不是第 1.6 節寫的 RD-21：C 段預留了 RD-21～RD-23（C1 合併時用了 RD-21，C 段小宣告第 1 節第 7 點），取下一個沒人用的號。原本取 RD-24；2026-12-05 merge gyo2 時 D1 已用 RD-24（霧）、E 段用了 RD-25、RD-26，改取 RD-27。
7. **BC5 要解碼時的「計一次」**：`RenderImages::Refused()`／`LastRefusal()`；被拒的圖在表裡記成沒有貼圖的一項，同一張圖（同一個 life、revision）之後的幀不再計，換了圖再判一次。格式的對應是純函式 `TextureFormatOf`（`Pipeline2d.hpp`）。
8. **sampler 的 LOD 上限是 32**（Bevy `ImageSamplerDescriptor::lod_max_clamp`，`bevy_image/src/image.rs:902`），第 1.3 節第 8 點寫的「不限」照這個值。
9. **既有判定的改動**（第 1.4 節的表以外）：處理器表的 version 從 1 改成 2，所以 `tests/common/assembly/test_asset_processing.py` 的「`version is not 1`」案改成「`version is not 2`」——別的 version 照樣拒收，沒有放寬面也沒有收緊面，只是跟著改值。P4 的錯誤訊息改成「without writing --output or creating --keep」，原案比對的字串仍然符合，期待值不動。
10. **gpu 測試的 tag 前綴是 `[gx-*]`**：`[gc-*]` 已經是 `sdl_gpu.shader_content` 的。
11. **既有突變的 find 跟著程式改字**（守的性質不變）：image 與 asset 那一段 6 個（`im-colorspace-dropped`、`im-unknown-member-accepted`、`im-size-unchecked`、`ap-copy-dropped`、`ap-source-deployed`、`ap-p4-unchecked`），render 那一段 3 個（`tm-srgb-sampled-as-bytes`、`gp-update-ignored`、`p2-filter-ignored`）。
12. **合併前審查後補的**（2026-12-05，設計審查與純淨 Code Review 的處理見 dev_log）：
    - **區塊格式的第 0 層寬高是 4 的倍數**寫進 IM-2 與 RD-11，`ImageData` 的多層建構子與 `RenderTextures::Create` 都當 Programmer Error；KTX2 檔的規則 5 與處理器照舊是資料錯誤。理由：D3D12 只建整塊的壓縮貼圖，Vulkan、Metal 建得起來，同一份資料在不同平台結果不同。突變多 2 個（`tx-block-part-image`、`tx-render-part-blocks`），共 30 個（門檻 30）。
    - **後端的 transfer buffer 留到 D3D12 上傳讀得到的地方**：SDL 3.4.0 的 D3D12 上傳在列沒有對齊 256 位元組時逐列重排，除了最後一列，每一列都從列頭讀對齊後的長度，區塊格式也照像素列數讀（`SDL_gpu_d3d12.c:5992-5998`），讀到的量約是那一層的 4 倍。adapter 照這個算出每個貼圖複製讀得到的地方，transfer buffer 至少大到那裡。D3D12 沒有在 CI 跑，所以沒有在 D3D12 上實際跑過；靠讀 SDL 原始碼確認。
    - `StandardMaterial` 的法線圖在 uniform control flow 裡取樣（有 mip 後，取樣的層靠導數決定）。
    - render 的層公式（`TextureLevelBytes`、`TextureLevelExtent`、`TextureMaxLevels`）改成呼叫 image 的（`LevelBytes`、`LevelExtent`、`FullMipCount`），不再各寫一份。

## 2. F2 小宣告：LOD 漸變（`v8-arch-gyo2-render-f2`）

上段：
- `VisibilityRange` 的語意：margin 裡從「兩個都畫」變成漸變。
- VS-1 改寫（Q-F2-1 B）。
- 資料形式：`Instance3D`、`Mesh3DVarying`、3D 的 vertex 資源 ABI（range 表）、view uniform 的 LOD 位置。
- 材質 shader 的 dither variant 軸（Q-F2-2 A）。

實作者／審查者／驗證者：Opus／high、Opus／high、Opus。

前置：B1（已合併）、**E0「材質 shader 基盤」**（渲染 E 卡，第 2 波開頭；`v8-arch-gyo2-render-e-q`、`-render-f-q`），以及 C4（variant 表的 prepass 軸）。F2 排在第 3 波，建在 E0 之上，只加軸、加資源，不重做 variant 表、不重定 view uniform 的形狀。需要 E0 提供的介面列在第 2.3 節第 6 點。

### 2.1 別家（原始碼）

- **〔源〕Bevy**：
  - **元件與語意**：`VisibilityRange{start_margin, end_margin, use_aabb}`（`bevy_camera/src/visibility/range.rs:80`）。文件的例子是高模 `[0,0)`／`[20,25)`、低模 `[20,25)`／`[70,75)`：前一級的 `end_margin` 就是下一級的 `start_margin`，「margin 裡從看不到漸漸變成看得到，用 dithering」（`:40-79`）。另有 `abrupt`（`:137`）、`is_abrupt`（`:148`）、`is_visible_at_all`（`:159`）。
  - **CPU**：`check_visibility_ranges` 只判「看得到一點也算」，也就是只做剔除。
    - 渲染側的 `RenderVisibilityRanges`（`bevy_render/src/view/visibility/range.rs:63-180`）把每種不同的 range 存成一格 `vec4(start.start, start.end, end.start, end.end)`，每次有變就整張重建（`extract_visibility_ranges`，`:202-215`）。
    - 實體的表索引是 `lod_index_for_entity`（`:181-183`），放進 mesh uniform `flags` 的低 16 位（`bevy_pbr/src/render/mesh.rs:1864,2180`）。
    - `entity_has_crossfading_visibility_ranges`（`:188-192`）＝不是 abrupt。
  - **pipeline**：只有不是 abrupt 的實體才加 `MeshPipelineKey::VISIBILITY_RANGE_DITHER`（`bevy_pbr/src/material.rs:1135-1140`；鍵位 `render/mesh.rs:3126`、shader def `:3721-3722`），其他實體的 shader 沒有這段碼。這個鍵**跟距離無關**：實體有會漸變的 range 就一直用 dither 的 pipeline。
  - **shader**：vertex 以實例的原點（`mesh_world_from_local[3]`）和 `view.lod_view_world_position` 的距離算等級（`render/mesh.wesl:93-95`、`mesh_functions.wesl:126-150`）。
    - `[x, y)` 是 −16→0（漸入），`[y, z)` 是 0，`[z, w)` 是 0→16（漸出），`round(…×16)` 後夾在範圍內。
    - 索引超出表長時回 −16（`:135`；寫成 `>`，差一格）。
    - fragment 以 4×4 的 ordered dither 表 discard（`pbr_functions.wesl:57-62,78-95`）：等級 ±n 時每 4×4 丟 n 個像素。漸入的實體用負值、漸出的用正值，所以同一個距離上兩級的 discard 圖案互補。
    - `use_aabb` 只進 mesh flags（`mesh.rs:754,785`），給 GPU 剔除用；等級的距離一律用原點。
  - **prepass 也做**（`prepass/mod.rs:586-587`、`prepass.wesl:168-170`、`pbr_prepass.wesl:51-52`）。陰影的 view 用相機的位置算 LOD（`bevy_render/src/view/mod.rs:1247-1262`、`ShadowLodOrigin`，`bevy_camera/src/camera.rs:840-854`）。
  - **表的存放**：放在 storage buffer；平台的 storage binding 不夠時改用 64 格的 uniform，多的截掉（`mesh_view_bindings.wesl:40-44`、`range.rs:39,235-246`）。
- **〔知〕Godot**：`GeometryInstance3D` 有 `visibility_range_begin`／`end`＋`_margin`＋`fade_mode`（`self`／`dependencies`／`disabled`），漸變也是 dither 或 alpha。沒有讀原始碼，只當對照。
- **〔源〕SDL_GPU 的 vertex 資源**：HLSL 的 vertex shader 是 `(t[n], space0)`＝取樣貼圖、storage 貼圖、storage buffer 依序，`(b[n], space1)`＝uniform（`SDL_gpu.h:2688-2692`）；綁定用 `SDL_BindGPUVertexStorageBuffers`（`:3415`）。沒有 bind group，資源以 slot 對應。

### 2.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| 看不看得到（剔除） | **〔Engine〕** | VS-1；照舊 |
| margin 裡每台相機、每個實例的漸變等級 | **〔Engine〕**（vertex 階段） | 使用者 12-03 選 Q-F2-1 B（照 Bevy） |
| range 表、相機的 LOD 位置進 GPU，內建材質與深度 pass 照等級 discard | **〔Engine〕** | ABI（RD-4）與 pipeline 在 Engine 與後端 |
| 遊戲 shader 要不要做漸變 | **〔作者〕** | 遊戲 shader 呼叫 Engine 給的函式就有（Bevy 的自訂 shader 也要自己呼叫 `get_visibility_range_dither_level`、`visibility_range_dither`） |
| 各級的網格（代理網格） | **〔作者〕**（工具；大地圖 S7） | 不在本批（第 2.9 節） |

### 2.3 設計（第 4 節已定：Q-F2-1 B、Q-F2-2 A；其他是卡片判）

**例子**：大地圖 S7 之後，一個 region 有高模（`VisibilityRange{[0,0), [60,70)}`）和代理（`{[60,70), [400,420)}`），兩個實體在同一個位置。
- 抽取時，兩種 range 各占 range 表的一格（0、1），兩個實例的 `Instance3D::visibilityRange` 分別是 0、1。兩個實體都有會漸變的 range，所以兩個 draw 都用材質的 dither variant，不管相機在哪裡（Bevy 也是這樣）。
- 相機退到 65 m：`CheckVisibility` 兩個都不剔除。vertex 階段用 view uniform 的相機 LOD 位置和實例原點算距離，查表算出高模漸出 8、代理漸入 −8；fragment 照等級 discard。畫面上每 4×4 個像素兩者各占一半，沒有缺洞也沒有重疊。
- 退到 75 m：高模被剔除；代理的等級是 0，fragment 不 discard。

1. **剔除照舊，等級在 vertex 階段算**（Q-F2-1 B；VS-1 改寫，第 2.6 節）：
   - `CheckVisibility`、`CulledEntities`、`ExtractedCamera::culled` 都不動。CPU 側不算等級，也不新增相機元件。
   - shader 函式 **`VisibilityRangeDitherLevel(uint rangeIndex, float3 instanceOrigin) -> int`**（`Mesh3D.hlsli`）：照 Bevy 的式子（`mesh_functions.wesl:142-150`）。距離＝view uniform 的 `lodViewPosition` 到實例原點（`world` 的第 4 欄）。
     - 距離 ≥ `z` 時是 `clamp(round(16 × (d − z) / (w − z)), 0, 16)`；否則是 `−16 + clamp(round(16 × (d − x) / (y − x)), 0, 16)`。
     - **零寬的 margin**：那一側直接回 0（d < x 時回 −16），不做除法。偏離 Bevy：WGSL 的 float→int 會飽和，所以 Bevy 除以 0 碰巧得到對的值；HLSL 的 `int(inf)` 沒有定義。
     - 索引不檢查表長（偏離 Bevy 的 `:135`）。表和索引都由 Engine 在同一處產生（第 2 點），而且沒有 64 格截斷（第 3 點）。
   - **距離照 Bevy 用原點**：`useAabb` 的實體剔除用盒心，等級用原點；兩者相差「盒心到原點」的距離（RC-F2-4）。12-02 稿的「等級和剔除用同一個距離」需要 CPU 算或實例多帶盒心，Q-F2-1 B 之後撤回。
2. **range 表與實例的索引**（抽取與 `Queue3d`；RD-4 改）：
   - `mesh_render` 的抽取讀實體的 `VisibilityRange`（`world_render` 已登記）。**不是 abrupt** 的 range 照值去重、進 `Extracted3dItems::visibilityRanges`（`std::vector<std::array<float, 4>>`，`(startMargin.start, startMargin.end, endMargin.start, endMargin.end)`；core 的 math 沒有四維向量，不為它加型別；照 `materials` 的「每個值一次」，`AddMaterial` 的先例）。`Extracted3dItem` 記索引 `visibilityRange` 與旗標 `crossfade`。
     - abrupt 或沒有 range 的實體：`crossfade = false`，索引不用。
     - 偏離 Bevy：Bevy 另有一個 render resource，以實體為鍵、有變才重建。gyo2 跟著每幀的抽取走，和材質同一條路。量到成本時見 RC-F2-2。
   - `MeshGeometry`（3D pass 與只寫深度的 pass 共用）加 **`visibilityRanges`**（這一幀的表，pass 是資料，RD-1）與 **`lodViewPosition`**（`Math::Vec3`；3D pass 是相機的世界位置，陰影 pass 由 C1 填，第 7 點）。
   - **`Instance3D{world, color, visibilityRange}`**：`visibilityRange` 是 `std::uint32_t`，72 bytes。vertex input 的新 location 放最後（`Mesh3D.hlsli` 的「新的值放最後」）。`Queue3d` 照 item 填，不漸變的實例填 0（不會被讀）。
   - **IN-1 的鍵加 `crossfade`**：同一個網格與材質，有漸變和沒漸變的實例分成兩個 draw。`Draw3D`（`MeshDraw`）記 `crossfade`，後端照它選 variant。Bevy 也是不同的 pipeline、不同的 batch。
3. **shader 資源 ABI**（RD-4 補；SDL_GPU 沒有 bind group，第 2.1 節）：
   - **range 表＝vertex storage buffer**：`StructuredBuffer<float4>`，register 由 E0 的 vertex 資源排法給一個固定 slot（`ShaderAbi.hpp` 的 `kMesh3DVisibilityRangesSlot`；只有 dither variant 的 vertex shader 宣告它）。
     - 不做 Bevy 的 64 格 uniform 後備：SDL_GPU 的三個後端都有 vertex storage buffer（`SDL_gpu.h:2688-2689`），Lavapipe 也有（Vulkan 1.0 的基本能力〔知〕）。偏離的理由是少一條路、沒有截斷。
     - 表空時，後端不上傳也不綁定：沒有 dither 的 draw 就沒有 shader 會讀它。
   - **相機的 LOD 位置＝3D 的 vertex view uniform**（slot 0 的 `Mesh3DView`，E0 定形狀；E1-1 B 的相機軸也在同一處）裡的一格 `float3 lodViewPosition`。F2 只填值。
   - `Mesh3DVarying` 最後加 `nointerpolation int visibilityRangeDither`（Bevy 的 `visibility_range_dither`）。dither variant 的 vertex 寫它，一般 variant 不寫（巨集是空的）。
4. **dither variant**（Q-F2-2 A；表的形狀是 E0 的）：
   - E0 的 variant 表加「dither」軸，vertex、fragment 兩個階段都有：
     - **vertex**：巨集 `GYO_VISIBILITY_RANGE_DITHER_LEVEL(output, input)`，在 dither variant 裡以 `input` 的索引與原點呼叫 `VisibilityRangeDitherLevel` 並寫 `output.fade`。
     - **fragment**：巨集 `GYO_VISIBILITY_RANGE_DITHER(input)` 呼叫 `VisibilityRangeDither(input.position, input.visibilityRangeDither)`，也就是 Bevy 的 4×4 表與判斷原樣搬過來（`pbr_functions.wesl:57-62,78-95`）。
     - 兩個巨集在一般 variant 裡都是空的。
   - 要寫這兩個巨集的地方：內建的 `mesh3d.vert`／`depth.vert`（以及 E0 之後的材質 vertex shader）、unlit、`StandardMaterial`、`StandardUnlit`、`depth.frag` 的開頭。遊戲 shader 照 ABI 寫；不寫的話 dither variant 不 discard，margin 裡兩級都畫，也就是現在的行為。不報錯，也不加守衛。
   - shader 處理器對 `use: material` 的每個 variant 多編一份定義了 `GYO_VISIBILITY_RANGE_DITHER_ON` 的。`ShaderData` 的 version 照 E0 的規則走（E0 若已預留軸位就不加 version）。全畫面 shader 不受影響。
   - 只寫深度的 pass 同樣有 `depth.vert`／`depth.frag` 的 dither variant。
5. **`VisibilityRange` 的語意**（render 頁第 8.6 節、`Drawables.hpp:361-364` 的註解改）：
   - 「margin 裡兩個都畫」改成：「margin 裡照等級 dither；前一級的 `endMargin` 等於下一級的 `startMargin` 時，同一個距離上相鄰兩級的圖案互補；零寬的 margin 是硬切換」。
   - `CulledEntities` 的判斷（`[start, end)`）不變。剔除範圍的兩端正好是等級 ∓16（全部 discard）的地方，所以兩處的邊界一致（第 2.6 節 VS-1）。
6. **需要 E0 提供的介面**（主會話已轉 E 卡；E0 的宣告若給的形狀不同，F2 照 E0 改寫，對不上就停下，第 2.8 節）：

   | 介面 | F2 要的 | F2 自己加的 |
   |---|---|---|
   | variant 表（`MaterialShader`／`ShaderData`／shader 處理器） | 能再加一個「dither」軸，vertex 與 fragment 都有 variant；選法是 draw 上的旗標（`Draw3D::crossfade`） | 軸的內容、巨集、內建 shader 的 dither variant |
   | 材質的 vertex 階段 | 材質可以帶自己的 vertex shader，而且照同一張 variant 表選 | 內建 vertex shader 呼叫 `GYO_VISIBILITY_RANGE_DITHER_LEVEL` |
   | 3D 的 vertex 資源排法 | 一個固定的 vertex storage buffer slot 給 range 表，只有宣告它的 shader 才綁 | `kMesh3DVisibilityRangesSlot` 的值、上傳與綁定 |
   | 3D 的 vertex view uniform（`Mesh3DView`、`Mesh3DViewUniform`） | 一格 `float3 lodViewPosition`（和相機軸同一個 uniform） | 填值（3D pass＝相機位置；陰影 pass 交 C1） |
   | `Instance3D` 的 location 排法 | E1 若也加實例欄位，location 順序由 E0／E1 先排，F2 的 `visibilityRange` 接在最後 | `visibilityRange` 欄位 |
7. **陰影與 prepass 的接點**（給 C1、C4）：
   - 等級是（view、實例）的值，由 view uniform 的 `lodViewPosition` 決定。
   - C1 的陰影 view 填哪個位置由 C1 定。Bevy 預設是相機自己，`ShadowLodOrigin` 可指定；填光源位置的話，陰影和畫面的 LOD 會不一致。
   - F2 只保證只寫深度的 pass 照同一個函式 discard。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| 表是另一個 render resource，以實體為鍵、有變才重建 | 表跟著 `Extracted3dItems` 每幀抽，照材質的「每個值一次」 | 和材質同一條抽取的路；pass 是資料（RD-1） | 每幀去重一次（RC-F2-2） |
| storage buffer，不夠時 64 格 uniform 後備 | 只有 vertex storage buffer | SDL_GPU 三個後端都有；少一條路、不截斷 | 無 |
| 索引放在 mesh flags 的低 16 位、超出表長回 −16 | `Instance3D` 的一個 `uint32`、不檢查 | 實例沒有 flags 欄位；表和索引同一處產生 | 實例多 4 bytes |
| 零寬的一側靠 WGSL 的飽和轉換 | 那一側明寫回 0 | HLSL 的 `int(inf)` 沒有定義 | 一個分支 |
| variant 是執行時加 shader def | 離線編好的另一份（巨集），以 E0 的 variant 表選 | 第 4.6 節的離線編；SDL_GPU 沒有 specialization constant（第 0.2 節） | 由 E0 承擔 |
| 等級是 `i32` 的 flat varying | 同 | — | 無 |
| 等級的距離用原點、剔除用 `use_aabb` 的盒心 | 同（照 Bevy） | 使用者選 B「照 Bevy」；要一致就得在實例多帶盒心 | 無（RC-F2-4） |

### 2.4 判定（合併前）

等級的式子只在 GPU 上跑，所以式子與互補都用 GPU 的像素測試判（Lavapipe，`ctest -L gpu`，只在 Linux 的 L1 跑；第 0.3 節）。CPU 測試只判 CPU 側的資料：表、索引、旗標、draw 的分法。

- **F2-T1**（gpu，`sdl_gpu.lod_fade`）：**等級的式子**。
  - 正交相機、一個鋪滿 8×8 target 的 quad。改變 `lodViewPosition` 到實例原點的距離：margin 的兩端、中點、四分點，以及 round 和 floor 結果不同的距離。
  - 每個 4×4 區塊畫出的像素數＝`16 − |等級|`，和測試裡照 Bevy 式子寫的期待等級**精確**相等。
  - 零寬的一側不產生 NaN 的等級（全畫或全不畫，照式子）。
  - 期待值由測試自己照 Bevy 的式子算，不呼叫 Engine 的函式。
- **F2-T2**（gpu，`sdl_gpu.lod_fade`）：**互補與深度**。
  - 同一個位置兩個 quad（紅＝漸出、藍＝漸入，range 相接），8×8 target。等級 ±8 時每個 4×4 區塊紅藍各 8 個、沒有背景色、沒有重疊（逐像素互補）；±4／∓12 時是 4 與 12。
  - 沒有漸變的實例（同一個 pass、另一個 draw）全畫。
  - 只寫深度的 pass 照等級留下深度：之後取樣深度，被 discard 的像素是清除值。
- **F2-T3**（cpu，`render.extract`、`render.pipeline3d`）：**CPU 側只放資料**（VS-1 的「CPU 不算等級」）。
  - 抽取：不是 abrupt 的 range 照值去重進表，abrupt 的、沒有 range 的不進；兩個實體同一個 range 共用一格；item 的索引對到表裡的值。
  - `Queue3d`：表與 `lodViewPosition` 進 pass（3D pass 與只寫深度的 pass）；實例的 `visibilityRange` 照 item；有漸變和沒漸變的同一個網格與材質分成兩個 draw，`crossfade` 只在前者。
  - 同一個實體在不同相機距離下，pass 的表、實例、`crossfade` 都不變：CPU 側沒有距離。
- **F2-T4**（cpu，`sdl_gpu.shaders`）：內建 shader 的 dither variant（vertex、fragment、深度）資源數與 ABI 一致，dither vertex 宣告 1 個 storage buffer、一般 vertex 宣告 0 個；處理器對 `use: material` 編出 dither variant，讀回的 `ShaderData` 有那一格。
- **F2-T5**（gpu，`sdl_gpu.lod_fade`）：**剔除與等級的邊界一致**（VS-1 的兩處）。
  - 距離在 `startMargin.start` 之後一點、`endMargin.end` 之前一點時，實體沒有被剔除，等級接近 ∓16（幾乎全部 discard）。
  - 越過兩端時被剔除。CPU 判剔除（`CulledEntities`）、GPU 數像素，兩邊同一組距離。
- **F2-T6**：既有測試照過（`render.*`、`sdl_gpu.*`、`object_fps_pvp.*`）；沒有 `VisibilityRange` 的畫面像素不變；第 2.5 節的突變全部 killed。

**既有判定的改動**（§14.4 式）：

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| 大地圖 S2 的 `VisibilityRange` 案（`VisibilityTests.cpp:176`） | margin 裡不被剔除 | 無：這一案只判剔除（`CulledEntities`），期待值不動；「margin 裡兩個都畫」原本沒有像素判定 | 互補（不缺不重，新的判定） | F2-T2、F2-T5 | 期待值不動 |
| 組 `Instance3D{world, color}` 的案（`Pipeline3dTests.cpp`、`sdl_gpu.pass3d` 等） | 實例的 world 與顏色 | 無：多一個欄位、值 0 | 無 | F2-T3 | 期待值不動，只改輸入 |
| E0 之後組 variant 表、view uniform 的案 | 照顏色空間（與 E0 的軸）選 variant；view uniform 的值 | 無：多一個軸、多一格，舊的照舊 | 無 | F2-T3、F2-T4 | 期待值不動，只改輸入 |

### 2.5 測試與突變

- **測試**：
  - `tests/common/render/PipelineWorldTests.cpp`（`render.extract`）
  - `Pipeline3dTests.cpp`（`render.pipeline3d`）
  - `plugins/sdl_gpu/tests/SDLGPUTests.cpp`（`sdl_gpu.shaders`）
  - 新 `plugins/sdl_gpu/tests/LodFadeTests.cpp`（ctest `sdl_gpu.lod_fade`，標籤 `gpu`）
  - `VisibilityTests.cpp`（`render.visibility`）不改。
- **突變**：新 `tests/common/render/lod_fade_mutations.json`。改的條文：VS-1（改寫）、新 VS-4、RD-4、RD-16、IN-1，共 5 條，**門檻 25**。預定的約 14 個：
  - **shader**：式子用 floor；漸入、漸出的符號對調；零寬的一側照常除；距離用 `clipFromWorld` 的原點而不是 `lodViewPosition`；查表的索引差一格；4×4 表錯一格（互補破掉）；`depth_dither` 不 discard。
  - **CPU 側**：abrupt 的 range 也進表、也標 `crossfade`；同一個 range 不去重（索引錯位）；`Queue3d` 不填 `visibilityRange`；`lodViewPosition` 填錯相機的；IN-1 的鍵不含 `crossfade`（兩種實例併成一個 draw）。
  - **後端**：不選 dither variant；表沒有綁到 slot。
  - 只在 Linux 的 gpu 測試殺得到的，在 `mutations.json` 的 expect 寫明標籤，本機以 `docker --context gyo-linux` 跑（第 0.3 節）。
- **既有突變**（D184）：find 落在 `Queue3d` 的鍵與實例、`Instance3D`、variant 的選法、shader 處理器的 variant 迴圈、`MeshGeometry` 的，全部重跑。`CheckVisibility` 不改，大地圖 S2 的突變不必重跑。

### 2.6 DI 定稿（候選；render 頁第 8.6 節的條文在 F2 實作的 commit 裡改，同一個 PR）

- **VS-1 一處決定**（改寫）：
  - 改前：哪些實體受剔除管、看不看得到，只由 `visibility` 的 `CheckVisibility` 決定；renderer 只問「在不在相機的清單裡」。
  - **改後**：
    - 哪些實體受剔除管、看不看得到，只由 `visibility` 的 `CheckVisibility` 決定。
    - 看得到的實體在 margin 裡漸變到哪一級，只由 3D 的 vertex 階段以 `VisibilityRangeDitherLevel`（`Mesh3D.hlsli`）決定。
    - renderer 的 CPU 側只問「在不在相機的清單裡」，並把實體的 range 放進表、索引放進實例；不算距離，也不算等級。
    - 兩處讀同一個 `VisibilityRange`，剔除範圍的兩端就是等級 ∓16 的地方。
  - **守它的判定**：
    - 剔除一處：既有的 `VisibilityTests`（`render.visibility`）與突變 `vs-queue-filter-off`、`vs-camera-list-not-extracted`（照舊）。
    - 等級一處：F2-T1（式子）。
    - CPU 不算等級：F2-T3（不同距離下 CPU 側的資料不變）。
    - 兩處的邊界一致：F2-T5。
    - 突變：第 2.5 節的「距離用錯位置」「索引差一格」「`lodViewPosition` 填錯相機的」。
- **VS-4 漸變**（新）：
  - margin 裡的等級照 Bevy 的式子（−16～16，距離＝view 的 LOD 位置到實例原點；零寬的一側是硬切換）。
  - 只有不是 abrupt 的 range 進表、用 dither variant。
  - 相鄰兩級的 4×4 dither 互補。
  - 守衛：F2-T1、F2-T2；突變 floor、符號、表錯一格。
- **RD-4**（補）：`Instance3D::visibilityRange`；`Mesh3DVarying::visibilityRangeDither`；range 表的 vertex storage buffer slot；view uniform 的 `lodViewPosition`；`VisibilityRangeDitherLevel`、`VisibilityRangeDither` 與兩個巨集。
- **RD-16**（補）：E0 的 variant 表多一個 dither 軸（vertex、fragment）。
- **IN-1**（補）：鍵加 `crossfade`。

### 2.7 RC

- **RC-F2-1**：dither 的顆粒在低解析度或靜止畫面上看得出來 → 配 TAA（D3）讓圖案逐幀轉（Bevy 的 dither 本來就預期和 TAA 一起用〔知〕），或加 alpha 漸變的選項（Godot 的 fade mode〔知〕）。
- **RC-F2-2**：表的每幀抽取與去重，在大量 LOD 實體時成為主要成本 → 照 Bevy 改成以實體為鍵、有變才重建的 render resource。
- **RC-F2-3**：陰影要和相機不同的 LOD 原點 → `ShadowLodOrigin`（Bevy），C1 時看。
- **RC-F2-4**：`useAabb` 的實體盒心、或模型的網格節點（`PlaceMesh` 的節點位移）離實體原點遠，剔除和等級的距離差太多（漸變還沒到 ±16 就被剔除，看得出跳動）；兩個 LOD 實體的節點位移不同時，同一處的兩級不再互補（2026-12-09 審查補：節點位移 Bevy 沒有，Bevy 一個網格一個實體）→ 實例多帶剔除用的位置（`Instance3D` 多 12 bytes），或剔除也改用網格的原點。
- **RC-F2-5**：dither variant 一直開著（跟距離無關，照 Bevy），使得帶漸變 range 的大量實體付了 early-Z 的代價 → 改成 CPU 粗判「這一幀在不在 margin 裡」再選 variant（等於部分回到 Q-F2-1 A，要先問使用者）。

### 2.8 停止條件

- 實作要改 `visibility` Module 或 camera 的程式 → 停下回報（Q-F2-1 B 之後，F2 不該碰它們）。
- E0 合併後的 variant 表、vertex 資源排法、view uniform 給不出第 2.3 節第 6 點的介面（例如沒有 vertex storage buffer 的 slot、view uniform 不能再加一格）→ 停下，交主會話和 E 卡統合，不在 F2 改 E0 的形狀。
- C4 的 prepass 軸和 dither 軸在 variant 表上衝突 → 停下，交主會話統合（第 3 節）。
- 沒有 `VisibilityRange` 的畫面的期待值必須改才能過 → 停下，不改期待值。
- 第 2.4 節的表以外，有既有判定要放寬或刪掉 → 停下，照 §14.4 式寫五點交使用者。
- Lavapipe 上 vertex storage buffer 綁不起來，或 F2-T1 的像素數在 Lavapipe 與本機 Metal 不同（round 的實作差）→ 停下回報，不放寬成「接近」。
- 突變超過 25 → 停下報數量與理由。
- 時間超過估計的 1.5 倍，或單一問題超過 2 小時 → 停下回報。

### 2.9 不做

- LOD 代理網格的烘焙與它的資產形式（大地圖 S7；本批的測試用手做的 quad）。
- 遮擋剔除、GPU 剔除（總宣告第 8 節）。
- alpha 式的漸變（RC-F2-1）。
- 陰影的 LOD 原點（C1，RC-F2-3）。
- 2D（`VisibilityRange` 只管 3D 相機，現況）。
- variant 表與 view uniform 的形狀（E0）。

### 2.10 估時

**14～22 h**（總宣告粗估 8～12 h；12-02 稿的 A／A 是 16～24 h）。
- 少掉的：variant 表與 `ShaderData` 的形狀改由 E0 做（約 −6～8 h）；CPU 的 `FadingEntities` 不做。
- 多出來的：range 表的抽取與去重、vertex storage buffer 的綁定、vertex 階段的 dither variant（+6～8 h）；式子改用 GPU 的像素測試、Linux 的 gpu 突變要經 docker 跑（+2～4 h）。

### 2.11 實作時補上或和上面不同的地方（2026-12-09，卡片判；合併前核准時一起看）

照第 2.3 節實作，建在 E0（#418 之後的 variant 表、`Mesh3DView`、vertex storage buffer slot 0）與 C4（#465 的 prepass 軸、`Mesh3DClipPosition`）之上；第 2.8 節的停止條件沒有碰到（`visibility` Module 與 camera 的程式沒改；E0 給得出第 2.3 節第 6 點的四個介面；C4 的 prepass 軸和 dither 軸是兩個欄位，不衝突）。下面是宣告沒寫到、或實作時改了寫法的。既有判定的改動在第 12 點（第 2.4 節的表沒列到的四個，交合併前核准）。

1. **名字照 E0 的**：宣告寫的 `lodViewPosition` 是 E0 合併時的 `MeshGeometry::lodPosition`（`Mesh3DView` 的 `lodPosition`）；range 表是 `std::vector<Math::Vec4>`（E0 的 `MeshGeometry::visibilityRanges`，core 的 math 已經有 `Vec4`），不是 `std::array<float, 4>`。
2. **`Instance3D` 是 76 bytes，`visibilityRange` 在 offset 72、location 10**：C1 先加了 `flags`（offset 68、location 9），F2 接在它後面（第 2.3 節第 6 點表的「接在最後」）。
3. **range 的抽取是自己的 System**（`ExtractVisibilityRanges3d`，extract schedule，排在 `ExtractMeshes3d` 之後）：`ExtractMeshes3d` 已有 16 個參數（Kernel 的上限，spec B.4），多讀一個元件就超過。照 Bevy 的 `extract_visibility_ranges`（`bevy_render/src/view/visibility/range.rs:203-218`，另一個 System），它照 item 的 entity 填 `crossfade`、索引與表。先後和 Bevy 相反（Bevy 先抽 range、網格的抽取排在它之後，`bevy_pbr/src/render/mesh.rs:202`）：gyo2 的 range 寫在 item 上，要等 item 有了才填。前提：`Extracted3dItems` 的 item 只由 `ExtractMeshes3d` 加；另有 System 加 item 時要排在本 System 之前（2026-12-09 設計審查補）。
4. **零寬的 margin 的值**：起點那一側「起點前 −16、起點起 0」，終點那一側「終點起 16」，不是第 2.3 節第 1 點寫的「直接回 0」。理由：這樣兩端都和 `CheckVisibility` 的半開區間 `[start, end)` 在同一個點切換（VS-1 的「剔除範圍的兩端就是等級 ∓16」），也和 Bevy 除以零後飽和的值相同（Bevy 只在切換點本身 0／0 時不同）；終點起回 0 的話，沒被剔除的路徑（例如將來陰影的 caster 不照相機剔除）會整個畫出來。F2-T1 的「零寬」案判這兩個值。
5. **只寫深度的 pass 的 dither draw 用 `mesh3d_dither.vert`＋`depth_dither.frag`**，不是宣告寫的 `depth.vert` 的 dither variant：`depth_dither.frag` 要讀 `fade`，所以它接整個 `Mesh3DVarying`，vertex 階段就得給 `Mesh3DVarying`；`depth.vert` 只給位置，配不上（Direct3D 12 照暫存器連兩個階段，#660）。位置的式子是同一個 `precise` 的 `Mesh3DClipPosition`（C4），深度不變。`sdl_gpu.linkage` 多判 3D 的 vertex 階段 × `depth_dither.frag`。
6. **`Queue3d` 的 range 表是最後一個參數、預設空**：既有的 26 處呼叫不必改，沒有 range 的 pass 照舊。`ShadowPassFor` 同樣。
7. **`ResolveVariantBy` 的 dither 退回**：要 dither variant 而材質沒有時，退回同一格的一般 variant（先 prepass→Main 的 vertex 退回，再拿掉 dither）。遊戲 shader 不寫兩個巨集時是「margin 裡兩級都畫」（第 2.3 節第 4 點），退回讓材質沒有 dither variant 時也是這樣，不是不畫。兩級都畫只對顏色 pass 成立：只寫深度的 pass、法線 prepass、陰影的 fragment 是 Engine 的，照等級 discard（和 Bevy 相同：材質的 shader 自己呼叫 `visibility_range_dither`，prepass 用 Bevy 自己的）。`render.shader_data` 的 `[lf-variant-*]` 判它。
8. **內建 dither shader 是包裝檔**：`mesh3d_dither.vert`、`mesh3d_dither.frag`、`mesh3d_linear_dither.frag`、`standard_dither.frag`、`standard_linear_dither.frag`、`standard_unlit_dither.frag`、`standard_unlit_linear_dither.frag`、`depth_dither.frag`、`prepass_normal_dither.frag`，各自 `#define GYO_VISIBILITY_RANGE_DITHER_ON` 再 include 一般版（內建 shader 照名字嵌入、沒有 variant 表）；內建材質的 dither variant 由 `MaterialShaderOf(encoded, linear)` 照 `ShaderAbi::DitheredFragmentOf`（內建的六個 fragment shader 對到 dither 版的表）自己補上，所以材質檔的 `builtin` JSON（`MaterialLoader`）指名的內建 shader 也會漸變（2026-12-09 審查後；原本以兩個額外參數列出、材質檔那條路漏了）。
9. **`Mesh3DVaryingOf` 寫 `visibilityRangeDither = 0` 再呼叫巨集**：一般 variant 的 vertex 階段（Engine 的與材質的）也有確定的值，dither 的 fragment 退回配上一般 vertex 時整個畫。
10. **處理器版本 3 → 4**（`sdl_gpu.shader`，`plugins/sdl_gpu/CMakeLists.txt`）：輸出多了 dither variant，要重新處理；`ShaderData` 的檔案版本照 E0 的規則不動（dither 欄位 E0 已預留）。
11. **突變 25 個**（門檻 25），`tests/common/render/lod_fade_mutations.json`：shader 11、CPU 側 8、後端 5、variant 的選法 1。第 2.5 節預定而沒加的：`lodViewPosition` 填錯相機的（E0 的程式，`e0-lod-position` 守著）、處理器不編 dither variant（F2-T4 的 `[lf-processed-dither]` 直接判，不是漸變自己的決定）。
12. **既有判定的改動**（第 2.4 節的表以外；§14.4 式，合併前核准時請使用者看）：

    | 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
    |---|---|---|---|---|---|
    | `render.data` 的 `[e0-key-bad-dither]`（`tests/common/render/ShaderDataTests.cpp`） | variant 鍵裡 Engine 不認得的值拒收 | dither 1 改成認得（第 2.3 節第 4 點的設計本身；E0 寫這一案時就註明「F2's, not this Engine's yet」），輸入改成 dither 2 | 無 | dither 1 讀得進：`sdl_gpu.shaders` 的 `[lf-processed-dither]`；別的值照舊拒收：同一案 | `ShaderLoader.cpp` 的 `dither > 1` |
    | `sdl_gpu.shader_data` 的 `[e0-gs-variants]`、`[e0-gs-order]` | 處理器只編設定要的 variant、照鍵的順序 | 無：3 個改成 6 個是多了 dither 軸（每個多一份），順序照舊是鍵的順序 | 6 個的鍵與位置逐一判 | `[lf-processed-*]` | `ShaderTool.cpp` 的 `Process` |
    | `render.data` 的 `[rd-unlit-shaders]`、`[sm-shaders]`、`[sm-unlit]` | 內建材質的 shader 名字 | 無：原本的兩個照舊在表裡、照舊是那兩個名字 | 多判 dither 的兩個名字 | `sdl_gpu.lod_fade`（內建 unlit 的 dither variant 實際畫） | `Material.cpp`、`StandardMaterial.cpp` 的 `MaterialShaderOf` |
    | `render.data` 的 `[mf-file-builtin]`（`MaterialFileTests.cpp`，審查後加） | 材質檔的 `builtin` 照名字讀進 | 無：原本的兩個照舊、照舊是那兩個名字 | 多判 dither 的兩個名字 | `[lf-builtin-dithered*]`（`RenderTests.cpp`） | `Material.cpp` 的 `MaterialShaderOf`、`ShaderAbi::DitheredFragmentOf` |
    | `render.data` 的 `[rd-abi-instance]`（`ShadowTests.cpp`） | `Instance3D` 的排法與 ABI 一致、舊的 offset 不動 | 無：72 改成 76 是多了一個欄位，world、顏色、flags 的 offset 與 location 照舊判 | 多判 `visibilityRange` 的 offset 72、location 10 | `ShaderAbi.hpp` 的 `static_assert`、`sdl_gpu.lod_fade` | `RenderCommands.hpp` 的 `static_assert` |

13. **合併前審查後的修正**（2026-12-09；設計審查 Opus／high、純淨 Code Review Fable／high，處理見 dev_log）：
    - `MaterialShaderOf` 只收兩個名字，內建的 dither variant 照 `DitheredFragmentOf` 補（第 8 點）。
    - `Mesh3DVarying::fade` 改名 `visibilityRangeDither`（Bevy 的 `visibility_range_dither`）。
    - `ShadowPassFor` 加和 `Queue3d` 相同的斷言（漸變的 item 的索引在表內）。
    - 新判定：`sdl_gpu.lod_fade` 的 `[lf-origin]`（距離量到實例原點）、`[lf-normals-*]`（法線 prepass 照等級寫）、`[lf-game-dithered]`（處理器編的遊戲材質 dither variant 真的 discard；`test_material_tint.hlsl` 呼叫巨集）；`render.data` 的 `[lf-builtin-dithered*]`。
    - 對應的四個突變只在本機一次性跑過、沒有加進 catalog（catalog 已在門檻 25）；結果見 dev_log。
    - 第 3 點（抽取的先後）、第 7 點（兩級都畫只對顏色 pass）、RC-F2-4（節點位移）補了說明。

## 3. 段內的先後、和其他段會碰到的地方

**F1 與 F2 互不依賴**：同一個 PR、各自 commit（開卡指示）。照主會話排的先後，F1 在第 1 波，F2 在第 3 波（要 E0 與 C4）。F1 碰 image、asset 處理、新 Plugin、render 的貼圖與後端的上傳；F2 碰抽取、`Queue3d`、ABI 與 variant 的 dither 軸，不碰 visibility。共同的檔只有 `GPUDevice.cpp`（不同函式）與 `StandardMaterial.hlsli`（F1 改法線、F2 加巨集，不同行）。

**改基盤介面的部分（★，交主會話在核准時排先後）**：

| 介面（檔） | 本段誰改 | 可能同時改的段 | 說明 |
|---|---|---|---|
| ★ `ImageData`（`engine/modules/image/include/engine/image/ImageData.hpp`）、`image`／`ktx2` 的契約 | F1 | **C3**（skybox、IBL 的 cubemap 與浮點、BC6H） | F1 定格式與層；C3 在上面加 face／layer 與浮點格式。建議 F1 先，C3 照 F1 的形狀放寬 |
| ★ `TextureFormat`／`TextureDesc`／`TextureCreate`（`RenderTextures.hpp`） | F1 | **C3**（cube）、可能 **C1**（陰影的深度 target，`RenderTargetFormat`）、**D**（target 的格式） | F1 只動貼圖那半（`TextureFormat`、`TextureDesc`），不動 `RenderTargetFormat`／`RenderTargetDesc` |
| ★ `MaterialShader`／`ShaderData` 的 variant（`Drawables.hpp:246-254`、`ShaderData.hpp`、`ShaderLoader.cpp`、`ShaderTool.cpp` 的 `--process`） | **E0 定形狀**；F2 只加 dither 軸（vertex、fragment） | **E0**（形狀）、**C4**（prepass 軸） | 主會話已排：形狀只由 E0 落一次（`-render-e-q`），C4、F2 在上面加軸 |
| ★ 3D 的 vertex 資源排法與 view uniform（`Mesh3D.hlsli` 的 `Mesh3DView`、`ShaderAbi.hpp` 的 `Mesh3DViewUniform`） | **E0 定形狀**；F2 用一個 vertex storage buffer slot（range 表）、填 `lodViewPosition` | **E0**、**E1**（相機軸在同一個 uniform）、**C1**（陰影 view 的 LOD 位置） | 第 2.3 節第 6 點；主會話已轉 E 卡 |
| ★ `Instance3D`、`Mesh3DVarying`、`Mesh3DVertex`（`RenderCommands.hpp:162-169`、`ShaderAbi.hpp:78-89`、`Mesh3D.hlsli`） | F2（`Instance3D::visibilityRange`、`Mesh3DVarying::visibilityRangeDither`） | **E0**／**E1**（粒子的實例欄位）、**E2**、**D3**（motion vector 要上一幀的 world） | 新的值放最後的規則照舊；F2 在第 3 波，接在 E 段之後 |
| `depth.vert.hlsl`、`depth.frag.hlsl` | F2（dither variant：vertex 算等級、fragment discard） | **C1**、**C2**（陰影）、**C4**（prepass） | F2 在 C 段之後，照 C 段改過的深度 shader 加巨集 |
| `StandardMaterial.hlsli` | F1（法線 z）、F2（巨集） | **C1**（陰影取樣）、**C3**（IBL）、**C4**（AO） | 不同的行；合併時對一次 |
| `GPUDevice.cpp` | F1（貼圖、sampler）、F2（dither variant 的選法、range 表的上傳與 vertex storage buffer 的綁定） | C、D、E 全部 | 不同函式 |
| `Pipeline3d.cpp` 的 `Queue3d`、`BatchKey`；`Pipeline3d.hpp` 的 `Extracted3dItem(s)`；`RenderCommands.hpp` 的 `MeshGeometry`、`MeshDraw` | F2（表、索引、`crossfade`、`lodViewPosition`） | **E1**（粒子的鍵）、**D3**、**C1**（陰影 pass 的 `MeshGeometry`） | IN-1 的鍵 |
| `Drawables.hpp` 的 `VisibilityRange`（只改註解） | F2 | 無（大地圖線 S7 之後只用） | Q-F2-1 B 之後 F2 不改 `VisibilityModule.cpp`、`Visibility.cpp` |
| asset 處理的命令列契約（`build/asset_processing.py`、asset 頁第 10 節） | F1（Q-F1-2 A） | **C3**（IBL 的預先濾波工具也是處理器） | C3 的處理器照 v2 寫 |
| 新 `plugins/cvtt` | F1 | **C3**（BC6H 也在 cvtt） | C3 可以用同一個 Plugin 加處理器或擴充 `cvtt.texture` |

**大地圖線的交界**：S5 已量完（第 5.2.2 節：畫面時間沒有壓力）、S7（LOD 代理網格）延後。F2 只做「切換時漸變」的機制；S7 的代理網格（工具烘、另一個 asset、`VisibilityRange` 切換，大地圖宣告第 3 節第 79 行）做出來時直接用到 F2，不需要再改 Engine。`voxel_map` 的頂點壓縮（要材質的 vertex shader，RC-B1-2）與本段無關。

**外部原始碼**（本機沒有、未下載；實作時照 stb_image 的先例以 FetchContent 的 URL＋SHA-256 釘住，image 頁 I-6）：
- cvtt（`elasota/ConvectionKernels`，MIT；Godot 釘 `350416daa4e98f1c17ffc273b134d0120a2ef230`）——F1 要。本機只有 Godot `thirdparty/cvtt/` 的拷貝（Godot 加過 `patches/`）。
- 不需要：libktx（KTX2 自己讀寫）、bcdec（RC-F1-3 才要）、zstd（RC-F1-2 才要）、etcpak（cvtt 已涵蓋 BC5）。

## 4. 已定的選項（2026-12-03）

使用者在 side chat 決定，轉主會話記錄（HANDOFF `v8-arch-gyo2-render-f-q`，commit c3e0f989）。原話：「Q-F2-1 LOD 選 B。其他照建議」。題目的答案不等於動工前核准。

| 題 | 定的 | 落在 |
|---|---|---|
| **Q-F1-1** `ImageData` 要不要帶格式與 mip 層（image 頁 RC-IM2） | **A**：帶格式（`Rgba8`、`Bc7`、`Bc5`）與層；IM-2 改寫 | 第 1.3 節第 1 點 |
| **Q-F1-2** 帶了處理器的產品裡、不要壓縮的圖怎麼部署（改 #399 的命令列契約） | **A**：契約 version 2 加「原樣部署」（`--keep`） | 第 1.3 節第 6 點 |
| **Q-F2-1** 漸變的等級在哪裡算 | **B（和卡片建議的 A 不同，使用者自己的選擇）**：照 Bevy，range 表＋view 的 LOD 位置，vertex shader 算；VS-1 改成「剔除一處、等級另一處」 | 第 2.3 節第 1～3 點、第 2.6 節 VS-1 |
| **Q-F2-2** dither 的程式放在哪個 shader | **A**：照 Bevy，只有帶漸變 range 的實例用 dither variant；variant 表的形狀由 E0 定，F2 加軸 | 第 2.3 節第 4、6 點 |

**比過、沒選的**（12-02 稿的內容，留作紀錄）：
- Q-F1-1 B 另一個型別、C 載入時解回 RGBA8。
- Q-F1-2 B 全部轉成 KTX2、C catalog 加欄位。
- Q-F2-1 A `CheckVisibility` 一起算、寫在相機的 `FadingEntities`（維持 VS-1、CPU 可測）；C 在 `Queue3d` 算。
- Q-F2-2 B 所有材質都帶 dither（early-Z 的代價〔知；沒有量〕）。

**Q-F2-1 B 帶出來的、修訂 1 照它改的**：
- VS-1 改寫，加上守它的判定（第 2.6 節）。
- range 表的 vertex storage buffer slot 與 view uniform 的 `lodViewPosition`（第 2.3 節第 3 點），形狀由 E0 預留（第 6 點）。
- 等級的式子改用 GPU 的像素測試判（F2-T1、F2-T2、F2-T5）。
- dither variant 跟距離無關，只看「實體有沒有會漸變的 range」（照 Bevy；12-02 稿是「這一幀在漸變中」）。代價見 RC-F2-5。
- 撤回「等級和剔除同一個距離」：等級照 Bevy 用原點（RC-F2-4）。

**卡片判、和別家不同的（供知悉，可推翻）**：KTX2 不做 supercompression（Bevy 預設 zstd，RC-F1-2）；輸出 straight alpha（Bevy 預設 premultiplied，RC-F1-5）；`PngLoader` 在 CPU 產 mip（Bevy 用 GPU，RC-F1-6）；法線圖一律重建 z（Godot；Bevy 用旗標）；裝置不支援 BC 時不畫、計數、不在 CPU 解（Godot 用 bcdec，RC-F1-3）；編碼器用 cvtt、放在新 Plugin `plugins/cvtt`（Godot 的 BC7 編碼器）；range 表照材質的路每幀抽、只用 vertex storage buffer、零寬的一側明寫回 0（第 2.3 節的偏離表）。
