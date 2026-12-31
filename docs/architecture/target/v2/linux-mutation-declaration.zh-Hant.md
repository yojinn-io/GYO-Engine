<!-- batch: old-architecture-target-v2 -->
# 事前宣告：在 Linux 主機的 docker 容器裡跑突變的完整重跑（`v8-arch-gyo2-linux-mutation`）

更新：2026-12-09。Owner：架構（GYO2 主會話開的任務卡）。**狀態：使用者 2026-12-09 動工前核准（原話「照建議，A，先把工具做完」：範圍 A、跑完 `clean`；主機還沒好，先做工具）。工具做完；2026-12-09 在 Linux 主機跑完 #462（551 條，K＝3，2 h 59 m，有效；分類：這次改動造成的 2、基點就有的 3），等合併前核准**。
來源：HANDOFF `v8-arch-gyo2-1209-462-full-mutation`（使用者「1 選 B」：停掉 #462 在本機的完整重跑，等 Linux；之後「開 Linux 突變卡」）。第一個使用者：動畫 Profile 線 PR #462（head `cd0a22b5d`）。

## 0. 根據、分段、時間估計

- 程式：`origin/gyo2` `1a48982a8`；#462 head `cd0a22b5d`，merge-base `24ebf2027`。
- **分段：上段**。這支工具決定「合併前的完整重跑」跑哪些突變、怎麼數、怎麼把沒殺的分類，等於定 D184 合併關卡的範圍；判斷不了是不是只算工具，照 navigator「判斷不了」歸上段。
  實作者：本卡（Opus／high）。審查：`pure-code-reviewer`（Opus／high；工具類，照 12-09 的試行分工用 Opus，報告寫明）。檢證者：本卡（照實作者）。
- **時間估計（卡片的工作，不含無人看管的執行）**：8 小時——工具 3、單元測試與工具自己的突變 1.5、映像與種子建置 1（主機上跑，大部分是等）、少數幾條的量測 0.5、分類重跑的整理 0.5、文件與 dev_log 0.5、審查與 L1 1。超過 1.5 倍（12 小時）或單一問題超過 2 小時就停下回報。
- **連線**：Linux 主機 192.168.3.20 在 2026-12-09 05:2x port 22 拒絕連線。本宣告不需要連線；第 7 節以後要連線的步驟，等使用者說主機好了再做，連不上就停下回報，不繞路。

## 1. 先用例子講

#462 要合併。照 D184，合併前要把「PR 線改動檔案上的既有突變」完整跑一次。

- 現在：在卡片的工作樹裡跑 `run_mutations.py`，幾百條一條一條來，每條約 50 秒，跑的期間不能改原始碼（runner 直接改檔），還搶別張卡的 CPU；Mac 一睡著就停。
- 做完：在本機下一個命令，給它 sha 和範圍。工具在 Linux 主機的 docker 裡 clone 那個 sha、建置一次，把建置好的整棵樹複製成 N 份，N 個容器各跑一段；跑完把每段的 log、計數、head sha 收回本機主 checkout 的 `build/evidence/<名稱>/`。本機的工作樹、Mac 睡不睡，都不影響它。沒殺的，工具再在同一個環境裡用基點重跑一次，逐條分成「這次改動造成的」和「基點就有的」。

## 2. 怎麼跑

### 2.1 只經 `docker --context gyo-linux`

- 不 bind mount（只用 named volume）、不 `--privileged`、不用 host 的 network／pid、不掛 `docker.sock`、不加 capability、不直接 SSH。
- 原始碼：容器裡 `git clone https://github.com/yojinn-io/GYO-Engine.git`（public，不需要憑證）再 `git checkout <sha>`。不帶本機工作樹。有 `.git`，所以呼叫 `git rev-parse` 的測試照常（#384 用 `git archive` 時 `build.ci` 因此失敗）。
- 本機的工具腳本與選取清單經 stdin 寫進 volume（不 `docker cp` 本機路徑、不掛載）。
- 結果取回：`docker cp <容器>:/work/out -` 的 tar 串流，在本機解開到 `build/evidence/<名稱>/`。

### 2.2 映像：沿用 `build/ci/linux-toolchain/Dockerfile`

repo 已有照 L1 linux-x64 做的 Dockerfile（`eb0184781`，CI 不用它）。對照 gyo2 L1 run 48144220737（2026-12-08，job 147795840873）的 log：

| 項目 | L1 linux-x64 | Dockerfile | 一致 |
|---|---|---|---|
| 基底 | 託管 `ubuntu-24.04`（image 20261129.29.1） | `ubuntu:24.04@sha256:2198e4c6…` | 同一版 Ubuntu；託管映像另有很多工具，突變用不到 |
| gcc／g++ | 14.2.0-4ubuntu2~24.04.1 | 同版本釘住 | 是 |
| ninja | 1.11.1-2 | 同版本釘住 | 是 |
| cmake | 3.31.6 | 3.31.6 | 是 |
| Python | 3.12.3（`/usr/bin/python3.12`） | apt 的 python3（24.04 是 3.12.3） | 是（建好後印版本確認） |
| Go | 1.24.13（`go-version-file` 讀 `go 1.24`） | **1.23.12** | **否**——改成 1.24.13 |
| Mesa（Lavapipe） | 25.2.8-0ubuntu0.24.04.5 | apt 不釘版本，建映像當時的版本 | 大致（只影響 gpu 測試，本批範圍用不到） |
| 編譯快取 | sccache | 無 | 不影響結果 |
| preset | `ci-linux`（`test`＋`GYO_ENABLE_PACKAGING=ON`、gcc-14） | 工具用 `test`（`CC/CXX=gcc-14` 由映像的 ENV 給） | 建置目錄照任務要求是 `build/target/_build/test`；packaging 與突變無關 |

- 改 Dockerfile：`GO_VERSION` 1.23.12 → 1.24.13，註解的版本來源改成上面這個 run。#462 範圍有 46 條 `go -C games/object_fps_pvp test …` 的突變，`go.mod` 要 1.24（#384 當時靠 `GOTOOLCHAIN=auto` 在容器裡下載，不可重現）。容器裡設 `GOTOOLCHAIN=local`，不下載。
- 映像標籤用 Dockerfile 內容的雜湊（`gyo-linux-toolchain:df-<前 12 碼>`），主機上沒有才 `docker build`（Dockerfile 經 stdin，沒有 build context，不送本機檔案）。主機上既有的 `l1-20261112`、`l1-20261203-go124` 不動。

### 2.3 建置與 runner

- 建置在 `/work/src/build/target/_build/test`（`cmake --preset test`、`cmake --build --preset test`，全部建一次）。
- runner 用**那個 sha 自己的** `tests/common/mutation/run_mutations.py`：`python3 -B … --build-dir build/target/_build/test --catalog <目錄> --only <id…>`（`-B`：見 runner 自己的清單說明）。`--only` 以參數列傳入，不經 shell 拆字。
- 種子容器要網路（clone、FetchContent）；分段容器用 `--network none`（loopback 仍在，`match_process` 用得到）。若有突變改到 CMake 檔觸發重新 configure 而要網路，會在基準或該條報錯，停下回報，不自行改成有網路。

### 2.4 工具放哪、怎麼用

`tests/common/mutation/container_run.py`（和 runner 同一處；不含產品知識，選取只讀清單與 git）。子命令：

| 子命令 | 做什麼 | 要不要連線 |
|---|---|---|
| `plan --name N --head SHA [--base SHA] --scope changed-files\|catalogs\|all [--only-file F]` | 在本機用 git 物件算選取清單（第 3 節），寫 `selection.json` | 否 |
| `start --name N --segments K` | 確認映像 → 種子 volume（clone、configure、build）→ 複製成 K 份 → 起 K 個分段容器（detached） | 是 |
| `wait --name N` | `docker wait` 等全部分段結束（阻塞呼叫，不輪詢） | 是 |
| `collect --name N` | 取回各段輸出、驗計數、寫 `summary.json`／`summary.txt` | 是 |
| `estimate --name N --sample S --segments K` | 用小樣本 S 的各組單條秒數推估 N 的時間（第 7 節） | 否 |
| `classify --name N` | 對沒殺的：同一 head 單段重跑一次、再用基點單段跑一次，逐條分類（第 5 節）；重跑用的容器與 volume 跑完就刪 | 是 |
| `clean --name N` | 刪本次（與 `classify` 的重跑 `N-alone`、`N-base`）的容器與 volume，只刪帶這些標籤 `gyo.mutation.name=…` 的 | 是 |

`start`／`classify` 的種子建置約一小時，期間本機要醒著（docker 經 ssh 下命令）；分段容器起來之後，本機睡著也不影響執行。

## 3. 範圍：「完整重跑」跑哪些

各卡做法不一。#462（merge-base `24ebf2027`..`cd0a22b5d`）用四種定義實算：

| 定義 | 內容 | #462 的條數 |
|---|---|---|
| **A（D184 原文）** | 所有清單裡 `file` 在 PR diff 的突變，加上本線新加或改過（find／replace／expect 等任一欄）的突變 | **551**：`object_fps_pvp` 447（新 49、改 8）、`model` 32（新 9、改 2）、`animation` 33（全新）、`animation_model` 32（全新）、`config/modules.csv` 上 6 條（authority、camera、entity_ids、orchestration、rollback、transform 各 1）、`performance_overlay` 1（`ClientWorld.cpp`） |
| B（動畫卡的做法） | PR 改到的清單整份 | 1130（981＋84＋33＋32） |
| C | A ∪ B | 1137 |
| D | 全部清單 | 74 份 4925 |

**建議 A**，理由：

1. 這是 D184 的原文（v7.1 HANDOFF 第 187 行：「每條 PR 線合併前，在背景把**改動檔案上的既有突變**完整跑一次」），#443（「PR 線改動檔案上的突變」）、I4-move（HANDOFF `-450-full-mutation-a`：「這條線動到的檔裡 475 條」）、渲染 F1（`2026_12_03_gyo2_render_f1_texture_compress` dev_log 第 135 行）用的也是它；完整重跑要抓的是「同檔其他突變被這次改動弄失效」（`-1209-462-full-mutation` 的理由），`file` 沒改的突變 find 不會變。
2. B 只看「改了哪份清單」，同一份清單裡 `file` 沒動的 534 條會跑，但別的清單裡 `file` 被改到的 7 條（`config/modules.csv` 的 6 條、`ClientWorld.cpp` 的 1 條）不跑——漏的正是完整重跑要抓的那種。
3. A 的盲點：`file` 沒改、但殺它的測試被改的突變（#462 改了 `tests/object_fps_pvp/world`、`client` 的測試）。D184 每批的第 (3) 條也要求「所在檔案也被改動」，這是 10-24 刻意排除的；要補的話另定（建置後用 `compile_commands.json` 與 ninja 的相依算「殺它的測試在 diff」），本批不做。

HANDOFF `-1209-462-full-mutation` 記的 #462 範圍是 B（1130）。選 A 等於把 #462 這次的範圍從 1130 縮到 551（放寬面，第 9 節）。工具三種 `--scope` 都做，換定義只是換參數。

## 4. 分段與並行

- runner 直接改原始碼，所以每段要有自己的 checkout。做法：種子 volume 建置一次，再用容器內的 `cp -a` 複製成 K 個 volume；每個分段容器都把自己的 volume 掛在同一個路徑 `/work`，所以 CMake 與 ninja 記的絕對路徑一樣，`cp -a` 保留 mtime，複製後不會重建。
- 分配：選取清單照（清單、id）排序後輪流發給各段（各段的 target 組成相近，時間相近）；每段對每份清單呼叫一次 runner（`--only` 該段的 id）。
- K 的定法（`start`，種子建好之後才定）：K ＝ min(要求的段數, CPU 能容的, 記憶體能容的, 磁碟能容的)。
  - CPU：(NCPU − 2) ÷ 2；記憶體：(MemTotal − 4 GiB) ÷ 4 GiB（每段 2 CPU、4 GiB，主機留 2 CPU、4 GiB）。
  - 磁碟：種子建好後實量建置樹（`du -sk /work`）與 volume 所在磁碟的剩餘（`df`），1 ＋ (剩餘 − 5 GiB) ÷ 建置樹。種子算第一段，其餘各複製一份，最後留 5 GiB。
  - 每個容器的 `--cpus` ＝ (NCPU − 2) ÷ K、`--memory` ＝ (MemTotal − 4 GiB) ÷ K，容器內建置的平行度跟著 `--cpus`。
  - 主機（2026-12-09 主會話確認）：16 CPU、約 30.6 GiB；開跑前磁碟剩 43 GB（別張卡的 volume 約 60 GB 不動）。CPU 容 7、記憶體容 6，磁碟要等種子實量。

## 5. 結果回收與分類

- 每段輸出：每份清單一個 log（每行加時間戳，可以算每條的時間）、`segment.json`（runner 的結束碼、開始與結束時間）。
- `collect` 合併成 `summary.json`／`summary.txt`：head sha、映像 id、工具鏈版本（gcc、cmake、ninja、python、go）、每段與合計的計數——總數、killed、survived、wrong_failure、stale，以及 runner 的其他結果（build_failed、timeout、error、no_case）、skipped。
- **不算數的情形**（整份結果標成無效，不報 killed）：0/0；逐條的結果行數和選取的條數不合；runner 的「X/Y killed」和逐條計數不合；基準失敗（結束碼 2）；某段沒跑完。突變只在預期失敗時算 killed（runner 的規則，不另寫）。
- **沒殺的逐條分類**（`classify`）：
  1. 同一 head、單段、不並行重跑一次：這次 killed → 記「並行時沒殺、單跑殺了」，原因列出（不自動算 killed，交使用者看）。
  2. 基點（預設 merge-base）建一份種子、單段再跑（和第 1 步同樣的條件），只跑基點上內容完全相同的突變：基點沒有這條、或這次改過它 → **這次造成的**；基點 killed → **這次改動造成的**；基點也沒殺、和第 1 步的結果相同 → **基點就有的**；結果不同 → 兩邊都列，歸「這次造成的（要看）」。
  - 基點與 head 在同一個映像、同一台主機，所以比較不受平台差異影響。已知：`ei-not-default` 在 `gyo2` 上就是 build_failed（`2026_12_03_gyo2_cutscene` dev_log 第 325 行）。

## 6. 平台差異

- runner 對有 `platforms` 欄位、而且不含 `linux` 的突變報 skipped、不算數。
- #462 的範圍（A、B、C 都一樣）裡**有 `platforms` 欄位的突變 0 條**，在 Linux 上 skip 的 0 條，不用在本機補跑。工具在 `summary.txt` 列出 skip 的條目；以後有的話，在本機用 `run_mutations.py --only <這些 id>` 補跑，結果放同一個證據資料夾。

## 7. 估時

- 參考（本機 Mac，醒著的時間）：I4-move 475 條約 7 h（約 53 秒／條）；#443 第一次 439 條約 6 h（約 50 秒／條）。
- **#443 為什麼變慢（查到了）**：480 條的那次（`73e4a7770`，2026-12-07 00:53～12-08 02:15，25 h 22 m）期間 Mac 睡了 38 次、合計約 18.6 h（`pmset -g log`，例：12-07 04:14～08:02 每次睡約 30 分鐘、醒 45 秒）。醒著約 6.8 h，480 條約 51 秒／條，和另外兩次一樣。不是突變或建置變慢，是 Mac 睡著（I4-move 補估時沿用 #443 的 25 h 推 20～25 h，也是這個原因被高估）。證據：主 checkout `build/evidence/v8-arch-gyo2-linux-mutation/443-pmset-sleep-20261206-08.txt`。
- 照 Mac 的單條時間：A 551 條約 7.7 h、B 1130 條約 16 h（單段）。
- Linux 主機的單條時間不知道。做法：種子建好後，單段跑一組小樣本（約 12 條，照 target 分層：world 3、client 3、logic 2、go 2、model 1、animation 1），從時間戳算每個 target 的單條時間，推估「Σ 條數 × 單條時間 ÷ K × 1.2（並行的互相干擾）」，加上種子建置與基點的分類重跑。**推估超過 8 h 就停下問**。
- **實測（2026-12-09，#462 `cd0a22b5d`，範圍 A 551 條）**：
  - 種子建置 13 分鐘（configure 2、build 11），建置樹 10.8 GiB，種子建好後磁碟剩 32.2 GiB → K ＝ min(CPU 7, 記憶體 6, 磁碟 1 ＋ (32.2 − 5) ÷ 10.8 ＝ 3) ＝ 3。
  - 三段約 2 h 45 m（09:45～12:30 UTC）；從 `start` 到 `collect` 合計 2 h 59 m。
  - 單條時間（秒）：`object_fps_pvp` 的 world 62、client 63、logic 9；model_animation 6；animation 3；animation_model 2～3；每份清單第一條（含基準）67。
  - 小樣本（12 條）的逐條時間量不到：runner 接 pipe 時整段緩衝，12 行在結束時一起寫入、時間戳相同。改用每份清單的起訖時間估（含基準，偏保守），估 3 h；正式跑之前 runner 改成 `-u`（commit `a9556bc69`），正式跑的逐條時間是準的。

## 8. 測試與突變（工具自己的）

- 單元測試 `tests/common/mutation/test_container_run.py`（unittest，不碰 docker），由既有的 `mutation.runner`（`cpu`，三平台 L1）一起跑：選取的三種範圍（`file` 在 diff、新加、改過、整份清單）；分段的分配（確定、各段條數差至多 1）；結果解析（逐條行、`X/Y killed`、0/0 與條數不合判無效、基準結束碼 2）；分類表。先寫測試再實作。
- 工具自己的突變加進 `tests/common/mutation/runner_mutations.json`，預定 4 條：0/0 當有效、條數不合沒判出、`file` 在 diff 的突變被漏選、基點 killed 被歸成「基點就有」。每條寫別條抓不到的錯（mutation README 第 3 項）。超過 4 條先停下報。
- runner 本身不改，所以不做清單的完整重跑；`runner_mutations.json` 整份在本機跑。

## 9. 改判定的檢證（AGENTS §2.5）

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| #462 合併前的完整重跑範圍（**選 A 時**） | 合併前，PR 線改動檔案上的突變都還能殺 | 從 HANDOFF 記的 B（1130）縮到 A（551）：同一份清單裡 `file` 沒動的 534 條這次不跑 | 加跑 B 沒有的 7 條（別的清單裡 `file` 被改到的） | 每批的 D184 相關突變（新、find 在改動範圍、殺它的測試與所在檔都改）已在各批跑過；`file` 沒改的突變 find 不變 | 第 3 節的實算（`selection.json`） |
| 完整重跑的計數 | 只有真的跑了、照預期失敗的才算 killed | 無（runner 的判定不改） | 0/0、條數不合、基準失敗、沒跑完，整份判無效（以前靠人看） | runner 的 killed 規則 | 單元測試；工具的突變 |
| `build/ci/linux-toolchain/Dockerfile` 的 Go 版本 | 和 L1 linux-x64 同一套工具鏈 | 無 | 1.23 → 1.24.13，和 L1 一致 | CI 不用這個檔 | 第 2.2 節的對照 |

沒有其他判定被放寬或刪掉。

## 10. 完成條件

宣告核准 → 工具與單元測試（先紅後綠）、工具的突變 → PR（base `gyo2`）L1 三平台綠 → 使用者說主機好了 → 映像、種子、小樣本量測與估時（超過 8 h 停下問）→ #462 的完整重跑 → `collect` → `classify` → 結果與逐條分類回報主會話 → `clean`（本次的容器與 volume）→ dev_log 與本批同一變更、本頁的狀態更新 → 合併前核准資料交主會話。

## 11. 要使用者定的

1. **範圍的定義**（第 3 節）：建議 **A**（D184 原文，#462 是 551 條）。B（1130）、C（1137）、D（4925）的取捨見第 3 節。
2. 跑完、結果收回並驗過之後，刪掉本次的容器與 volume（`clean`）：建議刪（每份建置樹預估 8 GB，留著沒有用處；要重跑時重建）。
