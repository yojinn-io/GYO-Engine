<!-- batch: 2026_12_11_gyo2_move_stutter_sdl_metal_fence -->
# 2026-12-11 GYO2 移動後卡頓、VRAM 暴增：SDL 3.4.0 的 Metal 後端收不回做完的 command buffer（SDL 升到 3.4.22）

Owner：「任務卡」移動後卡頓（主會話 2026-12-11 開，`v8-arch-gyo2-move-stutter`）。分支 `claude/sharp-darwin-2b290f`（開向 `gyo2`）。作者 Opus 5.5／high。

## 前提

1. 使用者 12-11 回報：Object_PvP Client 在 gyo2 上移動之後畫面卡頓，GPU 與記憶體用量暴增。使用者的 log（主 checkout `build/evidence/gyo2-pvp-game-flow/20261211-020755/client-a.log`）單人遊戲有 33 條 slow frame；12-05 的 log 沒有。
2. 使用者補充：「我碰到的卡頓是全屏下的。」「但是我12-07的演示版本沒有問題。」「12-07的演示版是windows的。」
3. 量測：使用者同意（原話「同意量測，開始跑」）。每次量測加時限與 VRAM 上限，確認程序結束（`no leftover`）。
4. 修法：使用者決定（原話「如果SDL 有修好，就直接升級到 最新版本就好。」）。主會話記在 HANDOFF `v8-arch-gyo2-1211-move-stutter-sdl-upgrade`；主會話提的 A'（只把上游 commit 做成 patch 套在 3.4.0）撤回。

## 檢測（先建檢測再評估）

- 工具（scratchpad，已存進主 checkout `build/evidence/v8-arch-gyo2-move-stutter/`）：
  - `probe.py`：開 portable 的 Client 與 Match，每秒讀 `ioreg` 的 IOAccelerator（`inUseVidMemoryBytes`、texture 數）。
  - `inject.c`：送移動的按鍵。
  - `try.sh`：一次量測。
- 引擎側探測：GPUDevice 加計數，看 texture 建立／釋放、`TextureTargetSize`、深度重建、swapchain 為空。量完已還原。
- SDL 側探測：在 `SDL_gpu_metal.m` 的 cycle 新建處印 log，加印每秒 submit 數、還沒收回的 command buffer 數。量完已還原。

## 假設 → 驗證 → 比較 → 推論 → 結論

| 假設 | 驗證 | 結果 |
|---|---|---|
| 12-05～12-11 的合併帶進回歸 | 同條件量基準 6dbfe43d1（`run-base-6dbfe43d1`） | **不成立**：基準一樣爆 |
| 引擎每幀重建 target（尺寸來回變） | 引擎側計數 | **不成立**：每秒建 0～24 張 texture；`sized=0`，深度最多重建 1 次，swapchain 不曾為空 |
| 陰影、燈 | 遊戲裡沒有燈（全域 grep） | **不成立** |
| 觸發條件 | 改條件量（`run-var-*`、`run-fps50`、`run-fps120`） | 全螢幕（Direct）、vsync 關、幀率高過螢幕更新率，**三個條件都要有**。開 vsync、視窗 1920x1080、限 50 fps 都平穩；限 120 fps 6 秒爆；關掉副螢幕照爆（和 12-05 的閃爍是不同機制） |
| 漲的是行程內的 Metal 資源 | `vmmap --summary`（`run-vmmap.out`） | **成立**：IOAccelerator 9.6 GB／1094 區塊；IOSurface（drawable）只有 92 MB |
| SDL 的 cycle 每幀新配 backing | SDL 側探測（`run-sdlprobe`） | **成立**：20 秒新建 231 張 3584x2240 的 texture，另外 16 MB、512 KB、64 KB 的 buffer 各一百多個 |
| SDL 收不回做完的 command buffer | SDL 側探測（`run-sdlprobe2`） | **成立**：進入遊戲後，還沒收回的 command buffer 從 1 漲到 72，其中讀到「做完」的是 0 個 |
| 只用 SDL 寫的程式也會重現 | 最小程式 `minsdl/min.c`：全螢幕、IMMEDIATE，cycle 深度與上傳，取 fence 再放掉 | **不成立**：跑到 1400 fps 仍平穩（+250 MB）。最小程式是 submit **之後**才看 fence |
| GPUDevice 的順序觸發 SDL 的缺陷 | 同一個執行檔只換順序（`run-lookbefore`／`run-lookafter`） | **成立**：原順序（submit 之前先看 fence）6 秒撞到上限、有 247 張新建 texture；submit 之後才看，25 秒 +517 MB 平穩、只有 5 張 |

**結論**：缺陷在 SDL 3.4.0 的 Metal 後端。GPUDevice 的用法合乎 API，是這個用法讓缺陷露出來。

- **機制**：
  1. SDL 的 fence 放在池子裡重複用。`METAL_INTERNAL_AcquireFence` 取出 fence 時，把 `complete` 設回 0（原始碼註解自己寫著 `// FIXME: Is this right?`）。
  2. `SubmitAndAcquireFence` 把 fence 的參照交給呼叫端，command buffer 自己不持有參照。
  3. GPUDevice 每幀先 `LookAtFences`：讀到做完的 fence 就放掉。接著才 `SDL_AcquireGPUCommandBuffer`。
  4. SDL 要等下一次 submit 的尾端，看到 fence 做完，才收回 command buffer。
  5. 所以：GPU 在「上一次 submit 的尾端」和「這一幀看 fence」之間做完時，fence 先被放回池子，又被新的 command buffer 拿走並設回 0。舊的 command buffer 從此讀不到做完，它引用的資源不歸還。之後的 cycle（顏色目標、清除的深度、上傳的 transfer buffer）每幀都新配一份，而且只增不減。
- **為什麼要三個條件**：開 vsync，或視窗模式（Composited），swapchain 的 acquire 會擋住。GPU 在擋住的期間做完，SDL 在 submit 的尾端先看到並收回。全螢幕 Direct 加 IMMEDIATE 時 acquire 不擋，GPU 剛好在遊戲更新的期間做完。
- **12-07 沒問題**：那次是 Windows（D3D12），不經過 Metal。
- **上游的修正**：
  - `7e593a2b4`：fence 改看 command buffer 本身的狀態，不再用池子裡的 `complete`。
  - `6c10cdb6e`：「gpu: Metal fence fixes」，3561f81 的 cherry-pick。
  - `b79a5e27f`：`METAL_QueryFence` 回傳值反了，前一個修正帶進來的回歸。
  - `39664f3b7`：在 submitLock 之內讀 fence。
  - `51ef86a11`：command buffer 自己持有 fence 的參照，對應的就是上面的情境。
  - 收錄：前兩個從 release-3.4.14 起，五個都齊從 3.4.18 起（GitHub compare 查 release-3.4.* tag）。最新版是 3.4.22（2026-12-01）。
- **別家**：
  - wgpu（`~/Code/GitHome/wgpu`，7b99c0f，2026-12-10）：fence 是只增不減的值，在完成回呼裡取 max（`wgpu-hal/src/metal/mod.rs:800-821`、`:1354-1366`），不會設回 0。
  - Godot（`94fc09c`）：fence 是 `MTLSharedEvent`（`drivers/metal/rendering_device_driver_metal3.cpp:122-132`），也不重設。
  - SDL 上游最後改成「command buffer 自己持有參照、看 command buffer 本身的狀態」，和這兩家一樣：完成的判定不會被別人重設。

## 修正

- SDL 3.4.0 → 3.4.22（`plugins/sdl/CMakeLists.txt`；shader 工具那份主機用的 SDL 也一起，`plugins/sdl_gpu/shader_tool/cmake/Dependencies.cmake`）。
  - tag `release-3.4.22`，commit `4efb4a0d95e8187a77f2574d197e6843e483c5bf`。
  - archive 15,668,511 bytes，SHA-256 `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427`。這是 GitHub 的 asset digest，下載後用 `shasum -a 256` 對過。
- 照 `sdl.zh-Hant.md`「升版」節：
  - 補丁：
    - `gyo-cocoa-fullscreen-fail-state` 拿掉（上游 `1a9801a16`，3.4.14 起）。
    - `gyo-d3d12-info-callback-cookie` 拿掉（上游 `67bf94eed5`，3.4.18 起）。兩個在 3.4.22 都套不上，原始碼已經是上游的修法。
    - `gyo-cocoa-ime-composing-keydown` 照樣套得上（只有行號位移）。上游的 issue libsdl-org/SDL#16838 還開著（里程碑 3.6.0）。
  - `SDLBuildTests.cpp` 的版本改成 3.4.22。
  - 重查 `sdl_window` 依賴的 SDL 實作：3.4.22 的 Windows 輸入法位置改成 code point（上游 `7e6378a7cd`，libsdl-org/SDL#12344，`IME_SendEditingText` 在 `SDL_windowskeyboard.c:965`）。所有後端都是 code point 了，所以 `EditingUnit`、`EditingUnitOf` 以及 adapter 狀態裡的單位整個拿掉，`EditingByteOffset` 只數 code point。
  - 3.4.22 起，video driver 沒有的操作一律回傳「不支援」（上游 `e8bd34b86`）。dummy driver 沒有 `SetWindowResizable`，`SDL_SetWindowResizable` 回 false（`SDL_video.c:3137-3143`）。Cocoa、Windows、X11、Wayland、Android、Emscripten 都有，產品不受影響。測試照下面「改判定的檢證」改。
- `GPUDevice.cpp` 的 `D3d12UploadReach` 註解補一句：3.4.22 的 D3D12 上傳每列只讀自己的長度（`D3D12_UploadToTexture`），留白在 3.4.22 上只是餘裕。程式不改（列後續）。
- 文件：`sdl.zh-Hant.md`（第 4 節的版本與補丁表、升版理由與使用者同意、「升版」節、SDL-7 的 `TEXT_EDITING`、第 7 節主機工具的 SDL）。

## 測試

- 新增 `sdl_gpu.fence_reuse`（`plugins/sdl_gpu/tests/adapters/sdl/FenceReuseTests.cpp`，label gpu，不開視窗）。
  - 照 GPUDevice 的順序：fence 讀到做完就放掉，再拿下一個 command buffer。看一個 cycle 的 transfer buffer 被 Map 出幾個不同的 buffer。
  - 判定：32 幀 ≤ 4 個（具名常數：兩個輪流用＋餘量 2）。一次只有一幀在途，SDL 在下一次 submit 才收回做完的幀，所以正常是兩個輪流用；3.4.22 實測 2 個。
  - 3.4.0 的 Metal：**32 個，失敗**（`fence-reuse-sdl3.4.0.txt`）。3.4.22：通過（`fence-reuse-sdl3.4.22.txt`）。
  - 守的是「我們連結的 SDL 會把做完的幀收回」。保護的對象是 SDL 這個依賴，不是我們的程式，所以沒有我們程式裡的突變可以對應，不加突變。
- 本機 `ctest -L "cpu|gpu|shader"`（macOS arm64，`ctest-3.4.22.txt`）：先跑出 341/342，失敗的是 `sdl_window.events`（`[sw-request-none-refused]`，dummy 上 `SetWindowResizable` 被拒，見上）。改測試後 `sdl_window.*` 3/3 通過。
- 新增 `sdl_window: a request SDL refuses is counted and told, and tried again the next frame`（純粹 Code Review 1）：dummy 上 `resizable` 被拒，計數加 1、留下 SDL 的訊息，下一幀再送一次（AppliedRequests 不更新，照 Bevy 的 CachedWindow）。新增突變 `sw-request-refused-not-counted`，killed。
- 突變（D184，只跑相關的）：`window_input_mutations.json` 的 `sw-ime-units-as-bytes`、`sw-ime-selection-as-length`（find 跟著改）、`sw-ime-length-not-given`、`sw-ime-codepoint-as-byte`（新增），以及被改動的測試殺掉的 `sw-text-input-ignored`，**5/5 killed**。拿掉 `sw-ime-utf16-single`、`sw-ime-windows-codepoints`：它們突變的程式已經不存在。

### 合併前完整重跑（D184，範圍 A）

- 2026-12-13，head `fd0b9265d`（已合入 gyo2 `046638f16`），base `046638f16`，scope changed-files，選出 148 條，和合併前 `fa4c2d91d` 的 plan 一樣。
- 在 Linux 主機上跑，全部經 `docker --context gyo-linux`：沒有 bind mount、沒有 `--device`，只用 named volume。用 gyo2 的 `container_run.py`（#514，分段加 `--init`、每次 run_mutations 包 xvfb-run），不另外包裝。
  - 上限：seed 4 CPU／8 GiB，3 段，每段 2 CPU／4 GiB，`wait --timeout-hours 4.5`。
  - 時間：seed 約 27 分鐘，3 段約 11 分鐘。
  - 環境：Lavapipe（Mesa 25.2.8，與 L1 相同）。
- 結果（`build/evidence/pr488-full-fd0b9265d/summary.txt`）：工具判定 NOT VALID，原因有下面三個，三個都不是本線的程式造成的。
  - **GPU 126 條：125 killed，1 survived（`sdlg-ml-not-wired`）**。
    - 這條在 Linux 上是等價突變：`MetalLayerNone.cpp` 的 `KeepComposited` 回 `NotApplicable`，和 `GPUDevice.cpp` 裡 `compositing` 的預設值一樣，拿掉那一行，行為不變。
    - 它只在 macOS 殺得掉，但目錄沒有標 `platforms`。這條來自 client-flicker 線（`a685ec820`），因為本線改了 `GPUDevice.cpp`，才落進範圍 A。
    - 沒有跑 classify：等價的根據在程式碼上已經確定，不再佔主機建 base。
  - **視窗 20 條：3 段的基準都失敗（exit 2）**。
    - 原因：工具的 `segment` 對每個 runner 都設 `SDL_VIDEODRIVER=x11`（`gpu_environment`），蓋掉了測試用 hint 選的 dummy driver。L1 跑這些測試時，標的是 cpu，ctest 設的是 dummy。
    - 同一個 volume 上的對照（`videodriver-probe.txt`）：x11 時 `SetWindowMode makes*` 與 `a request SDL refuses*` 失敗，dummy 時都通過。
    - 在 L1 的環境下（不設 `SDL_VIDEODRIVER`，用測試自己的 dummy hint）、xvfb 下，同一 head、同一 build tree 重跑：**20/20 killed**（`window-rerun-xvfb.log`）。
    - 排除過的假設：Xvfb 連續起停（`xvfb-sequence-probe.txt`）、CPU 不足（`starvation-probe.txt`，0.1 CPU 也通過）、前一個 runner 的影響（`short-sequence-probe.txt`）。
    - 用同樣的 volume 重播 3 段，可以重現基準失敗（`segment-rerun-same-volumes.txt`）。
  - **`sdl_mutations.json` 在兩段 0/0**：那兩段分到的只有 Linux 上跳過的 d3d12 兩條，工具把這種情況當成「沒跑」。
- 合起來：Linux 上能跑的 146 條，145 killed，1 條是 Linux 上的等價突變；另外 2 條 `d3d12-point-fallback-*` 只能在 Windows 跑。
- 合併前（12-11）在 `fa4c2d91d` 先跑過一次 148 條，126 條 GPU 突變因為分段容器沒有 Xvfb 而基準失敗。用一次性包裝加 xvfb-run 重跑時，xvfb-run 當 PID 1 卡了 23 小時，跑出 0 條（`build/evidence/pr488-gpu-fa4c2d91d/hang-diagnosis/`）。這兩件後來都由 #514 修好。

### 改判定的檢證

1. `sdl_window: the input method's positions become bytes of the composition`
   - **守的性質**：SDL 的組字位置換成組字字串的位元組。
   - **緩的面**：拿掉 UTF-16 的換算（`[sw-ime-utf16]`、`[sw-ime-utf16-inside]`），以及依 video driver 選單位（`[sw-ime-unit-windows]`）。3.4.22 所有後端都給 code point（Cocoa `SDL_cocoakeyboard.m:143`、Wayland `SDL_waylandevents.c:3101`、X11 `SDL_x11keyboard.c:646`、IBus `SDL_ibus.c:256`、Fcitx `SDL_fcitx.c:192`、Windows `SDL_windowskeyboard.c:973`），這兩種換算都不再有對象。
   - **緊的面**：BMP 以外的字元（U+1F600，4 個位元組）算一個 code point，原本沒有斷言，現在有（`[sw-ime-codepoints]` 的第二條）；新增突變 `sw-ime-codepoint-as-byte`。
   - **其他判定是否繼續守**：游標與選取換成位元組（`[sw-ime-cursor-bytes]`、`[sw-ime-selection-bytes]`）、-1 表示沒給（`[sw-ime-not-given]`、`[sw-ime-length-not-given]`），都不變。
2. `sdl_window: the requests reach SDL a frame later, only when they change`
   - **守的性質**：請求在下一幀到達 SDL，SDL 都接受。
   - **緩的面**：不再送 `resizable = false` 的請求。dummy driver 本來就看不到效果（原註解寫明），3.4.22 起 SDL 還會回「不支援」。
   - **緊的面**：`[sw-request-none-refused]` 的訊息帶上 SDL 最後一次拒絕的原因。
   - **其他判定是否繼續守**：不能縮放的視窗由 `[sw-settings-not-resizable]` 守，標題與文字輸入由 `[sw-request-title]`、`[sw-request-text-input]`、`[sw-request-text-input-off]` 守，都不變。
   - 證據：`ctest-3.4.22.txt`（改之前的失敗）、本節的突變結果。

## 修前修後

全螢幕 borderless、vsync 關、內建螢幕（3584x2240），一邊移動一邊量：

| | 修前（3.4.0，`run-cur-full-move`） | 修後（3.4.22，`run-sdl3422-move`） |
|---|---|---|
| VRAM 增加 | 5 秒到 7,150 MB，撞上限被停 | 30 秒內最多 +452 MB，最後 +440 MB，平穩 |
| texture 數 | 一路往上 | 2,380 → 2,616 後不再變 |
| slow frame（>100 ms） | 使用者 12-11 的 log 有 33 條 | 1 條（開始畫面載入，修前同樣有，192 ms） |
| 程序結束 | 確認 | 確認 |

### 使用者實機試玩（3.4.22）

- 2026-12-11 03:34，`acceptance_macos.sh`（兩個 Client，全螢幕 borderless、vsync 關；log 在主 checkout `build/evidence/gyo2-pvp-game-flow/20261211-033433/`）。使用者原話：「這個沒問題了。」
- log 裡剩下的 slow frame：
  - 開始畫面與 menu 的幾條。
  - 約 1.0～1.2 秒的 5 條（room、multiplayer game）。這幾條都緊鄰兩個 Client 之間焦點切換（`window: not focused`／`focused`）。這是在全螢幕 Space 之間換來換去時的停頓，和 VRAM 累積無關，未追查。
  - 遊戲中持續移動的期間沒有 slow frame。

## 審查

- 純粹 Code Review：Opus／high（普通功能，照 12-09 的試行規則不用 Fable；審查者自己也註明不是 Fable）。範圍是 `FenceReuseTests.cpp`、`Translate.hpp`、`WindowBackend.cpp`、`SDLWindowTests.cpp`、`SDLBuildTests.cpp`（CMake 檔照規則不讀）。
  - 採用：
    - 1（resizable 請求與拒絕的路徑失去測試）：加上面那個 test case 與突變。
    - 3（`FenceReuseTests` 不是 GPUDevice 本身的順序）：定位成 SDL 行為的測試，註解改寫，不再說是 GPUDevice 的順序。
    - 4（門檻是魔術數字）：改成具名常數。
    - 5（REQUIRE 失敗會漏掉 device 與 video）：用 RAII 包起來。
  - 不採用：
    - 2（被拒的請求每幀重送）：既有的設計（`Service.hpp` 的 `AppliedRequests`，照 Bevy 的 CachedWindow `bevy_winit/src/system.rs:302`）。新測試把這個行為釘住（`[sw-request-refused-retried]`）。
    - 4 的反向斷言（第 k 幀與 k+2 幀同一個位址）：綁到 SDL 輪替的細節。
    - 6（`Translate` 的參數多）：範圍外的整理。

## 不屬於本線（列後續）

1. **D3D12 有沒有同樣的洞：沒有證實**。從原始碼讀起來，3.4.22 與上游 main 的 D3D12 後端還是 3.4.0 的結構：`SubmitAndAcquireFence` 把 fence 的唯一參照交給呼叫端，放回池子後，下一次 submit 會設回 UNSIGNALED。但 `sdl_gpu.fence_reuse` 在 Windows 的 L1（WARP）上通過，實際跑起來看不到這個洞。Vulkan 的 command buffer 自己持有參照，不受影響。
2. `D3d12UploadReach` 在 3.4.22 上可能可以拿掉（要在 Windows 上驗）。
3. macOS 的 L1 不跑 gpu 測試，Metal 上的回歸只有本機測得到。
4. `container_run.py` 的 `segment` 對所有 runner 都設 GPU 的環境，其中 `SDL_VIDEODRIVER=x11` 會讓 cpu 標籤的視窗測試基準失敗（見〈合併前完整重跑〉）。應該只把 GPU 的環境給 gpu 的測試，或者不設 `SDL_VIDEODRIVER`。交給工具線。
5. `sdl_mutations.json` 的 `sdlg-ml-not-wired` 缺 `platforms: ["darwin"]`，在 Linux 和 Windows 上都是等價突變。交給 client-flicker 線或工具線。
6. `container_run.py` 把「分到的突變全部是跳過的」那一段判成 0/0 無效。交給工具線。
