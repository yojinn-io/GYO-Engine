<!-- batch: 2026_12_01_gyo2_ci_download_retry -->
# 2026-12-01 CI 下載的重試與快取（`v8-arch-gyo2-ci-download-retry`）

Owner：CI（GYO2 重構主會話開的任務卡）。分支 `claude/gyo2-ci-download-retry`（開向 `gyo2`，draft PR #408）。模型／檔位：Opus 5.5／主會話繼承（沒有開子 agent）。

## 為什麼

12-01 一天裡 CI 從 GitHub 下載東西偶發失敗大約 7 次，測試還沒開始就紅，每次 `gh run rerun --failed` 都會過。批次表待辦「CI 的「Provision the pinned toolchain…」下載 sccache…偶發失敗」就是這件事（那列由主會話更新）。

| 下載 | 失敗訊息 | 例 | 原因 |
| --- | --- | --- | --- |
| sccache v0.18.0（native-setup，`Invoke-WebRequest -MaximumRetryCount 3 -RetryIntervalSec 5`） | 「The request message was already sent. Cannot send the same request message multiple times.」 | 46556561910 L1 macOS、46572705600 Quick toolchain windows、46644711702 Quick object_fps_pvp macOS／linux | 內建重試把已送出的 request 再送一次，第一次失敗後馬上丟這個例外。log 上從開始到失敗只有 1～7 秒，一次也沒等 5 秒的間隔：等於沒有重試 |
| FetchContent 的 libunibreak 8.0.1（GitHub release asset） | 「Each download failed!」status_code 22，curl log 是 `HTTP/1.1 618 jwt:expired` | 46632360158 L1 macOS、46644711702 Quick object_connect macOS | CMake 只重試 curl 代碼 6、7、8、15、28、35（連線類，`Modules/ExternalProject/download.cmake.in` 的 `download_retry_codes`）；HTTP 錯誤（22）直接把那個 URL 加進 skip 清單，configure 失敗 |

## 參考了什麼

- actions/runner-images 的 `Invoke-DownloadWithRetry`（`images/windows/scripts/helpers/InstallHelpers.ps1`）與 `download_with_retry`（`images/ubuntu/scripts/helpers/install.sh`）：自己寫迴圈，每次都是新的 request，固定間隔（30 秒、20 次），印出每次失敗的原因，404 就停。它也沒有用 `-MaximumRetryCount`。
- curl 的 `--retry`／`--retry-all-errors`（7.71.0 起）：HTTP 錯誤只有配 `--fail` 才算傳輸失敗、才會重試；重試是整個傳輸重來（包含 redirect，所以 release asset 會拿到新的簽章 URL）。`--silent` 會把「Will retry」的警告也藏起來，改用 `--no-progress-meter`（本機 curl 8.7.1 實測）。
- CMake 4.4 的 `FetchContent.cmake`（直接 population，CMP0168，本專案 `cmake_minimum_required(3.30)`）：下載目錄固定是 `${FETCHCONTENT_BASE_DIR}/<name>-tmp`，註解寫明是為了 `cmake --fresh` 後也能重用。`download.cmake.in`：檔案已存在且雜湊相符就跳過下載，不符就刪掉重下。
- 本機實驗（CMake 4.4.3）：libunibreak 的壓縮檔留在 `_deps/libunibreak-tmp/libunibreak-8.0.1.tar.gz`；把它放進新的建置目錄再 configure，`--log-level=VERBOSE` 印出「File already exists and hash match (skip download)」，沒有下載進度。

比過、沒做的：

- 加第三方的重試 Action（例如 `nick-fields/retry`）：卡片規則不加新的第三方 Action，也不需要。
- 改每個 `FetchContent_Declare`（多個 URL、自訂 `DOWNLOAD_DIR`）：要改十多個 Engine／Plugin 的 CMake 檔來處理 CI 的網路問題；CMake 的多 URL 也會在 HTTP 錯誤後跳過同一個 URL。
- CMake 的 dependency provider（`CMAKE_PROJECT_TOP_LEVEL_INCLUDES`）攔截 `FetchContent_MakeAvailable`：要自己做 population，太重。
- 從 CMake 檔解析 URL 與雜湊、在 configure 前先下載：釘選會有兩個來源。
- 把 `cmake --build` 也包進重試（涵蓋 host 工具在 build 時的下載）：重試的 build 會把 warning gate 讀的 `build.log` 寫兩遍。

## 做了什麼

- **sccache**（`.github/actions/native-setup/action.yml`）：`Invoke-WebRequest` 換成 curl `--fail --location --no-progress-meter --connect-timeout 30 --retry 4 --retry-delay 10 --retry-all-errors`（最多 5 次、間隔 10 秒）；失敗時 throw 的訊息帶 URL 與 curl 的結束碼。雜湊驗證照舊（還原的壓縮檔也驗）。版本表與雜湊搬到新的步驟「Name the pinned downloads」，因為 key 要在下載前算好。
- **FetchContent**：新增 `build/ci/common/download_retry.py`。L1 與 Quick 的 configure、core baseline 的 configure 都經過它：輸出含 CMake 的「Each download failed!」或「Failed to clone repository」時，最多跑 3 次、間隔 15 秒，每次重試以 `::warning::` 印出 CMake 給的原因（URL、status_code、status_string、HTTP 碼）；其他失敗立刻回傳原本的結束碼。已完成的下載在重跑時照雜湊跳過，只重下失敗的那個。
- **快取**：sccache 的壓縮檔（`build/target/_build/_downloads`）與該列 preset 的 `_deps/*-tmp` 放進一筆 `actions/cache`。Key：`downloads-v1-<platform>-<preset>-<sccache 名稱>-<SHA-256 前 16 碼>-fetchcontent-<宣告 FetchContent 的 CMake 檔的 git blob digest>`；宣告檔用 `git grep -l FetchContent_Declare` 找，新加的宣告檔自動算進去。沒有 restore-keys，所以一筆只裝一組釘選。native-setup 只還原；L1 在 configure 成功後、沒命中時儲存（不分分支）；Quick、trial、Prepare Release 只讀。core baseline 自己的建置目錄不放：那次建置要檢查 `_deps` 裡沒有 SDL（`plugin_removal.py check`），不能讓還原的目錄影響判定。
- **測試**：新增 `tests/common/ci/test_download_retry.py`（6 案；子程序印出 CMake 實際的失敗文字，確認重試後成功、到上限失敗、git clone 也重試、其他失敗不重試）。`test_workflow_gates.py` 照新的形狀改：configure 前面多了 `download_retry.py`；L1 的 `actions/cache/save` 從 1 個變 2 個（編譯快取仍只在 default branch 存，檢查沒放寬；新增下載快取的條件、路徑、位置）；native-setup 的輸出清單與步驟順序；版本表在「Name the pinned downloads」。
- **文件**：`docs/releasing.zh-Hant.md`、`docs/releasing.ja.md` 第 6 節加「釘選的下載」「下載重試」兩條。

沒改：釘選的版本、下載的內容、雜湊驗證、編譯快取與 host 工具快取。

## 沒涵蓋的下載

- Host 工具（shader tool 的 ExternalProject）在 `cmake --build` 時才下載，只在 host 工具快取沒命中且 `Dependencies.cmake` 的釘選改了時發生；只有 CMake 自己的連線錯誤重試。
- core baseline（Linux）的 FetchContent 不進快取，每次都下載；有 `download_retry.py` 的重試。
- `apt-get`（Linux 依賴）、`actions/setup-go` 的下載、`actions/checkout` 的 LFS：不在這張卡的範圍，12-01 也沒失敗過。

## 驗證

- 本機：`python3 -m unittest discover -s tests/common/ci` 300 個 OK。
- CI：見下面「L1」與「在 CI 模擬下載失敗」。

## L1

- dispatch run 46658225522（head `e8420aac`）：linux-x64、windows-x64、macos-arm64 都 success，CI gate success。scope job 的 `unittest discover`（含新的 6 案）通過。
- 三個平台都是「Cache not found for input keys: downloads-v1-…」→ 下載 → configure 成功 → 「Cache saved with key: downloads-v1-…」，每筆約 46～47 MB。Annotation 只有既有的兩種 notice（warning gate 的基準高於實際、macOS runner 排隊），沒有新的 warning。

## 第二次 dispatch（快取命中）

- run 46668056163（head `e9c9ac68`，只多 dev_log）：三個平台都 success，CI gate success。
- 三個平台都是「Cache restored from key: downloads-v1-…」、「Using the restored sccache-v0.18.0-….tar.gz.」，「Save the pinned downloads」skipped（已命中，不存）。
- Windows、macOS 整個 job 的 `[download N% complete]` 是 0 行；Linux 的 379 行全部在 core baseline 的步驟（設計上不快取），主 configure 是 0 行。
- Annotation 只有既有的兩種 notice。

## 在 CI 模擬下載失敗

臨時分支 `claude/gyo2-ci-download-retry-probe`（不合併，看完就刪）上放兩個故意的失敗：sccache 下載前先用同樣的 curl 選項（`--retry 2 --retry-delay 2`）抓一個不存在的 asset；libunibreak 的 URL 換成不存在的檔名。dispatch run 46658573406（看完 L1 與部分 Quick 後取消）：

- curl：三個平台都是 3 次嘗試、每次印出原因與「Will retry in 2 seconds」（Windows 是「Retrying in 2 seconds. 1 retry left.」），結束碼 22／56；之後真正的 sccache 下載照常成功。curl 版本：Linux 8.5.0、macOS 8.7.1、Windows 8.21.0（Schannel）。
- configure：L1 三個平台與 Quick（`build-and-validate.yml`）的 configure 都是 `##[warning]Attempt 1/3 …`、`Attempt 2/3 …`、間隔 15 秒、`##[error]A dependency download failed in all 3 attempts: …` 後失敗。Warning 全文例：`Attempt 1/3 failed to download a dependency (error: downloading 'https://github.com/adah1972/libunibreak/releases/download/libunibreak_8_0_1/gyo-probe-missing-libunibreak-8.0.1.tar.gz' failed; status_code: 22; status_string: "HTTP response code said error"; The requested URL returned error: 404); running the command again in 15 s.`
- Linux 的 core baseline configure 也照樣重試 3 次。
- 第一次探測（run 46658339080）在 scope job 被 `test_workflow_gates.py` 擋下：探測多加的 `--delay 5` 改了 configure 的形狀。拿掉後重跑。
- 模擬不到的：「失敗一次、重試後成功」。GitHub 上沒有能安全地只失敗一次的 URL；這段由 `test_download_retry.py` 的子程序案例驗證（scope job 每次都跑）。

## 從 log 看重試有沒有跑

- sccache（步驟「Provision the pinned toolchain and compiler cache」）：`curl: (22) The requested URL returned error: …` 後接 `Warning: Problem (retrying all errors). Will retry in 10 seconds. N retries left.`；用了快取時印 `Using the restored sccache-….tar.gz.`。
- configure：`##[warning]Attempt k/3 failed to download a dependency (…)`；重試後成功印 `Download retry: attempt k/3 succeeded.`。
- 快取：`Cache restored from key: downloads-v1-…`（native-setup）與 `Cache saved with key: downloads-v1-…`（L1 的「Save the pinned downloads」）。命中時 configure 不再出現 URL 下載的 `[download N% complete]`（git 的相依仍會 clone）。
