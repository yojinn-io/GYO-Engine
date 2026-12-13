# 合併前核准：model_viewer（`v8-arch-gyo2-tools-model`）

更新：2026-12-13。**路徑部分暫停，等研究卡（HANDOFF `v8-arch-gyo2-1213-tools-interaction-research`）。**宣告第 7.7 節的修訂 5（E1、E2、內容根）已推送、留在分支上，去留等研究卡的結論；這一頁第 2～5 節還沒照修訂 5 更新，研究卡定了再一起改。Linux 完整重跑也等那之後。合併要使用者另外說「合併」。

舊狀態（12-12）：等 Linux 完整重跑，之後等合併前核准。 PR [yojinn-io/GYO-Engine#501](https://github.com/yojinn-io/GYO-Engine/pull/501)（draft，base `gyo2`）。宣告：[tools-port-declaration.zh-Hant.md](tools-port-declaration.zh-Hant.md) 第 7.7 節（子批宣告修訂 2＋修訂 3＋修訂 4，修訂 4 核准 `v8-arch-gyo2-1212-t3-rev4-approved`）。dev_log：[2026_12_12_gyo2_tools_model_viewer.zh-Hant.md](../../../dev_logs/2026_12_12_gyo2_tools_model_viewer.zh-Hant.md)。

要你看的有兩件：第 2 節審查提出、我建議不改的六項；第 4 節的待開卡清單。

## 1. 做了什麼、和宣告的出入

- model_viewer 只讀寫自己的中間文件 `gyo.model_events` v1（一份文件放一個模型的 clip 事件與事件的聲音），不讀也不寫 catalog；轉成遊戲的 v2 交 AssetBuilder（Q-T3′，`v8-arch-gyo2-1212-t3-model-viewer-intermediate-doc`；宣告第 7.7.3、7.7.4 節）。
- 一張 shell 操作表（16 個 `model.*` 操作，修訂 3，`v8-arch-gyo2-1212-t3-shell-a`）供命令列、視窗、測試共用；命令列 `info`、`roundtrip`。
- 視窗（`gui` 變體，預設）：預覽（render target、`Mesh3d`＋`SkinPose`、骨架疊圖）、時間軸（拖曳一次一步 undo）、事件與聲音面板、照遊戲公式的試聽、「找不到」的標示、檔在別處被改過就不覆蓋。
- 打包：`config/tools.csv` 的 `release` 為 true，`build/acceptance/model_viewer/checks.json` 跑 `--help`、`info`。
- fixture：`nailer_v2.model_events.json` 是 nailer_v2 出貨資料改寫成的中間文件，給 AssetBuilder 當對照例。patchwood_ak 的形狀相同，也放得進（停止條件沒觸發）。
- **和宣告的出入**：
  - 修訂 4：(a) 追認實作時改的格式規則（空 `events` 拒絕、縮排 2、開檔時也查路徑）；(b) 模型對不上時開檔只標出、存檔才拒絕；(c) 路徑段規則（不收空名或 `.`、名字後的 `..`、超過根的 `..`）、`clips`／`sounds` 必填可空、`(model, clip)` 以寫下的字串比、`-0` 當 0。三項都核准（`v8-arch-gyo2-1212-t3-rev4-approved`），宣告第 7.7.3、7.7.4 節已改。**(a) 是實作時先改了格式才補修訂，這是我的錯**；之後改到中間格式，一律先停下交核准再寫程式（宣告與 dev_log 都記了）。
  - 不改格式的出入（dev_log〈和宣告不同的地方〉）：存檔排版縮排 2、每個物件展開；骨架畫成點和線，不是細方塊；CLI 收位置參數 `info <檔>`、`roundtrip <檔>`（照 audio_editor），不是 `--model`／`--events`；預覽相機的 orbit 從 voxel_map_editor 複製一份精簡版。
  - 要逐位元組比較的 fixture 加 `.gitattributes` 的 `-text`（`tests/model_viewer/fixtures/`），和 #502、`tests/voxel_map_editor/fixtures/` 相同（L1 第一次 Windows 紅的原因，第 5 節）。

## 2. 審查提出、我建議不改的

兩份審查都以 `bdd9e824e` 為對象，都沒有 blocker：設計審查 Opus／high（`general-purpose`）；純淨 Code Review **Fable／high**（`pure-code-reviewer`，只給範圍）。處理表在 dev_log〈審查與修正〉（設 1–8、純 1–15）。以下六項是設計上的取捨，建議不改：

| 項 | 審查的說法 | 建議照舊的理由 |
|---|---|---|
| 純 1 | 一個型別同時代表兩種路徑形態（檔內相對、記憶體裡絕對） | 已改一半：`ForEachPath` 是路徑欄位唯一的列舉處，讀寫時轉換。拆成兩個型別要複製整套結構與檢查；和 #502 的同形程式一起在 F-10 判 |
| 純 8 | `Viewer` 職責太多，該拆成文件 session 與預覽 | 已搬出 `DialogFor`、`Files.hpp`、`Models.hpp`，衍生狀態收在一個 `Refresh()`。剩下的拆分是結構整理、不改行為，等下一個動到 `Viewer` 的功能再做 |
| 純 8 | `ViewerWindow.cpp` 太長，可拆面板 | 同上，結構整理；GUI 測試現在能從外面拿到 viewer，拆時有網 |
| 純 12、設 2 | 路徑文法（分隔字元、磁碟代號）該在 OS 層；Windows 上大小寫不同的路徑算兩個 | 要改 Engine 的 OS 層，是本批的停止條件；排進第 4 節 T3-1 |
| 純 15 | 試聽時間的預期值照抄遊戲的算式 | 工具與遊戲只以資料交接、各自持有知識、用測試對齊（AGENTS §1.7）；遊戲的算式改了要同步，記在〈後續〉 |
| 設 nit | New／Open 不問就丟掉沒存的改動 | audio_editor 也只在關窗時問（`imgui_tool_window` 的 `CloseGuard`）；三個工具一起在那一層做比較一致，排進第 4 節 T3-3 |

另外沒做的一項測試：第 7.7.5 節的「只有骨架的模型」GUI 案例。沒有只有骨架的 FBX fixture，ufbx 也沒有能拿來組的範例；不開卡，有那種素材時補。

這六項你如果要改，我會加進第 4 節，不在本 PR 改。

## 3. 改判定的檢證：`tools-model-path-absolute`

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
| T3-1 | 路徑文法與比較放進 OS 層：分隔字元、磁碟代號、Windows 的大小寫比較（純 12、設 2）。要改 Engine，和 #502 的 F-10（工具共用的 `References`／`FileAccess`）一起判 | F-10 開卡時（#501 與 #502 都合併後）；或 AssetBuilder 要同一套解析時 |
| T3-2 | 預覽相機的 orbit 共用：voxel_map_editor 與 model_viewer 各一份，是否進 `imgui_tool_window` | ui_editor（T4）也要 orbit 時 |
| T3-3 | 沒存的改動在 New／Open 時也問：audio_editor、model_viewer、item_editor 一起，在 `imgui_tool_window` 層 | 使用者提出；或下一個 `imgui_tool_window` 的工具開卡時 |

**不另開卡、留在 dev_log〈後續〉的**：`Viewer` 拆 session／預覽、`ViewerWindow.cpp` 拆面板、兩種路徑形態分型別（併入 F-10 判）、試聽算式與遊戲同步。

**已由別處負責的**：修訂 4 (a)(c) 與 AssetBuilder 對齊：AssetBuilder 宣告第 15 節已寫要對齊 T3 修訂 4（主會話 12-12 確認，不另轉）。

## 5. 驗證

細節見 dev_log〈驗證〉。

- **本機**（macOS arm64；gui 變體 `build/target/_build/model`，cli 變體 `build/target/_build/model-cli`）：`ctest -R "gyo_model_viewer|naming"` gui 5/5、cli 4/4；`gyo_model_viewer_tests` 48 案 511 條；`gyo_model_viewer_gui_tests` 4 案。
- **本機突變**：22／22 killed（`mutations-all-22.log`）。本批新增：審查修正 6 條、修訂 4 (c) 4 條；改判定 1 條（第 3 節）。L1 修正後只改到標頭的那 1 條（`tools-model-doc-version`）重跑，killed。
- **Linux 完整重跑**（D184，`container_run.py plan --scope changed-files`，base `f76de99c0`，head `2661114da`）：23 條（`tests/model_viewer/mutations.json` 22 條：`gyo_model_viewer_tests` 21、command 1；`tests/common/ci/r0b3_mutations.json` 1 條 `ci-broken-release-selection`，本 PR 改了 `config/tools.csv`）。**（等主會話排主機，跑完補）**。證據：主 checkout `build/evidence/v8-arch-gyo2-tools-model/linux-rerun/`。
- **L1**：
  - `aa9b240ce`：run 48967923282，macos-arm64 過；linux-x64 測試全過，但 GCC 14 新增 11 個 `-Wmissing-field-initializers`（警告 gate 紅）；windows-x64 fixture 被 checkout 成 CRLF、兩個逐位元組比較的案紅，另有 `fopen` 的 C4996。`bf5902e51` 改：aggregate 成員加 `{}`（在 `gyo-linux` 的 GCC 14 以最小重現確認）、fixture 加 `-text`、`std::ofstream`。沒改任何斷言或 `expect`。
  - `bf5902e51`：run 48975376069，三平台成功，CI gate 成功。
- **打包**（`package` label，run 48987590544，head `2661114da`）：**（跑完補）**。之前的 Package trial 都是沒有 label 而 skip，打包到這次才第一次跑。

## 6. 用時與預算

宣告第 7.7.7 節：估時 18～25 h，停止線 37.5 h。

| 段 | 時間（牆鐘，git 與本會話的時間戳，JST） | 備註 |
|---|---|---|
| 子批宣告與修訂 1～3 | 12-12 13:26～18:31，約 5 h | 宣告第 7.7 節；不在 18～25 h 的估時內 |
| 實作（第 1～4 步） | 18:43～19:31（`b80d6bdff`），約 0.8 h | 核准（gyo2 `f76de99c0`，merge `25b9fa606`）起算 |
| 審查（兩份並行）、修正、修訂 4 (c) | 19:31～20:18（`aa9b240ce`），約 0.8 h | 修訂 4 等核准的時間在內 |
| L1 兩輪與修正、dev_log | 20:18～22:49（`2661114da`），約 2.5 h | 大部分是等 L1（每輪約 1 h） |
| 本頁、Linux 重跑的 plan、打包 | 22:49～ | 等 Linux 重跑與打包 |
| 合計（核准起算，到本頁） | **約 5.2 h** | 估時的約 21～29%，等候時間在內 |

用時遠低於估時，主要是兩個原因。第一，估時照 master 原始碼的移植量與 T1 的實績估，實際上格式、路徑、播放與 GUI 由一個會話連續寫；審查後的修正（設 1–8、純 1–15）約 0.8 h 內做完。第二，宣告階段（約 5 h）先把格式、檢查分工與 master 測試的分類定好，實作時少了判斷。牆鐘是時間戳，不是工時紀錄。
