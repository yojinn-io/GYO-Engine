<!-- batch: v2-gpu-validation -->
# 合併前核准：產品端可開 GPU 驗證層（`v8-arch-gyo2-gpu-validation`）

更新：2026-12-16。**狀態：等合併前核准。** PR [yojinn-io/GYO-Engine#500](https://github.com/yojinn-io/GYO-Engine/pull/500)（draft，base `gyo2`）。宣告：[gpu-validation-declaration.zh-Hant.md](gpu-validation-declaration.zh-Hant.md)（動工前核准：HANDOFF `v8-arch-gyo2-1212-approve-500-start`；決定 1 改成選項優先：`v8-arch-gyo2-1216-500-validation-b`；C1 的預期修訂：`v8-arch-gyo2-1216-approve-512-526-500`）。dev_log：[2026_12_16_gyo2_gpu_validation.zh-Hant.md](../../../dev_logs/2026_12_16_gyo2_gpu_validation.zh-Hant.md)。

產品（遊戲與範例程式）現在可以開 GPU 的驗證層（D3D12 debug layer、Vulkan validation layer、Metal API validation），CI 的 Windows WARP 冒煙測試全部開著跑。要你看的是第 2 節的出入、第 3 節「審查提出、我建議不改的」、第 4 節的待開卡。

## 1. 做了什麼

- **選項**：`SDLGPUOptions::validation` 是 `std::optional<bool>`。作者寫了就照寫的；沒寫（`nullopt`）才讀環境變數 `GYO_GPU_VALIDATION`（沒設、空字串、`0` 是關，其他是開）；兩者都沒有就關。和 Bevy 只在 `WgpuSettings::default()` 套 `with_env()` 同一個順序（`bevy_render/src/settings.rs:144`）。之後的開發者模式（遊戲設定）就是作者明寫這個選項。
- **值的決定**放在不碰 SDL 的 `plugins/sdl_gpu/src/Validation.hpp`（`ValidationFrom`），adapter 只負責 `SDL_getenv`。
- **device 記住自己**：`GPUDevice::Validation()` 存建立時的值，`SDLGPUStatus::Validation()` 從 device 讀（純淨審查 S2）。`GPUDevice::Create` 拿掉預設值，參數改名 `validation`（S1）。
- **Engine 測試的 device**：`frames`、`pass3d`、`fence_reuse` 在程式裡開；`budget` 不寫選項、跟著環境變數。
- **CI**：Linux、Windows 的 gpu 步驟設 `GYO_GPU_VALIDATION=1`；Windows 的判定（`build/ci/windows/d3d12_messages.py`）加第 5 條「每個 device 都要開 debug layer」。
- **macOS 的限制**（文件）：產品先建視窗，Metal 的 API 驗證不生效，SDL 自己的前端檢查照樣有；沒有視窗的 device（`fence_reuse`）會生效。

## 2. 和宣告的出入

| 處 | 宣告 | 實際 | 理由 |
|---|---|---|---|
| 第 8 節決定 1 | 環境變數永遠優先 | **選項優先**，沒寫才看環境變數 | 使用者 2026-12-16「照建議，#500 選 B，範圍選 B」；宣告第 0 節末已記修訂與 A／B 比較 |
| 2.3 空字串的出處 | 照 wgpu | 照 SDL 的 `SDL_GetStringBoolean`（`SDL_hints.c:300-304`） | 純淨審查 N2：wgpu 的 `with_env` 把空字串當開（`instance.rs:316-322`）。行為照核准（空＝沒設），只改出處 |
| 2.6 要開的 Engine 測試 | `frames`、`pass3d`、`budget` | 另加 `fence_reuse` | L1 第一次（run 49757245732）被判定第 5 條抓到：move-stutter（#488）在宣告後加的測試直接用 `false` 建 device。改測試開，不在判定裡豁免（那是放寬） |
| 3.3 C1 的預期 | 8 個 device 的輸出也出現 #660 | `debug layer on` 0→1，且 `#821` 出現在各自的輸出 | 碰到第 6 節停止條件後回報；原推論錯誤（#457 同一突變下這 8 個本來就 ERROR 0，突變碰不到它們的 pipeline）。使用者選 A，不再多跑 CI |
| 7 突變 | 約 3 條＋判定 1 條 | 9 條 `gv-*` | 決定 1 改成選項優先加 `gv-environment-over-author`；純淨審查 S2 加 `gv-create-without-option`、`gv-device-validation-unset`；空字串一條 `gv-empty-is-set` |

估時 6.5 h、停止門檻 10 h。動工（12-16 12:32）到這頁約 11 h（牆上時間），其中暫停讓出本機約 1 h、等兩次決定（決定 1、C1）的時間不計入。超出估時的主要原因是決定 1 改成選項優先的重做、L1 第一次被 `fence_reuse` 擋下、C1 的停止與修訂。

## 3. 審查提出、我建議不改的

兩份審查：設計審查（Opus／high）blocker 0，should 2（第 4 項成了決定 1 的修訂，第 5 項已改寫）；純淨 Code Review（`pure-code-reviewer`，**Opus**／high，主會話定：這批只把開關轉給 SDL、沒有自己的邏輯，不用 Fable；和實作者同模型）沒有 must，S1、S2 已改。逐項處置見 dev_log〈純淨 Code Review〉。下面幾項我建議不改：

**3.1 `budget` 的數字隨環境變數變**（純淨審查 S3）
- 例：CI 印的 `[gp-budget]` 是開著驗證層的時間，比本機慢。
- 建議不改：這是核准的決定 2（`budget` 量時間，跟著環境變數；判定第 5 條不開豁免，否則就是放寬）。宣告 2.6 已寫明 CI 的數字是開著驗證層的。

**3.2 `validation_on`／`_off` 靠 CTest 設環境變數**（S4）
- 審查擔心：doctest 加 `--no-skip` 一起跑時兩邊互斥。
- 建議不改：照 `sdl.unattended_assertion` 的先例；`--no-skip` 全跑本來就會碰到既有的 death test，不是這批新開的一類。

**3.3 `ValidationWith` 掛在 `GPUDevice` 上**（設計審查 nit、純淨審查 N1）
- 審查的建議：它和 device 無關，可以改成 adapter 的 free function。
- 建議不改：Plugin 只經 `GPUDevice`（`src/GPUDevice.hpp`）碰 SDL 的 adapter；改成 free function 等於多開一個 adapter 的出口，行為不變。值的解讀已經分在不碰 SDL 的 `Validation.hpp`。

**3.4 判定用計數，不逐個 device 配對**（N3）
- 例：同一個 device 印兩次「Validation layers enabled」就會多算一個。沒有觀測過這種情況。列進第 4 節。

**3.5 debug 建置預設開**（N2 的後半）
- 建議不改：使用者定「預設關」（宣告 2.2）。

## 4. 待開卡清單（不擋合併）

| 項 | 出處 | 觸發條件 |
|---|---|---|
| 開發者模式（遊戲設定裡的開關，開則明寫 `SDLGPUOptions::validation = true` 並記完整日誌） | 使用者 2026-12-16 的想法（HANDOFF `v8-arch-gyo2-1216-500-validation-b`），本卡只做 Engine 的機制 | 設定頁重整＋開發者模式卡開卡時（`feature-lines.zh-Hant.md` 遊戲流程線） |
| Windows 判定逐個 device 配對（3.4） | 純淨審查 N3 | 下一次動 `build/ci/windows/d3d12_messages.py` 的批 |
| Linux 的 CI 裝 Vulkan 驗證層（`VK_LAYER_KHRONOS_validation`）；現在 Lavapipe 上只有 SDL 的前端檢查 | 宣告第 8 節決定 3 | 要 Linux 上也有 Vulkan 的驗證時（改 CI 套件與 `build/ci/linux-toolchain/Dockerfile`） |
| `gp-world-no-forget` 的 find 在 `origin/gyo2` 上就找不到（stale） | 本卡範圍 A 重跑 | 主會話已登記〈後續小事〉（`6ab98fd07`），不在這裡重複 |

## 驗證

證據在主 checkout `build/evidence/v8-arch-gyo2-gpu-validation/`。細節見 dev_log。

- **本機**（Intel macOS，`-j4`，ctest `-j1`）：`sdl_gpu` 的 10 個測試通過（`validation`、`validation_on`、`validation_off`、`startup`、`present`、`shaders`、`frames`、`pass3d`、`budget`、`fence_reuse`）；`fence_reuse` 開著驗證層時印「Metal API Validation Enabled」。
- **突變**（本機，D184 範圍 A）：`gv-*` 9／9 killed（`local-mutations-review.txt`）；範圍 A 的既有突變 48／49，剩下的是 stale 的 `gp-world-no-forget`。
- **L1 第三次**（run 49775909006，`3c7c86dc5`）：三平台 success。Windows 判定 `verdict: PASS`，gpu 測試 30 個、D3D12 ERROR 0、`device creations 31 …, with the debug layer on 31`；GPU 步驟的 ctest 25.6 秒。
- **陽性對照 C1**（run 49787519127，暫時 commit `1b8dbab58`，`24e804f36` revert）：判定 `verdict: FAIL: 245 D3D12 ERROR lines`；8 個新開的 device `debug layer on` 0→1、各自輸出有 `#821`（第 2 節）。
- **revert 後的 L1**（run 49799900716，`b1ee64b51`）：Windows、Linux success（Windows 判定 PASS、`debug layer on 31`）；macOS 沒分到 runner 被取消，只重跑那個 job，success（CI gate success）。之後的 commit 只改 docs。
- **Linux 完整重跑**（`docker --context gyo-linux`，`container_run.py`，head `149a6cf2f`，改動檔案上的 147 條；seed 4 CPU／8 GiB，兩段各 2 CPU／4 GiB，照主會話排的順序開）：**VALID**，Linux 上 144 條：killed 143、survived 0、wrong_failure 0、stale 1（`gp-world-no-forget`，已登記）。另 3 條不在 Linux 跑：`sdlg-ml-not-wired`（darwin）在本機範圍 A 已 killed；`d3d12-point-fallback-unfilled`、`-first-face`（win32）這批沒有 Windows 本機可跑，它們的 find 在 `GPUDevice.cpp` 的點光源陰影 fallback，和這批的改動無關。`149a6cf2f` 之後只改了文件。證據：`linux-full/summary.{json,txt}`；容器與 volume 已清除。
- **merge-tree**：和 `origin/gyo2`（`195ee2f9a`）乾淨。
