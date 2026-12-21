<!-- batch: 2026_12_06_gyo2_d3d12_pipeline -->
# 2026-12-06 D3D12 繪圖管線建立失敗：DXIL 那條路補回 FS 被 DXC 刪掉的輸入（A5′-name）、cube fallback 改走 scratch＋copy（B1）（`v8-arch-gyo2-d3d12-pipeline`）

Owner：「任務卡」D3D12 繪圖管線建立失敗（Windows 實作卡；溝通經 Mac 的同名任務卡轉主會話）。分支 `claude/gyo2-d3d12-pipeline-win`（工作樹 `D:\gyo-d3d12`）。作者 Opus 5.5／high。宣告：[d3d12-pipeline-declaration.zh-Hant.md](../architecture/target/v2/d3d12-pipeline-declaration.zh-Hant.md)，實作依修訂 4（`3e83a2b85`）；修訂 2〜4 的經過記在下面。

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

- `plugins/sdl_gpu/src/adapters/sdl/ShaderTool.cpp`：DXIL 那條路、fragment stage 才做。同一個 `CompileSpirv` 再呼叫一次，除錯名屬性設 `-fcgl`（shadercross 把它原樣放進 DXC 的引數），得到 FS 宣告的全部輸入；把正式 SPIR-V 裡缺的 location 補回去（型別、Location、內插 decoration：NoPerspective、Flat、Centroid、Sample），再交 `SDL_ShaderCross_CompileDXILFromSPIRV`。宣告的輸入有不是 32-bit 純量或向量的（矩陣、陣列）就失敗，訊息帶 varying 的名字（只讀碼的審查後改成：有輸入要補時才失敗，見下）。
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

### Code Review（Fable／high）

- 審查者：general-purpose 子 Agent，Fable／high，唯讀（任務卡的指定；「今回だけ」只限修訂 4 的宣告檢查）。宣告第 5 節要的「突變一覽交 Fable／high 檢查」併在這次。
- 審查者自己註明：這次照指示讀了宣告與 dev_log，不是 `agents/navigator.md` 定義的「只讀碼」的純粋な Code Review。要不要另做一次，交使用者判斷。
- 結果：blocker 0、major 2、minor 9、nit 9。處理：
  - M1 `Read()` 的欄位位移沒有 Test 守（register 位移改錯時 T1a 空過，審查者用修正前的 DXIL 模擬確認）：加 `sdl_gpu linkage: the signatures are read field by field…`，手造最小的 DXBC，每個欄位一個不同的值，`[lk-read]` 逐欄比。
  - M2 capture 腳本的件數突き合わせ恆為一致、`ReadProcessMemory` 失敗會變成空行：改成檢查回傳與讀到的位元組數，失敗計入丟棄、丟棄 > 0 判 NOT JUDGED；寫出的行數從 log 數回來；驗證層訊息和測試自己的輸出分開計。
  - m1 陽性對照是全體加總：summary 列出自己的 log 沒有 #821 的測試（這些測試的「ERROR 0」不單獨成立）。
  - m2：加 `--no-breaks`（debugger 下 doctest 斷言失敗會停在 breakpoint）、套用「test cases: +0」的判定、ERROR 也比 `DXGI ERROR`。
  - m3 D24 的裝置：讀回只做 D32_FLOAT 與 D16_UNORM；D24 的裝置上 T3 印 `[gs-fallback-not-read]` 不判（偏離宣告「D24 比最大值」：SDL 的 D24 是 D24S8，下載要分 plane，沒有實機可驗）。
  - m4 拒絕測試只比訊息：改用 `linkage/refused.cmake` 同時查退出碼非 0、不寫輸出、訊息；刪掉三個沒被編的 `.vert`。
  - m5 比較器少比三項：加比 SystemValue、MinPrecision（陰性對照 `[lk-system-value]`、`[lk-precision]`）；never-written／always-read 在標頭註明不比。
  - m6、m7：`sdl.zh-Hant.md` 的〈範囲の限界〉補上「遊戲的 `--process` shader 沒有建置時的 linkage 檢查（FS 宣告了、VS 沒寫的輸入，補回後 D3D12 建不出 pipeline）」「矩陣、陣列只在含 DXIL 的建置被拒」「補輸入不漏到 SPIR-V 沒有常設 Test」；本檔標題與開頭改成 A5′-name、修訂 4。宣告 3.3 寫「用 SPIRV-Cross 的 C API 讀 stage input」，實作是自寫的 SPIR-V 讀取（`ReadModule`，同一個檔已有讀 SPIR-V 的程式，SPIRV-Cross 的 C API 拿不到 decoration 的全部）：記為偏離。
  - m8「沒有 annotation 時插在第一個型別前」沒有 Test 走到：那一支拿掉，沒有 annotation 的 SPIR-V 直接 `Fail`（DXC 的 FS 一定有輸出的 Location）。
  - m9 T3 的讀回本身沒有對照（拿掉 `source.layer = layer` 後六次都讀第 0 層，修正後照樣綠）：沒有修。目前只有 10:55 那次 Red 證明它讀得到第 1〜5 面。記為限界。
  - nit：`SDL_SetStringProperty` 的回傳要查、`strnlen` 換成標準寫法、submit 失敗的訊息；其餘（`builtIns` 的死碼、`registers` 可變、補回 Sample 時沒加 `SampleRateShading` 的 capability、`NameOf` 的界、`ReadViewDepthFallback` 用 `optional` 而不是 `Result`、ctypes 的 `STARTUPINFOW` 大小）沒有改，留作後續。
- 審查後的結果：
  - 突變 `d3d12-*` 26 個，**26/26 killed**（12:03:56〜12:08:04，`mutations/run2.txt`）。
  - T2 以改過的 capture 腳本重跑（12:09）：件數の突き合わせ一致（通知 508・讀到並寫出 508・丟棄 0），17／17 通過，驗證層訊息 373 件中 D3D12 ERROR 0、#660 0、#821 185，PASS。自己的 log 沒有 #821 的是 `sdl_gpu.frames`、`sdl_gpu.budget`：這兩個的「ERROR 0」不單獨成立。
- 突變候選：加了 11 個（`d3d12-read-*` 3、`d3d12-compare-no-system-value`／`-no-precision`／`-no-front-face`、`d3d12-restore-wrong-width`／`-wrong-sign`／`-kept-too`、`d3d12-refuse-dropped-only`、`d3d12-point-fallback-first-face`）；`d3d12-no-refusal` 改成不靠未定義行為、預期訊息點名三個測試。沒加的：讀回的 `source.layer`（m9，會存活）、spirv 那條路（限界）、`result[3] = bound`（需實測）、已拿掉的無 annotation 分支。

### 只讀碼的 Code Review（Fable／high，2026-12-08）

- 使用者：「再請一次只讀碼的審查」。審查者：general-purpose 子 Agent，Fable／high，唯讀；只給 `ef393ebd3` 的差異與原始碼，沒有給宣告與 dev_log。沒有建置、沒有跑測試。
- 結果：blocker 0、major 3、minor 8、nit 15。
- 使用者決定（2026-12-08，本會話）：「照建議做」——M1 在本 PR 做檢查；M2 改成只在有輸入要補時拒絕。其餘 minor、nit 記為限界。
- 處理：
  - M1 `-fcgl` 沒傳到 DXC 時，content shader 會靜默地不補輸入。審查者建議「DXIL 產出後讀 ISG1、比宣告」，但那時宣告的那份也是 legalize 過的，比不出來。改成看前端那次編譯的 SPIR-V：只停在前端時，進入點的包裝與 shader 自己的函式分開（至少 2 個 `OpFunction`）；legalize 會內聯成 1 個。只有 1 個就 `Fail`（「the front-end-only compile came back legalized (one function): -fcgl did not reach DXC」）。嵌入、測試、fixture 的 FS 全部通過這個檢查。突變 `d3d12-no-front-end-only` 的預期改成這個建置失敗。
  - M2 宣告裡有矩陣、陣列就拒絕，即使什麼都不用補：修正前在 D3D12 接得上的 shader，修正後在 Windows 編不過。改成先找要補的輸入：沒有就原樣交出（和修正前相同）；有，且宣告裡有矩陣、陣列，才拒絕。宣告 3.3 的 `matread`（矩陣有讀、另一個被刪，probe 補了也接不上）照舊拒絕。新增 fixture `matall`（矩陣與其他輸入都讀）：9 對全部接上（`[linkage-fixtures] 9 of 9 pairs linked`）。新突變 `d3d12-refuse-with-nothing-put-back`（恢復舊的拒絕範圍，`matall` 的建置失敗）。
  - M3 capture 腳本的 verdict 不看件數の突き合わせ：對不上就判 NOT JUDGED；寫 log 用 `splitlines()` 合併成一行（和數回來時的斷行一致）；debug string 以 `[capture] ` 開頭時前面加空白，不被當成標記。
  - m3 「沒跑到 test case」原本只認 `test cases: +0`：改成要正面看到 `test cases: +[1-9]`。
  - nit：首行的「件數」改成 AGENTS §14 的字面「件数」。
  - 沒有改、記為限界：m1 被刪的 BuiltIn 輸入不補（推論，沒有 fixture；寫進 `sdl.zh-Hant.md`〈範囲の限界〉）；m2 補回的輸入 VS 沒寫時，原本接得上的 pair 會接不上（content shader 沒有建置時的檢查，已在〈範囲の限界〉）；m4 腳本自己重寫 CTest 的屬性、沒有 `-C`；m5 陽性對照是全體一次（summary 已列沒有自己 #821 的測試）；m6 `ReadViewDepthFallback` 是給測試的 API、layer 數重複；m7、m8 兩個新 gpu 測試只在 D3D12 分得出新舊（CI 的 gpu 只在 Linux）；其餘 nit。
- 完整突變（使用者：「跑一次完整突變」，head `ef393ebd3`，12:37:09〜12:43:38，`mutations/full-sdl.txt`）：42 個中 34 killed、3 個 darwin 略過、**8 個 stale**。`d3d12-*` 26 個全殺。stale 的 8 個（`sdlp-selection-no-closure`、`sdlp-selection-all-unread`、`sdlp-selection-takes-modules`、`sdlp-requests-unrecorded`、`sdlp-every-plugin-added`、`sdla-failure-is-startup-error`、`sdl-unattended-handler-not-installed`、`sdlg-ml-not-wired`）都是多行的 find：本機 `core.autocrlf=true`，檔案是 CRLF，runner 不正規化換行，所以找不到；把 find 的 LF 換成 CRLF 後每個都剛好 1 處，沒有漂移。7 個所在的檔本 PR 沒動；`sdlg-ml-not-wired` 的 `GPUDevice.cpp` 有動，但 find 照樣 1 處。和本批無關，runner 的換行處理不在本卡範圍：這 8 個在 Windows 沒有驗到，記為限界（另開卡修 runner）。
- 審查後的結果：受影響的 6 個突變 6/6 killed（12:59:10〜13:00:14，`mutations/run3.txt`）；`d3d12-*` 全部 27 個 **27/27 killed**（13:01:36〜13:06:07，`mutations/run4.txt`）。T2 以改過的腳本在乾淨的建置重跑（13:00:26〜13:01:36，`t2-review2b/`）：件数の突き合わせ一致（通知 508・讀到並寫出 508・丟棄 0），17／17 通過（每個都正面看到 test case），D3D12 ERROR 0、#660 0、#821 185，PASS。

### 證據的位置

本機（Windows）`D:/gyo-d3d12/build/evidence/gyo2-d3d12-pipeline/`（git 管理外）：`t1a/`（red、green、gpu-quick）、`t1b/`、`t3/`（red、green）、`t2/`、`t2-final/`（每個測試的 log 與 `summary.txt`）、`mutations/run.txt`、`run2.txt`、`run3.txt`、`run4.txt`、`full-sdl.txt`、`t2-review2/`、`t2-review2b/`、`stop-check/`（腳本與結果）。修訂 4 以前的探針在同一目錄（`options3/`、`options4/`、`review-*` 等）。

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

## 合併後：Mac 補跑 11 個突變與 `sdlp-every-plugin-added` 的 expect（2026-12-08）

- 起因：合併前的完整突變（D184）在 Windows 沒跑到 11 個。8 個是 CRLF 造成的 stale，3 個是 darwin 才跑、在 Windows 略過的。主會話要 Mac 卡在 LF 環境補跑。
- 條件：detach 工作樹，位置 `0512ce090`（#455 的 head）；test preset；`python3 -B`，先清 `__pycache__`；`run_mutations.py --catalog docs/architecture/target/v2/scripts/sdl_mutations.json --only <11 個>`。基準線通過；跑完工作樹沒有殘留改動。
- 結果：10 killed、1 wrong_failure。
  - killed：`sdlp-selection-no-closure`、`sdlp-selection-all-unread`、`sdlp-selection-takes-modules`、`sdlp-requests-unrecorded`、`sdla-failure-is-startup-error`、`sdl-unattended-handler-not-installed`、`sdlg-ml-not-wired`、`sdlg-ml-opaque-kept`、`sdlg-ml-always-true`、`sdlg-ml-content-view`。
  - wrong_failure：`sdlp-every-plugin-added`。
- `sdlp-every-plugin-added` 的原因：
  - 突變其實被抓到了：`PluginSelectionTests.cmake:58` 失敗，訊息是 `Plugins added with none selected: [ "sdl", "sdl_window", "sdl_audio", "sdl_gpu", "ink" ]`。
  - catalog 的 expect 寫的是 `\[ "sdl" \]`，只認清單裡只有 `sdl` 的情形。這條 expect 是 `c2185934b`（v8-arch-gyo2-sdl-p）寫的，當時只有 sdl 一個 Plugin。之後加了 sdl_window（`83cda563a`）、sdl_audio（`3b2e293e3`）、ink（`11ef39c4e`），清單變長，expect 就對不上了。
  - Windows 上這個突變是 CRLF stale，所以一直沒露出來。
  - 歸類：測試沒涵蓋。expect 跟著 Plugin 清單漂移，沒有人重跑。
- 修正（`claude/gyo2-sdl-mut-expect-fix`）：expect 改成 `Plugins added with none selected: \[ "sdl"|did not configure with no Plugin selected`，只認清單的開頭。
- 改判定的檢證：
  - 原本守的性質：沒選任何 Plugin 時，建置層不應加入 Plugin。加入了，就以 `PluginSelectionTests.cmake:58` 的訊息失敗，而且要是這個訊息，不是別的失敗。
  - 放寬的一面：不再要求清單裡只有 `"sdl"`。清單後面接什麼都算命中。
  - 收緊的一面：沒有。
  - 那個性質仍由什麼守住：`PluginSelectionTests.cmake:58` 的判定沒改，有 Plugin 被加入就失敗。expect 仍要求訊息從 `[ "sdl"` 開始，也就是 SDL 這一列被加進來。CMake 換行後，清單開頭仍在第一行，regex 不跨行。
  - 證據：
    - 新 expect 對新訊息（5 個 Plugin）命中，對舊訊息（`[ "sdl" ]`）也命中。
    - 對 `[ "sdl_window" ]` 不命中，對空輸出也不命中（Python `re.search`，和 runner 相同）。
    - 用新 catalog 在同一個工作樹重跑：`sdlp-every-plugin-added: killed`，1/1（2026-12-08 14:17:44〜14:19:06）。
- 證據的位置：主 checkout `build/evidence/gyo2-d3d12-pipeline/mac-mut-0512ce0/`（git 管理外）：`mut-11.log`、`mut-every-mutant.log`（手動重現的輸出）、`mut-every-fixed.log`。
