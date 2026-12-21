<!-- batch: v8-arch-gyo2-win-crt-copy-race -->
# 小宣告：同一產品目錄裡的同名執行期檔案，寫入步驟要有先後（修正卡，2026-12-21）

批次代號：`v8-arch-gyo2-win-crt-copy-race`（下段：建置腳本的偶發失敗，不碰 DI、協議、公開介面）。
基準：master `5ad6fe9cf`。證據：工作樹 `build/evidence/v8-arch-gyo2-win-crt-copy-race/`。
模型／檔位：實作 Opus／medium；審查 Opus／medium（brief 指定）。
**狀態：動工前已核准**（2026-12-21，主會話「#561 宣告核准，選 B：三處一起修，可以動工」；要求補第 4 節 `--runtime` 不做成產品層級一個目標的理由，測試涵蓋三處、各自修正前失敗修正後通過）。

## 1. 原因（已確認）

- run 50717992076、job 156503968513 的 log（`job-156503968513.log`）第 2086–2099 行：`gyo_voxel_map_editor--crt`（[688]）與 `gyo_audio_editor--crt`（[689]）同時執行，前者寫 `build/target/toolchain/bin/vcruntime140_1.dll` 時 `Permission denied`。
- `build/cmake/GyoRuntimeDeployment.cmake:114-119` 對每個 target 各建一個 `--crt` 目標，內容相同（同一組 CRT → 同一個 `<output>/<product>/bin`）。兩者之間沒有依賴，Ninja 平行執行。`crt_installed`（:101-106）只擋重複的安裝規則，沒擋重複的複製目標。

## 2. 重現（修正前失敗）

新測試 `tests/common/cmake/RuntimeDeploymentTests.cmake`（登記為 `cmake.RuntimeDeployment`，標籤 `cpu;build`）：configure 一個 fixture（產品 toolchain 兩個執行檔、產品 other 一個，都連一個代替 SDL 的共享庫；強制 `MSVC`、假 redist），用 `ninja -t` 讀建置圖。
- 判定一：同一個產品目錄裡、寫同名檔案的任兩個 `-P` 步驟，必須一個在另一個的依賴裡（有先後）。
- 判定二：每個執行檔都依賴「它的產品目錄裡每個檔」的寫入步驟。
- 判定三：fixture 確實產生這台主機會有的部署（CRT 各平台都有；共享庫在 Unix 進 `lib`、在 Windows 進 `bin`），避免什麼都沒產生而空過。
- 三處在哪個平台上被測：CRT 三平台；`--native` 在 macOS／Linux；`--runtime` 只在 Windows（`TARGET_RUNTIME_DLLS` 在非 DLL 平台是空的）。
- Mac 實測：修正前 CRT 與 `--native` 兩處失敗（`before-fix-mac.txt`），修正後通過（`after-fix-mac.txt`）。`--runtime` 的修正前失敗要在 Windows 上確認（第 6 節）。
- 非 Ninja 產生器時略過並印出原因（CI 與 preset 都是 Ninja）。

## 3. 修法（選 B，三處）

- **CRT**：每個產品一個 `gyo_<product>--crt`（第一次登記該產品時建立，和原本的 `crt_installed` 同一個條件），各 target `add_dependencies` 它。
- **`--native`**（Unix）：每個產品一個 `gyo_<product>--native`，同上。內容原本就對每個 target 相同（同一個 SDL soname 進 `<product>/lib`）。
- **`--runtime`**（Windows）：保留每個 target 自己的複製，在同一個產品內串成依賴鏈（後登記的 `--runtime` 依賴前一個）。

對照：CMake 的 `InstallRequiredSystemLibraries` 只產生安裝規則（安裝時一次），不處理建置樹；`$<TARGET_RUNTIME_DLLS>` 文件的範例是每個 target 各自 `POST_BUILD` 複製到自己的輸出目錄，多個 target 共用輸出目錄時有同樣的競爭，CMake 本身不處理。GYO 的「產品共用一個 `bin`」是自己的佈局，所以要以產品為單位排寫入者。

## 4. 為什麼 `--runtime` 用依賴鏈，不做成產品層級的一個目標

核對結果：「各 target 的 `TARGET_RUNTIME_DLLS` 不同，所以沒辦法合成一份」不成立。產生器運算式可以在產生時把同產品所有 target 的清單合成一份，條件是在所有 target 登記完之後才產生那個腳本。不採用的理由是成本，不是做不到：
- 要多一個 configure 結束時的延後呼叫（`cmake_language(DEFER)` 或併進 `gyo_finalize_product_packages`），現在的 `gyo_copy_runtime_dlls` 也被產品以外的地方用（`GyoGameProject.cmake:172`、`GyoTools.cmake:123`），要拆成兩條路。
- 合成後，每個執行檔都依賴全產品的 DLL。依賴鏈是單向的：後登記的依賴所有先登記者的 DLL（`second--runtime` 依賴 `first--runtime`，而它 `DEPENDS` first 的 DLL），最後一個才等於全產品。鏈的耦合不多於合成，所以合成沒有多換到什麼（審查 should 1 更正：原寫「耦合相同」）。
- Ninja 的 job pool（深度 1）不加依賴也能讓它們一次一個，但只有 Ninja 有，Visual Studio 產生器的平行建置照樣會撞，不採用。

## 5. 範圍外的殘留（不做，記〈後續小事〉）

- 不可發布的工具（`GyoTools.cmake:117-124`）輸出到 `_tools/<tool>/bin`。同一個工具有兩個以上這種執行檔時，它們的 `--runtime` 也寫同一個目錄。現在有沒有這種工具：未確認。觸發條件：下一次動 `GyoTools.cmake` 或 `gyo_copy_runtime_dlls` 的批。
- game 的非主執行檔（`GyoGameProject.cmake:97`、`:172`）輸出到該目錄的 `bin`，不在任何鏈上。現在唯一的非主執行檔（object_fps_pvp 的 match）已登記進產品，所以還沒觸發。觸發條件同上（審查 nit 3）。

## 6. 停止條件與範圍

- 只改 `build/cmake/GyoRuntimeDeployment.cmake`、`tests/common/cmake/`；不動 `tests/common/mutation/`、HANDOFF、批次表。
- 修法需要動 `GyoTools.cmake`／`GyoGameProject.cmake` 的呼叫端，或測試要改既有判定 → 停，回報主會話。
- 檢查或 hook 擋下 → 停，回報。Linux 段本機檢查前先問主會話。
- `--runtime` 的修正前失敗只能在 Windows 上看到：照主會話的回覆決定怎麼取證（L1 跑一次只有測試的 commit，或在修正後的 L1 拿掉鏈那一行當突變）。
