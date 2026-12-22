<!-- batch: 2026_12_12_gyo2_asset_builder -->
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

## 第 8 步：設計審查與純淨 Code Review

- 設計審查：Opus／high，唯讀，範圍 `4fd9d66de..4878ffe20`，結論 blocker 0、should 2、nit 12（證據 `design-review-step8.md`）。
- 純淨 Code Review：Fable／high（機制級別：新工具的內容寫入與遊戲規則），只給範圍，16 項（證據 `pure-code-review-step8.md`）。
- 兩份重疊的合併處理；下面以設計審查的 S／N、純淨審查的 P（編號照報告）標。

### 採用（已改）

- **S1／P4 引用直接解析**：`ConvertInput::Reference` 不再借 `LoadContext`（原本為了它的模板參數在工具裡特化 Engine 的型別名、拿路徑當 id）；改成 `ResolveReferencePath` 加一次建好的路徑索引（`CatalogIndex`，所有 build 共用），找恰好一個項目再查型別。
- **P1（部分）／N3 轉換器的輸出**：輸出以角色回傳（`ConvertedOutput{role, text}`），不靠陣列順序；登記的型別放進 `OutputFormat`（轉換器的知識），`Reconcile` 從選到的轉換器讀；`ModelEventsConverter` 的宣告移到 `converters/ModelEvents.hpp`。
- **S2／P2-B 遊戲規則**：(1) 聲音設定沒有 `groups` 時，改照遊戲：不查鍵（見〈改判定〉）。(2) 對齊測試 (b) 擴成四條規則的表：增益 4.5、`sync_seconds` 1e300、沒有 `group`、不認得的 `group`，每條 AssetBuilder 回 `GameRule`、遊戲讀不出；邊界增益 4 兩邊都收。訊息的上限由常數 `kGameMaxGain` 組，不另寫字面值。
- **P3 寫入共用**：`Import` 與 `Build` 各寫一遍的「計畫登記 → 讀 catalog → 編輯 → 預期內容」與「寫檔 → 寫 catalog → 讀回」收成 `ContentWrite.{hpp,cpp}` 的 `PlanCatalogEdits`、`WriteContent`；N4（`plan.catalog` 在迴圈裡覆寫）隨之消失：每個 catalog 一份編輯。
- **P5／N7 `check` 的不一致是資料**：`asset.check` 一律回覆，資料 `{"up_to_date", "missing", "different", "unregistered"}`；CLI 看資料，不一致時回 4（同 voxel 的 `verify_map`）。錯誤碼 `OutOfDate` 拿掉。
- **P6／N5／N8 不可覆寫的檔**：`KeptFiles::Of` 一次算出受保護的檔（`content.json`、`asset_build.json`、catalog、清單的所有 `source`、已登記的檔），每個輸出只比對；新的錯誤碼 `ReplacesKeptFile`（原本 build 借 `InvalidImport`）。清單的 `source` 原本沒保護，現在有（突變 `tools-ab-source-not-kept`）。
- **N6**：`params.sound_settings` 必須是內容路徑，否則 `InvalidManifest`（突變 `tools-ab-sound-settings-outside`）。
- **P9（部分）**：輸出的 role／format／version／type 放成常數，各處引用同一個。
- **P10**：`FileCache` 只存位元組；模型的快取移進 model_events 轉換器（只有它讀模型）。
- **P11**：`Editor::status_` 移到視窗（`EditorWindowState::status`）；`Editor` 沒有訊息了，失敗只經 `Result`。突變 `audio-editor-failure-writes-status` 隨之撤除（性質變成結構上不可能）。
- **P12**：副檔名判斷收成 `detail::Extension`（`ClassifyPath`、輸出的檢查共用）；輸出接受 `WavLoader::kFormats` 裡的任何一種（原本只認 `front()`），對話框的篩選取自同一常數。`\` 在所有平台都當分隔符，照舊（作者可能把 Windows 路徑貼進專案檔）。
- **P13 dither 種子**：改成來源的檔名（見〈改判定〉）。沒有照建議做成明確欄位：欄位要進專案檔與 CLI，而唯一的需求是「預覽＝匯出、同一來源到哪都一樣」，檔名已滿足。
- **P14（部分）**：`audio.export` 帶 path 而失敗時，專案的輸出還原（突變 `tools-audio-export-path-kept-on-failure`）；輸出沒選時「Export again」停用；`kVersion2` 常數；`operator==` 改 `= default`（`ExportRequest`、`AudioProject`）。
- **P16（部分）**：`Entry`、`Replaced` 收進 `TestSupport.hpp`；symlink 建不起來、以 root 執行的略過改成 `MESSAGE` 說明（不再無聲 return）。
- **Loaders**：格式錯誤的訊息列出 `kFormats` 的全部。
- **N12d**：audio_editor 對 `GYO::Asset` 改 PRIVATE（公開標頭已不用它）。
- **N1、N12a～c 突變目錄**：`tools-ab-unregistered-ref-accepted` 的 `what` 寫明影響面（共用索引，AB-4 的正常建置也失敗）；`audio-open-*` 兩個的 `expect` 指到守那個決定的斷言；`partial-write`、`catalog-before-outputs` 的 `guards` 加 `asset-builder AB-DI3`，`manifest-catalog-mismatch-updated` 加 `AB-DI6`。

### 不採用（交使用者在合併前核准頁看）

- **P2-A 規則做成資料**（遊戲出一份規則檔，工具與遊戲都讀）：推翻 Q-AB-1／AB-DI2 的選擇，不在這張卡判。
- **P7 Registration 的手寫 JSON 掃描**、**P9 的 Writer 公開原文數字**：要改 Engine 的 json，另案。
- **P8 兩個工具共用 CLI 骨架與檔案存取**：跨工具的 shell 模組，另一張卡。
- **P1 非 JSON 的來源與二進位輸出**：宣告的範圍外（AB-core 只有 model_events）。
- **P15 其他命名與字面值**（format 三義、exit code 字面值、`OperationForCommand` 兩份清單等）、**Loaders 的錯誤碼參數**、**`Quoted` 的重複**（兩處的錯誤碼不同）：不改，理由同上或收益太小。
- **P14 視窗先夾再丟掉結果**（`EditorWindow.cpp` 的拖曳）：夾過的值一定在範圍內，`SetTrim`／`SetGain` 不會失敗，丟掉結果是對的。
- **P16 對齊測試寫死出貨的 id 與路徑**：對齊測試本來就對出貨內容比對，換內容就該改測試。

### 寫進紀錄的項目

- **N9（卡片判 7）**：宣告第 4.5 節說 `check` 列出 catalog「缺或指錯」；實作裡「指錯」（id 指別的路徑、型別不是 `text`）和 `build` 一樣是 `CatalogMismatch` 錯誤，不在 `check` 的清單。理由：指錯要人決定改清單還是改 catalog（AB-DI6），不是「重跑 build 會好」的那種不一致。CLI 的結束碼一樣是 4。
- **N11**：所有 build 對照開始時讀到的 catalog；某一筆的來源引用另一筆的輸出時要跑兩次。AB-core 的 model_events 只引用 FBX／WAV，不會發生；AB-items 的子宣告判要不要 build 之間的順序或依賴（Bevy `process_dependencies`、Godot 的匯入順序）。
- **N2**：上面〈突變〉的「修正後重跑相關的 10 個」裡，`tools-audio-project-version` 的重跑沒留 log；設計審查把它套到當時的程式實跑重現 killed（`ProjectTests.cpp:104`），這一輪的 audio 全量重跑也包含它（下面）。

## 改判定（第 8 步）

1. **沒有 `groups` 的聲音設定**：`BuildTests` 的子案例由「拒絕（`GameRule`）」改成「建置成功；缺 `group` 仍是 `GameRule`」，案例名改成「sound settings without groups take any group…」。守的性質：AssetBuilder 接受的，遊戲也接受（不比遊戲嚴、也不比遊戲鬆）。緩的面：不再在建置時抓「忘了寫 groups」；遊戲那時跳過所有事件聲音並警告（`ClientWorld.cpp` 的讀法），作者在遊戲的 log 看得到。締的面：無。緩掉的性質沒有別的判定守（遊戲自己的警告不是測試），這是刻意的：比遊戲嚴會讓工具拒絕遊戲能跑的內容。突變 `tools-ab-no-groups-refused` 守新判定。
2. **`check` 的不一致由錯誤改成資料**：`OperationsTests` `[ab-ops-check]` 由「回 `OutOfDate`、detail 有清單」改成「回覆的資料有三個清單、`up_to_date` false，文字逐行列出」；CLI 的結束碼 4 不變（`gyo_asset_builder.cli`）。守的性質（`check` 說出哪裡不一致、不寫檔、CLI 回 4）不變。
3. **dither 種子由輸出的檔名改成來源的檔名**（推翻卡片判 1）：`ExportTests` 的案例改成「同一來源寫到兩個不同名字的輸出位元組相同；來源換資料夾相同、換名字不同」；`PreviewTests` 的預覽改用 `SourceDitherSeed`。守的性質：同樣的輸入到哪裡都是同樣的位元組，預覽等於匯出（原本輸出沒選時預覽用空字串的種子，和之後的匯出不同）。緩的面：同一來源匯出成兩個名字，位元組相同（原本不同；沒有需求依賴它）。突變 `tools-audio-dither-seed-path` 改指來源。
4. **`OperationsTests` `[audio-ops-errors]`**：拿掉「失敗不改 `Status()`」（`Editor` 沒有 `Status()` 了），加「帶 path 的匯出失敗時，專案的輸出不變」。
5. **audio_editor 的輸出副檔名**（卡片判 5 的放寬）：由「`.wav`」改成「`WavLoader::kFormats` 的任一個」；現在 `kFormats` 只有 `wav`，判定實際不變。

## 突變（第 8 步）

- 兩份目錄全量重跑（程式大幅改寫，`find` 多數換了位置）：asset_builder 30／33、audio_editor 38／38 killed（證據 `mutations-round3-*.log`）。
- 沒殺的三個，都是目錄的問題，判定不變：
  - `tools-ab-overwrite-catalog` wrong_failure：共用的 `WriteContent` 寫完讀回，所以把 catalog 從受保護的檔拿掉後，匯入仍被擋下（`WriteFailed`），但檔已寫了。被破壞的性質是「拒絕時什麼都不寫」，`expect` 改指 `Snapshot` 那條斷言，`what` 寫明。
  - `tools-ab-manifest-catalog-mismatch-updated` build_failed：`replace` 裡的 `kOutputType` 已改成轉換器給的型別，跟著改。
  - `tools-ab-source-not-kept` no_case：案例名含逗號，被執行器當成兩個模式；`cases` 改成逗號之前的前綴。
- 修正後重跑這三個：3／3 killed（`mutations-round4-asset_builder.log`）。
- 本機（macOS arm64）：`gyo_asset_builder_tests` 50 案例 2782 斷言、`gyo_audio_editor_tests` 35 案例 9582 斷言全過；`ctest -R "audio_editor|asset_builder"` 5／5；`-DGYO_GAMES=object_fps_pvp` 的 `gyo_asset_builder.alignment` 過。

## L1

- 第一次（`261aad56d`，[run 48978285473](https://github.com/yojinn-io/GYO-Engine/actions/runs/48978285473)，手動 dispatch）：三平台都失敗。
  - `os.boundary_guard`（三平台）：`BuildTests.cpp` 為了「superuser 不受權限限制」而 include `unistd.h`、用 `_WIN32` 與 `geteuid`（第 1 版就有，draft 期間 L1 沒跑過，所以這時才抓到）。測試也不可以直接碰平台。改成看結果：拿掉內容根的寫入權限後試寫一個檔，寫得進去（Windows 的唯讀資料夾、superuser）就用 `MESSAGE` 略過。這個案例在 Windows 上也會建、會跑到略過那一步，原本是整段不建。
  - `gyo_asset_builder.alignment`（只有 Windows）：runner 的 Git `core.autocrlf=true`，出貨檔與 fixture checkout 成 CRLF，(b) 表的置換字串含 `\n`，找不到（`TestSupport.hpp:67`）。測試要改寫的文字先轉成 LF（`Lf`；JSON 的意思不變）。本機把四個檔暫時轉成 CRLF 跑過，過了，檔已還原。
  - 兩處都只改測試，判定不變。
- 第二次（`a248cf5c3`，[run 48987269175](https://github.com/yojinn-io/GYO-Engine/actions/runs/48987269175)）：三平台全過，CI gate success。
- 第三次（`5c839d913`，修訂 3 之後，[run 48994795601](https://github.com/yojinn-io/GYO-Engine/actions/runs/48994795601)）：跑到一半時修訂 4 推上去、重新 dispatch，同一個 ref 的手動 run 互相取代，這次被取消，沒有結果。
- 第四次（最後的 HEAD `d6abd6e54`，修訂 4 之後，[run 48998942229](https://github.com/yojinn-io/GYO-Engine/actions/runs/48998942229)）：三平台全過，CI gate success。

## Linux 完整重跑（D184）

- 範圍：`container_run.py plan --scope changed-files`（對 `origin/gyo2` 的 merge base），61 條：asset_builder 33、audio_editor 27、`r0b3_mutations.json` 1（`ci-broken-release-selection`，因為 `config/tools.csv` 在 diff 裡）。
- 經包裝程式 `limited_container_run.py`（證據目錄 `asset-builder/`）：`start` 依 `docker info` 的 CPU 與記憶體決定 seed 的並行數與一段的資源，沒有參數能壓低；主機同時在跑 #498 的 505 條（5 段、每段 2 CPU／4 GiB），主會話的條件是讓 `docker info` 回 4 CPU／8 GiB，於是 seed 並行 2、一段 2 CPU／4 GiB。送進容器的 `container_run.py` 是 repo 的原檔。`classify` 也經包裝程式。
- 第一次開跑（`261aad56d`）在 seed 階段被我停掉並 `clean`：L1 的兩個失敗要改測試，HEAD 會變，舊 HEAD 的結果不能當合併前的重跑。
- 第二次（`a248cf5c3`，同樣 61 條）：1 段、2 CPU／4 GiB，段起來後確認容器裡 `run_mutations.py` 在跑。`collect` 判 **VALID**，**61／61 killed**（asset_builder 33／33、audio_editor 27／27、r0b3 1／1），survived、wrong_failure、stale 都是 0，所以不需要 `classify`。跑完 `clean`，容器與 volume 都沒有殘留；主機上別的容器沒有碰。證據：主 checkout `build/evidence/v8-arch-gyo2-asset-builder/asset-builder/`（`plan.json`、`run.json`、`summary.txt`、`seg0/`、`limited_container_run.py`；停掉那次的是 `plan-261aad56d.json`、`start-261aad56d-stopped.log`）。

- 第三次（最後的 HEAD `d6abd6e54`，63 條：asset_builder 35、audio_editor 27、r0b3 1；和 #483 的 5 段並行，主會話排定）：條件同上（包裝程式 4 CPU／8 GiB，seed 2 個 job）。`a248cf5c3` 那次的檔移到 `asset-builder/a248cf5c3/`。
  - **容器名的違規**：seed 容器沒有名字，主機上顯示成 Docker 自動取的 `vigilant_matsumoto`（主會話發現；我以 `docker inspect` 確認是我的：volume `gyo-mut-asset-builder-0`、label `gyo.mutation.name=asset-builder`、指令 `container_run.py seed`）。原因在 `container_run.py:392`：seed 以 `docker run --rm --label …` 起，沒有 `--name`（也沒有 `--cpus`、`--memory`；網路是 bridge，因為要 clone）；第 395 行量磁碟的短命容器同樣沒有名字。只有第 417 行的段有 `--name gyo-mut-<name>-<i>` 與 `--network none`。包裝程式只改 `docker info` 的回答，不是它漏的；物品編輯器那次的 seed 也一樣。違反「容器名一律 `gyo-` 開頭」，這次不中斷；轉主會話記進〈後續小事〉container_run 那一列。
  - 段的實際資源（`docker inspect`）：2 CPU、4 GiB、`--network none`（只有一段，`start` 照「CPU − 2、記憶體 − 4 GiB」給，不是整個上限）。容器裡 `run_mutations.py` 確認在跑。
  - 結果：`collect` 判 **VALID**，**63／63 killed**（asset_builder 35／35、audio_editor 27／27、r0b3 1／1），survived、wrong_failure、stale 都是 0，不需要 `classify`。`wait` 有 3 小時的整體上限，沒碰到。跑完 `clean`，容器與 volume 都沒有殘留；主機上 #483 的 `gyo-mut-ifr-*` 等別的容器沒有碰。證據：`asset-builder/`（`plan.json`、`run.json`、`summary.txt`、`seg0/`）。

## 修訂 3：路徑只照 `ContentPath`（2026-12-13）

- 主會話轉來：使用者推翻 T3 修訂 4 (c) 的路徑規則，工具的引用路徑一律交給 Engine 的 `ContentPath`（HANDOFF `v8-arch-gyo2-1213-tools-use-content-path`，gyo2 `1d609f306`；第一次查時還沒 fetch 到，照主會話的轉述做，之後對過原文一致）。要我查 AssetBuilder 有沒有另寫規則。
- 查到 `ModelEvents.cpp` 的 `IsDocumentPath`（修訂 2 加的），拿掉；`model`、`sound` 只經 `ResolveReferencePath`。`preview_mesh` 原本只查寫法，改成經同一個解析（新的 `ConvertInput::Path`，`Reference` 也改用它），解析不了 → `InvalidReference`。查過的其他地方列在合併前核准頁第 2 節。
- 改判定（宣告第 16 節）：
  - `AB-5` 文件那組拿掉 6 個寫法子案例（原本期待 `InvalidDocument`）。守的性質「一個檔只有一種寫法」整條撤掉，是使用者的決定。`ContentPath` 仍拒的寫法（空段、絕對路徑、`:`、`\`、超出根）改由引用解析拒，碼由 `InvalidDocument` 變成 `InvalidReference`；`./a`、`a/../b` 現在照 `ContentPath` 收，由 T3 卡定。
  - 引用那組加 2 個接線子案例：`/` 開頭的 `model`、超出內容根的 `preview_mesh`，期待 `InvalidReference`。`preview_mesh` 這條是收緊（原本 `../../../x` 只要寫法合就過）。
  - 突變 `tools-ab-document-path-form` 撤除，加 `tools-ab-preview-mesh-unresolved`。
- 本機：`ctest -R "asset_builder|boundary"` 6／6、`gyo_asset_builder.alignment` 過。突變：本機重跑 `find` 在 `ModelEvents.cpp`、`Converter.cpp`、`ContentAccess.cpp` 的 15 個（含新的），15／15 killed（`mutations-round5-content-path.log`）。
- 同日主會話再轉來 T3 修訂 5（待核准）：`(model, clip)` 不重複要比解析後的路徑（`ModelEvents.cpp:206-207` 比的是寫出的字串）。照指示先不改程式，記在合併前核准頁第 6 節，等核准。
- Linux 完整重跑：`a248cf5c3` 那次已被修訂 3（與之後的修訂 5）取代，不當合併的依據；主會話定在修訂 5 改完後的最後 HEAD 再跑一次，開跑前先問主會話排主機。

## 修訂 4：對齊 T3 修訂 5（2026-12-13）

- 主會話先通知 T3 修訂 5 已核准、隨即撤回（主會話自行核准，判錯，要由使用者定）；那時程式已改、突變在跑，照指示停下、不 commit 不 push。使用者核准後恢復（HANDOFF `v8-arch-gyo2-1213-t3-rev5-e1-e2`，gyo2 `c938a6cda`；使用者在 side chat `local_803dafa4` 說「可以。」），動工。
- `(model, clip)` 不重複的判定由 `ReadDocument` 移到 `Convert`：`model` 經 `ConvertInput::Path` 解析後比，`clip` 比寫出的字串（宣告第 17 節）。
- 改判定：`AB-5` 文件那組加子案例「同一個模型換一種寫法、同一個 clip」（收緊：原本收、現在拒）。既有的「同一字串列兩次」子案例不變（碼仍是 `InvalidDocument`，拒的位置由讀文件移到轉換）。
- 突變：加 `tools-ab-clip-listed-twice`、`tools-ab-clip-listed-by-spelling`。本機重跑 `ModelEvents.cpp` 上的 12 個（含新的 2 個）：12／12 killed（`mutations-round6-rev5.log`）。
- 本機：`ctest -R "asset_builder|boundary"` 6／6、`gyo_asset_builder.alignment` 過。

## 修訂 5：catalog 由 Engine 寫（2026-12-13）

- 起因：主會話擋下合併（核准頁第 4 節 P7）：`Registration.cpp` 約 230 行自寫的 JSON 文字掃描，和使用者當天的原則「Engine 有就用、缺的補進 Engine」（HANDOFF `-1213-tools-paths-engine-only`）衝突。我先查三件（只改文件，`549c51d6b`）：Engine asset 已有 `WriteCatalog`（讀寫成對，只缺排版）；保留原文的出處是 #428 Q4＝A（理由「不動 Engine」）；Godot、Bevy 存檔都整份重寫成標準格式。查證筆記在共用筆記資料夾 `asset-builder-p7-catalog-write.md`。
- 使用者選 A（HANDOFF `v8-arch-gyo2-1213-508-catalog-write-a`，`e301ee4cc`）。先 merge `origin/gyo2` `e301ee4cc`（一般 merge，`8488d284f`）。
- 做法（宣告第 18 節）：
  - Engine json：`Json::Layout` 加 `lines`。沒選「`WriteCatalog` 裡用緊湊 Writer 寫條目再拼」：出貨檔的條目逗號、冒號後有空格，緊湊 Writer 做不出相同位元組。
  - Engine asset：`WriteCatalog`／`WriteContentManifest` 加 `CatalogLayout`（`Compact` 預設、`Lines`）。
  - AssetBuilder：刪 `EditCatalogText`、`ReadCatalogText`；`PlanCatalogEdits` 沒變不寫、有變 `WriteCatalog(…, Lines)`；`PlanCatalogEdits` 的 `root` 參數隨之拿掉。`Registration.cpp` 377 → 119 行。
- 改判定（測試）：
  - `RegistrationTests.cpp` 原本比「其他位元組不變」的案例（C2、C3、E1、E3、CRLF／tab、多筆、settings），改成比資料（`PlannedCatalog`）與 `Lines` 文字。緩掉的性質「手排的 catalog 排版照原樣」是使用者推翻 Q4 時放掉的；剩下的「沒變的 catalog 不寫」由新案例 `ImportTests`「a registration the catalog already has…」守。
  - 拿掉 E4（巢狀的 `path` 成員）、「Only the top-level assets array」、C6 的「文字不是 catalog」：守的是文字掃描的錯，掃描已不存在。
  - 新：「The repository's content roots write back byte for byte」走訪 `assets/*/`（2 個內容根），比對前去 `\r`（Windows checkout）；`Lf` 從 `AlignmentTests.cpp` 移到 `TestSupport.hpp` 共用。
- 突變：json 改 2 個的 `find`、加 3 個；asset 加 3 個；AssetBuilder 撤 3 個（守文字編輯）、加 2 個。本機相關 108 個：json 55（第一次 54，`jw-layout-inline-no-space` 的 `expect` 指錯斷言，改後 killed）、asset 19、AssetBuilder 34，全部 killed（`mutations-round7-p7-*.log`）。
- 本機全量 `cmake --preset test`、`ctest --preset test`（`cpu|shader`）：328／328（`p7/ctest.log`）。
- `d6abd6e54` 的 Linux 完整重跑 63／63 被修訂 5 取代。
- L1 第五次（`4751678f6`，[run 49060530794](https://github.com/yojinn-io/GYO-Engine/actions/runs/49060530794)）：三平台全過。
- Linux 相關突變（D184，`plan --scope changed-files`，`e301ee4cc..4751678f6`，主會話排主機；包裝程式 `limited_container_run_8x16.py` 讓 `docker info` 回 8 CPU／16 GiB，3 段各 2 CPU／4 GiB、`--network none`，seed 6 個 job）：137 條（asset_builder 34、audio_editor 27、asset 19、json 56、r0b3 1），`collect` 判 VALID，**127 killed、survived 0、build_failed 10**。10 條都是 json 的 `jw-oom-escapes*`：`replace` 用 `std::logic_error`，`Writer.cpp` 的 include 在 libstdc++（g++-14）看不到它（clang／libc++ 經 `<string>` 看得到，本機一直 killed；json 的完整突變過去只在本機跑過）。改用 `<new>` 的 `std::bad_array_new_length`（同樣接不到 `bad_alloc`，判定不變；同樣寫法的 `js-` 2 條一起改，`9fd7d797d`），本機 12／12、Linux 在同一個段的 volume 重跑 10／10 killed（`rerun-oom-linux.log`）。合計 **137／137 killed**。跑完 `clean`，無殘留。 和主會話條件的差：主會話說 seed 用 4 個 job，`container_run` 的 seed 平行度固定是「CPU − 2」，回 8 CPU 就是 6，已照實回報。重跑那 10 條時用 `docker run` 掛 `gyo-mut-asset-builder-1` 的 volume（容器 `gyo-mut-asset-builder-oom`、`--network none`、2 CPU／4 GiB），只把修好的目錄送進去，跑完還原；不是 `container_run` 的流程。


## AB-case-voxel（2026-12-13）

- 起因：使用者選工具交互模式 A（HANDOFF `v8-arch-gyo2-1213-tools-mode-a-499-ea`）。主會話把屬於 AssetBuilder 的四件事交給這張卡；子宣告 [`asset-builder-case-voxel-declaration.zh-Hant.md`](../architecture/target/v2/asset-builder-case-voxel-declaration.zh-Hant.md)，主會話核對後放行（第 6 節五點同意）。分支 `claude/gyo2-ab-case-voxel`（從 gyo2 `7ec182f42`），PR #513。
- S1 `PathAsStored`（`68051a6b1`）：
  - 共用的逐段走訪放 `src/common/PathAsStored.hpp`，每個 OS 只給「讀一段存的名字」：Windows `FindFirstFileExW`（`FindExInfoBasic`）的 `cFileName`、macOS `getattrlist(ATTR_CMN_NAME, FSOPT_NOFOLLOW)`、Linux 照寫的。
  - macOS 本機實驗（暫存區的小程式，非 repo）：libc 的 `realpath(3)` 回磁碟上的大小寫，但 Python 的 `os.path.realpath` 不回（照字面）；`getattrlist` 以錯的大小寫查連結回連結自己的名字，以 NFC 查 NFD 存的檔回 NFD。所以選 `getattrlist`：不跟隨連結、名字就是目錄存的。
  - 測試的期待值看卷實際分不分大小寫（先用 `Exists` 測），所以在分大小寫的卷上也成立。macOS 的 `AccessDenied` 案例用 `std::filesystem::status` 另外確認權限真的生效（root 或 ACL 下不生效時跳過）；第一版用 `if (stored) return` 跳過，`os-stored-error-as-missing` 會存活，改成獨立確認後 `REQUIRE_FALSE`。
  - 本機 macOS arm64：`gyo_os_tests` 93 案例過；突變 5／5 killed（`case-voxel/mutations-s1-os.log`，5 個都只在 darwin 跑）。Windows、Linux 的新程式本機沒編，靠 L1。
- S2 `CaseMismatch`（`652fba0b5`）：
  - 比的是磁碟上存的路徑的最後 N 段（N＝內容路徑的段數），逐位元組；內容根本身的拼法不比。一次列出全部不合的。
  - 查的位置：`ReadContentRoot`（`content.json` 與列出的 catalog，`import`／`build`／`check` 共用）、`build` 讀清單與轉換器讀的檔前、`check` 另外查全部 `source` 與 catalog 條目的路徑、`import` 查 `--path` 與引用的路徑。
  - 偏離子宣告第 4 節：「比較的純函式」沒有單獨的測試。它在 `ContentAccess.cpp` 的匿名命名空間，測試只經公開 API；比較在不分大小寫的卷（macOS 本機、L1 的 Windows 與 macOS）上被 `import`／`build`／`check` 的案例走到，Linux 上那些案例斷言不誤報。
  - 突變 7／7 killed（`mutations-s2-asset_builder.log`，都只在 darwin 跑：Linux 卷分大小寫，拼錯的名字根本開不了，突變改不了結果）。
- S3 引用一起 `import`（`d31e9a668`）：
  - loader 表加 `VoxelMapLoader`、`VoxelRegionLoader`；`CheckAsLoaded` 回宣告的引用。`asset_builder_core` 私下連 `GYO::VoxelMap`。
  - 走訪：廣度優先、用內容路徑去重；每個引用先查目的地條目（同型別沿用、別的型別拒絕），沒有就做 id、查撞名、讀來源、用它自己的 loader 讀一次。
  - 匯入檔本身就在內容根時（`copied` 為 false）仍要過 `ReplacesKeptFile` 的檢查：登記它就是可能換掉別人的那一步。引用則是位元組相同就不複製、不檢查。
  - 測試（`ImportTests.cpp` 的 `AB-refs` 6 案例、`OperationsTests.cpp` 的 `[ab-ops-import-refs]`）：repo 的 `biome` 地圖（1 個 region）一起複製並登記、已登記的路徑沿用 id（同位元組不複製；不同位元組拒絕）、別的型別或 id 被佔用時拒絕、缺檔進 `unresolved`、region 讀不開時拒絕、`skinned_bar.fbx` 的 `textures/paint.png` 以 `image` 登記（`textures` 關掉時不帶）。
  - 偏離子宣告第 4 節：`BadReference` 進 `unresolved`、遞迴去重沒有測試與突變。Engine 的 loader 從現有 fixture 宣告不出那種引用（voxel 地圖契約拒絕重複或往上走的 region 檔名；模型 fixture 只有一張資料夾內的貼圖），寫在 `tests/asset_builder/mutations.json` 的說明裡。
  - 突變 11／11 killed（`mutations-s3-asset_builder.log`）；`find` 被這次改寫的既有 2 個（`tools-ab-import-format-unchecked`、`tools-ab-case-import-unchecked`）改 `find` 後重跑 2／2 killed（`mutations-s3-stale-rerun.log`）。
- S4 拿掉 `voxel.catalog`：操作表那一列、`Catalog`、`CatalogName`、CLI 的 `catalog` 命令與說明、它的測試。CLI 測試改成 `catalog` 回 2（不是命令）；操作測試確認表裡沒有 `voxel.catalog`。`voxel_map_editor` 的突變目錄沒有守 `Catalog` 的條目。`shell-declaration.zh-Hant.md` 那一列改成註明已拿掉。
- S5 文件：`asset.zh-Hant.md` 四處（「工具寫 catalog」→ AssetBuilder）、`os.md`（`PathAsStored`）、`asset-builder.zh-Hant.md` 第 2.1、2.3 節、總宣告第 0、5 節。
- 純淨 Code Review（`pure-code-reviewer`，**Opus／high**：12-13 起 Fable 全停；範圍只給 `9e4e36e96..HEAD` 的程式，報告在 `case-voxel/` 外的子代理紀錄）13 項，處理：
  - 改（1）推出的 id 不是一對一（`regions/a.json` 與 `regions/a.bin` 都是 `….regions.a`），同一次匯入裡撞名時只登記一筆、另一個檔成孤兒：走訪記下已推出的 id，撞名是 `InvalidRegistration`。測試用 `sample_map`（兩個 region）改檔名重現。
  - 改（2）`build` 不查輸出的拼法：資料夾拼法不同時寫進別的拼法、catalog 登記的卻是另一個。輸出路徑在轉換前一起查（`check` 的清單照舊一次列全部，`CheckSpelling` 去重）。新測試「輸出被改拼法」。
  - 改（3）推不出 id 的兩種原因（在資料夾外、id 不合規則）原本都說「在資料夾外」：分開說。沒有 fixture 能造出後者（voxel 的檔名規則只收小寫；模型 fixture 的貼圖名固定），沒有測試。
  - 改（4a）已登記的引用在匯入來源旁邊找不到時，改讀內容根裡的那個檔（原本列進 `unresolved`）。（4b）已登記的引用用那個條目本身（含 `settings`）去讀。4b 沒有 fixture（被引用又有設定的型別目前沒有），沒有測試。
  - 改（10）匯入檔與引用分成兩個變數，`Follow` 回結果結構，不再用指標比較。
  - 改（12）引用失敗的理由照 `ReferenceFailureCode` 分別寫。
  - 改（13）Windows 萬用字元改成在走訪前對根之後的整條路徑查（原本不存在的段之後不查），測試加 `missing/a*.txt`、`a*/ab.txt`；macOS `getattrlist` 的回答加界限檢查、緩衝大小改成具名常數。
  - 不改（5）把拼法檢查收成一個內容根存取閘道：`ReadContentRoot`、清單、轉換器讀檔、匯入的寫入目的地是四種不同的進入點，收成一個要把 `FileCache` 改成內容根唯一入口，超出這份子宣告；`content.json` 或 catalog 拼錯時 `check` 先停，是因為讀不到 catalog 就列不出條目。
  - 不改（6）`PathAsStored(base, relative)`：和同一組的 `MakeAbsolute`、`ResolvedPath` 一樣收整條路徑；段數不變寫在契約裡並有測試。逐段查根的成本沒有量到問題。
  - 不改（7）Windows 拒絕 `\\?\`：`os.md` Design Invariant 5（結果不含 namespace 形式）。
  - 不改（8）Windows 上 `Platform::StoredName` 的空殼：`Platform.hpp` 開頭已寫明 Windows 的步驟留空、只實作 `UserDataBase`，照既有慣例。
  - 不改（9）Linux 照字面：主會話的指示「Linux 照字面」（子宣告第 1 節）。ext4 casefold 等卷上查不到拼法差，記在這裡。
  - 不改（11）用 Engine 的 `AssetLoaderRegistry` 取代型別分派：它是 store 的註冊介面，沒有「不經 store 讀一段位元組」的函式；工具這邊只是 Engine loader 的對照表。
  - 突變：加 `tools-ab-refs-made-id-twice`、`tools-ab-refs-kept-sought-in-inbox`、`tools-ab-case-outputs-unchecked`（darwin）；改寫造成 `find` 失效的 5 個改 `find`；2 個的 `expect` 改指真正抓到它的斷言。相關 22／22 killed（`mutations-review-fixes.log` 19 個＋`mutations-review-fixes-rerun.log` 3 個），os 的 5 個重跑 5／5（`mutations-review-fixes-os.log`）。Windows 萬用字元與 macOS 界限檢查沒有加突變：前者本機跑不到，後者正常的回答走不到。
- S6 驗證（HEAD `4438bfa21`）：
  - 本機全量 `cmake --preset test`、`ctest --preset test -L "cpu|shader"`：328／328，建置 0 個警告（`case-voxel/ctest.log`、`build.log`）。第一次全量跑到一半時，我在同一個建置目錄重建了修正後的測試，那一次停掉作廢，修正後重跑。
  - L1 第二次（[run 49078623632](https://github.com/yojinn-io/GYO-Engine/actions/runs/49078623632)）三平台全過；第一次（49077397448，`2c23b4d6e`）被新的 dispatch 取消。Windows 的 `tests.xml`：`gyo_os_tests` 92 案例、`gyo_asset_builder_tests` 65 案例、`gyo_voxel_map_editor_tests` 105 案例全過；Windows 卷不分大小寫，所以 `CaseMismatch` 那幾個案例在那裡實際比到。
  - Linux 相關突變（D184，`plan --scope changed-files`，`9e4e36e96..4438bfa21`，主會話排主機；包裝程式 `limited_container_run_8x16.py`，3 段各 2 CPU／4 GiB、`--network none`）：選出 102 條，Linux 上跑 60 條，`collect` 判 **VALID**，**60／60 killed**（os 27、asset_builder 23、voxel_map_editor 10），survived、wrong_failure、stale 都是 0；42 條是 darwin／Windows 專屬而 skipped（darwin 的在本機跑過）。跑完 `clean`，以 label 確認容器與 volume 都沒有殘留；主機上別的容器沒有碰（`case-voxel/linux/`）。

## AB-bake（2026-12-13～14）

子宣告 `docs/architecture/target/v2/asset-builder-bake-declaration.zh-Hant.md`（#515）。Q-BK-1＝A（使用者「照建議」，HANDOFF `v8-arch-gyo2-1213-ab-bake-qbk1-a`）、Q-BK-2＝A（主會話判）、動工前核准（使用者「照建議」，HANDOFF `v8-arch-gyo2-1213-approve-ab-bake-start`，範圍＝`a87570021`）。

### 做了什麼

- **S1 OS 層 `Process::Run`**：POSIX `posix_spawnp`，stdout 與 stderr 以 `adddup2` 接到同一條 pipe、stdin 開 `/dev/null`，讀到 EOF 再 `waitpid`。pipe 兩端 close-on-exec：Linux `pipe2(O_CLOEXEC)`，macOS 沒有 `pipe2`，`pipe` 後再設 `FD_CLOEXEC`（步驟放在 `Platform::OpenPipe`）。Windows 照 SDL3 `join_arguments` 的規則組命令列（含 `.bat`／`.cmd` 的 `^` 跳脫），`CreatePipe`、`NUL` 當 stdin。命令先由 `Detail::CheckCommand`（`common/Paths`）查：空命令、NUL → `InvalidPath`，非 UTF-8 → `InvalidEncoding`。`output` 擲出例外時先關讀端、再收子程序，不留殭屍。
  - **宣告外多做的一點**：Windows 用 `PROC_THREAD_ATTRIBUTE_HANDLE_LIST`，只讓 pipe 與 `NUL` 兩個 handle 給子程序。SDL3 沒這樣做（`bInheritHandles=TRUE`，其他執行緒當下持有的可繼承 handle 也會漏給子程序）；這是 Raymond Chen 寫過的成熟做法，代價是十幾行。介面不變。
  - 測試用小程式 `gyo_os_run_probe`（`tests/common/os/RunProbe.cpp`）。`big` 在背景執行緒寫，20 秒內沒寫完就以 9 結束：「先等再讀」的錯在測試裡變成明確的失敗，不會卡到逾時（突變執行器把逾時算作沒抓到）。
- **S2 建置層**：`Processed.cached`；`assemble_runtime.py --report`（開頭先刪、成功失敗都寫，寫不出報告回 1）；`gyo_finalize_content` 為有內容的產品寫 `bake.json`，只有產品自己的內容目標帶 `--report`（stage 與 `install` 不帶）。多設定的產生器加 `--config <第一個設定>`。
- **S3 AssetBuilder `asset.bake`**：`Bake.hpp`／`Bake.cpp`，`ErrorCode::NotConfigured`（CLI 3）、`BakeFailed`（CLI 5），`FileAccess::RemoveIfPresent`。
  - **宣告沒寫到、實作時補的**：`bake` 在跑命令前先刪 `report.json`。只靠組裝開頭刪不夠：處理器本身編不過時 cmake 沒跑到組裝，上一次的報告留著，會被當成這一次的。
  - **`product` 可省略要列目錄**：Engine 沒有列目錄的公開函式；照 `tools-use-engine-base` 不在工具自寫，問主會話（A：OS 層加 `ListDirectory`，推薦；B：必填；C：建置層多寫一份產品清單）。12-14 使用者選 A（「加」，HANDOFF `v8-arch-gyo2-1214-list-directory-a`）：`OS::Files::ListDirectory` 只列一層、名字照 UTF-8 位元組排序；POSIX `opendir`／`readdir`、Windows `FindFirstFileExW`（原生 API，照 #403 的前例）。`bake` 沒給產品時照它找 `content/*/bake.json`，恰好一個就用，否則 `NotConfigured` 列出可選的。
  - **FileWatch 內部的列目錄不改用 `ListDirectory`**（主會話要求「能共用就共用，不能就寫明原因」）。查了三處：
    - `common/FileWatch.cpp:58`（變了的資料夾重掃）與 `common/PollingFileWatch.cpp:70`（輪詢的整棵樹）都是 `recursive_directory_iterator`，每一項要看是不是一般檔，輪詢還要讀修改時間與大小。`ListDirectory` 只回名字、只列一層；改用它要自己遞迴、每個名字再 `Stat` 一次，系統呼叫變多，而且 `Stat` 跟著連結走，分不出連結。
    - `sys/linux/FileWatch.cpp:69`（為每個子資料夾加 inotify 監看）是一層的，最接近，但它要「是資料夾而且不是連結」：同樣需要不跟著連結的種類，`ListDirectory` 沒有、`Files` 也沒有不跟連結的 `Stat`。
    - 三處都用 `skip_permission_denied`：讀不了的資料夾略過、不算錯；`ListDirectory` 照 AGENTS §1-9 回 `AccessDenied` 讓呼叫端決定。這點呼叫端可以自己處理，不是阻礙。
    - 結論：阻礙是「每一項的種類（不跟連結）」。若之後 `ListDirectory` 回每一項的種類（像 Rust `read_dir` 的 `file_type`、Godot `DirAccess::current_is_dir`），Linux 那處就能共用；這次照使用者定的「只回名字」，不擴大介面。
- **文件**：`os.md`（`Run`）、`asset.zh-Hant.md` 第 10 節〈報告與入口〉、`asset-builder.zh-Hant.md` 第 2.5 節與結束碼。

### 突變（本機 darwin，D184 只跑相關）

- os（`docs/architecture/plans/os-subsystem/scripts/mutations.json`）：`os-run-stderr-apart`、`os-run-wait-before-read`、`os-run-exit-dropped`、`os-run-missing-not-found`、`os-list-unsorted`、`os-list-dots-kept`，6/6 killed。`os-run-backslash-before-quote`、`os-run-quote-unescaped` 只在 Windows，本機與 Linux 都會被跳過（Windows 的引號由 L1 的 `OS run passes every argument*` 測試確認）。
- 建置層（`tests/common/assembly/mutations.json`）：`ab-report-cached-never`、`ab-report-only-on-success`、`ab-report-old-kept`，3/3 killed。
- AssetBuilder（`tests/asset_builder/mutations.json`）：`tools-ab-bake-report-unread`、`tools-ab-bake-failure-taken`、`tools-ab-bake-stale-report`、`tools-ab-bake-any-product`，4/4 killed。第一次跑時 `cases` 寫成 `[[]ab-bake[]]…`（以為 doctest 的篩選會把 `[` 當萬用字元），執行器回 `no_case`、一條都沒跑；改成 `*ab-bake] …*` 後，逐條先用 `--count` 確認各選到 1 個案例再重跑。
- 證據：主 checkout `build/evidence/v8-arch-gyo2-asset-builder/bake/mutations-darwin*.log`。

### 本機驗證（darwin，head 是這次的提交）

- 全量建置 0 個警告；`ctest -L "cpu|shader"` 328/328 通過（`build/evidence/v8-arch-gyo2-asset-builder/bake/full-ctest.log`）。
- 加 `bake` 後，`[ab-ops-schema]` 原本寫死「操作表有 3 個、`bake` 不是命令」，照新的操作表改成 4 個、`bake` 是命令（用 `bake-all` 當不是命令的例子）；CLI 測試原本把 `bake` 當未知命令，同樣改用 `bake-all`。這是規格的變更，不是放寬判定。
- 實際跑一次（`bake-real.log`）：`gyo_asset_builder bake build/target/_build/test --product object_fps_pvp` → `copied    218 files without a processor`、結束碼 0（`test` 預設沒有登記處理器，所以全是原樣複製）；不給 `--product` → `NotConfigured: … (products: object_connect, object_fps_pvp)`、結束碼 3。
- 第一次建置漏了 `Bake.cpp`：configure 讀 `CMakeLists.txt` 之後我才加進去，產生的建置檔比我的修改新，ninja 不重跑 configure；touch 改過的 CMake 檔後重建。

### 純淨 Code Review（12-14，Opus／high；Fable 暫停，所以不是別的模型）

範圍 `f2d323d2b..76fb8da61` 的 engine／tools／tests／build，排除文件與突變目錄。11 項，處理如下：

- **1 高 Windows 反斜線規則錯（修）**：SDL3 `join_arguments` 只加倍緊接引號的那一個反斜線；MSVC 是一串 N 個接引號時整串變 2N（加引號的參數結尾同樣）。照抄 SDL3 把它的錯一起搬來了。先用 Python 照 MSVC 的解析規則模擬，舊寫法有 4 個案例回不來（`two\\"quote`、`C:\my dir\\` 等）、新寫法 0 個；測試加這兩個參數；Windows 只能由 L1 跑。突變 `os-run-backslash-before-quote`、`os-run-quote-unescaped` 改成針對新寫法。
- **2 中 `waitpid` 失敗被當成 exit 0（修）**：`SIGCHLD` 被忽略時系統自己收掉子程序，`waitpid` 回 `ECHILD`，`status` 留在 0，`Run` 說「以 0 結束」，`bake` 會當成功。先寫測試（`SIGCHLD` 設 `SIG_IGN` 後 `Run` 要回錯誤），確認現在失敗，再改成 `IOFailed`。突變 `os-run-wait-failure-taken`。
- **3 中 其他執行緒的子程序繼承寫入端（修一部分）**：macOS 的 `pipe` 與 `FD_CLOEXEC` 之間、Windows 的可繼承 handle 從建立到 `CreateProcessW` 之後關閉之間，別的執行緒啟動的程式會拿到寫入端，讀取端等不到結尾。`Run` 從建 pipe 到關掉父程序的寫入端加一把程序內的鎖（Rust std 在 Windows 也是全域鎖），`Run` 之間不會互相繼承；程序裡別的東西在這個空檔啟動程式仍可能繼承，寫在 os.md。沒有測試：要兩條執行緒卡在同一個空檔，不穩定的測試不加。
- **4 中 `.bat`／`.cmd` 跳脫不完整（修，和核准的文字不同）**：`%VAR%` 會被 cmd 展開，加引號又加 `^` 會多出 `^`。cmd 的規則沒有跳脫能讓每個參數照原樣到達（2024 BatBadBut），Rust 對跳脫不了的參數回錯誤。`Run` 的契約是「照原樣傳到程式」，所以 `.bat`／`.cmd` 直接拒絕（`Unsupported`），要跑批次檔的呼叫端自己組 `cmd /c`。`bake` 的命令是 cmake，不受影響。子宣告第 0 節記下，交主會話確認。
- **5 中 報告位置兩邊各自寫死（修，和核准的文字不同）**：`bake.json` 加 `report`（絕對路徑），工具照它讀。測試的報告移到 `reports/sample.json`（不在 `bake.json` 旁邊），突變 `tools-ab-bake-report-beside` 讀旁邊的就會失敗。`product` 欄位留著：沒給 `--product` 時它是資料夾名以外的同一個值，讀不讀不影響；拿掉要再改已核准的格式，不值得。
- **6 中 多設定產生器固定用第一個設定（不修）**：子宣告第 5.2 節已核准「用第一個設定，寫進命令」；Ninja（單一設定）不受影響，gyo2 的 L1 與本機都是 Ninja。要選設定時再讓 `bake` 收 `--config`，記在後續。
- **7 中低 `result` 是字串、和 `cached` 重疊（修一半）**：工具端改成列舉 `BakeResult`，報告裡不是四種之一的值不讀（`BakeFailed`），突變 `tools-ab-bake-any-result`。四種值本身照核准的第 5.2 節不改。審查說得對：處理後命中快取時 `result` 是 `cached`，保留原檔而命中快取時 `result` 仍是 `kept`、只有 `cached` 欄是 true（`assemble_runtime.py` `report_entries`），同一件事有兩種寫法；但改成「`result` 三種＋`cached` 正交」是改已核准的資料格式，`cached` 欄本身已經能分，所以記在後續、這批不動。
- **8 低 `RunExit` 兩個 optional（不修）**：Rust `ExitStatus` 也是 `code()`、`signal()` 兩個 `Option`；第 2 項改成錯誤後不會兩個都空。
- **9 低 重複與寫死的數字（修一半）**：欄寬 `9` 改成 `"processed"` 的長度，`copied` 那行用同一個函式。errno 對應的重複不在這批收斂（`Files`、`FileWatch` 已有各自的，合併要動既有的程式），記在後續。
- **10 低 一個名字不是 UTF-8 整個目錄讀不了（不修）**：使用者定的形狀是「名字排序、錯誤用 Result」；逐項回錯誤會改介面。`content/` 是建置層寫的資料夾。
- **11 低 其他**：舊報告刪不掉時 `assemble_runtime.py` 會丟 traceback（修：`parser.exit(1, …)`，突變 `ab-report-old-kept` 的 find 跟著改縮排）；只攔 `ValueError`／`OSError`（不修：其他例外是組裝的程式錯誤，照 AGENTS §1-9 不當成可回報的失敗）；`--product` 沒驗格式（不修：工具只讀那個資料夾裡的 `bake.json`、執行的是建置層寫的命令，`../x` 讀不到別的東西就是 `NotConfigured`；誤用不加守衛）；沒有逾時（不修：子宣告第 5.1 節 YAGNI，Godot `OS::execute` 也沒有）；`NotConfigured` 與讀寫失敗共用結束碼 3（不修：是既有的結束碼表，第 2.5 節已核准）。
- 審查修正後的突變（本機 darwin，`mutations-darwin-review*.log`）：os 的 `Run` 5 條（含新的 `os-run-wait-failure-taken`）、建置層 `ab-report-old-kept`、AssetBuilder 6 條（含新的 `tools-ab-bake-report-beside`、`tools-ab-bake-any-result`）全部 killed。過程中三條先沒算 killed：`os-run-wait-before-read` 因 `Reap` 改回 `Result` 而編不過（replace 改成 `(void)Reap(child);`）；`tools-ab-bake-any-product` 是測試的第二個產品的 `bake.json` 少了 `report`，被當成讀不了而不是「兩個產品」（測試補上 `report`，expect 指到 detail）；`tools-ab-bake-report-beside` 的 expect 寫成 `REQUIRE\( baked \)`，doctest 印的是 `baked.has_value()`。都是先手動套用突變看實際的失敗行再改。

### L1 49132993946（`ca69a594f`）：Windows 的輸出比對失敗

- linux-x64：只有 `object_fps_pvp.client.4`（已登記的 depart-shot 偶發），`gyo_os_tests`、`gyo_asset_builder_tests` 都通過。macos-arm64 綠。
- windows-x64：`gyo_os_tests` 的 `OS run passes every argument…`（RunTests.cpp:109）與 `gyo_asset_builder_tests` 的三處輸出比對失敗。doctest 印出的兩邊看起來一樣，差在看不見的字元：兩個測試用的小程式（`RunProbe`、`BakeProbe`）的 stdout／stderr 是 CRT 的文字模式，`\n` 寫成 `\r\n`。`Run` 的契約是位元組照原樣交出（不轉換），所以錯的是小程式不是 `Run`：兩個小程式在 Windows 把 stdout／stderr 設成 `_O_BINARY`。測試的期待值不改。參數本身（含新的反斜線規則的兩個案例）在 Windows 都照原樣到達（`9:two words`、`11:two\\"quote`、`11:C:\my dir\\` 等，兩邊相同）。
- 這個問題從 S1 就在：之前沒有 Windows 的 L1 結果（`76fb8da61` 那次被我取消）。

### L1 49711025604（`440afb646`）：三平台都是 `os.boundary_guard`

- 上一次的修法在 `tests/asset_builder/BakeProbe.cpp` 加了 `fcntl.h`、`io.h` 與 `#if defined(_WIN32)`；OS 專屬的碼只准放在 `tests/common/os`（os.md 的 R1／R2），守衛擋下。我只跑了相關的測試、沒跑全 ctest，所以本機沒抓到。
- 改法（主會話同意）：`BakeProbe` 不放 OS 專屬碼，改成照原樣寫出每段文字、不寫換行；測試的輸入與期待值用 `;` 當分隔（例 `"building;assembling;"`），比對仍是完全相等，判定沒有放寬。`RunProbe` 在 `tests/common/os`，保留 `_O_BINARY`。
- 沒選的：加進允許清單（ratchet 只該縮小）；為測試小程式新增「把標準輸出設成二進位」的 OS 公開介面（太大，也碰到停止條件「第三個新公開介面」）。
- 本機：全量建置 0 警告、`ctest -L "cpu|shader"` 328/328（含 `os.boundary_guard`；`full-ctest-l1fix.log`）。

### L1 與 Linux 突變（`c6eaf450b`）

- L1 run 49721024119：macos-arm64、windows-x64 第一次就綠；linux-x64 只有 `object_fps_pvp.client.4`（ClientTests.cpp:7672，已登記的 depart-shot 偶發）失敗，只重跑失敗的 job 後綠，CI gate 綠。Windows 的 `Run`（新的反斜線規則、`.bat`／`.cmd` 拒絕）與 `ListDirectory` 在這裡第一次通過。
- Linux 突變（`container_run.py`，D184 changed-files，`046638f16..c6eaf450b`，106 條）：seed 4 CPU／8 GiB、`--seed-jobs 4`，2 段各 2 CPU／4 GiB（主會話排的時段；當時主機另有 kernel-follow-target 2 段共 4 CPU，合計 ≤16）。VALID：69 條全部 killed、0 存活，37 條只在 Windows／macOS（在 Linux 照規則跳過；`os-run-*` 的兩條 Windows 引號由 L1 的參數測試確認）。結束後 `clean`。證據：主 checkout `build/evidence/ab-bake/summary.txt`。

## AB-items（2026-12-16～）

子宣告 `asset-builder-items-declaration.zh-Hant.md`；Q-IT-1＝A 與動工前核准（使用者「照建議，都核准」，HANDOFF `v8-arch-gyo2-1216-approve-521-522`）；第 5.4 節主會話判 `ResolveReferencePath`。PR #522。

### 做了什麼

- **S1 清單的 `{id}` 樣板**（`Manifest.hpp/.cpp`）：`BuildOutput::PerRecord`、`Expanded`、`CheckExpanded`。讀清單時 `id` 與 `path` 要都有或都沒有 `{id}`，換進樣本 `x` 後照原規則查（錯誤照原文寫，不寫樣本）。AssetBuilder 自己的檔（`content.json`、清單、紀錄）不可當輸出路徑或來源。轉換器的 `OutputFormat::perRecord` 和清單不合回 `InvalidManifest`（`Build.cpp` 的 `CheckOutputs`）。展開後的輸出在 `Build` 裡逐一查規則、比不重複（`Taken`：這次不建的 build 的固定輸出、紀錄裡它們的輸出、`--source` 時清單已拿掉的來源的紀錄）、查拼法。
- **S2 產生紀錄與拿掉**：`OutputRecord.hpp/.cpp`（`gyo.asset_build_outputs` v1，`Layout{indent 2, lines 4}`，一個輸出一行）。`MakePlan` 讀紀錄 → 算新紀錄（清單的順序；`--source` 時清單已拿掉的來源留在後面）→ 不再產生的輸出逐一判斷（子宣告第 5.6 節）。catalog 拿掉項目做在 `ContentWrite` 的 `PlanCatalogEdits(…, removals)`，不在公開的 `Registration`（只是整份寫回前改資料，`Registration` 的請求介面不必變）。`WriteContent` 多一段刪檔，讀回時確認檔已不在。紀錄在最後寫、有變才寫。`KeptFiles` 加紀錄檔。
- **S3 `gyo.item_db` 轉換器**（`converters/ItemDb.cpp`）：文件規則照物品編輯器（`ItemDocument.cpp`、`ItemRecord.cpp`：可省略的成員寫 `null` 當沒寫、`weapon` 不可空、`ground_size` 有限、`color` 在 [0, 1]）；遊戲規則照 `ItemDefinition.cpp`、`EquipmentSlotsJson.cpp`、`PvpWorld.cpp` `LoadItems`。輸出用 `Json::Writer`，`ground.size`、`look.color` 以 `WriteValue` 照原文寫。
- **S4 對齊測試**（`ItemAlignmentTests.cpp`，連 `object_fps_pvp_logic`）：#502 的 fixture 複製到 `tests/asset_builder/fixtures/items.item_db.json`，武器表、武器檔、角色檔從出貨內容複製；正向比 `ParseItemList`、`ParseItem`、`ParseItemLook`；反向 22 條＋空的物品表。
- **既有測試的期待值變更**（`BuildTests.cpp` AB-4、AB-DI3，`OperationsTests.cpp` `[ab-ops-check]`）：第一次 `build` 多寫 `asset_build.outputs.json`，`check` 的資料多 `stale`、`record_outdated`。這是子宣告第 5.6、5.7 節的新行為，不是為了讓測試過而改測試。

### 和子宣告不同的地方（卡片判）

- 第 5.3 節「`color` 照 float 判」沒做：文件規則（double 在 [0, 1]）成立時 float 一定也在 [0, 1]，遊戲那條檢查不會失敗；寫了是殺不死的突變。物品表的路徑、武器的相對路徑也不另照遊戲的 `ContentPath` 查：內容路徑在某個資料夾底下的那一段本身就是內容路徑。
- 第 5.7 節：`CheckReport` 多一項 `recordOutdated`（紀錄不是 `build` 會寫的，例：沒有紀錄）。不報的話，紀錄被刪掉時 `check` 說一致，下次就不會拿掉該拿掉的。
- 第 5.6 節：紀錄指到 AssetBuilder 保留的檔（來源、catalog、別的資產的檔）時拒絕刪，沿用 `ReplacesKeptFile`（碼名寫「replace」，意思是「會毀掉保留的檔」）。
- 架構頁 AB-DI3 的寫入順序加了「刪不再產生的產物、產生紀錄」：DI 是合併前核准定稿的文字，這次的改動在子宣告核准的範圍內，合併前交主會話一起看。

### 改判定的檢證

**一、放寬：清單的輸出 `id`、`path` 可以寫 `{id}`**（`Manifest.cpp` `ReadOutput`）。AB-core 時：
- `{`、`}` 不合 asset id 的規則（`[a-z0-9._-]`），id 寫 `{id}` 的清單整份拒絕；
- 內容路徑的規則不擋 `{`、`}`（`ContentPath.cpp` 只擋控制字元、`\`、`:`、空段、`.`、`..`），所以 path 寫字面 `{id}` 的清單是接受的。

（檢證者指正，原本寫成兩邊都不合。）

1. 守的性質：遊戲讀到的每個輸出 id 是 asset id、每個路徑是 asset 的內容路徑，彼此不重複，也不蓋掉來源或 AssetBuilder 保留的檔。
2. 放寬的面：讀清單時，id 與 path 兩邊都有 `{id}` 的輸出不再拒絕。真正寫出的 id 與路徑在讀清單時還不知道。
3. 收緊的面：只有一邊有 `{id}` 拒絕。其中「只有 path 有 `{id}`」在 AB-core 是合法的清單（路徑裡的字面大括號），現在拒絕，會讓這種舊清單不再能用（repo 裡沒有這種清單）；樣板換進樣本 `x` 後必須合規則（形式錯的樣板在讀清單時就擋下）；轉換器宣告的「每筆一份」和清單不合拒絕；`asset_build.outputs.json` 不可當輸出或來源。
4. 放寬的性質由別的判定守住：
   - `build` 時，每個展開的輸出經 `CheckExpanded` 照原規則再查一次；
   - 經 `Taken` 和輸出、來源比不重複；
   - 經 `KeptFiles` 不蓋掉保留的檔；
   - 經拼法檢查和磁碟上的檔比大小寫。
   以上任一不過，什麼都不寫。遊戲讀到的只有展開後的值，所以第 1 點在寫出前仍成立。
   - 例外（第二輪純淨審查 6，接受）：`--source` 時，範圍外、從沒建過的 build，它的每筆一份輸出不在比對裡（不轉換範圍外的 build），要到全量 `build` 才比到。範圍外已建過的，照紀錄比。
5. 根據與證據：`ManifestTests.cpp` 的 `AB-items:` 五條（從「a per-record output has {id}…」到「…an expanded output is held to the manifest's rules」）；`ItemDbTests.cpp` 的 `a record whose expanded id or path the manifest does not take is refused, naming the record`；突變 `tools-ab-template-one-side`、`tools-ab-expanded-unchecked`、`tools-ab-expanded-taken`（結果見下方「突變」）。

**二、既有測試的期待值多一項，不是放寬**：`BuildTests.cpp` 的 AB-4、AB-DI3 與 `OperationsTests.cpp` 的 `[ab-ops-check]`。`written` 多 `asset_build.outputs.json`，`check` 的文字與資料多紀錄那一行、`stale`、`stale_entries`（第二輪加）、`record_outdated`；判定仍是整串相等，原本比的每一項都還在。

**三、放寬：紀錄證明是搬移時，id 指著別的路徑不再拒絕**（`Build.cpp` `Reconcile`；兩份審查後加，草案 AB-DI6 補充）。AB-core 時，catalog 的 id 指著和清單不同的路徑，一律 `CatalogMismatch`。
1. 守的性質：AB-DI6——作者改過的 catalog 不替作者改；catalog 只由作者或 AssetBuilder 照清單登記。
2. 放寬的面：同時符合三個條件時，原地改那個項目的 `path`，不拒絕。
   - catalog 的 id 正指著產生紀錄記的舊路徑；
   - 那筆紀錄在這次的範圍內、這次不再在那個路徑產生；
   - 這次產生的輸出在新路徑持有同一個 id。
3. 收緊的面：
   - 搬移時型別仍要相同（和不搬時同一個檢查，排在路徑之前）；
   - 新路徑在 catalog 屬別的 id 仍拒絕；
   - 持有那個 id 的是這次範圍外的 build（`--source`，id 從這個 build 搬到別的 build）時拒絕（`InvalidManifest`），要作者跑全量 `build`。
     - 檢證者找到：`6cfeb5ce3` 在這種情況會刪掉舊檔，catalog 卻仍指著它。下一個 commit 修正，附測試與突變。
     - 同一個測試的全量 `build` 又找到一處：舊路徑這次由另一個 id 接手時被拒。原因是搬走的項目仍被當成持有舊路徑。
     - 改法：路徑檢查與 `KeptFiles` 把搬走的項目當成已讓出路徑；`PlanCatalogEdits` 逐一套用請求；搬移排在最前。
4. 放寬的性質由別的判定守住：
   - 不在紀錄裡的路徑差異照舊拒絕：AB-5 的「the id registered at another path」SUBCASE 沒改，仍是 `CatalogMismatch`。搬移時，catalog 的路徑必須等於紀錄的路徑（`PlanRemovals` 設 `move` 的條件、`Reconcile` 比 `removal.path`），否則走同一個拒絕。
   - 「a catalog an author changed is not changed for them」守的是沒有輸出持有 id、不搬移的分支（檢證者指正）。「搬移＋作者改過路徑」由上一點的同一段程式擋，沒有專門的測試。
   - 前提，不是程式判定：紀錄只由 AssetBuilder 寫（AB-DI7 草案）；作者手改紀錄不在保證內。
5. 根據與證據：
   - 測試：`ItemDbTests.cpp` 的 `a manifest whose per-record path changes moves the files and the entries, as they were written`、`an entry whose type an author changed is refused whether its path moves or not`；`BuildTests.cpp` 的 `AB-5: the manifest and the catalog disagreeing…`。
   - 突變：`tools-ab-manifest-catalog-mismatch-updated`、`tools-ab-stale-catalog-path-unchecked`、`tools-ab-moved-entry-type-unchecked`、`tools-ab-moved-entry-rewritten`、`tools-ab-moved-out-of-scope`、`tools-ab-moved-path-still-taken`、`tools-ab-moves-not-first`、`tools-ab-moved-file-kept`、`tools-ab-catalog-requests-apart`。
   - 測試另有：`an id moved to a build --source leaves out is refused; every build moves it`。

**四、放寬：換 id 時，舊 id 剛拿掉的路徑可以給新 id**（`Build.cpp` `Reconcile` 的 `takenOut`、`PlanRegistrations` 的 `own`、`PlanCatalogEdits` 對拿掉後的內容規劃；檢證者指出這一節漏列）。AB-core 時，路徑在 catalog 屬別的 id → `CatalogMismatch`；會蓋掉別的資產的檔 → `ReplacesKeptFile`。
1. 守的性質：AB-DI6（catalog 不替作者改）；不蓋掉別的資產的檔。
2. 放寬的面：同時符合兩個條件時，不再拒絕：舊 id 拿掉，新 id 登記在同一個路徑，檔由新輸出覆寫。
   - 那個路徑的舊 id 是紀錄記的、catalog 也正指著那裡；
   - 這次沒有輸出持有那個舊 id。
3. 收緊的面：無。
4. 由別的判定守住：
   - 沒有紀錄時照舊拒絕：AB-5「the path registered under another id」。
   - catalog 和紀錄不一致時拒絕：「a catalog an author changed is not changed for them」的「the path is registered under another id」。
   - 紀錄的前提同第三項。
5. 根據與證據：
   - 測試：`ItemDbTests.cpp`「a manifest whose per-record id changes registers the files under the new ids, and nothing else」。
   - 突變：`tools-ab-stale-entry-in-the-way` 證明放寬生效；`tools-ab-stale-catalog-path-unchecked` 守不一致的分支。

### 突變（第一輪，darwin，`d10c2ae5d`）

83 條：80 killed、survived 2、wrong_failure 1（log：主 checkout `build/evidence/v8-arch-gyo2-asset-builder/items/mutations-darwin.log`；`CMAKE_BUILD_PARALLEL_LEVEL=4`，主會話 12-16 收斂並行數）。

- `tools-ab-items-broken-weapon-read`（wrong_failure）：其實有殺到。讀不到的武器檔往下走，變成「武器不在表裡」（`GameRule`），失敗發生在錯誤碼的 `CHECK`，不在 expect 寫的 `REQUIRE_FALSE`。expect 改成錯誤碼那一行。
- `tools-ab-check-stale-unreported`（survived）：等價突變。`stale` 不空時，下一版紀錄一定少掉那些輸出，所以 `recordOutdated` 必為真，`UpToDate` 照樣是假。從目錄拿掉；`UpToDate` 的寫法不改，它說的是「沒有要改的」。
- `tools-ab-stale-source-other-removed`（survived）：持有集合算了兩份，同一件事守兩次，把這條突變蓋住了（兩份審查都指出）。重構後改成守「`--source` 時，清單已拿掉的來源，紀錄記的 id 仍被持有」，用新測試殺。

### 兩份審查的處理

設計審查（Opus／high，`Plan` 類型，唯讀）：blocker 0、should 4、nit 7。純淨 Code Review（Opus／high，`pure-code-reviewer`；和實作者同模型，Fable 慎用）：must 0、should 10、nit 12。報告在主 checkout 的 `build/evidence/v8-arch-gyo2-asset-builder/items/design-review.md`、`pure-code-review.md`。下面設計審查的指摘標 D，純淨審查的標 P。

改了的：
- **P-should1：只改樣板就被拒**：`Reconcile` 原本在算拿掉之前跑，舊項目擋住新的。改成先算拿掉（`PlanRemovals`），再對拿掉後的 catalog（`WithoutEntries`）做 `Reconcile` 與登記（`PlanCatalogEdits` 也改成先拿掉）。
  - 同一個 id 換路徑：舊項目拿掉，在原本的 catalog 重新登記（`CatalogOf`）。第二輪純淨審查指出這樣會丟掉項目上作者寫的東西，改成原地搬移（見下面「第二輪」）。
  - 換 id：舊項目拿掉，舊檔由新輸出覆寫；`KeptFiles` 把剛拿掉的那個 id 當自己的。
  - 「同 id 同路徑仍被持有」改成照「id→路徑」整對判斷，不再分開看 id 與路徑。
- **D-S1＋P-should2：持有集合兩份、`MakePlan` 太大**：
  - `Taken` 改成記 id↔路徑，提供 `PathOf`、`IdAt`，拿掉另一份 `heldIds`／`heldPaths`。
  - 「這次管哪些來源」收成 `InScope` 一個函式，`HeldOutOfScope`、`NoLongerMade`、`NextRecord` 都用它。
  - `MakePlan` 拆出 `HeldOutOfScope`、`MakeOutputs`、`PlanRemovals`。
  - 拿掉的結果收成 `Removal{id, path, deregister, remove}`（P-nit）。
- **D-N1＋P-should3：JSON 嚴格讀取三份** → `src/StrictJson.hpp/.cpp`，由 `StrictReader` 帶錯誤碼與前綴，清單、紀錄、`model_events` 共用。
- **D-N3＋P-should5：要不要寫紀錄的條件兩份** → `MakePlan` 算一次，存成 `Plan::record`。
- **P-should6：讀參數檔的開頭兩份** → `ConvertInput::Parameter`。`model_events` 的 `sound_settings` 也改用它；錯誤訊息從「the sound settings are not JSON」改成通用的「not JSON」，位置照舊寫 `params.sound_settings: <path>`，原本沒有測試比對這段文字。
- **D-N5＋P-should7：`check` 只報第一個拼法不合的** → 每筆一份的輸出收齊後一起查。
- **P-should8：固定輸出沒產也不報** → 轉換後 `GYO_ASSERT` 每個固定角色剛好一份（程式錯誤，用 Assert）。
- **D-S2（N11）：卡片判「擋」**：轉換讀到的檔若是某筆的輸出、或這次要刪的檔，回 `InvalidManifest`，說出是哪個檔、屬哪個 id。
  - 理由：照現在的寫法，這種情況要跑兩次才會對，而且沒有任何提示；擋下後變成看得見的錯誤。不做排序或依賴圖（Bevy 的依賴 hash 用不到這一步）。
  - 這是 `build` 新增的一種拒絕，合併前核准時列出。
- **D-S3：AB-DI7 草案**，寫在架構頁第 3 節，文字交合併前核准。
  - 同時補一條 AB-DI6 的草案補充：紀錄證明是自己登記的舊項目先拿掉再對。P-should1 的改動碰到了 AB-DI6「不改 catalog 配合清單」的字面，所以一起交使用者定。
- **D-S4：對齊測試用複製的 fixture** → 拿掉副本，以 `GYO_ASSET_BUILDER_ITEM_DB` 直接讀 `tests/item_editor/fixtures/shipped/items/items.item_db.json`。
- **D-N2：路徑小函式兩份** → `detail::PathFromFolderOf`（用 `IoPath::Parent`），`Import` 與 `item_db` 共用。
- **D-N4：紀錄寫完不讀回** → 寫完讀回比對；失敗時細節列出之前實際寫了、刪了哪些（同時處理 P-nit「written before it: everything else」）。
- **D-N6：紀錄順序跟著清單** → 照 `source` 排序。
- **D-N7：子宣告缺 Bevy 對照** → 第 4 節補上表格一列與取捨。
- **P-nit 的小改動**：`Spelling` 不從 1 起算、`kGameMaxStack` 用 `numeric_limits`、line id 收成 `LineId`、`WriteContent` 讀回時 `Exists` 失敗不再誤報成「檔還在」。
- **P-nit：remove-kept 測試鎖住了檢查順序** → 改指向沒登記、但保留的檔（`content.json`、來源），只測 `KeptFiles`。

不改的：
- **P-should4：紀錄讀不懂要新錯誤碼**：子宣告第 5.10 節已定「錯誤碼不加」；細節開頭寫 `asset_build.outputs.json: `，從訊息就分得出是哪個檔。
- **P-should9：轉換器自己展開路徑**：規則只有一份（Manifest 的 `Expanded`、`CheckExpanded`），每個輸出在寫出前都由 `Build` 查過。轉換器用展開結果只是為了算物品表裡的相對路徑；展開不合法時 `Build` 會拒絕，表也不會寫出。曾試過讓轉換器先查（`ConvertInput::RecordOutput`），結果兩處查同一件事，會互相蓋住對方的突變，所以撤回。
- **P-should10：空資料夾**：子宣告第 5.6 節已定不刪。
- **P-nit：`item_db` 成員表驅動、`groundSize` 用 optional**：讀法跟著物品編輯器的 `ItemRecord.cpp`。改成表驅動要改整段讀法，這批不做。
- **P-nit：只為確認武器檔存在就整檔讀進快取**：經 `FileCache` 讀，才會同時查拼法，也被 N11 的檢查看到。
- **P-nit：`Below`／`FolderOf` 放進 Engine 的 `ContentPath`**：在工具裡收成一份（D-N2）。搬進 Engine 等於改公開介面，不在這批核准的範圍，列入後續小事。
- **P-nit：轉換器表由組裝端注入**：和 `model_events` 是同一種做法，AB-core 已定。列入後續小事，交主會話判要不要開。

### 第二輪純淨 Code Review（`69db9520d`）

Opus／high（`pure-code-reviewer`），範圍 `d10c2ae5d..69db9520d`，只讀 commit 裡的版本。must 0、should 4（第 1 條審查者標「傾向 must」）、nit 6。報告在主 checkout 的 `build/evidence/v8-arch-gyo2-asset-builder/items/pure-code-review-2.md`。同時跑的 darwin 突變因為要改程式而中途停下（`ContentAccess.cpp` 的突變已還原，`git status` 確認乾淨），改完後重跑。

改了的：
- **1：換路徑時先拿掉、再登記**：新項目是加在 catalog 最後的新條目，原本的 `format`、`settings`、其他成員都消失；作者改過的 `type` 在搬移時會被蓋掉，不搬時卻是 `CatalogMismatch`。
  - 改法：`PlanRemovals` 把「id 仍被輸出持有、只是換了路徑」標成 `move`，不拿掉；`Reconcile` 照紀錄認出這是搬移，送出更新請求。由 `PlanRegistration`／`PlannedCatalog` 原地改 `path`，和 `import` 更新已登記的 id 走同一條路，所以 `CatalogOf` 拿掉。
  - 型別檢查排在路徑之前，搬不搬都一樣。
  - 測試：第二個 catalog 的項目帶 `format`、`settings`、其他成員，後面再接一筆，確認搬移後位置與成員不變；新增「型別被改過，搬不搬都拒絕」。
  - 換 id 的情況（`game.item.{id}`→`game.thing.{id}`）仍是拿掉舊 id、登記新 id。新 id 是另一個資產，舊項目上的設定不搬過去。
- **2：報告的 `removed`／`stale` 列了沒刪的檔**：拆成刪掉的檔（`removed`／`stale`）和拿掉的項目（`deregistered`／`staleEntries`，JSON 是 `deregistered`／`stale_entries`）。搬移的 id 列在 `registered`。這幾個欄位是這張卡加的，還沒有別的使用者。
- **3：扣掉項目的內容算兩次**：`Reconcile` 改成對讀到的 catalog 判斷，只有 `PlanCatalogEdits` 算一次 `WithoutEntries`，也不再多複製一份。
- **4：紀錄的寫入自己做一份**：`WriteContent` 加「最後一個檔」，紀錄由它寫、讀回，失敗細節的寫法也只有一份；讀回時 `ReadFile` 的錯誤照原樣往上傳，不再改報成 `WriteFailed`；`Build.cpp` 的 `Join` 拿掉。
- **5（nit）**：N11 檢查與對照登記抽成 `CheckReadsNotMade`、`PlanRegistrations`，`MakePlan` 只剩一串步驟。
- **7（nit）**：
  - 紀錄的 `version` 改用 `UintAt`，「不是數字」和「版本不對」分開報。
  - `item_db` 的頂層成員改用 `ObjectWith`／`ArrayAt`；`model_events` 的 `NameAt` 改用 `StringAt`，`events`、`clips`、`sounds` 改用 `ArrayAt`／`ObjectAt`。
  - `StrictReader` 的 `*At` 對必填成員加 `GYO_ASSERT`；建構子參數改名 `rootName`；拿掉多餘的 `{}`。
- **8（nit）**：`ConvertInput::Parameter` 對 `build.Parameter` 加 `GYO_ASSERT`。
- **10（nit）**：reads-made 測試改用 `AddSpare` 再改 id 與路徑，不再內嵌整段清單。

不改的：
- **6（nit）**：`--source` 時，範圍外、從沒建過的 build，它的每筆一份輸出不在持有集合裡，N11 抓不到，要到全量 `build` 才抓到。要在 `--source` 也抓到，就得轉換範圍外的 build，`--source` 就失去意義。這裡接受「`--source` 只看紀錄」。
- **8 的後半**：讓 `ParameterFile` 帶已驗證的 object view。view 指向同一個結構裡的 document，搬移後會懸空；加 assert 就夠了。
- **9（nit）**：`PathFromFolderOf` 放進 Engine，和第一輪一樣列入後續小事。
- **10 的後半**：對齊測試直接讀物品編輯器的 fixture，是設計審查 S4 要的（同一份資料對齊兩邊）。

突變：
- 目錄 88→90 條。
- `record-not-written`、`stale-entry-in-the-way` 改指新的位置。
- `moved-id-catalog-lost` 隨 `CatalogOf` 拿掉。
- 新增 `moved-entry-rewritten`（搬移變成拿掉再登記）、`moved-entry-taken-out`（搬移變成拿掉）、`moved-entry-type-unchecked`（搬移時不查型別）。

### 檢證者的處理（`6cfeb5ce3` 之後）

檢證者：Opus／high，唯讀。報告在主 checkout 的 `build/evidence/v8-arch-gyo2-asset-builder/items/verifier-6cfeb5ce3.md`。
- 必改（`--source` 搬到範圍外的 build）：已改，見上面第三項的「收緊的面」。
- 建議：
  - 第一項的前提、`--source` 的例外、漏列的第四項，都已改寫或補上。
  - `moved-entry-rewritten` 的 expect 已改。
- 小事：
  - 第三項 4 的引用改成分支正確的說法。
  - 「搬移＋作者改過路徑」仍沒有專門測試：由 AB-5 的同一段程式守，突變 `manifest-catalog-mismatch-updated` 覆蓋。
  - 拼法分兩次查不改：每筆一份的路徑要轉換後才知道。

### 突變（第二輪，darwin，`6cfeb5ce3`）

90 條：87 killed、wrong_failure 3（log：主 checkout `build/evidence/v8-arch-gyo2-asset-builder/items/mutations-darwin-6cfeb5ce3.log`）。三條都是 expect 指錯行，逐條手動套用確認其實都殺到了：
- `stale-kept-file-removed` 先在快照比對失敗；
- `stale-entry-in-the-way` 先在 rename-id 測試新加的 `Check` 失敗；
- `moved-entry-rewritten` 先在 529 行的 REQUIRE 失敗（檢證者推理的那一行）。

三條的 expect 都改指實際失敗的那一行。之後的改動加了 5 條（`moved-out-of-scope`、`moved-path-still-taken`、`moves-not-first`、`moved-file-kept`、`catalog-requests-apart`），目錄共 95 條。

### 突變（第三輪，darwin，`a5b09a482` 起）

只跑 `Build.cpp`、`ContentWrite.cpp` 的 31 條，其他檔在 `6cfeb5ce3` 之後沒改。結果 29 killed、wrong_failure 2，逐條手動套用確認都殺到：
- `stale-out-of-scope`：先在 `REQUIRE( one.has_value() )` 失敗。範圍外的紀錄被當成這次要拿掉，碰上新的「搬到範圍外」拒絕。expect 改指這一行。
- `moved-out-of-scope`：測試情境裡，舊路徑剛好由新 id 接手，所以舊檔本來就不會被刪。突變是被另一個拒絕（`ReplacesKeptFile`）湊巧擋下，測不到要守的情況。
  - 測試分成兩個 SUBCASE：「舊路徑給新 id」「舊路徑空出（路徑樣板也改）」。後者重現檢證者說的「刪檔後 catalog 仍指著它」。

相關 6 條重跑：6/6 killed（log：主 checkout `build/evidence/v8-arch-gyo2-asset-builder/items/mutations-darwin-a5b09a482.log`、`mutations-darwin-a5b09a482-rerun.log`）。目錄 95 條，darwin 上全部 killed（各條在最後一次改動它所在的檔之後跑過）。

### 本機全量與 L1（`a0ea71fc8`）

- 本機：全量建置（`-j4`）0 個警告；`ctest -L "cpu|shader" -j4` 334/334 通過（主 checkout `build/evidence/v8-arch-gyo2-asset-builder/items/ctest-full-a0ea71fc8.log`）。
- L1：[run 49792305159](https://github.com/yojinn-io/GYO-Engine/actions/runs/49792305159)，三平台第一次就全過，CI gate 綠。
- Linux 突變（`container_run.py`，catalogs，`8fa37a653..049e8fddc`，95 條）：seed 4 CPU／8 GiB、`--seed-jobs 4`，2 段各 2 CPU／4 GiB（主會話排的時段；當時主機另有別卡 4 段共 8 CPU，合計 12）。VALID：87 條跑、86 killed、存活 1，8 條只在 macOS（照規則跳過）。結束後 `clean`。證據：主 checkout `build/evidence/ab-items/summary.txt`。
  - 存活的 `tools-ab-record-spelling-first`：只在不分大小寫的卷上有作用。Linux 上測試走「拼法一致、重寫」那一支，`CheckSpelling` 拼法一致時都通過，突變前後行為一樣（Linux 上的等價突變）。darwin 兩輪都 killed。同組的 `tools-ab-case-*` 都標 `"platforms": ["darwin"]`，這條漏標，補上。不改測試、不改判定。

### 合併前核准與 gyo2 合入（2026-12-17）

- 使用者「#522 照建議，四項都選 A」（主會話轉，HANDOFF `v8-arch-gyo2-1217-522-mit-a`）：子宣告第 10 節 M-IT-1～4 標已定；架構頁 AB-DI6 的補充、AB-DI7 去掉「草案」。
- 合入 origin/gyo2（`e35f773c6`，fetch＋merge，`9e148d160`），無衝突。合進來的程式碼在 Kernel、sdl_gpu、object_fps_pvp、world_inspection，沒碰 `tools/asset_builder`、`tests/asset_builder`。照 `-1217-mutation-principle` 的三類（改動行、本批新加或改過的突變、殺它的測試本批改過的），這張卡的都不受影響，不補跑。
- L1：[run 49944584730](https://github.com/yojinn-io/GYO-Engine/actions/runs/49944584730)（`9e148d160`）三平台全過，CI gate 綠。
