<!-- batch: v2-sdl-boundary-scans -->
# SDL 與層的界線掃描：事前宣告（`v8-arch-gyo2-sdl-boundary-scans`）

任務卡，2026-12-08。修訂 0：寫完，交主會話給使用者核准（動工前核准）。作者 Opus 5.5／high。

由來：

- [SDL 總宣告](sdl-declaration.zh-Hant.md)第 9.1 節「AGENTS §3 的守衛時期」：三個掃描原本排在「子批 K 的 scenario 通過後」。
- [工具移植宣告](tools-port-declaration.zh-Hant.md)第 13.3 節第 1 點：K 取消，觸發點改成「工具 T0 合併後」，另開小卡（主會話 12-04 照辦，HANDOFF `v8-arch-gyo2-1204-approve-428-416`）。
- T0（#434）2026-12-08 合併進 gyo2（`1c9a7bba2`，HANDOFF `v8-arch-gyo2-1208-merge-434`）：觸發點到了。

這份宣告只定三個掃描。**現有程式有一處不合 SDL-1 的字面**（第 5 節），卡片沒有改，交使用者決定（第 9 節 Q1）。

---

## 1. 三個掃描守的契約

只檢查已經寫明的契約（AGENTS §3「誤用不加守衛」；這三條是寫明的契約，不是防誤用，工具宣告第 13.3 節第 1 點已判過）。

| # | 掃描 | 契約原文（摘） | 出處 |
|---|---|---|---|
| 1 | `engine/` 不 include `plugins/` 的檔案 | 「Engine 不 include `plugins/`，Module 不依賴 Plugin」 | [sdl.zh-Hant.md](sdl.zh-Hant.md)第 1 節（行 13）；AGENTS §1.3（下層不參照上層）；總宣告第 9.2 節第 1 條「Engine 不參照 Plugin」 |
| 1' | `engine/` 不 include SDL 的標頭 | 「`engine/` 底下沒有 SDL」 | SDL-1（[sdl.zh-Hant.md](sdl.zh-Hant.md)行 216）；總宣告第 9.2 節第 1 條（B'） |
| 2 | SDL 只被 `plugins/sdl*` 的 target 以 PRIVATE 連結（configure 時） | 「SDL3 對 `sdl*` 的 target 都是 PRIVATE 連結；`GYO::SDL` 本身不帶 SDL」；「名單照登記檔產生、不手寫」 | SDL-1；總宣告第 9.1 節 |
| 3a | SDL 的標頭只被 `plugins/sdl*` 的 `src/adapters/sdl/`、`tests/adapters/sdl/` 底下的檔案 include | 「`SDL3/` 的標頭只被 `plugins/sdl*` 的 `src/adapters/sdl/` 與 `tests/adapters/sdl/` 底下的檔案 include」 | SDL-1；AGENTS §1.4 |
| 3b | adapter 目錄外的檔案不 include adapter 目錄裡的檔案 | 「adapter 目錄外的檔案不 include adapter 目錄裡的任何檔案——adapter 給 System 用的介面標頭放在 adapter 目錄外」 | SDL-1；總宣告第 9.1 節「兩條合起來，直接 include 的掃描就涵蓋遞移」 |

**1' 併進 3a**：3a 對整個 repo 成立，`engine/` 的 SDL 標頭一定被 3a 抓到；另寫一條是重複的判定。報告的訊息對 `engine/` 底下的命中另外註明「`engine/` 底下沒有 SDL」（SDL-1），讓看的人知道碰到哪一句。

**判定的細節**（卡片照契約字面判的；核准時一併確認，第 9 節）：

- **`plugins/sdl*` 是哪幾列**：讀 `config/plugins.csv`，名字是 `sdl` 或以 `sdl_` 開頭的列，取它的 `dir`（今天是 `sdl`、`sdl_window`、`sdl_audio`、`sdl_gpu`）。照契約的字面「`sdl*`」，不照依賴推（依賴 `sdl` 的列今天剛好同一組）；名單照登記檔產生、不手寫（第 9.1 節原句）。掃描 2 與 3 用同一份名單。
- **SDL 的標頭**：include 的路徑以 `SDL3/`、`SDL2/`、`SDL3_`（SDL 的衛星函式庫，如 `SDL3_shadercross/`）開頭，或整個名字是 `SDL.h`、`SDL_*.h`。和 `authority_scan_rules.json` 的 ZS1（行 26、35-40）同一組字首，只是那邊只掃寫決定資料的檔案。
- **include 怎麼解析**：引號與角括號兩種都讀；`#include`、`#import`、`#include_next`（沿用 `tests/common/support/source_text.py` 的 `DIRECTIVE`、`TARGET`，先遮掉註解與字串）。相對路徑（`"../../plugins/…"`）先對著該檔的目錄解成 repo 內的路徑再判（同 Godot `misc/scripts/validate_includes.py:65-79` 把相對 include 換成從根起算的路徑）。
- **3b 的「adapter 目錄裡的檔案」**：(1) 相對路徑解得到的，看解出的路徑；(2) 解不到的（經 include 目錄找的，例 `"UnattendedAssertions.hpp"`），在原始碼根裡找路徑以它結尾的檔案：**找到的全都在 adapter 目錄裡**就算命中；有一個在 adapter 目錄外就不判（文字掃描不知道 target 的 include 目錄，同名檔的歧義交設計審查，第 7 節）。今天 adapter 目錄裡的四個標頭在 repo 裡都只有一份。
- **掃哪些檔**：`build/cmake/GyoSourceRoots.txt` 的全部根（`source_roots()`，和 os 守衛同一份），副檔名是 `source_text.SUFFIXES` **再加 `.m`、`.mm`**——`sdl_gpu` 的 `MetalLayer.mm`、`MetalLayerTests.mm` 有 include SDL，共用的 `SUFFIXES` 沒有這兩個（只在這個掃描加，不改共用檔：改了會改到 kernel、orchestration、naming 三個守衛的範圍）。`engine` 必須存在且有原始碼，否則是錯誤（不是「零命中」）；`plugins/` 可以不存在（SDL-2：整組拿掉之後照樣通過）。
- **掃描 2 的範圍**：主建置的 target 圖。`plugins/sdl_gpu/shader_tool` 是 ExternalProject 另外 configure 的主機專案，不在主建置的圖裡，掃描 2 看不到；它裡面的 `gyo_host_shadercross`（`Dependencies.cmake:118`）是第三方 SDL_shadercross 的 target，`PUBLIC` 連 SDL 是因為 SDL_shadercross 的公開標頭本身 include SDL，唯一的使用者是 adapter 目錄裡的 `ShaderTool.cpp`。卡片把它當成第三方自己的 target（同 SDL3 自己的 target），不算違反；它的原始碼仍受掃描 3 管。

---

## 2. 放哪裡、怎麼跑

新目錄 `tests/common/plugin_boundary/`（只讀原始碼與 target 圖，不擁有任何單位；放 `tests/common`，不放 `plugins/sdl/tests`：掃描 1 與 3a 在 SDL 整組拿掉之後也要跑）。

| 掃描 | 形式 | 檔案 | CTest |
|---|---|---|---|
| 1、3a、3b | Python 文字掃描（同 `os_boundary_guard.py`、`naming_guard.py` 的形） | `plugin_boundary_guard.py` | `plugin_boundary.guard`（`python -B … --root <repo>`）；自我測試 `plugin_boundary.guard_selftest`（`test_plugin_boundary_guard.py`，暫存目錄的合成樹） |
| 2 | CMake，configure 結束時（`cmake_language(DEFER DIRECTORY ${CMAKE_SOURCE_DIR} CALL …)`，同 `ExpectLinks.cmake` 與各 Module 的 `gyo_expect_*_links`） | `SDLLinkCheck.cmake` | 違反就 `FATAL_ERROR`，configure 失敗；自我測試 `cmake.SDLLinkCheck`（`tests/common/cmake/SDLLinkCheckTests.cmake`，`cmake -P` 在暫存目錄 configure 合成的小專案，同 `ProcessCodePageTests.cmake`） |

**掃描 2 怎麼判**：從頂層目錄沿 `SUBDIRECTORIES` 走（同 `OsDefinitionCheck.cmake` 的走法），每個 target 讀 `LINK_LIBRARIES` 與 `INTERFACE_LINK_LIBRARIES`；有一項提到 SDL 的 target（`SDL3::…`、`SDL3-static`、`SDL3-shared`，含包在 generator expression 裡的）就檢查：

- (L1) target 的 `SOURCE_DIR` 在登記檔名單的 `plugins/<dir>/` 底下；`SOURCE_DIR` 不在任何原始碼根底下的 target（FetchContent 抓來的 SDL3 自己）不看。
- (L2) 出現在 `INTERFACE_LINK_LIBRARIES`、又不是 `$<LINK_ONLY:…>` 包著的＝PUBLIC 或 INTERFACE 連結，命中。靜態函式庫的 PRIVATE 連結會以 `$<LINK_ONLY:…>` 出現在 `INTERFACE_LINK_LIBRARIES`（`ExpectLinks.cmake` 已照這個拆），不算。

只在 `BUILD_TESTING` 時跑（`tests/common` 才會加入；和現有的連結檢查一樣）。L1 三平台都以 `GYO_PLUGINS=ALL` configure（`build-and-validate.yml:174`、`cross-platform.yml:216`），所以三個平台都會帶 SDL 跑到這個檢查；Linux 的 SDL-2 步驟（拿掉 `sdl*`）跑的是沒有 SDL 的情形，檢查照樣通過。

**跨平台、不吞錯誤**：只用 Python 與 CMake，不用 shell 的 grep（記憶 `grep-p-macos`）。Python 的掃描：讀檔用 UTF-8 strict，讀不了或解碼失敗是錯誤（結束碼 2，印檔名），不跳過；登記檔缺欄位、`engine/` 不存在都是錯誤。stderr 不丟。

---

## 3. 和 `tests/common` 已有的檢查的關係

先查過，沒有一個檢查做同一件事；有部分重疊的，各守各的契約，**不拿掉也不改**：

| 已有的 | 它守的 | 和這批的關係 |
|---|---|---|
| `os/os_boundary_guard.py` R5 | `engine/core/os` 不 include SDL（os.md DI 5） | 範圍是 3a 的子集；契約不同（os 層不依賴任何函式庫），留著 |
| `authority_scan/` ZS1 | 寫決定資料的檔案不 include SDL（決定性） | 只掃登記的檔案；契約不同，留著 |
| `GyoUnitRegistry.cmake:181` 的 `FATAL_ERROR` | 登記檔裡 Module 不依賴 Plugin | 登記檔層級；掃描 1 是原始碼層級（相對路徑或漏出來的 include 目錄繞得過登記檔），互補 |
| 各 Module 的 `gyo_expect_links`（`audio`、`base`、`camera`…） | 該 Module 的連結剛好是列出的那幾個 | 只管有寫的幾個 Module；掃描 2 管整張圖、只看 SDL |
| `ci/test_plugin_removal.py`、`cmake.PluginSelection` | SDL-2（拿掉也成立、沒選不抓） | 行為面；這批是原始碼與連結面 |

**目錄 glob 沒有縮小覆蓋**（記憶 `move-files-check-guard-globs`）：掃描 1 掃整個 `engine/`；3a、3b 掃 `GyoSourceRoots.txt` 的七個根（含 `examples`、`build/acceptance`、`tests`），不是 `plugins/sdl*` 而已；掃描 2 走整張 target 圖。副檔名比共用的多 `.m`、`.mm`（第 1 節）。

---

## 4. 成熟方案怎麼守模組界線

| 做法 | 怎麼守 | 對這批 |
|---|---|---|
| Bevy（主參考） | 界線就是 crate：`bevy_winit` 依賴 winit，別的 crate 的 `Cargo.toml` 不列 winit 就用不到；編譯器擋，不需要文字掃描。`deny.toml:96-111` 的 `[bans]` 只用來擋重複版本 | C++ 沒有 crate 那種邊界：include 目錄和相對路徑都繞得過 target 圖，所以 1、3 要文字掃描；2 是 target 圖本身，對應 Cargo 的依賴圖 |
| cargo-deny 的 `bans.deny` ＋ `wrappers` | 「某個 crate 只准被這幾個 crate 直接依賴」 | 就是掃描 2 的形（SDL 只准被 `sdl*` 直接連結）。**未在本機原始碼確認**：`wrappers` 的語意是照 cargo-deny 的文件記憶，本機的 Bevy 與 bevy_replicon、bevy_hanabi 的 `deny.toml` 都沒有用到它 |
| Godot | `misc/scripts/validate_includes.py:65-79`：相對 include 解成從根起算的路徑；只有 `modules/`、`platform/` 內部准相對 include | 採用「先把相對路徑解開再判」，否則 `../../plugins/…` 會漏 |
| GYO 自己的 | `os_boundary_guard.py`（文字掃描、`source_roots()`、合成樹的自我測試、根不存在要報）；`ExpectLinks.cmake`（拆 `$<LINK_ONLY:…>`、configure 結束時檢查） | 兩個形都照用，不另發明 |

---

## 5. 現在的程式有沒有違反

用暫存的原型腳本（掃描 1、3a、3b 的規則；先在合成樹放四個正例確認都命中）掃了 `1c9a7bba2` 之後的樹（本分支 `f15c53dfc`）：

- **掃描 1**：沒有。`engine/` 裡出現的 `SDL_…` 都是註解（如 `MonotonicClock.hpp:13`、`RenderTextures.hpp:94`），掃描先遮掉註解，不會誤報。
- **掃描 3a**：沒有。SDL 的 include 全在 `plugins/sdl*/{src,tests}/adapters/sdl/`（含兩個 `.mm`）。
- **掃描 3b**：**有 4 處**，同一件事——`plugins/sdl/tests/adapters/sdl/UnattendedAssertions.hpp` 在 adapter 目錄**裡**，被 adapter 目錄**外**的四個 `TestMain.cpp` include（經 `gyo_sdl_unattended_assertions` 的 PUBLIC include 目錄，`plugins/sdl/tests/CMakeLists.txt:7`）：
  - `plugins/sdl/tests/TestMain.cpp:5`
  - `plugins/sdl_audio/tests/TestMain.cpp:5`
  - `plugins/sdl_gpu/tests/TestMain.cpp:5`
  - `plugins/sdl_window/tests/TestMain.cpp:5`

  （`plugins/sdl_gpu/tests/adapters/sdl/TestMain.cpp:5` 在 adapter 目錄裡，不算。）這個標頭本身不含 SDL 的型別（它的檔頭註解自己寫了），所以**SDL 沒有漏出去**；不合的是 SDL-1 第二句的字面「介面標頭放在 adapter 目錄外」。卡片沒有改，交 Q1。
- **掃描 2**（從 CMake 原始碼看，沒有 configure）：連 SDL 的是 `gyo_sdl_unattended_assertions`、`gyo_sdl_tests`（`plugins/sdl/tests`）、`gyo_sdl_audio`、`gyo_sdl_window`、`gyo_sdl_window_tests`、`gyo_sdl_gpu`、`gyo_sdl_gpu_adapter_tests`，全在 `plugins/sdl*`、全是 PRIVATE。主建置以外的 `gyo_host_shadercross` 見第 1 節最後一點。實際的 target 圖在實作時 configure 一次確認。

---

## 6. 正例、反例、突變

**自我測試（正例＝要命中、反例＝不准命中）**，在暫存目錄的合成樹或合成專案裡：

| 掃描 | 正例 | 反例 |
|---|---|---|
| 1 | `engine/x.cpp` 以引號、角括號、相對路徑（`../../plugins/…`）include `plugins/` 的檔 | `engine/` include 自己的檔、`engine/` 的註解與字串裡寫 `plugins/`、`#include <SDL3/…>` 寫在註解裡 |
| 3a | `engine/`、`games/`、`plugins/sdl_x/src/`（adapter 外）、`plugins/cvtt/src/adapters/sdl/`（不在名單的列）include `SDL3/…`；`.mm` 裡的 include；`SDL.h`、`SDL3_shadercross/…` | `plugins/sdl_x/src/adapters/sdl/a.cpp`、`plugins/sdl_x/tests/adapters/sdl/a.mm` include `SDL3/…`；登記檔多一列 `sdl_extra` 時它的 adapter 目錄准 include（名單照登記檔） |
| 3b | adapter 外的檔以 `"adapters/sdl/T.hpp"`、相對路徑、只寫檔名（全 repo 只有 adapter 裡有這個名字）include adapter 裡的檔 | adapter 裡的檔互相 include（含 `tests/adapters/sdl` → `src/adapters/sdl`，今天的 `FileDialogTests.cpp:21`）；同名檔在 adapter 外也有一份時不判 |
| 錯誤 | — | `engine/` 不存在、讀不了的檔、登記檔沒有 `dir` 欄 → 結束碼 2，不是 0 |
| 2 | 合成專案：`plugins/sdl_x` 的 target `PUBLIC` 連 SDL；`INTERFACE` 連；`engine/m` 的 target `PRIVATE` 連；名單外的 `plugins/cvtt` 連 | `plugins/sdl_x` 的靜態函式庫 `PRIVATE` 連（`$<LINK_ONLY:…>`）、執行檔 `PRIVATE` 連；SDL 自己的 target（`SOURCE_DIR` 在根外）`PUBLIC` 連別的 SDL target |

**突變**（加進 `docs/architecture/target/v2/scripts/sdl_mutations.json`，代號 `sdlb-*`；用 `tests/common/mutation/run_mutations.py`；**只有檢查失敗且訊息符合 `expect` 才算 killed**）：

| 代號 | 改哪裡 | 誰要抓到 |
|---|---|---|
| `sdlb-engine-includes-plugin` | `engine/` 的一個 `.cpp` 加 `#include "plugins/sdl_window/SDLWindowPlugin.hpp"` | `plugin_boundary.guard`（掃描 1） |
| `sdlb-engine-relative-plugin` | 同一檔改成相對路徑 include `plugins/sdl/include/plugins/sdl/ClockPair.hpp` | 同上 |
| `sdlb-engine-sdl-header` | `engine/` 的一個 `.cpp` 加 `#include <SDL3/SDL_timer.h>` | 同上（掃描 3a，訊息註明 `engine/`） |
| `sdlb-sdl-outside-adapter` | `plugins/sdl_window/src/SDLWindowPlugin.cpp` 加 `#include <SDL3/SDL.h>` | 同上（3a） |
| `sdlb-adapter-header-outside` | `plugins/sdl_gpu/src/SDLGPUPlugin.cpp` 加 `#include "adapters/sdl/MetalLayer.hpp"` | 同上（3b） |
| `sdlb-mm-not-scanned` | 掃描拿掉 `.mm` | `plugin_boundary.guard_selftest` |
| `sdlb-relative-not-resolved` | 掃描不解相對路徑 | `plugin_boundary.guard_selftest` |
| `sdlb-link-public` | `plugins/sdl_window/CMakeLists.txt` 把 `SDL3::SDL3-static` 移到 `PUBLIC` | configure 失敗（`expect_build_failure`，掃描 2 的 L2） |
| `sdlb-link-outside` | `engine/` 的一個 Module 的 CMake `PRIVATE` 連 `SDL3::SDL3-static` | configure 失敗（L1） |
| `sdlb-link-only-as-public` | 檢查不拆 `$<LINK_ONLY:…>` | `cmake.SDLLinkCheck` |

每個掃描至少一條改「被守的程式」的突變（不只改掃描自己）。估時：Python 的 7 條每條數秒；configure 時的 2 條要先建一棵帶 SDL 的測試樹並重 configure，本機（Intel Mac，另一張卡在跑突變）估 30～60 分鐘；全部遠低於 8 小時。

---

## 7. 不做的事

- 不改 `tests/common/support/source_text.py`（共用的副檔名表；多 `.m`、`.mm` 只在這個掃描裡）。
- 不拿掉或改寫 os 守衛 R5、authority 的 ZS1、各 Module 的 `gyo_expect_links`（第 3 節）。
- 不判「adapter 目錄外前置宣告 SDL 的型別」與 3b 的同名檔歧義：文字掃描判不了，照 SDL-1 原文由每批的設計審查看。
- 不加排除清單（今天沒有要豁免的；os 守衛 R4 的先例「不加排除機制」）。Q1 不選 A 的話才回頭談。
- 不改 HANDOFF（主會話記）；不改 SDL 總宣告與工具宣告的本文（當時的紀錄）。

---

## 8. 實作批

**上段**（守的是 Design Invariant SDL-1 與層的界線；navigator 的「Design Invariants…的判斷」）。

```text
v8-arch-gyo2-sdl-boundary-scans ── 實作 Opus／high（作者本人）
├─ 掃描 1、3（Python）＋自我測試＋CTest
├─ 掃描 2（CMake，configure 結束時）＋自我測試 cmake.SDLLinkCheck
├─ Q1 的處理（照使用者選的）
├─ 突變 sdlb-*（10 條）
├─ 文件：sdl.zh-Hant.md 的 SDL-1「守衛」改成實際的檢查與突變；dev_log
├─ 設計審查 ── Opus／high（審查者）
└─ 純粹 Code Review ── pure-code-reviewer（Fable／high）
```

- 模型／檔位：實作者 Opus／high；審查者 Opus／high（navigator：ultracode 與純粹 Code Review 以外的審查是 Opus）；純粹審查者 Fable／high；檢證者（改判定時）跟實作者。主會話的模型不變。
- 估時：5～7 小時（含 L1 等待）。時間盒子：超過 10.5 小時，或單一問題超過 2 小時，停下回報。
- 停止條件：(1) 實作後的掃描在現有程式找到第 5 節以外的違反——停，列出來交使用者，不順手修；(2) 掃描 2 configure 出來的 target 圖和第 5 節的推論不同（多出連 SDL 的 target）——同 (1)；(3) 要改共用的 `source_text.py` 或別的守衛才能做下去——停，回報。
- 完成條件：L1 三平台綠（`plugin_boundary.guard`、`plugin_boundary.guard_selftest`、`cmake.SDLLinkCheck` 都在三平台跑過；掃描 2 在三平台的 configure 都跑到）；突變 `sdlb-*` 10/10 killed（突變只在本機跑：Python 的與 configure 的都不靠平台）；dev_log 與這批在同一個變更提交；合併前核准資料交主會話。
- PR：一個（這份宣告＋實作），base `gyo2`。

---

## 9. 交使用者

### Q1：`UnattendedAssertions.hpp` 在 adapter 目錄裡、被目錄外 include（第 5 節）

| 選項 | 內容 | 代價 |
|---|---|---|
| **A** ← 建議 | 這個 PR 裡把標頭搬到 adapter 目錄外（例：`plugins/sdl/tests/support/UnattendedAssertions.hpp`），`gyo_sdl_unattended_assertions` 的 PUBLIC include 目錄跟著改；四個 `TestMain.cpp` 的 include 寫法不變（只寫檔名） | 動 `plugins/sdl/tests` 的一個檔、一行 CMake、幾行註解 |
| B | 改 SDL-1 第二句，准 adapter 目錄裡放「不含 SDL 的」標頭 | 掃描要沿 include 遞移看「有沒有含 SDL」；SDL-1 定成兩句簡單的直接 include 規則，就是為了不用遞移（總宣告第 9.1 節） |
| C | 掃描加一個例外清單放這個檔 | 為一個放錯位置的檔加排除機制；os 守衛 R4 的先例是不加 |

建議 A：這是 SDL-1 原文已經寫好的做法（介面標頭在 adapter 目錄外、實作在裡面），照做即可，SDL 本來就沒有漏出去，改動最小。

### 核准時一併確認的（卡片照字面判的，不另開題）

1. 「`plugins/sdl*`」＝登記檔裡名字是 `sdl` 或 `sdl_…` 的列（第 1 節）。
2. 1' 併進 3a（第 1 節）。
3. 掃描 2 只看主建置的 target 圖；`shader_tool` 主機專案裡第三方的 `gyo_host_shadercross` 的 PUBLIC 連結不算違反（第 1 節最後一點）。
4. 新目錄 `tests/common/plugin_boundary/`（第 2 節）。

### 要不要先做敵對式檢查

這份宣告的判定都照 SDL-1 與總宣告的字面，範圍小。使用者要的話，交一個 Opus／high 的敵對式檢查者（只給這份宣告與第 1 節列的出處，不給卡片的推論），處理完再核准。
