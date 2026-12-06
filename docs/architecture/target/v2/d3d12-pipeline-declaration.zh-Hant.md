# 事前宣言：D3D12 繪圖管線建立失敗（v8-arch-gyo2-d3d12-pipeline）修訂 1

- 日期：2026-12-06
- 機器：Windows 11 26300、NVIDIA GeForce GTX 1060（驅動 32.0.15.8115）、D3D12 驗證層 enabled、dxc 1.9.2602.17
- 分支：`claude/gyo2-d3d12-pipeline-win`（從 `origin/gyo2` `dfe88d042` 開，已推送，沒有新 commit）；工作樹 `D:\gyo-d3d12`
- 量測對象：#419 工作樹 `D:\gyo-f1\wt` 在 `f19651b56` 建好的 `gyo_sdl_gpu_tests.exe`
- 證據：`D:\gyo-d3d12\build\evidence\gyo2-d3d12-pipeline\`（不進 git）
- 依據的規則：gyo2 的 `AGENTS.md`（§1、§2）與 `docs/architecture/target/README.md`〈每批事前宣告的檢查項〉
- 修訂 1 的來源：別模型的敵對檢查（Fable／high），加上 Mac 主會話與 Mac 的 D3D12 卡（2026-12-06）的補充

## 1. 任務卡第 2 點：怎麼拿到驗證層的訊息

選的路：**(a) 的變形**。自己寫一個最小的 Win32 debugger（Python ctypes，約 110 行），接住測試行程的 `OutputDebugString`。沒有下載 DebugView。

不選 (b) 的理由：
- SDL 3.4 不公開 `ID3D12Device`。
  - `SDL_GetGPUDeviceProperties`（`include/SDL3/SDL_gpu.h:2549`）只給名稱與驅動的字串（`SDL_gpu_d3d12.c:8975-9000`）。
  - 「同一個 adapter 的 device 是單例」這條路，要在 SDL 外面重新選出同一個 adapter，太脆弱。
- SDL 自己的轉送（`SDL_gpu_d3d12.c:8790-8810`）在這台機器上沒生效，log 裡沒有 D3D12 ERROR。
  - 推論是 in-box 的 `d3d12SDKLayers.dll`（10.0.26100）不回應 `ID3D12InfoQueue1`。**未確認**。

注意：doctest 偵測到 debugger 時，失敗會觸發中斷，所以要加 `-nb`。

## 2. 原因

### 2.1 PSO E_INVALIDARG

數量：
- 失敗的是 8 個 ctest（hdr、msaa、fxaa、fog、bloom、material、lighting、effects），裡面共 18 個 doctest case。
- #660 的次數：#419 的 ctest log 是 39 次；本次單一行程跑完全部是 42 次；逐 case 加總也是 42 次。
- 在 case 這一層，失敗和 #660 一一對應：通過的 case 都沒有 #660，失敗的 case 都有。

驗證層的原文：

```
D3D12 ERROR: ID3D12Device::CreateGraphicsPipelineState: Vertex Shader - Pixel Shader linkage error: Signatures
between stages are incompatible. Semantic 'SV_Position' is defined for mismatched hardware registers between the
output stage and input stage. [ STATE_CREATION ERROR #660: CREATEGRAPHICSPIPELINESTATE_SHADER_LINKAGE_REGISTERINDEX]
```

機制：
1. shader tool 的路徑是 HLSL →（SDL_shadercross 呼叫 DXC）SPIR-V →（SPIRV-Cross）HLSL →（DXC）DXIL（`ShaderTool.cpp:424-444, 531-535`）。
2. SDL_shadercross 一定同時傳 `-fspv-flatten-resource-arrays` 和 `-fspv-preserve-interface`（`SDL_shadercross.c:446-456`）。
3. flatten 會讓 DXC 跑 legalization。Mac 卡讀 DXC 源碼 `2c84a1c` 的結果：
   - `SpirvEmitter.cpp:949-966` 在 flatten 時開 legalization。
   - SPIRV-Tools 的 `RegisterLegalizationPasses` 不論 preserve-interface 旗標，最後都跑 `CreateRemoveUnusedInterfaceVariablesPass`（`optimizer.cpp:171`）。
   - 所以 FS 沒讀的 stage input 會被刪掉。
   - 實測（本機 dxc）：拿掉 flatten 或用 `-O0`，`TEXCOORD0` 就留著。
4. SPIRV-Cross 把 builtin（`SV_Position`）排在 location 變數之後。
5. 從 `EmbeddedShaders.cpp` 抽出 DXIL，用 `dxc -dumpbin` 看到：
   - `fullscreen_vert` 的輸出：`TEXCOORD0`→r0、`SV_Position`→r1。
   - `copy_frag`、`tonemapping_frag`、`fxaa_frag` 的輸入只有 `SV_Position`→r0。
   - D3D12 要求 PS 輸入的 register 和 VS 輸出對上，所以這三組配不起來。
   - `bloom_*_frag` 只讀 `uv`（r0），前綴對得上。
   - 證據：`dxil\*.sig.txt`。
6. 失敗的 18 個 case 都經過 copy、tonemapping 或 fxaa。
   - 這是從 case 名稱和路徑推論的。`--process` 產生的測試 shader 的 DXIL 沒有逐一 dump，所以「每個 PSO 對到哪個 shader」是推論。

上游：
- [SDL_shadercross#169](https://github.com/libsdl-org/SDL_shadercross/issues/169)（open）。維護者判定是 DXC 的缺陷。
- 修正在 [SPIRV-Tools#6674](https://github.com/KhronosGroup/SPIRV-Tools/pull/6674)（open，未合併），還沒有可以釘的 DXC release。
- Vulkan 和 Metal 按 location 對接，不受影響，所以 CI 的 Lavapipe 看不到這個問題。

### 2.2 另一個 D3D12 ERROR：#538 ClearDepthStencilView 在 SRV 狀態

- 117 個 case 裡，93 個各有 5 次，24 個沒有。單一行程跑完全部是 75 次。
- 不讓測試失敗。
- 來源：`GPUDevice.cpp:1693-1708`。建 device 時，把 point shadow 的 fallback（1×1 `CUBE_ARRAY`，6 面，`DEPTH_STENCIL_TARGET|SAMPLER`，`:1657`）逐面清成 far。
- SDL 3.4 的 D3D12 backend 給每個 subresource 的 DSV 都是 `D3D12_DSV_DIMENSION_TEXTURE2D`，沒有 array slice（`SDL_gpu_d3d12.c:3598-3603`）；但 transition 是對第 N 層做的（`:4434-4440`）。
  - 所以第 1〜5 面的 clear 實際上寫到第 0 面，觸發 #538，每次 5 次。
- 推論：在 D3D12 上，fallback 的第 1〜5 面沒被清成 far，內容未定義。會不會影響畫面，沒有測試涵蓋，也**未驗證**。
- SDL 對 `2D_ARRAY` 禁止 depth target（`SDL_gpu.c:1344-1348`），對 cube 和 cube array 沒禁（`:1280-1325`）。
- 實際的 render target 不用 cube，只有這個 fallback 用。2D array 已經用 scratch＋copy 繞過（`GPUDevice.cpp:1846-1872`）。

## 3. 範圍 A：PSO linkage（本卡主體）

### 3.1 選項

| 選項 | 內容 | 系譜 | 判斷 |
|---|---|---|---|
| **A1d（推薦）** | 只在 DXIL 那條路，用 tool 自己呼叫 DXC 編的 SPIR-V。參數照 SDL_shadercross，只拿掉 flatten。spirv、metallib、reflection 仍用 shadercross 的 SPIR-V。 | shadercross 的 `CompileUsingDXC`（`SDL_shadercross.c:321-480`）少一個參數 | 採 |
| A1 | 所有格式都改用不帶 flatten 的 SPIR-V | 同上 | 不採：Vulkan 和 Metal 不需要改，卻會改到它們的位元組和三個 host 的輸出，沒有好處 |
| A5 | Godot 式：DXIL 那條路依 ABI 的配對，替 FS 的 SPIR-V 補上缺的 Input 變數 | Godot `drivers/d3d12/rendering_shader_container_d3d12.cpp:392-408`（`dxil_spirv_nir_link`，`godotengine/godot@5ba7e0ac`） | 保留為 Replacement Criteria（見 3.3） |
| A2 | DXIL 直接從 HLSL 編（`SDL_SHADERCROSS_PROP_HLSL_SKIP_SPIRV_ROUNDTRIP_BOOLEAN`） | shadercross 的選項 | 不採：shadercross 的文件說用 StructuredBuffer 的 shader 不能用（`SDL_shadercross.h:296`）；`Lighting.hlsli:87-88`、`Mesh3D.hlsli:20` 用了，SDL 把 storage buffer 建成 raw SRV |
| A3 | 每個 FS 都讀所有 varying | — | 不採：補丁，而且要每個遊戲作者都記得 |
| A4 | 等上游，或升 DXC | #169、SPIRV-Tools#6674 | 不採：修正沒合併，也沒有 release。以後是 A1d 的退路（3.3） |
| A6 | 把 SPIRV-Tools#6674 cherry-pick 進自己建的 DXC | #169 的討論 | 不採：Windows 用的是預建 DXC，等於要多維護一份 DXC 的 fork 和三平台的建置 |

A1d 的決定理由：
- 問題只在 D3D 的 register 對接，所以只改 DXIL 這條路。
- FS 本來就和 VS 共用同一個 varying struct（`Fullscreen.hlsli`、`Pass2D.hlsli`、`Mesh3D.hlsli`）。只要 SPIR-V 留著 FS 宣告的輸入，就不需要知道配對。A5 需要配對資訊，還要改中間碼。
- 「是不是在為舊形狀找位置」：不是。DXIL 從保留宣告介面的 SPIR-V 產生，是從 D3D 的連結規則導出的。既有的路（shadercross 的 SPIR-V）只留給不受這條規則影響的格式。

### 3.2 A1d 依賴的前提和限界

- **前提**：DXIL 用的那份 SPIR-V 不能觸發 legalization。
  - flatten 以外，`SpirvEmitter.cpp:1673`、`:2228-2255`、`:3286`、`:3349`、`:5714`、`:7098-7120` 的寫法也會觸發（Mac 卡讀源碼）。
  - 實測（keep-inputs.txt）：render 的 FS 14 個、測試和 shader_tool 的 FS 26 個，共 40 個。只拿掉 flatten 時，全部保留 `-O0` 宣告的輸入；加 flatten 時，28 個掉輸入。`broken.frag` 故意編不過，不算。
  - 上面每一種觸發寫法沒有逐條造 shader 實測。
  - 這個前提由 T1 守：觸發時，Windows 的 L1 會紅。
- **resource array**：現在的 HLSL 沒有。
  - 掃描：0 件，rc=1；對照的樣式命中 30 件。
  - 遇到 resource array 時，tool 回報錯誤，說它不支援，不靜默改用 flatten。
- **只證到 SPIR-V 層**：不帶 flatten 的 SPIR-V 經 `SDL_ShaderCross_CompileDXILFromSPIRV` 之後，DXIL 的 signature 是否保留，**未實測**。
  - 檢查者讀源碼的判斷是可行：釘的版本裡，CompileDXILFromSPIRV 不做第二次 roundtrip（`SDL_shadercross.c:2443-2478`）；active variables 只用在資源（`:980`、`:1254`）。
  - 實作的第一步先實測這一點。不成立就停（第 6 節）。
- **範圍的限界**：
  - DXIL 只在 Windows 產生（`plugins/sdl_gpu/CMakeLists.txt:74-80`）。Linux 與 macOS 的 tool 只是多編一段不會執行的程式碼。macOS 的 fork DXC 不受影響。
  - 本機只能驗 Windows。
- **參數表漂移**：從 shadercross 抄來的參數表，在升 shadercross 的 pin 時不會自動跟上。
  - 程式註解會寫出處（檔名、行號、pin）。功能上的漂移由 T1 抓。

### 3.3 Replacement Criteria（寫進 `sdl.zh-Hant.md` 的 shader 工具節）

- 釘到含 SPIRV-Tools#6674 的 DXC，而且 shadercross 的 SPIR-V 在 T1 通過：回到全部經 shadercross 的路（A4）。
- 以下任一條成立時，評估 A5：
  - T1 紅，原因是 legalization 被觸發。
  - 要支援「FS 宣告的輸入和 VS 不同」。
  - 必須用 flatten。

### 3.4 這個選項會推翻的已決事項（gyo2 `AGENTS.md` §2.6，**要使用者同意**）

- `docs/architecture/target/v2/sdl.zh-Hant.md:195`「編譯器：HLSL → SPIR-V、SPIR-V → DXIL 用 DXC……都經 SDL_shadercross」。這一節由使用者在 2026-11-24 核准。
- A1d 之後，DXIL 用的 SPIR-V 由 tool 直接呼叫 DXC 產生。
- 這不違反 gyo2 `AGENTS.md` §1.4：DXC 的型別和呼叫只出現在 shader tool 的 adapter（`ShaderTool.cpp`）。這個檔已經直接 include `spirv_cross_c.h`（`:38`）。

### 3.5 別家的做法（gyo2 `AGENTS.md` §2.1，兩家）

- **wgpu／naga**：在建 pipeline 時同時拿到 VS 和 FS。
  - 把 interface struct 排成「location 由小到大，builtin 在後」（`naga/src/back/hlsl/writer.rs:741-744`）。
  - 再依 FS 的輸入刪掉 VS 多出的輸出（`writer.rs:876-913`；`wgpu-hal/src/dx12/device.rs:332-372`）。
  - 讀的版本：`gfx-rs/wgpu@b5241ea0`。
- **Godot**：一個 shader 同時含各 stage，建置時用 NIR 讓前後 stage 一致（上表 A5 的出處）。
- **SDL_gpu**：shader 是各自先編好，沒有建 pipeline 時一起轉譯的地方，所以兩家的作法都不能直接照做。A1d 改用「FS 保留它宣告的介面」來達成一致。
- **Bevy**：經 wgpu；Bevy 本身的源碼**未讀**。
- 支撐的 Feature：Windows（主要平台）上的 HDR、MSAA、FXAA、fog、bloom、material、lighting、effects 這些渲染路徑（渲染線 A4、B1、D、E），以及遊戲的 material／fullscreen shader（B2 的處理模式）。

## 4. 範圍 B：cube fallback 的清除（**要不要放進本卡，請使用者決定**）

- **B1（推薦放進本卡）**：point shadow fallback 改用和 2D array 相同的 scratch（2D depth）＋copy 來清。#538 就會歸零。
- **B2**：另開一張卡。本卡只判 #660 為 0。
- **連帶影響（#419）**：#419 的 `render_f1_d3d12_check.py` 第 3 條判定是「沒有 D3D12 ERROR」。
  - 接上 debugger capture 後，因為 #538，這條判定在這台機器上一直是 FAIL。
    - 本次對照組實測：main 和 bc5 都通過，但各有 5 次 #538（`pr419-control\`）。
    - render-F 卡的 dev_log `174327fdc` 也記了同樣的結果。
  - 選 B1：#419 的腳本收得到驗證層訊息時，就能判 PASS。
  - 選 B2：在 B 那張卡做完前，那條判定要嘛一直 FAIL，要嘛排除 #538。排除等於放寬判定，要由 #419 卡和使用者決定。
- 歸類：SDL 3.4 的缺陷（允許 cube 當 depth target，DSV 卻不帶 slice）＋我們用錯（走了 SDL 在 D3D12 上做不對的路）＋測試沒涵蓋。

## 5. Test（gyo2 `AGENTS.md` §2.5：先 Red 再修）

### T1（新增，標籤 `shader`，Windows 的 L1 會跑：`CMakePresets.json` 的 filter 是 `cpu|shader`）

內容：讀 DXIL container 的 `ISG1`、`OSG1`。
- 格式：DXBC header 的 offset 28 是 part 數，每個 element 32 bytes，`<IIIIIIBBHI>`。
- 判定：FS 的每個 input element 在 VS 的 output 裡都要有同 semantic、同 index、同 register，mask 也要被涵蓋。
- PS 自己產生的 system value（`SV_IsFrontFace`、`SV_SampleIndex`、`SV_PrimitiveID` 等不經 VS 的）不納入比較。
- 判定的依據是實機的 #660，也就是在我們這邊重寫一次 D3D12 的連結規則。所以 Green 以後，還要用 T2 確認判定和 runtime 一致。

配對依「用途」決定（ABI 的分類），不靠 `GPUDevice.cpp` 的程式路徑：
- 全畫面：`kFullscreenVertexSource` 配全部的全畫面 FS（copy、tonemapping、fxaa、bloom 的兩個）。
- 2D：`kPass2DVertexSource` 配 `pass2d`、`pass2d_linear`。
- 3D／material：`kMesh3DVertexSource`、`kParticle*VertexSource`、`kTrailVertexSource` 配所有 material 的 FS（`mesh3d*`、`standard*`）。
- depth：`kDepthVertexSource` 配 `kDepthFragmentSource`。
- 測試和遊戲的 shader（`--process` 產生的 ShaderFile，`plugins/sdl_gpu/tests/shaders`）：依 settings 的 `use`。material 配上面的 3D VS，再加上 material 自己的 vertex variant；fullscreen 配 fullscreen VS。

完整性：
- 每個嵌入的 FS 必須恰好屬於一組配對，漏掉的就失敗。
- 在 Windows 上，斷言 DXIL 的配對數大於 0，避免沒有 DXIL 時靜默通過。

修前：fullscreen×copy、tonemapping、fxaa 失敗（Red）。修後 Green。

### T2（既有）

- Windows D3D12 上，`sdl_gpu.*` 的 gpu 測試 18 個全部通過。
- 經 debugger capture：#660 為 0 件；選 B1 時，D3D12 ERROR 全部為 0 件。
- 陽性對照：同一次 capture 仍接到 `#821 CLEARDEPTHSTENCILVIEW_MISMATCHINGCLEARVALUE` 的 WARNING，證明 capture 有效。

### T3（只在選 B1 時）

- 在 D3D12 上，把 fallback 6 面的 depth 下載回來，每個 texel 都是 1.0。
- 若 SDL 不讓下載 depth 貼圖，就停下回報，另找判定。

### 突變（D184）

- 只跑和本批有關的：T1 的 register 比對、semantic 比對、配對的完整性、「配對數大於 0」。
- 每個突變寫明預期失敗的 Test 名稱。
- 突變的一覽交別模型（Fable／high）做一次敵對檢查。
- 合併前在背景完整跑一次。

## 6. 停止條件

- 時間超過估計的 1.5 倍（12 小時），或單一問題超過 2 小時。
- 要改 SDL、SDL_shadercross、DXC 本身。
- 要放寬既有的判定。
- 找到回歸。
- **預期的差異（先列出，用來判斷是否出界）**：
  - Windows 的 `EmbeddedShaders` 裡，spirv（以及 macOS 的 metallib）的位元組和修改前完全相同。
  - 只有 dxil 改變，而且改變的只限於 signature 補回宣告過的元素：
    - FS 輸入補回宣告的 varying（例：`copy_frag` 加 `TEXCOORD0`）。
    - VS 輸入補回宣告但沒讀的 attribute（例：`depth_vert` 加 `TEXCOORD1`、`6`〜`9`，`trail_vert` 加 `TEXCOORD7`）。
  - 加回的 VS attribute 不影響綁定：pipeline 本來就綁全部 10 個 attribute（`GPUDevice.cpp:662-683`）。
  - 出現這以外的差異就停下回報。
- 不帶 flatten 的 SPIR-V 編成 DXIL 後，signature 沒有保留宣告的輸入：停下回報，改評估 A5。

## 7. 估時（合計約 8 小時）

| 項目 | 時間 |
|---|---|
| 先實測 A1d 的 DXIL | 0.5h |
| T1 | 2h |
| A1d | 1h |
| B1（若選） | 1.5h |
| D3D12 全部 gpu 測試、L1、突變 | 1.5h |
| 文件（`sdl.zh-Hant.md`、dev_log）、PR | 1h |
| 第 7 點 CI 評估的整理 | 0.5h |

第 6 點（#419 對照組）已完成：拿掉讀取餘量時，驗證層沒有報越界讀取（GPU-based validation 沒開）。

## 8. 選項：debugger capture 要不要進 repo

- **C1（推薦）**：放進 repo 的驗證腳本（只在 Windows 跑，逾時用 Python 做）。實機驗證與 #419 的腳本都能拿到驗證層訊息。
  - 位置：`docs/architecture/target/v2/scripts/`，和 #419 的腳本同一處。
- **C2**：只當這次的除錯工具，不進 repo。
