<!-- batch: v2-ci-warning-gate -->
# L1 的警告關卡：事前宣告（`v8-arch-gyo2-ci-warning-gate`）

任務卡，2026-11-29。**2026-11-29 使用者在 side chat 審第 10 節：Q1～Q4 都「照建議」**（主會話轉來，記在 gyo2 HANDOFF 75bdee29 的 `v8-arch-gyo2-ci-warning-gate-q1`～`-q4`）。**2026-11-29 使用者在主會話核准動工**（「#384 #389 核准，動工」；HANDOFF 575a37c3 `v8-arch-gyo2-ci-warning-gate-approved`），第 1 節的基準清單一起確認。作者 Opus 5.5／high，不開子 agent。

決定的出處：`docs/architecture/target/v2/HANDOFF.md` 的 `v8-arch-gyo2-ci-warnings-baseline`、`v8-arch-gyo2-ci-warnings-maybe-uninit` 兩列；`docs/dev_logs/2026_11_29_gyo2_ci_warnings.zh-Hant.md` 第 4、5 節與附錄 A。

---

## 0. 前提與結論

### 0.1 已定的前提（這份宣告不推翻）

| 前提 | 出處 |
|---|---|
| warnings-as-errors 選 C：L1 數 build log 的警告，跟基準比，有增加才擋；既有的不擋；數量 >0 時出 annotation 集中顯示 | HANDOFF `v8-arch-gyo2-ci-warnings-baseline` |
| 計數規則沿用 #385 的 `table.py`：只算「檔案:行: warning:」形式的編譯診斷（GCC／Clang 的 `path:line:col: warning: … [-Wxxx]`，MSVC 的 `path(line,col): warning Cnnnn:`），同一個「檔案:行:種類」只算一次 | dev_log 第 1 節、附錄 A；`table.py`（主 checkout `build/evidence/gyo2-ci-warnings/table.py`） |
| 5 個 GCC `-Wmaybe-uninitialized` 誤報選 C 不處理：不加 `-Wno-maybe-uninitialized`、不加 pragma，留在基準裡 | HANDOFF `v8-arch-gyo2-ci-warnings-maybe-uninit` |
| 不改第三方原始碼；第三方 target 已用 `-w`／`/w`（inkcpp、SPIRV-Cross） | dev_log 第 3 節 |

### 0.2 結論

L1 三平台的 job 在建置後多一個步驟：一支 Python 腳本讀這次的 build log，照 `table.py` 的規則數出警告，跟 repo 裡的基準檔比。**基準外的警告讓 job 失敗**（`::error` annotation），基準內的照樣出 `::warning` annotation、不擋。現在的基準只有 linux-x64 的 5 個 `-Wmaybe-uninitialized`；macos-arm64、windows-x64 是 0。

---

## 1. 基準清單

來源：gyo2 全量 CI run 46233816164（`f9cf9a75`，#388 合併；之後到 `f645033c` 只改文件），三個 L1 job log 用 `table.py` 數。證據放主 checkout 的 `build/evidence/gyo2-ci-warning-gate/baseline-46233816164/`。

### linux-x64（GCC 14.2，`ci-linux`）：5 個

| # | 檔案:行 | 種類 | 是什麼 | 觸發的 TU |
|---|---|---|---|---|
| 1 | `<std>/c++/14/bits/shared_ptr_base.h:343` | `-Wmaybe-uninitialized` | Kernel `Column<Mesh3d>::~Column()` 的 swap，`Mesh3d::model` 的 `shared_ptr` | `world_render/src/WorldRenderModule.cpp` |
| 2 | `<std>/c++/14/bits/stl_vector.h:105` | `-Wmaybe-uninitialized` | `RenderPass`（variant）裡 `Pass3D`／`PassDepth` 的 vector 成員 | `render/src/Compose.cpp`、`object_connect` 的 `Drawing.cpp`、`sdl_gpu` 的 `HdrTests.cpp`、`Pass2DTests.cpp`、`render` 的 `Pipeline3dTests.cpp`、`PipelineWorldTests.cpp` |
| 3 | `<std>/c++/14/bits/stl_vector.h:106` | `-Wmaybe-uninitialized` | 同上 | 同上 |
| 4 | `engine/modules/render/include/engine/render/RenderCommands.hpp:206` | `-Wmaybe-uninitialized` | `struct Pass3D` 這一行 | `Compose.cpp`、`Drawing.cpp`、`HdrTests.cpp`、`Pass2DTests.cpp` |
| 5 | `engine/modules/render/include/engine/render/RenderCommands.hpp:248` | `-Wmaybe-uninitialized` | `struct PassDepth` 這一行 | 同上 |

### macos-arm64（Apple Clang，`ci-macos`）：0 個

### windows-x64（MSVC 14.52，`ci-windows`）：0 個

### 不在基準裡的（逐項說明）

| 項目 | 為什麼不在 |
|---|---|
| `engine/modules/render/src/Render.cpp:225` `-Wmissing-field-initializers`（linux、macos） | #386 已給 `TargetState` 補預設值；run 46233816164 的兩平台都沒有它。再出現就算新警告 |
| `_deps/gyo_spirvcross-src/spirv_msl.cpp` C5051（windows） | #385 在 SPIRV-Cross 的 target 加了 `/w`；#385 的 run 46229646366 快取沒命中、重新編譯也沒出現。再出現就算新警告 |
| CMake 的 `CMake Warning`、`ld: warning: ignoring duplicate libraries`、DXC 的 CMake 訊息、wayland-scanner 的 DTD 訊息 | 不是「檔案:行: warning:」形式，`table.py` 本來就不算（dev_log 附錄 B）。這張卡不擴大計數規則 |
| GCC 的 `In member function`／`inlined from`／`note:` 行 | 同一個警告的上下文，不是另一個警告 |

---

## 2. 比對的鍵（Q1，交使用者決定）

問題：鍵含不含行號。基準裡的 #4、#5 是 `RenderCommands.hpp` 裡 `struct` 那一行；在它們上面加一行註解，行號就變了。

| 選項 | 鍵 | 行號移動時 | 漏掉什麼 |
|---|---|---|---|
| A | 檔案＋行＋種類（`table.py` 的計數單位） | `RenderCommands.hpp` 上半部任何增刪都讓 L1 紅，要同時改基準 | 不漏 |
| **B（建議）** | 檔案＋種類，值是不重複行數；這次的行數 > 基準才算新增 | 不受影響 | 同一個檔案同一種類，同一次變更裡「消掉一個、又多一個」時看不到 |
| C | 檔案＋種類＋訊息（去掉行、欄） | 不受影響 | GCC 的訊息含 offsetof 展開，GCC 小版本或內聯結果一變就換字，會誤報 |

建議 B。理由：
- A 會讓不相干的 render 改動常常紅，等於逼人去碰那 5 個使用者決定不處理的誤報。
- C 比 B 精確，但 GCC 這類訊息本身不穩（dev_log 第 4 節：觸發處取決於內聯結果）。
- B 漏掉的情況要「同檔同種類、一消一增」同時發生，代價小；表格就是 dev_log 附錄 A 的「檔案×種類」，人讀得懂。
- 別家的做法我是憑記憶，**沒讀原始碼**：Jenkins Warnings NG 用周圍原始碼的 fingerprint 判新舊（不靠行號）；mypy 的 baseline 工具去掉行號。共同點是不用行號當鍵，這和 B、C 一致。

不論選哪個，**觸發的 TU 都不進鍵**。新的 TU 觸發同一個誤報（例如再多一個檔案 `push_back(Pass2D{})`）報在同一個檔案:行上，不算新警告。把 TU 放進鍵等於要逐處處理誤報，和 `maybe-uninit` 選 C 衝突。

---

## 3. 數哪些 log（Q2）

L1 的建置有兩次：

- 三平台：`cmake --build --preset $PRESET` → `logs/build.log`（含 shader host tools 快取沒命中時的第三方建置）。
- linux-x64 另外：`Build and test core without the SDL Plugins` 的 `logs/core-build.log`（移掉 SDL 後重編一次）。

| 選項 | 做法 |
|---|---|
| A | 只數 `build.log` |
| **B（建議）** | 數 `build.log`，linux 再加 `core-build.log`；兩份合起來算一次「檔案×種類」 |

建議 B：core 建置用不同的 Plugin 組合與 `CMAKE_DISABLE_PRECOMPILE_HEADERS=ON`，可能出現 `build.log` 沒有的警告。sccache 命中時會重放編譯器輸出，警告不會因快取消失（沒命中的第三方只會多、不會少；那些 target 已是 `-w`）。

---

## 4. 少於基準時（Q3）

`-Wmaybe-uninitialized` 的觸發取決於內聯結果，和它無關的改動可能讓它消失，之後又出現。

| 選項 | 少於基準時 |
|---|---|
| A | job 失敗，要求同一個 PR 把基準調低（嚴格的 ratchet） |
| **B（建議）** | job 通過，在 step summary 和一個 `::notice` 寫「基準可以調低：…」 |

建議 B。A 下，誤報消失的 PR 被迫調低基準，之後另一個 PR 讓它回來時又紅，兩邊都不是那個 PR 的錯。B 的代價是基準可能比實際寬；summary 每次都寫，看得到。

---

## 5. annotation 的等級（Q4）

GitHub 的上限是每個 step 10 個 warning、10 個 error（官方文件 REST「Check runs」的 `output.annotations` 說明；宣告初稿憑記憶寫的「每個 job 50 個」官方文件沒寫，實作時查過後更正）。新警告一律 `::error`（附檔案、行），超過上限的只進 step summary。

| 選項 | 基準內的警告 |
|---|---|
| **A（建議）** | `::warning`（附檔案、行）。Actions 的 warning annotation 會從 #385 的 0 回到 linux 的 5 個 |
| B | `::notice` |
| C | 不出 annotation，只進 step summary |

建議 A：使用者要的是「數量 >0 時集中看得到」，這 5 個就是現在的警告。B／C 等於讓它們從 annotation 上消失。

---

## 6. 基準怎麼更新

- 基準檔：`build/ci/common/warning_baseline.json`，三平台各一段，每段是「檔案×種類 → 不重複行數」（Q1 選 A 時改成行的清單）。每一項附一句 `reason`，指到決定的出處（例：`v8-arch-gyo2-ci-warnings-maybe-uninit`）。
- 誰改：帶進新警告、又決定**不修**的那個 PR，在同一個 PR 裡改基準，PR 說明寫為什麼不修；合併由使用者決定，等於使用者核准這筆基準。修得掉的警告就修，不改基準。
- 調低：誰都可以在任何 PR 順手調低（Q3 選 A 時是必須）。
- 換 runner image（GCC 15、新的 MSVC）：`<std>/c++/14/…` 的路徑會變成新的鍵，L1 會紅。當天由處理 image 的卡更新基準或修警告。這是 C 方案已知的成本（dev_log 第 5 節選項 B 的取捨同樣適用）。
- 腳本提供 `update` 子命令：讀下載下來的三個 L1 log，寫出新的基準段落，方便更新，但寫進 repo 仍要經 PR。

---

## 7. 實作範圍（核准後）

| 項目 | 內容 |
|---|---|
| `build/ci/common/warning_gate.py` | `check`：讀 log、照 `table.py` 規則解析（路徑以 `GITHUB_WORKSPACE` 為根轉成 repo 相對，系統標頭轉成 `<std>/…`，`_deps/<name>/…` 保留）、跟基準比、寫 step summary、出 annotation、有新增就 exit 1。`update`：見第 6 節。只用標準庫 |
| `build/ci/common/warning_baseline.json` | 第 1 節的清單 |
| `.github/workflows/cross-platform.yml` | L1 加一步「Compare compiler warnings with the baseline」：放在 core 建置之後、cache 統計之前；條件 `!cancelled() && steps.build.outcome == 'success'`。測試失敗時照樣跑，讓警告和測試結果一起看到 |
| `tests/common/ci/test_warning_gate.py` | 解析 GCC／Clang／MSVC 各一行、路徑正規化、`note`／`inlined from` 不算、基準內通過、新增失敗、減少通過並出 notice、annotation 上限。由現有的 `python -m unittest discover -s tests/common/ci` 跑 |
| `tests/common/ci/test_workflow_gates.py` | 若它檢查 L1 的步驟，補上新步驟 |
| dev_log | `docs/dev_logs/2026_11_29_gyo2_ci_warning_gate.zh-Hant.md`，和這批同一個變更提交 |

不碰：編譯旗標、`CMakePresets.json`、第三方、Engine／遊戲的程式碼、Quick acceptance 的 job（使用者的決定是 L1）。

---

## 8. 驗證（完成條件）

1. 本機：`python -m unittest discover -s tests/common/ci` 通過；`warning_gate.py check` 對 run 46233816164 的三個 log 都通過，對 #385 修改前的 log（`build/evidence/gyo2-ci-warnings/before/`）三平台都失敗，數字和 dev_log 附錄 A 一致。
2. L1 dispatch（這個 PR 的 head）：三平台綠；linux 出 5 個 `::warning`，macos、windows 沒有 annotation。
3. 故意加新警告：另開分支 `claude/gyo2-ci-warning-gate-probe`，在一個三平台都會編的 Engine `.cpp` 加一個未使用的區域變數（GCC／Clang `-Wunused-variable`、MSVC C4189），dispatch L1，三平台都在新步驟失敗、出 `::error`。驗完刪掉那個遠端分支，PR 裡不留。
4. dev_log 記三次 run 的編號與結果。

---

## 9. 停止條件

- PR 自己的 L1（沒有新程式碼）在新步驟失敗，也就是基準在兩次 run 之間不穩定：停下回報，附兩次的差異，Q1 可能要重選。
- 第 8 節第 3 步有任何一個平台沒失敗：停下回報。
- 要動編譯旗標、第三方、或 Engine／遊戲的程式碼才做得下去：停下，那不在這張卡的範圍。
- 同一個原因 L1 失敗兩次修不好、或實作時間超過估計（3 小時）的 1.5 倍：停下回報。

---

## 10. 使用者的決定（2026-11-29，side chat，四題都「照建議」）

| # | 問題 | 決定 | 理由（使用者審查時的說法，經主會話轉來） |
|---|---|---|---|
| Q1 | 比對的鍵 | **B** 檔案＋種類，比不重複的行數，不看行號（第 2 節） | 行號一移動，A 會讓 L1 無故變紅；B 漏判的情況很少見 |
| Q2 | 數哪些 log | **B** `build.log`＋linux 的 `core-build.log`，只數編譯警告（第 3 節） | A 會漏掉 `core-build.log` 裡的新警告；把所有含 warning 的行都算進去，會連測試故意印出的 warning 字樣也算 |
| Q3 | 少於基準時 | **B** 通過、出一則 notice，不強制調低基準（第 4 節） | 這 5 個 GCC 誤報會因為無關的改動消失又冒出來 |
| Q4 | annotation | **A** 基準內 `::warning`；新增的 `::error`，並讓 job 失敗（第 5 節） | 已知的警告也一直看得到，呼應 `v8-arch-gyo2-ci-warnings-baseline` |

出處：gyo2 HANDOFF `v8-arch-gyo2-ci-warning-gate-q1`～`-q4`（75bdee29）。第 6 節的基準檔照 Q1 B 的形式（檔案×種類 → 不重複行數）。

動工前核准：2026-11-29 使用者在主會話（見開頭），第 1 節的基準清單（linux 5 個、macos 0、windows 0；不含 `Render.cpp:225`、C5051）一起確認。
