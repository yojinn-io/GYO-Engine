<!-- batch: 2026_12_11_gyo2_shell_module -->
# 2026-12-11 命令層 `shell` Module：第 1～4 步（`v8-arch-gyo2-shell`）

Owner：「任務卡」命令層 shell（GYO2 重建主會話 local_cb825af5 開，HANDOFF `v8-arch-gyo2-1211-open-shell-and-sync-diff-cards`）。分支 `claude/gyo2-shell-module`（draft PR #497，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[shell-declaration.zh-Hant.md](../architecture/target/v2/shell-declaration.zh-Hant.md)（修訂 1）。

## 前提

1. 動工：主會話轉來使用者原話「shell Q1 選 A，核准動工」（HANDOFF `v8-arch-gyo2-1211-shell-q1a-start`）。範圍：第 1～4 步（`shell` 本體）現在做；碰工具的第 5～8 步等 #490 合併。宣告第 11 節 12 條卡片判沒有被推翻。
2. 基底：`origin/gyo2` `2a0e82de9`（merge `a16b33530`）。
3. 這一步不碰 `tools/`、`plugins/`；改到的共用檔只有 `config/modules.csv` 一列與 `tests/common/CMakeLists.txt` 一行。

## 做了什麼

- `engine/modules/shell`（`GYO::Shell`，`library_only=yes`、`default=no`，依賴 `json`；公開連結只有 `GYO::Base`）：
  - `ShellFailure.hpp`：`UnknownOperation`、`InvalidArguments`、`WriteFailed`（N25 的 E2 字尾）。
  - `ValueShape.hpp`：六種形的工廠；陣列的 item 用 `shared_ptr<const ValueShape>` 共用。
  - `Operation.hpp`：`Parameter`、`Effect`、`OperationInfo`、`Reply`、`Arguments`（檢查過的參數，誤讀＝assert）。
  - `OperationTable.hpp`：樣板 `OperationTable<Context, E>`。同名取代、保留位置（Bevy `RemoteMethods::insert`，`crates/bevy_remote/src/lib.rs:1388-1394`）；`Call` 外層 `ShellFailure`、內層原樣是處理函式的 `Result`。
  - `Schema.hpp`：`InputSchema` 只用 draft 2020-12 與 draft-07 讀法相同的關鍵字，`additionalProperties:false`。
  - `CommandLine.hpp`：`ArgumentsFromCommandLine`、`Usage`。
  - `src/WholeNumber.cpp`：`Integer` 的檢查照 JSON Schema 的 integer（值是整數、在 int64 內）。
- `tests/common/shell`：doctest 24 案（宣告第 7 節第 1～21 條）；`schema_cases.json` 40 案，C++ 的 `Call` 與本機 Python 腳本共用；`mutations.json` 28 條。
- 文件：Module 頁 [shell.zh-Hant.md](../architecture/target/v2/shell.zh-Hant.md)（DI SH-1～SH-6 草稿）、target/v2 README 兩列、宣告修訂 1。

## 和宣告的差異（宣告第 13 節 R1～R8）

- R1 `Integer` 收 `1.0`、`1e3`：照 JSON Schema 的 integer，否則檢查與 Schema 說的不一樣（SH-2）。CLI 那邊照舊只收整數字面。
- R2、R3 加 `WriteFailed`、`InputSchema` 回 `Result`：`Json::Writer` 碰到非 UTF-8 的文字會失敗，不能吞掉。
- R4 參數本身不是 object 時 detail 寫 `(top)`。
- R5 CLI 的數字用 `Json::Parse` 讀（一份文法）。
- R6 CLI 不檢查必填，交 `Call`（同一件事只在一處判）。
- R7 突變 28 條（宣告估約 22）。
- R8 Python `jsonschema` 對照**還沒跑**：本機沒有這個套件，安裝要使用者同意。

## 驗證

- 本機（Intel macOS，preset `core`）：`gyo_shell_tests` doctest 24 案、438 條全過；clang 警告 0（測試自己的 `ToString` 原本只在 concept 裡用到而被報 `-Wunneeded-internal-declaration`，加一條 `Base::Describe` 的斷言用到它）。
- 突變（D184 範圍 A：新 Module 全是新突變、全跑）：`run_mutations.py --catalog tests/common/shell/mutations.json`，**28／28 killed**，每條只在預期的測試失敗時算 killed。證據：主 checkout `build/evidence/v8-arch-gyo2-shell/mutations-step1-4.log`。
- 本機 `ctest -L cpu -j8`（全部建置後）：293 個中 291 個過，`gyo_shell_tests` 過。沒過的 2 個是 `gyo_os_tests`、`os.wake_fallback` 的逾時（60 s），單獨重跑也一樣，卡在 OS 的案例 “OS wake signal loses no signal sent while the waiter checks its flag”；當時機器負載 45～59（別的會話在跑）。本 PR 沒改 `engine/core`、`engine/modules/os`，`shell` 也不連 OS；Intel Mac 的事照平台優先順序只記錄、不追。證據：`ctest-cpu-step1-4.log`、`ctest-os-rerun-step1-4.log`。
- L1 三平台（`5b25a6cf2`，dispatch run 48749552376）：linux-x64、windows-x64、macos-arm64 全綠，CI gate success。
- Python `jsonschema` 對照（宣告第 7 節第 13 條的本機部分）：**沒跑**（R8）。

## 剩下的

- 第 5～8 步（audio、voxel 的操作表、工具的突變、Linux 完整重跑、設計審查、純淨 Code Review、合併前核准頁）等 #490 合併後做。
- R8 的 `jsonschema` 對照：等使用者定裝不裝。
