<!-- batch: old-architecture-plans-input-and-present -->
# 輸入與呈現：分批計畫與進度

更新：2026-10-22（IP-3、IP-4 完成，含 L3）；2026-10-21（IP-3／IP-4 核准，D31）；2026-10-14。Owner：Engine（`engine/input`、`engine/input/backend/sdl`、`engine/platform/sdl`、`engine/render/backend/sdl_gpu`；IP-5 原本另含 `engine/io` 的原子寫入，2026-10-09 延後；`engine/runtime` 只讀）。
**狀態：IP-1 完成**（2026-10-05，PR [#50](https://github.com/yojinn-io/GYO-Engine/pull/50) 已合併（`56e0033`））；IP-2 完成（縮小交付，D19），PR [#53](https://github.com/yojinn-io/GYO-Engine/pull/53) 已合併（`db1815c`）。本文件與 [PLAN](PLAN.md)、[HANDOFF](HANDOFF.md) 於 2026-10-04 建立。（2026-11-12 圖書管理員補註：後續：IP-3、IP-4 也已完成，隨 PR #85 合併，`054b08f2`；見下表）
2026-10-08：消費端的新版本規劃中，使用者修訂 D19（D27：多角色的執行緒由 [時間、執行緒與 Trace](../time-threads-trace/README.md) 提供，角色本身由消費端做），並決定 SDL 隔離與顯示接續在本計畫，編為 IP-3～IP-5（D28，未開始）。
2026-10-14：消費端 D76 的連帶：IP-3、IP-4 的第一個消費端（消費端的去 SDL 遷移）移到消費端的下一個版本（重構版）；IP-5 的第一個消費端（玩家選擇解析度、視窗模式與 FPS 上限）移到再下一個版本，和設定 UI 一起做。本計畫的 IP-3～IP-5 範圍與檔位不變，不重新規劃；開始時點跟著第一個消費端。
2026-10-05：IP-2 的消費端條件（拖動重現與量測基線 B0）已由消費端完成；縮放時的停頓落在事件處理而非 render，IP-2 開始時須先處理，見 [HANDOFF](HANDOFF.md) 未結事項。

立案時（2026-10-04），Engine 的輸入層與呈現路徑各有一個缺口（輸入層已由 IP-1 補上，呈現路徑的診斷由 IP-2 補上）：

- 輸入：`Key` 只有 14 個鍵，視窗互動事件（移動、縮放、縮小、還原）沒有 Engine 表示。遊戲與工具兩種獨立消費端都繞過 Engine，直接讀 `SDL_Event`。
- 呈現：`SdlGpuRenderDevice` 以阻塞方式取得 swapchain。單執行緒的 `RuntimeLoop` 在 macOS 拖動／縮放視窗時跟著停住，最長約 1.2 秒。

本計畫補上這兩個缺口。何時擷取或釋放指標、停頓時如何處理遊戲邏輯，仍由各消費端決定。

先讀 [批次計畫](PLAN.md)（範圍、驗收、平台表、Architecture Delta）和 [交接](HANDOFF.md)（正式項目清單、決策、證據）。

## 來源

- [架構漂移健檢（2026-10-04）](../../../checkup/architecture/2026_10_04_architecture.zh-Hant.md)「應收進 Engine 的功能」中，優先度最高的是輸入層。
- 規劃提出需求的消費端時（2026-10-04），使用者決定把 Engine 平台的兩個項目（渲染阻塞主迴圈、輸入層缺口）放到本夾，作為正式來源。
- **提出需求的消費端**是一個線上遊戲：它在 L3 人工驗收中觀測到停頓，也直接處理 SDL 視窗事件。需求與證據以文字摘要寫在 [HANDOFF](HANDOFF.md)；刪除該消費端後，本計畫仍可獨立理解。
- 本夾的文件不連結、也不點名消費端（D12）；程式檔案路徑與證據路徑作為資料保留。

## 已定案方針（2026-10-04，使用者）

1. **D7 先量測再選修法**：IP-2 先分開量 fence 等待與 `nextDrawable`。
   - 停頓在 fence：改為不阻塞取得，取不到時走既有的 `Skipped`，並加節流。
   - 停頓在 `nextDrawable`（SDL 內部）：停下，帶證據請使用者在兩個方案之間選擇：「視窗移動／縮放期間暫停 acquire（用 IP-1 的視窗事件）」或「分執行緒」。
2. **D8 檔位**：ultracode 與高於主對話的檔位，逐批開始時說明並徵求同意。
3. 輸入層以加法擴充：保留既有 `Key` 名稱與 `NativeEventObserver`；擷取政策不進 Engine；文字輸入與剪貼簿維持候選，不在本計畫。
4. **D12 匿名**：本夾的文件一律寫「提出需求的消費端」，不寫產品名，也不連結消費端的文件。
5. **D13 IP-2 的 L2 在合併前完成**：若消費端的呈現分析器必須修改才能處理「`Skipped` 變常見」，IP-2 停下；先由消費端在 IP-2 的 base commit 上做驗收工具修正批（仍是阻塞取得），再回到 IP-2 跑 L2。
6. 驗收平台比照消費端既有的驗收：實機只有 macOS Intel／Metal；CI 四平台跑 L1；GPU 測試只在 Linux lavapipe；Windows／Linux 實機與 macOS arm64 實機標「未執行」。

## 進度

| 批次 | 建議檔位 | 狀態 | 交付邊界 |
|---|---|---|---|
| IP-1 輸入層：完整 scancode 與視窗互動事件 | high；公開介面以 ultracode 審查（開始時徵求同意） | 完成，PR [#50](https://github.com/yojinn-io/GYO-Engine/pull/50) 已合併（`56e0033`）（未做 ultracode 審查，見 HANDOFF） | `Key` 以加法擴充為完整鍵盤 scancode；同一幀內的上升沿次數（或依序的事件清單）與點擊座標；視窗互動事件（含縮放的新寬高）與本視窗過濾；`tests/common/input` 測試（含同一幀按下再放開）；遷移清單加 preview 的數字鍵。不改任何消費端 |
| IP-2 呈現不阻塞主迴圈（拖動＋縮放，D16） | high；取得、節流、`Skipped` 語意與 live frame 的重入局部 xhigh（1 個審查 agent，D17） | 完成（縮小交付：2b＋拆分診斷；2c 依 D19 延到分執行緒的計畫；PR [#53](https://github.com/yojinn-io/GYO-Engine/pull/53) 已合併（`db1815c`）） | 先拆分量測；停頓在 fence 時改為不阻塞取得＋節流，Engine 層假 device 單元測試；停頓在 `nextDrawable` 時停下請使用者選擇。before 在本批 base commit 重量；L2 在合併前完成（D13）。不宣稱 Windows 已解決 |
| IP-3 SDL 隔離核心 | high；SDL 事件時間戳→Engine 時間基準的換算局部 xhigh；公開介面由 1 位 xhigh 審查 agent 檢查（開始時徵求同意） | 完成（ip3a～ip3f，含 L3）；[dev_log](../../../dev_logs/2026_10_22_engine_ip3.zh-Hant.md)、[追記：並行日誌橋測試的握手](../../../dev_logs/2026_10_24_engine_ip3_log_bridge_handshake.zh-Hant.md)（[宣告](ip3-declaration.md) D32、判定變更 D35；[PLAN](PLAN.md) 文末，D31 核准）；與 IP-4、消費端遷移同一個 PR（D29）；設計見 [platform-sdl.md](../../platform-sdl.md)、[input.md](../../input.md) | 後端的公開標頭去掉 SDL 型別，帶 SDL 型別的 API 移到 `*Native.hpp`；SDL 日誌轉送進 Base 的日誌 facade（消費端選擇啟用，或預設保留 SDL 原本的輸出）；執行檔目錄；進入點；文字輸入與剪貼簿（以加法加入 IP-1 的輸入幀）；SDL 事件時間戳在平台邊界換算到 Engine 時間基準，每次 pump 重新取樣一次配對。依賴時間、執行緒與 Trace 計畫的 TT-2（日誌 facade） |
| IP-4 測試用事件注入與觀測、視窗查詢 | high | 完成（ip4a～ip4d，含 L3）；[dev_log](../../../dev_logs/2026_10_22_engine_ip4.zh-Hant.md)、[追記：並行測試的看門狗](../../../dev_logs/2026_10_27_engine_sdl_concurrency_watchdog.zh-Hant.md)（介面審查 D37、[宣告](ip4-declaration.md)、判定變更 D38）；與 IP-3、消費端遷移同一個 PR（D29） | key／mouse／focus 走 `SDL_PushEvent` 的同一條佇列；move／resize 用真正的視窗操作；帶 Engine 時間戳的事件觀測 hook；視窗與顯示器的唯讀查詢、`SetWindowSize`／`SetWindowPosition`／`Raise`／`Sync`；capture 存檔工具；最後把 Engine SDL 後端改為 PRIVATE 連結 SDL3 |
| IP-5 顯示與視窗模式 | high；非同步模式切換與 swapchain 的順序局部 xhigh | 未開始（2026-10-08 規劃；2026-10-09 縮小） | 顯示器與全螢幕模式的列舉、`SetWindowMode`（視窗、無邊框桌面全螢幕、獨佔全螢幕）、執行中改變大小、`highPixelDensity` 選項（預設關閉）、像素大小與密度。Engine 不知道任何設定的鍵。2026-10-09：消費端在這個版本只用命令列選項，設定的保存移到下一個版本，所以 `UserDataDirectory`（`SDL_GetPrefPath`）與 `engine/io` 的 `AtomicWriteFile` 延後到那時；其餘項目在開始時依「只有命令列選項」重新核對 |

```text
IP-1 ─────────────────────────────→ 消費端改用 Engine 輸入（消費端自己的批次）
  └─（只在 D7 選「暫停 acquire」時）─┐
FF-2（共通測試的計時假設）─────────┼→ IP-2 ─→ 消費端重取量測基線 B1
消費端的拖動重現（量測基線 B0）────┘
IP-1 ─→ FF-7（include 路徑統一，大範圍搬移）─→ IP-2（2026-10-05 使用者決定 FF-7 先做）
```

FF 批次見 [基礎後續整理](../foundation-followups/README.md)。

合併順序只是建議，用來減少衝突與方便歸因，不是依賴；兩批同時完成時由後合併的一方 rebase。真正的依賴只寫在上圖與 [PLAN](PLAN.md) 的依賴欄。例外：FF-2 必須先於 IP-2（`MeshUpdateSmoke` 的語意）；FF-7 在 IP-1、FF-4、FF-5 之後，並（2026-10-05 起）先於 IP-2。

- render：實際為 FF-2 → FF-4 → FF-7 → IP-2（「FF-2 先於 IP-2」是依賴；FF-7 先於 IP-2 是 2026-10-05 使用者的決定，IP-2 建在搬移後的 master 上）。
- `InputActionMap.cpp`：IP-1 與 FF-3 不同時進行；先後不限，後合併的一方 rebase。

## 執行規則

- 每次只執行使用者指定的批次；一批一個 PR，commit 與 PR 用日語。
- 每批開始、里程碑、停止時更新本表、[HANDOFF](HANDOFF.md) 與 dev_log（`docs/dev_logs/YYYY_MM_DD_engine_ip1.zh-Hant.md`、`..._engine_ip2.zh-Hant.md`），然後停止，不自動開始下一批。
- 主對話檔位由使用者決定；表中檔位是建議值。ultracode 與高於主對話的檔位，在該批開始時說明理由並徵求同意（D8），不沿用前一批的同意。
- 先凍結來源、產物與分析器，再量測；開發與乾淨量測不同時進行；失敗跑次保留，先做有限定位。長測另外授權。
- 每批同步更新未啟用產品的遷移清單：寫在 [foundation-followups/inactive_products.md](../foundation-followups/inactive_products.md) 的「IP」節，本夾不另建（格式沿用 [Math](../math-foundation/inactive_products.md)／[Result](../result-unification/inactive_products.md)）。
- 不改變權威結果。正式證明是同機兩樹（base／branch）digest 比對；CI 只做自洽檢查。不修改共通 workflow。
- 出現非預期回歸、範圍擴大、停頓位置與預期不同，或需要新增依賴邊時，停下回報並重新規劃。
