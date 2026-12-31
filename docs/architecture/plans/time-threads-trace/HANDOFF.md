<!-- batch: old-architecture-plans-time-threads-trace -->
# 時間、執行緒與 Trace：交接

更新：2026-10-21。**狀態：TT-1 完成**（實作、L1、xhigh 審查與修正、L2（只記錄）；和消費端的第一個使用者同一個 PR #71 合併，`660310e`；L2 的量測程式留待之後的 PR）；**TT-2 完成**（2026-10-21，和消費端的第一個使用者同一個 PR #82 合併，`5ee499a`）。2026-10-08 由提出需求的消費端在其規劃批次中建立。
本文件是持續記錄器：每批開始、里程碑、停止時，與工作在同一變更中更新。依 D12 匿名。

## 閱讀入口

1. [進度與執行規則](README.md)。
2. [批次計畫](PLAN.md)：TT-1、TT-2 的範圍、驗收、Architecture Delta、停止條件。
3. 本文件：決策、消費端的壓力摘要、研究事實、未結事項。
4. 相關 Engine 計畫：[輸入與呈現](../input-and-present/README.md)（IP-3 的 SDL 事件時間戳換算依賴本計畫的時間基準）。

## 決策紀錄

| 日期 | 決策 | 來源 |
|---|---|---|
| 2026-10-08 | D27：Engine 建最小的角色執行緒（`GYO::Threads`：名稱、協作停止、優先級提示），不做執行緒池與排程器；Channels 不先統一；Job 系統等第一個平行運算的消費端出現時，建在 Threads 之上（worker 數＝核心數扣掉角色執行緒）。修訂輸入與呈現計畫的 D19：多角色的執行緒由本計畫提供，角色本身由消費端做 | 使用者 |
| 2026-10-08 | D28：本夾負責 Time、Threads、Trace（TT-1、TT-2）；SDL 隔離與顯示接續在輸入與呈現計畫（IP-3～IP-5） | 使用者 |
| 2026-10-08 | D29：`GYO::Time` 是獨立的 Base 層 target，並且是 Engine 的時間基準；`RuntimeLoop` 在 TT-1 改用它，只換時鐘來源，不改 loop 的語意。Waiter 採 latch，不收 `std::stop_token`；後端以相對期限加醒後重新檢查 | 使用者 |
| 2026-10-08 | 每個 Engine 子系統與它的第一個消費端放在同一個 PR；TT-1 的第一個使用者是消費端的模擬角色 | 使用者 |
| 2026-10-14 | 消費端 D76 的連帶：TT-2 的第一個消費端（日誌與診斷補強）移到消費端的下一個版本（重構版），紀錄格式和它的網路契約一起設計。TT-2 的範圍、檔位與 PLAN 不變，時點跟著第一個消費端。另外，輸入與呈現計畫的 IP-3（依賴 TT-2 的日誌 facade）的消費端也移到同一個版本 | 使用者 |

## 消費端的壓力摘要

提出需求的消費端是一個線上遊戲，有三個程序角色：繪製畫面的 Client、權威模擬的伺服器端、Go 的轉送程序。以下是它的盤點中與 Engine 有關的事實。數字未標「實機」的，是靜態分析。

- **時鐘**：
  - `engine/runtime/src/RuntimeLoop.cpp:34`、`:67`、`:74-94` 用 `steady_clock`。
  - `engine/render/backend/sdl_gpu/src/SdlGpuRenderDevice.cpp:936-951` 用 `SDL_GetTicksNS`。
  - `engine/asset/src/AssetWatcher.cpp:13-27`、`:171` 用 `system_clock`。
  - Engine 沒有公開的時鐘型別（`RuntimeLoop.hpp:39` 的 `Clock` 是 private）。
- **等待**：
  - Engine 內沒有任何 sleep、等待原語或執行緒（只有 `SdlGpuRenderDevice` 記錄擁有者執行緒）。
  - 消費端的等待：
    - 伺服器端的 Tick：相對的 `condition_variable_any::wait_for`（`apps/object_fps_pvp/src/Pvp/MatchRuntimeHost.cpp:288-296`）。
    - IPC：每輪 1 ms 的 `sleep_for`（`IpcHost.cpp:327`）。
    - Client 網路：每輪 2 ms（`ClientConnection.cpp:594-597`）。
    - 紀錄寫出：每 20 ms（`MovementTraceWriter.hpp:27`）。
    - Client 主迴圈：`SDL_Delay(10)`（`apps/object_fps_pvp/src/Pvp/PvpApplication.cpp:1162`）。
  - 9 個驗收迴圈各自以 `sleep_until` 或 `SDL_DelayNS` 計時。
- **晚醒（實機，macOS Intel）**：
  - 伺服器端 Tick 間隔 P99 23.5 ms、最大 47.5 ms（LAN 場次，14.5 分鐘）。
  - 主機有 4 ms／8 ms 兩種狀態，8 ms 狀態才是常態（量測場次的 75～92%）。
  - 同時刻 `sleep_until` 晚 4～8 ms、`SDL_DelayNS` 晚約 1～2 ms。
  - 1～2 ms 的短輪詢本身準確（P99 ≤2.2 ms）；Windows Client 的 2 ms 輪詢 P99 為 2.97／6.45 ms（實機）。
- **固定步**：`FixedTickRuntime` 的累加器保留餘數，格點實際上是絕對的（伺服器端長時間量到 60.00002 Hz）；但伺服器端以相對等待接在 Advance 後面，晚醒被當成補步吸收，沒有紀錄。
- **執行緒**：
  - 消費端有 4 個執行緒 owner（Client 網路、伺服器端 Tick、IPC、紀錄寫出），驗收另有寫出器。
  - 停止方式有 stop_token、旗標、20 ms 輪詢三種；沒有名稱與優先級。
  - `std::jthread` 讓消費端的 CMake 在 AppleClang 加了 `-fexperimental-library`（`apps/object_fps_pvp/CMakeLists.txt:30-32`）。
- **紀錄**：消費端的關鍵量測數字都要從逐筆的移動紀錄離線重建；Engine 的慢 acquire 日誌用另一個時鐘，與其他紀錄對不上時間。
- 證據：`build/target/_build/test/logs/engine-time-platform-inventory-20261008/`（`files.sha256` 的 SHA-256 `3f2822ba4368242ef486dccd5ad9bbde5d0e01dca07946a9a21882ee45541144`），以及消費端的盤點證據 `build/target/_build/test/logs/pvp-v7-inventory-20261008/`。

## 研究事實（規劃時，2026-10-08）

- libc++（macOS）的 `steady_clock::now()` 呼叫 `clock_gettime(CLOCK_MONOTONIC_RAW)`（在本機以 dylib 反組譯確認），會計入系統睡眠；本機量到它與 `CLOCK_UPTIME_RAW` 相差約 52 秒。
- 本 repo 的 SDL 3.4.0 建置在 macOS 上沒有定義 `HAVE_CLOCK_GETTIME`，`SDL_GetTicksNS` 用 `mach_absolute_time`（`sdl3-src/src/timer/unix/SDL_systimer.c:66`、`:104`），不計入睡眠。
- `SDL_DelayNS` 在 macOS 是 nanosleep 加剩餘時間迴圈；libc++ 的 `sleep_until(steady)` 換成相對的 `sleep_for`，也是 nanosleep。核心看到的是同一種相對 nanosleep，所以 4 倍的差異不是 API 造成的。macOS 依等待長度的比例給計時器合併 leeway；單靠執行緒的 QoS 降不了 leeway；kqueue 的 `EVFILT_TIMER` 加 `NOTE_CRITICAL` 實測 ≤0.11 ms。
- Windows：任何 `SDL_InitSubSystem` 都會經 `SDL_InitTicks` 調高程序的計時器解析度；`SDL_DelayNS` 用 `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`。不初始化 SDL 的程序沒有這兩點。MSVC 的 `steady_clock` 是 QPC；`sleep_until` 以 `Sleep(ms)` 迴圈實作。
- Linux：libstdc++ 的 `steady_clock` 是 `CLOCK_MONOTONIC`；cv 的 `wait_until(steady)` 用 `pthread_cond_clockwait`。SDL 用 `CLOCK_MONOTONIC_RAW`。
- 詳細的 file:line 見證據夾的 `research.json`。

## TT-1 紀錄（記錄器）

- 2026-10-08：開始（使用者指示）。主對話 xhigh。
- 2026-10-08：實作。
  - `engine/time`（`GYO::Time`）：`MonotonicClock`、`Now()`、`NowNs()`；`Waiter`（kqueue／高解析度 waitable timer／cv）；`LateWakeStats`（10 個固定 bin）。`Waiter::Create` 回傳 `Result<Waiter, TimeError>`。
  - `engine/threads`（`GYO::Threads`）：`RoleThread`（`Start` 等新執行緒套用完名稱與優先級才返回；`RequestStop` 設旗標並 Notify；解構時停止並 join）、`RoleContext`。
  - `GYO::Engine` PUBLIC 連結 `GYO::Time`；`RuntimeLoop` 的 `Clock` 改為 `Time::MonotonicClock`（型別相同，語意不變）；SdlGpu 的慢 acquire 計時改為 `Time::NowNs()`。
  - macOS 後端選 `NOTE_CRITICAL`（未決事項的二選一）：研究實測 ≤0.11 ms，開發量測 P99 約 0.11～0.12 ms。
- 2026-10-08：L1。
  - `gyo_time_tests` 13 個案例、`gyo_threads_tests` 6 個案例；時間相關的斷言都是結構條件。
  - configure 時的依賴檢查：`gyo_time` 只連 `GYO::Base`、`Threads::Threads`，`gyo_threads` 只連 `GYO::Time`、`Threads::Threads`（私有與介面一起檢查，延到最上層目錄結束時；加入 SDL 邊時確認 configure 會失敗）。
  - 突變 7／7 killed（`scripts/run_mutations.py`，以位元組讀寫還原）；本機 TSan 乾淨。
  - 全標籤 CTest 65／66：唯一的失敗是消費端已知、和本計畫無關的那一個（消費端的批次會處理）。
- 2026-10-08：xhigh 審查（D39，1 位）：沒有 blocker。處理：
  - [major] 「醒後重新檢查」沒有測到 → coalesce 測試補上 `woke >= deadline`（平台殘留的訊號會製造一次假喚醒），新增突變 `tt1-no-recheck`。
  - [minor] `GYO_ASSERT` 條件有副作用 → 先取值再斷言。
  - [minor] 期限已過又有通知時回傳 Notified → 改為先回報 Deadline、通知留在 latch（新增測試與突變 `tt1-latch-before-deadline`），不會讓 tick 被頻繁的通知往後推，也不會讓晚醒統計偏低。
  - [minor] 哨兵期限 `TimePoint::min()` 的溢位 → 飽和運算並加測試。
  - [minor] Linux 優先級的說明、moved-from 的 Notify、`RoleContext` 不可複製、`std::function` 必須可複製 → 文件與型別修正。
  - [minor] 測試失敗時會卡住或 terminate → 等待都有上界、producer 測試先 join 再判斷、stop 測試保證 role 已進入等待。
  - [minor] 依賴檢查只看 `LINK_LIBRARIES` → 一併檢查介面並延後檢查。
  - [minor] 突變工具在 Windows 的還原 → 改用位元組。
  - [minor] PLAN 中 cv 後端的寫法前後矛盾 → 統一為相對期限。
- 開發量測（不計次，CLI，4 ms 狀態）：16.667 ms 的絕對期限各 600 次 × 2 輪。Waiter 的晚醒 P99 0.110／0.123 ms，cv 3.740／3.947 ms，`sleep_until` 3.948／3.950 ms。方向和計畫的停止條件一致。
- 證據：`build/target/_build/test/logs/engine-tt1-20261008/`（開發量測的探針與結果、`ctest.log`、`tsan.txt`、`mutations.txt`；`files.sha256` 的 SHA-256 `7bed6d5f…`）。
- 下一步：L2（只記錄，CLI 與 Engine 自有的 SDL 視窗程式）的事前宣告，等使用者核准。

## 未結事項

- ~~TT-1 開始時：依本機實測，在 `NOTE_CRITICAL` 與明確的小 `NOTE_LEEWAY` 之間二選一~~：選 `NOTE_CRITICAL`（見 TT-1 紀錄）。
- TT-1 的 L2（只記錄）：2026-10-09 使用者核准並執行（下方紀錄）。
- Windows 不初始化 SDL 的程序（消費端的伺服器端）的計時精度，從未量過；只能在消費端主持的 LAN 場次量，否則標「未驗證」。
- `AssetWatcher` 的偵測時刻 `detectedNs` 改用時間基準：候選，本計畫不做。

## TT-1 L2（只記錄，2026-10-09）

- 程式：`tests/common/time/WakeRecord.cpp`（只在本機分支，未合併進 master；（2026-11-12 圖書管理員補註：後續：已隨 PR #104 進 master，`354c9608`；）`gyo_time_wake_record`、`gyo_time_wake_record_window`，不是 CTest）。依消費端的決定，它不放進第一個使用者的 PR（那裡的量測宣告禁止之後的非文件變更），提交在本機分支 `claude/tt1-l2-wake-record`（`a8f9535`），之後的 PR 再合入。
- 每種等待 30 秒、60 Hz 的絕對期限；兩種情境依序跑，每段前後各 5 秒 sleeper。主機正處於受干擾的狀態（sleeper 最大 34～36 ms，15 分鐘負載平均約 6）。
- CLI（後端 Kqueue）：Waiter P50 0.065 ms、P99 4.01 ms（1786 次中 26 次超過 1 ms，最大 60 ms，與主機的尖峰同時）；cv P50 1.95、P99 4.19 ms；`sleep_until` P50 2.24、P99 4.22 ms。
- Engine SDL 視窗：Waiter P50 0.060、P99 0.121、最大 0.66 ms（超過 1 ms 0 次）；cv P99 1.07 ms；`sleep_until` P99 1.11 ms。
- 方向規則（同一輪 Waiter 的 P99 低於 cv）：兩種情境都成立。預期的「P99 ≤1 ms」在視窗情境成立；CLI 情境的 P99 落在主機尖峰的範圍內，只記錄。
- 主機閒置時再記錄一次（11:18，`logs/tt1-l2-20261009-idle/`，sleeper 最大約 4.2 ms）：
  - CLI：Waiter P50 0.025、P99 0.10 ms（1800 次中 2 次超過 1 ms，最大 13.8 ms）；cv P99 4.06 ms；`sleep_until` P99 3.92 ms。
  - 視窗：Waiter P50 0.077、P99 0.133、最大 0.20 ms；cv P99 1.10 ms；`sleep_until` P99 1.10 ms。
  - 方向規則兩種情境都成立；「P99 ≤1 ms」兩種情境都成立。
- 證據：`build/target/_build/test/logs/tt1-l2-20261009/`（`meta.txt` 含程式雜湊、`cli.json`、`window.json`、sleeper）。
- 2026-10-09：消費端的第一個使用者的 PR #71 合併（`660310e`），**TT-1 完成**。L2 的量測程式仍在上述本機分支。

## TT-2 紀錄（記錄器）

- 2026-10-20：開始（消費端 D139；主對話 high，關閉順序與計數局部 xhigh；1 位 xhigh 審查 agent 經使用者同意）。範圍：`GYO::Trace`、Base 的日誌 facade、SdlGpu 的慢 acquire 日誌改走 facade；消費端同一個 PR 把兩個寫出器改接（位元組不變）。
- 2026-10-20：實作與本機 L1。
  - `engine/trace`（`GYO::Trace`，只連 `GYO::Threads`）：`TraceSink`（`Open`／`Push`／`FlushNow`／`Close`／`Good`／`Counts`）。`engine/base/include/engine/base/Log.hpp`：`LogLevel`、`SetLogHandler`、`Log`，預設 `std::cerr`。
  - SdlGpu：慢 acquire 改用 `Base::Log(Info, "SDL_GPU", …)`，文字不變。
  - 和計畫的差異：見 [PLAN](PLAN.md) TT-2 的「實作時的調整」。
  - `gyo_trace_tests` 10 個案例（8 個生產者的守恆式、關閉競爭、關閉後拒絕、由 Push 喚醒、`FlushNow`、append、開檔失敗、Linux 上的寫入失敗、handler 的並行替換、預設輸出）；configure 時的依賴檢查；本機重複 20 次全部通過；TSan 3 輪乾淨。
  - 突變 5／5 killed（`tt2-drop-uncounted`、`tt2-accept-after-close`、`tt2-final-batch-unwritten`、`tt2-no-wake`、`tt2-flush-no-wait`）。`tt2-flush-no-wait` 第一版測試抓不到（寫檔跟得上生產者），改成先推一行 64 MB 讓寫檔執行緒忙著，再推標記行；之後連跑 3 次都 killed。
  - 消費端：CTest `cpu|shader` 73／73（含權威 digest 0 差異）。
- 證據：`build/target/_build/test/logs/engine-tt2-20261020/`（`tsan.txt`）。
- 2026-10-20：xhigh 審查（1 位，消費端 D139 的 T-4）：沒有 MUST-FIX。處理：
  - [SHOULD] 消費端的測試在 `LogFile` 之後宣告被 Tee 的 stream（解構順序造成的 UB）→ 調換宣告順序。
  - [SHOULD] 「不輪詢」沒有守衛 → 寫檔執行緒的等待加 `GYO_ASSERT(wake.reason == Notified)`，新增突變 `tt2-timer-wake`；喚醒測試在第二次 Push 前先閒置 20 ms。
  - [SHOULD] 消費端的當機路徑、丟棄行、`Finish` 之後才到的事件沒有測試 → 補 3 個測試與 4 個突變（全部 killed）。
  - [SHOULD] 多個程序 append 同一個檔案時，一行可能被批次寫出切開（舊版每行 flush）→ 新增 `flushEachLine`，消費端的日誌檔使用。
  - [SHOULD] 生產者每筆建一個 `std::ostringstream`（MSVC 會取全域鎖）→ 消費端改用 `std::string`＋`%.17g`，位元組由 golden 測試確認不變。
  - [NIT] 寫入失敗後 `FlushNow` 仍回 true → 改成同時要求沒有失敗。持有佇列鎖的執行緒進入 terminate 時 `FlushNow` 會自鎖 → 改成 try-lock 到期限。`tt2-final-batch-unwritten` 靠機率 → 新的確定性測試（先推 64 MB 讓寫檔執行緒忙著）。
  - 未處理（記錄）：佇列上限的差一錯誤沒有確定性的測試（8 個生產者的測試只證明有上限、計數精確）；`~LogFile` 與另一條執行緒的當機處理同時發生的窗口（寫進消費端的介面註解：先停其他執行緒再解構）。
  - 突變 6／6；TSan 3 輪乾淨；Trace 測試重複 20 次全過。
- 2026-10-20：第一次四平台 L1（`cd41c70`，run 39281009934）：Windows 的 `gyo_trace_tests` 失敗——sink 以文字模式寫檔，Windows 的換行是 `\r\n`，測試把位元組數寫成 `\n`。被取代的兩個寫出器同樣用文字模式，所以消費端檔案的位元組（含 Windows 的 `\r\n`）和以前相同；改的是測試（以平台的換行計算長度、以文字模式比較內容）。
- 2026-10-20：消費端的 L2（消費端 D141，兩棵樹交錯 48 項）通過：生產者每筆成本 P99 27.6 µs（每 Tick 最多 8 筆，0.22 ms，預算 1 ms），host 鎖等待與移動延遲沒有退步。只記錄：消費端的伺服器程序 CPU 時間多約 25～35%（寫檔執行緒每批被叫醒一次，取代 20 ms 輪詢），Client 的產生→送出 P95 多約 0.04 ms。合併時點跟著第一個消費端（日誌契約）。
- 2026-10-21：和消費端的第一個使用者同一個 PR #82 合併（`5ee499a`），**TT-2 完成**。
