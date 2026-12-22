<!-- spec -->
# 機制台帳

會擋人或會提示的規則、hook、關卡，各一列，寫明去留怎麼判。使用者 2026-12-20（harness 卡）：「台帳要如何處理？就是個規則退役條件的記錄那種」→ 同意本卡建議。當初的宣告在冷庫（`python3 tools/cold_lookup.py v8-arch-gyo2-harness-hooks`，第 5 節）。

- **進**：新加會擋或會提示的機制，同一個 PR 加一列。主會話要求在里程碑量的預算（不擋也不提示，例：記憶索引的大小）也收，同樣寫退役條件。
- **出**：每次里程碑逐列清點，結果只能是「留（寫這次的數字）」「提退役（主會話寫進里程碑報告，使用者定）」「改條件（寫理由）」。退役的列不刪，標「已退役＋commit」。
- 里程碑清點的流程與既有規則補列，歸 `harness-process-doc`。

| 機制 | 為什麼加 | 量什麼（從哪裡算） | 退役條件 | 上次里程碑 |
|---|---|---|---|---|
| 本機檢查 hook（push 前確認紀錄；首次建置超過 20 min，現在只提示，見下兩列） | L1 失敗 9／22 是警告閘、49711025604 本機沒跑全 ctest（#528 10.1、10.2） | (1) L1 失敗裡本機檢查該抓的類，分有紀錄／沒紀錄；(2) 擋下與誤擋次數；(3) 降級次數與原因（`build/evidence/local-check/`） | 不自動退役；三個數交主會話判 | — |
| 本機檢查 Mac 段（`-Wshadow`＋ccache；12-20 起擋，主會話判） | MSVC 的 C4456／C4458 佔警告閘 4 次，Mac clang `-Wshadow` 4／4 抓到（#528 10.2） | 首次建置的耗時（每張新卡一次）：12-20 沒有 ccache 時 Intel MacBook 全部目標從頭建 1565 s；裝 ccache 4.14.4 後，快取空的第一張卡 1589 s，**第二張卡（新工作樹、同一 commit）848 s**，命中 950／1097（86.6%），另有 225 次因 SDL3-static 的 precompiled header 無法快取；快取 0.8／5.0 GiB（`build/evidence/v8-arch-gyo2-harness-hooks/ccache/`）。冷快取出現的次數：快取被 LRU 清空後，第一次建置會回到約 26 min，以 `records.jsonl` 的 `mac.seconds` 超過 20 min 的次數數（主會話 12-20）。擋下次數（`records.jsonl` 的 `mac.result`）。**現在 `gate.blocking` 是 false，Mac 段的擋只讓紀錄變成不通過，push 照樣放行並提示** | 不自動退役；首次建置在 20 min 以內才擋（主會話 12-20；`local_check.json` 的 `mac.blocking`）。12-20 第二張卡 848 s → 改成擋。超過 20 min（例：快取被清、大改動）就回到只提示再判。可再縮短：SDL3 的 225 次 PCH 照 ccache 的 `sloppiness` 設定也能快取（未做） | 12-20：848 s |
| 本機檢查 Linux 段（GCC＋警告閘＋全 `ctest -L cpu`，現在只提示） | 警告閘的 GCC 類 5 次、`os.boundary_guard` 回歸（#528 10.1、10.2） | 首次建置耗時（每張新卡一次；12-20 實測 4 CPU／8 GiB 冷建置 1898 s）、增量建耗時（同日 180 s）、「會擋的」次數（`blocks.jsonl` 的 `would_block`）、每張卡 volume 的實際大小（`docker --context gyo-linux system df -v`，里程碑時量；12-20 Docker 資料目錄移到 `/mnt/workload/DataLibrary/volumes`，可用 1T 多，使用者口述） | 不自動退役；**每張新卡的首次建置降到 20 min 以內才從提示改成擋**（主會話 12-20；`local_check.json` 的 `gate.blocking`）。`mutation-cost` 的 Linux ccache 落地後重量一次首次建置再判 | — |
| 本機檢查文件段（12-20 `resident-trim` 起：AGENTS 本身 ≤60 行、連同匯入 ≤18655 bytes） | 文件類檢查原本幾乎不會執行（#528 10.2） | 提示／擋下的次數（同上） | 不自動退役；~~`resident-trim`、`handoff-split`、`process-doc` 都合併後從提示改成擋~~ 12-21 `process-doc`（P7）起擋（`documents.blocking` true；`gate.blocking` 仍 false，所以 push 只提示）。已知影響：文件段查的是整個 tree（HANDOFF 現況行數、〈後續小事〉），L1 不跑文件段，所以 master 若帶著 finding 合併，之後跟上 master 的卡都記成「不通過」；建置的重用看建置結果、不看文件段，修好文件不必重建 | — |
| 壓縮後重新載入（提示 hook） | 壓縮後漏讀紀錄多次（#528 10.5） | HANDOFF「規則對照」裡壓縮後漏讀的列數 | 不自動退役；主會話判 | — |
| 時間盒提示（提示 hook） | 時間盒多次偏到實作（使用者 12-19） | 填了時間盒的工作數、超過 1.5 倍的件數（`build/evidence/local-check/timebox.jsonl`）；工作時間＝hook 時間戳的間隔中 ≤5 min 的加總，5 min 這個上限里程碑時再看要不要調 | 連續兩個里程碑超時 <10% 且樣本 ≥10 件 → 提退役（欄位與規則留在流程文件；#528 10.5） | — |
| 主會話的記憶索引（`MEMORY.md`，repo 外）的大小；上限 15 KB（15000 bytes） | 每個主會話都載入它；12-21 時 35270 bytes，流程類的條目搬進 `card-flow.zh-Hant.md` 後預計約 13 KB（主會話 12-21，使用者核准「照計畫做」） | 里程碑時主會話量它的 bytes | 連續兩個里程碑都在上限內 → 提退役 | — |
| 突變結果台帳與里程碑快照（`tests/common/mutation/ledger.py`；runner 每跑一條追加到 `build/evidence/mutation-history/<分支名>/`，快照在 `tests/common/mutation/history/`） | 使用者 12-19「那要不要加回來？」；`mutation-select` 要用 `killed_by` 縮小選取、里程碑要算漏抓率（#528 10.8；#558） | (1) 兩個快照檔各自的大小，上限 5 MB（10.8 停止條件 1；12-21 第一份 `snapshot.jsonl` 1539212 bytes、`summary.json` 13238 bytes）；(2) 兩次里程碑之間快照 diff 的 gzip 大小，上限 2 MB（停止條件 2，量法由 `ledger.py snapshot` 印出）；(3) 漏抓率（`ledger.py miss-rate`） | 不自動退役；(1) 或 (2) 超過就停、交主會話；`mutation-select` 不再用 `killed_by` 時提退役 | — |
| 突變清單的 `find` 在 HEAD 剛好一次（`tests/common/mutation/catalog_finds.py`；`cross-platform.yml` 的 job `catalogs`，每個事件都跑、gate 要求 success；另有 CTest `mutation.catalogs_at_head`，L1 三平台、本機檢查 Linux 段的 `ctest -L cpu`；合併前 `tools/merge_step.py catalogs` 對合併後的樹再跑一次；12-22 起擋） | 改程式的 PR 沒改清單照樣合併，過期的條目要等下一次選取碰到才報錯：#576 修 5 條、#579 修 4 條（`harness-catalog-find-check-declaration.zh-Hant.md` 第 0、2 節） | job `catalogs` 擋下的 PR 數（其中 L1 沒跑的事件幾次）；其中不是清單過期的（誤擋，例：讀檔或 git 的錯誤）次數；Windows 上 CTest 的耗時（12-22 Mac 0.8 s） | 清單不再用文字 `find` 定位（例：改成由工具從程式產生）時；或連續兩個里程碑擋下 0 次且里程碑全量的 `stale` 0 條時，主會話提退役 | — |
