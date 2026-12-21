<!-- batch: 2026_12_16_gyo2_gpu_validation -->
# 2026-12-16 產品端可開 GPU 驗證層（`v8-arch-gyo2-gpu-validation`）

Owner：「任務卡」sdl_gpu 驗證層選項（GYO2 重建主會話開出，回報主會話）。分支 `claude/gyo2-gpu-validation-43b643`，PR #500（draft，開向 `gyo2`）。宣告 [gpu-validation-declaration.zh-Hant.md](../architecture/target/v2/gpu-validation-declaration.zh-Hant.md)（`8d9bff809`），使用者 2026-12-12 動工前核准、第 8 節四件照推薦（「A，下一件」，HANDOFF `v8-arch-gyo2-1212-approve-500-start`）；等 #488（SDL 3.4.22）合併（`77782ecb1`），2026-12-16 跟上 `gyo2`（fetch＋merge，`fb1c8109e`）後動工。實作者 Opus 5.5／high（本卡）；設計審查 Opus／high；純淨 Code Review 也是 Opus／high（主會話動工時改定：這批只把開關轉給 SDL，沒有自己的邏輯，不用 Fable；和實作者同模型）。

## 做了什麼

- `SDLGPUOptions::validation`（Product 層的選項，`std::optional<bool>`，預設不寫）與 `SDLGPUStatus::Validation()`（`plugins/sdl_gpu/include/plugins/sdl_gpu/SDLGPUPlugin.hpp`）。`Configure` 讀選項、經 adapter 決定，交給 `GPUDevice::Create(window, validation)`。
- 環境變數 `GYO_GPU_VALIDATION`：解讀是不含 SDL 的純函式 `ValidationFrom`（新檔 `plugins/sdl_gpu/src/Validation.hpp`；選項寫了＝選項，沒寫時：沒設或空字串＝關，`0`＝關，其他＝開）；adapter 的 `GPUDevice::ValidationWith` 用 `SDL_getenv` 讀。`GPUDevice::Create` 的簽名不變，Engine 自己的 `Create(nullptr, true)` 測試不受變數影響。
- 測試：`sdl_gpu.validation`（純函式）、`sdl_gpu.validation_on`／`_off`（CTest 設變數、`--no-skip` 跑 doctest 的 skip 案例，照 `sdl.unattended_assertion` 的先例），三個都是 label `cpu`；`sdl_gpu.frames`、`sdl_gpu.pass3d` 的 Product 在程式裡設 `validation = true`，`frames` 加 `[gp-frames-validation]`；`sdl_gpu.budget` 改用 `ValidationWith(std::nullopt)`（和沒寫選項的產品一樣：本機照舊關、CI 開）。
- CI：`.github/workflows/cross-platform.yml` 的 Windows 與 Linux gpu 步驟加 `GYO_GPU_VALIDATION: "1"`。判定 `build/ci/windows/d3d12_messages.py` 加第 5 條（下節）。
- 文件：`sdl.zh-Hant.md` 第 7 節加「驗證層」、範圍的限界改判定的說明；宣告的核准行與純淨審查的模型。
- 突變：`sdl_mutations.json` 加 7 條 `gv-*`。

## 決定 1 改成選項優先（2026-12-16，使用者選 B）

核准時（2026-12-12）決定 1 是「環境變數優先於選項」，照 wgpu 與 SDL 2D renderer。實作後的設計審查（第 4 項）指出這和 Bevy 不同：Bevy 只在 `WgpuSettings::default()` 裡套 `with_env()`（`bevy_render/src/settings.rs:144`），作者明寫的 `instance_flags` 不被環境變數改掉。轉主會話請使用者選：A 照核准、寫明和 Bevy 不同；B 改成 `std::optional<bool>`，作者寫了就照作者的，沒寫才看環境變數（本卡推薦 B）。使用者的想法是之後把它放進遊戲設定的「開發者模式」（開則開開關，並記完整日誌），選「照建議，#500 選 B，範圍選 B」（主會話 HANDOFF `v8-arch-gyo2-1216-500-validation-b`，gyo2 `31f0bc107`）。開發者模式本身不在這張卡（排在搬 master 之後的設定頁重整卡）；用法是開→填 `true`、關→不寫，讓環境變數對 CI 與工具照舊有效。

改了：`SDLGPUOptions::validation` 改 `std::optional<bool>`；`ValidationFrom`／`ValidationWith` 收 `std::optional<bool>`；`Configure` 傳 `given ? given->validation : std::nullopt`；測試與突變照改；宣告的核准行、第 0 節末、2.1、2.3、2.6、第 8 節決定 1 補修訂；`sdl.zh-Hant.md` 第 7 節。CI 的效果不變：5 個產品都沒寫選項，`GYO_GPU_VALIDATION=1` 照樣全開。

## 改判定的檢證（決定 1 改成選項優先：`sdl_gpu.validation*` 與 `[gp-frames-validation]`）

1. 原本守的性質：環境變數有設時蓋過選項（`0` 關、其他開）、沒設或空字串時用選項；adapter 真的讀到變數；`frames` 的裝置拿到「選項套上環境變數」的值。
2. 放寬的面：「作者寫了值時，環境變數也能改它」不再成立，相關判定拿掉（`[sg-validation-env-on]` 原本要 `ValidationWith(false)` 為真、`[sg-validation-env-off]` 原本要 `ValidationWith(true)` 為假；`[gp-frames-validation]` 原本比對 `ValidationWith(true)`）。這是使用者選 B 的直接結果，不是為了讓測試過。
3. 締緊的面：作者寫的值在任何環境變數下都保住（`[sg-validation-given]`：`true`／`false` × 沒設／空／`0`／`1`；`[sg-validation-env-on-given]`、`[sg-validation-env-off-given]` 經 SDL 讀變數時也保住）；沒寫且沒設變數＝關（`[sg-validation-unset]`、`[sg-validation-empty]`）；`[gp-frames-validation]` 改成直接要 `Validation()` 為真（不再隨環境變數變）。
4. 放寬的性質另有判定守著：「CI 和工具不重建就能開」改由「沒寫時看環境變數」守：`[sg-validation-env-on]`（`ValidationWith(std::nullopt)` 在 `GYO_GPU_VALIDATION=1` 下為真）、`[sg-validation-one]`／`[sg-validation-other]`，以及 Windows 判定第 5 條（產品沒寫選項，裝置沒開驗證層就失敗）。
5. 證據：`plugins/sdl_gpu/tests/SDLGPUTests.cpp` 的 `sdl_gpu validation:`、`validation_on:`、`validation_off:`；`Pass2DTests.cpp` 的 `[gp-frames-validation]`；突變 `gv-environment-over-author`（改回「環境變數先決」，被 `[sg-validation-given]` 殺）與其餘 `gv-*`（主 checkout `build/evidence/v8-arch-gyo2-gpu-validation/local-mutations-b.txt`）；L1 的 `gpu-messages.log`。

## 改判定的檢證（第 5 條：每個 device 都要開驗證層）

1. 原本守的性質：驗證層與 SDL 的轉送整體在動（#821 對照）、開著的 device 沒有 D3D12 ERROR、device 都在 WARP 上、輸出沒被 CTest 截掉。
2. 放寬的面：沒有。
3. 締緊的面：某個測試的 `D3D12 Adapter:` 行數多於 `Validation layers enabled` 行數就失敗，原因點名那個測試。原本只印在「tests making a device without the debug layer」那一行。
4. 放寬的性質另有判定守著：沒有放寬，不適用。
5. 證據：`tests/common/ci/test_d3d12_messages.py` 的 `test_a_device_without_the_layer_fails_and_is_named`、`test_every_device_with_the_layer_passes`（原 `test_devices_without_the_layer_are_reported` 期待 PASS，改成兩案；9 案通過）；突變 `gv-judge-no-layer-check`；實作的 run 的 `gpu-messages.log`（見「驗證」）。

## 新發現：macOS 的產品開不了 Metal 的 API 驗證

`sdl_gpu.frames` 在本機（Intel Mac，AMD Radeon Pro 5500M）開了選項，`Validation()` 是 true，卻不印「Metal API Validation Enabled」；同一個執行檔裡沒有視窗的 `sdl_gpu.budget` 設 `GYO_GPU_VALIDATION=1` 就印、一幀從約 6 ms 變約 36 ms；`frames` 只有事先設 `MTL_DEBUG_LAYER=1` 才印（主 checkout `build/evidence/v8-arch-gyo2-gpu-validation/macos-metal-validation.txt`）。SDL 是在建 Metal 裝置那一刻才設 `MTL_DEBUG_LAYER`（`SDL_gpu_metal.m:4532-4538`），而 `budget` 也先開 SDL video 再建裝置卻生效，所以差別在「裝置之前先建了視窗」：建窗時程序裡已經有 Metal 裝置，之後才設的變數 Metal 不讀（推論；Apple 的文件沒有查）。

不生效的只有 Metal 的 API 驗證；SDL 自己的前端檢查與 debug 名稱照開（`device->debug_mode` 和後端無關，`SDL_gpu.c:724`、`:926`；設計審查指出原寫法說過頭）。

判斷：當成限制寫明，不加機制（設計審查同意：wgpu 的 Metal 後端也不因 `VALIDATION` 開 Metal 驗證，要使用者自己設環境變數，`wgpu/src/documentation/debugging/debugging_applications.rs:43`；Godot 的 Metal driver 不讀 `use_validation_layers`）。要在 macOS 產品上生效，得在 `sdl_window` 建窗前設 `MTL_DEBUG_LAYER`，那會讓 `sdl_window` 知道 `sdl_gpu` 的選項（跨 Plugin 的先後），而 Apple 本來就提供這個變數。D3D12、Vulkan 建裝置時經 API 開，不受影響；CI 的 Windows、Linux 照宣告生效。寫在 `SDLGPUOptions` 的註解與 `sdl.zh-Hant.md` 第 7 節。宣告第 2.2 節「Metal 會 abort」的理由對沒有視窗的裝置（Engine 的 gpu 測試）仍成立。

## 驗證

- 本機（macOS Intel，`test` preset）：`sdl_gpu.validation`、`validation_on`、`validation_off`、`startup`、`present`、`shaders`、`frames`、`pass3d`、`budget` 9/9 通過；`test_d3d12_messages.py` 9 案通過。
- 突變（D184 範圍 A，本機 macOS）：新加的 `gv-*` 6/6 killed（`local-mutations.txt`）。既有的、殺它的測試被改到的（`frames`、`pass3d`）49 條：48 killed；`gp-world-no-forget` 是 stale（find 的兩行之間在 `origin/gyo2` 上已插進 `ForgetShaders()`，這批之前就是如此，不是這批造成的；列為後續）。證據在主 checkout 的 `build/evidence/v8-arch-gyo2-gpu-validation/scopeA-*.txt`。find 落在這批改動行上的既有突變：0 條。
- 改成 B 之後重跑（本機 macOS）：`sdl_gpu.*` 同樣 9 個測試 9/9 通過；`gv-*` 7/7 killed（加了 `gv-environment-over-author`，`local-mutations-b.txt`）；範圍 A 的 49 條重跑，結果相同：48 killed，`gp-world-no-forget` stale（`build/evidence/v8-arch-gyo2-gpu-validation/b/scopeA-*.txt`）。nit「`ValidationWith` 改 free function」沒做：留在 `GPUDevice` 讓 SDL 的呼叫都在 adapter 類別上，和 `Create` 並列。
- 設計審查（Opus／high，唯讀子代理）：六項裡 1、2、3、6 合理；第 4、5 項各有一個 should：
  - 第 5 項：macOS 的限制寫得過頭，已改成「只有 Metal 的 API 驗證不生效」。
  - 第 4 項：環境變數一律蓋過作者明寫的選項，和 Bevy 不同。Bevy 只在 `WgpuSettings::default()` 裡套 `with_env()`（`bevy_render/src/settings.rs:144`）。這碰到已核准的決定 1，轉主會話請使用者選；使用者選 B，已照改（上節）。
  - nit：`ValidationWith` 可以從 `GPUDevice` 的 static 改成 free function；`false` 也算開，已寫明。
  
  報告全文在 `build/evidence/v8-arch-gyo2-gpu-validation/design-review.md`。

## L1 第一次（run 49757245732，head `6604eff93`）

macOS、Linux 成功；Windows 的「Run Windows GPU tests on WARP with the debug layer」失敗，原因正是判定第 5 條：`verdict: FAIL: devices made without the debug layer: sdl_gpu.fence_reuse (1 of 1)`。

- 30 個 gpu 測試都通過，D3D12 ERROR 0。
- 5 個產品（`imgui_text_input.example`、`window_mode.example`、`object_connect.main`、`object_fps_pvp.main`、`object_fps_pvp.main_connect`）、`frames`、`pass3d`（2 of 2）、`budget` 的 device 都開著驗證層。這就是這批要的效果：#457 時這 8 個沒開。
- `sdl_gpu.fence_reuse` 是 move-stutter（#488）在宣告之後加的，直接用 `SDL_CreateGPUDevice(…, false, nullptr)` 建 device，宣告第 2.6 節沒列到。照 2.6 對 `frames`、`pass3d` 的做法，改成在程式裡開（`true`），並在 2.6 補一列。不在判定裡豁免它：那是放寬。
- 本機在這時被主會話要求暫停重工作（使用者要用機器），macOS 上開著 Metal 驗證跑 `fence_reuse` 的確認排在恢復之後；Windows、Linux 交給下一次 L1。


## 純淨 Code Review（Opus 5.5／high，`pure-code-reviewer`，和實作者同模型；範圍 `git diff 10c5fa254 HEAD` 的 `plugins/sdl_gpu`、`d3d12_messages.py` 與其測試）

沒有 must。逐條處理：

- S1（`GPUDevice::Create` 的 `debug = false` 預設值已無人用，名字和 validation 不一致）：照改。拿掉預設值，參數改名 `validation`；之後新的呼叫端必須表態。
- S2（`SDLGPUStatus::Validation()` 存的是 `Configure` 傳的值，`[gp-frames-validation]` 抓不到「算好了卻沒傳給 `Create`」）：照建議 B 改。`GPUDevice` 存下建立時的值（`GPUDevice::Validation()`），`Configure` 和 `DriverName()` 一樣從 device 讀。新突變 `gv-create-without-option`、`gv-device-validation-unset`。仍然是「要求了」，不是「生效了」：SDL 不回報驗證層裝了沒有。
- S3（`budget` 的數字隨環境變數變，判定第 5 條沒有豁免）：不改。這是核准時的決定 2（`budget` 跟著環境變數；不在判定裡開豁免，否則等於放寬）。CI 印的 `[gp-budget]` 是開著驗證層的時間，宣告第 2.6 節已寫明。
- S4（`validation_on`／`_off` 靠 CTest 設變數、`--no-skip` 一起跑會互斥）：不改。照 `sdl.unattended_assertion` 的先例；`--no-skip` 全跑本來就會碰到既有的 death test，不是這批新開的一類問題。
- N1（`ValidationWith` 掛在 `GPUDevice`）：不改（設計審查的 nit 同一件）。Plugin 只經 `GPUDevice` 碰 SDL 的 adapter；改成 free function 等於多開一個 adapter 的出口，行為不變。
- N2（空字串在 wgpu 是開，這裡是關；測試名寫「as Bevy applies WGPU_VALIDATION」）：行為照核准（空字串當沒設），出處改正為 SDL 的 `SDL_GetStringBoolean`（`SDL_hints.c:300-304`）；宣告 2.3、`sdl.zh-Hant.md`、`Validation.hpp` 的註解與測試名一起改。debug 建置預設開：不改（使用者定「預設關」，宣告 2.2）。
- N3（判定的 render 行重複、用計數而非逐個 device 配對）：不改。重複的那行是 #457 起的資訊行；同一 device 印兩次 `Validation layers enabled` 的情況沒有觀測過，記為後續候選，不在這批。

審查修正後的本機確認（macOS Intel，`-j4`，ctest `-j1`）：`sdl_gpu` 的 10 個測試（原 9 個加 `fence_reuse`）通過；`fence_reuse` 開著驗證層時印「Metal API Validation Enabled」，照樣通過（沒有視窗的 device，Metal 的驗證生效）。`gv-*` 9/9 killed（`build/evidence/v8-arch-gyo2-gpu-validation/local-mutations-review.txt`）。

## L1 第三次（run 49775909006，head `3c7c86dc5`）

三平台成功（第二次 run 49770907531 被第三次的 dispatch 取代、取消，照預期）。Windows 的判定：

- `verdict: PASS`；gpu 測試 30 個通過，D3D12 ERROR 0。
- `device creations 31 on Microsoft Basic Render Driver, with the debug layer on 31`；`tests making a device without the debug layer: none`。`fence_reuse` 也開著（`device creations 1 (debug layer on 1)`）。
- `fence_reuse` 自己的輸出沒有 `#821`，所以它的 ERROR 0 靠其他測試的對照撐著（判定照實印出，#457 起的規則）。
- GPU 步驟的 ctest 25.6 秒，停止條件（多出 5 分鐘以內、沒有逾時、沒有新的 D3D12 ERROR）都沒碰到。

判定的輸出存在 `build/evidence/v8-arch-gyo2-gpu-validation/l1-3/windows-verdict.txt`。

## 陽性對照 C1（run 49787519127，暫時 commit `1b8dbab58`，之後 revert）：碰到停止條件

套 `d3d12-no-restore`。Windows 的判定 `verdict: FAIL: 245 D3D12 ERROR lines`，`device creations 31 …, with the debug layer on 31`：驗證層抓到了錯，對照本身有效。

但宣告第 3 節預期的「5 個產品和 `frames`、`pass3d`、`budget` 的輸出裡也出現 #660」沒有發生：這 8 個 ERROR 都是 0，而且都通過。這正好是宣告第 6 節的停止條件「陽性對照 C1 在產品的輸出裡看不到 #660」，所以停下回報。

原因：這個突變只影響「fragment stage 丟掉 vertex 輸出的某個 input」的 pipeline。這 8 個 device 用的 pipeline 沒有這種 shader，所以突變碰不到它們。和 #457 的對照 run（48075346730，同一個突變）比：

| | #457 對照 | 這次 C1 |
|---|---|---|
| 5 個產品、`frames`、`budget` | `debug layer on 0`，WARNING 無，ERROR 0，通過 | `debug layer on 1`，各有轉送來的 `#821`，ERROR 0，通過 |
| `pass3d` | `debug layer on 1`（2 個 device） | `debug layer on 2` |

兩次都是 ERROR 0 而且通過。宣告第 3 節寫「#457 時這幾個沒有，因為它們沒開驗證層」，推論錯了：就算當時開著，這個突變也碰不到它們。這次能證明「產品的 device 現在會回報」的是：`debug layer on` 從 0 變 1，以及 debug layer 自己的 warning `#821` 出現在它們各自的輸出裡（判定把 `#821` 當作轉送通路的對照，`d3d12_messages.py:11`、`:28`）。

暫時 commit 已用 `git revert` 撤掉（`git diff 3c7c86dc5 HEAD` 無差異）。記錄：第一次下 revert 時打錯參數失敗，接著的 `--amend` 只改了本機 C1 commit 的訊息（未推送），用 `reset --soft` 回到遠端的 `1b8dbab58` 後重做；沒有 force push。

證據：`build/evidence/v8-arch-gyo2-gpu-validation/c1/`（`windows-job.log`、`per-test.txt`、`pr457-control-windows.log`）。

### 決定：C1 選 A（2026-12-16）

使用者「照建議，都核准」（主會話 HANDOFF `v8-arch-gyo2-1216-approve-512-526-500`）。宣告第 3.3 節 C1 的預期改成「8 個 device 的 `debug layer on` 0→1，且 `#821` 出現在各自的輸出」，並寫明原推論錯誤（#457 同一突變下這 8 個本來就 ERROR 0）；第 6 節那一條註明已碰到。不再多跑 CI。

## revert 後的 L1（run 49799900716，head `b1ee64b51`）

Windows、Linux 成功；Windows 判定 `verdict: PASS`，`debug layer on 31`，D3D12 ERROR 0。macOS 的 job 沒分到 runner（GitHub：「The job was not acquired by Runner of type hosted even after multiple attempts」，macOS arm64 容量不足），一步都沒跑就被取消；只重跑失敗的 job。

macOS 重跑 success，這個 run 三平台與 CI gate 都 success。

## Linux 完整重跑

`container_run.py plan --scope changed-files`（head `c0b9dd111`）選出 147 條（render 49、sdl 13 等 22 個目錄；另有 3 條不在 Linux 跑）。第一次開跑時沒有先確認主機上的 seed：#505 的 seed 正在跑，加上本卡的 4 CPU 合計 20，超過主機的 16，也違反「同時只有一個 seed」。照主會話要求立刻停掉並 `clean`。之後照主會話排的順序（#505 → #520 → 本卡）等通知再開。

輪到本卡時（12-17），用有上限的等待（每 5 分鐘、上限 6 小時）等到「沒有別的 seed、gyo- 合計加 4 ≤16」才開（開跑前 12，開後 16）。結果（head `149a6cf2f`）：**VALID**，Linux 上 144 條，killed 143、survived 0、wrong_failure 0、stale 1（`gp-world-no-forget`，主會話已登記〈後續小事〉）、skipped 3（不在 Linux：`sdlg-ml-not-wired` 是 darwin，本機範圍 A 已 killed；`d3d12-point-fallback-unfilled`、`-first-face` 是 win32，find 在點光源陰影 fallback，和這批的改動無關，這批沒跑）。證據：`build/evidence/v8-arch-gyo2-gpu-validation/linux-full/`；容器與 volume 已 `clean`。
