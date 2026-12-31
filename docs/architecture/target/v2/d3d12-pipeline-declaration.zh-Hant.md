<!-- batch: old-architecture-target-v2 -->
# 事前宣言：D3D12 繪圖管線建立失敗（v8-arch-gyo2-d3d12-pipeline）修訂 4

- 日期：2026-12-08（修訂 3 是 2026-12-07，修訂 2 是 2026-12-06）
- 機器：Windows 11 26300、NVIDIA GeForce GTX 1060（驅動 32.0.15.8115）、D3D12 驗證層 enabled、dxc 1.9.2602.17、SDL_shadercross `e55cf5e`
- 分支：`claude/gyo2-d3d12-pipeline-win`，從 `origin/gyo2` `dfe88d042` 開。工作樹 `D:\gyo-d3d12`
- 量測對象：#419 工作樹 `D:\gyo-f1\wt` 在 `f19651b56` 建好的 `gyo_sdl_gpu_tests.exe`，以及同一個建置目錄裡的 host-tools 函式庫
- 證據：`D:\gyo-d3d12\build\evidence\gyo2-d3d12-pipeline\`（不進 git）
- 依據的規則：gyo2 的 `AGENTS.md`（§1、§2），以及 `docs/architecture/target/README.md`〈每批事前宣告的檢查項〉
- 修訂紀錄：
  - 修訂 1（`de7ef0e3d`）：反映別模型 Fable／high 的敵對檢查。
  - 修訂 2：Mac 的 D3D12 卡在 Mac（DXC `2c84a1c`）上實測，發現 A1d 修不好 `fxaa.frag`。本機 dxc 1.9.2602 重現了同樣的結果，兩個方案也在本機實測過。推薦從 A1d 改為 A5。
  - 修訂 2 的核准（使用者 2026-12-06「照建議。」：A5、B1、C1）附帶「A5 實作前再交 Fable／high 檢查」。檢查有 1 個 blocker（T1 的 Red 與突變達不成）、5 個 major，停下回報。
  - 修訂 3（使用者 2026-12-07「這個照你建議。」：寫修訂 3）：反映那次檢查。A5 改成照抄 VS 的內插 decoration；新增候選 A5′（補回 FS 自己宣告的輸入），與 A5 以同等分量比較；兩案各自碰到的已核准句子（`sdl.zh-Hant.md:195`、`:198`）明標；T1 加比較器的陰性對照、component type、封閉的 SV 清單、可達的 Red 與新 fixture；矩陣與陣列先拒絕；minor 一併修；估時重算。B1、C1 已核准，不再問。
  - 修訂 3（`6730f0f36`）的 Fable／high 檢查：沒有 blocker，6 個 major、11 個 minor，第 9 節暫不交使用者。
  - 修訂 4：反映那次檢查（第 10 節）。A5′ 分成三種讀宣告的方法，推薦 A5′-name（經 shadercross 的除錯名通道傳 `-fcgl`，`:195`、`:198`、`:200` 的字面都不動）；`:195` 的核准來源更正；narrow 的比較更正；T1b 搬到主建置；停止條件改成逐 part 的判法。

## 1. 任務卡第 2 點：怎麼拿到驗證層的訊息

選的路：(a) 的變形。自己寫一個最小的 Win32 debugger（Python ctypes，約 110 行），接住測試行程的 `OutputDebugString`。沒有下載 DebugView。

不選 (b) 的理由：
- SDL 3.4 不公開 `ID3D12Device`。
  - `SDL_GetGPUDeviceProperties`（`include/SDL3/SDL_gpu.h:2549`）只給名稱和驅動版本的字串（`SDL_gpu_d3d12.c:8975-9000`）。
  - 另一條路是利用「同一個 adapter 的 device 是單例」，但這要在 SDL 外面重新選出同一個 adapter，太脆弱。
- SDL 自己的轉送（`SDL_gpu_d3d12.c:8790-8810`）在這台機器上沒有生效，log 裡沒有 D3D12 ERROR。
  - 推論：in-box 的 `d3d12SDKLayers.dll`（10.0.26100）不回應 `ID3D12InfoQueue1`。**未確認**。

注意：doctest 偵測到 debugger 時，失敗會觸發中斷，所以要加 `-nb`。

## 2. 原因

### 2.1 PSO 回 E_INVALIDARG

規模：
- 失敗的 ctest 有 8 個：hdr、msaa、fxaa、fog、bloom、material、lighting、effects，裡面共 18 個 doctest case。
- #660 的次數：#419 的 ctest log 是 39 次；本次單一行程跑全部 case 是 42 次；逐 case 加總也是 42 次。
- 在 case 層，失敗和 #660 一一對應：通過的 case 都沒有 #660。

驗證層原文：

```
D3D12 ERROR: ID3D12Device::CreateGraphicsPipelineState: Vertex Shader - Pixel Shader linkage error: Signatures
between stages are incompatible. Semantic 'SV_Position' is defined for mismatched hardware registers between the
output stage and input stage. [ STATE_CREATION ERROR #660: CREATEGRAPHICSPIPELINESTATE_SHADER_LINKAGE_REGISTERINDEX]
```

機制：
1. shader tool 的路徑是：HLSL →（SDL_shadercross 呼叫 DXC）SPIR-V →（SPIRV-Cross）HLSL →（DXC）DXIL（`ShaderTool.cpp:424-444, 531-535`）。
2. DXC 在 legalization 時，不論 preserve-interface 旗標，最後一定跑 SPIRV-Tools 的 `CreateRemoveUnusedInterfaceVariablesPass`（`optimizer.cpp:171`）。FS 沒讀的 stage input 就在這裡被刪掉。觸發 legalization 的條件有：
   - `-fspv-flatten-resource-arrays`。SDL_shadercross 一定傳這個參數（`SDL_shadercross.c:446-456`）。
   - 某些寫法（DXC `SpirvEmitter.cpp:1673`、`:2228-2255`、`:3286`、`:3349`、`:5714`、`:7098-7120`，Mac 卡讀 `2c84a1c` 得到的位置）。例如 `fxaa.frag.hlsl:81-83` 把 `offset` 當函式參數傳給 `SampleLevel`（`:5713-5714`）。
   - legalization 和 `-O` 等級無關：fxaa 在 `-O0` 時一樣掉輸入，只有 `-fcgl`（只跑前端）才留著。這是本機實測。
3. SPIRV-Cross 把 builtin（`SV_Position`）排在 location 變數後面。
4. 結果用 DXIL 的 `ISG1`／`OSG1` 確認，結果在 `dxil\*.sig.txt`、`options\probe-options.txt`：
   - `fullscreen_vert` 輸出 `TEXCOORD0`→r0、`SV_Position`→r1。
   - copy、tonemapping、fxaa 的 FS 輸入只剩 `SV_Position`→r0，配不起來。
   - bloom 只讀 `uv`（r0），是前綴，配得起來。
5. 失敗的 18 個 case 都經過 copy、tonemapping 或 fxaa。這是從 case 名稱和路徑推論的；`--process` 產生的測試 shader 沒有逐一對到它們的 PSO。

同一件事在遊戲 shader 上也會發生（實測，第 3.2 節）：
- `shader_tool/tests/process_vertex_parameters_alone.hlsl` 只讀 `TEXCOORD1`，用 dxc CLI 繞過工具編時，PS 的 r0 對到 VS 的 r1，配不起來。
- 但工具本來就拒絕這個 shader（`ShaderTool.cpp:987`「the vertex and fragment stages lay out their parameters differently」，`shader_tool/CMakeLists.txt:112-113` 判的是被拒），不產出檔案，所以它不是實際會出錯的 shader。修訂 2 說它「至今沒被發現」不準確。
- 現有能產出的測試和遊戲 shader 都讀 varying 的前綴，現況全部接得上；處理模式的 Red 要靠新 fixture（第 5 節 T1a）。

上游：
- [SDL_shadercross#169](https://github.com/libsdl-org/SDL_shadercross/issues/169)，open。維護者判定是 DXC 的缺陷。
- 修正在 [SPIRV-Tools#6674](https://github.com/KhronosGroup/SPIRV-Tools/pull/6674)，open、未合併，還沒有可以釘的 DXC release。
- Vulkan 和 Metal 按 location 對接，不受影響，所以 CI 的 Lavapipe 看不到這個問題。

### 2.2 另一個 D3D12 ERROR：#538，ClearDepthStencilView 時資源在 SRV 狀態

- 117 個 case 裡，93 個各出現 5 次，24 個沒有；單一行程共 75 次。不會讓測試失敗。
- 來源：`GPUDevice.cpp:1693-1708`。建 device 時，point shadow 的 fallback（1×1 `CUBE_ARRAY`，6 面，`DEPTH_STENCIL_TARGET|SAMPLER`，`:1657`）逐面清成 far。
- SDL 3.4 的 D3D12 backend 給每個 subresource 建的 DSV 都是 `D3D12_DSV_DIMENSION_TEXTURE2D`，不帶 array slice（`SDL_gpu_d3d12.c:3598-3603`），但 transition 是對第 N 層做的（`:4434-4440`）。所以第 1〜5 面的 clear 都寫到第 0 面。
- 推論：在 D3D12 上，fallback 的第 1〜5 面沒有被清成 far。這會不會影響畫面，**未驗證**。
- SDL 對 `2D_ARRAY` 禁止 depth target（`SDL_gpu.c:1344-1348`），對 cube 和 cube array 不禁（`:1280-1325`）。
- 2D array 已經用 scratch＋copy 繞過（`GPUDevice.cpp:1846-1872`）。

## 3. 範圍 A：PSO linkage（本卡主體）

### 3.1 選項

A5′ 有三種讀宣告的方法（A5′-name、A5′-proc、A5′-api），與 A5 以同等分量比較；第 3.3 節是逐項對照。

關於「已核准的句子」：
- `sdl.zh-Hant.md:195`「…都經 SDL_shadercross」是 R2a 宣告的文字。這句本身沒有核准標記；使用者 2026-11-24 核准的是「R2a 的 shader 管線照 master 做（選 (A)）」（HANDOFF `v8-arch-gyo2-sdl-r2a-shader-tools`，原話「照建議」）。修訂 2、3 寫「使用者 2026-11-24 核准這一句」不準確。
- `:198`「ABI 不在工具判」是處理模式（B2，渲染管線宣告第 18 節）的文字，隨 B2 核准。
- 改寫這兩句算不算推翻使用者決定，交使用者判。下表的「改寫」只表示字面要動。

| 選項 | 內容 | `:195` | `:198` | `:200`（工具受 os 守衛 R1～R4，沒有豁免） | 本機實測 | 判斷 |
|---|---|---|---|---|---|---|
| **A5′-name（推薦）** | 讀宣告用 shadercross 的同一個呼叫（`SDL_ShaderCross_CompileSPIRVFromHLSL`，同一組 define、include、entry），只多設 `SDL_SHADERCROSS_PROP_SHADER_DEBUG_NAME_STRING = "-fcgl"`。shadercross 把這個字串原樣插進 DXC 的引數（`SDL_shadercross.c:468-473`，作者讀過源碼），DXC 當成 `-fcgl` 選項，只跑前端。讀出 FS 自己宣告的輸入後，替 shadercross 的正式 SPIR-V 補回被刪的，再交 `SDL_ShaderCross_CompileDXILFromSPIRV` | **字面不動**，加一句說明（第 3.4 節）。但用的是除錯名的通道，不是 shadercross 文件化的用途 | 不動 | 不動 | 53 組（44 組加 9 個邊界案例）讀到的宣告和 dxc CLI 的 `-fcgl` 全同；補完的 FS DXIL 和 A5′（CLI）逐位元組相同（51／51，另 2 組拒絕）；44 組全部接上（`options4\`） | 推薦 |
| A5′-proc | 讀宣告用 `SDL_CreateProcess` 跑釘版的 `dxc` 執行檔（`-spirv -fcgl`，同一組 define） | 改寫：DXC 不經 shadercross（只為讀宣告） | 不動 | 不動（經 SDL 開行程） | 等於修訂 3 的 A5′（dxc CLI）：44 組全部接上 | 候選：A5′-name 失效時的退路（第 3.5 節） |
| A5′-api | tool 直接 `DxcCreateInstance`（`dxcapi.h`） | 改寫 | 不動 | **撞**：`dxcapi.h` 在 Windows 要先 include Windows 的標頭，os 守衛 R1 擋；改用 `#ifdef _WIN32` 則 R2 擋 | 同 A5′-proc | 不採：要豁免守衛 |
| **A5** | 依配對的 VS 的輸出補 FS 的輸入，型別與內插 decoration 照抄 VS | 字面不動，加一句說明 | **改寫**：tool 要知道每個 FS 配哪個 VS | 不動 | 44 組全部接上；FS DXIL 和 A5′ 逐位元組相同（44／44） | 候選 |
| A5′-n | 讀宣告用 shadercross 的原生 HLSL→DXIL（`SKIP_SPIRV_ROUNDTRIP`），讀 `ISG1` | 不動 | 不動 | 不動 | `standard.frag` 編不過（DXIL 驗證：`viewBuffer` 的元素 4144 bytes，上限 2048） | 不採：內建 shader 編不過；`ISG1` 沒有 Location，要從語意名推回。（修訂 3 說「沒有傳 `-Vd` 的入口」不準確：除錯名的通道也能傳，但仍有後一個問題） |
| A1d＋改 fxaa | DXIL 這條路的 SPIR-V 由 tool 直接呼叫 DXC 產生，不帶 flatten；fxaa 改成常數 offset | 改寫：產出的 SPIR-V 不經 shadercross | 不動 | 視呼叫方式 | 44／44（修訂 2） | 不採：要作者避開所有會觸發 legalization 的寫法 |
| A1d | 同上，不改 fxaa | 改寫 | 不動 | 同上 | 43／44，fxaa 仍接不上 | 不採：修不好 |
| A1 | 所有格式都用不帶 flatten 的 SPIR-V | 改寫 | 不動 | 同上 | 和 A1d 相同 | 不採：還會改到 Vulkan 和 Metal |
| A2 | DXIL 直接從 HLSL 編（`SKIP_SPIRV_ROUNDTRIP`） | 不動 | 不動 | 不動 | 未測；A5′-n 看到 `standard.frag` 編不過 | 不採：StructuredBuffer 不能用這條路（`SDL_shadercross.h:296`） |
| A3 | 每個 FS 都讀所有 varying | 不動 | 不動 | 不動 | — | 不採：每個作者都要記得 |
| A4 | 等上游修好，或升 DXC | 不動 | 不動 | 不動 | — | 不採：上游沒有 release。日後的退路（第 3.5 節） |
| A6 | 把 SPIRV-Tools#6674 cherry-pick 進自己建的 DXC | 不動 | 不動 | 不動 | — | 不採：Windows 用的是預建 DXC，要多維護一個 DXC fork |

D3D12 的連結規則（修訂 3 已更正）：FS 讀的每個元素，在 VS 的輸出裡要有同 semantic、同 register、mask 涵蓋。原生 HLSL→DXIL 時，FS 的 signature 由 FS 自己宣告的輸入決定，不需要知道配對。A5 拿 VS 的輸出當「FS 原本宣告」的代理，靠 ABI 保證兩邊是同一個 struct；A5′ 直接回到 FS 自己的宣告。兩者的 register 排法都是 SPIRV-Cross 的，`SV_Position` 也不補（它沒被刪），所以不是「和原生 DXIL 同形」，只是「FS 的宣告完整」。

### 3.2 本機實測（dxc 1.9.2602.17、shadercross `e55cf5e`）

方法同修訂 2：連結 `SDL_ShaderCross_CompileDXILFromSPIRV` 的探測程式；SPIR-V 用 dxc CLI 照 shadercross 的參數產生；補輸入用 Python 改 SPIR-V；解析 DXIL 的 `ISG1`／`OSG1` 照 D3D12 的連結規則比對。比對加上了 component type，PS 自己產生的 system value 改成封閉清單（第 5 節 T1）。

- 腳本與結果：`options3\probe_options3.py`、`options3\probe-options3.txt`；`-fcgl` 的比對：`fcgl-locations\`；Fable 的邊界案例：`review-a5\`、`review-rev3\`（`edge2-rerun.txt` 是作者重跑）；A5′ 的讀宣告三種方法：`options4\`。
- 配對（44 組）：fullscreen.vert × copy、tonemapping、fxaa、bloom 兩個；pass2d.vert × pass2d 兩個；mesh3d、particle 兩個、trail 的 VS × mesh3d／standard 系列；depth × depth；測試和遊戲 shader 依它 include 的 varying struct 配對（Mesh3D 19 個、Fullscreen 4 個）。其中 4 個是 shader tool 會拒絕的（`process_vertex_parameters_alone`、`process_variants_differ`、`process_parameters_one_variant`、`process_texture_gap`，`shader_tool/CMakeLists.txt:107-116` 的 `PASS_REGULAR_EXPRESSION`），探測用 dxc CLI 繞過工具編，所以它們在實際的建置裡不存在。
- 不在 44 組裡的：material 自己的 VS（`VertexMain`）、測試與處理模式 shader 的 `linear` variant（probe 沒帶 `GYO_TARGET_LINEAR`；內建的 `*_linear.frag` 有）、particle／trail 的 VS × 測試 material。

44 組：

| 方案 | 接上 | 接不上 | 拒絕 |
|---|---|---|---|
| 現況（base） | 40 | 4：copy、tonemapping、fxaa、`process_vertex_parameters_alone`（後者工具會拒絕，第 2.1 節） | 0 |
| A5（照抄內插 decoration） | 44 | 0 | 0 |
| A5′（dxc CLI 的 `-fcgl`；＝A5′-proc） | 44 | 0 | 0 |
| A5′-name（shadercross 的除錯名通道） | 44 | 0 | 0 |

- 44 組裡，A5 和 A5′ 產出的 FS DXIL **逐位元組相同**（`cmp`，44／44）。A5′-name 讀到的宣告和 dxc CLI 的 `-fcgl` 全同（53／53，含邊界案例），補完的 DXIL 也逐位元組相同（51／51，另 2 組拒絕）。照目前的 ABI，各案的產出沒有差別，差在結構（第 3.3 節）。
- 補輸入的有 32 組；沒補的 12 組本來就沒掉輸入（bloom 兩個、test_invert、test_shift、pass2d 兩個、standard 系列對各 VS、depth）。

邊界案例（Fable 的 9 組手寫 VS/FS，`review-a5\out\*.hlsl`）：

| 案例 | 內容 | base | A5 | A5′ |
|---|---|---|---|---|
| interp | VS 輸出 `nointerpolation float2`，FS 只讀後面的 `float2` | 接不上 | 接上 | 接上 |
| nopersp | 同上，`noperspective` | 接不上 | 接上 | 接上 |
| pack22 | 三個 `float2`，FS 只讀第三個 | 接不上 | 接上 | 接上 |
| ints | `int2`、`uint3` | 接不上 | 接上 | 接上 |
| posface | FS 讀 `SV_Position`、`SV_IsFrontFace`、`SV_SampleIndex` | 接不上 | 接上 | 接上 |
| clip | VS 多輸出 `SV_ClipDistance` | 接不上 | 接上 | 接上 |
| narrow | FS 自己的 struct 比 VS 的窄（`float2` 讀 `float4`），只讀後一個 | 接不上 | 接上 | **接不上** |
| narrow2 | 同上，兩個窄輸入都讀（沒有東西被刪） | 接不上 | **接不上** | **接不上** |
| subset | FS 只宣告一部分 varying（`float3 n : TEXCOORD2`，DXC 照宣告順序給 Location 0） | 接不上 | **接不上** | **接不上** |
| centroid | VS 輸出 `centroid float2` | 接不上 | 接上 | 接上 |
| sample | VS 輸出 `sample float2` | 接不上 | 接上 | 接上 |
| matrix | `float3x3` varying | 接不上 | **拒絕** | **拒絕** |
| array | `float3 m[2]` varying | 接不上 | **拒絕** | **拒絕** |
| matread | 矩陣有讀、別的被刪 | 接不上 | **拒絕** | **拒絕** |

- 修訂 2 的 A5（只給整數加 Flat）在 interp、nopersp 接不上（Fable 的 M-1，本機重跑確認）。照抄 VS 的內插 decoration 後接上。現有 44 組沒踩到，是因為 `Mesh3D.hlsli:60` 的 `nointerpolation float4 color` 剛好佔滿一列。
- narrow、narrow2、subset：FS 宣告的輸入和 VS 的輸出不同時，三案都修不全。A5 只在窄輸入剛好被刪、換成 VS 的寬型別時接上（narrow），兩個都讀就接不上（narrow2）；所以這不是 A5 和 A5′ 的差別（修訂 3 寫錯）。subset 在 Vulkan 也會讀錯，是既有的限制。ABI 規定 FS 用 render 的 varying struct（`Mesh3D.hlsli`、`Fullscreen.hlsli`），repo 內的 shader 由 T1a 抓；遊戲的 `--process` shader 沒有建置時的 linkage 檢查（寫進限界）。
- matrix、array、matread：各案都先拒絕（第 3.3 節）。

`-fcgl` 與 legalization 的比較（A5′ 的前提，`fcgl-locations\fcgl-locations.txt`）：
- 37 個能編的 FS（render 內建、sdl_gpu 測試、shader_tool 測試；`broken.frag` 本來就編不過）。
- legalization 後留下的每個輸入，型別與全部 decoration（Location、內插、BuiltIn）都和 `-fcgl` 相同；legalization 只刪不搬。刪的範圍很大，例如 mesh3d.frag 7 → 2、test_view_slot_* 7 → 0。

限界：
- 只有這個 DXC 版本、這些 shader；process 和 test shader 用 `-E main` 編，和工具實際的 entry 可能不同。
- 補完的 SPIR-V **沒經 `spirv-val`**：這台機器沒有 spirv-val，釘版的 DXC 預建包也沒有。只知道 SPIRV-Cross 吃得下、產出的 DXIL 接得上。
- 補輸入後的 DXIL 有沒有通過 D3D12 runtime，要等實作後用 T2 確認。
- 遊戲的 `--process` shader 若 FS 的宣告和 VS 不同（narrow2、subset），沒有建置時的檢查，要到 D3D12 建 PSO 才失敗。
- 補輸入不影響 spirv 那條路，沒有常設的 Test 守；由第 6 節的一次位元組比較與審查看。

### 3.3 逐項對照

| 項目 | A5′-name（推薦） | A5′-proc | A5 |
|---|---|---|---|
| 補什麼 | FS 自己宣告、被 legalization 刪掉的輸入 | 同左 | 配對 VS 有輸出、FS 沒有的輸入 |
| 讀宣告 | 正式編譯的同一個 `CompileSpirv`（`ShaderTool.cpp:424-444`），同一組 define（`shader.defines` 加最後一次的 registers），多一個除錯名屬性；用 SPIRV-Cross 的 C API 讀 stage input 與 decoration | `SDL_CreateProcess` 跑 `dxc`，define 要另外組成和 `CompileSpirv` 相同（兩份，會漂移）；要知道 `dxc` 執行檔的路徑（Windows 的 zip 有 `bin/x64/dxc.exe`；Linux 的預建包、macOS 的原始碼建置要另外確認） | 對配對的 VS 用 SPIRV-Cross 讀 stage output |
| 需要配對嗎 | 不需要 | 不需要 | 需要：內建由 CLI 指定（`--links`）、處理模式依 `use` 多編一次 VS、material 自己的 VS 也是配對對象；`plugins/sdl_gpu/CMakeLists.txt:109-130` 和 `shader_tool/CMakeLists.txt:74-76` 都要改 |
| 配對表的份數 | 2：runtime（`GPUDevice.cpp:642-650`、`:792`）、T1a | 2 | 3：runtime、T1a、tool 的 `--links`／`use` |
| 依賴 shadercross 的什麼 | 除錯名原樣插進 DXC 引數這個**未文件化的行為**。shadercross 升版改了它時，`-fcgl` 不生效，讀到的宣告和正式 SPIR-V 一樣少，補不回來 → T1a 變紅（建置時看得到，第 5 節） | 不依賴 | 不依賴 |
| 主機平台 | DXC 經 shadercross，哪個主機能出 DXIL 就能用 | 每個主機都要有 `dxc` 執行檔 | 同 A5′-name |
| 修不了的 | FS 自己的宣告和 VS 不同時（narrow2、subset），三案都接不上（第 3.2 節）。repo 內的 shader 由 T1a 抓；遊戲的 `--process` shader 沒有建置時的 linkage 檢查，要到 D3D12 建 PSO 才失敗（三案相同，寫進限界） | 同左 | 同左 |
| 內插 decoration | 跟著 FS 自己的宣告 | 同左 | 照抄 VS 的輸出 |
| 編譯次數 | 每個 FS variant 多一次只跑前端的編譯 | 同左，但是一個子行程 | 處理模式每個檔多一次 VS |
| 只在 DXIL 那條路 | 是。spirv、metallib、reflection 仍用 shadercross 原本的 SPIR-V | 是 | 是 |
| 退場 | 拿掉多的那次編譯與補輸入 | 同左 | 另外拿掉 `--links`、CMake 的配對、處理模式多編的 VS |

三案共通：
- **改 SPIR-V**：自己寫最小的 SPIR-V 指令編輯，不引入新的外部元件。新增型別（必要時）、Input pointer、OpVariable、Location 與內插 decoration（Flat、NoPerspective、Centroid、Sample），並把新變數放進 OpEntryPoint 的介面。FS 沒有任何 decoration 時（例如 `depth.frag`），decoration 插在第一個型別之前。
- **拒絕**（回 `Result` 錯誤，訊息有 FS 的檔名、varying 的名字與 Location）：補輸入的來源（A5′：FS 宣告的輸入；A5：VS 的輸出）裡，有任何輸入的型別不是 32-bit 的純量或向量（矩陣、陣列、其他）。不只看要補的那幾個：matread（矩陣有讀、別的被刪）也拒絕。符合 ABI 的 shader 目前都是 32-bit 純量與向量。
  - ps_6_0 下 DXC 不產生 16-bit 的 varying（`min16float` 照 32-bit），所以「非 32-bit」沒有單獨的分支：讀型別時遇到矩陣、陣列以外不認得的型別，走同一個錯誤。
- **A5 的型別衝突**：FS 已在同一個 Location 宣告了輸入、component type 不同時回錯誤。
- 修訂 3 的「A5′ 的一致性檢查」拿掉：它沒有 Test 守（目前的 shader 都一致）；DXC 若改成會搬 Location，補完的 FS 會撞號（處理器失敗）或接不上（T1a 紅），都看得到。

推薦 A5′-name 的理由：
- 讀宣告和正式編譯是同一個呼叫，define、include、entry 不會漂移；`:195`、`:198`、`:200` 的字面都不動；工具不需要配對。
- 代價：靠 shadercross 一個未文件化的行為。shadercross 是釘版（`e55cf5e`），只在升版時可能失效，失效時 T1a 在建置與 L1 變紅；Replacement Criteria 寫明那時改用 A5′-proc。這算不算違反 `:195` 的原意（「照 SDL_GPU 的 register 慣例對位」），交使用者判。
- A5′-proc 不靠未文件化的行為，但 define 要寫兩份、要另找 `dxc` 執行檔、字面要改 `:195`。
- A5 的產出和 A5′ 相同，但多三處配對、要改 `:198`。修訂 3 說 A5 能救 narrow，實測不成立（narrow2）。

三案都過「這是不是在為舊形狀找位置」：都在建置時把 FS 的輸入 signature 修回 D3D12 連結得上的形狀，不改 render 的 ABI、不改 runtime 的 pipeline。

### 3.4 要改寫的文字（交使用者）

- 選 A5′-name：`sdl.zh-Hant.md:195` 加一句「DXIL 那條路在兩步之間由工具補回 FS 宣告、被 DXC 刪掉的輸入；FS 的宣告用同一個 shadercross 呼叫加 `-fcgl` 讀（除錯名的通道，`v8-arch-gyo2-d3d12-pipeline`）」。
- 選 A5′-proc：`:195` 改成「…都經 SDL_shadercross。例外：DXIL 那條路另用 DXC 執行檔對 FS 跑一次 `-fcgl`，只讀 FS 宣告的輸入；兩步之間由工具補回被刪的輸入，產出的位元組仍全經 SDL_shadercross」。
- 選 A5：`:195` 加一句「DXIL 那條路在兩步之間由工具補 FS 的輸入」；`:198` 改成「ABI 不在工具判，但 DXIL 那條路要知道 FS 配的 VS（`use` → render 的 VS 檔）」。
- 三案都要改：
  - `:201`（主機的 shader 測試只在 Linux 的 L1 跑）：T1a、T1b 在主建置、label `cpu`，Windows 的 L1 會跑。
  - `:229`（Windows 實機沒跑）：記下本卡在 Windows D3D12 實機跑過的結果。
  - `ShaderTool.cpp:1-5`、`shader_tool/CMakeLists.txt:4-5` 的註解。

### 3.5 Replacement Criteria（寫進 `sdl.zh-Hant.md` 的 shader 工具節）

- 釘到含 SPIRV-Tools#6674 的 DXC，而且不補輸入也能通過 T1 時，拿掉補輸入（回到 A4）。
- 選 A5′-name：shadercross 升版後不再把除錯名當成引數（T1a 紅、或讀到的宣告和正式 SPIR-V 一樣少）時，改用 A5′-proc。
- 要支援矩陣、陣列或非 32-bit 的 varying 時，重新評估。
- 遊戲的 `--process` shader 出現「FS 的宣告和 VS 不同」而要在建置時抓時，重新評估（加建置時的 linkage 檢查）。

### 3.6 別家的做法（gyo2 `AGENTS.md` §2.1）

- **wgpu／naga**：建 pipeline 時同時拿到 VS 和 FS。
  - 把 interface struct 排成「location 由小到大，builtin 在後」（`naga/src/back/hlsl/writer.rs:741-744`）。
  - 再依 FS 的輸入刪掉 VS 多出來的輸出（`writer.rs:876-913`；`wgpu-hal/src/dx12/device.rs:332-372`）。
  - 讀的版本：`gfx-rs/wgpu@b5241ea0`。
- **Godot**：一個 shader 同時含各 stage，建置時用 Mesa NIR 的 `dxil_spirv_nir_link` 讓前後兩個 stage 一致（`drivers/d3d12/rendering_shader_container_d3d12.cpp:392-408`，`godotengine/godot@5ba7e0ac`）。修訂 2 稱 A5 為「Godot 式」不準確：Godot 用 NIR 連結兩個 stage，A5 是手寫 SPIR-V 編輯，方向也相反。
- **DXC 原生 HLSL→DXIL**：FS 的 signature 等於 FS 宣告的輸入（第 3.1 節的更正）。A5′ 的結果和它同形。
- **SDL_gpu**：shader 各自先編好，所以各案都在建置時做。A5 方向和 naga 相反：naga 刪 VS 多出來的輸出，A5 補 FS 缺的輸入；一個 VS 要配多個 FS，不能為了某一個 FS 刪 VS 的輸出。
- **Bevy**：經由 wgpu；Bevy 本身的源碼**未讀**。
- 支撐的 Feature：
  - Windows（主要平台）上的 HDR、MSAA、FXAA、fog、bloom、material、lighting、effects 路徑（渲染 A4、B1、D、E）。
  - 遊戲的 material 和 fullscreen shader（B2 的處理模式）。

## 4. 範圍 B：cube fallback 的清除（使用者 2026-12-06 選 B1，放進本卡）

- **B1**：point shadow 的 fallback 改用 2D array 那套 scratch（2D depth）＋copy 來清。#538 會歸零。
- 來源與範圍：`GPUDevice.cpp:1657`（fallback 的建立）、`:1693-1708`（逐面清除）、`:1846-1872`（2D array 已用的 scratch＋copy）。真的 point shadow 已走 scratch＋copy，只有 fallback 直接清 cube。
- **連帶影響（#419）**：#419 的 `render_f1_d3d12_check.py` 第 3 條判定「沒有 D3D12 ERROR」在接上 debugger capture 時會因 #538 一直 FAIL；B1 之後收得到驗證層訊息時可以判 PASS。
- 歸類：
  - SDL 3.4 的缺陷：允許 cube 當 depth target，但 DSV 不帶 slice。
  - 我們用錯：在 D3D12 上走了 SDL 做不對的那條路。
  - 測試沒涵蓋。

## 5. Test（gyo2 `AGENTS.md` §2.5：先 Red 再修）

### T1：linkage 檢查（三案共通）

**比較器**（純函式，吃兩份 signature 清單；標頭 `plugins/sdl_gpu/tests/DxilLinkage.hpp`，T1a、T1b 共用）：
- FS 的每個 input element，在 VS 的 output 裡都要有同 semantic、同 index、同 register、同 component type，而且 mask 被涵蓋。
- 不比的只有 PS 自己產生的 system value，**封閉清單**：`SV_IsFrontFace`、`SV_SampleIndex`、`SV_PrimitiveID`、`SV_Coverage`、`SV_InnerCoverage`。`SV_Position` 不在清單裡。
- DXIL 的讀法：DXBC header 的 offset 28 是 part 數；`ISG1`／`OSG1` 每個 element 32 bytes，`<IIIIIIBBHI>`（stream、名稱 offset、semantic index、system value、component type、register、mask、rw mask、pad、min precision）。
- **陰性對照**（永久，手造的 signature 清單，必須判為接不上）：register 不同、semantic 不在 VS 裡、semantic index 不同、mask 不被涵蓋、component type 不同、`SV_Position` 的 register 不同。**陽性對照**：`SV_IsFrontFace` 不在 VS 裡也接得上；FS 的 mask 是 VS 的子集也接得上。

**T1a `sdl_gpu.linkage`**（label `cpu`，主建置的 `gyo_sdl_gpu_tests`，`--test-case=sdl_gpu linkage:*`；Windows 的 L1 跑）：
- 對象：嵌入的 DXIL（`EmbeddedShaders()`），以及處理模式產生的測試 shader 檔（`GYO_SDL_GPU_TEST_SHADER_DIR` 的 `.shader`，讀 DXIL 那一份）。
- 「有沒有 DXIL」由 CMake 的 `gyo_shader_format_list` 傳成 compile definition，不用 OS 巨集（os 守衛 R2），也不用「找到 DXIL 才比」（會空過）。有 DXIL 時斷言**確切的組數**；沒有 DXIL 時斷言嵌入的 shader 裡沒有 DXIL。
- 配對依 render 的 ABI（`ShaderAbi.hpp` 的常數），和 runtime（`GPUDevice.cpp:642-650`、`:792`、`:1957`）會建的組合一致：
  - `kFullscreenVertexSource` × 全畫面的 FS；`kPass2DVertexSource` × 2D 的 FS。
  - `kMesh3DVertexSource`、`kParticleBillboardVertexSource`、`kParticleVelocityVertexSource`、`kTrailVertexSource` × 所有 material 的 FS。
  - `kDepthVertexSource` 與上述 3D 的 VS × `depth.frag`（`depth.frag` 沒有輸入，今天一定接得上，但列入以保持和 runtime 一致）。
  - 測試 shader 依 settings 的 `use`；material 另外加它自己的 vertex variant（`test_material_vertex`）。
- 完整性：每個嵌入的 FS 和每個嵌入的 VS 都至少在一組配對裡。
- 新 fixture（處理模式，`plugins/sdl_gpu/tests/shaders/`）：
  - `test_reads_colour`（`use: material`）：只讀 `input.color`。
  - `test_reads_position`（`use: fullscreen`）：只讀 `SV_Position`。
- **修之前的預期（Red）**：fullscreen × copy、tonemapping、fxaa，以及兩個新 fixture。兩個新 fixture 的 Red 是推論（形狀和 probe 裡現況接不上的那幾組相同），實作時先確認。
- runtime 的 Green：`sdl_gpu.material` 加畫一次 `test_reads_colour`（一個 case），讓處理模式的修正在 D3D12 上建過 PSO（T2）。

**T1b `sdl_gpu.linkage_fixtures`**（label `cpu`，主建置；只在格式含 DXIL 時登記）：
- `plugins/sdl_gpu/tests/CMakeLists.txt` 用登記的工具（`${gyo_shader_tool} --shader …`）把手寫的 VS/FS 對編成一個生成的 `.cpp`，連成一個獨立的小執行檔（生成檔和比較器；不連 `gyo_sdl_gpu_tests`，因為生成檔定義的 `EmbeddedShaders()` 會和函式庫的撞名）。
- 對（`plugins/sdl_gpu/tests/linkage/`）：interp、nopersp、pack22、ints、clip、posface、centroid、sample。選 A5 時這些對要給 `--links`。
- 拒絕：matrix、array、matread 各一個 `add_test`，跑工具、`PASS_REGULAR_EXPRESSION` 比錯誤訊息（含 varying 的名字）。
- 這組不受 ABI 限制，是殺掉「不抄內插 decoration」「只抄 Flat／NoPerspective」「矩陣、陣列不拒絕」這幾個突變的地方（ABI 內的 shader 都不受影響，第 3.2 節）。
- 沒有 DXIL 的平台不登記：Linux、macOS 的 L1 沒有這組（沒有 DXIL，不適用）。

判定這等於在我們這邊再寫一次 D3D12 的連結規則。第 3.2 節已用實機的 #660 做過陽性對照（現況接不上的 3 組就是實機出錯的 3 組）；Green 之後用 T2 確認判定和 runtime 一致。

### T2（既有）

- Windows D3D12 上，`sdl_gpu.*` 的 gpu 測試 17 個（`plugins/sdl_gpu/tests/CMakeLists.txt:117`、`:129`）全部通過。
- 經 debugger capture：#660 為 0 件，D3D12 ERROR 全部為 0 件（B1）。
- 陽性對照：同一次 capture 仍收到 `#821` 的 WARNING。

### T3（B1）

- 在 D3D12 上把 fallback 的 6 面下載回來，每個 texel 都是 far。深度格式是 D32F 時比 1.0；退到 D24／D16 時比該格式的最大值。
- SDL 不讓下載 depth 時，停下回報。

### 突變（D184）

一覽交 Fable／high 檢查一次；合併前在背景完整跑一次。

| 突變 | 預期失敗（Test 與訊息的一部分） |
|---|---|
| 不補輸入 | T1a：copy、tonemapping、fxaa、`test_reads_*`（`SV_Position0`、`TEXCOORD1` 接不上） |
| A5′-name：不設除錯名屬性（等於不補） | T1a，同上 |
| 補錯 Location（+16，不撞號） | T1a：補的元素成為 `TEXCOORD16` 起，VS 沒有（`not written by the VS`） |
| 補錯 Location（+1，撞號） | 處理器在建 `gyo_sdl_gpu_test_shaders` 時失敗：`Semantic 'TEXCOORD' overlap`（建置失敗，T1a 跑不到；這一列判的是建置的訊息） |
| 不抄內插 decoration | T1b：interp、nopersp、centroid、sample |
| 只抄 Flat、NoPerspective | T1b：centroid、sample |
| 矩陣、陣列不拒絕 | T1b：matrix、array、matread 的 `PASS_REGULAR_EXPRESSION` 不中 |
| A5：配錯 VS（全畫面的 FS 配 mesh3d） | T1a |
| 比較器：不比 register／semantic／semantic index／mask／component type | T1 的陰性對照（各一） |
| 比較器：例外放寬成所有 `SV_*` | T1 的陰性對照（`SV_Position` 的 register 不同） |
| 完整性：配對表拿掉 `particle_velocity.vert` 或 `trail.vert` | T1a（每個 VS 至少一組、確切組數） |
| 補輸入漏到 spirv 那條路 | T1 抓不到。由第 6 節的 spirv 位元組比較（一次）與審查看；寫在限界 |
| B1：fallback 照舊逐面清 cube | T3 |

拿掉的等價突變：「整數不加 Flat」「不放進 OpEntryPoint 的介面」（修訂 2）、「A5′ 的一致性檢查拿掉」（修訂 3；檢查本身拿掉）。

## 6. 停止條件

- 時間超過估計的 1.5 倍，或單一問題超過 2 小時。
- 要改 SDL、SDL_shadercross 或 DXC 本身。
- 要放寬既有的判定。
- 找到回歸。
- 出現預期以外的差異。預期的差異與判法：
  - VS 的 DXIL：位元組和修改前相同。
  - FS 的 DXIL：`OSG1`、`SFI0` 兩個 part 的位元組和修改前相同；`ISG1` 等於 T1a 列出的元素表（補回的輸入加原有的）；`DXIL`、`HASH`、`PSV0`、`STAT` 會變（實測），正確與否由 T1 與 T2 的像素判。
  - spirv：生成的 `EmbeddedShaders.cpp` 與測試 shader 的 `.shader` 檔裡的 spirv 位元組和修改前相同。
  - metallib：Windows 建不出來，不比；補輸入只在 DXIL 分支，由審查看，Mac 的 L1 會建。
- 補輸入後的 DXIL 在 D3D12 runtime 上仍出 #660，或出現新的 D3D12 ERROR。
- 選 A5′-name 時：除錯名的通道在釘版上不生效（讀到的宣告和正式 SPIR-V 一樣少）。

## 7. 估時

| 項目 | A5′-name | A5′-proc | A5 |
|---|---|---|---|
| T1（比較器與陰性對照、T1a、T1b 與 fixture、`sdl_gpu.material` 加一個 case） | 4.5h | 4.5h | 4.5h |
| 補輸入（SPIR-V 編輯含內插 decoration、拒絕） | 2.5h | 2.5h | 2.5h |
| 讀宣告：A5′-name 多一次 `CompileSpirv`／A5′-proc 開 `dxc` 行程、組 define、找執行檔／A5 的 CLI 配對、處理模式多編 VS、兩處 CMake | 1h | 2h | 3h |
| B1、T3 | 1.5h | 1.5h | 1.5h |
| D3D12 全部 gpu 測試、L1、突變 | 2h | 2h | 2h |
| 文件（`sdl.zh-Hant.md` 的 `:195`／`:198`、`:201`、`:229`、Replacement Criteria、註解、dev_log）與 PR | 1h | 1h | 1h |
| 第 7 點 CI 評估的整理 | 0.5h | 0.5h | 0.5h |
| **合計** | **13h**（1.5 倍約 19.5h） | **14h**（21h） | **15h**（22.5h） |

第 6 點（#419 對照組）已完成：拿掉讀取餘量時，驗證層沒有報越界讀取（GPU-based validation 沒開）。

## 8. debugger capture（使用者 2026-12-06 選 C1）

放進 `docs/architecture/target/v2/scripts/`，和 #419 的腳本同一處。只在 Windows 跑，逾時用 Python 做。

## 9. 請使用者決定

**範圍 A 的做法**：
- **A5′-name（推薦）**：字面不動任何已核准的句子，`:195` 加一句說明。代價是靠 shadercross 的除錯名通道（未文件化），升版失效時 T1a 變紅、改用 A5′-proc。請一併判斷：這算不算違反 `:195`「都經 SDL_shadercross」的原意。
- **A5′-proc**：不靠未文件化的行為；`:195` 的字面要改（讀宣告時 DXC 不經 shadercross）。
- **A5**：`:198`「ABI 不在工具判」的字面要改；多三處配對。產出和 A5′ 相同。

B1、C1 已核准，不再問。

## 10. 修訂 3 的檢查（Fable／high，2026-12-07）怎麼處理

| 指摘 | 修訂 4 |
|---|---|
| M-1 選項不完整（除錯名通道、`dxc` 行程） | 第 3.1 節加 A5′-name、A5′-proc；本機實測 `options4\`；`:195` 的核准來源更正 |
| M-2 A5′ 直接用 `dxcapi.h` 撞 os 守衛、碰 `:200` | A5′-api 列為不採，標 `:200` |
| M-3 narrow 的比較寫錯 | 第 3.2、3.3 節更正（narrow2、subset 三案都接不上）；遊戲 shader 沒有建置時的檢查寫進限界與 Replacement Criteria |
| M-4 T1b 建不出來、Windows 的 L1 不跑 | T1b 搬到主建置的獨立小執行檔，label `cpu` |
| M-5 Location+1 撞號 | 突變改 +16；+1 另列，判建置的訊息 |
| M-6 停止條件無法判定 | 第 6 節改成逐 part 的判法 |
| m-1 Centroid、Sample 的 fixture | T1b 加 centroid、sample；突變加「只抄 Flat、NoPerspective」 |
| m-2 拒絕規則和 probe 不一致 | 改成「來源裡有任何矩陣、陣列就拒絕」（含 matread）；「非 32-bit」併進同一個錯誤 |
| m-3 陰性對照缺 semantic index | 加 |
| m-4 配對表份數、`vertexStage` × `depth.frag` | 改成 2 對 3；T1a 加 3D 的 VS × `depth.frag` |
| m-5 一致性檢查沒有 Test | 拿掉 |
| m-6 `-fcgl` 用哪組 define | 寫明：`shader.defines` 加最後一次的 registers（A5′-name 自然相同） |
| m-7 文件標示不齊 | 第 3.4 節列出 `:195`、`:198`、`:201`、`:229` 與兩處註解 |
| m-8 第 3.2 節「不在 44 組裡的」寫反 | 更正 |
| m-9 「有 DXIL」的來源 | 由 CMake 的格式清單傳入 |
| m-10 處理模式沒有 runtime 的 Green | `sdl_gpu.material` 加畫 `test_reads_colour` |
| m-11 「和原生 DXIL 同形」說過頭 | 第 3.1 節更正 |

修訂 4 本身**沒有經過別模型的敵對檢查**：檢查開始後，使用者 2026-12-08 以 token 不足為由停用 Fable（原話「トークン足りないので、Fableモデルしないほうがいいです」），並選「不另外檢查，直接送審」。navigator 規則的敵對檢查下限（與作者不同、且大於 Sonnet 的模型）這次沒有滿足。
