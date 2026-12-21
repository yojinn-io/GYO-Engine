<!-- batch: 2026_11_30_gyo2_render_b4_lights_pbr -->
# 2026-11-30 渲染管線線 B4：光與 PBR（`v8-arch-gyo2-render-b4`）

Owner：渲染管線線 B4 的卡片。分支 `claude/gyo2-render-b4`（從 `gyo2`），PR #396（base `gyo2`）。作者 Opus 5.5／high。宣告：[渲染管線宣告](../architecture/target/v2/render-pipeline-declaration.zh-Hant.md)第 19 節（19.12 是實作時補上的、19.13 是審查之後的修訂 1、19.14 是交使用者的新題）。

## 前提

- 使用者 2026-11-30 在主會話動工前核准「核准」（head `77c8ec3f`，HANDOFF `v8-arch-gyo2-render-b2-b4-punch-approved`）。先前在 side chat 定：Q-B4-1＝B（`StandardMaterial` 帶 `unlit` 旗標）、Q-B4-2＝B（打光後預設曲線 `SomewhatBoringDisplayTransform`）、Q-B4-3＝A（MikkTSpace 的參考實作，只從官方來源下載）（`-render-b4-q1-q3`）；卡片判六件照卡片判（`-render-b2-b4-self-judged`）。
- 突變數：宣告第 19.5 節逐條列的是 32 項，總數筆誤寫成 30（30→32）。照停止條件報主會話；主會話暫定 A（保留 32 個，README 第 8 點的門檻是 7 條 × 5＝35），待使用者確認（HANDOFF `-render-b4-mutations-32`）。使用者選 B 時拿掉 `lt-exposure-default` 與 `sm-base-format`。
- 算力分工（使用者 2026-11-30，`-linux-compute-render-b2-b4`）：建置、cpu、shader、突變、Lavapipe 的 gpu 在 Linux 主機 192.168.3.20 的 `~/Workspace/render-b4`（preset `ci-linux`、gcc-14，和 L1 linux-x64 同一路）；gpu 照 L1 的做法只指定 `lvp_icd.json`、Xvfb（`vulkaninfo` 確認只看到 llvmpipe）；Mac 只跑 Metal。Radeon 沒有用（沒有做效能量測）。
- 不碰：Kernel、net、object_fps_pvp 的程式、B2、B3。PvP 的畫面沒有變（沒有 `MeshMaterial3d` 的 `Mesh3d` 照舊畫 unlit；沒有遊戲開 `Hdr`）。

## 做了什麼

1. **render**：`Lights.hpp`（`DirectionalLight`、`PointLight`、`SpotLight`、`GlobalAmbientLight`、`AmbientLight`；`ExtractedLight`、`ExtractedLights`；`ExtractLight`、`AmbientOf`、`ViewLightingOf`、`LightsFor`）；`Drawables.hpp` 的 `Exposure`、`MaterialTexture::format`、預設曲線改 SBDT；`StandardMaterial.hpp` 與 `StandardMaterialOf`；`RenderCommands.hpp` 的 `Vertex3D::tangent`（48 bytes）、`ViewLighting`、`Pass3D::lighting`；`ShaderAbi.hpp` 的頂點 location 7／8、光的 ABI（`GpuViewLighting`、`GpuPointLight`、`LightingStorageBuffersAccepted`）、`StandardMaterialParameters`；`LightingLimits.h`（10／256，C++ 與 HLSL 共用）；`ImageKey` 帶格式；`MeshVertices` 帶 tangent、`SkinVertices` 先混矩陣、法線 `TransformNormal`（cofactor）、tangent `TransformTangent`。
2. **shader**：`Pbr.hlsli`（Bevy 的 BRDF）、`Lighting.hlsli`、`StandardMaterial.hlsli`、`StandardUnlit.hlsli`、`StandardMaterialParameters.hlsli`、`standard*.frag` 四個；`Mesh3D.hlsli` 的 vertex input 與 `Mesh3DVarying` 在後面加欄位；`mesh3d.vert` 為所有材質算世界的位置、法線、tangent。
3. **mesh_render**：`ExtractLights`；`Queue3dPasses` 給每台相機 `LightsFor`；`MeshRenderStatus::LightsDropped`。**camera_render**：`ExtractHdr` 改名 `ExtractCameraSettings`，多抽 `Exposure`。**world_render**：登記光、`Exposure`、`GlobalAmbientLight`。
4. **sdl_gpu**：vertex input 加 normal、tangent；每個有打光 draw 的 `Pass3D` 一對 storage buffer、每幀 cycle 上傳一次、第一個打光的 draw 綁上；選 variant 的 `VariantOf` 一處。四個新 shader 嵌進 Plugin。
5. **model**：`Mesh::tangents`、`Validate` 的新規則、`GenerateTangents`（MikkTSpace，同一個頂點的角拿到不同 tangent 時拆頂點）；adapter `src/adapters/mikktspace/`；`FbxSettings::tangents`（預設 true），產生在規則 4 之前；Data Contract `fbx` 第 2 版。
6. **third_party/mikktspace**：作者的 repo `mmikk/MikkTSpace`，commit `3e895b49d05ea07e4c2133156cfa94369e19e409`；`mikktspace.h` SHA-256 `17fc433894f24c73753d548086cc4d8c5c0379f4a6edfb98b5da243e4f0bc3d0`、`mikktspace.c` SHA-256 `de87e74107df766ce68108801262bd8d53899414236b59810509a8fc2a51e288`（同 ufbx 的做法：FetchContent 釘 commit＋hash；target 關掉警告，L1 的警告計數連 `_deps/` 都算）。
7. **文件**：render 頁（第 8.3、8.4、新 8.8 節、RD-4、RD-14、RD-16 的補充、新 RD-17、RD-18）、model 頁（第 2、3 節、MD-1、MD-2、MD-5、MD-6）、`config/modules.csv` 的兩個說明、宣告第 19.12～19.14 節。

## 測試

- `render.data`／`render.pipeline3d`（新 `tests/common/render/LightingTests.cpp`）：光與曝光的預設、光的抽取（前方、顏色解碼、candela、錐角）、view 的光（layers、視錐、range ≤ 0、排序、上限與計數、相機位置／曝光／曲線、自己的環境光）、`Queue3d` 帶相機的那一半、`StandardMaterialOf`（shader、貼圖的順序與格式、參數、旗標、unlit）、頂點與光的 ABI、`MeshVertices` 的 tangent、`TransformNormal`／`TransformTangent`、`SkinVertices`。`[tm-default]` 改期待 SBDT（宣告第 19.4 節的表）。
- `render.extract`（`PipelineWorldTests.cpp`）新兩案：抽出的光、曝光、環境光、`LightsDropped`；同一張圖兩種格式是兩張貼圖、一個材質的兩個網格是一個 draw。
- model：新 `TangentTests.cpp`（ctest `gyo_model_tangent_tests`：正立、鏡射、轉 90°、拆頂點、沒用到的頂點、讀不了的網格）；`Validate` 的 tangent 規則；`FbxLoaderTests.cpp`：`tangents` 設定、有 uv 的網格有 tangent（有 uv 面積的三角形的角正交於法線：範例檔有 uv 退化的面，MikkTSpace 給備用值）、關掉時沒有；`Bits` 多序列化 tangent。
- `sdl_gpu.shaders`：`standard*` 的資源數合 ABI。新 `sdl_gpu.lighting`（label `gpu`，`plugins/sdl_gpu/tests/LightingTests.cpp`）：方向光、點光、聚光、環境光各一案逐像素和 `PbrReference.hpp`（倍精度、照 Bevy 的式子）比、±2 byte；range 外與錐外只剩環境光；法線圖翻轉受光的一側、`flipNormalMapY`、沒有 tangent 時不套；非等比縮放的法線；ORM 的三個通道；曝光與 emissive 的權重、unlit 不乘曝光；`StandardMaterial{unlit}`；bytes 目標在 shader 裡 tonemap、Hdr 經 pass 只一次；sRGB 的 base 與 emissive 貼圖、實例色、兩面受光的背面、沒有法線的網格。

## 驗證

- **Linux 主機**（`ci-linux`、gcc-14）：全量建置，警告只有基準裡那一則（`stl_vector.h` 的既有 `-Wmaybe-uninitialized`）。實作中途 `std::optional` 當 vector 索引時 GCC 多報一則 `-Wmaybe-uninitialized`（誤報），改成 sentinel 後消失（第 19.12 節第 9 點）。
  - `ctest -L 'cpu|shader'` **271/271**；Lavapipe（只指定 `lvp_icd.json`、Xvfb）`ctest -L gpu` **14/14**（含 `sdl_gpu.lighting`）。審查的修訂之後重跑同樣的兩組：見下面「修訂 1 之後」。
  - 途中一次 model 的測試崩潰：tar 同步保留了 Mac 的修改時間，比基線建置的 object 舊，ninja 沒重編用舊 `ModelData.hpp` 編的 object（`Mesh` 的排法不一致）。之後同步一律 `tar -m`，再之後改成 push＋`reset --hard` 對齊。不是程式的問題。
- **Mac（Metal，SDL 的驗證開著，8×8 的小案）**：`sdl_gpu.shaders`、`pass3d`、`hdr`、`material`、`lighting` **5/5**（`69c259da`）。修訂 1 之後：見下。
- **修訂 1 之後**（`9d3f0f81` 之後的修正）：Linux `ctest -L 'cpu|shader'` **271/271**、Lavapipe `ctest -L gpu` **14/14**；Mac（Metal）`sdl_gpu.shaders`、`pass3d`、`hdr`、`material`、`lighting` **5/5**。
- **L1**：
  - 第一次：手動 dispatch run `46312590849`（head `69c259da`，實作）：windows-x64、macos-arm64 success；linux-x64 跑到一半時因為修訂 1 已經推上去而取消。
  - 第二次：run `46315795774`（head `61370fee`，修訂 1）：**windows-x64 failure**——警告計數擋下一則新的 MSVC C4456（`engine/modules/model/src/Tangents.cpp:37`：內層的 `made` 遮住修訂 1 加的外層 `made`）；macos-arm64 success；linux-x64 被新的 dispatch 取消。Apple clang 與 gcc-14 都不出這種警告，所以本機與 Linux 主機的建置沒看到。修正：外層改名 `generated`（`a49e1316`），Linux 上 model 的三個測試執行檔照過。
  - 第三次：手動 dispatch run `46318871932`（head `a49e1316`）：**success**，`L1 / windows-x64`、`L1 / macos-arm64`、`L1 / linux-x64` 三個 job 都 success（Linux 的 `-L gpu` 在 Xvfb＋Lavapipe 下跑，含 `sdl_gpu.lighting`）。之後只改這份 dev_log 時沿用這一次。

## 突變

- 新 `tests/common/render/lighting_mutations.json` 29 個、model 3 個（`md-tangent-sign`、`mf-no-tangents`、`md-tangents-count`），共 32（前提第 2 點）。既有突變照新程式改 find（守的性質不變）：`p2-filter-ignored`、`p3-skin-normal-unnormalized`、`g3-transform-world-ignored`、`g3-transform-order`、`p3-unbound-not-at-node`、`g3-colour-ignored`、`mb-ufbx-public`、`mt-linear-lanes-unwritten`、`mt-textures-reversed`、`gh-unlit-bytes`、`gh-3d-linear-flag-not-set`（#398）；`tm-default-method`（期待 SBDT）、`re-hdr-not-registered`（expect 的 System 名改成 `ExtractCameraSettings`）。
- D184 的範圍：新的、改寫的，加上 find 落在本批改動行前後 3 行、或殺它的測試案被改過的既有突變（這次照主會話的提醒把「殺它的測試被改」也選進來：`scratchpad` 的 `d184.py` 以 `git diff -U0 origin/gyo2` 算）。全部在 Linux 跑（GPU 的在 Xvfb＋Lavapipe），`run_mutations.py` 經 `python3 -B`。
- **第一輪**（`69c259da`，62 個）：lighting **20/29**，其他 33/33 除了 `gh-linear-flag-not-pushed` survived（基底的缺口，gyo2 之後由 #398 的 2D 線形旗標測試補上，merge gyo2 後重跑）。lighting 的 9 個是測試的寫法：逗號（4 個 survived）、沒標籤的 `REQUIRE`（2 個 wrong_failure）、`const char*` 的標籤印成「1」（3 個 wrong_failure）；修法在宣告第 19.13 節第 10 點。
- **第二輪**（修訂 1 之後、merge gyo2 之後，73 個）：**73/73 killed**——lighting 29/29、`render_mutations` 18/18、`phase` 3/3、`material` 5/5、`hdr` 9/9（含 `gh-linear-flag-not-pushed`、#398 的 `gh-3d-linear-flag-not-set`）、`instancing` 2/2、model 7/7。model 的 `mf-settings-unknown`、`mf-textures-setting-unread` 第一次 survived：settings 的測試名本批加了「and tangents」，它們的 `cases` 篩不到；改 `cases` 後重跑 killed（守的性質不變）。
- **突變數定案**：使用者 2026-11-30 確認 32 個（「照建議。」，HANDOFF `v8-arch-gyo2-render-b4-q4-mutations`）。修訂 1 多的 8 條判定由主會話判斷（使用者可推翻）：照「契約要補、逐欄細項不補」分，最多補 3 條，總數 35（門檻 35）。
  - 補（契約、別的判定抓不到）：`lt-no-range-kept`（RD-17 的條文「點光與聚光有範圍」；`[lt-no-range]`，別的光的判定都給了正的 range）、`lt-queue-no-camera`（`Queue3d` 的公開說明「pass 帶相機的那一半」；`[lt-queue-camera]`，抽取的判定經 `LightsFor` 覆蓋、抓不到）、`mf-tangents-setting-unread`（MD-6 的 settings；`[mf-tangents-off]`，別的 FBX 判定都開著 tangent）。
  - 不補：`[mf-settings-tangents]`（`tangents` 這個 key 的解析：和 `meshes`、`textures` 同一個迴圈與同一張對照表，`mf-settings-unknown`、`mf-textures-setting-unread` 守著同一段的寫法；`[mf-settings-tangents]` 的判定照樣在）；`[tg-unnamed]`（沒用到的頂點給 (1, 0, 0, 1)：逐欄的細項，那個頂點不會被畫，`Validate` 的有限檢查守著它不是 NaN）；`[gl-no-normal]`（沒有法線的網格的退路：壞輸入的處理，不是寫明的契約）；`[gl-double-sided]`（背面的法線反過來：`[sm-flags]` 守著旗標的打包（CPU），shader 那一行是 Bevy 的 `prepare_world_normal` 的照抄，像素判定在；要時加）；`[gl-textures-instance]`（貼圖的格式由 `sm-base-format`、`[sm-formats-*]` 守；實例色的解碼是 shader 裡的一個 `SrgbToLinear`，和 unlit 的 `LinearBytes` 同一個函式，`gh-decode-power` 守著那個函式）。
- **改名之後**（Q-B4-4＝A，`730d063a`）：`sm-no-tonemap-in-shader` 的 find 跟著改（`viewLighting[0]` → `viewBuffer[0]`）。D184 以上一個 head `4beef9bd` 為基準重算（find 落在改動行附近、殺它的測試被改）只有它；加上新的 3 個，Linux 上 **4/4 killed**。
- **Q-B4-4 之後的驗證**（`730d063a`，Linux、gcc-14）：增量建置 0 則警告，`warning_gate.py check --platform linux-x64` 通過（沒有 `::error`）；`ctest -L 'cpu|shader'` **271/271**、Lavapipe `ctest -L gpu` **14/14**。

## 設計審查與純粹 Code Review（修訂 1，宣告第 19.13 節）

- 設計審查（Opus／high）：Blocker 0、Should 3、Nit 5。純粹 Code Review（Fable／high）：高 2、中 10、低 10。報告在主 checkout `build/evidence/v8-arch-gyo2-render-b4/`。
- 處理：改了的 10 項、不改的理由與新 RC（RC-B4-11 改寫、RC-B4-12～15）在宣告第 19.13 節；交使用者的 Q-B4-4（view 的資料放哪）在第 19.14 節。
- 修訂 1 沒有再送純粹 Code Review。

## 已知缺口、沒跑的

- Windows D3D12 的 GPU 像素沒有驗（L1 的 Windows 只跑 cpu／shader）。
- `PbrReference.hpp` 和 `Pbr.hlsli` 是同一份 Bevy 式子的兩次抄寫；沒有 Bevy 實際跑出來的數值當錨點（本機沒有 Bevy 的執行環境）。
- Radeon（RADV）上的效能沒有量（沒有點名，要量時先問）。
- 鏡射的實例的剔除與兩面受光（RC-B4-14）、一台相機多個 `Pass3D` 時的光重複上傳（RC-B4-15）。
