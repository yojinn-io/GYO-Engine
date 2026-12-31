<!-- batch: old-architecture-target-v2 -->
# 研究：突變量過大怎麼處理（`v8-arch-gyo2-mutation-volume`）

更新：2026-12-19（修訂 0）。研究卡由 GYO2 主會話（架構師）開出，和「任務卡」harness 調整（PR #528）一起做。**本卡只研究：不改工具、不改規則檔、不改 #528 的檔案。** 結論要併進 #528 的方案，由 harness 卡改它自己的方案檔。

根據：
- 使用者 2026-12-19。原話：「這樣跑也不是辦法呀，量太恐怖了」「開張研究卡去處理這個突變過多的問題，也聯合harness卡做，這個也是我們修改harness的方向」。
- HANDOFF `v8-arch-gyo2-1217-mutation-principle`（使用者 2026-12-17）：每 PR 只跑改動處；改動檔案上的既有突變改成搬 master 前做一次健檢。
- harness 方案 `docs/architecture/target/v2/harness-adjustment-proposal.zh-Hant.md`（PR #528，分支 `claude/gyo2-harness-2ad0c4`）§2.1 `harness-mutation-select`：把每 PR 的選取寫進工具。本卡補它沒處理的三件：全量健檢還要不要做、每條突變的成本、清單的總量。

基準：`gyo2` `1061632d7`。GYO 的檔名與行號照這一版，本機量測也在這個 commit 上做（本卡 worktree 的 HEAD）。
量測的腳本與原始輸出放在主 checkout 的 `build/evidence/v8-arch-gyo2-mutation-volume/`（git 不追蹤）。各節引用的檔名都指這個資料夾裡的檔。

外部資料都讀公開文件，沒有 clone。四個讀文件的 agent 都用 Opus／medium，每一條都附出處。沒拿到的會寫明「未取得」。

---

## 0. 結論先講

1. **每條突變的時間幾乎都花在建置，不在測試。** 本機實測（第 3 節）：
   - kernel 的 `.cpp` 突變：建置 4～12 s，測試 0.5～0.6 s。
   - kernel 的 header 突變：要重編 31 個 object，約 190 s wall，測試 0.6 s。
   - game 的 `PvpWorld.cpp` 突變：編一個 TU 要 63 s，測試 1 s。
   所以第 2 項的「縮小測試範圍」在我們這裡省不到時間：89% 的突變已經有 `cases`，測試本來就只跑 1 s 上下。
2. **最大的浪費在工具，不在清單：「換檔重編」。** runner 把檔案還原後並不重建。如果下一條突變改的是別的檔，這次建置就得連上一條還原的檔一起重編。
   - game 健檢的 Linux log：同一個檔連續兩條，中位數 23 s；換了檔，中位數 68 s。
   - 1199 條裡有 808 條是換檔，佔 21.5 segment-h 中的 15.1 h。
   - 原因是 `split()` 按 (catalog, id) 輪流發給各段，每段裡約 70 個檔交錯。
   - 改法：按檔案分段並在段內排序，或加 ccache。推算 game 可以省 40% 左右。這兩個改法都不改變判定。
3. **增量歷史（結果台帳）可以取代「搬 master 前一次跑完全部」，但省不了大半。** 用 git 歷史試算，3 天內就有 48%～66% 的突變相關檔案動過（第 2 節）。
   成熟工具（PIT、Stryker）只追蹤「被突變的單位＋測試」，不追蹤測試會走到的其他程式，而且明寫這是假設。Dextool 用資料庫存結果，再定期重測最舊的。
   建議照 Dextool 的做法：建一份結果台帳，用 Linux 主機的空檔輪流重測（rolling），不再搬 master 前一次跑 26 h。
4. **mutant schemata（把突變編進同一個 binary）現在不做。** Mull 只支援 Clang，只有固定的運算子，表達不了我們的文字替換（`find`／`replace`）。L1 的 Linux 用 gcc-14。
   Dextool 的 source schemata 在 header 上常編不過，而我們有 597 條 header 突變。另外有一部分突變是編譯期的（`expect_build_failure`、concept／`static_assert`），切不到執行期。
5. **Google 的做法（只在 review 時，對改動行產生少量突變，不跑全量）我們已經在用一半**：harness 的 `change` scope。差別在於他們的突變是自動產生、看完就丟；我們的突變有 `guards`，是精選過的契約守衛，性質更接近回歸測試。所以我們需要台帳，他們不需要。
6. **清單本身：** 6098 條裡有 26 組 `file`／`find`／`replace` 完全相同。其中 1 組是 ASan 版刻意重複，其餘 25 組照 README 基準 1 應該用「合わせ方」合併（前一個 case 會中斷執行時才保留兩條）。另有 430 組「同一段 `find`、不同 `replace`」（950 條）。
   歷史資料只有 1 例兄弟突變的結果不同（`pvp-tp-judge-own-set`），所以不建議一刀切成「一段一條」。要不要退役、退多少，要逐條讀程式判斷，開成一張清單盤點卡（第 5 節）。
7. **Linux 並行：** 段數是 min(CPU 7, 記憶體 6, 磁碟 5) = 5。把磁碟的限制拿掉，最多變成 6 段（+20%）。效益最小，排最後。
8. **kernel-rest 要不要提前停：** 已中途回報主會話（12-19）。沒有找到「可以不跑」的依據；跑完可以當台帳的第一份基準。

---

## 1. 現況與量

| 項目 | 數字 | 出處 |
|---|---|---|
| 清單 | 93 份、6098 條（game 1204、kernel 818、orchestration 324、net 299…） | `cat_stats.py`（evidence） |
| 有 `cases` | 5435（89%）；`command` 533；只有 `target` 112；都沒有 18（authority_scan） | 同上 |
| header 突變 | 健檢 kernel-rest 4876 條裡 597 條；`Params.hpp` 86、`RegisterStateMachine.hpp` 52 | `gyo2-health-kernel-rest/plan.json` |
| 健檢 game | 1204 條、5 段、21.5 segment-h（約 4.5 h wall）；1 survived、1 wrong_failure，都是清單維護 | `gyo2-health-game/summary.txt`、`v8-arch-gyo2-mutation-queue/gyo2-health-game-classification.md` |
| 健檢 kernel-rest | 4876 條；主會話量到 3.7 h 完成 847 條，外推剩約 18 h（**未驗證**，各清單速度不同） | 主會話 12-19 |
| Linux 主機 | 16 CPU、30.6 GiB、建置樹 16.3 GiB、seed 後剩 83.7 GiB → 5 段 | `gyo2-health-game/run.json` |
| 歷來 Linux 結果 | 有紀錄的 3506 條裡，曾 survived 的 13 條 | 全部 `build/evidence/*/summary.json` |

一條突變怎麼跑：`run_mutations.py:175-199` 改檔 → `cmake --build --target T`（`:136`）→ 跑 T（帶 `-tc=cases`）→ 還原原始檔（`:191`，**還原後不建置**）。全部跑完才重建一次（`:201-203`）。

---

## 2. 增量歷史：能不能取代「搬 master 前全量」

### 2.1 別家怎麼做

| 工具 | 存什麼 | 什麼時候沿用舊結果 | 測試會走到的其他程式改了，抓得到嗎 | 出處 |
|---|---|---|---|---|
| PIT history | 每條結果；被突變的 class、它的 superclass 與 outer class、測試 class 的變化 | killed：被測 class 與殺它的測試都沒變。survived：沒有新測試覆蓋它，覆蓋它的測試也都沒變 | **抓不到**。文件自己說，只看最強的依賴（superclass／outer class）；「依賴變了很少改變結果」這個假設 unproven。另外標為 experimental | https://pitest.org/quickstart/incremental_analysis/ （optimisation 1～4）。1.23.0 起 history 移到 plugin（README #1455），決策程式的行號**未取得** |
| StrykerJS incremental | 上次的報告 JSON：每個檔的 `source` 與突變（status、`coveredBy`、`killedBy`），加上測試檔的 `source` | 突變的範圍沒被 diff 碰到，而且殺它的測試還是 `same`；沒被殺的，沒有新的測試覆蓋它 | **抓不到**。文件寫明：被突變的檔與測試檔以外的變更都偵測不到 | https://stryker-mutator.io/docs/stryker-js/incremental/ ；`packages/core/src/mutants/incremental-differ.ts`（master）`mutantCanBeReused` 約 L397-439、`performFileDiff` 約 L484-560（行號是手數的，可能差 ±2） |
| Stryker.NET since／baseline | 完整報告存到 Disk／S3 等 | 原始碼或測試有變的就重置，其他沿用；找不到 baseline 就全量跑一次 | 只看 git diff 碰到的原始碼與測試 | https://stryker-mutator.io/docs/stryker-net/configuration/ |
| Dextool mutate | SQLite：檔案、突變、結果 | 檔案沒變就沿用；有新測試時重測 alive 的；殺它的測試刪掉了就改回 unknown | 它承認看不到測試內容的改變，所以用 `oldest_mutants_percentage` **定期重測最舊的** | github.com/joakim-brannstrom/dextool `plugin/mutate/README_ci.md` |

共同點：**成熟工具都不追蹤「測試會走到的所有程式」。** 這條缺口，有的工具接受它（PIT、Stryker、Google），有的用定期重測補（Dextool；Stryker 的 `--force`）。我們的「搬 master 前健檢」就是後者，只是一次全跑。

### 2.2 `pvp-stage-info-not-said` 是哪一類

- 突變在 `PvpWorld.cpp:2499`。殺它的是 client 測試 `[pvp-stage-followed]`（`tests/object_fps_pvp/client/ClientTests.cpp:6963`）。
- #527（`b18fcb5de`）沒改這一行，也沒改這個測試案例。它刪掉的是 Client 端的 Stage mismatch 分支，結果殺手測試一定會通過。
- 也就是「**殺它的路徑上的程式**改了」，正好落在上面那條缺口裡。
- 各種選法抓不抓得到（用 `invalidate.py` 對 `b18fcb5de^..b18fcb5de` 驗證）：

| 選法 | 抓到？ | 為什麼 |
|---|---|---|
| 改動行（H3 第 1 種）、Stryker | 否 | 2499 行沒改 |
| H3 第 3 種（殺它的測試被改） | **是，但屬巧合** | #527 同時改了同一檔的 fixture `struct Setup`（`ClientTests.cpp:410-412`、`:470-472`），照 H3「改在案例外＝該檔所有案例」被選進來。**和殺不死的原因無關** |
| 檔案鍵（K_file：被突變的檔或條目改了；PIT 式） | 是 | `PvpWorld.cpp` 在 diff 裡。仍屬巧合：如果刪的分支在別的檔就抓不到 |
| 測試鍵（K_tests：K_file，或目標測試執行檔的測試原始檔改了） | 是 | 同上 |
| 閉包鍵（K_closure：K_tests，或目標建置閉包裡任何原始檔／header 改了） | 是 | 會結構性地抓到，但量太大（下表） |

### 2.3 台帳省得了多少（試算）

`invalidate.py`（輸出：`invalidate.txt`，主 checkout 的 `build/evidence/v8-arch-gyo2-mutation-volume/`）：假設在 BASE 時每條都有結果，算出到 HEAD（`1061632d7`）時要重跑的條數。閉包用 `ninja -t inputs <target>` 取 `.cpp`，header 以模組目錄近似。

| BASE（距 HEAD） | 改到的檔 | K_file | K_tests | K_closure |
|---|---|---|---|---|
| #527 一個 commit | 24 | 644 | 1264 | 1511 |
| `87eb6df75`（12-16，3 天） | 613 | 2941（48%） | 4048（66%） | 5545（91%） |
| `8303e7040`（12-12，1 週） | 912 | 3528（58%） | 4645（76%） | 5703（94%） |
| `1e21fbc1b`（12-05，2 週） | 1729 | 4661（76%） | 5251（86%） | 5734（94%） |

解讀：
- gyo2 改得很快（`World.cpp`、`PvpWorld.cpp`、`Product.cpp` 幾乎天天動），所以**用檔案層級的鍵，台帳只省一半左右，時間一拉長就省不到什麼**。
- 要更細只能到函式層級，key 用「殺它的測試案例實際走過的函式」的 hash，需要每個案例收一次 coverage（gcov JSON 有函式的起止行）。這是 PIT 和 Stryker 都沒做的事，量也**未驗證**。

### 2.4 建議

台帳的價值不在「少跑」，而在「**把全量拆成平常的小份**」。照 Dextool 的做法：
- 每條記錄：id、條目的 hash、key 的 hash（K_tests）、image id、commit、結果。
- 主機空著時，先跑 key 變了的，再跑最久沒驗證的（rolling）。
- 搬 master 前只補跑還沒驗證到的部分，不再一次跑 26 h。
- key 用 K_tests，理由：PIT 也是這個粒度（被測單位＋測試），而且抓得到 2.2 那一例。抓不到的「別檔的殺路徑」靠 rolling 的最舊優先來補。

主機的吞吐（推算，**未驗證**）：
- game 的平均是 64 s／條，第 3 節的改法做完約 38 s；kernel 過去的全量是 80 s／條。
- 5 段約每小時 250～470 條，空閒半天就能把一份量級 6000 的清單輪完一大段。

### 2.5 `killed_by`：給選取和台帳共用的「誰殺了它」

harness 卡（12-19 回覆）在 #510 重跑原型：不展開 helper 選到 394 條，其中「殺它的測試被改」佔 322；把 helper 所在目錄當整個測試目標，變成 1,367 條。量大的原因在於，選取是用 `cases` 的 glob 或整個 `target` 判斷「殺它的測試」，範圍比實際殺它的案例寬。

成熟工具都記實際殺掉突變的測試：PIT 叫 killing test，Stryker 叫 `killedBy`（`incremental-differ.ts` 約 L420-429）。我們不用另做 coverage 建置就拿得到：
- 突變被殺時，doctest 的輸出裡有失敗案例的 `TEST CASE:  <名字>`（README 的 `expect` 例子就是比對這一行）。
- runner 已經拿到這份輸出（`run_mutations.py:189` 的 `output`），只是現在只印結果、不印輸出。要做的是解析出名字，跟結果一起印進 log。

建議的台帳格式，一行一條（JSON Lines）：

```
{"catalog": "games/object_fps_pvp/docs/mutations.json", "id": "pvp-stage-info-not-said",
 "entry_sha256": "…",            // 條目 JSON（排序鍵）的 hash
 "key": {"file": "<blob sha>", "tests": {"<測試原始檔>": "<blob sha>", …}},   // K_tests 的輸入
 "image": "sha256:…", "commit": "b910406cc…", "outcome": "killed",
 "killed_by": ["client: multiplayer: a game whose Match plays another stage is built again on it, the entry kept"],
 "seconds": 71}
```

- `killed_by` 只對 doctest 型（`target`＋選擇性的 `cases`）有意義。`command` 型與 `expect_build_failure` 型留空，選取照舊用 `command` 的路徑判斷。
- mutation-select 第 3 種可以改成：被改的案例和 `killed_by` 相交才選，沒有台帳紀錄時退回現在的 glob。案例外的 fixture 改動仍然要算整檔，`killed_by` 縮不了這部分。
- 縮多少要等台帳有資料才能算（**未驗證**）。

和 harness 卡的事實差異：harness 卡說 mutation-select 的三種選法都抓不到 `pvp-stage-info-not-said`。照 §2.1 寫的規則，#527 改了 `ClientTests.cpp` 案例外的 `struct Setup`（`:410-412`、`:470-472`），會被第 3 種選到（2.2 表）。不過這屬於巧合，結論不變：結構性的保障還是要靠台帳的 rolling。

---

## 3. 每條的成本：時間花在哪

### 3.1 本機拆量

Mac x86_64、16 執行緒，在 `1061632d7` 上做 `cmake --preset test`（`configure.log`）。只建單一 target（kernel 68 s，見 `build_kernel.log`；game world tests 146 s，見 `build_world.log`），然後跑 `split_time.py`（輸出：`split_kernel.jsonl`、`split_game.jsonl`，都在主 checkout 的 `build/evidence/v8-arch-gyo2-mutation-volume/`）：改檔 → 建置（從 `.ninja_log` 分編譯與連結）→ 帶 `cases` 測試 → 還原 → 再建置。

| 突變 | 檔 | 突變建置 | 編譯的 object | 帶 cases 測試 | 還原建置 | 整個目標跑一次 |
|---|---|---|---|---|---|---|
| `rs-iv-fc1-round-unsorted` | kernel `World.cpp` | 10.4 s | 1 | 0.64 s | 10.3 s | 0.7 s |
| `hf-one-round` | kernel `Executor.cpp` | 4.3 s | 1 | 0.52 s | 4.4 s | 0.8 s |
| `rs-j3-3-event-writes-not-counted` | kernel `Registry.cpp` | 11.5 s | 1 | 0.61 s | 11.9 s | 0.7 s |
| `rs-iv-fd6-spawn-bundle-as-writes` | kernel `Params.hpp` | 188.7 s（編譯 633 CPU s） | 31 | 0.57 s | 195.6 s | 0.8 s |
| `hf-product-limit-static` | kernel `World.hpp` | 194.5 s | （`.ninja_log` 被壓縮，未取得） | 0.61 s | 198.2 s | 0.7 s |
| `pvp-jump-no-gravity` 等 3 條 | game `PvpWorld.cpp` | 63～65 s（編譯 62～64 s，連結 0.9 s） | 1 | 1.0～1.1 s | 63～64 s | 31 s |

結論：**建置佔 90%～99%**。連結不到 1 s。header 突變的成本是它的「扇出」（include 它的 TU 數）。game 是單一大 TU（`PvpWorld.cpp` 2689 行），編一次就要 1 分鐘。

### 3.2 Linux 上的換檔重編（不必另外跑，從 log 算出）

`seglog.py`（輸出：`game-seglog.txt`，主 checkout 的 `build/evidence/v8-arch-gyo2-mutation-volume/`）讀 game 健檢各段的時間戳（主 checkout 的 `build/evidence/gyo2-health-game/seg*/out/`，head `58d772a68`），看前一條和這一條是不是同一個檔：

| 類別 | 條數 | 中位數 | 合計 |
|---|---|---|---|
| `.cpp`，同檔連續 | 271 | 23 s | 3.3 h |
| `.cpp`，換檔 | 808 | 68 s | 15.1 h |
| header，換檔 | 53 | 175 s | 2.9 h |

- 換檔多出約 45 s，就是重編上一條還原的檔。
- game 一共只有 114 個 catalog×file，卻換了 808 次，原因是 `split()`（`container_run.py:107-113`）按 (catalog, id) 輪流發給各段。
- kernel-rest 也一樣：678 個 catalog×file，各段約 370 個檔交錯，另有 597 條 header。
- header 是最貴的：`Params.hpp` 一條在 2 CPU 的段上，推算約 5 分鐘，換檔還原再 5 分鐘（**未在 Linux 拆量**）。這和主會話看到的「kernel 每條約 5 分鐘」對得上。

### 3.3 改法比較

| 選項 | 做法 | 省多少 | 改到 | 風險 |
|---|---|---|---|---|
| A 按檔案分段＋段內按檔排序 | `split()` 改成以 (catalog, file) 為單位裝箱，段內依檔排序 | game：換檔從 808 降到約 114 → 約省 (808−114)×45 s ≈ 8.7 h／21.5（約 40%，推算）。kernel-rest 未驗證，header 多，可能更大 | `container_run.py` 的 `split()` 與它的測試 | 段之間不平均（`PvpWorld.cpp` 210 條會落在同一段，約 1.3 h，可接受）。**不改判定** |
| B ccache | seed 與段都設 `CMAKE_CXX_COMPILER_LAUNCHER=ccache`，快取放在 volume 裡 | 還原檔一定命中（同樣內容先前編過），所以換檔成本幾乎歸零，不受排序影響 | Dockerfile 加 ccache；seed 的 configure | 快取大小佔磁碟。**不改判定**。本機沒裝 ccache，**未實測** |
| C mutant schemata | 突變編進同一個 binary，執行期切換 | 理論上連突變本身的編譯都省掉 | runner、清單格式、全部建置 | 見 3.4，**不建議** |
| D 拆大檔 | 拆 `PvpWorld.cpp`、`ClientWorld.cpp`、`World.cpp` | 每次編譯變小 | 程式結構 | 這是 12-14 審查（B）「god file」的範圍，不是 harness 的事 |

建議 **A＋B 一起做**：A 不依賴外部工具，B 連跨 catalog 的情形也一起處理。

### 3.4 為什麼不做 mutant schemata

- **Mull**：
  - 在 LLVM IR 上插入突變（`-fpass-plugin`），每個突變藏在條件旗標後，全部編進一個 binary，每條突變跑一次子程序。https://mull.readthedocs.io/en/latest/HowMullWorks.html
  - 只支援 Clang（LLVM 16 起），L1 的 Linux 用 gcc-14。https://mull.readthedocs.io/en/latest/Features.html
  - 運算子是固定一組（如 `cxx_add_to_sub`、`cxx_remove_void_call`），**不支援自訂的文字突變**。https://mull.readthedocs.io/en/latest/SupportedMutations.html
  - 每條突變跑整個測試執行檔，不會只挑個別測試案例。
- **Dextool**：
  - 在原始碼層產生 schemata（`(ID == 1) ? (x - 5) : (x + 5)`），每個檔、每種運算子一份，做不成的就退回逐條編譯。
  - 它的設計筆記點名 header 是常編不過的地方。`plugin/mutate/doc/design/notes/schemata.md`
- **Untch, Offutt, Harrold**（ISSTA 1993，mutant schemata 的原始論文）：ACM 回 403，摘要**未取得**。
- 我們這裡的問題：
  - 清單是任意的文字替換：可以跨行、刪整段、改 CMake 或 Python。要包成執行期開關，得先把每段 `find` 對到一個 statement 或 expression。
  - 有編譯期突變：`expect_build_failure`、concept 與 `SystemTraits`、`compile_fail` 樣本。
  - 597 條 header 突變。
  - 收益：A＋B 做完後，剩下的主要是「突變本身那一次編譯」。schemata 的好處只剩這一塊，工具和清單卻要大改。**等 A＋B 做完、量過再說。**

---

## 4. Google：只在 review 時對改動行產生少量突變

出處：Petrović, Ivanković, Fraser, Just, *Practical Mutation Testing at Scale: A view from Google*, IEEE TSE 2021（arXiv 2102.11378v2，https://arxiv.org/html/2102.11378v2 ）；同作者 *Does mutation testing improve testing practices?*, ICSE 2021（arXiv 2103.07189）。2018 年 ICSE-SEIP 那篇只拿到摘要（https://research.google/pubs/state-of-mutation-testing-at-google/ ）。

- 只對 review 中改動、而且有測試覆蓋的行產生突變（TSE §II-A、§II-B）。**沒有專案層級或定期的全量**：全 codebase 的分數「infeasibly expensive」，分數本身也「neither concrete nor actionable」（TSE §II）。
- 一行只產生一條突變（ICSE21 §II）。資料顯示同一行的多條突變，九成以上命運相同（ICSE21 §IV-D；這段讀到的是摘要，可信度較低）。
- arid node：log、`reserve`、stdout 之類，事先標記、不產生突變。規則有一百多條，從開發者回報的「Not useful」累積而來。有效突變的比例從 15% 提高到 89%（TSE §I、§III）。
- 用 Bazel 的行覆蓋找出每條突變要跑的最小測試集合（TSE §II-A）。沒有提到逐條重建的成本細節。

和我們的對照：
- harness H3 的 `change` scope 就是 Google 這一層。
- Google 不需要台帳，因為突變自動產生、看完就丟。我們的突變是寫了 `guards` 的契約守衛，條目會留下，要持續有效。所以要「H3（每 PR）＋台帳的 rolling（持續有效）」兩層，不能只學 Google 的一層。
- arid node 的想法對應我們「誤用不補、逐欄細項不補」的分類，可以當清單盤點的判準之一（第 5 節）。

---

## 5. 清單本身

`cat_stats.py` 與 span 分析：

| 類別 | 組數／條數 | 處理 |
|---|---|---|
| `file`＋`find`＋`replace` 完全相同 | 26 組、52 條。1 組是 ASan 版（`au-clip-entry-back-on-start-asan`，刻意的）；25 組裡 24 組的 `target` 或 `cases` 不同（例：`au-ctl-reuse-never-playing`／`au-ctl-stress-never-playing`，`ks-restore-derives-initial-values`／`rb-restore-derives-initial-values`） | 屬 README 基準 1「別の Test case も同じ改変を捕まえる」：照「合わせ方」合併 `cases` 與 `expect`，最多省 25 條。前一個 case 會中斷執行（`GYO_ASSERT` 等）的保留兩條，所以要逐組跑過才知道。屬於 README「尋ねずに行い、事後に報告するもの」 |
| 同一段 `find`、不同 `replace` | 430 組、950 條 | 不一刀切。歷史上 13 條曾 survived 的裡面，1 條的兄弟被 killed（`pvp-tp-judge-own-set`／`pvp-tp-judge-no-change`），所以兄弟不一定多餘。逐組判斷是不是同一個「獨立に誤りうる決定」 |
| 同一 `target`＋`cases`＋`expect`（同一個斷言殺多條） | 424 組、1016 條 | 不一定多餘（不同的改動可以被同一個斷言抓到），只當清單盤點時優先看的地方 |
| 沒有 `guards` | 1031 條 | README 基準 9：觸碰時補 |
| 單一 guard 條數多 | `kernel DI-KS 10` 97、`state-machine-declaration 判定 1` 63、`json J-5` 55 | 抽查都是獨立決定（例：J-5 是逗號、跳脫、UTF-8 各一）。多不等於重複 |

結論：
- 清單沒有大量明顯的垃圾。能確定可以合併的最多 25 條。
- 其他要逐條讀程式，用「契約要補／誤用不補／逐欄細項不補」再加 Google 的 arid 想法來判斷。
- 量多少、退多少，在讀程式之前都**未驗證**。這屬於清單維護，不是 harness 的工具改動，建議另開清單盤點卡。

---

## 6. Linux 主機的並行

- 現在：`start()` 讓 seed 建好樹，再用 `cp -a` 為每段複製一份 volume（`container_run.py:493-494`）。段數取 `segment_count`（CPU：(16−2)/2 = 7；記憶體：(30.6−4)/4 = 6）和 `disk_count`（1＋(83.7−5)/16.3 = 5）三者的最小值，所以是 5。
- copy-on-write 的做法：
  - 把 seed 的樹做成 image layer（`docker commit` 或在 build 裡做），各段從那個 image 起容器。overlay2 的可寫層只存改過的 object 與重連結的執行檔。
  - 或者用支援 reflink 的檔案系統，改成 `cp --reflink`。
  - 主機的 storage driver 與檔案系統**未查**：本卡不碰正在跑健檢的主機。
- 效益：磁碟的限制拿掉後，記憶體就成了上限（6 段），**最多 +20%**。要再多，得先量每段實際用了多少記憶體，再把 4 GiB 降下來（**未驗證**）。
- 建議：排在 A＋B 之後。到時交給突變佇列卡，在主機空檔先查 `docker info` 的 storage driver，再量每段的記憶體峰值。

---

## 7. 和 harness 方案的對齊

| 代號（建議） | 改什麼 | 放進 harness 方案哪裡 | 估時 | 驗證 |
|---|---|---|---|---|
| `harness-mutation-cost` | 第 3.3 節 A＋B：`split()` 按 (catalog, file) 裝箱、段內依檔排序；Dockerfile 加 ccache，seed／段設 launcher，快取放 volume | §2 新的一批，放在 `harness-mutation-select` 之後（兩批都改 `container_run.py`，先後做以免衝突） | 3～4 h | 同一份子集（例：game 的 `PvpWorld.cpp`＋`ClientWorld.cpp`＋一個 header，約 100 條）新舊各跑一次：每條結果相同，記錄 segment-h。判定不變，所以不算改判定 |
| `harness-mutation-ledger` | 第 2.4、2.5 節：結果台帳（id、條目 hash、K_tests 的 key、image、commit、結果、`killed_by`）；mutation-select 第 3 種改用 `killed_by`（有紀錄時）；`plan --scope stale`（key 變了的＋最舊的）、搬 master 前只補跑還沒驗證的 | §2 新的一批，放在 `harness-mutation-select` 與 `-cost` 之後，在選取和執行之間（harness 卡 12-19 的意見相同：改 key 時不必重驗選取規則）。另外改 HANDOFF `-1217-mutation-principle` 的「搬 master 前健檢」寫法（要使用者核定） | 8～12 h | 用 `b910406cc` 的健檢結果當種子；拿 #527 重放，`pvp-stage-info-not-said` 要選得到；`invalidate.py` 的數字由正式實作重算 |
| （不屬 harness）清單盤點卡 | 第 5 節：25 組完全相同的合併；430 組同 span、單一 guard 條數多的逐條判斷 | 不放進 #528，另開一張卡（清單維護） | 合併 1 h；逐條判斷要先抽樣才能估（**未驗證**） | 照 README「合わせ方」，合併後各跑一次，確認 killed |
| （排後）CoW 並行 | 第 6 節 | 不急，等 `-cost` 做完再看 | 查主機 0.5 h；實作 3～4 h | 段數、記憶體峰值 |
| 不做 | mutant schemata／Mull（3.4）、函式層級 coverage key（2.3） | — | — | 等 `-cost` 做完、量過剩下的成本再說 |

要使用者定的：
1. 「搬 master 前一次全量健檢」要不要改成「台帳＋rolling、搬 master 前補跑沒驗證到的」？這會改 HANDOFF `-1217-mutation-principle`，是使用者 12-17 定的規則。
2. 台帳的鍵：
   - A K_tests（建議，PIT 的粒度）
   - B K_file（較省，抓得到的範圍較窄）
   - C 函式層級 coverage（最準，要新建 coverage 機制，未驗證）

---

## 8. 未驗證與沒做的

- Linux 上 header 突變的拆量（只有本機的數字和 game log 的推算）；kernel-rest 的剩餘時間。
- ccache 的實測（本機沒裝，沒下載）。
- 段的記憶體峰值、主機的 storage driver。
- 函式層級 key 的量。
- PIT 決策程式的行號（1.23.0 起移到 plugin）；Untch 1993 的摘要；Mull 執行期開關的名字。
- 第 5 節各類實際可退的條數。
