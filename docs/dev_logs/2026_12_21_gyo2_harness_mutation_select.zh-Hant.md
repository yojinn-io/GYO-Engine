<!-- batch: v8-arch-gyo2-harness-mutation-select -->
# 2026-12-21 harness 調整：依改動選突變（`v8-arch-gyo2-harness-mutation-select`）

宣告：`docs/architecture/target/v2/harness-mutation-select-declaration.zh-Hant.md`（使用者 12-21 核准動工：Q1-B、Q2-A；實作中使用者定 Q3-A、Q4-B，主會話判 Q5-A；修改見宣告第 12 節，實作時的修訂見第 13 節）。規則類。實作者：本卡 Opus／high。

證據目錄：本卡工作樹的 `build/evidence/v8-arch-gyo2-harness-mutation-select/`（合併前由主會話複製到主 checkout）。

## 實作

- **選取模組 `tests/common/mutation/selection.py`**（原寫 `select.py`，會蓋掉標準庫的 `select`，宣告第 13 節）：
  - 四種來源 line、entry、test、auto（宣告 4.1、4.3）；上限與四層取捨（4.4）；沿用（4.5）；Q2-A 刪掉的名字（只在 `docs/` 與突變清單以外找）。
  - 測試目標的對應（Q3-A）：在 head configure 過的建置目錄下寫 codemodel-v2 的 query、重跑一次 cmake、讀 reply；測試執行檔讀 CMake 寫的 `CTestTestfile.cmake`（見下面的缺陷）。
  - 預設值放 `tests/common/mutation/select.json`（係數 7、算進上限的副檔名、運算子順序、有用率門檻 20、自動產生的 timeout 900 s、測試目錄名）。
- **`container_run.py`**：`plan` 預設 scope `change`，加 `--build-dir`、`--cmake`、`--clause`、`--no-reuse`；`--base-ref` 預設讀 `refs/remotes/origin/HEAD`，沒設就停（(c)）；自動產生的清單放進 `plan.json` 的 `generated`，seed clone 之後寫進 `build/mutation-select/auto_mutations.json`，段照一般清單跑；`classify` 的重跑帶著它；自前 runner 的清單在所有 scope 都排除並列出（(a)）。
- **`run_mutations.py`**：`--changed-since BASE`（和 `--only` 互斥）；台帳的 `operator`、`line_sha` 取自條目；清單頂層有 `name` 時台帳的 `catalog` 用它。判定不變。
- **共用的 helper** 放在 `container_run.py`（`catalogs_at`、doctest 的篩選拆分、`own_runner`、`default_base_ref`、選項定義），因為容器裡只送進這一個檔（宣告第 13 節）。
- **清單修正**：(b) `od-win-connreset-on` 的 `platforms` `windows` → `win32`（收緊：原本哪裡都跳過，改後在 Windows 跑）；〈後續小事〉:162(b) 兩份清單 `description` 的 `python3 -I -B` → `python3 -B`（只改說明）。
- **速度**：#510 的選取原本 240 s，其中 Q2-A 的逐名 `git grep` 152 s、逐檔 `git show` 20 s。改成一次 `git grep -l` 加一次 `cat-file --batch` 讀字、常駐一個 `cat-file --batch` 讀 blob、萬用字元的 regex 快取之後，重放每個 PR 8～18 s（含讀建置模型與舊選取，整支 20～30 s）。

## 實作中的停止與決定

- **Q3、Q4**（12-21，停止條件 9）：只讀 git 的 CMake 文字解析解不出約兩成的產品檔（`cmake_probe.txt`）。使用者定 Q3-A（File API）、Q4-B（沒測試的列出不報錯）。
- **Q5**（12-21，停止條件 9）：規則（2）「直接相依的測試執行檔取名字第一個」在 595 個檔裡有 378 個選到應用程式的 smoke test。主會話判 Q5-A：取遞移相依最少的，同數取名字。照 Q5-A 仍在測試目錄外的 37 個檔列在 `target_choice.txt`，plan 的摘要與 `plan.json` 的 `outside_tests` 會列出。

## 缺陷（照「重現 → 失敗的測試 → 修」）

- **只 configure 的建置目錄沒有測試執行檔**：`ctest --show-only=json-v1` 省略執行檔還不存在的測試的 command（413 條裡 311 條），測試執行檔變成 0 個；重放時被「清單引用的 target 也算測試執行檔」蓋住，`file_api_check.py` 才看出來。先寫 `CTestFiles` 兩條失敗的測試，再改成順著 `subdirs` 讀 `CTestTestfile.cmake`、用 File API 的 `artifacts` 對 target（`e22a01708`）。

## 檢證（宣告第 5 節；證據都在上面的證據目錄）

### 5.1 單元測試

- `test_selection.py`（新，45 條）：改動行、刪除點的上下兩行、`find` 不是一處、`file` 被刪；新加／改過／只改 `what`、清單改名；案例內外、helper 標頭、fixture、刪掉的案例、`killed_by` 交集與退回 glob、doctest 比對（大小寫、方括號、`\,`）、command 型；自動產生（身分、字串串接、降權、清單的 target 優先、這個建置沒有的 target、Q5-A、沒測試與本平台不編、測試目錄外的執行檔）；上限的四層與檔數；Q2-A；自前 runner；建置目錄不是這個 head；沿用；CTest 檔的讀法。
- `test_container_run.py` 補 5 條（自前 runner 排除並列出、`change` 的 plan 帶自動產生的清單、重跑帶著它、seed 寫進 checkout、`origin/HEAD` 有沒有設）；`test_run_ledger.py` 補 7 條（`operator`／`line_sha`、清單的 `name`、`--changed-since` 的挑選、選不出來時是 baseline 錯誤、和 `--only` 互斥、`changed_since` 本身兩條）。
- 全部：`python3 -B -m unittest discover -s tests/common/mutation -p 'test_*.py'`，Mac 上通過（條數見最後一次執行，寫在合併前的回報）。

### 5.2、5.3 重放（`replay.py`，輸出 `replay*.txt`、`replay-<base>-<head>.json`）

- 範圍改用 merge base（宣告第 13 節）。建置模型用本工作樹在自己 head 上 configure 的 `test` 建置，不是各 PR head 的（限界）；`killed_by` 用現在的快照（限界：當時還沒有）。
- 結果（Q5-A 與 CTest 修正之後重跑的，為準）：

| PR | 舊 `changed-files` | 新：上限前選到（清單＋自動） | 新：跑 | 新：跑、不含條款 | 不含條款／舊 | 上限（檔數） | 切掉 |
|---|---|---|---|---|---|---|---|
| #510 `1c640ff95..f88256cff` | 1007 | 682（444＋238） | 384 | 308 | 0.31 | 308（44） | 296 |
| #505 `e433ee94d..7a97f489b` | 680 | 355（277＋78） | 233 | 133 | 0.20 | 133（19） | 101 |
| #521 `8fa37a653..3fe7fc9fe` | 260 | 76（72＋4） | 73 | 63 | 0.24 | 63（9） | 3 |
| #392 `0f403e0b8..3178a5d50` | 271 | 363（314＋49） | 344 | 315 | 1.16 | 315（45） | 15 |
| #474 `64eb3e2a5..1fe1f6636` | 513 | 729（490＋239） | 309 | 280 | 0.55 | 280（40） | 413 |

- 必含：#392 `gh-linear-flag-not-pushed`（test：sdl_gpu hdr 的案例被改）跑到；#505 的 4 條 `kr-net-replace-as-same`、`kr-net-rewired-first-record`、`kr-restore-no-maintain`、`kr-same-parent-rewired` 都選到且跑到（`kr-hash` 的案例被改；`kr-restore-no-maintain` 另有 entry: edited）。
- #474：`find` 對不到的狀態在分支中途，`9e303c809..91c747423` 上 `plan` 報錯並列出 `pvp-i4u-stash-slot`、`pvp-stash-placer-drops-contents`；最後的 head 上兩條都選到、跑到。
- 停止條件 1、2、4 都不成立（2：#392 以外最大 0.55）。
- **舊選、新不選的**（`old_not_new.txt`）：五個 PR 全部是同一類，「它的檔被改了，但 `find` 不在改動行上，殺它的測試也沒被改」：#510 756、#505 487、#521 236、#392 6、#474 234。另外新選到、被上限切掉的舊選條目：#510 162、#505 56、#521 3、#392 15、#474 232。
  - 這是 10.8 與使用者的原則刻意縮掉的（「我要的是快，全量作為里程碑收尾後才做的」）：改動行之外、測試沒改的條目交給里程碑全量，用漏抓率（`ledger.py miss-rate`）量選取漏了什麼。逐條的「仍被什麼守住」由檢證者照改判定的五點確認。

### 5.4 自動產生對照組（`control_compare.py`，輸出 `control_compare.json`）

- 對照組三檔在 `011735fe9` 上，`gen.py` 的候選與 `selection.py` 的產生器逐行比：World.cpp 353／324（相同 320）、Replication.cpp 657／651（650）、PvpWorld.cpp 393／368（366）。差的只有兩種：字串串接的行（32、6、26 行；其中幾行改產生別的運算子）與降權移到同行別的運算子（各 1 行：World 1957、Replication 2669、PvpWorld 479）。
- 29 條存活：屬兩種形狀的都落進降權。相等時寫入同值的 World 555 降權，Replication 2669、PvpWorld 479 改成同行的邏輯運算子；宣告初值的 Replication 175、423、429、2577 降權。代價：同形狀的契約內缺口 Replication 1996、PvpWorld 2661 也被降權（整行只剩它，仍會產生，上限吃緊時排最後）。`true`／`false` 的宣告初值也降權（Replication 907，宣告第 13 節）。

### 5.5、5.8 File API 的對應（`file_api_check.py`，輸出 `file_api_check.txt`）

- 對照組三檔：清單的 target（`gyo_kernel_tests` 等、`gyo_net_tests`、`gyo_object_fps_pvp_world_tests` 等）都在 File API 的候選裡，一致。
- cmake_probe 的同一群檔用 File API 重算（Mac、`65ab9a0ec`）：沒有同檔清單的產品 `.cpp` 114 個：解出 105、本平台不編 8（Windows 的 `sys/windows/*`、`FileWatchNone.cpp` 等、`MetalLayerNone.cpp`）、沒測試 1（`examples/orchestration/product_main.cpp`）；標頭 495 個：解出 491、本平台不編 4。文字解析時是 .cpp 解不出 45、標頭解不出 82。
- 清單引用的 target 與 `{exe:NAME}` 100 個，Mac 的建置裡沒有的 2 個，都是平台專用（讀 CMakeLists 的條件，不憑名字）：
  - `gyo_io_unc_probe`：`tests/common/core/CMakeLists.txt:20` 的 `if(WIN32)` 裡（:21 `add_executable`）。
  - `gyo_sdl_gpu_linkage_fixtures`：`plugins/sdl_gpu/tests/CMakeLists.txt:176` 的 `if("dxil" IN_LIST gyo_shader_formats)` 裡（:193 `add_executable`）；`gyo_shader_formats` 只在 `plugins/sdl_gpu/CMakeLists.txt:75-76`（`CMAKE_SYSTEM_NAME STREQUAL "Windows"`）含 `dxil`。
  - 用它們的 8 條（`os-f9-windows-unc-long-path`、`os-f10-windows-unc-passthrough`、`d3d12-*` 6 條）都是 `platforms: ["win32"]`，Mac／Linux 上選到也不報錯。
  - cmake_probe 找不到的 6 個（`gyo_kernel_tests`、`gyo_object_fps_pvp-match`、三個 `gyo_model_*_tests`、`gyo_shader_host_tools`）File API 都找得到。
- Q5-A：`target_choice.txt`。

### 5.6 Mac 的條款突變

- `sel-` 26 條（宣告暫定 16 條，增減見宣告第 13 節）：25／26 killed。存活的 `sel-edited-after-test`：上限改成算清單之後，該測試的條目數不再超過上限，看不出取捨順序；把條目數加到 20、加斷言上限 14 與切掉 7，重跑 killed（`891c52cfb`）。台帳 `sel-mac.jsonl`、輸出 `sel-mac.log`。
- 本批自己的 `change` 選取（`183ab3bd9..891c52cfb`）：跑 95（條款 26、測試被改 69），上限 84（12 個檔）；改動行上的 26 條都是新加的 `sel-`，歸條款層。

## HEAD 上 `find` 對不到的清單條目（只列出，不在本批改寫；`stale_at_head.txt`）

- `net_mutations.json`：`wg-pause-skipped`、`wt-f-refused-sent`（`Replication.cpp`）、`wg-peer-ready-before-asked`、`wt-f-refused-told-ready`（`NetModule.cpp`）。
- `orchestration_mutations.json`：`or-skeleton-after-units`（`Product.cpp`）。
- 這幾個檔下次被改時，`plan` 會報錯要求同一個 PR 改寫或退役。

<!-- 待補：Mac 的 runner 清單全部、本機 --changed-since、Linux 端到端、審查、L1 -->
