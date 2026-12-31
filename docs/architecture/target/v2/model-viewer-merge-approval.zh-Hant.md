<!-- batch: old-architecture-target-v2 -->
# 合併前核准：model_viewer（`v8-arch-gyo2-tools-model`）

更新：2026-12-13。**狀態：修訂 7（兩個工具共用的路徑換算收進 Engine IO）已實作、純淨審查修正完（head `84c8ffc58`，L1 綠、Linux 完整重跑 58/59 killed、打包通過），等合併前核准。合併要使用者另外說「合併」。** PR [yojinn-io/GYO-Engine#501](https://github.com/yojinn-io/GYO-Engine/pull/501)（draft，base `gyo2`）。宣告：[tools-port-declaration.zh-Hant.md](tools-port-declaration.zh-Hant.md) 第 5.0 節（工具共同條款，P15）與第 7.7 節（子批宣告修訂 2～7；修訂 4 核准 `v8-arch-gyo2-1212-t3-rev4-approved`，修訂 6 依使用者「工具交互模式選 A」`v8-arch-gyo2-1213-tools-mode-a-499-ea`，修訂 7 依使用者「照建議」`v8-arch-gyo2-1213-tools-path-helpers-engine-io`，都由主會話核對放行）。dev_log：[2026_12_12_gyo2_tools_model_viewer.zh-Hant.md](../../../dev_logs/2026_12_12_gyo2_tools_model_viewer.zh-Hant.md)。

要你看的有三件：第 1 節修訂 5～7 的經過（Engine IO 的公開介面多四個：修訂 6 的 `RelativeNativePath`，修訂 7 的 `AbsoluteNativePath`、`NativeReferenceTo`、`ResolveNativeReference`）；第 2 節審查提出、我建議不改的；第 4 節的待開卡清單。

## 1. 做了什麼、和宣告的出入

- model_viewer 只讀寫自己的中間文件 `gyo.model_events` v1（一份文件放一個模型的 clip 事件與事件的聲音），不讀也不寫 catalog；轉成遊戲的 v2 交 AssetBuilder（Q-T3′，`v8-arch-gyo2-1212-t3-model-viewer-intermediate-doc`；宣告第 7.7.3、7.7.4 節）。
- 一張 shell 操作表（16 個 `model.*` 操作，修訂 3，`v8-arch-gyo2-1212-t3-shell-a`）供命令列、視窗、測試共用；命令列 `info`、`roundtrip`。
- 視窗（`gui` 變體，預設）：預覽（render target、`Mesh3d`＋`SkinPose`、骨架疊圖）、時間軸（拖曳一次一步 undo）、事件與聲音面板、照遊戲公式的試聽、「找不到」的標示、檔在別處被改過就不覆蓋。
- 打包：`config/tools.csv` 的 `release` 為 true，`build/acceptance/model_viewer/checks.json` 跑 `--help`、`info`。
- fixture：`nailer_v2.model_events.json` 是 nailer_v2 出貨資料改寫成的中間文件，給 AssetBuilder 當對照例。patchwood_ak 的形狀相同，也放得進（停止條件沒觸發）。
- **和宣告的出入**：
  - 修訂 4：(a) 追認實作時改的格式規則（空 `events` 拒絕、縮排 2、開檔時也查路徑）；(b) 模型對不上時開檔只標出、存檔才拒絕；(c) 路徑段規則（不收空名或 `.`、名字後的 `..`、超過根的 `..`）、`clips`／`sounds` 必填可空、`(model, clip)` 以寫下的字串比、`-0` 當 0。三項都核准（`v8-arch-gyo2-1212-t3-rev4-approved`），宣告第 7.7.3、7.7.4 節已改。**(a) 是實作時先改了格式才補修訂，這是我的錯**；之後改到中間格式，一律先停下交核准再寫程式（宣告與 dev_log 都記了）。
  - 不改格式的出入（dev_log〈和宣告不同的地方〉）：存檔排版縮排 2、每個物件展開；骨架畫成點和線，不是細方塊；CLI 收位置參數 `info <檔>`、`roundtrip <檔>`（照 audio_editor），不是 `--model`／`--events`；預覽相機的 orbit 從 voxel_map_editor 複製一份精簡版。
  - **修訂 5 → 修訂 6（路徑）**：修訂 5 讓工具在內容根下工作（Engine 加 E1 `ReferencePathTo`、E2 `NativePathWithin`），使用者看過後暫停，交研究卡（#511）比較交互模式，選 A：工具＝獨立 DCC，只讀寫自己的中間文件，素材管理只在 AssetBuilder（宣告第 5.0 節）。修訂 6 撤掉 E1、E2（`f91486b73`，相關檔取回 `5a431c907^`），Engine 只多 IO 層的 `RelativeNativePath` 一個公開介面；工具拿掉內容根，引用寫成「相對於文件資料夾」的路徑（`724de583e`）。中間文件的格式與引用的文字不變（文件與檔都在內容根下時，和修訂 5 寫出的逐字相同）。修訂 5 的 E1、E2、工具改寫 commit 留在分支歷史裡，沒有 revert commit 以外的改寫。
  - **修訂 7（Engine IO 的引用換算、壞引用不擋開檔）**：model_viewer 與物品編輯器（#502）逐字重複的路徑換算收進 Engine IO 的三個函式（`65c4e5fda`）；工具只剩錯誤型別的轉換（`07eeda017`）。讀不出的引用（絕對、走出根、含 `\`）不再讓整份文件開不了：那一欄保留原文、標成壞引用，不讀、存檔照原文寫回，作者重選那一欄就修好。宣告之外多做一件：`..` 不越過 Windows 共用的根。純淨審查後的修正（宣告修訂 7「審查後的修正」，主會話裁定與轉來）：`\` 在任何位置、每個平台都算讀不出（`18d6b2dd4`）；壞引用按欄位記、跟著 undo（`3899e2af2`）；壞引用另存到別處時在那裡讀得出來就拒存（`3db0a8ef6`）。改判定的五點在 dev_log〈改判定的檢證：修訂 7 改掉的開檔判定〉。
  - #502 審查轉來的兩件（`f6676fc2a`）：另存成文件自己（換個寫法）時當成存檔；聲音的對話框從文件的資料夾開始。
  - 修訂 5 期間和路徑無關、留下的修正：`roundtrip` 比存檔真正寫出的文字；視窗的命令列字交給 Shell 的解析；存回原檔不重新換算路徑；文件重置收成一處；`plugins/imgui` 加 Dear ImGui 內建的 `imgui_stdlib.cpp`，換掉自寫的字串輸入框（主會話轉來，「Engine 有就用」也適用於 Plugin）。
  - 要逐位元組比較的 fixture 加 `.gitattributes` 的 `-text`（`tests/model_viewer/fixtures/`），和 #502、`tests/voxel_map_editor/fixtures/` 相同（L1 第一次 Windows 紅的原因，第 5 節）。

## 2. 審查提出、我建議不改的

修訂 5、6 的純淨審查另記（下面）。前兩份審查都以 `bdd9e824e` 為對象，都沒有 blocker：設計審查 Opus／high（`general-purpose`）；純淨 Code Review **Fable／high**（`pure-code-reviewer`，只給範圍）。處理表在 dev_log〈審查與修正〉（設 1–8、純 1–15）。以下六項是設計上的取捨，建議不改：

| 項 | 審查的說法 | 建議照舊的理由 |
|---|---|---|
| 純 1 | 一個型別同時代表兩種路徑形態（檔內相對、記憶體裡絕對） | 已改一半：`ForEachPath` 是路徑欄位唯一的列舉處，讀寫時轉換。拆成兩個型別要複製整套結構與檢查；留在〈後續〉 |
| 純 8 | `Viewer` 職責太多，該拆成文件 session 與預覽 | 已搬出 `DialogFor`、`Files.hpp`、`Models.hpp`，衍生狀態收在一個 `Refresh()`。剩下的拆分是結構整理、不改行為，等下一個動到 `Viewer` 的功能再做 |
| 純 8 | `ViewerWindow.cpp` 太長，可拆面板 | 同上，結構整理；GUI 測試現在能從外面拿到 viewer，拆時有網 |
| 純 12、設 2 | 路徑文法（分隔字元、磁碟代號）該在 OS 層；Windows 上大小寫不同的路徑算兩個 | **修訂 6 已處理**：路徑運算全交 Engine（`MakeAbsolute`、`RemoveDotSegments`、`RelativeNativePath` 用 `SamePathComponent` 比名字）。大小寫只差的兩個寫法在工具裡仍算兩個；大小寫對不對由 AssetBuilder 判（研究卡第 8 節，`CaseMismatch` 要不要做交使用者） |
| 純 15 | 試聽時間的預期值照抄遊戲的算式 | 工具與遊戲只以資料交接、各自持有知識、用測試對齊（AGENTS §1.7）；遊戲的算式改了要同步，記在〈後續〉 |
| 設 nit | New／Open 不問就丟掉沒存的改動 | audio_editor 也只在關窗時問（`imgui_tool_window` 的 `CloseGuard`）；三個工具一起在那一層做比較一致，排進第 4 節 T3-3 |

另外沒做的一項測試：第 7.7.5 節的「只有骨架的模型」GUI 案例。沒有只有骨架的 FBX fixture，ufbx 也沒有能拿來組的範例；不開卡，有那種素材時補。

這六項你如果要改，我會加進第 4 節，不在本 PR 改。

**修訂 5 的純淨審查**（Opus／high，`09b97c42b..5173ced2b`；Fable 全停）：8 項，6 項當場修（dev_log〈修訂 5 的純淨審查〉）；第 2、6 點（E2 的形狀）轉主會話，後來因修訂 6 撤掉 E2 而不再適用；第 1 點的主體（內容路徑的強型別）因修訂 6 拿掉內容路徑而不再適用。

**修訂 7 的純淨審查**（Opus／high，`3fcf2d205..07eeda017`）：8 項。改 6 項：壞引用以文字認的誤判（主會話從 #502 也發現；改成按欄位、跟著 undo）、第一個模型是壞引用時留著前一份的模型、Windows 上中間的 `\`（主會話裁定 C：每個平台都拒）、壞引用的三種形狀收成一種、`isalpha` 依 locale、死碼與多餘的複製。不改 2 項（共用的根事後再比一次、`problem` 只存文字），理由在 dev_log〈修訂 7 的純淨審查〉。

**修訂 6 的純淨審查**（Opus／high，`787f9de44..724de583e`）：9 項。改 3 項：文件在檔案系統根或磁碟根時讀寫不一致（第 1 點，讀寫都改用 `<文件>/..` 交 Engine 處理根）、`Exists` 兩份、GUI 測試的 UTF-8。其餘 6 項不改，理由在 dev_log〈修訂 6 的純淨審查〉：引用的文法與大小寫歸 AssetBuilder（宣告第 5.0 節）；不加錯誤碼、不公開 IO 的 `Lexical`、不動 OS 層（修訂 6 的放行條件），後兩件列〈後續〉。

## 3. 改判定的檢證

修訂 7 的改判定（壞引用不擋開檔）：讀不出的引用不會被當成某個檔，這個性質仍由「不讀、照原文寫、在別處讀得出就拒存、標出給作者」守住；收緊的是 `\` 任何位置都拒、`..` 不越過共用的根。五點在 dev_log〈改判定的檢證：修訂 7 改掉的開檔判定〉。

修訂 5、6 各有一次改判定，五點在 dev_log〈改判定的檢證：修訂 5 改掉的路徑判定〉〈改判定的檢證：修訂 6 改掉的路徑判定〉。修訂 6 的摘要：工具不再判引用合不合法、在不在內容根下（放寬）；絕對引用、走出檔案系統根、算不出相對路徑才拒（收緊）；放寬的部分由 AssetBuilder 的 `ResolveReferencePath` 守（使用者選 A 的結果）。下面是修訂 4 時的那一次。

### 3.1 `tools-model-path-absolute`

修訂 4 (c) 加了「段不可空」之後，這條突變（絕對路徑不拒絕）判成 `wrong_failure`：`/` 開頭的路徑仍被新規則擋下，失敗不在 `expect` 那一句。看過結果才改，所以算改判定。全文在 dev_log〈改判定的檢證：`tools-model-path-absolute` 的 `expect`〉，摘要：

1. 原本守的性質：以 `/` 開頭的路徑被拒絕。
2. 放寬：`/` 開頭現在有兩條規則會拒（絕對路徑、第一段空），絕對路徑規則不再是唯一守門。
3. 收緊：磁碟代號（`C:/…`）只有絕對路徑規則會拒；這一行從 `CHECK_FALSE` 改成有名字的 `REQUIRE_FALSE(drive)`＋錯誤碼，突變的 `expect` 指到它（`REQUIRE_FALSE\( drive \) is NOT correct`）。
4. 原本的斷言仍有判定守住：`/assets/a.fbx` 的斷言還在，由「段不可空」守住；缺口是錯誤訊息的文字沒有測試（訊息只是說明，不是格式規則）。
5. 證據：主 checkout `build/evidence/v8-arch-gyo2-tools-model/mutations-rev4c.log`（6/6 killed）；手動套上突變的測試輸出 `path-absolute-mutant-output.log`：4 個斷言裡只有 `REQUIRE_FALSE( drive )` 失敗。

另兩條突變（`tools-model-gain-range`、`tools-model-missing-file-refused`）只跟著改名與搬檔改 `find`，替換與 `expect` 沒改；更早的兩條 `expect` 改寫也有五點（dev_log〈改判定的檢證：兩條突變的 `expect`〉）。

## 4. 待開卡清單與後續

宣告第 7.7.9 節原本沒有項目。審查之後，下列三項建議登記「待開卡」（不擋合併）。觸發條件寫成搜得到的形式。

| # | 項目 | 觸發條件 |
|---|---|---|
| T3-1 | ~~路徑文法與比較放進 OS 層~~ **修訂 6 已處理**（路徑運算全交 Engine；F-10 不再需要，宣告第 7.7 節修訂 5／6） | — |
| T3-2 | 預覽相機的 orbit 共用：voxel_map_editor 與 model_viewer 各一份，是否進 `imgui_tool_window` | ui_editor（T4）也要 orbit 時 |
| T3-3 | 沒存的改動在 New／Open 時也問：audio_editor、model_viewer、item_editor 一起，在 `imgui_tool_window` 層 | 使用者提出；或下一個 `imgui_tool_window` 的工具開卡時 |

**不另開卡、留在 dev_log〈後續〉的**：`Viewer` 拆 session／預覽、`ViewerWindow.cpp` 拆面板、兩種路徑形態分型別、試聽算式與遊戲同步。T3-3（New／Open 不問）主會話已記進〈後續小事〉（`d0a5848f0`）。

**已由別處負責的**：修訂 4 (a)(c) 與 AssetBuilder 對齊：AssetBuilder 宣告第 15 節已寫要對齊 T3 修訂 4（主會話 12-12 確認，不另轉）。

## 5. 驗證

細節見 dev_log〈驗證〉。

- **修訂 7（head `84c8ffc58`）**：
  - 本機（macOS arm64，`build/target/_build/model`）：IO 測試 62 案；相關 ctest（model_viewer、io、boundary_guard、naming）全過。merge origin/gyo2（`56b24314c`）後的 `ctest -L "cpu|shader"` 300/303，3 個在負載平均 122～140 下逾時（OS 層沒動，交 L1；dev_log〈修訂 7 的實作〉）。
  - 本機突變：IO 7/7 killed（`io-reference-share-left` 只在 Windows；`mutations-rev7-review-io.log`）；工具 30/30 killed（`mutations-rev7-review-tool.log`、`mutations-rev7-save-deeper*.log`）。
  - L1：49101868761（`d18e54e54`）、49103960277（`3899e2af2`）在 head 換掉後取消；49104704253（`3db0a8ef6`）三平台測試全過、Windows（C4457：區域變數遮住參數，`07eeda017` 起就有）與 Linux（`-Wmissing-field-initializers`）的警告 gate 紅，`84c8ffc58` 改名與補初始化；**49113500844（`84c8ffc58`）三平台成功，CI gate 成功**。
- **修訂 6（head `724de583e`）**：
  - 本機（macOS arm64，`build/target/_build/model`）：`ctest -L "cpu|shader"` 300/300（第一輪 299/300，`os.boundary_guard` 擋下測試裡的 `#ifdef _WIN32`，改成執行時判斷）。
  - 本機突變：工具 21/21 killed（`mutations-rev6-tool.log`＋`-rerun.log`：兩條 `no_case` 改 `cases` 後 killed）；io 新增 6 條，本機 4/4 killed，2 條只在 Windows（`mutations-rev6-io.log`）。
  - L1：run 49075105773（`724de583e`）、49075632100（`c0aac5893`）都在 head 換掉後取消（純淨審查修正、merge origin/gyo2）。merge 後（`34a57b109`，衝突只在 `config/tools.csv`）本機 `ctest -L "cpu|shader"` 303/303；`47771167b` 的 run 49077834222 也在 #502 審查的修正 push 後取消。`f6676fc2a`（#502 審查轉來的兩件）：run 49078819572，三平台成功，CI gate 成功（Windows 上跑了 `RelativeNativePath` 只在 Windows 的測試：磁碟、共用、大小寫）。
- **修訂 5 期間**：L1 run 49008925621（`789edd6a5`）三平台通過；Package trial run 49008931188 通過。
- **修訂 4 時**（以下是當時的紀錄）。本機（macOS arm64；gui 變體 `build/target/_build/model`，cli 變體 `build/target/_build/model-cli`）：`ctest -R "gyo_model_viewer|naming"` gui 5/5、cli 4/4；`gyo_model_viewer_tests` 48 案 511 條；`gyo_model_viewer_gui_tests` 4 案。
- **本機突變**：22／22 killed（`mutations-all-22.log`）。本批新增：審查修正 6 條、修訂 4 (c) 4 條；改判定 1 條（第 3 節）。L1 修正後只改到標頭的那 1 條（`tools-model-doc-version`）重跑，killed。
- **Linux 完整重跑**（D184，`container_run.py plan --scope changed-files`）：修訂 4 時的 plan（head `2661114da`，23 條）作廢。修訂 6 的 plan（`t3-rev6`，base `a4e9e5be6`＝origin/gyo2，head `47771167b`）：48 條，4 個 catalog：`tests/model_viewer/mutations.json` 21、IO 的 `io_user_files_mutations.json` 15、OS 子系統 `mutations.json` 11（本 PR 改了 `NativeFileSystem.cpp`）、`r0b3_mutations.json` 1（`config/tools.csv`）。另有 4 條只在 Windows（`io-within-case`、`io-relative-bytes`、`io-relative-any-root`、`io-w3-windows-text-ignored`），Linux 不跑。asset 的 catalog 因 E1、E2 撤回後和 gyo2 相同，不在範圍。這份 plan 因修訂 7 作廢。**修訂 7 的 plan（`t3-rev7-final`，base `354a4ed1c`，head `84c8ffc58`）：64 條**，`tests/model_viewer/mutations.json` 30、`io_user_files_mutations.json` 22、OS 子系統 11、`r0b3_mutations.json` 1；另 5 條只在 Windows（上面 4 條加 `io-reference-share-left`），Linux 不跑。沒有會開 SDL 視窗的測試（GUI 測試以 `windowed=false` 建 Product），分段容器的 `SDL_VIDEODRIVER=x11` 不影響。上限：seed 4 CPU／8 GiB、3 段各 2 CPU／4 GiB（主會話排程，和 #488、#503 共用主機）。**結果：VALID，執行 59、killed 58、survived 1、wrong_failure 0、stale 0、skipped 5（只在 Windows）。** seed 14:50Z～15:20Z（UTC），三段 15:20Z～15:24Z；seed 後 volume 剩 70.9 GiB。存活的 `io-within-trailing-kept` 是環境造成的：分段容器以 root（uid 0）跑，殺它的測試〈IsNativePathWithin reads a trailing separator the same way when the OS cannot resolve the root〉要靠「拿掉目錄權限讓 OS 解析失敗」走到被突變的退路，root 不受權限限制（測試的註解寫明 superuser 下兩邊都解析成功）。本 PR 沒動這段程式（`WithoutTrailingSeparator`），`UserFilesTests.cpp` 只有新增；本機（非 root）同一條 1/1 killed（`mutations-within-trailing-local.log`）。容器與 volume 已 `clean`。證據：主 checkout `build/evidence/v8-arch-gyo2-tools-model/linux-rerun/t3-rev7-final/`。
- **L1**：
  - `aa9b240ce`：run 48967923282，macos-arm64 過；linux-x64 測試全過，但 GCC 14 新增 11 個 `-Wmissing-field-initializers`（警告 gate 紅）；windows-x64 fixture 被 checkout 成 CRLF、兩個逐位元組比較的案紅，另有 `fopen` 的 C4996。`bf5902e51` 改：aggregate 成員加 `{}`（在 `gyo-linux` 的 GCC 14 以最小重現確認）、fixture 加 `-text`、`std::ofstream`。沒改任何斷言或 `expect`。
  - `bf5902e51`：run 48975376069，三平台成功，CI gate 成功。
- **打包**（`package` label）：`789edd6a5` 的 run 49008931188 通過；修訂 7 的 head `84c8ffc58`：run 49113506473 通過（之後的 `155c87ef3` 只改文件）。

## 6. 用時與預算

宣告第 7.7.7 節：估時 18～25 h，停止線 37.5 h。

| 段 | 時間（牆鐘，git 與本會話的時間戳，JST） | 備註 |
|---|---|---|
| 子批宣告與修訂 1～3 | 12-12 13:26～18:31，約 5 h | 宣告第 7.7 節；不在 18～25 h 的估時內 |
| 實作（第 1～4 步） | 18:43～19:31（`b80d6bdff`），約 0.8 h | 核准（gyo2 `f76de99c0`，merge `25b9fa606`）起算 |
| 審查（兩份並行）、修正、修訂 4 (c) | 19:31～20:18（`aa9b240ce`），約 0.8 h | 修訂 4 等核准的時間在內 |
| L1 兩輪與修正、dev_log | 20:18～22:49（`2661114da`），約 2.5 h | 大部分是等 L1（每輪約 1 h） |
| 本頁、Linux 重跑的 plan、打包 | 22:49～ | 等 Linux 重跑與打包 |
| 合計（核准起算，到修訂 4 的本頁） | **約 5.2 h** | 估時的約 21～29%，等候時間在內 |
| 修訂 5（宣告、E1／E2、工具改寫、審查修正、L1） | 12-13 00:41～03:16（`789edd6a5`），約 2.6 h | 中間主會話撤回核准又重定，等候在內 |
| 暫停（研究卡） | 03:16～14:54 | 不算用時 |
| 修訂 6（宣告、Engine、工具） | 宣告 `787f9de44` 14:54；放行後實作 14:55～15:08（`724de583e`），約 0.2 h；宣告的撰寫時間沒有時間戳，估 0.5 h 內 | 估時 4～6 h，實際遠低於估時：工具大多取回修訂 5 之前（宿主路徑）的程式與測試 |
| 修訂 6 之後到修訂 7 前（純淨審查修正、merge、#502 轉來的兩件、L1） | 15:08～19:34 | 大部分是等 L1 與主機排程 |
| 修訂 7（宣告 `3fcf2d205` 19:34；Engine、工具、純淨審查與轉來的修正、L1 四輪） | 19:34～22:08（`84c8ffc58`），約 2.6 h | 估時 +2.5～4 h；等 L1 在內 |
| 合計（不含暫停與修訂 6～7 之間的等候） | **約 11.1 h** | 停止線 37.5 h 內；牆鐘是時間戳，不是工時紀錄。Linux 重跑與打包另計 |

用時遠低於估時，主要是兩個原因。第一，估時照 master 原始碼的移植量與 T1 的實績估，實際上格式、路徑、播放與 GUI 由一個會話連續寫；審查後的修正（設 1–8、純 1–15）約 0.8 h 內做完。第二，宣告階段（約 5 h）先把格式、檢查分工與 master 測試的分類定好，實作時少了判斷。牆鐘是時間戳，不是工時紀錄。
