# 2026-12-16 loader 宣告引用（`v8-arch-gyo2-asset-loader-deps`）

Owner：Engine（asset、timeline）＋ Object_FPS_PVP（GYO2 主會話開的任務卡）。分支 `claude/gyo2-asset-loader-deps-14b34e`（開向 `gyo2`，draft PR #523）。模型／檔位：實作 Opus 5.5／high。

## 為什麼

過場的素材要「隨 timeline 一起到齊」。asset 的依賴機制（AS-13）早就有，但 `TimelineLoader` 不宣告片段素材的引用：`Reference<U>` 要一個 C++ 型別，timeline 不知道片段指的是音效還是 model。產品因此自己列（`RequestCutscenes`：timeline 到了之後逐段 `Load<Clip>`），這是 J2 核准的過渡，「loader-deps 合併後拿掉」。

## 宣告與核准

宣告：[asset-loader-deps-declaration.zh-Hant.md](../architecture/target/v2/asset-loader-deps-declaration.zh-Hant.md)（修訂 0）。

- 動工前核准（2026-12-16，HANDOFF `v8-arch-gyo2-1216-approve-wave1`，使用者原話「照建議，都核准」）：Q1＝A（`LoadContext::ReferenceUntyped(AssetId)`，型別取 catalog）、Q2＝A（第二層 Engine 不加東西；「產品場景檔改經 asset store」列進 feature-lines 待開卡）。
- 本機負載：約 12 張卡同時在本機，照主會話指示 `ninja -j4`、`ctest -j4`、突變一次一條。

## E1（2026-12-16）：不帶型別的引用＋TimelineLoader 宣告片段

`git merge origin/gyo2`（`46168d84b`）→ `52eef1c4d`，沒有衝突。

- `LoadContext::ReferenceUntyped(AssetId)`（`engine/modules/asset/include/engine/asset/LoadContext.hpp`）：記一筆 `typeName` 空字串的 `DeclaredReference{kind=Id}`，不回傳值。
- `AddEdges` 第 3 步（`engine/modules/asset/src/AssetStore.cpp`）：`typeName` 空的引用不比對型別。其餘三步、邊結構、件數等式都沒改（停止條件 1 沒碰到）。
- `TimelineLoader::Load`（`engine/modules/timeline/src/TimelineLoader.cpp`）：解析成功後照軌、片段的順序逐段 `ReferenceUntyped`，以 `std::set<std::string_view>` 去重；曲線軌、標記不宣告。
- 既有突變 `as-store-edge-type-unchecked` 的 find 正好是改的那一行，find 跟著換成新的行（replace 不變）。
- 文件：`asset.zh-Hant.md` 第 5 節（新入口、判法第 3 步）、AS-13（補半句；最終文字待合併前核准）、RC-LD1／RC-LD2、第 9 節（宣告引用的 loader 清單，取代過時的「依賴追蹤只用測試用的 loader 驗」）；`timeline.zh-Hant.md` 第 3 節。

新測試 8 案（宣告第 8 節）：

| # | 案 |
|---|---|
| 1 | `loader: ReferenceUntyped records the id with no type name, in order with the typed ones` |
| 2 | `depend: an untyped reference loads as its entry's type and is held` |
| 3 | `depend: an untyped reference to an id the catalog lacks is an edge-level UnknownId` |
| 4 | `depend: an untyped reference whose type has no loader is skipped` |
| 5 | `depend: an untyped self reference is a cycle` |
| 6 | `TimelineLoader declares each segment's asset once, untyped, in track and segment order; curves and markers declare none` |
| 7 | `TimelineLoader through the asset store: the timeline is complete with its dependencies only once its segments' assets are loaded` |
| 8 | `TimelineLoader through the asset store: a segment naming an id the catalog lacks: the timeline Loaded, its dependencies failed with it as parent` |

測試用的 `LinkedLoader` 加一種行 `any:<id>`（`tests/common/asset/StoreSupport.hpp`）。timeline 的 store 案在建置目錄下自己的內容根寫檔（`GYO_TIMELINE_TEST_BINARY_DIR`）。

新突變 6 條：`ar-untyped-typed`、`as-store-untyped-type-checked`、`as-store-untyped-unknown-skipped`（`tests/common/asset/mutations.json`）；`tl-loader-no-references`、`tl-loader-first-segment-only`、`tl-loader-duplicates`（`tests/common/timeline/mutations.json`）。

**E1 的驗證（本機 macOS x64，`test` preset，`ninja -j4`）**：
- `gyo_asset_tests` 90/90、`gyo_timeline_tests` 23/23、`gyo_timeline_contract_tests` 10/10、`gyo_world_timeline_tests` 24/24 全過；新 8 案以 `-tc` 篩選確認有跑到（asset 5、timeline 3＋既有的 store 案）。第一次建置時 `CHECK_MESSAGE` 的第一個引數裡有 braced init 的逗號被巨集拆開，加括號後通過。
- 突變（D184 範圍 A，一次一條，`CMAKE_BUILD_PARALLEL_LEVEL=4`）：新 6 條＋find 落在改動範圍的既有 2 條（`as-store-edge-type-unchecked`、`ar-ref-id-recorded`〔`ReferenceUntyped` 經 `RecordId`〕）共 8/8 killed。
- 證據：主 checkout `build/evidence/v8-arch-gyo2-asset-loader-deps/e1-tests.log`、`e1-mutations.log`。
- 停止條件 2：既有 `References()` 的測試與 `depend:` 各案沒有改判定。

## P1（2026-12-16）：產品拿掉手列

- 刪 `RequestCutscenes`、`CutsceneAssets::clips`／`expanded`、`RequestCutscenesSystem` 與 `TrackReadiness` 的排序目標裡的它（`games/object_fps_pvp/src/client/DepartureView.{hpp,cpp}`、`ClientWorld.cpp`）。
- `CutsceneHandles` 只交 timeline 的 Handle；`TrackReadiness` 的判定不變（照舊 `allFinished && dependenciesFinished`），片段的音效是 timeline 的依賴。
- `SoundCutscene` 以 `view->Get(A::AssetRef<AU::Clip>(A::AssetId(played.asset)))` 讀值，不再讀 `CutsceneAssets`。
- 可見的差別：載入進度條的分母不再算片段音效（依賴不算 Handle）；「好了」的判定不變。
- 產品突變目錄（`games/object_fps_pvp/docs/mutations.json`）裡 find 落在改動段（前後 3 行）的：0 條；所有 find 仍各命中一次。
- 驗證（本機，`ctest -j4`）：`object_fps_pvp.client.1`～`.4` 全過（94 s）；單獨跑 `client: departure cutscene:*` 12/12（含 `[pvp-depart-shot-loaded]`）。沒有改任何測試的判定，不寫五點檢證。停止條件 3 沒碰到。
- 證據：`p1-client-ctest.log`、`p1-departure-cutscene.log`。

## 驗證

（待補）
