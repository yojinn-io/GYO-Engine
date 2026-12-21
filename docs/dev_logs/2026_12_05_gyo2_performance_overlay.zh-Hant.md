<!-- batch: 2026_12_05_gyo2_performance_overlay -->
# 2026-12-05 Engine 的效能 HUD（`v8-arch-gyo2-performance-overlay`）

Owner：「任務卡」效能 HUD Module（架構師開的卡）。分支 `claude/gyo2-performance-overlay`（PR 開向 `gyo2`）。作者 Opus 5.5／high。宣告：[performance-overlay-declaration.zh-Hant.md](../architecture/target/v2/performance-overlay-declaration.zh-Hant.md)（修訂 1，第 10 節是實作時的調整）；Module 頁：[performance-overlay.zh-Hant.md](../architecture/target/v2/performance-overlay.zh-Hant.md)。

## 前提（使用者的決定）

1. 「另外，你的這個右上角的性能測試很不錯，請做成一個Module，可以在客戶端的啟動中做一個開關。是否顯示，這個交給主會話，開一張任務卡。」（使用者看到的是 Metal Performance HUD，閃爍卡用 `MTL_HUD_ENABLED=1` 開的。）
2. 修訂 1：「我希望把，這個開關放在設定的資料框裡。可以隨時啟動和關閉。以便未來我自己做測試時發現問題。」
3. 動工前核准：「選 B，核准，開始」＝自己畫跨平台的 overlay、不包 Metal HUD（A）；曲線放在這一批；設定頁＋暫停畫面都有開關（B）。

## 做了什麼

（審查之後的形；第一版與改的理由見〈審查〉。）

- **三個單位**（照 `ui`／`world_ui`／`ui_render`）：
  - `performance_overlay`（程式庫）：`FrameIntervals`（最近 120 幀，0 不放，平均／最長／FPS，奈秒）、`PerformanceOverlayOptions`、`PerformanceOverlayConfig`（`visible`、刷新間隔、`targetFps`、`minFps`）、`PerformanceOverlayLines`、`PerformanceOverlayHistory`、`PerformanceOverlayFontFailure`、marker `PerformanceOverlayRoot`、`PerformanceOverlayGraph`、常數。
  - `world_performance_overlay`（UI 的 World）：每幀在 `Update` 放 `RealTime::delta`；歷史與 config 用 `CarryOver` 跨過 World 的替換。打開時向 `world_asset` 要字型，載入後產生一個帶 marker 的 UI 根（程式裡建的 gyo.ui 文件、`order = INT32_MAX - 32`、不收輸入），照刷新間隔寫數字與作者的行；關掉時移除根、照樣量。`Last` 寫 `PerformanceOverlayGraph`（camera、view、比例、歷史）。字型被拒絕或載入失敗：`PerformanceOverlayFontFailure`。
  - `performance_overlay_render`（畫圖的 World）：extract 抄進 `ExtractedPerformanceOverlayGraph`；在 `QueueUiPasses` 之後把一個 `Pass2D` 排進那台 camera 的 `Overlay` phase，設計畫布的座標，log2 高度、綠到紅（Bevy 的 frame time graph）。
- **ui_render**：公開排序用的 `QueueUiPassesSystem`。
- **sdl_gpu**：`SDLGPUStatus::DeviceName()`（`SDL_PROP_GPU_DEVICE_NAME_STRING`）。
- **Object_PvP**：`ClientSettings::performanceOverlay`（`settings.json` 可省略的鍵，預設 false）；設定頁一列（`pvp.performance_overlay`，「適用」生效並存檔）；暫停畫面一個按鈕（`pvp.pause_performance_overlay`，立刻生效並存檔）；兩處共用 `SaveSettingsFile`；每個畫面的 Frame World 一個 `FollowPerformanceOverlay`；`SettingsFile` 讓設定頁與暫停畫面共用存檔路徑；字型是 UI 的 asset `object_fps_pvp.font.ui`（`kUiFont`）；`client_main.cpp` 在設定打開時把 GPU 名稱與驅動、視窗像素與 present mode、錄製的 CPU 時間、GPU 看到做完的時刻寫進 `PerformanceOverlayLines`。

## 中途的發現

- 第一次跑 Engine 測試：`performance_overlay_render` 依賴進 World 的 `performance_overlay` → O-E3（進 World 的依賴要在同一個 World）。改成三個單位，共用的型別放程式庫（宣告第 10 節）。
- 測試的 content root 要有 `content.json`（WA-E1）：測試在建置目錄產生一個空 catalog 的 content root，複製測試字型。
- Client 測試第一次跑：同一個執行檔的 Match Product（沒有 World 列 HUD）在 `Configure` 回報 PO-E1、起不來。執行檔登記的單位每個都跑 `Configure`；改成 `Configure` 只記下字型的問題，列了它的 World 在 `Finish` 回報（`[po-unlisted]`）。審查之後字型改走 asset，這整套撤掉（〈審查〉第 3 條）。
- Client 測試的 `Setup::Root()` 找「第一個 UI 根」；Frame World 多了 HUD 自己的根，改成跳過 `order == kOverlayOrder` 的根。審查之後改用 marker（第 5 條）。
- 審查之後的第一次測試：隱藏再打開時，數字在 root 出現的那一幀寫了，同一幀又把那一幀的間隔算進「距上次寫」，50 ms 後就再寫（`[po-refresh-wait]`）。改成先寫數字、再產生 root（root 出現時從 0 計時）。
- 同一次：不在 catalog 的 id 不會進 `AssetView::Failures`（請求被拒絕，失敗只在 Handle 上），而 `UiRootState::failure` 每幀被 `world_ui` 清掉，寫在 root 上也留不住。改成公開的 `PerformanceOverlayFontFailure`。
- 審查之後的第一次 L1：linux-x64 的測試全過，「警告與 baseline 比較」失敗：GCC 的 `-Wmissing-field-initializers`（`OverlayStatus` 的具名初始化沒寫 `font`，而它沒有預設初值）。給 `font` 加 `{}`。

## 審查

純粹 Code Review（`pure-code-reviewer`，Fable 5.2／high；prompt 只給 repository 與 `git diff b7a101e21 602d37ce3`）。沒有確定的 bug；13 條，結構 3 條高。逐條（「採」＝這一批改了；改法記在宣告第 10 節最後幾列）：

| # | 指出 | 處理 |
|---|---|---|
| 1 | 曲線自己在 `kSubmitStage` 前插 stage、畫到主目標，繞過 camera 的合成；和 `boot_logo` 的先後沒人宣告；render 端為了 fit 依賴 `ui` | 採：排進 UI 根那台 camera 的 `Overlay` phase、`QueueUiPasses` 之後（`ui_render` 加公開的 `QueueUiPassesSystem`）；fit 移到 World 端，`PerformanceOverlayGraph` 帶 camera 與 view。沒採「讓 ui 畫長條、拿掉 render 端」：gyo.ui 的元素沒有綁定的尺寸與顏色，要改 `ui` 的文件格式，超出這張卡 |
| 2 | 歷史放 Product buffer、每個 World 存可寫指標，寫入對 ECS 看不到；應該用 `CarryOver` | 採：`PerformanceOverlayHistory`、`PerformanceOverlayConfig` 是 World 的 Resource，`CarryOver`；Product buffer 只剩唯讀的選項與文件 |
| 3 | 字型在 asset pipeline 外同步讀檔，同一個檔載兩次，錯誤處理自成一套 | 採：選項改收字型 asset 的 id。失敗的管道和審查建議的（root 的 failure）不同：`UiRootState::failure` 每幀由 `world_ui` 清掉，而且 id 被拒絕時只有拿著 Handle 的 Module 看得到，Engine 的 Module 又不寫 log，所以放一個公開的 `PerformanceOverlayFontFailure` |
| 4 | 比例、刷新間隔、位置、顏色寫死 | 部分採：照 Bevy `FpsOverlayConfig` 加 `refreshNanoseconds`、`targetFps`、`minFps`。位置、字級、顏色不開放（Bevy 的位置也固定） |
| 5 | root 只能用 `order` 認 | 採：marker `PerformanceOverlayRoot`，遊戲的測試改用它 |
| 6 | 和 `boot_logo` 的複製（`At`、讀檔、加 quad、schedule 的預設） | 讀檔隨第 3 條消失；其餘跨 `Orchestration`／`render` 的共用函式不在這張卡做，轉主會話 |
| 7 | `PerformanceOverlayGraph` 由誰登記，靠 `ExtractFrom()` 猜 | 採：render 端一律登記自己的 `ExtractedPerformanceOverlayGraph`、一律 extract（同 `ui_render`，要 `extractFrom`） |
| 8 | 文件用字串拼 JSON；浮點常數被截斷；右上角用絕對座標 | 部分採：常數改成整數、框錨在右上角、內容放在框的 children。仍用 codec parse（它會驗證文件） |
| 9 | `written` 與 `sinceWritten` 的隱性狀態；隱藏時 root 照樣排版 | 採：隱藏時 despawn root，出現時寫數字並從 0 計時；`written`、`hidden` canvas 拿掉 |
| 10 | 遊戲端同一個 action id 兩種意思；存檔寫兩份 | 採：暫停畫面用 `pvp.pause_performance_overlay`；兩處共用 `SaveSettingsFile`。沒採「建 Product 描述的共用函式」：三處 `options.Set` 是既有的結構 |
| 11 | 高度 log2、顏色線性，兩種尺度 | 不改：Bevy 就是這樣（`frame_time_graph.wesl:18` 的 `mix(GREEN, RED, dt / config.dt_max)`），程式裡寫明 |
| 12 | dead code、單位、格式化、命名、位置式初始化、include | 採：拿掉 `FrameIntervals::operator==`、回傳奈秒、`snprintf` 一位小數、`kMaxLines`、`OverlayStatus`、具名初始化、include；`client_main.cpp` 的同名 overload 改叫 `OverlayMilliseconds`。`sdl_gpu` 的 `deviceName_` 照既有的 `driver_` 不改 |
| 13 | `[gp-frames-device]` 把環境的性質當契約；測試經內部的 Resource 觀察 | 採第一點：只印出名稱。其餘不改：`PerformanceOverlayGraph`、`PerformanceOverlayHistory` 是公開的型別 |

轉主會話（不在這張卡）：第 6 條的共用函式（`SystemOptions` 掛在 schedule／stage 的建構、`Pass2D` 加 quad），會動到 `Orchestration` 與 `render` 的介面。

## 檢驗（macOS x64，本機）

- `ctest -L "cpu|gpu"`：310/310 通過（cpu 293、gpu 17）；merge `gyo2`（#441、#442 之後的 `b7a101e21`）之後再跑一次，310/310 通過。
- 新測試：`performance_overlay.module` 9 案 126 斷言；Object_PvP 的設定頁 3 案與暫停畫面的開關 1 案（`[pvp-settings-overlay…]`、`[pvp-pause-overlay…]`）；`sdl_gpu.frames` 的 `[gp-frames-device]`（這台 Mac：`metal`、`AMD Radeon Pro 5500M`）。
- 第一次跑設定頁的測試：換畫面之後立刻檢查 `PerformanceOverlayConfig` 失敗。新的 World 的 `Prepare` 用選項的起始值，`FollowPerformanceOverlay` 在第一幀的 `PreUpdate` 才同步（HUD 的根在 `Update` 才產生，畫面上不會閃一幀）。測試改成跑一幀再檢查。
- 突變（D184：這一批的，全是新的）：`performance_overlay_mutations.json` 15/15 killed。第一次 11/15：
  - `po-history-size` wrong_failure、`po-order-not-top` survived：測試用 `kHistoryFrames`／`kOverlayOrder` 自己算預期值（常數被改，預期值跟著改）。改成字面的 120 與 `INT32_MAX - 32`。
  - `po-graph-height-linear` survived：測試只看兩端（最快、最慢）。加「兩端的幾何中點是一半高度」（log2 的特徵）。
  - `po-history-per-world` survived：突變寫錯（新 World 的根在 `UpdateOverlay` 之前就產生，條件永遠不成立）。改成在 `Prepare` 清空歷史。
- 審查之後（同一個機器）：`ctest -L "cpu|gpu"` 310/310 通過；`performance_overlay.module` 9 案 177 斷言；Client 4 組、`sdl_gpu.frames` 單獨重跑也通過（`[gp-frames-device]` 印出 `AMD Radeon Pro 5500M`）。突變目錄改寫成 20 條（拿掉不再是獨立決定的「隱藏時畫曲線」：隱藏時沒有 root；加 config 的刷新間隔與比例、兩個 `CarryOver`、字型的失敗、曲線的 phase 與排序），20/20 killed。
