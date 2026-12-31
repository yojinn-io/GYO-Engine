<!-- batch: old-architecture-target-v2 -->
# 工具與 Engine 的交互模式：研究（`v8-arch-gyo2-1213-tools-interaction-research`）

- **狀態**：研究。只讀加調查，不改程式。提案（第 6 節）交使用者定。
- **作者**：研究卡「工具與 Engine 的交互模式」，由 GYO2 重建主會話開出；Opus 5.5／high。
- **來源**：HANDOFF `v8-arch-gyo2-1213-tools-interaction-research`（使用者原話與範圍）、`-1213-tools-paths-engine-only`、`-1213-508-catalog-write-a`。
- **基準**（行號都以這些 commit 為準）：
  - `gyo2` `2efc93c79`：audio_editor、voxel_map_editor、Engine。
  - #501 model_viewer（T3）`claude/gyo2-tools-model-viewer` `b9bf4c7d9`。
  - #502 物品編輯器 `claude/gyo2-item-editor` `a8179b176`。
  - #508 AssetBuilder `claude/gyo2-asset-builder-bbceb9` `549c51d6b`。
  - 參考實作：`~/Code/GitHome/godot`、`~/Code/GitHome/bevy`（commit 見第 5 節）；Blender 用官方手冊（本機沒有原始碼）。
- **用詞**：工具這一側說「讀寫中間文件」，不說 save／load（那是遊戲那邊的詞）。「內容根」＝`content.json` 所在的資料夾（`engine/modules/asset/include/engine/asset/ContentPath.hpp:13-15`）；「內容路徑」＝內容根下的相對路徑（同檔 `:17-20`）；「宿主路徑」＝這台機器的檔案系統路徑。

## 0. 結論先講

### 0.1 用工作流程的例子

作者要讓釘槍換彈時出聲：

1. 在 audio_editor 剪好 `reload.wav`。
2. 在 model_viewer 打開 `nailer.fbx`，在換彈的 clip 上加事件、配 `reload.wav`，寫出中間文件 `nailer.model_events.json`。
3. 在物品編輯器把「釘槍」這筆物品的 `weapon` 指到那份文件。
4. AssetBuilder 把這些轉成遊戲讀的資料，給 id，登記進 catalog。

問題出在第 2、3 步：model_viewer 在文件裡寫 `reload.wav` 的引用時，需不需要知道「內容根」？

- 現在的 #501、#502（T3 修訂 5）：需要。工具先要作者給內容根，把每個檔換成內容路徑，再算引用。為此 Engine 要加 E1、E2，還要定 E2 的 A／B 與 `CaseMismatch`。
- #508 裡的 audio_editor（同一天早幾個小時）：不需要。它只寫出 WAV 到作者選的位置，登記交給 AssetBuilder 的 `import`。

兩者方向相反，而且都沒錯到不能跑。這就是使用者說的「工具這一側亂七八糟」。

### 0.2 結論

- **素材管理只有一處：AssetBuilder。** 素材管理指的是內容根、catalog、id，以及「這個檔算不算遊戲的內容」的判斷。
  - 其他工具照 Blender 那類獨立 DCC 工具的方式運作：只讀寫自己的中間文件和輸出檔，不知道內容根、catalog、id。
  - 中間文件裡的引用寫成「相對於這份文件」的路徑（Blender 的 `//`、glTF 的 URI、Bevy 的相對 `AssetPath` 都是這個形狀）。
  - 引用合不合法、有沒有走出內容根、檔在不在，由 AssetBuilder 用 Engine 的 `ResolveReferencePath` 判。它現在已經這樣做（#508 `tools/asset_builder/src/Converter.cpp:36`）。
  - 這是推薦的 **A**（第 6 節）。
- **E1 `ReferencePathTo`、E2 `NativePathWithin`：在 A 下都不要**（第 8 節）。
  - 工具只需要一個 OS 層的宿主路徑函式：從文件所在的資料夾到目標檔的相對路徑，`/` 分隔。Engine 現在沒有這個函式，要新增，放 OS 層（AGENTS §1-5）。
- **`CaseMismatch`：工具不需要。** 如果要防「大小寫在 macOS／Windows 對得上、在 Linux 找不到」，該由 AssetBuilder 讀檔時查，查的函式放 OS 層（Godot 在 `FileAccess` 開檔時警告）。要不要做交使用者定（第 8 節）。
- **#508 的 P7＝A 不受影響**：catalog 只剩 AssetBuilder 一個寫入者，排版由 Engine 的 `WriteCatalog` 決定，和 Godot、Bevy 一致。沒有不同的結論（第 9 節）。

### 0.3 要使用者定的事

1. **交互模式**：A（推薦）／B（維持修訂 5）／C（工具併進 Engine 管理之下，只作對照）。第 6 節。
2. **A 的 OS 層新函式**：宿主路徑的相對化（暫名 `RelativeNativePath`），是 Engine 公開介面的新增。第 6.1 節。
3. **voxel_map_editor 的地圖怎麼進遊戲**：AssetBuilder 加「整個地圖資料夾」的 import，或其他做法。和 A／B 無關，但 A 要求 `voxel.catalog` 不再印 catalog 條目。第 7 節。
4. **`CaseMismatch` 要不要做**：AssetBuilder 讀檔時查，或不做。第 8 節。

## 1. 範圍與前提

- **範圍**：五個工具各自讀什麼、寫什麼、經過哪些 Engine 函式；它們和 asset Module（`AssetStore`、catalog、`ContentPath`、`content.json`）的關係；亂象；別家；提案。
- **前提**（照 brief 與 HANDOFF，不在本卡重判）：
  - 工具的定位是「獨立，只靠資料格式和 Engine 交接」（AGENTS §1-7；`engine-not-tool-duties`）。
  - 12-13：工具的基礎功能（路徑、檔案、讀取）用 Engine 的。Engine 已經有的就整套用，缺的補進 Engine，不在工具裡自己寫（`-1213-tools-paths-engine-only`）。
  - 使用者 12-13 的前提，原話：「獨立的工具沒有Engine asset 管理的能力」「專業的工具有素材管理的概念，但是我們還沒到那個程度」。
  - 12-12 已定的方向：工具不碰 catalog，只有 AssetBuilder 碰（`-1212-t3-tools-no-catalog-d1`）。model_viewer、物品編輯器輸出中間文件，交 AssetBuilder 轉成遊戲資料（`-1212-t3-model-viewer-intermediate-doc`、`-1212-502-item-editor-intermediate-doc`）。中間文件放在它產生的遊戲資料旁（`assets/<遊戲>/`），組裝時排除（`-1212-approve-508-ab-core-start` Q-AB-2＝A）。
- **本卡處理的層**：12-13 的原則管的是「工具用誰的路徑函式」。本卡處理上一層：「工具該不該碰素材管理」。

## 2. 現況：每個工具讀寫什麼

「Engine 函式」欄只列和素材、路徑、檔案有關的。ImGui、shell、數學不列。

### 2.1 audio_editor（`gyo2`）

| | 內容 | Engine 函式（檔名:行號） |
| --- | --- | --- |
| 讀取 | 來源 WAV（任何位置，宿主路徑） | 經 `tools/audio_editor/src/FileAccess.cpp:24-33`（`IO::FS::NativeFileUri`＋`IO::Helpers::ReadAllBytes`）；WAV 自己解（`src/Wav.cpp`） |
| 讀取 | 內容根的 `content.json` 與每份 catalog | `Asset::ReadContent`（`src/SoundExport.cpp:25-26`、`src/Editor.cpp:153`）；`Asset::ParseCatalog`（`SoundExport.cpp:74`、`src/Registration.cpp:245`、`:283`） |
| 讀取 | 專案檔 `gyo.audio_editor.project` v2（工具自己的中間文件） | `FileAccess.cpp:24-33`；`ProjectFile.cpp:149` |
| 寫入 | 轉好的 clip，寫進**內容根**的 `path`（`JoinContentRoot`） | `Asset::JoinContentRoot`（`SoundExport.cpp:84`）；`IO::Helpers::WriteFileAtomically`（`FileAccess.cpp:35-44`，由 `SoundExport.cpp:111` 呼叫） |
| 寫入 | **catalog 條目**（新增或改 path），整份 catalog 文字以工具自己的文字掃描改寫 | 工具自寫的 `EditCatalogText`（`Registration.cpp:244-289`，文字掃描在同檔 `:22-174`），寫回 `SoundExport.cpp:114`；讀回比對 `:120-124` |
| 寫入 | 專案檔（存檔時拒絕放在內容根裡） | `IO::FS::IsNativePathWithin`（`ProjectFile.cpp:132`） |
| 判定 | id、path 的寫法；覆蓋保護 | `Asset::IsValidAssetId`（`Registration.cpp:190`）、`Asset::IsRelativeContentPath`（`:184`）、`Asset::PathExtension`＋`WavLoader::kFormats`（`SoundExport.cpp:58`）、`OS::Files::ResolvedPath`（`FileAccess.cpp:46`） |
| 操作表 | `audio.convert`、`audio.export`、`audio.set_content_root`、`audio.set_catalog`、`audio.set_id`、`audio.set_path` | `src/Operations.cpp:276-322` |

**#508 合併後**（`claude/gyo2-asset-builder-bbceb9`，commit `dff97b785`，12-12 20:24）：

- 專案檔升 v3：`source`、`output`、trim、gain（`tools/audio_editor/src/ProjectFile.cpp:22`）。
- 不再有內容根、catalog、id。
- clip 寫到作者選的 `output`（宿主路徑）。進遊戲交 AssetBuilder 的 `import`（README `:3-7`、`:86`）。
- `Registration.hpp` 刪除，搬到 `tools/asset_builder`。

### 2.2 voxel_map_editor（`gyo2`）

| | 內容 | Engine 函式（檔名:行號） |
| --- | --- | --- |
| 讀取 | 自己的來源格式 `gyo.voxel_grid`（宿主路徑） | `tools/voxel_map_editor/src/FileAccess.cpp:23-44`（`NativeFileSystem`＋`ReadAllBytes`）；`src/Document.cpp:58` |
| 讀取 | 地圖資料夾的 `map.json` 與 region 檔（檢查、`inspect-map`、`verify-map`） | `VoxelMap::ParseVoxelMap`、`ParseVoxelRegion`（`src/MapBuild.cpp:330`、`:423`、`:440`、`:488`、`:519-525`） |
| 讀取 | `.gox`（Goxel）、JSON 的方塊表 | PNG 用 Engine 的 `Image::PngLoader`＋`Asset::LoadContext`（`src/GoxImport.cpp:115-117`）；`Operations.cpp:551`、`:566` |
| 寫入 | grid（自己的中間文件）＋**遊戲直接讀的** `gyo.voxel_map`／`gyo.voxel_region`（作者給的地圖資料夾） | `WriteFileAtomically`（`FileAccess.cpp:46-55`）；`src/Editing.cpp:434`、`MapBuild.cpp:476`、`:482` |
| 寫入 | 不寫 catalog | — |
| 印出 | `voxel.catalog`：把地圖的 catalog 條目印成 JSON 陣列，給人貼進 catalog | **工具自寫**：手組 JSON 字串（`src/Operations.cpp:532-541`），id、path 的寫法自己判（`CatalogName`，`:515-522`），不用 `Asset::IsValidAssetId`、`IsRelativeContentPath`、`WriteCatalog`；操作表 `:708-714` |

不知道內容根，也不碰 catalog 檔。但它是五個工具裡唯一「直接寫出遊戲讀的格式」的：沒有中間文件，也不經 AssetBuilder。

### 2.3 model_viewer（T3，#501，未合併）

| | 內容 | Engine 函式（檔名:行號，`claude/gyo2-tools-model-viewer` `b9bf4c7d9`） |
| --- | --- | --- |
| 設定 | **內容根**（命令列 `--content`、視窗的資料夾對話框、`model.set_content_root`） | `src/Main.cpp:115-118`；`src/Operations.cpp:95-97`、`:274-278` |
| 讀取 | 中間文件 `gyo.model_events` v1（`*.model_events.json`），必須在內容根下 | 宿主→內容路徑：E2 `IO::FS::NativePathWithin`（`src/References.cpp:36`）＋`Asset::IsRelativeContentPath`（`:44`）；開檔 `Asset::JoinContentRoot`（`:51`）；引用解析 `Asset::ResolveReferencePath`（`:61`）；呼叫處 `src/Commands.cpp:30`、`:41`、`src/Viewer.cpp:67`、`:99` |
| 讀取 | 文件引用的模型（FBX）、聲音（WAV），照遊戲的 loader 讀 | `Model::FbxLoader`、`Audio::WavLoader`＋`Asset::LoadContext`（`src/Files.cpp:35-37`、`:60-61`、`:107-108`） |
| 寫入 | 中間文件（同一份），引用寫成相對於文件的內容路徑 | E1 `Asset::ReferencePathTo`（`src/References.cpp:72`；呼叫處 `src/Viewer.cpp:156`、`src/Commands.cpp:111`）；寫檔經 `src/FileAccess.cpp`（`WriteFileAtomically`） |
| 寫入 | 不寫 catalog，不寫遊戲資料 | — |
| Engine 的新增 | E1（`engine/modules/asset/include/engine/asset/ContentPath.hpp`＋7 行，`src/ContentPath.cpp`＋17 行）、E2（`engine/core/io/include/engine/io/fs/NativeFileSystem.hpp`＋7 行，`src/fs/NativeFileSystem.cpp` 把 `IsNativePathWithin` 的解析抽出） | commit `5a431c907`（E1＋原案 E2）、`497fc559a`（E2 改形） |

### 2.4 物品編輯器（#502，未合併）

| | 內容 | Engine 函式（檔名:行號，`claude/gyo2-item-editor` `a8179b176`） |
| --- | --- | --- |
| 設定 | **內容根**（同 T3） | `tools/item_editor/src/Operations.cpp:235`（`IsContentRoot`） |
| 讀取 | 中間文件 `gyo.item_db` v1（整個物品資料庫一份），必須在內容根下 | E2 `NativePathWithin`（`src/References.cpp:18`、`:34`）＋`IsRelativeContentPath`（`:25`）；開檔 `JoinContentRoot`（`src/ItemDatabase.cpp:82`）；`weapon` 欄的引用 `ResolveReferencePath`（`:38`）；讀檔 `src/FileAccess.cpp:32-39`（`ReadAllBytes`） |
| 讀取 | `weapon` 指的檔在不在 | `JoinContentRoot`＋`Exists`（`src/ItemDatabase.cpp:119`） |
| 寫入 | 中間文件，`weapon` 寫成相對於文件的內容路徑 | E1 `ReferencePathTo`（`src/ItemDatabase.cpp:50`）；寫檔 `:255-256`（`WriteFileAtomically`，`src/FileAccess.cpp:41-49`） |
| 寫入 | 不寫 catalog，不寫 `items.json`／`item.json` | — |
| 依賴 | 分支 merge 了 T3 的 `497fc559a`（`196a16271`），所以 #502 帶著 T3 的 E1、E2 和整個 `tools/model_viewer` | #502 必須在 #501 之後合併 |

### 2.5 AssetBuilder（#508，未合併）

| | 內容 | Engine 函式（檔名:行號，`claude/gyo2-asset-builder-bbceb9` `549c51d6b`） |
| --- | --- | --- |
| 設定 | **內容根**（命令列 `--content`） | — |
| 讀取 | `content.json`、每份 catalog（文字與資料都讀） | `Asset::ReadContent`（`src/ContentAccess.cpp:20-21`）、`ParseCatalog`（`:44`）、`JoinContentRoot`（`:40`、`:55`） |
| 讀取 | 建置清單 `gyo.asset_build` v1（內容根下），每條的 `source` 必須是內容路徑 | `IsRelativeContentPath`、`IsValidAssetId`（`src/Manifest.cpp:61`、`:74`、`:92`） |
| 讀取 | 中間文件（`source`）與它引用的檔，引用照遊戲 loader 的規則解析 | `ResolveReferencePath`（`src/Converter.cpp:36`，註解 `:35`）；`JoinContentRoot`（`:27`） |
| 讀取 | `import --file`：任何位置的一個檔，照遊戲的 loader 驗 | `FbxLoader`、`WavLoader`＋`LoadContext`（`src/Loaders.cpp:3-5`、`:33-43`）；`src/Import.cpp:52-55` |
| 寫入 | `import`：把檔複製進內容根的 `path` | `src/Import.cpp:40`、`:57-59` → `src/ContentWrite.cpp:52`（`WriteFileAtomically`） |
| 寫入 | `build`：轉換出的遊戲資料（例 `gyo.anim_events` v2、`gyo.event_sounds` v2，`src/converters/ModelEvents.cpp:38-39`），寫進內容根 | `src/Build.cpp:160-253`、`ContentWrite.cpp:52` |
| 寫入 | **catalog 條目**（`import` 和 `build` 都登記） | 從 audio_editor 搬來的文字掃描 `EditCatalogText`（`src/Registration.cpp:355-371`，掃描在 `:26-194`、`:291-353`），由 `src/ContentWrite.cpp:39-41` 呼叫；寫完讀回 `:69`。P7＝A 之後改成 `Asset::WriteCatalog`（`Catalog.hpp:112`） |

### 2.6 一張總表

| 工具 | 知道內容根 | 讀寫的中間文件 | 寫遊戲資料 | 碰 catalog |
| --- | --- | --- | --- | --- |
| audio_editor（gyo2） | 是 | 專案檔 v2（存檔時拒絕放在內容根裡） | 是（clip 寫進內容根） | **寫** |
| audio_editor（#508 後） | 否 | 專案檔 v3 | 否（寫到作者選的位置） | 否 |
| voxel_map_editor | 否 | `gyo.voxel_grid` | **是**（地圖資料夾，遊戲直接讀） | 只**印**條目 |
| model_viewer（#501） | **是** | `gyo.model_events`（在內容根下） | 否 | 否 |
| 物品編輯器（#502） | **是** | `gyo.item_db`（在內容根下） | 否 | 否 |
| AssetBuilder（#508） | 是 | 讀 `gyo.asset_build` 與各工具的中間文件 | 是 | **寫** |

## 3. 和 Engine 素材管理的關係

### 3.1 asset Module 提供什麼

- **catalog 與 `content.json`**：asset 擁有的 Data Contract（`engine/modules/asset/include/engine/asset/Catalog.hpp:12-34`；AS-12）。
  - 讀：`ParseCatalog`、`ParseContentManifest`、`ReadContent`。
  - 驗：`ValidateCatalog`、`ValidateContent`。
  - 寫：`WriteCatalog`、`WriteContentManifest`（`:98-116`）。
  - `:32-33` 寫明「手寫、Script、工具寫的內容一樣有效」。
- **內容路徑**（`ContentPath.hpp`）：
  - `IsRelativeContentPath`（`:20`）、`JoinContentRoot`（`:27`）、`PathExtension`（`:32`）。
  - `ResolveReferencePath`（`:40-41`）：loader 讀到的引用相對於「指它的那個檔」解析；開頭 `/`、含 `\`、`..` 走出內容根的都拒絕。
- **`AssetStore`**（`AssetStore.hpp:26-40`）：執行期的素材管理（id→Handle、載入、熱重載）。不建 World 的工具也能用（`:29`）。
- **`LoadContext`**（`LoadContext.hpp:15-28`）：loader 宣告引用。沒有 `ContentPathIndex` 時（工具直接呼叫 loader）只記路徑。
- **內容根由外面給**：Engine 不找。`WorldAssetModule` 收 `AssetOptions::contentRoot`（`engine/modules/world_asset/include/engine/world_asset/WorldAssetModule.hpp:48`、`src/WorldAssetModule.cpp:84-85`）。遊戲用「執行檔資料夾＋`GYO_GAME_ASSETS`」算出來（第 4 節第 8 條）。

### 3.2 誰現在在做素材管理

這裡的「素材管理」指：決定一個檔是不是遊戲內容（放進內容根、給 id、登記 catalog），以及判斷內容根下的路徑。

| 工具 | 做了哪些 | 證據 |
| --- | --- | --- |
| audio_editor（gyo2） | 寫進內容根、登記 catalog、判 id 與內容路徑 | 第 2.1 節 |
| AssetBuilder（#508） | 同上，再加上轉換與建置 | 第 2.5 節 |
| voxel_map_editor | 產生 catalog 條目的文字（印出，不寫檔），id 與路徑的規則自己寫 | 第 2.2 節 |
| model_viewer、物品編輯器 | 持有內容根，把宿主路徑換成內容路徑，用內容路徑寫引用 | 第 2.3、2.4 節 |

### 3.3 誰不該做

照使用者的前提（「獨立的工具沒有Engine asset 管理的能力」）與 12-12 的 D1（只有 AssetBuilder 碰 catalog）：

- **該做的只有 AssetBuilder。** 它是使用者在 D1 指定的「導入和資產的二進制化 builder」，也是唯一讀建置清單、轉換、登記的地方。
- **audio_editor**：#508 已經拿掉。
- **voxel_map_editor**：
  - `voxel.catalog` 印條目是素材管理（id 怎麼取、region 的 id 怎麼排、type 名），規則還自己寫一套。
  - 直接寫遊戲讀的地圖格式，這部分屬於「工具的輸出」，和 audio_editor 寫 WAV 同類，不算素材管理。
- **model_viewer、物品編輯器**：
  - 「內容根」是素材管理的概念。內容根＝`content.json` 所在處＝catalog 的命名空間。
  - 工具要它，只是為了把引用寫成內容路徑；判斷引用能不能用，AssetBuilder 本來就要做一次（`Converter.cpp:36`）。
  - 所以工具持有內容根，是把 AssetBuilder 的判斷提早複製一份到每個工具。

## 4. 現在的亂象

每條都附證據。「規則對照」寫該攔的規則。

1. **路徑規則兩天改了四次**（T3，#501；物品編輯器照抄）。

   | 時間 | 版本 | 內容 | commit |
   | --- | --- | --- | --- |
   | 12-12 19:40／20:18 | 修訂 4 (c) | 工具自寫路徑規則：每段不可空、`..` 只能放開頭、第二個字元是 `:` 算絕對路徑 | `66293c16f`、`aa9b240ce`；物品編輯器 `7bc4d2534`（21:51） |
   | 12-13 00:59／01:00 | 修訂 5 第一版 | 「合不合法」交給 Engine 的 `ContentPath`，工具往上找 `content.json` 當內容根，宿主路徑演算法留在工具 | `482605a43`、`6ece277d9`；AssetBuilder `5c839d913` |
   | 12-13 01:07～01:43 | 修訂 5 第二版 | 被退回（`-1213-tools-paths-engine-only`）。路徑演算法全交 Engine：加 E1、`NativePathBelow`，再改成 E2 `NativePathWithin`；內容根改成由外面給 | `09b97c42b`、`5a431c907`、`497fc559a`、`5173ced2b`；物品編輯器 `64580ed1c`、`6d2d65c52` |
   | 12-13 02:47 | E2 待定 | E2 的 A／B（判定跟隨連結、存取照字面，兩者對內容根的解讀不同）與 `CaseMismatch` 交使用者 | `05b78e20c` |
   | 12-13 11:33 | 暫停 | 使用者質疑「獨立工具不該有內容根」，路徑部分全部暫停 | `b9bf4c7d9`、`b22047607`；HANDOFF `2efc93c79` |

   - 每一版都在補上一版的洞：(c) 和 Engine 規則不一致 → 交給 Engine → 宿主演算法還在 → 交給 Engine → 判定與存取對內容根的解讀不一致 → 大小寫。
   - 沒有一版問過「工具為什麼需要內容根」。
   - **規則對照**：`repair-vs-rebuild`（同一元件反覆修補）、`no-shit-mountain`（先問該不該存在）；HANDOFF `-1213-tools-interaction-research` 已記主會話沒在第三次時停下。

2. **audio_editor 和 model_viewer／物品編輯器的方向相反，而且相隔不到 6 小時。**
   - 12-12 20:24：#508 的 audio_editor 拿掉內容根、catalog、id，只寫到作者選的位置（`dff97b785`；第 2.1 節）。
   - 12-13 01:00～02:47：T3 與物品編輯器加上內容根，要求文件和引用的檔都在內容根下（第 1 條）。
   - 兩件都是同一個原則（D1：工具不碰 catalog）的落實，結論卻相反。差別在於 model_viewer 與物品編輯器有「文件裡的引用」要寫，audio_editor 沒有。引用的寫法沒有被當成獨立的問題，就借用了內容路徑。

3. **catalog 的寫法改了兩次方向。**
   - 12-04 #428 Q4＝A：工具只插入那一行，理由「不動 Engine、排版是工具的知識」（HANDOFF `v8-arch-gyo2-tools-port-q4-insert-line`）。實作是 audio_editor 的文字掃描約 230 行（`tools/audio_editor/src/Registration.cpp:22-174`、`:244-289`）。
   - 12-12 D1：catalog 改由 AssetBuilder 一處寫。文字掃描整份搬進 AssetBuilder（#508 `tools/asset_builder/src/Registration.cpp:26-194`、`:291-353`）。
   - 12-13 P7＝A：推翻 Q4，改用 Engine 的 `WriteCatalog`，加排版選項（HANDOFF `-1213-508-catalog-write-a`）。
   - Q4 當時沒有發現 Engine 其實**已經有** `WriteCatalog`（`Catalog.hpp:112`）。共用筆記 `asset-builder-p7-catalog-write.md` 第 2 節已查證：它只有測試在用。

4. **catalog 的登記出現在三處，規則有兩套。**
   - audio_editor（gyo2）寫 catalog（第 2.1 節）。
   - AssetBuilder（#508）寫 catalog（第 2.5 節）。#508 合併時刪掉 audio_editor 那份，所以這是過渡期的重複，#508 已經處理。
   - voxel_map_editor 的 `voxel.catalog` 印條目（`tools/voxel_map_editor/src/Operations.cpp:515-541`），id 與 path 的規則自寫：
     - 允許 `..`、開頭 `/`、`a//b` 當 path；`IsRelativeContentPath` 都拒絕（`ContentPath.hpp:17-20`）。
     - id 沒有 128 字元上限；`IsValidAssetId`（`AssetId.hpp:21-24`）有。
     - 和修訂 4 (c) 是同一類問題：工具自寫規則，和 Engine 不一致。#508 沒有處理這一處。

5. **「工具的文件能不能放在內容根裡」有兩條相反的規則。**
   - audio_editor 的專案檔**禁止**放在內容根裡（`tools/audio_editor/src/ProjectFile.cpp:130-142`；README：內容根只放遊戲讀的東西）。
   - model_viewer、物品編輯器的中間文件**必須**放在內容根裡（Q-AB-2＝A；修訂 5 要求在內容根下）。組裝時排除。
   - #508 的 v3 專案檔不再知道內容根，第一條規則會跟著消失。但兩條規則從沒被放在一起比過。

6. **Engine 文件還寫著「工具寫 catalog」。**
   - `docs/architecture/target/v2/asset.zh-Hant.md:34`：「工具（模型檢視器的 `info`、audio_editor 寫 catalog）」。
   - `:62`：「作者與工具寫在 `assets/<產品>/` 的 catalog 裡」。
   - `:97`、`:290`（AS-12）：「工具照它寫」。
   - 12-12 D1 之後，這幾處說的是舊前提。D1 的 HANDOFF 列「修正的舊前提」只寫了 #428 與 asset 宣告第 15 節第 5 項。

7. **每個工具各包一層檔案讀寫。**
   - `FileAccess.cpp` 有五份：audio_editor 51 行、voxel_map_editor 66 行、model_viewer、物品編輯器、AssetBuilder 各一份。內容都是 `NativeFileUri`＋`ReadAllBytes`／`WriteFileAtomically`，再把 Engine 的錯誤換成工具的錯誤碼。
   - 主要是錯誤碼的轉換，算是 adapter，不全是重複。不過「宿主路徑一次讀完／原子替換」本身 Engine 沒有一個呼叫就好的入口；asset 的 `ReadWholeFile`（`engine/modules/asset/include/engine/asset/ReadWholeFile.hpp`）只有讀。
   - 嚴重度低，列出備查。

8. **（範圍外，觀察）內容根的取得在遊戲裡寫了三份。**
   - `games/object_connect/src/main.cpp:119`、`games/object_fps_pvp/src/match_main.cpp:109`、`games/object_fps_pvp/src/client_main.cpp:392`，都是「執行檔資料夾＋`GYO_GAME_ASSETS`」。
   - 修訂 5 引用它們作為「內容根由外面給」的依據。這屬於遊戲與 Engine 的事，不在本卡範圍。照 12-13「Engine 沒有就加在 Engine／OS 層」，可另開小事。

9. **`IsNativePathWithin` 在 #508 之後沒有工具呼叫。**
   - gyo2 上唯一的呼叫是 audio_editor 的「專案檔不可在內容根裡」（`ProjectFile.cpp:132`）；#508 刪掉這條。
   - E2 是從它抽出來的。所以 E2 的唯一用途就是 T3／物品編輯器的內容根換算。

## 5. 別家的做法

- **版本**：Godot `~/Code/GitHome/godot` 4.8.0 beta，`94fc09c6`；Bevy `~/Code/GitHome/bevy` `0.20.0-dev`（`Cargo.toml:3`），`6a911653f`。
- **讀法**：Godot、Bevy 的行號由子代理（general-purpose，Opus／high，只讀）讀原始碼取得。本卡親自抽查了下面標 ✔ 的幾處。Blender 本機沒有原始碼，docs.blender.org 對本環境回 403，所以 Blender 一節只有搜尋摘要，全部標**未查證**。

### 5.1 獨立 DCC 工具＋引擎的匯入器（Blender → Godot）

- **前提：素材由誰管**。Blender 沒有「專案」的概念。每個 `.blend` 自己記錄它引用的外部檔，路徑由作者管理。素材登記不在 Blender，在引擎那一側。
- **路徑**：`//` 代表「相對於引用它的 `.blend` 所在的資料夾」，預設用相對路徑。另存到別處時，Remap Relative 會依新位置重算原本是相對的路徑（**未查證**，搜尋摘要：Blender 手冊〈Saving & Loading〉、〈Relative Paths〉，issue #62612）。Asset Library 是另一套機制：在使用者的 Preferences 登記一個資料夾，catalog 檔是 `blender_assets.cats.txt`（**未查證**，手冊〈Asset Catalogs〉）。
- **Godot 這一側**：
  - `.blend` 由 Godot 的 `EditorSceneFormatImporterBlend` 處理（`modules/gltf/editor/editor_scene_importer_blend.cpp:102-104`）。
  - 流程：用 `globalize_path` 把 `res://` 的 `.blend` 換成絕對路徑（`:124`）；在背景啟動 Blender，匯出 glTF 到 `.godot/imported/`（`:135-138`；`editor_import_blend_runner.cpp:43-93`）；再讀回 glTF。
  - 誰登記：Godot 編輯器掃描檔案系統時，看副檔名決定能不能匯入（`editor/file_system/editor_file_system.cpp:1256-1291`）。
  - **Blender 完全不知道 Godot 的存在**。
- **glTF 的外部 URI** 也相對於 glTF 檔所在的資料夾：Godot `modules/gltf/gltf_document.cpp:785-786`；Bevy 用 `resolve_embed`，`crates/bevy_gltf/src/loader/mod.rs:1346`。
- **對 GYO 的意思**：工具（Blender）只管自己的文件，引用相對於文件本身。「這個檔是不是遊戲內容、叫什麼 id」全由引擎一側的匯入器與掃描決定。

### 5.2 引擎內建編輯器（Godot `res://`）

- **前提：素材全部由 Godot 編輯器管**。`EditorFileSystem` 掃描整個專案，由它決定哪些檔要匯入、寫 `.import` 與 `.uid`、分配 UID、產生 `.godot/imported/` 底下的輸出（子代理報告第一節 (i)）。
- **專案根**：`ProjectSettings::_setup` 依序找（`core/config/project_settings.cpp:693`）。找到 `project.godot` 的資料夾就是 `res://`（`:842-844`）；允許時會往上層找（`:859-866`）。
- **`localize_path`**（`:161-224`；✔ 抽查 `:161-166`、`:203-207`）：
  - 專案外的絕對路徑**原樣回傳**，不報錯（`:164-166`）。
  - 專案內的才換成 `res://`（`:207`）。
  - 呼叫的一方要自己看結果是不是 `res://` 開頭。
- **`.import`**：編輯器手寫整份（`editor/file_system/editor_file_system.cpp:2941-3032`，✔ 抽查 `:2941-2946`）。內容有 `[remap]`（importer、uid、輸出 path）、`[deps]`（`source_file`、`dest_files`）、`[params]`。執行期的 `ResourceFormatImporter` 只讀 `[remap]`，載入匯入後的輸出，不讀原始檔（`core/io/resource_importer.cpp:44-155`、`:172-192`）。
- **`ConfigFile::save`** 整份重寫（`core/io/config_file.cpp:145-154`、`:191-211`）。
- **引用**：`ext_resource` 同時寫 uid 與 `res://` 路徑；讀時 uid 認得就用 uid（`scene/resources/resource_format_text.cpp:2072-2081`、`:478-493`）。在編輯器裡搬檔時，編輯器改寫所有依賴檔（`editor/docks/filesystem_dock.cpp:1701-1726`）。
- **大小寫**：只在編輯器建置（`TOOLS_ENABLED`）開檔時警告，不擋（`drivers/unix/file_access_unix.cpp:102-115` ✔；`drivers/windows/file_access_windows.cpp:138-193`）。
- **對 GYO 的意思**：`res://` 與 `localize_path` 能成立，是因為所有工具都是 Godot 編輯器的一部分，編輯器擁有專案根、掃描、登記、id。使用者 12-13 指出的就是這個前提。GYO 的工具是獨立程式，沒有這些能力。把 `res://` 的形狀搬過來（T3 修訂 5 的內容根＋E2），等於只搬了路徑換算，沒搬它的前提。

### 5.3 Bevy（asset processor、`.meta`、`AssetSource`）

- **前提：沒有編輯器，也沒有中央登記**。asset source 資料夾（預設 `assets/`）就是唯一的事實來源，誰把檔放進去都可以：外部工具、作者、`AssetSaver`。資產的身分就是 `AssetPath`（加上可選的 label）（`crates/bevy_asset/src/path.rs:59-63`；`id.rs:23-45`）。
- **根**：`AssetPlugin.file_path` 預設 `"assets"`（`lib.rs:238-241`）。基準資料夾依序取 `BEVY_ASSET_ROOT`、`CARGO_MANIFEST_DIR`、執行檔所在的資料夾（`io/file/mod.rs:25-35`）。和 GYO 遊戲的「執行檔資料夾＋`GYO_GAME_ASSETS`」同類。
- **引用的解析**：`resolve`／`resolve_embed`（`path.rs:381-433`、`:458-494`）。開頭 `/` 相對於 source 根，不是檔案系統的根（`:469-476`）。`normalize_path` 保留多出來的 `..`（`:699-718`，✔ 抽查開頭）。走出根的路徑在**載入時**由 `is_unapproved`（`:577-593`，✔）＋`UnapprovedPathMode`（預設 `Forbid`，`lib.rs:279-288`；`server/mod.rs:2075-2094`）拒絕。
  - GYO 的 `ResolveReferencePath` 在解析時就拒絕，結果相同，時機早一步。
- **宿主絕對路徑→`AssetPath`**：公開 API **沒有**。內部的 `file_watcher::get_asset_path` 只給監看事件用，對根做 `strip_prefix`，失敗就 panic（`io/file/file_watcher.rs:62-77`，✔）。Bevy 不需要 `localize_path`，因為沒有「作者在對話框選檔」的工具在 Bevy 裡。
- **`.meta`**：`foo.png.meta`（`io/mod.rs:781-790`），內容是 `AssetAction` 的 `Load`／`Process`／`Ignore`＋設定（`meta.rs:38-87`）。序列化用 `ron::ser::to_string_pretty`，整份重寫（`meta.rs:188-197`）。
  - 子代理發現：processor 的文件說會在 source 建 `.meta`（`processor/mod.rs:85-86`），程式卻只寫 processed 那一側（`:1074-1097`、`:1225-1247`）。本卡沒有再查。
- **processor**：遞迴掃描 source，加上監看事件（`processor/mod.rs:839-860`、`:488-560`），輸出到 `imported_assets/Default/` 的同一個相對路徑。**沒有 catalog，也沒有 id 登記**。
- **大小寫**：`bevy_asset` 裡找不到大小寫一致性的檢查（子代理只搜了這個 crate）。
- **對 GYO 的意思**：
  - Bevy 的外部工具（Blender 等）只把檔寫進 `assets/`，引用相對於檔本身。路徑的合法性與走不走出根，由引擎讀的那一側判。
  - GYO 的 asset Module 已照這個做法：`ResolveReferencePath` 和 Bevy 的 `resolve_embed`＋unapproved 同義。GYO 多一份 catalog（id→path）。12-12 D1 把 catalog 交給 AssetBuilder 一處，AssetBuilder 就是 GYO 的「processor 加登記」。

### 5.4 對照

| | Blender＋Godot 匯入 | Godot 編輯器 | Bevy | GYO 現在（#501／#502） | GYO 推薦（A） |
| --- | --- | --- | --- | --- | --- |
| 誰管素材（登記、id、根） | 引擎的匯入器與掃描 | 編輯器 | 沒有登記；根由 AssetSource 決定 | AssetBuilder，**工具也持有內容根** | 只有 AssetBuilder |
| 工具知道根嗎 | 否 | 是（工具就是編輯器） | 沒有工具 | 是 | 否 |
| 文件裡的引用 | 相對於文件（`//`） | uid＋`res://` | 相對於檔（`resolve_embed`） | 相對於文件的內容路徑（E1 算） | 相對於文件（宿主路徑相對化） |
| 根外的引用 | 允許；引擎匯入時才處理 | `localize_path` 原樣留絕對路徑 | 解析允許、載入拒絕 | 工具存檔時拒絕 | 工具照寫；AssetBuilder 拒絕 |
| 大小寫 | （未查證） | 編輯器開檔時警告 | 無 | E2 加 `CaseMismatch`（待定） | AssetBuilder 讀檔時查（待定，第 8 節） |

## 6. 提案：工具 ↔ Engine 的交互模式

三個選項都保留 12-13 的原則「基礎功能用 Engine 的」，也都保留 D1「catalog 只有 AssetBuilder 碰」。差在**內容根**歸誰。

### 6.1 A（推薦）：工具＝獨立 DCC，AssetBuilder＝唯一的素材管理者

- **角色**：
  - **作者工具**（audio_editor、voxel_map_editor、model_viewer、物品編輯器，以及之後的 ui_editor）：
    - 讀任何位置的宿主檔。
    - 寫自己的中間文件或輸出檔。
    - 預覽與檢查用 Engine 的 loader（`FbxLoader`、`WavLoader`、`PngLoader`＋沒有 `ContentPathIndex` 的 `LoadContext`）。這是 `LoadContext.hpp:24-28` 本來就為工具留的用法。
    - 不知道內容根、catalog、id。
  - **AssetBuilder**：
    - 擁有內容根、`content.json`、catalog（P7＝A 後用 `WriteCatalog`）、id、建置清單、轉換器、`import`。
    - 用 Engine asset 的整套函式：`ReadContent`、`IsRelativeContentPath`、`IsValidAssetId`、`ResolveReferencePath`、`WriteCatalog`。
  - **遊戲**：執行期的素材管理（`AssetStore`、`world_asset`）。
- **資料流**：
  1. 作者工具寫出中間文件或輸出檔。
  2. AssetBuilder 的 `build`（中間文件）或 `import`（現成的檔）把它們寫進內容根，並登記。
  3. 遊戲讀。
- **中間文件的引用**：
  - 寫成「相對於這份文件的路徑」，`/` 分隔。
  - 工具用 Engine 的一個新函式把宿主路徑相對化：「從文件所在的資料夾到目標檔」（暫名 `RelativeNativePath`，放 `engine/core/io` 的 `NativeFileSystem.hpp`，`IsNativePathWithin` 旁邊；屬 OS／IO 層，AGENTS §1-5）。
  - 讀回時，用 Engine 已有的 `IO::Path::Parent`＋`RemoveDotSegments`（`engine/core/io/include/engine/io/path/PathUtils.hpp:26`、`:30`）把文件的資料夾和引用接成宿主路徑，**不必新增**。
  - 文件和目標檔都在內容根下時，這段文字和 E1 算出的內容路徑引用逐字相同。AssetBuilder 照舊用 `ResolveReferencePath`（`Converter.cpp:36`）解析，**格式不變**。
- **判斷的歸屬**：
  - 引用是否合法（`:`、`\`、控制字元）、是否走出內容根、檔在不在：AssetBuilder 判（建置或 `check` 時）。
  - 工具存檔時只擋「算不出相對路徑」（例：Windows 上不同磁碟）。
- **Engine 的新增**：1 個 IO 層函式。E1、E2 不要（第 8 節）。
- **代價**：
  - 錯誤晚發現。作者在 model_viewer 引用了 `~/Downloads/x.wav`，工具照寫 `../../../Downloads/x.wav`，要到 AssetBuilder `build`／`check` 才被拒。Blender 與 Godot 也是這樣（Godot 的 `localize_path` 對專案外的檔原樣回傳，`project_settings.cpp:164-166`）。可以減輕：工具在欄位旁顯示寫出的引用文字。
  - #501、#502 已寫好、審過的內容根程式要拿掉（第 7 節）。
  - 中間文件要不要放在內容根下，由 AssetBuilder 的建置清單決定（`source` 必須是內容路徑，`Manifest.cpp:61`、`:92`），工具不管。Q-AB-2＝A 照舊成立。
- **別家**：Blender＋Godot 匯入器、Bevy 的外部工具（第 5.1、5.3 節）。

### 6.2 B：維持 T3 修訂 5（工具在內容根之下工作）

- **角色**：作者工具收內容根（`--content`、資料夾對話框）。宿主路徑一進來就換成內容路徑（E2＋`IsRelativeContentPath`），讀用 `ResolveReferencePath`，寫用 E1，存取用 `JoinContentRoot`。文件與引用的檔都必須在內容根下。
- **Engine 的新增**：E1、E2，再加上待定的 E2 A／B 與 `CaseMismatch`。三個公開介面，外加一個解讀問題（判定跟隨連結、存取照字面）。
- **好處**：
  - 錯誤在工具存檔時就發現。
  - 工具和 AssetBuilder 用同一個命名空間。
  - 程式已寫好、經過審查（`5a431c907`…`789edd6a5`）。
- **代價**：
  - 「內容根」是素材管理的概念。每個工具都要多一個內容根設定、UI、測試用的根。這和使用者的前提「獨立的工具沒有Engine asset 管理的能力」衝突。
  - 它是 Godot `res://` 的形狀，但沒有 Godot 的前提（第 5.2 節）。
  - audio_editor（#508）已經走相反方向，兩條規則要並存或再統一。
  - E2 的連結解讀問題還要另外定。
- **別家**：Godot 編輯器（前提不同）。

### 6.3 C：工具併進 Engine 管理之下（只作對照，不推薦）

- **角色**：像 Godot 編輯器或 Unity AssetDatabase。有一個常駐的素材資料庫，負責掃描內容根、寫 sidecar（`.import`／`.meta`）、分配 uid；工具成為它的一部分，搬檔時自動改寫引用。
- **代價**：需要編輯器殼、掃描、sidecar、uid 等新機制，規模遠大於 A、B。使用者原話「還沒到那個程度」。
- **什麼時候再看**：
  - 作者常常搬檔或改名，需要自動改寫引用（Godot `rename_dependencies`、uid）。
  - 或者工具要即時看到其他工具寫出的素材變動（#399 RC-AP6「常駐的監看工具」）。

### 6.4 推薦與理由

推薦 **A**：

1. 符合使用者的前提：獨立工具不碰素材管理；素材管理留在 AssetBuilder 一處（D1 的延伸）。
2. 先問「該不該存在」：工具的內容根、E1、E2、`CaseMismatch` 都是為了讓工具做 AssetBuilder 已經在做的判斷，拿掉以後少三個 Engine 公開介面，多一個 IO 層的小函式。
3. 和 #508 的 audio_editor 同一個方向，五個工具只剩一種模式。
4. 中間文件格式不變（引用文字相同），AssetBuilder 的解析也不變。
5. 和 Blender、Bevy 的外部工具一致。Bevy 是 ECS 的主要參考。

## 7. 影響表（照 A）

| 對象 | 要改什麼 | 不變的 |
| --- | --- | --- |
| **#501 model_viewer** | 拿掉內容根：`--content`、`model.set_content_root`、視窗的選內容根、`ContentPathOf`、`FileOf`、`FileExists`（`src/References.cpp:34-57`；`src/Main.cpp:115-118`；`src/Operations.cpp:95-97`、`:274-278`）。`ResolveReferences`／`ReferencesTo` 改用 IO 層的相對化與 `RemoveDotSegments`。`(model, clip)` 不重複的比對改成比解析後的宿主路徑。revert E1、E2 的 Engine 改動（`5a431c907`、`497fc559a` 的 Engine 部分），加新的 IO 函式與它的 Engine 測試。宣告 §7.7 修訂 5 的路徑部分改寫成「修訂 6」；fixture 不必再放在內容根下三層。 | 中間文件格式 `gyo.model_events` v1、引用的文字、FBX／WAV 的讀法、shell 操作表、修訂 4 (a)(b) 與 (c) 的非路徑項 |
| **#502 物品編輯器** | 同 #501：拿掉內容根（`src/References.cpp`、`IsContentRoot`、`src/Operations.cpp:141-259` 的內容根處理、`ItemDatabase` 的 `root_`）。`weapon` 的引用改用 IO 層的相對化。分支 merge 了 T3 的 `497fc559a`，要跟著 #501 的新 commit 再 merge。 | `gyo.item_db` v1 格式、記錄的編輯、#502 在 #501 之後合併 |
| **#508 AssetBuilder** | 不必為 A 改。已經是「唯一素材管理者」的形狀：內容根、`ResolveReferencePath`（`Converter.cpp:36`）、`(model, clip)` 比解析後的路徑（`d6abd6e54`）。P7＝A 照做。voxel 地圖的匯入看下面那列的決定。若定要做 `CaseMismatch`，放在這裡（第 8 節）。 | 建置清單、`import`、`build`、`check` |
| **audio_editor** | gyo2 上的版本（寫內容根、catalog）由 #508 拿掉；#508 合併後已符合 A。 | 專案檔 v3 |
| **voxel_map_editor** | `voxel.catalog`（`src/Operations.cpp:515-541`、`:708-714`）印的是 catalog 條目，屬素材管理，而且規則自寫（第 4 節第 4 條）。照 A 拿掉，改由 AssetBuilder `import` 登記地圖。要使用者定做法（0.3 第 3 項），兩個選項：(i) `import` 收地圖的 `map.json`，用 Engine 的 voxel_map loader 讀，從 `LoadContext::References()`（`LoadContext.hpp:21-22`、`:108`）拿到 region 檔，一起登記。這是通用的「帶著 loader 宣告的引用一起 import」，不必放 voxel 的知識；Engine 的 loader 已經這樣宣告 region（`engine/modules/voxel_map/src/VoxelMapLoaders.cpp:39`）。(ii) 照舊由作者手改 catalog，只拿掉 `voxel.catalog`。 | 寫 grid 與地圖資料夾（工具的輸出，和 audio_editor 寫 WAV 同類） |
| **Engine** | 加 1 個 IO 層函式（宿主路徑相對化）。不加 E1、E2；`IsNativePathWithin` 照舊。`docs/architecture/target/v2/asset.zh-Hant.md:34`、`:62`、`:97`、`:290` 的「工具寫 catalog」改成「AssetBuilder 寫」（圖書管理員或 #508 一併）。 | `ContentPath.hpp`、`Catalog.hpp`（P7 的排版選項照做） |
| **工具宣告** `tools-port-declaration.zh-Hant.md` | 寫明 A 的角色與資料流，作為 T4（ui_editor）以後的工具的共同條款。ui_editor「讀 catalog」的問題（`-1212-t3-tools-no-catalog-d1` 未涵蓋）照 A 的答案是「不讀」，T4 開工前再確認。 | P6（格式 owner、對齊測試） |

**如果選 B**：#501、#502 照修訂 5 繼續，交 E2 的 A／B 與 `CaseMismatch`；voxel_map_editor 那一列照樣要處理（第 4 節第 4 條和 A／B 無關）；audio_editor 不必回頭加內容根（它沒有引用要寫）。

## 8. E1、E2、`CaseMismatch` 的去留

| 項目 | A 下 | B 下 | 理由 |
| --- | --- | --- | --- |
| **E1 `ReferencePathTo`**（`ContentPath.hpp`，`5a431c907`） | **不要**。工具不算內容路徑；AssetBuilder 只解析、不寫引用（轉換輸出的是 id 化的遊戲資料，`ModelEvents.cpp:38-39`）。 | 要，放 asset `ContentPath`（現案） | 沒有使用者就不留。Godot 的 `path_to` 在核心字串，是因為 Godot 的工具就是編輯器（第 5.2 節） |
| **E2 `NativePathWithin`**（`NativeFileSystem.hpp`，`497fc559a`） | **不要**。工具沒有根可比。`IsNativePathWithin` 照原本的實作留著 | 要，放 IO 層，另定 A／B | E2 的唯一用途是工具的內容根換算（第 4 節第 9 條） |
| **E2 的 A／B** | 不必定 | 要定 | A 下 E2 不存在 |
| **`CaseMismatch`** | 工具不要。要不要在 **AssetBuilder 讀檔時**查（`import --file`、`build` 讀的引用、`check` 讀 catalog 的每個 path），交使用者定。要的話，查的函式放 OS 層（比對磁碟上的實際名字，Godot `file_access_unix.cpp:102-115` 的做法），回報錯誤，不自動改正（AGENTS §1-9） | 放 E2，工具開檔時查（現案） | 大小寫的事實（「這個檔在大小寫敏感的平台會找不到」）屬於素材進不進得了遊戲，是素材管理的事。A 下對話框回的是磁碟上的實際名字，只有命令列手打的名字會錯 |
| **新增：IO 層的宿主路徑相對化** | 要 | 不要 | 第 6.1 節 |

## 9. 對 #508 P7＝A

**沒有不同的結論。** 照 A，catalog 只剩 AssetBuilder 一個寫入者。排版固定由 Engine 的 `WriteCatalog` 決定，和 Godot（`ConfigFile::save` 整份重寫）、Bevy（`.meta` 由 `to_string_pretty` 整份重寫）一致。

補充一點，不影響 P7：voxel_map_editor 的 `voxel.catalog` 拿掉（第 7 節）之後，GYO 裡就不再有 Engine 以外產生 catalog 文字的程式。

## 10. 沒查證的事與後續

- **未查證**：
  - Blender 的 `//`、Remap Relative、Asset Library、Pack Resources，只有搜尋摘要（第 5.1 節）。
  - Bevy processor 寫不寫 source 的 `.meta`（第 5.3 節），本卡沒有再查。
  - macOS 對話框會不會把 `/tmp` 回成 `/private/tmp`（T3 宣告 §7.7 原列）。A 下工具不比根，這個問題消失；B 下仍要查。
- **沒跑**：本卡沒有建置、沒有跑測試。第 2 節的讀寫表來自讀程式。
- **範圍外，可另開小事**：
  - 遊戲裡三份內容根計算（第 4 節第 8 條）。
  - 五份 `FileAccess`（第 4 節第 7 條）。
  - Engine 裡有兩套字面路徑規則：`IO::Path::Normalize`／`RemoveDotSegments`（`engine/core/io/include/engine/io/path/PathUtils.hpp:11-30`）與 asset `ContentPath` 自己的分段（`engine/modules/asset/src/ContentPath.cpp`，不呼叫 `IO::Path`）。規則不同（例：`IO::Path` 預設把 `\` 換成 `/`，`ContentPath` 拒絕 `\`），各有用途，沒判是否該合併。
- **規則對照**（本卡發現的）：第 4 節第 1、2 條該攔的是 `repair-vs-rebuild` 與 `no-shit-mountain`。另外，`copy-mature-solutions-first` 要求「別家的例子連同前提一起看」，修訂 5 引 Godot 時只看了 `path_to`／`res://`，沒看「Godot 的工具就是編輯器」這個前提。
