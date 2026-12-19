<!-- batch: v8-arch-gyo2-harness-hooks -->
# 合併前核准頁：L1 前的本機檢查與 hook（`v8-arch-gyo2-harness-hooks`，#545）

宣告：`harness-hooks-declaration.zh-Hant.md`（修訂 3）。規則類 PR：使用者看過第 1 節（F6）三樣並同意、敵對式檢查之後，使用者說「合併」才合。

## 1. F6：給使用者看的三樣

### 1.1 設定的實際 diff：`.claude/settings.json`（新檔）

```json
{
  "hooks": {
    "PreToolUse": [
      {
        "matcher": "Bash",
        "hooks": [
          {"type": "command", "command": "python3 \"${CLAUDE_PROJECT_DIR}/build/ci/local/local_check.py\" gate", "timeout": 60}
        ]
      }
    ],
    "PostToolUse": [
      {
        "matcher": "*",
        "hooks": [
          {"type": "command", "command": "python3 \"${CLAUDE_PROJECT_DIR}/build/ci/local/hint_hook.py\" tool-done", "timeout": 10}
        ]
      }
    ],
    "SessionStart": [
      {
        "matcher": "compact",
        "hooks": [
          {"type": "command", "command": "python3 \"${CLAUDE_PROJECT_DIR}/build/ci/local/hint_hook.py\" session-start", "timeout": 10}
        ]
      }
    ]
  }
}
```

- 三支 hook：push 前的關卡（每次 Bash 呼叫都跑，不是 `git push` 就立刻放行）、時間盒的計時（每次工具呼叫結束時記一個時間戳；沒有登記時間盒就什麼都不做）、壓縮後重新載入（只在壓縮之後）。
- 判定值都在 `build/ci/local/local_check.json`：`gate.blocking`、`mac.blocking` 現在都是 `false`（只提示）。

### 1.2 擋下／放行的測試輸入

```
git push（Bash）
├─ 這個 tree 有通過的紀錄 ───────────────────────── 放行（test_a_push_of_a_passed_tree_is_allowed）
├─ 這個 tree 有紀錄，但 Linux 段降級（主機不可用）── 放行（test_a_degraded_record_opens_the_gate）
├─ 這個 tree 沒有紀錄 ──────────────────────────── 擋（test_a_push_without_a_record_is_blocked）
│    └─ 現在 gate.blocking=false：放行，把「本來會擋的理由」告訴 Claude，log 記 would_block
│       （test_the_hook_not_yet_blocking_lets_the_push_go_tells_claude_and_logs）
├─ 這個 tree 的紀錄是失敗 ──────────────────────── 擋（test_a_failed_record_does_not_open_the_gate）
└─ 只改文件、但這個 tree 自己沒跑過 ─────────────── 擋（test_a_record_of_another_tree_does_not_open_the_gate）
     └─ 文件段每個 tree 都跑；只改文件時 `run` 數秒就完成（建置段豁免或沿用）

不判的指令（直接放行，不寫 log）
├─ git status、ls、gh pr create … ──────────────── test_other_commands_are_not_judged
└─ echo git push、git log --grep push ──────────── PushDetectionTests

判 push 的寫法：git push…、git -C <目錄> push…、cd <目錄> && git push…（PushDetectionTests）
```

- **不經這支 hook 的情形**（主會話 12-20 要求寫明）：
  1. **使用者從終端機 push**：不經 Claude Code，不判。L1 仍是 gate。
  2. **hook 從主 checkout 讀**：桌面版的工作樹會話從主 checkout 的 `.claude/settings.json` 讀 hook（官方文件），靠主會話每次合併後讓主 checkout 跟上 master（HANDOFF `-1220-main-checkout-ff`）。**主 checkout 有未提交的改動或不在 master 時，hook 停在舊版**，直到下一次跟上。
  3. git 別名（例：`git p`）、腳本或 Makefile 裡的 push：不攔（不防誤用）。

### 1.3 Linux 主機的使用規則與 Mac 的負載

- **Linux 主機**（`docker --context gyo-linux`）：本機檢查**不經主會話排程**，自己在主機上起容器。讓位：
  - 容器 `gyo-localcheck-run`，上限 4 CPU／8 GiB；同時只跑一個（同名容器排隊）。
  - 起容器前，主機上 `gyo-` 突變容器（標籤 `gyo.mutation.name`）的 CPU 上限加總，再加 4 超過 16 就排隊；沒設上限的突變容器當成佔滿 16。
  - 排隊合計超過 20 min、主機 10 s 連不上、磁碟刪完仍不夠 → **降級**：記「GCC 類未檢」，放行。
  - 磁碟：每張卡一個 volume `gyo-localcheck-<分支>`；建新的之前要「可用 − 16 GiB − 5 GiB ≥ 總量 30%」，不夠就照 LRU 只刪 `gyo.localcheck` 標籤的 volume（不刪共用的 ccache volume、別人的容器／volume／image、突變的 volume）。現在的磁碟只放得下 1 個，換卡時前一張卡的 volume 會被刪。
  - 程式碼經 `git bundle` 從 stdin 送進容器，不 bind mount。
  - 耗時（12-20 實測，4 CPU／8 GiB）：每張新卡第一次 1898 s（冷建置，image 沒有 ccache），之後改一個檔約 180 s。
- **Mac**：每次 `run` 在卡的工作樹 `build/target/_build/localcheck-mac` 增量建全部目標（`-Wshadow`，`-j 6`）。每張新卡第一次從頭建：12-20 實測 Intel MacBook 1565 s，建置目錄約 5.3 GB／卡（卡做完可刪）；之後只重編改到的檔。
- **現在只提示**：兩邊的首次建置都超過 20 min，hook 與 Mac 段先只提示；各自降到 20 min 以內才改成擋（機制台帳）。

## 2. 突變

- 條款突變：`tests/common/ci/harness_hooks_mutations.json` 10 條，`guards` 指向本宣告；Mac 本機 10/10 killed（`7ec235998`）。
- 改動行的自動產生（Python）：**工具不存在，改動行目前只靠 10 條條款突變守，由 `harness-mutation-select` 補**（主會話 12-20；〈後續小事〉一列，觸發「`harness-mutation-select` 動工時」）。
- C++ 的改動：`PickupTests.cpp`、`SafehouseTests.cpp` 是測試裡的改名；`GPUDevice.cpp` 是參數改名；CMake 是刪行。都沒有會改變行為的可產生突變。
