# I4-death 屍體、死亡與離場：事前宣告（`v8-arch-gyo2-inventory-i4-death`）

任務卡 2026-12-09（使用者在主會話說「全部開」，同時開 I4-death、I4-search、I4-ui、卡 1、卡 2）。範圍照 [I4 統合宣告](inventory-i4-integration-declaration.zh-Hant.md)（以下稱「I4 統合」）第 3.2 節 I4-death 一列；形狀（S4′、S11、S12、S13）由 I4 統合定。本份要改 I4 統合 S11 的一句（第 9.1 節 Q2），照 I4 統合第 7 節第 1 條交使用者核准；其餘不改形狀。

本份只寫 I4-death 的範圍、怎麼做、怎麼驗。核准前不實作。作者 Opus 5.5／high。

修訂 0（2026-12-09）：初稿。讀的現況：gyo2 `e487f7b13`（含 #450 I4-move `c00ccbc83`、#432 I4-data、#421 安全屋第一期 T、#404 存檔與 #406 斷線保留座位）。

修訂 1（2026-12-09）：照 I4-search 卡（宣告 draft #475）告知的交界補兩處漏寫的檔：`death` 的 `HashValue` 改了 digest 收的內容，`Rules.cpp` 的 `kRulesDigestTag` 要加一（兩卡都會改，後合的再加一）；測試支援 `WorldTestSupport.hpp` 的 `RulesFolder`／`kShippedStageFiles` 要有 `death_training.json`。屍體當翻找目標要的 `Interactable`、碰撞盒、`InteractionReach` 寫明由 I4-search 加（第 3.2、8.2、9.3 節）。不改設計。

修訂 2（2026-12-09）：I4-search 卡回覆（#475 修訂 1 `d34cfdbce`）：(1) 屍體只加 `Interactable` 與碰撞盒、不加自己的 `InteractionReach`（用規則的 `interaction.reach`），改第 3.2、9.3 節的寫法；(2) I4-search 的 `Searching`、`Revealed` 放進 `MoveItems` 的玩家 Query、不佔第 16 個參數——Q2 推薦 C 的理由「(A) 佔掉最後一個參數、I4-search 得先拆 `MoveItems`」不再成立，已拿掉；推薦仍是 C，理由只剩職責分開，A 與 C 的差距變小，照實寫明（第 9.1 節）。

修訂 3（2026-12-10）：Q1 已定為 A（使用者在主會話的 side chat 說「照建議，選 A」；主會話 HANDOFF `v8-arch-gyo2-1210-476-i4-death-q1-a`，gyo2 `721af4a41`）。主會話要求確認的「死亡片段的最後姿勢穩不穩」已讀碼確認，寫進第 4.7 節。Q2 未定。

修訂 4（2026-12-10）：Q2 定為 D（使用者在 side chat 選 D，理由：System 該涵蓋的是一大類，不是單一功能，類比微服務治理裡把細粒度服務用 group 組起來；S11 的改寫稿使用者回「S11 照稿」；主會話 HANDOFF `v8-arch-gyo2-1210-476-s11-rewrite-approved`，gyo2 `9954d10bc`）。D：新的「物品搬動」set `ItemMoveSet`，`LeaveCorpses` 與 `MoveItems` 都加入。排法照本卡對 side chat 原稿的更正：set 只宣告 after = {`JudgeShots`}，成員之間明寫 `LeaveCorpses` → `MoveItems`，`MoveItems` 照舊在 `JudgeInteractions` 之後，不加同步點；`Depart` 只共用函式。改第 0、3.1、4.4、4.5、5、7、8、9、10 節與 I4 統合 S11；並更正第 4.5 節原寫的「搜的人同一步看到的是已經在屍體上的件」（C 也錯）：屍體在該步 PostUpdate 結尾的同步點才出現，翻找從下一步起。

修訂 5（2026-12-10，實作中補記；不改形狀）：(1) 第 4.7 節補一個條件：顯示的 tick 還沒到 `Corpse::tick` 不畫屍體。別的玩家照內插的時間軸顯示、比確認的狀態晚幾步，屍體（確認的狀態）會比「玩家顯示成死的」先到，沒有這條件會有幾格同時畫活著的玩家和屍體；`(顯示的 tick − Corpse::tick)` 為負時本來就沒有姿勢可取。(2) 第 7.3 節的 `pvp-i4death-every-tick` 不加：死者在死的那一步已經把直屬的件都交給屍體，之後死著的每一步身上都是空的，`LeaveOnCorpse` 什麼都不做，拿掉 `lifeTick == now` 的行為相同（等價突變）；條件照留（寫明「這一步剛死的」、不每步走一遍死者的清單）。另加 `pvp-i4death-draw-early`（上面 (1) 的條件）與 `pvp-i4death-set-order-move`（`MoveItems` 不在 set 裡）。(3) 既有突變 3 個的 find 跟著搬過的碼改：`pvp-i4m-drop-top` 改指 `Sight.cpp`（往下找地面抽成 `GroundUnder`），`pvp-i4m-show-ground-container` 照 `ShowPlayers` 的新寫法，`pvp-client-fades-dropped` 照 `PoseCharacters` 抽出的擺姿勢函式（玩家與屍體共用）。

修訂 6（2026-12-10，離場；**待使用者核准，核准前離場不實作**）：主會話轉交使用者在 side chat 的決定（HANDOFF `v8-arch-gyo2-1210-476-departure-four-states`，gyo2 `ce0da1050`）。原話：「離場太范范了，描述準確些（掉線、手動退出、死亡、成功撤離）這4中狀態都不一樣。掉線：人物依然保留到結算為止。手動退出：人物等同於死亡。」「『掉線到結算，人還沒回來』這個直接刪掉沒問題，因為沒有玩家了。『手動退出』應該修改為等同於死亡。放棄回來（第五種，上一則沒列）系統無法知道玩家的抉擇，也無法判斷是網絡問題還是玩家程序崩潰。所以這個就按掉線處理。」本卡原本問的參數上限（`SeatHandedIn` 加生成屍體的參數會到 17 個）推薦的 B（訊息＋新 System）不選。照新分類重寫離場（新增第 4.8 節，第 4.4 節的離場各列改指它）；`items.on_departure` 拿掉，`death` 第 2 版只有 `on_death`（第 4.1 節）；拒絕重連（上繳帶另一個請求）的處理改 #404 已定的行為（save-loadout 宣告 6.3 修訂 10、disconnect-keep-seat 宣告 4.5 的「另一個請求」一列）；新增 Q3（field 的手動退出，第 9.1 節）。改第 0、4.1、4.3、4.4、4.8、7、8、9 節。 **更正 1**（同日，HANDOFF 同一列文末〈更正〉，gyo2 `e9a729258`）：原話「如果玩家拒絕重新就等同於死亡，和手動退出一個邏輯。」——上一版「放棄回來照掉線」作廢，拒絕重連與手動退出同樣等同死亡，由 Main 的新 System `LeaveAsDead` 處理（第 4.8 節）。

修訂 7（2026-12-10，3b 實作補記；修訂 6 已核准，Q3＝A，主會話 HANDOFF `v8-arch-gyo2-1210-476-rev6-approved-q3-a`）：(1) `NoteLeft` 留在做決定的地方（`LeaveOnRequest`、`Answer`）立刻記，不搬到 `LeaveAsDead`：人物的刪除到 stage 結尾才套用，同一 frame 的另一個上繳若看不到「已離開」，會再進一次 `Answer`；`LeaveAsDead` 因此 10 個參數（不帶 `MatchSeats`）。(2) 清單加入時去重（`LeaveAsDeadLater`）：`SeatHandedIn` 在同一 frame 可對同一個人物答兩次，不去重會留兩具屍體、件被複製。(3) `SeatHandedIn` 這一 frame 才入座的人物（Query 還看不到）被拒絕重連時照舊 `Depart`，和修訂 6 以前相同。(4) 突變：拒絕重連與手動退出共用 `LeaveAsDead`，`giveup-departs` 改成 `refuse-deletes`（不登記 `LeaveAsDead`）；既有 `ks-abandoned-kept`、`ks-leave-not-immediate` 的 find 跟著改。(2)(3) 是邊界情況，沒有專門測試。(5) Q3 A：`field`（keep）的手動退出與拒絕重連照舊刪人物與東西，既有 `HandInTests` 的判定不變（只改了一個案例的標題措辭）。

修訂 8（2026-12-10，設計審查〔Opus／high〕與純淨 Code Review〔Fable／high〕之後）：(1) Client 只在玩家死在**那一次**時不畫該屍體（`user → 顯示的 lifeTick`）；原本以 user 為準，同一個 user 再死時早先的屍體也消失（兩邊審查都抓到；第 4.7 節改寫，`ClientTests` 加「死兩次」、突變 `pvp-i4death-hide-older`）。(2) `LeaveAsDead` 遇到這一 frame 才入座的人物，留在清單到下一個 frame 再照規則處理；修訂 7 (3) 的 `Depart` 會讓同一 frame 生成的件失去 holder（修訂 6 以前的 `Depart` 也一樣），作廢（`HandInTests` 加案、突變 `pvp-i4death-seated-refused-lost`）。(3) 離場在 `corpse` 時也停掉換彈，和死亡一致（`HandInTests` 加案、突變 `pvp-i4death-leave-keeps-reload`）；`LeaveAsDead` 11 個參數。(4) `LeaveOnCorpse` 收成 `Corpses.cpp` 裡的一個非 template 函式（先看空手、再打射線、生成、改指），回傳有沒有留屍體；Client 的 `FrameMirror` 不另記屍體，用 `Keys<Corpse>`。(5) 第 7.2 節的守恆：`HandInTests` 加隨機的死亡、手動退出、拒絕重連、結算（`keep` 與 `corpse` 各一組，seed 固定），每 frame 檢查每件只有一處、holder 存在、件只隨結算（`keep` 也隨離場）離開 World。(6) 修訂 7 (2) 的理由更正：重複記時是後一次 `Insert` 蓋掉前一次——`corpse` 會留一具空屍體、件在第二具；`keep` 同一批實體刪兩次。(7) 沒採用的指出與理由：死亡改用訊息通知（Fixed 不寫訊息，RB-E8，修訂 3）；`ItemMoveSet` 拿掉（Q2＝D，使用者決定）；`Corpse::character` 拿掉（第 4.2 節為多角色預留）；屍體沒有結束條件（不在本份範圍，I4-search 與之後）；離場的 `keep` 意思和死亡不同（Q3＝A）；`leavingAsDead` 改成訊息（清單要跨 frame 留人，見 (2)）；Client 畫面交換拆檔、`PoseCharacters` 改成產出一份「要畫的身體」、`CorpseMatch` 改用 `PlayedMatch` 等整理（範圍外，記為之後的整理）。(8) 已知、接受：離場那一個 frame 直屬件多可見一個 frame（第 4.6 節）；遠端畫面屍體出現與人物移除可能差一個 tick（未確認，畫面上至多一 tick）。

修訂 9（2026-12-11，merge `origin/gyo2`〔含 #475 I4-search `58fa26f0a`〕；主會話轉交 I4-search 核准頁第 5 節的三件）：(1) `ShowPlayers` 的屍體一條由 I4-search 的規則取代：最外層 holder 是屍體的件，和地上的樹一樣，只給 `Revealed` 有它的連線（翻出時連 `Stack` 的數量）。翻找現在還不認屍體（屍體一案排在本線合併後），所以實際上仍對所有 Peer 藏，第 4.6 節的行為不變。(2) `Rules.cpp` 的 digest 標籤兩卡都從 `rules/11` 改成 `rules/12`，本線後合，再加一成 `rules/13`。(3) `SearchItems` 在 FixedUpdate 的 Last：死的玩家（`life != Alive`）的翻找在那一步停（I4-search 本來就這樣寫），`LeaveAsDead` 刪人物時 `Searching`、`Revealed` 跟著刪，本線不用改。(4) I4 統合的修訂號：I4-search 先占了修訂 7，本線的原修訂 7（S11）、8（`on_departure`）改號成 8、9。衝突的解法：統合宣告 S11 取本線、S12 取 I4-search；`InventoryRulesTests` 的死亡規則與翻找規則兩個案例並列；`PickupTests` 守恆案 (f) 的藏起條件合成「容器裡或屍體上、不是自己的樹、沒翻出」。

---

## 0. 結論先講

例：A、B 在訓練圖 `pvp_training_v1`（場地 `training`）。A 背著背包（裡面兩盒釘子），主武器欄有一把 AK。B 打死 A：那一步 Match 在 A 腳下的地面生成一具**屍體**（新實體），AK 改成 `ItemIn{屍體, 主武器欄的格號}`、背包改成 `ItemIn{屍體, 背包欄的格號}`，背包裡的釘子不動（還是 `ItemIn{背包, …}`）。誰都看不到屍體上有什麼（翻出給搜的人是 I4-search）。三秒後 A 重生，兩手空空（拳頭）。換到 `field`（其他五張圖）：A 死了東西留在身上、重生時還在（照舊）；A 中途按「この対戦を離れる」離開，原地留下屍體，東西在屍體上。A 結算撤離時（`EndRound`，東西隨 `CarriedOut` 帶走），照舊刪除，不留屍體。

1. **規則在資料裡**（Q3′）：`rules/death_rules.json` 升第 2 版，加 `items`：`on_death`（`keep`／`corpse`），必填（修訂 6 拿掉 `on_departure`）。出貨：新增 `rules/death_training.json`（`corpse`），`stages/training.json` 的 `death` 指向它；`field`、`safehouse` 照用 `death_rules.json`（`keep`）。程式只照讀到的值做。
2. **屍體（S13）**：新 component `Corpse{character, user, at, yaw, tick}`，Match 寫、複製給 Client、不回滾。死者身上**直屬的件**改插 `ItemIn{屍體, 原格號}`；容器裡的件不動，整棵樹跟著容器走。`character` 是死者的角色（現在只有玩家的角色；怪物線 M1 把角色改成表、M4 傳怪物的），屍體的格清單照它取。
3. **沒有東西就沒有屍體**：屍體是放死者物品的 holder；死者身上什麼都沒有就不生成。這一條同時處理「已經留過屍體的死者再離場」（身上已經空了），不另寫分支。
4. **離場照狀態分開**（修訂 6，第 4.8 節，2026-12-10 核准，Q3＝A）：掉線留到結算、到結算還沒回來刪除、成功撤離交 `CarriedOut` 後刪除（三者不改）；手動退出與拒絕重連等同死亡（照 `on_death`，Main 的新 System `LeaveAsDead`）。
5. **死亡的轉移在哪一步做**（Q2＝D）：Match／Local 的新 System `LeaveCorpses`（FixedUpdate/PostUpdate），找「這一步剛死的」玩家；它和漏斗 `MoveItems` 都屬「物品搬動」set `ItemMoveSet`（set 排在 `JudgeShots` 之後；set 裡 `LeaveCorpses` 在 `MoveItems` 之前）。離場在 `Depart`（Main/Update）呼叫同一個函式。之後新的搬動情境（例：怪物掉落）也進這個 set。
6. **可見性**：最外層 holder 是屍體的件，對所有 Peer 藏起來（S12 的「藏」那一半；翻出給搜的人在 I4-search）。
7. **屍體畫出來**（Q1＝A）：Client 用角色模型、死亡片段的姿勢畫屍體；死者的玩家還在、還是死的時候不畫屍體（那時畫的是玩家本身），重生之後換成屍體，同一個姿勢接上。
8. **既有測試的預設場地是 `training`**：訓練圖改成死亡留屍體後，跑死亡的既有測試會變；每一條照「改判定的檢證」處理（第 6 節），合併前交使用者確認。

上段（權威、防複製：離場與死亡時物品的轉移；資料格式 `death` 第 2 版；新的複製 component）。模型／檔位：實作 Opus／high、設計審查 Opus／high、檢證 Opus／high、純淨 Code Review Fable／high（機制級）。xhigh 不預設，需要調查時先問。估時 3～3.5 天（I4 統合粗估 1.5～2 天；多了屍體的畫法〔Q1〕約 0.75 天、既有測試的檢證約 0.5 天、Local 與四種離場的案例約 0.25 天；Q2＝D 的 set 與排序接線測試約 0.1 天，在原估時的範圍內）。

---

## 1. 現況（讀程式得到的，gyo2 `e487f7b13`）

| 處 | 現在 | 證據 |
|---|---|---|
| 死亡 | `Die` 設 `life = Dead`、`lifeTick = now`、`respawnTick`；從 `JudgeShots`（Match／Local）與 `MovePlayers`（兩端，Client 預測自己；摔傷與掉出地圖）呼叫 | `src/world/PvpWorld.cpp:510-516`、`:553`、`:762` |
| 重生 | `RespawnPlayers`：死的玩家到時間回最遠的出生點，**帶著身上的件**（彈匣補滿、`ActiveItem` 指第一個有武器的格） | `PvpWorld.cpp:837-875` |
| 離場 | `Depart`：`DespawnHeld` 遞迴刪掉身上的件（I4-data 已提前做），再刪玩家。呼叫的五處：`LeaveOnRequest`、`ExpireVacantSeats`（經 `DepartVacant`）、上繳表的「換了請求」（`HandInDesk::Answer`）、`SettleRounds` 的結算與「結算時還沒回來」 | `PvpWorld.cpp:931-969`、`:1010-1078`、`:1256-1267`、`:1390-1420` |
| 死亡規則 | `DeathRules{respawnSeconds}`；第 1 版、`after_death.respawn.seconds`；`death` 種類兩端必填；`HashValue` 只算秒數 | `src/sim/DeathRules.cpp:10-35`；`src/world/Rules.cpp:68`；`src/world/ContentHash.cpp:84` |
| 場地規則 | `training`、`field`、`safehouse` 的 `death` 都指 `rules/death_rules.json`；`stages.json` 第一個（`training`）是預設 | `assets/object_fps_pvp/stages/*.json` |
| 漏斗 | `MoveItems`（Match／Local，FixedUpdate/PostUpdate，`JudgeInteractions` 之後；不重演）：E 與請求；參數 15 個（Kernel 上限 16） | `src/world/GroundItems.cpp:454-505`、`:508-521`；I4-move 宣告修訂 3 |
| 交互 | `JudgeInteractions` 只收活著的人的 E | `src/world/Interaction.cpp:55` |
| 可見性 | `ShowPlayers`：直接 holder 是物品的件（容器裡的）只給最外層 holder 是自己玩家的 Peer；直接 holder 是玩家的件誰都看得到 | `PvpWorld.cpp:1466-1528` |
| 格清單 | 角色只有一個：`GameRules::slots`（`character.json` 的 `equipment_slots`）；`OwnTree::SlotsOf` 角色取它、容器取物品的 `container` | `include/.../world/Components.hpp:332`；`GroundItems.cpp:182-185` |
| 畫玩家 | `PoseCharacters`／`AddCharacters`：別的玩家（含死的，死亡片段播到重生）；自己不畫；死亡片段 `LowerClip::Death` 從 `lifeTick` 起算 | `src/client/ClientWorld.cpp:921-1040`；`src/sim/PlayerAnimation.cpp:210-214` |
| 命令的套用 | 一個 System 的 Spawn、Insert、Despawn 照記錄的順序在同步點套用 | `engine/ecs/kernel/include/engine/kernel/Params.hpp:648`、`:703-711` |

---

## 2. 前提表

### 2.1 已定的前提（本份不推翻）

| # | 前提 | 誰定的 | 掛在它上面的 |
|---|---|---|---|
| P1 | 屍體是**新的實體**；死者的件改插 `ItemIn{屍體, 原格號}` | I4 統合 S13、第 6.1 節第 7 條（已核准） | 第 4.2 節 |
| P2 | 屍體留不留寫在場地規則的 `death`，預設：訓練圖死亡留、其他照舊、離場都留 | 使用者 Q3′（HANDOFF `v8-arch-gyo2-i4-rev2-q3-q4`） | 第 4.1 節 |
| P3 | 不加交出閘門，接受收據寫入前的縫 | 使用者 Q2＝B（`-inventory-i4-q1-q3`） | 不做閘門 |
| P4 | 結算時還沒回來照死亡算，I4 不為那一刻加特例 | `-seat-hold-until-round-end`；I4 統合第 6.1 節第 12 條 | 第 4.4 節 |
| P5 | 怪物與玩家同一種屍體；格清單指死者的角色資料 | I4 統合 S13、第 3.3 節怪物一列；怪物 U5 C | `Corpse::character` |
| P6 | 物品位置不回滾；只有權威改物品的位置 | `-inventory-u4`（防複製六條） | `LeaveCorpses` 只在 Match／Local |
| P7 | 屍體何時消失、能不能被搬不在 I4（I7 或撤離模式） | I4 統合第 9 節 | 第 3.2 節 |

### 2.2 Engine 還是作者

全部是作者（Object_PvP）的事：屍體、規則、轉移、可見性都用現有的 Kernel 關係與 net 的 `Hide`（I4-net N1）。Engine 不改。

---

## 3. 範圍

### 3.1 做

- `death` 第 2 版：`items.on_death`（修訂 6 拿掉 `items.on_departure`；讀檔、`HashValue`、`Rules.cpp` 的 `kRulesDigestTag` 加一、出貨的兩個檔、`stages/training.json` 改指向；測試支援 `WorldTestSupport.hpp` 的 `RulesFolder`／`kShippedStageFiles` 跟著出貨的檔）。
- `Corpse` component（權威登記 `NoRollback`、net 複製與 codec）。
- 轉移函式（死亡與離場共用）、`LeaveCorpses` System、`Depart` 分成「結算帶走」與「離場」。
- `ItemMoveSet`（Q2＝D）：set label（放 `GroundItems.hpp`，和 `MoveItems` 一起；名字照現有的 `CheckSet`、`InputSet`）、`r.Set` 宣告在 Fixed schedule、after = {`JudgeShots`}；`LeaveCorpses` 與 `MoveItems` 的 mount 加入。
- `ShowPlayers`：最外層 holder 是屍體的件藏起來。
- Client：屍體的畫法（Q1＝A）。
- 測試、守恆擴到死亡與離場、D184 突變、既有測試的檢證（第 6 節）、dev_log。
- I4 統合 S11 的那一句（Q2＝D，照使用者核准的改寫稿；本 PR 改，見第 4.5 節末）。
- `docs/object_fps_pvp/assets.zh-Hant.md` 的規則樹加 `death_training.json`。

### 3.2 不碰

- 翻找、開始搜、已翻出、從屍體拿東西（I4-search）；屍體當翻找目標要的 `Interactable` 與碰撞盒也是 I4-search 加（照 `Corpse` 認屍體；交互距離用規則的 `interaction.reach`）。
- 背包與屍體的畫面（I4-ui）、結算畫面。
- 怪物的掉落與擲骰（M4、I7）；屍體何時消失、能不能搬（I7）。
- 交出閘門（Q2＝B）。
- 存檔：單機死亡不丟、聯機的「身上」照 #404（屍體只在 World 裡）。

---

## 4. 設計

### 4.1 規則：`death` 第 2 版（Q3′）

```json
{ "version": 2,
  "after_death": { "respawn": { "seconds": 3 } },
  "items": { "on_death": "keep" } }
```

- `items.on_death`：`keep`（照舊，重生時還在身上）或 `corpse`（死的那一步留屍體）。手動退出等同死亡，也照它（第 4.8 節）。
- ~~`items.on_departure`：`remove`（照舊刪除）或 `corpse`（留屍體）。~~ 修訂 6 拿掉：照新分類沒有一條離場路徑讀它（第 4.8 節）。
- 必填；其他鍵（含 `on_departure`）是讀檔錯誤（`OnlyMembers`）；第 1 版是讀檔錯誤。先例：I4-move 把地上物品表升第 2 版、新鍵必填、第 1 版不讀（I4-move 宣告修訂 3）。
- `sim::DeathRules` 加兩個 enum 成員；`HashValue` 加進去（才會進 `rulesDigest`）。
- 出貨：`rules/death_rules.json` → `keep`（`field`、`safehouse`）；新增 `rules/death_training.json` → `corpse`（修訂 6 前兩檔各多一個 `on_departure: corpse`），`stages/training.json` 的 `death` 指向它。安全屋沒有物品實體，用不到這兩欄（I4 統合修訂 3 拿掉了替安全屋填值），照用共用的檔即可。

### 4.2 屍體（S13）

```cpp
// A dead character's items, left where it fell (inventory-i4-integration S13).
struct Corpse final {
    std::uint32_t character = 0;  // the dead's character: its equipment slots are the corpse's slots
    std::uint64_t user = 0;       // the dead player's user (0: not a player, e.g. a monster)
    Math::Vec3 at;                // on the floor under the dead body
    float yaw = 0.0F;
    std::uint64_t tick = 0;       // the step it was left (the death clip's start)
};
```

- **新實體**，Match（或 Local）生成；權威登記 `NoRollback`，排在現有的之後（既有的 digest 位置不動）；net 複製（所有人都看得到屍體本身）。Client 上有屍體，屍體上的件才不會因「目標不在」被扣下（`WithholdEntity`）。
- `character`：死者角色的索引。現在只有玩家的角色（`GameRules::slots`），值是 0。怪物線 M1 把 `GameRules` 改成角色表（怪物研究第 13 節 M1 一列），M4 生成怪物屍體時傳怪物的索引；`OwnTree::SlotsOf` 一類的查法改成照 `Corpse::character` 取格清單。屍體的形狀不用為怪物再改。
- `user`：給 Client 決定畫不畫（第 4.7 節）；怪物是 0。
- `at`：死的那一步，從死者的腳往下找第一個面（和丟下 `DropPlace` 同一種往下的射線）；找不到（掉出地圖）就是腳的位置——掉出地圖的人留下的屍體在地圖外，拿不回來，和「掉出去」一致，不另處理。
- `tick`：死亡片段從這一步起算（和玩家的 `lifeTick` 同值）。
- 欄位比 I4 統合 S13 寫的多 `user`、`tick`：I4 統合第 2.2 節「欄位細節由引入它的子批定」，意思不變。

### 4.3 轉移（死亡與離場共用一個函式）

`LeaveItems(dead, way)`，`way` 是 `corpse` 或 `remove`：

- `dead` 身上沒有直屬的件 → 什麼都不做（不生成屍體）。
- `corpse` → 生成屍體；`dead` 的每件直屬件 `Insert(ItemIn{屍體, 原格號})`（關係改指新的 holder，舊的那邊自動移除；同 Bevy 的 relationship 換 target：`bevy_ecs/src/relationship/mod.rs:150-245`）。容器裡的件不動。
- `remove` → `DespawnHeld`（現有，遞迴、深的先）。
- 同一個 System 的命令照記錄順序套用（`Params.hpp:648`）：先生成屍體、再改 `ItemIn`、（離場時）最後刪玩家，同步點之後沒有任何一步看到「件不在任何地方」。

`ActiveItem`：死亡留屍體後，死者的 `ActiveItem` 可能指著空了的格；死的人不能開槍，重生時 `RespawnPlayers` 照「第一個有武器的格」重設（沒有＝0，拳頭）。不另改。

### 4.4 誰在什麼時候呼叫

| 情況 | 現在 | 改成 | 依據 |
|---|---|---|---|
| 被打死、摔死、掉出地圖（Match、Local） | 東西留在身上 | `LeaveCorpses` 在那一步照 `on_death`：`keep` 不動、`corpse` → `LeaveItems(玩家, corpse)` | Q3′ |
| 斷線保留座位（#406）中被打死 | 同上 | 同上（保留中的玩家就是一般的玩家實體，不另寫） | I4 統合第 3.3 節 #406 一列 |
| 離場的各種情況 | — | **修訂 6 起照第 4.8 節**（下面四列是修訂 5 以前的寫法，作廢） | 修訂 6 |
| ~~主動離開（`LeaveOnRequest`）~~ | ~~`Depart` 刪除~~ | ~~`LeaveItems(玩家, on_departure)` 後刪玩家~~ | ~~Q3′~~ |
| ~~保留的座位到期（`ExpireVacantSeats`）~~ | ~~同上~~ | ~~同上~~ | ~~Q3′~~ |
| ~~上繳時換了請求（放棄這個玩家）~~ | ~~同上~~ | ~~同上~~ | ~~Q3′~~ |
| ~~結算時還沒回來（`SettleRounds` → `DepartVacant`）~~ | ~~同上~~ | ~~同上~~ | ~~P4~~ |
| 結算帶走（`SettleRounds`，寫了 `CarriedOut`） | 同上 | **照舊刪除**：東西已隨 `CarriedOut` 帶走，留屍體就多出一份 | 防複製第 5 條 |

**`LeaveCorpses`**：Match 與 Local（`FixedSystem(..., Networked(setup))`，同 `MoveItems`），FixedUpdate/PostUpdate，屬 `ItemMoveSet`（set 的 after = {`JudgeShots`}；`LeaveCorpses` 的 mount 寫 before = {`MoveItems`}；`MoveItems` 照舊 after = {`JudgeInteractions`}）。解出的順序：`JudgeShots` → `LeaveCorpses` → …（`RespawnPlayers`、`JudgeInteractions`）… → `MoveItems`；set 在 plan 裡不是連續的一段（Bevy 的 SystemSet 也只是排序的對象），不影響正確性；`SkipDuringResimulation`（同 `MoveItems`：寫不回滾的決定資料，Match 不回滾、Client 不跑）。找「這一步剛死的」：`life == Dead && lifeTick == now`（`MovePlayers` 與 `JudgeShots` 都在它之前；重生秒數必為正，同一步不會死了又活），照 EntityId 由小到大。不用訊息：Fixed 裡寫訊息會被 rollback 的 RB-E8 拒絕（I4-move 宣告修訂 3 的理由同）。

~~**`Depart` 分兩個**：`Depart(player, way)` 走 `LeaveItems`；`SettleRounds` 的結算那一條用 `way = remove`，其他四處用 `on_departure`。~~ 修訂 6：`Depart` 不變（刪人物與東西），只剩人已經不在的路徑用它；手動退出改走第 4.8 節。

### 4.5 和漏斗的先後

- 死的人自己的 E 不會進漏斗（`Interaction.cpp:55`），請求被拒（`NotAlive`）。
- 別人在 I4-death 碰不到屍體上的件（`MoveItems` 的「碰得到」只認自己的樹）。
- **同一步裡漏斗看到的是轉移前的狀態**（修訂 4 更正）：Kernel 不自動插同步點（和 Bevy 的 `auto_insert_apply_deferred.rs:27-70` 不同），命令只在宣告的同步點與每個 stage 結尾套用（`Scheduler.cpp:3-8`）；遊戲沒有宣告任何同步點。所以 `LeaveCorpses` 的命令（生成屍體、改 `ItemIn`）在 PostUpdate 結尾才套用：屍體在該步結尾出現，翻找（I4-search）從下一步起。這一步漏斗裡件還指著死者，但死者的請求被拒、別人碰不到，所以沒有人動得到。同步點照 (EntityId, ComponentId, planPos, recSeq) 套用、同一件同一 component 後跑的贏（`World.cpp` 同步點第 5 步）；照上面的理由兩邊不會插同一件，而且兩個 System 延後寫同一個 component，Kernel 本來就給固定順序。不加同步點（要改 Host 給的 schedule 形狀，沒有收益）。
- 離場在 Main/Update，漏斗在 Fixed；兩者之間有同步點，後跑的讀到先跑的結果。離場的玩家不在了，它之後的請求是 `NoPlayer`。`Depart` 進不了 `ItemMoveSet`：set 屬於一個 schedule（`Declarations.hpp:124-130`），`Depart` 也不是 System（是幾個離場 System 呼叫的函式，`PvpWorld.cpp:947`）；只共用轉移函式（和 A、C 相同）。
- **I4 統合 S11 改成**（使用者核准的稿，只換那一句，「拒絕只說發生了什麼…」以後不動）：「**Match 上改物品位置的 System 都屬『物品搬動』set（`ItemMoveSet`），改位置的規則只有一套**：漏斗 System 處理 E 撿起（I2 的 `Interacted`）與請求，固定順序（玩家 EntityId 由小到大、同一人照請求順序），自己記「這一步已經動過的」；死亡的轉移是 set 裡排在漏斗之前的獨立 System；死亡與離場的轉移用同一個函式（離場在 Main 的 `Depart`，不在 Fixed 的 set 裡，兩者之間隔著同步點）。之後新的搬動情境（例：怪物掉落）進同一個 set。」

### 4.6 可見性（S12 的「藏」那一半）

`ShowPlayers` 現在只把「直接 holder 是物品」的件算進「容器裡的」。改成：沿 `ItemIn` 走到最外層 holder，**最外層是屍體**的件也算——對所有 Peer `Hide`（屍體沒有「自己的玩家」）。手動退出、拒絕重連（Main 的 `LeaveAsDead`）那一個 frame，`ShowPlayers` 還看到件在人物身上（命令在 stage 結尾才套用），直屬件會多可見一個 frame；這些件本來就掛在那個人物身上、誰都看得到，容器的內容與私人資料不變，不洩漏新資訊，接受（修訂 8）。死亡（Fixed）沒有這一 frame。屍體上的容器的內容本來就因最外層不是自己而藏。私人資料（`Magazine`、`Stack`）不給任何人。I4-search 再加「翻出給搜的人」（修訂 9：合併後已照 I4-search 的規則寫成「只給 `Revealed` 有它的連線」；翻找還不認屍體，所以目前仍對所有 Peer 藏）。

### 4.7 Client：屍體的畫法（Q1＝A，2026-12-10 定）

- Sim World 的畫面交換（`WorldSnapshot`）帶屍體（`Corpse` 的值）；Frame World 每具屍體用角色模型畫，姿勢是死亡片段在 `(顯示的 tick − Corpse::tick)` 的那一格（和死的玩家同一條時間軸：別的玩家照內插的時間軸，`ClientWorld.cpp:930-934`）。
- **最後姿勢是穩的**（讀碼確認）：`PlayerAnimation.cpp:211-212` 給的時間不設上限（`now − lifeSeconds`），但 `CharacterRig.cpp:391-393` 用 `Model::Wrap::Clamp` 取樣死亡片段；`Keyframes.hpp:62-66` 的 `WrapTime` 在 Clamp 時不改時間、超過最後一個 key 就取最後一個值。所以屍體放多久都停在片段的最後一格，不會從頭再播。屍體照用同一條取樣路徑，不另寫。
- **還沒到不畫**（修訂 5）：顯示的 tick 還沒到 `Corpse::tick` → 不畫（屍體比內插顯示的死亡先到 Client）。
- **不重複畫**：`Corpse::user` 的玩家還在、而且死在**這具屍體的那一次**（顯示的 `lifeTick == Corpse::tick`，修訂 8）→ 不畫屍體；同一個 user 早先留下的屍體照畫（那時畫的是玩家本身；自己死的時候鏡頭在自己身上，自己的身體本來就不畫，屍體也不畫）。重生後玩家換到出生點，屍體從同一個姿勢接上。離場的人沒有玩家 → 一律畫。
- 不畫屍體上的件（第三人稱只畫角色手上的武器，`#410`）。
- 測試照「每層只測自己的」：只測遊戲層的接線（屍體出現在 Frame World、`user` 的玩家活著或不在時畫、死著時不畫）。

---

### 4.8 離場：照狀態分開（修訂 6，含更正 1；2026-12-10 核准，Q3＝A；實作補記見修訂 7、8）

讀碼確認（本卡 head `808605e4c`，`PvpWorld.cpp`；side chat 的分類照 gyo2 查過，行號在本卡的分支上移了約 +3）：

| 狀態 | 現在 | 修訂 6 | 依據 |
|---|---|---|---|
| **掉線**（連線斷） | 人物留在空座位（`SeatPlayers`，`:1192`）；出貨 `rules/seat_rules.json` 只有 `{"version": 1}`、沒有 `hold_seconds`，`ExpireVacantSeats`（`:1265-1277`）不讓它到期 → 留到結算 | **不改** | 原話「掉線：人物依然保留到結算為止」 |
| 掉線、作者設了 `hold_seconds` 而到期 | `DepartVacant` 刪人物與東西 | **不改**（同下一列：人沒回來；出貨不會走到） | 本卡判（同類） |
| **掉線到結算，人還沒回來** | `SettleRounds` → `DepartVacant`（`:1412-1415`）刪人物與東西 | **不改** | 原話「直接刪掉沒問題，因為沒有玩家了」 |
| **手動退出**（`LeaveMatch` → `LeaveOnRequest`，`:1059-1084`） | `Depart` 刪人物與東西、`NoteLeft`、回 `LeftMatch` | **等同死亡**（下面「等同死亡」） | 原話「手動退出：人物等同於死亡」；Q3 |
| **拒絕重連**（上繳帶另一個請求：`HandInDesk::Answer`，`:1019-1050`） | 人物 `Depart` 刪除、`NoteLeft`、關新連線，連帶關掉同 user 控制人物的舊連線 | **等同死亡**，和手動退出同一個邏輯；新連線照舊關掉（(a)） | 更正 1 原話「如果玩家拒絕重新就等同於死亡，和手動退出一個邏輯。」 |
| **死亡** | 東西留在身上 | `LeaveCorpses` 照 `on_death`（第 4.4 節，不變） | Q3′ |
| **成功撤離** | `SettleRounds` 交 `CarriedOut` 後刪除 | **不改** | 防複製第 5 條 |

更正 1（2026-12-10，主會話轉交，HANDOFF `v8-arch-gyo2-1210-476-departure-four-states` 文末〈更正〉，gyo2 `e9a729258`）：上一版的「放棄回來照掉線（人物照留）」作廢，改成等同死亡。

**等同死亡**（手動退出、拒絕重連共用）：照 `on_death`——`corpse` → 在人物腳下留屍體、直屬件改指屍體（`LeaveOnCorpse`，和 `LeaveCorpses` 同一個函式）；`keep` → 東西跟人物一起刪（不重生，沒有「留在身上」的對象；Q3）。之後刪人物；user 記離開（`NoteLeft`，(b)）。

**「放棄這局」的實際路徑（讀碼，未實際跑過）**：Client 重連畫面按 `pvp.resume_abandon`（確認後）→ `End` → `EndResume`（`client/ResumeScreen.cpp:217-218`、`:233-237`）：只在本機改存檔（`AbandonEntry`，`client/Save.cpp:363-372`：有收據時記一次死亡、清掉 entry），然後回開始畫面。**這一刻不送任何東西給 Match**，Match 照掉線保留人物。拒絕要等到同一個 user 帶**另一個請求**連進同一個 Match 才知道，路徑有兩條：(1) 回大廳再進同一個房間：已開始的房間仍保留成員，成員查房間會拿到同一個 Match 的新票（`services/rooms/rooms.go:204-215`），Client 看到 `started`＋`connect` 就自動進遊戲（`client/RoomScreen.cpp:161-176`），entry 已清，`EnterGame` 做新的請求（`client/Screens.cpp:337-343`）；(2) 同一個 user 從另一台機器（另一份存檔，請求不同）連進來。直連 `--connect` 同理。伺服器分不出 (1) 與 (2)，**兩者都等同死亡**：換機器重進的人，舊人物會死（照 `on_death` 留屍體或刪），新連線不入座。按了放棄、之後再也沒連回來：人物照掉線留到結算，結算時「人還沒回來」那一列刪除（東西沒了，和 Client 已記的死亡一致）。

**(a) 拒絕重連的新連線怎麼處理：照舊不入座、關掉（推薦）。** 和手動退出同一個邏輯：手動退出後 user 記離開、之後的連線在 `TakeHandIns` 被「已離開」擋下；拒絕重連照樣記離開，所以帶新請求的這條連線關掉（理由照舊 `"left the match"`），不回收據、不照它的清單做新人物。不會有同一個 user 兩個人物：一個 user 只有一筆 entry（`SeatedPlayers::entries`），entry 的人物還在時任何上繳都進 `Answer`；人物等同死亡之後 user 已記離開。另一個做法是讓新請求入座成一個新人物（「放棄這局、再開一局」），但那就和手動退出不同邏輯（手動退出不能再回），也要讓一局裡同一個 user 有第二筆 entry；不推薦。控制中的舊連線照舊關掉（人物死了，它沒有東西可控制）。
- **改 #404 已定的行為**：save-loadout 宣告 6.3（修訂 10）與 disconnect-keep-seat 宣告 4.5 的「另一個請求：玩家離場（刪人物與東西）」改成「玩家等同死亡（照 `on_death`）」；記離開、關連線不變。舊的理由是「另一個請求＝使用者放棄了這個人物」，新的理由是更正 1 的原話（拒絕重連等同死亡，和手動退出一個邏輯）。兩份宣告在本份核准後各加一行指向這裡（本 PR 內做）。

**死亡在哪一步發生：在 Main/Update，不交給 Fixed 的 `LeaveCorpses`。** `Answer`（`TakeHandIns`、`SeatHandedIn` 呼叫）與 `LeaveOnRequest` 都在 Main/Update；`LeaveCorpses` 在 Fixed、找的是「這一步剛死的」（`lifeTick == now`）。交給它要讓人物多留到下一個 fixed step、先設成死的、擋住重生、之後再刪，一個 frame 跑幾個 fixed step 也不固定（0 或多個），等於修訂 3 的 Q2 (B) 被否決的理由（離場的人多留一步、還會被打、座位與結算跟著等）。改成：
- 兩處只做決定：`LeaveOnRequest` 照舊拿掉控制、回 `LeftMatch`；`Answer` 照舊拿掉控制、關連線、清空座位。兩者把人物記進 `SeatedPlayers` 的「這一 frame 要等同死亡的人」（新欄位，`std::vector<K::EntityId>`），不自己刪。
- 新 System **`LeaveAsDead`**（Main/Update，after `LeaveOnRequest`、`TakeHandIns`、`SeatHandedIn`，before `SettleRounds`）：照順序處理那一份清單——`on_death == corpse` 時停掉手上武器的換彈（和死亡的 `Die` 一樣）、`LeaveOnCorpse`（身上有東西才在腳下留屍體，`tick` 是這一刻的 `Tick`）然後只刪人物實體；否則（`keep`、身上沒東西）`Depart`（刪人物與東西）。`NoteLeft` 在做決定的地方就記（修訂 7 (1)）。這一 frame 才入座、Query 還看不到的人物留在清單到下一個 frame（修訂 8）。
- 命令在 Update 結尾的同步點一起套用（生成屍體 → 改 `ItemIn`；刪人物在同一批），沒有一步看到件不在任何地方。屍體的 `tick` 就是死亡片段的起點，Client 畫屍體時從頭播（第 4.7 節，`user` 的玩家不在 → 畫）。
- 函式與手動退出、死亡共用（`LeaveOnCorpse`、`CorpseAt`）；和 Fixed 的 `LeaveCorpses` 隔著同步點，同修訂 4 的 S11（「離場在 Main，不在 Fixed 的 set 裡」）。

**(b) `NoteLeft` 留不留：推薦留**（手動退出、拒絕重連都一樣）。機制：人物（和它的東西或屍體）已處理完；若不記離開，同一個請求再上繳時 entry 的人物已不在，會被當成新的入座、照清單再做一份東西 → 屍體上一份、新人物身上一份（防複製第 5 條）。`NoteLeft` 只在「上繳才入座」的場地生效（`waitForHandIn`，`:964-967`）；訓練圖不帶東西進來，再進來是空手的新人物，不受影響。別家：Tarkov、Hunt: Showdown 這類撤離射擊，離開一局等同死亡、不能再回同一局——**只有記憶，沒有源碼可查，未確認**；參考引擎（Bevy、lightyear、Unity Netcode）都不管這一層規則，沒有對照。

**(c) 參數重算，16 上限不再成立：**

| System | 修訂 5 以前的方案 | 修訂 6（更正 1） |
|---|---|---|
| `SeatHandedIn` | 16 → 17（`Answer` 要生成屍體） | 16 → **14**：`Answer` 只記清單，`HandInDesk` 拿掉 `held`、`despawn`（`SeatHandedIn` 只為 `Answer` 帶它們） |
| `TakeHandIns` | 13 → 14 | 13 → **11**（同上） |
| `LeaveOnRequest` | 8 → 13 | 8 → **6**（拿掉 `held`、`despawn`） |
| `LeaveAsDead`（新） | — | **11**（修訂 8）：`SeatedPlayers`、`Query<Owner, PlayerBody>`、`Query<Write<WeaponTiming>>`、`HeldQuery`、`ItemQuery`、`Walls`、`GameRules`、`Tick`、`CorpseSpawn`、`Despawn`、`CommandsFor<Inserts<ItemIn>, Removes<>>` |
| `ExpireVacantSeats`、`SettleRounds` | 各加生成屍體 | **不改** |

`on_departure` 整個不需要：掉線類與撤離都刪除，手動退出與拒絕重連照 `on_death`，沒有一條路徑讀它。拿掉（第 4.1 節），出貨兩檔各少一個鍵，`HashValue` 少一欄，`kRulesDigestTag` 不另加（本 PR 已加過一次，還沒合併）。I4 統合 Q3′ 的決定（留不留屍體寫在規則資料、放 `death`）不變，只是欄位少一個；I4 統合加一行修訂說明。

## 5. 別家對照（路徑相對 `~/Code/GitHome`）

| 問題 | 別家 | GYO 怎麼取 |
|---|---|---|
| 屍體是新實體還是原實體 | Source：`CreateServerRagdoll` 生成新的布娃娃實體，名字轉過去，再 `UTIL_Remove` 舊的（`source-sdk-2013-files/src/game/server/hl2/npc_antlionguard.cpp:4384-4389`）；DOOM 3：原實體自己變布娃娃（`doom3-files/neo/game/Actor.cpp:1603`），身上的東西 `DropItems` 掉地上（`:1645`）、附件刪掉（`:1650`、`:1692-1700`），掉落另外生成（`ai/AI.cpp:3394-3401`） | 新實體（P1，已定）：玩家實體要重生、保留座位，跟 Source 一樣分開 |
| 把件改掛到別的 holder | Bevy：relationship 重新 insert 就換 target，舊 target 的清單在 `on_discard` 移除（`bevy/crates/bevy_ecs/src/relationship/mod.rs:150-245`）；`despawn_related` 是另一條路（`related_methods.rs:305`） | `Insert(ItemIn{屍體, 格})`，Kernel 的關係同形；`Detach` 不改 |
| 轉移放在哪一個 System（Q2） | Bevy：每件事一個 System，大類用 SystemSet 整組排序（`bevy/crates/bevy_ecs/src/schedule/set.rs:83`、`schedule.rs:252` 的 `configure_sets`），靠自動插入的同步點（`auto_insert_apply_deferred.rs:27-70`）讓後面的 System 讀到前面的命令結果；flecs 的背包範例也是每種操作一條路、結果在同步點合併（`flecs/examples/cpp/game_mechanics/inventory_system/src/main.cpp:158-171`） | Q2＝D：死亡一個 System，和漏斗同屬 `ItemMoveSet`、排在漏斗前；Kernel 的 set（`Declarations.hpp:66-130`）和 Bevy 同類。不同處：Kernel 不自動插同步點，本份也不需要（第 4.5 節）。離場在 `Depart`，共用函式 |
| 屍體畫成什麼（Q1） | Source、DOOM 3 都用死者自己的模型（布娃娃）畫屍體（同上兩處） | Q1 推薦 A：角色模型＋死亡片段（GYO 沒有布娃娃；已有的死亡片段當最後姿勢） |

本機沒有塔科夫的源碼；「死後留屍體可搜」只是概念（I4 統合第 2.1 節，未確認）。

---

## 6. 判定與比對值（改判定的檢證）

1. **訓練圖改成死亡留屍體，跑死亡的既有測試會變**：測試的預設場地是 `stages.json` 第一個 `training`（`tests/object_fps_pvp/world/WorldTestSupport.hpp:402`、`:586`）。會死人的測試在 14 個檔（`HandInTests`、`InteractionTests`、`WorldTests`、`SafehouseTests`、`ItemRequestTests`、`DryFireTests`、`SwitchTests`、`InventoryTests`、`LocalTests`、`DoorTests`、`HitMarkTests`、`HitFeedbackTests`、`ClientTests`、`script/CorePvpScript`）。處理原則：
   - 測的性質**不是**「死後東西在哪」（例：重生到最遠的出生點、重生時第一個武器格在手上、換槍與死亡不生成或刪除物品）→ 改指定 `field`（`Field()`，死亡照舊），判定不動。
   - 測的性質**是**「死後東西在身上」→ 改成兩案：`field` 照舊、`training` 在屍體上。
   - 每一條在合併前列出五點（守的性質、緩的面、緊的面、緩掉的由誰守、證據），交使用者確認。只改輸入的場地時，「緩的面」是「這條不再在訓練圖上跑」，由新加的訓練圖屍體案例守。
2. **#422 的基準**：(a′) 多人＋生存＠`pvp_corners_v1`（`field`，沒有屍體）權威 digest 逐位元相同。`Corpse` 登記本身會不會改空場的 digest **未確認**；若會，改比結果（位置、命中、血量逐位元，P15 允許 digest 組成變），並寫明。(b′) 訓練圖：第一次死亡之前逐位元相同；之後照設計改變（死者的東西到屍體、重生空手），改成新案例的判定。
3. 新的判定不碰既有的數值（傷害、秒數、出生點）。

### 6.1 合併前：既有測試改判定的檢證（2026-12-10，`3f4e52d54`）

實際改到的既有測試只有下表 7 條（`git diff` merge-base…HEAD，逐個 `TEST_CASE` 比對本文；另有 4 條只是後面接了新案例、本文沒動：`client: legs: …handed them in…`、`keep seat: a player killed in its vacant seat respawns…`、`hand-in: a settled request handed in again…`、`hand-in: a tree handed in…`）。第 6 節第 1 條預估「14 個檔會變」：實際上其餘會死人的測試判定都不看死者的東西，在訓練圖上照樣通過，不用改。

| 測試 | 守的性質 | 緩的面 | 緊的面 | 緩掉的由誰守 | 證據 |
|---|---|---|---|---|---|
| `InventoryRulesTests`：`PvP death rules: the shipped rules respawn after three seconds; each thing the file may not say is refused` | 出貨的復活秒數；檔案不能說的都被拒、錯誤點名 | 「第 2 版被拒」改成「第 1 版被拒」（第 2 版成為唯一讀的版本，第 9.2 節第 1 條）；其餘拒絕案例的輸入補上必填的 `items` | 無 | `items` 的讀與拒由新案 `PvP death rules: items: …`（`[pvp-i4death-items-*]`，含 `on_departure` 被拒） | `tests/object_fps_pvp/InventoryRulesTests.cpp:428-463`、`:465-503`；突變 `pvp-i4death-*` 的規則項 |
| `RuleLayerTests`：`the rules digest follows each rule value…` | 每個規則值都進 `rulesDigest` | 無（出貨的 death 文字改成第 2 版，判定不動） | 多一條：`on_death` 改變 digest 跟著變 | — | `RuleLayerTests.cpp:132-188`；突變 `pvp-i4death-hash` |
| `RuleLayerTests`：`stages: … training first, then field, then the safehouse` | 兩個場地都 3 秒復活 | 無 | 多兩條：訓練圖 `corpse`、場地 `keep`（`[pvp-i4death-stage-death]`） | — | `RuleLayerTests.cpp:315-341` |
| `RuleLayerTests`：`entry: carried is in the rules digest…` | `carried` 進 digest；Client 與 Match 的規則不同是 mismatch | 測試自己寫的 `training.json` 的 `death` 指向 `death_training.json`（和出貨的訓練圖一致，否則「與出貨 digest 相同」這條的前提不成立）；判定不動 | 無 | — | `RuleLayerTests.cpp:428-440` |
| `InventoryTests`：`a player who dies mid-reload loses the reload` | 死亡時換彈作廢、之後不會裝填 | 不再在訓練圖上跑（改指定 `field`，第 6 節第 1 條「只改場地」） | 無 | 訓練圖：`CorpseTests` `a player shot mid-reload: the weapon on its corpse loses the reload…`（`[pvp-i4death-reload]`）；手動退出：`HandInTests` `a player that leaves mid-reload…`（突變 `leave-keeps-reload`） | `InventoryTests.cpp:976-978`；`CorpseTests.cpp:172-199` |
| `PickupTests`：`conservation over a random play…`（`[pu-conservation]`） | 每件一處、holder 存在、格對種類、疊數在範圍、子彈總數相符；(f) Client 看不到不屬於自己的容器內容 | (b) holder 的種類多了屍體（訓練圖的死者東西在屍體上） | (f) 屍體上的件任何 Client 都不得看到（新增檢查） | holder 存在仍由 (b) 守（屍體必須活著）；屍體上件的格與數仍在 (c)(d)(e) 裡逐件算 | `PickupTests.cpp` (b)(f) 兩處；`L1` 三平台 |
| `HandInTests`：`keep seat: a new connection that hands in another request …`（原標題 `…gave the player up: it departs…`） | 帶別的請求的新連線不入座、連線關掉、人物離開、user 記為已離開 | 只改標題措辭（「放棄回來」→「拒絕回來＝帶著東西死」，修訂 6 更正 1）；本文與判定不動（`field` 出貨 `keep`，刪除人物與東西和原本相同） | 無 | 訓練圖／`corpse` 的拒絕：新案 `refusing to come back where the death rules leave a corpse…`（突變 `refuse-deletes`） | `HandInTests.cpp:648-668` |

另外兩項基準（第 6 節第 2 條）：(a′) `on_death = keep` 時三個 arena 整場逐位元相同；(b′) 每個 session 的第一個差異＝第一個死亡那一步。數據與腳本在本機 `build/evidence/gyo2-inventory-i4-death/ab/`（base `69ffb7285`，after `3f4e52d54`）。

---

## 7. 測試、守恆、突變

### 7.1 新測試（本機＋L1 三平台；標籤照檔案原本的）

| 檔 | 案例 |
|---|---|
| `tests/object_fps_pvp/InventoryRulesTests.cpp` | `death` 第 2 版：出貨兩個檔的值；缺 `items`、缺任一欄、不認得的值、多的鍵、第 1 版，各一案讀檔錯誤 |
| `tests/object_fps_pvp/world/RuleLayerTests.cpp` | `rulesDigest` 跟著 `on_death` 變（`on_departure` 修訂 6 拿掉）；`training` 與 `field` 讀到的 `death` 不同 |
| `tests/object_fps_pvp/world/CorpseTests.cpp`（新） | `corpse`：死的那一步生成一具屍體、直屬件改指屍體且格號不變、背包的內容不動、`Corpse` 的值（character、user、地面上的 at、yaw、tick）；`keep`：東西在身上、沒有屍體；重生後空手（`ActiveItem` 0）；空手的人死了沒有屍體；摔死與被打死同一條；Local World 照規則；保留座位中被打死；同一步兩人互相打死（EntityId 順序、各一具） |
| `tests/object_fps_pvp/world/HandInTests.cpp`（修訂 6） | 手動退出：訓練圖（`corpse`）留屍體、件在屍體上、人物不在、回 `LeftMatch`；`field`（`keep`）不留屍體、件與人物一起刪；記離開（同一請求再上繳被關）；留過屍體的死者再退出不多一具。拒絕重連（另一個請求）：人物等同死亡（訓練圖留屍體、`field` 刪）、記離開、新連線被關、不入座。掉線到結算、結算帶走：照舊（既有案例） |
| 同上 | 可見性：屍體本身每個 Peer 都收得到；屍體上的件（含背包裡的）每個 Peer 都收不到；死者重連後也收不到 |
| 同上 | （Q2＝D）排序接線：Match 的 Fixed schedule 解出的順序（`Types().OrderGraph`，同 `tests/common/render/VisibilityTests.cpp:300` 的讀法）有 `JudgeShots` → `LeaveCorpses` 與 `LeaveCorpses` → `MoveItems` 兩條 `OrderSource::Declared` 的邊（不是 `TieBreak`） |
| `tests/object_fps_pvp/client/ClientTests.cpp` | （Q1 A）屍體在 Frame World 出現；`user` 的玩家死著時不畫、重生後畫、離場後畫 |

### 7.2 守恆

I2 起的守恆測試加死亡與離場：隨機的撿、丟、搬、拆、死亡（`keep`／`corpse`）、手動退出、結算之後，每件物品恰好有 `ItemIn` 或 `OnGround` 之一、holder 都存在（含屍體）、沒有環；總數只因生成、銷毀規則改變（結算帶走、`keep` 的手動退出、到結算還沒回來的件從 World 消失，`corpse` 的件不少）。

### 7.3 突變（D184：只跑相關的）

| id | 突變 | 該抓到的 |
|---|---|---|
| `pvp-i4death-ignore-on-death` | `on_death` 一律當 `keep` | `CorpseTests`（訓練圖留屍體） |
| ~~`pvp-i4death-depart-remove`~~ → `pvp-i4death-leave-deletes`（修訂 6） | 手動退出不看 `on_death`、照舊刪 | `HandInTests`（`on_death` 是 corpse 的場地，退出留屍體；修訂 7） |
| ~~`pvp-i4death-settle-corpse`~~ → `pvp-i4death-leave-keep-corpse`（修訂 6） | 手動退出在 `keep` 也留屍體 | `HandInTests`（`field` 退出不留） |
| ~~`pvp-i4death-giveup-departs`~~ → `pvp-i4death-refuse-deletes`（修訂 7） | 不登記 `LeaveAsDead`（拒絕重連的人物沒有照 `on_death` 處理） | `HandInTests`（`on_death` 是 corpse 的上繳場地，拒絕重連留屍體） |
| `pvp-i4death-leave-not-noted`（修訂 6） | 手動退出不記離開 | `HandInTests`（退出後 `Left(1)`；修訂 7） |
| `pvp-i4death-slot-first` | 改指屍體時格號一律 1 | `CorpseTests`（格號不變） |
| `pvp-i4death-flatten` | 容器的內容也改指屍體 | `CorpseTests`（內容不動） |
| `pvp-i4death-empty-corpse` | 沒有東西也生成屍體 | `CorpseTests`（空手沒有屍體、不多一具） |
| ~~`pvp-i4death-every-tick`~~（修訂 5：等價突變，不加） | ~~不看 `lifeTick == now`~~ | — |
| `pvp-i4death-show-corpse-items` | `ShowPlayers` 不藏屍體上的件 | `CorpseTests`（可見性） |
| `pvp-i4death-parse-v1` | 第 1 版照讀 | `InventoryRulesTests` |
| `pvp-i4death-parse-default` | 缺欄時用預設值 | `InventoryRulesTests` |
| `pvp-i4death-hash` | `HashValue` 不算新欄 | `RuleLayerTests` |
| `pvp-i4death-draw-twice`（Q1 A） | 死著的玩家在時也畫屍體 | `ClientTests` |
| `pvp-i4death-set-order`（Q2 D） | `LeaveCorpses` 不加入 `ItemMoveSet`（失去 set 的 after `JudgeShots`） | `CorpseTests`（排序接線） |

另跑「突變所在檔在本 PR diff 內的」既有突變（`PvpWorld.cpp` 的 `Depart`、`ShowPlayers`，`DeathRules.cpp`，`GroundItems.cpp` 若動到）。PR 線合併前的完整重跑可交 Linux（`docker --context gyo-linux`，跑完清容器）。

---

## 8. 批次（一條線、一個 PR：本 draft PR 接著放實作）

```text
I4-death
├─ 1  high｜death 第 2 版：讀檔、HashValue、出貨兩個檔、training 指向、讀檔測試
├─ 2  high｜Corpse、LeaveItems、LeaveCorpses、ItemMoveSet、Depart 分兩個、ShowPlayers、CorpseTests、守恆
├─ 3  high｜Client 的屍體畫法（Q1 A）＋ClientTests
├─ 3b high｜離場照狀態（修訂 6，核准後）：拿掉 on_departure、手動退出與拒絕重連等同死亡（LeaveAsDead）、HandInTests
└─ 4  high｜既有測試的檢證、(a′)(b′)、D184 突變、文件（I4 統合 S11〔Q2 D〕、assets 的規則樹）、dev_log；設計審查；純淨 Code Review
```

| 步 | 上段／下段（根據） | 實作 | 審查 | 檢證 | 估時 |
|---|---|---|---|---|---|
| 1 | 上段：資料格式 | Opus／high | Opus／high | Opus／high | 0.25 天 |
| 2 | 上段：權威、防複製、新的複製 component | Opus／high | Opus／high | Opus／high | 1.25～1.35 天 |
| 3 | 下段：畫面（讀的資料由第 2 步定） | Opus／high | Opus／high | Opus／high | 0.75 天 |
| 3b | 上段：權威、防複製、改 #404 已定的行為（修訂 6） | Opus／high | Opus／high | Opus／high | 0.5 天（原本第 2 步裡離場那部分約 0.25 天移過來，淨增約 0.25 天；總估時 3.25～3.75 天，停止條件 5 天不變） |
| 4 | 檢驗上段的成果（檢證不用小模型） | Opus／high | — | Opus／high | 0.75～1.25 天 |

- 設計審查（Opus／high，唯讀）在第 2 步後專看轉移與離場的分支、第 4 步看全部；純淨 Code Review 用 `pure-code-reviewer`（Fable／high，prompt 只給 git 範圍）。
- L1 在 draft PR 上手動 dispatch；Windows／Linux 實機不用（CI 看得到）。

### 8.1 停止條件

1. 要改 S4′、S11（Q2 以外）、S12、S13 的形狀 → 停，改 I4 統合、交使用者。
2. 守恆的失敗要靠改 Kernel 才能修 → 停。
3. 既有測試的變化超出第 6 節第 1 條的兩種（例：`field` 的判定也變了）→ 停，回報。
4. (a′) 的結果（不是 digest 組成）不同 → 停。
5. 超過估時 1.5 倍（5 天），或單一問題查超過 2 小時 → 停，回報。
6. 需要 xhigh 的調查 → 先問。

### 8.2 和其他卡碰不碰到同一批檔

| 卡 | 同一個檔 | 怎麼分 |
|---|---|---|
| I4-search | `PvpWorld.cpp`：權威登記與 net 複製的尾端（登記順序影響 wire id 與 digest 的位置）、`ShowPlayers`（本份加「最外層是屍體就藏」，I4-search 加「翻出給搜的人」）；`GroundItems.cpp`／`GroundItems.hpp`（Q2＝D：本份加 `ItemMoveSet` 的 label 與 `r.Set`，`MoveItems` 的 mount 加 `sets`，簽名不動；I4-search 不加參數，不衝突） | 動工前用 SendMessage 告知要碰的行；後合的 merge gyo2。`Rules.cpp`：本份只改 `kRulesDigestTag`（`death` 不是新種類；I4-search 加 `search` 種類，也改 tag，後合的再加一）；`WorldTestSupport.hpp` 的 `RulesFolder` 兩卡都改；I4-search 的宣告是 draft #475 |
| I4-ui | 屍體的格清單（`Corpse::character`）、屍體不畫件 | 本份定形狀，I4-ui 照讀 |
| 卡 1、卡 2 | 不碰 | — |

---

## 9. 決策點

### 9.1 要使用者決定的

| # | 問題 | 選項 | 推薦 | 證據 |
|---|---|---|---|---|
| **Q1**（**已定：A**，2026-12-10） | 屍體要不要在 I4-death 畫出來？I4 統合的六個子批都沒有寫「畫屍體」：I4-ui 是背包畫面、I4-search 只加 E 的目標。例：訓練圖 A 被打死、重生後，原地要看得到一具屍體，B 才知道去哪裡搜 | **(A)** 本批畫：角色模型＋死亡片段的姿勢，死者還死著時不重複畫（第 4.7 節），約 0.75 天<br>(B) 本批畫一個方塊佔位（同地上物品的畫法，`client/GroundView.hpp:3-6`），約 0.3 天，之後換模型要重做<br>(C) 本批不畫，交之後的畫面批；I4-death 合併後到那一批之前，訓練圖的死者東西在看不到的屍體上 | **(A)**。Source 與 DOOM 3 都用死者自己的模型畫屍體（第 5 節）；GYO 已經有角色模型與死亡片段（`PlayerAnimation.cpp:210-214`），不用做暫時的東西。(B) 的方塊之後一定換掉，是暫時方案。(C) 讓訓練圖的出貨行為在兩批之間變差（重生空手、找不到東西），I4-search 的 E 也沒有看得到的目標。取捨：本批多約 0.75 天、多碰 Client 的兩個 System | 第 4.7 節；`ClientWorld.cpp:921-1040`；I4 統合第 3.2 節 |
| **Q2**（**已定：D**，2026-12-10） | 死亡的轉移在哪一個 System 做？I4 統合 S11 寫「死亡與離場的轉移」也經漏斗 `MoveItems`；但離場從 #404 起就在 Main/Update 的 `Depart`（玩家與座位在那一刻一起處理），漏斗在 Fixed | (A) 死亡進漏斗（`MoveItems` 開頭先做這一步剛死的，再做 E 與請求）；離場在 `Depart` 呼叫同一個函式。`MoveItems` 參數 15 → 16（Kernel 上限） <br>(B) 死亡與離場都進漏斗：`Depart` 只做記號、玩家留到下一個 fixed step 由漏斗轉移再刪<br>**(C)** 死亡一個獨立的 System `LeaveCorpses`，排在 `JudgeShots` 之後、漏斗之前；離場在 `Depart` 呼叫同一個函式。I4 統合 S11 改成「改物品位置的規則只有一套；死亡與離場的轉移用同一個函式，排在漏斗之前或隔著同步點」<br>**(D)**（使用者提出，修訂 4）：C 的 `LeaveCorpses` 與漏斗同屬「物品搬動」set `ItemMoveSet`；set after = {`JudgeShots`}，成員間 `LeaveCorpses` → `MoveItems`；離場只共用函式；S11 照核准的改寫稿（第 4.5 節末）；比 C 多約 0.1 天 | **定案 (D)**：使用者的理由是 System 該涵蓋一大類，大類放在分組這一層（Bevy SystemSet、Unity SystemGroup、flecs phase），邊界內每個 System 小而專一、新情境進 set。本卡查過可行（第 4.4、4.5 節）。以下是修訂 3 以前的推薦，留作紀錄：**(C)**。機制：漏斗要的是「同一步搶同一件時有固定順序」；死亡的轉移不讀別人這一步的動作（死的人的 E 不會來〔`Interaction.cpp:55`〕、請求被拒〔`NotAlive`〕、別人碰不到他的件），用 System 的先後與同步點就有固定順序，Bevy 的做法也是每件事一個 System、靠排序與同步點（第 5 節）。(A) 也對：不用改 I4 統合，和 I4-move 宣告第 9.3 節的預期一致；代價是 `MoveItems` 的參數到上限 16（I4-search 不加參數，已確認不衝突，但之後再加東西就得先拆），而且漏斗裡多一段不經任何檢查的轉移。A 與 C 的差距不大，選 A 我照做。(B) 讓離場的玩家多留一個 step（還會被打、還看得到），座位與結算的處理也要跟著等，是為了字面上「同一個 System」多加的狀態。取捨：(C) 要改 I4 統合 S11 的一句（形狀的意思不變：仍然只有權威改位置、一套函式、固定順序） | `GroundItems.cpp:454-521`；I4-move 宣告修訂 3（參數 15 個）、第 9.3 節；`PvpWorld.cpp:931-969` |

| **Q3**（修訂 6 新增） | 手動退出照 `on_death` 時，`field`（出貨 `keep`：死了重生、東西還在身上）退出的人東西怎麼辦？例：多人＋生存在 `pvp_corners_v1` 背著一包東西按離開 | **(A)** 照字面：`keep` 的意思是「重生時還在身上」，退出不重生 → 東西跟人物一起刪，不留屍體。不加欄位<br>(B) 不重生時 `keep` 當 `corpse`：退出一律留屍體（＝修訂 5 以前 `field` 的離場出貨值）。程式替規則補一個解釋<br>(C) 留 `on_departure`，只給手動退出用 | **(A)**。原話是「等同於死亡」：死亡怎麼處理東西就怎麼處理，規則只有 `on_death` 一個值；要 `field` 退出留屍體，作者把 `field` 的 `on_death` 改成 `corpse`（只改資料）。(B) 是程式在替規則下判斷（「程式只照讀到的值做」，第 0 節第 1 條）；(C) 回到兩個欄位、和「等同死亡」不一致。取捨：`field` 退出的人東西直接消失，別人撿不到（修訂 5 以前的出貨值會留屍體）；撤離射擊「離開＝死、裝備沒了」相同，只差沒有屍體可搜 | 第 4.8 節 |

### 9.2 本卡自己判的（隨本份核准）

1. **`death` 升第 2 版、新欄必填、第 1 版不讀**：照 I4-move 地上物品表的先例；`items` 底下用字串列舉（不用布林）：之後要加「掉在地上」（怪物 U5 的 (B)）只多一個值。
2. **沒有東西就沒有屍體**：Q3 的題目本來就是「死亡與離場時物品怎麼處理」，屍體是放物品的 holder；這一條也讓「已經留過屍體的死者再離場」不用特例，安全屋（沒有物品實體）的離場也不會生出空屍體。
3. **結算帶走照舊刪除**：`CarriedOut` 已經把東西帶走，再留屍體就多一份（防複製第 5 條）。其他離場照第 4.8 節（修訂 6）。
4. **只改直屬件的 `ItemIn`**：容器的內容跟著容器走，格號不變；一棵樹原樣搬到屍體，不拆。
5. **偵測「這一步剛死的」用狀態**（`Dead && lifeTick == now`），不用訊息：Fixed 裡寫訊息會被 RB-E8 拒絕；`Die` 也在 Client 的預測裡跑，訊息在 Client 上沒有用。
6. **`Corpse` 多 `user`、`tick`**：`user` 讓 Client 不重複畫（第 4.7 節）；`tick` 是死亡片段的起點。`character` 照 S13 指角色（M1 的角色表之後照索引取格清單）。
7. **屍體放在死者腳下的地面**（往下找面）：在空中死的人身體會落地，屍體在落地的地方；掉出地圖的人的屍體在地圖外，不另救。
8. **Local World 也照規則**：單機死亡不丟是存檔的規則，World 裡的屍體照場地規則（I4 統合第 10.1 節第 7 條）。
9. **出貨值照 Q3′ 的預設**：訓練圖 `corpse`、其他 `keep`（修訂 6 拿掉 `on_departure`）；安全屋共用 `death_rules.json`，不另填。

### 9.3 要轉給其他卡的（主會話轉）

- **I4-search**（2026-12-09 已直接用 SendMessage 對過）：本份動 `ShowPlayers`（最外層是屍體就藏；I4-search 再改成「root 不是玩家時只給已翻出的人」，蓋過本份這一條）與權威登記的尾端；屍體的 `Interactable`、碰撞盒與從屍體拿件由 I4-search 加；Q2＝D：`MoveItems` 簽名不動，只加入 `ItemMoveSet`（label 放 `GroundItems.hpp`）；I4-search 若另加會改物品位置的 System，要加入這個 set（修訂 4 後本卡直接通知）。
- **I4-ui**：屍體的格清單照 `Corpse::character`；屍體上的件 I4-death 不畫。
- **怪物線 M1／M4**：`Corpse::character` 是角色的索引，M1 改角色表時把「照 `character` 取格清單」一起改；M4 生成怪物屍體呼叫 `LeaveItems` 那一套（擲出的件直接插 `ItemIn{屍體, 格}`），沒有東西時照第 9.2 節第 2 條不生成——怪物要不要「空的也留」由 M4 定。

---

## 10. 沒查到、未確認的

- ~~`Corpse` 的登記會不會改沒有屍體時的權威 digest~~：量過（第 6.1 節末）：不會。每步的 digest 逐位元相同；`--report` 只差協議 hash 與尾端多出的 `Corpse`、`LeaveAsDead`、`LeaveCorpses` 登記。
- ~~死亡片段播完後的最後姿勢是否穩定~~：修訂 3 讀碼確認是 Clamp（第 4.7 節）；第 3 步的 `ClientTests` 照常驗屍體的畫法。
- 塔科夫的屍體行為：本機沒有源碼，只取概念。
