# 2026-12-12 AssetBuilder：AB-core（`v8-arch-gyo2-asset-builder`）

Owner：「任務卡」AssetBuilder（GYO2 重建主會話 local_cb825af5 開）。分支 `claude/gyo2-asset-builder-bbceb9`（draft PR #508，開向 `gyo2`）。作者 Opus 5.5／high。宣告：[asset-builder-declaration.zh-Hant.md](../architecture/target/v2/asset-builder-declaration.zh-Hant.md)（修訂 1）。架構頁：[asset-builder.zh-Hant.md](../architecture/target/v2/asset-builder.zh-Hant.md)（新）。

## 前提

1. 使用者 12-12 在主會話：「AssetBuilder 照推薦，核准 AB-core 動工」（HANDOFF `v8-arch-gyo2-1212-approve-508-ab-core-start`）。Q-AB-1＝A、Q-AB-2＝A、Q-AB-3＝D；範圍＝宣告修訂 1＋第 13 節的回覆；估時 26～34 h，超過 45 h 停；實作與設計審查 Opus／high，純淨 Code Review Fable／high。
2. 基底：`origin/gyo2` `f7be99ae7`（merge `4fd9d66de`）。

## 做了什麼

照宣告第 7 節的步驟。

- 第 1 步，骨架：`tools/asset_builder/`（核心靜態庫 `gyo_asset_builder_core`、執行檔 `gyo_asset_builder`、`project.json` 只有 `cli`、`config/tools.csv` 一列 `default=true`、`release=true`），打包的 check `build/acceptance/asset_builder/`（`--help` 與對空內容根的 `check`）。
- 第 2 步，登記搬家：`Registration.{hpp,cpp}`、`RegistrationTests.cpp` 從 audio_editor `git mv` 過來。加：`settings` 的寫入與替換（`CompactSettings`，只收 compact 形）、一次編輯多個項目（`span` 版，最後整份讀回要等於 `PlannedCatalog`）。
- 第 3 步，`import`（`Import.cpp`）：複製與登記；`sound`、`model` 照遊戲的讀法查（`Loaders.cpp`：先查格式，再 `ParseSettings`、`Load`）；不覆寫 `content.json`、`asset_build.json`、catalog、別的資產的檔（`RefuseKeptFile`，照 `ResolvedPath` 比）。
- 第 4 步，建置清單（`Manifest.cpp`）：`gyo.asset_build` v1，錯誤帶位置（例 `builds[1].outputs.anim_events.id`）。
- 第 5 步，`build`／`check`（`Build.cpp`）與 model_events 轉換器（`converters/ModelEvents.cpp`）：先全部算完再寫；輸出位元組相同就跳過；寫完讀回；寫入中途失敗時 detail 帶「written before it: …」。
- 第 6 步，audio_editor 拿掉登記：`convert <src> --output <檔>`；專案檔 v3（讀 v2）；視窗的「Export...」以對話框選輸出檔；`Editor` 的失敗只經 `Result`，`Status()` 由視窗寫；`SetTrim`、`SetGain` 超界拒收（〈後續小事〉185 列 (3)(4)）。
- 順序調整：第 2 步與第 6 步放在同一個 commit（`dff97b785`），讓每個 commit 都建得起來（只搬 `Registration` 而 audio_editor 還在用它，中間那個 commit 會建不起來）。

## 卡片判（可推翻）

1. **dither 的種子改用輸出的檔名**（宣告第 4.10 節沒寫）：audio_editor v3 沒有 id 了，原本以 asset id 為種子。檔名（不含資料夾）讓同一個輸出寫到哪裡都是同樣的位元組；`OutputDitherSeed` 只取最後一段（`/`、`\` 都算）。
2. **`sync_seconds` 照 float 讀要有限**（宣告第 4.7 節只列增益與 group）：遊戲的 `ParseEventSound` 以 float 讀，`1e300` 在 double 是有限、在 float 是 inf；照遊戲的讀法查（`GameRule`），和增益的 float 判斷同一種。
3. **import 的「覆寫來源」併進「已在那個路徑就不複製」**（宣告 AB-2 列了「覆寫來源 → 拒絕」）：來源就是輸出時，`import` 只登記不複製（AB-2 的另一條），沒有什麼會被覆寫；兩條是同一件事。
4. **新增打包驗收 `build/acceptance/asset_builder/`**：`release=true` 的工具，`cmake.ProductPackaging` 要求 quick 與 release 兩種 check。
5. **audio_editor 的輸出要以 `.wav` 結尾**（任何大小寫），否則 `InvalidOutput`：宣告第 6 節把 `tools-audio-not-wav-accepted` 留在 audio_editor「改寫後重跑」，但第一版實作沒有這個檢查。寫成別的副檔名，`import` 時 `WavLoader` 不收，早一步告訴作者。
6. **錯誤碼 `InvalidOutput`** 取代 audio_editor 的 `InvalidCatalog`、`InvalidRegistration`（兩者的情況都不存在了）。

## 改判定

- **AB-8（宣告第 6 節已列）**：audio_editor 的「寫進內容根並登記」→「只寫輸出檔」。守的性質（工具寫的檔讀得回、別的檔不被碰）不變；緩掉的「遊戲載得到」由 `import` 接手（`WavLoader` 的格式查驗 AB-2、登記 AB-3）。`ExportTests`、`EditorTests`、`OperationsTests`、`ProjectTests`、`PreviewTests`、`CliTests.cmake` 照此改寫；轉檔、剪裁、增益的判定（`ConversionTests`、`EditTests`）不動。
- **〈後續小事〉185 列 (3)(4)**：`OperationsTests` 的「失敗時 `Status()` 以某字開頭」改成「失敗不改 `Status()`」；`set_trim` 超界由「夾回」改成「拒收」，`EditorTests` 原本驗夾回的那段改成驗拒收。
- 搬家前後的對照：`RegistrationTests` 搬到 `tests/asset_builder/` 後，原有案例的期待值一字未改，全過（另加三個案例：多項目、settings、`CompactSettings`）。

## 驗證

- 本機（macOS arm64，`cmake --preset dev -DGYO_GAMES= "-DGYO_TOOLS=audio_editor;asset_builder"`）：`gyo_asset_builder_tests`、`gyo_asset_builder.cli`、`gyo_audio_editor_tests`、`gyo_audio_editor.cli`、`gyo_audio_editor.gui`、`cmake.ToolRegistry`、`cmake.ProjectComposition`、`cmake.ProductPackaging` 全過。
- 本機抓到的缺陷：`Build` 的計畫存了指向清單（`MakePlan` 的區域變數）的指標，`build` 寫檔時讀到已釋放的記憶體（路徑變成空字串）；測試全數失敗後改成存路徑字串。`ImportTests` 有兩處拿暫時物件裡的指標，同樣改掉。

## 突變

- `tests/asset_builder/mutations.json`（新，30 個）：從 audio_editor 搬來 11 個登記的突變，改名 `tools-ab-…`（期待值不變；`catalog-reformat` 的 `find` 隨程式改，覆寫類兩個改指 `ContentAccess.cpp` 的 `RefuseKeptFile`）；新 19 個守 AB-1～AB-6、AB-DI3（清單、引用、遊戲規則、全部先算再寫、`check`）與修訂 2 的路徑寫法。
- `tests/audio_editor/mutations.json`（38 個）：搬走 11 個；撤 `tools-audio-project-in-content`、`audio-content-root-unread-succeeds`（內容根沒了）；7 個隨 v3 與 185 列改寫；新 4 個（`audio-editor-failure-writes-status`、trim／gain 超界、dither 種子看資料夾）。
- 跑的範圍（D184 範圍 A）：asset_builder 全部（新檔）、audio_editor 15 個（新的、改寫的、`find` 在改過的檔上的）。第一輪 asset 28／29、audio 14／15：
  - `tools-ab-unregistered-ref-accepted` wrong_failure：突變讓沒登記的檔「猜」成某個 id，猜的結果在後面的輸出路徑檢查才被拒，錯誤碼不是期待的那個。判定照舊（被拒），改 `expect` 指到 `InvalidReference` 的斷言、`what` 寫明。
  - `tools-audio-project-version` 存活：測試只拿 v3 的欄位配別的版本，突變後 `CheckFields` 照版本挑欄位表仍會拒。加「v2 的欄位配版本 1、4」，突變被殺。這是測試的缺口（判定加嚴），不是改判定。
- 修正後重跑相關的 10 個：全殺。證據：主 checkout `build/evidence/v8-arch-gyo2-asset-builder/``mutations-round1-*.log`、`mutations-round2-asset_builder.log`。

## 修訂 2：對齊 T3 修訂 4

主會話轉來 T3 修訂 4（HANDOFF `v8-arch-gyo2-1212-t3-rev4-approved`）。逐條比對（宣告第 15 節）後只有路徑寫法是第一版沒查的：asset 的 `ResolveReferencePath` 會把 `a//b`、`./a`、`a/../b` 正規化後照樣解析。加 `IsDocumentPath`（`model`、`sound`、`preview_mesh`），不合 → `InvalidDocument`；`\` 原本就由 asset 的解析拒絕（`InvalidReference`，既有案例守），不重複查。

## 第 7 步：對齊測試（AB-7）

- `tests/asset_builder/AlignmentTests.cpp`，ctest `gyo_asset_builder.alignment`，只在 `object_fps_pvp` 在 `GYO_ACTIVE_GAMES` 時建，連 `object_fps_pvp_logic`（照 #502 `tests/item_editor/CMakeLists.txt` 的寫法）。
- 輸入：model_viewer 的 nailer_v2 改寫例（PR #501 `tests/model_viewer/fixtures/nailer_v2.model_events.json`，`b80d6bdff`，複製到 `tests/asset_builder/fixtures/`）＋出貨的 catalog 項目與檔（reload 的 FBX、兩個 WAV、`audio/sfx.json`），測試在工作目錄組一個內容根、跑 `Build`。
- (a) 正向：每個事件用遊戲的 `ParseEventSound` 讀，產物與出貨檔讀出的 `EventSound` 相等；`anim_events` 遊戲沒有公開的讀法（`ClientWorld.cpp` 內嵌讀），比 JSON 的資料（去排版、數字照原文）。
- (b) 反向：增益 4.5、不在 `sfx.json` 的 group，AssetBuilder 回 `GameRule`，同一個值寫進出貨檔遊戲也讀不出；邊界增益 4 兩邊都收。
- 一次就過，所以另外驗它會抓錯：把三個轉換器突變（`gain-range`、`group-unknown-accepted`、`anim-id-not-from-manifest`）改指對齊 target 臨時跑，3／3 killed（證據 `mutations-alignment-adhoc.log`）。這三個不進 `mutations.json`：目錄裡的突變要在不選遊戲的建置也跑得起來，同樣的決定已由單元測試守。
- 本機（macOS arm64，`-DGYO_GAMES=object_fps_pvp -DGYO_TOOLS=asset_builder`）：2 案例、114 斷言全過。

## AB-9：不選遊戲

- 本機（macOS arm64）：`cmake --preset dev -B build/target/_build/ab9 -DGYO_GAMES= -DGYO_TOOLS=asset_builder -DBUILD_TESTING=ON`，建置成功（警告只有第三方 dxc 的連結器重複庫），`ctest -R asset_builder` 2／2 過（`gyo_asset_builder_tests`、`.cli`），`ctest -N -R alignment` 0 個，`build.ninja` 裡沒有 `object_fps_pvp`。證據 `ab9-no-game.log`。

（以下待補：設計審查、純淨 Code Review、L1。）
