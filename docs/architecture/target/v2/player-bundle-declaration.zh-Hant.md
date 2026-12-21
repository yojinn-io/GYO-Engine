<!-- batch: v2-player-bundle -->
# player bundle 單一出處＋`CorpseMatch` 改用 `PlayedMatch`——事前宣告（`v8-arch-gyo2-player-bundle`）

任務卡 2026-12-12（主會話開；決定 HANDOFF `v8-arch-gyo2-1212-open-four-followup-cards`，使用者原話「又是收卡了才發現有後續，4張卡開了」，提案卡 task_55251031）。範圍＝背包線 I4 純淨 Code Review 留下、#483 B0 判「另開一張卡」的兩件：

- (1) player bundle 的單一出處：I4-search #475 純淨 Code Review 第 3 點（「玩家的 component 由兩個生成點與四個測試 fixture 各自手抄」，[I4-search dev_log](../../../dev_logs/2026_12_10_gyo2_inventory_i4_search.zh-Hant.md) 第 108 行）；批次表〈後續小事〉「I4-search 純淨 Code Review 的結構項」。
- (2) `CorpseMatch` 改用 `PlayedMatch`：I4-death #476 宣告修訂 8 (7) 沒採用、記為之後的整理（[I4-death 核准頁](inventory-i4-death-merge-approval.zh-Hant.md)第 5 節）；〈後續小事〉「I4-death #476 之後的整理」。

本份只寫範圍、改法、怎麼證明行為不變、先後、分批與停止條件。作者 Opus 5.5／high。

**狀態：動工前已核准（修訂 5，使用者 2026-12-12「核准 #503 動工」；HANDOFF `v8-arch-gyo2-1212-approve-503-start`，gyo2 `3e94add6c`）。實作等 #483 合併、主會話通知後才開始。**

修訂 0（2026-12-12）：初稿。讀的現況：gyo2 `ce40457c0`；並行卡 #483 `claude/gyo2-item-funnel-refactor-28935b`（head `2abe9bfa0`，B4 已推）、I4-ui #474 `claude/gyo2-inventory-i4-ui-c8c61e`（只有宣告，head `62441a213`），都只讀不改。翻找認屍體卡（local_94cf412c）的分支還沒推，第 2 節它那一欄是推定。

修訂 1（2026-12-12）：照主會話追加的 brief（gyo2 `9aacfaa95`，批次表〈後續的觸發與開卡〉）把第 10.3 節改成「待開卡清單」，每項寫 PR 號碼、批次代號或檔名形式的觸發條件；內容不變，Q1 選 B 時的殘留也列進去。

修訂 2（2026-12-12）：第 10.3 節兩項的觸發條件照主會話登記的寫法（gyo2 `db41337d7`）；dev_log 行號更正為第 111 行。

修訂 3（2026-12-12）：第 10.3 節 (2) 的觸發條件改回檔名寫法，和〈後續小事〉（gyo2 `b91ce04eb`）一致。

修訂 4（2026-12-12）：使用者定 Q1＝A（HANDOFF `v8-arch-gyo2-1212-503-q1-a`，gyo2 `acfbbc41e`；原話「A，下一件」）。範圍、分批、估時、停止門檻、突變範圍改成選 A 的版本；第 10.3 節刪掉只在選 B 時成立的那一列。Q2 仍在等使用者。

修訂 5（2026-12-12）：使用者定 Q2＝A（HANDOFF `v8-arch-gyo2-1212-503-q2-a`，gyo2 `8213e114c`）：順序 #483 → #503 → 翻找認屍體；I4-ui 不排先後。第 10.1 節已無待定題，剩動工前核准。

修訂 6（2026-12-12）：記錄動工前核准（對象＝修訂 5，head `1e28565a7`）；只改狀態行，內容不變。

---

## 0. 結論先講

- 純重構，下段：只動遊戲層 `object_fps_pvp` 的兩個生成點與測試 fixture，不碰 Engine、wire、codec、規則資料。
- (1) 玩家的 12 個 component 只寫一次（新標頭 `world/Player.hpp`），兩個生成點與全部測試 fixture 都從它拿；做法照 Bevy 的 `#[derive(Bundle)]` 結構，放在遊戲層，Kernel 不改。
- (2) `CorpseMatch` 改成 `PlayedMatch` 的子類（照 `SwitchMatch`、`PickupMatch` 的先例），只留它自己的 `FallOut`、`Combat`。
- 同類的 `LoneMatch`、`InventoryTests` 的 `ItemMatch` 也一起改用 `PlayedMatch`（Q1＝A，使用者 2026-12-12 定）；它和 `ItemTestSupport.hpp` 的 `ItemMatch` 同名不同物的情形一併消掉（`ItemTestSupport.hpp` 那個不動，第 3.2 節）。
- 和翻找認屍體卡的先後：本卡先（Q2＝A，使用者 2026-12-12 定），順序 #483 → #503 → 翻找認屍體；I4-ui 不排先後。
- 估時 6 h，停止門檻 9 h。

---

## 1. 現況（gyo2 `ce40457c0`，路徑以 `games/object_fps_pvp/`、`tests/object_fps_pvp/` 起算）

### 1.1 玩家的 component：2 個生成點＋7 個測試的組法

生成點（正式程式）用的型別清單是 `PlayerSpawn`（`src/world/PvpWorld.cpp:907-908`）：`PlayerBody, PlayerCombat, ShotRecord, HitRecord, PickupRecord, Owner, PlayerInput, PlayerMotion, ActiveItem, WeaponTiming, Searching, Revealed`（12 個）。值在兩處各自寫一次：

| # | 位置 | 組法 | 缺的（和 `PlayerSpawn` 比） |
|---|---|---|---|
| P1 | `src/world/PvpWorld.cpp:1168-1169` `SpawnSeated` | `spawn.New(body, combat, ShotRecord{}, …, Searching{}, Revealed{})` | — |
| P2 | `src/world/PvpWorld.cpp:1636-1637` `SpawnLocalPlayer` | 同上，逐字重複 | — |
| T1 | `world/WorldTestSupport.hpp:878-895` `PlayedMatch::AddPlayer` | 逐個 `World().Insert` | `ActiveItem`（由 `Equip`→`PutCarried` 補，`src/world/Carried.cpp:155`） |
| T2 | `world/WorldTests.cpp:45-62` `LoneMatch::AddPlayer` | 同上 | `ActiveItem`（同上） |
| T3 | `world/InventoryTests.cpp:41-58` `ItemMatch::AddPlayer`（匿名 namespace） | 同上 | `ActiveItem`（同上） |
| T4 | `world/PickupTests.cpp:86-106` `PickupMatch::AddBare` | 同上，自己加 `ActiveItem{}`、空清單不 `Equip` | — |
| T5 | `world/CorpseTests.cpp:36-56` `CorpseMatch::AddPlayer` | 同上，自己加 `ActiveItem{}`、空清單不 `Equip` | **`Searching`、`Revealed`** |
| T6 | `script/CorePvpScript.cpp:440-461` `Lone::Add` | 同上，`PutCarried` 補 `ActiveItem` | **`PickupRecord`、`Searching`、`Revealed`** |

純淨 Code Review 說的「四個 fixture」是 I4-search 當時的 T1～T4；T5 是 I4-death 後加的，T6 從 I4-move 起就沒跟上（`MoveItems` 的查詢要 `PickupRecord`、`Searching`、`Revealed`，`src/world/GroundItems.cpp:271`，所以 T5、T6 的玩家現在撿不了、翻不了）。這就是手抄的代價：每加一個玩家 component，要記得改 8 處，已經漏了兩處。

差別只在四個值：`PlayerBody`（位置、朝向）、`PlayerCombat`（正式：`FreshCombat`＋`lifeTick`；測試：預設值＋滿血）、`Owner`（正式：user；測試：`Owner{id}`）、`ActiveItem`（正式：計畫的第一把武器；測試：`{}` 或交給 `PutCarried`）。其餘 8 個都是預設值。

### 1.2 `CorpseMatch` 和 `PlayedMatch`

`CorpseMatch`（`world/CorpseTests.cpp:25-66`）的建法、時鐘、id 起點、`Run`、`Steer` 和 `PlayedMatch`（`world/WorldTestSupport.hpp:856-918`）逐行相同。不同處：

- 場地用 `adjust`（`WorldOptions` 的回呼）指定，唯一用法是 `options.stage = Field()`（`CorpseTests.cpp:202`）；`PlayedMatch` 已有 `stage` 參數（index）。`teamRules`、`arena` 都是 0，和 `PlayedMatch(ShippedContent(), 0)` 相同。
- `AddPlayer` 的清單為空時不 `Equip`；`PlayedMatch` 一律 `Equip`。空清單時 `PlanCarried` 給 `ActiveItem::Holding(FirstWeaponSlot(…, {}))`＝`Holding(0)`＝`ActiveItem{}`（`src/world/Carried.cpp:21-27`、`:130-141`），`PutCarried` 只 `Insert` 它（`:144-156`），結果相同。
- 自己的兩個 helper：`FallOut`、`Combat`。

同一類的複本還有兩個（不在原本的兩件裡，Q1）：`LoneMatch`（`WorldTests.cpp:29-…`，23 處使用）、`InventoryTests.cpp` 匿名 namespace 的 `ItemMatch`（`:28-…`，第二個參數 `adjust` 沒有任何呼叫端傳）。後者和 `ItemTestSupport.hpp:35` 的 `ItemMatch : PlayedMatch` 同名不同物。核心 PvP 腳本的 `Lone` 用 `MatchWorld` 直接建（腳本自己的場地與規則），不是 `PlayedMatch` 的複本，不改建法。

---

## 2. 並行卡碰到同一處的地方（只讀，不改它們）

| 檔 | 本卡 | #483（等它合併） | 翻找認屍體（local_94cf412c，推定） | I4-ui #474（宣告） |
|---|---|---|---|---|
| `src/world/PvpWorld.cpp` | `PlayerSpawn`（907）、P1、P2 | `SwitchWeapons`（576-）、`BuildWorld` 登記 `WeaponTaken`（2365 附近） | `ShowPlayers` 等屍體相關（未確認） | `Revealed` 的送法（1546 附近，第 5 步） |
| `world/CorpseTests.cpp` | `CorpseMatch` | — | 很可能加屍體翻找的案例（用 `CorpseMatch` 或 `PlayedMatch`） | — |
| `world/WorldTestSupport.hpp` | `PlayedMatch::AddPlayer` | 不改 | 可能 | 未列 |
| `world/PickupTests.cpp` | `AddBare` | **加了用 `AddBare` 的新案例**（B3、B4） | — | — |
| `include/.../world/Search.hpp` | 只 include（`Searching`、`Revealed` 的定義） | B5 之後 `Revealed` 改具名 struct（型別名不變） | 可能 | 可能 |
| `docs/mutations.json` | 不預期改（第 7.4 節） | 大量 | 加條目 | 加條目 |

- #483：衝突只在 `PickupTests.cpp` 的 `AddBare` 呼叫端，fetch＋merge 時照它的新案例一起換。`Revealed` 改具名 struct 只改內部的 pair，`Revealed{}` 的寫法不變。
- 翻找認屍體：它的玩家要能翻（要有 `Searching`、`Revealed`），現在的 `CorpseMatch` 沒有。本卡先合併，它就直接用 `PlayedMatch`；它先合併，它得在 `CorpseMatch` 補兩個 component（就是本卡要消掉的手抄），本卡再改回來。所以本卡先（Q2＝A，已定）。
- I4-ui：`PvpWorld.cpp` 不同段，沒有先後需要。

---

## 3. 範圍

### 3.1 做

- (1) 新標頭 `include/object_fps_pvp/world/Player.hpp`：玩家的 component 只寫一次（第 4.1 節）。`PlayerSpawn` 由它推出；P1、P2、T1～T6 都從它拿。
- (2) `CorpseMatch` 改成 `PlayedMatch` 的子類（第 4.2 節）。
- `PickupMatch::AddBare` 改成呼叫 `AddPlayer`（第 4.2 節）。
- `LoneMatch`、`InventoryTests` 的 `ItemMatch` 也改用 `PlayedMatch`（Q1＝A）。
- dev_log、批次表〈後續小事〉兩列的狀態。

### 3.2 不碰

- Engine 與 Kernel（`K::Bundle<C...>`、`Spawn`、`World::Insert` 都照現在）。
- `RespawnPlayers` 的重設（#483 Q2＝A：生命週期的重設留在做這件事的 System）；`PutCarried` 寫 `ActiveItem` 初值。
- wire、codec、component 的登記順序、規則資料、`Rules.cpp` 的 digest 標籤。
- `ClientWorld.cpp`、Client 畫面交換、`PoseCharacters`（第 8 節）。
- 測試的判定（`CHECK`／`REQUIRE`）與測試名；`ItemTestSupport.hpp` 的 `ItemMatch::Carrying`（它把 `ActiveItem` 改回 `{}` 是那組測試自己的前提）。
- 核心 PvP 腳本 `Lone` 的建法（只換 `Add` 裡的組法）。

---

## 4. 改法

### 4.1 玩家的 component 只寫一次（(1)）

```cpp
// include/object_fps_pvp/world/Player.hpp（形狀；名字與細節實作時照同組 API 定）
// What every player has from the start: where it stands, its life, who controls it and what it holds in hand; the
// rest starts empty.
struct PlayerStart final {
    PlayerBody body;
    PlayerCombat combat;
    std::uint64_t user = 0;
    ActiveItem active;
};
// The components of a player, in one place: the values (PlayerParts) and their types (PlayerBundle) come from it.
[[nodiscard]] auto PlayerParts(const PlayerStart& start);   // std::tuple<PlayerBody, …, Revealed>
using PlayerBundle = /* PlayerParts 的 tuple 型別換成 K::Bundle<…> */;
```

- 正式：`PlayerSpawn = K::Spawn<PlayerBundle>`；P1、P2 用 `std::apply(spawn.New, PlayerParts(start))` 的形式（一行膠水）。
- 測試：`WorldTestSupport.hpp` 加一個 `InsertPlayer(K::World&, K::EntityId, const PlayerStart&)`，把 `PlayerParts` 逐個 `Insert`；T1～T6 都改呼叫它，各自只給 body、combat、user、active。
- 順序照 `PlayerSpawn` 現在的順序（生成紀錄的順序不影響登記與 wire，但不必冒這個險）。

### 4.2 fixture 收成 `PlayedMatch`（(2)）

- `struct CorpseMatch : PlayedMatch`：建構子 `CorpseMatch(std::size_t stage = 0) : PlayedMatch(ShippedContent(), 0, 0, {}, stage)`；`CorpseTests.cpp:202` 改傳 `Field()`。留 `FallOut`、`Combat`，其餘刪除。`AddPlayer` 用 `PlayedMatch` 的（空清單也 `Equip`，等價見第 1.2 節）。
- `PickupMatch::AddBare(feet, list)` 改成 `AddPlayer(feet, 0.0F, list)`（等價同上）。
- `LoneMatch`（Q1＝A）改成 `PlayedMatch(content, 0)` 的別名或薄子類；`InventoryTests` 的 `ItemMatch` 同樣處理，並改一個和 `ItemTestSupport.hpp` 不撞的名字（或直接用 `PlayedMatch`）。

---

## 5. 別家對照（路徑相對 `~/Code/GitHome`）

| 家 | 做法 | 位置 |
|---|---|---|
| Bevy（主參考） | `#[derive(Bundle)]` 的結構＝一組 component 的值；`commands.spawn(bundle)` 與 `World::spawn(bundle)` 都收同一個值，系統與測試用同一個出處 | `bevy/crates/bevy_ecs/src/bundle/mod.rs:60-120`（說明）、`:202`（trait）；`bevy/crates/bevy_ecs/src/world/mod.rs:1243` |
| Bevy（新的寫法） | Required Components：`#[require(B, C)]` 在插入 A 時自動補上 B、C 的預設值 | `bevy/crates/bevy_ecs/src/component/mod.rs:101-135` |
| flecs | prefab：一個模板實體，實例 `IsA` 繼承、可逐個覆寫 | `flecs/docs/PrefabsManual.md:1-30`；`flecs/examples/cpp/prefabs/basics/src/main.cpp` |
| Unity Entities | `EntityArchetype`：只有型別集合，值另外設 | `com.unity.entities/Unity.Entities/EntityManager.cs:1761`、`:3264` |

- 本卡照 Bevy 的 bundle 結構：「一個玩家由哪些 component、哪些初值組成」是遊戲的知識，放遊戲層。GYO2 的 Kernel 已有型別側的 `K::Bundle<C...>`（`engine/ecs/kernel/include/engine/kernel/Params.hpp:223`、`:656`），值側由遊戲給；和 Bevy 的差別是 Kernel 的 `Spawn::New` 收參數包、不收結構，所以要一行 `std::apply` 膠水（P1、P2、`InsertPlayer` 三處）。
- 沒採用 Required Components：要改 Kernel（上段，Engine 機制），現在只有「玩家」一種實體需要，膠水只有三行。怪物線 M1 會出現第二種「角色」實體；那時若兩種實體共用一組必備 component，再看要不要在 Kernel 做（第 10.3 節轉主會話）。
- 沒採用 flecs prefab：GYO2 沒有 `IsA` 繼承，且玩家的值每個都不同（位置、owner），模板只省預設值。

---

## 6. 前提表

| 前提 | 誰定的 | 掛在它上面的決定 |
|---|---|---|
| 純重構、遊戲行為不變、wire 與 protocol hash 不變 | 主會話 brief（2026-12-12） | 第 7 節的證據、第 9.2 節停止條件 |
| 生成與重生時設 `ActiveItem` 初值的地方不動 | 使用者 2026-12-10（#483 Q2＝A，`v8-arch-gyo2-1210-approve-483-start`） | 第 3.2 節：`PlayerStart::active` 由生成的一方給，不移到 `SwitchWeapons` |
| ECS 機制以 Bevy 為主參考 | 使用者 2026-11-23（`v8-arch-gyo2-hierarchy-bevy-and-primary-reference`） | 第 5 節 |
| 測試台用 `PlayedMatch`，特化用子類 | 先例：`SwitchMatch`（2026-12-01 純粹審查 T1）、`PickupMatch`、`ItemTestSupport` 的 `ItemMatch` | 第 4.2 節 |
| 實作等 #483 合併 | 主會話 brief | 第 9 節 B0 |

---

## 7. 行為不變的證據

### 7.1 核心 PvP 改前改後（照 #483 的做法）

`gyo_object_fps_pvp_core_script`（`test` preset，本機 Intel Mac），輸出放主 checkout `build/evidence/v8-arch-gyo2-player-bundle/`。

- B0（merge #483 之後的 gyo2）取基準：一般輸出、`--report --check`（protocol hash）。
- B1、B2 之後各取一次：
  - `--report --check`：**逐位元組相同**（protocol hash 不變）。
  - 一般輸出的 `net` 行（Match、Client 走正式的 `SpawnSeated`）：**逐位元組相同**。
  - `lone` 的 `d=`／`rest` 值：**預期改變**——T6 的腳本玩家多了 `PickupRecord`、`Searching`、`Revealed`，這三個是決策資料，digest 會多三項。`d=`／`rest` 以外的行必須逐位元組相同；不同就停（第 9.2 節）。比法：把兩邊的 `d=`、`rest` 值遮掉再 diff，命令與結果寫進 dev_log。

### 7.2 既有測試

- 判定與測試名都不改；全部照舊通過。
- fixture 的前提會變的地方：T5（`CorpseMatch`）的玩家多了 `Searching`、`Revealed`；T6 多了三個。這讓它們能被 `MoveItems`、`SearchItems` 處理（第 1.1 節）。若有案例因此失敗，表示它靠「玩家缺 component」成立——停下回報，不改測試（AGENTS §2-5）。
- 不改判定，所以沒有「改判定的檢證」；實作中發現必須改判定時，停下、寫五點、交使用者。

### 7.3 新測試

不加。這張卡不加新行為；「每個生成點都給出同一組 component」由型別保證（`PlayerSpawn` 由 `PlayerParts` 推出，少一個就編譯不過），不需要執行期測試。

### 7.4 突變（D184：只跑相關的）

- find 在改動範圍：0 條（`mutations.json` 沒有條目的 `find` 落在 P1、P2、`PlayerSpawn`；`PlayedMatch` 等 fixture 不在任何 `find` 裡）。
- 殺它的測試被改：fixture 換了，測試名與判定沒換。照 `cases` 對測試名數：只算 `CorpseTests.cpp` 55 條；四個 fixture 檔（Q1＝A 的範圍，本卡採用）196 條；連 `PlayedMatch` 的使用者一起 286 條（含 48 條沒寫 `cases` 的）。
- 做法：B0 用腳本列出範圍 A（`cases` 命中被改 fixture 的測試），放證據目錄；在 Linux 主機背景跑（`docker --context gyo-linux`），本機繼續做審查。判讀：fixture 換成更完整的玩家後，原本 killed 的變 survived 就停下回報。
- 不跑完整重跑：本卡一張 PR 就是整條線，改動是 fixture 與兩行生成點，照 D184「純改名批不跑完整重跑」的同一理由（判定與 find 都沒動）。主會話若要照「PR 線合併前完整跑一次」，在 Linux 主機另跑，+約 2 h 機器時間（不算進本卡工時）。

---

## 8. 〈後續小事〉裡等這張卡的列（逐列判）

| 列（`rebuild-batch-plan.zh-Hant.md` 行號） | 判 | 理由 |
|---|---|---|
| 165 I4-search 結構項的「player bundle 單一出處」 | **做** | 本卡 (1) |
| 167 I4-death 之後的整理的「`CorpseMatch` 改用 `PlayedMatch`」 | **做** | 本卡 (2) |
| 167 同列的「Client 畫面交換拆檔」「`PoseCharacters` 改產出要畫的身體」 | **不做** | 本卡不動 Client 畫面交換（`ClientWorld.cpp` 不改）；留給下次動 Client 畫面交換的卡 |
| 166 突變 `pvp-character-not-shown` 基準超過 300 秒 | **不做** | 本卡不改 `ClientWorld.cpp`，它的 `cases`（`client:*`）也不在範圍 A |

再搜一次〈後續小事〉補漏：

- 「I4-search 的測試缺口」（Client 層看自己放進去的件）：不動 Client 可見性，**不做**。
- I4-search 純淨 Code Review 第 10、13 點的「測試的 `Session` 參數過多、`SearchBudget` 的情境分支」：dev_log 寫「測試結構另記」，但**〈後續小事〉當時沒有這一列**（只在 dev_log 第 111 行；主會話 2026-12-12 已登記，gyo2 `db41337d7`）。本卡不碰 `Session`、`SearchBudget`，**不做**（第 10.3 節）。
- 其他列都和玩家生成、測試 fixture 無關。

---

## 9. 分批、估時、停止條件、模型

```text
player bundle（一張 PR，開向 gyo2）
├─ B0  medium｜merge gyo2（含 #483）、重新數第 1 節的行號、核心 PvP 基準、範圍 A 清單
├─ B1  high  ｜Player.hpp＋PlayerSpawn 推出＋P1 P2＋InsertPlayer＋T1～T6
├─ B2  high  ｜CorpseMatch、LoneMatch、ItemMatch → PlayedMatch、AddBare → AddPlayer
└─ B3  high  ｜核心 PvP 比對、突變範圍 A、設計審查、純淨 Code Review、dev_log、PR、L1、合併前核准頁
```

| 批 | 做什麼 | 模型／檔位 | 估時 |
|---|---|---|---|
| B0 | merge、行號、基準、範圍 A 清單 | Opus／medium | 0.5 h |
| B1 | (1) 全部；本機 `object_fps_pvp` 測試全跑 | Opus／high | 1.5 h |
| B2 | (2)＋`LoneMatch`、`ItemMatch`（Q1＝A） | Opus／high | 1.5 h |
| B3 | 第 7 節的證據、審查、收尾 | Opus／high | 2.5 h |
| 合計 | | | **6 h** |

- 上下段：下段（遊戲層的結構整理，不碰 Design Invariants、wire、公開介面）。
- 每批的 dev_log 和那批同一個 commit。

### 9.1 每批的設計審查

B2 之後一次（全卡只有一個設計面：bundle 的出處放哪、fixture 收成什麼形狀）。審查者 Opus／high，唯讀，`general-purpose`；給它本份宣告、第 5 節的別家位置、git 範圍。報告放 `build/evidence/v8-arch-gyo2-player-bundle/`，結論寫進合併前核准頁。

### 9.2 停止條件

- protocol hash 或 `--report` 有任何差別。
- 核心 PvP 的 `net` 行，或 `lone` 的 `d=`／`rest` 以外的行有差別。
- 任何既有測試失敗（不改測試讓它過）；或必須改判定。
- 範圍 A 的突變由 killed 變 survived。
- 時間：超過估時 1.5 倍（9 h），或單一問題超過 2 h。
- merge #483 後發現它加了新的玩家組裝點或改了 `PlayerSpawn`：照實數入，超出 2 處就停下重估。

### 9.3 模型／檔位與理由

- 實作者：Opus 5.5／high（本會話）。
- 設計審查：Opus／high（批次表〈每批的設計審查〉）。
- 純淨 Code Review：Opus／high，`pure-code-reviewer`，prompt 只給 git 範圍。普通功能（遊戲層的測試台整理），照 2026-12-09 試行與 brief 不用 Fable；核准頁寫明「純淨 Code Review 用 Opus，和實作者同模型」。
- 突變：Linux 主機，`docker --context gyo-linux`，不另開 agent。

---

## 10. 決策點

### 10.1 要使用者決定的

**Q1：`LoneMatch`（`WorldTests.cpp`）與 `InventoryTests.cpp` 的 `ItemMatch` 要不要一起改用 `PlayedMatch`？**——**已定：A**（使用者 2026-12-12「A，下一件」；HANDOFF `v8-arch-gyo2-1212-503-q1-a`，gyo2 `acfbbc41e`）。以下保留當時的選項。

背景：兩者和 `CorpseMatch` 是同一種複本（建法、時鐘、`Run`、`Steer` 逐行相同，第 1.2 節）。原本的兩件只點名 `CorpseMatch`。本卡做完 (1) 之後，它們的 `AddPlayer` 已經只剩一行，剩下的重複是建構子與 `Run`。

- **A（推薦）一起改**：同一個原因、同一種改法，留著就是下一次 review 再點一次。`InventoryTests` 的 `ItemMatch` 和 `ItemTestSupport.hpp` 的 `ItemMatch` 同名不同物，也一併消掉。代價：+1 h；`WorldTests.cpp`（23 處）與 `InventoryTests.cpp` 的 fixture 換掉，突變範圍 A 從 55 條變 196 條（機器時間，不算工時）。
- **B 只改 `CorpseMatch`**：照原本的範圍。代價：兩個複本留著，記進〈後續小事〉。

**Q2：和翻找認屍體卡（local_94cf412c）的先後？**——**已定：A**（使用者 2026-12-12；HANDOFF `v8-arch-gyo2-1212-503-q2-a`，gyo2 `8213e114c`）：#483 → #503 → 翻找認屍體。以下保留當時的選項。

背景：兩張卡都等 #483 合併才寫程式，重疊在 `CorpseTests.cpp`（第 2 節）。翻找認屍體的玩家要有 `Searching`、`Revealed`，現在的 `CorpseMatch` 沒有。

- **A（推薦）本卡先**：本卡約半天、只動 fixture；合併後翻找認屍體直接用 `PlayedMatch` 寫案例，不必在 `CorpseMatch` 補 component。
- **B 翻找認屍體先**：它在 `CorpseMatch` 補兩個 component，本卡 merge 後再收掉。代價：同一段手抄先加後刪。
- **C 並行，後合的一方 merge 處理**：衝突是機械性的；代價同 B 的可能性。

I4-ui #474：`PvpWorld.cpp` 不同段，不需要排先後。

### 10.2 本卡自己判的（隨本份核准）

1. bundle 放遊戲層新標頭 `world/Player.hpp`，Kernel 不改（第 5 節）。
2. `PlayerSpawn` 的型別清單由 `PlayerParts` 推出，不再手寫第二份。
3. 核心 PvP 腳本的 `Lone::Add` 也換成同一個出處（T6）；接受 `lone` 的 digest 值因此改變，用「遮掉 digest 值後逐位元組相同」證明行為不變（第 7.1 節）。
4. `PickupMatch::AddBare` 收成 `AddPlayer`。
5. 不加新測試（第 7.3 節）；不跑完整重跑（第 7.4 節）。
6. 純淨 Code Review 用 Opus。

### 10.3 待開卡清單

照批次表〈後續的觸發與開卡〉：本卡不做、要由別的卡接的項目，每項寫搜得到的觸發條件。主會話在記錄本份核准的 commit 寫進 `feature-lines.zh-Hant.md` 的「待開卡」。

| 項目 | 出處 | 觸發條件 |
|---|---|---|
| I4-search 純淨 Code Review 第 10、13 點：測試的 `Session` 參數過多、`SearchBudget` 的情境分支（I4-search dev_log 第 111 行「測試結構另記」；主會話已登記〈後續小事〉，gyo2 `db41337d7`） | I4-search #475 dev_log | 下一次動 `tests/object_fps_pvp/world/WorldTestSupport.hpp` 的 `Session` 或 `tests/object_fps_pvp/SearchBudget.cpp` 的批（和〈後續小事〉gyo2 `b91ce04eb` 一致） |
| Kernel 的 Required Components（照 Bevy `bevy_ecs/src/component/mod.rs:101`）：怪物與玩家若共用一組必備 component，再判要不要在 Kernel 做；本卡只做遊戲層的玩家一種 | 本份第 5 節 | 怪物線 M1 開卡時（帶進 brief，由 M1 的宣告判；主會話已登記〈後續小事〉，gyo2 `db41337d7`） |

本卡判「不做」、但觸發條件已在原列的（第 8 節）：166 `pvp-character-not-shown`、167 的畫面交換拆檔與 `PoseCharacters`。它們的觸發條件建議改寫成搜得到的形式：「下一次動 `games/object_fps_pvp/src/client/ClientWorld.cpp` 的批開工時」（166）、「下一次動 `games/object_fps_pvp/src/client/ClientWorld.cpp` 的 Client 畫面交換的批」（167），由主會話決定要不要改。

---

## 11. 沒查到、未確認的

- 翻找認屍體卡會改哪些檔：它的分支還沒推，第 2 節是推定。
- #483 B5 之後會不會再加玩家組裝點：B0 merge 後重新 `git grep`。
- 範圍 A 的突變在 Linux 主機要跑多久：沒量；196 條的時間在 B0 列清單時一起估。
- T5、T6 的玩家補上 component 後，`MoveItems`／`SearchItems` 會不會在既有案例裡碰到它們：讀過 `CorpseTests.cpp` 的案例沒看到 E 撿或翻的操作、核心 PvP 腳本也沒有，但沒跑過，B1 的測試與第 7.1 節的比對會確認。
