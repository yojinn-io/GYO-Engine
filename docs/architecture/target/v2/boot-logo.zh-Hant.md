# Engine 的啟動 Logo（`engine/modules/boot_logo`）

更新：2026-12-05（BL-5 改寫：作者的圖讀不到改成告知、只畫背景，`v8-arch-gyo2-boot-logo-unreadable`，#433 寫死必填的修正 B4；**BL-5 的最終文字在合併前核准**）；2026-11-29（最長等 30 秒，`v8-arch-gyo2-boot-logo-max-wait`；使用者：「現在就加上。最長30秒」）；2026-11-28（新頁，`v8-arch-gyo2-boot-logo`）。由來：事前宣告（冷庫 `docs/architecture/target/v2/boot-logo-declaration.zh-Hant.md`）修訂 1（使用者 2026-11-28 動工前核准「照建議，核准」）與修訂 2（Logo 顯示的階段還沒進入正式遊戲，使用者選 A：「就選 A，開始」）。**Design Invariants 的最終文字在合併前核准定**。

Owner：架構。程式：`engine/modules/boot_logo/`（`GYO::Engine::BootLogo`，target `GYO::BootLogo`，登記單位 `BootLogoModule`）。行為測試：`tests/common/boot_logo/`（ctest `boot_logo.module`）、Object_PvP 的開始畫面（`tests/object_fps_pvp/client/ClientTests.cpp`「the start screen …」）。

## 一個例子

玩家雙擊 Object_PvP：視窗一開，第一幀就是黑底中間的 GYO Logo，下面一行「GYO ENGINE」，高度是畫面短邊的 30%。Logo 顯示的這段還沒進入正式遊戲：每個 World 都是生成中，開始畫面在別的執行緒讀遊戲資料、讀的期間 `Hold()` 自己 World 的生成。讀好了、Logo 也停滿最短 2 秒，就用 0.5 秒淡出；淡完生成結束，主菜單出來。Object_Connect 什麼都沒設定：它帶了 `render_world`，所以也帶了 `boot_logo`，視窗一開也是同一個 Logo；它的選單、BGM 都掛在 `AfterGenerating`，所以 Logo 淡完才響。第三位作者在產品選項寫 `BootLogoOptions{.image = "branding/studio.png", .background = {20, 30, 60, 255}}`，看到的是他的圖和深藍底色。第四位寫 `.enabled = false`，或在建置時 `DISABLE_MODULES boot_logo`，視窗一開就是他的第一個畫面。

## 1. 位置與依賴

```text
GYO::Render、GYO::Image、GYO::Asset（程式庫）、GYO::RenderWorld、GYO::WorldTime ◄── GYO::BootLogo
```

- `library_only=no`、`default=follow`：產品帶了它依賴的進 World 的 Module（`render_world`、`world_time`）就預設帶（O-6；照 Bevy `DefaultPlugins` 用 feature 決定帶哪些，`crates/bevy_internal/src/default_plugins.rs:43`）。產品用 `DISABLE_MODULES boot_logo` 拿掉。
- 進「畫圖的 World」（`render_world` 的 World）。World 的 `units` 是空的就自動進；列了名單的要列 `boot_logo`（同 `window`、`input`）。
- 相機的 `CameraTargetSizes`、`world_asset` 的 `AssetOptions` 只用到型別，經 `render` 的 PUBLIC 依賴取得。**執行時要有 camera**：畫圖的 World 有 `extractFrom` 時，來源 World 要登記 `CameraTargetSizes`；沒有時，畫圖的 World 自己要有 `camera`。缺了是 Kernel 的啟動錯誤（`default=follow` 只看登記檔的依賴，不看這一項；把 camera 列進依賴會逼 render World 也帶 camera，所以不列）。
- 編排層的生成閘門（O-14 的 `GenerationGate`）。
- 不碰 Kernel、`sdl_window`、`sdl_gpu`、`ui`、`world_ui`。

## 2. 用法與後果

- **選項 `BootLogoOptions`**（產品選項，`Configure` 讀；沒給就是預設）：`enabled`（預設 true）、`image`（作者的 PNG，content root 底下的路徑；空＝Engine 的 Logo）、`background`（預設黑）、`seconds`（最短時間，預設 2.0）。
- **大小**：圖保持比例、置中，高度是主目標短邊的 `kHeightOfShortSide`（0.3），太寬時縮到和目標一樣寬。不開放調整（使用者：「用Unity Logo一樣的size，不要太大」）。
- **淡出**：`kFadeSeconds`（0.5，Unity 啟動畫面的淡出時間），不淡入。
- **時間**：從畫圖的 World 第一次跑 frame schedule 算起，用那個 World 的 `RealTime`（所以畫圖的 World 要有 `world_time`）。最短時間到、而且沒有 World 還在靠自己的 System 生成（載入，`GenerationGate::WorldsHolding()` 為 0），才開始淡出。等載入最多等 `kLongestWaitSeconds`（30 秒，從第一幀算）：到了就淡出、放開閘門，還在載入的 World 自己繼續生成（它的遊戲照樣等它讀完），其他 World 不再被閘門擋。作者的最短時間比 30 秒長時，照最短時間。不開放調整（使用者定 30 秒）。
- **還沒進入正式遊戲**：有畫圖的 World 加入時，`boot_logo` `Hold()` Product 的生成閘門（O-14），每個 World 因此保持生成中：作者的載入（`WhileGenerating`）照常跑，遊戲（`AfterGenerating`：選單、BGM、輸入的處理）不跑。淡完時 `Release()`，下一輪生成結束、遊戲開始。作者不用接任何 Logo 的介面：照 O-14 把載入與遊戲分開就好。
- **只顯示一次**：狀態在 Product 的共用處（只有 `boot_logo` 自己讀寫），替換 World 不會重來；淡完時放掉解碼過的圖。
- **不持有閘門的情況**：`enabled` 是 false，或帶了卻沒有任何畫圖的 World 有它（名單沒列）。生成照 O-14 原本的規則結束。
- **畫法**：`kBootLogoStage`（插在 `render_world` 的 `kSubmitStage` 之前）裡，在 `RenderCommands` 最後補一個 2D pass：先畫整個主目標的底色方塊，再貼圖。圖用 `RenderTextures` 從 CPU 像素建，淡完放掉。主目標的大小還不知道時只畫底色（view 是單位正方形）。
- **主目標的大小**：相機的 `CameraTargetSizes` 的目標 0（`window_camera` 從視窗寫）。畫圖的 World 有 `extractFrom` 時在 extract schedule 從來源 World 讀；沒有時從自己讀（這時 World 要有 `camera`）。
- **作者的圖讀不到**：不是啟動錯誤，Product 照常建起來。Logo 不畫圖、只畫背景，時間、閘門、淡出都和有圖時一樣。原因放在 Product buffer 的 `BootLogoPicture`，`Failure()` 回傳 `PictureFailure`（碼 `PictureFailureCode`，`ToString` 是 BL-E1～BL-E3；message 帶作者寫的路徑）；圖畫得出來或 Logo 關掉時是 null。BL-E1：路徑不是 content path，或產品沒給 content root。BL-E2：檔案讀不到。BL-E3：不是 image Module 解得開的 PNG。要不要記 log、要不要停，由產品決定（AGENTS §1.9；同 `sdl_audio` 的 `AudioOutput::Failure()`）。Engine 不拿自己的圖代替。
- **輸入**：Logo 期間作者的 World 照樣收到輸入的 `Message`，但掛 `AfterGenerating` 的遊戲邏輯不跑，所以不會點到看不見的菜單。

## 3. Design Invariants

- **BL-1 預設與作者的選擇。** 產品不設定時，帶了 `render_world` 就帶 `boot_logo`，顯示 Engine 的 Logo，最短 2 秒。作者可以換圖、換底色、改最短時間、用選項關掉、用 `DISABLE_MODULES` 拿掉。沒有強制顯示的守衛。
- **BL-2 畫在最上層。** Logo 的 pass 是那一幀 `RenderCommands` 的最後一個，蓋住整個主目標（靠 `kBootLogoStage` 插在 `kSubmitStage` 之前；產品自己在兩者之間再插 stage 時，它的 pass 會在 Logo 之後）。
- **BL-3 收起的條件。** 不透明，直到從第一幀起過了最短時間、而且沒有 World 還在靠自己生成（最多等 30 秒）；之後 0.5 秒線性淡出；淡完不再畫、放掉貼圖與圖。Engine 不猜作者在讀什麼，只看生成。
- **BL-4 Logo 期間還沒進入正式遊戲。** 有畫圖的 World 加入時持有 Product 的生成閘門，淡完才放開；所以遊戲（`AfterGenerating`）在 Logo 淡完之後才開始。關掉或沒有 World 畫它時不持有。一個 Product 一次：替換 World 不會再顯示。
- **BL-5 讀不到是告知，不是啟動錯誤。** 作者的圖讀不到時，Logo 只畫背景，時間與閘門照常；`BootLogoPicture::Failure()` 說明發生了什麼（BL-E1～BL-E3），怎麼處理由作者決定。不換成 Engine 的圖。
- **BL-6 Engine 的圖在程式裡。** Engine 的 Logo 在建置時嵌進程式，不依賴作者的 content root 和 catalog。

守衛：`boot_logo.module`（`tests/common/boot_logo/BootLogoTests.cpp`，標籤 `[bl-…]`）、`orchestration.O-14` 的閘門兩案、`cmake.UnitRegistry`（`default=follow`）、`object_connect.runtime`「the music waits for the engine's boot logo to fade」、Object_PvP 的開始畫面（`[pvp-splash-…]`）。

## 4. Object_PvP 的開始畫面

`Splash` 場景不放文件。掛 `WhileGenerating` 的 System 在 compute 執行緒讀遊戲資料（`ClientContent::load`，用遊戲已有的 `WorkerTask`），讀的期間 `Hold()` Frame World 的生成；讀好填進各 World 共用的 `ClientContent`。生成結束（讀好、Logo 也淡完）後，掛 `AfterGenerating` 的 System 換到 `ClientStart::afterSplash`（主菜單，或 `--connect` 的遊戲）。讀不到：`FrameNotes::content` 記原因、關窗，程式記錯誤後結束。`--frames` 的幀數在 `Splash` 只在生成結束後才數，所以冒煙測試照舊檢查主菜單與連線。

## 5. 範圍的界限

- 不做（有人點名再加）：按鍵跳過、淡入、調大小與淡出秒數、多張 Logo 依序播、其他縮放方式、Unity 的 Dolly 動畫、直接收 CPU 像素當作者的圖。
- 一個 Product 只有一個畫圖的 World 有 `boot_logo`。兩個畫圖的 World 都列時，每幀推進兩次（淡出快一倍）。現在沒有這種產品。
- 淡出從「條件都成立」的下一幀開始算，所以實際是 0.5 秒再多一幀。

## 6. Replacement Criteria

- 有產品要在開窗之前就顯示 Logo（例：GPU 還沒好、要先顯示），或要在 Logo 期間顯示進度：重新判斷放哪一層（例：runner 的一段）。
- 有兩個以上畫圖的 World 都要顯示 Logo 的產品：時間改成照 Product 一份算（現在是每個有它的 World 每幀推進）。
- 作者點名要按鍵跳過、淡入、多張 Logo：在 `BootLogoOptions` 加欄位（加欄位不破壞相容）。
- 有產品的載入正常就要超過 30 秒：Logo 會在載入結束前淡出。這時把 `kLongestWaitSeconds` 改成作者可調（現在固定）。
- 有產品讓 World A 的生成等 World B 的遊戲邏輯（`AfterGenerating`）產出的東西：閘門讓 B 保持生成中，A 等到 30 秒閘門放開才動。發生時讓作者指定 Logo 等哪些 World（純淨 Code Review 修訂 2 的 H1；World 失敗一直 `Hold()` 的情況不算：使用者「World失敗了正常就直接退出了，根本就不會hold」）。
- 畫圖的 World 被換成不帶 `boot_logo` 的描述、或不再跑幀：`boot_logo` 持有的閘門不會放開。現在沒有這種產品；發生時讓閘門的持有綁在持有者的壽命上（例：解構時放開的持有物件）。
- 想要「只顯示、不擋遊戲開始」的作者：在 `BootLogoOptions` 加開關（使用者選 A 時沒有要這個）。
