# 渲染管線 F 段「效能」小宣告（`v8-arch-gyo2-render-f`）

2026-12-02。Owner：渲染管線 F 段的任務卡（GYO2 主會話開）。**狀態：小宣告；交使用者的四題在第 4 節，動工前核准前不實作。**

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

### 1.3 設計（卡片判；第 4 節的 Q-F1-1、Q-F1-2 照建議 A 寫）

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
| 執行時產 mip 是 GPU 的 `MipGenerationJobs` | `PngLoader` 在 worker 執行緒以 CPU 產（和處理器同一個函式） | 一條上傳路（後端只認「有幾層就傳幾層」）；兩條路的 mip 相同；CPU 可測 | 一個純函式；代價是載入時間與 CPU 記憶體 1.33 倍（只有 `mipmaps: true` 的 PNG，開發用） |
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

## 2. F2 小宣告：LOD 漸變（`v8-arch-gyo2-render-f2`）

上段（`VisibilityRange` 的語意：margin 裡從「兩個都畫」變成漸變；資料形式：`Instance3D`、`Mesh3DVarying`；Q-F2-2 A 時另加材質 shader 的 variant）。實作者／審查者／驗證者 Opus／high、Opus／high、Opus。前置 B1（已合併）。

### 2.1 別家（原始碼）

- **〔源〕Bevy**：
  - 元件與語意：`VisibilityRange{start_margin, end_margin, use_aabb}`（`bevy_camera/src/visibility/range.rs:80`），文件的例子是高模 `[0,0)`／`[20,25)`、低模 `[20,25)`／`[70,75)`：前一級的 `end_margin` 就是下一級的 `start_margin`，「margin 裡從看不到漸漸變成看得到，用 dithering」（`:40-79`）；`abrupt`（`:137`）、`is_abrupt`（`:148`）、`is_visible_at_all`（`:159`）。
  - CPU：`check_visibility_ranges` 只判「看得到一點也算」（剔除）；渲染側 `RenderVisibilityRanges` 把每種不同的 range 存成一格 `vec4(start.start, start.end, end.start, end.end)` 的表（`bevy_render/src/view/visibility/range.rs:63-180`），實體帶表的索引；`entity_has_crossfading_visibility_ranges`（`:188`）＝不是 abrupt。
  - pipeline：不是 abrupt 的實體才加 `MeshPipelineKey::VISIBILITY_RANGE_DITHER`（`bevy_pbr/src/material.rs:1135-1140`；鍵位 `render/mesh.rs:3126`、shader def `:3721-3722`），其他實體的 shader 沒有這段碼。
  - shader：vertex 以實例的原點（`mesh_world_from_local[3]`）和 `view.lod_view_world_position` 的距離算一個等級（`render/mesh.wesl:93-95`、`mesh_functions.wesl:125-148`）：`[x, y)` 是 −16→0（漸入）、`[y, z)` 是 0、`[z, w)` 是 0→16（漸出），`round(…×16)`；fragment 以 4×4 的 ordered dither 表 discard（`pbr_functions.wesl:57-62,78-95`）。漸入的實體用負值、漸出的用正值，所以同一個距離上兩級的 discard 圖案互補。
  - prepass 也做（`prepass/mod.rs:586-587`、`prepass.wesl:168-170`、`pbr_prepass.wesl:51-52`）；陰影的 view 用相機的位置算 LOD（`bevy_render/src/view/mod.rs:1247-1262`、`ShadowLodOrigin`，`bevy_camera/src/camera.rs:840-854`）。
  - 表放 storage buffer，沒有時是 64 格的 uniform（`mesh_view_bindings.wesl:40-44`）。
- **〔知〕Godot**：`GeometryInstance3D` 的 `visibility_range_begin`／`end`＋`_margin`＋`fade_mode`（`self`／`dependencies`／`disabled`），漸變也是 dither 或 alpha。沒有讀原始碼，只當對照。

### 2.2 前提：誰要解決

| 項 | 前提 | 理由 |
|---|---|---|
| margin 裡每台相機每個實體的漸變程度 | **〔Engine〕** | 距離與相機只有 Engine 有；VS-1：看不看得到只由 `CheckVisibility` 決定 |
| 漸變程度進 GPU、內建材質與深度 pass 照它 discard | **〔Engine〕** | ABI（RD-4）與 pipeline 在 Engine 與後端 |
| 遊戲 shader 要不要做漸變 | **〔作者〕** | 遊戲 shader 呼叫 Engine 給的函式就有（Bevy 的自訂 shader 也要自己呼叫 `visibility_range_dither`） |
| 各級的網格（代理網格） | **〔作者〕**（工具；大地圖 S7） | 不在本批（第 2.9 節） |

### 2.3 設計（卡片判；第 4 節的 Q-F2-1、Q-F2-2 照建議 A 寫）

**例子**：大地圖 S7 之後，一個 region 有高模（`VisibilityRange{[0,0), [60,70)}`）與代理（`{[60,70), [400,420)}`），兩個實體在同一個位置。相機退到 65 m：`CheckVisibility` 算出高模漸出 8、代理漸入 −8，寫進相機的 `FadingEntities`；`Queue3d` 把等級放進兩個實例的 `Instance3D::fade`，兩個網格用材質的 dither variant 畫；畫面上每 4×4 個像素各占一半，沒有缺洞也沒有重疊。退到 75 m：高模被剔除、代理不在清單裡（等級 0），代理用一般的 variant 畫。

1. **等級由 `CheckVisibility` 算**（Q-F2-1 A；VS-1 照舊是「一處決定」）：
   - 純函式 `FadeLevel(const VisibilityRange&, float distance) -> std::int8_t`：照 Bevy 的式子（`mesh_functions.wesl:142-147`）——距離 ≥ `endMargin.start` 時 `16 × (d − endMargin.start) / (endMargin.end − endMargin.start)`，否則 `−16 + 16 × (d − startMargin.start) / (startMargin.end − startMargin.start)` 的那一段，`round` 後夾在範圍內；零寬的 margin 那一側沒有漸變（不除以 0：Bevy 是因為 abrupt 的實體不走這段 shader 才不會除）。
   - 距離照現在的剔除（`Visibility.cpp:34-43`：實體位置，`useAabb` 時盒心）——**和剔除同一個距離**（偏離 Bevy：Bevy 的 shader 一律用原點，`use_aabb` 只影響剔除）。
   - 新的相機推導元件 **`FadingEntities{std::vector<FadingEntity{entity, level}>}`**（EntityId 升冪；Bevy 沒有對應物，名字卡片判）：看得到、而且等級不是 0 的實體。`CheckVisibility` 和 `CulledEntities` 一起寫，**只在變了才寫**（VS-3；在 margin 裡相機一動就變，所以移動中幾乎每幀寫）。第一份同 `CulledEntities` 用延遲指令插入。`world_render` 登記、`camera_render` 抽成 `ExtractedCamera::fading`（同 `CulledEntities` 的路）。
2. **實例帶等級**（RD-4 改）：`Instance3D{world, color, fade}`，`fade` 是 `std::int32_t`（−16～16，0＝完整；72 bytes），vertex input 新的 location 放最後（`Mesh3D.hlsli` 的「新的值放最後」）。`Queue3d` 照相機的 `fading` 填每個實例的 `fade`（不在清單的 0）。同一個 draw 裡等級不同沒關係（等級是實例的）。
3. **shader**：
   - `Mesh3DVarying` 最後加 `nointerpolation int fade`；`mesh3d.vert`、`depth.vert` 照抄實例的值。
   - `Mesh3D.hlsli` 給 `VisibilityRangeDither(float4 position, int fade)`：Bevy 的 4×4 表與判斷原樣（`pbr_functions.wesl:57-62,78-95`）。
   - **variant**（Q-F2-2 A，照 Bevy 的 specialization；RC-B1-1 觸發）：材質的 fragment shader 多一個軸「dither」。巨集 `GYO_VISIBILITY_RANGE_DITHER(input)` 在 dither variant 裡呼叫上面的函式、在一般 variant 裡是空的；內建的 unlit、`StandardMaterial`、`StandardUnlit`、深度 pass 的 fragment 都在開頭寫它；遊戲 shader 照 ABI 寫它（不寫的話，dither variant 沒有 discard，margin 裡兩級都畫——就是現在的行為，不報錯、不加守衛）。
   - `MaterialShader` 從 `{encoded, linear}` 改成以 variant 鍵查的表（鍵＝顏色空間 × dither；RC-B1-1 的原文）；`ShaderData`（B2）的 variant 同樣多 dither 軸、檔案 version 加一；shader 處理器對 `use: material` 的每個 `variants` 項多編一份定義了 `GYO_VISIBILITY_RANGE_DITHER_ON` 的。全畫面 shader 不受影響。
   - 後端：draw 的實例裡有任何一個 `fade != 0` 就選 dither variant（`Queue3d` 在 draw 上記一個旗標，IN-1 的鍵加「有沒有漸變」，所以漸變中與不漸變的實例分成兩個 draw——Bevy 也是不同的 pipeline、不同的 batch）。只寫深度的 pass 同樣（`depth.frag` 與 `depth_dither.frag`）。
4. **`VisibilityRange` 的語意**（render 頁第 8.6 節、`Drawables.hpp:361-364` 的註解改）：「margin 裡兩個都畫」改成「margin 裡照等級 dither；同一個距離上相鄰兩級的圖案互補（前一級的 `endMargin` 等於下一級的 `startMargin` 時）；零寬的 margin 是硬切換」。`CulledEntities` 的判斷（`[start, end)`）不變。
5. **陰影與 prepass 的接點**（給 C1、C4）：等級是（相機、實體）的值，放在相機上。C1 的陰影 view 用哪台相機的 `fading`（Bevy：預設是相機自己，`ShadowLodOrigin` 可指定）由 C1 定；F2 只保證只寫深度的 pass 照實例的 `fade` discard。

**偏離 Bevy 的地方、理由與膠水**：

| Bevy | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| CPU 判剔除、GPU（vertex）算等級：range 表＋view 的 LOD 位置 | CPU 的 `CheckVisibility` 一起算等級，寫在相機上；GPU 只拿實例的等級 | VS-1（一處決定）；pass 是資料（RD-1），CPU 可測；SDL_GPU 沒有 bind group，range 表要另一個 uniform／storage 的 ABI | 一個推導元件＋實例多 4 bytes（Q-F2-1） |
| 等級的距離用原點，剔除用 `use_aabb` 的盒心 | 等級和剔除同一個距離 | 一個距離的定義；Bevy 的寫法會讓 `use_aabb` 的實體在漸變中途就被剔除 | 無 |
| variant 是執行時加 shader def | 離線編好的另一份（巨集），以 variant 表選 | 第 4.6 節的離線編（使用者沒有推翻的卡片判）；SDL_GPU 沒有 specialization constant（第 0.2 節） | variant 表（Q-F2-2） |
| 等級是 `i32` 的 flat varying | 同 | — | 無 |

### 2.4 判定（合併前）

- **F2-T1**（cpu，`render.visibility`）：`FadeLevel` 的表——margin 的兩端、中點、四分點對照 Bevy 的式子與 `round`；零寬的一側不除以 0；`useAabb` 的距離。
- **F2-T2**（cpu，`render.visibility`）：`FadingEntities` 只列看得到、等級非 0 的實體；兩台相機各算各的；被剔除的不列；沒變不寫（VS-3）；第一份延遲插入。
- **F2-T3**（cpu，`render.extract`、`render.pipeline3d`）：抽到 `ExtractedCamera::fading`；`Queue3d` 把等級填進實例；漸變中的與不漸變的同一個網格與材質分成兩個 draw，dither 旗標只在前者。
- **F2-T4**（cpu，`sdl_gpu.shaders`）：內建材質的 dither variant 資源數與 ABI 一致；處理器對 `use: material` 編出 dither variant、讀回的 `ShaderData` 有那一格。
- **F2-T5**（gpu，`sdl_gpu.lod_fade`，Lavapipe）：同一個位置兩個 quad（紅＝漸出、藍＝漸入），8×8 target：等級 ±8 時每個 4×4 區塊紅藍各 8 個、沒有背景色、沒有重疊（逐像素：互補）；±4／∓12 時 4 與 12；等級 0 的實例全畫。只寫深度的 pass 照等級留下深度（之後取樣深度，被 discard 的像素是清除值）。**精確比較**（4×4 的 dither 讓比例是整數；總宣告第 5.1 節寫的是「接近」）。
- **F2-T6**：既有測試照過（`render.*`、`sdl_gpu.*`、`object_fps_pvp.*`）；沒有 `VisibilityRange` 的畫面像素不變；第 2.5 節的突變全部 killed。

**既有判定的改動**（§14.4 式）：

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| 大地圖 S2 的 `VisibilityRange` 案（`VisibilityTests.cpp:176`） | margin 裡不被剔除 | 無：這一案只判剔除（`CulledEntities`），期待值不動；「margin 裡兩個都畫」原本沒有像素判定 | 互補（不缺不重，新的判定） | F2-T5 | 期待值不動 |
| 組 `Instance3D{world, color}` 的案（`Pipeline3dTests.cpp`、`sdl_gpu.pass3d` 等） | 實例的 world 與顏色 | 無：多一個欄位、值 0 | 無 | F2-T3 | 期待值不動，只改輸入 |
| B1／B2 組 `MaterialShader{encoded, linear}`、`ShaderData` variant 的案 | 照顏色空間選 variant | 無：表多一個軸，舊的兩格照舊 | 無 | F2-T4 | 期待值不動，只改輸入 |

### 2.5 測試與突變

- **測試**：`tests/common/render/VisibilityTests.cpp`（`render.visibility`）、`PipelineWorldTests.cpp`（`render.extract`）、`Pipeline3dTests.cpp`（`render.pipeline3d`）、`plugins/sdl_gpu/tests/SDLGPUTests.cpp`（`sdl_gpu.shaders`）、新 `plugins/sdl_gpu/tests/LodFadeTests.cpp`（ctest `sdl_gpu.lod_fade`，標籤 `gpu`）。
- **突變**：新 `tests/common/render/lod_fade_mutations.json`。改的條文：VS-1、新 VS-4、RD-4、RD-16、IN-1，共 5 條，**門檻 25**。預定的：等級的式子用 floor／漸入漸出的符號對調／零寬時除以 0（NaN 進等級）／用原點不用盒心；`FadingEntities` 列了等級 0 的／列了被剔除的／每幀都寫；`Queue3d` 不填 `fade`／填錯相機的；IN-1 的鍵不含漸變（兩種實例併成一個 draw）；後端不選 dither variant；4×4 表錯一格（互補破掉）；`depth_dither` 不 discard；variant 表的 dither 軸和顏色空間軸對調。約 14 個。
- **既有突變**（D184）：find 落在 `CheckVisibility`、`Sees`、`Queue3d` 的鍵與實例、`Instance3D`、variant 的選法、shader 處理器的 variant 迴圈的全部重跑。

### 2.6 DI 定稿（候選）

- **VS-1**（改寫）：哪些實體受剔除管、看不看得到、**漸變到哪一級**，只由 `visibility` 的 `CheckVisibility` 決定；renderer 只問「在不在清單裡、等級是多少」。
- **VS-4 漸變**（新）：margin 裡的等級照 Bevy 的式子（−16～16、和剔除同一個距離）；`FadingEntities` 只列看得到、等級非 0 的實體、只在變了才寫；相鄰兩級的 4×4 dither 互補。
- **RD-4**（補）：`Instance3D::fade`、`Mesh3DVarying::fade`、`VisibilityRangeDither` 與巨集。
- **RD-16**（補）：材質的 variant 表（顏色空間 × dither）。
- **IN-1**（補）：鍵加「有沒有漸變」。

### 2.7 RC

- **RC-F2-1**：dither 的顆粒在低解析度或靜止畫面上看得出來 → 配 TAA（D3）讓圖案逐幀轉（Bevy 的 dither 本來就預期和 TAA 一起用〔知〕），或加 alpha 漸變的選項（Godot 的 fade mode〔知〕）。
- **RC-F2-2**：`FadingEntities` 的寫入或抽取在大量 LOD 實體時成為主要成本 → 照 Bevy 把等級移到 GPU（range 表＋相機位置）。
- **RC-F2-3**：陰影要和相機不同的 LOD 原點 → `ShadowLodOrigin`（Bevy），C1 時看。

### 2.8 停止條件

- 實作要改 Kernel 或 camera 的推導元件以外的 camera 程式 → 停下回報。
- 沒有 `VisibilityRange` 的畫面的期待值必須改才能過 → 停下，不改期待值。
- 第 2.4 節的表以外，有既有判定要放寬或刪掉 → 停下，照 §14.4 式寫五點交使用者。
- Q-F2-2 的 variant 表和 C4（prepass）或其他段同時要改 `MaterialShader`／`ShaderData` 而形狀對不上 → 停下，交主會話統合（第 3 節）。
- 突變超過 25 → 停下報數量與理由。
- 時間超過估計的 1.5 倍，或單一問題超過 2 小時 → 停下回報。

### 2.9 不做

LOD 代理網格的烘焙與它的資產形式（大地圖 S7；本批的測試用兩個手做的 quad）；遮擋剔除、GPU 剔除（總宣告第 8 節）；alpha 式的漸變（RC-F2-1）；陰影的 LOD 原點（C1，RC-F2-3）；2D（`VisibilityRange` 只管 3D 相機，現況）。

### 2.10 估時

Q-F2-2 選 A：**16～24 h**（總宣告粗估 8～12 h；多出來的是 variant 表、`ShaderData` 的 version、shader 處理器）。選 B：10～14 h。

## 3. 段內的先後、和其他段會碰到的地方

**F1 與 F2 互不依賴**，可以並行；同一個 PR、各自 commit（開卡指示）。F1 碰 image、asset 處理、新 Plugin、render 的貼圖與後端的上傳；F2 碰 visibility、`Queue3d`、ABI 與 variant。共同的檔只有 `GPUDevice.cpp`（不同函式）與 `StandardMaterial.hlsli`（F1 改法線、F2 加巨集，不同行）。

**改基盤介面的部分（★，交主會話在核准時排先後）**：

| 介面（檔） | 本段誰改 | 可能同時改的段 | 說明 |
|---|---|---|---|
| ★ `ImageData`（`engine/modules/image/include/engine/image/ImageData.hpp`）、`image`／`ktx2` 的契約 | F1 | **C3**（skybox、IBL 的 cubemap 與浮點、BC6H） | F1 定格式與層；C3 在上面加 face／layer 與浮點格式。建議 F1 先，C3 照 F1 的形狀放寬 |
| ★ `TextureFormat`／`TextureDesc`／`TextureCreate`（`RenderTextures.hpp`） | F1 | **C3**（cube）、可能 **C1**（陰影的深度 target，`RenderTargetFormat`）、**D**（target 的格式） | F1 只動貼圖那半（`TextureFormat`、`TextureDesc`），不動 `RenderTargetFormat`／`RenderTargetDesc` |
| ★ `MaterialShader`／`ShaderData` 的 variant（`Drawables.hpp:246-254`、`ShaderData.hpp`、`ShaderLoader.cpp`、`ShaderTool.cpp` 的 `--process`） | F2（Q-F2-2 A） | **C4**（prepass：材質要不要另一個 prepass variant）、可能 **D2**（MSAA 不改 shader，〔未確認〕） | RC-B1-1 的「variant 表」只該有一個形狀。建議由先動的那一段定表的形狀、另一段加軸；或主會話先排一個只做表的小批 |
| ★ `Instance3D`、`Mesh3DVarying`、`Mesh3DVertex`（`RenderCommands.hpp:162-169`、`ShaderAbi.hpp:78-89`、`Mesh3D.hlsli`） | F2 | **E1**（粒子的實例化）、**E2**、**D3**（motion vector 要上一幀的 world） | 新的值放最後的規則照舊；同時改時 location 的順序要排 |
| `depth.vert.hlsl`、`depth.frag.hlsl` | F2（dither variant） | **C1**、**C2**（陰影）、**C4**（prepass） | C 段若改深度 pass 的 shader，要包含 F2 的巨集 |
| `StandardMaterial.hlsli` | F1（法線 z）、F2（巨集） | **C1**（陰影取樣）、**C3**（IBL）、**C4**（AO） | 不同的行；合併時對一次 |
| `GPUDevice.cpp` | F1（貼圖、sampler）、F2（variant 的選法） | C、D、E 全部 | 不同函式 |
| `Pipeline3d.cpp` 的 `Queue3d`、`BatchKey` | F2 | **E1**（粒子的鍵）、**D3** | IN-1 的鍵 |
| `VisibilityModule.cpp`、`Visibility.cpp`、`Drawables.hpp` 的可見性元件 | F2 | 無（大地圖線 S7 之後只用） | — |
| asset 處理的命令列契約（`build/asset_processing.py`、asset 頁第 10 節） | F1（Q-F1-2 A） | **C3**（IBL 的預先濾波工具也是處理器） | C3 的處理器照 v2 寫 |
| 新 `plugins/cvtt` | F1 | **C3**（BC6H 也在 cvtt） | C3 可以用同一個 Plugin 加處理器或擴充 `cvtt.texture` |

**大地圖線的交界**：S5 已量完（第 5.2.2 節：畫面時間沒有壓力）、S7（LOD 代理網格）延後。F2 只做「切換時漸變」的機制；S7 的代理網格（工具烘、另一個 asset、`VisibilityRange` 切換，大地圖宣告第 3 節第 79 行）做出來時直接用到 F2，不需要再改 Engine。`voxel_map` 的頂點壓縮（要材質的 vertex shader，RC-B1-2）與本段無關。

**外部原始碼**（本機沒有、未下載；實作時照 stb_image 的先例以 FetchContent 的 URL＋SHA-256 釘住，image 頁 I-6）：
- cvtt（`elasota/ConvectionKernels`，MIT；Godot 釘 `350416daa4e98f1c17ffc273b134d0120a2ef230`）——F1 要。本機只有 Godot `thirdparty/cvtt/` 的拷貝（Godot 加過 `patches/`）。
- 不需要：libktx（KTX2 自己讀寫）、bcdec（RC-F1-3 才要）、zstd（RC-F1-2 才要）、etcpak（cvtt 已涵蓋 BC5）。

## 4. 交使用者的選項

只列和 Bevy（主參考）不同、或會推翻之前決定的四題；第 1.3、2.3 節的偏離表其他各項是卡片判，可推翻。

1. **Q-F1-1 `ImageData` 要不要帶格式與 mip 層**（image 頁 RC-IM2：「點名的 Feature 需要 RGBA8 以外的排法……交使用者決定修還是重建」）：
   - **A（建議）**：`ImageData` 帶格式（`Rgba8`、`Bc7`、`Bc5`）與層（Bevy 的 `Image` 帶 `format`、`mip_level_count`，資料一份）。理由：#399 規定處理不改 `type`（asset 頁第 10 節），loader 的輸出型別跟著 `type`（AS-9）——處理過的 KTX2 還是 `image`，所以只能是 `ImageData`。代價：IM-2 改寫，3 個只吃 RGBA8 的讀者各加一行判斷（第 1.3 節第 1 點）。
   - **B**：另一個型別（例 `TextureData`，catalog 的 `type` 另一個）：IM-2 不動；但壓縮的圖要作者寫另一個 `type`，沒有處理器的產品就讀不到（PNG 的 loader 屬 `image`），材質的貼圖要同時收兩種型別。
   - **C**：載入時把 BC 解回 RGBA8：`ImageData` 不動，但 GPU 上還是 RGBA8，壓縮的目的（顯存、頻寬）沒了，只剩檔案小。
2. **Q-F1-2 帶了處理器的產品裡、不要壓縮的圖（UI、2D）怎麼部署**（改 #399 的命令列契約，使用者 11-30 核准的那一份）：
   - **A（建議）**：契約 version 2 加「原樣部署」的回答（`--keep`）；處理器照項目的 `settings`（沒有 `compress`、`mipmaps`）回它，PNG 照舊部署。對照 Godot 的 importer `keep`、Bevy 的 `AssetAction::Load`（每個 asset 自己選要不要處理）。代價：處理器的契約多一種回答、P4 的規則延伸。
   - **B**：契約不變：所有 PNG 都轉成 KTX2，不壓縮的寫成 RGBA8（沒有 zlib，檔案比 PNG 大好幾倍；例：1024² 的 UI 圖約 4 MB）。
   - **C**：catalog 項目加一個欄位（例 `"process": false`）由組裝判斷（最像 Bevy 的 meta）：改的是 catalog 的 Data Contract（AS-12，C++ 與 Python 兩邊），範圍比 A 大。
3. **Q-F2-1 漸變的等級在哪裡算**（VS-1：「看不看得到只由 `CheckVisibility` 決定」）：
   - **A（建議）**：`CheckVisibility` 一起算，寫在相機的 `FadingEntities`，GPU 只拿實例的等級。VS-1 照舊一處決定、CPU 可測。和 Bevy 的衝突點：Bevy 在 vertex shader 裡以 range 表算；膠水：一個推導元件、實例多 4 bytes。
   - **B**：照 Bevy：渲染側一張 range 表（uniform 或 storage）＋相機的 LOD 位置，vertex shader 算。等級的計算分到 GPU（VS-1 改成「剔除一處、等級另一處」），要新的 shader 資源 ABI，CPU 測不到式子。
   - **C**：`Queue3d` 以抽出的 `VisibilityRange` 與相機位置算（CPU、但在渲染 World）：不用新元件，但距離有兩個地方算（VS-1 拆開）。
4. **Q-F2-2 dither 的程式放在哪個 shader**：
   - **A（建議）**：照 Bevy，只有漸變中的實例用帶 dither 的 variant（RC-B1-1 觸發：`MaterialShader`／`ShaderData` 改成 variant 表，顏色空間 × dither；`ShaderData` version 加一）。理由：shader 裡只要有 `discard`，有的 GPU 就對整個 draw 關掉 early-Z（Apple 的 TBDR 是 hidden surface removal）〔知〕——放進所有材質，就是讓每一個不透明的 draw 為少數漸變中的實體付代價，和 F 段「效能」的目的相反。代價：B1／B2 的介面改形、估時多 6～10 h；**C4 的 prepass 可能也要 variant 軸，表的形狀要主會話統合**（第 3 節）。
   - **B**：所有材質的 fragment 都帶 dither（等級 0 直接 return）：不改 variant、改動最少；代價是上面說的 early-Z〔知；沒有量〕。
   - 不列的：「之後量到再改」——這一輪是建機制，保守的選項會被上層蓋住（`gyo2-mechanism-not-conservative`）。

**卡片判、和別家不同的（供知悉，可推翻）**：KTX2 不做 supercompression（Bevy 預設 zstd，RC-F1-2）；輸出 straight alpha（Bevy 預設 premultiplied，RC-F1-5）；`PngLoader` 在 CPU 產 mip（Bevy 用 GPU，RC-F1-6）；法線圖一律重建 z（Godot；Bevy 用旗標）；裝置不支援 BC 時不畫、計數、不在 CPU 解（Godot 用 bcdec，RC-F1-3）；編碼器用 cvtt、放在新 Plugin `plugins/cvtt`（Godot 的 BC7 編碼器）；漸變的距離和剔除同一個（Bevy 的 shader 用原點）。
