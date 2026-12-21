<!-- batch: 2026_12_13_gyo2_container_run_step_environment -->
# 2026-12-13 `container_run.py` 的 runner 環境照 L1 的步驟分開（`v8-arch-gyo2-container-run-step-env`）

Owner：「任務卡」container_run 分段環境（GYO2 重建主會話開出，回報主會話）。分支 `claude/quirky-heisenberg-d2b06d`（從 `gyo2` `e0456d89c` 開），PR #516（draft，開向 `gyo2`）。實作者 Opus 5.5／high（本卡）；設計審查與純淨 Code Review 都是 Opus／high（Fable 暫停）。

## 前提

1. 來源：批次表〈後續小事〉`2b8da6f5b` 那一列的三件：(a) 分段把 GPU 環境套到所有 runner；(b) `sdlg-ml-not-wired` 缺 `platforms`；(c) 一段分到的突變全是本平台跳過時被判 0/0 無效。
2. #488 合併前完整重跑（dev_log `b10ed93fa`，證據主 checkout `build/evidence/pr488-full-fd0b9265d/`）：同一個 volume 上，`SDL_VIDEODRIVER=x11` 時 sdl_window 的兩組案例失敗、`dummy` 時通過（`videodriver-probe.txt`）；window_input 三段基準都 exit 2。
3. L1（`.github/workflows/cross-platform.yml`）的兩步：
   - 「Run CPU, headless and shader tests」：`ctest --preset <preset>`（`CMakePresets.json` 的 `test` 篩 `cpu|shader`），沒有 Xvfb、不設 `SDL_*`；各測試的 `ENVIRONMENT` 屬性由 CTest 套上（`sdl_window.events` 是 `SDL_VIDEODRIVER=dummy`）。
   - 「Run Linux GPU tests」：`ctest -L gpu`，`xvfb-run`、`SDL_VIDEODRIVER=x11`、`SDL_AUDIODRIVER=dummy`、唯一的 Lavapipe ICD、`XDG_RUNTIME_DIR`。
4. `run_mutations.py` 直接執行測試執行檔，不經 CTest，所以 CTest 的 `ENVIRONMENT` 不會套上。sdl_window 的測試在啟動前用 `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")`（一般優先度）自己選 dummy；環境變數優先於它，所以分段一律設 x11 時，這些測試改走 X11 而失敗。

## 做了什麼

- 分類照 L1 的步驟：分段在自己的建置樹上跑 `ctest --show-only=json-v1`，找出每條突變的檢查會重跑哪些 CTest 測試——
  - 沒有 `command`：同一個執行檔（`target`）、doctest 的 case 篩選和 `cases` 有交集的測試（篩選照 doctest 的規則：逗號分開、`\,` 不分、`*`／`?` 萬用、不分大小寫；兩個萬用式有沒有共同的名字用 DP 判，`overlap`）；
  - `command` 裡有 `{exe:NAME}`（第一個；腳本包住執行檔的也算）：同上，篩選取自它後面的 `--test-case=`／`-tc=`；
  - `command` 是 `ctest --test-dir D -R P`：D 裡名字符合 P 的測試；
  - 其他（不點名執行檔的 `{python}`、`{cmake} -P` 腳本）：不對應 CTest 測試。
  其中有測試的 label 符合 `gpu`（照 `ctest -L` 用正規式比）的，就照 GPU 步驟跑（`xvfb-run`＋`gpu_environment`）；其他照 CPU 步驟，環境原樣、不包 Xvfb。兩步都不套 CTest 的 `ENVIRONMENT`（runner 直接跑執行檔，和改之前一樣）。
- 每次 run 的紀錄帶 `tests`：每條突變是哪些 CTest 測試決定了步驟（空＝腳本或沒有測試跑它的執行檔）。`ctest` 列不出測試時，分段停下（不默默全當 CPU）。
- 一份清單在一段裡按步驟各跑一次 runner（CPU 的先），紀錄每次的 `environment`、`ids`、log（`<清單>_cpu.log`／`_gpu.log`）。`judge` 改成：一份清單各次 run 的 `ids` 合起來要正好是計畫給這段的突變、各一次，再逐次讀。`summary.txt` 每行標步驟。
- Lavapipe ICD 的檢查（`gpu_environment`）只在有 GPU 步驟的 run 時做。
- (c) `read_run`：`X/Y killed` 的 Y 為 0 時，只有「沒有任何突變被跳過」才判「0/0: nothing ran」；全部是本平台跳過的 run 照常算。
- (b) `sdl_mutations.json` 的 `sdlg-ml-not-wired` 加 `platforms: ["darwin"]`（檢證見下節）。
- 測試（先寫、舊程式碼上失敗 3 案）：`SegmentEnvironment`（假的 Popen／ctest 跑整個 `segment`：cpu 的 sdl_window 突變不拿 x11、不包 Xvfb；gpu 的照 GPU 步驟；一份清單按步驟分兩次、每條一次）、`CaseFilters`、`ReadRun` 的全跳過、`Judge` 的分步驟與漏／重複。突變：`runner_mutations.json` 加 7 條（`cr-cpu-step-gets-gpu-environment` 等），`cr-zero-of-zero-counts`、`cr-runner-without-xvfb` 的 find 跟著改。

## 改判定的檢證（`sdlg-ml-not-wired` 加 `platforms: ["darwin"]`）

① 守的性質：GPU 裝置接管視窗時呼叫 `KeepComposited`，結果記在狀態上；`gp-frames-compositing` 檢查 Metal 驅動是 `Kept`、其他驅動是 `NotApplicable`（`plugins/sdl_gpu/tests/Pass2DTests.cpp`）。
② 緩的面：Linux 與 Windows 不再跑這條突變（runner 報 skipped，不計入）。
③ 緊的面：無。macOS 照舊跑，判定（`expect` `gp-frames-compositing`）不變。
④ 緩的部分是否仍有別的判定守著：非 Apple 平台編的是 `MetalLayerNone.cpp`（`plugins/sdl_gpu/CMakeLists.txt` 的 `if(APPLE)`），`KeepComposited` 一律回 `NotApplicable`；`GPUDevice.cpp` 的 `state->compositing` 初值也是 `NotApplicable`。拿掉呼叫在這些平台上行為完全相同，是等價突變，沒有可守的差異。真正有差異的 macOS 仍由這條突變與 `sdlg-ml-opaque-kept`／`-always-true`／`-content-view`（都已是 darwin）守。
⑤ 證據：#488 完整重跑 Linux 上這條 survived（`build/evidence/pr488-full-fd0b9265d/summary.txt`）；上面兩個原始檔與 CMake 的分支。

## 驗證

- 本機：`mutation.runner` 的 unittest 80 案通過；`runner_mutations.json` 的 `cr-*` 25/25 killed（新 11 條、改 find 2 條；`-B`；`build/evidence/v8-arch-gyo2-container-run-step-env/local-runner-mutations.txt`）。
- 主機實跑（`docker --context gyo-linux`，主會話排的時段；等 #503 的 seed 結束、#503 的三段已在跑時開跑，開跑前可用 52 GB）：道具 `42a0b0b5e`、head `1ecce7bea`，8 條（window_input 的 sdl_window 3 條＝#488 基準失敗的那組、render target 的 gpu 2 條＋cpu 1 條、phase 的 `gt-unwritten-always`〔`sdl_gpu` 執行檔的 cpu 案例〕、`sdlg-ml-not-wired`），`start --seed-jobs 4 --seed-cpus 4 --seed-memory 8 --segments 2 --segment-cpus 2 --segment-memory 4`、`wait --timeout-hours 2`。
  - seed 建置 27 分（14:22:15～14:49:36Z）。
  - 分類（segment.json 的 `tests`）：sdl_window 3 條 → `sdl_window.events`，cpu；`gt-unwritten-always` → `sdl_gpu.contracts`，cpu；`vs-clip-from-world-own` → `render.visibility`，cpu；`gt-target-not-kept`、`gt-srgb-as-unorm` → `sdl_gpu.targets`，gpu；`sdlg-ml-not-wired` → `sdl_gpu.frames`，gpu。target 清單在 seg1 分成 cpu、gpu 兩次 run。
  - `collect`：VALID，7/7 killed，1 skipped。sdl_window 3 條在 cpu 步驟基準通過、killed（#488 在 x11 下基準 exit 2）。seg0 的 sdl 清單那次 run 只有 `sdlg-ml-not-wired`（skipped），判有效（(c)）。
  - `clean` 後以 label 與名字查容器與 volume，沒有殘留；主機上 #503（`gyo-mut-player-bundle-*`）與 T3 的 seed 沒動。
  - 證據：主 checkout `build/evidence/v8-arch-gyo2-container-run-step-env/`（`run.sh` 是這次的命令；`only.txt`、`plan.log`、`cse-live/`）。
  - 最終道具 `83f1e6813` 只多改了分類的兩處（腳本點名的執行檔、label 用正規式）；這 8 條沒有腳本包住的、label 都是 `cpu`／`gpu`，分類相同，主機沒有再跑一次。
- L1：手動 dispatch run 49121094725（head `83f1e6813`）：`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64` 都 success。之後只改 dev_log。

## 審查

設計審查（general-purpose，Opus／high，範圍 `e0456d89c..1ecce7bea`）與純淨 Code Review（pure-code-reviewer，Opus／high，只給範圍；Fable 暫停）。

| 項 | 出處 | 內容 | 處置 |
| --- | --- | --- | --- |
| 1 | 純淨 1、設計 6 | `ctest` 列舉失敗與「沒有對應測試」都默默當 CPU | 列舉失敗改成分段停下；每次 run 記下決定步驟的測試（`42a0b0b5e`） |
| 2 | 純淨 2 | `case_filters` 與 `run_mutations.py` 同名不同義；`"-tc=" + cases` 繞一圈 | 改名 `doctest_filters`／`doctest_filters_of`，`cases` 直接切（`42a0b0b5e`） |
| 3 | 設計 1 | 腳本包住執行檔的檢查（`{python} -c … {exe:…}`）一律當 CPU | 取命令中第一個 `{exe:NAME}`（`83f1e6813`） |
| 4 | 設計 3 | label 用完全相等比，L1 的 `-L` 是正規式 | 改用 `re.search`（`83f1e6813`） |
| 5 | 純淨 4、設計 7 | 測試的 CTest 清單帶 `ENVIRONMENT` 卻沒人讀；docstring 說「照 CPU 步驟」但 CTest 的 `ENVIRONMENT` 沒套 | 從測試資料拿掉 `ENVIRONMENT`，常數的註解寫明兩步都不套（和改之前一樣）；要套的話列為後續 |
| 6 | 純淨 8 | 測試的 `del os.environ`、迴圈沒有 `subTest`、沒測列舉失敗 | 照改（`42a0b0b5e`） |
| 7 | 純淨 3、設計 2 | 自己模擬 doctest／CTest 的選擇語意（`-tce`、`-ts`、CMake 正規式方言等沒處理） | 不在本卡改：設計審查對照 268 條 `gyo_sdl_gpu_tests` 突變與各腳本包住的測試，目前沒有分錯；改法列為後續 |
| 8 | 純淨 5、6 | 環境規則與 CI 各寫一份；`gpu` 布林旗標 | 不改：「GPU 環境寫在兩處」是〈後續小事〉另一列，本卡不碰；只有兩種環境，旗標夠用 |
| 9 | 純淨 7、設計 5 | 改格式前的 segment.json 讓 `collect` KeyError | 不改：道具在 `start` 時放進 volume，只有升級當下開跑、之後才 collect 的 run 會碰到 |
| 10 | 設計 4 | `estimate` 少估 runner 基準次數 | 列為後續 |
| 11 | 設計 8 | `tests/common/authority_scan/mutations.json` 沒有 `target`／`command`，被選到時 `plan` 就 KeyError（改之前就有） | 列為後續 |

## 後續

- `estimate` 以「清單數 × 段數」估 runner 基準的次數；按步驟分開後，同一份清單在一段裡可能跑兩次，基準次數會略少估。只影響估時。
- GPU 環境在 `container_run.py` 與 `cross-platform.yml` 各寫一份（〈後續小事〉另一列），本卡沒動。
- 分類改由 doctest 自己列舉（`exe <參數> -ltc` 取 case 名的交集），可拿掉 `overlap` 與手寫的篩選解析、語意和 doctest 完全一致；代價是分類時要執行測試執行檔（探針類程式要排除）。另一條路是讓檢查經由 `ctest` 跑，連 `ENVIRONMENT` 一起交給 CTest，但要改 `run_mutations.py`。
- `tests/common/authority_scan/mutations.json`（有自己的 runner）會被 `catalogs_at` 收進來，被選到時 `group()` KeyError。
- commit `83f1e6813` 的訊息混了一個中文詞「腳本」（應為「スクリプト」）；已推送，不改寫。
