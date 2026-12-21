<!-- batch: 2026_12_08_gyo2_sdl_boundary_scans -->
# 2026-12-08 SDL 與層的界線掃描（`v8-arch-gyo2-sdl-boundary-scans`）

Owner：「任務卡」SDL 與層界線的掃描（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-sdl-boundary-scans-0f9839`（開向 `gyo2`），PR #461。實作 Opus 5.5／high。

## 前提

1. 三個掃描原本排在子批 K 之後；K 取消，觸發點改成「工具 T0 合併後」（工具移植宣告第 13.3 節第 1 點）。T0（#434）2026-12-08 合併。
2. 小宣告 `docs/architecture/target/v2/sdl-boundary-scans-declaration.zh-Hant.md`（`bc716348d`）2026-12-08 使用者核准（主會話轉述，HANDOFF `v8-arch-gyo2-approve-461`）：Q1 原話「Q1 選 A，下一個」＝把 `UnattendedAssertions.hpp` 搬出 adapter 目錄；四點照卡片、不做敵對式檢查（原話「可以，下一個」）。

## 做了什麼

- **Q1 A**：`plugins/sdl/tests/adapters/sdl/UnattendedAssertions.hpp` → `plugins/sdl/tests/support/UnattendedAssertions.hpp`（內容不變），`gyo_sdl_unattended_assertions` 的 PUBLIC include 目錄改成 `support/`；四個 `TestMain.cpp` 的 include 寫法不變；三個 Plugin 測試 CMake 的註解跟著改路徑。
- **掃描 1、3a、3b**：`tests/common/plugin_boundary/plugin_boundary_guard.py`（CTest `plugin_boundary.guard`），三條規則 `engine-includes-plugin`、`sdl-outside-adapter`、`adapter-included-outside`；自我測試 `test_plugin_boundary_guard.py`（`plugin_boundary.guard_selftest`，合成樹）。共用 `source_text` 的 `DIRECTIVE`／`TARGET`／遮註解與 `source_roots()`；副檔名在這個掃描多 `.m`、`.mm`，不改共用檔。錯誤（登記檔缺欄、`engine` 不在根清單或沒有原始碼、讀不了的檔）結束碼 2。
- **掃描 2**：`plugins/sdl/tests/SDLLinkCheck.cmake`，configure 結束時（DEFER）走整張 target 圖；自我測試 `plugins/sdl/tests/SDLLinkCheckTests.cmake`（`sdl.link_check`，合成小專案 13 個 configure）。宣告寫的位置是 `tests/common/plugin_boundary/`、`tests/common/cmake/`，L1 後移過來（下面〈L1〉）。
- **文件**：`sdl.zh-Hant.md` 第 1 節與 SDL-1 的「守衛」換成實際的檢查、突變與掃描判不了的項目。
- **突變**：`sdl_mutations.json` 加 `sdlb-*` 12 條（宣告的 10 條＋設計審查後的 2 條）。

## 實作中抓到的

- **根清單沒有 `engine` 時靜默跳過**（自我測試第一次跑就失敗）：改成錯誤，測試拆成「`engine` 不存在」與「根清單沒有 `engine`」兩條。
- **CMake 檢查的 pattern 在延後呼叫裡是空的**：第一次完整 configure 時每個 target 都被報（`own-NOTFOUND … outside the sdl* Plugins`；`build/evidence/gyo2-sdl-boundary-scans/configure_test_first_scope_bug.log`）。pattern 設在模組的檔案範圍，延後呼叫在頂層目錄的 scope 跑、看不到它（OsDefinitionCheck 的註解寫過同一件事）。合成專案原本在頂層 include 模組，所以自我測試沒抓到：先把合成專案改成和實際建置一樣從子目錄 include（自我測試轉紅），再把 pattern 移進函式（轉綠）。訊息裡的 `;` 會把清單元素切斷，一併改掉。

## 現況與 target 圖

證據都在主 checkout 的 `build/evidence/gyo2-sdl-boundary-scans/`（git 不追蹤）。

- 原型（`prototype_scan.py`）與正式掃描在 `bc716348d`（搬移前）的樹上都只報宣告第 5 節的 4 處（`TestMain.cpp:5` ×4）；搬移後 0 處。
- 掃描 2：`test` preset（`GYO_PLUGINS=ALL`）configure 一次，用一次性的報表腳本（`sdl_link_report.cmake`，`CMAKE_PROJECT_TOP_LEVEL_INCLUDES`，不進 repo）列出連 SDL 的 target（`sdl_link_report.txt`）：`gyo_sdl_unattended_assertions`、`gyo_sdl_tests`、`gyo_sdl_window`、`gyo_sdl_window_tests`、`gyo_sdl_audio`、`gyo_sdl_gpu`、`gyo_sdl_gpu_adapter_tests`，全在 `plugins/sdl*`、靜態與 OBJECT 程式庫的都記成 `$<LINK_ONLY:…>`；另有 SDL 自己的 `SDL3-static`（`_deps`，根外）。和宣告第 5 節的推論一致，停止條件 (1)(2) 都沒碰到。

## 設計審查（Opus 5.5／high，general-purpose，唯讀）

沒有 blocker。處理：

- **改了**：
  - should 1（檔頭 BOM 讓第 1 行的 include 漏掉，Windows 是主戰場）：讀檔改 `utf-8-sig`，加正例。
  - should 2a（連結檢查認不出 `SDL3_<名>::`，和標頭那邊 `SDL3_` 字首不一致）：pattern 補上，合成專案加 `SDL3_image::SDL3_image` 的反例；突變 `sdlb-satellite-not-sdl`。
  - should 3（宣告第 1 節列的「`GYO::SDL` 本身不帶 SDL」沒有檢查）：檢查 `sdl` 列的 target（解開 alias）完全不連 SDL；突變 `sdlb-sdl-library-unchecked`。
  - nit 4（掃描 1 用「同名檔」判，宣告只給 3b；Plugin vendor 的同名檔會誤報）：掃描 1 只看旁邊解得到的檔或寫的路徑。
  - nit 5 的一部分：反斜線當 `/`（Godot `validate_includes.py:59-60` 的先例）。
  - nit 6：列根目錄的 OSError 也是結束碼 2。
  - nit 7：CMake 那邊一個 `engine/` 的 target 都沒走到是錯誤（對應 Python 的「`engine` 必須存在」）。
  - nit 8：自我測試的逾時 300 秒。
  - nit 10：`sdl.zh-Hant.md` 寫明 SDL 標頭的字首集合與掃描 1 的判法。
- **沒改，寫進 SDL-1「由每批的設計審查看」**：should 2b（經根外第三方 target 的 PUBLIC SDL 遞移；要追 alias 與 generator expression，超出宣告定的 SDL 連結名單）、nit 5 其餘（巨集或續行的 include、角括號裡的 `../`、`SDL3/` 不在開頭、IMPORTED target、直接寫路徑或 `-l`）。
- **沒改**：nit 8 的 ancestry 防循環沒有專屬的測試（照 OsDefinitionCheck 的寫法）；nit 9 的重複（宣告第 3 節：各守各的契約）。

## 純淨 Code Review（`pure-code-reviewer`，Fable 5.2／high）

定義是「不讀 guard 與設定」，這批的 7 個檔裡它只審了搬走的標頭（連同它的實作與四個 `TestMain.cpp`），guard 的 Python 與 CMake 都沒有讀；guard 的邏輯由設計審查看。結論：沒有 bug。它的建議（五個 `TestMain.cpp` 的檢查改成一個共用的 main、include 帶路徑、測試符號換 namespace、案名前綴）是搬移之外的既有結構；「include 帶路徑」和使用者的 Q1 A（寫法不變）不同，沒做，列在合併前核准資料。

## 測試與突變

本機（Intel Mac，`test` preset，`GYO_PLUGINS=ALL`；另一張卡的突變同時在跑；證據 `build/evidence/gyo2-sdl-boundary-scans/`）：

- `plugin_boundary.guard_selftest` 25 案、連結檢查的自我測試（當時叫 `cmake.SDLLinkCheck`）13 個 configure，加上 `plugin_boundary.guard`、`os.boundary_guard(_selftest)`、`naming.guard(_selftest)`：7／7 通過（`ctest_final.txt`）。
- **突變 `sdlb-*` 12／12 killed**（`mutations_final.txt`；審查後的最終版重跑一次全部）。configure 的 2 條（`sdlb-link-public`、`sdlb-link-outside`）的基準 target 是 `gyo_base_tests`（runner 的基準要跑 target 的執行檔，第一次寫成函式庫 `gyo_timeline` 時基準報找不到執行檔，改掉）。跑完 `git status` 只剩本批的改動。D184：本批只加新的檢查與一個標頭的位置，別的突變的 find 與殺它的測試都沒動，不跑其他。
- 搬移後 5 個 SDL 測試執行檔（`gyo_sdl_tests`、`gyo_sdl_audio_tests`、`gyo_sdl_window_tests`、`gyo_sdl_gpu_tests`、`gyo_sdl_gpu_adapter_tests`）建置成功；`ctest -R ^sdl -LE gpu` 20／21 通過，沒跑的 `sdl_window.example` 是範例程式沒建（這一跑只建了測試執行檔；它沒有測試的 main、不 include 這個標頭）（`build_sdl_tests.log`、`ctest_sdl.txt`）。

## L1

- **第 1 次**（`aae1ff90b`，run 48091736420）：windows-x64、macos-arm64 綠；linux-x64 的建置、CPU 測試、shader、GPU 都綠，只有 core 步驟（SDL-2）失敗：`build/ci/common/plugin_removal.py remove` 報 `tests/common/cmake/SDLLinkCheckTests.cmake`、`tests/common/plugin_boundary/SDLLinkCheck.cmake` 「still names the removed Plugin 'sdl'」。SDL-2 的守衛不准 `sdl*` 目錄外的 CMake 檔寫被拿掉的 Plugin 名字；連結檢查要照登記檔挑 `sdl` 列，一定會寫這個名字。
  - 比過：改 `plugin_removal.py` 放行（動別的守衛，宣告的停止條件 (3)）；把名字拆開寫（規避守衛）；移到 `plugins/sdl/tests/`。
  - 取移動：沒有 `sdl*` 時 SDL 不會被抓、沒有東西可連，檢查也沒有對象；「Plugin 的測試在它的目錄、跟著列走」（SDL-2）。宣告放 `tests/common` 的理由（掃描 1、3a 拿掉之後也要跑）只適用 Python 的掃描，它留在 `tests/common/plugin_boundary/`。CTest 名字照 Plugin 測試的規則改成 `sdl.link_check`。和核准的配置不同處列在合併前核准資料。
- 移動後本機：`sdlb-*` 12／12 killed（`mutations_after_move.txt`），`plugin_boundary.guard`、`plugin_boundary.guard_selftest`、`sdl.link_check` 3／3；`plugin_removal.py copy --family sdl` 通過，拿掉 `sdl*` 的樹上 `plugin_boundary.guard` exit 0。
- **第 2 次**（`d91d43c2c`，run 48101628544）：三平台綠。`plugin_boundary.guard`、`plugin_boundary.guard_selftest`、`sdl.link_check` 在 linux-x64、macos-arm64、windows-x64 都跑過、通過（三平台都以 `GYO_PLUGINS=ALL` configure，configure 時的連結檢查都跑到）；linux 的 core 步驟（拿掉 `sdl*`）裡 `plugin_boundary.guard`、`plugin_boundary.guard_selftest` 照跑、通過，`sdl.link_check` 跟著 `sdl` 不在。
