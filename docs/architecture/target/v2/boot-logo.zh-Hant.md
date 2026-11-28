# Engine 的啟動 Logo（`engine/modules/boot_logo`）

更新：2026-11-28（新頁，`v8-arch-gyo2-boot-logo`）。由來：[事前宣告](boot-logo-declaration.zh-Hant.md)修訂 1（使用者 2026-11-28 動工前核准「照建議，核准」）。**Design Invariants 的最終文字在合併前核准定**。

Owner：架構。程式：`engine/modules/boot_logo/`（`GYO::Engine::BootLogo`，target `GYO::BootLogo`，登記單位 `BootLogoModule`）。行為測試：`tests/common/boot_logo/`（ctest `boot_logo.module`）、Object_PvP 的開始畫面（`tests/object_fps_pvp/client/ClientTests.cpp`「the start screen …」）。

## 一個例子

玩家雙擊 Object_PvP：視窗一開，第一幀就是黑底中間的 GYO Logo，下面一行「GYO ENGINE」，高度是畫面短邊的 30%。Logo 下面，開始畫面在別的執行緒讀遊戲資料，讀的期間 `Hold()` 讓 Logo 停著；讀好之後 `Release()`。Logo 已經停滿最短 2 秒，就用 0.5 秒淡出，主菜單透出來。另一位作者什麼都沒設定：他的產品帶了 `render_world`，所以也帶了 `boot_logo`，視窗一開也是同一個 Logo，2 秒後淡出。第三位作者在產品選項寫 `BootLogoOptions{.image = "branding/studio.png", .background = {20, 30, 60, 255}}`，看到的是他的圖和深藍底色。第四位寫 `.enabled = false`，或在建置時 `DISABLE_MODULES boot_logo`，視窗一開就是他的第一個畫面。

## 1. 位置與依賴

```text
GYO::Render、GYO::Image、GYO::Asset（程式庫）、GYO::RenderWorld、GYO::WorldTime ◄── GYO::BootLogo
```

- `library_only=no`、`default=follow`：產品帶了它依賴的進 World 的 Module（`render_world`、`world_time`）就預設帶（O-6；照 Bevy `DefaultPlugins` 用 feature 決定帶哪些，`crates/bevy_internal/src/default_plugins.rs:43`）。產品用 `DISABLE_MODULES boot_logo` 拿掉。
- 進「畫圖的 World」（`render_world` 的 World）。World 的 `units` 是空的就自動進；列了名單的要列 `boot_logo`（同 `window`、`input`）。
- 相機的 `CameraTargetSizes`、`world_asset` 的 `AssetOptions` 只用到型別，經 `render` 的 PUBLIC 依賴取得。
- 不碰 Kernel、`sdl_window`、`sdl_gpu`、`ui`、`world_ui`。

## 2. 用法與後果

- **選項 `BootLogoOptions`**（產品選項，`Configure` 讀；沒給就是預設）：`enabled`（預設 true）、`image`（作者的 PNG，content root 底下的路徑；空＝Engine 的 Logo）、`background`（預設黑）、`seconds`（最短時間，預設 2.0）。
- **大小**：圖保持比例、置中，高度是主目標短邊的 `kHeightOfShortSide`（0.3），太寬時縮到和目標一樣寬。不開放調整（使用者：「用Unity Logo一樣的size，不要太大」）。
- **淡出**：`kFadeSeconds`（0.5，Unity 啟動畫面的淡出時間），不淡入。
- **時間**：從畫圖的 World 第一次跑 frame schedule 算起，用那個 World 的 `RealTime`（所以畫圖的 World 要有 `world_time`）。最短時間到、作者沒有 `Hold`，才開始淡出。
- **狀態 `BootLogoStatus`**（Product 的共用處，O-15）：`Hold()`、`Release()`、`Held()`、`Phase()`、`Showing()`（不透明或淡出中）、`Finished()`（淡完，或 `Off`）。一條執行緒（Product 的）。替換 World 不會重來。
- **`Off`**：`enabled` 是 false，或帶了卻沒有任何畫圖的 World 有它（名單沒列）。等 `Finished()` 的產品不會等一個沒人畫的 Logo。
- **畫法**：`kBootLogoStage`（插在 `render_world` 的 `kSubmitStage` 之前）裡，在 `RenderCommands` 最後補一個 2D pass：先畫整個主目標的底色方塊，再貼圖。圖用 `RenderTextures` 從 CPU 像素建，淡完放掉。主目標的大小還不知道時只畫底色（view 是單位正方形）。
- **主目標的大小**：相機的 `CameraTargetSizes` 的目標 0（`window_camera` 從視窗寫）。畫圖的 World 有 `extractFrom` 時在 extract schedule 從來源 World 讀；沒有時從自己讀（這時 World 要有 `camera`）。
- **作者的圖讀不到**：啟動錯誤（`Configure` 回報），`Product::Build` 失敗。BL-E1：路徑不是 content path，或產品沒給 content root。BL-E2：檔案讀不到。BL-E3：不是 image Module 解得開的 PNG。Engine 不拿自己的圖代替（§1.9）。
- **輸入不會被擋**：Logo 蓋著時，作者的 World 照樣收得到按鍵。要不要擋是作者的事（Object_PvP 的開始畫面不讀輸入，見第 4 節）。

## 3. Design Invariants

- **BL-1 預設與作者的選擇。** 產品不設定時，帶了 `render_world` 就帶 `boot_logo`，顯示 Engine 的 Logo。作者可以換圖、換底色、改最短時間、用選項關掉、用 `DISABLE_MODULES` 拿掉。沒有強制顯示的守衛。
- **BL-2 畫在最上層。** Logo 的 pass 是那一幀 `RenderCommands` 的最後一個，蓋住整個主目標。
- **BL-3 收起的條件。** 不透明，直到從第一幀起過了最短時間、而且作者沒有 `Hold`；之後 0.5 秒線性淡出；淡完不再畫、放掉貼圖。Engine 不判斷作者載完了沒（只認 `Hold`／`Release`）。
- **BL-4 一個 Product 一次。** 狀態在 Product 的共用處，替換 World 不會再顯示。沒有畫圖的 World 有它時是 `Off`（`Finished()`）。
- **BL-5 讀不到是錯誤。** 作者的圖讀不到是啟動錯誤（BL-E1～BL-E3），說明發生了什麼，不換成 Engine 的圖。
- **BL-6 Engine 的圖在程式裡。** Engine 的 Logo 在建置時嵌進程式，不依賴作者的 content root 和 catalog。

守衛：`boot_logo.module`（`tests/common/boot_logo/BootLogoTests.cpp`，標籤 `[bl-…]`）、`cmake.UnitRegistry`（`default=follow`）、Object_PvP 的開始畫面（`[pvp-splash-…]`）。

## 4. Object_PvP 的開始畫面

`Splash` 場景不放文件，只在 Logo 下面讀遊戲資料（`ClientContent::load`，在 compute 執行緒）。讀的期間 `Hold`；讀好填進 `ClientContent`、`Release`；Logo `Finished()` 之後才換到 `ClientStart::afterSplash`（主菜單，或 `--connect` 的遊戲）。讀不到：`FrameNotes::content` 記原因、關窗，程式記錯誤後結束（和以前開窗前讀不到一樣結束）。開始畫面不讀輸入，所以 Logo 期間的按鍵不會點到菜單。

## 5. 範圍的界限

- 不做（有人點名再加）：按鍵跳過、淡入、調大小與淡出秒數、多張 Logo 依序播、其他縮放方式、Unity 的 Dolly 動畫、直接收 CPU 像素當作者的圖。
- 一個 Product 只有一個畫圖的 World 有 `boot_logo`。兩個畫圖的 World 都列時，每幀推進兩次（淡出快一倍）。現在沒有這種產品。

## 6. Replacement Criteria

- 有產品要在開窗之前就顯示 Logo（例：GPU 還沒好、要先顯示），或要在 Logo 期間顯示進度：重新判斷放哪一層（例：runner 的一段）。
- 有兩個以上畫圖的 World 都要顯示 Logo 的產品：時間改成照 Product 一份算（現在是每個有它的 World 每幀推進）。
- 作者點名要按鍵跳過、淡入、多張 Logo：在 `BootLogoOptions` 加欄位（加欄位不破壞相容）。
