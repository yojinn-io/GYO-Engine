# 2026-12-06 D3D12 繪圖管線建立失敗：FS 補上配對 VS 的輸出（A5）、cube fallback 逐面清除（B1）（`v8-arch-gyo2-d3d12-pipeline`）

Owner：「任務卡」D3D12 繪圖管線建立失敗（Windows 實作卡；溝通經 Mac 的同名任務卡轉主會話）。分支 `claude/gyo2-d3d12-pipeline-win`（工作樹 `D:\gyo-d3d12`）。作者 Opus 5.5／high。宣告：[d3d12-pipeline-declaration.zh-Hant.md](../architecture/target/v2/d3d12-pipeline-declaration.zh-Hant.md) 修訂 2（`2b74b34d5`）。

## 前提

1. 使用者決定（2026-12-06，Mac 卡轉來）：核准修訂 2，原話「照建議。」。主會話呈給使用者的建議（原樣）：
   - A：A5。
   - B：B1，#538 放進本卡，含 T3。
   - C：C1，debugger capture 腳本放進 docs/architecture/target/v2/scripts/。
   - 附帶一條：Fable 的敵對檢查是在修訂 1（當時推薦 A1d）做的。A5 實作前，修訂 2 的 A5 部分要再交別模型 Fable／high 檢查一次。檢查有 blocker 就停下回報；沒有就開工。
   - 估時約 11h，停止條件照宣告 §6（17h／單一問題 2h；補輸入後仍出 #660 或新 ERROR 就停）。
2. 比過的選項與理由：宣告 §3.1、§3.2（44 組實測：現況 40／A1d 43／A1d＋改 fxaa 44／A5 44）、§4（B1／B2）、§8（C1／C2）。
3. 主會話的指示：開工後把這次核准記進本 dev_log。

## 修訂 2 的 A5 敵對檢查（Fable／high，2026-12-06）

- 結果：1 個 blocker（B-1，§5 的 Red 與突變達不成）、5 個 major（M-1 內插修飾改變 register 排法；M-2 矩陣、陣列未定義；M-3 T1 比對不全、例外清單開放、配對表手抄三份；M-4 碰到 `sdl.zh-Hant.md:198`「ABI 不在工具判」、`--links` 的第二個呼叫者；M-5 少列 A5′＝補回 FS 自己宣告的輸入）。
- 作者重跑確認：B-1 第 1 點（`process_vertex_parameters_alone` 被工具拒絕，`ShaderTool.cpp:987`，不產出 ShaderFile）；M-1（`interp`、`nopersp` 在 A5 原型下仍接不上，照抄 VS 的內插 decoration 後接上）；M-2（矩陣、陣列讓原型丟 `KeyError`）。
- 證據：本機 `D:\gyo-d3d12\build\evidence\gyo2-d3d12-pipeline\review-a5\`（`cases.py`、`mut.py`、`fix.py`、`out\`、`cases-rerun.txt`、`fix-rerun.txt`）。
- 依核准的附帶條件停下，經 Mac 卡回報，未動產品程式。
- 另依 Mac 卡的要求實測 `-fcgl` 與 legalization（帶 flatten）的 FS 輸入：37 個 FS，留下的輸入的型別與全部 decoration（Location、內插、BuiltIn）都和 `-fcgl` 相同，legalization 只刪不搬。證據：`build\evidence\gyo2-d3d12-pipeline\fcgl-locations\`。

## 使用者決定：寫修訂 3（2026-12-07，使用者在 Mac 卡直接說）

原話：「這個照你建議。」Mac 卡的建議（原樣）：
- 選 1：寫修訂 3，內容照你提的選項 1——
  - Red 改成實際可達的 3 個，另加兩個新 fixture（只讀 color 的 material、只讀 SV_Position 的 fullscreen）。
  - T1 加陰性對照、比 component type、SV 改封閉清單。
  - 處理 M-1（A5 照抄 VS 的內插 decoration）、M-2（矩陣、陣列先回 Result 錯誤並指出哪個 varying）。
  - 處理 :198 與 --links 的第二個呼叫者（shader_tool/CMakeLists.txt:74-76）。
  - 把 A5′ 列為選項；minor 一併修；估時重算。
- 修訂 3 裡 A5 和 A5′ 要以同等分量比較，不預設 A5 勝出。A5′ 請用你剛做的 -fcgl Location 實測當證據，並補跑「A5′ 補完後 DXIL」的 44 組配對檢查；M-2 對 A5′ 也要定義。
- 兩個方案各自碰不碰 sdl.zh-Hant.md:195 與 :198（「ABI 不在工具判」），都要明標「推翻使用者決定」與否。
- A5′ 下 T1 的配對檢查仍然需要（FS 宣告的 struct 和 VS 不一致時 A5′ 修不了），但只當檢查用，不當補輸入用。
- 寫完再交 Fable／high 檢查一次；有 blocker 停下回報。修訂 3 送審，使用者核定 A5／A5′ 後才開工。產品程式在那之前不動。

## 修訂 3（`6730f0f36`）與它的 Fable／high 檢查（2026-12-07）

- 新實測（`options3\`）：44 組在 A5（照抄內插 decoration）與 A5′ 都接上，兩案的 FS DXIL 逐位元組相同；邊界 9 組見宣告第 3.2 節。
- 檢查結果：沒有 blocker，6 個 major（宣告第 10 節）。其中 M-1 指出經 shadercross 除錯名通道傳 `-fcgl` 的 A5′ 變體（作者確認 `SDL_shadercross.c:468-473`），所以第 9 節的提問暫不交使用者，下次寫修訂 4。證據：`review-rev3\`。
- 使用者 2026-12-07 指示收工後關機；本機工作到此。

## 修訂 4（2026-12-08）

- 新實測（`options4\`）：A5′ 的宣告經 shadercross 的除錯名通道傳 `-fcgl`（A5′-name）讀，53 件和 dxc CLI 的 `-fcgl` 全同，補完的 FS DXIL 逐位元組相同（51／51，另 2 組拒絕）。Fable 的 narrow2、centroid、sample、matread、subset 由作者重跑（`review-rev3\edge2-rerun.txt`）。
- 推薦 A5′-name；`:195` 的核准來源更正為 HANDOFF `v8-arch-gyo2-sdl-r2a-shader-tools`（「R2a 的 shader 管線照 master 做」）。
- 使用者決定：修訂 4 的 Fable 檢查開始後停掉。原話「トークン足りないので、Fableモデルしないほうがいいです」。比過的選項：Opus／high 檢查（同作者模型，報告註明）、不另外檢查直接送審、Sonnet 檢查當參考。選「不另外檢查，直接送審」。理由：token 不足。出處：本會話 2026-12-08。navigator 規則的敵對檢查下限這次沒有滿足，已寫進宣告第 10 節。
- 範圍的確認（Mac 卡問：「不用 Fable」只管這次的宣告檢查，還是也管實作後的純粋な Code Review）：使用者 2026-12-08 在本會話答「今回だけ」——只限修訂 4 的宣告檢查，實作後的 Code Review 照任務卡用 Fable／high。

## 使用者決定：核准修訂 4（2026-12-08，主會話，Mac 卡轉來）

原話：「照建議」。主會話轉來的內容（原樣）：
- 範圍 A 採 A5′-name。
- :195 的原意：主會話的判斷是不違反，使用者照這個建議。理由是正式編譯照舊經 shadercross，讀宣告也走同一個 shadercross 呼叫；風險在依賴沒寫進文件的行為，而它失效時 T1a 或建置會變紅。
- :195 照宣告只加一句說明，字面不動。
- 實作後的純粹 Code Review 照「今回だけ」用 Fable／high。
- B1、C1 照先前核准。
- 停止條件照宣告：估時 13h，停止線取 1.5 倍。
- 請把核准記進 dev_log 再開工。

比過的選項：宣告修訂 4 第 3.1、3.3 節（A5′-name／A5′-proc／A5′-api／A5）。開工時刻：2026-12-08。

## 做了什麼

時刻是本機（Windows，GTX 1060，驅動 32.0.15.8115）的檔案時間戳。核准記進本檔 10:29，實作從那時開始。

### 範圍 A：PSO linkage（A5′-name）

- `plugins/sdl_gpu/src/adapters/sdl/ShaderTool.cpp`：DXIL 那條路、fragment stage 才做。同一個 `CompileSpirv` 再呼叫一次，除錯名屬性設 `-fcgl`（shadercross 把它原樣放進 DXC 的引數），得到 FS 宣告的全部輸入；把正式 SPIR-V 裡缺的 location 補回去（型別、Location、內插 decoration：NoPerspective、Flat、Centroid、Sample），再交 `SDL_ShaderCross_CompileDXILFromSPIRV`。宣告的輸入有不是 32-bit 純量或向量的（矩陣、陣列）就失敗，訊息帶 varying 的名字。
- 測試：
  - T1 比較器 `plugins/sdl_gpu/tests/DxilLinkage.hpp`（讀 DXIL 的 ISG1／OSG1）。陰性對照每條帶標籤（`[lk-register]` 等）。
  - T1a `sdl_gpu.linkage`（label `cpu`）：render 的 ABI 會配的 122 組，加完整性（每個嵌入的 shader 至少在一組）。有無 DXIL 由 CMake 的格式清單傳 `GYO_SDL_GPU_TEST_DXIL`。
  - 新 fixture `test_reads_colour`（material）、`test_reads_position`（fullscreen）；`sdl_gpu.material` 加畫一次 `test_reads_colour`。
  - T1b `sdl_gpu.linkage_fixtures`（ABI 外的 8 對，`tests/linkage/`）與 `sdl_gpu.linkage_refuses_matrix`／`_array`／`_matread`，只在建置含 DXIL 時登記。
- Red（10:41）：把修正移開、確認工具是未修版（執行檔裡沒有「front end only」字串）後跑 T1a。接不上的正好是宣告預期的：fullscreen.vert × tonemapping、copy、fxaa、`test_reads_position`（`SV_POSITION0` FS r0／VS r1），4 個 3D VS 與 `test_material_vertex` × `test_reads_colour`（`TEXCOORD1` FS r0／VS r1）。組數 122。宣告說兩個新 fixture 的 Red 是推論，實機確認成立。
- Green：放回修正後 T1a、`sdl_gpu.startup`、`shaders`、`shader_data` 通過；T1b 8 對全接上，3 個拒絕的訊息都中。

### 範圍 B：cube fallback（B1）

- `GPUDevice.cpp` 的 `MakeViewFallbacks`：point shadow 的 fallback（1×1 cube array）不再逐面清。和 2D array 一樣，清一張 1×1 depth 後 copy 到 6 面。fallback 只當 sampler，不再帶 depth target 的用途。
- T3：`GPUDevice::ReadViewDepthFallback`（測試用，讀回 fallback 每層的深度）與 `sdl_gpu shadow: the view's shadow fallbacks are far in every layer…`。
- Red（10:55）：只拿掉 B1、保留讀回，point shadow fallback 第 1〜5 面讀回 **0**（不是 far）。宣告第 2.2 節「是否影響畫面未驗證」的推論在實機成立：修正前，Windows 上取樣這個 fallback 的面會得到錯的深度。Green：12 個斷言全過。

### T2 與 debugger capture（C1）

- `docs/architecture/target/v2/scripts/sdl_gpu_d3d12_capture.py`：Win32 debug API（ctypes）當 debugger，逐個跑 ctest 列的 gpu 測試，收 OutputDebugString。
- 結果（11:18）：

  ```text
  件數の突き合わせ：一致（受け取った debug string 508・書いた行 508・捨てた数 0）
  tests 17, exit 0: 17
  D3D12 ERROR 0, #660 0, #821 (control) 185
  verdict: PASS
  ```

  修正前的同類收集（`probe-all-ods.log`）有 #660 與 #538；這次兩者都是 0。
- 限界：件數的突き合わせ只比「收到的 debug string」與「寫出的行」，OS 在送出前丟掉的訊息量不到。

### 突變

- 目錄：`docs/architecture/target/v2/scripts/sdl_mutations.json` 的 `d3d12-*`（15 個，platforms `win32`）。每個預期的失敗都是那個突變專屬的訊息（`[lk-*]` 標籤、接不上的那一組、`Semantic 'TEXCOORD' overlap`、`[gs-fallback-far] slot 1 layer 1` 等）。
- 結果（11:20:56〜11:23:16，`tests/common/mutation/run_mutations.py --only d3d12-*`）：**15/15 killed**。
- 宣告第 5 節一覽和目錄的對應：
  - 「A5：配錯 VS」不適用（選的是 A5′-name）。
  - 「補輸入漏到 spirv 那條路」T1 抓不到，照宣告用第 6 節的位元組比較看（下一節）。
  - 「B1：fallback 照舊逐面清 cube」用 T3 的 Red 直接示範（舊的程式碼原樣）；目錄裡放的是「fallback 的面不填」（`d3d12-point-fallback-unfilled`）。
- 宣告要的「一覽交 Fable／high 檢查」與合併前的完整突變還沒做：一覽的檢查併在實作後的 Code Review 裡交出。

### 停止條件（宣告第 6 節，逐 part）

- 新舊兩版工具執行檔（未修版從 HEAD 的 `ShaderTool.cpp` 建）各編一次，比較（11:24，`build/evidence/gyo2-d3d12-pipeline/stop-check/`）：
  - spirv：嵌入的生成檔、測試的 16 個 `.shader`（`--formats spirv`）位元組完全相同。
  - VS 的 DXIL：7 個完全相同。
  - FS 的 DXIL：14 個裡 7 個完全相同；有變的 7 個（copy、fxaa、tonemapping、mesh3d、mesh3d_linear、standard_unlit、standard_unlit_linear）只有 DXIL、HASH、ISG1、PSV0、STAT 變，OSG1、SFI0 不變。
  - ISG1 只多出補回的輸入：全畫面的三個補回 `TEXCOORD0`（`SV_Position0` 從 r0 移到 r1，和 VS 一致）；mesh3d 與 standard_unlit 系補回尾端沒讀的 `TEXCOORD2`〜`TEXCOORD5`。尾端的這幾個修正前也接得上（FS 的 register 是 VS 的前綴），補回後一樣接得上（T1a）。
- 判定：停止條件都沒碰到。

### 收尾的檢查

- naming 守衛抓到 3 處 N1（`ShaderTool.cpp` 的 `namespace Op`、`LinkageFixtures.cpp` 檔案層級的兩個 alias）。改成 `struct Op`、把 fixture 的程式放進 Plugin 的命名空間，重跑通過。
- 本機的全量建置（`all`）在 `tests/common/state_machine/CombinationTests.cpp:358` 碰到 MSVC 14.51 的 Internal Compiler Error，和本批無關（沒動那個檔）。sdl_gpu 的 target 個別建置。
- 通過：`sdl_gpu.*` 的 cpu 測試 15 個、`sdl_gpu.shader_content`、主機工具的測試 12 個，以及 naming、os.boundary、logging、trace、text／json adapter、kernel、orchestration 的守衛與 `build.ci`。
- 最後的 T2（工具改成 `struct Op` 之後重跑，11:40）：17 個 exit 0，D3D12 ERROR 0、#660 0、#821 185，PASS。

### 證據的位置

本機（Windows）`D:/gyo-d3d12/build/evidence/gyo2-d3d12-pipeline/`（git 管理外）：`t1a/`（red、green、gpu-quick）、`t1b/`、`t3/`（red、green）、`t2/`、`t2-final/`（每個測試的 log 與 `summary.txt`）、`mutations/run.txt`、`stop-check/`（腳本與結果）。修訂 4 以前的探針在同一目錄（`options3/`、`options4/`、`review-*` 等）。

### 分類

| 項目 | 歸類 | 說明 |
|---|---|---|
| #660 PSO linkage（8 個 gpu 測試失敗） | 上游的缺陷（DXC，經 SDL_shadercross）；測試沒涵蓋 | DXC 的 legalization 刪掉 FS 沒讀的輸入，SPIRV-Cross 再把剩下的排到別的 register。上游 SDL_shadercross#169（維護者判為 DXC 的缺陷）、SPIRV-Tools#6674 未合併。Vulkan、Metal 按 location 連接，CI 的 Lavapipe 看不到；Windows 的 L1 只建不跑 gpu。 |
| #538 cube 的 DSV 不帶 slice | SDL 的缺陷＋我們用錯 | SDL 3.4 的 D3D12 後端允許 cube 當 depth target，但 DSV 不帶 array slice；我們在 D3D12 上走了那條路。B1 改走 scratch＋copy。 |
| fallback 第 1〜5 面不是 far | 測試沒涵蓋 | #538 的實際後果，T3 補上。 |
| #821 clear value 不符（WARNING） | SDL 的限制 | 不是錯誤，照留；T2 用它當陽性對照。 |

### CI 的評估（結論）

- Windows 的 L1：T1a、T1b 在主建置、label `cpu`，不需要 GPU，Windows 的 L1 會跑，靜態地守住 linkage。
- WARP＋驗證層跑 gpu 測試：SDL 沒有選 WARP 的開關，驗證層要另裝 Graphics Tools。不在本卡做；要做時另開一張卡。

### 時間的報告錯誤

- 進度報告裡寫了「約 2.5h」「累計約 4h」，那是照估算表推的工作量，不是實際經過的時間。使用者指出（「時間壊れたと思う」）後以檔案時間戳查：實作在 10:29 開始，10:56 時實際約 30 分鐘。之後只寫查得到的時刻。
