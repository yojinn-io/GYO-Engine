<!-- batch: 2026_12_09_gyo2_gw_mut_filewatch -->
# 2026-12-09 gateway 三條突變的缺口與 `os.file_watch` 的偶發失敗（`v8-arch-gyo2-gw-mut-filewatch`）

Owner：「任務卡」gateway 突變＋file_watch（GYO2 主會話 2026-12-09 開）。分支 `claude/gyo2-gw-mut-filewatch-4a561a`（從 gyo2 `29ae9e4b8` 開，開向 `gyo2`，PR #470）。實作 Opus 5.5／high。

## 前提

1. 〈後續小事〉兩件（`rebuild-batch-plan.zh-Hant.md` 第 142、144 行）：I4-move 卡（#450）在基點 `99ef8dca5` 的完整重跑裡有 3 條 gateway／大廳突變沒殺掉；`os.file_watch` 讓 gyo2 L1 偶發失敗（run 48144220737）。
2. 使用者 2026-12-09 在 side chat 選「A：兩件合成一張小卡現在開」（HANDOFF `v8-arch-gyo2-1209-gateway-mutations-file-watch-card`）。卡片指示：只動測試與突變清單，寫完宣告直接動工。
3. 小宣告：`docs/architecture/target/v2/gw-mut-filewatch-declaration.zh-Hant.md`。

## 再現

證據都在主 checkout 的 `build/evidence/v8-arch-gyo2-gw-mut-filewatch/`（git 不追蹤；`summary.txt` 是總表）。Linux 部分在 docker context `gyo-linux` 的容器裡跑（映像 `gyo-linux-toolchain:l1-20261203-go124`，gcc-14，`ci-linux` preset 關掉 packaging，不 bind mount，原始碼用 `git archive` 放進去）。

- **file_watch**：
  - CI log（`ci-48144220737-linux-x64-attempt1.log`）：`FileWatchTests.cpp:298` `CHECK( 1 == 2 )`，測試 5.13 秒（結尾的 5 秒等待跑滿）。`CAPTURE(OS::ToString(backend))` 印成 `1`，看不出是哪個 backend（〈後續小事〉寫的「Polling」未確認）。
  - 自然發生：舊判定的整個執行檔 400 次（8 份並行）**0 次失敗，沒重現**。
  - 前提的探針（`join_probe.cpp`）：`std::thread::join` 回來後立刻看，tid 還列在 `/proc/self/task` 的有 1166／20000、958／20000 次。
  - 故障注入（只在容器的副本）：在 `before` 之前插 `std::thread([] {}).join();`。舊判定：只跑這一案 500 次失敗 9 次（結尾 `CHECK( 1 == 2 )`，和 CI 同樣；開著時 `CHECK( 2 == 3 )`），整個執行檔 400 次失敗 6 次。
- **gateway**：舊的 `ReplaceTests.cpp` 跑 `pvp-gw-kick-old-removes-player`：survived（`mut-red.log`）。

## 做了什麼

- **`tests/common/os/FileWatchTests.cpp`**「closing a watch ends its thread」：不再數整個程序的執行緒，改記開 watch 前 `/proc/self/task` 的 tid 集合，只數不在裡面的 tid。開著時恰好 1 個，關掉後等到 0 個（5 秒上限照舊）。開之前就在、之後才消失的執行緒（前一案已 join 的 watch）不再影響。改判定五點在宣告第 4 節。
- **`tests/object_fps_pvp/world/ReplaceTests.cpp`**「a user's newer connection…」：Match 與兩個 Client 改用 `HoldContent(0.0)`（不保留空座）。舊連線的結束若把被接管的角色放進空座，角色在那一幀就離開，`PlayersOf == 1` 失敗。檢查與幀數不變。
- **`games/object_fps_pvp/docs/mutations.json`**：`pvp-gw-kick-same-endpoint-respawns` 的 `expect` 加 `the user has 2 players`（真正殺它的那一句，`ReplaceTests.cpp:116`）。
- `pvp-lobby-ui-not-drawn` 不改：find 已在 #459（`e9256b762`）改好，`99ef8dca5` 沒有這個提交。

## 測試與突變

- **file_watch（Linux 容器）**：新判定＋同樣的注入，只跑這一案 500 次 **0 失敗**；新判定、不注入的整個執行檔 400 次 **0 失敗**。
  - 途中一個坑：`docker cp` 保留原檔的 mtime，ninja 沒重編，第一次標成「新判定」的那份其實是注入版的舊判定（就是上面的「整個執行檔 400 次失敗 6 次」）；`touch` 後重建才是新判定。
- **突變（D184，Linux 容器，`run_mutations.py`）**：5／5 killed（`mut-green.log`）：`pvp-lobby-ui-not-drawn`、`pvp-gw-kick-same-endpoint-respawns`、`pvp-gw-kick-old-removes-player`，加上改到的這一案也殺的 `pvp-gw-kick-not-closed`、`pvp-gw-kick-no-handover`。手動套 kick-old：tick 93「seat vacated」，`ReplaceTests.cpp:78` `CHECK( 0 == 1 )`（the user has 0 players）（`kick-old-manual.log`）。file_watch 這一案不是任何突變的殺手。
- **本機（Intel Mac，`test` preset）**：`ctest -L "cpu|shader"` 304／304 通過（`mac-ctest-cpu-shader.log`）。macOS 上 file_watch 這一案不編譯（`__linux__` 限定），Linux 的結果看容器與 L1。

## 審查

- **設計審查**（general-purpose，Opus 5.5／high）：沒有 blocker。
  - should：初版用 `HoldContent(0.25)` 再多跑幾幀，要靠「舊連線在前 90 幀內就結束」這個沒被判定守住的前提 → **採納建議改成 `HoldContent(0.0)`**，刪掉多跑的幀（Peer 消失與 `PeerDisconnected` 在同一幀，結尾的 `Peers == 1` 就保證那一幀已過）。
  - should：D184 漏了同一案殺的 `pvp-gw-kick-not-closed`、`pvp-gw-kick-no-handover` → 採納，一起跑。
  - nit：宣告第 4 節欄位放錯、`:293` 放寬面補一句、結尾等待迴圈補註解、行號標明基點 → 全部採納。
- **純淨 Code Review**（`pure-code-reviewer`，以 model 參數指定 Opus 5.5／high；prompt 只給 `29ae9e4b8..5b90b3cb2`）：沒有 bug。
  - 1（保留期起點沒釘住）、3（寫死 64）：改成保留期 0 後兩條都不存在。
  - 2（直接斷言 `SeatedPlayers::vacant`，或拆成獨立案）：不採。從外面看的是「角色還在、仍由新連線控制」，不綁內部狀態；這一案守的「接管」本來就包含「舊連線的結束不動到角色」。
  - 4（記下 watch 的 tid，等它從 `/proc` 消失）：不採。集合差同時抓到「關掉時另外留下執行緒」，和原本整體數一樣嚴；這個執行檔裡只有 watch 開執行緒。
  - 5（5 秒改用同檔的 `kWait`）、6（`expect` 綁數字 2）：既有寫法，不在本批。

## 結果

- L1（draft，手動 dispatch）：run 48285096753，head `641f19f08`，linux-x64／windows-x64／macos-arm64 三平台 success。linux-x64 的 `os.file_watch` Passed（0.18 秒）、`object_fps_pvp.world` Passed。
- 合併前 fetch 過 `origin/gyo2`：仍是 `29ae9e4b8`，不需要 merge。
- 後續（不在本批）：`CAPTURE(OS::ToString(...))` 在 doctest log 印成 `1`（file_watch 各案、`world_asset`、`image` 都這樣寫），失敗時看不出參數；〈後續小事〉第 312 行的 `pvp-loading-ignores-waiting` 照舊留著。
