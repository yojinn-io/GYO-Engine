<!-- batch: 2026_12_10_gyo2_focus_card -->
# 2026-12-10 互動提示與物品資訊的資料化（焦點卡）（`v8-arch-gyo2-focus-card`）

Owner：任務卡「焦點卡」（主會話開，研究 #471 第 6 節的卡 1）。分支 `claude/gyo2-focus-card-560506`（開向 `gyo2`，PR #473）。作者 Opus 5.5／high。宣告：[focus-card-declaration.zh-Hant.md](../architecture/target/v2/focus-card-declaration.zh-Hant.md)。

## 前提

1. 動工前核准：使用者 side chat 2026-12-10「核准 #473 動工」（HANDOFF `v8-arch-gyo2-1210-approve-473-start`）；主會話同日通知「卡 1 可以動工了」。
2. E2 #469 已合併（`9093e8aec`）；#450 的重構卡（#483）不等（HANDOFF `v8-arch-gyo2-1210-card1-before-refactor`）。動工時 merge `origin/gyo2`（`167c1d5c0`），不 rebase。
3. 算力：Mac（Intel，`test` preset）；L1 三平台由 CI 跑。

## 做了什麼（F1～F7）

- **F1 `item.json` 版本 4 與兩個型別**（`sim/ItemDefinition`）：`name`（必填）、`description`（選填）是 `{line, text}`（line 1～64 bytes，name 的 text 1～128、description 的 text 1～1024）；`ground` 只剩 `size`；顏色移到 `look.color`。`ParseItem` 讀規則與文字成 `ItemDefinition`；`ParseItemLook` 讀 `{id, color}` 成 `ItemLook`（沒有 `look` 或沒有 `color` 時中灰），只有 Client 的 `LoadPresentation` 讀。版本 2、3 不再讀。同一個 line 在別處有別的 text 時 `LineWithTwoTexts` 找出來，`LoadGameContent` 拒絕載入。
- **F2 每種物品一個 hash**（`world/ContentHash`、`world/Rules`）：`ItemDigest`（tag `gyo.object_fps_pvp.item/1`）＝`HashValue(ItemDefinition)`，新增 name 與 description（先一個有無的 byte）。`RulesDigest` 的物品部分＝件數＋每種的 `ItemDigest`，照物品表的順序（Q1 A）；tag 升 `rules/12`。
- **F3 `ui/lines.json`**（`present/UiLines`）：遊戲知道的 10 個 line 與各自的佔位符是固定表。未知 line、重複、未知佔位符、不成對的括號都拒絕；缺的 line 不顯示並記 `leftOut` 一行。`Say` 填佔位符（漏給佔位符是程式的錯，用 assert）；`ItemLabel` 用 `item.count`／`item.rounds` 組字，沒有那個 line 時只顯示名字；`ItemName` 找名字，表裡沒有那個 id 時顯示 id。
- **F4 焦點卡**：`InteractionPrompt` 換成 `FocusCard{target, action, info≤2}`，各種類的 System 只在焦點是自己的種類時寫（`WriteCard`），`ApplyDoors` 在換目標時整張清掉。按鍵與標籤成對的 `NamedKey`（`kInteractKey{E, "E"}`，和 `kCutsceneSkipKey` 共用型別）。`ShowHud` 已有 16 個參數（Kernel 的上限），所以畫卡另開 `ShowFocusCard`（排在 `ShowHud` 與各提示 System 之後），`ShowHud` 只決定能不能顯示（`ClientHud::cardShows`：有自己的角色且沒有狀態字）。HUD 三個 sprite（動作、資訊 1、資訊 2），位置寫 Transform 與 GlobalTransform；資訊行傳 `max_width_pixels` 給 `TextPicture` 換行。版面讀 `ui/focus_card.json`，檔不在時卡不顯示並記 `leftOut`。
- **F5 倉庫頁**：列與移動結果顯示名字（`ItemText` 留一層薄包裝，呼叫 `present::ItemName` 與 `ItemLabel`，宣告寫「搬到 present/UiLines」，組字本體已在那裡）。商人購買結果也改顯示名字。拒絕訊息照舊用 id（`refusal.*` 是 I4-ui 的）。
- **F6 內容**：五個 `item.json` 升版 4（名字照提案：ネイラー、釘、パッチウッド AK、ライフル弾、バックパック；line `item.<id>.name`）；新增 `ui/lines.json`、`ui/focus_card.json`，登記到 `asset_catalog.json` 與 `LICENSES/SOURCES.zh-Hant.md`。
- **F7 快照**：`GroundItemSnapshot` 不再帶顏色，改帶物品 id 與顯示名；Frame World 照 id 從 `itemLooks` 找顏色。Match 不再載入顏色。

## 實作時的判斷

- Frame World 的介面文字是 `InterfaceLines` Resource，建畫面時從 presentation 複製；各提示 System 讀它與 `kInteractKey`。
- 佔位符表原本用 `std::initializer_list` 當 static 陣列的成員，底層陣列的壽命有疑慮，改成 `std::vector<std::string_view>`。
- 改判定的檢證（`RuleLayerTests.cpp`「the colour is not a rule」）：守的性質「顏色不進 digest」；緩的面：這條判定拿掉（`ItemDefinition` 已沒有顏色可改）；緊的面：新的 `[pvp-item-look-apart]` 確認只差 `look` 的兩份檔讀出相同的 `ItemDefinition`，digest 只從 `ItemDefinition` 算，所以相等；性質改由型別保證。

## 審查之後

設計審查（Opus 5.5／high）與純淨 Code Review（Fable 5.2／high，範圍 `167c1d5c0..4f2596fcd`）都沒有 blocker 與確定的 bug；處理表在宣告第 10 節。改了的：缺動作行時焦點卡整張不寫；`lines.json`／`focus_card.json` 不在時的 Client 測試；`ShowFocusCard` 先取 sprite 再動快取；`GivenText` 走 `ItemLabel`；兩個物品讀法都拒絕根層級的未知成員；`UiLine::Count`、`constexpr` 行表與 `static_assert`、`Say` 確認給的佔位符；`kCardLines` 與長度的 `static_assert`；`data::Positive`；`ItemDigest` 的 tag 具名。名字進 digest、兩個型別、`FocusCard` 帶目標、每種物品一個 hash 是使用者的決定或第 9 節核准的條目，不改。後續候選：`ItemLine` 與 `MerchantLine` 合成一個型別；焦點卡的註冊與 `WriteCard` 搬成自己的單元。

## 驗證（Mac Intel，`test` preset）

- 建置：object_fps_pvp 的 logic、world、client 測試，本專案的編譯警告 0。
- logic 127 案、world 287 案（2 skipped，原本就有）、client 212 案全過（審查後的 head）。
- 新測試：`FocusCardTests.cpp`（lines 與焦點卡設定的讀檔、組字、`ItemLabel`、`ItemName`）；`InventoryRulesTests` 的 v4 讀檔、`ParseItemLook`、`LineWithTwoTexts`；`InventoryTests` 的載入拒絕；`RuleLayerTests` 的 name／description／`ItemDigest`／表順序；`ClientTests` 的撿起焦點卡（動作、資訊、HUD 兩張圖、換目標清掉）、地上物品顏色來自 look、presentation 讀三樣、倉庫頁與商人結果顯示名字。
- 突變（D184）：46 個（新增 29、find 失效改寫 11、判定改指向新測試 1、find 落在改動行 1、殺它的測試被改 4）46/46 killed。審查後的修正再跑 8 個（find 改寫 2、新增 2、殺它的測試被改或程式在改動範圍 4）8/8 killed。
- L1：run 48574273563（手動 dispatch，head `a16765727`）：`L1 / linux-x64`、`L1 / windows-x64`、`L1 / macos-arm64` 都 success，CI gate success。macOS 第一次在「OS layer with file watching off」下載 SDL tarball 失敗（GitHub 同時段 API 502／503），只重跑失敗的 job 後 success。之前的 run 48564331793 在 Windows 的警告比對失敗（`RuleLayerTests.cpp:253` C4456，變數遮蔽），`a16765727` 修掉。
- 合併前完整重跑（D184 範圍 A，2026-12-11）：Linux 主機（`docker --context gyo-linux`，`container_run.py plan --scope changed-files`），head `0dd604509`、base `640120209`，6 段，collect 判 VALID，**477/477 killed**（survived、wrong_failure、stale 都是 0），不必 classify。範圍原本是 478 條，排除 `pvp-character-not-shown`：它的 `client:*` 基準在 gyo2 上就超過 300 秒，#475、#476 也照同樣理由排除。

## 跟上 gyo2（2026-12-11）

merge `origin/gyo2`（`802cba616`，含 I4-search #475、I4-death #476 等）。衝突四處：
- `Rules.cpp` 的 digest 標籤：gyo2 是 `rules/13`（I4-search、I4-death 各加一），本卡後合，再加一成 `rules/14`。
- `GroundView.cpp` 的 `PromptPickups`：I4-search 寫死「[E] 調べる 名字」。照宣告第 3.8 節「I4-search 先合，本卡把它寫死的提示改成 line」，加 `prompt.search`「[{key}] 調べる」（`ui/lines.json`、`UiLine::Search`），名字照地上物品放資訊行。`prompt.searching` 不加：翻找還不認屍體（I4-death 修訂 9），由屍體那一批加。
- `mutations.json`：照 id 三方合併，沒有兩邊都改的突變；合併後每條的 `find` 都只命中一次。
- `SOURCES.zh-Hant.md`：兩邊各加的檔名併成一行。

I4-search 的測試「a pack on the ground」改看 `FocusCard`（動作行「[E] 調べる」、資訊行「バックパック」）。
驗證（Mac Intel，`test` preset）：logic 129、world 313（1 skipped）、client 215 全過。突變（D184，只跑解衝突碰到的）：新增 `fc-search-prompt-not-chosen`，加上 `find` 落在解衝突那段的 `fc-pickup-no-info`、`fc-pickup-info-without-action`，3/3 killed。其他突變的 `find` 都不在解衝突改過的行。
L1：run 48739614988（手動 dispatch，head `40acc24b0`）三平台與 CI gate 都 success。

## 本機紀錄

主 checkout 的 `build/evidence/v8-arch-gyo2-focus-card/`：`tests-world-client.log`、`tests-round2.log`、`mut.log`、`mut2.log`。跟上 gyo2 之後：`tests-merge-{logic,world,client}.log`、`mut-merge.log`。合併前完整重跑在 `build/evidence/focus-card-a/`：`plan.json`、`run.json`、`summary.json`、`summary.txt`、各段的 log。
