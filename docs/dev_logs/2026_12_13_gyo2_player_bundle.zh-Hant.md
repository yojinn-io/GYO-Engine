<!-- batch: 2026_12_13_gyo2_player_bundle -->
# 2026-12-13 player bundle 單一出處＋測試台收成 `PlayedMatch`（`v8-arch-gyo2-player-bundle`）

Owner：Object_FPS_PVP（GYO2 主會話開的任務卡）。分支 `claude/gyo2-player-bundle`（開向 `gyo2`，draft PR #503）。模型／檔位：實作 Opus 5.5／high。

## 為什麼

背包線 I4 的純淨 Code Review 留下兩件整理：玩家的 component 由兩個生成點與多個測試 fixture 各自手抄（I4-search #475 第 3 點），`CorpseMatch` 和 `PlayedMatch` 逐行重複（I4-death #476 宣告修訂 8 (7)）。#483 B0 判「另開一張卡」。

## 宣告與核准

宣告：[player-bundle-declaration.zh-Hant.md](../architecture/target/v2/player-bundle-declaration.zh-Hant.md)（修訂 6）。

- Q1＝A（`LoneMatch`、`InventoryTests` 的 `ItemMatch` 一起改用 `PlayedMatch`；HANDOFF `v8-arch-gyo2-1212-503-q1-a`，使用者原話「A，下一件」）。
- Q2＝A（順序 #483 → #503 → 翻找認屍體；HANDOFF `v8-arch-gyo2-1212-503-q2-a`）。
- 動工前核准（2026-12-12，HANDOFF `v8-arch-gyo2-1212-approve-503-start`，使用者原話「核准 #503 動工」）：對象修訂 5（`1e28565a7`）。估時 6 h，停止門檻 9 h。

## B0（2026-12-13）：merge gyo2、重核組裝點、核心 PvP 基準、範圍 A 清單

主會話通知 #483 已合併（HANDOFF `v8-arch-gyo2-1213-merge-498-483-509`）。`git merge origin/gyo2`（`046638f16`）→ `665a279d2`，沒有衝突。模型／檔位 Opus 5.5／medium。

### 重核玩家的組裝點（`git grep` `PlayerSpawn`、`spawn.New(`、`Insert(… PlayerInput{} / PickupRecord{} / Searching{} …)`）

沒有新的組裝點，仍是 P1、P2、T1～T6，只有行號移動：

| # | 位置（merge 後） |
|---|---|
| `PlayerSpawn` | `games/object_fps_pvp/src/world/PvpWorld.cpp:936-937` |
| P1 `SpawnSeated` | `PvpWorld.cpp:1197-1198` |
| P2 `SpawnLocalPlayer` | `PvpWorld.cpp:1665-1666` |
| T1 `PlayedMatch::AddPlayer` | `tests/object_fps_pvp/world/WorldTestSupport.hpp:875-895` |
| T2 `LoneMatch::AddPlayer` | `tests/object_fps_pvp/world/WorldTests.cpp:45-65` |
| T3 `ItemMatch::AddPlayer`（`InventoryTests.cpp` 匿名 namespace） | `tests/object_fps_pvp/world/InventoryTests.cpp:41-61` |
| T4 `PickupMatch::AddBare` | `tests/object_fps_pvp/world/PickupTests.cpp:91-111` |
| T5 `CorpseMatch::AddPlayer` | `tests/object_fps_pvp/world/CorpseTests.cpp:38-57` |
| T6 `Lone::Add`（核心 PvP 腳本） | `tests/object_fps_pvp/script/CorePvpScript.cpp:440-461` |

#483 只動了 `PickupTests.cpp` 的案例（`AddBare` 本身已含 `Searching`、`Revealed`、`ActiveItem{}`）與 `ItemTestSupport.hpp` 的 `ItemAsked` 送法，fixture 的組法沒變。等價前提重核：

- 空清單的 `Equip`：`PlanCarried` 給 `ActiveItem::Holding(FirstWeaponSlot(…, {}))`＝`Holding(0)`＝`ActiveItem{}`（`src/world/Carried.cpp:21-27`、`:131-141`；`Components.hpp:290`），`PutCarried` 只 `Insert` 它（`:144-157`）。和「空清單不 `Equip`、自己插 `ActiveItem{}`」相同。
- `LoneMatch` 的 `BuildMatch(content, link, seats, clock)` 用預設參數 `arena=0, expectUsers={}, 60, teamRules=0, {}, LoadoutForUsers(), adjust={}, wrap={}`（`WorldTestSupport.hpp:458-465`），和 `PlayedMatch(content, 0)` 的呼叫相同；`stage=0` 的 `onStage` 寫的是 `WorldOptions::stage` 的預設值（`PvpWorld.hpp:103`）。

### 核心 PvP 基準

`test` preset，本機 Intel Mac，`gyo_object_fps_pvp_core_script`。輸出在主 checkout `build/evidence/v8-arch-gyo2-player-bundle/`：

- `b0-core-plain.txt`（一般輸出，26885 行，exit 0）；再跑一次 `b0-core-plain-2.txt`，`cmp` 逐位元組相同（確定性）。
- `b0-core-report-check.txt`（`--report --check`，exit 0）：`report match protocol 9b164f167dd51f9c`、`report client protocol 9b164f167dd51f9c`。

### 突變範圍 A 清單（更正宣告第 7.4 節的條數）

`build/evidence/v8-arch-gyo2-player-bundle/scope_a.py`：`cases`（照 doctest `-tc`：逗號分隔、`*`／`?` 萬用字元、不分大小寫）命中 `WorldTests.cpp`、`InventoryTests.cpp`、`PickupTests.cpp`、`CorpseTests.cpp` 的測試名（92 個），且 `target` 是 `gyo_object_fps_pvp_world_tests` 的突變。結果 **150 條**（`b0-scope-a.txt`）；只算 `CorpseTests.cpp` 是 7 條。

宣告寫的 196／55 條是數錯：當時把沒寫 `cases` 的突變當成「跑整個 target」算進去，但那 48 條都是 `command` 突變（gateway 的 go test，46 條沒有 `target`、2 條是 `gyo_object_fps_pvp-match`），不會執行這些 fixture。範圍的定義（宣告第 7.4 節「`cases` 命中被改 fixture 的測試」）沒變，只更正條數。

## B1（2026-12-13）：玩家的 component 只寫一次

模型／檔位 Opus 5.5／high。

### 改了什麼

- 新標頭 `games/object_fps_pvp/include/object_fps_pvp/world/Player.hpp`：
  - `PlayerStart{body, combat, user, active}`；`PlayerParts(start)` 回傳 12 個 component 的 `std::tuple`（原本 `PlayerSpawn` 上方的兩行說明搬到這裡）。
  - `PlayerBundle` 由 `PlayerParts` 的回傳型別推出（`K::Bundle<…>`），型別清單不再手寫第二份。
  - `InsertPlayer(world, id, start)`：把 `PlayerParts` 逐個 `Insert` 到呼叫端指定的 id。
- `PvpWorld.cpp`：`PlayerSpawn = K::Spawn<PlayerBundle>`；加 `SpawnPlayer(spawn, start)`（`std::apply` 一行膠水）；P1 `SpawnSeated`、P2 `SpawnLocalPlayer` 改呼叫它。
- `WorldTestSupport.hpp`：加 `PutPlayer(world, id, feet, yaw)`（測試的玩家：滿血、`Owner{id}`、`ActiveItem{}`），T1～T5 的手抄都換成它，`Equip` 的呼叫照舊。
- 核心 PvP 腳本 `Lone::Add`（T6）：改呼叫 `PW::InsertPlayer`，`PutCarried` 照舊。

和宣告第 4.1 節不同的一處：`InsertPlayer` 放在 `Player.hpp`，不在 `WorldTestSupport.hpp`。理由：核心 PvP 腳本不 include 測試台（它不用 doctest），T6 要用同一個出處；`Carried.hpp` 的 `PutCarried`（「for a test or a script that puts its players in itself」）是同一種用途的先例。`WorldTestSupport.hpp` 只放測試自己的預設值（`PutPlayer`）。

沒改的：`tests/object_fps_pvp/world/InteractionTests.cpp:151` 那個案例只插 `PlayerBody`、`PlayerCombat`、`PlayerInput` 三個（它測「開賽前按 E 無效」，自己的前提），不是 fixture，不在範圍。

### 驗證

- 建置：`cmake --build build/target/_build/test`，exit 0；本卡碰的檔沒有警告（`b1-build.log`）。
- 測試：`ctest -R "^object_fps_pvp\." -L cpu`，11/11 通過（`b1-ctest.log`）。T5、T6 的玩家多了 `Searching`、`Revealed`（T6 還有 `PickupRecord`），沒有案例因此失敗。
- 核心 PvP（`compare.py`）：
  - `--report --check`：protocol hash 不變（`report match protocol 9b164f167dd51f9c`、client 相同），exit 0。
  - `net` 行 1852 行逐位元組相同。
  - 改變的只有 `Lone` 建的 World 的 digest（`d=`、`rest … x=`）1258 行；遮掉後一般輸出與 `--report --check` 都逐位元組相同（`masked identical`）。

更正宣告第 7.1 節的寫法：digest 會變的不只標籤 `lone`，還有 `fall`、`land`。三者都是腳本的 `Lone`（`CorePvpScript.cpp:476` `PlayLone`、`:544`、`:555`），都經 T6 的 `Lone::Add` 放玩家，所以是同一個原因；宣告當時只看了 `lone` 這個名字。遮罩改成這三個標籤（`compare.py` 的 `LONE`），其餘行仍要求逐位元組相同。

## B2（2026-12-13）：fixture 收成 `PlayedMatch`

模型／檔位 Opus 5.5／high。

### 改了什麼

- `CorpseTests.cpp`：`struct CorpseMatch : PlayedMatch`，建構子收 `stage`（`PlayedMatch(ShippedContent(), 0, 0, {}, stage)`），只留 `FallOut`、`Combat`；`CorpseMatch match(Field())` 取代 `adjust` 回呼。
- `WorldTests.cpp`：`struct LoneMatch : PlayedMatch`（`PlayedMatch(content, 0)`），只留 `SetWalls`、`Combat`、`Rounds`、`Timing`（`Body`、`Run`、`Steer`、`AddPlayer` 用 `PlayedMatch` 的）。
- `InventoryTests.cpp`：匿名 namespace 的 `ItemMatch` 改名 `InventoryMatch : PlayedMatch`（和 `ItemTestSupport.hpp` 的 `ItemMatch : PlayedMatch` 不再同名），建構子收 `content`、`stage`；只留 `RunTo`、`Combat`、`Shot`、`Rounds`、`Timing`、`StackIn`。
- `PickupTests.cpp`：刪掉 `PickupMatch::AddBare`，24 個呼叫改成 `AddPlayer(feet, 0.0F, list)`（空手的傳 `{}`）。

更正宣告第 1.2 節：`InventoryTests` 的 `ItemMatch` 的 `adjust` 有一個呼叫端（`InventoryTests.cpp:978`，`options.stage = Field()`，I4-death `10ece7133` 加的），宣告寫「沒有任何呼叫端傳」是讀錯。改法和 `CorpseMatch` 相同（`stage` 參數），等價。

測試名與判定都沒改：`git diff 665a279d2 -- tests` 裡 `TEST_CASE`／`CHECK`／`REQUIRE` 的增刪只有被刪的三份 `Run` 裡的 `REQUIRE(static_cast<bool>(product->RunFrame()))`（`PlayedMatch::Run` 是同一行）。

### 驗證

- 建置：exit 0，沒有新警告（`b2-build.log`）。
- 測試：`ctest -R "^object_fps_pvp\." -L cpu`，10/11 通過；`object_fps_pvp.world` 通過（doctest 325 個案例）。失敗的是 `object_fps_pvp.client.4` 的 `client: departure cutscene: multiplayer: seen late …`（`ClientTests.cpp:7672` `[pvp-depart-shot-plays]`，120 幀內過場沒開始播）。
  - B2 沒改 client 測試會編進去的任何檔，這次建置沒有重新連結 `gyo_object_fps_pvp_client_tests`；同一個 binary 在 B1 的 ctest 通過。
  - 同一個 binary 單獨跑這一案 5 次：4 過 1 敗（`b2-client4-rerun.log`）。
  - 這是〈後續小事〉已登記的偶發（`rebuild-batch-plan.zh-Hant.md` 第 177、197 行；#475、#496 的 L1 linux-x64 出現過，兩者都沒動 object_fps_pvp）。B1 對正式程式的改動只是生成點換成同一組值的呼叫方式，核心 PvP 的 `net` 行逐位元組相同，判斷不是本卡造成。登記的觸發條件是「再出現一次就開卡」，轉主會話；新的資訊是本機不加負載單獨跑也會重現（1/5）。
- 核心 PvP：B2 對腳本沒有改動，`b2-core-plain.txt` 和 B1 逐位元組相同；和 B0 比，遮掉 `Lone` 的 digest 後一般輸出與 `--report --check` 都相同，protocol hash 不變。

## B3（2026-12-13）：審查與修正

模型／檔位：實作 Opus 5.5／high。審查兩份，報告在主 checkout `build/evidence/v8-arch-gyo2-player-bundle/`：

- 設計審查（`design-review.md`）：`general-purpose`，Opus／high，範圍 `665a279d2..02757ee7a`，給宣告、dev_log、別家位置。blocker 0、should 1、nit 6。它用證據目錄的輸出重跑了 `compare.py`，結果和 B2 一致。
- 純淨 Code Review（`pure-code-review.md`）：`pure-code-reviewer`，**Opus**／high（2026-12-13 起 Fable 全停，和實作者同模型），prompt 只給 git 範圍。沒有邏輯錯誤，7 點。

### 改了的

- 純淨 3（型別檢查）：`PlayerBundle` 改成明寫 `K::Bundle<…>`，`PlayerParts` 回傳由它推出的 `std::tuple<C...>`（`detail::PartsOf`）。原本是反過來（由 tuple 的 CTAD 推出 Bundle），值寫錯時型別清單會跟著靜默改變；現在型別清單是宣告的那一份，值少一個、順序錯、型別不合都會編譯失敗。
- 設計 S1（命名與只剩一個呼叫端）：正式標頭的 `InsertPlayer` 改名 `PutPlayer`，和同一組的 `PutCarried`（`Carried.hpp`，同樣是「給測試或腳本自己放」）一致；測試台那個 `PutPlayer` helper（B2 之後只剩 `PlayedMatch::AddPlayer` 一個呼叫端）併回 `AddPlayer`。
- 設計 N1／純淨 5（helper 重複）：`Combat`、`Rounds`、`Timing` 放進 `PlayedMatch`（和 `Body` 並列），`CorpseMatch`、`LoneMatch`、`InventoryMatch` 的複本刪掉。`SwitchTests.cpp`、`DryFireTests.cpp` 的同名複本不在本卡範圍（宣告第 3.1 節），留著（遮蔽，行為不變）。
- 設計 N3（include 順序）、N4（空行）。

### 不改的（理由寫進合併前核准頁）

- 純淨 1（`ActiveItem` 在測試路徑由 `PutCarried` 寫）：宣告第 3.2 節「不碰」（`PutCarried` 寫 `ActiveItem` 初值，#483 Q2＝A）。
- 純淨 2（初始值的 factory：`FreshCombat`、`lifeTick`、`plan ? plan->active : Holding(0)`）：本卡只收 component 的清單（宣告第 4.1 節）；初始值由各生成者給是宣告的形（`PlayerStart`）。
- 純淨 4（`PlayedMatch` 建構子的 telescoping 參數）：既有結構，不在範圍。
- 純淨 6／設計 N5（`AddPlayer(feet, 0.0F, {})` 的可讀性）：宣告第 4.2 節決定的改法。
- 純淨 7（腳本 digest 改變）：預期內，B1 已驗證（遮掉後相同）。
- 設計 N2（`Input`／`Pressing` 在兩個測試檔重複）：測試檔自己的 helper，不在範圍。
- 設計 N6（引用更正）：寫進核准頁。宣告第 5 節的 Unity `EntityManager.cs:1761` 落在 `CreateSingleton` 裡；`CreateArchetype` 在 `:3694`，`CreateEntity(EntityArchetype)` 在 `:3236`（本機 `~/Code/GitHome/com.unity.entities` 確認）。

### 驗證

- 建置：exit 0，本卡碰的檔沒有警告（`b3-build.log`）。
- 測試：`ctest -R "^object_fps_pvp\." -L cpu`，11/11 通過（`b3-ctest.log`；這次 client.4 也過）。
- 核心 PvP：`b3-core-plain.txt` 和 B2 逐位元組相同；和 B0 比，遮掉 `Lone` 的 digest 後一般輸出與 `--report --check` 都相同，protocol hash 不變，`net` 1852 行相同。

突變範圍 A 在 Linux 主機上跑的是 `02757ee7a`（B2）。B3 的改動是型別清單改寫成明寫（型別與順序相同）、函式改名、helper 移到父類（函式內容相同），測試的邏輯與判定都沒動，所以不重跑；結果記在下一節。

### L1 第一次（run 49119903940，`e946dcad0`）與修正

- windows-x64、macos-arm64 success；linux-x64 failure：測試全過（328／12／29／283），失敗在警告閘：GCC 14 的 `-Wmissing-field-initializers` 2 條，`PlayerStart` 的 designated initializer 沒寫 `.active`（`WorldTestSupport.hpp` 的 `PlayedMatch::AddPlayer`、`CorePvpScript.cpp` 的 `Lone::Add`）。log：`l1-linux-failed.log`。本機 Clang 不報這條。
- 修正：兩處補 `.active = {}`（值和預設相同）。正式程式的兩個生成點本來就寫了 `.active`。
- 本機重驗：核心 PvP 一般輸出與 `--report --check` 都和 B3 逐位元組相同。ctest 那次 `object_fps_pvp.world` 在 120 s 逾時（`b3b-ctest.log`，本機 load average 194，client 測試也都比前次慢 40～60 s）；單獨經 ctest 再跑仍逾時（`b3b-ctest-world.log`），不經 ctest 直接跑 `--test-case=world:*`：324 個案例、362427 個斷言全過，55 s（`b3b-world-direct.log`，load 降到 87）。其餘 10 項通過。

### 突變範圍 A（Linux 主機）

主會話排時段（2026-12-13，上限 seed 4 CPU／8 GiB、3 段各 2 CPU／4 GiB；開跑前確認沒有別人的 seed，可用磁碟約 100 GiB）。`container_run.py --evidence build/evidence/v8-arch-gyo2-player-bundle plan --name player-bundle --head 02757ee7a --scope all --only-file scope-a-only.txt`，然後 `start`／`wait`／`collect`／`clean`。

- 結果：150／150 killed，survived 0、wrong_failure 0、stale 0，VALID（`player-bundle/summary.txt`）。g++-14、cmake 3.31.6；每條約 85 s。
- 跑完 `clean`，`docker ps -a`／`volume ls` 以 label 查過，沒有殘留。
- 跑的是 B2 的 head（`02757ee7a`）。B3 與 L1 修正的改動不動測試的邏輯與判定（見〈B3〉末段），不重跑。

### L1 第二次（run 49129404831，`c5c8617dc`）

linux-x64／windows-x64／macos-arm64 都 success，CI gate success。合併前核准頁的〈驗證〉已填。
