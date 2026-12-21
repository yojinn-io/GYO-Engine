<!-- batch: v2-item-editor -->
# 合併前核准：物品編輯器（`v8-arch-gyo2-item-editor`）

更新：2026-12-16。

**狀態：修訂 5 已實作、兩份審查修正完，等合併前核准。** 合併要使用者另外說「合併」。

- **head**：本頁所在的 commit。上一個程式的 commit 是 `fa220100c`，它 merge 了 origin/gyo2 的 `42be5a1eb`。
- **前置**：#501 已在 12-14 合併（`4de50fd4b`），「#501 先、#502 後」的條件已經滿足。
- **PR**：[yojinn-io/GYO-Engine#502](https://github.com/yojinn-io/GYO-Engine/pull/502)（draft，base `gyo2`）。
- **宣告**：[item-editor-declaration.zh-Hant.md](item-editor-declaration.zh-Hant.md)。
  - 第 16 節：修訂 2，中間文件，核准 `v8-arch-gyo2-1212-approve-502-rev2-start`。
  - 第 18 節：修訂 4，交互模式 A，拿掉內容根。
  - 第 19 節：修訂 5，路徑換算交給 Engine IO、壞的引用不擋開檔（IE-11）。依使用者「照建議」，`v8-arch-gyo2-1213-tools-path-helpers-engine-io`。
  - 修訂 4、5 都由主會話核對放行。卡片總計的上限由主會話提高到 70 h。
- **dev_log**：[2026_12_12_gyo2_item_editor.zh-Hant.md](../../../dev_logs/2026_12_12_gyo2_item_editor.zh-Hant.md)。

要你看的有三件：

1. 第 1 節：修訂 3～5 的經過，以及和宣告的出入。
2. 第 2 節：審查提出、我建議不改的。
3. 第 3 節：待開卡清單，和「沒有驗證的」。

## 1. 做了什麼、和宣告的出入

- **中間文件**：編輯器只讀寫自己的中間文件 `gyo.item_db` v1，一份文件放整個資料庫。它不碰遊戲的 `item.json`／`items.json`，也不碰 catalog；轉成遊戲資料交給 AssetBuilder（宣告第 16.3 節的對應表）。
- **操作表**：一張表有 18 個 `item.*` 操作，命令列、視窗、測試共用。
- **命令列**：`info`、`roundtrip`、`set`、`add`、`remove`；`window [文件]` 開視窗。
- **視窗**：編輯整筆紀錄。一次編輯是一步 undo；未存時關窗會問；檔案在別處被改過，就不覆蓋。
- **打包**：`config/tools.csv` 的 `release` 為 true，toolchain 包裡有 `gyo_item_editor`；驗收跑 `--help`、`info`、`roundtrip`。

### 修訂 3～5（路徑），以及和宣告的出入

- **修訂 3（內容根下的內容路徑）已被取代。**
  - 使用者經研究卡（#511）選了交互模式 A：工具是獨立的 DCC，只讀寫自己的中間文件，素材管理只在 AssetBuilder（`v8-arch-gyo2-1213-tools-mode-a-499-ea`）。
  - 修訂 3 的 commit 留在分支歷史裡。
- **修訂 4：拿掉內容根。**
  - 作者給的檔一律換成宿主路徑。
  - 文件裡的 `weapon` 寫成「相對於文件所在資料夾」的路徑。
  - 命令列不再有 `--content`。
- **修訂 5：路徑換算交給 Engine IO。**
  - model_viewer 和本工具逐字重複的換算，收進 Engine IO 的三個函式：`AbsoluteNativePath`、`NativeReferenceTo`、`ResolveNativeReference`（T3 `65c4e5fda`、`18d6b2dd4`）。
  - 本工具的 `References.hpp/.cpp` 刪掉，不留自己的路徑演算法。本卡不新增 Engine 介面。
- **IE-11：一筆引用讀不出，文件照樣打開。**
  - 讀不出的引用：以 `/` 或磁碟代號開頭、任何位置有 `\`（每個平台都一樣）、`..` 超過根。
  - 那筆的 `weapon` 保留原文，存在紀錄的 `brokenWeapon`（原因）。
  - 視窗、`info`、`inspect` 都會標出；存檔照原文寫回，`roundtrip` 照樣逐位元組相同。
  - 用 `item.set` 重設 weapon 就修好，即使新值和原文同一字串也算。標記跟著 undo 走，複製紀錄時一起帶走。
  - 另存到別處時，原文從那裡解得出來就拒絕（InvalidReference，什麼都不寫）。
  - 格式錯誤（不是 JSON、欄位形式不對，包括空的 weapon）照舊讓開檔失敗。
- **和 T3 的對齊**（主會話判）：
  - 壞的標記都是「按位置記錄，設定過就清掉」。本工具記在紀錄裡，T3 記在 `EventHistory` 的欄位裡，兩邊不必統一。
  - 原本 T3 用文字比對認壞引用，作者選回同一字串的檔時修不好；本卡指出後，T3 改成按欄位記錄（`3899e2af2`）。
  - 另存的規則兩邊一致（T3 `3db0a8ef6`）。
- **IE 編號**：IE-11 在 12-13 審查前叫 IE-8，和第 8 節既有的 IE-8（CLI 與操作表同一條路）重號，所以改名。
- **修訂 2 時的出入**（照第 16.7 節「T3 的中間格式寫法改了就照改」）：
  - `roundtrip` 寫回不同時，退出碼 4（錯誤）。
  - 要逐位元組比較的 fixture 加 `.gitattributes` 的 `-text`。
- **其他留下的修正**：
  - 另存成文件自己（換一種寫法）時，當成存檔，會查磁碟上是否被改過（`IsNativePathWithin`）。
  - 字串輸入框改用 Dear ImGui 內建的 `imgui_stdlib`（item_editor、audio_editor、voxel_map_editor 一起換）。

## 2. 審查提出、我建議不改的

- **用了哪些審查**：每一輪都有設計審查和純淨 Code Review，都是 Opus／high。
- **同模型**：純淨審查和實作者都是 Opus。Fable 停用時期照 navigator 的規定改用 Opus；Fable 恢復後，主會話說這張卡不用。
- **處置表**：S6 在 dev_log〈S6〉，S12 在宣告第 18.8 節，S16 在第 19.7 節。
- **已由使用者或主會話定的**（這裡不列）：
  - 不做 `HostPath` 型別。
  - `item.save` 不查副檔名。
  - include 照 T3 的寫法。
- **以下是設計上的取捨，建議不改。**

| 項 | 審查的說法 | 建議照舊的理由 |
|---|---|---|
| S6 純淨 6 | 一張表混放兩種操作（`info`、`roundtrip`、`file_*` 不用資料庫） | 一張表是 #497 合併前核准第 3.1 項你定的「照舊」（`-1212-merge-497`）；T3 同形 |
| S6 純淨 8 | 錯誤碼的分法（沒有檔就存回 `InvalidDocument` 等） | 和 T3 一致；要改就兩個工具一起改 |
| S6 純淨 10 | undo 用整份紀錄的快照，歷史沒有上限 | 一份資料庫只有幾十筆紀錄，快照小；量到壓力再換成指令式 |
| S6 設計 F9 | 欄位的 `switch` 分散在讀、寫、檢查幾處 | 每處做的事不同；合成一張表要函式指標或 `variant`，不會比較短 |
| S12 純淨 5 | 用 `.json` 分辨命令和文件 | 照修訂 2 和 audio_editor 定的。改成「不是命令就當文件」的話，打錯的命令會被當成要開的文件 |
| S12 純淨 6 | 只在 Windows 跑的測試，在其他平台算成通過 | doctest 沒有執行時的 skip；AGENTS 不准在測試寫平台巨集；照 T3 的寫法在執行時判斷 |
| S12 純淨 8 | 輸出鍵 `path` 和 `File()` 名字不同 | `path` 是操作參數的鍵，`inspect` 的輸出沿用 |
| S12 設計 9 | `Exists` 對資料夾也回 true | 引用指到資料夾，屬於 AssetBuilder 要判的 |
| S16 純淨（nit） | GUI 的顏色常值重複 | 只有幾個，屬於視窗的樣式；等視窗改版時一起整理 |

這些項目你如果要改，我會加進第 3 節的待開卡清單，不在本 PR 改。

## 3. 待開卡清單、沒有驗證的

### 待開卡（不擋合併）

| # | 項目 | 觸發條件 |
|---|---|---|
| F-8 | AssetBuilder 開卡時，把宣告第 16.2～16.4 節（格式、對應表、檢查右欄、IE-6′ 的對照例）抄進它的宣告。修訂 4、5 補充兩點：讀 `weapon` 用 Engine IO 的 `ResolveNativeReference(文件, 引用)`；壞的引用在 AssetBuilder 是錯誤（編輯器只照開、標出，交給它擋） | AssetBuilder 開卡 |
| F-5 | 跟上 `item.json` 的新欄位（重量、價值、標籤、效果、稀有度、圖示）。先改第 16.3 節的對應表與 AssetBuilder；中間文件要不要升版，那時再判 | 讓 `item.json` 升版的卡合併後 |
| F-7 | 刪除紀錄前，列出引用它的檔（照 Godot 的 `DependencyRemoveDialog`） | 場景編輯器開卡時，和 F-3 一起判；或使用者提出 |
| F-2 | 武器編輯（`weapon.json` v2） | 等使用者提出；最早在 #502 合併後 |
| F-3 | 通用的 schema 驅動資料編輯器 | 場景編輯器開卡時一起判 |

- **F-10 不做了**：路徑換算已收進 Engine IO（修訂 5），沒有工具共用的函式庫要抽。
- **由主會話登記、不屬於本卡的**：
  - 「未存時開別的文件先問」：兩個工具一起做，記在〈後續小事〉。
  - 分段容器以 root 跑、x11 套到所有 runner：#516。

### 沒有驗證的

- **開檔時，文件路徑本身出錯**：`ResolveNativeReference` 回的錯誤不是 InvalidPath，也不是 PathEscapesRoot。這種情況開檔會失敗（ReadFailed）。
  - 本機觸發不了：傳進去的都是 `AbsoluteNativePath` 換過的宿主路徑。
  - 所以沒有測試，也沒有突變（宣告第 19.7 節、純淨 3）。
- **GUI 的標示**：GUI 測試只確認含壞引用的文件畫得出來、沒有 Programmer Error。紅字、「(broken reference)」的文字是否真的畫出，測試看不到。
- **只在 Windows 跑的測試**：「另一個磁碟、算不出相對路徑時拒存」只在 L1 的 windows-x64 跑過，沒有在本機的 Windows 上跑。

## 4. 驗證

細節見 dev_log 的〈S13～S15〉〈S16〉。

- **本機**（Intel macOS，`build/target/_build/item-editor`，gui 變體）：
  - `c09307d51`：完整 `ctest -L "cpu|shader"` 311/311。
  - merge T3 的 `84c8ffc58` 後：`gyo_os_tests`、`os.wake_fallback` 逾時。單獨重跑仍然逾時，當時負載平均 300～425。這兩個在 L1 上通過，所以是負載造成的。
  - merge origin/gyo2（`fa220100c`）後：311/311（`s16/ctest-after-gyo2.log`）。
- **本機突變**：item_editor 21/21 killed（`s16/mutations.log`）。
- **Linux 完整重跑**：
  - 設定：D184，`container_run.py`，名稱 `item-editor-rev5`，head `4416a6459`，`--scope changed-files`，對 gyo2 的 base 是 `354a4ed1c`。
  - 資源：seed 4 CPU／8 GiB；3 段，每段 2 CPU／4 GiB。
  - 結果：**VALID，執行 80 條：killed 79、survived 1、wrong_failure 0、stale 0；另有 5 條 skipped（只在 Windows 跑）。**
    - item_editor 21/21，model_viewer 30/30，IO 18 條執行、17 killed（另 4 條 skipped），OS 子系統 10/10（另 1 條 skipped），r0b3 1/1。
  - 存活的 `io-within-trailing-kept` 是環境造成的，和 T3 那次相同。
    - 殺它的測試要拿掉資料夾的權限，分段容器以 root 跑，權限擋不住。
    - 本卡沒有動這段程式。本機用非 root（uid 501）重跑同一條：1/1 killed（`item-editor-rev5/within-trailing-local.log`）。
  - 容器與 volume 已 `clean`，確認主機上沒有留下。
  - 證據在主 checkout 的 `build/evidence/v8-arch-gyo2-item-editor/item-editor-rev5/`。
- **L1**：
  - `2acb35016`：run 49114278890，windows-x64、linux-x64、macos-arm64 都成功。
  - 之前 `c09307d51` 的 run 49104143370 失敗，都不是物品編輯器的問題：
    - macOS、Windows 被 warning gate 擋下，原因在 T3 的 model_viewer，T3 已修。
    - Linux 是 apt 拿到 403。
- **打包**：`package` label，run 49114283833，head `2acb35016`：toolchain、object_connect、object_fps_pvp 在三個平台都成功。
- **跟上 gyo2 之後**：
  - 這次 merge 帶進 25 個檔，主要是 SDL plugin；item_editor、engine/core/io、config 都沒有改。
  - 本機 311/311。
  - L1：run 49712362912（`a04db5b5e`），三個平台都成功。
  - 打包：run 49712368413，成功。
  - 和 origin/gyo2（`337f0a491`）比，gyo2 多出的只有 `HANDOFF.md`、`rebuild-batch-plan.zh-Hant.md` 兩份文件，PR 可以合併（MERGEABLE）。
  - 本頁之後如果只改文件，就不再跑 L1 和 Linux 突變。
