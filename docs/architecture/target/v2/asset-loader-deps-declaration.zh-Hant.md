<!-- batch: old-architecture-target-v2 -->
# 事前宣告：loader 宣告引用（`v8-arch-gyo2-asset-loader-deps`）

任務卡「loader 宣告引用」，2026-12-16（GYO2 重建主會話 `local_cb825af5` 開；使用者 12-16「開計劃中的卡」）。作者 Opus 5.5／high。修訂 0：初稿。修訂 1（2026-12-16，動工後）：設計審查與純淨 Code Review 之後，第 10 節加待開卡 #2、RC-LD2 改寫、加 RC-LD3（結果在合併前核准頁）。
**這一階段只讀程式、寫宣告；動工前核准之前不寫實作程式。** 宣告階段沒有跑建置或測試（本機很忙，brief 指定）。

分段：**上段**（Engine 的公開介面 `LoadContext`、asset 的 Design Invariant AS-13 的文字、`gyo.timeline` 的 loader 行為）。

## 0. 一句話

`TimelineLoader` 把每個片段的 asset id 宣告成「不帶型別的引用」（型別取 catalog 那一筆的 `type`），store 照既有的依賴邊自動要求並握住它們；於是 `Ready({timeline}).complete` 就回答「連片段的素材都到齊了沒」。產品那段「timeline 載好後再照片段種類一個個 `Load`」的手列換掉。第二層「場景 → 過場 timeline」在 Engine 不需要新機制，建議本卡不把產品的場景改成 asset（Q2）。

## 1. 已定的（不在本卡重議）

| 事 | 出處 |
|---|---|
| 選 A：loader 在載入時宣告引用，store 自動要求並握住；不讓產品自己列 | HANDOFF `v8-arch-gyo2-cutscene-7b-loader-deps`（`HANDOFF.md:788`）、`cutscene-merge-approval.zh-Hant.md:304`、`:355` |
| 兩層：(1) 過場 → 片段素材；(2) 場景／關卡 → 過場 timeline；關卡格式的形狀由本批與產品批定 | `-cutscene-assets-follow-scene`（`HANDOFF.md:797`）；批次表 `rebuild-batch-plan.zh-Hant.md:58`、`:78` |
| 前提：過場素材屬於它所在的場景，在上一段過場播放時隨該場景載入；起點由啟動載入畫面處理 | 同上（使用者更正兩次） |
| Engine 只回答「到齊了沒」，何時跳過由產品決定 | `-cutscene-7a-engine-answers`；`cutscene-declaration.zh-Hant.md:195` |
| 合併前由產品自己列（暫行，已核准的過渡） | `cutscene-product-deploy-shot-declaration.zh-Hant.md:208`（J2「loader-deps 合併後拿掉」）、`:479` |

## 2. 現況（照程式，gyo2 `01d5cc51d`）

**依賴的機制已經在 asset 裡**（`v8-arch-gyo2-asset`，AS-13）：
- `LoadContext::Reference<U>(AssetId)`、`ReferencePath<U>(路徑)` 記一筆 `DeclaredReference{kind, typeName, id, …}`（`engine/modules/asset/include/engine/asset/LoadContext.hpp:54-68`、`:88-106`）。`U` 只用來取 `AssetTypeName<U>::value` 這個字串。
- store 在父項的工作完成時加邊，判法固定四步（`engine/modules/asset/src/AssetStore.cpp:1020-1056`）：1 路徑先解成 id；2 id 在 catalog（否則邊級 `UnknownId`）；3 **`typeName` 等於 catalog 那一筆的 `type`**（否則邊級 `TypeMismatch`，`:1041`）；4 有 loader 或預先登記（否則略過）。通過的邊持有依賴。
- 循環（強連通分量全部 `CyclicReference`、不持有）、依賴失敗（`DependencyFailure`，父項本身照樣 `Loaded`）、重載換邊、`Ready` 的 `complete`／`dependenciesFinished`／`failures`／`skipped` 都已有（`asset.zh-Hant.md:166-175`、`:198`、AS-13 `:293-296`；測試 `tests/common/asset/DependencyTests.cpp` 15 案）。
- 已經在用的 loader：`MaterialLoader`（shader、貼圖）、`UiDocumentLoader`（貼圖、字型）、`FbxLoader`、`VoxelMapLoader`（都知道被引用者的 C++ 型別）。

**缺的只有一件**：`TimelineLoader` 不宣告引用（`engine/modules/timeline/include/engine/timeline/TimelineLoader.hpp:3-8`、`src/TimelineLoader.cpp:13-25`；`timeline.zh-Hant.md:96`「它們的型別是使用者的」）。片段的 `asset` 只是一個 id 字串（`Timeline.hpp:123-133`），timeline 不知道它是音效、model 還是別的——`Reference<U>` 要一個 C++ 型別，timeline 拿不出來。這就是 brief 的「loader 怎麼知道被引用素材的型別」。

**產品的暫行手列**（`games/object_fps_pvp/src/client/`）：
- `RequestCutscenes`（`DepartureView.cpp:52-67`）：timeline 到了之後，對 `kind == sound` 的片段軌逐段 `Load<AU::Clip>`，記在 `CutsceneAssets::clips`／`expanded`（`DepartureView.hpp:60-68`）。
- `CutsceneHandles`（`DepartureView.cpp:248-254`）把 timeline 與 clip 的 Handle 一起交給 `TrackReadiness`（`ClientWorld.cpp:1980-2012`），它用 `ready.allFinished && ready.dependenciesFinished` 判「資產好了」。
- `SoundCutscene` 播片段時從 `clips` 表找 Handle 再 `view->Get`（`DepartureView.cpp:216-218`）。
- 只展開 `sound` 種類：`model.node` 之類的片段素材不在群組裡（今天出貨的 timeline 只有 sound 片段，`assets/object_fps_pvp/timelines/safehouse_team_deploy.json`）。
- 守這件事的驗收：`[pvp-depart-shot-loaded]`「畫面出來時 timeline 與它片段的音效都在」（`tests/object_fps_pvp/client/ClientTests.cpp:7657-7658`）。

**第二層在產品裡的樣子**：
- 場景檔不是經 asset store 載入的：產品啟動時 `LoadGameContent` 同步讀（`ReadContentText` → `ParseScene`，`games/object_fps_pvp/src/world/PvpWorld.cpp:2050-2069`），Match 與 Client 都用它生成物件、算 `sceneDigest`。catalog 裡場景是 `text`（`assets/object_fps_pvp/asset_catalog.json:92-93`）。
- 場景格式**已經**寫明「場景 → 過場 timeline」：出發口的 `cutscene` 欄是 timeline 的 asset id（`games/object_fps_pvp/docs/scene-format.zh-Hant.md:78`）；解析時收進 `SceneData::timelines`（`world/Fixtures.cpp:147-163`）；Client 建遊戲畫面時把這些 id 變成 Handle、放進同一個 Ready 群組（`ClientWorld.cpp:3750-3764` → `DepartureView.cpp:297`）。
- 所以第二層缺的不是「誰知道場景引用了哪個 timeline」，而是「這個知道是不是經 store 的依賴邊」。

## 3. 別家對照（源碼，檔名行號）

| 家 | 被引用者的型別從哪來 | 依賴失敗 | 循環 | 本卡取什麼 |
|---|---|---|---|---|
| **Bevy**（`~/Code/GitHome/bevy` `6a911653f`） | 三種入口：`load::<A>`（型別在呼叫端，`bevy_asset/src/loader_builders.rs:92`）；`load_erased(type_id, path)`（執行期的型別，`:104`；`bevy_scene/src/scene_patch.rs:130-136` 用它載場景的依賴）；**`load_untyped(path)`：「型別由路徑或 meta 檔推得」**（`:113-139`，`:137` 一樣記進 `dependencies`）。`LoadContext::load` 也記進 dependencies（`loader.rs:735`、`:672`） | `RecursiveDependencyLoadState::Failed`，父項本身仍 `Loaded`（`server/info.rs:539-548`）；`is_loaded_with_dependencies` 要三層都 Loaded（`server/mod.rs:1163-1171`） | （GYO 已有自己的 SCC 標記，AS-13） | 「不帶型別、型別由資產自己的描述（meta）決定」＝`load_untyped`。GYO 的 catalog 就是 meta |
| **Godot**（`~/Code/GitHome/godot` `94fc09c`） | 場景與資源檔的 `[ext_resource type=… path=…]` 把型別寫在檔裡（`scene/resources/resource_format_text.cpp:505-507`），但它只是**提示**：選 loader 看路徑（`core/io/resource_loader.cpp:285`），提示可以空（`:325` 印「expected type: unknown」）。**動畫的音效軌收 `Ref<Resource>`（任何資源）**（`scene/resources/animation.h:538`），存檔時成為 ext_resource、隨動畫一起載 | 預設不中止：`get_abort_on_missing_resources()` 開才讓父項失敗（`resource_format_text.cpp:150-156`） | 同一執行緒重入＝循環，回 `ERR_BUSY`（`resource_loader.cpp:1050-1056`） | 「時間軸的片段引用任何資源」的先例；型別寫在檔裡是因為 Godot 沒有 catalog |
| **Unity**（本地沒有 Timeline 套件的源碼；**憑記憶，未核對**） | 序列化欄位的宣告型別（`AudioPlayableAsset` 的 `AudioClip` 欄）；`Object` 型別的欄位可放任何資產 | — | — | 只作旁證，不當依據 |

**結論**：三家都由載入層宣告引用（已定 A 的理由不變）。型別的來源三種都有：呼叫端給（Bevy `load::<A>`、Unity 欄位）、檔裡寫（Godot ext_resource）、**由被引用者自己的描述推得**（Bevy `load_untyped`、Godot 空提示）。時間軸這種「引用任何東西」的資料，Godot 用的是第三種（`Ref<Resource>`）。

## 4. Q1：timeline 怎麼知道片段素材的型別（交使用者）

| | 做法 | 改的地方 | 代價 |
|---|---|---|---|
| **A（建議）** | `LoadContext` 加 **`ReferenceUntyped(AssetId)`**：只用 id、不帶型別；store 判第 3 步時，不帶型別的引用直接用 catalog 那一筆的 `type`（不判 `TypeMismatch`），其餘三步照舊 | asset：一個函式、`AddEdges` 一個條件；timeline：loader 逐段宣告 | asset 的公開介面加一個入口；AS-13 的文字補半句 |
| B | 給 `TimelineLoader` 一張「種類 → asset 型別名」的表（settings 或登記） | timeline 的 loader 要持表；產品登記 | 種類是 World 端的概念（`timeline.zh-Hant.md:24`「不認得任何種類」），表會把它帶進函式庫；同一個 id 的型別在 catalog 已經寫了，表是第二份；表漏寫＝靜默不等 |
| C | 格式每個片段寫型別（`"asset_type": "sound"`，Godot ext_resource 的形） | `gyo.timeline` 升 version 2、codec、所有 timeline 檔 | 和 catalog 的 `type` 重複，兩處不一致時要再判一次；資料格式變（上段的重項） |

**建議 A 的理由**：
1. 型別在 GYO 已經有唯一的出處——catalog 的 `type`（AS-9「catalog 把 id 對到（type、path、format、settings）」）。A 不新增第二個出處；B、C 各加一個。
2. 和 Bevy 的 `load_untyped`（型別由 meta 推得）、Godot 動畫音效軌的 `Ref<Resource>` 同一個形；偏離只在「meta」換成 catalog，沒有膠水。
3. timeline 的函式庫照舊不認得種類（TL-1、`timeline.zh-Hant.md:24`）。

**A 的細節（卡片自己判，列出供審）**：
- **只用 id，不做 `ReferencePathUntyped`**。經路徑的引用可能指到 catalog 還沒有的檔：AssetBuilder 匯入時要靠它的 `typeName` 建新條目（`tools/asset_builder/src/Import.cpp:140`、`:209`）；只用 id 的引用一定指已登記的條目，型別一定在。AssetBuilder 只跟 Path 的引用（`Import.cpp:115`），所以不受影響。
- 回傳 `void`：不帶型別的 `AssetRef<U>` 沒有 `U` 可放；timeline 的片段本來就存 id 字串，讀值的一方自己用 `AssetRef<T>(id)` 或 Handle（`AssetView::Get(AssetRef<U>)` 已有，`asset.zh-Hant.md:195`）。Bevy 回 `Handle<LoadedUntypedAsset>` 是因為它的 Handle 會持有；GYO 的 `AssetRef` 不持有，回一個沒有用途的值只會多一個型別。
- `DeclaredReference::typeName` 空字串＝不帶型別。catalog 的 `type` 必須是非空字串（`asset.zh-Hant.md` 第 3 節驗證第 2 條），所以空字串不會撞到真的型別；不加新欄位、`ReferenceKind` 不變（kind 說的是「怎麼指」，不是「什麼型別」）。
- `TimelineLoader` 照軌、片段的順序逐段宣告，**同一個 id 只宣告第一次**（Bevy 的 `dependencies` 是 set；GYO 的邊是清單，重複的 id 會多算 `referenceHits`、多一條邊）。曲線軌、標記不宣告。去重放在 timeline 的 loader，不改 `LoadContext`（其他 loader 的 `References()` 有測試釘著順序與內容；需要時見 RC-LD2）。
- 片段的 id 寫錯（catalog 沒有）＝邊級 `UnknownId`；那一筆的型別沒有 loader 也沒有預先登記（例如沒登記音效 loader 的產品）＝**略過**，照 AS-13 不算失敗，列在 `Ready.skipped`。

## 5. 依賴失敗與循環（不新增機制）

照 AGENTS §1-9：只告訴發生了什麼。全部沿用 AS-13，不加新的碼或新的狀態：
- 片段素材讀失敗（例：音效檔壞了）：timeline 本身 `Loaded`；它的連同依賴是 `Failed`；`Ready({timeline})` 的 `complete=false`、`dependenciesFinished=true`、`failures` 帶（群組的 Handle＝timeline、parent＝timeline、id＝那個音效、碼）。要不要因此不播、或照播少一個聲音，是產品的（今天的產品：失敗不擋遊戲，`ClientWorld.cpp:2008`「A failed asset does not hold the game」）。
- 片段指到 catalog 沒有的 id：邊級 `UnknownId`，同上進 `failures`。
- 循環：timeline 的片段指到自己、或兩個 timeline 互指：store 的 SCC 標記照舊，邊是 `CyclicReference`、不持有，連同依賴 `Failed`。今天的資料不會這樣寫，但 store 已經處理，結果和完成順序無關（AS-13）。本卡只加一個「timeline 指自己」的案，證明不帶型別的邊也走同一條路。
- 重載：timeline 檔改了、片段換了素材：store 換邊（先加新、再放舊，AS-15），不需改。

## 6. Q2：第二層「場景 → 過場 timeline」（交使用者）

先寫前提（`premises-before-decisions`）：
- P-a 過場素材屬於所在的場景、隨該場景載入；產品等「下一個場景」的 Ready 群組（使用者定）。
- P-b 「場景」在 Engine 沒有格式：Engine 沒有 scene Module；`object_fps_pvp` 的場景格式、`SceneKinds`、解析都是產品的（`world/SceneKinds.hpp:36-57`）。
- P-c 產品的場景今天在啟動時同步讀、Match 與 Client 共用（第 2 節）。
- P-d 本週方針不開新功能，收卡後把 gyo2 搬到 master。

| | 做法 | Engine | 產品 | 估時 |
|---|---|---|---|---|
| **A（建議）** | Engine 不加東西：任何「知道某欄是 timeline」的場景 loader 用既有的 `Reference<Timeline::Timeline>` 就成立（AS-13）。`object_fps_pvp` 的場景格式已經宣告了 `cutscene`（第 2 節），Client 已經把場景的 timeline Handle 放進群組；加上第一層之後，群組**遞迴**含片段素材。把場景改成經 store 載入列為待開卡（第 10 節 #1） | 0 | 0（手列的換掉屬第一層，見第 7 節） | 0 |
| B | 本卡把產品的場景檔改成 asset：產品寫 `SceneLoader`（型別例 `object_fps_pvp.scene`），出發口的 `cutscene` 用 `Reference<Timeline>`；Client 改成等場景的 Handle | 0 | 場景的讀取要嘛兩份（啟動時同步的那份給 Match、生成與 digest；store 那份只為了引用），要嘛把整個內容載入改成非同步（Match 也要 store）——動 `LoadGameContent`、`PutScene`、`sceneDigest` 的路 | 約 12～20 h（另估；含 Match 端） |

**建議 A 的理由**：
1. 第二層要的機制（loader 用型別已知的引用）Engine 已經有；本卡 Engine 該做的只有 Q1 那一件。
2. 產品的「場景 → timeline」已經由場景格式宣告（不是程式手列），Ready 群組也已經含它；第一層做完後，使用者要的「下一個場景的 Ready 自動含它的過場素材」在今天的產品流程裡成立。
3. B 的成本在產品的內容載入，不在 loader 宣告；「兩份讀取」是要避免的形（Godot、Bevy 的場景都是一份、經資源系統），但把整個內容載入搬進 store 是另一條產品線，不該藏在這張 Engine 卡裡，也和本週方針（P-d）衝突。
4. 等哪天場景要在執行中換（關卡串流、大廳裡挑下一張圖），場景本來就得經 store 非同步載入，那時做 B 是順手的一步。

**B 的對照**：Bevy 的 glTF／scene 經 `LoadContext` 宣告依賴（`bevy_scene/src/scene_patch.rs:130-136`）；Godot 的 `.tscn` 以 `[ext_resource]` 帶上動畫與音效。兩家的場景本身都是資源——GYO 的產品場景今天不是，這是兩家與 GYO 的差別所在，也是 B 的成本來源。

## 7. 產品的手列：換掉（本卡的第二批，同一個 PR）

brief 要宣告寫明換不換。**換**，理由：手列就是已核准的過渡（J2「loader-deps 合併後拿掉」），留著會有兩條路做同一件事（store 的邊＋產品的表），而且產品的表只認 `sound` 種類。改的量小：

- 刪 `RequestCutscenes`（`DepartureView.cpp:52-67`）、`CutsceneAssets::clips`／`expanded`（`DepartureView.hpp:60-68`）、`RequestCutscenesSystem` 與它作為排序目標的地方。
- `CutsceneHandles` 只交 timeline 的 Handle（`DepartureView.cpp:248-254`）。`TrackReadiness` 不改：它已經用 `dependenciesFinished`（`ClientWorld.cpp:2012`）。
- `SoundCutscene` 播片段時用 `view->Get(A::AssetRef<AU::Clip>(A::AssetId(played.asset)))` 讀值（`DepartureView.cpp:216-218`）。持有它的是 timeline 的邊；timeline 的 Handle 在 `CutsceneAssets::timelines`／`CutsceneRun` 裡一直握著。
- 一個可見的差別：載入進度條的分母（`ClientWorld.cpp:2009`「handles.size()」）不再含片段音效（依賴不算 Handle）。「好了」的判定不變（仍等 `dependenciesFinished`）；只是進度的刻度少了片段音效那幾筆。照 Bevy 的作法（進度看 Handle，依賴只影響「連同依賴」的狀態），不另外補。
- 守衛：既有的 `[pvp-depart-shot-loaded]`（`ClientTests.cpp:7657-7658`）與其餘 `client: departure cutscene:` 各案（`:7445`～`:8288`）照舊要過，不改判定。

`cutscene-product-deploy-shot-declaration.zh-Hant.md:208` 的 J2、`:479` 的 (a6) 是過去的宣告，不改寫；在 `asset.zh-Hant.md`、`timeline.zh-Hant.md` 與 dev_log 記結果。

## 8. 分批、測試、突變

一條線、一個 PR（記憶 `fewer-prs`），兩批：

```
loader-deps（上段）
├─ high｜E1 asset 的不帶型別引用＋TimelineLoader 宣告片段 ··· Engine
└─ high｜P1 產品拿掉手列 ································ object_fps_pvp
```

| 批 | 內容 | 新測試 | 新突變 |
|---|---|---|---|
| E1 | `LoadContext::ReferenceUntyped`；`AddEdges` 第 3 步對空 `typeName` 用 catalog 的；`TimelineLoader::Load` 逐段宣告、去重；`TimelineLoader.hpp` 註解、`timeline.zh-Hant.md:96`、`asset.zh-Hant.md` 第 5 節與 AS-13、第 9 節第 333 行（已過時的「依賴追蹤只用測試用的 loader 驗」順手改） | 8（下表） | 6（下表） |
| P1 | 第 7 節 | 0（既有驗收守） | 0（產品突變目錄裡沒有 find 落在這段的，`games/object_fps_pvp/docs/mutations.json` 已查；動工時再查一次） |

E1 的測試（名字暫定）：

| # | 檔 | 案 |
|---|---|---|
| 1 | `tests/common/asset/LoaderTests.cpp` | `loader: ReferenceUntyped records the id with no type name, in order with the typed ones` |
| 2 | `tests/common/asset/DependencyTests.cpp` | `depend: an untyped reference loads as its entry's type and is held`（一個父項引用兩種型別） |
| 3 | 同上 | `depend: an untyped reference to an id the catalog lacks is an edge-level UnknownId` |
| 4 | 同上 | `depend: an untyped reference whose type has no loader is skipped` |
| 5 | 同上 | `depend: an untyped self reference is a cycle` |
| 6 | `tests/common/timeline/TimelineContractTests.cpp` | `timeline loader: each segment's asset is declared once, untyped, in track and segment order; curves and markers declare none` |
| 7 | `tests/common/timeline/`（新 `TimelineLoaderStoreTests.cpp` 或併入既有檔；連 `GYO::Asset` 的 store，片段素材用 `text`） | `timeline in a store: Ready of the timeline is complete only once its segments' assets are loaded` |
| 8 | 同上 | `timeline in a store: a segment naming a missing id: the timeline Loaded, its readiness failed with the timeline as parent` |

E1 的突變（照 D184 範圍 A，另跑 find 落在改動範圍的既有突變：`as-store-edge-type-unchecked`、`ar-ref-bad-recorded` 等）：

| id | 改成 | 殺它的測試 |
|---|---|---|
| `ar-untyped-typed` | `ReferenceUntyped` 記成某個型別名 | 1、2 |
| `as-store-untyped-type-checked` | 空 `typeName` 也比對 → `TypeMismatch` | 2 |
| `as-store-untyped-unknown-skipped` | 不在 catalog 的不帶型別引用當略過 | 3 |
| `tl-loader-no-references` | `TimelineLoader` 不宣告 | 6、7 |
| `tl-loader-first-segment-only` | 每條軌只宣告第一段 | 6 |
| `tl-loader-duplicates` | 不去重 | 6 |

**Design Invariant**：AS-13 的文字補「只用 id 的引用可以不帶型別，型別取 catalog 那一筆的；不帶型別的引用不判 `TypeMismatch`」；`timeline.zh-Hant.md:96` 那條改成「loader 把每個片段的 asset id 宣告成不帶型別的引用」。TL-1～TL-5 不變（timeline 照舊只連 `GYO::Asset`，`gyo_expect_timeline_links` 不動）。DI 文字的最終版在合併前核准時交使用者。

## 9. 估時、驗證、停止條件

**估時**：E1 實作＋測試 4～5 h；突變（範圍 A）1 h；P1 1.5～2 h；設計審查＋純淨 Code Review＋處理 2～3 h；Linux 完整重跑（asset、timeline、world_timeline 三個目錄）與 L1 1.5 h。**合計 10～13 h**。原估（只算第一層）約 8 測試、6～8 突變，符合；第二層照 Q2 A 是 0。若 Q2 選 B，另出子宣告估。

**驗證**：每批 dev_log 同一變更（`docs/dev_logs/2026_12_16_gyo2_asset_loader_deps.zh-Hant.md`）；本機只跑 asset、timeline、world_timeline、`object_fps_pvp.client` 的 ctest（本機忙，不跑全量）；突變照 D184 範圍 A；合併前完整重跑在 Linux 主機（`docker --context gyo-linux`；開 seed 前確認沒有別的 seed、主機 CPU 合計 ≤16）；L1 三平台。不改既有測試的判定，所以不寫五點檢證；若 P1 讓某個判定要改，照五點寫並停下回報。證據放主 checkout `build/evidence/v8-arch-gyo2-asset-loader-deps/`。

**停止條件**：
1. store 的改動超出「第 3 步的一個條件」（例：要改邊的結構、件數等式、`DeclaredReference` 要加欄位）→ 停下回報。
2. 既有 `References()` 的測試（`LoaderTests.cpp:247`、`:254`、`VoxelMapTests.cpp:744`、`FbxLoaderTests.cpp:304`）或任何 `depend:` 案要改判定 → 停。
3. P1 之後 `client: departure cutscene:` 有案失敗、而且不是 #517 在查的那個偶發（`[pvp-depart-shot-plays]`，`ClientTests.cpp:7672`）→ 停。
4. 時間盒子：超過 13 h 的 1.5 倍（約 20 h），或單一問題超過 2 h → 停下回報。

## 10. 待開卡清單

| # | 項目 | 觸發條件 |
|---|---|---|
| 1 | 產品把場景檔改成經 asset store 載入（場景 loader 以 `Reference<Timeline>` 宣告出發口的過場；Match 端也從 store 讀，或內容載入整體改非同步）——Q2 選 A 時才有這一項 | 下一次改 `games/object_fps_pvp/src/world/PvpWorld.cpp` 的 `LoadGameContent` 場景讀取段（`:2050-2069`）的批；或產品要在執行中載入新場景（關卡串流、挑下一張圖） |
| 2 | `AssetView` 加 `State(AssetRef<U>)`（公開介面），`timeline_model` 改讀依賴邊、拿掉 `FollowState::models`（`engine/modules/timeline_model/src/TimelineModelModule.cpp:30-41`；它今天自己以型別 `Load` model、握到 World 結束，和依賴邊重複持有）——設計審查 F1 | 下一次動 `timeline_model` 或 `AssetView` 的批 |

另記成本卡的 Replacement Criteria（寫進 `asset.zh-Hant.md`，不是待開卡）：
- **RC-LD1**：有 loader 需要以**路徑**引用、型別又不由它決定的檔（這時要先定 AssetBuilder 匯入怎麼替沒有型別的新條目定 `type`）。
- **RC-LD2**：（修訂 1 改寫：`UiDocumentLoader` 已經是第一個去重的 loader，觸發改成「第三個」或重複的邊看得見；全文在 `asset.zh-Hant.md`。）
- **RC-LD3**：作者要某種片段軌的素材不隨 timeline 預載，或某種軌的 `asset` 不是 catalog 的 id（修訂 1 加，純淨 Code Review 第 2 點）。

## 11. 〈後續小事〉的搜尋結果

搜 `rebuild-batch-plan.zh-Hant.md`〈後續小事〉的 asset、timeline、loader、過場、引用、Ready（2026-12-16，gyo2 `01d5cc51d`）：
- 第 178 列 (4)「Engine 有兩套字面路徑規則（`IO::Path` 與 `ContentPath`）」：觸發是「下一次動內容根或 `ContentPath` 的批」。本卡不動 `ContentPath`（只用 id 的引用不經路徑）→ **不做**。
- 第 170 列「`ui.appearance` 在 Windows 偶發失敗」：觸發是「下一張動 UI 外觀／asset 重新載入的卡」。本卡不動重載的邏輯（`AddEdges` 第 3 步也被重載換邊時用，但只多一個條件）→ **不做**；若 L1 在 Windows 又出現，照那一列的準則保留完整輸出。
- 第 175 列「`[pvp-depart-shot-plays]` 偶發」：已開卡（`local_3cde16a7`，PR #517）。P1 會動 `DepartureView.cpp`，#517 動 `ClientTests.cpp` 與 net，不碰 `DepartureView.cpp`；P1 若在 #517 之後動工，照 fetch＋merge 跟上 gyo2。
- 沒有觸發條件指向本卡的列。

## 12. 模型與檔位

| 角色 | 模型／檔位 | 理由 |
|---|---|---|
| 實作者（E1、P1） | Opus／high | 上段；ギアボックス：理解既有設計後的實作 |
| 設計審查 | Opus／high | 批次表〈每批的設計審查〉 |
| 純淨 Code Review | `pure-code-reviewer`，Fable／high | Engine 機制級（`pure-review-fable-only-for-mechanism`；brief 指定）；E1＋P1 的 diff 一次看 |
| 檢證者 | 不需要（不改判定）；需要時照實作者 Opus／high | — |

## 13. 不碰

store 的邊結構、件數等式、`ReferencePath`、`ContentPath`、catalog 格式、`gyo.timeline` 的格式與 version、`world_timeline`／`timeline_model` 的 System、AssetBuilder、產品的場景格式與 `LoadGameContent`、`TrackReadiness` 的判定、#517 在查的網路時序。

## 14. 交使用者決定

- **Q1** 型別怎麼知道：**A 不帶型別的 id 引用、型別取 catalog（建議）**／B 種類 → 型別的表／C 格式寫型別（version 2）。
- **Q2** 第二層：**A Engine 不加、產品場景照舊由場景格式宣告、改成 asset 列待開卡（建議）**／B 本卡把產品場景改成 asset（另出子宣告，約 12～20 h）。
- 其餘（`void` 回傳、空字串＝不帶型別、在 timeline loader 去重、P1 換掉手列且同一個 PR）卡片已判，列在第 4、7 節供審。
