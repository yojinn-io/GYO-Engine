<!-- batch: 2026_12_16_gyo2_asset_loader_deps -->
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

## 審查（2026-12-16）

- 設計審查（Opus／high，唯讀）：沒有 blocker；should 2（F1 `timeline_model` 自己以型別 `Load` 片段 model，和新寫的 timeline 第 3 節不一致；F2 RC-LD2 的觸發已由 `UiDocumentLoader` 成立）、nit 4。報告：`build/evidence/v8-arch-gyo2-asset-loader-deps/design-review.md`。
- 純淨 Code Review（`pure-code-reviewer`，Fable 5.2／high，只給 git 範圍）：沒有明顯 bug；中 3、中低 1、低 4。報告：`pure-code-review.md`。
- 處理：
  - 本卡內改：timeline 第 3 節承認兩種讀法並寫明「寫錯型別＝靜默不播」（F1 (a)、純淨 #1）；RC-LD2 改寫（F2、純淨 #5）；加 RC-LD3「某種軌不隨 timeline 預載」（純淨 #2）；`DepartureView.hpp` 的 `Clip` include 搬到 .cpp、兩處斷行（N3、純淨 #7）。
  - 待開卡 #2：`AssetView::State(AssetRef<U>)`＋`timeline_model` 改讀依賴邊（F1 (b)，公開介面，宣告修訂 1 第 10 節）。
  - 轉主會話作〈後續小事〉候選：`SetOff` 才加入的 timeline 不等依賴就開播（N2、純淨 #6，改動前就有）。
  - 不改（理由在合併前核准頁）：空字串＝不帶型別（N1、純淨 #3，兩位審查都說維持）、`void` 回傳（純淨 #4）、測試支援的重複（純淨 #8，既有模式）。
- 改完後重建 client 測試，`client: departure cutscene:*` 12/12 再過一次。

## L1 第一次（run 49786367409，head `e348a7855`）：三平台都失敗，原因兩件

1. **`timeline_model.module` 的 `timeline_model: a model that loads after the timeline was skipped …` 失敗**（三平台同一處：`TimelineModelTests.cpp:263` `[tm-waiting-issue] a model still loading left no issue`）。
   - 原因：測試的 `Frame()` 先 `RunAll`。timeline 載完時，store 立刻把片段的 model（現在是它的依賴）排進佇列，同一次 `RunAll` 就跟著載完，「timeline 到了、model 還沒到」這個情況造不出來。
   - 本機為什麼沒抓到：本機只建了 `gyo_world_timeline_tests`，沒建同目錄的 `gyo_timeline_model_tests`（失敗的判定 1：沒有跑到相關的驗證）。之後列出所有用到 `TimelineLoader`／world_timeline 的測試（timeline contract、world_timeline、timeline_model、`object_fps_pvp` client），四組都在本機跑過。
   - 處理：**只改造法、不改判定**。就緒前只執行 timeline 那一個工作（`REQUIRE(rig.executor.Pending() == 1)`、`RunNext()`），幀內不執行佇列（`Frame(false)`），model 留在佇列裡；斷言一行都沒改。檢證見合併前核准頁第 2 節。本機 2/2 過；殺它的突變 `tm-waiting-counted-written` killed。
2. **linux 的 compiler warning 閘門：新的 `-Wmaybe-uninitialized`**，在 `tests/common/asset/StoreSupport.hpp:681`（`Contents()` 的 `line.state = …`，既有的程式碼）。
   - 原因：gcc-14 -O2 的誤報。`DependencyTests.cpp` 加了測試，改變了 gcc 的 inline 判斷；基準裡原本記在 `<std>` 標頭的同類 5 筆，這次記成 0。
   - 處理：在 Linux 主機的 L1 工具鏈映像（`gyo-linux-toolchain:df-78d82e7e3e43`，g++-14，CI 的旗標）裡單檔重現；把 `ContentLine` 改成一次 aggregate 初始化之後，asset 測試目錄的 9 個檔全部沒有警告。容器 `--network none --cpus 1`、不 bind mount，用完刪掉。
3. linux 的「Plan the recorded Go modules」失敗是第 1 件連帶的：「core without SDL」那一步先 `plugin_removal.py remove`，測試失敗就提早結束、沒有 `restore`，之後讀不到 `games/object_fps_pvp/go.mod`。別張卡的 L1 這一步都過。

## L1 第二次（run 49798163070，head `5f333fd19`）：三平台全綠

linux-x64、windows-x64、macos-arm64 success，CI gate success（含 linux 的 compiler warning 閘門與 Go 檢查）。

## Linux 完整重跑（head `5f333fd19`）

asset、timeline、world_timeline 三個目錄共 149 條：VALID，149/149 killed（survived 0、wrong_failure 0、stale 0）。`docker --context gyo-linux`，g++-14，seed 4 CPU／8 GiB、兩段各 2 CPU／4 GiB，照主會話排的順序開跑。容器與 volume 已清。對 `origin/gyo2`（`a9b1005e8`）的 merge-tree 沒有衝突。

## 跟上 gyo2（merge `daaa69366`，origin/gyo2 `34c256b25`，落後 125 個提交）與突變的判斷

照 `-1217-mutation-principle` 的三類（改動行上的、本批新加或改過的、殺它的測試本批被改過的）判斷，合進來的改動不需補跑：
- Engine 這一層（asset、timeline、timeline_model、world_timeline 的程式與測試）：gyo2 這段改了 0 個檔。
- 產品 `ClientWorld.cpp`：gyo2 改的段落與本批的兩段（`TrackReadiness` 的順序表、`BuildGame` 的 `AddSystem`）不重疊，merge 沒有衝突；`DepartureView.*` gyo2 沒改。
- 在合併後的樹上重算：本批改動行 ±3 行上的突變仍是那 8 條（asset 5、timeline 3），find 都找得到、沒有 stale；產品目錄在本批改動行上沒有突變。殺它們的測試 gyo2 沒改。這 8 條在 Linux 重跑（head `5f333fd19`）與本機都 killed。

## L1 第三次（run 49952461192，合併 gyo2 後的 `0eb0846ba`）：三平台全綠

linux-x64、windows-x64、macos-arm64 success，CI gate success。對 `origin/gyo2` `cfe6c541a` 的 merge-tree 沒有衝突。
