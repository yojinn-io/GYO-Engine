<!-- batch: 2026_12_08_gyo2_mutation_crlf -->
# 2026-12-08 突變 runner 在 CRLF 檔上套用多行 `find`（`v8-arch-gyo2-mutation-crlf`）

Owner：「任務卡」突變 runner 換行（GYO2 主會話 2026-12-08 開）。分支 `claude/gyo2-mutation-crlf-b270cf`（從 gyo2 `1b191dd5d` 開，開向 `gyo2`）。實作 Opus 5.5／high。

## 前提

1. D3D12 卡（#455）在 Windows 跑突變時，`sdl_mutations.json` 有 8 條判成 stale：git 的 `core.autocrlf` 把檔轉成 CRLF，清單的多行 `find` 是 LF，對不到。改成 CRLF 後各命中 1 處、沒有漂移，是假的結果（`rebuild-batch-plan.zh-Hant.md`〈後續小事〉）。
2. 小宣告 `docs/architecture/target/v2/mutation-crlf-declaration.zh-Hant.md`（`331bdf001`）2026-12-08 使用者核准，連同 (a) `cases` 的檢查、(b) 兩條過時的 find（主會話轉述原話「其他照建議」；HANDOFF `v8-arch-gyo2-approve-mutation-crlf`）。

## 再現

證據都在主 checkout 的 `build/evidence/gyo2-mutation-crlf/`（git 不追蹤）。

- 單元層：先把兩支 runner 的比對原樣抽成 `find_replace.apply`（行為不變），寫 `test_find_replace.py`，7 案裡 4 案失敗（CRLF 的多行 find 0 處、換進去的行、一處算兩次的反例、非 ASCII），LF、混合檔、單行 3 案通過（`red-find-replace.log`）。
- 實際清單：Mac 上把 sdl 8 條的對象檔（5 個檔）轉成 CRLF，用 `origin/gyo2` 的 runner 跑：8/8 stale，和 Windows 一樣（`sdl-crlf.log` 前半）。

## 做了什麼

- **`tests/common/mutation/find_replace.py`（新）**：照 git `convert.c` 的分類，檔「有 CRLF、沒有單獨的 LF」時把 `find`／`replace` 的 `\n` 換成 `\r\n` 再比對與取代（git autocrlf 轉換的反函數，命中數＝blob 上的命中數）；其他檔照原樣。只有被換掉的位元組改變。兩支 runner（`tests/common/mutation/run_mutations.py`、`tests/common/authority_scan/run_mutations.py`）都改呼叫它；stale 的條件（`count != 1`）與原位元組還原不變。
- **(a) `cases` 的每一段要選到測試**：主 runner 在基準之後，照 doctest 的切法（逗號分隔、`\,` 跳脫）切 `cases`，每段用 `<執行檔> -tc=<段> -c` 數；有一段 0 → 這條報 `no_case`、不跑、不算 killed。數不到（輸出沒有計數行）是基準錯誤（exit 2）。
- **(b)**：`pvp-lobby-ui-not-drawn` 的 find 改成 `ClientWorld.cpp` 現在的 units 清單（`"mesh_render", "ui_render", "boot_logo",`）；`pvp-settings-not-saved` 改成「套用」那條路的 `SaveSettingsFile(*file, edited)`，replace 換成回「已存」（`Result<bool, IOError>{true}`）而不寫檔。守的性質與 `guards` 不變。
- **CTest**：`tests/common/mutation/CMakeLists.txt`（新）登記 `mutation.runner`（`-B`，標籤 `cpu`）。
- **runner 自己的突變**：`tests/common/mutation/runner_mutations.json`（新，5 條；不叫 `mutations.json`，免得變成 runner 的預設清單）。

## 測試與突變

本機（Intel Mac，`test` preset，分支 `f3c5277c5`〔merge gyo2 `31e211cf1`〕之後的工作樹；證據 `build/evidence/gyo2-mutation-crlf/`）：

- `test_find_replace.py` 7 案：改前 4 失敗（`red-find-replace.log`），改後 7／7（`green-find-replace.log`）。`test_case_filters.py` 7 案通過。CTest `mutation.runner`、`authority_scan.selftest` 2／2（`ctest-runner.log`）。
- **CRLF 重現（Windows 的 8 條）**：5 個對象檔轉 CRLF，`origin/gyo2` 的 runner 0／8（全 stale）→ 本分支的 runner 8／8 killed；跑完轉回 LF，`git status` 乾淨（`sdl-crlf.log`）。
- **runner 自己的突變**（`runner_mutations.json`）5／5 killed（`runner-mutations.log`）。每條抓的錯：判不出 CRLF、`replace` 沒換成 CRLF、混合檔當 CRLF、`\,` 不當跳脫、選不到測試的段不報。runner 沒有 Design Invariants 條文，數量照 README 第 3 項逐條寫別的突變抓不到的錯。
- **authority_scan 的 runner**（LF、改呼叫 `find_replace`）：18／18 killed。
- **(a)**：66 份清單裡帶 `cases` 的 4144 條、不重複的過濾段 2017 段，每段用 doctest `-c` 數：**0 段選不到測試**（`cases-scan.log`；一次性的掃描腳本，不進 repo）。所以新的 `no_case` 不會讓現有清單報錯。點名的 4 條（`pvp-gw-seat-kept`、`pvp-gw-admission-token-ignored`、`pvp-gw-seat-newer-refused`、`pvp-character-digest-no-movement`）的逗號是刻意的多案清單，每段都選到測試，4／4 killed（`pvp-ab.log`）。
- **(b)**：`pvp-settings-not-saved` killed。`pvp-lobby-ui-not-drawn` 第一次 wrong_failure：只拿掉 `ui_render` 時，`performance_overlay_render`（性能 HUD 那批加的、依賴 `ui_render`）讓編排層在啟動時報 O-E3，到不了 `[pvp-lobby-drawn]`。改成兩個一起拿掉（`what` 寫明）後 killed（`pvp-lobby-rerun.log`）。守的性質不變。
- D184：只跑上面這些。runner 對 LF 檔的行為位元組相同，不做完整重跑。

## 純淨 Code Review（`pure-code-reviewer`，Fable 5.2／high）

範圍只給 5 個 Python 檔。結論：邏輯成立（`case_filters` 與 doctest `parseCommaSepArgs` 逐字元一致、`--count` 不跑測試、CRLF 只動被換的位元組），問題在結構。處理（`20abf5d68`）：

- **改了**：
  - 第 1 項（`cases` 的規則留在 `main()`、沒有測試）：抽成 `mutants_without_case(mutants, count)`，連「`command` 與沒有 `cases` 的不數」一起測；`main()` 只剩一次呼叫。
  - 第 2 項（「剛好一處」由兩個呼叫端各寫一次）：`find_replace.mutate` 擁有這條規則，不是一處就丟 `Stale`（帶次數），兩支 runner 的 stale 訊息因此一致。
  - 第 4 項（catalog 若寫了 `\r\n` 會變 `\r\r\n`）：先正規化成 LF 再轉。
  - 第 5 項：`no_case` 的段用 `repr` 印。
  - 第 9 項：改名不符的測試，補 0 處、2 處、單獨 CR、`find` 本身是 CRLF 的案。
  - 第 3 項的一半：authority_scan 的 runner 改成依路徑載入 `find_replace`，不動 `sys.path`（那個目錄也有 `run_mutations.py`）。
- **沒改**：
  - 第 3 項的另一半（兩支 runner 合成一支）：見下面〈留作後續〉。
  - 第 6 項（`command` 裡自帶 `-tc=` 的突變不受檢查）：本批的承諾只限 `cases`，`command` 是任意命令、runner 不解析。
  - 第 7 項（同一條突變的 `cases` 混了只在某平台編譯的案）：維持嚴格；全清單掃描在 Mac 上 0 段，Windows／Linux 上沒掃。
  - 第 8 項（逾時常數、doctest 的人看的輸出）：計數的逾時取了名；計數行改讀 XML 報告留著，doctest 升級改了這行字時是 exit 2 的明顯失敗，不是悄悄錯。
- 重構後 runner 自己的突變有 2 條改 find（跟著程式），全部的 expect 改成接受 `FAIL` 或 `ERROR`（對不到時現在是丟例外）：5／5 killed（`runner-mutations-after-review.log`）。
- 審查點出、測試已守但沒有另立突變的三個決定：`command` 不數、2 處算 stale、`find` 本身是 CRLF。宣告寫「超過 5 條先停下報」，所以沒加，列在合併前核准資料。
- `main()` 裡「`no_case` 的突變不跑」那兩行沒有單元測試。用一份暫時的探測清單（`pvp-gw-seat-kept` 複製兩份）實跑過：`cases` 寫成含逗號的全名 → `no_case ('world: a seat per user', ' counted per connection' select no test case)`、不跑；逗號寫成 `\,` → killed（`no-case-probe.log`；清單不進 repo）。
- 審查後用最終版 runner（`20abf5d68`）重跑：sdl 8 條在 CRLF 上 8／8 killed、還原後 `git status` 乾淨；object_fps_pvp 的 (a)(b) 6／6 killed；CTest 2／2（`final-rerun.log`）。

## L1（PR #459，`335bfe883`，run 48052029738）

- 第 1 次：macos-arm64、windows-x64 綠；linux-x64 只有 `build.ci` 一項失敗——`test_plugin_removal.py` 的 `test_another_cmake_file_naming_a_removed_plugin_is_refused` 在 `plugin_removal.copy` 的 `git worktree add` 回 128（`git` 的 stderr 被 `capture_output` 收走，log 沒有原因）。同一類別的其他案通過；本批沒動 `build/ci` 與這個測試；本機 Mac 連跑 5 次都過。原因未確認。
- 只重跑失敗的 job：第 2 次 linux-x64 綠，CI gate 綠。
- 新的 `mutation.runner` 在三個平台的 L1 都跑了而且通過（Windows 的 checkout 是 CRLF）。

## 留作後續

- `tests/common/authority_scan/run_mutations.py` 該不該存在：它和主 runner 的差別只剩「跑前清 `__pycache__`、`-I -B`」。主 runner 的 `command` 可以表達 `-I -B`，清 `__pycache__` 不行；要退役它得先決定主 runner 要不要清快取。本批不動。
- `build/ci/common/plugin_removal.py` 的 `git()` 失敗時不帶 stderr：L1 第 1 次的 `git worktree add` 128 看不出原因。偶發的話下次也一樣查不了。
