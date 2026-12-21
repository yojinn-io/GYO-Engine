<!-- batch: v8-arch-gyo2-win-crt-copy-race -->
# 小宣告：同一產品的 CRT 只由一個建置步驟複製（修正卡，2026-12-21）

批次代號：`v8-arch-gyo2-win-crt-copy-race`（下段：建置腳本的偶發失敗，不碰 DI、協議、公開介面）。
基準：master `5ad6fe9cf`。證據：工作樹 `build/evidence/v8-arch-gyo2-win-crt-copy-race/`。
模型／檔位：實作 Opus／medium；審查 Opus／medium（brief 指定）。

## 1. 原因（已確認）

- run 50717992076、job 156503968513 的 log（`job-156503968513.log`）第 2086–2099 行：`gyo_voxel_map_editor--crt`（[688]）與 `gyo_audio_editor--crt`（[689]）同時執行，前者寫 `build/target/toolchain/bin/vcruntime140_1.dll` 時 `Permission denied`。
- `build/cmake/GyoRuntimeDeployment.cmake:114-119` 對每個 target 各建一個 `--crt` 目標，內容相同（同一組 CRT → 同一個 `<output>/<product>/bin`）。兩者之間沒有依賴，Ninja 平行執行。`crt_installed`（:101-106）只擋重複的安裝規則，沒擋重複的複製目標。

## 2. 重現（修正前失敗，已實測）

新測試 `tests/common/cmake/RuntimeDeploymentTests.cmake`（登記為 `cmake.RuntimeDeployment`，標籤 `cpu;build`）：configure 一個 fixture（同產品兩個執行檔＋另一產品一個，強制 `MSVC`、假 redist），用 `ninja -t commands` 讀建置圖，數「寫 CRT 進該產品目錄的 `-P` 步驟」。
- 判定：toolchain 只有 1 個；`first`、`second` 各自都依賴它；另一產品有自己的 1 個。
- 修正前：`toolchain CRT is written by 2 build steps`（`before-fix-repro.txt`）。三個平台都能跑（不需 MSVC、不需建置）。非 Ninja 產生器時略過並印出原因（CI 與 preset 都是 Ninja）。

## 3. 修法

每個產品只建一個 `gyo_<product>--crt` 目標（第一次登記該產品時建立），各 target `add_dependencies` 它。約 +5／−5 行。

對照：CMake 的 `InstallRequiredSystemLibraries` 只產生安裝規則（安裝時一次），不處理建置樹；`$<TARGET_RUNTIME_DLLS>` 文件的範例是每個 target 各自 `POST_BUILD` 複製到自己的輸出目錄，多個 target 共用輸出目錄時有同樣的競爭，CMake 本身不處理。GYO 的「產品共用一個 `bin`」是自己的佈局，所以寫入者要以產品為單位。

## 4. 要主會話決定的一點：同一個檔裡的兩個同類結構

同檔還有兩處「每個 target 各寫一次產品目錄」：
- `--native`（:89-99，Unix）：每個 target 把同一個 SDL3 soname 複製到 `<product>/lib`，內容完全相同 → 可用和 CRT 同一個修法。
- `--runtime`（:3-21，Windows）：每個 target 把自己的 `TARGET_RUNTIME_DLLS`（兩個編輯器都含 SDL3.dll）複製到同一個 `bin`；log [683]／[687] 兩者相距約 0.15 秒，這次沒撞到。各 target 的清單不同，修法是在同產品內把 `--runtime` 串成依賴鏈（後登記的依賴前一個），不合併。

- A：只修 CRT（brief 的範圍）。另兩處記〈後續小事〉。
- B（建議）：三處一起修，測試同樣擴充（`--native` 在 Unix 主機上數 `lib` 的寫入者；`--runtime` 在 Windows 上判「同產品的 runtime 步驟有先後」）。同一個函式、同一種原因，約 +15 行。

## 5. 停止條件與範圍

- 只改 `build/cmake/GyoRuntimeDeployment.cmake`、`tests/common/cmake/`；不動 `tests/common/mutation/`、HANDOFF、批次表。
- 修法需要動 `GyoTools.cmake`／`GyoGameProject.cmake` 的呼叫端，或測試要改既有判定 → 停，回報主會話。
- 檢查或 hook 擋下 → 停，回報。Linux 段本機檢查前先問主會話。
