# 資產（`engine/modules/asset`、`engine/modules/world_asset`）

更新：2026-12-16（第 5 節與 AS-13：不帶型別的引用 `ReferenceUntyped`、RC-LD1／RC-LD2、第 9 節的宣告引用的 loader，loader 宣告引用的宣告（冷庫 `docs/architecture/target/v2/asset-loader-deps-declaration.zh-Hant.md`）〔`v8-arch-gyo2-asset-loader-deps`，使用者 2026-12-16 動工前核准；AS-13 補的半句待合併前核准〕）；2026-12-16（第 4 節的放入值 `Add`、第 6 節 `AssetRequests::Add`、第 7 節的件數、AS-6 補：放入值的 id 只在行程內；同日依純粹 Code Review 改：放入值由呼叫端給 key（照 Bevy `Assets::insert`）、id＝`+`＋key（`AddedAssetId`／`IsAddedAssetId`）、同 key 再放入是取代、關閉後與型別衝突的拒絕、type name 的所有權、件數等式（HANDOFF `v8-arch-gyo2-1216-approve-512-526-500`，使用者核准 B）；2026-12-17 依第三輪純粹 Code Review 重建放入值：獨立的值表、生命序號由 store 發、`Add` 回 `Result`（`AssetAddFailure`）、依賴邊的 `ReferenceToAddedValue`、Handle 的內部不進公開 header、件數改名 `added*`（HANDOFF `v8-arch-gyo2-1217-approve-526-524-517`，使用者核准 A）；[工具移植宣告](tools-port-declaration.zh-Hant.md)第 7.8.5 節 Q-T4-2＝A，使用者 12-16 動工前核准）；2026-12-03（第 10 節與 AS-14：命令列契約 version 2 的 `--keep`、處理器表 version 2，[渲染管線 F 段分頁](render-pipeline-f-declaration.zh-Hant.md)第 1.3 節第 6 點 `v8-arch-gyo2-render-f1`，使用者 Q-F1-2 A）；2026-12-02（AS-15 補：改動的來源可由作者給，第 6 節，使用者 Q-B3-5 B）；2026-12-01（熱重載：第 4 節的重載、第 6 節的監看與視圖的讀法、第 7 節的件數、第 8 節的換值通知、AS-5／AS-8／AS-10 (b)／AS-13 補、新 AS-15、RC-AS4 的前一半，[渲染管線宣告](render-pipeline-declaration.zh-Hant.md)第 20 節 `v8-arch-gyo2-render-b3`）；2026-11-22（新頁，`v8-arch-gyo2-asset` 第 6 步，宣告 R10）；2026-11-23（合併前設計審查的處理，宣告 30.3）；2026-11-30（asset 處理：第 3 節的 `path` 與 `shader_bundles`、第 10 節、AS-12 補、AS-14、AP-B、RC-AP1～6、RC-AS6，asset 處理宣告（冷庫 `docs/architecture/target/v2/asset-processing-declaration.zh-Hant.md`）〔`v8-arch-gyo2-asset-processing`，使用者 2026-11-30 動工前核准〕）。由來：事前宣告（冷庫 `docs/architecture/target/v2/asset-declaration.zh-Hant.md`）（`v8-arch-gyo2-asset`，使用者 2026-11-22 動工前核准，核准的版本 55a14825）第 5 節、第 7 節；實作時的調整在宣告第 30 節。**Design Invariants 的最終文字：使用者 2026-11-23 合併前核准。**

Owner：架構。取代舊頁 target/assets.zh-Hant.md（冷庫 `docs/architecture/target/assets.zh-Hant.md`）（11-11 的方向與 11-13 的 DI 1～3）。

程式：
- `engine/modules/asset/`（`GYO::Engine::Asset`，target `GYO::Asset`，library_only，不認得 ECS）。
- `engine/modules/world_asset/`（`GYO::Engine::WorldAsset`，target `GYO::WorldAsset`，登記單位 `WorldAssetModule`，`default=yes`）。

行為測試：`tests/common/asset/`（只連 `GYO::Asset`）、`tests/common/world_asset/`。突變清單：`tests/common/asset/mutations.json`、`tests/common/world_asset/mutations.json`。處理（第 10 節）在建置層：`build/assemble_runtime.py`、`build/asset_processing.py`、`build/cmake/GyoContent.cmake`；測試 `tests/common/assembly/`、`tests/common/cmake/ContentProcessorTests.cmake`，突變 `tests/common/assembly/mutations.json`。

**核心一句**：asset 是機制。作者只說「我要 id 為 X 的內容」；載入、就緒、生命週期由 Engine 提供。asset 告訴外面三件事——載到哪了、成了沒有、為什麼沒成——並讓 World 唯讀地看到載好的值。要不要等載完、失敗後怎麼辦、內容身分怎麼比、檔案是什麼格式，asset 都不決定。

## 一個例子

FPS 的 Client 進對局之前要載規則的 JSON。內容根目錄的 `content.json` 列出 catalog，catalog 寫「id `rules.movement` 是 `text`，在 `rules/movement_rules.json`」。作者的生成 System 拿 `Res<AssetRequests>`，呼叫 `Load<Text>(AssetId("rules.movement"))`，當場拿到 `Handle<Text>`。讀檔與解碼在 World 執行緒之外跑；下一個套用點（預設 `Main`/`First`）之後，`Res<AssetView>` 的 `State(handle)` 是 `Loaded`、`Get(handle)` 回 `const Text*`。作者用 `Ready({...})` 看一組是不是都好了，好了才不再 `Hold()` 生成。檔案不在時狀態是 `Failed`、`Failure(handle)` 的碼是 `NotFound`；asset 不記日誌、不重試，World 照跑。

## 1. 範圍與位置

```text
GYO::Base ◄── GYO::Asset ◄── GYO::WorldAsset ──► GYO::Kernel、GYO::Orchestration、GYO::Threads
                 │ private
                 ├── GYO::IO
                 └── GYO::Json
```

| 單位 | 內容 |
|---|---|
| asset | `AssetId`；catalog 的讀、寫、驗證（`Catalog.hpp`）；內容路徑的規則（`ContentPath.hpp`）；loader 的介面（`AssetLoader` concept、`LoadContext`、`LoaderFailure`）；整檔讀取 `ReadWholeFile`；文字 loader（`Text`、`TextLoader`）；`AssetStore`、`Handle<T>`、`AssetRef<T>`、`AssetLoaderRegistry`、`AssetStoreDiagnostics`、`AssetExecutor`、`AssetSnapshot`；`AssetId`／`Handle<T>`／`AssetRef<T>` 的雜湊函式 |
| world_asset | `WorldAssetModule`：在 `Configure` 建 Product 的 `AssetStore`（單位自己持有）；每個 World 的 `AssetRequests`、`AssetView`；套用 System `ApplyAssets` 與準備函式；設定 `AssetOptions`（Product 一份）、`WorldAssetOptions`（每個 World）；`WorkerPoolExecutor`（把 threads 的 `WorkerPool` 接在 `AssetExecutor` 後面，只轉接） |

- 登記檔：asset 是 `library_only=yes`、`default=no`、`private_depends=json`；world_asset 是 `library_only=no`、`default=yes`、`depends=asset`。base、io、kernel、orchestration 的 link 寫在各自的 `CMakeLists.txt`。
- 拆兩個的理由：工具（模型檢視器的 `info`、AssetBuilder 寫 catalog）與擁有型別的 Module 只要 loader、catalog 與 store，不該為此連上 kernel、orchestration。
- 擁有型別的 Module 也照這個拆法：loader 與型別特性的函式庫只依賴 asset；World 端的單位依賴 world_asset。
- 不在範圍：其他 loader（模型、圖片、字型；音效 loader 在 audio，`WavLoader`，[audio 頁](audio.zh-Hant.md)第 6 節〔`v8-arch-gyo2-audio-clip-loader`〕）、image Module 與 stb_image、GPU 資源、處理器本身（各格式的擁有者寫；處理的機制在第 10 節）、大地圖的串流、熱重載、子 asset（宣告 2.2）。

## 2. id

`AssetId` 是 catalog 裡的字串鍵，**它就是持久鍵**：作者在程式、內容檔、存檔、判定資料裡都只記它。

- 字元集與長度：ASCII `[a-z0-9._-]`，1～128 字元（`IsValidAssetId`、`kMaxAssetIdLength`）。`AssetId` 本身可以裝任何字串；不合規是讀 catalog 時的錯誤，不在 id 被查的地方判。
- 等值看字串，沒有「只看雜湊」的等值。
- 改名、搬移、事先轉檔：只改 catalog 項目的 `path` 或 `format`，id 不變。
- store 內部的索引依 catalog 的順序而異，不出現在任何對外的值裡（AS-6）。

## 3. catalog（asset 擁有的 Data Contract）

**格式**（JSON）。入口是內容根目錄的 `content.json`：

```json
{"version": 1, "catalogs": ["asset_catalog.json"]}
```

每份 catalog：

```json
{"version": 1, "assets": [{"id": "char.hero", "type": "text", "path": "characters/hero.json", "format": "json", "settings": {}}]}
```

- `id`、`type`、`path` 必填；`format`、`settings` 可選。`type` 是內容載成的 C++ 型別的型別名（`AssetTypeName<T>::value`）。
- `path` 是**來源**的相對路徑（作者手寫或由 AssetBuilder 寫在 `assets/<產品>/` 的 catalog 裡；其他工具不寫 catalog，工具交互模式 A，HANDOFF `v8-arch-gyo2-1213-tools-mode-a-499-ea`）。部署時有處理器的項目換成處理後的檔、放在同一個路徑，部署的 catalog 改寫 `format` 與 `settings`（第 10 節）；執行期讀的是部署的那一份。路徑的規則照 master 的 `IsRelativeContentPath`：相對、`/` 分隔、沒有空段或 `.`、`..`，沒有 `\`、`:`、控制字元，不能是 `content.json`。
- `format` 省略時取 `path` 的副檔名：最後一段裡最後一個點之後，轉小寫；目錄名裡的點不算（`EffectiveFormat`、`PathExtension`）。
- master 的 `shader_bundles` 不再是已知鍵（2026-11-30 拿掉，遊戲的 shader 走第 10 節的處理）：舊檔裡的它照下一條「不認得的頂層鍵」保留。
- 不認得的頂層鍵、項目裡多的欄位：照寫的樣子保留（`PreservedMember`），不解讀；寫出時原樣寫回。所以新加可選欄位不升版，舊讀者照樣收得下新內容。
- master 的 `assets/object_fps_pvp` 的 `content.json` 與 `asset_catalog.json`（origin/master 3b411e21）原樣通過。

**Version**：整數，`content.json`（`kContentManifestVersion`）與 catalog（`kCatalogVersion`）各有自己的，目前都是 1。新加可選欄位不升版；改了既有欄位的意思、或新增必填欄位才升版。讀到不認得的 version 是錯誤。

**Validation Rule (A)：資料契約的規則**（只看資料本身；只連 asset 的工具也查得了；`CatalogFailureCode`）：

| # | 規則 | 碼 |
|---|---|---|
| 1 | `content.json`：JSON 解析得了；`version` 是整數、本版認得；`catalogs` 是陣列，每筆是合內容路徑規則的相對路徑、彼此不重複、不是 `content.json`；列出的 catalog 檔讀得到 | `NotJson`、`BadShape`、`BadVersion`、`UnknownVersion`、`BadCatalogPath`、`DuplicateCatalog`、`Unreadable` |
| 2 | catalog：JSON 解析得了；`version` 是整數、本版認得；`assets` 是陣列，每筆是物件，`id`、`type`、`path` 是非空字串 | `NotJson`、`BadShape`、`BadVersion`、`UnknownVersion` |
| 3 | id 在全部 catalog 裡唯一 | `DuplicateId` |
| 4 | id 合 `[a-z0-9._-]`、1～128 字元 | `BadId` |
| 5 | `path` 合內容路徑規則、不是 `content.json` | `BadPath` |
| 6 | `path` 沒有副檔名時要寫 `format` | `NoFormat` |
| 7 | `format` 有寫時是 `[a-z0-9]+`；`settings` 有寫時是 JSON 物件 | `BadFormat`、`SettingsNotObject` |

- 讀到第一個違反就停，回那一條的碼。
- 寫出（`WriteContentManifest`、`WriteCatalog`）前檢查同一組規則，所以寫出的東西讀得回來、而且相等；另外檢查保留欄位不和已知鍵重複、本身是 JSON（`WriteFailed`）。
- 寫出的排版由呼叫者選（`CatalogLayout`）：`Compact`（預設，一行不加空白）；`Lines`（進 repo 的檔：兩格縮排、頂層一個成員一行、catalog 一個項目一行、`content.json` 的 `catalogs` 寫在鍵那一行、結尾換行）。成員順序固定：`version`、清單、保留成員；項目是 `id`、`type`、`path`、`format`、`settings`、保留成員。repo 裡的內容根用 `Lines` 讀進來再寫回逐位元組相同，加一個項目只多一行（`v8-arch-gyo2-1213-508-catalog-write-a`；守衛：`CatalogTests.cpp`「the Lines layout」兩案、AssetBuilder 的 `RegistrationTests.cpp`「The repository's content roots」）。
- **刻意不查的**：沒有 loader 的型別（合法；請求時才是 `NoLoader`）；檔案存不存在（載入時才是 `NotFound`）；兩個 id 指向同一個檔（合法；經路徑反查遇到它才是 `AmbiguousReference`）；由副檔名推出的 `format` 的字元集。
- **範例集**：`tests/common/asset/contract/`。`invalid/<規則>-<名字>` 各違反一條 (A) 規則（29 份）；`valid/` 是規則刻意收下的內容與 master 的原檔（5 份）。C++ 的驗證、日後的工具與組裝管線都對同一組。

**Validation Rule (B)：登記時的檢查**（看登記進來的 loader，不是資料本身的規則，不進範例集；`LoaderRegistrationFailureCode`）：

| # | 檢查 | 結果 |
|---|---|---|
| 1 | 同一（`type`、`format`）已有別的 loader | 登記回 `FormatTaken`，那個 loader 不登記 |
| 2 | loader 登記時，對 catalog 裡它的（`type`、`format`）的每個項目解讀 `settings` | 解讀不了的那幾個 id，請求時是 id 級 `Failed(BadSettings)`；loader 照樣登記 |
| 3 | （`type`、`format`）沒有 loader 也沒有預先登記 | 啟動時不報；請求時是 id 級 `Failed(NoLoader)` |
| 4 | 兩個 C++ 型別宣告同一個型別名 | 登記回 `TypeNameTaken` |
| 5 | 預先登記與登記的衝突（三個方向） | 預先登記期間別的 loader 型別來登記同一格 → `FormatPreregistered`；已登記時別的 loader 型別來預先登記 → `FormatTaken`；兩個 loader 型別先後預先登記同一格 → `FormatPreregistered`。有任何一格衝突就整筆不記；同一個 loader 型別重複預先登記是冪等的 |

**誰產生**：手寫、Script、AssetBuilder 都一樣有效；執行期讀。沒有處理的內容不需要 build 的產物；有處理器的項目要組裝跑過（第 10 節）。asset 提供讀、寫、驗證；登記政策（例：「id 已屬別的型別就拒絕」）歸 AssetBuilder。其他工具只寫自己的中間文件或輸出檔，不寫 catalog（工具交互模式 A）。

**`content.json` 的 owner**：asset 擁有它的格式與 Version。

## 4. store（照 Bevy `bevy_asset` 的演算法）

`AssetStore` 每個 Product 一份，在 World 外。演算法逐處照 Bevy，改裝的地方和理由在宣告 5.5 末的對照表。

**表與鎖**：建 store 時把相對的 `contentRoot` 對當下的工作目錄轉成絕對路徑（之後工作目錄變了，各執行緒上的工作仍讀同一批檔）；項目的檔是「內容根目錄＋相對路徑」（`JoinContentRoot`，catalog 的讀取也用它）。每個 catalog id 一筆 catalog 項目（建 store 時建，永久；記生命序號、跨生命遞增的嘗試序號、loader 登記時算出的 settings 解讀結果）。項目底下**活著時才有一筆 info**（狀態、值 `shared_ptr<const void>`、失敗、原始位元組雜湊、依賴邊、「待略過」計數、對強核心的弱參照）。整張表與 loader 表由**一把讀寫鎖**保護：拉視圖拿讀鎖；請求、工作完成、維護、登記拿寫鎖。鎖記著獨占持有者的執行緒，同一條執行緒重入是 `GYO_ASSERT`。

**Handle**：`Handle<T>` 共有一個強的本體（`shared_ptr`）；複製是原子加一。最後一個放掉時把（id、生命序號）推進「丟了」佇列，不拿 store 的鎖。一段生命可以先後有多個本體（救回）。Handle 的相等看 id。Handle 比 store 活得久也安全（推送變成空操作）。作者只看得到 `Id()` 與 `RequestFailure()`；本體（`Body()`）與生命序號（`Life()`）是私有的，store、world_asset 與測試經 `Detail::HandleAccess` 拿（AS-11）。本體的佈局是 store 自己的（`src/HandleBody.hpp`，不在公開 header）；公開 header 只宣告它，給出 `IdOf`、`RequestFailureOf`、`LifeOf` 三個讀法。生命序號從 `kFirstLife`（1）起；`kNoLife`（0）是「沒有」（不持有東西的 Handle、store 沒有記錄的 id），和 `kAddedAssetIdMark` 同在 `AssetId.hpp`。

**請求** `Request<T>(id)`：
1. 請求級的檢查（不碰 info；catalog 的 id 不拿鎖，放入值的 id 要在鎖下看它還在不在）：id 不在 catalog、也不是還活著的放入值 → `UnknownId`；`T` 的型別名不是項目的 `type` → `TypeMismatch`。回帶失敗、不持有東西的 Handle，放掉時不推「丟了」。id 的判法只有兩個：`IsAddedAssetId`（放入值的形式）與 `FindCatalog`（catalog 的索引，或沒有）；請求、讀值、`Probe`、`Reload`、維護、依賴邊都用這兩個。
2. 拿寫鎖，三支窮舉：
   - 沒有 info：建 info（新生命），依序判：settings 壞 → `Failed(BadSettings)`；有 loader：沒有執行器 → `Failed(NoExecutor)`，有 → `Queued`、嘗試序號加一；沒有 loader：有預先登記 → `WaitingForLoader`，沒有 → `Failed(NoLoader)`。
   - 有 info、弱參照升級得了：共用同一個核心（命中）。
   - 有 info、升級不了：新核心、「待略過」加一，值留著（救回）。
   - 後兩支先判 `Failed`：`BadSettings` 留著；`NoLoader` 看現在有沒有 loader 或預先登記（有預先登記就轉 `WaitingForLoader`）；其餘改回 `Queued`、嘗試序號加一。
   - 依賴邊走的是同一個請求的三支（第 5 節）。所以一個已經 `Failed` 的依賴，會在之後完成的每個父項加邊時被重判、重讀（A、B 都引用 X，X 讀失敗之後 B 才完成，X 再讀一次）；父項在依賴還排隊時完成只是命中。這是核准的 5.5，和 Bevy 的 `load_dependency` 相同；件數照「引用」與「工作」各自的等式記（AS-8）。
3. 放鎖之後才把工作交給執行器。

**放入值** `Add<T>(key, value)`（照 Bevy `Assets::insert` 配 `AssetId::Uuid`，`~/Code/GitHome/bevy/crates/bevy_asset/src/assets.rs:325-333`、`id.rs:40`；2026-12-16 工具線 T4 加，`tools-port-declaration.zh-Hant.md` 第 7.8.5 節 Q-T4-2＝A；同日改成呼叫端給 key；12-17 重建）：作者自己做出來的值（工具照路徑讀的圖、程式產生的貼圖）直接放進 store，當場 `Loaded`（`revision` 1），不排工作、不讀檔、不經 loader。回 `Base::Result<Handle<T>, AssetAddFailure>`：`Add` 是同步的操作，放進去了就給 Handle，沒放進去就回失敗，沒有「帶失敗的 Handle」。
   - **id**：`AddedAssetId(key)`＝`kAddedAssetIdMark`（`+`）加呼叫端的 key；key 是任意非空文字（檔案的絕對路徑可含 `/`、`:`、`\`、空白、非 ASCII，所以不套 `IsValidAssetId` 的字元規則；空 key 是程式錯誤，`GYO_ASSERT`）。判別式 `IsAddedAssetId`（標記開頭、長度至少 2）與標記常數都在 `AssetId.hpp`，和 `IsValidAssetId` 放在一起。標記不在 catalog 的寫法內，所以不和 catalog 的 id 撞；建 store 時 catalog 的 id 若是這個形式是程式錯誤（`GYO_ASSERT`）。id 只由 key 決定，和放入的先後、維護的時機、同一個 store 上別的 World 放了什麼都無關，所以 World 的 Summary 不受它們影響；兩個 store 用同一個 key 是各自的值。
   - **生命序號**：每一筆新的值（key 沒有活著的值時的 `Add`）從 store 的放入值計數器取下一個號（只增不減，和 key 無關）。所以同一個 key 移除後再放入，生命序號一定比之前的大；不同的 key 不會拿到同一個號；（id、生命序號、`revision`）不會指到兩個值——渲染的貼圖快取與 `AssetView`、換值通知都靠這一組分辨值。
   - **取代**：同一個 key 還活著時再放入同型別的值＝取代（照 Bevy `insert`）：同一段生命換成新值、`revision` 加一（舊值在放鎖後解構），既有的 Handle 讀到新值，`AssetView` 與換值通知照 catalog 值重載時的同一套；回傳的 Handle 指向同一筆（最後一個 Handle 已放掉、還沒維護時是救回）。
   - **拒絕**（`AssetAddFailure`，什麼都不放入，值放掉）：store 已關閉 → `StoreClosed`；型別名已屬於別的 C++ 型別（loader 登記的或先前 `Add` 的）→ `TypeNameTaken`；key 活著、型別名不同 → `TypeMismatch`。這三個碼是 `AssetAddFailureCode`，不借 `AssetLoadFailureCode`（它們不是載入失敗）。`Add` 和 loader 登記照同一條規則宣告型別名（一個型別名只屬於一個 C++ 型別；判法與訊息各只有一處）：先 `Add` 再登記別的 C++ 型別的 loader，登記回 `TypeNameTaken`。
   - **壽命**照請求來的：Handle 持有就活著，最後一個放掉後維護移除；移除前再請求這個 id 是命中或救回（只走請求的後兩支，不判 loader、不排工作），移除後請求是 `UnknownId`（沒有檔可以重讀，不開新生命），同 key 再 `Add` 是新的一筆（新的生命序號、`revision` 從 1 起）。**和 Bevy 不同**：Bevy 的 `Uuid` 資產是弱參照、要明確 `remove` 才走；這裡 store 的所有值都由 Handle 決定壽命，不另加 `Remove` 入口——放入值的壽命規則和請求來的相同，作者不必記第二套；要留著就持有 Handle。
   - **存放**：照 Bevy 把 `Uuid` 的值放在獨立的 `hash_map`（`assets.rs:289-290`），store 內部的放入值是自己的小類別（`src/AddedValues.hpp`）：以呼叫端的 key 為鍵、依 key 排序（`std::map`，查找用 `std::string_view`，不先配置字串；和 Bevy 的 `hash_map` 不同，用有序的表，`Snapshot` 依 id 列出就不必另外排序），每筆只有用得到的欄位（id、型別名、C++ 型別、值、生命序號、`revision`、本體的弱參照、「待略過」），沒有 catalog 項目的欄位（檔、格式、settings、工作、邊）。catalog 的表照舊以索引存；工作、依賴邊、重載與 loader 的路徑只收 catalog 的索引。「丟了」佇列的一筆是（id、生命序號），維護照 id 的形式分給兩邊。`Reload`、`ChangedSinceRead`、內容監看都碰不到放入值（它不在 catalog、沒有戳記）；loader 宣告的引用指到放入值的 id，不論活著與否，是邊級 `ReferenceToAddedValue`（載入的 asset 依賴的是內容，不依賴放入值）。放入的值出現在 `Snapshot`（排在 catalog 的之後、依 id 排序）與 `AssetView` 裡，和請求來的一樣。關閉時放入值和請求來的一起放掉。不做改已放入的值（`get_mut`）與明確移除（`remove`）。

**維護** `Pump()`：拿寫鎖，把「丟了」佇列處理到空。每筆：沒有 info 或生命序號不同 → 過期、略過；「待略過」> 0 → 減一；否則移除 info（項目的生命序號加一），值在放鎖後才解構。

**工作**（讀檔＋解碼，在執行器上）：開工前拿鎖比生命序號，對不上（還沒開工就被移除）就不讀檔、名額交給下一筆；開工後狀態 `Loading`，讀檔與解碼不持鎖（讀檔或算雜湊丟例外，例如大檔的 `std::bad_alloc`，是 id 級 `ReadFailed`，名額照還）；完成時拿寫鎖，生命序號相同才寫入值或失敗、加依賴邊並對依賴走一次請求的三支、重算受影響的強連通分量、把在飛名額交給下一筆 `Queued`；不同就算取消。

**在飛上限**：`maxInFlight`（0＝不設限，預設）。`Queued` 照請求先後排隊。被取消的工作做完才放名額。

**值**：不可變、共享唯讀（AS-10）。

**重載** `Reload(id)`（AS-15；渲染管線宣告第 20.3 節第 1 點）：照 info 的狀態分——`Loaded` 的排一個工作（嘗試序號加一），**狀態留 `Loaded`、舊值照讀**，成功時在**同一段生命**裡換值（`revision` 加一）並換依賴邊（先加新邊、再放舊邊；新值不再構成的循環，那條 Cyclic 的邊改回持有，計數從 `referenceCyclic` 移回請求那一支），失敗時值、狀態、邊都不動、只記重載失敗（`AssetRecord::reloadFailure`）；`Queued`／`Loading` 的排一個新的工作（第一次載入可能讀到舊的位元組，舊工作的結果取消）；`Failed` 的照請求的規則重判；其餘（沒有這個 id、沒有 info、`WaitingForLoader`、重判仍是同一個失敗）不做、算 `reloadsIgnored`。工作只在嘗試序號是 info 最後排的那一個時發佈（嘗試序號是 entry 的計數、換生命也不歸零，所以同時認得出舊生命的工作）：更新的工作排了之後，舊的結果算取消。重載 `Loaded` 項目的工作先比戳記：和上次讀檔時的（修改時間、大小）相同就不讀、不換值（算 `jobsCancelled`，另計 `reloadsUnchanged`）——同一個改動送來兩次、或監看報了 `Open` 之前寫的檔，都不會多換一次值。不連鎖重載父項（loader 只宣告引用、不在解碼中途讀別的值）。每個工作讀檔**之前**經 engine/io 的 `Stat` 記（修改時間、大小）；`ChangedSinceRead()` 讀鎖下抄出活著的項目與戳記、放鎖後逐一比，回傳檔變了、出現或不見的 id；`StartChangedScan()` 把它當 store 自己的工作交給執行器（一次一個、Shutdown 會等它），結果由 `TakeChangedScan()` 取一次（world_asset 的重掃在套用點取）。

**原始位元組雜湊**：工作讀檔時對讀到的位元組算 SHA-256（`engine/base` 的 `Sha256`），每個 id 一個，只算自己的檔。預設開，`sourceDigest = false` 時不算（讀出來是「沒算」）。限界：只代表檔的位元組；catalog 項目的 `format`、`settings` 不同時要另比。

**執行器** `AssetExecutor`（只有 `Submit`）：asset 用自己的話定，不依賴 threads。契約：工作跑一次（之後或當場、任何執行緒），停了之後 `Submit` 是安全的空操作；工作裡可以 `Submit`，當場跑完的執行器要排隊、不遞迴；store 呼叫 `Submit` 時不持自己的鎖。**沒有執行器時**，需要排工作的請求是 id 級 `Failed(NoExecutor)`，store 不在呼叫者的執行緒上代跑。今天 gyo2 上沒有正式的執行器（threads 的 `WorkerPool` 還沒合進來）：產品自己寫接 `AssetExecutor` 的 adapter；測試用控制執行器與測試自己的執行緒池（第 9 節）。

**關閉** `Shutdown(Drain | Discard)`：`Drain` 先等到沒有排隊與在飛的工作（含完成的工作排進來的依賴），執行器要還在跑；`Discard` 不等排隊的。之後不再開工或提交，排隊的清空，沒完成的計入丟棄，所有 info 移除，之後放掉的 Handle 不推任何東西。**兩種模式都等已開工、還沒完成的工作**（在讀檔或在 loader 裡的）跑完：它們發現 store 已關，什麼都不留，值在 `Shutdown` 返回前解構；所以 world_asset 的 `OnDestroy` 返回時 store 的工作已停（編排層 O-15）。交給執行器、還沒開工的不跑 loader。只有第一次呼叫有作用；不能從工作裡呼叫，也不能在持有 loader 會等的東西時呼叫。解構子是 `Shutdown(Discard)`。

**不建 World 的使用者**（工具）：`Request<T>`、`Add<T>(key, value)`（回 `Result`）、`Pump()`、`Read<T>(handle)`（讀鎖下拿值的共享指標；別的 store 的 Handle 讀出空）。`Probe(id)`（測試與工具用的讀法，唯一會出現 `NotRequested` 的地方）、`Counts()`、`Version()`、`Snapshot()`、`PullIfChanged(version)`。`Diagnostics()` 給 `AssetStoreDiagnostics`：只有 `Counts()` 與 `Probe(id)` 兩個讀法，沒有 `Request`／`Read`／`Pump`／`Snapshot`／`Shutdown`。工具也可以完全不經 store，直接呼叫 loader。

## 5. loader 的介面與依賴

**介面**（`AssetLoader` concept）：

```cpp
struct TextureLoader {
    using Output = Texture;          // AssetTypeName<Texture>::value 是 "texture"
    using Settings = TextureSettings;
    using Code = TextureLoaderCode;  // 從 1 開始的 enum，有 ToString
    static constexpr std::string_view kTypeName = "texture";   // 必須等於 Output 的型別名（編譯期檢查）
    static constexpr std::array<std::string_view, 2> kFormats{"png", "jpg"};  // 至少一個
    static constexpr std::size_t kDefaultMaxBytes = 64u * 1024u * 1024u;
    Base::Result<Settings, LoaderFailure<Code>> ParseSettings(std::optional<std::string_view> json) const;
    Base::Result<Texture, LoaderFailure<Code>> Load(std::span<const std::byte> bytes,
                                                    const Settings& settings, LoadContext& context) const;
};
```

- 型別名綁在 C++ 型別上：擁有型別的 Module 特化 `AssetTypeName<T>`，和 loader 有沒有登記無關。所以請求級的 `TypeMismatch` 只用 catalog 與這個特性就能判。
- `ParseSettings` 收項目的 `settings`（JSON 物件的緊湊文字，沒寫時是空）；store 在 loader 登記時對每個項目呼叫一次，在鎖外。
- `Load` 沒有 World、沒有時鐘、沒有全域可變狀態：同樣的位元組與 settings 得到同樣的值與同樣的引用清單。`Output` 要能多執行緒同時讀、在任何執行緒解構（AS-10 (c)）。
- 選 loader 的鍵是（`type`、`format`）。整檔進記憶體，帶上限；產品可以用 `byteLimits` 依（`type`、`format`）覆寫（放寬或收緊），超過是 `TooLarge`。
- 登記經 `AssetLoaderRegistry`（只有 `Register<L>()`、`Preregister<L>(formats)`），任何時點都可以。同一個 loader 型別重複登記是冪等的。

**文字 loader**：型別名 `text`，認 `txt`、`json`，只驗 UTF-8（`NotUtf8`），位元組原樣交出，預設上限 16 MiB。world_asset 在 `Configure` 登記它。

**預先登記**：擁有型別的 Module 可以先宣告「（`type`、`format`）的 loader 會來」（照 Bevy 的 `preregister_asset_loader`；鍵是 loader 的 C++ 型別＋`format` 清單）。之後的請求是 `WaitingForLoader`、不排工作；loader 登記時在同一次寫鎖內把等它的轉成 `Queued`（壞 settings 的轉成 `Failed(BadSettings)`），清單裡它沒認的 `format` 的等待者變成 `NoLoader`。loader 永遠不來時，請求一直是 `WaitingForLoader`，就緒查詢另列「在等 loader 的 id」。已登記的 loader 型別再預先登記它沒認的 `format` 是 `FormatNotTaken`（什麼都不記；否則那個 `format` 的請求會等一個不會來的 loader），預先登記它認的 `format` 成功、不記（已經有 loader）；同一個 loader 型別再登記時也清掉它的預先登記。**會晚登記的 loader 必須預先登記**（否則依賴會被永久略過）。

**依賴（Engine 推出）**：loader 經 `LoadContext` 宣告引用，拿到**不持有的** `AssetRef<U>`：
- `Reference<U>(AssetId)`；
- `ReferenceUntyped(AssetId)`：只用 id、**不帶型別**，以 catalog 那一筆的 `type` 載入；給不知道被引用者型別的 loader（timeline 的片段指音效、model）。不回傳值（沒有 `U` 可做 `AssetRef`；讀值的一方自己以 `AssetRef<T>(id)` 讀）。記成 `typeName` 空字串的 `DeclaredReference`（catalog 的 `type` 必非空，不會撞到）。照 Bevy 的 `load_untyped`（`bevy_asset/src/loader_builders.rs:113-139`，型別由 meta 推得；GYO 的 meta 就是 catalog）。不做經路徑的版本（RC-LD1）；同一個 id 宣告兩次就是兩條邊，去重是 loader 的（RC-LD2）（2026-12-16，`v8-arch-gyo2-asset-loader-deps`）；
- `ReferencePath<U>(相對路徑)`：相對於父項的檔所在目錄解析；絕對路徑、反斜線、超出根目錄的 `..`、解不成內容路徑的是 `BadReference`。store 給 `LoadContext` 注入 catalog 的路徑索引（`ContentPathIndex`），路徑換成 id；沒有項目是這個路徑 → `UnlistedReference`，兩個以上 → `AmbiguousReference`。直接呼叫 loader（沒有索引）時只記路徑、id 空。

一條引用在 store 裡的判法（先後固定）：1. 經路徑的先解成 id；2. id 在 catalog（否則 `UnknownId`）；3. `U` 的型別名合項目的 `type`（否則 `TypeMismatch`；不帶型別的引用取項目的 `type`，不判這一步）；4. 有那個（`type`、`format`）的 loader 或預先登記；兩者都沒有就**略過**（不載、不算失敗）。1～3 的失敗是邊級的依賴失敗；2 之前，id 是放入值的形式就是 `ReferenceToAddedValue`。通過的邊立刻持有依賴、需要時排工作。

- **持有依賴的是 store 的依賴邊，不是值**；父項那段生命被移除時，它的邊一起放掉。
- **循環**：每次加邊就對受影響的邊重算強連通分量（已標成循環的邊也算進圖），同一個分量裡的邊（含自我引用）全部標 `CyclicReference`、都不持有。標記與略過都是單調的：直到父項那段生命被移除都不重新持有。
- **連同依賴的狀態**（`DependencyState`，每次由邊重新推導）：自己或任何遞迴依賴還沒結束 → `Incomplete`；全部結束、自己或某個遞迴依賴失敗 → `Failed`（帶 `DependencyFailure{parent, reference, writtenPath, code}`）；全部 `Loaded` 或略過 → `Complete`。父項自己的狀態不因依賴失敗而變；失敗的依賴之後重載成功，父項回到 `Complete`（和 Bevy 不同）。
- 依賴在父項解碼完、在工作完成裡才排（Bevy 是 loader 執行中就啟動）；父項解碼失敗時依賴不載。

## 6. World 端：`AssetRequests`、`AssetView`、套用點

**設定**：
- `AssetOptions`（Product 一份，經 `ProductDescription::options`；沒給用預設）：`contentRoot`（空＝catalog 空、每個請求都是 `UnknownId`，不是啟動錯誤）、`sourceDigest`（預設開）、`maxInFlight`（預設 0＝不設限）、`byteLimits`、`executor`（不持有，要活得比 Product 久；空＝沒有執行器）。world_asset 不建執行緒：產品建 threads 的 `WorkerPool`（用哪個池、開幾條執行緒由產品選），用 world_asset 的 `WorkerPoolExecutor(WorkerPool&)` 接在 `AssetExecutor` 後面；也可以給別的執行器。`WorkerPoolExecutor` 只轉接，不開執行緒、不持有池。world_asset 因此連 `GYO::Threads`（core，手寫在它的 CMake，不走 O-6）；asset 函式庫照舊不依賴 threads。
- `AssetOptions::watch`（`AssetWatchOptions`，`engine/world_asset/AssetWatch.hpp`；AS-15）：`enabled`（預設 `false`）、`watch`（OS 層的 `FileWatchOptions`：`backend` 預設 `Auto`、`pollInterval` 預設 500 ms）與 `source`（作者的改動來源，`std::function<OS::FileWatchDrain()>`，預設空；使用者 2026-12-02 Q-B3-5 B，同 Bevy 的 `with_watcher`）。開著且給了 `source` 時用它（編輯器的 IPC、內容伺服器、測試）：套用點呼叫它、一次一個，回來的 drain 和 OS 的那份同樣處理，帶 `failure` 時記下並不再呼叫；不開 OS 層的監看，和 `GYO_FILE_WATCH` 無關。沒給時 `Configure` 對 `contentRoot` 開一個 OS 層的 `FileWatch`，由 world_asset 持有（Product 一份；asset 不認得它）；開不起來（`GYO_FILE_WATCH` 關掉時的 `Unsupported`、原生與輪詢都失敗）照常執行、不監看，記在 Product 共用處的 `AssetWatchDiagnostics`（`Counts()`：`changes == matched + ignored`、`rescans`、`rescanReloads`、`rescansNotRun`（store 沒有執行器）；`Status()`：有沒有要求、實際的後端、開不起來或之後停掉的 `OSError`），不寫日誌、不是啟動錯誤。world_asset 因此公開連 `GYO::OS`。
- `WorldAssetOptions`（每個 World，經 `WorldDescription::options`）：`applySchedule`、`applyStage`，預設 `Main`/`First`。預設骨架關掉的 World 自己指定；沒指定時是 Kernel 的 D-E1，啟動報告寫「System 'ApplyAssets' is mounted in schedule 'Main', which this Product does not have」，看得出是 world_asset 的 System（和 world_time 的先例相同）。

**生命週期**：
- `Configure`（Product 層一次）：讀 `AssetOptions`、讀 catalog；建 `AssetStore`，**由 `WorldAssetModule` 自己持有**（只有 world_asset 請求、讀、維護它；登記單位比共用處活得久，O-15）；在 Product 的共用處只 `Create` `AssetLoaderRegistry`（擁有型別的單位在自己的 `Configure` `Find` 它來登記 loader）與唯讀的 `AssetStoreDiagnostics`（件數，給測試與工具）；登記文字 loader；`OnDestroy` 時 `Shutdown(Discard)`（返回時沒有工作還在 loader 裡）。catalog 讀不了是 `ProductSetup::Report` 的 `WA-E1`（啟動錯誤，不建任何 World；store 照樣以空 catalog 建好，登記 loader 的單位找得到它）；文字 loader 登記失敗是 `WA-E2`。
- `Build`（每個 World）：登記 `AssetRequests`、`AssetView` 兩個 Resource，掛 `ApplyAssets`，給準備函式。
- 準備函式：先跑一次維護（`DropOldFirst` 時舊 World 的「丟了」在這裡處理掉），再放 `AssetRequests` 與拉一份 `AssetView`。之後的準備函式、`beforeSwap`、遊戲初始化裡命中已載好的值當場讀得到；新送出的請求下一個套用點才進視圖。
- `ApplyAssets`（每幀，在套用點；生成期間照跑）：維護，然後只在 store 的版本號變了時重拉視圖。`AssetView` 不在（作者拿掉或換掉）就重建；`AssetRequests` 不在就什麼都不做。

**`AssetRequests`**：請求入口，`Load<T>(AssetId)`、`Load<T>(AssetRef<T>)`，與放入值的 `Add<T>(key, value)`（照 Bevy 在 System 裡用 `ResMut<Assets<T>>::insert`；回 `Result<Handle<T>, AssetAddFailure>`；第 4 節），都是 `const`，System 以 `Res<AssetRequests>` 呼叫（store 有自己的鎖）。回傳只有 Handle，不帶「命中與否」；沒有讀 store 當下狀態的入口，也不給出 store。不寫進雜湊。

**`AssetView`**：store 裡**所有活著的項目**的狀態與值（照 Bevy 的 `Assets<A>` 裝全部），只在套用點與準備函式換，一幀之內的 System 都看到同一份。可移動、不可複製、建構子私有、沒有可變操作。讀法：
- `State(handle)`：請求級失敗 → `Failed`；Handle 有核心、而視圖裡沒有相同的（id、生命序號）→ `Queued`（本幀剛送出的、舊視圖配新生命、從別的 World 帶來或 Extract 來而建在本 World 上次拉取之後的）；Handle 不指向任何 id → `NotRequested`；其餘照視圖。
- `Failure(handle)`：`Failed` 背後的失敗（請求級或 id 級），否則空。
- `Get(handle)`、`Get(AssetRef<U>)`：`Loaded` 且 C++ 型別相合時回 `const T*`，否則空；指標只在這次 System 執行期間有效。父項的連同依賴是 `Complete` 時，非循環、非略過的依賴一定讀得到。
- `Life(AssetRef<U>)`：參考指的那個 asset 在這份視圖裡的生命序號（同 Handle 的：重新載入是新的序號），讓指同一個值的參考與 Handle 鍵得一樣；視圖裡沒有它的紀錄時是 0（渲染管線線 B2：材質檔的圖與 shader，[渲染管線宣告](render-pipeline-declaration.zh-Hant.md)第 18.11 節）。
- `SourceDigest(handle)`：SHA-256 的文字；沒算或沒讀檔時空。
- `Ready(一組 UntypedHandle)` → `AssetReadiness`：`allFinished`（每一筆 `Loaded` 或失敗；`WaitingForLoader`、`Queued` 不算結束）、`complete`（每一筆 `Loaded` 且連同依賴 `Complete`）、`dependenciesFinished`、`loaded`／`failed` 筆數、`failures`（`AssetReadyFailure`：屬於這組的哪個 Handle、父項、id、碼）、`skipped`、`waitingForLoader`、`ids`（整串）。`UntypedHandle` 從任何 `Handle<T>` 隱式轉來。
- `Unfinished(一組 UntypedHandle)`：還沒結束的筆數。
- `Failures()`：所有活著、狀態 `Failed` 的項目（id、嘗試序號、碼）。日誌記下看過的，比一比就知道哪些是新的失敗。
- `Revision(handle)`、`Revision(AssetRef<U>)`：這段生命的第幾個值（第一個 1，每次重載換值加一；沒有記錄時 0）。（life、revision）認得出一個值：要以值為鍵保留東西的（render 的貼圖、網格、shader）兩個都放進鍵，不會漏掉換值（AS-15）。
- `Modified()`：這次重拉時，和這個 World 上一份視圖相比，（id、life）相同、上一份已經有值、`revision` 變大的 id，照 id 的字串排序；準備函式的第一份、新的生命、這個套用點沒有重拉時都是空的。和同一個套用點送出的 `AssetModified` 是同一組（第 8 節）。
- `ReloadFailures()`：活著、`Loaded`、最近一次重載失敗的項目（id、嘗試序號、碼），同 `Failures()` 的用法；不混進 `Failures()`。
- `TypeOf(id)`：活著的項目的 catalog `type`（沒有記錄時空），給讀 `AssetModified` 的人分型別。

讀取畫面、淡出、等哪些才開始 tick 是作者的事；單筆到了就看得到，「先看到地面才看到樹」要作者用就緒查詢擋住。

**換 World、多 World**：store 在 World 外，Handle 的引用計數跨 World 有效。兩個 World 請求同一個 id 只載一次、只存一份。`BuildNewFirst` 的新 World 請求同樣的 id 一定命中；`DropOldFirst` 時舊 World 先銷毀、準備函式先維護，沒有別的 World 持有的就重讀——作者要不重讀，就把 Handle 放進自己標 `CarryOver` 的 Resource。回主選單另建 Product 時重新載入。

## 7. 狀態、錯誤與件數

**狀態**（`AssetState`）：`NotRequested`、`WaitingForLoader`、`Queued`、`Loading`、`Loaded`、`Failed`。

**錯誤**（`AssetLoadFailureCode`；放入值另有 `AssetAddFailureCode`；都是 E2：回報，store 不記日誌、不重試、不讓 World 中斷）：

| 級 | 碼 | 怎麼出現 |
|---|---|---|
| 請求級 | `UnknownId`、`TypeMismatch` | Handle 帶失敗、不持有東西，不碰項目 |
| 放入（`AssetAddFailureCode`） | `StoreClosed`（store 已關閉）、`TypeNameTaken`（型別名屬於別的 C++ 型別）、`TypeMismatch`（key 活著、型別名不同） | `Add` 回的 `Result` 帶失敗；什麼都不放入，算進 `addsRefused` |
| id 級 | `NoLoader`、`BadSettings`、`NoExecutor`、`NotFound`、`ReadFailed`（含讀檔或算雜湊時丟的例外）、`TooLarge`、`LoaderFailed`（detail 帶 loader 的碼）、`LoaderThrew`（`catch (...)`，detail 帶 `what()`） | 項目 `Failed`；再請求照第 4 節重判 |
| 邊級 | `BadReference`、`UnlistedReference`、`AmbiguousReference`、`UnknownId`、`TypeMismatch`、`CyclicReference`、`ReferenceToAddedValue`（引用指到放入值的 id）；依賴本身的失敗帶它自己的碼 | 父項自己的狀態不變；連同依賴是 `Failed`，帶 `DependencyFailure` |
| 啟動錯誤 | catalog 的 (A) 規則（`WA-E1`）、文字 loader 登記失敗（`WA-E2`） | `ProductSetup::Report`，收進 `ProductStartupReport` |
| 登記 | `FormatTaken`、`FormatPreregistered`、`TypeNameTaken`；預先登記另有 `FormatNotTaken` | 登記的回傳值；那個 loader 不登記（預先登記什麼都不記）。回傳值只是設定錯誤的回報，System 不拿它分支判定 |
| E0 | 同一條執行緒重入 store 的鎖；建 store 時 catalog 項目有重複 id，或 id 是放入值的形式（`IsAddedAssetId`）；`Add` 的 key 是空的（在 store 有任何變動之前） | `GYO_ASSERT` |

要不要因為載入失敗結束遊戲，由作者的 System 決定（回 `Err` 就是作者把 E2 升成 E1）。

**件數**（`AssetStoreCounts`，AS-8）：
- 請求：`requests == hits + revives + newLives + requestFailures`；`newLives == newLivesQueued + newLivesWaiting + newLivesNoLoader + newLivesBadSettings + newLivesNoExecutor`。
- 引用：`references == referenceHits + referenceRevives + referenceNewLives + referenceSkipped + referenceFailures + referenceCyclic`；後來被標成循環的邊從原本那一類移到 `referenceCyclic`。
- 工作：`jobsQueued == jobsLoaded + jobsFailed + jobsCancelled + jobsDiscarded + jobsWaiting + jobsInFlight`；沒有排隊與在飛時就是宣告 5.8 的等式。
- 維護：`dropsTaken == dropsStale + dropsSkipped + removals`。
- 放入值：`adds*` 數呼叫，`added*` 數值。`adds == addsNew + addsReplaced + addsRefused`（每次 `Add`：新的一筆、取代活著的值、被拒）；`addsNew == addedRemoved + addedDiscarded + addedAlive`（每一筆新的值：被維護移除、關閉時放掉、讀件數當下還活著；`addedAlive` 是值表的大小，和 `jobsWaiting` 一樣在讀的時候算）；`addedRemoved` 是 `removals` 的一部分。請求放入值的 id 照請求的等式記（命中、救回或請求級失敗），不會是新生命。
- 重載：`reloads == reloadsQueued + reloadsIgnored`；`reloadsUnchanged` 是戳記沒變、算進 `jobsCancelled` 的重載工作；重載的工作照舊在工作的等式裡，`reloadsReplaced`、`reloadsFailed` 是 `jobsLoaded`、`jobsFailed` 裡屬於重載 `Loaded` 項目的那一部分。循環被重載解開的邊，從 `referenceCyclic` 移回請求那一支（引用的等式照樣成立）。
- 丟棄件數只留在 store 的計數裡：Product 結束時 World 已經沒了，E3 的記錄沒有可寫的地方。

## 8. 決定性與雜湊函式

- id 是 catalog 的字串，和請求順序、完成時序、World 的歷史都無關。全部結束之後，store 的內容和完成順序無關；哪一筆在哪一幀讓 World 看到依完成時序。
- asset 的視圖不是判定資料，回滾 Module 不存它、不倒回它。到達時刻要影響判定，走 `rollback.Input<T>`；否則判定用的內容要在進判定之前載完，而且 Handle 要一直持有（AS-7）。
- **換值（熱重載）的通知有兩種，作者選用**（渲染管線宣告第 20 節，`v8-arch-gyo2-render-b3`；使用者選 C，HANDOFF `v8-arch-gyo2-render-b3-q3`）：
  - **輪詢**：`AssetView::Revision`（值的序號）與 `Modified()`（這次重拉時換了值的 id）。不會漏：讀者哪一幀來比都比得出來。要持有副本、跟上最新版的（例：render 的貼圖、網格、shader）用這個。
  - **Kernel 的 `Message` `AssetModified{id}`**：只在套用點（`ApplyAssets`）送；同一次重拉換了值的 id **照 id 的字串排序**、每個 id 一筆，和同一個套用點的 `Modified()` 是同一組；準備函式的第一份視圖與新的生命不送。有壽命：讀者沒跟上、紀錄被修剪掉就漏（`DroppedMessages` 記得到）。換了就反應一次的（例：提示、音效）用這個。
  - 排序讓同一組換值在任何完成順序下寫出同樣的紀錄、同樣的 `World::Summary`；**哪一幀送出**仍依完成時序（同視圖），所以要比對 Summary 的 World（權威、回滾）不開監看。監看沒編進去或沒開時一筆都不送。
- 雜湊函式（給 `World::Summary`）：

| 型別 | 寫什麼 | 在哪 |
|---|---|---|
| `AssetId` | id 的字串 | asset，`HashValue(Sink&, const AssetId&)` |
| `Handle<T>` | id 的字串（不含型別、不含 store 的索引） | asset，經 `AssetId` 的那一個 |
| `AssetRef<T>` | id 的字串 | asset，經 `AssetId` 的那一個 |
| `AssetRequests` | 什麼都不寫 | world_asset |
| `AssetView` | 什麼都不寫（依完成時序變；換值的輪詢讀法見上） | world_asset |
| `AssetModified` | id 的字串 | world_asset，經 `AssetId` 的那一個 |

asset 的三個是受約束的泛型：`Sink` 要能用自己的雜湊函式寫字串（`Detail::HashesText<Sink>`；Kernel 的 `Hasher` 符合），所以 asset 不依賴 Kernel，經 ADL 接上 Kernel 的客製點。

## Design Invariants

守衛欄的寫法：行為測試寫 doctest 的案例名（ctest 的名字是冒號前的群組：`asset.<群組>`、`world_asset.<群組>`）；負向編譯樣本寫標記（`tests/common/world_asset/compile_fail/AssetContractSample.cpp`，判法是「靜態斷言失敗＋標記在同一行」，configure 時跑）；突變寫 id（清單見頁首）。「延後」照 `v8-arch-gyo2-guards-after-mechanism-stable`：綁實作方式的掃描守衛，等 scenario test 通過才立。

- **AS-1 資產管理在 World 外；System 不持指標。**
  - 每個 Product 一個 `AssetStore`，由 world_asset 在 `Configure` 建、由 `WorldAssetModule` 持有；Product 的共用處只放它的 `AssetLoaderRegistry` 與唯讀的 `AssetStoreDiagnostics`。值只在 store 裡。
  - World 端只有 `AssetRequests` 與 `AssetView` 兩種 Resource；元件裡只有 `Handle<T>`、`AssetRef<T>` 或 `AssetId`。
  - GPU 資源是 render 的 Resource；渲染 World 讀別的 World 的資料只經 Extract。store 不是哪個 World 的資料，渲染 World 也經自己的 `AssetView` 讀它，不算跨 World 讀。
  - 守衛：行為測試 `scenario: generate, share, load a save (BuildNewFirst, DropOldFirst), a missing id, the counts`（兩個 World 請求同一個 id 讀檔計數不增加、讀到相等的值；`BuildNewFirst`、用 `CarryOver` 持有的 `DropOldFirst` 換 World 後不重讀；不持有的 `DropOldFirst` 重讀一次）；`scenario: two Worlds of a Product share one store: one read, one value (AS-1)`。專屬突變 `aw-one-store-per-world`（每個 World 各建一個 store：兩個 World 讀到不同的物件）。掃描延後。
- **AS-2 核心不認得格式。** asset 與 world_asset 不解析任何內容格式（catalog 的 JSON 是 asset 自己的契約；文字 loader 只驗 UTF-8）。格式由擁有型別的 Module 登記 loader；第三方只在該 Module 的 `src/adapters/<組件>/`，私有 link。
  - 守衛：`catalog: what the rules deliberately accept reads`（範例 `valid/type-without-loader`）；`store: a loader can come after a request failed with NoLoader`；`store: registration refuses a taken pair and a taken type name; the same loader again is idempotent`；`loader: the text loader checks UTF-8 and hands the bytes over unchanged`。突變 `as-store-format-taken`、`al-utf8-overlong`、`al-utf8-surrogate`、`al-utf8-continuation`。
- **AS-3 loader 是不依賴 ECS、可直接呼叫的純函式。** 輸入位元組、settings、`LoadContext`（id、路徑、上限）；輸出值或失敗；不碰 World、不讀時鐘、不持全域可變狀態；只連 `GYO::Asset` 就能呼叫。
  - 守衛：測試執行檔 `gyo_asset_tests` 只連 `GYO::Asset`；`loader: the same input twice gives the same result`；`loader: two threads of 1000 calls each give what one thread gives`；`loader: a loader that declares references gives the same list twice`。突變 `ar-ref-id-recorded`。CMake 掃描延後。
- **AS-4 IO 不碰 World；值只在 store 的鎖下、由完成的工作寫進表；World 只在套用點拉視圖。** 讀檔與解碼在 World 執行緒之外；`AssetView` 只在 `ApplyAssets` 與 world_asset 的準備函式換，一幀之內看到同一份。
  - 守衛：`view: a job that finishes in the middle of a frame is seen at the next apply point, not in that frame`；`view: an older view against a newer life is Queued, with no value (5.7)`；`view: an AssetView an author removed is built again by the apply System`；scenario test 的 `beforeSwap`（準備函式拉的視圖）；樣本 `GYO_ASSET_SAMPLE_VIEW_HAS_NO_MUTATION`。突變 `aw-apply-mid-frame`、`aw-view-life`、`aw-sample-view-mutation`、`as-store-in-flight-unlimited`、`aw-prepare-no-view`、`aw-view-rebuilt-empty`、`aw-unseen-dependencies-finished`。
- **AS-5 身分在請求時給，而且就是 id。** Handle 在請求時同步給出、指向 id；全部結束之後，任何完成順序、任何發佈切分都得到相同的 store 內容（不比生命序號、嘗試序號與 `revision`）。
  - 守衛：`equiv: every completion order ends in the same store contents`；`equiv: dropping and requesting while jobs run ends as when every job runs at once`；`equiv: a cycle and a self reference end the same in both completion orders`；`threads: threads requesting, dropping and taking maintenance at once end as the controlled run`；`depend: a cycle closed through an edge already marked is marked too`。突變 `as-store-cycle-skips-marked-edges`。
- **AS-6 持久鍵是 id 字串；store 內部索引只在行程內。** id 可進內容、存檔、權威資料；`Handle<T>`、`AssetRef<T>`、`AssetId` 的雜湊只用 id 字串。持久鍵指 catalog 的 id：放入值的 id（`Add`，`AddedAssetId(key)`＝`+`＋呼叫端的 key）只由 key 決定、和放入順序與 store 的內部索引無關，但它指的值只在放入的那個 store、這個行程裡（同 Bevy 的 `AssetId::Uuid` 配 `insert`），不進內容、存檔與權威資料（2026-12-16 補，同日改成呼叫端給 key）。
  - 守衛：`summary: two catalogs listing the entries in different orders give the same Summary for the same Handles`；`summary: a new game and a save loaded into the same level give the same Summary`；`store: a Handle of another store reads as null`（Handle 裡的索引只對它的 store 有意義）。突變 `aw-hash-index`、`as-store-read-other-store`。
- **AS-7 「何時載完」與內容身分不是 asset 的規則；asset 提供能力。** asset 給狀態與就緒查詢（連同依賴，輪詢），保證同位元組同值（AS-3），並給每個 id 的原始位元組雜湊（預設開、可關）。要不要等、轉場、比不比雜湊與不同時怎麼辦，屬作者或網路 Module；到達時刻要影響判定，走 `rollback.Input<T>`。**判定用內容的 Handle 要一直持有**，放在沒有用 `rollback.` 登記的 Resource 裡；否則回滾倒回後再 `Load`，別的 World 的維護可能已經移除它，得到 `Queued`。
  - 守衛：`store: the source digest is the SHA-256 of the bytes read, or not computed`（開：同位元組同雜湊、改一個位元組不同、等於 `Sha256` 直接算的值；關：讀出空）。突變 `as-store-digest-always`。「asset 不拿雜湊做判斷」靠本頁與審查。
- **AS-8 錯誤只回報。** 請求級與 id 級的失敗是 E2，在狀態與就緒查詢裡；依賴的失敗帶 `DependencyFailure`；catalog 的資料規則是啟動錯誤，loader 登記的檢查回給登記的一方；不寫日誌、不自己重試、不讓 World 中斷；工作、請求、引用、維護的件數等式成立（第 7 節）。
  - 守衛：`store: a request is refused at the request level without the lock and without an info`；`store: id-level failures of a job carry their codes`；`store: without an executor a request that needs a job is NoExecutor`；`store: Shutdown discards or drains`；`store: Shutdown waits for a job that is already in its loader, in both modes`；`view: request-level failures are the Handle's, and touch no item`（請求級失敗的一組不是 `complete`）；`view: content that breaks the catalog's rules is a startup error reported from Configure`；scenario test 的件數突き合わせ（第 8 段）與 `OnDestroy` 的丟棄件數。突變 `as-store-request-type-unchecked`、`as-store-discard-forgets-in-flight`、`as-store-cancel-uncounted`、`as-store-cyclic-count-not-moved`、`as-store-shutdown-waits-running`、`aw-no-on-destroy-shutdown`、`aw-request-failure-complete`。
- **AS-9 介面與格式、位置分開。** 作者只用 id；catalog 把 id 對到（`type`、`path`、`format`、`settings`）；選 loader 用（`type`、`format`）；加一種格式（含引擎格式）＝登記一個 loader＋改 catalog 項目，不改請求的 API 與核心。
  - 守衛：`store: the same id moved to an engine format gives the same value`（同一 id 從 `.txt` 改指到 `gyotxt`）；`store: registration refuses a taken pair and a taken type name; the same loader again is idempotent`。突變 `al-type-name`、`as-store-same-loader-refused`。
- **AS-10 載好的值不可變。**
  - **(a) 物件不改**：發佈之後不再改變；World 端只拿得到 `const` 存取。守衛：樣本 `GYO_ASSET_SAMPLE_VIEW_GET_IS_READ_ONLY`、`GYO_ASSET_SAMPLE_VIEW_HAS_NO_MUTATION`、`GYO_ASSET_SAMPLE_VIEW_IS_NOT_COPY_ASSIGNABLE`、`GYO_ASSET_SAMPLE_VIEW_IS_NOT_CONSTRUCTIBLE`（各有對照組）。突變 `aw-sample-view-get-writable`、`aw-sample-view-mutation`、`aw-sample-view-copy-assign`、`aw-sample-view-construct`。
  - **(b) 綁定只有 store 換**（2026-12-01 改寫，渲染管線宣告第 20.6 節）：一段生命的第一個值在第一次完成時發佈；之後只有重載（`Reload`）能在**同一段生命**裡換值，每次 `revision` 加一；工作的結果只在（生命序號、嘗試序號）都是最新時發佈。值本身照 (a) 不可變。守衛另加 `store: an older reload that finishes after a newer one was queued is cancelled`、`store: a reload keeps the life and gives the same Handle the new value`；突變 `rl-new-life`、`rl-revision-not-incremented`、`rl-first-revision`、`rl-stale-attempt-published`（`tests/common/asset/reload_mutations.json`）。守衛：`store: the result of an old life arriving late is cancelled`。突變 `as-store-complete-ignores-life`。
  - **(c) loader 的 `T` 要 const 並行安全、解構不綁執行緒**：沒有 `mutable` 成員、沒有惰性快取、沒有非原子的內部計數；解構可以在任何執行緒發生。作者要改就複製一份；字型的 glyph 快取這類可變狀態放在擁有型別的 Module 自己的 Resource。守衛：`store: the last holder of a value on another thread destroys it, once`；其餘只靠審查（C++ 擋不住 `mutable`）。
- **AS-11 World 的資料不上鎖；store 有自己的一把鎖。** World 的資料只經套用點與交換點批次進入，World 內不需要鎖。System 呼叫 store（`Load`、套用點、登記）時拿 store 自己的鎖；持鎖只做表的操作（查、改欄位、加依賴邊、重算受影響的強連通分量、建視圖內容），不讀檔、不解碼、不呼叫 loader 作者的函式、不交工作給執行器、不解構值。成立的條件：
  - Handle 與 `AssetRequests` 不提供讀 store 當下狀態的入口，`AssetRequests` 不給出 store；Handle 的核心與生命序號是私有的（`Detail::HandleAccess`）；store 不在 Product 的共用處（只有 world_asset 持有），共用處的 `AssetStoreDiagnostics` 只有件數與 `Probe`；
  - `Load` 的回傳除了 Handle 帶的生命序號（只用來判「視圖比 Handle 舊 → `Queued`」）之外不帶 store 的當下狀態；
  - 登記與預先登記的回傳值只是設定錯誤的回報，System 不拿它分支判定；
  - 讀狀態一律經 `AssetView`；System 不呼叫 store 的讀取與維護入口（`Request`／`Read`／`Pump`／`Probe`，給不建 World 的使用者；靠審查），登記經 `AssetLoaderRegistry` 可以。
  - 守衛：樣本 `GYO_ASSET_SAMPLE_HANDLE_HAS_NO_STATE`、`GYO_ASSET_SAMPLE_HANDLE_HAS_NO_GET`、`GYO_ASSET_SAMPLE_HANDLE_BODY_IS_PRIVATE`、`GYO_ASSET_SAMPLE_HANDLE_LIFE_IS_PRIVATE`、`GYO_ASSET_SAMPLE_REQUESTS_HAVE_NO_STATE`、`GYO_ASSET_SAMPLE_REQUESTS_GIVE_NO_STORE`；`store: a job decoding does not block a request`；`store: the store holds no lock while it submits, destroys a value or reads settings`（測試執行器的 `Submit`、測試型別的解構子、測試 loader 的 settings 解讀各回呼 store，持鎖時就是重入斷言）。突變 `aw-sample-handle-state`、`aw-sample-handle-get`、`aw-sample-handle-body`、`aw-sample-handle-life`、`aw-sample-requests-state`、`aw-sample-requests-store`、`as-store-request-submits-locked`、`as-store-decodes-locked`、`as-store-completion-submits-locked`、`as-store-destroys-locked`、`as-store-settings-locked`。「持鎖讀檔」與樣本以外的「沒有這種成員」靠審查。跨組件的通則登記在 `docs/cross-component-rules.md` 的 CCR-6。
- **AS-12 catalog 是 asset 擁有的 Data Contract。** 格式、Version、Validation Rule 在本頁第 3 節；AssetBuilder、Script、手寫產生的 catalog 一樣有效；執行期讀，沒有處理的內容不需要 build 的產物；asset 函式庫提供讀、寫、驗證，AssetBuilder 照它寫（其他工具不寫 catalog，工具交互模式 A）。`path` 是**來源**的內容路徑，`format` 是來源的格式；組裝照部署的 catalog 寫出執行期讀的內容：沒有處理器的項目原樣，有處理器的項目在同一個路徑換成處理後的位元組，`format` 與 `settings` 換成處理器給的（第 10 節，2026-11-30 補）。
  - 守衛：`catalog: every invalid example is refused with the code of its rule`（`contract/invalid/` 29 份）；`catalog: what the rules deliberately accept reads`；`catalog: master's content passes as it was`；`catalog: what is written reads back equal`；`catalog: writing checks the same rules as reading`；`catalog: one catalog read alone is checked for repeated ids`；(B) 組：`store: registration refuses a taken pair and a taken type name; the same loader again is idempotent`、`store: preregistration conflicts in three directions`、`store: preregistering a format its registered loader does not take is refused`、`store: BadSettings both ways`。突變 `as-id-charset`、`as-id-length`、`as-id-length-edge`、`as-path-dotdot`、`as-path-backslash`、`as-entry-content-json`、`as-catalog-content-json`、`as-catalog-twice`、`as-version-unknown`、`as-unreadable-code`、`as-id-twice-within`、`as-id-twice-across`、`as-no-format`、`as-extension-last-segment`、`as-format-charset`、`as-settings-object`、`as-shader-bundles-required`、`as-unknown-dropped`、`as-unknown-refused`、`as-write-format`、`as-write-settings`、`as-write-preserved`、`as-write-validates`、`as-store-preregister-not-taken`。
- **AS-13 依賴由 Engine 推出。** loader 經 `LoadContext` 宣告引用（id 或 catalog 裡的路徑），拿到不持有的 `AssetRef`；只用 id 的引用可以不帶型別，型別取 catalog 那一筆的，不判 `TypeMismatch`；持有依賴的是 store 的依賴邊；就緒查詢的「好了」包含遞迴的全部依賴；父項自己的狀態不因依賴失敗而變；依賴的（`type`、`format`）在這個 Product 沒有 loader 也沒有預先登記就略過，略過是單調的，所以會晚登記的 loader 必須預先登記；同一個強連通分量裡的邊全部是 E2 `CyclicReference`、都不持有，結果和完成順序無關。
  - 守衛：`depend:` 群組 14 案（鏈、鏈頭放掉、菱形、循環兩種順序、自我引用、經已標循環的邊閉合、依賴失敗與父項、經路徑引用、邊級 `UnknownId` 與 `TypeMismatch`、略過與單調、祖先回復、邊級失敗不回復、父項解碼失敗、`AssetRef` 不持有）＋不帶型別的 4 案（以項目的型別持有、`UnknownId`、略過、自我引用是循環）；`loader: ReferenceUntyped records the id with no type name, in order with the typed ones`；`loader: ReferencePath refuses what cannot name a content file`；`loader: with a path index, ReferencePath maps a path to an id or names why not`；`view: readiness with dependencies, a loader still to come, a skipped and a failed reference`；`depend: a failed dependency is read again by each parent that finishes after it (5.5, as Bevy)`；`store: a Failed(NoLoader) asset waits once its loader is preregistered and it is requested again`。突變 `ar-ref-bad-recorded`、`as-store-cycle-not-marked`、`as-store-cycle-skips-marked-edges`、`as-store-skip-ignores-preregistration`、`as-store-edge-type-unchecked`、`ar-untyped-typed`、`as-store-untyped-type-checked`、`as-store-untyped-unknown-skipped`、`as-snapshot-finished-early`、`as-store-edge-reloads-failed`、`as-store-noloader-then-waits`、`as-snapshot-root-failed`、`as-store-pump-one-round`、`as-store-edge-holds-nothing`。

  - **重載之後**（2026-12-01，渲染管線宣告第 20.6 節）：換值時重算強連通分量，新值不再構成的循環，那條 Cyclic 的邊改回持有（對目標走一次請求的三支），計數從 `referenceCyclic` 移回請求那一支；換值之後同樣和完成順序無關。守衛 `store: a cycle a reload breaks holds its edge again`、`store: two completion orders of the same reloads end in the same contents`；突變 `rl-cycle-kept`。
- **AS-14 資產處理**（2026-11-30，`v8-arch-gyo2-asset-processing`）。組裝以（`type`、來源 format）找這個產品帶的單位登記的處理器，經 version 2 的命令列契約處理（第 10 節；回 0 時恰好是「處理」或「原樣部署」〔`--keep`，2026-12-03 渲染管線 F1〕之一，原樣部署的項目照來源部署、catalog 項目不改）；指紋＝處理器（名、版本、命令、命令裡指到的檔的雜湊）＋項目（type、format、settings）＋來源位元組，命中另要每個 `--dependencies` 檔的雜湊不變；全部成功才寫 stage，stage 的每個檔原子替換；處理器失敗是建置失敗、訊息帶 id 與處理器原樣的輸出；同一個來源被兩個 id 指時 type、format、settings 要相同，處理過的來源不能同時被另一個 id 原樣部署。
  - 守衛：`tests/common/assembly/test_asset_processing.py` 全部（P-1～P-4）；`test_content_lifecycle.py` 的 `test_a_processed_entry_reaches_build_install_and_preview_and_only_its_change_runs_again`；`test_package_checks.py` 的 `test_declared_catalog_and_processed_inventory_is_accepted`。突變 `tests/common/assembly/mutations.json` 的 `ap-` 15 個（`ap-register-overwrites` 以外）。
- **AP-B 處理器的登記**（建置層，2026-11-30）。擁有格式的單位以 `gyo_register_content_processor` 登記；只有被選、被設定的單位登記得到（SDL-2）；只有帶它的產品用它；同一（type、from）只能一個；內容目標在 Plugin 設定之後由 `gyo_finalize_content` 建、排在處理器的 `DEPENDS` 之後；擁有型別的 Module 以 `gyo_require_content_processor` 宣告「一定要處理」的格式，產品沒有它的處理器時組裝失敗（P5）。
  - 守衛：`cmake.ContentProcessor`（`tests/common/cmake/ContentProcessorTests.cmake`）；`test_asset_processing.py` 的 `test_a_required_format_without_a_processor_fails_assembly`。突變 `ap-register-overwrites`、`ap-p5-unchecked`。

突變的 `guards` 欄沒有寫 DI、只守宣告第 5 節規則的 32 個（守的條文寫在各自的 `guards` 欄）：catalog 與 loader `as-extension-lowercase`、`al-formats`、`al-text-unchanged`；整檔讀取 `rw-too-large-code`、`rw-limit-edge`、`rw-not-found`；經路徑的引用 `ar-ref-above-root`、`ar-ref-absolute`、`ar-ref-parent-directory`、`ar-ref-dotdot`、`ar-path-unlisted`、`ar-path-ambiguous`；store 的演算法 `as-store-skip-ignored`、`as-store-skip-not-used-up`、`as-store-request-level-core`、`as-store-start-ignores-life`、`as-store-no-executor-code`、`as-store-orphan-waits`、`as-store-drain-does-not-wait`、`as-store-pull-always`、`as-store-removal-keeps-version`、`as-store-read-ignores-type`、`as-snapshot-failure-parent`；(B) 組 `as-store-bad-settings-not-first`、`as-store-register-ignores-preregistration`、`as-store-preregister-ignores-loader`、`as-store-preregister-ignores-preregistration`、`as-store-type-name-taken`；World 端（合併前設計審查加的）`aw-prepare-no-maintenance`、`aw-apply-no-maintenance`、`aw-waiting-finished`、`aw-world-options-ignored`。

- **AS-15 熱重載**（2026-12-01，渲染管線宣告第 20 節 `v8-arch-gyo2-render-b3`；使用者 Q-B3-1 B、Q-B3-2 B、Q-B3-3 C；2026-12-02 Q-B3-5 B）。store 的 `Reload` 照狀態分（第 4 節）：`Loaded` 的狀態留 `Loaded`、舊值照讀，成功時換值並換依賴邊（先加新邊、再放舊邊），失敗時只記重載失敗；`Queued`／`Loading` 的排新的工作、舊的結果取消；`Failed` 的重判；不連鎖重載父項。每個工作讀檔前經 engine/io 記（修改時間、大小），重載的工作和上次相同就不讀、不換值。監看是 `AssetWatchOptions`（預設關、Product 一份），改動的來源是作者給的 `source` 或（預設）OS 層的 `FileWatch`，都由 world_asset 持有；改動**只在套用點拉**，路徑照 catalog 對到 entry；`rescan` 時開 store 的戳記比較工作（`StartChangedScan`），結果在之後的套用點才重載；`FileWatch` 開不起來或來源停掉照常執行、記在 `AssetWatchDiagnostics`（停掉的來源關閉）。World 在套用點看到新值（AS-4）。換值的通知有兩種、作者選用（第 8 節）：`Revision`／`Modified()`（不會漏）與 Kernel 的 `Message` `AssetModified{id}`（只在套用點送、同一次重拉照 id 排序、一個 id 一筆、和 `Modified()` 同一組、有 `HashValue`）；`ReloadFailures()` 給重載失敗。監看是 Product 一份：帶權威或回滾 World 的產品開了＝接受判定內容可能中途換（AS-7）；在重演的 schedule 讀 `AssetModified` 是 RB-E8。
  - 守衛：`asset.store` 的重載案（`ReloadTests.cpp`）、`world_asset.watch`、`world_asset.view` 與 `world_asset.summary` 的重載案（`WatchTests.cpp`）、`os.file_watch`。突變 `tests/common/asset/reload_mutations.json`、`tests/common/world_asset/reload_mutations.json`。

### Replacement Criteria

符合任一條時，停下來交使用者決定「修還是重建」：

- **RC-AS1**：日後的地圖 Module 用 asset 的 id 與上限表達不了它的串流（例：region 要在對局中進碰撞，而 `rollback.Input<T>` 表達不了），而必須在 asset 核心加特例。
- **RC-AS2**：每加一種格式都要改 asset 核心，或某個 loader 必須碰 World 才寫得出來。
- **RC-AS3**：Product 一份的代價超出預算：回主選單另建 Product 的重載時間，或多個 Product 要共用同一份內容（今天沒有這種 Feature）。這時才看行程級。
- **RC-AS4**：子 asset 成為點名的 Feature（這時才做 `#label`）；或某個 loader 的依賴必須在解碼中途拿到依賴的值才解得下去（今天的引用只宣告、不等值；這時父項也要跟著依賴重載，渲染管線宣告 RC-B3-3）。熱重載那一半已在 2026-12-01 做（AS-15）。
- **RC-AS5**：World 看到結果時，交換點或編排層需要知道 asset 的型別或語意（和 RC-O8 同類）。
- **RC-AS6**：事先轉檔的路已由第 10 節做成（2026-11-30）：請求的 API、Handle、id 不改，處理過的檔部署在同一個路徑，經路徑的引用照舊解得到。這條改成：處理必須改請求的 API、Handle 或 id（違反 AS-9），或必須改變部署的路徑。
- **RC-AS7**：某個 Feature 需要在最後一個 Handle 消失後保留值（寬限），或渲染那批要在上傳 GPU 之後丟掉 CPU 的副本（第二段釋放）。
- **RC-AS8**：執行期讀 catalog 的成本（啟動時間、記憶體）超出預算，或 catalog 必須由 build 產生才能保證一致（像 Unity）。
- **RC-AS9**：World 的資料需要鎖才保得住；或 store 的鎖必須含讀檔或解碼；或 `Load` 等鎖、套用點持鎖的時間超出預算；或某個點名的型別做不到 AS-10 (c)。日後 schedule 改成 Parallel 時，多個 System 同時 `Load` 的 `AssetRequests` 要重看。
- **RC-LD1**：有 loader 需要以**路徑**引用、而型別不由它決定的檔（這時要先定 AssetBuilder 匯入時怎麼替沒有型別的新條目定 `type`；`tools/asset_builder/src/Import.cpp:140`、`:209`）。
- **RC-LD2**：對引用去重今天由 loader 各自做：`UiDocumentLoader`（字型、貼圖，`engine/modules/ui/src/UiDocumentLoader.cpp:16-19`、`:49-51`）與 `TimelineLoader`；`FbxLoader`、`MaterialLoader` 不去重，同一個 id 是兩條邊（`ids` 去重，`referenceHits`、同一父項的 `failures`／`skipped` 會多列）。第三個 loader 也要去重、或重複的邊造成看得見的問題（例：`Ready.failures` 重複列）→ 把去重移到 `LoadContext`，保留第一次的順序（Bevy 的 `dependencies` 是 set，`crates/bevy_asset/src/loader.rs:386`）。
- **RC-LD3**：作者要某種片段軌的素材不隨 timeline 預載（例：長音樂要串流），或某種軌的 `asset` 不是 catalog 的 id → `TimelineSettings` 加「不宣告的種類」，或由登記讀軌的一方宣告它的種類引不引用素材（今天全部宣告，同 Bevy、Godot 的預設；作者的出口只有不登記那個型別的 loader＝略過）。
- **RC-AP1**：處理要看別的 asset 的**處理結果**（例：材質要等 shader 處理完才能驗參數；Bevy 的 process dependency）→ `--dependencies` 擴成 id、照依賴排順序。
- **RC-AP2**：發版要跨平台共用同一份內容，或網路要比處理過的內容身分 → 部署帶多平台的結果（Godot 的 `path.<feature>`）或雜湊改讀來源（第 9 節的限界）。
- **RC-AP3**：組裝的時間超出預算（貼圖壓縮進來後最可能）→ 並行處理，或處理器一次吃多個項目。
- **RC-AP4**：快取的大小成問題 → 加清理（照來源刪沒用到的）。
- **RC-AP5**：作者要對某一項不處理（例：UI 的 PNG 不壓縮）→ `settings` 加處理器自己讀的開關，或 catalog 加欄位（升不升版到時判）。
- **RC-AP7**：兩個組裝要同時寫同一份快取（例：多個建置目錄共用一份快取、或建置圖讓同一產品的組裝並行）→ 快取改成以指紋為鍵、內容不可變（ccache、Bazel action cache 的做法；處理後才知道的依賴用 ccache 的兩層 manifest）。
- **RC-AP6**：開發時要「改來源就自動重處理」，或熱重載要「只重做一項」的入口 → 常駐的監看工具（B3 或工具卡）。
- **RC-IM1**（日後 image Module 的 DI 節）：不可信來源的圖成為 Feature，或 stb_image 的缺陷影響我們的內容，就換 adapter。

RC-AS10（凍結後只准相同）隨凍結機制撤回（宣告第 22 節，使用者決定 13）。

## 9. 範圍的限界

- asset 自己只有文字 loader；擁有型別的 Module 的第一個 loader 是 audio 的 `WavLoader`（`sound`／`wav`，`v8-arch-gyo2-audio-clip-loader`）。宣告引用的 loader：`MaterialLoader`、`UiDocumentLoader`、`FbxLoader`、`VoxelMapLoader`（型別已知）與 `TimelineLoader`（片段的素材，不帶型別）。
- 執行器 adapter：world_asset 的 `WorkerPoolExecutor`（使用者 2026-11-23「adapter 照建議放 world_asset」，核准後加入）。用真 pool 的案例是 `scenario: threads' WorkerPool behind an AssetExecutor loads what two Worlds request`（兩個 World、兩條執行緒）；`Shutdown` 的兩種模式由 store 層的案例擔保，沒有用真 pool 的案例。
- 預算延後：沒有載入時間、記憶體、catalog 讀取時間、雜湊成本、等鎖時間的判定。
- World 層的真執行緒：經 Product 入口今天不能兩條執行緒各跑一個 World，由 store 層的真執行緒案例擔保。
- 回滾重跑步裡的 `Load` 與「同一幀的重跑步與新步看到同一份」沒有專門的案例。
- 別的 World 的維護可能在本 World 的幀中途移除歸零的項目（自訂 runner 交錯 schedule、或日後 World 並行時）：同一幀放掉再 `Load` 不保證救回。
- 不套用的 World 留住舊值：它的 `AssetView` 讓已移除的值不釋放，直到下一次套用。
- 同型別名、只有一個有 loader：登記時查不到，`Load<T2>` 通過、`Get<T2>` 永遠回空。
- 載入中的 World 的 `Summary`：視圖不寫進摘要，比摘要要在「全部完成」之後比，且兩次之間 catalog 沒換。
- 資料競爭：CI 沒有 TSan；判定靠控制模式的案例。
- 熱重載（AS-15）：catalog 本身不重讀（改 catalog 要重開產品，渲染管線宣告 RC-B3-5）；作者的 System 沒有手動重載的入口（RC-B3-4）；`world_ui` 的字型以字型 id 為鍵，字型檔重載後 UI 照舊用舊字型（交主會話排後續）；開發時的流程是「改 → 建置（內容目標）→ 遊戲自己換」，遊戲行程不重新處理來源。
- 處理過的項目，原始位元組雜湊（AS-7）是處理**後**的位元組：依平台而異（例：shader 的 SPIR-V／DXIL／metallib），跨平台不相等。
- 負向編譯樣本的判法：L1 三平台的 configure 都照判法通過（windows-x64 的 MSVC 也是）；linux-x64、macos-arm64 的 L1 全部通過；windows-x64 第一次跑時建置在 `LoaderTests.cpp` 少 `<ostream>` 失敗（合併前設計審查 B1，已修），修正後看 L1。

## 10. 處理（來源→處理→部署；`v8-arch-gyo2-asset-processing`）

**一個例子**：作者在 `assets/object_fps_pvp/shaders/hurt_tint.hlsl` 放 HLSL，catalog 加 `{"id": "object_fps_pvp.shader.hurt_tint", "type": "shader", "path": "shaders/hurt_tint.hlsl", "settings": {"use": "fullscreen", "variants": ["encoded", "linear"]}}`。`sdl_gpu` 登記了（`shader`、`hlsl`）的處理器，所以建置時組裝把這個檔交給它；部署的 `bin/assets/object_fps_pvp/shaders/hurt_tint.hlsl` 是處理後的位元組，部署的 catalog 裡同一個 id 的 `format` 是 `shader`、`settings` 是處理器給的（沒給就沒有）。遊戲照舊以 id 請求，store 以（`shader`、`shader`）選 loader。

**誰做什麼**：處理的機制在建置層（本節）；處理器本身由擁有那種格式的 Module 或 Plugin 寫（外部組件只在它的 adapter）；處理後的格式與它的 loader 歸擁有型別的 Module（AS-2）。遊戲的 shader 放 `assets/<遊戲>/`，Engine 的基礎 shader 照舊在 Engine 與 Plugin。

**登記**（`build/cmake/GyoContent.cmake`）：

```cmake
gyo_register_content_processor(NAME <名> VERSION <整數> UNIT <單位> TYPE <type> FROM <來源 format> TO <輸出 format>
                               COMMAND <程式> [固定參數…] [DEPENDS <target 或檔>…])
gyo_require_content_processor(TYPE <type> FROM <來源 format>)
```

- 只有被選、被設定的單位會呼叫；只有帶 `UNIT` 的產品用它（產品的單位由 `gyo_product_units` 記在 main 執行檔上）。同一（type、from）第二次登記是 configure 錯誤。
- `gyo_require_content_processor` 由擁有型別的 Module 呼叫，表示「這種來源沒有執行期的 loader，原樣部署沒有用」。
- 內容目標由 `gyo_finalize_content`（`GyoBuild.cmake`，Plugin 設定之後）建；每個產品一份處理器表 `<建置目錄>/content/<產品>/processors.json`，快取在同一個目錄的 `cache/`。

**處理器表**（version 2，建置層寫、組裝讀；版本跟著命令列契約）：`{"version": 2, "processors": [{"name", "version", "type", "from", "to", "command": [...]}], "required": [{"type", "from"}]}`。

**命令列契約**（version 2，處理器照它寫；2026-12-03 渲染管線 F1 加 `--keep`，使用者 Q-F1-2 A，HANDOFF `v8-arch-gyo2-render-f-q`）：

```text
<command…> --input <來源檔> --settings <JSON 檔> --output <輸出檔> --output-settings <JSON 檔> --dependencies <JSON 檔> --keep <檔>
```

- `--settings`：catalog 項目的 `settings`（沒寫就是 `{}`），處理設定只給處理器，不帶到部署的 catalog。
- 回 0 時恰好是下面兩種之一：
  - **處理**：`--output` 寫好；`--output-settings` 可寫（JSON 物件，成為部署項目的 `settings`）。
  - **原樣部署**：建立 `--keep`（內容不看）；這一項部署來源的位元組，部署的 catalog 項目照來源（`format`、`settings` 不改），`--output-settings` 不寫。用在處理器照 `settings` 判定這一項不用處理時（例：cvtt 的 `cvtt.texture` 對沒有 `compress`、`mipmaps` 的 UI 圖）。對照 Godot importer 的 `keep`、Bevy 的 `AssetAction::Load`。
  - 兩種都可寫 `--dependencies`（`{"version": 1, "files": ["<絕對路徑>", …]}`，來源以外讀過的檔，例如 include）。
- 一定要處理的處理器（`sdl_gpu.shader`）收下 `--keep`、不建立它。
- 處理器的 stdout 與 stderr 合成一道、照原本的順序收下：回 0 時印出來（警告不被吞掉）；回非 0 時組裝失敗，訊息帶來源、id、處理器名，接著原樣附上這些輸出；快取與 stage 不寫。
- 三個輸出路徑都在組裝給的暫存目錄裡；處理器不寫別處（靠審查）。

**組裝**（`build/assemble_runtime.py`、`build/asset_processing.py`）：

1. 驗來源的 `content.json` 與 catalog（第 3 節的規則）。
2. 每一項：（`type`、有效 format）有處理器 → 處理；在 `required` 裡卻沒有處理器 → 失敗（P5：訊息帶產品、id）；都不是 → 原樣複製。
3. 規則：同一個來源被兩個以上的 id 處理時 type、format、settings 要相同（只處理一次）；處理過的來源不能再被另一個 id 原樣部署；處理過的路徑不能是 catalog 檔；處理器回 0 卻 `--output` 與 `--keep` 都沒有或兩個都有、建立 `--keep` 又寫了 `--output-settings`、`--output-settings` 不是 JSON 物件、`--dependencies` 列了不存在的檔，都是失敗。
4. 指紋命中就用快取（原樣部署的結果也記在快取裡，命中就不跑處理器），否則跑處理器。**全部成功**才寫 stage；任何一項失敗，舊的 stage 不動。
5. stage：照「資產、catalog、`content.json`」的順序，位元組不同的檔才換，換法是在同目錄寫暫存檔再 rename（每個檔原子；整批不是一次換）；不再列著的檔最後才刪。`content.json` 原樣複製。來源檔、快取、處理器表不進 stage。

**指紋**：SHA-256（處理器的 `name`、`version`、`command`、command 的程式與其他指到檔的參數的雜湊；項目的 `type`、`format`、正規化的 `settings`；來源位元組的雜湊）。命中另要紀錄裡每個 `--dependencies` 檔的雜湊和現在相同。紀錄讀不了就當沒命中、重做。每個檔的雜湊每次組裝只算一次。環境變數不進指紋。

**快取的前提**：一個快取目錄屬於一個產品的組裝、同時只有一個寫入者（建置層給每個產品一份 `content/<產品>/cache`，共用它的 stage 排在產品的內容目標之後）。快取以來源路徑為鍵、一個來源一格；兩個組裝同時寫同一份快取不在保證內（RC-AP7）。

**規則的鏡像**：Python 的組裝與打包檢查和 C++ 的 catalog 一樣查規則 6、7（`format` 是 `[a-z0-9]+`、沒有副檔名就要寫 `format`、`settings` 是物件），因為處理器以它們選、以它們餵；範例在 `tests/common/fixtures/asset_contract/cases.json`。

**和熱重載（B3）**：執行期監看的是部署的（處理過的）檔；來源由建置命令（內容目標 `gyo_<產品>--content`）重處理。來源 catalog 給「來源路徑 → id」，部署的 catalog 給「id → 部署的檔」；stage 的檔是原子替換，一個 id 的部署路徑在重處理之間不變。

**開發與發版**：同一個組裝。開發時快取在建置目錄、只重做變了的；CI 的全新建置全部處理一次；測試與設計程式的 stage（`gyo_stage_game_content`）排在產品自己的內容目標之後、共用它的快取；`install` 在建置之後跑，也用同一個快取。打包照部署的 catalog 推必要檔（`package_contract.py`），來源不進包。

**報告與入口**（`v8-arch-gyo2-asset-builder` AB-bake；放這裡或另開建置層的頁由圖書管理員判）：

- **`report.json`**（version 1，組裝寫、讀者如 AssetBuilder 的 `bake` 讀）：產品自己的內容目標把組裝的 `--report` 指到 `<建置目錄>/content/<產品>/report.json`（stage 與 `install` 的組裝不寫報告）。組裝一開始先刪舊的，成功、失敗都寫：`{"version": 1, "product", "succeeded", "entries": [{"path", "ids", "result", "processor", "cached"}], "failure"}`。
  - `entries` 是部署的檔（catalog 以外）照部署順序；`result` 是 `processed`（跑了處理器）、`cached`（處理過的結果由快取給，處理器沒跑）、`kept`（處理器回 `--keep`，原樣部署）、`copied`（沒有處理器）。前三種帶 `processor` 名與 `cached` 布林（`cached` 一定是 true；`kept` 命中快取時也是 true）；`copied` 的 `processor` 是 null、沒有 `cached`。
  - 失敗時 `succeeded` 為 false、`entries` 是空的、`failure` 是 `{"path", "ids", "processor", "problem", "log"}`（處理器失敗那一項與它的輸出）；處理前的失敗（catalog 壞了等）`path`、`ids`、`processor` 為 null，`problem` 是訊息。
  - 處理器本身建不起來等讓 cmake 沒跑到組裝的失敗沒有報告；讀者在跑建置前先刪掉舊報告，就不會把上一次的當成這一次的。
- **`bake.json`**（version 1，configure 時建置層寫在有內容的產品的同一個目錄）：`{"version": 1, "product", "command": [<cmake>, "--build", <建置目錄>, "--target", "gyo_<產品>--content"], "report": <報告的絕對路徑>, "programs": {<role>: <執行檔的路徑>, …}}`，多設定的產生器另加 `--config <第一個設定>`。`programs`（選填）是產品用 `gyo_game_add_executable` 登記過的每一個執行檔；多設定的產生器寫 `command` 用的那個設定的路徑；一個都沒登記的產品沒有這個成員。建置寫的是絕對路徑；給人下載的一包（`tools/pack_editor.py`）寫相對路徑，從 `bake.json` 所在的資料夾算，而且沒有 `command` 與 `report`：那裡沒有建置可跑。只說它們會建在哪裡，檔案在不在由讀者自己看（作者工具用它找 `inspect` 與 `main`：[tools-level-objects-declaration.zh-Hant.md](tools-level-objects-declaration.zh-Hant.md) 第 3.4 節）。`private_assets`（選填）是這個建置帶的私人動作裡，這個產品的內容根的絕對路徑；沒帶的建置沒有這個成員。讀來源資料夾、不讀輸出的工具用它找到那些動作。讀者照原樣執行這個命令、到 `report` 讀報告，不必知道 cmake 在哪、內容目標怎麼命名、報告寫在哪（報告的位置原本由兩邊各自寫死，12-14 純淨審查指出後放進契約）。

