<!-- batch: v8-arch-gyo2-harness-mutation-cost -->
# 事前宣告：突變每條的成本（`harness-mutation-cost`，2026-12-21）

主會話 12-21 核准（第 6 節的四件事已定）。行號以 master `8e0eb05f6` 為準。規則類：每次合併等使用者「合併」。

## 0. 出處

- 方案 `docs/architecture/target/v2/harness-adjustment-proposal.zh-Hant.md`：批次樹 :63、第 2 節的表 :102、§2.2（:209-240，compile／link 量測與「configure 重跑」）、10.2 第 2 點（seed 上限，:549）、10.5（建置設定掛點 :694-716、#545 第 6.1 節的驗收 :679）。
- 研究 #538 `docs/architecture/target/v2/mutation-volume-research.zh-Hant.md` §3.2、§3.3（選項 A＋B）。
- 主會話 12-21：對照組是 Bevy 和 wgpu 的 compile_fail，再加 CMake 官方文件記載的行為；不下載 libc++；`PASS_REGULAR_EXPRESSION` 和 `WILL_FAIL` 同時用時誰先判，列入實測項。

## 1. 批次的分類與分工

- **上段**：資料格式（突變清單新增 `build` 欄位、新檔 `builds.json`）、改判定的輸入（約 30 條突變的 `command`／`expect` 改寫）。
- **規則類**：是（`tests/common/mutation/`、`build/ci/`）。每次合併等使用者「合併」。
- 實作者：本卡 Opus／high。
- 審查：設計審查 Opus／high；純淨 Code Review Opus／high（runner 是工具，不是 Engine 機制；navigator〈純粋な Code Review〉）；檢證者 Opus／high；問「合併」前敵對式檢查 Opus／high。
- 估時：12～18 h（P8 重估）。Linux 主機時間另計：新舊 runner 各跑一次同一份子集、ccache 首次建置約 1 h。每段 Linux 時段先向主會話約。

## 2. 現況（照程式，不照文件）

1. **換檔重編**：`split()`（`tests/common/mutation/container_run.py:107-113`）按 (catalog, id) 輪流發給各段。同一段裡相鄰兩條常在不同檔，還原上一條就要整份重編。game 健檢：114 個 catalog×file，卻換檔 808 次，換檔每次多約 45 s（研究 §3.2）。
2. **configure 重跑**：5 個測試目錄在 configure 時用 `try_compile` 檢查編譯失敗樣本，並把樣本與 header 加進 `CMAKE_CONFIGURE_DEPENDS`。
   - `tests/common/kernel/CMakeLists.txt:176-227`（:189-190 是 `engine/ecs/kernel/include/engine/kernel/*.hpp` 全部）、`tests/common/net/CMakeLists.txt:51-91`、`tests/common/physics_3d/CMakeLists.txt:50-79`、`tests/common/world_asset/CMakeLists.txt:50-89`、`tests/common/world_logging/CMakeLists.txt:45-`。
   - 判定只有一處：`tests/common/support/ExpectStaticAssert.cmake:17-22`（「靜態斷言失敗＋標記在同一行」，2026-11-23 的 compile-fail-judgement 收成共用）。
   - 結果：這些 header 上的突變每次套用、還原都重跑整個 configure，約 105 s（§2.2，`Params.hpp`）。全部 6092 條中 390 條的 `file` 在 configure 依賴裡。
   - 這個形狀的來源：kernel-scaffold 宣告 :71 選的是「configure 時 `try_compile` 預期失敗」（spec J-10 原文）。當時 ci-readiness :48 列了兩種形狀要選：configure 時 `try_compile` 預期失敗，或像 spike 那樣把拒絕條件做成 trait 再用 doctest 檢查；選前者是為了先證明這個形狀能在三平台跑。沒有找到「必須在 configure 階段」的理由；那時還沒有突變的成本問題。
3. **靠 configure 失敗殺的突變**：方案 §2.2 寫 11 條（kernel 10、logging 1），**這是少算**。依 `expect` 文字掃全部清單，`expect_build_failure` 而且 `expect` 是樣本訊息（`variant … compiled`、`failed without`、`the control did not`、`GYO_KERNEL_REJECT_*`）的有 34 條：kernel 22、world_asset 10、logging 1、net 1。其中有些（例：`fc-zero-size-element`）其實是一般編譯的 `static_assert`，不是 configure。確切清單在第 1 步機械判定（見 4.3）。
4. **建置設定寫死**：`PRESET = "test"`、`BUILD_DIR`（`container_run.py:54-55`）；seed 固定跑 `cmake --preset test`（:646、:648）；容器環境變數只有 `GOTOOLCHAIN`、`HOME`（:461）。audio 的 tsan／asan 清單（6 條）在 runner 裡跑不了。
5. **seed 沒有 CPU 上限**：`Limits.seed` 預設 `cpus=None`（:138-141）。本機檢查的 `busy_cpus`（`build/ci/local/local_check.py:343-350`）把沒有上限的突變容器算成整台 16 CPU，所以 seed 在跑時，本機檢查一定排隊。方案 10.2 第 2 點把這一改留在本批。
6. **ccache**：Linux 映像（`build/ci/linux-toolchain/Dockerfile`）沒有 ccache。這個 Dockerfile 只有 `container_run.py` 和 `local_check.py` 用，L1 不用（`git grep linux-toolchain`），所以改它不動 L1。Mac 的本機檢查已經用 ccache（`local_check.py:280-289`、`local_check.json` 的 `compiler_cache`）。

## 3. 成熟方案的對照

**編譯失敗樣本放在哪個階段**

- Bevy：compile-fail 是獨立的測試 crate，在測試階段跑，不在建置設定裡。`crates/bevy_ecs/compile_fail/Cargo.toml`（`[[test]] name = "ui"`、`harness = false`）、`tests/ui.rs`（`compile_fail_utils::test("ecs_ui", "tests/ui")`）；CI 另外呼叫 `cargo test -p bevy_*_compile_fail`（`tools/ci/src/commands/compile_fail.rs:25`、`:35`）；判定由 `tools/compile_fail_utils/src/lib.rs` 包 `ui_test`，比對每個樣本旁的預期錯誤輸出。
- wgpu：`tests/tests/wgpu-compile/main.rs:6-8`，`trybuild::TestCases::new().compile_fail("compile_tests/fail/*.rs")`，也是測試階段。
- 兩家都把「這段程式必須編不過、而且是因為這個原因」當成**測試**：改了 header，下一次跑測試就重判，不靠建置系統的依賴追蹤。本批照這個概念做。
- C++：本機 `~/Code/GitHome` 的 C++ 專案（godot、godot-cpp、flecs、JoltPhysics、miniaudio、soloud、inkcpp）都沒有 compile-fail 測試。libc++ 的 `.verify.cpp` 不下載（主會話 12-21）；改用 CMake 官方文件記載的行為當對照：
  - `WILL_FAIL`：反轉通過與失敗；逾時仍是失敗。
  - `PASS_REGULAR_EXPRESSION`：只看輸出，不看結束碼；`FAIL_REGULAR_EXPRESSION`：輸出相符就失敗。
  - 兩者和 `WILL_FAIL` 同時設時，文件沒寫誰先判 → **實測項 E1**。
  - `EXCLUDE_FROM_ALL`：目標不進預設建置。
  - `try_compile` 的結果預設進快取（`NO_CACHE` 才不進）；`CMAKE_CONFIGURE_DEPENDS` 列的檔改了會重跑 configure。現在 5 處都用 `NO_CACHE`＋`CMAKE_CONFIGURE_DEPENDS`，就是 configure 重跑的成因。

**分段與編譯快取**

- 按檔分段：研究 §3.3 選項 A。裝箱用「大的先放、放進目前最輕的段」（LPT，Graham 1969 的排程法），以每個 (catalog, file) 的條數為重量。
- ccache：只用官方手冊記載的行為（本機 `~/Code/Runtime/Builder/ccache-4.14.4/MANUAL.md`）。
  - 編譯失敗不寫進快取（:1994「Compilation failed … No result stored in the cache」）：突變造成的編譯錯誤每次都真的編，判定不受快取影響。
  - 共用一個快取目錄的條件（:2443-2478「Sharing a local cache」）：同一個目錄、`hard_link` 關閉（預設）、`umask=002`、所有使用者可寫。
  - 還原後的原始檔和 seed 編過的內容相同，所以還原後重編會命中；換檔成本主要落在這裡（§2.2：還原後重編和套用後一樣長）。

## 4. 產出

### 4.1 按檔分段（研究 §3.3 A）

- `split()` 改成以 (catalog, file) 為單位，依條數用 LPT 分到各段；段內依 (file, catalog, id) 排序，同一個檔的突變連續跑。
- 一個 (catalog, file) 不拆開（拆開就又要換檔）。段之間不平均的代價照研究的估計接受（`PvpWorld.cpp` 210 條會落在同一段，約 1.3 h）。
- 不改判定：每條突變照舊在乾淨狀態套用、建置、測試、還原。

### 4.2 ccache（研究 §3.3 B）

- Dockerfile 加 ccache（Ubuntu 套件）。
- seed、各段與本機檢查的 Linux 段，都經 4.4 的 `--cache`／`--env` 設 `CMAKE_C_COMPILER_LAUNCHER`／`CMAKE_CXX_COMPILER_LAUNCHER=ccache`、`CCACHE_DIR`、`CCACHE_MAXSIZE=5G`（方案 10.2 第 2 點的磁碟式子已經算進一個 5 G 的 ccache）。
- **快取放哪（Q1，主會話 12-21 定 A）**：一個共用的 volume `gyo-ccache`（標籤 `gyo.ccache`），突變的 seed、各段、本機檢查都掛上，照手冊 :2443 的條件設（`umask=002`，容器內同一個使用者）。磁碟只佔一份；本機檢查的冷建置也受益（#545 第 6.1 節的驗收要量的就是這個）。
  - **常駐**：`gyo-ccache` 不是任何一張卡的 volume，hooks 宣告 F6「換卡時照 LRU 刪前一張卡的 volume」只刪標籤 `gyo.localcheck` 的，不刪它。
  - **上限 5 GiB**（`CCACHE_MAXSIZE=5G`），而且磁碟式子要把它算進去：建新的本機檢查 volume 前，「可用 − 16 GiB − 5 GiB ≥ 總量 30%」（方案 10.2 第 2 點已這樣寫；本批把程式改成照這條式子，並讓 `gyo-ccache` 還沒建時也照算）。突變的 `disk_count` 同樣先扣 5 GiB。
  - **`CCACHE_BASEDIR`**：不同卡、不同容器的原始碼路徑要相對化才命中。容器內的 clone 都在同一個路徑時照設不誤（設成該路徑），Mac 那邊照現行做法（`local_check.py:280-289`）。E3 量命中率時一起確認跨卡命中。
  - 未採用 B（每段自己一份）：每段多一份快取，`disk_count` 會少開段，本機檢查也用不到。

### 4.3 編譯失敗樣本移到測試階段（方案 §2.2 的獨立步驟，同一張 PR）

- **做法（Q3，主會話 12-21 定 D1）**：
  - D1：每個樣本一個 CTest 測試（標籤 `cpu`，名稱沿用現在的 label，如 `kernel.compile_fail_sample`），用 `cmake -P` 跑一支共用的驅動腳本 `tests/common/support/CompileFailSample.cmake`。驅動腳本對 control 和每個 rejected 變體，在測試自己的建置目錄下各建一個最小專案、編譯，然後呼叫同一個 `gyo_expect_static_assert_failure` 判定。訊息和現在相同（`the control did not compile`、`variant X compiled`、`variant X failed without …`）。
  - D2（未採用）：每個變體一個 `EXCLUDE_FROM_ALL` 的 object library，再用 `WILL_FAIL`＋`PASS_REGULAR_EXPRESSION` 的 CTest 去建它。
  - D1 的理由：判定仍只有 `ExpectStaticAssert.cmake` 一個出口（2026-11-23 收成共用的理由：各寫各的才出漏洞）；`WILL_FAIL` 和輸出比對的先後文件沒寫；D2 讓多個 CTest 同時對同一個 Ninja 建置目錄跑 `cmake --build`，`ctest -j` 下會互相干擾，要再加 `RESOURCE_LOCK` 串起來。
  - 驅動腳本能不能在 `-P` 模式直接呼叫 `try_compile`：文件沒寫清楚 → **實測項 E2**。不能的話，就對每個變體跑一次 `cmake -S <最小專案> -B <目錄>` 加 `cmake --build`（和 `try_compile` 內部做的是同一件事）。
- **拿掉**：5 處的 `try_compile` 呼叫和 `CMAKE_CONFIGURE_DEPENDS`。header 改了不再觸發 configure。
- **契約不變**：control 必須編得過；每個 rejected 變體必須以自己的標記、在靜態斷言失敗的那一行失敗。`ExpectStaticAssert.cmake` 的判定不改，只從 configure 移到測試。
- **突變清單**：靠 configure 失敗殺的那些條（最多 34 條，第 1 步機械判定：用舊 runner 跑，`build_failed` 的輸出含 `CMake Error`／`Configuring incomplete` 的才算），拿掉 `expect_build_failure`，加 `command`（`ctest --test-dir {build} -R ^<label>$ --output-on-failure`），`expect` 不變（訊息相同）。這是改判定的輸入，照第 5 節檢證。
- **三平台**：Windows 的 preset 也是 Ninja（`CMakePresets.json` 的 `base`），MSVC 的 `/Zc:preprocessor /permissive-` 由驅動腳本照現在的寫法帶入。L1 三平台綠才算數（kernel-scaffold 時 `try_compile` 第一次上 Windows 也是這樣判）。

### 4.4 建置設定傳遞（方案 10.5，:694-716 照原樣做）

- `container_run.py`：`--preset`（預設 `test`）、可重複的 `--cache VAR=VALUE`、`--env NAME=VALUE`；`BUILD_DIR` 從該 preset 的 `binaryDir` 推出。三樣記進 plan 檔。
- 清單頂層可省略的 `"build"`（省略＝`test`）；名稱對到設定的表只放 `tests/common/mutation/builds.json`（`test`、`tsan`、`asan`；`ccache` 的設定也放這裡，所有 build 共用）。
- plan 依 `build` 分組，各組自己的 seed（同時只建一個 seed），段只複製自己那組的 seed。
- `run_mutations.py` 讀 `<build-dir>/CMakeCache.txt`，清單要求的 build 在 `builds.json` 裡的每個 cache 變數都要一致，不一致就報錯、不跑；環境變數也由它依 `builds.json` 設。
- 不升清單的 `version`（舊 runner 忽略未知欄位；runner 一律用被測 commit 自己的版本）。

### 4.5 seed 的 CPU 上限（方案 10.2 第 2 點）

- `Limits.seed` 預設的 `cpus` 改成「主機 CPU − 本機檢查的預留 4」（16 CPU 的主機是 12），`--seed-cpus` 照舊可改。本機檢查的 `busy_cpus` 不用改：seed 有了上限，就照上限加總。
- 落地後，方案 10.2 第 2 點的過渡做法（seed 在跑就排隊）就不再需要，同一批改掉那段文字。

## 5. 驗證（改判定的檢證）

1. **新舊各跑一次同一份子集，每條結果相同**（檢證者 Opus／high 看實際資料）：
   - 子集：`Params.hpp` 的突變（configure 重跑的那類）、4.3 要改寫的全部（最多 34 條）、kernel `.cpp` 5 條、`PvpWorld.cpp` 5 條、audio 1 份清單。
   - 舊：master 上的 runner；新：本批的 runner。比較每條的結果，以及總時間、每條的建置秒數、configure 秒數（§2.2 說好的「同一份子集新舊各跑一次時一起量」）、ccache 的命中率（`ccache -s`）。
   - **逐條的對照表放進 evidence**（主會話 12-21）：4.3 改寫的那些突變會被 `merge_step.py rule-class` 列進核對清單，主會話判它們「跟著程式改寫、沒有放寬」的依據就是這份新舊逐條結果。
2. **tsan／asan 清單（6 條）**：新 runner 的結果和佇列卡手動跑的一致。
3. **反例**：故意用 `test` 建置去跑 tsan 清單，要報錯、不跑。
4. **編譯失敗樣本**：L1 三平台綠；把 `ExpectStaticAssert.cmake` 的判定弄壞、把一個樣本的 control 弄壞，各自讓對應的 CTest 失敗（條款突變，跑在 Linux 容器）。
5. **條款突變**（新的 runner 程式）：分段不按檔、段內不排序、`CMakeCache` 不檢查、`--env` 沒傳進容器、seed 沒設上限，各一條，要 killed。
6. **#545 第 6.1 節的驗收**：ccache 落地後，用本機檢查的 Linux 段（4 CPU／8 GiB）量每張新卡的首次建置（#545 的冷建置 1898 s），數字交主會話判 push 關卡要不要從只提示改成擋。

**實測項**（結果寫進 dev_log，決定實作細節，不改上面的檢證）：

- E1：`WILL_FAIL` 和 `PASS_REGULAR_EXPRESSION`（以及 `FAIL_REGULAR_EXPRESSION`）同時設時，結果怎麼判。用一個會失敗、輸出相符的測試和一個會失敗、輸出不符的測試，在 Mac 的 CMake 4.4.3 和 Linux 容器的 CMake 上各跑一次。D1 不依賴這個結果；如果結果和直覺不同，寫進 dev_log 給以後選 D2 的人看。
- E2：`cmake -P` 模式能不能呼叫 `try_compile`。
- E3：測試階段多出來的時間。每次 `ctest` 都會重編樣本（現在只有 configure 時編）。量 L1 三平台 `ctest` 多了多少秒，以及本機檢查多了多少秒；kernel 16 個變體的現況秒數在 configure log 裡有（`message(STATUS … in N ms)`）。

## 6. 主會話的決定（12-21）

- Q1 ccache：A，共用 volume `gyo-ccache`；常駐、上限 5 GiB、算進磁碟式子；各卡的 `CCACHE_BASEDIR` 設對（4.2）。理由：ccache 本來就支援多個程序共用一個快取，磁碟只佔一份，本機檢查也用得到。
- Q2 按檔分段：同意，`PvpWorld.cpp` 那段約 1.3 h 可以接受。
- Q3 編譯失敗樣本：D1。判定只有一個出口，也沒有並行建置共用同一個 Ninja 目錄的問題。
- Q4 方案 §2.2 的條數：在本批 PR 裡一起改，不另發文件更正。

## 7. 完成條件

- 第 5 節 1～6 全部做完、結果在 dev_log 與主 checkout `build/evidence/v8-arch-gyo2-harness-mutation-cost/`；E1～E3 的結果寫進 dev_log。
- 本機檢查、L1 三平台綠；設計審查、純淨 Code Review、檢證、問「合併」前的敵對式檢查都處置完。
- 方案 10.2 第 2 點的過渡文字、§2.2 的條數照實改掉。

## 8. 修訂 1（12-21，實作中，主會話同意）

- **4.4 seed 不分組**：一個 seed 依序建每個 build；`test` 建全部，其他 build 只建它的突變點名的目標（現在是 `gyo_audio_tests`）。sanitizer 清單要整份建置時再改回分組。
- **4.4 建置目錄依 build 名稱**：`build/target/_build/<build>`。`tsan`、`asan` 都用 `test` preset，照 `binaryDir` 推會共用同一個目錄；`test` 的目錄和原來相同。
- **4.5 過渡規則加註、不刪**：seed 有了上限，但各段仍可能排滿主機，「突變容器的 CPU 上限加總＋4 >16 就排隊」仍需要；方案 10.2 第 2 點那段加註落地。
- **2-3 條數**：靠樣本殺的是 27 條（kernel 16、world_asset 10、logging 1），不是「最多 34 條」；其餘 7 條是一般編譯的錯誤，不改寫（各條與理由見 dev_log `docs/dev_logs/2026_12_21_gyo2_harness_mutation_cost.zh-Hant.md`）。
- **E1、E2 的結果**：`WILL_FAIL` 把輸出比對的結果整個反轉，表達不了「必須以這個標記失敗」；`try_compile` 不能在 `cmake -P` 用，所以 D1 的驅動是對一個小專案跑 configure（4.3 的做法照此）。

## 9. 修訂 2（12-21，審查之後，主會話同意）

- **4.2 的 `CCACHE_BASEDIR` 改為不設**（推翻主會話 Q1 A 的「`CCACHE_BASEDIR` 設對、E3 確認」，由主會話收回）。
  - 原因：設了 base_dir，ccache 會把傳給編譯器的原始檔路徑改成相對路徑，`__FILE__` 與 `std::source_location` 變成 `../../../../tests/...`。`tests/common/authority` 的 sources 測試因此失敗：`registered outside the repository root AdvanceSynthetic: ../../../../tests/common/authority/sources_fixture/SyntheticSimulation.cpp`。
  - 重現：用設了 base_dir 的 Mac 本機檢查建置，執行 `cd build/target/_build/localcheck-mac/tests/common/authority && ./gyo_authority_tests --test-case='authority sources:*'`，結果 1 failed。
  - 不設也能命中：Linux 的本機檢查和突變都 clone 在 `/work/src`、建置目錄相同，絕對路徑本來就一樣。E3 照量命中率；命中率低於預期時先回報主會話，不改回去。
- **4.4 與方案 10.5 的介面改為 `builds.json`**：
  - 原本寫的：`container_run.py` 提供 `--preset`、可重複的 `--cache`、`--env`，記進 plan；結果檔另記 `build`，和 `environment` 並列。4.2 的 ccache「經 4.4 的 `--cache`／`--env`」設定。
  - 改成：每個 build 的 preset、cache 變數、環境寫在 `tests/common/mutation/builds.json`；清單用頂層的 `"build"` 指名；`run_mutations.py` 自己核對 `CMakeCache.txt` 並設環境；plan 記 `catalog_builds` 與 `builds`；`summary.json` 記 `builds`（每份清單在哪個 build 跑）。ccache 的設定只寫在 `build/ci/local/local_check.json` 一處，兩個工具都經 `local_check.linux_compiler_cache()` 讀。
  - 為什麼：一份清單該在哪個 build 跑，是清單的性質，不是每次執行的選項；寫在命令列上，每次執行都要記得帶對，而且 `run_mutations.py` 直接執行時沒有人帶。放在資料裡，runner 能自己拒絕不符的建置目錄（第 5 節 3 的反例）。ccache 的設定放一處，本機檢查和突變不會各自漂移。
  - 第 5 節 5 的「`--env` 沒傳進容器」：沒有 `--env` 了，改由 `mc-build-environment-not-set` 守（runner 不設 build 的環境變數時，`test_a_matching_build_runs_with_its_environment` 失敗）。

## 10. 修訂 3（12-21，Linux 驗證之後，主會話同意）

- **5.2 改為「tsan 在 Mac 跑、asan 在 Linux 跑」**：
  - 新 runner 在 Linux 跑 tsan 清單時，5 條的 baseline 都是 `FATAL: ThreadSanitizer: unexpected memory mapping`。
  - 證據：主機的 `/proc/sys/vm/mmap_rnd_bits` 是 32（kernel 7.0.0-44-generic；evidence `linux-host-mmap-rnd-bits.txt`）。gcc-14 的 ThreadSanitizer 在這麼高的 ASLR 熵下找不到可用的記憶體配置，和 runner 無關。
  - 清單的 5 條加 `"platforms": ["darwin"]`（現有機制）。不改主機的 sysctl（系統設定），不放寬容器的 seccomp（安全設定）。
  - 新 runner 那次執行判為 `valid=False`，只因為 tsan 這 5 條；其他 63 條（含 asan 1 條）全部 killed。這 63 條能不能當作有效證據，由檢證者判斷。
- **4.2 補充：共用 ccache 的建置關掉預編譯標頭**（`CMAKE_DISABLE_PRECOMPILE_HEADERS=ON`）：
  - 第一次填快取時，2209 次編譯有 319 次是「Could not use precompiled header」，沒有被快取（evidence `mc-new-ccache-after-seed.txt`；當時沒存檔，從本卡的會話紀錄原樣取回；configure 秒數在 `configure-and-ccache.txt`）。
  - 不採放寬 ccache 的一致性檢查（sloppiness），因為突變判定的正確性不能冒險。
  - Engine 自己的程式沒有 `target_precompile_headers`，PCH 都是依賴庫打開的；`ci-windows` preset 為了快取也這樣做（`CMakePresets.json`，`tests/common/ci/test_workflow_gates.py` 有理由）。
  - 設定寫在 `build/ci/local/local_check.json` 的 `linux.compiler_cache.configure`，由 `linux_compiler_cache()` 交給兩個工具，和 launcher 在同一處。
- **第 5 節 6（#545 6.1 的量測）與 push 關卡**：
  - Linux 已達標。方案的門檻看「ccache 已有內容」的那次，熱建置 283 s；清空快取後的冷建置 1844 s。
  - Mac 還沒量：Mac 新工作樹的首次建置能不能命中 ccache，取決於 `CCACHE_BASEDIR`，而 Mac 的 base_dir 有缺陷（修訂 2），另外處理。
  - `gate.blocking` 維持 false。主會話把「修 Mac base_dir → 量 Mac 新工作樹的首次建置 → 判 `gate.blocking`」併成一項，記進〈後續小事〉。

## 11. 修訂 4（12-21，敵對式檢查之後，主會話同意）

- **4.2 補充：各段只讀共用的 ccache**（`CCACHE_READONLY=1`，只有 seed 寫入）：
  - 各段編的是突變後的原始檔，沒有人會再用。寫進去，大的突變執行會把上限 5 GiB 的快取沖掉，下一張卡的首次建置又變冷建置（`local-check/` 量到熱 283 s、冷 1844 s）。
  - 各段 restore 之後的重建，命中的是 seed 寫入的條目。
- **4.1 補充：seed 與各段把本機檢查的記憶體留出來**：
  - 規則：本機檢查的 CPU 放得下（`build/ci/local/local_check.py` 的 `wait_turn` 只比 CPU，放得下就不排隊、會同時跑），就連它的記憶體（`local_check.json` 的 8 GiB）一起留；放不下，它會排隊，就不必留。
  - seed：預設 12 CPU，本機檢查的 4 CPU 放得下，所以預設 `--memory` = 主機記憶體 − `HOST_MEMORY_GIB`（4）− 8；16 CPU／30 GiB 的主機上是 18 GiB。之前 seed 不設記憶體上限，`-j 12` 編 RelWithDebInfo 加上本機檢查，可能超過主機的記憶體，OOM 可能落在本機檢查上。
  - 各段：預設合計 14 CPU，本機檢查放不下、會排隊，所以預設不變（照舊平分「主機 − 4 GiB」）。用 `--segment-cpus` 要求較小的段時，CPU 放得下，就也留 8 GiB。
- **4.4 補充：classify 在 base 重跑時，清單的 `build` 也要相同**：清單換了建置（例如搬到 asan），它的突變在 base 會在另一個建置下跑、因此 survived，會被誤歸成「base 原本就有」。換了建置的清單不在 base 重跑，歸為 this-change。
- **5.1 補充：方案 10.5「改判定的檢證 1」照做**（之前漏了，宣告也沒寫）：從健檢 H（`b910406cc`）抽 gpu 步驟的清單（render 類）與 command 型清單（sdl），只取兩邊內容相同的突變，用新 runner 重跑比對；記下兩邊的映像與 gcc 版本。
- 條款突變加 8 條：`mc-segments-write-the-cache`、`mc-base-rerun-ignores-build`、`mc-start-drops-the-files`、`mc-plan-without-files`、`mc-start-ignores-the-caches-room`、`mc-seed-takes-the-local-checks-memory`、`mc-segments-take-the-local-checks-memory`、`mc-local-check-always-beside`。後面三條之外的五條，守的是敵對式檢查指出「刪掉也沒有測試會失敗」的接線。
- 不改的（理由寫在 dev_log）：`test` 建置的 CMakeCache 檢查只擋一個方向；Linux 的 seed 照樣建 tsan（修訂 3 已寫明）。

## 12. 修訂 5（12-21，使用者同意在 Mac 補跑 tsan）

- **5.2 的 tsan 證據**（修訂 3 改成在 Mac 跑之後，原本沒有證據；檢證者 6(e) 指出）：
  - 在 Mac 用 `run_mutations.py` 跑 `mutations-tsan.json`，5/5 killed。每條都要求輸出含 `ThreadSanitizer: data race` 才算 killed。
  - 怎麼跑：`bc0bc9c3e`，Apple clang 21.0.0。建置目錄在 scratchpad，跑完刪掉。用 `test` preset，加 `tsan` build 的設定（`-fsanitize=thread`、`GYO_GAMES=`）。只建 `gyo_audio_tests`，6 核。
  - 時間：建置 1 分 45 秒，5 條突變 1 分 26 秒。evidence `mac-tsan-run.txt`、`mac-tsan-build.log`。
  - 和佇列卡以前手動跑的結果一致：audio 各卡的 dev_log 記的都是全部被殺，最近一次是 6/6；`au-ctl-stress-reader-reads-audio-state` 是 1/1。v8-arch-gyo2-sdl-a 之後清單剩 5 條。
  - 跑的時候，原始檔照常被暫時改寫，跑完都還原了，`git status` 是乾淨的。
