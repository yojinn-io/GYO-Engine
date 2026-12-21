<!-- batch: 2026_12_04_gyo2_tools_imgui -->
# 2026-12-04 工具移植 T0：Dear ImGui 的三列（`v8-arch-gyo2-tools-imgui`）

Owner：「任務卡」工具移植（主會話 2026-12-04 開）。分支 `claude/gyo2-tools-imgui`（開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[tools-port-declaration.zh-Hant.md](../architecture/target/v2/tools-port-declaration.zh-Hant.md)（修訂 1＋第 2 點的更新，`97593cd4d`）。

## 前提

1. 動工前核准：`v8-arch-gyo2-1204-approve-428-416`（使用者原話「#428 核准，#416 核准」，對象 `97593cd4d`）。
2. 「tools 線不需要實機證據」選 A：規則不改，T0 的完成條件寫一次例外「Windows 實機按一次輸入法」（`v8-arch-gyo2-tools-real-machine-rule-a`）。
3. 動工時 fetch 並一般 merge origin/gyo2（`be7bb4e2e`），沒有衝突。

## 做了什麼

### 三列（宣告第 4.2 節）

- `plugins/imgui`（`library_only`）：FetchContent 釘 Dear ImGui 1.92.5（`6d910d54`，不用它的 CMake）；`ImguiConfig.hpp`（`ImDrawIdx`＝`unsigned int`、`IMGUI_DISABLE_OBSOLETE_FUNCTIONS`、`IM_ASSERT`→`GYO_ASSERT`）；字型 `BIZUDPGothic-Regular.ttf`（OFL，和 `assets/object_fps_pvp` 的同一個檔）建置時由 `EmbedFont.cmake` 嵌成 `ToolFontBytes()`，`AddToolFont` 用 `AddFontFromMemoryTTF`（不交給 atlas 釋放）；交接的資料 `ImguiFrame`（頂點、32 位元索引、每個命令的裁切／偏移／貼圖 id、貼圖的要求）與 `ImguiTargetTexture`／`TargetOfTexture`（第 63 位元標記 render target）。`static_assert` 確認 `ImDrawVert` 與 `Render::Vertex2D` 同佈局。
- `plugins/world_imgui`：`ImguiContext` Resource（`threadBound`，World 建時 `CreateContext`、刪時 `DestroyContext`）；`ImguiBegin`（`PreUpdate`、`kInputSet` 之後）照時間先後餵輸入、算顯示大小（相機 viewport 的邏輯像素）、`NewFrame`；`ImguiEnd`（`PostUpdate`）畫組字（master 的 `ImeComposition`）、`Render`、抄貼圖要求（`SetTexID` 再 OK）與 draw data、只在 Dear ImGui 的意思變了才寫 `TextInputRequest`（IN-4）、寫 `cursorIcon` 與 `CopyToClipboard`、把 context 還給執行緒。預設相機＝主目標上 `(order, entity)` 最大的 active 相機；`ImguiCamera` 可指定。
- `plugins/imgui_render`：`ExtractImgui`（重放貼圖要求、記 key→`TextureId`；換 context 就全放掉）；`QueueImgui`（`ComposeCameraPasses` 之前，一個 `Pass2D` 進那個相機的 Overlay；`view`＝viewport 的邏輯大小；貼圖解不到的 draw 不畫）。

### 檔案對話框（宣告第 4.2 節第 9 點）

- `window`：`ShowFileDialog`／`FileDialogResult`（`FileDialogKind`、`FileDialogFilter`、`FileDialogOutcome`）兩個 `Message`，WN-1 與 `window.zh-Hant.md` 的「請求」同步。
- `sdl_window`：`FileDialogs`（GYO 的詞）＋ adapter `FileDialogs.cpp`（照 master 的登錄表與信箱：回呼 noexcept、任何執行緒、可能回兩次；NULL＝`Failed` 帶 `SDL_GetError()`，空清單或空路徑＝`Cancelled`；第一個不是 `Failed` 的回答或第二個回答之後請求離開登錄表）。`FileDialogLauncher` 是測試可換的那一步（master 的 `PathDialogLauncher`）。`ApplyWindowRequests` 在 live frame 裡延後、之後依序開；`WriteWindowMessages` 每輪把收到的回答寫成 `FileDialogResult`。

### 測試（宣告第 7.1 節）

- `plugins/imgui_render/tests/`（`imgui.product`，cpu）：17 案，T0-a（鍵照字元／位置、修飾鍵、滾輪方向、提交的文字、失焦、點擊與 viewport 的原點）、T0-b（`TextInputRequest` 開關、游標形狀、複製與貼上）、T0-c（組字的頂點）、T0-d（一個 pass、viewport、`view`、頂點／索引、每個 draw 的裁切與偏移，兩個 draw list）、T0-e（建、局部更新、圖集長大後放掉舊的）、T0-h（兩個相機只畫 order 大的、指定、沒相機）、T0-i（預覽的 draw 取 `TargetTextures::Find`、預覽 pass 在 UI 之前、放掉後是空格）、T0-j（兩個 Product 交錯、外來的 context、計數的配置器：都刪掉後 0）、T0-k（「日本語」非 fallback）、T0-l（給的目錄、寫出 `imgui.ini`、拿不到時 `nullptr`、macOS／Linux 指到測試目錄的 `UserDataDirectory`）。
- `plugins/sdl_window/tests/adapters/sdl/FileDialogTests.cpp`（`sdl_window.dialogs`，cpu）：5 案（參數、選了／取消／空路徑／失敗、回兩次、別的執行緒、對話框物件不在之後的回答）。
- `tests/common/input/InputTests.cpp`：`window` 的兩個 `Message` 登記、一輪後清掉。

本機（Intel macOS，`build/target/_build/imgui`，`GYO_PLUGINS=world_imgui;imgui_render;sdl_window`、`GYO_TEST_PROFILE=core`）：`imgui.product`、`sdl_window.events`、`sdl_window.dialogs`、`input.module`、`window.module` 全過。

### 突變（D184）

- `plugins/imgui_render/tests/imgui_mutations.json`：宣告點名的 22 個 `tools-imgui-*`。`docs/architecture/target/v2/scripts/sdl_mutations.json`：`tools-dialog-*` 3 個。
- 第一次：24/25 killed；`tools-imgui-update-as-create`（原本放在 `world_imgui`，把更新標成新建）是 wrong_failure：大小 0 的新建先撞 `RenderTextures` 的斷言，而且圖集在第一幀之後就有局部更新，斷言出在別的階段的 tag 下。改放在 `imgui_render`（把更新重放成新建，宣告的意思），測試的 `FAIL` 訊息也改成字串（原本印成 `1`）。測試檔改過（命名空間、`FAIL`），25 個全部重跑：**25/25 killed**。

### 實作時的偏離

照宣告第 4.4 節（三個頂層目錄、`Imgui` 拼法、多兩條依賴、同 order 取實體大的、測試的位置、`IM_ASSERT`、沒清 `GyoComponents`、對話框 `Failed` 之後再收一次、`imgui.ini` 的位置、macOS 的 Ctrl／Cmd、字型不裁子集）；審查後加第 12～17 點（見下方「審查與修正」）。上面「三列」一節寫的是第一版：貼圖的交接已改成 `ImguiTextureSet`。

### 規則對照

- 命名守衛（`tests/common/naming/naming_guard.py`）抓到兩個測試檔在檔案層級寫命名空間別名（N1）；照 `SDLWindowTests.cpp` 包進各自 Plugin 的命名空間。
- 宣告第 4.2 節第 6 點「同 order 取實體小的」是宣告時讀錯；寫程式時對照 `world_ui` 與 Bevy 發現（第 4.4 節第 4 點）。

## 審查與修正

兩份審查都只讀程式碼，沒有建置。

- 設計審查（`general-purpose`，Opus／high；給宣告與範圍）：blocker 0、should 5、nit 9。
- 純粹 Code Review（`pure-code-reviewer`，Fable／high；只給 `b46bdba17..2118e282f`）：14 點。

### 採納並修改

| 發現 | 出處 | 改法 |
|---|---|---|
| 貼圖的一次性操作放在「最新狀態」的 Resource，不冪等（`ImguiEnd` 早退時重建同一個鍵、渲染 World 換掉後圖集永遠不建） | 設計 S1、純粹 1 | 改成「現在的樣子＋revision」：`ImguiTextureSet` 與 `imgui_render` 的 `Sync`（照 `ui_render` 的 `UploadAtlas`）。宣告第 4.4 節第 12 點 |
| `ImguiBegin` 沒排在 `kWindowSet` 之後 | 設計 S2、純粹 14 | 加上。第 4.4 節第 13 點 |
| CMake target 拼成 `GYO::ImGui` 等，違反 N14 | 設計 S3 | 改成 `GYO::Imgui`、`GYO::WorldImgui`、`GYO::ImguiRender`。第 4.4 節第 2 點 |
| T0-a 有三個性質沒驗到（這一幀的時間、數字鍵盤照位置、`WindowFocused`） | 設計 S4 | 補三個測試、三個突變 |
| 對話框的接線沒測，正式的 `Show` 沒走過 | 設計 S5、純粹 7(b) | launcher 改成建構時給，測試走 `Show`，`Mailbox()` 與 `ShowFileDialogWith` 拿掉。Plugin 層的接線（`ApplyWindowRequests`→`Show`、`WriteWindowMessages`）仍沒有測試：要在 `SDLWindowOptions` 開一個給測試的 launcher 入口，沒做（見下） |
| 篩選是 SDL 的 `"wav;ogg"` 字串 | 純粹 2(b) | `FileDialogFilter{name, extensions}`，adapter 組字串。第 4.4 節第 14 點 |
| `displaySize` 只寫不讀；view 用抽出時的相機重算 | 設計 N1、純粹 3 | `pass.view` 用 `frame.displaySize`（Dear ImGui 後端照 draw data 的 `DisplaySize` 投影的做法） |
| 沒檢查貼圖格式 | 設計 N2、純粹 6(c) | `GYO_ASSERT(Format == RGBA32)` |
| `GImGui` 是行程共用的，「還給執行緒」不成立 | 設計 N3 | `ImguiConfig.hpp` 把它定成 `thread_local`。第 4.4 節第 15 點 |
| 游標每幀寫；`None` 變成 Default | 設計 N4、純粹 13 | 變了才寫，`None` 藏起來。第 4.4 節第 17 點 |
| 第一次 `ImguiEnd` 多寫一次 `enabled=false`；viewport 移動時位置不更新 | 設計 N6、純粹 14 | 和上次寫的請求比 |
| 測試缺口：組字的位置、同 order 取大的、跨型別的時間順序、IN-4、`FileDialogTests` 最後一案沒有判定 | 設計 N9 | 都補了；最後一案改成「對話框物件不在之後，回答不會送到後來的物件」 |
| `ImguiBegin` 過大、`TimedEvent` 是手寫的 tagged union | 純粹 5 | `std::variant`＋`std::visit`，拆成 `SetDisplay`、`GatherEvents`、`FeedEvents`、`StepOf`；`FocusLost` 併進 `FocusChanged` |
| `reinterpret_cast` 與它的 `static_assert` 分在兩個函式庫；鍵碼的連續區段沒有檢查 | 純粹 6(a)(b) | `static_assert` 搬到使用處、改用 `memcpy`（`ImguiFrame.cpp` 刪掉）；鍵碼區段加 `static_assert` |
| 對話框的 kind 不對時帶著舊的 `SDL_GetError()` | 純粹 7(d) | 先 `SDL_SetError` 再回 |
| 字型寫死 | 純粹 8 | `WorldImguiOptions::font`。第 4.4 節第 16 點 |
| `ImguiContext` 與 `ImGuiContext` 只差大小寫；callback 不用傳進來的 context；預設建構留下 null | 純粹 9 | 改名 `ImguiContextOwner`、拿掉預設建構；callback 用 `ImGui::GetPlatformIO(ctx)` |
| 「找不到」有三種表示；Destroy 自己再寫一次搜尋 | 純粹 10 | `ImguiTextures::Find` 回 `optional`；`Sync` 重寫 |
| `imgui_draw` 用和實作一樣的公式算期望值（套套邏輯）；`Make` 有死參數 | 純粹 12 | 加上已知幾何的判定（背景裁到顯示、內容裁到視窗內緣），拿掉 `withRender` |
| 魔術數字 | 純粹 13 | 組字的位移、線寬、步長、滑鼠鍵號都改成具名常數 |

### 不改（附理由）

- **`Failed` 之後還會再來一個回答**（純粹 2(a)、設計 N7）：照 master 與 SDL 3.4 在 Windows 的行為（第 4.4 節第 8 點）。只回一次 `Failed` 的平台上，登錄表會留一筆，master 也一樣；改成在 adapter 裡吞掉 `Failed`，第二個回答不來時呼叫者就永遠等不到。
- **`FileDialogResult` 用 variant、`tag` 由 Engine 配**（純粹 2(c)(d)）：屬風格與前瞻；`window` 其他 Message 都是平的 struct，`tag` 照 master 與 Godot 由呼叫者給。
- **`imgui.ini` 的三個欄位、拿不到就不存**（純粹 4）：「拿不到就不存、不算錯」是核准過的宣告（第 4.2 節第 10 點）。
- **`ApplyWindowRequests` 一種請求要改五處**（純粹 7(a)）：sdl_window 既有的寫法，這次只是多一種。改成一條 variant 佇列是 sdl_window 自己的重構，列為後續。
- **Overlay pass 的 viewport 換算和 `ui_render` 重複；`SystemOptions`／`Mount` 的組裝在很多檔各寫一份**（純粹 11、設計 N5 的 `CameraOf`）：要動 render、camera 或 Kernel 的公開形狀，第 8 節的停止條件（渲染 C1 正在改那一層）。列為後續。
- **測試放 `imgui_render/tests/`、用全域變數當 fixture**（純粹 12）：位置是第 4.4 節第 5 點；全域變數和 `sdl_window` 的測試同一個做法。
- **沒有相機時 Dear ImGui 照樣吃輸入**（純粹 14）：沒相機就沒有畫面，玩家點不到任何東西；不另加判斷。
- **`world_imgui` 替 `imgui_render` 宣告 renderer 的名稱與能力旗標**（純粹 13）：旗標要設在 context 上，而只有 `world_imgui` 碰 context（T0-f）。
- **對話框的 Plugin 層接線的測試**（設計 S5 的後半）：要在 `SDLWindowOptions` 公開一個只給測試用的 launcher 入口，沒做。目前只有 adapter 層有測試。

### 本機驗證與 L1

- 本機（Intel macOS，同一個建置目錄）：全部 282 個測試通過（`imgui.product` 23 案、`sdl_window.dialogs` 5 案）。
- 第一次 L1（[run 47350041951](https://github.com/yojinn-io/GYO-Engine/actions/runs/47350041951)，`2118e282f`）在 linux-x64 失敗，三處：
  1. `os.boundary_guard`：設定測試直接用 `std::filesystem` 和 `#if !defined(_WIN32)`（R2、R4）。本機第一次只跑了 imgui 相關的測試，沒跑全部，所以漏掉。改用 `OS::Files`；使用者資料夾那條路（要改 `HOME`、要分平台）拿掉，`UserDataDirectory` 由 os 的測試負責，宣告第 4.4 節第 9 點同步。
  2. GCC 的 `-Wmissing-field-initializers`（`FileDialogResult{.tag = …}`，警告基準比對）：改成先建再設 `tag`。
  3. `go_checks.py plan` 報 `games/object_fps_pvp` 沒有 `go.mod`：檔案在 repo 裡；這一步是 `always()`，接在失敗的「拿掉 SDL Plugin 的建置」之後。第二次 L1 沒再出現，推測（前一步中途停下留下的狀態）沒有反證。
- 第二次 L1（[run 47358501060](https://github.com/yojinn-io/GYO-Engine/actions/runs/47358501060)，`161eebd58`）：windows-x64、macos-arm64 綠；linux-x64 的測試全過，只有警告基準比對報一個新的 GCC `-Wclass-memaccess`（`memcpy` 到 `Vertex2D`：成員有預設值，GCC 不當它 trivial；可以 trivially copy，已有 `static_assert`）。照 GCC 的做法把目的端轉成 `void*`。
- 第三次 L1（[run 47368754702](https://github.com/yojinn-io/GYO-Engine/actions/runs/47368754702)，`28cf4cfc1`）：**三平台綠、CI gate 綠**（第 3 次嘗試）。第 1 次嘗試 windows-x64 綠；macos-arm64 沒分到 runner（「not acquired by Runner … even after multiple attempts」，一步都沒跑）、linux-x64 卡在「Provision the pinned toolchain」到 2 小時上限被取消。只重跑失敗的 job：第 2 次 linux-x64 綠、macos-arm64 又沒分到 runner；第 3 次 macos-arm64 綠。兩次取消都是 runner 與下載，不是程式。

### 合併 gyo2（`5c79da6cc`，2026-12-05，主會話轉使用者「叫各卡 merge gyo2 解衝突」）

- 衝突兩處，都是機械性的：`Window.hpp`（gyo2 把空的 `HashValue` 換成型別上的 `kInSummary = false`：取 gyo2 那邊，保留本批的 `<vector>`，本批新增的 `ShowFileDialog`、`FileDialogResult` 補上同樣的宣告）；`sdl_mutations.json`（兩邊新增的突變都留，19 個、id 不重複）。
- 沒衝突但要跟 gyo2 新機制對齊的（照 gyo2 對其他 Plugin 的改法，沒有要選邊的設計判斷）：
  - 「不進 Summary」（`8e108ed49`）：本批 6 個空的 `HashValue`（`ImguiFrame`、`ImguiTextureSet`、`ImguiCamera`、`ImguiContextOwner`、`ExtractedImgui`、`ImguiTextures`）改成 `kInSummary = false`，拿掉用不到的 `Hash.hpp`。
  - 排序目標改成型別標籤（`9afd11663`）：`kImguiBegin`／`kImguiEnd` → `ImguiBeginSystem`／`ImguiEndSystem`（同 `ComposeCameraPassesSystem`）；排序用 `In::InputSet{}`、`Win::WindowSet{}`、`ComposeCameraPassesSystem{}`；測試的 `At` 收 `OrderTarget`。
- #442 的 SDL patch 機制：本批沒碰 `plugins/sdl`。
- 本機（Intel macOS）：建置通過；289 個測試中 285 個通過，4 個逾時（`-j6`）。當時機器 load average 約 350（多張卡同時建置）。`build.ci` 單獨重跑通過；`naming.guard` 直接跑 clean（45 秒，CPU 25%，ctest 上限 60 秒）；os 兩個見下一行。
- `gyo_os_tests`、`os.wake_fallback`：放寬逾時重跑仍在 60 秒停下（測試本身設的上限），兩次都停在「OS wake signal loses no signal sent while the waiter checks its flag」。這是 gyo2 已記錄的 Mac 上的 os 測試會停住（`aca198710`、`0ee28a9ec`），很吃負載：合併前（12-04）load 80 時這一案 11 秒過。本批沒碰 os，交 L1 判斷。
- L1（[run 47504740930](https://github.com/yojinn-io/GYO-Engine/actions/runs/47504740930)，merge `881256c52`）：**三平台綠、CI gate 綠**（第 1 次嘗試）。

### 再合併 gyo2（`d42c9b0ef`，2026-12-05，主會話通知 #434 又衝突）

- merge `867bfac4c`。衝突只有 `sdl_mutations.json` 的 description 一行：本批 `tools-dialog-*` 與 gyo2 `sdlg-ml-*`（client flicker）的說明都留；突變 23 個、id 不重複。兩邊都改過的檔只有這一個，沒有設計判斷。
- 本機（Intel macOS）：建置通過；不含 `gpu` 的測試只有 `gyo_os_tests`、`os.wake_fallback` 逾時（load average 118）。wake signal 的 9 個案例單獨跑全過（load 74），同上一次合併的說明。

### Windows 實機用的程式（T0 完成條件的例外）

- T0 不登記工具，原本沒有能在實機上打字的程式。照 `examples/window_mode` 的形（範例＋`--frames N` 的 ctest，label `gpu`＋實機腳本）加 `examples/imgui_text_input`：一個工具形的 Product（文件 World＋`world_imgui`＋`sdl_window`，渲染 World＋`imgui_render`＋`sdl_gpu`），兩個單行文字框（第二個在下面，看候選窗跟不跟）與一個多行文字框；第一格在開始時就有游標。組字、確定的文字與 `TextInputRequest` 的變化都寫進 log，附碼點（U+XXXX，主控台的字碼頁不同也看得出到了什麼）。
- `acceptance_windows.ps1`：沒有 `cl.exe` 時用 vswhere 找 vcvars64 帶進環境；只建這個 target（12-06 從 `ci-windows` 改成 `dev` preset＋`GYO_BUILD_EXAMPLES=ON`、`GYO_GAMES=` 空、`GYO_PLUGINS=ALL`，建置目錄 `ime-check`：`ci-windows` 會帶進遊戲，要 Go 與遊戲內容；這台 Mac 用同樣的設定從頭 configure＋建置通過，shader 工具 DXC 一起建，共約 1500 步）；先自動（`--frames 120`）再互動；log 與 `machine-*.txt`（commit、輸入法清單、DPI）放 `build\evidence\gyo2-tools-imgui-ime\`。**這支腳本沒有在 Windows 上跑過**（這台是 Mac）。
- 這台 Mac 跑過自動那輪（Metal，主 checkout `build/evidence/gyo2-tools-imgui-ime/macos-auto.log`）：exit 0、120 幀畫出；第 4 幀 `text input on, area (35, 157) size (1, 18)`（第一格的游標，邏輯像素）。
- L1（[run 47528484272](https://github.com/yojinn-io/GYO-Engine/actions/runs/47528484272)，`df8d994ca`，含 merge `867bfac4c`）：**三平台綠、CI gate 綠**（第 1 次嘗試）；linux-x64 的 `imgui_text_input.example`（gpu，Lavapipe）通過，windows-x64 用 MSVC 建過這個範例。

### 實機改成 Mac 的日文輸入法，使用者測過（2026-12-08）

- 使用者在本卡說（依序）：「之前的問題是Mac的日文輸入法，和windows系統無關。」「要測試的話，你用mac來測。」「可以沒有問題。」「我測了」。
- 背景：要實機確認的缺陷是 macOS 日文輸入法在選字中按 Return（只確定候選字），SDL 仍把 Return 交給程式，ImGui 單行欄位因此結束編輯、丟掉確定的字（上游 libsdl-org/SDL #16838；gyo2 的 `plugins/sdl/patches/gyo-cocoa-ime-composing-keydown.patch` 修它）。T0 完成條件的例外寫成「Windows」是卡片寫錯平台。
- 結果：使用者在這台 Mac 上用 `examples/imgui_text_input` 測過，沒有問題。卡片原本要用 computer-use 自己按（背景按鍵不經輸入法，要全螢幕控制；沒有 bundle 的執行檔要包成 `.app` 才能授權），還沒按到使用者已經測完。**沒有留下 log**：卡片重開程式時把 `macos-ja-interactive.log` 清空了，證據只有使用者的確認。
- `acceptance_windows.ps1` 留著沒刪。Windows 那件：使用者選 C（主會話轉達，原話「C，合併 #434」）——現在合併 #434，Windows 輸入法留在 Windows 檢查單、不當合併條件，下次上 Windows 補驗。比過：A 照原條件先在 Windows 按一次再合併；B 只算 Mac，Windows 從檢查單拿掉。理由（主會話轉達）：輸入法的處理都在 ImGui 的 adapter 裡，Windows 出問題修的範圍也小；T1 幾乎不打字。

### 第三次合併 gyo2（`fa1929fb0`，2026-12-08，使用者選 C 後主會話要求）

- merge `6ab478e30`。衝突兩處：`config/plugins.csv`（本批三列與 #419 的 `cvtt` 都留）、`sdl_mutations.json` 的 description（gyo2 的文加本批 `tools-dialog-*` 一句）。#455、#456 的 expect 與 `d3d12-*` 自動合併、照 gyo2 的寫法；突變 50 個、id 不重複。
- D184：沒有突變的 find 落在衝突區段（`plugins.csv`、突變目錄都不是突變的對象檔）；gyo2 這段沒改本批的程式與測試，只改了 render 的貼圖（`levels`、壓縮格式，都是新增；`imgui_render` 的 `TextureDesc` 用 `levels` 的預設 1），本批的突變不重跑。
- 本機（Intel macOS，load 約 10）：建置通過；不含 `gpu` 的 278 個測試全過（os 兩個這次也過）；範例 `--frames 120` 在 Metal 上 exit 0。

### 突變（D184，審查修正後）

- 改過的程式與測試的突變全部重跑：`imgui_mutations.json` 原有的 22 個（10 個照新的程式改了 find）＋新增 10 個（時間、數字鍵盤、跨型別的順序、`WindowFocused`、IN-4、游標「變了才寫」、`None` 藏游標、組字的位置、只送改動的區域、同 order 取大的）：**32/32 killed**。對話框 `tools-dialog-*` 3 個＋新增 `tools-dialog-filter-unjoined`：**4/4 killed**。證據：主 checkout 的 `build/evidence/gyo2-tools-imgui/review-fix/`。第一次跑對話框時 `--only` 用逗號串起來，比對不到，結果 0/0；照執行器的寫法（空白分隔）重跑。
- 沒有突變的：`Sync` 的「差太多就整張」（要錯過 64 次以上的改動才走得到，沒有測試）、渲染 World 換掉後重建（測試 `imgui_textures: a render World made anew` 守著，沒另加突變）。

### 規則對照

- OS 邊界守衛抓到測試裡的 `std::filesystem` 與 `_WIN32`（本機只跑了一部分測試，L1 才抓到）。
- GCC 的警告基準比對抓到 designated initializer 漏欄位與 `memcpy` 到有預設值的型別（macOS 的 clang 都不報）。
- 純粹 Code Review（Fable）與設計審查（Opus）各自抓到貼圖不冪等；兩份審查都沒有建置，判斷由測試確認（渲染 World 換掉後重建、同一份看兩次不多做事）。

## 還沒做

- 清 `GyoComponents`（停止條件，交主會話）。
