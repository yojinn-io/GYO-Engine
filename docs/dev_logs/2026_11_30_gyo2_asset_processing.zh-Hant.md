<!-- batch: 2026_11_30_gyo2_asset_processing -->
# 2026-11-30 GYO2：asset 處理（來源→處理→部署）

批次代號：`v8-arch-gyo2-asset-processing`。分支 `claude/gyo2-asset-processing`（基於 gyo2 `077f76f8`），PR #399。主會話「[GYO2][不良少年]新架構重構」開的卡。宣告：[asset-processing-declaration.zh-Hant.md](../architecture/target/v2/asset-processing-declaration.zh-Hant.md)（使用者 2026-11-30 選項「照建議」Q-AP-1～4 全 A，動工前核准原話「核准」，核准的版本 `bccaa25b`）。正式頁：[asset.zh-Hant.md](../architecture/target/v2/asset.zh-Hant.md) 第 3 節、第 10 節、AS-12（補）、AS-14、AP-B、RC-AP1～7、RC-AS6。

一句話：catalog 的 `path` 指來源；組裝以（`type`、format）找產品帶的單位登記的處理器，把處理後的位元組部署在同一個路徑、部署的 catalog 改寫 `format` 與 `settings`；以指紋判斷要不要重做。

## 做了什麼

### 宣告（1eeed651～7d89740f）

- 讀現況（`assemble_runtime.py`、`content_contract.py`、`GyoContent.cmake`、AS-12）與別家原始碼（Bevy `bevy_asset/src/processor/`、`meta.rs`；Godot `editor/file_system/editor_file_system.cpp`、`core/io/resource_importer.cpp`、`editor/export/editor_export_platform.cpp`）。
- 和渲染 B2 卡（#394）對齊邊界：轉換器（shader 工具的處理模式、`ShaderData`、`ShaderLoader`）歸 B2；本卡做機制＋測試用處理器。B2 的四個要求（`DEPENDS`、指紋含整個 command、沒有處理器時不可原樣部署、部署的 settings、失敗時原樣的輸出）收進宣告。

### 實作（81e04845、4912bd37）

- `build/asset_processing.py`（新）：處理器表 version 1、命令列契約 version 1、指紋與快取（一個來源一格，紀錄最後寫）。
- `build/assemble_runtime.py`：處理、組裝規則（同來源同設定、處理過的不能再原樣部署、處理過的路徑不能是 catalog、P5）、stage 的檔原子替換。
- `build/cmake/GyoContent.cmake`：`gyo_register_content_processor`、`gyo_require_content_processor`、`gyo_finalize_content`（Plugin 之後建內容目標）；`gyo_product_units` 把產品的單位記在 main 執行檔上（`GYO_PRODUCT_UNITS`）。
- 拿掉 `shader_bundles`：Python 的必填與 bundle 驗證、組裝的 `--shader`、打包讀 bundle manifest、`GyoContent.cmake` 的 FATAL_ERROR、`GYO_SHADER_BUNDLE_TARGETS` 與 `gyo-build.json` 的欄位、asset C++ 的已知鍵（舊檔的這個鍵變成「不認得的頂層鍵」照留）、突變 `as-shader-bundles-required`。CI 的 Metal 檢查改看 `has_shader_tools`。
- 測試：`tests/common/assembly/test_asset_processing.py`（新）、`tests/common/cmake/ContentProcessorTests.cmake`（新，`cmake.ContentProcessor`）、`test_content_lifecycle.py` 加真建置一案；範例集 `cases.json` 刪 `shader-*` 7 案、加 `format`／`settings` 6 案。

### 純粹 Code Review 的修正（b43acbca）

Fable／high，範圍是本批的程式。14 項發現的處理在宣告第 14 節末的表。程式面：`Processor`／`Job` dataclass、`Digests`（每次組裝每個檔只算一次）、Python 也查規則 6、7、`--inputs` 改名 `--dependencies`、處理器輸出照順序收且成功時印出、settings 比正規化的 JSON、`content.json` 原樣複製、寫的順序「資產、catalog、`content.json`」且刪檔最後、沒有快取時暫存快取活到部署完。快取的單一寫入者寫成前提與 RC-AP7，不改成內容定址。

## 測試抓到的

- **並行組裝撞快取**（P-6 的生命週期測試）：Ninja 同時跑產品與 preview 的組裝，同一項處理兩次、兩邊同時換同一個快取目錄。修法：stage 的內容目標排在產品自己的內容目標之後。
- **新模組沒進 git**：`.gitignore` 的 `/build/*` 擋掉 `build/asset_processing.py`，第一次推上去主機建置 `ModuleNotFoundError`。加 `!/build/asset_processing.py`。
- **腳本處理器改了不重做**：指紋只算處理器執行檔（直譯器）時，改腳本不會重做。改成也算 command 裡其他指到檔的參數。

## 驗證

- Linux 主機 192.168.3.20（`~/Workspace/asset-processing`，`test` preset，`ctest -L "cpu|shader"`）：
  - 4912bd37：271 項全過。
  - b43acbca：271 項全過；組裝的突變 `tests/common/assembly/mutations.json` 19/19 killed；find 落在本批改動附近的 asset 突變 `as-unknown-dropped`、`as-unknown-refused`、`as-write-preserved` 3/3 killed（`as-shader-bundles-required` 已刪）。
  - 證據：主 checkout `build/evidence/v8-arch-gyo2-asset-processing/`（ctest 的 log 與 junit、突變的輸出）。
- 本機 macOS：`tests/common/assembly` 34 項、`tests/common/ci` 294 項全過；`cmake.ContentProcessor` 通過；組裝的突變 19/19 killed。
- GPU 測試沒跑（本批不碰 GPU）。L1 的 Windows 與 macOS 看 PR 的 CI。

## 留給別處的

- 兩份 catalog 範例集（C++ 的 `tests/common/asset/contract/` 與 Python 的 `tests/common/fixtures/asset_contract/cases.json`）還是兩份；Python 這次補了規則 6、7，規則 4（id 的字元集）等仍只有 C++ 查。交主會話。
- `rebuild-batch-plan.zh-Hant.md` 那一列「`shader_bundles` 一邊必填、一邊可省」：`shader_bundles` 這一半已解（兩邊都當不認得的鍵）。
- 第一個真的處理器（`sdl_gpu.shader`）在渲染 B2。
