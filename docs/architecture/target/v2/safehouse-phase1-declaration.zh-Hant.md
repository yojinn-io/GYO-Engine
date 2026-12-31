<!-- batch: old-architecture-target-v2 -->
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
| **T** `v8-product-training-no-save` | **已合併**（#431，`30ea0eb96`，使用者在主會話說「合併 #418、#435、#431」） | 分支 `claude/gyo2-safehouse-phase1-t`（PR #431）；CTest 19/19；相關突變處理後全殺；純粹 Code Review 已處理（第 2.8 節）；L1 三平台 success（run 47399191137）；跟上 gyo2 後重驗（突變 89 個全殺、L1 run 47424619134，dev_log） |
| **S1** `v8-product-safehouse-base` | **已合併**（#441，`3575639d1`，使用者在主會話說「合併 #438、#439、#440、#441」） | 分支 `claude/gyo2-safehouse-phase1-s1`（PR #441）；CTest 19/19；相關突變 32/32；L1 `f4e0c175f`（run 47455522803）三平台 success；跟上 gyo2（#438、#439）後 CTest 19/19、相關突變 35/35、L1 run 47480962137（dev_log「跟上 gyo2」）；既有測試改三處出貨內容的斷言（第 3.6 節，主會話已確認：HANDOFF `v8-arch-gyo2-safehouse-s1-shipped-asserts`）；Goxel 圖未到，先用初稿 |
| **S4** `v8-product-stash-ui` | 使用者已說「合併」（2026-12-06）；已跟上 gyo2（#432，第 4.8 節），L1 `675961c19`（run 47603493814）三平台 success，等主會話合併 | 分支 `claude/gyo2-safehouse-phase1-s4`（PR #448，從 gyo2 `d42c9b0ef` 開，含 #411 商人）；審查後相關突變 59/59、CTest 19/19；L1 `2550710c4`（run 47540009233）三平台 success；既有突變的 `find` 搬移見第 4.6、4.7 節；F2、F3、F6、F8 轉主會話 |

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

---

## 3. S1 `v8-product-safehouse-base`：安全屋的場地、不受傷與友傷、scene 的商人／倉庫箱／出發點、全員出發

分支點 gyo2 `03de4c099`（#431 合併後）；分支 `claude/gyo2-safehouse-phase1-s1`。

### 3.1 遊戲的例子

房間選「安全屋」這個遠征。全隊出現在同一間屋子，看得到彼此走動；從高處跳下來不扣血，拳頭打到隊友也不扣血。屋裡站著商人（盒子）、擺著倉庫箱、牆邊有一扇出發的門。看著門，提示是「[E] 出発する（0/2 人）」；按 E，變成「（1/2 人）」；另一個人也按了，這一段結束，兩個人都回大廳（單人回單人房）。存檔沒有被讀、也沒有被寫。商人與倉庫箱在這一批只站著、擋路，按 E 打開頁面是 S3（商人卡）與 S4。

### 3.2 前提與自判

| # | 內容 | 出處 |
|---|---|---|
| S1-P1 | 安全屋＝一段的遠征 `{arena: safehouse_team, stage: safehouse}`、`after_last: leave`；第一期的門不換 World，「全員開門」→ 這一段結束 → 全隊離開 | #414 第 6.4.4、7.2 節；E1-J2（安全屋一段的遠征在 S1 加） |
| S1-P2 | 「換一個地方就不同」的規則放場地（`stages/<id>.json`）；一個種類只在一層 | #422 Q2 B；T-P2（「之後 S1 的不受傷」） |
| S1-P3 | 安全屋不收「身上」（`entry.carried: false`）：不讀不寫存檔 | #414 第 6.2 節；T 的 `entry` |
| S1-P4 | 安全屋的物件放 scene（`merchants`、`stash`、`deploy`），照地圖放、不看規則；物件的 id：商人 301 起、倉庫箱 401 起、出發點 501 起 | #414 第 6.1 節；scene 格式第 3、5 節 |
| S1-P5 | 地圖：使用者給 Goxel 圖（D10），圖到之前先用初稿 | HANDOFF `v8-arch-gyo2-approve-414-phase1` |

| # | 自判（卡片；可推翻） | 理由 |
|---|---|---|
| **S1-J1** | **#414 第 6.2 節的「安全屋模式」與 `modes/safehouses.json` 不做**：#422 之後沒有模式檔，模式的角色拆成隊伍規則（房間選）與場地（段帶）。安全屋＝場地 `safehouse`＋arena `safehouse_team`＋它的 scene；玩法組的開關（第 6.2 節的 `sets`）也不需要：scene 物件照地圖放（#422 第 3 節），安全屋的 scene 不放靶子、拾取點就沒有 | 研究寫在 #422 之前；照 #422 的層，研究要的東西都有地方放，不另開一層 |
| **S1-J2** | **不受傷＝場地的種類 `harm`**（`{version, players_take_damage}`，選填；沒寫＝會受傷，照現在的行為，和 `damage` 的選填同一種寫法、照 AGENTS §1.10「既定值方便」）：出貨的 `field`、`training` 明寫 `true`，`safehouse` 為 `false`。`false` 時玩家落下不扣血、被射中（含拳頭）不扣血；掉出地圖（kill height）照舊死亡（那是地圖的界外，不是傷害）；靶子照舊會壞（靶子不是玩家） | 研究第 5.3 節寫「`damage` 表多兩欄」，但 `damage` 在共通層、一個種類只在一層，「不受傷」是隨地方變的，所以是場地的一個新種類。欄名照研究的 `players_take_damage` |
| **S1-J3** | **友傷＝隊伍規則的種類 `teammates`**（`{version, friendly_fire}`，選填；沒寫＝有友傷，照現在的行為）：出貨的 `survival` 明寫 `true`。`false` 時一名玩家的射擊（含拳頭）不扣另一名玩家的血（一場 Match 的玩家都是同一個房間＝同一隊）；落下照舊 | 研究第 5.3 節「生存與合作只差友傷」：隨房間選的規則變，所以在隊伍規則層。合作的隊伍規則還沒有，`false` 這條路由測試驗 |
| **S1-J4** | **三種 scene 物件**：`merchants` `{at, yaw, size, color, merchant, reach?}`、`stash` `{at, yaw, size, color, reach?}`、`deploy` `{at, yaw, size, color, reach?}`。都是立在地上的盒子（`FixtureShape`，和靶子同一種擺法）、帶 `Interactable` 與碰撞體；種類各自一個元件（`MerchantStand{merchant}`、`StashChest`、`DeployGate`）。`merchant` 只檢查是名字（1～64 bytes），不對商人資料（資料只有 Client 讀，scene 兩端都讀；#411 第 4.2 節同判）。**畫面三種都由 S1 畫成盒子**（#411 H3「若 S1 已畫，本批照用」）；提示只做出發點的，商人、倉庫箱的提示與按 E 是 S3、S4 | 商人卡 #411 第 1.6 節的 H1、H2 照這個形狀；`needs: [interaction]` 是模式時代的寫法，#422 之後 Interaction 每個 World 都有 |
| **S1-J5** | **全員出發的計數**（權威端：Match 與單人的 Local World）：要算的人＝入座、連線中的玩家（保留座位中的不算，離開的不算）；每個人看著出發點按 E 一次＝他出發了（只增不減；保留座位再連回來的人，記號還在）；至少一人、而且要算的人全都出發了 → 這一段結束（`LegEnd`，一次）。出發點帶複製的 `DeployState{ready, needed}`，Client 的提示顯示人數 | 斷線的人不擋全隊（否則座位保留的時間內誰都走不了）；L4D 的終點安全室也只看在場的倖存者（憑記憶，未確認） |
| **S1-J6** | **這一段結束之後（第一期：離開）**：Match 對每個玩家（含保留座位中的）寫 `EndRound`，走現有的 `SettleRounds` → `CarriedOut` → Client 回大廳（T 審查 1b 的路；收的場地則照 #404 結算寫檔）；單人的 Local World 沒有 `SettleRounds`，由 Client 看快照裡的「這一段結束了」回單人房（收的場地照撤離寫檔）。換到下一段是 E2 | #414 第 6.4.3、7.2 節；不新增 wire |
| **S1-J7** | **E1 審查 S5（房間顯示）不需處理**：T 之後段只帶場地、不帶隊伍規則；房間畫面顯示的「ルール」就是這一段玩的隊伍規則，「マップ」是遠征名 | #422 的層；E1 第 1.6 節 S5 |
| **S1-J8** | **地圖初稿**：1 m 格、`floor: 0`、外牆 6 m 高的一間屋子（外側 18 × 14 m，屋內 16 × 12 m；實作時把牆從 3 m 加高到 6 m：4 m 的平台上跳起來不會翻出牆）＋一座 4 m 高的平台與一道 1 m 一階的台階（測「從高處跳下不扣血」）；`gyo_voxel_map_editor import-boxes` → `build-map`；來源放主 checkout 的 `build/art-source/object_fps_pvp/maps/`（不進 git，照既有 README）。出生點 4 個、彼此相鄰 | D10；Goxel 圖到了用 `import-gox` 換掉，arena 與 scene 的座標跟著調 |

### 3.3 範圍與不碰

**範圍**：

- 規則：`harm`（場地）、`teammates`（隊伍規則）兩個選填種類，進 `rulesDigest`（tag 加一）；`rules/harm_players.json`、`rules/harm_none.json`、`rules/teammates_friendly_fire.json`；`stages/field.json`、`stages/training.json` 加 `harm`；`team_rules/survival.json` 加 `teammates`；新場地 `stages/safehouse.json`。`MovePlayers`（落下）與 `JudgeShots`（射中玩家）照它們。
- scene：`merchants`、`stash`、`deploy` 三種（讀檔、放置、`sceneDigest`）；scene 格式文件加三種與 id 的分配。
- 全員出發：`DeployGate` 的 System（權威端，`JudgeInteractions` 之後）、`DeployState` 複製、`LegEnd`；Match 的 `EndRound`；Client 的快照帶三種物件與 `LegEnd`、畫面的盒子、出發點的提示、單人的回單人房。
- 資料：arena `maps/safehouse_team.json`（地圖資產初稿、目錄登記）、`scenes/safehouse_team.json`、遠征 `expeditions/safehouse_team.json`（id 與 arena 相同，照 E1-J1；排在清單最後：排在前面會改變既有 UI 測試「按鍵選第幾張圖」的輸入）。
- 測試支援（輸入與 harness，不改判定）：`PlayedMatch` 可指定場地、`Session` 可關掉一個 Client、`BuildClient` 可指定場地、client 測試的 `Setup` 讓另一個 Client 照 Match 的場地建。
- 文件：scene 格式、遊戲流程宣告（安全屋一段）、本宣告的現況、dev_log。

**不碰**：換段（E2）；撤離點、回程、結算彈框（S2）；商店頁、商人資料（S3）；倉庫頁（S4）；Gateway 的協議；Engine。

### 3.4 判定、測試、突變

測試標籤 `[pvp-safe-…]`；突變 id `pvp-safe-…`。

| 判定 | 測試 | 突變 |
|---|---|---|
| S1-a `harm`、`teammates` 照格式讀（每種錯一案）；沒寫的照預設（受傷、有友傷）；值進 `rulesDigest`（沒寫和明寫預設值同一個 digest） | `world: harm and teammates: …` | `pvp-safe-harm-strict`、`pvp-safe-harm-default-unhurt`、`pvp-safe-teammates-default-off`、`pvp-safe-harm-not-in-digest`、`pvp-safe-teammates-not-in-digest` |
| S1-b 出貨：`field`、`training` 受傷、`safehouse` 不受傷也不收；`survival` 有友傷；遠征 `safehouse_team`（名字「セーフハウス」）是一段、`after_last: leave` | `world: safehouse: the shipped stage, team rule and expedition` | 讀取的突變涵蓋 |
| S1-c 不受傷的場地：落下不扣血、射中不扣血；受傷的場地照舊 | `world: safehouse: a stage where players take no damage…`（Local World 與 Match） | `pvp-safe-landing-hurts`、`pvp-safe-shot-hurts` |
| S1-d 沒有友傷：一名玩家射中另一名不扣血；有友傷照舊 | `world: teammates: without friendly fire…` | `pvp-safe-friendly-fire-ignored` |
| S1-e 三種 scene 物件照格式讀（每種錯一案）、兩端同號放下（`Interactable`、碰撞體、種類元件）、進 `sceneDigest`（顏色不進） | `world: scene: merchants, stash and deploy…` | `pvp-safe-merchant-id-unread`、`pvp-safe-fixture-not-interactable`、`pvp-safe-fixture-color-in-digest` |
| S1-f 全員出發：兩人只有一人按 → 沒結束、兩端都是 `1/2`；兩人都按 → 結束、兩人的這一局都結算（`SettleRounds`，玩家離開 Match；`CarriedOut` 到 Client 由 S1-g 的回大廳驗）；保留座位中的不擋（它的這一局也結束）；離開的不算；只增不減 | `world: deploy: …`（Match 數案、Local 一案） | `pvp-safe-deploy-counts-vacant`、`pvp-safe-deploy-one-enough`、`pvp-safe-deploy-toggles`（實作時由 `-not-once` 改名：守的是「再按一次不取消」）、`pvp-safe-deploy-no-end-round`、`pvp-safe-deploy-state-not-sent` |
| S1-g Client：多人兩人都出發 → 都回大廳、存檔逐位元組不變；單人出發 → 回單人房、存檔不變；提示顯示人數；三種物件畫成盒子 | `client: safehouse: …` | `pvp-safe-solo-leg-end-ignored`、`pvp-safe-prompt-no-count`、`pvp-safe-fixtures-not-drawn`、`pvp-safe-prompt-stale`（審查 6 後加） |

### 3.5 停止條件

- 為了通過要改既有測試的判定（不是輸入資料）→ 停。
- 核心 PvP（`field`＋生存）的權威 digest 逐位元變了以外的行為改變（`rulesDigest` 因新種類而變是預期的；比對的值兩端一起變）→ 停。
- 要用實機、或要使用者決定的事 → 停，報主會話。
- 估時 12～16 h（#414）；超過 1.5 倍停下回報。

### 3.6 改判定的檢證（既有測試的改動）

三處都是「出貨的內容是什麼」的斷言（出貨資料多了一個場地、一張 arena、一個遠征），不是機制的判定；照 T 的 2.7 節同一種處理記下。主會話已確認不算改判定（HANDOFF `v8-arch-gyo2-safehouse-s1-shipped-asserts`：原本守的性質都還在，新增的值由 S1-b 守）。

| 改了什麼 | 為什麼 | 守的性質與誰繼續守 |
|---|---|---|
| `RuleLayerTests` 出貨場地：2 個 → 3 個，第三個是 `safehouse`（`[pvp-stage-shipped]` 一案） | 出貨多了 `stages/safehouse.json` | 「第一個是 `training`（沒說時玩它）」「`field` 第二」不變；`safehouse` 的值由 S1-b 守 |
| `ArenaTests` 出貨 arena：6 張 → 7 張，最後一張是 `safehouse_team.json`，`kiriyu_incident_250m.json` 仍在第 6 張 | 出貨多了 `maps/safehouse_team.json`（排最後） | 「每張都讀得進、有出生點與地圖」照舊逐張檢查 |
| `ExpeditionTests` 出貨遠征：每段的場地除了「訓練圖 → `training`、其他 → `field`」，加上「`safehouse_team` → `safehouse`」 | 出貨多了安全屋的遠征 | 「遠征＝arena、id 相同、一段、順序相同、`leave`」不變（E1-J1；所以安全屋的遠征 id 用 `safehouse_team`）；安全屋的場地由 S1-b 守 |

### 3.7 純粹 Code Review 的處理

Fable 5.2／high，只給 git 範圍 `03de4c099..e06088e66`。12 條，沒有確定的 bug。

| # | 指出的 | 處理 | 理由 |
|---|---|---|---|
| 1 | 段結束後的政策兩端各寫一份、`after_last`／多段沒人讀；`LegEnd{reached, settled}` 兩個 bool 有不可能的狀態；段結束後才入座的人收不到 `EndRound` | **部分採用**：`LegEnd` 只留 `ended`；`EndLeg` 每一步對還在的玩家寫 `EndRound`（結算的人在那一步就離開，所以不重複；之後才入座的人也走）。這條「之後才入座」沒有專用測試。「段結束後做什麼」的共用決策與 `after_last` 的執行期讀者**不採用** | E1-P4 定第一期 `after_last` 只讀、只驗值，換段是 E2；在載入時拒絕多段會推翻 E1 的格式決定 |
| 2 | `friendly_fire` 沒有隊伍概念、和 `harm` 對射擊效果重疊；`JudgeShots` 的紀錄寫兩次 | **部分採用**：判斷抽成 `LandingHurts`、`ShotHurtsPlayers` 兩個函式，傷害點只呼叫它們；`JudgeShots` 的紀錄只在尾端寫一次。名字不改 | 一場 Match 的玩家＝一個房間＝一隊（S1-J3）；名字照 #414 第 5.3 節，合作的隊伍規則到了才會有「隊」以外的玩家 |
| 3 | 物件的種類有三份表示（scene 種類、三個元件、Client 的 enum），`Gather` 用 `if constexpr` 分支 | **不採用**（記下） | 共用的 `FixtureShape` 元件要由三個獨立的 scene 種類共同登記，現在 scene 種類表沒有共用的登記處（實作時碰過）；S3、S4 加上商人與倉庫箱的讀者時再一起看 |
| 4 | 「立在地上的盒子」和靶子重複；物件不是 occluder | **部分採用**：`GatherOccluders` 加上三種物件（聲音與頭頂名字的遮擋和靶子一致）。和靶子共用的盒子型別**不採用** | 抽共用型別要動靶子的讀檔與 digest，超出 S1；記成後續 |
| 5 | 提示用 `after` 名單串起來 | **不採用**（記下） | 既有的串法（門 → 撿取），S1 只接在尾端；改成 set 是 Client 提示整體的整理 |
| 6 | Match 不送時，出發口的人數停在舊值 | **採用**：快照沒帶就清空，提示消失（和門一樣）；client 測試加一段、突變 `pvp-safe-prompt-stale` | — |
| 7 | `DeployState` 在每個出發口各一份；沒有出發口的場景也註冊 System | **不採用** | 出發口是畫面上的東西，人數跟著它複製最直接；空跑的 System 只看一個空查詢 |
| 8 | 商人 id、商人與倉庫箱沒有讀者 | **不採用** | 讀者是 S3（商人卡）與 S4；畫面與擋路是 S1 的範圍（S1-J4） |
| 9 | 規則 parser 重複、`0` 沒有名字 | **部分採用**：加 `kNoEnd`（`damage`、`harm`、`teammates`）。parser 共用**不採用** | 各檔的錯誤訊息與型別各自；共用的收益小 |
| 10 | `EndSoloGame` 寫檔又組字串 | **不採用** | 延續既有的撤離結算（`Evacuate`），S1 只把它抽出來共用 |
| 11 | 種類名風格、`ReadDeploy` 再包一層、`"SettleRounds"` 字面 | **不採用** | 種類名在出貨 scene 裡（改名要改資料）；其餘是既有寫法 |
| 12 | 機制測試綁出貨內容；參數列長；缺三個分支 | **部分採用**：出發口的機制測試改用測試自己的 scene（一個出發口）；`SafehouseArena`、Local World 的建法各收成一處；補「不受傷也照樣掉出地圖死」「沒有友傷時落下照樣扣血」「一人已出發、另一人斷線 → 結束」。長參數列**不採用** | 參數列是既有的 harness 形狀，整理不屬 S1 |

---

## 4. S4 `v8-product-stash-ui`：倉庫頁

### 4.1 遊戲的例子

在安全屋看著倉庫箱，提示是「[E] 倉庫を開く」。按 E 打開倉庫頁：左邊是「身上」（每格放了什麼），右邊是「倉庫」。在身上選 Nailer 按「預ける」，Nailer 連同彈匣裡的 12 發進倉庫，`primary` 空出來；在倉庫選它按「取り出す」，它照撿東西的規則回到身上（`primary`）。倉庫裡一盒 90 發的釘子（一疊最多 60 發），身上已經有一盒 40 發、口袋還空一格：取出時先補到 60，再把 60 發放進空口袋，倉庫留 10 發；口袋都滿了，就只補那 20 發，倉庫留 70 發。每次搬動都馬上寫存檔，關掉遊戲重開還在。商人給的東西放不下時，玩家就是來這裡把東西搬進倉庫（#411 第 4.3 節）。

### 4.2 前提與自判

| # | 內容 | 出處 |
|---|---|---|
| S4-P1 | 倉庫是**介面**，不是 World 的容器：頁面直接改 Client 存檔的「身上」與「倉庫」，兩個方向都能搬 | #414 第 5.1 節 A（D4，使用者「這個應該是界面，可以存取物品。而不是單純的展示」） |
| S4-P2 | 放得下嗎照 I1 的格與 I2 的 `PlanPickup`；每次搬動寫存檔；不碰 World 的 `ItemIn`、不經 Match | #414 第 7.3 節 S4 列 |
| S4-P3 | 入口照商人：scene 的 `stash` 物件（S1）、焦點（`FocusInteraction`）、E；頁面是遊戲畫面的頁（`GamePage`，`state_machine`）；單人與多人同一段程式 | #411 第 4.1 節；S1-J4 |
| S4-P4 | 收「身上」的一段（`GameOrigin::takesCarried`）不能改存檔的「身上」（結束時會寫回）：那裡照商人的寫法什麼都不搬、說明原因 | #411 第 4.1 節的 `ShopActions`（`ここでは受け取れません`） |
| S4-P5 | I4-data（一件帶 `contents`）還沒合進 gyo2：存檔照平的寫 | #414 第 7.3 節 S4 列「I4-data 先合的話照樹形寫」 |

| # | 自判（卡片；可推翻） | 理由 |
|---|---|---|
| **S4-J1** | **預ける**（身上 → 倉庫）：選的那一件連同狀態（彈匣、疊數）整件加到倉庫的最後，從身上拿掉；倉庫不併疊、沒有容量（格子等 I5）。不認得的件照樣能放進倉庫（不需要規則） | 存檔把一件移進倉庫的既有寫法是 `StashOf`（審查後改名 `AddToStash`，第 4.7 節；`Save.cpp`：加在最後、不併疊，進場被拒的件也這樣搬）；倉庫沒有格與上限，併疊沒有依據 |
| **S4-J2** | **取り出す**（倉庫 → 身上）：照 `PlanPickup` 放（同種的疊先補、再放第一個空的格）；**放得下多少就搬多少**，放不下的留在倉庫那一件（疊數減少）；一點都放不下 → 不搬、不寫、說原因（`NoSlot`：沒有空的格；`NoRoom`：疊也滿了、格也滿了） | I2 撿地上的東西就是這樣（`GroundItems.cpp`：`left > 0` 時地上留剩下的）；商人的「全部放得進才給」（B3）是一筆交易多件東西、不能只給一半，倉庫一次只搬一件，剩下的還在倉庫、不會丟 |
| **S4-J3** | 取出不認得的件（物品表沒有）或狀態不合物品（`ResolvePickupContent` 的檢查：例槍帶 `count`）→ 不搬、說原因 | 身上的一件要能變成 World 的物品；不合的放進「身上」，下次進收「身上」的一段時會被 `PlanCarried` 退回倉庫，不如現在不搬 |
| **S4-J4** | 放進「身上」的步驟和商人共用：`GiveOffer` 的「存檔的身上 → `HeldEntry` → `PlanPickup` → 改副本」抽成一個共用的類別，商人與倉庫都用它；商人的行為不變（全部放得進才給） | 同一條規則一處寫（P11）；商人的測試照過就是證據 |
| **S4-J5** | 頁面：canvas `stash`，兩個清單（身上、倉庫），各自 ▲／▼ 選、一個按鈕（「預ける」「取り出す」）；結果行；「戻る」與 Esc 回遊戲。清單比畫得下的多時，畫選的那一列附近的幾列 | 照商人交易頁的按鍵寫法（`fixed_step_list`＋▲／▼＋一個動作鍵）；滑鼠拖放等 I4-ui 的元件（#414 第 5.1 節「可以和 I4-ui 共用」），本批不等它 |
| **S4-J6** | 頁面顯示的兩個清單每次都從存檔讀（打開時讀；搬動後是那次搬動讀到、寫下的存檔，第 4.7 節）；存檔讀不了 → 清單空、結果行說原因、不寫 | 存檔是唯一的來源；商人頁同樣不覆蓋讀不了的檔（存檔批 6.1） |

### 4.3 範圍與不碰

**範圍**：

- 純函式與存檔：`client/Stash`（`PutAway`、`TakeOut`、各自的 `…ToSave`：讀、算、有搬才寫一次）；放進身上的共用類別（S4-J4），`GiveOffer` 改用它。
- Client：提示 `PromptStash`（「[E] 倉庫を開く」）、`OpenStash`（`Playing` 時焦點是倉庫箱按 E）、`GamePage::Stash`、canvas `stash`（`assets/object_fps_pvp/ui/pvp_game.json`）、頁內的 System。
- 測試：純函式（`StashTests.cpp`）、Client（單人：開頁、預ける、取り出す、部分、放不下、讀不了、收「身上」的一段不搬、Esc；多人：只改自己的存檔）。
- 文件：本節、遊戲流程宣告（遊戲畫面的頁加 `Stash`）、dev_log。

**不碰**：World 的 `ItemIn` 與物品實體；Match、net、Gateway；Engine；商人的給法（只換成共用類別，行為不變）；存檔格式（欄位不變）；拖放（I4-ui）。

### 4.4 判定、測試、突變

測試標籤 `[st-…]`；突變 id `pvp-stash-…`。

| 判定 | 測試 | 突變 |
|---|---|---|
| S4-a 預ける：那一件連狀態加到倉庫最後、從身上拿掉；其他件、紀錄、`entry` 不變；不認得的件也能放 | `client: stash: putting away …` | `pvp-stash-put-loses-state`、`pvp-stash-put-keeps-carried` |
| S4-b 取り出す：照 `PlanPickup`（先補同種的疊、再放空格）；整件放得下 → 倉庫拿掉那一件 | `client: stash: taking out …` | `pvp-stash-take-ignores-stacks`、`pvp-stash-take-keeps-stashed` |
| S4-c 部分：放得下多少搬多少，剩下的留在倉庫（疊數減少） | `client: stash: a stack partly taken out …` | `pvp-stash-take-drops-rest` |
| S4-d 放不下、不認得、狀態不合 → 不搬、不寫（檔案逐位元組不變）、說原因 | `client: stash: what does not fit …` | `pvp-stash-take-no-room-taken`、`pvp-stash-take-unknown-taken` |
| S4-e 存檔讀不了 → 不寫；寫入失敗照實回 | `client: stash: … to the save …` | `sv-rewrite-if-writes-anyway`（與商人共用的 `RewriteSaveIf`，第 4.7 節）；讀不了不寫由 `mc-shop-unreadable-written` 守 |
| S4-f Client：看著倉庫箱提示「[E] 倉庫を開く」、E 開頁、兩個清單照存檔、按鈕搬動寫存檔、結果行、Esc 與戻る回遊戲；世界照常跑；別的東西按 E 不開倉庫頁 | `client: stash: a single player …` | `pvp-stash-prompt-missing`、`pvp-stash-opens-anywhere`、`pvp-stash-list-stale` |
| S4-g 收「身上」的一段不搬、說原因 | `client: stash: where the stage takes the carried items …` | `pvp-stash-takes-carried-edits` |
| S4-h 多人的安全屋：只改自己的存檔，Match 不知道 | `client: stash: in a multiplayer safehouse …` | （S4-f 的突變涵蓋） |
| S4-i 商人照舊（共用類別之後） | 既有 `client: merchants: …` 全過 | 既有 `mc-*` 突變照殺 |

### 4.5 停止條件

- 為了通過要改既有測試的判定（不是輸入資料）→ 停。
- 要改 Engine、Match、net、存檔格式，或要 Engine UI 沒有的元件 → 停。
- I4-data（`contents`）在本批中合進 gyo2 → 停，報主會話（照樹形寫要重新估）。
- 要用實機、或要使用者決定的事 → 停，報主會話。
- 估時 10～14 h（#414）；超過 1.5 倍停下回報。

### 4.6 既有突變的 `find` 跟著程式搬（不是改判定）

既有測試的判定一條都沒改（商人的測試照原樣全過）。S4-J4 把商人放進「身上」的步驟抽成共用的 `CarriedPlacer`、`OpenTalk` 與 `OpenStash` 共用「這一幀按了 E、焦點是哪一種物件」（`PressedAt`）、兩種提示共用 `PromptAt`，所以下列既有突變的程式搬了位置；`find`／`replace` 改成搬過去的程式，突變的意思不變，全部照殺。

| 突變 | 原本 | 現在 | 意思 |
|---|---|---|---|
| `mc-give-partial`、`mc-give-left-over`、`mc-give-once` | `GiveOffer` 裡的 `plan` | `GiveOffer` 裡的 `placed`（`CarriedPlacer::Place` 的結果） | 不變 |
| `mc-give-unseen-stacks` | 刪掉建 `held` 的那一行 | `PlanPickup` 收到空的 `held`（刪那一行在共用類別裡會越界，不是同一個意思） | 「身上的疊與格看不到」不變 |
| `mc-give-unknown-no-slot` | `GiveOffer` 的 `slotOf` | `CarriedPlacer::EntryOf` 的 `slot` | 不變 |
| `mc-prompt-no-focus` | `PromptMerchants` 本體 | `PromptAt` | 不變（沒有焦點時寫提示） |
| `mc-talk-no-focus`、`mc-talk-any-fixture` | `OpenTalk` 本體 | `OpenTalk` 的 `PressedAt` 之後、`PressedAt` 的種類判斷 | 不變 |

另外：`pvp-lobby-ui-not-drawn`、`pvp-settings-not-saved` 的 `find` 在 `origin/gyo2` 上就對不上（#445 留下的，已在批次表的後續小事），不在本批。

### 4.7 純粹 Code Review 的處理

Fable 5.2／high，只給 git 範圍 `d42c9b0ef..54ece6807`。12 條，正常流程沒有確定的 bug；F1 的無號數下溢只在頁面開著時存檔被別人改掉才會出現。

| # | 指出的 | 處理 | 理由 |
|---|---|---|---|
| F1 | 頁面用快取的那份組結果訊息、搬動只靠 index；`StashMove::save` 沒人用又讀第二次檔；`ReadStashVisit` 改了 `result` 要呼叫端還原；存檔被改掉時 `count - left` 會下溢 | **採用**：`StashMove` 加 `item`（搬了什麼：取出一疊時是搬走的那部分；拒絕時是存檔裡那一件），結果訊息只從移動結果組；頁面直接用 `moved->save`，只有讀寫失敗才重讀；`ReadStashVisit` 改成回傳讀不了的原因、不碰 `result`。client 測試加 `[st-page-behind]`（頁面開著時存檔被改：結果與清單照檔案）；突變 `pvp-stash-moved-whole`。比對預期物品（compare-and-swap）**不採用** | 存檔只有這個 Client 寫；改後訊息與清單都是那次搬動實際讀寫的存檔，不再有兩份真相 |
| F2 | `kStashRows = 5` 與畫布的 `max_items: 5` 寫兩處；捲動是遊戲層自製；商店清單沒有捲動 | **不採用**（轉後續） | 清單的捲動是 Engine UI 清單元件的機制（Engine 只取前 `maxItems` 列），改 Engine 是停止條件；轉主會話記進機制總覽 |
| F3 | 「收身上的一段不能改存檔」放在各頁的按鈕分支；提示照樣顯示、按下去才拒絕 | **不採用**（轉主會話） | 把一個 bool 包成具名函式擋不住新入口；改成在提示或開頁時就擋是行為改變（S4-P4 照商人的寫法），要主會話判 |
| F4 | 「讀 → 改 → 有變才寫」有三份 | **採用**：`Save` 加 `RewriteSaveIf`（`change` 回傳要不要寫），`RewriteSave`、`GiveOfferToSave`、倉庫的 `MoveInSave` 都走它；`MoveInSave` 不再是 template。突變 `sv-rewrite-if-writes-anyway` | 寫入協定只剩一處 |
| F5 | 每多一種物件就加兩個 System 與一個 tag，`ShowHud` 的 `after` 名單要逐一列 | **不採用**（記下） | 同 S1 第 3.7 節第 5 條：提示的串法是 Client 提示整體的整理 |
| F6 | `ClientWorld.cpp` 再塞一整頁；`StashVisit` 放整個 `PlayerSave` | **不採用**（轉後續） | 頁面拆檔要一起搬商人頁與共用的 `BackToGame`、`LogSaveFailure`、`kOverlay`，超出 S4；`StashVisit` 留整份存檔是因為 F1 之後頁面直接採用移動結果 |
| F7 | 結果型別兩層失敗；`PickupRefusal → StashRefusalCode` 用三元運算子 | **部分採用**：對應改成 `switch`（`RefusalOf`）；突變 `pvp-stash-no-slot-said-no-room`。`Result<StashMove, SaveFailure>` 的形狀**不採用** | 和商人的 `Result<GiveResult, SaveFailure>` 同一個形狀：拒絕是遊戲的結果，讀寫失敗是存檔的 |
| F8 | 倉庫能放進之後取不出的東西（例：疊的上限調小） | **不採用**（轉主會話） | 內容更新後怎麼處理不合規則的件是產品規則；S4-J3 定取出時不合就拒絕 |
| F9 | `CarriedPlacer` 偽造 `EntityId` 與越界的 definition | **不採用**（記下） | 從 `GiveOffer` 搬來的既有做法；改 `HeldEntry` 的識別要動 World 的 `PlanPickup` |
| F10 | `StashOf` 是名詞形卻在 push；頁面手寫 `CarriedItem → StashedItem`；`StashMoveText` 參數拆開 | **採用**：`StashOf` → `AddToStash`；手寫轉換與拆開的參數隨 F1 拿掉（`StashMoveText(const StashMove&, bool)`）。`ItemText` 的 0 不改 | 空彈匣的槍和不帶彈匣的件顯示相同，出貨內容沒有這種件 |
| F11 | action id 字串 if/else；`step` 傳 `size - 1` 會先下溢 | **部分採用**：`step` 改傳方向（`forward`），▲▼ 各合成一個分支。字串分派與寫死的文字**不採用** | 這個遊戲各頁既有的寫法 |
| F12 | 測試按 Tab 次數找按鈕；座標與靈敏度是字面值；頁面測試沒用 `SaveFolder`；單元測試用出貨內容 | **不採用** | 和同檔既有的頁面測試一致（`TempDirectory` 73 處、商人頁也按 Tab）；改成依元素聚焦要加測試輔助，屬整體整理 |

審查後跟著改的突變 `find`（意思不變）：`sv-save-rewrite-drops-rest`、`mc-shop-refused-to-stash`、`mc-shop-refused-written`、`mc-shop-record-cleared`（改到 `RewriteSaveIf` 的 `change` 裡）；`mc-shop-unreadable-written`（讀不了不寫的那一行搬到 `Save.cpp` 的 `RewriteSaveIf`）；`sv-settle-stashes-entered`、`pvp-stash-put-loses-state`（`AddToStash`）；`pvp-stash-take-no-room-taken`、`pvp-stash-take-bad-state-taken`、`pvp-stash-take-unknown-unsaid`、`pvp-stash-refused-written`、`pvp-stash-list-stale`、`pvp-stash-pick-ignored`（跟著 F1、F7、F11 的程式）。

### 4.8 跟上 gyo2（#432 I4-data：存檔第 2 版、「身上」是樹）

使用者 2026-12-06 對 #448 說了「合併」；合併前先把剛合進 gyo2 的 #432（`4323a55ce`）merge 進來（主會話交代）。#432 讓「身上」與倉庫的每一件都可以帶 `contents`（容器裡的件），規則是「照樹寫、整件不拆」（I4-data 宣告 4.5、4.9：被拒的容器連內容整件進倉庫、不拆）。和 S4 的「整件連同狀態搬」（S4-J1）一致，沒有矛盾，照下面寫：

| 代號 | 自判 | 依據 |
|---|---|---|
| **S4-J7** | 預ける：容器連內容整件加到倉庫最後（`AddToStash` 帶 `contents`，和 #432 的 `StashOf` 同一個寫法；`StashOf` 已在第 4.7 節改名）。取り出す：容器連內容整件放進它佔的格（`CarriedPlacer::Place` 收那件的內容，只放進新佔的格）；內容不在這裡逐件檢查，下次進場由 `PlanCarried` 照 I4-data 的規則處理（被拒的整件回倉庫） | I4-data 宣告 4.5「不拆」、4.9「整件（含 `contents`）」；倉庫頁拆內容就要決定裡面的件去哪，那是 I4-ui 的拖放 |
| **S4-J8** | 不是容器的件卻帶內容 → 取り出す拒絕（`BadState`，原因「contents for an item that is not a container」） | `PlanCarried` 對同一種件也拒絕（`Carried.cpp`）；疊的件會被併進別的疊，內容會掉 |
| **S4-J9** | 「身上」已有的容器在取出別的件時連內容照原樣留下（`CarriedPlacer` 複製整棵樹，只改疊的數量、在最後加一件） | 商人 `mc-give-keeps-contents`（#432）同一條：商人與倉庫共用 `CarriedPlacer` |

衝突兩檔：`Save.cpp`（#432 的 `SplitRefused`／`StashAll` 照收，`StashAll` 改呼叫 `AddToStash`）、`mutations.json`（`sv-settle-stashes-entered` 收 #432 的 `StashAll` 寫法）。`mc-give-contents-dropped`（#432）的 `find` 在 #432 的 `GiveOffer` 裡複製「身上」那一行；本線由 `CarriedPlacer` 的建構子複製，改指那裡，意思不變。`pvp-stash-put-loses-state`、`pvp-stash-moved-whole` 的 `find` 跟著帶 `contents` 的寫法。新測試 `client: stash: a container moves …`（`[st-contents]`）與「a box holding items」一案；新突變 `pvp-stash-put-drops-contents`、`pvp-stash-take-drops-contents`、`pvp-stash-placer-drops-contents`、`pvp-stash-take-contents-unchecked`。

