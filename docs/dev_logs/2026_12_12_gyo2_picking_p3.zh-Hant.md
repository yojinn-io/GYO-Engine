<!-- batch: 2026_12_12_gyo2_picking_p3 -->
# 2026-12-12 picking P3：UI backend 進 `world_ui`（`v8-arch-gyo2-picking-p3`）

Owner：「任務卡」picking P3（GYO2 主會話開的卡）。分支 `claude/gyo2-picking-p3-69988a`（開向 `gyo2`，draft PR #507）。作者 Opus 5.5／high。宣告：[picking-p3-declaration](../architecture/target/v2/picking-p3-declaration.zh-Hant.md)（修訂 1）。

## 前提

- 上層：picking 研究 #479 的 P3 列；P1（#485，`StepPicking`）、P2（#496，`world_picking`）；UI 節點實體 #482／#491（元素是實體、`UiComputedNode`、`stack`）。
- 上段（資料契約 `gyo.ui` 升版、`world_ui` 的依賴與公開函式），所以先寫宣告、核准前不寫程式。

## 宣告那一步

- 修訂 0（`ea28c1d45`）：設計、偏離 Bevy E1～E7、UI-12／UI-13 草稿、測試清單、突變約 15 條、估時 8 h（超過 12 h 停）。
- 敵對式檢查（Opus／high，只給宣告與使用者原話「P3 開卡」）：blocker 1（`pickable: false` 沒傳到之後長出來的列）、should 5、nit 若干。修訂 1（`d6bd841a3`）全部處置：`UiListItems::pickable` 記旗標；排程寫明 `UpdateUi` 之前；Client 測試的 `gyo_product_units` 也要補；`[ui-pick-respawn]`、`[ui-pick-last-frame]` 的判定改準；拿掉等價的「不查 `UiComputedNode::shown`」突變。

## 使用者的決定

- **動工前核准**（主會話轉，HANDOFF `v8-arch-gyo2-1212-approve-507-start`，gyo2 `8beece528`）：原話「核准 P3 動工」。範圍＝修訂 1（含第 11 節卡片自判 8 件）、估時 8 h／停 12 h、設計審查 Opus／high、純淨 Code Review Fable／high。動工前 merge `origin/gyo2`（`d48ade7e2`）。

## 實作（`c89ad3f8a`）

照宣告第 9 節的先後：

1. **`gyo.ui` v5 `pickable`**：`UiElement::pickable`（`std::optional<bool>`）；codec 八種元素的鍵清單、讀、寫回（寫了才寫）；驗證 v1～v4 寫了 → `UnsupportedVersion`；`kUiSchemaVersion` 5。`golden_v5.json`／`golden_v5_canonical.json`（清單樣板寫 `true`、容器寫 `false` 帶子元素）。
2. **`Ui::ToViewportPixels`**（`UiRoot.hpp`、實作在 `UiLayout.cpp`）；`UpdateUi` 改用它。
3. **生成時掛 `Pickable`**：`Spawner::Element` 多一個「上面寫了 false」的旗標；寫了或上面寫了 → 同一次 `Spawn` 帶 `Picking::Pickable{false, false}`；清單的容器記 `UiListItems::pickable`，`SyncRows` 長列時照它。
4. **`PickUiNodes`**：`PickedRoots`（`acceptsInput`、`shown`、相機有 `Camera`；照相機、order 大、entity 大排）、`PickRoot`（`ToViewportPixels`、`stack` 由後往前、框與裁切框）、每組一份 `PointerHits{order = {相機 order, 1, 根 order}}`。掛在 `PickingOptions` 的 schedule／stage、`PickingBackendSet`；和輸入同 stage → `SyncUiNodes` 之後、`UpdateUi` 之前；只和繪製同 stage → `ComposeUi` 之後。
5. **依賴**：`config/modules.csv` 的 `world_ui` 加 `picking;world_picking`；`gyo_expect_links` 跟著改；帶 `world_ui` 的 World 補 `world_picking`：`ClientFrameWorld`、`games/object_fps_pvp/CMakeLists.txt`、`tests/object_fps_pvp/CMakeLists.txt`、四個測試 World。
6. **測試** `tests/common/ui/UiPickingTests.cpp`（ctest `ui.picking`，12 個案例）；契約測試加 v5 兩案、版本那一案改判定（第 8 節的改判定檢證，照宣告）。
7. **文件**：`ui.zh-Hant.md`（第 4.1、4.3、4.6 節，UI-1 補一句，UI-12、UI-13，第 6.1、6.2 節）、`picking.zh-Hant.md`（backend 列）、`WorldUiModule.hpp` 開頭註解。

### 和宣告不同的地方（卡片判，合併前核准頁列出）

1. **backend 沒有寫視區檢查**（宣告第 4.3 節第 2 點、E7、突變 `ui-pick-no-viewport-check`）：排版的裁切從設計畫布起算（`UiLayout.cpp` 的 `WalkTree`，根的 clip＝設計畫布），`fit` 把設計畫布整個放進視區（`FitDesignCanvas`：倍率取兩軸的小者、置中），所以任何元素的裁切框都在視區裡，視區外的點不會命中。檢查改變不了結果、突變是等價的，照「先問該不該存在」不寫。Bevy 要檢查，是因為它的節點不裁到視區。`[ui-pick-viewport]` 照留（視區外不命中，由裁切守）。宣告寫的「元素超出視區（位置在設計畫布外）」造不出來：那一塊被裁掉了。
2. **「版面排好後才失敗的根」不用字型造**：`shown` 假而 `stack` 不空只在 `AddFonts` 加字型失敗時發生；`FontData::FromBytes` 已用 HarfBuzz 與 FreeType 檢查過同樣的事，`TextContext::AddFont` 剩下的失敗只有記憶體不足，測試造不出來。第一版因此沒測、沒放突變；設計審查 S2 指出可以在兩幀之間直接把 `UiRootState::shown` 設成假（每幀開始到 backend 之間沒有人寫它），審查後照這樣補（見〈審查與修正〉）。
3. **突變**：第一版 14 條（宣告估約 15：少了「不查視區」與「不看 `shown`」），審查後 16 條。

### 寫測試時踩到的（測試的錯，不是實作的錯）

- `golden_v5` 與測試文件少了 `focus_order`（這個鍵仍必填）。
- 測試寫的 `Move` 沒帶 `delta`：`StepPicking` 對 delta 0 的 `Move` 不判拖（`StepPicking.cpp` 的 `Move`），拖不起來。測試照前一個位置算 delta。
- `REQUIRE_MESSAGE(…, (cond ? "a" : "b"))` 在 doctest 被記成 `1`，突變 `ui-pickable-not-on-grown-rows` 被判 `wrong_failure`；改成先存成字串。

## 驗證

- 本機 macOS x86_64，`core` preset：`ui.contract`、`ui.picking` 與其他 `ui.*`、`performance_overlay.module` 通過（`ctest-cpu-1.txt` 為全部的結果，見下）。
- 突變（D184 範圍 A：新的 14 條＋搬過的 `ui-pointer-not-scaled`）：第一次 14/15（`mutations-local-1.txt`），`ui-pickable-not-on-grown-rows` 是上面的 `wrong_failure`；改測試後 2/2（`mutations-local-2.txt`）。證據在主 checkout `build/evidence/v8-arch-gyo2-picking-p3/`。
- object_fps_pvp 的 Client 測試（`test` preset，`gyo_object_fps_pvp_client_tests`，`ctest -R object_fps_pvp.client -L cpu`）：**4/4 通過**（`ctest-client-1.txt`）。Frame World 多帶 `world_picking` 後行為不變（宣告第 8 節停止條件 4 沒有碰到）。

## 審查與修正

兩份都只讀碼（範圍 `d48ade7e2..c89ad3f8a`），子 agent 不能寫檔，由卡片照原文的結論存入：

- 設計審查：general-purpose，Opus／high；blocker 0、should 4、nit 9。`build/evidence/v8-arch-gyo2-picking-p3/design-review.zh-Hant.md`。
- 純淨 Code Review：`pure-code-reviewer`，Fable／high（picking 的 backend 是機制級別）；高 2、中 3、低 15（含測試 4 條）。`pure-code-review.md`。

### 修了

- 設計 S1：`[ui-pick-viewport]` 原本的點不在任何元素框裡，是空測試。`kBoard` 加畫布外的元素 `outside`（設計 (-50, 10)），指標在它的框裡、視區外：沒有 `PointerHits`（拿掉裁切就會命中）。文件補上前提（只有 `fit`）。
- 設計 S2：`[ui-pick-shown]` 加「排好但沒畫出來」的子案（兩幀之間把 `shown` 設成假），加突變 `ui-pick-ignores-root-shown`。
- 設計 S3：「`PickUiNodes` 在 `UpdateUi` 之前」的邊沒人守（`[ui-pick-dead-camera]` 擋不住：`UpdateUi` 先跑也會清相機）。加案例：兩幀之間把根換到另一台相機，這一幀的 `HitData::camera`、`PickOrder::camera` 仍是舊的、下一幀才換；加突變 `ui-pick-after-update-ui`。另兩條邊拿掉時 Kernel 照登記順序排出同樣的先後，等價，不放（同 PR-2）。
- 設計 S4：dev_log（本檔）。
- 純淨 4（部分）：繪製 stage 那一支加行為測試 `[ui-pick-compose-stage]`（picking 掛在 `PostUpdate` 時讀這一幀畫的）。
- 設計 nit 1：`ui.zh-Hant.md` 第 8 節「要選哪一幀由那張卡定」改寫成 P3 到 P4 之間兩套命中並存的狀態；第 4.1 節 `pickable` 註明只對 picking。
- 設計 nit 2：`"pickable": 0` 也查 `code`（`ValidationFailed`）。
- 設計 nit 3、純淨 13：分組先算一次（`GroupsOf`），render target 在組的層級比。
- 設計 nit 4、純淨 8：`Spawner::Element` 的參數改名 `pickableAbove`、本節點的 `pickable`；共用的 `UiNode` 先建好。
- 設計 nit 5：`sealed_box`、`sealed` 也正面確認掛了 `Pickable`。
- 設計 nit 8：文件補「stage 都不同時，相機與視區可能是這一幀 `UpdateUi` 寫的」。
- 純淨 6、7：`PickOrder::layer` 的 1 與 `Pickable{false, false}` 在 `world_ui` 裡取名（`kUiLayer`、`kIgnoredByPointer`）。放進 `picking` 的公開標頭要動 P1 的介面（宣告停止條件 2），只在本 Module 取名。
- 純淨 9：`PickedRoot`／`PickedRoots` → `RootCandidate`／`RootCandidates`（是候選，不是被 pick 到的）。
- 純淨 12（部分）：沒掛 `CameraTarget` 時用 `Camera::kMainTarget`（同 `CameraOf` 的處理；兩個 query 沒合）。

### 不修，有理由（合併前核准頁列出）

- 純淨 1 `world_ui` 硬性依賴 `world_picking`（建議拆成橋接 Module）：宣告第 4.1 節，使用者已核准。Bevy 的 UI backend 是 `bevy_ui` 裡用 feature 開的 plugin，`DefaultPlugins` 預設開。要拆時是新 Module＋`ui_render` 那樣的橋接，約 2 h；交使用者看。
- 純淨 2 `pickable` 往下傳、`true` 沒有效果：宣告第 4.2 節與 E4（只做 Godot 的 IGNORE；要「子孫再打開」時換成字串列舉，舊的布林照讀），已核准。
- 純淨 3 兩套命中：宣告第 6 節，P4 收成一套；狀態寫進 `ui.zh-Hant.md` 第 8 節。
- 純淨 4 `PickingOptions` 的讀法重做一份（建議 `world_picking` 給 helper）：要加 `world_picking` 的公開函式（停止條件 2）。P5、P6 的 backend 也會用到，記為後續。
- 純淨 5 `UiListItems::pickable` 的位置：宣告第 4.2 節（敵對式檢查的 blocker 處置），已核准；放到每個 `UiNode` 上要每個元素多一個欄位。
- 純淨 10 根的先後寫兩次（picking 降冪、`ui_render` 升冪）：跨 Module 的整理，現在一致，有 `[ui-pick-same-order-entity]` 與 `ui_render` 的測試各守一邊。
- 純淨 11 depth 用名次、out 參數：名次是宣告 E2；`drawOrder` 與 `stack` 的位置相同。
- 純淨 14 picking 關掉時 backend 照跑：`StepPickingEvents` 讀掉丟棄；Bevy 是在 backend 的 set 掛 run condition，這是 `world_picking` 的 set 該給的機制，記為後續。
- 純淨 15 `kXxxKeys` 八份、`version < 5`：既有寫法。
- 純淨 16 `ToViewportPixels` 的位置：宣告第 4.4 節。
- 純淨 17 測試 World 的 Module 清單第 5 份：記為後續（共用的 units builder）。
- 純淨 18 方括號標籤：突變目錄的 `expect`（專案慣例）。
- 純淨 19 一案驗四件事：照留。
- 純淨 20 同一個 target 兩台同 order 的相機：宣告第 4.3 節第 4 點，作者的歧義、照 Bevy 不處理；`pickable: false` 的按鈕仍送 `UiAction`：P4。
- 設計 nit 6（`Pickable` 的值沒有突變）、nit 7（標頭與實作檔）、nit 9（宣告的 E7 被取代：寫在核准頁）。

### 修正時踩到的（測試的錯）

- `[ui-pick-compose-stage]` 第一次 World 建不起來（D-E5：`UpdatePickingRun` 在 PostUpdate、測試的 `TestWritePointers` 寫死在 PreUpdate，排序違反 stage 順序）。測試的指標寫入改掛在 picking 的 stage；記錄改在 `Last`（PostUpdate 送的 `PointerHits` 在同一幀讀到）。

### 修正後的突變（D184）

P3 的 17 條全跑（程式改寫過，`find` 改了 5 條：`ui-pickable-not-inherited`、`ui-pick-same-order-entity`、`ui-pick-within-zero`、`ui-pick-layer-zero`、`ui-pick-any-target`；新加 `ui-pick-ignores-root-shown`、`ui-pick-after-update-ui`）：**17/17 killed**（`mutations-local-3.txt`）。改寫後逐條確認 `find` 只出現一次。

### 合併前的完整重跑（Linux 主機）

主會話同意用 1 段（2 CPU／4 GB，容器 `gyo-mut-picking-p3-full-0`，和 #499 並行），超過 8 h 先停下回報。範圍照宣告第 8 節：`ui_mutations.json`（139）、`tests/common/world_picking/mutations.json`（31），加上 `changed-files` 選到的其他目錄 7 條（`find` 落在改動檔），共 177 條（`container_run.py plan --scope all --only-file`，清單在 `full-only.txt`）。

排除 object_fps_pvp 的 192 條：`changed-files` 因 `games/object_fps_pvp/src/client/ClientWorld.cpp` 選到它們，但這個檔只在 Frame World 的單位清單加了 `"world_picking"`，不在宣告範圍；Client 測試 4/4 通過（`ctest-client-1.txt`）。主會話同意排除。

踩到的（主機資源）：`container_run.py start` 不收 CPU、記憶體的參數，照主機放得下幾段來分配（`asked 1, fit 5`）。seed 的建置沒設上限、14 路並行（約 25 min），segment 以 `--cpus 14 --memory 26g` 跑了約 3 min，超出主會話給的 2 CPU／4 GB。發現後先 `docker update` 收緊，再停掉這一段：SIGTERM 不跑 runner 的 `finally`，`config/modules.csv` 留在突變狀態，用 `git checkout` 還原後，以 `--cpus 2 --memory 4g`、`CMAKE_BUILD_PARALLEL_LEVEL=2` 照原命令重啟同一段。已回報主會話（它通知了 #499 卡：11:13～11:42 UTC 主機被搶，那段的 timeout 要多看）。還原後容器內的 checkout `git status` 乾淨（只有 `modules.csv` 一個殘留）；本機工作樹沒有受影響。

規則對照：該抓到的是「用工具前先讀它做什麼」（AGENTS §2.3 現況看程式，不憑印象）與主會話給的資源條件；實際上沒有人事前抓到，是 start 的輸出印出 `--cpus 14` 後卡片自己發現。之後用 `container_run.py` 前先讀它怎麼分配資源。

結果（`0b17ba37c`，`collect` 判 VALID，`container-summary.txt`；`run.json` 的 `per_segment` 仍記 start 時的 14 CPU／26 GB，實際跑在 2 CPU／4 GB）：**177 條，176 killed**，survived 0、wrong_failure 0；ui 139／139、world_picking 31／31、其他 7 條中 6 條 killed。約 67 min（11:42～12:49 UTC）。

剩 1 條 `build_failed`：`ei-not-default`（`config/modules.csv` 的 entity_ids 改成不預設帶）。這是既有的，不是 P3 造成的：批次表〈後續小事〉已記為「在 gyo2 上就是 build_failed」（#497 的 shell 線也遇到）。沒有用 `classify`（它會照主機分配再 seed 兩次，又超出 2 CPU／4 GB），改在本機單獨跑（`ei-not-default-head-local.txt`：build_failed），手動重現後看到失敗擋在 **configure**：`GyoUnitRegistry.cmake:192`，「`net` is carried by default but depends on `entity_ids`」。base `8beece528` 的 entity_ids 與 net 兩列和 head 一字不差，P3 沒有改這兩列。這補上了〈後續小事〉寫的「擋在 configure 還是 build 未確認」，已轉主會話。

L1（手動 dispatch，run 48967404617，`0b17ba37c`）：linux-x64、windows-x64、macos-arm64 **都通過**。
