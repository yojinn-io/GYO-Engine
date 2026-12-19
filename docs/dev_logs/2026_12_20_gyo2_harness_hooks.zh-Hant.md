<!-- batch: v8-arch-gyo2-harness-hooks -->
# 2026-12-20 L1 前的本機檢查與 hook（`v8-arch-gyo2-harness-hooks`）

Owner：「任務卡」harness 調整（GYO2 主會話開）。分支 `claude/harness-hooks`，PR #545。宣告 `docs/architecture/target/v2/harness-hooks-declaration.zh-Hant.md`（修訂 3），核准頁 `harness-hooks-merge-approval.zh-Hant.md`。

## 做了什麼

- **第 0 步**（`017d5d079`、`9d7abaa2e`）：
  - 拿掉 6 處 `DOWNLOAD_EXTRACT_TIMESTAMP TRUE`。
  - `-Wshadow` 修 3 處：`PickupTests.cpp:812`、`SafehouseTests.cpp:512`，以及第 1 步量到的 `GPUDevice.cpp:2358`。
- **SDL 對照 2 重做**（Linux 主機 8 CPU）：
  - `014d4fea4`＋修正從頭建：1000 s 成功。
  - 增量建到 `8e1e9271e`＋修正：790 s 成功（12-19 修正前，這一步失敗）。
  - wayland 標頭重新產生，`WL_FIXES_ACK_GLOBAL_REMOVE_SINCE_VERSION` 在；容器裡的修正和 commit 的 diff 相同。
  - 證據：`build/evidence/v8-arch-gyo2-harness-hooks/control2/`。
- **第 1 步量測**：
  - Linux：用 `local_check.py` 的 Linux 段，4 CPU／8 GiB 端到端跑。冷建置＋警告閘＋全 `ctest -L cpu` 1898 s；改一個 `.cpp` 的增量 180 s；347 個 cpu 測試兩次都全過。
  - Mac（Intel MacBook）：全部目標 `-Wshadow` 從頭建 1565 s，`-Wshadow` 只剩 1 條。
  - 兩邊的首次建置都超過 20 min，hook 與 Mac 段先只提示（宣告第 6.1 節）。
- **hook 本體**（`build/ci/local/`）：
  - `local_check.py`：`run` 跑三段（文件段、Mac 段、Linux 段），結果以 tree hash 記在主 checkout 的 `build/evidence/local-check/`；`gate` 是 PreToolUse 的 hook。
  - `hint_hook.py`：壓縮後重新載入；時間盒用 hook 自己的時間戳計時。
  - 判定值放在 `local_check.json`；設定檔是 `.claude/settings.json`。
- **機制台帳**：`harness-mechanism-ledger.zh-Hant.md`，6 列。HANDOFF 加了 `-1220-mechanism-ledger`、`-1220-main-checkout-ff` 兩列。〈後續小事〉兩列。

## 實作中改的（宣告修訂 1～3，主會話判）

- **hook 從主 checkout 讀**：官方文件寫明，桌面版的工作樹會話從主 checkout 讀 settings 與 hooks。宣告原本寫「跟著分支走」，不成立。改成主會話每次合併後，讓主 checkout fast-forward 跟上 master。
- **時間盒不解析會話紀錄**：會話紀錄的格式是內部的，改用 hook 自己的時間戳。
- **Mac 段、hook 先只提示**：首次建置超過 20 min。「只提示」的做法是放行、把理由注入給 Claude（`additionalContext`，不給 `permissionDecision`）、寫 log。

## 驗證

- `tests/common/ci`：整套通過（`build.ci`），新加的 `test_local_check.py` 28 個、`test_hint_hook.py` 5 個（審查後 42、9）。
- 條款突變：`tests/common/ci/harness_hooks_mutations.json`，Mac 本機 10/10 killed（審查後 13/13，見下）。
- **沒做的**：宣告第 9 節說要在改動行自動產生 Python 突變，這件沒做。repo 沒有 Python 的自動產生工具（對照組 `gen.py` 只處理 C++），改動行目前只靠 10 條條款突變守住。Python 的自動產生交 `harness-mutation-select`（已轉主會話）。
- **未確認**：
  - 桌面版從主 checkout 讀 hook 這點，還沒實測。
  - 只回 `additionalContext`、不給 decision 時，會不會照常走權限流程。
  - 兩點都等主 checkout 跟上後，在實際會話測。
- L1：
  - 第一次（run 50521750508，head `090007022`）：linux-x64、macos-arm64 過；windows-x64 的 `build.ci` 失敗。
  - 原因：`test_local_check.py` 的 36 個測試，都在收尾時刪不掉暫存 repo（git 的物件檔是唯讀，Windows 不讓刪）。
  - 修法：從源頭修共用的 `build/workspace.py`。`TemporaryDirectory.cleanup` 遇到唯讀檔就先改成可寫再刪；`test_ci_scope.py`、`test_plugin_removal.py` 原本各自做同樣的事。
  - Mac 上唯讀檔本來就刪得掉，所以本機重現不了；是否修好，看下一次 L1。

## 審查

- 設計審查（Plan，Opus／high）與純淨 Code Review（pure-code-reviewer，Opus／high；工具類，不用 Fable）並行，都沒有 blocker。處置寫在核准頁第 3 節、宣告修訂 4（第 3.4 節）。
- 最重要的兩條：
  - 關卡原本判的是 HEAD，不是被推的 revision。改成判 refspec 的來源，命令列照引號切分。
  - Linux 段逾時會在主機上留下同名容器。改成先 kill 再回報。
- 其他：docs-only 的判斷收成 `ci_scope.docs_only`；Linux 的 preset 與編譯器改從資料讀；Mac、Linux 兩段改成並行；`documents.blocking` 進資料；拿掉沒用到的 ccache volume；拆出 `support.py`、`hint_hook.json`；時間盒只存兩個數。
- 改完：`tests/common/ci` 全過（42＋9），條款突變 13/13 killed。
- 不改的 4 條與理由在核准頁第 3 節；image tag 的共用交 `harness-mutation-cost`（〈後續小事〉）。
- 敵對式檢查（Opus／high，只給宣告、PR diff、使用者原話）判「不能照現狀合併」：
  - blocker：Python 自己的 exit 2（找不到檔、argparse 用法錯）會被 PreToolUse 當成擋下，主 checkout 不在 master 時連 `ls` 都會被擋。改成 settings 先看檔案在不在、非 0 一律轉成 1，要擋時用 `permissionDecision: "deny"`。
  - should：commit 訊息與 heredoc 裡的 `git push` 被當成 push；兩個 run 同時拿到主機；`--delete`、`--tags` 判錯；前景跑 `run` 會被砍。都在本 PR 修（宣告修訂 5）。
  - 機制台帳用了表格，交主會話問使用者。
  - 改完 `tests/common/ci` 全過，條款突變 16/16 killed。

## Mac 的 ccache（修訂 6）

- 使用者：「裝 ccache」，接著選「A 下載官方預先編好的版本（建議）」。
- 經過：
  - `brew install ccache` 在這台 Intel Mac（macOS 26.7）沒有 bottle，開始從原始碼編 `llvm@22`，所以停掉，沒有裝上。
  - 改從官方 release 下載 4.14.4 的 macOS 版。用 OpenSSL 的 Ed25519 照 minisign 格式驗了簽章（官網公鑰），改壞 1 byte 的反向測試會失敗。
  - 解壓到 `~/Code/Runtime/Builder/ccache-4.14.4/`。
- 量測（兩個新的暫時工作樹，同一 commit）：
  - 第一張卡（快取空）1589 s。
  - 第二張卡 848 s，命中 86.6%。
  - SDL3-static 的 PCH 有 225 次無法快取。
- 第二張卡在 20 min 以內，`mac.blocking` 改成 true，交主會話判。
- L1 第三輪（run 50525136482，head `fce7e3ff3`）三個平台都過，Windows 的暫存資料夾修正有效。
