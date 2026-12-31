<!-- batch: old-architecture-target-v2 -->
# 事前宣言：Windows L1 用 WARP＋D3D12 驗證層跑 gpu 測試（v8-arch-gyo2-windows-warp-ci）修訂 1

- 日期：2026-12-08
- 分支：`claude/gyo2-windows-warp-ci`（PR #457，draft，base `gyo2`），從 `origin/gyo2` `1b191dd5d` 開
- 來源：`rebuild-batch-plan.zh-Hant.md`〈後續小事〉「Windows CI 用 WARP＋D3D12 驗證層跑 gpu 測試」（D3D12 卡 #455 交來）
- 依據的規則：gyo2 的 `AGENTS.md`（§1.4、§2、§3）
- 證據：主 checkout 的 `build/evidence/gyo2-windows-warp-ci/`（不進 git）
- SDL 的行號：SDL 3.4.0，`<任一建置>/_deps/sdl3-src/`
- 核准：使用者 2026-12-08「其他照建議」（主會話轉達）：W1、G0、M1、範圍是全部 gpu 測試；HANDOFF `v8-arch-gyo2-approve-457-warp-ci`（`31e211cf1`）
- 修訂紀錄：
  - 修訂 1（2026-12-08）：實作的 run 碰到第 7 節的停止條件「SDL 的轉送在 runner 上沒有輸出」，原因是 SDL 3.4.0 的缺陷（第 10 節）。使用者「照建議」（主會話轉達）：決定 1 選 F1，用 SDL 的 patch 修轉送，收訊息照 M1；決定 2，4 個遊戲與範例程式與 `sdl_gpu.frames`、`sdl_gpu.budget` 留著當冒煙測試。第 0 節「不改 SDL」、第 4.1 節的理由、第 8 節的改動檔案跟著改。

## 0. 為什麼做、做到哪裡

Windows 的 L1 只建置 gpu 測試、不跑。#660（VS／PS 的 linkage 錯誤）因此沒被 CI 抓到，到使用者的實機（GTX 1060）才發現。
這批讓 Windows 的 L1 在 WARP（Windows 內建的軟體 D3D12 裝置）上跑 gpu 測試，並把 D3D12 驗證層報的錯誤算成失敗。

不做的事：改測試的判準、改產品程式。SDL 只加一個上游已有的修正當 patch（修訂 1，第 10 節）；原本寫的是「不改 SDL」。

## 1. 探測的結果（run 48035051414，windows-2025，2026-12-08 10:00 UTC）

先在本 PR 的分支上 dispatch 一次 L1。Windows row 在建置前跑探測腳本（`build/ci/windows/d3d12_probe.py`，實驗用，實作時拿掉），其他 row 直接結束。log 在 `probe-run-48035051414-windows.log`。

| 項目 | 結果 |
|---|---|
| OS | Windows build 26100（Server 2025） |
| 顯示裝置 | 只有 `Microsoft Hyper-V Video`，沒有 GPU |
| `EnumAdapters1` | [0] `Microsoft Basic Render Driver`（vendor 0x1414、device 0x008c，flags 0）、[1] 同名（flags 0x2，software） |
| `EnumAdapterByGpuPreference(HIGH_PERFORMANCE)` | 順序與上面相同，第 0 個是 Basic Render Driver |
| Graphics Tools（`Tools.Graphics.DirectX~~~~0.0.1.0`） | 映像**已裝**（`Installed`），`System32\d3d12SDKLayers.dll` 存在；`Add-WindowsCapability` 6 秒、沒有變化 |
| `D3D12GetDebugInterface` | S_OK（驗證層載得到） |
| 驗證層開著、在 adapter 0 建 device（11_0） | S_OK |
| `QueryInterface(ID3D12InfoQueue1)` | S_OK |

vendor 0x1414／device 0x008c 是 WARP。兩個 adapter 都是 WARP：第 0 個是 VM 上以 render-only 的形式掛的那份，第 1 個是軟體 adapter 那份。

這推翻了任務卡的兩個前提：
- 「SDL 沒有選 WARP 的開關」仍然成立，但 runner 上本來就只有 WARP，不需要選。
- 「驗證層要另外裝」不成立，映像已經裝好。

## 2. 選 WARP 的做法

SDL 的做法：
- Windows 上的 driver 順序是 Metal、D3D12、Vulkan（`src/gpu/SDL_gpu.c:319-325`）。不指定時，SDL 會選 D3D12。
- 選 adapter 時取 `EnumAdapterByGpuPreference` 的第 0 個（`src/gpu/d3d12/SDL_gpu_d3d12.c:8932-8946`；PrepareDriver 的探測在 `:8513-8527`），沒有參數可以換。
- 建立時的 property（`include/SDL3/SDL_gpu.h:2338-2355`）裡，D3D12 只有 `ALLOW_FEWER_RESOURCE_SLOTS` 和 `SEMANTIC_NAME` 兩個。
- hint 裡唯一的 WARP 是 `SDL_HINT_RENDER_DIRECT3D11_WARP`（`include/SDL3/SDL_hints.h:3103-3118`）。它屬於 2D renderer 的 D3D11，與 GPU API 無關。
- 上游 main（2026-12-08 抓的 `SDL_gpu_d3d12.c`，10158 行）也沒有 WARP 或選 adapter 的選項。抓下來的檔在證據資料夾。

| 選項 | 做法 | 判斷 |
|---|---|---|
| **W1（推薦）** | 不選。依探測，runner 上 `EnumAdapterByGpuPreference` 的第 0 個就是 WARP。CI 用 `SDL_LOGGING=gpu=info` 讓 SDL 印出 `D3D12 Adapter: …`（`:8981`），判定時要求每一行都是 `Microsoft Basic Render Driver` | 不改程式。如果哪天 runner 換成有 GPU 的機器，判定會失敗，不會悄悄改測別的裝置 |
| W2 | 環境變數 | SDL、DXGI 都沒有選 adapter 的環境變數。dxcpl 的「Force WARP」是登錄檔設定，沒有公開文件，也沒有確認對 D3D12 有效 |
| W3 | SDL 的 property 或 hint | 3.4 和上游 main 都沒有 |
| W4 | 我們的 adapter 在建立 device 前處理 | `SDL_CreateGPUDevice` 不收 adapter，SDL 會自己列舉。要做只能 patch SDL（帶著 fork），不符合 §1.4，也不符合 §2.1「先照成熟的實作」 |

別家：
- wgpu 的 CI（`gfx-rs/wgpu` `.github/workflows/ci.yml:716-724`）會裝 WARP 和 Agility SDK。
- 它能在 Windows 上指定 WARP，是因為 wgpu-hal 自己列舉 adapter。SDL 沒有這一層，這個做法不能照搬。
- wgpu 裝新版的 `d3d10warp.dll`，是為了用新版 WARP，不是為了選裝置。我們用映像內建的 WARP（build 26100）。改用新版 WARP 是另一個決定，不在這批做。

## 3. 驗證層怎麼開

| 選項 | 做法 | 判斷 |
|---|---|---|
| **G0（推薦）** | 用映像已裝的 Graphics Tools，不加安裝步驟。如果驗證層不見了，第 4 節的陽性對照（#821）會消失，判定失敗（fail closed） | 0 秒。驗證層在不在，由對照確認，不另加檢查 |
| G1 | 每次執行 `Add-WindowsCapability -Online -Name Tools.Graphics.DirectX~~~~0.0.1.0`（DISM 是同一個 capability，只是呼叫的介面不同） | 已裝時 6 秒、沒有作用。映像拿掉它時才有用，但 G0 的對照已經會報錯 |
| G2 | NuGet 的 Agility SDK（`Microsoft.Direct3D.D3D12`）裡的 `d3d12SDKLayers.dll` | Agility SDK 要求 exe 匯出 `D3D12SDKVersion`／`D3D12SDKPath`，D3D12Core 的版本也要對上。SDL 3.4 沒有支援，要在測試 exe 裡加 Windows 專用的匯出。wgpu 能這樣做，是因為 wgpu-hal 本身支援（`install-agility-sdk`） |

## 4. 跑哪些、訊息怎麼收、什麼算失敗

### 4.1 跑哪些

跑全部 label `gpu`，和 Linux 一樣：`sdl_gpu.*` 18 個（含 `sdl_gpu.timing`），加上 `object_connect.main`、`object_fps_pvp.main`、`object_fps_pvp.main_connect`、`window_mode.example`。
任務卡要求的下限是 `sdl_gpu` 的 gpu。後面 4 個是遊戲與範例的程式。
修訂 1 更正：原本的理由是「它們會經過遊戲的 shader，可以順便驗證」，這不成立。產品建 device 時用預設值 `debug=false`（`plugins/sdl_gpu/src/SDLGPUPlugin.cpp:178`），這 4 個程式和 `sdl_gpu.frames`、`sdl_gpu.budget` 的 device 都沒開驗證層（run 48050514099：23 個 device 裡 16 個開著）。它們照舊跑，當 WARP 上的冒煙測試（程式起得來、畫得出幀、正常結束）。產品要不要能開驗證層，由主會話記進〈後續小事〉，不在這批。
如果這 4 個在 runner 上因為視窗或桌面的關係跑不起來，停下回報（第 7 節），不悄悄拿掉。

### 4.2 訊息怎麼收

| 選項 | 做法 | 判斷 |
|---|---|---|
| **M1（推薦）** | 一般的 `ctest -L gpu`（和 Linux 的 gpu 步驟同一個形狀）。SDL 自己把驗證層的訊息轉成 log：CORRUPTION 和 ERROR 印成 `D3D12 ERROR: … [類別 嚴重度 #id]`，其他印成 `D3D12 WARNING: …`（`SDL_gpu_d3d12.c:8700-8788`，格式在 `:8771-8787`；註冊在 `:8790-8811`，`:9106-9109` 呼叫）。log 經 stderr 進 CTest（`src/SDL_log.c:708-716`）。CTest 把每個測試的輸出寫進 `gpu-tests.xml`，passed 的輸出不截斷（`--test-output-size-passed`）。之後用一支小腳本讀 xml 判定 | 測試的跑法、timeout、環境變數、junit 都和 Linux 相同，完成條件要的 tests.xml 也直接有。這條路靠 `ID3D12InfoQueue1`：使用者的實機上沒生效（#455），但 runner 上有（第 1 節）。哪天沒了，對照會消失、判定失敗 |
| M2 | #455 的 debugger capture（`scripts/sdl_gpu_d3d12_capture.py`）直接用 | 已在實機驗過，不靠 SDL 的轉送，件數可以對帳。但它只列 `sdl_gpu.*`，「跑了至少一個 case」的檢查只適用 doctest（後面 4 個是看 exit code 的程式），不讀 CTest 的 ENVIRONMENT 屬性，也不出 junit。還有，它放在 `docs/` 下：`ci_scope.py:21,45` 把 `docs/` 都算成文件，只改這支腳本的 PR 可能沿用舊的 L1 或跳過 L1。要給 CI 用，得搬出 `docs/`，並改上面三點 |
| M3 | DBWIN（系統的 OutputDebugString 緩衝區）包住一般的 ctest | 不用 debugger 也收得到。但 DBWIN 只能有一個接收者，忙的時候會丟訊息，沒辦法對帳；這是沒驗過的新程式 |

M2 留給 `ID3D12InfoQueue1` 不生效的實機用，不動。

### 4.3 什麼算失敗

新的判定腳本放在 `build/ci/windows/`，不放 `docs/`，理由同上。它讀 `gpu-tests.xml`，下面任何一條成立，就讓這一步失敗：
1. CTest 判某個測試失敗：exit code 不是 0、timeout，或 CTest 自己的 FAIL_REGULAR_EXPRESSION（例如 `test cases: +0`）。這一條 ctest 本身就會讓步驟失敗。
2. 任何測試的輸出裡，`D3D12 ERROR:` 的行數大於 0。SDL 的格式裡 CORRUPTION 也算在這一類（`:8771`）。
3. 陽性對照不成立：全部輸出裡沒有 `D3D12 WARNING: … #821`。#821 是 SDL 的 clear value 不符，#455 拿它當對照（實機上 185 次）。少了它，第 2 條的 0 沒有意義。另外，輸出裡沒有 #821 的測試會列出來，和 #455 一樣。
4. adapter 不是 WARP：沒有任何 `D3D12 Adapter:` 行，或有任何一行不是 `Microsoft Basic Render Driver`。

這一步的環境：`SDL_GPU_DRIVER=direct3d12`（固定用 D3D12，不靠 driver 順序）、`SDL_LOGGING=gpu=info`（印出 adapter 名稱和 WARNING）、`SDL_AUDIODRIVER=dummy`。
跑的條件和 Linux 的 gpu 步驟相同：`!cancelled()`，而且建置成功。所以 cpu 測試失敗時，gpu 步驟照樣會跑。

限界（寫進 dev_log）：
- DXGI 的訊息只走 OutputDebugString，不經 SDL 的轉送，這裡收不到。
- WARNING 除了 #821，其他只記數量，不算失敗。

## 5. 對 L1 時間的影響

現況（實測，`gh run view`）：Windows 的 L1 是三個平台裡最慢的。
- run 48010235557：Windows 57 分 23 秒、Linux 38 分 48 秒、macOS 45 分 01 秒。
- run 47991975462：Windows 56 分 07 秒、Linux 43 分 58 秒、macOS 42 分 01 秒。

所以 Windows 多出來的時間，會一比一加在 L1 的總時間上。

- 安裝驗證層：G0 是 0 秒。
- 跑 gpu 測試：Linux 的 Lavapipe 是 17 秒（run 48010235557）。WARP 的時間要在實作的 run 裡實測，報告寫實際的數字。
- Linux 和 macOS：新步驟只在 Windows 跑（`runner.os == 'Windows'`），這兩個平台的 job 內容不變。實作的 run 會拿它們的時間和上面兩個 run 比。

## 6. 陽性對照（確認 CI 真的抓得到）

照 D184 只跑相關的突變：在 PR 分支上加一個暫時的 commit，套用既有的突變 `d3d12-no-restore`。它就是 #660 修正前的狀態：不補回 FS 的輸入（`docs/architecture/target/v2/scripts/sdl_mutations.json`）。

預期的結果：
- 主 ctest 的 `sdl_gpu.linkage`（label cpu，靜態檢查）失敗。
- gpu 步驟也失敗。
- 判定腳本的第 2 條，#660 大於 0：gpu 步驟自己抓得到，不靠靜態檢查。

確認之後用 `git revert` 撤掉（不 force push），再跑一次全綠的 L1，當最後的結果。
如果需要第二個對照，用 `d3d12-point-fallback-first-face`（#538 那一類），只在第一個對照的結果說不清楚時才跑。

## 7. 停止條件

下面任何一條發生，就停下回報，不自己放寬：
- WARP 上的像素比對失敗（Lavapipe 上會過的測試）。不改容差，交給使用者決定。
- 4.1 的 4 個程式在 runner 上跑不起來（例如沒有可以顯示的桌面）。
- 乾淨的狀態下就出現 `D3D12 ERROR`（WARP 上的新錯誤）。記下原文，交使用者決定是修還是另開卡。
- 沒有 #821，或 SDL 的轉送在 runner 上沒有輸出。這時改用 M2，但要先問。
- Windows 的 L1 比現況多 5 分鐘以上（看兩個 run）。
- Linux 或 macOS 的 L1 變紅或明顯變慢。
- 照規則：調查超過估計的 1.5 倍，或單一問題超過 2 小時。

## 8. 改動的檔案、估時、模型與檔位

改動：
- `.github/workflows/cross-platform.yml`：Windows 的 gpu 步驟；summary 表格的「GPU tests」一列與最後的說明文字。拿掉探測的實驗步驟。
- `build/ci/windows/d3d12_messages.py`（新）：第 4.3 節的判定。拿掉 `build/ci/windows/d3d12_probe.py`。
- `tests/common/ci/test_d3d12_messages.py`（新，純淨 Code Review 後加）：用 SDL 的 log 行固定判定。
- `plugins/sdl/patches/gyo-d3d12-info-callback-cookie.patch`（修訂 1）、`plugins/sdl/CMakeLists.txt` 的補丁標記檢查、`sdl.zh-Hant.md`〈SDL 的補丁〉的表。
- `docs/architecture/target/v2/sdl.zh-Hant.md:235`：「L1 只在 Linux 的 Lavapipe 跑」改成也在 Windows 的 WARP 上跑（D3D12＋驗證層）。
- `docs/dev_logs/2026_12_08_gyo2_windows_warp_ci.zh-Hant.md`：和這批同一個變更提交。
- 不動：`HANDOFF.md`、批次表（由主會話記）、M2 的 capture 腳本。

估時：
- 實作與文件約 1.5 小時。
- CI 三次（實作、陽性對照、revert 後），每次 Windows 約 60 分鐘，實際經過約 3.5〜4 小時。
- 上限照停止條件。

上段或下段：判為下段。理由：不碰 Design Invariants、協議、資料格式、公開介面，也不是事故或回歸的修正（#660 已由 #455 修好）；只是在合併門檻多一道檢查。

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus 5.5／high（本卡會話自己） | 規則：實作用 Opus／high |
| 審查者（純淨 Code Review） | `pure-code-reviewer`：Fable／high | AGENTS §3。範圍只給 diff 的檔案，不給意圖 |
| 檢驗者 | 同實作者 | 這批沒有改既有測試的判定 |

## 9. 請使用者決定

1. 選 WARP：W1（不選，用 adapter 名稱判定）。推薦 W1。
2. 驗證層：G0（用映像內建的，靠 #821 對照 fail closed）或 G1（每次 `Add-WindowsCapability`，多 6 秒）。推薦 G0。
3. 訊息怎麼收：M1（一般的 ctest＋SDL 的轉送＋判定腳本）或 M2（把 #455 的 debugger capture 搬出 `docs/`，再擴充）。推薦 M1。
4. 範圍：全部 label `gpu`（含 4 個遊戲與範例的程式），或只跑 `sdl_gpu.*`。推薦全部。

## 10. 修訂 1：SDL 的轉送沒有輸出

### 10.1 碰到的停止條件

- run 48041562956（實作的第一次）：22 個 gpu 測試在 WARP 上全過（21.9 秒），23 個 device 都在 `Microsoft Basic Render Driver`。但輸出裡沒有任何 `D3D12 WARNING`／`D3D12 ERROR`，判定以「沒有 #821」失敗（fail closed）。
- run 48050514099（診斷）：同一個步驟之後，用 #455 的 debugger capture 收 OutputDebugString。驗證層發出 382 筆訊息，#821 有 188 筆，D3D12 ERROR 0，18 個 `sdl_gpu.*` 全過，件數對帳一致。所以驗證層有在動，是 SDL 沒把訊息轉出來。

### 10.2 原因

SDL 3.4.0 的 `D3D12_INTERNAL_TryInitializeD3D12DebugInfoLogger`（`SDL_gpu_d3d12.c:8790-8811`）呼叫 `ID3D12InfoQueue1::RegisterMessageCallback` 時，最後一個參數 `pCallbackCookie` 傳 `NULL`，也不看回傳值。
- header 把這個參數標成 `_Inout_ DWORD *`（`src/video/directx/d3d12sdklayers.h:3866-3870`）。
- 上游 libsdl-org/SDL#16327（`67bf94eed5`，2026-09-20 合併）寫明：傳 `NULL` 會回 `E_INVALIDARG`。修法是傳一個 cookie。
- 我直接查過 release 的原始碼：3.4.0、3.4.16 沒有這個修正，3.4.18、3.4.22 有。
- #455 當時推論「in-box 的 `d3d12SDKLayers.dll` 不回應 `ID3D12InfoQueue1`」，可能也是這個缺陷：runner 上 `QueryInterface(ID3D12InfoQueue1)` 是 S_OK（第 1 節），卻一樣沒有輸出。實機上沒有重驗，**未確認**。

### 10.3 比過的選項與決定

| 選項 | 做法 | 判斷 |
|---|---|---|
| **F1（採用）** | 把 #16327 做成 `plugins/sdl/patches/` 的 patch，照兩個前例（`gyo-cocoa-*`）接上套用機制（`ApplyPatches.cmake`）與 configure 時的標記檢查 | 修源頭；使用者 GTX 1060 上的轉送也一起修好。三個平台各重建一次 SDL |
| F2 | 改用 M2：#455 的 debugger capture 搬出 `docs/`，在 CI 跑（診斷 run 實測 9 秒） | 不改 SDL，但只涵蓋 `sdl_gpu.*`，實機上 SDL 的轉送還是壞的 |
| F3 | SDL 升到 3.4.18 以上 | 範圍大，要另開卡 |

使用者的決定：「照建議」（主會話轉達）。理由：修源頭，實機也一起修好。
patch 的移除條件：升到 3.4.18 以上（上游已含）。

上游另一個修正 libsdl-org/SDL#16328（`081dc4110a`：`ID3D12InfoQueue1` 不可用時，改在 Submit／Cancel 時從 `ID3D12InfoQueue` 抽訊息）**不帶**。理由：
- 它只在沒有 `ID3D12InfoQueue1` 時才走到。runner 上有（第 1 節），CI 測不到這條路，帶了也驗不了。
- 改的面大：7 處、約 49 行，動到 renderer 結構、Submit、Cancel、視窗釋放、renderer 銷毀。patch 的維護成本和面積成正比。
- 實機（Windows 11 26300）上沒有轉送，用 10.2 的 cookie 缺陷就解釋得了，看不出需要它。

### 10.4 驗證

- patch 對 3.4.0 的原始碼用 `git apply` 套得上，反向檢查（`ApplyPatches.cmake` 判斷「已套用」的方法）也過。
- 實作的 run 要看到：`D3D12 WARNING … #821` 經 SDL 出現在 JUnit 裡，判定 PASS；陽性對照（第 6 節）的 #660 經 SDL 出現。
