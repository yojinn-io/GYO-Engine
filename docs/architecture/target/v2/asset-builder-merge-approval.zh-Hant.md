<!-- batch: old-architecture-target-v2 -->
# 合併前核准：AssetBuilder AB-core（`v8-arch-gyo2-asset-builder`）

更新：2026-12-13。**狀態：等使用者合併前核准（P7＝A 的修訂 5 已完成：L1 三平台過、Linux 相關突變 137／137）。合併要使用者另外說「合併」。合併要使用者另外說「合併」。** PR [yojinn-io/GYO-Engine#508](https://github.com/yojinn-io/GYO-Engine/pull/508)（開向 `gyo2`）。宣告：[asset-builder-declaration.zh-Hant.md](asset-builder-declaration.zh-Hant.md) 修訂 1（2026-12-12 動工前核准）＋修訂 2（第 15 節）＋修訂 3（第 16 節）＋修訂 4（第 17 節）。架構頁：[asset-builder.zh-Hant.md](asset-builder.zh-Hant.md)。dev_log：[2026_12_12_gyo2_asset_builder.zh-Hant.md](../../../dev_logs/2026_12_12_gyo2_asset_builder.zh-Hant.md)。

要你看的有七件。

## 1. Design Invariants 與 Replacement Criteria 的最終文字（架構頁第 3、6 節）

和宣告第 8 節的草稿相比，只有 AB-DI3 補了兩句（實作做了、草稿沒寫）：

- **AB-DI1** 遊戲、它的建置與 CI 不呼叫 AssetBuilder；AssetBuilder 的產物是內容根裡一般的檔與 catalog 項目，手寫的同樣有效（AS-12）。
- **AB-DI2** AssetBuilder 不連結任何遊戲；遊戲規則的一致由只在選了遊戲時建的對齊測試保證。
- **AB-DI3** `build` 的檢查有一項不過就什麼都不寫；全部過了才寫，順序是產物、catalog，每個檔原子替換，**寫完讀回要等於預期**。寫入中途的 I/O 失敗會留下已寫的部分（跨檔沒有交易），回報已寫了哪些，重跑會補齊。**產物不蓋掉 `content.json`、`asset_build.json`、catalog、清單的來源與別的資產的檔。**
- **AB-DI4** 中間文件的格式歸各工具；AssetBuilder 只讀，自己解析。
- **AB-DI5** 一個檔換位元組、和平台有關的轉換不在 AssetBuilder（歸組裝的處理器，AS-14）；AssetBuilder 最多驅動組裝（AB-bake），不另做一套。
- **AB-DI6** 清單與 catalog 對同一個輸出說法不同時拒絕，不改 catalog 去配合清單（AS-12：catalog 是 id↔path 的契約）。
- Replacement Criteria：RC-AB1（手改產物或忘了 build 反覆發生 → 產物改成建置時產生）、RC-AB2（清單太大或常衝突 → 每個來源一個旁檔）、RC-AB3（依平台或要快取 → 組裝的處理器）、RC-AB4（重複的遊戲規則追不上 → 轉換器由遊戲提供，先問 §1-7）。文字同草稿。

## 2. 修訂 2 與修訂 3：路徑規則（宣告第 15、16 節）

修訂 2（12-12，主會話已核過）照 T3 修訂 4 (c) 加了中間文件的路徑寫法檢查。12-13 你推翻了修訂 4 (c)（主會話轉來，HANDOFF `v8-arch-gyo2-1213-tools-use-content-path`，gyo2 `1d609f306`）：引用路徑合不合法一律交給 Engine 的 `ContentPath`。主會話要我查 AssetBuilder 有沒有在 `ContentPath` 之外另寫路徑規則。

**查到一處，已拿掉（修訂 3）：**

- `tools/asset_builder/src/converters/ModelEvents.cpp` 的 `IsDocumentPath`／`PathAt`（`model`、`sound`、`preview_mesh` 三個欄位）：段不可空或 `.`、`..` 只在開頭、`/` 開頭或第二字元 `:` 算絕對路徑，不合 → `InvalidDocument`。
- 測試：`tests/asset_builder/BuildTests.cpp`「AB-5: a document its converter does not read…」的 6 個子案例（空段、`.` 段、名字後的 `..`、`/` 開頭、磁碟代號、`preview_mesh` 的 `a//b`）。
- 突變：`tests/asset_builder/mutations.json` 的 `tools-ab-document-path-form`。

**改成：**

- `model`、`sound` 只經 `ResolveReferencePath`。
- `preview_mesh` 原本只查寫法；現在經同一個解析（`ConvertInput::Path`，不讀檔），解析不了 → `InvalidReference`。
- 6 個子案例拿掉；引用那組加 2 個接線子案例：`/` 開頭、`preview_mesh` 超出內容根，都期待 `InvalidReference`。`a/../b`、`./a` 收不收不在 AssetBuilder 測，留給 `ContentPath` 與 T3 卡定。
- 撤 `tools-ab-document-path-form`，加 `tools-ab-preview-mesh-unresolved`。

**查過、只用 `ContentPath` 的地方（沒有另寫規則）：**

- `src/Converter.cpp` `ConvertInput::Path`／`Reference`：`ResolveReferencePath`。
- `src/Manifest.cpp` `PathAt`（清單的 `source`、輸出的 `path`）：`IsRelativeContentPath`，加上「不是 `content.json`、`asset_build.json`」（檔名的保留，不是路徑寫法）。
- `src/Registration.cpp`（`import --path`、catalog 項目的路徑）：`IsRelativeContentPath`；`RegistrationTests.cpp:118` 列的 `a/../b.wav`、`./a.wav`、`a//b.wav` 等被拒，是 `IsRelativeContentPath` 自己的判定（catalog 的路徑），不是工具另寫的。
- `src/converters/ModelEvents.cpp` 的 `sound_settings` 參數：`IsRelativeContentPath`。
- `src/ContentAccess.cpp`、`src/ContentWrite.cpp`：只用 `JoinContentRoot` 組路徑、`ResolvedPath` 比檔案系統上的同一檔，沒有寫法判斷。
- `src/Build.cpp`：只用 `JoinContentRoot`、`CatalogIndex::At`（照 catalog 的路徑字串查），沒有寫法判斷。
- `src/Loaders.cpp`：格式用 asset 的 `EffectiveFormat`，沒有路徑判斷。`src/Import.cpp`：`--path` 交給 `Registration`（上面那條）；`--file` 是本機路徑，不是引用路徑。
- `tools/audio_editor/`：專案檔的 `source`、`output` 是本機檔案路徑（作者選的檔），不是內容路徑，修訂 4 (c) 本來就不適用；副檔名判斷 `detail::Extension` 只看最後一段的 `.`。

驗證：本機 `ctest -R "asset_builder|boundary"` 6／6、`gyo_asset_builder.alignment` 過；相關突變見第 5 節。

## 3. 審查後改了判定的三處（dev_log〈改判定（第 8 步）〉）

1. **聲音設定沒有 `groups` 時，AssetBuilder 不再拒絕**（原本 `GameRule`）。遊戲那時不拒絕，只跳過所有事件聲音並警告；工具比遊戲嚴，會拒絕遊戲能跑的內容。緩掉的「建置時抓到忘了寫 groups」沒有別的判定守，靠遊戲的 log。缺 `group` 仍拒。
2. **`check` 的不一致由錯誤改成資料**（`up_to_date`、`missing`、`different`、`unregistered`），CLI 仍回 4。
3. **audio_editor 的 dither 種子由輸出檔名改成來源檔名**（推翻我在動工時的卡片判 1）：原本輸出沒選時，預覽用空字串的種子，和之後的匯出不同；改成來源後預覽等於匯出。代價：同一來源匯出成兩個名字，位元組相同（沒有需求依賴「不同」）。

## 4. 審查提了、我沒有改的（要你看要不要另開）

| 項 | 內容 | 不改的理由 |
|---|---|---|
| P2-A | 遊戲規則做成資料（遊戲出一份規則檔，工具與遊戲都讀），取代對齊測試 | 推翻 Q-AB-1／AB-DI2（你選的 A）。RC-AB4 是它的觸發條件 |
| P7 | `Registration` 的手寫 JSON 文字掃描 | **已定 A**（使用者 12-13「照建議，選A」，HANDOFF `v8-arch-gyo2-1213-508-catalog-write-a`；推翻 #428 Q4＝A）：Engine 的 `WriteCatalog` 加排版、工具整份寫回，見第 7 節 |
| P9 的一部分 | `Writer` 公開「照原文寫數字」 | 要改 Engine 的 json；AssetBuilder 現在不需要（產物的數字經 `WriteValue` 已照原文） |
| P8 | audio_editor 與 AssetBuilder 的 CLI 骨架、檔案存取共用 | 跨工具的 shell 模組，另一張卡 |
| P1 的一部分 | 非 JSON 的來源、二進位輸出 | 宣告範圍外；AB-bake 時再看 |
| N11 | build 之間的依賴（一筆的來源引用另一筆的輸出要跑兩次） | AB-core 不會發生；AB-items 的子宣告判 |

其他小項（命名、字面值、測試 helper 的一部分）的處理逐項寫在 dev_log〈第 8 步〉。

## 5. 突變的數量

`tests/common/mutation/README.md` 第 8 點的門檻：改的 Design Invariants 條數 × 5＝6 × 5＝30。

- `tests/asset_builder/mutations.json` 34 個：從 audio_editor 搬來 11 個（判定不變；其中 3 個守文字編輯，修訂 5 撤），新增 27 個、撤 1 個。新增的是第 1～7 步 19 個、審查後 3 個（`source-not-kept`、`no-groups-refused`、`sound-settings-outside`）、修訂 3 的 1 個（`preview-mesh-unresolved`）、修訂 4 的 2 個（`clip-listed-twice`、`clip-listed-by-spelling`）、修訂 5 的 2 個（`catalog-compact`、`unchanged-catalog-rewritten`）；撤的是修訂 3 的 `document-path-form`。新增 27 個在門檻 30 內。修訂 5 另在 Engine 的目錄加 json 3 個、asset 3 個（第 7 節）。
- `tests/audio_editor/mutations.json` 38 個：審查後撤 1 個（`audio-editor-failure-writes-status`：`Editor` 沒有訊息了），加 1 個（`export-path-kept-on-failure`）。
- 第 8 步的本機結果：全量重跑 asset_builder 30／33、audio_editor 38／38；沒殺的三個是目錄的寫法（期待的斷言、`replace` 跟著改名、案例名的逗號），改後 3／3 killed。判定都沒動（dev_log〈突變（第 8 步）〉）。
- ~~Linux 完整重跑（D184，`plan --scope changed-files`，`a248cf5c3`）：61 條（asset_builder 33、audio_editor 27、r0b3 1），VALID，61／61 killed。~~ **已被修訂 3、修訂 5 取代，不當合併的依據。** ~~最後的 HEAD `d6abd6e54` 再跑一次（主會話排主機，和 #483 並行）：63 條（asset_builder 35、audio_editor 27、r0b3 1），VALID，63／63 killed。~~ **已被修訂 5 取代**；修訂 5 之後的 Linux 相關突變見第 7 節。
- 修訂 3（第 2 節）之後，本機重跑相關的 15 個（`find` 在 `ModelEvents.cpp`、`Converter.cpp`、`ContentAccess.cpp`，含新的 `tools-ab-preview-mesh-unresolved`）：15／15 killed（`mutations-round5-content-path.log`）；修訂 4 的見第 6 節。合併的依據是上面那條最後的 HEAD 的 Linux 完整重跑。

## 6. 修訂 4：對齊 T3 修訂 5（宣告第 17 節）

T3 修訂 5 已核准（HANDOFF `v8-arch-gyo2-1213-t3-rev5-e1-e2`，gyo2 `c938a6cda`；使用者在 side chat `local_803dafa4` 說「可以。」），主會話 12-13 通知動工。

- 改了：`clips[]` 的 `(model, clip)` 不重複，原本在 `ReadDocument` 比 `model` 寫出的字串（`ModelEvents.cpp:206-207`）；現在移到 `Convert`，`model` 經 `ConvertInput::Path` 解析後再比，`clip` 照舊比字串。重複仍是 `InvalidDocument`。
- 測試：`AB-5` 加「同一個模型換一種寫法（`./../../models/bar.fbx`）、同一個 clip」。這個子案例靠 `ContentPath` 現在收 `./`；T3 卡若改成拒絕，要換一種仍收的寫法（宣告第 17 節）。
- 突變：加 `tools-ab-clip-listed-twice`、`tools-ab-clip-listed-by-spelling`（這條原本沒有突變守）。本機重跑 `ModelEvents.cpp` 上的 12 個（含新的 2 個）：12／12 killed（`mutations-round6-rev5.log`）。

## 7. 修訂 5：catalog 由 Engine 寫（P7＝A，宣告第 18 節）

使用者選 A（HANDOFF `v8-arch-gyo2-1213-508-catalog-write-a`）。

- **Engine json**：`Json::Layout` 加 `lines`（預設不限＝原行為）：第 `lines` 層以下的容器寫在同一行，`", "`、`": "`。
- **Engine asset**：`WriteCatalog`／`WriteContentManifest` 加 `CatalogLayout`（`Compact` 預設、`Lines`）。`Lines`＝兩格縮排、一個項目一行、`content.json` 的 `catalogs` 在鍵那一行、結尾換行；成員順序 `id`、`type`、`path`、`format`、`settings`、保留成員。repo 的 `assets/*/asset_catalog.json` 與 `content.json` 讀進來寫回逐位元組相同（測試釘住）。
- **AssetBuilder**：刪掉 `EditCatalogText` 與 `ReadCatalogText`（`Registration.cpp` 377 → 119 行）；`PlannedCatalog` 算出改後的資料，沒變不寫，有變 `WriteCatalog(…, Lines)` 整份寫回。

**做法的選擇（要你看）**：擴充 `Json::Layout`，不在 `WriteCatalog` 裡用緊湊 Writer 寫條目再拼。出貨檔的條目逗號、冒號後有空格（`{"id": "a", "type": "t", "path": "p"}`、`"settings": {"meshes": false, "textures": false}`），緊湊 Writer 不加空格，拼接要另寫空格處理（又一份自寫的 JSON 文字處理）。`lines` 的形取自 ron `PrettyConfig::depth_limit`（Bevy `.meta` 用的序列化器；本機無原始碼，未查證行號）。`WriteContentManifest` 一起加：API 成對，且釘住出貨 `content.json` 的位元組。

**偏差（要你看）**：
1. 手排的 catalog（CRLF、tab、別的空白）第一次登記會整份改成 `Lines`；沒有登記變動時檔不動。
2. catalog 頂層的保留成員若是物件或陣列，和 `assets` 同層，會一個元素一行（`lines` 以層為單位）；出貨檔沒有這種成員，往返仍逐位元組相同。
3. 保留成員與 `settings` 的內部空白照 `Lines` 重寫（值不變）。

驗證：
- 本機 macOS arm64 全量 `--preset test`（遊戲 AUTO、工具 AUTO、Plugin 全部，即 L1 的設定）：`ctest -L "cpu|shader"` **328／328**（含 `gyo_asset_builder.alignment`、`asset.catalog`、`gyo_json_tests`）。
- 本機相關突變（`find` 在 `json/src/Writer.cpp`、`asset/src/Catalog.cpp`、`tools/asset_builder/src/`）：json 55、asset 19、AssetBuilder 34，**108／108 killed**。其中 `jw-layout-inline-no-space` 第一次是 wrong_failure（`expect` 指 `lines = 2` 的斷言，但那一案行內物件只有一個成員、沒有逗號），`expect` 改指 `lines = 1` 後 killed；判定沒動。
- L1 三平台：`4751678f6` 全過（run 49060530794）；之後只改突變目錄（`9fd7d797d`）與文件。
- Linux 相關突變（D184，`plan --scope changed-files`，`e301ee4cc..4751678f6`，主會話排主機；包裝程式 `limited_container_run_8x16.py` 讓 `docker info` 回 8 CPU／16 GiB，3 段各 2 CPU／4 GiB、`--network none`，seed 6 個 job）：137 條（asset_builder 34、audio_editor 27、asset 19、json 56、r0b3 1），`collect` 判 VALID，**127 killed、survived 0、build_failed 10**。10 條都是 json 的 `jw-oom-escapes*`：`replace` 用 `std::logic_error`，`Writer.cpp` 的 include 在 libstdc++（g++-14）看不到它（clang／libc++ 經 `<string>` 看得到，本機一直 killed；json 的完整突變過去只在本機跑過）。改用 `<new>` 的 `std::bad_array_new_length`（同樣接不到 `bad_alloc`，判定不變；同樣寫法的 `js-` 2 條一起改，`9fd7d797d`），本機 12／12、Linux 在同一個段的 volume 重跑 10／10 killed（`rerun-oom-linux.log`）。合計 **137／137 killed**。跑完 `clean`，無殘留。

## 不需要你核准、事後報告的

- 卡片判 7（N9）：`check` 不列「catalog 指錯」，指錯和 `build` 一樣是 `CatalogMismatch` 錯誤（宣告第 4.5 節寫了「缺或指錯」）。
- 錯誤碼：加 `ReplacesKeptFile`（原本 build 借 `InvalidImport`）；拿掉 `OutOfDate`。
- 清單的 `source` 原本沒被保護（產物可以蓋掉另一筆的中間文件），審查後補上。

## 驗證

- 本機 macOS arm64：`-DGYO_GAMES= "-DGYO_TOOLS=audio_editor;asset_builder"` 的 `ctest -R "audio_editor|asset_builder"` 5／5；`-DGYO_GAMES=object_fps_pvp -DGYO_TOOLS=asset_builder` 的 `gyo_asset_builder.alignment` 過；不選遊戲（AB-9）建置與測試過。
- 設計審查 Opus／high、純淨 Code Review Fable／high：報告在主 checkout `build/evidence/v8-arch-gyo2-asset-builder/`。
- L1 三平台：最後的 HEAD `d6abd6e54` 全過（[run 48998942229](https://github.com/yojinn-io/GYO-Engine/actions/runs/48998942229)）。第一次（`261aad56d`）的兩個失敗（測試碰平台、Windows 的 CRLF）已修，見 dev_log〈L1〉。
