<!-- batch: 2026_12_08_gyo2_windows_warp_ci -->
# 2026-12-08 Windows L1 在 WARP＋D3D12 驗證層上跑 gpu 測試（`v8-arch-gyo2-windows-warp-ci`）

Owner：GYO2 主會話開的任務卡。分支 `claude/gyo2-windows-warp-ci`（從 `gyo2`），PR #457（draft）。作者 Opus 5.5／high。宣告：[windows-warp-ci-declaration](../architecture/target/v2/windows-warp-ci-declaration.zh-Hant.md)（修訂 1）。

## 前提

- 由來：#660（VS／PS 的 linkage 錯誤）沒被 CI 抓到，到使用者實機（GTX 1060）才發現，因為 Windows 的 L1 只建置 gpu 測試、不跑。D3D12 卡 #455 把「Windows CI 用 WARP＋D3D12 驗證層跑 gpu 測試」交進〈後續小事〉。
- 使用者 2026-12-08 核准宣告（主會話轉達，原話「其他照建議」）：W1（runner 上只有 WARP，判定檢查 adapter 名稱）、G0（映像已裝驗證層，不另裝）、M1（一般的 `ctest -L gpu`，訊息經 SDL 的 log 轉送進 JUnit）、範圍＝全部 gpu 測試。HANDOFF `v8-arch-gyo2-approve-457-warp-ci`（`31e211cf1`）。
- 實作中碰到停止條件，修訂 1 由使用者決定（主會話轉達，原話「照建議，開掃描卡」），見「停止與修訂 1」。

## 探測（run 48035051414）

`windows-2025` runner：build 26100，沒有 GPU（顯示裝置只有 Hyper-V Video）。DXGI 列出的兩個 adapter 都是 WARP（`Microsoft Basic Render Driver`，vendor 0x1414／device 0x008c），第 0 個就是 SDL 會選的那個。Graphics Tools 已裝，`D3D12GetDebugInterface`、開驗證層建 device、`QueryInterface(ID3D12InfoQueue1)` 都是 S_OK。任務卡的兩個前提（要選 WARP、要另裝驗證層）因此不需要。探測步驟與腳本在實作時拿掉。

## 做了什麼

- **CI**（`.github/workflows/cross-platform.yml`）：Windows row 在 cpu 測試之後加一步「Run Windows GPU tests on WARP with the debug layer」。條件與 Linux 的 gpu 步驟相同（`!cancelled()` 且建置成功）；環境 `SDL_GPU_DRIVER=direct3d12`、`SDL_LOGGING=gpu=info`、`SDL_AUDIODRIVER=dummy`；`ctest -L gpu` 的 passed／failed 輸出都不截斷（`--test-output-size-*`），JUnit 寫到 `logs/gpu-tests.xml`，之後跑判定腳本。step summary 加一列。Linux、macOS 的 job 內容不變。
- **判定**（`build/ci/windows/d3d12_messages.py`，放 `build/` 不放 `docs/`，避免 `ci_scope.py` 把它算成文件）：讀 JUnit，下面任何一條成立就失敗：
  1. 有 `D3D12 ERROR` 行（CORRUPTION 也算）；
  2. 全部輸出裡沒有 #821（陽性對照）；
  3. 沒有 `D3D12 Adapter:` 行，或有不是 WARP 的 adapter；
  4. 有輸出被 CTest 截斷。
  另外逐測試列出：沒開驗證層的 device、自己的輸出裡沒有 #821 的測試。JUnit 讀不到或沒有測試 → exit 2。
- **測試**（`tests/common/ci/test_d3d12_messages.py`，8 案，`build.ci` 的 unittest discover 自動收）：用 SDL 格式的行當樣本，涵蓋乾淨通過、ERROR／CORRUPTION、只有前綴的 ERROR、沒有對照、別的 adapter／沒有 device、截斷、沒開驗證層的 device、檔案不存在或空。
- **SDL patch**（修訂 1）：`plugins/sdl/patches/gyo-d3d12-info-callback-cookie.patch`，把上游 libsdl-org/SDL#16327 帶進 SDL 3.4.0：`RegisterMessageCallback` 的 cookie 不再傳 `NULL`。`plugins/sdl/CMakeLists.txt` 的標記檢查加這個 patch；`sdl.zh-Hant.md` 的 patch 表加一列（移除條件：升到 3.4.18 以上）。

## 停止與修訂 1

- run 48041562956（實作的第一次）：22 個 gpu 測試在 WARP 上全過（21.9 秒），但輸出裡沒有任何 `D3D12 WARNING`／`ERROR`，判定以「沒有 #821」失敗。這是宣告第 7 節的停止條件，停下回報。
- run 48050514099（診斷，用 #455 的 debugger capture 收 OutputDebugString）：驗證層發出 382 筆訊息，#821 188 筆，ERROR 0。驗證層在動，是 SDL 沒轉出來。
- 原因：SDL 3.4.0 呼叫 `ID3D12InfoQueue1::RegisterMessageCallback` 時 cookie 傳 `NULL`，回 `E_INVALIDARG` 也不看（`SDL_gpu_d3d12.c:8790-8811`）。上游 #16327 修了，3.4.18 起才有（3.4.0、3.4.16、3.4.18、3.4.22 的原始碼都查過）。
- 比過的選項：F1（patch，採用）、F2（#455 的 capture 搬進 CI）、F3（升 SDL）。使用者的理由：修源頭，實機的轉送也一起修好。
- #16328（沒有 `ID3D12InfoQueue1` 時在 Submit 抽訊息）不帶：CI 走不到那條路、驗不了；7 處約 49 行；實機沒有轉送用 cookie 缺陷就解釋得了。
- 使用者的決定 2：4 個遊戲與範例程式、`sdl_gpu.frames`、`sdl_gpu.budget` 的 device 沒開驗證層（產品建 device 用 `debug=false`），照舊留著當 WARP 上的冒煙測試；宣告第 4.1 節原本的理由（「會經過遊戲的 shader，可以順便驗證」）不成立，照實改。「產品要不要能開驗證層」由主會話記進〈後續小事〉。
- 診斷步驟在修訂 1 的 commit 拿掉（不 force push）。

## 跟上 gyo2

`git merge origin/gyo2` 兩次（`e9731c123`、`bacc5f9aa`），沒有衝突。第二次帶進 #434（工具 T0），`imgui_text_input.example` 是新的 gpu 測試，所以實作後的 gpu 測試是 23 個（宣告寫的是 22 個；範圍是「全部 gpu 測試」，不另改）。它的 device 沒開驗證層，屬冒煙測試那一類。

## 結果（run 48064238604，head `c996f063d`）

- L1 三平台全綠：Windows 38 分 28 秒、Linux 41 分 45 秒、macOS 48 分 08 秒（macOS 13:05 才開始，建置 33 分 37 秒；patch 摘要變了，三平台都重建 SDL，標記檢查都過）。
- Windows 的 gpu 步驟 22 秒（Linux Lavapipe 23 秒）。宣告第 7 節的停止條件是多 5 分鐘以上，沒碰到。
- 判定：23 個測試、24 次建 device 都在 `Microsoft Basic Render Driver`，16 次開著驗證層；D3D12 ERROR 0；WARNING #820 194 次、#821 188 次（和診斷 run 的 capture 件數一致）；PASS。
- 證據：主 checkout 的 `build/evidence/gyo2-windows-warp-ci/run-48064238604/`（`gpu-tests.xml`、`gpu-tests.log`、`gpu-messages.log`）。

## 陽性對照（run 48075346730，head `d3e23cbc1`）

照宣告第 6 節，暫時的 commit 套用既有突變 `d3d12-no-restore`（`ShaderTool.cpp` 不補回 FS 的輸入，等於 #660 修正前），確認後用 `git revert` 撤掉。

- 主 ctest（cpu）：Windows 5 個失敗，`sdl_gpu.linkage`（`fullscreen.vert x copy.frag: pixel SV_POSITION0 …`，和突變的 expect 相同）、`linkage_fixtures`、`linkage_refuses_matrix`／`array`／`matread`。
- gpu 步驟失敗（25 秒）：CTest 判 8 個 `sdl_gpu.*` 失敗（hdr、msaa、fxaa、fog、bloom、material、lighting、effects）；判定腳本另外以「43 D3D12 ERROR lines」失敗，43 行全是經 SDL 轉送的 `[STATE_CREATION ERROR #660]`。所以 gpu 步驟不靠靜態檢查也抓得到 #660。對照 #821 照常出現（183 次）。
- Linux、macOS 通過：這個突變只影響 DXIL，符合預期。
- 不需要第二個對照（`d3d12-point-fallback-first-face`），第一個的結果已經清楚。
- 證據：`build/evidence/gyo2-windows-warp-ci/run-48075346730/`。

## 最後的 L1（run 48087604778，head `411918b93`，revert 之後）

- 三平台全綠，CI gate success：Windows 41 分 48 秒（gpu 步驟 23 秒）；判定 PASS，23 個測試、D3D12 ERROR 0、#821 188 次（證據 `run-48087604778/`）、macOS 47 分 20 秒、Linux 77 分 34 秒。
- Linux 慢在建置之前的「Provision the pinned toolchain and compiler cache」：2123 秒（run 48064238604 是 80 秒）。建置 1344 秒、cpu 測試 131 秒、無 SDL 的核心 870 秒，和 run 48064238604（1272／132／822 秒）相近。Linux job 的內容這批沒改，原因未查。
- revert 時第一次的指令打錯（`git revert` 不收 `-q`），revert 沒做成，後面的 dev_log commit 照樣推上去並觸發了 run 48087525470（突變還在）。已取消該 run，重新 revert（`411918b93`）再推。和 `c996f063d` 比只差 dev_log。

## 審查

純淨 Code Review（`pure-code-reviewer`，Fable／high）看判定腳本與測試，9 項：

| 項 | 指出 | 處置 |
|---|---|---|
| 1 | 對照是全體的，不是每個 device 的：沒開驗證層的 device，ERROR 0 沒有意義 | 部分改：每個測試列出「沒開驗證層的 device」與「自己沒有 #821」。不加成失敗條件：失敗條件是核准的宣告內容（第 4.3 節）；而且這些 device 是產品的 `debug=false`，使用者決定留作冒煙測試（修訂 1 決定 2）。指出的情境 C（別的 driver）不會發生：`SDL_GPU_DRIVER=direct3d12` 只試 D3D12、不退回 |
| 3 | #821 是偶然出現的訊息，寫死在程式裡 | 不改：它是核准的對照（#455 也用它）；只改成具名常數 `CONTROL_ID` |
| 2、4–9 | 其餘各項 | 改（`301a32182`）：ERROR 也用 SDL 行尾 `[類別 嚴重度 #id]` 的嚴重度判，只有前綴的行也算；CTest 截斷了輸出就失敗；WARNING 依 id、沒開驗證層的 device 依測試報告；拆成 `scan`／`failures`／`render`，用 `tests/common/ci/test_d3d12_messages.py` 固定 |

## 限界

- DXGI 的訊息只走 OutputDebugString，不經 SDL 轉送，這裡收不到。
- WARNING 除了 #821 只記數量，不算失敗。
- 產品的 device 沒開驗證層：4 個遊戲與範例程式、`imgui_text_input.example`、`sdl_gpu.frames`、`sdl_gpu.budget` 只是冒煙測試。
- patch 修好的轉送在使用者實機（GTX 1060）上還沒重驗，**未確認**。
