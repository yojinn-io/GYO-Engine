# 事前宣告：安全屋第一期——E1 遠征、T 訓練圖不存檔、S1 安全屋基礎、S4 倉庫頁（`v8-product-expedition` 等）

任務卡（安全屋第一期）2026-12-03。作者 Opus 5.5／high。一條功能線、一個 PR（基底 `gyo2`）。

**動工前核准**：HANDOFF `v8-arch-gyo2-approve-414-phase1`（使用者本人在主會話：「#414 第一期核准」）。核准的是 #414 研究（head `ce824fe24`，修訂 5＋D5）第 7.3 節第一期的 T、E1、S1、S3、S4；本卡做 E1、T、S1、S4，S3 交原商人卡（#411）。各批的範圍、不碰、判定以 #414 第 7.3 節為準；本份只把判定寫成測試與突變，不重開決定點。

依據：#414 `docs/architecture/target/v2/research/safehouse-prep-phase-research.zh-Hant.md`（第 6.1～6.4、7、11.5、11.6 節）；gyo2 `05ec2ede5`（E1 的分支點）。T 起另照 #422 [map-is-map-declaration.zh-Hant.md](map-is-map-declaration.zh-Hant.md) 第 2.2、2.3、4、7 節（場地規則）；T 的分支點 gyo2 `759b8cd09`。

---

## 現況

（本節是這條線的持續記錄；每批開始、里程碑、停下時更新。）

| 批 | 狀態 | 備註 |
|---|---|---|
| **E1** `v8-product-expedition` | **已合併**（#421，`49de83e55`，使用者在主會話說「合併 #421」） | 純粹 Code Review 已處理（第 1.6 節）；相關突變 33/33；L1 三平台 success（`d321de24d`，run 46932316427）；紀錄在 [dev_log](../../../dev_logs/2026_12_03_gyo2_safehouse_phase1.zh-Hant.md) |
| **T** `v8-product-training-no-save` | 完成，等使用者在主會話說「合併 #431」 | 分支 `claude/gyo2-safehouse-phase1-t`（PR #431）；CTest 19/19；相關突變處理後全殺；純粹 Code Review 已處理（第 2.8 節）；L1 三平台 success（run 47399191137）；跟上 gyo2 後重驗（突變 89 個全殺、L1 run 47424619134，dev_log） |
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

---

## 2. T `v8-product-training-no-save`：場地規則層、訓練圖不讀不寫存檔

### 2.1 遊戲的例子

小林單人進「pvp_training_v1」（一段的遠征，場地 `training`），空手出生，地上撿了 AK，死了 3 秒後重生，撤離回單人房。存檔和進場前一個位元組都不差：身上、倉庫、局數、死亡數都沒變。多人選同一個遠征也一樣：Match 不等上繳就讓他入座，Client 不讀存檔、不送上繳、離開時不寫任何東西。換成「pvp_corners_v1」（場地 `field`）就是現在的行為：進場讀「身上」（聯機上繳），撤離寫回。

### 2.2 前提（已定，本份不推翻）

| # | 前提 | 出處 |
|---|---|---|
| T-P1 | 訓練圖不讀也不寫存檔：空手進場、不上繳，槍彈只從地上撿；判定是「進場前後存檔內容相同」 | #414 D13 B、第 7.3 節 T |
| T-P2 | 「換一個地方就不同」的規則由遠征段帶（場地規則）：段＝`{arena, stage}`；`stages/<id>.json` `{version, id, rules}`；種類有 `result`、`entry`、`death`（之後 S1 的不受傷）；一個種類只在一層；出貨 `training`（訓練圖）與 `field`（其他五張圖，現在的行為） | #422 Q2 B、宣告第 2.2、2.3、4 節；`-map-is-map-segment-arena-only`（段的 `stage` 由 T 加） |
| T-P3 | 拿掉 #404 為訓練圖做的「上繳、結束時還原」 | #414 第 11.6 節（主會話判） |
| T-P4 | 「收不收身上」由這一段的規則說，取代程序選項 `waitForHandIn`（同一個 Match 會先後玩好幾段） | #414 第 4.1、6.2 節 |

### 2.3 使用者決定的三點

**已定**（2026-12-04，使用者本人在主會話：「Q-T1、Q-T2、Q-T3 都選 A」；HANDOFF `v8-arch-gyo2-safehouse-t-q1-q3`）：Q-T1 A（`MatchInfo` 加 `stageId`）、Q-T2 A（只留 `entry`，拿掉 `result` 種類與 #404「收了又還原」的分支；推翻 #404 C1 與 #422 第 2.2 節把 `result` 列成一個種類的寫法，使用者同意）、Q-T3 A（多人在第一次上繳時讀「身上」；#404 一行斷言照改判定的檢證改寫）。下表留作依據。

| # | 問題（例子） | 選項 | 推薦 |
|---|---|---|---|
| **Q-T1** | 多人時 Client 怎麼知道這一段的場地？例：小林用 `--connect` 直接連一個正在玩訓練段的 Match，或第二期 Match 從安全屋換到撤離圖（Client 不讀遠征的順序）。`rulesDigest` 含場地規則，Client 用錯場地就和 Match 對不上 | **(A) `MatchInfo` 加 `stageId`**（和 #422 的 `teamRulesId` 同形）：`MatchInfoCodec` 版本＋1；`MismatchKind` 加 `Stage`，Client 有那個場地就照 Match 的場地重建（和換隊伍規則、換 arena 同一條路）<br>(B) Client 從房間的遠征算第一段的場地，`MatchInfo` 不變：`--connect`（沒有遠征）用不到；第二期換段時 Client 要讀遠征的順序 | **(A)**。機制：場地和 arena、隊伍規則一樣是「這一局玩什麼」，Client 照 Match 說的建（#414 第 3.3 節「Client 不讀遠征的順序」）；(B) 在第二期就要改回 (A)。取捨：協議 hash 變、Codec 版本＋1（#422 改 `teamRulesId` 時同樣做過）；兩端同一個 commit 建 |
| **Q-T2** | `result`（寫不寫回）和 `entry`（收不收身上）要不要分成兩個種類？例：訓練＝不收、不寫；正式地圖＝收、寫；安全屋（S1）＝不收、不寫。T-P3 拿掉「收了又還原」後，「收、不寫」沒有地方用；「不收、寫」會用撿到的東西蓋掉存檔裡的身上 | **(A) 一個種類 `entry`（`{carried}`）**：收了才寫回，不收就不讀不寫；`result` 種類拿掉（#404 C1 把「寫不寫回」放進規則表的理由「不綁地圖」不變，只是它和「收不收」是同一件事）<br>(B) 兩個種類都留，讀檔時擋掉不一致的組合（`carried` 和 `write_back` 不同就讀取失敗） | **(A)**。機制：兩個值永遠相同時，兩個欄位就是同一個事實寫兩次（「該不該存在」）；(B) 多一條讀檔檢查去守它們相等。取捨：(A) 推翻 #404 C1 與 #422 第 2.2 節把 `result` 列成一個種類的寫法（使用者核准過），所以要問；`SettleMultiGame`／`SettleSoloGame` 的 `writeBack == false` 分支（還原）跟著刪掉 |

| **Q-T3**（實作時發現） | 多人時存檔裡的「身上」什麼時候讀？例：小林選訓練圖的房間按開始，存檔壞了（版本不認得）：要不要擋住他進訓練圖？ | **(A) 第一次上繳時讀**（`HandIn` 本來就在那一刻讀存檔、寫 `entry`）：訓練圖不上繳就完全不讀；交出去的清單和現在相同（同一份存檔、同一個 Client）。#404 的一個斷言「進畫面時 `entry` 已帶著存檔的清單」（`ClientTests.cpp` 多人上繳一案）改成「第一次上繳時帶著」<br>(B) 照 #404 在進畫面時讀；只有訓練圖不讀：畫面在連上 Match 前就要知道這局收不收，房間要多算一份「這個隊伍規則×這個場地收不收」，或讀檔時點分兩條路 | **(A)**。機制：讀檔的時點跟著「要不要上繳」走，不另外判；#414 第 4.1 節也寫「上繳時再讀一次」（第二期安全屋裡會改存檔）。取捨：改 #404 一個斷言的時點（改判定的檢證：保護的性質「交出去的清單＝存檔的身上」不變；放寬的只有「讀的時刻」；由同一案的 `[sv-receipt-written]` 與交出的清單比對繼續守） |

### 2.4 範圍與不碰（Q-T1～Q-T3 A 之後）

**範圍**：

- 場地規則層：`stages/stages.json`（`training`、`field`；第一個是沒指定時的預設，取不碰存檔的那一個）＋`stages/<id>.json` `{version, id, rules}`；`InstalledRules::stages`；`ComposeRules(rules, end, teamRules, stage)`；讀檔時檢查每一種組合（隊伍規則×場地×端）一個種類只在一層、各端必填的種類都有。
- 種類：新增 `entry`（`{version, carried}`，兩端必填）；`death` 從共通移到場地（兩個場地都指 `rules/death_rules.json`，值不變）；**`result` 種類拿掉**（Q-T2）。
- 遠征段：`{arena, stage}`（遠征檔版本 3）；`ResolveExpedition` 檢查場地已安裝；`ExpeditionContent::Leg::stage`。
- Match：`WorldOptions::waitForHandIn` 拿掉，`SeatedPlayers::waitForHandIn` 由這一段的 `entry.carried` 設；`--expedition` 的第一段帶場地；`MatchInfo::stageId`（`MatchInfoCodec` 9）、`ActiveRules::stageId`、`MismatchKind::Stage`（Q-T1）。
- Client：`ScreenChange::stage`、`ClientOptions::stage`、`ExpeditionChoice::{stage, soloTakesCarried}`；`GameOrigin::takesCarried`（取代 `writeBack`）。不收的場地：單人房不讀存檔、`Evacuate` 不寫、`HandIn` 不上繳、`WriteDeathsOnLeave`／`WriteOutcome` 不寫。多人的「身上」在第一次上繳時讀（Q-T3；`EnterGame` 只產生 `request`）。場地不同時照 Match 的場地重建。`SettleSoloGame`／`SettleMultiGame` 的 `writeBack` 參數與還原分支拿掉。
- 資料：`stages/training.json`、`stages/field.json`、`rules/entry_carried.json`、`rules/entry_empty.json`；`rules/result_*.json` 刪除；六個遠征檔加 `stage`（`pvp_training_v1`＝`training`，其他＝`field`）；`rules/rules.json` 拿掉 `death`、`result`。
- 文件：遊戲流程宣告修訂 13。

**不碰**：安全屋的場地與 scene 種類（S1）；換段（第二期）；倉庫頁（S4）；隊伍規則與端軸的內容。

### 2.5 判定、測試、突變

測試標籤 `[pvp-stage-…]`、`[pvp-train-…]`、`[sv-entry-at-hand-in]`；突變 id `pvp-stage-…`、`pvp-train-…`、`pvp-hand-in-list-at-entry`。

| 判定 | 測試 | 突變 |
|---|---|---|
| T-a 場地清單與場地檔照格式讀；每種錯一案 | `world: stages: a list and its files read…`、`…a list or a stage file that says what the game does not take…` | `pvp-stage-same-id`（下一列） |
| T-b 每種組合（隊伍規則×場地×端）一個種類只在一層、必填都有；遠征段指到沒裝的場地，讀取失敗 | `world: stages: every composition with every stage is checked…`、`world: expeditions: a leg names an installed arena and an installed stage` | `pvp-stage-composition-first-only`、`pvp-stage-same-id`、`pvp-stage-entry-optional`、`pvp-stage-leg-unchecked`、`pvp-stage-leg-first` |
| T-b′ `entry` 表照格式讀、進 `rulesDigest`；場地收法不同的 Client 是規則不一致 | `world: entry: …`（三案） | `pvp-stage-entry-strict` |
| T-c 出貨：`pvp_training_v1` 的段是 `training`、其他五個是 `field`；`field` 收、`training` 不收；死亡規則兩者都是 3 秒 | `world: expeditions: the shipped ones…`、`world: entry: the shipped field…`、`world: stages: a list and its files read…` | 讀取的突變涵蓋 |
| T-d 訓練圖單人：房間不讀存檔、空手；撤離後存檔逐位元組相同 | `client: training: a single player's game on the training stage reads and writes nothing of the save` | `pvp-train-solo-reads`、`pvp-train-solo-writes` |
| T-e 訓練圖多人：Match 不等上繳就讓他空手入座；Client 不上繳；撤離後存檔逐位元組相同 | `world: training: on a stage that takes nothing…`、`client: training: a multiplayer game on the training stage…` | `pvp-train-match-waits`、`pvp-train-client-hands-in`、`pvp-train-leave-writes` |
| T-f 正式地圖照舊：上繳、收據、寫回、局數與死亡數照 #404 | #404 的既有測試（判定不變；輸入改成 `field`，見第 2.7 節） | #404 的突變中 find 落在改動範圍的重跑 |
| T-g 「收了又還原」的路不存在（Q-T2） | 由 T-d～T-f 外部觀察；還原路徑的測試與突變刪除（第 2.7 節） | — |
| T-h Client 照 Match 的場地重建（Q-T1） | `client: multiplayer: a game whose Match plays another stage is built again on it, the entry kept` | `pvp-stage-not-followed`、`pvp-stage-mismatch-unchecked`、`pvp-stage-info-not-said` |
| T-i 多人的「身上」在第一次上繳時讀，交出去的清單＝存檔的身上（Q-T3） | 多人上繳一案與重建一案的 `[sv-entry-at-hand-in]` | `pvp-hand-in-list-at-entry` |
| T-j （審查 1a）不收的場地多人入座後離開：經離開頁確認、送 `LeaveMatch`，Match 放走玩家、不保留座位；存檔不寫 | `client: training: a multiplayer game on the training stage reads and writes nothing of the save` | `pvp-train-leave-not-told`、`pvp-train-leave-writes-save` |
| T-k （審查 1b）不收的場地上 Match 結束這名玩家：Client 回大廳、不寫 | `client: training: a multiplayer game on the training stage ended by the Match…` | `pvp-train-outcome-ignored` |
| T-l （審查 10）不收的場地上 Match 不收、也不回上繳 | `world: training: on a stage that takes nothing…` | `pvp-train-match-takes-hand-in` |

### 2.6 停止條件

- 為了通過要改既有測試的判定（不是輸入資料）→ 停。
- 核心 PvP（`field`＋生存）的權威 digest 逐位元變了 → 停（場地規則的值和現在相同，只換層）。
- Q-T1、Q-T2 的答案和推薦不同而牽動已寫的部分 → 照答案改，估時重估。
- 估時 6～9 h（#414 的 4～6 h，加上場地規則層與 Q-T1）；超過 1.5 倍停下回報。

### 2.7 改判定的檢證（既有測試的改動）

| 改了什麼 | 為什麼 | 守的性質與誰繼續守 |
|---|---|---|
| #404 多人上繳一案：「進畫面時 `entry` 已帶著存檔的清單」→「第一次上繳時帶著」（`[sv-entry-at-hand-in]`） | Q-T3 A（讀的時點跟著上繳走） | 「交出的清單＝存檔的身上」不變；放寬的只有讀的時刻；同一案的 `[sv-receipt-written]` 與 `[sv-entry-at-hand-in]` 繼續守 |
| #404 單人「不寫回：身上維持進場那份」一案、`SaveTests` 的「不寫回」兩處、16 個 `sv-result-*`／`sv-*-no-write-back*`／`sv-solo-record-only-written-back` 突變刪除（11 個在實作時刪；另 5 個在相關突變跑出 survived／build_failed 才發現，同樣是那條路的突變） | Q-T2 A：那條路不存在了 | 不再有要守的行為；「不收就不寫」由 T-d、T-e 守 |
| #404／#422 的單人存檔測試、經 Gateway 的端到端測試：輸入改成 `field` 的圖（`AllOnField()`、`.stage = "field"`、大廳選第二張） | 第一張圖（訓練圖）不讀不寫，這些測試要驗的是正式地圖的存檔流程 | 判定不變 |
| #422 的規則層測試：`death` 與 `result` 的輸入從共通層移到場地層（或另寫一個場地）；`result` 三案改寫成 `entry` 三案 | `death` 移到場地；`result` 拿掉 | 「一個種類只在一層」「必填」「進 digest」「嚴格讀」的判定不變，對象換成 `entry` |
| 測試直接改死亡秒數的地方：`rules.common` → `rules.stages[*]` | `death` 移到場地 | 判定不變 |
| #404 的「without waitForHandIn a player is seated at once and the first hand-in becomes its entry」刪除 | 純粹 Code Review 10：不收的場地不收上繳 | 「不收的場地立刻入座、空手」由 `world: training: …` 守，並加上「上繳不收、不回」 |
| 訓練圖多人的 client 測試：撤退改成經離開頁確認（`AskLeave`） | 純粹 Code Review 1a：不收的場地入座後也走離開頁、通知 Match | 「存檔逐位元組不變」照舊；加上「Match 放走玩家、不保留座位」 |

### 2.8 純粹 Code Review 的處理

Fable／high（`pure-code-reviewer`，只給 git 範圍 `2bb004770..44ed3cea2`）。指出 12 條（高 2、中 3、中低 3、低 4；1 有 1a～1d 四個子項）。

| # | 指出 | 處理 |
|---|---|---|
| 1a | 訓練圖多人撤退時，Client 以「存檔有 entry」判斷要不要走離開頁，不收的場地永遠沒有，直接斷線；Match 當成斷線、留著座位，出貨的座位規則不限時，角色留到對戰結束 | **採用**：入座的判斷改成「存檔有 entry，或不收的場地且已連上」；離開頁在不收的場地不寫存檔、只送 `LeaveMatch`。測試 `[pvp-train-leave-tells-match]`（Match 放走玩家、沒有保留座位），突變 `pvp-train-leave-not-told`、`pvp-train-leave-writes-save` |
| 1b | 不收的場地上 Match 結束一名玩家（`EndRound`）時送 request 0 的 `CarriedOut`，Client 的結算被 `takesCarried` 擋掉、request 也對不上，停在沒有角色的畫面 | **採用**：不收的場地收到結算就回大廳、不寫。現在只有測試會送 `EndRound`，但 S1 的「全員開門 → 離開」會走到。測試 `[pvp-train-outcome-leaves]`，突變 `pvp-train-outcome-ignored` |
| 1c | resume 的「是不是同一場 Match」檢查在 `HandIn` 裡，不收的場地提早 return，attempt 連到改玩不收場地的另一場 Match 時不會結束 | **不採用（記入第二期）**：第一期一個 Match 只玩一段、entry 只會在收的場地產生，要同一位址換成另一場不收場地的 Match 才會遇到；第二期 Match 會換段（安全屋 → 撤離圖），resume 跨場地的行為要在那時一起設計 |
| 1d | 逾時不進 `ResumeMatch`、不記局數與死亡 | **不採用**：T-P1「訓練圖不讀也不寫存檔」本來就這樣（沒有 entry 可回去，也不記戰績） |
| 2 | World 不執行自己的規則：不收的場地上 `WorldOptions::carried` 照樣給裝備；`[pvp-train-match-seats]` 空手是因為測試清空了清單 | **部分採用（取審查的第二案）**：先試第一案（World 在不收的場地忽略 `carried`、預設場地改成 field），world／client 共 73 個測試失敗。原因是這些測試的通用夾具就是「Match 立刻入座、清單由程式給」，任何出貨的場地都給不出這個組合。所以把規則的意思收窄成「這個場地從存檔拿身上的東西」（多人＝上繳、單人＝單人房讀存檔）；程式自己給 World 的清單（`WorldOptions::carried`）不是存檔的，規則不管。`EntryRules` 與 `WorldOptions::carried` 的說明照這個改寫；訓練圖的 world 測試改成「照 Match 程式不給清單」，並加上「上繳不收」。`soloTakesCarried` 保留：存檔讀不到時要留在單人房顯示原因，只能在那裡判斷 |
| 3 | 「不碰存檔」散在四個 System 各自的 `!takesCarried` 判斷，兩個 System 靠「到不了」成立 | **部分採用**：1a 讓離開頁可以在不收的場地走到，所以 `LeaveByMenu` 的寫入加上判斷；改成 run condition 或換掉存檔讀寫物件不採用（這個檔的 System 都在本體裡判斷，換寫法是跨 T 範圍的整理） |
| 4 | (arena, teamRules, stage) 是 Data Clump；`ScreenChange` 的 expedition、arena、stage 可能互相矛盾 | **不採用（記為後續）**：stage 照 arena 與隊伍規則既有的形狀加；收成一個參數物件要動 wire 與畫面，第四個軸出現時一起做 |
| 5 | 預設場地看清單位置；`ClientOptions::stage` 沒人設；測試的索引寫死 | **部分採用**：`ClientOptions::stage` 拿掉（沒指定時用第一個場地）；依賴「訓練圖是第 0 個」的 digest 測試改成用 `FindStage`，並斷言這個前提。預設場地維持第一個（訓練）：試過改成 field，見上面第 2 條；直連先猜再照 Match 重建，和 arena、隊伍規則同一條路 |
| 6 | `EntryCarried::items` 兩階段，空清單分不出「沒讀」和「讀了是空的」 | **不採用**：收據只會在第一次上繳之後來，第一次上繳就填清單；用 optional 要在每個用處多一層判斷 |
| 7 | `LoadRules` 讀場地那段整段複製隊伍規則那段 | **不採用**：兩段的錯誤字串與檢查順序不同（場地還要檢查每種組合）；共用部分已抽成 `ReadId` 與 `data::ParseFileList` |
| 8 | `stage` 一詞三義；`HandInMatch` 名不符實；`takesCarried` 與 `soloTakesCarried` | **不採用**：「場地」（stage）是 #422 定的詞；`HandInMatch` 是「等上繳的 Match（field）」，名字對；`soloTakesCarried` 是單人端的值，和遊戲的 `takesCarried` 不是同一個 |
| 9 | 四處相同的「每個場地的復活秒數 +1」迴圈 | **採用**：三處收成 `OtherRules()`（另一處設成 2 秒，不同） |
| 10 | Match 不等上繳時仍收上繳、建 entry、回收據，和規則的意思相反 | **採用**：不收的場地不收、也不回上繳；這個分支是 #404 為「收了又還原」做的，Q-T2 拿掉還原後沒有用處。測試 `[pvp-train-hand-in-not-taken]`，突變 `pvp-train-match-takes-hand-in`；舊測試「without waitForHandIn…」刪除（第 2.7 節） |
| 11 | 位置式初始化；版本號寫死 | **部分採用**：`GameOrigin`、`ExpeditionChoice` 改成 designated initializer；版本號照既有寫法 |
| 12 | 經 Gateway 的測試用按鍵次數選第二張圖 | **不採用**：照既有 UI 測試的操作方式 |

順手修正：插入 `StageOf` 時把 `RoomTeamRulesOf` 的說明切斷了，接回去；`Evacuate` 說明裡 #404 的「寫不寫回」改成場地的說法。
