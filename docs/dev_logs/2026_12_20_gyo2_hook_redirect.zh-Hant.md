<!-- batch: v8-arch-gyo2-hook-redirect -->
# 2026-12-20 push 關卡把重導向當成 refspec（`v8-arch-gyo2-hook-redirect`）

Owner：「任務卡」harness 調整。分支 `claude/hook-redirect-fix`（從 origin/master `d7c0a3238` 開）。

## 起因

#545 合併後，在本卡的實際會話裡跑 `git push --dry-run origin HEAD:refs/heads/claude/harness-hooks 2>&1 | tail -2` 測 hook。關卡判對了（HEAD 沒有紀錄，只提示），但 `blocks.jsonl` 多了一筆 `unknown`：「2: git rev-parse --verify 2^{tree} failed」。原因是 `shlex` 的 punctuation 模式把 `2>&1` 切成 `2`、`>&`、`1`，`>&` 被當成切段的符號，`2` 留在 push 的 words 裡，變成一個 refspec。`unknown` 不會擋，但會讓機制台帳的數字不準。

## 改了什麼

- `build/ci/local/local_check.py`：`is_redirection`（`>`、`>>`、`<`、`>&`、`&>`、`<&` 這類：含 `<` 或 `>`、只由 `<>&|` 組成）。碰到重導向時不切段，丟掉緊貼在前面的 fd 數字，跳過下一個詞（目標）。
- 測試：`PushDetectionTests` 加 5 種寫法（`2>&1 | tail`、`>/dev/null 2>&1`、`2>errors.txt` 在 refspec 前、`&> log.txt && …`、`< /dev/null`）。
- 突變：`hh-redirection-is-a-refspec`，Mac 本機 17/17 killed。
- 同一 PR 帶 HANDOFF `-1220-hook-reads-launcher-dir`，宣告 3.3、核准頁 1.2 改成「從啟動該會話的 project 目錄讀」（同次實測，推論部分標「未直接證實」）。

## 驗證

- `tests/common/ci` 全過；條款突變 17/17 killed。
- 敵對式檢查與 L1：見 PR。
