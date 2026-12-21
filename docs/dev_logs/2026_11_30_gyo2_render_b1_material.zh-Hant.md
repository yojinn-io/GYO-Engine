<!-- batch: 2026_11_30_gyo2_render_b1_material -->
# 2026-11-30 渲染管線線 B1：材質（`v8-arch-gyo2-render-b1`）

Owner：渲染管線線 B1 的卡片。分支 `claude/gyo2-render-b1`（從 `gyo2`），PR #392（base `gyo2`）。作者 Opus 5.5／high。宣告：[渲染管線宣告](../architecture/target/v2/render-pipeline-declaration.zh-Hant.md)第 17 節（17.11 是實作時補上的）。

## 前提

- 使用者 2026-11-30 在主會話動工前核准「#392 核准」（head `b4b4f25f`，HANDOFF `v8-arch-gyo2-render-b1-approved`）：Q-B1-1＝A（混合、深度、cull、貼圖放進材質；沒有材質的 `Mesh3d` 用自己的欄位畫內建 unlit，`-q1`）、Q-B1-2＝A（材質是資料，`-q2`）、卡片判的四件（每幀的值不留 GPU 物件、合批比內容、unlit 是獨立的內建材質、材質檔與具名參數在 B2，`-self-judged`）、variant 以目標的顏色空間選且離線編（`-approved`）。
- 不碰：Kernel（#387）、object_fps_pvp 的物品／裝備／換槍（I1、#384）、B2～B4。PvP 的程式沒有改（沒有 `MeshMaterial3d` 的 `Mesh3d` 照舊畫）。

## 做了什麼

1. **render（資料）**
   - `ShaderId` 與新 `RenderShaders.hpp`：`Named(name)` 從 1 起、同名同 id、不重用，空名＝`ShaderId{}`；`NameOf(id)`。`render_world` 登記、`PutIfAbsent`。
   - `RenderCommands.hpp`：`ExtractedMaterial{encoded, linear, parameters, textures}`；`Draw3D::texture` 換成 `Draw3D::material`（`Pass3D::materials` 的索引）；`Pass3D::materials`；`PassFullscreen::shader` 換成 `ShaderId`（RC-A2-3 的前一半）。
   - `Drawables.hpp`：`MaterialShader`、`MaterialTexture`、`Material3d`、`UnlitMaterial(...)`、`MeshMaterial3d`（`shared_ptr<const Material3d>`；null＝沒有）；`Mesh3d` 的註解寫明「有材質時 image、filter、blend、深度、cull 不用」。
   - `Pipeline3d`：`MaterialOf`、`ExtractMaterial`（貼圖經 `RenderImages`，有一張沒好就 nullopt；shader 名字經 `RenderShaders`）、`AddMaterial`（以值去重）；`Extracted3dItem::material`、`Extracted3dItems::materials`；IN-1 的 `BatchKey` 的 `texture` 換成 `material`；`Queue3d` 多收材質、把 draw 用到的照第一次用到的順序抄進 `Pass3D::materials`。新 `src/Material.cpp`。
   - `ReadsOf`：3D 的 draw 取材質的每張貼圖（白的不算）。
   - `Compose`：`ComposePasses`、`TonemappingPass` 多一個 `RenderShaders&`；`camera_render` 的 `ComposeCameraPasses` 多一個 `ResMut<RenderShaders>`。
   - `ShaderAbi.hpp`：材質的 ABI（`kMaterialFirstTextureSlot`、`kMaterialParametersSlot`、`kMaterialLinearTexturesAtMost`、`LinearColourSlotOf`、`MaterialUniformBuffers`）；`kMesh3DTextureSlot` 拿掉（材質的取代它）。`LinearColour.hlsli`：`GYO_LINEAR_COLOUR_REGISTER`（有參數的材質定成 b1）、`LinearTexel(texel, i)`、`LinearBytes`。
2. **mesh_render**：`ExtractMeshes3d` 多讀 `MeshMaterial3d` 與 `ResMut<RenderShaders>`；混合、深度、cull 取所選材質的。`world_render` 登記 `MeshMaterial3d`。
3. **sdl_gpu**
   - `Pipeline3D` 的鍵：`MeshColour{fragment, format, blend}`（`space` 拿掉：它決定的就是選哪個 shader）。
   - 每個 draw：照目標的 `ColourSpace` 選材質的 shader（沒有那一種、或沒有那個名字 → 不畫、計 `skippedDraws`、`lastRefusal`）；斷言 sampler 數、uniform 數（`MaterialUniformBuffers`）、參數是 16 的倍數、線性目標上最多 4 張貼圖；貼圖從 slot 0 綁（和上一個 draw 相同不重綁）；push 參數（slot 0）；線性目標 push `LinearColourUniform`（參數之後的 slot，lane i＝貼圖 i 是不是線性取樣）。
   - fragment shader 的快取（全畫面 pass 與材質共用，以 shader、不以 id）；`ShaderOf(ShaderId)` 經 `RenderShaders::NameOf` 再 `FindShader`。內建 unlit 的兩個 shader 不再開機時建；裝置的格式取所有內建 shader 的交集。
   - `GPUDevice::Submit`／`Capture` 多一個 `const RenderShaders&`；`GPUSubmit` 多讀 `Res<RenderShaders>`。`PassLabels.hpp` 的名稱經 `NameOf` 寫 shader 名字。
4. **文件**：宣告第 17.10 節末（核准、variant 一件標成已定）、新第 17.11 節；render 頁（更新行、第 8.3 節的資料與 shader 與 `Mesh3d`、IN-1、RD-4、RD-12、新 RD-16、RC 指到 RC-B1-1～6）；本 dev_log。

## 測試

- `render.data`（`RenderTests.cpp`）新三案：`RenderShaders`（`[rd-shaders-*]`）、3D pass 讀材質的每張貼圖（`[rd-pass-reads-material]`）、`UnlitMaterial` 的形狀與預設（`[rd-unlit-*]`）。
- `render.pipeline3d`（`Pipeline3dTests.cpp`）新一案：值相同的材質是一份（`[in-material-value]`）、只差參數的是兩個 draw（`[in-parameters-apart]`）、pass 的材質一份一個、draw 指對、只用到一部分的 pass 從 0 起（`[p3-pass-materials-*]`）。
- `render.extract`（`PipelineWorldTests.cpp`）新一案：沒有 `MeshMaterial3d` 的 unlit 預設與 `Mesh3d` 的狀態、兩個同圖同狀態是一份、有材質時取材質的 shader／參數／貼圖／狀態、`Mesh3d` 的圖不載入、貼圖沒好不畫（`[mt-*]`）。
- `sdl_gpu.shaders`（`MaterialTests.cpp`）新一案：unlit 與測試的材質 shader 的資源數合材質的 ABI（`[gm-abi-*]`）。
- 新 `sdl_gpu.material`（label `gpu`，`MaterialTests.cpp`）四案：參數不同的材質各自的像素、一個 draw 的實例各自的顏色；兩張貼圖的順序、只差 shader 的是另一個 pipeline、內建 unlit；Hdr 中間圖上用線性 variant、經 `None` 和不帶 Hdr 的差 ≤ 1、第二張貼圖照自己的 lane；沒有那一種 shader、沒有那個名字的不畫、計一次。測試的 shader 四個（`test_material_tint`、`_tint_linear`、`_two`、`_two_linear`）。
- **既有判定的改動**（第 17.4 節的表；只改輸入，期待值不動）：`[in-texture-apart]` → `[in-material-apart]`（同一個性質：另一張貼圖＝另一個材質）；`render.pipeline3d`、`sdl_gpu.pass3d`／`hdr`／`phases`／`pass2d`／`timing` 裡組 `Draw3D`／`PassFullscreen` 的案改成材質與 `ShaderId`；`[tm-names-shader]`（pass 的名稱）多傳一張 `RenderShaders`（第 17.11 節第 2 點）；`[tm-pass-shader]` 經 `NameOf` 比名字。沒有放寬或刪掉任何判定。

## 驗證

- **本機**（macOS、Intel；preset `test`，本工作樹自己 configure；cmake／ninja 用絕對路徑）：全量建置成功（`ninja -k 0` 結束碼 0，四個測試 shader 編進測試的表）。`ctest -L 'cpu|shader'` **270/270**。
- **本機 GPU（Metal，SDL 的驗證開著，8×8 的小案）**：`sdl_gpu.pass2d`、`pass3d`、`targets`、`phases`、`hdr`、`material`、`timing` **7/7**——沒有材質的 3D 像素不變（`pass3d`、`hdr` 的期待值沒動）。`sdl_gpu.budget`（量測）、`sdl_gpu.frames`（要開視窗）沒跑。
- **修訂 1 之後**（`431ac1b1` 之後的修正）：`render.*`、`sdl_gpu.*`（去掉 `budget`、`frames`）20/20；`ctest -L 'cpu|shader'` 重跑 **270/270**。
- **L1**：見下面「L1」。

## L1

- **第一次**：手動 dispatch run `46288202135`（head `880eff71`，已併進 gyo2 的 `0f403e0b`）：**failure**。linux-x64 success、macos-arm64 success、**windows-x64 failure**。原因：#389 剛併進 gyo2 的警告計數擋下兩則新的 MSVC 警告 C4458（區域變數或參數遮住類別成員），基準裡 `GPUDevice.cpp` 的 C4458 是 0 則：
  - `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:986`：`BeginFrame` 的參數 `frameShaders` 遮住成員 `State::frameShaders`。
  - `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:1346`：`RecordMeshes` 的區域變數 `fragment` 遮住成員 `State::fragment`（2D pass 的 shader）。
  - 本機（Apple clang）不出這種警告，所以本機的建置沒看到。
- **修正**：改名，不用 pragma、不動基準。`BeginFrame` 的參數改成 `frameNameTable`（同 `DrawFrame` 的參數）；材質的 shader 改叫 `shader`（同 `RecordPassFullscreen` 的區域變數）。find 因而改寫的突變 3 個（`tm-frames-not-counted`、`tm-unmapped-recorded`、`mt-no-shader-not-counted`）。本機 `render.*`、`sdl_gpu.*`（去掉 `budget`、`frames`）20/20；重跑相關突變 10/10 killed（`gpu_debug` 的 3 個、`GPUDevice.cpp` 裡材質的 6 個、`gh-unlit-bytes`）。
- **第二次**：手動 dispatch run `46293491147`（head `682fe5b8`）：**success**。`L1 / windows-x64`、`L1 / macos-arm64`、`L1 / linux-x64` 三個 job 都 success（Linux 的 `-L gpu` 在 Xvfb＋Lavapipe 下跑，含 `sdl_gpu.material`）。之後只改這份 dev_log 時沿用這一次。

## 突變

- 新 `tests/common/render/material_mutations.json`：**20 個**（宣告列 18 個裡「鍵不含材質」「選 variant 不看 `ColourSpace`」兩個是既有突變的改寫；多出的：pass 的材質一份一個、沒有那種 shader 不計數、有材質時狀態取 `Mesh3d` 的（設計審查 N1））。改的條文 RD-16、IN-1、RD-4、RD-12，共 4 條，門檻 20（README 基準 8）以內；每個的 `what` 寫了別的抓不到的錯。沒加的：資源數的斷言（Programmer Error，不加擋誤用的守衛）。
- 既有突變的改寫（find 落在本批改的行，守的性質不變）：`in-key-texture` → `in-key-material`（expect `[in-material-apart]`）；`gh-unlit-bytes`（expect `[gh-unlit-linear]`）；`gh-srgb-decoded-twice`、`gh-bytes-texel-not-decoded`（find 移到 `LinearTexel`）；`g3-texture-ignored`、`g3-texture-missing-not-counted`、`re-alpha-writes-depth`、`tm-label-shader-dropped`、`tm-timing-not-named`、`tm-frames-not-counted`、`tm-unmapped-recorded`、`tm-timing-not-begun`、`cp-hdr-tonemapping-whole`。
- D184 的範圍：新的、改寫的，加上 find 落在本批改動行前後 3 行的既有突變 48 個（`render_mutations.json` 16、`instancing` 10、`hdr` 11、`gpu_debug` 5、`phase` 6）。全部在本機跑（GPU 的在 Metal，SDL 的驗證開著），`run_mutations.py` 經 scratchpad 的 Python 驅動、每個目錄 7200 秒逾時，跑完 `git status` 只有本批的改動。
- **第一輪**（`431ac1b1`）：78 個，**76 killed、2 wrong_failure**：`gh-srgb-decoded-twice`、`gh-bytes-texel-not-decoded`——突變拿掉 `LinearTimes` 讀 `linearColour` 的那一句，DXC 剝掉沒用到的 cbuffer，unlit 線性 shader 的 uniform 變 0 個、撞上資源數的斷言（設計審查 S1 說的情形），失敗在斷言、不在 expect 指的像素判定，所以不算 killed。
- **第二輪**（修訂 1 之後）：79 個（加 `mt-material-state-ignored`），**79/79 killed**：材質 20/20、`instancing` 11/11、`hdr` 13/13、`gpu_debug` 10/10、`render_mutations` 19/19、`phase` 6/6。
- **當掉（macOS 的 .ips，主會話問的）**：突變期間 `gyo_sdl_gpu_tests` abort 5 次，都是 `GYO_ASSERT`；只有 expect 是那句斷言時才算 killed。
  - 第一輪 01:52～01:53（`hdr` 的 runner）3 次：`gh-unlit-bytes` 1 次（當時 expect 是資源數的斷言 → killed；修訂 1 改回像素判定）、`gh-srgb-decoded-twice` 1 次、`gh-bytes-texel-not-decoded` 1 次（這兩個 wrong_failure，不算 killed）。
  - 第一輪 01:55、第二輪 02:07（`gpu_debug` 的 runner）各 1 次：`tm-timing-not-begun`（expect 就是 `RecordPasses` 的那句斷言 → killed）。
  - 第二輪 `hdr` 的三個不再 abort（修訂 1 之後選錯 shader 不撞斷言，由像素判定抓到）。
  - 01:46 的 `gyo_sdl_tests` 不是突變：`ctest -L 'cpu|shader'` 裡的既有測試 `sdl.unattended_assertion`（故意觸發 SDL 的斷言、process 結束；它只保證 SDL 不跳對話框，macOS 的「quit unexpectedly」照跳），和本批無關。

## 設計審查與純粹 Code Review（修訂 1，宣告第 17.12 節）

兩份審查都對 `8843d3d1..431ac1b1`（報告在主 checkout `build/evidence/v8-arch-gyo2-render-b1/`，不在 git）：設計審查（Opus／high，general-purpose：Blocker 0、Should 5、Nit 6）、純粹 Code Review（Fable／high，`pure-code-reviewer`：高 2、中 5、低 4）。

| 項 | 處理 | 理由與做法 |
|---|---|---|
| 設計 S1＋純淨 H2 的補充（線性 variant 一定要宣告 `LinearColourUniform`） | 採用 | 沒有貼圖、用不到 lane 的線性 variant 不必宣告它：後端接受「參數的數」或「參數＋1」兩種 uniform 數，有宣告才 push（AGENTS §1.10：作者不被綁）。`ShaderAbi::MaterialUniformBuffers` 改成 `MaterialUniformBuffersAccepted` |
| 設計 S2（和 Bevy 的對照寫錯一半） | 採用（文件） | Bevy bindless 時 batch set 比 `material_bind_group_index.group`（slab），`slot` 進每個實例的 `MeshUniform`（`bevy_pbr/src/render/mesh.rs:2941-2960`）：值不同的材質也可以同一個 draw；Godot 有 `instance_geometry_set_shader_parameter`（`servers/rendering/rendering_server.h:782`）。宣告第 17.3 節的引文標更正，RC-IN1 補上「大量實體各自帶材質值 → 每實例的參數 slot」的條件（第 17.12 節） |
| 設計 S3＋純淨 M3（以值去重 O(N·M)、`MaterialOf` 每幀複製） | 不改，RC 寫明 | 使用者核准「從簡單的做法起步，之後真的變慢再改」（`v8-arch-gyo2-render-b1-self-judged` 第 1 件）；RC-B1-4 改寫成寫明演算法：以 hash 為鍵的每幀索引、`MaterialOf` 不複製、unlit 直接組 `ExtractedMaterial` |
| 設計 S4（`gh-unlit-bytes` 被斷言殺、`[gh-unlit-linear]` 沒有突變） | 採用 | S1 之後 bytes 的 shader（0 個 uniform）在線性 target 上被接受、不再撞斷言，`gh-unlit-bytes` 的 expect 改回 `[gh-unlit-linear]`（像素） |
| 設計 S5＋純淨 H2（資源數不符用 assert） | 不改，RC 新增 | B1 的材質由 C++ 組，同全畫面 pass（A2）是 Programmer Error；材質來自檔案（B2）或熱重載（B3）時是資料錯誤 → 新 RC-B1-7：改成 draw 跳過、計數、`lastRefusal` |
| 設計 N1（有材質時取材質狀態沒有突變） | 採用 | 新突變 `mt-material-state-ignored`（`material_mutations.json` 共 20 個，門檻 20 以內） |
| 設計 N2、N3＋純淨 M1（`ShaderId` 每 draw 以名字找、成員指標、表一路傳） | 部分 | `ShaderId` 是核准的設計（RC-A2-3）。每個 draw 以名字線性找改成：一幀開頭照 id 解析一次成 `vector<const EmbeddedShader*>`（`FrameShaders`），draw 以索引取；成員指標換成這張解析好的表（仍是一幀期間有效，以名字留、不跨 World）。`Named` 不改名（同 `RenderTextures` 的動詞、第 17.3 節的名字） |
| 設計 N4（`linearTarget` 兩個來源） | 採用 | push 處用同一個 `linearTarget` |
| 設計 N5（`Mesh3D.hlsli` 裡的 `meshTexture`） | 不改 | 拿掉要改 A4 的 unlit 與 A2 的檔案；沒有貼圖的材質靠 DXC 剝掉沒用到的資源可以過（S1 之後 uniform 也一樣），記在已知缺口 |
| 設計 N6＋純淨 L1（測試的 `Use` 重複 `AddMaterial`） | 採用 | 測試改用 `AddMaterial` |
| 純淨 H1（每個材質要手寫兩個 variant、ABI 隨位置變） | 不改 | variant 以顏色空間選、離線編是使用者核准的（`-approved`）；「一份原始碼加 define 編兩次」是 B2 的遊戲 shader 建置登記（第 17.9 節）；4 張的上限是 RC-B1-3。測試 shader 的 `saturate` 不一致照改（線性的不 clamp 是對的：線性 target 可以超過 1；bytes 的 `saturate` 拿掉，目標本來就 clamp） |
| 純淨 M2（`Mesh3d` 的六個欄位） | 不改 | 使用者定 Q-B1-1＝A |
| 純淨 M4（`RecordMeshes` 每 draw 解析材質） | 不改 | 每個 draw 的解析只有幾個比較與綁定；先準備再畫的結構跟著 RC-B1-5（留 GPU 物件）一起做 |
| 純淨 M5（`ExtractedMaterial` 這個名字在 command 裡） | 不改 | 宣告第 17.3 節的名字；它同時是抽取的結果（`Extracted3dItems::materials`）與 pass 的資料，和 `Extracted3dItem` 同一層 |
| 純淨 L1 其他（`LinearTimes` 可用新函式、`16` 沒有常數、ABI 常數重疊） | 部分 | `LinearTimes` 改用 `LinearTexel`＋`LinearBytes`；其餘不改（A4 的常數，測試在用） |
| 純淨 L2（`!sampled` 沒寫 `lastRefusal`） | 採用 | 寫「a material's texture has no GPU texture or is its pass's target」 |
| 純淨 L2 其他、L3、L4 | 不改 | 失敗沒有 negative cache 同全畫面 pass（A2）；repeat 的 sampler、material 拿 normal 是 B2／B4 的事 |

## 已知缺口、沒跑的

- **Windows D3D12** 的 GPU 像素沒有驗（L1 的 Windows 只跑 cpu／shader）；Linux Lavapipe 由 L1 跑過（`46293491147`）。
- `sdl_gpu.budget`（量測）、`sdl_gpu.frames`（要開視窗）沒跑。
- 純粹 Code Review 只看了 `8843d3d1..431ac1b1`，修訂 1 的修正沒有再審。
- 沒有貼圖的材質能過，是靠 DXC 剝掉沒用到的 `meshTexture`（`Mesh3D.hlsli` 宣告的）；沒有寫成測試（設計審查 N5，不改）。
- 本批之外的既有突變（find 不在改動行附近、殺它的測試只改了輸入的型別）沒有重跑，留給 PR 線合併前的完整重跑（D184）。

## 合併後的完整重跑與 2D 線性旗標的補洞（`v8-arch-gyo2-render-b1-linear-flag`）

- **完整重跑**（D184，#392 合併後，gyo2 `42511353`，本機 macOS、GPU 在 Metal）：find 落在 render 線模組的 9 份目錄共 395 個，**394 killed、1 survived、0 stale**。紀錄在主 checkout `build/evidence/v8-arch-gyo2-render-b1/full_mutations_42511353.md`。
- **survived `gh-linear-flag-not-pushed`**：B1 把 3D 改成材質路徑、自己填 `linearTexels.lanes[t]`，`PushLinearColour` 只剩 2D 呼叫；殺它的 `[gh-srgb-texture-once]` 畫的是 3D，2D 在線性 target 上只畫白貼圖（解碼與否都是 1），2D 取樣 sRGB 貼圖時旗標錯成 false（重複解碼）沒有測試看得見。
- **批內漏選的原因**：B1 的相關突變只照「find 在改動範圍」選，把「殺它的測試被改」（`HdrTests.cpp` 的 `Scene` 改成材質）當成「只改了輸入的型別」略過（見「已知缺口」最後一條）；殺它的測試走的路徑被改時，那個突變要算相關。
- **補**：`HdrTests.cpp` 的 `Quad2D` 可以帶貼圖，同一個 case 加 2D 的 `[gh-2d-srgb-texture-once]`、`[gh-2d-bytes-texture-decoded]`；`gh-linear-flag-not-pushed` 的 expect 指到 `[gh-2d-srgb-texture-once]`；3D 的旗標另加突變 `gh-3d-linear-flag-not-set`（`tex->linear ? 1.0F : 0.0F` → `0.0F`，由 `[gh-srgb-texture-once]` 殺）。
- **驗證**（本機 macOS，GPU 在 Metal）：`sdl_gpu hdr*` 5 個 case 全過（84 個 assertion）；`ctest` 全部 289/289。突變：`hdr_mutations.json` 整份 **52/52 killed**（含 `gh-linear-flag-not-pushed`、新的 `gh-3d-linear-flag-not-set`）；`cases` 指到 `sdl_gpu hdr` 的只有這一份。Linux Lavapipe 由 L1 跑。
