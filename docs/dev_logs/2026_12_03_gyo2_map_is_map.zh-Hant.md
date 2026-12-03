# 2026-12-03 地圖與模式分開（`v8-arch-gyo2-map-is-map`）

Owner：「任務卡」地圖與模式分開（主會話 2026-12-03 開）。分支 `claude/gyo2-map-is-map`（PR #422，開向 `gyo2`，draft）。作者 Opus 5.5／high。宣告：[map-is-map-declaration.zh-Hant.md](../architecture/target/v2/map-is-map-declaration.zh-Hant.md)（修訂 2，`e991bee4`）。

## 前提

1. 動工前核准：`v8-arch-gyo2-map-is-map-start-impl`（「#422 核准」，對象是修訂 2）。
2. Q1～Q6 全照推薦（`v8-arch-gyo2-map-is-map-q1-q6`）。
3. 合併順序：#421 E1 → 本卡 → #404、#421 T／S1（`v8-arch-gyo2-421-e1-before-422`）。第 2 步（規則分層、刪 `modes/`）碰 E1 的檔案，等主會話通知 E1 合併後 merge gyo2 再做。
4. 動工時 merge 了 origin/gyo2（含 #384 換槍，`cdd3402e`）：宣告第 7 節 #384 列照合進來的程式改寫。

## 做了什麼

### 第 0 步：核心 PvP 腳本可指定 arena（`6875b02f`）

- `CorePvpScript` 加 `--arena <id>`（預設照舊 0 號）。
- 改前的輸出（gyo2 `67cae72c`＋這個改動）存在主 checkout `build/evidence/gyo2-map-is-map/ab/before/`：(a) `core_pvp`＠`pvp_corners_v1`、(b) `sandbox`＠`pvp_training_v1`，各有一般與 `--report` 兩份。各跑兩次，逐位元相同。

### 第 1 步：地圖物件與模式脫鉤（宣告第 3 節）

- `GameplaySet` → `SceneKind`（`world/SceneKinds.hpp`）：只有名字、登記、`readScene`；表 `SceneKinds()` = 門、靶子、擺放點。`readMode`、`SetReader`、`SetData`、`SetBlocks`、`ReadSetBlocks`、`SetsOn`、`ActiveMode::on`、`GameplaySetOn`、`GameplaySetFixed／Frame` 與兩個 Kernel set、`needs` 與它的讀檔檢查，全部刪除。
- System 不帶條件（3.3 的 S1）：掛載輔助 `GameSystem`（`world/GameSystems.hpp`，只剩 schedule、stage、after、authority）。
- 交互是玩家的功能：`RegisterInteraction`，每個 World 都登記。地上物品與撿起也是：`RegisterGroundItems`（`PoseGroundItems`、`PickUpItems`）；擺放點（`PickupPoint`、`PickupSlot`、`SpawnPickups`）是 `PickupsKind`。登記順序：核心 → 交互 → 地上物品 → 門 → 靶子 → 擺放點。authority 的登記號碼與 wire id 不動（`Interacted`、`DoorState`、`TargetState`、`PickupSlot` 的先後照舊）；System 的登記序號有變——地上物品的 System 現在排在門、靶子的 System 前面，它們處理的是不同的 entity，A/B 逐位元相同也印證了這點。
- 新規則表 `rules/interaction_rules.json`（`reach` 1.5、`ground_item_reach` 2.0）。這一步還在模式的 `rules` 裡當一個規則種類 `interaction`（必填）；第 2 步移到共通規則。`PickupRules` 刪除；地上物品一律帶 `ground_item_reach`。`rulesDigest` 收 `interaction`，不再收 `sets`（tag `rules/5`）。
- `SceneObject` 帶種類名（不再是表的 slot）；`SceneDigest(scene)`、`PutScene(scene, world)` 不收模式。`GameContent::SceneDigest(mode, arena)` 刪除（呼叫處直接用 `SceneDigest(scenes[arena])`）。
- `ActiveMode{id, rulesDigest}` 移到 `Modes.hpp`。
- Client 的 `FocusInteraction` 拿掉「交互規則可能不在」的分支（現在一定在）。
- 模式檔拿掉 `sets`，`rules` 加 `interaction`；catalog 加 `object_fps_pvp.interaction_rules`。

測試（宣告 6.3）：

- `GameplaySetTests.cpp` 整檔刪除（驗的是被刪的機制）。
- 改判定（使用者推翻的行為本身，宣告 0.1）：門、靶子、擺放點、Client 的門，各把「core PvP 沒有」改成「core PvP＠訓練圖也有；`pvp_corners_v1`（沒有 scene）沒有」，標 `[pvp-map-is-map]`。
- `[pvp-interact-off]`：改成「沒有可交互物件的地圖上按 E，除 `PlayerInput` 外的決策資料都和沒按相同」。
- `[pvp-scene-digest]`：每個物件都算（值、id、種類）；同一張圖兩個模式的 scene digest 相同；`[pvp-scene-digest-off]`、`[pvp-scene-put-off]` 隨機制刪除，`[pvp-scene-mismatch]` 加「shelf 不同也是另一種擺設」。
- 模式：`needs`、未知的組刪除；加「沒有 interaction 規則不讀」「`rulesDigest` 收兩個 reach」。交互規則表的讀取檢查在 `PickupTests`（`[pu-read-reach]`）。
- `InventoryTests` 的 `[pvp-entry-list-used]`（數 Match 上全部物品）改在 `pvp_corners_v1` 跑：判定不變（全部物品＝入場清單做的），只是換到沒有擺放點的圖。這是改判定的檢證：守的性質「入場清單只用一次」不變；緩的面沒有（判定式相同）；為什麼要換圖：第 1 步後 core PvP＠訓練圖有 6 個擺放點的物品。

### 設計審查後的修正

設計審查（Opus 5.5／high）沒有 blocker。照建議改了：

- Local World 也驗「物件是地圖的」：`PickupTests` 的 Local World 案改用 `core_pvp`（`[pvp-map-is-map]`），原本只在 Match 端驗。
- 門的案在 `core_pvp` 下也按一次 E、門會開；靶子的案先確認血量等於 scene 寫的值再打。
- 新突變 `pvp-interaction-rules-default`（放進預設的 `InteractionRules{}` 而不是模式的），測試標記 `[pvp-interact-rules-put]`。原本寫成「拿掉那一行」：Kernel 的 `Res` 缺資源是 assert（程式錯誤，`Params.hpp:420`），測試不會先失敗，判 wrong_failure；改成放預設值（純淨審查 S8 之後預設是 0）才是這個判定該抓的錯。
- 註解：`SceneKinds.hpp` 的 Bevy 出處改成本機有的 `bevy_scene/src/spawn.rs:181`、`:690`；`Doors.cpp` 的「none: the mode's」改成交互規則；`PickupTests` 開頭註解重新折行。`Interaction.cpp` 拿掉沒用到的 `<cmath>`。
- `assets.zh-Hant.md` 的樹在第 4 步一起補。（第 2 點 `GameSystem`／`Fixed` 本來留後續，純淨審查也點名，這一輪就收掉，見下一節 S2。）

### 純淨 Code Review（Fable／high，`67cae72cb..3a8b8d438`）後的修正

0 blocker、8 should、6 nit（報告在主 checkout `build/evidence/v8-arch-gyo2-map-is-map/pure-code-review-3a8b8d438.md`）。逐條判斷（主會話 2026-12-03 同意）：

- 這一輪改：
  - S2：`GameSystem`／`SystemMount`、`PvpWorld.cpp` 的 `Fixed`／`Frame`、`MatchSaves.cpp` 手寫的掛載，收成 `world/GameSystems.hpp` 的 `FixedSystem`、`FrameSystem`＋`Networked(setup)`（「是不是網路的一端」只剩一個判斷；`BuildWorld` 的 `networked` 也用它）。
  - S5：`InteractionTests` 不再偽裝成 `SceneKind`（假的 `readScene`），改成包 `WorldDescription.build` 的 decorator（照 `WithMatchSaves`）；測試台 `BuildMatch`／`PlayedMatch` 加 `wrap` 參數。`PutScene` 的 `if (!put) continue` 刪除（每個 reader 都給 `put`）。不加空值守衛（AGENTS §3）。
  - S8：`InteractionRules` 的預設改 0（正式路徑一定由規則表給值）。
  - N1：scene 物件的 key 照舊叫 `set`（宣告 3.2），字串收成具名常數。
  - N2：scene digest 的 tag 升 `scene/2`（組成改了：全部物件）。
  - N3：被 `after` 引用的 `DamageTargets` 改成常數。
  - N4：`Pickups.*` 拆成 `GroundItems.*`（地上物品與撿起，每個 World 都有）和 `Pickups.*`（擺放點這個 scene 種類）。7 條突變的 `file` 改指 `GroundItems.cpp`（`find` 不變）。
  - N5：`BareArena()` 收進 `WorldTestSupport.hpp`（5 處重複）；交互規則與門的 reach 的讀檔測試從 `PickupTests` 移到 `InteractionTests`，標記 `[pu-read-reach]` → `[pvp-interact-read-reach]`；宣告 6.3 的 `[pvp-interact-off]` 改名 `[pvp-interact-nothing-met]`（「off」是被刪的概念）。
  - N6：`K::Res<InteractionRules> reach` 改名 `interaction`（不再 `reach->reach`）。
- 併入第 2 步（第 2 步照宣告 2.3／2.4 重寫的正是這些程式）：S1（`InteractionRules` 移到 `sim/`、`HashValue` 進 `ContentHash`、經 `RoundRules`／`GameRulesOf` 進 World）、S3（規則種類表格驅動，同時做「同一種類只在一層」）、S6（kinds 的歸屬）、S7（新讀檔全用 `OnlyMembers`；新檔 version 1，不碰既有契約）。
- 和宣告不同（S4，主會話同意 B，`v8-arch-gyo2-map-is-map-review-s4`）：第 2 步把 `ground_item_reach` 從交互規則拆成共通規則裡自己的種類 `ground_items`（`{reach}`），`InteractionRules` 只留 `reach`。宣告 3.1 寫的是一張表兩個值；理由：交互機制不點名目標種類，地上物品是動態生成、沒有 scene 資料，需要自己的表。合併核准頁列入「和宣告不同」。
- 不改：N6 後半（`ParseScene` 取第一個同名 kind）：kind 表是程式的固定表，不加守衛。

驗證：world、client、logic、core script 與 `ctest -R object_fps_pvp\.` 18／18 通過；A/B (a)(b) 重跑仍和改前逐位元相同（`build/evidence/gyo2-map-is-map/ab/review-fix/`）。
突變（兩次審查的修正相關：新的、`find`／`file` 改了的、殺它的測試被改的，34 條；`build/evidence/gyo2-map-is-map/mutations/step1-review-fix.log`）：33 killed；`pvp-interaction-rules-default` 失敗但訊息不對——預設 reach 0 讓同一案先在 `[pvp-interact-hit]` 失敗。把 `[pvp-interact-rules-put]` 的判定移到按 E 之前（它是後面判定的前提），重跑該條與 `pvp-interact-not-sent`：2／2 killed。

## 驗證（Mac，皆加逾時）

- 建置：`test` preset 的 world、client、logic tests、core script、`-match`、`gyo_object_fps_pvp`（Apple clang）。gcc-14、MSVC 交給 L1。
- 測試：world 131／131；client 四段與 logic 全過；`ctest -R object_fps_pvp\.` 全過（`match`、`match_load_threads`、`match_mode_unknown`、`match_process`、`gateway_client` 在建好 `-match` 後重跑通過）；`asset.catalog`、`build.assembly` 通過。
- A/B（宣告 6.2；`build/evidence/gyo2-map-is-map/ab/step1/`）：
  - (a) `core_pvp`＠`pvp_corners_v1`：和改前**逐位元相同**（停止條件「沒有 scene 的地圖也被改到」沒有發生）。
  - (b) `sandbox`＠`pvp_training_v1`：和改前逐位元相同。
  - 另跑 `core_pvp`＠`pvp_training_v1`：已經和改前的 sandbox＠訓練圖逐位元相同（兩個模式的規則表是同幾個檔，scene 現在照地圖放）。這就是第 2 步 (b′) 要守的性質，第 1 步已成立。
- 突變（D184；選法：新的、`find` 在改動範圍、殺它的測試被改；`build/evidence/gyo2-map-is-map/mutations/step1-*`）：
  - 刪除 9 條（守的是被刪的機制，內容存在 `step1-dropped.json`）：`pvp-set-always-on`、`pvp-set-never-on`、`pvp-set-unknown-accepted`、`pvp-set-settings-undigested`、`pvp-set-mode-settings-not-put`、`pvp-set-needs-unchecked`、`pvp-door-needs-missing`、`pvp-scene-digest-off-counted`、`pvp-scene-put-ignores-mode`。
  - 新加 6 條：`pvp-scene-digest-filtered`、`pvp-scene-put-filtered`（「又篩」的代替：只算／只放第一個物件那一種）、`pvp-rules-digest-no-interaction`、`pvp-interaction-ground-reach-unhashed`、`pvp-mode-no-interaction-accepted`、`pu-ground-reach-not-rules`。`find` 因改動而更新的 6 條（意圖不變）：`pvp-mode-unknown-rule-kind`、`pvp-scene-digest-value-ignored`（只改 expect）、`pvp-scene-not-put`、`pvp-focus-not-found`、`pvp-rules-digest-no-death`、`pu-spawn-on-client`。
  - 第一輪 57 條：56 killed；`pvp-death-rules-optional` 失敗但訊息不對——「缺 death」那一案也缺新的必填 `interaction`，突變後被 interaction 的檢查先擋。那一案補上 `interaction`（每一案只缺一樣，原本的意圖），重跑該條與 `pvp-mode-no-interaction-accepted`：2／2 killed。
  - PR 線合併前的完整重跑沒有跑。

### merge origin/gyo2（#421 E1，`49de83e5`）

- 一般 merge（不 rebase）。衝突 4 檔：`PvpWorld.hpp`（`GameContent` 留 `kinds`＋E1 的 `expeditions`，刪 `sets` 與 `SceneDigest(mode, arena)`）、`PvpWorld.cpp`（E1 刪 `ReadText`、本卡刪 `Fixed`／`Frame`：兩邊都不留；`Offers`／`Leg` 照 E1；讀檔改用 E1 的 `ReadContentText`）、`Modes.cpp`（本卡的四種規則種類＋E1 的 `ReadContentText`）、`tests/object_fps_pvp/CMakeLists.txt`（加 `ExpeditionTests.cpp`、不留 `GameplaySetTests.cpp`）。
- `ExpeditionTests.cpp` 的兩處 `ModeText(id, rules, "{}", arenas)` 拿掉 `sets` 參數（模式檔沒有 `sets` 了）。
- 遠征的段 `{arena, mode}` → `{arena, stage}` 與 `Offers`、`room` 的刪除在第 2 步（宣告第 7 節 #421 列）。
- 驗證：`ctest -R 'object_fps_pvp\.|asset\.catalog|build\.assembly'` 20／20；A/B (a)(b) 仍和改前逐位元相同（`ab/merge-e1/`）；E1 帶進來或改過的突變 31 條：31／31 killed（`mutations/merge-e1.log`）；全部 538 條突變的 `find` 在目前的檔案裡都唯一。
