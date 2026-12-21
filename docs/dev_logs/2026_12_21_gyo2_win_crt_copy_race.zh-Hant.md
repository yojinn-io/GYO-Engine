<!-- batch: v8-arch-gyo2-win-crt-copy-race -->
# 2026-12-21 修正：同一產品目錄的執行期檔案複製競爭（`v8-arch-gyo2-win-crt-copy-race`）

宣告：`docs/architecture/target/v2/win-crt-copy-race-declaration.zh-Hant.md`（主會話 12-21 核准，選 B：三處一起修；取證選 (a)：先推只有測試的 commit、dispatch L1 看 Windows 紅，再推修正）。下段。實作者：本卡 Opus／medium。基準 master `5ad6fe9cf`。

## 由來

master push run 50717992076（`ba22123fd`）的 `Quick acceptance / toolchain / windows-x64` 偶發失敗：`gyo_voxel_map_editor--crt` 與 `gyo_audio_editor--crt` 平行複製同一組 CRT 到 `toolchain/bin`，`vcruntime140_1.dll` 回 `Permission denied`（job 156503968513，log 第 2086–2099 行）。

## 做了什麼

- `build/cmake/GyoRuntimeDeployment.cmake`：
  - CRT：每個產品一個 `gyo_<product>--crt`，各 target 依賴它。
  - `--native`（Unix）：每個產品一個 `gyo_<product>--native`，同上。
  - `--runtime`（Windows）：各 target 照舊複製自己的 DLL，同一產品內串成依賴鏈。為什麼不合成一個目標見宣告第 4 節。
- 新測試 `cmake.RuntimeDeployment`（`tests/common/cmake/RuntimeDeploymentTests.cmake`）：用 `ninja -t` 讀 fixture 的建置圖，判「同一產品目錄裡寫同名檔的步驟兩兩有先後」「每個執行檔都依賴它需要的檔的寫入步驟」「fixture 確實產生這台主機的部署」。

## 修正前失敗（測試 commit `8c5d183b5`，L1 dispatch run 50742289975）

三個平台都只有 `cmake.RuntimeDeployment` 失敗（Windows 380/381、macOS 374/375、Linux 374/375）。

- **windows-x64**（job 156580380926，log 第 4129–4132 行）：`--runtime` 與 CRT 兩組。
  - `toolchain/bin/SDL3.dll: …/first-runtime-Release.cmake and …/second-runtime-Release.cmake have no order`
  - `toolchain/bin/concrt140.dll;…;vcruntime140_1.dll: …/first-crt-Release.cmake and …/second-crt-Release.cmake have no order`
- **macos-arm64**（job 156580380962，第 3845–3848 行）：`toolchain/lib/libSDL3.dylib`（`--native`）與 CRT 兩組。
- **linux-x64**（job 156580380974，第 4843–4846 行；core 建置第 7098–7101 行同）：`toolchain/lib/libSDL3.so`（`--native`）與 CRT 兩組。

log 存在工作樹 `build/evidence/v8-arch-gyo2-win-crt-copy-race/red-l1-<job>.log`。

## 修正後

- Mac 直接跑測試：通過，4 個寫入步驟（`after-fix-mac.txt`）。
- 本機檢查（修正 commit `f2a34da1b`）：Mac 段、Linux 段都通過（`local-check-fix.txt`）。
- 修正後的 L1：待跑。
