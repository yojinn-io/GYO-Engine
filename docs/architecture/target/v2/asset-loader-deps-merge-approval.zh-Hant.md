<!-- batch: v2-asset-loader-deps -->
# 合併前核准：loader 宣告引用（`v8-arch-gyo2-asset-loader-deps`）

PR #523（`claude/gyo2-asset-loader-deps-14b34e` → `gyo2`）。宣告：[asset-loader-deps-declaration.zh-Hant.md](asset-loader-deps-declaration.zh-Hant.md)（修訂 1）。動工前核准：2026-12-16，HANDOFF `v8-arch-gyo2-1216-approve-wave1`，使用者原話「照建議，都核准」（Q1＝A、Q2＝A）。作者 Opus 5.5／high。

## 0. 一句話

`TimelineLoader` 把片段的素材宣告成「不帶型別的引用」，store 照既有的依賴邊持有它們，`Ready({timeline})` 就回答「連片段的素材都到齊了沒」；產品的手列（`RequestCutscenes`）拿掉了。Engine 改了兩行判斷＋一個入口，其餘沿用 AS-13。

## 1. 改了什麼

| 批 | commit | 內容 |
|---|---|---|
| E1 | `90306bccd` | `LoadContext::ReferenceUntyped(AssetId)`（不回傳值，記 `typeName` 空字串）；`AddEdges` 第 3 步對空 `typeName` 不比對型別；`TimelineLoader::Load` 照軌、片段順序逐段宣告、同一個 id 只一次；測試 8、突變 6 |
| P1 | `de28d936b` | 刪 `RequestCutscenes`、`CutsceneAssets::clips`／`expanded`、`RequestCutscenesSystem`；`CutsceneHandles` 只交 timeline；`SoundCutscene` 以 `AssetRef<Clip>` 讀依賴的值 |
| 審查後 | `e348a7855` | 文件（timeline 第 3 節、RC-LD2 改寫、RC-LD3、宣告修訂 1 的待開卡 #2）；`DepartureView.hpp` 的 include 搬家、兩處斷行 |
| L1 後 | （本次） | `TimelineModelTests.cpp` 那一案的造法（第 2 節）；`StoreSupport.hpp` 的 `Contents()` 改成 aggregate 初始化（gcc-14 誤報） |

停止條件 1～4 都沒有碰到：store 只多一個條件，邊結構、件數等式、`DeclaredReference` 的欄位都沒改；既有 `References()` 與 `depend:` 各案沒有改判定；`client: departure cutscene:` 全過；用時在估時內。

可見的差別（宣告第 7 節已寫）：載入進度條的分母不再算片段音效；「好了」的判定不變。

## 2. 判定的變更

沒有改任何斷言。有兩處動到既有的測試或守衛，都不改判定：

- 既有突變 `as-store-edge-type-unchecked` 的 find 正好是改的那一行，只把 find 換成新的行（replace 與殺它的測試不變），本機 killed。
- **`timeline_model: a model that loads after the timeline was skipped …` 的造法**（`tests/common/world_timeline/TimelineModelTests.cpp`；L1 第一次失敗後改）。照改判定的檢證五點寫：
  1. 守的性質：model 在 timeline 之後才到時，在播或持有的播放器留 `Waiting`、到了才寫（`Hold`），放手的不寫（`Release`）。這個情況在新行為下照樣會發生：timeline 先 `Loaded`，它的依賴還在佇列。
  2. 放寬的面：沒有。斷言一行都沒改。改的是造法：原本靠「model 由 `timeline_model` 的 System 晚一幀才請求」造出「model 晚到」；現在 model 是 timeline 的依賴，timeline 一完成就排進佇列，`Frame()` 的 `RunAll` 會在同一次一起載完。改成就緒前只執行 timeline 那一個工作（`RunNext`），幀內不執行佇列（`Frame(false)`）。
  3. 收緊的面：多一個 `REQUIRE(rig.executor.Pending() == 1)`，確認開始時佇列裡只有 timeline。
  4. 其他判定是否仍守著：殺這個案的突變 `tm-waiting-counted-written` 本機 killed；同檔另一案沒改、照過。
  5. 根據與證據：dev_log〈L1 第一次〉；L1 失敗的輸出（run 49786367409，三平台 `TimelineModelTests.cpp:263`）；本機 `gyo_timeline_model_tests` 2/2。

## 3. Design Invariant 的最終文字（已核准）

已核准：2026-12-17 使用者原話「#523 照建議核准」，HANDOFF `v8-arch-gyo2-1217-approve-523`。架構頁 `asset.zh-Hant.md` 的 AS-13 已是這段文字。

**AS-13**（`asset.zh-Hant.md`）在第一句後補半句，其餘不變：

> **AS-13 依賴由 Engine 推出。** loader 經 `LoadContext` 宣告引用（id 或 catalog 裡的路徑），拿到不持有的 `AssetRef`；**只用 id 的引用可以不帶型別，型別取 catalog 那一筆的，不判 `TypeMismatch`**；持有依賴的是 store 的依賴邊；……（後略，未改）

守衛加：不帶型別的 4 案、`loader: ReferenceUntyped …`；突變加 `ar-untyped-typed`、`as-store-untyped-type-checked`、`as-store-untyped-unknown-skipped`。

timeline 的 TL-1～TL-5 不變（`gyo_expect_timeline_links` 不動）。timeline 第 3 節那條說明（不是 DI）改成「loader 把每個片段的 asset id 宣告成不帶型別的引用」，並寫明兩種讀法與「寫錯型別＝讀到空、不播」。

## 4. 審查與處理

設計審查（Opus／high，唯讀）：沒有 blocker，should 2、nit 4。純淨 Code Review（`pure-code-reviewer`，Fable 5.2／high，只給 git 範圍）：沒有明顯 bug，中 3、中低 1、低 4。報告在主 checkout `build/evidence/v8-arch-gyo2-asset-loader-deps/design-review.md`、`pure-code-review.md`。

| 發現 | 出處 | 處理 |
|---|---|---|
| `timeline_model` 自己以型別 `Load` 片段 model，和新寫的「以依賴讀」不一致；`AssetView` 沒有 `State(AssetRef<U>)` | 設計 F1 | 文件承認兩種讀法（本卡）；改成一種讀法列**待開卡 #2**（動公開介面） |
| RC-LD2 的觸發其實已成立（`UiDocumentLoader` 早就去重） | 設計 F2、純淨 #5 | RC-LD2 改寫：觸發改成第三個 loader 或重複的邊看得見；不在本卡把去重移進 `LoadContext`（會改 Fbx、Material 的邊數） |
| 型別寫錯時從「載入期的 `TypeMismatch`」變成「讀到空、不播、不告知」 | 純淨 #1、設計 N4 | 不改，寫進 timeline 第 3 節。不帶型別引用的固有代價；Godot 動畫音效軌同樣靜默略過（`scene/animation/animation_mixer.cpp:1784-1785`），Bevy 讀不到回 `None`；要告知的一方有 `AssetView::TypeOf(id)` |
| 所有片段軌一律宣告，作者沒有出口 | 純淨 #2 | 加 **RC-LD3**（某種軌要串流、或 `asset` 不是 catalog id 時 → `TimelineSettings` 或讀軌的一方宣告）。今天的預設同 Bevy、Godot；設計審查第 4 項判「沒有釘死」（作者可不登記該型別的 loader＝略過） |
| 空字串當「不帶型別」 | 純淨 #3、設計 N1 | 維持（設計審查：API 是獨立入口，空字串只是紀錄的編碼；Bevy 內部用 `Option<&str>`，`loader_builders.rs:227-231`）。`AssetTypeName` 寫成空字串屬誤用，不加守衛 |
| `ReferenceUntyped` 回 `void`、`Segment::asset` 仍是字串 | 純淨 #4 | 維持宣告第 4 節的判斷：不帶型別的 `AssetRef` 沒有 `U` 可放；讓 timeline 的資料型別依賴 asset 是另一個取捨，今天沒有需要 |
| `SetOff` 才加入的 timeline 不等依賴就開播 | 純淨 #6、設計 N2 | 改動前就有，今天的內容走不到；轉主會話作〈後續小事〉候選（`StartCutscene` 改看 `Ready({timeline}).dependenciesFinished` 一行） |
| 多餘的 include、斷行 | 設計 N3、純淨 #7 | 本卡改 |
| 測試支援（executor、內容根）又寫一份 | 純淨 #8 | 不改：既有模式（tests 下約 10 份），抽共用 fixture 不在本卡 |

Q1／Q2 的前提：設計審查查證成立，沒有推翻的證據。

## 5. 驗證

- L1 第一次（run 49786367409，head `e348a7855`）：三平台失敗，原因是 `timeline_model` 的測試造法（第 2 節）與 linux 一個 gcc-14 的 `-Wmaybe-uninitialized` 誤報換了位置（`StoreSupport.hpp` 的 `Contents()`，改成 aggregate 初始化；在 L1 的工具鏈映像裡單檔重現與確認）。Go 那一步是連帶的。詳細在 dev_log。本機只建了我判斷相關的目標、漏了 `gyo_timeline_model_tests`；之後用到 timeline 的四組測試都在本機跑過。
- 本機（macOS x64，`test` preset，`ninja -j4`）：`gyo_asset_tests` 90/90、`gyo_timeline_tests` 23/23、`gyo_timeline_contract_tests` 10/10、`gyo_world_timeline_tests` 24/24；`object_fps_pvp.client.1`～`.4` 全過；審查後重建，`client: departure cutscene:*` 12/12。
- 突變（本機，D184 範圍 A，一次一條）：新 6＋既有 2，8/8 killed。
- Linux 完整重跑（`docker --context gyo-linux`，asset、timeline、world_timeline 三個目錄共 149 條，head `5f333fd19`）：VALID，149/149 killed（survived 0、wrong_failure 0、stale 0）；seed 4 CPU／8 GiB，兩段各 2 CPU／4 GiB，g++-14；容器與 volume 已清。
- L1 三平台（run 49798163070，head `5f333fd19`）：linux-x64、windows-x64、macos-arm64 全綠，CI gate success。
- 證據：主 checkout `build/evidence/v8-arch-gyo2-asset-loader-deps/`。

## 6. 待開卡與後續

#2 的登記與觸發條件已核准：2026-12-17 使用者原話「#523 照建議核准」，HANDOFF `v8-arch-gyo2-1217-approve-523`。

| # | 項目 | 觸發條件 |
|---|---|---|
| 1 | 產品把場景檔改成經 asset store 載入（Q2 A；主會話已登記 feature-lines） | 下一次改 `PvpWorld.cpp` 的 `LoadGameContent` 場景讀取段；或產品要在執行中載入新場景 |
| 2 | `AssetView` 加 `State(AssetRef<U>)`，`timeline_model` 改讀依賴邊、拿掉 `FollowState::models` | 下一次動 `timeline_model` 或 `AssetView` 的批 |

〈後續小事〉候選（主會話登記）：`StartCutscene` 等 timeline 連同依賴（第 4 節）。

## 7. 交使用者決定

無待使用者項（第 3 節、第 6 節已核准：2026-12-17 使用者原話「#523 照建議核准」，HANDOFF `v8-arch-gyo2-1217-approve-523`）。

## 8. 合併前的最後狀態

- 跟上 gyo2：merge `daaa69366`（origin/gyo2 `34c256b25`）。合進來的改動沒有碰到本批這一層，三類突變不需補跑（理由見 dev_log〈跟上 gyo2〉）。
- 程式的 head：merge `daaa69366`（L1 在它之後的提交上重跑，那之後只有文件）。
- L1 三平台：合併 gyo2 之後的 `0eb0846ba` 上 run 49952461192 全綠（之前 `5f333fd19` 上 run 49798163070 也全綠）。
- Linux 完整重跑：VALID，149/149 killed。
- 已合進 `origin/gyo2` `34c256b25`，沒有衝突；之後 gyo2 前進到 `cfe6c541a`（多 23 個提交），`git merge-tree` 仍沒有衝突。
- 待決：無待使用者項。
