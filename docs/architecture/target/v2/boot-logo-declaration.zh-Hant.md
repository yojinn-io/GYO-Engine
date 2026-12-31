<!-- batch: old-architecture-target-v2 -->
# Engine 啟動 Logo 的事前宣告（`v8-arch-gyo2-boot-logo`）

日期：2026-11-28。Engine 任務卡（GYO2 主會話開的卡）。作者 Opus 5.5／high。
狀態：**修訂 2，使用者 2026-11-28 核准方向「就選 A，開始」**（第 11 節：Logo 顯示的階段還沒進入正式遊戲，接在編排層的生成上；第 4.2、4.3、4.5、4.6 節裡作者的 `Hold`／`Release` 與 `BootLogoStatus` 由第 11 節取代）。修訂 1（使用者 2026-11-28 動工前核准「照建議，核准」）：照使用者描述的流程加淡出、PvP 改成先開窗再在背景讀資料（4.6），拿掉作者自己加的欄位（`fill`、淡出秒數、`Hold` 的計數、狀態裡的 `FromAuthor` 和寬高）。

**使用者原話**（2026-11-28）：「Engine的啟動Logo，可以默認啟用嗎？如果作者不去手動換，就會在。」
之後補充：
- 目的：「這個畫面出來時，能給後台爭取一下加載時間。」
- 流程：「能不能雙擊程序後，裡面出現這個logo，然後後台在載入，載入結束後，logo淡出，進入遊戲。」
- 大小：「用Unity Logo一樣的size，不要太大。下面還會有字」；字：「字寫 GYO ENGINE」。

## 0. 代號對照

| 代號 | 白話 |
|---|---|
| `v8-arch-gyo2-boot-logo` | 這一批：Engine 加啟動 Logo 的 Module `boot_logo`。預設會顯示 Engine 的 Logo，作者可以換成自己的圖、換底色或關掉；作者載完才淡出。Object_PvP 取消自己的開始畫面，改成先開窗、在 Logo 期間讀資料 |

## 1. 要解決的問題（遊戲的例子）

玩家雙擊 Object_PvP，視窗一打開就是黑底的「GYO ENGINE」，兩秒後進主菜單。另一位作者用 GYO 做了一款解謎遊戲，什麼都沒設定：視窗打開也先看到同一個 Engine Logo。第三位作者在設定裡寫了自己工作室的圖和深藍底色，玩家看到的就是工作室的圖。第四位作者在設定裡把 Logo 關掉，視窗一打開就是他的第一個畫面。

現況：Engine 沒有啟動 Logo。Object_PvP 的「GYO／ENGINE」是產品自己的一個場景（`Scene::Splash`，`games/object_fps_pvp/src/client/Scenes.cpp:218-251`、`:378-387`；文件 `assets/object_fps_pvp/ui/pvp_splash.json`；停留 `Scenes.hpp:105` 的 `splashSeconds = 2.0`，按任何鍵跳過）。它是 LAN 實機場次的回饋「啟動時沒有標識」之後，使用者決定「先用文字」做的（`games/object_fps_pvp/docs/game-flow-declaration.zh-Hant.md:230`，修訂 7）。換一個產品，這頁就不在了。

## 2. 前提：Engine 要解決，還是作者能處理

- **作者今天能自己做**：Object_PvP 就是這樣做的。所以這不是「只有 Engine 做得到」的事。
- **使用者要的是預設值**：作者什麼都不做也會出現。預設只有 Engine 給得了，作者自己寫的開始畫面做不到這一點。
- 所以這一批是 §1.10 的「既定値は便利にし、作者を縛らない」：提供一個機制（啟動時在畫面最上層蓋一張圖，蓋一段時間），預設填 Engine 的圖。作者可以換，也可以關掉。不加強制顯示的守衛，也不像 Unity 那樣用授權規定一定要顯示（Unity 那條是商業規則，不是機制）。

## 3. 別家

| | 放哪裡 | 預設 | 換圖、換色、關掉 | 顯示多久 |
|---|---|---|---|---|
| Godot | 渲染的核心：`RenderingServer::set_boot_image_with_stretch` 直接清畫面、貼圖、送出（`drivers/gles3/rasterizer_gles3.cpp:478`）；呼叫的是 `main/main.cpp` 的 `setup_boot_logo`（`:3964`） | `application/boot_splash/show_image` 預設 true（`:3975`）；`image` 空字串就用 Godot 的 Logo（`:3979`、`:4016-4031`）；Godot 的 Logo 在建置時嵌進執行檔（`main/SCsub:22`、`main/main_builders.py:15`） | `image` 填 PNG 路徑（讀不到就印錯誤、改用預設的 Logo，`:3996-4002`）；`bg_color`（`:3374`，預設 `Color(0.14, 0.14, 0.14)`，`main_builders.py:14`）；`show_image` false 時換成 1×1 的透明圖，只剩底色（`:4004-4009`）；`stretch_mode` 預設 Keep（`:3977`），預設的 Logo 不縮放（`:4031`） | `minimum_display_time` 預設 0（`:4220`）：載入（同步讀主場景）多久就顯示多久，有設才在 `Main::start` 的最後等（`:4908-4929`） |
| Bevy | Engine 層沒有 splash。只在範例裡由遊戲自己做：一個 `GameState::Splash` 狀態，放 `branding/icon.png`，計時 1 秒後切到菜單（`examples/showcase/game_menu.rs:51-98`） | — | 遊戲自己的程式 | 範例是固定 1 秒 |
| Bevy 的預設組合 | `DefaultPlugins` 用 feature 決定帶哪些 Plugin：有 `bevy_render` 才帶 `RenderPlugin`、有 `bevy_ui` 才帶 `UiPlugin`（`crates/bevy_internal/src/default_plugins.rs:43`、`:72`）；作者用 `.disable::<X>()` 關掉 | — | — | — |
| Unity | 編輯器的 Player Settings（閉源，只有文件）；免費版強制顯示「Made with Unity」 | 引擎一起來就顯示，第一個場景在背景非同步載入 | 有作者自己的 Logo 清單與背景；自訂圖的大小照螢幕較短的一邊算（Fill percentage） | 每個 Logo 有顯示時間；場景沒好就只留背景延長，好了才收；總時間另加 0.5 秒淡出（Unity Manual「Splash Image Player settings」） |
| Unreal | MoviePlayer 的 loading 畫面（`FLoadingScreenAttributes`） | — | — | `MinimumLoadingScreenDisplayTime`（最短）；`bAutoCompleteWhenLoadingCompletes`（載完自動收）；`bWaitForManualStop`（作者叫停）（Unreal API 文件） |
| GYO 現況 | Object_PvP 的一個場景 | 只有 Object_PvP 有 | 改 `pvp_splash.json` | 文件排好之後 2 秒，按鍵跳過 |

**和 Godot 不同的地方**（影響第 4.2 節）：Godot 在顯示 Logo 之後才同步讀主場景，所以「載入期間」有幾秒，最短 0 秒也看得到 Logo。GYO 的產品在開視窗之前就讀完自己的資料（Object_PvP：`client_main.cpp:654`、`:660` 讀遊戲資料，`:539` 才 `Product::Build`）；開窗之後的資產是 `AssetStore` 在背景讀的，第一幀馬上就來。照抄「最短 0 秒」的話，Logo 只會閃幾幀，或者根本看不到，達不到使用者說的「就會在」。

## 4. 設計

### 4.1 放哪一層：新的 Module `boot_logo`，放在畫圖的 World

- 例子：Object_PvP 有四個 World（Solo、Sim、Frame、Render）。`boot_logo` 只進 Render World（`ClientWorld.cpp:2299-2311`，畫到視窗的那個）。Object_Connect 只有一個 `Main` World，`units` 是空的，所以所有帶著的 Module 都會進 `Main`。
- **為什麼放在畫圖的那一側**（照 Godot：boot image 是渲染核心的功能）：
  - Logo 是「這一幀最後再蓋一層」。`boot_logo` 在 render World 的 `RenderCommands` 最後補一個 2D pass：先把整個主目標清成底色（`Pass2D::clear`，`RenderCommands.hpp:104-107`），再貼 Logo 的圖。
  - 貼圖用 `RenderTextures` 直接從 CPU 像素做（`RenderTextures.hpp:3-10`）。這樣不需要 UI 文件、字型、相機，也不需要資產的 catalog。
  - 作者的 World 照常跑，資產照常在背景讀，只是被蓋住。Logo 結束時，作者的第一個畫面已經準備好了。
- **不放在 Kernel**。也不放在 `sdl_window`、`sdl_gpu`：Plugin 是 SDL 的 adapter，不帶 Engine 的標識（§1.4），`sdl_gpu` 也只讀 render World（SDL-5）。
- **不做成 UI 文件**：如果 Logo 是作者 World 裡的 UI 根，就要相機、字型和 catalog 裡的 Engine 資產；而且 UI 的根之間不互相遮擋（`WorldUiModule.hpp:17-20`），蓋不住作者的 UI。
- 依賴：`render`、`image`、`asset`（都是程式庫）、`render_world`、`world_time`（進 World，用 `RealTime` 計時）、`world_asset`（讀 `AssetOptions::contentRoot`，給作者的圖用）。
- **「預設」怎麼做到**：Q1 選 A，登記檔加條件式的預設帶（第 5 節）。登記檔現在的規則是「預設帶的 Module 不能依賴不是預設帶的 Module」（`build/cmake/GyoUnitRegistry.cmake:170-176`），而 `render_world` 是 `default=no`，所以 `boot_logo` 照現在的規則**不能**設成預設帶。

### 4.2 什麼時候顯示、顯示多久

- **開始**：render World 第一次跑 frame schedule 的那一幀。依賴順序是：
  1. `Product::Build`：`sdl_window` 開視窗，`sdl_gpu` 建裝置和 swapchain。這時讀作者的圖並解碼，讀不到就是啟動錯誤（4.3）。
  2. 第一幀：作者的 World 照常跑。render World 照常 Extract、排作者的 pass。
  3. 在 `kSubmitStage` 之前（排在所有 2D、3D、UI 的 pass 之後），`boot_logo` 補上 Logo 的 pass。
  4. `GPUSubmit` 畫出來、送到視窗。

  不需要 UI 文件、字型或 catalog 先讀好：Logo 的圖在 `Product::Build` 時就已經在記憶體裡（Engine 的圖在執行檔裡，作者的圖在這一步讀）。
- **結束**：兩個條件都成立時開始淡出：
  1. 開始後已經過了 `seconds`（預設 2 秒，Q2）。
  2. 作者沒有說「還在載入」（見下一條）。
- **淡出**（使用者描述的流程）：0.5 秒內，Logo 那一層（底色和圖）的不透明度從 1 降到 0，作者的畫面透出來；淡完不再補 pass，放掉貼圖。0.5 秒照 Unity 文件的淡出時間，固定，不開放調整。開頭不淡入。淡出時底色不能再用 `Pass2D::clear`（會整片蓋掉），改成畫一個半透明的全畫面方塊。
- **作者可以延長**（使用者：Logo 是用來爭取載入時間的）：作者在 Logo 還在的時候告訴 Engine「還在載入」，載完再告訴 Engine「好了」，用的是 Product 共用處的 `BootLogoStatus::Hold()`／`Release()`（一個開關，不計數；對應 Unreal 的 `bWaitForManualStop`）。例子：遊戲在 Logo 期間讀主菜單的文件、字型和音效；讀了 3 秒，Logo 就停 3 秒，不會在 2 秒時露出還沒讀好的黑畫面。作者沒有延長的話，就只看最短時間。這和 Unity 的啟動畫面一樣：最短時間和載入時間，取比較長的那個。
- **只顯示一次**：狀態放在 Product 的共用處（O-15，`BootLogoStatus`），替換 World 不會重來。例子：Object_PvP 換場景會替換 Frame World，以後如果連 Render World 也一起替換，Logo 也不會再出現一次。
- **Engine 不判斷「作者載入完了沒」**：資產的就緒查詢是「只告訴，等什麼、何時開始是作者的事」（`AssetView.hpp:66-67`）。Logo 也照這條：Engine 不去猜作者在讀什麼，只認作者自己的 `Hold`／`Release`，並用 `BootLogoStatus` 告訴作者 Logo 還在不在。玩家按鍵跳過，這一批不做（render World 沒有輸入，而且 Logo 是用來爭取載入時間的），等有人點名再加（第 6 節）。
- **輸入不會被擋**：Logo 蓋著的時候，作者的 World 照樣收得到按鍵和滑鼠。例子：如果主菜單就在 Logo 下面，玩家在 Logo 還在的時候按一下，可能剛好點到看不見的按鈕。要不要擋是作者的事（不加守衛，§3）。作者讀 `BootLogoStatus` 決定什麼時候放出自己的畫面。Object_PvP 的做法見 Q4。

### 4.3 作者怎麼換圖、換底色、關掉

Product 層的選項 `BootLogoOptions`（放在 `ProductDescription::options`，和 `WindowSettings` 一樣），名字照 N20（Module 的類別名以 Module 結尾）和現有選項的寫法：

| 欄位 | 預設 | 例子 |
|---|---|---|
| `enabled` | `true` | 作者寫 `false`：不讀圖、不補 pass，`BootLogoStatus` 記成「沒有顯示」 |
| `image` | 空字串＝Engine 的 Logo | `"branding/studio_logo.png"`：content root 底下的路徑，照 `asset` 的 `ContentPath` 規則檢查；只收 PNG（`image` 的 `PngLoader` 解碼，和 Godot 一樣只收 PNG） |
| `background` | 黑 `#000000FF`（和現在的 PvP 開始畫面一樣；Godot 是深灰） | `{20, 30, 60, 255}` |
| `seconds` | 2.0（Q2） | `1.0` |

- **怎麼縮放**（使用者 2026-11-28：「用Unity Logo一樣的size，不要太大。下面還會有字」）：圖保持比例、置中，高度固定是視窗**短邊**的 30%（寬度照比例；寬度超出視窗時再縮到放得下），不開放調整。照短邊算是參照 Unity 自訂圖的「Fill percentage」（Unity 文件：依螢幕寬或高較小的一邊計算），這樣直式、超寬螢幕都不會太大。Unity 的「Made with Unity」Logo 本身有多大，文件沒有寫數字，Unity 又是閉源，所以查不到：30% 是我照 Unity 啟動畫面的一般觀感估的，**未確認**，實機看過再調這個常數。不用 Godot 的「整張放進視窗」：正方形的 Logo 會撐到上下貼邊（Unity 論壇也有人抱怨 Logo 幾乎佔滿畫面，官方建議在圖的四周墊透明邊）。其他縮放方式沒有人要，不加。
- **作者的圖讀不到或不是 PNG**：當成啟動錯誤回報，`Product::Build` 失敗，訊息寫路徑和原因。Godot 是印錯誤之後改用預設的 Logo；那等於 Engine 替作者決定了怎麼處理（§1.9「誤りは何が起きたかを伝えるだけ」），所以不照抄。
- **建置時拿掉**：產品用 `gyo_product_units(... DISABLE_MODULES boot_logo)`，連程式都不帶。
- `BootLogoStatus`（Product 的共用處）：`Hold()`、`Release()`、`Showing()`（含淡出中）、`Finished()`。給作者用和讀；測試直接比對畫出來的 pass 和貼圖的像素。

### 4.4 Engine 自帶的 Logo 圖檔與授權

- 圖：使用者 2026-11-28 提供（Q3）。1254×1254 的正方形，奶油色的「GYO」、高帽和烏鴉，黑底，有磨損的質感。原檔（webp）和轉出的 PNG 放在主 checkout 的 `build/art-source/boot_logo/`（git 不追蹤；webp 的 SHA-256 `c198eeb9…7ec0`）。
- 加工（作者自己判斷，不改圖案）：
  - 依亮度把黑底轉成透明。這樣作者只換 `background` 時也不會露出黑色的方框；底色是預設的黑時，看起來和原圖一樣。
  - Logo 下面加一行字，和 Logo 做成同一張 PNG（30% 量的是整張圖，所以字和 Logo 一起縮放）。用 repo 裡已有的 BIZ UDPGothic（OFL 1.1）畫。字是「GYO ENGINE」（使用者 2026-11-28：「字寫 GYO ENGINE」）。這樣 `boot_logo` 不需要依賴 text Module。
  - 加工的腳本進 repo，從原檔重做一次就得到同一張圖。
- 放哪裡：`engine/modules/boot_logo/assets/gyo_boot_logo.png`（原圖進 git）。建置時把它的位元組嵌進執行檔（同 Godot 的 `boot_splash_png`；GYO 的先例是 `sdl_gpu` 的 `EmbeddedShaders`，`plugins/sdl_gpu/CMakeLists.txt:92`）。這樣不依賴作者的 content root 和 catalog，作者什麼都沒準備也會顯示。
- 授權寫在：`engine/modules/boot_logo/assets/LICENSE.zh-Hant.md`（作者、取得方式、授權），格式照 `assets/object_fps_pvp/LICENSES/SOURCES.zh-Hant.md`。
- 授權：圖是使用者自己的（使用者 2026-11-28：「圖是我自己的」），隨 GYO-Engine 散布。授權檔寫：作者是使用者本人；原檔是 2026-11-28 提供的 webp（SHA-256）；「GYO ENGINE」用 BIZ UDPGothic（OFL 1.1）畫；加工的腳本在哪裡。repo 根目錄目前沒有 LICENSE 檔，這張圖給其他產品用的條件，等 repo 定授權時一起定。

### 4.5 和 Object_PvP 自己的開始畫面怎麼排

Q4 選 A：Engine 的 Logo 取代 PvP 的開始畫面。`pvp_splash.json` 和 `splashSeconds` 刪掉。`Splash` 場景留下，不再放文件，改成「Logo 下面在背景讀資料」的那一段（4.6）；資料讀好、`Release` 之後，等 Logo 淡完（`BootLogoStatus::Finished()`，或 `enabled` 為 false）才進主菜單（或 `--connect` 的遊戲），所以玩家在 Logo 期間按鍵不會點到菜單。

### 4.6 Object_PvP 改成先開窗、在 Logo 期間讀資料

- 現況：Object_PvP 在**開視窗之前**同步讀遊戲資料（`client_main.cpp:654` `LoadGameContent`、`:660` `LoadPresentation`），讀完才 `Product::Build`（`:539`）開視窗。這段時間玩家什麼都看不到，Logo 也還沒出來，所以 Logo 爭取不到這段時間。這段實際要多久，**未量測**。
- Logo 能爭取到的，是開窗之後在背景讀的部分（`AssetStore` 的工作執行緒，例如主菜單的文件、字型）。
- Q5 選 B，這一批就改。Object_PvP 改成：
  1. 先建 Product、開窗，第一個場景是 `Splash`（不需要遊戲資料）。
  2. `Splash` 一開始就 `Hold`，在背景執行緒讀遊戲資料（`LoadGameContent`、`LoadPresentation`）。
  3. 讀好之後 `Release`；讀不到就照現在一樣記錯誤、結束程式（不改處理方式）。
  4. Logo 淡完才換到主菜單。
- `GameContent` 現在是建 World 時就交給各 World 的（`ClientOptions`），要改成讀好之後才給。做法在實作時看程式決定，原則是不改遊戲的行為。
- 量測：改之前和改之後，各量「雙擊到第一幀」和「雙擊到主菜單」的時間（`--verbose` 的 log），寫進 dev_log。改動如果比預估大很多，先停下來回報。

## 5. 使用者的決定（2026-11-28）

選項用 A、B、C 標。

**Q1. 「預設就有」用哪一種做法？** → **A**（「照建議，核准」）

| | 做法 | 作者什麼都不做時 | 代價 |
|---|---|---|---|
| **A（採用）** | 獨立的 Module `boot_logo`。登記檔的 `default` 欄加一個值，意思是「它依賴的 Module 都帶了，就預設帶」（照 Bevy `DefaultPlugins` 的 feature 條件）。帶了 `render_world` 的產品就會帶 `boot_logo`，不想要就用 `DISABLE_MODULES` | `units` 空的 World（Object_Connect）自動就有；`units` 有列名單的 World（Object_PvP 的 Render World）要加一行 `"boot_logo"`，和它現在自己列 `window`、`input` 一樣 | 改登記檔的規則和 `cmake.UnitRegistry` 的測試（O-6 的條文跟著改） |
| B | 做進 `render_world` | 每個畫圖的產品都有 | `render_world` 多一份不屬於它的工作；現有的 render 測試前 2 秒都多一個 pass |
| C | 獨立 Module，`default=no`，作者自己列 | 沒列就沒有 | 不符合「作者不去換就會在」 |

**Q2. 顯示多久？** → **A**：最短 2 秒，作者用 `Hold` 延到載完，載完淡出 0.5 秒，不能跳過。比過的：B＝照 Godot 的 0 秒（GYO 開窗後沒有同步載入，等於看不到）。

**Q3. Engine 的 Logo 圖？** → 使用者提供的圖（貼圖：「這個是logo」；「圖是我自己的」；4.4）。比過的：先用字型做佔位圖。

**Q4. 和 Object_PvP 的開始畫面怎麼排？** → **A**：Engine 的 Logo 取代（「有這個PvP的開始畫面可以取消了。所有都是用這個的。」；4.5）。比過的：B＝先 Engine 再 PvP 自己的；C＝PvP 換成自己的圖。

**Q5. Object_PvP 開窗前的同步載入？** → **B**：這一批就改成先開窗、在 Logo 期間讀（「照建議，核准」；4.6）。比過的：A＝這一批不改，先量再另開產品卡。

## 6. 範圍

- 做：`engine/modules/boot_logo`（Module、選項、狀態、淡出、Engine 的圖和授權、嵌入、加工腳本）；登記檔的條件式預設帶和一列（Q1）；Object_PvP 取消開始畫面（Q4）、改成先開窗在 Logo 期間讀資料（Q5）；Module 的頁 `boot-logo.zh-Hant.md`（Design Invariants 和 Replacement Criteria，合併前核准定稿）；`target/v2/README.md` 加一列；dev_log。
- 不做（有人點名再加）：按鍵跳過；淡入；調整大小、淡出秒數；多張 Logo 依序播；Godot 那些縮放方式；Unity 的 Dolly 動畫；直接收 CPU 像素當作者的圖（現在只收路徑）。
- 不碰：Kernel、`sdl_window`、`sdl_gpu`、`ui`、`world_ui`。
- 不改：HANDOFF、批次表（這張卡不改；使用者的決定照四樣格式轉給主會話）。

## 7. 測試（從外面確認）

| 項 | 怎麼測 | 哪裡跑 |
|---|---|---|
| 預設會顯示 | render World 帶 `boot_logo`，不給選項：第一幀 `RenderCommands` 的最後一個 pass 是 Logo 的（黑底、目標 0），貼圖的寬高和像素的 digest 等於嵌入的 PNG 解出來的；`Showing()` 為 true | CI 三平台（cpu） |
| 換圖後顯示作者的圖 | `image` 指向測試用的 PNG、`background` 換色：貼圖的像素等於那張 PNG，底色是作者的 | CI 三平台（cpu） |
| 關掉後不顯示 | `enabled = false`：每一幀都沒有 Logo 的 pass、沒有建貼圖；`Showing()` 從頭到尾都是 false | CI 三平台（cpu） |
| 時間到就淡出 | 推 `RealTime`：未滿 `seconds` 時不透明；滿了之後 0.5 秒內不透明度遞減；淡完沒有 pass、貼圖放掉、`Finished()`；替換 World 之後不會再出現 | CI 三平台（cpu） |
| 作者延長 | `Hold()` 之後，過了 `seconds` 仍不透明；`Release()` 之後開始淡出 | CI 三平台（cpu） |
| 作者的圖讀不到 | 路徑不存在、檔案不是 PNG：`Product::Build` 失敗，訊息有路徑 | CI 三平台（cpu） |
| 預設帶（Q1） | `cmake.UnitRegistry`：帶 `render_world` 的產品就帶 `boot_logo`，沒帶 `render_world` 就不帶，`DISABLE_MODULES` 可以拿掉 | CI 三平台 |
| 真的畫到視窗 | `sdl_gpu` 的顯示視窗：Logo 期間的幀照常送出（`FramesShown` 增加） | Linux（Lavapipe＋Xvfb）、本機 |
| PvP（Q4、Q5） | 資料讀好之前 `Hold`、`Splash` 不換場景；讀好之後 `Release`，Logo 淡完才換到 `Menu`；`enabled = false` 時讀好就換；讀不到時照現在一樣記錯誤、結束 | CI 三平台（cpu） |

**實機**（交使用者看）：雙擊 Object_PvP 很快就看到 Engine 的 Logo，讀完淡出、進主菜單；全屏時 Logo 置中、比例正確、大小不過大。量測的前後數字寫進 dev_log。

## 8. 判定（完成條件）

1. 本機 `ctest -L "cpu|gpu"` 全過（本機離線造成的除外，寫明）。
2. 相關的突變全部 killed：新邏輯（預設的圖、換圖、關掉、時間到才淡出、淡出的不透明度、`Hold`、只顯示一次、讀不到是錯誤、pass 排在最後、條件式預設帶、PvP 讀好才換場景）各至少一個。
3. 設計審查（Opus／high）的 blocker 處理完；純淨 Code Review（Fable／high）。
4. draft PR（目標 `gyo2`）的 L1 三平台綠（手動 dispatch）。

## 9. 模型與檔位（navigator、effort-gearbox）

- **上段**：Q1 會改登記檔的規則（O-6，編排層的 Design Invariant）；新的 Module 也有公開介面（選項、狀態）。
- 實作者：Opus／high。設計審查：Opus／high（和作者同模型，報告會寫明）。純淨 Code Review：Fable／high。
- 突變與 L1 的執行、結果記錄：Opus／medium（上段不用小的模型）。

## 10. 實作時和宣告不同、或宣告沒寫到的地方

1. **帶了卻沒有 World 畫它時是 `Off`**：`Configure` 對每個帶著的登記單位都會跑，即使沒有 World 列它。原本的寫法會讓狀態停在「等第一幀」，等 `Finished()` 的產品（Object_PvP 的開始畫面）就會一直等。所以 `Configure` 先建成 `Off`，有畫圖的 World 的 `Build` 才改成「等第一幀」（`BootLogoStatus::Join`；BL-4）。
2. **畫圖的 World 要有 `world_time`**：計時用那個 World 的 `RealTime`（4.2 寫了依賴 `world_time`）。Object_PvP 的 Render World 原本沒有 `world_time`，這一批加上（`fixedStep=false`，只要每幀的時間）。
3. **主目標的大小從哪裡來**：render World 自己不知道視窗多大。`boot_logo` 讀相機的 `CameraTargetSizes` 的目標 0（`window_camera` 從視窗寫）：有 `extractFrom` 時在 extract schedule 從來源 World 讀，沒有時從自己讀。大小還不知道時只畫底色。
4. **錯誤碼**：BL-E1（路徑不是 content path，或沒有 content root）、BL-E2（讀不到）、BL-E3（不是 PNG）。
5. **加工的工具**：4.4 原本沒寫用什麼工具。本機的 Python 沒有 PIL，下載要另外取得同意，所以改用 macOS 內建的 Swift（CoreGraphics、CoreText）。這是只在 macOS 上手動跑一次的美術工具，進 git 的是它產生的 PNG（656×741）。
6. **Object_PvP 的 `GameContent` 怎麼交給 World**：`ClientOptions` 的 `game`、`presentation` 改成一個各 World 共用的 `ClientContent`（`std::shared_ptr`），開始畫面讀好之後填進去，之後的場景建 World 時讀。`ClientFrameWorld` 原本在每個場景都先算「模式清單」（要讀 `GameContent`），改成只在要用的場景算。

## 11. 修訂 2：Logo 顯示的階段還沒進入正式遊戲（使用者選 A）

**使用者原話**（2026-11-28，修訂 1 實作之後實機看過）：
- 「出現Logo的時候，不要把BGM戴上，Logo消退後，才開始。」
- 「不不不，我的意思是你需要建立機制，logo顯示階段，還沒進入正式遊戲。」
- 「對比一下其他家的做法。」「A 是類似 godot的機制？」「那如果，我關掉Logo呢？」「就選 A，開始」

**比過的選項**（別家：Godot 的主迴圈在 Logo 之後才開始，主場景在 `Main::start` 裡同步讀，`main/main.cpp:4814`、`:4908-4929`；Unity 的第一個場景在 Logo 後面非同步讀、Logo 結束才啟動；Unreal 的 MoviePlayer 在關卡載入時顯示，遊戲世界之後才開始；Bevy 沒有內建，範例用 `States` 讓遊戲的 System `run_if(in_state(...))`）：
- **A（採用）**：Logo 期間每個 World 都保持「生成中」（O-14）。載入（`WhileGenerating`）照常跑，遊戲（`AfterGenerating`）不跑，Logo 淡完才開始。結果像 Godot（Logo 期間遊戲沒開始），載入像 Unity（背景非同步讀）。
- B：照 Bevy，提供條件讓作者自己掛（作者不掛就照跑，不是預設）。
- C：照 Godot，Logo 期間 runner 只跑畫圖的 World（GYO 的載入靠每幀推進，這樣爭取不到載入時間）。

**設計**：
1. **編排層的生成閘門**（O-14 加一段）：`ProductSetup::Generation()` 給 Product 一份的 `GenerationGate`。登記單位 `Hold()` 的期間，每個 World 照樣判自己的生成，但自己的生成結束了也保持生成中；放開（`Release()`，計數）之後的第一輪才結束。編排層數「還在靠自己的 System 生成」的 World（`WorldsHolding()`），World 被替換時不再算它。閘門是原子的（借給別的執行緒的 World 在那裡判定）。編排層不認得 Logo。
2. **`boot_logo` 持有閘門**：有畫圖的 World 加入時 `Hold()`，淡完 `Release()`。關掉，或沒有 World 畫它，就不持有（等於修訂 1 的 `Off`）。
3. **Logo 等載入**：Logo 收起的條件從「最短時間到、作者沒有 `Hold`」改成「最短時間到、`WorldsHolding()` 為 0」。作者不用接 Logo 的介面，照 O-14 用自己 World 的 `WorldGeneration::Hold()` 表示「還在載入」。
4. **拿掉 `BootLogoStatus`**：作者不需要讀 Logo 的狀態了（遊戲本來就掛 `AfterGenerating`）。狀態留在 `boot_logo` 自己的 `src/`，公開的只剩 `BootLogoOptions`、兩個常數、stage 名和 Module。這也處理了兩份審查都指出的「跨 World 共用、可以被改的狀態」「公開介面比宣告多」。
5. **Object_PvP**：`Splash` 的讀檔改成掛 `WhileGenerating` 的 System（用遊戲已有的 `WorkerTask`，處理純淨 Code Review 的 M1），讀的期間 `Hold()` Frame World 的生成；換場景的 System 掛 `AfterGenerating`。`--frames` 的幀數在 `Splash` 只在生成結束後才數（設計審查 S1：冒煙測試照舊檢查主菜單與 `--connect`）。
6. **Object_Connect**：程式不改。它的選單、BGM（`PlaySounds`）本來就掛 `AfterGenerating`，所以 Logo 淡完才開始。測試加「the music waits for the engine's boot logo to fade」。它原本的測試在測遊戲本身，把 Logo 關掉（設計審查 B1）。

**影響的 Design Invariants**：O-14 加閘門一段；`boot-logo` 頁 BL-3、BL-4 改寫。

**修訂 2 的審查之後**（純淨 Code Review，Fable／high）：閘門改成每幀開始時取一次值，同一幀的 World 一起結束生成；World 建好就計入 `WorldsHolding()`（原本叫 `WorldsLoading()`，它數的是 `Hold()`，改名），第一次判定沒有人 `Hold()` 才扣。沒處理的結構性風險（失敗時一直 `Hold`、跨 World 互等、閘門綁持有者的壽命、只顯示不擋的開關）寫進 Module 頁的 Replacement Criteria。
