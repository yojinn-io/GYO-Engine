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
- L1（render 側之後）：<!-- 結果出來後補 -->

## 突變

- 新的：`tests/common/image/texture_mutations.json` 20 個（image 13、render 7）、`plugins/cvtt/tests/mutations.json` 5 個、`tests/common/assembly/mutations.json` 3 個，共 28 個（門檻 30）。
  - image 13/13、cvtt 5/5、assembly 的新 3 個在 22/22 裡。
  - assembly 第一輪存活 1 個（`ap-keep-entry-rewritten`）：只有 keep 的 catalog 照原樣複製，測試分不出；補「keep 的項和處理過的項並存」一案後被殺。
  - render 7 個：第一輪 6/7，`tx-render-bc7-srgb-swapped` 是 wrong_failure——測試把 `const char*` 的 tag 交給 doctest 的 `CAPTURE`／`CHECK_MESSAGE`，印成「1」，expect 對不上。改成 `std::string` 後 2/2（連同用同一案的 `tx-render-bc5-decoded-drawn`）。gpu 的 4 個（`tx-render-level0-only`、`-max-lod-unset`、`-mipmap-nearest`、`-normal-file-z`）在本機 Metal 被殺。
- 既有的（D184）：find 落在本批改動處的照新程式改字（守的性質不變）：`im-colorspace-dropped`、`im-unknown-member-accepted`、`im-size-unchecked`、`ap-copy-dropped`、`ap-source-deployed`、`ap-p4-unchecked`、`tm-srgb-sampled-as-bytes`、`gp-update-ignored`、`p2-filter-ignored`。image 19/19、assembly 22/22。render 那一段的重跑：find 改字的 3 個與 find 落在改動行上的 `gt-srgb-as-unorm`（BC 格式加在同一個 switch），4/4 killed（`gt-srgb-as-unorm` 在本機 Metal）。
- `docs/architecture/target/v2/scripts/render_mutations.json` 的 `p2-new-life-kept`、`g3-cull-front-cw` 在 origin/gyo2 上就已對不上（B3、C1 改過那幾行），不是本批造成的；沒有改。
- 合併前在背景完整跑一次全部的 catalog（D184）。
