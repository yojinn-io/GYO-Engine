<!-- batch: 2026_12_13_gyo2_container_run_limits -->
# 2026-12-13 `container_run.py` 的資源上限與命名（`v8-arch-gyo2-container-run-limits`）

Owner：「任務卡」container_run 資源上限與命名（GYO2 重建主會話開出，回報主會話）。分支 `claude/gracious-antonelli-e35fda`，PR #514（draft，開向 `gyo2`）。宣告：[container-run-limits-declaration.zh-Hant.md](../architecture/target/v2/container-run-limits-declaration.zh-Hant.md)（下段，交主會話後直接動工）。實作者 Opus 5.5／high（本卡）。

## 前提

1. 來源：批次表〈後續小事〉「`container_run.py` 的 `start` 沒有資源上限參數」（含 12-13 的補充與 #508 補充）、「主機分段突變沒有包 xvfb-run」。
2. 12-13 各卡用的包裝程式（主 checkout `build/evidence/` 下的 `limited_container_run*.py`、`capped_run.py`）都是改寫 `Docker.output`，讓 `docker info` 回小一點的 CPU／記憶體；`capped_run.py` 另外替 seed 補名字、替 `wait` 加逾時。
3. #488 的 GPU 重跑卡死 23 h（`build/evidence/pr488-gpu-fa4c2d91d/hang-diagnosis/state.txt`）：每段 PID 1 是 `xvfb-run`，底下只有 `Xvfb`，`/work/out` 不存在——`segment` 從沒啟動。

## 做了什麼

- `start`／`classify` 加 `--seed-jobs`、`--seed-cpus`、`--seed-memory`、`--segment-cpus`、`--segment-memory`（`--segments` 原有，`classify` 固定 1 段）。不給就和原本一樣：seed 用「主機 CPU − 2」個 job、不設上限；分段數照每段 2 CPU／4 GiB 算，主機均分給各段。算法收在 `Limits`（frozen dataclass）。`run.json` 多記 `seed`（job 數與上限）。
- 工具開的每個容器都有名字與 label：`gyo-mut-<名稱>-seed`、`-probe`、`-put`、`-copy-<段>`，分段照舊 `gyo-mut-<名稱>-<段>`。只有 seed（要 clone）有網路，其他都 `--network none`。
- xvfb：`segment` 每次跑 runner 時用 `xvfb-run -a` 包住（`runner_command`），環境照 L1 Linux GPU 步驟（`SDL_VIDEODRIVER=x11`、`SDL_AUDIODRIVER=dummy`、只認一個 Lavapipe ICD、`XDG_RUNTIME_DIR`，`gpu_environment`）；分段容器加 `--init`。PID 1 是 `docker-init`，`xvfb-run` 是 `segment` 的子程序。
- `wait --timeout-hours`（`classify` 也有）：到時 `docker stop` 各段、非 0 結束；`collect` 照常判「沒跑完」。
- 測試：`test_container_run.py` 加 `LimitsOfARun`、`StartAContainerRun`（記錄命令的假 Docker，跑完整個 `start`）、`Wait`、`SegmentUnderXvfb`。突變：`runner_mutations.json` 加 10 條（`cr-seed-jobs-ignored` 等）。

## 設計審查

`pure-code-reviewer`（Opus／high，範圍 `e63179b13..4eb5ad428`）8 項，處置表在宣告第 4 節。採用的：撤掉 `start` 的啟動確認（`docker exec` 和段的結束競爭，結果隨時序變）、`Limits` 改 dataclass 與 `is None`、關鍵字參數、help 從常數產生、測試以名字認 probe（`4ba551ec6`）。

## 驗證

- 本機：`mutation.runner` 的 unittest 67 案通過；`runner_mutations.json` 19/19 killed（`-B`、先清 `__pycache__`；`build/evidence/v8-arch-gyo2-container-run-limits/local-runner-mutations.txt`）。
- 主機實跑 1（`docker --context gyo-linux`，主會話排的時段：合計 ≤ 8 CPU／16 GiB；道具是審查前的 `4eb5ad428`）：`origin/gyo2` `906d5cb1b` 的 7 條突變（window_input 3、runner 2、render target 的 GPU 2），`start --seed-jobs 4 --seed-cpus 4 --seed-memory 8 --segments 2 --segment-cpus 2 --segment-memory 4`。
  - seed：`gyo-mut-crl-live-seed`，`NanoCpus=4000000000`、`Memory=8589934592`、`CMAKE_BUILD_PARALLEL_LEVEL=4`、網路 bridge；建置 22 分（05:53:45～06:15:55Z；#488 用 14 job 是 11 分）。
  - 分段：`gyo-mut-crl-live-0／1`，各 `NanoCpus=2000000000`、`Memory=4294967296`、網路 none、`Init=true`；程序樹 `docker-init` → `segment` → `xvfb-run` → `Xvfb`＋runner。寫檔、量磁碟、複製的短命容器都是 `gyo-mut-crl-live-put／-probe／-copy-1`、網路 none。
  - `collect`：VALID，7/7 killed；GPU 的 `gt-target-not-kept`、`gt-srgb-as-unorm` 基點通過、killed（#488 時同一目錄在分段裡基點就失敗）。
  - `clean` 後以 label 與名字查容器、以 label 查 volume，都沒有殘留；主機上別人的 `gyo-perf-hud-restyle`、`ollama` 沒動。
  - 證據：主 checkout `build/evidence/v8-arch-gyo2-container-run-limits/run1/`。
- 主機實跑 2（最終道具 `4ba551ec6`，同樣的 7 條與參數，`wait --timeout-hours 2`）：seed 建置 22 分（06:19:45～06:41:56Z）；分段的資源、網路、`Init`、程序樹與實跑 1 相同；VALID，7/7 killed；`clean` 後無殘留。證據 `run2/`（`run.sh` 是這次的全部命令）。`--timeout-hours` 到時停段的路徑只有單元測試（`Wait`）與突變 `cr-wait-timeout-keeps-running`，主機上沒觸發過。
- L1：手動 dispatch run 49075943976（head `5e4781c0f`）：`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64` 都 success。之後只改 dev_log。

## 後續

- GPU 環境（Lavapipe ICD、`SDL_*`、畫面大小）在 `container_run.py` 與 `cross-platform.yml` 的 Linux GPU 步驟各寫一份（審查第 3 項）。L1 不用 `build/ci/linux-toolchain/Dockerfile`，所以放進映像也不是單一來源；要收成一份得改 CI 的跑法。目前不擋路，只記錄。
- 各卡的包裝程式（`limited_container_run*.py`、`capped_run.py`）可以停用：條件直接寫成 `start` 的參數；`capped_run.py` 的逾時 `wait` 換成 `wait --timeout-hours`。
