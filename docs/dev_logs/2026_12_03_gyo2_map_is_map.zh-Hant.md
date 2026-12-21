<!-- batch: 2026_12_03_gyo2_map_is_map -->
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

### 第 2～3 步：規則分三層、服務與畫面（宣告第 2、5 節）

兩步一起做：規則分層改了 `WorldOptions`、`MatchInfo` 與畫面拿到的選項，Go 的房間欄位和大廳、房間畫面跟著它，分開提交中間會有一個沒有大廳可用的狀態。

規則分層（第 2 步）：

（這一節和下面「服務與畫面」「測試」記的是 `3bcf29bb` 當時的名字與結構。審查後改成 teamRules 系列、各層分開存、`RulesOf` 決定單人的隊伍規則，見「第 2～3 步審查後的修正」。）


- `modes/` 整個刪除（`modes.json`、`core_pvp.json`、`sandbox.json`）；`Modes.hpp`／`.cpp` 改名 `Rules.hpp`／`.cpp`（git mv），內容重寫。
- 新資料：`rules/rules.json`（共通：`movement`、`damage`、`death`、`interaction`、`ground_items`）、`plays/solo.json`、`plays/multi.json`（都是空的 `rules`；`seat` 由 #404 帶進多人那份）、`teams/teams.json`（`["survival.json"]`）、`teams/survival.json`（`id: survival`、`name: 生存`、`solo: true`、`rules: {}`）。catalog 加 `rules.common`、`play.solo`、`play.multi`、`teams`、`team.survival`、`ground_item_rules`，拿掉兩個模式。
- 規則種類表格驅動（審查 S3）：`Rules.cpp` 的 `kRuleKinds`，每一列＝名字、必填與否、讀進 `RoundRules` 的哪個欄位、怎麼進 digest。新種類＝`RoundRules` 加一欄＋表加一列。
- 組合：`LoadTeams` 讀三層，每個隊伍規則和「多人」端各組一份，`solo: true` 的再和「單人」端組一份（`TeamContent{id, name, multi, solo}`）。同一種類在兩層 → 讀取失敗、說兩層的檔名；缺必填種類 → 讀取失敗；`solo: true` 不是剛好一個 → 讀取失敗。同一層列兩次同一種類由 JSON 讀取器擋（repeated key），原本另寫的檢查是死碼，刪除。
- 哪一端不是選的：`PlayOf(WorldEnd)`（Local＝單人，Match、Client＝多人）；`GameContent::Round(end, team)` 取那一份，單人端只給 `solo` 的隊伍規則（assert：程式的錯）。`GameRulesOf(content, round, arena)`。
- 審查 S1：`InteractionRules` 與新的 `GroundItemRules` 移到 `sim/ReachRules.hpp`，`HashValue` 進 `ContentHash`，經 `RoundRules` → `GameRules` 進 World（不再是各自的 Resource）。S4（B）：`ground_item_reach` 拆成共通規則自己的種類 `ground_items`（`rules/ground_item_rules.json`，`{reach}`）。S7：新讀檔都用 `OnlyMembers`。
- `ActiveMode` → `ActiveRules{teamId, rulesDigest}`；`MismatchKind::Mode` → `Team`；`MatchInfo` 的 `modeId` → `teamId`，`MatchInfoCodec` 版本 7。`rulesDigest` tag `rules/6`：照種類表的順序收各種類的值，不再收模式 id（隊伍 id 另外比，`Team`）。
- 遠征的段收成 `{arena}`（`v8-arch-gyo2-map-is-map-segment-arena-only`，和宣告第 7 節不同，見下）：`kRoomMode`、段的模式、`Offers`、`ResolveExpedition` 的模式檢查刪除。
- Match：`--mode` → `--team`（沒有就用 `teams.json` 第一個）；「模式不玩這張圖」的 exit 2 刪除（Q4）；CTest `match_mode_unknown` → `match_team_unknown`。

服務與畫面（第 3 步）：

- Go：`cmd/services` 的 `--teams`、讀 `teams/teams.json`；房間 `team` 欄、`unknown_team`；matches 的 `Spec.Team`、`--team`。
- 畫面：`ModeChoice` 換成 `TeamChoice`、`ExpeditionChoice`、`RoomChoices{teams, expeditions, soloTeam}`；大廳「ルール」按鈕在 `teams.json` 的清單裡轉，地圖清單不隨它變；房間顯示「ルール: …」；單人房間固定 `solo: true` 的隊伍規則、顯示「ルール: 生存」、不能切換。單人「開始」不帶隊伍：Local World 一律玩 `soloTeam`（`ScreenChange::team` 只給多人用），所以「單人＝清單第一個」這條路不存在。
- Client 的 `LeaveOnEnd`：Match 換了隊伍規則或地圖（`Team`／`Arena`）而本機兩個都有 → 照 Match 的重建。

測試：

- `ModeTests.cpp` → `RuleLayerTests.cpp`（git mv）：出貨的三層與隊伍規則、`solo` 不論在清單第幾個都被單人用（`[pvp-rules-solo-team]`）、一個種類一層（`[pvp-rules-layers]`）、digest 對各種類的值敏感（含 `[pvp-rules-digest-ground-items]`）、`damage` 可缺、讀取失敗的各案（未知種類、缺必填、solo 0／2 個、重複 id、id 長度、`arenas` 欄、路徑出界、缺檔、同層重複的 key、版本）。
- 測試台：`MatchRules(content, arena)`、`Survival()`、`RulesFolder`（複製 `rules/`、`plays/`、`teams/` 再改）、`TeamRuleText`、`WithReachTeams` 等；Door、Target、Pickup、Switch、Scene、Interaction、Inventory 各案改走隊伍規則。
- `ExpeditionTests.cpp` 重寫（段 `{arena}`；「段不收 `mode`」是讀取失敗）。
- Client：`[pvp-lobby-team]`、`[pvp-room-team]`、`[pvp-gw-team]`、`[pvp-solo-team]`、「`teams.json` 把 solo 那個排第二，單人照樣玩它」、`[pvp-team-again]`／`[pvp-team-rules-left]`。
- Go `./services/...` 跟著改（`--team no_such_team` 的訊息）。

和宣告不同（`3bcf29bb` 當時；最終清單在「第 2～3 步審查後的修正」）：

1. **S4（B）**：`ground_items` 是共通規則自己的種類（宣告 3.1 是 `interaction` 表裡兩個值）。`v8-arch-gyo2-map-is-map-review-s4`。
2. **遠征的段 `{arena}`**（宣告第 7 節 #421 列寫 `{arena, stage}`）：`stages/` 的讀檔由 #421 T 建立，本卡期間 `stage` 沒有東西可解析；T 加上。`v8-arch-gyo2-map-is-map-segment-arena-only`。
3. 實作層的型別名（宣告 2.3／2.4）：沒有分 `CommonRules`、`PlayRules`、`TeamRules` 三個型別與三個讀檔，而是一個 `Rules.hpp`（`ParseRuleLayer` 讀共通與兩端、`ParseTeam` 讀隊伍、`LoadTeams` 組合成 `TeamContent`）；`GameRulesOf(content, end, team, arena)` 寫成 `GameRulesOf(content, content.Round(end, team), arena)`。三層的資料、「一種一層」、端不是選的，都照宣告。理由：三層的檔格式只差隊伍多 `id`／`name`／`solo`，讀法同一個；組合後的結果才是 World 要的，拆三個型別只是多一層轉手。
4. 宣告 6.3 `[pvp-solo-team]` 寫「開始帶出 `survival`」：單人「開始」不帶隊伍，Local World 自己取 `soloTeam`（畫面不能把別的隊伍規則送進單人）。判定改成「單人 World 玩的是 `solo: true` 那個」。

驗證（Mac，皆加逾時）：

- 建置：`test` preset 的 world、client、logic tests、core script、`-match`、`gyo_object_fps_pvp`、asset tests（Apple clang）。gcc-14、MSVC 交給 L1。
- `ctest -R 'object_fps_pvp\.|asset\.catalog|build\.assembly'`：20／20（含 Go `go.vet`、`go.test`、`match_process`、`match_team_unknown`）。
- A/B（宣告 6.2；`build/evidence/gyo2-map-is-map/ab/step2/`）：(a) `--team survival --arena pvp_corners_v1` 和改前的 `core_pvp`＠`pvp_corners_v1` **逐位元相同**；(b′) 多人＋`survival`＠`pvp_training_v1` 和改前的 `sandbox`＠`pvp_training_v1` **逐位元相同**。停止條件沒有發生。
- 突變（D184；選法：新的、改過的、`file` 在改動範圍裡的，319 條；`build/evidence/gyo2-map-is-map/mutations/step2.log`）：
  - 目錄：刪除 11 條（守的是被刪的東西，內容存在 `step2-dropped.json`）：`pvp-mode-unknown-arena`、`pvp-rules-digest-no-id`、`pvp-mode-plays-any`、`pvp-interaction-ground-reach-unhashed`、`pvp-exp-mode-unchecked`、`pvp-exp-fixed-plays-unchecked`、`pvp-exp-room-leg-own-mode`、`pvp-exp-offers-ignores-plays`、`pvp-exp-solo-leg-mode-ignored`、`pvp-exp-mode-unoffered`、`pvp-exp-mode-skipped`。改名 14 條（模式 → 隊伍規則，意圖不變）。新加 12 條：`pvp-rules-layer-conflict-unseen`、`pvp-rules-multi-end-left-out`、`pvp-rules-solo-end-is-multi`、`pvp-rules-two-solo-accepted`、`pvp-rules-solo-team-first`、`pvp-rules-movement-optional`、`pvp-rules-ground-items-optional`、`pvp-rules-digest-no-ground-items`、`pvp-ground-item-rules-not-given`、`pvp-lobby-team-not-cycled`、`pvp-lobby-team-not-sent`、`pvp-solo-room-first-team`。538 → 539 條；每條的 `find` 在目前的檔案裡都唯一，`cases` 都對得到測試名。
  - 結果：318 killed。`pvp-solo-moves-ignored` build_failed：它的 `replace` 寫 `PlayerInput::ready`，這個欄位在 #375 門卡第 2 步（`0cd2b438`）就換成 `holds` 的位元欄位了，gyo2 上同一條也編不過。本卡沒有碰到它，不在本卡改（後續）。
  - PR 線合併前的完整重跑還沒跑。

L1：run 47112114167（head `79d3c87b`，第 2～3 步＋merge gyo2）三平台 success（主會話看的結果）。

### 第 2～3 步審查後的修正（`v8-arch-gyo2-map-is-map-review-step23`）

兩份審查都是 0 blocker：
- 純淨 Code Review（Fable／high）：6 should、11 nit，`build/evidence/v8-arch-gyo2-map-is-map/pure-code-review-3bcf29bba.md`。
- 設計審查（Opus／high）：4 should、5 nit，`design-review-3bcf29bba.md`。

要修的範圍由主會話判定（HANDOFF `v8-arch-gyo2-map-is-map-review-step23`）。修完不再開再審。分兩個 commit：結構（`ef9a3666`）、改名與其餘。

結構（純淨 S1／S2／S3／N3／N9，設計 S1／S2／N1）：

- **單人玩哪個隊伍規則，只在一處決定**：`GameContent::RulesOf(WorldEnd, roomTeamRules)` 回傳 `PlayedRules{teamRules, tables, digest}`。Local World 一律取 `rules.solo`，不讀 `WorldOptions::teamRules`。Match 和 Client 用房間選的那個。
  - `BuildWorld` 和 Client 的 Frame World 都呼叫它。
  - Frame World 的「哪一端在玩」用 Solo World 決定要不要建時的同一個判斷式 `SoloPlays`（`PlayingEndOf`）。
  - `TeamOf` 的 SoloGame 特例、`ClientWorld.cpp` 裡依畫面推導端的那一行、呼叫端與測試的 `.team = soloTeam` 都刪除。`PlayOf` 收進 `PvpWorld.cpp` 內部。
- **「哪個能單人玩」只有一個擁有者**：`InstalledRules::solo`（讀檔時數 `solo: true`，剛好一個）。
  - `GameContent::soloTeam`、`TeamContent::solo` 刪除；測試不再手寫或重算。
  - `RoomChoices::soloTeamRules` 是畫面拿到的副本，由 `rules.solo` 填。
  - 資料檔的 `solo: true` 照宣告留。
- **各層讀好分開存，建 World 時才組**（宣告 1.3「組合另算」）：
  - `RuleLayer{path, kinds, tables}`：每個規則檔只讀一次（純淨 N3）。
  - `InstalledRules{common, ends[2], teamRules, solo}`；`ComposeRules(rules, end, teamRules)` 在建 World 時組。
  - 「一種一層」和「必填」在 `LoadRules` 裡對每個 World 能玩的組合各驗一次（每個隊伍規則×多人端、solo 那個×單人端），所以 `ComposeRules` 不會失敗（assert）。
  - `RuleKind::requiredAt` 依端標記（`kBothEnds`／`0`）。現有種類都是兩端必填或可缺；#404 的 `seat` 標 `kMultiEnd`。
  - #421 T 的場地層：`LayersOf` 多一層，`LoadRules` 的組合清單多一個維度。
- **`GameRules` 持有組好的 `RuleTables`**（純淨 S3）：`GameRulesOf` 一次賦值。新種類只改 `RuleTables` 和種類表。`RoundRules` 改名 `RuleTables`（純淨 N1：程式裡沒有 round）。
- `FindArena`／`FindExpedition`／`FindTeamRules` 收成一個 template（純淨 N9）。
- `RulesDigest` 的 tag、id 長度的訊息不再寫死字面值（純淨 N4 前兩點）。

改名（純淨 S4、設計 S3，主會話判）：

- 房間選的那一軸，識別字一律用 teamRules：
  - C++：`TeamRulesContent`、`TeamRulesFile`、`TeamRulesChoice`、`FindTeamRules`、`teamRulesId`、`WorldOptions::teamRules`、`MismatchKind::TeamRules`、`matchTeamRules`。
  - wire：`MatchInfo::teamRulesId`（Codec 照舊 v7，本卡未合併，不再加版）。
  - Gateway 與 Go：`team_rules`、`unknown_team_rules`。
  - 旗標：Match、core script、Go matches 的 `--team-rules`；Go services 的 `--team-rules`（原 `--teams`）。
  - 資料：目錄 `team_rules/`、清單 `team_rules/team_rules.json`（key `team_rules`）；catalog `object_fps_pvp.team_rules`、`.team_rules.survival`。
  - UI：動作 `pvp.team_rules`、binding `team_rules`。
  - 測試標記、突變 id：`team` → `team-rules`。
  - 散文照舊寫 "team rule"（不會被讀成「玩家在哪一隊」）。`team` 留給之後的「玩家在哪一隊」。

其餘：

- 設計 N4：清掉剩下的 mode／core_pvp 字樣。
  - `CMakeLists.txt`、`ArenaTests.cpp`（含一個測試名）、`ClientTests.cpp` 的焦點順序註解、`stack_test.go` 的訊息。
  - `ParseRoom` 拒收案的 key 從 `mode` 改成 `team_rules`：原本那一案要驗的是 `name: 1`，key 寫 `mode` 時會先因為缺欄位被拒，等於在錯的理由上通過。
- 設計 N3：查了 repo 慣例，格式不相容時會升版（arena 到 5、character 到 3、movement 到 3）。遠征檔升到 version 2（段只剩 `{arena}`），version 1 讀取失敗並加了測試。#421 T 加 `stage` 時照同一慣例再升。
- 純淨 N8：
  - 和規則層無關的五個測試從 `RuleLayerTests.cpp` 移到新檔 `ContentTests.cpp`：character digest、arena digest、arena data mismatch、character body、spawn radius。
  - `CommonWithout` 改從種類清單組，不再對 JSON 動字串。
  - coop 的建法收成一個 `WithCoop`（從規則資料夾讀）。
  - 多餘的前置宣告刪除。
  - 測試直接改 `rulesDigest` 的地方，改成改共通層的值。
- nit 不改：
  - 純淨 N4 的 codec 版本號：其他 codec 都在同一個位置寫字面值，只改這一個反而不一致。
  - 純淨 N4 的 Go `{1,64}`：另一種語言的第二份上限，留在 Go。
  - 純淨 N6 的 fallback：`value_or(options.teamRules)` 和 `ChoiceOf` 是沿用的形狀；`--team-rules` 沒給時用清單第一個是宣告 2.4 寫的。
  - 純淨 N7：Go 只讀 id；嚴格的讀者是 C++ 的 Match，Match 讀不了就不會開。
  - 純淨 N10、N11：T 會給段加 `stage`；`map` 裝遠征 id 是既有的問題。
  - 純淨 N2、N5：設計 N5 已接受；兩個端是程式的端種類，不是清單。
  - 純淨 S5、S6：使用者 Q1 A，照宣告。

驗證：

- 建置與 `ctest -R 'object_fps_pvp\.|asset\.catalog|build\.assembly'` 20／20（含 Go）。
- A/B (a)(b′) 和改前逐位元相同（`build/evidence/gyo2-map-is-map/ab/review-step23/`）。
- 突變（D184）：
  - 選法：新的、`find`／`file` 改了的、id 改名的、殺它的測試被改的，294 條（catalog 共 540 條）。
  - 結果：294／294 killed（`build/evidence/gyo2-map-is-map/mutations/review-step23.log`）。
  - 新加 `pvp-rules-solo-composition-unchecked`（拿掉單人組合的驗證）。
  - 改名後的 `find`／`expect`：每條 `find` 在檔裡唯一、每個 `cases` 都對得到 TEST_CASE。
  - 沒加的等價突變：「依端必填」（現在沒有只在一端必填的種類，#404 的 `seat` 進來時加）；`PlayingEndOf`（Frame World 換端不改它讀的表，沒有測試分得出來）。
  - `pvp-solo-moves-ignored` 不在選法內，它建置失敗：`PlayerInput::ready` 在 `0cd2b438` 拿掉，本卡之前就壞。列為後續。

和宣告不同（最終，取代上一節的清單；合併核准頁照這裡列）：

1. **第 2、3 步合成一個 commit**（`3bcf29bb`）。理由見上一節開頭。
2. **S4（B）**：`ground_items` 是共通規則自己的種類（宣告 3.1 寫的是 `interaction` 表裡的兩個值）。`v8-arch-gyo2-map-is-map-review-s4`。
3. **遠征的段 `{arena}`**（宣告第 7 節 #421 列寫的是 `{arena, stage}`），依據 `v8-arch-gyo2-map-is-map-segment-arena-only`。另外遠征檔和段改成拒收未知欄位，遠征檔升到 version 2。
4. **型別的形狀**（宣告 2.3／2.4 寫的是 `CommonRules`、`PlayRules`、`TeamRules` 三個型別，以及 `GameRulesOf(content, end, team, arena)`）：
   - 實際是一個 `Rules.hpp`：`RuleLayer`、`InstalledRules`、`ComposeRules`，加上 `GameContent::RulesOf(WorldEnd, roomTeamRules)` → `GameRulesOf(content, tables, arena)`。
   - 三層的格式只差隊伍規則多 `id`／`name`／`solo`，讀法是同一個。
   - 單人用哪個隊伍規則由 `RulesOf` 決定：Local World 不讀房間的；單人「開始」也不帶隊伍規則。
5. **命名**（宣告用 `team`／`teamId`／`teams/`／`--team`）：一律改成 teamRules 系列（見上）。Go services 的旗標 `--modes` → `--team-rules`。
6. **`asset_catalog.json`** 比宣告第 5 節多兩項：`object_fps_pvp.team_rules`（清單檔）和 `object_fps_pvp.ground_item_rules`（S4）。
7. **`rulesDigest` 不再收任何 id**，tag 升 `rules/6`。隊伍規則的 id 另外比（`MismatchKind::TeamRules`）。
8. 宣告 6.3 `[pvp-rules-layers]` 的「缺共通的種類 → 讀取失敗」，程式的判定是「這個組合的每一層都沒有必填種類」，第 4 步把措辭改成和程式一致。

### 審查修正的提交（`d6d4fa06`）

改名與其餘（上一節）。推送後 dispatch L1 run 47150817180。

### 第 4 步：文件同步與合併核准頁

- 宣告 0.3 表的每一處，加刪除線並指向本份：
  - `mode-config-declaration`：開頭加推翻註記；0.2 第 2 點、2.3 判定、2.4 整節、3.2 的 `arenas`、R1 第 2 點、第 6 節的門、`limb_consequences`、`lag_compensation`，以及 11.1 的 `Plays`。
  - `interact-door-declaration`：`:190`、`:200`、`:348`。
  - `scene-format`：第 1 步已改。
- game-flow：修訂 11。宣告寫的是修訂 9，但 9、10 已被啟動 Logo 與 E1 用掉。改了 3.3、3.4 的單人房、大廳兩行（刪除線＋修訂 11）。
- `docs/object_fps_pvp/assets.zh-Hant.md`：第 2 節的樹加 `rules/`（共通）、`plays/`、`team_rules/`；第 3 節的「模式」改掉。
- 宣告 6.3 `[pvp-rules-layers]` 的「缺共通的種類」改成程式的判定（刪除線）；開頭加「實作」一段，指向合併核准頁。
- 合併核准頁：[map-is-map-merge-approval.zh-Hant.md](../architecture/target/v2/map-is-map-merge-approval.zh-Hant.md)。

- L1 run 47150817180（`d6d4fa06`）三平台 success（主會話看的結果）；之後只改文件。
- PR 線合併前的完整突變重跑（D184）：539／539 killed（扣掉 `pvp-solo-moves-ignored`；`mutations/full-before-merge.log`）。

後續（本卡之前就有的問題，不在本卡）：

- `pvp-solo-moves-ignored` 建置失敗。
- `assets.zh-Hant.md` 第 6 節指向的 `tests/object_fps_pvp/test_asset_catalog.py` 已不存在。
