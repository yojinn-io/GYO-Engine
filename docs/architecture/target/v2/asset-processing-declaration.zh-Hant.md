<!-- batch: old-architecture-target-v2 -->
# asset 處理（來源→處理→部署）事前宣告（`v8-arch-gyo2-asset-processing`）

## 0. 狀態與根據

- **狀態**：**使用者 2026-11-30 動工前核准**（原話「核准」，在本卡；核准的版本 `bccaa25b`）。選項 Q-AP-1～4 同日「照建議」全選 A（第 12 節）。
- 批次代號 `v8-arch-gyo2-asset-processing`；分支 `claude/gyo2-asset-processing`（基於 gyo2 `077f76f8`），draft PR 開向 `gyo2`。
- 設定：Opus／high。上段：改 Data Contract（catalog 的 `path` 的意思、`content.json`）、建置層的公開介面（處理器的登記）、Tool↔Engine 的資料契約（處理器的命令列）。
- 由來：HANDOFF `v8-arch-gyo2-render-b2-q2-shader-as-asset`、`v8-arch-gyo2-asset-processing-card`（使用者 2026-11-30 side chat，經主會話）。使用者原話：「其實一直以來，我都是想吧HLSL當成資源或者腳本來管理的。這個我想選C，也要在這一批一起處理。超過範圍的部分交給主會話開任務卡。」「選A，catalog 先一個個加，如果而且這個登記，其實不是由人去管的。後面會有工具接手。」「asset 處理卡 注意，shader 還是放在assets裡。」
- 讀的版本：gyo2 `077f76f8`；渲染 B2 宣告 `origin/claude/gyo2-render-b2` `3db8530e` 第 18 節（還沒照 Q-B2-2 C 改寫）；Bevy `6a911653f`；Godot `94fc09c`。
- **範圍只有兩件**：(1) catalog 的 `path` 指**來源檔**、部署出去的是**處理過的檔**（改 AS-12 的意思）；(2) 組裝（`build/assemble_runtime.py`）會轉檔。其餘列在第 11 節「不做」，要做的交主會話。
- 順序：本卡先合併，渲染 B2（#394）才實作。

## 1. 現況（gyo2 `077f76f8`）

**catalog 與 asset 的 C++**

- catalog 的格式：`content.json` 列 catalog，每項 `{id, type, path, format?, settings?}`（`docs/architecture/target/v2/asset.zh-Hant.md:47-63`；`engine/modules/asset/include/engine/asset/Catalog.hpp:12-31`）。`format` 省略時取 `path` 的副檔名（`asset.zh-Hant.md:63`；`Catalog.hpp:67` `EffectiveFormat`），loader 以（`type`、`format`）選（AS-9，`asset.zh-Hant.md:262-264`）。
- **AS-12**（`asset.zh-Hant.md:276`）：「catalog 是 asset 擁有的 Data Contract……執行期讀，不需要 build 的產物」。`path` 今天的意思＝執行期在內容根目錄下讀的那個檔；`asset.zh-Hant.md:44` 已寫「改名、搬移、事先轉檔：只改 catalog 項目的 `path` 或 `format`，id 不變」，`:36` 把「事先轉檔的工具」列在範圍外，RC-AS6（`:292`）留了「事先轉檔的路回來時」與「經路徑的依賴引用因為被引用的檔轉檔而解不到」。
- 經路徑的引用：loader 以 catalog 裡的路徑宣告依賴，store 以 `ContentPathIndex` 反查 id（`engine/modules/asset/include/engine/asset/LoadContext.hpp:24-41`，AS-13）。**索引建在執行期讀到的 catalog 上**。
- 原始位元組雜湊：store 對讀到的位元組算 SHA-256（`asset.zh-Hant.md` 第 4 節「原始位元組雜湊」，AS-7）。
- `shader_bundles`：C++ 照收不驗、原樣寫回（`engine/modules/asset/src/Catalog.cpp:19`、`:245-248`、`:389-391`）；突變 `as-shader-bundles-required`（`tests/common/asset/mutations.json:244-250`）守「可省」。

**組裝與建置**

- `build/assemble_runtime.py:2-7` 明寫「No asset creation, conversion or source-tree fallback occurs here」。流程：驗證全部來源（`:34-51`、`:62-63`，**先驗完才碰舊的 stage**）→ 刪 stage 裡不在清單的檔（`:77-85`）→ 位元組不同才複製（`:86-90`，`shutil.copy2`，不是原子替換）→ 寫部署的 `content.json`（`:91`）。
- `build/content_contract.py`：`validate_content`（`:66-91`）**要求** `shader_bundles` 是陣列（`:70-71`，和 C++ 的「可省」不一致，現況）；`catalog_files`（`:94-120`）回 catalog 列的檔集合，`:117-118` 不准項目落進 bundle 的輸出；`shader_files`（`:123-139`）讀 master 形狀的 `manifest.json`。
- `build/cmake/GyoContent.cmake`：`gyo_attach_content`（`:3-52`）在產品的 main 執行檔設定時被呼叫（`build/cmake/GyoGameProject.cmake:174-176`）；宣告了 bundle 就 `FATAL_ERROR`「this tree has no shader pipeline」（`:24-29`）；內容目標 `gyo_<product>--content` 每次建置都跑組裝（`:41-46`），`install(CODE …)` 再跑一次（`:51`）；測試與設計程式用 `gyo_stage_game_content`（`:55-68`）。
- **Plugin 在產品之後才設定**（`build/cmake/GyoBuild.cmake:111-123`），產品的 `gyo_attach_content` 跑時看不到 Plugin 登記的東西；`gyo_finalize_product_packages()`（`:123`）是 Plugin 之後的那一步。`gyo-build.json` 的 `shader_bundles` 來自全域屬性 `GYO_SHADER_BUNDLE_TARGETS`（`:124-128`、`:148`），CI 在它為真時檢查 macOS 的 Metal 工具（`.github/workflows/build-and-validate.yml:108-119`；守衛 `tests/common/ci/test_workflow_gates.py:356-365`）。
- 打包：`build/acceptance/common/package_contract.py:227-242` 從**部署的** `content.json` 與 catalog 推必要檔（不另立 CMake 清單），`:238-241` 讀 bundle 的 manifest。
- shader 工具：sdl_gpu 的主機工具（`plugins/sdl_gpu/shader_tool/CMakeLists.txt:1-43`、`plugins/sdl_gpu/src/adapters/sdl/ShaderTool.cpp:1-13`），ExternalProject 建、只給內建 shader 用（`plugins/sdl_gpu/CMakeLists.txt:5-66`、`:96-117`）。
- 今天的內容：`assets/object_fps_pvp/asset_catalog.json` 112 項（voxel_region／json 39、text／json 26、image／png 20、model／fbx 10、voxel_map／json 6、sound／wav 6、ui／json 4、font／ttf 1），全部原樣複製；兩個產品的 `shader_bundles` 都是 `[]`。

**現況外看到的（不在本批，交主會話）**：catalog 的範例集有兩份——C++ 用的 `tests/common/asset/contract/`（`asset.zh-Hant.md:83` 寫「C++、日後的工具與組裝管線都對同一組」）與 Python 用的 `tests/common/fixtures/asset_contract/cases.json`（54 案，`content_contract.py:3-5` 指的是這份）；兩份不是同一組，`shader_bundles` 的必填也不一致。

## 2. 別家（原始碼）

**Bevy `bevy_asset` 的 asset processor**

- 兩種模式：`Unprocessed` 直接讀 `assets/`；`Processed` 從來源讀、照 meta 處理、寫到處理過的 source（預設 `imported_assets/Default`），執行期讀處理過的那一份（`crates/bevy_asset/src/lib.rs:297-317`、`:351`；`crates/bevy_asset/src/server/mod.rs:1018`）。
- **處理過的檔放在另一個根、同一個相對路徑**：`processed_writer.write(path)`（`crates/bevy_asset/src/processor/mod.rs:1186`、沒有處理器時 `:1236`）；作者照舊以來源的路徑載入。
- 處理器：`Process` trait 讀來源位元組、寫出處理後的位元組，並回**輸出 loader 的 settings**（`crates/bevy_asset/src/processor/process.rs:26-49`）；常用的是 `LoadTransformAndSave`（`:51-66`）。每個副檔名可設預設處理器（`processor/mod.rs:782-797`）；沒有處理器的檔**原樣複製**（`:1232-1245`）。
- 要不要重做：雜湊＝blake3（meta 的位元組＋來源位元組）（`crates/bevy_asset/src/meta.rs:283-301`）；`full_hash` 再加上每個處理依賴的 `full_hash`（`:303-315`）；雜湊相同且依賴的 `full_hash` 沒變就 `SkippedNotChanged`（`processor/mod.rs:1126-1146`）。結果記在處理過那一份的 meta（`ProcessedInfo`，`meta.rs:90-110`）。
- 中途壞掉：write-ahead 的交易紀錄，沒完成的下次重做（`processor/mod.rs:94-96`、`:1163-1166`）。
- 熱重載：處理器監看來源（`AssetSourceEvent`，`processor/mod.rs:491-560`），重處理後執行期監看處理過的那一份（`lib.rs:306-313` 的說明：處理器＋`file_watcher` 一起開時「改來源 → 重處理 → 處理過的檔熱重載」）。

**Godot `editor/import` 與匯出**

- 作者以來源路徑（`res://a.png`）指資源；旁邊的 `.import`（版本控制）記 importer、參數與 `path`（處理過的檔）；處理過的檔在 `.godot/imported/<檔名>-<路徑的 md5>.<副檔名>`（`core/io/resource_importer.cpp:541-543`）。載入時經 `.import` 轉到處理過的檔，`path.<feature>` 依平台選 variant（`:44-110`）。
- 要不要重做：`.md5` 檔（不進版本控制）記來源與輸出的 md5（`editor/file_system/editor_file_system.cpp:3036-3041`）；來源 md5、輸出 md5、importer 版本、`.import` 本身任一不同就重匯入（`:582-750`，`importer_version` 在 `:646`）；先比修改時間省掉讀檔（`:562-580`）。
- 匯出：照 `.import` 把來源換成處理過的檔，`remap` 段只留這個平台的 feature（`editor/export/editor_export_platform.cpp:1549-1620`）；來源不進包。

**兩家共通**：作者與 loader 都只看見「來源的名字」；處理過的檔是建置（或編輯器）的產物，放在作者不直接碰的地方；以內容雜湊判斷要不要重做；沒有處理器的檔原樣用。

## 3. 前提表（誰要解決）

| 項 | 誰 | 理由 |
|---|---|---|
| catalog 的格式、`path` 的意思（來源）、部署的 catalog 怎麼寫 | **Engine**（asset 的 Data Contract，AS-12） | catalog 是 asset 擁有的契約；作者只用 id（`v8-arch-gyo2-asset-author-uses-id`） |
| 「來源→處理→部署」的流程：找處理器、判斷要不要重做、快取、原子寫出、改寫部署的 catalog | **Engine**（建置層，`build/`） | 作者接不到 Plugin 的主機工具（ExternalProject 裡）；P22「共通管線從已選 Plugin 的登記資料找到編譯工具」；同 Bevy 的 `AssetProcessor`、Godot 的 import 都在引擎 |
| 處理器的登記介面（CMake）與命令列契約 | **Engine**（建置層） | Tool 與 Engine 只經資料形式交接（AGENTS §1.7） |
| 處理器本身（HLSL→各平台的碼、日後 PNG→KTX2、模型轉檔） | **擁有那種格式的 Module／Plugin、或 Tool** | 外部組件只在 adapter（AGENTS §1.4）；shader 用 DXC／SDL_shadercross，只能在 `sdl_gpu`（SDL-1）；Engine 不承擔工具職能 |
| 處理後的檔的格式與它的 loader（例：`ShaderData`、`ShaderLoader`） | **擁有型別的 Module**（shader 是 render，B2 的 RD-17） | AS-2：核心不認得格式 |
| 每個 id 的處理參數（例：shader 的 `use`、`variants`） | **作者或登記工具**（寫在 catalog 項目的 `settings`） | 遊戲的資料；登記由工具接手（使用者原話） |
| catalog 一個一個登記 | **作者或登記工具** | 使用者選 A：不改成批量 |
| 遊戲的 shader 放 `assets/<遊戲>/`（例 `assets/object_fps_pvp/shaders/hurt_tint.hlsl`） | **作者**（規範） | 使用者原話；Engine 的基礎 shader 照舊在 Engine 與 Plugin（P22 (a)） |
| 熱重載時誰監看什麼 | B3（render-hot-reload）定；本卡只保證它需要的兩件（第 4.8 節） | 範圍 |

## 4. 設計

### 4.1 例子

PvP 要一個受傷時畫面泛紅的全畫面 shader。作者（或日後的登記工具）把 `hurt_tint.hlsl` 放在 `assets/object_fps_pvp/shaders/`，在 `asset_catalog.json` 加一項：

```json
{"id": "object_fps_pvp.shader.hurt_tint", "type": "shader", "path": "shaders/hurt_tint.hlsl",
 "settings": {"use": "fullscreen", "variants": ["encoded", "linear"]}}
```

`format` 省略，取副檔名 `hlsl`。建置時，組裝看到（`shader`、`hlsl`）有 `sdl_gpu` 登記的處理器，就把這個檔交給它；處理器寫出 `ShaderData` 的位元組（格式是 B2 的）與輸出 loader 的 settings。部署的 `asset_catalog.json` 裡同一個 id 寫成 `{"id": …, "type": "shader", "path": "shaders/hurt_tint.hlsl", "format": "shader", "settings": <處理器給的>}`，`bin/assets/object_fps_pvp/shaders/hurt_tint.hlsl` 裡是處理過的位元組。遊戲照舊 `Load<ShaderData>(AssetId("object_fps_pvp.shader.hurt_tint"))`，store 以（`shader`、`shader`）選 B2 的 `ShaderLoader`。改了 HLSL（或它 include 的 `Mesh3D.hlsli`）再建置，只有這一項重做；沒改的不重做。一個不帶 `sdl_gpu` 的產品若也列了這一項，組裝失敗、說明它沒有 shader 的處理器（P5，Q-AP-4）；內容只掛在遊戲的 main 執行檔（`GyoGameProject.cmake:172-176`），今天的 Match 不在這條路上。

（部署的檔放在哪裡是 Q-AP-2；上例照建議 A。）

### 4.2 catalog 的契約（AS-12 改寫）

- **來源 catalog**（作者或工具寫、在 `assets/<產品>/`）：格式、Version、(A) 組規則**全部不變**（version 照舊 1）。改的只有意思：`path` 是**來源檔**在內容來源目錄下的相對路徑；`format` 是**來源的格式**；`settings` 是這個 id 的設定（處理器與 loader 都讀得到）。
- **部署的 catalog**（組裝寫、在 stage 的 `bin/assets/<產品>/`）：同一個格式、同一組 (A) 規則，執行期的 C++ 不改。處理過的項目：`format` 換成處理器的輸出格式、`settings` 換成處理器給的輸出 settings（沒給就省略），`path` 依 Q-AP-2；沒處理的項目原樣。`content.json` 原樣寫回（處理不改 catalog 的列表）。
- 執行期讀的永遠是部署的 catalog（現況就是：stage 沒有來源目錄的退路，`assemble_runtime.py:2-7`）。所以 C++ 的 AS-12「執行期讀，不需要 build 的產物」改讀成：**沒有處理的內容**照舊不需要 build 的產物（手寫的 catalog＋原檔直接能跑）；**有處理的項目**要組裝跑過。
- 新的 (A) 規則：無。新的組裝規則（只在組裝查，不進 C++）：第 4.5 節的 P1～P4。
- 寫回：處理前後 id、`type` 不變、項目順序不變（AS-6：順序不出現在對外的值裡，但 diff 好讀）；未知欄位照留（`PreservedMember` 的精神）。

### 4.3 處理器的登記（建置層）

- `gyo_register_content_processor(NAME <名> VERSION <整數> TYPE <type> FROM <來源 format> TO <輸出 format> COMMAND <程式> [參數…] [DEPENDS <target 或檔>…])`，新放在 `build/cmake/GyoContent.cmake`。`DEPENDS` 收 target 或檔：sdl_gpu 的 shader 工具平常是 ExternalProject `gyo_shader_host_tools`（`plugins/sdl_gpu/CMakeLists.txt:57-66`），交叉編譯時是外給的 `GYO_SHADER_TOOL_EXECUTABLE`（`:15-20`）；內容目標排在它們之後。平台格式（`--formats`）、Metal 的 `--xcrun`、`--deployment-target`、`--work` 由登記的單位寫在 `COMMAND` 的固定參數裡（B2 卡 2026-11-30 的要求 1）。由**擁有那種格式的 Module 或 Plugin** 在自己的 CMakeLists 呼叫（shader 是 `sdl_gpu`，B2 做）。只有被選、被設定的單位會呼叫，所以「已選 Plugin 的登記資料」就是它（SDL-2）。登記時記下呼叫它的單位。
- 同一（`TYPE`、`FROM`）登記兩次 → configure 失敗（名字、兩個登記者）。照 asset 的 (B) 規則 1 `FormatTaken`。
- **一定要處理的格式**：`gyo_require_content_processor(TYPE <type> FROM <format>)`，由**擁有型別的 Module** 呼叫，表示「這個型別的這種來源格式，執行期沒有 loader，原樣部署沒有用」。shader 是 render 呼叫（TYPE `shader` FROM `hlsl`；B2 做）。貼圖不呼叫：沒經工具的 PNG 照樣能讀（渲染總宣告第 4.5 節的工具列）。它寫進處理器表的 `required`，給組裝的 P5（第 4.5 節）。〔B2 卡的要求 2：帶 `type: shader` 的項、產品卻沒有 shader 處理器時，不可把 HLSL 原樣部署〕
- **內容目標延到 Plugin 設定之後才建**：`gyo_attach_content` 只記下產品；新的 `gyo_finalize_content()` 在 `GyoBuild.cmake` 緊接 `gyo_finalize_product_packages()`（`:123`）呼叫，對每個產品：取這個產品帶的單位（`gyo_product_units` 記的）登記的處理器，寫一份處理器表 `${CMAKE_BINARY_DIR}/content/<產品>/processors.json`（第 4.4 節的格式），內容目標加 `--processors <那份>`、`--cache <目錄>` 與處理器的 `DEPENDS`；`gyo_stage_game_content` 與 `install(CODE …)` 用同一組參數。
- `gyo-build.json` 加 `content_processors`（每個產品用得到的處理器名，給 CI 判斷要不要先查主機工具，第 6 節）。

### 4.4 處理器的命令列契約（Tool↔Engine 的資料契約，version 1）

處理器表（建置層寫、組裝讀）：

```json
{"version": 1, "processors": [{"name": "sdl_gpu.shader", "version": 1, "type": "shader", "from": "hlsl", "to": "shader",
  "command": ["/abs/gyo_sdl_gpu_shader_tool", "--process", "--formats", "spirv"]}],
 "required": [{"type": "shader", "from": "hlsl"}]}
```

組裝對每個要處理的項目跑一次：

```text
<command…> --input <來源檔的絕對路徑> --settings <JSON 檔> --output <輸出檔> --output-settings <JSON 檔> --inputs <JSON 檔>
```

- `--settings`：catalog 項目的 `settings`（沒寫就是 `{}`）。
- 回 0：`--output` 寫好處理後的位元組；`--output-settings` 可寫可不寫（寫的話是 JSON 物件，成為部署項目的 `settings`；Bevy 的 `Process::process` 回 `OutputLoader::Settings`）。**部署項目的 `settings` 只來自 `--output-settings`；來源項目的 `settings`（處理設定，例 shader 的 `use`、`variants`）不帶到部署的 catalog**——沒寫 `--output-settings` 時部署項目沒有 `settings`，輸出格式的 loader 不會看到處理設定（B2 卡的要求 3：`ShaderLoader` 沒有 settings）；`--inputs` 寫 `{"version": 1, "files": ["<絕對路徑>", …]}`，列**來源檔以外**讀過的檔（shader 的 include；Bevy 的 process dependency、make 的 depfile）。
- 回非 0：組裝失敗，訊息帶 id、來源路徑、處理器名，接著**原樣**印出處理器的 stdout 與 stderr（DXC 的錯誤是作者唯一的線索；B2 卡的要求 4）；快取與 stage 都不寫（同 shader 工具今天的「回 1、不寫輸出」）。
- 三個輸出路徑都在組裝給的暫存目錄裡；處理器不寫別處、不讀網路（只靠審查，不加守衛）。
- 這份契約與處理器表的 version 歸 asset（`asset.zh-Hant.md` 新的一節），處理器照它寫。

### 4.5 組裝的流程（`assemble_runtime.py`）

照現況的「先全部驗完、成功才碰 stage」（`:62-63`；`test_content_lifecycle.py:89-113` 守）：

1. 讀來源 `content.json` 與 catalog，照現有規則驗（`validate_content`、`catalog_files`）。
2. 對每一項決定動作：（`type`、有效 format）在處理器表裡 → **處理**；在 `required` 裡但沒有處理器 → P5；都不在 → **原樣複製**（Bevy `processor/mod.rs:1232-1245`；也是今天所有項目的行為）。
3. 組裝規則（新，`content_contract.py`，處理器表只在組裝時有）：
   - **P1**：同一個來源檔被兩個以上的 id 指、而且其中有要處理的，它們的 `type`、`format`、`settings` 必須相同（相同就只處理一次、共用輸出）；不同 → 失敗，訊息列出那幾個 id。〔Q-AP-2 選 A 時才需要；Bevy 也是一個路徑一份處理結果〕
   - **P2**：部署的路徑不能和別的項目、`content.json`、catalog 檔撞（今天 `catalog_files` 的那幾條延伸）。
   - **P3**：處理器的 `--inputs` 每一筆必須存在、是一般檔（記指紋要讀它）。
   - **P4**：處理器回 0 卻沒寫 `--output`、或 `--output-settings` 不是 JSON 物件 → 失敗。
   - **P5**：項目的（`type`、有效 format）在處理器表的 `required` 裡、這個產品卻沒有它的處理器 → 失敗，訊息帶產品名、id 與「這個產品帶的單位沒有登記 <type>／<format> 的處理器」。照 Q-AP-4。
4. 要處理的每一項：算指紋（第 4.6 節），快取命中就用快取，否則在暫存目錄跑處理器、成功後原子移入快取。**全部都成功**才進下一步；任何一項失敗，舊的 stage 不動。
5. 寫 stage：刪掉不在清單的檔（現況）；每個檔位元組不同才換，**換的方式改成「寫到同目錄的暫存檔再 `os.replace`」**（現況 `shutil.copy2` 不是原子的；B3 的監看會讀到寫一半的檔）。最後寫部署的 catalog 與 `content.json`（同樣原子替換）。
6. 來源檔不進 stage：處理過的項目只部署處理後的檔；來源目錄裡 catalog 沒列的檔照舊不部署（`test_assemble_runtime.py:30-37`）。

不做並行（今天只有 B2 的幾個 shader；沒觀測到壓力不擴大，RC-AP3）。

### 4.6 快取與指紋（要不要重做）

- 快取在建置目錄：`${CMAKE_BINARY_DIR}/content/<產品>/cache/`。不在來源樹、不進 git、不部署（`no-home-dir-evidence` 的精神：建置的產物在建置目錄）。
- 每個處理結果一筆：處理後的檔、輸出 settings、一份紀錄 `record.json`（指紋與 `--inputs` 的每個檔的 SHA-256）。
- **指紋**＝SHA-256（處理器表那一列的 `name`、`version`、`command`（含平台格式等參數）＋處理器執行檔的 SHA-256＋項目的 `type`、`format`、正規化後的 `settings`＋來源位元組）。命中的條件：指紋相同**而且**紀錄裡每個 `--inputs` 檔的 SHA-256 都和現在相同。照 Bevy（`meta.rs:283-315`：meta＋來源位元組，加依賴的雜湊）與 Godot（`editor_file_system.cpp:582-750`：來源 md5＋importer 版本＋參數）。
  - **處理器執行檔的雜湊**是 Bevy、Godot 都沒有的（兩家靠處理器自己的版本號）。理由：shader 工具由 ExternalProject 重建，DXC 換版本時處理器的 `version` 不一定有人記得加；多一次雜湊的代價是工具重建後全部重做一次。（卡片判，第 12 節第 2 項）
  - 不用修改時間（Godot 的 `:562-580` 是省讀檔的捷徑）：來源檔小、雜湊便宜；CI 的 checkout 會改時間。
- 快取壞掉（紀錄讀不了、檔不在）＝沒命中，重做；不報錯。
- 快取不清理（換 id、刪項目留下的舊結果）：建置目錄可以整個刪；RC-AP4。

### 4.7 部署的檔放在哪裡（Q-AP-2）

建議 A：**同一個相對路徑**（Bevy）。`bin/assets/<產品>/shaders/hurt_tint.hlsl` 裡是處理過的位元組，部署項目的 `path` 不變、`format` 改寫。好處：

- `path` 在來源與部署都指同一個名字——經路徑的引用（AS-13 的 `ReferencePath`）與路徑索引不必改：模型以 `textures/a.png` 引用貼圖，貼圖日後轉成 KTX2（F1）也照樣解得到。**RC-AS6 的後一半在這裡解掉。**
- 熱重載（B3）監看部署的檔時，路徑和 id 的對應和來源一樣。
- 代價：stage 裡副檔名和內容不符（`.hlsl` 裡是二進位）；所以部署項目一定寫 `format`。另需 P1（同一個來源檔、不同 settings 的兩個 id 不能並存）。

### 4.8 和 B3 熱重載的關係

- **執行期監看的是部署的（處理過的）檔**；**來源由建置命令重處理**（`cmake --build … --target gyo_<產品>--content`，或日後的監看工具重跑組裝）。和 Bevy 的分工相同（處理器看來源、執行期看處理過的，`lib.rs:306-313`）；不同的是 gyo2 的處理器不在遊戲行程裡（渲染總宣告第 4.6 節：「遊戲行程不呼叫編譯器……塞進遊戲行程會讓 Product 依賴 DXC」）。
- 本卡給 B3 的兩個保證：(1) stage 的每個檔都是原子替換（第 4.5 節第 5 步），監看不會讀到寫一半的檔；(2) 一個 id 的部署路徑在重處理之間不變（Q-AP-2 的 A、B 都成立）。
- **給 B3 的接點**（B2 卡轉達 B3 要的「來源檔 → id → 部署的檔」與重新處理的入口）：來源 catalog 給「來源路徑 → id」，部署的 catalog 給「id → 部署的檔」，兩份都是 asset 的 Data Contract、B3 照讀；重新處理的入口是內容目標（`gyo_<產品>--content`），組裝的參數 configure 時已寫進建置目錄（`content/<產品>/processors.json`＋內容目標的命令），B3 或監看工具照它重跑，不另立入口。B3 要「只重做一項」的入口時是 RC-AP6。
- 不在本卡：檔案監看、`Modified`、「來源一改就自動重處理」的常駐工具（B3，或交主會話另開工具卡）。

### 4.9 開發與發版

| | 開發（本機） | 發版（CI、打包） |
|---|---|---|
| 誰跑處理 | 每次建置的內容目標；快取命中就不跑處理器 | CI 的全新建置：全部處理一次；`install` 再跑組裝時快取全中 |
| 處理器 | 建置樹裡的主機工具 | 同左（CI 已經快取 shader 主機工具，`test_workflow_gates.py:366-380`） |
| stage 的內容 | 處理過的檔＋部署的 catalog | 同左；打包從 stage 取，必要檔照**部署的** catalog 推（`package_contract.py:227-242`，邏輯不變） |
| 來源、快取、處理器表 | 不進 stage | 不進包 |
| 熱重載 | B3（開發用） | 關（B3 定） |

平台：處理結果依平台（shader 的 SPIR-V／DXIL／metallib）。所以 AS-7 的原始位元組雜湊對處理過的項目是**處理後**的位元組，跨平台不相等（今天只有 shader；Match 不載 shader，網路比內容身分時不受影響）。寫進 asset 頁第 9 節的限界；RC-AP2。

### 4.10 和 B2 的邊界（B2 卡 2026-11-30 同意，第 13 節）

- **本卡**：第 4.2～4.9 節；`processors.json` 與命令列契約；一個**測試用處理器**（Python 腳本，`tests/common/assembly/fixtures/`），把機制從頭跑到尾，不碰 shader。
- **B2**：`ShaderData` 的位元組格式與 `ShaderLoader`（type `shader`、format `shader`）；shader 工具的處理模式（一個 HLSL → 一個 `.shader`，照 `settings` 的 `use`、`variants`，寫 `--inputs` 列 include）；在 `plugins/sdl_gpu/CMakeLists.txt` 呼叫 `gyo_register_content_processor`、在 render 的 CMakeLists 呼叫 `gyo_require_content_processor(TYPE shader FROM hlsl)`。B2 的測試直接讀處理器的輸出檔，不依賴部署路徑。B2 原宣告的「bundle 描述檔」改成 catalog 項目的 `settings`。
- 轉換器歸誰：Q-AP-1。

### 4.11 和別家的不同、理由與膠水

| 別家 | gyo2 | 理由 | 膠水 |
|---|---|---|---|
| Bevy：處理在 app 行程或編輯器裡跑（`AssetProcessor` 是 Resource） | 處理在建置層的組裝裡跑 | 處理器是主機工具，遊戲行程不依賴它（渲染總宣告 4.6） | 處理器表＋命令列契約 |
| Bevy：每個路徑一份 `.meta`（處理器與設定） | 處理參數寫在 catalog 項目的 `settings`，處理器以（`type`、`format`）選 | catalog 已經是 id→（type、path、format、settings），不另立旁檔（`v8-arch-gyo2-asset-catalog-compare-prior`）；Bevy 的「副檔名的預設處理器」（`processor/mod.rs:782-797`）就是這條 | 無 |
| Bevy：處理過的放另一個根 | 處理過的放 stage（本來就和來源分開） | stage 已是「部署的根」 | 無 |
| Bevy：write-ahead 交易紀錄 | 暫存目錄＋原子移入快取；全部成功才寫 stage | 組裝是一次性的批次，不是常駐；中途壞掉下次指紋不中就重做 | 無 |
| Godot：`.import` 旁檔進版本控制、處理過的檔名帶路徑 md5 | 來源 catalog 進版本控制；部署同一路徑（Q-AP-2 A） | 同上 | 無 |
| Bevy、Godot：處理器版本號 | 版本號＋處理器執行檔的雜湊 | 第 4.6 節 | 一次雜湊 |

## 5. 判定（合併前）

- **P-1**（cpu，`build.content` 的 Python 測試，`tests/common/assembly/`）：測試處理器處理一項，部署的項目 `format`、`settings` 改寫、`path` 照 Q-AP-2、stage 裡是處理後的位元組、來源不在 stage；沒有處理器的項目原樣複製（既有案照過）。
- **P-2**（同上）：指紋——第二次組裝不跑處理器（處理器每跑一次寫一筆計數檔）；改來源一個位元組、改 `settings`、改 `--inputs` 列的檔、改處理器表的 `version` 或 `command`、換處理器執行檔，各重做一次、只重做那一項。
- **P-3**（同上）：失敗——處理器回非 0：組裝失敗、訊息帶 id 與處理器輸出、**舊的 stage 位元組不變**；P1～P4 各一案。
- **P-4**（同上）：原子替換——替換時 stage 裡同名檔不會出現截斷的內容（以替換函式的單元測試判：替換用 `os.replace`、暫存檔在同目錄）。
- **P-5**（cpu，`tests/common/cmake/` 的 configure 測試）：Plugin 登記的處理器只給帶它的產品；同一（type、from）登記兩次 configure 失敗；拿掉 Plugin（SDL-2 的檢查）時它的處理器也不在；`gyo-build.json` 有 `content_processors`。
- **P-6**（cpu，`test_content_lifecycle.py` 的真建置）：一個帶測試處理器的樣本產品，`cmake --build`、`cmake --install`、preview 三處的 stage 都是處理過的內容；改來源後再建置只有那一項變。
- **P-7**（cpu，`tests/common/ci/`）：`package_contract` 從部署的 catalog 推出處理後的檔是必要檔、來源檔不在必要檔裡。
- **M**：既有測試照過：`build.*`、`cmake.*`、`ci.*`（Python）、`asset.*`、`world_asset.*`（C++ 不改，照跑）；第 7 節的突變全部 killed。

在哪跑：Linux 主機 192.168.3.20（`~/Workspace/asset-processing`，從 GitHub fetch 本分支；SSH 只用 `-i ~/.ssh/id_ed25519_karasu_yomi -o IdentitiesOnly=yes`，不改主機設定）。每次執行加逾時（Python，逾時殺整個行程群組）。證據放主 checkout 的 `build/evidence/v8-arch-gyo2-asset-processing/`。本批不碰 GPU，不跑 Lavapipe。

## 6. 改判定的檢證

| 判定 | 守的性質 | 放寬面 | 收緊面 | 另有判定守著 | 證據 |
|---|---|---|---|---|---|
| `assemble_runtime.py:2-7` 的「No … conversion」（只是說明，沒有測試守；守的測試是 `test_assemble_runtime.py:30-37` `test_catalog_driven_copy_and_updates_do_not_require_compilation`） | 組裝不悄悄產生內容；沒有處理器時照樣能組 | 有登記的處理器時會轉檔 | 處理只經登記的處理器、全部成功才寫 stage | 原案照過（沒有處理器的樣本）；P-1、P-3 | 原案期待值不動 |
| AS-12「執行期讀，不需要 build 的產物」（`asset.zh-Hant.md:276`；守衛是 catalog 的 C++ 案，不改） | 手寫 catalog＋原檔能直接跑 | 有處理的項目要組裝跑過 | 無 | 沒有處理器的內容照舊（M 的 `asset.*`、P-1 的原樣複製案） | C++ 的 catalog 案不改 |
| 現況的 `shutil.copy2`（`assemble_runtime.py:89-90`；沒有測試守原子性） | 位元組相同不重寫 | 無 | 改成原子替換 | P-4 | — |
| CI 的 Metal 檢查條件 `has_shader_bundles`（`.github/workflows/build-and-validate.yml:108-119`；`test_workflow_gates.py:356-365`）——**Q-AP-3 選 A 時才改** | macOS 上要編 Metal 時先確認工具在 | 無 | 條件改成「有 shader 主機工具」（`has_shader_tools`）。B2 卡提的是「有 shader 處理器被用到」；卡片判改看 `has_shader_tools`，因為內建 shader 一被嵌入就要 Metal（`plugins/sdl_gpu/CMakeLists.txt:96-117`），它包含處理器那一種，現況其實漏查 | 同一個測試改看新欄位 | diff 只在欄位名 |
| `GyoContent.cmake:24-29` 的「宣告了 bundle 就 configure 失敗」（沒有測試守，只有這行）——**Q-AP-3 選 A 時才改** | 宣告了卻建不出來的 bundle 不會被悄悄略過 | 拿掉（bundle 這個概念不在了） | 無 | 遊戲 shader 改走處理：沒有處理器時 P5 失敗 | — |
| `content_contract.py:66-91`（`shader_bundles` 必填與 bundle 的驗證）、`:117-118`（catalog 的項不能落進 bundle 的輸出）、`:123-139`（manifest 讀法）；守的測試 `test_assemble_runtime.py:52-64,70-72,87-96`、`test_content_contract.py:43-50`、`test_package_checks.py:150-175`——**Q-AP-3 選 A 時才改** | bundle 的輸出不被 catalog 蓋掉；只部署宣告的檔；打包的必要檔照部署的資料推 | 拿掉 bundle（沒有使用者） | Python 的 `content.json` 改成 `{version, catalogs}`，`shader_bundles` 出現時照 C++ 的「不認得的頂層鍵」保留、不讀（和 C++ 一致，原本 Python 必填、C++ 可省） | 處理後的檔：P2（部署路徑不撞）、P-7（必要檔）；「只部署宣告的檔」由原案 `test_assemble_runtime.py:30-37` 守 | 刪的案逐一列在 dev_log |
| asset 的 C++ 認得 `shader_bundles`（`Catalog.cpp:19` 的 `kManifestKeys`、`:245-248`、`:376-391`；突變 `as-shader-bundles-required`，`tests/common/asset/mutations.json:244-250`）——**Q-AP-3 選 A 時才改** | 「可省」：沒有 `shader_bundles` 的 `content.json` 讀得了 | 無 | 拿掉這個已知鍵：舊檔的 `shader_bundles` 變成「不認得的頂層鍵，照收不讀、原樣寫回」（`Catalog.hpp:24-27`） | 「不認得的頂層鍵照留」的既有案（`valid/unknown-members-kept`、突變 `as-unknown-dropped`、`as-unknown-refused`）；master 的原檔照過（`valid/master-object-fps-pvp`） | 突變 `as-shader-bundles-required` 刪除（守的性質不在了），記 dev_log |

沒有其他既有判定被放寬或刪掉。

## 7. 測試與突變

- 測試：`tests/common/assembly/test_asset_processing.py`（新，P-1～P-4；測試處理器 `tests/common/assembly/fixtures/upper_processor.py`：輸出＝來源轉大寫、`--output-settings` 寫 `{"from": <settings>}`、讀一個 include 檔列進 `--inputs`、每跑一次在計數檔加一行）；`tests/common/cmake/ContentProcessorTests.cmake`（新，P-5）；`test_content_lifecycle.py` 加一案（P-6）；`tests/common/ci/test_package_checks.py` 加一案（P-7）。
- 突變：新 `tests/common/assembly/mutations.json`（現在沒有組裝的突變清單；照 `run_mutations` 的格式）。改的條文：新 AS-14、AS-12（補）、新 AP-B（建置層的登記），共 3 條，**門檻 16**（下一段的 15 個加 P5 那一個）。預定的 15 個（每個寫出別的抓不到的錯）：
  - 指紋：不含 `settings`、不含處理器執行檔、不含 `command`、不看 `--inputs`、`--inputs` 只比路徑不比雜湊；
  - 流程：處理器失敗仍寫 stage、處理前就刪 stage、沒有處理器的項目被丟掉（不複製）、部署項目不改 `format`、不換 `settings`、來源檔仍進 stage；
  - 規則：P1 不查（不同 settings 的兩個 id 並存）、P4 不查；
  - 原子：直接寫目的檔；
  - 登記：同一（type、from）第二次蓋掉第一次。
  超過 16 時先停下報數量與理由。
- 既有突變（D184）：find 落在本批改的行的全部重跑；Q-AP-3 選 A 時刪 `as-shader-bundles-required`（第 6 節），並重跑 `as-unknown-dropped`、`as-unknown-refused`（find 在 `Catalog.cpp` 改的那幾行附近）；結果記 dev_log。
- 突變預定加一個：P5 不查（`required` 的格式沒有處理器仍原樣複製）。門檻因此 16。

## 8. Design Invariants 與 Replacement Criteria

- **AS-12（補）**：catalog 的 `path` 是**來源**的內容路徑，`format` 是來源的格式。組裝照部署的 catalog 寫出執行期讀的內容：沒有處理器的項目原樣；有處理器的項目換成處理後的位元組、`format` 與 `settings` 換成處理器給的，`path` 照 Q-AP-2。執行期只讀部署的 catalog；沒有處理的內容照舊不需要 build 的產物。守衛：P-1、P-6、P-7；catalog 的 C++ 案。
- **AS-14（新）資產處理**：組裝以（`type`、來源 format）找這個產品帶的單位登記的處理器，經 version 1 的命令列契約處理；指紋＝處理器（名、版本、命令、執行檔雜湊）＋項目（type、format、settings）＋來源位元組，命中另要每個 `--inputs` 檔不變；全部成功才寫 stage，stage 的每個檔原子替換；處理器失敗是建置失敗、訊息帶 id。守衛：P-2～P-4；突變 `tests/common/assembly/mutations.json`。
- **AP-B（新，建置層；寫在 asset 頁的新節）**：處理器由擁有格式的單位以 `gyo_register_content_processor` 登記；只有被選的單位登記得到；同一（type、from）只能一個；內容目標在 Plugin 設定之後建；擁有型別的 Module 以 `gyo_require_content_processor` 宣告「一定要處理」的格式，產品沒有它的處理器時組裝失敗（P5）。守衛：P-5、P-3 的 P5 案。
- **RC-AP1**：處理要看別的 asset 的**處理結果**（例：材質要等 shader 處理完才能驗參數；Bevy 的 process dependency 是這個）→ 處理器的 `--inputs` 擴成 id、照依賴排順序。
- **RC-AP2**：發版要跨平台共用同一份內容（一個 zip 給三個平台），或網路要比**處理過**的內容身分 → 部署帶多平台的結果（Godot 的 `path.<feature>`）或雜湊改讀來源（RC-B2-4 同類）。
- **RC-AP3**：組裝的時間超出預算（貼圖壓縮進來後最可能）→ 並行處理、或處理器一次吃多個項目。
- **RC-AP4**：快取的大小成問題 → 加清理（照 id 刪沒用到的）。
- **RC-AP5**：作者要對某一項**不處理**（例：UI 的 PNG 不壓縮）→ `settings` 加處理器自己讀的開關，或 catalog 加 `process` 欄位（升不升版到時判）。
- **RC-AP6**：開發時要「改來源就自動重處理」→ 常駐的監看工具（Bevy 處理器的 watch），屬 B3 或工具卡。
- RC-AS6（事先轉檔）：前一半（API、Handle、id 不改）由 AS-12（補）達成；後一半（經路徑的引用）在 Q-AP-2 選 A 時解。asset 頁的 RC-AS6 改寫成「已解，見 AS-14」或留下沒解的那一半。

## 9. 停止條件

- 實作需要改 asset、world_asset 的 C++（`Catalog`、store、`ContentPathIndex`）、Kernel、render、sdl_gpu 的程式 → 停下回報（本卡只動 `build/`、`tests/common/{assembly,cmake,ci}/`、`.github/workflows/` 的條件、文件；例外只有 Q-AP-3 選 A 時拿掉 `Catalog.cpp` 的 `shader_bundles` 已知鍵那幾行與它的突變）。
- 既有的組裝、打包、生命週期測試的期待值必須改才能過（第 6 節的表以外）→ 停下，寫五點交使用者。
- B2 卡不同意第 4.10 節的邊界、或 B2 改寫後的宣告和命令列契約不相容 → 停下交主會話。
- 核准或實作時要改第 4.3 節（登記）或第 4.4 節（命令列契約）→ 先通知 B2 卡（B2 的停止條件以這兩節為準：它照 head `26aeed73` 寫，#394 `b2ec3405`）。
- 突變超過 16 個 → 停下報數量與理由。
- 時間：估 15～21 h（建置層登記＋延後建目標 4～6、組裝與快取 5～7、測試與突變 4～6、文件 2）。單一問題超過 2 小時、或超過 30 h → 停下回報（`time-box-and-decision-gate`）。

## 10. 文件（同一個 PR）

- `asset.zh-Hant.md`：第 3 節（`path` 的意思、部署的 catalog）、新一節「處理」（處理器表、命令列契約 version 1、指紋、部署位置）、AS-12（補）、AS-14、AP-B、RC-AP1～6、RC-AS6 的改寫、第 9 節的限界（處理後的雜湊依平台）。
- `docs/object_fps_pvp/assets.zh-Hant.md`：遊戲的 shader 放 `assets/<遊戲>/shaders/`（規範一行；不改這個產品的內容）。
- dev_log `docs/dev_logs/2026_11_30_gyo2_asset_processing.zh-Hant.md`（每批完成時同一變更提交）。
- HANDOFF 由主會話記。

## 11. 不做

- `ShaderData` 的格式、`ShaderLoader`、shader 工具的處理模式、`sdl_gpu` 的登記呼叫（B2；Q-AP-1 選 A 時）。
- 貼圖壓縮（F1）、模型轉檔的處理器：只保證同一套機制接得上（P-1 的測試處理器不認得格式）。
- 熱重載的監看與 `Modified`（B3）；常駐的「改來源就重處理」工具（RC-AP6）。
- 並行處理（RC-AP3）、快取清理（RC-AP4）、單項不處理的開關（RC-AP5）。
- 批量登記、從資料夾推 id（使用者選了一個一個加）；登記工具本身（「後面會有工具接手」）。
- C++ 的 asset 除了 Q-AP-3 選 A 時拿掉 `shader_bundles` 已知鍵，其餘不改。
- 兩份 catalog 範例集合成一份（第 1 節末，交主會話）。
- 改 `assets/object_fps_pvp/` 的內容（PvP 的第一個遊戲 shader 由 B2 之後的 PvP 卡加）。

## 12. 要使用者決定的選項

只列推翻舊決定、和別家不同、或總宣告字面要改的；其餘是卡片判（下面列，可推翻）。

**使用者的決定（2026-11-30，在本卡）**：原話「照建議」。Q-AP-1～Q-AP-4 全部選 A（轉換器歸 B2；部署在同一個相對路徑；本卡拿掉 `shader_bundles`，C++ 的已知鍵一起拿掉；產品缺「一定要處理」格式的處理器時組裝失敗）。卡片判 1～8 照寫。這是選項的決定；是不是動工前核准，以使用者另外的明確說法為準。

**Q-AP-1 轉換器（HLSL→各平台的 shader 二進位）歸哪一批**（主會話的 brief 寫「這一批只要把機制做通，加上 B2 用得到的那一種轉換」；HANDOFF `-asset-processing-card` 的範圍只寫兩件）

- **A（建議；B2 卡也建議 A）**：本卡做機制＋測試用處理器；**轉換器歸 B2**（`sdl_gpu` 的 shader 工具加處理模式、呼叫本卡的登記函式；輸出格式 `ShaderData` 是 render 的 RD-17）。理由：轉換要用 DXC、SDL_shadercross，只能在 `sdl_gpu` 的 adapter（AGENTS §1.4、SDL-1）；輸出的位元組格式和 `ShaderLoader` 是同一件事，拆在兩批就要先在本卡定 B2 的格式。代價：本卡合併時沒有真正的使用者，第一個真的處理器在 B2。
- **B**：本卡連轉換器一起做（工具的處理模式＋`ShaderData` 的位元組格式），B2 只做 loader 以後的事。代價：本卡要定 RD-17（B2 第 18.3 節第 3、4 點整段搬過來），碰 `sdl_gpu` 與 render，範圍變大、和 B2 的宣告重疊。
- **C**：本卡做機制，轉換器另開一張卡（在 B2 之前）。代價：多一張卡、多一次合併；格式仍要和 B2 對齊。

**Q-AP-2 處理過的檔部署在哪裡**

- **A（建議）**：**同一個相對路徑**（Bevy，第 4.7 節）。`path` 在來源與部署都一樣，經路徑的引用與 B3 的監看不必換算；RC-AS6 的後一半解掉。代價：stage 裡 `.hlsl` 檔是二進位；同一個來源檔被兩個 id 以不同 `settings` 指時是組裝錯誤（P1）。
- **B**：**以 id 命名、放保留目錄**（例 `processed/object_fps_pvp.shader.hurt_tint.shader`）。同一個來源可以用不同 settings 處理多次。代價：部署的 `path` 和來源不同，經路徑的引用要另外換算（RC-AS6 的後一半留著）；作者不能在內容裡用 `processed/` 這個資料夾。
- **C**：**來源路徑＋輸出副檔名**（Godot 那種，例 `shaders/hurt_tint.hlsl.shader`）。看得出是處理過的。代價：同 B 的換算；仍需 P1。

**Q-AP-3 `content.json` 的 `shader_bundles` 要不要在本卡拿掉**（Q-B2-2 選 C 之後它沒有使用者：內建 shader 嵌在 Plugin〔P22 (a)〕，遊戲 shader 走 catalog；B2 卡 2026-11-30 確認改寫後不需要它，同意由本卡拿掉）

- **A（建議）**：**拿掉**。Python 的必填、組裝的 `--shader`、打包讀 bundle manifest、`GyoContent.cmake:24-29` 的 FATAL_ERROR、`GYO_SHADER_BUNDLE_TARGETS` 與 `gyo-build.json` 的 `shader_bundles` 一起拿掉；CI 的 Metal 檢查改看 `has_shader_tools`（第 6 節）。理由：留著就是遊戲 shader 有兩條路（`no-shit-mountain`）；處理機制本來就要碰同一批檔。C++ 也拿掉 `Catalog.cpp` 的這個已知鍵（舊檔的這個鍵變成「不認得的頂層鍵，照收不讀」），刪突變 `as-shader-bundles-required`（第 6 節）。代價：範圍多 6 個檔的刪除與對應的測試、asset 的 C++ 動幾行。
- **B**：留著，交主會話另排。本卡不碰它；`content_contract.py` 的「必填」照舊。代價：一段時間內有兩條路；之後還要再開一次同一批檔。

**Q-AP-4 產品沒有某個「一定要處理」格式的處理器時**（B2 卡的要求 2：shader 不可原樣部署）

- **A（建議）**：**組裝失敗**（建置失敗），訊息帶產品名、id、缺的處理器（P5）。B2 卡建議 configure 時失敗；卡片判在組裝時：catalog 由組裝讀，configure 不讀 catalog，改 catalog 也不會重跑 configure（`GyoContent.cmake:17` 只把 `content.json` 列為 configure 依賴）。代價：一個不畫圖的產品若和畫圖的產品共用內容又列了 shader，建不起來（今天沒有這種產品：內容只掛 main 執行檔）。
- **B**：**不部署那一項**（從部署的 catalog 拿掉），執行期請求是 `UnknownId`。不畫圖的產品照樣建得起來。代價：真的漏帶 Plugin 時，錯誤到執行期才出現、而且看起來像 id 打錯。
- **C**：照 Bevy **原樣複製**，執行期請求是 `NoLoader`。代價：B2 卡指出的問題——HLSL 進了包、執行時只會載入失敗。

**卡片判（和別家或總宣告不同的，可推翻）**：

1. 處理器以（`type`、來源 format）隱含地選，catalog 不加「要處理」的欄位；沒有處理器的項目原樣複製（Bevy），擁有型別的 Module 宣告為「一定要處理」的除外（P5，Q-AP-4）（第 4.3～4.5 節；RC-AP5）。
2. 指紋多算處理器執行檔的雜湊（Bevy、Godot 沒有；第 4.6 節）。
3. 處理在建置層的組裝裡跑，不在遊戲行程（Bevy 可在 app 裡跑；理由：渲染總宣告 4.6）。
4. 處理參數寫在 catalog 項目的 `settings`，不另立 `.meta`／`.import` 旁檔（B2 原宣告的 bundle 描述檔也改成這個）。
5. 處理器的契約是命令列＋JSON 檔，不是 C++ 介面（處理器是主機工具、可用任何語言寫；Tool 只經資料交接）。
6. 組裝不並行（RC-AP3）。
7. stage 的檔一律原子替換（為 B3）。
8. 估 15～21 h（B2 的四個要求多約 1 h）。

## 13. B2 卡的對齊

2026-11-30 以 SendMessage 把第 4.10 節的切法與三個問題傳給 B2 卡（`local_4fc053eb`）。B2 卡回覆（它的宣告 #394 head `94acd5bf`，第 18.3 節第 1 點列了 B2 對機制的需求 (a)～(f)）：

- **三點都同意**：(a) 轉換器歸 B2（B2 也建議 Q-AP-1 選 A）；(b) `shader_bundles` 由本卡拿掉，改判定的檢證那幾列由本卡寫（第 6 節），C++ 動不動由本卡定（本卡：Q-AP-3 選 A 時拿掉已知鍵）；(c) type `shader`、format `shader`；B2 不依賴部署路徑（Q-AP-2 三個選項對 B2 都可以）。
- **四個小要求**，已寫進本宣告：(1) 登記帶 `DEPENDS`（ExternalProject 或外給的執行檔），指紋含 `COMMAND` 的全部參數（第 4.3、4.6 節）；(2) `type: shader` 而產品沒有 shader 處理器時不可原樣部署（`gyo_require_content_processor`、P5、Q-AP-4）；(3) 部署項目的 `settings` 只來自 `--output-settings`，處理設定不帶過去（第 4.4 節）；(4) 處理器失敗時原樣印出 stdout／stderr、建置失敗、不寫輸出（第 4.4 節）。
- **之後**：B3 要的「來源檔 → id → 部署的檔」與重新處理的入口寫在第 4.8 節的「給 B3 的接點」；F1 用同一種登記。B2 卡會在本 PR 推上後把它第 18 節的需求 (a)～(f)、`shader_bundles` 那句、C5 的測試形狀改成指向本宣告的條文。
- **B2 已改**（#394 head `b2ec3405`，照本宣告 `26aeed73`）：第 18.3 節第 1 點指向本宣告第 4.2～4.10 節；B2 做 `sdl_gpu.shader`（VERSION 1、TYPE shader、FROM hlsl、TO shader）的登記與 render 的 `gyo_require_content_processor`；工具照第 4.4 節，不寫 `--output-settings`，`--inputs` 列 render 的 `.hlsli`；處理設定 `{use, variants}` 在項目的 `settings`；B2 的 C5 用真的處理器跑本卡的組裝（機制本身由本卡的測試用處理器守）；P5 的時機在組裝，B2 同意。

## 14. 實作時的調整（2026-11-30）

照核准的版本 `bccaa25b` 實作；和宣告字面不同的地方：

| # | 宣告 | 實作 | 理由 |
|---|---|---|---|
| 1 | 第 4.3 節的登記沒有寫「哪個單位登記的」 | `gyo_register_content_processor` 多一個必填的 `UNIT <單位>` | 「只給帶它的產品」要知道登記者是哪個單位；CMake 在 Plugin 的目錄裡沒有可靠的「目前單位」變數，明寫比猜好。產品帶的單位由 `gyo_product_units` 記在 main 執行檔的 `GYO_PRODUCT_UNITS`。**改了第 4.3 節：已通知 B2 卡** |
| 2 | 第 4.4 節：`--inputs` 寫成「回 0 時寫」 | 可寫可不寫，沒寫＝來源以外沒讀別的檔 | 沒有 include 的處理器（日後的貼圖）不必寫空清單。**改了第 4.4 節：已通知 B2 卡**（B2 照寫也相容） |
| 3 | 第 4.6 節：指紋含「處理器執行檔的雜湊」 | 含 command 的程式**和其他指到檔的參數**的雜湊 | 處理器是腳本時（`python3 -B upper_processor.py`）程式是直譯器，改腳本不會重做；P-2 的「換處理器的檔」案抓到 |
| 4 | 第 4.3 節：`gyo-build.json` 加 `content_processors` | 不加 | 沒有讀它的地方：CI 的 Metal 檢查照 Q-AP-3 A 改看 `has_shader_tools`（第 6 節）。沒用的欄位不留 |
| 5 | 第 4.9 節：preview 等 stage「共用快取」 | 測試與設計程式的 stage 的內容目標排在產品自己的內容目標之後 | P-6 抓到：Ninja 並行跑兩個組裝，同一項處理兩次、兩邊同時換同一個快取目錄會撞。排順序後一個寫、其餘命中 |
| 6 | 第 4.5 節：部署的 `content.json` | 原樣保留不認得的頂層鍵（原本 Python 會整理成三個鍵） | 和 C++ 的「不認得的成員照留」一致（Q-AP-3 A 之後 `shader_bundles` 也是這一種） |
| 7 | — | `.gitignore` 的 `/build/*` 加 `!/build/asset_processing.py` | 新模組被忽略、第一次推上去主機建置找不到（`ModuleNotFoundError`）。建置主機抓到 |
| 8 | 第 6 節：刪掉的 bundle 案 | Python 範例集 `tests/common/fixtures/asset_contract/cases.json` 刪 `shader-*` 7 案；`valid-build-only-shader-source` 改名 `valid-unknown-shader-bundles-kept`（同內容，照「不認得的鍵照留」仍合法）；其餘案拿掉 `"shader_bundles": []` | 第 6 節的列；守的性質不在了 |
| 9 | 第 6 節：生命週期測試 | 合成的 CMakeLists 多一行 `gyo_finalize_content()`、複製的檔多 `asset_processing.py`、`workspace.py` | 輸入的改動；期待值不動 |

突變：`tests/common/assembly/mutations.json` 16 個（門檻 16），本機 macOS 16/16 killed。

**純粹 Code Review 之後的修正**（Fable／high，2026-11-30，範圍 `origin/gyo2..f139dffc` 的程式；四個 `*.cmake` 依審查規則沒讀）：

| 發現 | 處理 |
|---|---|
| 1 快取一個來源一格、無鎖、兩步換目錄：並行的組裝會撞 | 不改成內容定址：建置層給每個產品一份快取、共用它的 stage 已串行（第 14 節第 5 列），沒觀測到並行。前提寫進 asset 頁第 10 節，加 RC-AP7 |
| 2 Python 不查 `format`／`settings`，處理器卻以它們選、以它們餵 | 改：`content_contract.py` 照 C++ 的規則 6、7 查；範例集加 6 案；突變 `ac-format-unchecked`、`ac-settings-unchecked` |
| 3 stage 只有單檔原子；刪檔在寫檔之前 | 改：寫的順序明寫成「資產、catalog、`content.json`」，不再列著的檔最後才刪。整批一次換不做（B3 需要的是單檔原子，第 4.8 節）；拿掉「斷言 `assemble` 呼叫 `replace_file`」的互動測試 |
| 4 沒給 `--cache` 時整批讀進記憶體 | 改：暫存快取以 `ExitStack` 活到部署完，部署逐檔讀；加測試 `test_without_a_cache_a_processed_result_lives_until_it_is_deployed` |
| 5 雜湊每個工作都重算 | 改：`Digests` 每次組裝每個檔只算一次。環境變數不進指紋，寫進 asset 頁 |
| 6 四個同鍵的 dict、裸 dict 的處理器列、八個位置參數 | 改：`Processor`、`Job` dataclass，`process(job, cache, digests)`，失敗丟 `ProcessingError` |
| 7 成功時輸出被丟掉、兩道輸出串接 | 改：合成一道照順序收；回 0 時印出。逾時不加（建置工具的慣例；需要時是處理器表的選項） |
| 8 settings 用 Python 的 `==` 比（`true == 1`） | 改：比正規化的 JSON；突變 `ap-settings-compared-loosely` |
| 9 `content.json` 每次重新序列化 | 改：原樣複製 |
| 10 `--inputs` 和 `--input` 只差一個字母 | 改名 `--dependencies`（命令列契約 version 1 的字面；B2 還沒實作，已通知 B2 卡） |
| 11 驗證訊息不說哪一欄；快取紀錄靠攔例外 | 改：逐欄訊息；紀錄逐欄判，只攔 `OSError`、`ValueError` |
| 12 測試耦合 | 改：拿掉互動測試、處理器表的測試拆三個、生命週期測試先斷言錨點、環境變數改 `mock.patch.dict` |
| 13 零碎 | 改：`CONTENT_JSON`、`FORMAT` 常數、空行、`_ASCII_LOWER` 的位置、有 `cache` 沒 `assets` 也拒絕 |
| 14 C++ | 無發現 |

突變：`tests/common/assembly/mutations.json` 19 個（第 7 節的門檻 16＋審查修正的 3 個，各守一個新規則），本機 19/19 killed。
