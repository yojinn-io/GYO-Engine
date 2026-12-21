<!-- batch: v2-gpu-validation -->
# 事前宣告：產品端可開 GPU 驗證層（v8-arch-gyo2-gpu-validation）

- 日期：2026-12-11
- 分支：`claude/gyo2-gpu-validation-43b643`（draft PR，base `gyo2`），從 `origin/gyo2` `dc6ac896e` 開
- 來源：`rebuild-batch-plan.zh-Hant.md`〈後續小事〉第 201 列（WARP CI 卡 #457，`-457-sdl-forward-f1` 決定 2）；開卡 HANDOFF `v8-arch-gyo2-1211-gpu-validation-card`（使用者「A，開卡」）
- 依據的規則：gyo2 的 `AGENTS.md`（§1.4、§1.10、§2.1、§3）、批次表〈每批的設計審查〉第 6 項
- 證據：主 checkout 的 `build/evidence/v8-arch-gyo2-gpu-validation/`（不進 git）
- SDL 的行號：SDL 3.4.0，`<任一建置>/_deps/sdl3-src/`；3.4.22（#488 要升的版本）另寫明
- 核准：2026-12-12 動工前核准，第 8 節四件都照推薦（使用者「A，下一件」，主會話 HANDOFF `v8-arch-gyo2-1212-approve-500-start`）；#488 合併（`77782ecb1`）後於 2026-12-16 動工；同日修訂第 8 節決定 1（改成選項優先，見第 0 節末，使用者「照建議，#500 選 B，範圍選 B」，主會話 HANDOFF `v8-arch-gyo2-1216-500-validation-b`）；同日修訂第 3.3 節 C1 的預期（C1 碰到第 6 節的停止條件後，使用者「照建議，都核准」，主會話 HANDOFF `v8-arch-gyo2-1216-approve-512-526-500`）

## 0. 為什麼做、做到哪裡

產品建 GPU device 時一律不開驗證層：`SDLGPUPlugin::Configure` 呼叫 `GPUDevice::Create(windows->main)`（`plugins/sdl_gpu/src/SDLGPUPlugin.cpp:178`），`debug` 用預設值 `false`（`GPUDevice.hpp:114`）。
所以 CI 在 Windows WARP 上跑的 5 個遊戲與範例程式（`object_connect.main`、`object_fps_pvp.main`、`object_fps_pvp.main_connect`、`window_mode.example`、`imgui_text_input.example`）和 `sdl_gpu.frames`、`sdl_gpu.pass3d` 的 Product 那段、`sdl_gpu.budget`，只是冒煙測試：D3D12 驗證層沒開，產品路徑上的 API 誤用不會被報出來（#457 宣告第 4.1 節）。#457 最後的 run 48087604778 的 `gpu-messages.log` 第 2、4 行：24 個 device 裡 16 個開著；沒開的 8 個正好是 5 個產品，加上 `sdl_gpu.pass3d`（2 個裡 1 個）、`sdl_gpu.frames`、`sdl_gpu.budget`（主 checkout `build/evidence/gyo2-windows-warp-ci/run-48087604778/win/ci-windows/logs/`）。

這批做三件事：
1. `sdl_gpu` 加一個「開驗證層」的選項，預設關，產品可在程式裡開。
2. 產品沒寫這個選項時，執行時由環境變數決定，CI 與實機不必重建就能開。產品寫了的值照產品的（2026-12-16 修訂，見本節末）。
3. CI 的 Windows gpu 步驟打開它，判定加一條「每個 device 都開著驗證層」。

**先講清楚它抓得到什麼、抓不到什麼**（開卡的理由提到 C3）：
- 抓得到：API 的誤用。例：#660 那類 VS／PS 的 linkage 錯誤、資源狀態、render pass 與 pipeline 的格式不符、綁錯 texture 的型別。也包括 SDL 自己在 debug mode 下的前端檢查（`src/gpu/SDL_gpu.c` 裡 `if (device->debug_mode)` 的分支，例：`:926`、`:951`），這部分和後端無關。
- 抓不到：shader 算錯值。C3（SPIRV-Cross 把 float4 截成 x，環境光讀錯面）是合法的 API 用法、錯的結果，驗證層不會報；它在 WARP 上是用像素比對看到的。這類錯誤還是靠像素測試與實機。

**2026-12-16 修訂：選項優先，環境變數只在選項沒寫時用**（推翻核准時第 8 節決定 1 的「環境變數永遠優先於選項」）。
- 經過：實作後的設計審查（Opus／high，報告在證據資料夾 `design-review.md` 第 4 項）指出，核准時的寫法和 Bevy 不一致。Bevy 只在 `WgpuSettings::default()` 裡套 `with_env()`（`bevy_render/src/settings.rs:144`）；作者自己給的 `instance_flags` 不會被環境變數改掉。原本照的是 wgpu 本身與 SDL 2D renderer 的「環境變數優先」，但 Engine 的參考以 Bevy 為主（批次表〈每批的設計審查〉第 5 項）。比過的兩個做法：A 照核准、在文件寫明和 Bevy 不同；B 把選項改成 `std::optional<bool>`，作者寫了就照作者的，沒寫才看環境變數。使用者選 B。
- 用法：之後遊戲的「開發者模式」開→遊戲填 `validation = true`；關→保持不寫（不填 `false`），環境變數對 CI 與工具照舊有效。開發者模式本身不在這批（排在搬 master 之後的設定頁重整卡）；這批只做 Engine 的機制。
- 對 CI 的影響：沒有。5 個產品都沒寫這個選項，CI 設 `GYO_GPU_VALIDATION=1` 照樣全開；`frames`、`pass3d` 本來就寫 `true`；`budget` 用「沒寫」，跟著環境變數。

## 1. 別家怎麼做

| 實作 | 形狀 | 預設 | 誰設定 | 出處 |
|---|---|---|---|---|
| wgpu | `InstanceFlags::VALIDATION`（另有 `DEBUG`、`GPU_BASED_VALIDATION`） | debug 建置開、release 關（`from_build_config`） | 程式給 flags；`with_env()` 讀 `WGPU_VALIDATION`（"0" 關、其他值開、沒設不動） | `wgpu-types/src/instance.rs:139-167`、`:259-263`、`:283-289`、`:303-330` |
| Bevy | `WgpuSettings::instance_flags`（交給 `RenderPlugin`） | wgpu 的預設，再套 `with_env()` | 作者在程式裡給 `WgpuSettings`；環境變數照 wgpu | `crates/bevy_render/src/settings.rs:58-59`、`:130-144` |
| SDL_GPU（API 本身） | `SDL_CreateGPUDevice(formats, debug_mode, name)`，或 property `SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN` | property 沒給時**開**（`SDL_gpu.c:724`） | 呼叫者；API 本身不讀 hint 或環境變數 | `include/SDL3/SDL_gpu.h:2228-2246`、`:2252-2253`、`:2338` |
| SDL 的 2D renderer（GPU 後端） | 同一個 property | 關 | property，再由 hint `SDL_RENDER_GPU_DEBUG` 蓋過（SDL 的 hint 會讀同名環境變數）：「Prefer environment variables/hints if they exist」 | `src/render/gpu/SDL_render_gpu.c:1702-1709`、`include/SDL3/SDL_hints.h:3135-3146` |
| Godot | `Engine::use_validation_layers`，各 driver 讀它 | 關 | 命令列 `--gpu-validation` | `main/main.cpp:606`、`:1316-1317`；`core/config/engine.h:78`；`drivers/vulkan/rendering_context_driver_vulkan.cpp:880`、`drivers/d3d12/rendering_context_driver_d3d12.cpp:214` |

SDL 的 debug mode 在三個後端各做什麼（決定「開了會怎樣」）：
- D3D12：`D3D12GetDebugInterface` → `EnableDebugLayer`；找不到驗證層時記 warning、照常建 device（`SDL_gpu_d3d12.c:8651-8661`、`:9045-9059`）。訊息經 `ID3D12InfoQueue1` 轉成 SDL 的 log（#457 修訂 1）。
- Vulkan：要 `VK_LAYER_KHRONOS_validation`；找不到時 warning、照常（`SDL_gpu_vulkan.c:11722`、`:11825-11833`）。
- Metal：設環境變數 `MTL_DEBUG_LAYER=1`，Metal 的 API 驗證會在誤用時 abort；SDL 註明設了之後整個程序都開著（`SDL_gpu_metal.m:4499-4505`）。
- 三個後端都會多傳 debug 名稱（pipeline、texture 等）給擷取工具。

3.4.22（#488）：上面的行為相同（`SDL_gpu.c:724` 的預設、Metal `:4538` 的 `MTL_DEBUG_LAYER`、Vulkan `:11944` 的 layer 名），沒有新增 GPU debug 的 hint。

## 2. 設計

### 2.1 形狀與名字

`plugins/sdl_gpu/SDLGPUPlugin.hpp` 加 Product 層的選項，照 `SDLWindowOptions` 的寫法（`setup.Options<T>()`，沒給就用預設）：

```cpp
struct SDLGPUOptions final {
    // The GPU API's validation (SDL's debug mode: the D3D12 debug layer, the Vulkan validation layer, Metal's API
    // validation), for development and CI. Unset: the environment variable GYO_GPU_VALIDATION decides (2026-12-16).
    std::optional<bool> validation;
};
```

產品這樣開（和 `object_connect` 設 `SDLWindowOptions` 同一個寫法，`games/object_connect/src/main.cpp:184-189`）：

```cpp
GYO::Plugins::SDLGPU::SDLGPUOptions gpu;
gpu.validation = true;
description.options.Set(gpu);
```

- 名字用 `validation`，不用 SDL 的 `debug_mode`：§1.4「adapter 對外的介面用使用者的話」。使用者的話是「驗證層」；wgpu、Godot 也叫 validation。
- `SDLGPUStatus` 加 `bool Validation() const`：device 實際用的值（選項，或選項沒寫時的環境變數），和 `DriverName()` 同一類，給作者印出來、給測試確認。驗證層裝了沒有，SDL 不回報（只記 warning），所以這裡說的是「要求了」，不是「真的生效」。

### 2.2 預設值：關

使用者定的（開卡原話「預設關」）。和 wgpu 不同：wgpu 在 debug 建置預設開。不照 wgpu 的理由：
- Metal 的 API 驗證在誤用時 abort（`SDL_gpu_metal.m:4499-4505`），debug 建置預設開會讓 macOS 上現在照常跑的產品直接結束；本機 3 個 render 突變的 wrong_failure 就是這個（〈後續小事〉第 379 列）。
- 開了會慢（SDL 的 log：「expect debug level performance」）。

### 2.3 執行時的覆寫：環境變數 `GYO_GPU_VALIDATION`

- 選項寫了（`true` 或 `false`）：照選項，環境變數不看。選項沒寫（`std::nullopt`，預設）：看環境變數；沒設或空字串＝關，`0`＝關，其他值＝開（`0` 與其他值照 wgpu `with_env()`，`instance.rs:316-330`；空字串當沒設，照 SDL 的 hint `SDL_GetStringBoolean`，`SDL_hints.c:300-304`。wgpu 把空字串當開，核准時寫「照 wgpu」是引錯，純淨 Code Review N2 指出，2026-12-16 更正出處，行為照核准）。
- 2026-12-16 修訂前寫的是「環境變數優先於選項：wgpu 與 SDL 的 2D renderer 都這樣（`SDL_render_gpu.c:1705-1706`）」。改成選項優先，照 Bevy 只對預設設定套 `with_env()`（`bevy_render/src/settings.rs:144`），理由見第 0 節末。CI 和實機（例：使用者的 GTX 1060）照樣不改程式、不重建就能開，前提是產品沒寫這個選項。
- 讀環境變數放在 `sdl_gpu` 的 adapter（`src/adapters/sdl/`），用 `SDL_getenv`：SDL 的呼叫本來就只在 adapter 裡（§1.4），不必在 OS 層加新的公開介面；MSVC 對 `std::getenv` 的 C4996 也避開（gateway 宣告改成 stdin 的同一個原因）。
- 「值怎麼解讀」寫成不碰 SDL 的純函式（`ValidationFrom(std::optional<bool> asked, const char* environment)`），cpu 測試直接測；adapter 只負責讀環境變數、交給它。
- 只對 Product 的路徑（`SDLGPUPlugin::Configure`）套用。`GPUDevice::Create(window, debug)` 的參數照舊是「就這樣建」：Engine 自己的 gpu 測試寫死 `true`，環境變數不會把它們關掉。

### 2.4 不放資料檔（批次表〈每批的設計審查〉第 6 項的判斷）

第 6 項管「作者可能想換的規則值與外觀值」，這個選項不放資料檔，理由：
1. 它不是遊戲的規則或外觀，是開發與 CI 用的診斷開關。
2. 資料檔在建置時嵌入，換值要重建；要的卻是「同一個執行檔，這次開」（CI 的那一步、實機查問題）。這由 2.3 的環境變數負責。
3. 別家都沒放在專案資料：wgpu／Bevy 是程式＋環境變數，SDL 是 property＋hint（環境變數），Godot 是命令列。

### 2.5 放在 `sdl_gpu`，不放在 render

驗證層是 GPU 後端的概念；render 不知道後端是誰。Bevy 把它放在 `bevy_render` 的 `WgpuSettings`，因為 `bevy_render` 就是持有 wgpu 的那一層；GYO 裡對應的是 `sdl_gpu`。如果以後有第二個後端，再看要不要把它提到 render 當共用的選項；現在只有一個，不先做。

### 2.6 Engine 自己的測試裡沒開驗證層的 device

現在有三處（#457 判定腳本「tests making a device without the debug layer」列的就是這些，加上 5 個產品）：

| 測試 | 怎麼建 device | 這批 |
|---|---|---|
| `sdl_gpu.frames`（`Pass2DTests.cpp:362`） | 經 `SDLGPUPlugin`（`:375`） | 程式裡設 `SDLGPUOptions{.validation = true}`，並確認 `SDLGPUStatus::Validation()` 是 true（「選項真的傳到 device」的 gpu 測試） |
| `sdl_gpu.pass3d` 的 Product 那段（`Pass3DTests.cpp:504`） | 經 `SDLGPUPlugin`（`:517`） | 同上，設選項 |
| `sdl_gpu.budget`（`Pass2DTests.cpp:491`） | 直接 `GPUDevice::Create(nullptr, false)`（`:502`），註明「A device as a product has it: without SDL's validation」；它量一幀的時間（`[gp-budget]`，只印、不判） | 照「和產品一樣」：用 2.3 的同一個解讀（選項沒寫＋環境變數）決定。本機沒設環境變數時照舊關著量時間；CI 設了就開（WARP 上的時間本來就只印） |
| `sdl_gpu.fence_reuse`（`tests/adapters/sdl/FenceReuseTests.cpp:41`；2026-12-16 實作中補列） | 直接 `SDL_CreateGPUDevice(…, false, nullptr)`。宣告之後由 `v8-arch-gyo2-move-stutter`（#488）加入，宣告時不在 | 照 `frames`、`pass3d`：程式裡開（debug 參數改 `true`），三個平台都開。實作的第一次 L1（run 49757245732）由判定第 5 條抓到（`sdl_gpu.fence_reuse (1 of 1)`），其餘產品與測試的 device 全部開著 |

`frames`、`pass3d` 改成在程式裡開，和其他 `sdl_gpu.*`（`Create(nullptr, true)`）一致，三個平台都開，不靠 CI 的環境變數。`budget` 不在程式裡開：驗證層會讓它量到的時間失真。

## 3. CI

### 3.1 改哪裡

`.github/workflows/cross-platform.yml` 的「Run Windows GPU tests on WARP with the debug layer」步驟的 `env` 加 `GYO_GPU_VALIDATION: "1"`。5 個遊戲與範例程式就會開著驗證層跑。

Linux 的 gpu 步驟：**請使用者決定**（第 8 節決定 3）。
- 現況：Linux 的 CI 只裝 `mesa-vulkan-drivers vulkan-tools`（`.github/actions/native-setup/action.yml:63`），沒有 `VK_LAYER_KHRONOS_validation`。舊的 L1 證據裡，Lavapipe 上建 device 時都是「Validation layers not found」（主 checkout `build/evidence/h7-scanner/l1-43362195890/.../common-gpu-tests.xml`，8 次）。gyo2 上沒有重新確認。
- 所以 Linux 上開了，只多 SDL 自己的前端檢查，Vulkan 的驗證層照樣沒有。裝 Vulkan 驗證層要改 CI 的套件（和 `build/ci/linux-toolchain/Dockerfile`），不在這批。

### 3.2 判定加一條（`build/ci/windows/d3d12_messages.py`）

現在的第 1～4 條不變。加第 5 條：

5. 有任何 device 沒開驗證層：某個測試的 `D3D12 Adapter:` 行數，多於它的 `Validation layers enabled` 行數。

現在這件事只印在「tests making a device without the debug layer」那一行，不算失敗（#457 修訂 1，因為產品沒辦法開）。這批之後，產品可以開了，就把它算成失敗；哪天有人加了不開驗證層的 gpu 測試，CI 會擋下來。

改判定的檢證（只締、不放寬）：
1. 原本守的性質：驗證層和 SDL 的轉送整體有在動（#821 的對照），開著的 device 沒有 D3D12 ERROR，device 都在 WARP 上。
2. 放寬的面：沒有。
3. 締緊的面：每個 device 都要開著驗證層。原本允許的「產品的 device 沒開」不再允許。
4. 放寬的性質是否另有判定守著：沒有放寬，不適用。
5. 證據：`tests/common/ci/test_d3d12_messages.py` 加兩個案例（全部開著 → PASS；一個 device 沒開 → FAIL，訊息點名那個測試）；實作的 run 的 `gpu-messages.log`，「tests making a device without the debug layer」那一行是 `none`。

`render()` 的說明行跟著改：那一行從「列出來」變成第 5 條的失敗理由。

### 3.3 陽性對照（確認真的抓得到）

照 #457 的做法，在 PR 分支上加暫時的 commit，看完用 `git revert` 撤掉（不 force push）。

- **C1（CI）**：套既有的突變 `d3d12-no-restore`（#660 修正前的狀態，`docs/architecture/target/v2/scripts/sdl_mutations.json`）。預期（2026-12-16 修訂）：
  - 判定整體 FAIL（原本就開著的 `sdl_gpu.*` 出現 `D3D12 ERROR … #660`），確認對照本身有效。
  - 5 個遊戲與範例程式和 `frames`、`pass3d`、`budget` 這 8 個 device：`debug layer on` 從 #457 對照 run（48075346730，同一個突變）的 0 變 1（`pass3d` 從 1 of 2 變 2 of 2），而且 debug layer 自己的 warning `#821` 出現在各自的輸出裡。判定本來就拿 `#821` 當轉送通路的對照（`build/ci/windows/d3d12_messages.py:11`、`:28`）；ERROR 和 WARNING 走同一條轉送與解析路徑。這證明產品的 device 現在會把訊息送進判定。
  - 原本的預期是「這 8 個的輸出裡也出現 #660」，理由寫成「#457 時這幾個沒有，因為它們沒開驗證層」。這個推論錯了：#457 的對照 run 裡這 8 個本來就是 ERROR 0、測試通過；這個突變只影響「fragment stage 丟掉 vertex 輸出的某個 input」的 pipeline，這 8 個 device 用的 pipeline 沒有這種 shader，開不開驗證層都碰不到。C1（run 49787519127）照實看到 ERROR 0，碰到第 6 節的停止條件，回報後改成上面的預期。「產品出 ERROR 時判定會 FAIL」沒有直接觀測到；那需要另一個打得到產品 pipeline 的突變，使用者選了不再多跑。
- **C2（本機＋判定的測試）**：Plugin 忽略選項（永遠 false）。不另花一次 CI：`sdl_gpu.frames` 的 `Validation()` 檢查在本機就會失敗；判定第 5 條由 `test_d3d12_messages.py` 的案例固定。

## 4. 〈後續小事〉裡等這張卡的列

| 列 | 內容 | 判斷 | 理由 |
|---|---|---|---|
| 201 | 產品端不能開驗證層 | **這次做** | 本卡的起因 |
| 205 | 渲染 F2 純淨 Code Review 的結構項：`GPUDevice` 的 stage 判斷散在四處（`ReadsVisibilityRanges`、`vertexStageOf`、`Pipeline3DFor`、綁定）、處理器無條件多編 dither variant、range 表每個 pass 各傳一次（F2 dev_log `2026_12_09_gyo2_render_f2_lod_fade.zh-Hant.md:83-85`） | **不做** | 這批只動建 device 時的一個參數，不碰 stage、shader 處理器、render 的 pass。三件都要改 render 與 shader 處理器的設定格式（「改成 settings 的開關（作者宣告）」是資料格式），屬渲染的結構整理。建議主會話把觸發條件改成「渲染結構整理批」，和第 191 列同一批 |
| 207 | shader 工具把 DXC 的 implicit truncation 警告當失敗 | **不做** | 這批不碰 shader 工具（`plugins/sdl_gpu/shader_tool`、`ShaderTool.cpp`） |
| 379 | 3 個 render 突變在 macOS 本機是 wrong_failure（Metal 的 API 驗證先 abort） | **不做** | 原因已確認是 SDL 的 debug mode 在 Metal 設 `MTL_DEBUG_LAYER=1`（第 1 節）。這是驗證層在做它該做的事；要改的是突變目錄的 expect 或 `platforms`（改判定），和第 179 列「render 突變目錄的基點問題」同一件。這批的 `GYO_GPU_VALIDATION` 不套用到 `GPUDevice::Create(…, true)` 的 Engine 測試（2.3），所以不會變成關掉驗證來讓突變「過」的方法 |
| 233 | `sdl.unattended_assertion` 在 macOS 本機跳「quit unexpectedly」視窗 | **不做** | 觸發條件是「下一次動 SDL 的批」。這批不碰 `plugins/sdl`、SDL 的版本或斷言的處理；那個測試在 `plugins/sdl/tests`。#488 升 SDL 到 3.4.22，比較接近這個觸發條件 |

## 5. 和 #488 的先後

#488（「移動後卡頓與 GPU／記憶體暴增」，open，head `claude/sharp-darwin-2b290f`）改到的檔，和這批會改的有三個重疊：

| 檔 | #488 | 這批 |
|---|---|---|
| `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp` | 第 93 行一帶的註解 | 建 device 前讀環境變數（或另開 adapter 的小檔） |
| `plugins/sdl_gpu/tests/CMakeLists.txt` | 檔尾加 `sdl_gpu.fence_reuse` | 可能加 cpu 測試 |
| `docs/architecture/target/v2/sdl.zh-Hant.md` | 補丁表、版本 | `sdl_gpu` 一節的選項 |

文字上的衝突應該很小，但 #488 把 SDL 從 3.4.0 升到 3.4.22、拿掉 D3D12 cookie 的補丁（上游已修）。這批的 CI 判定靠的就是 D3D12 訊息的轉送和 #821 的對照；3.4.22 上 #821 還在不在，要在 #488 的 Windows L1 看（如果 SDL 修了 clear value 的不符，對照會消失，那是 #488 要處理的事）。

所以：**實作等 #488 合併後才開始**，跟上 `gyo2`（fetch＋merge）之後在 3.4.22 上做。宣告先送核准。

## 6. 停止條件

下面任何一條發生，就停下回報，不自己放寬：
- 開了驗證層後，乾淨的狀態下（沒有突變）任何產品或 `frames`／`budget` 出現 `D3D12 ERROR`。這是 WARP 上新看到的真問題：記下原文，交使用者決定修還是另開卡。
- 開了驗證層後，產品的測試逾時（現在 120 秒）或變得不穩定。不改 timeout，先回報實測時間。
- Windows 的 L1 比現況多 5 分鐘以上（看兩個 run）。
- 陽性對照 C1 在產品的輸出裡看不到 #660。（2026-12-16 碰到，回報後 C1 的預期改成第 3.3 節的修訂版）
- 本機 macOS 上 `frames`、`pass3d` 開了 Metal 驗證後失敗（Metal 的 abort）。不關掉驗證來讓它過，先回報。
- 照規則：調查超過估計的 1.5 倍，或單一問題超過 2 小時。

## 7. 改動的檔案、估時、模型與檔位

改動：
- `plugins/sdl_gpu/include/plugins/sdl_gpu/SDLGPUPlugin.hpp`：`SDLGPUOptions`、`SDLGPUStatus::Validation()`。
- `plugins/sdl_gpu/src/SDLGPUPlugin.cpp`：`Configure` 讀選項、經 adapter 套環境變數、傳給 `GPUDevice::Create`。
- `plugins/sdl_gpu/src/adapters/sdl/`：讀 `GYO_GPU_VALIDATION`（`SDL_getenv`）；值的解讀是不碰 SDL 的純函式。
- `plugins/sdl_gpu/tests/`：解讀的 cpu 測試；`frames`、`pass3d` 開選項，`frames` 確認 `Validation()`；`budget` 跟著環境變數。
- `.github/workflows/cross-platform.yml`：Windows gpu 步驟的 env（Linux 照決定 3）。
- `build/ci/windows/d3d12_messages.py`、`tests/common/ci/test_d3d12_messages.py`：第 5 條。
- `docs/architecture/target/v2/sdl.zh-Hant.md`：`sdl_gpu` 一節寫選項與環境變數；L1 的說明。
- 突變目錄（D184 範圍 A）：新突變 3 條左右（Plugin 忽略選項、忽略環境變數、`0` 不關），放 `sdl_mutations.json`；判定第 5 條的突變（第 5 條拿掉）。
- `docs/dev_logs/2026_12_1x_gyo2_gpu_validation.zh-Hant.md`：和實作同一變更。
- 不動：`HANDOFF.md`、批次表（由主會話記）、`GPUDevice::Create` 的簽名、Engine 自己的 `Create(nullptr, true)` 測試。

估時：
- 實作、測試、文件：約 2.5 小時。
- CI 三次（實作、C1 對照、revert 後），Windows 每次約 40 分鐘，經過時間約 3 小時。
- 突變（D184 範圍 A）與純淨 Code Review：約 1 小時。
- 合計約 6.5 小時；照時間盒子，超過 10 小時停下回報。

上段或下段：**上段**。理由：改 `sdl_gpu` 的公開介面（`SDLGPUOptions`、`SDLGPUStatus`），也改 CI 的判定。

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者 | Opus 5.5／high（本卡會話自己） | navigator：上段不用小模型；實作 high |
| 設計審查（每批固定的一步） | Opus／high，唯讀子代理 | 批次表〈每批的設計審查〉 |
| 純淨 Code Review | `pure-code-reviewer`：Opus／high（動工時主會話改定：這批只把開關轉給 SDL、沒有自己的邏輯，不用 Fable；與實作者同模型） | AGENTS §3、navigator |
| 檢驗者（改判定） | 同實作者 | 這批只締緊判定，沒有放寬 |

## 8. 請使用者決定

1. **覆寫用環境變數 `GYO_GPU_VALIDATION`，而且優先於程式裡的選項**（2.3）。〔2026-12-16 修訂：改成選項優先、選項沒寫才看環境變數，見第 0 節末〕這是 Engine 第一次讓環境變數改變 Plugin 的行為。照 wgpu（`WGPU_VALIDATION`）與 SDL 2D renderer（`SDL_RENDER_GPU_DEBUG`）的做法。另一個做法是各產品自己解析命令列（Godot 的 `--gpu-validation`），但 GYO 的產品沒有共用的命令列解析，5 個產品都要各改。推薦：環境變數，在 `sdl_gpu` 的 adapter 用 `SDL_getenv` 讀。
2. **Engine 測試裡沒開驗證層的三處**（2.6）：`frames`、`pass3d` 在程式裡開（三個平台都開）；`budget` 量時間，跟著環境變數（本機照舊關）。推薦：照這樣。
3. **Linux 的 gpu 步驟也設 `GYO_GPU_VALIDATION=1`**（3.1）。Linux 沒裝 Vulkan 驗證層，開了只多 SDL 自己的前端檢查；代價接近 0，但如果產品在 Linux 上踩到 SDL 的前端檢查，會停在第 6 節。推薦：也設。裝 Vulkan 驗證層不在這批，要的話另記〈後續小事〉。
4. **判定第 5 條（每個 device 都要開驗證層）**（3.2）。推薦：加。

其他照建議時，實作等 #488 合併後開始（第 5 節）。
