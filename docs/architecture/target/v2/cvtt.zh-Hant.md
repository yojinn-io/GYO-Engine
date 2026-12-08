# cvtt 的 Plugin（`plugins/cvtt`）

更新：2026-12-03（新頁，渲染管線 F1 `v8-arch-gyo2-render-f1`）。由來：[F 段分頁](render-pipeline-f-declaration.zh-Hant.md)第 1 節（使用者 2026-12-03 Q-F1-1 A、Q-F1-2 A，HANDOFF `v8-arch-gyo2-render-f-q`；動工前核准 HANDOFF `v8-arch-gyo2-approve-415-420`）。**最終文字在合併前核准。**

Owner：架構。

## 一個例子

PvP 的牆貼圖 `textures/wall_D.png`（1024×1024）、`wall_N.png`、`wall_ORM.png`，catalog 三項：

```json
{"id": "object_fps_pvp.wall.d", "type": "image", "path": "textures/wall_D.png", "settings": {"compress": true, "mipmaps": true}}
{"id": "object_fps_pvp.wall.n", "type": "image", "path": "textures/wall_N.png", "settings": {"colorSpace": "linear", "normalMap": true, "compress": true, "mipmaps": true}}
{"id": "object_fps_pvp.wall.orm", "type": "image", "path": "textures/wall_ORM.png", "settings": {"colorSpace": "linear", "compress": true, "mipmaps": true}}
```

Client 帶 `cvtt`：建置時組裝把三張交給 `cvtt.texture`，部署的是同一路徑的 KTX2（BC7 sRGB、BC5、BC7 linear，各 11 層），部署的 catalog 項目 `format` 是 `ktx2`、沒有 `settings`。UI 的圖（`settings` 沒寫 `compress`、`mipmaps`）處理器回「原樣部署」，照舊是 PNG。執行時 `cvtt` 的單位已經登記了 `Ktx2Loader`，遊戲照舊以 id 請求。不帶 `cvtt` 的產品三張照原樣部署成 PNG，`PngLoader` 讀，`mipmaps: true` 讓它在 worker 執行緒上產 mip。

## 1. 列與選擇

- `config/plugins.csv` 的 `cvtt` 列：放進 World 的 Plugin（`library_only=no`），依賴 `image`。單位 `CvttPlugin` 不放進任何 World（`Build` 什麼都不做），只在 `Configure` 登記 `Ktx2Loader`（產品的 buffer 有 asset 的 loader 登記表時；被拒是啟動錯誤 CV-E1）。照 `sdl_audio` 登記 `WavLoader` 的先例。
- 為什麼是放進 World 的 Plugin：處理器只給帶它的單位的產品用（asset 第 10 節的 `UNIT`），產品以 `gyo_product_units(... PLUGINS cvtt)` 帶它；`library_only` 的 Plugin 產品選不到（[ink 頁](ink.zh-Hant.md)第 1 節的「未解決」，這裡走它的 (b)）。帶了 `cvtt` 的產品部署的是 KTX2，所以讀 KTX2 的 loader 由同一個單位登記，產品不會帶了處理器卻讀不到它的輸出。
- 沒被選的時候不 configure，cvtt 不下載、不建（SDL-2 的機制）。被選的途徑是產品的 `PLUGINS` 與 `GYO_PLUGINS`（CI 的 test preset 用 `ALL`）。

## 2. 處理器 `cvtt.texture`

`gyo_register_content_processor(NAME cvtt.texture VERSION 1 UNIT cvtt TYPE image FROM png TO ktx2 COMMAND <工具> --process)`。image Module **不**呼叫 `gyo_require_content_processor`：PNG 有執行期的 loader，不帶 `cvtt` 的產品原樣部署 PNG。

每一項的 `settings` 就是 image 的 `png` settings（第 2 版，[image 頁](image.zh-Hant.md)第 3 節；以 `PngLoader::ParseSettings` 讀，和執行期的 loader 同一份規則）：

| settings | 結果 |
|---|---|
| `compress`、`mipmaps` 都不是真 | 原樣部署（命令列契約 version 2 的 `--keep`）；不解碼來源（工具照命令列讀進 `--input`，讀不到是失敗） |
| 只有 `mipmaps` | `Rgba8` 帶滿的 mip 鏈（`GenerateMips`，和 `PngLoader` 的 `mipmaps: true` 逐位元相同） |
| `compress` | 每一層壓縮：`normalMap` → `Bc5`，其餘 → `Bc7`（色彩空間照 `colorSpace`）；`mipmaps` 時先產 mip |

- `settings` 不是 `png` 的 settings → `BadSettings`；來源不是 `PngLoader` 讀得了的 PNG → `BadSource`；`compress` 而第 0 層寬高不是 4 的倍數 → `NotWholeBlocks`（訊息帶尺寸；D3D 要求區塊格式的第 0 層是整塊〔知〕；2 的冪次不強制，那是美術規格的事）。工具印出失敗、回 1，不寫輸出。
- 小於 4×4 的 mip 層照 Godot 重複邊緣的像素補滿區塊。
- 輸出以 image 的 `WriteKtx2` 寫，寫之前以 `Ktx2Loader` 讀回、和要寫的圖相同才寫（image 頁第 3 節：工具驗自己的輸出就呼叫同一個 loader）。不寫 `--output-settings`（`ktx2` 沒有 settings）、不寫 `--dependencies`（只讀來源）。
- alpha 照舊 straight（IM-2）。同樣的來源與 settings，同樣的位元組（同一個平台；cvtt 在 x86 用 SSE2、其他平台用純量的程式，跨平台不保證相同〔知〕）。
- 編碼的設定照 Godot（`modules/cvtt/image_compress_cvtt.cpp:166-212`）：`Flags::Default | BC7_RespectPunchThrough`，法線圖另加 `Uniform`，BC7 的 plan 是 quality 5。

## 3. 目錄與建置

```
plugins/cvtt/
  CMakeLists.txt                      cvtt 的取得、四個 target、處理器的登記
  include/plugins/cvtt/CvttPlugin.hpp 單位
  src/CvttPlugin.cpp                  登記 Ktx2Loader（不連 cvtt）
  src/TextureProcess.{hpp,cpp}        一項的處理（settings → 原樣部署或圖）
  src/TextureTool.cpp                 工具的 main：命令列、讀寫檔（經 GYO::IO）
  src/adapters/cvtt/CvttEncode.*      cvtt 只出現在這裡（CV-1）
  tests/                              處理與單位（C++）、工具的命令列（Python）
```

- `gyo_cvtt_kernels`：cvtt 的原始碼（`ConvectionKernels_*.cpp`，不含 single-file 版，照 Godot 的檔案清單），警告關掉。
- `gyo_cvtt`（`GYO::Cvtt`）：產品連的單位，只連 `GYO::Orchestration` 與 `image`，**不連 cvtt**。
- `gyo_cvtt_texture`：處理與 adapter，私有連 `gyo_cvtt_kernels`；工具與測試連它。
- `gyo_cvtt_texture_tool`：工具。在主建置裡以目標的工具鏈建（偏離宣告寫的「照 sdl_gpu 的 shader 工具以 ExternalProject 另建」：工具連 `GYO::Image`、`GYO::Asset`、`GYO::IO`，另建要在 host build 裡重建這些 Module；shader 工具另建是因為它要 SDL_shadercross 與 DXC）。交叉編譯時以 `GYO_CVTT_TOOL_EXECUTABLE` 給 host 上的執行檔，沒給是 configure 錯誤。
- **cvtt 的取得**：FetchContent 以上游 `elasota/ConvectionKernels` 在 commit `350416daa4e98f1c17ffc273b134d0120a2ef230`（Godot `thirdparty/cvtt` 的版本）的 tarball（239,853 位元組）＋SHA-256 `955df000fff2480962509bfbea767bb1c53b5b29883aba94ad832ad42f075803` 釘住（照 stb_image 的先例，image 頁 I-6；下載與釘住經使用者 2026-12-03 同意，HANDOFF `v8-arch-gyo2-render-c1-copy-f1-cvtt`）。MIT。Godot 對它打的補丁只動 BC6H（`thirdparty/cvtt/patches/0001-revert-bc6h-reorg.patch`），F1 不用。

## Design Invariants

1. **CV-1 cvtt 只在一個 adapter。** cvtt 的標頭與呼叫只出現在 `plugins/cvtt/src/adapters/cvtt/`；`gyo_cvtt_kernels` 只被 `gyo_cvtt_texture` 私有連結；產品連的 `gyo_cvtt` 不連 cvtt。工具只經 asset 處理的命令列契約交接（AGENTS §1.4、§1.7）。守衛：別的 target 沒有 cvtt 的 include 路徑，include 了就編不過；連結靠審查。
2. **CV-2 處理的規則。** 第 2 節的表與失敗：settings 是 image 的 `png` settings、原樣部署的條件、格式與色彩空間、層、整塊的規則、讀回才寫。守衛：`plugins/cvtt/tests/TextureProcessTests.cpp`（格式、原樣部署、拒絕、同樣的位元組、BC7 的品質下限）、`test_texture_tool.py`（命令列）；突變 `plugins/cvtt/tests/mutations.json`。
3. **CV-3 帶 cvtt 的產品讀得到 KTX2。** 單位在 `Configure` 登記 `Ktx2Loader`。守衛：「a Product carrying it reads ktx2 images」案。

## Replacement Criteria

1. **RC-CV1**：cvtt 的 BC7 品質或速度成為問題（例：1024 的圖處理超過數秒、半透明邊緣看得出色塊）→ 換編碼器（bc7enc_rdo、Compressonator），只換 adapter。
2. **RC-CV2**：要跨平台逐位元相同的輸出（例：CI 的快取跨平台共用）→ 固定 cvtt 的純量路徑，或只在一個平台處理。
3. 其他的見 F 段分頁第 1.7 節（RC-F1-1 其他平台的格式、RC-F1-2 zstd、RC-F1-5 premultiplied）。

## 範圍的限界

- BC6H、cube、浮點（渲染管線 C3；cvtt 也有 BC6H，C3 可以在這裡加處理器或擴充 `cvtt.texture`）。
- ASTC、ETC2（RC-F1-1）；zstd（RC-F1-2）。
- 美術資產本身的轉換與 Object_PvP 的 catalog 改寫：PvP 卡照模式配置接（帶 `PLUGINS cvtt`、catalog 加 `compress`／`mipmaps`）。
