<!-- batch: 2026_12_12_gyo2_shell_tools -->
# 2026-12-12 命令層 `shell`：兩個工具的操作表與審查（第 5～8 步，`v8-arch-gyo2-shell`）

Owner：「任務卡」命令層 shell（GYO2 重建主會話 local_cb825af5 開）。分支 `claude/gyo2-shell-module`（draft PR #497，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[shell-declaration.zh-Hant.md](../architecture/target/v2/shell-declaration.zh-Hant.md)（修訂 2 第 14 節、修訂 3 第 15 節）。合併前核准頁：[shell-merge-approval.zh-Hant.md](../architecture/target/v2/shell-merge-approval.zh-Hant.md)。前一批：[2026_12_11_gyo2_shell_module.zh-Hant.md](2026_12_11_gyo2_shell_module.zh-Hant.md)。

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
- commit `6b7d00437`。L1 dispatch run 48934719123；Linux 完整重跑（`container_run.py`，名稱 `shell-6b7d00437`）在種子建置時停掉、`clean` 刪了容器與 volume：第 8 步的修正要改 head，跑舊 head 沒有用。

## 第 8 步：兩種審查與修正

- 設計審查：general-purpose 子 agent，Opus 5.5／high，範圍 `85cad7a21..6b7d00437`，標準是批次表〈每批的設計審查〉5 項。純淨 Code Review：`pure-code-reviewer`，Fable 5.2／high，只給範圍。報告：主 checkout `build/evidence/v8-arch-gyo2-shell/design-review-step8.md`、`pure-code-review-step8.md`。
- 兩份都抓到同一個缺陷：`{"cells":[[1.0,0,0]]}` 通過 `shell` 的檢查（R1 收 `1.0`），voxel 的處理函式用 `json` 的 `AsInt64` 讀而碰到 assert。先寫 `[voxel-ops-whole-number]` 重現（SIGABRT），再修（R16：`shell` 公開 `IntegerOf`）；`shell` 側補 `[sh-integer-of]`。
- 其他修正（宣告第 15 節）：
  - R17：audio 拿掉 `Editor::Chose`，對話框的回答與 catalog 下拉經表；voxel 加三個方塊表的操作（共 20 個）。
  - R18：`SetTrim` 回 `Result`。
  - R19：參數工廠與 `ObjectText` 進 `shell`，拿掉「寫不出時退回 `{}`」。
  - R20：`same:false` 只看 `verify_map`。
  - R21：voxel 視窗不借工具的錯誤碼。
  - R22：小處。
- 判斷：純淨審查第 2、3、5 項（拆表、GUI 改收 struct、`Reply` 的型別）要推翻已核准的決定（宣告第 11 節第 6、7 點、研究頁 #492），我建議照舊，交核准頁第 3 節由使用者定；其他留到之後的列在核准頁第 4 節。
- 改判定：沒有。audio `EditorTests.cpp` 對話框案例的呼叫改成經表（`OperationForDialog`），期待值不動。
- 本機：建置警告 0；`ctest -R "audio_editor|voxel_map_editor|gyo_shell"` 7／7。證據 `ctest-tools-step8.log`。
- 突變（範圍 A，以 `6b7d00437` 為基準的新突變與 `find` 在改動檔案上的）：audio 12／12、voxel 10／10 killed；shell 18 條中 16 killed、2 條因 `OperationTable.hpp` 改寫而 `find` 失效（stale），改 `find`（期待值不變）後重跑 2／2 killed。新加 4 條：`sh-integer-of-literal-only`、`sh-object-text-unchecked`、`audio-dialog-save-opens`、`vme-ops-block-number-as-index`；`audio-ops-trim-without-source` 搬到 `Editor.cpp`。證據 `mutations-step8-*.log`。
- `mutations.json` 三份回到原本的縮排（設計審查第 13 項；第 7 步整檔改成 2 格縮排）。

- commit `eee751276`。
- Linux 完整重跑（D184，`container_run.py`，名稱 `shell-eee751276`，`docker --context gyo-linux`，3 段，基點 `85cad7a21`，改動檔案上的全部突變）：61 條，60 killed、survived 0、stale 0、build_failed 1。build_failed 的是 `ei-not-default`（`config/modules.csv` 上 `entity_ids` 那一列；本線改了這個檔案的 `shell` 列，所以被選進來）。它在 `gyo2` 上本來就是 build_failed，已記在批次表〈後續小事〉#462 那一列，本線不處理。摘要在主 checkout `build/evidence/shell-eee751276/summary.txt`；跑完用 `clean` 刪了容器與 volume。
- L1 dispatch run 48937122424（`eee751276`）：macos-arm64、windows-x64 成功；linux-x64 在「Compare compiler warnings with the baseline」失敗，新增警告 5 條，GCC `-Wmissing-field-initializers`：沒有參數的 5 個操作（`audio.export`、`audio.inspect`、`voxel.inspect`、`voxel.undo`、`voxel.redo`）的 `OperationInfo` 沒寫 `.parameters`。本機的 Clang 對指定初始化不報這個警告，所以本機的「警告 0」沒抓到。修法：寫上 `.parameters = {}`（commit `0ef1288be`）。行為不變，突變的 `find` 全部仍只出現一次，所以 Linux 重跑不再跑一次。

- L1 dispatch run 48942005775（`0ef1288be`）：linux-x64、windows-x64、macos-arm64 都成功，CI gate 成功。

## R8：`jsonschema` 對照

- 使用者選 B，在 Docker 裡跑，不裝進 Mac 本機（HANDOFF `v8-arch-gyo2-1212-497-r8-jsonschema-docker`，主會話轉來）。
- 第一次試：在現有的 `gyo-linux-toolchain` 映像裡建 venv 再用 pip 裝，venv 建不起來（映像裡沒有 `ensurepip`）。
- 改法：在用完就刪的容器裡，用 apt 裝 Ubuntu 套件庫的 `python3-jsonschema` 4.10.3。檔案用 tar 從 stdin 送進去，沒有 bind mount，也沒有 volume；`--rm` 刪掉容器，查過沒有殘留。
- 結果：draft 2020-12、draft-07 各 40 案（接受 15、拒收 25）都和 `Call` 一致，結束碼 0。證據在主 checkout `build/evidence/v8-arch-gyo2-shell/r8-jsonschema-linux.log`。
- `check_schema_cases.py` 讀版本號原本用 `jsonschema.__version__`，跑的時候出現棄用警告，改成 `importlib.metadata.version`，改完重跑一次。
- 合併前核准頁的第 4 節照 gyo2 `9aacfaa95` 改成「待開卡清單」，觸發條件寫成 PR 號碼或檔名。
- 跟上 gyo2（merge `3bc46fec2`）後，L1 dispatch run 48947945127：三平台都成功，CI gate 成功。

## 剩下的

- 合併前核准（核准頁三件）。
