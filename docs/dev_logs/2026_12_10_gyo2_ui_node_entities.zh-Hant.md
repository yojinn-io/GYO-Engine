# 2026-12-10 GYO2：UI 元素載入後每個一個實體（`v8-arch-gyo2-ui-node-entities`）

宣告：[ui-node-entities-declaration.zh-Hant.md](../architecture/target/v2/ui-node-entities-declaration.zh-Hant.md)（修訂 1）。動工前核准：使用者「核准」（主會話轉交，HANDOFF `v8-arch-gyo2-1210-approve-482-start`）。#472 已合併（`d9be46bd9`），本分支 merge `gyo2` 後動工。實作 Opus 5.5／high。

## 進行中的決定

- picking「P3 只等 B1」的待協調：本卡評估後回報主會話——picking 研究頁讀的是研究頁的舊分批（研究頁 B1＝宣告 B1＋B2），P3 最早在宣告 B1＋B2 之後；B3 的指標部分不等 P3（主會話同意）。
- 拆兩個 PR（宣告修訂 2）：使用者「#482 選 B」（主會話轉交，HANDOFF `v8-arch-gyo2-1210-482-split-two-prs-b`）。PR-1＝B1＋B2（本分支 #482），PR-2＝B3～B5。設計審查與純淨 Code Review 兩個 PR 各跑一次（PR-1 合併後就是 P3 依賴的介面，審查發現要改時不必兩條線一起改）；B2 +2 h，合計約 80 h、停止門檻 120 h。

## B1：生成、id 表、清單列、熱重載、binding System

### 做了什麼

- `ui`：新標頭 `UiNode.hpp`——`UiNode`（根、元素的不可變副本 `shared_ptr<const UiElement>`、列號）、`UiListItems`（列的容器）、`UiListRow`（列號）、`UiNodeReads`（解好的讀值或失敗）；`NodeElementOf`、`ResolveUiNodeReads`（包 `ResolveElementReads`，原樣用）。`UiRootState` 加 `spawnedDocument`、`spawnedCanvas`、`nodes` 與 `Node(id)`。
- `world_ui`：`SyncUiNodes`（`ExclusiveWorld`，掛在 `UpdateUi` 之前與 `ResolveUiNodes` 之前）：文件或畫布換了就整份重生（前序、父先活）、文件沒讀好或驗證不過不生、不再是根的元素消失、清單列照 binding 在尾端加減；`ResolveUiNodes`（`PostUpdate`，`ComposeUi` 之前）：從根往下走，列的元素讀列的項目，值變了才寫。
- `UiRuntime` 照舊負責互動、版面、繪製（B2、B3 才搬）；兩條路並存。
- 測試 `UiNodeTests.cpp`（ctest `ui.nodes`）：樹與順序、驗證不過不生、清單 3 → 5（上限 4）→ 2、重載／換畫布／拿掉 `UiRoot`。

### 和宣告不同的地方（已改進宣告）

1. **生成改用 `ExclusiveWorld` 的即時 spawn**（宣告第 3.2 節原寫 `Spawn::New`＋同步點）。GYO 的 stage 內沒有同步點，延遲 spawn 到 stage 結束才出現：清單在 `Update` 變長，`PostUpdate` 的 layout 看不到新列，畫面晚一幀（違反第 9 節第 6 條）；文件剛讀好那一幀 `UpdateUi` 也看不到元素。Kernel 不改。主會話判可以（2026-12-11）：差異在 Kernel——Bevy 預設在有先後關係的 System 之間自動插 `ApplyDeferred`（`bevy_ecs/src/schedule/auto_insert_apply_deferred.rs`、`schedule.rs:1913,1956`），bevy_ui 用 Commands 延遲生成也能同幀看見。已登記批次表〈後續小事〉「Kernel 在 stage 內沒有同步點」一列（`rebuild-batch-plan.zh-Hant.md`，gyo2 `2d0133110`）：再有第二個 Module 需要同 stage 看見延遲指令時開 Kernel 研究，屆時這兩個 exclusive System 改回延遲指令。
2. **列實體帶 `UiListRow`**（宣告原寫「`UiNode` 的清單列＝列號」）：列不是文件的元素，沒有 `UiNode`；樣板展開的元素的 `UiNode::listItem` 是列號。
3. `UiRootState` 多 `spawnedDocument`／`spawnedCanvas`：判斷要不要重生。
4. 測試夾具：`WorldUiTests.cpp` 的 Game World 設 `EntityIdsOptions{1'000'000, …}`（`UiNodeTests.cpp` 同）。測試自己放的根與相機用小 id（1、2），元素實體從 allotter 拿 id 時撞號（`AllottedIdAlive`，F-13）。產品本來就把固定 id 放在 allotter 範圍外（object_fps_pvp 的 `kFrameIds` 與 3'000'0xx），`PerformanceOverlayTests.cpp:174` 也早就這樣設；期望值不動，屬第 8.2 節 (a) 的「只換驅動方式」。
5. 焦點與編輯照 id 接回（第 3.5 節）在 B3：B1 時焦點仍在 `UiRuntime`。B1 的 `[ui-nodes-reload]` 只驗結構（舊的消失、新的照文件、作者元件不留、`Add<UiNode>` observer 掛回）。

### 驗證

本機 macOS（arm64，preset `test`）：

- `ctest -R "^(ui\.|performance_overlay\.|object_fps_pvp\.client)"`：13/13 通過（`ui.contract`、`ui.runtime`、`ui.layout`、`ui.text_field`、`ui.world`、`ui.render`、`ui.lobby`、`ui.nodes`、`performance_overlay.module`、`object_fps_pvp.client.1～4`）。
- 既有測試的期望值沒有改；只有第 4 條的夾具 id 範圍。
- 中途踩到兩次：同一個 System 掛兩處會被 Kernel 拒絕（D-E19），所以拆成 `SyncUiNodes`、`SyncUiNodesForLayout` 兩個 System、共用實作；測試夾具撞 id（上面第 4 條）。
- 沒跑：L1 三平台（push 後跑）、突變（B1、B2 的新突變在 B2 一起寫進 `ui_mutations.json` 再跑，宣告修訂 2 第 6 節）、全量建置（會先 clone DXC，這批不碰渲染，只建了上面用到的 target）。
- 工時：B1 約 6 h（含兩次建置失敗的修正；沒有精確計時），在 16 h 內。
