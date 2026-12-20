<!-- batch: v8-arch-gyo2-harness-hooks -->
# 事前宣告：L1 前的本機檢查與 hook（`v8-arch-gyo2-harness-hooks`）

2026-12-20，「任務卡」harness 調整。**修訂 1（12-20，主會話核准後、實作中）**：第 3.3、4、10、13 節（hook 從主 checkout 讀；時間盒改用 hook 自己的時間戳）。**修訂 2（12-20）**：第 3.2 節 Mac 段先只提示（第 6 節的量測）。**修訂 3（12-20）**：hook 先只提示（第 6 節 Linux 量測，停止條件 2）。**修訂 4（12-20）**：設計審查與純淨 Code Review 後的修正（第 3.4 節）。**修訂 5（12-20）**：敵對式檢查後的修正（第 3.5 節）。**修訂 6（12-20）**：Mac 的 ccache（使用者「裝 ccache」「A 下載官方預先編好的版本（建議）」；第 3.2 節、核准頁 1.3）。方案：`harness-adjustment-proposal.zh-Hant.md`（#528，下稱「方案」）第 10.2 節第 2 點、第 10.5 節。主會話 12-20 開工指示：第 1 步是量測、填時間盒；第 0 步與 hook 本體是實作、不填；用 Linux 主機前先問主會話排程；規則類 PR，合併前給使用者看 F6 三樣並先跑一次敵對式檢查，使用者說「合併」才合。

## 0. 用例子講（只是例子，不是理由）

卡片改完 `PvpWorld.cpp` 推上去，L1 跑了 4 小時，在 windows-x64 被 C4456（區域變數遮蔽）擋下，或在 linux-x64 被 GCC 的 `-Wmissing-field-initializers` 擋下。10.1 量到這種「警告閘」佔 L1 失敗的 9／22。這兩類在推之前本機都抓得到（Mac clang 加 `-Wshadow` 4／4、Linux GCC＋警告閘 5／5，方案 10.2）。本批做兩件事：一支 `local_check.py run` 在推之前跑這些檢查並記下「這個 tree 通過了」；一支 hook 在 `git push` 時只看這筆紀錄，沒有就擋。

## 1. 前提表

| 前提 | 誰定 | 掛在上面的決定 |
|---|---|---|
| 本機檢查兩類都涵蓋：Mac clang `-Wshadow`（MSVC 類）＋Linux GCC＋`warning_gate.py`（GCC 類），另跑全 `ctest -L cpu` | 主會話 12-19（方案 10.2） | 第 3 節的兩段 |
| hook 只確認紀錄、不在 push 時跑檢查；不自動改寫指令 | 主會話 12-19（方案 10.2） | 第 3.3 節 |
| 主機不可用時降級（連不上、排隊 >20 min、磁碟不足），Mac 段不降級 | 主會話 12-19、使用者 12-19 回覆 1 | 第 3.2 節 |
| 本機檢查不經主會話排程，讓位靠固定預留 4 CPU／8 GiB；seed 上限落地前，`gyo-` 突變容器 CPU 上限加總＋4 >16 就排隊 | 主會話 12-19、12-20（B7） | 第 3.2 節、F6 |
| 去留看效果不看擋下次數，三個數交主會話判，不自動拿掉 | 主會話 12-19 | 第 5 節機制台帳 |
| 文件段在 `resident-trim`、`handoff-split`、`process-doc` 合併前只提示 | 主會話 12-19（方案 10.5） | 第 3.1 節 |
| 提示 hook（壓縮後重新載入、時間盒）不擋工具；時間盒只算實際工作時間 | 使用者 12-19 同意、12-20 確認 A | 第 4 節 |
| 規則或機制的退役條件集中記在一份「機制台帳」 | 使用者 12-20 在本卡（「可以，寫進宣告並轉給主會話」） | 第 5 節 |
| 只加 `-Wshadow`，不加 `-Wshadow-all`；對全部目標加旗標不在本批 | 主會話 12-19 | 第 2 節、第 7 節 |

## 2. 第 0 步：先修源頭（hook 之前，同一個 PR）

1. **拿掉 6 處 `DOWNLOAD_EXTRACT_TIMESTAMP TRUE`**：`plugins/sdl/CMakeLists.txt:46`；`plugins/sdl_gpu/shader_tool/cmake/Dependencies.cmake:31、42、56、66、85`。不改寫成 FALSE（CMP0135 在 `cmake_minimum_required(VERSION 3.30)` 下是 NEW，預設就是 false；方案 10.2）。
2. **兩處 structured binding 的 `-Wshadow`**：`tests/object_fps_pvp/world/PickupTests.cpp:812`（內層的 `[rounds, capacity]` 遮蔽外層同名）、`tests/object_fps_pvp/world/SafehouseTests.cpp:512`（lambda 內的 `[peer, player]` 遮蔽外層的 `peer`）。只改名，不改判定。
3. **驗收**：在 Linux 主機重做 SDL 對照 2（`014d4fea4` 從頭建 → 套上第 0 步 → 增量到 `8e1e9271e`＋第 0 步）要成功。仍失敗就停下回報，不改 hook 去繞。Mac 單建 `object_fps_pvp` 的測試目標加 `-Wshadow` 不再報這兩處。

## 3. 本機檢查（`build/ci/local/local_check.py`）

```
卡片改完、要推之前
  └─ python3 <主 checkout>/build/ci/local/local_check.py run（在背景跑；修訂 5：還沒跟上 master 的卡的工作樹裡沒有這個檔）
       ├─ 文件段（每個 tree，數秒）→ 現在只提示
       ├─ 這個 tree 和某個有建置段紀錄的 tree 只差文件？ → 沿用，不建
       ├─ L1 會 skip 的 tree？（呼叫 ci_scope.py 的判斷）→ 建置段豁免
       ├─ Mac 段：工作樹自己的 -Wshadow 建置目錄增量建 → warning_gate.py check
       └─ Linux 段：主機上 gyo-localcheck-run（4 CPU／8 GiB）
            ├─ 主機連不上（10 s）／排隊 >20 min／磁碟刪完仍不夠 → 記「GCC 類未檢（原因）」
            └─ git bundle 經 stdin → volume 裡增量建 → warning_gate.py check → 全 ctest -L cpu
  └─ 兩段都過（或 Linux 段降級）→ 記一筆紀錄（key＝tree hash）
git push（Claude Code 的 Bash）
  └─ PreToolUse hook：被推的每個 revision 的 tree 有紀錄？ 有 → 放行；沒有 → 擋下並說明，寫 log（修訂 4、5）
```

### 3.1 文件段

- 內容：HANDOFF 現況 ≤40 行、AGENTS 本身 ≤60 行、AGENTS 連同 @ 匯入的檔總位元組 ≤ `resident_bytes`（18655＝`resident-trim` 做完後的實測 16959 × 1.1 進位；~~AGENTS ≤60 行（含 @ 匯入）~~，12-20 `resident-trim` 修正：#545 把方案 10.9 的兩條併成一條）、新加的批次文件第一行有批次標記（方案 10.9）、〈後續小事〉的「什麼時候做」欄不空（方案 10.5）。
- ~~現在一律只提示（寫進輸出與 log），不影響紀錄。~~三批都合併後改成擋，由那時的批次改一個常數，不在本批預留開關以外的機制。**12-21 `harness-process-doc`（P7）改成擋**：`documents.blocking` true，文件段有 finding 的 tree 算「不通過」；`gate.blocking` 仍是 false，push 照樣放行並提示。

### 3.2 建置段

- **範圍判斷**：呼叫 `build/ci/common/ci_scope.py` 的既有函式（`diff_paths`、`is_documentation`），不在 hook 裡另寫一套（主會話 12-19）。基準是 `origin/master` 與 HEAD 的 merge-base。
- **Mac 段**：工作樹自己的建置目錄 `build/target/_build/localcheck-mac`（加 `-DCMAKE_CXX_FLAGS=-Wshadow`，其餘照 `test` preset），全部目標增量建（ninja 只重編受影響的檔）、`-j 6`，log 交 `warning_gate.py check --platform macos-arm64`。方案原寫「用 §2.1 的 CMake 解析只建涉及的目標」，那個解析在 `mutation-select` 才做；增量建本身只重編受影響的檔，差別只在第一次建置，第 1 步一起量。`-Wshadow` 多出的既有警告怎麼判照第 1 步的結果（第 6 節）。**修訂 2（主會話 12-20）**：Mac 段先只提示、不擋。第 1 步量到全部目標從頭建 1565 s（Intel MacBook），建置目錄在各卡的工作樹、不能跨工作樹共用、Mac 沒有 ccache，所以每張新卡第一次 push 都要從頭建一次；首次建置降到 20 min 以內才改成擋（機制台帳）。Mac 的 ccache 屬本批範圍，使用者同意後在本批做並重量第二張卡的首次建置（**修訂 6**：官方 release 4.14.4，驗過簽章；第二張卡 848 s，`mac.blocking` 改成 true，交主會話判；細節在核准頁 1.3）；`FETCHCONTENT_BASE_DIR` 共用先不做（多張卡同時 configure 是否衝突未查證）。
- **Linux 段**：
  - 容器 `gyo-localcheck-run`、標籤 `gyo.localcheck=<分支>`、`--cpus 4 --memory 8g`；同名容器在跑就 `docker wait` 排隊。
  - 起容器前：主機上 `gyo-` 開頭的突變容器 CPU 上限加總＋4 >16 → 排隊（seed 上限落地前的暫行，主會話 12-20 B7）。排隊合計 >20 min → 降級。
  - volume：每張卡一個 `gyo-localcheck-<分支>`；~~共用 ccache volume `gyo-localcheck-ccache`（`CCACHE_MAXSIZE=5G`）~~（修訂 4：不建，image 沒有 ccache，`mutation-cost` 落地時再加）。建新 volume 前「可用 − 16 GiB ≥ 總量 30%」，不夠就照 LRU 只刪標籤 `gyo.localcheck` 的 volume；刪完仍不夠 → 降級。不刪別人的容器、volume、image，也不刪突變的 volume。
  - 程式進容器：不 bind mount；`git bundle` 經 stdin，在 volume 裡的 clone fetch 後 checkout。
  - image：用 L1 Linux 的同一份 Dockerfile（~~`ci-linux` preset~~ 修訂 4：`test` preset＋`product_registry.TOOLCHAINS["linux-x64"]` 的 cc／cxx，g++-14）。`container_run.py` 不改（突變三批會改它）；本批自己寫最少的 docker 呼叫，和 `container_run` 的重複等 `mutation-cost` 時判要不要收（第 8 節）。
  - 連線：`docker --context gyo-linux` 的第一個呼叫 10 s 沒回應就算連不上（should 16）。
- **紀錄**：主 checkout 的 `build/evidence/local-check/`（git 不追蹤，各工作樹共用）：`records.jsonl`（tree hash、兩段結果、降級原因、耗時）、`blocks.jsonl`（hook 擋下與誤擋的申報）、`degrades.jsonl`。里程碑的三個數從這裡數。

### 3.3 hook：放 Claude Code，不放 git

- **位置**：repo 的 `.claude/settings.json`，`PreToolUse`、matcher `Bash`，指令裡有 `git … push` 才判。
- **Claude Code 的 hook 從啟動該會話的 project 目錄讀**（~~從主 checkout 讀~~；12-20 #545 合併後實測（`v8-arch-gyo2-hook-redirect`，HANDOFF `-1220-hook-reads-launcher-dir`）：本卡（由主會話開的卡，合併前開、沒有重開）跑 `git push --dry-run`，hook 在同一會話就生效，執行的是 `GYO-Engine-rederive`（主會話的工作樹，detached 在 `d7c0a3238`）的 `local_check.py`，不是主 checkout 的。推論 `${CLAUDE_PROJECT_DIR}` 指向開卡會話的目錄：**未直接證實**（Bash 裡讀不到這個變數，是從注入訊息裡的路徑推出來的）。由主會話開的卡讀主會話的工作樹（實測），從主 checkout 開的會話讀主 checkout（**未確認**，只是照同一推論）；兩處都靠主會話在合併後跟上 origin/master）（12-20 修訂 1；實作第一步照官方文件核對時發現，主會話判）：
  - **以下兩點是官方文件的說法，與 12-20 實測不符**（實測只有一個樣本：由主會話開的卡讀的是主會話的工作樹）：官方文件：桌面版 App 的工作樹會話從**主 checkout 的根目錄**讀 settings 與 hooks，`${CLAUDE_PROJECT_DIR}` 也指向那裡（code.claude.com/docs/en/worktrees.md、settings.md）。卡片都是桌面版的工作樹會話，所以生效與否看主 checkout，和卡的分支無關；hook 執行的 `local_check.py` 也是主 checkout 那一份。hook 收到的 `cwd` 是卡的工作樹，檢查對象與 tree hash 不受影響。
  - 原本寫的「設定跟著分支走、工作樹一跟上 master 就生效」不成立。
  - 主會話每次合併任何 PR 之後，對主 checkout 做 `git -C <主 checkout> merge --ff-only origin/master`；條件是主 checkout 在 master 上、沒有未提交的改動，不符合就跳過並記下，不 stash、不切分支。不分 PR 有沒有改到 hook，每次都做（主會話 12-20，HANDOFF `-1220-main-checkout-ff`）。
  - 代價：讀 hook 的那個目錄（實測：開卡會話的工作樹；主 checkout 開的會話讀主 checkout，**未確認**）有未提交的改動、不在最新的 master 時，hook 就是那個版本，直到下一次跟上。
- **為什麼不用 git 的 pre-push**：pre-commit、husky、lefthook 這類成熟方案都靠每個 clone 各自安裝（`pre-commit install`、`core.hooksPath`），忘了裝就默默不生效，正是 decision-record 4.2 說的「寫成原則就常沒觸發」。Claude Code 的 hook 不用安裝，但要主 checkout 跟上（上一點）；跟上這一步由主會話在合併步驟裡固定做，不靠記得。代價：使用者自己在終端機 push 不經這支 hook（使用者很少 push；L1 仍是 gate）。
- **只判紀錄**：讀 HEAD 的 tree hash，查 `records.jsonl`。每個 tree 都要有自己的紀錄，因為文件段每個 tree 都跑（12-20 修訂 1：建置段的豁免與沿用在 `run` 裡做，只改文件時 `run` 數秒就完成）。擋下時說明要跑什麼指令；不自動跑、不改寫指令。
- **不防誤用**：別名、腳本裡的 push 不另外攔（no-guards-against-misuse）；只守流程照做時的正常寫法。~~`git -C x push`~~（修訂 4：`-C`、`cd`、環境變數前綴照解析，第 3.4 節）
- **生效範圍**：主 checkout 跟上含本批的 master 後，所有卡同時生效（12-20 修訂 1）。合併時已在做的卡，照它已核准的宣告做完（方案第 2 節「生效時間」）；hook 一跟上就會擋，這些卡要先跑一次 `run`。

### 3.4 修訂 4（12-20，設計審查與純淨 Code Review 後；本卡判，主會話事後知會）

兩份審查都沒有 blocker。照下面改，判斷的理由寫在核准頁第 3 節：

- **判被推的 revision，不判 HEAD**：關卡從每個 `git push` 取出 refspec 的來源（沒寫就是 HEAD；`--all` 是所有本地分支），逐一查 `<revision>^{tree}` 的紀錄。命令列改成照引號切分（`shlex` 的 punctuation 模式），`FOO=1 git push`、`(cd x && git push)` 判得到，`echo 'a; git push x'` 不再誤判。讀不出 tree 的 revision 不擋，記 `unknown`（和 hook 本身失敗時放行一致）。
- **docs-only 的判斷只有一份**：`ci_scope.docs_only(paths)`，L1 的範圍判斷與本機檢查都呼叫它。
- **Linux 段**：preset、編譯器、建置目錄都從資料讀（`local_check.json` 的 `linux.preset`、`TOOLCHAINS`、`CMakePresets.json` 的 `binaryDir`）。不用 `ci-linux`：它只多開打包（`GYO_ENABLE_PACKAGING=ON`），和警告、測試無關；突變的容器也用 `test`，兩邊建出的東西一樣。逾時會 `docker kill` 同名容器，不留孤兒。容器裡抓不到原始碼（`git clone`／`fetch` 失敗）歸成降級 `network`。
- **Mac 段**：用被檢查的 tree 自己的 `warning_gate.py` 與基準（和 L1、Linux 段一樣），建置失敗就不跑警告閘；`--parallel` 取代 `-- -jN`。
- **Mac 段與 Linux 段並行**（不同機器）：新卡第一次 `run` 從約 1 h（1565 s＋1898 s）變成兩者取大。`mac.blocking` 為 true 時也不再「Mac 失敗就跳過 Linux」。
- **文件段的開關進資料**：`local_check.json` 的 `documents.blocking`（現在 false），三批合併後改這個值，不改程式。
- **紀錄**：加 `schema`，關卡只認同一個 schema 寫的紀錄；沿用只看同分支最近 50 筆。
- **hint 的設定獨立成 `hint_hook.json`**；兩支共用的「主 checkout 的 evidence 目錄」「時間戳」「Markdown 小節」收進 `build/ci/local/support.py`。時間盒只存 `worked` 與 `last` 兩個數，不再無限累積時間戳；`timebox start` 蓋掉進行中的時間盒時記一筆 `replaced`。
- **測試**：Linux 段的通過、失敗步驟、抓不到原始碼、逾時收尾，Mac 段的警告閘與失敗順序，測試不再依賴 `local_check.json` 的值、不再讀真的 HANDOFF。

### 3.5 修訂 5（12-20，敵對式檢查後；本卡判，主會話事後知會）

敵對式檢查（Opus／high，只給宣告、PR diff、使用者原話）判「不能照現狀合併」：blocker 1、should 4。全部在本 PR 修：

- **（blocker）Python 自己的 exit 2 會擋下每個 Bash 呼叫**：`python3` 找不到檔、argparse 用法錯都是 exit 2，PreToolUse 把 exit 2 當成擋下。主 checkout 不在 master、或以後搬走 `local_check.py` 時，連 `ls` 都會被擋。改成：
  - settings 的指令先看檔案在不在，不在就放行；Python 的任何非 0 一律轉成 1（不擋的錯誤）。
  - 真的要擋時（`gate.blocking` 為 true）用輸出的 `permissionDecision: "deny"`＋exit 0，不靠 exit 2。
- **多行指令與 heredoc**：只在引號外的換行切開，heredoc 的本文跳過。`git commit -m "…\ngit push origin master …"` 不再被當成 push（會汙染機制台帳的「誤擋」數）。
- **兩個 run 同時看到主機空著**：用固定名稱的容器 `gyo-localcheck-lock` 當名額（`docker create` 同名只有一個會成功），拿到名額才建 volume、跑檢查；結束時（含逾時、被中止）收掉容器並放開名額。名額的容器超過 `run_seconds + queue_seconds` 還在，當成被殺掉的檢查留下的，刪掉再拿。
- **重導向**（12-20 `v8-arch-gyo2-hook-redirect` 追加）：`>`、`>>`、`<`、`>&`、`&>` 這類不切段，跳過它的目標；緊貼在符號前的 fd（`2>&1` 的 `2`、`{fd}>` 的 `{fd}`）不是 refspec，隔了空白的數字（`git push origin 2 >log`）是。
- **`--delete`、`-d`、`--tags`** 不判 revision；`if …; then git push`、`time git push` 判得到；`(cd sub && …); git push` 括號結束後回到原目錄。
- **在前景跑 `run` 會被砍**：擋下的訊息寫明在背景跑、用主 checkout 的絕對路徑。`run` 收到 SIGTERM 時照樣收掉主機上的容器與名額（Linux 段改在主執行緒跑，Mac 段在背景執行緒）。
- **Mac 段的例外**（例如 cmake 不在 PATH）記成 Mac 段失敗（`setup`），不讓整個 `run` 沒有判定。
- **韌性**：`records.jsonl` 有壞掉的行就跳過；`hint_hook` 的 cwd 不存在、stdin 不是 JSON、時間盒檔讀到一半都不報錯；時間盒檔整個寫完才換上（並行的工具呼叫）。

## 4. 提示 hook（不擋，`build/ci/local/hint_hook.py`）

1. **壓縮後重新載入**：`SessionStart`、matcher `compact`，注入 HANDOFF「現況」與流程文件的路徑（`process-doc` 落地前指向批次表）。
2. **時間盒提示**：
   - 只在登記了時間盒時計時：卡片照宣告或 brief 的「時間盒」欄位執行 `hint_hook.py timebox start --label <名> --hours <估時>`，結束時 `stop`。
   - `PostToolUse` 時 hook 自己記一個時間戳，實際工作時間＝相鄰時間戳的間隔中不超過 5 min 的加總；超過的當成等待（等使用者、等 L1、等 Linux 主機；使用者 12-20 確認 A）。在前景跑超過 5 min 的工具呼叫也算等待。12-20 修訂 1：官方文件（sessions.md）寫明會話紀錄的格式是內部的、每版可能改，不解析它（主會話同意）。5 min 記在機制台帳，里程碑時再看要不要調。
   - 超過估時 1.5 倍後，每次工具呼叫後注入「已超過時間盒，停下回報」，寫 log。
   - ~~先驗證：會話紀錄算得出實際工作時間嗎？~~（修訂 1：改用 hook 自己的時間戳，不需要解析會話紀錄）
   - 退役條件照方案 10.5，記進機制台帳（第 5 節）。

## 5. 機制台帳（新，`docs/architecture/target/v2/harness-mechanism-ledger.zh-Hant.md`）

使用者 12-20 問「台帳要如何處理？就是個規則退役條件的記錄那種」，本卡建議、使用者同意。現況：退役條件散在方案各節（時間盒 10.5、本機檢查 hook 10.2），其他規則沒有退役條件，加了就沒有出口。

- **一列五樣**：名稱 → 為什麼加（事故或 PR）→ 量什麼（可以數的數字、從哪裡算）→ 退役條件（或寫明「不自動退役，交誰判」）→ 上次里程碑的數字。
- **進**：新加會擋或會提示的規則、hook、關卡，同一個 PR 加一列。
- **出**：每次里程碑逐列清點，結果只能是「留（寫數字）」「提退役（主會話寫進報告，使用者定）」「改條件（寫理由）」。退役的列不刪，標「已退役＋commit」。
- **本批寫的列**：本機檢查 hook（三個數，不自動退役）、文件段（擋下次數；三批合併後改成擋）、壓縮後重新載入（不自動退役，主會話判）、時間盒提示（方案 10.5 的退役條件）。
- **不在本批**：里程碑清點的流程、文件段檢查「新規則有沒有台帳列」、既有規則補列（下次碰到時補），歸 `harness-process-doc`，轉主會話排。

## 6. 第 1 步：量測（時間盒：2～3 h）

- Linux 主機、`--cpus 4 --memory 8g`：(a) 從頭建（ccache 已有內容）＋全 `ctest -L cpu`；(b) 增量建（改一個 `.cpp`）＋全 `ctest -L cpu`。機器時間約 1 h。
- Mac：全部目標開 `-Wshadow` 從頭建一次，數既有警告與第一次建置的耗時。**重負載，開跑前取得使用者同意**。
- 判定：
  - (a) 超過 20 min → hook 先「只提示、不擋」上線，數字交主會話（主會話 12-20）。
  - Mac `-Wshadow` 既有警告少（≤10 處）→ 併進第 0 步修；多 → 不修，改給 `warning_gate.py` 加 macOS 的 `-Wshadow` 基準（方案 10.2）。門檻 10 是本卡定的，理由：第 0 步的估時只容得下約 10 處的改名。
  - 若 image 沒有 ccache：照樣量、在結果註明，裝 ccache 留給 `mutation-cost`。

### 6.1 量測結果與處置（12-20，修訂 2、3）

- **Linux**（4 CPU／8 GiB，用 `local_check.py` 的 Linux 段端到端，證據 `build/evidence/v8-arch-gyo2-harness-hooks/measure/`）：(a) 新 volume 冷建置（image 沒有 ccache）＋警告閘＋全 `ctest -L cpu` 1898 s；(b) 改一個 `.cpp` 的增量 180 s。347 個 cpu 測試兩次都全過，警告閘都過。量測當時主機磁碟只放得下 1 個卡的 volume，所以每張新卡的第一次 push 都是 (a)。12-20 使用者把 Docker 的資料目錄移到新磁碟（`/mnt/workload/DataLibrary/volumes`），公式不變，可同時留多個 volume；新資料目錄可用 1T 多（使用者口述，核准頁 1.3）。
- **Mac**（Intel MacBook，全部目標 `-Wshadow` 從頭建，`-j 6`）：1565 s（configure 207 s）。`-Wshadow` 全專案只剩 1 條（`GPUDevice.cpp:2358`），≤10 → 併進第 0 步修（`9d7abaa2e`）。建置目錄在各卡工作樹、不能跨工作樹共用、Mac 沒有 ccache，每張新卡第一次 push 都要從頭建。
- **處置（主會話 12-20）**：(a) 超過 20 min → 停止條件 2：hook 先只提示。做法選 B：沒有紀錄時放行，同時把提示注入給 Claude，並寫一筆 log（`blocks.jsonl` 的 `would_block`）；注入的寫法照官方文件核對（12-20，hooks.md）：`PreToolUse` 輸出 `hookSpecificOutput.additionalContext`、不給 `permissionDecision`，文字會和工具結果一起給 Claude；沒有 decision 時走一般的權限流程，這點文件只對「exit 0 沒有輸出」明寫，只有 `additionalContext` 的情形沒有明寫——**未確認**，F6 前在實際會話測一次（主 checkout 跟上後）。開關是 `local_check.json` 的 `gate.blocking`。Mac 段、Linux 段各自「首次建置降到 20 min 以內才改成擋」，記在機制台帳。
- **後續**：Linux 的 ccache 留在 `harness-mutation-cost`（改 image 會影響突變容器，本批停止條件 4）；那批落地後重量一次每張新卡的首次建置，再判要不要改成擋。Mac 的 ccache 等使用者回覆，同意就在本批做並重量第二張卡的首次建置。

## 7. 〈後續小事〉裡碰到本批範圍的

- 「編譯警告旗標在 132 個檔逐一複製」（批次表，觸發欄「搬 master 後，和 #528 的警告對齊同一批」）：**本批不做**。理由：方案 10.5 寫明對全部目標加旗標和收成共用函式是另一批；本批 Mac 段用 cache 變數加 `-Wshadow`，不動 132 個檔。那一列的觸發欄請主會話改成指向 `harness-hooks` 合併（#本批 PR）之後。
- 其他列（SDL component 死碼等）不在本批範圍。

## 8. 和並行的卡

- `harness-dead-refs`（主會話另開）：改 AGENTS、`agents/`、文件參照；本批不碰這些。本批若要動 AGENTS 或 `agents/`，先告訴主會話。
- 突變三批改 `container_run.py`：本批不改它；本批 Linux 段的 docker 呼叫和它重複的部分，`mutation-cost` 時判要不要收成共用。

## 9. 測試與突變

- `tests/common/ci/test_local_check.py`、`test_hint_hook.py`（跑在既有的 `build.ci` CTest）：
  - 該擋／不該擋的輸入表（F6 第 2 樣）：沒紀錄的 tree push → 擋；有紀錄 → 放行；~~只差文件 → 放行；L1 會 skip 的 tree → 放行~~（修訂 1 起每個 tree 都要自己的紀錄，只改文件時 `run` 數秒；這兩種在 `run` 裡沿用或豁免建置段）；降級紀錄 → 放行；不是 push 的指令（`git status`、`echo git push` 以外的一般指令）→ 不判。
  - 降級：連線逾時、排隊逾時、磁碟不足各自記對原因；Mac 段失敗不降級。
  - 讓位：`gyo-` 容器 CPU 加總的排隊判斷、LRU 只刪 `gyo.localcheck` 標籤的 volume。
  - 提示 hook：沒登記不計時；超過 1.5 倍才注入；等待的區間不計入。
  - docker、git、時鐘都經注入的介面，測試不碰真的主機。
- 突變（`-1217-mutation-principle` 與方案 10.8）：~~本批新檔的改動行自動產生（Python，Mac 本機跑，輕）~~（工具不存在，交 `harness-mutation-select`，核准頁第 2 節）；條款突變另寫在 `tests/common/ci/` 的清單，`guards` 指向本宣告，至少守：沒紀錄放行、文件段變成擋、~~Mac 段失敗也降級~~（修訂 2 後 Mac 段只提示，改守「Linux 段失敗要擋」）、LRU 刪到別的標籤、等待區間被計入。修訂 4 後是 13 條（核准頁第 2 節）。C++ 兩個測試檔只是改名，CMake 是刪行，都沒有可產生的突變。

## 10. 分批、模型與檔位、估時、停止

上段（流程與驗收關卡；全部 CI 建置設定）。不用小模型。

```
harness-hooks
├─ 第 0 步  實作  Opus／high  2～3 h（SDL 對照 2 要 Linux 主機約 30 min，先問主會話排程）
├─ 第 1 步  量測  Opus／high  2～3 h（時間盒；Linux 約 1 h、Mac 重負載要同意）
├─ hook 本體 實作 Opus／high  12～18 h（本機檢查 8～12、提示 3～5、F6 材料 1）
├─ 機制台帳 文件  Opus／medium  1 h
├─ 設計審查（批次表固定一步）   Opus／high，唯讀
├─ 純淨 Code Review            Opus／high（工具，非機制級，pure-review-fable-only-for-mechanism）
└─ 敵對式檢查（規則類，問「合併」前）Opus／high，脈絡分開：只給本宣告、PR diff、使用者原話
合計 17～25 h
```

- 檢證者：實作者自己（Opus／high）跑第 9 節的測試輸入表與第 0 步的對照 2；本批不改既有判定，不需要改判定的檢證。
- **停止條件**：
  1. 對照 2 在第 0 步之後仍失敗 → 停，回報。
  2. 第 1 步 (a) 超過 20 min → 不停批，hook 改只提示，數字交主會話。
  3. ~~會話紀錄算不出實際工作時間 → 停~~（修訂 1：不解析會話紀錄）。
  4. 要動 AGENTS、`agents/`、`.github/workflows/`、`container_run.py` → 停，先告訴主會話。
  5. 任一步超過估時 1.5 倍 → 停，回報。
  6. Mac 重負載、Linux 主機使用 → 事先問（使用者／主會話），不自己開。
- **完成條件（F6）**：合併前給使用者看三樣，同意才定案：`.claude/settings.json` 的實際 diff；擋下／放行的測試輸入表（含兩列：使用者從終端機 push 不經 hook；hook 從主 checkout 讀，靠主會話合併後讓主 checkout 跟上 master，主 checkout 有未提交的改動時 hook 停在舊版）；Linux 主機的使用規則與 Mac 的負載（第 3.2 節）。之後跑敵對式檢查，使用者說「合併」才合。dev_log 同一變更。

## 11. 要使用者決定的事

- 第 1 步的 Mac 重負載量測（全部目標 `-Wshadow` 從頭建，約 40 min～1 h，Mac 會變慢）：開跑前問。
- 其餘照方案已定的做；hook 位置（Claude Code）本卡判，理由在第 3.3 節。

## 12. 待開卡清單

- 無。機制台帳的清點流程歸 `harness-process-doc`（既有批次，不另開卡）。

## 13. 未查、未確認

- ~~Claude Code hook 的輸入輸出：本卡依記憶寫~~ → 12-20 照官方文件核對（hooks.md）：`PreToolUse` 以 exit 2＋stderr 擋下，stderr 當成拒絕理由給 Claude；`SessionStart` 的 `compact` 在自動與手動壓縮後都觸發，`additionalContext` 注入；`PostToolUse` 的 `additionalContext` 注入、不擋。主 checkout 的讀法見第 3.3 節；桌面版實際從主 checkout 讀這點，F6 前實測。
- L1 Linux 的 image 有沒有 ccache。
- 4 CPU 下的建置耗時、Mac 全部目標 `-Wshadow` 的既有警告數（第 1 步量）。
