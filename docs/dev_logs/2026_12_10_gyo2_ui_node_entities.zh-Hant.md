<!-- batch: 2026_12_10_gyo2_ui_node_entities -->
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
- L1：三平台綠（手動 dispatch，run 48563516927，`f9ae5a972`）。

## B2：layout System、同一幀查詢、從實體繪製、呼叫處（進行中）

### 第一步（本 commit）

- **一份排版計算、兩種樹**：`UiRuntime.cpp` 的 `ElementSizer`／`ElementWalk` 改成對「樹」泛型——`DocumentTree`（文件的元素，`UiRuntime` 自己的版面，B3 前互動還要用）與 `NodeTree`（根底下的元素實體）。尺寸、`fit_content`、裁切、`visible`、位置 binding、清單的列都是同一段程式；`fit_content` 的子元素從樹拿（實體上的 `UiNode` 不帶子元素）。
- `ui`：`UiComputedNode`（像素框、裁切、繪製順序、`shown`）；`UiNodeQueries`（四個 Query 的參考）；`LayoutUiNodes`（同一幀查詢，UI-10：layout System 也呼叫它）；`UiEvaluatedElement::node`；`UiRuntime::ComposeLaidOut`（用 runtime 的焦點、按下、編輯，畫外面排好的元素；B3 這些搬到實體後退場）。
- `world_ui`：`LayoutUiNodes` System（`PostUpdate`，`ResolveUiNodes` 之後、`ComposeUi` 之前；相機、viewport、字型、寫 `UiComputedNode`、`skipped`）；`ComposeUi` 改成照 `drawOrder` 讀元素實體的 `UiNode`／`UiNodeReads`／`UiComputedNode` 畫。
- 呼叫處：`world_performance_overlay` 的 `PublishOverlayGraph`（`Last`，在 layout 之後）直接讀 graph 元素的 `UiComputedNode`，不必再算；`client_main.cpp` 的診斷 `HitAt` 讀 `UiComputedNode`（畫面上看到的那份，B3 後命中也用它）。宣告第 3.6 節寫的是「改用同一幀查詢」；讀 layout 的結果更直接，而且 `WatchFrame` 加四個 Query 會超過 Kernel 的 16 個參數上限（單獨編譯 `client_main.cpp` 時抓到）。`PerformanceOverlayTests.cpp:500`、`ClientTests.cpp` 的 `ElementCentre` 改讀 `UiComputedNode`。
- 測試改驅動方式（第 8.2 節 (a)，期望值一個字都不改）：新的 `UiWorldSupport.hpp`（帶 `world_ui` 的小 World、整數 viewport 的相機、根、binding；`Compose`／`EvaluateLayout`／`LayoutNow`（同一幀查詢）／`Laid`）。改了：`TextPlacementTests` 8 案（純繪製；互動 2 案留 B3）、`WrapBindingTests` 10 案（互動 2 案留 B3）、`RuntimeTests` 252、290、344、479、542、625 與 master 的逐位元 golden（`CheckGolden`，三種 viewport、兩份文件）。預覽的案用文件的 preview 值填 binding（第 3.8 節：工具的預覽改走小 World）。
- 新測試 `[ui-layout-query]`（`WrapBindingTests`）：Update 裡寫 binding 後的同一幀查詢＝同一幀 layout System 寫進 `UiComputedNode` 的結果（實體、id、順序、列號、框、裁切）。`[ui-fit-same-frame]` 改用同一幀查詢（#472 給 I4-ui 的承諾）。

### 第 8.2 節 (a) 的實際結果（逐案）

五點整組相同：守的性質＝各案原本的行為；放寬的面＝無；收緊的面＝無；放寬的性質由別的判定守住＝不適用；證據＝每案期望值不變，diff 只動「怎麼跑到那個狀態」「怎麼讀結果」。兩處要說明的驅動差異：

1. `WrapBindingTests`「a box sized by its text holds it at fits other than 2」：原本的 viewport 是 `width × width/2`（奇數寬時高度有小數）；相機的目標只有整數像素，改成 `width × width`。設計畫布是 100 × 50，兩者的 fit 都是 `width/100`（寬度決定），掃過的縮放比例相同；畫布在 viewport 裡上下置中多了位移，這個案只數字形、行數、有沒有省略號，不看 y。
2. `TextPlacementTests`「slider's value is shown whole」：兩個 label 原本共用一個 `UiText`（字形用 atlas 位置比對），改成同一個 World 換文件（`UiWorld::Show`），atlas 照樣共用。

本機驗證：`ctest -R "^(ui\.|performance_overlay\.|object_fps_pvp\.client)"` 13/13 通過；`client_main.cpp` 單獨編譯通過（PvP 程式本體的 target 會先建 SPIRV-Tools，留給 L1）。

留到 B3（互動或預覽退場一起做）：`RuntimeTests` 309、325、374、408、439、661、854（`Update`／`InteractionState`），281（刪，第 8.2 節 (c)）；`TextFieldTests` 217～402；`TextPlacementTests` 126、147；`WrapBindingTests` 322、350；`UiContractTests` 131（預覽；`ui.contract` 只連 `ui`＋`json`，資料契約的測試不連 World，B3 拿掉 `ComposePreview` 時改寫）。

### 第二步：突變與文件

- `ui_mutations.json`：排版走訪改成泛型後 `find` 對不上的既有 8 條照原意改寫（`ui-skip-ends-walk` 原本是「走到第一個略過的就停」，lambda 的 `return` 只跳到下一個兄弟，改成用旗標讓後面的兄弟都不走）；新加 11 條（元素實體 6、版面與繪製 5，`ui.zh-Hant.md` 第 6.2 節）。
- 第一輪 15/19 killed。沒殺掉的 4 條照「契約要補」處理（只加判定，既有判定不改）：
  - `ui-nodes-canvas-change-ignored`（wrong_failure）：先失敗的是沒帶標籤的 `CHECK_FALSE`／`REQUIRE`，`[ui-nodes-canvas]` 沒跑到；給這兩個判定帶上同一個標籤（判定本身不變）。
  - `ui-compose-unordered`（survived）：測試裡實體的查詢順序剛好等於繪製順序。新測試 `[ui-draw-order]`：清單後來變長，新列的實體排在查詢的最後，但要照文件順序畫——和一開始就是兩列的 World 畫出的矩形順序相同。
  - `ui-layout-rows-past-count`（survived）：`[ui-layout-query]` 加一步「Update 裡把清單變短後的同一幀查詢」（列在 `panels` 畫布；第一次寫在 `texts` 上，那張畫布沒有清單，突變照樣活，改了）。突變下超出長度的列會用到界外的項目。
  - `ui-layout-skipped-kept`（survived）：`[ui-world-skipped-this-frame]`：相機拿掉的那一幀什麼都不排，`skipped` 是空的。
- 第二輪：這 4 條與相關的 2 條全 killed（19/19）。整份 `ui` 的完整重跑在 PR-1 的審查處置之後、合併前跑（第 8.4 節）。
- `ui.zh-Hant.md`：第 4.5 節（一份排版兩種樹、同一幀查詢、`ComposeLaidOut` 的過渡）、第 4.6 節（元件表加五個元件、`UiRootState` 的新欄位；System 表加 `SyncUiNodes*`、`ResolveUiNodes`、`LayoutUiNodes`，`ComposeUi` 改讀實體）、第 6.1 節（`ui.nodes`、小 World 驅動）、第 6.2 節（PR-1 的突變）；頁首的「實作合併前仍是舊程式」改成 PR-1 的過渡說明。

### PR-1 的審查與處置

- 設計審查：Opus／high，general-purpose，唯讀；給宣告、批次表〈每批的設計審查〉、`ui.zh-Hant.md`、dev_log、git 範圍 `0e15f2386..HEAD`。結論：方向合理，無 blocker；should 三條（A、B、E）。
- 純淨 Code Review：Fable 5.2／high，`pure-code-reviewer`，只給 git 範圍。高 3、中 5、低 7。
- 報告：主 checkout 的 `build/evidence/v8-arch-gyo2-ui-node-entities-pr1/`（`design-review.zh-Hant.md`、`pure-code-review.zh-Hant.md`）。

| 項目 | 處置 |
|---|---|
| 純淨 H2（`UiRoot` 拿掉後加回同一份文件不重生） | **bug**：先寫失敗的判定（`[ui-nodes-unrooted]` 加「state 不再記生成」、新 `[ui-nodes-rooted-again]`），重現後修——`SyncNodes` 把不再是根的實體的 `spawnedDocument`／`spawnedCanvas`／`nodes` 清掉。突變 `ui-nodes-rerooted-stale` |
| 設計 A／純淨 M2（「根的元素→照繪製順序→可不可互動」寫了好幾份） | `UiRootState::stack`（這一幀排進版面的元素實體，照繪製順序；Bevy `UiStack`，`bevy_ui/src/stack.rs:27-32`），由 layout System 寫；`ComposeUi` 與 `client_main` 的 `HitAt` 讀它。公開 `IsInteractive(type)`，`UiRuntime`、`HitAt`、測試共用。測試的 `Laid()` 照樣從各實體的 `UiComputedNode` 讀（測試要獨立驗寫進去的值）。突變 `ui-compose-unordered` 改寫到 stack、`ui-compose-hidden-drawn` 換成 `ui-layout-stack-kept` |
| 設計 E（UI-10 字面與「只排已生成的列」不一致） | UI-10 的最終文字加「同一棵元素實體樹、同一份 binding」與「新的列下一次生成後才在查詢裡」，宣告第 5 節表與 `ui.zh-Hant.md` 第 5 節；PR-1 合併前核准 |
| 純淨 M4（測試複製 `PreviewBindings`） | 公開 `Ui::PreviewBindings(document)`，測試的副本拿掉（第 3.8 節的工具預覽也會用） |
| 設計 B／純淨 H3（讀值解兩次、型別互轉、`shown` 但 reads 失敗時解參考） | 偏離宣告第 3.6 節，轉主會話；**主會話判 A：在 PR-1 併**（HANDOFF `v8-arch-gyo2-1211-482-merge-resolve-into-layout-a`（gyo2 `84514abae`））。`ResolveUiNodes`、`ReadsWalk`、`SameReads`、兩個方向的型別轉換、header 的前向宣告拿掉；內部的 `ElementReads` 換成 `UiNodeReads`（定義搬到 `UiRuntime.hpp`、拿掉沒人讀的 `failure`、`operator==` 預設）；`Ui::LayoutUiNodes` 多一個可選的 `reads` 輸出（同一個函式，UI-10 不變），layout System 一次寫 `UiComputedNode`、`UiNodeReads`、`stack`。`UiNodeTests` 的夾具加一台相機（讀值改由 layout 寫，`[ui-nodes-list-reads]` 經 layout 驗；期望值不變）。突變 `ui-nodes-row-reads-unresolved`（`find` 在拿掉的 `ReadsWalk`）換成 `ui-layout-reads-unwritten`。宣告第 3.1、3.6 節與 `ui.zh-Hant.md` 第 4.6、6.2 節照改 |
| 純淨 H1（互動與繪製兩套模型）、設計 D、純淨 M5、L4 | PR-1 的過渡狀態（宣告第 6 節）；PR-2 的 B3 互動搬到實體、`UiRuntime` 退場、`DocumentTree` 收回、`UiRootState` 的職責跟著拆。template 內互動元素同 id 一起亮是 `UiRuntime` 既有行為，B3 以實體為身分時一起解 |
| 設計 C／純淨 M3（列數與樣板從文件用 id 反查、`SyncNodes` 每幀全掃、深拷貝） | 留 PR-2：同步改成照變更驅動時一起改（`NodeElementOf` 的副本型別、樣板的取法） |
| 純淨 M1（列容器的形狀三種讀法、列號兩份） | 留 PR-2（B3 碰同一批程式時抽共用存取函式） |
| 設計 nit（查詢要的 Query 多，碰 Kernel 16 參數上限） | 轉主會話登記〈後續小事〉（Kernel 沒有 SystemParam 打包） |
| 命名（`LayoutUiNodes` 同名、`EntityStore`／`Kernel::EntityId` 混用、`FindElement` 同名異義）、L2、L3、L5、L6、L7 | nit；L7 的 slider 常數是 UI-RC4，B4 搬進資料；其餘留 PR-2 收尾時一起看 |

### B2 的驗證與工時

- 本機 macOS arm64（preset `test`）：`ctest -R "^(ui\.|performance_overlay\.|object_fps_pvp\.client)"` 13/13；`client_main.cpp` 單獨編譯通過（無警告）。
- 突變：審查處置後的相關突變全部 killed；**PR-1 合併前的 `ui` 完整重跑 108/108 killed**（`8e425c661`，第 8.4 節）。
- 審查處置後 `find` 對不上的：`ui-compose-unordered`（改寫到 `stack`）、`ui-compose-hidden-drawn`（`stack` 只放排進的元素，換成 `ui-layout-stack-kept`）、`ui-nodes-row-reads-unresolved`（換成 `ui-layout-reads-unwritten`）、`ui-nodes-unrooted-kept`、`ui-layout-skipped-kept`、`ui-layout-stack-kept`（照原意改寫）。
- `9c76a3556` 的 L1（run 48583938861）在 GitHub API 504／503 時跑得很慢，被 `8e425c661` 取代後取消。**L1 三平台綠**（linux-x64、windows-x64、macos-arm64；手動 dispatch，run 48590963118，`8e425c661`；之後只加文件）。
- 合併前核准頁：[ui-node-entities-pr1-merge-approval.zh-Hant.md](../../architecture/target/v2/ui-node-entities-pr1-merge-approval.zh-Hant.md)。
- 工時：B2 約 12 h（含審查處置約 3 h；沒有精確計時），在 22 h 內。PR-1 合計約 18 h，在 38 h 內。

## PR-2 開工

PR-1（B1＋B2）合併（`40893ee2b`）。使用者 2026-12-11「合併 #475 #487 #482」，一起核准 UI-10 的最終文字與 overlay／`HitAt` 讀 layout 結果的偏離（主會話轉交，HANDOFF `v8-arch-gyo2-1211-merge-475-487-482`）。PR-2（B3～B5）從 `origin/gyo2` 開新分支 `claude/gyo2-ui-node-entities-pr2`；動工前核准已涵蓋。PR-1 審查留給 PR-2 的項目照上表帶過來，處置寫在各批。

## B3：互動搬到實體、`UiRuntime` 退場

### 做了什麼（第一步：互動與測試）

- `ui`：`UiRuntime` 類別、`UiInteractionState`、`UiActionEvent`、`DocumentTree`／`WalkCanvas`（文件那一份版面）、`UiRuntime::Impl` 拿掉（第 3.8 節）。`UiRuntime.hpp` 改名 `UiLayout.hpp`（留下的是版面、命中、文字編輯的純函式與型別）。新的自由函式：
  - `InteractUiNodes`：一個根一幀的互動，照 `UiRuntime::Update` 的順序與規則（編輯中的取消／輸入／確定→畫布的 `cancel_action`→指標命中→抓住的滑桿→`focus_order` 前後→滑桿的鍵盤調整→Enter），身分換成元素實體。焦點、抓住的滑桿、按下的元素、上一幀的指標位置在 `UiRootState`；編輯是焦點文字框上的新元件 `UiEditing`。
  - `ComposeUiNodes`：照 `stack` 畫（背景色先畫），按下／焦點／編輯的狀態從實體讀。
  - `FindCanvas`（`world_ui` 的本地版本搬進來共用）。
- `UiAction` 加 `node`（動作來自的元素實體；畫布的 `cancel_action` 沒有）。
- `UiRootState::runtime` 換成 `bool shown`（這一幀畫出、沒有失敗）；加 `focused`、`captured`、`pressed`、`pointer`。
- `world_ui`：
  - `UpdateUi` 改呼叫 `InteractUiNodes`，把編輯寫回焦點欄位的 `UiEditing`（`Inserts`／`Removes`，stage 結束時套用；繪製在 compose stage 讀得到）。`MapUiInput` 改看有沒有 `UiEditing`。
  - `ComposeUi` 改呼叫 `ComposeUiNodes`，畫完 `shown = !failure`。
  - `SyncUiNodes`：每幀第一次（`frameStart`）清 `failure`；換畫布時給 `default_focus`（沒有就 `focus_order` 的第一個）；熱重載（同畫布、文件換了）照 id 接回焦點，正在編輯的欄位若仍是文字框、binding 等於編輯開始時的值就接回編輯（第 3.5 節、UI-4）；不再是根時連互動狀態一起清。只有驗證通過的畫布才記 `spawnedDocument`／`spawnedCanvas`。
- 產品的呼叫處（第 3.8 節的四處）：`ClientWorld.cpp` 兩處、`Screens.cpp` 一處改讀 `shown`；`client_main.cpp` 的 `HitAt` 與文件監看改讀 `spawnedDocument`。
- 測試改驅動方式（第 8.2 節 (a)）：`UiWorldSupport.hpp` 的小 World 關掉預設的輸入對應、由測試每幀寫 `UiInput`，加 `Update`（一幀、回傳這一幀送出的動作）、`Frame`（不跑幀、讀上一幀畫的）、`Focused`／`Captured`／`Editing`（從 `UiRootState` 與實體讀元素 id）、`SetFilter`；建構時先跑一幀無輸入的幀（見下）。`UiTestSupport.hpp` 的 `Runtime()` 拿掉。

### 和宣告不同的地方

1. **命中用這一幀的版面**：第 3.7 節寫「`HitTestUiLayout` 對上一幀的 `UiComputedNode`」。舊的 `UiRuntime::Update` 是先用這一幀的 binding 排版再命中；用上一幀的版面時，binding 在同一幀改變（例：`visible` 由 false 變 true 的那一幀）命中會差一幀，違反停止條件 6（產品看得到的行為不變）。`InteractUiNodes` 開頭用同一幀查詢（`LayoutUiNodes`，UI-10）排一次再命中。
2. **`UiRootState` 多一個 `pointer`**：指標「靜止不搶鍵盤焦點」要記上一幀的位置（舊 runtime 的私有狀態）。
3. **`failure` 在 `SyncUiNodes` 清**：舊程式在 `UpdateUi` 的 `Prepare` 清；現在 `UpdateUi` 在沒有生成畫布時直接跳過，清的位置移到每幀第一個 System。
4. **不再是根之後再當根**：焦點回到 `default_focus`（舊 runtime 留在根上時保留焦點）。產品沒有這樣用；作者端的邊界。
5. **`UiRootState` 沒有拆**（純淨 M5 只部分處理）：`ui_render` 透過 Extract 讀它，拆開要動 `ui_render`（停止條件 4）。

### 第 8.2 節 (a) 的實際結果（逐案）

五點整組相同（同 B2）：每案期望值不變，diff 只動驅動（`runtime.Update(x, b, viewport, text)` → `ui.Update(x, b)`、`runtime.Compose` → `ui.Frame()`／`ui.Compose`）與讀法（`InteractionState().focusedElement` → `Focused()`、`UiActionEvent::sourceElement` → `UiAction::element`、`runtime.has_value()` → `shown`）。要說明的驅動差異：

1. **建構時先跑一幀**：相機的 viewport 在 compose stage 才算出（`Camera::UpdateSet`），第一幀的 `UpdateUi` 沒有 viewport、跳過。舊 world_ui 也一樣要相機才更新，產品行為不變；差別只在測試的起點——舊的 `Runtime()` 是「已初始化並啟用畫布」的狀態，對應的是「畫布已經出現過一幀」。
2. `TextFieldTests`、`TextPlacementTests` 的 `Update` 後讀繪製：舊的是 `Update` 後再 `Compose`（同一幀的狀態），新的 `Frame()` 讀同一幀 `ComposeUi` 畫的，按下的狀態一樣看得到。
3. `WrapBindingTests`「an element hidden takes no hit ...」中段 `runtime.ActivateCanvas("main")`（重新啟用同一張畫布，焦點回 `default_focus`）改成另開一個同文件的 World（同樣的起點）。
4. `UiContractTests`「a binding without a preview ...」的預覽部分搬到 `RuntimeTests`「an editor's preview leaves out ...」（`ui.contract` 只連 `ui`＋`json`；預覽改走小 World、binding 用 `PreviewBindings`，第 3.8 節）。判定與標籤 `[ui-preview-absent-skipped]` 不變。

刪：`RuntimeTests`「UiRuntime API misuse is a Programmer Error」（第 8.2 節 (c)：API 拿掉）。

新測試（`TextFieldTests`）：`[ui-action-node]`（動作的 `node` 的 `UiNode` 就是動作寫的元素；cancel 沒有 `node`）；`[ui-reload-focus]`、`[ui-reload-edit]`、`[ui-reload-edit-binding-changed]`（熱重載接回焦點與編輯；焦點的元素不在了回第一個；binding 改了丟棄編輯）。

順帶：`performance_overlay_mutations.json` 兩條的 `find` 還寫著 PR-1 前的 `!state->runtime`（源碼在 PR-1 已改成 `spawnedDocument == nullptr`），照源碼更新。

### 驗證（第一步）

- 本機 macOS arm64（preset `test`）：全量建置通過（含 PvP client；只有第三方 DXC 函式庫重複連結的 ld 警告）。`ctest -R "^(ui\.|performance_overlay\.|object_fps_pvp\.client)"` 13/13。
- 案數：`RuntimeTests` 18→18（刪 1、加 1）、`TextFieldTests` 10→12，其餘不變；`gyo_ui_tests` 共 74 例全過。

### 第二步：拆檔（純搬移）

- `UiRuntime.cpp`（1458 行，類別已退場）拆成 `UiLayout.cpp`（binding、版面、命中，820 行）、`UiCompose.cpp`（繪製，288 行）、`UiInteract.cpp`（滑桿、文字編輯、互動，421 行）。跨檔共用的 11 個 helper（`PlaceText`、`ResolveBinding`、`RuntimeError`、`MakeFit` 等）從匿名命名空間移到內部 header `UiDetail.hpp` 的 `Ui::Detail`，預設參數移到宣告；函式本體一字不改（用腳本照行號搬）。include 照各檔實際用到的整理。
- 突變：`ui_mutations.json` 裡 `file` 是 `UiRuntime.cpp` 的 47 條，42 條照 `find` 所在的新檔改 `file`；5 條是 B3 改寫互動後 `find` 對不上的，照原意改寫到 `UiInteract.cpp`（`ui-press-caret-end`、`ui-binding-change-kept`、`ui-skipped-still-focused`、`ui-skipped-edit-kept`、`ui-update-ignores-layout`）。另外 B3 改寫 `SyncNodes` 後對不上的 2 條（`ui-nodes-invalid-spawned`、`ui-nodes-canvas-change-ignored`）與 PR-1 改 overlay 時漏掉的 `rs-graph-element-ignored`（gyo2 上就對不上）照原意改寫。這 8 條加上 B3 第一步改過 `find` 的 `rs-missing-colour-kept`：9/9 killed（主 checkout `build/evidence/v8-arch-gyo2-ui-node-entities-pr2/b3-rewritten-*.log`）。
- 驗證：`gyo_ui` 無警告；`gyo_ui_tests` 74/74。

### 第三步：PR-1 審查留給 PR-2 的項目

| 項目 | 處置 |
|---|---|
| 純淨 H1（互動與繪製兩套模型）、設計 D | 解：互動也讀實體（第一步），`UiRuntime` 與文件那一份版面（`DocumentTree`）拿掉。template 內的元素以實體為身分，同 id 的列各自是不同實體 |
| 純淨 M5（`UiRootState` 職責太多） | 部分：互動的狀態是元素實體的 id（焦點、抓住、按下）與欄位上的 `UiEditing`，不再是一個 runtime 物件；`UiRootState` 本身不拆——`ui_render` 經 Extract 讀它，拆要動 `ui_render`（停止條件 4） |
| 純淨 L4（`Tree` 契約隱式、`DocumentTree::Entity` 回假值、visit 參數多） | 前提變了：`DocumentTree` 拿掉後只剩 `NodeTree`，泛型沒有存在的理由——`ElementSizer`、`ElementWalk`、`WalkTree` 直接用 `NodeTree`（`Visit` 照留） |
| 設計 C／純淨 M3（列數與樣板從文件用 id 反查、每幀全掃、深拷貝） | 樣板：清單的 `UiNode` 保留 `itemTemplate`（生成列的配方，不是實例；子元素照舊拿掉，元素實體不帶第二棵樹），`SyncRows` 直接用實體上的樣板，熱重載接回編輯也從實體讀元素；`world_ui` 的 `FindElement` 拿掉。`UiNodeTests` 的 `[ui-nodes-tree]` 一案「清單的 `itemTemplate` 是空的」改成「保留樣板（1 個）」——B1 自己寫的判定，不在第 8.2 節 (a) 的清單裡，但它是改判定（原寫「(b)」標錯，B5 設計審查第 9 點；改判定的檢證在 B5 段）。深拷貝只在生成時發生（每個元素一次），不是每幀。每幀掃 `UiNode` 找清單：照留（一份 UI 的元素數十個；改成變更驅動要 Kernel 的 `Changed` 篩選，現在 `ExclusiveWorld` 沒有，寫進限界） |
| 純淨 M1（列容器的形狀幾種讀法、列號兩份） | 列容器統一成「清單的第一個子實體、帶 `UiListItems`」（`NodeTree::Rows` 原本在子實體裡找，改成和 `SyncRows` 同一個定義）。列號兩份照留：`UiListRow::index` 與 `UiNode::listItem` 在生成時寫一次，列不重編號（第 i 列一直是同一個實體），不會分歧；`listItem` 是產品 `HitAt` 讀的公開欄位（`UiNode` 的註解寫明） |
| 命名：`LayoutUiNodes` 同名 | `world_ui` 的 layout System 改名 `LayoutUi`（同 `UpdateUi`、`ComposeUi`），`ui` 的函式 `Ui::LayoutUiNodes` 不動。`ui.zh-Hant.md` 照改；宣告是當時的計畫，不改 |
| 命名：`EntityStore`／`Kernel::EntityId` 混用、`FindElement` 同名異義 | 已隨第一步消失（`UiLayout.hpp` 只用 `Kernel::EntityId`；`world_ui` 的 `FindElement` 拿掉） |
| 純淨 L2（排程的邊寫兩次） | 每條邊只寫一次，寫在後跑的 System 的 `after`（`SyncUiNodes` → `UpdateUi`、`SyncUiNodesForLayout` → `LayoutUi` → `ComposeUi`）。label struct 是 Kernel 的排序目標，照留 |
| 純淨 L3（手寫相等與「不同才寫」三份） | `UiNodeReads`、`UiEditing` 用 `operator== = default`；`UiComputedNode` 的 `SameComputed` 照留——`Math::Rect` 沒有 `operator==`（core 的 math，不在本卡範圍） |
| 純淨 L5（檔案太大） | `UiRuntime.cpp` 拆三檔（第二步）。`WorldUiModule.cpp` 的七個 System 照留在一檔（約 830 行，互相共用 Query 的別名與 helper） |
| 純淨 L6（測試的重複） | 實體 id 的範圍寫成 `UiWorldSupport.hpp` 的 `TestEntityIds()`，三處共用；`"Main"` 改用 `DefaultSchedules::frame`。三份 Product 的組法照留（各自要的 unit 不同） |
| L7（slider 幾何的字面值） | B4（外觀預設值放資料） |

驗證（第三步）：全量建置無新警告；`ctest -R "^(ui\.|performance_overlay\.|object_fps_pvp\.client)"` 13/13；兩份突變目錄的 `find` 全部對得上（逐條檢查）。

## B4：外觀的預設值放進資料檔（宣告第 3.9 節）

### 做了什麼

- `ui`：公開型別 `UiAppearance`（`engine/ui/UiAppearance.hpp`，沒有預設值）與讀法 `ReadUiAppearance(json, source, base)`——沒有 `base` 是 Engine 那份（每個欄位都要寫），有 `base` 是作者那份（寫了的換掉）。欄位只有一張表（`UiAppearance.cpp` 的 `kFields`：節、鍵、寫到哪、範圍），讀、寫齊的檢查、範圍檢查都從它來，所以加欄位不會漏掉其中一處。錯誤是 `UiFailure`，`source` 是檔、`jsonPointer` 指到欄位。
- `ui`：`UiAppearanceLoader`（資產類型 `ui_appearance`、格式 `json`），用同一個讀法先查一遍，通過才留下文字（`UiAppearanceAsset`）。
- `world_ui`：Engine 那份 `data/ui_appearance.defaults.json` 建置時嵌入（同 overlay 的文件，`AppearanceText.cpp.in`）；`Build` 讀它（讀不成是程式的錯，斷言）。`UiOptions::appearance`（資產 id）、Resource `UiAppearance` 與 `UiAppearanceState`（`ready`、`failure`）、System `LoadUiAppearance`（只在給了作者那份時掛，`UpdateUi` 前）。沒讀好時 `UpdateUi`、`ComposeUi` 跳過每個根。
- 接線：`LayoutUiNodes`、`ResolveUiNodeReads`、`InteractUiNodes`、`ComposeUiNodes` 多收 `const UiAppearance&`；常數 `kCaretWidth`、`kUnderlineThickness`、`kSelectionAlpha`、`kPlaceholderAlpha`（`UiCompose.cpp`）、`kUnwrittenColor`、`kFieldInset`（`UiLayout.cpp`）、`kEllipsis`、`kFullStops`（`UiTextEllipsis.cpp`）與 slider 幾何的字面值（PR-1 審查 L7）拿掉。文字框的內縮在繪製與點擊放游標兩處用同一個值（`FieldTextBounds(pixels, inset)`）。

### 和宣告不同的地方

1. **作者那份經 loader 讀**：宣告只寫「經 `world_asset` 讀」。資產要有型別與 loader，所以 `ui` 加 `UiAppearanceLoader`，產品給 `UiOptions::appearance` 時自己登記（同 `UiDocumentLoader`；本 PR 沒有產品用它，不加產品呼叫者）。錯誤在 loader 裡查出、經 `world_asset` 回來，所以 `UiAppearanceState::failure` 是 `Asset::AssetLoadFailure`（detail：資產 id、路徑、欄位）。`LoadUiAppearance` 再照 Engine 那份為底讀一次，查法相同、不會失敗（斷言）。
2. **沒讀好時也不收輸入**：宣告寫「不畫任何根」。沒畫出的根收到 Enter 會按下看不見的按鈕，所以 `UpdateUi` 也跳過。
3. **重載**：照資產的 revision（`AssetView::Revision`）才再讀；中間作者自己改的 `UiAppearance` 留著（宣告第 5 點「執行中可以改」）。失敗只記第一次（`Error` 沒有相等，同 overlay 的 `TellAssetFailure`）。重載沒有測試（限界）。
4. **滑塊的縱向**：原本是 `track.y − track.height`、高 `track.height × 3`；`thumb_height` 變成資料後寫成「置中在軌道上」`track.y − track.height × ((thumb_height − 1) × 0.5)`（0.5 是宣告列為不搬的置中）。3 時 `(3 − 1) × 0.5` 正好是 1，浮點運算和原來逐位元相同。
5. **`UiAppearanceState` 放在 `world_ui` 的標頭**（`world_ui` 的狀態）；`UiAppearance` 在 `ui`（版面與繪製收它）。

### 第 8.2 節 (a)

不改任何既有判定。Engine 那份的值等於原來的常數，`ui.runtime`、`ui.text_field`、`ui.layout`（含省略號）、`ui.world`、`ui.render`、`ui.lobby`、`ui.nodes`、`performance_overlay.module`、`object_fps_pvp.client.*` 在 B4 前後期望值不變、全過——逐像素相同的證據。白色從 `#FFFFFF` 解出是 1.0（`DecodeSrgb(1)`：`(1 + 0.055) / 1.055` 在 float 是 1）；其餘值經 JSON 的 double 轉 float 後等於原來的 float 字面值（`ui.appearance` 逐欄比）。

### 新測試（`ui.appearance`，`AppearanceTests.cpp`；`ui.layout` 加一案）

- Engine 那份寫齊、值等於搬之前的常數；沒給作者那份時 World 第一幀就用它、照畫；Engine 讀法下缺任一欄位（15 個逐一拿掉）被拒、指到該欄位（`[ui-appearance-engine-*]`）。
- 作者那份只寫一欄只換那一欄（直接讀；經 `world_asset` 載入後 `UiAppearance` 與畫出的文字色）（`[ui-appearance-override*]`、`[ui-appearance-author-world]`）。
- 錯誤：不認得的節、欄位、型別錯（數字、顏色、字串）、超出範圍（負、alpha > 1、矩形的元素）、矩形長度、schema、版本；經 World 時 failure 帶資產 id 與欄位、`ready = false`、不畫、繪製清單是空的；目錄沒有那個 id 也一樣（`[ui-appearance-error*]`、`[ui-appearance-no-fallback]`）。
- 作者那份沒讀好前不畫，讀好後照作者的值畫（`[ui-appearance-pending]`）。
- 執行中改文字色、圖片 tint、placeholder 透明度，下一幀生效（`[ui-appearance-runtime]`）。
- `ui.layout`：外觀的省略號換成「...」時，有 U+2026 的字型也用「...」（`[ui-appearance-ellipsis]`）。

### 突變

- 新增 6 條（宣告第 8.4 節的 B4 清單）：Engine 那份缺欄位仍通過、作者那份整份取代、錯誤時退回 Engine 的值而照畫、未讀好時照畫、`selection_alpha` 沒乘上去、省略號讀成固定的 U+2026。
- 指在已拿掉的常數上、或簽名改了而 `find` 對不上的既有 8 條，照原意改指外觀的讀取處：`ui-text-color-default-black`、`ui-image-tint-default-black`、`ui-placeholder-default-opaque`、`ui-overflow-fallback-dropped`、`ui-overflow-full-stops-first`、`ui-overflow-clip-width`、`ui-press-caret-end`、`ui-skip-ends-walk`。
- 14/14 killed（主 checkout `build/evidence/v8-arch-gyo2-ui-node-entities-pr2/b4-mutations.log`）。兩份目錄的 `find` 全部對得上。

### 驗證與工時

- 本機 macOS arm64（preset `test`）：全量建置通過，無新警告（只有第三方 DXC 的 ld 警告）。`ctest -R "^(ui\.|performance_overlay\.|object_fps_pvp\.client)"` 14/14（多了 `ui.appearance`）。`gyo_ui_tests` 共 80 例。
- 工時：約 7 h（估 12 h）。

## B5：突變、文件、審查與處置

### 審查

- 設計審查：Opus／high（唯讀）。範圍 `40893ee2b..9f6b87ab5`（B3＋B4）。報告在主 checkout `build/evidence/v8-arch-gyo2-ui-node-entities-pr2/b5-design-review.md`。共 15 點，沒有 blocker（medium 4、low-medium 1、low 10）。
- 純淨 Code Review：Fable／high（`pure-code-reviewer`）。prompt 只寫範圍 `40893ee2b..HEAD`（當時是 `9f6b87ab5`）。報告在同一資料夾的 `b5-pure-code-review.md`。共 18 點（high 4、medium 7、low 7），另附 3 個 bug。
- 兩份報告分開比對後一起處置，處置的 commit 是 `ba2b0a980`。

### 處置表

先列純淨 Code Review（以「純淨」標示），再列設計審查（以「設計」標示）。

| 指摘 | 處置 |
|---|---|
| 純淨 H1：`UiRootState` 是 god component | **帶到後續**。`ui_render` 經 Extract 讀它，拆開要動 `ui_render`，會踩停止條件 4（同 PR-1 的 M5）。 |
| 純淨 H2：`ui` 綁在 `Kernel::Query` 上；佈好的元素有三種表示 | **主會話判維持**（2026-12-11）：B 的前提就是 UI 元素是實體，System 直接拿 `Kernel::Query` 是 ECS 原生 Module 的形狀，Bevy 的 `ui_layout_system` 也直接取 `Query`（`bevy_ui/src/layout/mod.rs:350-354`）；PR-1 核准的分層不重開。三種表示是 `UiEvaluatedElement`、`UiComputedNode`、`stack`，分別是查詢的回傳、元件、繪製順序，用途不同，這次不合併。 |
| 純淨 H3：`InteractUiNodes` 是一長段 in/out 程序 | **部分修**：<br>• 指標位置改由一個在作用域結束時寫回的物件記錄，所有出口都會更新（包括失敗）。<br>• 型別分派的 `else` 改成明確的 `HorizontalSlider` 分支。<br>• 「`BeginEdit` 不設 `editField`」那條路之後不再讀 `editField`，沒有影響。<br>改寫成 reducer 帶到後續。 |
| 純淨 H4、設計 15：外觀先驗證、丟掉，再讀一次並用斷言保證；`base` 指標有兩種意思 | **修**：<br>• 改成 `ParseUiAppearance` → `UiAppearancePatch`，再用 `ApplyUiAppearance`（作者那份）或 `CompleteUiAppearance`（Engine 那份）。<br>• loader 直接輸出 patch，不讀兩次，`LoadUiAppearance` 裡的斷言拿掉。<br>• `base` 這個參數不存在了。 |
| 純淨 M1：`SyncNodes` 職責多，用 `Modify` 來讀，每幀全掃，外觀穿過 `RowCount` | **修兩項**：<br>• 改用 `Read`，只在要清 `failure` 時才 `Modify`。<br>• 外觀不再進同步路徑（見設計 7）。<br>每幀全掃已寫在限界。不合法的文件每幀再驗證，帶到後續（PR-1 起的限界「每幀重試」）。 |
| 純淨 M2：`UiNodeReads` 是弱型別的袋子；純淨 M3：型別 switch 有五處 | **帶到後續**。改成 variant 要改公開型別，也要動 P3、I4-ui 會用的介面，兩項一起做。 |
| 純淨 M4：外觀的把關與所有權不一致 | **修兩項**：<br>• `UiAppearance` 改用 `PutIfAbsent`，作者先放的保留，同 `UiInput`、`UiText`。<br>• `ready`／`failure` 在重載失敗時的意思寫明（見設計 2）。<br>整個 World 只有一份外觀：照 UI-RC4。 |
| 純淨 M5：輸入與繪製設在同一個 stage 時沒有順序邊 | **修**：<br>• 同一個 stage 時，`SyncUiNodesForLayout` 排在 `UpdateUi` 之後。<br>• 新測試 `[ui-world-one-stage]`。<br>• 拿掉這條邊的突變是等價的，見「完整重跑」。<br>• 寫測試時發現：同一個 stage 時，開始或結束的編輯晚一幀才畫出來。原因是 `UiEditing` 用 Commands 寫，要到 stage 結束才套用。這是 B3 帶進來的差別，沒有產品用同一個 stage。寫進 `ui.zh-Hant.md` 第 8 節的限界；要在同一幀畫出來，需要 Kernel 在 stage 內有同步點。 |
| 純淨 M6：欄位表的細節 | **修**：<br>• 長度用 `std::to_array` 推導。<br>• 範圍只放在數字與矩形的 target 上。<br>• schema 和版本的訊息由常數組成。<br>• 不是 JSON 時帶上 parser 的 detail。<br>• loader 把 detail 接在回報後面。<br>讀值與寫入是兩個 `visit`（讀成值、寫進欄位），職責不同，照留。 |
| 純淨 M7：讀值放在平行陣列、`drawOrder` 多餘、`UiFrame::skipped` 沒用到 | **帶到後續**。第 8.2 節 (a) 的測試讀 `skipped`，改了就要改測試的讀法。 |
| 純淨 L1：`UiNode::element` 非空的假設不一致 | **帶到後續**（nit）。 |
| 純淨 L2：線性查找 | **不改**。一份 UI 只有數十個元素。 |
| 純淨 L3：`SyncRows` 用 `front()` 前沒確認是列容器 | **修**：先確認有 `UiListItems`。 |
| 純淨 L4：寫死的值 | **不改**。留下的是演算法常數（至少 1 像素、置中的 0.5），設計審查也這樣確認。 |
| 純淨 L5：命名的殘留（RuntimeTests 裡的 `ui_runtime` 名稱等） | **帶到後續**。改名會牽動突變的 `cases` 與標籤，另一批做。 |
| 純淨 L6：`UiLayout.hpp` include 了 `World.hpp` | **不改**。`Kernel::EntityId` 只在 Kernel 的 `detail/Storage.hpp` 定義，要縮 include 得在 Kernel 加公開標頭，會踩停止條件（改 Kernel）。 |
| 純淨 L7：外觀的路徑只有測試在用 | **不改**。它是給作者的機制（UI-11）；產品還沒有要換外觀。 |
| 純淨 bug：失敗時沒記錄指標 | **修**（見 H3）。 |
| 純淨 bug：抓住的滑桿寬度 ≤ 0 時整個根失敗 | **帶到後續**。這是從舊程式搬來的行為。 |
| 純淨 bug：不合法的文件每幀驗證兩次 | **帶到後續**（見 M1）。 |
| 設計 1：還沒讀好時 `LayoutUi` 照樣排版 | **修**：<br>• 沒讀好時不排，元素寫成 `shown = false`，`stack` 為空。<br>• 測試 `[ui-appearance-pending-layout]`，突變 1 條。 |
| 設計 2：重載失敗不會回報 | **修**：<br>• 從 `ReloadFailures()` 找自己的 id，寫進 `failure`，`ready` 保持 true，繼續用舊的外觀（照 Bevy）。<br>• 之後重載成功就清掉。<br>• 測試 `[ui-appearance-reload]`、`[ui-appearance-reload-failure]`，突變 2 條。 |
| 設計 3：`ui-reload-edit-binding-ignored` 可能存活 | **補測試**：新增 `ShowInUpdate` 那一案，由 `Update` 裡的 System 換文件並改 binding，檢查這一幀不畫出編輯區。結果見下面的突變。 |
| 設計 4：第 5 節沒有 UI-8、UI-9 | **修**：補上最終文字，焦點與編輯接回的部分屬 PR-2。 |
| 設計 5：沒讀好時不收輸入，但沒有測試 | **修**：測試 `[ui-appearance-pending-input]`，突變 1 條。 |
| 設計 6：命中用這一幀的版面，偏離 Bevy | **寫進文件**：<br>• `ui.zh-Hant.md` 第 8 節。<br>• 宣告第 10 節的 P4 那一列：由 P4 決定命中用哪一幀，選上一幀時要寫改判定的檢證。 |
| 設計 7：公開簽名多收外觀 | **修**：<br>• `UiNodeReads` 的文字色與圖片 tint 保留「沒寫」，繪製時才套外觀。<br>• `LayoutUiNodes`、`ResolveUiNodeReads`、`SyncNodes`／`RowCount` 不再收外觀，`SyncNodes` 也不再複製外觀。<br>• `UiNodeReads::textColor` 改成 optional，是公開型別的變更；產品與 overlay 沒有讀它。 |
| 設計 8：從 `runtime.has_value()` 換成 `shown`，意思不完全相同 | **寫明**，見下面「`shown` 的意思」，列進合併前核准。 |
| 設計 9：B3 把 `UiNodeTests` 的改動標成 (b) | **修正標示**，補上改判定的檢證（下面）。 |
| 設計 10：文件與程式有四處不一致 | **修**：<br>• `ui.zh-Hant.md` 第 4.1 節（`text_color`、`placeholder_color`、image `tint`）與第 4.4 節（省略號）改成指向外觀。<br>• 第 4.6 節 `UiNode` 改成「從文件複製的一份」。<br>• `performance-overlay.zh-Hant.md` 改讀元素實體。<br>• 批次表〈後續小事〉那一列標成 UI 這一處已做完。 |
| 設計 11：標頭寫「first in UiSet」 | **修**：改成「before UpdateUi」。 |
| 設計 12：B3 的突變還沒 commit | **修**：在 `ba2b0a980` 一起 commit，並跑了完整目錄。 |
| 設計 13：沒有 B3 的工時 | **補上**（見最後）。 |
| 設計 14：字串欄沒有內容檢查 | **修**：<br>• 拒收控制字元，測試加一案，突變 1 條。<br>• 空字串照收，寫進限界。 |

### `shown` 的意思（設計 8）

舊的 `runtime.has_value()` 表示「文件讀好、runtime 建好」，在 PreUpdate 就成立，沒有相機也成立。新的 `shown` 表示「上一幀的 PostUpdate 畫出來了，而且沒有失敗」。產品讀它的地方有三處：

- `ClientWorld.cpp` 的 `ReadControls`：在 PreUpdate 跑，和 `UiSet` 之間沒有排序。
- `ClientWorld.cpp` 的另一處。
- `Screens.cpp`。

和舊的相比，差在兩點：

1. 框出現的那一幀，`uiHasPointer` 晚一幀才變成 true。
2. 沒有相機時，改成 false。

照停止條件 6 判：

- 第 2 點：沒有相機時畫面上本來就沒有框，舊的那個 true 本身就不對。
- 第 1 點：只差框出現的第一幀，PvP client 的三個 ClientTests 都通過（它們都是用迴圈等到 `shown` 為止）。

我的判斷是「同一個性質換了讀法，邊界上差一幀」。這不能只由我判，所以列進合併前核准，請使用者看。

### 改判定的檢證：`UiNodeTests` 的 `[ui-nodes-tree]`（B3 第三步）

1. 守的性質：元素實體不帶第二棵樹。
2. 放鬆的部分：清單的 `UiNode` 保留 `itemTemplate`，也就是 1 個列的配方。原判定是「是空的」。
3. 收緊的部分：沒有。`SyncRows` 改成從實體讀樣板，不再從文件用 id 反查。
4. 放鬆的性質還有沒有被別的判定守住：同一案的 `node->element->children.empty()` 照舊檢查「不帶子元素」。樣板是生成列的配方，不是實例：每一列由 `SyncRows` 生成成實體（`[ui-nodes-list]`），樣板本身不畫、不命中。
5. 根據與證據：`tests/common/ui/UiNodeTests.cpp:237`、`:242`；`git show 40893ee2b:tests/common/ui/UiNodeTests.cpp` 的 `:242`。

### 第 8.2 節 (a)

處置沒有改動任何 (a) 案的期望值。`ctest -R "^(ui\.|performance_overlay\.|object_fps_pvp\.client|world_ui|asset)"` 22/22 通過。

### 新測試

- `ui.appearance`：
  - `[ui-appearance-pending-layout]`、`[ui-appearance-pending-input]`
  - `[ui-appearance-reload]`、`[ui-appearance-reload-failure]`
  - `[ui-appearance-error-json]`
  - 控制字元那一案（`[ui-appearance-error]` 第 10 案）
  - `[ui-world-one-stage]`
- `ui.text_field`：PostUpdate 時熱重載並改 binding（`[ui-reload-edit-binding-changed] not drawn`）。
- 測試用的小 World（`UiWorldSupport.hpp`）新增兩項：
  - 建構時可以把輸入放到繪製的 stage（`oneStage`）。
  - `ShowInUpdate`：由 `Update` 裡的 System 換文件並寫 binding。
- `gyo_ui_tests` 共 82 例。

### 突變

- 新增 7 條（B5）：
  - `ui-appearance-pending-input`、`ui-appearance-pending-layout`
  - `ui-appearance-reload-ignored`、`ui-appearance-reload-failure-silent`
  - `ui-appearance-control-char-taken`、`ui-appearance-json-detail-dropped`
  - `ui-one-stage-update-after-layout`
- 程式改了、`find` 對不上的 7 條，照原意改寫：
  - `ui-skip-ends-walk`
  - `ui-text-color-default-black`、`ui-image-tint-default-black`（改到繪製）
  - `ui-layout-skipped-kept`、`ui-layout-stack-kept`
  - `ui-appearance-engine-missing-passes`、`ui-appearance-author-replaces-whole`（改到 patch 的補齊與套用）
- 處置 commit 時目錄共 125 條，`find` 全部對得上；其他目錄裡 UI 相關的條目也逐條查過。
- 完整重跑後拿掉兩條（`ui-one-stage-update-after-layout`：等價；`ui-appearance-pending-drawn`：併進 `pending-layout`），所以 B5 新增的實際是 6 條。
- 合併前的完整重跑：結果見下面「完整重跑」。

### 完整重跑

第一次跑 125 條，結果 121/125 killed。記錄在主 checkout `build/evidence/v8-arch-gyo2-ui-node-entities-pr2/b5-full-ui-mutations.log`。沒殺死的 4 條，原因與處置如下：

| 突變 | 結果 | 原因 | 處置 |
|---|---|---|---|
| `ui-edit-area-inset` | 建置失敗 | B4 讓 `FieldTextBounds` 多收內縮，這條的 `replace` 沒跟著改 | `replace` 改成傳 `look.inset` |
| `ui-preview-absent-filled` | 存活 | B3 把預覽那一案從 `ui.contract` 搬到 `RuntimeTests`，這條的 `target` 和 `cases` 還指著 `gyo_ui_contract_tests` 的舊名字，所以沒有跑到殺它的測試 | 改到 `gyo_ui_tests`／`ui_runtime: an editor's preview*` |
| `ui-appearance-pending-drawn` | 存活 | 處置設計審查第 1 點後，`LayoutUi` 在沒讀好時不排版，也不設相機，所以 `ComposeUi` 自己的 ready 判斷變成重複的把關，這條是等價突變 | 把關收成一處：<br>• `LayoutUi` 在沒讀好時把相機記成沒有。<br>• 拿掉 `ComposeUi` 的 ready 判斷和 `UiAppearanceState` 參數。<br>• 這條併進 `ui-appearance-pending-layout`，那條的 `expect` 加上 `[ui-appearance-pending]`。 |
| `ui-one-stage-update-after-layout` | 存活 | 等價突變。Kernel 的 Plan 照登記順序排沒有邊的 System（`Plan.hpp:14`），`UpdateUi` 比 `LayoutUi` 先登記，所以拿掉這條邊之後順序也不變 | 從目錄拿掉。邊照留，因為它是寫明的契約，不靠登記順序（Declarations 寫明登記順序不對作者保證）。測試 `[ui-world-one-stage]` 照留 |

另外改了兩條的 `find`：`ui-layout-skipped-kept`、`ui-layout-stack-kept`，因為註解跟著改了。

目錄現在是 123 條。重跑的範圍是 `find` 在 `WorldUiModule.cpp` 上的全部條目，加上前兩條，共 30 條，結果 30/30 killed（`b5-rerun-mutations.log`）。

其餘 93 條的 `find` 都不在這次的改動範圍裡，第一次完整重跑時已經 killed，所以沒有再跑。

驗證：

- 改完把關後重新建置，沒有新警告。
- `ctest -R "^(ui\.|performance_overlay\.|object_fps_pvp\.client|world_ui|asset)"` 22/22。
- **L1 三平台綠**（linux-x64、windows-x64、macos-arm64；手動 dispatch，run 48652384104，`a85e7a59e`；之後只加文件）。

### 工時

- B3：沒有記錄（設計審查第 13 點）。commit 時間不代表工作量，所以不倒推；停止條件 1 只能看 PR-2 的合計。
- B4：約 7 h（估 12 h）。
- B5：約 4 h（估 8 h）。
- 都沒有精確計時。

