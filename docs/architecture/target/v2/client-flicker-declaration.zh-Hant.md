<!-- batch: v2-client-flicker -->
# Client 全螢幕閃爍：事前宣告（`v8-arch-gyo2-client-flicker`）

任務卡「Client 畫面閃爍（含副螢幕）」，2026-12-05。**狀態：修訂 1，等待動工前核准。**
- 修訂 1：照使用者的決定（`v8-arch-gyo2-client-flicker-fix-in-adapter`）改寫。位置從 `engine/core/os` 改成 sdl_gpu 的 adapter，不 patch SDL。
- 行號以本分支 5efcf285a 為準（已合併 gyo2，含 #442）。

---

## 0. 前提與結論

### 0.1 已定的前提（本宣告不推翻）

| 前提 | 出處 |
|---|---|
| 修正方向是 A＋B，先做 B 的實驗；A（遲到的幀）另外一批 | 使用者 2026-12-05：「A＋B，先做 B 的實驗」 |
| 先查新版 SDL 有沒有現成的做法；沒有就**不 patch SDL**，在 sdl_gpu 的 adapter 裡用 SDL 的公開 API 拿到 `CAMetalLayer`，自己設定；可以加一支只在 macOS 編譯的檔案。`engine/core/os` 不改，也不搬成 Module | 使用者經 side chat：「選 B，先查新版 SDL 有沒有現成的。os層既然內化了，就不要改了。但是需要放到adapter裡面，不要和sdl自己的代碼混在一起。」「可以，照這樣轉過去」；HANDOFF `v8-arch-gyo2-client-flicker-fix-in-adapter` |
| 外部組件的型別與呼叫只出現在它的 adapter 裡 | AGENTS §1-4 |
| §1-5（平台相關的只放 OS 層）的字面要改清楚：OS 的服務放 OS 層；圖形或音訊這類 Platform API 放在接它的 adapter 裡。本卡不改 AGENTS | HANDOFF 的後續項目（風紀委員） |

### 0.2 結論

- 上游 SDL 沒有現成的 hint 或 property 能讓 Metal 圖層變成非 opaque（第 2 節）。
- 但 SDL 3.4.0 已經公開「找到 Metal 視圖」需要的兩個 property。
- 所以在 sdl_gpu 的 adapter 加一個只在 macOS 編譯的 `.mm`：
  - 窗交給 GPU（`SDL_ClaimWindowForGPUDevice`）之後，用 `SDL_PROP_WINDOW_COCOA_WINDOW_POINTER` 拿到 NSWindow；
  - 用 `SDL_PROP_WINDOW_COCOA_METAL_VIEW_TAG_NUMBER` 拿到 Metal 視圖的 tag，再用 AppKit 的 `viewWithTag:` 找到視圖；
  - 把它的 `CAMetalLayer` 設成 `opaque = NO`。
- 效果：WindowServer 一律合成這個視窗，不再在 Direct 和 Composited 之間切換，所以不閃（實驗 4）。
- 其他平台編譯一支什麼都不做的檔案。SDL 的程式碼、`engine/core/os`、render 和 window 的介面、遊戲層都不動。

---

## 1. 現象與證據

| 條件（外接 LG：實體 3840×2160，HDMI，AMD 5500M） | 閃爍 |
|---|---|
| 縮放成「看起來像 2560×1440」（畫 5120×2880），全螢幕 | 頻繁 |
| 同上，視窗模式 | 不閃 |
| 內建 Retina（剛好 2 倍），全螢幕或視窗 | 不閃 |
| LG 改成「看起來像 1920×1080」（剛好 2 倍），全螢幕 | 不閃 |
| Chrome 在 LG 全螢幕播 YouTube | 不閃 |
| 全螢幕，VSync 關 | 還是閃 |

- Metal HUD（`MTL_HUD_ENABLED=1`）的 `Composited` 在閃的時候一直變。
- 切換的時刻和 frame interval 的尖峰（遲到的幀）一致。
- GPU 每幀 4～6 ms，所以遲到發生在 CPU 端。

實驗（暫時探測，沒有 commit；log 在主 checkout 的 `build/evidence/gyo2-client-flicker/*-{1..5}-*`）：

| 實驗 | 做法 | 結果 |
|---|---|---|
| 1 | 對照組 | 頻繁閃 |
| 2 | 不用高像素密度（畫 2560×1440） | 偶爾閃 |
| 3 | 獨佔全螢幕 1920×1080 | 偶爾閃；切到別的畫面時遊戲被最小化，螢幕反覆換解析度，**不可用** |
| 4 | `CAMetalLayer.opaque = NO` | **不閃**（兩台螢幕都試過）；遲到的幀還在，但看不出來 |
| 5 | `SDL_WINDOW_TRANSPARENT` | **不可行**：`SDL_ClaimWindowForGPUDevice` 拒絕透明視窗（`src/gpu/SDL_gpu.c:3182-3183`） |

機制：
- 幀遲到時，WindowServer 從 Direct 退到 Composited，趕上後又回到 Direct。
- 非整數倍縮放時，Direct（由螢幕輸出硬體縮小）和 Composited（由合成器縮小）看起來不同，所以每次切換都看得見。

## 2. 上游 SDL 有沒有現成的做法

查的版本：上游 main `d4593c2c1f`（2026-12-05）、最新的 release-3.4.22（2026-12-01）、我們用的 3.4.0。

| 查的東西 | 結果 | 出處 |
|---|---|---|
| 讓 Metal 圖層非 opaque 的 hint 或 property | **沒有**。opaque 只由 `SDL_WINDOW_TRANSPARENT` 決定 | main 與 3.4.0 的 `src/video/cocoa/SDL_cocoametalview.m:143` |
| `SDL_WINDOW_TRANSPARENT` | SDL_GPU 拒絕 | 3.4.0 `src/gpu/SDL_gpu.c:3182-3183`；main `:3288-3289` |
| SDL_GPU 公開圖層或視圖的 property | 沒有。只有建立裝置用的 Metal 選項 | main `include/SDL3/SDL_gpu.h:2459-2467` |
| 找到 Metal 視圖的公開 property | **有**（3.4.0 就有）：`SDL_PROP_WINDOW_COCOA_WINDOW_POINTER`、`SDL_PROP_WINDOW_COCOA_METAL_VIEW_TAG_NUMBER`（文件寫「the NSInteger tag associated with metal views on the window」） | 3.4.0 `include/SDL3/SDL_video.h:1553-1556,1645`；設定處 `SDL_cocoawindow.m:2403` |
| SDL_GPU 的 Metal 圖層從哪裡來 | `SDL_Metal_CreateView` 建立的視圖，帶上述 tag | 3.4.0 `src/gpu/metal/SDL_gpu_metal.m:3657,3666`；`SDL_cocoametalview.m:108-111` |
| 上游的 issue | 用 “metal layer opaque”、“CAMetalLayer opaque”、“direct to display” 搜尋，沒有相關討論 | GitHub `libsdl-org/SDL` 的 issue 搜尋 |

結論：照決定 (3)，不 patch SDL，在 adapter 裡用上面兩個公開的 property 處理。

## 3. 別家

| 實作 | 做法 | 出處 |
|---|---|---|
| Godot | 在 Metal 驅動裡（圖形後端，不是 OS 層）設定 `CAMetalLayer` 的 opaque | `drivers/metal/rendering_context_driver_metal.cpp:161,302` |
| Bevy／wgpu | 視窗的 `composite_alpha_mode`（作者選，預設 Opaque），由 wgpu 的 Metal 後端設定圖層 | `bevy_window/src/window.rs:191,1309`；`bevy_render/src/view/window/mod.rs:831-835` |

兩家都由**圖形後端**設定圖層，和本宣告把它放在 sdl_gpu 的 adapter 一致。

不照 Bevy 開作者選項的理由：SDL_GPU 在 Windows 和 Linux 沒有對應的設定，這個選項只會在 macOS 生效。要讓作者改回 Direct 時再加（第 7 節 Q1）。

## 4. 設計

### 4.1 檔案

| 檔案 | 內容 |
|---|---|
| `plugins/sdl_gpu/src/adapters/sdl/MetalLayer.hpp` | 宣告 `bool KeepComposited(SDL_Window* window);`（名字見 Q2） |
| `plugins/sdl_gpu/src/adapters/sdl/MetalLayer.mm` | 只在 Apple 上編譯。用上面兩個 property 和 `[[nswindow contentView] viewWithTag:tag]` 找到視圖，確認它的 layer 是 `CAMetalLayer` 才設定 `opaque = NO`，然後回傳 `true`。找不到時回傳 `false` |
| `plugins/sdl_gpu/src/adapters/sdl/MetalLayerNone.cpp` | 其他平台編譯，一律回傳 `false` |
| `plugins/sdl_gpu/CMakeLists.txt` | 用 `if(APPLE)` 選一支檔案；Apple 時為 `.mm` 開 `OBJCXX`，連結 `-framework AppKit -framework QuartzCore` |

- 兩支檔案都不寫 `#if`（守衛 R2）。平台的選擇只在 CMake。
- `<AppKit/AppKit.h>`、`<QuartzCore/CAMetalLayer.h>` 只出現在 `.mm`。它們是 SDL 這個 adapter 對接的平台 API（AGENTS §1-4）。
- `os_boundary_guard` 的 OS 標頭清單沒有 AppKit 和 QuartzCore，所以守衛不需要改。但 `os.md` Design Invariant 1 的字面（「OS 的知識只放在 engine/core/os」）會和這次的做法不一致，要等 §1-5 一起改寫（第 0.1 節，風紀委員）。本卡不改 `os.md`，在 PR 裡寫明這一點。

### 4.2 呼叫

- `GPUDevice.cpp`：在 `SDL_ClaimWindowForGPUDevice` 成功之後（約 `:2117`）呼叫 `KeepComposited(sdlWindow)` 一次。
  - 這時 SDL_GPU 剛建立 Metal 視圖（`SDL_gpu_metal.m:3657`）。
  - 實驗 4 證實，之後切換全螢幕或視窗，SDL 都不會把 opaque 改回去。
- 回傳值記在 `State` 裡，啟動 log 的「drawing on the metal GPU driver」那一行一起報（例如 `, always composited`）。`false` 不當錯誤：其他平台本來就沒有這件事要做。

### 4.3 alpha 與背景

- 圖層變成非 opaque 之後，alpha 小於 1 的像素會和後面的視圖合成。
- 後面是 SDL 的 content view，它的 layer 背景是黑色（`SDL_cocoawindow.m:2180-2182`），NSWindow 本身不透明。
- 2D pass 的 alpha 混合是 `ONE / ONE_MINUS_SRC_ALPHA`（`GPUDevice.cpp:543-544`）。主目標沒有清除色時，清成透明黑（`:1369-1383`）。
- 系統合成器把畫面當作 premultiplied：顯示的顏色＝rgb＋(1−a)×黑＝rgb。沒畫到的地方 alpha 是 0，混上黑色仍然是黑色。所以看起來和現在一樣；實驗 4 也沒有異常。

### 4.4 代價

- macOS 上，視窗**全螢幕時**也一律由系統合成，失去 Direct 的低延遲（最多約 1 幀）和一點省電。
- 視窗模式本來就一直是 Composited，所以不受影響。
- Windows 和 Linux 完全不變。

## 5. 測試與守衛

- **adapter 測試**：`plugins/sdl_gpu/tests/adapters/sdl/MetalLayerTests.mm`，只在 Apple 上編譯。不需要 GPU 裝置，所以 macOS 的 L1（cpu 標籤）也會跑。
  - 用 `SDL_WINDOW_METAL | SDL_WINDOW_HIDDEN` 建一個視窗，再用 `SDL_Metal_CreateView` 建 Metal 視圖（和 SDL_GPU 同一條路），呼叫之後，`SDL_Metal_GetLayer` 拿到的圖層 `opaque == NO`，回傳 `true`。
  - 沒有 Metal 視圖的視窗，回傳 `false`，不會碰其他視圖。
  - 標籤和現有的 sdl 視窗測試一樣；實作時對照現有 sdl_window 測試能不能在 CI 開隱藏視窗再定。
- **其他平台**：`MetalLayerNone` 回傳 `false`。
- **GPUDevice**：只確認接線（每層只測自己的；用到下層只確認接線）。CI 驗不到閃爍，用下面的實機驗收當證據。
- **突變**（D184，只跑相關的）：
  - 不設 opaque；
  - 一律回傳 `true`；
  - 用 content view 自己的 layer，不用 `viewWithTag:` 找到的視圖。
- **實機驗收**（照 AGENTS §2.5）：
  - LG 縮放成 2560×1440、全螢幕、開 HUD：修正前 `Composited` 會一直變、會閃；修正後不再變、不閃；
  - 內建螢幕也看一次；
  - 修正前後的 log 和截圖放 `build/evidence/gyo2-client-flicker/`。

## 6. 不做

- **A**（CPU 端偶爾超過 16.7 ms 的幀）：另外一批，先建檢測（逐幀分段計時）再修。
- 給作者「允許 Direct」的選項（Q1）。
- Windows 和 Linux 的對應機制：沒有觀察到問題。
- 改 AGENTS §1-5 和 `os.md` Design Invariant 1 的字面：交給風紀委員。
- patch SDL、獨佔全螢幕、`SDL_WINDOW_TRANSPARENT`。

## 7. 分批

一批，上段（觸及 adapter 的平台對接，以及 macOS 的呈現行為）。

| 角色 | 模型／檔位 |
|---|---|
| 實作 | 本卡，Opus／high |
| 純粹 Code Review | Fable／high |

- 步驟：宣告核准 → 拿掉暫時探測 → 實作與測試 → 實機驗收（你看 HUD）→ 純粹 Code Review → dev_log → PR 轉成 ready → L1 三平台。
- 估時 3～5 小時，含 L1。

## 8. 要使用者決定的

| 編號 | 問題 | 選項 | 建議 |
|---|---|---|---|
| Q1 | 要不要現在就給作者「允許 Direct」的選項 | (a) 不給，一律合成／(b) 給，預設一律合成 | (a)。目前沒有 Feature 需要 Direct，而且這個選項只有 macOS 會生效 |
| Q2 | 函式名字 | (a) `KeepComposited`／(b) `DisableDirectToDisplay` | (a)。說的是要的結果（交給系統合成），不是 Apple 的機制名稱 |
