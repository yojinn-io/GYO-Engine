<!-- batch: v8-arch-gyo2-ci-macos-optional -->
# 事前宣告：macOS 從必過的 CI 移出（`ci-macos-optional`，2026-12-22）

狀態：**已核准動工**（使用者 2026-12-22，原話「合併，macOS 選配核准動工，量測分支量完後刪掉」，主會話轉達；句中的「合併」指 #585，不是這張卡的 PR）。依據 `64e973329`；Q1-A、Q2-A 由主會話判。行號以 master `416c7c33c` 為準。規則類（`.github/`、`build/ci/`、`tests/common/ci/`、`AGENTS.md`、`card-flow.zh-Hant.md`）：合併等使用者說「合併」。

## 0. 核心與出處

- **使用者的核心**（原話，2026-12-22）：「macos-arm64 做一額設計，如果沒有就不用，不擋整體的job」「macos-arm64 現在沒有真實用戶，build其實也沒有過多的意義。」「照建議，發版不出 macOS 套件，開任務卡」。
- **換成契約**：macOS 沒有 runner 就不跑；沒有任何必過的檢查等它。Windows、Linux 的判定一點都不放寬。
- **屬於底層**（CI）。

## 1. 分類、分工、停止條件

- **上段**：改必過判定與發版內容。
- 模型／檔位：實作是本卡（Opus／high）；設計審查、純淨審查、問「合併」前的敵對式檢查，各一次 Opus／high（這是 Tool，不是 Engine 的機構）；改判定的檢證者 Opus／high。都明示、不繼承。
- **估時**：本卡的工作約 2 h，不含等 L1、等 #585、等核准。
- **大小**：估 1300～1700 行（其中約 630 行是 `l1` job 原樣搬檔的增與刪），低於 2000，不拆。
- **停止條件**（碰到就停下回報）：
  1. 要改 Windows 或 Linux 的任何一個步驟、條件、逾時，才做得到。
  2. 要改 `tests/common/mutation/`（`selection-test-time` 卡在動）。
  3. 要改 GitHub 的 repo 設定。
  4. 改動超過 2000 行，或工作時間超過 3 h。
  5. 第 6 節的驗證 V2 顯示：有一列被取消時 `needs.l1.result` 是 `success`。

## 2. 偵察的結果

### 2.1 誰決定平台清單

`build/acceptance/common/package_contract.py:18` 的 `RELEASE_PLATFORMS`。其他都從它推導，只有一處例外（設計審查找到，見第 3 節第 7 項）：`GyoToolRegistry.cmake` 自己寫死「三個平台都要有 release tool」。

```
RELEASE_PLATFORMS（package_contract.py:18）
├─ ci_scope.platform_matrix（:200）        → L1 的列
├─ ci_scope.github_l1_lookup（:224）       → 沿用 L1 時要看哪幾列
├─ product_registry（:67、:104、:111、:116、:137）→ Quick、Release、Package trial 的列
├─ release_channels.derive_trains（:79-84） → 每條 train 的平台 → 快照與正式發版期望的套件
├─ release_support（:64、:240、:411）、release_pipeline（:49） → 套件、服務檔名與實機證據
└─ go_checks（:140）                       → Go service 封裝哪些平台
```

- `config/games.csv`、`config/tools.csv` 的 `macos` 欄、`checks.json` 與 Go service 的 `platforms`：意思是「這個產品能在哪裡建」，本機 Mac 要用，**不改**。`macos-x64` 現在就是這樣：可以宣告，CI 與發版略過。
- 試改（改這一個常數，再把 `product_registry.py:39-42` 的 assert 放寬成 `TOOLCHAINS` 可以比發版平台多；試完已還原）：列、train、套件都只剩兩平台，不必在別處各寫一次「排除 macOS」。`tests/common/ci` 449 個測試有 7 個失敗、34 個錯誤，除了警告閘的 baseline 那一條，都是測試資料把 `macos-arm64` 當成發版平台（第 5 節）。

### 2.2 其他要查的

| 問題 | 結果 |
|---|---|
| 發版、快照會不會要求 macOS 套件存在 | 現在會（期望的套件＝train 的平台）；常數一改就不要求，而且**多出** macOS 套件會被拒收。已發布的舊版不受影響：快照的清理只看 tag，不看附件；重跑舊 commit 用的是那個 commit 自己的程式 |
| GitHub 的 required checks | 只有 `CI gate`（branch protection；沒有 ruleset）。**不必改 repo 設定** |
| 快取是否由 macOS job 供給別人 | 不是。sccache、下載、shader tool 三種 key 都帶平台或 host |
| `dispatch_report` | 列出名稱以 `L1 / ` 開頭的 job，自然變兩列，不改 |
| 警告閘的 baseline | macOS 的列還要用（獨立 workflow、`local_check` 的 Mac 段），**保留** |
| `local_check` | 讀 `TOOLCHAINS` 的 linux-x64，Mac 段讀 `local_check.json`，不受影響 |
| 帶 `guards` 的突變條目 | 沒有一條守著「三平台」。`gdir-gates-positive-l1-copy` 的 `find` 在 L1 的步驟裡，跟著搬檔改 `file`。`catalog_finds_mutations.json` 的 10 條指向 gate 與 `catalogs`，那些行都不動 |
| 分不到 runner 時 job 的結論 | `cancelled`、步驟 0（run 50963753864、50964492985 的 job 列表），不是 `failure`。gate 讀到的 `needs.l1.result` 則是 `abandoned`（run 49859661973；GitHub 文件沒列這個值），gate 照樣失敗 |

### 2.3 更正：50964492985 不只因為 macOS 失敗

同一個 run 的 `Quick acceptance / toolchain / windows-x64` 也失敗：`mutation.selection` 在 Windows 逾時（120.06 s，上限 120 s）。這張卡做完，這種 run 還是會紅；修它的是 `selection-test-time` 卡。log 在證據目錄。

### 2.4 macOS job 最近兩天的數據

主會話查的，範圍是 `cross-platform.yml` 最近 100 個 run（約 12-21～12-22 05:30Z）；原始資料是證據目錄的 `mac.tsv`、`l1.tsv`。本卡從 `mac.tsv` 重算過件數與時間（中位數主會話算的是 4.1 分，這裡用重算的值），也用 API 核對了失敗的那 2 個 run。「容量不足」是主會話的判讀，本卡沒有逐個查 annotation。

```
已結束的 macOS job 135 個
├─ 成功                 124
├─ 失敗                   2
├─ 跑到一半被取消         2
└─ 沒分到 runner 被取消   7（6 個等了 15～42 分鐘，屬容量不足；1 個約 1 分鐘，被新的 push 取代）

有跑起來的 128 個的排隊時間（建立到開始）：中位數 3.8 分、p90 36.5 分、最長 101.9 分
```

- 失敗的 2 個（run 50766955740 `mutation.runner`、50742289975 `cmake.RuntimeDeployment`），同一個 run 的 Windows、Linux 也在同一個測試步驟失敗。這段期間沒有「只有 macOS 抓到」的失敗。
- **限制**：樣本只有兩天，多半是 harness 的改動，沒有渲染或平台層的功能 PR。它說明 macOS 的等待有多長，**不能**推論 macOS 抓不到獨有的問題。所以留著 `macos.yml`，第 4 節也照樣把放寬的面列成損失。

## 3. 做法

```
RELEASE_PLATFORMS ＝ windows-x64、linux-x64        ← 單一開關
TOOLCHAINS（product_registry.py）仍有三列
│
├─ cross-platform.yml（必過）
│   scope → l1（呼叫 l1.yml，兩列）＋ quick（兩平台）＋ catalogs → gate → 快照
│
└─ macos.yml（選配，新）
    select（TOOLCHAINS 裡不在 RELEASE_PLATFORMS 的列）→ 呼叫 l1.yml
```

1. **`RELEASE_PLATFORMS` 拿掉 `macos-arm64`**，註解寫明它是「必過而且發布的平台」。`product_registry.py` 的 assert 改成 `RELEASE_PLATFORMS ⊆ TOOLCHAINS`、host 必須在 `TOOLCHAINS` 裡。
2. **L1 的步驟搬進可重用的 `.github/workflows/l1.yml`**（`workflow_call`，輸入 `platforms`）。步驟原樣搬，一個字不改；`cross-platform.yml` 的 `l1` 變成呼叫它。
   - 檢查名稱不變：呼叫端叫 `L1`、裡面叫 `${{ matrix.platform }}`，GitHub 顯示 `L1 / linux-x64`（同 repo 的 `Quick acceptance / …` 就是這個形式），沿用 L1 的查詢和 `dispatch_report` 都靠這個名稱。
   - gate 的 `needs`、環境變數、判定腳本都不改。
3. **新的 `.github/workflows/macos.yml`**：
   - 觸發：push 到 master，`paths-ignore: docs/**`；`workflow_dispatch`。
   - `concurrency`：固定一組、`cancel-in-progress: true`。
   - 權限只有 `contents: read`；不出套件、不碰發版、不回寫狀態。
   - 內容就是現在 macOS 的 L1 列：建置、測試、檔案監看關閉的 OS 層、警告閘，並存自己的 sccache 種子。
   - job 顯示 `macOS / macos-arm64`，不叫 `L1 / …`，不會被當成 L1 的列。
4. **列從哪裡來**：`product_registry.py --optional --output` 輸出 `TOOLCHAINS` 裡不在 `RELEASE_PLATFORMS` 的列，不在 workflow 再抄一次 runner 與 Xcode 版本。
5. `build-and-validate.yml` 不改。裡面離線 Metal 編譯的步驟（:110-118）暫時沒有列會跑到，留著：開關轉回去時就要用。

6. `release_pipeline.py` 認「受管附件」的規則從 `RELEASE_PLATFORMS` 改成全部套件平台（`PLATFORMS`）。實作時補的：照原樣只改常數，draft 裡殘留的 macOS 套件會認不出來，不再擋下。

7. 「登記了 release tool 時，每個平台都要選到一個」只套用在 `RELEASE_PLATFORMS`：`product_registry.export_tools` 把清單傳給 `GyoToolRegistry.cmake`。設計審查後補的：不改的話，`tools.csv` 的 `macos` 欄全關時，必過的檢查仍會因為 macOS 失敗（已重現）。Windows、Linux 少了 release tool 仍然是錯誤。

**加回必過**：把 `macos-arm64` 加回 `RELEASE_PLATFORMS`，刪掉 `macos.yml`。只加回、忘了刪時，`--optional` 沒有列可輸出，會報錯說明要刪檔，不會默默不跑。

### 比過的做法

- 只在 gate 放過 macOS：仍要等約 40 分鐘。使用者已選獨立 workflow。
- L1 的步驟在 `macos.yml` 另抄一份：不搬檔、diff 較小，但約 120 行會和 L1 各改各的，而且沒有必過的檢查會發現它們分岔。不採。
- 用環境變數或 repo variable 當開關：gate 的判定會取決於 repo 外的設定。不採。

### 三種結果怎麼看

| macOS 的情況 | 顯示 | 處理 |
|---|---|---|
| 編譯或測試失敗 | `failure`（紅） | 不擋。主會話合併時看一眼，登記〈後續小事〉 |
| 沒分到 runner，或被新的 push 取代 | job 是 `cancelled` | 算「沒跑」，不登記 |
| 通過 | `success` | — |

- **未確認**：整個 run 只有「沒分到 runner」這一種失敗時，run 的結論與 commit 頁的圖示長什麼樣，現有的 run 都混了別的 job，看不出來。判斷以 job 的結論為準。
- **已知的代價**：連續合併時新的一直取代舊的，macOS 可能好幾個 commit 都沒有結果。這是「新的取代舊的」的必然結果。手動觸發也在同一組，會取代正在跑的 master 執行，反過來也是。

## 4. 改判定的檢證（五點）

1. **守的性質**：進 master 的 commit，在必過的平台上建置、測試、封裝都通過；發出去的 train 剛好包含它宣告的每個套件。
2. **放寬的面**（只有 macOS）：
   - (a) macOS 的建置、CPU 測試、警告閘不再擋合併。macos-arm64 是唯一的 arm64 列，所以「跨架構逐位元相同」（`target/determinism.md` 的 (c)）合併前也只剩 x64 在查。舊 commit 若只有 macOS 沒通過，它的 L1 現在可以被沿用。
   - (b) macOS 的 Quick、Release 封裝與安裝驗收、離線 Metal 編譯檢查，CI 不再跑。
   - (c) 快照與正式發版不再要求 macOS 套件；Go service 不再封裝 macOS 版。
   - (d) 只在 `macos` 欄啟用的遊戲或工具，CI 不會封裝它，也沒有 train。現在兩個遊戲、六個工具三欄都啟用。
   - (e) 正式發版不再要求 macOS 的實機證據。
3. **收緊的面**：發版目錄或 draft 裡出現 macOS 套件（含 `macos-x64`），從「期望的」或「不認得」變成「拒收」。Go service 或 `release_evidence` 只寫 `macos-arm64` 時，從合法變成報錯（和 `macos-x64` 現在一樣）；目前沒有產品這樣寫。
4. **放寬的性質由誰繼續守**：(a) 的建置與警告閘：`macos.yml`（合併後、不擋）與 `local_check` 的 Mac 段（push 前，目前只提示；它建的是本機架構，這台 Mac 是 Intel，所以 arm64 的建置只有 `macos.yml` 在查）；(a) 的 CPU 測試：**只有 `macos.yml`**，Mac 段不跑測試。**(b)～(e) 沒有人守**，由使用者「現在沒有真實用戶」「發版不出 macOS 套件」的決定承擔。
5. **Windows、Linux 不變的證據**：gate 與 `CI validation` 的 diff 是零行；`l1.yml` 的步驟和搬之前逐字相同（證據目錄放比對結果）；gate 對 `failure`、`cancelled`、`skipped` 的測試照舊，並加上 `abandoned`；第 6 節 V2。

## 5. 測試與突變

**先寫、先看到失敗**（新的判定）：
- 必過的列剛好是 `windows-x64`、`linux-x64`（寫字面值，不從常數推，否則常數改錯測不到）。
- 選配的列剛好是 `macos-arm64`；沒有選配平台時報錯。
- `cross-platform.yml`、`build-and-validate.yml`、`prepare-release.yml`、`package-trial.yml` 都不引用選配的列或 `macos.yml`。
- `macos.yml`：觸發、`paths-ignore` 和 `ci_scope.DOCUMENTATION_ROOTS` 一致、concurrency、只有讀權限、呼叫 `l1.yml`。
- `cross-platform.yml` 的 `l1` 呼叫 `l1.yml`，名稱組起來是 `L1 / <platform>`。
- train 的平台只有兩個；發版目錄多出 macOS 套件時拒收、不建立 tag。

**既有測試逐類判定**：

| 測試 | 判定 |
|---|---|
| `test_release_channels.py`、`test_release_pipeline.py`、`test_product_registry.py`、`test_go_checks.py` 裡把 `macos-arm64` 當發版平台的資料 | 跟著改寫：「只在部分平台的遊戲」改用單一平台；macOS 改當「可宣告、不發布」的例子（和 `macos-x64` 同一類） |
| `test_workflow_gates.py` 的警告閘 baseline＝`RELEASE_PLATFORMS` | 跟著改寫成＝`TOOLCHAINS`：每個會跑 L1 步驟的列都要有 baseline |
| `test_warning_gate.py` 的三平台字面值 | 不改 |
| `test_workflow_gates.py` 讀 `l1` job 的各條 | 只改讀取的檔（`l1.yml`），斷言不改；「沒有 draft 條件」那條兩個檔都查 |
| `test_archive_package.py` 走訪 `RELEASE_PLATFORMS` 的兩條 | 不改檔；不再涵蓋 macOS 的套件，屬於 (b) 的放寬 |
| 權限清單 | 收緊：加兩個新檔，都只有 `contents: read` |

**條款突變**：新清單 `tests/common/ci/macos_optional_mutations.json`，14 條（macOS 回到必過的列、少掉 Linux 或 Windows、L1 名稱改掉、L1 的列可以自己略過、`macos.yml` 在 PR 觸發、各跑各的不取代、可寫、選配沒有列時不報錯、draft 收下 macOS 套件、macOS 沒有 release tool 就失敗、Linux 沒有 release tool 卻不管）。都是 Python，在 Mac 跑。改動行的自動突變照 card-flow 第 4.3 節。

## 6. 驗證

- V1：`tests/common/ci` 全部、`catalog_finds.py`、條款突變。
- V2：PR 開成 draft 後，在分支手動觸發一次 Cross-platform CI，跑起來後取消，看 gate 讀到的 `L1_RESULT` 不是 `success`、gate 失敗。順便確認檢查名稱是 `L1 / linux-x64`、`L1 / windows-x64`。結果（run 50986172370）：`L1_RESULT` 是 `cancelled`，gate 失敗，名稱相符。那次兩列都被取消。補做「只有一列被取消」（run 50993625586）：linux-x64 成功後取消，windows-x64 是 `cancelled`，`L1_RESULT` 是 `cancelled`，gate 失敗。沒分到 runner 的那種看搬檔前的 run 49859661973：讀到 `abandoned`，gate 也失敗。
- V3：最後一輪 L1 的 job 列表裡沒有任何 macOS。
- V4（合併後，主會話或我做）：master 的 push run 沒有 macOS job；`macos.yml` 手動觸發一次。`workflow_dispatch` 要檔案在預設分支才能用，合併前測不到。
- 本機檢查（Mac 段、Linux 段）跑之前先問主會話。

## 7. 規則與文件

**等 #585 合併後才動**（它也改這幾份）：`card-flow.zh-Hant.md`、`HANDOFF.md`、`harness-mechanism-ledger.zh-Hant.md`、`rebuild-batch-plan.zh-Hant.md`。

- `AGENTS.md` 第 3 節
  - 前：`振る舞いは、外から確かめる Test と、三つの Platform の CI で確かめる。`
  - 後：`振る舞いは、外から確かめる Test と、Windows と Linux の CI で確かめる。macOS の CI は選択で、合併を止めない。`
- `card-flow.zh-Hant.md`
  - 第 1 節的圖、第 8 節的表：「L1 三平台」→「L1（Windows、Linux）」。
  - 第 2 節〈驗證〉：「L1 只有三平台」→「L1 是 Windows、Linux 兩個必過平台」。
  - 第 4.2 節第一條 → 「必過的只有 linux-x64、windows-x64。macos-arm64 是選配：`macos.yml` 只在 master 有程式改動時跑（也可手動觸發），不擋任何必過的檢查；job 是 `cancelled` 算沒跑，`failure` 才是真的失敗。」
  - 第 5.2 節：「L1 三平台整套重跑」→「L1 整套重跑」。
  - 第 5.3 節第 7 步加一項：看 `macos.yml` 的 job 最近一次有結論（`success` 或 `failure`）的結果，`failure` 就登記〈後續小事〉。
- 機制台帳：加一列（macOS 選配 CI）。量：里程碑之間 `failure` 裡真正的 macOS 問題有幾個。退役條件：連續兩個里程碑都是 0 → 提退役，由使用者定。`find` 檢查那一列的「L1 三平台」跟著改。
- 〈後續小事〉：「object_connect 的 macOS Quick 冷建置可能異常」→ 不做（CI 不再跑 macOS Quick）。`object_fps_pvp.client.4` 在 macOS 逾時的那一列保留，它現在只會出現在 `macos.yml`。
- `docs/releasing.ja.md`、`docs/releasing.zh-Hant.md`：平台表、列數、附件數、下載範例。
- `docs/architecture/target/determinism.md`：平台段把三個 CI 平台寫成 L1 平台，改成兩個必過平台加選配的 arm64；其他寫「三個平台」的兩處跟著改（主會話核可在這個 PR 改）。
- HANDOFF 決定列：`v8-arch-gyo2-1222-macos-optional`。
- 封存檔、舊宣告、已合併的紀錄不改。

## 8. 順序

```
主會話審宣告 → 動工前核准
└─ 測試先紅 → 常數、l1.yml、macos.yml → 全綠 → 條款突變
   └─ AGENTS、releasing 兩份 → draft PR → V2
      └─ 設計審查＋純淨審查 → 處置
         └─ #585 合併 → 跟上 master 一次 → card-flow 等四份
            └─ 本機檢查（先問）→ 最後一輪 L1（V3）
               └─ 敵對式檢查 → 問「合併」→ V4
```

## 9. 已定的項目

沒有要使用者決定的。主會話 2026-12-22 判：
- **Q1-A** L1 的步驟搬進可重用的 `l1.yml`←選（比過 B：在 `macos.yml` 另抄一份）。
- **Q2-A** `macos.yml` 只跑 L1 那一列←選（比過 B：連封裝與安裝驗收也跑，會多佔 3 個 macOS job，接近現在會堆積的量）。

待開卡：沒有。
