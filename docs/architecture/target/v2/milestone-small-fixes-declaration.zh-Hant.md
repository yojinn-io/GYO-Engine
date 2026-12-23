<!-- batch: v8-arch-gyo2-milestone-small-fixes -->
# 里程碑清點出的三件小修正：事前宣告（`v8-arch-gyo2-milestone-small-fixes`）

日期：2026-12-23。任務卡（GYO2 主會話開的卡），作者 Opus 5.6。基準 `64d6c2023`。
**狀態：第 1、3 項動工前已核准（主會話，2026-12-23）。第 2 項不在這批做**：改期到 `v8-product-pvp-settings-page` 的開發者模式 PR 動工前，那會是第一個裝日誌的產品，Q1 到時由使用者定；登記由主會話做。第 1.2、2.2 節留作那時的查證，第 3～6 節裡「選 A」的部分這批不適用。

核心（主會話的 brief）：里程碑清點〈後續小事〉時判成缺陷的三列，用一個 PR 修完。第 1 項是測試、第 2 項是機制、第 3 項是文件。

## 1. 三件的現況與成因

### 1.1 `ui.appearance` 在 Windows 偶發失敗（清點列 164）：測試的錯，成因已重現

- 機制：重新載入時，檔案的「修改時間＋大小」和上次讀的一樣就不讀（`AssetStore.cpp:940-947`）。測試把 `#00FF00` 改寫成 `#0000FF`，大小相同，又沒有推進修改時間（`AppearanceTests.cpp:168-177`）。兩次寫入落在檔案時間的同一格時，第二次就被當成沒變。
- 重現（Mac，沿用已建好的測試執行檔，只注入 `stat` 系列函式，把修改時間往下取整）：

  | 時間粒度 | 結果 |
  |---|---|
  | 不注入；注入但不取整 | 各 1 次，都通過 |
  | 1 ms | 40 次都通過 |
  | 15.625 ms | 40 次裡 30 次失敗 |
  | 100 ms | 40 次裡 37 次失敗 |
  | 1 s | 1 次，失敗 |

- 1 s 那次失敗的三個斷言（`blue`、`tint == blue`、`images[0].tint == blue`）和 2026-12-12 Windows L1 失敗的三個相同。
- 沒有直接量的：Windows runner 當時的檔案時間粒度。Mac 的重現證明「粒度粗就會這樣失敗」，不證明那一次的粒度是多少。
- 產品的已知限度（不改）：同大小的改寫和上一次讀的那一版落在同一格時，產品也看不到。這是用時間戳判斷的固有限度；`ReloadTests.cpp:22-31`、`WatchTests.cpp`、`AuthorOverlayTests.cpp`、`PipelineWorldTests.cpp` 都已在測試裡推進時間避開。

### 1.2 Windows 上別的執行緒 `std::terminate` 沒有紀錄（清點列 242）：成立，但早已寫成限度

- MSVC 的 terminate 處理器每執行緒一份：
  - Microsoft Learn〈set_terminate (CRT)〉：「terminate functions are maintained separately for each thread.」（<https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/set-terminate-crt>）
  - UCRT 原始碼（GitHub 鏡像 `huangqinjin/ucrt`，非微軟官方頁）：`misc/terminate.cpp` 存進該執行緒的 `ptd->_terminate`，沒設時是 `abort`。
- `Install` 只在呼叫它的執行緒設（`Logger.cpp:256`），所以別的執行緒直接 abort、檔裡沒有那一筆。Linux、macOS 是整個行程一份，沒有這個問題。
- **和清點的判定不同的兩點**：
  1. 這不是漏掉的缺陷。[logging.zh-Hant.md](logging.zh-Hant.md) LG-2 的「不保證」已寫明，並寫「要的話由起執行緒的地方另裝，`engine/core/threads` 的事」。修它就是把這條保證放寬的部分收回來，要改條文。
  2. **目前沒有任何遊戲或工具裝日誌**：`games`、`tools`、`plugins` 裡沒有呼叫 `Logging::Install` 的地方（只有測試）。所以現在修，兩個遊戲的行為都不會變；要等產品裝日誌才有效果。

### 1.3 發版文件和實際不符（清點列 496）：成立

- `build/acceptance/object_fps_pvp/` 不存在；`load_release_evidence("object_fps_pvp")` 與 `object_connect` 都回空。兩項宣告在 `a8387b7a7`（GYO2 刪舊產品）時一起刪掉。
- 照 10.6 節做會失敗：沒有項目的 train 填了 `l4_evidence`，`validate_evidence_reference` 回「l4_evidence is not used by train …; leave the field empty」。文件說「省略會失敗」，實際相反。

## 2. 做法

### 2.1 第 1 項

`AuthorWorld::Change` 寫完檔後推進修改時間，每次比前一次更晚（照 `ReloadTests.cpp` 的 `Rewrite`），註解寫理由。不動 `AssetStore`。

### 2.2 第 2 項：Q1（使用者定）

遊戲的例子：Windows 上，背景讀素材的執行緒丟出沒人接的例外，遊戲直接關掉。日誌檔裡要不要留下「為什麼關掉」那一筆？

- **Q1-A（建議）：`RoleThread` 起執行緒時，把起它的那條執行緒的 terminate 處理器帶過去。**
  - 改 `RoleThread.cpp` 幾行：`Start` 先取 `std::get_terminate()`，新執行緒開始時若不同就設上。沒有平台分支；Linux、macOS 上兩者本來就相同，不會有動作。
  - 不加函式、不改簽名，作者不用多做一步。`threads` 不認得日誌，依賴方向不變。`WorkerPool` 建在 `RoleThread` 上，一起涵蓋。
  - 條文：LG-2「不保證」的最後一段改成「`Install` 之後經 `RoleThread`／`WorkerPool` 起的執行緒有那一筆；其他執行緒沒有」。`RoleThread.hpp` 的註解加一句。
  - 涵蓋不到：`Install` 之前起的執行緒（含日誌檔自己的寫者，它在設處理器之前就起了）、直接用 `std::thread` 的（`os` 的檔案監看、PvP 用戶端的心跳監看）、第三方函式庫的執行緒。
- **Q1-B：Windows 上另接行程共用的 `SIGABRT`。**
  - 每條執行緒都涵蓋，含第三方。UCRT 裡 `SIGABRT` 的處理器是整個行程一份，`abort` 時有設才呼叫。
  - 代價：所有 `abort()` 都會進來，斷言、已經記過的 terminate 都要去重；會和作者或測試框架自己的 `SIGABRT` 處理器搶；LG-2 目前寫明訊號不保證，條文改得更多。那時讀不讀得到例外的內容，沒有查證。
- **Q1-C：不改，維持 LG-2 寫明的限度。** 這一列結案，產品要裝日誌時再看。

建議 A 的理由：LG-2 當初就指定修在起執行緒的地方，改動小，涵蓋 Engine 提供給作者的兩種執行緒。選 C 也合理，因為現在沒有產品裝日誌。別家：手邊的 Godot 在 Windows 的當機處理器接的是 `SIGSEGV`／`SIGFPE`／`SIGILL` 或 SEH（`crash_handler_windows_signal.cpp:447-449`），沒有設 terminate 處理器，沒有可以直接照抄的做法。

選 A 時的測試（先紅後綠）：
- `TerminateProbe` 加兩種情形：角色執行緒裡直接 `std::terminate()`，以及角色執行緒的本體丟 `std::runtime_error`。沿用現有的 `TerminateProbe.cmake`：恰好一筆 `Fatal`，並交回之前的處理器。
- **Mac、Linux 上重現不了**（處理器是行程共用，修之前就會過），只能靠 Windows L1：先推只有測試的 commit，預期 windows-x64 紅、linux-x64 綠；再推修正，預期全綠。兩次 run id 都寫進核准頁。
- 突變：拿掉帶過去的那一行，在 Linux 主機上一定存活（等價）。核准頁照實分類，不為它加清單條目，由上面那次 Windows 紅燈證明測試守得住。

### 2.3 第 3 項

兩個語言版本同步改，不動程式：
- 第 8 節：改成目前沒有遊戲宣告項目，`object_fps_pvp` 與 `object_connect` 的 `l4_evidence` 都留空，填了會在第一個 job 失敗。機制的說明保留。
- 10.5 節步驟 2：「tools 保持空白」改成「沒有宣告項目的 train 保持空白」。
- 10.6 節：改成「遊戲有宣告項目時才用」，範例的遊戲與項目用佔位名；另寫現在發佈 `object_fps_pvp` 時不帶 `l4_evidence` 的指令。
- 第 2、10.4、10.6 節裡 `object_fps_pvp` 的 Go 服務壓縮檔名：`gateway` 改成 `services`（設計審查的發現；`games/object_fps_pvp/CMakeLists.txt` 宣告的 role 與線上 snapshot 的附件都是 `services`）。
- 要不要替 PvP 重新宣告實機項目是發版政策，不在這裡定。

## 3. 範圍與不碰

- 改：`tests/common/ui/AppearanceTests.cpp`、`docs/releasing.{zh-Hant,ja}.md`；選 A 時加 `engine/core/threads/` 的 `RoleThread.{cpp,hpp}`、`tests/common/logging/` 的 `TerminateProbe.{cpp,cmake}` 與 `CMakeLists.txt`、`logging.zh-Hant.md` 的 LG-2。
- 不碰：`AssetStore`、`Logger.cpp`、發版工具、〈後續小事〉的表（在 `claude/milestone-1-report` 改寫）。
- 預估 300 行以內，不拆 PR。

## 4. 判定

1. 用 2.1 的測試執行檔加同一個注入，1 ms、15.625 ms、100 ms、1 s 都通過（各 40 次）。
2. 選 A：Windows L1 先紅後綠，紅的只有新加的情形。
3. 兩個語言版本的第 8、10.5、10.6 節搜不到 `gui_visible_latency`、`physical_gpu_visual`（第 10.7 節 `my_game` 的宣告範例是一般例子，照留）；文件寫的行為和 `validate_evidence_reference` 一致。
4. 本機檢查與 L1 綠。

判定的變更：第 1 項不放寬斷言，只改測試準備資料的方式。第 2 項選 A 是收緊。

## 5. 停止條件

- 推進時間後，注入下仍有失敗 → 成因不完整，停。
- Windows 上修正後仍沒有那一筆，或本體丟例外時拿不到 `what()` → 停，回報 L1 輸出。
- 修第 2 項需要改公開簽名、在 `threads` 加平台分支，或作者要多做一步 → 停。
- 第 1 項需要改 `AssetStore` → 停。
- 時間盒：第 1、3 項不設（成因已查完）；第 2 項除實作外的查問題 2 小時，超過 3 小時停下回報。

## 6. 模型／檔位

| 項目 | 段 | 實作 | 審查 |
|---|---|---|---|
| 第 1、3 項 | 下段（測試與文件） | Opus 5.6／主會話檔位 | 設計審查 Opus／high |
| 第 2 項（選 A） | 上段（LG-2 是 Design Invariant） | Opus 5.6／主會話檔位 | 設計審查 Opus／high；純淨 Code Review Fable／high（Engine 的機構） |

選 C 時沒有機構的改動，純淨 Code Review 改用 Opus／high。

## 7. 證據

主 checkout `build/evidence/v8-arch-gyo2-milestone-small-fixes/ui-appearance-repro/`（注入的原始碼 `coarse.c`、修正前的輸出 `result.txt`、修正後的輸出 `result-after-fix.txt`）；審查報告與處置在同一批目錄的 `review/`；Windows 當時的 log 在 `build/evidence/v8-arch-gyo2-item-editor/l1-ui-appearance/`。
