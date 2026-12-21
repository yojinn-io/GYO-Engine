<!-- batch: 2026_12_03_gyo2_safehouse_phase1 -->
# 2026-12-03 安全屋第一期（`v8-product-expedition` 等）

Owner：任務卡（主會話開）。分支 `claude/gyo2-safehouse-phase1-e785a1`（開向 `gyo2`）。作者 Opus 5.5／high。宣告：[safehouse-phase1-declaration.zh-Hant.md](../architecture/target/v2/safehouse-phase1-declaration.zh-Hant.md)。

## 前提

1. 動工前核准：「#414 第一期核准」（HANDOFF `v8-arch-gyo2-approve-414-phase1`）。範圍照 #414（head `ce824fe24`）第 7.3 節：本卡 E1、T、S1、S4；S3 交原商人卡。
2. 開工時 `gyo2` 是 `05ec2ede5`（本分支的起點）。
3. 算力：Mac（Intel，`test` preset）；L1 三平台由 CI 跑。

## E1 遠征（`v8-product-expedition`）

### 做了什麼

- **格式**（`world/Expeditions.hpp/.cpp`）：`expeditions/expeditions.json` 列檔；每個遠征 `{version 1, id, name, legs:[{arena, mode}], after_last: first|leave}`，`mode` 是模式 id 或 `room`。`ParseExpeditionList`、`ParseExpedition`（純讀）、`ResolveExpedition`（對已安裝的 arena 與模式：arena 要已安裝；模式要已安裝或 `room`；固定模式要 `Plays` 那張 arena）。
- **內容**：`GameContent` 加 `expeditions`、`FindExpedition`、`FirstLeg(expedition, roomMode)`、`Offers(roomMode, expedition)`；`LoadGameContent` 在模式之後讀遠征（兩個同 id、讀不了、解不了都失敗，錯誤寫出檔名），最後檢查每個模式至少有一個遠征可選。
- **資料**：六張 arena 各一個一段的遠征（id、名字與 arena 相同，順序照 `maps/arenas.json`；卡片自判 E1-J1），`asset_catalog.json` 加七條。
- **Client**：`MapChoice{id, name, arena, mode}`；`ModeChoice::maps` 改成遠征（`Offers` 的那些，附第一段）；大廳、房間、單人房顯示遠征的名字（`MapText`）；建房送遠征 id；房間開始與單人開始照第一段給 `ScreenChange{map＝arena, mode, expedition}`（`GameOf`）；`GameOrigin` 帶遠征，單人房回來時照遠征選回。
- **Match**：`--expedition ID` 取代 `--arena`（E1-J3），`--mode` 是房間的模式；玩 `FirstLeg`；不能玩時退出碼 2。啟動的 log 寫 arena、模式與遠征。
- **服務**：rooms 的地圖清單讀 `expeditions/expeditions.json`；matches 帶 `--expedition`。外部協議形狀不變（`map` 欄的值是遠征 id）。
- **重複的程式收斂**：「純檔名」的檢查原本在 `Arena.cpp` 與 `Modes.cpp` 各一份，遠征會是第三份，收成 `data::PlainFileName`。
- **文件**：遊戲流程宣告修訂 10（3.3／3.4）、Gateway 交接說明的 `map` 欄與 `--content`。

### 和宣告不同的地方（實作時的判斷）

- 加了 E1-b′：以前 arena 清單空＝全部，地圖清單不會空；換成遠征後可能空。先寫成「每個模式都要有遠征」，審查 S2 指出這會讓只給段用的模式做不出來，改成「至少一個模式有遠征可選」＋Client 略過沒有遠征的模式。

- 突變 `pvp-exp-match-arena-first` 第一次存活：command 型突變沒寫 `target`，runner 沒有重建 Match。補 `target: gyo_object_fps_pvp-match`（照既有 `pvp-gw-match-bad-key`）後殺掉。`pvp-exp-arena-unchecked`、`-mode-unchecked` 第一次的替換對 `const` 迭代器賦值、編不過，改寫替換後殺掉。

### 驗證（Mac Intel，`test` preset）

- 建置：`gyo_object_fps_pvp_world_tests`、`_client_tests`、`_logic_tests`、`_core_script`、Match、Client、services，編譯警告 0（連結器只有第三方 dxc 的重複函式庫提示）。
- CTest `-R object_fps_pvp -LE network`：14/14 通過（world、logic、client 四份、core script、main、main_connect、match_mode_unknown、retired_names、Go vet／test）。
- network 標籤（只在本機）：`object_fps_pvp.match_process`、`object_fps_pvp.gateway_client` 2/2 通過（含新的 `TestTheRealMatchPlaysTheExpeditionsFirstLeg`、`TestTheRealMatchRefusesAnExpeditionItCannotPlay`）。
- 新案例：world `world: expeditions*` 6 案 126 個斷言、client `client: expeditions*` 2 案 159 個斷言，全過。
- **行為不變**：既有的大廳、房間、單人房測試（`[pvp-solo-map]`、`[pvp-gw-map]`、`[pvp-room-map]` 等以 `arenas[i].id` 寫的判定）沒有改，照過。
- 突變（D184，只跑相關的）：新的 `pvp-exp-*` 20 個＋find 在改動範圍的既有 11 個（其中 8 個的 find 跟著改寫更新），**31/31 killed**。

### 純粹 Code Review 之後

- Fable／high，blocker 0、should 7、nit 6；處理表在宣告第 1.6 節。採用 S1、S2、S4、S7、N2、N4 與 N6 的測試名；S3、S5、S6 不採用（理由在表裡）。
- 修正後：CTest `-R object_fps_pvp`（含 network）18/18；`world: expeditions*` 6 案、`client: expeditions*` 3 案全過。
- 突變重跑：`pvp-exp-*` 21 個＋既有 12 個（多了 `pvp-arena-not-again`：它的 find 隨 `ScreenChange::arena` 改名而變）**33/33 killed**。`pvp-exp-mode-skipped` 變異後是單人房／大廳索引空清單而崩潰（SIGSEGV），expect 也收「test case CRASHED」。
- L1：`d321de24d`（workflow_dispatch，run 46932316427）`L1 / linux-x64`、`windows-x64`、`macos-arm64` 三個 job 都是 success（審查修正前 `d3c28b408` 那一次已取消、不算）。

## T 訓練圖不碰存檔（`v8-product-training-no-save`）

分支 `claude/gyo2-safehouse-phase1-t`（PR #431，從 E1 合併後的 `gyo2` 開）。宣告第 2 節。

### 前提的變化

- 開工後 #422 Q2 B 合併：「換一個地方就不同」的規則由遠征段帶（場地規則層）。T 照它把段改成 `{arena, stage}`，訓練圖＝`training` 場地。
- 實作中發現三點交使用者：Q-T1（Client 怎麼知道場地）、Q-T2（`result` 與 `entry` 分不分）、Q-T3（多人何時讀「身上」）。2026-12-04 使用者在主會話：「Q-T1、Q-T2、Q-T3 都選 A」（HANDOFF `v8-arch-gyo2-safehouse-t-q1-q3`），寫進宣告第 2.3 節。
- #413 修訂 3 Q3′ 要把死亡放進場地規則：T 先定形狀（`death` 種類從共通層移到場地層，格式不變），#413 之後在 `DeathRules` 加成員、訓練場地指自己的檔。

### 做了什麼

- **場地規則層**（`world/Rules.hpp/.cpp`）：`stages/stages.json`＋`stages/<id>.json` `{version, id, rules}`；`InstalledRules::stages`；`ComposeRules(rules, end, teamRules, stage)`；讀檔時對每一種組合（隊伍規則×場地×端）檢查一個種類只在一層、必填都有。隊伍規則與場地共用 `ReadId`。digest tag `rules/9`。
- **種類**：新增 `entry{carried}`（`sim/EntryRules`，兩端必填）；`death` 移到場地；`result` 種類、`sim/ResultRules`、`rules/result_*.json` 刪除（Q-T2）。
- **遠征**：版本 3，段 `{arena, stage}`；`ResolveExpedition` 檢查場地已安裝。`pvp_training_v1` 的段是 `training`，其他五個是 `field`。
- **Match**：`WorldOptions::waitForHandIn` 拿掉，改由這一段的 `entry.carried` 決定是否等上繳；`--expedition` 的第一段帶場地，啟動 log 多寫場地。`MatchInfo::stageId`（Codec 9）、`ActiveRules::stageId`、`MismatchKind::Stage`（Q-T1）。
- **Client**：`ScreenChange::stage`、`ClientOptions::stage`、`ExpeditionChoice::{stage, soloTakesCarried}`、`GameOrigin::takesCarried`（取代 `writeBack`）。不收的場地：單人房不讀存檔、撤離不寫、不上繳、離開不寫死亡數與結果。多人的「身上」在第一次上繳時讀（Q-T3；`EnterGame` 只產生 `request`）。場地不同時照 Match 的場地重建，`entry` 留著。`SettleSoloGame`／`SettleMultiGame` 的寫回參數與還原分支拿掉。
- **文件**：遊戲流程宣告修訂 13；安全屋宣告第 2.3～2.7 節。

### 和宣告不同的地方（實作時的判斷）

- 第一次跑相關突變時有 5 個舊突變（`sv-result-not-in-digest`、`sv-result-rules-not-given`、`sv-settle-no-write-back-restores-refused`、`sv-settle-no-write-back-no-record`、`sv-solo-record-only-written-back`）survived 或 build_failed：它們守的是 Q-T2 拿掉的路，實作時漏刪。刪除，記進宣告第 2.7 節（共 16 個）。
- `pvp-train-client-hands-in` 第一次是 wrong_failure：Client 在訓練圖上繳時，Match 不收也不記待收，原有的判定（Match 的待收清單空、Match 上的物品 0）看不到；失敗出在後面的「離開畫面」。加一條直接觀測「Client 沒讀身上的清單」（`EntryCarried::items` 空，`[pvp-train-client-no-hand-in]`）後 killed。

### 驗證（Mac Intel，`test` preset）

- 相關突變（D184：新的 15 個＋find 在改動範圍或殺它的測試被改的既有突變）：第一次 104 個，98 killed、5 個是該刪的舊突變（上一節）、1 個 wrong_failure；處理後該突變單獨重跑 killed。
- CTest `-R object_fps_pvp`（含 network）：19/19 通過（cpu 11、go 2、gpu 2、network 4）。
- 新案例：world `world: stages*` 3 案、`world: entry*` 3 案、`world: training*` 1 案、`world: expeditions*` 改寫；client `client: training*` 2 案、場地重建 1 案，全過。
- 合併 `origin/gyo2`（`2bb004770`，帶進 #415、#416、#427 等）後：建置無警告；CTest `-R object_fps_pvp` 19/19；gyo2 新加、落在 T 也改過的 `PvpWorld.cpp` 的 9 個突變（空擊、撿取）9/9 killed。
- L1：`44ed3cea2`（run 47367767141）linux-x64、windows-x64 success；macos-arm64 是 runner 一直排不到而取消（GitHub 容量不足），不算。審查修正後重新 dispatch。

### 純粹 Code Review 之後

- Fable／high（只給 git 範圍 `2bb004770..44ed3cea2`），12 條；處理表在宣告第 2.8 節。
- 採用：1a（訓練圖多人入座後離開要通知 Match：改走離開頁、不寫存檔、送 `LeaveMatch`）、1b（不收的場地上 Match 結束玩家時 Client 回大廳）、10（不收的場地 Match 不收也不回上繳，刪掉 #404 的「不等上繳時把上繳當 entry」分支）、9（`OtherRules()`）、11（designated initializer）、5 的一部分（拿掉沒人設的 `ClientOptions::stage`；digest 測試改用 `FindStage`）。
- 第 2 條先試審查的第一案（World 在不收的場地忽略 `WorldOptions::carried`、預設場地改成 field）：world 31 案、client 42 案失敗，因為這些測試的通用夾具是「Match 立刻入座、清單由程式給」，任何出貨場地都給不出。撤回，改採第二案：規則的意思收窄成「這個場地從存檔拿身上的東西」，程式給的清單不歸它管；說明改寫，訓練圖的 world 測試改成照 Match 程式不給清單。
- 修正中的突變：相關 35 個第一次 33 killed。`pvp-train-leave-writes`（離開時寫死亡數）與新的 `pvp-train-leave-writes-save` 存活：訓練圖測試在 Client 開始遊玩前就殺死玩家，Client 沒記到死亡、寫進去的是 0，存檔位元組不變。改成等 `playing` 之後才殺（和既有測試同一寫法），結算那案也死一次；並拿掉訓練圖結算分支多設的 `settled`（`request.next` 已經擋住重複；`settled` 讓 `WriteDeathsOnLeave` 跳過、遮住「不收的場地不寫」的判斷）。處理後全殺。
- 修正後：建置無警告；CTest `-R object_fps_pvp`（含 network）19/19；`client: training*` 3 案、`world: training*` 1 案全過。
- L1 `bfbda0a3e`（run 47389517003）：windows-x64、macos-arm64 success；linux-x64 在警告比較失敗：GCC 對 `ExpeditionChoice` 的 designated initializer 省略的成員報 `-Wmissing-field-initializers`（clang 不報）。照 `ScreenChange` 的寫法給成員加 `{}`。
- L1 `52ab1b858`（run 47399191137）：`L1 / linux-x64`、`windows-x64`、`macos-arm64` 三個 job 都是 success。T 完成，等使用者在主會話說「合併」。
- 跟上 gyo2（#418、#435 合併後）：一般 merge `origin/gyo2`（`dda0bc18e`）。衝突只有 `games/object_fps_pvp/docs/mutations.json`，照 id 三方合併：這條線刪 16、加 19、改 15，gyo2 加 72、改 21，沒有同一 id 兩邊都改或一邊刪一邊改；合併後 774 個，每個 `find` 在原始碼都唯一命中。
- 合併後：建置無警告；CTest `-R object_fps_pvp`（含 network）19/19；相關突變 89 個（這條線新增或改過的 34 個，加上 gyo2 新增或改過、`file` 落在兩邊都改過的原始檔的 55 個）全殺；L1 `dda0bc18e`（run 47424619134）三個 job 都是 success。

## S1 安全屋基礎（`v8-product-safehouse-base`）

分支 `claude/gyo2-safehouse-phase1-s1`（從 T 合併後的 `gyo2` `03de4c099` 開）。宣告第 3 節。

### 做了什麼

- **規則**：場地的選填種類 `harm{players_take_damage}`（`sim/HarmRules`）、隊伍規則的選填種類 `teammates{friendly_fire}`（`sim/TeammateRules`），兩個都進 `rulesDigest`（tag `rules/10`）；沒寫＝受傷、有友傷（現在的行為）。出貨的 `field`、`training` 明寫受傷，新場地 `safehouse` 不受傷、不收「身上」；`survival` 明寫有友傷。`MovePlayers` 的落下傷害、`JudgeShots` 射中玩家照它們（不受傷或沒有友傷時，射擊照樣碰到玩家、記在射手的 `ShotRecord`，傷害 0、不記 `HitRecord`）；掉出地圖照舊死亡。
- **scene 的三種物件**（`world/Fixtures`）：`merchants`、`stash`、`deploy`，同一個形（立在地上的盒子、`Interactable`、碰撞體）、各自一個元件；`sceneDigest` 收盒子與商人 id，不收顏色。scene 格式文件第 3、6.1 節。
- **全員出發**：權威端的 `CountDepartures`（`JudgeInteractions` 之後）數連線中的玩家有幾人在出發口按了 E（保留座位中的不算），寫在每個出發口的 `DeployState`（複製到 Client）；全員按了 → `LegEnd`。Match 的 `EndLeg` 對每個玩家寫 `EndRound`，走既有的 `SettleRounds`。單人：Client 的 `EndSoloLeg` 照撤離的結算（`EndSoloGame`，從 `Evacuate` 抽出來共用）回單人房。
- **Client**：快照帶三種物件（`FixtureSnapshot`）與 `legEnded`；Frame World 畫成盒子（`client/FixtureView`），出發口的提示「[E] 出発する（r/n 人）」。
- **資料**：arena `safehouse_team`（初稿，來源在主 checkout `build/art-source/object_fps_pvp/maps/safehouse_team.*`）、它的 scene（商人 301、倉庫箱 401、出發口 501）、遠征 `safehouse_team`（「セーフハウス」，清單最後）。
- **文件**：scene 格式、遊戲流程宣告修訂 14、安全屋宣告第 3 節（含 3.6 改判定的檢證）。

### 和宣告不同的地方（實作時的判斷）

- `harm`、`teammates` 先照宣告做成必填，跑測試時 16 個 world 測試失敗（測試自己寫的隊伍規則與場地沒有這兩個種類）。改成選填、沒寫＝現在的行為（AGENTS §1.10「既定值方便」），宣告 S1-J2、J3 跟著改。
- 遠征 id 由宣告的 `safehouse` 改成 `safehouse_team`：既有測試「出貨的遠征＝arena，id 相同」（E1-J1）照舊成立；名字照樣是「セーフハウス」。
- 外牆由 3 m 加高到 6 m（S1-J8）。
- 突變 `pvp-safe-deploy-not-once` 改名 `pvp-safe-deploy-toggles`：守的是「再按一次不取消」。
- 既有測試改了三處出貨內容的斷言（場地 3 個、arena 7 張、遠征的場地），記在宣告 3.6。

### 驗證（Mac Intel，`test` preset）

- 相關突變（D184：新的 `pvp-safe-*` 19 個，加上 find 落在改動範圍的既有 4 個：`pvp-kill-height-ignored`、`sv-solo-carried-not-seen`、`ks-seat-rules-optional`、`ks-seat-required-solo`）：第一次 22/23。存活的 `pvp-safe-fixture-color-in-digest` 手動套用時測試會失敗；原因是目錄的 `cases` 帶逗號，doctest 的 `-tc` 把逗號當分隔符，一案也沒選到。`cases` 改成不帶逗號後單獨重跑 killed：23/23。
- CTest `-R object_fps_pvp`（含 network）：19/19 通過；全量建置無警告。
- 新案例：world `SafehouseTests.cpp` 14 案、client `client: safehouse*` 2 案，全過。
- 主會話確認既有測試三處出貨內容的斷言不算改判定（HANDOFF `v8-arch-gyo2-safehouse-s1-shipped-asserts`）。

### 純粹 Code Review 之後

- Fable 5.2／high（只給 git 範圍 `03de4c099..e06088e66`），12 條，沒有確定的 bug；處理表在宣告第 3.7 節。
- 採用或部分採用：
  - `LegEnd` 只留 `ended`，`EndLeg` 每一步對還在的玩家寫 `EndRound`。
  - 傷害判斷抽成 `LandingHurts`、`ShotHurtsPlayers`，`JudgeShots` 的紀錄只寫一次。
  - 三種物件加進 `GatherOccluders`。
  - Match 不送時清掉出發口的人數（新突變 `pvp-safe-prompt-stale`）。
  - 規則表加 `kNoEnd`。
  - 出發口的機制測試改用測試自己的 scene，並補三個分支的測試。
- 修正後：相關突變 32 個（`pvp-safe-*` 20 個，加上 find 落在這次改動範圍、或守遮擋的既有 12 個）32/32 killed；S1 測試 world 16 案、client 2 案全過。
- L1 `f4e0c175f`（run 47455522803）：`L1 / linux-x64`、`windows-x64`、`macos-arm64` 三個 job 都是 success（修正前 `e06088e66` 那一次已取消、不算）。S1 完成，等使用者在主會話說「合併」。

### 跟上 gyo2（#438、#439）

- #441 和 gyo2 衝突（主會話用 `git merge-tree` 先試出來）：#439 把排序目標換成型別標記（`K::OrderTarget` 只收帶 `kName` 的型別，不收字串），並用 `kInSummary = false` 取代空的 `HashValue`；#438 是游標規則。fetch 後一般 merge `origin/gyo2`（`3c82e6c8c`），不 rebase。
- 衝突兩檔（`ClientWorld.cpp`、`PvpWorld.cpp`）照 #439 的寫法解；S1 自己的排序目標也一起換成型別標記：
  - `EndLeg` 排在 `SettleRoundsSystem{}` 之前；`EndSoloLeg` 排在 `EvacuateSystem{}` 之後。
  - `kPromptDeploy` 改成 `PromptDeploySystem`（`FixtureView.hpp`），`ShowHud` 排在它之後；`PromptDeploy` 排在 `PromptPickupsSystem{}` 之後。
  - `CountDepartures` 排在 `JudgeInteractionsSystem{}` 之後。
  - `ShownFixture`（Frame World 的畫面副本）改成 `kInSummary = false`，拿掉空的 `HashValue`。
- 補一個 S1 的漏洞：S1 改了 `MovePlayers` 的落下傷害那一行（加 `LandingHurts`）和單人的結算（抽出 `EndSoloGame`），既有突變 `pvp-landing-unhurt`、`pvp-world-damage-ignored`、`pvp-world-landing-default-gravity`、`pvp-train-solo-writes` 的 `find` 從那時起就對不上程式（合併基點與 gyo2 上都對得上），S1 的相關突變沒有把它們算進去。`find`／`replace` 改成現在的程式，各自守的性質不變；這次一起跑、全殺。
- 驗證：建置無警告；CTest `-R object_fps_pvp`（含 network）19/19；相關突變 35 個（`pvp-safe-*` 20 個；兩邊都改過的檔案裡、任一邊新增或改過的 11 個；上面 4 個）35/35 killed。新 head 的 L1 待結果。

## S4 倉庫頁（`v8-product-stash-ui`）

分支 `claude/gyo2-safehouse-phase1-s4`（從 S1 #441 合併後的 `gyo2` `d42c9b0ef` 開，含 #411 商人）。宣告第 4 節（S4 的前提、自判、範圍、判定在動工時寫）。

### 做了什麼

- **搬動**（`client/Stash`）：`PutAway`（身上 → 倉庫：整件連狀態加到倉庫最後，用 `StashOf`，它從 `Save.cpp` 的內部函式公開出來）、`TakeOut`（倉庫 → 身上：照 `PlanPickup`，放得下多少搬多少，剩的留在倉庫；不認得、狀態不合 `PlanInstance`、沒格、沒空間 → 不搬、帶原因）；`PutAwayInSave`、`TakeOutOfSave` 讀一次、有搬才寫一次。
- **共用**：商人 `GiveOffer` 的「存檔的身上 → `HeldEntry` → `PlanPickup` → 改副本」抽成 `CarriedPlacer`（S4-J4），商人與倉庫都用；`OpenTalk` 與 `OpenStash` 共用 `PressedAt`，兩種提示共用 `PromptAt`。
- **Client**：提示「[E] 倉庫を開く」（`PromptStash`）、`OpenStash`、`GamePage::Stash`、canvas `stash`（兩個清單、各自 ▲／▼、「預ける」「取り出す」「戻る」、結果行；清單最多畫 5 列，選的那列在內）、`EnterStash`、`StashActions`（每次搬動後重讀存檔；收「身上」的一段說「ここでは使えません」、不搬）。
- **測試支援**：`SaveFolder` 從 `MerchantTests.cpp` 搬到 `client/SaveFolder.hpp`，商人與倉庫的測試共用；client 測試的 `OfferLines` 改成呼叫通用的 `ListLines`。
- **文件**：本宣告第 4 節、遊戲流程宣告修訂 16（`GamePage::Stash`）。

### 和宣告不同的地方（實作時的判斷）

- 宣告 4.1 的例子原寫「一疊 120 發」，出貨的釘子一疊是 60 發，寫宣告時就改正了。
- `PlanPickup` 有空格時把剩下的整疊放進那一格、不看疊的上限；倉庫裡超過一疊上限的件由 `PlanInstance` 擋下（S4-J3 的「狀態不合」），不會在身上變成超過上限的一疊。
- 既有突變的 `find` 搬移 8 個（宣告 4.6）；`mc-give-unseen-stacks` 不能照原樣搬（刪 `held_` 的建立在共用類別裡會越界），改成 `PlanPickup` 收到空的 `held`，意思相同。

### 驗證（Mac Intel，`test` preset）

- 新案例：`StashTests.cpp` 5 案（純函式）、client `client: stash: …` 5 案（單人開頁、搬動、▲▼、讀不了、收「身上」的一段、多人），全過；商人的 16 案照過。
- 相關突變 56 個（`pvp-stash-*` 13 個；搬過位置的商人突變 8 個；`file` 是 `Merchants.cpp`、`CarriedPlacer.cpp`、`Stash.cpp`、`FixtureView.cpp`、`Save.cpp`，或 `ClientWorld.cpp` 裡守商人頁的既有突變）56/56 killed。
- 全量建置無警告；CTest `-R object_fps_pvp`（含 network）19/19。
- 寫測試時的一個錯：`CHECK_MESSAGE(a == std::vector<…>{x, y}, …)` 的逗號被巨集當成參數分隔，條件包上括號。

### 純粹 Code Review 之後

- Fable 5.2／high（只給 git 範圍 `d42c9b0ef..54ece6807`），12 條，正常流程沒有確定的 bug；處理表在宣告第 4.7 節。
- 採用或部分採用：
  - F1：結果訊息與清單只從那次搬動的結果來（`StashMove::item`、頁面直接用 `moved->save`），不再用頁面的快取；頁面開著時存檔被改掉，舊程式的 `count - left` 會下溢。client 測試加 `[st-page-behind]`。
  - F4：讀 → 改 → 有變才寫收成 `RewriteSaveIf`，`RewriteSave`、商人、倉庫都走它。
  - F7：`PickupRefusal` 的對應改成 `switch`。
  - F10：`StashOf` → `AddToStash`。
  - F11：▲▼ 的 `step` 改傳方向。
- 轉主會話（不在本批改）：F2 清單捲動是 Engine UI 清單元件的機制；F3 收「身上」的一段要不要在提示或開頁時就擋；F6 頁面拆檔；F8 內容更新後倉庫裡不合規則的件怎麼處理。
- 新突變 3 個：`pvp-stash-moved-whole`、`pvp-stash-no-slot-said-no-room`、`sv-rewrite-if-writes-anyway`；跟著程式改 `find` 的 13 個（宣告 4.7 末）。
- 修正後：相關突變 59 個（審查前的 56 個，加上新的 3 個；`Save.cpp`、`Stash.cpp`、`Merchants.cpp`、`CarriedPlacer.cpp` 的突變全在內）59/59 killed；倉庫 11 案、商人 16 案全過；全量建置無警告；CTest `-R object_fps_pvp`（含 network）19/19。
- L1 `0af239a40`（run 47534199843）：windows-x64、macos-arm64 success；linux-x64 的測試全過，但「和基準比對編譯警告」失敗：GCC 對 `StashTests.cpp` 的指定初始化（`SaveEntry{.request = …, .where = …}`）報 `-Wmissing-field-initializers`（本機 Clang 不報；S4 初版就有）。改成和其他測試一樣依位置寫齊欄位。
- L1 `2550710c4`（run 47540009233）：`L1 / linux-x64`、`windows-x64`、`macos-arm64` 三個 job 都是 success。S4 完成，等使用者在主會話說「合併」。

### 跟上 gyo2（#432 I4-data）

- 使用者 2026-12-06 對 #448 說了「合併」；主會話交代合併前先把剛合進 gyo2 的 #432（存檔第 2 版、「身上」是樹，`4323a55ce`）merge 進來。fetch 後一般 merge `origin/gyo2`，不 rebase。
- 衝突兩檔：`Save.cpp`（收 #432 的 `SplitRefused`／`StashAll`，`StashAll` 改呼叫本線的 `AddToStash`，它帶上 `contents`，等於 #432 的 `StashOf`）、`mutations.json`（`sv-settle-stashes-entered` 收 #432 的寫法）。
- 倉庫頁照樹寫（宣告 4.8 的 S4-J7～J9）：
  - 預ける：容器連內容整件進倉庫。
  - 取り出す：`CarriedPlacer::Place` 多收那件的內容，放進新佔的格；內容不在這裡檢查，下次進場由 `PlanCarried` 處理。
  - 不是容器卻帶內容 → `BadState`（和 `PlanCarried` 一致）。
  - 「身上」已有的容器取出別的件時照原樣留下。
- 兩邊的規則沒有矛盾（I4-data 4.5、4.9「整件、不拆」和 S4-J1「整件連同狀態」一致），沒有停。
- 改指 `find`：`mc-give-contents-dropped`（#432 的，複製「身上」那一行在本線的 `CarriedPlacer` 建構子）、`pvp-stash-put-loses-state`、`pvp-stash-moved-whole`。新突變 4 個（`pvp-stash-put-drops-contents`、`-take-drops-contents`、`-placer-drops-contents`、`-take-contents-unchecked`），新測試 `[st-contents]` 與「a box holding items」。
- 驗證：全量建置無警告；`ctest -L "cpu|shader"` 295 個中 293 過，`gyo_os_tests`、`os.wake_fallback` 在 `-j6` 下逾時（60 s），單獨重跑兩個都過（約 0.5 s），和本次改動的檔案無關；相關突變（D184：新的、`find` 在 `Save.cpp`／`Stash.cpp`／`CarriedPlacer.cpp`／`Merchants.cpp`、殺它們的倉庫測試改過的）56/56 killed。
- L1 `675961c19`（run 47603493814）：`L1 / linux-x64`、`windows-x64`、`macos-arm64` 三個 job 都是 success。
