# 圖片 Module（`engine/modules/image`）

更新：2026-12-09（渲染管線線 C3 `v8-arch-gyo2-render-c3`，C 段小宣告（冷庫 `docs/architecture/target/v2/render-c-shadow-environment-declaration.zh-Hant.md`）第 4.7 節：`ktx2` 第 2 版（cube、`Rgba16Float`）、工具用的 HDR 解碼 `GYO::ImageHdr`，IM-1、IM-2、IM-3 補）；2026-11-23（`v8-arch-gyo2-sdl-i`：SDL 線子批 I 新建；照 [SDL 總宣告](sdl-declaration.zh-Hant.md)第 10 節的 I 與 asset 宣告（冷庫 `docs/architecture/target/v2/asset-declaration.zh-Hant.md`） 5.4、5.11（使用者 2026-11-23「SDL 照建議核准」，HANDOFF `v8-arch-gyo2-sdl-declaration-approved`；stb_image 走 Module 這一側，`v8-arch-gyo2-sdl-q2-ufbx-stb-module`）。新 AGENTS（#296）下不另寫事前宣告；卡片自己判的取捨在第 5 節，**最終文字在合併前核准時定稿**）。2026-12-03 渲染管線 F1（`v8-arch-gyo2-render-f1`，[F 段分頁](render-pipeline-f-declaration.zh-Hant.md)第 1 節；使用者 Q-F1-1 A，HANDOFF `v8-arch-gyo2-render-f-q`）：`ImageData` 帶格式與 mip 層（RC-IM2 觸發，決定是修）、`png` 第 2 版的 settings、`ktx2` loader（第 6 節）、mip 的產生（第 7 節）。

## 一個例子

Object_Connect 進一關：節點的貼圖（`assets/textures/node/heart.png`，48×48 RGBA）是 catalog 裡 `type` 為 `image` 的項目。遊戲經 asset 請求 `Handle<ImageData>`；worker 讀檔、`PngLoader` 解成 RGBA8 的像素，store 共用這一份。渲染那一側（R2b）經 Extract 拿到 handle、讀 `ImageData`，照第 2 節的排法上傳成貼圖。Match（沒有視窗）、測試、工具載同一張圖不需要 SDL 或 GPU。

## 1. 位置與依賴

```text
GYO::Base ◄── GYO::Image ──► GYO::Asset（loader 介面）
                  │  └─(私有)─► GYO::Json（settings）
                  └─(私有)─► gyo_stb_image（只在 src/adapters/stb_image/）
```

- 函式庫（`library_only`），不進 World：連結恰好是 `GYO::Base`、`GYO::Asset`、`GYO::Json`、`gyo_stb_image`（IM-3）。不認得 SDL、World、渲染、產品。
- loader（`PngLoader`）由產品登記：在 `Configure` 經 `AssetLoaderRegistry::Register<PngLoader>()`，同 audio 的 `WavLoader`。忘了登記不是啟動錯誤，是請求時的 `Failed(NoLoader)`。
- 不需要預先登記：asset 宣告 5.4 舉的「貼圖的 loader 要等 render 的裝置建好」不成立——`PngLoader` 只解到 CPU 的像素，上傳 GPU 是 R2b 經 Extract 做的事。

## 2. 像素的排法（R2b 照這裡讀）

`ImageData` 是一種格式的 1～N 層（IM-2）：`Format()` 是 `Rgba8`、`Bc7`、`Bc5` 之一（Bevy 的 `TextureFormat` 的這三種），`LevelCount()` 是層數，`Level(i)` 是第 i 層的位元組，`Pixels()` 是第 0 層（只讀一層 RGBA8 的讀者照舊）。第 i 層是 `max(1, 寬 >> i)` × `max(1, 高 >> i)`，層與層在同一份緩衝裡、第 0 層在前（Bevy 的 mip-major，一個 layer）。層數最多是滿的 mip 鏈（`FullMipCount`＝`floor(log2(max(寬, 高))) + 1`）。下表是 `Rgba8` 的排法；`Bc7`、`Bc5` 是 GPU API 的 4×4 區塊格式：每塊 16 位元組，最上面一列的區塊在前、一列裡由左到右，一層 `ceil(寬/4) × ceil(高/4)` 塊（`LevelBytes`）；區塊格式的第 0 層寬高是 4 的倍數（D3D12 只建整塊的壓縮貼圖），較小的層照上面的式子可以不到 4；`Bc5` 只存兩個通道的資料，所以只能是 `Linear`。T 的字形圖集（`GlyphAtlas`）用同一套說法：`rowPitch`、row 0 是最上面一列。

| 項目 | 定的 |
|---|---|
| 每個像素 | 4 位元組，依序 R、G、B、A，各 8 位元（`std::uint8_t`） |
| alpha | straight（沒有預乘）。PNG 本身就是 straight；要預乘是 R2b 上傳或 shader 的事 |
| 原點 | 第 0 列是畫面**最上面**一列，每列第 0 個像素在最左邊：第一個位元組＝左上角＝貼圖座標 (0, 0)。載入時**不翻轉** |
| 列距 | `RowPitch()`＝`Width() × 4`，列與列之間沒有填充。像素 (x, y) 的第 c 個 channel 在 `y × RowPitch() + x × 4 + c` |
| 色彩空間 | `Srgb`（預設，彩色的圖）或 `Linear`（法線圖等資料）。只是標籤：位元組不換算。R2b 用它選 GPU 的格式（`*_UNORM_SRGB` 或 `*_UNORM`），照 Bevy `is_srgb` → `Rgba8UnormSrgb`／`Rgba8Unorm`（`bevy_image/src/image_texture_conversion.rs:56-75`） |
| 大小 | 寬、高各 1～16384（`PngLoader::kMaxDimension`）；`ImageData{}` 是 0×0 |

**上下顛倒（master 坑 17）**：master 的 SDL_ttf 文字上下顛倒，原因是 3D Y-up 的 quad（底 v=1）配上螢幕 top-left 的投影，修在後端 UV 轉換的單一邊界（`scale={w,−h}`、`offset={x,y+h}`），不在資料路徑補翻轉（主 checkout `build/evidence/gyo2-sdl-declaration/master-platform-survey.md` 第 17 條）。所以這裡定死「第一個位元組是左上角、不翻轉」，quad 的方向由 R2b 在它的 UV 轉換那一處處理；`stbi_set_flip_vertically_on_load` 不用（它也是全域狀態，asset AS-3）。

`ImageData` 是不可變的值：任何執行緒都能讀、在任何執行緒解構（asset AS-10 (c)）。`ImageData(width, height, colorSpace, pixels)` 讓 loader 以外的地方（R2b、工具）也能做一張一層的 `Rgba8`；`pixels` 的長度不是寬×高×4 是 Programmer Error（照 Bevy `Image::new` 的 assert）。`ImageData(width, height, colorSpace, format, levelCount, bytes)` 做多層或區塊格式的：寬或高是 0、層數是 0 或超過滿的 mip 鏈、位元組數不是各層 `LevelBytes` 的和、區塊格式的第 0 層寬或高不是 4 的倍數、`Bc5` 不是 `Linear`，都是 Programmer Error。

## 3. 圖片的 Data Contract（`image`／`png`）

**誰產生、誰讀**：任何能輸出 PNG 的軟體（繪圖軟體、Script、之後的工具），一樣有效；遊戲經 asset 讀，執行期讀原始檔、不需要 build 的產物（asset 決定 3）。工具要驗證自己的輸出就呼叫同一個 loader（只連 `GYO::Image`）。

**catalog 的項目**：

```json
{"id": "object_connect.node.heart", "type": "image", "path": "assets/textures/node/heart.png"}
{"id": "game.rock.normal", "type": "image", "path": "textures/rock_normal.png", "settings": {"colorSpace": "linear"}}
```

- `type`：`image`。`format`：`png`（副檔名推得出，可省）。
- `settings`（第 2 版）：可以不寫（＝`srgb`、一層）。成員都可以不寫：
  - `colorSpace`：`"srgb"`（預設）或 `"linear"`。
  - `mipmaps`（bool，預設 false）：為真時 loader 以 `GenerateMips`（第 7 節）給滿的 mip 鏈。
  - `normalMap`（bool，預設 false）：法線圖，`GenerateMips` 平均後再正規化；為真時 `colorSpace` 必須寫 `"linear"`（照 Bevy 的 `NormalMapMustBeLinear`）。
  - `compress`（bool，預設 false）：給處理器的要求（cvtt 的 `cvtt.texture`，[cvtt 頁](cvtt.zh-Hant.md)）；loader 收下、不用（沒經處理就是不壓縮）。
  - 其他成員、其他值、`normalMap` 配 `srgb` 都是 `BadSettings`（store 回 id 級的 `BadSettings`）。不認得的成員不忽略：之後加設定是放寬（加版本），不會改變已收內容的意思。catalog 項目的 `settings` 由處理器與 loader 共讀（asset 第 10 節）：不帶處理器的產品原樣部署 PNG，它的 settings 照樣是這一份。

**大小**（不是 loader 的規則）：經 store 載入時先判檔案大小，預設上限 64 MiB，產品可用 asset 的 `byteLimits` 依（`image`、`png`）覆寫；超過是 asset 的 `TooLarge`，loader 不被呼叫。

**檔案格式（`png` 第 1 版）**：PNG（ISO/IEC 15948）。loader 照下表的順序判，回第一條違反的碼（`PngLoaderCode`）：

| # | 規則 | 碼 |
|---|---|---|
| 1 | 至少 8 位元組，開頭是 PNG 的簽名 `89 50 4E 47 0D 0A 1A 0A` | `NotPng` |
| 2 | 簽名之後第一個 chunk 是完整的 `IHDR`（長度欄是 13、型別是 `IHDR`、內容與 CRC 都在檔案內）；寬、高都不是 0 | `BadHeader` |
| 3 | 寬、高都不超過 16384 | `TooLarge` |
| 4 | 其餘解得出寬×高的像素：色彩型別與位元深度是 PNG 有的組合、濾波型別 0～4、`IDAT` 的 zlib 串完整且夠長、調色盤圖有 `PLTE` | `Undecodable` |

- 規則 1～3 只讀檔頭，規則 4 交給解碼器（stb_image）。超過 16384 的檔不會被解碼。
- **收的**：五種色彩型別（灰階、RGB、調色盤、灰階＋alpha、RGBA）的每種合法位元深度；濾波 0～4；Adam7 交錯；`IDAT` 分成多個 chunk；`tRNS`。
- **都變成第 2 節的 RGBA8**：灰階 g → (g, g, g, 255)；灰階＋alpha → (g, g, g, a)；RGB → (r, g, b, 255)；調色盤 → 那一格的顏色，alpha 取 `tRNS` 的那一格、沒有就 255；灰階與 RGB 的 `tRNS` → 等於那個顏色的像素 alpha 0、其他 255。1、2、4 位元的灰階放大到 0～255（乘 255、85、17）。**16 位元取高位元組**（精度掉到 8 位元）。
- **不看的**：`gAMA`、`cHRM`、`sRGB`、`iCCP`（不做色彩管理，位元組照原樣；色彩空間只由 `settings` 定）、`pHYs`、文字與其他輔助 chunk；chunk 的 CRC 不查。
- **Version**：PNG 沒有 GYO 的版本欄，版本記在這一節（今天第 2 版：第 1 版只收 `colorSpace`；2026-12-03 F1 放寬，多收 `mipmaps`、`normalMap`、`compress`）。放寬（多收，例：保留 16 位元、多一個設定）時版本加一、`format` 名不變：舊執行檔拒收用到新功能的檔，內容與執行檔一起出貨、不另設協商。收窄、或改變已收內容的意思，用新的 `format` 名登記另一個 loader（AS-9）。同 audio 第 6 節。
- **標準寫法**（工具、腳本照這個寫）：8 位元 RGBA（色彩型別 6）、不交錯。Object_Connect 的貼圖就是這種（另有一張 8 位元 RGB 的 `white1x1.png`）。
- **範例**：`tests/common/image/contract/gradient_rgba_16x8.png`（`make_example.py` 用 zlib 的壓縮區塊、五種濾波寫的）；其餘的規則由 `PngLoaderTests.cpp` 以逐位元組產生的檔逐條驗。Object_Connect 的 11 張 PNG 在本機載過一次（dev_log），不放進 repo（圖的授權沒寫）。

## 4. 不在本 Module

- 上傳 GPU、取樣器（過濾、重複、取哪些 mip 層）、圖集：render（Bevy 的 `ImageSampler` 也是渲染才用，`bevy_image/src/image_loader.rs:149-151`）。mip 層的**產生**在本 Module（第 7 節）。
- 自動登記 loader 的登記單位：等 R2b 需要時再加（Bevy 的 `ImagePlugin` 做這件事；今天照 audio，產品自己登記）。
- PNG、KTX2（第 6 節）以外的格式（JPG、DDS…）：有點名的 Feature 時另加 loader（`kFormats` 或另一個 loader 類別）。Object_Connect 沒有用到（`NoviceResources/axis/axis.jpg` 是 KamataEngine 附的、遊戲不讀）。
- PNG 轉 KTX2（壓縮）：處理器的事，cvtt Plugin 的 `cvtt.texture`（[cvtt 頁](cvtt.zh-Hant.md)；外部編碼器只在工具，AGENTS §1.4）。本 Module 只給 `ktx2` 的讀與寫（`Ktx2Loader`、`WriteKtx2`）。
- 第三方授權告示：打包時附，在批次表後續（K 的 tools 線）。

## 5. 卡片照 L17 判的（不是使用者的話；可以推翻）

| # | 判的 | 根據 | 比過的 |
|---|---|---|---|
| I-1 | 只有一種像素排法（RGBA8），沒有 `PixelFormat` 欄位 | Object_Connect 全部是 8 位元；R2b 只要讀一種；Bevy 預設也把灰階、RGB 展開成 RGBA8（`expand_grayscale` 預設 true，`image_loader.rs:160-169`） | 照 Bevy 帶 `TextureFormat`（16 位元、灰階單通道）——沒有點名的 Feature，要時見 RC-IM2 |
| I-2 | `settings` 只有 `colorSpace`，預設 `srgb`；不認得的成員拒收 | Bevy 的 `is_srgb`（預設 true，`image_loader.rs:145-148`、`:176`）；PvP 的移植是 3D，法線圖要 linear；拒收讓之後加設定是放寬 | 不設 settings（照 audio 的 `WavLoader`，之後加會改變已收內容的意思）；照收忽略 |
| I-3 | 函式庫、不進 World，產品自己登記 loader | audio 的 `WavLoader` 先例；loader 不需要裝置（第 1 節） | 加 `world_image` 登記單位（SDL 總宣告第 3.3 節寫「依賴多半還要 world_asset」——今天沒有要放進 World 的東西） |
| I-4 | 型別名 `ImageData`，namespace `GYO::Engine::Image` | 和 T 的 `FontData` 同一個寫法；`Image::Image` 會讓類別遮住 namespace（命名規範 N13 的例外） | 照 Bevy 叫 `Image` |
| I-5 | 上限 16384×16384、檔案 64 MiB | Direct3D 12、Vulkan、Metal 都保證的 2D 貼圖最大邊；檔案上限同 `sound` | stb 的預設（2^24） |
| I-6 | stb_image 只抓 `stb_image.h` 一個檔（FetchContent 的 URL＋SHA-256），不 clone 整個 stb | 只用一個檔；釘 commit 的網址加 SHA-256，內容一樣不會動（asset 宣告 5.11 要的是釘 commit） | 照 yyjson 用 git clone |

## 6. 處理過的圖的 Data Contract（`image`／`ktx2`）

**誰產生、誰讀**：處理器（cvtt 的 `cvtt.texture`）在建置時以 `WriteKtx2` 寫，部署在來源的同一個相對路徑、部署的 catalog 項目 `format` 是 `ktx2`、沒有 `settings`（asset 第 10 節）；遊戲經 asset 讀（`Ktx2Loader`，帶 cvtt 的產品由 cvtt 的單位登記）。任何照下面的規則寫出的 KTX 2.0 檔一樣有效。

- `type`：`image`。`format`：`ktx2`。`settings`：沒有，或空物件；其他都是 `BadSettings`。
- **大小**：預設上限 256 MiB（4096×4096 的 `Rgba8` 連 mip 約 90 MiB），產品可用 asset 的 `byteLimits` 覆寫。

**檔案格式（`ktx2` 第 2 版）**：KTX 2.0（Khronos）的一張 2D 圖或一個 cube（六個正方形的面）。loader 讀固定欄位（不加第三方，IM-3 的連結不變），照下表的順序判，回第一條違反的碼（`Ktx2LoaderCode`）：

| # | 規則 | 碼 |
|---|---|---|
| 1 | 至少 12 位元組，開頭是 KTX 2.0 的識別碼 `AB 4B 54 58 20 32 30 BB 0D 0A 1A 0A` | `NotKtx2` |
| 2 | 檔頭、index 與 level index 都在檔案內；`levelCount` ≥ 1；寬、高都不是 0；`pixelDepth` 0、`layerCount` 0、`faceCount` 1 或 6（6 時寬＝高） | `BadHeader` |
| 3 | `vkFormat` 是 `R8G8B8A8_UNORM`(37)、`R8G8B8A8_SRGB`(43)、`R16G16B16A16_SFLOAT`(97)、`BC5_UNORM_BLOCK`(141)、`BC7_UNORM_BLOCK`(145)、`BC7_SRGB_BLOCK`(146) 之一 | `UnsupportedFormat` |
| 4 | `supercompressionScheme` 是 0（沒有） | `Supercompressed` |
| 5 | 層數不超過滿的 mip 鏈；區塊格式的第 0 層寬高是 4 的倍數；每一層的 offset 與長度在檔案內、長度＝該層照格式算的大小乘面數（第 2 節） | `BadLevels` |
| 6 | 寬、高都不超過 16384 | `TooLarge` |

- 格式與色彩空間只由 `vkFormat` 定（`_SRGB` → `Srgb`，其餘 `Linear`）。`R16G16B16A16_SFLOAT` 是 `Rgba16Float`（每像素 8 位元組、四個 half float、線性的光，C3 的天空與環境光）。cube 的每一層是六面照 +X、−X、+Y、−Y、+Z、−Z 接著放（KTX 2.0 與 Bevy 的 mip-major），`ImageShape::Cube`、`Face(level, face)`。data format descriptor、key/value 資料、`typeSize` 不看。
- **寫法**（`WriteKtx2`）：檔頭、index、level index、基本的 data format descriptor（Khronos Data Format 1.3：RGBSDA、BC5 或 BC7 的模型，BT.709，sRGB 或 linear 的轉換，straight alpha；half float 的 `typeSize` 2、有號浮點的樣本）、沒有 key/value 與 supercompression 資料；各層從最小的那層開始存，每層的 offset 是 lcm(4, 區塊位元組數) 的倍數、中間補 0（KTX 2.0 的 mip padding）。同樣的圖，同樣的位元組。
- **第 1 版到第 2 版**（2026-12-09，渲染管線 C3）：多收 cube 與 `R16G16B16A16_SFLOAT`（放寬；規則 2 與 3 跟著改，舊執行檔拒收這兩種）。
- **不收、留給別批的**：array、3D；BC6H；zstd 等 supercompression（F 段 RC-F1-2）；BasisLZ、UASTC。要時是放寬（版本加一）。
- **範例**：`tests/common/image/contract/bc7_srgb_8x8_4levels.ktx2`、`rgba16f_cube_4x4_3levels.ktx2`（`make_ktx2_example.py` 照規格另外寫的，和 `WriteKtx2` 無關）；`Ktx2LoaderTests.cpp` 讀它，也驗 `WriteKtx2` 寫同一張圖得到同樣的位元組；其餘的規則以逐位元組產生的檔逐條驗。

## 7. mip 的產生（`GenerateMips`）

處理器（離線）與 `PngLoader`（`mipmaps: true`，執行時、worker 執行緒）呼叫同一個純函式，所以兩條路的 mip 逐位元相同；只用整數運算（法線圖每個像素另有一次正確捨入的平方根與除法），所以每個平台也相同。

- 輸入是一層的 `Rgba8`；輸出是同一張圖帶滿的 mip 鏈（第 0 層不變）。區塊格式、多層的圖、`normalMap` 配 `Srgb` 是 Programmer Error。
- 每一層由前一層 2×2 平均（box filter）；奇數邊的最後一列或一行併進前一格（5 寬的層得 2，第二格是 3 行的平均）。
- `Srgb` 的顏色通道照線性光平均：8 位元 sRGB 經表轉成 16 位元的線性值，層與層之間留著線性值，每層再轉回最近的 sRGB 位元組（照 bytes 平均會讓遠處變暗；Godot 照 bytes 平均）。alpha 與 `Linear` 的通道照值平均。
- `normalMap`：各分量當 `2 × byte − 255`，在框內加總（平均的方向）、正規化、轉回位元組（Godot 的 renormalize）；加總是 0 時是 (128, 128, 255)。alpha 照值平均。

## Design Invariants

條號用 IM-（asset 宣告的 RC-IM1 已用這個前綴）。

1. **IM-1 stb_image 只在一個 adapter。** `stb_image.h` 只被 `engine/modules/image/src/adapters/stb_image/` 與 `third_party/stb_image/` 的實作檔 include；`gyo_stb_image` 只被 `gyo_image` **私有**連結，標頭不出現在任何 `include/` 下（AGENTS §1-4）。編譯設定照 asset 宣告 5.11（`STBI_ONLY_PNG`、`STBI_NO_STDIO`、`STBI_NO_HDR`、`STBI_NO_LINEAR`、`STBI_NO_FAILURE_STRINGS`、`STBI_MAX_DIMENSIONS=16384`），放在 `gyo_stb_image` 的 PUBLIC 定義，實作與 adapter 看到同一份。守衛：設定時的檢查 `gyo_expect_image_links`（`tests/common/image/CMakeLists.txt`：連結恰好那四個、`gyo_stb_image` 不在 `gyo_image` 的 INTERFACE 連結裡；照 json 的 J-1、J-6）；別的 target 沒有 stb 的 include 路徑，include 了就編不過；「沒有別的 target 連 `gyo_stb_image`」靠審查。 **C3 補**：工具（建置時的處理器，如 render 的 `render.ibl`）要讀 Radiance HDR（`.hdr`），另一個單位 `gyo_image_hdr`（`GYO::ImageHdr`，`HdrDecode.hpp` 的 `DecodeHdr`，實作在同一個 adapter 目錄的 `StbHdrDecode.cpp`）自己編一份 stb_image：只開 HDR（`STBI_ONLY_HDR`、`STBI_NO_STDIO`、`STBI_NO_FAILURE_STRINGS`、`STBI_MAX_DIMENSIONS=16384`）、`STB_IMAGE_STATIC`（符號不出檔，和 `gyo_stb_image` 同在一個工具裡也不衝突），include 路徑只借 `gyo_stb_image` 的、不連結它（不拿到它的 `STBI_NO_HDR`）。執行時的單位不連結它（`.hdr` 沒有 loader）。守衛另加 `gyo_expect_links(gyo_image_hdr GYO::Base)`；解碼由 `ibl_bake.process` 的 `[ib-deterministic]`（從 HDR 檔烘）、`[ib-bad-source]` 測。
2. **IM-2 圖的排法。** `ImageData` 是一種格式（`Rgba8`、`Bc7`、`Bc5`）的 1～N 層，第 0 層最大、每層照格式算大小（第 2 節）；`Rgba8` 的排法照舊（straight alpha、第 0 列在最上面、不翻轉、列距＝寬×4）；區塊格式的第 0 層寬高是 4 的倍數；色彩空間只是標籤，`Bc5` 只有 `Linear`。守衛：「PngLoader gives RGBA8, the top row first, rows packed (section 2)」「reads a file from a real encoder」「ImageData: pixels that do not fill width by height by 4 are a Programmer Error」、`ImageDataTests.cpp` 的五案（每層大小、層的順序與 `Pixels()`、Programmer Error、區塊格式的第 0 層不是整塊、空圖的第 0 層）；突變 `im-size-unchecked`、`tests/common/image/texture_mutations.json` 的 `tx-level-bytes-as-rgba8`、`tx-block-no-ceil`、`tx-pixels-last-level`、`tx-mip-count-short`、`tx-block-part-image`。 **C3 補**：格式多 `Rgba16Float`（每像素 8 位元組、只有 `Linear`）；`ImageShape`（`Plane`／`Cube`），cube 是正方形、每層六面照 +X、−X、+Y、−Y、+Z、−Z 接著放，`Face(level, face)` 取一面。守衛：`ImageDataTests.cpp` 的 cube 與 half float 案、`Ktx2LoaderTests.cpp` 的 cube 範例。
3. **IM-3 中立、沒有裝置。** `GYO::Image` 的連結恰好是 `GYO::Base`、`GYO::Asset`、`GYO::Json`、`gyo_stb_image`：沒有 SDL、渲染、World、產品名。守衛：`gyo_expect_image_links`；中立靠審查。 **C3 補**：`GYO::ImageHdr` 的連結恰好是 `GYO::Base`（守衛同上）。
4. **IM-4 圖片的 Data Contract。** `image`／`png` 的規則、先後、轉換、settings 與 Version 在第 3 節；`image`／`ktx2` 的在第 6 節；`GenerateMips` 的規則在第 7 節（處理器與 `PngLoader` 共用）；手寫、腳本、工具產生的一樣有效；loader 是純函式（沒有 World、時鐘、全域可變狀態——不讀 stb 的失敗原因、不設翻轉旗標），只連 `GYO::Image` 就能呼叫。守衛：`PngLoaderTests.cpp` 的每條規則各一案（每個條件）、規則的先後、每種色彩型別與位元深度、濾波、Adam7、不看的 chunk、settings、「gives the same image for the same bytes, on any thread (AS-3)」「through the asset store」兩案；「settings version 2」案；`Ktx2LoaderTests.cpp` 的每條規則各一案、規則的先後、各格式、settings、契約範例與 `WriteKtx2`；`MipTests.cpp`；突變 `texture_mutations.json` 的 `tx-mips-*`、`tx-normals-*`、`tx-odd-edge-dropped`、`tx-png-*`、`tx-normalmap-*`、`tx-ktx2-*`。

### Replacement Criteria

下列任一成立時，不再修補，交使用者決定修還是重建。

1. **RC-IM1**（asset 宣告第 13 節定的）：不可信來源的圖成為 Feature，或 stb_image 的缺陷影響我們的內容，就換 adapter。
2. **RC-IM2**：點名的 Feature 需要 RGBA8 以外的排法（保留 16 位元或浮點、單通道省記憶體、GPU 壓縮格式），`ImageData` 要帶格式——讀它的每一處都要改。**2026-12-03 觸發（F1 的 GPU 壓縮格式），使用者選修（Q-F1-1 A）**：`ImageData` 帶格式與層；三個只讀一層 `Rgba8` 的讀者不改：`boot_logo` 與 `voxel_map_editor` 自己以預設的 settings 呼叫 `PngLoader`（一層 `Rgba8`）；Object_Connect 只登記 `PngLoader`，輸出一定是 `Rgba8`，帶 `mipmaps` 時 `Pixels()` 仍是第 0 層。宣告原本要各加一行「不是一層 `Rgba8` 就當作圖不能用」，因為這三處拿不到別的排法而不加（AGENTS §3：不加防誤用的守衛）。浮點、cube 是 C3 的放寬。
3. **RC-IM3**：整檔讀進來再整張解碼放不下（串流、分塊、mip 層），或解碼的時間超出載入的預算。
