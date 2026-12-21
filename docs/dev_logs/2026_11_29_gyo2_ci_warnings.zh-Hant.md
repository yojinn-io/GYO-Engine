<!-- batch: 2026_11_29_gyo2_ci_warnings -->
# 2026-11-29 gyo2 的 CI 警告（`v8-arch-gyo2-ci-warnings`）

Owner：「任務卡」CI 警告（由 GYO2 重建主會話開出）。分支 `claude/gyo2-ci-warnings-abd84b`（draft PR，開向 `gyo2`）。作者 Opus 5.5／high。

## 前提

- 使用者原話：「我發現CI 上一堆的警告和你開一張卡處理一下，進行不要讓CI報警告」。
- 範圍（主會話定）：三平台 L1 的編譯警告，以及 GitHub Actions 的 annotation 警告。
- 規則：從源頭修，不打補丁；不改第三方原始碼，不全域關掉警告；改到 Engine 公開型別的預設值時，只補值、不改語義；要不要開 warnings-as-errors 交給使用者決定（第 5 節）。
- 另一張卡（`local_dbe0da97`，技術債）負責 `engine/modules/render/src/Render.cpp:225` 的 `TargetState`。這張卡不碰它，也不碰那張卡的突變目錄（`authority_mutations.json`、`orchestration_mutations.json`、`r0b3_mutations.json`）。

## 1. 修改前的計數

來源：gyo2 全量 CI run 46178965547（`ba02aa57`）的三個 L1 job log。證據放在主 checkout 的 `build/evidence/gyo2-ci-warnings/before/`，裡面有 job log、`table-before.md`、計數腳本 `table.py`。

計法：同一個「檔案:行:種類」只算一次。GCC 對同一行的每個缺漏成員各報一行，同一個標頭在每個 TU 也各報一次，所以只看 log 的行數會多算。

| | linux-x64（GCC 14.2） | macos-arm64（Apple Clang） | windows-x64（MSVC 14.52） |
|---|---:|---:|---:|
| 含 "warning" 的行（`grep -ci`） | 1472 | 70 | 256 |
| 不重複的編譯警告（檔案:行:種類） | 290 | 27 | 29 |

依種類分：

| 種類 | linux | macos | windows | 來源 |
|---|---:|---:|---:|---|
| `-Wmissing-field-initializers` | 246 | 21 | | 24 個 aggregate 的成員沒有預設值（第 2.1 節） |
| `-Wdangling-reference` | 23 | | | 測試：range-for 綁到 `Result` 暫存值的 `value()`；回傳參考的輔助函式拿 `const std::string&` |
| `-Wredundant-move` | 9 | | | `return std::move(local)` |
| `-Wmaybe-uninitialized` | 5 | | | GCC 對 `std::variant` move／swap 的誤報（第 4 節，未處理） |
| `-Wunused-function`／`-Wunused-variable` | 1 | 4 | | 測試裡給 concept 偵測用的函式；一個沒用到的變數 |
| `-Wformat-truncation` | 1 | | | 測試的 `snprintf` 緩衝區 |
| `-Wswitch` | | 1 | | `NativeFileSystem.cpp` 沒列 socket 的錯誤碼 |
| C4456～C4459（遮蔽名稱） | | | 14 | 內層變數和外層、成員或全域同名 |
| C4996 | | | 6 | 測試用了 `fopen`／`tmpfile`／`getenv` |
| C4267 | | | 5 | ink adapter 把 `std::size_t` 傳給 inkcpp 的 32 位元 `ink::size_t` |
| C4244 | | | 2 | `pair<EntityId, uint16_t>` 和 `pair<float, float>` 用 `int` 初始化 |
| C5285 | | | 1（220 行） | doctest 2.4.12 特化 `std::tuple` |

Actions 的 annotation（L1 與 Quick acceptance）：

| 等級 | 內容 | 數量 |
|---|---|---:|
| warning | Node.js 20 is deprecated：`ilammy/msvc-dev-cmd@v1.13.0`（Windows 每個 job 一個） | 4 |
| notice | No release tool is selected for ...（toolchain 列） | 3 |
| notice | Due to capacity constraints, jobs targeting macOS arm64 runners may experience longer queue times | 4 |

notice 不是警告，這裡只列出來，沒有處理。

log 裡還有不屬於編譯警告、也不是 annotation 的訊息（附錄 B）。

逐檔的完整表放在附錄 A。

## 2. 改了什麼

### 2.1 aggregate 的成員補預設值（`-Wmissing-field-initializers`）

- 原因：GCC 在 C++ 的 designated initializer 省略成員時也會警告，除非那個成員有 default member initializer。Clang 對位置式初始化有同樣的警告。這個 repo 的慣例是純量成員有預設值，類別型別的成員（`std::string`、`std::vector`、`std::optional`、`std::function`、`std::shared_ptr` 等）沒有，所以只有後者會被報。
- 做法：出警告的 24 個 aggregate，凡是沒有預設值的成員都補上 `{}`。一個型別裡沒有出警告的成員也一起補，免得換個呼叫端又報。
  - Engine：`SinkFilter`、`LoggerOptions`、`Record`、`Entry`（logging）、`JsonLinesFileOptions`、`SetOptions`、`ScheduleOptions`、`Mount`、`SystemOptions`（kernel）、`RollbackOptions`、`ReplaceRequest`、`WorldTimeOptions`、`StateMachineOptions`。
  - 遊戲：`WorldOptions`、`ScreenChange`、`FrameNotes`、`ClientSettings`、`GatewayClient::Call`、`ClientDoors`、`SetSystemMount`、`ArenaLoading`、`ArenaPictureLoading`、`GameFlowInput`。
  - 測試：`Calls`（orchestration）、`Script`（`PlacedTests.cpp`）。
- 語義不變：aggregate 初始化省略一個成員時，那個成員本來就是用 `{}` 做 copy-list-initialization。補上的 DMI `{}` 是 direct-list-initialization，結果相同；對有 explicit 預設建構子的型別也一樣。不寫大括號的預設初始化（`T t;`），類別成員本來就跑預設建構子，所以也不變。型別仍然是 aggregate。
- 比過的做法：
  - 每個呼叫端補空大括號：呼叫端有幾百個，新的呼叫端還會再出現。不採用。
  - 關掉 `-Wmissing-field-initializers`：規則禁止。
  - 補 DMI（採用）：Vulkan-Hpp 的結構體、Abseil 的 options struct 都是每個成員有 DMI、呼叫端只寫要改的欄位。

### 2.2 遮蔽名稱（C4456～C4459）：改內層的名字

`Executor.cpp`：`applied` 改成 `roundApplied`。`Replication.cpp`：`waiting` 改成 `direct`、`body` 改成 `messageBody`、`one` 改成 `entityData`。另外：`CameraRenderModule.cpp`（`list` 改成 `culledHere`）、`ClientWorld.cpp`（`clip` 改成 `reloadClip`、`at` 改成 `leaf`）、`GPUDevice.cpp`（`fragment` 改成 `madeFragment`；`depth` 改成 `targetDepth`、`depthTexture`）、`RollbackClientTests.cpp`（`now` 改成 `crate`）、`TextFieldTests.cpp`（`text` 改成 `submittedText`）、`ClientTests.cpp`（`presentation` 改成 `loaded`；局部的 `kStep` 是 1 ms，全域的是 15.625 ms，值不同，所以局部的改成 `kUpdateStep`）、`GoxImportTests.cpp`（`layers` 改成 `layerChunks`）。

改名讓 8 個突變的 `find` 對不上，一起更新了 `find`／`replace`，並重跑確認（第 3 節）：
- `docs/architecture/plans/kernel/scripts/mutations.json`：`hf-not-applying`、`hf-round-error-unwrapped`、`hf-round-err-layer-always-one`
- `docs/architecture/target/v2/scripts/net_mutations.json`：`nt-k3-waiting-not-written`、`nt-k3-whole-not-taken-off`、`nt-k3-spawn-written-before-decided`
- `games/object_fps_pvp/docs/mutations.json`：`pvp-placed-cues-unplayed`
- `tests/common/render/visibility_mutations.json`：`vs-camera-list-not-extracted`

### 2.3 型別轉換

- C4267（`plugins/ink/src/adapters/inkcpp/Dialogue.cpp`）：inkcpp 的 `ink::size_t` 是 `unsigned int`。
  - tag 的迴圈與 `num_choices()` 改用 `ink::size_t`。
  - `choose` 的索引在 `index < count` 檢查之後才轉型。
  - story 與 save 的位元組數超過 `ink::size_t` 的上限時，改成回傳 `NotAStory`／`SnapshotUnreadable`。以前是靜默截斷，交給 inkcpp 一段被截短的資料。這個分支要 4 GiB 以上的輸入才走得到，CI 測不到，沒有加測試。
  - inkcpp 的型別只出現在 adapter 裡。
- C4244：`Replication.cpp` 的 `lower_bound({entity, 0})` 兩處改成 `std::uint16_t{0}`；`HitFeedbackTests.cpp` 的 `pair<float, float>` 改用 float 字面值。

### 2.4 GCC／Clang 的其他警告

- `-Wredundant-move`：`UiRuntime.cpp` 七處、`FileAllCommon.hpp`、`ReadAllText.hpp` 把 `return std::move(x)` 改成 `return x`。C++20（P1825）下，轉換建構也會隱式 move，三個編譯器都支援。
- `-Wdangling-reference`（都在測試）：
  - JSON 測試的 `for (... : doc.Root().AsArray().value())`：`Result::value() &&` 回傳 `T&&`，range-for 的 `__range` 綁在一個在宣告結束時就銷毀的暫存 `Result` 上。這是真的懸空參考（C++23 的 P2718 才延長暫存值的壽命）。改成先用具名變數接住 view，再跑迴圈。
  - `MeshNamed`／`Record` 回傳的參考來自第一個參數，但第二個參數是 `const std::string&`，綁到暫存字串，GCC 據此誤判。參數改成 `std::string_view`（以值傳遞）。
- `-Wformat-truncation`：`ProcessTests.cpp` 的緩衝區加大到能放任何 `long long` 的時與分。
- `-Wunused-function`：`CheckTests.cpp` 的 `HashValue(Bump)`、`operator==(Speed)`，以及 `StrategyTests.cpp` 的 `operator==(Steer)`，會被 `Hashable<T>`（`Column::HasHash`）和 `std::equality_comparable<T>`（`History.hpp`）偵測。刪掉會改變測試的行為，所以加 `[[maybe_unused]]`。
- `-Wunused-variable`：`SDLWindowTests.cpp` 的 `simRoundsToFail` 從加入（`7f800ac1`）起就沒用過，刪掉。
- `-Wswitch`：`NativeFileSystem.cpp` 的 `CodeFrom` 補上四個 socket 錯誤碼，都歸到 `otherwise`。以前是落到 switch 後面的 `return otherwise`，行為相同；改成窮舉後，新增的錯誤碼會被編譯器發現。

### 2.5 C4996（`fopen`／`tmpfile`／`getenv`，都在測試）

- 比過的同類專案：
  - soloud 與 Dear ImGui：定義 `_CRT_SECURE_NO_WARNINGS`。
  - flecs：在 OS API 層用 `#ifdef` 切換 `fopen_s`（`flecs/src/os_api.c:446`）。
  - Godot：在平台層直接呼叫 Windows API。
  - 這個 repo 本來就對 freetype 和 inkcpp 定義了 `_CRT_SECURE_NO_WARNINGS`。
- 採用：只在用到這些標準 C 函式的 5 個測試 target 上定義 `_CRT_SECURE_NO_WARNINGS`（`gyo_sdl_audio_tests`、`gyo_logging_tests`、`gyo_rollback_budget`、`gyo_scenario_tests`、`gyo_object_fps_pvp_client_tests`）。
- 理由：
  - `_s` 版是 Annex K，不可攜；`getenv` 在標準 C++ 裡沒有替代品；`ConsoleSink` 要的就是 `FILE*`。
  - 全域定義等於全域關掉一類警告，規則禁止。
  - Engine 與產品的程式要碰平台，照 AGENTS §1.5 走 OS 層。

### 2.6 第三方與 CI

- doctest 從 v2.4.12 升到 v2.5.3（2026-07-06）。v2.5.3 的 PR 1178 修了 C5285；它的 `cmake_minimum_required(VERSION 3.14)` 也一併消掉了 CMake 4 的 deprecation 警告。沒有改第三方原始碼。
- `ilammy/msvc-dev-cmd` 最後一版 v1.13.0（2024-01）用 node20，上游也沒有 node24 版。換成它的維護 fork `TheMrMilchmann/setup-msvc-dev` v4.1.0（2026-07-22，`runs.using: node24`，MIT），用 commit `368ef7d1` 釘住。輸入 `arch: amd64` 改成 `arch: x64`（同一個 vcvarsall 參數）。`test_workflow_gates.py` 裡「不得在 job 裡直接寫 MSVC 設定」的字串跟著改成新名字。
  - 比過：
    - 自己寫 vswhere＋vcvarsall 的 pwsh 步驟：少一個外部 action，但要自己處理環境變數的差分，以及多行值寫進 `GITHUB_ENV`。不採用。
    - 留著讓 runner 強制跑在 node24：annotation 不會消失。不採用。
- `plugins/sdl_gpu/CMakeLists.txt`：`ExternalProject_Add(gyo_shader_host_tools)` 前設 `CMP0225` 為 NEW。這個 host build 不安裝任何東西（`INSTALL_COMMAND ""`），新舊行為沒有差別，設了之後 CMake 就不再報 author 警告。
- `plugins/sdl_gpu/shader_tool/cmake/Dependencies.cmake`：SPIRV-Cross 的 8 個 target 加 `/w`（`-w`），照 inkcpp 的前例。只有快取沒命中、host tools 重建時才看得到這個警告（C5051），經過見第 3 節。

## 3. 驗證

證據都在主 checkout 的 `build/evidence/gyo2-ci-warnings/`。

- 本機（macOS x86_64，preset `test`，Apple Clang）：全量建置只剩 1 個警告（`Render.cpp:225`，另一張卡負責）。`ctest -L "cpu|shader"` **270/270 通過**（`local-macos/`）。
- Linux 主機（Ubuntu 24.04，GCC 14.2.0，與 CI 同版；preset `ci-linux`）：
  - 全量建置只剩第 4 節的 `-Wmaybe-uninitialized` 和 `Render.cpp:225`（`linux-gcc/build.log`）。
  - `plugins/sdl_gpu/tests` 沒有編到：借用的舊 shader tool 不認得 `--function`。這部分以 L1 為準。
- 權威 A/B（`ab/`；腳本是 #379／#381 的 `ab.py`；base 是 `origin/gyo2` 的 `c2958af5`，和這張卡的 base `2e4706b8` 之間只差 HANDOFF 文件）：權威 digest **6305 行逐位元組相同**，report 沒有差異。補預設成員值沒有改變語義。
- 突變：改名後更新的 8 個在 Linux 建置上跑（`tests/common/mutation/run_mutations.py`），**8/8 killed**（`mutations.log`）。照 D184，只跑 find 落在改動範圍的那幾個。
- `tests/common/ci/test_workflow_gates.py`：36 項通過。
- L1 dispatch 第 1 次（run 46227156293，`867236d5`）：三平台綠，Node.js 20 的 annotation 消失。
  - 剩下的警告：第 4 節的 `-Wmaybe-uninitialized`、`Render.cpp:225`，以及 windows 一個新的 `_deps/gyo_spirvcross-src/spirv_msl.cpp` C5051。
  - C5051 的來源：這張卡改了 `plugins/sdl_gpu/CMakeLists.txt`，shader host tools 的快取 key 跟著變，快取沒命中、從原始碼重建。SPIRV-Cross 自己的 CMake 用 C++11 建置，MSVC 對它用的 `[[fallthrough]]` 報 C5051。以前的 run 都命中快取，所以看不到。
  - 處理：照 inkcpp 的前例（`plugins/ink/CMakeLists.txt:44`），只在 SPIRV-Cross 的 target 上加 `/w`（`-w`）。
  - 比過的做法：升級 SPIRV-Cross。上游在 2026-11 改成 `/* fallthrough */`，但同一段期間也改了很多 MSL 的輸出，等於改 shader 的結果，要另做驗證，不在這張卡的範圍。
- L1 dispatch 第 2 次（run 46229646366，`ae8a5377`）：三平台綠。
  - windows 的 shader host tools 這次也沒命中快取，SPIRV-Cross 有重新編譯，C5051 沒有再出現。
  - macOS 的 CMP0225 author 警告也沒有了。

### 修改後的計數

來源：run 46229646366 的 L1 job log（`after2/`）。

| | linux-x64 | macos-arm64 | windows-x64 |
|---|---:|---:|---:|
| 不重複的編譯警告（修改前 → 修改後） | 290 → 6 | 27 → 1 | 29 → 0 |
| 含 "warning" 的行（修改前 → 修改後） | 1472 → 175 | 70 → 17 | 256 → 1 |
| Actions 的 warning annotation | 0 → 0 | 0 → 0 | 1 → 0 |

剩下的：
- linux：第 4 節的 `-Wmaybe-uninitialized`，5 處，等使用者決定。
- linux 與 macos：`Render.cpp:225`，各 1 處，另一張卡 `local_dbe0da97` 會給 `RenderTextures.hpp` 的 `TargetState` 補 `{}`。

各行數裡沒有被算成警告的是：
- windows 的 1 行：commit 訊息。
- linux：`-Wmaybe-uninitialized` 的內聯展開與 note 行，以及 SDL 的 wayland-scanner。
- macos：DXC 的 CMake 與 ld 訊息（附錄 B）。

逐檔：

| file | kind | linux-x64 | macos-arm64 | windows-x64 |
|---|---|---:|---:|---:|
| `<std>/c++/14/bits/shared_ptr_base.h` | `-Wmaybe-uninitialized` | 1 |  |  |
| `<std>/c++/14/bits/stl_vector.h` | `-Wmaybe-uninitialized` | 2 |  |  |
| `engine/modules/render/include/engine/render/RenderCommands.hpp` | `-Wmaybe-uninitialized` | 2 |  |  |
| `engine/modules/render/src/Render.cpp` | `-Wmissing-field-initializers` | 1 | 1 |  |
| **total (unique file:line:kind)** | | **6** | **1** | **0** |
| lines containing "warning" (grep -ci) | | 175 | 17 | 1 |

## 4. 沒處理、交使用者決定：GCC 的 `-Wmaybe-uninitialized`

- 現象：GCC 14.2、`-O2`（RelWithDebInfo）下，下面兩種情況會報 `may be used uninitialized`：
  - 把一個 `Pass2D` 推進 `std::vector<RenderPass>`：`RenderPass` 是 `std::variant<Pass2D, Pass3D, PassFullscreen, PassDepth>`，GCC 說 `Pass3D`／`PassDepth` 的成員可能沒初始化。
  - Kernel 的 `Column<Mesh3d>::~Column()` 用 `std::reverse` 做 swap：GCC 說 `Mesh3d::model` 這個 variant 裡的 `shared_ptr` 可能沒初始化。
- 判斷：被報的是 variant 裡沒有作用中的那幾個 alternative，是 GCC 對 variant 的 move／swap 做 jump threading 時的誤報。GCC bugzilla 有同類報告（PR 107138、109448、107919）。Clang 和 MSVC 都不報。
- 為什麼不逐處修：repo 裡有 132 處 `passes.push_back(...)`，只有約 10 處觸發，而且觸發在哪裡取決於內聯的結果。我在 `Compose.cpp:69` 改成 `emplace_back` 原地建構後，那一處不報了，但修改前就在報的 `Drawing.cpp:245/266`、`HdrTests.cpp`、`Pass2DTests.cpp` 照樣在報。逐處修是打地鼠，所以把那一處也改回原樣。`~Column()` 要以 EntityId 遞增的順序銷毀（W-7），不 swap 很難做到，改它會動到 Kernel。
- 選項：
  - A：只對 GCC 加 `-Wno-maybe-uninitialized`，放在 GYO 自己的警告旗標旁。LLVM 的 `HandleLLVMOptions.cmake` 對 GCC 就是這樣做的：`USE_NO_MAYBE_UNINITIALIZED`；2023 年的 PR 76251 也是為了 GCC 的誤報。Linux kernel 的 Kconfig 說這個警告「by definition 不可靠」，預設不開。代價：GCC 上真正的未初始化變數不會再被這個旗標抓到。Clang 的 `-Wuninitialized`／`-Wsometimes-uninitialized` 和 MSVC 的 C4700／C4701 還在。
  - B：在 `RenderCommands.hpp` 和 `Storage.hpp` 局部用 `#pragma GCC diagnostic`（Jolt 在 `Core.h:428` 就這樣抑制 `-Wmaybe-uninitialized`）。代價：這個警告報在被內聯展開的呼叫端，局部的 pragma 不一定抑制得到，要實測。
  - C：不處理，CI 保留約 5 個這類警告。開 warnings-as-errors 時要排除它。
- 卡片的建議：A。理由是誤報的位置不穩定，B 很可能抑制不全，而另外兩個編譯器還能抓真正的未初始化。這等於全域關掉一個警告，所以照規則交使用者決定。

## 5. warnings-as-errors：選項（交使用者決定，這張卡沒開）

| 選項 | 做法 | 取捨 |
|---|---|---|
| A 不開 | 現況 | 警告會再慢慢累積。 |
| B L1 開 | `ci-*` preset 設 `CMAKE_COMPILE_WARNING_AS_ERROR=ON`（CMake 3.24 起內建，本機用 `--compile-no-warning-as-error` 就能關）。LLVM 的 `LLVM_ENABLE_WERROR` 預設關、buildbot 開；Godot 的 CI 用 `werror=yes`。 | 防回歸最直接。runner image 換了新的 GCC／MSVC 時，L1 可能突然變紅，要有人當天處理。第 4 節要先定。第三方的 target 本來就用 `-w`／SYSTEM，不受影響。 |
| C 數警告 | L1 的 build log 數警告，大於 0 時出 annotation 或讓 job 失敗。 | 比 B 柔和，可以只報不擋。要多維護一支腳本（計數規則就是附錄 A 的 `table.py`）。 |
| D 只對 Engine 開 | Engine 的 target 加 `COMPILE_WARNING_AS_ERROR`，遊戲與測試不加。 | 保護最需要穩定的那一層；遊戲與測試的警告還是可能累積。 |

## 附錄 A：修改前的完整表（檔案×種類，不重複的行數）

| file | kind | linux-x64 | macos-arm64 | windows-x64 |
|---|---|---:|---:|---:|
| `<std>/c++/14/bits/shared_ptr_base.h` | `-Wmaybe-uninitialized` | 1 |  |  |
| `<std>/c++/14/bits/stl_vector.h` | `-Wmaybe-uninitialized` | 2 |  |  |
| `<std>/utility` | `C4244` |  |  | 1 |
| `_deps/doctest-src/doctest/doctest.h` | `C5285` |  |  | 1 |
| `engine/core/io/include/engine/io/helpers/FileAllCommon.hpp` | `-Wredundant-move` | 1 |  |  |
| `engine/core/io/include/engine/io/helpers/ReadAllText.hpp` | `-Wredundant-move` | 1 |  |  |
| `engine/core/io/src/fs/NativeFileSystem.cpp` | `-Wswitch` |  | 1 |  |
| `engine/ecs/kernel/src/Executor.cpp` | `C4456` |  |  | 1 |
| `engine/modules/camera/src/CameraModule.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `engine/modules/camera_render/src/CameraRenderModule.cpp` | `C4458` |  |  | 1 |
| `engine/modules/input/src/InputModule.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `engine/modules/logging/include/engine/logging/Write.hpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `engine/modules/logging/src/JsonLines.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `engine/modules/logging/src/Logger.cpp` | `-Wmissing-field-initializers` | 4 |  |  |
| `engine/modules/net/src/Replication.cpp` | `C4456` |  |  | 3 |
| `engine/modules/render/include/engine/render/RenderCommands.hpp` | `-Wmaybe-uninitialized` | 2 |  |  |
| `engine/modules/render/src/Render.cpp` | `-Wmissing-field-initializers` | 1 | 1 |  |
| `engine/modules/state_machine/include/engine/state_machine/RegisterStateMachine.hpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `engine/modules/transform/src/TransformModule.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `engine/modules/ui/src/UiRuntime.cpp` | `-Wredundant-move` | 7 |  |  |
| `engine/modules/visibility/src/VisibilityModule.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `engine/modules/window/src/WindowModule.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `engine/modules/world_logging/src/Forward.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `engine/modules/world_ui/src/WorldUiModule.cpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `games/object_fps_pvp/src/client/ClientWorld.cpp` | `-Wmissing-field-initializers` | 12 |  |  |
| `games/object_fps_pvp/src/client/ClientWorld.cpp` | `C4456` |  |  | 2 |
| `games/object_fps_pvp/src/client/Gateway.cpp` | `-Wmissing-field-initializers` | 1 | 1 |  |
| `games/object_fps_pvp/src/client/LobbyScreen.cpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `games/object_fps_pvp/src/client/RoomScreen.cpp` | `-Wmissing-field-initializers` | 3 |  |  |
| `games/object_fps_pvp/src/client/Screens.cpp` | `-Wmissing-field-initializers` | 3 | 1 |  |
| `games/object_fps_pvp/src/client/SoloScreen.cpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `games/object_fps_pvp/src/client_main.cpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `games/object_fps_pvp/src/world/Doors.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `games/object_fps_pvp/src/world/PvpWorld.cpp` | `-Wmissing-field-initializers` | 3 |  |  |
| `plugins/ink/src/adapters/inkcpp/Dialogue.cpp` | `C4267` |  |  | 5 |
| `plugins/sdl_audio/tests/SDLAudioPluginTests.cpp` | `C4996` |  |  | 1 |
| `plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp` | `C4458` |  |  | 3 |
| `plugins/sdl_window/tests/adapters/sdl/SDLWindowTests.cpp` | `-Wmissing-field-initializers` | 1 | 1 |  |
| `plugins/sdl_window/tests/adapters/sdl/SDLWindowTests.cpp` | `-Wunused-variable` |  | 1 |  |
| `tests/common/authority/AuthorityTestSupport.hpp` | `-Wmissing-field-initializers` | 1 | 1 |  |
| `tests/common/authority/ConsistencyTests.cpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `tests/common/authority/ServerChecksTests.cpp` | `-Wmissing-field-initializers` | 2 | 2 |  |
| `tests/common/authority/sources_fixture/AnotherSimulation.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/authority/sources_fixture/ReaderOnly.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/authority/sources_fixture/SyntheticSimulation.cpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `tests/common/image/PngLoaderTests.cpp` | `-Wdangling-reference` | 3 |  |  |
| `tests/common/json/NumberTests.cpp` | `-Wdangling-reference` | 2 |  |  |
| `tests/common/json/ReadTests.cpp` | `-Wdangling-reference` | 6 |  |  |
| `tests/common/json/ScenarioTests.cpp` | `-Wdangling-reference` | 4 |  |  |
| `tests/common/json/WriteTests.cpp` | `-Wdangling-reference` | 2 |  |  |
| `tests/common/kernel/CoverageTests.cpp` | `-Wmissing-field-initializers` | 3 |  |  |
| `tests/common/kernel/ExecutorTests.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/kernel/ExtractTests.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/kernel/MessageCursorTests.cpp` | `-Wmissing-field-initializers` | 2 | 1 |  |
| `tests/common/kernel/SchedulerTests.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/logging/AppendTests.cpp` | `-Wmissing-field-initializers` | 3 |  |  |
| `tests/common/logging/FatalTests.cpp` | `-Wmissing-field-initializers` | 21 |  |  |
| `tests/common/logging/FileSinkTests.cpp` | `-Wmissing-field-initializers` | 9 |  |  |
| `tests/common/logging/FormatTests.cpp` | `-Wmissing-field-initializers` | 10 |  |  |
| `tests/common/logging/FormatTests.cpp` | `C4996` |  |  | 2 |
| `tests/common/logging/LoggerTests.cpp` | `-Wmissing-field-initializers` | 21 |  |  |
| `tests/common/logging/WriteAllocationTests.cpp` | `-Wmissing-field-initializers` | 4 |  |  |
| `tests/common/model/FbxLoaderTests.cpp` | `-Wdangling-reference` | 6 |  |  |
| `tests/common/net/ConnectTargetTests.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/net/PlacedTests.cpp` | `-Wmissing-field-initializers` | 5 |  |  |
| `tests/common/net/RollbackClientTests.cpp` | `-Wmissing-field-initializers` | 1 | 1 |  |
| `tests/common/net/RollbackClientTests.cpp` | `C4456` |  |  | 1 |
| `tests/common/orchestration/ExchangeTests.cpp` | `-Wmissing-field-initializers` | 4 |  |  |
| `tests/common/orchestration/GameInitTests.cpp` | `-Wmissing-field-initializers` | 1 | 1 |  |
| `tests/common/orchestration/ModuleBufferTests.cpp` | `-Wmissing-field-initializers` | 8 |  |  |
| `tests/common/orchestration/ProductBufferTests.cpp` | `-Wmissing-field-initializers` | 17 |  |  |
| `tests/common/orchestration/RestoreFlowTests.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/orchestration/WorldGenTests.cpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `tests/common/os/ProcessTests.cpp` | `-Wformat-truncation=` | 1 |  |  |
| `tests/common/rollback/CheckTests.cpp` | `-Wmissing-field-initializers` | 2 | 2 |  |
| `tests/common/rollback/CheckTests.cpp` | `-Wunused-function` | 1 | 2 |  |
| `tests/common/rollback/RegistrationsTests.cpp` | `-Wmissing-field-initializers` | 2 | 2 |  |
| `tests/common/rollback/RollbackBudget.cpp` | `-Wmissing-field-initializers` | 1 | 1 |  |
| `tests/common/rollback/RollbackBudget.cpp` | `C4996` |  |  | 1 |
| `tests/common/rollback/StrategyTests.cpp` | `-Wmissing-field-initializers` | 3 | 2 |  |
| `tests/common/rollback/StrategyTests.cpp` | `-Wunused-function` |  | 1 |  |
| `tests/common/scenario/ScenarioSegment3Tests.cpp` | `-Wmissing-field-initializers` | 6 |  |  |
| `tests/common/scenario/ScenarioSegment3Tests.cpp` | `C4996` |  |  | 1 |
| `tests/common/scenario/ScenarioSegment4Tests.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/scenario/ScenarioSegment5Tests.cpp` | `-Wmissing-field-initializers` | 1 | 1 |  |
| `tests/common/scenario/ScenarioSegment6Tests.cpp` | `-Wmissing-field-initializers` | 3 |  |  |
| `tests/common/state_machine/BehaviorTests.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/state_machine/CombinationTests.cpp` | `-Wmissing-field-initializers` | 2 | 1 |  |
| `tests/common/trace/TraceBudget.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/trace/TraceTests.cpp` | `-Wmissing-field-initializers` | 24 |  |  |
| `tests/common/ui/TextFieldTests.cpp` | `C4457` |  |  | 1 |
| `tests/common/world_asset/ScenarioTests.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/world_logging/LoggingBudget.cpp` | `-Wmissing-field-initializers` | 3 |  |  |
| `tests/common/world_logging/WorldLoggingTestSupport.hpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/common/world_time/WorldGenTimeTests.cpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `tests/object_connect/game/GameFlowTests.cpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `tests/object_fps_pvp/client/../world/WorldTestSupport.hpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/object_fps_pvp/client/ClientTests.cpp` | `-Wmissing-field-initializers` | 13 | 3 |  |
| `tests/object_fps_pvp/client/ClientTests.cpp` | `C4458` |  |  | 1 |
| `tests/object_fps_pvp/client/ClientTests.cpp` | `C4459` |  |  | 1 |
| `tests/object_fps_pvp/client/ClientTests.cpp` | `C4996` |  |  | 2 |
| `tests/object_fps_pvp/script/CorePvpScript.cpp` | `-Wmissing-field-initializers` | 4 |  |  |
| `tests/object_fps_pvp/world/LocalTests.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/object_fps_pvp/world/MapLoadTests.cpp` | `-Wmissing-field-initializers` | 2 |  |  |
| `tests/object_fps_pvp/world/SavesTests.cpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/object_fps_pvp/world/WorldTestSupport.hpp` | `-Wmissing-field-initializers` | 1 |  |  |
| `tests/voxel_map_editor/GoxImportTests.cpp` | `C4458` |  |  | 1 |
| **total (unique file:line:kind)** | | **290** | **27** | **29** |
| lines containing "warning" (grep -ci) | | 1472 | 70 | 256 |

## 附錄 B：不屬於編譯警告、也不是 annotation 的 log 訊息

- linux：SDL 建置時 wayland-scanner 印的「XML failed validation against built-in DTD」（第三方產生步驟）；`actions/setup-go` 收尾時的「Cache folder path is retrieved but doesn't exist on disk: /home/runner/go/pkg/mod」（Go 模組沒有外部依賴，模組快取目錄不存在。只是 log 文字，沒有產生 annotation）。
- macos：DXC 原始碼建置（shader host tools）的 CMake 訊息（`VersionFromVCS`、`FindMetalIRConverter`、CMP0219、`HCT.cmake`），以及 `ld: warning: ignoring duplicate libraries`。都在 DXC 自己的 CMake 裡，不改第三方。
- 兩者都不是 GYO 程式碼的編譯警告。要不要另外處理（例如對 DXC 的子建置傳 `-Wno-dev`），等第 5 節的決定一起看。
