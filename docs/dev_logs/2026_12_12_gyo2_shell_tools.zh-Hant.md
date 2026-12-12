# 2026-12-12 命令層 `shell`：兩個工具的操作表（第 5～7 步，`v8-arch-gyo2-shell`）

Owner：「任務卡」命令層 shell（GYO2 重建主會話 local_cb825af5 開）。分支 `claude/gyo2-shell-module`（draft PR #497，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[shell-declaration.zh-Hant.md](../architecture/target/v2/shell-declaration.zh-Hant.md)（修訂 2，第 14 節）。前一批：[2026_12_11_gyo2_shell_module.zh-Hant.md](2026_12_11_gyo2_shell_module.zh-Hant.md)。

## 前提

1. 主會話轉來：#490 已合併（`4ca33b1f6`，使用者原話「合併 #490」，HANDOFF `v8-arch-gyo2-1212-merge-490`）；先 fetch＋merge 跟上 `gyo2`，再做第 5～8 步。R8（`jsonschema`）使用者還沒定，不擋。
2. 基底：merge `771ea73bc`（`origin/gyo2` 進本分支）。第 5.1 節的假設和合併後的程式相同，停止條件沒碰到。

## 做了什麼

- `shell`：`OperationTable::CallText(context, name, jsonText)`（R10）：先找名字，再 `Json::Parse`；不是 JSON → 外層 `InvalidArguments`。測試 `[sh-call-text]`。
- audio（第 5 步）：
  - `Editor` 的 `Open`、`OpenSource`、`OpenProject`、`SaveProjectTo`、`SetContentRoot` 回 `Result<void>`，`Export` 回 `Result<ExportReport>`；`Status()` 的字照舊。`SetTrim`、`SetGain` 照舊 `void`（R9）。錯誤碼加 `UnknownFileKind`（R11）。
  - `Operations.hpp`／`.cpp`：12 個操作（`audio.info`、`audio.convert` 是 CLI 的兩個命令，stdout 的字照舊）。
  - `Main.cpp`：`info`、`convert` 經 `ArgumentsFromCommandLine` → `CallText`；結束碼 0／2／3／4 不變。
  - GUI：Save Project、Whole source、0 dB、Export、啟動時開的檔呼叫表；拖曳、打字、對話框的回答照舊。
- voxel（第 6 步）：
  - `VoxelDocument`（`Document.hpp`／`.cpp`，R13）：原本 `EditorWindow` 的 `session_`、`files_`、`preview_`、`generation_` 與開檔、存檔、匯入、`SyncPreview`。
  - `Operations.hpp`／`.cpp`：17 個操作（文件 9 個、檔案 8 個）；編輯類操作各是一步 undo（`BeginStroke`／`EndStroke`，錯了 `CancelStroke`）。錯誤碼加 `InvalidOption`、`NotOpen`（R11）；`voxel.open` 加 `fresh`（R12）。
  - `Main.cpp`：`edit`、`--help` 以外的 8 個命令經表；`verify-map` 不同 → `data` 的 `same:false`，文字印 stderr、回 4（R14）。
  - GUI：Resource `EditorState` 用 `unique_ptr` 持有 `VoxelDocument`，`EditorWindow` 拿參照；開檔、New、存檔（含「覆蓋」）、匯入 .gox、Undo／Redo 的鍵與按鈕呼叫表；拖曳照舊直接改 `EditSession`。
- 測試：`tests/audio_editor/OperationsTests.cpp`（`[audio-ops-same]`、`-errors`、`-info`、`-schema`）、`tests/voxel_map_editor/OperationsTests.cpp`（`[voxel-ops-same]`、`-undo`、`-save`、`-closed`、`-options`、`-schema`）；宣告第 7 節 T1～T7。
- 突變（第 7 步）：audio 新 6 條、voxel 新 7 條、shell 新 1 條；既有 3 條改 `find`（程式搬家，期待值不變，R15）。

## 改判定

沒有。兩個工具的 `CliTests.cmake`、GUI 測試、`EditingTests` 不改；audio `EditorTests.cpp` 只在 20 處呼叫加 `static_cast<void>(…)`，期待值不動。

## 驗證

- 本機（Intel macOS，preset `test`，`GYO_TOOLS=audio_editor;voxel_map_editor`，gui 變體）：建置警告 0；`ctest -R "audio_editor|voxel_map_editor|gyo_shell"` 7／7 過（`gyo_shell_tests`、兩個工具的 unit、`.cli`、`.gui`）。證據：主 checkout `build/evidence/v8-arch-gyo2-shell/ctest-tools-step5-7.log`。
- 突變（D184 範圍 A：新突變、`find` 在改動檔案上的既有突變、殺它的測試被改過的）：audio 12／12、voxel 10／10、shell 29／29 killed（shell 因 `OperationTable.hpp` 改了全跑）。證據：`mutations-step7-{audio_editor,voxel_map_editor,shell}.log`。
- cli 變體（`GYO_TOOL_VARIANT=cli`）本機沒建，交 L1。
- L1 三平台、Linux 主機的完整重跑：見下一次更新。

## 剩下的

- 第 7 步的 L1 三平台、Linux 完整重跑（只經 `docker --context gyo-linux`）。
- 第 8 步：設計審查（Opus／high）、純淨 Code Review（Fable／high）、修正、合併前核准頁、Module 頁 DI 定稿。
- R8 的 `jsonschema` 對照：等使用者定。
