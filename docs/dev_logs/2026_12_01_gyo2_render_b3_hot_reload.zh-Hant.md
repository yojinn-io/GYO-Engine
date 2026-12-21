<!-- batch: 2026_12_01_gyo2_render_b3_hot_reload -->
# 2026-12-01 渲染管線線 B3：熱重載（`v8-arch-gyo2-render-b3`）

Owner：渲染管線線 B3 的卡片。分支 `claude/gyo2-render-b3`（從 `gyo2`），PR #403（base `gyo2`）。作者 Opus 5.5／high。宣告：[渲染管線宣告](../architecture/target/v2/render-pipeline-declaration.zh-Hant.md)第 20 節（實作補充第 20.12 節、審查與 L1 之後的處理第 20.13 節）。

## 前提

- 使用者 2026-12-01 動工前核准修訂 2（head `483d958c`；原話「3、5 照推薦」，HANDOFF `v8-arch-gyo2-render-b3-approved`）：Q-B3-1 B、Q-B3-2 B、Q-B3-3 C、Q-B3-4 C、`AssetModified` 不分型別、敵對式檢查的處理、卡片判四點、估時 38～54 h。
- 照停止條件等 B2（#394）合併：gyo2 `868d2451` 合併後以一般 merge 跟上（`56c8fc7e`）。
- 算力分工：建置、`cpu|shader`、Lavapipe 的 `gpu`、突變在 Linux 主機 192.168.3.20（`~/Workspace/render-b3`，gcc-14，preset `ci-linux`）；這台 Mac 跑 FSEvents 的 `os.file_watch`、world_asset／render 的監看案與 Metal 的 G1；Windows 的 `ReadDirectoryChangesW` 交給 L1。
- 不碰：Kernel、orchestration、組裝（#399 的機制）、object_fps_pvp。

## 做了什麼

六批，各自 commit：

1. **OS 層 `FileWatch`**（`af0ffb9f`）：公開標頭、共用的佇列與目錄掃描、檔案系統判法、輪詢後備、inotify／FSEvents／`ReadDirectoryChangesW` 三個原生後端、`GYO_FILE_WATCH`（預設 OFF、`dev` preset ON、OFF 時 `Open` 回 `Unsupported`）、Apple ON 時連 `CoreServices`（連結守衛照開關選清單）。
2. **CI**（`1a359c48`）：L1 的 macOS、Windows 各加一個只建 OS 層與它的測試的 OFF 建置（Q-B3-4 C）；發版的 configure 明寫 `-DGYO_FILE_WATCH=OFF`。
3. **asset 的重載**（`19878dbd`）：`AssetRecord::revision`、`Reload`、重載失敗、依賴邊的替換與循環的解開、讀檔前的戳記、`ChangedSinceRead`。
4. **world_asset**（`6a9a38c6`）：`AssetOptions::watch`、`AssetWatcher`（套用點才拉）、`AssetView::Revision`／`Modified()`／`ReloadFailures()`／`TypeOf`、Kernel Message `AssetModified`、`AssetWatchDiagnostics`；world_asset 公開連 `GYO::OS`。
5. **render**（`a84bbc3e`）：`ImageKey`、`ModelMeshKey`、`ShaderKey` 加 `revision`；G1（`sdl_gpu.game_shader`）、`GPUDevice::PipelineCount`、測試 shader `test_material_swap`。
6. **文件與審查**：os.md（元件、契約、DI 3／6／8 補、DI 12）、asset 頁（第 4／6／7／8 節、AS-5／8／10 (b)／13 補、AS-15、RC-AS4）、render 頁（RD-6／9／19）、宣告 20.12、20.13；審查與 L1 之後的修正（`4f523205`）。

## 測試

- `os.file_watch`（新執行檔）：ON 10 案（Linux 11：多「關掉後執行緒結束」）、OFF 1 案（`Unsupported`）。
- `asset.store` 加 R1（`ReloadTests.cpp` 11 案）；`world_asset.watch`（新群組）、`world_asset.view`、`world_asset.summary` 加 W1～W5（`WatchTests.cpp`）；`render.pipeline2d`、`render.pipeline3d`、`render.shader_data` 各加一案（鍵的 revision）、`render.extract` 加三案（真的監看改檔：圖、測試 loader 的模型、材質檔與 shader）；`sdl_gpu.game_shader` 加 G1。
- 等事件的迴圈不 sleep，20 秒內沒等到以「`[waited]` 什麼沒來」失敗（突變執行器把逾時算成沒殺掉）。
- W5 的 RB-E8 案沒有另立：由 rollback 既有的 `[rb-msg-written-outside]` 守（宣告 20.12 第 9 點）。

## 驗證

- **Linux 主機**（head `4f523205`）：`ctest -L "cpu|shader"` 279/279 通過，GCC 14 沒有警告；`ctest -L gpu`（llvmpipe，LLVM 20.1.2）15/15 通過。
- **這台 Mac**（ON 的建置）：`os.file_watch`、`asset.*`、`world_asset.*`、`render.*` 21/21 通過；`world_asset.watch`、`os.file_watch`、`render.extract` 連跑 10 次都過；Metal 的 `sdl_gpu.game_shader`、`material`、`shaders` 通過（G1 有跑到：1 案 11 斷言）。sdl_gpu 的建置借用 B2 工作樹建好的 shader 工具（複製一份到自己的建置目錄，經 `GYO_SHADER_TOOL_EXECUTABLE`）。

## L1

- 第一輪（run 46635626756，只有 OS 層與 CI）：三平台 `os.header_hygiene` 失敗（新標頭沒登記）；Windows `os.file_watch` 逾時（當時的測試沒有等待上限）。
- 第二輪（run 46643792678）：hygiene 修好；Windows 只剩「大量寫入觸發溢位」20 秒內沒有 rescan，其餘監看的案都過；macOS 的 CI 上 FSEvents 送來 `Open` 之前寫的檔的事件（多出重載）。兩者的處理在宣告 20.13。
- 第三輪（run 46653905786，head `4f523205`）：Windows 全過；linux-x64 測試全過但警告計數失敗（OFF 的 `core` 建置：`WatchTests.cpp` 的 `{true}` 少欄位、`CheckWatchCounts` 在 OFF 沒人用；本機的 Linux 只建了 ON），`21eb0b41` 修；macos-arm64 在「Provision the pinned toolchain」失敗（runner 上沒有 Xcode 16.4）。修完在 Linux 主機自己建一次 `core`（OFF）：本批的警告沒有了（只剩既有的 `TextContext.cpp` `-Wmaybe-uninitialized`），OFF 下 os／asset／world_asset 13 個測試通過。
- 第四輪（run 46665460319，head `21eb0b41`）：linux-x64、windows-x64 全過；macos-arm64 重跑後只壞一案——`world_asset.watch` 的「catalog 外的改動」：FSEvents 送了 `Open` 之前寫的 `a/one.txt`，`Reload` 被呼叫（戳記相同、沒換值），判定寫的是 `reloads == 0`。要守的是「值沒換」，`8854c871` 改成 `reloadsReplaced` 與 `revision`，同類的「套用點才開始」案也改成比前後的差；Mac 本機連跑 10 次通過。這一輪的 macOS 上「監看關掉的 OS 層建置」與警告計數都通過。
- 第五輪（run 46680877780，head `8854c871`）：windows-x64 通過；linux-x64 的「關掉後執行緒結束」一次時好時壞（`pthread_join` 回來的瞬間 `/proc/self/task` 還列著那條執行緒），`4b00720f` 改成 5 秒內等回原數；macos-arm64 沒拿到 runner（0 個步驟、15 分鐘後取消）。
- 第六輪（run 46690388523，head `4b00720f`）：**linux-x64、windows-x64 通過**；macos-arm64 兩次都沒拿到 runner 就取消（同時段別的分支 `gyo2-weapon-switch` 的 macOS job 也是 0 個步驟取消：runner 端排不到）。**合併前要再跑一次 macOS**。

## 突變

44 個（門檻 65 = 13 條條文 × 5）：`tests/common/os/file_watch_mutations.json` 12、`tests/common/asset/reload_mutations.json` 16、`tests/common/world_asset/reload_mutations.json` 10、`tests/common/render/hot_reload_mutations.json` 6。

- Linux（head `4f523205`）：OS 12/12、asset 16/16、render 6/6、world_asset 9/10——`wa-changes-uncounted` 是「失敗但訊息不符」（計數改名 `matched` 後 expect 還是舊字面），改 expect 後在 Mac 上殺掉（1/1）。全部 44 個殺掉。
- 靠審查、不做成突變的（理由在各檔的 `description`）：溢位不設 rescan、執行緒沒停、OFF 時 `Open` 成功或仍編原生後端、開不起來不記、新的生命列進 `Modified()`、戳記在讀檔之後才記、先放舊邊再加新邊。
- 既有突變（D184）：find 落在本批改過的行的照新程式（四個新檔之外，B2 的 `shader_asset_mutations.json` 等沒有 find 落在本批改的行；Linux 的 `cpu|shader` 全過）。**（2026-12-02 更正：這句不對。asset 與 world_asset 的 `mutations.json` 有 10 個 find 落在本批改的行、對不上；當時沒有逐一比對 find。見下面「Q-B3-5」一節。）**

## 設計審查與純粹 Code Review

- 設計審查（Opus／high）Blocker 0、Should 4、Nit 6；純粹 Code Review（Fable 5.2／high）高 2、中 6、低 15。報告在主 checkout `build/evidence/v8-arch-gyo2-render-b3/`。
- 採用的（宣告 20.13）：重掃改成 store 自己的工作、`Job` 帶種類並統一取消機制、拿掉沒人讀的狀態、各後端「目錄消失」一律 rescan、`Changed` 時機照實寫、inotify 子目錄的錯誤往上傳、輪詢的暫時錯誤報 rescan、不捏造 native 錯誤碼、選項包 `FileWatchOptions`、計數改名、`StampOf` 不丟例外等。
- 不採的與理由：同 20.13 的表。交使用者：**Q-B3-5 改動的來源要不要可以注入**（A 照現在＋RC；B 照 Bevy 的注入）。

## Q-B3-5：改動的來源可以注入（2026-12-02）

使用者定 **B**（主會話轉達，原話「Q-B3-5 選 B」）：照 Bevy 的 `AssetSourceBuilder::with_watcher`，`AssetWatchOptions` 多一個 `source`（`std::function<OS::FileWatchDrain()>`），沒給就用 OS 層的 `FileWatch`。形狀、和 Bevy 不同的四點（拉不是推、給函式不是工廠、一個 Product 一個來源、沿用 `FileWatchDrain`）與改判定的檢證寫在宣告第 20.13 節末。

- **先補測試**：只加欄位、不接線時，`world_asset` 的 watch／view／summary 26 案裡 7 案失敗（新三案、W2 兩案、W5 兩案）；接線之後 26/26 通過。
- **改的程式**：`AssetWatcher` 持有來源或 OS 的監看其中一個；拿掉只給測試的 `ApplyDrain`；測試不再 include world_asset 的私有標頭（`AssetAccess.hpp`、`AssetWatcher.hpp`），測試的 CMake 拿掉那個 include 路徑。來源的三案不在 `GYO_TEST_FILE_WATCH` 裡，OFF 的建置也跑。
- **D184 的補漏**：檢查突變時發現 B3 讓 10 個既有突變的 find 對不上（asset 4、world_asset 6；`origin/gyo2` 上全部對得上）。照新程式改 find；合約樣本的 `VIEW_CONSTRUCT` 補兩個參數的形式（B3 改了 `AssetView` 的建構子，原本的判定看不到了）。
- **等價突變→拿掉多餘的比較**：`as-store-complete-ignores-life`、`as-store-start-ignores-life` 存活——嘗試序號是 entry 的計數、換生命不歸零，B3 之後生命序號的比較是多餘的。`Job` 不再帶 `life`，兩處只比嘗試序號；兩個突變改成拿掉嘗試序號的比較。
- **突變（Mac；Linux 未經使用者放行，沒有連）**：只跑相關的（D184），**23 個全部殺掉**——world_asset `reload_mutations.json` 全部 12 個（新加 `wa-source-ignored`、`wa-source-failure-kept`；W1、W2、W5 改了，所以整檔重跑）、修好 find 的 world_asset 6 個與 asset 4 個、`rl-stale-attempt-published` 1 個。本批的突變共 46 個（門檻 65 不變，44＋2）。

## 規則對照

| 事件 | 該抓到的規則 | 實際誰抓到 |
|---|---|---|
| 第一次載好被算成「換值」（`Modified()` 的 0→1） | 宣告 20.3 第 3 點「新的生命不算」的同一個精神；W3 | W3（本機測試） |
| FSEvents 送 `Open` 之前的事件、一次改動兩次重載 | 宣告 20.3「不去抖動」的前提只對 stage 成立（設計審查 S3 也指出） | macOS 的 L1、本機 render 案的時好時壞 |
| 重掃的工作被搬到 world_asset、自製同步機制 | 宣告 20.3 第 3 點寫的是 store 的工作 | 設計審查 S1、純粹 Code Review M4 |
| GCC 的 `-Wmissing-field-initializers`（指名初始化跳過前面的欄位）、`-Wdangling-reference` | L1 的警告計數 | Linux 主機的建置 |
| 新公開標頭沒登記 | os.md DI 4 的 hygiene 守衛 | L1 的 `os.header_hygiene` |
| 既有突變的 find 落在本批改的行、10 個對不上 | D184（find 在改動範圍要照新程式） | 本卡做 Q-B3-5 時逐一比對 find（第一次只看了 B2 的檔，漏掉） |
| B3 加嘗試序號之後生命序號的比較變多餘 | 等價突變（突變執行器） | 重跑上面那 10 個時的兩個存活 |

## 已知缺口、沒跑的

- 沒有任何平台的判定真的觸發溢位（Linux 要一萬六千筆以上或 root；Windows 的大量寫入在 L1 沒有溢位）；佇列的 rescan 旗標有直接的判定。
- Windows 的原生後端只由 L1 驗；Windows 上「根被刪」的案排除（目錄有開著的 handle 時是 delete-pending）。
- `world_ui` 的字型以 id 為鍵，字型檔重載後 UI 照舊用舊字型（交主會話排後續）。
- （id、life、revision）抽成一個值型別（純粹 Code Review M6）交主會話排後續。
- macOS 的 L1 在最後的 head 沒跑到（runner 排不到）；最後一次跑完的 macOS（head `21eb0b41`）只壞一案，已修並在本機驗過。
