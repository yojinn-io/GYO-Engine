<!-- batch: 2026_12_09_gyo2_linux_mutation -->
# 2026-12-09 在 Linux 主機的 docker 容器裡跑突變的完整重跑（`v8-arch-gyo2-linux-mutation`）

Owner：「任務卡」Linux 突變（GYO2 主會話 2026-12-09 開）。分支 `claude/gyo2-linux-mutation-06605d`（從 gyo2 `1a48982a8` 開，開向 `gyo2`），PR #466。實作 Opus 5.5／high。

## 前提

1. 使用者 2026-12-09：「這種廢時間的突變檢查，能不能不留在主任務？我可以交給linux來跑」→「1 選 B」：停掉 #462 在本機的完整重跑，等 Linux（HANDOFF `v8-arch-gyo2-1209-462-full-mutation`）。
2. 小宣告 `docs/architecture/target/v2/linux-mutation-declaration.zh-Hant.md`（`e70c3ad01`）。使用者動工前核准，原話「照建議，A，先把工具做完」：範圍定義 A（D184 原文）、跑完 `clean`；Linux 主機還沒好，先做工具。
3. Linux 主機 192.168.3.20 在 05:2x port 22 拒絕連線，本批到現在沒有連過主機。

## #443 的完整重跑為什麼慢（宣告第 7 節）

`73e4a7770` 那次 480 條花 25 h 22 m（12-07 00:53～12-08 02:15）。`pmset -g log` 顯示期間 Mac 睡了 38 次、合計約 18.6 h；醒著約 6.8 h，每條約 51 秒，和 `3c9e1ee0e`（439 條 6 h，約 50 秒）、I4-move（475 條 7 h，約 53 秒）一樣。原因是 Mac 睡著，不是突變或建置變慢。證據：主 checkout `build/evidence/v8-arch-gyo2-linux-mutation/443-pmset-sleep-20261206-08.txt`。

## 做了什麼

- **`tests/common/mutation/container_run.py`（新）**：子命令 `plan`、`start`、`wait`、`collect`、`estimate`、`classify`、`clean`（本機），`seed`、`segment`（容器內）。
  - `plan` 只讀本機 git：三種範圍（`changed-files`＝D184 原文、`catalogs`、`all`），基點預設是和 `origin/gyo2` 的 merge-base；`--only-file` 只留指定的條目；列出有 `platforms` 而不含 Linux 的條目。
  - `start`：映像標籤用 Dockerfile 內容的雜湊，主機沒有才從 stdin `docker build`；種子 volume（clone、`cmake --preset test`、全部建置）→ 容器內 `cp -a` 複製成各段的 volume（都掛在 `/work`，路徑相同、mtime 保留）→ 各段 detached、`--network none`、`--cpus`／`--memory` 分配。工具與 plan 經 stdin 寫進 volume；全程只用 named volume。
  - `segment`：用那個 sha 自己的 `run_mutations.py`（`python3 -B`，`--only` 以參數列傳），每行加時間戳寫 log，每份清單跑完更新 `segment.json`。
  - `collect`：`docker cp … -` 的 tar 串流解到 `build/evidence/<名稱>/`；逐份檢查（每條恰好一個結果、`X/Y killed` 和逐條一致、Y≠0、沒有基準失敗、段有跑完、head 相符），任何一項不合整份判無效；寫 `summary.json`／`summary.txt`（計數、沒殺的清單、工具鏈版本、各 target 的單條秒數）。
  - `estimate`：用小樣本的各組（target 或命令）平均秒數推估，扣掉每次 runner 第一條（含基準）。
  - `classify`：沒殺的在同一 head 單段重跑、再在基點單段跑（只跑基點上內容相同的），拿單跑的結果和基點比，分成 killed-alone／base／this-change；重跑的容器與 volume 跑完就刪。
  - `plan.json`（跑什麼）與 `start` 寫的 `run.json`（段、映像、工具與 Dockerfile 的雜湊、主機規格與每段配額）分開；判定整份算不算數的邏輯是純函式 `judge`。
- **`build/ci/linux-toolchain/Dockerfile`**：Go 1.23.12 → 1.24.13，版本來源改成 L1 run 48144220737。
- **`tests/common/mutation/README.md`**：加「完全な再実行」一節。`CMakeLists.txt` 的說明加上本工具。

## 測試與突變

本機（Intel Mac，Python 3.14）：

- `test_container_run.py` 先寫：模組還不存在時失敗（import error），實作後 21 案通過；審查修正後 31 案，整個 `test_*.py` 52 案通過。
- `plan` 對 #462 實跑：`changed-files` 551 條（11 份清單）、`catalogs` 1130 條，和宣告第 3 節一致；`platforms` 不含 Linux 的 0 條。
- 容器裡那一半在本機直接跑（把 `WORK` 指到暫存資料夾、clone 本分支）：`runner_mutations.json` 5 條分兩段，第 0 段 3／3 killed（審查修正前）、第 1 段 2／2 killed（修正後），log 逐行帶時間戳，`read_run`／`judge` 讀回無問題。
- `estimate` 用假的樣本（每條 50 秒）對 551 條、4 段實跑：約 2.5 h（含每次 runner 的基準），和手算一致。
- 突變：`runner_mutations.json` 加 4 條（`cr-zero-of-zero-counts`、`cr-missing-result-counts`、`cr-changed-file-dropped`、`cr-killed-at-base-is-base`），整份 9／9 killed。`X/Y killed` 和逐條不一致的檢查有測試、沒有突變（宣告定的 4 條沒有它）。
- **沒驗的**：docker 那一半（映像、種子、複製、分段容器、`collect` 的 `docker cp`、`classify` 的重跑）。主機連不上，本機 Docker Desktop 沒開（沒有自行打開）。等主機好了用 #462 實跑時驗。

## 純淨 Code Review（`pure-code-reviewer`，Opus／high）

照 12-09 試行分工（工具類用 Opus）。範圍只給 `container_run.py`、`test_container_run.py`。15 項，處理：

- 修了：(1) 各段建置的平行度沒跟著 `--cpus` 配額（`CMAKE_BUILD_PARALLEL_LEVEL` 改成每段的配額）；(2) `durations` 在 skipped 排第一時把基準算進第二條、stale／no_case 的 0 秒拉低平均（skipped 不移動起點，只記有建置與檢查的結果）；(3) 分類拿全段的結果和基點比、基點用多段、基點上內容被改過的突變也拿來比（改成單跑結果和基點比、基點單段、只跑內容相同的）；(5) `classify` 的重跑沒清、重跑失敗後再跑會被擋（跑完與失敗都清，`clean` 也清重跑）；(6) plan 與執行狀態混在 `plan.json`（分出 `run.json`）；(7) 部分——每段與主機保留量、干擾係數改成具名常數，clone 的 URL 與基點分支改成參數，版本改讀 `$CXX`；(8) summary 記工具與 Dockerfile 的雜湊；(9) 判定抽成純函式 `judge` 並補測試（head 不符、沒跑完、清單沒跑、段紀錄不見、`group_means`）；(10) 基準失敗的測試改成只因 exit 2 失敗；(12) `volume()`／`container()` 合成 `resource()`；(13) seed 的死碼、版本收集失敗會讓建置完的 seed 失敗；(14) 部分——估時加上每次 runner 的基準。
- 沒修：(4)「殺它的測試被改」看不到——使用者選 A 時的已知取捨（宣告第 3 節第 3 點）；(11) 找清單照 runner 既有的方式；(12) 名稱驗證與 (14) 空樣本——防誤用的守衛，不加（AGENTS §3）；(15) 單檔約 600 行三種職責，工具可以接受；(7) `BUILD_DIR` 和 preset 的耦合改成由 `PRESET` 推出，沒有讀 CMakePresets。

## L1

- `b22c7ff99`：手動 dispatch 的 run 48248955377，linux-x64、windows-x64、macos-arm64 與 CI gate success（draft PR 推送的 run 只跑範圍判斷）。

## 主機實跑（2026-12-09，#462 `cd0a22b5d`）

- **上主機後修的兩個錯**（本機驗不到的容器內那一半）：
  - 工具放在 `/work/tool/container_run.py`，`REPOSITORY`（`parents[3]`）算不出來，種子一啟動就失敗 → 照 repo 的相對路徑放（`ed6ff8d7c`）。
  - runner 的輸出接 pipe 時整段緩衝，小樣本 12 行的時間戳相同、逐條時間量不到 → runner 加 `-u`（`a9556bc69`）。
- **K 的定法**加上磁碟（`47cd5b08a`）：種子建好後實量建置樹與剩餘空間，K ＝ min(CPU, 記憶體, 1 ＋ (剩餘 − 5 GiB) ÷ 建置樹)。
- **小樣本**（`pr462-sample`，12 條照 target 分層；A 範圍沒有 Go 的突變，改補一條 animation_model）：12/12 killed，有效。種子建置 13 分鐘，建置樹 10.8 GiB。估時用每份清單的起訖時間（含基準），約 3 h，在 8 h 內，照指示直接開跑。
- **完整重跑**（`pr462-cd0a22b5d`，範圍 A 551 條）：18:31～21:30（本機時間）共 2 h 59 m，K ＝ 3（CPU 容 7、記憶體 6、磁碟 3：種子後剩 32.2 GiB、建置樹 10.8 GiB）。我開跑時說「預期 4」，錯了：磁碟只容 3。
  - 結果有效：killed 546、survived 3、wrong_failure 1、build_failed 1，0 skipped。
  - 單條時間（秒）：world 62、client 63、logic 9、model_animation 6、animation 3、animation_model 2～3；每份清單第一條（含基準）67。
- **分類重跑**（head 單獨、base `24ebf2027` 單獨，各 1 段；21:3x～22:10）：

| 突變 | 整份 | head 單獨 | base | 分類 |
|---|---|---|---|---|
| `object_fps_pvp` `pvp-tp-holding-off-by-one` | survived | survived | killed | 這次改動造成的 |
| `object_fps_pvp` `pvp-tp-judge-own-set` | survived | survived | killed | 這次改動造成的 |
| `object_fps_pvp` `pvp-gw-kick-old-removes-player` | survived | survived | survived | 基點就有的 |
| `object_fps_pvp` `pvp-gw-kick-same-endpoint-respawns` | wrong_failure | wrong_failure | wrong_failure | 基點就有的 |
| `entity_ids` `ei-not-default` | build_failed | build_failed | build_failed | 基點就有的 |

- **兩條「這次改動造成的」的初步觀察（沒有驗證）**：兩條的 `cases` 是 `SwitchTests.cpp` 的 `world: the Match judges a shot on the pose of the set in the target's hand…`（`[tp-judge-set]`），這個測試 base 與 head 一樣，沒改。改的是 `holding` 的去向：base 由 `CharacterRig.cpp:383` 的 `RoleClip(rig, actions.holding, …)` 選片段組；head（#462 M4 `e8a688b0d`）改成寫進動作 profile 的 `equipment`／`weapon` 槽（`CharacterRig.cpp:528-529`）。推測這個測試已經分不出 `holding` 的值，但沒查完。要補測試還是改突變，交 #462 那張卡判。
- **`ei-not-default` 為什麼 build_failed**：突變把 `config/modules.csv` 的 `entity_ids` 改成 default=no。`net`（default=yes）依賴 `entity_ids`，重新 configure 時被登記表的檢查擋下（`build/cmake/GyoUnitRegistry.cmake:191-192`，「carried by default but depends on … which is not」），測試沒機會跑。這條突變在 `5260f06af`（2026-11-22）加入，同日稍晚 `ec7d89600` 加了 `net` 對 `entity_ids` 的依賴，從那時起就過時。這是從原始碼推的：runner 不留 build 的輸出。
- 清理：完整重跑、`-alone`、`-base` 的容器與 volume 都已刪，主機上沒有 `gyo.mutation.name` 標籤的資源。映像 `gyo-linux-toolchain:df-78d82e7e3e43` 留著，下次重用。
- 證據：主 checkout `build/evidence/pr462-cd0a22b5d/`（`summary.txt`、`classification.txt`、各段 log）與 `build/evidence/pr462-sample/`。

## 現況

停在：#462 的完整重跑、分類都做完，回報主會話。要決定的：兩條「這次改動造成的」survived 怎麼處理（交 #462 那張卡）；`ei-not-default` 過時怎麼處理（後續）。這張卡的 PR 保持 draft，等主會話的合併前核准。
