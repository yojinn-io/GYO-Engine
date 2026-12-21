<!-- batch: v2-player-bundle -->
# 合併前核准：player bundle 單一出處＋測試台收成 `PlayedMatch`（`v8-arch-gyo2-player-bundle`）

更新：2026-12-14。**狀態：等合併前核准。合併要使用者另外說「合併」。** PR [yojinn-io/GYO-Engine#503](https://github.com/yojinn-io/GYO-Engine/pull/503)（draft，base `gyo2`）。宣告：[player-bundle-declaration.zh-Hant.md](player-bundle-declaration.zh-Hant.md) 修訂 6（動工前核准的對象是修訂 5）。dev_log：[2026_12_13_gyo2_player_bundle.zh-Hant.md](../../../dev_logs/2026_12_13_gyo2_player_bundle.zh-Hant.md)。

純重構，遊戲行為不變：protocol hash 不變（`9b164f167dd51f9c`），核心 PvP 的 `net` 行逐位元組相同，測試名與判定沒改。要你看的是第 2 節的出入、第 3 節「審查提出、我建議不改的」、第 4 節的待開卡清單。

## 1. 做了什麼

- **玩家的 component 只寫一次**（B1、B3）：新標頭 `games/object_fps_pvp/include/object_fps_pvp/world/Player.hpp`。
  - `PlayerBundle`：12 個 component 的型別清單，只在這裡寫。
  - `PlayerStart{body, combat, user, active}`：生成者給的四個值；其餘 8 個是預設值。
  - `PlayerParts(start)`：回傳 `std::tuple<PlayerBundle 的型別…>`，值少一個、順序錯、型別不合都編譯不過。
  - `PutPlayer(world, id, start)`：給測試與腳本在指定 id 放玩家（和 `Carried.hpp` 的 `PutCarried` 同一組）。
  - 正式程式：`PlayerSpawn = K::Spawn<PlayerBundle>`，入場 `SpawnSeated` 與單機 `SpawnLocalPlayer` 都經 `SpawnPlayer`（一行 `std::apply`）。
  - 改前：型別清單一份、值的清單 8 份（2 個生成點＋6 個測試／腳本），其中 2 份已經漏了 component（`CorpseMatch` 少 `Searching`、`Revealed`；核心 PvP 腳本少 `PickupRecord`、`Searching`、`Revealed`）。
- **測試台收成 `PlayedMatch`**（B2、B3）：`CorpseMatch`、`LoneMatch`、`InventoryTests` 的 `ItemMatch`（改名 `InventoryMatch`，和 `ItemTestSupport.hpp` 的 `ItemMatch` 不再同名）改成 `PlayedMatch` 的子類，只留自己的 helper；`PickupMatch::AddBare` 收進 `AddPlayer`；`Combat`、`Rounds`、`Timing` 放進 `PlayedMatch`。
- 批次表〈後續小事〉兩列（I4-search 結構項、I4-death 之後的整理）記上 #503 做了什麼。

## 2. 和宣告的出入

| 處 | 宣告 | 實際 | 理由 |
|---|---|---|---|
| 第 4.1 節 `PlayerBundle` 的推法 | 由 `PlayerParts` 的 tuple 推出 Bundle | 明寫 `K::Bundle<…>`，`PlayerParts` 回傳由它推出的 tuple | 純淨審查第 3 點：反方向時，值寫錯會讓型別清單靜默改變 |
| 第 4.1 節 放玩家的函式 | `InsertPlayer`，放 `WorldTestSupport.hpp` | `PutPlayer`，放 `Player.hpp` | 核心 PvP 腳本不 include 測試台，要用同一個出處；名字和同組的 `PutCarried` 一致（設計審查 S1） |
| 第 4.2 節 `CorpseMatch` 留的 helper | `FallOut`、`Combat` | 只留 `FallOut`（`Combat` 進 `PlayedMatch`） | 設計審查 N1、純淨審查第 5 點：`Combat` 有 5 份同樣的實作 |
| 第 1.2 節 `InventoryTests` 的 `adjust` | 「沒有任何呼叫端傳」 | 有一個（`InventoryTests.cpp:978`，`options.stage = Field()`，I4-death 加的） | 宣告讀錯；改成和 `CorpseMatch` 一樣收 `stage`，等價 |
| 第 7.1 節 digest 會變的 World | 標籤 `lone` | `lone`、`fall`、`land` | 三個都是腳本的 `Lone`（`CorePvpScript.cpp:476`、`:544`、`:555`），同一個原因；遮罩改成三個標籤，其餘行仍要求逐位元組相同 |
| 第 7.4 節 突變範圍 A 的條數 | 196（只算 `CorpseTests` 55） | 150（`CorpseTests` 7） | 當時把 48 條沒寫 `cases` 的 `command` 突變（gateway 的 go test）也算進去，它們不跑這些 fixture；範圍的定義沒變 |
| 第 5 節 Unity 的行號 | `EntityManager.cs:1761`、`:3264` | `CreateArchetype` 在 `:3694`、`CreateEntity(EntityArchetype)` 在 `:3236`（`:1761` 在 `CreateSingleton` 裡） | 設計審查 N6，本機原始碼確認 |
| 第 5 節 Bevy 的對照 | `#[derive(Bundle)]` 的結構 | 實作比較接近 Bevy 的 tuple bundle（`bundle/impls.rs:57-75`）＋「函式回傳 bundle」的寫法 | 設計審查 N6；`PlayerStart` 對應 `..default()` |

沒有超出範圍（宣告第 3.2 節「不碰」：設計審查 (d) 逐項查過）。估時 6 h、停止門檻 9 h，沒有碰到。

## 3. 審查提出、我建議不改的

兩份審查（設計審查 Opus／high；純淨 Code Review **Opus**／high，Fable 全停中、和實作者同模型）都沒有 blocker。改了的見第 2 節與 dev_log〈B3〉。下面幾項我建議不改：

**3.1 測試路徑的 `ActiveItem` 由 `PutCarried` 寫**（純淨審查第 1 點）
- 現況：入場路徑由呼叫者經 `PlayerStart.active` 給；測試與腳本路徑先放 `ActiveItem{}`，再由 `PutCarried` 的最後一行覆寫成計畫的值。
- 審查的建議：`PutCarried` 只放物品，fixture 改成 `PlanCarried` → `PutPlayer({.active = plan.active})` → `PutCarried`。
- 建議照舊：宣告第 3.2 節把「`PutCarried` 寫 `ActiveItem` 初值」列為不碰（#483 Q2＝A：生命週期的重設留在做這件事的地方）。要改的話是推翻那個決定。

**3.2 新玩家的初始值仍有多套寫法**（純淨審查第 2 點）
- 現況：`SpawnSeated`、`SpawnLocalPlayer` 各寫一次 `FreshCombat(stats, 1)`＋`lifeTick`；測試與腳本寫 `combat.hp = maximumHp`。
- 建議照舊：本卡收的是「玩家有哪些 component」（宣告第 4.1 節）；值由生成者給是 `PlayerStart` 的設計。測試的玩家本來就不是入場的玩家（滿血、`Owner{id}`），共用 factory 會把入場的規則帶進測試台。

**3.3 `PlayedMatch` 的建構子是一長串位置參數**（純淨審查第 4 點）
- 要設 `stage` 得寫 `PlayedMatch(ShippedContent(), 0, 0, {}, stage)`。既有結構，不在本卡範圍；列進第 4 節。

**3.4 `AddPlayer(feet, 0.0F, {})` 的可讀性**（純淨審查第 6 點、設計審查 N5）
- 宣告第 4.2 節決定的改法（`AddBare` 收成 `AddPlayer`）。設計審查也不建議改回。

## 4. 待開卡清單（不擋合併）

照批次表〈後續的觸發與開卡〉：觸發條件寫成搜得到的形式。

| 項 | 出處 | 觸發條件 |
|---|---|---|
| I4-search 純淨 Code Review 第 10、13 點：測試的 `Session` 參數過多、`SearchBudget` 的情境分支 | 宣告第 10.3 節 (2)（已登記，gyo2 `db41337d7`） | 下一次動 `tests/object_fps_pvp/world/WorldTestSupport.hpp` 的 `Session` 或 `tests/object_fps_pvp/SearchBudget.cpp` 的批 |
| Kernel 的 Required Components；**加一項**：Kernel 的 `Spawn::New` 與 `World::Insert` 收一整個 bundle 值（Bevy `World::spawn`／`EntityWorldMut::insert` 收同一個 bundle，`world/mod.rs:1243`、`world/entity_access/world_mut.rs:1005`），就不需要遊戲層的 `std::apply` 膠水 | 宣告第 10.3 節 (3)（已登記）；設計審查 N6、純淨審查第 3 點 | 怪物線 M1 開卡時（帶進 brief，由 M1 的宣告判） |
| `PlayedMatch` 的建構子改成 options struct＋designated initializer（`BuildMatch` 的 12 個位置參數同理） | 純淨審查第 4 點 | 下一次動 `tests/object_fps_pvp/world/WorldTestSupport.hpp` 的 `PlayedMatch` 建構子或 `BuildMatch` 的批 |
| `SwitchTests.cpp`、`DryFireTests.cpp` 的 `Combat` 複本刪掉（`PlayedMatch` 已有） | 純淨審查第 5 點（本卡範圍外的兩個檔） | 下一次動 `tests/object_fps_pvp/world/SwitchTests.cpp` 或 `tests/object_fps_pvp/world/DryFireTests.cpp` 的 fixture 的批 |

第 3 節的項目你如果要改，也照這個表加一列。

## 驗證

細節見 dev_log 的 B0～B3。證據在主 checkout `build/evidence/v8-arch-gyo2-player-bundle/`。

- **本機**（Intel macOS，preset `test`）：建置 exit 0，本卡碰的檔沒有警告；`ctest -R "^object_fps_pvp\." -L cpu` 11／11（`b3-ctest.log`）。
  - B2 那次 `object_fps_pvp.client.4` 失敗一次：`[pvp-depart-shot-plays]`，〈後續小事〉已登記的偶發。B2 沒有重新連結 client 測試的 binary；同一個 binary 單獨跑 5 次 4 過 1 敗。主會話已據此開卡追查。
- **核心 PvP**（`compare.py`，B0 對 B3）：`--report --check` 的 protocol hash 不變；`net` 1852 行逐位元組相同；改變的只有腳本 `Lone` 建的 World 的 digest（玩家多了 `PickupRecord`、`Searching`、`Revealed`），遮掉後一般輸出與 `--report --check` 都逐位元組相同。
- **突變範圍 A**（Linux 主機，`docker --context gyo-linux`，`container_run.py`，`02757ee7a`）：150／150 killed，survived 0，VALID（`player-bundle/summary.txt`）。seed 4 CPU／8 GiB，3 段各 2 CPU／4 GiB，g++-14；每條約 85 s。跑完已 `clean`，主機上沒有留下本卡的容器或 volume。
  - 跑的是 B2 的 head。B3 之後的改動是型別清單改成明寫（型別與順序相同）、改名、helper 移到父類、補 `.active = {}`，測試的邏輯與判定沒動，所以沒有重跑。
- **L1**：
  - run 49119903940（`e946dcad0`）：windows-x64、macos-arm64 success；linux-x64 failure。測試全過，失敗在警告閘：GCC 14 的 `-Wmissing-field-initializers` 2 條，是兩處測試的 `PlayerStart` 初始化沒寫 `.active`。`c5c8617dc` 補上 `.active = {}`（值與預設相同）。
  - run 49129404831（`c5c8617dc`）：linux-x64／windows-x64／macos-arm64 都 success，CI gate success。之後的 `833a51a6c` 只改 docs。
- **審查報告**：`design-review.md`（Opus 5.5／high）、`pure-code-review.md`（Opus 5.5／high）。
