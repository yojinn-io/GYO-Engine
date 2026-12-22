<!-- batch: v8-arch-gyo2-harness-selection-test-time -->
# 事前宣告：縮短 `mutation.selection`（`harness-selection-test-time`，2026-12-22）

**狀態**：**已核准動工**（2026-12-22，依據 `986c85847` 的宣告）。

- 使用者原話「照建議」，回答主會話的問題「Q1 選 A、Q2 選 A，並核准部位傷害和 mutation.selection 兩張卡動工，可以嗎？」（那裡的 Q1、Q2 是部位傷害卡的題目）。由主會話轉達。
- 本宣告的 Q1 由主會話判 **Q1-B**（只改測試，做法 BU）；目標改成 L1 中位約 25 s 以下，取代 brief 的 20 s。
- 主會話同意 62 條突變全部在 Mac 重跑，同意加 CRLF 測試。

第 1～3 節的數字來自動工前暫存複本上的原型；實作後的數字寫在 PR 說明。

## 0. 核心與範圍

- **使用者的核心**（原話，2026-12-22）：「查」、「開 mutation.selection 的任務卡」。查出它在 Windows 為什麼慢並縮短，讓它不再因為 runner 偏慢而超時。
- **層**：底層（harness 的測試）。上段：修的是 CI 的不穩定（navigator〈上段と下段〉的障害修正）。規則類（`tests/common/mutation/`），合併等使用者說「合併」。
- **範圍**：`tests/common/mutation/test_selection.py`、`test_selection_python.py`。選 Q1-C 或 Q1-D 才會加上 `selection.py`。
- **不碰**：120 s 時限、`CMakeLists.txt`、任何既有斷言的期望值、`.github/`。

## 1. 量到的原因

證據目錄：主 checkout `build/evidence/v8-arch-gyo2-harness-selection-test-time/`（以下只寫檔名）。

- **時間幾乎都在等 git 程序**。59 個測試裡 50 個會起 git，共 685 次呼叫；`git commit` 每次另起一個 `git maintenance`，合計 792 個程序（`mac-profile-test_selection.txt`、`mac-git-trace-test_selection.txt`）。
- **Windows 上約 69% 花在做 fixture，不在被測的程式**（`win-measure-50982340157.log`，總時間 42.0 s）：

  ```
  做 fixture   commit 12.8 s（107 次，每次 120 ms）、add 8.9 s（107 次，84 ms）、
               rev-parse 3.9 s（109 次）、init 3.2 s（55 次）           合計約 28.9 s
  被測的讀取   cat-file 5.0 s、diff 4.5 s（118 次）、ls-tree 4.2 s（113 次）、其他 0.8 s
  ```

- **是慢，不是卡住**：超時那次的輸出（`win-job-157335310651.log`）到 120 s 時已經跑到最後一個測試類別 `Tests` 的中段。
- **並行會再慢約 1.7 倍**：同一台 runner 上單獨跑 41～47 s，旁邊有三個同類負載時 72～73 s。L1 的 ctest 是並行跑的。

**更正 brief 的平常值**：brief 寫 27～66 s。近期 CI log 的 33 個樣本（`ci-samples.tsv`，各列有 job id）是：

```
L1 / windows-x64（17 個）     中位 63.0 s，最小 36.5，最大 106.4；其中 4 個 ≥ 99 s
toolchain / windows（16 個）  中位 39.5 s，最小 26.7，最大 120.06（超時那次）；另一個 100.4 s
```

同 commit `1ea456c38` 的 L1 是 73.23 s（job 157334979022）。離時限的餘裕比開卡時以為的小：33 次裡 6 次在 99 s 以上。樣本跨多個 commit，測試數略有不同。

## 2. 比過的做法

Windows 實測，`test_selection.py`，單位 s（同一個 job，原型都通過 59 個測試）：

```
                                              單獨跑         有並行負載
現況                                          41～47         72～73
S   每個測試一個 repo，改用 fast-import 寫    23             37～38
A   整個模組共用一個 git repo                 17.6～18.0     29
B   A，再共用讀取端 selection.Repository      14.5～16.5     24～25
BP  B，再把產品端兩次 git diff 併成一次       12.3～17.9     21
```

`test_selection_python.py`（單獨／並行負載）：現況 17～19／31；A 5.9／9～10；B 4.8／7.5～7.8；BP 3.9～4.0／6.4～7.5。

**BU ＝ B ＋每個 `Repo` 的 commit 都不相同**（第 4 節的隔離理由）。多出約 17 次 `ls-tree`。這個變體沒有在 Windows 量過；下面照 `ls-tree` 每次的耗時推算，用原本估的 26 次，偏保守。

照「有並行負載」的比例推到 CI 樣本（**推算，不是實測**）：

```
        L1 中位   toolchain 中位   最慢的樣本（120 s 那次；它沒跑完，所以是下限）
現況    63        39.5             120
A       25        16               ≥ 48
B       21        13               ≥ 41
BU      23        14               ≥ 44
BP      18.5      12               ≥ 35
BUP     20        13               ≥ 38      （BU ＋ 產品端併成一次）
```

### 2.1 只改測試

- 能到 L1 中位約 21～25 s、toolchain 約 13～16 s。**20 s 的目標在 toolchain 達得到，在 L1 差 1～5 s。**
- 使用者的核心是「不再因為 runner 偏慢而超時」：現況最慢的樣本會落在 40～50 s，離 120 s 還有 2 倍以上。

### 2.2 改產品端 `selection.py`

- `read_diff` 現在起兩次 `git diff`（`--name-status` 與 patch），可以用 `--raw -z -p` 併成一次，再省約 3 s。
- **重放**（`replay_diff.py`、`replay-diff-proto.txt`）：master 第一父系的全部 259 個合併，新舊 `read_diff` 讀出的 `Diff` 全部相同（路徑 9415、新增 4620、刪除 2400、改名 181）。`read_diff` 是唯一改到的函數，之後的選取只吃它的結果。這是對 `read_diff` 的重放，**沒有**跑整個 `select`；選了這一項，實作時補跑。
- 對產品本身的好處很小：每次選取省約 40 ms（259 個合併 28.2 s → 17.1 s）。
- 代價：改到規則類的產品程式、要多做重放，並觸發〈後續小事〉「下次動 `selection.py`」的各列。

### 2.3 不採用的

- **S**：每個測試仍有 `init` 與每個 commit 一個程序，只到一半。
- **測試直接呼叫真正的 `git.exe`**（跳過 `Git\bin\git.exe` 這層）：A、B 約省 14～16%，現況版約 6～9%，但要把 runner 的安裝路徑寫進測試。
- **用假的 repository 物件取代 git**：最快，但 `ls-tree`、`cat-file`、`diff` 的真實輸出就沒有測試守了。
- **再拆一個 CTest 模組**：總工作量不變，只是把時限分開算。
- **放寬時限、重跑**：brief 與 card-flow 第 7 節不允許。

## 3. Q1（請主會話判）

- **Q1-A**：只改測試，做法 A。每次選取仍開自己的讀取端，和產品的用法一致；L1 中位約 25 s。
- **Q1-B**：只改測試，做法 BU。L1 中位約 23 s。
- **Q1-C**：BU 加產品端併成一次。L1 中位約 20 s，壓在目標線上。
- **Q1-D**：B 加產品端併成一次（commit 可以相同）。L1 中位約 18.5 s，是唯一推算會低於 20 s 的，但少了第 4 節 (b) 的構造保證。

**建議 Q1-B，並把目標改成「L1 中位約 25 s 以下」。** 理由：超時的風險在每個選項都已解除；為了最後 3 s 去改規則類的產品程式，對產品只有 40 ms 的好處，不值得；Q1-D 用隔離換時間，方向不對。

## 4. 共用之後怎麼保證互不影響

- (a) **commit**：每個 `Repo()` 寫自己的 ref，第一個 commit 沒有 parent。測試只用自己拿到的 commit id，不用 ref 名。
- (b) **讀取端的快取**：`files`、`blob`、`catalogs`、`includes` 與 `memo` 的鍵都含 commit。BU 讓 commit 訊息帶該 `Repo` 的代號，任兩個 `Repo` 的 commit 一定不同，所以快取不可能跨 `Repo` 命中。
- (c) **工作樹與 index**：fast-import 不寫這兩者。裡面只有 `Store` 建立時放的固定誘餌檔（第 5 節第 2 點），測試不改它。
- (d) **`HEAD`**：只有 `test_a_build_directory_of_another_head_is_an_error` 讀 `HEAD`，它用自己的 repo 與自己的建置目錄，不用共用的。
- (e) **台帳**：各測試照舊用自己的暫存目錄。
- (f) **關閉讀取端**：`Closing` 照舊自己開、自己關一個 `selection.Repository`。
- (g) **寫入程序死掉**：`commit` 讀不到 id 就丟例外並附結束碼，git 的訊息直接流到測試的 stderr。同模組之後的測試會全部報錯，不會靜默通過。
- (h) **清理**：模組結束時先關兩個常駐程序，再刪目錄（Windows 不能刪開著的檔）。

**證明**（`isolation.py`）：兩個模組各用 3 個亂數順序、反向各跑一次，再把 83 個測試各自放在獨立程序單獨跑。A、B、BU 的原型全部通過（`isolation-proto-*.txt`）。實作完成後對正式程式重跑。

## 5. 改判定的檢證

1. **守的性質**：59＋24 個測試的斷言與期望值不變。只有一處改讀的來源：`Reuse` 裡核對清單 id 的那一條，從讀工作樹的檔改成讀該 commit 的 blob。
2. **放寬的面**：
   - fixture 不再經過 `git add`／`git commit`／`git mv`。改名由 `diff -M` 從內容判定，和怎麼寫進去無關。
   - commit 時間從「現在」變成固定值。`reusable` 用它排序同一個鍵的多筆紀錄；現有測試每個鍵都只有一筆，沒有測試依賴它。
   - **Windows 的行尾：沒有放寬**（動工後確認）。原本擔心現有測試在 Windows 上順便跑到 `span_of` 的 CRLF 分支（`selection.py:1250`）。`Closing` 的測試把 blob 的文字和 `\n` 版本的 `BASE_FILES` 直接比相等，而它在 Windows 上通過（`win-job-157335310651.log`:3446），所以那裡的 blob 本來就是 LF，那個分支沒有被跑到。改完後三個平台一樣是 LF。
   - **產品誤讀工作樹或 index：補回，沒有放寬**（設計審查發現工作樹、敵對式檢查發現 index）。舊 fixture 的工作樹與 index 有檔案，順便守到這件事；共用 repo 起初兩者都是空的，守不到。現在 `Store` 在兩者各放同一組內容是 `decoy` 的誘餌檔，由選取測試守。實測（兩個模組的失敗數，含 error；`decoys.txt`）：優先讀工作樹，舊版 5＋0、新版 43＋0；`ls-tree` 併入 `git ls-files`，舊版 3＋1、新版 18＋18。
3. **收緊的面**：
   - `Closing` 自己就抓得到「`close()` 完全不做事」。舊版單獨跑時抓不到，要靠前面的測試留下沒關的讀取端；共用讀取端之後那個來源沒有了，所以在回收前先放掉自己的物件（設計審查發現）。
   - 產品誤用 `HEAD` 會失敗：共用 repo 的 `HEAD` 沒有 commit。例：`includes(self.head)` 改成 `includes("HEAD")`，舊版 0 個失敗，新版 6 個。
   - 加一個 CRLF 檔的測試，明確守 `span_of` 那個分支。現在沒有任何測試點名它；加了之後三個平台都守。
4. **由誰繼續守**：`runner_mutations.json` 裡由這兩個模組殺的突變共 62 條，在新的測試上全部重跑，必須仍全部 killed、而且由原本 `expect` 的測試殺掉。這超出 card-flow 第 4.3 節的上限，理由是整個 fixture 換掉了；Mac 單執行緒約 10 分鐘。
5. **證據的位置**：證據目錄的 `mutants-after.txt`（實作後產生）與第 4 節的隔離輸出。

選 Q1-C 或 Q1-D 時另加：對 259 個以上的合併重放 `read_diff`，並對近期 PR 重放整個 `select`，兩者都必須與 master 相同。

## 6. 〈後續小事〉各列

Q1-A、Q1-B 都不動 `selection.py`、`ledger.py`、`catalogs.py`，下列觸發條件沒有成立，**這次都不做**，也都不是變慢的原因：command 型以目錄判定、platform 由 BuildModel 帶、mutation-select 的七項重構、假漏測（`target_of` 的排序）、`selection.py:768` 的漏測、「`find` 剛好一次」有三份。

選 Q1-C 或 Q1-D 時觸發條件會成立，仍建議不做：改動只在 `read_diff`，和這些列沒有交集。

本批登記的那一列（`mutation.selection` 在 Windows 偶發超時）合併後標完成。

**待開卡**：沒有。

## 7. 步驟、驗證、停止條件

- 第 1 步：實作 fixture 與 CRLF 測試。
- 第 2 步：Mac 上跑兩個模組、隔離證明、62 條突變。
- 第 3 步：設計審查與純淨審查各一次，處置發現。
- 第 4 步：跟上 master 一次，開 PR，跑 L1；Windows 的實測值從 L1 log 讀，寫進 PR 說明。
  - **合併前驗不到的**：超時發生在 `Quick acceptance / toolchain / windows-x64`，它只在 master 的 push 跑（`build/ci/common/ci_scope.py` 對 PR 給 `run_quick=False`）。合併前對它只有推算；合併後看第一次 push 的值。
- 第 5 步：敵對式檢查，回報主會話，等使用者說「合併」。

**停止條件**（任一成立就停下回報）：

1. 62 條突變有任何一條不再被原本的測試殺掉。
2. 隔離證明有任何一次失敗。
3. 要改任何既有斷言的期望值才會通過。
4. 需要動範圍以外的檔。
5. L1 的 Windows 上 `mutation.selection` 超過 45 s（約等於把現況最慢的樣本照比例推算的值；那個值本身是下限，所以這是停下來看原因的門檻，不是預測的上限）。
6. 時間超過時間盒的 1.5 倍。

**時間盒**：第 1 步（量測）估 2 h，用了約 40 分鐘。第 2 步以後（修補）估 2 h，不含等待。

**PR 大小**：約 150 行加本宣告，不拆。

**模型／檔位**：實作者為本卡（Opus）；設計審查、純淨審查、檢證者、敵對式檢查都是 Opus／high。突變工具是 Tool，不是 Engine 的機構，所以純淨審查不用 Fable。
