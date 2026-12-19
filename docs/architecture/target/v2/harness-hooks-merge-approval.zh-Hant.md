<!-- batch: v8-arch-gyo2-harness-hooks -->
# 合併前核准頁：L1 前的本機檢查與 hook（`v8-arch-gyo2-harness-hooks`，#545）

宣告：`harness-hooks-declaration.zh-Hant.md`（修訂 5）。規則類 PR：使用者看過第 1 節（F6）三樣並同意、敵對式檢查之後，使用者說「合併」才合。

## 1. F6：給使用者看的三樣

**使用者同意（附修改）**（2026-12-20，side chat，主會話轉）：

- 「同意，但是「磁碟只放得下一張卡的 volume，換卡時刪掉前一張卡的」可以改了，刪依然刪，但是可以同時多開一些。」
- 「我改了linux 裡面docker的掛載位置，這次應該磁盤沒問題了。」（`docker info` 的 DockerRootDir＝`/mnt/workload/DataLibrary/volumes`，4 個 image 還在）

處置：1.3 的磁碟改了說明。程式本來就照公式算，沒有寫死只留 1 個，所以沒改程式。

### 1.1 設定的實際 diff：`.claude/settings.json`（新檔）

```json
{
  "hooks": {
    "PreToolUse": [
      {
        "matcher": "Bash",
        "hooks": [
          {"type": "command", "command": "f=\"${CLAUDE_PROJECT_DIR}/build/ci/local/local_check.py\"; [ -f \"$f\" ] || exit 0; python3 \"$f\" gate || exit 1", "timeout": 60}
        ]
      }
    ],
    "PostToolUse": [
      {
        "matcher": "*",
        "hooks": [
          {"type": "command", "command": "f=\"${CLAUDE_PROJECT_DIR}/build/ci/local/hint_hook.py\"; [ -f \"$f\" ] || exit 0; python3 \"$f\" tool-done || exit 1", "timeout": 10}
        ]
      }
    ],
    "SessionStart": [
      {
        "matcher": "compact",
        "hooks": [
          {"type": "command", "command": "f=\"${CLAUDE_PROJECT_DIR}/build/ci/local/hint_hook.py\"; [ -f \"$f\" ] || exit 0; python3 \"$f\" session-start || exit 1", "timeout": 10}
        ]
      }
    ]
  }
}
```

- **hook 自己出錯一律放行**（修訂 5）：檔案不在就 exit 0；Python 的任何錯誤轉成 exit 1（Claude Code 只顯示錯誤、不擋）。要擋時用輸出的 `permissionDecision: "deny"`，不用 exit 2。
- 三支 hook：push 前的關卡（每次 Bash 呼叫都跑，不是 `git push` 就立刻放行；實測每次多約 0.1 s）、時間盒的計時（每次工具呼叫結束時記一個時間戳；沒有登記時間盒就什麼都不做）、壓縮後重新載入（只在壓縮之後）。
- 判定值都在 `build/ci/local/local_check.json`：`gate.blocking`、`documents.blocking` 是 `false`（只提示）；`mac.blocking` 修訂 6 改成 `true`（第二張卡的首次建置 848 s，交主會話判）。時間盒的值在 `build/ci/local/hint_hook.json`（修訂 4 分開）。

### 1.2 擋下／放行的測試輸入

```
git push（Bash）：判每個被推的 revision（refspec 的來源；沒寫是 HEAD；--all 是所有本地分支）
├─ 它的 tree 有通過的紀錄 ───────────────────────── 放行（test_a_push_of_a_passed_tree_is_allowed）
├─ 它的 tree 有紀錄，但 Linux 段降級（主機不可用）── 放行（test_a_degraded_record_opens_the_gate）
├─ 它的 tree 沒有紀錄 ──────────────────────────── 擋（test_a_push_without_a_record_is_blocked）
│    └─ 現在 gate.blocking=false：放行，把「本來會擋的理由」告訴 Claude，log 記 would_block
│       （test_the_hook_not_yet_blocking_lets_the_push_go_tells_claude_and_logs）
├─ 推別的分支：看那個分支，不看手上的 HEAD ───────── test_the_pushed_revision_is_judged_not_the_checked_out_one
├─ 它的 tree 的紀錄是失敗 ──────────────────────── 擋（test_a_failed_record_does_not_open_the_gate）
├─ 紀錄是別版 local_check 寫的（schema 不同）────── 擋（test_a_record_of_another_schema_does_not_open_the_gate）
├─ 只改文件、但這個 tree 自己沒跑過 ─────────────── 擋（test_a_record_of_another_tree_does_not_open_the_gate）
│    └─ 文件段每個 tree 都跑；只改文件時 `run` 數秒就完成（建置段豁免或沿用）
├─ 讀不出 tree（revision 不存在等）─────────────── 放行，log 記 unknown（test_an_unknown_revision_is_not_blocked）
└─ 刪分支（--delete、-d、:分支）、--tags ───────── 不判（PushDetectionTests）

不判的指令（直接放行，不寫 log）
├─ git status、ls、gh pr create … ──────────────── test_other_commands_are_not_judged
├─ echo git push、echo 'a; git push x'、git log --grep push ── PushDetectionTests
└─ 引號或 heredoc 裡的「git push」（commit 訊息、PR 本文）── PushDetectionTests

判 push 的寫法（PushDetectionTests）
└─ git push…、git -C <目錄> push…、cd <目錄> && git push…、(cd <目錄> && git push)、FOO=1 git push…、
   if …; then git push、time git push、多行指令的任一行
```

- **現在實際會不會擋**（主會話 12-20 要求寫明）：`gate.blocking` 是 `false`，所以**整個 hook 現在不擋任何 push**。`mac.blocking=true` 只決定「Mac 段失敗時，這個 tree 算不算通過」：
  ```
  Mac 段失敗（mac.blocking=true）
  └─ 這筆紀錄 passed=false（local_check.py 的 build_segments、check）
     ├─ run 結束碼 1，輸出寫明失敗在哪一步
     └─ 這個 tree 沒有通過的紀錄 → git push 時關卡判成「沒有紀錄」
        └─ gate.blocking=false → 照樣放行，把「本來會擋」告訴 Claude，log 記 would_block
  ```
  要等 Linux 段的 ccache 落地（`mutation-cost`）、首次建置降到 20 min 以內、`gate.blocking` 改成 `true`，hook 才會真的擋（機制台帳的 Linux 段那一列）。

- **不經這支 hook 的情形**（主會話 12-20 要求寫明）：
  1. **使用者從終端機 push**：不經 Claude Code，不判。L1 仍是 gate。
  2. **hook 從啟動該會話的 project 目錄讀**（~~從主 checkout 讀~~）：12-20 #545 合併後實測（`v8-arch-gyo2-hook-redirect`，HANDOFF `-1220-hook-reads-launcher-dir`）：本卡（由主會話開的卡，合併前開、沒有重開）跑 `git push --dry-run`，hook 在同一會話就生效，執行的是 `GYO-Engine-rederive`（主會話的工作樹，detached 在 `d7c0a3238`）的 `local_check.py`，不是主 checkout 的。推論 `${CLAUDE_PROJECT_DIR}` 指向開卡會話的目錄：**未直接證實**（Bash 裡讀不到這個變數，是從注入訊息裡的路徑推出來的）。由主會話開的卡讀主會話的工作樹（`GYO-Engine-rederive`，實測），從主 checkout 開的會話讀主 checkout（**未確認**，只是照同一推論；唯一的實測已和官方文件不符）；兩處都靠主會話每次合併後跟上 origin/master（HANDOFF `-1220-main-checkout-ff`、`-1220-hook-reads-launcher-dir`）。**那個目錄有未提交的改動、不在最新的 master，或停在別的分支時，hook 就是那個版本**，直到下一次跟上。
  3. git 別名（例：`git p`）、`bash -c "…"`、`command git push`、腳本或 Makefile 裡的 push：不攔（不防誤用）。

### 1.3 Linux 主機的使用規則與 Mac 的負載

- **Linux 主機**（`docker --context gyo-linux`）：本機檢查**不經主會話排程**，自己在主機上起容器。讓位：
  - 容器 `gyo-localcheck-run`，上限 4 CPU／8 GiB；同時只跑一個：先建固定名稱的容器 `gyo-localcheck-lock` 拿名額（只有一個會成功），拿不到就排隊（修訂 5）。
  - 起容器前，主機上 `gyo-` 突變容器（標籤 `gyo.mutation.name`）的 CPU 上限加總，再加 4 超過 16 就排隊；沒設上限的突變容器當成佔滿 16。
  - 排隊合計超過 20 min、主機 10 s 連不上、磁碟刪完仍不夠 → **降級**：記「GCC 類未檢」，放行。
  - 磁碟：每張卡一個 volume `gyo-localcheck-<分支>`；建新的之前要「可用 − 16 GiB ≥ 總量 30%」，不夠就照 LRU 只刪 `gyo.localcheck` 標籤的 volume（不刪別人的容器／volume／image、突變的 volume；`test_no_room_after_removing_every_check_volume_degrades_and_spares_other_volumes`）。這條公式本來就允許同時留多個卡的 volume，能留幾個看磁碟的可用量。不夠時照 LRU 刪最久沒用的（使用者 12-20：「刪依然刪，但是可以同時多開一些」）。12-20 使用者把 Docker 的資料目錄移到 `/mnt/workload/DataLibrary/volumes`，新資料目錄可用 1T 多（使用者口述，12-20：「夠大現在還有1T多」；沒有 df 輸出、總量未給）。不另設保留張數的上限：公式加 LRU 會自然收斂，再加上限是重複的機制（主會話 12-20）。可用與總量是在容器裡把該卡的 named volume 掛到 `/probe` 再 `df`（不 bind mount），量的是放 volume 的那個檔案系統，資料目錄搬家後照樣對。
  - 程式碼經 `git bundle` 從 stdin 送進容器，不 bind mount。
  - 檢查結束、跑超過 3 h、或 `run` 被中止（SIGTERM）時，`docker kill` 自己的容器並刪掉名額容器，不留在主機上（修訂 5）。名額容器留了超過 3 h 20 min（被 kill -9 等），下一次檢查當成殘留刪掉。
  - image 第一次建（Dockerfile 改了才會）沒有 CPU 上限；舊的 image 不清（和突變共用，交 `harness-mutation-cost`）。
  - 耗時（12-20 實測，4 CPU／8 GiB）：每張新卡第一次 1898 s（冷建置，image 沒有 ccache），之後改一個檔約 180 s。
- **Mac 段與 Linux 段同時跑**（不同機器），新卡第一次 `run` 的牆鐘時間是兩者取大。
- **Mac 的 ccache**（宣告修訂 6）：使用者 12-20 回答「要讓 harness 卡從 github.com/ccache/ccache 的 v4.14.4 release 下載 ccache-4.14.4-darwin.tar.gz（約 2.2 MB），驗過簽章後放到 ~/Code/Runtime/Builder/ccache-4.14.4/ 嗎？」時，原話是「A 下載官方預先編好的版本（建議）」。在那之前也說過「裝 ccache」。
  - 先試的 `brew install ccache`：這台 Intel Mac（macOS 26.7）沒有預先編好的 bottle，brew 開始從原始碼編 `llvm@22`（吃滿 16 核，預計好幾小時），所以停掉了，沒有裝上任何東西。
  - 來源：`gh release download v4.14.4 --repo ccache/ccache`，下載了 `ccache-4.14.4-darwin.tar.gz`（2249858 bytes，sha256 `de1429cbcd37d761c5b01153aa99f6f7df7b9a6796d0bd6661bea72782954c72`）和 `.minisig`，放在隔離的空目錄，沒有在裡面執行任何東西。
  - 驗證：公鑰取自 ccache 官網 `ccache.dev/download.html` 與 `ccache.dev/minisign.pub`（`RWQX7yXbBedVfI4PNx6FLdFXu9GHUFsr28s4BVGxm4BeybtnX3P06saF`，key id 7C55E705DB25EF17）。本機沒有 minisign，改用 OpenSSL 3.6.5 的 Ed25519，照 minisign 的格式驗兩段：檔案的 BLAKE2b-512 簽章（`ED`）、trusted comment 的全域簽章。結果都是「Signature Verified Successfully」。反向測試：改壞一個 byte 的檔案驗證失敗。腳本在 `build/evidence/v8-arch-gyo2-harness-hooks/ccache/`。
  - 安裝：解壓到 `~/Code/Runtime/Builder/ccache-4.14.4/`（universal binary）。不改 PATH 與 shell 設定，路徑寫在 `local_check.json` 的 `mac.compiler_cache.program`。快取目錄與上限照預設（`~/Library/Caches/ccache`，5 GiB）。
  - 接法：configure 時設 `CMAKE_{C,CXX,OBJC,OBJCXX}_COMPILER_LAUNCHER`（和 CI 的 sccache 同一組語言），環境設 `CCACHE_BASEDIR`＝工作樹根目錄、`CCACHE_NOHASHDIR=true`（RelWithDebInfo 有 `-g`，不設的話建置目錄不同就打不中）。路徑上沒有 ccache 時照常建置。
  - 量測（同一 commit `20580d584`，兩個新的暫時工作樹，只跑 Mac 段）：第一張卡（快取空）1589 s，第二張卡 **848 s**，命中 86.6%，SDL3-static 的 PCH 有 225 次無法快取。量完已刪掉兩個工作樹與建置目錄。
  - 第二張卡在 20 min 以內，所以 `mac.blocking` 改成 `true`（交主會話判）。快取空的第一張卡仍要約 26 min。
- **Mac**：每次 `run` 在卡的工作樹 `build/target/_build/localcheck-mac` 增量建全部目標（`-Wshadow`，`-j 6`）。每張新卡第一次從頭建：12-20 實測 Intel MacBook 1565 s，建置目錄約 5.3 GB／卡（卡做完可刪）；之後只重編改到的檔。
- **只提示或擋**：Linux 段（hook）的首次建置仍超過 20 min，只提示；Mac 段裝了 ccache 後第二張卡 848 s，修訂 6 改成擋（主會話判）。各自的條件在機制台帳。

## 2. 突變

- 條款突變：`tests/common/ci/harness_hooks_mutations.json` 16 條（修訂 4 後：加「判 HEAD 不判被推的」「中止或逾時不收容器」「沒登記也計時」，「LRU 刪共用 ccache」換成「LRU 刪到別的標籤」；修訂 5 後：加「只提示時仍擋」「兩個檢查共用名額」「刪分支被當成 push」），`guards` 指向本宣告；Mac 本機 16/16 killed。
- 改動行的自動產生（Python）：**工具不存在，改動行目前只靠 16 條條款突變守，由 `harness-mutation-select` 補**（主會話 12-20；〈後續小事〉一列，觸發「`harness-mutation-select` 動工時」）。
- C++ 的改動：`PickupTests.cpp`、`SafehouseTests.cpp` 是測試裡的改名；`GPUDevice.cpp` 是參數改名；CMake 是刪行。都沒有會改變行為的可產生突變。

## 3. 審查

設計審查（Plan，Opus／high，唯讀）與純淨 Code Review（pure-code-reviewer，Opus／high；工具類，不是機制級，所以不用 Fable）並行，都在 head `31268d999`。兩份都沒有 blocker。原文摘要在主 checkout 的 `build/evidence/v8-arch-gyo2-harness-hooks/review/`。處置（宣告修訂 4，第 3.4 節）：

```
審查發現
├─ 改了
│  ├─ 關卡判 HEAD 不判被推的 revision；命令列手寫切分 ──── 純淨 1 → 判 refspec 來源，照引號切分
│  ├─ Linux 段逾時拋例外、留孤兒容器 ─────────────────── 純淨 2 → kill 後轉成「無判定」
│  ├─ ccache volume 建了沒掛 ───────────────────────── 純淨 3、設計 5 → 不建，磁碟公式拿掉 5 GiB
│  ├─ docs-only 規則兩份 ───────────────────────────── 設計 1 → ci_scope.docs_only
│  ├─ Linux preset 和編譯器重抄、路徑寫死 ────────────── 設計 2、純淨 13 → 從 TOOLCHAINS 與 CMakePresets 讀
│  ├─ Mac 段用腳本所在處的警告閘；gate 訊息用相對路徑 ──── 設計 3 → 用被檢查的 tree 的；印絕對路徑；紀錄加 schema
│  ├─ 兩段依序跑 ───────────────────────────────────── 設計 4 → 並行
│  ├─ 文件段的「只提示」靠程式 ─────────────────────── 設計 6、純淨 14 → documents.blocking；「事項」進資料
│  ├─ 測試沒守「只刪自己標籤的 volume」「沒登記不計時」── 設計 7 → 假 docker 照 filter；加測試與突變
│  ├─ gate 寫 log 沒保護；讀不出 tree 就擋 ─────────────── 純淨 7、設計 11 → 包起來；unknown 放行
│  ├─ hint 與 local_check 重複、共用設定檔 ─────────────── 純淨 8、設計 12 → support.py、hint_hook.json
│  ├─ 時間盒時間戳無限增長、start 靜默覆蓋 ─────────────── 純淨 15、16 → 只存兩個數；記 replaced
│  ├─ 測試依賴設定值、讀真的 HANDOFF、Linux／Mac 段沒測 ─── 純淨 6、17、18 → 測試自帶值與檔案，補測
│  ├─ 雙重否定、結果列兩次、建置失敗仍跑警告閘 ──────────── 純淨 9、11、12、設計 13 → 改
│  ├─ HEAD＝base 時 bundle 失敗 ────────────────────── 純淨 10 → 沒改動就豁免
│  └─ detached HEAD 共用 volume、input 遮蔽 builtin、Shell 名不符 ── 純淨 19 → 用 commit 命名；改名 Runner
├─ 不改（理由）
│  ├─ 改用 git 的 pre-push ────────────────────────── 純淨 1 的建議：宣告 3.3 已比過（每個 clone 要安裝、忘了就不生效）；refspec 解析補上了差距
│  ├─ 拆成四個模組、設定改注入 ─────────────────────── 純淨 5：約 600 行、四段各自是一組函式；Host 已可注入，其他段的測試用 patch.dict 只改單一鍵。等 blocking 打開、行為要變時再拆
│  ├─ container_script 改成固定檔案＋環境變數 ─────────── 純淨 13 的後半：腳本要跟著 bundle 進容器，固定檔案會是主 checkout 版、和被檢查的 tree 錯位；值已全部 shlex.quote
│  └─ 主會話自己 push 也經 gate ──────────────────────── 設計 14：照 gate 走即可（主會話的 tree 也跑 run）；現在只提示
└─ 交出去
   └─ image tag 與 container_run 是兩處約定 ─────────── 設計 9、純淨 4 → 〈後續小事〉「harness-mutation-cost 動工時」收進 build/ci/common/（本批照宣告第 8 節不改 container_run；hash 改成同樣讀 bytes）
```

- 改完：`tests/common/ci` 全過（`test_local_check.py` 42、`test_hint_hook.py` 9）；條款突變 13/13 killed（修訂 5 後見第 4 節）。
- ~~未確認（不變）：桌面版從主 checkout 讀 hook；只回 `additionalContext` 時照常走權限流程。主 checkout 跟上後在實際會話測。~~ 12-20 合併後實測：hook 從啟動該會話的 project 目錄讀（見 1.2 第 2 點）；只提示時注入文字照常出現、工具呼叫照常執行，`blocks.jsonl` 記 `would_block=true`。**「照常走權限流程」仍未確認**：測的時候會話在 auto 模式，沒跳出權限確認也可能是 auto 模式直接放行，分不出來。

## 4. 敵對式檢查

Opus／high，general-purpose，唯讀；只給宣告、PR diff、使用者原話（head `52d9d4c55`）。判「不能照現狀合併」。處置（宣告修訂 5，第 3.5 節）：

```
敵對式檢查
├─ 改了
│  ├─ blocker 1：Python 自己的 exit 2 擋下每個 Bash ── settings 先看檔案、非 0 轉成 1；擋改用 permissionDecision
│  ├─ should 2：多行指令、heredoc 裡的 git push 被當成 push ── 只在引號外的換行切開，跳過 heredoc 本文
│  ├─ should 3：兩個 run 同時拿到主機、留下沒標籤的 volume ── 固定名稱的名額容器
│  ├─ should 4：--delete、--tags 判錯 ─────────────────── 不判
│  ├─ should 5：前景跑 run 會被砍、容器留在主機 ───────── 訊息寫背景跑；SIGTERM 也收容器與名額
│  ├─ note 6：Mac 段例外讓整個 run 沒有判定 ───────────── 記成 Mac 段失敗（setup）
│  ├─ note 7：宣告與核准頁對不上 ─────────────────────── 宣告第 3、9 節、本頁開頭對齊
│  ├─ note 9：壞掉的紀錄行、消失的 cwd、讀到一半的時間盒檔 ── 跳過或不報錯；時間盒檔整個寫完才換上
│  └─ note 10：if/then、time、括號後的 cd；「只提示時不回 2」沒有突變 ── 判得到；加突變
├─ 使用者定
│  └─ note 8：機制台帳用了表格 ── 使用者定：只管對話，文件照舊（12-20 side chat 原話「只管對話，文件照舊」）
└─ 不改
   └─ note 10：docker build 沒設 CPU 上限 ── 只在 Dockerfile 改了才建；buildkit 不吃 --cpu-quota。寫進 1.3
```

- 第 0 步：檢查者核對過 CMP0135 與三處改名，沒有行為變化。
- 改完：`tests/common/ci` 全過（`test_local_check.py` 49、`test_hint_hook.py` 11）；條款突變 16/16 killed。
