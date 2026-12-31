<!-- batch: old-architecture-target-v2 -->
# 事前宣告：`container_run.py` 的資源上限與命名（`v8-arch-gyo2-container-run-limits`）

更新：2026-12-13。Owner：GYO2 主會話開的任務卡。**狀態：宣告交主會話後直接動工（工具改動，下段）**。
來源：批次表〈後續小事〉兩列——「`container_run.py` 的 `start` 沒有資源上限參數」（含 12-13 的補充）、「主機分段突變沒有包 xvfb-run」。

## 0. 分段、時間估計

- 程式：`origin/gyo2` `e63179b13`。
- **分段：下段**（只改合併前完整重跑的工具；不動突變的選取、判定與分類規則）。實作者：本卡（Opus／high）。設計審查：`pure-code-reviewer`（Opus／high）。
- **時間估計**：約 5 h——工具 1.5、單元測試與工具自己的突變 1、主機實跑 1（大部分是等）、文件與 dev_log 0.5、審查與 L1 1。超過 1.5 倍（7.5 h）或單一問題超過 2 小時就停下回報。

## 1. 先用例子講

12-13 主會話給 #508 的條件是「seed 2 個 job，一段，`--cpus 2 --memory 4g`」。現在 `start` 只看 `docker info`，所以卡片得寫包裝程式讓 `docker info` 回「4 CPU／8 GiB」，三件事（seed 並行數、seed 上限、分段數與每段資源）一起被這個假數字帶著走。做完以後直接寫成：

```
container_run.py start --name X --seed-jobs 2 --segments 1 --segment-cpus 2 --segment-memory 4
```

## 2. 做法

1. **`start` 與 `classify` 的參數**（不給就和現在一樣）：
   - `--seed-jobs N`：seed 建置的並行數（現在固定「CPU − 2」）。
   - `--seed-cpus X`、`--seed-memory G`：seed 容器的 `--cpus`／`--memory`（現在沒有上限）。
   - `--segments N`（已有）、`--segment-cpus X`、`--segment-memory G`：每段的資源；給了就用它，分段數的上限也照它算（主機放得下幾段：`(CPU − 2) ÷ 每段 CPU` 與 `(記憶體 − 4) ÷ 每段記憶體` 取小）。不給就照現在：分段數照每段 2 CPU／4 GiB 算，再把主機均分給各段。
   - `classify` 的單條重跑照樣用這些參數（現在固定一段、拿整台主機）。
   - 算法抽成不碰 Docker 的函式，單元測試直接測。
2. **命名與 label**：工具開的每個容器都取 `gyo-mut-<名稱>-…` 的名字、帶 `gyo.mutation.name=<名稱>` 的 label，`clean` 收得到：seed（`-seed`）、量磁碟（`-probe`）、寫檔（`-put`）、複製（`-copy-<段>`）。只有 seed 要 clone，所以只有 seed 有網路；其他短命容器一律 `--network none`（分段本來就是）。寫進工具開頭的說明。
3. **xvfb-run（併做）**：分段容器裡由 `segment` 自己在每次跑 runner 時用 `xvfb-run -a` 包住，而不是讓 `xvfb-run` 當 PID 1（12-12 卡死 23 h 的形狀：PID 1 只剩 `xvfb-run`＋`Xvfb`）；分段容器另加 `--init`。環境照 L1 Linux GPU 步驟（`cross-platform.yml` 的 `SDL_VIDEODRIVER=x11`、`SDL_AUDIODRIVER=dummy`、只認一個 Lavapipe ICD、`XDG_RUNTIME_DIR`）。`wait` 加 `--timeout-hours`：到時 `docker stop` 各段並以非 0 結束，`collect` 照常判成「沒跑完」。~~`segment` 一開始就寫 `segment.json`，`start` 最後確認每段都寫出來了~~（設計審查後撤回：`docker exec` 和段的結束競爭，同一個錯誤會因時序得到不同結果；段沒跑完由 `collect` 判、段卡住由 `wait --timeout-hours` 停，見第 4 節）。
   - 主機實跑驗不了 GPU 突變的話，這一項拆回〈後續小事〉，寫明原因。
4. **不做**：不改選取（`select`）、判定（`judge`／`read_run`）、分類（`classify`）的規則；不改映像。

## 3. 驗證

- 單元測試（`test_container_run.py`，不啟動 Docker）：參數不給時的算法和現在一樣；各參數分開生效；seed／probe／put／copy 的命令帶名字與 label、只有 seed 有網路；segment 的 runner 命令有 xvfb-run 包住。
- 工具自己的突變（`runner_mutations.json`，D184：新加的、`find` 在改動範圍內的）：本機跑，`-B`、先清 `__pycache__`。
- 主機實跑（`docker --context gyo-linux`，先找主會話排時段；不 bind mount、不碰別張卡的容器）：一個小範圍（約 5 條 CPU 突變＋2 條 GPU 突變），帶上限參數跑 start → wait → collect → clean，確認：`docker ps` 只見 `gyo-mut-` 名字、`docker inspect` 的 `NanoCpus`／`Memory` 合參數、seed 的 `CMAKE_BUILD_PARALLEL_LEVEL` 合 `--seed-jobs`、GPU 突變判定有效、`clean` 後 label 查無殘留。證據放主 checkout `build/evidence/v8-arch-gyo2-container-run-limits/`。
- L1。

## 4. 設計審查（2026-12-13，`pure-code-reviewer` Opus／high，範圍 `e63179b13..4eb5ad428`）

| 指摘 | 處置 |
|---|---|
| 1 `start` 的啟動確認與段的結束競爭，結果隨時序變；和 `collect` 重疊 | 採用：撤掉確認；`segment` 先定環境再寫 record（`4ba551ec6`） |
| 2 `Limits` 手寫值物件、用 `or` 判未指定；沒有輸入檢查 | 前兩項採用（frozen dataclass、`is None`）；輸入檢查不加（AGENTS §3 不加防誤用的守衛） |
| 3 GPU 環境（ICD、`SDL_*`、畫面）在工具與 CI 各寫一份 | 不採用：L1 不用這個 Dockerfile，放進映像也成不了單一來源，且改映像要在主機重建；兩份都照 `cross-platform.yml` 的 GPU 步驟 |
| 4 預設時 fit 用 2 CPU／4 GiB、分配用均分 | 不採用：這是現在的預設行為，宣告要求不變；docstring 寫明每一軸的規則 |
| 5 `resource` 的 part 混用段號與角色字串 | 不採用：分段的容器與 volume 名 `gyo-mut-<名稱>-<段>` 是各卡腳本與筆記已在用的名字 |
| 6 位置布林、help 寫死數字 | 採用：`network` 以後改關鍵字參數；help 從常數產生 |
| 7 測試以完整 shell 字串認 probe；`segment()` 傳 `env` 沒測 | 前者採用（改用名字認）；後者由主機實跑的 GPU 突變確認（第 3 節） |
| 8 突變目錄的 `command` 重複 | 不採用：目錄格式的事，不在本卡範圍 |
