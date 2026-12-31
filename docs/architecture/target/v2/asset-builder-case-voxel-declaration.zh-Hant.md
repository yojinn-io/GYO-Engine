<!-- batch: old-architecture-target-v2 -->
# 子宣告：AB-case-voxel（`v8-arch-gyo2-asset-builder`）

總宣告：[asset-builder-declaration.zh-Hant.md](asset-builder-declaration.zh-Hant.md)。這一份只寫工具交互模式 A 底下屬於 AssetBuilder 的四件事，排在 AB-items 之前。

## 0. 現況

| 日期 | 狀態 |
| --- | --- |
| 2026-12-13 | 交主會話核對。範圍內只新增一個公開介面（OS 層，第 3.1 節）；第 6 節列和主會話指示文字不同的地方 |
| 2026-12-13 | 主會話核對後放行（第 6 節五點同意；第 3 點的代價記進〈後續小事〉）。S1～S5 完成（`68051a6b1`、`652fba0b5`、`d31e9a668` 與之後的 commit）；本機 macOS 突變 S1 5／5、S2 7／7、S3 11＋2／13 killed。偏離第 4 節的兩處（純函式不單獨測、`BadReference` 與遞迴去重沒有 fixture）記在 dev_log〈AB-case-voxel〉。S6（本機全量、L1、Linux 相關突變、純淨 Code Review）進行中 |
| 2026-12-13 | S6 完成，**交合併前核准**。純淨 Code Review（Opus／high，Fable 停用中）13 項：改 8 項、不改 6 項附理由（dev_log）。HEAD `4438bfa21`：本機全量 328／328、L1 三平台過（run 49078623632）、Linux 相關突變 60／60 killed（VALID） |

## 1. 依據

- 使用者 12-13 選工具交互模式 A（原話「工具交互模式選 A」；HANDOFF `v8-arch-gyo2-1213-tools-mode-a-499-ea`，gyo2 `7ec182f42`）。核准的內容含「Engine 新公開介面兩個」，其中 OS 層「取得磁碟上實際檔名」歸這份；IO 層「宿主路徑相對化」歸 #501。
- 研究卡 #511 `tools-interaction-research.zh-Hant.md`（分支 `claude/gyo2-tools-interaction-research-db9bbd`）第 7 節影響表的 AssetBuilder、voxel_map_editor、Engine 三列，第 8 節 `CaseMismatch` 那一列。
- 主會話分工（12-13）：
  1. OS 層函式，做法參考 Godot，至少比兩家；Windows、macOS 查實際名字，Linux 照字面。
  2. `CaseMismatch`：AssetBuilder 讀檔時查，用 `Result` 回報，不自動改正（AGENTS §1-9）。
  3. voxel 地圖走 (i)：`import` 收 `map.json`，用 Engine 的 loader 讀，從 `LoadContext::References()` 拿 region 一起登記；這是通用的「連同 loader 宣告的引用一起 import」，AssetBuilder 不放 voxel 的知識；拿掉 `voxel.catalog`。
  4. `asset.zh-Hant.md` 的「工具寫 catalog」改成「AssetBuilder 寫」。

## 2. 別家怎麼做（原始碼：`~/Code/GitHome`）

| 誰 | 做法 | 出處 |
| --- | --- | --- |
| Godot（Unix） | 編輯器組建開檔讀時，`realpath` 拿到的路徑和要求的不同、但小寫後相同，就印警告；只差大小寫才警告，所以經過連結的路徑不查 | `drivers/unix/file_access_unix.cpp:102-115`、`:235-242`（`get_real_path` 用 `::realpath`） |
| Godot（Windows） | 只查相對路徑與 `res://`、`user://`：逐段 `FindFirstFileW`，拿 `cFileName`（目錄裡存的名字）和要求的那段比，接成「磁碟上的路徑」放進警告 | `drivers/windows/file_access_windows.cpp:138-195` |
| Bevy | 不查。`bevy_asset` 沒有大小寫的處理；檔案監看刻意不讀檔案系統來正規化路徑 | `crates/bevy_asset/src/io/file/file_watcher.rs:56`（`normalize`＋`absolute`，不用 `canonicalize`）；`crates/bevy_asset` 搜 case 沒有相關程式 |
| macOS 系統函式（本機實測，非原始碼） | `realpath(3)` 回磁碟上的大小寫（`subdir/myfile.wav` → `SubDir/MyFile.Wav`）；`getattrlist(ATTR_CMN_NAME, FSOPT_NOFOLLOW)` 回該項目自己存的名字：不跟隨連結（`linkname` → `LinkName`），Unicode 正規化也是存的那種（NFC 查得到 NFD 的檔，回 NFD） | 測試程式放在暫存區，結果記在 dev_log |

採用 Godot 的「逐段拿目錄裡存的名字」（Windows 那一半）。和 Godot 不同的地方：

1. **回傳，不警告。** OS 層只回答「存的名字是什麼」，要不要算錯、怎麼報由呼叫端決定（AGENTS §1-9）。Godot 把判斷和印出寫在開檔裡。
2. **三個平台都逐段、不跟隨連結。** Godot Unix 用 `realpath`：連結會被換成目標，所以它只好在「不只差大小寫」時不警告，經過連結的大小寫錯誤就查不到。macOS 改用 `getattrlist` 逐段拿名字。
3. **Linux 照字面。** 和 Godot、Bevy 一樣不查（預設大小寫敏感；`DefaultCaseSensitivePaths` 已寫「a volume may differ」）。

為什麼不用既有的 `OS::Files::ResolvedPath`：它跟隨連結、去掉 `.`／`..`，段數會變，對不回內容路徑的哪一段。

## 3. 設計

### 3.1 OS 層：`OS::Files::PathAsStored`（唯一的新公開介面）

```cpp
// engine/core/os/include/engine/os/Files.hpp
[[nodiscard]] Base::Result<std::string, OSError> PathAsStored(std::string_view utf8Path);
```

- 回傳：同一條路徑，`/` 分隔，**段數不變**。每一段存在的名字換成它所在目錄存的寫法；`.`、`..`、根（`/`、`C:`、`//server/share`）照寫的；第一個不存在的段和它之後的照寫的。
- 每段在「到它為止照寫的前綴」裡查，前綴由 OS 照常解析（連結、`..` 都照 OS）；被查的那一段自己不跟隨連結。
- 平台：
  - Windows：逐段 `FindFirstFileW`，取 `cFileName`。名字含 `*`、`?` 是 `InvalidPath`（萬用字元會配到別的檔）。8.3 短名回長名、結尾的點與空白被 Win32 去掉，都會回不同的寫法，照實回傳。
  - macOS：逐段 `getattrlist(ATTR_CMN_NAME, FSOPT_NOFOLLOW)`。
  - Linux：照寫的，不呼叫 OS（平台差放在 `Platform.hpp` 既有的平台物件裡，和 `CaseSensitivePaths` 同處）。
- 錯誤：空路徑、NUL、非 UTF-8 是 `InvalidPath`／`InvalidEncoding`（照 `Files.hpp` 開頭的通則）；「不存在」不是錯誤；其他（沒有權限）照 OS 的碼回傳。
- 不換掉 `ResolvedPath`、`SamePathComponent`、`DefaultCaseSensitivePaths`。

### 3.2 AssetBuilder：`CaseMismatch`

- `ErrorCode::CaseMismatch`：一個內容路徑在磁碟上存的寫法和寫的不同（大小寫、Unicode 正規化、Windows 的短名）。在大小寫敏感的平台上，遊戲會找不到這個檔。detail 寫「寫的 → 存的」。
- 比法：`PathAsStored(JoinContentRoot(root, path))`，只比最後那幾段，也就是內容路徑本身，逐位元組比。內容根自己的寫法不比，因為遊戲只看內容路徑。比較寫成純函式（輸入內容路徑和存的那幾段），三個平台都測得到。
- 查的地方：
  - **`import`**：登記的 `--path`，以及第 3.3 節帶進來的每個引用的路徑。在寫入之前查已經存在的段，不符就什麼都不寫。
  - **`build`**：讀到的每個內容路徑，即清單的 `source` 和轉換器讀的檔（`FileCache::Read`）。
  - **`check`**：catalog 的每個 `path`，加上清單的 `source`。這一個會把所有不符的都列在 detail 裡（一行一個），作者一次改完。
  - **三個命令共用的 `ReadContentRoot`**：`content.json` 列的每個 catalog 檔名。catalog 拼錯，在 Linux 上整個內容根都讀不到。
- 不自動改正，也不改 catalog（AGENTS §1-9）。

### 3.3 `import` 連同 loader 宣告的引用（voxel 走 (i)）

- AssetBuilder 認得的 loader 加上 voxel_map Module 的 `VoxelMapLoader`（`voxel_map`）與 `VoxelRegionLoader`（`voxel_region`），和 `WavLoader`、`FbxLoader` 放在同一張表（`Loaders.cpp`）。這只是 Engine loader 的清單，不是 voxel 的知識。
- 讀匯入的檔時，`LoadContext` 的路徑用登記的 `--path`。`References()` 裡 kind 是 Path 的每一筆：
  - **目的地**：`DeclaredReference::path`，已經照 `--path` 的資料夾解析成內容路徑。
  - **來源**：`--file` 的資料夾接上 `writtenPath`（`IO::Path::Parent`＋`RemoveDotSegments`；研究卡第 6.1 節說這兩個已經有，不必新增）。
  - **型別**：`typeName`。
  - **id**：
    - 目的地已經有條目，而且型別相同，就沿用那個 id。repo 現有地圖的 `….r_0_0` 會原樣保留。
    - 型別不同是 `InvalidRegistration`。
    - 沒有條目時，用 `<匯入的 id>.<writtenPath 去掉 . 段與副檔名，/ 換成 .>`，例如 `object_fps_pvp.map.biome.regions.r_0_0_bbd760b6722afc04`。
  - **條件**：推得出的 id 要合 `IsValidAssetId`，而且沒有被別的路徑用掉。
  - **遞迴**：被帶進來的檔，如果表裡有它型別的 loader，也照樣讀、照樣帶它的引用；用內容路徑去重。
- **帶不進來的引用，列在報告裡，不拒絕匯入。** 這包括 `BadReference`、來源檔不存在、`writtenPath` 往上走出檔的資料夾而推不出 id。報告是 `ImportReport::unresolved`，每筆有路徑與理由；CLI 會印出來。
  - 理由：Engine 的 loader 契約寫明「引用的失敗是那個依賴的失敗，不是本體的」（`FbxLoader.cpp:95-97`、asset 5.17）。
  - Godot 匯入場景時，找不到的外部貼圖也是警告，不是拒絕。
  - 要讓推不出 id 的引用進來，作者先把那個檔各自 `import`；之後再匯入本體時，會照上面的規則沿用已有的條目。
- **寫入**：
  - 引用的檔和本體一樣，先全部查完，再用 atomic replace 寫入，最後讀回比對（照 `WriteContent` 既有的流程）。catalog 一次寫完。
  - 會蓋掉別人的檔就是 `ReplacesKeptFile`。屬於這次匯入的 id（本體和推出的那些）可以蓋。
- **報告**：`ImportReport` 加兩欄：`references`（登記或沿用的引用：id、路徑、是否複製），以及上面的 `unresolved`。操作表 `asset.import` 的 JSON 也加這兩欄。
- **voxel_map_editor**：拿掉 `voxel.catalog`，包括操作表那一列（`src/Operations.cpp:708-714`）、`Catalog`、`CatalogName`（`:515-541`）、它的測試，以及 `shell-declaration.zh-Hant.md:273` 那一列（改成註明已拿掉，指到這份）。`ReadMapSummary` 還有 `inspect-map` 在用，留著。

### 3.4 文件

- `asset.zh-Hant.md` 第 34、62、98、291 行（研究卡寫成 `:34`、`:62`、`:97`、`:290`，當時的行號）：「工具寫 catalog」改成「AssetBuilder 寫」，「工具、Script、手寫」改成「AssetBuilder、Script、手寫」。
- `docs/architecture/os.md`：加 `PathAsStored`，寫在 `ResolvedPath` 旁邊。
- `asset-builder.zh-Hant.md`：第 2.1 節 `import` 寫明連同引用匯入，第 2 節寫明 `CaseMismatch`。
- 總宣告第 0 節加一列指到這份；第 5 節批次樹加 AB-case-voxel。
- dev_log `2026_12_12_gyo2_asset_builder.zh-Hant.md` 加一節。

## 4. 判定、測試、突變

- **OS**（`tests/common/os/FilesTests.cpp`）：
  - 用暫存資料夾建 `SubDir/MyFile.Wav`，以 `subdir/myfile.wav` 查。期待值看這個卷實際分不分大小寫：先用 `Exists` 測小寫的名字，查得到就該回存的寫法，查不到就該照寫的。這樣在 CI 的三個平台、以及大小寫敏感的 macOS 卷上都成立。
  - 其他情況：不存在的尾段照寫的；`.`、`..` 照寫的；段數不變。
  - POSIX 加一個：以錯的大小寫查連結名，回的是連結自己的名字，不是目標的。
  - Windows 加一個：名字含萬用字元是 `InvalidPath`。
- **AssetBuilder**：
  - 比較的純函式。
  - `import`、`build`、`check` 各一個 `CaseMismatch`。卷不分大小寫時斷言會報；分大小寫時斷言不誤報。
  - `check` 會列出全部不符的路徑。
  - catalog 檔名拼錯的情況。
  - voxel 地圖匯入：fixture 用 repo 的 `biome` 地圖，或縮小的版本。要測到的情況：
    - region 一起複製並登記。
    - 已登記的路徑沿用原來的 id。
    - 推出的 id 被別的路徑用掉時拒絕。
    - `BadReference` 和缺檔進 `unresolved`。
    - FBX 設 `textures` 為 true、貼圖用相對路徑時，貼圖會以 `image` 登記。
- **voxel_map_editor**：拿掉 `voxel.catalog` 的測試。操作清單的測試改成不含 `catalog`。
- **突變**：
  - os：macOS 回寫的名字而不是存的、不存在後仍繼續查、改變段數、Windows 不拒絕萬用字元。
  - asset_builder：比較只比根、`check` 只報第一個、`ReadContentRoot` 不查 catalog 檔名、引用不複製、沿用 id 改成推出的 id、`unresolved` 改成拒絕、遞迴不去重。
  - 各組照 D184 只跑相關的。合併前在 Linux 跑一次相關突變（排主機先問主會話）。

## 5. 分批、模型／ギア、估時、停止條件

一個 PR（從 gyo2 開新分支 `claude/gyo2-ab-case-voxel`，draft）。

| 步 | 內容 | 段 | 實作者 | 審查 |
| --- | --- | --- | --- | --- |
| S1 | `PathAsStored`（三平台）與 OS 測試、突變 | 上段（公開介面） | 本卡 Opus／high | 純淨 Code Review Opus／high（12-13 起 Fable 全停，報告寫明） |
| S2 | `CaseMismatch` | 上段（AssetBuilder 的錯誤契約） | 同上 | 同上 |
| S3 | 引用一起匯入、voxel loader | 上段 | 同上 | 同上 |
| S4 | 拿掉 `voxel.catalog` | 下段 | 同上 | 同上 |
| S5 | 文件、dev_log | 下段 | 同上 | — |
| S6 | 本機全量 `ctest -L "cpu\|shader"`、相關突變、L1、Linux 相關突變 | — | 同上 | — |

- 估時：S1 2.5 h、S2 2 h、S3 3.5 h、S4 0.5 h、S5 1 h、S6 2 h，合計約 11.5 h。
- 停止條件（停下回報主會話）：
  - 需要第二個新的 Engine 公開介面，或要改 asset／voxel_map Module 的介面。
  - Windows 的 `FindFirstFileW` 行為在 L1 和這裡寫的不同，修兩輪還沒好。
  - 單一問題查超過 2 小時，或總時數超過 17 h（1.5 倍）。

## 6. 和主會話指示文字不同的地方（請核對）

1. **`import --file` 不直接查。** 查的是它被登記成的內容路徑（`--path`）。
   - `--file` 在內容根外時，它的名字不會進遊戲。例如作者打 `~/downloads/hit.wav`，磁碟上是 `~/Downloads/Hit.wav`，複製進去以後的名字是 `--path`，遊戲沒問題；這時報錯是誤報。
   - `--file` 就是內容根裡那個檔時（`copied` 為 false），它的寫法就是 `--path`，已經被查到。
   - 研究卡第 8 節的理由是「素材進不進得了遊戲」，照這個理由只查內容路徑。
2. **`check` 以外也查 catalog 檔名。** 檔名拼錯時，`import` 與 `build` 都會在 Linux 讀不到內容根，所以放在三者共用的 `ReadContentRoot`。
3. **引用的 id 是新規則**（`<id>.<相對路徑>`），在第 3.3 節。
   - 舊的 `voxel.catalog` 用座標（`.r_X_Z`），那是 voxel 的知識，照 A 不能放進 AssetBuilder。
   - 代價：region 的檔名帶內容雜湊，重存後路徑會變，於是登記成新的 id。舊的條目和舊的檔留著，AssetBuilder 不替作者刪。要刪得有「這次匯入帶進來的」紀錄，和總宣告第 4.8 節 AB-items「只刪清單記錄為這一筆產生的」是同一種機制；到 AB-items 時一起看。這件記進〈後續小事〉的候選，由主會話判。
4. **模型匯入的行為會變。** `FbxLoader` 的 `textures` 預設是 true（`FbxLoader.hpp:61`）。
   - 模型宣告的相對路徑貼圖，會一起被複製並以 `image` 登記。
   - 絕對路徑或缺檔的貼圖，會列在 `unresolved`。
   - 今天的做法是不理這些貼圖，遊戲執行時才出現依賴失敗。
   - repo 的 catalog 與 AssetBuilder 的測試都設 `textures` 為 false，不受影響。
   - 這是「通用的引用匯入」的直接結果。如果要模型維持原樣，就得加開關。我判斷不加，因為加開關等於替模型留特例。
5. **帶不進來的引用列在報告裡，不拒絕。** 理由在第 3.3 節：loader 契約、Godot 的做法。地圖少了 region 會載不起來，但 CLI 會把它列出來。

## 7. 交主會話的事

- 這份的核對。只要沒有超出第 3.1 節那一個公開介面，照分工放行。
- 第 6 節第 3 條：舊 region 條目的清理，是否記進〈後續小事〉。
- Linux 相關突變排主機（S6）。
