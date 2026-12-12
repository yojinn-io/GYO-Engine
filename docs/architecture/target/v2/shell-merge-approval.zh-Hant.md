# 合併前核准：命令層 `shell` 與兩個工具的操作表（`v8-arch-gyo2-shell`）

更新：2026-12-12。**狀態：等合併前核准。合併要使用者另外說「合併」。** PR [yojinn-io/GYO-Engine#497](https://github.com/yojinn-io/GYO-Engine/pull/497)（draft，base `gyo2`）。宣告：[shell-declaration.zh-Hant.md](shell-declaration.zh-Hant.md) 修訂 3（R1～R22）。Module 頁：[shell.zh-Hant.md](shell.zh-Hant.md)。dev_log：[2026_12_11_gyo2_shell_module.zh-Hant.md](../../../dev_logs/2026_12_11_gyo2_shell_module.zh-Hant.md)、[2026_12_12_gyo2_shell_tools.zh-Hant.md](../../../dev_logs/2026_12_12_gyo2_shell_tools.zh-Hant.md)。

要你看的有四件。

## 1. Design Invariants 的最終文字（[shell.zh-Hant.md](shell.zh-Hant.md) 第 4 節）

和草稿比，改了三條（照設計審查的建議）：

- **SH-2 一份描述推四樣**（草稿是「推三樣」）：除了檢查、JSON Schema、命令列，處理函式讀檢查過的值（`Arguments` 與新的 `IntegerOf`）也照同一套規則。這一條是兩份審查都抓到的缺陷改出來的（第 2 節 R16）。
- **SH-3**：寫明三種錯誤是哪三種，`CallText` 的「不是 JSON」算 `InvalidArguments`。
- **SH-4 同步、不留呼叫之間的狀態**（草稿是「無狀態」）：表本身存著登記的操作，「無狀態」不準確。

SH-1、SH-5、SH-6 照草稿。SH-2 的 Python `jsonschema` 那一半還沒跑（R8，等你定裝不裝）；頁上寫明在那之前證據只有 `Call` 這一邊。

## 2. 和宣告的出入（修訂 2、3）

修訂 2（第 5～7 步，宣告第 14 節）：
- R9 GUI 的分法、R10 `CallText`、R11 新的錯誤碼（audio `UnknownFileKind`；voxel `InvalidOption`、`NotOpen`）、R12 `voxel.open` 的 `fresh`、R13 `VoxelDocument`、R14 `verify-map` 的「不同」、R15 突變。

修訂 3（第 8 步審查後，宣告第 15 節）：
- **R16（缺陷）**：`{"cells":[[1.0,0,0]]}` 通過檢查，在 voxel 的處理函式裡碰到 assert 中止。先寫測試重現（SIGABRT），再修：`shell` 公開 `IntegerOf`，和檢查同一套讀法。
- **R17**：R9 原本讓 audio 的對話框回答、catalog 下拉直接呼叫 `Editor`，voxel 的方塊表也沒有操作。研究頁只排除逐幀互動與介面狀態，所以改成都經表：audio 拿掉 `Editor::Chose`，改用 `OperationForDialog`；voxel 加 `add_block`、`update_block`、`remove_block`（voxel 共 20 個操作）。
- R18 `SetTrim` 回 `Result`；R19 參數工廠與 `ObjectText` 進 `shell`；R20 `same:false` 只看 `verify_map`；R21 voxel 視窗不借工具的錯誤碼；R22 小處。

## 3. 審查提出、我建議不改的（改的話要推翻已核准的決定）

純淨 Code Review 有三項要推翻之前的決定才改得了。我的建議是三項都照舊。

**3.1 一張表裡混了兩種操作**（純淨審查第 2 項）
- 現況：CLI 的檔案命令（`build_map` 等）不用 context，CLI 只好給一個空的 `VoxelDocument` 或 `Editor`。
- 審查的建議：拆成兩張表，或在 `OperationInfo` 加命令列名。
- 建議照舊（宣告第 11 節第 6、7 點）。之後 MCP 的 `tools/list` 要一份完整清單，一張表最直接。空的 context 只在 CLI 的 `Command()` 裡出現一次。

**3.2 GUI 經表要寫 JSON 文字**（純淨審查第 3 項）
- 審查的建議：處理函式收有型別的 struct，視窗直接建 struct，JSON 只在邊界（CLI、MCP）轉。
- 建議照舊：研究頁 #492 定的是「同一個操作只有一個入口」，測試、CLI、MCP、GUI 走同一條路；改成 struct 等於 GUI 繞過檢查。
- 審查指出的「只繞了一部分」已經修了（R17）。手寫 JSON 的成本由 `ObjectText` 減輕（R19）。

**3.3 `Reply` 是兩條無型別的字串**（純淨審查第 5 項）
- 建議照舊到 MCP 那一批。那時要 `outputSchema`，`data` 的形狀才有讀者，一起定。
- 審查指出的 `same:false` 套到所有命令，已經修了（R20）。

這三項如果你要改，我會開成之後的項目，不在本 PR 改。

## 4. 留到之後的（不擋合併）

| 項 | 出處 | 為什麼之後 |
|---|---|---|
| `CallCommandLine`（`ArgumentsFromCommandLine`＋`CallText` 合成一步，兩個 `Main.cpp` 的 `Command()` 合一） | 設計審查第 5 項 | 兩個工具的結束碼對照不同，合一要先定共用的形；第三個工具（T3）開工前做 |
| `VoxelDocument` 改成獨立的 Resource（Bevy 的形） | 設計審查第 7 項 | 現在的 `unique_ptr`＋參照和 #490 的視窗一致、膠水少 |
| `ValueShape` 改 `std::variant`＋`std::visit`；`Add` 時一次驗完 `Parameter` 的組合 | 純淨審查第 7、8 項 | 結構重寫，不影響行為；放進之後的整理 |
| CLI 文法（`--` 終止符、`--name=value`、Boolean 給 false） | 純淨審查第 9 項 | 兩個工具今天的命令都不需要 |
| `Usage`、`Effect`、`InputSchema` 沒有非測試的使用者；`kHelp` 手寫 | 純淨審查第 6 項 | `InputSchema`、`Effect` 是給 MCP 的（使用者「MCP先不急」）；`kHelp` 的形 `CliTests.cmake` 有比，改成由表產生要和 MCP 一起 |
| 錯誤通道的慣例（`optional<string>` 當失敗原因、`Add` 回 true＝取代） | 純淨審查第 10 項 | 內部寫法；`Add` 照 Bevy 的 `insert`（回有沒有舊的） |

R8（Python `jsonschema` 對照）：等你定裝不裝。

## 驗證

細節見 dev_log `2026_12_12_gyo2_shell_tools.zh-Hant.md`〈第 8 步〉。

- **本機**（Intel macOS，preset `test`，兩個工具的 gui 變體）：建置警告 0；`ctest -R "audio_editor|voxel_map_editor|gyo_shell"` 7／7。證據：`ctest-tools-step8.log`。
- **本機突變**（範圍 A）：
  - 第 7 步：51／51 killed。
  - 第 8 步修正後：audio 12／12、voxel 10／10、shell 18／18 killed。其中 2 條的 `find` 失效，改 `find` 後重跑 killed，期待值不變。
- **Linux 完整重跑**（`eee751276`，`docker --context gyo-linux`）：61 條，60 killed，survived 0。
  - 剩下 1 條 build_failed：`ei-not-default`。這條在 `gyo2` 上本來就是 build_failed，已記在批次表〈後續小事〉，本線不處理。
  - `0ef1288be` 只補 `.parameters = {}`，行為不變，沒有再跑 Linux。
- **L1**：
  - `eee751276`：linux-x64 的警告閘出現 5 條新的 GCC `-Wmissing-field-initializers`，已在 `0ef1288be` 修掉。
  - `0ef1288be`：run 48942005775，三平台都成功，CI gate 成功。
- **審查報告**（主 checkout `build/evidence/v8-arch-gyo2-shell/`）：
  - `design-review-step8.md`：Opus 5.5／high。
  - `pure-code-review-step8.md`：Fable 5.2／high。新的 Engine Module 屬於機制級，照 `pure-review-fable-only-for-mechanism` 的試行用 Fable。
