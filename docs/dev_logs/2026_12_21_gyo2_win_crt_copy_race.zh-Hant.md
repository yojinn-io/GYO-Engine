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

## 審查（Opus／medium，`review.md`）

沒有 blocker。處置：
- should 1（宣告第 4 節「耦合相同」不準，實為「鏈 ≤ 合成」）：改寫宣告第 4 節。
- should 2（fixture 沒有不需要 SDL 的 target）：fixture 加 `plain`（最先登記、不連共享庫），判定二改成「依賴它自己需要的檔」。在原本的程式碼上仍失敗（`before-fix-mac-r2.txt`，多出 plain 的 CRT 那兩組），在修正上通過（`after-review-mac.txt`）。
- nit 3（game 的非主執行檔是同類殘留）：記進宣告第 5 節。
- nit 4（`writes_of` 的正則沒錨在 fixture 的輸出根）：改成從 `${binary}/target/` 起算。
- nit 6（判定一組 pattern 只跳脫 `.`）：改成逐檔 `IN_LIST`，不組正則。
- nit 5（非 Ninja 時 `return()` 會記為通過）：不改，宣告第 2 節已寫這個取捨。

## 修正後

- Mac 直接跑測試：通過，4 個寫入步驟（`after-fix-mac.txt`）。
- 本機檢查（修正 commit `f2a34da1b`）：Mac 段、Linux 段都通過（`local-check-fix.txt`）。
- 審查後的 commit `cfdb1c5d0`：本機檢查 Mac、Linux 都通過（`local-check-review.txt`）。
- 修正後的 L1：dispatch run 50745938016（`cfdb1c5d0`）三平台全綠，CI gate success。第一次 dispatch run 50744999486（`afe783d9d`）被它取代（cancelled）。
  - windows-x64（job 156592102788）：`cmake.RuntimeDeployment` Passed 2.26 sec，381/381。
  - macos-arm64（job 156592102781）：Passed，375/375。
  - linux-x64（job 156592102709）：Passed，375/375；core 建置 318/318 也含此測試且通過。
  - Windows 的 2.26 秒表示 fixture 有實際 configure，不是非 Ninja 的略過（ctest 非 verbose 不印 STATUS 行，這點是由時間推得）。

## 突變（主會話指定：Mac 手動兩條，不用 Linux 主機）

指令：在 `build/cmake/GyoRuntimeDeployment.cmake` 刪掉一行，跑 `cmake -DGENERATOR=Ninja -DMAKE_PROGRAM=<ninja> -DWORK_ROOT=<scratch> -P tests/common/cmake/RuntimeDeploymentTests.cmake`，再 `git checkout` 還原。diff 與輸出存在 `mutation-<id>.diff`／`mutation-<id>.txt`。

- m1：刪掉 `add_dependencies(${P_TARGET} gyo_${P_PRODUCT}--crt)` → 殺死（判定二：plain、first、second、other 都「does not depend on a writer of」CRT）。「各 target 回到各自建一個 `--crt`」的那種寫法就是修正前，已由 `before-fix-mac.txt` 與修正前的 L1 證明會失敗。
- m2：刪掉 `add_dependencies(${P_TARGET} ${native})` → 殺死（判定二：first、second、other 都沒依賴 `libSDL3.dylib` 的寫入步驟）。
- `--runtime` 的依賴鏈（`add_dependencies(${P_TARGET}--runtime ${previous}--runtime)`）只在 Windows 產生，Mac 跑不出來。它的突變證據是修正前那一輪 L1：run 50742289975，job 156580380926，log 第 4131 行 `toolchain/bin/SDL3.dll: …/first-runtime-Release.cmake and …/second-runtime-Release.cmake have no order`。那一輪的程式碼正是沒有這條鏈。
- 還原後重跑：通過（4 writers）；`git status` 乾淨。
