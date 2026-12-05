# Client 全螢幕閃爍：事前宣告（`v8-arch-gyo2-client-flicker`）

任務卡「Client 畫面閃爍（含副螢幕）」，2026-12-05。**狀態：等待動工前核准。**
行號以 `gyo2` 2304cf2c6 為準。

---

## 0. 前提與結論

### 0.1 已定的前提（本宣告不推翻）

| 前提 | 出處 |
|---|---|
| 修正方向選 A＋B，先做 B 的實驗 | 使用者 2026-12-05：「A＋B，先做 B 的實驗」 |
| 放在 OS 層 | 使用者 2026-12-05：「是下沈到os層嗎？」「就是放在os module裡」 |
| 跟 Platform 有關的只放在 OS 層；外部組件只出現在 adapter；錯誤用 `Result` 回報 | AGENTS §1-4、§1-5、§1-9；`docs/architecture/os.md` Design Invariant 1、6、10 |
| OS 層不認得 SDL（R5） | `os.md` Design Invariant 3 |

### 0.2 結論

- 在 OS 層加一個請求：「這個原生視窗裡的 Metal 圖層一律交給系統合成」。
  - macOS：把視窗中每一個 `CAMetalLayer` 設成 `opaque = NO`，WindowServer 就不再切換 Direct 和 Composited。
  - 其他 OS：不呼叫任何 API，回報「沒有套用」。
- sdl_gpu 的 adapter 在 `SDL_ClaimWindowForGPUDevice` 之後呼叫它一次，傳入 SDL 給的原生視窗指標。
- 遊戲層、render 和 window 的介面都不變。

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

實驗（暫時探測，沒有 commit；log 在主 checkout 的 `build/evidence/gyo2-client-flicker/*-{1..4}-*`）：

| 實驗 | 做法 | 結果 |
|---|---|---|
| 1 | 對照組 | 頻繁閃 |
| 2 | 不用高像素密度（畫 2560×1440） | 偶爾閃 |
| 3 | 獨佔全螢幕 1920×1080 | 偶爾閃；切到別的畫面時遊戲被最小化，螢幕反覆換解析度，**不可用** |
| 4 | `CAMetalLayer.opaque = NO` | **不閃**（兩台螢幕都試過）；遲到的幀還在，但看不出來 |

機制：
- 幀遲到時，WindowServer 從 Direct 退到 Composited，趕上後又回到 Direct。
- 非整數倍縮放時，Direct（由螢幕輸出硬體縮小）和 Composited（由合成器縮小）看起來不同，所以每次切換都看得見。

## 2. 別家

| 實作 | 做法 | 出處 |
|---|---|---|
| Bevy／wgpu | 視窗的 `composite_alpha_mode`，由作者選，預設 Opaque；非 Opaque 時 Metal 圖層不是 opaque | `bevy_window/src/window.rs:191`、enum `:1309`；`bevy_render/src/view/window/mod.rs:831-835` |
| SDL 3.4.0 | 只能在建立視窗時加 `SDL_WINDOW_TRANSPARENT`，連 NSWindow 一起變透明 | `src/video/cocoa/SDL_cocoametalview.m:143`；`SDL_cocoawindow.m:2156-2182` |
| Godot | 依「是否允許分層」設定 opaque；沒有專門避開 Direct 的設定 | `drivers/metal/rendering_context_driver_metal.cpp:161`；`platform/macos/display_server_macos.mm:346,367` |

為什麼不照 Bevy 開一個作者選項：
- SDL_GPU 在 Windows 和 Linux 沒有對應的設定，這個選項只有 macOS 會生效。
- 這屬於平台適配，照 AGENTS §1-5 放在 OS 層（使用者已定）。

## 3. 設計

### 3.1 OS 層

新增標頭 `engine/core/os/include/engine/os/Compositor.hpp`，名字見 Q1：

```cpp
namespace GYO::Engine::OS::Compositor {
// Asks the system compositor to always composite the Metal content of a native window
// (macOS: every CAMetalLayer under the NSWindow's content view gets opaque = NO, so the
// window server never switches it to direct-to-display). `nativeWindow` is the platform's
// window object (an NSWindow* on macOS), opaque here. Returns true when it was applied,
// false when the OS has nothing to apply it to: another OS, a null pointer, no Metal layer.
[[nodiscard]] bool AlwaysComposite(void* nativeWindow);
}
```

- 回傳 `bool`，不回傳 `Result`：照 Design Invariant 6，「只回報有沒有套用」的請求用 `bool`。沒有套用是一種結果，不是失敗（Invariant 10）。
- 不認得 SDL：只認 Cocoa 的視窗與圖層（找 content view 底下所有的 `CAMetalLayer`），不假設 SDL 的視圖結構。
- 實作：
  - macOS：`src/sys/macos/Compositor.mm`（Objective-C++），連結 `QuartzCore` 與 `AppKit`。照 Invariant 3，系統 framework 可以連結。
  - Windows 與 Linux：`src/sys/Compositor.cpp` 回傳 `false`。
- 公開標頭只用 `void*`，不出現任何原生型別（Invariant 4）。
- 要不要在主執行緒呼叫：AppKit 要求在主執行緒；sdl_gpu 本來就有 `RequireMainThread()`。文件寫明「呼叫者在主執行緒」。

### 3.2 sdl_gpu adapter

- `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp:2117` 附近，`SDL_ClaimWindowForGPUDevice` 成功之後：
  - 用 `SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr)` 取指標；在其他平台這個值是 null。
  - 再呼叫 `OS::Compositor::AlwaysComposite(...)`。
  - 不寫 `#if`（R2）。
- 回傳值記在 sdl_gpu 已有的診斷裡（例如啟動時的 log 一行），不當錯誤處理。
- `plugins/sdl_gpu/CMakeLists.txt` 加 `PRIVATE GYO::OS`（sdl_window 已經這樣連結）。

### 3.3 alpha 與背景

- 圖層不是 opaque 之後，alpha 小於 1 的像素會和後面混色。
- 後面是 SDL 的 content view，它的 layer 背景是黑色（`SDL_cocoawindow.m:2180-2182`，NSWindow 不透明）。
- 系統合成器把畫面當作 premultiplied 處理：顯示的顏色＝rgb＋(1−a)×黑色＝rgb。所以跟原本 opaque 時一樣。實驗 4 也沒看到異常。
- 動工時再核對一次：主目標第一個 pass 用透明黑清除（`GPUDevice.cpp:1369-1383`），沒畫到的地方 alpha 是 0，混上黑色仍然是黑色。

## 4. 測試與守衛

- **OS 層測試**：`tests/common/os/CompositorTests.mm`，只在 macOS 跑；這個目錄可以依 OS 斷言。
  - 建一個不顯示的 NSWindow，content view 底下放兩個 `CAMetalLayer` 的視圖（一個在更深的子視圖裡）。
  - 呼叫之後，兩個圖層都是 `opaque == NO`，回傳 `true`。
  - 沒有 Metal 圖層的視窗，以及 null，都回傳 `false`。
- **其他 OS 的測試**：一定回傳 `false`。
- **sdl_gpu**：只確認接線（照「每層只測自己的，用到下層只確認接線」）。CI 驗不到閃爍，用下面的實機驗收當證據。
- **守衛**：os_boundary_guard 不需要改，新檔在 `engine/core/os/src` 底下。CMake 的 Apple 連結檢查要把 `QuartzCore`、`AppKit` 加進 Invariant 3 的允許清單，文件同步改。
- **突變**（D184，只跑相關的）：
  - macOS 不設定 opaque；
  - 只設第一層子視圖；
  - 永遠回傳 `true`。
- **實機驗收**：
  - LG 縮放成 2560×1440、全螢幕、開 HUD：`Composited` 不再變、不閃；
  - 內建螢幕也看一次；
  - 修正前後的 log 和截圖放 `build/evidence/gyo2-client-flicker/`。

## 5. 不做

- **A**（CPU 端偶爾超過 16.7 ms 的幀）：另外一批，先建檢測（逐幀分段計時）再修。它不會再造成閃爍，但會造成卡頓。
- 不給作者開「允許 Direct」的選項：要用時再加（見 Q2）。
- Windows 和 Linux 的對應機制：沒有觀察到問題。
- 獨佔全螢幕：實驗 3 不可用。

## 6. 分批

一批，上段（觸及 OS 層的公開介面）。

| 角色 | 模型／檔位 |
|---|---|
| 實作 | 本卡，Opus／high |
| 純粹 Code Review | Fable／high |

- 步驟：宣告核准 → 實作與測試 → 實機驗收 → 純粹 Code Review → dev_log → PR（目標 `gyo2`）→ L1 三平台。
- 估時 4～6 小時，含 L1。

## 7. 要使用者決定的

| 編號 | 問題 | 選項 | 建議 |
|---|---|---|---|
| Q1 | 名字 | (a) `OS::Compositor::AlwaysComposite`／(b) `OS::Window::KeepComposited` | (a)。OS 層沒有視窗的概念，「合成器」才是這裡講的東西 |
| Q2 | 套用的範圍 | (a) 一律套用（視窗模式本來就是 Composited，只有全螢幕的行為會變）／(b) 只在非整數倍縮放的螢幕套用 | (a)。(b) 要追蹤螢幕和縮放的變化，而 Direct 的好處（少一點延遲和耗電）還沒有任何 Feature 需要 |
