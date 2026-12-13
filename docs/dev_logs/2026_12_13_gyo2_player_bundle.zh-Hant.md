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
| T1 `PlayedMatch::AddPlayer` | `tests/object_fps_pvp/world/WorldTestSupport.hpp:876-895` |
| T2 `LoneMatch::AddPlayer` | `tests/object_fps_pvp/world/WorldTests.cpp:44-64` |
| T3 `ItemMatch::AddPlayer`（`InventoryTests.cpp` 匿名 namespace） | `tests/object_fps_pvp/world/InventoryTests.cpp:41-60` |
| T4 `PickupMatch::AddBare` | `tests/object_fps_pvp/world/PickupTests.cpp:90-110` |
| T5 `CorpseMatch::AddPlayer` | `tests/object_fps_pvp/world/CorpseTests.cpp:37-56` |
| T6 `Lone::Add`（核心 PvP 腳本） | `tests/object_fps_pvp/script/CorePvpScript.cpp:439-458` |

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
