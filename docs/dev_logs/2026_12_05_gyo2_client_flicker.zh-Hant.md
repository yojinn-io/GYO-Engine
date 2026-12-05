# 2026-12-05 Client 全螢幕閃爍（macOS、非整數倍縮放的外接螢幕）：讓 Metal 的畫面一直由系統合成

Owner：「任務卡」Client 畫面閃爍（含副螢幕）（主會話 2026-12-05 開）。分支 `claude/gyo2-client-flicker`（開向 `gyo2`，PR #444）。作者 Opus 5.5／high。宣告：[client-flicker-declaration.zh-Hant.md](../architecture/target/v2/client-flicker-declaration.zh-Hant.md) 修訂 1。

## 前提

1. 使用者 12-05 原話：「我發現一個問題，在做畫面測試的時候，畫面會高屏閃爍。……正式遊戲裡面。我放到副屏幕，也會閃爍。」「在外接的副屏幕上，開全屏會閃，但是窗口不會。在Mac自己的屏幕上，都不會。」「改成1920*1080 就不閃了。」
2. 修法的位置（使用者經 side chat）：「選 B，先查新版 SDL 有沒有現成的。os層既然內化了，就不要改了。但是需要放到adapter裡面，不要和sdl自己的代碼混在一起。」「我不想把補丁和SDL的代碼混在一起，你有什麼意見？」「可以，照這樣轉過去」。
3. 宣告修訂 1 動工前核准：「核准，Q1 a、Q2 a」（Q1：不加「允許 Direct」的選項，一律合成；Q2：函式名 `KeepComposited`）。

## 原因（實機證據）

- 機器：Intel MacBook（AMD 5500M），外接 LG 4K（HDMI），縮放「看起來像 2560×1440」（畫 5120×2880、實體 3840×2160）。log 在主 checkout 的 `build/evidence/gyo2-client-flicker/20261205-*`。
- `MTL_HUD_ENABLED=1` 的 HUD：閃的時候 `Composited` 一直變，也就是 WindowServer 在 Direct-to-display 和 Composited 之間來回切換；切換和 frame interval 的尖峰（遲到的幀）同時出現。GPU 每幀約 4.7 ms，遲到在 CPU 端。
- 非整數倍的縮放下，Direct（螢幕輸出硬體縮小）和 Composited（合成器縮小）的畫面不同，所以每次切換都看得到；剛好 2 倍的模式（內建 Retina、LG 的 1920×1080）看不出來。視窗模式一直是合成，不閃。
- 實驗（暫時探測，沒有 commit）：

| 實驗 | 做法 | 結果 |
|---|---|---|
| 1 | 不改（對照） | 頻繁閃 |
| 2 | 不用 HiDPI（畫 2560×1440） | 偶爾閃 |
| 3 | 獨佔全螢幕 1920×1080 | 偶爾閃；切到別的畫面時最小化、反覆換解析度，不可用 |
| 4 | `CAMetalLayer.opaque = NO` | 不閃（兩個螢幕都試過）。使用者：「這個好很多了，沒在閃」 |
| 5 | `SDL_WINDOW_TRANSPARENT` | Client 啟動失敗：SDL_GPU 拒絕透明視窗（`SDL_gpu.c:3182-3183`） |

## 修法

- `plugins/sdl_gpu/src/adapters/sdl/MetalLayer.hpp`：`bool KeepComposited(SDL_Window* window)`。
  - Apple 平台實作是 `MetalLayer.mm`：經 SDL 的公開屬性 `SDL_PROP_WINDOW_COCOA_WINDOW_POINTER`、`SDL_PROP_WINDOW_COCOA_METAL_VIEW_TAG_NUMBER` 拿到 NSWindow 與 Metal view 的 tag，再用 `viewWithTag:` 找到 SDL_GPU 建的 view。它的 layer 是 `CAMetalLayer` 時設 `opaque = NO`，回 true；找不到回 false。
  - 其他平台是 `MetalLayerNone.cpp`，一律回 false。
  - 平台由 CMake 選檔，原始碼裡沒有 `#if`（os 守衛 R2）。
- `GPUDevice.cpp`：在 `SDL_ClaimWindowForGPUDevice` 成功後呼叫一次，結果記在 `State::alwaysComposited`。
  - 結果經 `GPUDevice::AlwaysComposited()` 與 `SDLGPUStatus::AlwaysComposited()` 傳出。
  - Client 的啟動 log 接在 driver 那一行後面：`drawing on the metal GPU driver, always composited`。
- CMake 有兩處：
  - 頂層 `CMakeLists.txt` 在 Apple 上 `enable_language(OBJCXX)`。只在子目錄開啟時，產生器缺少 `CMAKE_OBJCXX_COMPILE_OBJECT`，generate 會失敗。
  - `plugins/sdl_gpu/CMakeLists.txt` 選檔，`.mm` 加 `-fobjc-arc`，連結 `-framework AppKit -framework QuartzCore`。
- alpha：主目標沒有清除色時清成透明黑，2D 的混合是 premultiplied（`GPUDevice.cpp` 的 `StartColour`）。NSWindow 本身不透明，SDL 的 content view 底是黑的。所以合成後的畫面和原本一樣（宣告第 4.3 節）。
- 文件：`sdl.zh-Hant.md` 第 7 節加「macOS 的合成」。〈SDL patches〉補一句借原始碼時的用法，是主會話轉交的。

## 測試與突變

- `sdl_gpu.metal_layer`（label `cpu`，adapter 測試 `plugins/sdl_gpu/tests/adapters/sdl/`，執行檔 `gyo_sdl_gpu_adapter_tests`）：
  - Apple：在隱藏的 Cocoa 視窗上建 Metal view（`SDL_Metal_CreateView`，和 `SDL_ClaimWindowForGPUDevice` 的做法一樣）。先確認 SDL 建的 layer 是 opaque；呼叫後回 true、layer 不再 opaque。沒有 Metal view 的視窗回 false。
  - 其他平台：dummy video driver 的視窗回 false。
- 本機 Intel Mac：sdl_gpu 的 cpu 測試 10 項全過；metal_layer 3 個 test case、11 個斷言全過。
- 突變（`sdl_mutations.json` 的 `sdlg-ml-*`，platforms darwin）3/3 killed：
  - `sdlg-ml-opaque-kept`：不設 opaque。
  - `sdlg-ml-always-true`：沒有 view 也回 true。
  - `sdlg-ml-content-view`：用 content view 自己的 layer。
- `os_boundary_guard.py` 通過。
- GPUDevice 的呼叫只檢查接線（啟動 log），沒有另寫測試。

## 實機驗收

- 修正版的 Client（不帶任何探測開關），LG 縮放「看起來像 2560×1440」。啟動 log 第 4 行：`drawing on the metal GPU driver, always composited`。log 在主 checkout 的 `build/evidence/gyo2-client-flicker/20261205-161720-6-fixed/`。
- 使用者原話：「其實還有一些閃爍，但是目前是可以接受的，先這樣。如果後續有問題在說。」
- 剩下的閃爍沒有量，原因未確認。合成模式已經不再切換，剩下的閃爍可能和遲到的幀（A）有關。之後要追查的話，先建逐幀的檢測。

## 不做

- A：CPU 端的遲到幀（另一批；先建逐幀的檢測）。
- 「允許 Direct」的選項（Q1 a）、Windows／Linux、SDL 補丁、獨佔全螢幕、`SDL_WINDOW_TRANSPARENT`。
- AGENTS §1-5 的字面與 os.md DI 1 的字面：交風紀委員。
