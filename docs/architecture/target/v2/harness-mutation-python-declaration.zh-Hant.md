<!-- batch: v8-arch-gyo2-harness-mutation-python -->
# 事前宣告：Python 改動行的突變自動產生（`harness-mutation-python`，2026-12-22）

使用者 2026-12-22 定 Q1-A 並核准動工（原話「照建議，最小擴充，核准動工」；主會話轉）。主會話同意第 3 節對 (a)(b) 的判斷、Q4-B 的列出方式與第 6 節逐列的處置；「P8 估時」照第 1 節的理解（實作＋審查＋驗證，不含等待）。行號以 master `a5cd4103b` 為準。規則類（`tests/common/mutation/`）：合併等使用者說「合併」。

## 0. 出處與核心

- **使用者的核心**（原話）：
  - 12-21（mutation-select Q1-B）：「照建議，Python 另開卡、刪掉的符號要報錯，核准動工」；
  - 12-22：「Python 自動產生現在開卡」；
  - 選取的方向出自 12-19：「我要的是快」（`-1219-process-global-plan`）。
- **這張卡屬於機制**（harness 工具的機制）：以後每張改 `.py` 的卡都會經過它。要想通用性：#576 已把語言會不同的點收成語言物件（Q9-A），加 Python 應該是「加一個語言物件」；做不到就是結構有問題，先停下回報、不繞過去（brief）。**第 3 節就是這個判斷：照現在的介面加不進去，要改兩處，交 Q1。**
- 起點：批次表 `rebuild-batch-plan.zh-Hant.md`〈後續小事〉:446。#545 `harness-hooks` 宣告第 9 節（:161）要在改動行自動產生 Python 突變，repo 沒有 Python 的產生器，#545 的改動行目前只靠 `tests/common/ci/harness_hooks_mutations.json` 的條款突變守。
- #576 宣告 `harness-mutation-select-declaration.zh-Hant.md`：4.3（自動產生）、4.4（上限）、4.5（沿用）、第 13 節（Q4-B「沒有測試會跑到的列出、不報錯」；Q5-A「取最聚焦的」；Q9-A 語言物件；「測試來源、doctest、include 圖留給 Python 卡」）。
- 方案 `harness-adjustment-proposal.zh-Hant.md` 10.3（五類運算子）、10.8（上限 7 × 改動檔數）。流程文件 `card-flow.zh-Hant.md` 第 4.3 節。

## 1. 批次的分類與分工

- **上段**：改的是每張卡的驗收關卡（第 4.3 節選哪些突變），規則類（`tests/common/mutation/`）。也碰到 Q9-A 的介面形狀（第 3 節）。
- 模型／檔位（navigator、gearbox）：
  - 實作者：本卡 Opus／high（理解既有設計後的多檔實作）。
  - 設計審查：Opus／high（對照本宣告）。
  - 純淨 Code Review：Opus／high。突變工具是 Tool，不是 Engine 的機構（方案第 2 節的表、D3）。
  - 檢證者：Opus／high（第 5 節的改判定檢證：command 型「測試被改」的收窄）。
  - 問「合併」前的敵對式檢查：Opus／high，只給成果物與原始要求。
  - 子代理都明示模型與檔位，不繼承。
- **估時**（照方案 12-21 重估的寫法：實作＋測試＋審查與處置＋驗證，不含等 L1、等 Linux 主機、等使用者）：**15～21 h**。
  - Python 語言物件（運算子表、程式行、測試檔判定、import 圖、target）4～5 h；介面兩處與 Chooser 的改動、(f) 沿用、(a)(b)(g) 2～3 h；runner 的環境變數 0.3 h；單元測試 2～3 h；條款突變 1 h；重放與 Mac 執行 2～3 h；Linux 端到端 1 h（不含排隊）；兩份審查與處置 2～3 h；文件 1.5 h。
  - 比 #576 Q1-A 估的「5～7 h」多：那時沒算介面要改（第 3 節）、〈後續小事〉觸發的列（第 6 節）與 command 型收窄的檢證。
- **時間盒**（流程文件 4.4）：實作不填。第 5 節第 2 步的重放屬量測，估 2 h，超過 1.5 倍（3 h）停下回報四件事。

## 2. 現況（照程式與量測，不照文件）

- `tests/common/mutation/selection.py`
  - 語言物件：`Cxx`（:688-736）與 `LANGUAGES`（:739）、`language_of`（:742）。四個點：`operators`、`code_lines`、`is_test_source`、`target_of`。
  - **自動產生這一側只經由語言物件，但呼叫的一方仍假設 C++**：
    - `generated_source`（:1048-1072）把 `target_of` 的回傳值當成 CMake target：寫進 `mutant["target"]`，再用 `self.model.targets[target].directory` 判斷「測試目錄以外」。
    - `select`（:1334）`targets = {i: m["target"] …}`，`reusable`（:1308）用它判斷 F1「它要跑的測試執行檔有案例被改」。沒有 `target` 的自動突變在這裡會 `KeyError`。
  - **測試這一側（第 3 種來源）直接用 C++ 規則**（Q9-A 刻意留下）：`touched`（:898-913）只對 `CXX` 副檔名找 doctest 案例；其他測試目錄下的檔當 fixture，但 `.py` 在 `fixture_ignored_extensions` 裡（`select.json`），所以**改 `test_*.py` 不會讓任何 `target` 型突變被選**。
  - command 型突變的「測試被改」：`command_reason`（:1014-1030）→ `names_changed_path`（:1032-1044），命令點名的目錄下任何檔被改都算（〈後續小事〉:448）。`-p test_selection.py` 這種樣式只當字面路徑比，永遠對不到，所以等於整個目錄。
  - `OPERATORS`（:59）和 `CxxOperators.CLASSES`（:604）兩份清單（〈後續小事〉:452(b)）。
  - `checked_settings`（:80-91）：`isinstance(True, int)` 成立，`cap_per_file: true` 會通過（:452(g)）。
- `run_mutations.py`：command 型在 `cwd=REPOSITORY` 下跑（:67-69）；`{python}`、`{cmake}`、`{exe:NAME}`、`{build}` 四個替身（:160-169）。**不設 `PYTHONDONTWRITEBYTECODE`、不清 `__pycache__`**。`-B` 只管直接跑的那個直譯器；測試裡用 `sys.executable` 開的子程序沒有 `-B`，會寫 `.pyc`。Python 用來源的 mtime（秒）與大小驗 `.pyc`：同一秒內改回、長度相同（`==`↔`!=`、`0`↔`1`）時，下一條突變可能讀到前一條的 bytecode（記憶：Python 突變執行器的 pycache）。
- `container_run.py`：`checked_tests`（:884-909）對沒有 `{exe:}` 的 command 回空，自動的 Python 突變會落在 CPU 步驟，不必改。
- **量測**（本工作樹在 `a5cd4103b` configure 的 `test` 建置，只 configure 不建；原型 `probe_nolit.py`，證據目錄 `probe/`）：
  - 非 `docs/` 的 `.py` 118 份；`test*.py` 48 份。CTest 裡 Python 的測試 66 條：`unittest discover` 型的載入 48 個測試模組，直接跑腳本的 21 條。
  - 其餘 70 份：
    - 有同檔清單、import 也對得到測試：32；
    - 只靠 import 對得到 CTest 跑的測試模組：15（`build/ci/common/*.py`、`build/workspace.py`、`build/acceptance/common/*.py` 等）；
    - 只被測試模組 import、在測試目錄下、CTest 不直接跑：1（`tests/common/ci/game_copy_integration.py`，測試 helper）；
    - 沒有任何 CTest 跑的測試模組 import 它：22。產生資料的腳本 13（`make_*.py`、`gen_numbers.py`、`generate_*.py`、`regenerate.py`、`games/object_fps_pvp/sounds-src/*.py`）；直接由 CTest 跑、沒有自測的檢查腳本 4（`authority_sources_check.py`、`shader_content_check.py`、`console_check.py`、`check_schema_cases.py`）；其他 5（`authority_scan/run_baseline.py`、`authority_scan/run_mutations.py`、`text/run_with_environment.py`、`time/wake_baseline.py`、`assembly/fixtures/upper_processor.py`）。
  - 47 份對得到的，每份經 import 對到 1～20 條 CTest 測試；直接 import 的（1 跳）佔 43 份。只靠直接跑的測試腳本才對得到的：0 份。
  - 字串字面值指名 `.py`（測試用 subprocess 跑腳本）這條規則只影響 2 份，都是測試自己的 fixture 與 runner，不採用。
  - 清單裡以 `.py` 為 `file` 的條目，command 不全是 `unittest` 的 7 份：guard 5 份（`kernel_guard`、`kernel_symbols`、`logging_guard`、`text_guard`、`trace_guard`）同時有 `unittest` 與「guard 直接跑在 repo 上」兩種（例 `{python} -B tests/common/text/text_guard.py --root .`），`d3d12_messages.py` 直接跑測試腳本，`authority_scan.py` 用自己的 runner。直接跑在 repo 上的守的是「guard 對真的 repo 判得對」，不是 guard 的邏輯，所以不拿清單的命令當自動突變要跑的（第 4.1 節〈要跑的測試〉第 6 點）。

## 3. 結構的判斷：照現在的介面加不進 Python

brief 的前提是「加 Python ＝ 加一個語言物件」。照第 2 節，現在做不到，原因有兩處，都在呼叫語言物件的那一方：

- **(a) `target_of` 的回傳值被當成 CMake target**。Python 沒有 target；它的「測試」是一條命令（CTest 裡的 `python -m unittest discover -s D -p P`）。呼叫的一方要把它寫進 `target`、查 `model.targets`、在沿用裡以 target 找被改的案例，Python 的物件回傳什麼都不對。
- **(b) 「殺它的測試被改過」這一側沒有語言的點**。C++ 的 doctest 與 include 圖寫在 Chooser 裡（Q9-A 刻意留下）；Python 的測試改動（`test_*.py`、測試 helper）在現在的規則下不會選到任何 Python 的突變，只靠命令點名的目錄（:448 的過選）。

繞過去的做法（例：Python 物件回傳一個假的 target、在 `command_reason` 裡寫死 `unittest` 的解析）就是 brief 說的「繞過去」。所以先停在宣告，交 Q1（第 10 節）。本卡建議 Q1-A：介面改兩處、各為最小：

- `target_of(chooser, path)` 改回傳「怎麼跑」：`Run(fields, platforms, outside)`，`fields` 是突變條目要帶的執行欄位（C++：`{"target": T}`；Python：`{"command": [...]}`），`outside` 是要列進 `outside_tests` 的執行對象（沒有就 None）。`generated_source` 只把 `fields` 併進條目，不再查 `model.targets`。
- 加第五個點 `tests_run_by(chooser, command)`：一條 command 會載入哪些測試檔（這個語言認不得的命令回 None）。`command_reason` 對 command 型（含 `ctest -R` 對到的 CTest 命令）問各語言；「測試被改」＝改動的檔 ∩ 這些測試檔。`Cxx` 回 None（C++ 的命令經 `{exe:}` 與 doctest 案例判，照舊）。
- 自動產生的突變也走第 3 種來源（〈後續小事〉:452(f)）：自動突變帶了 `target` 或 `command` 之後，和清單條目一樣用 `test_reason` 判「殺它的測試被改過」；`reusable` 的 AUTO 特例（:1308）拿掉，改成對 P..head 的 Chooser 問 `test_reason`。F1（「它要跑的測試執行檔有案例被改就重跑」）照舊成立：C++ 自動突變沒有 `killed_by` 也沒有 `cases`，`test_reason` 本來就給「該執行檔有任一案例被改」。

C++ 的測試這一側（doctest 案例、include 圖、fixture）仍在 Chooser 裡，沒有搬進 `Cxx`。這個不對稱照 Q9-A 的「最小版」留著；搬它是 Q1-B。

## 4. 產出

### 4.1 Python 語言物件（`selection.py` 的 `Python`，加進 `LANGUAGES`）

只用標準庫（`ast`、`tokenize`）：容器與 runner 只有 python3，不引入第三方套件。成熟工具 mutmut 用 libcst、cosmic-ray 用 parso 解析（第 7 節），作用相同：運算子只從語法樹上的節點找，字串與註解不會被改。

- **副檔名**：`.py`。
- **程式行（`code_lines`）**：用 `tokenize`。只有註解、空白、或 docstring（模組、class、函式本體的第一個字串陳述）的行不算。檔案解析不了（`SyntaxError`）時整份不產生，計入摘要的「跳過的行」。
- **運算子表（`operators`）**：照 10.3 的五類，每行最多一條，依 `operator_order` 取第一個可套的；類別名和 C++ 相同（逐次台帳的有用率因此跨語言合算，第 8 節限界）。對應關係取 mutmut 的「一對一」（mutmut `mutators.py` 的 `_operator_mapping`、`_keyword_mapping`），不取 cosmic-ray 的全排列（每行只產生一條，全排列沒有意義）：
  - 關係：`<`↔`<=`、`>`↔`>=`、`==`↔`!=`、`is`↔`is not`、`in`↔`not in`。只取 `ast.Compare` 的運算子，所以 `for x in …` 不算。
  - 邏輯：`and`↔`or`（`ast.BoolOp`）；`not x` → `x`（`ast.UnaryOp(Not)`）。只拿掉 `not` 與它後面的空白，後面的括號留著（修訂 3）。
  - 算術：二元 `+`↔`-`、`+=`↔`-=`。**串接不產生**（4.3 修正 1 的 Python 版）：任一運算元是字串、bytes、f-string 字面值，或 list、tuple 的顯示式。型別不明的串接（兩個變數都是字串）照樣會產生；mutmut 和 cosmic-ray 都不分型別（第 7 節），這裡也不猜。
  - 常數：`True`↔`False`、整數 `0`↔`1`。**降權**（4.3 修正 2 的 Python 版）：常數只是設定初值：單純指定的值（`count = 0`、`self.done = False`）、參數的預設值（`def f(a=0)`，修訂 3 加的）。呼叫端的關鍵字引數（`check=True`、`exist_ok=True`）不降權：那是呼叫的行為開關，不是初值（修訂 4，主會話把 Q8 改判為 D3-B）。Python 沒有宣告，這是 C++「帶初值的宣告」最接近的形狀；10.3 的對照組只有 C++，Python 沒有存活的資料，先照同一個理由降權，里程碑看有用率。C++ 的另一種降權（`if (A < B) A = B;`）在 Python 是兩行（條件與本體分行），以行為單位看不到，不做。
  - 回傳：`return <運算式>` → `return None`；運算式本來就是 `None` 的不產生。
  - 不產生的行：`assert`、`import`、decorator、`if __name__ == "__main__":`（被 import 時永遠不成立，改了也殺不掉），以及 C++ 那邊的 `SKIPPED` 同類（Python 沒有 `GYO_ASSERT`）。
- **測試檔判定（`is_test_source`）**：下面任一成立就是測試程式碼，不產生突變：
  1. 檔名符合 `test*.py`（unittest 的預設樣式）或某條 CTest 的 `unittest discover` 對它的目錄寫的 `-p` 樣式；
  2. 測試 helper：`select.json` 的 `test_helpers`（fnmatch 樣式）列出的檔。現在 1 份：`tests/common/ci/game_copy_integration.py`（修訂 3，Q5-B）。
  - 這個判定只決定「不產生自動突變」（修訂 4，D1-A'）。一條命令的檢查包含哪些檔，由下面的 `tests_run_by` 決定，和有沒有列名無關。
  - 條件 2 不從 import 推：Python 的產品腳本（`tools/merge_step.py`、各 guard）本來就只被自己的測試 import。原本的推法（只被測試 import、在測試目錄下、CTest 不直接跑、沒有清單以它為 `file`）靠清單有沒有寫它來判，清單一改判定就變（純審查 H2）。沒列的 helper 被當成產品、產生看得到的突變；反過來，產品被當成 helper 會靜默地沒有突變，所以取前者。
- **import 圖**：head 上每個 `.py` 用 `ast` 讀 `import a.b` 與 `from a.b import c`（相對 import 照所在的套件）。解析照 C++ include 的規則：先找 import 它的檔所在目錄，沒有就找所有路徑以 `a/b.py`（或 `a/b/__init__.py`、`a/b/c.py`）結尾的檔。測試常用 `sys.path.insert` 指到 `build/ci/common` 之類的目錄，所以不追 `sys.path`，用路徑結尾比對（和 C++ 一樣會多對，不會少對）。讀法：經 `Repository` 已開著的 `cat-file --batch`，不另開 git 程序（#576 的 Windows 教訓）。
- **要跑的測試（`target_of`）**：
  1. 候選：這個建置的 CTest 裡 `unittest discover` 型的測試，它載入的測試模組經 import 圖遞移到達這個檔。
  2. 取一條最聚焦的（Q5-A 的同一個原則：#576 取遞移相依最少的執行檔）：先取有 `test_<檔名>.py` 直接 import 它的；再取 import 跳數最少的；再取該 CTest 測試載入的模組數最少的；最後取名字排序第一個。
     - 量到的（`probe/`）：不加第一條時，`selection.py` 會選到 `mutation.container_run`（同是 1 跳、名字排前面），而不是 `mutation.selection`。
  3. 執行欄位：那條 CTest 的命令改寫成 runner 的形式：直譯器換 `{python}`，沒有 `-B` 就補上，checkout 底下的路徑改成相對於 repo；其餘引數照 CTest 原樣保留（`-k`、`-t`、`-v` 等；修訂 3，純審查 H1）。不用 `ctest -R`：Claude 的 Bash 裡 `ctest` 不在 PATH 上（流程文件第 11 節），而且跑的內容相同。
  4. 都沒有 → 列進「沒有測試會跑到」（Q4-B），不報錯。Python 沒有「本平台不編譯」這一類。
  5. 直接跑腳本的 CTest 測試不當候選：它們的引數裡有建置產物（`$<TARGET_FILE:…>`）和 repo 外的路徑，改寫成 runner 的形式容易錯；量測時沒有任何產品檔只靠它們對到（0 份），所以先不做，限界寫明。
  6. 不採 C++ 的規則（1）「同檔清單的 target」：5 份 guard 的清單混有「guard 直接跑在 repo 上」的命令（第 2 節），拿它跑自動突變只會殺掉「讓 guard 對真 repo 誤報」的那一半，弱掉 guard 的一半一定存活、分類全變成漏測；照條目數取最多的那條命令也不保證是 `unittest`。
  - `platforms`：不寫。Python 的測試三個平台都跑；條件式登記的 CTest 測試看不到（Mac 的建置決定，同 #576 純審查 M1 的限界）。
- **`tests_run_by`（第五個點，Q1-A）**：
  - 一條命令的檢查＝它載入的檔，加上這些檔遞移 import、在測試目錄下的模組（修訂 4，D1-A'；discover 與腳本同一條規則）。測試目錄下的模組不論是不是測試都算：guard 這類模組同時是產品（有自己的測試、有自動突變）和別的突變的檢查。
  - 突變自己的 `file` 不算它的檢查（修訂 4）：那個檔被改，是改動行來源的事，和 C++ 一致（原始檔被改，只重選落在改動行上的突變）。
  - `… -m unittest discover -s D [-p P]`：載入的是 D 底下符合 P（預設 `test*.py`）的模組。
  - `{python} [選項] X.py …`：載入的是 X（修訂 3，Q3）。X 是 guard 直接跑在 repo 上時，guard 就是這條突變的檢查：guard 被改弱，要重跑它殺的突變。原本回空集合：設計審查 H1 盤點清單，直接跑腳本的條目有 33 條，guard 被改時都選不到（修訂 3 的合成範圍量到其中 16 條）。
  - 其他命令回 None。

### 4.2 Chooser 與共用部分

- `generated_source`：照第 3 節併 `Run.fields`；`outside_tests` 由語言給（C++：執行檔不在測試目錄下時給名字；Python：不給，測試模組都在測試目錄或 `tests/` 底下，量到 0 份例外）。
- `command_reason`（〈後續小事〉:448，**本批做**）：
  - 某個語言的 `tests_run_by` 認得這條命令：「測試被改」＝改動的檔 ∩ 它回傳的測試檔；
  - 加上 fixture：命令點名的目錄下被改的檔，扣掉文件（`document_directories`、`document_extensions`）、catalog（修訂 1）、讀這條命令的語言的程式碼（那個語言的 `tests_run_by` 已經回答它載入哪些）。CMake 建置檔算 fixture（修訂 3 撤回修訂 1 的這一半，Q4-A）。`fixture_ignored_*` 只給 C++ 的 `touched`（測試執行檔的 fixture）用，不再用在這裡。`.md` 因此不算（:448 的例子：只改 `tests/common/mutation/README.md` 原本選到 runner 清單全部 68 條，之後 0 條）；
  - `{exe:NAME}` 與 `ctest -R` 的分支照舊；`ctest -R` 對到的 CTest 命令也走上面兩條，不再用整個目錄。
- 沿用（:452(f)，**本批做**）：第 3 節。
- (a) 選取理由改成 `Reason(kind, detail)`（:452(a)，**本批做**）：`layered` 不再用 `startswith` 分層；`plan.json` 與選取檔裡的理由照舊寫成字串（`kind: detail`），runner 與台帳不受影響。
- (b) 合法的運算子名由各語言物件的運算子表推出（:452(b)，**本批做**）：`OPERATORS` 拿掉，`checked_settings` 檢查 `operator_order` 裡的名字是某個語言認得的。
- (g) `checked_settings` 的型別檢查排除 bool（:452(g)，**本批做**）。
- 上限：`.py` 本來就在 `counted_extensions`，不改。

### 4.3 `run_mutations.py`

- 開始時設 `PYTHONDONTWRITEBYTECODE=1`（子程序繼承）：突變期間不寫 `.pyc`，第 2 節的「同一秒改回、長度相同讀到舊 bytecode」就不會發生。已有的 `.pyc` 記的是原始來源的 mtime，突變與改回都會讓它失效，不必清。
- 判定不變（killed、survived、stale、wrong_failure 的意思都不動）。

### 4.4 條款突變（`tests/common/mutation/runner_mutations.json`，前綴 `sel-py-`）

暫定 16 條，每條寫它捕捉、而別條捕捉不到的誤（README 基準 3）。在 Mac 上跑。

- 運算子表：字串裡的運算子也產生；docstring 算程式行；`for x in` 當成比較；串接不跳過；單純指定的常數不降權；`if __name__ == "__main__":` 不跳過；`return None` 也產生。
- 測試判定：`test*.py` 不認；測試 helper 的條件 2 拿掉（helper 被突變）；條件 2 放寬成「只被測試 import」（產品腳本被判成測試）。
- import 圖：不先找所在目錄（同名模組對錯）。
- target：`test_<檔名>.py` 的優先拿掉；不檢查 CTest 有沒有跑那個測試模組；`-s` 不改成相對路徑。
- `tests_run_by`：`-p` 不看（退回整個目錄）；`.md` 算 fixture。
- 沿用：自動的 Python 突變在它的測試模組被改後仍沿用。
- runner：不設 `PYTHONDONTWRITEBYTECODE`。
- 實作時有增減，寫進本宣告的修訂節並附理由。

### 4.5 文件

- `tests/common/mutation/README.md`〈選取〉補 Python 的規則（日語，照原檔語言）。
- dev_log `docs/dev_logs/2026_12_22_gyo2_harness_mutation_python.zh-Hant.md`，和程式同一個變更。
- 流程文件不改。

### 4.6 單元測試的位置（Windows 的時間）

- 新模組 `tests/common/mutation/test_selection_python.py`，CMake 的 glob 會自動登記成 `mutation.selection_python`（每個模組一條 CTest、各自 120 s）。不加進 `test_selection.py`：它在 Windows 已用 63 s（#576 L1 run 50881744132）。
- 估：約 20 條，大部分只解析文字（運算子表、程式行、import 解析不開 git），開 git 的只有端到端的選取（約 8 條，每條 6～10 次 git）。Mac 約 5～8 s；Windows 照 #576 量到的約 4.6 倍，約 25～40 s。
- `test_selection.py` 只改受介面影響的（替身語言 `StandIn` 的 `target_of` 回傳 `Run`），不加條數。

## 5. 驗證（檢證者 Opus／high）

1. 單元測試：第 4.6 節；Mac 上 `mutation.*` 全過。
2. **重放**（範圍是 merge base..head；建置模型用本工作樹在自己 head 上 configure 的 `test` 建置，#576 的同一個限界）：
   - #545 `fb6bd6800..038a89583`（`build/ci/` 的 `.py` 5 份）、#558 `80a2e9ad1..04417d3f6`（`tests/common/mutation/` 3 份）、#549 `906b6bc89..649c954d4`（`local_check.py`、`merge_step.py`）、#576 `183ab3bd9..018ac6670`。
   - 每個 PR 新舊逐條比：自動產生的 Python 突變（條數、各對到哪條 CTest）、被上限切掉的、列成「沒有測試會跑到」的；command 型「測試被改」收窄後舊選、新不選的，逐類寫改判定的五點（第 9 節）。
   - 必含：#545 的 `local_check.py`、`hint_hook.py`、`ci_scope.py` 改動行有可套運算子的，都產生突變，且分別對到 `build.ci.local_check`、`build.ci.hint_hook`、`build.ci.ci_scope`。
   - C++ 不變：#510 `1c640ff95..f88256cff`、#521 `8fa37a653..3fe7fc9fe` 重放，選到的集合和 master 的 `selection.py` 完全相同（只有理由的寫法因 (a) 不同）。
3. Mac 執行：#545 重放裡自動產生的 Python 突變（上限內，≤ 40 條），在 `038a89583` 的臨時工作樹用本分支的 runner 跑；存活逐條分類（等價／漏測）。另跑本分支自己的選取（含 `sel-py-` 與自動產生的）。
4. Linux 端到端：一次 `container_run`（plan → start → wait → collect，≤ 20 條，含自動產生的 Python 突變），確認 command 型的自動清單在容器裡跑得起來、台帳帶 `operator`／`line_sha`。時段向主會話申請。
5. 改判定的檢證：第 9 節。

## 6. 〈後續小事〉裡等這張卡的列（`rebuild-batch-plan.zh-Hant.md`，行號照 `a5cd4103b`）

- :446 Python 改動行的自動產生：**本卡**。(a)「`.py` 由哪個測試指令守」：第 4.1 節〈要跑的測試〉，取 CTest 的 `unittest discover` 型測試裡最聚焦的一條，改寫成 runner 的命令。(b)「沒有清單的 38 份」：照 Q4-B 列出、不報錯，不補清單（10.3：日常以改動行的自動產生為主，人手清單只留給條款）。現在的數字是 70 份非測試的 `.py` 裡 22 份沒有測試會跑到，其中 13 份是產生資料的腳本（第 2 節）。
- :448 command 型的「測試被改」以目錄判定：**做**（第 4.2 節）。Python 的 `tests_run_by` 就是它的解法。
- :452 七項重構：
  - (a) `Reason(kind, detail)`：**做**。本批要給自動突變加第 3 種的理由，分層會多一種來源，`startswith` 要多一處。
  - (b) `OPERATORS` 與 `CLASSES` 重複：**做**。加了 Python 表之後重複變成三份。
  - (c) cat-file 解析、`git()`、`REPOSITORY` 的多份實作：**不做**。橫跨 `catalogs.py`、`ledger.py`，語意已經分歧（缺檔時一個丟例外、一個回 None），要另判哪個對；本批不動那兩個檔。觸發條件不變。
  - (d) 送進容器的檔案清單手寫：**不做**。`Python` 物件放在 `selection.py`，容器不 import `selection.py`，清單不變。
  - (e) selection 頂層 import ledger：**不做**。本批不改 import。
  - (f) AUTO 的重用特例：**做**（第 3 節；不做的話 Python 的自動突變在 `reusable` 會 `KeyError`）。
  - (g) bool 通過 int 的檢查：**做**（一行）。
- :451 platform 由 BuildModel 自己帶：**不做**。本批不改平台判定；Python 的自動突變不寫 `platforms`。觸發條件不變。
- :447 漏抓率看不到被切掉的第 3 種：**不做**。本批不動 `ledger.py`。
- :450 沒有檢查 `find` 在 head 剛好一次：**不做**。本批不動 `find_replace.py`，也不動 L1 的清單驗證。
- :174 GPU 環境設定兩處、:176 #516 的三件：**不做**。本批不動 `container_run.py`（第 2 節：command 型落在 CPU 步驟，不必改）。
- :219 突變 runner 收斂：**不做**。觸發是「`authority_scan` 的突變進台帳、或被 `container_run` 跑」；本批之後 `authority_scan.py` 的改動行會產生自動突變、經主 runner 跑 `authority_scan.selftest` 的 unittest，但 `authority_scan/mutations.json` 這份清單仍由它自己的 runner 跑、不進台帳，觸發不成立。寫進 dev_log 供主會話判斷。

## 7. 成熟方案的對照

- **mutmut**（`boxed/mutmut` main，`src/mutmut/mutation/mutators.py`、`file_mutation.py`，12-22 讀；網頁取得，沒有行號，下面寫符號名）：
  - 用 libcst 解析（`create_mutations`）；運算子一對一（`_operator_mapping`：`+`↔`-`、`<`↔`<=`、`>`↔`>=`、`==`↔`!=`、`and`↔`or`；`_keyword_mapping`：`is`↔`is not`、`in`↔`not in`；`operator_name`：`True`↔`False`；`operator_remove_unary_ops`：拿掉 `not`）。本卡照這組。
  - 數字 `n → n+1`、字串加 `XX`、指定改成 `None`、引數拿掉等：本卡不做。10.3 只定五類，每行一條；字串類對我們的工具（多半在比對訊息）大量等價，要加先看里程碑的有用率。
  - 不分型別，`+` 對字串照樣換（`operator_swap_op`）。本卡多做「字面值的串接不產生」，照 10.3 對照組的修正 1。
  - 跳過三引號字串（假設是文件）、decorator、annotation（`_skip_node_and_children`）。本卡跳過 docstring 與 decorator，annotation 裡沒有本卡的運算子。
  - 每個運算子出現處一條；本卡每行一條（10.3、#576 4.3）。
- **cosmic-ray**（`sixty-north/cosmic-ray` master，`src/cosmic_ray/operators/`）：parso 解析；二元與比較運算子取全排列（`itertools.permutations`），`True`↔`False`、`and`↔`or`，數字 ±1。每行一條時全排列沒有意義，不採。
- **差異**：兩者都在函式內（mutmut：只突變函式與方法）。本卡照行，不限函式內：我們的腳本多在模組層定常數與表，`if __name__` 那行另外跳過。
- **測試對應**：mutmut 跑整套測試（或依 coverage 選）；cargo-mutants 跑該 package 的測試（#576 第 3 節）。本卡取 CTest 裡最聚焦的一條，照 #576 Q5-A 的同一個取捨（快，代價是別處殺得掉的會記成存活）。

## 8. 限界

- 只看得到這個平台 configure 進來的 CTest 測試（Mac 的建置；同 #576）。
- import 圖用路徑結尾比對，不追 `sys.path` 與動態 import（`importlib`、`runpy`）；會多對，可能少對：只用 `importlib` 載入的模組會列成「沒有測試會跑到」。
- 只跑一條 CTest 測試：別的測試殺得掉的突變會記成存活，分類時看得出（台帳有命令）。
- 逐次台帳的有用率跨語言合算（運算子類別名相同）。要分語言時再加 `language` 欄位（改台帳格式，停止條件 6）。
- 型別不明的字串串接仍會產生（第 7 節）。
- 直接跑腳本的 CTest 測試不當候選（第 4.1 節第 5 點）。
- catalog 不算 command 型命令的 fixture（第 9 節），前提是沒有被突變命令跑到的測試讀真的 catalog（`mutation.catalogs_at_head` 讀的是 HEAD，不受工作樹上的突變影響；find 檢查卡加的 CTest，由 `tests/common/mutation/catalog_finds.py` 直接執行，檔名不是 `test_*.py`，discover 的命令跑不到它）。將來加了這種測試（例：檢查所有清單格式的測試），這條規則就不成立；登記 dev_log〈後續小事〉候選，觸發條件「新增讀 repo 真實清單檔的測試時」（修訂 1；CMake 的一半由修訂 3 撤回）。
- C++ 測試執行檔的 fixture（`touched`）仍用 `fixture_ignored_*`，command 型的 fixture（`is_fixture`）修訂 3 起用另一套規則：`CMakeLists.txt` 在兩條路徑上的判斷相反（command 型算 fixture，測試執行檔不算）。本批不動 `touched`（動了 C++ 的重放就會不同，停止條件 3），併進〈後續小事〉「C++ 測試側的不對稱」，觸發條件不變（修訂 4，D2；第 2 輪純審查 M1）。C++ 命令點名的目錄下有 `.cpp` 被改時，會蓋過 doctest 的 case filter 而整條重選：這是 master 的 `names_changed_path` 原本的行為，修訂 3 只是縮小，不是新造成的。
- 以下是修訂 3 補寫的（設計審查、純審查提的，主會話定寫成限界）：
  - `if __name__ == "__main__":` 那一行跳過，但它的本體照樣產生突變；本體只在直接執行時跑，被 import 的測試殺不掉，會記成存活，分類時看得出（純審查 M1）。
  - import 用路徑結尾比對，同名模組會同時對到多份（純審查 M3）；和 C++ 的 include 一樣，多對不少對。
  - `-m unittest -v <檔>`、`-m unittest <模組名>` 這種不經 discover 的寫法不解析（設計審查 L2）：不當 `target_of` 的候選；當清單條目的命令時 `tests_run_by` 回 None，它載入的測試檔與 helper 被改時不重選，只剩命令點名的檔本身。現在 Python 的 CTest 測試 67 條（discover 44 條、直接跑腳本 23 條、這種寫法 0 條）；清單裡用這種寫法的有 `tests/common/assembly/mutations.json` 的 24 條（第 2 輪設計審查 L-c）。
  - 測試以子程序跑的腳本（`subprocess` 執行某個 `.py`），import 圖看不到（設計審查 L5）：那份腳本可能列成「沒有測試會跑到」；它若在 Python 命令點名的目錄下，被改時也不算 fixture（它是讀這條命令的語言的程式碼）。現在 discover 命令的目錄下有 4 份候選（`gen_numbers.py`、`console_check.py`、`run_with_environment.py`、`generate_test_fonts.py`），那些目錄的測試都不以子程序跑它們，實例 0（第 2 輪設計審查 L-d）。C++ 與 cmake 的命令把它們算 fixture（修訂 3 起，同 master）。
  - 同一份檔分給兩個測試模組測時（例：`selection.py` 的 Python 部分由 `test_selection_python.py` 測），`target_of` 照「`test_<檔名>.py` 優先」選到 `test_selection.py`，另一半的突變會記成存活（假漏測）。Linux 端到端的 12 條自動突變裡有 9 條屬這類，改跑 `test_selection_python.py` 後被殺（證據 `linux-e2e/`）。不改排序，靠台帳分類看出；登記〈後續小事〉候選（修訂 3，Q7）。
  - 上限由各語言共用，不分語言公平分配：一個 PR 同時改 C++ 與 Python 時，誰被上限切掉照 10.8 的分層與 `operator_order`，不保證兩個語言都有（修訂 3，Q6；第 9 節）。同一層裡的次序是「降權 → 運算子排名 → 路徑字母序 → 行號」，所以同一個運算子時，`build/…` 的 Python 排在 `engine/…` 的 C++ 前面、`tools/…` 排在後面；混合範圍的證據只測到運算子排名不同的競爭（第 2 輪設計審查 L-e）。
  - 改寫後的命令在 repo 頂層跑（runner 的 cwd）。CTest 的 `WORKING_DIRECTORY` 與 `ENVIRONMENT` 不讀；現在 Python 的 CTest 測試都沒有設定。checkout 外的絕對路徑（例：放在 checkout 外的建置目錄）原樣留下，到容器裡會跑不起來（runner 的 baseline 失敗，看得到）；現在 0 條（第 2 輪設計審查 L-h）。

## 9. 改判定的檢證（command 型「測試被改」的收窄）

- (a) 守的性質：command 型突變的驗證本身被改時，這條突變要被重跑。
- (b) 放寬的面：命令點名的目錄下，非測試、非 fixture 的檔被改，不再算「測試被改」。共四類：產品 `.py`（這條命令的測試不 import 的，或突變自己的 `file`；修訂 4 起，測試 import 的、在測試目錄下的產品算檢查）、`.md`、catalog（`*mutations.json`，修訂 1）、別條命令的測試模組（同一目錄下、這條命令的 `-p` 不載入的 `test_*.py`；設計審查 M2，修訂 3 補列）。修訂 1 列的 CMake 建置檔由修訂 3 撤回，又算 fixture。
- (b2) 放寬的另一面（修訂 3，Q6）：自動產生的 Python 突變和其他突變共用上限。原本只有 C++ 與清單條目競爭的 PR，現在 Python 的改動行也進來，同一個上限下，原本會跑的清單條目或 C++ 自動突變可能被切掉。切掉的列在選取檔的 `cut`；分層照 10.8（改動行那一層先），不分語言。
- (c) 收緊的面：
  - `test_helpers` 列名的 helper 被改，會選到載入 import 它的測試模組的命令（原本只有 helper 在點名的目錄下才選到）。
  - 直接跑腳本的命令：腳本本身，以及它 import 的、在測試目錄下的模組被改，都算「測試被改」（修訂 3，Q3）。原本只看命令點名的檔，import 的模組看不到。
  - discover 的命令：測試模組 import 的、在測試目錄下的模組（沒列名的 helper、guard 這類產品）被改，都算「測試被改」，不論在不在點名的目錄下（修訂 4，D1-A'）。第 2 輪設計審查 M-1 指出的「沒列名的 helper 被改弱、看不到」因此不再發生。
- (d) 放寬的那一面誰繼續守：
  - 產品檔的改動，由第 1 種來源（`find` 落在改動行）與自動產生守。突變自己的 `file` 被改時（修訂 4）：落在改動行上的由第 1 種來源選到，例：合成的 guard 範圍裡 `we-k5-entity-store-dropped`（kernel_guard 自己的突變、命令直接跑 kernel_guard），kernel_guard 改到它那一行時就會選到。
  - `.md` 不是驗證。
  - catalog（修訂 1）：清單條目的改動由 entry 來源（新加或改過的）守。command 型的命令不讀 repo 裡真的清單檔。
  - 別條命令的測試模組（修訂 3）：這條命令不載入它；它改了不改變這條命令的檢查。
  - 上限的擠壓（修訂 3）：被切掉的列在 `cut`，下次同分支的 push 照沿用規則補跑；里程碑全量時都跑。
  - 重放時逐條列出舊選、新不選的，確認每條屬於上面四類之一（第 5 節第 2 步）。
  - 查證的根據（修訂 1）：
    - 本卡在 `038a89583`（#545）用 `git grep` 查過：這 19 條的命令（`unittest discover -s tests/common/ci -p test_{workflow_gates,product_registry,release_pipeline,package_checks,hint_hook}.py`），以及它們 import 的模組，都不讀 `harness_hooks_mutations.json`。
    - 主會話在 master 用 `git grep` 查過：讀 `mutations.json` 的測試（`test_merge_step`、`test_builds`、`test_catalogs` 等），讀的都是自己在暫存目錄寫的 fixture，不讀 repo 裡真的清單檔。
    - 修訂 1 對 CMake 的查證是錯的（修訂 3）：`test_workflow_gates.py:157` 的 `cmake_sources()` 用 `git ls-files` 讀 repo 裡全部的 CMake 檔。
- (e) 證據：重放輸出與逐條比對放在證據目錄（第 11 節）的 `replay/`（修訂 1）與 `revision3/replay/`（修訂 3）。
  - 修訂 1 的 40 條逐條列在 `replay/classify.txt`；其中 21 條（CMake）在修訂 3 又選回。
  - 修訂 3 的 115 條（#545 19 條、合成 guard 範圍 96 條）逐條列在 `revision3/replay/lost.tsv`。那裡的理由是 master 的理由，master 只回第一個命中的路徑；每條對到的全部路徑由第 2 輪設計審查用 `allpaths.py` 重算（證據 `review2/design-scripts/`），#545 的 19 條另外對到「別條命令的測試模組」2 個路徑，都在 (b) 的類別裡。
  - 核准頁的判定清單標「放寬」。

## 10. 要使用者定的（已定）

- **Q1-A，使用者 12-22 定**（原話「照建議，最小擴充，核准動工」，主會話轉）。C++ 測試側留在 Chooser 的不對稱列進 dev_log〈後續小事〉候選，觸發條件「下一個語言物件」或「下次動 `touched`／`touch_source`」。
- **Q1：語言物件的介面怎麼改，Python 才能是「加一個語言物件」？**（第 3 節；碰到使用者 12-21 的 Q9-A）
  - 機制：Q9-A 把四個點收成介面，但呼叫的一方仍把 `target_of` 的回傳當 CMake target，「測試被改」這一側也只有 C++ 的規則。Python 的測試是一條命令，兩處都放不進去。
  - A：最小擴充。`target_of` 改回傳「怎麼跑」（執行欄位）；加第五個點 `tests_run_by`（一條命令載入哪些測試檔）。C++ 的 doctest、include 圖留在 Chooser（照 Q9-A 的最小版）。估時已含在第 1 節。
  - B：完整版。A 之外，把 C++ 的測試這一側（doctest 案例、include 圖、fixture）也搬進 `Cxx`，Chooser 只問語言物件。再加 4～6 h、約 300 行；C++ 的重放要逐條相同。
  - C：不改介面。Python 物件回傳假的 target，或在 `command_reason` 寫死 `unittest` 的解析。就是 brief 說的「繞過去」：Chooser 開始認得 Python，下一個語言又要再繞。
  - 本卡的看法：**A**。兩處都是 Python 一定要回答、現在答不了的地方（不是猜將來）；B 搬的是 C++ 現在能用的部分，沒有第二個語言需要它，等第三個語言或 C++ 的測試規則要改時再搬。A 留下的不對稱，登記〈後續小事〉，觸發條件「下一個語言物件」或「下次動 `touched`／`touch_source`」。

## 11. 證據、停止條件、PR 大小、待開卡

- **證據**：主 checkout 的 `build/evidence/v8-arch-gyo2-harness-mutation-python/`。現有 `probe/`（原型 `probe.py`、`probe_nolit.py` 與輸出、configure 的 log）。工作樹會話寫主 checkout 用 shell。
- **停止條件**（任一成立就停，回報主會話）：
  1. 實作時發現 Chooser 還得認得 Python 的別的東西（第 3 節兩處以外）。
  2. 重放 #545：第 5 節第 2 步「必含」的任一條沒產生、或對到別的 CTest 測試。
  3. 重放 #510、#521：C++ 選到的集合和 master 不同。
  4. command 型收窄後，舊選、新不選的有任一條不屬於第 9 節 (b) 列的類別（原本兩類，修訂 1、3 補列）。
  5. 改寫成 runner 形式的命令在 Mac 上的 baseline 失敗（CTest 跑得過、runner 跑不過）。
  6. 要改 runner 的判定，或台帳的格式（`operator`、`line_sha` 填值以外）。
  7. Q1 選 B 時，C++ 的重放和 master 有任何不同。
  8. 估時超過 1.5 倍（32 h；Q1-B 時 40 h）。
  9. 被 hook 或權限擋下，或結果和本宣告的前提不同。
- **PR 大小**：`selection.py` 約 +450／−80、`test_selection_python.py` 約 450、`test_selection.py` 約 30、`run_mutations.py` 約 10、條款突變約 220、文件（宣告、dev_log、README）約 600，合計約 1850 行，在 2000 行以下（Q1-B 再加約 300，會超過；超過時不拆，理由同 #576 第 8 節：兩個都是規則類，要說兩次「合併」，L1 也多一輪）。
- **待開卡清單**：無。Q1-A 留下的 C++ 測試側不對稱登記〈後續小事〉（第 10 節）。
- **依賴**：無（#576 已合併）。

## 12. 修訂

### 修訂 1（2026-12-22，停止條件 4，主會話定 Q2-A）

- **經過**：重放時，舊版選、新版不選的有 40 條，都不在原本第 9 節 (d) 的兩類（產品檔、`.md`）裡：
  - #545 的 19 條 r0b3：舊理由是「`tests/common/ci/harness_hooks_mutations.json` changed」，也就是點名目錄下別的 catalog 被改。新版 `is_fixture` 排除 catalog；這一點原本第 4.2 節沒寫，是實作時加的。
  - #549 的 21 條（19 條 r0b3、2 條 harness_hooks）：舊理由是「`tests/common/ci/CMakeLists.txt` changed」。新版照第 4.2 節的 `fixture_ignored_names` 排除。
  - 照停止條件 4 停下，回報主會話。
- **決定**：主會話定 Q2-A（程式不改，宣告補寫）。理由（主會話原話摘要）：這兩類檔都不是 command 型突變要跑的那條命令的輸入；清單條目的改動本來就由 entry 來源守；命令自己直接跑，不經過 CTest 的登記。
- **改了哪裡**：第 4.2 節（fixture 不含 catalog）、第 8 節（新加一條限界與〈後續小事〉候選）、第 9 節 (b)(d)(e)。
- **同一次重放還抓到一個回歸，已修**：CTest 命令用雙斜線接 root（`GYO_PVP_CONTENT=<root>//assets/object_fps_pvp`）時，新寫的 `relative()` 把去掉 root 後的 `/assets/...` 當成絕對路徑拒掉，#521 因此少選 2 條（C++，停止條件 3）。補上測試 `Tests.test_a_ctest_command_joining_the_root_with_a_doubled_slash_names_the_directory_under_it`：撤掉修法時失敗，放回後通過。修好後 #510、#521 的選取集合、執行清單、cap、各層都和 master 相同，只有理由的寫法不同。

### 修訂 2（2026-12-22，實作時的增減）

- **解析不了的檔**（第 4.1 節「程式行」）：整份不產生，但**不**計入摘要的「跳過的行」。理由：那一欄的意思是「產生了、但 `find` 在檔裡不是剛好一處」，混進「解析不了」會讓那一欄讀錯；解析不了的 `.py` 會在它自己的測試裡失敗，不必由選取報。
- **條款突變**（第 4.4 節）：19 條，不是暫定的 16 條。第 4.4 節的清單本來就列了 18 項（運算子表 7、測試判定 3、import 圖 1、target 3、`tests_run_by` 2、沿用 1、runner 1）；再加修訂 1 的 1 條（catalog 算 fixture）。寫法上的取捨：
  - 「字串裡的運算子也產生」寫成「照該行文字第一次出現的位置換掉運算子」（`sel-py-operator-in-string`），這是用文字而不用 token 時會犯的錯。
  - 「不檢查 CTest 有沒有跑那個測試模組」寫成「讀 CTest 測試的模組時不看 `-p`」（`sel-py-ctest-pattern-ignored`）。
  - 「`.md` 算 fixture」寫成「不看 `fixture_ignored_extensions`」（`sel-py-ignored-extension-fixture`）：`.md` 不算 fixture，是設定檔說的，不是程式碼裡寫死的。
  - Mac 上第一次跑 18/19：`sel-py-test-name-unknown` 存活。原因是測試的漏洞：測試把 `test_orphan.py` 改成 `LIMIT = 2`，那一行沒有可套的運算子，所以就算誤判成產品檔也不會列出。測試改成 `LIMIT = 0` 後被殺，19/19（證據 `clauses/`）。
- **單元測試的位置**（第 4.6 節）：
  - `test_selection_python.py` 18 條，Mac 4.8 s。
  - runner 的 `PYTHONDONTWRITEBYTECODE` 測試放在 `test_run_ledger.py`（1 條）：那裡就是測 `run_mutations.main` 的模組。
  - `test_selection.py` 加 1 條：修訂 1 的雙斜線回歸測試，主會話要求照「先寫會失敗的測試、再修」補上。和第 4.6 節「不加條數」不同。

### 修訂 3（2026-12-22，設計審查與純審查之後，主會話定 Q3～Q9）

- **經過**：兩份審查（設計審查、純審查，各 Opus／high，讀的是 `d5f31762c` 的乾淨工作樹）提出的項目，主會話逐項定了處理。下面是改程式的，和改寫成限界的（第 8 節）。
- **Q2-A 的 CMake 部分前提錯誤，由修訂 3 撤回**（Q4-A）：
  - 錯在哪：修訂 1 說「沒有測試讀 `tests/common/ci/CMakeLists.txt`」。實際上 `tests/common/ci/test_workflow_gates.py:157` 的 `cmake_sources()` 用 `git ls-files` 讀 repo 裡全部的 CMake 檔（`649c954d4` 與 `a5cd4103b` 都在同一行）。
  - 怎麼錯的：本卡查證時用 `git show` 的迴圈加了 `2>/dev/null`，錯誤被吞掉，輸出是空的，被當成「沒有讀」。主會話給的理由（「不是命令的輸入，命令自己直接跑，不經過 CTest 的登記」）也沒查測試會不會讀這些檔。
  - 改成：CMake 建置檔又算 command 型的 fixture，只排除 catalog（第 4.2 節、第 8 節、第 9 節）。#549 那 21 條又選得到（證據 `revision3/replay/`）。
- **改程式的**（先寫失敗的測試：7 個測試方法、8 處失敗〈腳本那條有 2 個 subTest〉，修法後通過，證據 `revision3/tests-before-fix.txt`）：
  - Q3（設計審查 H1）：直接跑腳本的命令，`tests_run_by` 回傳腳本本身，加上它遞移 import、在測試目錄下的模組（第 4.1 節）。修訂前，guard 被改弱時，guard 負責殺的突變一條都不會選到。合成的「只改 guard」範圍（`a5cd4103b..73ba02873`）：master 選 112 條，其中直接跑 guard 的 16 條；修訂前的本分支選 0 條，修訂後選回這 16 條（其餘 96 條是點名目錄下的產品 `.py`，第 9 節 (b)）。#539 本身在 master 與本分支都 Unresolved（那段範圍有 4 條過期的清單條目，#576 修掉的那些），無法直接重放。
  - Q4-A：上面。fixture 的判定改成：不是文件（`document_directories`、新設定 `document_extensions`）、不是 catalog、不是讀這條命令的語言的程式碼（第 4.2 節）。
  - Q5-B（純審查 H2）：測試 helper 改由 `select.json` 的 `test_helpers` 明列（第 4.1 節）。
  - Q8（設計審查 M6）：關鍵字引數的值、參數的預設值也降權（第 4.1 節）。修訂 4 由主會話改判為 D3-B：只降權參數預設值。設計審查 M6 的統計：全 repo 的 `.py` 可產生的 5052 條裡，關鍵字引數的常數 576 條（約 11%）；#576 的重放裡，399 條 Python 自動突變中 constant 72 條（第 2 輪設計審查更正：原本這裡寫成「#576 的重放裡的大宗」，錯）。
  - 設計審查 L1：`not (a or b)` 原本會連括號一起拿掉，產生語法錯誤（記成被殺，5 處）；改成只拿掉 `not` 與它後面的空白。
  - 純審查 H1：改寫成 runner 的命令保留 CTest 的其餘引數（第 4.1 節）；M6：discover 的 `-k` 照取值的選項解析；M4：`ctest_modules` 的快取鍵改用建置模型的內容（原本用 `id()`）；L1：`Run.fields` 複製後再放進突變；L2、L3：`same` 改名 `compared_form`、`find` 與 `reusable` 的參數 `generated` 改名 `generated_mutants`（原名遮住同名函式）；L4：兩個語言「取第一個沒降權的候選、都降權才取第一個」抽成共用的 `first_kept`（抽出後 #510、#521、#545 與混合範圍的重放和抽出前逐欄相同）。
- **沒寫進原宣告、實作時做了的**（設計審查 L4，補記）：
  - `relative()` 結尾做 `normpath`（`tests/./x`、`a/../b` 這類寫法和 repo 路徑比得起來），root 也認建置模型的 root 與它 resolve 後的路徑（不只 repository 的 root）。
  - 自動突變也套沿用規則裡的「測試被改」：它的測試被改時重選（第 3 節的 (f)，條款 `sel-py-generated-reused-after-test-change`）。
  - 串接的判定（第 4.1 節「算術」）也把 list comprehension 當成 list 的顯示式（`[x for …] + rest` 不產生）。
  - 回傳：`return` 的運算式跨行時不產生（替換寫成單行的 `find`，跨行做不到剛好一處）。
  - `test_changed` 的「命令點名的檔本身」：修訂 2 時是「沒有語言讀這條命令時才算」；修訂 3 起是「不是讀這條命令的語言的程式碼就算」。所以 Python 讀的命令直接點名的別種語言的檔或非程式檔（例：`cvtt.texture_tool` 點名的 png）也算「測試被改」，和 master 相同；只有那個語言自己的程式檔交給它的 `tests_run_by`（第 2 輪設計審查）。
  - 改寫命令時，CTest 命令裡的 `-t` 原本被丟掉，修訂 3 保留（純審查 H1）。
- **第 9 節的補寫**：(b) 加「別條命令的測試模組」一類（設計審查 M2）；(b2) 上限的擠壓（Q6）；(c) 腳本命令的收緊。`lost.tsv` 改成每條列出舊版的全部理由，再逐條歸類（設計審查 M2）：#545 有 19 條 catalog，合成的 guard 範圍有 96 條產品 `.py`，沒有歸不進去的。
- **上限的擠壓**（Q6，重放的量）：舊版會跑、新版被切的清單條目：#558 7 條、#549 20 條、#576 9 條。全部列在 `cut`，原因是 Python 的自動突變在改動行那一層，排在「測試被改」那一層之前（10.8）。合成的混合範圍（C++ 與 Python 各改 30 行，上限 14）：C++ 自動突變 9 條全跑，Python 選 8 條跑 5 條。
- **單元測試**：`test_selection_python.py` 23 條（新加 5 條、改 2 條），Mac 約 8 s。
- **限界**（第 8 節）：main guard 的本體（純審查 M1）、路徑結尾多對（M3）、不經 discover 的 `-m unittest` 寫法（設計審查 L2）、子程序跑的腳本（L5）、同一份檔分給兩個測試模組時的假漏測（Q7）、上限不分語言（Q6）、cwd。
- **不改的**（主會話同意）：純審查 M5（效能，Mac 4 s 以內）、M7（`test*.py` 預設樣式照 unittest）、L5～L7；設計審查 M4（Mac／Linux 的步驟，Mac 已跑）、M5（拆測試，寫成限界）。
- **條款突變**：`sel-py-` 從 19 條增為 28 條：
  - 新增 9 條：`script-not-checked`、`script-imports-ignored`、`cmake-not-fixture`、`other-language-not-fixture`、`keyword-constant-first`、`default-constant-first`、`not-takes-parenthesis`、`k-taken-positional`、`no-bytecode-flag-added`。
  - 改寫 5 條（被修訂 3 改到的程式）：`helper-mutated`、`imported-by-tests-is-test`、`catalog-fixture`、`generated-reused-after-test-change`、`start-not-relative`。
  - 改名 1 條：`ignored-extension-fixture` → `document-fixture`（`.md` 改由 `document_extensions` 說）。
  - #576 的 `sel-reuse-auto-test-ignored` 的 `find` 跟著參數改名，`sel-demoted-first` 的 `find` 跟著 `first_kept` 改。

### 修訂 4（2026-12-22，第 2 輪審查之後，主會話定 D1～D3）

- **經過**：修訂 3 的差異（`7ec25a535..f43e56ab5`）過第 2 輪審查（純審查、設計審查，各 Opus／high，讀 `f43e56ab5` 的乾淨臨時工作樹；證據 `review2/`）。設計審查的結論是可以進最後一次 L1，沒有程式回歸。要決定的三項由主會話判（主會話說明：三項都沒有推翻使用者的決定，Q5、Q8 是主會話判的，所以由主會話改）。
- **D1-A'**（純審查 M2、設計審查 M-1）：discover 與腳本命令判「哪些 import 算檢查」原本用兩套規則；同一個檔在不在檢查裡，要看是誰 import 它，沒列名的 helper 被改弱時看不到。改成兩個概念分開：
  - 檢查＝載入的檔＋它們遞移 import、在測試目錄下的模組，扣掉突變自己的 `file`（第 4.1 節）；
  - `test_helpers`（Q5-B）的語意縮小成「只決定不產生自動突變」。
  - 主會話的理由：B（兩邊都用 `test_helpers`）把兩件不相干的事綁在一起，列名一個 helper 就同時失去它的突變；C（只改文件）留著看不到的那一面。
  - 重放：8 個範圍選到的集合和原型相同；只有合成的 guard 範圍和修訂 3 不同，少 1 條、多 2 條。少的是 `we-k5-entity-store-dropped`，由改動行來源守（第 9 節 (d)）；多的是經由 kernel_guard 殺的 `source_text.py` 的突變（第 2 輪設計審查 L-f）。C++ 仍和 master 逐欄相同（證據 `revision3/replay/r*-r2.json`）。
- **D2**：`touched` 不動，寫成限界（第 8 節），併進〈後續小事〉「C++ 測試側的不對稱」。
- **D3-B**：主會話改判 Q8，只降權參數預設值，呼叫端的關鍵字引數照常排序（第 4.1 節）。理由：`check=`、`exist_ok=` 是行為開關；降權後在上限下跑不到，台帳收不到有用率，判斷會自我封閉。登記〈後續小事〉候選「里程碑全量時，看關鍵字常數與參數預設值的有用率，再決定降權範圍」。重放：只有上限內的排序變了（#549 換 2 條、混合範圍換 1 條）。
- **本卡自己處理的**（主會話同意）：
  - discover 的參數照 unittest 自己的 parser（CPython `Lib/unittest/main.py` 的 `_getParentArgParser`、`_getDiscoveryArgParser`）用 argparse 讀：`--pattern=x`、`-pfoo`、`--durations 5` 都對（純審查 L4）。
  - 改寫命令時，接在選項上的路徑（`--start-directory=<root>/x`）也改成相對於 repo（L7）。
  - `ctest_modules` 的快取鍵加 root（L6）；測試的 `change()` 改成明確的 `model` 參數（L10）。
  - 不改：`Run` 的 frozen 與 deepcopy（L5：deepcopy 在唯一的使用處，換成不可變型別要改 C++ 那邊的建構）、候選改 NamedTuple（L8：會動到 C++ 的運算子表）、`test*.py` 寫死（L9：第 1 輪 M7 已定，照 unittest 的預設）。
  - 文件：第 2 輪設計審查指出的數字與事實錯誤（33、8、16、576）、第 9 節 (c)(e)、停止條件 4、第 8 節的 L-c、L-d、L-e、L-h、第 1 輪 L4 的補記。
- **第 8 節 catalog 的前提**（主會話轉 find 檢查卡的消息）：find 檢查卡在 L1 加 `mutation.catalogs_at_head`，它讀 repo 裡所有真的清單檔，所以「沒有測試讀真的 catalog」字面上不成立。改寫成「沒有被突變命令跑到的測試讀真的 catalog」：它讀的是 HEAD，不受工作樹上的突變影響。
- **單元測試**：先寫的 4 條失敗（argparse、`=` 路徑、D1、D3；證據 `review2/tests-before-D1-D3.txt` 與 commit `ef39dbae0` 的說明），修法後通過。`test_selection_python.py` 24 條。
- **條款突變**：`sel-py-` 從 28 條增為 30 條：
  - 新增 2 條：`joined-path-absolute`、`own-file-is-test`。
  - 改寫 3 條：`k-taken-positional`（argparse）、`script-imports-ignored` → `test-directory-imports-ignored`（D1）、`keyword-constant-first` → `keyword-constant-demoted`（D3，方向反過來）。
  - `default-constant-first` 跟著測試改名改 `expect`。
