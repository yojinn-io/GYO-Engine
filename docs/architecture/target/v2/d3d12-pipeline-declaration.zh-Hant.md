# 事前宣言：D3D12 繪圖管線建立失敗（v8-arch-gyo2-d3d12-pipeline）修訂 2

- 日期：2026-12-06
- 機器：Windows 11 26300、NVIDIA GeForce GTX 1060（驅動 32.0.15.8115）、D3D12 驗證層 enabled、dxc 1.9.2602.17、SDL_shadercross `e55cf5e`
- 分支：`claude/gyo2-d3d12-pipeline-win`，從 `origin/gyo2` `dfe88d042` 開。工作樹 `D:\gyo-d3d12`
- 量測對象：#419 工作樹 `D:\gyo-f1\wt` 在 `f19651b56` 建好的 `gyo_sdl_gpu_tests.exe`，以及同一個建置目錄裡的 host-tools 函式庫
- 證據：`D:\gyo-d3d12\build\evidence\gyo2-d3d12-pipeline\`（不進 git）
- 依據的規則：gyo2 的 `AGENTS.md`（§1、§2），以及 `docs/architecture/target/README.md`〈每批事前宣告的檢查項〉
- 修訂紀錄：
  - 修訂 1（`de7ef0e3d`）：反映別模型 Fable／high 的敵對檢查。
  - 修訂 2：Mac 的 D3D12 卡在 Mac（DXC `2c84a1c`）上實測，發現 A1d 修不好 `fxaa.frag`。本機 dxc 1.9.2602 重現了同樣的結果，兩個方案也在本機實測過。推薦從 A1d 改為 A5。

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
- `shader_tool/tests/process_vertex_parameters_alone.hlsl` 只讀 `TEXCOORD1`，PS 的 r0 對到 VS 的 r1，配不起來。
- 這個 shader 只用在 shader tool 的測試，不在 gpu 測試裡，所以至今沒被發現。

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

| 選項 | 內容 | 碰到 `sdl.zh-Hant.md:195`（使用者 2026-11-24 核准「都經 SDL_shadercross」）？ | 本機實測（44 組 VS/FS，第 3.2 節） | 判斷 |
|---|---|---|---|---|
| **A5（推薦）** | Godot 式。只在 DXIL 這條路做：shadercross 產生 FS 的 SPIR-V 後，依配對的 VS 的輸出，替 FS 補上缺的 Input 變數（Location，整數加 Flat，再放進 OpEntryPoint 的介面），然後交給 `SDL_ShaderCross_CompileDXILFromSPIRV` | **不推翻**。兩步編譯都照舊經 shadercross，tool 只在兩步之間改 SPIR-V。第 195 行要加一句說明，不改原意 | **44／44 接上** | 採 |
| A1d＋改 fxaa | DXIL 這條路的 SPIR-V 由 tool 直接呼叫 DXC 產生，不帶 flatten；fxaa 的 `LumaAt(uv, offset)` 改成常數 offset（巨集） | **推翻使用者決定**：SPIR-V 不再經 shadercross | 44／44 接上 | 不採：等於要作者避開所有會觸發 legalization 的寫法，和 A3 的問題一樣；變數 offset 是常見寫法 |
| A1d | 同上，不改 fxaa | **推翻使用者決定** | 43／44，fxaa 仍接不上 | 不採：修不好 |
| A1 | 所有格式都改用不帶 flatten 的 SPIR-V | **推翻使用者決定** | 和 A1d 相同 | 不採：還會改到 Vulkan 和 Metal |
| A2 | DXIL 直接從 HLSL 編（`SKIP_SPIRV_ROUNDTRIP`） | 不推翻 | 未測 | 不採：shadercross 文件說 StructuredBuffer 不能用這條路（`SDL_shadercross.h:296`）；`Lighting.hlsli:87-88`、`Mesh3D.hlsli:20` 用了 StructuredBuffer |
| A3 | 每個 FS 都讀所有 varying | 不推翻 | — | 不採：補丁，每個作者都要記得 |
| A4 | 等上游修好，或升 DXC | 不推翻 | — | 不採：上游沒有 release。日後是 A5 的退路（第 3.4 節） |
| A6 | 把 SPIRV-Tools#6674 cherry-pick 進自己建的 DXC | 不推翻 | — | 不採：Windows 用的是預建 DXC，等於要多維護一個 DXC fork |

A5 的決定理由：
- 不依賴 DXC 在什麼條件下跑 legalization。作者用變數 offset、把資源當參數傳，都一樣成立。
- 不推翻使用者的決定。
- Vulkan 和 Metal 的位元組不變，只動 DXIL 這條路。
- 檢查項「這是不是在為舊形狀找位置」：不是。依 D3D 的連結規則，FS 的輸入 signature 應該等於配對 VS 的輸出，A5 直接把它做成這樣。和別家（第 3.5 節）在建置或建 pipeline 時連接兩個 stage 是同一種做法。

### 3.2 本機實測（dxc 1.9.2602.17、shadercross `e55cf5e`）

- 方法：用 #419 建置目錄的 host-tools 函式庫，連結出 `SDL_ShaderCross_CompileDXILFromSPIRV` 的探測程式。SPIR-V 用 dxc CLI 照 shadercross 的參數產生。A5 的補輸入用 Python 改 SPIR-V。最後解析 DXIL 的 `ISG1`／`OSG1`，照 D3D12 的連結規則比對。比對內容就是 T1 的判定。
- 腳本：`scratchpad\probe\`。結果：`options\probe-options.txt`。
- 配對：
  - fullscreen.vert × copy、tonemapping、fxaa、bloom 兩個
  - pass2d.vert × pass2d 兩個
  - mesh3d、particle 兩個、trail 的 VS × mesh3d／standard 系列
  - depth × depth
  - 測試和遊戲 shader（`plugins/sdl_gpu/tests/shaders`、`tests/content/shaders`、`shader_tool/tests/process_*`），依它 include 的 varying struct 配對：Mesh3D 的 19 個、Fullscreen 的 4 個
  - 共 44 組
- 結果：

| 方案 | 接上 | 接不上 |
|---|---|---|
| 現況（base） | 40 | 4：copy、tonemapping、fxaa、`process_vertex_parameters_alone` |
| A1d | 43 | 1：fxaa |
| A1d＋改 fxaa | 44 | 0 |
| A5 | 44 | 0 |

- 陽性對照：現況接不上的 copy、tonemapping、fxaa，正是實機出 #660 的那 3 組，證明這個判定和 runtime 一致。
- A5 補上的輸入：
  - 全畫面的 3 個 FS 補 `TEXCOORD0`。
  - mesh3d.frag 補 `TEXCOORD2-5`。
  - standard_unlit 補 `TEXCOORD3-5`。
  - 補完後，FS 的 signature 和 VS 的輸出一致，`SV_Position` 在最後的 register。`standard` 的 `SV_IsFrontFace` 由 PS 自己產生，照舊。
- 限界：
  - 這是探測，沒有走 tool 的實際程式路徑。tool 的 view 貼圖 register 是第二次編譯才定，探測用固定的 register，不影響 signature。
  - A5 補輸入後的 DXIL 有沒有通過 D3D12 runtime，要等實作後用 T2 確認。

### 3.3 A5 的設計

- **配對的來源**：依 render 的 ABI。
  - 內建 shader：shader tool 的 CLI 讓每個 fragment 指定它配對的 vertex stage。例如 `--shader copy.frag fragment <path> --links fullscreen.vert`。名稱最後定。這碰到工具的介面，`plugins/sdl_gpu/CMakeLists.txt:109-130` 的清單要跟著改。
  - material 的 FS 會配 mesh3d、particle、trail 或 material 自己的 VS。這些依 ABI 都輸出 `Mesh3DVarying`，所以補輸入時以 mesh3d.vert 為準，T1 再檢查所有實際配對。
  - 遊戲 shader（`--process`）：照 settings 的 `use`。`material` 對 `<include>/mesh3d.vert.hlsl`，`fullscreen` 對 `<include>/fullscreen.vert.hlsl`，編一次取得它的輸出（`ShaderTool.cpp:631-635`）。
- **輸出的型別**：用 SPIRV-Cross 的 reflection 讀 VS 的 stage output（location、基本型別、元件數）。tool 已經連結 `spirv_cross_c`（`ShaderTool.cpp:38`）。
- **改 SPIR-V**：自己寫最小的 SPIR-V 指令編輯，不引入新的外部 Component。
  - 新增的指令：型別（必要時）、Input pointer、OpVariable、Location，整數再加 Flat。
  - 把新變數放進 OpEntryPoint 的介面。
  - 探測版在 Python 約 120 行，C++ 估計相當。
- **只改 DXIL 那條路**：spirv、metallib、reflection 仍用 shadercross 原本的 SPIR-V。
- **錯誤**：配對的 VS 某個輸出，FS 已經在同一個 location 宣告了不同的型別時，tool 回錯誤（`Result`），不靜默覆蓋。

### 3.4 Replacement Criteria（寫進 `sdl.zh-Hant.md` 的 shader 工具節）

- 釘到含 SPIRV-Tools#6674 的 DXC，而且不補輸入也能通過 T1 時，拿掉 A5 的補輸入（回到 A4）。
- 要支援「FS 的輸入和 VS 的 varying struct 不同」（不是前綴，也不是同一個 struct）時，重新評估。

### 3.5 別家的做法（gyo2 `AGENTS.md` §2.1）

- **wgpu／naga**：建 pipeline 時同時拿到 VS 和 FS。
  - 把 interface struct 排成「location 由小到大，builtin 在後」（`naga/src/back/hlsl/writer.rs:741-744`）。
  - 再依 FS 的輸入刪掉 VS 多出來的輸出（`writer.rs:876-913`；`wgpu-hal/src/dx12/device.rs:332-372`）。
  - 讀的版本：`gfx-rs/wgpu@b5241ea0`。
- **Godot**：一個 shader 同時含各 stage，建置時用 Mesa NIR 的 `dxil_spirv_nir_link`，讓前後兩個 stage 一致。
  - 出處：`drivers/d3d12/rendering_shader_container_d3d12.cpp:392-408`，`godotengine/godot@5ba7e0ac`。
- **SDL_gpu**：shader 各自先編好，所以 A5 改在建置時，依 ABI 的配對，從 FS 這邊對齊 VS。方向和 naga 相反：naga 刪 VS 多出來的輸出，A5 補 FS 缺的輸入。因為一個 VS 要配多個 FS（例如 mesh3d 配所有 material），不能為了某一個 FS 刪 VS 的輸出。
- **Bevy**：經由 wgpu；Bevy 本身的源碼**未讀**。
- 支撐的 Feature：
  - Windows（主要平台）上的 HDR、MSAA、FXAA、fog、bloom、material、lighting、effects 路徑（渲染 A4、B1、D、E）。
  - 遊戲的 material 和 fullscreen shader（B2 的處理模式）。

## 4. 範圍 B：cube fallback 的清除（**請使用者決定要不要放進本卡**）

- **B1（推薦放進本卡）**：point shadow 的 fallback 改用 2D array 那套 scratch（2D depth）＋copy 來清。#538 會歸零。
- **B2**：另開一張卡。本卡只判 #660 為 0。
- **連帶影響（#419）**：#419 的 `render_f1_d3d12_check.py` 第 3 條判定是「沒有 D3D12 ERROR」。只要接上 debugger capture，這條判定在這台機器上就會因為 #538 一直是 FAIL。
  - 本次對照組實測：main、bc5 都通過，但各有 5 次 #538（`pr419-control\`）。render-F 卡的 dev_log `174327fdc` 也記了同樣的結果。
  - 選 B1：收得到驗證層訊息時，#419 的腳本可以判 PASS。
  - 選 B2：在 B 那張卡完成前，這條判定要嘛一直 FAIL，要嘛把 #538 排除。排除等於放寬判定，要由 #419 卡和使用者決定。
- 歸類：
  - SDL 3.4 的缺陷：允許 cube 當 depth target，但 DSV 不帶 slice。
  - 我們用錯：在 D3D12 上走了 SDL 做不對的那條路。
  - 測試沒涵蓋。

## 5. Test（gyo2 `AGENTS.md` §2.5：先 Red 再修）

### T1（新增，label `shader`；`CMakePresets.json` 的 filter 是 `cpu|shader`，所以 Windows 的 L1 會跑）

讀 DXIL container 的 `ISG1`／`OSG1`。格式：DXBC header 的 offset 28 是 part 數；每個 element 32 bytes，`<IIIIIIBBHI>`。

判定：
- FS 的每個 input element，在 VS 的 output 裡都要有同 semantic、同 index、同 register，而且 mask 被涵蓋。
- PS 自己產生的 system value 不算，例如 `SV_IsFrontFace`、`SV_SampleIndex`、`SV_PrimitiveID`、`SV_Coverage`。
- 這個判定等於在我們這邊再寫一次 D3D12 的連結規則。第 3.2 節已用實機的 #660 做過陽性對照；Green 之後還要用 T2 確認判定和 runtime 一致。

配對依用途（ABI 的分類）：
- `kFullscreenVertexSource` 配全畫面的 FS。
- `kPass2DVertexSource` 配 2D 的 FS。
- `kMesh3DVertexSource`、`kParticle*VertexSource`、`kTrailVertexSource` 配所有 material 的 FS。
- `kDepth*` 互配。
- 測試和遊戲 shader（`--process` 產生的 ShaderFile）依 settings 的 `use` 配對；material 另外加上它自己的 vertex variant。

完整性：
- 每個嵌入的 FS 都必須屬於一組配對，漏了就失敗。
- 在 Windows 上斷言配對數大於 0。

修之前的預期：fullscreen×copy、tonemapping、fxaa 和 `process_vertex_parameters_alone` 失敗（Red）。修之後 Green。

### T2（既有）

- Windows D3D12 上，`sdl_gpu.*` 的 gpu 測試 18 個全部通過。
- 經 debugger capture：#660 為 0 件；選 B1 時，D3D12 ERROR 全部為 0 件。
- 陽性對照：同一次 capture 仍收到 `#821` 的 WARNING。

### T3（只在 B1 時做）

- 在 D3D12 上把 fallback 的 6 面下載回來，每個 texel 都是 1.0。
- SDL 不讓下載 depth 時，停下回報。

### 突變（D184）

- 只跑和本批有關的：
  - T1 的 register 比對、semantic 比對、配對的完整性、配對數大於 0。
  - A5 的補輸入：例如不補、補錯 location、整數不加 Flat、不放進介面。
- 每個突變寫明預期會失敗的 Test 名稱。
- 一覽交別模型（Fable／high）做一次敵對檢查。
- 合併前在背景完整跑一次。

## 6. 停止條件

- 時間超過估計的 1.5 倍（17 小時），或單一問題超過 2 小時。
- 要改 SDL、SDL_shadercross 或 DXC 本身。
- 要放寬既有的判定。
- 找到回歸。
- 出現預期以外的差異。預期的差異如下：
  - 所有平台的 spirv、metallib 位元組和修改前相同。
  - 只有 FS 的 DXIL 改變，而且只是輸入 signature 補成和配對 VS 的輸出一致（第 3.2 節列出的補輸入）。
  - VS 的 DXIL 不變。
- A5 補輸入後的 DXIL 在 D3D12 runtime 上仍出 #660，或出現新的 D3D12 ERROR。

## 7. 估時（合計約 11 小時）

| 項目 | 時間 |
|---|---|
| T1 | 2h |
| A5（SPIR-V 編輯、reflection、CLI 配對、process 模式） | 4h |
| B1（若選） | 1.5h |
| D3D12 全部 gpu 測試、L1、突變 | 2h |
| 文件（`sdl.zh-Hant.md` 加一句、dev_log）與 PR | 1h |
| 第 7 點 CI 評估的整理 | 0.5h |

第 6 點（#419 對照組）已完成：拿掉讀取餘量時，驗證層沒有報越界讀取（GPU-based validation 沒開）。

## 8. 選項：debugger capture 要不要進 repo

- **C1（推薦）**：放進 `docs/architecture/target/v2/scripts/`，和 #419 的腳本同一處。只在 Windows 跑，逾時用 Python 做。
- **C2**：只當這次的除錯工具，不進 repo。
