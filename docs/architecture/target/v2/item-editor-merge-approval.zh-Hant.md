# 合併前核准：物品編輯器（`v8-arch-gyo2-item-editor`）

更新：2026-12-13。**狀態：暫停，先不合併（路徑規則被推翻，見下方〈2026-12-13 暫停〉）。合併要使用者另外說「合併」。** PR [yojinn-io/GYO-Engine#502](https://github.com/yojinn-io/GYO-Engine/pull/502)（draft，base `gyo2`）。宣告：[item-editor-declaration.zh-Hant.md](item-editor-declaration.zh-Hant.md) 第 16 節（修訂 2，核准 `v8-arch-gyo2-1212-approve-502-rev2-start`）。dev_log：[2026_12_12_gyo2_item_editor.zh-Hant.md](../../../dev_logs/2026_12_12_gyo2_item_editor.zh-Hant.md)。

要你看的有兩件：第 2 節審查提出、我建議不改的四項；第 3 節的待開卡清單。

> **2026-12-13 暫停**（`v8-arch-gyo2-1213-tools-use-content-path`）：第 1 節的「路徑規則對齊 T3 修訂 4 (c)」已被推翻：工具的引用路徑改交 Engine 的 `engine/modules/asset/include/engine/asset/ContentPath.hpp`（`ResolveReferencePath`、`IsRelativeContentPath`）判斷，本工具 `References.hpp` 的 `CheckReference`、`NormalPath` 規則要拿掉。第 2、3 節等路徑修正之後，連同改好的程式一起重看；第 4 節的打包與 Linux 突變到時重跑。T3 卡先查別家、定 `a/../b` 收或拒與工具怎麼接 `ContentPath`，結論轉來後才改程式。**12-13 T3 修訂 5 定案**（`v8-arch-gyo2-1213-t3-rev5-e1-e2`）：本卡照同一方向寫宣告修訂 3（[宣告](item-editor-declaration.zh-Hant.md)第 17 節），待動工前核准；#502 在 #501 之後合併。

## 1. 做了什麼、和宣告的出入

- 編輯器只讀寫自己的中間文件 `gyo.item_db` v1（一份文件放整個資料庫，2a），不碰遊戲的 `item.json`／`items.json` 與 catalog；轉成遊戲資料交 AssetBuilder（宣告第 16.3 節的對應表）。
- 一張操作表（18 個 `item.*` 操作）供命令列、視窗、測試共用；命令列 `info`、`roundtrip`、`set`、`add`、`remove`；視窗編整筆紀錄（文字、外觀、武器檔、數值、slots、container），一次編輯一步 undo，未存時關窗會問。
- 打包：`config/tools.csv` 的 `release` 為 true，toolchain 包裡有 `gyo_item_editor`，驗收跑 `--help`、`info`、`roundtrip`。
- **和宣告的出入**（S6，都照第 16.7 節「T3 的中間格式寫法改了就照改」）：
  - 路徑規則對齊 T3 修訂 4 (c)：一個檔只有一種寫法（不收空名或 `.`、名字後的 `..`、超過根的 `..`），宣告第 16.2、16.4 節已改。
  - `roundtrip` 寫回不同時是錯誤（退出碼 4），和 T3 相同；原本是退出碼 0 並回報「不同」。
  - weapon 的相對路徑以文件的檔為基準（原本以工作資料夾為基準，是缺陷，純淨 Code Review 第 5 點）。
  - 要逐位元組比較的文件加 `.gitattributes` 的 `-text`（`tests/item_editor/fixtures/`、`build/acceptance/item_editor/`），和 T3、`tests/voxel_map_editor/fixtures/` 相同。

## 2. 審查提出、我建議不改的

兩份審查（純淨 Code Review、設計審查）都是 Opus／high。**純淨 Code Review 和實作者同模型（Opus）**：照 2b 的核准。處理表在 dev_log〈S6〉（含不改的小項：預設起始值、和 T3 同形的寫法、GUI 測試的觀察方式）。以下四項是設計上的取捨，建議不改：

| 項 | 審查的說法 | 建議照舊的理由 |
|---|---|---|
| 純淨 6 | 一張表混放兩種操作（`info`、`roundtrip`、`file_*` 不用資料庫）；`file_*` 重寫開檔＋改＋存 | 一張表是 #497 合併前核准第 3.1 項你定的「照舊」（`-1212-merge-497`）；`file_*` 共用 `EditFile`，T3 同形。設計審查也判不改 |
| 純淨 8 | 錯誤碼的分法（沒有檔就存回 `InvalidDocument`、路徑轉絕對失敗回 `ReadFailed`、回覆序列化失敗回 `WriteFailed`） | 和 T3 一致；要改就兩個工具一起改，屬 F-10 |
| 純淨 10 | undo 用整份紀錄的快照、歷史無上限 | 一份資料庫幾十筆紀錄，快照小；宣告 IE-4 沿用。量到壓力再換成指令式 |
| 設計 F9 | 欄位的 `switch` 分散在讀、寫、檢查幾處 | 每處做的事不同；合成一張表要函式指標或 `variant`，不會比較短 |

這四項你如果要改，我會加進第 3 節，不在本 PR 改。

## 3. 待開卡清單（不擋合併）

照宣告第 15、16.8、16.10 節。觸發條件寫成搜得到的形式。

| # | 項目 | 觸發條件 |
|---|---|---|
| F-10 | **不做了（2026-12-13，宣告修訂 3 第 17.6 節）**：工具不留自己的路徑演算法，改用 Engine 的 `ContentPath`、E1、E2，沒有共用路徑函式庫要抽；`FileAccess`／`InputString` 的重複交主會話判（宣告第 17.7 節）。~~觸發條件已成立，在本卡這次的路徑修正一起做。~~ 工具共用的路徑與檔案函式庫：`References`（`CheckReference`、`ReferenceTo`、`ResolveReference`、`NormalPath`）、`FileAccess`（讀寫、原子替換、stamp）、視窗的 `InputString` 在 T3 與本工具各一份。**已漂移過一次**（T3 修訂 4 (c) 後本卡 S6 才跟上）。`a:b.json` 被當成磁碟代號也一起判 | #501 與 #502 都合併後；或 AssetBuilder 要同一套解析時 |
| F-8 | AssetBuilder 開卡時把宣告第 16.2～16.4 節（格式、對應表、檢查右欄、IE-6′ 對照例）抄進它的宣告 | AssetBuilder 開卡 |
| F-5 | 跟上 `item.json` 的新欄位（重量、價值、標籤、效果、稀有度、圖示）：先改第 16.3 節的對應表與 AssetBuilder；中間文件要不要升版那時判 | 讓 `item.json` 升版的卡合併後 |
| F-7 | 刪除紀錄前列出引用它的檔（照 Godot `DependencyRemoveDialog`）；現在只寫明「別處用這個 id 的不會改」 | 場景編輯器開卡時和 F-3 一起判（`v8-arch-gyo2-1211-scene-editor-added`）；或使用者提出 |
| F-2 | 武器編輯（`weapon.json` v2） | 等使用者提出；最早在 #502 合併後 |
| F-3 | 通用的 schema 驅動資料編輯器 | 場景編輯器開卡時一起判 |

另外由主會話登記（不屬本卡）：`container_run.py start` 沒有 CPU、記憶體上限的參數（本卡的 Linux 重跑用了包裝程式，第 4 節）。

## 4. 驗證

細節見 dev_log〈S6〉。

- **本機**（Intel macOS，`build/target/_build/item-editor`，gui 變體）：`gyo_item_editor_tests` 26 案 768 條、`gyo_item_editor.cli`、`gyo_item_editor.gui` 4 案 62 條全過；item_editor 自己的檔案零警告。
- **本機突變**（範圍 A）：16／16 killed。新加 7 條，改 1 條（`item-db-path-absolute`，「改判定的檢證」在 dev_log）。
- **Linux 完整重跑**（D184，head `ffad9330d`，`docker --context gyo-linux`，1 段 4 CPU／8 GB）：17 條（item_editor 16、`r0b3` 1），**VALID，17 killed**，survived 0、wrong_failure 0。容器與 volume 已 `clean`。證據：主 checkout `build/evidence/item-editor-full/`。
- **L1**：
  - `c1639c676`（S3、S4）：run 48971678986，windows-x64 因 GUI 測試的 `fopen`（MSVC C4996）紅，測試本身三平台全過；`ffad9330d` 改成 `std::ofstream`。
  - `ffad9330d`（S6 之後）：run 48977056280，三平台成功，CI gate 成功。
- **打包**（`package` label，run 48977131065，head `ffad9330d`）：全部 job 成功。toolchain 的 linux-x64、windows-x64、macos-arm64 包裡都有 `gyo_item_editor`，驗收 `item_editor.help`／`info`／`roundtrip` 都是退出碼 0，`roundtrip`「written again byte for byte the same」（Windows 也是，`.gitattributes` 生效）。
- 本頁之後的 commit 只改文件（本頁、dev_log），沒有再跑 L1 與 Linux 突變。
- **以上打包與 Linux 突變的結果是路徑修正前的**；路徑修正之後兩者都要重跑（2026-12-13）。
