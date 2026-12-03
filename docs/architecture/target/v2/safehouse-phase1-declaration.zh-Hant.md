# 事前宣告：安全屋第一期——E1 遠征、T 訓練圖不存檔、S1 安全屋基礎、S4 倉庫頁（`v8-product-expedition` 等）

任務卡（安全屋第一期）2026-12-03。作者 Opus 5.5／high。一條功能線、一個 PR（基底 `gyo2`）。

**動工前核准**：HANDOFF `v8-arch-gyo2-approve-414-phase1`（使用者本人在主會話：「#414 第一期核准」）。核准的是 #414 研究（head `ce824fe24`，修訂 5＋D5）第 7.3 節第一期的 T、E1、S1、S3、S4；本卡做 E1、T、S1、S4，S3 交原商人卡（#411）。各批的範圍、不碰、判定以 #414 第 7.3 節為準；本份只把判定寫成測試與突變，不重開決定點。

依據：#414 `docs/architecture/target/v2/research/safehouse-prep-phase-research.zh-Hant.md`（第 6.1～6.4、7、11.5、11.6 節）；gyo2 `05ec2ede5`（分支點）。

---

## 現況

（本節是這條線的持續記錄；每批開始、里程碑、停下時更新。）

| 批 | 狀態 | 備註 |
|---|---|---|
| **E1** `v8-product-expedition` | **完成**（先合併，等使用者在主會話說「合併 #421」，HANDOFF `v8-arch-gyo2-421-e1-before-422`） | 純粹 Code Review 已處理（第 1.6 節）；相關突變 33/33；L1 三平台 success（`d321de24d`，run 46932316427）；紀錄在 [dev_log](../../../dev_logs/2026_12_03_gyo2_safehouse_phase1.zh-Hant.md) |
| **T** `v8-product-training-no-save` | 等 #404 合併（停在這裡） | #404 仍是 draft（2026-12-03 查，head `2d1fcc619`）；S1 要用 T 的 `entry` 規則，所以 S1、S4 也等。**範圍有變**（主會話轉告，HANDOFF `v8-arch-gyo2-map-is-map-q1-q6`）：#422 Q2 選 B，訓練圖的「不存檔、無限重生」由遠征段的場地規則 `stages/training.json` 帶，實作放在 T；段的欄位由 #422 從 `{arena, mode}` 改成 `{arena, stage}`。T 開工前先讀 #422 宣告（`claude/gyo2-map-is-map`）確認場地規則的形狀，再改寫本份的 T 一節 |
| **S1** `-safehouse-base` | 等 E1、T | Goxel 圖未到，先用初稿 |
| **S4** `-stash-ui` | 等 S1 | — |

---

## 1. E1 `v8-product-expedition`：遠征的格式、房間選遠征、只跑第一段

### 1.1 遊戲的例子

小林在大廳建房，模式「核心 PvP」、地圖「pvp_corners_v1」；按開始，進的就是 corners，和現在一模一樣。差別在背後：房間的「地圖」現在是一個**遠征**（`expedition`），`pvp_corners_v1` 這個遠征只有一段：`{arena: pvp_corners_v1, mode: room}`（mode＝房間選的模式）。Match 收到 `--expedition pvp_corners_v1 --mode core_pvp`，玩第一段＝corners＋核心 PvP。單人房也一樣：清單列的是遠征，「開始」玩第一段。

### 1.2 前提與自判

| # | 前提／判斷 | 出處 |
|---|---|---|
| E1-P1 | 遠征是遊戲的資料（不是 Engine 機制）；格式照 #414 第 6.4.4 節：`expeditions/expeditions.json` 列檔，每個遠征一個檔 `{version 1, id, name, legs:[{arena, mode}], after_last: first\|leave}`；`mode` 是模式 id 或 `room` | #414 6.4.1、6.4.4；D14 A、D16 A、D17 A |
| E1-P2 | 房間的 `map` 值＝遠征 id；外部協議形狀不變、不升版（Client 與服務同一個 commit 建） | D17 A；#414 第 8 節 Gateway 一列 |
| E1-P3 | 核心 PvP 不留特例路徑：和訓練圖同形（一段的遠征、`mode: room`） | #414 第 11.6 節（主會話判） |
| E1-P4 | 換段不在本批：Match 與 `Solo` 槽只跑第一段；`after_last` 本批只讀、只驗值（一段的遠征結束＝現在的行為：撤離回大廳／單人房） | #414 第 7.3 節 E1 |
| **E1-J1**（卡片自判） | **現有六張 arena 各做成「id 與 arena 相同、順序與 `maps/arenas.json` 相同」的一段遠征，`name` 也先用 arena id**。理由：房間的 `map` 值、大廳與房間畫面的字、單人房與大廳的預設（第一個）都和現在相同，「行為不變」可由既有測試原樣通過來驗；名字（`name`）是產品文字，使用者之後要改只改資料檔。#414 例子裡的 `training` 只是提案（「細節由遠征批定」） | — |
| **E1-J2**（卡片自判） | **安全屋一段的遠征在 S1 才加**：#414 第 7.3 節 E1 寫「加一段的安全屋遠征（S1 才有內容）」，但遠征讀取會檢查 arena 與模式已安裝（照模式檔的寫法），E1 時還沒有安全屋 arena 與模式，檔放進來就讀不起來。改成 S1 和安全屋 arena、模式同一個變更加 | — |
| **E1-J3**（卡片自判） | `--arena` 從 Match 拿掉、由 `--expedition` 取代（#414：「取代 `--arena`」）；只留一條路。手動起 Match 時用一段遠征的 id，結果和以前的 `--arena` 相同（E1-J1） | #414 6.4.4 |
| **E1-J4**（卡片自判） | 遊戲畫面（`SoloGame`、`MultiGame`）照舊收「這一段的 arena＋模式」（`ScreenChange::map`、`mode`），另加 `ScreenChange::expedition`（房間選的遠征）。理由：第二期 Client 要跟著 Match 換段（Match 說 arena 與模式，Client 不讀順序），遊戲畫面本來就要能直接收 arena＋模式；第一段由房間畫面照遠征算出來（只是開局前的猜測，Match 說的才算，和現在相同） | #414 3.3「Client 不讀遠征的順序」 |
| **E1-J5**（卡片自判） | 一個模式「能玩」的遠征＝遠征裡每一段 `mode: room` 的 arena，那個模式都 `Plays`；固定模式的段在讀檔時就檢查 `Plays`。大廳與單人房的模式→地圖清單照這個算；全部經 `GameContent` 的一個問法（和 `Plays` 一樣是「每個選擇都問的那一處」） | 照 `[pvp-mode-plays]` 的做法 |

### 1.3 範圍與不碰

**範圍**：

- 新檔 `world/Expeditions.hpp/.cpp`：`ParseExpeditionList`、`ParseExpedition`、`LoadExpeditions`；`GameContent` 加 `expeditions`、`FindExpedition`、`Offers(mode, expedition)`、`FirstLeg(expedition, roomMode)`。`LoadGameContent` 讀它（模式之後）。
- 資料：`assets/object_fps_pvp/expeditions/expeditions.json` 與六個一段的遠征檔；`asset_catalog.json` 加條目。
- Client：`ModeChoice::maps` 改成遠征（`{id, name}`）；大廳、房間、單人房顯示遠征的 `name`；房間與單人房按開始時算第一段；`ScreenChange::expedition`；`GameOrigin` 帶遠征，單人房回來時照遠征選回。
- Match：`--expedition ID`（預設第一個遠征）取代 `--arena`；`--mode` 是房間選的模式。
- 服務（Go）：rooms 的地圖清單從 `expeditions/expeditions.json` 讀（`installedMaps`）；matches 起 Match 帶 `--expedition`（`local.go`）。
- 測試支援：`ContentFolder` 寫 arena 時同時寫一段的遠征（測試的輸入資料，判定不變）。
- 文件：遊戲流程宣告第 3.4 節的房間與單人房一列、Gateway 交接說明的 `map` 欄。

**不碰**：換到下一段（E2）；安全屋的模式、arena、scene 組（S1）；結算；#404 的檔（存檔、`waitForHandIn`）；外部協議的形狀。

### 1.4 判定、測試、突變

測試標籤 `[pvp-exp-…]`；突變 id `pvp-exp-…`（`games/object_fps_pvp/docs/mutations.json`）。

| 判定 | 測試（外部可觀察） | 突變（D184：新的＋find 在改動範圍的） |
|---|---|---|
| E1-a 遠征清單與遠征檔照格式讀；每種錯一案，錯誤寫出檔名與哪一欄 | `world: expeditions: a list and its files read…`、`…a file that says … does not load`：清單版本不是 1、不是純檔名、空清單；檔：缺欄、版本、id 長度、`legs` 空、段缺 `arena`／`mode`、`after_last` 不認得 | `pvp-exp-empty-legs`（拿掉空 `legs` 的檢查）、`pvp-exp-after-last-any`（不認得的 `after_last` 也收） |
| E1-b 讀取檢查段的 arena 已安裝、模式已安裝或是 `room`、固定模式 `Plays` 那張 arena、兩個遠征同 id | 同上：`no installed arena`、`no installed mode`、`does not play`、`another installed expedition` | `pvp-exp-arena-unchecked`、`pvp-exp-mode-unchecked`、`pvp-exp-fixed-plays-unchecked`、`pvp-exp-same-id` |
| E1-b′ 至少有一個模式的房間有遠征可選，否則讀取失敗；沒有遠征可選的模式不列成房間的模式（只在自帶模式的段裡玩）。實作時補的判定，審查 S2 後改成現在的形（第 1.6 節） | `…or none a room can choose, does not load`：只給段用的模式照常讀進、全部模式都沒有遠征時失敗；`client: expeditions: a mode no expedition is offered to…` | `pvp-exp-mode-unoffered`、`pvp-exp-mode-skipped` |
| E1-c 出貨的遠征：六個，順序與 id 和 `maps/arenas.json` 相同，每個一段 `mode: room`、`after_last: leave` | `world: expeditions: the shipped ones are the arenas, one leg each, in their order` | （資料；讀取的突變已涵蓋） |
| E1-d 一段：`room` 段用房間的模式，固定段用自己的模式（`Leg`）；房間能不能選這個遠征只問 `Offers`（Client 的清單與 Match 的啟動同一個問法） | `world: expeditions: a leg plays its own mode or the room's…`（用自己寫的遠征：id 和 arena 不同、一個固定模式段） | `pvp-exp-room-leg-own-mode`（`room` 段不用房間的模式）、`pvp-exp-offers-ignores-plays` |
| E1-e 大廳與單人房：一個模式的地圖清單＝它 `Offers` 的遠征，顯示遠征的 `name`；開始時遊戲畫面收第一段的 arena 與模式、`expedition`＝選的遠征；單人中止回來選回同一個遠征 | `client: expeditions: the single player's room lists the expeditions …`（自己的內容：遠征 id／name 與 arena 不同，第一段是固定模式） ；`client: expeditions: a started room plays its expedition's first leg` | `pvp-exp-solo-map-is-expedition`（單人開始把遠征 id 當 arena）、`pvp-exp-solo-leg-mode-ignored`（固定模式段用了房間的模式）、`pvp-exp-room-map-is-expedition`（多人同上）、`pvp-exp-lobby-made-by-arena`（建房送第一段的 arena）、`pvp-exp-solo-back-by-arena`（中止回來照 arena 找）、`pvp-exp-solo-name-not-shown`／`-lobby-name-not-shown`／`-room-name-not-shown`（顯示 id 不顯示名字） |
| E1-f Match：`--expedition` 玩第一段；沒裝的遠征、或房間的模式沒有被提供這個遠征（`Offers`），退出碼 2；`--arena` 不再收 | Go `process_test`（CTest `object_fps_pvp.match_process`，label network，只在本機）：`TestTheRealMatchPlaysTheExpeditionsFirstLeg`、`TestTheRealMatchRefusesAnExpeditionItCannotPlay`（沒裝的遠征；房間的模式不玩第一段） | `pvp-exp-match-arena-first`（Match 不照遠征、玩第一張 arena） |
| E1-g 服務：rooms 的地圖清單是遠征 id；matches 帶 `--expedition` | Go：`TestTheRoomsOfferTheContentsExpeditions`（自己的內容：遠征 id 和 arena 不同）；`main_test` 讀出貨的清單；`local_test` 的命令列 `--expedition pvp_corners_v1` | `pvp-exp-gw-maps-from-arenas`（清單讀 arena）、`pvp-exp-gw-match-arena-flag`（帶 `--arena`）、既有 `pvp-gw-match-no-mode` 重跑 |
| E1-h **行為不變**：既有的核心 PvP、訓練、大廳、房間、單人房測試原樣通過（不改判定） | 既有測試（`[pvp-solo-map]`、`[pvp-gw-map]`、`[pvp-room-map]` 等以 `arenas[i].id` 寫的判定） | 既有突變中 find 落在改動範圍的重跑：`pvp-solo-start-ignored`、`pvp-solo-map-ignored`、`pvp-solo-map-not-cycled`、`pvp-solo-mode-not-first`、`pvp-solo-map-not-kept`、`pvp-map-not-carried`、`pvp-room-map-not-shown`、`pvp-room-mode-not-played`（改到 `GatewayScreen.cpp` 的 `GameOf`）、`pvp-mode-not-followed`、`pvp-gw-start-ignored`、`pvp-gw-match-no-mode`。其中 8 個的 find 因改寫而變，跟著更新 find（id、what、cases、expect 不變） |

### 1.5 停止條件

- 既有測試的判定要改才過（不是輸入資料）→ 停，回報（違反「行為不變」或 E1-J1 的前提）。
- 核心 PvP 的權威 digest 或 `rulesDigest` 變了 → 停（遠征不進任何 digest）。
- 要動外部協議形狀或 #404 的檔 → 停。
- 估時 6～9 h（#414）；超過 1.5 倍（13.5 h）停下回報。

### 1.6 純粹 Code Review 的處理

Fable／high（`pure-code-reviewer`，只給 git 範圍 `05ec2ede5..2c0480953`）。blocker 0、should 7、nit 6。

| # | 指出 | 處理 |
|---|---|---|
| S1 | 「這個模式的房間能不能選這個遠征」Client 用 `Offers`、Match 只看第一段，兩條規則；`FirstLeg` 的 optional 在 Client 靠斷言 | **採用**：Match 也問 `Offers`；`FirstLeg` 換成不回 optional 的 `Leg(expedition, leg, roomMode)`；斷言拿掉 |
| S2 | 「每個模式都要有遠征可選」把大廳的需求釘進讀檔，讓「只給某一段用的模式」做不出來 | **採用**：拿掉；Client 建模式清單時略過沒有遠征的模式；讀檔只要求至少一個模式有遠征可選（Match 與 Client 都需要至少一組能玩） |
| S3 | `after_last` 與第二段以後只讀不用、卻是必填 | **不採用**：格式由已核准的 #414 第 6.4.4 節定（多段也照格式檢查）；`after_last: leave` 在 S1 的「全員開門」接上，`first` 與換段在第二期 E2 |
| S4 | fallback 把遠征 id 當 arena；「map」指三樣東西 | **採用**：fallback 的 arena 留空（Client 自己的，由 Match 說）；`ScreenChange::map`→`arena`，`MapChoice`→`ExpeditionChoice`，`ModeChoice::maps`→`expeditions`，`MapText`→`ExpeditionName`。「map」只留在畫面文字與 Gateway 的欄位 |
| S5 | 段自帶模式時，房間畫面顯示的仍是房間的模式 | **不採用（交 S1）**：出貨的內容裡沒有這種遠征；第一個是 S1 的安全屋遠征，房間畫面怎麼顯示由 S1 一起定 |
| S6 | Go 的 `installedMaps` 是第二個解析器，id 規則比 C++ 鬆 | **不採用**：arena、模式也是同一個形狀（舊有），要收斂是跨範圍的事；記為後續 |
| S7 | 第三份清單解析、載入迴圈直接寫在 `LoadGameContent` | **採用**：`data::ParseFileList`（arena、模式、遠征三份共用，錯誤字串不變）；`LoadExpeditions` 和 `LoadModes` 同形；讀檔的 `ReadText` 兩份收成 `world/ContentText` |
| N1 | `room` 和模式 id 同一個命名空間 | 不採用（#414 的格式；記為後續） |
| N2 | `GameOf` 回半成品的 `ScreenChange` | **採用**：`ChoiceOf` 回 `ExpeditionChoice`，呼叫端組 `ScreenChange` |
| N3 | `FirstLeg` 的名字、`64` 寫死 | 前者隨 S1 解決；後者是舊寫法照舊 |
| N4 | 兩個 `MapText` | **採用**：單人房的改名 `MapLine` |
| N5 | `ResolveExpedition` 自己找 arena 與模式 | 不採用（標頭層次） |
| N6 | 測試名過時；ContentFolder 的副作用；log 分不出 arena 與遠征；寫死的 port | 測試名改了；其餘照舊（出貨的遠征與 arena 同 id 是 E1-J1 的選擇） |
