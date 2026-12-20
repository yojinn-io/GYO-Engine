<!-- batch: v8-arch-gyo2-hook-redirect -->
# 2026-12-20 push 關卡把重導向當成 refspec（`v8-arch-gyo2-hook-redirect`）

Owner：「任務卡」harness 調整。分支 `claude/hook-redirect-fix`（從 origin/master `d7c0a3238` 開）。

## 起因

#545 合併後，在本卡的實際會話裡跑 `git push --dry-run origin HEAD:refs/heads/claude/harness-hooks 2>&1 | tail -2` 測 hook。關卡判對了（HEAD 沒有紀錄，只提示），但 `blocks.jsonl` 多了一筆 `unknown`：「2: git rev-parse --verify 2^{tree} failed」。原因是 `shlex` 的 punctuation 模式把 `2>&1` 切成 `2`、`>&`、`1`，`>&` 被當成切段的符號，`2` 留在 push 的 words 裡，變成一個 refspec。`unknown` 不會擋，但會讓機制台帳的數字不準。

## 改了什麼

- `build/ci/local/local_check.py`：`is_redirection`（`>`、`>>`、`<`、`>&`、`&>`、`<&` 這類：含 `<` 或 `>`、只由 `<>&|` 組成）。碰到重導向時不切段，跳過下一個詞（目標）。緊貼在符號前的 fd（`2>&1` 的 `2`、`{fd}>log` 的 `{fd}`）在切詞之前、引號外就先拿掉（`without_descriptors`）；隔了空白的數字是真的參數，留著（敵對式檢查抓到第一版會吞掉 `git push origin 123 > /dev/null` 的 `123`）。
- 測試：`PushDetectionTests` 加 5 種寫法（`2>&1 | tail`、`>/dev/null 2>&1`、`2>errors.txt` 在 refspec 前、`&> log.txt && …`、`< /dev/null`）。
- 突變：`hh-redirection-is-a-refspec`，敵對式檢查後加 `hh-descriptor-kept`、`hh-spaced-number-dropped`；Mac 本機 19/19 killed。
- 同一 PR 帶 HANDOFF `-1220-hook-reads-launcher-dir`，宣告 3.3、核准頁 1.2 改成「從啟動該會話的 project 目錄讀」（同次實測，推論部分標「未直接證實」）。

## 驗證

- `tests/common/ci` 全過；條款突變 19/19 killed。
- 敵對式檢查（Opus／high，只給 diff 與 bug 描述）：沒有 blocker。處置：
  - should 1：數字參數被當成 fd 吞掉（`git push origin 123 > /dev/null` 判成 HEAD）。改成切詞前只拿掉緊貼符號的 fd，補測試。
  - should 2：宣告 3.3 標題改了、子項沒改。子項標明「官方文件的說法，與 12-20 實測不符」。
  - should 3：「從主 checkout 開的會話讀主 checkout」沒量過。在宣告、核准頁、HANDOFF 都標「未確認」。
  - note 4：「照常走權限流程」的證據不夠（測的時候是 auto 模式）。改回未確認。
  - note 5：補 `<in`、`(cd a)>log`、`{fd}>log`、引號內的 `2>` 的測試，加兩條突變（fd 不拿掉、隔空白的數字也拿掉）。
  - note 6：突變的 guards 指的條文不存在。在宣告 3.5 補一條重導向的條文。
  - note 7：既有限制，不改，例如引號不成對時退回 split、`2> >(tee e) y` 漏掉 `y`、`&&>` 被黏成一個 token。只提示的狀態下，這些只影響 log。
- L1：見 PR。
