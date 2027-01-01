<!-- batch: old-architecture-target-v2 -->
# 子宣告：AB-bake（`v8-arch-gyo2-asset-builder`）

總宣告：[asset-builder-declaration.zh-Hant.md](asset-builder-declaration.zh-Hant.md) 第 4.12 節與 Q-AB-3（使用者 12-12 選 D）。這份只寫 AssetBuilder 的 `bake`：作者從 AssetBuilder 觸發 #399 的組裝，並看到每一項的結果。

## 0. 現況

| 日期 | 狀態 |
| --- | --- |
| 2026-12-13 | 交主會話核對。**超出「一個公開介面」**：要新增 Engine 的公開介面（OS 層 `Process::Run`）與建置層的兩個資料格式，所以第 7 節的 Q-BK-1、Q-BK-2 要使用者定。動工等核准 |
| 2026-12-13 | 主會話補兩個對照（Godot `OS::execute`、SDL3 `SDL_CreateProcess`）後，**Q-BK-2＝A 由主會話判**：使用者已核准的總宣告第 4.12 節 D 承諾逐項回報「處理、原樣部署、命中快取」，B 做不到，等於推翻已核准的內容。Q-BK-1 新增 Engine 公開介面，主會話已交使用者定。動工等 Q-BK-1 與核准 |
| 2026-12-13 | **Q-BK-1＝A**（使用者「照建議」，主會話轉；HANDOFF `v8-arch-gyo2-1213-ab-bake-qbk1-a`）：Engine OS 層加 `OS::Process::Run`，各平台原生 API（Unix `posix_spawnp`、Windows `CreateProcessW`＋SDL3 的引號規則），不連 SDL；前例 Godot `OS::execute`、#403。**交動工前核准**（上段：新增 Engine 公開介面；使用者另外說）。估時 13 h，超過 19.5 h 停 |
| 2026-12-13 | **動工前核准**（使用者「照建議」，回「AB-bake 動工核准（#515，`a87570021`）：要核准嗎？推薦核准」；主會話轉，HANDOFF `v8-arch-gyo2-1213-approve-ab-bake-start`）。範圍＝`a87570021` 的這份子宣告；估時 13 h，超過 19.5 h 停。S1 開始 |
| 2026-12-14 | S1～S3 與文件寫完（未合併）。實作時發現兩處：(1) `bake` 跑命令前也要刪 `report.json`（組裝沒跑到時舊報告會留著），已補；(2) `product` 省略要列目錄，Engine 沒有公開函式，已問主會話，暫時必填。細節在 dev_log〈AB-bake〉 |
| 2026-12-14 | **加 `OS::Files::ListDirectory`**（使用者「加」，選 A；主會話轉，HANDOFF `v8-arch-gyo2-1214-list-directory-a`）：只列一層、名字排序後回傳，錯誤以 `Result<…, OSError>` 說發生了什麼（第 5.1.1 節）。`product` 可省略照第 5.3 節原樣恢復。FileWatch 內部的列目錄能共用就共用，不能就寫明原因（第 5.1.1 節）。估時加 1.5 h：14.5 h，超過 21.75 h 停 |
| 2026-12-14 | **純淨審查（Opus／high，Fable 暫停）後的修正，其中兩處和核准的文字不同，交主會話確認**：(1) Windows 的 `.bat`／`.cmd` 改成拒絕（`Unsupported`），不照 SDL3 跳脫：cmd 有 `%` 展開等自己的規則，沒有跳脫能讓每個參數照原樣到達（2024 BatBadBut；Rust 對跳脫不了的參數回錯誤）。SDL3 的反斜線規則也有錯（只加倍最後一個），改照 Rust `append_arg`／libuv。(2) `bake.json` 多一個 `report` 欄位（報告的絕對路徑）：原本報告位置由 CMake 與工具各自寫死，現在由建置層給。其他修正沒有改核准的內容（`waitpid` 失敗回 `IOFailed`、`Run` 建 pipe 到啟動程式之間加鎖、`result` 讀成列舉、未知的值不讀）。逐項取捨在 dev_log〈AB-bake〉 |
| 2026-12-14 | **兩處都保留**（主會話判，HANDOFF `v8-arch-gyo2-1214-ab-bake-review-two`）：「照 SDL3 的引號規則」是主會話寫的實作細節，不是使用者的決定。拒絕 `.bat`／`.cmd` 比 Rust 嚴（Rust 替批次檔跳脫，跳不了的參數才回錯），這次接受：`bake` 只跑 cmake，`Unsupported` 只說發生了什麼，呼叫端仍可自己組 `cmd /c`。**等有人需要跑批次檔時，照 Rust 的批次檔跳脫補上**（主會話記進〈後續小事〉）。`bake.json` 的 `report` 讓報告路徑只有一個出處，屬於已核准格式內的補充 |

## 1. 先用例子講

作者改了 `assets/object_fps_pvp/shaders/hurt_tint.hlsl`，想知道它在遊戲裡會變成什麼。今天作者要自己知道建置目錄在哪、內容目標叫 `gyo_object_fps_pvp--content`，再打 `cmake --build build/target/_build/test --target gyo_object_fps_pvp--content`；輸出是一長串建置記錄，哪一項處理了、哪一項命中快取，看不出來。

有了 `bake`：

```text
gyo_asset_builder bake build/target/_build/test --product object_fps_pvp
processed shaders/hurt_tint.hlsl (object_fps_pvp.shader.hurt_tint) with sdl_gpu.shader
cached    shaders/bloom.hlsl (object_fps_pvp.shader.bloom)
kept      ui/title.png (object_fps_pvp.image.title) with cvtt.texture
copied    41 files without a processor
```

HLSL 寫錯時，`bake` 回失敗，說出是哪一個來源、哪幾個 id、哪個處理器，接著附上處理器自己的輸出（dxc 的錯誤）；舊的部署不動（組裝本來就這樣）。

轉換本身仍是組裝與處理器做的；`bake` 只是入口與報告（總宣告 AB-DI5「不另做一套」）。

## 2. 依據

- 使用者原話：「這個工具提供導入和資產的二進制化builder（現在還沒有）」；Q-AB-3 選 D（HANDOFF `v8-arch-gyo2-1212-approve-508-ab-core-start`）。
- 總宣告第 4.12 節寫的 D：「加一個 `bake` 操作，在已設定的建置目錄跑那個產品的內容目標，回報每一項是處理、原樣部署還是命中快取、失敗在哪一項……AssetBuilder 要知道內容目標的名字（建置層的慣例，寫在清單的參數或命令列，不寫死）」。
- 主會話 12-13：AB-core 已合併，AB-bake 的子宣告可以開始寫，動工等核准。
- 記憶 `tools-use-engine-base`（使用者 12-13）：工具的基礎功能用 Engine 的；Engine 沒有的補進 Engine，不在工具自寫。AGENTS §1-5：依賴平台的東西只放 OS 層。

## 3. 現況（照程式查）

- **組裝**：內容目標 `gyo_<產品>--content` 是 `add_custom_target`，命令是 `python3 build/assemble_runtime.py --product … --stage … --assets … --processors <建置目錄>/content/<產品>/processors.json --cache …/cache`（`build/cmake/GyoContent.cmake:159-161`、`:168-201`）。處理器表由同一個函式寫（`:182`）。
- **組裝不記錄每一項的結果**：`asset_processing.process` 命中快取時回 `_cached(...)` 的結果、沒命中就跑處理器（`build/asset_processing.py:240-282`），回的 `Processed` 只有 `output`、`settings`、`log`、`kept`（`:76-85`），**分不出是不是命中快取**；`assemble_runtime.content_files` 只把處理器的輸出印出來（`build/assemble_runtime.py:100-104`）。沒有任何機器可讀的報告。
- **Engine 沒有啟動子程序的函式**：`engine/os/Process.hpp` 只有查詢本程序的事實（執行檔路徑、CPU 時間、記憶體、code page、本地時間）。repo 的 C++ 裡沒有 `posix_spawn`、`CreateProcessW`、`popen`、`std::system`。
- **`shell` 的操作回覆**是做完才回的 `Reply{text, data}`（`engine/modules/shell/include/engine/shell/Operation.hpp:49`），沒有進度回報。

## 4. 別家怎麼做

| 誰 | 從外面觸發處理 | 每一項的結果 | 出處 |
| --- | --- | --- | --- |
| Godot | `--import`：以編輯器模式啟動、等匯入做完就結束（命令列工具模式） | 編輯器內部的狀態；命令列只看輸出與結束碼 | `main/main.cpp:649`、`:1648-1652` |
| Bevy | 處理器在同一個程序裡跑（`AssetProcessor`） | `ProcessResult::{Processed, SkippedNotChanged, Ignored}`、`ProcessStatus::{Processed, Failed, NonExistent}`；只寫進 log（`debug!`），沒有報告檔 | `crates/bevy_asset/src/processor/mod.rs:1512-1525`、`:1631-1680` |
| 子程序：Godot | `OS::execute(path, arguments, r_pipe, r_exitcode, read_stderr)`（OS 層）：Unix 要收輸出時用 `popen`（經 shell），不收時 `fork`＋`execvp`；Windows 用 `CreateProcessW` | — | `core/os/os.h:219`、`drivers/unix/os_unix.cpp:841-901`、`platform/windows/os_windows.cpp:1421-1506` |
| 子程序：SDL3（3.4.0） | `SDL_CreateProcess`：POSIX 用 `posix_spawnp`（`posix_spawn_file_actions_adddup2` 接管 stdout），Windows 用 `CreateProcessW`；stderr 可併進 stdout | — | `src/process/posix/SDL_posixprocess.c:244-376`、`src/process/windows/SDL_windowsprocess.c:98-130`、`:454` |

- **Windows 命令列的引號**：Godot 只在參數含空白或某些符號時整個加引號，不處理參數裡的 `"` 與它前面的反斜線（`os_windows.cpp:1014-1022`）；SDL3 照 MSVC CRT 的規則，只跳脫接在 `"` 前面的反斜線（`SDL_windowsprocess.c:122` 的註解）。這裡採 SDL3 的規則：建置目錄的路徑可能有空白，處理器的參數可能有引號。
- **報告檔**：Bevy 和 Godot 都沒有，因為它們的處理在編輯器或遊戲的同一個程序裡，結果可以直接查。GYO 的組裝是建置層的 Python、AssetBuilder 是另一個程序，兩者只能用資料交接（AGENTS §1-7），所以要一份報告檔。分類照 Bevy 的 `ProcessResult` 加 GYO 已有的「原樣部署」（`--keep`）與「沒有處理器、原樣複製」。

## 5. 設計

### 5.1 Engine OS 層：`OS::Process::Run`（新公開介面，Q-BK-1）

```cpp
struct RunExit final {
    std::optional<int> code;   // the exit status, when the program exited
    std::optional<int> signal; // POSIX: the signal that ended it
};
// Runs a program and waits for it. command[0] is the program: a path, or a name looked up on PATH
// (POSIX posix_spawnp; Windows CreateProcessW's search). The child inherits the environment and the
// working directory, reads nothing (stdin is the null device), and its stdout and stderr go to one
// pipe, in the order written, handed to output as they arrive.
[[nodiscard]] Base::Result<RunExit, OSError> Run(std::span<const std::string> command,
                                                  const std::function<void(std::string_view)>& output);
```

- 錯誤：命令是空的、有參數不是 UTF-8、含 NUL → `InvalidPath`／`InvalidEncoding`；找不到程式 → `NotFound`；其他啟動失敗 → 原生錯誤。程式跑起來後回非 0 **不是錯誤**，照實放在 `RunExit`（AGENTS §1-9：只說發生了什麼）。
- POSIX：`posix_spawnp`、一條 pipe 接 stdout 與 stderr（`adddup2` 兩次）、stdin 接 `/dev/null`，讀到 EOF 再 `waitpid`（先讀完再等，免得子程序寫滿 pipe 卡住）。
- Windows：參數照 MSVC runtime 的解析規則接成一條命令列（一串反斜線後面接引號時整串加倍，照 Rust `append_arg`／libuv `quote_cmd_arg`；SDL3 `join_arguments` 只加倍最後一個，是錯的，12-14 審查找到），轉 UTF-16；`.bat`／`.cmd` 拒絕（`Unsupported`，cmd 的 `%` 展開沒有跳脫能擋，12-14 審查）；可繼承的匿名 pipe 接 stdout 與 stderr、stdin 接 `NUL`；讀到 EOF 再 `WaitForSingleObject`、`GetExitCodeProcess`。
- 輸出是位元組照原樣交出；文字編碼是呼叫端的事（Windows 子程序的輸出可能是 ANSI code page，Godot `os_windows.cpp:1027` 會轉；這裡不轉，和 `Files` 不替呼叫端猜編碼一致）。
- 不做（YAGNI）：環境變數、工作目錄、stdin 輸入、逾時、非同步。`bake` 用不到；要時再加。

### 5.1.1 Engine OS 層：`OS::Files::ListDirectory`（新公開介面，12-14 使用者選 A）

```cpp
// The names in a folder, one level, sorted by their UTF-8 bytes; not "." or "..".
[[nodiscard]] Base::Result<std::vector<std::string>, OSError> ListDirectory(std::string_view utf8Path);
```

- 錯誤：路徑不合（空、NUL、非 UTF-8）照 `CheckPath`；不存在 → `NotFound`；不是資料夾、讀不了 → 原生錯誤對應的碼。
- 用途：`bake` 沒給 `product` 時找 `<建置目錄>/content/*/bake.json`。
- 和 FileWatch 內部的列目錄（共用與否、理由）：見 dev_log〈AB-bake〉。

### 5.2 建置層：`bake.json` 與 `report.json`（新資料格式，Q-BK-2）

建置層是 owner，AssetBuilder 是讀者；兩份都放在已有的 `<建置目錄>/content/<產品>/`（處理器表旁邊）。

- **`bake.json`**（configure 時寫，`gyo_finalize_content` 在寫 `processors.json` 的同一處）：`{"version": 1, "product": "<產品>", "command": ["<CMAKE_COMMAND>", "--build", "<建置目錄>", "--target", "gyo_<產品>--content"], "report": "<報告的絕對路徑>"}`（`report` 是 12-14 審查後加的）。命令由建置層給，所以 AssetBuilder 不知道 cmake 在哪、也不知道內容目標的命名慣例（總宣告第 4.12 節「不寫死」）。多設定的產生器（Visual Studio、Ninja Multi-Config）加 `--config <設定>`，用 configure 時的 `CMAKE_BUILD_TYPE`／第一個設定，寫進命令。
- **`report.json`**（組裝每次跑都寫，成功、失敗都寫；由 `assemble_runtime.py` 的新參數 `--report` 指定，內容目標把它指到同一個資料夾）：

```json
{"version": 1, "product": "object_fps_pvp", "succeeded": true,
 "entries": [{"path": "shaders/hurt_tint.hlsl", "ids": ["object_fps_pvp.shader.hurt_tint"],
              "result": "processed", "processor": "sdl_gpu.shader"}],
 "failure": null}
```

- `result`：`processed`（跑了處理器、有輸出）、`cached`（指紋命中、沒跑處理器）、`kept`（處理器回 `--keep`，原樣部署；命中快取的 keep 也是 `kept`，另加 `"cached": true`）、`copied`（沒有處理器，原樣複製）。`processed` 與 `kept` 帶 `cached` 布林。
- 失敗：`succeeded` 為 false，`failure` 是 `{"path", "ids", "processor", "problem", "log"}`（`ProcessingError` 已有的欄位）；驗證 catalog 等處理前的失敗，`path`、`ids`、`processor` 為 null、`problem` 是訊息。
- `asset_processing.process` 的回傳加「是不是命中快取」（`Processed.cached`）。只多報告，處理、快取、stage 的行為不變。
- **舊報告**：組裝一開始就先刪掉 `--report` 指的檔，跑完再寫，所以處理前就失敗（例：處理器本身的編譯錯誤讓 cmake 沒跑到組裝）時沒有報告。AssetBuilder 把「沒有報告」當成「組裝沒有跑到」，只交出建置的輸出與結束碼。

### 5.3 AssetBuilder：`bake` 操作

- 操作表 `asset.bake`（CLI `bake`）：`build_dir`（位置參數）、`product`（建置目錄裡只有一個 `content/*/bake.json` 時可以省略，有多個時必填並列出可選的）。`Effect::WritesOutside`。
- 讀 `bake.json` → `OS::Process::Run(command)` → 讀 `report.json`。
- 回覆：
  - 文字：每一項一行（例 1），`copied` 只寫件數；失敗時寫出失敗那一項與處理器的輸出。CLI 在做完時一次印出（`shell` 沒有進度回報，見第 5.4 節）。
  - 資料：`{"product", "exit": {"code", "signal"}, "succeeded", "entries", "failure", "output"}`，`entries`、`failure` 照報告原樣轉，`output` 是建置的全部輸出。
- 錯誤（AssetBuilder 的 `ErrorCode`）：
  - 沒有 `bake.json`、版本不認得、JSON 壞 → `NotConfigured`（新）：「這個建置目錄沒有設定那個產品的內容」，附上找過的路徑。
  - 建置沒有成功 → `BakeFailed`（新）：`Run` 啟動失敗（找不到 cmake 等）、建置回非 0、報告說失敗、報告的版本不認得，都是它；detail 帶失敗的那一項（有報告時）、結束碼與輸出。不用 `ReadFailed`：讀寫都成功了，失敗的是處理。
  - CLI 結束碼：既有的 0 成功、2 用法錯、3 讀寫失敗、4 拒絕照舊；`NotConfigured` 回 3（讀不到建置目錄的設定），`BakeFailed` 回 5（新）。
- 不做：在 `bake` 前自動跑 `build`（中間文件 → 遊戲資料）。兩者是不同的命令（總宣告第 4.1 節的界線）；要一起跑由作者或 Script 串。

### 5.4 進度

`bake` 可能跑幾十秒（處理器要先建好、shader 要編譯）。今天 `shell` 的回覆是做完才回，CLI 在這段時間沒有輸出。

- 這份**不改 `shell`**：`Run` 的 `output` 回呼讓 AssetBuilder 拿得到即時輸出，但操作表沒有地方交出去。CLI 的 `Main.cpp` 不經操作表直接呼叫 `bake` 的函式、把輸出即時印出來，會讓 CLI 和操作表兩條路不一樣，所以不做。
- 代價記成 RC-BK1：作者反映「等的時候看不到東西」，或第二個長操作出現時，在 `shell` 加進度回報（另一份宣告）。

### 5.5 文件

- `docs/architecture/os.md`：`Process::Run`。
- `asset.zh-Hant.md` 第 10 節：`bake.json`、`report.json`、`--report`。
- `asset-builder.zh-Hant.md`：`bake` 一節、`NotConfigured`、`BakeFailed`、結束碼 5。
- 總宣告第 0、5 節；dev_log。

## 6. 判定、測試、突變

- **OS**（`tests/common/os/`，三平台）：測試另建一個小程式 `gyo_os_run_probe`（照參數把指定的字寫到 stdout／stderr、以指定的碼結束、把收到的參數逐個印回），用它驗：
  - stdout 與 stderr 的順序照寫的順序（交錯寫 3 次）。
  - 結束碼原樣（0、3、255）；POSIX 被訊號結束時 `signal` 有值。
  - 參數原樣到達：空字串、空白、`"`、`\`、`\"`、結尾的 `\`、UTF-8（日文）。這組在 Windows 上驗引號規則。
  - 大量輸出（1 MiB）不卡住。
  - 找不到程式 → `NotFound`；空命令 → `InvalidPath`。
- **建置層**（`tests/common/assembly/test_asset_processing.py`、`test_content_lifecycle.py`，Python）：
  - 報告的四種 `result` 與 `cached`：同一個內容跑兩次，第二次是 `cached`。
  - 處理器失敗時 `succeeded` 為 false、`failure` 帶那一項；處理前就失敗（壞的 catalog）時 `failure.path` 為 null。
  - 一開始先刪舊報告。
  - `bake.json` 由 CMake 的測試（既有的 configure 測試的那一組）確認有寫、命令指到內容目標。
- **AssetBuilder**（`tests/asset_builder/`）：建置目錄用 fixture，`bake.json` 的命令指到測試的小程式（照參數寫一份給定的 `report.json`、印幾行、以給定的碼結束）：
  - 成功時文字與資料照報告；`copied` 只寫件數。
  - 報告說失敗 → `BakeFailed`，detail 有那一項與輸出。
  - 建置回非 0 又沒有報告 → `BakeFailed`，只有輸出與結束碼。
  - 沒有 `bake.json` → `NotConfigured`；多個產品沒給 `product` → `NotConfigured` 並列出可選的。
- **實際跑一次**（本機，不進 CI）：`gyo_asset_builder bake build/target/_build/test --product object_fps_pvp`，留輸出當證據。CI 不跑：在建置目錄裡跑 `cmake --build` 會和 CTest 所在的建置互相干擾。
- **突變**：
  - os：POSIX 不併 stderr、不先讀完就等、Windows 不跳脫 `"` 前的反斜線、結束碼丟掉、找不到程式當成功。
  - 建置層：`cached` 永遠是 false、失敗時不寫報告、不刪舊報告。
  - AssetBuilder：不讀報告只看結束碼、報告說失敗卻當成功、多個產品時隨便選一個。`copied` 只寫件數這類文字排版不加突變（只是呈現，不是契約）。
  - 照 D184 只跑相關的；合併前 Linux 跑一次（排主機先問主會話，用 #514 的 `container_run` 資源參數）。

## 7. 待使用者定

### Q-BK-1　Engine 加「啟動子程序並等它結束」（OS 層 `Process::Run`）？——**已定：A**（使用者 12-13「照建議」，HANDOFF `v8-arch-gyo2-1213-ab-bake-qbk1-a`）

- **A（推薦）**：加（第 5.1 節）。`bake` 一定要啟動建置；依平台的程式只能在 OS 層（AGENTS §1-5），工具的基礎功能用 Engine 的（`tools-use-engine-base`）。代價：Engine 多一個公開介面與三平台的實作（Windows 的命令列引號要照 MSVC 的規則，第 4 節）。
  - **前例：Godot 把它放在 OS 層。** `OS::execute(path, arguments, r_pipe, r_exitcode, read_stderr)` 是 `OS` 的虛擬函式（`core/os/os.h:219`），Unix 實作在 `drivers/unix/os_unix.cpp:841`，Windows 在 `platform/windows/os_windows.cpp:1421`：開子程序、收輸出（stderr 可併進來）、等它結束、交出結束碼，和第 5.1 節的 `Run` 是同一件事、同一層。和 Godot 不同的兩點：Godot 的 Unix 要收輸出時走 `popen`，把參數各加一對 `"` 接成 shell 命令（`os_unix.cpp:847-858`），參數裡的 `"`、`$`、反引號會被 shell 解讀；這裡照 SDL3 用 `posix_spawnp`，不經 shell。Godot 的 Windows 引號不跳脫參數裡的 `"`（`os_windows.cpp:1014-1022`）；這裡照 SDL3 的規則（第 4 節）。
  - **為什麼不直接用 SDL3 的 `SDL_CreateProcess`**（`SDL3/SDL_process.h:106`；`SDL_ReadProcess` `:308`、`SDL_WaitProcess` `:414`；stderr 併進 stdout 用 `SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN` `:238`）。它做的正是這件事，也處理了 Windows 引號；SDL 也已經在建置裡。不用它的理由：
    1. **依賴方向**：OS 層是 core，今天只連 `GYO::Base` 與系統函式庫（`engine/core/os/CMakeLists.txt:32-87`）；SDL 是 Plugin（第三方、官方維護）。core 連 Plugin 是下層參照上層（AGENTS §1-3）。
    2. **拿掉 Plugin 照樣成立**：L1 有一個 job 把 SDL Plugin 整個移除後建置並測試 core（`.github/workflows/cross-platform.yml:236-242`，AGENTS §1-8）。OS 層用了 SDL，這個 job 就建不起來。
    3. **AssetBuilder 是 CLI**：它今天只連 `GYO::OS` 等 core（`tools/asset_builder/CMakeLists.txt:25-33`），沒有視窗也沒有 SDL；為了一個函式把 SDL（與它的初始化）帶進命令列工具，不划算。
    4. **前例 #403**：檔案監看選了 OS 原生 API（inotify／FSEvents／ReadDirectoryChangesW）包在 OS 層的 adapter 裡，不用第三方函式庫（efsw），理由是「三家都是 OS 原生 API，包在 OS 層 adapter 裡符合 AGENTS §1-4、§1-5」，以及使用者的「機制就是壓力」（HANDOFF `v8-arch-gyo2-render-b3-q1`）。子程序也是三平台各有原生 API（`posix_spawnp`、`CreateProcessW`），照同一個做法。
    - 所以是自己實作，**取 SDL3 的做法、不連它**：`posix_spawnp`＋`posix_spawn_file_actions_adddup2`（`SDL_posixprocess.c:244-376`）、Windows 引號規則（`SDL_windowsprocess.c:98-130`）。SDL3 是 zlib 授權，照它的規則寫不受限制；照搬程式碼時在註解寫出處。
- B：不加。`bake` 不跑建置，只印出要打的命令，作者自己跑完再用 `bake --report-only` 讀報告。沒有新的 Engine 介面，但和原話「這個工具提供…二進制化」、D 的「AssetBuilder 當入口」都不合。
- C：AssetBuilder 自己用 `std::system`／`popen`。違反 AGENTS §1-4、§1-5 與 `tools-use-engine-base`，不列入。

### Q-BK-2　組裝寫一份每一項結果的報告（`report.json`）？——**已定：A**（主會話 12-13 判，理由見第 0 節）

- **A（推薦）**：寫（第 5.2 節），格式由建置層擁有、AssetBuilder 讀。D 的文字本來就要「回報每一項是處理、原樣部署還是命中快取」，而組裝今天分不出命中快取。代價：建置層多兩份資料格式（`bake.json`、`report.json`）與它們的測試；組裝多一個參數。
- B：不寫。`bake` 只轉交建置的輸出與結束碼，失敗那一項從組裝的錯誤訊息裡看。最少的事，但「命中快取」看不到，作者分不出這次有沒有真的重做。

## 8. 分批、模型／ギア、估時、停止條件

一個 PR（從 gyo2 開的分支 `claude/gyo2-ab-bake`，draft）。

| 步 | 內容 | 段 | 實作者 | 審查 |
| --- | --- | --- | --- | --- |
| S1 | `OS::Process::Run`（三平台）、`gyo_os_run_probe`、OS 測試與突變 | 上段（Engine 公開介面） | 本卡 Opus／high | 純淨 Code Review Opus／high（12-13 起 Fable 全停，報告寫明） |
| S2 | 建置層 `bake.json`、`report.json`、`--report`、Python 測試與突變 | 上段（新資料格式） | 同上 | 同上 |
| S3 | AssetBuilder `bake`、`NotConfigured`、`BakeFailed`、結束碼 5、測試與突變 | 上段（工具的公開操作） | 同上 | 同上 |
| S4 | 文件、dev_log | 下段 | 同上 | — |
| S5 | 本機全量 `ctest -L "cpu\|shader"`、本機實際跑一次 `bake`、相關突變、L1、Linux 相關突變 | — | 同上 | — |

- 估時：S1 5 h、S2 2.5 h、S3 2.5 h、S4 1 h、S5 2 h，合計約 13 h；12-14 加 `ListDirectory` 1.5 h（併入 S1），合計 14.5 h。
- 停止條件（停下回報主會話）：
  - 要第三個新的 Engine 公開介面（`ListDirectory` 是 12-14 使用者定的第二個），或要改 `shell` 的操作回覆。
  - Windows 的命令列引號或 pipe 在 L1 和這裡寫的不同，修兩輪還沒好。
  - 單一問題查超過 2 小時，或總時數超過 21.75 h（14.5 h 的 1.5 倍）。

## 9. 交主會話的事

1. ~~這份超出「一個公開介面」，第 7 節兩題要使用者定。~~ 已定：Q-BK-1＝A（使用者）、Q-BK-2＝A（主會話判）。剩下動工前核准（使用者另外說）。
2. ~~請確認 #399 線的三個檔沒有別的卡在改。~~ 主會話 12-13 查過：`build/asset_processing.py`、`build/assemble_runtime.py`、`build/cmake/GyoContent.cmake`、`engine/os` 都沒有開著的 PR 在改。
3. 建置層的兩份格式寫在 `asset.zh-Hant.md` 第 10 節或另開一頁，照圖書管理員的判，不擋動工（主會話 12-13）。
